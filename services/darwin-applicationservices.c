/* Process Manager sees only the current Darwin activation. A serial number
 * is an opaque identity, not an AX grant or a host process handle. */
#include "darwin-libsystem-lookup.h"

struct serial { uint32_t high, low; };
enum { paramErr = -50, memFullErr = -108, procNotFound = -600, currentProcess = 2 };

static int current_pid(void)
{
    int (*get_pid)(void) = libsystem_lookup("_getpid", sizeof "_getpid");
    return get_pid ? get_pid() : -1;
}

int GetProcessForPID(int pid, struct serial *out)
{
    if (!out) return paramErr;
    if (pid <= 0 || pid != current_pid()) return procNotFound;
    *out = (struct serial){1, (uint32_t)pid};
    return 0;
}

int CopyProcessName(const struct serial *psn, const void **out)
{
    if (!psn || !out) return paramErr;
    int pid = current_pid();
    if (pid <= 0 || !((psn->high == 1 && psn->low == (uint32_t)pid) ||
                      (!psn->high && psn->low == currentProcess))) return procNotFound;
    /* Use the immutable executable_path, not the shell's argv[0] alias. */
    const char *name = (const char *)0x4ffff010;
    for (const char *p = name; *p; ++p) if (*p == '/') name = p + 1;
    if (!*name || !(*(const uint32_t *)0x4ffffff8 & (1u << 7))) return paramErr;
    for (const char *p = name; *p; ++p) if ((unsigned char)*p > 127) return paramErr;
    const void *(*create)(const void *, const char *, uint32_t) = CF(CFStringCreateWithCString);
    if (!create) return paramErr;
    const void *value = create(NULL, name, 0x08000100);
    if (!value) return memFullErr;
    *out = value;
    return 0;
}
