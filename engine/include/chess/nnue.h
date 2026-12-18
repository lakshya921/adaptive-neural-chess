#pragma once
#include "types.h"
#include <array>
#include <vector>

namespace chess {

namespace NNUE {
    constexpr int INPUT_DIM = 768;
    constexpr int HIDDEN_DIM = 256;
    constexpr int OUTPUT_DIM = 1;

    struct Accumulator {
        alignas(64) int16_t values[2][HIDDEN_DIM];
        bool computed[2] = {false, false};
    };

    struct Layer {
        std::vector<int16_t> weights;
        std::vector<int16_t> biases;
        int input_dim, output_dim;
    };

    struct Network {
        Layer input_layer;
        Layer output_layer;
        Accumulator accumulator;
    };

    void init();
    void cleanup();
    int evaluate(const Position& pos, Color side);
    void update_accumulator(const Position& pos, Color side, Accumulator& acc, bool white_pov);
    int propagate(const Accumulator& acc, Color side);
    void train_step(const Position& pos, int target_score, float learning_rate);
    void save_weights(const std::string& path);
    void load_weights(const std::string& path);
    void set_weights(const float* weights, size_t size);
    const float* get_weights(size_t& size);
}

} // namespace chess