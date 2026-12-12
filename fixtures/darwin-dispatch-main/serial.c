#include <dispatch/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int stage;
static dispatch_once_t token;
static dispatch_queue_t logger;

static void initialize(void *context) {
    if (context != &stage || stage++) exit(10);
    logger = dispatch_queue_create(NULL, DISPATCH_QUEUE_SERIAL);
}

int main(int argc, char **argv) {
    dispatch_once_f(&token, &stage, initialize);
    dispatch_once_f(&token, NULL, initialize);
    dispatch_queue_t other = dispatch_queue_create("second", DISPATCH_QUEUE_SERIAL);
    if (!logger || !other || other == logger || stage != 1) return 1;
    int recursive = argc == 2 && !strcmp(argv[1], "recursive");
    dispatch_sync(logger, ^{
        if (stage++ != 1) exit(2);
        if (recursive) puts("recursive sync");
        dispatch_sync(recursive ? logger : other, ^{ if (stage++ != 2) exit(3); });
        if (stage++ != 3) exit(4);
    });
    if (stage != 4) return 5;
    dispatch_sync(logger, ^{ if (stage++ != 4) exit(6); });
    dispatch_release(other);
    dispatch_release(logger);
    return stage != 5 || puts("serial sync: PASS") < 0;
}
