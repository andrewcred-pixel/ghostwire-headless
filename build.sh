#!/usr/bin/env bash
# Сборка headless-CLI GhostWire под Linux x86_64.
# Требуется: gcc (пакет build-essential).
set -euo pipefail
cd "$(dirname "$0")"

CC="${CC:-gcc}"

echo ">> Собираю ghostwire-cli..."
"$CC" -O2 -Wall -Wextra -Iinclude -o ghostwire-cli src/ghostwire-cli.c -ldl
echo "   OK: ./ghostwire-cli"

echo ">> Собираю инструмент извлечения конфига (опционально)..."
"$CC" -O2 -shared -fPIC -o tools/ghostwire-config-dump.so tools/ghostwire-config-dump.c -ldl
echo "   OK: tools/ghostwire-config-dump.so"

chmod +x ghostwire-cli run.sh 2>/dev/null || true
echo ">> Готово."
