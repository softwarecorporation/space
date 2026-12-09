/* ARM ObjC1 object layout, not a launch service. No seat, window or event source. */
#include "darwin-armv6-objc1-record.h"

struct application { const struct cls *isa; unsigned flags, orientation; };
_Static_assert(sizeof(struct application)==12, "pre-SDK UIApplication instance prefix");
enum { interaction_shift = 13, interaction = 7u<<interaction_shift }; /* blockInteractionEvents:3 */
static id next(id self, const char *sel) { return 0; } /* standalone responder: end of chain */
static int orientation(struct application *app,const char *sel) { return app->orientation; }
static signed char ignores(struct application *app,const char *sel) { return !!(app->flags & interaction); }
static void set_ignores(struct application *app,const char *sel,signed char value) {
    app->flags=(app->flags & ~interaction) | (value ? 1u<<interaction_shift : 0);
}
LIST(responder_methods,1,METHOD("nextResponder","@",next));
LIST(application_methods,3,METHOD("orientation","i",orientation),METHOD("ignoresInteractionEvents","c",ignores),
     {"setIgnoresInteractionEvents:","v12@0:4c8",(imp)set_ignores});
static const struct cls responder_meta={&foundation_meta,&foundation_meta,"UIResponder",0,0x4002,48};
const struct cls uikit_responder={&responder_meta,&foundation_object,"UIResponder",0,0x4001,sizeof(id),0,&responder_methods};
static const struct cls app_meta={&foundation_meta,&responder_meta,"UIApplication",0,0x4002,48};
const struct cls uikit_application={&app_meta,&uikit_responder,"UIApplication",0,0x4001,sizeof(struct application),0,&application_methods};
