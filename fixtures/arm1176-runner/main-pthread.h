/* ARM32 libSystem 94.0.0: 1A543a matches the release load command;
 * 1C28 corroborates the layout but has a later library timestamp.
 * This is guest memory; names in it convey no rights in another activation. */
struct arm_main_pthread {
    unsigned sig, cleanup, lock, flags, guardsize, reserved[8], thread;
    unsigned start, arg, cancel, err_no, tsd[128], stack_top, stack_size, reply;
    unsigned cthread, free_stack, next, prev;
};
_Static_assert(__builtin_offsetof(struct arm_main_pthread,thread)==52 &&
               __builtin_offsetof(struct arm_main_pthread,tsd)==72 &&
               __builtin_offsetof(struct arm_main_pthread,reply)==0x250 &&
               sizeof(struct arm_main_pthread)==0x264,"early ARM pthread layout");
