typedef unsigned int uint32_t;
typedef unsigned char uint8_t;

#define MAX_CORES 4
#define N_ELEMS   4096
#define N_ITERS   28
#define STACK_SZ  4096

static uint32_t arr_a[N_ELEMS];
static uint32_t arr_b[N_ELEMS];
static volatile uint32_t partial_sum[MAX_CORES];
static volatile uint32_t bar_cnt[2 * N_ITERS + 4];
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

static void worker_body(uint32_t cid, uint32_t ncores) {
    uint32_t chunk = N_ELEMS / ncores;
    uint32_t start = cid * chunk;
    uint32_t end   = start + chunk;
    uint32_t acc   = 0;
    for (int it = 0; it < N_ITERS; it++) {
        uint32_t local = 0;
        for (uint32_t i = start; i < end; i++) {
            uint32_t a = arr_a[i] ^ (uint32_t)(it * 131);
            uint32_t b = arr_b[i] + (uint32_t)(it * 17);
            local += (a * b) ^ (local >> 5);
        }
        acc ^= (local + (uint32_t)it * 2654435761u);
        partial_sum[cid] = acc;
        barrier_wait(it, ncores);
        /* Cross-core coherent read of neighbor's partial sum */
        uint32_t peer = (cid + 1) % ncores;
        acc ^= (partial_sum[peer] >> 3);
        barrier_wait(N_ITERS + it, ncores);
    }
    partial_sum[cid] = acc;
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
    /* Default 4 cores; configurable via arr_a[0] override or fixed 4-core SMP */
    const uint32_t ncores = NCORES;
    for (uint32_t i = 0; i < N_ELEMS; i++) {
        arr_a[i] = (i * 1103515245u + 12345u) & 0xffffu;
        arr_b[i] = ((N_ELEMS - i) * 214013u + 2531011u) & 0xffffu;
    }
    /* CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD = 0x10f00 */
    for (uint32_t c = 1; c < ncores; c++) {
        long r = sys_clone(0x10f00UL, &stacks[c][STACK_SZ - 16]);
        if (r == 0) {
            worker_body(c, ncores);
            sys_exit(0);
        }
    }
    worker_body(0, ncores);
    while (done_cnt < ncores) {
        __asm__ volatile("dmb ish" ::: "memory");
    }
    uint32_t crc = 0x9e3779b9u;
    for (uint32_t c = 0; c < ncores; c++) {
        crc = ((crc << 5) | (crc >> 27)) ^ partial_sum[c];
    }
    print_hex32("MC_DOT_CRC=", crc);
    sys_exit_group(0);
}
