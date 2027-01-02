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

#define NELEM 4096
static uint32_t src_arr[NELEM] __attribute__((aligned(64)));
static uint32_t dst_arr[NELEM] __attribute__((aligned(64)));
static volatile uint32_t shared_buckets[16] __attribute__((aligned(64)));
static volatile uint32_t done_cnt = 0;

static void worker(int tid) {
    int i0 = tid * (NELEM / MAX_CORES);
    int i1 = i0 + (NELEM / MAX_CORES);
    for (int rep = 0; rep < 360; rep++) {
        uint32_t local_acc = 0;
        for (int i = i0; i < i1; i++) {
            uint32_t v = src_arr[i] ^ (uint32_t)rep;
            uint32_t t = (v * 3u + 7u) ^ (v >> 3);
            dst_arr[i] = t;
            local_acc += t;
        }
        /* Periodic atomic reduction into shared cache line */
        atomic_add(&shared_buckets[(rep + tid) & 3], local_acc & 255u);
    }
    atomic_add(&done_cnt, 1);
    if (tid != 0) sys_exit(0);
}

void _start(void) {
    for (int i = 0; i < NELEM; i++) src_arr[i] = (uint32_t)(i * 13 + 5);
    for (int t = 1; t < MAX_CORES; t++) {
        long pid = sys_clone(0x00010f00UL, &stacks[t][STACK_SZ - 16]);
        if (pid == 0) worker(t);
    }
    worker(0);
    while (done_cnt < MAX_CORES) { __asm__ volatile("yield" ::: "memory"); }
    uint32_t crc = 0;
    for (int i = 0; i < 4; i++) crc = (crc * 31u) ^ shared_buckets[i];
    for (int i = 0; i < NELEM; i += 31) crc = (crc * 33u) ^ dst_arr[i];
    write_hex("HO_REDUCE_CRC=", crc);
    sys_exit_group(0);
}
