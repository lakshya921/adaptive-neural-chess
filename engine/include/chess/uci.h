#pragma once
#include "types.h"
#include "board.h"
#include "search.h"
#include <string>
#include <functional>
#include <thread>
#include <vector>

namespace chess {

class UCIEngine {
public:
    UCIEngine();
    ~UCIEngine();

    void run();
    void stop();

    void set_option(const std::string& name, const std::string& value);
    std::string get_option(const std::string& name) const;

    void set_position(const std::string& fen, const std::vector<std::string>& moves);
    void go(const std::vector<std::string>& args);
    void print_info(const SearchInfo& info);

private:
    Board board_;
    Search search_;
    SearchLimits limits_;
    SearchOptions options_;
    std::atomic<bool> running_{false};
    std::thread search_thread_;

    void parse_command(const std::string& line);
    void handle_uci();
    void handle_isready();
    void handle_ucinewgame();
    void handle_position(const std::vector<std::string>& tokens);
    void handle_go(const std::vector<std::string>& tokens);
    void handle_stop();
    void handle_ponderhit();
    void handle_quit();
    void handle_setoption(const std::vector<std::string>& tokens);
    void search_thread_func();
    std::vector<std::string> tokenize(const std::string& line);
};

Move uci_to_move(const std::string& uci, const Board& board);
std::string move_to_uci(Move move);

} // namespace chess