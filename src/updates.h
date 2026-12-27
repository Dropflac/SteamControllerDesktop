#ifndef SCD_UPDATES_H
#define SCD_UPDATES_H
#include <stddef.h>

/* Call on a worker thread. Both versions use X.Y.Z. Returns 1 for an
   available update, 0 if current or ahead, -1 (latest empty) on error. */
int check_release(const wchar_t *current,wchar_t latest[48]);

#endif
