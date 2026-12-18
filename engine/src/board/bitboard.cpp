#include "chess/bitboard.h"
#include "chess/types.h"
#include <array>
#include <random>

namespace chess {

U64 pawn_attacks[2][64];
U64 knight_attacks_table[64];
U64 king_attacks_table[64];
U64 ray_up[64];
U64 ray_down[64];
U64 ray_left[64];
U64 ray_right[64];
U64 ray_up_left[64];
U64 ray_up_right[64];
U64 ray_down_left[64];
U64 ray_down_right[64];
U64 rook_rays[64][4];
U64 bishop_rays[64][4];

static U64 rook_magic[64];
static U64 bishop_magic[64];
static int rook_shift[64];
static int bishop_shift[64];
static U64* rook_table = nullptr;
static U64* bishop_table = nullptr;
static size_t rook_table_size = 0;
static size_t bishop_table_size = 0;

constexpr U64 init_pawn_attacks_white(int sq) {
    U64 bb = SQUARE_BB[sq];
    return (shift_left(bb, 7) & ~FILE_H) | (shift_left(bb, 9) & ~FILE_A);
}
constexpr U64 init_pawn_attacks_black(int sq) {
    U64 bb = SQUARE_BB[sq];
    return (shift_right(bb, 9) & ~FILE_H) | (shift_right(bb, 7) & ~FILE_A);
}
constexpr U64 init_knight_attacks(int sq) {
    U64 bb = SQUARE_BB[sq];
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
constexpr U64 init_king_attacks(int sq) {
    U64 bb = SQUARE_BB[sq];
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

constexpr U64 init_ray_up(int sq) {
    U64 bb = 0;
    for (int r = rank_of(static_cast<Square>(sq)) + 1; r < 8; ++r)
        bb |= SQUARE_BB[r * 8 + file_of(static_cast<Square>(sq))];
    return bb;
}
constexpr U64 init_ray_down(int sq) {
    U64 bb = 0;
    for (int r = rank_of(static_cast<Square>(sq)) - 1; r >= 0; --r)
        bb |= SQUARE_BB[r * 8 + file_of(static_cast<Square>(sq))];
    return bb;
}
constexpr U64 init_ray_right(int sq) {
    U64 bb = 0;
    for (int f = file_of(static_cast<Square>(sq)) + 1; f < 8; ++f)
        bb |= SQUARE_BB[rank_of(static_cast<Square>(sq)) * 8 + f];
    return bb;
}
constexpr U64 init_ray_left(int sq) {
    U64 bb = 0;
    for (int f = file_of(static_cast<Square>(sq)) - 1; f >= 0; --f)
        bb |= SQUARE_BB[rank_of(static_cast<Square>(sq)) * 8 + f];
    return bb;
}
constexpr U64 init_ray_up_right(int sq) {
    U64 bb = 0;
    int f = file_of(static_cast<Square>(sq)), r = rank_of(static_cast<Square>(sq));
    for (int i = 1; f + i < 8 && r + i < 8; ++i)
        bb |= SQUARE_BB[(r + i) * 8 + f + i];
    return bb;
}
constexpr U64 init_ray_up_left(int sq) {
    U64 bb = 0;
    int f = file_of(static_cast<Square>(sq)), r = rank_of(static_cast<Square>(sq));
    for (int i = 1; f - i >= 0 && r + i < 8; ++i)
        bb |= SQUARE_BB[(r + i) * 8 + f - i];
    return bb;
}
constexpr U64 init_ray_down_right(int sq) {
    U64 bb = 0;
    int f = file_of(static_cast<Square>(sq)), r = rank_of(static_cast<Square>(sq));
    for (int i = 1; f + i < 8 && r - i >= 0; ++i)
        bb |= SQUARE_BB[(r - i) * 8 + f + i];
    return bb;
}
constexpr U64 init_ray_down_left(int sq) {
    U64 bb = 0;
    int f = file_of(static_cast<Square>(sq)), r = rank_of(static_cast<Square>(sq));
    for (int i = 1; f - i >= 0 && r - i >= 0; ++i)
        bb |= SQUARE_BB[(r - i) * 8 + f - i];
    return bb;
}

U64 slider_attacks(Square s, U64 occupied, bool bishop) {
    int sq = square_index(s);
    if (bishop) {
        U64 blockers = occupied & bishop_rays[sq][0];
        U64 key = (blockers * bishop_magic[sq]) >> bishop_shift[sq];
        return bishop_table[key];
    } else {
        U64 blockers = occupied & rook_rays[sq][0];
        U64 key = (blockers * rook_magic[sq]) >> rook_shift[sq];
        return rook_table[key];
    }
}

void init_bitboard_tables() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    for (int sq = 0; sq < 64; ++sq) {
        pawn_attacks[0][sq] = init_pawn_attacks_white(sq);
        pawn_attacks[1][sq] = init_pawn_attacks_black(sq);
        knight_attacks_table[sq] = init_knight_attacks(sq);
        king_attacks_table[sq] = init_king_attacks(sq);
        ray_up[sq] = init_ray_up(sq);
        ray_down[sq] = init_ray_down(sq);
        ray_left[sq] = init_ray_left(sq);
        ray_right[sq] = init_ray_right(sq);
        ray_up_left[sq] = init_ray_up_left(sq);
        ray_up_right[sq] = init_ray_up_right(sq);
        ray_down_left[sq] = init_ray_down_left(sq);
        ray_down_right[sq] = init_ray_down_right(sq);
    }

    for (int sq = 0; sq < 64; ++sq) {
        rook_rays[sq][0] = ray_up[sq];
        rook_rays[sq][1] = ray_down[sq];
        rook_rays[sq][2] = ray_right[sq];
        rook_rays[sq][3] = ray_left[sq];

        bishop_rays[sq][0] = ray_up_right[sq];
        bishop_rays[sq][1] = ray_up_left[sq];
        bishop_rays[sq][2] = ray_down_right[sq];
        bishop_rays[sq][3] = ray_down_left[sq];
    }

    std::mt19937_64 rng(0xDEADBEEF);

    for (int sq = 0; sq < 64; ++sq) {
        U64 bishop_mask = 0;
        for (int d = 0; d < 4; ++d) bishop_mask |= bishop_rays[sq][d];
        bishop_mask &= ~SQUARE_BB[sq];

        U64 rook_mask = 0;
        for (int d = 0; d < 4; ++d) rook_mask |= rook_rays[sq][d];
        rook_mask &= ~SQUARE_BB[sq];

        int bishop_bits = popcount(bishop_mask);
        int rook_bits = popcount(rook_mask);

        bishop_shift[sq] = 64 - bishop_bits;
        rook_shift[sq] = 64 - rook_bits;

        U64 magic;
        do { magic = rng() & rng() & rng(); } while (popcount((bishop_mask * magic) >> 56) < 6);
        bishop_magic[sq] = magic;
        do { magic = rng() & rng() & rng(); } while (popcount((rook_mask * magic) >> 56) < 6);
        rook_magic[sq] = magic;
    }

    size_t max_bishop = 0, max_rook = 0;
    for (int sq = 0; sq < 64; ++sq) {
        U64 bishop_mask = 0;
        for (int d = 0; d < 4; ++d) bishop_mask |= bishop_rays[sq][d];
        bishop_mask &= ~SQUARE_BB[sq];
        int bits = popcount(bishop_mask);
        max_bishop = std::max(max_bishop, size_t(1) << bits);

        U64 rook_mask = 0;
        for (int d = 0; d < 4; ++d) rook_mask |= rook_rays[sq][d];
        rook_mask &= ~SQUARE_BB[sq];
        bits = popcount(rook_mask);
        max_rook = std::max(max_rook, size_t(1) << bits);
    }

    bishop_table_size = max_bishop;
    rook_table_size = max_rook;
    bishop_table = new U64[bishop_table_size];
    rook_table = new U64[rook_table_size];

    for (int sq = 0; sq < 64; ++sq) {
        U64 bishop_mask = 0;
        for (int d = 0; d < 4; ++d) bishop_mask |= bishop_rays[sq][d];
        bishop_mask &= ~SQUARE_BB[sq];
        int bits = popcount(bishop_mask);
        size_t size = size_t(1) << bits;

        std::vector<U64> blockers;
        blockers.reserve(size);
        U64 b = 0;
        do {
            blockers.push_back(b);
            b = (b - bishop_mask) & bishop_mask;
        } while (b);

        for (U64 block : blockers) {
            U64 attacks = 0;
            U64 bb = SQUARE_BB[sq];
            for (int d = 0; d < 4; ++d) {
                U64 ray = bishop_rays[sq][d];
                U64 blocked = ray & block;
                if (blocked) {
                    int lsb_idx = lsb(blocked);
                    attacks |= ray & ~(ray & -ray);
                    if (d < 2) attacks &= ~((U64)1 << lsb_idx);
                } else {
                    attacks |= ray;
                }
            }
            size_t idx = (block * bishop_magic[sq]) >> bishop_shift[sq];
            bishop_table[idx] = attacks;
        }

        U64 rook_mask = 0;
        for (int d = 0; d < 4; ++d) rook_mask |= rook_rays[sq][d];
        rook_mask &= ~SQUARE_BB[sq];
        bits = popcount(rook_mask);
        size = size_t(1) << bits;

        blockers.clear();
        b = 0;
        do {
            blockers.push_back(b);
            b = (b - rook_mask) & rook_mask;
        } while (b);

        for (U64 block : blockers) {
            U64 attacks = 0;
            for (int d = 0; d < 4; ++d) {
                U64 ray = rook_rays[sq][d];
                U64 blocked = ray & block;
                if (blocked) {
                    int lsb_idx = lsb(blocked);
                    if (d < 2) attacks |= ray & ~((U64)1 << lsb_idx);
                } else {
                    attacks |= ray;
                }
            }
            size_t idx = (block * rook_magic[sq]) >> rook_shift[sq];
            rook_table[idx] = attacks;
        }
    }
}

} // namespace chess