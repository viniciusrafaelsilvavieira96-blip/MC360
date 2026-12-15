#include "proto.h"

#include <stdlib.h>
#include <string.h>

/* ---------- Buf ---------- */
void buf_init(Buf *b) { b->data = NULL; b->len = b->cap = 0; }
void buf_free(Buf *b) { free(b->data); buf_init(b); }
void buf_clear(Buf *b) { b->len = 0; }

bool buf_reserve(Buf *b, size_t extra) {
    if (b->len + extra < b->len) return false;
    size_t need = b->len + extra;
    if (need <= b->cap) return true;
    size_t cap = b->cap ? b->cap : 256;
    while (cap < need) cap *= 2;
    uint8_t *n = (uint8_t *)realloc(b->data, cap);
    if (!n) return false;
    b->data = n;
    b->cap = cap;
    return true;
}

bool buf_put(Buf *b, const void *src, size_t n) {
    if (!buf_reserve(b, n)) return false;
    if (n) memcpy(b->data + b->len, src, n);
    b->len += n;
    return true;
}

bool buf_put_u8(Buf *b, uint8_t v) { return buf_put(b, &v, 1); }

bool buf_put_u16(Buf *b, uint16_t v) {
    uint8_t t[2] = {(uint8_t)(v >> 8), (uint8_t)v};
    return buf_put(b, t, 2);
}

bool buf_put_i32(Buf *b, int32_t v) {
    uint32_t u = (uint32_t)v;
    uint8_t t[4] = {(uint8_t)(u >> 24), (uint8_t)(u >> 16), (uint8_t)(u >> 8), (uint8_t)u};
    return buf_put(b, t, 4);
}

bool buf_put_varint(Buf *b, int32_t v) {
    uint32_t u = (uint32_t)v;
    do {
        uint8_t byte = u & 0x7F;
        u >>= 7;
        if (u) byte |= 0x80;
        if (!buf_put_u8(b, byte)) return false;
    } while (u);
    return true;
}

bool buf_put_string(Buf *b, const char *s) {
    size_t n = strlen(s);
    return buf_put_varint(b, (int32_t)n) && buf_put(b, s, n);
}

size_t varint_size(int32_t v) {
    uint32_t u = (uint32_t)v;
    size_t n = 1;
    while (u >>= 7) n++;
    return n;
}

/* ---------- Rd ---------- */
Rd rd_make(const uint8_t *p, size_t len) {
    Rd r = {p, len, 0, false};
    return r;
}

static bool rd_need(Rd *r, size_t n) {
    if (r->err || r->len - r->pos < n) { r->err = true; return false; }
    return true;
}

uint8_t rd_u8(Rd *r) { return rd_need(r, 1) ? r->p[r->pos++] : 0; }

uint16_t rd_u16(Rd *r) {
    if (!rd_need(r, 2)) return 0;
    uint16_t v = (uint16_t)((r->p[r->pos] << 8) | r->p[r->pos + 1]);
    r->pos += 2;
    return v;
}

int32_t rd_i32(Rd *r) {
    if (!rd_need(r, 4)) return 0;
    uint32_t v = ((uint32_t)r->p[r->pos] << 24) | ((uint32_t)r->p[r->pos + 1] << 16) |
                 ((uint32_t)r->p[r->pos + 2] << 8) | (uint32_t)r->p[r->pos + 3];
    r->pos += 4;
    return (int32_t)v;
}

int32_t rd_varint(Rd *r) {
    uint32_t v = 0;
    for (int i = 0; i < 5; i++) {
        uint8_t b = rd_u8(r);
        if (r->err) return 0;
        v |= (uint32_t)(b & 0x7F) << (7 * i);
        if (!(b & 0x80)) return (int32_t)v;
    }
    r->err = true; /* VarInt maior que 5 bytes */
    return 0;
}

size_t rd_string(Rd *r, char *out, size_t cap) {
    int32_t n = rd_varint(r);
    if (r->err || n < 0 || !rd_need(r, (size_t)n)) { if (cap) out[0] = 0; return 0; }
    size_t copy = (size_t)n < cap - 1 ? (size_t)n : cap - 1;
    memcpy(out, r->p + r->pos, copy);
    out[copy] = 0;
    r->pos += (size_t)n;
    return (size_t)n;
}
