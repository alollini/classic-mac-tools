/* test_tls_long.c - téléchargement long en https, sur Linux, avec le vrai
 * code de Certainly (certainly.c) et le vrai BearSSL, face à un serveur
 * BearSSL dans le même programme. Seuls l'horloge du Mac (TickCount,
 * avancée à chaque tour) et le câble (ot_transport, ici deux tuyaux en
 * mémoire, morceaux de 1448 octets comme TCP) sont simulés.
 *
 * Plume 1.0d21 : un téléchargement de plus de 30 secondes était coupé à
 * 30 s, avec l'erreur Certainly 4 (« poignée de main »), parce qu'entre deux
 * enregistrements TLS la connexion se disait encore « en poignée de main ».
 * Cet essai télécharge 2 Mo en un peu plus de 45 s simulées.
 * Usage : test_tls_long ca.der serveur.der cle.der */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "certainly_internal.h"

uint32_t essai_ticks;

/* --- le câble : deux tuyaux en mémoire ---------------------------------- */
static unsigned char vers_client[1 << 17], vers_serveur[1 << 17];
static size_t nvc, nvs;
static OTTransport tr;

OTTransport *ot_transport_create(const char *host, uint16_t port)
{
    (void)host; (void)port;
    memset(&tr, 0, sizeof tr);
    tr.state = kOTTransport_Connecting;
    return &tr;
}
OTTransportState ot_transport_pump(OTTransport *t)
{
    if (t->state == kOTTransport_Connecting) t->state = kOTTransport_Connected;
    return t->state;
}
int ot_transport_send(OTTransport *t, const void *b, size_t n)
{
    (void)t;
    if (n > sizeof vers_serveur - nvs) n = sizeof vers_serveur - nvs;
    memcpy(vers_serveur + nvs, b, n);
    nvs += n;
    return (int)n;
}
int ot_transport_recv(OTTransport *t, void *b, size_t n)
{
    (void)t;
    if (!nvc) return 0;
    if (n > 1448) n = 1448;                           /* un segment TCP à la fois */
    if (n > nvc) n = nvc;
    memcpy(b, vers_client, n);
    memmove(vers_client, vers_client + n, nvc - n);
    nvc -= n;
    return (int)n;
}
void ot_transport_close(OTTransport *t) { t->state = kOTTransport_Closed; }
void ot_transport_destroy(OTTransport *t) { (void)t; }

/* --- entropie fixe (essai) ---------------------------------------------- */
void entropy_init(void) {}
void entropy_seed_engine(br_ssl_engine_context *eng)
{
    static const unsigned char g[32] = { 7, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    br_ssl_engine_inject_entropy(eng, g, sizeof g);
}
void entropy_add(const void *d, size_t n) { (void)d; (void)n; }

/* --- fichiers ------------------------------------------------------------- */
static unsigned char *lire(const char *f, size_t *n)
{
    FILE *e = fopen(f, "rb");
    unsigned char *b;
    if (!e) { perror(f); exit(2); }
    fseek(e, 0, SEEK_END); *n = (size_t)ftell(e); fseek(e, 0, SEEK_SET);
    b = malloc(*n);
    if (fread(b, 1, *n, e) != *n) exit(2);
    fclose(e);
    return b;
}

/* --- ancre de confiance : l'autorité d'essai --------------------------- */
static unsigned char dn[1024];
static size_t dn_n;
static void dn_ajout(void *c, const void *d, size_t n) { (void)c; memcpy(dn + dn_n, d, n); dn_n += n; }

static br_x509_trust_anchor ancre(const unsigned char *der, size_t n)
{
    static br_x509_decoder_context dc;
    static unsigned char cle[600];
    br_x509_trust_anchor ta;
    br_x509_pkey *pk;
    br_x509_decoder_init(&dc, dn_ajout, NULL);
    br_x509_decoder_push(&dc, der, n);
    pk = br_x509_decoder_get_pkey(&dc);
    if (!pk || pk->key_type != BR_KEYTYPE_EC) { fprintf(stderr, "autorité illisible\n"); exit(2); }
    memcpy(cle, pk->key.ec.q, pk->key.ec.qlen);
    memset(&ta, 0, sizeof ta);
    ta.dn.data = dn; ta.dn.len = dn_n;
    ta.flags = BR_X509_TA_CA;
    ta.pkey.key_type = BR_KEYTYPE_EC;
    ta.pkey.key.ec.curve = pk->key.ec.curve;
    ta.pkey.key.ec.q = cle;
    ta.pkey.key.ec.qlen = pk->key.ec.qlen;
    return ta;
}

/* --- le serveur ------------------------------------------------------------ */
#define TOTAL (2000000L)
static br_ssl_server_context sc;
static unsigned char sbuf[BR_SSL_BUFSIZE_BIDI];
static long envoye;
static int requete_vue;

static void serveur(void)
{
    int k;
    for (k = 0; k < 4; k++) {
        unsigned st = br_ssl_engine_current_state(&sc.eng);
        unsigned char *b;
        size_t len, n;
        if (st & BR_SSL_SENDREC) {
            b = br_ssl_engine_sendrec_buf(&sc.eng, &len);
            n = sizeof vers_client - nvc < len ? sizeof vers_client - nvc : len;
            if (n) { memcpy(vers_client + nvc, b, n); nvc += n; br_ssl_engine_sendrec_ack(&sc.eng, n); }
        }
        if (st & BR_SSL_RECVREC) {
            b = br_ssl_engine_recvrec_buf(&sc.eng, &len);
            n = nvs < len ? nvs : len;
            if (n) {
                memcpy(b, vers_serveur, n);
                memmove(vers_serveur, vers_serveur + n, nvs - n);
                nvs -= n;
                br_ssl_engine_recvrec_ack(&sc.eng, n);
            }
        }
        if (st & BR_SSL_RECVAPP) {
            b = br_ssl_engine_recvapp_buf(&sc.eng, &len);
            requete_vue = 1;
            br_ssl_engine_recvapp_ack(&sc.eng, len);
        }
        if ((st & BR_SSL_SENDAPP) && requete_vue && envoye < TOTAL && nvc < 32768) {
            long i;
            b = br_ssl_engine_sendapp_buf(&sc.eng, &len);
            if ((long)len > TOTAL - envoye) len = (size_t)(TOTAL - envoye);
            for (i = 0; i < (long)len; i++) b[i] = (unsigned char)((envoye + i) * 7);
            br_ssl_engine_sendapp_ack(&sc.eng, len);
            br_ssl_engine_flush(&sc.eng, 0);
            envoye += (long)len;
        }
    }
}

int main(int argc, char **argv)
{
    size_t nca, nsrv, ncle;
    unsigned char *ca, *srv, *cle, buf[4096];
    static br_skey_decoder_context kd;
    br_x509_certificate chaine[1];
    br_x509_trust_anchor ta;
    MacTLS_Config cfg;
    MacTLS_Context *ctx;
    long recu = 0, tours = 0, juste = 1;
    const char req[] = "GET /grande.jpg HTTP/1.1\r\nHost: essai.example\r\n\r\n";
    size_t parti = 0;
    MacTLS_State s = kMacTLS_Idle;

    if (argc < 4) { fprintf(stderr, "usage : %s ca.der serveur.der cle.der\n", argv[0]); return 2; }
    ca = lire(argv[1], &nca); srv = lire(argv[2], &nsrv); cle = lire(argv[3], &ncle);

    br_skey_decoder_init(&kd);
    br_skey_decoder_push(&kd, cle, ncle);
    if (br_skey_decoder_key_type(&kd) != BR_KEYTYPE_EC) { fprintf(stderr, "clé illisible\n"); return 2; }
    chaine[0].data = srv; chaine[0].data_len = nsrv;
    br_ssl_server_init_full_ec(&sc, chaine, 1, BR_KEYTYPE_EC, br_skey_decoder_get_ec(&kd));
    br_ssl_engine_set_buffer(&sc.eng, sbuf, sizeof sbuf, 1);
    entropy_seed_engine(&sc.eng);
    br_ssl_server_reset(&sc);

    ta = ancre(ca, nca);
    memset(&cfg, 0, sizeof cfg);
    cfg.custom_tas = &ta;
    cfg.custom_tas_count = 1;
    MacTLS_Init();
    ctx = MacTLS_CreateWithConfig("essai.example", 443, &cfg);
    MacTLS_ForceTLS12(ctx);

    while (tours++ < 400000) {
        int k;
        essai_ticks += 2;                                  /* 1/30 s par tour */
        s = MacTLS_Pump(ctx);
        if (s == kMacTLS_Error || s == kMacTLS_Closed) break;
        if (s == kMacTLS_Connected && parti < sizeof req - 1) {
            k = MacTLS_Write(ctx, req + parti, sizeof req - 1 - parti);
            if (k > 0) parti += (size_t)k;
        }
        while ((k = MacTLS_Read(ctx, buf, sizeof buf)) > 0) {
            int i;
            for (i = 0; i < k; i++) if (buf[i] != (unsigned char)((recu + i) * 7)) juste = 0;
            recu += k;
        }
        if (recu >= TOTAL) break;
        serveur();
    }
    printf("  reçu %ld octets sur %ld en %.1f s simulées (%ld tours) ; état %d, erreur Certainly %d, BearSSL %d\n",
           recu, TOTAL, essai_ticks / 60.0, tours, (int)s, (int)MacTLS_GetError(ctx), MacTLS_GetBearSSLError(ctx));
    MacTLS_Close(ctx);
    free(ca); free(srv); free(cle);
    if (recu == TOTAL && juste && essai_ticks > 30 * 60) {
        printf("téléchargement de plus de 30 s en https : TOUT EST BON\n");
        return 0;
    }
    printf("ÉCHEC : téléchargement long coupé%s\n", juste ? "" : " (octets faux)");
    return 1;
}
