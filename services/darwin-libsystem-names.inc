/* Borrowed Darwin x86_64 lookup results live past the HEP1 payload in GCD2.
 * A worker lookup must not overwrite the main context's result. */
struct guest_passwd {
    const char *name, *password;
    uint32_t uid, gid;
    int64_t change;
    const char *class_name, *gecos, *directory, *shell;
    int64_t expire;
};
struct guest_servent {
    const char *name;
    const char **aliases;
    int port;
    const char *protocol;
};
struct name_results {
    struct guest_passwd account;
    struct guest_servent service;
    const char *empty_alias;
    char user[11], group[11];
};
_Static_assert(sizeof(struct guest_passwd) == 72 && offsetof(struct guest_passwd, directory) == 48,
               "Darwin passwd ABI");
_Static_assert(sizeof(struct guest_servent) == 32 && offsetof(struct guest_servent, port) == 16,
               "Darwin servent ABI");
_Static_assert(sizeof(struct name_results) <= 256, "GCD2 lookup slot");

static struct name_results *name_results(void)
{
    return (struct name_results *)(0x61010b00ul + current_context() * 256);
}

/* Same synthetic owner as the guest scratch rows. No host account or rights. */
uint32_t guest_getuid(void) { return 0; }

struct guest_passwd *guest_getpwuid(uint32_t uid)
{
    if (uid != guest_getuid()) return NULL;
    struct guest_passwd *p = &name_results()->account;
    *p = (struct guest_passwd){ .name = "guest", .password = "*", .uid = uid,
        .class_name = "", .gecos = "guest", .directory = "/Users/guest", .shell = "" };
    return p;
}

static const char *owner_name(uint32_t id, int known_only, char buf[11])
{
    if (!id) return "guest";
    if (known_only) return NULL;
    guest_snprintf_chk(buf, 11, 0, 11, "%u", id);
    return buf;
}

const char *guest_user_from_uid(uint32_t uid, int nouser)
{
    return owner_name(uid, nouser, name_results()->user);
}

const char *guest_group_from_gid(uint32_t gid, int nogroup)
{
    return owner_name(gid, nogroup, name_results()->group);
}

/* Service labels only. Neither direction opens a socket or queries DNS. */
static struct guest_servent *service_entry(const char *name, int port, const char *protocol)
{
    static const struct { char name[8], protocol[4]; uint16_t port; } entries[] = {
        {"ssh", "tcp", 22}, {"smtp", "tcp", 25}, {"domain", "tcp", 53},
        {"domain", "udp", 53}, {"http", "tcp", 80}, {"ntp", "udp", 123},
        {"https", "tcp", 443}, {"mdns", "udp", 5353}
    };
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; ++i) {
        int wire = __builtin_bswap16(entries[i].port);
        if (name ? string_compare(name, entries[i].name) : port != wire) continue;
        if (protocol && string_compare(protocol, entries[i].protocol)) continue;
        struct name_results *r = name_results();
        r->empty_alias = NULL;
        r->service = (struct guest_servent){ entries[i].name, &r->empty_alias, wire, entries[i].protocol };
        return &r->service;
    }
    return NULL;
}

struct guest_servent *guest_getservbyname(const char *name, const char *protocol)
{
    return service_entry(name, 0, protocol);
}

struct guest_servent *guest_getservbyport(int port, const char *protocol)
{
    return service_entry(NULL, port, protocol);
}
