static inline long sys_openat(int dfd, const char *path, int flags, int mode) {
    register long x0 asm("x0") = dfd;
    register long x1 asm("x1") = (long)path;
    register long x2 asm("x2") = flags;
    register long x3 asm("x3") = mode;
    register long x8 asm("x8") = 56;
    asm volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x8) : "memory");
    return x0;
}
static inline long sys_write(int fd, const void *buf, long len) {
    register long x0 asm("x0") = fd;
    register long x1 asm("x1") = (long)buf;
    register long x2 asm("x2") = len;
    register long x8 asm("x8") = 64;
    asm volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x8) : "memory");
    return x0;
}
static inline void sys_exit_group(int code) {
    register long x0 asm("x0") = code;
    register long x8 asm("x8") = 94;
    asm volatile("svc #0" : : "r"(x0), "r"(x8));
    __builtin_unreachable();
}
void _start(void) {
    long fd = sys_openat(-100, "/dev/kmsg", 1, 0);
    const char msg[] = "<1>AURA-SIM ARM64 USERSPACE /init OK\n";
    if (fd >= 0) sys_write((int)fd, msg, sizeof(msg) - 1);
    sys_write(1, msg + 3, sizeof(msg) - 4);
    sys_exit_group(0);
}
