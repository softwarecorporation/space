/* Private state of the ordinary ARMv6 libSystem activation. All addresses
 * and callback cells in this structure are guest words, never host pointers. */
struct arm_mach_start {
    unsigned once, bootstrap, clock, semaphore, recycle, registered[3];
    unsigned atfork, previous_atfork, locale_key, used_keys[4];
};
