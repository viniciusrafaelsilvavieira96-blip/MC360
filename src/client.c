#include "client.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

void client_init(Client *c) {
    memset(c, 0, sizeof *c);
    c->sock = NET_INVALID;
    c->state = ST_LOGIN;
    c->compress_threshold = -1;
}

void client_close(Client *c) {
    net_close(c->sock);
    c->sock = NET_INVALID;
}

/* ---------- leitura bufferizada ---------- */
static bool fill(Client *c) {
    int n = net_recv(c->sock, c->rbuf, sizeof c->rbuf);
    if (n <= 0) return false;
    c->rpos = 0;
    c->rlen = (size_t)n;
    return true;
}

static bool read_exact(Client *c, uint8_t *dst, size_t n) {
    while (n) {
        if (c->rpos == c->rlen && !fill(c)) return false;
        size_t k = c->rlen - c->rpos;
        if (k > n) k = n;
        memcpy(dst, c->rbuf + c->rpos, k);
        c->rpos += k;
        dst += k;
        n -= k;
    }
    return true;
}

static bool read_varint_sock(Client *c, int32_t *out) {
    uint32_t v = 0;
    for (int i = 0; i < 5; i++) {
        uint8_t b;
        if (!read_exact(c, &b, 1)) return false;
        v |= (uint32_t)(b & 0x7F) << (7 * i);
        if (!(b & 0x80)) { *out = (int32_t)v; return true; }
    }
    return false;
}

/* ---------- framing ---------- */
bool client_send(Client *c, int32_t id, const Buf *payload) {
    Buf body, frame;
    buf_init(&body);
    buf_init(&frame);
    bool ok = buf_put_varint(&body, id) && (!payload || buf_put(&body, payload->data, payload->len));

    if (ok) {
        if (c->compress_threshold < 0) {
            ok = buf_put_varint(&frame, (int32_t)body.len) && buf_put(&frame, body.data, body.len);
        } else if ((int32_t)body.len < c->compress_threshold) {
            /* abaixo do limiar: Data Length = 0, corpo sem comprimir */
            ok = buf_put_varint(&frame, (int32_t)(body.len + 1)) && buf_put_u8(&frame, 0) &&
                 buf_put(&frame, body.data, body.len);
        } else {
            uLongf clen = compressBound((uLong)body.len);
            uint8_t *tmp = (uint8_t *)malloc(clen);
            ok = tmp && compress(tmp, &clen, body.data, (uLong)body.len) == Z_OK;
            if (ok) {
                size_t total = varint_size((int32_t)body.len) + (size_t)clen;
                ok = buf_put_varint(&frame, (int32_t)total) && buf_put_varint(&frame, (int32_t)body.len) &&
                     buf_put(&frame, tmp, (size_t)clen);
            }
            free(tmp);
        }
    }
    if (ok) ok = net_send_all(c->sock, frame.data, frame.len) == 0;
    buf_free(&body);
    buf_free(&frame);
    return ok;
}

bool client_recv(Client *c, int32_t *id, Buf *payload) {
    int32_t plen;
    if (!read_varint_sock(c, &plen) || plen <= 0 || (uint32_t)plen > MC_MAX_PACKET) return false;

    uint8_t *raw = (uint8_t *)malloc((size_t)plen);
    if (!raw) return false;
    if (!read_exact(c, raw, (size_t)plen)) { free(raw); return false; }

    const uint8_t *body = raw;
    size_t blen = (size_t)plen;
    uint8_t *inflated = NULL;

    if (c->compress_threshold >= 0) {
        Rd r = rd_make(raw, (size_t)plen);
        int32_t dlen = rd_varint(&r);
        if (r.err || dlen < 0 || (uint32_t)dlen > MC_MAX_PACKET) { free(raw); return false; }
        if (dlen == 0) {
            body = raw + r.pos;
            blen = (size_t)plen - r.pos;
        } else {
            inflated = (uint8_t *)malloc((size_t)dlen);
            uLongf out = (uLongf)dlen;
            if (!inflated || uncompress(inflated, &out, raw + r.pos, (uLong)((size_t)plen - r.pos)) != Z_OK ||
                out != (uLongf)dlen) {
                free(inflated);
                free(raw);
                return false;
            }
            body = inflated;
            blen = (size_t)dlen;
        }
    }

    Rd r = rd_make(body, blen);
    *id = rd_varint(&r);
    bool ok = !r.err;
    if (ok) {
        buf_clear(payload);
        ok = buf_put(payload, body + r.pos, blen - r.pos);
    }
    free(inflated);
    free(raw);
    if (ok) {
        c->packets_in++;
        if (*id >= 0 && *id < 256) c->id_count[*id]++;
    }
    return ok;
}

/* ---------- handshake + login offline ---------- */
bool client_login_offline(Client *c, const char *host, uint16_t port, const char *username) {
    c->sock = net_connect(host, port);
    if (c->sock == NET_INVALID) { fprintf(stderr, "falha ao conectar em %s:%u\n", host, (unsigned)port); return false; }

    Buf p;
    buf_init(&p);
    /* Handshake (0x00): versao, host, porta, proximo estado = 2 (login) */
    bool ok = buf_put_varint(&p, MC_PROTOCOL_VERSION) && buf_put_string(&p, host) && buf_put_u16(&p, port) &&
              buf_put_varint(&p, 2) && client_send(c, 0x00, &p);
    /* Login Start (0x00): so o nome. Sem conta Microsoft em modo offline. */
    buf_clear(&p);
    ok = ok && buf_put_string(&p, username) && client_send(c, 0x00, &p);
    if (!ok) { buf_free(&p); return false; }

    for (;;) {
        int32_t id;
        if (!client_recv(c, &id, &p)) { fprintf(stderr, "conexao caiu durante o login\n"); buf_free(&p); return false; }
        Rd r = rd_make(p.data, p.len);
        if (id == LOGIN_SET_COMPRESSION) {
            c->compress_threshold = rd_varint(&r);
        } else if (id == LOGIN_SUCCESS) {
            char uuid[64], name[32];
            rd_string(&r, uuid, sizeof uuid);
            rd_string(&r, name, sizeof name);
            printf("login ok: %s (uuid %s)\n", name, uuid);
            c->state = ST_PLAY;
            buf_free(&p);
            return true;
        } else if (id == LOGIN_ENCRYPTION_REQUEST) {
            fprintf(stderr, "servidor esta em online-mode (pediu criptografia): nao aceita login offline\n");
            buf_free(&p);
            return false;
        } else if (id == LOGIN_DISCONNECT) {
            char msg[512];
            rd_string(&r, msg, sizeof msg);
            fprintf(stderr, "desconectado no login: %s\n", msg);
            buf_free(&p);
            return false;
        }
    }
}

/* ---------- estado Play ---------- */
static void send_client_settings(Client *c) {
    Buf p;
    buf_init(&p);
    buf_put_string(&p, "pt_BR");
    buf_put_u8(&p, 4);    /* view distance (chunks) - baixo p/ poupar RAM no Xbox 360 */
    buf_put_u8(&p, 0);    /* chat: tudo */
    buf_put_u8(&p, 1);    /* cores no chat */
    buf_put_u8(&p, 0x7F); /* skin parts */
    client_send(c, PLAY_SB_CLIENT_SETTINGS, &p);
    buf_free(&p);
}

bool client_poll(Client *c) {
    Buf p;
    buf_init(&p);
    int32_t id;
    if (!client_recv(c, &id, &p)) { buf_free(&p); return false; }
    Rd r = rd_make(p.data, p.len);
    bool alive = true;

    switch (id) {
    case PLAY_KEEPALIVE: { /* ecoa o mesmo ID, senao o servidor derruba apos ~30s */
        int32_t kid = rd_varint(&r);
        Buf out;
        buf_init(&out);
        buf_put_varint(&out, kid);
        client_send(c, PLAY_SB_KEEPALIVE, &out);
        buf_free(&out);
        break;
    }
    case PLAY_JOIN_GAME:
        c->entity_id = rd_i32(&r);
        printf("join game: entity id %d, gamemode %u\n", c->entity_id, (unsigned)rd_u8(&r));
        send_client_settings(c);
        break;
    case PLAY_SET_COMPRESSION:
        c->compress_threshold = rd_varint(&r);
        break;
    case PLAY_DISCONNECT: {
        char msg[512];
        rd_string(&r, msg, sizeof msg);
        fprintf(stderr, "kick: %s\n", msg);
        alive = false;
        break;
    }
    default: /* chunks, entidades, chat... vem nas proximas etapas */
        break;
    }
    buf_free(&p);
    return alive;
}
