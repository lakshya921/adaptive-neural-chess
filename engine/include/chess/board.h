#pragma once

#include "types.h"
#include <array>
#include <string>
#include <optional>

namespace chess {

class Board {
public:
    Board() { reset(); }

    void reset();
    void set_fen(const std::string& fen);
    std::string get_fen() const;

    bool make_move(Move move);
    void unmake_move(Move move);
    void do_move(Move move);
    void undo_move(Move move);
    bool is_legal(Move move) const;
    void generate_legal_moves(MoveList& list) const;
    bool in_check(Color c = Color::None) const;
    bool is_checkmate() const;
    bool is_stalemate() const;
    bool is_draw() const;
    GameResult game_result() const;

    U64 pieces(Color c, PieceType pt) const { return pos_.pieces[color_index(c)][piece_index(pt)]; }
    U64 occupied(Color c) const { return pos_.occupied[color_index(c)]; }
    U64 all_occupied() const { return pos_.all_occupied; }
    Color side_to_move() const { return pos_.side_to_move; }
    uint8_t castle_rights() const { return pos_.castle_rights; }
    Square ep_square() const { return pos_.ep_square; }
    int halfmove_clock() const { return pos_.halfmove_clock; }
    int fullmove_number() const { return pos_.fullmove_number; }
    Key hash() const { return pos_.hash; }
    Key pawn_hash() const { return pos_.pawn_hash; }
    const Position& position() const { return pos_; }
    Position& position() { return pos_; }

    PieceType piece_on(Square s) const;
    Color color_on(Square s) const;
    int material_count(Color c) const;
    int piece_count(Color c, PieceType pt) const;

    static Board from_fen(const std::string& fen);

    friend void parse_fen(const std::string& fen, Board& board);
    friend std::string generate_fen(const Board& board);

private:
    Position pos_;
    struct UndoInfo {
        Move move;
        PieceType captured;
        Square ep_square;
        uint8_t castle_rights;
        int halfmove_clock;
        Key hash;
        Key pawn_hash;
    };
    UndoInfo undo_stack_[MAX_PLY];
    int ply_ = 0;

    void update_hash();
    void update_occupied();
    void add_piece(Color c, PieceType pt, Square s);
    void remove_piece(Color c, PieceType pt, Square s);
    void move_piece(Color c, PieceType pt, Square from, Square to);
    bool is_attacked(Square s, Color by) const;
    bool gives_check(Move move) const;
};

inline bool Board::in_check(Color c) const {
    Color side = c == Color::None ? pos_.side_to_move : c;
    Square king_sq = Square(lsb(pos_.pieces[color_index(side)][piece_index(PieceType::King)]));
    return is_attacked(king_sq, ~side);
}

} // namespace chess