unsigned arm_strlen(const char *s) {
    unsigned n = 0;
    while (s[n]) ++n;
    return n;
}
