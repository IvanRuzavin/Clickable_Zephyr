#!/usr/bin/env bash
# Linux / macOS entry point. Usage: ./setup.sh [--yes] [--skip-sdk] ...
set -e
cd "$(dirname "$0")"
PY=$(command -v python3 || command -v python) || { echo "Please install Python 3.10+ first."; exit 1; }
exec "$PY" scripts/setup.py "$@"
