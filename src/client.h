// client.h - sessao de cliente 1.8.9 (protocolo 47): framing, compressao, login offline, keepalive
#ifndef MC_CLIENT_H
#define MC_CLIENT_H

#include "net.h"
#include "proto.h"

typedef enum { ST_LOGIN, ST_PLAY } ClientState;

typedef struct {
    net_sock_t sock;
    ClientState state;
    int32_t compress_threshold; /* -1 = sem compressao */
    uint8_t rbuf[4096];         /* leitura bufferizada do socket */
    size_t rpos, rlen;
    int32_t entity_id;
    unsigned long packets_in;
    unsigned id_count[256]; /* quantos pacotes de cada ID chegaram (diagnostico) */
} Client;

/* Packet IDs relevantes (1.8.9) */
enum {
    /* Login, clientbound */
    LOGIN_DISCONNECT = 0x00, LOGIN_ENCRYPTION_REQUEST = 0x01, LOGIN_SUCCESS = 0x02, LOGIN_SET_COMPRESSION = 0x03,
    /* Play, clientbound */
    PLAY_KEEPALIVE = 0x00, PLAY_JOIN_GAME = 0x01, PLAY_DISCONNECT = 0x40, PLAY_SET_COMPRESSION = 0x46,
    /* Play, serverbound */
    PLAY_SB_KEEPALIVE = 0x00, PLAY_SB_CLIENT_SETTINGS = 0x15
};

void client_init(Client *c);
void client_close(Client *c);

/* Conecta, faz handshake + Login Start com nome offline e processa ate Login Success.
   Falha (false) se o servidor for online-mode (Encryption Request) ou desconectar. */
bool client_login_offline(Client *c, const char *host, uint16_t port, const char *username);

/* Envia um pacote (aplica compressao se ativa). */
bool client_send(Client *c, int32_t id, const Buf *payload);

/* Le um pacote completo. payload e' reescrito; o chamador libera com buf_free. */
bool client_recv(Client *c, int32_t *id, Buf *payload);

/* Le e trata UM pacote do estado Play. Retorna false se a conexao caiu/desconectou. */
bool client_poll(Client *c);

#endif
