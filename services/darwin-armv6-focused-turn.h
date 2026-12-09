/* Private WAIT result shared by the CPL3 translator and ARM UIKit. Idle and
 * leave are routing signals, not GSEvents. POLL still returns a raw SPDP frame. */
#include <stdint.h>
enum { focus_idle=0, focus_down=1, focus_up=2, focus_drag=6, focus_key=10, focus_leave=11 };
struct focused_turn { uint32_t type, value; float point[2]; };
_Static_assert(sizeof(struct focused_turn)==16,"ARM window-local input turn");
