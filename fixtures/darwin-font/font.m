#import <AppKit/NSFont.h>
#import <AppKit/NSFontDescriptor.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int check_sizes(void) {
    CGFloat system = [NSFont systemFontSize];
    if (!isfinite(system) || system <= 0) return 1;

    const CGFloat sizes[] = {9, 17.25, 0, -1, 28.5};
    enum { count = sizeof sizes / sizeof sizes[0] };
    NSFont *fonts[count];
    for (int i = 0; i < count; ++i) {
        fonts[i] = [[NSFont monospacedDigitSystemFontOfSize:sizes[i]
                                                    weight:NSFontWeightRegular] retain];
        if (!fonts[i]) return 2 + i;
    }
    for (int i = count - 1; i >= 0; --i) {
        CGFloat expected = sizes[i] <= 0 ? system : sizes[i];
        if ([fonts[i] pointSize] != expected) return 7 + i;
        [fonts[i] release];
    }
    return puts("NSFont: PASS") < 0 ? 12 : 0;
}

static int advances(NSFont *font, NSGlyph glyph, CGFloat width) {
    NSSize size = [font advancementForGlyph:glyph];
    return size.width == width && size.height == 0;
}

static int check_metrics(CGFloat points, CGFloat digit, CGFloat narrow, CGFloat wide) {
    NSFont *font = [NSFont monospacedDigitSystemFontOfSize:points weight:NSFontWeightRegular];
    if ([font numberOfGlyphs] != 96) return 20;
    for (NSGlyph glyph = 17; glyph <= 26; ++glyph)
        if (!advances(font, glyph, digit)) return 21;
    if (!advances(font, 42, narrow)) return 22;  // I
    if (!advances(font, 41, wide)) return 23;    // H
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 1) return check_sizes();
    if (argc != 2 || strcmp(argv[1], "metrics") != 0) return 64;
    int status = check_metrics(25, 17, 9, 16.5);
    if (status) return status;
    status = check_metrics(12.5, 8.5, 4.5, 8.25);
    if (status) return status + 10;
    return puts("SpaceSans metrics: PASS") < 0 ? 12 : 0;
}
