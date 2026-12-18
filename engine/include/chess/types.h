#pragma once

#include <cstdint>
#include <array>
#include <vector>
#include <string>
#include <optional>

namespace chess {

enum class Color : uint8_t { White = 0, Black = 1, None = 2 };
enum class PieceType : uint8_t { Pawn = 0, Knight = 1, Bishop = 2, Rook = 3, Queen = 4, King = 5, None = 6 };
enum class Square : uint8_t {
    A1 = 0, B1, C1, D1, E1, F1, G1, H1,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A8, B8, C8, D8, E8, F8, G8, H8,
    None = 64
};
enum class CastleRight : uint8_t { WhiteKing = 1, WhiteQueen = 2, BlackKing = 4, BlackQueen = 8 };
enum class GameResult : uint8_t { Ongoing = 0, WhiteWins = 1, BlackWins = 2, Draw = 3 };
enum class MoveFlag : uint16_t {
    Quiet = 0,
    DoublePawnPush = 1,
    KingCastle = 2,
    QueenCastle = 3,
    Capture = 4,
    EpCapture = 5,
    KnightPromotion = 8,
    BishopPromotion = 9,
    RookPromotion = 10,
    QueenPromotion = 11,
    KnightPromoCapture = 12,
    BishopPromoCapture = 13,
    RookPromoCapture = 14,
    QueenPromoCapture = 15
};

constexpr int BOARD_SIZE = 64;
constexpr int MAX_MOVES = 256;
constexpr int MAX_PLY = 128;

constexpr Color operator~(Color c) { return c == Color::White ? Color::Black : Color::White; }
constexpr int color_index(Color c) { return static_cast<int>(c); }
constexpr int piece_index(PieceType p) { return static_cast<int>(p); }
constexpr int square_index(Square s) { return static_cast<int>(s); }

struct Move {
    uint16_t data = 0;

    constexpr Move() = default;
    constexpr Move(Square from, Square to, MoveFlag flag = MoveFlag::Quiet)
        : data(static_cast<uint16_t>(square_index(from)) | (static_cast<uint16_t>(square_index(to)) << 6) | (static_cast<uint16_t>(flag) << 12)) {}

    constexpr Square from() const { return static_cast<Square>(data & 0x3F); }
    constexpr Square to() const { return static_cast<Square>((data >> 6) & 0x3F); }
    constexpr MoveFlag flag() const { return static_cast<MoveFlag>((data >> 12) & 0xF); }
    constexpr bool is_capture() const { return flag() >= MoveFlag::Capture; }
    constexpr bool is_promotion() const { return flag() >= MoveFlag::KnightPromotion; }
    constexpr bool is_castle() const { return flag() == MoveFlag::KingCastle || flag() == MoveFlag::QueenCastle; }
    constexpr bool is_ep() const { return flag() == MoveFlag::EpCapture; }
    constexpr PieceType promotion_type() const {
        switch (flag()) {
            case MoveFlag::KnightPromotion: case MoveFlag::KnightPromoCapture: return PieceType::Knight;
            case MoveFlag::BishopPromotion: case MoveFlag::BishopPromoCapture: return PieceType::Bishop;
            case MoveFlag::RookPromotion: case MoveFlag::RookPromoCapture: return PieceType::Rook;
            case MoveFlag::QueenPromotion: case MoveFlag::QueenPromoCapture: return PieceType::Queen;
            default: return PieceType::None;
        }
    }
    constexpr void set_promotion(PieceType pt) {
        data &= 0x0FFF;
        data |= (static_cast<uint16_t>(pt) + 8) << 12;
    }
};

inline bool operator==(Move a, Move b) { return a.data == b.data; }
inline bool operator!=(Move a, Move b) { return a.data != b.data; }

struct MoveList {
    Move moves[MAX_MOVES];
    int count = 0;

    void clear() { count = 0; }
    void add(Move m) { if (count < MAX_MOVES) moves[count++] = m; }
    Move& operator[](int i) { return moves[i]; }
    const Move& operator[](int i) const { return moves[i]; }
    int size() const { return count; }
    bool empty() const { return count == 0; }
};

using U64 = uint64_t;
using U32 = uint32_t;
using U16 = uint16_t;
using U8 = uint8_t;
using Key = U64;

constexpr U64 C64(uint64_t x) { return x; }
constexpr U64 shift_left(U64 bb, int s) { return s >= 0 ? bb << s : bb >> -s; }
constexpr U64 shift_right(U64 bb, int s) { return s >= 0 ? bb >> s : bb << -s; }

inline int popcount(U64 bb) { return __builtin_popcountll(bb); }
inline int lsb(U64 bb) { return __builtin_ctzll(bb); }
inline int msb(U64 bb) { return 63 - __builtin_clzll(bb); }
inline U64 pop_lsb(U64& bb) { U64 lsb_bit = bb & -bb; bb &= bb - 1; return lsb_bit; }

constexpr U64 FILE_A = C64(0x0101010101010101);
constexpr U64 FILE_B = C64(0x0202020202020202);
constexpr U64 FILE_C = C64(0x0404040404040404);
constexpr U64 FILE_D = C64(0x0808080808080808);
constexpr U64 FILE_E = C64(0x1010101010101010);
constexpr U64 FILE_F = C64(0x2020202020202020);
constexpr U64 FILE_G = C64(0x4040404040404040);
constexpr U64 FILE_H = C64(0x8080808080808080);
constexpr U64 RANK_1 = C64(0x00000000000000FF);
constexpr U64 RANK_2 = C64(0x000000000000FF00);
constexpr U64 RANK_3 = C64(0x0000000000FF0000);
constexpr U64 RANK_4 = C64(0x00000000FF000000);
constexpr U64 RANK_5 = C64(0x000000FF00000000);
constexpr U64 RANK_6 = C64(0x0000FF0000000000);
constexpr U64 RANK_7 = C64(0x00FF000000000000);
constexpr U64 RANK_8 = C64(0xFF00000000000000);

constexpr U64 LIGHT_SQUARES = C64(0x55AA55AA55AA55AA);
constexpr U64 DARK_SQUARES  = C64(0xAA55AA55AA55AA55);

constexpr U64 SQUARE_BB[64] = {
    C64(0x0000000000000001), C64(0x0000000000000002), C64(0x0000000000000004), C64(0x0000000000000008),
    C64(0x0000000000000010), C64(0x0000000000000020), C64(0x0000000000000040), C64(0x0000000000000080),
    C64(0x0000000000000100), C64(0x0000000000000200), C64(0x0000000000000400), C64(0x0000000000000800),
    C64(0x0000000000001000), C64(0x0000000000002000), C64(0x0000000000004000), C64(0x0000000000008000),
    C64(0x0000000000010000), C64(0x0000000000020000), C64(0x0000000000040000), C64(0x0000000000080000),
    C64(0x0000000000100000), C64(0x0000000000200000), C64(0x0000000000400000), C64(0x0000000000800000),
    C64(0x0000000001000000), C64(0x0000000002000000), C64(0x0000000004000000), C64(0x0000000008000000),
    C64(0x0000000010000000), C64(0x0000000020000000), C64(0x0000000040000000), C64(0x0000000080000000),
    C64(0x0000000100000000), C64(0x0000000200000000), C64(0x0000000400000000), C64(0x0000000800000000),
    C64(0x0000001000000000), C64(0x0000002000000000), C64(0x0000004000000000), C64(0x0000008000000000),
    C64(0x0000010000000000), C64(0x0000020000000000), C64(0x0000040000000000), C64(0x0000080000000000),
    C64(0x0000100000000000), C64(0x0000200000000000), C64(0x0000400000000000), C64(0x0000800000000000),
    C64(0x0001000000000000), C64(0x0002000000000000), C64(0x0004000000000000), C64(0x0008000000000000),
    C64(0x0010000000000000), C64(0x0020000000000000), C64(0x0040000000000000), C64(0x0080000000000000),
    C64(0x0100000000000000), C64(0x0200000000000000), C64(0x0400000000000000), C64(0x0800000000000000),
    C64(0x1000000000000000), C64(0x2000000000000000), C64(0x4000000000000000), C64(0x8000000000000000)
};

constexpr Square square_from_index(int i) { return static_cast<Square>(i); }
constexpr Square square_from_coords(int file, int rank) { return static_cast<Square>(rank * 8 + file); }
constexpr int file_of(Square s) { return square_index(s) & 7; }
constexpr int rank_of(Square s) { return square_index(s) >> 3; }
constexpr U64 square_bb(Square s) { return SQUARE_BB[square_index(s)]; }

constexpr U64 pawn_attacks_white(U64 pawns) { return shift_left(pawns, 7) & ~FILE_H | shift_left(pawns, 9) & ~FILE_A; }
constexpr U64 pawn_attacks_black(U64 pawns) { return shift_right(pawns, 9) & ~FILE_H | shift_right(pawns, 7) & ~FILE_A; }

inline U64 knight_attacks(Square s) {
    U64 bb = SQUARE_BB[square_index(s)];
    U64 attacks = 0;
    attacks |= shift_left(bb, 17) & ~FILE_H;
    attacks |= shift_left(bb, 15) & ~FILE_A;
    attacks |= shift_left(bb, 10) & ~(FILE_G | FILE_H);
    attacks |= shift_left(bb, 6)  & ~(FILE_A | FILE_B);
    attacks |= shift_right(bb, 15) & ~FILE_H;
    attacks |= shift_right(bb, 17) & ~FILE_A;
    attacks |= shift_right(bb, 6)  & ~(FILE_G | FILE_H);
    attacks |= shift_right(bb, 10) & ~(FILE_A | FILE_B);
    return attacks;
}

inline U64 king_attacks(Square s) {
    U64 bb = SQUARE_BB[square_index(s)];
    U64 attacks = shift_left(bb, 1) & ~FILE_H;
    attacks |= shift_right(bb, 1) & ~FILE_A;
    attacks |= shift_left(attacks, 8);
    attacks |= shift_right(attacks, 8);
    attacks |= shift_left(bb, 8);
    attacks |= shift_right(bb, 8);
    attacks |= shift_left(bb, 7) & ~FILE_H;
    attacks |= shift_left(bb, 9) & ~FILE_A;
    attacks |= shift_right(bb, 9) & ~FILE_H;
    attacks |= shift_right(bb, 7) & ~FILE_A;
    return attacks;
}

constexpr U64 between_bb[64][64];
constexpr U64 line_bb[64][64];

constexpr U64 rook_moves(Square s, U64 occupied) {
    U64 moves = 0;
    int sq = square_index(s);
    int f = sq & 7, r = sq >> 3;

    for (int i = f + 1; i < 8; ++i) { moves |= SQUARE_BB[r * 8 + i]; if (occupied & SQUARE_BB[r * 8 + i]) break; }
    for (int i = f - 1; i >= 0; --i) { moves |= SQUARE_BB[r * 8 + i]; if (occupied & SQUARE_BB[r * 8 + i]) break; }
    for (int i = r + 1; i < 8; ++i) { moves |= SQUARE_BB[i * 8 + f]; if (occupied & SQUARE_BB[i * 8 + f]) break; }
    for (int i = r - 1; i >= 0; --i) { moves |= SQUARE_BB[i * 8 + f]; if (occupied & SQUARE_BB[i * 8 + f]) break; }
    return moves;
}

constexpr U64 bishop_moves(Square s, U64 occupied) {
    U64 moves = 0;
    int sq = square_index(s);
    int f = sq & 7, r = sq >> 3;

    for (int i = 1; f + i < 8 && r + i < 8; ++i) { moves |= SQUARE_BB[(r + i) * 8 + f + i]; if (occupied & SQUARE_BB[(r + i) * 8 + f + i]) break; }
    for (int i = 1; f - i >= 0 && r + i < 8; ++i) { moves |= SQUARE_BB[(r + i) * 8 + f - i]; if (occupied & SQUARE_BB[(r + i) * 8 + f - i]) break; }
    for (int i = 1; f + i < 8 && r - i >= 0; ++i) { moves |= SQUARE_BB[(r - i) * 8 + f + i]; if (occupied & SQUARE_BB[(r - i) * 8 + f + i]) break; }
    for (int i = 1; f - i >= 0 && r - i >= 0; ++i) { moves |= SQUARE_BB[(r - i) * 8 + f - i]; if (occupied & SQUARE_BB[(r - i) * 8 + f - i]) break; }
    return moves;
}

constexpr U64 queen_moves(Square s, U64 occupied) { return rook_moves(s, occupied) | bishop_moves(s, occupied); }

struct Position {
    U64 pieces[2][6];
    U64 occupied[2];
    U64 all_occupied;
    Color side_to_move = Color::White;
    uint8_t castle_rights = 0;
    Square ep_square = Square::None;
    int halfmove_clock = 0;
    int fullmove_number = 1;
    Key hash = 0;
    Key pawn_hash = 0;
};

constexpr int PIECE_VALUES[6] = { 100, 320, 330, 500, 900, 20000 };

} // namespace chess