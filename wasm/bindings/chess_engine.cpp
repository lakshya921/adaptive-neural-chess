#include <emscripten/bind.h>
#include <emscripten/val.h>
#include "chess/board.h"
#include "chess/search.h"
#include "chess/uci.h"
#include "chess/storage.h"
#include "chess/training.h"
#include "chess/neural/network.h"
#include <memory>
#include <string>
#include <vector>

using namespace emscripten;
using namespace chess;

class WasmBoard {
public:
    WasmBoard() : board_(std::make_unique<Board>()) {}
    WasmBoard(const std::string& fen) : board_(std::make_unique<Board>()) { board_->set_fen(fen); }

    std::string get_fen() const { return board_->get_fen(); }
    void set_fen(const std::string& fen) { board_->set_fen(fen); }
    void reset() { board_->reset(); }

    val get_legal_moves() const {
        MoveList moves;
        board_->generate_legal_moves(moves);
        val arr = val::array();
        for (int i = 0; i < moves.count; ++i) {
            arr.set(i, move_to_uci(moves[i]));
        }
        return arr;
    }

    bool make_move(const std::string& uci) {
        Move move = uci_to_move(uci, *board_);
        if (move == Move()) return false;
        return board_->make_move(move);
    }

    void undo_move() {
    }

    std::string side_to_move() const {
        return board_->side_to_move() == Color::White ? "white" : "black";
    }

    GameResult game_result() const { return board_->game_result(); }
    bool in_check() const { return board_->in_check(); }
    bool is_checkmate() const { return board_->is_checkmate(); }
    bool is_stalemate() const { return board_->is_stalemate(); }
    bool is_draw() const { return board_->is_draw(); }

    val get_board_state() const {
        val state = val::object();
        val pieces = val::array();

        for (int sq = 0; sq < 64; ++sq) {
            Square s = Square(sq);
            PieceType pt = board_->piece_on(s);
            if (pt != PieceType::None) {
                val piece = val::object();
                piece.set("square", sq);
                piece.set("piece", piece_type_to_string(pt));
                piece.set("color", board_->color_on(s) == Color::White ? "white" : "black");
                pieces.set(pieces["length"].as<int>(), piece);
            }
        }
        state.set("pieces", pieces);
        state.set("side", side_to_move());
        state.set("castling", castling_string());
        state.set("ep", board_->ep_square() != Square::None ? square_index(board_->ep_square()) : -1);
        state.set("halfmove", board_->halfmove_clock());
        state.set("fullmove", board_->fullmove_number());
        return state;
    }

    std::string castling_string() const {
        std::string s;
        uint8_t rights = board_->castle_rights();
        if (rights & static_cast<uint8_t>(CastleRight::WhiteKing)) s += 'K';
        if (rights & static_cast<uint8_t>(CastleRight::WhiteQueen)) s += 'Q';
        if (rights & static_cast<uint8_t>(CastleRight::BlackKing)) s += 'k';
        if (rights & static_cast<uint8_t>(CastleRight::BlackQueen)) s += 'q';
        return s.empty() ? "-" : s;
    }

    const Position& get_position() const { return board_->pos_; }

private:
    std::unique_ptr<Board> board_;

    std::string piece_type_to_string(PieceType pt) {
        switch (pt) {
            case PieceType::Pawn: return "pawn";
            case PieceType::Knight: return "knight";
            case PieceType::Bishop: return "bishop";
            case PieceType::Rook: return "rook";
            case PieceType::Queen: return "queen";
            case PieceType::King: return "king";
            default: return "";
        }
    }
};

class WasmEngine {
public:
    WasmEngine() : search_(std::make_unique<Search>()) {
        search_->set_callback([this](const SearchInfo& info) {
            last_info_ = info;
        });
    }

    void set_position(const std::string& fen) {
        board_.set_fen(fen);
        search_->set_position(board_);
    }

    void set_position_from_board(const WasmBoard& board) {
        board_ = board;
        search_->set_position(board_);
    }

    std::string go(int depth = 10, int movetime = 0, int nodes = 0) {
        SearchLimits limits;
        limits.max_depth = depth;
        limits.movetime = movetime;
        limits.max_nodes = nodes;
        search_->set_limits(limits);

        Move best = search_->search();
        return move_to_uci(best);
    }

    void stop() { search_->stop(); }

    val get_info() const {
        val info = val::object();
        info.set("depth", last_info_.depth);
        info.set("score", last_info_.score);
        info.set("nodes", last_info_.nodes);
        info.set("nps", last_info_.nps);
        info.set("time", last_info_.time_ms);
        info.set("best_move", move_to_uci(last_info_.best_move));
        val pv = val::array();
        for (size_t i = 0; i < last_info_.pv.size(); ++i) {
            pv.set(i, move_to_uci(last_info_.pv[i]));
        }
        info.set("pv", pv);
        return info;
    }

    void set_option(const std::string& name, const std::string& value) {
        if (name == "Hash") search_->set_options({.hash_size = (size_t)std::stoi(value)});
        else if (name == "UseNNUE") search_->set_options({.use_nnue = value == "true"});
        else if (name == "UseNN") search_->set_options({.use_nn = value == "true"});
        else if (name == "SkillLevel") search_->set_options({.skill_level = std::stoi(value)});
    }

    val evaluate_position() const {
        val result = val::object();
        result.set("score", NNUE::evaluate(board_.pos_, board_.side_to_move()));
        return result;
    }

    const Board& get_board() const { return board_; }

private:
    Board board_;
    std::unique_ptr<Search> search_;
    SearchInfo last_info_;
};

class WasmTraining {
public:
    WasmTraining() : trainer_(std::make_unique<training::Trainer>()), selfPlay_(std::make_unique<training::SelfPlay>()) {}

    void add_game(const std::string& pgn, GameResult result) {
    }

    void add_example(val example) {
        training::TrainingExample ex;
        ex.position_fen = example["position_fen"].as<std::string>();
        ex.side_to_move = example["side_to_move"].as<std::string>() == "white" ? Color::White : Color::Black;
        ex.value_target = example["value_target"].as<float>();
        ex.game_result = example["game_result"].as<int>();
        ex.depth = example["depth"].as<int>();
        ex.timestamp = example["timestamp"].as<unsigned long long>();
        
        val policyVal = example["policy_target"];
        ex.policy_target.resize(policyVal["length"].as<int>());
        for (int i = 0; i < ex.policy_target.size(); ++i) {
            ex.policy_target[i] = policyVal[i].as<float>();
        }
        
        trainer_->add_example(ex);
    }

    void train_step() { trainer_->train_step(); }
    void train_epochs(int epochs) { trainer_->train_epochs(epochs); }
    int buffer_size() const { return trainer_->buffer_size(); }
    int training_steps() const { return trainer_->training_steps(); }

    void set_self_play_config(val config) {
        training::SelfPlayConfig cfg;
        cfg.num_games = config["num_games"].as<int>();
        cfg.max_moves = config["max_moves"].as<int>();
        cfg.temperature = config["temperature"].as<float>();
        cfg.temp_decay = config["temp_decay"].as<float>();
        cfg.temp_decay_moves = config["temp_decay_moves"].as<int>();
        cfg.search_depth = config["search_depth"].as<int>();
        cfg.search_nodes = config["search_nodes"].as<int>();
        cfg.use_dirichlet = config["use_dirichlet"].as<bool>();
        cfg.dirichlet_alpha = config["dirichlet_alpha"].as<float>();
        cfg.dirichlet_epsilon = config["dirichlet_epsilon"].as<float>();
        selfPlay_->set_network(trainer_->network_);
        selfPlay_->set_search_depth(cfg.search_depth);
        selfPlay_->set_search_nodes(cfg.search_nodes);
    }

    val self_play(int num_games) {
        std::vector<training::TrainingExample> all_examples;
        selfPlay_->generate_games(num_games, [&](const training::TrainingExample& ex) {
            all_examples.push_back(ex);
            trainer_->add_example(ex);
        });
        
        val result = val::array();
        for (size_t i = 0; i < all_examples.size(); ++i) {
            result.set(i, val::object());
        }
        return result;
    }

    void save_checkpoint(const std::string& path) { trainer_->save_checkpoint(path); }
    void load_checkpoint(const std::string& path) { trainer_->load_checkpoint(path); }

    val get_stats() const {
        val stats = val::object();
        stats.set("bufferSize", trainer_->buffer_size());
        stats.set("steps", trainer_->training_steps());
        stats.set("modelVersion", trainer_->training_steps() / 1000 + 1);
        return stats;
    }

private:
    std::unique_ptr<training::Trainer> trainer_;
    std::unique_ptr<training::SelfPlay> selfPlay_;
};

EMSCRIPTEN_BINDINGS(chess_engine) {
    enum_<Color>("Color")
        .value("White", Color::White)
        .value("Black", Color::Black)
        .value("None", Color::None);

    enum_<PieceType>("PieceType")
        .value("Pawn", PieceType::Pawn)
        .value("Knight", PieceType::Knight)
        .value("Bishop", PieceType::Bishop)
        .value("Rook", PieceType::Rook)
        .value("Queen", PieceType::Queen)
        .value("King", PieceType::King)
        .value("None", PieceType::None);

    enum_<GameResult>("GameResult")
        .value("Ongoing", GameResult::Ongoing)
        .value("WhiteWins", GameResult::WhiteWins)
        .value("BlackWins", GameResult::BlackWins)
        .value("Draw", GameResult::Draw);

    class_<WasmBoard>("Board")
        .constructor<>()
        .constructor<const std::string&>()
        .function("getFen", &WasmBoard::get_fen)
        .function("setFen", &WasmBoard::set_fen)
        .function("reset", &WasmBoard::reset)
        .function("getLegalMoves", &WasmBoard::get_legal_moves)
        .function("makeMove", &WasmBoard::make_move)
        .function("undoMove", &WasmBoard::undo_move)
        .function("sideToMove", &WasmBoard::side_to_move)
        .function("gameResult", &WasmBoard::game_result)
        .function("inCheck", &WasmBoard::in_check)
        .function("isCheckmate", &WasmBoard::is_checkmate)
        .function("isStalemate", &WasmBoard::is_stalemate)
        .function("isDraw", &WasmBoard::is_draw)
        .function("getBoardState", &WasmBoard::get_board_state);

    class_<WasmEngine>("Engine")
        .constructor<>()
        .function("setPosition", &WasmEngine::set_position)
        .function("go", &WasmEngine::go)
        .function("stop", &WasmEngine::stop)
        .function("getInfo", &WasmEngine::get_info)
        .function("setOption", &WasmEngine::set_option)
        .function("evaluatePosition", &WasmEngine::evaluate_position);

    class_<WasmTraining>("Training")
        .constructor<>()
        .function("addExample", &WasmTraining::add_example)
        .function("trainStep", &WasmTraining::train_step)
        .function("trainEpochs", &WasmTraining::train_epochs)
        .function("bufferSize", &WasmTraining::buffer_size)
        .function("trainingSteps", &WasmTraining::training_steps)
        .function("setSelfPlayConfig", &WasmTraining::set_self_play_config)
        .function("selfPlay", &WasmTraining::self_play)
        .function("saveCheckpoint", &WasmTraining::save_checkpoint)
        .function("loadCheckpoint", &WasmTraining::load_checkpoint)
        .function("getStats", &WasmTraining::get_stats);

    function("uciToMove", &uci_to_move);
    function("moveToUci", &move_to_uci);
}