/* reseau_hote.c - Certainly et ot_transport refaits sous Linux (OpenSSL, sockets non
 * bloquantes), pour essayer nav_net.c et nav_page.c contre de vrais serveurs.
 * Passe par le mandataire https_proxy s'il y en a un (CONNECT). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#ifndef VRAI_TLS
#include <openssl/ssl.h>
#endif
#include "certainly.h"
#include "ot_transport.h"
#include "reseau.h"

unsigned long TickCount(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)(t.tv_sec * 60 + t.tv_nsec / 16666667); }
unsigned long nav_ticks(void) { return TickCount(); }
void journal(const char *s) { fprintf(stderr, "  journal : %s\n", s); }
void journal_n(const char *s, long n) { fprintf(stderr, "  journal : %s %ld\n", s, n); }
void journal_detail(const char *s, long n) { (void)s; (void)n; }
void journal_detail_effacer(void) { }
void journal_detail_ecrire(void) { }
unsigned long journal_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)(t.tv_sec * 1000000 + t.tv_nsec / 1000); }
long reseau_ouvrir(void) { return MacTLS_Init(); }
void reseau_etat(EtatReseau *r, int noter) { (void)noter; r->ip = 1; r->classic = 0; }
int hote_ouvertures = 0;
/* pas de porte 'SSSh' ici : voir par_hote.c */
int reseau_par_hote(void) { return 0; }
long reseau_direct(void) { return 0; }
int reseau_emule(void) { return 1; }
long reseau_hote_demander(int a, const char *b, unsigned short c, const char *d, const void *e, size_t f) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return -1; }
long reseau_hote_etat(long a, long b[4]) { (void)a; (void)b; return -1; }
long reseau_hote_lire(long a, void *b, long c) { (void)a; (void)b; (void)c; return -1; }
char *reseau_hote_tete(long a, long b) { (void)a; (void)b; return NULL; }
const char *reseau_hote_erreur(long a, long b) { (void)a; (void)b; return ""; }
void reseau_hote_fermer(long a) { (void)a; }
const char *reseau_certificat(int b) { return b >= 32 && b <= 62 ? "Certificat refusé." : NULL; }

static int local(const char *h) { return !strcmp(h, "127.0.0.1") || !strcmp(h, "localhost"); }
static int prise(const char *hote, int port)           /* connexion simple (bloquante : c'est un essai), puis non bloquante */
{
    struct addrinfo a = { 0 }, *r; char p[8], h[200]; const char *px = getenv("https_proxy"); int s, via = 0;
    strcpy(h, hote); sprintf(p, "%d", port);
    if (px && !local(hote) && sscanf(px, "http://%199[^:]:%7[0-9]", h, p) == 2) via = 1;
    a.ai_family = AF_INET; a.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(h, p, &a, &r)) return -2;
    s = socket(r->ai_family, SOCK_STREAM, 0);
    if (connect(s, r->ai_addr, r->ai_addrlen)) { close(s); freeaddrinfo(r); return -1; }
    freeaddrinfo(r);
    if (via) {
        char t[600]; int n = 0;
        sprintf(t, "CONNECT %s:%d HTTP/1.1\r\nHost: %s:%d\r\n\r\n", hote, port, hote, port);
        if (write(s, t, strlen(t)) < 0) return -1;
        while (n < 599 && read(s, t + n, 1) == 1) { n++; t[n] = 0; if (n > 3 && !strcmp(t + n - 4, "\r\n\r\n")) break; }
        if (!strstr(t, " 200")) { fprintf(stderr, "  mandataire : %.60s\n", t); close(s); return -2; }
    }
    fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK);
    hote_ouvertures++;
    return s;
}

#ifndef VRAI_TLS                       /* OpenSSL à la place de Certainly ; -DVRAI_TLS : le vrai code du Mac */
struct MacTLS_Context { int s; SSL *ssl; MacTLS_State e; MacTLS_Error err; };
static SSL_CTX *ctx;
MacTLS_Error MacTLS_Init(void) { ctx = SSL_CTX_new(TLS_client_method()); SSL_CTX_set_default_verify_paths(ctx); { char p[300]; snprintf(p, sizeof p, "%s/.ccr/ca-bundle.crt", getenv("HOME")); SSL_CTX_load_verify_locations(ctx, p, NULL); } SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL); return kMacTLS_OK; }
void MacTLS_Shutdown(void) { SSL_CTX_free(ctx); }
MacTLS_Context *MacTLS_Create(const char *h, uint16_t port)
{
    MacTLS_Context *c = calloc(1, sizeof *c);
    c->s = prise(h, port);
    if (c->s < 0) { c->e = kMacTLS_Error; c->err = c->s == -2 ? kMacTLS_ErrDNS : kMacTLS_ErrConnect; return c; }
    c->ssl = SSL_new(ctx); SSL_set_fd(c->ssl, c->s); SSL_set_tlsext_host_name(c->ssl, h); SSL_set1_host(c->ssl, h);
    c->e = kMacTLS_Handshaking;
    return c;
}
void MacTLS_ForceTLS12(MacTLS_Context *c) { if (c->ssl) SSL_set_max_proto_version(c->ssl, TLS1_2_VERSION); }
MacTLS_State MacTLS_Pump(MacTLS_Context *c)
{
    if (c->e == kMacTLS_Handshaking) {
        int r = SSL_connect(c->ssl);
        if (r == 1) c->e = kMacTLS_Connected;
        else { int e = SSL_get_error(c->ssl, r); if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) { c->e = kMacTLS_Error; c->err = SSL_get_verify_result(c->ssl) != X509_V_OK ? kMacTLS_ErrCertificate : kMacTLS_ErrHandshake; } else { struct pollfd p = { c->s, POLLIN, 0 }; poll(&p, 1, 2); } }
    }
    return c->e;
}
int MacTLS_Write(MacTLS_Context *c, const void *d, size_t n) { int r = SSL_write(c->ssl, d, (int)n); return r > 0 ? r : SSL_get_error(c->ssl, r) == SSL_ERROR_WANT_WRITE || SSL_get_error(c->ssl, r) == SSL_ERROR_WANT_READ ? 0 : -1; }
int MacTLS_Read(MacTLS_Context *c, void *b, size_t n)
{
    int r, e;
    if (!c->ssl || c->e != kMacTLS_Connected) return 0;
    r = SSL_read(c->ssl, b, (int)n);
    if (r > 0) return r;
    e = SSL_get_error(c->ssl, r);
    if (e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) c->e = kMacTLS_Closed;
    return 0;
}
void MacTLS_Close(MacTLS_Context *c) { if (c->ssl) { SSL_shutdown(c->ssl); SSL_free(c->ssl); } if (c->s >= 0) close(c->s); free(c); }
MacTLS_Error MacTLS_GetError(const MacTLS_Context *c) { return c->err; }
OSStatus MacTLS_GetOTError(const MacTLS_Context *c) { (void)c; return 0; }
int MacTLS_GetBearSSLError(const MacTLS_Context *c) { (void)c; return 0; }
void MacTLS_ForgetSession(void) { }

#else
#include <bearssl.h>
#include "entropy.h"
void entropy_init(void) { }
void entropy_seed_engine(br_ssl_engine_context *e) { unsigned char g[32]; FILE *f = fopen("/dev/urandom", "rb"); if (f && fread(g, 1, 32, f) == 32) br_ssl_engine_inject_entropy(e, g, 32); if (f) fclose(f); }
void entropy_add(const void *d, size_t n) { (void)d; (void)n; }
#endif

OTTransport *ot_transport_create(const char *h, uint16_t port) { OTTransport *t = calloc(1, sizeof *t); int s = prise(h, port); t->endpoint = (EndpointRef)(intptr_t)s; t->state = s < 0 ? kOTTransport_Error : kOTTransport_Connected; return t; }
OTTransportState ot_transport_pump(OTTransport *t) { return t->state; }
int ot_transport_send(OTTransport *t, const void *d, size_t n) { ssize_t r = send((int)(intptr_t)t->endpoint, d, n, MSG_NOSIGNAL); return r >= 0 ? (int)r : errno == EAGAIN ? 0 : -1; }
int ot_transport_recv(OTTransport *t, void *b, size_t n) { ssize_t r = recv((int)(intptr_t)t->endpoint, b, n, 0); if (r > 0) return (int)r; if (r < 0 && errno == EAGAIN) return 0; t->state = kOTTransport_Closed; return -1; }
void ot_transport_close(OTTransport *t) { if ((int)(intptr_t)t->endpoint >= 0) close((int)(intptr_t)t->endpoint); t->endpoint = (EndpointRef)(intptr_t)-1; }
void ot_transport_destroy(OTTransport *t) { free(t); }
