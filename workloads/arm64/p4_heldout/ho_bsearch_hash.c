typedef unsigned char uint8_t;
typedef unsigned int uint32_t;
typedef unsigned long uint64_t;
static void write_str(const char *s, long len) {
    register long x8 asm("x8") = 64;
    register long x0 asm("x0") = 1;
    register long x1 asm("x1") = (long)s;
    register long x2 asm("x2") = len;
    asm volatile("svc #0" :: "r"(x8), "r"(x0), "r"(x1), "r"(x2) : "memory");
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
    write_str(buf, i);
}
static void exit0(void) {
    register long x8 asm("x8") = 93;
    register long x0 asm("x0") = 0;
    asm volatile("svc #0" :: "r"(x8), "r"(x0));
    __builtin_unreachable();
}

static uint32_t sorted_keys[4096] __attribute__((aligned(64)));
static uint32_t htab_k[2048] __attribute__((aligned(64)));
static uint32_t htab_v[2048] __attribute__((aligned(64)));

__attribute__((noinline))
static int bsearch_key(uint32_t key) {
    int lo = 0, hi = 4095;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        uint32_t mv = sorted_keys[mid];
        if (mv == key) return mid;
        if (mv < key) lo = mid + 1;
        else          hi = mid - 1;
    }
    return -1;
}

__attribute__((noinline))
static uint32_t hash_lookup(uint32_t key) {
    uint32_t idx = (key * 2654435761u) & 2047u;
    for (int p = 0; p < 32; p++) {
        uint32_t k = htab_k[idx];
        if (k == 0) return 0;
        if (k == key) return htab_v[idx];
        idx = (idx + 1u) & 2047u;
    }
    return 0;
}

void _start(void) {
    uint32_t acc = 7;
    for (int i = 0; i < 4096; i++) {
        acc += (uint32_t)((i * 7 + 3) & 15) + 1u;
        sorted_keys[i] = acc;
    }
    for (int i = 0; i < 2048; i++) { htab_k[i] = 0; htab_v[i] = 0; }
    for (int i = 0; i < 1200; i++) {
        uint32_t k = sorted_keys[i * 3];
        uint32_t idx = (k * 2654435761u) & 2047u;
        while (htab_k[idx] != 0) idx = (idx + 1u) & 2047u;
        htab_k[idx] = k;
        htab_v[idx] = (uint32_t)(i + 17);
    }
    uint32_t x = 0xdeadbeefu, crc = 0;
    for (int q = 0; q < 6000; q++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        uint32_t key = (x & 1u) ? sorted_keys[x & 4095u] : (x & 65535u);
        int pos = bsearch_key(key);
        uint32_t hv = hash_lookup(key);
        crc = (crc * 33u) ^ (uint32_t)(pos + 1) ^ hv;
    }
    write_hex("HO_BSHASH_CRC=", crc);
    exit0();
}
