#pragma once

#ifdef SPACE_MANIFEST_UTF8
#include "darwin-utf8.h"
#endif

/* The supported Info.plist profile is a complete, bounded XML dictionary of
 * strings, booleans and arrays of strings. No entity/DTD expansion, nested
 * key search, directory traversal or reliance on NUL termination. */
struct text_span { const unsigned char *p; unsigned n; };

static int text_equal(struct text_span text, const char *s)
{
    unsigned i = 0;
    while (s[i] && i < text.n && text.p[i] == (unsigned char)s[i]) ++i;
    return i == text.n && !s[i];
}

static int take_tag(struct text_span *s, const char *tag)
{
    while (s->n && (*s->p == ' ' || *s->p == '\t' || *s->p == '\n' || *s->p == '\r')) {
        ++s->p; --s->n;
    }
    unsigned i = 0;
    while (tag[i]) {
        if (i == s->n || s->p[i] != (unsigned char)tag[i]) return 0;
        ++i;
    }
    s->p += i; s->n -= i;
    return 1;
}

static int xml_text(struct text_span *s, const char *end, struct text_span *out)
{
    *out = (struct text_span){s->p, 0};
    while (s->n && *s->p != '<') {
#ifdef SPACE_MANIFEST_UTF8
        if (*s->p >= 128) {
            size_t n = 0;
            uint32_t c = decode_scalar((const char *)s->p, s->n, &n);
            if (c == UINT32_MAX || c == 0xfffe || c == 0xffff) return 0;
            s->p += n; s->n -= n; out->n += n;
            continue;
        }
#endif
        if (*s->p < 32 || *s->p >= 127 || *s->p == '&' ||
            (s->n >= 3 && s->p[0] == ']' && s->p[1] == ']' && s->p[2] == '>')) return 0;
        ++s->p; --s->n; ++out->n;
    }
    return take_tag(s, end);
}

static int plist_start(struct text_span *s)
{
    take_tag(s, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>");
    take_tag(s, "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">");
    return take_tag(s, "<plist version=\"1.0\">");
}

enum manifest_type { manifest_string, manifest_array, manifest_true, manifest_false };
typedef int (*manifest_field)(void *, struct text_span, enum manifest_type, struct text_span);
static int manifest_fields(struct text_span s, manifest_field visit, void *ctx)
{
    if (!plist_start(&s) || !take_tag(&s, "<dict>")) return 0;
    while (take_tag(&s, "<key>")) {
        struct text_span key, v = {0};
        enum manifest_type type;
        if (!xml_text(&s, "</key>", &key)) return 0;
        if (take_tag(&s, "<string>")) {
            type = manifest_string;
            if (!xml_text(&s, "</string>", &v)) return 0;
        } else if (take_tag(&s, "<array/>")) type = manifest_array;
        else if (take_tag(&s, "<array>")) {
            type = manifest_array;
            v = s;
            struct text_span ignored;
            while (take_tag(&s, "<string>")) if (!xml_text(&s, "</string>", &ignored)) return 0;
            v.n -= s.n;
            if (!take_tag(&s, "</array>")) return 0;
        } else if (take_tag(&s, "<true/>")) type = manifest_true;
        else if (take_tag(&s, "<false/>")) type = manifest_false;
        else return 0;
        if (!visit(ctx, key, type, v)) return 0;
    }
    return take_tag(&s, "</dict>") && take_tag(&s, "</plist>") && take_tag(&s, "") && !s.n;
}
