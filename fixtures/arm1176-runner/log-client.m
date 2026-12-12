#import <Foundation/NSObjCRuntime.h>
#import <CoreFoundation/CFString.h>

// The fixture links these SDK records in order at 0x6100.
const CFStringRef samples[] = {
    CFSTR("%@ %d %% %@ %d %@"), CFSTR("first"), CFSTR("last"),
    CFSTR("discard %d %f"), CFSTR("after refusal\n")
};

typedef struct { unsigned words[4]; } Literal;

int check(__typeof__(&NSLog) log, const Literal *records, unsigned mode) {
    if (mode == 'F') {
        log((id)&records[3], 42, 1.5);
        return 1;
    }
    if (mode == 'L')
        log((id)&records[4]);
    else
        log((id)&records[0], (id)&records[1], -17, nil, 253, (id)&records[2]);
    return 0;
}
