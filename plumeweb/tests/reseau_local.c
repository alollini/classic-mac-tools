/* reseau_local.c - remplace nav_net.c et reseau.c dans un émulateur sans réseau : les
 * réponses sont des fichiers du dossier « reseau », à côté de l'application
 * (écrits par tests/page_test.c, un par adresse, nommés par leur empreinte).
 * Compilé avec -DESSAI=ON. */
#include <Events.h>
#include <Files.h>
#include <Processes.h>
#include <string.h>
#include <stdlib.h>
#include "reseau.h"
#include "nav_net.h"
#include "cv_core.h"
#include "../../plume/src/texte.h"

unsigned long nav_tx = 0, nav_rx = 0;
static NavReq *file[64]; static int nf;
static short vol; static long dossier;

long reseau_ouvrir(void)
{
    ProcessSerialNumber psn = { 0, kCurrentProcess }; ProcessInfoRec i; FSSpec a, fs; CInfoPBRec pb;
    memset(&a, 0, sizeof a); memset(&i, 0, sizeof i); i.processInfoLength = sizeof i; i.processAppSpec = &a;
    if (GetProcessInformation(&psn, &i)) return -1;
    vol = a.vRefNum;
    if (FSMakeFSSpec(a.vRefNum, a.parID, (ConstStr255Param)"\preseau", &fs)) return -1;
    memset(&pb, 0, sizeof pb); pb.dirInfo.ioNamePtr = fs.name; pb.dirInfo.ioVRefNum = fs.vRefNum; pb.dirInfo.ioDrDirID = fs.parID;
    if (PBGetCatInfoSync(&pb)) return -1;
    dossier = pb.dirInfo.ioDrDirID;
    return 0;
}

void nav_net_demander(NavReq *r)
{
    r->etat = NR_ERREUR; r->liaison = -1; r->annonce = -1;
    if (nav_adresse(r->url, &r->a)) { strcpy(r->erreur, L("Adresse illisible.", "Unreadable address.")); return; }
    r->etat = NR_EN_COURS; r->etape = NE_LIAISON; r->depuis = TickCount(); r->essais = 0;
    file[nf++] = r;
}
static void sortir(NavReq *r) { int k; for (k = 0; k < nf; k++) if (file[k] == r) { nf--; memmove(&file[k], &file[k + 1], (size_t)(nf - k) * sizeof file[0]); return; } }
void nav_net_oublier(NavReq *r) { sortir(r); free(r->corps); cv_mem_free(r->recu); memset(r, 0, sizeof *r); r->liaison = -1; }
void nav_net_fermer(void) { }
void reseau_fermer(void) { }

static void ligne(const char **p, char *o, size_t cap) { size_t n = strcspn(*p, "\r"), k = n < cap ? n : cap - 1; memcpy(o, *p, k); o[k] = 0; *p += n + 1; }

static void lire(NavReq *r)
{
    char u[NAV_URL * 2 + 300], st[12], *b; const char *p; unsigned char nom[10]; unsigned long h; int k; FSSpec fs; short ref; long n;
    strcpy(u, r->url); u[strcspn(u, "#")] = 0;
    if (r->corps && strlen(r->corps) < 290) { strcat(u, "?"); strcat(u, r->corps); }
    h = nav_empreinte(u, strlen(u)); nom[0] = 8;
    for (k = 8; k; k--, h >>= 4) nom[k] = (unsigned char)"0123456789abcdef"[h & 15];
    r->etat = NR_ERREUR; sortir(r);
    if (FSMakeFSSpec(vol, dossier, nom, &fs) || FSpOpenDF(&fs, fsRdPerm, &ref)) { strcpy(r->erreur, L("Site introuvable : vérifiez l'adresse.", "Site not found: check the address.")); return; }
    GetEOF(ref, &n);
    b = (char *)cv_mem_malloc((size_t)n + 1);
    if (!b) { FSClose(ref); return; }
    FSRead(ref, &n, b); FSClose(ref); b[n] = 0;
    p = b; ligne(&p, st, sizeof st); ligne(&p, r->type, sizeof r->type); ligne(&p, r->jeu, sizeof r->jeu); ligne(&p, r->lieu, sizeof r->lieu); ligne(&p, r->nom, sizeof r->nom);
    r->statut = atoi(st);
    r->recu_n = (size_t)(n - (p - b)); memmove(b, p, r->recu_n + 1);
    r->recu = b; r->recu_cap = (size_t)n + 1; r->annonce = (long)r->recu_n;
    nav_rx += r->recu_n;
    r->etat = NR_FINIE;
}

int nav_net_pomper(void)                 /* un pas toutes les 3 soixantièmes, pour voir passer les étapes */
{
    int k, b = 0;
    for (k = 0; k < nf && k < 4; k++) {
        NavReq *r = file[k];
        if (TickCount() - r->depuis < 3) continue;
        r->depuis = TickCount(); b = 1;
        if (r->etape < NE_RECOIT) { r->etape++; if (r->etape == NE_ENVOI) nav_tx += 400; continue; }
        lire(r);
        break;
    }
    return b;
}
