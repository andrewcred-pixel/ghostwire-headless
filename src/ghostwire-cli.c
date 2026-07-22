/*
 * ghostwire-cli — headless-запуск анти-DPI SOCKS5-прокси GhostWire.
 *
 * Загружает libghostwire.so в рантайме, создаёт прокси из JSON-конфига,
 * запускает его, периодически печатает статистику и корректно завершается
 * по SIGINT/SIGTERM (Ctrl-C или `systemctl stop`).
 *
 * Сборка:  ./build.sh        (или вручную, см. README.md)
 * Запуск:  ./ghostwire-cli [путь/к/config.json]   (по умолчанию ./config.json)
 *
 * Библиотека ищется в таком порядке:
 *   1) $GHOSTWIRE_LIB         (полный путь к .so)
 *   2) ./lib/libghostwire.so
 *   3) ./libghostwire.so
 *   4) libghostwire.so        (через LD_LIBRARY_PATH / ldconfig)
 */

#include <dlfcn.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "ghostwire.h"

typedef GwProxy* (*fn_create_from_file)(const char*);
typedef void     (*fn_free)(GwProxy*);
typedef int      (*fn_start)(GwProxy*);
typedef void     (*fn_stop)(GwProxy*);
typedef GhostWireProxyState (*fn_get_state)(const GwProxy*);
typedef void     (*fn_get_stats)(const GwProxy*, GhostWireProxyStats*);

static volatile sig_atomic_t g_stop = 0;

static void on_signal(int sig) {
    (void)sig;
    g_stop = 1;
}

static const char* state_name(GhostWireProxyState s) {
    switch (s) {
        case GHOSTWIRE_PROXY_ONLINE:   return "ONLINE";
        case GHOSTWIRE_PROXY_DEGRADED: return "DEGRADED";
        default:                       return "OFFLINE";
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0)) {
        printf("ghostwire-cli — headless GhostWire anti-DPI SOCKS5 proxy\n\n"
               "Usage: ghostwire-cli [config.json]\n\n"
               "Env:\n"
               "  GHOSTWIRE_LIB   full path to libghostwire.so (optional)\n\n"
               "Stop with Ctrl-C (SIGINT) or SIGTERM.\n");
        return 0;
    }

    const char* config_path = (argc > 1) ? argv[1] : "config.json";

    const char* lib_env = getenv("GHOSTWIRE_LIB");
    const char* candidates[] = {
        lib_env,                    /* может быть NULL */
        "./lib/libghostwire.so",
        "./libghostwire.so",
        "libghostwire.so",
    };

    void* lib = NULL;
    const char* used = NULL;
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        if (!candidates[i]) continue;
        lib = dlopen(candidates[i], RTLD_NOW | RTLD_LOCAL);
        if (lib) { used = candidates[i]; break; }
    }
    if (!lib) {
        fprintf(stderr, "ERROR: не удалось загрузить libghostwire.so: %s\n", dlerror());
        fprintf(stderr, "Подсказка: GHOSTWIRE_LIB=/полный/путь/к/libghostwire.so\n");
        return 1;
    }

    fn_create_from_file p_create = (fn_create_from_file)dlsym(lib, "ghostwire_proxy_create_from_file");
    fn_free      p_free   = (fn_free)     dlsym(lib, "ghostwire_proxy_free");
    fn_start     p_start  = (fn_start)    dlsym(lib, "ghostwire_proxy_start");
    fn_stop      p_stop   = (fn_stop)     dlsym(lib, "ghostwire_proxy_stop");
    fn_get_state p_state  = (fn_get_state)dlsym(lib, "ghostwire_proxy_get_state");
    fn_get_stats p_stats  = (fn_get_stats)dlsym(lib, "ghostwire_proxy_get_stats");

    if (!p_create || !p_free || !p_start || !p_stop || !p_state || !p_stats) {
        fprintf(stderr, "ERROR: в библиотеке отсутствуют нужные символы\n");
        return 1;
    }

    printf("[ghostwire-cli] library: %s\n", used);
    printf("[ghostwire-cli] config:  %s\n", config_path);

    GwProxy* proxy = p_create(config_path);
    if (!proxy) {
        fprintf(stderr,
            "ERROR: не удалось создать прокси.\n"
            "  Проверьте, что '%s' существует, это валидный JSON и в нём есть\n"
            "  реальные секции 'datacenters' и 'ip_detection' (см. README.md).\n",
            config_path);
        return 1;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    if (p_start(proxy) != 0) {
        fprintf(stderr, "ERROR: не удалось запустить прокси "
                        "(порт занят? неверный bind_address? битый конфиг?)\n");
        p_free(proxy);
        return 1;
    }

    printf("[ghostwire-cli] прокси запущен — Ctrl-C для остановки\n");

    unsigned tick = 0;
    while (!g_stop) {
        sleep(1);
        if (g_stop) break;
        if (++tick % 10 == 0) {            /* каждые ~10 секунд */
            GhostWireProxyStats st;
            memset(&st, 0, sizeof(st));
            p_stats(proxy, &st);
            GhostWireProxyState s = p_state(proxy);
            printf("[stats] state=%s active=%llu total=%llu rx=%llu tx=%llu err=%llu rot=%llu\n",
                   state_name(s),
                   (unsigned long long)st.active_connections,
                   (unsigned long long)st.total_connections,
                   (unsigned long long)st.bytes_received,
                   (unsigned long long)st.bytes_sent,
                   (unsigned long long)st.errors,
                   (unsigned long long)st.ip_rotations);
            fflush(stdout);
        }
    }

    printf("\n[ghostwire-cli] останавливаю...\n");
    p_stop(proxy);
    p_free(proxy);
    dlclose(lib);
    printf("[ghostwire-cli] остановлен.\n");
    return 0;
}
