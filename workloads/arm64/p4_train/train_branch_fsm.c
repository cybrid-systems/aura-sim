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

/* Training ELF 2: Data-dependent branch FSM + switch table + mixed short loops */
static uint32_t stream[4096] __attribute__((aligned(64)));

__attribute__((noinline))
static uint32_t run_fsm(int n) {
    uint32_t st = 0, acc = 0x9e3779b9u;
    for (int i = 0; i < n; i++) {
        uint32_t v = stream[i & 4095];
        switch (st & 7) {
            case 0: acc += v; st = (v & 1) ? 1 : 2; break;
            case 1: acc ^= (v << 3); st = (v & 2) ? 3 : 4; break;
            case 2: acc -= (v >> 2); st = (v & 4) ? 5 : 0; break;
            case 3: acc = (acc * 3) + v; st = (v & 8) ? 6 : 1; break;
            case 4: acc ^= (v >> 5); st = (v & 16) ? 7 : 2; break;
            case 5: acc += (v & 255); st = (v & 32) ? 0 : 3; break;
            case 6: acc -= (v & 1023); st = (v & 64) ? 4 : 5; break;
            default: acc ^= (v + st); st = (v & 128) ? 2 : 6; break;
        }
        int k = (int)(v & 7);
        for (int j = 0; j < k; j++) acc = (acc ^ (acc >> 3)) + (uint32_t)j;
    }
    return acc;
}

void _start(void) {
    uint32_t x = 0x2468ace1u;
    for (int i = 0; i < 4096; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; stream[i] = x; }
    uint32_t crc = run_fsm(20000);
    write_hex("TR_FSM_CRC=", crc);
    exit0();
}
