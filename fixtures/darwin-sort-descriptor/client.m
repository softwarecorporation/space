#import <Foundation/Foundation.h>
#import <AppKit/NSTreeController.h>
#import <AppKit/NSTreeNode.h>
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

static int checkTree(BOOL malformed) {
    NSTreeController *tree = [NSTreeController new];
    NSTreeNode *leaf;
    NSDictionary *file;
    @autoreleasepool {
        tree.childrenKeyPath = @"children";
        if (malformed) {
            tree.content = @[@{@"children": @"not an array"}];
            puts("NSTreeController: invalid children");
            (void)tree.arrangedObjects;
            return 90;
        }
        file = @{@"name": @"a"};
        NSDictionary *other = @{@"name": @"long"};
        NSDictionary *process = @{@"name": @"ps", @"children": @[other, file]};
        NSArray *source = @[other, process];
        tree.content = source;
        tree.sortDescriptors = @[lengthOrder(@"name", 1)];
        NSTreeNode *root = tree.arrangedObjects;
        if (!root || root != tree.arrangedObjects || root.childNodes.count != 2 || tree.content != source) return 10;
        NSTreeNode *first = root.childNodes[0];
        if (![first isKindOfClass:NSTreeNode.class] || first.representedObject != process || first.isLeaf ||
            first.childNodes.count != 2 || first.parentNode != root || source[0] != other) return 11;
        leaf = [first.childNodes[0] retain];
        if (!leaf.isLeaf || leaf.parentNode != first || leaf.representedObject != file) return 12;
        NSMutableArray *descriptors = [NSMutableArray array];
        tree.sortDescriptors = descriptors;
        [descriptors addObject:lengthOrder(@"name", 1)];
        if (tree.sortDescriptors.count) return 16;
        root = tree.arrangedObjects;
        if (root.childNodes[0].representedObject != other || root.childNodes[1].childNodes[0].representedObject != other) return 13;
        tree.content = [NSMutableArray array];
        if ([[tree.arrangedObjects childNodes] count]) return 14;
        [tree release];
    }
    if (leaf.parentNode || leaf.representedObject != file || ![[file objectForKey:@"name"] isEqualToString:@"a"]) return 15;
    [leaf release];
    puts("NSTreeController: sorted levels, original models and detached leaf: PASS");
    return 0;
}

int main(int argc, char **argv) {
    (void)argv;
    if (argc > 1) return checkTree(argc > 2);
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
