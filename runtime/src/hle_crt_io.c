/* The Visual C++ 2010 runtime's files, printf and scanf families, and time (msvcr100.dll), for Don Bradman Cricket 14.
 *
 * A FILE is a 32-byte guest struct (as the game's code expects from __iob_func); its _file field (offset 16) is our index into
 * a table of host FILE*. Paths are Windows paths, mapped by host_path (C:\DBC14\... is the game folder, other C:\ paths the
 * app's data). printf and scanf read their arguments from guest memory (va_list = guest address).
 */
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "hle.h"
#include "hle_extra.h"

uint32_t k32_FindFirstFileA(CPU *c, uint32_t a);
uint32_t k32_FindNextFileA(CPU *c, uint32_t a);
uint32_t k32_FindClose(CPU *c, uint32_t a);
uint32_t k32_GetFullPathNameA(CPU *c, uint32_t a);
#define G(p) ((char *)HOST(p))

/* ---- printf: fmt is host text, arguments at guest address ap (advanced); wide: %s is UTF-16, %S narrow ---- */
typedef struct { char *b; size_t n, cap; } Buf;
static void put(Buf *o, const char *s, size_t n) {
    if (o->n + n + 1 > o->cap) { o->cap = (o->n + n + 1) * 2; o->b = realloc(o->b, o->cap); }
    memcpy(o->b + o->n, s, n); o->n += n; o->b[o->n] = 0;
}
static void w16_to_utf8(uint32_t p, int max, Buf *o) {
    for (int i = 0; max < 0 || i < max; i++) {
        uint32_t ch = R16(p + 2u * (uint32_t)i);
        if (!ch) break;
        char t[4]; size_t k;
        if (ch < 0x80) { t[0] = (char)ch; k = 1; }
        else if (ch < 0x800) { t[0] = (char)(0xC0 | ch >> 6); t[1] = (char)(0x80 | (ch & 63)); k = 2; }
        else { t[0] = (char)(0xE0 | ch >> 12); t[1] = (char)(0x80 | ((ch >> 6) & 63)); t[2] = (char)(0x80 | (ch & 63)); k = 3; }
        put(o, t, k);
    }
}
static char *gfmt(const char *f, uint32_t *ap, int wide) {
    Buf o = {0};
    put(&o, "", 0);
    while (*f) {
        if (*f != '%') { const char *q = strchr(f, '%'); size_t k = q ? (size_t)(q - f) : strlen(f); put(&o, f, k); f += k; continue; }
        const char *start = f++;
        if (*f == '%') { put(&o, "%", 1); f++; continue; }
        char spec[48]; size_t sl = 0;
        spec[sl++] = '%';
        while (strchr("-+ #0", *f) && sl < 40) spec[sl++] = *f++;
        int width = -1, prec = -1;
        if (*f == '*') { width = (int)R32(*ap); *ap += 4; f++; sl += (size_t)snprintf(spec + sl, 12, "%d", width); }
        else while (*f >= '0' && *f <= '9' && sl < 40) spec[sl++] = *f++;
        if (*f == '.') {
            spec[sl++] = *f++;
            if (*f == '*') { prec = (int)R32(*ap); *ap += 4; f++; sl += (size_t)snprintf(spec + sl, 12, "%d", prec); }
            else { prec = 0; while (*f >= '0' && *f <= '9' && sl < 40) { prec = prec * 10 + (*f - '0'); spec[sl++] = *f++; } }
        }
        int l64 = 0, lw = 0, lh = 0;                           /* I64 / ll: 8 bytes; l/w: wide; h: narrow */
        for (;;) {
            if (f[0] == 'I' && f[1] == '6' && f[2] == '4') { l64 = 1; f += 3; }
            else if (f[0] == 'I' && f[1] == '3' && f[2] == '2') f += 3;
            else if (*f == 'I' || *f == 'z' || *f == 't' || *f == 'j') f++;
            else if (f[0] == 'l' && f[1] == 'l') { l64 = 1; f += 2; }
            else if (*f == 'l' || *f == 'w') { lw = 1; f++; }
            else if (*f == 'h') { lh = 1; f++; }
            else if (*f == 'L') f++;
            else break;
        }
        char conv = *f ? *f++ : 0;
        char tmp[512];
        spec[sl] = 0;
        switch (conv) {
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': {
            if (l64) { uint64_t v = R64(*ap); *ap += 8; strcat(spec, "ll"); size_t k = strlen(spec); spec[k] = conv; spec[k + 1] = 0; snprintf(tmp, sizeof tmp, spec, v); }
            else { uint32_t v = R32(*ap); *ap += 4; size_t k = strlen(spec); spec[k] = conv; spec[k + 1] = 0;
                   if (lh) v = conv == 'd' || conv == 'i' ? (uint32_t)(int32_t)(int16_t)v : (uint16_t)v;
                   snprintf(tmp, sizeof tmp, spec, v); }
            put(&o, tmp, strlen(tmp)); break;
        }
        case 'p': { uint32_t v = R32(*ap); *ap += 4; snprintf(tmp, sizeof tmp, "%08X", v); put(&o, tmp, strlen(tmp)); break; }
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A': {
            double v; memcpy(&v, HOST(*ap), 8); *ap += 8;
            size_t k = strlen(spec); spec[k] = conv; spec[k + 1] = 0; snprintf(tmp, sizeof tmp, spec, v); put(&o, tmp, strlen(tmp)); break;
        }
        case 'c': case 'C': {
            uint32_t v = R32(*ap); *ap += 4;
            char ch[2] = {(char)(v < 256 ? v : '?'), 0};
            size_t k = strlen(spec); spec[k] = 's'; spec[k + 1] = 0; snprintf(tmp, sizeof tmp, spec, ch); put(&o, tmp, strlen(tmp)); break;
        }
        case 's': case 'S': {
            uint32_t p = R32(*ap); *ap += 4;
            int w16 = conv == 's' ? (wide ? !lh : lw) : (wide ? 0 : !lh);
            Buf s = {0}; put(&s, "", 0);
            if (!p) put(&s, "(null)", 6);
            else if (w16) w16_to_utf8(p, prec, &s);
            else put(&s, G(p), prec >= 0 ? strnlen(G(p), (size_t)prec) : strlen(G(p)));
            size_t k = strlen(spec); spec[k] = 's'; spec[k + 1] = 0;
            int need = snprintf(NULL, 0, spec, s.b);
            char *t = malloc((size_t)need + 1); snprintf(t, (size_t)need + 1, spec, s.b); put(&o, t, (size_t)need); free(t); free(s.b);
            break;
        }
        case 'n': { uint32_t p = R32(*ap); *ap += 4; if (p) W32(p, (uint32_t)o.n); break; }
        default: put(&o, start, (size_t)(f - start)); break;
        }
    }
    return o.b;
}
/* UTF-8 host text -> UTF-16 guest, at most n units with the NUL; returns units written without the NUL */
static uint32_t to_w16(const char *s, uint32_t dst, uint32_t n) {
    uint32_t k = 0;
    const uint8_t *u = (const uint8_t *)s;
    while (*u && k + 1 < n) {
        uint32_t ch = *u++;
        if (ch >= 0xE0 && u[0] && u[1]) { ch = (ch & 15) << 12 | (u[0] & 63u) << 6 | (u[1] & 63u); u += 2; }
        else if (ch >= 0xC0 && u[0]) { ch = (ch & 31) << 6 | (u[0] & 63u); u++; }
        W16(dst + 2 * k++, ch);
    }
    if (n) W16(dst + 2 * k, 0);
    return k;
}
static char *wstr(uint32_t p) { Buf b = {0}; put(&b, "", 0); w16_to_utf8(p, -1, &b); return b.b; }

/* sprintf-style results into a guest buffer */
static uint32_t out_n(uint32_t buf, uint32_t size, const char *s, int trunc_ret) {   /* size: with the NUL */
    size_t n = strlen(s);
    if (!size) return (uint32_t)n;
    if (n + 1 > size) { memcpy(G(buf), s, size); if (trunc_ret) return (uint32_t)-1; G(buf)[size - 1] = 0; return (uint32_t)-1; }
    memcpy(G(buf), s, n + 1);
    return (uint32_t)n;
}
static uint32_t c_sprintf(CPU *c, uint32_t a) { (void)c; uint32_t ap = a + 8; char *s = gfmt(G(ARG(1)), &ap, 0); size_t n = strlen(s); memcpy(G(ARG(0)), s, n + 1); free(s); return (uint32_t)n; }
static uint32_t c_sprintf_s(CPU *c, uint32_t a) { (void)c; uint32_t ap = a + 12; char *s = gfmt(G(ARG(2)), &ap, 0); uint32_t r = out_n(ARG(0), ARG(1), s, 0); free(s); return r; }
static uint32_t c_vsnprintf(CPU *c, uint32_t a) { (void)c; uint32_t ap = ARG(3); char *s = gfmt(G(ARG(2)), &ap, 0); uint32_t r = out_n(ARG(0), ARG(1), s, 1); free(s); return r; }
static uint32_t c_vsnprintf_s(CPU *c, uint32_t a) {            /* (buf, size, count, fmt, va) */
    (void)c;
    uint32_t ap = ARG(4); char *s = gfmt(G(ARG(3)), &ap, 0);
    uint32_t lim = ARG(2) == 0xFFFFFFFFu || ARG(2) + 1 > ARG(1) ? ARG(1) : ARG(2) + 1;
    uint32_t r = out_n(ARG(0), lim, s, 0); free(s); return r;
}
static uint32_t c_snwprintf(CPU *c, uint32_t a) {              /* (wchar_t *buf, size_t count, const wchar_t *fmt, ...) */
    (void)c;
    char *f = wstr(ARG(2)); uint32_t ap = a + 12; char *s = gfmt(f, &ap, 1); free(f);
    uint32_t n = to_w16(s, ARG(0), ARG(1) + 1);
    if (n > ARG(1)) n = ARG(1);
    int fits = strlen(s) <= ARG(1);
    free(s);
    return fits ? n : (uint32_t)-1;
}

/* ---- scanf: input and format are host text; results to the guest pointers at ap ---- */
static int gscan(const char *in, const char *f, uint32_t ap, int wide, int secure) {
    int n = 0; const char *s = in;
    while (*f) {
        if (*f == ' ' || *f == '\t' || *f == '\n') { while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++; f++; continue; }
        if (*f != '%') { if (*s != *f) break; s++; f++; continue; }
        f++;
        if (*f == '%') { if (*s != '%') break; s++; f++; continue; }
        int skip = 0, width = 0, l64 = 0, lw = 0, lh = 0, dbl = 0;
        if (*f == '*') { skip = 1; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        for (;;) {
            if (f[0] == 'I' && f[1] == '6' && f[2] == '4') { l64 = 1; f += 3; }
            else if (f[0] == 'l' && f[1] == 'l') { l64 = 1; f += 2; }
            else if (*f == 'l') { lw = 1; dbl = 1; f++; }
            else if (*f == 'h') { lh = 1; f++; }
            else if (*f == 'L' || *f == 'w') { if (*f == 'w') lw = 1; f++; }
            else break;
        }
        char conv = *f ? *f++ : 0;
        if (conv != 'c' && conv != '[' && conv != 'n') while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
        if (!*s && conv != 'n') return n ? n : -1;
        char tok[1024]; size_t k = 0, max = width ? (size_t)width : sizeof tok - 1;
        if (max > sizeof tok - 1) max = sizeof tok - 1;
        if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'x' || conv == 'X' || conv == 'o') {
            char *end; long long v;
            int base = conv == 'x' || conv == 'X' ? 16 : conv == 'o' ? 8 : conv == 'i' ? 0 : 10;
            size_t lim = width ? (size_t)width : strlen(s);
            memcpy(tok, s, lim < sizeof tok - 1 ? lim : sizeof tok - 1); tok[lim < sizeof tok - 1 ? lim : sizeof tok - 1] = 0;
            v = conv == 'u' || base == 16 ? (long long)strtoull(tok, &end, base) : strtoll(tok, &end, base);
            if (end == tok) break;
            s += end - tok;
            if (!skip) { uint32_t p = R32(ap); ap += 4; if (l64) W64(p, (uint64_t)v); else if (lh) W16(p, (uint16_t)v); else W32(p, (uint32_t)v); n++; }
        } else if (conv == 'f' || conv == 'e' || conv == 'g' || conv == 'E' || conv == 'G') {
            size_t lim = width ? (size_t)width : strlen(s);
            memcpy(tok, s, lim < sizeof tok - 1 ? lim : sizeof tok - 1); tok[lim < sizeof tok - 1 ? lim : sizeof tok - 1] = 0;
            char *end; double v = strtod(tok, &end);
            if (end == tok) break;
            s += end - tok;
            if (!skip) { uint32_t p = R32(ap); ap += 4; if (dbl) WF64(p, v); else WF32(p, (float)v); n++; }
        } else if (conv == 's' || conv == 'c' || conv == '[') {
            char set[256] = {0}; int neg = 0;
            if (conv == '[') {
                if (*f == '^') { neg = 1; f++; }
                if (*f == ']') { set[(uint8_t)']'] = 1; f++; }
                while (*f && *f != ']') { if (f[1] == '-' && f[2] && f[2] != ']') { for (int ch = (uint8_t)f[0]; ch <= (uint8_t)f[2]; ch++) set[ch] = 1; f += 3; } else set[(uint8_t)*f++] = 1; }
                if (*f == ']') f++;
            }
            if (conv == 'c') { max = width ? (size_t)width : 1; while (k < max && s[k]) { tok[k] = s[k]; k++; } }
            else while (k < max && s[k] && (conv == 's' ? !(s[k] == ' ' || s[k] == '\t' || s[k] == '\n' || s[k] == '\r') : (set[(uint8_t)s[k]] != neg))) { tok[k] = s[k]; k++; }
            if (!k) break;
            tok[k] = 0; s += k;
            if (!skip) {
                uint32_t p = R32(ap); ap += 4;
                uint32_t room = 0xFFFFFFFFu;
                if (secure) { room = R32(ap); ap += 4; }
                int w16 = wide ? !lh : lw;
                size_t want = conv == 'c' ? k : k + 1;
                if (want > room) { if (room) W8(p, 0); return n; }
                if (w16) { for (size_t i = 0; i < k; i++) W16(p + 2 * i, (uint8_t)tok[i]); if (conv != 'c') W16(p + 2 * k, 0); }
                else { memcpy(G(p), tok, k); if (conv != 'c') W8(p + k, 0); }
                n++;
            }
        } else if (conv == 'n') { if (!skip) { uint32_t p = R32(ap); ap += 4; W32(p, (uint32_t)(s - in)); } }
        else break;
    }
    return n;
}
static uint32_t c_sscanf(CPU *c, uint32_t a) { (void)c; return (uint32_t)gscan(G(ARG(0)), G(ARG(1)), a + 8, 0, 0); }
static uint32_t c_sscanf_s(CPU *c, uint32_t a) { (void)c; return (uint32_t)gscan(G(ARG(0)), G(ARG(1)), a + 8, 0, 1); }
static uint32_t c_swscanf(CPU *c, uint32_t a) { (void)c; char *i = wstr(ARG(0)), *f = wstr(ARG(1)); int r = gscan(i, f, a + 8, 1, 0); free(i); free(f); return (uint32_t)r; }

/* ---- files ---- */
#define NF 256
static FILE *files[NF];
static uint32_t iob;                                           /* stdin, stdout, stderr: 3 FILE structs of 32 bytes */
static pthread_mutex_t f_lock = PTHREAD_MUTEX_INITIALIZER;
static uint32_t c_iob_func(CPU *c, uint32_t a) {
    (void)c; (void)a;
    pthread_mutex_lock(&f_lock);
    if (!iob) { iob = gcalloc(32 * 20); for (uint32_t i = 0; i < 3; i++) W32(iob + 32 * i + 16, i); files[1] = stderr; files[2] = stderr; }
    pthread_mutex_unlock(&f_lock);
    return iob;
}
static FILE *hf(uint32_t g) {
    if (!g) return NULL;
    if (!iob) c_iob_func(NULL, 0);
    uint32_t i = R32(g + 16);
    return i < NF ? files[i] : NULL;
}
static uint32_t gf_new(FILE *h) {
    pthread_mutex_lock(&f_lock);
    if (!iob) { iob = gcalloc(32 * 20); for (uint32_t i = 0; i < 3; i++) W32(iob + 32 * i + 16, i); files[1] = stderr; files[2] = stderr; }
    uint32_t g = 0;
    for (uint32_t i = 3; i < NF; i++) if (!files[i]) { files[i] = h; g = gcalloc(32); W32(g + 16, i); W32(g + 12, 1); break; }
    pthread_mutex_unlock(&f_lock);
    return g;
}
static const char *mode_of(const char *m, char *o) {          /* "rt", "r+b", "wc", "ccs=..." -> binary host modes */
    size_t k = 0;
    for (; *m && *m != ',' && k < 4; m++) if (strchr("rwa+", *m)) o[k++] = *m;
    o[k++] = 'b'; o[k] = 0;
    return o;
}
static uint32_t open_file(const char *win, const char *mode) {
    char host[1100], md[8];
    host_path(win, host, sizeof host);
    FILE *h = fopen(host, mode_of(mode, md));
    if (!h) {
        static int told;
        if (told++ < 60) fprintf(stderr, "[crt] fopen(%s, %s): %s\n", win, mode, strerror(errno));
        crt_set_errno(errno);
        return 0;
    }
    uint32_t g = gf_new(h);
    if (!g) fclose(h);
    return g;
}
static uint32_t c_fopen(CPU *c, uint32_t a) { (void)c; return open_file(G(ARG(0)), G(ARG(1))); }
static uint32_t c_fopen_s(CPU *c, uint32_t a) { (void)c; uint32_t g = open_file(G(ARG(1)), G(ARG(2))); W32(ARG(0), g); return g ? 0 : 2; }
static uint32_t c_fclose(CPU *c, uint32_t a) {
    (void)c;
    uint32_t g = ARG(0), i = g ? R32(g + 16) : NF;
    if (i < 3 || i >= NF || !files[i]) return i < 3 ? 0 : (uint32_t)-1;
    fclose(files[i]); files[i] = NULL; gfree(g);
    return 0;
}
static uint32_t c_fread(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(3)); return h && ARG(1) ? (uint32_t)fread(HOST(ARG(0)), ARG(1), ARG(2), h) : 0; }
static uint32_t c_fwrite(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(3)); return h && ARG(1) ? (uint32_t)fwrite(HOST(ARG(0)), ARG(1), ARG(2), h) : 0; }
static uint32_t c_fseek(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); return h ? (uint32_t)fseek(h, (long)(int32_t)ARG(1), (int)ARG(2)) : (uint32_t)-1; }
static uint32_t c_ftell(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); return h ? (uint32_t)ftell(h) : (uint32_t)-1; }
static uint32_t c_fseeki64(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); return h ? (uint32_t)fseeko(h, (off_t)(int64_t)R64(a + 4), (int)ARG(3)) : (uint32_t)-1; }
static uint32_t c_ftelli64(CPU *c, uint32_t a) { FILE *h = hf(ARG(0)); int64_t v = h ? (int64_t)ftello(h) : -1; c->edx = (uint32_t)((uint64_t)v >> 32); return (uint32_t)v; }
static uint32_t c_feof(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); return h ? (uint32_t)(feof(h) != 0) : 1; }
static uint32_t c_ferror(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); return h ? (uint32_t)(ferror(h) != 0) : 1; }
static uint32_t c_clearerr(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); if (h) clearerr(h); return 0; }
static uint32_t c_fflush(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); if (h) fflush(h); return 0; }
static uint32_t c_setvbuf(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }
static uint32_t c_fgetc(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(0)); return h ? (uint32_t)fgetc(h) : (uint32_t)-1; }
static uint32_t c_ungetc(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(1)); return h ? (uint32_t)ungetc((int)ARG(0), h) : (uint32_t)-1; }
static uint32_t c_fgets(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(2)); return h && (int)ARG(1) > 0 && fgets(G(ARG(0)), (int)ARG(1), h) ? ARG(0) : 0; }
static uint32_t c_fputs(CPU *c, uint32_t a) { (void)c; FILE *h = hf(ARG(1)); return h ? (uint32_t)fputs(G(ARG(0)), h) : (uint32_t)-1; }
static uint32_t c_putchar(CPU *c, uint32_t a) { (void)c; fputc((int)ARG(0), stderr); return ARG(0); }
static uint32_t c_printf(CPU *c, uint32_t a) { (void)c; uint32_t ap = a + 4; char *s = gfmt(G(ARG(0)), &ap, 0); fputs(s, stderr); size_t n = strlen(s); free(s); return (uint32_t)n; }
static uint32_t c_fprintf(CPU *c, uint32_t a) {
    (void)c;
    uint32_t ap = a + 8; char *s = gfmt(G(ARG(1)), &ap, 0);
    FILE *h = hf(ARG(0)); size_t n = strlen(s);
    if (h) fputs(s, h);
    free(s);
    return (uint32_t)n;
}
static uint32_t c_fscanf(CPU *c, uint32_t a) {                 /* reads the rest of the line and scans it */
    (void)c;
    FILE *h = hf(ARG(0));
    char line[4096];
    if (!h || !fgets(line, sizeof line, h)) return (uint32_t)-1;
    return (uint32_t)gscan(line, G(ARG(1)), a + 8, 0, 0);
}
static uint32_t c_rename(CPU *c, uint32_t a) { (void)c; char x[1100], y[1100]; host_path(G(ARG(0)), x, sizeof x); host_path(G(ARG(1)), y, sizeof y); return rename(x, y) ? (crt_set_errno(errno), (uint32_t)-1) : 0; }
static uint32_t c_remove(CPU *c, uint32_t a) { (void)c; char x[1100]; host_path(G(ARG(0)), x, sizeof x); return unlink(x) ? (crt_set_errno(errno), (uint32_t)-1) : 0; }
static uint32_t c_mkdir(CPU *c, uint32_t a) { (void)c; char x[1100]; host_path(G(ARG(0)), x, sizeof x); return mkdir(x, 0755) ? (crt_set_errno(errno), (uint32_t)-1) : 0; }
static uint32_t c_tmpfile(CPU *c, uint32_t a) { (void)c; (void)a; FILE *h = tmpfile(); return h ? gf_new(h) : 0; }
static uint32_t c_tmpnam(CPU *c, uint32_t a) {
    static int n; static uint32_t buf;
    (void)c;
    char t[64]; snprintf(t, sizeof t, "C:\\Temp\\t%d.tmp", ++n);
    uint32_t o = ARG(0) ? ARG(0) : (buf ? buf : (buf = gcalloc(300)));
    memcpy(G(o), t, strlen(t) + 1);
    return o;
}
static uint32_t c_popen(CPU *c, uint32_t a) { (void)c; fprintf(stderr, "[crt] _popen(%s): not run\n", G(ARG(0))); return 0; }
static uint32_t c_open_osfhandle(CPU *c, uint32_t a) { (void)c; (void)a; return (uint32_t)-1; }
static uint32_t c_fdopen(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }
static uint32_t c_stat(CPU *c, uint32_t a) {                   /* _stat64i32(path, struct _stat64i32 *) */
    (void)c;
    char x[1100]; struct stat st;
    host_path(G(ARG(0)), x, sizeof x);
    if (stat(x, &st)) { crt_set_errno(ENOENT); return (uint32_t)-1; }
    uint32_t p = ARG(1);
    memset(HOST(p), 0, 48);
    W32(p, 2); W16(p + 6, (S_ISDIR(st.st_mode) ? 0x4000 : 0x8000) | 0x100 | 0x80 | 0x49 * S_ISDIR(st.st_mode)); W16(p + 8, 1); W32(p + 16, 2);
    W32(p + 20, (uint32_t)st.st_size); W64(p + 24, (uint64_t)st.st_atime); W64(p + 32, (uint64_t)st.st_mtime); W64(p + 40, (uint64_t)st.st_mtime);
    return 0;
}
static uint32_t c_fullpath(CPU *c, uint32_t a) {               /* (buf or NULL, rel, size): GetFullPathNameA */
    uint32_t buf = ARG(0), size = ARG(2);
    if (!buf) { size = 260; buf = gcalloc(size); }
    uint32_t t = gcalloc(16);
    W32(t, ARG(1)); W32(t + 4, size); W32(t + 8, buf); W32(t + 12, 0);
    uint32_t n = k32_GetFullPathNameA(c, t);
    gfree(t);
    return n && n < size ? buf : 0;
}
/* _findfirst64i32 / _findnext64i32: through FindFirstFileA; struct _finddata64i32_t: attrib, 3 times (64-bit), size, name[260] */
static void fd_from_w32(uint32_t fd, uint32_t w) {
    uint64_t t[3];
    for (int i = 0; i < 3; i++) { uint64_t ft = R64(w + 4 + 8 * (uint32_t)i); t[i] = ft > 116444736000000000ull ? (ft - 116444736000000000ull) / 10000000ull : 0; }
    W32(fd, R32(w)); W64(fd + 4, t[0]); W64(fd + 12, t[1]); W64(fd + 20, t[2]); W32(fd + 28, R32(w + 32));
    memcpy(HOST(fd + 32), HOST(w + 44), 260);
}
static uint32_t c_findfirst(CPU *c, uint32_t a) {
    uint32_t w = gcalloc(320 + 8), t = w + 320;
    W32(t, ARG(0)); W32(t + 4, w);
    uint32_t h = k32_FindFirstFileA(c, t);
    if (h == 0xFFFFFFFFu || !h) { gfree(w); crt_set_errno(ENOENT); return (uint32_t)-1; }
    fd_from_w32(ARG(1), w);
    gfree(w);
    return h;
}
static uint32_t c_findnext(CPU *c, uint32_t a) {
    uint32_t w = gcalloc(320 + 8), t = w + 320;
    W32(t, ARG(0)); W32(t + 4, w);
    uint32_t ok = k32_FindNextFileA(c, t);
    if (ok) fd_from_w32(ARG(1), w);
    gfree(w);
    if (!ok) { crt_set_errno(ENOENT); return (uint32_t)-1; }
    return 0;
}

/* ---- time ---- */
static uint32_t c_clock(CPU *c, uint32_t a) {
    static struct timespec t0; static int set;
    (void)c; (void)a;
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    if (!set) { t0 = t; set = 1; }
    return (uint32_t)((t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000);
}
static uint32_t c_time64(CPU *c, uint32_t a) { uint64_t v = (uint64_t)time(NULL); if (ARG(0)) W64(ARG(0), v); c->edx = (uint32_t)(v >> 32); return (uint32_t)v; }
static void tm_out(uint32_t p, const struct tm *t) {
    int v[9] = {t->tm_sec, t->tm_min, t->tm_hour, t->tm_mday, t->tm_mon, t->tm_year, t->tm_wday, t->tm_yday, t->tm_isdst};
    for (int i = 0; i < 9; i++) W32(p + 4 * (uint32_t)i, (uint32_t)v[i]);
}
static void tm_in(uint32_t p, struct tm *t) {
    memset(t, 0, sizeof *t);
    t->tm_sec = (int)R32(p); t->tm_min = (int)R32(p + 4); t->tm_hour = (int)R32(p + 8); t->tm_mday = (int)R32(p + 12); t->tm_mon = (int)R32(p + 16);
    t->tm_year = (int)R32(p + 20); t->tm_wday = (int)R32(p + 24); t->tm_yday = (int)R32(p + 28); t->tm_isdst = (int)R32(p + 32);
}
static uint32_t tm_buf(void) { static uint32_t b; if (!b) b = gcalloc(40); return b; }
static uint32_t c_localtime64(CPU *c, uint32_t a) { (void)c; time_t v = (time_t)(int64_t)R64(ARG(0)); struct tm t; if (!localtime_r(&v, &t)) return 0; tm_out(tm_buf(), &t); return tm_buf(); }
static uint32_t c_gmtime64(CPU *c, uint32_t a) { (void)c; time_t v = (time_t)(int64_t)R64(ARG(0)); struct tm t; if (!gmtime_r(&v, &t)) return 0; tm_out(tm_buf(), &t); return tm_buf(); }
static uint32_t c_localtime64_s(CPU *c, uint32_t a) { (void)c; time_t v = (time_t)(int64_t)R64(ARG(1)); struct tm t; if (!localtime_r(&v, &t)) return 22; tm_out(ARG(0), &t); return 0; }
static uint32_t c_mktime64(CPU *c, uint32_t a) { struct tm t; tm_in(ARG(0), &t); int64_t v = (int64_t)mktime(&t); tm_out(ARG(0), &t); c->edx = (uint32_t)((uint64_t)v >> 32); return (uint32_t)v; }
static uint32_t c_difftime64(CPU *c, uint32_t a) { st0_push(c, (double)((int64_t)R64(a) - (int64_t)R64(a + 8))); return 0; }
static uint32_t c_strftime(CPU *c, uint32_t a) {
    (void)c;
    struct tm t; tm_in(ARG(3), &t);
    char o[1024];
    size_t n = strftime(o, sizeof o, G(ARG(2)), &t);
    if (n + 1 > ARG(1)) return 0;
    memcpy(G(ARG(0)), o, n + 1);
    return (uint32_t)n;
}

#define M "msvcr100.dll"
const HleImport hle_crt_io[] = {
    XC(M, "sprintf", c_sprintf), XC(M, "sprintf_s", c_sprintf_s), XC(M, "_vsnprintf", c_vsnprintf), XC(M, "_vsnprintf_s", c_vsnprintf_s),
    XC(M, "_snwprintf", c_snwprintf), XC(M, "sscanf", c_sscanf), XC(M, "sscanf_s", c_sscanf_s), XC(M, "swscanf", c_swscanf),
    XC(M, "__iob_func", c_iob_func), XC(M, "fopen", c_fopen), XC(M, "fopen_s", c_fopen_s), XC(M, "fclose", c_fclose),
    XC(M, "fread", c_fread), XC(M, "fwrite", c_fwrite), XC(M, "fseek", c_fseek), XC(M, "ftell", c_ftell),
    XC(M, "_fseeki64", c_fseeki64), XC(M, "_ftelli64", c_ftelli64), XC(M, "feof", c_feof), XC(M, "ferror", c_ferror),
    XC(M, "clearerr", c_clearerr), XC(M, "fflush", c_fflush), XC(M, "setvbuf", c_setvbuf), XC(M, "fgetc", c_fgetc),
    XC(M, "getc", c_fgetc), XC(M, "ungetc", c_ungetc), XC(M, "fgets", c_fgets), XC(M, "fputs", c_fputs),
    XC(M, "putchar", c_putchar), XC(M, "printf", c_printf), XC(M, "fprintf", c_fprintf), XC(M, "fprintf_s", c_fprintf),
    XC(M, "fscanf", c_fscanf), XC(M, "rename", c_rename), XC(M, "remove", c_remove), XC(M, "_mkdir", c_mkdir),
    XC(M, "tmpfile", c_tmpfile), XC(M, "tmpnam", c_tmpnam), XC(M, "_popen", c_popen), XC(M, "_pclose", c_setvbuf),
    XC(M, "_open_osfhandle", c_open_osfhandle), XC(M, "_fdopen", c_fdopen), XC(M, "_stat64i32", c_stat),
    XC(M, "_fullpath", c_fullpath), XC(M, "_findfirst64i32", c_findfirst), XC(M, "_findnext64i32", c_findnext),
    XC(M, "clock", c_clock), XC(M, "_time64", c_time64), XC(M, "_localtime64", c_localtime64), XC(M, "_gmtime64", c_gmtime64),
    XC(M, "_localtime64_s", c_localtime64_s), XC(M, "_mktime64", c_mktime64), XC(M, "_difftime64", c_difftime64),
    XC(M, "strftime", c_strftime),
    {NULL, NULL, 0, 0, NULL},
};
