#pragma once
#include "types.h"
#include "neural.h"
#include "board.h"
#include <vector>
#include <deque>
#include <mutex>
#include <atomic>
#include <thread>
#include <functional>
#include <string>

namespace chess {

namespace training {

struct TrainingExample {
    std::string position_fen;
    Color side_to_move;
    std::vector<float> policy_target;
    float value_target;
    int game_result;
    int depth;
    uint64_t timestamp;
};

struct TrainingConfig {
    size_t buffer_size = 100000;
    size_t batch_size = 256;
    int epochs = 1;
    float learning_rate = 0.001f;
    float lr_decay = 0.99;
    int lr_decay_steps = 1000;
    float weight_decay = 1e-4f;
    float beta1 = 0.9f;
    float beta2 = 0.999f;
    float epsilon = 1e-8f;
    int checkpoint_interval = 100;
    int validation_interval = 50;
    float validation_split = 0.1f;
};

struct SelfPlayConfig {
    int num_games = 100;
    int max_moves = 200;
    float temperature = 1.0f;
    float temp_decay = 0.99;
    int temp_decay_moves = 30;
    int search_depth = 10;
    int search_nodes = 800;
    bool use_dirichlet = true;
    float dirichlet_alpha = 0.3f;
    float dirichlet_epsilon = 0.25f;
};

class ExperienceBuffer {
public:
    ExperienceBuffer(size_t capacity);
    void add(const TrainingExample& example);
    void add_batch(const std::vector<TrainingExample>& examples);
    std::vector<TrainingExample> sample_batch(size_t batch_size);
    size_t size() const;
    void clear();
    void save(const std::string& path) const;
    void load(const std::string& path);

private:
    std::deque<TrainingExample> buffer_;
    size_t capacity_;
    mutable std::mutex mutex_;
};

class Trainer {
public:
    Trainer(const TrainingConfig& config = TrainingConfig());
    ~Trainer();

    void add_example(const TrainingExample& example);
    void train_step();
    void train_epochs(int epochs);
    float validate();

    void set_network(std::shared_ptr<neural::Network> net) { network_ = net; }
    void set_config(const TrainingConfig& config) { config_ = config; }

    size_t buffer_size() const { return buffer_.size(); }
    int training_steps() const { return steps_; }

    void save_checkpoint(const std::string& path);
    void load_checkpoint(const std::string& path);

private:
    TrainingConfig config_;
    ExperienceBuffer buffer_;
    std::shared_ptr<neural::Network> network_;
    std::atomic<int> steps_{0};
    std::vector<float> m_, v_;
    std::mutex train_mutex_;

    void adam_update(float lr);
};

class SelfPlay {
public:
    SelfPlay(const SelfPlayConfig& config = SelfPlayConfig());
    ~SelfPlay();

    void generate_games(int num_games, std::function<void(const TrainingExample&)> callback);
    void play_game(std::vector<TrainingExample>& examples);

    void set_network(std::shared_ptr<neural::Network> net) { network_ = net; }
    void set_search_depth(int depth) { config_.search_depth = depth; }
    void set_search_nodes(int nodes) { config_.search_nodes = nodes; }

private:
    SelfPlayConfig config_;
    std::shared_ptr<neural::Network> network_;
    std::mutex mutex_;

    Move select_move(const Board& board, const std::vector<float>& policy, float temperature);
    float evaluate_position(const Board& board);
};

} // namespace training

} // namespace chess