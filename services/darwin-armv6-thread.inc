/* 1A543a reserves 44 private bytes after the private object pointer. */
struct thread { const struct cls *isa; id private,target,arg; const char *selector; unsigned state,pad[7]; };
_Static_assert(sizeof(struct thread)==52,"NSThread");
extern const struct cls foundation_thread;
__attribute__((naked)) void foundation_spawn(void) { __asm__("svc #0x80\n bx lr"); }
__attribute__((naked)) void foundation_yield(void) { __asm__("svc #0x80\n bx lr"); }
__attribute__((naked,noreturn)) void foundation_finish(void) { __asm__("svc #0x80\n udf #0"); }
static void perform_main(id target,const char *cmd,const char *selector,id arg,signed char wait) {
    if (!selector || !responds(target,0,selector)) __builtin_trap();
    if (wait && !foundation_on_worker()) {
        objc_msgSend(target,selector,arg);
        return;
    }
    struct main_call call={objc_msgSend(target,"retain"),objc_msgSend(arg,"retain"),selector};
    unsigned ticket=S->posted;
    if (ticket-S->completed>=main_capacity) __builtin_trap();
    S->pending[ticket%main_capacity]=call;
    S->posted=ticket+1;
    /* Only the worker waits. Main may finish other calls before it resumes. */
    while (wait && ticket-S->completed<main_capacity) foundation_yield();
}
void foundation_run_main(void) {
    if (S->posted==S->completed) return;
    if (foundation_on_worker()) __builtin_trap();
    unsigned end=S->posted;
    do {
        struct main_call call=S->pending[S->completed%main_capacity];
        id pool=push(alloc((id)&foundation_pool,0),0);
        objc_msgSend(call.target,call.selector,call.arg);
        objc_msgSend(call.arg,"release");
        objc_msgSend(call.target,"release");
        drain(pool,0);
        ++S->completed;
    } while (S->completed!=end);
}
int foundation_main_pending(void) { return S->posted!=S->completed; }
enum { executing=1, finished=2 };
static id main_thread(id cls,const char *cmd) {
    if (!S->main_thread) {
        S->main_thread=foundation_alloc_class(&foundation_thread);
        if (!S->main_thread) __builtin_trap();
        ((struct thread *)S->main_thread)->state=executing;
    }
    return S->main_thread;
}
static id current_thread(id cls,const char *cmd) {
    return foundation_on_worker() ? S->worker : main_thread(cls,cmd);
}
static signed char is_main_thread(id self,const char *cmd) { return self==S->main_thread; }
static signed char on_main(id cls,const char *cmd) { return !foundation_on_worker(); }
static signed char multi(id cls,const char *cmd) { return S->multithreaded!=0; }
static signed char running_thread(struct thread *t,const char *cmd) { return t->state==executing; }
static signed char finished_thread(struct thread *t,const char *cmd) { return t->state==finished; }
static void detach_thread(id cls,const char *cmd,const char *selector,id target,id arg) {
    if (S->worker || !target || !selector || !responds(target,0,selector)) __builtin_trap();
    main_thread(cls,cmd);
    struct thread *t=(struct thread *)foundation_alloc_class(&foundation_thread);
    if (!t) __builtin_trap();
    t->target=objc_msgSend(target,"retain");
    t->arg=objc_msgSend(arg,"retain");
    t->selector=selector;
    t->state=executing;
    S->worker=(id)t;
    S->multithreaded=1;
    foundation_spawn();
}
void foundation_worker_entry(void) {
    struct thread *t=(struct thread *)S->worker;
    objc_msgSend(t->target,t->selector,t->arg);
    while (S->pool[1].depth) drain(S->pool[1].frame[S->pool[1].depth-1].pool,0);
    objc_msgSend(t->arg,"release");
    objc_msgSend(t->target,"release");
    t->state=finished;
    S->worker=0;
    release((id)t,0);
    foundation_finish();
}
LIST(thread_class_methods,5,METHOD("mainThread","@",main_thread),METHOD("currentThread","@",current_thread),
    METHOD("isMainThread","c",on_main),METHOD("isMultiThreaded","c",multi),
    {"detachNewThreadSelector:toTarget:withObject:","v20@0:4:8@12@16",(imp)detach_thread});
LIST(thread_methods,3,METHOD("isMainThread","c",is_main_thread),METHOD("isExecuting","c",running_thread),
    METHOD("isFinished","c",finished_thread));
static const struct cls thread_meta={&foundation_meta,&foundation_meta,"NSThread",0,0x4002,48,0,&thread_class_methods};
const struct cls foundation_thread={&thread_meta,&foundation_object,"NSThread",0,0x4001,sizeof(struct thread),0,&thread_methods};
