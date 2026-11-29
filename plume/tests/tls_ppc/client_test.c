/* Client TLS de test : même configuration BearSSL que Certainly (TLS 1.2,
 * ECDHE + AES-GCM), compilé pour PowerPC 32 bits et lancé sous qemu-ppc.
 * Vérifie : poignée de main, chaîne de certificats, intégrité des données,
 * reprise de session. Mesure le temps processeur de chaque connexion. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "brssl.h"

static int lire(void *ctx, unsigned char *buf, size_t len)
{
    int fd = *(int *)ctx;
    ssize_t n = read(fd, buf, len);
    return n <= 0 ? -1 : (int)n;
}
static int ecrire(void *ctx, const unsigned char *buf, size_t len)
{
    int fd = *(int *)ctx;
    ssize_t n = write(fd, buf, len);
    return n <= 0 ? -1 : (int)n;
}

static double cpu_ms(void) { return (double)clock() * 1000.0 / CLOCKS_PER_SEC; }

int main(int argc, char **argv)
{
    static const uint16_t suites[] = {
        BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        BR_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384, BR_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384 };
    anchor_list anchors = VEC_INIT;
    static br_ssl_client_context sc;
    static br_x509_minimal_context xc;
    static unsigned char iobuf[BR_SSL_BUFSIZE_MONO];
    br_ssl_session_parameters sess;
    int port = atoi(argv[1]), passes = atoi(argv[3]), p, ok = 1;
    memset(&sess, 0, sizeof sess);
    if (read_trust_anchors(&anchors, argv[2]) == 0) { fprintf(stderr, "AC illisible\n"); return 2; }
    for (p = 0; p < passes; p++) {
        struct sockaddr_in a;
        br_sslio_context io;
        unsigned char tampon[4096], ancien_id[32];
        unsigned long fnv = 2166136261UL, total = 0;
        int fd = socket(AF_INET, SOCK_STREAM, 0), n, entete = 1, reprise = p > 0;
        size_t ancien_len = sess.session_id_len;
        double t0;
        memcpy(ancien_id, sess.session_id, 32);
        memset(&a, 0, sizeof a);
        a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = inet_addr("127.0.0.1");
        if (connect(fd, (struct sockaddr *)&a, sizeof a)) { perror("connect"); return 2; }
        t0 = cpu_ms();
        br_ssl_client_init_full(&sc, &xc, anchors.buf, VEC_LEN(anchors));
        br_ssl_engine_set_suites(&sc.eng, suites, 4);
        br_ssl_engine_set_versions(&sc.eng, BR_TLS12, BR_TLS12);
        br_ssl_engine_set_buffer(&sc.eng, iobuf, sizeof iobuf, 0);
        if (reprise) br_ssl_engine_set_session_parameters(&sc.eng, &sess);
        br_ssl_client_reset(&sc, "plume.test", reprise);
        br_sslio_init(&io, &sc.eng, lire, &fd, ecrire, &fd);
        br_sslio_write_all(&io, "GET /big.txt HTTP/1.0\r\n\r\n", 25);
        br_sslio_flush(&io);
        /* corps après « \r\n\r\n » : empreinte FNV-1a indépendante de BearSSL */
        {
            unsigned long etat = 0;
            while ((n = br_sslio_read(&io, tampon, sizeof tampon)) > 0) {
                int k;
                for (k = 0; k < n; k++) {
                    unsigned char c = tampon[k];
                    if (entete) {
                        etat = (etat << 8 | c) & 0xFFFFFFFFUL;
                        if (etat == 0x0D0A0D0AUL) entete = 0;
                        continue;
                    }
                    fnv = (fnv ^ c) * 16777619UL & 0xFFFFFFFFUL;
                    total++;
                }
            }
        }
        if (br_ssl_engine_last_error(&sc.eng) != 0) {
            printf("passe %d : ERREUR BearSSL %d\n", p, br_ssl_engine_last_error(&sc.eng));
            ok = 0; close(fd); continue;
        }
        br_ssl_engine_get_session_parameters(&sc.eng, &sess);
        printf("passe %d : suite %04X, %lu octets, empreinte %08lX, reprise %s, processeur %.0f ms\n",
               p, sc.eng.session.cipher_suite, total, fnv,
               (reprise && ancien_len == sess.session_id_len &&
                !memcmp(ancien_id, sess.session_id, ancien_len)) ? "OUI" : "non",
               cpu_ms() - t0);
        close(fd);
    }
    return ok ? 0 : 1;
}
