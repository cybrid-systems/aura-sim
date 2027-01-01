// workloads/arm64/qsort_heldout.c — Held-out AArch64 quicksort + signed/byte register-indexed probe
typedef unsigned char uint8_t; typedef int int32_t; typedef unsigned int uint32_t; typedef long int64_t;

static void swap_i32(int32_t *a, int32_t *b) { int32_t t = *a; *a = *b; *b = t; }

static void qsort_i32(int32_t *arr, int lo, int hi) {
    if (lo >= hi) return;
    int32_t pivot = arr[(lo + hi) >> 1];
    int i = lo, j = hi;
    while (i <= j) {
        while (arr[i] < pivot) i++;
        while (arr[j] > pivot) j--;
        if (i <= j) { swap_i32(&arr[i], &arr[j]); i++; j--; }
    }
    if (lo < j) qsort_i32(arr, lo, j);
    if (i < hi) qsort_i32(arr, i, hi);
}

static int32_t data[256];
static uint8_t bytes[256];

static inline void sys_write(int fd, const char *buf, long len) {
    register long x0 __asm__("x0") = fd;
    register long x1 __asm__("x1") = (long)buf;
    register long x2 __asm__("x2") = len;
    register long x8 __asm__("x8") = 64;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x8) : "memory");
}
static inline void sys_exit(int code) {
    register long x0 __asm__("x0") = code;
    register long x8 __asm__("x8") = 94;
    __asm__ volatile("svc #0" :: "r"(x0), "r"(x8));
    __builtin_unreachable();
}

void _start(void) {
    uint32_t s = 0x12345678u;
    for (int i = 0; i < 256; i++) {
        s = s * 1664525u + 1013904223u;
        data[i] = (int32_t)(s ^ (s >> 15));
        bytes[i] = (uint8_t)(s & 0xffu);
    }
    qsort_i32(data, 0, 255);
    int64_t acc = 0;
    for (int i = 0; i < 256; i++) {
        acc += (int64_t)data[i] * (int64_t)(i + 1) + (int64_t)bytes[255 - i];
    }
    uint32_t chk = (uint32_t)(acc ^ (acc >> 32));
    char msg[24] = "QSORT_CHK=0x00000000\n";
    const char *hex = "0123456789abcdef";
    for (int k = 0; k < 8; k++) msg[19 - k] = hex[(chk >> (k * 4)) & 0xf];
    sys_write(1, msg, 21);
    sys_exit(0);
}
