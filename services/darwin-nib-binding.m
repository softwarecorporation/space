#include "darwin-nib-binding.h"
#ifndef SPACE_NIB_PROVIDER
#import <Foundation/NSKeyValueCoding.h>
#import <objc/message.h>
#include <string.h>
#endif

enum { max_key = 120, max_class = 255, max_names = 256 * 1024 };

static int letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int identifier(const char *s, unsigned n)
{
    if (!n || !letter(*s)) return 0;
    for (unsigned i = 1; i < n; ++i)
        if (!letter(s[i]) && !(s[i] >= '0' && s[i] <= '9')) return 0;
    return 1;
}

static int archive_name(const unsigned char *bytes, unsigned size, struct nib_plan_text t,
                        char *out, unsigned max)
{
    if (t.len > max || t.off > size || t.len > size - t.off ||
        !identifier((const char *)bytes + t.off, t.len)) return 0;
    memcpy(out, bytes + t.off, t.len);
    out[t.len] = 0;
    return 1;
}

static SEL find_selector(const struct nib_method_names *names, unsigned sections, const char *query)
{
#ifdef SPACE_NIB_PROVIDER
    (void)names; (void)sections;
    return launch_selector(query,NULL);
#else
    SEL found = NULL;
    unsigned n = (unsigned)strlen(query);
    for (unsigned i = 0; i < sections; ++i) {
        const char *p = names[i].bytes;
        unsigned left = names[i].size;
        while (left) {
            unsigned k = 0;
            while (k < left && p[k]) ++k;
            if (k == left) return NULL;
            if (k == n && !memcmp(p, query, n)) {
                if (found) return NULL;
                found = (SEL)(const void *)p;
            }
            p += k + 1;
            left -= k + 1;
        }
    }
    return found;
#endif
}

/* The x86_64 setter's @ argument alone says nothing about NSMenu versus
 * NSMenuItem. Require a writable property of a named class and/or one named
 * protocol. Unknown modifiers, unconstrained id and custom setters fail closed. */
static enum nib_bind_status object_type(const char *p, Class value, int property);
static enum nib_bind_status property_type(Class cls, const char *key, Class value)
{
    objc_property_t property = class_getProperty(cls, key);
    const char *p = property ? property_getAttributes(property) : NULL;
    if (!p || strncmp(p, "T@\"", 3)) return nib_bind_untyped_property;
    /* NSControl declares the edit callback on an NSObject category. A
     * controller need not explicitly adopt the search field protocol. */
    if (!strcmp(p,"T@\"<NSSearchFieldDelegate>\",W") && !strcmp(key,"delegate") && cls==objc_lookUpClass("NSSearchField")) {
#ifdef SPACE_NIB_PROVIDER
        const char *abi=class_types(value,text_change_sel);
#else
        Method callback=class_getInstanceMethod(value,@selector(controlTextDidChange:));
        const char *abi=callback ? method_getTypeEncoding(callback) : NULL;
#endif
        if (!abi) return nib_bind_missing_method;
        return !strcmp(abi,"v24@0:8@16") ? nib_bind_ok : nib_bind_bad_signature;
    }
    return object_type(p+3,value,1);
}

static enum nib_bind_status object_type(const char *p, Class value, int property)
{
    unsigned n = 0;
    while (n <= max_class && p[n] && p[n] != '"') ++n;
    if (!n || n > max_class || p[n] != '"') return nib_bind_untyped_property;
    char type[max_class + 1];
    for (unsigned i = 0; i < n; ++i) type[i] = p[i];
    type[n] = 0;
    unsigned base = 0;
    while (base < n && type[base] != '<') ++base;
    Protocol *protocol = nil;
    if (base < n) {
        if (base + 2 >= n || type[n - 1] != '>' || !identifier(type + base + 1, n - base - 2)) return nib_bind_untyped_property;
        type[base] = type[n - 1] = 0;
        protocol = objc_getProtocol(type + base + 1);
        if (!protocol) return nib_bind_untyped_property;
    }
    Class required = Nil;
    if (base && (!identifier(type, base) || !(required = objc_lookUpClass(type)))) return nib_bind_untyped_property;
    p += n + 1;
    if (!property && *p) return nib_bind_untyped_property;
    unsigned flags = 0;
    while (*p) {
        if (*p++ != ',') return nib_bind_untyped_property;
        unsigned flag;
        switch (*p++) {
        case 'N': flag = 1; break;
        case '&': case 'C': case 'W': flag = 2; break;
        case 'V': {
            flag = 4;
            const char *start = p;
            while (*p && *p != ',' && p - start <= max_key + 1) ++p;
            if (p - start > max_key + 1 || !identifier(start, (unsigned)(p - start))) return nib_bind_untyped_property;
            break;
        }
        default: return nib_bind_untyped_property;
        }
        if (flags & flag) return nib_bind_untyped_property;
        flags |= flag;
    }
    for (unsigned depth = 0; value && depth < 64; ++depth, value = class_getSuperclass(value)) {
        if (value == required) required = Nil;
        if (protocol && class_conformsToProtocol(value, protocol)) protocol = nil;
        if (!required && !protocol) return nib_bind_ok;
    }
    return nib_bind_wrong_class;
}

static unsigned object_slot(const struct darwin_nib_plan *plan, unsigned uid)
{
    for (unsigned i = 0; i < plan->object_count; ++i) if (plan->objects[i].uid == uid) return i;
    return nib_plan_objects;
}

static enum nib_bind_status direct_policy_signature(Class receiver)
{
#ifdef SPACE_NIB_PROVIDER
    Class meta=OBJC_FN(object_getClass,Class,Class)(receiver);
    const char *abi=class_types(meta,"accessInstanceVariablesDirectly");
    if (!abi) return nib_bind_no_direct_policy;
#else
    Method method = class_getInstanceMethod(object_getClass(receiver), @selector(accessInstanceVariablesDirectly));
    if (!method) return nib_bind_no_direct_policy;
    const char *abi = method_getTypeEncoding(method);
#endif
    return abi && !strcmp(abi, "c16@0:8") ? nib_bind_ok : nib_bind_bad_signature;
}

#ifndef SPACE_NIB_PROVIDER
int darwin_nib_query_direct_policy(Class receiver)
{
    if (!receiver || direct_policy_signature(receiver) != nib_bind_ok) return -1;
    return [receiver accessInstanceVariablesDirectly] ? 1 : 0;
}
#endif

static struct nib_bind_result binding(const struct nib_plan_link *link, Class receiver, Class value,
    const char *key, const struct nib_method_names *names, unsigned sections, struct nib_setter *write)
{
    struct nib_bind_result r = {nib_bind_selector_unavailable, link->uid, NULL};
    char spelling[max_key + 6] = "_set";
    unsigned n = link->label.len; /* archive_name already checked max_key */
    for (unsigned i = 0; i < n; ++i) spelling[4 + i] = key[i];
    if (key[0] >= 'a' && key[0] <= 'z') spelling[4] -= 'a' - 'A';
    spelling[n + 4] = ':';
    for (unsigned i = 0; i < 2; ++i) {
        SEL sel = find_selector(names, sections, spelling + 1 - i);
#ifdef SPACE_NIB_PROVIDER
        /* An absent compiled spelling isn't proof of an absent method. Only
         * the reflection lookup can borrow our bounded stack spelling. */
        const char *abi=class_types(receiver,sel ? sel : spelling+1-i);
        if (!abi) continue;
        if (!sel) return r;
#else
        if (!sel) return r;
        Method method = class_getInstanceMethod(receiver, sel);
        if (!method) continue;
        const char *abi = method_getTypeEncoding(method);
#endif
        r.status = nib_bind_bad_signature;
        if (!abi || strcmp(abi, "v24@0:8@16")) return r;
        r.status = property_type(receiver, key, value);
        if (r.status == nib_bind_ok)
            *write = (struct nib_setter){link->source, link->destination, receiver, value, sel};
        return r;
    }
#ifdef SPACE_NIB_PROVIDER
    if ((uintptr_t)receiver<UINT64_C(0x100000000) || class_getProperty(receiver,key)) return r;
#endif
    r.status = direct_policy_signature(receiver);
    if (r.status != nib_bind_ok) return r;

    char plain[max_key + 2] = "_", is[max_key + 4] = "_is";
    for (unsigned i = 0; i < n; ++i) {
        plain[1 + i] = key[i];
        is[3 + i] = spelling[4 + i];
    }
    const char *candidates[] = {plain, is, plain + 1, is + 1};
    for (unsigned i = 0; i < 4; ++i) {
        r.candidate = class_getInstanceVariable(receiver, candidates[i]);
        if (r.candidate) {
#ifdef SPACE_NIB_PROVIDER
            const char *type=OBJC_FN(ivar_getTypeEncoding,const char *,Ivar)(r.candidate);
            r.status=type && type[0]=='@' && type[1]=='"' ? object_type(type+2,value,0) : nib_bind_untyped_property;
#else
            /* Neither a property of the same name nor an aligned offset
             * proves the candidate's declared object type. */
            r.status = nib_bind_ivar_unwritable;
#endif
            return r;
        }
    }
    r.status = nib_bind_no_ivar;
    return r;
}

#ifndef SPACE_NIB_PROVIDER
static struct nib_bind_result resolve_classes(const unsigned char *bytes, unsigned size,
    const struct darwin_nib_plan *plan, const struct nib_method_names *names, unsigned sections,
    Class *classes)
{
    static const char *const kinds[] = {NULL, NULL, "NSMenu", "NSMenuItem", NULL, "NSView",
        "NSTextField", "NSButton", "NSImageView", "NSTextFieldCell", "NSButtonCell", "NSImageCell",
        "NSSearchField", "NSSearchFieldCell", "NSBox"};
    struct nib_bind_result bad = {nib_bind_bad_plan, 0, NULL};
    if (!bytes || !plan || !names || !sections || sections > 4 || !plan->object_count ||
        plan->object_count > nib_plan_objects || plan->link_count > nib_plan_links) return bad;
    unsigned budget = max_names;
    for (unsigned i = 0; i < sections; ++i) {
        if (!names[i].bytes || names[i].size > budget) return bad;
        budget -= names[i].size;
    }
    for (unsigned i = 0; i < plan->object_count; ++i) {
        const struct nib_plan_object *o = &plan->objects[i];
        bad.uid = o->uid;
        if (!o->uid || object_slot(plan, o->uid) != i || !o->kind || o->kind >= sizeof kinds / sizeof *kinds) return bad;
        const char *name = kinds[o->kind];
        char custom[max_class + 1];
        if (!name) {
            if (!archive_name(bytes, size, o->class_name, custom, max_class)) return bad;
            name = custom;
        }
        classes[i] = objc_lookUpClass(name);
        if (!classes[i]) return (struct nib_bind_result){nib_bind_missing_class, o->uid, NULL};
    }
    return (struct nib_bind_result){nib_bind_ok, 0, NULL};
}

struct nib_bind_result darwin_nib_preflight_outlets(const unsigned char *bytes, unsigned size,
    const struct darwin_nib_plan *plan, const struct nib_method_names *names, unsigned sections,
    struct nib_setters *out)
{
    struct nib_bind_result bad = {nib_bind_bad_plan, 0, NULL};
    if (!out) return bad;
    Class classes[nib_plan_objects];
    struct nib_bind_result resolved = resolve_classes(bytes, size, plan, names, sections, classes);
    if (resolved.status != nib_bind_ok) return resolved;
    struct nib_setters staged = {0};
    for (unsigned i = 0; i < plan->link_count; ++i) {
        const struct nib_plan_link *l = &plan->links[i];
        if (l->kind == nib_action || l->kind == nib_inline_action) continue;
        bad.uid = l->uid;
        unsigned s = object_slot(plan, l->source), d = object_slot(plan, l->destination);
        char key[max_key + 1];
        if (l->kind != nib_outlet || !l->uid || s == nib_plan_objects || d == nib_plan_objects ||
            !archive_name(bytes, size, l->label, key, max_key)) return bad;
        struct nib_bind_result r = binding(l, classes[s], classes[d], key, names, sections, &staged.writes[staged.count]);
        if (r.status != nib_bind_ok) return r;
        for (unsigned j = 0; j < staged.count; ++j)
            if (staged.writes[j].source == l->source && staged.writes[j].selector == staged.writes[staged.count].selector) return bad;
        ++staged.count;
    }
    *out = staged;
    return (struct nib_bind_result){nib_bind_ok, 0, NULL};
}

struct nib_bind_result darwin_nib_preflight_actions(const unsigned char *bytes, unsigned size,
    const struct darwin_nib_plan *plan, const struct nib_method_names *names, unsigned sections,
    struct nib_actions *out)
{
    struct nib_bind_result bad = {nib_bind_bad_plan, 0, NULL};
    if (!out) return bad;
    Class classes[nib_plan_objects];
    struct nib_bind_result resolved = resolve_classes(bytes, size, plan, names, sections, classes);
    if (resolved.status != nib_bind_ok) return resolved;
    struct nib_actions staged = {0};
    for (unsigned i = 0; i < plan->link_count; ++i) {
        const struct nib_plan_link *l = &plan->links[i];
        if (l->kind == nib_outlet) continue;
        bad.uid = l->kind == nib_inline_action ? l->source : l->uid;
        unsigned s = object_slot(plan, l->source), d = object_slot(plan, l->destination), sender = s;
        if (s == nib_plan_objects || (l->destination && d == nib_plan_objects)) return bad;
        const struct nib_plan_object *source = &plan->objects[s];
        if (l->kind == nib_inline_action) {
            if (l->uid || source->kind != nib_item || !l->destination || plan->objects[d].kind != nib_menu ||
                plan->objects[d].parent != source->uid) return bad;
        } else if (l->kind == nib_action && l->uid) {
            if (source->kind == nib_button_cell) {
                sender = object_slot(plan, source->parent);
                if (sender == nib_plan_objects || plan->objects[sender].kind != nib_button_view) return bad;
            } else if (source->kind != nib_item && source->kind != nib_button_view && source->kind != nib_search) return bad;
        } else return bad;
        for (unsigned j = 0; j < staged.count; ++j)
            if (staged.bindings[j].sender == plan->objects[sender].uid ||
                (l->uid && staged.bindings[j].connector == l->uid)) return bad;

        struct nib_plan_text stem = l->label;
        char spelling[max_key + 2];
        if (!stem.len || stem.off > size || stem.len > size - stem.off || bytes[stem.off + stem.len - 1] != ':') return bad;
        --stem.len;
        if (!archive_name(bytes, size, stem, spelling, max_key)) return bad;
        spelling[stem.len] = ':';
        spelling[stem.len + 1] = 0;
        SEL sel = find_selector(names, sections, spelling);
        if (!sel) return (struct nib_bind_result){nib_bind_selector_unavailable, bad.uid, NULL};
        Class target = Nil;
        if (l->destination) {
            target = classes[d];
            Method method = class_getInstanceMethod(target, sel);
            if (!method) return (struct nib_bind_result){nib_bind_missing_method, bad.uid, NULL};
            const char *abi = method_getTypeEncoding(method);
            if (!abi || (strcmp(abi,"v24@0:8@16") && strcmp(abi,"v@:@")))
                return (struct nib_bind_result){nib_bind_bad_signature, bad.uid, NULL};
        }
        staged.bindings[staged.count++] = (struct nib_action_binding){l->uid, l->source, plan->objects[sender].uid,
            l->destination, classes[s], classes[sender], target, sel};
    }
    *out = staged;
    return resolved;
}
#endif
