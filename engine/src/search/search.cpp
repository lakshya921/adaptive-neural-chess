#include "chess/search.h"
#include "chess/board.h"
#include "chess/movegen.h"
#include "chess/evaluate.h"
#include "chess/transposition.h"
#include "chess/neural/network.h"
#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>

namespace chess {

constexpr int MATE_SCORE = 30000;
constexpr int INF = 32000;
constexpr int DRAW_SCORE = 0;

static const int PIECE_VALUES[6] = { 100, 320, 330, 500, 900, 20000 };

Search::Search() {
    TranspositionTable::init(options_.hash_size);
    NeuralNetwork::init();
}

Search::~Search() {
    TranspositionTable::cleanup();
    NeuralNetwork::cleanup();
}

void Search::set_position(const Board& board) {
    board_ = board;
}

void Search::set_limits(const SearchLimits& limits) {
    limits_ = limits;
}

void Search::set_options(const SearchOptions& options) {
    options_ = options;
    if (options_.clear_hash) clear_hash();
    TranspositionTable::resize(options_.hash_size);
}

void Search::set_callback(std::function<void(const SearchInfo&)> callback) {
    callback_ = callback;
}

void Search::clear_hash() {
    TranspositionTable::clear();
}

Move Search::search() {
    stopped_ = false;
    nodes_ = 0;
    start_time_ = std::chrono::steady_clock::now();
    info_ = SearchInfo();
    info_.stopped = false;

    if (board_.game_result() != GameResult::Ongoing) {
        return Move();
    }

    iterative_deepening();

    info_.stopped = true;
    if (callback_) callback_(info_);
    return info_.best_move;
}

void Search::stop() {
    stopped_ = true;
}

void Search::iterative_deepening() {
    int alpha = -INF, beta = INF;
    Move best_move = Move();
    std::vector<Move> pv;

    for (int depth = 1; depth <= limits_.max_depth && !stopped_; ++depth) {
        int score = alpha_beta(alpha, beta, depth, 0, true, &best_move);

        if (stopped_) break;

        if (score <= alpha || score >= beta) {
            alpha = -INF;
            beta = INF;
            score = alpha_beta(alpha, beta, depth, 0, true, &best_move);
            if (stopped_) break;
        }

        alpha = score - 50;
        beta = score + 50;

        info_.depth = depth;
        info_.score = score;
        info_.best_move = best_move;
        info_.nodes = nodes_;
        info_.time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_time_).count();
        if (info_.time_ms > 0)
            info_.nps = nodes_ * 1000 / info_.time_ms;
        info_.hashfull = TranspositionTable::hashfull();

        if (callback_) callback_(info_);

        if (time_up()) break;

        if (abs(score) > MATE_SCORE - 1000) break;
    }
}

int Search::alpha_beta(int alpha, int beta, int depth, int ply, bool null_move, Move* pv) {
    if (stopped_) return 0;
    nodes_++;

    if (ply >= MAX_PLY) return evaluate();

    Key hash = board_.hash();
    TTEntry* entry = TranspositionTable::probe(hash);

    if (entry && entry->depth >= depth && entry->move != Move()) {
        int tt_score = entry->score;
        if (tt_score > MATE_SCORE - 1000) tt_score -= ply;
        else if (tt_score < -MATE_SCORE + 1000) tt_score += ply;

        if (entry->bound == Bound::Exact) return tt_score;
        if (entry->bound == Bound::Lower && tt_score >= beta) return tt_score;
        if (entry->bound == Bound::Upper && tt_score <= alpha) return tt_score;
    }

    bool in_check = board_.in_check();
    if (in_check) depth++;

    if (depth <= 0) return quiescence(alpha, beta, ply);

    MoveList moves;
    board_.generate_legal_moves(moves);

    if (moves.empty()) {
        return in_check ? -MATE_SCORE + ply : DRAW_SCORE;
    }

    int best_score = -INF;
    Move best_move = Move();
    int legal_count = 0;

    int tt_move = entry ? entry->move.data : 0;
    int killer1 = TranspositionTable::killer_move(ply, 0);
    int killer2 = TranspositionTable::killer_move(ply, 1);

    for (int i = 0; i < moves.count; ++i) {
        Move move = moves[i];
        int move_score = 0;

        if (move.data == tt_move) move_score = 10000;
        else if (move.is_capture()) {
            PieceType victim = board_.piece_on(move.to());
            PieceType attacker = board_.piece_on(move.from());
            move_score = 5000 + PIECE_VALUES[piece_index(victim)] - PIECE_VALUES[piece_index(attacker)];
        } else if (move.data == killer1) move_score = 3000;
        else if (move.data == killer2) move_score = 2000;
        else move_score = TranspositionTable::history_score(board_.side_to_move(), move.from(), move.to());

        moves.moves[i].data = (move.data & 0xFFF) | (move_score << 12);
    }

    std::sort(moves.moves, moves.moves + moves.count,
        [](Move a, Move b) { return (a.data >> 12) > (b.data >> 12); });

    for (int i = 0; i < moves.count; ++i) {
        Move move = moves[i];
        move.data &= 0xFFF;

        board_.do_move(move);
        legal_count++;

        int score;
        if (legal_count > 3 && depth >= 3 && !in_check && !move.is_capture() && !move.is_promotion()) {
            int reduced_depth = depth - 1 - (legal_count > 6 ? 1 : 0);
            score = -alpha_beta(-alpha - 1, -alpha, reduced_depth, ply + 1, false, nullptr);
            if (score > alpha) {
                score = -alpha_beta(-beta, -alpha, depth - 1, ply + 1, false, nullptr);
            }
        } else {
            score = -alpha_beta(-beta, -alpha, depth - 1, ply + 1, false, nullptr);
        }

        board_.unmake_move(move);

        if (stopped_) return 0;

        if (score > best_score) {
            best_score = score;
            best_move = move;
            if (pv) *pv = move;

            if (score > alpha) {
                alpha = score;
                if (alpha >= beta) {
                    if (!move.is_capture()) {
                        TranspositionTable::add_killer(ply, move);
                        TranspositionTable::add_history(board_.side_to_move(), move.from(), move.to(), depth);
                    }
                    break;
                }
            }
        }
    }

    Bound bound = Bound::Exact;
    if (best_score <= -INF + 100) bound = Bound::Upper;
    else if (best_score >= INF - 100) bound = Bound::Lower;

    int tt_score = best_score;
    if (tt_score > MATE_SCORE - 1000) tt_score += ply;
    else if (tt_score < -MATE_SCORE + 1000) tt_score -= ply;

    TranspositionTable::store(hash, tt_score, bound, depth, best_move, ply);

    return best_score;
}

int Search::quiescence(int alpha, int beta, int ply) {
    if (stopped_) return 0;
    nodes_++;

    int score = evaluate();
    if (score >= beta) return score;
    if (score > alpha) alpha = score;

    MoveList moves;
    generate_captures(board_.pos_, moves);

    for (int i = 0; i < moves.count; ++i) {
        Move move = moves[i];
        if (move.is_promotion() && move.promotion_type() != PieceType::Queen) continue;

        board_.do_move(move);
        int s = -quiescence(-beta, -alpha, ply + 1);
        board_.unmake_move(move);

        if (stopped_) return 0;
        if (s >= beta) return s;
        if (s > alpha) alpha = s;
    }

    return alpha;
}

int Search::evaluate() {
    if (options_.use_nnue) {
        return NNUE::evaluate(board_.pos_, board_.side_to_move());
    } else if (options_.use_nn) {
        return NeuralNetwork::evaluate(board_.pos_);
    }
    return evaluate_classic(board_.pos_, board_.side_to_move());
}

bool Search::time_up() const {
    if (limits_.infinite) return false;
    if (limits_.movetime > 0) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_time_).count();
        return elapsed >= limits_.movetime;
    }
    if (limits_.time_left > 0) {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_time_).count();
        int target = limits_.time_left / std::max(1, limits_.moves_to_go) - 50;
        return elapsed >= target;
    }
    if (limits_.max_nodes > 0 && nodes_ >= limits_.max_nodes) return true;
    return false;
}

int Search::score_to_uci(int score) const {
    if (score > MATE_SCORE - 1000) return 100000 + (MATE_SCORE - score);
    if (score < -MATE_SCORE + 1000) return -100000 - (MATE_SCORE + score);
    return score;
}

} // namespace chess