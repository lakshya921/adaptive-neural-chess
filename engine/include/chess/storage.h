#pragma once
#include "types.h"
#include "neural.h"
#include <string>
#include <vector>
#include <optional>

namespace chess {

namespace storage {

struct GameRecord {
    std::string pgn;
    std::string fen;
    std::vector<std::string> moves;
    GameResult result;
    int engine_depth;
    int engine_nodes;
    int game_duration_ms;
    uint64_t timestamp;
    int model_version;
    std::string player_id;
};

struct ModelCheckpoint {
    int version;
    std::vector<float> weights;
    size_t training_examples;
    int self_play_games;
    float validation_loss;
    uint64_t timestamp;
    std::string notes;
};

struct PlayerStats {
    std::string player_id;
    int games_played = 0;
    int wins = 0;
    int losses = 0;
    int draws = 0;
    int total_moves = 0;
    float avg_centipawn_loss = 0.0f;
    std::vector<std::string> weaknesses;
    uint64_t last_played;
};

struct TrainingStats {
    int total_examples = 0;
    int training_sessions = 0;
    int self_play_games = 0;
    int current_model_version = 0;
    float best_validation_loss = 1e9f;
    std::vector<std::pair<int, float>> loss_history;
    uint64_t last_training;
};

class Storage {
public:
    virtual ~Storage() = default;

    virtual bool save_game(const GameRecord& game) = 0;
    virtual std::vector<GameRecord> load_games(int limit = 1000) = 0;
    virtual bool save_model(const ModelCheckpoint& model) = 0;
    virtual std::optional<ModelCheckpoint> load_model(int version = -1) = 0;
    virtual std::vector<ModelCheckpoint> list_models() = 0;
    virtual bool save_player_stats(const PlayerStats& stats) = 0;
    virtual std::optional<PlayerStats> load_player_stats(const std::string& player_id) = 0;
    virtual bool save_training_stats(const TrainingStats& stats) = 0;
    virtual std::optional<TrainingStats> load_training_stats() = 0;
    virtual void clear() = 0;
};

std::unique_ptr<Storage> create_file_storage(const std::string& path);
std::unique_ptr<Storage> create_indexeddb_storage();

} // namespace storage

} // namespace chess