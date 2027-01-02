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

typedef struct Node {
    struct Node *next;
    uint32_t val;
    uint32_t tag;
    uint32_t pad[12];
} Node;
static Node pool[1024] __attribute__((aligned(64)));
static uint32_t perm[1024];

void _start(void) {
    for (int i = 0; i < 1024; i++) perm[i] = (uint32_t)i;
    uint32_t x = 0x87654321u;
    for (int i = 1023; i > 0; i--) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        uint32_t j = x % (uint32_t)(i + 1);
        uint32_t t = perm[i]; perm[i] = perm[j]; perm[j] = t;
    }
    for (int i = 0; i < 1024; i++) {
        pool[perm[i]].next = &pool[perm[(i + 1) & 1023]];
        pool[perm[i]].val  = (perm[i] * 2654435761u) ^ 0xa5a5u;
        pool[perm[i]].tag  = perm[i] & 7u;
    }
    Node *cur = &pool[perm[0]];
    uint32_t crc = 0;
    for (int step = 0; step < 50000; step++) {
        crc = (crc ^ cur->val) + cur->tag;
        cur = cur->next;
    }
    write_hex("HO_LLIST_CRC=", crc);
    exit0();
}
