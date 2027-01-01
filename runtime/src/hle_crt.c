/* The C runtime of Visual C++ 2010 (msvcr100.dll) and the few msvcp100.dll functions Don Bradman Cricket 14 imports, answered
 * here: start-up, memory, text, numbers, maths, threads. Files, printf/scanf and time are in hle_crt_io.c.
 *
 * Guest pointers are 32-bit addresses in guest memory (HOST() gives the host address); cdecl: `a` is the first argument,
 * the caller pops. Doubles are 8 bytes on the stack; a double result goes on the x87 stack (st0), __libm_sse2_* take and
 * give xmm0, _CI* take st0 (and st1) and leave the result in st0.
 */
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <wchar.h>

#include "hle.h"
#include "hle_extra.h"

uint32_t k32_CreateThread(CPU *c, uint32_t a);
uint32_t k32_ExitThread(CPU *c, uint32_t a);
uint32_t k32_ExitProcess(CPU *c, uint32_t a);
uint32_t k32_GetCommandLineA(CPU *c, uint32_t a);

/* ---- small helpers ---- */
uint32_t guest_str(const char *s) {
    uint32_t n = (uint32_t)strlen(s) + 1, p = gmalloc(n);
    if (p) memcpy(HOST(p), s, n);
    return p;
}
static uint32_t g_errno;                                       /* one errno for every thread (the game reads it rarely) */
void crt_set_errno(int e) {
    if (!g_errno) g_errno = gcalloc(16);
    int w = e == ENOENT ? 2 : e == EACCES ? 13 : e == EEXIST ? 17 : e == EINVAL ? 22 : e == ENOMEM ? 12 : e == ERANGE ? 34 : e;
    W32(g_errno, (uint32_t)w);
}
static void said(const char *what) { fprintf(stderr, "[crt] %s\n", what); }
static void ret64(CPU *c, uint64_t v) { c->edx = (uint32_t)(v >> 32); }   /* (eax is the function's return value) */

/* ---- start-up (the game's own CRT start code calls these) ---- */
static uint32_t acmdln_var, commode_var, fmode_var;
static uint32_t data_var(uint32_t *v) { if (!*v) *v = gcalloc(16); return *v; }
/* data imports: the import table entry points at the variable itself */
uint32_t hle_data_import(const char *dll, const char *name);
uint32_t hle_data_import(const char *dll, const char *name) {
    if (strncasecmp(dll, "msvcr", 5)) return 0;
    if (!strcmp(name, "_acmdln")) return data_var(&acmdln_var);
    if (!strcmp(name, "_commode")) return data_var(&commode_var);
    if (!strcmp(name, "_fmode")) return data_var(&fmode_var);
    return 0;
}
static void fill_acmdln(CPU *c) {
    if (!acmdln_var || R32(acmdln_var)) return;
    W32(acmdln_var, k32_GetCommandLineA(c, 0));
}
static uint32_t c_initterm(CPU *c, uint32_t a) {               /* calls each function in [begin, end) */
    fill_acmdln(c);
    for (uint32_t p = ARG(0); p < ARG(1); p += 4) { uint32_t f = R32(p); if (f) guest_call(c, f, CONV_CDECL, 0); }
    return 0;
}
static uint32_t c_initterm_e(CPU *c, uint32_t a) {             /* the same, stops at the first non-zero result */
    fill_acmdln(c);
    for (uint32_t p = ARG(0); p < ARG(1); p += 4) {
        uint32_t f = R32(p);
        if (f) { uint32_t r = guest_call(c, f, CONV_CDECL, 0); if (r) return r; }
    }
    return 0;
}
static uint32_t c_getmainargs(CPU *c, uint32_t a) {            /* (int *argc, char ***argv, char ***env, int, _startupinfo *) */
    static uint32_t argv, env;
    fill_acmdln(c);
    if (!argv) {
        argv = gcalloc(16); env = gcalloc(16);
        W32(argv, guest_str("C:\\DBC14\\cricket14.exe"));
    }
    W32(ARG(0), 1); W32(ARG(1), argv); W32(ARG(2), env);
    return 0;
}
static uint32_t c_zero(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }
static uint32_t c_controlfp_s(CPU *c, uint32_t a) { (void)c; if (ARG(0)) W32(ARG(0), 0x0009001Fu); return 0; }
/* SEH handlers of the game's __try blocks: no exception is caught by them yet (the search goes on) */
static uint32_t c_except_handler(CPU *c, uint32_t a) {
    static int n;
    (void)c; (void)a;
    if (n++ < 20) said("_except_handler4_common: exception not handled here yet (continue search)");
    return 1;                                                  /* ExceptionContinueSearch */
}
static uint32_t c_xcptfilter(CPU *c, uint32_t a) { (void)c; (void)a; said("_XcptFilter"); return 0; }
static uint32_t c_exit(CPU *c, uint32_t a) { fprintf(stderr, "[crt] exit(%d)\n", (int)ARG(0)); return k32_ExitProcess(c, a); }
static uint32_t c_abort(CPU *c, uint32_t a) { (void)a; said("abort()"); uint32_t t = gcalloc(8); return k32_ExitProcess(c, t); }
static uint32_t c_amsg_exit(CPU *c, uint32_t a) { fprintf(stderr, "[crt] _amsg_exit(%u): runtime error\n", ARG(0)); return k32_ExitProcess(c, a); }
static uint32_t c_purecall(CPU *c, uint32_t a) { (void)a; said("pure virtual function call"); uint32_t t = gcalloc(8); W32(t, 25); return k32_ExitProcess(c, t); }
static uint32_t c_terminate(CPU *c, uint32_t a) { (void)a; said("terminate()"); uint32_t t = gcalloc(8); W32(t, 3); return k32_ExitProcess(c, t); }
static uint32_t c_invoke_watson(CPU *c, uint32_t a) { (void)a; said("_invoke_watson: invalid argument to a CRT function"); uint32_t t = gcalloc(8); W32(t, 0xC0000417u); return k32_ExitProcess(c, t); }
static uint32_t onexit_fns[64]; static int n_onexit;
static uint32_t c_onexit(CPU *c, uint32_t a) { (void)c; if (n_onexit < 64) onexit_fns[n_onexit++] = ARG(0); return ARG(0); }
static pthread_mutex_t crt_locks[40];
static pthread_once_t locks_once = PTHREAD_ONCE_INIT;
static void locks_init(void) {
    pthread_mutexattr_t at; pthread_mutexattr_init(&at); pthread_mutexattr_settype(&at, PTHREAD_MUTEX_RECURSIVE);
    for (int i = 0; i < 40; i++) pthread_mutex_init(&crt_locks[i], &at);
}
static uint32_t c_lock(CPU *c, uint32_t a) { (void)c; pthread_once(&locks_once, locks_init); pthread_mutex_lock(&crt_locks[ARG(0) % 40]); return 0; }
static uint32_t c_unlock(CPU *c, uint32_t a) { (void)c; pthread_once(&locks_once, locks_init); pthread_mutex_unlock(&crt_locks[ARG(0) % 40]); return 0; }

/* ---- threads: _beginthreadex has CreateThread's arguments in the same order ---- */
static uint32_t c_beginthreadex(CPU *c, uint32_t a) { return k32_CreateThread(c, a); }
static uint32_t c_endthreadex(CPU *c, uint32_t a) { return k32_ExitThread(c, a); }

/* ---- memory ---- */
static uint32_t c_malloc(CPU *c, uint32_t a) { (void)c; uint32_t p = gmalloc(ARG(0) ? ARG(0) : 1); if (!p) crt_set_errno(ENOMEM); return p; }
static uint32_t c_calloc(CPU *c, uint32_t a) { (void)c; uint64_t n = (uint64_t)ARG(0) * ARG(1); return n >> 31 ? 0 : gcalloc(n ? (uint32_t)n : 1); }
static uint32_t c_realloc(CPU *c, uint32_t a) {
    (void)c;
    if (!ARG(0)) return gmalloc(ARG(1) ? ARG(1) : 1);
    if (!ARG(1)) { gfree(ARG(0)); return 0; }
    return grealloc(ARG(0), ARG(1));
}
static uint32_t c_free(CPU *c, uint32_t a) { (void)c; if (ARG(0)) gfree(ARG(0)); return 0; }
static uint32_t c_memcpy(CPU *c, uint32_t a) { (void)c; if (ARG(2)) memmove(HOST(ARG(0)), HOST(ARG(1)), ARG(2)); return ARG(0); }
static uint32_t c_memset(CPU *c, uint32_t a) { (void)c; if (ARG(2)) memset(HOST(ARG(0)), (int)ARG(1), ARG(2)); return ARG(0); }
static uint32_t c_memchr(CPU *c, uint32_t a) {
    (void)c;
    const uint8_t *p = ARG(2) ? memchr(HOST(ARG(0)), (int)(ARG(1) & 0xFF), ARG(2)) : NULL;
    return p ? ARG(0) + (uint32_t)(p - HOST(ARG(0))) : 0;
}

/* ---- text ---- */
#define G(p) ((char *)HOST(p))
static uint32_t at_of(uint32_t base, const char *hostp) { return hostp ? base + (uint32_t)(hostp - G(base)) : 0; }
static uint32_t c_strchr(CPU *c, uint32_t a) { (void)c; return at_of(ARG(0), strchr(G(ARG(0)), (int)(char)ARG(1))); }
static uint32_t c_strrchr(CPU *c, uint32_t a) { (void)c; return at_of(ARG(0), strrchr(G(ARG(0)), (int)(char)ARG(1))); }
static uint32_t c_strstr(CPU *c, uint32_t a) { (void)c; return at_of(ARG(0), strstr(G(ARG(0)), G(ARG(1)))); }
static uint32_t c_strpbrk(CPU *c, uint32_t a) { (void)c; return at_of(ARG(0), strpbrk(G(ARG(0)), G(ARG(1)))); }
static uint32_t c_strncmp(CPU *c, uint32_t a) { (void)c; return (uint32_t)strncmp(G(ARG(0)), G(ARG(1)), ARG(2)); }
static uint32_t c_stricmp(CPU *c, uint32_t a) { (void)c; return (uint32_t)strcasecmp(G(ARG(0)), G(ARG(1))); }
static uint32_t c_strncpy(CPU *c, uint32_t a) { (void)c; strncpy(G(ARG(0)), G(ARG(1)), ARG(2)); return ARG(0); }
static uint32_t c_toupper(CPU *c, uint32_t a) { (void)c; int v = (int)ARG(0); return (uint32_t)(v >= 'a' && v <= 'z' ? v - 32 : v); }
static uint32_t c_tolower(CPU *c, uint32_t a) { (void)c; int v = (int)ARG(0); return (uint32_t)(v >= 'A' && v <= 'Z' ? v + 32 : v); }
static int in_ascii(uint32_t v) { return v < 128; }
static uint32_t c_isalpha(CPU *c, uint32_t a) { (void)c; return in_ascii(ARG(0)) && isalpha((int)ARG(0)) ? 0x103 : 0; }
static uint32_t c_isdigit(CPU *c, uint32_t a) { (void)c; return in_ascii(ARG(0)) && isdigit((int)ARG(0)) ? 4 : 0; }
static uint32_t c_isalnum(CPU *c, uint32_t a) { (void)c; return in_ascii(ARG(0)) && isalnum((int)ARG(0)) ? 0x107 : 0; }
static uint32_t c_isspace(CPU *c, uint32_t a) { (void)c; return in_ascii(ARG(0)) && isspace((int)ARG(0)) ? 8 : 0; }
static uint32_t c_ismbblead(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }
static uint32_t c_atoi(CPU *c, uint32_t a) { (void)c; return (uint32_t)atoi(G(ARG(0))); }
static uint32_t c_strtoul(CPU *c, uint32_t a) {
    (void)c;
    char *end;
    unsigned long v = strtoul(G(ARG(0)), &end, (int)ARG(2));
    if (ARG(1)) W32(ARG(1), at_of(ARG(0), end));
    return (uint32_t)v;
}
static uint32_t c_atof(CPU *c, uint32_t a) { st0_push(c, strtod(G(ARG(0)), NULL)); return 0; }
static uint32_t c_strtod(CPU *c, uint32_t a) {
    char *end;
    double v = strtod(G(ARG(0)), &end);
    if (ARG(1)) W32(ARG(1), at_of(ARG(0), end));
    st0_push(c, v);
    return 0;
}
static void itoa_into(char *o, size_t n, int32_t v, uint32_t radix) {
    char t[40]; int k = 0, neg = radix == 10 && v < 0;
    uint32_t u = neg ? (uint32_t)(-(int64_t)v) : (uint32_t)v;
    if (radix < 2 || radix > 36) radix = 10;
    do { uint32_t d = u % radix; t[k++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); u /= radix; } while (u && k < 38);
    if (neg) t[k++] = '-';
    size_t j = 0;
    while (k && j + 1 < n) o[j++] = t[--k];
    if (n) o[j] = 0;
}
static uint32_t c_itoa(CPU *c, uint32_t a) { (void)c; itoa_into(G(ARG(1)), 40, (int32_t)ARG(0), ARG(2)); return ARG(1); }
static uint32_t c_itoa_s(CPU *c, uint32_t a) { (void)c; itoa_into(G(ARG(1)), ARG(2), (int32_t)ARG(0), ARG(3)); return 0; }
/* wide text (UTF-16 in the guest) */
static size_t w16len(uint32_t p) { size_t n = 0; while (R16(p + 2 * n)) n++; return n; }
static uint32_t c_wcsstr(CPU *c, uint32_t a) {
    (void)c;
    size_t n = w16len(ARG(1));
    if (!n) return ARG(0);
    for (uint32_t p = ARG(0); R16(p); p += 2) {
        size_t i = 0;
        while (i < n && R16(p + 2 * i) == R16(ARG(1) + 2 * i)) i++;
        if (i == n) return p;
    }
    return 0;
}
static uint32_t c_wcstoul(CPU *c, uint32_t a) {
    (void)c;
    char t[64]; size_t i = 0;
    for (; i < 63 && R16(ARG(0) + 2 * i) && R16(ARG(0) + 2 * i) < 128; i++) t[i] = (char)R16(ARG(0) + 2 * i);
    t[i] = 0;
    char *end;
    unsigned long v = strtoul(t, &end, (int)ARG(2));
    if (ARG(1)) W32(ARG(1), ARG(0) + 2u * (uint32_t)(end - t));
    return (uint32_t)v;
}
static uint32_t c_wcstombs(CPU *c, uint32_t a) {              /* (char *dst, const wchar_t *src, size_t n): UTF-16 -> ANSI */
    (void)c;
    uint32_t n = 0;
    for (uint32_t i = 0;; i++) {
        uint16_t ch = R16(ARG(1) + 2 * i);
        if (ARG(0)) { if (n >= ARG(2)) break; W8(ARG(0) + n, ch < 256 ? (uint8_t)ch : '?'); }
        if (!ch) return n;
        n++;
    }
    return n;
}
static const char *const errs[] = {"No error", "Operation not permitted", "No such file or directory", "No such process",
    "Interrupted function call", "Input/output error", "No such device or address", "Arg list too long", "Exec format error",
    "Bad file descriptor", "No child processes", "Resource temporarily unavailable", "Not enough space", "Permission denied"};
static uint32_t c_strerror(CPU *c, uint32_t a) {
    static uint32_t s[14], unknown;
    (void)c;
    uint32_t e = ARG(0);
    if (e < 14) { if (!s[e]) s[e] = guest_str(errs[e]); return s[e]; }
    if (!unknown) unknown = guest_str("Unknown error");
    return unknown;
}
static uint32_t c_errno(CPU *c, uint32_t a) { (void)c; (void)a; if (!g_errno) g_errno = gcalloc(16); return g_errno; }
static uint32_t c_setlocale(CPU *c, uint32_t a) { static uint32_t cl; (void)c; (void)a; if (!cl) cl = guest_str("C"); return cl; }
static uint32_t c_getenv(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }
static uint32_t c_system(CPU *c, uint32_t a) { (void)c; fprintf(stderr, "[crt] system(%s): not run\n", ARG(0) ? G(ARG(0)) : "NULL"); return ARG(0) ? (uint32_t)-1 : 0; }
static uint32_t c_rand_seed = 1;
static uint32_t c_srand(CPU *c, uint32_t a) { (void)c; c_rand_seed = ARG(0); return 0; }
static uint32_t c_rand(CPU *c, uint32_t a) { (void)c; (void)a; c_rand_seed = c_rand_seed * 214013u + 2531011u; return (c_rand_seed >> 16) & 0x7FFF; }
/* qsort with the game's compare function */
static CPU *q_cpu; static uint32_t q_cmp, q_w;
static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static int q_less(uint32_t x, uint32_t y) { return (int32_t)guest_call(q_cpu, q_cmp, CONV_CDECL, 2, x, y) < 0; }
static void q_swap(uint32_t x, uint32_t y) { uint8_t t[256]; for (uint32_t o = 0; o < q_w; o += 256) { uint32_t k = q_w - o < 256 ? q_w - o : 256; memcpy(t, HOST(x + o), k); memmove(HOST(x + o), HOST(y + o), k); memcpy(HOST(y + o), t, k); } }
static void q_sort(uint32_t base, uint32_t n) {
    while (n > 1) {
        if (n < 12) {                                          /* insertion sort */
            for (uint32_t i = 1; i < n; i++) for (uint32_t j = i; j > 0 && q_less(base + j * q_w, base + (j - 1) * q_w); j--) q_swap(base + j * q_w, base + (j - 1) * q_w);
            return;
        }
        q_swap(base, base + (n / 2) * q_w);                    /* pivot to the front */
        uint32_t last = 0;
        for (uint32_t i = 1; i < n; i++) if (q_less(base + i * q_w, base)) q_swap(base + ++last * q_w, base + i * q_w);
        q_swap(base, base + last * q_w);
        if (last < n - last - 1) { q_sort(base, last); base += (last + 1) * q_w; n -= last + 1; }
        else { q_sort(base + (last + 1) * q_w, n - last - 1); n = last; }
    }
}
static uint32_t c_qsort(CPU *c, uint32_t a) {
    pthread_mutex_lock(&q_lock);
    CPU *c0 = q_cpu; uint32_t k0 = q_cmp, w0 = q_w;
    q_cpu = c; q_cmp = ARG(3); q_w = ARG(2);
    if (q_w) q_sort(ARG(0), ARG(1));
    q_cpu = c0; q_cmp = k0; q_w = w0;
    pthread_mutex_unlock(&q_lock);
    return 0;
}

/* ---- maths: results on the x87 stack ---- */
static uint32_t c_floor(CPU *c, uint32_t a) { st0_push(c, floor(argd(a))); return 0; }
static uint32_t c_ceil(CPU *c, uint32_t a) { st0_push(c, ceil(argd(a))); return 0; }
static uint32_t c_ldexp(CPU *c, uint32_t a) { st0_push(c, ldexp(argd(a), (int)ARG(2))); return 0; }
static uint32_t c_hypot(CPU *c, uint32_t a) { st0_push(c, hypot(argd(a), argd(a + 8))); return 0; }
static uint32_t c_modf(CPU *c, uint32_t a) { double ip, f = modf(argd(a), &ip); memcpy(HOST(ARG(2)), &ip, 8); st0_push(c, f); return 0; }
/* _CI*: the argument in st0 (pow, fmod: x in st1, y in st0), the result in st0 */
static uint32_t ci1(CPU *c, double (*f)(double)) { double x = st0_pop(c); st0_push(c, f(x)); return 0; }
static uint32_t ci2(CPU *c, double (*f)(double, double)) { double y = st0_pop(c), x = st0_pop(c); st0_push(c, f(x, y)); return 0; }
static uint32_t c_CIacos(CPU *c, uint32_t a) { (void)a; return ci1(c, acos); }
static uint32_t c_CIcosh(CPU *c, uint32_t a) { (void)a; return ci1(c, cosh); }
static uint32_t c_CIsinh(CPU *c, uint32_t a) { (void)a; return ci1(c, sinh); }
static uint32_t c_CItanh(CPU *c, uint32_t a) { (void)a; return ci1(c, tanh); }
static uint32_t c_CIpow(CPU *c, uint32_t a) { (void)a; return ci2(c, pow); }
static uint32_t c_CIfmod(CPU *c, uint32_t a) { (void)a; return ci2(c, fmod); }
/* __libm_sse2_*: xmm0 (and xmm1) in, xmm0 out */
static double x0d(CPU *c) { return c->xmm[0].d[0]; }
static float x0f(CPU *c) { return c->xmm[0].f[0]; }
static uint32_t sd(CPU *c, double v) { c->xmm[0].d[0] = v; return 0; }
static uint32_t sf(CPU *c, float v) { c->xmm[0].f[0] = v; return 0; }
static uint32_t s_sin(CPU *c, uint32_t a) { (void)a; return sd(c, sin(x0d(c))); }
static uint32_t s_cos(CPU *c, uint32_t a) { (void)a; return sd(c, cos(x0d(c))); }
static uint32_t s_pow(CPU *c, uint32_t a) { (void)a; return sd(c, pow(x0d(c), c->xmm[1].d[0])); }
static uint32_t s_atan2(CPU *c, uint32_t a) { (void)a; return sd(c, atan2(x0d(c), c->xmm[1].d[0])); }
static uint32_t s_sinf(CPU *c, uint32_t a) { (void)a; return sf(c, sinf(x0f(c))); }
static uint32_t s_cosf(CPU *c, uint32_t a) { (void)a; return sf(c, cosf(x0f(c))); }
static uint32_t s_tanf(CPU *c, uint32_t a) { (void)a; return sf(c, tanf(x0f(c))); }
static uint32_t s_acosf(CPU *c, uint32_t a) { (void)a; return sf(c, acosf(x0f(c))); }
static uint32_t s_asinf(CPU *c, uint32_t a) { (void)a; return sf(c, asinf(x0f(c))); }
static uint32_t s_atanf(CPU *c, uint32_t a) { (void)a; return sf(c, atanf(x0f(c))); }
static uint32_t s_logf(CPU *c, uint32_t a) { (void)a; return sf(c, logf(x0f(c))); }
static uint32_t s_powf(CPU *c, uint32_t a) { (void)a; return sf(c, powf(x0f(c), c->xmm[1].f[0])); }

/* ---- msvcp100: std::numeric_limits<T>::min/max (static members: cdecl, no arguments) ---- */
static uint32_t l_u8max(CPU *c, uint32_t a) { (void)c; (void)a; return 0xFF; }
static uint32_t l_u32max(CPU *c, uint32_t a) { (void)c; (void)a; return 0xFFFFFFFFu; }
static uint32_t l_u64max(CPU *c, uint32_t a) { (void)a; ret64(c, ~0ull); return 0xFFFFFFFFu; }
static uint32_t l_u64min(CPU *c, uint32_t a) { (void)a; ret64(c, 0); return 0; }
static uint32_t l_s16min(CPU *c, uint32_t a) { (void)c; (void)a; return 0xFFFF8000u; }
static uint32_t l_s16max(CPU *c, uint32_t a) { (void)c; (void)a; return 0x7FFF; }
static uint32_t l_u16max(CPU *c, uint32_t a) { (void)c; (void)a; return 0xFFFF; }
static uint32_t l_s32min(CPU *c, uint32_t a) { (void)c; (void)a; return 0x80000000u; }
static uint32_t l_s32max(CPU *c, uint32_t a) { (void)c; (void)a; return 0x7FFFFFFFu; }
static uint32_t l_s64min(CPU *c, uint32_t a) { (void)a; ret64(c, 0x8000000000000000ull); return 0; }
static uint32_t l_s64max(CPU *c, uint32_t a) { (void)a; ret64(c, 0x7FFFFFFFFFFFFFFFull); return 0xFFFFFFFFu; }
static uint32_t l_zero(CPU *c, uint32_t a) { (void)a; c->edx = 0; return 0; }

#define M "msvcr100.dll"
#define P "msvcp100.dll"
const HleImport hle_crt[] = {
    XC(M, "_initterm", c_initterm), XC(M, "_initterm_e", c_initterm_e), XC(M, "__getmainargs", c_getmainargs),
    XC(M, "__set_app_type", c_zero), XC(M, "__setusermatherr", c_zero), XC(M, "_configthreadlocale", c_zero),
    XC(M, "_controlfp_s", c_controlfp_s), XC(M, "_except_handler4_common", c_except_handler), XC(M, "_except_handler3", c_except_handler),
    XC(M, "_XcptFilter", c_xcptfilter), XC(M, "_crt_debugger_hook", c_zero), XC(M, "_invoke_watson", c_invoke_watson),
    XC(M, "?terminate@@YAXXZ", c_terminate), XC(M, "_purecall", c_purecall), XC(M, "_amsg_exit", c_amsg_exit),
    XC(M, "_exit", c_exit), XC(M, "exit", c_exit), XC(M, "_cexit", c_zero), XC(M, "abort", c_abort),
    XC(M, "_onexit", c_onexit), XC(M, "__dllonexit", c_onexit), XC(M, "_lock", c_lock), XC(M, "_unlock", c_unlock),
    XC(M, "_set_abort_behavior", c_zero), XC(M, "_set_purecall_handler", c_zero),
    XC(M, "_beginthreadex", c_beginthreadex), XC(M, "_endthreadex", c_endthreadex),
    XC(M, "malloc", c_malloc), XC(M, "calloc", c_calloc), XC(M, "realloc", c_realloc), XC(M, "free", c_free),
    XC(M, "memcpy", c_memcpy), XC(M, "memmove", c_memcpy), XC(M, "memset", c_memset), XC(M, "memchr", c_memchr),
    XC(M, "strchr", c_strchr), XC(M, "strrchr", c_strrchr), XC(M, "strstr", c_strstr), XC(M, "strpbrk", c_strpbrk),
    XC(M, "strncmp", c_strncmp), XC(M, "_stricmp", c_stricmp), XC(M, "strncpy", c_strncpy), XC(M, "toupper", c_toupper),
    XC(M, "tolower", c_tolower), XC(M, "isalpha", c_isalpha), XC(M, "isdigit", c_isdigit), XC(M, "isalnum", c_isalnum),
    XC(M, "isspace", c_isspace), XC(M, "_ismbblead", c_ismbblead), XC(M, "atoi", c_atoi), XC(M, "strtoul", c_strtoul),
    XC(M, "atof", c_atof), XC(M, "strtod", c_strtod), XC(M, "_itoa", c_itoa), XC(M, "_itoa_s", c_itoa_s),
    XC(M, "wcsstr", c_wcsstr), XC(M, "wcstoul", c_wcstoul), XC(M, "wcstombs", c_wcstombs), XC(M, "strerror", c_strerror),
    XC(M, "_errno", c_errno), XC(M, "setlocale", c_setlocale), XC(M, "getenv", c_getenv), XC(M, "system", c_system),
    XC(M, "srand", c_srand), XC(M, "rand", c_rand), XC(M, "qsort", c_qsort),
    XC(M, "floor", c_floor), XC(M, "ceil", c_ceil), XC(M, "ldexp", c_ldexp), XC(M, "_hypot", c_hypot), XC(M, "modf", c_modf),
    XC(M, "_CIacos", c_CIacos), XC(M, "_CIcosh", c_CIcosh), XC(M, "_CIsinh", c_CIsinh), XC(M, "_CItanh", c_CItanh),
    XC(M, "_CIpow", c_CIpow), XC(M, "_CIfmod", c_CIfmod),
    XC(M, "__libm_sse2_sin", s_sin), XC(M, "__libm_sse2_cos", s_cos), XC(M, "__libm_sse2_pow", s_pow), XC(M, "__libm_sse2_atan2", s_atan2),
    XC(M, "__libm_sse2_sinf", s_sinf), XC(M, "__libm_sse2_cosf", s_cosf), XC(M, "__libm_sse2_tanf", s_tanf),
    XC(M, "__libm_sse2_acosf", s_acosf), XC(M, "__libm_sse2_asinf", s_asinf), XC(M, "__libm_sse2_atanf", s_atanf),
    XC(M, "__libm_sse2_logf", s_logf), XC(M, "__libm_sse2_powf", s_powf),
    XC(P, "?min@?$numeric_limits@E@std@@SAEXZ", l_zero), XC(P, "?max@?$numeric_limits@E@std@@SAEXZ", l_u8max),
    XC(P, "?min@?$numeric_limits@I@std@@SAIXZ", l_zero), XC(P, "?max@?$numeric_limits@I@std@@SAIXZ", l_u32max),
    XC(P, "?min@?$numeric_limits@_K@std@@SA_KXZ", l_u64min), XC(P, "?max@?$numeric_limits@_K@std@@SA_KXZ", l_u64max),
    XC(P, "?min@?$numeric_limits@F@std@@SAFXZ", l_s16min), XC(P, "?max@?$numeric_limits@F@std@@SAFXZ", l_s16max),
    XC(P, "?min@?$numeric_limits@G@std@@SAGXZ", l_zero), XC(P, "?max@?$numeric_limits@G@std@@SAGXZ", l_u16max),
    XC(P, "?min@?$numeric_limits@H@std@@SAHXZ", l_s32min), XC(P, "?max@?$numeric_limits@H@std@@SAHXZ", l_s32max),
    XC(P, "?min@?$numeric_limits@_J@std@@SA_JXZ", l_s64min), XC(P, "?max@?$numeric_limits@_J@std@@SA_JXZ", l_s64max),
    {NULL, NULL, 0, 0, NULL},
};
