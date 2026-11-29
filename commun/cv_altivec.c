/* cv_altivec.c - bloc 8x8 du JPEG par AltiVec (G4, G5) : conversion des
 * couleurs, DCT et quantification, 4 valeurs à la fois.
 *
 * Résultat identique à la version C, au bit près : mêmes opérations, dans
 * le même ordre, en simple précision. AltiVec n'a pas de multiplication
 * seule : a*b s'écrit vec_madd(a, b, -0.0), arrondi une seule fois comme
 * une multiplication ordinaire.
 *
 * Règles de Mac OS 9 pour AltiVec, respectées par cv_av_debut/cv_av_fin :
 *   - VRSAVE dit au système quels registres vectoriels sauver en cas
 *     d'interruption : tous, le temps du calcul ;
 *   - v20 à v31 appartiennent à l'appelant : sauvés puis rendus ;
 *   - mode « Java » de VSCR : nombres dénormalisés traités selon IEEE.
 * Fusions (vmrgh*, vmrgl*) écrites en asm, résultat toujours dans un
 * registre distinct des deux sources (contrainte « =&v ») : l'émulateur de
 * SheepShaver (Kheperix, macemu) calcule une fusion élément par élément en
 * écrivant déjà dans la destination ; si la destination est aussi une
 * source (gcc produisait « vmrghh v10,v9,v10 »), il relit des valeurs
 * déjà écrasées : 4 pixels sur 16 à zéro, grille de points dans le JPEG.
 * Un vrai G4 ou G5 n'a pas ce défaut. Constaté le 28 novembre 2026.
 * La pile de Mac OS 9 n'est alignée que sur 8 octets, AltiVec en veut 16 :
 * cv_jpeg_bloc_av descend un peu la pile et l'aligne avant d'appeler le
 * calcul (cv_av_interne), puis la rétablit. Les données passent par des
 * tampons statiques alignés sur 16, vérifiés au départ.
 */
#include <altivec.h>
#include "cv_jpeg.h"

typedef vector float vf;

static vector unsigned char sauve[12] __attribute__((aligned(16)));
static vector unsigned short vscr_avant __attribute__((aligned(16)));
static unsigned long vrsave_avant;

/* tampons de travail */
static float P[3][64]   __attribute__((aligned(16)));    /* Y, U, V */
static float T[64]      __attribute__((aligned(16)));    /* transposé */
static int   Q[64]      __attribute__((aligned(16)));    /* coefficients quantifiés */
/* Toutes les constantes vectorielles viennent d'ici (alignement vérifié),
 * jamais d'une table créée par le compilateur. */
static float K[16] __attribute__((aligned(16))) = {
    0.707106781f, 0.382683433f, 0.541196100f, 1.306562965f,      /* DCT */
    0.29900f, 0.58700f, 0.11400f, 128.0f,                         /* Y */
    -0.16874f, 0.33126f, 0.50000f, 0.41869f,                      /* U, V */
    0.08131f, -0.0f, 0.5f, -0.5f };                               /* V, -0, ±0,5 */
static unsigned int NJ[4] __attribute__((aligned(16))) = { 0, 0, 0, 0x00010000 };

int cv_av_debut(void)
{
    if (((unsigned long)sauve | (unsigned long)P | (unsigned long)T | (unsigned long)Q |
         (unsigned long)K | (unsigned long)NJ | (unsigned long)&vscr_avant) & 15) return 0;
    __asm__ volatile ("mfspr %0,256" : "=r" (vrsave_avant));
    __asm__ volatile ("mtspr 256,%0" : : "r" (0xFFFFFFFFUL));
    __asm__ volatile (
        "li 0,0\n\t"   "stvx 20,%0,0\n\t"
        "li 0,16\n\t"  "stvx 21,%0,0\n\t"
        "li 0,32\n\t"  "stvx 22,%0,0\n\t"
        "li 0,48\n\t"  "stvx 23,%0,0\n\t"
        "li 0,64\n\t"  "stvx 24,%0,0\n\t"
        "li 0,80\n\t"  "stvx 25,%0,0\n\t"
        "li 0,96\n\t"  "stvx 26,%0,0\n\t"
        "li 0,112\n\t" "stvx 27,%0,0\n\t"
        "li 0,128\n\t" "stvx 28,%0,0\n\t"
        "li 0,144\n\t" "stvx 29,%0,0\n\t"
        "li 0,160\n\t" "stvx 30,%0,0\n\t"
        "li 0,176\n\t" "stvx 31,%0,0"
        : : "b" (sauve) : "r0", "memory");
    /* VSCR gardé, puis NJ = 0 : nombres dénormalisés selon IEEE */
    __asm__ volatile ("mfvscr 0\n\t" "stvx 0,0,%0\n\t" "lvx 1,0,%1\n\t" "vandc 0,0,1\n\t" "mtvscr 0"
                      : : "b" (&vscr_avant), "b" (NJ) : "v0", "v1", "memory");
    return 1;
}

void cv_av_fin(void)
{
    __asm__ volatile ("lvx 0,0,%0\n\t" "mtvscr 0" : : "b" (&vscr_avant) : "v0", "memory");
    __asm__ volatile (
        "li 0,0\n\t"   "lvx 20,%0,0\n\t"
        "li 0,16\n\t"  "lvx 21,%0,0\n\t"
        "li 0,32\n\t"  "lvx 22,%0,0\n\t"
        "li 0,48\n\t"  "lvx 23,%0,0\n\t"
        "li 0,64\n\t"  "lvx 24,%0,0\n\t"
        "li 0,80\n\t"  "lvx 25,%0,0\n\t"
        "li 0,96\n\t"  "lvx 26,%0,0\n\t"
        "li 0,112\n\t" "lvx 27,%0,0\n\t"
        "li 0,128\n\t" "lvx 28,%0,0\n\t"
        "li 0,144\n\t" "lvx 29,%0,0\n\t"
        "li 0,160\n\t" "lvx 30,%0,0\n\t"
        "li 0,176\n\t" "lvx 31,%0,0"
        : : "b" (sauve) : "r0", "memory");
    __asm__ volatile ("mtspr 256,%0" : : "r" (vrsave_avant));
}

/* a*b arrondi une fois, comme en C */
#define MUL(a, b) vec_madd((a), (b), mz)

/* Chargement opaque : le compilateur ne voit pas le contenu de K, il ne
 * peut donc pas reconstruire les constantes autrement (par la pile). */
static inline vf charger(const float *p, int octets)
{
    vf v;
    __asm__ ("lvx %0,%1,%2" : "=v" (v) : "b" (p), "r" (octets) : "memory");
    return v;
}

/* Diffusion d'un élément : vspltw écrit directement (vec_splat passe par
 * la pile avec ce compilateur) */
#define ECLATER(v, n) ({ vf r_; __asm__ ("vspltw %0,%1,%2" : "=v" (r_) : "v" (v), "n" (n)); r_; })

/* Fusion : destination toujours distincte des sources (voir l'en-tête) */
#define FUSION(ins, T, a, b) ({ T r_; \
    __asm__ (ins " %0,%1,%2" : "=&v" (r_) : "v" (a), "v" (b)); r_; })
typedef vector unsigned char vu8;

/* 4 octets de src (à partir de l'octet 4k du vecteur o) -> 4 flottants exacts */
static inline vf quatre(vector unsigned char o, int k)
{
    const vector unsigned char zc = vec_splat_u8(0);
    const vector unsigned short zs = vec_splat_u16(0);
    vector unsigned short h = (vector unsigned short)(k < 2 ? FUSION("vmrghb", vu8, zc, o) : FUSION("vmrglb", vu8, zc, o));
    vector unsigned int m = (vector unsigned int)((k & 1) ? FUSION("vmrglh", vu8, zs, h) : FUSION("vmrghh", vu8, zs, h));
    return vec_ctf(m, 0);
}

/* Couleurs : formules et ordre exact de stb_image_write */
static void couleurs(const unsigned char *rr, const unsigned char *gg, const unsigned char *bb)
{
    const vf k1 = charger(K, 16), k2 = charger(K, 32), k3 = charger(K, 48);
    const vf mz = ECLATER(k3, 1);
    const vf cyr = ECLATER(k1, 0), cyg = ECLATER(k1, 1), cyb = ECLATER(k1, 2), c128 = ECLATER(k1, 3);
    const vf cur = ECLATER(k2, 0), cug = ECLATER(k2, 1), c05 = ECLATER(k2, 2), cvg = ECLATER(k2, 3);
    const vf cvb = ECLATER(k3, 0);
    int i, k;
    for (i = 0; i < 4; i++) {
        vector unsigned char ro = vec_ld(i * 16, rr), go = vec_ld(i * 16, gg), bo = vec_ld(i * 16, bb);
        for (k = 0; k < 4; k++) {
            vf r = quatre(ro, k), g = quatre(go, k), b = quatre(bo, k);
            int o = (i * 16 + k * 4) * 4;            /* octets */
            /* Y = ((0,299 r + 0,587 g) + 0,114 b) - 128 */
            vec_st(vec_sub(vec_add(vec_add(MUL(cyr, r), MUL(cyg, g)), MUL(cyb, b)), c128), o, P[0]);
            /* U = ((-0,16874 r) - 0,33126 g) + 0,5 b */
            vec_st(vec_add(vec_sub(MUL(cur, r), MUL(cug, g)), MUL(c05, b)), o, P[1]);
            /* V = ((0,5 r) - 0,41869 g) - 0,08131 b */
            vec_st(vec_sub(vec_sub(MUL(c05, r), MUL(cvg, g)), MUL(cvb, b)), o, P[2]);
        }
    }
}

/* DCT 8 points sur 4 colonnes à la fois : d[0..7] lus et écrits à l'adresse
 * base + k*32 octets, même suite d'opérations que stbiw__jpg_DCT */
static void dct8(float *base)
{
    const vf k0 = charger(K, 0), mz = ECLATER(charger(K, 48), 1);
    const vf c707 = ECLATER(k0, 0), c382 = ECLATER(k0, 1);
    const vf c541 = ECLATER(k0, 2), c1306 = ECLATER(k0, 3);
    vf d0 = vec_ld(0, base), d1 = vec_ld(32, base), d2 = vec_ld(64, base), d3 = vec_ld(96, base);
    vf d4 = vec_ld(128, base), d5 = vec_ld(160, base), d6 = vec_ld(192, base), d7 = vec_ld(224, base);
    vf tmp0 = vec_add(d0, d7), tmp7 = vec_sub(d0, d7), tmp1 = vec_add(d1, d6), tmp6 = vec_sub(d1, d6);
    vf tmp2 = vec_add(d2, d5), tmp5 = vec_sub(d2, d5), tmp3 = vec_add(d3, d4), tmp4 = vec_sub(d3, d4);
    vf tmp10 = vec_add(tmp0, tmp3), tmp13 = vec_sub(tmp0, tmp3), tmp11 = vec_add(tmp1, tmp2), tmp12 = vec_sub(tmp1, tmp2);
    vf z1, z2, z3, z4, z5, z11, z13;
    vec_st(vec_add(tmp10, tmp11), 0, base);
    vec_st(vec_sub(tmp10, tmp11), 128, base);
    z1 = MUL(vec_add(tmp12, tmp13), c707);
    vec_st(vec_add(tmp13, z1), 64, base);
    vec_st(vec_sub(tmp13, z1), 192, base);
    tmp10 = vec_add(tmp4, tmp5);
    tmp11 = vec_add(tmp5, tmp6);
    tmp12 = vec_add(tmp6, tmp7);
    z5 = MUL(vec_sub(tmp10, tmp12), c382);
    z2 = vec_add(MUL(tmp10, c541), z5);
    z4 = vec_add(MUL(tmp12, c1306), z5);
    z3 = MUL(tmp11, c707);
    z11 = vec_add(tmp7, z3);
    z13 = vec_sub(tmp7, z3);
    vec_st(vec_add(z13, z2), 160, base);
    vec_st(vec_sub(z13, z2), 96, base);
    vec_st(vec_add(z11, z4), 32, base);
    vec_st(vec_sub(z11, z4), 224, base);
}

/* Transposition 8x8 de src vers dst (par blocs de 4x4) */
static void transposer(const float *src, float *dst)
{
    int a, b;
    for (a = 0; a < 2; a++)
        for (b = 0; b < 2; b++) {
            const float *s = src + a * 32 + b * 4;     /* lignes 4a..4a+3, colonnes 4b..4b+3 */
            float *d = dst + b * 32 + a * 4;
            vf r0 = vec_ld(0, s), r1 = vec_ld(32, s), r2 = vec_ld(64, s), r3 = vec_ld(96, s);
            vf t0 = FUSION("vmrghw", vf, r0, r2), t1 = FUSION("vmrghw", vf, r1, r3);
            vf t2 = FUSION("vmrglw", vf, r0, r2), t3 = FUSION("vmrglw", vf, r1, r3);
            vec_st(FUSION("vmrghw", vf, t0, t1), 0, d);
            vec_st(FUSION("vmrglw", vf, t0, t1), 32, d);
            vec_st(FUSION("vmrghw", vf, t2, t3), 64, d);
            vec_st(FUSION("vmrglw", vf, t2, t3), 96, d);
        }
}

/* Quantification et ordre zigzag */
static void quantifier(const float *C, const float *fd, int *DU)
{
    /* constantes prises ici, après les appels : aucune valeur vectorielle ne
     * survit à un appel de fonction (elle passerait par la pile) */
    const vf k3 = charger(K, 48);
    const vf mz = ECLATER(k3, 1), demi = ECLATER(k3, 2), mdemi = ECLATER(k3, 3);
    const vf zero = (vf)vec_splat_u32(0);
    int j;
    for (j = 0; j < 64; j += 4) {
        vf v = MUL(vec_ld(j * 4, C), vec_ld(j * 4, fd));
        /* (int)(v < 0 ? v - 0,5 : v + 0,5), troncature vers zéro */
        vf t = vec_add(v, vec_sel(demi, mdemi, vec_cmplt(v, zero)));
        vec_st(vec_cts(t, 0), j * 4, Q);
    }
    for (j = 0; j < 64; ++j) DU[cv_jpeg_zigzag[j]] = Q[j];
}

static void plan(float *C, const float *fd, int *DU)
{
    transposer(C, T);                 /* lignes de C = colonnes de T */
    dct8(T); dct8(T + 4);             /* DCT de chaque ligne de C */
    transposer(T, C);
    dct8(C); dct8(C + 4);             /* puis de chaque colonne */
    quantifier(C, fd, DU);
}

/* Le calcul, appelé sur une pile alignée sur 16 */
static struct {
    const unsigned char *r, *g, *b; const float *fy, *fuv; int *dy, *du, *dv;
} A;

void cv_av_interne(void) __attribute__((noinline, used));
void cv_av_interne(void)
{
    couleurs(A.r, A.g, A.b);
    plan(P[0], A.fy, A.dy);
    plan(P[1], A.fuv, A.du);
    plan(P[2], A.fuv, A.dv);
}

#ifdef __ELF__
#define APPEL "bl cv_av_interne\n\t"           /* essais sous Linux (qemu-ppc) */
#else
#define APPEL "bl .cv_av_interne\n\tnop\n\t" /* Mac OS (XCOFF puis PEF) */
#endif

void cv_jpeg_bloc_av(const unsigned char *r, const unsigned char *g, const unsigned char *b,
                     const float *fd_y, const float *fd_uv, int *du_y, int *du_u, int *du_v)
{
    A.r = r; A.g = g; A.b = b; A.fy = fd_y; A.fuv = fd_uv; A.dy = du_y; A.du = du_u; A.dv = du_v;
    /* pile descendue de 512 octets (au-delà de la zone rouge de 220 octets
     * de l'appelant), alignée sur 16, chaînée à l'ancienne ; puis rétablie */
    __asm__ volatile (
        "mr 11,1\n\t"
        "addi 12,1,-512\n\t"
        "rlwinm 12,12,0,0,27\n\t"
        "stw 11,0(12)\n\t"
        "mr 1,12\n\t"
        APPEL
        "lwz 1,0(1)"
        : : : "r0", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12",
              "lr", "ctr", "cr0", "cr1", "cr5", "cr6", "cr7", "xer",
              "fr0", "fr1", "fr2", "fr3", "fr4", "fr5", "fr6", "fr7", "fr8", "fr9", "fr10", "fr11", "fr12", "fr13",
              "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v8", "v9", "v10", "v11", "v12", "v13",
              "v14", "v15", "v16", "v17", "v18", "v19", "memory");
}
