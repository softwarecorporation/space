#include <err.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (errno) return 1;
    argv[0] = "not-the-launch-name";
    if (argc > 1) {
        if (argv[1][0] == 'a') {
            for (int i = 0; i <= ELAST; ++i) { errno = i; perror(NULL); }
            return 0;
        }
        warnx("unsupported pointer %p", (void *)argv);
        return 2;
    }
    if (close(-1) != -1 || errno != EBADF) return 3;
    perror("close %d");
    if (errno != EBADF) return 4;
    perror(NULL);
    errno = 0;
    perror("");
    errno = EAGAIN;
    warn("%s %.*s %d %04X %zu %c %%", "unpack", 3, "file", -7, 10u, (size_t)42, '!');
    if (errno != EAGAIN) return 5;
    errno = ENOATTR;
    warn(NULL);
    errno = EOPNOTSUPP;
    warn("");
    errno = INT_MIN;
    perror("negative");
    errno = ELAST + 1;
    warn("future");
    warnx(NULL);
    warnx("");
    warnx("control: %s", "\a\b\t\n\v\f\r\001\033\037\177");
    warnx("cut%cnot-printed", 0);
    warnx("heap:%0130u", 1u);
    return 0;
}
