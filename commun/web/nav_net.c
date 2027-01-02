/* nav_net.c - voir nav_net.h. TLS : Certainly (BearSSL) ; http : sa couche Open Transport
 * seule ; dans ShapeShiftShaver : l'ordinateur hôte, à la place des deux. */
#include <Events.h>
#include <string.h>
#include <stdlib.h>
#include "nav_net.h"
#include "cv_core.h"
#include "certainly.h"
#include "ot_transport.h"
#include "reseau.h"
#include "../../plume/src/texte.h"       /* L(français, anglais) */
#include "../../plume/src/journal.h"

#ifdef NAV_TEMOIN
void nav_temoin(const NavReq *r);
#endif

#define LIAISONS 4
#define DELAI_LIAISON (30L * 60)         /* nom et connexion */
#define DELAI_VIE     (60L * 60)         /* silence du serveur */
#define DELAI_GARDE   (20L * 60)         /* une liaison inactive est fermée après 20 s */
#define CHEZ_HOTE     6                  /* demandes à la fois : il en accepte huit, Plume a peut-être les siennes */

typedef struct {
    MacTLS_Context *tls; OTTransport *tcp;
    char hote[200]; unsigned short port; char clair;
    NavReq *r;                           /* demande servie, NULL : libre et gardée ouverte */
    int servies, nom_ok, fin;
    unsigned long depuis;
} Liaison;

static Liaison li[LIAISONS];
static NavReq *file[64]; static int nfile = 0;     /* demandes en attente ou en cours */
unsigned long nav_tx = 0, nav_rx = 0;
static void entier(char *o, unsigned long v);

/* --- Liaison : TLS ou TCP en clair, mêmes gestes --------------------------------- */

static void l_fermer(Liaison *l)
{
    if (l->tls) MacTLS_Close(l->tls);
    if (l->tcp) { ot_transport_close(l->tcp); ot_transport_destroy(l->tcp); }
    memset(l, 0, sizeof *l);
}
static int l_ouverte(const Liaison *l) { return l->tls || l->tcp; }

static int l_ouvrir(Liaison *l, const NavAdresse *a)
{
    memset(l, 0, sizeof *l);
    strcpy(l->hote, a->hote); l->port = a->port; l->clair = a->schema == SCH_HTTP;
    l->depuis = TickCount();
    if (l->clair) l->tcp = ot_transport_create(a->hote, a->port);
    else { l->tls = MacTLS_Create(a->hote, a->port); if (l->tls) MacTLS_ForceTLS12(l->tls); }
    return l_ouverte(l) ? 0 : -1;
}

static MacTLS_State l_pomper(Liaison *l)
{
    if (l->tls) return MacTLS_Pump(l->tls);
    {
        OTTransportState s = ot_transport_pump(l->tcp);
        if (s == kOTTransport_Connecting || s == kOTTransport_Connected) l->nom_ok = 1;
        if (l->fin || s == kOTTransport_Closing || s == kOTTransport_Closed) return kMacTLS_Closed;
        if (s == kOTTransport_Error) return l->servies || (l->r && l->r->recu_n) ? kMacTLS_Closed : kMacTLS_Error;
        return s == kOTTransport_Connected ? kMacTLS_Connected : kMacTLS_Connecting;
    }
}
static int l_ecrire(Liaison *l, const void *p, size_t n) { return l->tls ? MacTLS_Write(l->tls, p, n) : ot_transport_send(l->tcp, p, n); }
static int l_lire(Liaison *l, void *p, size_t n)
{
    int k;
    if (l->tls) return MacTLS_Read(l->tls, p, n);
    if (l->fin || (l->tcp->state != kOTTransport_Connected && l->tcp->state != kOTTransport_Closing)) return 0;
    k = ot_transport_recv(l->tcp, p, n);
    if (k < 0) { l->fin = 1; return 0; }
    return k;
}

/* --- Demandes ------------------------------------------------------------------------ */

static void sortir(NavReq *r)
{
    int k;
    for (k = 0; k < nfile; k++) if (file[k] == r) { nfile--; memmove(&file[k], &file[k + 1], (size_t)(nfile - k) * sizeof file[0]); break; }
}

/* Fin d'une demande ; garder : la liaison peut resservir */
static void finir(NavReq *r, int etat, int garder)
{
    if (r->hote > 0) reseau_hote_fermer(r->hote);
    r->hote = 0;
    if (r->liaison >= 0) {
        Liaison *l = &li[r->liaison];
        l->r = NULL; l->servies++; l->depuis = TickCount();
        if (!garder) l_fermer(l);
        r->liaison = -1;
    }
    r->etat = etat; r->etape = NE_RIEN;
    sortir(r);
}

static void erreur(NavReq *r, const char *u8)
{
    strncpy(r->erreur, u8, sizeof r->erreur - 1);
    if (r->muet) { finir(r, NR_ERREUR, 0); return; }
    journal(r->url); journal(u8);
    if (r->liaison >= 0 && li[r->liaison].tls) {
        journal_n("  code Certainly :", (long)MacTLS_GetError(li[r->liaison].tls));
        journal_n("  code Open Transport :", (long)MacTLS_GetOTError(li[r->liaison].tls));
        journal_n("  code BearSSL :", (long)MacTLS_GetBearSSLError(li[r->liaison].tls));
        MacTLS_ForgetSession();
    } else if (r->liaison >= 0 && li[r->liaison].tcp) journal_n("  code Open Transport :", (long)li[r->liaison].tcp->lastError);
    journal_detail_ecrire();
    finir(r, NR_ERREUR, 0);
}

/* Échec avant toute réponse : ce Mac a-t-il encore une adresse ? est-il sous Classic ? */
static void erreur_reseau(NavReq *r, const char *defaut)
{
    static unsigned long quand;
    EtatReseau e;
    if (r->direct) { erreur(r, L("Firefox ne répond pas. Est-il ouvert sur l'ordinateur hôte, avec son extension Plume ?", "Firefox does not answer. Is it open on the host computer, with its Plume extension?")); return; }
    reseau_etat(&e, !quand || TickCount() - quand > 600);        /* au journal : une fois toutes les 10 s au plus */
    quand = TickCount();
    if (!e.ip) erreur(r, e.classic ? L("Pas de réseau. Sous Classic : si Safari marche, redémarrez Classic.", "No network. Under Classic: if Safari works, restart Classic.")
                                   : L("Pas de réseau (aucune adresse IP).", "No network (no IP address)."));
    else erreur(r, defaut);
}

static void echec(NavReq *r, Liaison *l)
{
    MacTLS_Error e = l->tls ? MacTLS_GetError(l->tls) : l->nom_ok ? kMacTLS_ErrConnect : kMacTLS_ErrDNS;
    const char *c = l->tls ? reseau_certificat(MacTLS_GetBearSSLError(l->tls)) : NULL;
    if (c || e == kMacTLS_ErrCertificate) r->certif = 1;
    if (c) { erreur(r, c); return; }
    if (l->tls && MacTLS_GetOTError(l->tls) == kOTBadNameErr) e = kMacTLS_ErrDNS;       /* nom inconnu : Certainly le dit « connexion » */
    switch (e) {
    case kMacTLS_ErrDNS: erreur_reseau(r, L("Site introuvable : vérifiez l'adresse.", "Site not found: check the address.")); break;
    case kMacTLS_ErrHandshake: erreur(r, L("Ce site refuse notre chiffrement (TLS 1.2).", "This site refuses our encryption (TLS 1.2).")); break;
    case kMacTLS_ErrCertificate: erreur(r, reseau_certificat(62)); break;
    case kMacTLS_ErrMemory: erreur(r, L("Mémoire insuffisante pour la connexion.", "Not enough memory for the connection.")); break;
    default: erreur_reseau(r, L("Connexion impossible.", "Cannot connect."));
    }
}

static void entier(char *o, unsigned long v) { char t[12]; int k = 0; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) *o++ = t[--k]; *o = 0; }

/* D'où vient la demande : Referer dans le même site seulement. Un autre site n'a pas à savoir ce
 * qu'on lisait ou cherchait, et certains le refusent : www.esa.int demande « no-referrer », et les
 * images de media.esa.int répondent 403 à qui le leur dit (b4). Un formulaire posté dit son site. */
static void provenance(const NavReq *r, char *t)
{
    static NavAdresse o;
    char s[240];
    int meme;
    if (!r->origine[0] || nav_adresse(r->origine, &o) || o.schema == SCH_PLUME) return;
    meme = o.schema == r->a.schema && o.port == r->a.port && !strcmp(o.hote, r->a.hote);
    if (meme) { strcat(t, "Referer: "); strcat(t, r->origine); strcat(t, "\r\n"); }
    if (!r->corps) return;
    strcpy(s, o.schema == SCH_HTTP ? "http://" : "https://"); strcat(s, o.hote);
    if (o.port != (o.schema == SCH_HTTP ? 80 : 443)) { strcat(s, ":"); entier(s + strlen(s), o.port); }
    strcat(t, "Origin: "); strcat(t, s); strcat(t, "\r\n");
    if (!meme) { strcat(t, "Referer: "); strcat(t, s); strcat(t, "/\r\n"); }
}

void nav_net_demander(NavReq *r)
{
    size_t n;
    char *t;
    r->etat = NR_ERREUR; r->liaison = -1; r->annonce = -1; r->premiere = 1; r->reste = -1;
    if (nav_adresse(r->url, &r->a) || r->a.schema == SCH_PLUME) { strcpy(r->erreur, L("Adresse illisible.", "Unreadable address.")); return; }
    if (nfile == 64) { strcpy(r->erreur, L("Trop de demandes.", "Too many requests.")); return; }
    n = strlen(r->a.chemin) + strlen(r->a.hote) + strlen(r->origine) + sizeof NAV_UA + 5200;
    t = r->tete = (char *)malloc(n);
    if (!t) { strcpy(r->erreur, L("Mémoire insuffisante.", "Not enough memory.")); return; }
    strcpy(t, r->corps ? "POST " : "GET ");
    strcat(t, r->a.chemin); strcat(t, " HTTP/1.1\r\nHost: "); strcat(t, r->a.hote);
    if (r->a.port != (r->a.schema == SCH_HTTP ? 80 : 443)) { strcat(t, ":"); entier(t + strlen(t), r->a.port); }
    strcat(t, "\r\nUser-Agent: " NAV_UA "\r\nAccept: ");
    strcat(t, r->accepte ? r->accepte : "*/*");
    strcat(t, L("\r\nAccept-Language: fr,en;q=0.8", "\r\nAccept-Language: en,fr;q=0.8"));
    strcat(t, "\r\nAccept-Encoding: gzip\r\nConnection: keep-alive\r\n");
    provenance(r, t);
    {
        char *c = t + strlen(t);
        strcpy(c, "Cookie: ");
        nav_cookies(&r->a, c + 8, 4000);
        if (c[8]) strcat(c, "\r\n"); else *c = 0;
    }
    if (r->corps) { strcat(t, "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: "); entier(t + strlen(t), (unsigned long)r->corps_n); strcat(t, "\r\n"); }
    strcat(t, "\r\n");
    r->tete_n = strlen(t);
    r->etat = NR_ATTENTE; r->depuis = TickCount();
    if (r->noter) journal_detail_effacer();                /* une nouvelle page : le détail repart de zéro */
    file[nfile++] = r;
}

void nav_net_oublier(NavReq *r)
{
    if (r->etat == NR_EN_COURS || r->etat == NR_ATTENTE) finir(r, NR_LIBRE, 0);
    free(r->tete); free(r->corps); cv_mem_free(r->recu);
    memset(r, 0, sizeof *r);
    r->liaison = -1;
}

void nav_net_fermer(void)
{
    int k;
    while (nfile) finir(file[0], NR_LIBRE, 0);
    for (k = 0; k < LIAISONS; k++) if (l_ouverte(&li[k])) l_fermer(&li[k]);
}

/* Une liaison pour r : gardée ouverte vers le même site, sinon neuve ; 0 si elle doit attendre */
static int placer(NavReq *r)
{
    int k, libre = -1, meme = 0;
    unsigned long vieux = 0;
    for (k = 0; k < LIAISONS; k++) {
        Liaison *l = &li[k];
        if (!l_ouverte(l)) { if (libre < 0) libre = k; continue; }
        if (!strcmp(l->hote, r->a.hote) && l->port == r->a.port && l->clair == (r->a.schema == SCH_HTTP)) {
            if (!l->r) { l->r = r; r->liaison = k; break; }
            meme++;
        }
    }
    if (r->liaison < 0) {
        if (r->direct && reseau_direct()) { erreur(r, L("Open Transport n'a pas pu démarrer.", "Open Transport could not start.")); return 1; }
        if (meme >= 2 + r->direct) return 0;                          /* deux liaisons au plus vers un même site */
        if (libre < 0) {                                  /* on ferme la plus ancienne des inactives */
            for (k = 0; k < LIAISONS; k++) if (!li[k].r && (libre < 0 || TickCount() - li[k].depuis > vieux)) { libre = k; vieux = TickCount() - li[k].depuis; }
            if (libre < 0) return 0;
            l_fermer(&li[libre]);
        }
        if (l_ouvrir(&li[libre], &r->a)) { r->liaison = libre; erreur_reseau(r, L("Mémoire insuffisante pour la connexion.", "Not enough memory for the connection.")); return 1; }
        li[libre].r = r; r->liaison = libre;
    }
    r->etat = NR_EN_COURS; r->etape = NE_NOM; r->envoye = 0; r->depuis = TickCount();
    r->gardee = li[r->liaison].servies > 0;
    r->t0 = journal_us(); r->t_lie = r->t_chiffre = r->t_premier = 0; r->octets = 0;
    return 1;
}

/* --- Réponse ---------------------------------------------------------------------------- */

/* Fait la place pour n octets de plus ; -1 : non, et c'est dit */
static int reserver(NavReq *r, size_t n)
{
    if (r->recu_n + n > (r->max ? r->max : 32UL * 1024 * 1024)) { erreur(r, L("Page ou fichier trop grand.", "Page or file too large.")); return -1; }
    if (r->recu_n + n + 1 > r->recu_cap) {
        size_t cap = r->recu_cap ? r->recu_cap * 2 : r->annonce > 0 ? (size_t)r->annonce + 1 : 24576;
        char *q;
        while (cap < r->recu_n + n + 1) cap *= 2;
        q = (char *)cv_mem_realloc(r->recu, cap);
        if (!q) { erreur(r, L("Mémoire insuffisante pour la réponse.", "Not enough memory for the reply.")); return -1; }
        r->recu = q; r->recu_cap = cap;
    }
    return 0;
}

static int corps(NavReq *r, const char *s, size_t n)
{
    if (reserver(r, n)) return -1;
    memcpy(r->recu + r->recu_n, s, n);
    r->recu_n += n;
    r->recu[r->recu_n] = 0;
    return 0;
}

static int valeur(const char *ligne, const char *nom, const char **v)
{
    int l = (int)strlen(nom);
    if ((int)strlen(ligne) <= l || !nav_egal(ligne, l, nom) || ligne[l] != ':') return 0;
    *v = ligne + l + 1;
    while (**v == ' ' || **v == '\t') (*v)++;
    return 1;
}
static void copie(char *o, size_t cap, const char *s, size_t n) { if (n >= cap) n = cap - 1; memcpy(o, s, n); o[n] = 0; }

static void en_tete(NavReq *r, const char *s)
{
    const char *v, *p;
    if (r->premiere) {                                    /* « HTTP/1.1 200 OK » */
        p = strchr(s, ' ');
        r->statut = p && p[1] > '0' && p[1] <= '9' ? atoi(p + 1) : 0;       /* « HTTP/1.1 -5 » : un serveur peut dire n'importe quoi */
        if (r->statut > 999) r->statut = 0;
        r->garder = !strncmp(s, "HTTP/1.1", 8);
        r->premiere = 0;
        return;
    }
    if (valeur(s, "content-length", &v)) r->annonce = atol(v);
    else if (valeur(s, "transfer-encoding", &v)) { for (p = v; *p; p++) if (nav_egal(p, strlen(p) < 7 ? (int)strlen(p) : 7, "chunked")) r->morceaux = 1; }
    else if (valeur(s, "content-encoding", &v)) r->gzip = nav_egal(v, strlen(v) < 4 ? (int)strlen(v) : 4, "gzip") || nav_egal(v, strlen(v) < 6 ? (int)strlen(v) : 6, "x-gzip");
    else if (valeur(s, "connection", &v)) { if (nav_egal(v, strlen(v) < 5 ? (int)strlen(v) : 5, "close")) r->garder = 0; else if (nav_egal(v, strlen(v) < 10 ? (int)strlen(v) : 10, "keep-alive")) r->garder = 1; }
    else if (valeur(s, "location", &v) || valeur(s, "content-location", &v)) copie(r->lieu, sizeof r->lieu, v, strlen(v));
    else if (valeur(s, "etag", &v)) r->version = strtoul(v, NULL, 10);
    else if (valeur(s, "x-onglet", &v)) r->onglet = strtol(v, NULL, 10);
    else if (valeur(s, "set-cookie", &v)) nav_cookie_recu(&r->a, v);
    else if (valeur(s, "content-type", &v)) {
        size_t n = strcspn(v, "; ");
        copie(r->type, sizeof r->type, v, n);
        for (n = 0; r->type[n]; n++) if (r->type[n] >= 'A' && r->type[n] <= 'Z') r->type[n] = (char)(r->type[n] + 32);
        for (p = v; *p; p++) if (nav_egal(p, strlen(p) < 8 ? (int)strlen(p) : 8, "charset=")) { p += 8; if (*p == '"') p++; copie(r->jeu, sizeof r->jeu, p, strcspn(p, "\"; ")); break; }
    } else if (valeur(s, "content-disposition", &v)) {
        for (p = v; *p; p++) if (nav_egal(p, strlen(p) < 9 ? (int)strlen(p) : 9, "filename=")) { p += 9; if (*p == '"') p++; copie(r->nom, sizeof r->nom, p, strcspn(p, "\";")); break; }
    }
}

/* Octets reçus ; renvoie 1 si la réponse est complète, -1 si la demande a échoué */
static int recevoir(NavReq *r, const char *s, size_t n)
{
    while (n) {
        if (!r->dans_corps || (r->morceaux && r->reste < 0)) {      /* lecture d'une ligne */
            char c = *s++;
            n--;
            if (c != '\n') { if (r->ligne_n < (int)sizeof r->ligne - 1) r->ligne[r->ligne_n++] = c; continue; }
            while (r->ligne_n && (r->ligne[r->ligne_n - 1] == '\r' || r->ligne[r->ligne_n - 1] == ' ')) r->ligne_n--;
            r->ligne[r->ligne_n] = 0;
            if (r->dans_corps) {                                    /* taille du morceau suivant, en hexadécimal */
                if (r->fin_vue) { if (!r->ligne_n) return 1; r->ligne_n = 0; continue; }   /* après le morceau vide */
                if (!r->ligne_n) continue;                          /* fin de ligne du morceau précédent */
                r->reste = strtol(r->ligne, NULL, 16);
                r->ligne_n = 0;
                if (r->reste < 0 || r->reste > 100000000L) { erreur(r, L("Réponse illisible.", "Unreadable reply.")); return -1; }
                if (r->reste == 0) { r->fin_vue = 1; r->reste = -1; }
                continue;
            }
            if (r->ligne_n) { en_tete(r, r->ligne); r->ligne_n = 0; continue; }
            if (r->premiere) continue;                              /* ligne vide avant la réponse */
            if (r->statut >= 100 && r->statut < 200) { r->premiere = 1; continue; }        /* « 100 Continue » */
            r->dans_corps = 1;
            if (r->statut == 204 || r->statut == 304 || (!r->morceaux && r->annonce == 0)) return 1;
            continue;
        }
        {
            size_t k = n;
            if (r->morceaux) { if ((long)k > r->reste) k = (size_t)r->reste; }
            else if (r->annonce >= 0 && r->recu_n + k > (size_t)r->annonce) k = (size_t)r->annonce - r->recu_n;
            if (k && corps(r, s, k)) return -1;
            s += k; n -= k;
            if (r->morceaux) { r->reste -= (long)k; if (!r->reste) r->reste = -1; }
            else if (r->annonce >= 0 && r->recu_n >= (size_t)r->annonce) return 1;
        }
    }
    return 0;
}

/* « HTTP 200 en 840 ms : liaison 95, chiffrement 310, attente 240, reception 195 ; 45120 octets, gzip ; www.esa.int » */
static void mesures(const NavReq *r)
{
    static const char *const N[] = { " ms : liaison ", ", chiffrement ", ", attente ", ", réception " };
    char m[420];
    unsigned long t[6];
    int k;
    t[5] = journal_us(); t[0] = r->t0;
    t[1] = r->t_lie ? r->t_lie : t[0]; t[2] = r->t_chiffre ? r->t_chiffre : t[1];
    t[3] = r->t_premier ? r->t_premier : t[5]; t[4] = t[5];
    strcpy(m, "HTTP "); entier(m + strlen(m), (unsigned long)r->statut);
    strcat(m, " en "); entier(m + strlen(m), (t[4] - t[0]) / 1000);
    if (r->hote) { strcat(m, " ms par l'hôte"); t[2] = t[0]; }      /* la liaison et le chiffrement sont son affaire : dans l'attente */
    for (k = r->hote ? 2 : 0; k < 4; k++) { strcat(m, N[k]); entier(m + strlen(m), (t[k + 1] - t[k]) / 1000); }
    strcat(m, " ; "); entier(m + strlen(m), (unsigned long)r->octets); strcat(m, " octets");
    if (r->gzip) strcat(m, ", gzip");
    if (r->gardee) strcat(m, ", liaison gardée");
    strcat(m, " ; "); strcat(m, r->a.hote);
    journal(m);
}

static void complete(NavReq *r, int garder)
{
    if (r->gzip && r->recu_n) {
        char *o; size_t n;
        if (nav_gunzip((unsigned char *)r->recu, r->recu_n, r->max ? r->max * 3 : 48UL * 1024 * 1024, &o, &n)) {
            erreur(r, L("Page compressée illisible ou trop grande.", "Compressed page unreadable or too large.")); return;
        }
        cv_mem_free(r->recu);
        r->recu = o; r->recu_n = n; r->recu_cap = n + 1;
    }
    if (!r->recu && corps(r, "", 0)) return;
    if (r->noter) mesures(r);
#ifdef NAV_TEMOIN
    nav_temoin(r);                                        /* essais : garde les réponses (tests/page_test.c) */
#endif
    finir(r, NR_FINIE, garder);
}

/* --- L'hôte ------------------------------------------------------------------------------ */

static int hote_partir(NavReq *r)                         /* 0 : elle doit attendre */
{
    int k, n = 0;
    long no;
    for (k = 0; k < nfile; k++) if (file[k]->hote) n++;
    if (n >= CHEZ_HOTE) return 0;
    no = reseau_hote_demander(r->a.schema == SCH_HTTP, r->a.hote, r->a.port, r->tete, r->corps, r->corps_n);
    if (no == HW_E_PLEIN) return 0;
    if (no <= 0) { erreur(r, reseau_hote_erreur(0, no)); return 1; }
    r->hote = no;
    r->etat = NR_EN_COURS; r->etape = NE_LIAISON; r->depuis = TickCount();
    r->t0 = journal_us(); r->t_lie = r->t_chiffre = r->t_premier = 0; r->octets = 0;
    nav_tx += (unsigned long)(r->tete_n + r->corps_n);
    return 1;
}

/* Un pas : l'état, puis tout ce qui est prêt. Rien n'est calculé ici : quand rien n'est
 * prêt, 0, et la boucle d'événements se repose jusqu'au prochain tick. */
static int hote_avancer(NavReq *r)
{
    static const int E[] = { NE_LIAISON, NE_LIAISON, NE_ENVOI, NE_ATTEND, NE_RECOIT };
    long f[4], e = reseau_hote_etat(r->hote, f), k;
    unsigned long t0 = TickCount();
    int bouge = 0;
    if (f[3] >= HW_LIAISON && f[3] <= HW_RECEPTION) r->etape = E[f[3]];
    if (f[3] >= HW_ENVOI && !r->t_chiffre) r->t_lie = r->t_chiffre = journal_us();
    if (f[0] && r->premiere) {                            /* les entêtes : lus comme ceux d'un serveur */
        char *t = reseau_hote_tete(r->hote, f[0]);
        if (!t) { erreur(r, L("Mémoire insuffisante.", "Not enough memory.")); return 1; }
        k = (long)strlen(t);
        nav_rx += (unsigned long)k; r->octets += k; r->depuis = t0; r->t_premier = journal_us(); bouge = 1;
        k = recevoir(r, t, (size_t)k);
        free(t);
        if (k < 0) return 1;
        if (k > 0) { complete(r, 0); return 1; }          /* 204, 304, longueur nulle */
    }
    while (r->dans_corps && f[1] > 0) {                   /* droit à leur place, sans copie en route */
        k = f[1] > 65536L ? 65536L : f[1];
        if (reserver(r, (size_t)k)) return 1;
        k = reseau_hote_lire(r->hote, r->recu + r->recu_n, k);
        if (k <= 0) { f[1] = 0; break; }
        r->recu_n += (size_t)k; r->recu[r->recu_n] = 0;
        f[1] -= k; nav_rx += (unsigned long)k; r->octets += k; r->depuis = t0; bouge = 1;
        if (TickCount() != t0) break;                     /* la main aux événements tous les 1/60 s */
    }
    if (f[1] > 0) return 1;
    if (e > 0) { complete(r, 0); return 1; }
    if (e < 0) {
        const char *m = reseau_hote_erreur(r->hote, e);
        r->certif = e == HW_E_CERTIFICAT;
        if (r->dans_corps && r->recu_n && !r->gzip) { r->incomplet = 1; complete(r, 0); } else erreur(r, m);
        return 1;
    }
    if (TickCount() - r->depuis > DELAI_VIE) { erreur(r, L("Le site ne répond plus.", "The site stopped answering.")); return 1; }
    return bouge;
}

static int avancer(NavReq *r)
{
    Liaison *l = &li[r->liaison];
    MacTLS_State s = l_pomper(l);
    char t[4096];
    int k, bouge = 0;
    if (s == kMacTLS_Connecting) {
        r->etape = NE_LIAISON;
        if (TickCount() - r->depuis > DELAI_LIAISON) { erreur_reseau(r, L("Le site ne répond pas.", "The site does not answer.")); return 1; }
        return 0;
    }
    if (!r->t_lie) r->t_lie = journal_us();
    if (s == kMacTLS_Handshaking && l->tls) {
        r->etape = NE_CHIFFRE;
        if (TickCount() - r->depuis > DELAI_VIE) { erreur(r, L("Le chiffrement n'aboutit pas.", "Encryption does not complete.")); return 1; }
        return 1;                                         /* du calcul : on ne cède pas la main */
    }
    if (!r->t_chiffre) r->t_chiffre = journal_us();
    if (s == kMacTLS_Connected && r->envoye < r->tete_n + r->corps_n) {
        const char *p = r->envoye < r->tete_n ? r->tete + r->envoye : r->corps + (r->envoye - r->tete_n);
        size_t n = r->envoye < r->tete_n ? r->tete_n - r->envoye : r->tete_n + r->corps_n - r->envoye;
        k = l_ecrire(l, p, n > 1024 ? 1024 : n);
        r->etape = NE_ENVOI;
        if (k > 0) { r->envoye += (size_t)k; if (!r->muet) nav_tx += (unsigned long)k; r->depuis = TickCount(); }
        else if (k < 0) s = kMacTLS_Closed;
        if (k >= 0) return k > 0;
    }
    while ((k = l_lire(l, t, sizeof t)) > 0) {
        int f;
        if (!r->muet) nav_rx += (unsigned long)k;
        r->depuis = TickCount(); r->etape = NE_RECOIT; bouge = 1;
        if (!r->t_premier) r->t_premier = journal_us();
        r->octets += k;
        f = recevoir(r, t, (size_t)k);
        if (f < 0) return 1;
        if (f > 0) { complete(r, r->garder && s == kMacTLS_Connected); return 1; }
        if (TickCount() != r->depuis) break;              /* la main aux événements tous les 1/60 s */
    }
    if (r->envoye >= r->tete_n + r->corps_n && !r->dans_corps) r->etape = NE_ATTEND;
    if (bouge) return 1;
    if (s == kMacTLS_Closed || s == kMacTLS_Error) {
        if (r->dans_corps && !r->morceaux && r->annonce < 0) { complete(r, 0); return 1; }       /* fin sans longueur annoncée */
        if (r->premiere && l->servies && !r->corps && r->essais < 2) {
            /* liaison gardée ouverte que le serveur venait de fermer : on recommence sur une neuve */
            r->essais++; l->r = NULL; l_fermer(l); r->liaison = -1; r->etat = NR_ATTENTE; r->ligne_n = 0;
            return 1;
        }
        if (r->dans_corps && r->recu_n && !r->gzip) { r->incomplet = 1; complete(r, 0); return 1; }
        if (s == kMacTLS_Error && r->premiere) echec(r, l);
        else erreur(r, L("Le site a coupé la connexion.", "The site closed the connection."));
        return 1;
    }
    if (TickCount() - r->depuis > DELAI_VIE) { erreur(r, L("Le site ne répond plus.", "The site stopped answering.")); return 1; }
    return 0;
}

int nav_net_pomper(void)
{
    int k, bouge = 0;
    for (k = 0; k < nfile; k++) {
        NavReq *r = file[k];
        int avant = nfile;
        if (r->etat == NR_ATTENTE) bouge |= reseau_par_hote() && !r->direct ? hote_partir(r) : placer(r);
        if (r->etat == NR_EN_COURS) bouge |= r->hote ? hote_avancer(r) : avancer(r);
        if (nfile < avant) k--;                           /* finie : la suivante a pris sa place */
    }
    for (k = 0; k < LIAISONS; k++)                        /* liaisons inactives */
        if (l_ouverte(&li[k]) && !li[k].r) {
            MacTLS_State s = l_pomper(&li[k]);
            if (s == kMacTLS_Closed || s == kMacTLS_Error || TickCount() - li[k].depuis > DELAI_GARDE) l_fermer(&li[k]);
        }
    return bouge;
}
