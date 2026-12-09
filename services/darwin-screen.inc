/* The exported class contains no grant or framebuffer address. Even a retained
 * NSScreen reads the current logical description with the caller's authority. */
#include "darwin-screen-geometry.h"
extern __attribute__((visibility("hidden"))) const char screen_class[];

static __attribute__((noinline)) int screen_query(struct screen_description *d)
{
    long rc;
    unsigned char error;
    __asm__ volatile("syscall; setc %1" : "=a"(rc), "=qm"(error)
                     : "a"(SPACE_OUTPUT_WORK_AREA), "D"(sizeof *d), "S"(d)
                     : "rcx", "r11", "cc", "memory");
    return !error && !rc;
}

/* Immutable NSScreen with the SDK's private instance extent. +alloc is not
 * a way to manufacture a connected display. No geometry is cached here. */
extern __attribute__((visibility("hidden"))) const char primary_screen[];

const void *screen_main(void)
{
    struct screen_description d;
    return screen_query(&d) ? primary_screen : NULL;
}

const void *screen_list(void)
{
    const void *item = screen_main();
    /* An activation is either granted metadata or not. Keep the Foundation
     * snapshot alive across autorelease pools and repeated enumeration. */
    if (!(*(const uint32_t *)0x50003ffc & 2)) appkit_unsupported();
    struct darwin_launch_slot *slot = darwin_launch_slot(screen_class,NULL);
    if (!slot) appkit_unsupported();
    if (!slot->value || (size_t)appkit_send(slot->value,"count") != (size_t)(item != NULL)) {
        const void *array = foundation_export("_OBJC_CLASS_$_NSArray", sizeof "_OBJC_CLASS_$_NSArray");
        const void *next = appkit_send(array,"arrayWithObjects:count:",&item,(size_t)(item != NULL));
        if (!next) appkit_unsupported();
        appkit_send(slot->value,"release");
        slot->value = appkit_send(next,"retain");
    }
    return slot->value;
}

struct screen_rect screen_frame(void)
{
    struct screen_description d;
    if (!screen_query(&d)) return (struct screen_rect){0};
    return primary_rect(d.output,d.output);
}

struct screen_rect screen_visible_frame(void)
{
    struct screen_description d;
    if (!screen_query(&d)) return (struct screen_rect){0};
    return primary_rect(d.output,d.work);
}

double screen_scale(void)
{
    struct screen_description d;
    return screen_query(&d) ? (double)d.numerator / d.denominator : 0;
}
