/* texte.c - voir texte.h */
#include "texte.h"

int g_langue = LANGUE_FR;
#include "macroman_tab.h"

size_t mr_vers_utf8(const unsigned char *mr, size_t n, char *out, size_t cap)
{
    size_t i, o = 0;
    if (!cap) return 0;
    for (i = 0; i < n; i++) {
        unsigned cp = mr[i] < 0x80 ? mr[i] : mr_hi[mr[i] - 0x80];
        if (cp == '\r') cp = '\n';
        if (cp < 0x80) {
            if (o + 1 >= cap) break;
            out[o++] = (char)cp;
        } else if (cp < 0x800) {
            if (o + 2 >= cap) break;
            out[o++] = (char)(0xC0 | (cp >> 6));
            out[o++] = (char)(0x80 | (cp & 0x3F));
        } else {
            if (o + 3 >= cap) break;
            out[o++] = (char)(0xE0 | (cp >> 12));
            out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (cp & 0x3F));
        }
    }
    out[o] = 0;
    return o;
}

/* Équivalents pour les caractères absents de MacRoman (0 = supprimer) */
static int equivalent(unsigned long cp)
{
    switch (cp) {
    case 0x2000: case 0x2001: case 0x2002: case 0x2003: case 0x2004:
    case 0x2005: case 0x2006: case 0x2007: case 0x2008: case 0x2009:
    case 0x200A: case 0x202F: case 0x205F:
        return 0xCA;                                  /* espace insécable Mac */
    case 0x2010: case 0x2011: case 0x2012: case 0x2212: return '-';
    case 0x2015: return 0xD1;                         /* tiret cadratin */
    case 0x2032: case 0x2035: return '\'';
    case 0x2033: return '"';
    case 0x2022: case 0x2023: case 0x25E6: case 0x2043: return 0xA5;   /* puce */
    case 0x00D7: return 'x';
    /* exposants et indices : m², 10³, CO₂ -> m2, 103, CO2 (absents du MacRoman) */
    case 0x00B9: case 0x2081: return '1';
    case 0x00B2: case 0x2082: return '2';
    case 0x00B3: case 0x2083: return '3';
    case 0x2070: case 0x2080: return '0';
    case 0x2074: case 0x2084: return '4';
    case 0x2075: case 0x2085: return '5';
    case 0x2076: case 0x2086: return '6';
    case 0x2077: case 0x2087: return '7';
    case 0x2078: case 0x2088: return '8';
    case 0x2079: case 0x2089: return '9';
    case 0x207A: case 0x208A: return '+';
    case 0x207B: case 0x208B: return '-';
    case 0x25B6: case 0x25BA: case 0x25B8: case 0x25B9: return '>';   /* triangles des menus */
    case 0x25C0: case 0x25C4: case 0x25C2: case 0x25C3: return '<';
    case 0x2605: case 0x2606: return '*';             /* étoiles */
    case 0x2713: case 0x2714: return 'v';             /* coche */
    case 0x2717: case 0x2718: return 'x';
    case 0x00BC: case 0x00BD: case 0x00BE: return '?';
    case 0x00AD: case 0x200B: case 0x200C: case 0x200D: case 0xFEFF:
    case 0x2060: case 0xFE0F:
        return 0;                                     /* invisibles */
    }
    return -1;
}

size_t utf8_vers_mr(const char *u8, size_t n, unsigned char *out, size_t cap)
{
    const unsigned char *s = (const unsigned char *)u8, *fin = s + n;
    size_t o = 0;
    while (s < fin && o + 1 < cap) {
        unsigned long cp;
        int k, len;
        if (s[0] < 0x80)                 { cp = s[0]; len = 1; }
        else if ((s[0] & 0xE0) == 0xC0) { cp = s[0] & 0x1F; len = 2; }
        else if ((s[0] & 0xF0) == 0xE0) { cp = s[0] & 0x0F; len = 3; }
        else if ((s[0] & 0xF8) == 0xF0) { cp = s[0] & 0x07; len = 4; }
        else { out[o++] = '?'; s++; continue; }
        if (s + len > fin) { out[o++] = '?'; break; }
        for (k = 1; k < len; k++) {
            if ((s[k] & 0xC0) != 0x80) break;
            cp = (cp << 6) | (s[k] & 0x3F);
        }
        if (k < len) { out[o++] = '?'; s++; continue; }
        s += len;

        if (cp == '\r') {                       /* CRLF -> CR, CR seul -> CR */
            if (s < fin && *s == '\n') s++;
            out[o++] = '\r'; continue;
        }
        if (cp == '\n') { out[o++] = '\r'; continue; }
        if (cp < 0x80) { out[o++] = (unsigned char)cp; continue; }
        if (cp >= 0x0300 && cp <= 0x036F) {     /* diacritique combinant */
            if (o > 0 && out[o - 1] < 0x80) {
                size_t i;
                for (i = 0; i < sizeof mr_comp / sizeof mr_comp[0]; i++)
                    if (mr_comp[i][0] == out[o - 1] && mr_comp[i][1] == cp) {
                        out[o - 1] = (unsigned char)mr_comp[i][2];
                        break;
                    }
            }
            continue;
        }
        for (k = 0; k < 128; k++)
            if (mr_hi[k] == cp) break;
        if (k < 128) { out[o++] = (unsigned char)(0x80 + k); continue; }
        /* exposants : « 10³ » -> « 10^3 » (puissance) ; « m² » -> « m2 » (unité) */
        if (cp == 0x00B2 || cp == 0x00B3 || cp == 0x00B9 || cp == 0x2070 || (cp >= 0x2074 && cp <= 0x2079)) {
            char d = cp == 0x00B2 ? '2' : cp == 0x00B3 ? '3' : cp == 0x00B9 ? '1' :
                     cp == 0x2070 ? '0' : (char)('0' + (cp - 0x2070));
            if (o > 0 && out[o - 1] >= '0' && out[o - 1] <= '9' && o + 2 < cap) out[o++] = '^';
            out[o++] = (unsigned char)d;
            continue;
        }
        /* flèches : deux caractères (le texte UTF-8 en prend trois : pas de débordement) */
        if (cp == 0x2192 || cp == 0x2190 || cp == 0x21D2 || cp == 0x2194) {
            const char *f = cp == 0x2192 ? "->" : cp == 0x2190 ? "<-" : cp == 0x21D2 ? "=>" : "<>";
            if (o + 2 < cap) { out[o++] = (unsigned char)f[0]; out[o++] = (unsigned char)f[1]; }
            continue;
        }
        k = equivalent(cp);
        if (k > 0) out[o++] = (unsigned char)k;
        else if (k < 0) out[o++] = '?';
    }
    out[o] = 0;
    return o;
}
