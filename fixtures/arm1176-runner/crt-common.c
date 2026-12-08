/* Independent consumer of the four globals published by the early Darwin CRT. */
struct startup { int argc; char **argv, **envp; char *progname; unsigned scratch; };

int observe(int argc, char **argv, char **envp, struct startup *g) {
    if (argc < 1 || g->argc != argc || g->argv != argv || g->envp != envp ||
        envp != argv+argc+1 || argv[argc] || *envp || g->scratch) return 1;
    char *base = argv[0];
    for (char *p = base; *p; ++p) if (*p == '/') base = p+1;
    if (g->progname != base) return 2;
    g->scratch = argc;
    if (argc > 1 && argv[1][0] == 'n') ((void (*)(void))g)(); /* RW/NX */
    if (argc > 1 && argv[1][0] == 'p') return *(volatile char *)(g+1); /* segment padding */
    return 50 + g->scratch + (argc > 1 ? (unsigned char)argv[argc-1][0] : 0);
}
