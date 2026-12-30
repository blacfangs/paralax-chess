#!/bin/sh
while read -r line; do
  case "$line" in
    uci) echo "option name Skill Level type spin default 20 min 0 max 20"; echo uciok ;;
    isready) echo readyok ;;
    go*) echo "bestmove e2e4 ponder e7e5" ;;
    quit) exit 0 ;;
  esac
done
