#pragma once
#include "types.h"

namespace chess {

int evaluate_classic(const Position& pos, Color side);

namespace NNUE {
    void init();
    void cleanup();
    int evaluate(const Position& pos, Color side);
    void update_weights(const float* weights, size_t size);
}

} // namespace chess