#import <Foundation/FoundationErrors.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSBundle.h>
#import <Foundation/NSCharacterSet.h>
#import <Foundation/NSData.h>
#import <Foundation/NSError.h>
#import <Foundation/NSFileHandle.h>
#import <Foundation/NSFileManager.h>
#import <Foundation/NSKeyedArchiver.h>
#import <Foundation/NSDictionary.h>
#import <Foundation/NSKeyValueCoding.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSObjCRuntime.h>
#import <Foundation/NSProcessInfo.h>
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
    for(unsigned i=0;i<10;++i) if(deps[i] || !r[2+i]) return 1;
    NSAutoreleasePool *pool=[[r[0] alloc] init]; FilesProbe *probe=[[r[1] alloc] init];
    NSString *puzzles=(id)0x61f0,*board=(id)0x6200,*game=(id)0x6210;
    NSBundle *bundle=[r[2] mainBundle]; NSFileManager *fm=[r[3] defaultManager];
    if (!pool || !probe || !fm || !bundle || bundle!=[r[2] mainBundle] || fm!=[r[3] defaultManager]) return 2;
    if (mode=='A') { [r[6] archiveRootObject:probe toFile:[probe pathToDataFile]]; return 3; }
    if (mode=='U') { [r[4] unarchiveObjectWithFile:[probe pathToDataFile]]; return 4; }
    int result=0;
    if (mode=='G' || mode=='J') {
        if (deps[14] || !r[12]) return 54;
        NSProcessInfo *info=[r[12] processInfo];
        if ([info class]!=r[12] || info!=[r[12] processInfo]) return 55;
        NSArray *args=[info arguments];
        if ([args count]!=(mode=='G' ? 4 : 2) || args!=[info arguments]) return 56;
        [args retain];
        if ([args retainCount]!=2) return 57;
        [args release];
        // Only the process owns the array, and only the array owns its strings.
        [pool drain];
        if (info!=[r[12] processInfo] || [info retainCount]!=1 || args!=[info arguments] ||
            [args retainCount]!=1) return 58;
        for (unsigned i=0;i<[args count];++i) {
            NSString *arg=[args objectAtIndex:i];
            if ([arg class]!=r[7] || [arg retainCount]!=1) return 59;
        }
        if (!eq([[args objectAtIndex:0] UTF8String],"files") ||
            !eq([[args objectAtIndex:1] UTF8String],mode=='G' ? "Go" : "Jump")) return 60;
        if (mode=='G' && (!eq([[args objectAtIndex:2] UTF8String],"alpha") ||
                          !eq([[args lastObject] UTF8String],"beta"))) return 61;
        [probe release]; return mode=='G' ? 148 : 149;
    }
    if (mode=='s') {
        NSString *path=[r[7] stringWithCString:"/tmp/note" encoding:NSASCIIStringEncoding];
        NSString *bad=[r[7] stringWithCString:"/tmp/../note" encoding:NSASCIIStringEncoding];
        NSString *text=[r[7] stringWithCString:"café" encoding:NSUTF8StringEncoding];
        NSError *readError=nil, *writeError=nil;
        if (!path || !bad || !text || [r[7] stringWithContentsOfFile:path encoding:30 error:&readError]) return 66;
        if (![text writeToFile:path atomically:NO encoding:30 error:NULL] ||
            [text writeToFile:path atomically:NO encoding:1 error:NULL] ||
            [text writeToFile:path atomically:YES encoding:4 error:NULL] ||
            [text writeToFile:bad atomically:NO encoding:4 error:NULL] ||
            [text writeToFile:[[bundle bundlePath] stringByAppendingPathComponent:board] atomically:NO encoding:4 error:&writeError]) return 67;
        if (!readError || [readError code]!=NSFileReadUnknownError ||
            !eq([[readError domain] UTF8String],"NSCocoaErrorDomain")) return 70;
        if (!writeError || writeError==readError || [writeError code]!=NSFileWriteUnknownError ||
            !eq([[writeError domain] UTF8String],"NSCocoaErrorDomain")) return 71;
        if (!eq([[r[7] stringWithContentsOfFile:path encoding:30 error:NULL] UTF8String],"café") ||
            [r[7] stringWithContentsOfFile:path encoding:4 error:NULL]) return 68;
        NSString *shorter=[r[7] stringWithCString:"ok" encoding:NSASCIIStringEncoding];
        if (![text writeToFile:path atomically:NO encoding:4 error:NULL] ||
            ![shorter writeToFile:path atomically:NO encoding:1 error:NULL] ||
            !eq([[r[7] stringWithContentsOfFile:path encoding:4 error:NULL] UTF8String],"ok")) return 69;
        [probe release]; [pool drain]; return 151;
    }
    if (mode=='u' || mode=='m' || mode=='n' || mode=='r' || mode=='w' || mode=='d') {
        NSString *name=mode=='d' ? [r[7] stringWithCString:"missing.txt" encoding:NSASCIIStringEncoding] : board;
        NSString *path=[[bundle bundlePath] stringByAppendingPathComponent:name];
        if (!path) return 62;
        NSStringEncoding enc=(mode=='m' || mode=='r') ? NSMacOSRomanStringEncoding :
                             mode=='w' ? NSASCIIStringEncoding : NSUTF8StringEncoding;
        NSMutableString *text=[r[8] stringWithContentsOfFile:path encoding:enc error:NULL];
        if (mode=='u' || mode=='m') {
            if ([text class]!=r[8] || [text length]!=4 || !eq([text UTF8String],"café")) return 63;
            [text appendString:board];
            if (!eq([text UTF8String],"caféboard")) return 64;
        } else if (text) return 65;
        [probe release]; [pool drain]; return 150;
    }
    if (mode=='Q') {
        NSString *name=NSStringFromSelector(@selector(setValue:forKey:));
        if ([name class]!=r[7] || [name length]!=sizeof("setValue:forKey:")-1 || [name retainCount]!=1) return 51;
        [name retain];
        NSString *other=NSStringFromSelector(@selector(UTF8String));
        if (!eq([other UTF8String],"UTF8String") || [name retainCount]!=2) return 52;
        [pool drain];
        if ([name retainCount]!=1 || !eq([name UTF8String],"setValue:forKey:")) return 53;
        [name release]; [probe release]; return 147;
    }
    if (mode=='p' || mode=='e' || mode=='i' || mode=='t' || mode=='a' || mode=='b') {
        NSString *name=[r[7] stringWithCString:"prefs.plist" encoding:NSASCIIStringEncoding];
        NSString *path=[[bundle bundlePath] stringByAppendingPathComponent:name];
        NSString *key=[r[7] stringWithCString:"recents" encoding:NSASCIIStringEncoding];
        if (!path || !key || !r[14] || deps[16]) return 72;
        if (mode=='t') {
            // Leave every large backing live until process teardown.
            for (unsigned i=0;i<12;++i)
                if (![[r[13] alloc] initWithCapacity:128]) return 83;
            NSDictionary *prefs=[r[14] dictionaryWithContentsOfFile:path];
            NSArray *recent=[prefs objectForKey:key];
            return [recent count]==2 && eq([[recent lastObject] UTF8String],"/tmp/b") ? 152 : 76;
        }
        if (mode=='a') {
            NSDictionary *source=[r[14] dictionaryWithContentsOfFile:path];
            NSDictionary *empty=[r[14] dictionary];
            NSString *scratch=[r[7] stringWithCString:"/tmp/prefs.plist" encoding:NSASCIIStringEncoding];
            if (!source || !empty || !scratch || [source writeToFile:path atomically:NO]) return 84;
            if (![source writeToFile:scratch atomically:NO]) return 85;
            // The following activation reads the original arrays after a refused replacement.
            if ([empty writeToFile:scratch atomically:YES]) return 86;
            [pool drain]; [probe release]; return 0;
        }
        if (mode=='b') path=[r[7] stringWithCString:"/tmp/prefs.plist" encoding:NSASCIIStringEncoding];
        NSDictionary *prefs=[[r[14] dictionaryWithContentsOfFile:path] retain];
        [key retain]; [pool drain];
        if (mode=='i') {
            if (prefs) return 73;
        } else {
            if ([prefs class]!=r[14] || [prefs retainCount]!=1 || [prefs objectForKey:game]) return 74;
            NSArray *recent=[prefs objectForKey:key];
            if (mode=='e') {
                if ([prefs count] || recent) return 75;
            } else {
                NSArray *empty=[prefs valueForKey:board];
                if ([prefs count]!=2 || !empty || [empty count] || [recent count]!=2 ||
                    [recent retainCount]!=1 || !eq([[recent objectAtIndex:0] UTF8String],"/tmp/a") ||
                    !eq([[recent lastObject] UTF8String],"/tmp/b")) return 76;
            }
        }
        [key release]; [prefs release]; [probe release]; return 152;
    }
    if (mode=='c') {
        NSMutableArray *stores[12];
        if (!r[13] || deps[15] || [[r[13] alloc] initWithCapacity:129]) return 77;
        for (unsigned i=0;i<12;++i) {
            stores[i]=[[r[13] alloc] initWithCapacity:i ? 63 : 128];
            if (!stores[i] || [stores[i] count]) return 78;
        }
        NSMutableArray *lazy=[[r[13] alloc] initWithCapacity:0];
        if (!lazy || [[r[13] alloc] initWithCapacity:63]) return 79;
        [stores[0] addObject:probe];
        if ([stores[0] lastObject]!=probe || [probe retainCount]!=2) return 80;
        [lazy addObject:probe];
        for (unsigned i=0;i<12;++i) [stores[i] release];
        if ([probe retainCount]!=2 || [lazy lastObject]!=probe) return 81;
        NSMutableArray *reuse=[[r[13] alloc] initWithCapacity:128];
        if (!reuse || [reuse count]) return 82;
        [reuse release];
        [lazy release];
        if ([probe retainCount]!=1) return 81;
        [probe release]; [pool drain]; return 153;
    }
    if (mode=='W' || mode=='Z') {
        NSString *name=[r[7] stringWithCString:"moves.plist" encoding:NSASCIIStringEncoding];
        NSString *path=[[bundle bundlePath] stringByAppendingPathComponent:name];
        Class array=[[name componentsSeparatedByString:board] class];
        NSArray *moves=[array arrayWithContentsOfFile:path];
        if (mode=='W') {
            if ([moves count]!=2 || !eq([[moves objectAtIndex:0] UTF8String],"e4") ||
                !eq([[moves lastObject] UTF8String],"Nf6")) return 49;
        } else if (moves) return 50;
        [probe release]; [pool drain]; return 146;
    }
    if (mode=='V') {
        NSString *sep=[r[7] stringWithCString:"éé" encoding:NSUTF8StringEncoding];
        // Five leading characters yield two non-overlapping matches and one remainder.
        NSString *line=[r[7] stringWithCString:"éééééboardéé" encoding:NSUTF8StringEncoding];
        NSArray *parts=[line componentsSeparatedByString:sep];
        if ([parts count]!=4 || !eq([[parts objectAtIndex:0] UTF8String],"") ||
            !eq([[parts objectAtIndex:1] UTF8String],"") || !eq([[parts objectAtIndex:2] UTF8String],"éboard") ||
            !eq([[parts lastObject] UTF8String],"")) return 46;
        NSMutableString *text=[r[8] stringWithCapacity:32];
        [text appendString:board]; [text appendString:sep]; [text appendString:game];
        NSString *empty=[r[7] stringWithCString:"" encoding:NSUTF8StringEncoding];
        NSArray *split=[[text componentsSeparatedByString:sep] retain];
        NSArray *whole=[[text componentsSeparatedByString:empty] retain];
        [text setString:empty]; [pool drain];
        if ([split count]!=2 || !eq([[split objectAtIndex:0] UTF8String],"board") ||
            !eq([[split lastObject] UTF8String],"game.dat")) return 47;
        if ([whole count]!=1 || !eq([[whole lastObject] UTF8String],"boardéégame.dat")) return 48;
        [whole release]; [split release]; [probe release]; return 145;
    }
    if (mode=='Y') {
        unsigned char src[257], dst[4]={0,1,0,42};
        src[0]=9; src[1]=0; src[2]=255; src[3]=7;
        NSData *data=[[r[10] dataWithBytes:src length:4] retain], *empty=[r[10] data];
        src[0]=0; src[2]=0;
        if (!empty || [empty length] || [data length]!=4 || [r[10] dataWithBytes:src length:257]) return 36;
        [pool drain];
        const unsigned char *bytes=[data bytes];
        if (!bytes || bytes[0]!=9 || bytes[1] || bytes[2]!=255 || bytes[3]!=7) return 37;
        [data getBytes:dst length:3];
        if (dst[0]!=9 || dst[1] || dst[2]!=255 || dst[3]!=42) return 38;
        [data release]; [probe release]; return 142;
    }
    if (mode=='H' || mode=='I') {
        NSString *path=[[bundle bundlePath] stringByAppendingPathComponent:board];
        if (!eq([path UTF8String],"/Applications/Files.app/board")) return 39;
        NSFileHandle *file=[r[11] fileHandleForReadingAtPath:path];
        if (mode=='I') {
            if (file) return 40;
            [probe release]; [pool drain]; return 143;
        }
        NSData *head=[file readDataOfLength:2], *zero=[file readDataOfLength:0];
        NSData *tail=[file readDataOfLength:16], *eof=[file readDataOfLength:1];
        if (!zero || [zero length] || !eof || [eof length]) return 41;
        const unsigned char *a=[head bytes], *b=[tail bytes];
        if ([head length]!=2 || !a || a[0]!=1 || a[1] || [tail length]!=3 || !b ||
            b[0]!=255 || b[1]!=3 || b[2]!=4) return 42;
        // Fill both stream slots. Explicit close frees one before pool drainage.
        if (![r[11] fileHandleForReadingAtPath:path]) return 43;
        [file closeFile];
        if (![r[11] fileHandleForReadingAtPath:path]) return 44;
        [path retain]; [pool drain]; pool=[[r[0] alloc] init];
        // Neither remaining handle was closed explicitly. Both slots must be reusable.
        file=[r[11] fileHandleForReadingAtPath:path];
        if (![r[11] fileHandleForReadingAtPath:path] || [[file readDataOfLength:1] length]!=1) return 45;
        [path release]; [probe release]; [pool drain]; return 144;
    }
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
        pid_t pid=(*(__typeof__(&fork) *)0x602c)();
        if (pid<0) return 23;
        if (!pid) {
            [line appendString:game];
            if (!eq([line UTF8String],"boardgame.dat")) return 24;
            [pool drain];
            (*(__typeof__(&_exit) *)0x6000)(31);
        }
        int status;
        if ((*(__typeof__(&wait) *)0x6030)(&status)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=31) return 25;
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
        NSString *copy=[[r[7] alloc] initWithString:line];
        NSString *joined=[prefix stringByAppendingString:[copy substringToIndex:3]];
        [copy release];
        if ([joined length]!=7 || !eq([joined UTF8String],"123\n\xc3\xa9\xf0\x9f\x98\x80") ||
            [prefix length]!=4 || [[line substringToIndex:0] length]) return 23;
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
    if (mode=='D' || mode=='o' || mode=='x') {
        NSMutableDictionary *d=[[r[5] dictionary] retain];
        if (mode=='D') [d setValue:probe forKey:board];
        else [d setObject:probe forKey:board];
        if ([d count]!=1 || [d valueForKey:board]!=probe || [probe retainCount]!=2 || [d objectForKey:game]) return 5;
        if (mode=='D') [d setValue:fm forKey:board];
        else [d setObject:mode=='x' ? nil : fm forKey:board];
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
            NSString *existing=[dir stringByAppendingPathComponent:one];
            NSString *missing=[dir stringByAppendingPathComponent:puzzles];
            if ([fm createFileAtPath:existing contents:0 attributes:0] ||
                [fm createFileAtPath:missing contents:0 attributes:0] || [fm fileExistsAtPath:missing]) return 11;
            if (![fm fileExistsAtPath:dir] || [fm fileExistsAtPath:board] ||
                ![fm fileExistsAtPath:existing]) return 11;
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
