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
void *memset(void *dst, int v, uint64_t n) {
    for (uint64_t i = 0; i < n; i++)
        ((uint8_t *)dst)[i] = v;
    return dst;
}
void *memcpy(void *dst, const void *src, uint64_t n) {
    for (uint64_t i = 0; i < n; i++)
        ((uint8_t *)dst)[i] = ((const uint8_t *)src)[i];
    return dst;
}
char *strcpy(char *d, const char *s) {
    return memcpy(d, s, strlen(s) + 1);
}
