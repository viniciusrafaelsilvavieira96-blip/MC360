// net.h - camada de socket TCP minima.
#ifndef MC_NET_H
#define MC_NET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef intptr_t net_sock_t;
#define NET_INVALID ((net_sock_t)-1)

bool net_init(void);
net_sock_t net_connect(const char *host, uint16_t port);
int net_send_all(net_sock_t s, const void *data, size_t len); /* 0 = ok, -1 = erro */
int net_recv(net_sock_t s, void *buf, size_t cap);            /* >0 bytes, <=0 erro/fechado */
void net_close(net_sock_t s);

#endif
