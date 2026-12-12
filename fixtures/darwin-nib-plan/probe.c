#include "darwin-nib-plan.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static unsigned char archive[40960];
static struct darwin_nib_plan plan;

static int load(const char *path)
{
    int fd=open(path,O_RDONLY);
    if (fd<0) return 0;
    off_t n=lseek(fd,0,SEEK_END);
    int ok=n>0 && n<=(off_t)sizeof archive && lseek(fd,0,SEEK_SET)==0 && read(fd,archive,n)==n;
    return close(fd)==0 && ok ? (int)n : 0;
}
static int equals(struct nib_plan_text t,const char *s)
{
    return t.len==strlen(s) && !memcmp(archive+t.off,s,t.len);
}
static unsigned view(unsigned kind,unsigned parent,unsigned ordinal,int x,int y,int w,int h)
{
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.kind==kind && o.parent==parent && o.ordinal==ordinal && o.frame.x==x &&
            o.frame.y==y && o.frame.w==w && o.frame.h==h) return o.uid;
    }
    return 0;
}
static unsigned updater(void)
{
    for (unsigned i=0;i<plan.link_count;++i) {
        struct nib_plan_link l=plan.links[i];
        if (l.kind!=nib_action || (!equals(l.label,"checkForUpdates:") && !equals(l.label,"fetchUpdates:"))) continue;
        for (unsigned j=0;j<plan.object_count;++j) {
            struct nib_plan_object o=plan.objects[j];
            if (o.uid==l.destination && o.kind==nib_custom && o.uid!=plan.delegate &&
                (equals(o.class_name,"SUUpdater") || equals(o.class_name,"AlternateUpdater"))) return o.uid;
        }
    }
    return 0;
}
int main(void)
{
    int n=load("/Applications/Plan.app/Contents/Resources/Original.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=54 || plan.link_count!=51) return 1;
    unsigned old=updater(); if (!old) return 2;
    n=load("/Applications/Plan.app/Contents/Resources/Permuted.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || !updater() || updater()==old) return 3;
    n=load("/Applications/Plan.app/Contents/Resources/Expanded.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=54 ||
        plan.link_count!=51 || updater()!=1536-old) return 6;
    n=load("/Applications/Plan.app/Contents/Resources/Dense.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=208 ||
        plan.link_count!=192 || plan.links[191].destination!=plan.objects[194].uid ||
        !equals(plan.links[191].label,"outlet140")) return 32;
    n=load("/Applications/Plan.app/Contents/Resources/Return.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=54 || plan.link_count!=51) return 7;
    unsigned returns=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.kind!=nib_button_cell || !o.key.len) continue;
        if (o.uid!=195 || o.parent!=193 || o.key.off>=(unsigned)n || !equals(o.key,"\r") ||
            !equals(o.on_image,"NSRefreshTemplate")) return 8;
        ++returns;
    }
    if (returns!=1) return 9;
    n=load("/Applications/Plan.app/Contents/Resources/Switches.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=70 || plan.link_count!=51) return 10;
    unsigned switches=0,checked=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (!(o.flags & (nib_plan_switch | nib_plan_checked))) continue;
        if (o.kind!=nib_button_cell || o.key.len || o.value.off>(unsigned)n || o.value.len>(unsigned)n-o.value.off) return 11;
        int on=equals(o.value,"Directories") || equals(o.value,"Regular Files");
        if (o.flags!=(unsigned)(nib_plan_switch | (on ? nib_plan_checked : 0))) return 12;
        ++switches; checked+=on;
    }
    if (switches!=8 || checked!=2) return 13;
    n=load("/Applications/Plan.app/Contents/Resources/Gray.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=70 ||
        plan.link_count!=51 || updater()!=old) return 16;
    n=load("/Applications/Plan.app/Contents/Resources/Search.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=72 || plan.link_count!=51) return 17;
    unsigned field=0,control=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.kind==nib_search) {
            if (field || o.parent!=152 || o.ordinal!=13 || o.frame.w!=151 || o.frame.h!=22) return 18;
            field=o.uid;
        } else if (o.kind==nib_search_cell) {
            if (control || o.value.off>(unsigned)n || o.value.len>(unsigned)n-o.value.off ||
                o.key.off>(unsigned)n || o.key.len>(unsigned)n-o.key.off ||
                !equals(o.value,"needle") || !equals(o.key,"Search Filter")) return 19;
            control=o.parent;
        }
    }
    if (!field || field!=control) return 20;
    n=load("/Applications/Plan.app/Contents/Resources/Boxes.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=74 || plan.link_count!=51) return 23;
    unsigned vertical=0,horizontal=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.kind!=nib_separator) continue;
        if (o.parent!=152 || o.flags || o.tag || o.class_name.len || o.value.len || o.key.len ||
            o.on_image.len || o.mixed_image.len) return 24;
        if (o.ordinal==14 && o.frame.x==408 && o.frame.y==160 && o.frame.w==5 && o.frame.h==48) ++vertical;
        else if (o.ordinal==15 && o.frame.x==120 && o.frame.y==180 && o.frame.w==151 && o.frame.h==5) ++horizontal;
        else return 25;
    }
    if (vertical!=1 || horizontal!=1) return 26;
    n=load("/Applications/Plan.app/Contents/Resources/Popups.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=65 || plan.link_count!=56) return 27;
    unsigned popup=0,custom=0,cell=0,menu=0,actions=0,selected=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.kind==nib_popup) popup=o.uid;
        if (o.kind==nib_popup_subclass && equals(o.class_name,"VolumesPopUpButton")) custom=o.uid;
    }
    if (!popup || !custom || popup==custom) return 28;
    for (unsigned i=0;i<plan.object_count;++i)
        if (plan.objects[i].kind==nib_popup_cell && plan.objects[i].parent==popup) cell=plan.objects[i].uid;
    for (unsigned i=0;i<plan.object_count;++i)
        if (plan.objects[i].kind==nib_menu && plan.objects[i].parent==cell) menu=plan.objects[i].uid;
    if (!cell || !menu) return 29;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.parent!=menu) continue;
        if (o.flags&nib_plan_checked) {
            if (o.ordinal || !equals(o.value,"Any")) return 30;
            ++selected;
        }
        for (unsigned j=0;j<plan.link_count;++j) {
            struct nib_plan_link l=plan.links[j];
            if (l.source==o.uid && l.destination==cell && l.kind==nib_inline_action && equals(l.label,"_popUpItemAction:")) ++actions;
        }
    }
    if (selected!=1 || actions!=5) return 31;
    n=load("/Applications/Plan.app/Contents/Resources/Scroll.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=60 || plan.link_count!=51) return 33;
    unsigned scroll=view(nib_scroll,152,5,22,81,850,469);
    unsigned clip=view(nib_clip,scroll,0,1,0,848,468);
    if (!scroll || !clip || !view(nib_outline,clip,0,0,0,848,445) || !view(nib_header,scroll,1,0,0,848,17) ||
        !view(nib_scroller,scroll,2,1,119,223,15) || !view(nib_scroller,scroll,4,224,17,15,102)) return 34;
    n=load("/Applications/Plan.app/Contents/Resources/Column.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=62 || plan.link_count!=51) return 37;
    unsigned outline=view(nib_outline,clip,0,0,0,848,445),column=0,data=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.kind!=nib_column) continue;
        if (!outline || column || o.parent!=outline || o.ordinal || o.flags ||
            o.value.off>(unsigned)n || o.value.len>(unsigned)n-o.value.off ||
            o.key.off>(unsigned)n || o.key.len>(unsigned)n-o.key.off ||
            !equals(o.value,"Processes") || !equals(o.key,"children")) return 38;
        column=o.uid;
    }
    if (!column) return 39;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.parent!=column) continue;
        if (o.kind!=nib_text_cell || o.ordinal!=~0u || o.value.off>(unsigned)n ||
            o.value.len>(unsigned)n-o.value.off || !equals(o.value,"Text Cell")) return 40;
        ++data;
    }
    if (data!=1) return 41;
    n=load("/Applications/Plan.app/Contents/Resources/Tree.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=55 || plan.link_count!=53) return 45;
    unsigned tree=0, outlets=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        struct nib_plan_object o=plan.objects[i];
        if (o.kind==nib_tree && o.parent==plan.owner && equals(o.key,"children")) tree=o.uid;
    }
    for (unsigned i=0;i<plan.link_count;++i) {
        struct nib_plan_link l=plan.links[i];
        if (l.kind!=nib_outlet) continue;
        if (l.source==plan.delegate && l.destination==tree && equals(l.label,"treeController")) outlets|=1;
        if (l.source==tree && l.destination==plan.delegate && equals(l.label,"content")) outlets|=2;
    }
    if (!tree || outlets!=3) return 46;
    n=load("/Applications/Plan.app/Contents/Resources/BoundTree.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=61 || plan.link_count!=54) return 60;
    unsigned bound=0;
    for (unsigned i=0;i<plan.object_count;++i) {
        const struct nib_plan_object *o=&plan.objects[i];
        if (o->kind!=nib_tree) continue;
        struct nib_tree_bindings b=o->tree;
        if (b.model!=plan.delegate || b.outline!=outline || !equals(o->key,"children") ||
            !b.sort || !b.content || !b.arranged || b.sort==b.content || b.sort==b.arranged || b.content==b.arranged) return 61;
        ++bound;
    }
    if (bound!=1) return 62;
    n=load("/Applications/Plan.app/Contents/Resources/Reusable.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=62 ||
        plan.link_count!=51 || updater()!=old || view(nib_outline,clip,0,0,0,848,445)!=outline) return 42;
    n=load("/Applications/Plan.app/Contents/Resources/Prototype.nib");
    if (!n || !darwin_nib_startup_plan(archive,n,&plan) || plan.object_count!=62 ||
        plan.link_count!=51 || updater()!=old || view(nib_outline,clip,0,0,0,848,445)!=outline) return 47;
    n=load("/Applications/Plan.app/Contents/Resources/BadReusable.nib");
    memset(&plan,0x5a,sizeof plan);
    if (!n || darwin_nib_startup_plan(archive,n,&plan)) return 43;
    for (unsigned i=0;i<sizeof plan;++i) if (((unsigned char *)&plan)[i]!=0x5a) return 44;
    n=load("/Applications/Plan.app/Contents/Resources/BadScroll.nib");
    memset(&plan,0x5a,sizeof plan);
    if (!n || darwin_nib_startup_plan(archive,n,&plan)) return 35;
    for (unsigned i=0;i<sizeof plan;++i) if (((unsigned char *)&plan)[i]!=0x5a) return 36;
    n=load("/Applications/Plan.app/Contents/Resources/BadSearch.nib");
    memset(&plan,0x5a,sizeof plan);
    if (!n || darwin_nib_startup_plan(archive,n,&plan)) return 21;
    for (unsigned i=0;i<sizeof plan;++i) if (((unsigned char *)&plan)[i]!=0x5a) return 22;
    n=load("/Applications/Plan.app/Contents/Resources/BadSwitch.nib");
    memset(&plan,0x5a,sizeof plan);
    if (!n || darwin_nib_startup_plan(archive,n,&plan)) return 14;
    for (unsigned i=0;i<sizeof plan;++i) if (((unsigned char *)&plan)[i]!=0x5a) return 15;
    n=load("/Applications/Plan.app/Contents/Resources/Invalid.nib");
    memset(&plan,0x5a,sizeof plan);
    if (!n || darwin_nib_startup_plan(archive,n,&plan)) return 4;
    for (unsigned i=0;i<sizeof plan;++i) if (((unsigned char *)&plan)[i]!=0x5a) return 5;
    puts("nib popups: custom class preserved; five private item actions target the cell; Any selected");
    puts("nib boxes: vertical and horizontal separator frames in subview order; shared title not projected");
    puts("nib search: contents and placeholder projected; wrong private target rejected before output");
    puts("nib preflight: original and remapped updater identities; 8 switches, 2 checked; custom gray accepted; wrong cell and state rejected before output");
    return 0;
}
