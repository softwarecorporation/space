#pragma once
#include <stddef.h>

enum { HOST_METHODS = 16, HOST_LIMIT = 32, CALL_LIMIT = 64 };
enum NativeType { T_VOID, T_VALUE, T_STRING, T_RECT, T_BOOL, T_DOUBLE };
typedef struct {
    const char *selector; /* NULL for a Block */
    unsigned char result, argc, arg[2];
} NativeMethod;
typedef struct { double x, y, width, height; } BridgeRect;

enum InputKind { INPUT_BAD, INPUT_UNDEFINED, INPUT_VALUE, INPUT_TEXT, INPUT_HOST, INPUT_BLOCK };
typedef struct {
    enum InputKind kind;
    void *object;
    const char *bytes;
    size_t length;
    unsigned count;
    NativeMethod methods[HOST_METHODS];
} NativeInput;

typedef struct NativeFrame { void *owner, *exception; struct NativeFrame *outer; } NativeFrame;
void native_enter(NativeFrame *frame);
void *native_leave(NativeFrame *frame);
void *native_wrap(void *owner, void *handle);
void *native_handle(void *owner, void *value);
void native_release(void *object, int block);
void *native_string(const char *text);
void native_drop_string(void *object);
void *native_send(const NativeMethod *method, void *receiver, void *a, void *b);
void *native_global(void *engine, void *owner, const char *key, NativeInput *input, void **exception);
void *native_original(void *engine, void *handle, void **exception);
