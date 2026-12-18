#pragma once
#include "types.h"
#include "board.h"
#include <atomic>
#include <chrono>
#include <functional>

namespace chess {

struct SearchLimits {
    int max_depth = 64;
    int max_nodes = 0;
    int movetime = 0;
    int time_left = 0;
    int increment = 0;
    int moves_to_go = 0;
    bool infinite = false;
    bool ponder = false;
};

struct SearchInfo {
    int depth = 0;
    int seldepth = 0;
    int score = 0;
    int nodes = 0;
    int nps = 0;
    int hashfull = 0;
    int tbhits = 0;
    int time_ms = 0;
    Move best_move = Move();
    Move ponder_move = Move();
    std::vector<Move> pv;
    bool stopped = false;
};

struct SearchOptions {
    bool use_nnue = true;
    bool use_nn = false;
    int contempt = 0;
    int skill_level = 20;
    int threads = 1;
    size_t hash_size = 16;
    bool clear_hash = false;
};

class Search {
public:
    Search();
    ~Search();

    void set_position(const Board& board);
    void set_limits(const SearchLimits& limits);
    void set_options(const SearchOptions& options);
    void set_callback(std::function<void(const SearchInfo&)> callback);

    Move search();
    void stop();
    void clear_hash();

    const SearchInfo& info() const { return info_; }
    uint64_t nodes_searched() const { return nodes_; }

private:
    Board board_;
    SearchLimits limits_;
    SearchOptions options_;
    SearchInfo info_;
    std::function<void(const SearchInfo&)> callback_;

    std::atomic<bool> stopped_{false};
    std::chrono::steady_clock::time_point start_time_;
    uint64_t nodes_ = 0;

    int alpha_beta(int alpha, int beta, int depth, int ply, bool null_move, Move* pv);
    int quiescence(int alpha, int beta, int ply);
    int evaluate();
    void iterative_deepening();
    void update_info(int depth, int score, const std::vector<Move>& pv);
    bool time_up() const;
    int score_to_uci(int score) const;
};

} // namespace chess