/* engine.c - registry of the engines linked into this build (ajuste #29: compile-time table, no overlays). */
#include <stdint.h>
#include "engine.h"

extern const engine_t rad_engine;                 /* engines/rad/rad_engine.c */

static const engine_t *const registry[] = { &rad_engine };
#define N_ENGINES (sizeof(registry) / sizeof(registry[0]))

static uint8_t up(uint8_t c) { return (uint8_t)((c >= 'a' && c <= 'z') ? c - 32 : c); }

static const char *find_dot(const char *p)
{
    const char *dot = 0;
    for (; *p; p++) {
        if (*p == '\\' || *p == '/' || *p == ':') dot = 0;        /* a dot in a folder name is not an extension */
        else if (*p == '.') dot = p;
    }
    return dot;
}

uint8_t engine_has_ext(const char *path) { return (uint8_t)(find_dot(path) != 0); }

const engine_t *engine_for(const char *path)
{
    const char *dot = find_dot(path);
    uint8_t i, j, ok;
    if (!dot) return 0;
    for (i = 0; i < N_ENGINES; i++) {
        const char *e = registry[i]->ext;
        ok = 1;
        for (j = 0; ok; j++) {
            if (up((uint8_t)dot[j]) != (uint8_t)e[j]) ok = 0;
            if (!e[j]) break;
        }
        if (ok) return registry[i];
    }
    return 0;
}

const engine_t *engine_default(void) { return registry[0]; }
