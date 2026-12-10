#import <Foundation/NSBundle.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSKeyedArchiver.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSKeyValueCoding.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
@interface FilesProbe : NSObject
- (BOOL)gameDataExists;
- (NSString *)pathToDataFile;
@end
static int eq(const char *a,const char *b) { if(!a || !b) return 0; while (*a && *a==*b) { ++a; ++b; } return *a==*b; }
int observer(unsigned mode) {
    Class *r=(Class *)0x8028; volatile unsigned *deps=(volatile unsigned *)0x6004;
    for(unsigned i=0;i<5;++i) if(deps[i] || !r[2+i]) return 1;
    NSAutoreleasePool *pool=[[r[0] alloc] init]; FilesProbe *probe=[[r[1] alloc] init];
    NSString *puzzles=(id)0x61f0,*board=(id)0x6200,*game=(id)0x6210;
    NSBundle *bundle=[r[2] mainBundle]; NSFileManager *fm=[r[3] defaultManager];
    if (!pool || !probe || !fm || !bundle || bundle!=[r[2] mainBundle] || fm!=[r[3] defaultManager]) return 2;
    if (mode=='A') { [r[6] archiveRootObject:probe toFile:[probe pathToDataFile]]; return 3; }
    if (mode=='U') { [r[4] unarchiveObjectWithFile:[probe pathToDataFile]]; return 4; }
    int result=0;
    if (mode=='K') {
        NSMutableDictionary *d=[[r[5] dictionary] retain];
        NSString *key=[bundle bundlePath];
        [d setValue:probe forKey:key];
        if ([key retainCount]!=1) return 14;
        [pool drain]; pool=[[r[0] alloc] init];
        if ([d valueForKey:[bundle bundlePath]]!=probe) return 15;
        [d release]; [probe release]; [pool drain]; return 136;
    }
    if (mode=='D') {
        NSMutableDictionary *d=[[r[5] dictionary] retain];
        [d setValue:probe forKey:board];
        if ([d count]!=1 || [d valueForKey:board]!=probe || [probe retainCount]!=2 || [d objectForKey:game]) return 5;
        [d setValue:fm forKey:board];
        if ([probe retainCount]!=1 || [d objectForKey:board]!=fm || [fm retainCount]!=2) return 6;
        [d setValue:nil forKey:board]; if ([d count] || [fm retainCount]!=1) return 7;
        [d setValue:probe forKey:game]; [pool drain]; [d release];
        if ([probe retainCount]!=1) return 8;
        [probe release]; return 132;
    }
    if (mode=='P' || mode=='M') {
        if ([probe gameDataExists]!=(mode=='P')) return 9;
        NSString *path=[probe pathToDataFile];
        if (!eq([path UTF8String],"/Applications/Files.app/game.dat")) return 9;
        result=mode=='P' ? 130 : 131;
    } else if (mode=='E' || mode=='R' || mode=='F') {
        NSString *root=[bundle bundlePath], *dir=[root stringByAppendingPathComponent:puzzles];
        NSDirectoryEnumerator *e=[fm enumeratorAtPath:dir];
        if (!e) return 10;
        NSString *one=[e nextObject];
        if(mode=='F') {
            if (![fm fileExistsAtPath:dir] || [fm fileExistsAtPath:board] ||
                ![fm fileExistsAtPath:[dir stringByAppendingPathComponent:one]]) return 11;
            result=135;
        } else {
            NSString *two=[e nextObject];
            if (!eq([one cStringUsingEncoding:NSASCIIStringEncoding],mode=='E'?"puzzle.txt":"puzzle1.txt") ||
                !eq([two UTF8String],mode=='E'?"puzzle1.txt":"puzzle.txt") || [e nextObject] || [e nextObject]) return 11;
            result=133;
        }
    } else if(mode=='X') {
        NSString *path=[bundle pathForResource:board ofType:board];
        if (!eq([path UTF8String],"/Applications/Files.app/board.board")) return 12;
        result=137;
    } else if(mode=='B' || mode=='N') {
        NSString *path=[bundle pathForResource:board ofType:nil];
        if ((mode=='B')!=!!path || (path && !eq([path UTF8String],"/Applications/Files.app/board")) ||
            [bundle pathForResource:game ofType:board]) return 12;
        result=134;
    } else return 13;
    [probe release]; [pool drain]; return result;
}
