// proto.h - buffers e primitivas do protocolo Minecraft 1.8.9 (protocolo 47)
// Tudo em big-endian via shifts explicitos: igual no PC e no Xbox 360.
#ifndef MC_PROTO_H
#define MC_PROTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MC_PROTOCOL_VERSION 47
#define MC_MAX_PACKET (8u * 1024u * 1024u) /* limite de seguranca p/ pacotes recebidos */

/* ---------- buffer de escrita ---------- */
typedef struct {
    uint8_t *data;
    size_t len, cap;
} Buf;

void buf_init(Buf *b);
void buf_free(Buf *b);
void buf_clear(Buf *b);
bool buf_reserve(Buf *b, size_t extra);
bool buf_put(Buf *b, const void *src, size_t n);
bool buf_put_u8(Buf *b, uint8_t v);
bool buf_put_u16(Buf *b, uint16_t v);
bool buf_put_i32(Buf *b, int32_t v);
bool buf_put_varint(Buf *b, int32_t v);
bool buf_put_string(Buf *b, const char *s); /* VarInt len + UTF-8 */

size_t varint_size(int32_t v);

/* ---------- leitor (nao possui a memoria) ---------- */
typedef struct {
    const uint8_t *p;
    size_t len, pos;
    bool err; /* vira true em qualquer leitura alem do fim */
} Rd;

Rd rd_make(const uint8_t *p, size_t len);
uint8_t rd_u8(Rd *r);
uint16_t rd_u16(Rd *r);
int32_t rd_i32(Rd *r);
int32_t rd_varint(Rd *r);
/* copia no maximo cap-1 bytes e termina com '\0'; retorna tamanho original */
size_t rd_string(Rd *r, char *out, size_t cap);

#endif
