/* Preferred-address ARM Mach-O client. Only the application's import slots
 * and its own data have fixed addresses; the provider is opaque. */
#ifdef IPHONE_SDK
#include <stdlib.h>
#include <unistd.h>
#else
extern int atexit(void (*)(void));
extern void exit(int) __attribute__((noreturn));
extern void _exit(int) __attribute__((noreturn));
#endif
typedef void (*handler)(void);
struct imports { __typeof__(&atexit) reg; __typeof__(&exit) normal; __typeof__(&_exit) raw; int *err; };
struct client { handler finish, one, two, late, tick; unsigned trace, mode; };
static const struct imports *const api = (const void *)0x2000;
static struct client *const app = (void *)0x2100;

void one(void) { app->trace = app->trace * 10 + 1; }
void two(void) {
    app->trace = app->trace * 10 + 2;
    if (api->reg(app->late)) api->raw(1);
}
void late(void) { app->trace = app->trace * 10 + 3; }
void tick(void) { ++app->trace; }
void finish(void) {
    if (app->mode == 'f') api->raw(app->trace == 31 ? 76 : 2);
    if (app->trace != 231) api->raw(3);
    if (app->mode != 'p' && app->mode != 'q') api->raw(app->trace + (app->mode == 'e'));
}

int main(int argc, char **argv) {
    app->mode = argc > 1 ? argv[1][0] : 'm';
    if (app->trace || api->reg(app->finish)) api->raw(4);
    if (app->mode == 'f' || app->mode == 's') {
        for (int i=1; i<32; ++i) if (api->reg(app->tick)) api->raw(5);
        if (api->reg(app->one) != -1 || *api->err != 12) api->raw(6);
        if (app->mode == 's') api->raw(77); /* discard a full list */
    } else {
        if (api->reg(app->one) || api->reg(app->two)) api->raw(7);
        if (app->mode == 'n' && api->reg((handler)app)) api->raw(8); /* NX */
        if (app->mode == 'r') api->raw(73);
        if (app->mode == 'e' || app->mode == 'q') api->normal(58);
    }
    return 41;
}
