typedef unsigned int uint32_t;
typedef int int32_t;

static inline long sys_write(int fd, const void *buf, long len) {
    register long x0 asm("x0") = fd;
    register long x1 asm("x1") = (long)buf;
    register long x2 asm("x2") = len;
    register long x8 asm("x8") = 64;
    asm volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x8) : "memory");
    return x0;
}
static inline void sys_exit(int code) {
    register long x0 asm("x0") = code;
    register long x8 asm("x8") = 94;
    asm volatile("svc #0" : : "r"(x0), "r"(x8));
    __builtin_unreachable();
}

void _start(void) {
    int32_t grid[256], next[256];
    uint32_t rng = 0x9e3779b9u;
    for (int i = 0; i < 256; i++) {
        rng = rng * 1664525u + 1013904223u;
        grid[i] = (int32_t)((rng >> 16) & 0xffu) - 128;
    }
    uint32_t acc = 0;
    for (int step = 0; step < 300; step++) {
        for (int y = 1; y < 15; y++) {
            for (int x = 1; x < 15; x++) {
                int idx = y * 16 + x;
                int32_t v = grid[idx] * 4 + grid[idx - 1] + grid[idx + 1] + grid[idx - 16] + grid[idx + 16];
                v = v >> 3;
                if (v > 120) v = 120;
                else if (v < -120) v = -120;
                next[idx] = v;
                acc = (acc * 33u) ^ (uint32_t)(v + step + idx);
            }
        }
        for (int i = 0; i < 256; i++) grid[i] = next[i];
    }
    char out[20] = "STENCIL_CHK=0x0000\n";
    const char hex[] = "0123456789abcdef";
    out[14] = hex[(acc >> 12) & 0xf];
    out[15] = hex[(acc >> 8) & 0xf];
    out[16] = hex[(acc >> 4) & 0xf];
    out[17] = hex[acc & 0xf];
    sys_write(1, out, 19);
    sys_exit(0);
}
