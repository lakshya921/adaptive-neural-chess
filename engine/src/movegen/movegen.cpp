#include "chess/movegen.h"
#include "chess/types.h"
#include "chess/bitboard.h"

namespace chess {

void generate_pseudo_legal_moves(const Position& pos, MoveList& list) {
    list.clear();
    Color us = pos.side_to_move;
    Color them = ~us;
    int us_i = color_index(us), them_i = color_index(them);

    U64 our_pieces = pos.occupied[us_i];
    U64 their_pieces = pos.occupied[them_i];
    U64 all = pos.all_occupied;
    U64 empty = ~all;

    U64 pawns = pos.pieces[us_i][piece_index(PieceType::Pawn)];
    U64 knights = pos.pieces[us_i][piece_index(PieceType::Knight)];
    U64 bishops = pos.pieces[us_i][piece_index(PieceType::Bishop)];
    U64 rooks = pos.pieces[us_i][piece_index(PieceType::Rook)];
    U64 queens = pos.pieces[us_i][piece_index(PieceType::Queen)];
    U64 king = pos.pieces[us_i][piece_index(PieceType::King)];
    Square king_sq = Square(lsb(king));

    while (pawns) {
        int sq = lsb(pawns);
        Square from = Square(sq);
        U64 target = SQUARE_BB[sq];

        if (us == Color::White) {
            U64 single = shift_left(target, 8) & empty;
            U64 double_push = shift_left(single & RANK_3, 8) & empty;
            U64 promo = single & RANK_8;
            U64 non_promo = single & ~RANK_8;

            while (non_promo) {
                int to = lsb(non_promo);
                list.add(Move(from, Square(to)));
                non_promo &= non_promo - 1;
            }
            while (promo) {
                int to = lsb(promo);
                for (int pt = piece_index(PieceType::Knight); pt <= piece_index(PieceType::Queen); ++pt)
                    list.add(Move(from, Square(to), MoveFlag(pt + 8)));
                promo &= promo - 1;
            }
            while (double_push) {
                int to = lsb(double_push);
                list.add(Move(from, Square(to), MoveFlag::DoublePawnPush));
                double_push &= double_push - 1;
            }

            U64 attacks = pawn_attacks_white(target) & their_pieces;
            U64 promo_capt = attacks & RANK_8;
            U64 non_promo_capt = attacks & ~RANK_8;

            while (non_promo_capt) {
                int to = lsb(non_promo_capt);
                list.add(Move(from, Square(to), MoveFlag::Capture));
                non_promo_capt &= non_promo_capt - 1;
            }
            while (promo_capt) {
                int to = lsb(promo_capt);
                for (int pt = piece_index(PieceType::Knight); pt <= piece_index(PieceType::Queen); ++pt)
                    list.add(Move(from, Square(to), MoveFlag(pt + 12)));
                promo_capt &= promo_capt - 1;
            }

            if (pos.ep_square != Square::None) {
                U64 ep_bb = SQUARE_BB[square_index(pos.ep_square)];
                U64 ep_capt = pawn_attacks_white(target) & ep_bb;
                if (ep_capt) {
                    int to = lsb(ep_capt);
                    list.add(Move(from, Square(to), MoveFlag::EpCapture));
                }
            }
        } else {
            U64 single = shift_right(target, 8) & empty;
            U64 double_push = shift_right(single & RANK_6, 8) & empty;
            U64 promo = single & RANK_1;
            U64 non_promo = single & ~RANK_1;

            while (non_promo) {
                int to = lsb(non_promo);
                list.add(Move(from, Square(to)));
                non_promo &= non_promo - 1;
            }
            while (promo) {
                int to = lsb(promo);
                for (int pt = piece_index(PieceType::Knight); pt <= piece_index(PieceType::Queen); ++pt)
                    list.add(Move(from, Square(to), MoveFlag(pt + 8)));
                promo &= promo - 1;
            }
            while (double_push) {
                int to = lsb(double_push);
                list.add(Move(from, Square(to), MoveFlag::DoublePawnPush));
                double_push &= double_push - 1;
            }

            U64 attacks = pawn_attacks_black(target) & their_pieces;
            U64 promo_capt = attacks & RANK_1;
            U64 non_promo_capt = attacks & ~RANK_1;

            while (non_promo_capt) {
                int to = lsb(non_promo_capt);
                list.add(Move(from, Square(to), MoveFlag::Capture));
                non_promo_capt &= non_promo_capt - 1;
            }
            while (promo_capt) {
                int to = lsb(promo_capt);
                for (int pt = piece_index(PieceType::Knight); pt <= piece_index(PieceType::Queen); ++pt)
                    list.add(Move(from, Square(to), MoveFlag(pt + 12)));
                promo_capt &= promo_capt - 1;
            }

            if (pos.ep_square != Square::None) {
                U64 ep_bb = SQUARE_BB[square_index(pos.ep_square)];
                U64 ep_capt = pawn_attacks_black(target) & ep_bb;
                if (ep_capt) {
                    int to = lsb(ep_capt);
                    list.add(Move(from, Square(to), MoveFlag::EpCapture));
                }
            }
        }
        pawns &= pawns - 1;
    }

    while (knights) {
        int sq = lsb(knights);
        Square from = Square(sq);
        U64 moves = knight_attacks_table[sq] & ~our_pieces;
        U64 captures = moves & their_pieces;
        U64 quiets = moves & empty;

        while (captures) {
            int to = lsb(captures);
            list.add(Move(from, Square(to), MoveFlag::Capture));
            captures &= captures - 1;
        }
        while (quiets) {
            int to = lsb(quiets);
            list.add(Move(from, Square(to)));
            quiets &= quiets - 1;
        }
        knights &= knights - 1;
    }

    while (bishops) {
        int sq = lsb(bishops);
        Square from = Square(sq);
        U64 moves = bishop_attacks(Square(sq), all) & ~our_pieces;
        U64 captures = moves & their_pieces;
        U64 quiets = moves & empty;

        while (captures) {
            int to = lsb(captures);
            list.add(Move(from, Square(to), MoveFlag::Capture));
            captures &= captures - 1;
        }
        while (quiets) {
            int to = lsb(quiets);
            list.add(Move(from, Square(to)));
            quiets &= quiets - 1;
        }
        bishops &= bishops - 1;
    }

    while (rooks) {
        int sq = lsb(rooks);
        Square from = Square(sq);
        U64 moves = rook_attacks(Square(sq), all) & ~our_pieces;
        U64 captures = moves & their_pieces;
        U64 quiets = moves & empty;

        while (captures) {
            int to = lsb(captures);
            list.add(Move(from, Square(to), MoveFlag::Capture));
            captures &= captures - 1;
        }
        while (quiets) {
            int to = lsb(quiets);
            list.add(Move(from, Square(to)));
            quiets &= quiets - 1;
        }
        rooks &= rooks - 1;
    }

    while (queens) {
        int sq = lsb(queens);
        Square from = Square(sq);
        U64 moves = queen_attacks(Square(sq), all) & ~our_pieces;
        U64 captures = moves & their_pieces;
        U64 quiets = moves & empty;

        while (captures) {
            int to = lsb(captures);
            list.add(Move(from, Square(to), MoveFlag::Capture));
            captures &= captures - 1;
        }
        while (quiets) {
            int to = lsb(quiets);
            list.add(Move(from, Square(to)));
            quiets &= quiets - 1;
        }
        queens &= queens - 1;
    }

    U64 king_moves_bb = king_attacks_table[square_index(king_sq)] & ~our_pieces;
    U64 king_captures = king_moves_bb & their_pieces;
    U64 king_quiets = king_moves_bb & empty;

    while (king_captures) {
        int to = lsb(king_captures);
        list.add(Move(king_sq, Square(to), MoveFlag::Capture));
        king_captures &= king_captures - 1;
    }
    while (king_quiets) {
        int to = lsb(king_quiets);
        list.add(Move(king_sq, Square(to)));
        king_quiets &= king_quiets - 1;
    }

    if (us == Color::White) {
        if (pos.castle_rights & static_cast<uint8_t>(CastleRight::WhiteKing)) {
            if (!(all & (SQUARE_BB[square_index(Square::F1)] | SQUARE_BB[square_index(Square::G1)]))) {
                if (!is_attacked(pos, Square::E1, them) && !is_attacked(pos, Square::F1, them) && !is_attacked(pos, Square::G1, them)) {
                    list.add(Move(Square::E1, Square::G1, MoveFlag::KingCastle));
                }
            }
        }
        if (pos.castle_rights & static_cast<uint8_t>(CastleRight::WhiteQueen)) {
            if (!(all & (SQUARE_BB[square_index(Square::D1)] | SQUARE_BB[square_index(Square::C1)] | SQUARE_BB[square_index(Square::B1)]))) {
                if (!is_attacked(pos, Square::E1, them) && !is_attacked(pos, Square::D1, them) && !is_attacked(pos, Square::C1, them)) {
                    list.add(Move(Square::E1, Square::C1, MoveFlag::QueenCastle));
                }
            }
        }
    } else {
        if (pos.castle_rights & static_cast<uint8_t>(CastleRight::BlackKing)) {
            if (!(all & (SQUARE_BB[square_index(Square::F8)] | SQUARE_BB[square_index(Square::G8)]))) {
                if (!is_attacked(pos, Square::E8, them) && !is_attacked(pos, Square::F8, them) && !is_attacked(pos, Square::G8, them)) {
                    list.add(Move(Square::E8, Square::G8, MoveFlag::KingCastle));
                }
            }
        }
        if (pos.castle_rights & static_cast<uint8_t>(CastleRight::BlackQueen)) {
            if (!(all & (SQUARE_BB[square_index(Square::D8)] | SQUARE_BB[square_index(Square::C8)] | SQUARE_BB[square_index(Square::B8)]))) {
                if (!is_attacked(pos, Square::E8, them) && !is_attacked(pos, Square::D8, them) && !is_attacked(pos, Square::C8, them)) {
                    list.add(Move(Square::E8, Square::C8, MoveFlag::QueenCastle));
                }
            }
        }
    }
}

bool is_attacked(const Position& pos, Square s, Color by) {
    int them_i = color_index(by);

    U64 pawn_attacks_bb = pawn_attack_bb(by, s);
    if (pawn_attacks_bb & pos.pieces[them_i][piece_index(PieceType::Pawn)]) return true;

    U64 knight_attacks_bb = knight_attack_bb(s);
    if (knight_attacks_bb & pos.pieces[them_i][piece_index(PieceType::Knight)]) return true;

    U64 king_attacks_bb = king_attack_bb(s);
    if (king_attacks_bb & pos.pieces[them_i][piece_index(PieceType::King)]) return true;

    U64 bishop_attacks_bb = bishop_attacks(s, pos.all_occupied);
    if (bishop_attacks_bb & (pos.pieces[them_i][piece_index(PieceType::Bishop)] | pos.pieces[them_i][piece_index(PieceType::Queen)])) return true;

    U64 rook_attacks_bb = rook_attacks(s, pos.all_occupied);
    if (rook_attacks_bb & (pos.pieces[them_i][piece_index(PieceType::Rook)] | pos.pieces[them_i][piece_index(PieceType::Queen)])) return true;

    return false;
}

void generate_captures(const Position& pos, MoveList& list) {
    generate_pseudo_legal_moves(pos, list);
    for (int i = list.count - 1; i >= 0; --i) {
        if (!list[i].is_capture()) {
            list.moves[i] = list.moves[--list.count];
        }
    }
}

void generate_quiet_moves(const Position& pos, MoveList& list) {
    generate_pseudo_legal_moves(pos, list);
    for (int i = list.count - 1; i >= 0; --i) {
        if (list[i].is_capture()) {
            list.moves[i] = list.moves[--list.count];
        }
    }
}

} // namespace chess