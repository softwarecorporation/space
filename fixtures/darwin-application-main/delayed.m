#import <AppKit/NSApplication.h>
#import <Foundation/NSRunLoop.h>
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <mach/clock.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern mach_port_t host_self_trap(void), mach_reply_port(void);
extern int legacy_message(mach_msg_header_t *,unsigned,unsigned,unsigned,mach_port_t,unsigned,mach_port_t);
/* Measure against separate SDK-format requests, not the provider deadline. */
static uint64_t ticks(void) {
    static mach_port_t clock, reply;
    union { __Request__host_get_clock_service_t get; __Reply__host_get_clock_service_t port;
            __Reply__clock_get_time_t time; unsigned char bytes[64]; } m = {0};
    if (!clock) {
        reply = mach_reply_port();
        m.get.Head = (mach_msg_header_t){.msgh_bits=0x1513,.msgh_remote_port=host_self_trap(),.msgh_local_port=reply,.msgh_id=206};
        m.get.NDR.int_rep=NDR_INT_LITTLE_ENDIAN; m.get.clock_id=SYSTEM_CLOCK;
        if (legacy_message(&m.get.Head,3,sizeof m.get,sizeof m,reply,0,0) || m.port.Head.msgh_id!=306 ||
            m.port.Head.msgh_size!=sizeof m.port || !(clock=m.port.clock_serv.name)) exit(21);
    }
    m.get.Head=(mach_msg_header_t){.msgh_bits=0x1513,.msgh_remote_port=clock,.msgh_local_port=reply,.msgh_id=1000};
    if (legacy_message(&m.get.Head,3,sizeof m.get.Head,sizeof m,reply,0,0) || m.time.Head.msgh_id!=1100 || m.time.RetCode) exit(22);
    return (uint64_t)m.time.cur_time.tv_sec*100 + m.time.cur_time.tv_nsec/10000000;
}

static int phase, drops, calls, reentered;
static uint64_t started;
static id observer, expectedArg, reentrantArg;
@interface Token : NSObject @end
@implementation Token
- (BOOL)isEqual:(id)other {
    if (!reentrantArg) {
        reentrantArg=other;
        /* Same tuple as the outer cancellation: not a previous request. */
        [observer performSelector:@selector(poison:) withObject:other afterDelay:0];
    }
    return other != nil;
}
- (void)dealloc { ++drops; [super dealloc]; }
@end
@interface Receiver : NSObject
- (void)early:(id)arg;
- (void)late:(id)arg;
@end
@interface LaunchObserver : NSObject <NSApplicationDelegate>
- (void)finish;
@end
@implementation Receiver
- (void)early:(id)arg {
    if (phase!=4 || arg!=expectedArg || drops!=2 || ++calls!=1 || ticks()-started < 5) exit(23);
}
- (void)late:(id)arg {
    if (phase!=4 || arg!=expectedArg || drops!=2 || ++calls!=2 || ticks()-started < 15) exit(33);
    [observer performSelector:@selector(finish) withObject:nil afterDelay:0];
}
- (void)dealloc { ++drops; [super dealloc]; }
@end
@implementation LaunchObserver
- (void)poison:(id)arg {
    if (!reentrantArg || arg!=reentrantArg || phase!=3 || reentered++) exit(24);
}
- (id)init {
    self=[super init]; observer=self;
    Token *a=[Token new], *b=[Token new];
    [self performSelector:@selector(poison:) withObject:a afterDelay:3600];
    [self performSelector:@selector(poison:) withObject:a afterDelay:0];
    [a release];
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(poison:) object:nil];
    if (drops) exit(25);
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(poison:) object:b];
    if (drops!=1) exit(26);
    [b release];
    [self performSelector:@selector(poison:) withObject:nil afterDelay:3600];
    [self performSelector:@selector(start) withObject:nil afterDelay:0];
    return self;
}
- (void)awakeFromNib { if (phase++) exit(27); }
- (void)applicationWillFinishLaunching:(NSNotification *)note { (void)note; if (phase++!=1) exit(28); }
- (void)applicationDidFinishLaunching:(NSNotification *)note { (void)note; if (phase++!=2) exit(29); }
- (void)start {
    if (phase!=3 || drops!=2 || reentered!=1) exit(30);
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(poison:) object:nil];
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(start) object:nil]; /* no pending match */
    Receiver *r=[Receiver new]; Token *a=[Token new]; expectedArg=a;
    started=ticks();
    [r performSelector:@selector(late:) withObject:a afterDelay:0.15];
    [r performSelector:@selector(early:) withObject:a afterDelay:0.05];
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(late:) object:a];
    [NSObject cancelPreviousPerformRequestsWithTarget:r selector:@selector(late:) object:nil];
    [NSObject cancelPreviousPerformRequestsWithTarget:r selector:@selector(poison:) object:a];
    [r release]; [a release];
    dispatch_async(dispatch_get_main_queue(), ^{ if (phase++!=3 || calls || drops!=2) exit(31); });
}
- (void)finish {
    if (calls!=2 || drops!=4 || phase!=4) exit(32);
    puts("delayed selectors: PASS"); exit(0);
}
@end
int main(int argc,const char **argv) {
    return NSApplicationMain(argc,argv);
}
