/* GaiaBench_68k — l'essai SONDE 68K : le processeur 68k calcule-t-il juste, et à quelle vitesse ? (ORCHESTRE 005, 25 déc. 2026)
   C'était l'application Sonde 68k (1 à 5) ; depuis le 29 déc. 2026, un essai parmi les autres. Elle tourne partout où tourne du code 68k de
   Mac : Basilisk II, SSS avec et sans DR ou traduction directe, Classic, un vrai Mac. Sa partie du journal garde le format de la sonde
   de SSS : ../sonde68k/compare.py la trouve tout seul dans le journal.
   Un groupe qui plante : il est noté dans SONDE68_ETAT, et sauté au lancement suivant (main_sonde_mac9.c). */
#include "../mac9/commun_mac9.h"
#include "../sonde68k/coeur68k.h"
#include "../sonde68k/vitesse68k.h"
#include "../sonde68k/fpu68k.h"

#define VERSION68 "5"
static int arrete = 0;
static void etat(const char *a, const char *b) {
    Texte t;
    t_init(&t, 300);
    t_ajout(&t, "68k Probe: "); t_ajout(&t, a); t_ajout(&t, " "); t_ajout(&t, b);
    pf_message(t.b);
    pf_free(t.b);
}

/* ------------------------------------------------------------------ ce que le cœur demande */
static const char *nomGroupe = "";
static long faits, total;
void s68_sortie(const char *t, long n) { mac9_journal_ajouter(t, n); }
/* _HWPriv, sélecteur 9 (FlushCodeCacheRange) : seulement cette plage, les traductions du reste survivent ; sinon tout */
static short plage_neuve(void *p, long n) {
    register long d0 __asm__("d0") = 9;
    register void *a0 __asm__("a0") = p;
    register long a1 __asm__("a1") = n;
    __asm__ volatile (".short 0xA098" : "+d"(d0), "+a"(a0), "+a"(a1) : : "d1", "d2", "cc", "memory");
    return (short)d0;
}
static int hwpriv = 0;                  /* _HWPriv existe */
void s68_code_neuf(void *p, long n) { if (!hwpriv || plage_neuve(p, n) != noErr) FlushCodeCache(); }
u32 s68_us(void) { return (u32)mac9_us(); }
int s68_arret(void) {
    Texte t;
    t_init(&t, 120);
    t_ajout(&t, nomGroupe); t_ajout(&t, ": "); t_entier(&t, faits); t_ajout(&t, " cases of "); t_entier(&t, total);
    etat("group", t.b);
    pf_free(t.b);
    faits += 128;
    return arrete = pf_interrompu() != 0;
}

/* ------------------------------------------------------------------ l'état */
static char sautes[200] = "";          /* « groupe,groupe, » */
static int contient(const char *liste, const char *nom) {
    int i, j;
    for (i = 0; liste[i]; ) {
        for (j = 0; nom[j] && liste[i + j] == nom[j]; j++) ;
        if (!nom[j] && liste[i + j] == ',') return 1;
        while (liste[i] && liste[i] != ',') i++;
        if (liste[i]) i++;
    }
    return 0;
}
static void sauter(const char *nom) {
    int n = 0;
    if (!nom[0] || contient(sautes, nom)) return;
    while (sautes[n]) n++;
    while (*nom && n < 198) sautes[n++] = *nom++;
    sautes[n++] = ','; sautes[n] = 0;
}
/* la ligne commence par ce mot ? la suite, ou 0. 40 : avant, une lettre et un rang, qui ne valaient que pour les mots français (vu dans Executor) */
static const char *apres(const char *l, const char *mot) { while (*mot && *l == *mot) { l++; mot++; } return *mot ? 0 : l; }
static void en_cours(const char *quoi) {
    Texte t;
    gaia_etape(quoi);
    t_init(&t, 400);
    t_ajout(&t, "under way : "); t_ligne(&t, quoi);
    if (sautes[0]) { t_ajout(&t, "skip : "); t_ligne(&t, sautes); }
    pf_ecrire(SONDE68_ETAT, t.b, t.n);
    pf_free(t.b);
}
/* l'état laissé par le lancement précédent, s'il a planté ici : ce qui était en cours, et ce qui était déjà sauté. main l'efface
   quand on recommence tout, et ne relit rien d'une autre machine (deux émulateurs peuvent avoir le même dossier partagé). */
static void etat_relire(void) {
    unsigned char *b = 0;
    long n = pf_lire(SONDE68_ETAT, &b), i = 0;
    char plante[60];
    plante[0] = 0;
    while (b && i < n) {
        char l[220];
        const char *v;
        int k = 0, j;
        while (i < n && b[i] >= 32) { if (k < 219) l[k++] = (char)b[i]; i++; }
        while (i < n && b[i] < 32) i++;
        l[k] = 0;
        if ((v = apres(l, "under way : ")) != 0) { for (j = 0; j < 59 && v[j]; j++) plante[j] = v[j]; plante[j] = 0; }
        else if ((v = apres(l, "skip : ")) != 0) { for (j = 0; j < 199 && v[j]; j++) sautes[j] = v[j]; sautes[j] = 0; }
    }
    if (b) pf_free(b);
    sauter(plante);
}

/* ------------------------------------------------------------------ les vitesses */
static void mesurer(const Vitesse *l, int n, const char *unite) {
    int i, r;
    Texte t;
    t_init(&t, 400);
    for (i = 0; i < n && !arrete; i++) {
        u32 tours = 1000, s = 0, juste = l[i].f(1000), t0, meilleur = 0xffffffffu;
        etat("speeds…", l[i].nom);
        for (;;) {                                                       /* combien de tours pour un quart de seconde ? */
            t0 = s68_us(); l[i].f(tours); s = s68_us() - t0;
            if (s >= 20000 || tours > 200000000u) break;
            tours *= s < 2000 ? 8 : 2;
        }
        tours = (u32)((double)tours * 250000.0 / (double)(s ? s : 1));
        for (r = 0; r < 3; r++) { t0 = s68_us(); l[i].f(tours); s = s68_us() - t0; if (s && s < meilleur) meilleur = s; }
        t_ajout(&t, "bm "); t_ajout(&t, l[i].nom); t_ajout(&t, " ");
        t_reel(&t, (double)l[i].instr * (double)tours / (double)meilleur, 1); t_ajout(&t, unite);
        if (l[i].octets) { t_ajout(&t, " "); t_reel(&t, (double)l[i].octets * (double)tours / (double)meilleur, 1); t_ajout(&t, " MB/s"); }
        t_ajout(&t, !l[i].attendu ? "" : juste == l[i].attendu ? " right" : " WRONG"); t_ajout(&t, "; "); t_ligne(&t, l[i].quoi);
        mac9_journal_ajouter(t.b, t.n);
        t.n = 0;
        if (pf_interrompu()) arrete = 1;
    }
    pf_free(t.b);
}
static void vitesses(void) {
    const Vitesse *l;
    int n = v68_liste(&l);
    unsigned char *m = (unsigned char *)pf_alloc(65536 + 16);
    if (!m) return;
    v68_preparer((unsigned char *)(((unsigned long)m + 15) & ~15ul));
    mesurer(l, n, " MIPS");
    pf_free(m);
}

/* ------------------------------------------------------------------ le coprocesseur (sonde 3, demande d'Alex du 25 déc.)
   Toujours une réponse au journal, « # FPU 68k : … ». Gestalt dit non : rien n'est essayé. Il dit oui : une seule addition,
   sous notre vecteur 11 (instruction 0xF... inconnue) ; elle passe : vitesse, précision, puis les cas du groupe « fpu ». */
#define ETAPE_FPU "coprocessor"
static const char *fpu_dit = "";                                         /* pour le résumé */
static void fpu_chercher(Texte *t) {
    static const char *const PUCE[4] = {"?", "68881", "68882", "the one of the 68040"};
    long v = 0;
    OSErr err = Gestalt(0x66707520 /* 'fpu ' */, &v);
    t_ajout(t, "# FPU 68k: ");
    if (err != noErr || v <= 0) {
        fpu_dit = "no coprocessor";
        t_ajout(t, "ABSENT (Gestalt 'fpu ' ");
        if (err != noErr) t_ajout(t, "unknown"); else t_ajout(t, "= 0");
        t_ligne(t, "); nothing tried");
        return;
    }
    t_ajout(t, "announced ("); t_ajout(t, v < 4 ? PUCE[v] : PUCE[0]); t_ajout(t, ", Gestalt 'fpu ' = "); t_entier(t, v); t_ajout(t, "); ");
    if (contient(sautes, ETAPE_FPU)) {
        fpu_dit = "coprocessor skipped (it crashed)";
        t_ligne(t, "CRASHED the last time; nothing tried");
        return;
    }
    en_cours(ETAPE_FPU);
    s68_fpu = f68_utilisable();
    fpu_dit = s68_fpu ? "coprocessor tried" : "coprocessor UNUSABLE";
    t_ligne(t, s68_fpu ? "USABLE (2+2+2 = 6)" : "UNUSABLE (exception, or wrong addition: announced but not there, or emulated by an extension); nothing tried");
}
static void fpu_mesurer(void) {
    const Vitesse *l;
    int n, i;
    Texte t;
    if (!s68_fpu) return;
    en_cours(ETAPE_FPU);
    n = f68_liste(&l);
    mesurer(l, n, " Mop/s");
    if (arrete) return;
    t_init(&t, 600);
    n = f68_bits();
    t_ajout(&t, "# FPU 68k precision: mantissa of "); t_entier(&t, n); t_ligne(&t, n == 64 ? " bits (right)" : " bits (WRONG: 64 on the real chip)");
    t_ajout(&t, "# FPU 68k functions at 0.75, error in last bits:");
    for (i = 0; i < f68_fonctions(); i++) {
        long m;
        const char *nom = f68_fonction(i, &m);
        t_ajout(&t, i ? ", " : " "); t_ajout(&t, nom); t_ajout(&t, " "); t_entier(&t, (m + 500) / 1000);
    }
    t_ligne(&t, "");
    mac9_journal_ajouter(t.b, t.n);
    pf_free(t.b);
}

/* ------------------------------------------------------------------ programme */
static void ligne_gestalt(Texte *t) {
    static const struct { long s; const char *nom; } S[] = {{0x70726F63, "proc"}, {0x63707574, "cput"}, {0x73797361, "sysa"}, {0x6D616368, "mach"},
        {0x73797376, "sysv"}, {0x66707520, "fpu"}, {0x6D6D7520, "mmu"}, {0x766D2020, "vm"}, {0x62626F78, "bbox"}};
    static const char h[] = "0123456789abcdef";
    int i, k;
    t_ajout(t, "# gestalt");
    for (i = 0; i < (int)(sizeof S / sizeof S[0]); i++) {
        long v = 0;
        char x[10];
        if (Gestalt(S[i].s, &v) != noErr) continue;
        t_ajout(t, " "); t_ajout(t, S[i].nom); t_ajout(t, "=");
        for (k = 0; k < 8; k++) x[k] = h[v >> (28 - 4 * k) & 15];
        x[8] = 0;
        t_ajout(t, x);
    }
    t_ligne(t, "");
}
/* L'essai. Rend le nombre de cas instables ; « verdict » (100 caractères au moins) : une ligne du résumé. */
long sonde68_essai(char *verdict) {
    Handle h;
    const S68Groupe *g;
    unsigned char *memoire;
    long instables = 0, pileBasse;
    int k, i;
    Texte t;
    volatile long *StkLowPt = (volatile long *)0x110;
    __asm__ volatile ("" : "+a"(StkLowPt));
    verdict[0] = 0; arrete = 0; faits = 0; sautes[0] = 0; s68_fpu = 0;
    hwpriv = GetOSTrapAddress(0xA098) != GetToolTrapAddress(0xA89F);     /* A89F : « trap absent » */
    h = Get1Resource('GV68', 128);
    memoire = (unsigned char *)pf_alloc(S68_MEMOIRE);
    if (h) HLock(h);
    total = h && memoire ? s68_ouvrir((const u8 *)*h, GetHandleSize(h), memoire) : 0;
    t_init(&t, 1500);
    if (total <= 0) {
        t_ajout(&t, memoire ? "FAILED: test cases damaged (copy the application again)" : "FAILED: not enough memory (256 KB)");
        goto fin;
    }
    k = s68_groupes(&g);
    etat_relire();
    en_cours("start");
    t_ligne(&t, "# ShapeShift Probe 68k " VERSION68 ".0");
    t_ligne(&t, "# 68k Probe " VERSION68 " (GaiaBench " GV_VERSION "), Espace Lollini; to be compared with compare.py (Portable/sonde68k)");
    mac9_entete(&t);
    ligne_gestalt(&t);
    fpu_chercher(&t);
    t_ajout(&t, "# caches: "); t_ligne(&t, hwpriv ? "FlushCodeCacheRange, or else FlushCodeCache" : "FlushCodeCache");
    t_ajout(&t, "# start cases="); t_entier(&t, total); t_ajout(&t, " crc=");
    { char x[9]; u32 c = s68_crc(); for (i = 0; i < 8; i++) x[i] = "0123456789abcdef"[c >> (28 - 4 * i) & 15]; x[8] = 0; t_ajout(&t, x); }
    t_ajout(&t, " passes="); t_entier(&t, 2 + S68_CHAUD); t_ligne(&t, "");
    if (sautes[0]) { t_ajout(&t, "# groups skipped (they crashed): "); t_ligne(&t, sautes); }
    mac9_journal_ajouter(t.b, t.n);
    en_cours("speeds");
    if (!contient(sautes, "speeds")) vitesses();
    if (!arrete) fpu_mesurer();
    for (i = 0; i < k && !arrete; i++) {
        long x;
        if (contient(sautes, g[i].nom)) { faits += (long)g[i].nombre; continue; }
        nomGroupe = g[i].nom;
        en_cours(nomGroupe);
        /* pendant les cas, A7 est dans un bloc à nous : le système, qui 60 fois par seconde vérifie que la pile ne touche
           pas la zone d'application, y verrait un débordement ; StkLowPt = 0 l'en dispense (comme le Thread Manager) */
        pileBasse = *StkLowPt; *StkLowPt = 0;
        x = s68_groupe(i);
        *StkLowPt = pileBasse;
        if (x > 0) instables += x;
    }
    t.n = 0;
    t_ajout(&t, "# unstable="); t_entier(&t, instables); t_ligne(&t, arrete ? "; STOPPED by the user" : "");
    t_ligne(&t, "# done");
    mac9_journal_ajouter(t.b, t.n);
    mac9_effacer(SONDE68_ETAT);
    t.n = 0;
    t_entier(&t, total); t_ajout(&t, " cases, "); t_entier(&t, instables); t_ajout(&t, instables ? " UNSTABLE; " : " unstable; "); t_ajout(&t, fpu_dit);
    if (sautes[0]) t_ajout(&t, "; some groups SKIPPED (they crashed)");
fin:
    for (i = 0; i < 99 && i < t.n; i++) verdict[i] = t.b[i];
    verdict[i] = 0;
    pf_free(t.b);
    if (h) HUnlock(h);
    if (memoire) pf_free(memoire);
    return instables;
}
