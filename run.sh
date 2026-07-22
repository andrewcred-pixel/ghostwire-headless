#!/usr/bin/env bash
# Удобный запуск: подставляет путь к библиотеке и стартует прокси.
set -euo pipefail
cd "$(dirname "$0")"
export GHOSTWIRE_LIB="${GHOSTWIRE_LIB:-$PWD/lib/libghostwire.so}"
exec ./ghostwire-cli "${1:-config.json}"
