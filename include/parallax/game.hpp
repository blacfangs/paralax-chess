#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "parallax/chess.hpp"

namespace parallax {

enum class Status { Playing, Checkmate, Stalemate, Insufficient, SeventyFive, Fivefold, Claimed };

// A game record: every position, the moves between them and the redo stack.
class Game {
public:
    Game() : Game(Position::start()) {}
    explicit Game(const Position& start);

    [[nodiscard]] const Position& position() const { return positions_.back(); }
    [[nodiscard]] const std::vector<Position>& positions() const { return positions_; }
    [[nodiscard]] const std::vector<Move>& moves() const { return moves_; }
    [[nodiscard]] const std::vector<std::string>& san_moves() const { return san_; }
    [[nodiscard]] Status status() const { return status_; }
    [[nodiscard]] bool over() const { return status_ != Status::Playing; }
    // "1-0", "0-1", "1/2-1/2" or "*".
    [[nodiscard]] std::string result() const;
    [[nodiscard]] std::string describe() const;
    // Threefold repetition or the fifty-move rule.
    [[nodiscard]] bool can_claim() const;
    bool claim_draw();
    bool play(Move m);
    bool undo();
    bool redo();
    // UCI "position" command, including history so the engine sees repetitions.
    [[nodiscard]] std::string uci_position() const;

private:
    bool apply(Move m);
    [[nodiscard]] int repetitions() const;
    void update_status();

    std::vector<Position> positions_;
    std::vector<std::string> keys_, san_;
    std::vector<Move> moves_, redo_;
    Status status_ = Status::Playing;
};

[[nodiscard]] std::string to_pgn(const Game& g, std::string_view white, std::string_view black);
[[nodiscard]] std::optional<Game> from_pgn(std::string_view text, std::string& error);

// Turn handling and premoves, independent of the interface.
struct Session {
    Game game;
    bool bot = false;
    bool human_white = true;
    std::optional<Move> premove;
    std::string note;

    enum class Submit { Played, Queued, Rejected };

    [[nodiscard]] bool human_turn() const { return !bot || game.position().white == human_white; }
    [[nodiscard]] bool engine_turn() const { return !game.over() && !human_turn(); }
    Submit submit(Move m);
    bool engine_move(Move m);
    bool undo();
    bool redo();
};

}  // namespace parallax
