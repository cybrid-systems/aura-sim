typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;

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
static uint16_t crcu8(uint8_t data, uint16_t crc) {
    for (int i = 0; i < 8; i++) {
        uint8_t x16 = (uint8_t)((data & 1) ^ (crc & 1));
        data >>= 1;
        if (x16) { crc ^= 0x4002; crc >>= 1; crc |= 0x8000; }
        else     { crc >>= 1; }
    }
    return crc;
}
static uint16_t crcu16(uint16_t v, uint16_t crc) {
    crc = crcu8((uint8_t)(v & 0xff), crc);
    return crcu8((uint8_t)(v >> 8), crc);
}
static uint16_t bench_matrix(int N, int seed) {
    int16_t A[64], B[64], C[64];
    for (int i = 0; i < N * N; i++) { A[i] = (int16_t)(((i + seed) * 7 + 3) & 0x1f); B[i] = (int16_t)(((i + seed) * 5 + 1) & 0x1f); }
    uint16_t crc = 0;
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            int32_t s = 0;
            for (int k = 0; k < N; k++) s += (int32_t)A[i * N + k] * (int32_t)B[k * N + j];
            C[i * N + j] = (int16_t)s;
            crc = crcu16((uint16_t)s, crc);
        }
    }
    return crc;
}
static uint16_t bench_state(int steps, int seed) {
    uint32_t st = (uint32_t)(seed & 3);
    uint16_t crc = 0;
    for (int i = 0; i < steps; i++) {
        uint8_t ch = (uint8_t)('0' + ((i + seed) % 10));
        switch (st) {
            case 0: st = (ch >= '0' && ch <= '5') ? 1 : 2; break;
            case 1: st = (ch & 1) ? 3 : 2; break;
            case 2: st = (ch > '4') ? 0 : 3; break;
            default: st = 0; break;
        }
        crc = crcu8((uint8_t)(st + ch), crc);
    }
    return crc;
}
void _start(void) {
    uint16_t tot = 0;
    for (int it = 0; it < 100; it++) {
        uint16_t c1 = bench_matrix(8, it);
        uint16_t c2 = bench_state(64, it);
        tot = crcu16(c1, crcu16(c2, tot));
    }
    char out[17] = "CM1M_CRC=0x0000\n";
    const char hex[] = "0123456789abcdef";
    out[11] = hex[(tot >> 12) & 0xf];
    out[12] = hex[(tot >> 8) & 0xf];
    out[13] = hex[(tot >> 4) & 0xf];
    out[14] = hex[tot & 0xf];
    sys_write(1, out, 16);
    sys_exit(0);
}
