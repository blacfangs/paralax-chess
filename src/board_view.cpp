#include "parallax/board_view.hpp"

#include <cmath>

namespace parallax {
namespace {

// The board is a trapezoid: tile width grows linearly from the far edge to the
// near edge. Screen rows map to ranks, and the column within a row maps to files.
struct Geometry {
    int rows;           // text rows per rank
    double far_tile;    // tile width at the far edge
    double near_tile;   // tile width at the near edge
    int depth;          // height of the front face
};

constexpr Geometry geometry(Layout l) {
    return l == Layout::Full ? Geometry{3, 8.0, 11.0, 3} : Geometry{2, 5.2, 7.0, 2};
}

constexpr int kMargin = 3;  // rank labels and the left edge
constexpr int kSide = 2;    // thickness of the visible side face

double tile_width(const Geometry& g, int line) {
    return g.far_tile + (g.near_tile - g.far_tile) * (line + 0.5) / (8 * g.rows);
}

double left_edge(const Geometry& g, int line) {
    return kMargin + 4 * (g.near_tile - tile_width(g, line));
}

int right_column(const Geometry& g, int line) {
    return static_cast<int>(std::lround(left_edge(g, line) + 8 * tile_width(g, line)));
}

int square_at(int row, int col, bool flipped) {
    return flipped ? row * 8 + (7 - col) : (7 - row) * 8 + col;
}

Style square_style(std::uint8_t marks, bool dark) {
    if (marks & kCursor) return Style::Cursor;
    if (marks & kSelected) return Style::Selected;
    if (marks & kCheck) return Style::Check;
    if (marks & kPremove) return Style::Premove;
    if (marks & kLegal) return Style::Legal;
    if (marks & kLastMove) return Style::LastMove;
    return dark ? Style::Dark : Style::Light;
}

// Marker pairs keep every highlight readable without colour.
std::array<char, 2> markers(std::uint8_t marks) {
    if (marks & kCursor) return {'[', ']'};
    if (marks & kSelected) return {'>', '<'};
    if (marks & kCheck) return {'!', '!'};
    if (marks & kPremove) return {'?', '?'};
    if (marks & kLegal) return {'*', '*'};
    if (marks & kLastMove) return {'=', '='};
    return {0, 0};
}

// Silhouettes from the top down. The last line is the base and carries the
// letter; '@' stands for it. White pieces are hollow, black pieces solid.
std::array<std::string_view, 3> silhouette(char piece) {
    switch (piece | 0x20) {
        case 'p': return {" _ ", " o ", "@"};
        case 'r': return {"n_n", "| |", "@"};
        case 'n': return {",^.", "`\\ ", "@"};
        case 'b': return {" ^ ", "(/)", "@"};
        case 'q': return {"www", "\\ /", "@"};
        default:  return {"_+_", "| |", "@"};
    }
}

void draw_surface(const BoardState& s, const Geometry& g, Canvas& c) {
    const int lines = 8 * g.rows;
    for (int i = static_cast<int>(std::lround(left_edge(g, 0))); i < right_column(g, 0); ++i)
        c.put(i, 0, '_', Style::Edge);

    for (int line = 0; line < lines; ++line) {
        const int y = line + 1;
        const double left = left_edge(g, line), w = tile_width(g, line);
        const int first = static_cast<int>(std::lround(left)), last = right_column(g, line);
        for (int x = first; x < last; ++x) {
            int col = static_cast<int>((x + 0.5 - left) / w);
            col = col < 0 ? 0 : col > 7 ? 7 : col;
            const int row = line / g.rows;
            const bool dark = (row + col) % 2 == 1;
            const auto marks = s.marks[square_at(row, col, s.flipped)];
            c.put(x, y, dark ? ':' : ' ', square_style(marks, dark));
        }
        c.put(first - 1, y, '/', Style::Edge);
        c.put(last, y, '\\', Style::Edge);
        for (int d = 1; d <= kSide; ++d) c.put(last + d, y, d == kSide ? '|' : ':', Style::Side);
    }
}

void draw_front(const Geometry& g, Canvas& c) {
    const int line = 8 * g.rows - 1;
    const double left = left_edge(g, line), w = tile_width(g, line);
    const int first = static_cast<int>(std::lround(left)), last = right_column(g, line);
    for (int d = 0; d < g.depth; ++d) {
        const int y = 8 * g.rows + 1 + d;
        const bool base = d == g.depth - 1;
        for (int x = first; x < last; ++x) c.put(x, y, base ? '_' : '#', Style::Side);
        if (!base)
            for (int col = 1; col < 8; ++col)
                c.put(static_cast<int>(std::lround(left + col * w)), y, '|', Style::Side);
        c.put(first - 1, y, base ? '\\' : '|', Style::Edge);
        c.put(last, y, base ? '/' : '|', Style::Edge);
        if (!base) {
            for (int k = 1; k <= kSide; ++k) c.put(last + k, y, k == kSide ? '/' : ':', Style::Side);
        }
    }
}

void draw_pieces(const BoardState& s, const Geometry& g, Layout layout, Canvas& c) {
    for (int sq = 0; sq < 64; ++sq) {
        const char piece = s.pieces[sq];
        const auto marks = s.marks[sq];
        const auto pair = markers(marks);
        const Point p = square_anchor(sq, s.flipped, layout);
        const int row = s.flipped ? sq / 8 : 7 - sq / 8;
        const int col = s.flipped ? 7 - sq % 8 : sq % 8;
        const Style style = square_style(marks, (row + col) % 2 == 1);

        if (piece != ' ') {
            const bool white = piece >= 'A' && piece <= 'Z';
            const auto art = silhouette(piece);
            for (int h = 1; h < g.rows; ++h) {
                const std::string_view part = art[static_cast<std::size_t>(2 - h)];
                // Compact pieces use the upper silhouette directly above the base.
                const std::string_view shown = g.rows == 2 ? art[piece == 'p' || piece == 'P' ? 1 : 0] : part;
                for (int i = 0; i < 3; ++i) c.put(p.x - 1 + i, p.y - h, shown[i], style, white);
            }
            c.put(p.x - 1, p.y, white ? '/' : '#', style, white);
            c.put(p.x, p.y, piece, style, white);
            c.put(p.x + 1, p.y, white ? '\\' : '#', style, white);
        } else if (marks & kLegal) {
            c.put(p.x, p.y, '*', style);
        }
        if (pair[0]) {
            c.put(p.x - 2, p.y, pair[0], style);
            c.put(p.x + 2, p.y, pair[1], style);
        }
    }
}

struct Ansi { const char* extended; const char* basic; };

Ansi background(Style s) {
    switch (s) {
        case Style::Light: return {"48;5;137", "43"};
        case Style::Dark: return {"48;5;94", "41"};
        case Style::LastMove: return {"48;5;142", "42"};
        case Style::Legal: return {"48;5;30", "46"};
        case Style::Selected: return {"48;5;25", "44"};
        case Style::Check: return {"48;5;160", "45"};
        case Style::Premove: return {"48;5;90", "45"};
        case Style::Cursor: return {"48;5;33", "44"};
        default: return {nullptr, nullptr};
    }
}

std::string escape(const Cell& cell, Colour colour) {
    const bool extended = colour == Colour::Extended;
    const auto bg = background(cell.style);
    if (bg.extended) {
        const char* fg = cell.white_piece ? (extended ? "97" : "1;37") : "30";
        return std::string("\x1b[0;1;") + fg + ';' + (extended ? bg.extended : bg.basic) + 'm';
    }
    if (cell.style == Style::Side) return extended ? "\x1b[0;38;5;101m" : "\x1b[0;33m";
    if (cell.style == Style::Edge) return extended ? "\x1b[0;38;5;180m" : "\x1b[0;33m";
    return cell.style == Style::Bold ? "\x1b[0;1m" : "\x1b[0m";
}

}  // namespace

void Canvas::reset(int w, int h) {
    width = w;
    height = h;
    cells.assign(static_cast<std::size_t>(w * h), Cell{});
}

void Canvas::put(int x, int y, char ch, Style style, bool white) {
    if (x < 0 || y < 0 || x >= width || y >= height) return;
    cells[static_cast<std::size_t>(y * width + x)] = {ch, style, white};
}

void Canvas::text(int x, int y, std::string_view s, Style style) {
    for (const char ch : s) put(x++, y, ch, style);
}

void Canvas::blit(const Canvas& src, int x, int y) {
    for (int j = 0; j < src.height; ++j)
        for (int i = 0; i < src.width; ++i) {
            const Cell& c = src.cells[static_cast<std::size_t>(j * src.width + i)];
            put(x + i, y + j, c.ch, c.style, c.white_piece);
        }
}

std::string Canvas::row(int y, Colour colour) const {
    std::string out, current;
    for (int x = 0; x < width; ++x) {
        const Cell& cell = cells[static_cast<std::size_t>(y * width + x)];
        if (colour != Colour::Mono) {
            auto next = escape(cell, colour);
            if (next != current) out += current = std::move(next);
        }
        out += cell.ch;
    }
    if (colour != Colour::Mono) out += "\x1b[0m";
    return out;
}

std::string Canvas::to_string(Colour colour) const {
    std::string out;
    for (int y = 0; y < height; ++y) out += row(y, colour) + '\n';
    return out;
}

Point square_anchor(int square, bool flipped, Layout layout) {
    const Geometry g = geometry(layout);
    const int row = flipped ? square / 8 : 7 - square / 8;
    const int col = flipped ? 7 - square % 8 : square % 8;
    const int line = row * g.rows + g.rows - 1;
    const double x = left_edge(g, line) + (col + 0.5) * tile_width(g, line);
    return {static_cast<int>(x), line + 1};
}

int board_width(Layout layout) {
    return kMargin + static_cast<int>(8 * geometry(layout).near_tile) + 1 + kSide + 1;
}

int board_height(Layout layout) {
    const Geometry g = geometry(layout);
    return 1 + 8 * g.rows + g.depth + 1;
}

void draw_board(const BoardState& s, Layout layout, Canvas& c) {
    const Geometry g = geometry(layout);
    c.reset(board_width(layout), board_height(layout));
    draw_surface(s, g, c);
    draw_front(g, c);
    draw_pieces(s, g, layout, c);
    for (int i = 0; i < 8; ++i) {
        const Point rank = square_anchor(square_at(i, 0, s.flipped), s.flipped, layout);
        const int line = i * g.rows + g.rows - 1;
        c.put(static_cast<int>(std::lround(left_edge(g, line))) - 3, rank.y,
              static_cast<char>(s.flipped ? '1' + i : '8' - i), Style::Bold);
        const Point file = square_anchor(square_at(7, i, s.flipped), s.flipped, layout);
        c.put(file.x, c.height - 1, static_cast<char>(s.flipped ? 'h' - i : 'a' + i), Style::Bold);
    }
}

}  // namespace parallax
