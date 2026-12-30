#include "parallax/app.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>

namespace parallax {
namespace {

using Type = Key::Type;

const std::vector<std::string> kMenu = {"Two players", "Play against Stockfish", "Help", "Quit"};
const std::vector<std::string> kLevels = {"Beginner", "Easy", "Medium", "Hard", "Expert", "Impossible"};
const std::vector<std::string> kColours = {"Play White", "Play Black", "Random"};
const std::vector<std::string> kHelp = {
    "Arrows      move the cursor",
    "Enter       select a piece, then its destination",
    "e2e4 Enter  type a move (e7e8q to promote directly)",
    "Esc         clear selection or input",
    "u / y       undo / redo",
    "o           flip the board",
    "t           claim a draw",
    "x           cancel a premove",
    "s           save the game as PGN",
    "n / m       new game / main menu",
    "p           restart a failed engine",
    "Q, Ctrl-C   quit",
    ":fen        show the position      :fen <FEN>   set it",
    ":save FILE  export PGN             :load FILE   import PGN",
};

std::size_t size_of_menu(int screen) {
    return screen == 0 ? kMenu.size() : screen == 1 ? kLevels.size() : kColours.size();
}

}  // namespace

void App::start_game() {
    const bool bot = session_.bot, white = session_.human_white;
    session_ = Session{};
    session_.bot = bot;
    session_.human_white = white;
    screen_ = Screen::Game;
    modal_ = Modal::None;
    selected_ = -1;
    input_.clear();
    message_.clear();
    dismissed_ = false;
    flipped_ = bot && !white;
    cursor_ = flipped_ ? 52 : 12;
    engine_.shutdown();
    if (bot && !engine_.start(engine_path_, difficulty_)) message_ = engine_.error();
}

void App::to_menu() {
    engine_.shutdown();
    screen_ = Screen::Menu;
    modal_ = Modal::None;
    choice_ = 0;
    message_.clear();
}

void App::changed() {
    engine_.cancel();
    selected_ = -1;
    input_.clear();
    dismissed_ = false;
}

void App::key(const Key& k) {
    if (screen_ == Screen::Help) screen_ = back_;
    else if (screen_ == Screen::Game) game_key(k);
    else menu_key(k);
}

void App::menu_key(const Key& k) {
    const int count = static_cast<int>(size_of_menu(static_cast<int>(screen_)));
    if (k.type == Type::Up) choice_ = (choice_ + count - 1) % count;
    else if (k.type == Type::Down) choice_ = (choice_ + 1) % count;
    else if (k.type == Type::Escape) { screen_ = Screen::Menu; choice_ = 0; }
    else if (k.type == Type::Char && k.ch == 'Q') quit_ = true;
    else if (k.type == Type::Enter) {
        if (screen_ == Screen::Menu) {
            if (choice_ == 0) { session_.bot = false; session_.human_white = true; start_game(); }
            else if (choice_ == 1) { screen_ = Screen::Difficulty; choice_ = 2; }
            else if (choice_ == 2) { back_ = screen_; screen_ = Screen::Help; }
            else quit_ = true;
        } else if (screen_ == Screen::Difficulty) {
            difficulty_ = static_cast<Difficulty>(choice_);
            screen_ = Screen::Colour;
            choice_ = 0;
        } else {
            session_.bot = true;
            session_.human_white = choice_ == 0 || (choice_ == 2 && std::time(nullptr) % 2 == 0);
            start_game();
        }
    }
}

void App::attempt(Move m) {
    const Position& p = session_.game.position();
    const char piece = p.board[m.from];
    const bool promotes = (piece == 'P' && m.to / 8 == 7) || (piece == 'p' && m.to / 8 == 0);
    if (promotes && !m.promotion) {
        const bool possible = !session_.human_turn() || [&] {
            const auto legal = p.legal_moves();
            return std::any_of(legal.begin(), legal.end(),
                               [&](Move l) { return l.from == m.from && l.to == m.to; });
        }();
        if (possible) {
            pending_ = m;
            modal_ = Modal::Promotion;
            return;
        }
    }
    switch (session_.submit(m)) {
        case Session::Submit::Played:
            message_.clear();
            dismissed_ = false;
            // In a two-player game the cursor moves to the side about to play.
            if (!session_.bot) cursor_ = session_.game.position().white ? 12 : 52;
            break;
        case Session::Submit::Queued: message_ = "Premove queued: " + to_uci(m) + " (x cancels)"; break;
        case Session::Submit::Rejected: message_ = "Illegal move: " + to_uci(m); break;
    }
}

void App::activate(int sq) {
    if (session_.game.over()) return;
    const Position& p = session_.game.position();
    const bool white = session_.bot ? session_.human_white : p.white;
    const bool own = p.board[sq] != ' ' && is_white_piece(p.board[sq]) == white;
    if (selected_ == sq) selected_ = -1;
    else if (own) selected_ = sq;
    else if (selected_ >= 0) {
        const Move m{selected_, sq};
        selected_ = -1;
        attempt(m);
    }
}

void App::game_key(const Key& k) {
    const char c = k.type == Type::Char ? k.ch : 0;

    if (modal_ == Modal::Command) {
        if (k.type == Type::Escape) modal_ = Modal::None;
        else if (k.type == Type::Backspace && !command_.empty()) command_.pop_back();
        else if (k.type == Type::Enter) { modal_ = Modal::None; command(command_); }
        else if (c && command_.size() < 200) command_ += c;
        return;
    }
    if (modal_ == Modal::Promotion) {
        const char piece = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (piece && std::string("qrbn").find(piece) != std::string::npos) {
            modal_ = Modal::None;
            pending_.promotion = piece;
            attempt(pending_);
        } else if (k.type == Type::Escape) modal_ = Modal::None;
        return;
    }
    if (modal_ != Modal::None) {
        const Modal which = modal_;
        modal_ = Modal::None;
        if (c != 'y' && c != 'Y') return;
        if (which == Modal::ConfirmNew) start_game();
        else if (which == Modal::ConfirmMenu) to_menu();
        else quit_ = true;
        return;
    }

    const bool active = !session_.game.over() && !session_.game.moves().empty();
    const int flip = flipped_ ? -1 : 1;
    auto step = [&](int df, int dr) {
        const int f = std::clamp(cursor_ % 8 + df * flip, 0, 7);
        const int r = std::clamp(cursor_ / 8 + dr * flip, 0, 7);
        cursor_ = r * 8 + f;
    };
    switch (k.type) {
        case Type::Up: step(0, 1); return;
        case Type::Down: step(0, -1); return;
        case Type::Left: step(-1, 0); return;
        case Type::Right: step(1, 0); return;
        case Type::Escape: selected_ = -1; input_.clear(); dismissed_ = true; return;
        case Type::Backspace: if (!input_.empty()) input_.pop_back(); return;
        case Type::Enter:
            if (input_.empty()) { activate(cursor_); return; }
            if (input_.size() >= 4) {
                auto file = [](char x) { return x >= 'a' && x <= 'h'; };
                auto rank = [](char x) { return x >= '1' && x <= '8'; };
                if (file(input_[0]) && rank(input_[1]) && file(input_[2]) && rank(input_[3])) {
                    Move m{(input_[1] - '1') * 8 + input_[0] - 'a', (input_[3] - '1') * 8 + input_[2] - 'a'};
                    if (input_.size() == 5) m.promotion = input_[4];
                    input_.clear();
                    selected_ = -1;
                    if (!session_.game.over()) attempt(m);
                    return;
                }
            }
            message_ = "Moves look like e2e4";
            input_.clear();
            return;
        case Type::Char: break;
    }

    // Files and ranks build a typed move; q, r, b, n finish a promotion.
    const bool coordinate = (c >= 'a' && c <= 'h') || (c >= '1' && c <= '8');
    const bool promotion = input_.size() == 4 && std::string("qrbn").find(c) != std::string::npos;
    if ((coordinate && input_.size() < 4) || promotion) {
        input_ += c;
        return;
    }
    switch (c) {
        case 'u': if (session_.undo()) { changed(); message_ = "Undone"; } break;
        case 'y': if (session_.redo()) { changed(); message_ = "Redone"; } break;
        case 'o': flipped_ = !flipped_; break;
        case 't': message_ = session_.game.claim_draw() ? "Draw claimed" : "No draw can be claimed"; break;
        case 'x': session_.premove.reset(); message_ = "Premove cancelled"; break;
        case 's': save(""); break;
        case 'n': if (active) modal_ = Modal::ConfirmNew; else start_game(); break;
        case 'm': if (active) modal_ = Modal::ConfirmMenu; else to_menu(); break;
        case 'Q': if (active) modal_ = Modal::ConfirmQuit; else quit_ = true; break;
        case 'p':
            if (session_.bot && engine_.state() == UciEngine::State::Failed)
                message_ = engine_.start(engine_path_, difficulty_) ? "Engine restarted" : engine_.error();
            break;
        case '?': back_ = screen_; screen_ = Screen::Help; break;
        case ':': command_.clear(); modal_ = Modal::Command; break;
        default: break;
    }
}

void App::command(const std::string& line) {
    std::istringstream in(line);
    std::string verb, rest;
    in >> verb;
    std::getline(in >> std::ws, rest);
    if (verb == "fen" && rest.empty()) {
        message_ = session_.game.position().fen();
    } else if (verb == "fen") {
        const auto p = Position::from_fen(rest);
        if (!p) { message_ = "Invalid FEN"; return; }
        session_.game = Game(*p);
        session_.premove.reset();
        changed();
        message_ = "Position loaded";
    } else if (verb == "save") {
        save(rest);
    } else if (verb == "load" && !rest.empty()) {
        load(rest);
    } else if (verb == "quit") {
        quit_ = true;
    } else {
        message_ = "Unknown command";
    }
}

void App::save(std::string path) {
    if (path.empty()) {
        char name[48] = "parallax.pgn";
        const std::time_t now = std::time(nullptr);
        if (const std::tm* tm = std::localtime(&now))
            std::strftime(name, sizeof name, "parallax-%Y%m%d-%H%M%S.pgn", tm);
        path = name;
    }
    const char* engine = "Stockfish";
    const char* white = !session_.bot ? "Player 1" : session_.human_white ? "Player" : engine;
    const char* black = !session_.bot ? "Player 2" : session_.human_white ? engine : "Player";
    std::ofstream out(path);
    out << to_pgn(session_.game, white, black);
    out.close();
    message_ = out ? "Saved " + path : "Could not write " + path;
}

void App::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) { message_ = "Could not open " + path; return; }
    std::string text;
    // Bounded so that a wrong path such as a device cannot exhaust memory.
    for (char c; text.size() < (1u << 20) && in.get(c);) text += c;
    std::string error;
    auto game = from_pgn(text, error);
    if (!game) { message_ = "PGN: " + error; return; }
    session_.game = std::move(*game);
    session_.premove.reset();
    changed();
    message_ = "Loaded " + path;
}

void App::tick() {
    if (screen_ == Screen::Menu || !session_.bot) return;
    const auto before = engine_.state();
    const auto event = engine_.poll();
    if (event == UciEngine::Event::BestMove && session_.engine_turn()) {
        const auto move = parse_uci(session_.game.position(), engine_.best_move());
        if (move && session_.engine_move(*move)) {
            message_ = session_.note;
            dismissed_ = false;
        } else {
            message_ = "Engine sent an illegal move (p restarts it)";
            engine_.shutdown();
        }
        return;
    }
    if (engine_.state() == UciEngine::State::Failed && before != UciEngine::State::Failed)
        message_ = engine_.error() + " (p retries)";
    if (engine_.state() == UciEngine::State::Idle && session_.engine_turn())
        engine_.search(session_.game.uci_position());
}

BoardState App::board_state() const {
    BoardState s;
    const Position& p = session_.game.position();
    s.pieces = p.board;
    s.flipped = flipped_;
    if (!session_.game.moves().empty()) {
        s.marks[session_.game.moves().back().from] |= kLastMove;
        s.marks[session_.game.moves().back().to] |= kLastMove;
    }
    if (p.in_check()) s.marks[p.king(p.white)] |= kCheck;
    if (session_.premove) {
        s.marks[session_.premove->from] |= kPremove;
        s.marks[session_.premove->to] |= kPremove;
    }
    if (selected_ >= 0) {
        s.marks[selected_] |= kSelected;
        if (session_.human_turn())
            for (const Move m : p.legal_moves())
                if (m.from == selected_) s.marks[m.to] |= kLegal;
    }
    if (!session_.game.over()) s.marks[cursor_] |= kCursor;
    return s;
}

Canvas App::render(int columns, int rows) const {
    Canvas c;
    c.reset(std::max(columns, 1), std::max(rows, 1));
    if (columns < 64 || rows < 24) {
        c.text(0, 0, "Terminal too small.");
        c.text(0, 1, "Parallax Chess needs 64x24;");
        c.text(0, 2, "this one is " + std::to_string(columns) + "x" + std::to_string(rows) + ".");
        c.text(0, 3, "Resize, or press Ctrl-C.");
        return c;
    }
    if (screen_ == Screen::Game) {
        render_game(c);
        return c;
    }
    c.text(4, 1, "PARALLAX CHESS", Style::Bold);
    if (screen_ == Screen::Help) {
        for (std::size_t i = 0; i < kHelp.size(); ++i) c.text(4, 3 + static_cast<int>(i), kHelp[i]);
        c.text(4, rows - 2, "Press any key to return.");
        return c;
    }
    const auto& items = screen_ == Screen::Menu ? kMenu : screen_ == Screen::Difficulty ? kLevels : kColours;
    c.text(4, 3, screen_ == Screen::Menu ? "" : screen_ == Screen::Difficulty ? "Difficulty" : "Your colour");
    for (std::size_t i = 0; i < items.size(); ++i) {
        const bool on = static_cast<int>(i) == choice_;
        c.text(4, 5 + static_cast<int>(i), (on ? "> " : "  ") + items[i], on ? Style::Bold : Style::Plain);
    }
    c.text(4, rows - 2, "Up/Down choose, Enter confirm, Esc back");
    if (!message_.empty()) c.text(4, rows - 4, message_);
    return c;
}

void App::render_game(Canvas& c) const {
    const Game& game = session_.game;
    const Layout layout = c.width >= board_width(Layout::Full) + 20 && c.height >= board_height(Layout::Full) + 4
                              ? Layout::Full : Layout::Compact;
    Canvas board;
    draw_board(board_state(), layout, board);

    std::string title = "PARALLAX CHESS  ";
    title += session_.bot ? std::string("vs Stockfish, ") + preset(difficulty_).name : "two players";
    c.text(0, 0, title, Style::Bold);
    c.blit(board, 0, 1);

    // Side panel: status, captured pieces and the move list.
    const int x = board.width + 1;
    std::string white_took, black_took;
    for (std::size_t i = 0; i < game.moves().size(); ++i) {
        const Position& before = game.positions()[i];
        const Move m = game.moves()[i];
        char taken = before.board[m.to];
        if (m.to == before.ep && (before.board[m.from] | 0x20) == 'p') taken = before.white ? 'p' : 'P';
        if (taken != ' ') (before.white ? white_took : black_took) += taken;
    }
    int y = 1;
    const Position& p = game.position();
    if (game.over()) c.text(x, y++, "Game over " + game.result(), Style::Bold);
    else c.text(x, y++, p.white ? "White to move" : "Black to move", Style::Bold);
    if (!game.over() && p.in_check()) c.text(x, y++, "CHECK", Style::Bold);
    if (session_.bot && session_.engine_turn()) {
        const bool failed = engine_.state() == UciEngine::State::Failed;
        c.text(x, y++, failed ? "Engine offline" : "Thinking...");
    }
    if (game.can_claim()) c.text(x, y++, "t: claim draw");
    if (session_.premove) c.text(x, y++, "Next: " + to_uci(*session_.premove));
    ++y;
    c.text(x, y++, "W took " + white_took);
    c.text(x, y++, "B took " + black_took);
    ++y;

    std::vector<std::string> history;
    for (std::size_t i = 0; i < game.moves().size(); ++i) {
        const Position& before = game.positions()[i];
        const std::string number = std::to_string(before.fullmove) + ".";
        std::string move = game.san_moves()[i];
        if (before.white) history.push_back(number + move);
        else if (history.empty()) history.push_back(number + ".." + move);
        else history.back() += " " + move;
    }
    const int room = std::max(0, board.height - y + 1);
    const int skip = std::max(0, static_cast<int>(history.size()) - room);
    for (std::size_t i = static_cast<std::size_t>(skip); i < history.size(); ++i) c.text(x, y++, history[i]);

    const int bottom = board.height + 1;
    std::string message = message_;
    if (game.over() && message.empty()) message = game.describe();
    // A FEN can be longer than the line, so wrap onto the input line.
    c.text(0, bottom, message.substr(0, static_cast<std::size_t>(c.width)));
    const bool wrapped = message.size() > static_cast<std::size_t>(c.width);
    if (wrapped) c.text(0, bottom + 1, message.substr(static_cast<std::size_t>(c.width)));

    if (modal_ == Modal::Command) c.text(0, bottom + 1, ":" + command_ + "_");
    else if (modal_ == Modal::Promotion) c.text(0, bottom + 1, "Promote to: q r b n (Esc cancels)", Style::Bold);
    else if (modal_ == Modal::ConfirmNew) c.text(0, bottom + 1, "Abandon this game and start again? y/n", Style::Bold);
    else if (modal_ == Modal::ConfirmMenu) c.text(0, bottom + 1, "Abandon this game? y/n", Style::Bold);
    else if (modal_ == Modal::ConfirmQuit) c.text(0, bottom + 1, "Quit without saving? y/n", Style::Bold);
    else if (!wrapped) c.text(0, bottom + 1, "Move: " + input_ + "_");
    c.text(0, bottom + 2, "arrows Enter  u/y undo  o flip  s save  n new  m menu  ? help");

    if (game.over() && !dismissed_ && modal_ == Modal::None) {
        const std::string lines[] = {game.describe() + "  " + game.result(), "",
                                     "n new game   s save PGN", "m menu       Esc view board"};
        const int w = 40, left = (board.width - w) / 2, top = 1 + board.height / 2 - 3;
        const std::string edge = "+" + std::string(w - 2, '-') + "+";
        c.text(left, top, edge, Style::Bold);
        for (int i = 0; i < 4; ++i) {
            std::string body = "  " + lines[i];
            body.resize(w - 2, ' ');
            c.text(left, top + 1 + i, "|" + body + "|", Style::Bold);
        }
        c.text(left, top + 5, edge, Style::Bold);
    }
}

}  // namespace parallax
