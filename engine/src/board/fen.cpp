#include "chess/fen.h"
#include "chess/board.h"
#include "chess/types.h"
#include <sstream>
#include <cctype>

namespace chess {

static PieceType char_to_piece(char c) {
    switch (std::tolower(c)) {
        case 'p': return PieceType::Pawn;
        case 'n': return PieceType::Knight;
        case 'b': return PieceType::Bishop;
        case 'r': return PieceType::Rook;
        case 'q': return PieceType::Queen;
        case 'k': return PieceType::King;
        default: return PieceType::None;
    }
}

static char piece_to_char(PieceType pt, Color c) {
    const char* white = "PNBRQK";
    const char* black = "pnbrqk";
    return (c == Color::White ? white : black)[piece_index(pt)];
}

void parse_fen(const std::string& fen, Board& board) {
    board.reset();
    std::istringstream iss(fen);
    std::string token;

    std::getline(iss, token, ' ');
    int rank = 7, file = 0;
    for (char c : token) {
        if (c == '/') { rank--; file = 0; }
        else if (std::isdigit(c)) { file += c - '0'; }
        else {
            PieceType pt = char_to_piece(c);
            Color col = std::isupper(c) ? Color::White : Color::Black;
            if (pt != PieceType::None && file < 8 && rank >= 0) {
                board.add_piece(col, pt, square_from_coords(file, rank));
                file++;
            }
        }
    }

    if (std::getline(iss, token, ' ')) {
        board.pos_.side_to_move = (token[0] == 'w') ? Color::White : Color::Black;
    }

    if (std::getline(iss, token, ' ')) {
        board.pos_.castle_rights = 0;
        for (char c : token) {
            switch (c) {
                case 'K': board.pos_.castle_rights |= static_cast<uint8_t>(CastleRight::WhiteKing); break;
                case 'Q': board.pos_.castle_rights |= static_cast<uint8_t>(CastleRight::WhiteQueen); break;
                case 'k': board.pos_.castle_rights |= static_cast<uint8_t>(CastleRight::BlackKing); break;
                case 'q': board.pos_.castle_rights |= static_cast<uint8_t>(CastleRight::BlackQueen); break;
            }
        }
    }

    if (std::getline(iss, token, ' ')) {
        if (token != "-") {
            int f = token[0] - 'a';
            int r = token[1] - '1';
            board.pos_.ep_square = square_from_coords(f, r);
        }
    }

    if (std::getline(iss, token, ' ')) {
        board.pos_.halfmove_clock = std::stoi(token);
    }

    if (std::getline(iss, token)) {
        board.pos_.fullmove_number = std::stoi(token);
    }

    board.update_hash();
    board.update_occupied();
}

std::string generate_fen(const Board& board) {
    std::ostringstream oss;

    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            Square sq = square_from_coords(file, rank);
            PieceType pt = board.piece_on(sq);
            if (pt == PieceType::None) {
                empty++;
            } else {
                if (empty > 0) { oss << empty; empty = 0; }
                oss << piece_to_char(pt, board.color_on(sq));
            }
        }
        if (empty > 0) oss << empty;
        if (rank > 0) oss << '/';
    }

    oss << ' ' << (board.side_to_move() == Color::White ? 'w' : 'b');

    std::string castle;
    if (board.castle_rights() & static_cast<uint8_t>(CastleRight::WhiteKing)) castle += 'K';
    if (board.castle_rights() & static_cast<uint8_t>(CastleRight::WhiteQueen)) castle += 'Q';
    if (board.castle_rights() & static_cast<uint8_t>(CastleRight::BlackKing)) castle += 'k';
    if (board.castle_rights() & static_cast<uint8_t>(CastleRight::BlackQueen)) castle += 'q';
    oss << ' ' << (castle.empty() ? "-" : castle);

    if (board.ep_square() != Square::None) {
        int f = file_of(board.ep_square());
        int r = rank_of(board.ep_square());
        oss << ' ' << char('a' + f) << char('1' + r);
    } else {
        oss << " -";
    }

    oss << ' ' << board.halfmove_clock() << ' ' << board.fullmove_number();
    return oss.str();
}

} // namespace chess