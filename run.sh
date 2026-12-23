#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ ${1:-} == --web && $# == 1 ]]; then
  mkdir -p build
  python3 web/build.py
  if [[ $(uname) == Darwin ]]; then open build/SmartEV.html
  elif [[ -n ${DISPLAY:-} ]] && command -v xdg-open >/dev/null; then xdg-open build/SmartEV.html
  fi
  exit 0
fi
if [[ $(uname) == Darwin ]]; then
  command -v docker >/dev/null || { echo "Install Docker Desktop and add docker to PATH." >&2; exit 1; }
  docker info >/dev/null || docker desktop start
  docker build -q --target tools -t smartev-tools . >/dev/null
  opts=(-i)
  if [[ -t 0 && -t 1 ]]; then opts+=(-t); fi
  exec docker run --rm --init "${opts[@]}" -v "$PWD:/app" smartev-tools ./run.sh "$@"
fi
for dep in gcc make; do command -v "$dep" >/dev/null || { echo "Missing $dep" >&2; exit 1; }; done
mkdir -p logs incidents reports
if [[ ${1:-} == --test && $# == 1 ]]; then exec make test; fi
make -s
exec build/nexus "$@"
