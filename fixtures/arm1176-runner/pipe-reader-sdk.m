#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSThread.h>
#include <sys/wait.h>
#include <unistd.h>

@interface CheckChild : NSObject
- (void)work:(id)object;
@end

static const struct {
    __typeof__(&pipe) pipe;
    __typeof__(&fork) fork;
    __typeof__(&dup2) dup2;
    __typeof__(&close) close;
    __typeof__(&execve) execve;
    __typeof__(&read) read;
    __typeof__(&write) write;
    __typeof__(&waitpid) waitpid;
} *const api=(void *)0x607c;
extern struct { int input[2],output[2]; volatile int phase; pid_t pid; unsigned cancel; } state;

int observer(Class child, NSAutoreleasePool *pool, const unsigned *dependency, Class *refs, unsigned cancel) {
    int *input=state.input,*output=state.output;
    if (*dependency || api->pipe(output) || api->pipe(input)) return 1;
    pid_t pid=api->fork();
    if (pid<0) return 2;
    if (!pid) {
        if (api->dup2(input[0],0) || api->dup2(output[1],1)!=1 || api->close(2) ||
            api->close(input[0]) || api->close(input[1]) || api->close(output[0]) || api->close(output[1])) return 3;
        static char *const args[]={"child","a","b","X=1",NULL};
        api->execve(args[0],args,args+3);
        return 4;
    }
    if (api->close(input[0]) || api->close(output[1])) return 5;
    state.pid=pid; state.cancel=cancel;
    id target=[[child alloc] init];
    [refs[2] detachNewThreadSelector:@selector(work:) toTarget:target withObject:nil];
    for (unsigned i=0;i<1024 && !state.phase;++i) {}
    unsigned char value=62;
    if (state.phase!=1 || api->write(input[1],&value,1)!=1) return 6;
    for (unsigned i=0;i<1024 && state.phase==1;++i) {}
    if (state.phase!=2) return 7;
    if (cancel) {
        /* A pending read must not consume bytes from a reused descriptor. */
        int reader=output[0];
        if (api->close(reader) || api->pipe(output) || output[0]!=reader || api->write(output[1],&value,1)!=1) return 9;
    }
    if (api->close(input[1])) return 10;
    for (unsigned i=0;i<1024 && state.phase==2;++i) {}
    if (state.phase!=3) return 8;
    if (cancel && (api->read(output[0],&value,1)!=1 || value!=62 || api->close(output[0]) || api->close(output[1]))) return 11;
    [target release]; [pool drain];
    return 151;
}

void work(CheckChild *self, SEL cmd, id object) {
    unsigned char reply[2];
    int status=-1;
    if (!self || !cmd || object || api->read(0,reply,1)!=-1) return;
    state.phase=1;
    int reader=state.output[0];
    if (api->read(reader,reply,2)!=2 || reply[0]!=63 || reply[1]!='X' ||
        api->waitpid(state.pid,&status,WNOHANG) || status!=-1) return;
    state.phase=2;
    if (api->read(reader,reply,1)!=(state.cancel ? -1 : 0) || (!state.cancel && api->close(reader)) ||
        api->waitpid(state.pid,&status,0)!=state.pid || status!=(37<<8)) return;
    state.phase=3;
}
