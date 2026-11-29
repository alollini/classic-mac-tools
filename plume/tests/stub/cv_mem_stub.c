/* Essais sous Linux : cv_mem_* = malloc (comme cv_core.c sans CV_MEM_EXTERNE) */
#include <stdlib.h>
void *cv_mem_malloc(size_t n) { return malloc(n ? n : 1); }
void *cv_mem_calloc(size_t n, size_t m) { return calloc(n ? n : 1, m ? m : 1); }
void *cv_mem_realloc(void *p, size_t n) { return realloc(p, n ? n : 1); }
void  cv_mem_free(void *p) { free(p); }
