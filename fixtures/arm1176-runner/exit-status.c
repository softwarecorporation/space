/* Freestanding ARMv6 iPhone ABI. Read the initial stack, not x86 pointers. */
unsigned status(unsigned argc, const unsigned char *const *argv) {
    if (argc == 3) {
        const unsigned char *path = argv[argc+2]; /* first apple string after empty envp */
        if (argv[argc] || argv[argc+1] || !path || argv[argc+3]) return 1;
        unsigned last = 0;
        while (*path) last = *path++;
        return last + argv[1][0] + argv[2][0];
    }
    return argc * 13 + argv[0][0] + 7;
}
