/* The caller has checked CFDataGetTypeID and owns data through this call. */
static long copy_input_bytes(const void *data, uint8_t *out, size_t capacity)
{
    if (*(const uint32_t *)(uintptr_t)(0x500d0000 + 4080) == UINT32_C(0x31574643)) { /* CFW1 */
        long n = -1;
        lock_slots();
        struct slot *s = data_slot_locked(data);
        if (s && (unsigned)s->length <= capacity) {
            n = s->length;
            const uint8_t *p = data_storage(s);
            for (long i = 0; i < n; ++i) out[i] = p[i];
        }
        unlock_slots();
        return n;
    }
    /* An older, single-context CF may have a different private data layout. */
    long (*length)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    if (!length || !bytes) return -1;
    long n = length(data);
    if ((unsigned long)n > capacity) return -1;
    const uint8_t *p = bytes(data);
    if (n && !p) return -1;
    for (long i = 0; i < n; ++i) out[i] = p[i];
    return n;
}
