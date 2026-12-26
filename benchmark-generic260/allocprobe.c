/* Linux/glibc allocation-event diagnostic, NOT timing measurement. */
#define _GNU_SOURCE
#include <stddef.h>
#include <stdio.h>
#include <unistd.h>
#include <stdatomic.h>
extern void *__libc_malloc(size_t);
extern void *__libc_calloc(size_t,size_t);
extern void *__libc_realloc(void*,size_t);
extern void __libc_free(void*);
static _Atomic unsigned long long m,c,r,f,bytes;
void* malloc(size_t n){m++;bytes+=n;return __libc_malloc(n);}
void* calloc(size_t a,size_t b){c++;bytes+=a*b;return __libc_calloc(a,b);}
void* realloc(void* p,size_t n){r++;bytes+=n;return __libc_realloc(p,n);}
void free(void* p){if(p)f++;__libc_free(p);}
__attribute__((destructor)) static void report(){char b[512];int n=snprintf(b,sizeof(b),"ALLOC %llu %llu %llu %llu %llu\n",m,c,r,f,bytes);if(n>0)write(2,b,n);}
