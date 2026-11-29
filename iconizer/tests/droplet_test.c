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

static void deposer(void)
{
    static FSSpec l[1];
    FSMakeFSSpec(-1, SIM_RACINE, (const unsigned char *)"\006Images", &l[0]);
    liste = l; n_liste = 1;
    n_conv = n_renom = n_conf = n_echec = n_type = n_icone = 0; n_autres = 0;
    echecs_len = 0; n_total = n_fait = n_dossiers = 0; arreter = false; rap_utilise = false;
    tout_traiter();
    liste = NULL; n_liste = 0;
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
    VERIFIE(n && n->lg[1] == 0 && n->drapeaux == 0x0100 && n->type == T("JPEG") && n->cre == T("ogle") &&
            memes_donnees(n, "coupe.jpg") && dates(n), "JPEG coupé : rien touché (nom, type, créateur, drapeaux, dates)");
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
    VERIFIE(n_icone == 7 && n_conv == 2 && n_echec == 2 && n_autres == 1, "compteurs : 7 icônes, 2 convertis, 2 échecs, 1 ignoré");
    VERIFIE(f(IMAGES, "webpconv-tmp01") == NULL, "aucun fichier temporaire laissé");
    rap = rapport_utf8();
    VERIFIE(rap && strstr(rap, "Disque:Images\n") && strstr(rap, "Disque:Images:Sous-dossier\n") &&
            strstr(rap, "icône, renommé, type : photo.jpg (était : photo.JPG)") &&
            strstr(rap, "converti, icône : logo.jpg (était : logo.webp)") &&
            strstr(rap, "à revoir (incomplet) : coupé.jpg") && strstr(rap, "type : scan.tif") &&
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
        VERIFIE(n_icone == 0 && n_renom == 0 && n_type == 0 && n_conf == 9 && n_echec == 2,
                "9 déjà conformes (7 images, TIFF, EPS), aucune écriture ; les 2 échecs reviennent");
        VERIFIE(sim_n[sim_trouver(SIM_RACINE, (const unsigned char *)"\006Images")].md == md_dossier,
                "dossier non redaté (rien de changé)");
    }

    /* --- 3e passage : mémoire trop juste pour décoder --------------------- */
    printf("3e passage (mémoire juste)\n");
    poser(SOUS, "grand.jpg", "grand.jpg", "JPEG", "ogle", NULL, 0);
    sim_libre_ko = 20000;                       /* 20 Mo : moins que les 2000 x 2000 x 6 octets */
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

    rap = rapport_utf8();
    printf("\n--- rapport (fin) ---\n%s\n---\n", rap ? rap + (strlen(rap) > 1400 ? strlen(rap) - 1400 : 0) : "(aucun)");
    printf(echecs_test ? "%d ÉCHEC(S)\n" : "TOUT EST BON\n", echecs_test);
    return echecs_test != 0;
}
