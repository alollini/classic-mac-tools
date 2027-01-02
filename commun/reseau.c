/* reseau.c - voir reseau.h */
#include <Files.h>
#include <Gestalt.h>
#include <OpenTransport.h>
#include <OpenTransportProviders.h>      /* OTInetGetInterfaceInfo */
#include <stdlib.h>
#include <string.h>
#include "reseau.h"
#include "certainly.h"
#include "../plume/src/journal.h"
#include "../plume/src/texte.h"          /* L(français, anglais) */

static int ouvert, ot;                   /* ot : Open Transport, ouvert en plus de l'hôte */
typedef long (*Porte)(long op, long a, long b, long c, long d);
static Porte porte;                      /* l'hôte ; NULL : vrai Mac, ou émulateur qui ne sait pas */

/* Étapes du chiffrement : en mémoire, écrites au journal en cas d'échec. Pendant
 * l'attente, le moteur passe des centaines de fois d'un état à l'autre et retour :
 * ce va-et-vient n'est noté qu'une fois. */
static void etape(const char *m, long n)
{
    static const char *am[2]; static long an[2];
    if ((m == am[0] && n == an[0]) || (m == am[1] && n == an[1])) return;
    am[0] = am[1]; an[0] = an[1]; am[1] = m; an[1] = n;
    journal_detail(m, n);
}

static void dire_qui(void)               /* au journal, et dans les Préférences des deux applications */
{
    char m[200];
    strcpy(m, "Chiffrement : ");
    reseau_qui(m + strlen(m), sizeof m - 20);
    journal(m);
}

long reseau_ouvrir(void)
{
    OSStatus e;
    long g = 0;
    if (ouvert) return 0;
    if (Gestalt(HW_GESTALT, &g) == noErr && g && ((Porte)g)(HW_VERSION, 0, 0, 0, 0) >= HW_INTERFACE) {
        porte = (Porte)g; ouvert = 1;
        dire_qui();
        return 0;
    }
    e = InitOpenTransport();
    if (e != noErr) { journal_n("Open Transport n'a pas démarré, erreur", (long)e); return (long)e; }
    ouvert = 1;
    journal("Open Transport démarré.");
    dire_qui();
    MacTLS_Trace = etape;
    return MacTLS_Init() == kMacTLS_OK ? 0 : -1;
}

long reseau_direct(void)
{
    OSStatus e;
    if (!porte || ot) return 0;
    e = InitOpenTransport();
    if (e != noErr) { journal_n("Open Transport n'a pas démarré, erreur", (long)e); return (long)e; }
    ot = 1;
    return 0;
}

int reseau_emule(void)
{
    InetInterfaceInfo i;
    if (porte ? !ot : !ouvert) return 0;
    return OTInetGetInterfaceInfo(&i, kDefaultInetInterface) == noErr && (i.fAddress & 0xFFFFFF00UL) == 0x0A000200UL;
}

void reseau_fermer(void)
{
    if (!ouvert) return;
    if (ot) { CloseOpenTransport(); ot = 0; }
    if (!porte) { MacTLS_Shutdown(); CloseOpenTransport(); }
    porte = NULL;                        /* ses demandes ont été fermées une par une : un autre programme a peut-être les siennes */
    ouvert = 0;
}

const char *reseau_certificat(int b)      /* codes X.509 de BearSSL (bearssl_x509.h) : 33 à 62 */
{
    if (b <= 32 || b > 62) return NULL;
    if (b == 54) return L("Certificat périmé : la date du Mac est-elle juste ?", "Expired certificate: is the Mac's date right?");
    if (b == 56) return L("Le certificat présenté est celui d'un autre site.", "The certificate belongs to another site.");
    return L("Certificat du site non reconnu : la date du Mac est-elle juste ?", "Site certificate not recognized: is the Mac's date right?");
}

/* « 192.168.1.20 », à la suite de o */
static void ip_texte(char *o, unsigned long a)
{
    int k;
    o += strlen(o);
    for (k = 24; k >= 0; k -= 8) {
        unsigned v = (unsigned)(a >> k) & 255;
        if (v > 99) *o++ = (char)('0' + v / 100);
        if (v > 9) *o++ = (char)('0' + v / 10 % 10);
        *o++ = (char)('0' + v % 10);
        if (k) *o++ = '.';
    }
    *o = 0;
}

/* Classic n'a pas de réseau à lui : il partage l'adresse de Mac OS X par une
 * fausse carte Ethernet. Si l'AirPort ou le câble est coupé pendant qu'il
 * tourne, ce partage ne revient pas toujours : seul un redémarrage de Classic le
 * rétablit. Ailleurs (Mac OS 9, SheepShaver), chaque demande ouvre une liaison
 * neuve : la suivante passe dès que le réseau revient (Apple, TN1145). */
void reseau_etat(EtatReseau *r, int noter)
{
    InetInterfaceInfo i;
    long g = 0;
    char m[100];
    OSStatus e = ouvert && !porte ? OTInetGetInterfaceInfo(&i, kDefaultInetInterface) : -1;
    r->ip = e == noErr && i.fAddress != 0;
    r->classic = Gestalt(gestaltMacOSCompatibilityBoxAttr, &g) == noErr &&
                 (g & (1L << gestaltMacOSCompatibilityBoxPresent)) != 0;
    if (!noter) return;
    if (r->ip) {
        strcpy(m, "  adresse IP ");  ip_texte(m, (unsigned long)i.fAddress);
        strcat(m, ", passerelle ");  ip_texte(m, (unsigned long)i.fDefaultGatewayAddr);
        strcat(m, ", DNS ");         ip_texte(m, (unsigned long)i.fDNSAddr);
        journal(m);
    } else journal_n("  pas d'adresse IP (TCP/IP sans réseau ou déchargé), code", (long)e);
    journal(r->classic ? "  sous Classic" : "  hors Classic");
}

/* --- Le Web par l'hôte ------------------------------------------------------------------ */

int reseau_par_hote(void) { return porte != NULL; }

void reseau_qui(char *o, size_t cap)
{
    char n[100];
    if (!porte) { strncpy(o, L("ce Mac (Certainly, TLS 1.2)", "this Mac (Certainly, TLS 1.2)"), cap - 1); o[cap - 1] = 0; return; }
    if (porte(HW_MESSAGE, 0, (long)n, sizeof n, 0) <= 0) strcpy(n, "?");
    strncpy(o, L("l'ordinateur hôte (", "the host computer ("), cap - 1); o[cap - 1] = 0;
    if (strlen(o) + strlen(n) + 2 < cap) { strcat(o, n); strcat(o, ")"); }
}

long reseau_hote_demander(int clair, const char *hote, unsigned short port, const char *tete, const void *corps, size_t n)
{
    static const char H[] = "0123456789ABCDEF";
    const char *c = strchr(tete, ' '), *f, *l;
    char *t, *o;
    long r;
    if (!c || !(f = strchr(++c, ' ')) || !(l = strstr(f, "\r\n"))) return HW_E_DEMANDE;
    o = t = (char *)malloc((size_t)(c - tete) + strlen(hote) + 3 * (size_t)(f - c) + 24);
    if (!t) return HW_E_MEMOIRE;
    memcpy(o, tete, (size_t)(c - tete)); o += c - tete;               /* « GET » */
    strcpy(o, clair ? "http://" : "https://"); strcat(o, hote); o += strlen(o);
    if (port && port != (clair ? 80 : 443)) {
        unsigned v = port, d = 10000;
        *o++ = ':';
        while (d > v) d /= 10;
        for (; d; d /= 10) *o++ = (char)('0' + v / d % 10);
    }
    for (; c < f; c++) {                                              /* ce que l'hôte refuserait dans une adresse */
        unsigned char k = (unsigned char)*c;
        if (k <= ' ' || k >= 0x7F || strchr("\"<>\\^`{|}", k)) { *o++ = '%'; *o++ = H[k >> 4]; *o++ = H[k & 15]; }
        else *o++ = (char)k;
    }
    *o = 0;
    r = porte(HW_OUVRE, (long)t, (long)(l + 2), (long)corps, (long)n);
    free(t);
    return r;
}

long reseau_hote_etat(long no, long f[4]) { return porte(HW_ETAT, no, (long)f, 0, 0); }
long reseau_hote_lire(long no, void *p, long max) { return porte(HW_LIT, no, (long)p, max, 0); }
void reseau_hote_fermer(long no) { if (porte && no > 0) porte(HW_FERME, no, 0, 0, 0); }

char *reseau_hote_tete(long no, long statut)
{
    long n = porte(HW_ENTETES, no, 0, 0, 0), k;
    char *t = (char *)malloc((size_t)(n < 0 ? 0 : n) + 24);
    if (!t) return NULL;
    strcpy(t, "HTTP/1.1 000 \r\n");
    t[9] = (char)('0' + statut / 100 % 10); t[10] = (char)('0' + statut / 10 % 10); t[11] = (char)('0' + statut % 10);
    k = n > 0 ? porte(HW_ENTETES, no, (long)(t + 15), n, 0) : 0;
    strcpy(t + 15 + (k > 0 ? k : 0), "\r\n");
    return t;
}

const char *reseau_hote_erreur(long no, long code)
{
    char m[170];
    m[0] = 0;
    if (no > 0) porte(HW_MESSAGE, no, (long)m, sizeof m, 0);
    journal_n("L'ordinateur hôte : code", code);
    if (m[0]) journal(m);
    switch (code) {
    case HW_E_NOM:        return L("Site introuvable : l'adresse est-elle juste, l'ordinateur hôte a-t-il le réseau ?", "Site not found: is the address right, does the host computer have a network?");
    case HW_E_LIAISON:    return L("Connexion impossible (ordinateur hôte).", "Cannot connect (host computer).");
    case HW_E_CHIFFRE:    return L("L'ordinateur hôte et ce site n'ont pas de chiffrement en commun.", "The host computer and this site share no encryption.");
    case HW_E_CERTIFICAT: return L("L'ordinateur hôte refuse le certificat de ce site.", "The host computer refuses this site's certificate.");
    case HW_E_SILENCE:    return L("Le site ne répond plus.", "The site stopped answering.");
    case HW_E_COUPEE:     return L("Le site a coupé la connexion.", "The site closed the connection.");
    case HW_E_TROP:       return L("Réponse trop grande.", "Reply too large.");
    case HW_E_MEMOIRE:    return L("Mémoire insuffisante.", "Not enough memory.");
    default:              return L("L'ordinateur hôte n'a pas pu faire cette demande.", "The host computer could not make this request.");
    }
}
