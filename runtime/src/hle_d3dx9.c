/* The D3DX 9 functions Don Bradman Cricket 14 imports (d3dx9_43.dll): textures from files in memory (DDS as they are; PNG, JPEG,
 * TGA and BMP decoded to A8R8G8B8 with stb_image), the image info of such a file, a shader's input semantics and its constant
 * table (an ID3DXConstantTable object that sets the constants on the device). D3DXCompileShader (compiling HLSL text) is not
 * possible here: it answers E_FAIL and the log names the entry point and profile, so a later phase knows whether it is used.
 *
 * The device and the textures are the game's Direct3D 9 objects (the runtime's, dxvk_bridge.c): their methods are called
 * through their vtables (COM: stdcall, `this` first).
 */
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "hle.h"
#include "hle_extra.h"

#if defined(__has_include)
#if __has_include("stb_image.h")
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"
#define HAVE_STB 1
#endif
#endif

#define E_FAIL 0x80004005u
#define D3DERR_INVALIDCALL 0x8876086Cu
#define D3DXERR_INVALIDDATA 0x88760B59u

static uint32_t vcall(CPU *c, uint32_t obj, int slot, int n, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9) {
    uint32_t fn = R32(R32(obj) + 4u * (uint32_t)slot);
    switch (n) {
    case 0: return guest_call(c, fn, CONV_STDCALL, 1, obj);
    case 1: return guest_call(c, fn, CONV_STDCALL, 2, obj, a1);
    case 2: return guest_call(c, fn, CONV_STDCALL, 3, obj, a1, a2);
    case 3: return guest_call(c, fn, CONV_STDCALL, 4, obj, a1, a2, a3);
    case 4: return guest_call(c, fn, CONV_STDCALL, 5, obj, a1, a2, a3, a4);
    case 5: return guest_call(c, fn, CONV_STDCALL, 6, obj, a1, a2, a3, a4, a5);
    case 7: return guest_call(c, fn, CONV_STDCALL, 8, obj, a1, a2, a3, a4, a5, a6, a7);
    case 8: return guest_call(c, fn, CONV_STDCALL, 9, obj, a1, a2, a3, a4, a5, a6, a7, a8);
    default: return guest_call(c, fn, CONV_STDCALL, 10, obj, a1, a2, a3, a4, a5, a6, a7, a8, a9);
    }
}
#define V0(o, s) vcall(c, o, s, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
enum { DEV_CreateTexture = 23, DEV_CreateVolumeTexture = 24, DEV_CreateCubeTexture = 25, DEV_UpdateTexture = 31,
       DEV_SetVSConstF = 94, DEV_SetVSConstI = 96, DEV_SetVSConstB = 98, DEV_SetPSConstF = 109, DEV_SetPSConstI = 111, DEV_SetPSConstB = 113 };

/* ---- DDS ---- */
#define FOURCC(a, b, c, d) ((uint32_t)(a) | (uint32_t)(b) << 8 | (uint32_t)(c) << 16 | (uint32_t)(d) << 24)
typedef struct { uint32_t w, h, d, mips, fmt, bpp, block, faces, volume; const uint8_t *data; size_t size; int rgb24; } Dds;
static int dds_parse(const uint8_t *p, size_t n, Dds *o) {
    memset(o, 0, sizeof *o);
    if (n < 128 || memcmp(p, "DDS ", 4)) return 0;
    uint32_t flags = *(const uint32_t *)(p + 8);
    o->h = *(const uint32_t *)(p + 12); o->w = *(const uint32_t *)(p + 16);
    o->d = (flags & 0x800000u) ? *(const uint32_t *)(p + 24) : 1;
    o->mips = (flags & 0x20000u) ? *(const uint32_t *)(p + 28) : 1;
    if (!o->mips) o->mips = 1;
    if (!o->d) o->d = 1;
    const uint8_t *pf = p + 76;
    uint32_t pflags = *(const uint32_t *)(pf + 4), cc = *(const uint32_t *)(pf + 8), bits = *(const uint32_t *)(pf + 12);
    uint32_t rm = *(const uint32_t *)(pf + 16), gm = *(const uint32_t *)(pf + 20), bm = *(const uint32_t *)(pf + 24), am = *(const uint32_t *)(pf + 28);
    uint32_t caps2 = *(const uint32_t *)(p + 112);
    o->faces = (caps2 & 0x200u) ? 6 : 1;
    o->volume = (caps2 & 0x200000u) != 0;
    if (pflags & 4u) {                                        /* a FourCC: DXTn, or a D3DFMT number */
        if (cc == FOURCC('D', 'X', '1', '0')) { fprintf(stderr, "[d3dx] DDS with a DX10 header: not supported\n"); return 0; }
        o->fmt = cc;
        if (cc == FOURCC('D', 'X', 'T', '1')) o->block = 8;
        else if (cc == FOURCC('D', 'X', 'T', '2') || cc == FOURCC('D', 'X', 'T', '3') || cc == FOURCC('D', 'X', 'T', '4') || cc == FOURCC('D', 'X', 'T', '5') ||
                 cc == FOURCC('A', 'T', 'I', '2') || cc == FOURCC('A', 'T', 'I', '1')) o->block = cc == FOURCC('A', 'T', 'I', '1') ? 8 : 16;
        else if (cc == 111) o->bpp = 16; else if (cc == 112) o->bpp = 32; else if (cc == 113) o->bpp = 64;
        else if (cc == 114) o->bpp = 32; else if (cc == 115) o->bpp = 64; else if (cc == 116) o->bpp = 128; else if (cc == 36) o->bpp = 64;
        else { fprintf(stderr, "[d3dx] DDS FourCC %08x: not supported\n", cc); return 0; }
    } else {
        o->bpp = bits;
        if (bits == 32) o->fmt = rm == 0xFF0000u ? (am ? 21 : 22) : (am ? 32 : 33);          /* A8R8G8B8 X8R8G8B8 A8B8G8R8 X8B8G8R8 */
        else if (bits == 24) { o->fmt = 22; o->rgb24 = 1; }                                  /* R8G8B8 -> X8R8G8B8 */
        else if (bits == 16) o->fmt = gm == 0x7E0u ? 23 : am == 0x8000u ? 25 : am == 0xF000u ? 26 : (pflags & 0x20000u) ? 51 : gm == 0x3E0u ? 24 : 26;
        else if (bits == 8) o->fmt = (pflags & 2u) && !(pflags & 0x20000u) ? 28 : 50;     /* A8 or L8 */
        else { fprintf(stderr, "[d3dx] DDS with %u bits a pixel: not supported\n", bits); return 0; }
        (void)bm;
    }
    o->data = p + 128; o->size = n - 128;
    return 1;
}
static size_t lvl_pitch(const Dds *d, uint32_t w) { return d->block ? (size_t)((w + 3) / 4) * d->block : (size_t)w * (d->rgb24 ? 3 : d->bpp / 8); }
static uint32_t lvl_rows(const Dds *d, uint32_t h) { return d->block ? (h + 3) / 4 : h; }
static void copy_rows(const Dds *d, uint8_t *dst, uint32_t pitch, const uint8_t *src, uint32_t w, uint32_t h) {
    size_t sp = lvl_pitch(d, w);
    for (uint32_t y = 0; y < lvl_rows(d, h); y++) {
        if (d->rgb24) { for (uint32_t x = 0; x < w; x++) { const uint8_t *s = src + y * sp + 3 * x; uint8_t *o = dst + (size_t)y * pitch + 4 * x; o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; o[3] = 255; } }
        else memcpy(dst + (size_t)y * pitch, src + y * sp, sp);
    }
}
static int want_levels(uint32_t asked, uint32_t file) {
    if (asked == 0 || asked >= 0xFFFFFFF0u) return (int)file;  /* D3DX_DEFAULT, D3DX_FROM_FILE */
    return (int)(asked < file ? asked : file);
}
static void info_out(uint32_t p, uint32_t w, uint32_t h, uint32_t d, uint32_t mips, uint32_t fmt, uint32_t rtype, uint32_t ff) {
    if (!p) return;
    W32(p, w); W32(p + 4, h); W32(p + 8, d); W32(p + 12, mips); W32(p + 16, fmt); W32(p + 20, rtype); W32(p + 24, ff);
}

/* a decoded picture (PNG, JPEG, TGA, BMP) as one-level A8R8G8B8 data */
static uint8_t *decode_image(const uint8_t *p, size_t n, int *w, int *h) {
#ifdef HAVE_STB
    int ch;
    uint8_t *rgba = stbi_load_from_memory(p, (int)n, w, h, &ch, 4);
    if (!rgba) return NULL;
    for (long i = 0; i < (long)*w * *h; i++) { uint8_t t = rgba[4 * i]; rgba[4 * i] = rgba[4 * i + 2]; rgba[4 * i + 2] = t; }   /* RGBA -> BGRA */
    return rgba;
#else
    (void)p; (void)n; (void)w; (void)h;
    return NULL;
#endif
}
static void bad_file(const uint8_t *p, size_t n) {
    static int told;
    if (told++ < 20) fprintf(stderr, "[d3dx] texture file not readable (%zu bytes, starts %02x %02x %02x %02x)\n", n, n > 0 ? p[0] : 0, n > 1 ? p[1] : 0, n > 2 ? p[2] : 0, n > 3 ? p[3] : 0);
}

/* D3DXCreateTextureFromFileInMemoryEx(dev, data, size, w, h, mips, usage, fmt, pool, filter, mipfilter, colorkey, info, palette, out) */
static uint32_t x_tex(CPU *c, uint32_t a) {
    uint32_t dev = ARG(0), usage = ARG(6), pool = ARG(8), info = ARG(12), out = ARG(14);
    const uint8_t *p = HOST(ARG(1));
    size_t n = ARG(2);
    Dds d; int w = 0, h = 0; uint8_t *pic = NULL;
    if (!dds_parse(p, n, &d) || d.faces != 1 || d.volume) {
        if (d.faces == 6 || d.volume) { bad_file(p, n); return D3DXERR_INVALIDDATA; }
        pic = decode_image(p, n, &w, &h);
        if (!pic) { bad_file(p, n); return D3DXERR_INVALIDDATA; }
        memset(&d, 0, sizeof d); d.w = (uint32_t)w; d.h = (uint32_t)h; d.d = 1; d.mips = 1; d.fmt = 21; d.bpp = 32; d.faces = 1; d.data = pic; d.size = (size_t)w * h * 4;
    }
    int levels = want_levels(ARG(5), d.mips);
    int stage = pool == 0 && !(usage & 0x200u);               /* DEFAULT pool (not DYNAMIC): filled through a SYSTEMMEM copy */
    uint32_t slot = gcalloc(16), tex = 0, tmp = 0;
    uint32_t hr = vcall(c, dev, DEV_CreateTexture, 8, d.w, d.h, (uint32_t)levels, stage ? 0 : usage, d.fmt, stage ? 2 : pool, slot, 0, 0);
    if (hr) { fprintf(stderr, "[d3dx] CreateTexture %ux%u format %u: %08x\n", d.w, d.h, d.fmt, hr); gfree(slot); free(pic); return hr; }
    tex = R32(slot);
    const uint8_t *src = d.data;
    uint32_t lr = gcalloc(16);
    for (int l = 0; l < levels; l++) {
        uint32_t lw = d.w >> l ? d.w >> l : 1, lh = d.h >> l ? d.h >> l : 1;
        size_t bytes = lvl_pitch(&d, lw) * lvl_rows(&d, lh);
        if ((size_t)(src - d.data) + bytes > d.size) break;
        if (!vcall(c, tex, 19, 4, (uint32_t)l, lr, 0, 0, 0, 0, 0, 0, 0)) {
            copy_rows(&d, HOST(R32(lr + 4)), R32(lr), src, lw, lh);
            vcall(c, tex, 20, 1, (uint32_t)l, 0, 0, 0, 0, 0, 0, 0, 0);
        }
        src += bytes;
    }
    gfree(lr);
    if (stage) {
        tmp = tex;
        hr = vcall(c, dev, DEV_CreateTexture, 8, d.w, d.h, (uint32_t)levels, usage, d.fmt, pool, slot, 0, 0);
        if (hr) { V0(tmp, 2); gfree(slot); free(pic); return hr; }
        tex = R32(slot);
        vcall(c, dev, DEV_UpdateTexture, 2, tmp, tex, 0, 0, 0, 0, 0, 0, 0);
        V0(tmp, 2);
    }
    gfree(slot);
    info_out(info, d.w, d.h, 1, d.mips, d.fmt, 3, pic ? 3 : 4);
    free(pic);
    W32(out, tex);
    return 0;
}
/* D3DXCreateCubeTextureFromFileInMemoryEx(dev, data, size, edge, mips, usage, fmt, pool, filter, mipfilter, colorkey, info, palette, out) */
static uint32_t x_cube(CPU *c, uint32_t a) {
    uint32_t dev = ARG(0), usage = ARG(5), pool = ARG(7), info = ARG(11), out = ARG(13);
    Dds d;
    if (!dds_parse(HOST(ARG(1)), ARG(2), &d) || d.faces != 6) { bad_file(HOST(ARG(1)), ARG(2)); return D3DXERR_INVALIDDATA; }
    int levels = want_levels(ARG(4), d.mips), stage = pool == 0 && !(usage & 0x200u);
    uint32_t slot = gcalloc(16), lr = gcalloc(16);
    uint32_t hr = vcall(c, dev, DEV_CreateCubeTexture, 7, d.w, (uint32_t)levels, stage ? 0 : usage, d.fmt, stage ? 2 : pool, slot, 0, 0, 0);
    if (hr) { gfree(slot); gfree(lr); return hr; }
    uint32_t tex = R32(slot);
    const uint8_t *src = d.data;
    for (uint32_t f = 0; f < 6; f++) for (uint32_t l = 0; l < d.mips; l++) {
        uint32_t lw = d.w >> l ? d.w >> l : 1;
        size_t bytes = lvl_pitch(&d, lw) * lvl_rows(&d, lw);
        if ((size_t)(src - d.data) + bytes > d.size) break;
        if ((int)l < levels && !vcall(c, tex, 19, 5, f, l, lr, 0, 0, 0, 0, 0, 0)) {
            copy_rows(&d, HOST(R32(lr + 4)), R32(lr), src, lw, lw);
            vcall(c, tex, 20, 2, f, l, 0, 0, 0, 0, 0, 0, 0);
        }
        src += bytes;
    }
    if (stage) {
        uint32_t tmp = tex;
        hr = vcall(c, dev, DEV_CreateCubeTexture, 7, d.w, (uint32_t)levels, usage, d.fmt, pool, slot, 0, 0, 0);
        if (!hr) { tex = R32(slot); vcall(c, dev, DEV_UpdateTexture, 2, tmp, tex, 0, 0, 0, 0, 0, 0, 0); }
        V0(tmp, 2);
        if (hr) { gfree(slot); gfree(lr); return hr; }
    }
    gfree(slot); gfree(lr);
    info_out(info, d.w, d.h, 1, d.mips, d.fmt, 5, 4);
    W32(out, tex);
    return 0;
}
/* D3DXCreateVolumeTextureFromFileInMemoryEx(dev, data, size, w, h, depth, mips, usage, fmt, pool, filter, mipfilter, colorkey, info, palette, out) */
static uint32_t x_volume(CPU *c, uint32_t a) {
    uint32_t dev = ARG(0), usage = ARG(7), pool = ARG(9), info = ARG(13), out = ARG(15);
    Dds d;
    if (!dds_parse(HOST(ARG(1)), ARG(2), &d) || !d.volume) { bad_file(HOST(ARG(1)), ARG(2)); return D3DXERR_INVALIDDATA; }
    int levels = want_levels(ARG(6), d.mips), stage = pool == 0 && !(usage & 0x200u);
    uint32_t slot = gcalloc(16), lb = gcalloc(16);
    uint32_t hr = vcall(c, dev, DEV_CreateVolumeTexture, 9, d.w, d.h, d.d, (uint32_t)levels, stage ? 0 : usage, d.fmt, stage ? 2 : pool, slot, 0);
    if (hr) { gfree(slot); gfree(lb); return hr; }
    uint32_t tex = R32(slot);
    const uint8_t *src = d.data;
    for (int l = 0; l < levels; l++) {
        uint32_t lw = d.w >> l ? d.w >> l : 1, lh = d.h >> l ? d.h >> l : 1, ld = d.d >> l ? d.d >> l : 1;
        size_t slice = lvl_pitch(&d, lw) * lvl_rows(&d, lh);
        if ((size_t)(src - d.data) + slice * ld > d.size) break;
        if (!vcall(c, tex, 19, 4, (uint32_t)l, lb, 0, 0, 0, 0, 0, 0, 0)) {
            for (uint32_t z = 0; z < ld; z++) copy_rows(&d, HOST(R32(lb + 8)) + (size_t)z * R32(lb + 4), R32(lb), src + z * slice, lw, lh);
            vcall(c, tex, 20, 1, (uint32_t)l, 0, 0, 0, 0, 0, 0, 0, 0);
        }
        src += slice * ld;
    }
    if (stage) {
        uint32_t tmp = tex;
        hr = vcall(c, dev, DEV_CreateVolumeTexture, 9, d.w, d.h, d.d, (uint32_t)levels, usage, d.fmt, pool, slot, 0);
        if (!hr) { tex = R32(slot); vcall(c, dev, DEV_UpdateTexture, 2, tmp, tex, 0, 0, 0, 0, 0, 0, 0); }
        V0(tmp, 2);
        if (hr) { gfree(slot); gfree(lb); return hr; }
    }
    gfree(slot); gfree(lb);
    info_out(info, d.w, d.h, d.d, d.mips, d.fmt, 4, 4);
    W32(out, tex);
    return 0;
}
static uint32_t x_image_info(CPU *c, uint32_t a) {            /* (data, size, D3DXIMAGE_INFO *) */
    (void)c;
    Dds d;
    const uint8_t *p = HOST(ARG(0));
    if (dds_parse(p, ARG(1), &d)) { info_out(ARG(2), d.w, d.h, d.d, d.mips, d.fmt, d.faces == 6 ? 5 : d.volume ? 4 : 3, 4); return 0; }
#ifdef HAVE_STB
    int w, h, ch;
    if (stbi_info_from_memory(p, (int)ARG(1), &w, &h, &ch)) { info_out(ARG(2), (uint32_t)w, (uint32_t)h, 1, 1, 21, 3, 3); return 0; }
#endif
    bad_file(p, ARG(1));
    return D3DXERR_INVALIDDATA;
}
static uint32_t x_save_tex(CPU *c, uint32_t a) { (void)c; (void)a; static int n; if (n++ < 3) fprintf(stderr, "[d3dx] D3DXSaveTextureToFileInMemory: not supported\n"); return E_FAIL; }
static uint32_t x_compile(CPU *c, uint32_t a) {               /* (src, len, defines, include, function, profile, flags, shader**, errors**, table**) */
    (void)c;
    static int n;
    if (n++ < 30) fprintf(stderr, "[d3dx] D3DXCompileShader(%s, %s, %u bytes of HLSL): not possible here\n", ARG(4) ? (char *)HOST(ARG(4)) : "?", ARG(5) ? (char *)HOST(ARG(5)) : "?", ARG(1));
    if (ARG(7)) W32(ARG(7), 0);
    if (ARG(8)) W32(ARG(8), 0);
    if (ARG(9)) W32(ARG(9), 0);
    return E_FAIL;
}

/* ---- shader bytecode: tokens after the version token; comments 0xFFFE (length in bits 16-30); end 0x0000FFFF ---- */
static uint32_t x_input_semantics(CPU *c, uint32_t a) {       /* (function, D3DXSEMANTIC *out or NULL, UINT *count) */
    (void)c;
    uint32_t p = ARG(0) + 4, n = 0;
    for (int guard = 0; guard < 65536; guard++) {
        uint32_t t = R32(p);
        if (t == 0x0000FFFFu) break;
        if ((t & 0xFFFF) == 0xFFFE) { p += 4 + 4 * ((t >> 16) & 0x7FFF); continue; }
        uint32_t len = (t >> 24) & 15;
        if ((t & 0xFFFF) == 0x1F) {                           /* dcl: usage token, then the register */
            uint32_t u = R32(p + 4), r = R32(p + 8);
            uint32_t type = ((r >> 28) & 7) | ((r >> 8) & 0x18);
            if (type == 1) { if (ARG(1)) { W32(ARG(1) + 8 * n, u & 31); W32(ARG(1) + 8 * n + 4, (u >> 16) & 15); } n++; }
        }
        p += 4 + 4 * len;
    }
    if (ARG(2)) W32(ARG(2), n);
    return 0;
}

/* ---- ID3DXConstantTable ---- */
typedef struct { uint32_t name, set, reg, count, cls, type, rows, cols, elems, members, bytes, defval; } Const;
typedef struct { uint32_t self, blob, blob_size, creator, version, n, consts, handles; int pixel; } Table;
#define TB(o) ((Table *)HOST((o) + 16))                          /* the object: vtable pointer, then our data */
static uint32_t ct_find(uint32_t o, uint32_t h) {            /* a handle (ours) or a name: the constant's guest address */
    Table *t = TB(o);
    if (!h) return 0;
    if (h >= t->handles && h < t->handles + 4 * t->n) return t->consts + 48 * ((h - t->handles) / 4);
    const char *nm = (const char *)HOST(h);
    for (uint32_t i = 0; i < t->n; i++) if (!strcmp((const char *)HOST(R32(t->consts + 48 * i)), nm)) return t->consts + 48 * i;
    return 0;
}
static uint32_t handle_of(uint32_t o, uint32_t k) { Table *t = TB(o); return t->handles + 4 * ((k - t->consts) / 48); }
static uint32_t ct_qi(CPU *c, uint32_t a) { (void)c; W32(ARG(2), ARG(0)); return 0; }
static uint32_t ct_ref(CPU *c, uint32_t a) { (void)c; (void)a; return 1; }
static uint32_t ct_bufptr(CPU *c, uint32_t a) { (void)c; return TB(ARG(0))->blob; }
static uint32_t ct_bufsize(CPU *c, uint32_t a) { (void)c; return TB(ARG(0))->blob_size; }
static uint32_t ct_desc(CPU *c, uint32_t a) { (void)c; Table *t = TB(ARG(0)); W32(ARG(1), t->creator); W32(ARG(1) + 4, t->version); W32(ARG(1) + 8, t->n); return 0; }
static uint32_t ct_cdesc(CPU *c, uint32_t a) {                /* (this, h, desc[], count*) */
    (void)c;
    uint32_t k = ct_find(ARG(0), ARG(1));
    if (!k) return D3DERR_INVALIDCALL;
    if (ARG(2)) memcpy(HOST(ARG(2)), HOST(k), 48);
    if (ARG(3)) W32(ARG(3), 1);
    return 0;
}
static uint32_t ct_sampler(CPU *c, uint32_t a) { (void)c; uint32_t k = ct_find(ARG(0), ARG(1)); return k && R32(k + 4) == 3 ? R32(k + 8) : 0xFFFFFFFFu; }
static uint32_t ct_constant(CPU *c, uint32_t a) {             /* (this, parent, index): top-level only */
    (void)c;
    Table *t = TB(ARG(0));
    if (ARG(1)) return 0;
    return ARG(2) < t->n ? t->handles + 4 * ARG(2) : 0;
}
static uint32_t ct_byname(CPU *c, uint32_t a) {               /* (this, parent, name) */
    (void)c;
    if (ARG(1)) return 0;
    uint32_t k = ct_find(ARG(0), ARG(2));
    return k ? handle_of(ARG(0), k) : 0;
}
static uint32_t ct_element(CPU *c, uint32_t a) { (void)c; return ARG(2) == 0 ? ARG(1) : 0; }
/* writes vec4 registers of a constant: floats f (4 per register), as many registers as it has and we were given */
static uint32_t set_regs(CPU *c, uint32_t o, uint32_t dev, uint32_t k, const float *f, uint32_t nregs) {
    Table *t = TB(o);
    uint32_t set = R32(k + 4), reg = R32(k + 8), cnt = R32(k + 12);
    if (nregs > cnt) nregs = cnt;
    if (!nregs) return 0;
    uint32_t buf = gmalloc(16 * nregs);
    if (set == 2) {
        memcpy(HOST(buf), f, 16 * nregs);
        vcall(c, dev, t->pixel ? DEV_SetPSConstF : DEV_SetVSConstF, 3, reg, buf, nregs, 0, 0, 0, 0, 0, 0);
    } else if (set == 1) {
        for (uint32_t i = 0; i < 4 * nregs; i++) W32(buf + 4 * i, (uint32_t)(int32_t)f[i]);
        vcall(c, dev, t->pixel ? DEV_SetPSConstI : DEV_SetVSConstI, 3, reg, buf, nregs, 0, 0, 0, 0, 0, 0);
    } else if (set == 0) {
        for (uint32_t i = 0; i < nregs; i++) W32(buf + 4 * i, f[4 * i] != 0.0f);
        vcall(c, dev, t->pixel ? DEV_SetPSConstB : DEV_SetVSConstB, 3, reg, buf, nregs, 0, 0, 0, 0, 0, 0);
    }
    gfree(buf);
    return 0;
}
/* scalars and vectors: each element fills one register with its columns; a float array of n values */
static uint32_t set_floats(CPU *c, uint32_t o, uint32_t dev, uint32_t h, const float *v, uint32_t n) {
    uint32_t k = ct_find(o, h);
    if (!k) return D3DERR_INVALIDCALL;
    uint32_t cls = R32(k + 16), cols = R32(k + 28) ? R32(k + 28) : 1, rows = R32(k + 24) ? R32(k + 24) : 1, cnt = R32(k + 12);
    float *f = calloc(4 * (cnt ? cnt : 1), sizeof(float));
    if (cls >= 2 && cls <= 3) {                               /* a matrix given as floats: row by row */
        for (uint32_t r = 0, i = 0; r < cnt && i < n; r++) for (uint32_t q = 0; q < 4 && i < n; q++) f[4 * r + q] = v[i++];
        (void)rows;
    } else {
        uint32_t i = 0;
        for (uint32_t r = 0; r < cnt && i < n; r++) for (uint32_t q = 0; q < cols && q < 4 && i < n; q++) f[4 * r + q] = v[i++];
        n = (n + cols - 1) / cols * 4;
    }
    uint32_t r = set_regs(c, o, dev, k, f, cnt);
    free(f);
    return r;
}
static uint32_t ct_setfloat(CPU *c, uint32_t a) { float v; memcpy(&v, HOST(a + 12), 4); return set_floats(c, ARG(0), ARG(1), ARG(2), &v, 1); }
static uint32_t ct_setfloatarr(CPU *c, uint32_t a) { return set_floats(c, ARG(0), ARG(1), ARG(2), (const float *)HOST(ARG(3)), ARG(4)); }
static uint32_t ct_setint(CPU *c, uint32_t a) { float v = (float)(int32_t)ARG(3); return set_floats(c, ARG(0), ARG(1), ARG(2), &v, 1); }
static uint32_t ct_setintarr(CPU *c, uint32_t a) {
    float *v = calloc(ARG(4) + 1, sizeof(float));
    for (uint32_t i = 0; i < ARG(4); i++) v[i] = (float)(int32_t)R32(ARG(3) + 4 * i);
    uint32_t r = set_floats(c, ARG(0), ARG(1), ARG(2), v, ARG(4));
    free(v);
    return r;
}
static uint32_t ct_setvector(CPU *c, uint32_t a) {            /* one D3DXVECTOR4 per register */
    uint32_t k = ct_find(ARG(0), ARG(2));
    return k ? set_regs(c, ARG(0), ARG(1), k, (const float *)HOST(ARG(3)), 1) : D3DERR_INVALIDCALL;
}
static uint32_t ct_setvectorarr(CPU *c, uint32_t a) {
    uint32_t k = ct_find(ARG(0), ARG(2));
    return k ? set_regs(c, ARG(0), ARG(1), k, (const float *)HOST(ARG(3)), ARG(4)) : D3DERR_INVALIDCALL;
}
/* matrices: D3DXMATRIX is row-major 4x4; a column_major HLSL matrix (class 3) takes its columns, so the transpose */
static uint32_t set_matrices(CPU *c, uint32_t o, uint32_t dev, uint32_t h, uint32_t mats, uint32_t n, int ptrs, int transpose) {
    uint32_t k = ct_find(o, h);
    if (!k) return D3DERR_INVALIDCALL;
    uint32_t cls = R32(k + 16), rows = R32(k + 24) ? R32(k + 24) : 4, cols = R32(k + 28) ? R32(k + 28) : 4, cnt = R32(k + 12);
    uint32_t per = cls == 3 ? cols : rows;                    /* registers per matrix */
    if (!per) per = 4;
    float *f = calloc(4 * (cnt ? cnt : 1), sizeof(float));
    uint32_t r = 0;
    for (uint32_t m = 0; m < n && r < cnt; m++) {
        const float *M = (const float *)HOST(ptrs ? R32(mats + 4 * m) : mats + 64 * m);
        for (uint32_t i = 0; i < per && r < cnt; i++, r++)
            for (uint32_t j = 0; j < 4; j++) f[4 * r + j] = (cls == 3) != transpose ? M[4 * j + i] : M[4 * i + j];
    }
    uint32_t hr = set_regs(c, o, dev, k, f, r);
    free(f);
    return hr;
}
static uint32_t ct_setmatrix(CPU *c, uint32_t a) { return set_matrices(c, ARG(0), ARG(1), ARG(2), ARG(3), 1, 0, 0); }
static uint32_t ct_setmatrixarr(CPU *c, uint32_t a) { return set_matrices(c, ARG(0), ARG(1), ARG(2), ARG(3), ARG(4), 0, 0); }
static uint32_t ct_setmatrixptr(CPU *c, uint32_t a) { return set_matrices(c, ARG(0), ARG(1), ARG(2), ARG(3), ARG(4), 1, 0); }
static uint32_t ct_setmatrixT(CPU *c, uint32_t a) { return set_matrices(c, ARG(0), ARG(1), ARG(2), ARG(3), 1, 0, 1); }
static uint32_t ct_setmatrixTarr(CPU *c, uint32_t a) { return set_matrices(c, ARG(0), ARG(1), ARG(2), ARG(3), ARG(4), 0, 1); }
static uint32_t ct_setmatrixTptr(CPU *c, uint32_t a) { return set_matrices(c, ARG(0), ARG(1), ARG(2), ARG(3), ARG(4), 1, 1); }
static uint32_t ct_setvalue(CPU *c, uint32_t a) {             /* (this, dev, h, data, bytes): raw floats */
    return set_floats(c, ARG(0), ARG(1), ARG(2), (const float *)HOST(ARG(3)), ARG(4) / 4);
}
static uint32_t ct_setbool(CPU *c, uint32_t a) { float v = ARG(3) ? 1.0f : 0.0f; return set_floats(c, ARG(0), ARG(1), ARG(2), &v, 1); }
static uint32_t ct_setboolarr(CPU *c, uint32_t a) { return ct_setintarr(c, a); }
static uint32_t ct_defaults(CPU *c, uint32_t a) {             /* (this, dev): every constant with a default value */
    Table *t = TB(ARG(0));
    for (uint32_t i = 0; i < t->n; i++) {
        uint32_t k = t->consts + 48 * i;
        if (R32(k + 44) && R32(k + 4) != 3) set_regs(c, ARG(0), ARG(1), k, (const float *)HOST(R32(k + 44)), R32(k + 12));
    }
    return 0;
}
static const uint8_t ct_nargs[27] = {3, 1, 1, 1, 1, 2, 4, 2, 3, 3, 3, 2, 5, 4, 5, 4, 5, 4, 5, 4, 5, 4, 5, 5, 4, 5, 5};
static uint32_t x_constant_table(CPU *c, uint32_t a) {        /* (function, ID3DXConstantTable **) */
    (void)c;
    uint32_t fn = ARG(0), p = fn + 4, ctab = 0, csize = 0;
    int pixel = (R32(fn) & 0xFFFF0000u) == 0xFFFF0000u;
    for (int guard = 0; guard < 65536; guard++) {
        uint32_t t = R32(p);
        if (t == 0x0000FFFFu) break;
        if ((t & 0xFFFF) == 0xFFFE) {
            uint32_t len = (t >> 16) & 0x7FFF;
            if (len >= 1 && R32(p + 4) == FOURCC('C', 'T', 'A', 'B')) { ctab = p + 8; csize = 4 * (len - 1); break; }
            p += 4 + 4 * len; continue;
        }
        p += 4 + 4 * ((t >> 24) & 15);
    }
    if (!ctab) { W32(ARG(1), 0); return E_FAIL; }
    static HleFn f[27];
    if (!f[0]) {
        HleFn m[27] = {ct_qi, ct_ref, ct_ref, ct_bufptr, ct_bufsize, ct_desc, ct_cdesc, ct_sampler, ct_constant, ct_byname, ct_element,
                       ct_defaults, ct_setvalue, ct_setbool, ct_setboolarr, ct_setint, ct_setintarr, ct_setfloat, ct_setfloatarr, ct_setvector,
                       ct_setvectorarr, ct_setmatrix, ct_setmatrixarr, ct_setmatrixptr, ct_setmatrixT, ct_setmatrixTarr, ct_setmatrixTptr};
        memcpy(f, m, sizeof m);
    }
    uint32_t o = obj_new_n("ID3DXConstantTable", 27, f, ct_nargs, 16 + sizeof(Table));
    Table *t = TB(o);
    t->self = o; t->pixel = pixel;
    t->blob = gmalloc(csize); memcpy(HOST(t->blob), HOST(ctab), csize); t->blob_size = csize;
    uint32_t b = t->blob;
    t->creator = b + R32(b + 4); t->version = R32(b + 8); t->n = R32(b + 12);
    uint32_t info = b + R32(b + 16);
    t->consts = gcalloc(48 * (t->n ? t->n : 1)); t->handles = gcalloc(4 * (t->n ? t->n : 1));
    for (uint32_t i = 0; i < t->n; i++) {
        uint32_t ci = info + 20 * i, k = t->consts + 48 * i, ti = b + R32(ci + 8);
        W32(k, b + R32(ci)); W32(k + 4, R16(ci + 4)); W32(k + 8, R16(ci + 6)); W32(k + 12, R16(ci + 8));
        W32(k + 16, R16(ti)); W32(k + 20, R16(ti + 2)); W32(k + 24, R16(ti + 4)); W32(k + 28, R16(ti + 6)); W32(k + 32, R16(ti + 8) ? R16(ti + 8) : 1);
        W32(k + 36, R16(ti + 10)); W32(k + 40, 4u * R16(ti + 4) * R16(ti + 6) * (R16(ti + 8) ? R16(ti + 8) : 1));
        W32(k + 44, R32(ci + 16) ? b + R32(ci + 16) : 0);
    }
    W32(ARG(1), o);
    return 0;
}

#define D "d3dx9_43.dll"
const HleImport hle_d3dx[] = {
    X(D, "D3DXCreateTextureFromFileInMemoryEx", 15, x_tex), X(D, "D3DXCreateCubeTextureFromFileInMemoryEx", 14, x_cube),
    X(D, "D3DXCreateVolumeTextureFromFileInMemoryEx", 16, x_volume), X(D, "D3DXGetImageInfoFromFileInMemory", 3, x_image_info),
    X(D, "D3DXSaveTextureToFileInMemory", 4, x_save_tex), X(D, "D3DXCompileShader", 10, x_compile),
    X(D, "D3DXGetShaderInputSemantics", 3, x_input_semantics), X(D, "D3DXGetShaderConstantTable", 2, x_constant_table),
    {NULL, NULL, 0, 0, NULL},
};
