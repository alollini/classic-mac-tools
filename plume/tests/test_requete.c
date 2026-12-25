/* Simule le serveur : réponse livrée par petits morceaux, en chunked ou non. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "certainly.h"
#include "OpenTransportProviders.h"
#include "ot_transport.h"
#include "requete.h"
#include "reseau.h"
#include "OpenTransport.h"
#include "Gestalt.h"
#include "api.h"
#include "journal.h"          /* PLUME_VERSION */
static unsigned long ticks; unsigned long TickCount(void) { return ticks; }
struct MacTLS_Context { int x; };
/* comme sur un vrai Mac : rien ne répond tant qu'Open Transport n'est pas ouvert */
static int ot_ouvert; OSStatus InitOpenTransport(void) { ot_ouvert++; return 0; } void CloseOpenTransport(void) { ot_ouvert--; }
MacTLS_Error MacTLS_Init(void) { return kMacTLS_OK; } void MacTLS_Shutdown(void) { } void (*MacTLS_Trace)(const char *, long);
static struct MacTLS_Context ctx;
static const char *reponse; static size_t pos, morceau; static int pompes, ferme_apres, ecrit;
static char envoye[100000]; static size_t envoye_n;
/* 1.0d18 : panne réseau simulée (code d'erreur, Classic, adresse IP, connexion bloquée) */
static int code_x509; static MacTLS_Error code_err = kMacTLS_ErrCertificate; static int sous_classic, a_ip = 1, bloque;
short Gestalt(unsigned long s, long *r) { if (s != gestaltMacOSCompatibilityBoxAttr) return -5551; *r = sous_classic ? 1 : 0; return 0; }   /* pas de 'SSSh' : un vrai Mac */
OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *i, long n) {
    memset(i, 0, sizeof *i);
    if (!a_ip) return -3201;                 /* kOTNotFoundErr */
    i->fAddress = 0xC0A80114; i->fDefaultGatewayAddr = 0xC0A80101; i->fDNSAddr = 0x08080808; return 0; }
MacTLS_Context *MacTLS_Create(const char *h, uint16_t p) { if (!ot_ouvert) { printf("ÉCHEC : liaison demandée sans reseau_ouvrir()\n"); exit(1); } pompes = 0; pos = 0; envoye_n = 0; return &ctx; }
void MacTLS_ForceTLS12(MacTLS_Context *c); int MacTLS_Resumed(const MacTLS_Context *c); void MacTLS_ForgetSession(void);
MacTLS_State MacTLS_GetState(const MacTLS_Context *c) {
    return bloque || pompes < 3 ? kMacTLS_Connecting : pompes < 6 ? kMacTLS_Handshaking : kMacTLS_Connected; }
MacTLS_Error MacTLS_GetError(const MacTLS_Context *c) { return code_err; }
void MacTLS_Close(MacTLS_Context *c) {}
MacTLS_State MacTLS_Pump(MacTLS_Context *c) {
    pompes++; ticks++;
    if (bloque || pompes < 3) return kMacTLS_Connecting;
    if (pompes < 6) return kMacTLS_Handshaking;
    if (!reponse) return kMacTLS_Error;
    if (pos >= strlen(reponse) && ferme_apres) return kMacTLS_Closed;
    return kMacTLS_Connected; }
int MacTLS_Write(MacTLS_Context *c, const void *d, size_t n) { if (n > 700) n = 700; memcpy(envoye + envoye_n, d, n); envoye_n += n; return (int)n; }
int MacTLS_Read(MacTLS_Context *c, void *b, size_t n) {
    if (!reponse) return -1; size_t reste = strlen(reponse) - pos; static int alterne;
    if (!reste || (alterne++ & 1)) return 0;          /* parfois rien de disponible */
    if (n > morceau) n = morceau; if (n > reste) n = reste;
    memcpy(b, reponse + pos, n); pos += n; return (int)n; }

static void essai(const char *titre, const char *rep, size_t m, int ferme) {
    Requete r; memset(&r, 0, sizeof r); reponse = rep; morceau = m; ferme_apres = ferme;
    req_demarrer(&r, "sk-test", strdup("{\"a\":1}"), 7);
    int n = 0, actifs = 0, inactifs = 0;
    while (r.etat == REQ_EN_COURS && n++ < 100000) { req_pomper(&r); if (r.actif) actifs++; else inactifs++; }
    printf("    pompages actifs %d, sans rien (le Mac cède la main) %d\n", actifs, inactifs);
    printf("%-34s état=%d statut=%d corps=[%.*s]%s\n", titre, r.etat, r.statut, (int)(r.corps_n > 60 ? 60 : r.corps_n), r.corps ? r.corps : "", r.etat == REQ_ERREUR ? (char*)r.erreur : "");
    req_liberer(&r); }
/* 1.0d19 : http:// en clair, par la couche TCP de Certainly (simulée ici) */
static OTTransport tcp; static int tcp_port, tcp_pompes, tcp_mode;   /* mode : 0 fin propre, 1 coupure, 2 nom introuvable */
static const char *tcp_rep; static size_t tcp_pos; static char tcp_envoye[4096]; static size_t tcp_n;
OTTransport *ot_transport_create(const char *h, unsigned short p) {
    memset(&tcp, 0, sizeof tcp); tcp.state = kOTTransport_ResolvingDNS; tcp_port = p; tcp_pompes = 0; tcp_pos = 0; tcp_n = 0;
    return &tcp; }
OTTransportState ot_transport_pump(OTTransport *t) {
    tcp_pompes++; ticks++;
    if (t->state == kOTTransport_ResolvingDNS && tcp_pompes > 2) {
        if (tcp_mode == 2) { t->state = kOTTransport_Error; t->lastError = -3201; }
        else t->state = kOTTransport_Connected;
    }
    if (tcp_mode == 1 && t->state == kOTTransport_Connected && tcp_pos >= strlen(tcp_rep)) {
        t->state = kOTTransport_Error; t->lastError = -3162; }        /* coupure brutale après la réponse */
    return t->state; }
int ot_transport_send(OTTransport *t, const void *b, size_t n) {
    if (t->state != kOTTransport_Connected) return -1;
    if (n > 300) n = 300; memcpy(tcp_envoye + tcp_n, b, n); tcp_n += n; tcp_envoye[tcp_n] = 0; return (int)n; }
int ot_transport_recv(OTTransport *t, void *b, size_t n) {
    size_t reste = strlen(tcp_rep) - tcp_pos;
    if (t->state != kOTTransport_Connected) return -1;
    if (!reste) return tcp_mode == 0 ? -1 : 0;          /* -1 : le serveur a fini (ordRel) */
    if (n > 13) n = 13; if (n > reste) n = reste;
    memcpy(b, tcp_rep + tcp_pos, n); tcp_pos += n; return (int)n; }
void ot_transport_close(OTTransport *t) { if (t->state == kOTTransport_Connected) t->state = kOTTransport_Closing; }
void ot_transport_destroy(OTTransport *t) { t->state = kOTTransport_Idle; }

static int en_clair(void)
{
    int e = 0, m;
    static const char *const nom[] = { "fin propre", "coupure brutale après la réponse", "nom introuvable" };
    printf("\nhttp:// en clair (1.0d19) :\n");
    for (m = 0; m < 3; m++) {
        Requete r;
        memset(&r, 0, sizeof r);
        tcp_mode = m;
        sous_classic = 0; a_ip = 1;
        tcp_rep = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n<p>Leap again!</p>";
        req_demarrer_http(&r, "frogfind.com", "/?q=macintosh%20se", 1);
        while (r.etat == REQ_EN_COURS) req_pomper(&r);
        printf("  %-34s état=%d statut=%d corps=[%.*s] %s\n", nom[m], r.etat, r.statut,
               (int)r.corps_n, r.corps ? r.corps : "", r.etat == REQ_ERREUR ? (char *)r.erreur : "");
        if (tcp_port != 80) { printf("ÉCHEC : port %d au lieu de 80\n", tcp_port); e++; }
        if (m < 2 && (r.etat != REQ_FINIE || r.statut != 200 || r.corps_n != 18)) { printf("ÉCHEC : réponse en clair\n"); e++; }
        if (m == 2 && (r.etat != REQ_ERREUR || !strstr((char *)r.erreur, "introuvable"))) { printf("ÉCHEC : nom introuvable\n"); e++; }
        if (r.tcp || r.tls) { printf("ÉCHEC : liaison pas refermée\n"); e++; }
        req_liberer(&r);
    }
    if (strncmp(tcp_envoye, "GET /?q=macintosh%20se HTTP/1.1\r\nHost: frogfind.com\r\n", 52)) { printf("ÉCHEC : demande\n"); e++; }
    if (!strstr(tcp_envoye, "\r\nUser-Agent: Plume/" PLUME_VERSION " (alollini's Plume browser; Macintosh; PPC Mac OS 9.0.4; "
                            "+https://www.espacelollini.com/) Certainly/BearSSL\r\n")) { printf("ÉCHEC : User-Agent\n"); e++; }
    printf("  demande envoyée :\n%s", tcp_envoye);
    printf(e ? "%d ÉCHEC(S) (http en clair)\n" : "http en clair : TOUT EST BON\n", e);
    return e;
}

/* 1.0d20 : liaison fermée avant la longueur annoncée (Content-Length) :
 * réponse refusée, rien n'est rendu comme complet (avant : 1,6 Mo d'une
 * image de 2,5 Mo enregistrés sans message). En https et en http.
 * 1.0d21 : la partie reçue reste dans corps, marquée incomplet. */
static int coupees(void)
{
    int e = 0, m;
    static const char rep[] = "HTTP/1.1 200 OK\r\nContent-Type: image/jpeg\r\nContent-Length: 100\r\n\r\n"
                              "0123456789012345678901234567890123456789012345678901234567890";   /* 61 sur 100 */
    static const char juste[] = "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n0123456789";
    printf("\nréponse coupée avant sa longueur (1.0d20) :\n");
    for (m = 0; m < 4; m++) {
        Requete r;
        int coupe = m < 2;
        memset(&r, 0, sizeof r);
        sous_classic = 0; a_ip = 1; bloque = 0;
        if (m == 0 || m == 2) {                          /* https */
            reponse = coupe ? rep : juste; morceau = 13; ferme_apres = 1; pos = 0;
            req_demarrer_get(&r, "upload.wikimedia.org", "/x.jpg");
        } else {                                         /* http, fermeture propre (ordRel) */
            tcp_mode = 0; tcp_rep = coupe ? rep : juste;
            req_demarrer_http(&r, "frogfind.com", "/x.jpg", 1);
        }
        while (r.etat == REQ_EN_COURS) req_pomper(&r);
        printf("  %-5s %-8s état=%d %s\n", m == 0 || m == 2 ? "https" : "http", coupe ? "coupée" : "entière",
               r.etat, r.etat == REQ_ERREUR ? (char *)r.erreur : "");
        if (coupe && (r.etat != REQ_ERREUR || !strstr((char *)r.erreur, "incompl"))) { printf("ÉCHEC : réponse coupée acceptée\n"); e++; }
        /* 1.0d21 : ce qui est arrivé reste lisible, marqué incomplet */
        if (coupe && (!r.incomplet || r.attendu != 100 || r.corps_n != 61 || r.statut != 200 || !r.corps
                      || memcmp(r.corps, rep + strlen(rep) - 61, 61) != 0 || r.corps[61] != 0)) { printf("ÉCHEC : partie reçue perdue\n"); e++; }
        if (!coupe && r.incomplet) { printf("ÉCHEC : réponse entière dite incomplète\n"); e++; }
        if (!coupe && (r.etat != REQ_FINIE || r.corps_n != 10)) { printf("ÉCHEC : réponse entière refusée\n"); e++; }
        req_liberer(&r);
    }
    reponse = NULL;
    printf(e ? "%d ÉCHEC(S) (réponses coupées)\n" : "réponses coupées : TOUT EST BON\n", e);
    return e;
}

/* 1.0d18 : une panne réseau donne le bon conseil, et la demande suivante repart de zéro */
static int panne(const char *titre, MacTLS_Error code, int classic, int ip, int bloquer, const char *attendu)
{
    Requete r; unsigned long t0 = ticks; int ok;
    memset(&r, 0, sizeof r);
    code_err = code; sous_classic = classic; a_ip = ip; bloque = bloquer; reponse = NULL;
    printf("  %s\n", titre);
    req_demarrer_get(&r, "fr.wikipedia.org", "/");
    while (r.etat == REQ_EN_COURS) req_pomper(&r);
    ok = r.etat == REQ_ERREUR && strstr((char *)r.erreur, attendu) && r.tls == NULL;
    printf("    -> %s  (%lu s)%s\n", (char *)r.erreur, (ticks - t0) / 60, ok ? "" : "   <- ÉCHEC");
    req_liberer(&r);
    return !ok;
}
static int pannes(void)
{
    int e = 0; Requete r;
    printf("\npannes réseau (1.0d18) :\n");
    e += panne("Classic, nom introuvable", kMacTLS_ErrDNS, 1, 1, 0, "Classic (");
    e += panne("Classic, connexion refusée", kMacTLS_ErrConnect, 1, 1, 0, "Classic (");
    e += panne("Classic, coupure en cours de route", kMacTLS_ErrRead, 1, 1, 0, "seau.");
    e += panne("Mac OS 9 sans adresse IP", kMacTLS_ErrDNS, 0, 0, 0, "IP)");
    e += panne("Mac OS 9 avec adresse IP, nom introuvable", kMacTLS_ErrDNS, 0, 1, 0, "introuvable");
    e += panne("Open Transport en erreur", kMacTLS_ErrOT, 0, 1, 0, "Open Transport");
    e += panne("connexion bloquée (45 s, pas 150)", kMacTLS_ErrOT, 0, 1, 1, "pond pas");
    /* le réseau revient : la demande suivante passe, sans rien relancer */
    code_err = kMacTLS_ErrCertificate; sous_classic = 0; a_ip = 1; bloque = 0;
    reponse = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok"; morceau = 50; ferme_apres = 0;
    memset(&r, 0, sizeof r);
    req_demarrer_get(&r, "fr.wikipedia.org", "/");
    while (r.etat == REQ_EN_COURS) req_pomper(&r);
    if (r.etat != REQ_FINIE || r.statut != 200) { printf("ÉCHEC : demande après le retour du réseau\n"); e++; }
    else printf("  réseau revenu : demande suivante finie, statut 200\n");
    req_liberer(&r);
    printf(e ? "%d ÉCHEC(S) (pannes)\n" : "pannes réseau : TOUT EST BON\n", e);
    return e;
}

int main(void) {
    if (reseau_ouvrir() || reseau_ouvrir() || ot_ouvert != 1) { printf("ÉCHEC : reseau_ouvrir (une seule ouverture)\n"); return 1; }
    essai("content-length, morceaux de 7", "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 19\r\n\r\n{\"content\":\"bonjour\"}", 7, 0);
    essai("chunked, morceaux de 5", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n6\r\n{\"a\":1\r\n3\r\n,\"b\r\n4\r\n\":2}\r\n0\r\n\r\n", 5, 0);
    essai("sans longueur, fermeture", "HTTP/1.1 401 Unauthorized\r\nContent-Type: application/json\r\n\r\n{\"type\":\"error\"}", 9, 1);
    essai("fermeture sans réponse", "", 9, 1);
    reponse = NULL; { Requete r; memset(&r,0,sizeof r); req_demarrer(&r,"k",strdup("{}"),2); while (r.etat==REQ_EN_COURS) req_pomper(&r); printf("%-34s état=%d %s\n","erreur certificat", r.etat, (char*)r.erreur); req_liberer(&r);}
    {   /* certificat périmé : Certainly dit « chiffrement », BearSSL 54 ; le message parle de la date */
        Requete r; memset(&r,0,sizeof r); code_err = kMacTLS_ErrHandshake; code_x509 = 54; req_demarrer_get(&r,"exemple.fr","/"); while (r.etat==REQ_EN_COURS) req_pomper(&r);
        printf("%-34s état=%d %s\n","certificat périmé", r.etat, (char*)r.erreur);
        if (r.err_tls != kMacTLS_ErrCertificate || !strstr((char*)r.erreur, "date du Mac")) { printf("ÉCHEC : certificat périmé\n"); return 1; }
        req_liberer(&r); code_x509 = 0; code_err = kMacTLS_ErrCertificate; }
    printf("requête envoyée (début) :\n%.*s\n", 260, envoye);
    {   /* 1.0d15 : en-têtes d'une réponse (redirection, type), code TLS d'un échec */
        Requete r; char v[200]; int e = 0;
        memset(&r, 0, sizeof r);
        reponse = "HTTP/1.1 301 Moved Permanently\r\nLOCATION:   https://exemple.fr/b?x=1  \r\n"
                  "Content-Type: text/html; charset=UTF-8\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc\r\n0\r\n\r\n";
        morceau = 11; ferme_apres = 0;
        req_demarrer_get(&r, "exemple.fr", "/a");
        while (r.etat == REQ_EN_COURS) req_pomper(&r);
        if (r.etat != REQ_FINIE || r.statut != 301) { printf("ÉCHEC : 301 lu\n"); e++; }
        if (req_entete(&r, "location", v, sizeof v) || strcmp(v, "https://exemple.fr/b?x=1")) { printf("ÉCHEC : Location (casse, blancs)\n"); e++; }
        if (req_entete(&r, "content-type", v, sizeof v) || strcmp(v, "text/html; charset=UTF-8")) { printf("ÉCHEC : Content-Type\n"); e++; }
        if (!req_entete(&r, "set-cookie", v, sizeof v)) { printf("ÉCHEC : en-tête absent\n"); e++; }
        if (!req_entete(&r, "location", v, 5)) { printf("ÉCHEC : valeur trop longue refusée\n"); e++; }
        if (r.corps_n != 3 || memcmp(r.corps, "abc", 3)) { printf("ÉCHEC : corps chunked après les en-têtes\n"); e++; }
        req_liberer(&r);
        reponse = NULL;
        memset(&r, 0, sizeof r);
        req_demarrer_get(&r, "exemple.fr", "/");
        while (r.etat == REQ_EN_COURS) req_pomper(&r);
        if (r.etat != REQ_ERREUR || r.err_tls != kMacTLS_ErrCertificate) { printf("ÉCHEC : code TLS gardé\n"); e++; }
        if (!req_entete(&r, "location", v, sizeof v)) { printf("ÉCHEC : pas d'en-tête sans réponse\n"); e++; }
        req_liberer(&r);
        printf(e ? "\n%d ÉCHEC(S) (en-têtes)\n" : "\nen-têtes et code TLS : TOUT EST BON\n", e);
        e += pannes();
        e += en_clair();
        e += coupees();
        return e != 0;
    }
}
OSStatus MacTLS_GetOTError(const MacTLS_Context *c) { return -3155; }
int MacTLS_GetBearSSLError(const MacTLS_Context *c) { return code_x509; }
void journal(const char *u8) { printf("    journal : %s\n", u8); }
void journal_n(const char *u8, long n) { printf("    journal : %s %ld\n", u8, n); }
void journal_detail(const char *u8, long n) { }
void journal_detail_effacer(void) { }
void journal_detail_ecrire(void) { printf("    (détail écrit)\n"); }
void journal_memoire(void) { }
static unsigned long us; unsigned long journal_us(void) { return us += 1000; }
long StackSpace(void) { return 100000; }
long FreeMem(void) { return 1000000; }
void MacTLS_ForceTLS12(MacTLS_Context *c) { }
int MacTLS_Resumed(const MacTLS_Context *c) { return 0; }
void MacTLS_ForgetSession(void) { }
