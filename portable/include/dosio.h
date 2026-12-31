#ifndef PORTABLE_DOSIO_H
#define PORTABLE_DOSIO_H
#include "dos_types.h"

/* Clock seed used by the standalone DOS observer. */
dos_ulong dosio_bios_ticks(void);
#endif
