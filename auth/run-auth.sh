#!/usr/bin/env bash
# SOCKS5 С ПАРОЛЕМ поверх GhostWire.
#
# Схема:  клиент --(user/pass)--> gost :1081 --> GhostWire 127.0.0.1:1080 --> Telegram
#
# ВАЖНО: GhostWire при этом должен слушать ТОЛЬКО локально (127.0.0.1),
#        иначе в обход пароля можно подключиться прямо к :1080.
#        Запускайте GhostWire с config.local.json (там bind 127.0.0.1).
#
# Задайте логин/пароль через переменные окружения:
#   GW_USER=myuser GW_PASS=mypassword ./run-auth.sh
#
# Пароль лучше без спецсимволов (буквы/цифры) — чтобы не мучиться с экранированием.
set -euo pipefail
cd "$(dirname "$0")"

: "${GW_USER:?Задайте логин:  GW_USER=... GW_PASS=... ./run-auth.sh}"
: "${GW_PASS:?Задайте пароль: GW_USER=... GW_PASS=... ./run-auth.sh}"
GW_PORT="${GW_PORT:-1081}"                 # порт для КЛИЕНТОВ (снаружи)
UPSTREAM="${UPSTREAM:-127.0.0.1:1080}"     # где слушает GhostWire

echo ">> SOCKS5 с паролем на 0.0.0.0:${GW_PORT}  (логин=${GW_USER})"
echo ">> форвард в GhostWire ${UPSTREAM}"
exec ./gost -L "socks5://${GW_USER}:${GW_PASS}@0.0.0.0:${GW_PORT}" \
            -F "socks5://${UPSTREAM}"
