// workloads/arm64-fs/init_ub.c — Real ARM64 Linux EL0 /init verifying UB Remote Memory + URMA MMIO (#69)
typedef unsigned int uint32_t;
typedef unsigned long uint64_t;
typedef long ssize_t;

static inline long sys1(long n, long a0) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x8) : "memory");
    return x0;
}
static inline long sys3(long n, long a0, long a1, long a2) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x8) : "memory");
    return x0;
}
static inline long sys4(long n, long a0, long a1, long a2, long a3) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    register long x3 __asm__("x3") = a3;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x8) : "memory");
    return x0;
}
static inline long sys5(long n, long a0, long a1, long a2, long a3, long a4) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    register long x3 __asm__("x3") = a3;
    register long x4 __asm__("x4") = a4;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x8) : "memory");
    return x0;
}
static inline long sys6(long n, long a0, long a1, long a2, long a3, long a4, long a5) {
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    register long x3 __asm__("x3") = a3;
    register long x4 __asm__("x4") = a4;
    register long x5 __asm__("x5") = a5;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x8) : "memory");
    return x0;
}

#define SYS_openat     56
#define SYS_close      57
#define SYS_read       63
#define SYS_write      64
#define SYS_mount      40
#define SYS_mmap       222
#define SYS_exit_group 94
#define AT_FDCWD       -100
#define O_RDONLY       0
#define O_RDWR         2
#define O_SYNC         04010000
#define PROT_READ      1
#define PROT_WRITE     2
#define MAP_SHARED     1

void *memset(void *p, int c, unsigned long n) { unsigned char *b = (unsigned char *)p; for (unsigned long i = 0; i < n; i++) b[i] = (unsigned char)c; return p; }
static void klog(int kfd, const char *s) {
    long n = 0; while (s[n]) n++;
    sys3(SYS_write, kfd, (long)s, n);
}

void _start(void) {
    int kfd = (int)sys4(SYS_openat, AT_FDCWD, (long)"/dev/kmsg", O_RDWR, 0);
    // 1. Mount sysfs on /sys and verify Linux parsed the UB DTB node
    sys5(SYS_mount, (long)"sysfs", (long)"/sys", (long)"sysfs", 0, 0);
    char dtbuf[32];
    for (int i = 0; i < 32; i++) dtbuf[i] = 0;
    int dtfd = (int)sys4(SYS_openat, AT_FDCWD, (long)"/sys/firmware/devicetree/base/ub-controller@a000000/compatible", O_RDONLY, 0);
    long dtn = (dtfd >= 0) ? sys3(SYS_read, dtfd, (long)dtbuf, 16) : -1;
    if (dtfd >= 0) sys1(SYS_close, dtfd);
    int dt_ok = (dtn >= 14 && dtbuf[0] == 'h' && dtbuf[7] == 'u' && dtbuf[10] == 'u');

    // 2. Open /dev/mem and mmap UB remote memory (0x60000000) + URMA MMIO (0x0A000000)
    int mfd = (int)sys4(SYS_openat, AT_FDCWD, (long)"/dev/mem", O_RDWR | O_SYNC, 0);
    long rem_p  = (mfd >= 0) ? sys6(SYS_mmap, 0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, mfd, 0x60000000L) : -1;
    long urma_p = (mfd >= 0) ? sys6(SYS_mmap, 0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, mfd, 0x0A000000L) : -1;

    int ok = 0;
    if (rem_p > 0 && urma_p > 0) {
        volatile uint32_t *rem  = (volatile uint32_t *)rem_p;
        volatile uint32_t *urma = (volatile uint32_t *)urma_p;

        // 2a. Direct load/store to UB remote node memory (0x60000000)
        rem[0] = 0xCAFEBABEu;
        rem[1] = 0x12345678u;
        rem[64] = 0xDEADBEEFu; // offset 0x100
        uint32_t r0 = rem[0];
        uint32_t r1 = rem[1];

        // 2b. URMA MMIO: verify magic, launch async DMA COPY (0x60000100 -> 0x60000200, 16B)
        uint32_t magic = urma[0];
        urma[2] = 0x60000100u; // SRC_PA_LO
        urma[3] = 0;           // SRC_PA_HI
        urma[4] = 0x60000200u; // DST_PA_LO
        urma[5] = 0;           // DST_PA_HI
        urma[6] = 16;          // LEN
        urma[7] = 1;           // OP = DMA_COPY
        urma[8] = 1;           // DOORBELL

        uint32_t cq1  = urma[9];   // CQ_COUNT
        uint32_t irq1 = urma[11];  // IRQ_STATUS (GICv3 SPI 48 raised)
        uint32_t dst0 = rem[128];  // offset 0x200
        urma[11] = 1;              // Ack IRQ
        uint32_t irq_clr = urma[11];

        // 2c. URMA MMIO: remote ATOMIC_ADD (+0x100 to 0x60000004)
        urma[2] = 0x100u;      // delta
        urma[4] = 0x60000004u; // DST_PA_LO
        urma[7] = 2;           // OP = REMOTE_ATOMIC_ADD
        urma[8] = 1;           // DOORBELL
        uint32_t cq2   = urma[9];
        uint32_t r1_new = rem[1];
        uint32_t rtxns = urma[12];
        uint32_t girqs = urma[13];

        if (dt_ok && magic == 0x5542524Du &&
            r0 == 0xCAFEBABEu && r1 == 0x12345678u &&
            dst0 == 0xDEADBEEFu && cq1 == 1 && irq1 == 1 && irq_clr == 0 &&
            cq2 == 2 && r1_new == 0x12345778u && rtxns >= 4 && girqs == 2) {
            ok = 1;
        }
    }

    if (ok) {
        klog(kfd, "<1>AURA-SIM ARM64 LINUX UB+URMA OK (dt=huawei,ub-urma remote=0x60000000 urma=0x0a000000 cq=2 gic_irq=2)\n");
    } else {
        char dbg[64] = "<1>UB_DBG dt=0 mfd=0 rem=0 urma=0\n";
        dbg[13] = dt_ok ? '1' : '0';
        dbg[19] = (mfd >= 0) ? ('0' + (mfd & 7)) : 'E';
        dbg[25] = (rem_p > 0) ? '1' : 'E';
        dbg[32] = (urma_p > 0) ? '1' : 'E';
        klog(kfd, dbg);
    }
    sys1(SYS_exit_group, ok ? 0 : 1);
    __builtin_unreachable();
}
