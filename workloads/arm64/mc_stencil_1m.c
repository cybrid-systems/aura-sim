typedef unsigned int uint32_t;
typedef unsigned char uint8_t;

#define MAX_CORES 4
#define ROWS      64
#define COLS      64
#define STEPS     20
#define STACK_SZ  4096

static uint32_t grid0[ROWS][COLS];
static uint32_t grid1[ROWS][COLS];
static volatile uint32_t bar_cnt[STEPS + 2];
static volatile uint32_t done_cnt = 0;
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

static inline uint32_t atomic_inc(volatile uint32_t *ptr) {
    uint32_t val, tmp;
    __asm__ volatile(
        "1: ldaxr %w0, [%2]\n"
        "   add   %w0, %w0, #1\n"
        "   stlxr %w1, %w0, [%2]\n"
        "   cbnz  %w1, 1b\n"
        : "=&r"(val), "=&r"(tmp)
        : "r"(ptr)
        : "memory");
    return val;
}

static void barrier_wait(int round, uint32_t ncores) {
    atomic_inc(&bar_cnt[round]);
    while (bar_cnt[round] < ncores) {
        __asm__ volatile("dmb ish" ::: "memory");
    }
}

static void stencil_worker(uint32_t cid, uint32_t ncores) {
    uint32_t r_per = ROWS / ncores;
    uint32_t r0 = cid * r_per;
    uint32_t r1 = r0 + r_per;
    if (r0 == 0) r0 = 1;
    if (r1 == ROWS) r1 = ROWS - 1;

    for (int s = 0; s < STEPS; s++) {
        uint32_t (*src)[COLS] = (s & 1) ? grid1 : grid0;
        uint32_t (*dst)[COLS] = (s & 1) ? grid0 : grid1;
        for (uint32_t r = r0; r < r1; r++) {
            for (uint32_t c = 1; c < COLS - 1; c++) {
                uint32_t v = src[r - 1][c] + src[r + 1][c] + src[r][c - 1] + src[r][c + 1] + src[r][c];
                dst[r][c] = (v * 5u + 7u) >> 3;
            }
        }
        barrier_wait(s, ncores);
    }
    atomic_inc(&done_cnt);
}

static void print_hex32(const char *prefix, uint32_t v) {
    char buf[48];
    int p = 0;
    while (prefix[p]) { buf[p] = prefix[p]; p++; }
    buf[p++] = '0'; buf[p++] = 'x';
    const char *hex = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) buf[p++] = hex[(v >> (i * 4)) & 0xf];
    buf[p++] = '\n';
    sys_write(1, buf, p);
}

void _start(void) {
    const uint32_t ncores = NCORES;
    for (uint32_t r = 0; r < ROWS; r++) {
        for (uint32_t c = 0; c < COLS; c++) {
            uint32_t v = ((r * 73u + c * 19u + 11u) & 0x3ffu);
            grid0[r][c] = v;
            grid1[r][c] = v;
        }
    }
    for (uint32_t c = 1; c < ncores; c++) {
        long r = sys_clone(0x10f00UL, &stacks[c][STACK_SZ - 16]);
        if (r == 0) {
            stencil_worker(c, ncores);
            sys_exit(0);
        }
    }
    stencil_worker(0, ncores);
    while (done_cnt < ncores) {
        __asm__ volatile("dmb ish" ::: "memory");
    }
    uint32_t (*fin)[COLS] = (STEPS & 1) ? grid1 : grid0;
    uint32_t crc = 0x811c9dc5u;
    for (uint32_t r = 1; r < ROWS - 1; r++) {
        for (uint32_t c = 1; c < COLS - 1; c++) {
            crc = (crc ^ fin[r][c]) * 16777619u;
        }
    }
    print_hex32("MC_STENCIL_CRC=", crc);
    sys_exit_group(0);
}
