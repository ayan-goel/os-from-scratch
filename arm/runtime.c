#include "runtime.h"
#include "board.h"

void *memmove(void *dst, const void *src, uint64_t n) {
    if ((uintptr_t)dst < (uintptr_t)src)
        return memcpy(dst, src, n);
    while (n) {
        n--;
        ((char *)dst)[n] = ((const char *)src)[n];
    }
    return dst;
}
uint64_t strlen(const char *s) {
    uint64_t n = 0;
    while (s[n])
        n++;
    return n;
}
char *decimal(char buf[21], uint64_t n) {
    char *end = buf + 20;
    *end = 0;
    do {
        *--end = '0' + n % 10;
        n /= 10;
    } while (n);
    return end;
}
int same(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
// AArch64 normal memory permits unaligned word access. Packed, aliasable
// words keep framebuffer transfers cheap in software emulation without
// imposing any alignment constraint on callers or reading past the tail.
typedef struct __attribute__((packed, may_alias)) {
    uint64_t a, b, c, d;
} Chunk;
void *memset(void *dst, int v, uint64_t n) {
    uint64_t pattern = (uint8_t)v * 0x0101010101010101UL;
    Chunk *out = dst;
    while (n >= sizeof *out) {
        *out++ = (Chunk){pattern, pattern, pattern, pattern};
        n -= sizeof *out;
    }

    for (uint64_t i = 0; i < n; i++)
        ((uint8_t *)out)[i] = v;
    return dst;
}
void *memcpy(void *dst, const void *src, uint64_t n) {
    Chunk *out = dst;
    const Chunk *in = src;
    while (n >= sizeof *out) {
        *out++ = *in++;
        n -= sizeof *out;
    }
    for (uint64_t i = 0; i < n; i++)
        ((uint8_t *)out)[i] = ((const uint8_t *)in)[i];
    return dst;
}
char *strcpy(char *d, const char *s) {
    return memcpy(d, s, strlen(s) + 1);
}
