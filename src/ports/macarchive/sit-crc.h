/* CRC-16/ARC, reflected polynomial 0xa001, initial value zero. Build the
 * 512-byte table only for a StuffIt extraction, once per invocation. */
static uint16_t sit_crc_table[256];
static void sit_crc_init(void) {
    for (unsigned i = 0; i < 256; ++i) {
        unsigned value = i;
        for (int bit = 0; bit < 8; ++bit)
            value = (value >> 1) ^ ((value & 1) ? 0xa001 : 0);
        sit_crc_table[i] = value;
    }
}

static uint16_t sit_crc(uint16_t value, const unsigned char *p, unsigned n) {
    while (n--)
        value = (value >> 8) ^ sit_crc_table[(value ^ *p++) & 255];
    return value;
}
