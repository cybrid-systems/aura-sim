typedef unsigned char uint8_t;
typedef unsigned int uint32_t;
typedef unsigned long uint64_t;
static void write_str(const char *s, long len) {
    register long x8 asm("x8") = 64;
    register long x0 asm("x0") = 1;
    register long x1 asm("x1") = (long)s;
    register long x2 asm("x2") = len;
    asm volatile("svc #0" :: "r"(x8), "r"(x0), "r"(x1), "r"(x2) : "memory");
}
static void write_hex(const char *pfx, uint32_t v) {
    char buf[48];
    int i = 0;
    while (pfx[i]) { buf[i] = pfx[i]; i++; }
    buf[i++] = '0'; buf[i++] = 'x';
    for (int s = 28; s >= 0; s -= 4) {
        int d = (v >> s) & 15;
        buf[i++] = (char)(d < 10 ? ('0' + d) : ('a' + d - 10));
    }
    buf[i++] = '\n';
    write_str(buf, i);
}
static void exit0(void) {
    register long x8 asm("x8") = 93;
    register long x0 asm("x0") = 0;
    asm volatile("svc #0" :: "r"(x8), "r"(x0));
    __builtin_unreachable();
}

/* Training ELF 3: Strided byte-store marking across L1D/L2 with varied strides */
static uint8_t grid[65536] __attribute__((aligned(64)));

void _start(void) {
    for (int i = 0; i < 65536; i++) grid[i] = 0;
    const int strides[8] = { 3, 5, 7, 13, 19, 31, 47, 67 };
    for (int rep = 0; rep < 3; rep++) {
        for (int s = 0; s < 8; s++) {
            int st = strides[s];
            uint8_t val = (uint8_t)(s + rep + 1);
            for (int j = st; j < 65536; j += st) {
                grid[j] = val;
            }
        }
    }
    uint32_t crc = 0;
    for (int i = 0; i < 65536; i += 17) crc = (crc * 31) ^ grid[i];
    write_hex("TR_MARK_CRC=", crc);
    exit0();
}
