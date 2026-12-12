#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSThread.h>

@interface CheckChild : NSObject
- (void)work:(id)object;
@end
extern void foundation_run_main(void);

/* Shared guest __DATA. The initial handshake uses plain loads and stores. */
extern volatile struct {
    Class thread, pool;
    CheckChild *target;
    NSObject *argument;
    NSThread *main, *worker;
    unsigned phase;
} state;

int observer(Class child, NSAutoreleasePool *outer, const volatile unsigned *dependency, Class *refs) {
    Class thread=refs[2];
    NSThread *main=[thread currentThread];
    if (*dependency || !main || [thread mainThread]!=main || ![thread isMainThread] ||
        [thread isMultiThreaded] || ![main isMainThread] || ![main isExecuting] || [main isFinished]) return 1;
    state.main=main;
    state.thread=thread;
    state.pool=refs[0];
    state.target=[[child alloc] init];
    state.argument=[[child alloc] init];
    if (!state.target || !state.argument || state.target==state.argument || state.phase) return 2;
    [thread detachNewThreadSelector:@selector(work:) toTarget:state.target withObject:state.argument];
    for (unsigned i=0; i<8192 && !state.phase; ++i) {}
    NSThread *worker=state.worker;
    if (state.phase!=1 || ![thread isMultiThreaded] || ![thread isMainThread] ||
        [thread currentThread]!=main || ![worker isExecuting] || [worker isFinished]) return 3;
    /* Enqueue while the worker's pool is open: a shared pool stack drains this too early. */
    NSObject *probe=[[[[child alloc] init] retain] autorelease];
    state.phase=2;
    for (unsigned i=0; i<8192 && state.phase<5; ++i) foundation_run_main();
    if (state.phase!=5) return 4;
    for (unsigned i=0; i<512 && ![worker isFinished]; ++i) {}
    if (![worker isFinished] || [worker isExecuting] || ![thread isMultiThreaded]) return 5;
    if ([state.target retainCount]!=1 || [state.argument retainCount]!=1) return 8;
    [state.target performSelectorOnMainThread:@selector(work:) withObject:nil waitUntilDone:NO];
    if (state.phase!=5 || [state.target retainCount]!=2) return 9;
    foundation_run_main();
    if (state.phase!=6 || [state.target retainCount]!=1) return 10;
    [state.target performSelectorOnMainThread:@selector(work:) withObject:state.argument waitUntilDone:YES];
    if (state.phase!=7) return 11;
    if ([probe retainCount]!=2) return 6;
    [outer drain];
    if ([probe retainCount]!=1) return 7;
    [probe release]; [worker release]; [state.argument release]; [state.target release];
    return 150;
}

/* -[CheckChild work:] in the fixture's fragile method list. */
void work(CheckChild *self, SEL cmd, id object) {
    if (self!=state.target || !cmd) return;
    if ([state.thread currentThread]==state.main) {
        if ((state.phase==2 || state.phase==5) && !object) ++state.phase;
        else if ((state.phase==3 || state.phase==6) && object==state.argument) ++state.phase;
        return;
    }
    if (object!=state.argument) return;
    const void *sent=@selector(work:), *received=cmd;
    const char *actual=received, *expected=sent;
    for (unsigned i=0; i<sizeof("work:"); ++i) if (actual[i]!=expected[i]) return;
    Class thread=state.thread;
    NSAutoreleasePool *pool=[[state.pool alloc] init];
    NSThread *worker=[thread currentThread];
    if (!pool || !worker || worker==state.main || [thread mainThread]!=state.main ||
        [thread isMainThread] || ![thread isMultiThreaded] || [worker isMainThread] ||
        ![worker isExecuting] || [worker isFinished]) return;
    NSObject *probe=[[[[self class] alloc] init] retain];
    [probe autorelease];
    if ([probe retainCount]!=2) return;
    state.worker=[worker retain];
    state.phase=1;
    for (unsigned i=0; i<8192 && state.phase==1; ++i) {}
    if (state.phase!=2 || [thread currentThread]!=worker) return;
    [pool drain];
    if ([probe retainCount]!=1) return;
    [probe release];
    [self performSelectorOnMainThread:@selector(work:) withObject:nil waitUntilDone:NO];
    [self performSelectorOnMainThread:@selector(work:) withObject:object waitUntilDone:YES];
    if (state.phase==4 && [thread currentThread]==worker) state.phase=5;
}
