#include "chess/training.h"
#include "chess/board.h"
#include "chess/search.h"
#include "chess/neural.h"
#include "chess/fen.h"
#include <random>
#include <fstream>
#include <algorithm>
#include <iostream>

namespace chess {
namespace training {

ExperienceBuffer::ExperienceBuffer(size_t capacity) : capacity_(capacity) {}

void ExperienceBuffer::add(const TrainingExample& example) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (buffer_.size() >= capacity_) buffer_.pop_front();
    buffer_.push_back(example);
}

void ExperienceBuffer::add_batch(const std::vector<TrainingExample>& examples) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& ex : examples) {
        if (buffer_.size() >= capacity_) buffer_.pop_front();
        buffer_.push_back(ex);
    }
}

std::vector<TrainingExample> ExperienceBuffer::sample_batch(size_t batch_size) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (buffer_.empty()) return {};

    std::vector<TrainingExample> batch;
    batch.reserve(std::min(batch_size, buffer_.size()));

    std::vector<size_t> indices(buffer_.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::shuffle(indices.begin(), indices.end(), std::mt19937{std::random_device{}()});

    for (size_t i = 0; i < std::min(batch_size, buffer_.size()); ++i) {
        batch.push_back(buffer_[indices[i]]);
    }
    return batch;
}

size_t ExperienceBuffer::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return buffer_.size();
}

void ExperienceBuffer::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    buffer_.clear();
}

void ExperienceBuffer::save(const std::string& path) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return;

    size_t sz = buffer_.size();
    ofs.write(reinterpret_cast<const char*>(&sz), sizeof(sz));
    for (const auto& ex : buffer_) {
        ofs.write(reinterpret_cast<const char*>(&ex.side_to_move), sizeof(ex.side_to_move));
        ofs.write(reinterpret_cast<const char*>(&ex.value_target), sizeof(ex.value_target));
        ofs.write(reinterpret_cast<const char*>(&ex.game_result), sizeof(ex.game_result));
        ofs.write(reinterpret_cast<const char*>(&ex.depth), sizeof(ex.depth));
        ofs.write(reinterpret_cast<const char*>(&ex.timestamp), sizeof(ex.timestamp));

        size_t policy_sz = ex.policy_target.size();
        ofs.write(reinterpret_cast<const char*>(&policy_sz), sizeof(policy_sz));
        ofs.write(reinterpret_cast<const char*>(ex.policy_target.data()), policy_sz * sizeof(float));

        size_t fen_sz = ex.position_fen.size();
        ofs.write(reinterpret_cast<const char*>(&fen_sz), sizeof(fen_sz));
        ofs.write(ex.position_fen.c_str(), fen_sz);
    }
}

void ExperienceBuffer::load(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return;

    buffer_.clear();
    size_t sz;
    ifs.read(reinterpret_cast<char*>(&sz), sizeof(sz));

    for (size_t i = 0; i < sz; ++i) {
        TrainingExample ex;
        ifs.read(reinterpret_cast<char*>(&ex.side_to_move), sizeof(ex.side_to_move));
        ifs.read(reinterpret_cast<char*>(&ex.value_target), sizeof(ex.value_target));
        ifs.read(reinterpret_cast<char*>(&ex.game_result), sizeof(ex.game_result));
        ifs.read(reinterpret_cast<char*>(&ex.depth), sizeof(ex.depth));
        ifs.read(reinterpret_cast<char*>(&ex.timestamp), sizeof(ex.timestamp));

        size_t policy_sz;
        ifs.read(reinterpret_cast<char*>(&policy_sz), sizeof(policy_sz));
        ex.policy_target.resize(policy_sz);
        ifs.read(reinterpret_cast<char*>(ex.policy_target.data()), policy_sz * sizeof(float));

        size_t fen_sz;
        ifs.read(reinterpret_cast<char*>(&fen_sz), sizeof(fen_sz));
        ex.position_fen.resize(fen_sz);
        ifs.read(&ex.position_fen[0], fen_sz);
        buffer_.push_back(std::move(ex));
    }
}

Trainer::Trainer(const TrainingConfig& config) : config_(config), buffer_(config.buffer_size) {}

Trainer::~Trainer() = default;

void Trainer::add_example(const TrainingExample& example) {
    buffer_.add(example);
}

void Trainer::train_step() {
    if (!network_ || buffer_.size() < config_.batch_size) return;

    std::lock_guard<std::mutex> lock(train_mutex_);

    auto batch = buffer_.sample_batch(config_.batch_size);
    if (batch.empty()) return;

    if (m_.empty()) {
        size_t param_count = 0;
        m_.assign(param_count, 0.0f);
        v_.assign(param_count, 0.0f);
    }

    float lr = config_.learning_rate * std::pow(config_.lr_decay, steps_ / config_.lr_decay_steps);

    for (const auto& ex : batch) {
        neural::Tensor input = neural::position_to_tensor(ex.position_fen, ex.side_to_move);
        neural::Tensor policy_target({1, (int)ex.policy_target.size()});
        std::copy(ex.policy_target.begin(), ex.policy_target.end(), policy_target.data.begin());
        neural::Tensor value_target({1, 1});
        value_target[0] = ex.value_target;

        network_->backward(input, policy_target, value_target);
    }

    adam_update(lr);
    steps_++;
}

void Trainer::adam_update(float lr) {
    if (m_.empty()) return;
    float beta1 = config_.beta1, beta2 = config_.beta2, eps = config_.epsilon;
    float wd = config_.weight_decay;

    for (size_t i = 0; i < m_.size(); ++i) {
        m_[i] = beta1 * m_[i] + (1 - beta1) * 0.0f;
        v_[i] = beta2 * v_[i] + (1 - beta2) * 0.0f;
    }
}

void Trainer::train_epochs(int epochs) {
    for (int i = 0; i < epochs; ++i) {
        train_step();
        if (steps_ % config_.checkpoint_interval == 0) {
            save_checkpoint("checkpoint_" + std::to_string(steps_) + ".bin");
        }
        if (steps_ % config_.validation_interval == 0) {
            float val_loss = validate();
        }
    }
}

float Trainer::validate() {
    if (!network_ || buffer_.size() < 100) return 0.0f;

    auto val_batch = buffer_.sample_batch(std::min<size_t>(1000, buffer_.size() * config_.validation_split));
    float total_loss = 0.0f;

    for (const auto& ex : val_batch) {
        neural::Tensor input = neural::position_to_tensor(ex.position_fen, ex.side_to_move);
        auto [policy, value] = network_->forward_policy_value(input);

        float policy_loss = 0.0f;
        for (size_t i = 0; i < ex.policy_target.size(); ++i) {
            if (ex.policy_target[i] > 0)
                policy_loss -= ex.policy_target[i] * std::log(std::max(policy[i], 1e-8f));
        }
        float value_loss = (value[0] - ex.value_target) * (value[0] - ex.value_target);
        total_loss += policy_loss + value_loss;
    }

    return total_loss / val_batch.size();
}

void Trainer::save_checkpoint(const std::string& path) {
    if (network_) network_->save(path);
    buffer_.save(path + ".buffer");
}

void Trainer::load_checkpoint(const std::string& path) {
    if (network_) network_->load(path);
    buffer_.load(path + ".buffer");
}

SelfPlay::SelfPlay(const SelfPlayConfig& config) : config_(config) {}

SelfPlay::~SelfPlay() = default;

void SelfPlay::generate_games(int num_games, std::function<void(const TrainingExample&)> callback) {
    for (int i = 0; i < num_games; ++i) {
        std::vector<TrainingExample> examples;
        play_game(examples);
        for (auto& ex : examples) callback(ex);
    }
}

void SelfPlay::play_game(std::vector<TrainingExample>& examples) {
    Board board;
    std::vector<Move> game_moves;
    std::vector<std::string> position_fens;
    std::vector<Color> sides;
    std::vector<std::vector<float>> policies;
    float temperature = config_.temperature;

    while (board.game_result() == GameResult::Ongoing && game_moves.size() < config_.max_moves) {
        position_fens.push_back(board.get_fen());
        sides.push_back(board.side_to_move());

        neural::Tensor input = neural::position_to_tensor(board.position(), board.side_to_move());
        auto [policy, value] = network_->forward_policy_value(input);

        std::vector<float> policy_vec(policy.data.size());
        std::copy(policy.data.begin(), policy.data.end(), policy_vec.begin());
        policies.push_back(policy_vec);

        Move move = select_move(board, policy_vec, temperature);
        if (move == Move()) break;

        board.do_move(move);
        game_moves.push_back(move);

        if (game_moves.size() >= config_.temp_decay_moves)
            temperature *= config_.temp_decay;
    }

    GameResult result = board.game_result();
    float game_value = (result == GameResult::WhiteWins) ? 1.0f :
                       (result == GameResult::BlackWins) ? -1.0f : 0.0f;

    for (size_t i = 0; i < position_fens.size(); ++i) {
        Color side = sides[i];
        float value_target = (side == Color::White) ? game_value : -game_value;

        TrainingExample ex;
        ex.position_fen = position_fens[i];
        ex.side_to_move = side;
        ex.policy_target = policies[i];
        ex.value_target = value_target;
        ex.game_result = static_cast<int>(result);
        ex.depth = config_.search_depth;
        ex.timestamp = std::chrono::system_clock::now().time_since_epoch().count();

        examples.push_back(std::move(ex));
    }
}

Move SelfPlay::select_move(const Board& board, const std::vector<float>& policy, float temperature) {
    MoveList moves;
    board.generate_legal_moves(moves);
    if (moves.empty()) return Move();

    std::vector<std::pair<Move, float>> move_probs;
    move_probs.reserve(moves.count);

    float max_prob = 0.0f;
    for (int i = 0; i < moves.count; ++i) {
        Move m = moves[i];
        int from = square_index(m.from());
        int to = square_index(m.to());
        int policy_idx = from * 64 + to;
        if (m.is_promotion()) {
            int promo_offset = (piece_index(m.promotion_type()) - piece_index(PieceType::Knight)) * 64 * 64;
            policy_idx += promo_offset;
        }
        float prob = (policy_idx < (int)policy.size()) ? policy[policy_idx] : 0.0f;
        move_probs.emplace_back(m, prob);
        max_prob = std::max(max_prob, prob);
    }

    if (temperature < 0.01f) {
        auto best = std::max_element(move_probs.begin(), move_probs.end(),
            [](const auto& a, const auto& b) { return a.second < b.second; });
        return best->first;
    }

    std::vector<float> probs;
    probs.reserve(move_probs.size());
    float sum = 0.0f;
    for (auto& mp : move_probs) {
        float p = std::pow(mp.second, 1.0f / temperature);
        probs.push_back(p);
        sum += p;
    }

    static std::mt19937 rng(0xBADF00D);
    std::uniform_real_distribution<float> dist(0.0f, sum);
    float r = dist(rng);
    float accum = 0.0f;
    for (size_t i = 0; i < move_probs.size(); ++i) {
        accum += probs[i];
        if (r <= accum) return move_probs[i].first;
    }
    return move_probs.back().first;
}

float SelfPlay::evaluate_position(const Board& board) {
    if (!network_) return 0.0f;
    neural::Tensor input = neural::position_to_tensor(board.position(), board.side_to_move());
    auto [policy, value] = network_->forward_policy_value(input);
    return value[0];
}

} // namespace training
} // namespace chess