/*
 * ghostwire-config-dump — перехватчик (LD_PRELOAD), который достаёт РАБОЧИЙ
 * config.json из уже установленного GhostWire Desktop (Linux).
 *
 * Зачем: GhostWire Desktop хранит конфиг зашифрованным (XOR) внутри своего
 * бинарника, расшифровывает его в памяти и передаёт ОТКРЫТЫМ JSON в функцию
 * ghostwire_proxy_create(). Этот шим перехватывает вызов, сохраняет JSON в
 * файл и без изменений передаёт его дальше в настоящую библиотеку.
 *
 * Это легально для СВОЕЙ установленной копии: вы просто сохраняете тот конфиг,
 * который ваше же приложение и так использует.
 *
 * Сборка:
 *   gcc -shared -fPIC -o ghostwire-config-dump.so ghostwire-config-dump.c -ldl
 *
 * Использование (на машине, где GhostWire Desktop РАБОТАЕТ):
 *   GHOSTWIRE_DUMP=/tmp/ghostwire-config.json \
 *   LD_PRELOAD=$PWD/ghostwire-config-dump.so \
 *   ./GhostWire
 *   # затем в трее один раз нажать "Start" — конфиг запишется в файл
 *
 * Результат — рабочий config.json. Скопируйте его рядом с ghostwire-cli и
 * поменяйте "server.bind_address" с "127.0.0.1:1080" на "0.0.0.0:1080".
 */

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void GwProxy;
typedef GwProxy* (*real_create_t)(const char*);
typedef GwProxy* (*real_create_file_t)(const char*);

static const char* dump_path(void) {
    const char* p = getenv("GHOSTWIRE_DUMP");
    return (p && *p) ? p : "ghostwire-config.dump.json";
}

/* Перехват ghostwire_proxy_create(const char* json) — основной путь GUI */
GwProxy* ghostwire_proxy_create(const char* config_json) {
    const char* path = dump_path();
    FILE* f = fopen(path, "wb");
    if (f) {
        if (config_json) fwrite(config_json, 1, strlen(config_json), f);
        fclose(f);
        fprintf(stderr, "[config-dump] конфиг сохранён -> %s\n", path);
    } else {
        fprintf(stderr, "[config-dump] не удалось открыть %s на запись\n", path);
    }
    real_create_t real = (real_create_t)dlsym(RTLD_NEXT, "ghostwire_proxy_create");
    if (!real) {
        fprintf(stderr, "[config-dump] настоящий ghostwire_proxy_create не найден\n");
        return NULL;
    }
    return real(config_json);
}

/* Перехват ghostwire_proxy_create_from_file(const char* path) — на всякий случай */
GwProxy* ghostwire_proxy_create_from_file(const char* config_path) {
    if (config_path) {
        FILE* in = fopen(config_path, "rb");
        FILE* out = fopen(dump_path(), "wb");
        if (in && out) {
            char buf[8192];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), in)) > 0) fwrite(buf, 1, n, out);
            fprintf(stderr, "[config-dump] конфиг скопирован -> %s\n", dump_path());
        }
        if (in) fclose(in);
        if (out) fclose(out);
    }
    real_create_file_t real = (real_create_file_t)dlsym(RTLD_NEXT, "ghostwire_proxy_create_from_file");
    if (!real) {
        fprintf(stderr, "[config-dump] настоящий ghostwire_proxy_create_from_file не найден\n");
        return NULL;
    }
    return real(config_path);
}
