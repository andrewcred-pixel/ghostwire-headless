#!/usr/bin/env bash
# Обновить/скачать бинарник gost (Linux x86_64) из официального релиза.
# В пакете уже лежит проверенный gost — этот скрипт нужен, только если
# хотите свежую версию или бинарь пропал.
set -euo pipefail
cd "$(dirname "$0")"

echo ">> ищу последний релиз go-gost/gost..."
URL=$(curl -fsSL "https://api.github.com/repos/go-gost/gost/releases/latest" \
      | grep -oE 'https://[^"]*linux_amd64[^"]*\.tar\.gz' | head -1)
[ -n "$URL" ] || { echo "!! не нашёл asset linux_amd64"; exit 1; }

echo ">> качаю $URL"
curl -fsSL -o gost.tgz "$URL"
tar xzf gost.tgz gost
chmod +x gost
rm -f gost.tgz
echo ">> готово: $(./gost -V)"
