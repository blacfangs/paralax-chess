#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace parallax {

// Square indices are a1 = 0 ... h8 = 63. Pieces use FEN letters, ' ' is empty.
using Pieces = std::array<char, 64>;

enum Mark : std::uint8_t { kLastMove = 1, kLegal = 2, kSelected = 4, kCheck = 8, kPremove = 16, kCursor = 32 };
enum class Layout { Compact, Full };
enum class Style : std::uint8_t { Plain, Bold, Edge, Side, Light, Dark, LastMove, Legal, Selected, Check, Premove, Cursor };
enum class Colour { Mono, Basic, Extended };

struct Cell {
    char ch = ' ';
    Style style = Style::Plain;
    bool white_piece = false;
};

struct Canvas {
    int width = 0;
    int height = 0;
    std::vector<Cell> cells;

    void reset(int w, int h);
    void put(int x, int y, char ch, Style style = Style::Plain, bool white = false);
    void text(int x, int y, std::string_view s, Style style = Style::Plain);
    void blit(const Canvas& src, int x, int y);
    [[nodiscard]] std::string row(int y, Colour colour) const;
    [[nodiscard]] std::string to_string(Colour colour = Colour::Mono) const;
};

struct BoardState {
    Pieces pieces{};
    std::array<std::uint8_t, 64> marks{};
    bool flipped = false;
};

struct Point {
    int x = 0;
    int y = 0;
};

// Canvas cell holding the piece letter of a square.
[[nodiscard]] Point square_anchor(int square, bool flipped, Layout layout);
[[nodiscard]] int board_width(Layout layout);
[[nodiscard]] int board_height(Layout layout);
void draw_board(const BoardState& state, Layout layout, Canvas& out);

}  // namespace parallax
