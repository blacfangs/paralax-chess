#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

#include "parallax/terminal.hpp"

#ifndef PARALLAX_VERSION
#define PARALLAX_VERSION "unknown"
#endif

namespace {

parallax::Colour detect_colour() {
    using parallax::Colour;
    const char* term_env = std::getenv("TERM");
    const std::string_view term = term_env ? term_env : "";
    if (std::getenv("NO_COLOR") || term.empty() || term == "dumb") return Colour::Mono;
    const bool extended = term.find("256color") != std::string_view::npos || std::getenv("COLORTERM");
    return extended ? Colour::Extended : Colour::Basic;
}

}  // namespace

int main(int argc, char** argv) {
    const char* env = std::getenv("PARALLAX_STOCKFISH");
    std::string engine = env && *env ? env : "stockfish";
    parallax::Colour colour = detect_colour();

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--version") {
            std::puts("parallax-chess " PARALLAX_VERSION);
            return 0;
        } else if (arg == "--help" || arg == "-h") {
            std::puts("usage: parallax-chess [--engine PATH] [--mono] [--version] [--help]\n\n"
                      "  --engine PATH  Stockfish executable (default: $PARALLAX_STOCKFISH,\n"
                      "                 then 'stockfish' on PATH)\n"
                      "  --mono         no colour (also set by NO_COLOR)");
            return 0;
        } else if (arg == "--mono") {
            colour = parallax::Colour::Mono;
        } else if (arg == "--engine" && i + 1 < argc) {
            engine = argv[++i];
        } else {
            std::fprintf(stderr, "unknown or incomplete option: %s\n", argv[i]);
            return 2;
        }
    }
    parallax::App app(engine);
    return parallax::run_terminal(app, colour);
}
