/* Two-word legacy __DATA,__dyld interface. Imports were eagerly bound;
 * receiving a lazy bind here means the call is outside that contract. */
void crt_lazy(void) { __builtin_trap(); }
/* The loader refuses mod_init/term sections. All admitted modules have an
 * empty delayed initializer list, and there is no termination list to register. */
static void delayed(void) {}
int crt_lookup(const char *name,void (**out)(void)) {
    const char *s="__dyld_make_delayed_module_initializer_calls";
    while (*s && *s==*name) { ++s; ++name; }
    *out = *s==*name ? delayed : 0;
    return *out!=0;
}
