/* relais.c - un tuyau entre les navigateurs Plume et l'extension « Plume » de Firefox.
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 alollini (Espace Lollini), avec Claude.
 *
 *   PlumeWeb --HTTP, port 7070--> ce programme --entrée et sortie standard--> Firefox
 *
 * Firefox le lance lui-même quand l'extension démarre, et il s'arrête avec Firefox : rien à
 * ouvrir, rien qui reste. Il ne comprend pas ce qui passe : une demande HTTP entière part à
 * l'extension, sa réponse revient à la même liaison. Tout le savoir est dans fond.js et page.js.
 *
 * SÉCURITÉ. Derrière lui il y a un Firefox connecté à tout. Donc :
 *  - il n'écoute que sur 127.0.0.1 : personne sur le réseau ne le voit. Un Mac émulé y arrive
 *    par 10.0.2.2, l'adresse de son hôte ;
 *  - une page Web ouverte sur cet ordinateur pourrait, elle, essayer http://127.0.0.1:7070 : un
 *    navigateur ne peut pas se faire passer pour Plume (User-Agent) sans demander d'abord
 *    la permission (OPTIONS), et on ne la donne pas ; Origin et Sec-Fetch le trahissent ; et
 *    « Host » doit être l'une de nos adresses (un nom qui se met à désigner 127.0.0.1) ;
 *  - une demande fait 64 Ko au plus, il y a 16 liaisons au plus.
 * Reste vrai : un autre programme de CET ordinateur peut s'en servir. Il pourrait déjà lire le
 * dossier de Firefox ; mais sur un ordinateur à plusieurs utilisateurs, ne pas l'installer.
 *
 * Messages de Firefox : longueur (4 octets, dans l'ordre de la machine) puis du JSON. Des deux
 * côtés le JSON n'est qu'une chaîne, « "numéro base64" » : aucun JSON à lire ici. */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 7070
#define CLIENTS 16
#define DEMANDE (64 * 1024)
#define REPONSE (32u * 1024 * 1024)

typedef struct { int fd; unsigned long no; char *in; size_t n; int attend, finir; unsigned char *out; size_t on, op; } Client;
static Client c[CLIENTS];
static unsigned long numero;

static void fermer(Client *k) { close(k->fd); free(k->in); free(k->out); memset(k, 0, sizeof *k); k->fd = -1; }

static int tout_ecrire(const void *p, size_t n)
{
    const char *s = p;
    while (n) { ssize_t k = write(1, s, n); if (k < 0 && errno == EINTR) continue; if (k <= 0) return -1; s += k; n -= (size_t)k; }
    return 0;
}

static const char B[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void vers_firefox(const Client *k)
{
    static char m[DEMANDE * 4 / 3 + 64];
    const unsigned char *s = (const unsigned char *)k->in;
    size_t i, o = 4 + (size_t)sprintf(m + 4, "\"%lu ", k->no);
    uint32_t l;
    for (i = 0; i < k->n; i += 3) {
        unsigned v = (unsigned)s[i] << 16 | (i + 1 < k->n ? s[i + 1] << 8 : 0) | (i + 2 < k->n ? s[i + 2] : 0);
        m[o++] = B[v >> 18]; m[o++] = B[v >> 12 & 63]; m[o++] = i + 1 < k->n ? B[v >> 6 & 63] : '='; m[o++] = i + 2 < k->n ? B[v & 63] : '=';
    }
    m[o++] = '"';
    l = (uint32_t)(o - 4); memcpy(m, &l, 4);
    if (tout_ecrire(m, o)) exit(0);
}

/* « "12 SFRUUC8x..." » -> la réponse 12, à la liaison qui l'attend (partie entre-temps : jetée) */
static void de_firefox(char *m, size_t n)
{
    static signed char D[256];
    char *p;
    unsigned long no;
    size_t i, o = 0; unsigned v = 0, bits = 0;
    int k;
    if (!D['B']) { memset(D, -1, sizeof D); for (k = 0; k < 64; k++) D[(unsigned char)B[k]] = (signed char)k; }
    if (n < 4 || m[0] != '"') return;
    no = strtoul(m + 1, &p, 10);
    if (*p++ != ' ') return;
    for (k = 0; k < CLIENTS && (c[k].fd < 0 || c[k].no != no || !c[k].attend); k++) ;
    if (k == CLIENTS) return;
    for (i = (size_t)(p - m); i < n; i++) {                      /* décodé sur place : toujours plus court ; « \/ » compris */
        int d = D[(unsigned char)m[i]];
        if (d < 0) continue;
        v = v << 6 | (unsigned)d; bits += 6;
        if (bits >= 8) { bits -= 8; m[o++] = (char)(v >> bits); }
    }
    free(c[k].out);
    if (!(c[k].out = malloc(o ? o : 1))) { fermer(&c[k]); return; }
    memcpy(c[k].out, m, o); c[k].on = o; c[k].op = 0; c[k].attend = 0;
}

static void repondre(Client *k, const char *ligne)
{
    free(k->out);
    if ((k->out = malloc(200))) { k->on = (size_t)sprintf((char *)k->out, "HTTP/1.1 %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", ligne); k->op = 0; }
    k->attend = 0; k->finir = 1; k->n = 0;
}

/* L'entête « nom: valeur » dans la demande, ou NULL ; la demande est une chaîne C */
static const char *entete(const char *t, const char *nom)
{
    size_t l = strlen(nom);
    while ((t = strstr(t, "\r\n")) != NULL) { t += 2; if (!strncasecmp(t, nom, l) && t[l] == ':') { t += l + 1; while (*t == ' ') t++; return t; } }
    return NULL;
}
static int hote_permis(const char *h)
{
    static const char *const N[] = { "10.0.2.2:7070\r", "127.0.0.1:7070\r", "localhost:7070\r" };
    int k;
    for (k = 0; h && k < 3; k++) if (!strncmp(h, N[k], strlen(N[k]))) return 1;
    return 0;
}

static void demande(Client *k)
{
    char *f = strstr(k->in, "\r\n\r\n");
    const char *v;
    size_t tete, corps;
    if (!f) { if (k->n >= DEMANDE - 1 || strlen(k->in) < k->n) repondre(k, "431 Too Large"); return; }
    tete = (size_t)(f - k->in) + 4;
    f[2] = 0;                                                     /* les entêtes seuls, le temps de les lire */
    if ((strncmp(k->in, "GET /", 5) && strncmp(k->in, "POST /", 6)) || !hote_permis(entete(k->in, "Host")) ||
        !(v = entete(k->in, "User-Agent")) || strncmp(v, "Plume", 5) || entete(k->in, "Origin") || entete(k->in, "Sec-Fetch-Site") || entete(k->in, "Sec-Fetch-Mode")) {
        repondre(k, "403 Forbidden"); return;
    }
    v = entete(k->in, "Content-Length");
    corps = v ? strtoul(v, NULL, 10) : 0;
    f[2] = '\r';
    if (corps > DEMANDE || tete + corps >= DEMANDE) { repondre(k, "413 Too Large"); return; }
    if (k->n < tete + corps) return;                              /* la suite arrive */
    k->n = tete + corps; k->attend = 1; k->no = ++numero;
    vers_firefox(k);
    k->n = 0;
}

int main(void)
{
    static char *b; static size_t bn, bcap;                       /* ce qui arrive de Firefox */
    struct sockaddr_in a;
    int s = socket(AF_INET, SOCK_STREAM, 0), un = 1, k;
    signal(SIGPIPE, SIG_IGN);
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &un, sizeof un);
    if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 8)) { perror("plume_relais: port 7070"); return 1; }
    fcntl(s, F_SETFL, O_NONBLOCK); fcntl(s, F_SETFD, FD_CLOEXEC);
    for (k = 0; k < CLIENTS; k++) c[k].fd = -1;
    for (;;) {
        struct pollfd p[CLIENTS + 2];
        p[0].fd = 0; p[0].events = POLLIN; p[1].fd = s; p[1].events = POLLIN;
        for (k = 0; k < CLIENTS; k++) { p[k + 2].fd = c[k].fd; p[k + 2].events = (short)(c[k].out ? POLLOUT : c[k].attend ? 0 : POLLIN); p[k + 2].revents = 0; }
        if (poll(p, CLIENTS + 2, -1) < 0) { if (errno == EINTR) continue; return 1; }
        if (p[0].revents) {                                       /* Firefox parle, ou s'en va */
            ssize_t n;
            uint32_t l;
            if (bcap - bn < 65536) { char *q = realloc(b, bcap = bcap * 2 + 131072); if (!q) return 1; b = q; }
            n = read(0, b + bn, bcap - bn - 1);
            if (n == 0 || (n < 0 && errno != EINTR && errno != EAGAIN)) return 0;
            if (n > 0) bn += (size_t)n;
            while (bn >= 4 && (memcpy(&l, b, 4), l <= REPONSE) && bn >= 4 + (size_t)l) {
                de_firefox(b + 4, l);
                bn -= 4 + (size_t)l; memmove(b, b + 4 + l, bn);
            }
            if (bn >= 4 && (memcpy(&l, b, 4), l > REPONSE)) return 1;
        }
        if (p[1].revents) {
            int f = accept(s, NULL, NULL);
            for (k = 0; k < CLIENTS && c[k].fd >= 0; k++) ;
            if (f >= 0 && (k == CLIENTS || !(c[k].in = malloc(DEMANDE)))) close(f);
            else if (f >= 0) { fcntl(f, F_SETFL, O_NONBLOCK); setsockopt(f, IPPROTO_TCP, TCP_NODELAY, &un, sizeof un); c[k].fd = f; c[k].n = 0; continue; }
        }
        for (k = 0; k < CLIENTS; k++) {
            Client *q = &c[k];
            if (q->fd < 0 || p[k + 2].fd != q->fd || !p[k + 2].revents) continue;
            if (q->out) {
                ssize_t n = send(q->fd, q->out + q->op, q->on - q->op, 0);
                if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
                if (n <= 0) { fermer(q); continue; }
                if ((q->op += (size_t)n) == q->on) { free(q->out); q->out = NULL; if (q->finir) fermer(q); }
            } else if (p[k + 2].revents & POLLIN && !q->attend) {
                ssize_t n = recv(q->fd, q->in + q->n, DEMANDE - 1 - q->n, 0);
                if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue;
                if (n <= 0) { fermer(q); continue; }
                q->n += (size_t)n; q->in[q->n] = 0;
                demande(q);
            } else fermer(q);                                     /* raccroché pendant l'attente */
        }
    }
}
