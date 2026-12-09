/* Private to one translator activation. SPDP has already subtracted the
 * window's physical content origin. Only pixel -> point conversion remains. */
#include "../../services/darwin-armv6-focused-turn.h"
static struct { unsigned inside,down; uint32_t x,y; } pointer;
static struct focused_turn borrowed;
static long event_generation;
/* Distinct 64-byte-aligned guest identities, outside the work backing and
 * ordinary mapped regions. Never wrap/reuse one within an activation. */
static uint32_t next_event=0x40000000;

static int focused_frame(const uint64_t f[4],struct focused_turn *turn) {
    switch (f[1]) {
    case 0: case 2: {
        uint32_t x=f[3]>>32,y=f[3];
        if (x>=work_extent[0] || y>=work_extent[1]) return -EINVAL;
        pointer.x=x; pointer.y=y; pointer.inside=1;
        if (f[1]==0) pointer.down=0;
        else if (pointer.down) turn->type=focus_drag;
        break;
    }
    case 1: pointer.inside=pointer.down=0; turn->type=focus_leave; return 0;
    case 3: {
        unsigned state=f[3]>>32;
        if (!pointer.inside || (uint32_t)f[3]!=1 || state>1 || state==pointer.down) return -EINVAL;
        pointer.down=state; turn->type=state ? focus_down : focus_up; break;
    }
    case 4:
        if (f[3]>>32!=1 || (uint32_t)f[3]>127) return -EINVAL;
        turn->type=focus_key; turn->value=(uint32_t)f[3]; return 0;
    }
    if (!turn->type) return 0;
    if (!drawing.half_scale || next_event==0x80000000) return -EOVERFLOW;
    turn->value=next_event; next_event+=64;
    turn->point[0]=(float)pointer.x*2/drawing.half_scale;
    turn->point[1]=(float)pointer.y*2/drawing.half_scale;
    borrowed=*turn; event_generation=visible_generation;
    return 0;
}
