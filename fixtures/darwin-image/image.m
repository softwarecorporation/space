#import <AppKit/NSImage.h>
#import <Foundation/NSData.h>
#include <stdio.h>
#include <string.h>
#include "pixels.h"

static int size16(NSImage *image) {
    NSSize size = [image size];
    return size.width == 16 && size.height == 16;
}

static int matches(NSData *data, int native, unsigned index) {
    const uint8_t *bytes = [data bytes];
    size_t length = [data length];
    return native ? header(bytes, length) : pixels(bytes, length, index);
}

#define RESOURCE(name) (native ? @name : @"/Applications/Reader.app/Contents/Resources/" name)

int main(int argc, char **argv) {
    int native = argc == 2 && strcmp(argv[1], "native") == 0;
    if (argc != 1 && !native) return 64;
    NSImage *first = [[NSImage alloc] initWithContentsOfFile:RESOURCE("First.icns")];
    if (!first || !size16(first)) return 1;
    NSData *earlier = [first TIFFRepresentation];
    if (!earlier || !matches(earlier, native, 0)) return 2;
    NSImage *second = [[NSImage alloc] initWithContentsOfFile:RESOURCE("Second.icns")];
    if (!second || !size16(second)) return 3;
    if ([[NSImage alloc] initWithContentsOfFile:RESOURCE("Missing.icns")]) return 4;
    if ([[NSImage alloc] initWithContentsOfFile:RESOURCE("Broken.icns")]) return 5;

    NSData *later = [second TIFFRepresentation];
    if (!later || !matches(later, native, 1)) return 6;
    if (!matches(earlier, native, 0)) return 7;
    if (!matches([first TIFFRepresentation], native, 0)) return 8;
    if (!matches(later, native, 1)) return 9;
    return puts("NSImage: PASS") < 0 ? 10 : 0;
}
