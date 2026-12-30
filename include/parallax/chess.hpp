#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "parallax/board_view.hpp"

namespace parallax {

struct Move {
    int from = 0;
    int to = 0;
    char promotion = 0;  // q, r, b, n or 0
    bool operator==(const Move&) const = default;
};

enum Castling : std::uint8_t { kWhiteShort = 1, kWhiteLong = 2, kBlackShort = 4, kBlackLong = 8 };

[[nodiscard]] constexpr bool is_white_piece(char p) { return p >= 'A' && p <= 'Z'; }
[[nodiscard]] std::string square_name(int square);
[[nodiscard]] std::string to_uci(Move m);

struct Position {
    Pieces board{};
    bool white = true;  // side to move
    std::uint8_t castling = 0;
    int ep = -1;        // square behind a pawn that just advanced two ranks
    int halfmove = 0;
    int fullmove = 1;

    [[nodiscard]] static Position start();
    [[nodiscard]] static std::optional<Position> from_fen(std::string_view fen);
    [[nodiscard]] std::string fen() const;
    [[nodiscard]] bool attacked(int square, bool by_white) const;
    [[nodiscard]] int king(bool of_white) const;
    [[nodiscard]] bool in_check() const { return attacked(king(white), !white); }
    [[nodiscard]] std::vector<Move> legal_moves() const;
    // The move must come from legal_moves().
    void play(Move m);
};

[[nodiscard]] std::uint64_t perft(const Position& p, int depth);
[[nodiscard]] std::string san(const Position& p, Move m);
[[nodiscard]] std::optional<Move> parse_san(const Position& p, std::string_view text);
[[nodiscard]] std::optional<Move> parse_uci(const Position& p, std::string_view text);

}  // namespace parallax
