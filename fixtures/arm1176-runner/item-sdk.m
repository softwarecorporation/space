#import <Foundation/NSBundle.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>

@interface AVItem : NSObject
+ (id)avItem;
+ (id)avItemWithPath:(NSString *)path error:(NSError **)error;
- (id)initWithError:(NSError **)error;
- (id)initWithPath:(NSString *)path error:(NSError **)error;
- (BOOL)setPath:(NSString *)path error:(NSError **)error;
- (NSString *)path;
- (void)setVolume:(float)volume;
- (float)volume;
@end
@interface AVQueue : NSObject
- (BOOL)appendItem:(id)item error:(NSError **)error;
- (id)itemAtIndex:(unsigned)index;
@end

int observer(Class child, NSAutoreleasePool *pool, const volatile unsigned *dependency, Class *refs, unsigned mode) {
    Class cls=refs[2];
    if (*dependency || !cls || ((unsigned *)cls)[5]!=8) return 1;
    NSError *error=(NSError *)pool;
    if (mode==2) {
        NSString *one=[refs[4] stringWithCString:"a.wav" encoding:NSASCIIStringEncoding];
        NSString *two=[refs[4] stringWithCString:"ab.wav" encoding:NSASCIIStringEncoding];
        AVItem *empty=[cls avItem], *copy=[cls avItemWithPath:one error:NULL];
        if (!empty || [empty path] || [empty volume]!=1.0f || ![copy path]) return 7;
        NSString *old=[[copy path] retain];
        if (![copy setPath:two error:&error] || error || [[copy path] length]!=[two length]) return 8;
        if ([old length]!=[one length]) return 9;
        [pool drain];
        if ([old retainCount]!=1) return 10;
        [old release];
        return 153;
    }
    NSAutoreleasePool *inner=[[refs[0] alloc] init];
    NSBundle *bundle=[refs[3] mainBundle];
    NSString *wav=[refs[4] stringWithCString:"wav" encoding:NSASCIIStringEncoding];
    NSString *move=[bundle pathForResource:[refs[4] stringWithCString:"move" encoding:NSASCIIStringEncoding] ofType:wav];
    NSString *select=[bundle pathForResource:[refs[4] stringWithCString:"select" encoding:NSASCIIStringEncoding] ofType:wav];
    if (!move || !select) return 2;
    AVItem *a=[[cls alloc] initWithPath:move error:&error];
    if (!a || error || [a class]!=cls || [a volume]!=1.0f) return 3;
    AVItem *b=[[cls alloc] initWithPath:select error:&error];
    if (!b || error || a==b || [a path]==move || [b path]==select) return 4;
    [b setVolume:mode ? 1.5f : 0.1f];
    if ([b volume]!=0.1f || [a volume]!=1.0f) return 5;
    AVQueue *q=[[refs[5] alloc] init];
    if (![q appendItem:a error:&error] || error || [a retainCount]!=2) return 6;
    [a release];
    unsigned length=[move length];
    [inner drain];
    if ([q itemAtIndex:0]!=a || [a retainCount]!=1) return 9;
    NSString *first=[[a path] retain], *second=[b path];
    if ([first length]!=length || [second length]!=length+2 || [b volume]!=0.1f) return 10;
    [q release]; [b release];
    if ([first retainCount]!=2 || [second retainCount]!=1) return 11;
    AVItem *fresh=[[cls alloc] initWithError:&error];
    if (!fresh || error || [fresh path] || [fresh volume]!=1.0f) return 12;
    [fresh release]; [pool drain];
    if ([first retainCount]!=1) return 13;
    [first release];
    return 152;
}
