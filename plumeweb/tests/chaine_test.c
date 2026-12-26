/* chaînes de certificats abîmées : nav_x509.c sous ASAN, avec un vérificateur factice */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "nav_x509.h"
static unsigned long long g=88172645463325252ULL; static unsigned rnd(void){g^=g<<13;g^=g>>7;g^=g<<17;return (unsigned)(g>>11);}
void br_ssl_engine_set_x509_(void){}
static size_t vus; static void sc(const br_x509_class **c,const char *n){(void)c;(void)n;vus=0;} static void st(const br_x509_class **c,uint32_t n){(void)c;(void)n;} static void ap(const br_x509_class **c,const unsigned char *b,size_t n){(void)c;while(n--)vus+=b[n];} static void ec(const br_x509_class **c){(void)c;} static unsigned en(const br_x509_class **c){(void)c;return 0;} static const br_x509_pkey *gp(const br_x509_class *const *c,unsigned *u){(void)c;(void)u;return NULL;}
static const br_x509_class F={sizeof(br_x509_minimal_context),sc,st,ap,ec,en,gp};
int main(int c,char **v){ static br_ssl_engine_context eng; static br_x509_minimal_context m; static NavX509 x; unsigned char *d[8]; size_t n[8]; int k,nd=0; long t=0; time_t f=time(NULL)+atoi(v[1]);
 for(k=2;k<c&&nd<8;k++){FILE *h=fopen(v[k],"rb");d[nd]=malloc(5000);n[nd]=fread(d[nd],1,5000,h);fclose(h);nd++;}
 m.vtable=&F; nav_x509_brancher(&x,&eng,&m);
 while(time(NULL)<f){int nb=rnd()%14; const br_x509_class **p=&x.vtable; t++; (*p)->start_chain(p,rnd()%3?"exemple.fr":NULL);
  for(k=0;k<nb;k++){int i=rnd()%nd; size_t l=n[i],o=0; unsigned char *b=malloc(l+1); memcpy(b,d[i],l); if(rnd()%2){int q=1+rnd()%6;while(q--)b[rnd()%(rnd()%2?60:l)]=(unsigned char)rnd();} if(rnd()%5==0)l=rnd()%l; (*p)->start_cert(p,(uint32_t)(rnd()%9?l:l+rnd()%50-(l>40?25:0))); while(o<l){size_t s=1+rnd()%700;if(s>l-o)s=l-o;(*p)->append(p,b+o,s);o+=s;} (*p)->end_cert(p); free(b);}
  if(rnd()%20)(*p)->end_chain(p);}
 nav_x509_vider(&x); for(k=0;k<nd;k++)free(d[k]); printf("%ld chaines sans faute\n",t); return 0;}
