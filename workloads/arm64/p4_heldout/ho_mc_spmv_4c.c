typedef unsigned int uint32_t;
typedef unsigned char uint8_t;
#define MAX_CORES 4
#define STACK_SZ  4096
static uint8_t stacks[MAX_CORES][STACK_SZ] __attribute__((aligned(16)));
static inline long sys_write(int fd, const void *buf, long len) {
    register long x0 __asm__("x0") = fd;
    register long x1 __asm__("x1") = (long)buf;
    register long x2 __asm__("x2") = len;
    register long x8 __asm__("x8") = 64;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x8) : "memory");
    return x0;
}
static inline void sys_exit(int code) {
    register long x0 __asm__("x0") = code;
    register long x8 __asm__("x8") = 93;
    __asm__ volatile("svc #0" :: "r"(x0), "r"(x8));
    for (;;) {}
}
static inline void sys_exit_group(int code) {
    register long x0 __asm__("x0") = code;
    register long x8 __asm__("x8") = 94;
    __asm__ volatile("svc #0" :: "r"(x0), "r"(x8));
    for (;;) {}
}
static inline long sys_clone(unsigned long flags, void *child_stack) {
    register long x0 __asm__("x0") = (long)flags;
    register long x1 __asm__("x1") = (long)child_stack;
    register long x2 __asm__("x2") = 0;
    register long x3 __asm__("x3") = 0;
    register long x4 __asm__("x4") = 0;
    register long x8 __asm__("x8") = 220;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x8) : "memory");
    return x0;
}
static inline uint32_t atomic_add(volatile uint32_t *ptr, uint32_t delta) {
    uint32_t val, tmp;
    __asm__ volatile(
        "1: ldaxr %w0, [%2]\n"
        "   add   %w0, %w0, %w3\n"
        "   stlxr %w1, %w0, [%2]\n"
        "   cbnz  %w1, 1b\n"
        : "=&r"(val), "=&r"(tmp) : "r"(ptr), "r"(delta) : "memory");
    return val;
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
    sys_write(1, buf, i);
}

#define NROWS 512
#define NNZ_PER_ROW 16
#define NNZ (NROWS * NNZ_PER_ROW)
static uint32_t row_ptr[NROWS + 1];
static uint32_t col_idx[NNZ];
static uint32_t vals[NNZ];
static uint32_t vec_x[NROWS];
static uint32_t vec_y[NROWS];
static volatile uint32_t done_cnt = 0;

static void worker(int tid) {
    int r0 = tid * (NROWS / MAX_CORES);
    int r1 = r0 + (NROWS / MAX_CORES);
    for (int rep = 0; rep < 280; rep++) {
        for (int r = r0; r < r1; r++) {
            uint32_t s = (uint32_t)rep;
            uint32_t p0 = row_ptr[r], p1 = row_ptr[r + 1];
            for (uint32_t p = p0; p < p1; p++) {
                s += vals[p] * vec_x[col_idx[p]];
            }
            vec_y[r] = s;
        }
    }
    atomic_add(&done_cnt, 1);
    if (tid != 0) sys_exit(0);
}

void _start(void) {
    uint32_t x = 0x31415927u;
    for (int i = 0; i < NROWS; i++) vec_x[i] = (uint32_t)(i * 7 + 3);
    for (int r = 0; r < NROWS; r++) {
        row_ptr[r] = (uint32_t)(r * NNZ_PER_ROW);
        for (int k = 0; k < NNZ_PER_ROW; k++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            col_idx[r * NNZ_PER_ROW + k] = (uint32_t)((r + (int)(x & 63u)) & (NROWS - 1));
            vals[r * NNZ_PER_ROW + k]    = (x & 31u) + 1u;
        }
    }
    row_ptr[NROWS] = NNZ;
    for (int t = 1; t < MAX_CORES; t++) {
        long pid = sys_clone(0x00010f00UL, &stacks[t][STACK_SZ - 16]);
        if (pid == 0) worker(t);
    }
    worker(0);
    while (done_cnt < MAX_CORES) { __asm__ volatile("yield" ::: "memory"); }
    uint32_t crc = 0;
    for (int i = 0; i < NROWS; i++) crc = (crc * 31u) ^ vec_y[i];
    write_hex("HO_SPMV_CRC=", crc);
    sys_exit_group(0);
}
