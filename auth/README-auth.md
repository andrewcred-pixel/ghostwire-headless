# SOCKS5 с паролем (авторизация)

У самого GhostWire авторизации нет — в его SOCKS5 нельзя задать логин/пароль
(так задумано, Telegram подключается без пароля). Пароль вешается **спереди**:
рядом ставится обычный SOCKS5-сервер `gost`, который проверяет логин/пароль и
форвардит трафик в локальный GhostWire.

```
Клиент --(логин/пароль)--> gost :1081 --> GhostWire 127.0.0.1:1080 --> Telegram
```

Проверено вживую: верный пароль пропускается, неверный — `auth failure`.

---

## ⚠️ Прочитать перед использованием

- Пароль SOCKS5 (RFC 1929) передаётся по сети **открытым текстом**. Это защищает
  от «случайных» подключений, но **не от прослушки трафика**. Для настоящей
  защиты — заворачивайте в **WireGuard/SSH** (см. основной README, раздел
  «Безопасность»). Пароль хорошо сочетать с файрволом по белому списку.
- Обязательно, чтобы **GhostWire слушал только `127.0.0.1`** — иначе в обход
  пароля можно подрубиться прямо к порту 1080. Используйте `config.local.json`.

---

## Как включить

### 1. GhostWire — только локально

Запускайте GhostWire с локальным конфигом (bind `127.0.0.1`):

```bash
cd ..
./run.sh config.local.json      # GhostWire слушает 127.0.0.1:1080
```

(бинарник gost уже в комплекте; если нужен свежий — `./setup-gost.sh`)

### 2. Поднять gost с паролем

В другом терминале (или как сервис):

```bash
cd auth
GW_USER=myuser GW_PASS=mypassword123 ./run-auth.sh
```

- `GW_USER` / `GW_PASS` — логин и пароль для клиентов;
- порт для клиентов по умолчанию `1081` (меняется через `GW_PORT`);
- пароль — лучше буквы/цифры, без спецсимволов.

### 3. Открыть клиентский порт в файрволе

```bash
sudo ufw allow 1081/tcp
```

### 4. Клиент (Telegram)

**Настройки → Продвинутые → SOCKS5**:
- Сервер: `IP_сервера`
- Порт: `1081`
- **Логин: `myuser`**
- **Пароль: `mypassword123`**

---

## Автозапуск (systemd)

Оба сервиса — GhostWire (локально) и gost (с паролем):

```bash
sudo mkdir -p /opt/ghostwire/auth
sudo cp -r ../ghostwire-cli ../lib ../config.local.json /opt/ghostwire/
sudo cp gost /opt/ghostwire/auth/

# GhostWire как сервис, но с ЛОКАЛЬНЫМ конфигом:
#   в ../systemd/ghostwire.service поменяйте config.json -> config.local.json
sudo cp ../systemd/ghostwire.service /etc/systemd/system/

# отредактируйте логин/пароль здесь:
sudo cp ghostwire-auth.service /etc/systemd/system/
sudoedit /etc/systemd/system/ghostwire-auth.service    # GW_USER / GW_PASS

sudo systemctl daemon-reload
sudo systemctl enable --now ghostwire ghostwire-auth
sudo systemctl status ghostwire-auth
journalctl -u ghostwire-auth -f
```

---

## Проверка

```bash
# верный пароль — должно дойти до GhostWire (для не-Telegram адреса это ок ошибка):
curl -v -x socks5h://myuser:mypassword123@127.0.0.1:1081 https://example.com
# неверный пароль — должно быть отказано на этапе авторизации:
curl -v -x socks5h://myuser:WRONG@127.0.0.1:1081 https://example.com
```
