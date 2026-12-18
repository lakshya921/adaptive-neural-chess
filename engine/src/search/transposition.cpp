#include "chess/transposition.h"
#include <algorithm>

namespace chess {

std::vector<TTEntry> TranspositionTable::table_;
size_t TranspositionTable::table_size_ = 0;
std::atomic<uint8_t> TranspositionTable::generation_{0};
int TranspositionTable::killer_moves_[MAX_PLY][2] = {};
int TranspositionTable::history_[2][64][64] = {};

void TranspositionTable::init(size_t mb) {
    table_size_ = (mb * 1024 * 1024) / sizeof(TTEntry);
    table_size_ &= table_size_ - 1;
    table_.assign(table_size_, TTEntry());
    for (int i = 0; i < MAX_PLY; ++i) killer_moves_[i][0] = killer_moves_[i][1] = 0;
    for (int c = 0; c < 2; ++c)
        for (int f = 0; f < 64; ++f)
            for (int t = 0; t < 64; ++t)
                history_[c][f][t] = 0;
}

void TranspositionTable::resize(size_t mb) {
    if (mb * 1024 * 1024 / sizeof(TTEntry) == table_size_) return;
    cleanup();
    init(mb);
}

void TranspositionTable::clear() {
    std::fill(table_.begin(), table_.end(), TTEntry());
    generation_++;
    for (int i = 0; i < MAX_PLY; ++i) killer_moves_[i][0] = killer_moves_[i][1] = 0;
    for (int c = 0; c < 2; ++c)
        for (int f = 0; f < 64; ++f)
            for (int t = 0; t < 64; ++t)
                history_[c][f][t] = 0;
}

void TranspositionTable::cleanup() {
    table_.clear();
    table_size_ = 0;
}

TTEntry* TranspositionTable::probe(Key key) {
    size_t idx = key & (table_size_ - 1);
    TTEntry* entry = &table_[idx];
    if (entry->key == key) return entry;
    return nullptr;
}

void TranspositionTable::store(Key key, int score, Bound bound, int depth, Move move, int ply) {
    size_t idx = key & (table_size_ - 1);
    TTEntry* entry = &table_[idx];

    if (entry->key != key || depth >= entry->depth) {
        entry->key = key;
        entry->score = score;
        entry->move = move.data;
        entry->depth = std::min(depth, 255);
        entry->bound = bound;
        entry->generation = generation_.load();
    }
}

int TranspositionTable::hashfull() {
    int count = 0;
    int sample = std::min<int>(1000, table_size_);
    for (int i = 0; i < sample; ++i) {
        if (table_[i].key != 0) count++;
    }
    return count * 1000 / sample;
}

int TranspositionTable::killer_move(int ply, int idx) {
    if (ply >= 0 && ply < MAX_PLY && idx >= 0 && idx < 2)
        return killer_moves_[ply][idx];
    return 0;
}

void TranspositionTable::add_killer(int ply, Move move) {
    if (ply < 0 || ply >= MAX_PLY) return;
    if (killer_moves_[ply][0] != move.data) {
        killer_moves_[ply][1] = killer_moves_[ply][0];
        killer_moves_[ply][0] = move.data;
    }
}

int TranspositionTable::history_score(Color c, Square from, Square to) {
    int ci = color_index(c);
    int fi = square_index(from);
    int ti = square_index(to);
    return history_[ci][fi][ti];
}

void TranspositionTable::add_history(Color c, Square from, Square to, int depth) {
    int ci = color_index(c);
    int fi = square_index(from);
    int ti = square_index(to);
    int bonus = depth * depth;
    history_[ci][fi][ti] += bonus - history_[ci][fi][ti] * bonus / 4096;
    if (history_[ci][fi][ti] > 100000) {
        for (int c2 = 0; c2 < 2; ++c2)
            for (int f = 0; f < 64; ++f)
                for (int t = 0; t < 64; ++t)
                    history_[c2][f][t] >>= 1;
    }
}

} // namespace chess