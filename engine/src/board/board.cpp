#include "chess/board.h"
#include "chess/bitboard.h"
#include "chess/fen.h"
#include "chess/movegen.h"
#include <algorithm>
#include <cctype>
#include <random>

namespace chess {

static Key zobrist_pieces[2][6][64];
static Key zobrist_castle[16];
static Key zobrist_ep[64];
static Key zobrist_side;
bool zobrist_initialized = false;

void init_zobrist() {
    if (zobrist_initialized) return;
    std::mt19937_64 rng(0xC0FFEE);
    for (int c = 0; c < 2; ++c)
        for (int pt = 0; pt < 6; ++pt)
            for (int s = 0; s < 64; ++s)
                zobrist_pieces[c][pt][s] = rng();
    for (int i = 0; i < 16; ++i) zobrist_castle[i] = rng();
    for (int i = 0; i < 64; ++i) zobrist_ep[i] = rng();
    zobrist_side = rng();
    zobrist_initialized = true;
}



void Board::reset() {
    init_zobrist();
    init_bitboard_tables();
    for (int c = 0; c < 2; ++c)
        for (int pt = 0; pt < 6; ++pt)
            pos_.pieces[c][pt] = 0;
    pos_.occupied[0] = pos_.occupied[1] = pos_.all_occupied = 0;
    pos_.side_to_move = Color::White;
    pos_.castle_rights = 15;
    pos_.ep_square = Square::None;
    pos_.halfmove_clock = 0;
    pos_.fullmove_number = 1;
    pos_.hash = 0;
    pos_.pawn_hash = 0;
    ply_ = 0;

    for (int f = 0; f < 8; ++f) {
        add_piece(Color::White, PieceType::Pawn, square_from_coords(f, 1));
        add_piece(Color::Black, PieceType::Pawn, square_from_coords(f, 6));
    }
    add_piece(Color::White, PieceType::Rook, Square::A1);
    add_piece(Color::White, PieceType::Knight, Square::B1);
    add_piece(Color::White, PieceType::Bishop, Square::C1);
    add_piece(Color::White, PieceType::Queen, Square::D1);
    add_piece(Color::White, PieceType::King, Square::E1);
    add_piece(Color::White, PieceType::Bishop, Square::F1);
    add_piece(Color::White, PieceType::Knight, Square::G1);
    add_piece(Color::White, PieceType::Rook, Square::H1);
    add_piece(Color::Black, PieceType::Rook, Square::A8);
    add_piece(Color::Black, PieceType::Knight, Square::B8);
    add_piece(Color::Black, PieceType::Bishop, Square::C8);
    add_piece(Color::Black, PieceType::Queen, Square::D8);
    add_piece(Color::Black, PieceType::King, Square::E8);
    add_piece(Color::Black, PieceType::Bishop, Square::F8);
    add_piece(Color::Black, PieceType::Knight, Square::G8);
    add_piece(Color::Black, PieceType::Rook, Square::H8);

    update_hash();
}

void Board::update_hash() {
    pos_.hash = 0;
    pos_.pawn_hash = 0;
    for (int c = 0; c < 2; ++c) {
        for (int pt = 0; pt < 6; ++pt) {
            U64 bb = pos_.pieces[c][pt];
            while (bb) {
                int s = lsb(bb);
                pos_.hash ^= zobrist_pieces[c][pt][s];
                if (pt == piece_index(PieceType::Pawn))
                    pos_.pawn_hash ^= zobrist_pieces[c][pt][s];
                bb &= bb - 1;
            }
        }
    }
    pos_.hash ^= zobrist_castle[pos_.castle_rights];
    if (pos_.ep_square != Square::None)
        pos_.hash ^= zobrist_ep[square_index(pos_.ep_square)];
    if (pos_.side_to_move == Color::Black)
        pos_.hash ^= zobrist_side;
}

void Board::update_occupied() {
    pos_.occupied[0] = pos_.occupied[1] = 0;
    for (int pt = 0; pt < 6; ++pt) {
        pos_.occupied[0] |= pos_.pieces[0][pt];
        pos_.occupied[1] |= pos_.pieces[1][pt];
    }
    pos_.all_occupied = pos_.occupied[0] | pos_.occupied[1];
}

void Board::add_piece(Color c, PieceType pt, Square s) {
    int ci = color_index(c), pti = piece_index(pt), si = square_index(s);
    pos_.pieces[ci][pti] |= SQUARE_BB[si];
    update_occupied();
}

void Board::remove_piece(Color c, PieceType pt, Square s) {
    int ci = color_index(c), pti = piece_index(pt), si = square_index(s);
    pos_.pieces[ci][pti] &= ~SQUARE_BB[si];
    update_occupied();
}

void Board::move_piece(Color c, PieceType pt, Square from, Square to) {
    int ci = color_index(c), pti = piece_index(pt);
    U64 from_bb = SQUARE_BB[square_index(from)];
    U64 to_bb = SQUARE_BB[square_index(to)];
    pos_.pieces[ci][pti] ^= from_bb | to_bb;
    update_occupied();
}

bool Board::make_move(Move move) {
    if (!is_legal(move)) return false;
    do_move(move);
    return true;
}

void Board::do_move(Move move) {
    UndoInfo& u = undo_stack_[ply_++];
    u.move = move;
    u.ep_square = pos_.ep_square;
    u.castle_rights = pos_.castle_rights;
    u.halfmove_clock = pos_.halfmove_clock;
    u.hash = pos_.hash;
    u.pawn_hash = pos_.pawn_hash;
    u.captured = PieceType::None;

    Square from = move.from();
    Square to = move.to();
    Color us = pos_.side_to_move;
    Color them = ~us;
    int us_i = color_index(us), them_i = color_index(them);

    PieceType moving_piece = piece_on(from);
    U64 from_bb = SQUARE_BB[square_index(from)];
    U64 to_bb = SQUARE_BB[square_index(to)];

    pos_.hash ^= zobrist_pieces[us_i][piece_index(moving_piece)][square_index(from)];
    pos_.hash ^= zobrist_pieces[us_i][piece_index(moving_piece)][square_index(to)];
    if (moving_piece == PieceType::Pawn) {
        pos_.pawn_hash ^= zobrist_pieces[us_i][piece_index(PieceType::Pawn)][square_index(from)];
        pos_.pawn_hash ^= zobrist_pieces[us_i][piece_index(PieceType::Pawn)][square_index(to)];
    }

    pos_.pieces[us_i][piece_index(moving_piece)] ^= from_bb | to_bb;

    if (move.is_capture()) {
        Square cap_sq = to;
        if (move.is_ep()) {
            cap_sq = Square(square_index(to) + (us == Color::White ? -8 : 8));
        }
        PieceType captured = piece_on(cap_sq);
        u.captured = captured;
        U64 cap_bb = SQUARE_BB[square_index(cap_sq)];
        pos_.hash ^= zobrist_pieces[them_i][piece_index(captured)][square_index(cap_sq)];
        if (captured == PieceType::Pawn)
            pos_.pawn_hash ^= zobrist_pieces[them_i][piece_index(PieceType::Pawn)][square_index(cap_sq)];
        pos_.pieces[them_i][piece_index(captured)] &= ~cap_bb;
        pos_.halfmove_clock = 0;
    } else {
        pos_.halfmove_clock++;
    }

    if (moving_piece == PieceType::Pawn) pos_.halfmove_clock = 0;

    if (move.is_promotion()) {
        PieceType promo = move.promotion_type();
        pos_.pieces[us_i][piece_index(PieceType::Pawn)] &= ~to_bb;
        pos_.hash ^= zobrist_pieces[us_i][piece_index(PieceType::Pawn)][square_index(to)];
        pos_.pawn_hash ^= zobrist_pieces[us_i][piece_index(PieceType::Pawn)][square_index(to)];
        pos_.pieces[us_i][piece_index(promo)] |= to_bb;
        pos_.hash ^= zobrist_pieces[us_i][piece_index(promo)][square_index(to)];
    }

    if (move.is_castle()) {
        if (move.flag() == MoveFlag::KingCastle) {
            Square rook_from = us == Color::White ? Square::H1 : Square::H8;
            Square rook_to = us == Color::White ? Square::F1 : Square::F8;
            pos_.pieces[us_i][piece_index(PieceType::Rook)] ^= SQUARE_BB[square_index(rook_from)] | SQUARE_BB[square_index(rook_to)];
            pos_.hash ^= zobrist_pieces[us_i][piece_index(PieceType::Rook)][square_index(rook_from)];
            pos_.hash ^= zobrist_pieces[us_i][piece_index(PieceType::Rook)][square_index(rook_to)];
        } else {
            Square rook_from = us == Color::White ? Square::A1 : Square::A8;
            Square rook_to = us == Color::White ? Square::D1 : Square::D8;
            pos_.pieces[us_i][piece_index(PieceType::Rook)] ^= SQUARE_BB[square_index(rook_from)] | SQUARE_BB[square_index(rook_to)];
            pos_.hash ^= zobrist_pieces[us_i][piece_index(PieceType::Rook)][square_index(rook_from)];
            pos_.hash ^= zobrist_pieces[us_i][piece_index(PieceType::Rook)][square_index(rook_to)];
        }
    }

    if (pos_.castle_rights) {
        pos_.hash ^= zobrist_castle[pos_.castle_rights];
        uint8_t old_rights = pos_.castle_rights;
        if (from == Square::E1) pos_.castle_rights &= ~(static_cast<uint8_t>(CastleRight::WhiteKing) | static_cast<uint8_t>(CastleRight::WhiteQueen));
        if (from == Square::E8) pos_.castle_rights &= ~(static_cast<uint8_t>(CastleRight::BlackKing) | static_cast<uint8_t>(CastleRight::BlackQueen));
        if (from == Square::A1 || to == Square::A1) pos_.castle_rights &= ~static_cast<uint8_t>(CastleRight::WhiteQueen);
        if (from == Square::H1 || to == Square::H1) pos_.castle_rights &= ~static_cast<uint8_t>(CastleRight::WhiteKing);
        if (from == Square::A8 || to == Square::A8) pos_.castle_rights &= ~static_cast<uint8_t>(CastleRight::BlackQueen);
        if (from == Square::H8 || to == Square::H8) pos_.castle_rights &= ~static_cast<uint8_t>(CastleRight::BlackKing);
        if (old_rights != pos_.castle_rights)
            pos_.hash ^= zobrist_castle[pos_.castle_rights];
    }

    if (pos_.ep_square != Square::None) {
        pos_.hash ^= zobrist_ep[square_index(pos_.ep_square)];
        pos_.ep_square = Square::None;
    }

    if (moving_piece == PieceType::Pawn && (square_index(to) ^ square_index(from)) == 16) {
        pos_.ep_square = Square(square_index(from) + (us == Color::White ? 8 : -8));
        pos_.hash ^= zobrist_ep[square_index(pos_.ep_square)];
    }

    pos_.side_to_move = them;
    pos_.hash ^= zobrist_side;

    if (us == Color::Black) pos_.fullmove_number++;

    update_occupied();
}

void Board::unmake_move(Move move) {
    --ply_;
    UndoInfo& u = undo_stack_[ply_];

    Square from = move.from();
    Square to = move.to();
    Color them = pos_.side_to_move;
    Color us = ~them;
    int us_i = color_index(us), them_i = color_index(them);

    PieceType moving_piece = piece_on(to);
    if (move.is_promotion()) moving_piece = PieceType::Pawn;

    U64 from_bb = SQUARE_BB[square_index(from)];
    U64 to_bb = SQUARE_BB[square_index(to)];

    pos_.pieces[us_i][piece_index(moving_piece)] ^= from_bb | to_bb;

    if (move.is_capture()) {
        Square cap_sq = to;
        if (move.is_ep()) cap_sq = Square(square_index(to) + (us == Color::White ? -8 : 8));
        pos_.pieces[them_i][piece_index(u.captured)] |= SQUARE_BB[square_index(cap_sq)];
    }

    if (move.is_promotion()) {
        pos_.pieces[us_i][piece_index(move.promotion_type())] &= ~to_bb;
        pos_.pieces[us_i][piece_index(PieceType::Pawn)] |= to_bb;
    }

    if (move.is_castle()) {
        if (move.flag() == MoveFlag::KingCastle) {
            Square rook_from = us == Color::White ? Square::F1 : Square::F8;
            Square rook_to = us == Color::White ? Square::H1 : Square::H8;
            pos_.pieces[us_i][piece_index(PieceType::Rook)] ^= SQUARE_BB[square_index(rook_from)] | SQUARE_BB[square_index(rook_to)];
        } else {
            Square rook_from = us == Color::White ? Square::D1 : Square::D8;
            Square rook_to = us == Color::White ? Square::A1 : Square::A8;
            pos_.pieces[us_i][piece_index(PieceType::Rook)] ^= SQUARE_BB[square_index(rook_from)] | SQUARE_BB[square_index(rook_to)];
        }
    }

    pos_.ep_square = u.ep_square;
    pos_.castle_rights = u.castle_rights;
    pos_.halfmove_clock = u.halfmove_clock;
    pos_.hash = u.hash;
    pos_.pawn_hash = u.pawn_hash;
    pos_.side_to_move = us;
    if (them == Color::Black) pos_.fullmove_number--;

    update_occupied();
}

bool Board::is_legal(Move move) const {
    if (move.from() == move.to()) return false;
    PieceType pt = piece_on(move.from());
    if (pt == PieceType::None) return false;
    if (color_on(move.from()) != pos_.side_to_move) return false;

    Board copy = *this;
    copy.do_move(move);
    return !copy.in_check(~pos_.side_to_move);
}

void Board::generate_legal_moves(MoveList& list) const {
    generate_pseudo_legal_moves(pos_, list);
    for (int i = list.count - 1; i >= 0; --i) {
        Board copy = *this;
        copy.do_move(list[i]);
        if (copy.in_check(~pos_.side_to_move)) {
            list.moves[i] = list.moves[--list.count];
        }
    }
}

bool Board::is_checkmate() const {
    if (!in_check()) return false;
    MoveList moves;
    generate_legal_moves(moves);
    return moves.empty();
}

bool Board::is_stalemate() const {
    if (in_check()) return false;
    MoveList moves;
    generate_legal_moves(moves);
    return moves.empty();
}

bool Board::is_draw() const {
    return is_stalemate() || pos_.halfmove_clock >= 100;
}

GameResult Board::game_result() const {
    if (is_checkmate()) return pos_.side_to_move == Color::White ? GameResult::BlackWins : GameResult::WhiteWins;
    if (is_draw()) return GameResult::Draw;
    return GameResult::Ongoing;
}

PieceType Board::piece_on(Square s) const {
    U64 bb = SQUARE_BB[square_index(s)];
    for (int c = 0; c < 2; ++c)
        for (int pt = 0; pt < 6; ++pt)
            if (pos_.pieces[c][pt] & bb) return static_cast<PieceType>(pt);
    return PieceType::None;
}

Color Board::color_on(Square s) const {
    U64 bb = SQUARE_BB[square_index(s)];
    if (pos_.occupied[0] & bb) return Color::White;
    if (pos_.occupied[1] & bb) return Color::Black;
    return Color::None;
}

int Board::material_count(Color c) const {
    int ci = color_index(c);
    int score = 0;
    for (int pt = 0; pt < 6; ++pt)
        score += popcount(pos_.pieces[ci][pt]) * PIECE_VALUES[pt];
    return score;
}

int Board::piece_count(Color c, PieceType pt) const {
    return popcount(pos_.pieces[color_index(c)][piece_index(pt)]);
}

void Board::set_fen(const std::string& fen) { parse_fen(fen, *this); }
std::string Board::get_fen() const { return generate_fen(*this); }
Board Board::from_fen(const std::string& fen) { Board b; b.set_fen(fen); return b; }

void Board::undo_move(Move move) {
    unmake_move(move);
}

bool Board::is_attacked(Square s, Color by) const {
    return chess::is_attacked(pos_, s, by);
}

} // namespace chess