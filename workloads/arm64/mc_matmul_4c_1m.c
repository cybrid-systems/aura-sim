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

#define NCORES 4
#define N      48
#define ROUNDS 2
#define STACK_SZ 4096

static uint32_t mat_a[N * N];
static uint32_t mat_b[N * N];
static uint32_t mat_c[N * N];
static volatile uint32_t bar_cnt[ROUNDS + 2];
static volatile uint32_t done_cnt = 0;
static volatile uint32_t init_pad = 1;
static uint8_t stacks[NCORES][STACK_SZ] __attribute__((aligned(16)));

static void barrier_wait(int r) {
    atomic_add(&bar_cnt[r], 1);
    while (bar_cnt[r] < NCORES) { __asm__ volatile("dmb ish" ::: "memory"); }
}

static void worker(uint32_t cid) {
    uint32_t r0 = cid * (N / NCORES);
    uint32_t r1 = r0 + (N / NCORES);
    for (int rd = 0; rd < ROUNDS; rd++) {
        for (uint32_t i = r0; i < r1; i++) {
            for (uint32_t j = 0; j < N; j++) {
                uint32_t sum = (uint32_t)(rd * 17);
                for (uint32_t k = 0; k < N; k++) {
                    sum += mat_a[i * N + k] * mat_b[k * N + j];
                }
                mat_c[i * N + j] = sum ^ (sum >> 11);
            }
        }
        barrier_wait(rd);
    }
    atomic_add(&done_cnt, 1);
}

void _start(void) {
    for (uint32_t i = 0; i < N * N; i++) {
        mat_a[i] = (i * 1103515245u + 12345u) & 0xffu;
        mat_b[i] = ((N * N - i) * 214013u + 2531011u) & 0xffu;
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
    for (uint32_t i = 0; i < N * N; i++) crc = (crc ^ mat_c[i]) * 16777619u;
    print_hex32("MC_MATMUL_CRC=", crc);
    sys_exit_group(0);
}
