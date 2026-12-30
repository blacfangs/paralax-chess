#include "parallax/game.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <map>

namespace parallax {
namespace {

// Identity of a position for repetition. En passant only counts when a
// capture is actually legal.
std::string repetition_key(const Position& p) {
    Position k = p;
    k.halfmove = 0;
    k.fullmove = 1;
    if (k.ep >= 0) {
        const auto moves = p.legal_moves();
        const bool usable = std::any_of(moves.begin(), moves.end(), [&](Move m) {
            return m.to == p.ep && (p.board[m.from] == 'P' || p.board[m.from] == 'p');
        });
        if (!usable) k.ep = -1;
    }
    return k.fen();
}

// Bare kings, a single minor piece, or only bishops on one square colour.
bool insufficient(const Position& p) {
    int knights = 0, bishops[2] = {0, 0};
    for (int sq = 0; sq < 64; ++sq) {
        switch (p.board[sq] | 0x20) {
            case ' ': case 'k': break;
            case 'n': ++knights; break;
            case 'b': ++bishops[(sq / 8 + sq % 8) % 2]; break;
            default: return false;
        }
    }
    const int total = knights + bishops[0] + bishops[1];
    return total <= 1 || (knights == 0 && (bishops[0] == 0 || bishops[1] == 0));
}

}  // namespace

Game::Game(const Position& start) : positions_{start}, keys_{repetition_key(start)} { update_status(); }

int Game::repetitions() const {
    return static_cast<int>(std::count(keys_.begin(), keys_.end(), keys_.back()));
}

void Game::update_status() {
    const Position& p = position();
    if (p.legal_moves().empty()) status_ = p.in_check() ? Status::Checkmate : Status::Stalemate;
    else if (insufficient(p)) status_ = Status::Insufficient;
    else if (p.halfmove >= 150) status_ = Status::SeventyFive;
    else if (repetitions() >= 5) status_ = Status::Fivefold;
    else status_ = Status::Playing;
}

std::string Game::result() const {
    if (status_ == Status::Playing) return "*";
    if (status_ == Status::Checkmate) return position().white ? "0-1" : "1-0";
    return "1/2-1/2";
}

std::string Game::describe() const {
    switch (status_) {
        case Status::Checkmate: return position().white ? "Checkmate: Black wins" : "Checkmate: White wins";
        case Status::Stalemate: return "Draw by stalemate";
        case Status::Insufficient: return "Draw: insufficient material";
        case Status::SeventyFive: return "Draw: seventy-five-move rule";
        case Status::Fivefold: return "Draw: fivefold repetition";
        case Status::Claimed: return "Draw claimed";
        case Status::Playing: break;
    }
    return std::string(position().white ? "White" : "Black") + " to move" + (position().in_check() ? " - check" : "");
}

bool Game::can_claim() const { return !over() && (position().halfmove >= 100 || repetitions() >= 3); }

bool Game::claim_draw() {
    if (!can_claim()) return false;
    status_ = Status::Claimed;
    return true;
}

bool Game::apply(Move m) {
    if (over()) return false;
    const auto legal = position().legal_moves();
    if (std::find(legal.begin(), legal.end(), m) == legal.end()) return false;
    san_.push_back(san(position(), m));
    Position next = position();
    next.play(m);
    positions_.push_back(next);
    keys_.push_back(repetition_key(next));
    moves_.push_back(m);
    update_status();
    return true;
}

bool Game::play(Move m) {
    if (!apply(m)) return false;
    redo_.clear();
    return true;
}

bool Game::undo() {
    if (status_ == Status::Claimed) { update_status(); return true; }
    if (moves_.empty()) return false;
    redo_.push_back(moves_.back());
    moves_.pop_back();
    positions_.pop_back();
    keys_.pop_back();
    san_.pop_back();
    update_status();
    return true;
}

bool Game::redo() {
    if (redo_.empty() || !apply(redo_.back())) return false;
    redo_.pop_back();
    return true;
}

std::string Game::uci_position() const {
    std::string s = "position fen " + positions_.front().fen();
    if (!moves_.empty()) s += " moves";
    for (const Move m : moves_) s += ' ' + to_uci(m);
    return s;
}

std::string to_pgn(const Game& g, std::string_view white, std::string_view black) {
    char date[11] = "????.??.??";
    const std::time_t now = std::time(nullptr);
    if (const std::tm* tm = std::localtime(&now)) std::strftime(date, sizeof date, "%Y.%m.%d", tm);

    std::string out;
    auto tag = [&](const char* name, std::string_view value) {
        out += '[';
        out += name;
        out += " \"";
        out += value;
        out += "\"]\n";
    };
    tag("Event", "Casual game");
    tag("Site", "Parallax Chess");
    tag("Date", date);
    tag("Round", "-");
    tag("White", white);
    tag("Black", black);
    tag("Result", g.result());
    const Position& start = g.positions().front();
    if (start.fen() != Position::start().fen()) {
        tag("SetUp", "1");
        tag("FEN", start.fen());
    }
    out += '\n';

    std::string line;
    auto word = [&](const std::string& w) {
        if (!line.empty() && line.size() + w.size() + 1 > 79) {
            out += line + '\n';
            line.clear();
        }
        if (!line.empty()) line += ' ';
        line += w;
    };
    for (std::size_t i = 0; i < g.moves().size(); ++i) {
        const Position& p = g.positions()[i];
        if (p.white) word(std::to_string(p.fullmove) + '.');
        else if (i == 0) word(std::to_string(p.fullmove) + "...");
        word(g.san_moves()[i]);
    }
    word(g.result());
    return out + line + '\n';
}

std::optional<Game> from_pgn(std::string_view text, std::string& error) {
    std::map<std::string, std::string> tags;
    std::vector<std::string> words;
    std::string word;
    int variation = 0;
    auto flush = [&] {
        if (!word.empty() && variation == 0) words.push_back(word);
        word.clear();
    };
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        const bool line_start = i == 0 || text[i - 1] == '\n';
        if (c == '{') {
            flush();
            while (i < text.size() && text[i] != '}') ++i;
        } else if (c == ';' || (c == '%' && line_start)) {
            flush();
            while (i + 1 < text.size() && text[i + 1] != '\n') ++i;
        } else if (c == '[' && line_start && words.empty()) {
            const auto end = text.find('\n', i);
            const auto line = text.substr(i, end == std::string_view::npos ? end : end - i);
            const auto space = line.find(' '), open = line.find('"'), close = line.rfind('"');
            if (space != std::string_view::npos && open != std::string_view::npos && close > open)
                tags[std::string(line.substr(1, space - 1))] = line.substr(open + 1, close - open - 1);
            i += line.size() - 1;
        } else if (c == '(' || c == ')') {
            flush();
            variation = std::max(0, variation + (c == '(' ? 1 : -1));
        } else if (std::isspace(static_cast<unsigned char>(c)) || c == '.') {
            // A move number such as "12." or "12..." is dropped with its dots.
            if (c == '.' && !word.empty() && word.find_first_not_of("0123456789") == std::string::npos) word.clear();
            flush();
        } else {
            word += c;
        }
    }
    flush();

    Position start = Position::start();
    if (const auto it = tags.find("FEN"); it != tags.end()) {
        const auto p = Position::from_fen(it->second);
        if (!p) { error = "invalid FEN tag"; return std::nullopt; }
        start = *p;
    }
    Game g(start);
    std::string result = tags.count("Result") ? tags["Result"] : "*";
    for (const auto& w : words) {
        if (w == "1-0" || w == "0-1" || w == "1/2-1/2" || w == "*") { result = w; break; }
        if (w[0] == '$') continue;
        const auto m = parse_san(g.position(), w);
        if (!m || !g.play(*m)) { error = "illegal or unreadable move '" + w + "'"; return std::nullopt; }
    }
    if (result == "1/2-1/2") g.claim_draw();
    return g;
}

Session::Submit Session::submit(Move m) {
    if (game.over()) return Submit::Rejected;
    if (human_turn()) {
        premove.reset();
        return game.play(m) ? Submit::Played : Submit::Rejected;
    }
    const char piece = game.position().board[m.from];
    if (piece == ' ' || is_white_piece(piece) != human_white || m.from == m.to) return Submit::Rejected;
    premove = m;
    return Submit::Queued;
}

bool Session::engine_move(Move m) {
    if (!game.play(m)) return false;
    note.clear();
    if (premove) {
        const Move queued = *premove;
        premove.reset();
        if (!game.over())
            note = game.play(queued) ? "Premove played" : "Premove " + to_uci(queued) + " was no longer legal";
    }
    return true;
}

bool Session::undo() {
    premove.reset();
    if (!game.undo()) return false;
    while (bot && !human_turn() && game.undo()) {}
    return true;
}

bool Session::redo() {
    premove.reset();
    if (!game.redo()) return false;
    while (bot && !human_turn() && game.redo()) {}
    return true;
}

}  // namespace parallax
