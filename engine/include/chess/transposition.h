#pragma once
#include "types.h"
#include <vector>
#include <atomic>

namespace chess {

enum class Bound : uint8_t { Exact = 0, Lower = 1, Upper = 2 };

struct TTEntry {
    Key key = 0;
    int score = 0;
    uint16_t move = 0;
    uint8_t depth = 0;
    Bound bound = Bound::Exact;
    uint8_t generation = 0;
};

class TranspositionTable {
public:
    static void init(size_t mb);
    static void resize(size_t mb);
    static void clear();
    static void cleanup();

    static TTEntry* probe(Key key);
    static void store(Key key, int score, Bound bound, int depth, Move move, int ply);

    static int hashfull();
    static int killer_move(int ply, int idx);
    static void add_killer(int ply, Move move);
    static int history_score(Color c, Square from, Square to);
    static void add_history(Color c, Square from, Square to, int depth);

    static uint64_t size() { return table_size_; }

private:
    static std::vector<TTEntry> table_;
    static size_t table_size_;
    static std::atomic<uint8_t> generation_;
    static int killer_moves_[MAX_PLY][2];
    static int history_[2][64][64];
};

} // namespace chess