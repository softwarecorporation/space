#import <AppKit/NSPasteboard.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static NSString *const textType = @"public.utf8-plain-text";
static NSString *const pathsType = @"NSFilenamesPboardType";

static int empty(NSPasteboard *board) {
    return !board.types.count && ![board stringForType:textType] && ![board propertyListForType:pathsType];
}

static int pair(NSArray *items, NSString *first, NSString *second) {
    return items.count == 2 && [[items objectAtIndex:0] isEqualToString:first] &&
        [[items objectAtIndex:1] isEqualToString:second];
}

int main(void) {
    @autoreleasepool {
        NSPasteboard *board = [NSPasteboard generalPasteboard];
        if (!board || board != [NSPasteboard generalPasteboard] || !empty(board)) return 1;
        NSInteger count = board.changeCount;
        if ([board clearContents] != count + 1 || board.changeCount != count + 1) return 2;
        @autoreleasepool {
            NSMutableArray *types = [NSMutableArray array];
            [types addObject:textType];
            [types addObject:pathsType];
            if ([board declareTypes:types owner:nil] != count + 2 || board.changeCount != count + 2) return 3;
            [types addObject:@"unknown"];
            if (types.count != 3 || !pair(board.types, textType, pathsType)) return 4;

            NSMutableString *text = [NSMutableString string];
            [text appendString:@"hello"];
            if (![board setString:text forType:textType]) return 5;
            NSMutableArray *paths = [NSMutableArray array];
            NSMutableString *path = [NSMutableString string];
            [path appendString:@"/one"];
            [paths addObject:path];
            [paths addObject:[NSString stringWithUTF8String:"/two"]];
            if (![board setPropertyList:paths forType:pathsType]) return 6;
            [text appendString:@"!"];
            [path appendString:@"!"];
            [paths addObject:@"/three"];
            if (text.length != 6 || path.length != 5 || paths.count != 3) return 7;
        }
        if (board != [NSPasteboard generalPasteboard] || board.changeCount != count + 2 ||
            !pair(board.types, textType, pathsType)) return 8;
        if (![[board stringForType:textType] isEqualToString:@"hello"]) return 9;
        if (!pair([board propertyListForType:pathsType], @"/one", @"/two")) return 10;
        if ([board stringForType:@"unknown"] || [board propertyListForType:@"unknown"]) return 11;
        if ([board clearContents] != count + 3 || board.changeCount != count + 3 || !empty(board)) return 12;

        // Leave a value behind so the next activation's initial check proves isolation.
        NSMutableArray *types = [NSMutableArray array];
        [types addObject:textType];
        if ([board declareTypes:types owner:nil] != count + 4 || ![board setString:@"previous" forType:textType] ||
            ![[board stringForType:textType] isEqualToString:@"previous"]) return 13;
    }
    return puts("NSPasteboard activation-local snapshots: PASS") < 0;
}
