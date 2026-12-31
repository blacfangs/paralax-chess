<picture>
  <source media="(max-width: 600px)" srcset="assets/readme/hero-narrow.svg">
  <img src="assets/readme/hero-wide.svg" width="100%" alt="Parallax Chess: a perspective chess board drawn in an 80 by 24 terminal.">
</picture>

# Parallax Chess

<img src="https://img.shields.io/badge/C%2B%2B-20-10261F?style=flat-square&logo=cplusplus&logoColor=white" alt="C++: 20"> <img src="https://img.shields.io/badge/platform-Linux-3C6E5A?style=flat-square&logo=linux&logoColor=white" alt="platform: Linux"> <img src="https://img.shields.io/badge/engine-Stockfish%20via%20UCI-D9A441?style=flat-square" alt="engine: Stockfish via UCI"> <a href="LICENSE"><img src="https://img.shields.io/badge/licence-MIT-5C6B66?style=flat-square" alt="licence: MIT"></a>

A lightweight terminal chess game with a perspective ASCII board, local two-player games and play against Stockfish. It runs in an ordinary 80×24 terminal and depends only on the C++ standard library and system libraries.

The image above is the program's own [80×24 monochrome screen](docs/screen-80x24.txt) after four moves. White pieces stand on `/ \` bases with capital letters; black pieces have solid `# #` bases.

```sh
git clone https://github.com/blacfangs/paralax-chess.git
cd paralax-chess
rm -rf build                      # clears a committed CMake cache, if present
cmake --preset release
cmake --build --preset release
./build/release/parallax-chess
```

Needs Linux, GCC 11 or later (C++20) and CMake 3.21 or later. Without CMake: `make && ./parallax-chess`.

---

## The game

- Two players on one terminal, or one player against Stockfish as either colour
- All standard rules, including castling, en passant, promotion and every draw condition
- Premoves while the engine is thinking
- Undo, redo, move history and captured pieces
- FEN and PGN import and export
- Colour (256 or 16) and monochrome, with a larger board on terminals of 115×33 or more

## Controls

| Key | Action | Key | Action |
|:--|:--|:--|:--|
| Arrows, <kbd>Enter</kbd> | Choose piece, then destination | <kbd>x</kbd> | Cancel a premove |
| `e2e4` <kbd>Enter</kbd> | Move by coordinates | <kbd>s</kbd> | Save as PGN |
| <kbd>Esc</kbd> | Clear selection or input | <kbd>n</kbd> <kbd>m</kbd> | New game, main menu |
| <kbd>u</kbd> <kbd>y</kbd> | Undo, redo | <kbd>p</kbd> | Restart a failed engine |
| <kbd>o</kbd> | Flip the board | <kbd>?</kbd> | Help |
| <kbd>t</kbd> | Claim a draw | <kbd>Q</kbd> <kbd>Ctrl</kbd>+<kbd>C</kbd> | Quit |

Commands: `:fen`, `:fen <FEN>`, `:save <file>`, `:load <file>`, `:quit`. Promote directly with a suffix, as in `e7e8q`.

A premove is played after the engine's reply if it is still legal, and dropped otherwise.

## Play against Stockfish

Install it from your distribution (`sudo apt install stockfish`) or from [stockfishchess.org](https://stockfishchess.org/download/). The program looks for `stockfish` on `PATH`; Debian installs it in `/usr/games`, which must be included.

```sh
parallax-chess --engine /path/to/stockfish
# or: export PARALLAX_STOCKFISH=/path/to/stockfish
```

| Level | Skill | Search limit |
|:--|--:|:--|
| Beginner | 0 | 50 ms, depth 1 |
| Easy | 3 | 100 ms, depth 4 |
| Medium | 7 | 300 ms, depth 8 |
| Hard | 12 | 800 ms |
| Expert | 17 | 2 s |
| Impossible | 20 | 5 s, all CPU threads, 256 MB hash |

These limits are starting points and have not been calibrated against rated play. Impossible is full strength, not literally unbeatable. Options an engine does not advertise are not sent.

## Under the board

```mermaid
flowchart TD
    APP["app.cpp<br/>screens and keys"] --> GAME["game.cpp<br/>history, PGN, premoves"]
    GAME --> RULES["chess.cpp<br/>legal moves, FEN, SAN"]
    APP --> VIEW["board_view.cpp<br/>perspective projection"]
    TERM["terminal_posix.cpp<br/>raw mode, redraw"] --- APP
    UCI["uci_engine_posix.cpp<br/>non-blocking UCI"] --- APP
```

The board is a trapezoid: tile width grows linearly toward the viewer, and each text row maps back to ranks and files. The rules engine copies the position to test each move for legality, which keeps it short and fast enough for play. `app.cpp` has no terminal dependency, so whole games can be tested by feeding it keys.

## Tests

```sh
ctest --preset release    # or: make test
```

Move generation is compared with published perft counts for five positions. Tests also cover rules, draws, notation, undo, premoves, board mapping, key-driven games and engine failures, using small shell scripts in place of Stockfish.

## Status and releases

Version **0.1.0, unreleased** ([changelog](CHANGELOG.md)). Planned: multiplayer for players on the same LAN, using socket programming.

<details>
<summary><b>For the maintainer: publishing a release</b></summary>

The release workflow checks the tag against `VERSION`, builds, tests, packages (`parallax-chess-linux-x86_64.tar.gz`, a `.deb` and `SHA256SUMS`) and publishes. Update `VERSION` and `CHANGELOG.md`, commit, then:

```sh
git tag v0.1.0
git push origin main v0.1.0
```

To package locally: `cmake --build --preset release && (cd build/release && cpack)`.

Once published, install a downloaded package with:

```sh
sha256sum -c SHA256SUMS --ignore-missing
sudo apt install ./parallax-chess_*.deb
```

</details>

## Licence

[MIT](LICENSE). Stockfish is installed separately and is GPL-3.0: see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
