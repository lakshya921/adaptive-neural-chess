#include "chess/evaluate.h"
#include "chess/types.h"
#include "chess/bitboard.h"

namespace chess {

constexpr int PAWN_PST[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,
     5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0
};

constexpr int KNIGHT_PST[64] = {
   -50,-40,-30,-30,-30,-30,-40,-50,
   -40,-20,  0,  0,  0,  0,-20,-40,
   -30,  0, 10, 15, 15, 10,  0,-30,
   -30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30,
   -30,  5, 10, 15, 15, 10,  5,-30,
   -40,-20,  0,  5,  5,  0,-20,-40,
   -50,-40,-30,-30,-30,-30,-40,-50
};

constexpr int BISHOP_PST[64] = {
   -20,-10,-10,-10,-10,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0,  5, 10, 10,  5,  0,-10,
   -10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0,  5,  0,  0,  5,  0,-10,
   -20,-10,-10,-10,-10,-10,-10,-20
};

constexpr int ROOK_PST[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,
    50, 50, 50, 50, 50, 50, 50, 50,
   -10, -10,-10,-10,-10,-10,-10,-10,
   -10, -10,-10,-10,-10,-10,-10,-10,
   -10, -10,-10,-10,-10,-10,-10,-10,
   -10, -10,-10,-10,-10,-10,-10,-10,
   -10, -10,-10,-10,-10,-10,-10,-10,
     0,  0,  0,  5,  5,  0,  0,  0
};

constexpr int QUEEN_PST[64] = {
   -20,-10,-10, -5, -5,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5,  5,  5,  5,  0,-10,
    -5,  0,  5,  5,  5,  5,  0, -5,
     0,  0,  5,  5,  5,  5,  0, -5,
   -10,  5,  5,  5,  5,  5,  0,-10,
   -10,  0,  5,  0,  0,  0,  0,-10,
   -20,-10,-10, -5, -5,-10,-10,-20
};

constexpr int KING_PST_MG[64] = {
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -20,-30,-30,-40,-40,-30,-30,-20,
   -10,-20,-20,-20,-20,-20,-20,-10,
    20, 20,  0,  0,  0,  0, 20, 20,
    20, 30, 10,  0,  0, 10, 30, 20
};

constexpr int KING_PST_EG[64] = {
   -50,-40,-30,-20,-20,-30,-40,-50,
   -30,-20,-10,  0,  0,-10,-20,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-30,  0,  0,  0,  0,-30,-30,
   -50,-30,-30,-30,-30,-30,-30,-50
};

inline int pst_score(PieceType pt, Square s, Color c, int phase) {
    int idx = color_index(c) == 0 ? square_index(s) : 63 - square_index(s);
    int mg = 0, eg = 0;

    switch (pt) {
        case PieceType::Pawn: mg = PAWN_PST[idx]; eg = PAWN_PST[idx]; break;
        case PieceType::Knight: mg = KNIGHT_PST[idx]; eg = KNIGHT_PST[idx]; break;
        case PieceType::Bishop: mg = BISHOP_PST[idx]; eg = BISHOP_PST[idx]; break;
        case PieceType::Rook: mg = ROOK_PST[idx]; eg = ROOK_PST[idx]; break;
        case PieceType::Queen: mg = QUEEN_PST[idx]; eg = QUEEN_PST[idx]; break;
        case PieceType::King: mg = KING_PST_MG[idx]; eg = KING_PST_EG[idx]; break;
        default: return 0;
    }
    return (mg * phase + eg * (256 - phase)) / 256;
}

int evaluate_classic(const Position& pos, Color side) {
    int score = 0;
    int phase = 0;

    for (int c = 0; c < 2; ++c) {
        int sign = (c == color_index(side)) ? 1 : -1;
        U64 pieces[6];
        for (int pt = 0; pt < 6; ++pt) pieces[pt] = pos.pieces[c][pt];

        for (int pt = 0; pt < 6; ++pt) {
            U64 bb = pieces[pt];
            int count = popcount(bb);
            score += sign * count * PIECE_VALUES[pt];

            if (static_cast<PieceType>(pt) != PieceType::King) phase += count * (static_cast<PieceType>(pt) == PieceType::Queen ? 4 : static_cast<PieceType>(pt) == PieceType::Rook ? 2 : 1);

            while (bb) {
                int sq = lsb(bb);
                score += sign * pst_score(static_cast<PieceType>(pt), Square(sq), Color(c), phase);
                bb &= bb - 1;
            }
        }
    }

    phase = std::min(256, phase * 256 / 24);

    Color us = side, them = ~side;
    int us_i = color_index(us), them_i = color_index(them);

    U64 our_pawns = pos.pieces[us_i][piece_index(PieceType::Pawn)];
    U64 their_pawns = pos.pieces[them_i][piece_index(PieceType::Pawn)];
    U64 our_king = pos.pieces[us_i][piece_index(PieceType::King)];
    U64 their_king = pos.pieces[them_i][piece_index(PieceType::King)];

    Square our_king_sq = Square(lsb(our_king));
    Square their_king_sq = Square(lsb(their_king));

    U64 our_pawn_attacks = pawn_attack_bb(us, our_king_sq);
    U64 their_pawn_attacks = pawn_attack_bb(them, their_king_sq);

    int king_safety = 0;
    U64 king_zone = king_attacks_table[square_index(our_king_sq)];
    king_zone |= shift_left(king_zone, 8) | shift_right(king_zone, 8);
    king_zone |= shift_left(king_zone, 1) & ~FILE_H;
    king_zone |= shift_right(king_zone, 1) & ~FILE_A;
    int attackers = popcount(pos.occupied[them_i] & king_zone);
    king_safety -= attackers * 10;

    king_zone = king_attacks_table[square_index(their_king_sq)];
    king_zone |= shift_left(king_zone, 8) | shift_right(king_zone, 8);
    king_zone |= shift_left(king_zone, 1) & ~FILE_H;
    king_zone |= shift_right(king_zone, 1) & ~FILE_A;
    attackers = popcount(pos.occupied[us_i] & king_zone);
    king_safety += attackers * 10;

    score += king_safety;

    for (int f = 0; f < 8; ++f) {
        U64 file = FILE_A << f;
        if ((our_pawns & file) && !(our_pawns & (file << 1)) && !(our_pawns & (file >> 1))) score -= 10;
        if ((their_pawns & file) && !(their_pawns & (file << 1)) && !(their_pawns & (file >> 1))) score += 10;
        if ((our_pawns & file) && (our_pawns & (file << 1))) score -= 5;
        if ((their_pawns & file) && (their_pawns & (file << 1))) score += 5;
    }

    U64 passed_white = our_pawns & ~(pawn_attacks_black(their_pawns) | shift_left(pawn_attacks_black(their_pawns), 8) | shift_right(pawn_attacks_black(their_pawns), 8));
    U64 passed_black = their_pawns & ~(pawn_attacks_white(our_pawns) | shift_left(pawn_attacks_white(our_pawns), -8) | shift_right(pawn_attacks_white(our_pawns), -8));

    while (passed_white) {
        int sq = lsb(passed_white);
        int r = rank_of(Square(sq));
        score += (r * r) * 5;
        passed_white &= passed_white - 1;
    }
    while (passed_black) {
        int sq = lsb(passed_black);
        int r = 7 - rank_of(Square(sq));
        score -= (r * r) * 5;
        passed_black &= passed_black - 1;
    }

    int our_knights = popcount(pos.pieces[us_i][piece_index(PieceType::Knight)]);
    int our_bishops = popcount(pos.pieces[us_i][piece_index(PieceType::Bishop)]);
    int their_knights = popcount(pos.pieces[them_i][piece_index(PieceType::Knight)]);
    int their_bishops = popcount(pos.pieces[them_i][piece_index(PieceType::Bishop)]);

    if (our_bishops >= 2) score += 30;
    if (their_bishops >= 2) score -= 30;

    if (our_knights + our_bishops == 0 && popcount(pos.pieces[us_i][piece_index(PieceType::Queen)]) == 0) {
        score -= 50;
    }
    if (their_knights + their_bishops == 0 && popcount(pos.pieces[them_i][piece_index(PieceType::Queen)]) == 0) {
        score += 50;
    }

    return score;
}

} // namespace chess