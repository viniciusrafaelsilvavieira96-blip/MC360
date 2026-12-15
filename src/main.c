// main.c
// Xbox 360: le "server.txt" ao lado do .xex, com uma linha:  host porta nome [max_pacotes]
//           ex.: 192.168.0.10 25565 XboxPlayer 300
//           O resultado vai para o arquivo de log (MC360.log, ao lado do .xex).
// PC (teste): ./mc360 <host> <porta> <nome> [max_pacotes]
#include <stdio.h>
#include <stdlib.h>

#include "client.h"

typedef struct {
    char host[128];
    unsigned port;
    char name[17]; /* nomes do Minecraft tem no maximo 16 caracteres */
    unsigned long max_packets;
} Config;

static bool load_config(Config *cfg, int argc, char **argv) {
#ifdef __XSDK__
    (void)argc;
    (void)argv;
    FILE *f = fopen("server.txt", "r");
    if (!f) { fprintf(stderr, "falta o server.txt ao lado do .xex (formato: host porta nome [max_pacotes])\n"); return false; }
    cfg->max_packets = 300; /* no console termina sozinho e volta ao dashboard, com o log pronto */
    int n = fscanf(f, "%127s %u %16s %lu", cfg->host, &cfg->port, cfg->name, &cfg->max_packets);
    fclose(f);
    if (n < 3) { fprintf(stderr, "server.txt invalido: use \"host porta nome [max_pacotes]\"\n"); return false; }
    return true;
#else
    if (argc < 4) { fprintf(stderr, "uso: %s <host> <porta> <nome> [max_pacotes]\n", argv[0]); return false; }
    snprintf(cfg->host, sizeof cfg->host, "%s", argv[1]);
    cfg->port = (unsigned)atoi(argv[2]);
    snprintf(cfg->name, sizeof cfg->name, "%s", argv[3]);
    cfg->max_packets = argc > 4 ? strtoul(argv[4], NULL, 10) : 0;
    return true;
#endif
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0); /* o log nao pode ficar preso no buffer se travar */
    setvbuf(stderr, NULL, _IONBF, 0);

    Config cfg;
    if (!load_config(&cfg, argc, argv)) return 2;
    printf("mc360: conectando em %s:%u como %s\n", cfg.host, cfg.port, cfg.name);

    if (!net_init()) { fprintf(stderr, "net_init falhou\n"); return 1; }

    Client c;
    client_init(&c);
    if (!client_login_offline(&c, cfg.host, (uint16_t)cfg.port, cfg.name)) { client_close(&c); return 1; }

    while (client_poll(&c)) {
        if (cfg.max_packets && c.packets_in >= cfg.max_packets) break;
    }

    printf("fim: %lu pacotes recebidos. IDs vistos (id:quantidade):", c.packets_in);
    for (int i = 0; i < 256; i++)
        if (c.id_count[i]) printf(" 0x%02X:%u", i, c.id_count[i]);
    printf("\n"); /* 0x21 = dados de chunk, 0x26 = chunks em lote: confirma que o mundo chegou */
    client_close(&c);
    return 0;
}
