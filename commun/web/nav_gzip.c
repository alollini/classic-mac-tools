/* nav_gzip.c - gzip (RFC 1952) : en-tête lu ici, le reste par le décodeur de stb_image, déjà présent pour les PNG */
#include <string.h>
#include "nav_net.h"
#include "cv_core.h"
int stbi_zlib_decode_noheader_buffer(char *obuffer, int olen, const char *ibuffer, int ilen);

int nav_gunzip(const unsigned char *s, size_t n, size_t max, char **o, size_t *on)
{
    size_t p = 10, l;
    int k;
    if (n < 18 || s[0] != 0x1F || s[1] != 0x8B || s[2] != 8) return -1;
    if (s[3] & 4) { p += 2 + (size_t)(s[10] | s[11] << 8); }
    if (s[3] & 8)  { while (p < n && s[p]) p++; p++; }
    if (s[3] & 16) { while (p < n && s[p]) p++; p++; }
    if (s[3] & 2) p += 2;
    if (p + 8 >= n) return -1;
    /* taille décompressée, écrite à la fin : la place est prise d'un coup, et une « bombe » se voit */
    l = (size_t)s[n - 4] | (size_t)s[n - 3] << 8 | (size_t)s[n - 2] << 16 | (size_t)s[n - 1] << 24;
    if (l > max || l / 1100 > n) return -1;
    *o = (char *)cv_mem_malloc(l + 1);
    if (!*o) return -1;
    k = stbi_zlib_decode_noheader_buffer(*o, (int)l, (const char *)s + p, (int)(n - p - 8));
    if (k < 0 || (size_t)k != l) { cv_mem_free(*o); *o = NULL; return -1; }
    {   /* la somme de contrôle : un paquet abîmé en route (Wi-Fi) que TCP aurait laissé passer */
        static unsigned long T[256];
        unsigned long c = 0xFFFFFFFFUL, v = (unsigned long)s[n - 8] | (unsigned long)s[n - 7] << 8 | (unsigned long)s[n - 6] << 16 | (unsigned long)s[n - 5] << 24;
        size_t i;
        if (!T[1]) for (i = 0; i < 256; i++) { unsigned long x = i; for (k = 0; k < 8; k++) x = x & 1 ? x >> 1 ^ 0xEDB88320UL : x >> 1; T[i] = x; }
        for (i = 0; i < l; i++) c = T[(c ^ (unsigned char)(*o)[i]) & 255] ^ c >> 8;
        if ((c ^ 0xFFFFFFFFUL) != v) { cv_mem_free(*o); *o = NULL; return -1; }
    }
    (*o)[l] = 0; *on = l;
    return 0;
}
