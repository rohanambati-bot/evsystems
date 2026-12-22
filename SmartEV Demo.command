#!/bin/bash
set -eu
cd "$(dirname "$0")"
export PATH="$HOME/.docker/bin:/usr/local/bin:/opt/homebrew/bin:$PATH"
exec ./run.sh --demo
