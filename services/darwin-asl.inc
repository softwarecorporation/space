/* ASL has no system database on Space. The activation's diagnostic stream
 * is its only sink, including when ASL_OPT_STDERR is also requested. */
enum { asl_message = 0, asl_client = 5 };
struct asl_object {
    unsigned type;
    char *sender, *facility, *message, *level;
};

struct asl_object *guest_asl_new(unsigned type)
{
    if (type != asl_message && type != asl_client) return NULL;
    struct asl_object *o = guest_calloc(1, sizeof *o);
    if (o) o->type = type;
    return o;
}

void guest_asl_release(struct asl_object *o)
{
    if (!o) return;
    guest_free(o->sender);
    guest_free(o->facility);
    guest_free(o->message);
    guest_free(o->level);
    guest_free(o);
}

static char **asl_field(struct asl_object *o, const char *key)
{
    if (!o || !key) return NULL;
    if (!string_compare(key, "Sender")) return &o->sender;
    if (!string_compare(key, "Facility")) return &o->facility;
    if (o->type != asl_message) return NULL;
    if (!string_compare(key, "Message")) return &o->message;
    if (!string_compare(key, "Level")) return &o->level;
    return NULL;
}

const char *guest_asl_get(struct asl_object *o, const char *key)
{
    char **slot = asl_field(o, key);
    return slot ? *slot : NULL;
}

int guest_asl_set(struct asl_object *o, const char *key, const char *value)
{
    char **slot = asl_field(o, key);
    if (!slot || !value) return -1;
    if (slot == &o->level && (*value < '0' || *value > '7' || value[1])) return -1;
    size_t n = length(value) + 1;
    char *next = guest_malloc(n);
    if (!next) return -1;
    copy(next, value, n);
    guest_free(*slot);
    *slot = next;
    return 0;
}

struct asl_object *guest_asl_open(const char *sender, const char *facility, unsigned options)
{
    if (options & ~7u) return NULL;
    struct asl_object *o = guest_asl_new(asl_client);
    if (guest_asl_set(o, "Sender", sender ? sender : program_name) ||
        guest_asl_set(o, "Facility", facility ? facility : "user")) {
        guest_asl_release(o);
        return NULL;
    }
    return o;
}

int guest_asl_send(const struct asl_object *client, const struct asl_object *msg)
{
    if ((client && client->type != asl_client) || !msg || msg->type != asl_message || !msg->message) return -1;
    const char *level = msg->level ? msg->level : "5";
    if (*level > '5') return 0; /* ASL's default mask runs through Notice. */
    const char *sender = msg->sender ? msg->sender : client ? client->sender : NULL;
    const char *facility = msg->facility ? msg->facility : client ? client->facility : NULL;
    return guest_fprintf(*stderr_slot, "%s [%s:%s] %s\n", sender ? sender : program_name,
                         facility ? facility : "user", level, msg->message) < 0 ? -1 : 0;
}
