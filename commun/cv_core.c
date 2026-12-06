/* cv_core.c - coeur commun du convertisseur WebP (voir cv_core.h).
 * Pas d'accès disque ici : uniquement de la mémoire, pour que le même code
 * serve sous Linux, macOS et Mac OS 9.
 */
#include <stdlib.h>
#include <string.h>
#include "cv_core.h"
#include "cv_jpeg.h"
#include "webp/decode.h"
#include "webp/demux.h"

/* Mémoire : par défaut malloc ; l'enveloppe Mac OS 9 fournit les siennes
 * (CV_MEM_EXTERNE). stb passe aussi par elles. */
#ifndef CV_MEM_EXTERNE
void *cv_mem_malloc(size_t n)            { return malloc(n ? n : 1); }
void *cv_mem_calloc(size_t n, size_t m)  { return calloc(n ? n : 1, m ? m : 1); }
void *cv_mem_realloc(void *p, size_t n)  { return realloc(p, n ? n : 1); }
void  cv_mem_free(void *p)               { free(p); }
#endif

/* stb : seulement ce qui sert (lecture PNG/JPG pour vérifier, écriture PNG/JPG) */
#define STBI_MALLOC(n)      cv_mem_malloc(n)
#define STBI_REALLOC(p, n)  cv_mem_realloc(p, n)
#define STBI_FREE(p)        cv_mem_free(p)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#ifdef CV_AVEC_GIF            /* Plume : vignettes GIF de Wikimedia */
#define STBI_ONLY_GIF
#endif
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "stb_image.h"

#define STBIW_MALLOC(n)     cv_mem_malloc(n)
#define STBIW_REALLOC(p, n) cv_mem_realloc(p, n)
#define STBIW_FREE(p)       cv_mem_free(p)
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

#include "cv_macroman_tab.h"

/* ------------------------------------------------------------------------ */
/* Détection par signature                                                  */

static unsigned long be32(const unsigned char *p)
{
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) |
           ((unsigned long)p[2] << 8)  |  (unsigned long)p[3];
}

int cv_detect(const unsigned char *b, size_t n)
{
    if (n >= 12 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WEBP", 4))
        return CV_WEBP;
    if (n >= 16 && !memcmp(b + 4, "ftyp", 4)) {
        /* marque principale (octet 8) puis marques compatibles (16, 20...) */
        size_t box = (size_t)be32(b), i;
        if (box > n) box = n;
        if (box > 64) box = 64;
        if (!memcmp(b + 8, "avif", 4) || !memcmp(b + 8, "avis", 4)) return CV_AVIF;
        for (i = 16; i + 4 <= box; i += 4)
            if (!memcmp(b + i, "avif", 4) || !memcmp(b + i, "avis", 4)) return CV_AVIF;
    }
    if (n >= 8 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8))
        return CV_PNG;
    if (n >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
        return CV_JPEG;
    if (n >= 6 && (!memcmp(b, "GIF87a", 6) || !memcmp(b, "GIF89a", 6)))
        return CV_GIF;
    if (n >= 4 && (!memcmp(b, "II*\0", 4) || !memcmp(b, "MM\0*", 4)))
        return CV_TIFF;
    if (n >= 4 && b[0] == 0xC5 && b[1] == 0xD0 && b[2] == 0xD3 && b[3] == 0xC6)
        return CV_EPS;                                   /* EPS binaire (PC) */
    if (n >= 10 && !memcmp(b, "%!PS-Adobe", 10)) {       /* EPS : « EPSF » sur la 1re ligne */
        size_t i;
        for (i = 10; i + 4 <= n && b[i] != '\r' && b[i] != '\n'; i++)
            if (!memcmp(b + i, "EPSF", 4)) return CV_EPS;
    }
    return CV_NONE;
}

int cv_format_accepte(int type, const char **ext, const char **type_mac)
{
    switch (type) {
    case CV_JPEG: *ext = "jpg"; *type_mac = "JPEG"; return 1;
    case CV_PNG:  *ext = "png"; *type_mac = "PNGf"; return 1;
    case CV_GIF:  *ext = "gif"; *type_mac = "GIFf"; return 1;
    case CV_TIFF: *ext = "tif"; *type_mac = "TIFF"; return 1;
    case CV_EPS:  *ext = "eps"; *type_mac = "EPSF"; return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------------ */
/* Profil ICC : on ne garde qu'un profil qui en a l'air (taille, « acsp »)   */

static void garder_icc(cv_image *img, const unsigned char *p, size_t n)
{
    if (n < 132 || n > (size_t)16 * 1024 * 1024 || memcmp(p + 36, "acsp", 4)) return;
    img->icc = (unsigned char *)cv_mem_malloc(n);
    if (!img->icc) return;
    memcpy(img->icc, p, n);
    img->icc_len = n;
}

/* Profil iCCP d'un PNG (cas AVIF -> PNG fabriqué par sips) */
static void icc_depuis_png(cv_image *img, const unsigned char *b, size_t n)
{
    size_t pos = 8;
    while (pos + 12 <= n) {
        size_t len = (size_t)be32(b + pos);
        const unsigned char *type = b + pos + 4, *data = b + pos + 8;
        if (len > n - pos - 12) return;
        if (!memcmp(type, "iCCP", 4)) {
            size_t k = 0;
            while (k < len && data[k]) k++;          /* nom du profil */
            if (k + 2 < len && data[k + 1] == 0) {   /* méthode 0 = zlib */
                int out_len = 0;
                char *icc = stbi_zlib_decode_malloc((const char *)data + k + 2,
                                                    (int)(len - k - 2), &out_len);
                if (icc) { garder_icc(img, (unsigned char *)icc, (size_t)out_len); cv_mem_free(icc); }
            }
            return;
        }
        if (!memcmp(type, "IDAT", 4)) return;        /* iCCP est toujours avant */
        pos += len + 12;
    }
}

/* ------------------------------------------------------------------------ */
/* Décodage                                                                 */

static void chercher_alpha(cv_image *img)
{
    size_t i, n = (size_t)img->w * img->h * 4;
    img->alpha = 0;
    if (img->comp != 4) return;
    for (i = 3; i < n; i += 4)
        if (img->px[i] != 255) { img->alpha = 1; return; }
}

int cv_webp_infos(const unsigned char *buf, size_t len, cv_infos *inf)
{
    WebPBitstreamFeatures f;
    if (WebPGetFeatures(buf, len, &f) != VP8_STATUS_OK) return CV_ERREUR;
    inf->w = f.width;
    inf->h = f.height;
    inf->alpha_possible = f.has_alpha;
    inf->sans_perte = (f.format == 2);
    inf->anime = f.has_animation;
    return 0;
}

/* Besoins en Ko : pixels * octets par pixel, plus le fichier et 1 Mo de marge.
 * w*h <= 16383*16383 : les produits tiennent en 32 bits jusqu'à 15 octets/pixel. */
static unsigned long ko(int w, int h, unsigned long octets_par_pixel, size_t fichier)
{
    unsigned long px = (unsigned long)w * (unsigned long)h;
    return px * octets_par_pixel / 1024 + (unsigned long)(fichier / 1024) + 1024;
}

unsigned long cv_besoin_decodage(const cv_infos *inf, size_t len)
{
    unsigned long opp;
    if (inf->anime) opp = 12;                        /* deux toiles de libwebp + notre copie */
    else {
        opp = inf->alpha_possible ? 4 : 3;           /* notre image */
        if (inf->sans_perte) opp += 4;               /* image interne du décodeur sans perte */
        else if (inf->alpha_possible) opp += 2;      /* plan alpha */
    }
    return ko(inf->w, inf->h, opp, len);
}

unsigned long cv_besoin_encodage(int w, int h, int as_png)
{
    /* PNG : image, copie filtrée, données compressées ; JPG : l'image seule */
    return ko(w, h, as_png ? 11 : 4, 0);
}

unsigned long cv_besoin_verification(int w, int h, int as_png, size_t len)
{
    /* stb : composantes + image (JPG) ; données brutes + image (PNG) */
    return ko(w, h, as_png ? 9 : 6, as_png ? len * 2 : len);
}

static void lire_icc(const unsigned char *buf, size_t len, cv_image *img)
{
    WebPData wd;
    WebPDemuxer *dmx;
    WebPChunkIterator it;
    /* profil annoncé dans l'en-tête étendu « VP8X » (drapeau 0x20) */
    if (len < 21 || memcmp(buf + 12, "VP8X", 4) || !(buf[20] & 0x20)) return;
    wd.bytes = buf; wd.size = len;
    dmx = WebPDemux(&wd);
    if (!dmx) return;
    if (WebPDemuxGetChunk(dmx, "ICCP", 1, &it)) {
        garder_icc(img, it.chunk.bytes, it.chunk.size);
        WebPDemuxReleaseChunkIterator(&it);
    }
    WebPDemuxDelete(dmx);
}

/* Animation : 1re image, par le décodeur d'animations (deux toiles internes) */
static int decoder_anime(const unsigned char *buf, size_t len, cv_image *img)
{
    WebPData wd;
    WebPAnimDecoderOptions opt;
    WebPAnimDecoder *dec;
    WebPAnimInfo info;
    uint8_t *frame;
    int ts;
    size_t taille;

    wd.bytes = buf; wd.size = len;
    if (!WebPAnimDecoderOptionsInit(&opt)) return CV_ERREUR;
    opt.color_mode = MODE_RGBA;   /* non prémultiplié */
    opt.use_threads = 0;
    dec = WebPAnimDecoderNew(&wd, &opt);
    if (!dec) return CV_MEMOIRE;  /* l'en-tête a déjà été lu : c'est la mémoire */
    if (!WebPAnimDecoderGetInfo(dec, &info) || !WebPAnimDecoderGetNext(dec, &frame, &ts)) {
        WebPAnimDecoderDelete(dec);
        return CV_ERREUR;
    }
    img->w = (int)info.canvas_width;
    img->h = (int)info.canvas_height;
    img->comp = 4;
    taille = (size_t)img->w * img->h * 4;
    img->px = (unsigned char *)cv_mem_malloc(taille);
    if (!img->px) { WebPAnimDecoderDelete(dec); return CV_MEMOIRE; }
    memcpy(img->px, frame, taille);
    WebPAnimDecoderDelete(dec);
    return 0;
}

/* Image fixe : décodée directement dans notre tampon, sans copie
 * (RGB 3 octets/pixel si pas de couche alpha, sinon RGBA) */
static int decoder_webp(const unsigned char *buf, size_t len, cv_image *img)
{
    WebPDecoderConfig cfg;
    VP8StatusCode st;
    size_t taille;

    if (!WebPInitDecoderConfig(&cfg)) return CV_ERREUR;
    if (WebPGetFeatures(buf, len, &cfg.input) != VP8_STATUS_OK) return CV_ERREUR;
    if (cfg.input.has_animation) {
        int r = decoder_anime(buf, len, img);
        if (!r) lire_icc(buf, len, img);
        return r;
    }
    img->w = cfg.input.width;
    img->h = cfg.input.height;
    img->comp = cfg.input.has_alpha ? 4 : 3;
    taille = (size_t)img->w * img->h * img->comp;
    img->px = (unsigned char *)cv_mem_malloc(taille);
    if (!img->px) return CV_MEMOIRE;

    cfg.output.colorspace = img->comp == 4 ? MODE_RGBA : MODE_RGB;   /* non prémultiplié */
    cfg.output.is_external_memory = 1;
    cfg.output.u.RGBA.rgba = img->px;
    cfg.output.u.RGBA.stride = img->w * img->comp;
    cfg.output.u.RGBA.size = taille;
    cfg.options.use_threads = 0;
    st = WebPDecode(buf, len, &cfg);
    WebPFreeDecBuffer(&cfg.output);       /* mémoire externe : rien n'est libéré */
    if (st == VP8_STATUS_OUT_OF_MEMORY) return CV_MEMOIRE;
    if (st != VP8_STATUS_OK) return CV_ERREUR;
    lire_icc(buf, len, img);
    return 0;
}

static int manque_memoire_stb(void)
{
    const char *r = stbi_failure_reason();
    return r && !strcmp(r, "outofmem");
}

int cv_decode(const unsigned char *buf, size_t len, int type, cv_image *img)
{
    int r = CV_ERREUR;
    memset(img, 0, sizeof *img);
    if (type == CV_WEBP) {
        r = decoder_webp(buf, len, img);
    } else if ((type == CV_PNG || type == CV_JPEG || type == CV_GIF) && len <= 0x7FFFFFFF) {
        int comp;              /* JPEG, GIF (1re image) : vignettes de Plume, icônes */
        img->comp = type == CV_JPEG ? 3 : 4;     /* JPEG : jamais de transparence */
        img->px = stbi_load_from_memory(buf, (int)len, &img->w, &img->h, &comp, img->comp);
        if (img->px) { if (type == CV_PNG) icc_depuis_png(img, buf, len); r = 0; }
        else r = manque_memoire_stb() ? CV_MEMOIRE : CV_ERREUR;
    }
    if (r) { cv_free(img); return r; }
    chercher_alpha(img);
    return 0;
}

int cv_decode_tronque(const unsigned char *buf, size_t len, int type, cv_image *img, long *manque)
{
    int r;
    *manque = -1;
    memset(img, 0, sizeof *img);
    if (type != CV_JPEG) return CV_ERREUR;
    stbi_jpeg_tolerant = 1;
    r = cv_decode(buf, len, type, img);
    stbi_jpeg_tolerant = 0;
    if (r) return r;
    *manque = stbi_jpeg_eof_ligne;
    return 0;
}

int cv_huitieme(int type, int w, int h)
{
    return type == CV_JPEG && (w > h ? w : h) >= CV_HUITIEME_MIN;
}

int cv_decode_icone(const unsigned char *buf, size_t len, int type, cv_image *img, long *manque)
{
    int w = 0, h = 0, r, huit;
    huit = !cv_dimensions(buf, len, &w, &h) && cv_huitieme(type, w, h);
    stbi_jpeg_huitieme = huit;
    r = cv_decode_tronque(buf, len, type, img, manque);
    stbi_jpeg_huitieme = 0;
    if (!r && huit && *manque >= 0) *manque = *manque >= h ? img->h : *manque / 8;   /* lignes de l'image au 1/8 */
    return r;
}

unsigned long cv_besoin_icone(int type, int w, int h, size_t len)
{
    /* au 1/8 : composantes, coefficients (progressif), image : 12 octets par pixel réduit */
    if (cv_huitieme(type, w, h)) return ko((w + 7) / 8, (h + 7) / 8, 12, len);
    return cv_besoin_verification(w, h, type != CV_JPEG, len);
}

int cv_dimensions(const unsigned char *buf, size_t len, int *w, int *h)
{
    int comp;
    if (len > 0x7FFFFFFF || !stbi_info_from_memory(buf, (int)len, w, h, &comp)) return CV_ERREUR;
    return 0;
}

void cv_free(cv_image *img)
{
    cv_mem_free(img->px);    /* stb et nous allouons tous deux par cv_mem_malloc */
    cv_mem_free(img->icc);
    memset(img, 0, sizeof *img);
}

/* ------------------------------------------------------------------------ */
/* CRC-32 (table de 1 Ko calculée au premier usage)                         */

static unsigned long crc_table[256];
static int crc_pret = 0;

unsigned long cv_crc32(unsigned long c, const unsigned char *p, size_t n)
{
    size_t i;
    if (!crc_pret) {
        unsigned long k, v;
        int b;
        for (k = 0; k < 256; k++) {
            v = k;
            for (b = 0; b < 8; b++) v = (v >> 1) ^ (0xEDB88320UL & (0UL - (v & 1)));
            crc_table[k] = v;
        }
        crc_pret = 1;
    }
    for (i = 0; i < n; i++)
        c = crc_table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c & 0xFFFFFFFFUL;
}

static void poser32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);  p[3] = (unsigned char)v;
}

/* ------------------------------------------------------------------------ */
/* Encodage au fil de l'eau                                                 */

enum { DIRECT = 0, ATTENTE = 1 };       /* ATTENTE : on garde le début pour y glisser le profil */
#define RENONCER ((size_t)-1)

static void sortir(cv_sortie *s, const unsigned char *p, size_t n)
{
    if (s->err || !n) return;
    s->crc = cv_crc32(s->crc, p, n);
    s->total += (unsigned long)n;
    if (s->ecrire(s, p, n)) s->err = 1;
}

/* Où insérer le profil : PNG juste après IHDR (octet 33) ; JPG après
 * APP0/JFIF, sinon après SOI. 0 = pas encore connu. */
static size_t position_icc(const cv_sortie *s)
{
    const unsigned char *t = s->tete;
    if (s->png) {
        if (s->ntete < 16) return 0;
        return memcmp(t + 12, "IHDR", 4) ? RENONCER : 33;
    }
    if (s->ntete < 4) return 0;
    if (t[2] != 0xFF || t[3] != 0xE0) return 2;
    if (s->ntete < 6) return 0;
    {
        size_t pos = 4 + ((size_t)t[4] << 8 | t[5]);
        return pos <= sizeof s->tete ? pos : RENONCER;
    }
}

/* PNG : bloc iCCP ; JPG : segments APP2 « ICC_PROFILE » de 65519 octets au plus */
static void sortir_icc(cv_sortie *s)
{
    const cv_image *img = s->img;
    if (s->png) {
        int zlen = 0;
        unsigned char h[13], c[4], *z;
        unsigned long crc;
        z = stbi_zlib_compress(img->icc, (int)img->icc_len, &zlen, 8);
        if (!z) return;                              /* sans profil plutôt qu'un échec */
        poser32(h, 5UL + (unsigned long)zlen);
        memcpy(h + 4, "iCCPICC\0\0", 9);             /* type, nom « ICC », méthode 0 */
        crc = cv_crc32(CV_CRC_DEPART, h + 4, 9);
        crc = cv_crc32(crc, z, (size_t)zlen);
        poser32(c, crc ^ 0xFFFFFFFFUL);
        sortir(s, h, 13); sortir(s, z, (size_t)zlen); sortir(s, c, 4);
        cv_mem_free(z);
    } else {
        const size_t max = 65519;                    /* 65535 - 2 (longueur) - 14 (en-tête) */
        size_t nseg = (img->icc_len + max - 1) / max, i;
        if (nseg > 255) return;
        for (i = 0; i < nseg; i++) {
            size_t off = i * max, n = img->icc_len - off;
            unsigned char h[18];
            if (n > max) n = max;
            h[0] = 0xFF; h[1] = 0xE2;
            h[2] = (unsigned char)((n + 16) >> 8); h[3] = (unsigned char)(n + 16);
            memcpy(h + 4, "ICC_PROFILE\0", 12);
            h[16] = (unsigned char)(i + 1); h[17] = (unsigned char)nseg;
            sortir(s, h, 18); sortir(s, img->icc + off, n);
        }
    }
}

/* Reçoit les octets de stb, dans l'ordre */
static void vers_sortie(void *ctx, void *data, int size)
{
    cv_sortie *s = (cv_sortie *)ctx;
    const unsigned char *p = (const unsigned char *)data;
    size_t n = size > 0 ? (size_t)size : 0;
    while (s->etat == ATTENTE && n) {
        s->tete[s->ntete++] = *p++; n--;
        if (!s->pos) s->pos = position_icc(s);
        if (s->pos && s->pos != RENONCER && s->ntete >= s->pos) {
            sortir(s, s->tete, s->pos);
            sortir_icc(s);
            sortir(s, s->tete + s->pos, s->ntete - s->pos);
            s->etat = DIRECT;
        } else if (s->pos == RENONCER || s->ntete == sizeof s->tete) {
            sortir(s, s->tete, s->ntete);           /* sans profil */
            s->etat = DIRECT;
        }
    }
    if (n) sortir(s, p, n);
}

int cv_encode_vers(const cv_image *img, int as_png, cv_sortie *s)
{
    int ok;
    s->crc = CV_CRC_DEPART; s->total = 0; s->err = 0;
    s->img = img; s->png = as_png; s->ntete = 0; s->pos = 0;
    s->etat = (img->icc && img->icc_len) ? ATTENTE : DIRECT;
    if (as_png)   /* stb compresse en mémoire puis envoie tout le PNG d'un coup */
        ok = stbi_write_png_to_func(vers_sortie, s, img->w, img->h, img->comp, img->px, img->w * img->comp);
    else {        /* JPG produit et envoyé par paquets de 4 Ko ; l'alpha éventuel est ignoré.
                   * cv_jpeg : mêmes octets que stb, blocs par AltiVec si possible. */
#ifdef CV_REFERENCE_STB       /* essais : l'encodeur de stb seul, pour comparer */
        ok = 0;
#else
        ok = cv_jpeg_ecrire(vers_sortie, s, img->w, img->h, img->comp, img->px, CV_QUALITE_JPG);
#endif
        if (!ok) ok = stbi_write_jpg_to_func(vers_sortie, s, img->w, img->h, img->comp, img->px, CV_QUALITE_JPG);
    }
    if (s->etat == ATTENTE && !s->err) { sortir(s, s->tete, s->ntete); s->etat = DIRECT; }
    if (s->err) return CV_ERREUR;                    /* l'écriture a échoué */
    if (!ok) return as_png ? CV_MEMOIRE : CV_ERREUR; /* le PNG ne manque que de mémoire */
    return s->total ? 0 : CV_ERREUR;
}

/* --- Encodage en mémoire (enveloppe Unix) ------------------------------- */

typedef struct { cv_sortie s; unsigned char *p; size_t n, cap; int memoire; } sortie_memoire;

static int vers_memoire(cv_sortie *s, const unsigned char *data, size_t size)
{
    sortie_memoire *m = (sortie_memoire *)s;
    if (m->n + size > m->cap) {
        size_t cap = m->cap ? m->cap * 2 : 65536;
        unsigned char *q;
        while (cap < m->n + size) cap *= 2;
        q = (unsigned char *)cv_mem_realloc(m->p, cap);
        if (!q) { m->memoire = 1; return -1; }
        m->p = q; m->cap = cap;
    }
    memcpy(m->p + m->n, data, size);
    m->n += size;
    return 0;
}

int cv_encode(const cv_image *img, int as_png, unsigned char **out, size_t *out_len)
{
    sortie_memoire m;
    int r;
    memset(&m, 0, sizeof m);
    m.s.ecrire = vers_memoire;
    r = cv_encode_vers(img, as_png, &m.s);
    if (r) { cv_mem_free(m.p); return m.memoire ? CV_MEMOIRE : r; }
    *out = m.p; *out_len = m.n;
    return 0;
}

int cv_verify(const unsigned char *buf, size_t len, int w, int h)
{
    int vw, vh, comp;
    unsigned char *p;
    if (len > 0x7FFFFFFF) return CV_ERREUR;
    p = stbi_load_from_memory(buf, (int)len, &vw, &vh, &comp, 0);   /* lecture complète */
    if (!p) return manque_memoire_stb() ? CV_MEMOIRE : CV_ERREUR;
    stbi_image_free(p);
    return (vw == w && vh == h) ? 0 : CV_ERREUR;
}

/* ------------------------------------------------------------------------ */
/* Noms                                                                     */

size_t cv_utf8_to_macroman(const char *s8, unsigned char *mr, size_t mr_max)
{
    const unsigned char *s = (const unsigned char *)s8;
    size_t n = 0;
    while (*s && n < mr_max) {
        unsigned long cp;
        int k, len;
        if (s[0] < 0x80)                { cp = s[0]; len = 1; }
        else if ((s[0] & 0xE0) == 0xC0) { cp = s[0] & 0x1F; len = 2; }
        else if ((s[0] & 0xF0) == 0xE0) { cp = s[0] & 0x0F; len = 3; }
        else if ((s[0] & 0xF8) == 0xF0) { cp = s[0] & 0x07; len = 4; }
        else { mr[n++] = '_'; s++; continue; }            /* octet invalide */
        for (k = 1; k < len; k++) {
            if ((s[k] & 0xC0) != 0x80) break;
            cp = (cp << 6) | (s[k] & 0x3F);
        }
        if (k < len) { mr[n++] = '_'; s++; continue; }    /* séquence tronquée */
        s += len;

        if (cp < 0x80) { mr[n++] = (unsigned char)cp; continue; }
        if (cp >= 0x0300 && cp <= 0x036F) {               /* diacritique combinant */
            if (n > 0 && mr[n - 1] < 0x80) {
                size_t i;
                for (i = 0; i < sizeof cv_mr_comp / sizeof cv_mr_comp[0]; i++)
                    if (cv_mr_comp[i][0] == mr[n - 1] && cv_mr_comp[i][1] == cp) {
                        mr[n - 1] = (unsigned char)cv_mr_comp[i][2];
                        break;
                    }
            }
            continue;                                     /* sinon on l'oublie */
        }
        for (k = 0; k < 128; k++)
            if (cv_mr_hi[k] == cp) break;
        mr[n++] = (unsigned char)(k < 128 ? 0x80 + k : '_');
    }
    return n;
}

size_t cv_macroman_to_utf8(const unsigned char *mr, size_t n, char *out, size_t out_max)
{
    size_t i, o = 0;
    for (i = 0; i < n; i++) {
        unsigned cp = mr[i] < 0x80 ? mr[i] : cv_mr_hi[mr[i] - 0x80];
        if (cp < 0x80) {
            if (o + 1 >= out_max) break;
            out[o++] = (char)cp;
        } else if (cp < 0x800) {
            if (o + 2 >= out_max) break;
            out[o++] = (char)(0xC0 | (cp >> 6));
            out[o++] = (char)(0x80 | (cp & 0x3F));
        } else {
            if (o + 3 >= out_max) break;
            out[o++] = (char)(0xE0 | (cp >> 12));
            out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (cp & 0x3F));
        }
    }
    if (out_max) out[o] = 0;
    return o;
}

size_t cv_name31(const unsigned char *stem, size_t n, int suffixe,
                 const char *ext, unsigned char out[32])
{
    char suf[12];
    size_t sl = 0, el = strlen(ext), max, i, o = 0;

    if (suffixe > 1) {                 /* « -2 », « -3 »... sans stdio */
        char tmp[10]; int t = 0, v = suffixe;
        while (v && t < 9) { tmp[t++] = (char)('0' + v % 10); v /= 10; }
        suf[sl++] = '-';
        while (t) suf[sl++] = tmp[--t];
    }
    if (el > 8) el = 8;
    max = 31 - sl - el - 1;

    for (i = 0; i < n && o < max; i++) {
        unsigned char c = stem[i];
        if (c == ':' || c == '/') c = '-';            /* séparateurs Mac et Unix */
        else if (c < 0x20 || c == 0x7F) c = '_';
        if (o == 0 && c == '.') c = '_';              /* pas de fichier caché */
        out[o++] = c;
    }
    while (o > 0 && (out[o - 1] == ' ' || out[o - 1] == '.')) o--;
    if (o == 0) { memcpy(out, "image", 5); o = 5; }
    memcpy(out + o, suf, sl); o += sl;
    out[o++] = '.';
    memcpy(out + o, ext, el); o += el;
    out[o] = 0;
    return o;
}
