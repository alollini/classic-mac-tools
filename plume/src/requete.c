/* requete.c - voir requete.h. TLS : bibliothèque Certainly (BearSSL + Open Transport). */
#include <Events.h>
#include <Memory.h>
#include <Gestalt.h>
#include <OpenTransportProviders.h>   /* OTInetGetInterfaceInfo (OTInetClientLib) */
#include <string.h>
#include <stdlib.h>
#include "requete.h"
#include "api.h"
#include "texte.h"
#include "http.h"
#include "journal.h"          /* http_split_response, http_decode_chunked (exemple Certainly) */
#include "cv_core.h"          /* cv_mem_* : gros blocs en mémoire temporaire */
#include "ot_transport.h"     /* http:// : la couche TCP de Certainly, sans TLS */

#define DELAI_MAX   (150L * 60)   /* 150 s sans rien recevoir, en ticks */
#define DELAI_CNX   (45L * 60)    /* nom + connexion TCP : quelques secondes d'habitude */
#define MORCEAU     1024

int req_tls13 = 0;          /* envoi par petits morceaux : pas de débordement d'Open Transport */

/* --- Liaison : TLS (Certainly) ou TCP en clair --------------------------
 * En clair, la même couche Open Transport que Certainly (ot_transport.c),
 * sans chiffrement : ses états sont traduits en ceux de Certainly, et le
 * reste de ce fichier ne voit pas la différence. */
static void fermer(Requete *r)
{
    if (r->tls) { MacTLS_Close(r->tls); r->tls = NULL; }
    if (r->tcp) {
        ot_transport_close((OTTransport *)r->tcp);
        ot_transport_destroy((OTTransport *)r->tcp);
        r->tcp = NULL;
    }
}

static MacTLS_State l_etat(const Requete *r)
{
    if (r->tls) return MacTLS_GetState(r->tls);
    if (r->tcp) {
        OTTransportState t = ((OTTransport *)r->tcp)->state;
        if (r->fin_tcp || t == kOTTransport_Closing || t == kOTTransport_Closed) return kMacTLS_Closed;
        if (t == kOTTransport_Error) return kMacTLS_Error;
        return t == kOTTransport_Connected ? kMacTLS_Connected : kMacTLS_Connecting;
    }
    return kMacTLS_Error;
}

static MacTLS_State l_pomper(Requete *r)
{
    if (r->tls) return MacTLS_Pump(r->tls);
    if (r->tcp) {
        OTTransport *t = (OTTransport *)r->tcp;
        OTTransportState s = ot_transport_pump(t);
        if (s == kOTTransport_Connecting || s == kOTTransport_Connected) r->nom_trouve = 1;
        /* coupure après une réponse reçue (« Connection: close » fermée
         * brutalement) : la fin, pas une erreur ; complete() jugera */
        if (s == kOTTransport_Error && r->recu_n) r->fin_tcp = 1;
    }
    return l_etat(r);
}

static int l_ecrire(Requete *r, const void *p, size_t n)
{
    if (r->tls) return MacTLS_Write(r->tls, p, n);
    return r->tcp ? ot_transport_send((OTTransport *)r->tcp, p, n) : -1;
}

static int l_lire(Requete *r, void *p, size_t n)
{
    int k;
    if (r->tls) return MacTLS_Read(r->tls, p, n);
    if (!r->tcp || r->fin_tcp) return 0;
    if (((OTTransport *)r->tcp)->state != kOTTransport_Connected &&
        ((OTTransport *)r->tcp)->state != kOTTransport_Closing) return 0;   /* pas encore (ou plus) relié */
    k = ot_transport_recv((OTTransport *)r->tcp, p, n);
    if (k < 0) { r->fin_tcp = 1; return 0; }        /* fin d'envoi du serveur (ou coupure) */
    return k;
}

static MacTLS_Error l_erreur(const Requete *r)
{
    if (r->tls) return MacTLS_GetError(r->tls);
    return r->nom_trouve ? kMacTLS_ErrConnect : kMacTLS_ErrDNS;   /* en clair : connexion, ou nom */
}

static void erreur(Requete *r, const char *u8)
{
    journal(u8);
    if (r->tcp) {
        r->err_tls = (int)kMacTLS_ErrConnect;
        journal_n("  en clair (http), code Open Transport :", (long)((OTTransport *)r->tcp)->lastError);
    }
    if (r->tls) {
        r->err_tls = (int)MacTLS_GetError(r->tls);
        journal_n("  code Certainly :", (long)MacTLS_GetError(r->tls));
        journal_n("  code Open Transport :", (long)MacTLS_GetOTError(r->tls));
        journal_n("  code BearSSL :", (long)MacTLS_GetBearSSLError(r->tls));
    }
    journal_detail_ecrire();              /* le détail de la connexion, pour comprendre */
    MacTLS_ForgetSession();               /* prochaine connexion : poignée de main complète */
    utf8_vers_mr(u8, strlen(u8), r->erreur, sizeof r->erreur);
    r->etat = REQ_ERREUR;
    fermer(r);
}

static void entier(char *dst, unsigned long v)
{
    char t[12]; int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    while (k) *dst++ = t[--k];
    *dst = 0;
}

/* « 192.168.1.20 » */
static void ip_texte(char *o, unsigned long a)
{
    int k;
    o[0] = 0;
    for (k = 3; k >= 0; k--) {
        entier(o + strlen(o), (a >> (8 * k)) & 255);
        if (k) strcat(o, ".");
    }
}

/* Échec avant le chiffrement (nom, connexion, TCP/IP) : ce Mac a-t-il encore
 * une adresse IP, et tourne-t-il sous Classic ? Classic n'a pas de réseau à
 * lui : il partage l'adresse de Mac OS X par une fausse carte Ethernet ; si
 * l'AirPort ou le câble est coupé pendant qu'il tourne, ce partage ne revient
 * pas toujours, et seul un redémarrage de Classic le rétablit (aucun
 * programme dans Classic ne le peut). Ailleurs (Mac OS 9, SheepShaver), chaque
 * demande ouvre une connexion neuve : la suivante passe dès que le réseau
 * revient (Apple, TN1145). */
static void erreur_reseau(Requete *r, const char *defaut, int injoignable)
{
    InetInterfaceInfo info;
    long g = 0;
    char m[80];
    OSStatus e = OTInetGetInterfaceInfo(&info, kDefaultInetInterface);   /* avant toute fermeture */
    int classic = Gestalt(gestaltMacOSCompatibilityBoxAttr, &g) == noErr &&
                  (g & (1L << gestaltMacOSCompatibilityBoxPresent));
    int ip = e == noErr && info.fAddress != 0;
    /* messages courts, l'action en tête : la ligne d'état de l'onglet Web
     * n'affiche qu'environ 110 caractères, nom du site compris */
    if (classic && injoignable)
        erreur(r, L("Pas de réseau. Sous Classic : si Safari marche, redémarrez Classic (Préf. Système > Classic).",
                    "No network. Under Classic: if Safari works, restart Classic (System Preferences > Classic)."));
    else if (!ip)
        erreur(r, L("Pas de réseau (aucune adresse IP). Dès son retour, la demande suivante passera.",
                    "No network (no IP address). Once it is back, the next request will go through."));
    else erreur(r, defaut);
    /* l'état du réseau au moment de l'échec, pour le journal */
    if (ip) {
        strcpy(m, "  adresse IP ");  ip_texte(m + strlen(m), (unsigned long)info.fAddress);
        strcat(m, ", passerelle ");  ip_texte(m + strlen(m), (unsigned long)info.fDefaultGatewayAddr);
        strcat(m, ", DNS ");         ip_texte(m + strlen(m), (unsigned long)info.fDNSAddr);
        journal(m);
    } else journal_n("  pas d'adresse IP (TCP/IP sans réseau ou déchargé), code", (long)e);
    journal(classic ? "  sous Classic" : "  hors Classic");
}

static void ajouter(Requete *r, const char *s, size_t n)
{
    if (r->recu_n + n + 1 > (r->max ? r->max : 64UL * 1024 * 1024)) {
        erreur(r, L("Réponse trop grande.", "Reply too large."));
        return;
    }
    if (r->recu_n + n + 1 > r->recu_cap) {
        size_t cap = r->recu_cap ? r->recu_cap * 2 : (r->prevu ? r->prevu + 16384 : 16384);
        char *q;
        while (cap < r->recu_n + n + 1) cap *= 2;
        q = (char *)cv_mem_realloc(r->recu, cap);
        if (!q) { erreur(r, L("Mémoire insuffisante pour la réponse.", "Not enough memory for the reply.")); return; }
        r->recu = q; r->recu_cap = cap;
    }
    memcpy(r->recu + r->recu_n, s, n);
    r->recu_n += n;
    r->recu[r->recu_n] = 0;
}

static int connecter(Requete *r, const char *hote);

int req_demarrer(Requete *r, const char *cle_api, char *corps_json, size_t n)
{
    char lg[12];
    req_liberer(r);
    journal_detail_effacer();
    r->json = corps_json;                 /* pas de copie : jusqu'à 130 Ko épargnés */
    r->json_n = n;
    entier(lg, (unsigned long)n);
    r->entete = (char *)malloc(sizeof PLUME_UA + 300 + strlen(cle_api));
    if (!r->entete) { erreur(r, L("Mémoire insuffisante.", "Not enough memory.")); return -1; }
    strcpy(r->entete, "POST " API_CHEMIN " HTTP/1.1\r\nHost: " API_HOTE "\r\n"
                      "User-Agent: " PLUME_UA "\r\nx-api-key: ");
    strcat(r->entete, cle_api);
    strcat(r->entete, "\r\nanthropic-version: " API_VERSION "\r\n"
                      "content-type: application/json\r\ncontent-length: ");
    strcat(r->entete, lg);
    strcat(r->entete, "\r\nConnection: close\r\n\r\n");
    r->entete_n = strlen(r->entete);
    journal_detail("Demande prête, octets :", (long)(r->entete_n + n));
    journal_detail("Pile libre (octets) :", (long)StackSpace());
    journal_detail("Mémoire libre (octets) :", (long)FreeMem());
    journal_memoire();
    return connecter(r, API_HOTE);
}

int req_demarrer_get(Requete *r, const char *hote, const char *chemin)
{
    return req_demarrer_http(r, hote, chemin, 0);
}

int req_demarrer_http(Requete *r, const char *hote, const char *chemin, int clair)
{
    req_liberer(r);
    r->clair = clair ? 1 : 0;
    r->entete = (char *)malloc(sizeof PLUME_UA + 120 + strlen(hote) + strlen(chemin));   /* 1.0d19 : la place du User-Agent comptée */
    if (!r->entete) { erreur(r, L("Mémoire insuffisante.", "Not enough memory.")); return -1; }
    strcpy(r->entete, "GET ");
    strcat(r->entete, chemin);
    strcat(r->entete, " HTTP/1.1\r\nHost: ");
    strcat(r->entete, hote);
    strcat(r->entete, "\r\nUser-Agent: " PLUME_UA "\r\n"
                      "Accept-Encoding: identity\r\nConnection: close\r\n\r\n");
    r->entete_n = strlen(r->entete);
    return connecter(r, hote);
}

static int connecter(Requete *r, const char *hote)
{
    r->etat = REQ_EN_COURS;
    r->debut = TickCount();
    r->t0 = journal_us();
    r->actif = 1;
    r->etape = L("Connexion au serveur…", "Connecting to the server…");
    if (r->clair) {
        r->tcp = ot_transport_create(hote, 80);
        if (!r->tcp) { erreur(r, L("Mémoire insuffisante pour la connexion.", "Not enough memory for the connection.")); return -1; }
    } else {
        r->tls = MacTLS_Create(hote, 443);
        if (r->tls && !req_tls13) MacTLS_ForceTLS12(r->tls);
        if (!r->tls) { erreur(r, L("Mémoire insuffisante pour la connexion.", "Not enough memory for the connection.")); return -1; }
    }
    if (l_etat(r) == kMacTLS_Error) {
        erreur_reseau(r, L("Connexion impossible : le réseau (TCP/IP) est-il actif ?", "Cannot connect: is the network (TCP/IP) active?"), 1);
        return -1;
    }
    return 0;
}

/* La réponse est-elle complète ? Si oui, extrait statut et corps. */
static int complete(Requete *r, int ferme)
{
    const char *st, *en, *co;
    size_t stn, enn, con;
    if (http_split_response(r->recu, r->recu_n, &st, &stn, &en, &enn, &co, &con) != 0)
        return 0;
    /* « HTTP/1.1 200 OK » */
    r->statut = 0;
    if (stn >= 12) r->statut = (st[9] - '0') * 100 + (st[10] - '0') * 10 + (st[11] - '0');
    if (http_headers_is_chunked(en, enn)) {
        int d;
        if (!ferme && (con < 5 || memcmp(co + con - 5, "0\r\n\r\n", 5) != 0)) return 0;
        d = http_decode_chunked(co, con, (char *)co, con);
        if (d < 0) return ferme ? -1 : 0;
        r->corps = (char *)co; r->corps_n = (size_t)d;
    } else {
        /* longueur annoncée ? */
        const char *p = en, *fin = en + enn;
        long annonce = -1;
        while (p < fin) {
            const char *eol = p;
            while (eol < fin && *eol != '\r' && *eol != '\n') eol++;
            if (eol - p > 15) {
                int k, ok = 1;
                static const char nom[] = "content-length:";
                for (k = 0; k < 15; k++) {
                    char c = p[k];
                    if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
                    if (c != nom[k]) { ok = 0; break; }
                }
                if (ok) {
                    const char *q = p + 15;
                    annonce = 0;
                    while (q < eol && *q == ' ') q++;
                    while (q < eol && *q >= '0' && *q <= '9') annonce = annonce * 10 + (*q++ - '0');
                }
            }
            p = eol;
            while (p < fin && (*p == '\r' || *p == '\n')) p++;
        }
        /* 1.0d20 : liaison fermée avant la longueur annoncée : réponse
         * incomplète, refusée (avant : acceptée telle quelle ; une image de
         * 2,5 Mo enregistrée avec 1,6 Mo, sans message) */
        if (annonce >= 0 && (long)con < annonce) {
            if (!ferme) return 0;
            journal_n("  corps reçu, octets :", (long)con);
            journal_n("  longueur annoncée (Content-Length) :", annonce);
            r->corps = (char *)co; r->corps_n = con;      /* 1.0d21 : gardé, marqué incomplet */
            r->corps[con] = 0;
            r->incomplet = 1; r->attendu = annonce;
            return -1;
        }
        if (annonce < 0 && !ferme) return 0;
        r->corps = (char *)co;
        r->corps_n = (annonce >= 0 && (long)con > annonce) ? (size_t)annonce : con;
    }
    r->corps[r->corps_n] = 0;
    return 1;
}

/* « HTTP 200 en 2840 ms : connexion 95, chiffrement 310, attente 2240, réception 195 ; 1234 octets envoyés, 5678 reçus » */
static void bilan(Requete *r)
{
    char m[220];
    unsigned long t = journal_us(), tcp, tls, env, prem;
    tcp = r->t_tcp ? r->t_tcp : t;
    tls = r->t_tls ? r->t_tls : tcp;
    env = r->t_envoi ? r->t_envoi : tls;
    prem = r->t_premier ? r->t_premier : t;
    strcpy(m, "HTTP ");
    entier(m + strlen(m), (unsigned long)r->statut);
    strcat(m, " en ");           entier(m + strlen(m), (t - r->t0) / 1000);
    strcat(m, " ms : connexion "); entier(m + strlen(m), (tcp - r->t0) / 1000);
    strcat(m, ", chiffrement ");  entier(m + strlen(m), (tls - tcp) / 1000);
    strcat(m, ", envoi ");        entier(m + strlen(m), (env - tls) / 1000);
    strcat(m, ", attente ");      entier(m + strlen(m), (prem - env) / 1000);
    strcat(m, ", réception ");    entier(m + strlen(m), (t - prem) / 1000);
    strcat(m, " ; octets envoyés "); entier(m + strlen(m), (unsigned long)(r->entete_n + r->json_n));
    strcat(m, ", reçus ");        entier(m + strlen(m), (unsigned long)r->recu_n);
    if (r->tls && MacTLS_Resumed(r->tls)) strcat(m, " ; session reprise");
    if (r->clair) strcat(m, " ; en clair (http)");
    journal(m);
}

/* Envoie le prochain morceau : en-têtes, puis corps */
static int envoyer_morceau(Requete *r)
{
    const char *src;
    size_t reste;
    int w;
    if (r->envoye < r->entete_n) { src = r->entete + r->envoye; reste = r->entete_n - r->envoye; }
    else { src = r->json + (r->envoye - r->entete_n); reste = r->entete_n + r->json_n - r->envoye; }
    w = l_ecrire(r, src, reste > MORCEAU ? MORCEAU : reste);
    if (w > 0) r->envoye += (size_t)w;
    return w;
}

EtatReq req_pomper(Requete *r)
{
    MacTLS_State s;
    char tampon[2048];
    int k, fin;
    size_t total = r->entete_n + r->json_n;

    r->actif = 0;
    if (r->etat != REQ_EN_COURS) return r->etat;
    if (l_etat(r) == kMacTLS_Connecting && TickCount() - r->debut > DELAI_CNX) {
        journal("Délai de connexion dépassé");     /* réseau coupé : inutile d'attendre 150 s */
        erreur_reseau(r, L("Le serveur ne répond pas : le réseau est-il actif ?",
                           "The server does not answer: is the network active?"), 1);
        return r->etat;
    }
    if (TickCount() - r->debut > DELAI_MAX) {
        erreur_reseau(r, L("Délai dépassé : pas de réponse du serveur.", "Timed out: no reply from the server."), 0);
        return r->etat;
    }
    s = l_pomper(r);
    {   /* chaque changement d'état est noté dans le détail */
        static int precedent = -1;
        if ((int)s != precedent) { journal_detail("État TLS :", (long)s); precedent = (int)s; }
    }

    /* connexion et chiffrement : courts, on ne cède pas la main */
    if (s == kMacTLS_Connecting) { r->etape = L("Connexion au serveur…", "Connecting to the server…"); r->actif = 1; return r->etat; }
    if (!r->t_tcp) r->t_tcp = journal_us();
    if (s == kMacTLS_Handshaking && r->tls) { r->etape = L("Chiffrement de la liaison…", "Securing the connection…"); r->actif = 1; return r->etat; }
    if (!r->t_tls) r->t_tls = journal_us();

    if (s == kMacTLS_Connected && r->envoye < total) {
        int w = envoyer_morceau(r);
        if (w < 0) { erreur(r, L("Échec de l'envoi de la requête.", "Could not send the request.")); return r->etat; }
        if (r->envoye >= total) { r->t_envoi = journal_us(); journal_detail("Demande envoyée.", -999999); }
        r->etape = L("Envoi…", "Sending…");
        r->actif = 1;
        return r->etat;
    }

    /* lecture de tout ce qui est disponible */
    while ((k = l_lire(r, tampon, sizeof tampon)) > 0) {
        if (!r->t_premier) r->t_premier = journal_us();
        r->debut = TickCount();           /* délai compté depuis la dernière réception */
        ajouter(r, tampon, (size_t)k);
        r->actif = 1;
        if (r->etat != REQ_EN_COURS) return r->etat;
    }
    if (r->envoye >= total) r->etape = r->recu_n ? L("Réception…", "Receiving…") : L("Attente de la réponse…", "Waiting for the reply…");

    if (r->fin_tcp) s = kMacTLS_Closed;
    fin = (s == kMacTLS_Closed || s == kMacTLS_Error);
    if (r->recu_n) {
        int c = complete(r, fin);
        if (c > 0) {
            journal_memoire();
            bilan(r);
            if (r->statut != 200) journal_detail_ecrire();
            fermer(r);
            r->etat = REQ_FINIE;
            return r->etat;
        }
        if (c < 0) { erreur(r, L("Réponse incomplète du serveur.", "Incomplete reply from the server.")); return r->etat; }
    }
    if (s == kMacTLS_Error) {
        switch (l_erreur(r)) {
        case kMacTLS_ErrDNS:         erreur_reseau(r, L("Serveur introuvable : le réseau (DNS) est-il actif ?", "Server not found: is the network (DNS) active?"), 1); break;
        case kMacTLS_ErrConnect:     erreur_reseau(r, L("Connexion refusée ou impossible.", "Connection refused or impossible."), 1); break;
        case kMacTLS_ErrOT:          erreur_reseau(r, L("Erreur réseau (Open Transport).", "Network error (Open Transport)."), 1); break;
        case kMacTLS_ErrHandshake:   erreur(r, L("Échec du chiffrement de la liaison (TLS).", "Secure connection (TLS) failed.")); break;
        case kMacTLS_ErrCertificate: erreur(r, L("Certificat du serveur non reconnu : vérifiez la date et l'heure du Mac.", "Server certificate not recognized: check the Mac's date and time.")); break;
        case kMacTLS_ErrMemory:      erreur(r, L("Mémoire insuffisante pour la connexion.", "Not enough memory for the connection.")); break;
        default:                     erreur_reseau(r, L("Erreur réseau.", "Network error."), 0);   /* coupure en cours de route */
        }
    } else if (s == kMacTLS_Closed) {
        erreur(r, L("Le serveur a fermé la connexion sans répondre.", "The server closed the connection without replying."));
    }
    return r->etat;
}

int req_entete(const Requete *r, const char *nom, char *out, size_t cap)
{
    const char *st, *en, *co, *p, *fin;
    size_t stn, enn, con, l = strlen(nom);
    if (!r->recu || !cap || http_split_response(r->recu, r->recu_n, &st, &stn, &en, &enn, &co, &con) != 0) return -1;
    for (p = en, fin = en + enn; p < fin; ) {
        const char *eol = p;
        size_t k;
        while (eol < fin && *eol != '\r' && *eol != '\n') eol++;
        for (k = 0; k < l && p + k < eol; k++) {
            char c = p[k];
            if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (c != nom[k]) break;
        }
        if (k == l && p + l < eol && p[l] == ':') {
            const char *v = p + l + 1, *w = eol;
            while (v < w && (*v == ' ' || *v == '\t')) v++;
            while (w > v && (w[-1] == ' ' || w[-1] == '\t')) w--;
            if ((size_t)(w - v) >= cap) return -1;          /* trop long : refusé plutôt que coupé */
            memcpy(out, v, (size_t)(w - v));
            out[w - v] = 0;
            return 0;
        }
        p = eol;
        while (p < fin && (*p == '\r' || *p == '\n')) p++;
    }
    return -1;
}

void req_liberer(Requete *r)
{
    fermer(r);
    free(r->entete);
    free(r->json);
    cv_mem_free(r->recu);
    memset(r, 0, sizeof *r);
}
