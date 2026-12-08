/* flist.c - see flist.h. fib / dd_* are shared with dosdir.s. */
#include <stdint.h>
#include "flist.h"

uint8_t fib[64];                    /* DOS file information block: +1 name (13) */
const uint8_t *dd_p;
uint8_t dd_n, dd_err;
void dd_first(void);
void dd_next(void);

#define FMAX 32
static char    names[FMAX][13];
static char    prefix[48];          /* folder part of the path given on the command line (with the final \ or :), may be empty */
static uint8_t nf, cur;

static uint8_t up(uint8_t c) { return (uint8_t)((c >= 'a' && c <= 'z') ? c - 32 : c); }

static uint8_t less(const char *a, const char *b)
{
    uint8_t i, ca, cb;
    for (i = 0; i < 12; i++) {
        ca = up((uint8_t)a[i]); cb = up((uint8_t)b[i]);
        if (ca != cb) return (uint8_t)(ca < cb);
        if (!ca) break;
    }
    return 0;
}

void flist_scan(const char *path)
{
    char spec[56], base[13];
    uint8_t i, j, p, last = 0, k;

    for (i = 0; path[i]; i++) if (path[i] == '\\' || path[i] == '/' || path[i] == ':') last = (uint8_t)(i + 1);
    if (last > sizeof(prefix) - 1) last = sizeof(prefix) - 1;
    for (i = 0; i < last; i++) prefix[i] = path[i];
    prefix[last] = 0;
    for (k = 0; path[last + k] && k < 12; k++) base[k] = (char)up((uint8_t)path[last + k]);
    base[k] = 0;

    for (i = 0; i < last; i++) spec[i] = prefix[i];
    spec[last] = '*'; spec[last + 1] = '.'; spec[last + 2] = 'R'; spec[last + 3] = 'A'; spec[last + 4] = 'D'; spec[last + 5] = 0;
    nf = 0; cur = 0;
    dd_p = (const uint8_t *)spec; dd_n = 0;                           /* normal files only */
    dd_first();
    while (!dd_err) {
        if (nf < FMAX) {
            char t[13];
            for (j = 0; j < 12 && fib[1 + j]; j++) t[j] = (char)up(fib[1 + j]);
            t[j] = 0;
            for (p = 0; p < nf && !less(t, names[p]); p++) ;           /* sorted insertion */
            for (i = nf; i > p; i--) for (j = 0; j < 13; j++) names[i][j] = names[i - 1][j];
            for (j = 0; j < 13; j++) names[p][j] = t[j];
            nf++;
        }
        dd_next();
    }
    for (i = 0; i < nf; i++) {                                         /* where is the song that plays? */
        j = 0; while (base[j] && names[i][j] == base[j]) j++;
        if (names[i][j] == base[j]) { cur = i; break; }
    }
}

uint8_t flist_count(void) { return nf; }

void flist_next(int8_t dir, char *out, uint8_t outsz)
{
    uint8_t i = 0, j;
    if (!nf) { out[0] = 0; return; }
    if (dir > 0) cur = (uint8_t)(cur + 1 >= nf ? 0 : cur + 1); else cur = (uint8_t)(cur ? cur - 1 : nf - 1);
    for (j = 0; prefix[j] && i < outsz - 1; j++) out[i++] = prefix[j];
    for (j = 0; names[cur][j] && i < outsz - 1; j++) out[i++] = names[cur][j];
    out[i] = 0;
}
