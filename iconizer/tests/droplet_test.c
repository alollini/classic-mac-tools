/* droplet_test.c - Iconizer entier (iconizer.c) sur un volume simulé.
 * Voir droplet.sh : les images d'essai sont faites par Pillow, puis déposées
 * (dossier « Images » et son sous-dossier) ; on vérifie chaque fichier
 * après un premier passage, un second (rien ne doit changer) et un passage
 * avec trop peu de mémoire. */
#define main iconizer_main
#include "../iconizer.c"
#undef main
#include <stdio.h>
#include "sim_fs.h"

/* AltiVec « comme sous SheepShaver » : 4 pixels sur 16 à zéro dans chaque
 * bloc. panne_tardive : juste pendant les 6 blocs du contrôle de
 * démarrage, faux ensuite (pour éprouver la seconde garde). */
static int panne_tardive = 0;
static long blocs_av = 0;
int cv_av_debut(void) { return 1; }
void cv_av_fin(void) {}
void cv_jpeg_bloc_av(const unsigned char *r, const unsigned char *g, const unsigned char *b,
                     const float *fy, const float *fuv, int *dy, int *du, int *dv)
{
    static unsigned char R[64] __attribute__((aligned(16))), G[64] __attribute__((aligned(16))), B[64] __attribute__((aligned(16)));
    int i;
    memcpy(R, r, 64); memcpy(G, g, 64); memcpy(B, b, 64);
    if (!panne_tardive || ++blocs_av > 6)
        for (i = 0; i < 64; i++) if ((i & 15) >= 4 && (i & 15) < 8) R[i] = G[i] = B[i] = 0;
    cv_jpeg_bloc_c(R, G, B, fy, fuv, dy, du, dv);
}

#define ANCIEN_CR 3000000000UL
#define ANCIEN_MD 3100000000UL
#define IMAGES 10
#define SOUS 11
static const char *jeu;
static int echecs_test;
#define VERIFIE(c, m) do { if (c) printf("ok   : %s\n", m); else { printf("ÉCHEC : %s\n", m); echecs_test++; } } while (0)

static OSType T(const char *s) { return ostype(s); }

static unsigned char *charger(const char *nom, long *n)
{
    char c[600];
    FILE *f;
    unsigned char *b;
    snprintf(c, sizeof c, "%s/%s", jeu, nom);
    if (!(f = fopen(c, "rb"))) { perror(c); exit(2); }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc((size_t)*n + 1);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) exit(2);
    fclose(f);
    return b;
}

/* Fichier du volume : données lues dans le jeu, fourche facultative */
static int poser(long dir, const char *nom_mr, const char *source, const char *type, const char *cre,
                 const char *fourche, uint16_t drapeaux)
{
    int k = sim_ajouter(dir, nom_mr, 0, 0);
    sim_n[k].d[0] = charger(source, &sim_n[k].lg[0]);
    if (fourche) { sim_n[k].lg[1] = (long)strlen(fourche); sim_n[k].d[1] = (unsigned char *)strdup(fourche); }
    sim_n[k].type = T(type); sim_n[k].cre = T(cre); sim_n[k].drapeaux = drapeaux;
    sim_n[k].cr = (uint32_t)ANCIEN_CR; sim_n[k].md = (uint32_t)ANCIEN_MD;
    return k;
}

static Noeud *f(long dir, const char *nom_mr)
{
    unsigned char p[64];
    int k;
    p[0] = (unsigned char)strlen(nom_mr); memcpy(p + 1, nom_mr, p[0]);
    k = sim_trouver(dir, p);
    return k >= 0 ? &sim_n[k] : NULL;
}

static int memes_donnees(const Noeud *n, const char *source)
{
    long l;
    unsigned char *b = charger(source, &l);
    int ok = n && n->lg[0] == l && !memcmp(n->d[0], b, (size_t)l);
    free(b);
    return ok;
}

static int icone(const Noeud *n)
{
    return n && (n->drapeaux & kHasCustomIcon) && n->lg[1] > 0 && n->lg[1] <= CV_ICONE_MAX &&
           cv_icone_presente(n->d[1], (size_t)n->lg[1]);
}

static int dates(const Noeud *n) { return n && n->cr == ANCIEN_CR && n->md == ANCIEN_MD; }

/* d5 : fourches de ressources faites et relues ici, sans le code d'Iconizer
 * (format d'Inside Macintosh : en-tête 16 octets, données, carte) */
typedef struct { const char *type; int id, attr; const char *nom; const char *data; long lg; } ResT;   /* lg 0 : texte */
static long res_lg(const ResT *r) { return r->lg ? r->lg : (long)strlen(r->data); }
static void m32(unsigned char *p, long v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
static void m16(unsigned char *p, long v) { p[0] = (unsigned char)(v >> 8); p[1] = (unsigned char)v; }
static unsigned char *fourche_faite(const ResT *r, int n, long *lg)
{
    static unsigned char o[1L << 20];                 /* d9 : données binaires, jusqu'à 1 Mo */
    long d = 0, carte, ref, nm, t = 0, dd = 0, rr, nn = 0, tt = 0;
    int i, j;
    memset(o, 0, sizeof o);
    for (i = 0; i < n; i++) d += 4 + res_lg(&r[i]);
    carte = 256 + d;
    for (i = 0; i < n; i++) { for (j = 0; j < i && strcmp(r[j].type, r[i].type); j++) ; if (j == i) t++; }
    ref = 28 + 2 + t * 8; nm = ref + n * 12;
    m16(o + carte + 24, 28); m16(o + carte + 26, nm); m16(o + carte + 28, t - 1);
    for (i = 0, rr = ref; i < n; i++) {
        int nr = 0;
        unsigned char *te;
        for (j = 0; j < i && strcmp(r[j].type, r[i].type); j++) ;
        if (j < i) continue;
        te = o + carte + 30 + tt * 8; memcpy(te, r[i].type, 4); m16(te + 6, rr - 28);
        for (j = i; j < n; j++) {
            unsigned char *re = o + carte + rr;
            long l = res_lg(&r[j]);
            if (strcmp(r[j].type, r[i].type)) continue;
            m16(re, r[j].id);
            if (r[j].nom) { m16(re + 2, nn); o[carte + nm + nn] = (unsigned char)strlen(r[j].nom);
                            memcpy(o + carte + nm + nn + 1, r[j].nom, strlen(r[j].nom)); nn += 1 + (long)strlen(r[j].nom); }
            else m16(re + 2, 0xFFFF);
            m32(re + 4, dd); re[4] = (unsigned char)r[j].attr;      /* attributs, puis position sur 3 octets */
            m32(o + 256 + dd, l); memcpy(o + 256 + dd + 4, r[j].data, (size_t)l);
            dd += 4 + l; rr += 12; nr++;
        }
        m16(te + 4, nr - 1); tt++;
    }
    m32(o, 256); m32(o + 4, carte); m32(o + 8, d); m32(o + 12, nm + nn);
    memcpy(o + carte, o, 16);
    *lg = carte + nm + nn;
    return o;
}
/* La ressource (type, id) de la fourche f : son nom, ses attributs, ses données */
static int ressource(const unsigned char *f, long n, const char *type, int id, char *nom, int *attr, char *data, long *ld)
{
    long od = (f[0] << 24) | (f[1] << 16) | (f[2] << 8) | f[3], oc = (f[4] << 24) | (f[5] << 16) | (f[6] << 8) | f[7];
    const unsigned char *c = f + oc, *tl = c + ((c[24] << 8) | c[25]), *nl = c + ((c[26] << 8) | c[27]);
    int nt = ((tl[0] << 8) | tl[1]) + 1, i, j;
    (void)n;
    for (i = 0; i < nt; i++) {
        const unsigned char *t = tl + 2 + i * 8;
        int nr = ((t[4] << 8) | t[5]) + 1;
        if (memcmp(t, type, 4)) continue;
        for (j = 0; j < nr; j++) {
            const unsigned char *r = tl + ((t[6] << 8) | t[7]) + j * 12;
            long d = (r[5] << 16) | (r[6] << 8) | r[7], l;
            if ((short)((r[0] << 8) | r[1]) != id) continue;
            if (nom) { nom[0] = 0; if (((r[2] << 8) | r[3]) != 0xFFFF) { const unsigned char *p = nl + ((r[2] << 8) | r[3]); memcpy(nom, p + 1, p[0]); nom[p[0]] = 0; } }
            if (attr) *attr = r[4];
            l = (f[od + d] << 24) | (f[od + d + 1] << 16) | (f[od + d + 2] << 8) | f[od + d + 3];
            if (data) { memcpy(data, f + od + d + 4, (size_t)l); data[l] = 0; }
            if (ld) *ld = l;
            return 1;
        }
    }
    return 0;
}

/* dépôt de n dossiers de la racine, chacun vu par son volume (d8 : -1 le disque,
 * SIM_VOL_VERROU, SIM_VOL_PARTAGE) */
static void deposer_volumes(int n, const char *const *pnoms, const short *vols)
{
    static FSSpec l[4];
    int i;
    for (i = 0; i < n; i++) FSMakeFSSpec(vols[i], SIM_RACINE, (const unsigned char *)pnoms[i], &l[i]);
    liste = l; n_liste = n;
    n_conv = n_renom = n_conf = n_echec = n_type = n_icone = n_nettoye = n_incomplet = n_sans_apercu = 0; n_autres = 0;
    echecs_len = 0; n_total = n_fait = n_dossiers = 0; arreter = false; rap_utilise = false;
    tout_traiter();
    liste = NULL; n_liste = 0;
}
static void deposer_dossier(const char *pnom)
{
    short v = -1;
    deposer_volumes(1, &pnom, &v);
}
static void deposer(void) { deposer_dossier("\006Images"); }

/* d6 : pixel (x, y) de l'il32 de l'icône, couche c (0 rouge, 1 vert, 2 bleu) ; -1 si absente */
static int pixel_icone(const Noeud *n, int x, int y, int c)
{
    unsigned char plan[1024];
    const unsigned char *p = NULL, *fin;
    long i;
    int k, o = 0;
    if (!n || !n->d[1] || !cv_icone_presente(n->d[1], (size_t)n->lg[1])) return -1;
    for (i = 0; i + 8 < n->lg[1]; i++) if (!memcmp(n->d[1] + i, "il32", 4)) { p = n->d[1] + i + 8; break; }
    if (!p) return -1;
    fin = n->d[1] + n->lg[1];
    for (k = 0; k <= c; k++)
        for (o = 0; o < 1024 && p < fin; ) {
            int m = *p++;
            if (m < 0x80) { memcpy(plan + o, p, (size_t)m + 1); o += m + 1; p += m + 1; }
            else { memset(plan + o, *p++, (size_t)m - 125); o += m - 125; }
        }
    return plan[y * 32 + x];
}
static int rouge_pur(const Noeud *n, int x, int y)
{
    return pixel_icone(n, x, y, 0) == 255 && pixel_icone(n, x, y, 1) == 0 && pixel_icone(n, x, y, 2) == 0;
}

/* d9 : l'il32 de l'icône en carré RVB, comme cv_icone_reduire */
static int carre_icone(const Noeud *n, unsigned char *c)
{
    int x, y, k, v;
    for (y = 0; y < 32; y++)
        for (x = 0; x < 32; x++)
            for (k = 0; k < 3; k++) { if ((v = pixel_icone(n, x, y, k)) < 0) return 0; c[(y * 32 + x) * 3 + k] = (unsigned char)v; }
    return 1;
}
/* ... et l'écart avec l'image de référence (PNG du jeu) : moyen (centièmes de niveau), plus grand */
static int ecart_ref(const Noeud *n, const char *ref, int *pt)
{
    unsigned char a[3072], b[3072], *png;
    long l;
    cv_image im;
    int moy = 99999;
    *pt = 999;
    png = charger(ref, &l);
    if (carre_icone(n, a) && !cv_decode(png, (size_t)l, CV_PNG, &im)) {
        if (!cv_icone_reduire(im.px, im.w, im.h, im.comp, b)) moy = cv_icone_ecart(a, b, pt);
        cv_free(&im);
    }
    free(png);
    return moy;
}

static void montrer(const char *titre, const unsigned char *p)
{
    char u[800];
    cv_macroman_to_utf8(p + 1, p[0], u, sizeof u);
    printf("  %s %s\n", titre, u);
}

static char *rapport_utf8(void)
{
    Noeud *r = f(SIM_BUREAU, "Iconizer - rapport");
    static char u[20000];
    long i;
    if (!r) return NULL;
    cv_macroman_to_utf8(r->d[0], (size_t)r->lg[0], u, sizeof u);
    for (i = 0; u[i]; i++) if (u[i] == '\r') u[i] = '\n';
    return u;
}

int main(int argc, char **argv)
{
    Noeud *n;
    char *rap;
    if (argc < 2) return 2;
    jeu = argv[1];
    sim_ajouter(1, "Disque", 1, SIM_RACINE);
    sim_ajouter(SIM_RACINE, "Dossier Syst\x8Ame", 1, SIM_SYSTEME);
    sim_ajouter(SIM_RACINE, "Desktop Folder", 1, SIM_BUREAU);
    sim_ajouter(SIM_RACINE, "Images", 1, IMAGES);
    sim_ajouter(IMAGES, "Sous-dossier", 1, SOUS);

    poser(IMAGES, "photo.JPG", "photo.jpg", "JPEG", "ogle", NULL, 0);
    poser(IMAGES, "vraiment png.jpg", "png.png", "JPEG", "ogle", NULL, 0);
    poser(IMAGES, "coup\x8E.jpg", "coupe.jpg", "JPEG", "ogle", NULL, 0x0100);
    poser(IMAGES, "anim.gif", "anim.gif", "GIFf", "ogle", NULL, 0);
    poser(IMAGES, "logo.webp", "logo.webp", "????", "????", NULL, 0);
    poser(IMAGES, "transp.webp", "transp.webp", "????", "????", NULL, 0);
    poser(IMAGES, "scan.tif", "scan.tif", "TIFF", "XPRS", "fourche TIFF : apercu PICT 256 pour XPress", 0);
    poser(IMAGES, "Logo EPS", "logo.eps", "EPSF", "ART5", "fourche EPS : apercu PICT", 0);
    poser(IMAGES, "notes.txt", "notes.txt", "TEXT", "ttxt", "styl", 0);
    poser(IMAGES, "photoshop.jpg", "photo.jpg", "JPEG", "8BIM", "8BIM ancienne fourche de Photoshop, icl8, PICT...", kHasCustomIcon);
    sim_n[poser(IMAGES, "verrou.jpg", "photo.jpg", "JPEG", "8BIM", NULL, 0)].verrou = 1;
    poser(SOUS, "timbre.png", "timbre.png", "PNGf", "8BIM", NULL, 0);

    /* --- 1er passage ------------------------------------------------------ */
    printf("1er passage\n");
    deposer();
    montrer("résumé :", sim_texte0);
    montrer("à revoir :", sim_texte1);
    n = f(IMAGES, "photo.jpg");
    VERIFIE(n && !memcmp(n->nom, "\011photo.jpg", 10), "photo.JPG -> photo.jpg (casse seule, via un nom temporaire)");
    VERIFIE(icone(n) && memes_donnees(n, "photo.jpg") && dates(n) && n->type == T("JPEG") && n->cre == T("8BIM"),
            "photo.jpg : icône, données identiques, dates d'origine, JPEG/8BIM");
    n = f(IMAGES, "vraiment png.png");
    VERIFIE(n && icone(n) && n->type == T("PNGf") && memes_donnees(n, "png.png") && dates(n),
            "PNG nommé .jpg -> « vraiment png.png », PNGf, icône, données et dates intactes");
    n = f(IMAGES, "coup\x8E.jpg");
    VERIFIE(n && icone(n) && n->drapeaux == (0x0100 | kHasCustomIcon) && n->type == T("JPEG") && n->cre == T("8BIM") &&
            memes_donnees(n, "coupe.jpg") && dates(n) && rouge_pur(n, 1, 26) && !rouge_pur(n, 1, 6) && pixel_icone(n, 1, 6, 2) > 150,
            "JPEG coupé (d6) : icône, le bas manquant en rouge pur, le haut intact ; données et dates intactes");
    n = f(IMAGES, "anim.gif");
    VERIFIE(icone(n) && memes_donnees(n, "anim.gif") && n->cre == T("8BIM"), "GIF : icône, données intactes");
    n = f(IMAGES, "logo.jpg");
    VERIFIE(n && !f(IMAGES, "logo.webp") && icone(n) && n->type == T("JPEG") && dates(n),
            "WebP -> logo.jpg, original effacé, icône, dates de l'original");
    n = f(IMAGES, "transp.png");
    VERIFIE(n && !f(IMAGES, "transp.webp") && icone(n) && n->type == T("PNGf"), "WebP transparent -> transp.png, icône");
    n = f(IMAGES, "scan.tif");
    VERIFIE(n && n->type == T("TIFF") && n->cre == T("8BIM") && n->lg[1] == 42 &&
            !memcmp(n->d[1], "fourche TIFF", 12) && !(n->drapeaux & kHasCustomIcon) && dates(n) && memes_donnees(n, "scan.tif"),
            "TIFF : nom, fourche (aperçu), dates intacts ; créateur 8BIM seulement");
    n = f(IMAGES, "Logo EPS");
    VERIFIE(n && n->type == T("EPSF") && n->cre == T("8BIM") && !memcmp(n->d[1], "fourche EPS", 11) && dates(n),
            "EPS sans extension : reste sans extension, fourche intacte, créateur 8BIM");
    n = f(IMAGES, "notes.txt");
    VERIFIE(n && n->cre == T("ttxt") && n->lg[1] == 4 && dates(n), "texte : rien touché");
    n = f(IMAGES, "photoshop.jpg");
    VERIFIE(icone(n) && n->lg[1] < 5000 && dates(n), "ancienne fourche de Photoshop remplacée par l'icône");
    n = f(IMAGES, "verrou.jpg");
    VERIFIE(n && n->lg[1] == 0 && !(n->drapeaux & kHasCustomIcon) && dates(n), "fichier verrouillé : pas d'icône, signalé");
    n = f(SOUS, "timbre.png");
    VERIFIE(icone(n) && dates(n), "sous-dossier parcouru : timbre.png a son icône");
    VERIFIE(n_icone == 8 && n_conv == 2 && n_echec == 1 && n_incomplet == 1 && n_autres == 1,
            "compteurs : 8 icônes, 2 convertis, 1 incomplet, 1 échec, 1 ignoré");
    VERIFIE(strstr((char *)sim_texte0 + 1, "1 incomplet(s)") != NULL, "résumé : « 1 incomplet(s) »");
    VERIFIE(f(IMAGES, "webpconv-tmp01") == NULL, "aucun fichier temporaire laissé");
    rap = rapport_utf8();
    VERIFIE(rap && strstr(rap, "Disque:Images\n") && strstr(rap, "Disque:Images:Sous-dossier\n") &&
            strstr(rap, "icône, renommé, type : photo.jpg (était : photo.JPG)") &&
            strstr(rap, "converti, icône : logo.jpg (était : logo.webp)") &&
            strstr(rap, "à revoir (incomplet, bas en rouge) : coupé.jpg") && strstr(rap, "type : scan.tif") &&
            strstr(rap, "à revoir (verrouillé) : verrou.jpg") &&
            !strstr(rap, "notes.txt"), "rapport : chemins, changements, fichiers à revoir ; rien sur le texte");
    VERIFIE(f(SIM_BUREAU, "Iconizer - rapport")->type == T("TEXT"), "rapport : fichier TEXT (SimpleText)");

    /* --- 2e passage : tout est déjà fait --------------------------------- */
    printf("2e passage\n");
    sim_horloge += 3600;
    {
        Noeud *p = f(IMAGES, "photo.jpg");
        unsigned char avant[CV_ICONE_MAX];
        long la = p->lg[1];
        uint32_t md_dossier;
        memcpy(avant, p->d[1], (size_t)la);
        md_dossier = sim_n[sim_trouver(SIM_RACINE, (const unsigned char *)"\006Images")].md;
        deposer();
        montrer("résumé :", sim_texte0);
        VERIFIE(p->lg[1] == la && !memcmp(p->d[1], avant, (size_t)la) && dates(p), "photo.jpg : rien réécrit");
        VERIFIE(n_icone == 0 && n_renom == 0 && n_type == 0 && n_conf == 9 && n_echec == 1 && n_incomplet == 1,
                "9 déjà conformes (7 images, TIFF, EPS), aucune écriture ; l'échec et l'incomplet sont redits");
        VERIFIE(sim_n[sim_trouver(SIM_RACINE, (const unsigned char *)"\006Images")].md == md_dossier,
                "dossier non redaté (rien de changé)");
    }

    /* --- 3e passage : mémoire trop juste pour décoder --------------------- */
    printf("3e passage (mémoire juste)\n");
    poser(SOUS, "grand.jpg", "grand.jpg", "JPEG", "ogle", NULL, 0);
    sim_libre_ko = 1000;                        /* 1 Mo : moins que l'image au 1/8 (d7 ; d6 : 20 Mo < 2000 x 2000 x 6) */
    deposer();
    montrer("résumé :", sim_texte0);
    montrer("à revoir :", sim_texte1);
    n = f(SOUS, "grand.jpg");
    VERIFIE(n && n->lg[1] == 0 && n->cre == T("8BIM") && memes_donnees(n, "grand.jpg") && dates(n),
            "mémoire juste : type et créateur, pas d'icône, données et dates intactes");
    VERIFIE(strstr((char *)sim_texte1 + 1, "grand.jpg (sans ic") != NULL, "signalé « sans icône : mémoire »");

    /* --- 4e passage : AltiVec faux (SheepShaver) -> écarté au démarrage ----- */
    printf("4e passage (AltiVec faux, comme SheepShaver)\n");
    sim_libre_ko = 400000;
    sim_gestalt_ppc = 1L << gestaltPowerPCHasVectorInstructions;
    poser(SOUS, "ciel.webp", "logo.webp", "????", "????", NULL, 0);
    deposer();
    montrer("résumé :", sim_texte0);
    n = f(SOUS, "ciel.jpg");
    VERIFIE(controle_jpeg == 1 && cv_altivec == 0, "contrôle au démarrage : AltiVec faux, écarté");
    VERIFIE(n && !f(SOUS, "ciel.webp") && icone(n) && strstr((char *)sim_texte0 + 1, "AltiVec \x8E" "cart\x8E"),
            "WebP converti par le calcul ordinaire, résumé « AltiVec écarté »");
    {   /* la copie est juste : même image que l'original */
        cv_image a, b;
        long l;
        unsigned char *w = charger("logo.webp", &l), ca[3072], cb[3072];
        int pt, moy;
        cv_decode(w, (size_t)l, CV_WEBP, &a); cv_decode(n->d[0], (size_t)n->lg[0], CV_JPEG, &b);
        cv_icone_reduire(a.px, a.w, a.h, a.comp, ca); cv_icone_reduire(b.px, b.w, b.h, b.comp, cb);
        moy = cv_icone_ecart(ca, cb, &pt);
        VERIFIE(moy <= 50 && pt <= 4, "ciel.jpg montre la même image que ciel.webp");
        cv_free(&a); cv_free(&b); free(w);
    }

    /* --- 5e passage : AltiVec faux après le contrôle -> seconde garde ------- */
    printf("5e passage (faute apparue après le contrôle)\n");
    panne_tardive = 1; blocs_av = 0;
    poser(SOUS, "nuages.webp", "logo.webp", "????", "????", NULL, 0);
    deposer();
    montrer("résumé :", sim_texte0);
    montrer("à revoir :", sim_texte1);
    VERIFIE(controle_jpeg == 0 && blocs_av > 6, "contrôle passé, puis calcul faux pendant la conversion");
    VERIFIE(f(SOUS, "nuages.webp") && memes_donnees(f(SOUS, "nuages.webp"), "logo.webp") && !f(SOUS, "nuages.jpg"),
            "copie fausse refusée : l'original WebP reste, aucun JPG laissé");
    VERIFIE(strstr((char *)sim_texte1 + 1, "nuages.webp (copie diff") != NULL, "signalé « copie différente, original gardé »");
    sim_gestalt_ppc = 0; panne_tardive = 0;

    /* --- 6e passage (d5) : fourches de ressources -------------------------- */
    printf("6e passage (d5 : JPG et PNG nettoyés, GIF gardés)\n");
    {
        static const ResT gif[3] = { { "PICT", 256, 0x20, "Aper\x8Du", "donnees du PICT d'apercu, 40 octets......" },
                                     { "ckid", 128, 0, NULL, "Projector" },
                                     { "icl8", -16455, 0, NULL, "ancienne icone en 256 couleurs" } };
        static const ResT jpg[2] = { { "PICT", 256, 0, NULL, "apercu de Photoshop qui pese lourd" },
                                     { "8BIM", 1000, 0, NULL, "reglages" } };
        static unsigned char ic[CV_ICONE_MAX], carre[3072];
        unsigned char *fg, *fm = NULL;
        long lg, lj, nic;
        size_t lm;
        char nom[64], data[200];
        int attr, k;
        Noeud *g, *m, *c, *b;
        int a = sim_ajouter(IMAGES, "vieux.gif", 0, 0);
        sim_n[a].d[0] = charger("anim.gif", &sim_n[a].lg[0]);
        fg = fourche_faite(gif, 3, &lg);
        sim_n[a].d[1] = malloc((size_t)lg); memcpy(sim_n[a].d[1], fg, (size_t)lg); sim_n[a].lg[1] = lg;
        sim_n[a].type = T("GIFf"); sim_n[a].cre = T("8BIM"); sim_n[a].cr = ANCIEN_CR; sim_n[a].md = ANCIEN_MD;
        /* un JPG qui a déjà notre icône, plus d'autres ressources (fait par une autre voie) */
        for (k = 0; k < 3072; k++) carre[k] = (unsigned char)(k * 7);
        nic = (long)cv_icone_fourche(carre, ic);
        fg = fourche_faite(jpg, 2, &lj);
        lm = cv_fourche_fusion(fg, (size_t)lj, ic, (size_t)nic, &fm);
        a = sim_ajouter(IMAGES, "melange.jpg", 0, 0);
        sim_n[a].d[0] = charger("photo.jpg", &sim_n[a].lg[0]);
        sim_n[a].d[1] = fm; sim_n[a].lg[1] = (long)lm;
        sim_n[a].type = T("JPEG"); sim_n[a].cre = T("8BIM"); sim_n[a].drapeaux = kHasCustomIcon;
        sim_n[a].cr = ANCIEN_CR; sim_n[a].md = ANCIEN_MD;
        poser(IMAGES, "casse.gif", "anim.gif", "GIFf", "8BIM", "ceci n'est pas une fourche de ressources", 0);
        poser(SOUS, "lourd.png", "geant.jpg", "JPEG", "8BIM", "8BIM aperçu Photoshop de 60 Ko, en vrai", 0);
        sim_libre_ko = 20000;                   /* lourd.png (20000 x 20000) : pas d'icône possible, même au 1/8 */
        deposer();
        sim_libre_ko = 400000;
        montrer("résumé :", sim_texte0);
        montrer("à revoir :", sim_texte1);
        g = f(IMAGES, "vieux.gif");
        VERIFIE(g && ressource(g->d[1], g->lg[1], "PICT", 256, nom, &attr, data, NULL) && !strcmp(nom, "Aper\x8Du") &&
                attr == 0x20 && !strcmp(data, gif[0].data) && ressource(g->d[1], g->lg[1], "ckid", 128, NULL, NULL, data, NULL) &&
                !strcmp(data, "Projector"), "GIF : ses ressources gardées (nom, attributs, données)");
        VERIFIE(g && !ressource(g->d[1], g->lg[1], "icl8", -16455, NULL, NULL, NULL, NULL) &&
                cv_icone_presente(g->d[1], (size_t)g->lg[1]) && (g->drapeaux & kHasCustomIcon) && dates(g) &&
                memes_donnees(g, "anim.gif"), "GIF : ancienne icône remplacée par la nôtre, données et dates intactes");
        m = f(IMAGES, "melange.jpg");
        VERIFIE(m && cv_icone_seule(m->d[1], (size_t)m->lg[1]) && m->lg[1] < 5000 && (m->drapeaux & kHasCustomIcon) &&
                dates(m) && memes_donnees(m, "photo.jpg"), "JPG avec notre icône et d'autres ressources : l'icône seule reste");
        c = f(IMAGES, "casse.gif");
        VERIFIE(c && c->lg[1] == 40 && !memcmp(c->d[1], "ceci n'est pas", 14) && !(c->drapeaux & kHasCustomIcon) && dates(c),
                "GIF à la fourche illisible : rien touché, signalé");
        b = f(SOUS, "lourd.jpg");
        VERIFIE(b && b->lg[1] == 0 && !(b->drapeaux & kHasCustomIcon) && dates(b) && memes_donnees(b, "geant.jpg"),
                "JPG sans icône possible (mémoire) : la fourche vidée quand même, l'image seule");
        rap = rapport_utf8();
        VERIFIE(rap && strstr(rap, "icône, fourche nettoyée : melange.jpg") && strstr(rap, "icône : vieux.gif") &&
                strstr(rap, "à revoir (fourche illisible, gardée) : casse.gif") && n_nettoye == 2,
                "rapport : fourches nettoyées (2), GIF gardé, fourche illisible signalée");
        {
            long lgv = g->lg[1], lgm = m->lg[1];
            unsigned char *av = malloc((size_t)lgv), *am = malloc((size_t)lgm);
            memcpy(av, g->d[1], (size_t)lgv); memcpy(am, m->d[1], (size_t)lgm);
            deposer();
            g = f(IMAGES, "vieux.gif"); m = f(IMAGES, "melange.jpg");
            VERIFIE(n_nettoye == 0 && g->lg[1] == lgv && !memcmp(g->d[1], av, (size_t)lgv) &&
                    m->lg[1] == lgm && !memcmp(m->d[1], am, (size_t)lgm),
                    "passage suivant : GIF et JPG reconnus, rien de réécrit");
            free(av); free(am);
        }
    }

    /* --- 7e passage (d6) : images incomplètes ----------------------------- */
    printf("7e passage (d6 : images incomplètes)\n");
    {
        static unsigned char plein[CV_ICONE_MAX], note[CV_NOTE_MAX];
        cv_image im;
        long lp, lc, nplein;
        size_t nn;
        unsigned char *photo = charger("photo.jpg", &lp), *d21;
        Noeud *a, *b, *c, *e2, *g;
        int k;
        sim_ajouter(SIM_RACINE, "Coupees", 1, 12);
        cv_decode(photo, (size_t)lp, CV_JPEG, &im);       /* icône de l'image entière, comme Plume d19 la faisait */
        nplein = (long)cv_icone(im.px, im.w, im.h, im.comp, plein);
        cv_free(&im);
        k = poser(12, "d19.jpg", "coupe.jpg", "JPEG", "8BIM", NULL, kHasCustomIcon);
        sim_n[k].d[1] = malloc((size_t)nplein); memcpy(sim_n[k].d[1], plein, (size_t)nplein); sim_n[k].lg[1] = nplein;
        k = poser(12, "d21.jpg", "coupe.jpg", "JPEG", "8BIM", NULL, kHasCustomIcon);   /* refermé par Plume 1.0d21 */
        nn = cv_note_incomplet(9000, (unsigned long)lp, note);
        lc = sim_n[k].lg[0];
        d21 = malloc((size_t)lc + nn); memcpy(d21, sim_n[k].d[0], (size_t)lc); memcpy(d21 + lc, note, nn);
        free(sim_n[k].d[0]); sim_n[k].d[0] = d21; sim_n[k].lg[0] = lc + (long)nn;
        sim_n[k].d[1] = malloc((size_t)nplein); memcpy(sim_n[k].d[1], plein, (size_t)nplein); sim_n[k].lg[1] = nplein;
        poser(12, "referme.jpg", "coupe_ff.jpg", "JPEG", "ogle", NULL, 0);
        poser(12, "coupe.png", "coupe.png", "PNGf", "ogle", NULL, 0);
        poser(12, "prog.jpg", "prog.jpg", "JPEG", "ogle", NULL, 0);
        deposer_dossier("\007Coupees");
        montrer("résumé :", sim_texte0);
        montrer("à revoir :", sim_texte1);
        a = f(12, "d19.jpg"); b = f(12, "d21.jpg"); c = f(12, "referme.jpg"); e2 = f(12, "coupe.png"); g = f(12, "prog.jpg");
        VERIFIE(a && icone(a) && rouge_pur(a, 1, 26) && !rouge_pur(a, 1, 6) && memes_donnees(a, "coupe.jpg") && dates(a),
                "icône d'image entière posée par Plume d19 sur un JPEG coupé : vue, remplacée (bas en rouge) ; avant : « déjà conforme »");
        VERIFIE(b && icone(b) && rouge_pur(b, 1, 26) && !rouge_pur(b, 1, 6) && b->lg[0] == lc + (long)nn && dates(b),
                "JPEG refermé par Plume 1.0d21 (note et FF D9) : vu incomplet, bas en rouge, données intactes");
        VERIFIE(c && icone(c) && rouge_pur(c, 1, 26) && !rouge_pur(c, 1, 6) && memes_donnees(c, "coupe_ff.jpg"),
                "JPEG coupé puis refermé par FF D9 (autre logiciel) : vu au décodage, bas en rouge");
        VERIFIE(e2 && icone(e2) && rouge_pur(e2, 16, 16) && rouge_pur(e2, 1, 7) && !rouge_pur(e2, 16, 2) && memes_donnees(e2, "coupe.png"),
                "PNG coupé : rectangle rouge aux proportions de l'image");
        VERIFIE(g && icone(g) && rouge_pur(g, 1, 27) && rouge_pur(g, 1, 26) && !rouge_pur(g, 1, 25) && !rouge_pur(g, 1, 6),
                "JPEG progressif, 1er balayage entier : tout est là (moins net), deux dernières lignes en rouge seulement");
        VERIFIE(n_incomplet == 5 && n_icone == 5 && n_echec == 0 && n_conf == 0, "compteurs : 5 incomplets, 5 icônes");
        rap = rapport_utf8();
        VERIFIE(rap && strstr(rap, "à revoir (incomplet, bas en rouge) : d19.jpg") && strstr(rap, "à revoir (incomplet) : coupe.png") &&
                strstr(rap, "à revoir (incomplet) : prog.jpg") && strstr((char *)sim_texte1 + 1, "d21.jpg (incomplet"),
                "rapport et liste « À revoir » : chaque incomplet nommé");
        {
            long la = a->lg[1];
            unsigned char *av = malloc((size_t)la);
            memcpy(av, a->d[1], (size_t)la);
            deposer_dossier("\007Coupees");
            a = f(12, "d19.jpg");
            VERIFIE(n_incomplet == 5 && n_icone == 0 && a->lg[1] == la && !memcmp(a->d[1], av, (size_t)la),
                    "passage suivant : toujours dits incomplets, rien de réécrit (même icône)");
            free(av);
        }
        free(photo);
    }

    /* --- 8e passage (d7) : grand JPEG décodé au 1/8 ------------------------- */
    printf("8e passage (d7 : grand JPEG au 1/8)\n");
    {
        Noeud *g;
        sim_ajouter(SIM_RACINE, "Grandes", 1, 13);
        poser(13, "grand.jpg", "grand.jpg", "JPEG", "ogle", NULL, 0);
        sim_libre_ko = 20000;                       /* d6 : trop peu (2000 x 2000 x 6 = 23 Mo) ; au 1/8 : 2 Mo */
        deposer_dossier("\007Grandes");
        sim_libre_ko = 400000;
        montrer("résumé :", sim_texte0);
        g = f(13, "grand.jpg");
        VERIFIE(g && icone(g) && n_icone == 1 && n_echec == 0 && memes_donnees(g, "grand.jpg") && dates(g),
                "JPEG de 2000 x 2000 avec 20 Mo libres : icône faite au 1/8 (d6 : « sans icône : mémoire »)");
    }

    /* --- 9e à 11e passages (d8) : volumes en lecture seule ------------------- */
    printf("9e passage (d8 : volume verrouillé)\n");
    {
        const char *cd[1] = { "\002CD" };
        short vcd[1] = { SIM_VOL_VERROU };
        Noeud *a, *b;
        int alertes0;
        long lg_rap0 = f(SIM_BUREAU, "Iconizer - rapport") ? f(SIM_BUREAU, "Iconizer - rapport")->lg[0] : 0;
        sim_ajouter(SIM_RACINE, "CD", 1, 15);
        poser(15, "photo.jpeg", "photo.jpg", "JPEG", "ogle", NULL, 0);   /* nom, type, icône : tout serait à faire */
        poser(15, "image.webp", "logo.webp", "WEBP", "ogle", NULL, 0);
        alertes0 = sim_alertes;
        deposer_volumes(1, cd, vcd);
        montrer("alerte :", sim_texte0);
        montrer("         ", sim_texte1);
        a = f(15, "photo.jpeg"); b = f(15, "image.webp");
        VERIFIE(a && b && a->lg[1] == 0 && a->type == T("JPEG") && a->cre == T("ogle") && dates(a) && memes_donnees(a, "photo.jpg") &&
                b->type == T("WEBP") && !f(15, "image.jpg") && n_total == 0 && n_echec == 0,
                "volume verrouillé : rien tenté (pas même compté), rien changé");
        VERIFIE(sim_alertes == alertes0 + 1 && !memcmp(sim_texte0 + 1, "Rien n'a \x8Et\x8E fait : \xC7 CD Essai \xC8 est verrouill\x8E", 47) &&
                memchr(sim_texte1 + 1, 'c', sim_texte1[0]) && strstr((char *)sim_texte1 + 1, "copiez les images"),
                "dit tout de suite : « Rien n'a été fait : « CD Essai » est verrouillé (lecture seule). » et quoi faire");
        rap = rapport_utf8();
        VERIFIE(rap && (long)strlen(rap) > lg_rap0 && strstr(rap, "laissé : volume verrouillé : CD") &&
                strstr(rap, "Rien n'a été fait : volume verrouillé (lecture seule)."),
                "et le rapport le garde (avant : pas de rapport)");
    }
    printf("10e passage (d8 : un volume verrouillé, un disque normal)\n");
    {
        const char *deux[2] = { "\002CD", "\006Normal" };
        short vdeux[2] = { SIM_VOL_VERROU, -1 };
        Noeud *a, *c;
        sim_ajouter(SIM_RACINE, "Normal", 1, 16);
        poser(16, "fraiche.jpg", "photo.jpg", "JPEG", "ogle", NULL, 0);
        deposer_volumes(2, deux, vdeux);
        montrer("résumé :", sim_texte0);
        montrer("à revoir :", sim_texte1);
        a = f(15, "photo.jpeg"); c = f(16, "fraiche.jpg");
        VERIFIE(c && icone(c) && a && a->lg[1] == 0 && a->cre == T("ogle") && n_icone == 1 && n_total == 1 &&
                strstr((char *)sim_texte1 + 1, "CD (volume verrouill"),
                "le disque normal traité ; le CD laissé, dit dans « À revoir »");
    }
    printf("11e passage (d8 : partage où l'on ne peut rien changer)\n");
    {
        const char *pa[1] = { "\007Partage" };
        short vpa[1] = { SIM_VOL_PARTAGE };
        Noeud *x;
        int k2, intacts = 1;
        sim_ajouter(SIM_RACINE, "Partage", 1, 17);
        for (k2 = 0; k2 < 4; k2++) {
            char nom[16];
            sprintf(nom, "p%d.jpeg", k2);
            poser(17, nom, "photo.jpg", "JPEG", "ogle", NULL, 0);
        }
        deposer_volumes(1, pa, vpa);
        montrer("résumé :", sim_texte0);
        montrer("à revoir :", sim_texte1);
        for (k2 = 0; k2 < 4; k2++) {
            char nom[16];
            sprintf(nom, "p%d.jpeg", k2);
            x = f(17, nom);
            if (!x || x->lg[1] || x->cre != T("ogle") || !dates(x)) intacts = 0;
        }
        VERIFIE(intacts && n_echec == 1 && n_laisse == 3 && n_icone == 0 && strstr((char *)sim_texte0 + 1, "3 laiss") &&
                strstr((char *)sim_texte1 + 1, "(dossier en lecture seule)"),
                "refus vu dès le premier fichier (sonde, sans décoder) : un échec dit, les 3 autres laissés, rien changé");
    }

    /* --- 12e à 14e passages (d9) : EPS -------------------------------------- */
    printf("12e passage (d9 : EPS, réponse Non)\n");
    {
        static unsigned char icl8[1024], icn[256], icl4[512];
        static const char *noms[6] = { "a nu.eps", "b palette.eps", "c jpeg.eps", "d dos.eps", "e sans apercu.eps", "f dessin.eps" };
        long lpal, ljpg, ldes, lf, av_lg[6];
        unsigned char *pal = charger("eps_pal.res", &lpal), *jp = charger("eps_jpeg.res", &ljpg), *des = charger("eps_dessin.res", &ldes);
        unsigned char *av[6], *fo;
        const ResT rb[4] = { { "PICT", 256, 0x20, "Aper\x8Du", (const char *)pal, lpal }, { "icl8", -16455, 0, NULL, (const char *)icl8, 1024 },
                             { "ICN#", -16455, 0, NULL, (const char *)icn, 256 }, { "ckid", 128, 0, NULL, "Projector", 0 } };
        const ResT rc[2] = { { "PICT", 256, 0, NULL, (const char *)jp, ljpg }, { "icl4", -16455, 0, NULL, (const char *)icl4, 512 } };
        const ResT re[1] = { { "STR ", -16396, 0, NULL, "Adobe Photoshop", 0 } };
        const ResT rf[1] = { { "PICT", 256, 0, NULL, (const char *)des, ldes } };
        char data[300000];
        long ld;
        int k, attr, d0, intacts = 1, pt;
        Noeud *x;
        memset(icl8, 0x2B, sizeof icl8); memset(icn, 0xF0, sizeof icn); memset(icl4, 0x55, sizeof icl4);
        sim_ajouter(SIM_RACINE, "EPS", 1, 18);
        poser(18, noms[0], "logo.eps", "EPSF", "????", NULL, 0);
#define AVEC_FOURCHE(nom, r, nr, cre, drap) do { int a_ = poser(18, nom, "eps_ps.eps", "EPSF", cre, NULL, drap); \
            fo = fourche_faite(r, nr, &lf); sim_n[a_].d[1] = malloc((size_t)lf); memcpy(sim_n[a_].d[1], fo, (size_t)lf); sim_n[a_].lg[1] = lf; } while (0)
        AVEC_FOURCHE(noms[1], rb, 4, "8BIM", kHasCustomIcon);
        AVEC_FOURCHE(noms[2], rc, 2, "8BIM", kHasCustomIcon);
        poser(18, noms[3], "eps_dos.eps", "????", "????", NULL, 0);
        AVEC_FOURCHE(noms[4], re, 1, "8BIM", 0);
        AVEC_FOURCHE(noms[5], rf, 1, "ART5", 0);
#undef AVEC_FOURCHE
        for (k = 0; k < 6; k++) {
            x = f(18, noms[k]); av_lg[k] = x->lg[1]; av[k] = malloc((size_t)av_lg[k] + 1);
            if (av_lg[k]) memcpy(av[k], x->d[1], (size_t)av_lg[k]);
        }
        sim_reponse_eps = 1; d0 = sim_dialogues; sim_defaut = sim_annuler = 0;
        deposer_dossier("\003EPS");
        montrer("question :", sim_question);
        montrer("résumé :", sim_texte0);
        VERIFIE(sim_dialogues == d0 + 1 && sim_defaut == 1 && sim_annuler == 1 && strstr((char *)sim_question + 1, "b palette.eps"),
                "une seule question, au premier EPS à aperçu lisible (pas « a nu.eps ») ; Non par défaut (Retour) et pour Échap");
        for (k = 0; k < 6; k++) {
            x = f(18, noms[k]);
            if (!x || x->lg[1] != av_lg[k] || (av_lg[k] && memcmp(x->d[1], av[k], (size_t)av_lg[k])) || !dates(x) ||
                x->type != T("EPSF") || x->cre != T("8BIM")) intacts = 0;
        }
        VERIFIE(intacts && memes_donnees(f(18, noms[1]), "eps_ps.eps") && memes_donnees(f(18, noms[3]), "eps_dos.eps") &&
                (f(18, noms[1])->drapeaux & kHasCustomIcon) && !(f(18, noms[3])->drapeaux & kHasCustomIcon),
                "Non : fourches, données et dates intactes ; type et créateur EPSF/8BIM seulement (comme avant)");
        VERIFIE(n_icone == 0 && n_type == 3 && n_conf == 3 && n_echec == 0 && n_sans_apercu == 0,
                "compteurs : 3 types posés (DOS, ????, ART5), 3 déjà conformes, aucune icône");

        printf("13e passage (d9 : EPS, réponse Oui)\n");
        sim_reponse_eps = 2; d0 = sim_dialogues;
        sim_horloge += 3600;
        deposer_dossier("\003EPS");
        montrer("question :", sim_question);
        montrer("résumé :", sim_texte0);
        montrer("à revoir :", sim_texte1);
        VERIFIE(sim_dialogues == d0 + 1 && strstr((char *)sim_question + 1, "b palette.eps"), "posée une fois, au même EPS");
        x = f(18, noms[1]);
        VERIFIE(x && ressource(x->d[1], x->lg[1], "PICT", 256, data, &attr, NULL, &ld) && !strcmp(data, "Aper\x8Du") && attr == 0x20 &&
                ld == lpal && ressource(x->d[1], x->lg[1], "PICT", 256, NULL, NULL, data, NULL) && !memcmp(data, pal, (size_t)lpal) &&
                ressource(x->d[1], x->lg[1], "ckid", 128, NULL, NULL, data, NULL) && !strcmp(data, "Projector"),
                "Oui, aperçu en palette : PICT 256 pour XPress identique (octets, nom, attributs), autres ressources gardées");
        VERIFIE(x && !ressource(x->d[1], x->lg[1], "icl8", -16455, NULL, NULL, NULL, NULL) &&
                !ressource(x->d[1], x->lg[1], "ICN#", -16455, NULL, NULL, NULL, NULL) && cv_icone_exacte(x->d[1], (size_t)x->lg[1]) &&
                (x->drapeaux & kHasCustomIcon) && dates(x) && memes_donnees(x, "eps_ps.eps"),
                "ancienne icône de Photoshop (icl8, ICN#) remplacée par la nôtre ; PostScript et dates intacts");
        VERIFIE(x && ecart_ref(x, "eps_pal_ref.png", &pt) <= 50 && pt <= 4, "l'icône montre l'aperçu (palette)");
        x = f(18, noms[2]);
        VERIFIE(x && ressource(x->d[1], x->lg[1], "PICT", 256, NULL, NULL, data, &ld) && ld == ljpg && !memcmp(data, jp, (size_t)ljpg) &&
                !ressource(x->d[1], x->lg[1], "icl4", -16455, NULL, NULL, NULL, NULL) && cv_icone_exacte(x->d[1], (size_t)x->lg[1]) &&
                dates(x) && ecart_ref(x, "eps_jpeg_ref.png", &pt) <= 300 && pt <= 40,
                "aperçu JPEG (QuickTime) : PICT identique, icône d'après le JPEG (pas l'image de secours grise)");
        x = f(18, noms[3]);
        VERIFIE(x && cv_icone_seule(x->d[1], (size_t)x->lg[1]) && memes_donnees(x, "eps_dos.eps") && dates(x) &&
                ecart_ref(x, "eps_dos_ref.png", &pt) <= 50 && pt <= 4,
                "EPS DOS : icône d'après son TIFF, données intactes");
        VERIFIE(f(18, noms[4])->lg[1] == av_lg[4] && !memcmp(f(18, noms[4])->d[1], av[4], (size_t)av_lg[4]) &&
                f(18, noms[5])->lg[1] == av_lg[5] && !memcmp(f(18, noms[5])->d[1], av[5], (size_t)av_lg[5]) &&
                f(18, noms[0])->lg[1] == 0 && dates(f(18, noms[4])) && dates(f(18, noms[5])),
                "sans aperçu, dessin seul, « a nu.eps » : rien touché");
        rap = rapport_utf8();
        VERIFIE(n_icone == 3 && n_sans_apercu == 1 && n_echec == 1 && n_conf == 1 && rap &&
                strstr(rap, "icône : b palette.eps") && strstr(rap, "EPS sans aperçu, pas d'icône : e sans apercu.eps") &&
                strstr((char *)sim_texte1 + 1, "f dessin.eps (aper\x8Du illisible)") && strstr((char *)sim_texte0 + 1, "1 EPS sans aper\x8Du"),
                "compteurs et rapport : 3 icônes, 1 EPS sans aperçu, 1 aperçu illisible (dessin)");

        printf("14e passage (d9 : EPS déjà faits)\n");
        for (k = 0; k < 6; k++) {
            x = f(18, noms[k]); free(av[k]); av_lg[k] = x->lg[1]; av[k] = malloc((size_t)av_lg[k] + 1);
            if (av_lg[k]) memcpy(av[k], x->d[1], (size_t)av_lg[k]);
        }
        d0 = sim_dialogues;
        deposer_dossier("\003EPS");
        montrer("résumé :", sim_texte0);
        for (k = 0, intacts = 1; k < 6; k++) {
            x = f(18, noms[k]);
            if (x->lg[1] != av_lg[k] || (av_lg[k] && memcmp(x->d[1], av[k], (size_t)av_lg[k]))) intacts = 0;
        }
        VERIFIE(sim_dialogues == d0 && intacts && n_conf == 6 && n_icone == 0 && n_echec == 0,
                "dépôt suivant : pas de question, 6 déjà conformes, rien réécrit");
        for (k = 0; k < 6; k++) free(av[k]);
        free(pal); free(jp); free(des);
    }

    rap = rapport_utf8();
    printf("\n--- rapport (fin) ---\n%s\n---\n", rap ? rap + (strlen(rap) > 1400 ? strlen(rap) - 1400 : 0) : "(aucun)");
    printf(echecs_test ? "%d ÉCHEC(S)\n" : "TOUT EST BON\n", echecs_test);
    return echecs_test != 0;
}
