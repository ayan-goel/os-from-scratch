#include "inet.h"
static int skip_label(const uint8_t *p, int i, int size) {
    while (i < size) {
        unsigned n = p[i++];
        if (!n)
            return i;
        if ((n & 192) == 192)
            return i < size ? i + 1 : -1;
        if (n > 63)
            return -1;
        i += n;
    }
    return -1;
}
unsigned lookup_ip(const char *name) {
    unsigned numeric = numeric_ip(name);
    if (numeric)
        return numeric;
    if (!*name || strlen(name) > 253)
        return 0;
    unsigned port = 45000 + getpid() % 10000, id = (uptime_ms() + port) & 65535;
    Packet query = {.peer = RESOLVER, .protocol = 17};
    uint8_t *u = query.data, *d = u + 8;
    put16(u, port);
    put16(u + 2, 53);
    put16(d, id);
    put16(d + 2, 0x100);
    put16(d + 4, 1);
    unsigned i = 12;
    while (*name) {
        const char *s = name;
        while (*name && *name != '.')
            name++;
        unsigned len = name - s;
        if (!len || len > 63)
            return 0;
        d[i++] = len;
        memcpy(d + i, s, len);
        i += len;
        if (*name)
            name++;
    }
    d[i++] = 0;
    put16(d + i, 1);
    put16(d + i + 2, 1);
    i += 4;
    query.len = i + 8;
    put16(u + 4, query.len);
    unsigned sum = checksum16(u, query.len, pseudo(RESOLVER, 17, query.len));
    put16(u + 6, sum ? sum : 65535);
    for (int attempt = 0; attempt < 2; attempt++) {
        if (transmit(&query))
            break;
        long end = uptime_ms() + 1300;
        Packet reply;
        while (receive_packet(&reply, end)) {
            uint8_t *r = reply.data, *a = r + 8;
            if (reply.protocol != 17 || reply.peer != RESOLVER || reply.len < 8 + i ||
                get16(r) != 53 || get16(r + 2) != port || get16(r + 4) != reply.len ||
                get16(a) != id ||
                (get16(r + 6) && checksum16(r, reply.len, pseudo(RESOLVER, 17, reply.len))))
                continue;
            // Compare the echoed question as well as the transaction ID. Skip
            // compressed owner names without recursively walking network pointers.
            if ((get16(a + 2) & 0x820f) != 0x8000 || get16(a + 4) != 1 ||
                memcmp(a + 12, d + 12, i - 12))
                return 0;
            int limit = reply.len - 8, off = i;
            for (unsigned k = 0; k < get16(a + 6); k++) {
                off = skip_label(a, off, limit);
                if (off < 0 || off + 10 > limit)
                    return 0;
                int len = get16(a + off + 8);
                if (off + 10 + len > limit)
                    return 0;
                if (get16(a + off) == 1 && get16(a + off + 2) == 1 && len == 4)
                    return get32(a + off + 10);
                off += 10 + len;
            }
            return 0;
        }
    }
    return 0;
}
