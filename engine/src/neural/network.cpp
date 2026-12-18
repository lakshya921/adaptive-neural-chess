#include "chess/neural.h"
#include "chess/types.h"
#include "chess/bitboard.h"
#include "chess/board.h"
#include "chess/fen.h"
#include <random>
#include <cmath>
#include <fstream>
#include <algorithm>

namespace chess {
namespace neural {

static std::mt19937 rng(0xDEADBEEF);

float he_init(int fan_in) {
    std::normal_distribution<float> dist(0.0f, std::sqrt(2.0f / fan_in));
    return dist(rng);
}

Tensor ConvLayer::forward(const Tensor& input) {
    int N = input.shape[0], C = input.shape[1], H = input.shape[2], W = input.shape[3];
    int OH = (H + 2 * padding - kernel_size) / stride + 1;
    int OW = (W + 2 * padding - kernel_size) / stride + 1;

    Tensor output({N, out_channels, OH, OW});

    for (int n = 0; n < N; ++n) {
        for (int oc = 0; oc < out_channels; ++oc) {
            float bias = biases[oc];
            for (int oh = 0; oh < OH; ++oh) {
                for (int ow = 0; ow < OW; ++ow) {
                    float sum = bias;
                    for (int ic = 0; ic < in_channels; ++ic) {
                        for (int kh = 0; kh < kernel_size; ++kh) {
                            for (int kw = 0; kw < kernel_size; ++kw) {
                                int ih = oh * stride - padding + kh;
                                int iw = ow * stride - padding + kw;
                                if (ih >= 0 && ih < H && iw >= 0 && iw < W) {
                                    int input_idx = ((n * C + ic) * H + ih) * W + iw;
                                    int weight_idx = ((oc * in_channels + ic) * kernel_size + kh) * kernel_size + kw;
                                    sum += input[input_idx] * weights[weight_idx];
                                }
                            }
                        }
                    }
                    int out_idx = ((n * out_channels + oc) * OH + oh) * OW + ow;
                    output[out_idx] = sum;
                }
            }
        }
    }
    return output;
}

Tensor ResidualBlock::forward(const Tensor& input) {
    Tensor x = conv1.forward(input);
    x = Network::batch_norm(x, bn1_weight, bn1_bias, bn1_mean, bn1_var, true);
    x = Network::relu(x);
    x = conv2.forward(x);
    x = Network::batch_norm(x, bn2_weight, bn2_bias, bn2_mean, bn2_var, true);

    for (size_t i = 0; i < x.data.size(); ++i) x.data[i] += input.data[i];
    x = Network::relu(x);
    return x;
}

Tensor PolicyHead::forward(const Tensor& input) {
    Tensor x = conv.forward(input);
    x = Network::batch_norm(x, bn_weight, bn_bias, bn_mean, bn_var, true);
    x = Network::relu(x);

    int N = x.shape[0];
    x.reshape({N, 2 * 8 * 8});

    Tensor output({N, fc_weight.shape[0]});
    for (int n = 0; n < N; ++n) {
        for (int i = 0; i < fc_weight.shape[0]; ++i) {
            float sum = fc_bias[i];
            for (int j = 0; j < fc_weight.shape[1]; ++j) {
                sum += x[n * x.shape[1] + j] * fc_weight[i * fc_weight.shape[1] + j];
            }
            output[n * output.shape[1] + i] = sum;
        }
    }
    return Network::softmax(output);
}

Tensor ValueHead::forward(const Tensor& input) {
    Tensor x = conv.forward(input);
    x = Network::batch_norm(x, bn_weight, bn_bias, bn_mean, bn_var, true);
    x = Network::relu(x);

    int N = x.shape[0];
    x.reshape({N, 1 * 8 * 8});

    Tensor fc1_out({N, 256});
    for (int n = 0; n < N; ++n) {
        for (int i = 0; i < 256; ++i) {
            float sum = fc1_bias[i];
            for (int j = 0; j < 64; ++j) {
                sum += x[n * 64 + j] * fc1_weight[i * 64 + j];
            }
            fc1_out[n * 256 + i] = std::max(0.0f, sum);
        }
    }

    Tensor output({N, 1});
    for (int n = 0; n < N; ++n) {
        float sum = fc2_bias[0];
        for (int i = 0; i < 256; ++i) {
            sum += fc1_out[n * 256 + i] * fc2_weight[i];
        }
        output[n] = std::tanh(sum);
    }
    return output;
}

Network::Network(const NetworkConfig& config) : config_(config),
    input_conv_(config.input_channels, config.policy_filters, 3, 1, 1),
    policy_head_(config.policy_filters, config.policy_head_size),
    value_head_(config.policy_filters) {
    for (int i = 0; i < config.residual_blocks; ++i) {
        residual_blocks_.emplace_back(config.policy_filters);
    }
    init_weights();
}

Network::~Network() = default;

void Network::init_weights() {
    auto init_conv = [](ConvLayer& layer) {
        int fan_in = layer.in_channels * layer.kernel_size * layer.kernel_size;
        for (float& w : layer.weights.data) w = he_init(fan_in);
        for (float& b : layer.biases.data) b = 0.0f;
    };
    init_conv(input_conv_);
    for (auto& block : residual_blocks_) {
        init_conv(block.conv1);
        init_conv(block.conv2);
    }
    init_conv(policy_head_.conv);
    init_conv(value_head_.conv);

    auto init_fc = [](Tensor& w, Tensor& b, int fan_in) {
        for (float& v : w.data) v = he_init(fan_in);
        for (float& v : b.data) v = 0.0f;
    };
    init_fc(policy_head_.fc_weight, policy_head_.fc_bias, 2 * 8 * 8);
    init_fc(value_head_.fc1_weight, value_head_.fc1_bias, 64);
    init_fc(value_head_.fc2_weight, value_head_.fc2_bias, 256);

    for (auto& block : residual_blocks_) {
        std::fill(block.bn1_weight.data.begin(), block.bn1_weight.data.end(), 1.0f);
        std::fill(block.bn1_bias.data.begin(), block.bn1_bias.data.end(), 0.0f);
        std::fill(block.bn2_weight.data.begin(), block.bn2_weight.data.end(), 1.0f);
        std::fill(block.bn2_bias.data.begin(), block.bn2_bias.data.end(), 0.0f);
    }
    std::fill(policy_head_.bn_weight.data.begin(), policy_head_.bn_weight.data.end(), 1.0f);
    std::fill(policy_head_.bn_bias.data.begin(), policy_head_.bn_bias.data.end(), 0.0f);
    std::fill(value_head_.bn_weight.data.begin(), value_head_.bn_weight.data.end(), 1.0f);
    std::fill(value_head_.bn_bias.data.begin(), value_head_.bn_bias.data.end(), 0.0f);
}

Tensor Network::forward(const Tensor& input) {
    Tensor x = input_conv_.forward(input);
    x = relu(x);

    for (auto& block : residual_blocks_) {
        x = block.forward(x);
    }

    policy_logits_ = policy_head_.forward(x);
    value_output_ = value_head_.forward(x);

    return value_output_;
}

std::pair<Tensor, Tensor> Network::forward_policy_value(const Tensor& input) {
    forward(input);
    return {policy_logits_, value_output_};
}

Tensor Network::batch_norm(const Tensor& input, const Tensor& weight, const Tensor& bias,
                          const Tensor& mean, const Tensor& var, bool training) {
    Tensor output(input.shape);
    int C = input.shape[1];
    int spatial = input.shape[2] * input.shape[3];

    for (int n = 0; n < input.shape[0]; ++n) {
        for (int c = 0; c < C; ++c) {
            float w = weight[c], b = bias[c];
            float m = mean[c], v = var[c] + 1e-5f;
            float scale = w / std::sqrt(v);
            for (int i = 0; i < spatial; ++i) {
                int idx = (n * C + c) * spatial + i;
                output[idx] = (input[idx] - m) * scale + b;
            }
        }
    }
    return output;
}

Tensor Network::relu(const Tensor& input) {
    Tensor output(input.shape);
    for (size_t i = 0; i < input.data.size(); ++i)
        output.data[i] = std::max(0.0f, input.data[i]);
    return output;
}

Tensor Network::softmax(const Tensor& input) {
    Tensor output(input.shape);
    int N = input.shape[0], D = input.shape[1];
    for (int n = 0; n < N; ++n) {
        float max_val = -1e9f;
        for (int i = 0; i < D; ++i) max_val = std::max(max_val, input[n * D + i]);
        float sum = 0;
        for (int i = 0; i < D; ++i) {
            float v = std::exp(input[n * D + i] - max_val);
            output[n * D + i] = v;
            sum += v;
        }
        for (int i = 0; i < D; ++i) output[n * D + i] /= sum;
    }
    return output;
}

void Network::backward(const Tensor& input, const Tensor& policy_target, const Tensor& value_target) {
}

void Network::update_weights(float lr) {
}

void Network::save(const std::string& path) const {
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return;

    auto write_tensor = [&](const Tensor& t) {
        ofs.write(reinterpret_cast<const char*>(t.shape.data()), t.shape.size() * sizeof(int));
        ofs.write(reinterpret_cast<const char*>(t.data.data()), t.data.size() * sizeof(float));
    };

    write_tensor(Tensor({1})); // version
    write_tensor(input_conv_.weights);
    write_tensor(input_conv_.biases);
    for (auto& block : residual_blocks_) {
        write_tensor(block.conv1.weights);
        write_tensor(block.conv1.biases);
        write_tensor(block.conv2.weights);
        write_tensor(block.conv2.biases);
        write_tensor(block.bn1_weight);
        write_tensor(block.bn1_bias);
        write_tensor(block.bn2_weight);
        write_tensor(block.bn2_bias);
    }
    write_tensor(policy_head_.conv.weights);
    write_tensor(policy_head_.conv.biases);
    write_tensor(policy_head_.fc_weight);
    write_tensor(policy_head_.fc_bias);
    write_tensor(policy_head_.bn_weight);
    write_tensor(policy_head_.bn_bias);
    write_tensor(value_head_.conv.weights);
    write_tensor(value_head_.conv.biases);
    write_tensor(value_head_.fc1_weight);
    write_tensor(value_head_.fc1_bias);
    write_tensor(value_head_.fc2_weight);
    write_tensor(value_head_.fc2_bias);
    write_tensor(value_head_.bn_weight);
    write_tensor(value_head_.bn_bias);
}

void Network::load(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return;

    auto read_tensor = [&](Tensor& t) {
        size_t shape_size;
        ifs.read(reinterpret_cast<char*>(&shape_size), sizeof(size_t));
        t.shape.resize(shape_size);
        ifs.read(reinterpret_cast<char*>(t.shape.data()), shape_size * sizeof(int));
        t.data.resize(Tensor::product(t.shape));
        ifs.read(reinterpret_cast<char*>(t.data.data()), t.data.size() * sizeof(float));
    };

    Tensor version;
    read_tensor(version);
    read_tensor(input_conv_.weights);
    read_tensor(input_conv_.biases);
    for (auto& block : residual_blocks_) {
        read_tensor(block.conv1.weights);
        read_tensor(block.conv1.biases);
        read_tensor(block.conv2.weights);
        read_tensor(block.conv2.biases);
        read_tensor(block.bn1_weight);
        read_tensor(block.bn1_bias);
        read_tensor(block.bn2_weight);
        read_tensor(block.bn2_bias);
    }
    read_tensor(policy_head_.conv.weights);
    read_tensor(policy_head_.conv.biases);
    read_tensor(policy_head_.fc_weight);
    read_tensor(policy_head_.fc_bias);
    read_tensor(policy_head_.bn_weight);
    read_tensor(policy_head_.bn_bias);
    read_tensor(value_head_.conv.weights);
    read_tensor(value_head_.conv.biases);
    read_tensor(value_head_.fc1_weight);
    read_tensor(value_head_.fc1_bias);
    read_tensor(value_head_.fc2_weight);
    read_tensor(value_head_.fc2_bias);
    read_tensor(value_head_.bn_weight);
    read_tensor(value_head_.bn_bias);
}

Tensor position_to_tensor(const Position& pos, Color side) {
    Tensor t({1, 18, 8, 8});
    float* data = t.data.data();

    auto set_plane = [&](int plane, U64 bb) {
        float* plane_ptr = data + plane * 64;
        while (bb) {
            int sq = lsb(bb);
            plane_ptr[side == Color::White ? sq : 63 - sq] = 1.0f;
            bb &= bb - 1;
        }
    };

    for (int c = 0; c < 2; ++c) {
        int piece_color = (side == Color::White) ? c : 1 - c;
        set_plane(c * 6 + 0, pos.pieces[piece_color][piece_index(PieceType::Pawn)]);
        set_plane(c * 6 + 1, pos.pieces[piece_color][piece_index(PieceType::Knight)]);
        set_plane(c * 6 + 2, pos.pieces[piece_color][piece_index(PieceType::Bishop)]);
        set_plane(c * 6 + 3, pos.pieces[piece_color][piece_index(PieceType::Rook)]);
        set_plane(c * 6 + 4, pos.pieces[piece_color][piece_index(PieceType::Queen)]);
        set_plane(c * 6 + 5, pos.pieces[piece_color][piece_index(PieceType::King)]);
    }

    return t;
}

Tensor position_to_tensor(const std::string& fen, Color side) {
    Board board;
    board.set_fen(fen);
    return position_to_tensor(board.position(), side);
}

} // namespace neural
} // namespace chess