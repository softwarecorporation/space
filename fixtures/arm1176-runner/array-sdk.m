#import <Foundation/NSArray.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSEnumerator.h>

extern NSArray *original_pair(Class,SEL), *original_one(Class,SEL);

int observer(Class child,NSAutoreleasePool *pool,const volatile unsigned *deps,Class *refs,unsigned mode) {
    Class array=refs[2], mutable=refs[3];
    if (deps[0] || deps[1] || !array || !mutable || array==mutable || ((Class *)mutable)[1]!=array) return 1;
    id yes=(id)0x6150, no=(id)0x6160, ok=(id)0x6180;
    if (mode==0) {
        NSArray *pair=original_pair(array,@selector(arrayWithObjects:));
        NSArray *one=original_one(array,@selector(arrayWithObjects:));
        if ([pair count]!=2 || [one count]!=1 || [pair objectAtIndex:0]!=yes || [pair objectAtIndex:1]!=no ||
            [one objectAtIndex:0]!=ok || [pair class]!=array || [one class]!=array) return 2;
        NSEnumerator *first=[[pair objectEnumerator] retain], *second=[pair objectEnumerator];
        if ([first nextObject]!=yes || [second nextObject]!=yes || [pair lastObject]!=no) return 14;
        [pool drain];
        if ([first nextObject]!=no || [first nextObject] || [first nextObject]) return 15;
        [first release];
        return 121;
    }
    NSMutableArray *a=[[mutable alloc] init];
    if (!a || [a class]!=mutable || [a count] || [a lastObject]) return 3;
    if (mode==2) { [a addObject:(id)deps[0]]; return 4; } // bound absolute zero
    if (mode==3) { [a addObject:ok]; [a objectAtIndex:1]; return 5; }
    if (mode==4) { [(NSMutableArray *)[[array alloc] init] addObject:yes]; return 6; }
    if (mode==5) {
        for (unsigned i=0;i<12;++i) if (![[mutable alloc] initWithCapacity:128]) return 7;
        for (unsigned i=0;i<63;++i) [a addObject:no];
        return 7;
    }
    if (mode==6) {
        // Fill 80 positions in one variadic send; append through the SDK.
#define TEN yes,no,yes,no,yes,no,yes,no,yes,no
        NSMutableArray *board=[mutable arrayWithObjects:TEN,TEN,TEN,TEN,TEN,TEN,TEN,TEN,nil];
        [board addObject:ok];
        return [board count]==81 && [board objectAtIndex:79]==no && [board objectAtIndex:80]==ok ? 123 : 8;
    }
    if (mode==7) {
        for (unsigned i=0;i<81;++i) [a addObject:i==80 ? ok : (i&1 ? no : yes)];
        return [a count]==81 && [a objectAtIndex:80]==ok ? 124 : 13;
    }
    if (mode==8) for (;;) __asm__ volatile("nop");
    NSObject *item=[[child alloc] init];
    [a addObject:item]; [a addObject:item];
    NSArray *copy=[[array alloc] initWithArray:a];
    [a addObject:no];
    if ([copy count]!=2 || [a count]!=3 || [a objectAtIndex:2]!=no || [copy objectAtIndex:1]!=item ||
        [item retainCount]!=5) return 9;
    // Keep four more arrays live alongside a and copy through clear and reuse.
    for (unsigned i=0;i<4;++i) {
        NSArray *extra=[array arrayWithObjects:ok,nil];
        if ([extra lastObject]!=ok) return 18;
    }
    [a removeAllObjects]; [a removeAllObjects];
    if ([a count] || [a lastObject] || [item retainCount]!=3 || [copy lastObject]!=item) return 16;
    [a addObject:item];
    if ([a lastObject]!=item || [item retainCount]!=4) return 17;
    [a release]; [copy release];
    if ([item retainCount]!=1) return 10;
    NSArray *temp=[array arrayWithObjects:item,no,item,nil];
    if ([temp count]!=3 || [temp objectAtIndex:2]!=item || [item retainCount]!=3) return 11;
    [pool drain];
    if ([item retainCount]!=1) return 12;
    [item release];
    return 122;
}
