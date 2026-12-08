#import <Foundation/NSDictionary.h>
#import <Foundation/NSThread.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface ReaderKey : NSObject <NSCopying>
@end
@interface Payload : NSObject
@end
static NSDictionary *dict;
static ReaderKey *stored, *query;
static Payload *payload;
static int destroyed, mutate;
#if WORKER
static atomic_int entered, done;
static NSThread *mainThread;
#endif

@implementation ReaderKey
- (NSUInteger)hash { return 17; }
- (id)copyWithZone:(NSZone *)zone { (void)zone; return [self retain]; }
- (BOOL)isEqual:(id)other {
    if (self == other) return YES;
    if (!((self == stored && other == query) || (self == query && other == stored))) return NO;
    if (mutate) {
        puts("Foundation: nested mutation");
        [(NSMutableDictionary *)dict removeObjectForKey:stored];
        exit(68); // Must not mutate the pair array during the outer lookup.
    }
    // This lookup uses the identical key. A read may re-enter another read
    // through guest equality; refusing it or waiting for it would be wrong.
    if ([dict objectForKey:stored] != payload) exit(3);
#if WORKER
    atomic_fetch_add(&entered, 1);
    while (atomic_load(&entered) < 2) {}
#endif
    return YES;
}
@end
@implementation Payload
- (void)dealloc { ++destroyed; [super dealloc]; }
@end

int main(int argc, char **argv) {
    if (argc > 1) {
        if (WORKER || argc != 2 || strcmp(argv[1], "mutate")) return 64;
        mutate = 1;
    }
    stored = [ReaderKey new];
    query = [ReaderKey new];
    payload = [Payload new];
    id values[] = {payload}, keys[] = {stored};
    dict = [(mutate ? [NSMutableDictionary alloc] : [NSDictionary alloc]) initWithObjects:values forKeys:keys count:1];
    if (!dict || !stored || !query || !payload) return 1;
    [payload release];
    [stored release];
#if WORKER
    mainThread = [NSThread currentThread];
    if (!mainThread || ![mainThread isMainThread]) return 2;
    [dict retain]; // A separate owner until the worker finishes its lookup.
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSThread *thread = [NSThread currentThread];
        if (!thread || thread == mainThread || [thread isMainThread] || [NSThread mainThread] != mainThread) exit(2);
        if ([dict objectForKey:query] != payload) exit(4);
        [dict release];
        atomic_store(&done, 1);
    });
#endif
    if ([dict objectForKey:query] != payload) return 4;
    [dict release];
#if WORKER
    while (!atomic_load(&done)) {}
#endif
    if (destroyed != 1) return 5;
    [query release];
    return puts(WORKER ? "Foundation concurrent readers: PASS" : "Foundation reentrant reader: PASS") < 0 ? 6 : 0;
}
