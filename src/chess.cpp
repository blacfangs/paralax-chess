#include "parallax/chess.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace parallax {
namespace {

struct Step { int df, dr; };
constexpr Step kKnight[] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
// The first four are orthogonal, the last four diagonal.
constexpr Step kLines[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

// Destination of one step, or -1 when it leaves the board.
int offset(int sq, int df, int dr) {
    const int f = sq % 8 + df, r = sq / 8 + dr;
    return f < 0 || f > 7 || r < 0 || r > 7 ? -1 : r * 8 + f;
}

char lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

void pseudo_moves(const Position& p, std::vector<Move>& out) {
    for (int from = 0; from < 64; ++from) {
        const char piece = p.board[from];
        if (piece == ' ' || is_white_piece(piece) != p.white) continue;
        const char kind = lower(piece);
        auto empty_or_enemy = [&](int to) {
            return to >= 0 && (p.board[to] == ' ' || is_white_piece(p.board[to]) != p.white);
        };
        auto add = [&](int to) { if (empty_or_enemy(to)) out.push_back({from, to}); };

        if (kind == 'p') {
            const int dir = p.white ? 1 : -1;
            auto pawn = [&](int to) {
                if (to / 8 == 0 || to / 8 == 7)
                    for (const char promo : {'q', 'r', 'b', 'n'}) out.push_back({from, to, promo});
                else out.push_back({from, to});
            };
            const int one = offset(from, 0, dir);
            if (one >= 0 && p.board[one] == ' ') {
                pawn(one);
                const int two = offset(from, 0, 2 * dir);
                if (from / 8 == (p.white ? 1 : 6) && p.board[two] == ' ') pawn(two);
            }
            for (const int df : {-1, 1}) {
                const int to = offset(from, df, dir);
                if (to < 0) continue;
                if (to == p.ep || (p.board[to] != ' ' && is_white_piece(p.board[to]) != p.white)) pawn(to);
            }
        } else if (kind == 'n') {
            for (const auto s : kKnight) add(offset(from, s.df, s.dr));
        } else if (kind == 'k') {
            for (const auto s : kLines) add(offset(from, s.df, s.dr));
            const int home = p.white ? 4 : 60;
            if (from != home || p.attacked(home, !p.white)) continue;
            // The destination square is verified with every other move.
            if ((p.castling & (p.white ? kWhiteShort : kBlackShort)) && p.board[home + 1] == ' ' &&
                p.board[home + 2] == ' ' && !p.attacked(home + 1, !p.white))
                out.push_back({from, home + 2});
            if ((p.castling & (p.white ? kWhiteLong : kBlackLong)) && p.board[home - 1] == ' ' &&
                p.board[home - 2] == ' ' && p.board[home - 3] == ' ' && !p.attacked(home - 1, !p.white))
                out.push_back({from, home - 2});
        } else {
            const int first = kind == 'b' ? 4 : 0, last = kind == 'r' ? 4 : 8;
            for (int d = first; d < last; ++d) {
                for (int to = offset(from, kLines[d].df, kLines[d].dr); empty_or_enemy(to);
                     to = offset(to, kLines[d].df, kLines[d].dr)) {
                    out.push_back({from, to});
                    if (p.board[to] != ' ') break;
                }
            }
        }
    }
}

// Removes annotations so that written and generated SAN compare equal.
std::string bare(std::string_view s) {
    std::string out;
    for (const char c : s)
        if (std::string_view("+#!?=").find(c) == std::string_view::npos) out += c == '0' ? 'O' : c;
    return out;
}

}  // namespace

std::string square_name(int sq) {
    return {static_cast<char>('a' + sq % 8), static_cast<char>('1' + sq / 8)};
}

std::string to_uci(Move m) {
    std::string s = square_name(m.from) + square_name(m.to);
    if (m.promotion) s += m.promotion;
    return s;
}

Position Position::start() {
    return *from_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

std::optional<Position> Position::from_fen(std::string_view fen) {
    std::istringstream in{std::string(fen)};
    std::string rows, side, rights, ep;
    if (!(in >> rows >> side >> rights >> ep)) return std::nullopt;
    Position p;
    p.board.fill(' ');
    if (!(in >> p.halfmove)) p.halfmove = 0;
    else if (!(in >> p.fullmove)) p.fullmove = 1;
    if (p.halfmove < 0 || p.fullmove < 1) return std::nullopt;

    int file = 0, rank = 7, white_kings = 0, black_kings = 0;
    for (const char c : rows) {
        if (c == '/') {
            if (file != 8 || rank == 0) return std::nullopt;
            file = 0;
            --rank;
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
        } else {
            if (std::string_view("pnbrqkPNBRQK").find(c) == std::string_view::npos || file > 7) return std::nullopt;
            if ((c == 'p' || c == 'P') && (rank == 0 || rank == 7)) return std::nullopt;
            white_kings += c == 'K';
            black_kings += c == 'k';
            p.board[rank * 8 + file++] = c;
        }
        if (file > 8) return std::nullopt;
    }
    if (rank != 0 || file != 8 || white_kings != 1 || black_kings != 1) return std::nullopt;
    if (side != "w" && side != "b") return std::nullopt;
    p.white = side == "w";

    if (rights != "-") {
        for (const char c : rights) {
            const auto i = std::string_view("KQkq").find(c);
            if (i == std::string_view::npos) return std::nullopt;
            const int king = i < 2 ? 4 : 60;
            const int rook = i < 2 ? (i == 0 ? 7 : 0) : (i == 2 ? 63 : 56);
            if (p.board[king] != (i < 2 ? 'K' : 'k') || p.board[rook] != (i < 2 ? 'R' : 'r')) return std::nullopt;
            p.castling |= static_cast<std::uint8_t>(1u << i);
        }
    }
    if (ep != "-") {
        if (ep.size() != 2 || ep[0] < 'a' || ep[0] > 'h' || ep[1] != (p.white ? '6' : '3')) return std::nullopt;
        p.ep = (ep[1] - '1') * 8 + ep[0] - 'a';
        const int pawn = p.ep + (p.white ? -8 : 8);
        if (p.board[pawn] != (p.white ? 'p' : 'P') || p.board[p.ep] != ' ') return std::nullopt;
    }
    if (p.attacked(p.king(!p.white), p.white)) return std::nullopt;
    return p;
}

std::string Position::fen() const {
    std::string s;
    for (int rank = 7; rank >= 0; --rank) {
        int gap = 0;
        for (int file = 0; file < 8; ++file) {
            const char c = board[rank * 8 + file];
            if (c == ' ') { ++gap; continue; }
            if (gap) s += std::to_string(gap);
            gap = 0;
            s += c;
        }
        if (gap) s += std::to_string(gap);
        if (rank) s += '/';
    }
    s += white ? " w " : " b ";
    for (int i = 0; i < 4; ++i)
        if (castling & (1u << i)) s += "KQkq"[i];
    if (!castling) s += '-';
    s += ' ' + (ep < 0 ? std::string("-") : square_name(ep));
    return s + ' ' + std::to_string(halfmove) + ' ' + std::to_string(fullmove);
}

int Position::king(bool of_white) const {
    const auto it = std::find(board.begin(), board.end(), of_white ? 'K' : 'k');
    return static_cast<int>(it - board.begin());
}

bool Position::attacked(int sq, bool by_white) const {
    auto is = [&](int at, char kind) {
        return at >= 0 && board[at] == (by_white ? static_cast<char>(kind - 'a' + 'A') : kind);
    };
    const int back = by_white ? -1 : 1;
    if (is(offset(sq, -1, back), 'p') || is(offset(sq, 1, back), 'p')) return true;
    for (const auto s : kKnight)
        if (is(offset(sq, s.df, s.dr), 'n')) return true;
    for (int d = 0; d < 8; ++d) {
        int at = offset(sq, kLines[d].df, kLines[d].dr);
        if (is(at, 'k')) return true;
        while (at >= 0 && board[at] == ' ') at = offset(at, kLines[d].df, kLines[d].dr);
        if (is(at, 'q') || is(at, d < 4 ? 'r' : 'b')) return true;
    }
    return false;
}

std::vector<Move> Position::legal_moves() const {
    std::vector<Move> moves;
    moves.reserve(64);
    pseudo_moves(*this, moves);
    std::erase_if(moves, [this](Move m) {
        Position next = *this;
        next.play(m);
        return next.attacked(next.king(white), !white);
    });
    return moves;
}

void Position::play(Move m) {
    const char piece = board[m.from];
    const char kind = lower(piece);
    const bool capture = board[m.to] != ' ' || (kind == 'p' && m.to == ep);
    if (kind == 'p' && m.to == ep) board[m.to + (white ? -8 : 8)] = ' ';
    board[m.to] = piece;
    board[m.from] = ' ';
    if (m.promotion)
        board[m.to] = white ? static_cast<char>(std::toupper(static_cast<unsigned char>(m.promotion))) : m.promotion;
    if (kind == 'k' && std::abs(m.to - m.from) == 2) {
        const bool short_side = m.to > m.from;
        const int rook = short_side ? m.from + 3 : m.from - 4;
        board[short_side ? m.from + 1 : m.from - 1] = board[rook];
        board[rook] = ' ';
    }
    // Rights are lost when a king or rook leaves home, or a rook is captured there.
    for (const int sq : {m.from, m.to}) {
        if (sq == 4) castling &= static_cast<std::uint8_t>(~(kWhiteShort | kWhiteLong));
        if (sq == 60) castling &= static_cast<std::uint8_t>(~(kBlackShort | kBlackLong));
        if (sq == 7) castling &= static_cast<std::uint8_t>(~kWhiteShort);
        if (sq == 0) castling &= static_cast<std::uint8_t>(~kWhiteLong);
        if (sq == 63) castling &= static_cast<std::uint8_t>(~kBlackShort);
        if (sq == 56) castling &= static_cast<std::uint8_t>(~kBlackLong);
    }
    ep = kind == 'p' && std::abs(m.to - m.from) == 16 ? (m.from + m.to) / 2 : -1;
    halfmove = kind == 'p' || capture ? 0 : halfmove + 1;
    if (!white) ++fullmove;
    white = !white;
}

std::uint64_t perft(const Position& p, int depth) {
    if (depth == 0) return 1;
    const auto moves = p.legal_moves();
    if (depth == 1) return moves.size();
    std::uint64_t n = 0;
    for (const Move m : moves) {
        Position next = p;
        next.play(m);
        n += perft(next, depth - 1);
    }
    return n;
}

std::string san(const Position& p, Move m) {
    const char kind = lower(p.board[m.from]);
    std::string s;
    if (kind == 'k' && std::abs(m.to - m.from) == 2) {
        s = m.to > m.from ? "O-O" : "O-O-O";
    } else {
        const bool capture = p.board[m.to] != ' ' || (kind == 'p' && m.to == p.ep);
        if (kind == 'p') {
            if (capture) s += static_cast<char>('a' + m.from % 8);
        } else {
            s += static_cast<char>(std::toupper(static_cast<unsigned char>(kind)));
            bool rival = false, same_file = false, same_rank = false;
            for (const Move o : p.legal_moves()) {
                if (o.to != m.to || o.from == m.from || p.board[o.from] != p.board[m.from]) continue;
                rival = true;
                same_file |= o.from % 8 == m.from % 8;
                same_rank |= o.from / 8 == m.from / 8;
            }
            if (rival && (!same_file || same_rank)) s += static_cast<char>('a' + m.from % 8);
            if (rival && same_file) s += static_cast<char>('1' + m.from / 8);
        }
        if (capture) s += 'x';
        s += square_name(m.to);
        if (m.promotion) {
            s += '=';
            s += static_cast<char>(std::toupper(static_cast<unsigned char>(m.promotion)));
        }
    }
    Position next = p;
    next.play(m);
    if (next.in_check()) s += next.legal_moves().empty() ? '#' : '+';
    return s;
}

std::optional<Move> parse_san(const Position& p, std::string_view text) {
    const std::string wanted = bare(text);
    for (const Move m : p.legal_moves())
        if (bare(san(p, m)) == wanted) return m;
    return std::nullopt;
}

std::optional<Move> parse_uci(const Position& p, std::string_view text) {
    for (const Move m : p.legal_moves())
        if (to_uci(m) == text) return m;
    return std::nullopt;
}

}  // namespace parallax
