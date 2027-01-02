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

#define RING_SZ  64
#define RING_MSK (RING_SZ - 1)
#define N_ITEMS  20000
#define STACK_SZ 4096

static volatile uint32_t ring[RING_SZ] __attribute__((aligned(64)));
static volatile uint32_t head __attribute__((aligned(64))) = 0;
static volatile uint32_t tail __attribute__((aligned(64))) = 0;
static volatile uint32_t cons_crc = 0;
static volatile uint32_t cons_done = 0;
static uint8_t child_stack[STACK_SZ] __attribute__((aligned(16)));

static inline uint32_t mix_work(uint32_t x) {
    x ^= (x >> 13);
    x *= 0x5bd1e995u;
    x ^= (x >> 15);
    x += 0x9e3779b9u;
    x ^= (x >> 7);
    x *= 0x27d4eb2du;
    return x ^ (x >> 11);
}

static void consumer(void) {
    uint32_t t = 0;
    uint32_t crc = 0x811c9dc5u;
    while (t < N_ITEMS) {
        while (head == t) { __asm__ volatile("dmb ish" ::: "memory"); }
        __asm__ volatile("dmb ish" ::: "memory");
        uint32_t val = ring[t & RING_MSK];
        uint32_t h1 = mix_work(val ^ t);
        uint32_t h2 = mix_work(h1 + (val >> 3));
        crc = (crc ^ h2) * 16777619u;
        t++;
        __asm__ volatile("dmb ish" ::: "memory");
        atomic_add(&tail, 1);
    }
    cons_crc = crc;
    __asm__ volatile("dmb ish" ::: "memory");
    atomic_add(&cons_done, 1);
}

void _start(void) {
    if (sys_clone(0x10f00UL, &child_stack[STACK_SZ - 16]) == 0) {
        consumer();
        sys_exit(0);
    }
    uint32_t h = 0;
    uint32_t seed = 0x12345678u;
    while (h < N_ITEMS) {
        while ((h - tail) >= RING_SZ) { __asm__ volatile("dmb ish" ::: "memory"); }
        seed = mix_work(seed + h);
        uint32_t payload = mix_work(seed ^ (h * 2654435761u));
        ring[h & RING_MSK] = payload;
        __asm__ volatile("dmb ish" ::: "memory");
        h++;
        atomic_add(&head, 1);
    }
    while (cons_done == 0) { __asm__ volatile("dmb ish" ::: "memory"); }
    print_hex32("MC_PRODCONS_CRC=", cons_crc);
    sys_exit_group(0);
}
