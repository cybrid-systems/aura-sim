// workloads/arm64-fs/init_ub.c — Real ARM64 Linux EL0 /init loading ub_urma.ko and driving /dev/ub_urma (#69)
typedef unsigned int __u32;
typedef unsigned long long __u64;

struct ub_rem_rw {
    __u32 offset;
    __u32 value;
};

struct ub_urma_req {
    __u64 src_pa;
    __u64 dst_pa;
    __u32 len;
    __u32 op;
    __u32 cq_count;
    __u32 irq_count;
    __u32 remote_txns;
};

/* Standard Linux _IOW/_IOWR encodings matching ub_urma_uapi.h */
#define UB_URMA_IOC_REM_WRITE32 0x40085501UL /* _IOW('U', 1, 8)  */
#define UB_URMA_IOC_REM_READ32  0xC0085502UL /* _IOWR('U', 2, 8) */
#define UB_URMA_IOC_SUBMIT      0xC0285503UL /* _IOWR('U', 3, 40) */

#define SYS_ioctl        29
#define SYS_mount        40
#define SYS_openat       56
#define SYS_close        57
#define SYS_write        64
#define SYS_exit_group   94
#define SYS_finit_module 273
#define AT_FDCWD         -100
#define O_RDONLY         0
#define O_RDWR           2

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

void *memset(void *p, int c, unsigned long n) {
    unsigned char *b = (unsigned char *)p;
    for (unsigned long i = 0; i < n; i++) b[i] = (unsigned char)c;
    return p;
}

static void klog(int kfd, const char *s) {
    long n = 0; while (s[n]) n++;
    sys3(SYS_write, kfd, (long)s, n);
}

void _start(void) {
    /* Mount devtmpfs on /dev so misc_register("ub_urma") creates /dev/ub_urma automatically */
    sys5(SYS_mount, (long)"devtmpfs", (long)"/dev", (long)"devtmpfs", 0, 0);
    int kfd = (int)sys4(SYS_openat, AT_FDCWD, (long)"/dev/kmsg", O_RDWR, 0);

    /* 1. Load out-of-tree kernel driver /ub_urma.ko via finit_module() */
    int kofd = (int)sys4(SYS_openat, AT_FDCWD, (long)"/ub_urma.ko", O_RDONLY, 0);
    long mod_rc = (kofd >= 0) ? sys3(SYS_finit_module, kofd, (long)"", 0) : -1;
    if (kofd >= 0) sys1(SYS_close, kofd);

    /* 2. Open /dev/ub_urma char device created by ub_urma.ko */
    int ufd = (int)sys4(SYS_openat, AT_FDCWD, (long)"/dev/ub_urma", O_RDWR, 0);
    int ok = 0;
    long rc1 = -1, rc2 = -1;
    struct ub_urma_req req1, req2;
    memset(&req1, 0, sizeof(req1));
    memset(&req2, 0, sizeof(req2));

    if (mod_rc == 0 && ufd >= 0) {
        /* 2a. Direct load/store to UB remote memory (0x60000000) via driver */
        struct ub_rem_rw rw;
        rw.offset = 0x000; rw.value = 0xCAFEBABEu;
        sys3(SYS_ioctl, ufd, UB_URMA_IOC_REM_WRITE32, (long)&rw);
        rw.offset = 0x004; rw.value = 0x12345678u;
        sys3(SYS_ioctl, ufd, UB_URMA_IOC_REM_WRITE32, (long)&rw);
        rw.offset = 0x100; rw.value = 0xDEADBEEFu;
        sys3(SYS_ioctl, ufd, UB_URMA_IOC_REM_WRITE32, (long)&rw);

        struct ub_rem_rw rd0 = { 0x000, 0 }, rd1 = { 0x004, 0 };
        sys3(SYS_ioctl, ufd, UB_URMA_IOC_REM_READ32, (long)&rd0);
        sys3(SYS_ioctl, ufd, UB_URMA_IOC_REM_READ32, (long)&rd1);

        /* 2b. IRQ-driven async URMA DMA_COPY (0x60000100 -> 0x60000200, 16B) */
        req1.src_pa = 0x60000100ULL;
        req1.dst_pa = 0x60000200ULL;
        req1.len    = 16;
        req1.op     = 1;
        rc1 = sys3(SYS_ioctl, ufd, UB_URMA_IOC_SUBMIT, (long)&req1);

        struct ub_rem_rw rd_dst = { 0x200, 0 };
        sys3(SYS_ioctl, ufd, UB_URMA_IOC_REM_READ32, (long)&rd_dst);

        /* 2c. IRQ-driven async URMA REMOTE_ATOMIC_ADD (+0x100 to 0x60000004) */
        req2.src_pa = 0x100ULL;
        req2.dst_pa = 0x60000004ULL;
        req2.len    = 4;
        req2.op     = 2;
        rc2 = sys3(SYS_ioctl, ufd, UB_URMA_IOC_SUBMIT, (long)&req2);

        struct ub_rem_rw rd1_new = { 0x004, 0 };
        sys3(SYS_ioctl, ufd, UB_URMA_IOC_REM_READ32, (long)&rd1_new);

        if (rd0.value == 0xCAFEBABEu && rd1.value == 0x12345678u &&
            rc1 == 0 && req1.cq_count == 1 && req1.irq_count == 1 && rd_dst.value == 0xDEADBEEFu &&
            rc2 == 0 && req2.cq_count == 2 && req2.irq_count == 2 && rd1_new.value == 0x12345778u) {
            ok = 1;
        }
        sys1(SYS_close, ufd);
    }

    if (ok) {
        klog(kfd, "<1>AURA-SIM ARM64 KERNEL UB_URMA DRIVER OK (dev=/dev/ub_urma cq=2 irq=2)\n");
    } else {
        char dbg[64] = "<1>UB_DRV_DBG mod=0 ufd=0 rc1=0 rc2=0\n";
        dbg[18] = (mod_rc == 0) ? '0' : 'E';
        dbg[24] = (ufd >= 0) ? ('0' + (ufd & 7)) : 'E';
        dbg[30] = (rc1 == 0) ? '0' : 'E';
        dbg[36] = (rc2 == 0) ? '0' : 'E';
        klog(kfd, dbg);
    }
    sys1(SYS_exit_group, ok ? 0 : 1);
    __builtin_unreachable();
}
