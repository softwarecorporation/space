#include "darwin-nib-binding.h"
#import <AppKit/NSFontManager.h>
#include <string.h>

/* Both SDK executables package the release nib, not its application classes.
 * Compare the refusal to the decoded owner/delegate edge and guest registry. */
static int release_classes(const unsigned char *bytes, const struct darwin_nib_plan *plan,
                           struct nib_bind_result result)
{
    if (result.status != nib_bind_missing_class || result.uid != plan->delegate || result.candidate) return 0;
    unsigned managers = 0;
    int delegate_absent = 0;
    for (unsigned i = 0; i < plan->object_count; ++i) {
        const struct nib_plan_object *o = &plan->objects[i];
        if (o->kind != nib_custom) continue;
        struct nib_plan_text name = o->class_name;
        if (name.len == sizeof "NSFontManager" - 1 && !memcmp(bytes + name.off, "NSFontManager", name.len)) {
            if (o->parent != plan->owner) return 0;
            ++managers;
        }
        if (o->uid == result.uid) {
            char cls[256];
            if (!name.len || name.len >= sizeof cls) return 0;
            for (unsigned j = 0; j < name.len; ++j) cls[j] = bytes[name.off + j];
            cls[name.len] = 0;
            delegate_absent = !objc_lookUpClass(cls);
        }
    }
    Class manager = objc_lookUpClass("NSFontManager");
    return managers == 1 && delegate_absent && manager && manager == [NSFontManager class] &&
           class_getInstanceMethod(object_getClass(manager), @selector(sharedFontManager));
}
