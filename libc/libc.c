#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct Block {
    size_t size;
    struct Block *next;
} Block;
static Block *available;
void *malloc(size_t n) {
    if (n > 0x180000)
        return NULL;
    n = ((n ? n : 1) + 15) & ~15UL;
    for (Block **link = &available; *link; link = &(*link)->next) {
        Block *b = *link;
        if (b->size >= n) {
            *link = b->next;
            return b + 1;
        }
    }
    Block *b = (Block *)brk(NULL);
    if (brk((char *)(b + 1) + n) < 0)
        return NULL;
    b->size = n;
    return b + 1;
}
void free(void *p) {
    if (p) {
        Block *b = (Block *)p - 1;
        b->next = available;
        available = b;
    }
}
void *calloc(size_t n, size_t s) {
    if (__builtin_mul_overflow(n, s, &n))
        return NULL;
    void *p = malloc(n);
    return p ? memset(p, 0, n) : NULL;
}
void *realloc(void *p, size_t n) {
    if (!p)
        return malloc(n);
    if (!n) {
        free(p);
        return NULL;
    }
    size_t old = ((Block *)p - 1)->size;
    if (n <= old)
        return p;
    void *q = malloc(n);
    if (q) {
        memcpy(q, p, old);
        free(p);
    }
    return q;
}
int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}
char *strchr(const char *s, int c) {
    do {
        if (*s == c)
            return (char *)s;
    } while (*s++);
    return NULL;
}
int memcmp(const void *a, const void *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int d = ((unsigned char *)a)[i] - ((unsigned char *)b)[i];
        if (d)
            return d;
    }
    return 0;
}
int atoi(const char *s) {
    int sign = 1, n = 0;
    while (*s == ' ')
        s++;
    if (*s == '-') {
        s++;
        sign = -1;
    }
    while (*s >= '0' && *s <= '9')
        n = n * 10 + *s++ - '0';
    return n * sign;
}
static FILE streams[3] = {{.fd = 0}, {.fd = 1}, {.fd = 2}};
FILE *stdin = streams, *stdout = streams + 1, *stderr = streams + 2;
FILE *fopen(const char *path, const char *mode) {
    int flags = mode[0] == 'r' ? 0 : O_CREAT | (mode[0] == 'a' ? O_APPEND : O_TRUNC) | O_WRONLY;
    if (strchr(mode, '+'))
        flags = (flags & ~3) | O_RDWR;
    FILE *f = calloc(1, sizeof *f);
    if (!f)
        return NULL;
    f->fd = open(path, flags);
    if (f->fd < 0) {
        free(f);
        return NULL;
    }
    return f;
}
int fclose(FILE *f) {
    int r = close(f->fd);
    if (f != stdin && f != stdout && f != stderr)
        free(f);
    return r;
}
int fgetc(FILE *f) {
    if (f->pos == f->end) {
        long n = read(f->fd, f->buffer, sizeof f->buffer);
        if (n <= 0) {
            if (n < 0)
                f->error = 1;
            return EOF;
        }
        f->pos = 0;
        f->end = n;
    }
    return (unsigned char)f->buffer[f->pos++];
}
size_t fread(void *dst, size_t size, size_t n, FILE *f) {
    size_t len;
    if (!size || __builtin_mul_overflow(size, n, &len))
        return 0;
    size_t i = 0;
    for (; i < len; i++) {
        int c = fgetc(f);
        if (c < 0)
            break;
        ((char *)dst)[i] = c;
    }
    return i / size;
}
size_t fwrite(const void *src, size_t size, size_t n, FILE *f) {
    size_t len;
    if (!size || __builtin_mul_overflow(size, n, &len))
        return 0;
    size_t i = 0;
    while (i < len) {
        long k = write(f->fd, (const char *)src + i, len - i);
        if (k <= 0) {
            f->error = 1;
            break;
        }
        i += k;
    }
    return i / size;
}
int fputc(int c, FILE *f) {
    char b = c;
    return fwrite(&b, 1, 1, f) ? (unsigned char)b : EOF;
}
int fputs(const char *s, FILE *f) {
    size_t n = strlen(s);
    return fwrite(s, 1, n, f) == n ? 0 : EOF;
}
int putchar(int c) {
    return fputc(c, stdout);
}
int puts(const char *s) {
    return fputs(s, stdout) < 0 ? EOF : putchar('\n');
}
typedef struct {
    char *buf;
    size_t cap, n;
    FILE *file;
} Sink;
static void emit(Sink *s, char c) {
    if (s->file)
        fputc(c, s->file);
    else if (s->n + 1 < s->cap)
        s->buf[s->n] = c;
    s->n++;
}
static int format(Sink *s, const char *fmt, va_list ap) {
    while (*fmt) {
        char c = *fmt++;
        if (c != '%') {
            emit(s, c);
            continue;
        }
        unsigned width = 0, precision = ~0u;
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + *fmt++ - '0';
        if (*fmt == '.') {
            fmt++;
            precision = 0;
            if (*fmt == '*') {
                precision = va_arg(ap, int);
                fmt++;
            } else
                while (*fmt >= '0' && *fmt <= '9')
                    precision = precision * 10 + *fmt++ - '0';
        }
        int wide = *fmt == 'l' || *fmt == 'z';
        if (wide)
            fmt++;
        c = *fmt;
        if (!c)
            break;
        fmt++;
        if (c == 's') {
            const char *str = va_arg(ap, const char *);
            unsigned len = 0;
            while (len < precision && str[len])
                len++;
            while (width > len) {
                emit(s, ' ');
                width--;
            }
            for (unsigned i = 0; i < len; i++)
                emit(s, str[i]);
        } else if (c == 'c')
            emit(s, va_arg(ap, int));
        else if (c == '%')
            emit(s, c);
        else if (c == 'd' || c == 'i' || c == 'u' || c == 'x') {
            unsigned long value;
            if (c == 'd' || c == 'i') {
                long v = wide ? va_arg(ap, long) : va_arg(ap, int);
                value = v;
                if (v < 0) {
                    emit(s, '-');
                    value = 0 - value;
                }
            } else
                value = wide ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
            unsigned base = c == 'x' ? 16 : 10;
            char digits[24];
            int n = 0;
            do {
                digits[n++] = "0123456789abcdef"[value % base];
                value /= base;
            } while (value);
            while (n)
                emit(s, digits[--n]);
        } else
            return -1;
    }
    if (s->cap)
        s->buf[s->n < s->cap ? s->n : s->cap - 1] = 0;
    return s->file && s->file->error ? -1 : (int)s->n;
}
int snprintf(char *buf, size_t cap, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = format(&(Sink){.buf = buf, .cap = cap}, fmt, ap);
    va_end(ap);
    return n;
}
int vfprintf(FILE *f, const char *fmt, va_list ap) {
    return format(&(Sink){.file = f}, fmt, ap);
}
int fprintf(FILE *f, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vfprintf(f, fmt, ap);
    va_end(ap);
    return n;
}
int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return n;
}
void exit(int status) {
    invoke(SYS_EXIT, status, 0, 0);
    for (;;) {
    }
}
extern int main(int argc, char **argv);
__attribute__((section(".text.boot"))) void _start(void) {
    Command line;
    invoke(SYS_GETARGS, (long)&line, 0, 0);
    char *argv[32] = {0};
    int argc = 0;
    char *s = line.text;
    while (*s && argc < 31) {
        while (*s == ' ')
            s++;
        if (!*s)
            break;
        argv[argc++] = s;
        while (*s && *s != ' ')
            s++;
        if (*s)
            *s++ = 0;
    }
    exit(main(argc, argv));
}
