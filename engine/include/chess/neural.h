#pragma once
#include "types.h"
#include <vector>
#include <array>
#include <memory>
#include <string>

namespace chess {

namespace neural {

struct NetworkConfig {
    int input_channels = 18;
    int input_height = 8;
    int input_width = 8;
    int policy_filters = 64;
    int value_filters = 64;
    int residual_blocks = 4;
    int policy_head_size = 73 * 64;
    int value_head_size = 1;
    float learning_rate = 0.001f;
    float weight_decay = 1e-4f;
    float beta1 = 0.9f;
    float beta2 = 0.999f;
    float epsilon = 1e-8f;
};

struct Tensor {
    std::vector<float> data;
    std::vector<int> shape;

    Tensor() = default;
    Tensor(const std::vector<int>& s) : shape(s), data(product(s)) {}

    static int product(const std::vector<int>& s) {
        int p = 1; for (int x : s) p *= x; return p;
    }

    float& operator[](size_t i) { return data[i]; }
    const float& operator[](size_t i) const { return data[i]; }
    size_t size() const { return data.size(); }
    void reshape(const std::vector<int>& s) { shape = s; data.resize(product(s)); }
};

struct ConvLayer {
    Tensor weights;
    Tensor biases;
    int in_channels, out_channels, kernel_size, stride, padding;

    ConvLayer(int in_c, int out_c, int k, int s = 1, int p = 0)
        : in_channels(in_c), out_channels(out_c), kernel_size(k), stride(s), padding(p) {
        weights = Tensor({out_c, in_c, k, k});
        biases = Tensor({out_c});
    }

    Tensor forward(const Tensor& input);
};

struct ResidualBlock {
    ConvLayer conv1, conv2;
    Tensor bn1_weight, bn1_bias, bn1_mean, bn1_var;
    Tensor bn2_weight, bn2_bias, bn2_mean, bn2_var;

    ResidualBlock(int channels)
        : conv1(channels, channels, 3, 1, 1), conv2(channels, channels, 3, 1, 1) {
        bn1_weight = Tensor({channels}); bn1_bias = Tensor({channels});
        bn1_mean = Tensor({channels}); bn1_var = Tensor({channels});
        bn2_weight = Tensor({channels}); bn2_bias = Tensor({channels});
        bn2_mean = Tensor({channels}); bn2_var = Tensor({channels});
    }

    Tensor forward(const Tensor& input);
};

struct PolicyHead {
    ConvLayer conv;
    Tensor fc_weight, fc_bias;
    Tensor bn_weight, bn_bias, bn_mean, bn_var;

    PolicyHead(int in_channels, int out_size)
        : conv(in_channels, 2, 1, 1, 0) {
        fc_weight = Tensor({out_size, 2 * 8 * 8});
        fc_bias = Tensor({out_size});
        bn_weight = Tensor({2}); bn_bias = Tensor({2});
        bn_mean = Tensor({2}); bn_var = Tensor({2});
    }

    Tensor forward(const Tensor& input);
};

struct ValueHead {
    ConvLayer conv;
    Tensor fc1_weight, fc1_bias;
    Tensor fc2_weight, fc2_bias;
    Tensor bn_weight, bn_bias, bn_mean, bn_var;

    ValueHead(int in_channels)
        : conv(in_channels, 1, 1, 1, 0) {
        fc1_weight = Tensor({256, 1 * 8 * 8});
        fc1_bias = Tensor({256});
        fc2_weight = Tensor({1, 256});
        fc2_bias = Tensor({1});
        bn_weight = Tensor({1}); bn_bias = Tensor({1});
        bn_mean = Tensor({1}); bn_var = Tensor({1});
    }

    Tensor forward(const Tensor& input);
};

class Network {
public:
    Network(const NetworkConfig& config = NetworkConfig());
    ~Network();

    Tensor forward(const Tensor& input);
    std::pair<Tensor, Tensor> forward_policy_value(const Tensor& input);

    void backward(const Tensor& input, const Tensor& policy_target, const Tensor& value_target);
    void update_weights(float lr);

    void save(const std::string& path) const;
    void load(const std::string& path);

    void set_training_mode(bool training) { training_ = training; }

    const NetworkConfig& config() const { return config_; }

    static Tensor batch_norm(const Tensor& input, const Tensor& weight, const Tensor& bias,
                             const Tensor& mean, const Tensor& var, bool training);
    static Tensor relu(const Tensor& input);
    static Tensor softmax(const Tensor& input);

private:
    NetworkConfig config_;
    bool training_ = false;

    ConvLayer input_conv_;
    std::vector<ResidualBlock> residual_blocks_;
    PolicyHead policy_head_;
    ValueHead value_head_;

    Tensor input_cache_;
    std::vector<Tensor> residual_caches_;

    Tensor policy_logits_;
    Tensor value_output_;

    Tensor grad_input_;
    std::vector<Tensor> grad_residuals_;
    Tensor grad_policy_;
    Tensor grad_value_;

    void init_weights();
    Tensor conv2d(const Tensor& input, const ConvLayer& layer);

    Tensor cross_entropy_loss(const Tensor& logits, const Tensor& targets);
    Tensor mse_loss(const Tensor& pred, const Tensor& target);
};

Tensor position_to_tensor(const Position& pos, Color side);
Tensor position_to_tensor(const std::string& fen, Color side);

} // namespace neural

} // namespace chess