/* Native diagnostic and guest assertions use exactly the same factories. */
static NSArray *number_cases(BOOL neighbors) {
    unsigned long f = 1ul << 53;
    if (!neighbors) return @[[NSNumber numberWithBool:YES], [NSNumber numberWithInt:1],
        [NSNumber numberWithDouble:1.0], [NSNumber numberWithUnsignedLong:f+1], [NSNumber numberWithDouble:0x1p53]];
    return @[[NSNumber numberWithUnsignedLong:f-1], [NSNumber numberWithUnsignedLong:f],
        [NSNumber numberWithUnsignedLong:f+1], [NSNumber numberWithDouble:0x1p53],
        [NSNumber numberWithUnsignedLong:f+2], [NSNumber numberWithDouble:0x1p53+2],
        [NSNumber numberWithUnsignedLong:f+3], [NSNumber numberWithDouble:0x1p53+4], [NSNumber numberWithUnsignedLong:f+4]];
}
