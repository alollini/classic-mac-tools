/* test_hote.c - les demandes de Plume par l'ordinateur hôte : requete.c, reseau.c et le
 * vrai module hote_web dans un seul programme, sans Mac ni émulateur.
 * Lancé par tests/hote.sh : test_hote port_http port_tls_inconnu [reseau] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "requete.h"
#include "reseau.h"
#include "Gestalt.h"
#include "OpenTransportProviders.h"
#include "ot_transport.h"
#include "texte.h"
#include "journal.h"

extern long porte_essai(long, long, long, long, long);
extern int porte_appels, porte_plein;
static int sans_hote, ot_ouvert, echecs, essais;
static char dernier_journal[4000];

/* Sur un Mac qui a la porte, ni Open Transport ni Certainly ne doivent servir */
static void interdit(const char *q) { printf("ÉCHEC : %s appelé alors que l'hôte est là\n", q); exit(1); }
short Gestalt(unsigned long s, long *r) { if (s == HW_GESTALT && !sans_hote) { *r = (long)porte_essai; return 0; } return -5551; }
OSStatus InitOpenTransport(void) { ot_ouvert++; if (!sans_hote) interdit("InitOpenTransport"); return 0; }
void CloseOpenTransport(void) { ot_ouvert--; }
OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *i, long k) { (void)k; memset(i, 0, sizeof *i); interdit("OTInetGetInterfaceInfo"); return 0; }
void (*MacTLS_Trace)(const char *, long);
MacTLS_Error MacTLS_Init(void) { return kMacTLS_OK; }
void MacTLS_Shutdown(void) { }
MacTLS_Context *MacTLS_Create(const char *h, uint16_t p) { (void)h; (void)p; interdit("MacTLS_Create"); return NULL; }
MacTLS_State MacTLS_Pump(MacTLS_Context *c) { (void)c; interdit("MacTLS_Pump"); return kMacTLS_Error; }
void MacTLS_Close(MacTLS_Context *c) { (void)c; }
int MacTLS_Write(MacTLS_Context *c, const void *d, size_t n) { (void)c; (void)d; (void)n; return -1; }
int MacTLS_Read(MacTLS_Context *c, void *d, size_t n) { (void)c; (void)d; (void)n; return -1; }
MacTLS_State MacTLS_GetState(const MacTLS_Context *c) { (void)c; return kMacTLS_Error; }
MacTLS_Error MacTLS_GetError(const MacTLS_Context *c) { (void)c; return kMacTLS_OK; }
OSStatus MacTLS_GetOTError(const MacTLS_Context *c) { (void)c; return 0; }
int MacTLS_GetBearSSLError(const MacTLS_Context *c) { (void)c; return 0; }
void MacTLS_ForceTLS12(MacTLS_Context *c) { (void)c; }
void MacTLS_ForgetSession(void) { interdit("MacTLS_ForgetSession"); }
int MacTLS_Resumed(const MacTLS_Context *c) { (void)c; return 0; }
OTTransport *ot_transport_create(const char *h, unsigned short p) { (void)h; (void)p; interdit("ot_transport_create"); return NULL; }
OTTransportState ot_transport_pump(OTTransport *t) { return t->state; }
int ot_transport_send(OTTransport *t, const void *b, size_t n) { (void)t; (void)b; (void)n; return -1; }
int ot_transport_recv(OTTransport *t, void *b, size_t n) { (void)t; (void)b; (void)n; return -1; }
void ot_transport_close(OTTransport *t) { (void)t; }
void ot_transport_destroy(OTTransport *t) { (void)t; }

unsigned long TickCount(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)(t.tv_sec * 60 + t.tv_nsec / 16666667); }
unsigned long journal_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)(t.tv_sec * 1000000 + t.tv_nsec / 1000); }
long FreeMem(void) { return 1 << 24; }
long StackSpace(void) { return 1 << 16; }
void journal(const char *s) { if (strlen(dernier_journal) + strlen(s) + 2 < sizeof dernier_journal) { strcat(dernier_journal, s); strcat(dernier_journal, "\n"); } }
void journal_n(const char *s, long n) { char t[300]; snprintf(t, sizeof t, "%s %ld", s, n); journal(t); }
void journal_detail(const char *s, long n) { (void)s; (void)n; }
void journal_detail_effacer(void) { }
void journal_detail_ecrire(void) { }
void journal_memoire(void) { }

static Requete R;
static char m[300];
static int repos;
static void ok(int v, const char *quoi) { essais++; if (!v) { echecs++; printf("ÉCHEC : %s\n   état %d, HTTP %d, %u octets, « %s »\n%s", quoi, R.etat, R.statut, (unsigned)R.corps_n, R.erreur, dernier_journal); } }
static EtatReq mener(void)
{
    EtatReq e;
    repos = 0;
    while ((e = req_pomper(&R)) == REQ_EN_COURS) if (!R.actif) { usleep(3000); repos++; }     /* comme WaitNextEvent */
    strcpy(m, (char *)R.erreur);
    return e;
}

int main(int nb, char **v)
{
    char t[300], *j;
    size_t n;
    if (nb < 3) return 2;
    g_langue = LANGUE_FR;
    sans_hote = 1; ok(!reseau_ouvrir() && !reseau_par_hote() && ot_ouvert == 1, "vrai Mac : Open Transport et Certainly, comme avant");
    reseau_qui(t, sizeof t); ok(strstr(t, "Certainly") != NULL, "la ligne des Préférences, vrai Mac"); puts(t);
    reseau_fermer(); ok(!ot_ouvert, "fermé");
    sans_hote = 0; ok(!reseau_ouvrir() && reseau_par_hote() && !ot_ouvert, "l'hôte est là : Open Transport n'est pas ouvert");
    reseau_qui(t, sizeof t); ok(strstr(t, "l'ordinateur hôte (libcurl/") != NULL, "la ligne des Préférences, hôte"); puts(t);

    /* le serveur piégé n'est joignable qu'avec un numéro de port : « 127.0.0.1:port » tient lieu de nom */
    sprintf(t, "127.0.0.1:%s", v[1]);
    ok(!req_demarrer_http(&R, t, "/bonjour", 1) && mener() == REQ_FINIE && R.statut == 200 && R.corps_n == 7 && !strcmp(R.corps, "bonjour"), "GET simple");
    { char x[100]; ok(!req_entete(&R, "content-type", x, sizeof x) && !strcmp(x, "text/plain; charset=utf-8") && !req_entete(&R, "content-length", x, sizeof x) && !strcmp(x, "7"), "entêtes lus comme avant"); }
    ok(strstr(dernier_journal, "par l'hôte") != NULL, "le bilan du journal dit qui a chiffré");
    ok(repos > 0, "l'attente rend la main");
    req_demarrer_http(&R, t, "/gzip", 1); ok(mener() == REQ_FINIE && R.corps_n == 85000, "gzip");
    req_demarrer_http(&R, t, "/morceaux", 1); ok(mener() == REQ_FINIE && !strcmp(R.corps, "morceau 0;morceau 1;morceau 2;morceau 3;morceau 4;"), "morceaux");
    req_demarrer_http(&R, t, "/redirige", 1); { char x[100]; ok(mener() == REQ_FINIE && R.statut == 302 && !req_entete(&R, "location", x, sizeof x) && !strcmp(x, "/bonjour"), "redirection"); }
    req_demarrer_http(&R, t, "/absent", 1); ok(mener() == REQ_FINIE && R.statut == 404 && !strcmp(R.corps, "rien ici"), "404");
    req_demarrer_http(&R, t, "/gros", 1); ok(mener() == REQ_FINIE && R.corps_n == 700000 && (unsigned char)R.corps[699999] == ((699999 * 7 + (699999 >> 8)) & 255), "700 Ko");
    req_demarrer_http(&R, t, "/gros", 1); R.max = 100000; ok(mener() == REQ_ERREUR && strstr(m, "trop grande"), "plus grand que max : refusé");
    req_demarrer_http(&R, t, "/sans-longueur", 1); ok(mener() == REQ_FINIE && R.corps_n == 5000, "sans longueur annoncée");
    req_demarrer_http(&R, t, "/coupe", 1); ok(mener() == REQ_ERREUR && R.incomplet && R.attendu == 1000 && R.corps_n == 400 && R.statut == 200, "coupée : gardée, marquée incomplète (onglet Images)");
    req_demarrer_http(&R, t, "/ferme", 1); ok(mener() == REQ_ERREUR && !R.incomplet && m[0], "fermée sans réponse");
    req_demarrer_http(&R, t, "/muet", 1); ok(mener() == REQ_ERREUR && strstr(m, "ne r"), "muette");
    porte_plein = 5; req_demarrer_http(&R, t, "/bonjour", 1); ok(mener() == REQ_FINIE && R.corps_n == 7, "l'hôte est plein : la demande attend, puis passe");
    req_demarrer_http(&R, t, "/a b\"c", 1); ok(mener() == REQ_FINIE && R.statut == 404, "chemin avec espace et guillemet : encodé, pas refusé");
    req_demarrer_http(&R, "nexiste-pas.invalid", "/", 1); ok(mener() == REQ_ERREUR && R.err_tls == kMacTLS_ErrDNS && strstr(m, "introuvable"), "site inconnu");
    sprintf(t, "127.0.0.1:%s", v[2]); req_demarrer_http(&R, t, "/bonjour", 0); ok(mener() == REQ_ERREUR && R.err_tls == kMacTLS_ErrCertificate && strstr(m, "certificat"), "certificat refusé : dit, et jamais retenté autrement");
    sprintf(t, "127.0.0.1:%s", v[1]);
    for (n = 0; n < 60; n++) { req_demarrer_http(&R, t, n & 1 ? "/lent" : "/gros", 1); for (nb = 0; nb < (int)(n % 7); nb++) { req_pomper(&R); usleep(500); } req_liberer(&R); }
    req_demarrer_http(&R, t, "/bonjour", 1); ok(mener() == REQ_FINIE, "soixante demandes annulées : rien ne reste chez l'hôte");
    if (v[3]) {                               /* le vrai réseau */
        req_demarrer_get(&R, "www.espacelollini.com", "/"); ok(mener() == REQ_FINIE && R.statut == 200 && R.corps_n > 5000, "https://www.espacelollini.com/");
        j = strdup("{\"model\":\"claude-haiku-5-5\",\"max_tokens\":5,\"messages\":[{\"role\":\"user\",\"content\":\"hi\"}]}");
        dernier_journal[0] = 0;
        req_demarrer(&R, "sk-ant-cle-fausse-0000", j, strlen(j)); ok(mener() == REQ_FINIE && R.statut == 401 && strstr(R.corps, "error"), "API Claude, fausse clé : 401, l'erreur lisible");
        printf("%.200s\n", R.corps ? R.corps : "");
        ok(!strstr(dernier_journal, "cle-fausse") && !strstr(dernier_journal, "max_tokens"), "ni la clé ni le texte au journal");
    }
    req_liberer(&R);
    reseau_fermer(); ok(!ot_ouvert, "au revoir");
    printf(echecs ? "%d ÉCHEC(S) sur %d\n" : "Plume par l'hôte : TOUT EST BON (%d échec, %d essais)\n", echecs, essais);
    return echecs != 0;
}
