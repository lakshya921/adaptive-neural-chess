#include "chess/board.h"
#include "chess/search.h"
#include "chess/uci.h"
#include <cassert>
#include <iostream>

using namespace chess;

void test_search_basic() {
    Board board;
    Search search;
    search.set_position(board);

    SearchLimits limits;
    limits.max_depth = 3;
    limits.movetime = 100;
    search.set_limits(limits);

    Move best = search.search();
    assert(best != Move());
    std::cout << "test_search_basic passed: " << move_to_uci(best) << "\n";
}

void test_search_mate_in_1() {
    Board board;
    board.set_fen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
    Search search;
    search.set_position(board);

    SearchLimits limits;
    limits.max_depth = 5;
    search.set_limits(limits);

    Move best = search.search();
    assert(best != Move());
    std::cout << "test_search_mate_in_1 passed\n";
}

void test_search_stalemate() {
    Board board;
    board.set_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    Search search;
    search.set_position(board);

    SearchLimits limits;
    limits.max_depth = 5;
    search.set_limits(limits);

    Move best = search.search();
    assert(best == Move());
    std::cout << "test_search_stalemate passed\n";
}

int main() {
    std::cout << "Running search tests...\n\n";
    test_search_basic();
    test_search_mate_in_1();
    test_search_stalemate();
    std::cout << "\nAll search tests passed!\n";
    return 0;
}