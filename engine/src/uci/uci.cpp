#include "chess/uci.h"
#include "chess/board.h"
#include "chess/search.h"
#include "chess/fen.h"
#include <iostream>
#include <sstream>
#include <chrono>
#include <thread>

namespace chess {

UCIEngine::UCIEngine() {
    search_.set_callback([this](const SearchInfo& info) { print_info(info); });
}

UCIEngine::~UCIEngine() {
    stop();
}

void UCIEngine::run() {
    running_ = true;
    std::string line;
    while (running_ && std::getline(std::cin, line)) {
        parse_command(line);
    }
}

void UCIEngine::stop() {
    running_ = false;
    search_.stop();
    if (search_thread_.joinable()) search_thread_.join();
}

void UCIEngine::parse_command(const std::string& line) {
    auto tokens = tokenize(line);
    if (tokens.empty()) return;

    if (tokens[0] == "uci") handle_uci();
    else if (tokens[0] == "isready") handle_isready();
    else if (tokens[0] == "ucinewgame") handle_ucinewgame();
    else if (tokens[0] == "position") handle_position(tokens);
    else if (tokens[0] == "go") handle_go(tokens);
    else if (tokens[0] == "stop") handle_stop();
    else if (tokens[0] == "ponderhit") handle_ponderhit();
    else if (tokens[0] == "quit") handle_quit();
    else if (tokens[0] == "setoption") handle_setoption(tokens);
}

std::vector<std::string> UCIEngine::tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string token;
    while (iss >> token) tokens.push_back(token);
    return tokens;
}

void UCIEngine::handle_uci() {
    std::cout << "id name AdaptiveChess 1.0\n";
    std::cout << "id author Lakshya Bhardwaj\n";
    std::cout << "option name Hash type spin default 16 min 1 max 1024\n";
    std::cout << "option name Threads type spin default 1 min 1 max 64\n";
    std::cout << "option name UseNNUE type check default true\n";
    std::cout << "option name UseNN type check default false\n";
    std::cout << "option name SkillLevel type spin default 20 min 0 max 20\n";
    std::cout << "option name Contempt type spin default 0 min -100 max 100\n";
    std::cout << "option name ClearHash type button\n";
    std::cout << "uciok\n";
}

void UCIEngine::handle_isready() {
    std::cout << "readyok\n";
}

void UCIEngine::handle_ucinewgame() {
    board_.reset();
    search_.clear_hash();
}

void UCIEngine::handle_position(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) return;

    size_t moves_idx = 0;
    std::string fen;

    if (tokens[1] == "startpos") {
        fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
        moves_idx = 2;
    } else if (tokens[1] == "fen") {
        std::vector<std::string> fen_tokens(tokens.begin() + 2, tokens.end());
        for (size_t i = 0; i < fen_tokens.size(); ++i) {
            if (fen_tokens[i] == "moves") { moves_idx = i + 3; break; }
            fen += fen_tokens[i] + " ";
        }
        if (!fen.empty()) fen.pop_back();
    }

    board_.set_fen(fen);
    search_.set_position(board_);

    if (moves_idx < tokens.size() && tokens[moves_idx] == "moves") {
        for (size_t i = moves_idx + 1; i < tokens.size(); ++i) {
            Move move = uci_to_move(tokens[i], board_);
            if (move != Move()) board_.make_move(move);
        }
        search_.set_position(board_);
    }
}

void UCIEngine::handle_go(const std::vector<std::string>& tokens) {
    limits_ = SearchLimits();

    for (size_t i = 1; i < tokens.size(); ++i) {
        if (tokens[i] == "wtime" && i + 1 < tokens.size()) limits_.time_left = std::stoi(tokens[++i]);
        else if (tokens[i] == "btime" && i + 1 < tokens.size()) limits_.time_left = std::stoi(tokens[++i]);
        else if (tokens[i] == "winc" && i + 1 < tokens.size()) limits_.increment = std::stoi(tokens[++i]);
        else if (tokens[i] == "binc" && i + 1 < tokens.size()) limits_.increment = std::stoi(tokens[++i]);
        else if (tokens[i] == "movestogo" && i + 1 < tokens.size()) limits_.moves_to_go = std::stoi(tokens[++i]);
        else if (tokens[i] == "depth" && i + 1 < tokens.size()) limits_.max_depth = std::stoi(tokens[++i]);
        else if (tokens[i] == "nodes" && i + 1 < tokens.size()) limits_.max_nodes = std::stoi(tokens[++i]);
        else if (tokens[i] == "movetime" && i + 1 < tokens.size()) limits_.movetime = std::stoi(tokens[++i]);
        else if (tokens[i] == "infinite") limits_.infinite = true;
        else if (tokens[i] == "ponder") limits_.ponder = true;
    }

    search_.set_limits(limits_);
    search_.set_options(options_);

    search_thread_ = std::thread([this]() {
        Move best = search_.search();
        if (best != Move()) {
            std::cout << "bestmove " << move_to_uci(best) << "\n";
        }
    });
}

void UCIEngine::handle_stop() {
    search_.stop();
}

void UCIEngine::handle_ponderhit() {
}

void UCIEngine::handle_quit() {
    stop();
}

void UCIEngine::handle_setoption(const std::vector<std::string>& tokens) {
    if (tokens.size() < 5 || tokens[1] != "name") return;

    std::string name;
    for (size_t i = 2; i < tokens.size() && tokens[i] != "value"; ++i) {
        if (i > 2) name += " ";
        name += tokens[i];
    }

    size_t value_idx = 0;
    for (size_t i = 0; i < tokens.size(); ++i) {
        if (tokens[i] == "value") { value_idx = i + 1; break; }
    }

    std::string value;
    for (size_t i = value_idx; i < tokens.size(); ++i) {
        if (i > value_idx) value += " ";
        value += tokens[i];
    }

    set_option(name, value);
}

void UCIEngine::set_option(const std::string& name, const std::string& value) {
    if (name == "Hash") {
        options_.hash_size = std::stoi(value);
        options_.clear_hash = true;
    } else if (name == "Threads") {
        options_.threads = std::stoi(value);
    } else if (name == "UseNNUE") {
        options_.use_nnue = (value == "true");
    } else if (name == "UseNN") {
        options_.use_nn = (value == "true");
    } else if (name == "SkillLevel") {
        options_.skill_level = std::stoi(value);
    } else if (name == "Contempt") {
        options_.contempt = std::stoi(value);
    } else if (name == "ClearHash") {
        search_.clear_hash();
    }
    search_.set_options(options_);
}

std::string UCIEngine::get_option(const std::string& name) const {
    if (name == "Hash") return std::to_string(options_.hash_size);
    if (name == "Threads") return std::to_string(options_.threads);
    if (name == "UseNNUE") return options_.use_nnue ? "true" : "false";
    if (name == "UseNN") return options_.use_nn ? "true" : "false";
    if (name == "SkillLevel") return std::to_string(options_.skill_level);
    if (name == "Contempt") return std::to_string(options_.contempt);
    return "";
}

void UCIEngine::print_info(const SearchInfo& info) {
    std::cout << "info depth " << info.depth
              << " score cp " << info.score
              << " nodes " << info.nodes
              << " nps " << info.nps
              << " hashfull " << info.hashfull
              << " time " << info.time_ms
              << " pv";

    for (const auto& m : info.pv) {
        std::cout << " " << move_to_uci(m);
    }
    std::cout << "\n";
}

Move uci_to_move(const std::string& uci, const Board& board) {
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
    if (uci.length() == 5) {
        char promo = uci[4];
        if (promo == 'q') flag = MoveFlag::QueenPromotion;
        else if (promo == 'r') flag = MoveFlag::RookPromotion;
        else if (promo == 'b') flag = MoveFlag::BishopPromotion;
        else if (promo == 'n') flag = MoveFlag::KnightPromotion;
    }

    PieceType pt = board.piece_on(from);
    if (pt == PieceType::King && abs(from_file - to_file) == 2) {
        flag = (to_file > from_file) ? MoveFlag::KingCastle : MoveFlag::QueenCastle;
    } else if (pt == PieceType::Pawn) {
        if (board.ep_square() == to && abs(from_file - to_file) == 1) {
            flag = MoveFlag::EpCapture;
        } else if (board.piece_on(to) != PieceType::None) {
            flag = MoveFlag::Capture;
            if (uci.length() == 5) {
                if (promo == 'q') flag = MoveFlag::QueenPromoCapture;
                else if (promo == 'r') flag = MoveFlag::RookPromoCapture;
                else if (promo == 'b') flag = MoveFlag::BishopPromoCapture;
                else if (promo == 'n') flag = MoveFlag::KnightPromoCapture;
            }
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
    } else if (board.piece_on(to) != PieceType::None) {
        flag = MoveFlag::Capture;
    }

    return Move(from, to, flag);
}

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

} // namespace chess