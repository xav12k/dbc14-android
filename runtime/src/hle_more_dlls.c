/* The rest of the Windows functions Don Bradman Cricket 14 imports that the runtime did not have: kernel32 and user32
 * extras, gdi32, comdlg32, advapi32, shell32, ole32, winmm, msacm32 (sound format conversion: not possible yet, said in the
 * log), winhttp (offline), Direct3D 9's PIX markers, and DirectInput 8 (keyboard from the keys the game sees, mouse still,
 * no game controllers there: XInput has them).
 */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "hle.h"
#include "hle_extra.h"

uint32_t k32_GetModuleHandleA(CPU *c, uint32_t a);
uint32_t k32_GetModuleHandleExW(CPU *c, uint32_t a);
uint32_t k32_CreateFileA(CPU *c, uint32_t a);
uint32_t u32_MessageBoxA(CPU *c, uint32_t a);
uint32_t u32_RegisterClassExA(CPU *c, uint32_t a);
uint32_t u32_UnregisterClassA(CPU *c, uint32_t a);
uint32_t u32_ToAscii(CPU *c, uint32_t a);
uint32_t x_RegOpenKeyExA(CPU *c, uint32_t a);
void usf_dik_state(uint8_t out[256]);
#define G(p) ((char *)HOST(p))

static uint32_t r0(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }
static uint32_t r1(CPU *c, uint32_t a) { (void)c; (void)a; return 1; }
static uint32_t put_a(const char *s, uint32_t dst, uint32_t cap) {   /* GetXxxDirectoryA style */
    uint32_t n = (uint32_t)strlen(s);
    if (cap <= n) return n + 1;
    memcpy(G(dst), s, n + 1);
    return n;
}

/* ---- kernel32 ---- */
static uint32_t k_GetWindowsDirectoryA(CPU *c, uint32_t a) { (void)c; return put_a("C:\\Windows", ARG(0), ARG(1)); }
static uint32_t k_GetTempPathA(CPU *c, uint32_t a) { (void)c; return put_a("C:\\Temp\\", ARG(1), ARG(0)); }
static uint32_t k_GetComputerNameA(CPU *c, uint32_t a) {
    if (R32(ARG(1)) < 8) { W32(ARG(1), 8); set_last_error(c, 111); return 0; }
    memcpy(G(ARG(0)), "ANDROID", 8); W32(ARG(1), 7);
    return 1;
}
static uint32_t k_CreateToolhelp32Snapshot(CPU *c, uint32_t a) { (void)a; set_last_error(c, 5); return 0xFFFFFFFFu; }
static uint32_t k_GetUserGeoID(CPU *c, uint32_t a) { (void)c; (void)a; return 244; }            /* United States */
static uint32_t k_GetModuleHandleExA(CPU *c, uint32_t a) {
    if (ARG(0) & 4u) return k32_GetModuleHandleExW(c, a);    /* FROM_ADDRESS: no name is read */
    uint32_t h = k32_GetModuleHandleA(c, a + 4);
    W32(ARG(2), h);
    return h != 0;
}
static uint32_t k_CopyFileA(CPU *c, uint32_t a) {
    char x[1100], y[1100];
    host_path(G(ARG(0)), x, sizeof x); host_path(G(ARG(1)), y, sizeof y);
    if (ARG(2) && access(y, F_OK) == 0) { set_last_error(c, 80); return 0; }
    FILE *i = fopen(x, "rb"), *o = i ? fopen(y, "wb") : NULL;
    if (!i || !o) { if (i) fclose(i); set_last_error(c, 2); return 0; }
    char b[65536]; size_t n;
    while ((n = fread(b, 1, sizeof b, i))) fwrite(b, 1, n, o);
    fclose(i); fclose(o);
    return 1;
}
static uint32_t k_OpenFile(CPU *c, uint32_t a) {               /* (name, OFSTRUCT *, style): OF_EXIST or reading only */
    char x[1100]; struct stat st;
    host_path(G(ARG(0)), x, sizeof x);
    uint32_t style = ARG(2);
    if (ARG(1)) { memset(HOST(ARG(1)), 0, 136); W8(ARG(1), 136); snprintf(G(ARG(1) + 8), 128, "%s", G(ARG(0))); }
    if (stat(x, &st)) { set_last_error(c, 2); if (ARG(1)) W16(ARG(1) + 2, 2); return 0xFFFFFFFFu; }
    if (style & 0x4000u) return 1;                            /* OF_EXIST */
    uint32_t t = gcalloc(32);
    W32(t, ARG(0)); W32(t + 4, (style & 3) ? 0xC0000000u : 0x80000000u); W32(t + 8, 1); W32(t + 16, (style & 0x1000u) ? 2 : 3); W32(t + 20, 0x80);
    uint32_t h = k32_CreateFileA(c, t);
    gfree(t);
    return h;
}

/* ---- user32, gdi32, comdlg32 ---- */
static uint32_t u_MessageBoxExA(CPU *c, uint32_t a) { return u32_MessageBoxA(c, a); }
static uint32_t u_BeginPaint(CPU *c, uint32_t a) { (void)c; memset(HOST(ARG(1)), 0, 64); W32(ARG(1), 0x00050000u | (ARG(0) & 0xFFFFu)); return R32(ARG(1)); }
static uint32_t u_CharLowerBuffA(CPU *c, uint32_t a) { (void)c; for (uint32_t i = 0; i < ARG(1); i++) { uint8_t ch = R8(ARG(0) + i); if (ch >= 'A' && ch <= 'Z') W8(ARG(0) + i, ch + 32); } return ARG(1); }
static uint32_t u_GetDlgItemTextA(CPU *c, uint32_t a) { (void)c; if (ARG(2) && ARG(3)) W8(ARG(2), 0); return 0; }
static uint32_t u_handle(CPU *c, uint32_t a) { static uint32_t n = 0x4000; (void)c; (void)a; return ++n; }

/* ---- advapi32, shell32, ole32 ---- */
static uint32_t a_RegOpenKeyA(CPU *c, uint32_t a) {           /* RegOpenKeyExA(key, sub, 0, KEY_READ, out) */
    uint32_t t = gcalloc(20);
    W32(t, ARG(0)); W32(t + 4, ARG(1)); W32(t + 12, 0x20019); W32(t + 16, ARG(2));
    uint32_t r = x_RegOpenKeyExA(c, t);
    gfree(t);
    return r;
}
static uint32_t a_RegEnumKeyA(CPU *c, uint32_t a) { (void)c; (void)a; return 259; }              /* ERROR_NO_MORE_ITEMS */
static uint32_t s_ShellExecuteA(CPU *c, uint32_t a) { (void)c; fprintf(stderr, "usf: ShellExecuteA(%s, %s): not opened\n", ARG(1) ? G(ARG(1)) : "", ARG(2) ? G(ARG(2)) : ""); return 42; }
static int hexv(uint32_t ch) { return ch >= '0' && ch <= '9' ? (int)ch - '0' : (ch | 32) >= 'a' && (ch | 32) <= 'f' ? (int)(ch | 32) - 'a' + 10 : -1; }
static uint32_t o_CLSIDFromString(CPU *c, uint32_t a) {       /* "{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}" (UTF-16) */
    (void)c;
    static const int at[16] = {1, 3, 5, 7, 10, 12, 15, 17, 20, 22, 25, 27, 29, 31, 33, 35};
    uint8_t v[16];
    for (int i = 0; i < 16; i++) {
        int h = hexv(R16(ARG(0) + 2u * (uint32_t)at[i])), l = hexv(R16(ARG(0) + 2u * (uint32_t)at[i] + 2));
        if (h < 0 || l < 0) return 0x800401F3u;               /* CO_E_CLASSSTRING */
        v[i] = (uint8_t)(h << 4 | l);
    }
    uint32_t g = ARG(1);
    W32(g, (uint32_t)v[0] << 24 | (uint32_t)v[1] << 16 | (uint32_t)v[2] << 8 | v[3]);
    W16(g + 4, (uint16_t)(v[4] << 8 | v[5])); W16(g + 6, (uint16_t)(v[6] << 8 | v[7]));
    for (int i = 8; i < 16; i++) W8(g + (uint32_t)i, v[i]);
    return 0;
}

/* ---- winmm, msacm32, winhttp ---- */
static uint32_t w_mciSendCommandA(CPU *c, uint32_t a) { (void)c; static int n; if (n++ < 5) fprintf(stderr, "usf: mciSendCommandA(msg %04x): no device\n", ARG(1)); return 263; }
static uint32_t acm_no(CPU *c, uint32_t a) { (void)c; (void)a; return 512; }                    /* ACMERR_NOTPOSSIBLE */
static uint32_t acm_open(CPU *c, uint32_t a) {
    (void)c;
    static int n;
    uint32_t s = ARG(2), d = ARG(3);
    if (n++ < 10) fprintf(stderr, "[acm] acmStreamOpen: from format %u (%u Hz, %u ch, %u bits) to format %u: not possible yet\n",
                          s ? R16(s) : 0, s ? R32(s + 4) : 0, s ? R16(s + 2) : 0, s ? R16(s + 14) : 0, d ? R16(d) : 0);
    if (ARG(0)) W32(ARG(0), 0);
    return 512;
}
static uint32_t http_no(CPU *c, uint32_t a) { (void)a; set_last_error(c, 12007); return 0; }    /* offline: name not resolved */

/* ---- d3d9 PIX markers ---- */
/* ---- DirectInput 8 ---- */
static uint32_t di_kb, di_mouse;
static uint32_t dd_state(CPU *c, uint32_t a) {               /* GetDeviceState(this, size, data) */
    (void)c;
    uint32_t size = ARG(1), p = ARG(2);
    if (!p) return 0x80070057u;
    memset(HOST(p), 0, size);
    if (ARG(0) == di_kb && size >= 256) { uint8_t k[256]; usf_dik_state(k); memcpy(HOST(p), k, 256); }
    return 0;
}
static uint32_t dd_data(CPU *c, uint32_t a) { (void)c; if (ARG(3)) W32(ARG(3), 0); return 0; }  /* GetDeviceData: nothing buffered */
static uint32_t dd_caps(CPU *c, uint32_t a) { (void)c; uint32_t p = ARG(1); uint32_t n = R32(p); memset(HOST(p + 4), 0, n > 4 ? n - 4 : 0); W32(p + 4, 5); W32(p + 8, ARG(0) == di_kb ? 0x13 : 0x12); return 0; }
static uint32_t dd_ok(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }
static uint32_t dd_addref(CPU *c, uint32_t a) { (void)c; (void)a; return 1; }
static const uint8_t dd_nargs[32] = {3, 1, 1, 2, 4, 3, 3, 1, 1, 3, 5, 2, 2, 3, 4, 2, 3, 4, 5, 4, 3, 2, 2, 4, 2, 1, 5, 5, 5, 4, 4, 2};
static uint32_t dinput_device(int kb) {
    static HleFn f[32];
    f[1] = dd_addref; f[2] = dd_addref; f[3] = dd_caps; f[4] = dd_ok; f[5] = dd_ok; f[6] = dd_ok; f[7] = dd_ok; f[8] = dd_ok; f[9] = dd_state;
    f[10] = dd_data; f[11] = dd_ok; f[12] = dd_ok; f[13] = dd_ok; f[25] = dd_ok;
    return obj_new_n(kb ? "IDirectInputDevice8A(keyboard)" : "IDirectInputDevice8A(mouse)", 32, f, dd_nargs, 64);
}
static uint32_t di_create_device(CPU *c, uint32_t a) {       /* (this, REFGUID, device **, outer) */
    (void)c;
    uint32_t d1 = R32(ARG(1)), dev = 0;
    if (d1 == 0x6F1D2B61u) { if (!di_kb) di_kb = dinput_device(1); dev = di_kb; }
    else if (d1 == 0x6F1D2B60u) { if (!di_mouse) di_mouse = dinput_device(0); dev = di_mouse; }
    if (!dev) { fprintf(stderr, "usf: DirectInput: device %08x not there (game controllers come through XInput)\n", d1); W32(ARG(2), 0); return 0x80040154u; }
    W32(ARG(2), dev);
    return 0;
}
static uint32_t di_enum(CPU *c, uint32_t a) { (void)c; (void)a; return 0; }                    /* no devices to list */
static uint32_t di_status(CPU *c, uint32_t a) { (void)c; (void)a; return 1; }                  /* DI_NOTATTACHED */
static uint32_t x_DirectInput8Create(CPU *c, uint32_t a) {    /* (hinst, version, riid, out, outer) */
    (void)c;
    static uint32_t di;
    if (!di) {
        static HleFn f[11];
        static const uint8_t n[11] = {3, 1, 1, 4, 5, 2, 3, 3, 4, 6, 5};
        f[1] = dd_addref; f[2] = dd_addref; f[3] = di_create_device; f[4] = di_enum; f[5] = di_status; f[7] = dd_ok;
        di = obj_new_n("IDirectInput8A", 11, f, n, 64);
    }
    W32(ARG(3), di);
    return 0;
}

const HleImport hle_more_dlls[] = {
    X("kernel32.dll", "GetWindowsDirectoryA", 2, k_GetWindowsDirectoryA), X("kernel32.dll", "DeviceIoControl", 8, r0),
    X("kernel32.dll", "CreateToolhelp32Snapshot", 2, k_CreateToolhelp32Snapshot), X("kernel32.dll", "Process32First", 2, r0),
    X("kernel32.dll", "Process32Next", 2, r0), X("kernel32.dll", "Module32First", 2, r0), X("kernel32.dll", "Module32Next", 2, r0),
    X("kernel32.dll", "AllocConsole", 0, r1), X("kernel32.dll", "GetUserGeoID", 1, k_GetUserGeoID), X("kernel32.dll", "GetTempPathA", 2, k_GetTempPathA),
    X("kernel32.dll", "OpenFile", 3, k_OpenFile), X("kernel32.dll", "SetThreadPriorityBoost", 2, r1),
    X("kernel32.dll", "GetComputerNameA", 2, k_GetComputerNameA), X("kernel32.dll", "CopyFileA", 3, k_CopyFileA),
    X("kernel32.dll", "GetModuleHandleExA", 3, k_GetModuleHandleExA), X("kernel32.dll", "SetCurrentDirectoryA", 1, r1),
    X("user32.dll", "ToAscii", 5, u32_ToAscii), X("user32.dll", "MessageBoxExA", 5, u_MessageBoxExA), X("user32.dll", "FlashWindowEx", 1, r0),
    X("user32.dll", "InvalidateRect", 3, r1), X("user32.dll", "BeginPaint", 2, u_BeginPaint), X("user32.dll", "EndPaint", 2, r1),
    X("user32.dll", "UnregisterClassA", 2, u32_UnregisterClassA), X("user32.dll", "FillRect", 3, r1),
    X("user32.dll", "RegisterClassExA", 1, u32_RegisterClassExA), X("user32.dll", "DestroyMenu", 1, r1), X("user32.dll", "AppendMenuA", 4, r1),
    X("user32.dll", "TrackPopupMenu", 7, r0), X("user32.dll", "CharLowerBuffA", 2, u_CharLowerBuffA), X("user32.dll", "GetPropA", 2, r0),
    X("user32.dll", "GetScrollPos", 2, r0), X("user32.dll", "SetScrollRange", 5, r1), X("user32.dll", "SetScrollPos", 4, r0),
    X("user32.dll", "GetDlgCtrlID", 1, r0), X("user32.dll", "GetDlgItemTextA", 4, u_GetDlgItemTextA), X("user32.dll", "CreatePopupMenu", 0, u_handle),
    X("gdi32.dll", "CreateSolidBrush", 1, u_handle), X("comdlg32.dll", "GetSaveFileNameA", 1, r0), X("comdlg32.dll", "GetOpenFileNameA", 1, r0),
    X("advapi32.dll", "RegOpenKeyA", 3, a_RegOpenKeyA), X("advapi32.dll", "RegEnumKeyA", 4, a_RegEnumKeyA),
    X("shell32.dll", "ShellExecuteA", 6, s_ShellExecuteA), X("ole32.dll", "CLSIDFromString", 2, o_CLSIDFromString),
    X("winmm.dll", "mciSendCommandA", 4, w_mciSendCommandA),
    X("msacm32.dll", "acmFormatSuggest", 5, acm_no), X("msacm32.dll", "acmStreamOpen", 8, acm_open), X("msacm32.dll", "acmStreamSize", 4, acm_no),
    X("msacm32.dll", "acmStreamPrepareHeader", 3, acm_no), X("msacm32.dll", "acmStreamConvert", 3, acm_no),
    X("msacm32.dll", "acmStreamUnprepareHeader", 3, acm_no), X("msacm32.dll", "acmStreamClose", 2, acm_no),
    X("winhttp.dll", "WinHttpOpen", 5, http_no), X("winhttp.dll", "WinHttpConnect", 4, http_no), X("winhttp.dll", "WinHttpOpenRequest", 7, http_no),
    X("winhttp.dll", "WinHttpSendRequest", 7, http_no), X("winhttp.dll", "WinHttpReceiveResponse", 2, http_no),
    X("winhttp.dll", "WinHttpQueryHeaders", 6, http_no), X("winhttp.dll", "WinHttpReadData", 4, http_no), X("winhttp.dll", "WinHttpCloseHandle", 1, r1),
    X("winhttp.dll", "WinHttpSetTimeouts", 5, r1), X("winhttp.dll", "WinHttpSetStatusCallback", 4, r0), X("winhttp.dll", "WinHttpCrackUrl", 4, http_no),
    X("d3d9.dll", "D3DPERF_SetMarker", 2, r0), X("d3d9.dll", "D3DPERF_BeginEvent", 2, r0), X("d3d9.dll", "D3DPERF_EndEvent", 0, r0),
    X("dinput8.dll", "DirectInput8Create", 5, x_DirectInput8Create),
    {NULL, NULL, 0, 0, NULL},
};
