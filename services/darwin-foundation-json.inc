/* coreJSON validates the complete UTF-8 document before any guest objects
 * are allocated. JSON_Iterate returns bounded slices, not C strings. */
#define coreJSON_ASSERT(expr) ((void)0)
#define JSON_MAX_DEPTH 8
#include "darwin-json/core_json.c"

extern __attribute__((visibility("hidden"))) const struct error json_error;
extern __attribute__((visibility("hidden"))) const char json_class[], error_class[];

const void *json_info(const struct error *e, const void *cmd)
{
    const void *key = NSLocalizedDescriptionKey_object, *value = (void *)e->extra_refs;
    return dictionary_create(dict_class, cmd, &value, &key, 1);
}

static const void *json_fail(const void **out)
{
    if (!out) return NULL;
    *out = &json_error; /* Even an exhausted heap can report its failure. */
    struct darwin_launch_slot *slot = darwin_launch_slot(json_class, NULL);
    if (!slot) return NULL;
    const void *cached = __atomic_load_n(&slot->value, __ATOMIC_ACQUIRE);
    if (!cached) {
        const void *info = json_info(&json_error, NULL);
        if (!info) return NULL;
        const void *fresh = error_create(error_class, NULL, json_error.domain, json_error.code, info);
        foundation_release(info);
        if (!fresh) return NULL;
        if (__atomic_compare_exchange_n(&slot->value, &cached, fresh, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) cached = fresh;
        else foundation_release(fresh);
    }
    *out = cached;
    return NULL;
}

struct sized_string { const void *isa; char *bytes; size_t length, units, refs; };
_Static_assert(sizeof(struct sized_string) == 40, "length-delimited NSString instance ABI");
size_t json_string_bytes_count(struct sized_string *s, const void *cmd, size_t encoding)
{
    (void)cmd;
    return encoding == 4 ? s->length : 0;
}
size_t json_string_units(struct sized_string *s, const void *cmd) { (void)cmd; return s->units; }
void *json_string_retain(struct sized_string *s, const void *cmd) { (void)cmd; extra_retain(&s->refs); return s; }
void json_string_release(struct sized_string *s, const void *cmd)
{
    (void)cmd;
    if (extra_drop_last(&s->refs)) { s->isa = NULL; guest_free(s->bytes); }
}

static const void *owned_string(char *bytes,size_t length,size_t units)
{
    struct sized_string *s = foundation_alloc(sized_string_class);
    if (!s) { guest_free(bytes); return NULL; }
    s->bytes=bytes; s->length=length; s->units=units;
    return s;
}

const void *string_append(const void *left,const char *cmd,const void *right)
{
    (void)cmd;
    if (!right) foundation_unsupported();
    size_t n=foundation_send(left,byte_length_sel,4UL), m=foundation_send(right,byte_length_sel,4UL);
    if (m==SIZE_MAX || n>SIZE_MAX-1-m) foundation_unsupported();
    char *bytes=guest_malloc(n+m+1);
    if (!bytes) return NULL;
    size_t units=0,at=0;
    for (int part=0;part<2;++part) {
        const char *s=(const char *)foundation_send(part ? right : left,utf8_sel);
        if (!s) foundation_unsupported();
        for (size_t j=0;j<(part ? m : n);++j) {
            unsigned char c=s[j]; bytes[at++]=c; units+=(c<128 || c>=192)+(c>=240);
        }
    }
    bytes[at]=0;
    return foundation_borrow(owned_string(bytes,at,units));
}

static unsigned json_hex4(const char *p)
{
    unsigned c = 0;
    for (unsigned i = 0; i < 4; ++i) c = (c << 4) + hexToInt(p[i]);
    return c;
}

static unsigned json_utf8_scalar(char *bytes, uint32_t u)
{
    unsigned width = u < 128 ? 1 : u < 2048 ? 2 : u < 65536 ? 3 : 4;
    for (unsigned k = width - 1; k; --k) { bytes[k] = 128 | (u & 63); u >>= 6; }
    bytes[0] = u | (width == 1 ? 0 : width == 2 ? 192 : width == 3 ? 224 : 240);
    return width;
}

/* The grammar pass already checked every escape and surrogate pair. */
static const void *json_string(const char *p, size_t n, int key, const struct sized_string *previous)
{
    char *bytes = guest_malloc(n + 1);
    if (!bytes) return NULL;
    size_t j = 0, units = 0;
    for (size_t i = 0; i < n;) {
        unsigned char c = p[i++];
        if (c != '\\') {
            bytes[j++] = c;
            units += (c < 128 || c >= 192) + (c >= 240);
        } else {
            c = p[i++]; ++units;
            if (c != 'u') {
                switch (c) {
                case 'b': c = '\b'; break; case 'f': c = '\f'; break;
                case 'r': c = '\r'; break; case 'n': c = '\n'; break; case 't': c = '\t'; break;
                }
                bytes[j++] = c;
            } else {
                uint32_t u = json_hex4(p+i); i += 4;
                if (isHighSurrogate(u)) { /* validated adjacent low surrogate */
                    u = 0x10000 + ((u - 0xd800) << 10) + json_hex4(p+i+2) - 0xdc00;
                    i += 6; ++units;
                }
                j += json_utf8_scalar(bytes+j,u);
            }
        }
    }
    bytes[j] = 0;
    if (previous && previous->length == j && equal_bytes(bytes, previous->bytes, j)) {
        guest_free(bytes);
        return (void *)foundation_send(previous, "retain");
    }
    /* CF stores small ASCII strings entirely inside a reusable slot. Keep
     * length-delimited strings (including embedded NUL) on the sized path. */
    if (!key && j < sizeof(((struct inline_string *)0)->bytes) && j == units) {
        size_t i = 0;
        while (bytes[i]) ++i;
        const void *(*create)(const void *, const char *, uint32_t) = CF(CFStringCreateWithCString);
        const void *text = i == j && create ? create(NULL, bytes, 0x0600 /* ASCII */) : NULL;
        if (text) { guest_free(bytes); return text; }
    }
    return owned_string(bytes,j,units);
}

/* Store digits least significant first. Even the midpoint between the two
 * smallest doubles fits: 54 bits times 5^1075 is at most 769 digits. */
struct decimal { unsigned char digit[780]; int n, power; };
static void binary_decimal(struct decimal *d, uint64_t m, int power)
{
    d->n = 0; d->power = power < 0 ? power : 0;
    do { d->digit[d->n++] = m % 10; m /= 10; } while (m);
    unsigned factor = power < 0 ? 5 : 2;
    for (int i = power < 0 ? -power : power; i; --i) {
        unsigned carry = 0;
        for (int j = 0; j < d->n; ++j) {
            unsigned t = d->digit[j] * factor + carry;
            d->digit[j] = t % 10; carry = t / 10;
        }
        if (carry) d->digit[d->n++] = carry;
    }
}

static void json_components(uint64_t bits, uint64_t *m, int *e)
{
    unsigned biased = bits >> 52;
    *m = (bits & ((UINT64_C(1)<<52)-1)) | ((uint64_t)(biased != 0)<<52);
    *e = biased ? (int)biased - 1075 : -1074;
}

/* Compare the validated decimal token's magnitude with the upper rounding
 * boundary of `bits`. No host locale, strtod or inexact intermediate. */
static int midpoint_cmp(const char *p, size_t n, int power, uint64_t bits)
{
    uint64_t m; int e; struct decimal d;
    json_components(bits, &m, &e); binary_decimal(&d, 2*m+1, e-1);
    int diff = power - (d.n + d.power);
    if (diff) return diff;
    int j = d.n;
    for (size_t i = 0; i < n; ++i) if (p[i] != '.') {
        diff = p[i]-'0' - (j ? d.digit[--j] : 0);
        if (diff) return diff;
    }
    while (j) if (d.digit[--j]) return -1;
    return 0;
}

static const void *json_number(const char *p, size_t n)
{
    const void *cls = CF(OBJC_CLASS_$_NSNumber);
    if (!cls) return NULL;
    const void *(*create)(const void *, struct scalar) = NULL;
    if (*(const uint32_t *)0x500d0ff8 >= 8192 && *(const uint64_t *)0x500d1088 == UINT64_C(0x3130584f424d554e))
        create = *(const void *(**)(const void *, struct scalar))0x500d1090;
    int neg = *p == '-'; p += neg; n -= neg;
    uint64_t u = 0;
    size_t i = 0;
    while (i < n && p[i] >= '0' && p[i] <= '9') {
        unsigned digit = p[i]-'0';
        if (u > (UINT64_MAX-digit)/10) break;
        u = u*10 + digit; ++i;
    }
    if (i == n) {
        if (!neg) return create ? create(cls, (struct scalar){unsigned_long, .u=u}) :
            (void *)foundation_send(cls, "numberWithUnsignedLong:", u);
        if (u && u <= 2147483648UL) return create ? create(cls, (struct scalar){signed_int, .i=(int)-(int64_t)u}) :
            (void *)foundation_send(cls, "numberWithInt:", (int)-(int64_t)u);
    }
    size_t end = 0, dot = n, first = n;
    for (; end < n && p[end] != 'e' && p[end] != 'E'; ++end) {
        if (p[end] == '.') dot = end;
        else if (first == n && p[end] != '0') first = end;
    }
    if (dot == n) dot = end;
    int power = (int)dot - (int)first + (first > dot);
    if (end < n) {
        size_t at = end+1; int negative = p[at] == '-'; at += negative || p[at] == '+';
        int exp = 0;
        for (; at < n && exp < 100000; ++at) exp = exp*10 + p[at]-'0';
        power += negative ? -exp : exp;
    }
    uint64_t lo = 0, hi = UINT64_C(0x7ff0000000000000);
    if (first == n) hi = 0;
    while (lo < hi) {
        uint64_t mid = lo + (hi-lo)/2;
        int cmp = midpoint_cmp(p+first, end-first, power, mid);
        if (cmp > 0 || (!cmp && (mid&1))) lo = mid+1; else hi = mid;
    }
    if (lo == UINT64_C(0x7ff0000000000000)) return NULL;
    union { uint64_t bits; double d; } result = {.bits=lo | ((uint64_t)neg<<63)};
    return create ? create(cls, (struct scalar){binary64, .d=result.d}) :
        (void *)foundation_send(cls, "numberWithDouble:", result.d);
}

static const void *json_constant(const char *name, size_t length)
{
    const void *const *slot = cf_lookup(name, length);
    return slot ? *slot : NULL;
}
#define JSON_CONST(name) json_constant("_" #name, sizeof("_" #name))

static const void *json_decode(JSONTypes_t type, const char *p, size_t n, const struct dictionary *previous)
{
    switch (type) {
    case JSONNull: return JSON_CONST(kCFNull);
    case JSONTrue: return JSON_CONST(kCFBooleanTrue);
    case JSONFalse: return JSON_CONST(kCFBooleanFalse);
    case JSONNumber: return json_number(p, n);
    case JSONString: return json_string(p, n, 0, NULL);
    case JSONArray: case JSONObject: break;
    default: return NULL;
    }
    /* Same recursion-frame storage for 32 elements or 16 key/value pairs. */
    const void *values[array_capacity], **keys = values + array_capacity/2, *result = NULL;
    const struct dictionary *prior = NULL;
    size_t count = 0, start = 0, next = 0;
    JSONPair_t pair; JSONStatus_t status;
    while ((status = JSON_Iterate(p, n, &start, &next, &pair)) == JSONSuccess) {
        if (count == (type == JSONArray ? array_capacity : array_capacity/2)) break;
        /* Adjacent records often have the same keys in the same order. The
         * previous immutable dictionary is still held by this array's decoder. */
        const struct sized_string *candidate = previous && count < previous->count ? previous->pairs[count].key : NULL;
        const void *key = pair.key ? json_string(pair.key, pair.keyLength, 1, candidate) : NULL;
        if (pair.key && !key) break;
        const void *value = json_decode(pair.jsonType, pair.value, pair.valueLength, pair.jsonType == JSONObject ? prior : NULL);
        if (!value) { foundation_release(key); break; }
        prior = type == JSONArray && pair.jsonType == JSONObject ? value : NULL;
        if (key) keys[count] = key;
        values[count++] = value;
    }
    if (status == JSONNotFound) result = type == JSONArray ?
        (void *)array_from_objects(array_class, NULL, values, count) :
        (void *)dictionary_create(dict_class, NULL, values, keys, count);
    while (count) {
        --count;
        if (type == JSONObject) foundation_release(keys[count]);
        foundation_release(values[count]);
    }
    return result;
}

/* The first JSON code point is ASCII. Its zero
 * bytes distinguish UTF-16/32 without a BOM. A BOM, if present, wins. */
static const char *json_utf8_data(const uint8_t *p, size_t *length, char *buf)
{
    size_t n = *length, j = 0;
    if (n >= 3 && equal_bytes((const char *)p,"\xef\xbb\xbf",3)) { *length -= 3; return (const char *)p+3; }
    if (n < 2) return (const char *)p;
    int le = p[0] != 0;
    unsigned width = 0;
    if (n >= 4 && ((!p[0] && !p[1]) || (!p[2] && !p[3]))) width = 4;
    else if (!p[0] || !p[1] || (p[0] == 255 && p[1] == 254) || (p[0] == 254 && p[1] == 255)) {
        width = 2;
        if (p[0] == 254) le = 0;
    }
    if (!width) return (const char *)p;
    if (n % width) return NULL;
    unsigned high = 0;
    for (size_t i = 0; i < n; i += width) {
        uint32_t u = 0;
        for (unsigned k = 0; k < width; ++k) u = (u << 8) | p[i+(le ? width-1-k : k)];
        if (!i && u == 0xfeff) continue;
        if (high) {
            if (!isLowSurrogate(u)) return NULL;
            u = 0x10000 + ((high-0xd800)<<10) + u-0xdc00; high = 0;
        } else if (width == 2 && isHighSurrogate(u)) { high = u; continue; }
        else if (isHighSurrogate(u) || isLowSurrogate(u) || u > 0x10ffff) return NULL;
        j += json_utf8_scalar(buf+j,u); /* at most three UTF-8 bytes per two input bytes */
    }
    *length = j;
    return high ? NULL : buf;
}

const void *json_read(const void *cls, const void *cmd, const void *data, size_t options, const void **error)
{
    (void)cls; (void)cmd;
    const size_t allow_fragments = 1UL << 2; /* NSJSONReadingAllowFragments */
    if ((options & ~allow_fragments) || !data || !(*(const uint32_t *)0x4ffffff8 & (1<<7))) return json_fail(error);
    size_t n = foundation_send(data, "length"), i = 0;
    const unsigned char *borrowed = (void *)foundation_send(data, "bytes");
    if (!borrowed || !n || n > max_data_bytes) return json_fail(error);
    /* Both passes must consume the same bytes, including for NSMutableData. */
    unsigned char snapshot[max_data_bytes];
    for (size_t k = 0; k < n; ++k) snapshot[k] = borrowed[k];
    char normalized[max_data_bytes*3/2];
    const char *p = json_utf8_data(snapshot, &n, normalized);
    if (JSON_Validate(p, n) != JSONSuccess) return json_fail(error);
    skipSpace(p, &i, n);
    JSONTypes_t type = getType(p[i]);
    if (!isOpenBracket_(p[i])) {
        if (!options) return json_fail(error);
        /* Match the slice JSON_Iterate gives a nested scalar: token only,
         * without the surrounding quotes for strings. */
        while (isspace_(p[n-1])) --n;
        if (type == JSONString) { ++i; --n; }
    }
    const void *result = json_decode(type, p+i, n-i, NULL);
    return result ? result : json_fail(error);
}

struct json_output { char *p; size_t size; int pretty; };
static int output_bytes(struct json_output *out, const char *p, size_t n)
{
    if (n > max_data_bytes - out->size) return 0;
    for (size_t i = 0; i < n; ++i) out->p[out->size++] = p[i];
    return 1;
}

static int output_string(struct json_output *out, const void *s)
{
    static const char hex[] = "0123456789abcdef";
    size_t n = foundation_send(s, byte_length_sel, 4UL);
    const char *p = (void *)foundation_send(s, utf8_sel);
    if (!p || n > max_data_bytes || !output_bytes(out,"\"",1)) return 0;
    for (size_t i = 0; i < n;) {
        size_t start = i; uint32_t c = decode_scalar(p,n,&i);
        if (c == UINT32_MAX) return 0;
        if (c < 32) {
            char esc[] = {'\\','u','0','0',hex[c>>4],hex[c&15]};
            if (!output_bytes(out,esc,sizeof esc)) return 0;
        } else {
            if ((c == '"' || c == '\\') && !output_bytes(out,"\\",1)) return 0;
            if (!output_bytes(out,p+start,i-start)) return 0;
        }
    }
    return output_bytes(out,"\"",1);
}

static int output_number(struct json_output *out, const struct boxed_number *obj)
{
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    if (!type || type(obj) != number_tag) return 0;
    uint64_t m; int e = 0, neg = 0;
    switch (obj->value.kind) {
    case unsigned_long: m = obj->value.u; break;
    case signed_int: neg = obj->value.i < 0; m = neg ? -(int64_t)obj->value.i : obj->value.i; break;
    case wide_negative: neg = 1; m = 0UL - (unsigned long)obj->value.l; break;
    case binary64: {
        union { double d; uint64_t bits; } v = {.d=obj->value.d};
        if (!__builtin_isfinite(v.d)) return 0;
        neg = v.bits>>63; json_components(v.bits & (UINT64_MAX>>1), &m, &e); break;
    }
    default: return 0;
    }
    struct decimal d; binary_decimal(&d,m,m ? e : 0);
    if (neg && !output_bytes(out,"-",1)) return 0;
    int last = 0;
    while (last+1 < d.n && !d.digit[last] && d.power+last < 0) ++last;
    for (int i = d.n+d.power <= 0 ? -d.power : d.n-1; i >= last; --i) {
        char c = i >= d.n ? '0' : (char)('0'+d.digit[i]);
        if (!output_bytes(out,&c,1)) return 0;
        if (i == -d.power && i != last && !output_bytes(out,".",1)) return 0;
    }
    return 1;
}

static int indent(struct json_output *out, unsigned depth)
{
    return !out->pretty || output_bytes(out,"\n                ",1+2*depth);
}

typedef const void *(*json_class_query)(const void *);
struct json_writer {
    struct json_output out;
    json_class_query object_class, superclass;
    const void *ancestors[JSON_MAX_DEPTH], *null, *yes, *no, *number;
};

static int json_is_string(struct json_writer *w, const void *cls)
{
    for (unsigned i = 0; cls && i < 64; ++i, cls=w->superclass(cls)) if (cls == string_class) return 1;
    return 0;
}

static int json_encode(struct json_writer *w, const void *obj, unsigned depth)
{
    if (!obj) return 0;
    const void *cls = w->object_class(obj);
    int dict = cls == dict_class || cls == mutable_dict_class;
    int array = cls == array_class || cls == owned_array_class || cls == mutable_array_class;
    struct json_output *out = &w->out;
    if (!dict && !array) {
        if (!depth) return 0;
        if (obj == w->null) return output_bytes(out,"null",4);
        if (obj == w->yes) return output_bytes(out,"true",4);
        if (obj == w->no) return output_bytes(out,"false",5);
        if (w->number && (cls == w->number || w->superclass(cls) == w->number)) return output_number(out,obj);
        return json_is_string(w,cls) && output_string(out,obj);
    }
    if (depth == JSON_MAX_DEPTH) return 0;
    for (unsigned i = 0; i < depth; ++i) if (w->ancestors[i] == obj) return 0;
    w->ancestors[depth] = obj;
    struct dictionary *d = (void *)obj;
    struct mutable_array *a = cls == mutable_array_class ? (void *)obj : NULL;
    if (dict) dictionary_enter(d,0);
    if (a) collection_enter(&a->busy,0);
    size_t n = dict ? d->count : foundation_send(obj,"count");
    int ok = output_bytes(out,dict ? "{" : "[",1);
    for (size_t i = 0; ok && i < n; ++i) {
        ok = (!i || output_bytes(out,",",1)) && indent(out,depth+1);
        if (ok && dict) {
            const void *key = d->pairs[i].key;
            ok = json_is_string(w,w->object_class(key)) && output_string(out,key) &&
                 output_bytes(out,": ",1+out->pretty);
        }
        if (ok) ok = json_encode(w,dict ? d->pairs[i].value :
            (const void *)foundation_send(obj,"objectAtIndex:",i),depth+1);
    }
    if (dict) dictionary_leave(d,0);
    if (a) collection_leave(&a->busy,0);
    return ok && (!n || indent(out,depth)) && output_bytes(out,dict ? "}" : "]",1);
}

const void *json_write(const void *cls, const void *cmd, const void *obj, size_t options, const void **error)
{
    (void)cls; (void)cmd;
    if (options > 1 || !(*(const uint32_t *)0x4ffffff8 & (1<<7))) return json_fail(error);
    const char *objc = (const char *)0x50003000;
    char storage[max_data_bytes];
    struct json_writer w = {.out={.p=storage,.pretty=(int)options},
        .object_class=provider_lookup(objc,"_object_getClass",sizeof "_object_getClass"),
        .superclass=provider_lookup(objc,"_class_getSuperclass",sizeof "_class_getSuperclass"),
        .null=JSON_CONST(kCFNull), .yes=JSON_CONST(kCFBooleanTrue), .no=JSON_CONST(kCFBooleanFalse),
        .number=CF(OBJC_CLASS_$_NSNumber)};
    const void *result = NULL;
    const void *(*create)(const void *,const void *,long) = CF(CFDataCreate);
    if (create && w.object_class && w.superclass && json_encode(&w,obj,0)) result = create(NULL,w.out.p,w.out.size);
    return result ? result : json_fail(error);
}
