#include "chess/neural.h"
#include "chess/board.h"
#include "chess/fen.h"
#include <cassert>
#include <iostream>

using namespace chess;
using namespace neural;

void test_network_creation() {
    NetworkConfig config;
    config.input_channels = 18;
    config.residual_blocks = 2;
    config.policy_head_size = 4672;

    Network net(config);
    assert(net.config().input_channels == 18);
    assert(net.config().residual_blocks == 2);
    std::cout << "test_network_creation passed\n";
}

void test_forward_pass() {
    NetworkConfig config;
    config.residual_blocks = 1;

    Network net(config);
    Board board;
    Tensor input = position_to_tensor(board.position(), Color::White);

    auto [policy, value] = net.forward_policy_value(input);
    assert(policy.shape[0] == 1);
    assert(value.shape[0] == 1);
    assert(value.shape[1] == 1);

    float sum = 0;
    for (float p : policy.data) sum += p;
    assert(std::abs(sum - 1.0f) < 0.01f);
    assert(value[0] >= -1.0f && value[0] <= 1.0f);

    std::cout << "test_forward_pass passed\n";
}

void test_position_tensor() {
    Board board;
    board.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    Tensor input = position_to_tensor(board.position(), Color::White);
    assert(input.shape[0] == 1);
    assert(input.shape[1] == 18);
    assert(input.shape[2] == 8);
    assert(input.shape[3] == 8);

    int white_pieces = 0, black_pieces = 0;
    for (float v : input.data) {
        if (v > 0) {
            if (&v < &input.data[6 * 64]) white_pieces++;
            else black_pieces++;
        }
    }
    assert(white_pieces == 16);
    assert(black_pieces == 16);

    std::cout << "test_position_tensor passed\n";
}

void test_save_load() {
    NetworkConfig config;
    config.residual_blocks = 1;
    Network net(config);

    const std::string path = "/tmp/test_network.bin";
    net.save(path);

    Network net2(config);
    net2.load(path);

    Board board;
    Tensor input = position_to_tensor(board.position(), Color::White);

    auto [policy1, value1] = net.forward_policy_value(input);
    auto [policy2, value2] = net2.forward_policy_value(input);

    for (size_t i = 0; i < policy1.data.size(); ++i) {
        assert(std::abs(policy1.data[i] - policy2.data[i]) < 1e-5);
    }
    assert(std::abs(value1[0] - value2[0]) < 1e-5);

    std::cout << "test_save_load passed\n";
}

void test_training_step() {
    NetworkConfig config;
    config.residual_blocks = 1;
    Network net(config);

    Board board;
    Tensor input = position_to_tensor(board.position(), Color::White);

    Tensor policy_target({1, 4672});
    policy_target[0] = 1.0f;

    Tensor value_target({1, 1});
    value_target[0] = 0.5f;

    net.backward(input, policy_target, value_target);
    net.update_weights(0.001f);

    std::cout << "test_training_step passed\n";
}

int main() {
    std::cout << "Running neural network tests...\n\n";
    test_network_creation();
    test_forward_pass();
    test_position_tensor();
    test_save_load();
    test_training_step();
    std::cout << "\nAll neural network tests passed!\n";
    return 0;
}