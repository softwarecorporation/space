#include "darwin-nib-plan.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static unsigned char archive[36864];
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
    n=load("/Applications/Plan.app/Contents/Resources/Invalid.nib");
    memset(&plan,0x5a,sizeof plan);
    if (!n || darwin_nib_startup_plan(archive,n,&plan)) return 4;
    for (unsigned i=0;i<sizeof plan;++i) if (((unsigned char *)&plan)[i]!=0x5a) return 5;
    puts("nib preflight: original and remapped updater identities; wrong cell rejected before output");
    return 0;
}
