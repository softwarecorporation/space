#include <arpa/inet.h>
#include <grp.h>
#include <netdb.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int matches(const char *actual, const char *expected)
{
    return actual && !strcmp(actual, expected);
}

static int service(const struct servent *entry, const char *name, const char *proto, int port)
{
    return entry && matches(entry->s_name, name) && matches(entry->s_proto, proto) &&
           entry->s_port == port;
}

static int roundtrip(const char *name, const char *proto, unsigned short port)
{
    struct servent *entry = getservbyname(name, proto);
    return service(entry, name, proto, htons(port)) &&
           service(getservbyport(entry->s_port, proto), name, proto, htons(port));
}

int main(void)
{
    if (getuid() != 0) return 1;
    struct passwd *pw = getpwuid(0);
    if (!pw || pw->pw_uid != 0 || pw->pw_gid != 0 || !matches(pw->pw_name, "guest") ||
        !matches(pw->pw_dir, "/Users/guest")) return 2;
    if (getpwuid(1234)) return 3;
    if (!matches(user_from_uid(0, 0), "guest") || !matches(user_from_uid(0, 1), "guest")) return 4;
    if (!matches(group_from_gid(0, 0), "guest") || !matches(group_from_gid(0, 1), "guest")) return 5;
    const char *user = user_from_uid(4294967295U, 0);
    const char *group = group_from_gid(2147483648U, 0);
    if (!matches(user, "4294967295") || !matches(group, "2147483648")) return 6;
    if (user_from_uid(4294967295U, 1) || group_from_gid(2147483648U, 1)) return 7;

    if (!roundtrip("http", "tcp", 80)) return 8;
    if (!roundtrip("domain", "udp", 53)) return 9;
    if (!roundtrip("domain", "tcp", 53)) return 10;
    if (!roundtrip("https", "tcp", 443)) return 11;
    if (!service(getservbyname("http", NULL), "http", "tcp", htons(80)) ||
        !service(getservbyport(htons(80), NULL), "http", "tcp", htons(80))) return 12;
    if (getservbyname("ssh", "udp") || getservbyport(htons(22), "udp")) return 13;
    if (getservbyname("no-such-service", NULL) || getservbyport(htons(65535), NULL)) return 14;
    if (getservbyport(80, "tcp")) return 15;
    return puts("Darwin guest lookup: PASS") < 0 ? 16 : 0;
}
