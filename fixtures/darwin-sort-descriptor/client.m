#import <Foundation/Foundation.h>
#include <stdio.h>

@interface Entry : NSObject
- (NSComparisonResult)orderAgainst:(id)other;
@end
@implementation Entry
- (NSComparisonResult)orderAgainst:(id)other {
    return self == other ? NSOrderedSame : NSOrderedAscending;
}
@end

// Reuse the stack frame with a different capture before invoking the first block.
__attribute__((noinline))
static NSSortDescriptor *lengthOrder(NSString *key, NSInteger direction) {
    return [NSSortDescriptor sortDescriptorWithKey:key ascending:YES comparator:^NSComparisonResult(id a, id b) {
        NSUInteger left = [a length], right = [b length];
        return direction * ((left > right) - (left < right));
    }];
}

int main(void) {
    NSSortDescriptor *order, *keyed, *reverse;
    @autoreleasepool {
        order = [lengthOrder(nil, 1) retain];
        NSMutableString *key = [NSMutableString string];
        [key appendString:@"self"];
        keyed = [lengthOrder(key, -1) retain];
        [key appendString:@"!"];
        if (keyed.key == key || ![key isEqualToString:@"self!"]) return 1;
    }
    @autoreleasepool {
        if (![keyed.key isEqualToString:@"self"]) return 2;
        [keyed release];
        if (order.key || !order.ascending || !order.comparator) return 3;
        if (order.comparator(@"z", @"aa") != NSOrderedAscending ||
            [order compareObject:@"z" toObject:@"aa"] != NSOrderedAscending ||
            [order compareObject:@"aa" toObject:@"z"] != NSOrderedDescending ||
            [order compareObject:@"x" toObject:@"y"] != NSOrderedSame) return 4;
        reverse = [order.reversedSortDescriptor retain];
        [order release];
    }
    @autoreleasepool {
        if (!reverse || reverse.key || reverse.ascending || !reverse.comparator) return 5;
        if ([reverse compareObject:@"z" toObject:@"aa"] != NSOrderedDescending ||
            [reverse compareObject:@"aa" toObject:@"z"] != NSOrderedAscending ||
            [reverse compareObject:@"x" toObject:@"y"] != NSOrderedSame) return 6;
        [reverse release];
        NSDictionary *shortName = @{@"pname": @"a"}, *longName = @{@"pname": @"xyz"};
        NSSortDescriptor *names = lengthOrder(@"pname", 1);
        if ([names compareObject:shortName toObject:longName] != NSOrderedAscending ||
            [names compareObject:longName toObject:shortName] != NSOrderedDescending) return 7;
        Entry *entry = [Entry new];
        NSSortDescriptor *custom = [[NSSortDescriptor alloc] initWithKey:nil ascending:YES
                                                               selector:@selector(orderAgainst:)];
        if (custom.comparator || [custom compareObject:entry toObject:entry] != NSOrderedSame ||
            [custom compareObject:entry toObject:shortName] != NSOrderedAscending) return 8;
        [custom release];
        [entry release];
    }
    return puts("NSSortDescriptor keys, selectors and comparators: PASS") < 0;
}
