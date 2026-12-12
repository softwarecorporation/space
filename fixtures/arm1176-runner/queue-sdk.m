#import <Foundation/NSAutoreleasePool.h>

/* Private Celestial signatures checked against 1A543a by check-class-owners.py. */
@class NSError;
@interface AVQueue : NSObject
+ (id)avQueue;
- (unsigned)itemCount;
- (id)itemAtIndex:(unsigned)index;
- (unsigned)indexOfItem:(id)item;
- (id)itemAfterItem:(id)item;
- (BOOL)appendItem:(id)item error:(NSError **)error;
- (BOOL)removeItem:(id)item;
- (BOOL)removeItemAtIndex:(unsigned)index;
- (void)removeAllItems;
@end

int observer(Class child, NSAutoreleasePool *pool, const volatile unsigned *dependency, Class *refs) {
    Class cls=refs[2];
    if (*dependency || !cls || ((unsigned *)cls)[5]!=20) return 1;
    AVQueue *q=[[cls alloc] init], *other=[cls avQueue];
    if (!q || !other || q==other || [q class]!=cls || [other class]!=cls || [q itemCount] || [other itemCount]) return 2;
    /* Ordinary guest objects: no AVItem decoder or controller participates. */
    NSObject *a=[[child alloc] init], *b=[[child alloc] init];
    if (!a || !b || a==b || [q itemAtIndex:0] || [q indexOfItem:a]!=NSNotFound || [q itemAfterItem:a]) return 3;
    NSError *error=(NSError *)a;
    if (![q appendItem:a error:&error] || error || [a retainCount]!=2 || [other itemCount]) return 4;
    if ([q appendItem:a error:NULL] || [q itemCount]!=1 || [a retainCount]!=2) return 5;
    if (![q appendItem:b error:NULL] || [q itemCount]!=2 || [b retainCount]!=2) return 6;
    if ([q itemAtIndex:0]!=a || [q itemAtIndex:1]!=b || [q itemAtIndex:2] || [q itemAtIndex:~0u]) return 7;
    if ([q indexOfItem:a]!=0 || [q indexOfItem:b]!=1 || [q itemAfterItem:a]!=b || [q itemAfterItem:b]) return 8;
    if (![other appendItem:a error:NULL] || [a retainCount]!=3 || [other itemCount]!=1) return 9;
    if (![q removeItem:a] || [q removeItem:a] || [q indexOfItem:a]!=NSNotFound || [a retainCount]!=2) return 10;
    if ([q itemCount]!=1 || [q itemAtIndex:0]!=b || [q removeItemAtIndex:1]) return 11;
    if (![q removeItemAtIndex:0] || [q itemCount] || [b retainCount]!=1) return 12;
    if (![q appendItem:a error:NULL] || ![q appendItem:b error:NULL]) return 13;
    [q removeAllItems];
    if ([q itemCount] || [a retainCount]!=2 || [b retainCount]!=1 || [other itemAtIndex:0]!=a) return 14;
    if (![q appendItem:b error:NULL]) return 15;
    [q release];
    if ([b retainCount]!=1 || [a retainCount]!=2) return 16;
    [pool drain];
    if ([a retainCount]!=1) return 17;
    [a release]; [b release];
    return 151;
}
