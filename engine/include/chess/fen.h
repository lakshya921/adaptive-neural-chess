#pragma once
#include "board.h"
#include <string>

namespace chess {

void parse_fen(const std::string& fen, Board& board);
std::string generate_fen(const Board& board);

} // namespace chess