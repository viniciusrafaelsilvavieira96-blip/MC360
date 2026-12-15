// net.c - sockets POSIX. O xsdk ja traz sys/socket.h, netdb.h (getaddrinfo) e poll sobre a rede do XAM.
#include "net.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32) && !defined(__XSDK__)
#include <winsock2.h>
#include <ws2tcpip.h>
#define SOCK_CLOSE(s) closesocket((SOCKET)(s))
bool net_init(void) {
    WSADATA d;
    return WSAStartup(MAKEWORD(2, 2), &d) == 0;
}
#else
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#define SOCK_CLOSE(s) close((int)(s))
bool net_init(void) { return true; }
#endif

net_sock_t net_connect(const char *host, uint16_t port) {
    char portstr[8];
    snprintf(portstr, sizeof portstr, "%u", (unsigned)port);
    struct addrinfo hints, *res = NULL, *it;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET; /* xsdk: so IPv4 */
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, portstr, &hints, &res) != 0) return NET_INVALID;
    net_sock_t s = NET_INVALID;
    for (it = res; it; it = it->ai_next) {
        net_sock_t c = (net_sock_t)socket(it->ai_family, it->ai_socktype, it->ai_protocol);
        if (c == NET_INVALID) continue;
        if (connect((int)c, it->ai_addr, (int)it->ai_addrlen) == 0) { s = c; break; }
        SOCK_CLOSE(c);
    }
    freeaddrinfo(res);
    if (s != NET_INVALID) {
        int one = 1;
        setsockopt((int)s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    }
    return s;
}

int net_send_all(net_sock_t s, const void *data, size_t len) {
    const char *p = (const char *)data;
    while (len) {
        int n = (int)send((int)s, p, (int)len, 0);
        if (n <= 0) return -1;
        p += n;
        len -= (size_t)n;
    }
    return 0;
}

int net_recv(net_sock_t s, void *buf, size_t cap) { return (int)recv((int)s, (char *)buf, (int)cap, 0); }

void net_close(net_sock_t s) {
    if (s != NET_INVALID) SOCK_CLOSE(s);
}
