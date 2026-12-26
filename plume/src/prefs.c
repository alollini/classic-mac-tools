/* prefs.c - voir prefs.h. Fichier : lignes « nom=valeur », MacRoman, fins CR. */
#include <Files.h>
#include <Folders.h>
#include <Script.h>
#include <TextUtils.h>
#include <string.h>
#include <stdlib.h>
#include "prefs.h"
#include "api.h"
#include "texte.h"

/* Langue du système (premier lancement) : français si le système l'est,
 * anglais sinon. Mac OS 9 n'a pas de choix automatique par application. */
static short langue_du_systeme(void)
{
    return GetScriptVariable(smRoman, smScriptLang) == langFrench ? LANGUE_FR : LANGUE_EN;
}

/* Prénom par défaut : le nom du propriétaire (tableau de bord Partage de
 * fichiers), sinon « Moi » / « Me » */
static void nom_par_defaut(Prefs *p)
{
    StringHandle h = GetString(-16096);
    p->nom[0] = 0;
    if (h && *h && (*h)[0]) {
        unsigned char n = (*h)[0] > 24 ? 24 : (*h)[0];
        mr_vers_utf8(*h + 1, n, p->nom, sizeof p->nom);
    }
    if (!p->nom[0]) strcpy(p->nom, p->langue == LANGUE_EN ? "Me" : "Moi");
}

static OSErr fichier(FSSpec *fs)
{
    short vref;
    long dir;
    unsigned char nom[64];
    OSErr e = FindFolder(kOnSystemDisk, kPreferencesFolderType, kCreateFolder, &vref, &dir);
    if (e) return e;
    nom[0] = (unsigned char)utf8_vers_mr("Plume Préférences", strlen("Plume Préférences"),
                                         nom + 1, sizeof nom - 1);
    e = FSMakeFSSpec(vref, dir, nom, fs);
    return (e == fnfErr) ? noErr : e;
}

void prefs_defaut(Prefs *p)
{
    memset(p, 0, sizeof *p);
    strcpy(p->modele, MODELE_DEFAUT);
    strcpy(p->modele_web, MODELE_WEB);
    p->taille = 12;
    p->langue = langue_du_systeme();
    p->mode = 3;
    p->onglet = 1;
    p->images = 1;                               /* l'original, comme avant 1.0d22 */
    p->source = 0; p->cible = 2;                 /* auto -> English */
    p->haut = 60; p->gauche = 30; p->bas = 420; p->droite = 650;
}

static void copier(char *dst, size_t cap, const char *src, size_t n)
{
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

/* atoi sans la bibliothèque C (strtol entraîne locale et printf) */
static long entier_de(const char *q)
{
    long v = 0;
    int neg = 0;
    while (*q == ' ') q++;
    if (*q == '-') { neg = 1; q++; }
    while (*q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0');
    return neg ? -v : v;
}

void prefs_lire(Prefs *p)
{
    FSSpec fs;
    short ref;
    long eof = 0;
    char *buf, *l, *fin;
    int avec_nom = 0;
    prefs_defaut(p);
    if (fichier(&fs) || FSpOpenDF(&fs, fsRdPerm, &ref)) { nom_par_defaut(p); return; }
    p->langue = LANGUE_FR;          /* fichier d'avant le choix de langue : Plume était en français */
    GetEOF(ref, &eof);
    if (eof <= 0 || eof > 16384 || !(buf = (char *)malloc((size_t)eof + 1))) {
        FSClose(ref); nom_par_defaut(p); return;
    }
    FSRead(ref, &eof, buf);
    FSClose(ref);
    buf[eof] = 0;
    for (l = buf, fin = buf + eof; l < fin; ) {
        char *e = l, *eq;
        while (e < fin && *e != '\r' && *e != '\n') e++;
        *e = 0;
        eq = strchr(l, '=');
        if (eq) {
            const char *v = eq + 1;
            size_t vn = strlen(v);
            *eq = 0;
            if (!strcmp(l, "cle"))           copier(p->cle, sizeof p->cle, v, vn);
            else if (!strcmp(l, "modele") && vn) copier(p->modele, sizeof p->modele, v, vn);
            else if (!strcmp(l, "contexte")) copier((char *)p->contexte, sizeof p->contexte, v, vn);
            else if (!strcmp(l, "traduction")) copier((char *)p->traduction, sizeof p->traduction, v, vn);
            else if (!strcmp(l, "web"))      p->web = (short)entier_de(v);
            else if (!strcmp(l, "modele_web")) copier(p->modele_web, sizeof p->modele_web, v, vn);
            else if (!strcmp(l, "taille"))   p->taille = (short)entier_de(v);
            else if (!strcmp(l, "tls13"))    p->tls13 = (short)entier_de(v);
            else if (!strcmp(l, "journal"))  p->journal = (short)entier_de(v);
            else if (!strcmp(l, "source"))   p->source = (short)entier_de(v);
            else if (!strcmp(l, "cible"))    p->cible = (short)entier_de(v);
            else if (!strcmp(l, "mode"))     p->mode = (short)entier_de(v);
            else if (!strcmp(l, "onglet"))   p->onglet = (short)entier_de(v);
            else if (!strcmp(l, "langue"))   p->langue = !strcmp(v, "en") ? LANGUE_EN : LANGUE_FR;
            else if (!strcmp(l, "images"))   p->images = !strcmp(v, "moyenne") ? 3 : !strcmp(v, "grande") ? 2 : 1;
            else if (!strcmp(l, "nom")) {    /* MacRoman dans le fichier, UTF-8 en mémoire */
                avec_nom = 1;
                if (vn) mr_vers_utf8((const unsigned char *)v, vn > 24 ? 24 : vn, p->nom, sizeof p->nom);
            }
            /* « depenses » et « credit » (jusqu'à 1.0d11) : ignorés, effacés à la prochaine écriture */
            else if (!strcmp(l, "fenetre")) {
                const char *q = v;
                p->haut = (short)entier_de(q);   q = strchr(q, ','); if (!q) goto suite;
                p->gauche = (short)entier_de(++q); q = strchr(q, ','); if (!q) goto suite;
                p->bas = (short)entier_de(++q);  q = strchr(q, ','); if (!q) goto suite;
                p->droite = (short)entier_de(++q);
            }
            else if (!strcmp(l, "ecran")) {
                const char *q = strchr(v, ',');
                if (q) { p->ecran_l = (short)entier_de(v); p->ecran_h = (short)entier_de(q + 1); }
            }
        }
    suite:
        l = e + 1;
    }
    free(buf);
    if (!avec_nom && p->taille == 10) p->taille = 12;   /* 1.0d4 -> 1.0d5 : 12 points par défaut */
    if (p->taille != 9 && p->taille != 10 && p->taille != 12 && p->taille != 14) p->taille = 10;
    if (p->source < 0 || p->source >= NB_LANGUES) p->source = 0;
    if (p->cible < 1 || p->cible >= NB_LANGUES) p->cible = 2;
    if (p->mode < 1 || p->mode > NB_MODES) p->mode = 3;
    if (p->onglet < 1 || p->onglet > 5) p->onglet = 1;        /* 1.0d15 : Web (4), Images (5) */
    if (p->images < 1 || p->images > 3) p->images = 1;
    if (!p->nom[0]) nom_par_defaut(p);
    if (!p->modele_web[0]) strcpy(p->modele_web, MODELE_WEB);
}

static void ligne(char *buf, size_t *o, const char *nom, const char *val)
{
    size_t n = strlen(nom), v = strlen(val);
    memcpy(buf + *o, nom, n); *o += n;
    buf[(*o)++] = '=';
    memcpy(buf + *o, val, v); *o += v;
    buf[(*o)++] = '\r';
}

static void nombre(char *dst, long v)
{
    char t[12]; int k = 0, neg = v < 0;
    if (neg) v = -v;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    if (neg) *dst++ = '-';
    while (k) *dst++ = t[--k];
    *dst = 0;
}

void prefs_ecrire(const Prefs *p)
{
    FSSpec fs;
    short ref;
    char buf[4096], n[12], f[64];
    unsigned char nm[40];
    size_t o = 0;
    long len;
    if (fichier(&fs)) return;
    FSpCreate(&fs, 'ttxt', 'TEXT', smSystemScript);    /* existe déjà : sans effet */
    if (FSpOpenDF(&fs, fsRdWrPerm, &ref)) return;
    ligne(buf, &o, "cle", p->cle);
    ligne(buf, &o, "modele", p->modele);
    ligne(buf, &o, "contexte", (const char *)p->contexte);
    ligne(buf, &o, "traduction", (const char *)p->traduction);
    nombre(n, p->web);    ligne(buf, &o, "web", n);
    ligne(buf, &o, "modele_web", p->modele_web);
    nombre(n, p->taille); ligne(buf, &o, "taille", n);
    nombre(n, p->tls13);  ligne(buf, &o, "tls13", n);
    if (p->journal) { nombre(n, p->journal); ligne(buf, &o, "journal", n); }
    nombre(n, p->source); ligne(buf, &o, "source", n);
    nombre(n, p->cible);  ligne(buf, &o, "cible", n);
    nombre(f, p->haut); strcat(f, ",");
    nombre(f + strlen(f), p->gauche); strcat(f, ",");
    nombre(f + strlen(f), p->bas); strcat(f, ",");
    nombre(f + strlen(f), p->droite);
    ligne(buf, &o, "fenetre", f);
    nombre(f, p->ecran_l); strcat(f, ",");
    nombre(f + strlen(f), p->ecran_h);
    ligne(buf, &o, "ecran", f);
    nm[utf8_vers_mr(p->nom, strlen(p->nom), nm, sizeof nm)] = 0;
    ligne(buf, &o, "nom", (const char *)nm);
    nombre(n, p->mode);   ligne(buf, &o, "mode", n);
    nombre(n, p->onglet); ligne(buf, &o, "onglet", n);
    ligne(buf, &o, "langue", p->langue == LANGUE_EN ? "en" : "fr");
    ligne(buf, &o, "images", p->images == 3 ? "moyenne" : p->images == 2 ? "grande" : "max");
    len = (long)o;
    SetFPos(ref, fsFromStart, 0);
    FSWrite(ref, &len, buf);
    SetEOF(ref, (long)o);
    FSClose(ref);
}
