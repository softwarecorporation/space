#include "live-layout.h"

/* The single guest thread shares its cell with legacy direct errno imports. */
int *__error(void) { return (int *)ARM_ERRNO; }
