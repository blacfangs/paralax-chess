#pragma once
#include <string>

#include "parallax/game.hpp"
#include "parallax/uci_engine.hpp"

namespace parallax {

struct Key {
    enum class Type { Char, Up, Down, Left, Right, Enter, Escape, Backspace };
    Type type = Type::Char;
    char ch = 0;
};

// All interface state. It has no terminal dependency, so tests can drive it.
class App {
public:
    explicit App(std::string engine_path = "stockfish") : engine_path_(std::move(engine_path)) {}

    void key(const Key& k);
    void tick();  // advances the engine
    [[nodiscard]] Canvas render(int columns, int rows) const;

    [[nodiscard]] bool quit() const { return quit_; }
    [[nodiscard]] const Session& session() const { return session_; }
    [[nodiscard]] const std::string& message() const { return message_; }

private:
    enum class Screen { Menu, Difficulty, Colour, Game, Help };
    enum class Modal { None, Promotion, ConfirmNew, ConfirmMenu, ConfirmQuit, Command };

    void menu_key(const Key& k);
    void game_key(const Key& k);
    void activate(int square);
    void attempt(Move m);
    void start_game();
    void to_menu();
    void changed();  // the position was replaced; discard stale engine work
    void command(const std::string& line);
    void save(std::string path);
    void load(const std::string& path);
    [[nodiscard]] BoardState board_state() const;
    void render_game(Canvas& c) const;

    Session session_;
    UciEngine engine_;
    std::string engine_path_, message_, input_, command_;
    Screen screen_ = Screen::Menu;
    Screen back_ = Screen::Menu;  // where help returns to
    Modal modal_ = Modal::None;
    Difficulty difficulty_ = Difficulty::Medium;
    Move pending_{};
    int choice_ = 0;
    int cursor_ = 12;  // e2
    int selected_ = -1;
    bool flipped_ = false;
    bool dismissed_ = false;  // game-over box closed
    bool quit_ = false;
};

}  // namespace parallax
