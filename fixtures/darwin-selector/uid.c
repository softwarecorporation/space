#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

extern int bundledSelectorValue(SEL selector, int value);

int main(int argc, char **argv) {
    if (argc > 1) {
        char long_name[257];
        memset(long_name, 'x', sizeof long_name - 1);
        long_name[sizeof long_name - 1] = 0;
        const char *name = !strcmp(argv[1], "long") ? long_name :
                           !strcmp(argv[1], "empty") ? "" : argv[1];
        (void)sel_getUid(name);
        puts("unsupported lookup returned");
        return 1;
    }
    char name[] = "probeMix:";
    SEL mix = sel_getUid(name);
    name[0] = 'x';
    if (!mix || sel_getUid(NULL) || mix != sel_getUid("probeMix:") ||
        bundledSelectorValue(mix, 19) != 64) return 2;
    puts("C selector lookup: PASS");
    return 0;
}
