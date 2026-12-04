#include <mach-o/dyld.h>
#include <stdio.h>

enum { capacity = 4096, marker = 0x5a };
static char saved_name[capacity];
static char storage[1 + capacity + 1];
static struct {
    volatile uint32_t before;
    uint32_t size;
    volatile uint32_t after;
} arg = {0x12345678, 0, 0x87654321};

static uint32_t size_with_nul(const char *s) {
    for (uint32_t i = 0; i < capacity; ++i)
        if (s[i] == '\0') return i + 1;
    return 0;
}

static int equal_bytes(const char *a, const char *b, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        if (a[i] != b[i]) return 0;
    return 1;
}

int main(int argc, char **argv, char **envp, char **apple) {
    (void)envp;
    if (argc != 2 || !argv[0][0] || argv[1][0] != '/') return 1;
    char *name = argv[0];
    uint32_t name_size = size_with_nul(name), needed = size_with_nul(argv[1]);
    if (!name_size || !needed ||
        (name_size == needed && equal_bytes(name, argv[1], needed))) return 1;
    for (uint32_t i = 0; i < name_size; ++i) saved_name[i] = name[i];

    if (_NSGetExecutablePath(NULL, &arg.size) != -1 || arg.size != needed) return 2;

    // Volatile writes keep the sentinel fill independent of a memset import.
    volatile char *guard = storage;
    for (uint32_t i = 0; i < needed + 2; ++i) guard[i] = marker;
    arg.size = needed - 1;
    if (_NSGetExecutablePath(storage + 1, &arg.size) != -1 || arg.size != needed) return 3;
    for (uint32_t i = 0; i < needed + 2; ++i)
        if (guard[i] != marker) return 4;

    if (_NSGetExecutablePath(storage + 1, &arg.size) != 0 || arg.size != needed) return 5;
    if (!equal_bytes(storage + 1, argv[1], needed)) return 6;
    if (guard[0] != marker || guard[needed + 1] != marker ||
        arg.before != 0x12345678 || arg.after != 0x87654321) return 7;
    if (argv[0] != name || !equal_bytes(name, saved_name, name_size)) return 8;

    static const char key[] = "executable_path=";
    while (apple && *apple) {
        if (equal_bytes(*apple, key, sizeof key - 1) &&
            equal_bytes(*apple + (sizeof key - 1), argv[1], needed)) break;
        ++apple;
    }
    if (!apple || !*apple) return 10;
    return puts("Executable path: PASS") < 0 ? 9 : 0;
}
