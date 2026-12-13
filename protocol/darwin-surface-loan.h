/* Space x86-64 Darwin loan ABI. Surface-local pointer coordinates have a
 * top-left origin. All ring entries and syscall arguments are 64-bit words. */
#pragma once
#define SPACE_LOAN_RING       0x62001000UL
#define SPACE_BOUNDED_PIXELS  0x62000000UL
#define SPACE_MODAL_PIXELS    0x62200000UL
#define SPACE_WORK_PIXELS     0x64000000UL
#define SPACE_WORK_LIMIT      0x02000000UL
#define SPACE_MODAL_WIDTH     780
#define SPACE_MODAL_HEIGHT    360
#define SPACE_SURFACE_SUBMIT  0x3000110L
#define SPACE_SEAT_POLL       0x3000111L
#define SPACE_SEAT_QUERY      0x3000112L
#define SPACE_SEAT_WAIT       0x3000116L /* WAIT(generation, 0): sleep until input */
#define SPACE_WAIT_ONE_TICK   1L /* WAIT(generation, 1): 0 after one empty wake, no frame */
#define SPACE_WAIT_SECONDARY  2L /* WAIT flag: also accept button 2 (right) */
#define SPACE_MODAL_POLL      SPACE_SEAT_POLL
#define SPACE_MODAL_QUERY     SPACE_SEAT_QUERY
/* Main context only; these operations return -EACCES on a dispatch worker.
 * QUERY(0) -> live generation or -EACCES; never probe an unknown mapping.
 * SUBMIT(generation) -> 0 or -errno. POLL(generation) -> 1: one SEAT frame
 * on the drained ring, 0: no event, or -errno. Errors use Darwin carry/errno.
 * op 0 ENTER: arg0=0, arg1=x<<32|y; op 1 LEAVE: args 0; op 2 MOTION:
 * ticks, x<<32|y; op 3 BUTTON: ticks, state<<32|button (1 left, 2 right); op 4 KEYBOARD:
 * ticks, 1<<32|normalized key. Button position is last ENTER/MOTION. */

/* Main-context metadata grant: (byte count, writable destination) -> 0.
 * 16 bytes: work area x,y,w,h; 40: the same prefix, output x,y,w,h, then
 * scale numerator and denominator. Rectangles are top-left logical units;
 * all fields are little-endian signed i32. Neither form grants pixels. */
#define SPACE_OUTPUT_WORK_AREA 0x3000114L

/* Deferred window loan. SHOW(0, pointer to four logical i32)
 * attaches the exact backing and returns its generation. KEY(1, generation)
 * and HIDE(2, generation) require the live focused attachment. A plain work
 * loan has no seat. A fixed modal starts visible and takes SHOW(0, NULL)
 * only. HIDE keeps the backing mapped but withdraws input and presentation.
 * Reattaching a focused work or modal loan renews its ticket. DESTROY is final.
 * Following a successful SHOW, ring u64 slots 509,510,511 report physical
 * width<<16|height, output generation (zero for bounded), loan generation.
 * These words describe the mapped backing; they do not authorize a submit. */
#define SPACE_SURFACE_WINDOW 0x3000115L

/* ARM translator bus ABI, not UIKit pointers: while a work surface is shown,
 * two read-only u32 pixel extents and exactly w*h*4 bytes of RW/NX XRGB. */
#define SPACE_ARM_WORK_EXTENT 0x30000000u
#define SPACE_ARM_WORK_PIXELS 0x31000000u
