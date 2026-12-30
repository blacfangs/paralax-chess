# Parallax Chess

A lightweight C++ chess application featuring a perspective ASCII terminal board, local multiplayer, and Stockfish-powered gameplay.

It runs in an ordinary 80x24 terminal and depends only on the C++ standard library. Below is an 80x24 monochrome screen as drawn by the program, after four moves:

```
PARALLAX CHESS  two players
          __________________________________________            White to move
         / n_n :::::  ^   :www: _+_ :: ^ : ,^. :n_n:\:|
       8 / #r# =:::= #b#  :#q#: #k# ::#b#: #n# :#r#:\:|         W took
        /: o ::  o  : o ::  o  :::::   o  : o :   o  \:|        B took
      7 /:#p#:  #p# :#p#:  #p# :::::: #p# :#p#:: #p# \:|
       /      :::::: ,^. ::::::      :::::      ::::::\:|       1.e4 e5
     6 /      ::::: =#n#=::::::      ::::::     ::::::\:|       2.Nf3 Nc6
      /::::::      ::::::      :: o :      ::::::      \:|
    5 /::::::      ::::::      ::#p#:      ::::::      \:|
     /       ::::::      ::::::   o  ::::::      :::::::\:|
   4 /      ::::::       ::::::  /P\ :::::::      ::::::\:|
    /:::::::      :::::::      ::::::  ,^.  ::::::       \:|
  3 /:::::::      :::::::      ::::::  /N\  ::::::       \:|
    /  o   :: o ::  o   :: o ::       :: o :   o   :: o :\:|
 2 /  /P\  ::/P\:: /P\  ::/P\:: [   ] ::/P\:  /P\  ::/P\::\:|
   /:n_n::: ,^.  :: ^ ::  www  ::_+_::   ^   ::::::   n_n \:|
1 /::/R\::  /N\  ::/B\::  /Q\  ::/K\::  /B\  :::::::  /R\  \:|
  |#######|######|######|######|######|######|######|######|:/
  \________________________________________________________/
      a      b      c      d      e      f      g      h

Move: _
arrows Enter  u/y undo  o flip  s save  n new  m menu  ? help
```

White pieces have `/ \\` bases and capital letters; black pieces have solid `# #` bases.

## Features

- Two players on one terminal, or one player against Stockfish as either colour
- All standard rules, including castling, en passant, promotion and every draw condition
- Premoves while the engine is thinking
- Undo, redo, move history, captured pieces
- FEN and PGN import and export
- Colour (256 or 16) and monochrome; a larger board on terminals of 115x33 or more

## Install

Releases provide `parallax-chess-linux-x86_64.tar.gz`, a `.deb` package and `SHA256SUMS` on the repository's Releases page.

```sh
sha256sum -c SHA256SUMS --ignore-missing
sudo apt install ./parallax-chess_*.deb
```

## Build

Requires Linux, a C++20 compiler (GCC 11 or later) and CMake 3.21 or later.

```sh
cmake --preset release
cmake --build --preset release
./build/release/parallax-chess
```

Without CMake: `make && ./parallax-chess`.

## Controls

| Key | Action |
|---|---|
| Arrows, Enter | Choose a piece, then its destination |
| `e2e4` Enter | Move by coordinates (`e7e8q` promotes directly) |
| Esc | Clear selection or input |
| `u` / `y` | Undo / redo |
| `o` | Flip the board |
| `t` | Claim a draw (threefold or fifty moves) |
| `x` | Cancel a premove |
| `s` | Save as PGN |
| `n` / `m` | New game / main menu |
| `p` | Restart a failed engine |
| `?` | Help |
| `Q`, Ctrl-C | Quit |

Commands: `:fen`, `:fen <FEN>`, `:save <file>`, `:load <file>`, `:quit`.

To premove, enter or select a move while the engine is thinking. It is played after the engine's reply if it is still legal, and dropped otherwise.

## Stockfish setup

Install it from your distribution (`sudo apt install stockfish`) or from [stockfishchess.org](https://stockfishchess.org/download/). The program looks for `stockfish` on `PATH`. To use another binary:

```sh
parallax-chess --engine /path/to/stockfish
# or: export PARALLAX_STOCKFISH=/path/to/stockfish
```

Debian installs it in `/usr/games`, which must be on your `PATH`.

| Level | Skill Level | Search limit |
|---|---:|---|
| Beginner | 0 | 50 ms, depth 1 |
| Easy | 3 | 100 ms, depth 4 |
| Medium | 7 | 300 ms, depth 8 |
| Hard | 12 | 800 ms |
| Expert | 17 | 2 s |
| Impossible | 20 | 5 s, all CPU threads, 256 MB hash |

These limits are starting points and have not been calibrated against rated play. Impossible is full strength, not literally unbeatable. Options an engine does not advertise are not sent.

## Architecture

| File | Responsibility |
|---|---|
| `chess.cpp` | Positions, legal moves, FEN, SAN |
| `game.cpp` | History, results, PGN, turn and premove handling |
| `board_view.cpp` | Projects the board into a character canvas |
| `app.cpp` | Screens and key handling, with no terminal dependency |
| `terminal_posix.cpp` | Raw mode, input, redrawing changed rows |
| `uci_engine_posix.cpp` | Engine process and UCI, non-blocking, no threads |

The board is a trapezoid: tile width grows linearly toward the viewer, and each text row is mapped back to ranks and files. The rules engine copies the position to test each move for legality, which keeps it short and fast enough for play.

## Testing

```sh
ctest --preset release    # or: make test
```

The tests compare move generation with published perft counts for five positions, and cover rules, draws, notation, undo, premoves, board mapping, key-driven games and engine failures. Engine tests use small shell scripts in place of Stockfish.

## Releasing

Update `VERSION` and `CHANGELOG.md`, commit, then:

```sh
git tag v0.1.0
git push origin main v0.1.0
```

The release workflow checks the tag against `VERSION`, builds, tests, packages and publishes. To package locally: `cmake --build --preset release && (cd build/release && cpack)`.

## Licence

MIT. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for Stockfish.
