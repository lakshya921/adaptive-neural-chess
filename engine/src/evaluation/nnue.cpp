#include "chess/nnue.h"
#include "chess/types.h"
#include "chess/bitboard.h"
#include <random>
#include <fstream>
#include <algorithm>

namespace chess {

namespace NNUE {

static Network network_;
static bool initialized_ = false;

alignas(64) static int16_t input_weights_[INPUT_DIM][HIDDEN_DIM];
alignas(64) static int16_t input_biases_[HIDDEN_DIM];
alignas(64) static int16_t output_weights_[HIDDEN_DIM * 2];
alignas(64) static int16_t output_bias_[1];

static int feature_indices_[2][6][64];
static int num_features_ = 0;

void init_feature_indices() {
    num_features_ = 0;
    for (int c = 0; c < 2; ++c) {
        for (int pt = 0; pt < 6; ++pt) {
            for (int sq = 0; sq < 64; ++sq) {
                feature_indices_[c][pt][sq] = num_features_++;
            }
        }
    }
}

void init() {
    if (initialized_) return;
    init_feature_indices();

    std::mt19937 rng(0xFEEDFACE);
    std::uniform_int_distribution<int16_t> dist(-127, 127);

    for (int i = 0; i < INPUT_DIM; ++i) {
        for (int j = 0; j < HIDDEN_DIM; ++j) {
            input_weights_[i][j] = dist(rng);
        }
    }
    for (int j = 0; j < HIDDEN_DIM; ++j) {
        input_biases_[j] = dist(rng);
    }
    for (int j = 0; j < HIDDEN_DIM * 2; ++j) {
        output_weights_[j] = dist(rng);
    }
    output_bias_[0] = 0;

    initialized_ = true;
}

void cleanup() {
    initialized_ = false;
}

inline int clamp(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

inline int relu(int x) { return x > 0 ? x : 0; }

void update_accumulator(const Position& pos, Color side, Accumulator& acc, bool white_pov) {
    int perspective = white_pov ? 0 : 1;
    if (acc.computed[perspective]) return;

    for (int i = 0; i < HIDDEN_DIM; ++i) {
        acc.values[perspective][i] = input_biases_[i];
    }

    for (int c = 0; c < 2; ++c) {
        int piece_color = white_pov ? c : 1 - c;
        for (int pt = 0; pt < 6; ++pt) {
            U64 bb = pos.pieces[piece_color][pt];
            while (bb) {
                int sq = lsb(bb);
                int feature = feature_indices_[piece_color][pt][white_pov ? sq : 63 - sq];
                for (int i = 0; i < HIDDEN_DIM; ++i) {
                    acc.values[perspective][i] += input_weights_[feature][i];
                }
                bb &= bb - 1;
            }
        }
    }

    for (int i = 0; i < HIDDEN_DIM; ++i) {
        acc.values[perspective][i] = clamp(relu(acc.values[perspective][i]), 0, 127);
    }

    acc.computed[perspective] = true;
}

int propagate(const Accumulator& acc, Color side) {
    int perspective = (side == Color::White) ? 0 : 1;
    int sum = output_bias_[0];

    for (int i = 0; i < HIDDEN_DIM; ++i) {
        sum += acc.values[0][i] * output_weights_[i];
        sum += acc.values[1][i] * output_weights_[HIDDEN_DIM + i];
    }

    return sum / 16;
}

int evaluate(const Position& pos, Color side) {
    if (!initialized_) init();

    Accumulator& acc = network_.accumulator;
    update_accumulator(pos, side, acc, true);
    update_accumulator(pos, side, acc, false);
    return propagate(acc, side);
}

void train_step(const Position& pos, int target_score, float learning_rate) {
    Accumulator& acc = network_.accumulator;
    acc.computed[0] = acc.computed[1] = false;
    update_accumulator(pos, Color::White, acc, true);
    update_accumulator(pos, Color::White, acc, false);

    int prediction = propagate(acc, Color::White);
    int error = target_score - prediction;
    float lr = learning_rate / 16.0f;

    for (int i = 0; i < HIDDEN_DIM; ++i) {
        int grad = error * output_weights_[i];
        if (acc.values[0][i] > 0) {
            for (int c = 0; c < 2; ++c) {
                for (int pt = 0; pt < 6; ++pt) {
                    U64 bb = pos.pieces[c][pt];
                    while (bb) {
                        int sq = lsb(bb);
                        int feature = feature_indices_[c][pt][sq];
                        int delta = (int)(lr * grad * acc.values[0][i]);
                        input_weights_[feature][i] = clamp(input_weights_[feature][i] + delta, -32767, 32767);
                        bb &= bb - 1;
                    }
                }
            }
        }

        grad = error * output_weights_[HIDDEN_DIM + i];
        if (acc.values[1][i] > 0) {
            for (int c = 0; c < 2; ++c) {
                for (int pt = 0; pt < 6; ++pt) {
                    U64 bb = pos.pieces[c][pt];
                    while (bb) {
                        int sq = lsb(bb);
                        int feature = feature_indices_[c][pt][63 - sq];
                        int delta = (int)(lr * grad * acc.values[1][i]);
                        input_weights_[feature][i] = clamp(input_weights_[feature][i] + delta, -32767, 32767);
                        bb &= bb - 1;
                    }
                }
            }
        }
    }

    for (int i = 0; i < HIDDEN_DIM * 2; ++i) {
        int act = (i < HIDDEN_DIM) ? acc.values[0][i] : acc.values[1][i - HIDDEN_DIM];
        int delta = (int)(lr * error * act);
        output_weights_[i] = clamp(output_weights_[i] + delta, -32767, 32767);
    }

    int delta_bias = (int)(lr * error);
    output_bias_[0] = clamp(output_bias_[0] + delta_bias, -32767, 32767);
}

void save_weights(const std::string& path) {
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return;

    ofs.write(reinterpret_cast<const char*>(input_weights_), sizeof(input_weights_));
    ofs.write(reinterpret_cast<const char*>(input_biases_), sizeof(input_biases_));
    ofs.write(reinterpret_cast<const char*>(output_weights_), sizeof(output_weights_));
    ofs.write(reinterpret_cast<const char*>(output_bias_), sizeof(output_bias_));
}

void load_weights(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return;

    ifs.read(reinterpret_cast<char*>(input_weights_), sizeof(input_weights_));
    ifs.read(reinterpret_cast<char*>(input_biases_), sizeof(input_biases_));
    ifs.read(reinterpret_cast<char*>(output_weights_), sizeof(output_weights_));
    ifs.read(reinterpret_cast<char*>(output_bias_), sizeof(output_bias_));
}

void set_weights(const float* weights, size_t size) {
    size_t idx = 0;
    for (int i = 0; i < INPUT_DIM && idx < size; ++i) {
        for (int j = 0; j < HIDDEN_DIM && idx < size; ++j) {
            input_weights_[i][j] = clamp((int)(weights[idx++] * 127), -32767, 32767);
        }
    }
    for (int j = 0; j < HIDDEN_DIM && idx < size; ++j) {
        input_biases_[j] = clamp((int)(weights[idx++] * 127), -32767, 32767);
    }
    for (int j = 0; j < HIDDEN_DIM * 2 && idx < size; ++j) {
        output_weights_[j] = clamp((int)(weights[idx++] * 127), -32767, 32767);
    }
    if (idx < size) output_bias_[0] = clamp((int)(weights[idx++] * 127), -32767, 32767);
}

const float* get_weights(size_t& size) {
    static std::vector<float> weight_cache;
    weight_cache.clear();
    weight_cache.reserve(INPUT_DIM * HIDDEN_DIM + HIDDEN_DIM + HIDDEN_DIM * 2 + 1);

    for (int i = 0; i < INPUT_DIM; ++i)
        for (int j = 0; j < HIDDEN_DIM; ++j)
            weight_cache.push_back(input_weights_[i][j] / 127.0f);
    for (int j = 0; j < HIDDEN_DIM; ++j)
        weight_cache.push_back(input_biases_[j] / 127.0f);
    for (int j = 0; j < HIDDEN_DIM * 2; ++j)
        weight_cache.push_back(output_weights_[j] / 127.0f);
    weight_cache.push_back(output_bias_[0] / 127.0f);

    size = weight_cache.size();
    return weight_cache.data();
}

} // namespace NNUE

} // namespace chess