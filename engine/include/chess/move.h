#pragma once
#include "types.h"
#include <string>

namespace chess {

std::string move_to_uci(Move move);
std::string move_to_san(Move move, const Position& pos);
Move uci_to_move(const std::string& uci, const Position& pos);

} // namespace chess