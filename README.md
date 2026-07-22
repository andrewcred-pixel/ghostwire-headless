# GhostWire headless (Linux x86_64) — быстрый запуск и описание

Безголовый (без GUI) запуск анти-DPI SOCKS5-прокси **GhostWire** на Linux-сервере
(Ubuntu/Debian). Поднимает SOCKS5, к которому подключаются **удалённые устройства**
(Windows / macOS / телефоны) и гонят через него Telegram с обходом DPI.

**Рабочий `config.json` уже внутри пакета** (вытащен из релиза GhostWire 1.0.14),
`bind_address` уже выставлен на `0.0.0.0` — то есть доступен по сети сразу.
Достаточно собрать и запустить.

> **Три факта, которые надо понимать:**
> 1. **Прокси только для Telegram.** Внутри маршрутизируется лишь трафик к
>    датацентрам Telegram (туннелирование через официальные WebSocket-узлы
>    `*.web.telegram.org`). Для браузера/обычного трафика — **не работает**.
> 2. **Только x86_64 + glibc.** На роутерах с OpenWRT (ARM/MIPS) **не запустится**
>    — библиотека закрытая, пересобрать под другую архитектуру нельзя. Нужен
>    обычный x86_64-сервер (подойдёт любой VPS на Ubuntu).
> 3. **У SOCKS5 нет пароля.** `0.0.0.0:1080` голым в интернет = открытый прокси
>    для всех. Закрой файрволом или спрячь за WireGuard/SSH (раздел «Безопасность»).

---

## Что в пакете

```
ghostwire-headless/
├── README.md                 
├── NOTICE.txt                ← состав и происхождение файлов
├── build.sh                  ← сборка (gcc)
├── run.sh                    ← удобный запуск
├── config.json               ← РАБОЧИЙ конфиг, bind 0.0.0.0:1080 (готов к запуску)
├── config.local.json         ← тот же конфиг, но bind 127.0.0.1 (только локально)
├── config.reference.jsonc    ← справочная схема конфига (с пояснениями)
├── src/ghostwire-cli.c       ← исходник CLI
├── lib/libghostwire.so       ← библиотека с логикой обхода (x86_64, v1.0.14)
├── include/ghostwire.h       ← C-API
├── systemd/ghostwire.service ← автозапуск как сервис
├── auth/                     ← SOCKS5 С ПАРОЛЕМ (логин/пароль для клиентов)
│   ├── README-auth.md
│   ├── run-auth.sh
│   ├── gost                  ← проверенный бинарь gost v3.2.6 (x86_64)
│   └── ghostwire-auth.service
└── tools/
    ├── extract_config.py        ← вытащить конфиг из НОВОГО релиза (если обновится)
    └── ghostwire-config-dump.c  ← альтернатива: перехват из работающего приложения
```

---

## Быстрый старт (TL;DR)

```bash
sudo apt update && sudo apt install -y build-essential
unzip ghostwire-headless-linux-x86_64.zip && cd ghostwire-headless
chmod +x build.sh run.sh
./build.sh
./run.sh config.json
# на клиенте: Telegram → Настройки → Продвинутые → SOCKS5 → IP_сервера:1080
```

Если в логе появилось `state=ONLINE` — прокси работает и слушает порт.

---

## Шаг 1. Зависимости

```bash
sudo apt update
sudo apt install -y build-essential
```

Больше ничего не нужно: TLS внутри `libghostwire.so` вкомпилирован (rustls),
внешний OpenSSL не требуется.

## Шаг 2. Сборка

```bash
cd ghostwire-headless
chmod +x build.sh run.sh
./build.sh           # появится ./ghostwire-cli
./ghostwire-cli --help
```

## Шаг 3. Запуск

```bash
./run.sh config.json
```

Раз в ~10 секунд печатается статистика:

```
[stats] state=ONLINE active=2 total=37 rx=104832 tx=88210 err=0 rot=1
```

- `state=ONLINE` — маршруты доступны, всё ок;
- `state=DEGRADED` — запустился, но не достаёт upstream (проверь интернет/файрвол);
- остановка — `Ctrl-C`.

Порт по умолчанию **1080** (поле `server.port` в `config.json`). Слушает на всех
интерфейсах (`server.bind_address: "0.0.0.0"`).

## Шаг 4. Открыть порт в файрволе

```bash
sudo ufw allow 1080/tcp
```

(или правило у облачного провайдера / в вашем файрволе).

## Шаг 5. Клиент (Windows / macOS / телефон)

Telegram Desktop:

1. **Настройки → Продвинутые → Тип соединения → SOCKS5**
2. Сервер: `IP_вашего_сервера`   (узнать: `curl ifconfig.me`)
3. Порт: `1080`
4. Логин/пароль: пусто
5. Сохранить

---

## Автозапуск как сервис (systemd)

```bash
sudo mkdir -p /opt/ghostwire
sudo cp -r ghostwire-cli lib config.json /opt/ghostwire/
sudo cp systemd/ghostwire.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now ghostwire
sudo systemctl status ghostwire
journalctl -u ghostwire -f
```

---

## ⚠️ Безопасность — обязательно

У SOCKS5 **нет авторизации**. Варианты по возрастанию надёжности:

1. **Файрвол по белому списку** — открыть порт только своим IP:
   ```bash
   sudo ufw allow from <IP_клиента> to any port 1080 proto tcp
   ```
2. **Лучше — спрятать за SSH/WireGuard.** Тогда в `config.json` верни
   `bind_address` на `127.0.0.1` (или используй готовый `config.local.json`), а
   с клиента пробросить туннель:
   ```bash
   ssh -N -L 1080:127.0.0.1:1080 user@IP_сервера
   ```
   и Telegram на клиенте указывает `127.0.0.1:1080`.

Для пары своих устройств — SSH/WireGuard. «Голый» `0.0.0.0` — только под файрволом
по белому списку.

### Пароль на SOCKS5 (логин/пароль для клиентов)

У самого GhostWire авторизации нет. Пароль вешается спереди готовым `gost` —
см. **`auth/README-auth.md`**. 

Кратко:

```bash
./run.sh config.local.json                              # GhostWire только локально (127.0.0.1)
cd auth && GW_USER=myuser GW_PASS=mypass123 ./run-auth.sh   # SOCKS5 с паролем на :1081
# клиент: Telegram → SOCKS5 → IP_сервера:1081, логин=myuser, пароль=mypass123
```

PS: пароль SOCKS5 идёт по сети открытым текстом — это «отсечь чужих», а не
шифрование. Для реальной защиты всё равно лучше WireGuard/SSH.

---

## Если что-то не работает

| Симптом | Что делать |
|---|---|
| `не удалось загрузить libghostwire.so` | Запускай через `./run.sh`, либо `GHOSTWIRE_LIB=$PWD/lib/libghostwire.so ./ghostwire-cli config.json`. |
| `не удалось создать прокси` | Битый `config.json` (проверь, что это валидный JSON). |
| `не удалось запустить (порт занят?)` | `ss -ltnp \| grep 1080` — смени `server.port` в `config.json`. |
| `state=DEGRADED` | Сервер не достаёт Telegram-узлы: проверь исходящий 443, файрвол/провайдера. |
| Клиент не подключается | Файрвол на сервере (Шаг 4), правильный внешний IP, порт. |
| Не x86_64 / OpenWRT-роутер | Не поддерживается. Нужен x86_64-сервер (VPS на Ubuntu). |

---

## Обновить конфиг под новый релиз GhostWire

Конфиг в пакете — из версии 1.0.14. Если выйдет новая версия и понадобится свежий
конфиг, вытащить его статически из релизного бинарника (запускать приложение не надо):

```bash
# скачать и распаковать любой релиз, найти бинарь GhostWireDesktop, затем:
python3 tools/extract_config.py /путь/к/GhostWireDesktop config.json
# после — поставить "bind_address": "0.0.0.0" в config.json
```

Как это устроено: конфиг зашит в бинарник XOR'ом (ключ 16 байт), скрипт
восстанавливает ключ по известным именам полей (crib-drag) и сохраняет JSON.
Альтернатива — перехват из работающего приложения, см. `tools/ghostwire-config-dump.c`.
