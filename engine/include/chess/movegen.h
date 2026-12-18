#pragma once
#include "types.h"

namespace chess {

void generate_pseudo_legal_moves(const Position& pos, MoveList& list);
void generate_captures(const Position& pos, MoveList& list);
void generate_quiet_moves(const Position& pos, MoveList& list);

U64 pawn_moves(Color c, U64 pawns, U64 occupied, U64 empty, Square ep);
U64 knight_moves(U64 knights, U64 occupied);
U64 bishop_moves(Square s, U64 occupied);
U64 rook_moves(Square s, U64 occupied);
U64 queen_moves(Square s, U64 occupied);
U64 king_moves(Square s, U64 occupied, U64 own, uint8_t castle_rights, Color c);

} // namespace chess