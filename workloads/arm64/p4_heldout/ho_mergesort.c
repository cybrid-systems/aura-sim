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
    char buf[48]; int i = 0;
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

static uint32_t ms_a[1024] __attribute__((aligned(64)));
static uint32_t ms_tmp[1024] __attribute__((aligned(64)));

__attribute__((noinline))
static void msort(int lo, int hi) {
    if (hi - lo <= 1) return;
    int mid = (lo + hi) >> 1;
    msort(lo, mid);
    msort(mid, hi);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        if (ms_a[i] <= ms_a[j]) ms_tmp[k++] = ms_a[i++];
        else                    ms_tmp[k++] = ms_a[j++];
    }
    while (i < mid) ms_tmp[k++] = ms_a[i++];
    while (j < hi)  ms_tmp[k++] = ms_a[j++];
    for (int p = lo; p < hi; p++) ms_a[p] = ms_tmp[p];
}

void _start(void) {
    uint32_t crc = 0, x = 0x51a7c3d9u;
    for (int rep = 0; rep < 6; rep++) {
        for (int i = 0; i < 1024; i++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            ms_a[i] = x & 65535u;
        }
        msort(0, 1024);
        for (int i = 0; i < 1024; i += 7) crc = (crc * 31u) ^ ms_a[i];
    }
    write_hex("HO_MSORT_CRC=", crc);
    exit0();
}
