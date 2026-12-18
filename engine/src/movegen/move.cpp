#include "chess/move.h"
#include "chess/types.h"
#include "chess/board.h"

namespace chess {

std::string move_to_uci(Move move) {
    std::string uci;
    uci += char('a' + file_of(move.from()));
    uci += char('1' + rank_of(move.from()));
    uci += char('a' + file_of(move.to()));
    uci += char('1' + rank_of(move.to()));

    if (move.is_promotion()) {
        switch (move.promotion_type()) {
            case PieceType::Queen: uci += 'q'; break;
            case PieceType::Rook: uci += 'r'; break;
            case PieceType::Bishop: uci += 'b'; break;
            case PieceType::Knight: uci += 'n'; break;
            default: break;
        }
    }
    return uci;
}

std::string move_to_san(Move move, const Position& pos) {
    return move_to_uci(move);
}

Move uci_to_move(const std::string& uci, const Position& pos) {
    if (uci.length() < 4) return Move();

    int from_file = uci[0] - 'a';
    int from_rank = uci[1] - '1';
    int to_file = uci[2] - 'a';
    int to_rank = uci[3] - '1';

    if (from_file < 0 || from_file > 7 || from_rank < 0 || from_rank > 7 ||
        to_file < 0 || to_file > 7 || to_rank < 0 || to_rank > 7) return Move();

    Square from = square_from_coords(from_file, from_rank);
    Square to = square_from_coords(to_file, to_rank);

    MoveFlag flag = MoveFlag::Quiet;
    PieceType pt = PieceType::None;

    for (int c = 0; c < 2; ++c) {
        for (int p = 0; p < 6; ++p) {
            if (pos.pieces[c][p] & SQUARE_BB[square_index(from)]) {
                pt = static_cast<PieceType>(p);
                break;
            }
        }
    }

    if (uci.length() == 5) {
        char promo = uci[4];
        if (promo == 'q') flag = MoveFlag::QueenPromotion;
        else if (promo == 'r') flag = MoveFlag::RookPromotion;
        else if (promo == 'b') flag = MoveFlag::BishopPromotion;
        else if (promo == 'n') flag = MoveFlag::KnightPromotion;
    }

    if (pt == PieceType::King && abs(from_file - to_file) == 2) {
        flag = (to_file > from_file) ? MoveFlag::KingCastle : MoveFlag::QueenCastle;
    } else if (pt == PieceType::Pawn) {
        U64 ep_bb = 0;
        if (pos.ep_square != Square::None) ep_bb = SQUARE_BB[square_index(pos.ep_square)];
        if (ep_bb & SQUARE_BB[square_index(to)] && abs(from_file - to_file) == 1) {
            flag = MoveFlag::EpCapture;
        } else if (pos.pieces[1][piece_index(PieceType::Pawn)] & SQUARE_BB[square_index(to)]) {
            flag = MoveFlag::Capture;
        } else if ((to_rank == 7 && from_rank == 6) || (to_rank == 0 && from_rank == 1)) {
            if (uci.length() == 5) {
                char promo = uci[4];
                if (promo == 'q') flag = MoveFlag::QueenPromotion;
                else if (promo == 'r') flag = MoveFlag::RookPromotion;
                else if (promo == 'b') flag = MoveFlag::BishopPromotion;
                else if (promo == 'n') flag = MoveFlag::KnightPromotion;
            }
        } else if (abs(from_rank - to_rank) == 2) {
            flag = MoveFlag::DoublePawnPush;
        }
    } else if (pos.pieces[1][piece_index(PieceType::Pawn)] & SQUARE_BB[square_index(to)]) {
        flag = MoveFlag::Capture;
    }

    return Move(from, to, flag);
}

} // namespace chess