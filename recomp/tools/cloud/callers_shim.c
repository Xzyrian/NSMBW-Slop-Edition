/* callers_shim.c - LD_PRELOAD shim (Linux, testing): counts getenv / recvfrom calls by return
   address, to find the hot callers of a libc function the profiler shows. Written to
   /tmp/shim.<pid>.txt on SIGINT / exit ("g|r count address"; addr2line -f -e <binary> 0xADDR).
   gcc -O2 -shared -fPIC -o shim.so callers_shim.c -ldl; bench.sh ... LD_PRELOAD=$PWD/shim.so */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/socket.h>
#define N 4096
static uintptr_t ra[N]; static unsigned long cnt[N]; static char kind[N];
static void add(uintptr_t a, char k) { unsigned h = (unsigned)(a * 2654435761u) % N; for (int i = 0; i < N; i++) { unsigned j = (h + i) % N; if (ra[j] == a) { cnt[j]++; return; } if (!ra[j]) { ra[j] = a; kind[j] = k; cnt[j] = 1; return; } } }
static char *(*real_getenv)(const char *);
char *getenv(const char *n) { if (!real_getenv) real_getenv = dlsym(RTLD_NEXT, "getenv"); add((uintptr_t)__builtin_return_address(0), 'g'); return real_getenv(n); }
static ssize_t (*real_recvfrom)(int, void *, size_t, int, struct sockaddr *, socklen_t *);
ssize_t recvfrom(int s, void *b, size_t l, int f, struct sockaddr *a, socklen_t *al) { if (!real_recvfrom) real_recvfrom = dlsym(RTLD_NEXT, "recvfrom"); add((uintptr_t)__builtin_return_address(0), 'r'); return real_recvfrom(s, b, l, f, a, al); }
__attribute__((destructor)) static void dump(void) { int any = 0; for (int i = 0; i < N; i++) if (ra[i]) any = 1; if (!any) return; char p[64]; snprintf(p, sizeof p, "/tmp/shim.%d.txt", (int)getpid()); FILE *f = fopen(p, "w"); if (!f) return; for (int i = 0; i < N; i++) if (ra[i]) fprintf(f, "%c %lu %lx\n", kind[i], cnt[i], (unsigned long)ra[i]); fclose(f); }
#include <signal.h>
#include <unistd.h>
static void on_int(int s) { (void)s; dump(); _exit(0); }
__attribute__((constructor)) static void init(void) { signal(SIGINT, on_int); }
