#include "darwin-keyed-plist.h"

#ifdef SPACE_NIB_STARTUP_PLAN
#include "darwin-nib-plan.h"
enum { plan_rows=1536, pk_data=nib_defaults+1, pk_array, pk_mut_array, pk_set,
       pk_outlet, pk_action, pk_local, pk_resource, pk_font, pk_button_source, pk_icc, pk_gray, pk_color,
       pk_dictionary, pk_corner, pk_header_cell, pk_sort, pk_nib, pk_pan, pk_proxy, pk_help, pk_cell_view, pk_binding,
       pk_options, pk_submit, pk_cancel, pk_box_title, pk_header_clip, pk_reuse_map,
       pk_string, pk_integer, pk_descriptor, pk_nil, pk_return, pk_bytes, pk_false, pk_wide, pk_backspace };
static unsigned plan_descriptor(struct nib_reader *r,unsigned ref);
#endif

static unsigned nib_object(struct nib_reader *r,unsigned uid)
{
    return nib_ref(r, r->objects, uid);
}

static unsigned instance_ref(struct nib_reader *r, unsigned obj, const char *field)
{
    return nib_resolve(r, nib_field(r, obj, field));
}

static int nib_array(struct nib_reader *r,unsigned array,struct nib_span *list)
{
    unsigned desc=nib_descriptor(r,array);
#ifdef SPACE_NIB_STARTUP_PLAN
    unsigned kind=plan_descriptor(r,desc);
    if (kind!=pk_array && kind!=pk_mut_array) return 0;
#else
    if (!nib_class(r,desc,"NSArray",0) && !nib_class(r,desc,"NSMutableArray","NSArray")) return 0;
#endif
    return nib_span(r,nib_field(r,array,"NS.objects"),10,list);
}

static int nib_connections(const unsigned char *bytes, unsigned size, struct nib_reader *r,
                           unsigned *owner, struct nib_span *connections, int application_owner)
{
    struct nib_span owner_name;
    unsigned archive;
    if (!keyed_envelope(bytes, size, r, &archive)) return 0;
    unsigned top = nib_field(r, archive, "$top");
    unsigned data = instance_ref(r,top,"IB.objectdata");
    unsigned root_uid = nib_uid(r, nib_field(r, data, "NSRoot"));
    unsigned root = nib_object(r,root_uid);
#ifdef SPACE_NIB_STARTUP_PLAN
    if (plan_descriptor(r,nib_descriptor(r,data))!=pk_data ||
        plan_descriptor(r,nib_descriptor(r,root))!=nib_custom) return 0;
#else
    if (!nib_class(r,nib_descriptor(r,data),"NSIBObjectData",0) ||
        !nib_class(r,nib_descriptor(r,root),"NSCustomObject",0)) return 0;
#endif
    if (!nib_span(r, instance_ref(r,root,"NSClassName"), 5, &owner_name) ||
        !owner_name.n || (application_owner && !nib_equal(owner_name, "NSApplication"))) return 0;
    if (!nib_array(r,instance_ref(r,data,"NSConnections"),connections) || connections->n > 512) return 0;
    *owner = root_uid;
    return 1;
}

static int nib_fields(struct nib_reader *r, unsigned ref, unsigned count)
{
    struct nib_span d;
    return nib_span(r, ref, 13, &d) && d.n == count;
}

static int nib_archive_fields(struct nib_reader *r,unsigned archive,unsigned top)
{
    struct nib_span font;
    return nib_fields(r,archive,4) && (nib_fields(r,top,1) || (nib_fields(r,top,2) &&
        nib_span(r,nib_field(r,top,"IB.systemFontUpdateVersion"),1,&font)));
}

static int nib_instance_fields(struct nib_reader *r, unsigned ref, unsigned count)
{
    return nib_fields(r, ref, count) && nib_fields(r, nib_descriptor(r, ref), 2);
}

static int nib_ownership_array(struct nib_reader *r, unsigned data, const char *key, unsigned uid)
{
    unsigned array = instance_ref(r,data,key);
    struct nib_span list;
    return nib_instance_fields(r, array, 2) && nib_array(r,array,&list) && list.n == 1 &&
        nib_uid(r, nib_ref(r, list, 0)) == uid;
}

/* Check the entire reachable graph. A keyed archive's UID table is not a
 * list of objects to instantiate. Unreferenced rows cannot add an outlet.
 * Conversely, don't ignore other roots, live objects, or per-object fields. */
static int nib_launch_shape(struct nib_reader *r, unsigned archive, struct nib_span links,
                            unsigned owner, unsigned delegate)
{
    unsigned top = nib_field(r, archive, "$top"), data = instance_ref(r,top,"IB.objectdata");
    unsigned array = instance_ref(r,data,"NSConnections");
    if (owner == delegate || links.n != 1 || !nib_archive_fields(r,archive,top) ||
        !nib_instance_fields(r, array, 2) || !nib_instance_fields(r, nib_object(r,owner), 2) ||
        !nib_instance_fields(r, nib_object(r,delegate), 2) ||
        !nib_instance_fields(r, nib_resolve(r, nib_ref(r, links, 0)), 4)) return 0;
    return nib_instance_fields(r, data, 3) || (nib_instance_fields(r, data, 5) &&
        nib_ownership_array(r, data, "NSObjectsKeys", delegate) &&
        nib_ownership_array(r, data, "NSObjectsValues", owner));
}

static unsigned nib_read_delegate(const unsigned char *bytes, unsigned size, char *name,
                                  unsigned capacity, int launching)
{
    struct nib_reader r;
    struct nib_span connections, found = {0, 0};
    unsigned root_uid, delegate_uid = 0;
    if (!name || !capacity || !nib_connections(bytes, size, &r, &root_uid, &connections, 1)) return 0;

    for (unsigned j = 0; j < connections.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, connections, j));
        unsigned desc = nib_descriptor(&r, c);
        if (nib_class(&r, desc, "NSNibControlConnector", "NSNibConnector")) continue;
        if (!nib_class(&r, desc, "NSNibOutletConnector", "NSNibConnector")) return 0;
        unsigned src = nib_uid(&r, nib_field(&r, c, "NSSource"));
        if (nib_object(&r,src) == NIB_BAD) return 0;
        if (src != root_uid) continue;
        struct nib_span label;
        if (!nib_span(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), 5, &label)) return 0;
        if (!nib_equal(label, "delegate")) continue;
        delegate_uid = nib_uid(&r, nib_field(&r, c, "NSDestination"));
        unsigned dest = nib_object(&r,delegate_uid);
        if (found.p || !nib_class(&r, nib_descriptor(&r, dest), "NSCustomObject", 0) ||
            !nib_span(&r, nib_resolve(&r, nib_field(&r, dest, "NSClassName")), 5, &found)) return 0;
    }
    if (!found.n || found.n > 255 || found.n >= capacity) return 0;
    if (launching && !nib_launch_shape(&r, nib_be(bytes + size - 16, 8), connections,
                                       root_uid, delegate_uid)) return 0;
    for (unsigned j = 0; j < found.n; ++j) {
        unsigned ch = found.p[j];
        if (!(ch == '_' || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (j && ch >= '0' && ch <= '9'))) return 0;
    }
    for (unsigned j = 0; j < found.n; ++j) name[j] = (char)found.p[j];
    name[found.n] = 0;
    return delegate_uid;
}

/* Inspection may return the delegate even when other archive objects aren't
 * supported. Startup must instead preflight all reachable objects/outlets. */
unsigned darwin_nib_delegate_object(const unsigned char *bytes, unsigned size, char *name, unsigned capacity)
{
    return nib_read_delegate(bytes, size, name, capacity, 0);
}

int darwin_nib_launch_delegate(const unsigned char *bytes, unsigned size, char *name, unsigned capacity)
{
    return nib_read_delegate(bytes, size, name, capacity, 1) != 0;
}

int darwin_nib_delegate(const unsigned char *bytes, unsigned size, char *name, unsigned capacity)
{
    return darwin_nib_delegate_object(bytes, size, name, capacity) != 0;
}

static unsigned nib_endpoint(struct nib_reader *r, unsigned connector, const char *field)
{
    unsigned uid = nib_uid(r, nib_field(r, connector, field));
    unsigned instance = nib_object(r,uid);
    struct nib_span name;
    if (!nib_span(r, nib_field(r, nib_descriptor(r, instance), "$classname"), 5, &name) || !name.n)
        return NIB_BAD;
    return uid;
}

/* Ordinary ASCII action selectors: a bare identifier, or colon-terminated
 * keyword components. This reader never registers or sends the selector. */
static int nib_selector(struct nib_span label)
{
    if (!label.n || label.n > 255) return 0;
    unsigned start = 1, keyword = 0;
    for (unsigned j = 0; j < label.n; ++j) {
        unsigned ch = label.p[j];
        if (ch == ':') {
            if (start) return 0;
            start = keyword = 1;
        } else {
            if (!(ch == '_' || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                  (!start && ch >= '0' && ch <= '9'))) return 0;
            start = 0;
        }
    }
    return !keyword || start;
}

/* Read the zero-based control connector (outlets do not count). Return 1
 * with a copied selector and keyed $objects UIDs, 0 past the end, or -1 for
 * malformed/unsupported input or insufficient space. No outputs on failure
 * or end. UIDs are local to these bytes: compare destination with owner to
 * identify File's Owner, not a class name or a reserved numeric constant. */
int darwin_nib_control(const unsigned char *bytes, unsigned size, unsigned index,
                       unsigned *source, unsigned *destination, unsigned *owner,
                       char *selector, unsigned capacity)
{
    struct nib_reader r;
    struct nib_span connections, found = {0, 0};
    unsigned root_uid, src_uid = 0, dst_uid = 0, ordinal = 0;
    if (!source || !destination || !owner || !selector || !capacity ||
        !nib_connections(bytes, size, &r, &root_uid, &connections, 0)) return -1;
    for (unsigned j = 0; j < connections.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, connections, j));
        unsigned desc = nib_descriptor(&r, c);
        if (nib_class(&r, desc, "NSNibOutletConnector", "NSNibConnector")) continue;
        if (!nib_class(&r, desc, "NSNibControlConnector", "NSNibConnector")) return -1;
        unsigned src = nib_endpoint(&r, c, "NSSource");
        unsigned dst = nib_endpoint(&r, c, "NSDestination");
        struct nib_span label;
        if (src == NIB_BAD || dst == NIB_BAD ||
            !nib_span(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), 5, &label) || !nib_selector(label)) return -1;
        if (ordinal++ == index) { found = label; src_uid = src; dst_uid = dst; }
    }
    if (!found.n) return 0;
    if (found.n >= capacity) return -1;
    for (unsigned j = 0; j < found.n; ++j) selector[j] = (char)found.p[j];
    selector[found.n] = 0;
    *source = src_uid;
    *destination = dst_uid;
    *owner = root_uid;
    return 1;
}

/* A client inspecting a selected command can opt into the menu projection.
 * Never use a partial projection as the NSApplicationMain launch preflight. */
#ifdef SPACE_NIB_MENU_PROJECTION
static int nib_text_copy(struct nib_span text, char *out, unsigned cap)
{
    if (text.n >= cap) return 0;
    for (unsigned i = 0; i < text.n; ++i) {
        if (text.p[i] < 32 || text.p[i] >= 127) return 0;
        out[i] = (char)text.p[i];
    }
    out[text.n] = 0;
    return 1;
}

#include "darwin-nib-menu.h"

static int nib_title(struct nib_reader *r, unsigned obj, char *out, unsigned cap)
{
    unsigned title = nib_resolve(r, nib_field(r, obj, "NSTitle"));
    struct nib_span text;
    if (!nib_span(r, title, 5, &text) &&
        (!nib_class(r, nib_descriptor(r, title), "NSLocalizableString", "NSString") ||
         !nib_span(r, nib_field(r, title, "NS.string"), 5, &text))) return 0;
    return nib_text_copy(text, out, cap);
}

int darwin_nib_menu_command(const unsigned char *bytes, unsigned size, const char *outlet,
                            const char *action, struct darwin_menu_command *out)
{
    struct nib_reader r;
    struct nib_span links, rows;
    unsigned owner, menu = 0, selected = 0, target = 0, index = 0;
    char name[256];
    if (!out || !outlet || !action || !nib_connections(bytes, size, &r, &owner, &links, 1)) return 0;
    unsigned delegate = darwin_nib_delegate_object(bytes, size, name, sizeof name);
    if (!delegate || delegate == owner) return 0;
    for (unsigned j = 0; j < links.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, links, j));
        if (!nib_class(&r, nib_descriptor(&r, c), "NSNibOutletConnector", "NSNibConnector") ||
            nib_uid(&r, nib_field(&r, c, "NSSource")) != delegate ||
            !nib_string(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), outlet)) continue;
        if (menu) return 0;
        menu = nib_uid(&r, nib_field(&r, c, "NSDestination"));
    }
    unsigned m = nib_object(&r,menu);
    if (!menu || !nib_class(&r, nib_descriptor(&r, m), "NSMenu", 0)) return 0;
    if (!nib_array(&r,instance_ref(&r,m,"NSMenuItems"),&rows) || rows.n > 64) return 0;
    unsigned members[64];
    for (unsigned i = 0; i < rows.n; ++i) {
        members[i] = nib_uid(&r, nib_ref(&r, rows, i));
        unsigned item = nib_object(&r,members[i]);
        if (!nib_class(&r, nib_descriptor(&r, item), "NSMenuItem", 0) ||
            nib_uid(&r, nib_field(&r, item, "NSMenu")) != menu) return 0;
        for (unsigned k = 0; k < i; ++k) if (members[k] == members[i]) return 0;
    }
    struct nib_span label = {0,0};
    unsigned char connected[64] = {0};
    for (unsigned j = 0; j < links.n; ++j) {
        unsigned c = nib_resolve(&r, nib_ref(&r, links, j));
        if (!nib_class(&r, nib_descriptor(&r, c), "NSNibControlConnector", "NSNibConnector")) continue;
        unsigned src = nib_uid(&r, nib_field(&r, c, "NSSource"));
        unsigned i = 0;
        while (i < rows.n && members[i] != src) ++i;
        if (i == rows.n) continue; /* e.g. a window button with the same action */
        if (connected[i]++) return 0; /* one target/action pair per menu item */
        struct nib_span sel;
        if (!nib_span(&r, nib_resolve(&r, nib_field(&r, c, "NSLabel")), 5, &sel) || !nib_selector(sel)) return 0;
        if (!nib_equal(sel, action)) continue;
        if (selected) return 0;
        selected = src;
        index = i;
        target = nib_uid(&r, nib_field(&r, c, "NSDestination"));
        label = sel;
    }
    if (!selected || (target != owner && target != delegate)) return 0;
    unsigned item = nib_object(&r,selected);
    struct nib_span key, fields;
    if (!nib_span(&r, item, 13, &fields)) return 0;
    for (unsigned j = 0; j < fields.n; ++j) {
        struct nib_span k;
        if (!nib_span(&r, nib_ref(&r, fields, j), 5, &k)) return 0;
        /* Visual metadata has no effect on programmatic action dispatch.
         * Don't project disabled items, separators, submenu owners or inline actions. */
        if (!nib_equal(k,"$class") && !nib_equal(k,"NSMenu") && !nib_equal(k,"NSTitle") &&
            !nib_equal(k,"NSKeyEquiv") && !nib_equal(k,"NSTag") && !nib_equal(k,"NSMnemonicLoc") &&
            !nib_equal(k,"NSOnImage") && !nib_equal(k,"NSMixedImage")) return 0;
    }
    if (!nib_title(&r, m, out->menu_title, sizeof out->menu_title) ||
        !nib_title(&r, item, out->item_title, sizeof out->item_title) ||
        !nib_span(&r, nib_resolve(&r, nib_field(&r, item, "NSKeyEquiv")), 5, &key) ||
        !nib_text_copy(key, out->key, sizeof out->key) || !nib_text_copy(label, out->action, sizeof out->action)) return 0;
    out->owner = owner; out->delegate = delegate; out->menu = menu; out->item = selected;
    out->target = target; out->source_index = index; out->source_count = rows.n;
    return 1;
}
#endif

#ifdef SPACE_NIB_STARTUP_PLAN

static unsigned instance_uid(struct nib_reader *r, unsigned obj, const char *field)
{
    return nib_uid(r, nib_field(r, obj, field));
}

/* Scan a bounded integer rect or size in NSArchiver's printed geometry.
 * Reject truncation, trailing bytes, fractions and negative extents. */
static int nib_geometry(struct nib_reader *r, unsigned ref, int size_only, struct nib_rect *rect)
{
    struct nib_span s;
    if (!nib_span(r, ref, 5, &s)) return 0;
    const char *pattern = size_only ? "{#, #}" : "{{#, #}, {#, #}}";
    int n[4] = {0,0,0,0};
    unsigned slot = size_only ? 2 : 0, i = 0;
    for (; *pattern; ++pattern) {
        if (*pattern == ' ') { while (i < s.n && s.p[i] == ' ') ++i; continue; }
        if (*pattern != '#') { if (i == s.n || s.p[i++] != (unsigned char)*pattern) return 0; continue; }
        int neg = i < s.n && s.p[i] == '-';
        if (neg) ++i;
        unsigned start = i;
        while (i < s.n && s.p[i] >= '0' && s.p[i] <= '9') {
            n[slot] = 10*n[slot] + s.p[i++] - '0';
            if (n[slot] > 32767) return 0;
        }
        if (start == i || (neg && slot >= 2)) return 0;
        if (neg) n[slot] = -n[slot];
        ++slot;
    }
    *rect = (struct nib_rect){n[0], n[1], n[2], n[3]};
    return i == s.n && rect->w && rect->h;
}

/* A trailing control byte selects a shared superclass chain. All chains
 * end in NSObject. Packed strings avoid RX pointer relocations. */
static const char plan_bases[]="NSView NSResponder\nNSControl NSView NSResponder\nNSActionCell NSCell\n";
static const char plan_chains[] =
    "NSCustomObject\nNSMenu\nNSMenuItem\nNSWindowTemplate\nNSView NSResponder\n"
    "NSTextField \2\nNSButton \2\nNSImageView \2\nNSTextFieldCell \3\n"
    "NSButtonCell \3\nNSImageCell NSCell\n"
    "NSSearchField NSTextField \2\nNSSearchFieldCell NSTextFieldCell \3\n"
    "NSBox \1\nNSPopUpButton NSButton \2\nNSClassSwapper\n"
    "NSPopUpButtonCell NSMenuItemCell NSButtonCell \3\n"
    "NSScrollView \1\nNSClipView \1\n"
    "NSOutlineView NSTableView \2\nNSTableHeaderView \1\n"
    "NSScroller \2\nNSTableColumn\nNSProgressIndicator \1\n"
    "NSTreeController NSObjectController NSController\nNSUserDefaultsController NSController\nNSIBObjectData\nNSArray\n"
    "NSMutableArray NSArray\nNSMutableSet NSSet\nNSNibOutletConnector NSNibConnector\n"
    "NSNibControlConnector NSNibConnector\nNSLocalizableString NSString\nNSCustomResource\nNSFont\nNSButtonImageSource\n"
    "NSMutableData NSData\nNSColorSpace\nNSColor\nNSMutableDictionary NSDictionary\n_NSCornerView \1\n"
    "NSTableHeaderCell NSTextFieldCell \3\nNSSortDescriptor\n"
    "NSNib\nNSPanGestureRecognizer NSGestureRecognizer\n_NSManagedProxy\nNSIBHelpConnector\n"
    "NSTableCellView \1\nNSNibBindingConnector NSNibConnector\nNSDictionary\n";

static const char *plan_line(const char *p,unsigned n)
{
    while (--n) { while (*p!='\n') ++p; ++p; }
    return p;
}
static int plan_word(struct nib_span s,const char *p,unsigned n)
{
    if (n!=s.n) return 0;
    for (unsigned i=0;i<n;++i) if (s.p[i]!=(unsigned char)p[i]) return 0;
    return 1;
}
static unsigned plan_descriptor(struct nib_reader *r,unsigned ref)
{
    struct nib_span name,chain;
    if (!nib_fields(r,ref,2) || !nib_span(r,nib_field(r,ref,"$classname"),5,&name) ||
        !nib_span(r,nib_field(r,ref,"$classes"),10,&chain)) return 0;
    for (unsigned k=nib_custom;k<=pk_options;++k) {
        const char *p=plan_line(plan_chains,k); unsigned i=0;
        for (;;) {
            if (*p<4) p=plan_line(plan_bases,*p);
            unsigned n=0; while (p[n]!=' ' && p[n]!='\n') ++n;
            struct nib_span s;
            if ((!i && !plan_word(name,p,n)) || !nib_span(r,nib_ref(r,chain,i++),5,&s) || !plan_word(s,p,n)) break;
            p+=n;
            if (*p++=='\n') {
                if (chain.n==i+1 && nib_string(r,nib_ref(r,chain,i),"NSObject")) return k;
                break;
            }
        }
    }
    return 0;
}

/* One dictionary schema per chain. ? = optional field. i/r/b/d/s are raw
 * plist scalars; L is a raw UID list. Remaining codes constrain keyed UIDs. */
/* Store shared prefixes once in the fixed-size AppKit image. Field names
 * imply the mandatory NS prefix except for private names starting with _. */
static const char shared_fields[] =
    "oCell SFrame bAllowsLogicalLayoutDirection oNextResponder oSuperview ivFlags 0NibTouchBar bEnabled\n"
    "iCellFlags iCellFlags2 SKeyEquivalent iPeriodicDelay iPeriodicInterval oTarget iButtonFlags iButtonFlags2 SAction\n"
    "oSuperview oNextResponder ivFlags 0NibTouchBar\n"
    "TContents oControlView FSupport iCellFlags iCellFlags2\n"
    "iCellFlags FSupport CBackgroundColor CTextColor TContents iCellFlags2\n"
    "oSource oDestination SLabel\n"
    "SFrame aSubviews 0NextResponder ivFlags 0NibTouchBar\n"
    "iAlign bAnimates iCellFlags iCellFlags2 iScale iStyle\n"
    "oSuperview oNextResponder ivFlags 0NibTouchBar SFrame aSubviews oNextKeyView oDocView bAutomaticallyAdjustsContentInsets\n";
#define PLAN_CONTROL "\1"
#define SEARCH_BUTTON "\2"
#define SCROLL_CHILD "\3"
#define CONTROL_CELL "\4"
#define TITLE_CELL "\5"
#define CONNECTOR "\6"
#define ROW_VIEW "\7"
#define IMAGE_CELL "\10"
#define CLIP_FIELDS "\11"
static const char plan_fields[] =
    "SClassName\n"
    "TTitle aMenuItems ?SName ?bNoAutoenable\n"
    "oMenu UTitle EKeyEquiv ROnImage RMixedImage iMnemonicLoc ?iTag ?bIsSeparator ?bIsDisabled "
        "?oSubmenu ?oTarget ?SAction ?iState ?iKeyEquivModMask ?RImage\n"
    "SWindowClass oWindowView SWindowRect SWindowTitle 0ViewClass NUserInterfaceItemIdentifier "
        "SMaxFullScreenContentSize SMaxSize SMinFullScreenContentSize SMinSize SScreenRect "
        "iWTFlags 2WindowBacking ?SWindowContentMaxSize SWindowContentMinSize bWindowIsRestorable "
        "?SFrameAutosaveName ?wWindowStyleMask ?YTitlebarAppearsTransparent ?2WindowTabbingMode\n"
    "aSubviews SFrameSize 0NextResponder 0NibTouchBar ivFlags ?YViewIsLayerTreeHost\n"
    PLAN_CONTROL "?SHuggingPriority iTextFieldAlignmentRectInsetsVersion\n"
    PLAN_CONTROL "?SHuggingPriority ?aSubviews\n" PLAN_CONTROL "SHuggingPriority bEditable mDragTypes\n"
    CONTROL_CELL "CBackgroundColor CTextColor ?bCharacterPickerEnabled\n"
    CONTROL_CELL "SAlternateContents ?AAlternateImage ?RNormalImage "
        "iButtonFlags iButtonFlags2 KKeyEquivalent iPeriodicDelay iPeriodicInterval\n"
    IMAGE_CELL "RContents\n"
    PLAN_CONTROL "bViewIsLayerTreeHost iTextFieldAlignmentRectInsetsVersion\n"
    CONTROL_CELL "CBackgroundColor CTextColor "
        "iTextBezelStyle dSearchFieldFlags bAutomaticTextCompletionStored iMaximumRecents SPlaceholderString "
        "BCancelButtonCell BSearchButtonCell\n"
    "SOffsets iBoxType bTransparent SFrame oSuperview ivFlags iBorderType oNextResponder "
        "iTitlePosition HTitleCell aSubviews 0NibTouchBar SHuggingPriority\n"
    PLAN_CONTROL "aSubviews\n"
    PLAN_CONTROL "aSubviews SClassName SOriginalClassName\n"
    "oControlView oMenu MMenuItem ?iSelectedIndex FSupport SAlternateContents FAlternateImage SKeyEquivalent "
        "iCellFlags iCellFlags2 iButtonFlags iButtonFlags2 iPeriodicDelay iPeriodicInterval iPreferredEdge "
        "iArrowPosition bAltersState bUsesItemFromMenu bMenuItemRespectAlignment\n"
    SCROLL_CHILD "SFrame aSubviews oNextKeyView oContentView hHeaderClipView cCornerView "
        "oHScroller oVScroller isFlags dScrollAmts rMagnification rMaxMagnification rMinMagnification bViewIsLayerTreeHost ?aGestureRecognizers\n"
    CLIP_FIELDS "SBounds icvFlags bViewIsLayerTreeHost\n"
    SCROLL_CHILD "SFrameSize aSubviews oHeaderView cCornerView iTvFlags bViewIsLayerTreeHost "
        "bControlAllowsExpansionToolTips iColumnAutoresizingStyle bAllowsLogicalLayoutDirection "
        "iDraggingSourceMaskForNonLocal iTableViewDraggingDestinationStyle rIntercellSpacingHeight "
        "rRowHeight iDraggingSourceMaskForLocal rIntercellSpacingWidth iTableViewGroupRowStyle "
        "bAllowsTypeSelect bOutineViewStronglyReferencesItems ?aTableColumns ?DTableViewArchivedReusableViewsKey "
        "?CBackgroundColor ?CGridColor ?ZDelegate ?ZDataSource\n"
    "hSuperview hNextResponder ivFlags 0NibTouchBar SFrameSize SReuseIdentifierKey oTableView\n"
    SCROLL_CHILD "SFrame SAction ?isFlags bAllowsLogicalLayoutDirection oControlTarget oTarget SControlAction\n"
    "oTableView oDataCell tHeaderCell rMaxWidth iResizingMask bIsResizeable "
        "qSortDescriptorPrototype rWidth rMinWidth SIdentifier\n"
    SCROLL_CHILD "SFrame ipiFlags SHuggingPriority rMaxValue bViewIsLayerTreeHost\n"
    "YSelectsInsertedObjects P_NSManagedProxy YAvoidsEmptySelection aDeclaredKeys STreeContentChildrenKey YPreservesSelection\n"
    "YSharedInstance\n"
    "oRoot aConnections aObjectsKeys aObjectsValues aOidsKeys aOidsValues VVisibleWindows "
        "aAccessibilityConnectors aAccessibilityOidsKeys aAccessibilityOidsValues\n"
    "L.objects\nL.objects\nL.objects\n"
    CONNECTOR "\n" "oSource ?oDestination SLabel\n"
    "s.string SDev SKey\nSClassName SResourceName\nSName rSize ifFlags\n"
    "SImageName\np.data\n9ID zModel IICC\n"
    "iColorSpace ?SCatalogName ?SColorName ?CColor ?dWhite ?dComponents ?GCustomColorSpace ?dRGB\n"
    "L.keys L.objects\n"
    SCROLL_CHILD "SFrameSize\n"
    TITLE_CELL "\n"
    "SSelector bAscending SKey\n"
    "aNibFileSoundBlobs 0NibFileImages bNibFileIsKeyed bNibFileUseParentBundle "
        "XNibFileData aNibFileImageBlobs 0NibFileSounds\n"
    "1GestureRecognizer.allowedTouchTypes SGestureRecognizer.action oGestureRecognizer.target "
        "1PanGestureRecognizer.numberOfTouchesRequired zPanGestureRecognizer.buttonMask\n"
    "\n" /* The private managed proxy contains only its class reference. */
    "oDestination SFile SMarker\n"
    ROW_VIEW "SReuseIdentifierKey\n"
    CONNECTOR "iNibBindingConnectorVersion SKeyPath SBinding ?OOptions\n"
    "e.keys f.objects\n"
    SEARCH_BUTTON "SContents\n" SEARCH_BUTTON "aAccessibilityOverriddenAttributes\n"
    TITLE_CELL "\n"
    CLIP_FIELDS "\nL.keys L.objects\n";
#undef TITLE_CELL
#undef CONNECTOR
#undef CLIP_FIELDS
#undef CONTROL_CELL
#undef SCROLL_CHILD
#undef SEARCH_BUTTON

struct plan_reader {
    struct nib_reader r;
    unsigned short prototype, image, text, picture;
    unsigned char kind[plan_rows];
    /* Classification, traversal and ownership never need each other's scratch. */
    union {
        unsigned char desc_kind[plan_rows];
        unsigned char visit[plan_rows];
        unsigned char slot[plan_rows];
    };
};
_Static_assert(sizeof(struct plan_reader)<=3120,"guest reader scratch budget");
_Static_assert(nib_plan_objects<=255 && plan_rows<=65536,"one-byte slots and two-byte UIDs");
static int plan_text(struct nib_reader *r,unsigned ref,struct nib_plan_text *out)
{
    struct nib_span s;
    if (!nib_span(r,ref,5,&s) || s.n>255) return 0;
    for (unsigned i=0;i<s.n;++i) if (s.p[i]<32 || s.p[i]>126) return 0;
    *out=(struct nib_plan_text){(unsigned)(s.p-r->bytes),s.n}; return 1;
}
int darwin_nib_title_utf8(const unsigned char *bytes,unsigned units,char out[256])
{
    unsigned n=0;
    for (unsigned i=0;i<units;++i) {
        unsigned c=nib_be(bytes+2*i,2);
        if (c<32 || (c>=127 && c<160)) return 0;
        if (c>=0xd800 && c<=0xdfff) {
            if (c>=0xdc00 || ++i==units) return 0;
            unsigned low=nib_be(bytes+2*i,2)-0xdc00;
            if (low>=1024) return 0;
            c=0x10000+((c-0xd800)<<10)+low;
        }
        unsigned tails=c<128 ? 0 : c<2048 ? 1 : c<65536 ? 2 : 3;
        if (n+tails>=255) return 0;
        unsigned first=n;
        n+=tails+1;
        for (unsigned j=n-1;j>first;--j) {
            out[j]=0x80|(c&63);
            c>>=6;
        }
        out[first]=c | (unsigned char)"\0\xc0\xe0\xf0"[tails];
    }
    out[n]=0;
    return 1;
}

static int plan_list(struct nib_reader *r,unsigned obj,const char *field,struct nib_span *list)
{
    unsigned a=instance_ref(r,obj,field);
    return nib_span(r,nib_field(r,a,"NS.objects"),10,list);
}

static int plan_classify(struct plan_reader *p,int nested)
{
    struct nib_reader *r=&p->r;
    unsigned blobs=0,nibs=0,maps=0,defaults=0;
    p->kind[0]=pk_nil;
    for (unsigned u=1;u<r->objects.n;++u) {
        unsigned obj=nib_object(r,u);
        if (obj==NIB_BAD) return 0;
        unsigned marker=r->bytes[nib_offset(r,obj)]>>4;
        struct nib_plan_text text; struct nib_span s;
        if (marker==5 && plan_text(r,obj,&text)) p->kind[u]=pk_string;
        else if (marker==5 && nib_string(r,obj,"\r")) p->kind[u]=pk_return;
        else if (!nested && marker==5 && nib_string(r,obj,"\b")) p->kind[u]=pk_backspace;
        else if (!nested && marker==6) p->kind[u]=pk_wide;
        else if (marker==1 && nib_span(r,obj,1,&s)) p->kind[u]=pk_integer;
        else if (!nested && r->bytes[nib_offset(r,obj)]==8) p->kind[u]=pk_false;
        else if (marker==4 && !nested && nib_span(r,obj,4,&s) && s.n<=65536 && !blobs++) p->kind[u]=pk_bytes;
        else if (marker!=13) return 0;
        else if (nib_field(r,obj,"$classname")!=NIB_BAD) {
            if (!(p->desc_kind[u]=plan_descriptor(r,obj))) return 0;
            p->kind[u]=pk_descriptor;
        }
    }
    for (unsigned u=1;u<r->objects.n;++u) if (!p->kind[u]) {
        unsigned desc=instance_uid(r,nib_object(r,u),"$class");
        if (desc==NIB_BAD || !(p->kind[u]=p->desc_kind[desc])) return 0;
        unsigned k=p->kind[u];
        if (nested) {
            if (k!=nib_custom && k!=nib_image && k!=nib_text && k!=nib_image_cell && k!=nib_text_cell &&
                k!=pk_cell_view && k!=pk_binding && k!=pk_font && (k<pk_data || k>pk_outlet) &&
                (k<pk_icc || k>pk_color)) return 0;
        }
        if (k==pk_cell_view) {
            struct nib_span views;
            unsigned root=nib_object(r,u);
            if (p->prototype || !plan_list(r,root,"NSSubviews",&views) || views.n!=2) return 0;
            p->prototype=u;
            p->image=nib_uid(r,nib_ref(r,views,0));
            p->text=nib_uid(r,nib_ref(r,views,1));
            p->picture=instance_uid(r,nib_object(r,p->image),"NSCell");
        }
        if (k==pk_nib) ++nibs;
        if (k==nib_defaults && ++defaults>1) return 0;
    }
    /* Internal buttons are values of one search cell, never owned controls
     * or endpoints. Reject aliases before following their back references. */
    for (unsigned u=1;u<r->objects.n;++u) if (p->kind[u]==nib_search_cell) {
        unsigned obj=nib_object(r,u);
        for (unsigned k=pk_submit;k<=pk_cancel;++k) {
            unsigned v=instance_uid(r,obj,k==pk_submit ? "NSSearchButtonCell" : "NSCancelButtonCell");
            if (v>=r->objects.n || p->kind[v]!=nib_button_cell || instance_uid(r,nib_object(r,v),"NSTarget")!=u) return 0;
            p->kind[v]=k;
        }
    } else if (p->kind[u]==nib_separator) {
        /* Separators may share an unowned title cell. It has no control view. */
        unsigned v=instance_uid(r,nib_object(r,u),"NSTitleCell");
        if (v>=r->objects.n || (p->kind[v]!=nib_text_cell && p->kind[v]!=pk_box_title)) return 0;
        p->kind[v]=pk_box_title;
    } else if (p->kind[u]==nib_scroll) {
        /* The header clip is a private visual parent, not an editor object. */
        unsigned clip=instance_uid(r,nib_object(r,u),"NSHeaderClipView");
        if (clip>=r->objects.n || p->kind[clip]!=nib_clip) return 0;
        p->kind[clip]=pk_header_clip;
    } else if (p->kind[u]==nib_outline) {
        unsigned obj=nib_object(r,u);
        if (nib_field(r,obj,"NSTableViewArchivedReusableViewsKey")==NIB_BAD) continue;
        unsigned map=instance_uid(r,obj,"NSTableViewArchivedReusableViewsKey");
        if (map>=r->objects.n || p->kind[map]!=pk_dictionary) return 0;
        p->kind[map]=pk_reuse_map;
        ++maps;
    }
    if (p->prototype && (p->image>=r->objects.n || p->kind[p->image]!=nib_image ||
        p->text>=r->objects.n || p->kind[p->text]!=nib_text ||
        p->picture>=r->objects.n || p->kind[p->picture]!=nib_image_cell)) return 0;
    return maps==nibs && nibs==blobs;
}
enum { plan_unseen, plan_pending, plan_done };
static int plan_enqueue(struct plan_reader *p,unsigned uid)
{
    if (uid>=p->r.objects.n) return 0;
    if (p->visit[uid]==plan_unseen) p->visit[uid]=plan_pending;
    return 1;
}
static int plan_owned(unsigned k) { return (k>=nib_custom && k<=nib_defaults) || k==pk_cell_view; }
static int plan_value(struct plan_reader *p,unsigned ref,char type)
{
    struct nib_reader *r=&p->r; struct nib_span s; struct nib_plan_text text;
    if (ref==NIB_BAD) return 0;
    unsigned marker=r->bytes[nib_offset(r,ref)];
    switch (type) {
    case 'i': return nib_span(r,ref,1,&s);
    case 'r': return nib_span(r,ref,2,&s) && (s.n==4 || s.n==8);
    case 'b': return marker==8 || marker==9;
    case 'Y': return marker==9;
    case 'd': return nib_span(r,ref,4,&s) && s.n && s.n<=64;
    case 'w': /* titled, closable, miniaturizable and resizable */
    case '9': case '1': case '2': case 'z':
        return nib_span(r,ref,1,&s) && nib_be(s.p,s.n)==(type=='w' ? 15u : type=='z' ? 0u : (unsigned)(type-'0'));
    case 'p':
        /* Opaque gray display metadata. No ICC tag is dereferenced or executed. */
        return nib_span(r,ref,4,&s) && s.n>=132 && s.n<=65536 && nib_be(s.p,4)==s.n &&
            nib_equal((struct nib_span){s.p+12,12},"mntrGRAYXYZ ") &&
            nib_equal((struct nib_span){s.p+36,4},"acsp") && nib_be(s.p+128,4)<=(s.n-132)/12;
    case 's': return plan_text(r,ref,&text);
    /* A false conditional-enable option leaves menu validation in charge.
     * Allow a shared Boolean UID, never an integer or arbitrary dictionary. */
    case 'e': case 'f': {
        if (!nib_span(r,ref,10,&s) || s.n!=1) return 0;
        unsigned item=nib_uid(r,nib_ref(r,s,0));
        return plan_enqueue(p,item) && (type=='f' ? p->kind[item]==pk_false :
            nib_string(r,nib_object(r,item),"NSConditionallySetsEnabled"));
    }
    case 'L':
        if (!nib_span(r,ref,10,&s) || s.n>plan_rows) return 0;
        for (unsigned i=0;i<s.n;++i) {
            unsigned item=nib_uid(r,nib_ref(r,s,i));
            if (!plan_enqueue(p,item) || p->kind[item]==pk_proxy || p->kind[item]>=pk_false || p->kind[item]==pk_options) return 0;
        }
        return 1;
    }
    if (!nib_span(r,ref,8,&s)) return 0;
    unsigned u=nib_be(s.p,s.n);
    if (type=='P' && (u>=r->objects.n || p->visit[u]!=plan_unseen)) return 0;
    if (!plan_enqueue(p,u)) return 0;
    unsigned k=p->kind[u];
    switch (type) {
    case '0': return !u;
    case 'Z': return k==pk_string && nib_string(r,nib_object(r,u),"$null");
    case 'N': return !u || k==pk_string;
    case 'M': return !u || k==nib_item;
    case 'm': /* Drag types, even if a set is referenced by several fields. */
        if (k!=pk_set || !nib_span(r,nib_field(r,nib_object(r,u),"NS.objects"),10,&s) || s.n>plan_rows) return 0;
        for (unsigned i=0;i<s.n;++i) {
            unsigned v=nib_uid(r,nib_ref(r,s,i));
            if (v>=r->objects.n || p->kind[v]!=pk_string) return 0;
        }
        return 1;
    case 'o': return plan_owned(k);
    case 'a': return k==pk_mut_array || k==pk_array;
    case 'U': if (k==pk_wide) return 1; /* fall through */
    case 'T': return k==pk_local || k==pk_string;
    case 'E': return k==pk_string || k==pk_backspace;
    case 'K': return k==pk_string || k==pk_return;
    case 'A': return k==pk_font || k==pk_button_source;
    case 'B': return k==pk_submit || k==pk_cancel;
    }
    static const unsigned char exact[] = {
        ['V']=pk_set, ['S']=pk_string, ['F']=pk_font, ['R']=pk_resource,
        ['C']=pk_color, ['G']=pk_gray, ['I']=pk_icc, ['H']=pk_box_title,
        ['h']=pk_header_clip, ['c']=pk_corner, ['t']=pk_header_cell, ['q']=pk_sort,
        ['D']=pk_reuse_map, ['X']=pk_bytes, ['P']=pk_proxy, ['O']=pk_options
    };
    return (unsigned)type<sizeof exact && exact[(unsigned)type]==k;
}
static int plan_dictionary(struct plan_reader *p,unsigned u,int nested)
{
    struct nib_reader *r=&p->r; unsigned obj=nib_object(r,u);
    struct nib_span d;
    if (!nib_span(r,obj,13,&d) || d.n>32 || !plan_enqueue(p,instance_uid(r,obj,"$class"))) return 0;
    struct nib_span values={d.p+d.n*r->ref_width,d.n};
    unsigned used=0; const char *schema=plan_line(plan_fields,p->kind[u]);
    if (!nested && u==p->prototype) schema=ROW_VIEW "\n";
    if (u==p->image) schema=PLAN_CONTROL "SHuggingPriority bEditable mDragTypes 0PlaceholderImage aSubviews\n";
    if (u==p->text) schema=PLAN_CONTROL "SAntiCompressionPriority iTextFieldAlignmentRectInsetsVersion\n";
#undef PLAN_CONTROL
    if (u==p->picture) schema=IMAGE_CELL "\n";
#undef IMAGE_CELL
#undef ROW_VIEW
    const char *suffix=0;
    if (*schema>=1 && *schema<=9) {
        suffix=schema+1;
        schema=plan_line(shared_fields,*schema);
    }
    for (;;) {
        if (*schema=='\n') {
            if (!suffix || *suffix=='\n') break;
            schema=suffix; suffix=0;
        }
        int optional=*schema=='?'; schema+=optional;
        char type=*schema++; unsigned n=0,found=0;
        while (schema[n]!=' ' && schema[n]!='\n') ++n;
        for (unsigned j=0;j<d.n;++j) {
            struct nib_span key;
            if (!nib_span(r,nib_ref(r,d,j),5,&key)) return 0;
            if (*schema!='_') {
                if (key.n<2 || key.p[0]!='N' || key.p[1]!='S') continue;
                key.p+=2; key.n-=2;
            }
            if (!plan_word(key,schema,n)) continue;
            if (found++ || !plan_value(p,nib_ref(r,values,j),type)) return 0;
            ++used;
        }
        if (!optional && !found) return 0;
        schema+=n; if (*schema==' ') ++schema;
    }
    return used+1==d.n; /* the other key is exactly one $class */
}
static int plan_graph(struct plan_reader *p,unsigned data,int nested)
{
    if (!plan_classify(p,nested)) return 0;
    unsigned rows=p->r.objects.n;
    for (unsigned u=0;u<rows;++u) p->visit[u]=plan_unseen;
    if (!plan_enqueue(p,data)) return 0;
    /* Backward edges may need another sweep. Each productive sweep consumes
     * at least one row, and no dictionary is parsed twice, even in cycles. */
    unsigned reached=0, before;
    do {
        before=reached;
        for (unsigned u=0;u<rows;++u) if (p->visit[u]==plan_pending) {
            p->visit[u]=plan_done;
            ++reached;
            if (p->kind[u]<=pk_reuse_map && !plan_dictionary(p,u,nested)) return 0;
        }
    } while (before!=reached);
    if (reached!=rows) return 0; /* closed profile, no detached rows */
    for (unsigned u=0;u<rows;++u) p->slot[u]=0;
    return 1;
}

static unsigned plan_member(struct nib_reader *r,struct nib_span a,unsigned i)
{
    return nib_uid(r,nib_ref(r,a,i));
}
static int plan_empty(struct nib_reader *r,unsigned obj,const char *field)
{
    struct nib_span a;
    return plan_list(r,obj,field,&a) && !a.n;
}
static int plan_bool(struct nib_reader *r,unsigned obj,const char *field)
{
    unsigned v=nib_field(r,obj,field);
    return v!=NIB_BAD && r->bytes[nib_offset(r,v)]==9;
}
static int plan_int(struct nib_reader *r,unsigned ref,int *v)
{
    struct nib_span s;
    if (!nib_span(r,ref,1,&s)) return 0;
    if (s.n==8) {
        unsigned hi=nib_be(s.p,4),lo=nib_be(s.p+4,4);
        if ((hi || lo>0x7fffffff) && (hi!=NIB_BAD || lo<=0x7fffffff)) return 0;
        *v=(int)lo;
    } else {
        unsigned n=nib_be(s.p,s.n);
        if (n>0x7fffffff) return 0;
        *v=(int)n;
    }
    return 1;
}
static int plan_string_field(struct nib_reader *r,unsigned obj,const char *field,struct nib_plan_text *t)
{
    unsigned v=instance_ref(r,obj,field);
    if (plan_text(r,v,t)) return 1;
    return plan_text(r,nib_field(r,v,"NS.string"),t);
}
static struct nib_span plan_slice(struct nib_reader *r,struct nib_plan_text t)
{
    return (struct nib_span){r->bytes+t.off,t.len};
}
static int plan_identifier(struct nib_span s)
{
    return nib_selector(s) && s.p[s.n-1]!=':';
}
static int plan_image_name(struct nib_reader *r,unsigned obj,const char *field,struct nib_plan_text *t)
{
    unsigned image=instance_ref(r,obj,field);
    return nib_string(r,instance_ref(r,image,"NSClassName"),"NSImage") &&
        plan_string_field(r,image,"NSResourceName",t) && t->len;
}

/* Both pair tables have different purposes: ownership keys/values are
 * object -> parent; OID keys/values are object (or connector) -> editor ID.
 * Never confuse either kind of ID with a position in NS.objects. */
static int plan_ownership(struct plan_reader *p,unsigned data,struct darwin_nib_plan *q)
{
    struct nib_reader *r=&p->r; struct nib_span keys,values;
    if (!plan_list(r,data,"NSObjectsKeys",&keys) || !plan_list(r,data,"NSObjectsValues",&values) ||
        keys.n!=values.n || keys.n>=nib_plan_objects) return 0;
    for (unsigned i=0;i<=keys.n;++i) {
        unsigned uid=i ? plan_member(r,keys,i-1) : q->owner;
        unsigned parent=i ? plan_member(r,values,i-1) : 0;
        if (uid>=r->objects.n || parent>=r->objects.n || !plan_owned(p->kind[uid]) ||
            (i && !plan_owned(p->kind[parent])) || p->slot[uid]) return 0;
        p->slot[uid]=i+1;
        q->objects[i]=(struct nib_plan_object){.uid=uid,.parent=parent,.kind=p->kind[uid],.ordinal=NIB_BAD};
    }
    q->object_count=keys.n+1;
    struct nib_span visible;
    if (!plan_list(r,data,"NSVisibleWindows",&visible) || visible.n>q->object_count) return 0;
    for (unsigned i=0;i<visible.n;++i) {
        unsigned u=plan_member(r,visible,i);
        if (u>=r->objects.n || !p->slot[u] || p->kind[u]!=nib_window_template) return 0;
        struct nib_plan_object *window=&q->objects[p->slot[u]-1];
        if (window->flags&nib_plan_visible) return 0;
        window->flags|=nib_plan_visible;
    }
    for (unsigned u=1;u<r->objects.n;++u) {
        if (plan_owned(p->kind[u]) && !p->slot[u]) return 0;
        unsigned v=u;
        for (unsigned step=0;p->slot[v] && v!=q->owner;++step) {
            if (step>=q->object_count) return 0;
            v=q->objects[p->slot[v]-1].parent;
        }
    }
    return 1;
}
static int plan_oids(struct plan_reader *p,unsigned data,struct nib_span links,struct darwin_nib_plan *q)
{
    struct nib_reader *r=&p->r; struct nib_span keys,values;
    /* Keep the full slot byte for object indices. OID keys are archive UIDs. */
    unsigned char listed[(plan_rows+7)/8]={0};
    int ids[nib_plan_objects+nib_plan_links];
    if (links.n>nib_plan_links || !plan_list(r,data,"NSOidsKeys",&keys) ||
        !plan_list(r,data,"NSOidsValues",&values) || keys.n!=q->object_count+links.n || keys.n!=values.n) return 0;
    for (unsigned i=0;i<keys.n;++i) {
        unsigned u=plan_member(r,keys,i),v=plan_member(r,values,i);
        if (u>=r->objects.n || v>=r->objects.n || (listed[u/8]&(1u<<(u%8))) || p->kind[v]!=pk_integer ||
            !plan_int(r,nib_object(r,v),&ids[i]) || ids[i]<=0 ||
            (!p->slot[u] && p->kind[u]!=pk_outlet && p->kind[u]!=pk_action && p->kind[u]!=pk_binding && p->kind[u]!=pk_help)) return 0;
        listed[u/8]|=1u<<(u%8);
        for (unsigned j=0;j<i;++j) if (ids[j]==ids[i]) return 0;
    }
    for (unsigned i=0;i<q->object_count;++i) {
        unsigned u=q->objects[i].uid;
        if (!(listed[u/8]&(1u<<(u%8)))) return 0;
    }
    for (unsigned i=0;i<links.n;++i) {
        unsigned u=plan_member(r,links,i);
        if (u>=r->objects.n || p->slot[u] || !(listed[u/8]&(1u<<(u%8)))) return 0;
        listed[u/8]&=~(1u<<(u%8));
    }
    return 1;
}
static int plan_children(struct plan_reader *p,unsigned obj,struct nib_plan_object *parent,const char *field,
                         struct darwin_nib_plan *q)
{
    struct nib_span list;
    if (!plan_list(&p->r,obj,field,&list) || list.n>q->object_count) return 0;
    for (unsigned i=0;i<list.n;++i) {
        unsigned u=plan_member(&p->r,list,i);
        if (u>=p->r.objects.n || !p->slot[u]) return 0;
        struct nib_plan_object *c=&q->objects[p->slot[u]-1];
        int subview=(c->kind>=nib_text && c->kind<=nib_image) || c->kind==nib_search ||
            c->kind==nib_separator || c->kind==nib_popup || c->kind==nib_popup_subclass || c->kind==nib_scroll || c->kind==nib_progress;
        if (c->parent!=parent->uid || c->ordinal!=NIB_BAD ||
            (parent->kind==nib_view ? !subview : c->kind!=nib_item)) return 0;
        c->ordinal=i;
    }
    return 1;
}
static int plan_link(struct plan_reader *p,struct darwin_nib_plan *q,unsigned uid,unsigned kind,
                     unsigned src,unsigned dst,struct nib_plan_text label)
{
    if (src>=p->r.objects.n || !p->slot[src] || q->link_count>=nib_plan_links) return 0;
    if (kind==nib_action && dst==NIB_BAD && p->kind[src]==nib_item) dst=0;
    else if (dst>=p->r.objects.n || !p->slot[dst]) return 0;
    struct nib_span s=plan_slice(&p->r,label);
    if (kind==nib_outlet) {
        if (!plan_identifier(s)) return 0;
        if (p->kind[src]==nib_tree) {
            if (!nib_equal(s,"content") || p->kind[dst]!=nib_custom || dst==q->owner) return 0;
        } else if ((p->kind[src]==nib_popup || p->kind[src]==nib_header || p->kind[src]==nib_outline) && nib_equal(s,"menu")) {
            if (p->kind[dst]!=nib_menu ||
                p->kind[q->objects[p->slot[dst]-1].parent]==nib_popup_cell) return 0;
        } else if (p->kind[src]==nib_outline) {
            if ((!nib_equal(s,"delegate") && !nib_equal(s,"dataSource")) ||
                p->kind[dst]!=nib_custom || dst==q->owner) return 0;
        } else if (p->kind[src]==nib_search && nib_equal(s,"searchMenuTemplate")) {
            if (p->kind[dst]!=nib_menu || q->objects[p->slot[dst]-1].parent!=q->owner) return 0;
        } else if (p->kind[src]==nib_window_template && nib_equal(s,"initialFirstResponder")) {
            const struct nib_plan_object *field=&q->objects[p->slot[dst]-1];
            if (field->kind!=nib_search || (field->flags&nib_plan_disabled) ||
                q->objects[p->slot[field->parent]-1].parent!=src) return 0;
        } else if (src==q->owner || p->kind[src]==nib_menu || p->kind[src]==nib_window_template ||
                   p->kind[src]==nib_search || p->kind[src]==nib_popup_subclass) {
            if (!nib_equal(s,"delegate") || p->kind[dst]!=nib_custom || dst==q->owner) return 0;
            if (src==q->owner) q->delegate=dst;
        } else if (p->kind[src]!=nib_custom) return 0;
    } else {
        if (!nib_selector(s) || s.p[s.n-1]!=':') return 0;
        for (unsigned j=0;j+1<s.n;++j) if (s.p[j]==':') return 0;
        if (kind==nib_action) {
            if (p->kind[src]!=nib_item && p->kind[src]!=nib_button_view &&
                p->kind[src]!=nib_button_cell && p->kind[src]!=nib_search) return 0;
            if (dst && p->kind[dst]!=nib_custom && !(p->kind[src]==nib_item &&
                p->kind[dst]==nib_button_view && nib_equal(s,"performClick:"))) return 0;
        }
    }
    unsigned control=p->kind[src]==nib_button_cell ? q->objects[p->slot[src]-1].parent : src;
    for (unsigned i=0;i<q->link_count;++i) {
        struct nib_plan_link *l=&q->links[i];
        if (kind==nib_outlet && l->kind==nib_outlet && l->source==src &&
            plan_word(s,(const char *)p->r.bytes+l->label.off,l->label.len)) return 0;
        unsigned other=l->source;
        if (p->kind[other]==nib_button_cell) other=q->objects[p->slot[other]-1].parent;
        if (kind!=nib_outlet && l->kind!=nib_outlet && control==other) return 0;
    }
    q->links[q->link_count++]=(struct nib_plan_link){uid,kind,src,dst,label}; return 1;
}

static int plan_int_is(struct nib_reader *r,unsigned obj,const char *key,int expected)
{
    int value;
    return plan_int(r,nib_field(r,obj,key),&value) && value==expected;
}

static int visual_parent(struct nib_reader *r,unsigned obj,unsigned parent)
{
    return instance_uid(r,obj,"NSSuperview")==parent && instance_uid(r,obj,"NSNextResponder")==parent;
}

/* A scroll view owns both scrollers and the header, but the private header
 * clip occupies the header's position in NSSubviews. Neither private view
 * gets a slot, an outlet or an action. */
static int plan_scroll(struct plan_reader *p,struct darwin_nib_plan *q,unsigned obj,unsigned uid)
{
    struct nib_reader *r=&p->r;
    struct nib_span children;
    if (!plan_list(r,obj,"NSSubviews",&children) || children.n!=5) return 0;
    if (nib_field(r,obj,"NSGestureRecognizers")!=NIB_BAD) {
        struct nib_span gestures;
        if (!plan_list(r,obj,"NSGestureRecognizers",&gestures) || gestures.n!=1) return 0;
        unsigned u=plan_member(r,gestures,0),pan=nib_object(r,u);
        if (u>=r->objects.n || p->kind[u]!=pk_pan || instance_uid(r,pan,"NSGestureRecognizer.target")!=uid ||
            !nib_string(r,instance_ref(r,pan,"NSGestureRecognizer.action"),"_panWithGestureRecognizer:")) return 0;
    }
    unsigned content=instance_uid(r,obj,"NSContentView"),clip=instance_uid(r,obj,"NSHeaderClipView");
    unsigned corner=instance_uid(r,obj,"NSCornerView");
    struct nib_plan_object *scroll=&q->objects[p->slot[uid]-1];
    unsigned views[]={content,clip,instance_uid(r,obj,"NSHScroller"),corner,instance_uid(r,obj,"NSVScroller")};
    const unsigned char kinds[]={nib_clip,pk_header_clip,nib_scroller,pk_corner,nib_scroller};
    if (instance_uid(r,obj,"NSNextKeyView")!=content) return 0;
    unsigned docs[2];
    for (unsigned i=0;i<5;++i) {
        unsigned v=views[i];
        if (v>=r->objects.n || p->kind[v]!=kinds[i] || plan_member(r,children,i)!=v) return 0;
        unsigned child=nib_object(r,v);
        if (!visual_parent(r,child,uid)) return 0;
        if (p->slot[v]) {
            struct nib_plan_object *part=&q->objects[p->slot[v]-1];
            if (part->parent!=uid || part->ordinal!=NIB_BAD) return 0;
            part->ordinal=i;
        }
        struct nib_rect bounds;
        if (i==3) {
            if (!nib_geometry(r,instance_ref(r,child,"NSFrameSize"),1,&bounds)) return 0;
            scroll->corner_width=bounds.w;
            scroll->corner_height=bounds.h;
        } else if (i<2) {
            struct nib_span list;
            unsigned doc=instance_uid(r,child,"NSDocView");
            if (doc>=r->objects.n || p->kind[doc]!=(i ? nib_header : nib_outline) ||
                !plan_list(r,child,"NSSubviews",&list) || list.n!=1 || plan_member(r,list,0)!=doc ||
                instance_uid(r,child,"NSNextKeyView")!=doc || !visual_parent(r,nib_object(r,doc),v) ||
                !nib_geometry(r,instance_ref(r,child,i ? "NSFrame" : "NSBounds"),0,&bounds)) return 0;
            if (i) scroll->header_clip=bounds;
            else q->objects[p->slot[content]-1].clip_bounds=bounds;
            struct nib_plan_object *part=&q->objects[p->slot[doc]-1];
            if (part->parent!=(i ? uid : content) || part->ordinal!=NIB_BAD) return 0;
            part->ordinal=i;
            docs[i]=doc;
        } else if ((i==2 ? !plan_int_is(r,child,"NSsFlags",1) : nib_field(r,child,"NSsFlags")!=NIB_BAD) ||
                   instance_uid(r,child,"NSControlTarget")!=uid || instance_uid(r,child,"NSTarget")!=uid ||
                   !nib_string(r,instance_ref(r,child,"NSControlAction"),"_doScroller:") ||
                   !nib_string(r,instance_ref(r,child,"NSAction"),"_doScroller:")) return 0;
    }
    unsigned outline=nib_object(r,docs[0]);
    return instance_uid(r,outline,"NSHeaderView")==docs[1] && instance_uid(r,outline,"NSCornerView")==corner &&
        instance_uid(r,nib_object(r,docs[1]),"NSTableView")==docs[0] && plan_empty(r,outline,"NSSubviews");
}

static double plan_real(struct nib_reader *r,unsigned obj,const char *field)
{
    struct nib_span s;
    if (!nib_span(r,nib_field(r,obj,field),2,&s)) return 0;
    if (s.n==4) {
        union { unsigned bits; float value; } f={nib_be(s.p,4)};
        return f.value;
    }
    if (s.n!=8) return 0;
    union { unsigned long long bits; double value; } d={((unsigned long long)nib_be(s.p,4)<<32)|nib_be(s.p+4,4)};
    return d.value;
}

static int plan_object(struct plan_reader *p,struct darwin_nib_plan *q,struct nib_plan_object *o)
{
    struct nib_reader *r=&p->r; unsigned u=o->uid, obj=nib_object(r,u);
    unsigned parent=o->parent,pk=p->kind[parent], par=nib_object(r,parent);
    switch (o->kind) {
    case nib_custom:
        return (u==q->owner || parent==q->owner) && plan_string_field(r,obj,"NSClassName",&o->class_name) &&
               plan_identifier(plan_slice(r,o->class_name));
    case nib_defaults: return parent==q->owner;
    case nib_tree: {
        struct nib_span keys,names[3];
        if (parent!=q->owner || !plan_list(r,obj,"NSDeclaredKeys",&keys) || keys.n!=3 ||
            !plan_string_field(r,obj,"NSTreeContentChildrenKey",&o->key) || !plan_identifier(plan_slice(r,o->key))) return 0;
        for (unsigned i=0;i<keys.n;++i) {
            if (!nib_span(r,nib_resolve(r,nib_ref(r,keys,i)),5,&names[i]) || !plan_identifier(names[i])) return 0;
            for (unsigned j=0;j<i;++j) if (plan_word(names[i],(const char *)names[j].p,names[j].n)) return 0;
        }
        return 1;
    }
    case nib_window_template: {
        unsigned view=instance_uid(r,obj,"NSWindowView");
        return parent==q->owner && view<r->objects.n && p->kind[view]==nib_view &&
            q->objects[p->slot[view]-1].parent==u &&
            nib_string(r,instance_ref(r,obj,"NSWindowClass"),"NSWindow") &&
            plan_string_field(r,obj,"NSWindowClass",&o->class_name) && plan_string_field(r,obj,"NSWindowTitle",&o->value) &&
            nib_geometry(r,instance_ref(r,obj,"NSWindowRect"),0,&o->frame);
    }
    case nib_view:
        return pk==nib_window_template && instance_uid(r,par,"NSWindowView")==u &&
            nib_geometry(r,instance_ref(r,obj,"NSFrameSize"),1,&o->frame) && plan_children(p,obj,o,"NSSubviews",q);
    case nib_scroll:
        return pk==nib_view && visual_parent(r,obj,parent) &&
            nib_geometry(r,instance_ref(r,obj,"NSFrame"),0,&o->frame) && plan_scroll(p,q,obj,u);
    case nib_clip: case nib_scroller:
        return pk==nib_scroll && nib_geometry(r,instance_ref(r,obj,"NSFrame"),0,&o->frame);
    case nib_header:
        return pk==nib_scroll && nib_geometry(r,instance_ref(r,obj,"NSFrameSize"),1,&o->frame);
    case nib_outline: {
        if (pk!=nib_clip || !nib_geometry(r,instance_ref(r,obj,"NSFrameSize"),1,&o->frame)) return 0;
        if (nib_field(r,obj,"NSTableColumns")==NIB_BAD) return 1;
        struct nib_span columns;
        if (!plan_list(r,obj,"NSTableColumns",&columns) || columns.n!=1) return 0;
        unsigned column=plan_member(r,columns,0);
        if (column>=r->objects.n || p->kind[column]!=nib_column) return 0;
        struct nib_plan_object *entry=&q->objects[p->slot[column]-1];
        if (entry->parent!=u) return 0;
        entry->ordinal=0;
        return 1;
    }
    case nib_column: {
        unsigned cell=instance_uid(r,obj,"NSDataCell"), sort=instance_ref(r,obj,"NSSortDescriptorPrototype");
        o->min_width=plan_real(r,obj,"NSMinWidth");
        o->width=plan_real(r,obj,"NSWidth");
        o->max_width=plan_real(r,obj,"NSMaxWidth");
        return pk==nib_outline && instance_uid(r,obj,"NSTableView")==parent &&
            cell<r->objects.n && p->kind[cell]==nib_text_cell && q->objects[p->slot[cell]-1].parent==u &&
            o->min_width>0 && o->min_width<=o->width && o->width<=o->max_width && o->max_width<=32767 &&
            plan_int_is(r,obj,"NSResizingMask",1) && plan_bool(r,obj,"NSIsResizeable") &&
            plan_string_field(r,obj,"NSIdentifier",&o->key) && o->key.len &&
            plan_string_field(r,instance_ref(r,obj,"NSHeaderCell"),"NSContents",&o->value) &&
            plan_bool(r,sort,"NSAscending") && nib_string(r,instance_ref(r,sort,"NSSelector"),"compare:") &&
            plan_string_field(r,sort,"NSKey",&o->sort_key) && plan_identifier(plan_slice(r,o->sort_key));
    }
    case nib_menu:
        if (plan_bool(r,obj,"NSNoAutoenable")) o->flags|=nib_plan_manual_menu;
        return (parent==q->owner || (pk==nib_item && instance_uid(r,par,"NSSubmenu")==u) ||
            (pk==nib_popup_cell && instance_uid(r,par,"NSMenu")==u)) &&
            plan_string_field(r,obj,"NSTitle",&o->value) && plan_children(p,obj,o,"NSMenuItems",q);
    case nib_item: {
        struct nib_span key,title;
        struct nib_plan_text image;
        if (nib_field(r,obj,"NSImage")!=NIB_BAD && !plan_image_name(r,obj,"NSImage",&image)) return 0;
        if (pk!=nib_menu || instance_uid(r,obj,"NSMenu")!=parent ||
            !nib_span(r,instance_ref(r,obj,"NSKeyEquiv"),5,&key) || !plan_image_name(r,obj,"NSOnImage",&o->on_image) ||
            !plan_image_name(r,obj,"NSMixedImage",&o->mixed_image)) return 0;
        o->key=(struct nib_plan_text){(unsigned)(key.p-r->bytes),key.n};
        if (nib_span(r,instance_ref(r,obj,"NSTitle"),6,&title)) {
            char buf[256];
            if (!darwin_nib_title_utf8(title.p,title.n,buf)) return 0;
            o->flags|=nib_plan_wide_title;
            o->value=(struct nib_plan_text){(unsigned)(title.p-r->bytes),title.n};
        } else if (!plan_string_field(r,obj,"NSTitle",&o->value)) return 0;
        unsigned tag=nib_field(r,obj,"NSTag");
        if (tag!=NIB_BAD && !plan_int(r,tag,&o->tag)) return 0;
        if (plan_bool(r,obj,"NSIsDisabled")) o->flags|=nib_plan_disabled;
        if (plan_bool(r,obj,"NSIsSeparator")) o->flags|=nib_plan_separator;
        unsigned sub=instance_uid(r,obj,"NSSubmenu"), target=instance_uid(r,obj,"NSTarget");
        struct nib_plan_text action;
        unsigned owner=q->objects[p->slot[parent]-1].parent;
        o->key_mask=1<<20; /* Command is the NSMenuItem default. */
        if (p->kind[owner]==nib_popup_cell) {
            int selected=instance_uid(r,nib_object(r,owner),"NSMenuItem")==u;
            if (selected) {
                if ((o->flags & (nib_plan_disabled|nib_plan_separator)) || !plan_int_is(r,obj,"NSState",1)) return 0;
                o->flags|=nib_plan_checked;
            } else if (nib_field(r,obj,"NSState")!=NIB_BAD) return 0;
            if (o->flags&nib_plan_separator) {
                if (!(o->flags&nib_plan_disabled) || nib_field(r,obj,"NSKeyEquivModMask")!=NIB_BAD) return 0;
            } else if (!plan_int_is(r,obj,"NSKeyEquivModMask",1048576)) return 0;
            return !o->key.len && sub==NIB_BAD && target==owner && plan_string_field(r,obj,"NSAction",&action) &&
                nib_equal(plan_slice(r,action),"_popUpItemAction:") && plan_link(p,q,0,nib_inline_action,u,owner,action);
        }
        unsigned mask=nib_field(r,obj,"NSKeyEquivModMask");
        if (mask!=NIB_BAD && (!plan_int(r,mask,&o->key_mask) || (o->key_mask & ~0x1e0000))) return 0;
        if (nib_field(r,obj,"NSState")!=NIB_BAD) {
            if ((o->flags&nib_plan_separator) || !plan_int_is(r,obj,"NSState",1)) return 0;
            o->flags|=nib_plan_checked;
        }
        if (sub==NIB_BAD) return target==NIB_BAD && nib_field(r,obj,"NSAction")==NIB_BAD;
        return sub==target && p->kind[sub]==nib_menu && q->objects[p->slot[sub]-1].parent==u &&
            plan_string_field(r,obj,"NSAction",&action) && nib_equal(plan_slice(r,action),"submenuAction:") &&
            plan_link(p,q,0,nib_inline_action,u,sub,action);
    }
    case nib_progress:
        /* Indeterminate spinner hidden while stopped. Do not infer other flag layouts. */
        return pk==nib_view && visual_parent(r,obj,parent) && plan_int_is(r,obj,"NSpiFlags",0x700e) &&
            plan_real(r,obj,"NSMaxValue")==100 && plan_bool(r,obj,"NSViewIsLayerTreeHost") &&
            nib_geometry(r,instance_ref(r,obj,"NSFrame"),0,&o->frame);
    case nib_separator: {
        int type;
        return pk==nib_view && instance_uid(r,obj,"NSSuperview")==parent && instance_uid(r,obj,"NSNextResponder")==parent &&
            plan_int(r,nib_field(r,obj,"NSBoxType"),&type) && type==2 && !plan_bool(r,obj,"NSTransparent") &&
            plan_empty(r,obj,"NSSubviews") && nib_geometry(r,instance_ref(r,obj,"NSFrame"),0,&o->frame);
    }
    case nib_popup_cell: {
        unsigned menu=instance_uid(r,obj,"NSMenu"), selected=instance_uid(r,obj,"NSMenuItem");
        /* The M schema already required a nil or item UID. nib_uid maps nil to NIB_BAD. */
        if ((pk!=nib_popup && pk!=nib_popup_subclass) || instance_uid(r,par,"NSCell")!=u ||
            instance_uid(r,obj,"NSControlView")!=parent || menu>=r->objects.n ||
            p->kind[menu]!=nib_menu ||
            q->objects[p->slot[menu]-1].parent!=u) return 0;
        if (selected!=NIB_BAD) {
            if (q->objects[p->slot[selected]-1].parent!=menu || nib_field(r,obj,"NSSelectedIndex")!=NIB_BAD) return 0;
        } else if (!plan_int_is(r,obj,"NSSelectedIndex",-1) || !plan_empty(r,nib_object(r,menu),"NSMenuItems")) return 0;
        return plan_int_is(r,obj,"NSCellFlags",selected!=NIB_BAD ? (int)0x84400040 : 0x04400040) &&
            plan_int_is(r,obj,"NSCellFlags2",0x20800) && plan_int_is(r,obj,"NSButtonFlags",0x06824000) &&
            plan_int_is(r,obj,"NSPeriodicDelay",400) && plan_int_is(r,obj,"NSPeriodicInterval",75) &&
            plan_int_is(r,obj,"NSButtonFlags2",129) && plan_int_is(r,obj,"NSPreferredEdge",1) &&
            plan_int_is(r,obj,"NSArrowPosition",2) && plan_bool(r,obj,"NSAltersState") &&
            plan_bool(r,obj,"NSUsesItemFromMenu") && plan_bool(r,obj,"NSMenuItemRespectAlignment") &&
            nib_string(r,instance_ref(r,obj,"NSKeyEquivalent"),"") && nib_string(r,instance_ref(r,obj,"NSAlternateContents"),"");
    }
    case nib_text: case nib_button_view: case nib_image: case nib_search: case nib_popup: case nib_popup_subclass: {
        unsigned cell=instance_uid(r,obj,"NSCell");
        unsigned expected=o->kind==nib_search ? nib_search_cell : o->kind+nib_text_cell-nib_text;
        if (o->kind==nib_button_view && nib_field(r,obj,"NSSubviews")!=NIB_BAD && !plan_empty(r,obj,"NSSubviews")) return 0;
        if (o->kind==nib_popup || o->kind==nib_popup_subclass) {
            if (!plan_empty(r,obj,"NSSubviews")) return 0;
            if (o->kind==nib_popup_subclass && (!nib_string(r,instance_ref(r,obj,"NSOriginalClassName"),"NSPopUpButton") ||
                !plan_string_field(r,obj,"NSClassName",&o->class_name) || !plan_identifier(plan_slice(r,o->class_name)))) return 0;
            expected=nib_popup_cell;
        }
        if (!plan_bool(r,obj,"NSEnabled")) o->flags|=nib_plan_disabled;
        return cell<r->objects.n && pk==nib_view && visual_parent(r,obj,parent) &&
            p->kind[cell]==expected && q->objects[p->slot[cell]-1].parent==u &&
            nib_geometry(r,instance_ref(r,obj,"NSFrame"),0,&o->frame);
    }
    case nib_search_cell: {
        struct nib_span flags;
        return pk==nib_search && instance_uid(r,par,"NSCell")==u && instance_uid(r,obj,"NSControlView")==parent &&
            nib_span(r,nib_field(r,obj,"NSSearchFieldFlags"),4,&flags) && flags.n==4 && nib_be(flags.p,4)==0x06000000 &&
            plan_string_field(r,obj,"NSContents",&o->value) && plan_string_field(r,obj,"NSPlaceholderString",&o->key);
    }
    case nib_text_cell: case nib_button_cell: case nib_image_cell:
        if (o->kind==nib_text_cell) {
            /* The column owns the data cell, but the outline is its control. */
            if (pk==nib_column) return instance_uid(r,par,"NSDataCell")==u &&
                instance_uid(r,obj,"NSControlView")==instance_uid(r,par,"NSTableView") &&
                plan_string_field(r,obj,"NSContents",&o->value);
        }
        if (pk+nib_text_cell-nib_text!=o->kind || instance_uid(r,par,"NSCell")!=u) return 0;
        if (o->kind==nib_image_cell) return plan_image_name(r,obj,"NSContents",&o->value);
        if (instance_uid(r,obj,"NSControlView")!=parent || !plan_string_field(r,obj,"NSContents",&o->value)) return 0;
        if (o->kind!=nib_button_cell) return 1;
        struct nib_span key;
        if (!nib_span(r,instance_ref(r,obj,"NSKeyEquivalent"),5,&key)) return 0;
        o->key=(struct nib_plan_text){(unsigned)(key.p-r->bytes),key.n};
        unsigned alt=instance_uid(r,obj,"NSAlternateImage");
        int button,button2,cell,cell2;
        if (!plan_int(r,nib_field(r,obj,"NSButtonFlags"),&button) ||
            !plan_int(r,nib_field(r,obj,"NSButtonFlags2"),&button2) ||
            !plan_int(r,nib_field(r,obj,"NSCellFlags"),&cell) ||
            !plan_int(r,nib_field(r,obj,"NSCellFlags2"),&cell2)) return 0;
        if (nib_field(r,obj,"NSNormalImage")!=NIB_BAD) {
            if (alt!=NIB_BAD ||
                nib_field(r,par,"NSHuggingPriority")==NIB_BAD ||
                !nib_string(r,instance_ref(r,obj,"NSAlternateContents"),"") ||
                !plan_image_name(r,obj,"NSNormalImage",&o->on_image)) return 0;
            if (!o->value.len) {
                if (key.n || (unsigned)button!=0x86404000 || button2!=70 || cell2!=0x08000800 ||
                    (cell&0x7fffffff)!=0x04000040 || !nib_equal(plan_slice(r,o->on_image),"NSLockLockedTemplate")) return 0;
                /* Momentary: the archived state neither toggles nor authorizes anything. */
                o->flags=nib_plan_lock_image | (cell<0 ? nib_plan_checked : 0);
                return 1;
            }
            if (cell2!=0x08000000) return 0;
            if (button2==1) return (unsigned)button==0x86b84020 && cell==0x04000000;
            return button2==129 && (button&0x7fffffff)==0x06b84020 && cell==0x24000000;
        }
        if (alt==NIB_BAD) {
            if ((unsigned)button!=0xb8884000 || button2!=133 || cell2 || (cell&0x7fffffff)!=0x04000000 ||
                key.n || o->value.len || !nib_string(r,instance_ref(r,obj,"NSAlternateContents"),"")) return 0;
            o->flags=nib_plan_switch | nib_plan_disclosure | (cell<0 ? nib_plan_checked : 0);
            return 1;
        }
        if (alt>=r->objects.n) return 0;
        if (p->kind[alt]==pk_font)
            return (unsigned)button==0x86824000 && button2==129 && cell==0x04000000 && cell2==0x08000000 &&
                nib_field(r,par,"NSHuggingPriority")!=NIB_BAD;
        /* Sloth's switches omit hugging priority. Only bit 31 varies (on). */
        if (button!=0x48385100 || button2!=2 || (cell&0x7fffffff)!=0x04000000 || cell2!=0x20000 ||
            key.n || !nib_string(r,instance_ref(r,obj,"NSAlternateContents"),"") ||
            !nib_string(r,instance_ref(r,nib_object(r,alt),"NSImageName"),"NSSwitch")) return 0;
        o->flags=nib_plan_switch | (cell<0 ? nib_plan_checked : 0);
        return 1;
    }
    return 0;
}

static int plan_accessibility_description(struct plan_reader *p,unsigned obj)
{
    struct nib_reader *r=&p->r;
    struct nib_span keys,values;
    if (!nib_span(r,nib_field(r,obj,"NS.keys"),10,&keys) || keys.n!=2 ||
        !nib_span(r,nib_field(r,obj,"NS.objects"),10,&values) || values.n!=2) return 0;
    unsigned seen=0;
    for (unsigned i=0;i<2;++i) {
        unsigned key=nib_resolve(r,nib_ref(r,keys,i)), v=plan_member(r,values,i);
        if (v>=r->objects.n) return 0;
        int type;
        if (nib_string(r,key,"AXDescription") && p->kind[v]==pk_string) seen|=1;
        if (nib_string(r,key,"NSAccessibilityEncodedAttributesValueType") &&
            plan_int(r,nib_object(r,v),&type) && type==1) seen|=2;
    }
    return seen==3;
}

/* NSCalibratedRGBColorSpace: three unit decimals separated by spaces,
 * terminated inside the data record. No alpha or color conversion here. */
static int plan_rgb(struct nib_reader *r,unsigned obj)
{
    struct nib_span s;
    if (!nib_fields(r,obj,3) || !nib_span(r,nib_field(r,obj,"NSRGB"),4,&s)) return 0;
    unsigned i=0;
    for (unsigned channel=0;channel<3;++channel) {
        if (i>=s.n || (s.p[i]!='0' && s.p[i]!='1')) return 0;
        unsigned whole=s.p[i++];
        if (i<s.n && s.p[i]=='.') {
            unsigned start=++i;
            while (i<s.n && s.p[i]>='0' && s.p[i]<='9') {
                if (whole=='1' && s.p[i]!='0') return 0;
                ++i;
            }
            if (i==start) return 0;
        }
        if (i>=s.n || s.p[i++]!=(channel==2 ? 0 : ' ')) return 0;
    }
    return i==s.n;
}

/* Auxiliary objects are values, not user instances. Don't let a collection
 * or color fallback sneak another live object or cycle into the graph. */
static int plan_metadata(struct plan_reader *p,unsigned data)
{
    struct nib_reader *r=&p->r;
    for (unsigned u=1;u<r->objects.n;++u) {
        unsigned obj=nib_object(r,u);
        if (p->kind[u]==pk_data && u!=data) return 0;
        if (p->kind[u]==pk_dictionary) {
            if (!plan_accessibility_description(p,obj)) return 0;
        } else if (p->kind[u]==pk_submit || p->kind[u]==pk_cancel) {
            int cancel=p->kind[u]==pk_cancel;
            if (!nib_string(r,instance_ref(r,obj,"NSKeyEquivalent"),"") ||
                !nib_string(r,instance_ref(r,obj,"NSAction"),cancel ? "_searchFieldCancel:" : "_searchFieldSearch:")) return 0;
            if (cancel) {
                struct nib_span items;
                if (!plan_list(r,obj,"NSAccessibilityOverriddenAttributes",&items) || items.n!=1) return 0;
                unsigned v=plan_member(r,items,0);
                if (v>=r->objects.n || p->kind[v]!=pk_dictionary) return 0;
            }
        } else if (p->kind[u]==pk_color) {
            int space;
            if (!plan_int(r,nib_field(r,obj,"NSColorSpace"),&space)) return 0;
            if (space==1) {
                if (!plan_rgb(r,obj)) return 0;
            } else if (space==3) {
                if (nib_field(r,obj,"NSWhite")==NIB_BAD) return 0;
                if (!nib_fields(r,obj,3) && (!nib_fields(r,obj,5) || nib_field(r,obj,"NSComponents")==NIB_BAD ||
                    nib_field(r,obj,"NSCustomColorSpace")==NIB_BAD)) return 0;
            } else {
                int fallback; unsigned c=instance_ref(r,obj,"NSColor");
                if (space!=6 || !nib_fields(r,obj,5) || !plan_int(r,nib_field(r,c,"NSColorSpace"),&fallback) || fallback!=3 ||
                    nib_field(r,obj,"NSCatalogName")==NIB_BAD || nib_field(r,obj,"NSColorName")==NIB_BAD) return 0;
            }
        }
    }
    return 1;
}

static int plan_archive(struct plan_reader *p,const unsigned char *bytes,unsigned size,int nested,
                        unsigned *owner,struct nib_span *links,unsigned *obj)
{
    struct nib_reader *r=&p->r;
    if (!nib_connections(bytes,size,r,owner,links,!nested) || r->objects.n>plan_rows) return 0;
    unsigned archive=nib_be(bytes+size-16,8),top=nib_field(r,archive,"$top"),data=instance_uid(r,top,"IB.objectdata");
    *obj=nib_object(r,data);
    return nib_archive_fields(r,archive,top) && plan_graph(p,data,nested) && plan_metadata(p,data) &&
        (!nested || plan_empty(r,*obj,"NSVisibleWindows")) && plan_empty(r,*obj,"NSAccessibilityConnectors") &&
        plan_empty(r,*obj,"NSAccessibilityOidsKeys") && plan_empty(r,*obj,"NSAccessibilityOidsValues");
}

/* Both archives describe the same editor roles in independent UID spaces.
 * Retire the prototype only after ownership and OID validation. */
static int plan_prototype(struct plan_reader *p,struct darwin_nib_plan *q,struct nib_span links,unsigned parent)
{
    struct nib_reader *r=&p->r;
    unsigned cell=p->prototype,image=p->image,text=p->text;
    unsigned root=nib_object(r,cell);
    struct nib_rect frame;
    if (!cell || !parent || q->objects[p->slot[cell]-1].parent!=parent ||
        !nib_geometry(r,instance_ref(r,root,"NSFrame"),0,&frame)) return 0;
    p->kind[cell]=0;
    for (unsigned i=0;i<2;++i) {
        unsigned u=i ? text : image, obj=nib_object(r,u), c=instance_uid(r,obj,"NSCell");
        if (q->objects[p->slot[u]-1].parent!=cell || !visual_parent(r,obj,cell) ||
            !nib_geometry(r,instance_ref(r,obj,"NSFrame"),0,&frame) || c>=r->objects.n ||
            p->kind[c]!=(i ? nib_text_cell : nib_image_cell) || q->objects[p->slot[c]-1].parent!=u ||
            (i ? instance_uid(r,nib_object(r,c),"NSControlView")!=text : !plan_empty(r,obj,"NSSubviews"))) return 0;
        p->kind[u]=p->kind[c]=0;
    }
    unsigned seen=0,count=0;
    for (unsigned i=0;i<links.n;++i) {
        unsigned u=plan_member(r,links,i), obj=nib_object(r,u);
        unsigned src=instance_uid(r,obj,"NSSource"),dst=instance_uid(r,obj,"NSDestination"),label=instance_ref(r,obj,"NSLabel");
        if (src!=cell && dst!=cell) continue;
        if (p->kind[u]==pk_outlet && src==cell) {
            if (dst==image && nib_string(r,label,"imageView")) seen|=1;
            if (dst==text && nib_string(r,label,"textField")) seen|=2;
        } else if (p->kind[u]==pk_binding && dst==cell && nib_field(r,obj,"NSOptions")==NIB_BAD && plan_int_is(r,obj,"NSNibBindingConnectorVersion",2) &&
                   nib_string(r,instance_ref(r,obj,"NSBinding"),"value")) {
            unsigned path=instance_ref(r,obj,"NSKeyPath");
            if (src==image && nib_string(r,path,"objectValue.image") && nib_string(r,label,"value: objectValue.image")) seen|=4;
            if (src==text && nib_string(r,path,"objectValue.displayname") && nib_string(r,label,"value: objectValue.displayname")) seen|=8;
        }
        p->kind[u]=0;
        ++count;
    }
    if (count!=4 || seen!=15 || !r->fuel) return 0;
    unsigned live=0;
    for (unsigned i=0;i<q->object_count;++i) {
        unsigned u=q->objects[i].uid;
        if (!p->kind[u]) p->slot[u]=0;
        else { q->objects[live]=q->objects[i]; p->slot[u]=++live; }
    }
    q->object_count=live;
    return 1;
}

static int plan_template(struct nib_span bytes,struct nib_span identifier,struct darwin_nib_plan *q)
{
    struct plan_reader p={0}; struct nib_reader *r=&p.r; struct nib_span links,key;
    unsigned data;
    if (!plan_archive(&p,bytes.p,bytes.n,1,&q->owner,&links,&data) || links.n!=4 ||
        !plan_ownership(&p,data,q) || q->object_count!=7 || !plan_oids(&p,data,links,q) ||
        !plan_prototype(&p,q,links,q->owner)) return 0;
    unsigned root=nib_object(r,p.prototype),app=q->objects[1].uid;
    return q->objects[1].parent==q->owner && p.kind[app]==nib_custom &&
        nib_string(r,instance_ref(r,nib_object(r,q->owner),"NSClassName"),"NSObject") &&
        nib_string(r,instance_ref(r,nib_object(r,app),"NSClassName"),"NSApplication") &&
        nib_span(r,instance_ref(r,root,"NSReuseIdentifierKey"),5,&key) && plan_word(key,(const char *)identifier.p,identifier.n);
}

static int plan_reuse(struct plan_reader *p,unsigned outline,struct darwin_nib_plan *q,unsigned *column)
{
    struct nib_reader *r=&p->r; struct nib_span keys,values,columns,bytes,identifier;
    unsigned map=instance_ref(r,outline,"NSTableViewArchivedReusableViewsKey");
    if (map==NIB_BAD) return 1;
    if (!plan_list(r,outline,"NSTableColumns",&columns) || columns.n!=1 ||
        !nib_span(r,nib_field(r,map,"NS.keys"),10,&keys) || keys.n!=1 ||
        !nib_span(r,nib_field(r,map,"NS.objects"),10,&values) || values.n!=1) return 0;
    *column=plan_member(r,columns,0);
    unsigned col=nib_object(r,*column), u=plan_member(r,values,0),obj=nib_object(r,u);
    return u<r->objects.n && p->kind[u]==pk_nib && instance_uid(r,col,"NSIdentifier")==plan_member(r,keys,0) &&
        nib_span(r,instance_ref(r,col,"NSIdentifier"),5,&identifier) && plan_bool(r,obj,"NSNibFileIsKeyed") &&
        plan_bool(r,obj,"NSNibFileUseParentBundle") && plan_empty(r,obj,"NSNibFileImageBlobs") &&
        plan_empty(r,obj,"NSNibFileSoundBlobs") && nib_span(r,instance_ref(r,obj,"NSNibFileData"),4,&bytes) &&
        plan_template(bytes,identifier,q);
}

static int plan_tree_binding(struct plan_reader *p,struct darwin_nib_plan *q,unsigned uid,unsigned c,unsigned src,unsigned dst)
{
    struct nib_reader *r=&p->r;
    if (nib_field(r,c,"NSOptions")!=NIB_BAD) return 0;
    unsigned binding=instance_ref(r,c,"NSBinding");
    struct nib_tree_bindings *b;
    unsigned short *link;
    const char *path,*label;
    if (p->kind[src]==nib_outline && p->kind[dst]==nib_tree) {
        if (!nib_string(r,binding,"content")) return 0;
        b=&q->objects[p->slot[dst]-1].tree;
        b->outline=src; link=&b->arranged;
        path="arrangedObjects"; label="content: arrangedObjects";
    } else if (p->kind[src]==nib_tree && p->kind[dst]==nib_custom && dst!=q->owner) {
        b=&q->objects[p->slot[src]-1].tree;
        if (b->model && b->model!=dst) return 0;
        b->model=dst;
        if (nib_string(r,binding,"sortDescriptors")) {
            link=&b->sort; path="self.sortDescriptors"; label="sortDescriptors: self.sortDescriptors";
        } else if (nib_string(r,binding,"contentArray")) {
            link=&b->content; path="content"; label="contentArray: content";
        } else return 0;
    } else return 0;
    if (*link || !nib_string(r,instance_ref(r,c,"NSKeyPath"),path) ||
        !nib_string(r,instance_ref(r,c,"NSLabel"),label)) return 0;
    *link=uid;
    return 1;
}

static int plan_tree_outlets(struct nib_reader *r,const struct darwin_nib_plan *q,const struct nib_plan_object *tree)
{
    const struct nib_tree_bindings *b=&tree->tree;
    if (!b->model && !b->outline) return 1;
    if (!b->sort || !b->content) return 0;
    unsigned found=0;
    for (unsigned i=0;i<q->link_count;++i) {
        const struct nib_plan_link *l=&q->links[i];
        if (l->kind!=nib_outlet) continue;
        struct nib_span s=plan_slice(r,l->label);
        if (l->source==tree->uid && l->destination==b->model && nib_equal(s,"content")) found|=1;
        if (l->source==b->model && l->destination==tree->uid && nib_equal(s,"treeController")) found|=2;
        if (l->source==b->model && nib_equal(s,"outlineView")) {
            if (l->destination!=b->outline) return 0;
            found|=4;
        }
    }
    return found==(b->arranged ? 7 : 3);
}

int darwin_nib_startup_plan(const unsigned char *bytes,unsigned size,struct darwin_nib_plan *out)
{
    struct plan_reader p={0}; struct darwin_nib_plan q={0}; struct nib_span links; unsigned obj,owner,column=0;
    if (!out || !plan_archive(&p,bytes,size,0,&owner,&links,&obj)) return 0;
    for (unsigned u=1;u<p.r.objects.n;++u) if (p.kind[u]==nib_outline &&
        !plan_reuse(&p,nib_object(&p.r,u),&q,&column)) return 0;
    q.owner=owner;
    if (!plan_ownership(&p,obj,&q) || !plan_oids(&p,obj,links,&q)) return 0;
    if (p.prototype && !plan_prototype(&p,&q,links,column)) return 0;
    for (unsigned i=0;i<q.object_count;++i) if (!plan_object(&p,&q,&q.objects[i])) return 0;
    if (column) {
        if (column>=p.r.objects.n || !p.slot[column]) return 0;
        q.objects[p.slot[column]-1].flags|=nib_plan_display_name;
    }
    unsigned char has_return[nib_plan_objects]={0};
    for (unsigned i=0;i<q.object_count;++i) {
        struct nib_plan_object *o=&q.objects[i]; unsigned k=p.kind[o->parent];
        if ((k==nib_view || k==nib_menu || k==nib_scroll || k==nib_clip || k==nib_outline) && o->ordinal==NIB_BAD) return 0;
        if (o->kind==nib_button_cell && o->key.len==1 && bytes[o->key.off]=='\r') {
            unsigned view=q.objects[p.slot[o->parent]-1].parent;
            if (has_return[p.slot[view]-1]++) return 0;
        }
    }
    for (unsigned i=0;i<links.n;++i) {
        unsigned u=plan_member(&p.r,links,i),c=nib_object(&p.r,u);
        struct nib_plan_text label;
        if (u>=p.r.objects.n) return 0;
        if (!p.kind[u]) continue;
        if (p.kind[u]==pk_binding) {
            struct nib_reader *r=&p.r;
            unsigned src=instance_uid(r,c,"NSSource"), dst=instance_uid(r,c,"NSDestination");
            if (src>=r->objects.n || dst>=r->objects.n || !p.slot[src] || !p.slot[dst] ||
                !plan_int_is(r,c,"NSNibBindingConnectorVersion",2)) return 0;
            if (p.kind[dst]!=nib_defaults) {
                if (!plan_tree_binding(&p,&q,u,c,src,dst)) return 0;
                continue;
            }
            struct nib_plan_object *source=&q.objects[p.slot[src]-1];
            unsigned obj=nib_object(r,src);
            struct nib_plan_text *key;
            int popup=source->kind==nib_popup_cell;
            if (popup) {
                if (nib_field(r,c,"NSOptions")!=NIB_BAD) return 0;
                key=&q.objects[p.slot[source->parent]-1].key;
            } else if (source->kind==nib_button_view) {
                if (nib_field(r,c,"NSOptions")!=NIB_BAD) return 0;
                unsigned cell=instance_uid(r,obj,"NSCell");
                if (cell>=r->objects.n || !p.slot[cell] || !(q.objects[p.slot[cell]-1].flags&nib_plan_switch)) return 0;
                key=&source->key;
            } else if (source->kind==nib_item && !(source->flags&nib_plan_separator) && nib_field(r,obj,"NSTarget")==NIB_BAD) {
                key=&source->menu_defaults_key;
            } else return 0;
            struct nib_span path,name;
            unsigned prefix=popup ? 15 : 7;
            if (key->len || !nib_string(r,instance_ref(r,c,"NSBinding"),popup ? "selectedValue" : "value") ||
                !nib_span(r,instance_ref(r,c,"NSKeyPath"),5,&path) || path.n<=7 ||
                !nib_span(r,instance_ref(r,c,"NSLabel"),5,&name) || name.n!=path.n+prefix ||
                !plan_word((struct nib_span){name.p,prefix+7},popup ? "selectedValue: values." : "value: values.",prefix+7) ||
                !plan_word(path,(const char *)name.p+prefix,path.n) || !plan_identifier((struct nib_span){path.p+7,path.n-7})) return 0;
            *key=(struct nib_plan_text){(unsigned)(path.p+7-bytes),path.n-7};
            continue;
        }
        if (p.kind[u]==pk_help) {
            unsigned dst=instance_uid(&p.r,c,"NSDestination");
            if (dst>=p.r.objects.n ||
                !nib_string(&p.r,instance_ref(&p.r,c,"NSFile"),"NSToolTipHelpKey")) return 0;
            unsigned kind=p.kind[dst];
            if (kind!=nib_item && kind!=nib_button_view && kind!=nib_popup &&
                kind!=nib_popup_subclass && kind!=nib_search) return 0;
            struct nib_plan_object *target=&q.objects[p.slot[dst]-1];
            struct nib_plan_text *tip=kind==nib_item ? &target->tooltip : &target->control_tooltip;
            if (tip->len || !plan_string_field(&p.r,c,"NSMarker",tip) || !tip->len) return 0;
            continue;
        }
        if (!plan_string_field(&p.r,c,"NSLabel",&label) || !plan_link(&p,&q,u,p.kind[u]==pk_outlet?nib_outlet:nib_action,
            instance_uid(&p.r,c,"NSSource"),instance_uid(&p.r,c,"NSDestination"),label)) return 0;
    }
    for (unsigned i=0;i<q.object_count;++i)
        if (q.objects[i].kind==nib_tree && !plan_tree_outlets(&p.r,&q,&q.objects[i])) return 0;
    if (!p.r.fuel || !q.delegate) return 0;
    *out=q; return 1;
}

/* Normalize the older two-object profile into the same launch contract. Its
 * compact object data has no OID table. Never relax the full-plan parser. */
int darwin_nib_main_plan(const unsigned char *bytes,unsigned size,struct darwin_nib_plan *q)
{
    struct nib_reader r; struct nib_span links; unsigned owner;
    if (!q || !nib_connections(bytes,size,&r,&owner,&links,1)) return 0;
    if (links.n!=1) return darwin_nib_startup_plan(bytes,size,q);
    unsigned uid=plan_member(&r,links,0), c=nib_object(&r,uid);
    unsigned delegate=instance_uid(&r,c,"NSDestination"), dest=nib_object(&r,delegate);
    if (!nib_launch_shape(&r,nib_be(bytes+size-16,8),links,owner,delegate))
        return darwin_nib_startup_plan(bytes,size,q);
    struct nib_plan_text app,name,label;
    if (plan_descriptor(&r,nib_descriptor(&r,c))!=pk_outlet ||
        instance_uid(&r,c,"NSSource")!=owner || !plan_text(&r,instance_ref(&r,c,"NSLabel"),&label) ||
        !nib_equal(plan_slice(&r,label),"delegate") || plan_descriptor(&r,nib_descriptor(&r,dest))!=nib_custom ||
        !plan_text(&r,instance_ref(&r,dest,"NSClassName"),&name) || !plan_identifier(plan_slice(&r,name)) ||
        !plan_text(&r,instance_ref(&r,nib_object(&r,owner),"NSClassName"),&app)) return 0;
    q->owner=owner; q->delegate=delegate; q->object_count=2; q->link_count=1;
    q->objects[0]=(struct nib_plan_object){.uid=owner,.kind=nib_custom,.class_name=app};
    q->objects[1]=(struct nib_plan_object){.uid=delegate,.parent=owner,.kind=nib_custom,.class_name=name};
    q->links[0]=(struct nib_plan_link){uid,nib_outlet,owner,delegate,label};
    return 1;
}

static void window_text(const unsigned char *bytes,struct nib_plan_text text,char dst[256])
{
    for (unsigned i=0;i<text.len;++i) dst[i]=bytes[text.off+i];
    dst[text.len]=0;
}

/* Both callers use the same validated archive and plan. Walk direct children
 * rather than cells so an unsupported view cannot leave a hole in the array. */
int darwin_nib_project_window(const unsigned char *bytes,const struct darwin_nib_plan *p,
                              unsigned uid,struct nib_window *out)
{
    *out=(struct nib_window){.owner=p->owner,.delegate=p->delegate,.window=uid};
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        if (o->uid==uid && o->kind==nib_window_template) {
            out->frame=o->frame;
            window_text(bytes,o->value,out->title);
        }
        if (o->parent==uid && o->kind==nib_view) {
            out->content=o->uid; out->bounds=o->frame;
        }
    }
    if (!out->content || !out->frame.w) return 0;
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *v=&p->objects[i];
        if (v->parent!=out->content) continue;
        if (v->ordinal>=nib_window_children || (v->flags&nib_plan_disabled)) return 0;
        struct nib_control *c=&out->controls[v->ordinal];
        c->uid=v->uid; c->frame=v->frame; ++out->count;
        switch (v->kind) {
        case nib_scroll: c->kind=nib_scroll_view; continue;
        case nib_progress: c->kind=nib_spinner; continue;
        case nib_separator: c->kind=nib_box; continue;
        case nib_text: c->kind=nib_text_field; break;
        case nib_button_view: c->kind=nib_button; break;
        case nib_image: c->kind=nib_image_view; break;
        case nib_search: c->kind=nib_search_field; break;
        case nib_popup: case nib_popup_subclass: c->kind=nib_popup_button; break;
        default: return 0;
        }
        for (unsigned j=0;j<p->object_count;++j) {
            const struct nib_plan_object *cell=&p->objects[j];
            if (cell->parent!=v->uid) continue;
            if (c->cell) return 0;
            c->cell=cell->uid;
            if (cell->flags&nib_plan_lock_image) c->kind=nib_lock_button;
            if (cell->flags&nib_plan_disclosure) c->kind=nib_disclosure_button;
            window_text(bytes,cell->value,c->value);
        }
        if (!c->cell) return 0;
    }
    return 1;
}

int darwin_nib_window(const unsigned char *bytes,unsigned size,const char *outlet,struct nib_window *out)
{
    struct darwin_nib_plan p;
    if (!out || !outlet || !darwin_nib_startup_plan(bytes,size,&p)) return 0;
    unsigned uid=0;
    for (unsigned i=0;i<p.link_count;++i) {
        const struct nib_plan_link *l=&p.links[i];
        if (l->kind==nib_outlet && l->source==p.delegate &&
            nib_equal((struct nib_span){bytes+l->label.off,l->label.len},outlet)) uid=l->destination;
    }
    /* Detached dialogs cannot fulfill startup presentation. */
    for (unsigned i=0;i<p.object_count;++i)
        if (p.objects[i].uid==uid && (p.objects[i].flags&nib_plan_visible)) return 0;
    if (!uid || !darwin_nib_project_window(bytes,&p,uid,out)) return 0;
    /* Detached callers have no live delegate or binding graph. */
    for (unsigned i=0;i<out->count;++i) {
        struct nib_control *c=&out->controls[i];
        if (c->kind>nib_image_view) return 0;
        for (unsigned j=0;j<p.link_count;++j) {
            const struct nib_plan_link *l=&p.links[j];
            if (l->source!=c->uid && l->source!=c->cell) continue;
            if (c->kind!=nib_button || l->kind!=nib_action ||
                (l->destination!=p.owner && l->destination!=p.delegate)) return 0;
            c->target=l->destination;
            window_text(bytes,l->label,c->action);
        }
    }
    return 1;
}
#endif
