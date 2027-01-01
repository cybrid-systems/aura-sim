typedef unsigned char uint8_t;
typedef unsigned long uint64_t;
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
    static const char msg[] = "hello_libc aarch64 se ok\n";
    volatile uint64_t acc = 0;
    for (uint64_t i = 1; i <= 500; i++) acc += i * 3 + (i ^ 0x5a);
    sys_write(1, msg, sizeof(msg) - 1);
    sys_exit((int)(acc == 500394 ? 0 : 1));
}
