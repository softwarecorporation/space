#ifndef PROVIDER_SETJMP_H
#define PROVIDER_SETJMP_H
/* MicroQuickJS uses only setjmp on parser entry and longjmp(env, 1) on error. */
typedef void *jmp_buf[5];
#define setjmp(env) __builtin_setjmp(env)
#define longjmp(env, value) __builtin_longjmp(env, value)
#endif
