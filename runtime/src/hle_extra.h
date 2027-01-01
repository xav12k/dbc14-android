/* Tables of Windows functions beyond imports_list.h (Don Bradman Cricket 14: the C runtime msvcr100/msvcp100, D3DX9, DirectInput,
 * msacm32, winhttp and more), each {dll, name, nargs, conv, fn}, ended by a NULL dll. hle_find looks here after the main table. */
#ifndef USF_HLE_EXTRA_H
#define USF_HLE_EXTRA_H
#include "hle.h"
extern const HleImport hle_crt[], hle_crt_io[], hle_more_dlls[], hle_d3dx[];
#define X(dll, name, n, fn) {dll, name, n, CONV_STDCALL, fn}
#define XC(dll, name, fn) {dll, name, 0, CONV_CDECL, fn}
/* x87 and SSE results of the C runtime's maths */
static inline void st0_push(CPU *c, double v) { c->top = (c->top - 1u) & 7u; c->st[c->top & 7u] = v; }
static inline double st0_pop(CPU *c) { double v = c->st[c->top & 7u]; c->top = (c->top + 1u) & 7u; return v; }
static inline double st_get(CPU *c, int i) { return c->st[(c->top + (unsigned)i) & 7u]; }
static inline double argd(uint32_t at) { double d; memcpy(&d, HOST(at), 8); return d; }
uint32_t guest_str(const char *s);                          /* a lasting guest copy of a host string (hle_crt.c) */
void crt_set_errno(int e);
#endif
