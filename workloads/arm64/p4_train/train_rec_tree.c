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

/* Training ELF 1: Recursive 2-branch call/return tree with stack frames & mixed branches */
static uint32_t tbl[512] __attribute__((aligned(64)));

__attribute__((noinline))
static uint32_t eval_tree(int depth, uint32_t key) {
    if (depth <= 0) {
        uint32_t v = tbl[key & 511];
        return (v & 1) ? (v + key) : (v ^ (key >> 1));
    }
    uint32_t l = eval_tree(depth - 1, key * 3 + 1);
    uint32_t r = eval_tree(depth - 1, key * 5 + 7);
    asm volatile("" : "+r"(l), "+r"(r));
    if ((l ^ r) & 4) return (l + r) ^ (uint32_t)depth;
    return (l - r) + (key & 15);
}

void _start(void) {
    uint32_t x = 0x13579bdfu;
    for (int i = 0; i < 512; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; tbl[i] = x; }
    uint32_t crc = 0;
    for (int rep = 0; rep < 20; rep++) {
        crc ^= eval_tree(10, (uint32_t)rep * 17 + 3);
    }
    write_hex("TR_REC_CRC=", crc);
    exit0();
}
