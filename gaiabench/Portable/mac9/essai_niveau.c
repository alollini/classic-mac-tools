/* Gaia r29 — l'essai NIVEAU (ORCHESTRE 005, 25 déc. 2026) : SSS et PP au même niveau, en vitesse comme en fiabilité.
   Le même programme tourne dans SSS (Mac OS 9), dans Classic sous PP ou Ptolemy, et sur un vrai Mac : une ligne par
   mesure, toujours le même nom, un seul nombre, plus grand = plus rapide. Outils/niveau.py compare deux journaux.
   Rien de neuf dans les mesures : les boucles du banc d'instructions (instructions.c), les essais de l'animation
   (68k, Mixed Mode, texte) et la Théière. Chaque mesure : le nombre de tours est cherché, puis le meilleur de trois
   passages de 0,2 s (le premier passage paie la traduction du code dans un émulateur). La boucle elle-même est
   comptée. Fiabilité : l'empreinte des résultats (4 096 tours) est comparée à celle du vrai G4. */
#include "commun_mac9.h"
#include "../noyau.h"
#include "../plateforme.h"
#ifndef __m68k__
#include "instructions.h"
#else
typedef struct Instr Instr;            /* GaiaBench_68k : ni banc d'instructions PowerPC, ni Mixed Mode, ni RAVE */
#define instr_preparer(t) (void)(t)
#endif

#define PASSAGE 0.2                    /* secondes */
#define CB_L 512                       /* CopyBits : image de 512 x 384, 32 bits */
#define CB_H 384

/* main_sonde_mac9.c */
int sonde_68k_pret(void);
int sonde_qd_pret(void);
unsigned long sonde_crc_68k(long n), sonde_crc_ppc(long n), sonde_mixed_mode(long n), sonde_qd_texte(long n);
double sonde_qd_texte_car(void);
/* essai_rave.c */
void rave_niveau(WindowPtr fen, double *logiciel, double *autre, char *nom);

typedef struct {
    const char *nom;                   /* ne change jamais : c'est la clé de la comparaison */
    const char *essai;                 /* son nom dans instructions.c */
    double par_tour;                   /* millions d'opérations par tour de boucle */
    const char *unite;
    unsigned long g4;                  /* empreinte du vrai G4 (Bancs/, 16 déc.) ; « indep » : calculée (IEEE exact) */
    unsigned long etat;                /* le FPSCR du G4 contenu dans cette empreinte (0 : pas de FPSCR dedans) */
} Mesure;
#ifndef __m68k__
static const Mesure PROC[] = {
    {"integer.add.chain",       "int.add",            8e-6, "Mi/s", 0x6dc077c1UL, 0},
    {"integer.add.indep",        "int.add.indep",      8e-6, "Mi/s", 0xce94f5f4UL, 0},
    {"integer.mullw.chain",     "int.mullw",          8e-6, "Mi/s", 0xb1f31a9bUL, 0},
    {"integer.divw.chain",      "int.divw",           8e-6, "Mi/s", 0xb84d8ea6UL, 0},
    {"integer.rlwinm.chain",    "int.rlwinm",         8e-6, "Mi/s", 0x4a090e98UL, 0},
    {"branch.cmpw_beq",        "br.cmpw+beq_taken",  16e-6, "Mi/s", 0x00000b0bUL, 0},
    {"call.bl_blr",            "br.bl+blr",          8e-6, "Mcalls/s", 0x00000b1bUL, 0},
    {"call.mtctr_bctr",        "br.addi+mtctr+bctr", 8e-6, "Mjumps/s", 0x00000bc7UL, 0},
    {"memory.lwz.chain",      "mem.lwz_chain",     8e-6, "Mi/s", 0x00001a7bUL, 0},
    {"memory.stfd_lfd",        "mem.stfd+lfd",      16e-6, "Mi/s", 0x6e5eea06UL, 0},
    {"fpu.fadd.chain",         "fpu.fadd",           8e-6, "Mi/s", 0x608945ebUL, 0x82064000UL},
    {"fpu.fadd.indep",          "fpu.fadd.indep",     8e-6, "Mi/s", 0x0e693137UL, 0},
    {"fpu.fmul.chain",         "fpu.fmul",           8e-6, "Mi/s", 0xbd039c2cUL, 0x82064000UL},
    {"fpu.fmul.indep",          "fpu.fmul.indep",     8e-6, "Mi/s", 0x94ba7355UL, 0},
    {"fpu.fmadd.chain",        "fpu.fmadd",          8e-6, "Mi/s", 0x44971928UL, 0x82064000UL},
    {"fpu.fmadd.indep",         "fpu.fmadd.indep",    8e-6, "Mi/s", 0xf280471eUL, 0},
    {"fpu.fmadds.chain",       "fpus.fmadds",        8e-6, "Mi/s", 0xb1328f1aUL, 0x82024000UL},
    {"fpu.fmadds.indep",        "fpus.fmadds.indep",  8e-6, "Mi/s", 0xab4e7712UL, 0},
    {"altivec.vaddfp.chain",   "av.vaddfp.nj1",      8e-6, "Mi/s", 0x9111cf75UL, 0},
    {"altivec.vmaddfp.chain",  "av.vmaddfp.nj1",     8e-6, "Mi/s", 0x730c997eUL, 0},
    {"altivec.vperm.chain",    "avi.vperm",          8e-6, "Mi/s", 0x96a120a9UL, 0},
};
#define NPROC ((int)(sizeof PROC / sizeof PROC[0]))
#define NAUTRES 9                      /* copie x 2, 68k x 2, CopyBits x 2, texte, RAVE x 2 */
#define DERNIERE (NPROC + NAUTRES - 1)  /* (les deux de RAVE ne s'annoncent qu'une fois) */
#else
#define NPROC 0
#define NAUTRES 6                      /* copie x 2, 68k, CopyBits x 2, texte */
#define DERNIERE 6
#endif

static int egaux(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* ------------------------------------------------------------------ mesure */
static double tours_par_s(unsigned long (*f)(long), const Instr *t) {
    double s, m = 0.0, t0, but;
    long n = 1;
    int r;
    for (;;) {                                                /* combien de tours pour 20 ms ? */
        if (t) instr_preparer(t);
        t0 = pf_secondes(); f(n); s = pf_secondes() - t0;
        if (s >= 0.02 || n > 200000000L) break;
        n = s < 0.002 ? n * 8 : n * 2;
    }
    but = (double)n * PASSAGE / (s > 1.0e-6 ? s : 1.0e-6);
    n = but > 2.0e9 ? 2000000000L : (but < 1.0 ? 1 : (long)but);
    for (r = 0; r < 3; r++) {
        if (t) instr_preparer(t);
        t0 = pf_secondes(); f(n); s = pf_secondes() - t0;
        if (s > 0.0 && (double)n / s > m) m = (double)n / s;
    }
    return m;
}

/* ------------------------------------------------------------------ ce qui n'est pas dans instructions.c */
static unsigned char *ca = 0, *cb = 0;                        /* deux blocs de 4 Mo */
#define GRAND 4194304L
static unsigned long copie_64k(long n) { while (n-- > 0) BlockMoveData(ca, cb, 65536); return 0; }
static unsigned long copie_4m(long n) { while (n-- > 0) BlockMoveData(ca, cb, GRAND); return 0; }
static GWorldPtr ga = 0, gb = 0;
static WindowPtr fenetre;
static Rect rImage, rEcran;
static unsigned long cb_memoire(long n) {
    CGrafPtr p;
    GDHandle g;
    GetGWorld(&p, &g);
    SetGWorld(gb, 0);
    ForeColor(blackColor); BackColor(whiteColor);
    while (n-- > 0) CopyBits(&((GrafPtr)ga)->portBits, &((GrafPtr)gb)->portBits, &rImage, &rImage, srcCopy, 0);
    SetGWorld(p, g);
    return 0;
}
static unsigned long cb_ecran(long n) {
    GrafPtr avant;
    GetPort(&avant);
    SetPort((GrafPtr)fenetre);
    ForeColor(blackColor); BackColor(whiteColor);
    while (n-- > 0) CopyBits(&((GrafPtr)ga)->portBits, &((GrafPtr)fenetre)->portBits, &rImage, &rEcran, srcCopy, 0);
    SetPort(avant);
    return 0;
}
static GWorldPtr image_neuve(void) {
    GWorldPtr g = 0;
    if (NewGWorld(&g, 32, &rImage, 0, 0, 0) != noErr) return 0;
    if (!LockPixels(GetGWorldPixMap(g))) { DisposeGWorld(g); return 0; }
    return g;
}

/* ------------------------------------------------------------------ les lignes */
static int faites, justes, fausses, etats, numero;
static void ecrire(Texte *t) { mac9_journal_ajouter(t->b, t->n); t->n = 0; }
static int annoncer(const char *nom) {                        /* à l'écran ; 0 : l'utilisateur a arrêté */
    Texte t;
    if (pf_interrompu()) return 0;
    t_init(&t, 120);
    t_ajout(&t, "Level: "); t_entier(&t, ++numero); t_ajout(&t, " of "); t_entier(&t, NPROC + NAUTRES);
    t_ajout(&t, "  "); t_ajout(&t, nom);
    pf_message(t.b);
    pf_free(t.b);
    gaia_etape(nom);
    return 1;
}
static void ligne(Texte *t, const char *nom, double v, const char *unite) {
    t_ajout(t, "LEVEL "); t_ajout(t, nom); t_ajout(t, " ");
    if (v > 0.0) { t_reel(t, v, v < 10.0 ? 3 : (v < 1000.0 ? 1 : 0)); t_ajout(t, " "); t_ligne(t, unite); faites++; }
    else t_ligne(t, "absent");
    ecrire(t);
}
typedef struct { WindowPtr fen; double logiciel, autre; char nom[64]; } Rave;
static void rave_faire(void *p) { Rave *r = (Rave *)p; rave_niveau(r->fen, &r->logiciel, &r->autre, r->nom); }
static void hexa(Texte *t, unsigned long v) {
    char s[9];
    int i;
    for (i = 7; i >= 0; i--) { s[i] = "0123456789abcdef"[v & 15]; v >>= 4; }
    s[8] = 0;
    t_ajout(t, s);
}
static void juger(Texte *t, const char *nom, unsigned long vu, unsigned long attendu) {
    if (vu == attendu) { justes++; return; }
    fausses++;
    t_ajout(t, "# WRONG: "); t_ajout(t, nom); t_ajout(t, ", fingerprint "); hexa(t, vu); t_ajout(t, " instead of "); hexa(t, attendu);
    t_ligne(t, ": the result is not the one of the real G4, the speed is worth nothing");
    ecrire(t);
}
#ifndef __m68k__
static void juger_instr(Texte *t, const Mesure *m, const Instr *x) {
    unsigned long vu, lu;
    instr_preparer(x);
    vu = x->f(4096);
    if (m->etat && vu != m->g4) {                             /* le résultat, ou seulement le FPSCR ? */
        lu = instr_fpscr();
        instr_etat = m->etat;
        instr_preparer(x);
        vu = x->f(4096);
        instr_etat = 0;
        if (vu == m->g4) {
            etats++;
            t_ajout(t, "# FPSCR: "); t_ajout(t, m->nom); t_ajout(t, ", right result, but FPSCR "); hexa(t, lu); t_ajout(t, " instead of ");
            hexa(t, m->etat); t_ligne(t, " (real G4)");
            ecrire(t);
        }
    }
    juger(t, m->nom, vu, m->g4);
}
#endif

/* L'essai. Rend le nombre de mesures faites ; « verdict » (100 caractères au moins) : une ligne du résumé. */
int niveau_essai(WindowPtr fen, char *verdict) {
    int i, j, ok68, okqd;
#ifndef __m68k__
    const Instr *liste;
    int ni = instr_liste(&liste);
#endif
    double debut = pf_secondes(), debut2 = pf_secondes2(), d, d2;
    Texte t;
    faites = justes = fausses = etats = numero = 0;
    fenetre = fen;
    SetRect(&rImage, 0, 0, CB_L, CB_H);
    rEcran = rImage;
    {
        Rect r = ((GrafPtr)fen)->portRect;
        OffsetRect(&rEcran, (short)((r.right - r.left - CB_L) / 2), (short)((r.bottom - r.top - CB_H) / 2));
    }
    t_init(&t, 1200);
    t_ligne(&t, "# LEVEL 1: best of 3 passes of 0.2 s; larger = faster; one number per line (compared by Outils/niveau.py)");
    mac9_entete(&t);
    ecrire(&t);
    /* ---- processeur */
#ifndef __m68k__
    instr_altivec = altivec;
    instr_sauver();
    for (i = 0; i < NPROC && annoncer(PROC[i].nom); i++) {
        const Instr *x = 0;
        double v = 0.0;
        for (j = 0; j < ni; j++) if (egaux(liste[j].nom, PROC[i].essai)) x = &liste[j];
        if (x && (x->fam < 3 || altivec)) {
            juger_instr(&t, &PROC[i], x);
            v = tours_par_s(x->f, x) * PROC[i].par_tour;
            instr_finir();
        }
        ligne(&t, PROC[i].nom, v, PROC[i].unite);
    }
    instr_finir();
#endif
    /* ---- copie de mémoire */
    ca = (unsigned char *)NewPtr(GRAND); cb = (unsigned char *)NewPtr(GRAND);
    if (ca && cb) for (i = 0; i < GRAND / 4; i++) { ((unsigned long *)ca)[i] = (unsigned long)i * 2654435761UL; ((unsigned long *)cb)[i] = 0; }
    if (annoncer("memory.copy_64kb")) ligne(&t, "memory.copy_64kb", ca && cb ? tours_par_s(copie_64k, 0) * 0.065536 : 0.0, "MB/s");
    if (annoncer("memory.copy_4mb")) ligne(&t, "memory.copy_4mb", ca && cb ? tours_par_s(copie_4m, 0) * 4.194304 : 0.0, "MB/s");
    if (ca) DisposePtr((Ptr)ca);
    if (cb) DisposePtr((Ptr)cb);
    ca = cb = 0;
    /* ---- 68k par le Mixed Mode */
    ok68 = sonde_68k_pret();
    if (annoncer("68k.crc32")) {
        if (ok68) juger(&t, "68k.crc32", sonde_crc_68k(3), sonde_crc_ppc(3));
        ligne(&t, "68k.crc32", ok68 ? tours_par_s(sonde_crc_68k, 0) * 4096.0e-6 : 0.0, "MB/s");
    }
#ifndef __m68k__
    if (annoncer("68k.mixed_mode")) {
        if (ok68) juger(&t, "68k.mixed_mode", sonde_mixed_mode(1000), 1000UL);
        ligne(&t, "68k.mixed_mode", ok68 ? tours_par_s(sonde_mixed_mode, 0) * 1.0e-3 : 0.0, "kcalls/s");
    }
#endif
    /* ---- QuickDraw */
    ga = image_neuve(); gb = image_neuve();
    if (ga) {                                                 /* un dégradé, pour voir ce qu'on copie */
        PixMapHandle pm = GetGWorldPixMap(ga);
        unsigned char *b = (unsigned char *)GetPixBaseAddr(pm);
        long rb = (**pm).rowBytes & 0x3FFF;
        for (i = 0; i < CB_H; i++) for (j = 0; j < CB_L; j++) ((unsigned long *)(b + (long)i * rb))[j] = ((unsigned long)(i / 2) << 16) | ((unsigned long)(j / 4) << 8) | 0x60;
    }
    if (annoncer("quickdraw.copybits_memory"))
        ligne(&t, "quickdraw.copybits_memory", ga && gb ? tours_par_s(cb_memoire, 0) * (double)CB_L * CB_H * 1.0e-6 : 0.0, "Mpixels/s");
    if (annoncer("quickdraw.copybits_screen"))
        ligne(&t, "quickdraw.copybits_screen", ga ? tours_par_s(cb_ecran, 0) * (double)CB_L * CB_H * 1.0e-6 : 0.0, "Mpixels/s");
    if (ga) DisposeGWorld(ga);
    if (gb) DisposeGWorld(gb);
    ga = gb = 0;
    okqd = sonde_qd_pret();
    if (annoncer("quickdraw.text"))
        ligne(&t, "quickdraw.text", okqd ? tours_par_s(sonde_qd_texte, 0) * sonde_qd_texte_car() * 1.0e-3 : 0.0, "kchars/s");
    /* ---- les deux horloges sont-elles d'accord ? (une horloge fausse fausserait tout) ; r30 : avant RAVE, qui peut planter */
    d = pf_secondes() - debut; d2 = pf_secondes2() - debut2;
    t_ajout(&t, "# fingerprints: "); t_entier(&t, justes); t_ajout(&t, " right, "); t_entier(&t, fausses); t_ajout(&t, fausses ? " WRONG" : " wrong");
    if (etats) { t_ajout(&t, "; FPSCR different from the G4: "); t_entier(&t, etats); }
    t_ligne(&t, "");
    t_ajout(&t, "# clocks: "); t_reel(&t, d, 2); t_ajout(&t, " s by Microseconds, "); t_reel(&t, d2, 2); t_ligne(&t, " s by TickCount");
    ecrire(&t);
    /* ---- RAVE : une seconde par moteur */
#ifndef __m68k__
    if (annoncer("rave.engine")) {
        static Rave r;
        char mots[100];
        r.fen = fen; r.logiciel = r.autre = 0.0; r.nom[0] = 0;
        if (mac9_essayer(rave_faire, &r, mots, &t)) { t_ajout(&t, "# rave: CRASHED, caught; "); t_ligne(&t, mots); }
        if (r.nom[0]) { t_ajout(&t, "# rave.engine: "); t_ligne(&t, r.nom); }
        ligne(&t, "rave.engine", r.autre, "frames/s");
        ligne(&t, "rave.apple_software", r.logiciel, "frames/s");
    }
#endif
    t_ligne(&t, numero < DERNIERE ? "# end LEVEL (STOPPED by the user: measures missing)" : "# end LEVEL");
    ecrire(&t);
    {                                                         /* l'image s'efface */
        GrafPtr avant;
        GetPort(&avant); SetPort((GrafPtr)fen);
        ForeColor(blackColor); PaintRect(&rEcran);
        SetPort(avant);
    }
    t_entier(&t, faites); t_ajout(&t, " measures; fingerprints: "); t_entier(&t, justes); t_ajout(&t, " right, ");
    t_entier(&t, fausses); t_ajout(&t, fausses ? " WRONG" : " wrong");
    if (etats) { t_ajout(&t, ", FPSCR different: "); t_entier(&t, etats); }
    if (d > 1.0 && (d2 / d > 1.02 || d2 / d < 0.98)) t_ajout(&t, "; CLOCKS DISAGREE");
    for (i = 0; i < 99 && i < t.n; i++) verdict[i] = t.b[i];
    verdict[i] = 0;
    pf_free(t.b);
    return faites;
}
