#pragma once
#include "types.h"

namespace chess {

constexpr U64 pawn_attacks[2][64];
constexpr U64 knight_attacks_table[64];
constexpr U64 king_attacks_table[64];
constexpr U64 ray_up[64];
constexpr U64 ray_down[64];
constexpr U64 ray_left[64];
constexpr U64 ray_right[64];
constexpr U64 ray_up_left[64];
constexpr U64 ray_up_right[64];
constexpr U64 ray_down_left[64];
constexpr U64 ray_down_right[64];
constexpr U64 rook_rays[64][4];
constexpr U64 bishop_rays[64][4];

void init_bitboard_tables();

inline U64 pawn_attack_bb(Color c, Square s) {
    return c == Color::White ? pawn_attacks[0][square_index(s)] : pawn_attacks[1][square_index(s)];
}

inline U64 knight_attack_bb(Square s) { return knight_attacks_table[square_index(s)]; }
inline U64 king_attack_bb(Square s) { return king_attacks_table[square_index(s)]; }

U64 slider_attacks(Square s, U64 occupied, bool bishop);

inline U64 rook_attacks(Square s, U64 occupied) { return slider_attacks(s, occupied, false); }
inline U64 bishop_attacks(Square s, U64 occupied) { return slider_attacks(s, occupied, true); }
inline U64 queen_attacks(Square s, U64 occupied) { return rook_attacks(s, occupied) | bishop_attacks(s, occupied); }

} // namespace chess