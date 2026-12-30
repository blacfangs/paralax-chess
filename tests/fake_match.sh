#!/bin/sh
# Stand-in engine for tests: plays Black's side of the fool's mate.
while read -r line; do
  case "$line" in
    uci) echo "option name Skill Level type spin default 20 min 0 max 20"; echo uciok ;;
    isready) echo readyok ;;
    position*) moves=$line ;;
    go*) case "$moves" in
           *g2g4) echo "bestmove d8h4" ;;
           *) echo "bestmove e7e5" ;;
         esac ;;
    quit) exit 0 ;;
  esac
done
