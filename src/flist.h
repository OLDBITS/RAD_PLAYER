/* flist.h - the list of .RAD files of the folder of the song that plays, for the NEXT / PREVIOUS keys (ajuste #38).
 * Read ONCE at start-up with the DOS _FFIRST/_FNEXT (dosdir.s); alphabetical (upper/lower case alike); up to FMAX names. */
#ifndef FLIST_H
#define FLIST_H

#include <stdint.h>

void    flist_scan(const char *path);          /* reads "<folder of path>*.RAD" and remembers where 'path' is in the list */
uint8_t flist_count(void);
/* moves to the next (dir = +1) or previous (dir = -1) name, wrapping around, and writes "<folder><NAME>" into out (outsz bytes) */
void    flist_next(int8_t dir, char *out, uint8_t outsz);

#endif
