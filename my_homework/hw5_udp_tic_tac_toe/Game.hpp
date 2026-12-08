#pragma once
#include <array>
#include <string>

class Game {
public:
    Game() { reset(); }
    void reset() { board_.fill('.'); turn_ = 'X'; }

    char currentTurn() const { return turn_; }

    char winner() const {
        constexpr int lines[8][3] = {
            {0,1,2},{3,4,5},{6,7,8},
            {0,3,6},{1,4,7},{2,5,8},
            {0,4,8},{2,4,6}
        };
        for (const auto& line : lines) {
            const char c = board_[line[0]];
            if (c != '.' && c == board_[line[1]] && c == board_[line[2]]) return c;
        }
        return '.';
    }

    bool isDraw() const {
        if (winner() != '.') return false;
        for (char c : board_) if (c == '.') return false;
        return true;
    }
    bool finished() const { return winner() != '.' || isDraw(); }

    std::string move(char player, int cell) {
        if (finished()) return "ERROR: game finished";
        if (player != turn_) return "ERROR: not your turn";
        if (cell < 1 || cell > 9) return "ERROR: invalid cell";
        if (board_[static_cast<std::size_t>(cell - 1)] != '.') return "ERROR: cell occupied";
        board_[static_cast<std::size_t>(cell - 1)] = player;
        if (!finished()) turn_ = turn_ == 'X' ? 'O' : 'X';
        return "OK";
    }

    std::string serialize() const { return std::string(board_.begin(), board_.end()); }
private:
    std::array<char, 9> board_{};
    char turn_ = 'X';
};
