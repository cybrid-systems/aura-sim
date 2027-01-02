typedef unsigned int uint32_t;
typedef unsigned char uint8_t;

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
        : "=&r"(val), "=&r"(tmp)
        : "r"(ptr), "r"(delta)
        : "memory");
    return val;
}
static void print_hex32(const char *prefix, uint32_t v) {
    char buf[64];
    int p = 0;
    while (prefix[p]) { buf[p] = prefix[p]; p++; }
    buf[p++] = '0'; buf[p++] = 'x';
    const char *hex = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) buf[p++] = hex[(v >> (i * 4)) & 0xf];
    buf[p++] = '\n';
    sys_write(1, buf, p);
}

#define NCORES   4
#define N_ELEMS  4096
#define N_ROUNDS 24
#define NBINS    16
#define STACK_SZ 4096

static uint32_t data[N_ELEMS];
/* All 16 uint32_t bins fit in a SINGLE 64-byte cache line -> heavy cross-core false sharing */
static volatile uint32_t global_hist[NBINS] __attribute__((aligned(64)));
static volatile uint32_t bar_cnt[N_ROUNDS + 2];
static volatile uint32_t done_cnt = 0;
static uint8_t stacks[NCORES][STACK_SZ] __attribute__((aligned(16)));

static void barrier_wait(int r) {
    atomic_add(&bar_cnt[r], 1);
    while (bar_cnt[r] < NCORES) { __asm__ volatile("dmb ish" ::: "memory"); }
}

static void worker(uint32_t cid) {
    uint32_t chunk = N_ELEMS / NCORES;
    uint32_t s = cid * chunk, e = s + chunk;
    for (int rd = 0; rd < N_ROUNDS; rd++) {
        uint32_t local_b[NBINS];
        for (int b = 0; b < NBINS; b++) local_b[b] = 0;
        for (uint32_t i = s; i < e; i++) {
            uint32_t v = (data[i] + (uint32_t)(rd * 31 + cid * 7));
            v ^= (v >> 4);
            v *= 2654435761u;
            local_b[(v >> 28) & 15u] += 1u;
        }
        /* Merge all 16 bins into the single false-shared cache line using LDAXR/STLXR */
        for (int b = 0; b < NBINS; b++) {
            atomic_add(&global_hist[(b + cid) & 15], local_b[(b + cid) & 15]);
        }
        barrier_wait(rd);
    }
    atomic_add(&done_cnt, 1);
}

void _start(void) {
    for (uint32_t i = 0; i < N_ELEMS; i++) {
        data[i] = (i * 1664525u + 1013904223u);
    }
    for (uint32_t c = 1; c < NCORES; c++) {
        if (sys_clone(0x10f00UL, &stacks[c][STACK_SZ - 16]) == 0) {
            worker(c);
            sys_exit(0);
        }
    }
    worker(0);
    while (done_cnt < NCORES) { __asm__ volatile("dmb ish" ::: "memory"); }
    uint32_t crc = 0x811c9dc5u;
    for (int b = 0; b < NBINS; b++) crc = (crc ^ global_hist[b]) * 16777619u;
    print_hex32("MC_HIST_CRC=", crc);
    sys_exit_group(0);
}
