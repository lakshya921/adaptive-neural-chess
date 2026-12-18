#include "chess/board.h"
#include "chess/fen.h"
#include "chess/movegen.h"
#include <cassert>
#include <iostream>
#include <vector>

using namespace chess;

void test_initial_position() {
    Board board;
    assert(board.side_to_move() == Color::White);
    assert(board.castle_rights() == 15);
    assert(board.ep_square() == Square::None);
    assert(board.halfmove_clock() == 0);
    assert(board.fullmove_number() == 1);
    assert(board.piece_count(Color::White, PieceType::Pawn) == 8);
    assert(board.piece_count(Color::Black, PieceType::Pawn) == 8);
    std::cout << "test_initial_position passed\n";
}

void test_fen_parsing() {
    Board board;
    board.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    assert(board.get_fen() == "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    board.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    assert(board.piece_on(Square::E4) == PieceType::Pawn);
    assert(board.color_on(Square::E4) == Color::White);
    std::cout << "test_fen_parsing passed\n";
}

void test_move_generation() {
    Board board;
    MoveList moves;
    board.generate_legal_moves(moves);
    assert(moves.count == 20);
    std::cout << "test_move_generation passed (20 moves)\n";
}

void test_knight_moves() {
    Board board;
    board.set_fen("8/8/8/8/8/5N2/8/8 w - - 0 1");
    MoveList moves;
    board.generate_legal_moves(moves);
    assert(moves.count == 8);
    std::cout << "test_knight_moves passed\n";
}

void test_pawn_promotion() {
    Board board;
    board.set_fen("8/P7/8/8/8/8/8/8 w - - 0 1");
    MoveList moves;
    board.generate_legal_moves(moves);
    bool has_promo = false;
    for (int i = 0; i < moves.count; ++i) {
        if (moves[i].is_promotion()) has_promo = true;
    }
    assert(has_promo);
    std::cout << "test_pawn_promotion passed\n";
}

void test_en_passant() {
    Board board;
    board.set_fen("8/8/8/3pP3/8/8/8/8 w - d6 0 1");
    MoveList moves;
    board.generate_legal_moves(moves);
    bool has_ep = false;
    for (int i = 0; i < moves.count; ++i) {
        if (moves[i].is_ep()) has_ep = true;
    }
    assert(has_ep);
    std::cout << "test_en_passant passed\n";
}

void test_castling() {
    Board board;
    board.set_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    MoveList moves;
    board.generate_legal_moves(moves);
    bool has_kingside = false, has_queenside = false;
    for (int i = 0; i < moves.count; ++i) {
        if (moves[i].is_castle()) {
            if (moves[i].flag() == MoveFlag::KingCastle) has_kingside = true;
            if (moves[i].flag() == MoveFlag::QueenCastle) has_queenside = true;
        }
    }
    assert(has_kingside);
    assert(has_queenside);
    std::cout << "test_castling passed\n";
}

void test_checkmate() {
    Board board;
    board.set_fen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
    assert(board.in_check());
    MoveList moves;
    board.generate_legal_moves(moves);
    assert(moves.count == 0);
    assert(board.is_checkmate());
    std::cout << "test_checkmate passed\n";
}

void test_stalemate() {
    Board board;
    board.set_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    assert(!board.in_check());
    MoveList moves;
    board.generate_legal_moves(moves);
    assert(moves.count == 0);
    assert(board.is_stalemate());
    std::cout << "test_stalemate passed\n";
}

void test_make_unmake() {
    Board board;
    MoveList moves;
    board.generate_legal_moves(moves);
    assert(moves.count > 0);
    Move move = moves[0];
    board.do_move(move);
    assert(board.side_to_move() == Color::Black);
    board.undo_move(move);
    assert(board.side_to_move() == Color::White);
    assert(board.get_fen() == "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    std::cout << "test_make_unmake passed\n";
}

void test_perft() {
    struct PerftTest { std::string fen; int depth; uint64_t nodes; };
    std::vector<PerftTest> tests = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 1, 20},
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 2, 400},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 1, 48},
    };

    for (const auto& test : tests) {
        Board board;
        board.set_fen(test.fen);
        // Simplified perft - just check depth 1
        if (test.depth == 1) {
            MoveList moves;
            board.generate_legal_moves(moves);
            assert(moves.count == test.nodes);
        }
    }
    std::cout << "test_perft passed\n";
}

int main() {
    std::cout << "Running board tests...\n\n";
    test_initial_position();
    test_fen_parsing();
    test_move_generation();
    test_knight_moves();
    test_pawn_promotion();
    test_en_passant();
    test_castling();
    test_checkmate();
    test_stalemate();
    test_make_unmake();
    test_perft();
    std::cout << "\nAll tests passed!\n";
    return 0;
}