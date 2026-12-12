/* Entry for a separate v85-derived control. Keep its original category
 * metadata and IMPs, and call through its actual two-level pointer slots. */
void observe(void) {
    typedef unsigned (*send_fn)(unsigned,const char *);
    send_fn send=*(send_fn *)0x4068;
    unsigned keyboard=send(*(unsigned *)0x6000,"sharedInstance");
    int ok=keyboard && !send(keyboard,"autoCapitalizationPreference") &&
        !send(keyboard,"autoCorrectionPreference") && send(keyboard,"retainCount")==1;
    (*(void (**)(int))0x4060)(ok ? 151 : 1);
}
