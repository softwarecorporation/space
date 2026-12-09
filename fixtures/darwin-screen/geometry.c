#include "../../services/darwin-screen-geometry.h"
#include <assert.h>

int main(void)
{
    /* The real desktop currently has symmetric top and bottom insets. This
     * control would fail if the adapter simply copied the top inset as y. */
    struct screen_logical_rect output = {-400,INT32_MAX-200,800,600};
    struct screen_logical_rect work = {-375,INT32_MAX-180,750,500};
    struct screen_rect f = primary_rect(output,output), v = primary_rect(output,work);
    assert(f.x == 0 && f.y == 0 && f.w == 800 && f.h == 600);
    assert(v.x == 25 && v.y == 80 && v.w == 750 && v.h == 500);
}
