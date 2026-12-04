#ifndef SPACE_XAR_EXPAT_CONFIG_H
#define SPACE_XAR_EXPAT_CONFIG_H

#define BYTEORDER 1234
#define XML_GE 0
#define XML_CONTEXT_BYTES 0
#define XML_POOR_ENTROPY 1

/* Only Expat's hash-table fallback consumes these. There is no guest
 * environment, process ID, clock service or OS entropy import in this ABI. */
#include <stdlib.h>
#include <sys/time.h>
#include <unistd.h>
#define getenv(name) ((char *)0)
#define getpid() 0
#define gettimeofday(tv, tz) ((tv)->tv_usec = (long)__builtin_readcyclecounter(), 0)

#endif
