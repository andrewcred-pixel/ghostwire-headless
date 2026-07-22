#!/usr/bin/env python3
"""
Экстрактор config.json из GhostWireDesktop методом crib-drag.

XOR-ключ периодичен (16 байт). В конфиге гарантированно есть длинные (>=16)
имена полей. Подставляя такое имя на каждую позицию шифртекста и требуя, чтобы
получившийся keystream был 16-периодичен (перекрытия совпадали), восстанавливаем
полный ключ. Фаза ключа берётся по абсолютному смещению в файле, поэтому потом
можно расшифровать весь файл одним ключом и выдрать JSON.
"""
import json
import sys

PRINTABLE = set([9, 10, 13]) | set(range(32, 127))
EXPECT = {"server", "datacenters", "ip_detection", "mtproto", "buffers",
          "logging", "anti_dpi", "traffic_morphing"}

# Длинные имена полей (>=16), которые с высокой вероятностью есть в конфиге.
CRIBS = [
    b"tcp_keepalive_interval_secs",
    b"coalesce_connect_failure_secs",
    b"coalesce_recovery_probe_secs",
    b"health_recovery_interval_secs",
    b"error_rate_window_secs",
    b"tcp_keepalive_time_secs",
    b"fingerprint_profiles",
    b"telegram_ip_ranges",
    b"upstream_recovery",
    b"tls_obfuscation",   # 15 — добьём перебором
    b"relay_buffer_size",
    b"max_connections",   # 15
    b"socks5_session_secs",
    b"apply_probability_percent",
    b"accept_invalid_certs",
]


def printable_ratio(b: bytes) -> float:
    if not b:
        return 0.0
    return sum(1 for x in b if x in PRINTABLE) / len(b)


def full_decode(data: bytes, K: bytes):
    """Расшифровать весь файл ключом K (фаза = смещение в файле) и найти JSON."""
    N = len(data)
    dec = bytes(data[x] ^ K[x % 16] for x in range(N))
    best = None
    start = 0
    while True:
        b = dec.find(0x7B, start)  # '{'
        if b < 0:
            break
        start = b + 1
        # быстрый отсев: следующий байт должен быть печатным
        if b + 1 < N and dec[b + 1] not in PRINTABLE:
            continue
        # отрезаем печатный префикс
        e = b
        while e < N and dec[e] in PRINTABLE:
            e += 1
        chunk = dec[b:e].decode('latin1')
        try:
            obj, end = json.JSONDecoder().raw_decode(chunk)
        except Exception:
            continue
        if isinstance(obj, dict) and (set(obj.keys()) & EXPECT):
            cand = (len(obj.keys()), obj, chunk[:end], b)
            if best is None or cand[0] > best[0]:
                best = cand
    return best


def recover(data: bytes):
    N = len(data)
    for crib in CRIBS:
        L = len(crib)
        for p in range(0, N - L):
            K = [None] * 16
            ok = True
            for m in range(L):
                idx = (p + m) % 16
                kb = data[p + m] ^ crib[m]
                if K[idx] is None:
                    K[idx] = kb
                elif K[idx] != kb:
                    ok = False
                    break
            if not ok:
                continue
            # печатное окружение?
            lo, hi = max(0, p - 64), min(N, p + L + 64)
            env = bytes(data[x] ^ (K[x % 16] if K[x % 16] is not None else 0)
                        for x in range(lo, hi))
            if printable_ratio(env) < 0.95:
                continue
            missing = [j for j in range(16) if K[j] is None]
            if len(missing) > 2:
                continue
            # перебор недостающих байт ключа (<=2)
            ranges = [range(256) if j in missing else range(K[j], K[j] + 1)
                      for j in range(16)]
            import itertools
            for combo in itertools.product(*ranges):
                res = full_decode(data, bytes(combo))
                if res:
                    return crib, p, bytes(combo), res
    return None


def main():
    path = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else 'config.extracted.json'
    data = open(path, 'rb').read()
    print(f"[*] файл: {path} ({len(data)} байт)")
    r = recover(data)
    if not r:
        print("[!] не удалось восстановить ключ ни одним crib'ом")
        sys.exit(2)
    crib, p, K, (nkeys, obj, jtext, boff) = r
    print(f"[+] crib '{crib.decode()}' @0x{p:x}")
    print(f"[+] XOR key = {K.hex().upper()}")
    print(f"[+] JSON @0x{boff:x}, размер {len(jtext)} байт, top-level: {list(obj.keys())}")
    if isinstance(obj.get('server'), dict):
        print(f"[+] server.bind_address = {obj['server'].get('bind_address')!r}")
    with open(out, 'w', encoding='utf-8') as f:
        json.dump(obj, f, ensure_ascii=False, indent=2)
    print(f"[+] сохранено -> {out}")


if __name__ == '__main__':
    main()
