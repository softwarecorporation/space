#import <Foundation/NSBundle.h>
#import <Foundation/NSCharacterSet.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSKeyedArchiver.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSKeyValueCoding.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSString.h>
#include <unistd.h>
#include <sys/wait.h>
@interface FilesProbe : NSObject
- (BOOL)gameDataExists;
- (NSString *)pathToDataFile;
@end
static int eq(const char *a,const char *b) { if(!a || !b) return 0; while (*a && *a==*b) { ++a; ++b; } return *a==*b; }
int observer(unsigned mode) {
    Class *r=(Class *)0x8028; volatile unsigned *deps=(volatile unsigned *)0x6004;
    for(unsigned i=0;i<8;++i) if(deps[i] || !r[2+i]) return 1;
    NSAutoreleasePool *pool=[[r[0] alloc] init]; FilesProbe *probe=[[r[1] alloc] init];
    NSString *puzzles=(id)0x61f0,*board=(id)0x6200,*game=(id)0x6210;
    NSBundle *bundle=[r[2] mainBundle]; NSFileManager *fm=[r[3] defaultManager];
    if (!pool || !probe || !fm || !bundle || bundle!=[r[2] mainBundle] || fm!=[r[3] defaultManager]) return 2;
    if (mode=='A') { [r[6] archiveRootObject:probe toFile:[probe pathToDataFile]]; return 3; }
    if (mode=='U') { [r[4] unarchiveObjectWithFile:[probe pathToDataFile]]; return 4; }
    int result=0;
    if (mode=='T') {
        NSCharacterSet *digits=[r[9] decimalDigitCharacterSet], *punct=[r[9] punctuationCharacterSet];
        if (![digits characterIsMember:'0'] || ![digits characterIsMember:'9'] ||
            [digits characterIsMember:'/'] || [digits characterIsMember:':'] || [digits characterIsMember:'e']) return 28;
        if (![punct characterIsMember:'!'] || ![punct characterIsMember:'_'] || ![punct characterIsMember:'-'] ||
            [punct characterIsMember:'$'] || [punct characterIsMember:'+'] || [punct characterIsMember:'2']) return 29;
        NSString *moves=[r[7] stringWithCString:"Ne4+!?5" encoding:NSASCIIStringEncoding];
        NSRange range=[moves rangeOfCharacterFromSet:digits];
        if (range.location!=2 || range.length!=1) return 30;
        range=[moves rangeOfCharacterFromSet:punct];
        if (range.location!=4 || range.length!=1) return 31;
        range=[board rangeOfCharacterFromSet:digits];
        if (range.location!=NSNotFound || range.length) return 32;
        NSString *empty=[r[7] stringWithCString:"" encoding:NSASCIIStringEncoding];
        range=[empty rangeOfCharacterFromSet:punct];
        if (!empty || range.location!=NSNotFound || range.length) return 33;
        NSString *unicode=[r[7] stringWithCString:"\U0001f600\U0001d7d9\u2014" encoding:NSUTF8StringEncoding];
        range=[unicode rangeOfCharacterFromSet:digits];
        if (![digits longCharacterIsMember:0x1d7d9] || range.location!=2 || range.length!=2) return 34;
        range=[unicode rangeOfCharacterFromSet:punct];
        if (range.location!=4 || range.length!=1) return 35;
        [probe release]; [pool drain]; return 141;
    }
    if (mode=='C') {
        NSMutableString *line=[r[8] stringWithCapacity:32];
        [line appendString:board];
        pid_t pid=(*(__typeof__(&fork) *)0x6024)();
        if (pid<0) return 23;
        if (!pid) {
            [line appendString:game];
            if (!eq([line UTF8String],"boardgame.dat")) return 24;
            [pool drain];
            (*(__typeof__(&_exit) *)0x6000)(31);
        }
        int status;
        if ((*(__typeof__(&wait) *)0x6028)(&status)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=31) return 25;
        if (!eq([line UTF8String],"board") || [line retainCount]!=1) return 26;
        [line appendString:board];
        if (!eq([line UTF8String],"boardboard")) return 27;
        [probe release]; [pool drain]; return 140;
    }
    if (mode=='L') {
        char bytes[255];
        for (unsigned i=0;i<254;++i) bytes[i]='A'+(i&15);
        bytes[254]=0;
        NSString *longLine=[r[7] stringWithCString:bytes encoding:NSASCIIStringEncoding];
        if ([longLine length]!=254 || [longLine characterAtIndex:253]!='N' || !eq([longLine UTF8String],bytes)) return 19;
        [probe release]; [pool drain]; return 139;
    }
    if (mode=='S') {
        NSStringEncoding enc=[r[7] defaultCStringEncoding];
        if (enc!=NSUTF8StringEncoding || enc!=4) return 16;
        static const char lineBytes[]="\xc3\xa9\xf0\x9f\x98\x80\n";
        NSString *line=[[r[7] stringWithCString:lineBytes encoding:enc] retain];
        if ([line length]!=4 || [line characterAtIndex:0]!=0xe9 || [line characterAtIndex:1]!=0xd83d ||
            [line characterAtIndex:2]!=0xde00 || [line characterAtIndex:3]!='\n' || !eq([line UTF8String],lineBytes)) return 17;
        if ([r[7] stringWithCString:"\xc3\x28" encoding:enc]!=nil) return 18;
        NSString *prefix=[r[7] stringWithCString:"123\n" encoding:NSASCIIStringEncoding];
        NSMutableString *text=[[r[8] stringWithCapacity:255] retain];
        // The fragile ObjC1 class record starts with isa and superclass.
        if ([text class]!=r[8] || ((Class *)r[8])[1]!=r[7] || [text length]) return 20;
        [text appendString:prefix]; [text appendString:line];
        if ([text length]!=8 || [text characterAtIndex:4]!=0xe9 ||
            !eq([text UTF8String],"123\n\xc3\xa9\xf0\x9f\x98\x80\n")) return 21;
        [text setString:prefix];
        [pool drain];
        if ([line retainCount]!=1 || [text retainCount]!=1 || !eq([line UTF8String],lineBytes) ||
            [text length]!=4 || !eq([text UTF8String],"123\n")) return 22;
        [text release]; [line release]; [probe release]; return 138;
    }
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
