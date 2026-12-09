#ifndef SPACE_DARWIN_NIB_BINDING_H
#define SPACE_DARWIN_NIB_BINDING_H

#include "darwin-nib-plan.h"
#ifndef SPACE_NIB_PROVIDER
#include <objc/runtime.h>
#endif

/* Loader-validated, immutable __TEXT,__objc_methname sections in the same
 * guest activation. Not strings from the archive. A missing or non-unique
 * spelling is not evidence that a receiver has no setter. */
struct nib_method_names { const char *bytes; unsigned size; };
struct nib_setter {
    unsigned source, destination;
    Class receiver_class, value_class;
    SEL selector;
};
struct nib_setters { unsigned count; struct nib_setter writes[nib_plan_links]; };
struct nib_action_binding {
    unsigned connector; /* zero for the inline item-to-submenu link */
    unsigned source, sender, target; /* cell source fires through its parent control */
    Class source_class, sender_class, target_class;
    SEL selector; /* one object argument; not an IMP or permission to call it */
};
struct nib_actions { unsigned count; struct nib_action_binding bindings[nib_plan_links]; };
enum nib_bind_status {
    nib_bind_ok, nib_bind_bad_plan, nib_bind_missing_class, nib_bind_selector_unavailable,
    nib_bind_bad_signature, nib_bind_untyped_property, nib_bind_wrong_class,
    nib_bind_no_direct_policy, nib_bind_no_ivar,
    nib_bind_ivar_unwritable, nib_bind_missing_method
};
struct nib_bind_result {
    enum nib_bind_status status;
    unsigned uid; /* object (class resolution), connector, or source item for an inline link */
    Ivar candidate; /* diagnostic only; never a write capability */
};

/* Input is a successful darwin_nib_startup_plan and its original archive.
 * Resolve all required classes before checking outlets. No class or instance
 * messages, allocations or writes to objects. A candidate Ivar implies neither
 * policy consent nor a safe writer. Publish out only on success; actions/lifecycle are separate gates.
 * Caller must keep runtime metadata stable through use and match ALL actual
 * object_getClass results to the exact planned classes before sending anything. */
struct nib_bind_result darwin_nib_preflight_outlets(const unsigned char *bytes, unsigned size,
    const struct darwin_nib_plan *plan, const struct nib_method_names *names, unsigned sections,
    struct nib_setters *out);

/* Same stable inputs and all-or-nothing publication as outlets. No action is
 * installed or invoked. A zero destination on a control action denotes late
 * responder routing: target=0, target_class=Nil, no method asserted until dispatch.
 * The current archive reader emits only explicit targets. Never translate an
 * unresolved nonzero target into nil. Hold both plans privately until both pass. */
struct nib_bind_result darwin_nib_preflight_actions(const unsigned char *bytes, unsigned size,
    const struct darwin_nib_plan *plan, const struct nib_method_names *names, unsigned sections,
    struct nib_actions *out);

/* Optional, deliberately separate from preflight: executes arbitrary class
 * code. Returns -1 if no ABI-compatible policy exists, 0 for NO, 1 for YES.
 * A YES never authorizes an untyped or ownership-incorrect ivar store. */
int darwin_nib_query_direct_policy(Class receiver);
#endif
