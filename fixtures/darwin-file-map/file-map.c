#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

/* The packaged file is 4095 zeroes followed by ABC. */
int main(int argc, char **argv) {
    if (argc < 2) return 1;
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) return 2;
    char *all = mmap(NULL, 4098, PROT_READ, MAP_PRIVATE, fd, 0);
    char *tail = mmap(NULL, 2, PROT_READ, MAP_PRIVATE, fd, 4096);
    if (all == MAP_FAILED || tail == MAP_FAILED || all == tail ||
        memcmp(all + 4095, "ABC", 3) || memcmp(tail, "BC\0", 3)) return 3;
    if (mmap(NULL, 1, PROT_EXEC, MAP_PRIVATE, fd, 0) != MAP_FAILED ||
        mmap(all, 1, PROT_READ, MAP_PRIVATE | MAP_FIXED, fd, 0) != MAP_FAILED ||
        mmap(NULL, 1, PROT_READ, MAP_SHARED, fd, 0) != MAP_FAILED ||
        mmap(NULL, 1, PROT_READ, MAP_PRIVATE, fd, 1) != MAP_FAILED || errno != EINVAL) return 4;
    if (mmap(NULL, 8193, PROT_READ, MAP_PRIVATE, fd, 0) != MAP_FAILED || errno != ENOTSUP ||
        mmap(NULL, 1, PROT_READ, MAP_PRIVATE, fd, 8192) != MAP_FAILED || errno != ENOTSUP ||
        munmap(all + 1, 4096) != -1 || errno != EINVAL || all[4095] != 'A') return 12;
    if (lseek(fd, 0, SEEK_CUR) != 0 || read(fd, tail, 1) != -1 || errno != EFAULT || close(fd)) return 5;
    if (mmap(NULL, 1, PROT_READ, MAP_PRIVATE, fd, 0) != MAP_FAILED || errno != EBADF) return 6;
    if (argc == 3 && argv[2][0] == 'w') {
        puts("writing read-only mapping");
        *(volatile char *)tail = 'Z';
        return 7;
    }
    if (munmap(all, 1) || all[4096] != 'B' || tail[1] != 'C') return 8;
    if (argc == 3 && argv[2][0] == 'u') {
        puts("reading unmapped page");
        return *(volatile unsigned char *)all;
    }
    fd = open("/tmp/map", O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0 || write(fd, tail, 2) != 2) return 9;
    char *snapshot = mmap(NULL, 2, PROT_READ, MAP_PRIVATE, fd, 0);
    if (unlink("/tmp/map") || close(fd) || snapshot == MAP_FAILED || memcmp(snapshot, "BC", 2)) return 10;
    if (munmap(all + 4096, 2) || munmap(tail, 2)) return 11;
    /* Leave snapshot live to exercise activation teardown. */
    return puts("file mappings ok") < 0;
}
