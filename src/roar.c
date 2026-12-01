/* roar.dll (ROAR TRAINER) - trainer for "The I of the Dragon", version see ROAR_VER
 * Features, INI and build: README.md; changes: CHANGELOG.md
 * Loaded by the patched EXE instead of DSOUND.dll (import by ordinal 11 = DirectSoundCreate8)
 * and forwards DirectSoundCreate8 to the real dsound.dll (InstallDir\dsound.dll if present,
 * e.g. DSOAL, otherwise the system dsound.dll).
 *
 * Hooking into D3D: EXE IAT entry Direct3DCreate8 (VA 0x61B334) -> own function that calls the previous
 * one (dragon_gfx.dll or d3d8.dll). Then VTable hooks IDirect3D8::CreateDevice(15) and
 * Device::Present(15) BEHIND the graphics mod (chain: game -> roar -> dragon_gfx -> d3d8).
 * Drawing happens in logical game coordinates (renderer +0x514/+0x518); the graphics mod scales it
 * to the real resolution like the game HUD.
 * Mouse: own DInput mouse device; the game mouse is blocked in trainer mouse mode via GetDeviceState/
 * GetDeviceData hooks (VTable 9/10, behind the graphics mod).
 *
 * Game data:
 *   app = [0x65AF70]; P = [[[app+0x44]+0x28]+0x88] (player controller)
 *   unit U = 0x427C80(P+0x30); entity E = [U+0xF94]; health H = [E+0xC8] (+8 HP, +0xC max)
 *   U+0xE40 XP (float), U+0xE44 level, U+0xE48 character points
 *   weapons W = U+0xCF8: +0x2C reserve, +0x34 reserve max, +0x30 charge, +0x38 charge max
 *   Godmode: byte [app+0x75] (debug/invulnerability) -> damage function 0x446140 sets player damage to 0
 *   XP: 0x43D000(E, float) (like script GiveExperience), points: P::Get 0x429680 / Set 0x4296B0
 *   Crystals: P::AddMagicStone(type) 0x429B80 -> U::0x424600 (1 red, 2 green, 3 blue);
 *   Position: E+0x144/0x148/0x14C; teleport U::0x4193F0(x, y) (like script TeleportPlayer);
 *   Area name [[[app+0x1C]+0x38]+0xAC] (char*). Spells: S = U+0xD34, +0x10 count, +0x1C list;
 *   spell +0x8 max charge, +0xC charge, AddCharge 0x430540(float)
 *   Counter/required U+0xC1C/C20 (red), C24/C28 (green), C2C/C30 (blue); dragon colour U+0xE18 (1 blue, 2 red, 3 black)
 *
 * Built without CRT: clang --target=i686-pc-windows-msvc, lld-link (see build.sh). */
#define ROAR_VER "0.74"             /* in menu header and log; increase on every build */
#define ROAR_DIR "roar_trainer-mod"  /* subfolder in InstallDir: roar.ini, roar.log, src */

typedef unsigned long DWORD; typedef int BOOL; typedef void *HANDLE, *HMODULE, *HWND;
typedef long HRESULT; typedef long LONG; typedef unsigned int UINT; typedef unsigned char BYTE; typedef unsigned short WORD;
typedef struct { DWORD a; WORD b, c; BYTE d[8]; } GUID;
#define WINAPI __stdcall
#define IMP __declspec(dllimport)

IMP HMODULE WINAPI LoadLibraryA(const char*);
IMP void*   WINAPI GetProcAddress(HMODULE, const char*);
IMP UINT    WINAPI GetSystemDirectoryA(char*, UINT);
IMP DWORD   WINAPI GetModuleFileNameA(HMODULE, char*, DWORD);
IMP BOOL    WINAPI VirtualProtect(void*, DWORD, DWORD, DWORD*);
IMP DWORD   WINAPI VirtualQuery(const void*, void*, DWORD);
IMP DWORD   WINAPI GetPrivateProfileStringA(const char*, const char*, const char*, char*, DWORD, const char*);
IMP UINT    WINAPI GetPrivateProfileIntA(const char*, const char*, int, const char*);
IMP BOOL    WINAPI WritePrivateProfileStringA(const char*, const char*, const char*, const char*);
IMP HANDLE  WINAPI CreateFileA(const char*, DWORD, DWORD, void*, DWORD, DWORD, HANDLE);
IMP BOOL    WINAPI WriteFile(HANDLE, const void*, DWORD, DWORD*, void*);
IMP BOOL    WINAPI ReadFile(HANDLE, void*, DWORD, DWORD*, void*);
IMP BOOL    WINAPI CloseHandle(HANDLE);
IMP DWORD   WINAPI GetFileAttributesA(const char*);
IMP DWORD   WINAPI GetCurrentProcessId(void);
IMP DWORD   WINAPI GetTickCount(void);
IMP BOOL    WINAPI CreateDirectoryA(const char*, void*);
IMP short   WINAPI GetAsyncKeyState(int);
IMP HWND    WINAPI GetForegroundWindow(void);
IMP DWORD   WINAPI GetWindowThreadProcessId(HWND, DWORD*);
IMP int     WINAPI lstrcmpiA(const char*, const char*);
IMP int     WINAPI GetKeyNameTextA(long, char*, int);
IMP UINT    WINAPI MapVirtualKeyA(UINT, UINT);
IMP int __cdecl wsprintfA(char*, const char*, ...);
IMP BOOL    WINAPI QueryPerformanceCounter(long long*);
IMP BOOL    WINAPI QueryPerformanceFrequency(long long*);

#define VT(o) (*(void ***)(o))
void *memset(void *d, int c, unsigned n) { BYTE *p = d; while (n--) *p++ = (BYTE)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { BYTE *p = d; const BYTE *q = s; while (n--) *p++ = *q++; return d; }
int _fltused = 0;
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void scpy(char *d, const char *s) { while ((*d++ = *s++)); }
static void scat(char *d, const char *s) { scpy(d + slen(d), s); }

static HMODULE g_self;
static char g_dir[300], g_ini[300], g_log[300];

static void logw(const char *msg)
{
    HANDLE f = CreateFileA(g_log, 4 /*FILE_APPEND_DATA*/, 3, 0, 4 /*OPEN_ALWAYS*/, 0x80, 0); DWORD w;
    if (f == (HANDLE)-1) return;
    WriteFile(f, msg, slen(msg), &w, 0); WriteFile(f, "\r\n", 2, &w, 0); CloseHandle(f);
}
static int g_dsmeas;   /* v0.50: [Trainer] DSoundTiming (menu display, takes effect after restart) */
static int g_dbglog;   /* v0.50: [Debug] Log - detail lines (default off); hook status/errors always */
static void dlogw(const char *msg) { if (g_dbglog) logw(msg); }

static void *hook_slot(void **vt, int idx, void *fn)
{
    void **slot = &vt[idx], *old = *slot; DWORD op;
    if (old == fn) return 0;
    VirtualProtect(slot, 4, 0x04, &op); *slot = fn; VirtualProtect(slot, 4, op, &op);
    return old;
}
static void set_slot(void **slot, void *fn)
{ DWORD op; VirtualProtect(slot, 4, 0x04, &op); *slot = fn; VirtualProtect(slot, 4, op, &op); }

/* readable memory? (no SEH without CRT) */
typedef struct { void *base, *abase; DWORD aprot, size, state, prot, type; } MBI;
static struct { DWORD lo, hi; } g_rc[16]; static int g_rci; static DWORD g_rct;   /* v44: last valid regions (100 ms) */
static int rd(const void *p, DWORD n)
{
    MBI m; DWORD a = (DWORD)p, t = GetTickCount(); int i;
    if (a < 0x10000) return 0;
    if (t - g_rct > 100) { for (i = 0; i < 16; i++) g_rc[i].hi = 0; g_rct = t; }
    for (i = 0; i < 16; i++) if (a >= g_rc[i].lo && a + n <= g_rc[i].hi && a + n > a) return 1;
    if (!VirtualQuery(p, &m, sizeof(m))) return 0;
    if (m.state != 0x1000 /*MEM_COMMIT*/ || (m.prot & 0x101) /*NOACCESS|GUARD*/ || !(m.prot & 0xEE)) return 0;
    i = g_rci++ & 15; g_rc[i].hi = 0; g_rc[i].lo = (DWORD)m.base; g_rc[i].hi = (DWORD)m.base + m.size;
    return a + n <= (DWORD)m.base + m.size;
}
#define P32(p, o) (*(DWORD *)((BYTE *)(p) + (o)))
#define P8(p, o) (*(BYTE *)((BYTE *)(p) + (o)))
#define PF(p, o)  (*(float *)((BYTE *)(p) + (o)))

/* ======================================================================= */
/* DirectSound forwarding (export ordinal 11)                                */
/* ======================================================================= */
/* --- v23: DirectSound timing (measurement only, the original is always called) ---------------------------
   Kinds: 0 = buffer, 1 = 3D buffer, 2 = 3D listener, 3 = IDirectSound8. Up to 4 VTables per kind. */
typedef struct { const char *name; int kind, idx; void *orig[4]; long long t, mx; DWORD n; } DSM;
static DSM g_dsm[] = {
    {"Buf.QueryInterface",0,0}, {"Buf.GetCurrentPosition",0,4}, {"Buf.GetStatus",0,9}, {"Buf.Lock",0,11}, {"Buf.Play",0,12},
    {"Buf.SetCurrentPosition",0,13}, {"Buf.SetVolume",0,15}, {"Buf.SetPan",0,16}, {"Buf.SetFrequency",0,17}, {"Buf.Stop",0,18},
    {"Buf.Unlock",0,19}, {"3D.SetAllParameters",1,12}, {"3D.SetConeOrientation",1,14}, {"3D.SetMaxDistance",1,16},
    {"3D.SetMinDistance",1,17}, {"3D.SetMode",1,18}, {"3D.SetPosition",1,19}, {"3D.SetVelocity",1,20},
    {"Lis.SetAllParameters",2,10}, {"Lis.SetOrientation",2,13}, {"Lis.SetPosition",2,14}, {"Lis.SetVelocity",2,16},
    {"Lis.CommitDeferred",2,17}, {"DS.CreateSoundBuffer",3,3}, {"DS.DuplicateSoundBuffer",3,5} };
#define NDSM ((int)(sizeof(g_dsm) / sizeof(g_dsm[0])))
static void **g_dsvt[4][4]; static long long g_ds_frame, g_qf;
static void dsm_hook_vt(int kind, void **vt);
static void *dsm_orig(int i, void *self)
{
    int j; void **vt = VT(self);
    for (j = 0; j < 4; j++) if (g_dsvt[g_dsm[i].kind][j] == vt) return g_dsm[i].orig[j];
    return g_dsm[i].orig[0];
}
static void dsm_add(int i, long long d) { g_dsm[i].n++; g_dsm[i].t += d; if (d > g_dsm[i].mx) g_dsm[i].mx = d; g_ds_frame += d; }
#define DSPRE  long long t0, t1; HRESULT hr; QueryPerformanceCounter(&t0);
#define DSPOST(i) QueryPerformanceCounter(&t1); dsm_add(i, t1 - t0); return hr;
#define W1(i) static HRESULT WINAPI dsw##i(DWORD a) { DSPRE hr = ((HRESULT (WINAPI *)(DWORD))dsm_orig(i, (void *)a))(a); DSPOST(i) }
#define W2(i) static HRESULT WINAPI dsw##i(DWORD a, DWORD b) { DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD))dsm_orig(i, (void *)a))(a, b); DSPOST(i) }
#define W3(i) static HRESULT WINAPI dsw##i(DWORD a, DWORD b, DWORD c) { DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD,DWORD))dsm_orig(i, (void *)a))(a, b, c); DSPOST(i) }
#define W4(i) static HRESULT WINAPI dsw##i(DWORD a, DWORD b, DWORD c, DWORD d) { DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD,DWORD,DWORD))dsm_orig(i, (void *)a))(a, b, c, d); DSPOST(i) }
#define W5(i) static HRESULT WINAPI dsw##i(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) { DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD,DWORD,DWORD,DWORD))dsm_orig(i, (void *)a))(a, b, c, d, e); DSPOST(i) }
#define W8(i) static HRESULT WINAPI dsw##i(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g, DWORD h) { DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD))dsm_orig(i, (void *)a))(a, b, c, d, e, f, g, h); DSPOST(i) }
static const GUID IID_DS3DBuf = {0x279AFA86,0x4981,0x11CE,{0xA5,0x21,0x00,0x20,0xAF,0x0B,0xE5,0x60}};
static const GUID IID_DS3DLis = {0x279AFA84,0x4981,0x11CE,{0xA5,0x21,0x00,0x20,0xAF,0x0B,0xE5,0x60}};
static int guid_same(const void *a, const void *b) { const DWORD *x = a, *y = b; return x[0] == y[0] && x[1] == y[1] && x[2] == y[2] && x[3] == y[3]; }
static HRESULT WINAPI dsw0(DWORD a, DWORD riid, DWORD out)   /* Buffer::QueryInterface: hook the 3D interfaces */
{
    DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD,DWORD))dsm_orig(0, (void *)a))(a, riid, out);
    if (hr >= 0 && out && *(void **)out) {
        if (guid_same((void *)riid, &IID_DS3DBuf)) dsm_hook_vt(1, VT(*(void **)out));
        else if (guid_same((void *)riid, &IID_DS3DLis)) dsm_hook_vt(2, VT(*(void **)out));
        else dsm_hook_vt(0, VT(*(void **)out));   /* e.g. IDirectSoundBuffer8 */
    }
    DSPOST(0)
}
W3(1) W2(2) W8(3) W4(4) W2(5) W2(6) W2(7) W2(8) W1(9) W5(10)
W3(11) W5(12) W3(13) W3(14) W3(15) W5(16) W5(17)
W3(18) W8(19) W5(20) W5(21) W1(22)
static HRESULT WINAPI dsw23(DWORD a, DWORD desc, DWORD out, DWORD unk)   /* CreateSoundBuffer */
{
    DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD,DWORD,DWORD))dsm_orig(23, (void *)a))(a, desc, out, unk);
    if (hr >= 0 && out && *(void **)out) dsm_hook_vt(0, VT(*(void **)out));
    DSPOST(23)
}
static HRESULT WINAPI dsw24(DWORD a, DWORD src, DWORD out)   /* DuplicateSoundBuffer */
{
    DSPRE hr = ((HRESULT (WINAPI *)(DWORD,DWORD,DWORD))dsm_orig(24, (void *)a))(a, src, out);
    if (hr >= 0 && out && *(void **)out) dsm_hook_vt(0, VT(*(void **)out));
    DSPOST(24)
}
static void *const g_dsw[] = { dsw0, dsw1, dsw2, dsw3, dsw4, dsw5, dsw6, dsw7, dsw8, dsw9, dsw10, dsw11, dsw12, dsw13,
    dsw14, dsw15, dsw16, dsw17, dsw18, dsw19, dsw20, dsw21, dsw22, dsw23, dsw24 };
static void logw(const char *s);
static void dsm_hook_vt(int kind, void **vt)
{
    int i, j; char b[80];
    for (j = 0; j < 4; j++) { if (g_dsvt[kind][j] == vt) return; if (!g_dsvt[kind][j]) break; }
    if (j == 4) return;
    g_dsvt[kind][j] = vt;
    if (!g_qf) QueryPerformanceFrequency(&g_qf);
    for (i = 0; i < NDSM; i++) if (g_dsm[i].kind == kind) {
        void *o = vt[g_dsm[i].idx];
        if (o == g_dsw[i]) o = g_dsm[i].orig[0];      /* VTable already ours (shared) */
        g_dsm[i].orig[j] = o; hook_slot(vt, g_dsm[i].idx, g_dsw[i]);
    }
    wsprintfA(b, "DSound-Messung: Art %d VTable %d = %08X", kind, j, (DWORD)vt); logw(b);
}
#define DSU(t, mul, div) ((int)((double)(t) * (mul) / (double)g_qf / (double)(div)))
static void dsm_frame(void)   /* in the Present hook: frame and dsound time, summary every 5 s */
{
    static long long last, win, fr_slow_ds, fr_slow_t, fr_ds_max; static int frames, slow, dsbig, windows;
    long long now, ft, ds; int i;
    if (!g_qf) return;
    QueryPerformanceCounter(&now); ds = g_ds_frame; g_ds_frame = 0;
    if (!last) { last = win = now; return; }
    ft = now - last; last = now; frames++;
    if (ds > fr_ds_max) fr_ds_max = ds;
    if (ds * 100 > g_qf) dsbig++;                      /* > 10 ms dsound in this frame */
    if (ft * 50 > g_qf) { slow++; fr_slow_ds += ds; fr_slow_t += ft; }   /* frame > 20 ms */
    if ((now - win) * 1 > g_qf * 5) {
        char b[160]; long long tot = 0;
        for (i = 0; i < NDSM; i++) tot += g_dsm[i].t;
        if (windows < 3 || slow >= 5) {
            wsprintfA(b, "DS 5s: Bilder %d, langsam(>20ms) %d, dsound gesamt %d ms, Bilder mit >10ms dsound %d, max dsound/Bild %d ms",
                frames, slow, DSU(tot, 1000, 1), dsbig, DSU(fr_ds_max, 1000, 1)); logw(b);
            if (slow) { wsprintfA(b, "  langsame Bilder: avg Bild %d ms, davon avg dsound %d ms",
                DSU(fr_slow_t, 1000, slow), DSU(fr_slow_ds, 1000, slow)); logw(b); }
            for (i = 0; i < NDSM; i++) if (g_dsm[i].n) {
                wsprintfA(b, "  %-24s n=%6d  sum=%5d ms  avg=%5d us  max=%6d us", g_dsm[i].name, g_dsm[i].n,
                    DSU(g_dsm[i].t, 1000, 1), DSU(g_dsm[i].t, 1000000, g_dsm[i].n), DSU(g_dsm[i].mx, 1000000, 1)); logw(b); }
            windows++;
        }
        for (i = 0; i < NDSM; i++) { g_dsm[i].n = 0; g_dsm[i].t = 0; g_dsm[i].mx = 0; }
        frames = slow = dsbig = 0; fr_slow_ds = fr_slow_t = fr_ds_max = 0; win = now;
    }
}

typedef HRESULT (WINAPI *PFN_DSC8)(const GUID*, void**, void*);
static PFN_DSC8 o_DSC8;
HRESULT WINAPI roar_DirectSoundCreate8(const GUID *g, void **ds, void *outer)
{
    if (!o_DSC8) {
        char path[300]; HMODULE m;
        scpy(path, g_dir); scat(path, "dsound.dll");
        if (GetFileAttributesA(path) == (DWORD)-1) { GetSystemDirectoryA(path, 260); scat(path, "\\dsound.dll"); }
        m = LoadLibraryA(path);
        logw(m ? path : "FEHLER: dsound.dll nicht ladbar");
        if (!m || !(o_DSC8 = (PFN_DSC8)GetProcAddress(m, (const char *)11))) { logw("FEHLER: DirectSoundCreate8 fehlt"); return (HRESULT)0x80004005; }
    }
    { HRESULT hr = o_DSC8(g, ds, outer);
      if (hr >= 0 && ds && *ds && GetPrivateProfileIntA("Trainer", "DSoundTiming", 0, g_ini)) dsm_hook_vt(3, VT(*ds));
      return hr; }
}

/* ======================================================================= */
/* Configuration                                                             */
/* ======================================================================= */
static const int xp_steps[] = { 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000 };
#define NXP 10
static const int cp_steps[] = { 1, 2, 5, 10, 25, 50, 100 };
#define NCP 7
static int g_en;   /* language: 0 = German, 1 = English */
#define TR(de, en) (g_en ? (en) : (de))
static struct { int key, visible, x, y, scale, pct, god, infres, fullcharge, instspell, stamina, nohunger, xpstep, cpstep, mspeed, townf, enstep, atkf, tab, foe, spn, spd, aimmode, aimrng, aimnear, aimang, aimmin, buff, bufpos, bufsz, resfix, bfreeze, debimm, reveal, bmult, cbuf, onehit, dmgm, rngm, splm, krad, fly, tfreeze, gsp, tdi, nohlim, climb, rapid, rhold, spl, dpd, dhp, das, dms, drg, dxp, lairnb, lairsp; } cfg;
static const int buf_pct[] = { 60, 80, 100, 125, 150, 200 };
#define NBS 6
static const char *const buf_posn_l[2][6] = { { "RECHTS OBEN", "LINKS OBEN", "RECHTS MITTE", "LINKS MITTE", "RECHTS UNTEN", "LINKS UNTEN" },
    { "TOP RIGHT", "TOP LEFT", "MIDDLE RIGHT", "MIDDLE LEFT", "BOTTOM RIGHT", "BOTTOM LEFT" } };
#define buf_posn buf_posn_l[g_en]
#define NBP 6
static const int town_f[] = { 1, 2, 3, 5, 10, 25, 100 };
#define NTF 7
static const int en_steps[] = { 100, 500, 1000, 2500, 5000, 10000, 25000, 100000 };
#define NEN 8
static const int atk_f[] = { 10, 15, 20, 30, 50, 100 };   /* tenths */
#define NAF 6
static const int fly_f[] = { 10, 15, 20, 30, 50, 75, 100, 150, 200 };   /* flight speed x (tenths), v0.52 up to x20 */
#define NFL 9
/* v0.58: time-of-day speed x (tenths), index 0 = STOP (frozen), 2 = x1 (game) */
static const short tdf[] = { 0, 5, 10, 20, 30, 50, 100, 200, 500, 1000, 2000, 5000, 10000 };   /* x0.1 units; v0.61: up to x1000 */
#define NTD 13
#define HLIM_MAX 5000.0f            /* v0.62: altitude limit when NO ALTITUDE LIMIT is on */
static const int climb_f[] = { 10, 15, 20, 30, 50, 75, 100 };   /* v0.63: climb speed x (tenths) */
#define NCL 7
BYTE *roar_climb_u, *roar_rapid_u; float roar_climb_f = 1.0f;     /* v0.63: read by climb_stub (player unit, factor) */
/* v0.56: game speed in percent (index 0 = OFF, game decides; v0.65: -1 = 0 % = frozen) */
static const short gsp_f[] = { 0, -1, 10, 25, 50, 60, 70, 75, 80, 85, 90, 95, 100, 105, 110, 115, 120, 125, 130, 135, 140, 145, 150, 155, 160, 165, 170, 175, 180, 185, 190, 195, 200,
                               210, 220, 230, 240, 250, 275, 300, 350, 400, 450, 500, 600, 700, 800, 1000 };
#define NGS ((int)(sizeof(gsp_f) / sizeof(gsp_f[0])))
/* v0.71: difficulty factors in percent (tab DIFFICULTY), index DIF1 = 100 % */
static const short dif_f[] = { 25, 50, 75, 90, 100, 110, 125, 150, 200, 300, 500, 1000 };
#define NDIF 12
#define DIF1 4
#define DIF_BITS (16777216 | 33554432 | 67108864 | 134217728 | 268435456 | 536870912)
typedef struct { const char *name; int art; } FOE;   /* art: 2 civilian, 3 monster, 4 human */
static const FOE foes[] = {
 { "Earther",3 }, { "EartherSum",3 }, { "BigEarther",3 }, { "Bug",3 }, { "BugGreen",3 }, { "BigBug",3 }, { "Twoheader",3 }, { "TwoheaderBig",3 },
 { "Zerborg",3 }, { "Pluchido",3 }, { "Chikus",3 }, { "Chikusum",3 }, { "SmallSnatcher",3 }, { "Snatcher",3 }, { "Amfibrahiy",3 }, { "BioHelekopter",3 },
 { "Ganglin",3 }, { "SinisterWing",3 }, { "Creeper",3 }, { "Meduza",3 }, { "Stardrud",3 }, { "Silemakh",3 }, { "Trixxter",3 }, { "Yackurd",3 },
 { "Guarno",3 }, { "Elefantom",3 }, { "Zombi",3 }, { "Shaman",3 }, { "Rider",3 }, { "CrossBow",3 }, { "Swordsman",3 }, { "Flail",3 },
 { "Dual",3 }, { "EvilKing",3 }, { "Bullito",2 }, { "Tineelopes",2 }, { "Snail",2 }, { "WildRoadRunner",2 }, { "Knight",4 }, { "BigKnight",4 }, { "Archer",4 }, { "Malorik",4 } };
#define NFOE ((int)(sizeof(foes) / sizeof(foes[0])))
static const int spn_n[] = { 1, 2, 3, 5, 10, 20 };
#define NSN 6
static const int spd_d[] = { 15, 30, 60, 100, 200 };
#define NSD 5
static const int aim_rng[] = { 0, 100, 200, 400, 800, 1500 };    /* 0 = game value */
#define NAR 6
static const int aim_near[] = { 0, 0, 20, 50, 100, 200 };     /* index 0 = game value */
#define NANR 6
static const int aim_ang[] = { 0, 15, 30, 45, 90, 180 };      /* degrees, 0 = game value */
#define NAA 6
static const int aim_min[] = { 0, 10, 25, 50, 100 };
#define NAM 5
static const char *const aim_modes_l[2][5] = { { "STANDARD (BLICKRICHTUNG)", "NAECHSTES ZUERST", "FERNSTES ZUERST", "STAERKSTES (MEISTE HP)", "SCHWAECHSTES (WENIGSTE HP)" },
    { "DEFAULT (VIEW DIRECTION)", "NEAREST FIRST", "FARTHEST FIRST", "STRONGEST (MOST HP)", "WEAKEST (LEAST HP)" } };
#define aim_modes aim_modes_l[g_en]
#define NAMODE 5

static int ini_int(const char *sec, const char *k, int def) { return (int)GetPrivateProfileIntA(sec, k, def, g_ini); }
static void ini_set(const char *sec, const char *k, int v) { char b[16]; wsprintfA(b, "%d", v); WritePrivateProfileStringA(sec, k, b, g_ini); }
/* ---- v0.51: statistics (the game has no counters of its own): session + total in [Statistics] ---- */
static int g_st_kills, g_st_souls, g_stt_kills, g_stt_souls; static double g_st_en, g_stt_en; static DWORD g_st_ms, g_stt_ms, g_st_saved;
static void stats_load(void)
{
    char b[24]; int i; double v = 0;
    g_stt_kills = ini_int("Statistics", "Kills", 0); g_stt_souls = ini_int("Statistics", "Souls", 0);
    g_stt_ms = (DWORD)ini_int("Statistics", "PlayTimeS", 0) * 1000;
    GetPrivateProfileStringA("Statistics", "Energy", "0", b, sizeof(b), g_ini);
    for (i = 0; b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0');
    g_stt_en = v;
}
static void stats_save(void)
{
    char b[24]; double e = g_stt_en + g_st_en; int hi = (int)(e / 1e9), lo = (int)(e - (double)hi * 1e9);
    ini_set("Statistics", "Kills", g_stt_kills + g_st_kills); ini_set("Statistics", "Souls", g_stt_souls + g_st_souls);
    ini_set("Statistics", "PlayTimeS", (int)((g_stt_ms + g_st_ms) / 1000));
    if (hi > 0) wsprintfA(b, "%d%09d", hi, lo); else wsprintfA(b, "%d", lo);
    WritePrivateProfileStringA("Statistics", "Energy", b, g_ini);
}

static struct { char area[48]; void *aobj; float x, y, head; int hasHead; } g_slot[3];   /* memory only, bound to the area object */

/* ---- v0.59: INI names are English. Up to v0.58 sections/keys were German: take old entries over once
 * (only if the new key is missing) and delete them. Unknown keys keep their name (e.g. Keys = hex codes). ---- */
static const char *const ini_secmap[][2] = {
    { "Trainer", "Trainer" }, { "Overlay", "Overlay" }, { "Cheats", "Cheats" }, { "Buffs", "Buffs" }, { "Debug", "Debug" },
    { "Tasten", "Keys" }, { "Gegner", "Spawn" }, { "AutoZiel", "AutoTarget" }, { "Kampf", "Combat" }, { "Zauber", "Spells" },
    { "Welt", "World" }, { "Statistik", "Statistics" }, { "Profil1", "Profile1" }, { "Profil2", "Profile2" }, { "Profil3", "Profile3" }, { "Profil4", "Profile4" } };
static const char *const ini_keymap[][2] = {
    { "Taste", "Key" }, { "DIReparatur", "DIRepair" }, { "DSoundMessung", "DSoundTiming" }, { "MausTempo", "MouseSpeed" },
    { "Skalierung", "Scale" }, { "Prozent", "Percent" }, { "Reiter", "Tab" }, { "Sprache", "Language" },
    { "UnendlFeuerkraft", "InfiniteFirepower" }, { "VolleLadung", "FullCharge" }, { "ZauberSofort", "InstantSpells" }, { "MaxAusdauer", "MaxStamina" },
    { "NieHungrig", "NeverHungry" }, { "XpStufe", "XpStep" }, { "PunkteStufe", "PointsStep" }, { "StadtFaktor", "TownFactor" },
    { "EnergieStufe", "EnergyStep" }, { "AngriffsTempo", "AttackSpeed" }, { "Flugtempo", "FlightSpeed" }, { "TagTempo", "DaySpeed" },
    { "SpieltempoProzent", "GameSpeedPercent" }, { "Auswahl", "Unit" }, { "Anzahl", "Count" }, { "Abstand", "Distance" },
    { "Modus", "Mode" }, { "Reichweite", "Range" }, { "Nahradius", "NearRadius" }, { "Winkel", "Angle" }, { "Mindestabstand", "MinDistance" },
    { "Anzeige", "Display" }, { "Groesse", "Size" }, { "ReserveRahmen", "ReserveFrames" }, { "BuffsEinfrieren", "FreezeBuffs" },
    { "DebuffImmun", "DebuffImmune" }, { "Aufdecken", "Reveal" }, { "BuffDauer", "BuffDuration" }, { "Schaden", "Damage" },
    { "Flaeche", "Area" }, { "Seelen", "Souls" }, { "SpielzeitS", "PlayTimeS" }, { "Energie", "Energy" }, { "Gespeichert", "Saved" } };
#define NSECMAP ((int)(sizeof(ini_secmap) / sizeof(ini_secmap[0])))
#define NKEYMAP ((int)(sizeof(ini_keymap) / sizeof(ini_keymap[0])))
static int ini_has(const char *sec, const char *k) { char b[4]; GetPrivateProfileStringA(sec, k, "\x01", b, sizeof(b), g_ini); return b[0] != 1; }
static int ini_pfx(const char *a, const char *b) { while (*b) if (*a++ != *b++) return 0; return 1; }
static int ini_migrate(void)
{
    static char keys[4096]; char v[256]; const char *k, *nk; int i, j, n = 0;
    /* old values that changed meaning: ZeitAnhalten=1 -> TagTempo 0 (STOP), Spieltempo (v0.56 index) -> SpieltempoProzent */
    if (ini_has("Welt", "ZeitAnhalten")) {
        if (GetPrivateProfileIntA("Welt", "ZeitAnhalten", 0, g_ini) && !ini_has("Welt", "TagTempo")) WritePrivateProfileStringA("Welt", "TagTempo", "0", g_ini);
        WritePrivateProfileStringA("Welt", "ZeitAnhalten", 0, g_ini); n++; }
    if (ini_has("Welt", "Spieltempo")) {
        int x = (int)GetPrivateProfileIntA("Welt", "Spieltempo", 0, g_ini);
        if (!ini_has("Welt", "SpieltempoProzent") && x > 0 && x + 1 < NGS) ini_set("Welt", "SpieltempoProzent", gsp_f[x + 1]);   /* v0.65: gsp_f got the -1 step at index 1 */
        WritePrivateProfileStringA("Welt", "Spieltempo", 0, g_ini); n++; }
    for (i = 0; i < NSECMAP; i++) {
        const char *os = ini_secmap[i][0], *ns = ini_secmap[i][1]; int same = !lstrcmpiA(os, ns);
        if (!GetPrivateProfileStringA(os, 0, "", keys, sizeof(keys), g_ini)) continue;
        for (k = keys; *k; k += slen(k) + 1) {
            for (nk = k, j = 0; j < NKEYMAP; j++) if (!lstrcmpiA(k, ini_keymap[j][0])) { nk = ini_keymap[j][1]; break; }
            if (same && nk == k) continue;
            if (!ini_has(ns, nk)) { GetPrivateProfileStringA(os, k, "", v, sizeof(v), g_ini); WritePrivateProfileStringA(ns, nk, v, g_ini); }
            WritePrivateProfileStringA(os, k, 0, g_ini); n++;
        }
        if (!same) WritePrivateProfileStringA(os, 0, 0, g_ini);
    }
    {   /* comment line "; Taste=..." (the profile API ignores comments): replace it in the file itself */
        static char fb[65536], ob[65600]; static const char nc[] = "; Key=virtual key code, 33 = Page Up";
        DWORD len = 0, wr; HANDLE f; int p, q, o = 0;
        WritePrivateProfileStringA(0, 0, 0, g_ini);   /* flush the profile cache */
        f = CreateFileA(g_ini, 0x80000000, 1, 0, 3 /*OPEN_EXISTING*/, 0x80, 0);
        if (f == (HANDLE)-1) return n;
        ReadFile(f, fb, sizeof(fb) - 1, &len, 0); CloseHandle(f);
        if (len >= sizeof(fb) - 1) return n;
        for (p = 0; p < (int)len; p++) if ((!p || fb[p - 1] == '\n') && len - p > 8 && ini_pfx(fb + p, "; Taste=")) break;
        if (p >= (int)len) return n;
        for (q = p; q < (int)len && fb[q] != '\r' && fb[q] != '\n'; q++) ;
        for (i = 0; i < p; i++) ob[o++] = fb[i];
        for (i = 0; nc[i]; i++) ob[o++] = nc[i];
        for (i = q; i < (int)len; i++) ob[o++] = fb[i];
        f = CreateFileA(g_ini, 0x40000000, 0, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0);
        if (f != (HANDLE)-1) { WriteFile(f, ob, (DWORD)o, &wr, 0); CloseHandle(f); n++; }
    }
    return n;
}
static void init_paths(void)
{
    int i;
    GetModuleFileNameA(g_self, g_dir, 260);
    for (i = slen(g_dir); i > 0 && g_dir[i - 1] != 0x5C; i--) ;
    g_dir[i] = 0;
    scpy(g_ini, g_dir); scat(g_ini, ROAR_DIR);
    CreateDirectoryA(g_ini, 0);
    scpy(g_log, g_ini); scat(g_log, "\\roar.log");
    scat(g_ini, "\\roar.ini");
    { HANDLE f = CreateFileA(g_log, 0x40000000, 1, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0); if (f != (HANDLE)-1) CloseHandle(f); }
    if (GetFileAttributesA(g_ini) == (DWORD)-1) {
        WritePrivateProfileStringA("Trainer", "Key", "33", g_ini);
        WritePrivateProfileStringA("Trainer", "; Key", "virtual key code, 33 = Page Up", g_ini);
    }
    ini_migrate();
    cfg.key = ini_int("Trainer", "Key", 0x21);
    cfg.mspeed = ini_int("Trainer", "MouseSpeed", 60);
    cfg.scale = ini_int("Overlay", "Scale", 0);
    cfg.pct = ini_int("Overlay", "Percent", 80); if (cfg.pct < 40 || cfg.pct > 200) cfg.pct = 80;
    if (GetPrivateProfileIntA("Overlay", "Percent", -1, g_ini) == (UINT)-1) ini_set("Overlay", "Percent", 80);
    cfg.x = ini_int("Overlay", "X", -1); cfg.y = ini_int("Overlay", "Y", -1);
    cfg.tab = ini_int("Overlay", "Tab", 0);
    if (!ini_int("Overlay", "TabOrder", 0)) {   /* v0.72: DIFFICULTY moved next to SPAWN (old 6..9 -> new) */
        static const char tm[11] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 6, 10 };
        if (cfg.tab >= 0 && cfg.tab <= 10) cfg.tab = tm[cfg.tab]; ini_set("Overlay", "Tab", cfg.tab); ini_set("Overlay", "TabOrder", 1); }
    cfg.god = ini_int("Cheats", "Godmode", 0);
    cfg.infres = ini_int("Cheats", "InfiniteFirepower", 0);
    cfg.fullcharge = ini_int("Cheats", "FullCharge", 0);
    cfg.instspell = ini_int("Cheats", "InstantSpells", 0);
    cfg.stamina = ini_int("Cheats", "MaxStamina", 0);
    cfg.nohunger = ini_int("Cheats", "NeverHungry", 0);
    cfg.nohlim = ini_int("Cheats", "NoHeightLimit", 0);
    cfg.rapid = ini_int("Cheats", "SpellRapidfire", 0);
    cfg.rhold = ini_int("Cheats", "RapidfireHold", 0);
    cfg.climb = ini_int("Cheats", "ClimbSpeed", 0); if (cfg.climb < 0 || cfg.climb >= NCL) cfg.climb = 0;
    WritePrivateProfileStringA("Positionen", 0, 0, g_ini);   /* positions in memory only (old v3 section removed) */
    cfg.xpstep = ini_int("Cheats", "XpStep", 3); if (cfg.xpstep < 0 || cfg.xpstep >= NXP) cfg.xpstep = 3;
    cfg.cpstep = ini_int("Cheats", "PointsStep", 2); if (cfg.cpstep < 0 || cfg.cpstep >= NCP) cfg.cpstep = 2;
    cfg.townf = ini_int("Cheats", "TownFactor", 0); if (cfg.townf < 0 || cfg.townf >= NTF) cfg.townf = 0;
    cfg.enstep = ini_int("Cheats", "EnergyStep", 2); if (cfg.enstep < 0 || cfg.enstep >= NEN) cfg.enstep = 2;
    cfg.atkf = ini_int("Cheats", "AttackSpeed", 0); if (cfg.atkf < 0 || cfg.atkf >= NAF) cfg.atkf = 0;
    cfg.fly = ini_int("Cheats", "FlightSpeed", 0); if (cfg.fly < 0 || cfg.fly >= NFL) cfg.fly = 0;
    cfg.tdi = ini_int("World", "DaySpeed", 2);   /* v0.58: index, 0 = STOP, 2 = x1 */
    if (cfg.tdi < 0 || cfg.tdi >= NTD) cfg.tdi = 2;
    cfg.tfreeze = cfg.tdi == 0;
    cfg.gsp = ini_int("World", "GameSpeedPercent", 0);   /* v0.57: percent, 0 = OFF */
    if (cfg.gsp < -1 || cfg.gsp > 1000) cfg.gsp = 0;   /* v0.65: -1 = 0 % (frozen) */
    stats_load();
    cfg.foe = ini_int("Spawn", "Unit", 0); if (cfg.foe < 0 || cfg.foe >= NFOE) cfg.foe = 0;
    cfg.spn = ini_int("Spawn", "Count", 0); if (cfg.spn < 0 || cfg.spn >= NSN) cfg.spn = 0;
    cfg.spd = ini_int("Spawn", "Distance", 1); if (cfg.spd < 0 || cfg.spd >= NSD) cfg.spd = 1;
    cfg.spl = ini_int("Spawn", "Level", 0); if (cfg.spl < 0 || cfg.spl > 3) cfg.spl = 0;   /* index 0..3 = level 1..4 */
    {   int *dv[6] = { &cfg.dpd, &cfg.dhp, &cfg.das, &cfg.dms, &cfg.drg, &cfg.dxp }; static const char *const dk[6] = { "DamageToPlayer", "EnemyHP", "EnemyAttackSpeed", "EnemyMoveSpeed", "EnemyRegen", "XPReward" }; int k;
        for (k = 0; k < 6; k++) { *dv[k] = ini_int("Difficulty", dk[k], DIF1); if (*dv[k] < 0 || *dv[k] >= NDIF) *dv[k] = DIF1; } }   /* v0.71 */
    cfg.lairnb = ini_int("Difficulty", "LairsIgnoreTown", 0); cfg.lairsp = ini_int("Difficulty", "LairSpeed", 0); if (cfg.lairsp < 0 || cfg.lairsp > 5) cfg.lairsp = 0;   /* v0.74 */
    cfg.aimmode = ini_int("AutoTarget", "Mode", 0); if (cfg.aimmode < 0 || cfg.aimmode >= NAMODE) cfg.aimmode = 0;
    cfg.aimrng = ini_int("AutoTarget", "Range", 0); if (cfg.aimrng < 0 || cfg.aimrng >= NAR) cfg.aimrng = 0;
    cfg.aimnear = ini_int("AutoTarget", "NearRadius", 0); if (cfg.aimnear < 0 || cfg.aimnear >= NANR) cfg.aimnear = 0;
    cfg.aimang = ini_int("AutoTarget", "Angle", 0); if (cfg.aimang < 0 || cfg.aimang >= NAA) cfg.aimang = 0;
    cfg.aimmin = ini_int("AutoTarget", "MinDistance", 0); if (cfg.aimmin < 0 || cfg.aimmin >= NAM) cfg.aimmin = 0;
    cfg.buff = ini_int("Buffs", "Display", 1);
    cfg.bufpos = ini_int("Buffs", "Position", 0); if (cfg.bufpos < 0 || cfg.bufpos >= NBP) cfg.bufpos = 0;
    cfg.bufsz = ini_int("Buffs", "Size", 2); if (cfg.bufsz < 0 || cfg.bufsz >= NBS) cfg.bufsz = 2;
    cfg.resfix = ini_int("Spells", "ReserveFrames", 1);
    g_en = ini_int("Overlay", "Language", 0) ? 1 : 0;
    g_dbglog = ini_int("Debug", "Log", 0);
    g_dsmeas = ini_int("Trainer", "DSoundTiming", 0);
    cfg.bfreeze = ini_int("Combat", "FreezeBuffs", 0); cfg.debimm = ini_int("Combat", "DebuffImmune", 0); cfg.reveal = ini_int("Combat", "Reveal", 0);
    cfg.onehit = ini_int("Combat", "OneHit", 0); cfg.cbuf = ini_int("Combat", "Buff", 0);
#define LDK(v, k, nmax) cfg.v = ini_int("Combat", k, 0); if (cfg.v < 0 || cfg.v >= nmax) cfg.v = 0;
    LDK(bmult, "BuffDuration", 5) LDK(dmgm, "Damage", 6) LDK(rngm, "Range", 10) LDK(splm, "Area", 10) LDK(krad, "Radius", 5)
#undef LDK
    logw("roar.dll v" ROAR_VER " geladen");
}

/* ======================================================================= */
/* Game access                                                               */
/* ======================================================================= */
#define APP_PTR   0x65AF70
typedef void *(__thiscall *PFN_t0)(void*);
typedef int   (__thiscall *PFN_ti)(void*);
typedef void  (__thiscall *PFN_tI)(void*, int);
typedef void  (__thiscall *PFN_tF)(void*, float);
#define G_UNITLIST ((PFN_t0)0x427C80)
#define G_ADDXP    ((PFN_tF)0x43D000)
#define G_GETCP    ((PFN_ti)0x429680)
#define G_SETCP    ((PFN_tI)0x4296B0)
#define G_ADDSTONE ((PFN_tI)0x429B80)
typedef void  (__thiscall *PFN_tFF)(void*, float, float);
#define G_TELEPORT ((PFN_tFF)0x4193F0)
#define G_SPELLCHG ((PFN_tF)0x430540)

static BYTE *g_app, *g_P, *g_U, *g_E, *g_H;
static int g_godsaved = -1; static BYTE g_godorig;

static int find_player(void)
{
    BYTE *a, *b, *list;
    g_P = g_U = g_E = g_H = 0;
    if (!rd((void *)APP_PTR, 4) || !(g_app = (BYTE *)P32(APP_PTR, 0)) || !rd(g_app, 0x80)) { g_app = 0; return 0; }
    if (!rd(g_app + 0x44, 4) || !(a = (BYTE *)P32(g_app, 0x44)) || !rd(a + 0x28, 4)) return 0;
    if (!(b = (BYTE *)P32(a, 0x28)) || !rd(b + 0x88, 4)) return 0;
    if (!(g_P = (BYTE *)P32(b, 0x88)) || !rd(g_P, 0x48)) { g_P = 0; return 0; }
    list = g_P + 0x30;
    if ((int)P32(list, 8) <= 0 || !rd((void *)P32(list, 0x14), 4)) return 0;
    g_U = (BYTE *)G_UNITLIST(list);
    if (!g_U || !rd(g_U, 0xFA0)) { g_U = 0; return 0; }
    g_E = (BYTE *)P32(g_U, 0xF94);
    if (!g_E || !rd(g_E, 0x124)) { g_E = 0; return 0; }
    g_H = (BYTE *)P32(g_E, 0xC8);
    if (g_H && !rd(g_H, 0x10)) g_H = 0;
    return 1;
}

static void *g_aobj;   /* current area object */
static const char *cur_area(void)
{
    BYTE *a, *b; char *n;
    g_aobj = 0;
    if (!g_app || !rd(g_app + 0x1C, 4) || !(a = (BYTE *)P32(g_app, 0x1C)) || !rd(a + 0x38, 4)) return 0;
    if (!(b = (BYTE *)P32(a, 0x38)) || !rd(b + 0xAC, 8) || !(n = (char *)P32(b, 0xAC)) || !rd(n, 1)) return 0;
    g_aobj = b;
    return n;
}
/* Town: T = area+0x24; T+4 level, T+0x14 total energy (upgrade at 300*L^2), T+0x18 building set (max level 0x4643F0).
   Souls -> Area::AddEnergy 0x513350(float); the call at 0x41619C is redirected to hk_addenergy (factor). */
typedef void (__thiscall *PFN_AE)(void*, float);
static void __fastcall hk_addenergy(void *area, void *edx, float e)   /* only soul delivery (0x4160D0), once per soul */
{ float v = e * (float)town_f[cfg.townf]; g_st_souls++; g_st_en += v; ((PFN_AE)0x513350)(area, v); }
static void patch_energy(void)
{
    BYTE *p = (BYTE *)0x41619C; DWORD op;
    if (p[0] != 0xE8 || *(int *)(p + 1) != 0x513350 - 0x4161A1) { logw("Stadt-Energie-Hook: Bytes passen nicht"); return; }
    VirtualProtect(p, 5, 0x40, &op); *(int *)(p + 1) = (int)((BYTE *)hk_addenergy - (p + 5)); VirtualProtect(p, 5, op, &op);
    logw("Stadt-Energie-Hook 0x41619C aktiv");
}
/* ---- Auto target (keys AUTO TARGET / NEXT / PREVIOUS) ----------------------------------
   Player controller PC: 0x42BC60 collects candidates in list 0x65AAAC (+8 count, +0x14 array),
   search 0x406480 with U+0xE28 range, U+0xE2C near radius (all directions), U+0xE30 cone (degrees).
   Selection 0x42BAA0(PC, list): angle to view direction ascending, < 7 degrees difference -> nearer first,
   index PC+0x60. The call at 0x42BDC5 is redirected to hk_pick (default without filter -> original). */
typedef BYTE *(__thiscall *PFN_PICK)(void*, BYTE*);
static float aim_d2(BYTE *a, BYTE *b)
{
    float dx = PF(b, 0x144) - PF(a, 0x144), dy = PF(b, 0x148) - PF(a, 0x148), dz = PF(b, 0x14C) - PF(a, 0x14C);
    return dx * dx + dy * dy + dz * dz;
}
static float aim_hp(BYTE *e)
{
    BYTE *h;
    if (!rd(e + 0xC8, 4) || !(h = (BYTE *)P32(e, 0xC8)) || !rd(h, 0x10)) return 0;
    return PF(h, 8);
}
static float aim_key(BYTE *me, BYTE *e)   /* smaller = better */
{
    switch (cfg.aimmode) {
    case 1: return aim_d2(me, e);
    case 2: return -aim_d2(me, e);
    case 3: return -aim_hp(e);
    default: return aim_hp(e);
    }
}
static BYTE *__fastcall hk_pick(BYTE *pc, void *edx, BYTE *list)
{
    int n, i, j, idx; BYTE **it, *u, *me = 0;
    if ((!cfg.aimmode && !cfg.aimmin) || !rd(list, 0x18)) return ((PFN_PICK)0x42BAA0)(pc, list);
    n = (int)P32(list, 8); it = (BYTE **)P32(list, 0x14);
    if (n <= 0 || n > 4096 || !rd(it, n * 4)) return ((PFN_PICK)0x42BAA0)(pc, list);
    if ((u = ((BYTE *(__thiscall *)(void*))0x427C80)(pc + 0x30)) != 0) me = ((BYTE *(__thiscall *)(void*))0x415320)(u);
    if (!me || !rd(me, 0x150)) return ((PFN_PICK)0x42BAA0)(pc, list);
    if (cfg.aimmin) {                               /* drop targets that are too close (only if at least one remains) */
        float m2 = (float)aim_min[cfg.aimmin] * (float)aim_min[cfg.aimmin];
        for (i = j = 0; i < n; i++) if (it[i] && rd(it[i], 0x150) && aim_d2(me, it[i]) >= m2) j++;
        if (j > 0) { for (i = j = 0; i < n; i++) if (it[i] && rd(it[i], 0x150) && aim_d2(me, it[i]) >= m2) it[j++] = it[i]; P32(list, 8) = n = j; }
    }
    if (!cfg.aimmode) return ((PFN_PICK)0x42BAA0)(pc, list);
    for (i = 1; i < n; i++) {                       /* insertion sort by key */
        BYTE *e = it[i]; float k = aim_key(me, e);
        for (j = i - 1; j >= 0 && aim_key(me, it[j]) > k; j--) it[j + 1] = it[j];
        it[j + 1] = e;
    }
    idx = (int)P32(pc, 0x60);
    return idx >= 0 && idx < n ? it[idx] : it[0];
}
static void patch_reserve(void);
static void patch_aim(void)
{
    BYTE *p = (BYTE *)0x42BDC5; DWORD op;
    if (p[0] != 0xE8 || *(int *)(p + 1) != 0x42BAA0 - 0x42BDCA) { logw("Auto-Ziel-Hook: Bytes passen nicht"); return; }
    VirtualProtect(p, 5, 0x40, &op); *(int *)(p + 1) = (int)((BYTE *)hk_pick - (p + 5)); VirtualProtect(p, 5, op, &op);
    logw("Auto-Ziel-Hook 0x42BDC5 aktiv");
}
/* set search values every frame; "GAME" restores the remembered game value */
static void aim_field(int k, int off, int on, float v)
{
    static BYTE *au[3]; static float sv[3];
    if (au[k] && au[k] != g_U) au[k] = 0;            /* other player / new level: reset nothing */
    if (on) { if (!au[k]) { sv[k] = PF(g_U, off); au[k] = g_U; } if (PF(g_U, off) != v) PF(g_U, off) = v; }
    else if (au[k]) { PF(g_U, off) = sv[k]; au[k] = 0; }
}
static void apply_aim(void)
{
    aim_field(0, 0xE28, cfg.aimrng > 0, (float)aim_rng[cfg.aimrng]);
    aim_field(1, 0xE2C, cfg.aimnear > 0, (float)aim_near[cfg.aimnear]);
    aim_field(2, 0xE30, cfg.aimang > 0, (float)aim_ang[cfg.aimang]);
}
static BYTE *cur_town(void)
{
    BYTE *t;
    if (!cur_area() || !rd((BYTE *)g_aobj + 0x24, 4) || !(t = (BYTE *)P32(g_aobj, 0x24)) || !rd(t, 0x1C)) return 0;
    return t;
}
static int town_max(BYTE *t)
{
    BYTE *b = (BYTE *)P32(t, 0x18);
    if (!b || !rd(b, 0x14)) return 0;
    return ((int (__thiscall *)(void*))0x4643F0)(b);
}
static int slot_ok(int k, const char *ar) { return ar && g_slot[k].aobj && g_slot[k].aobj == g_aobj && !lstrcmpiA(ar, g_slot[k].area); }
static void slots_check(void)   /* area/level change or savegame loaded -> discard slots */
{
    const char *ar = cur_area(); int k;
    if (!ar) return;
    for (k = 0; k < 3; k++) if (g_slot[k].aobj && !slot_ok(k, ar)) { g_slot[k].aobj = 0; g_slot[k].area[0] = 0; }
}
/* ---- v0.51: flight speed, time of day, play time (per frame, game thread) ---- */
#define PD(p, o) (*(double *)((BYTE *)(p) + (o)))
static double g_tday_held, g_tday_last; static int g_tday_hold;
static BYTE *world_time(void)   /* W = [App+0xA8]: +0x58 time of day (double s), +0x28 DayTimeSpeed */
{
    BYTE *w;
    if (!g_app || !rd(g_app + 0xA8, 4) || !(w = (BYTE *)P32(g_app, 0xA8)) || !rd(w + 0x20, 0x48)) return 0;
    return w;
}
/* ---- v0.67: hold to fire (with SPELL RAPIDFIRE). The game only sees key edges, so while the fire input is held and a
   spell is selected, replay the dispatcher's release/press calls each time the unit is ready again:
   AIMED_FIRE (Space/Tab, action 0xAA, 0x4BC032): Q->0x42CBB0(3, pressed, 1.0f), Q = [[[app+0x44]+0x28]+0x88];
     the cast is issued on release (0x42C440), release tail as in the dispatcher (0x4BC0C0-0x4BC0F3).
   SELECT (left mouse, action 0x70, 0x4BC28B): 0x4D22D0([app+0x40], pressed), then 0x4CF650([app+0x40], 1);
     double click (< 0.3 s, < 3 px, last time cursor+0xE0) is defeated by clearing cursor+0xE0 before a press. ---- */
static int fg_game(void);
static void diff_tick(void);
static void lair_tick(void);
static void rapid_hold(void)
{
    static int ph, wait, src;                       /* ph 0 idle, 1 released (cast issued), 2 waiting for ready */
    BYTE *P, *Q, *cur; int k, m;
    if (!cfg.rapid || !cfg.rhold || !g_U || !g_app || cfg.visible || !fg_game()) { ph = 0; return; }
    k = (GetAsyncKeyState(0x20) & 0x8000) || (GetAsyncKeyState(0x09) & 0x8000);
    m = (GetAsyncKeyState(0x01) & 0x8000) != 0;
    if (!k && !m) { ph = 0; return; }
    if (!rd(g_app + 0x34, 0x10) || !(P = (BYTE *)P32(g_app, 0x44)) || !rd(P + 0x28, 4) || !(P = (BYTE *)P32(P, 0x28))
        || !rd(P + 0x88, 4) || !(Q = (BYTE *)P32(P, 0x88)) || !rd(Q, 0xB0) || P32(Q, 0xAC)) { ph = 0; return; }
    if (!rd((void *)P32(g_app, 0x5C), 4) || ((char (__thiscall *)(void*))0x4E9A50)((void *)P32(g_app, 0x5C))) { ph = 0; return; }
    if (g_app[0xA4] & 0x10) { ph = 0; return; }
    cur = (BYTE *)P32(g_app, 0x40);
    if (ph == 1) {                                  /* re-arm: press again (the key is still physically down) */
        if (src) ((void (__thiscall *)(void*, int, int, float))0x42CBB0)(Q, 3, 1, 1.0f);
        else if (cur && rd(cur, 0xF0)) { PD(cur, 0xE0) = 0.0; ((void (__thiscall *)(void*, int))0x4D22D0)(cur, 1); }
        ph = 2; wait = 0; return;
    }
    if (ph == 2) {                                  /* wait until the cast started and ended (or 300 ticks) */
        if (++wait < 3) return;
        if ((P32(g_U, 0xF08) || P32(g_U, 0xF00)) && wait < 300) return;
        ph = 0;
    }
    if (P32(g_U, 0xFE0) != 1 || P32(g_U, 0xF08) || P32(g_U, 0xF00)) return;
    src = k;                                        /* release = fire */
    if (src) {
        ((void (__thiscall *)(void*, int, int, float))0x42CBB0)(Q, 3, 0, 1.0f);
        ((void (__thiscall *)(void*, int))0x4E46C0)((void *)P32(g_app, 0x5C), 1);
        ((void (__thiscall *)(void*))0x4347E0)((void *)P32(g_app, 0x34));
        ((void (__thiscall *)(void*))0x433CB0)((void *)P32(g_app, 0x34));
        ((void (__thiscall *)(void*))0x434740)((void *)P32(g_app, 0x34));
    } else if (cur && rd(cur, 0xF0)) {
        ((void (__thiscall *)(void*, int))0x4D22D0)(cur, 0);
        ((void (__thiscall *)(void*, int))0x4CF650)(cur, 1);
    }
    ph = 1;
}
static void tick_extra(void)
{
    static float base, lastw; static BYTE *lastU; static int lastf; static DWORD lastt;
    DWORD now = GetTickCount(), dt = lastt ? now - lastt : 0; BYTE *w;
    lastt = now;
    if (g_U && dt < 1000) g_st_ms += dt;                        /* play time only with a player */
    if (now - g_st_saved > 15000) { g_st_saved = now; if (g_st_kills || g_st_souls || g_st_ms) stats_save(); }
    if ((w = world_time())) {                                    /* freeze time of day: reset the value after the game advanced it */
        if (cfg.tfreeze) { if (!g_tday_hold) { g_tday_held = PD(w, 0x58); g_tday_hold = 1; } PD(w, 0x58) = g_tday_held; }
        else {                                                   /* v0.58: scale the increase since the last frame by the factor (not for jumps >= 1 h) */
            static BYTE *lw; double t = PD(w, 0x58), d = t - g_tday_last;
            g_tday_hold = 0;
            if (w == lw && cfg.tdi != 2 && d > 0 && d < 3600.0) { t = g_tday_last + d * (double)tdf[cfg.tdi] / 10.0; PD(w, 0x58) = t; }
            lw = w; g_tday_last = t;
        }
    }
    {   /* v0.56: game speed. G = [App+0x5C]; main loop 0x46D90A: time speed = 0x4E6050() = [G+0x45D8] step x [G+0x392C] TimeSpeed (default 2.0).
         * Game: step 0..1 in 0.25 steps (0x4EB970/0x4EB9FA, plus clamps >1 to 1), nothing is clamped above that. */
        static int held; BYTE *G;
        if (g_app && rd(g_app + 0x5C, 4) && (G = (BYTE *)P32(g_app, 0x5C)) && rd(G + 0x392C, 4) && rd(G + 0x45D8, 4)) {
            float ts = PF(G, 0x392C);
            if (ts > 0.01f && ts < 100.0f) {
                if (cfg.gsp) { PF(G, 0x45D8) = cfg.gsp < 0 ? 0.0f : (float)cfg.gsp / 100.0f / ts; held = 1; }   /* 0 = frozen like the game pause (0x4E60C3) */
                else if (held) { PF(G, 0x45D8) = 1.0f / ts; held = 0; }   /* switched off -> 100 % */
            }
        }
    }
    {   /* v0.62: altitude limit. U+0xE1C = max height above ground (from type descriptor +0x2C, never written at runtime);
         * clamps at 0x417C51 (Q/A target U+0xE20), 0x4176B5 (climb brake), setters 0x415590/0x419980/0x419A20/0x41E100. */
        static BYTE *hU; static float hbase;
        if (g_U && rd(g_U + 0xE1C, 12)) {
            float c = PF(g_U, 0xE1C);
            if (g_U != hU) { hU = g_U; hbase = 0; }
            if (cfg.nohlim) { if (c != HLIM_MAX) { char m[64]; hbase = c; PF(g_U, 0xE1C) = HLIM_MAX; wsprintfA(m, "Hoehe: Max %d -> %d", (int)c, (int)HLIM_MAX); logw(m); } }
            else if (hbase > 0) {                               /* switched off: restore, pull the target back into range */
                if (c == HLIM_MAX) PF(g_U, 0xE1C) = hbase;
                if (PF(g_U, 0xE20) > hbase) PF(g_U, 0xE20) = hbase;
                hbase = 0; }
        }
        {   /* v0.63: climb speed. U+0xE24 = climb acceleration (FlyClimb, added to F4C*k in 0x417746..0x4178A7); top vertical speed
             * |U+0xF1C| <= F4C*0.277*C84 is raised by climb_stub (0x41785B/0x41791D) for the player only */
            static BYTE *cU; static float cbase, clast; float f = (float)climb_f[cfg.climb] / 10.0f;
            if (g_U && rd(g_U + 0xE24, 4)) {
                float c = PF(g_U, 0xE24);
                if (g_U != cU) { cU = g_U; cbase = clast = 0; }
                if (cfg.climb) { if (c != clast) cbase = c; if (cbase > 0) { clast = cbase * f; PF(g_U, 0xE24) = clast; } }
                else { if (clast != 0 && c == clast) PF(g_U, 0xE24) = cbase; clast = 0; }
            }
            roar_climb_f = f; roar_climb_u = cfg.climb ? g_U : 0;
        }
    }
    if (g_U != lastU) { lastU = g_U; base = lastw = 0; lastf = 0; }   /* flight speed: U+0xC84 factor (vmax = skill x 0.277 x factor) */
    if (!g_U || !rd(g_U + 0xC84, 4)) return;
    { float c = PF(g_U, 0xC84), f = (float)fly_f[cfg.fly] / 10.0f, nw;
      if (!cfg.fly) { if (lastw != 0 && c == lastw) PF(g_U, 0xC84) = base; lastw = 0; lastf = 0; return; }
      if (c != lastw) base = c;                                  /* new base value (buff, level) */
      if (base <= 0) return;
      nw = base * f; PF(g_U, 0xC84) = nw; lastw = nw;
      if (lastf != cfg.fly) {                                    /* apply to travel speed immediately: U::0x41E2B0(v) clamps C+0x98 */
          BYTE *ct; float of = lastf ? (float)fly_f[lastf] / 10.0f : 1.0f;
          if (rd(g_U + 0xF88, 4) && (ct = (BYTE *)P32(g_U, 0xF88)) && rd(ct + 0x98, 4))
              ((void (__thiscall *)(void*, float))0x41E2B0)(g_U, PF(ct, 0x98) * f / of);
          lastf = cfg.fly; } }
}
static void apply_cheats(void)
{
    BYTE *w;
    if (g_app) {                                       /* godmode flag (maintained even without a player) */
        if (cfg.god) { if (g_godsaved < 0) { g_godorig = g_app[0x75]; g_godsaved = 1; } g_app[0x75] = 1; }
        else if (g_godsaved > 0) { g_app[0x75] = g_godorig; g_godsaved = -1; }
    }
    tick_extra();
    if (!g_U) return;
    if (cfg.god && g_H && PF(g_H, 0xC) > 0) PF(g_H, 8) = PF(g_H, 0xC);
    w = g_U + 0xCF8;
    if (cfg.infres && PF(w, 0x34) > 0) PF(w, 0x2C) = PF(w, 0x34);
    if (cfg.fullcharge && PF(w, 0x38) > 0) PF(w, 0x30) = PF(w, 0x38);
    if (cfg.stamina && PF(g_U, 0xE38) > 0) PF(g_U, 0xE5C) = PF(g_U, 0xE38);
    if (cfg.nohunger && PF(g_U, 0xE3C) > 0) PF(g_U, 0xE60) = PF(g_U, 0xE3C);
    {   /* spell/attack speed like Rage: U+0xC7C (quality AttackSpeed, 0x41F705), base 1.0; cast time = animation / factor (0x41DFC9) */
        static BYTE *au; static float av;
        if (cfg.atkf > 0) { av = atk_f[cfg.atkf] / 10.0f; au = g_U; if (PF(g_U, 0xC7C) != av) PF(g_U, 0xC7C) = av; }
        else if (au) { if (au == g_U && PF(g_U, 0xC7C) == av) PF(g_U, 0xC7C) = 1.0f; au = 0; }
    }
    apply_aim();
    roar_rapid_u = cfg.rapid ? g_U : 0;   /* v0.66: read by rapid_stub */
    rapid_hold();
    diff_tick();   /* v0.71 */
    lair_tick();   /* v0.74 */
    {   BYTE *sp = g_U + 0xD34, **lst; int n = (int)P32(sp, 0x10), i;
        if (n > 0 && n <= 16 && rd((void *)P32(sp, 0x1C), n * 4)) {
            lst = (BYTE **)P32(sp, 0x1C);
            if (cfg.instspell || cfg.rapid) for (i = 0; i < n; i++)
                if (lst[i] && rd(lst[i], 0x10) && PF(lst[i], 8) > 0 && PF(lst[i], 0xC) < PF(lst[i], 8))
                    G_SPELLCHG(lst[i], PF(lst[i], 8) - PF(lst[i], 0xC));
        }
    }
}

/* ======================================================================= */
/* Drawing (5x7 bitmap font as rectangles, like dragon_gfx)                  */
/* ======================================================================= */
static const BYTE font_digits[10][7] = {
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},
 {31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12}};
static const BYTE font_alpha[26][7] = {
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{28,18,17,17,17,18,28},
 {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
 {14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
 {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
 {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,17,10,4,4,4},{31,1,2,4,8,16,31}};
static const char punct_ch[] = ".:-/%()=<>,+";
static const BYTE font_punct[12][7] = {
 {0,0,0,0,0,12,12},{0,12,12,0,12,12,0},{0,0,0,31,0,0,0},{0,1,2,4,8,16,0},{24,25,2,4,8,19,3},
 {2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,0,31,0,31,0,0},{2,4,8,16,8,4,2},{8,4,2,1,2,4,8},{0,0,0,0,12,4,8},{0,4,4,31,4,4,0}};
static const BYTE *glyph(char c)
{
    int i;
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= '0' && c <= '9') return font_digits[c - '0'];
    if (c >= 'A' && c <= 'Z') return font_alpha[c - 'A'];
    for (i = 0; punct_ch[i]; i++) if (punct_ch[i] == c) return font_punct[i];
    return 0;
}

enum { D_Release = 2, D_GetViewport = 41, D_SetViewport = 40, D_BeginScene = 34, D_EndScene = 35,
       D_SetRenderState = 50, D_GetRenderState = 51, D_GetTexture = 60, D_SetTexture = 61,
       D_GetTSS = 62, D_SetTSS = 63, D_DrawPrimitiveUP = 72, D_SetVertexShader = 76, D_GetVertexShader = 77,
       D_SetPixelShader = 88, D_GetPixelShader = 89 };
typedef HRESULT (WINAPI *PFN_v)(void*);
typedef HRESULT (WINAPI *PFN_u)(void*, DWORD);
typedef HRESULT (WINAPI *PFN_uu)(void*, DWORD, DWORD);
typedef HRESULT (WINAPI *PFN_up)(void*, DWORD, DWORD*);
typedef HRESULT (WINAPI *PFN_uup)(void*, DWORD, DWORD, DWORD*);
typedef HRESULT (WINAPI *PFN_uuu)(void*, DWORD, DWORD, DWORD);
typedef HRESULT (WINAPI *PFN_p)(void*, DWORD*);
typedef HRESULT (WINAPI *PFN_upp)(void*, DWORD, void**);
typedef HRESULT (WINAPI *PFN_upv)(void*, DWORD, void*);
typedef HRESULT (WINAPI *PFN_vp)(void*, void*);
typedef HRESULT (WINAPI *PFN_DPUP)(void*, DWORD, UINT, const void*, UINT);

typedef struct { float x, y, z, rhw; DWORD col; } VTX;
#define MAXV 6000
static VTX g_v[MAXV]; static int g_nv; static void *g_dev; static int g_s = 1;
static float g_k = 1; static int g_uw = 800, g_uh = 600, g_ux, g_uy;   /* UI space (scaled with g_k) */

static void flush(void)
{
    if (g_nv) ((PFN_DPUP)VT(g_dev)[D_DrawPrimitiveUP])(g_dev, 4 /*TRIANGLELIST*/, g_nv / 3, g_v, sizeof(VTX));
    g_nv = 0;
}
static void rect(float x, float y, float w, float h, DWORD c)
{
    VTX *v; int i;
    if (g_nv + 6 > MAXV) flush();
    x *= g_k; y *= g_k; w *= g_k; h *= g_k;
    v = &g_v[g_nv]; g_nv += 6;
    v[0].x = x;     v[0].y = y;     v[1].x = x + w; v[1].y = y;     v[2].x = x;     v[2].y = y + h;
    v[3].x = x + w; v[3].y = y;     v[4].x = x + w; v[4].y = y + h; v[5].x = x;     v[5].y = y + h;
    for (i = 0; i < 6; i++) { v[i].z = 0; v[i].rhw = 1; v[i].col = c; }
}
static void text(int x, int y, const char *s, DWORD c)
{
    for (; *s; s++, x += 6 * g_s) {
        const BYTE *g = glyph(*s); int r;
        if (!g) continue;
        for (r = 0; r < 7; r++) {
            int b = 4;
            while (b >= 0) {
                if (g[r] & (1 << b)) { int st = b; while (b >= 0 && (g[r] & (1 << b))) b--;
                    rect((float)(x + (4 - st) * g_s), (float)(y + r * g_s), (float)((st - b) * g_s), (float)g_s, c); }
                else b--;
            }
        }
    }
}
static void cursor(int x, int y)
{
    int r, s = g_s > 1 ? g_s / 2 + 1 : 1;
    for (r = 0; r < 12; r++) { int w = r < 9 ? r + 1 : 12 - r; rect((float)(x - s), (float)(y + r * s - s), (float)((w + 2) * s), (float)(3 * s), 0xFF000000); }
    for (r = 0; r < 12; r++) { int w = r < 9 ? r + 1 : 12 - r; rect((float)x, (float)(y + r * s), (float)(w * s), (float)s, 0xFFFFE060); }
}

/* ======================================================================= */
/* Input: own DInput mouse device + blocking of the game mouse               */
/* ======================================================================= */
static const GUID IID_DI8A = {0xBF798030,0x483A,0x4DA2,{0xAA,0x99,0x5D,0x64,0xED,0x36,0x97,0x00}};
static const GUID IID_DI8W = {0xBF798031,0x483A,0x4DA2,{0xAA,0x99,0x5D,0x64,0xED,0x36,0x97,0x00}};
static const GUID GUID_SysMouse = {0x6F1D2B60,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID GUID_XAxis = {0xA36D02E0,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID GUID_YAxis = {0xA36D02E1,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
static const GUID GUID_ZAxis = {0xA36D02E2,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
typedef struct { const GUID *g; DWORD ofs, type, flags; } DIOBJFMT;
typedef struct { DWORD size, objsize, flags, datasize, nobjs; const DIOBJFMT *objs; } DIDATAFMT;
#define ANYINST 0x00FFFF00
#define OPT     0x80000000
static const DIOBJFMT mouse_objs[] = {
    { &GUID_XAxis, 0, 0x03 | ANYINST, 0 }, { &GUID_YAxis, 4, 0x03 | ANYINST, 0 },
    { &GUID_ZAxis, 8, 0x03 | ANYINST | OPT, 0 },
    { 0, 12, 0x0C | ANYINST, 0 }, { 0, 13, 0x0C | ANYINST, 0 },
    { 0, 14, 0x0C | ANYINST | OPT, 0 }, { 0, 15, 0x0C | ANYINST | OPT, 0 } };
static const DIDATAFMT mouse_fmt = { 24, 16, 2 /*DIDF_RELAXIS*/, 16, 7, mouse_objs };
typedef struct { long x, y, z; BYTE b[4]; } DIMOUSE;
typedef HRESULT (WINAPI *PFN_DI8Create)(HMODULE, DWORD, const GUID*, void**, void*);
typedef HRESULT (WINAPI *PFN_DICreateDev)(void*, const GUID*, void**, void*);
typedef HRESULT (WINAPI *PFN_GetState)(void*, DWORD, void*);
typedef HRESULT (WINAPI *PFN_GetData)(void*, DWORD, void*, DWORD*, DWORD);

static struct { void **vt; PFN_vp caps; PFN_GetState st; PFN_GetData dt; } g_divt[2]; static int g_ndivt;
static struct { void *dev; int mouse; } g_devs[16]; static int g_ndevs;
static void *g_mouse; static int g_mousemode; static HWND g_hwnd;
static int g_cx, g_cy, g_btn, g_click, g_drag; static long g_accx, g_accy;

static void *g_kbdev; static int g_capture = -1, g_capblock;
static char g_msg[64]; static int g_msgt;
static int vt_idx(void *dev) { int i; for (i = 0; i < g_ndivt; i++) if (g_divt[i].vt == VT(dev)) return i; return -1; }
static int is_mouse(void *dev, int vi)
{
    int i; DWORD caps[11];
    for (i = 0; i < g_ndevs; i++) if (g_devs[i].dev == dev) return g_devs[i].mouse;
    memset(caps, 0, sizeof(caps)); caps[0] = 44;
    g_divt[vi].caps(dev, caps);
    i = (caps[2] & 0xFF) == 0x12;
    if (g_ndevs < 16) { g_devs[g_ndevs].dev = dev; g_devs[g_ndevs].mouse = i; g_ndevs++; }
    return i;
}
static HRESULT WINAPI hk_GetState(void *dev, DWORD cb, void *data)
{
    int vi = vt_idx(dev); HRESULT hr;
    if (vi < 0) return -1;
    hr = g_divt[vi].st(dev, cb, data);
    if (hr >= 0 && (g_mousemode) && dev != g_mouse && is_mouse(dev, vi)) memset(data, 0, cb);
    if (hr >= 0 && (g_capture >= 0 || g_capblock > 0) && dev == g_kbdev) memset(data, 0, cb);
    return hr;
}
static void km_filter(BYTE *rg, DWORD cbo, DWORD cap, DWORD *inout);
static HRESULT WINAPI hk_GetData(void *dev, DWORD cbo, void *rg, DWORD *inout, DWORD fl)
{
    int vi = vt_idx(dev); HRESULT hr; DWORD cap = inout ? *inout : 0;
    if (vi < 0) return -1;
    hr = g_divt[vi].dt(dev, cbo, rg, inout, fl);
    if (hr >= 0 && dev == g_kbdev && rg && inout && cbo >= 20 && !(fl & 1 /*PEEK*/)) km_filter((BYTE *)rg, cbo, cap, inout);
    if (hr >= 0 && (g_mousemode) && rg && inout && dev != g_mouse && is_mouse(dev, vi)) *inout = 0;
    if (hr >= 0 && (g_capture >= 0 || g_capblock > 0) && dev == g_kbdev && inout) *inout = 0;
    return hr;
}
static void hook_divt(void *dev)
{
    void **vt = VT(dev); int i; void *a, *b;
    for (i = 0; i < g_ndivt; i++) if (g_divt[i].vt == vt) return;
    if (g_ndivt >= 2) return;
    a = hook_slot(vt, 9, (void *)hk_GetState); b = hook_slot(vt, 10, (void *)hk_GetData);
    if (!a || !b) return;
    g_divt[g_ndivt].vt = vt; g_divt[g_ndivt].caps = (PFN_vp)vt[3];
    g_divt[g_ndivt].st = (PFN_GetState)a; g_divt[g_ndivt].dt = (PFN_GetData)b;
    g_ndivt++;
}
static void init_input(void)
{
    HMODULE m = LoadLibraryA("dinput8.dll"); PFN_DI8Create create; void *di; int k; char buf[96];
    static int done; if (done) return; done = 1;
    if (!m || !(create = (PFN_DI8Create)GetProcAddress(m, "DirectInput8Create"))) { logw("FEHLER: dinput8"); return; }
    for (k = 0; k < 2; k++) {
        void *dev = 0;
        if (create(g_self, 0x0800, k ? &IID_DI8W : &IID_DI8A, &di, 0) < 0) continue;
        if (((PFN_DICreateDev)VT(di)[3])(di, &GUID_SysMouse, &dev, 0) >= 0 && dev) {
            hook_divt(dev);
            if (!k) {
                HRESULT h1 = ((PFN_vp)VT(dev)[11])(dev, (void *)&mouse_fmt);
                HRESULT h2 = ((PFN_upv)VT(dev)[13])(dev, (DWORD)g_hwnd, (void *)(0x2 | 0x8));
                wsprintfA(buf, "Trainer-Maus: SetDataFormat=0x%08X Coop=0x%08X", h1, h2); dlogw(buf);
                if (h1 >= 0) { g_mouse = dev; continue; }
            }
            ((PFN_v)VT(dev)[2])(dev);
        }
    }
    wsprintfA(buf, "DInput-Hooks: %d VTable(s)", g_ndivt); logw(buf);
}
static int g_gw = 800, g_gh = 600;
static void read_mouse(void)
{
    DIMOUSE ms; int vi;
    g_btn = 0;
    if (!g_mouse || (vi = vt_idx(g_mouse)) < 0) return;
    ((PFN_v)VT(g_mouse)[7])(g_mouse);
    if (g_divt[vi].st(g_mouse, sizeof(ms), &ms) < 0) return;
    g_accx += ms.x * cfg.mspeed; g_accy += ms.y * cfg.mspeed;
    g_cx += g_accx / 100; g_accx %= 100; g_cy += g_accy / 100; g_accy %= 100;
    if (g_cx < 0) g_cx = 0; if (g_cx > g_gw - 1) g_cx = g_gw - 1;
    if (g_cy < 0) g_cy = 0; if (g_cy > g_gh - 1) g_cy = g_gh - 1;
    g_btn = (ms.b[0] & 0x80) != 0;
}

/* ======================================================================= */
/* Keymapper: DInput action mapping (game 0x4B9EDF BuildActionMap / 0x4B9FAD SetActionMap)              */
/* DIACTIONFORMAT +0x0C count, +0x10 DIACTION[] (0x28: +0 uAppData, +4 semantic, +8 flags,               */
/* +0x0C name, +0x10 guidInstance, +0x20 dwObjID, +0x24 dwHow). Remapping = replace the instance in dwObjID. */
/* ======================================================================= */
static const GUID GUID_SysKeyboard = {0x6F1D2B61,0xD5A0,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}};
typedef HRESULT (WINAPI *PFN_SetAM)(void*, void*, const void*, DWORD);
static struct { void **vt; PFN_SetAM set; } g_amvt[2]; static int g_namvt;
typedef struct { DWORD sem, app, ofs; int orig, map, down, active; char name[28]; } KMAP;
#define MAXKM 96
static KMAP g_km[MAXKM]; static int g_nkm;
static BYTE *g_diaf; static const void *g_amuser;

static int guid_eq(const void *a, const void *b) { const DWORD *x = a, *y = b; return x[0] == y[0] && x[1] == y[1] && x[2] == y[2] && x[3] == y[3]; }
static KMAP *km_find(DWORD sem, DWORD app) { int i; for (i = 0; i < g_nkm; i++) if (g_km[i].sem == sem && g_km[i].app == app) return &g_km[i]; return 0; }
static const char *const km_de[][2] = { {"SAVE_LOAD","SPEICHERN/LADEN"}, {"MAP","KARTE"}, {"MINMAP","MINIKARTE"}, {"HELP","HILFE"},
        {"PAUSE","PAUSE"}, {"MENU","MENUE"}, {"OPTIONS","OPTIONEN"}, {"STATISTICS","STATISTIK"}, {"CONSOLE","KONSOLE"},
        {"BUILD","BAUEN"}, {"MISSION_DESCRIPTION","MISSION"}, {"SCREENSHOT","BILDSCHIRMFOTO"}, {"QUEUE_SPELLS","ZAUBER-WARTESCHL."} };
static void km_name(KMAP *k, BYTE *act)
{
#define de km_de
    const BYTE *n = (const BYTE *)P32(act, 0xC); char t[40]; int i = 0, j;
    t[0] = 0;
    if (n && rd(n, 2)) {
        int wide = n[1] == 0;
        for (j = 0; i < 39 && n[j * (wide ? 2 : 1)] && rd(n + j * (wide ? 2 : 1), 2); j++) t[i++] = (char)n[j * (wide ? 2 : 1)];
        t[i] = 0;
    }
    { const char *p = t; if (t[0] == 'D' && t[1] == 'I' && t[2] == 'A' && t[3] == '_' && i > 9 && t[8] == '_') p = t + 9;
      if (!*p) { wsprintfA(k->name, "AKTION %08X", k->sem); return; }
      if (p[0] == 'S' && p[1] == 'P' && p[2] == 'E' && p[3] == 'L' && p[4] == 'L' && p[5] >= '0' && p[5] <= '9') { wsprintfA(k->name, "ZAUBER %s", p + 5); return; }
      if (p[0] == 'W' && p[1] == 'E' && p[2] == 'A' && p[3] == 'P' && p[4] == 'O' && p[5] == 'N') { const char *q = p + 6; while (*q == '_' || *q == ' ') q++;
          if (*q >= '0' && *q <= '9') { wsprintfA(k->name, "WAFFE %s", q); return; } }
      for (i = 0; i < (int)(sizeof(de) / sizeof(de[0])); i++) if (!lstrcmpiA(p, de[i][0])) { scpy(k->name, de[i][1]); return; }
      for (i = 0; i < 27 && p[i]; i++) k->name[i] = p[i] == '_' ? ' ' : p[i]; k->name[i] = 0; }
}
#undef de
static int pfx(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static void km_disp(const char *n, char *out)   /* internal German name -> display (EN: game name) */
{
    int i;
    if (!g_en) { scpy(out, n); return; }
    if (pfx(n, "ZAUBER ")) { scpy(out, "SPELL "); scat(out, n + 7); return; }
    if (pfx(n, "WAFFE ")) { scpy(out, "WEAPON "); scat(out, n + 6); return; }
    if (pfx(n, "AKTION ")) { scpy(out, "ACTION "); scat(out, n + 7); return; }
    for (i = 0; i < (int)(sizeof(km_de) / sizeof(km_de[0])); i++) if (!lstrcmpiA(n, km_de[i][1])) { const char *s = km_de[i][0]; int j; for (j = 0; s[j]; j++) out[j] = s[j] == '_' ? ' ' : s[j]; out[j] = 0; return; }
    scpy(out, n);
}
static int km_wanted(const KMAP *k)
{
    const char *n = k->name;
    if ((k->app >= 115 && k->app <= 117) || (k->app >= 150 && k->app <= 161)) return 1;   /* factory actions WEAPON1-3, SPELL1-12 */
    return(n[0] == 'Z' && n[1] == 'A' && n[2] == 'U' && n[3] == 'B' && n[4] == 'E' && n[5] == 'R' && n[6] == ' ') ||
           (n[0] == 'W' && n[1] == 'A' && n[2] == 'F' && n[3] == 'F' && n[4] == 'E' && n[5] == ' ' && n[6] >= '1' && n[6] <= '3' && !n[7]);
}
static int obj_dik(DWORD id) { return (int)((id >> 8) & 0xFFFF); }
static void km_record(BYTE *diaf)   /* do NOT change the action map, only remember keyboard actions */
{
    int n = (int)P32(diaf, 0xC), i; BYTE *a = (BYTE *)P32(diaf, 0x10);
    if (n <= 0 || n > 512 || !rd(a, n * 0x28)) return;
    for (i = 0; i < g_nkm; i++) g_km[i].active = 0;   /* the game has separate sets (game/menu): only inject the current one */
    for (i = 0; i < n; i++) {
        BYTE *act = a + i * 0x28; KMAP *k;
        int mapped = guid_eq(act + 0x10, &GUID_SysKeyboard) && P32(act, 0x24);
        /* v16: also take weapons 1-3 without game binding (how=0); injection works via uAppData */
        int weap = P32(act, 0) >= 115 && P32(act, 0) <= 117 && (P32(act, 4) >> 24) == 0x81;
        if (!mapped && !weap) continue;
        if (!(k = km_find(P32(act, 4), P32(act, 0)))) {   /* per (semantic, action): the menu set has the same semantic, a different action */
            char key[24];
            if (g_nkm >= MAXKM) continue;
            k = &g_km[g_nkm++]; k->sem = P32(act, 4); k->app = P32(act, 0); k->down = 0;
            wsprintfA(key, "%08X_%d", k->sem, k->app); k->map = ini_int("Keys", key, -2);
            if (k->map == -2) { wsprintfA(key, "%08X", k->sem); k->map = ini_int("Keys", key, -1); }   /* old key */
            km_name(k, act);
            if (!km_wanted(k)) { g_nkm--; continue; }   /* v13: only spells and weapons 1-3 */
        } k->orig = mapped ? obj_dik(P32(act, 0x20)) : -1; k->active = 1;
        if (k->map == k->orig) k->map = -1;
    }
}
static int devtype(void *dev)
{
    DWORD caps[11];
    memset(caps, 0, sizeof(caps)); caps[0] = 44;
    if (((PFN_vp)VT(dev)[3])(dev, caps) < 0) return 0;
    return caps[2] & 0xFF;
}
/* Repair: v7 let a broken mapping be saved permanently via SetActionMap (DirectInput user maps).
   Reset keyboard actions, BuildActionMap(DIDBAM_HWDEFAULTS = 4), then SetActionMap(DIDSAM_FORCESAVE = 2). */
typedef HRESULT (WINAPI *PFN_BAM)(void*, void*, const void*, DWORD);
static int g_direpair = -1;
static void di_defaults(void *dev, BYTE *diaf, const void *user)
{
    int n = (int)P32(diaf, 0xC), i, cnt = 0; BYTE *a = (BYTE *)P32(diaf, 0x10); HRESULT hr; char b[80];
    if (n <= 0 || n > 512 || !rd(a, n * 0x28)) return;
    for (i = 0; i < n; i++) {
        BYTE *act = a + i * 0x28; static const BYTE z[16];
        int kb = guid_eq(act + 0x10, &GUID_SysKeyboard) || (P32(act, 4) >> 24) == 0x81 || !P32(act, 0x24) || guid_eq(act + 0x10, z);
        if (!kb) continue;
        P32(act, 8) &= ~2u; memset(act + 0x10, 0, 16); P32(act, 0x20) = 0; P32(act, 0x24) = 0; cnt++;
    }
    hr = ((PFN_BAM)VT(dev)[29])(dev, diaf, user, 4);
    wsprintfA(b, "Reparatur: %d Aktionen zurueckgesetzt, BuildActionMap(HWDEFAULTS) hr=0x%08X", cnt, hr); logw(b);
}
static HRESULT WINAPI hk_SetActionMap(void *dev, void *diaf, const void *user, DWORD fl)
{
    int i, vi = -1;
    for (i = 0; i < g_namvt; i++) if (g_amvt[i].vt == VT(dev)) vi = i;
    if (vi < 0) return (HRESULT)0x80004005;
    if (diaf && rd(diaf, 0x14) && devtype(dev) == 0x13 /*DI8DEVTYPE_KEYBOARD*/) {
        static int first = 1;
        g_kbdev = dev; g_diaf = diaf; g_amuser = user;
        if (g_direpair < 0) g_direpair = ini_int("Trainer", "DIRepair", 1);
        if (g_direpair) {
            HRESULT hr; char b[64];
            di_defaults(dev, diaf, user);
            hr = g_amvt[vi].set(dev, diaf, user, 2 /*DIDSAM_FORCESAVE*/);
            wsprintfA(b, "Reparatur: SetActionMap(FORCESAVE) hr=0x%08X", hr); logw(b);
            if (hr >= 0) { g_direpair = 0; ini_set("Trainer", "DIRepair", 0); }
            g_nkm = 0; km_record(diaf);
            return hr;
        }
        km_record(diaf);
        if (first) { char b[64]; first = 0; wsprintfA(b, "SetActionMap Tastatur: %d Tasten-Aktionen", g_nkm); dlogw(b); }
    }
    { HRESULT hr = g_amvt[vi].set(dev, diaf, user, fl);
      if (hr < 0) { char b[64]; wsprintfA(b, "SetActionMap hr=0x%08X", hr); logw(b); }
      return hr; }
}
static void km_reapply(void) { int i; for (i = 0; i < g_nkm; i++) g_km[i].down = 0; }
typedef HRESULT (WINAPI *PFN_DI8C)(HMODULE, DWORD, const GUID*, void**, void*);
static PFN_DI8C o_DI8Create;
static HRESULT WINAPI my_DI8Create(HMODULE h, DWORD ver, const GUID *riid, void **out, void *outer)
{
    HRESULT hr = o_DI8Create(h, ver, riid, out, outer);
    if (hr >= 0 && out && *out && g_namvt < 2) {
        void *dev = 0, *old;
        if (((PFN_DICreateDev)VT(*out)[3])(*out, &GUID_SysKeyboard, &dev, 0) >= 0 && dev) {
            void **vt = VT(dev); int i, have = 0;
            for (i = 0; i < g_namvt; i++) if (g_amvt[i].vt == vt) have = 1;
            hook_divt(dev);   /* hook GetDeviceState/GetDeviceData before the game starts (keymapper) */
            if (!have && (old = hook_slot(vt, 30, (void *)hk_SetActionMap))) {
                g_amvt[g_namvt].vt = vt; g_amvt[g_namvt].set = (PFN_SetAM)old; g_namvt++;
                logw("SetActionMap-Hook aktiv");
            }
            ((PFN_v)VT(dev)[2])(dev);
        }
    }
    return hr;
}
#define IAT_DI8CREATE 0x61B04C
static void hook_iat_di(void)
{
    void **slot = (void **)IAT_DI8CREATE;
    if (!rd(slot, 4) || (DWORD)*slot < 0x00300000) { logw("FEHLER: IAT DirectInput8Create"); return; }
    o_DI8Create = (PFN_DI8C)*slot;
    set_slot(slot, (void *)my_DI8Create);
}
/* Records (DIDEVICEOBJECTDATA: +0 ofs, +4 data, +8 time, +0xC seq, +0x10 uAppData):
   remove old keys of remapped actions, insert new keys via GetAsyncKeyState as the action */
static int fg_game(void) { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }
static void km_filter(BYTE *rg, DWORD cbo, DWORD cap, DWORD *inout)
{
    static DWORD seq = 0x40000000; DWORD n = *inout, i, j; int k, any = 0, fg;
    for (k = 0; k < g_nkm; k++) if (g_km[k].map >= 0) any = 1;
    if (!any) return;
    for (i = j = 0; i < n; i++) {                 /* remove real records of remapped actions (by uAppData) */
        BYTE *r = rg + i * cbo; int drop = 0;
        { static int logged; if (logged < 40) { char b[80]; logged++; wsprintfA(b, "KB-Datensatz ofs=0x%X data=0x%X app=%d", P32(r, 0), P32(r, 4), P32(r, 0x10)); dlogw(b); } }
        for (k = 0; k < g_nkm; k++) if (g_km[k].active && g_km[k].map >= 0 && P32(r, 0x10) == g_km[k].app) { g_km[k].ofs = P32(r, 0); drop = 1; break; }
        if (!drop) { if (i != j) memcpy(rg + j * cbo, r, cbo); j++; }
    }
    fg = fg_game() && g_capture < 0 && !g_capblock;
    for (k = 0; k < g_nkm; k++) {                 /* add new keys */
        KMAP *m = &g_km[k]; int vk, d;
        if (m->map < 0 || !m->active) { m->down = 0; continue; }
        vk = (int)MapVirtualKeyA((m->map & 0x80) ? (0xE000 | (m->map & 0x7F)) : m->map, 3);
        d = fg && vk && (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (d != m->down && j < cap) {
            BYTE *r = rg + j * cbo; memset(r, 0, cbo);
            P32(r, 0) = m->ofs ? m->ofs : m->orig >= 0 ? (DWORD)m->orig : (m->sem & 0xFF); P32(r, 4) = d ? 0x80 : 0; P32(r, 8) = GetTickCount(); P32(r, 0xC) = seq++; P32(r, 0x10) = m->app;
            m->down = d; j++;
        }
    }
    *inout = j;
}
/* v0.60: fixed English names for non-character keys (GetKeyNameText uses the Windows language,
   e.g. "Bild-nach-oben"); sc = scan code, ext = extended-key flag. 0 = use GetKeyNameText. */
static const char *key_en(int sc, int ext)
{
    static const struct { unsigned char sc, ext; const char *n; } t[] = {
        {0x01,0,"ESC"}, {0x0E,0,"BACKSPACE"}, {0x0F,0,"TAB"}, {0x1C,0,"ENTER"}, {0x1C,1,"NUM ENTER"},
        {0x1D,0,"CTRL"}, {0x1D,1,"RIGHT CTRL"}, {0x2A,0,"SHIFT"}, {0x36,0,"RIGHT SHIFT"}, {0x38,0,"ALT"},
        {0x38,1,"ALT GR"}, {0x39,0,"SPACE"}, {0x3A,0,"CAPS LOCK"}, {0x3B,0,"F1"}, {0x3C,0,"F2"}, {0x3D,0,"F3"},
        {0x3E,0,"F4"}, {0x3F,0,"F5"}, {0x40,0,"F6"}, {0x41,0,"F7"}, {0x42,0,"F8"}, {0x43,0,"F9"}, {0x44,0,"F10"},
        {0x57,0,"F11"}, {0x58,0,"F12"}, {0x45,0,"NUM LOCK"}, {0x45,1,"PAUSE"}, {0x46,0,"SCROLL LOCK"},
        {0x37,0,"NUM *"}, {0x37,1,"PRINT"}, {0x35,1,"NUM /"}, {0x4A,0,"NUM -"}, {0x4E,0,"NUM +"},
        {0x47,0,"NUM 7"}, {0x48,0,"NUM 8"}, {0x49,0,"NUM 9"}, {0x4B,0,"NUM 4"}, {0x4C,0,"NUM 5"}, {0x4D,0,"NUM 6"},
        {0x4F,0,"NUM 1"}, {0x50,0,"NUM 2"}, {0x51,0,"NUM 3"}, {0x52,0,"NUM 0"}, {0x53,0,"NUM DEL"},
        {0x47,1,"HOME"}, {0x48,1,"UP"}, {0x49,1,"PAGE UP"}, {0x4B,1,"LEFT"}, {0x4D,1,"RIGHT"}, {0x4F,1,"END"},
        {0x50,1,"DOWN"}, {0x51,1,"PAGE DOWN"}, {0x52,1,"INSERT"}, {0x53,1,"DELETE"},
        {0x5B,1,"LEFT WIN"}, {0x5C,1,"RIGHT WIN"}, {0x5D,1,"MENU"} };
    int i;
    for (i = 0; i < (int)(sizeof(t) / sizeof(t[0])); i++) if (t[i].sc == sc && t[i].ext == ext) return t[i].n;
    return 0;
}
static void key_label(int dik, char *out)
{
    char t[32]; LONG lp = ((dik & 0x7F) << 16) | ((dik & 0x80) ? (1 << 24) : 0); int i; const char *en;
    if (dik < 0) { scpy(out, "-"); return; }
    if (g_en && (en = key_en(dik & 0x7F, (dik & 0x80) != 0))) scpy(t, en);
    else if (!GetKeyNameTextA(lp, t, sizeof(t)) || !t[0]) wsprintfA(t, TR("TASTE %02X", "KEY %02X"), dik);
    for (i = 0; i < 11 && t[i]; i++) out[i] = t[i]; out[i] = 0;
}
static int vk_to_dik(int vk)
{
    int sc = (int)MapVirtualKeyA(vk, 0);
    if (!sc) return -1;
    if ((vk >= 0x21 && vk <= 0x28) || vk == 0x2D || vk == 0x2E || vk == 0x6F || vk == 0xA3 || vk == 0xA5 || vk == 0x5B || vk == 0x5C || vk == 0x90) sc |= 0x80;
    if (vk == 0x90) sc = 0x45;          /* Num */
    return sc;
}
static void km_save(KMAP *k)
{
    char key[24];
    wsprintfA(key, "%08X", k->sem); WritePrivateProfileStringA("Keys", key, 0, g_ini);   /* remove old key */
    wsprintfA(key, "%08X_%d", k->sem, k->app);
    if (k->map < 0) WritePrivateProfileStringA("Keys", key, 0, g_ini); else ini_set("Keys", key, k->map);
}
#define CAP_OPEN 1000   /* v0.46: g_capture value for "key to open trainer" */
static int g_kd;
static void vk_label(int vk, char *out)   /* name of a VK key for display */
{
    int dik = vk_to_dik(vk);
    if (dik > 0) key_label(dik, out); else wsprintfA(out, "VK %02X", vk);
}
static void km_capture_poll(void)
{
    static BYTE prev[256]; int vk;
    if (g_capture < 0) { for (vk = 0; vk < 256; vk++) prev[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0; return; }
    for (vk = 8; vk < 256; vk++) {
        int d = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (d && !prev[vk] && !(vk >= 0x10 && vk <= 0x12) && vk != cfg.key) {
            if (vk == 0x1B) { g_capture = -1; scpy(g_msg, TR("ABGEBROCHEN", "CANCELLED")); g_msgt = 120; }
            else if (g_capture == CAP_OPEN) { char nm[16];
                cfg.key = vk; ini_set("Trainer", "Key", vk); g_kd = 1;   /* g_kd: a new key does not close the menu immediately */
                vk_label(vk, nm); wsprintfA(g_msg, TR("TRAINER-TASTE: %s", "TRAINER KEY: %s"), nm); g_msgt = 180; g_capture = -1; }
            else { int dik = vk_to_dik(vk);
                if (dik > 0 && g_capture < g_nkm) { KMAP *k = &g_km[g_capture]; char nm[16]; int o, old = k->map >= 0 ? k->map : k->orig;
                    for (o = 0; o < g_nkm; o++) {            /* key already in use -> swap */
                        KMAP *b = &g_km[o]; int cur = b->map >= 0 ? b->map : b->orig;
                        if (o != g_capture && b->active && cur == dik) { b->map = old == b->orig ? -1 : old; km_save(b); }
                    }
                    k->map = dik == k->orig ? -1 : dik; km_save(k);
                    km_reapply(); key_label(dik, nm);
                    wsprintfA(g_msg, TR("BELEGT: %s", "ASSIGNED: %s"), nm); g_msgt = 180; }
                g_capture = -1; }
            if (g_msgt > 1000) g_msgt = 0;
            g_capblock = 20;
        }
        prev[vk] = (BYTE)d;
    }
}

/* ======================================================================= */
/* Widgets                                                                   */
/* ======================================================================= */
static int g_save;
static int hit(int x, int y, int w, int h) { return g_mousemode && g_ux >= x && g_ux < x + w && g_uy >= y && g_uy < y + h; }
static int button(int x, int y, int w, int h, const char *t, int enabled)
{
    int over = enabled && hit(x, y, w, h);
    rect((float)x, (float)y, (float)w, (float)h, !enabled ? 0x80303030 : over ? 0xE0806030 : 0xC0403020);
    text(x + (w - slen(t) * 6 * g_s) / 2, y + (h - 7 * g_s) / 2, t, enabled ? 0xFFFFE0A0 : 0xFF707070);
    return over && g_click;
}
/* ON/OFF switch on the right of the row; clicking anywhere on the row toggles */
static int toggle(int x, int y, int w, const char *label, int on)
{
    int s = g_s, sw = 22 * s, sh = 9 * s, sx = x + w - sw, rowh = 11 * s;
    int over = hit(x, y - s, w, rowh);
    text(x, y + s, label, over ? 0xFFFFFFFF : 0xFFD0D0D0);
    rect((float)sx, (float)y, (float)sw, (float)sh, on ? 0xFF2E8B3A : 0xFF505050);
    rect((float)(on ? sx + sw - sh + s : sx + s), (float)(y + s), (float)(sh - 2 * s), (float)(sh - 2 * s), 0xFFF0F0F0);
    return over && g_click ? !on : on;
}
static int slider(int id, int tx, int ty, int tw, int n, int cur)
{
    int i, kx, s = g_s;
    rect((float)tx, (float)ty, (float)tw, (float)(2 * s), 0xFF808080);
    for (i = 0; i < n; i++) rect((float)(tx + tw * i / (n - 1) - s / 2), (float)(ty - 2 * s), (float)s, (float)(6 * s), 0xFFA0A0A0);
    if (g_mousemode) {
        if (g_btn && !g_drag && g_ux >= tx - 6 * s && g_ux <= tx + tw + 6 * s && g_uy >= ty - 8 * s && g_uy <= ty + 10 * s) g_drag = id;
        if (g_drag == id) {
            int st = ((g_ux - tx) * (n - 1) + tw / 2) / tw;
            if (st < 0) st = 0; if (st > n - 1) st = n - 1;
            if (st != cur) { cur = st; g_save |= id; }
        }
    }
    kx = tx + tw * cur / (n - 1);
    rect((float)(kx - 3 * s), (float)(ty - 4 * s), (float)(6 * s), (float)(10 * s), g_drag == id ? 0xFFFFD060 : 0xFFE0A040);
    return cur;
}
static void fmt_num(char *b, int v)   /* 12345 -> "12.345" */
{
    char t[16]; int n, i, j = 0, neg = v < 0;
    if (neg) v = -v;
    wsprintfA(t, "%d", v); n = slen(t);
    if (neg) b[j++] = '-';
    for (i = 0; i < n; i++) { b[j++] = t[i]; if ((n - i - 1) % 3 == 0 && i < n - 1) b[j++] = '.'; }
    b[j] = 0;
}

typedef struct { const char *name; int lvl; } SPELL;
#include "spells.h"
static int g_req_xp, g_req_cp, g_req_st[4], g_req_save, g_req_load, g_req_town, g_req_en;
static int g_areasel, g_req_areatp;   /* v0.51: area teleport (index+1) */
/* Spell book S+0x20 (+0x24 count, +0x30 list), slots S+0x0C (+0x10, +0x1C); spell +0x64 = force index,
   names [app+0x58]+0x14 (String*: {char*, len}), count +0x08 */
static const char *force_name(int idx)
{
    BYTE *fm, *arr, *str;
    if (!g_app || !rd(g_app + 0x58, 4) || !(fm = (BYTE *)P32(g_app, 0x58)) || !rd(fm + 0x14, 4)) return 0;
    if (idx < 0 || idx >= (int)P32(fm, 8) || !(arr = (BYTE *)P32(fm, 0x14)) || !rd(arr + idx * 4, 4)) return 0;
    if (!(str = (BYTE *)P32(arr, idx * 4)) || !rd(str, 8) || !P32(str, 0) || !rd((void *)P32(str, 0), 1)) return 0;
    return (const char *)P32(str, 0);
}
static int spell_list(int which, BYTE ***lst)   /* 0 = book, 1 = slots */
{
    BYTE *sp; int n;
    if (!g_U) return 0;
    sp = g_U + 0xD34;
    n = (int)P32(sp, which ? 0x10 : 0x24);
    if (n <= 0 || n > 256 || !rd((void *)P32(sp, which ? 0x1C : 0x30), n * 4)) return 0;
    *lst = (BYTE **)P32(sp, which ? 0x1C : 0x30);
    return n;
}
static int spell_is(BYTE *o, const char *name) { const char *f; return o && rd(o, 0x6C) && (f = force_name((int)P32(o, 0x64))) && !lstrcmpiA(f, name); }
static void spell_count(const char *name, int *book, int *slot)
{
    BYTE **l; int n, i;
    *book = *slot = 0;
    n = spell_list(0, &l); for (i = 0; i < n; i++) if (spell_is(l[i], name)) (*book)++;
    n = spell_list(1, &l); for (i = 0; i < n; i++) if (spell_is(l[i], name)) (*slot)++;
}
static int spell_remove(const char *name)   /* 1 = removed, 0 = not in book */
{
    BYTE **l; int n, i, j;
    n = spell_list(0, &l);
    for (i = n - 1; i >= 0; i--) if (spell_is(l[i], name)) break;
    if (i < 0) return 0;
    { float c = ((float (__thiscall *)(void*))0x430750)(l[i]); PF(g_U + 0xD34, 0x34) -= c; }   /* like 0x432A20, only subtracted */
    for (j = i; j < n - 1; j++) l[j] = l[j + 1];
    P32(g_U + 0xD34, 0x24) = n - 1;                    /* object stays alive (no free -> no crash from stale pointers) */
    if (rd(g_U + 0xF90, 4) && P32(g_U, 0xF90) && (int)P32(g_E, 0x120) == 1)
        ((void (__thiscall *)(void*, void*))0x429EF0)((void *)P32(g_U, 0xF90), g_U);   /* rebuild the game UI */
    return 1;
}
/* ---- Reserve frames: draw loop 0x4F1062..0x4F11E7 draws a frame per UI entry ([ui+0x38E8]),
   empty for entries of active slots. 0x4F11DE "mov eax,[esi+0x38E8]" -> call res_stub: limit = book + used slots ---- */
static int __cdecl res_limit(BYTE *ui)
{
    static int lastn = -1, lastl = -1, nlog;
    BYTE **l; int n = (int)P32(ui, 0x38E8), lim, book, act = 0, i;
    if (!cfg.resfix || !g_U) return n;
    book = spell_list(0, &l);
    { int k = spell_list(1, &l); for (i = 0; i < k; i++) if (l[i]) act++; }
    lim = book + act;
    if ((n != lastn || lim != lastl) && nlog < 30) {
        char b[96]; int r = 0; BYTE **it = (BYTE **)P32(ui, 0x38F4);
        if (n > 0 && n < 512 && rd(it, n * 4)) for (i = 0; i < n; i++) if (it[i] && rd(it[i] + 0x11C, 4) && (int)P32(it[i], 0x11C) == -1) r++;
        wsprintfA(b, "Reserve: UI-Eintraege %d (Reserve %d), Buch %d, Plaetze belegt %d -> Rahmen %d", n, r, book, act, lim < n ? lim : n);
        dlogw(b); lastn = n; lastl = lim; nlog++;
    }
    return lim < n ? lim : n;
}
int (__cdecl *roar_reslim)(BYTE *) = res_limit;
__attribute__((naked)) static void res_stub(void)
{
    __asm__ volatile("pushl %ecx\n\tpushl %edx\n\tpushl %esi\n\tcall *_roar_reslim\n\taddl $4, %esp\n\tpopl %edx\n\tpopl %ecx\n\tret");
}
static void patch_reserve(void)
{
    static const BYTE orig[6] = { 0x8B, 0x86, 0xE8, 0x38, 0x00, 0x00 };
    BYTE *p = (BYTE *)0x4F11DE; DWORD op; int i;
    for (i = 0; i < 6; i++) if (p[i] != orig[i]) { logw("Reserve-Hook: Bytes passen nicht"); return; }
    VirtualProtect(p, 6, 0x40, &op);
    p[0] = 0xE8; *(int *)(p + 1) = (int)((BYTE *)res_stub - (p + 5)); p[5] = 0x90;
    VirtualProtect(p, 6, op, &op);
    logw("Reserve-Hook 0x4F11DE aktiv");
}
/* ---- v0.66: spell rapidfire. At the end of the cast animation (U state machine) the player side deselects the spell:
   0x4271B3 "mov ecx,ebp; call 0x41F3E0" (DeselectToWeapon), then resets C+0x50/0x54 and the HUD (0x4271BA-0x4271DA).
   -> jmp rapid_stub: for the player unit (ebp == roar_rapid_u) skip all of it (continue at 0x4271E1), else run the original ---- */
__attribute__((naked)) static void rapid_stub(void)
{
    __asm__ volatile("cmpl _roar_rapid_u, %ebp\n\tje 1f\n\tmovl %ebp, %ecx\n\tmovl $0x41f3e0, %eax\n\tcall *%eax\n\tpushl $0x4271ba\n\tret\n"
                     "1:\n\tpushl $0x4271e1\n\tret");
}
static void patch_rapid(void)
{
    static const BYTE orig[7] = { 0x8B, 0xCD, 0xE8, 0x26, 0x82, 0xFF, 0xFF };
    BYTE *p = (BYTE *)0x4271B3; DWORD op; int i;
    for (i = 0; i < 7; i++) if (p[i] != orig[i]) { logw("Rapidfire-Hook: Bytes passen nicht"); return; }
    VirtualProtect(p, 7, 0x40, &op);
    p[0] = 0xE9; *(int *)(p + 1) = (int)((BYTE *)rapid_stub - (p + 5)); p[5] = 0x90; p[6] = 0x90;
    VirtualProtect(p, 7, op, &op);
    logw("Rapidfire-Hook 0x4271B3 aktiv");
}
/* ---- v0.63: climb speed cap. 0x41785B / 0x41791D "fmul dword [esi+0xC84]" (cap = F4C*0.277*C84 for |U+0xF1C|, all flying units)
   -> call climb_stub + nop: original multiply, then x roar_climb_f when esi is the player unit ---- */
__attribute__((naked)) static void climb_stub(void)
{
    __asm__ volatile("fmuls 0xc84(%esi)\n\tcmpl _roar_climb_u, %esi\n\tjne 1f\n\tfmuls _roar_climb_f\n1:\n\tret");
}
static void patch_climb(void)
{
    static const BYTE orig[6] = { 0xD8, 0x8E, 0x84, 0x0C, 0x00, 0x00 };
    static BYTE *const at[2] = { (BYTE *)0x41785B, (BYTE *)0x41791D };
    DWORD op; int i, k;
    for (k = 0; k < 2; k++) for (i = 0; i < 6; i++) if (at[k][i] != orig[i]) { logw("Steig-Hook: Bytes passen nicht"); return; }
    for (k = 0; k < 2; k++) {
        BYTE *p = at[k];
        VirtualProtect(p, 6, 0x40, &op);
        p[0] = 0xE8; *(int *)(p + 1) = (int)((BYTE *)climb_stub - (p + 5)); p[5] = 0x90;
        VirtualProtect(p, 6, op, &op);
    }
    logw("Steig-Hook 0x41785B/0x41791D aktiv");
}
static int g_sptab = -1, g_sppage; static int g_req_spell_tab = -1, g_req_spell_idx, g_req_spell_del;
static void spell_menu(int x0, int py, int w, int ph)
{
    char l[80]; int s = g_s, pad = 0, lh = 10 * s, y, t, i, rows, n, pages, bw = 7 * 6 * s;
    const SPELL *L;
    if (g_sptab < 0) { int c = g_U ? (int)P32(g_U, 0xE18) : 0; g_sptab = c == 2 ? 0 : c == 1 ? 1 : c == 3 ? 2 : 0; }
    y = py;
    for (t = 0; t < NSPTAB; t++) {   /* tabs */
        static const char *const abl[2][NSPTAB] = { { "ROT", "BLAU", "SCHWARZ", "GEGNER", "SONST." }, { "RED", "BLUE", "BLACK", "ENEMY", "OTHER" } };
        const char *const *ab = abl[g_en];
        int tw = (w - 2 * pad - 4 * 2 * s) / NSPTAB, tx = x0 + pad + t * (tw + 2 * s);
        int over = hit(tx, y, tw, lh);
        rect((float)tx, (float)y, (float)tw, (float)lh, t == g_sptab ? 0xE0905020 : over ? 0xC0604020 : 0xA0302010);
        text(tx + (tw - slen(ab[t]) * 6 * s) / 2, y + (lh - 7 * s) / 2, ab[t], 0xFFFFE0A0);
        if (over && g_click) { g_sptab = t; g_sppage = 0; }
    }
    y += lh + 3 * s;
    L = sp_tabs[g_sptab].list; n = sp_tabs[g_sptab].n;
    { static const char *const sp_en[NSPTAB] = { "RED DRAGON", "BLUE DRAGON", "BLACK DRAGON", "ENEMIES ONLY", "OTHER / UNUSED" };
      wsprintfA(l, "%s (%d)", g_en ? sp_en[g_sptab] : sp_tabs[g_sptab].name, n); } text(x0 + pad, y, l, 0xFFFFFFFF); y += lh;
    rows = (ph - (y - py) - 4 * lh - 3 * pad) / (lh + 2 * s); if (rows < 3) rows = 3;
    pages = (n + rows - 1) / rows; if (g_sppage >= pages) g_sppage = pages - 1; if (g_sppage < 0) g_sppage = 0;
    for (i = g_sppage * rows; i < n && i < (g_sppage + 1) * rows; i++) {
        char nm[24]; int k, nb = 0, ns = 0, given;
        if (g_U) spell_count(L[i].name, &nb, &ns);
        given = nb + ns;
        for (k = 0; k < 19 && L[i].name[k]; k++) nm[k] = L[i].name[k]; nm[k] = 0;
        if (L[i].lvl >= 0) wsprintfA(l, "%s", nm); else wsprintfA(l, "%s", nm);
        text(x0 + pad, y + 2 * s, l, given ? 0xFF80FF80 : 0xFFD0D0D0);
        if (L[i].lvl >= 0) { wsprintfA(l, TR("ST %d", "LV %d"), L[i].lvl); text(x0 + w - pad - bw - 13 * 6 * s, y + 2 * s, l, 0xFF909090); }
        if (given) { wsprintfA(l, "X%d", given); text(x0 + w - pad - bw - 6 * 6 * s, y + 2 * s, l, 0xFF80FF80); }
        if (button(x0 + w - pad - bw, y, 3 * 6 * s, lh, "+", g_U != 0)) { g_req_spell_tab = g_sptab; g_req_spell_idx = i; g_req_spell_del = 0; }
        if (button(x0 + w - pad - bw + 4 * 6 * s, y, 3 * 6 * s, lh, "-", given > 0)) { g_req_spell_tab = g_sptab; g_req_spell_idx = i; g_req_spell_del = 1; }
        y += lh + 2 * s;
    }
    y = py + ph - pad - lh;
    if (button(x0 + pad, y, 4 * 6 * s, lh, "<", g_sppage > 0)) g_sppage--;
    wsprintfA(l, TR("SEITE %d/%d", "PAGE %d/%d"), g_sppage + 1, pages); text(x0 + (w - slen(l) * 6 * s) / 2, y + 2 * s, l, 0xFFC0C0C0);
    if (button(x0 + w - pad - 4 * 6 * s, y, 4 * 6 * s, lh, ">", g_sppage < pages - 1)) g_sppage++;
    { int nn = toggle(x0 + pad, y - lh - 3 * s, w, TR("RESERVE: KEINE UEBERZAEHLIGEN RAHMEN", "RESERVE: NO EXTRA FRAMES"), cfg.resfix); if (nn != cfg.resfix) { cfg.resfix = nn; ini_set("Spells", "ReserveFrames", nn); } }
    if (g_sptab >= 3) text(x0 + pad, y - 2 * lh - 4 * s, TR("EXPERIMENTELL - KANN FEHLEN ODER ABSTUERZEN", "EXPERIMENTAL - MAY BE MISSING OR CRASH"), 0xFFFF9050);
}

static int g_kmpage;
static void key_menu(int x0, int py, int w, int ph)
{
    char l[80], kn[16]; int s = g_s, pad = 0, lh = 10 * s, y, i, rows, n = 0, pages, shown;
    int idx[MAXKM];
    y = py;
    {   /* v0.46: key to open the trainer */
        int bw1 = 7 * 6 * s, bw2 = 3 * 6 * s + 4 * s, bx2 = x0 + w - pad - bw2, bx1 = bx2 - 2 * s - bw1;
        text(x0 + pad, y + 2 * s, TR("TRAINER OEFFNEN", "OPEN TRAINER"), cfg.key != 0x21 ? 0xFF80FF80 : 0xFFFFE0A0);
        if (g_capture == CAP_OPEN) scpy(kn, "???"); else vk_label(cfg.key, kn);
        text(bx1 - 12 * 6 * s, y + 2 * s, kn, g_capture == CAP_OPEN ? 0xFFFFD060 : 0xFFFFFFFF);
        if (button(bx1, y, bw1, lh, TR("AENDERN", "CHANGE"), g_capture < 0)) { g_capture = CAP_OPEN; scpy(g_msg, TR("TASTE DRUECKEN (ESC = ABBRUCH)", "PRESS KEY (ESC = CANCEL)")); g_msgt = 100000; }
        if (button(bx2, y, bw2, lh, TR("STD", "DEF"), cfg.key != 0x21 && g_capture < 0)) { cfg.key = 0x21; ini_set("Trainer", "Key", 0x21); scpy(g_msg, TR("TRAINER-TASTE: BILD AUF", "TRAINER KEY: PAGE UP")); g_msgt = 180; }
        y += lh + 3 * s;
        rect((float)(x0 + pad), (float)y, (float)(w - 2 * pad), (float)s, 0x60FFB060);
        y += 5 * s;
    }
    for (i = 0; i < g_nkm; i++) {
        if (g_km[i].active) idx[n++] = i;
    }
    if (!g_nkm) { text(x0 + pad, y, TR("NOCH KEINE TASTENBELEGUNG ERKANNT", "NO KEY BINDINGS DETECTED YET"), 0xFF909090); y += lh; text(x0 + pad, y, TR("(SPIEL MIT ROAR.DLL V7 NEU STARTEN)", "(RESTART GAME WITH ROAR.DLL)"), 0xFF909090); }
    rows = (ph - (y - py) - 5 * lh - 3 * pad - 10 * s) / (lh + 2 * s); if (rows < 3) rows = 3;
    pages = n ? (n + rows - 1) / rows : 1; if (g_kmpage >= pages) g_kmpage = pages - 1; if (g_kmpage < 0) g_kmpage = 0;
    for (shown = g_kmpage * rows; shown < n && shown < (g_kmpage + 1) * rows; shown++) {
        KMAP *k = &g_km[idx[shown]]; int cur = k->map >= 0 ? k->map : k->orig, bw1 = 7 * 6 * s, bw2 = 3 * 6 * s + 4 * s;
        int bx2 = x0 + w - pad - bw2, bx1 = bx2 - 2 * s - bw1, nm;
        char t[20], dn[40]; km_disp(k->name, dn); for (nm = 0; nm < 17 && dn[nm]; nm++) t[nm] = dn[nm]; t[nm] = 0;
        text(x0 + pad, y + 2 * s, t, k->map >= 0 ? 0xFF80FF80 : 0xFFD0D0D0);
        if (g_capture == idx[shown]) scpy(kn, "???"); else key_label(cur, kn);
        text(bx1 - 12 * 6 * s, y + 2 * s, kn, g_capture == idx[shown] ? 0xFFFFD060 : 0xFFFFFFFF);
        if (button(bx1, y, bw1, lh, TR("AENDERN", "CHANGE"), g_capture < 0)) { g_capture = idx[shown]; scpy(g_msg, TR("TASTE DRUECKEN (ESC = ABBRUCH)", "PRESS KEY (ESC = CANCEL)")); g_msgt = 100000; }
        if (button(bx2, y, bw2, lh, TR("STD", "DEF"), k->map >= 0 && g_capture < 0)) {
            k->map = -1; km_save(k); km_reapply();
            scpy(g_msg, TR("STANDARD WIEDERHERGESTELLT", "DEFAULT RESTORED")); g_msgt = 180; }
        y += lh + 2 * s;
    }
    y = py + ph - pad - lh;
    if (g_capture >= 0) text(x0 + pad, y - 3 * lh - 7 * s, TR("NEUE TASTE DRUECKEN - ESC = ABBRUCH", "PRESS NEW KEY - ESC = CANCEL"), 0xFFFFD060);
    else text(x0 + pad, y - 3 * lh - 7 * s, TR("GRUEN = UMBELEGT, BELEGTE TASTE WIRD GETAUSCHT", "GREEN = REMAPPED, USED KEY GETS SWAPPED"), 0xFF909090);
    if (button(x0 + pad, y - 2 * lh - 6 * s, w - 2 * pad, lh, TR("STEUERUNG REPARIEREN (SPIEL-STANDARD)", "REPAIR CONTROLS (GAME DEFAULT)"), g_capture < 0 && g_kbdev && g_diaf)) {
        if (rd(g_diaf, 0x14)) { ((PFN_v)VT(g_kbdev)[8])(g_kbdev); g_direpair = 1; hk_SetActionMap(g_kbdev, g_diaf, g_amuser, 0); ((PFN_v)VT(g_kbdev)[7])(g_kbdev);
            scpy(g_msg, g_direpair ? TR("REPARATUR FEHLGESCHLAGEN (LOG)", "REPAIR FAILED (LOG)") : TR("STEUERUNG REPARIERT", "CONTROLS REPAIRED")); g_msgt = 240; } }
    if (button(x0 + pad, y - lh - 3 * s, w - 2 * pad, lh, TR("ALLE ZURUECKSETZEN", "RESET ALL"), g_capture < 0)) {
        int i2; for (i2 = 0; i2 < g_nkm; i2++) if (g_km[i2].map >= 0) { g_km[i2].map = -1; km_save(&g_km[i2]); }
        km_reapply(); scpy(g_msg, TR("ALLE TASTEN ZURUECKGESETZT", "ALL KEYS RESET")); g_msgt = 180; }
    if (button(x0 + pad, y, 4 * 6 * s, lh, "<", g_kmpage > 0)) g_kmpage--;
    wsprintfA(l, TR("SEITE %d/%d", "PAGE %d/%d"), g_kmpage + 1, pages); text(x0 + (w - slen(l) * 6 * s) / 2, y + 2 * s, l, 0xFFC0C0C0);
    if (button(x0 + w - pad - 4 * 6 * s, y, 4 * 6 * s, lh, ">", g_kmpage < pages - 1)) g_kmpage++;
}

/* section heading with separator line */
static void sect(int x, int *y, int w, const char *t)
{
    int s = g_s;
    text(x, *y, t, 0xFFFFB060);
    rect((float)(x + (slen(t) + 1) * 6 * s), (float)(*y + 3 * s), (float)(w - (slen(t) + 1) * 6 * s), (float)s, 0x60FFB060);
    *y += 10 * s + 2 * s;
}
static void tab_player(int x, int y, int w, int ingame)
{
    char l[80], a[24], b[24]; int s = g_s, lh = 10 * s, tx = x + 3 * s, tw = w - 6 * s, n;
    sect(x, &y, w, "STATUS");
    if (!ingame) { text(x, y, TR("KEIN SPIELER AKTIV", "NO PLAYER ACTIVE"), 0xFF909090); y += 4 * lh; }
    else {
        int lvl = (int)P32(g_U, 0xE44), xp = (int)PF(g_U, 0xE40), next = lvl * lvl * 500;
        fmt_num(a, xp); fmt_num(b, next);
        wsprintfA(l, TR("STUFE %d   XP %s / %s", "LEVEL %d   XP %s / %s"), lvl, a, b); text(x, y, l, 0xFFFFFFFF); y += lh;
        if (g_H) { wsprintfA(l, "HP %d/%d", (int)PF(g_H, 8), (int)PF(g_H, 0xC)); text(x, y, l, 0xFFC0C0C0); }
        y += lh;
        wsprintfA(l, TR("AUSDAUER %d/%d   SATT %d/%d", "STAMINA %d/%d   FED %d/%d"), (int)PF(g_U, 0xE5C), (int)PF(g_U, 0xE38), (int)PF(g_U, 0xE60), (int)PF(g_U, 0xE3C));
        text(x, y, l, 0xFFC0C0C0); y += lh;
        { BYTE *wp = g_U + 0xCF8;
          wsprintfA(l, TR("RESERVE %d/%d   LADUNG %d/%d", "RESERVE %d/%d   CHARGE %d/%d"), (int)PF(wp, 0x2C), (int)PF(wp, 0x34), (int)PF(wp, 0x30), (int)PF(wp, 0x38));
          text(x, y, l, 0xFFC0C0C0); }
        y += lh;
    }
    y += 4 * s;
    sect(x, &y, w, TR("SCHUTZ UND AUSDAUER", "PROTECTION AND STAMINA"));
#define TOG(lbl, var, key) n = toggle(x, y, w, lbl, cfg.var); if (n != cfg.var) { cfg.var = n; ini_set("Cheats", key, n); } y += lh + 3 * s;
    TOG(TR("GODMODE (HP UNENDLICH)", "GOD MODE (INFINITE HP)"), god, "Godmode")
    TOG(TR("MAX. AUSDAUER", "MAX. STAMINA"), stamina, "MaxStamina")
    TOG(TR("NIEMALS HUNGRIG", "NEVER HUNGRY"), nohunger, "NeverHungry")
    TOG(TR("HOEHE UNBEGRENZT", "NO ALTITUDE LIMIT"), nohlim, "NoHeightLimit")
#undef TOG
    wsprintfA(l, TR("FLUGGESCHWINDIGKEIT: x%d.%d", "FLIGHT SPEED: x%d.%d"), fly_f[cfg.fly] / 10, fly_f[cfg.fly] % 10); text(x, y, l, cfg.fly ? 0xFFFFFFFF : 0xFFA0A0A0);
    cfg.fly = slider(524288, x + w * 11 / 20, y + 3 * s, w - w * 11 / 20 - 6 * s, NFL, cfg.fly); y += lh + 4 * s;
    wsprintfA(l, TR("STEIGTEMPO: x%d.%d", "CLIMB SPEED: x%d.%d"), climb_f[cfg.climb] / 10, climb_f[cfg.climb] % 10); text(x, y, l, cfg.climb ? 0xFFFFFFFF : 0xFFA0A0A0);
    cfg.climb = slider(4194304, x + w * 11 / 20, y + 3 * s, w - w * 11 / 20 - 6 * s, NCL, cfg.climb); y += lh + 4 * s;
    y += 4 * s;
    sect(x, &y, w, TR("ERFAHRUNG", "EXPERIENCE"));
    fmt_num(a, xp_steps[cfg.xpstep]);
    wsprintfA(l, TR("MENGE: %s XP", "AMOUNT: %s XP"), a); text(x, y, l, 0xFFFFFFFF); y += lh;
    cfg.xpstep = slider(1, tx, y + 3 * s, tw, NXP, cfg.xpstep); y += lh + 2 * s;
    wsprintfA(l, "+ %s XP", a);
    if (button(x, y, w, lh + 2 * s, l, ingame)) g_req_xp = xp_steps[cfg.xpstep];
    y += lh + 6 * s;
    if (ingame) wsprintfA(l, TR("SKILLPUNKTE: %d   MENGE: %d", "SKILL POINTS: %d   AMOUNT: %d"), G_GETCP(g_P), cp_steps[cfg.cpstep]); else wsprintfA(l, TR("SKILLPUNKTE: -   MENGE: %d", "SKILL POINTS: -   AMOUNT: %d"), cp_steps[cfg.cpstep]);
    text(x, y, l, 0xFFFFFFFF); y += lh;
    cfg.cpstep = slider(2, tx, y + 3 * s, tw, NCP, cfg.cpstep); y += lh + 2 * s;
    wsprintfA(l, TR("+ %d PUNKTE", "+ %d POINTS"), cp_steps[cfg.cpstep]);
    if (button(x, y, w, lh + 2 * s, l, ingame)) g_req_cp = cp_steps[cfg.cpstep];
    y += lh + 8 * s;
    sect(x, &y, w, TR("KRISTALLE", "CRYSTALS"));
    { static const char *const nml[2][3] = { { "ROT", "GRUEN", "BLAU" }, { "RED", "GREEN", "BLUE" } };
      static const char *const bluel[2][4] = { { "BONUS", "QUELLE", "FEUERKRAFT", "REGENERATION" }, { "BONUS", "SOURCE", "FIRE POWER", "REGENERATION" } };
      const char *const *nm = nml[g_en], *const *blue = bluel[g_en];
      static const DWORD col[3] = { 0xFFFF5050, 0xFF50E050, 0xFF60A0FF };
      int k;
      for (k = 0; k < 3; k++) {
          int have = ingame ? (int)P32(g_U, 0xC1C + 8 * k) : 0, need = ingame ? (int)P32(g_U, 0xC20 + 8 * k) : 0;
          int bw1 = 5 * 6 * s, bw2 = 6 * 6 * s, bx2 = x + w - bw2, bx1 = bx2 - 2 * s - bw1, dc = ingame ? (int)P32(g_U, 0xE18) : 0;
          const char *what = k == 0 ? "MAX. HP +10" : k == 1 ? TR("ZAUBERPLATZ", "SPELL SLOT") : blue[dc >= 1 && dc <= 3 ? dc : 0];
          if (ingame) wsprintfA(l, "%s %d/%d %s", nm[k], have, need, what); else wsprintfA(l, "%s %s", nm[k], what);
          text(x, y + 2 * s, l, col[k]);
          if (button(bx1, y, bw1, lh, "+1", ingame)) g_req_st[k + 1] = 1;
          if (button(bx2, y, bw2, lh, TR("VOLL", "FULL"), ingame)) g_req_st[k + 1] = need > have ? need - have : 1;
          y += lh + 3 * s;
      }
      if (ingame && (int)P32(g_U, 0xF74) >= 12) text(x, y, TR("(ZAUBERPLAETZE SCHON MAXIMAL 12)", "(SPELL SLOTS ALREADY AT MAXIMUM 12)"), 0xFF909090); }
}
/* v45: auto target settings (upper part of tab TARGET) */
static int aim_settings(int x, int y, int w)
{
    char l[96]; int s = g_s, lh = 10 * s;
    sect(x, &y, w, TR("AUTO-ZIEL (TASTE AUTO/NAECHSTES ZIEL)", "AUTO TARGET (KEY AUTO/NEXT TARGET)"));
    { int bw = 4 * 6 * s, sx = x + w * 11 / 20, sw = w - (sx - x) - 6 * s;
      if (button(x, y, bw, lh, "<", 1)) { cfg.aimmode = (cfg.aimmode + NAMODE - 1) % NAMODE; ini_set("AutoTarget", "Mode", cfg.aimmode); }
      text(x + (w - slen(aim_modes[cfg.aimmode]) * 6 * s) / 2, y + 2 * s, aim_modes[cfg.aimmode], 0xFFFFFFFF);
      if (button(x + w - bw, y, bw, lh, ">", 1)) { cfg.aimmode = (cfg.aimmode + 1) % NAMODE; ini_set("AutoTarget", "Mode", cfg.aimmode); }
      y += lh + 5 * s;
#define AROW(lbl, id, var, n, val, unit) \
      if (!cfg.var) wsprintfA(l, TR("%s: SPIEL", "%s: GAME"), lbl); else wsprintfA(l, "%s: %d%s", lbl, val, unit); \
      text(x, y, l, cfg.var ? 0xFFFFFFFF : 0xFFA0A0A0); cfg.var = slider(id, sx, y + 3 * s, sw, n, cfg.var); y += lh + 3 * s;
      AROW(TR("REICHWEITE", "RANGE"), 256, aimrng, NAR, aim_rng[cfg.aimrng], "")
      AROW(TR("NAHRADIUS", "NEAR RADIUS"), 512, aimnear, NANR, aim_near[cfg.aimnear], "")
      AROW(TR("BLICKWINKEL", "VIEW ANGLE"), 1024, aimang, NAA, aim_ang[cfg.aimang], TR(" GRAD", " DEG"))
      if (!cfg.aimmin) scpy(l, TR("MINDESTABSTAND: AUS", "MIN. DISTANCE: OFF")); else wsprintfA(l, TR("MINDESTABSTAND: %d", "MIN. DISTANCE: %d"), aim_min[cfg.aimmin]);
      text(x, y, l, cfg.aimmin ? 0xFFFFFFFF : 0xFFA0A0A0); cfg.aimmin = slider(2048, sx, y + 3 * s, sw, NAM, cfg.aimmin); y += lh + 3 * s;
#undef AROW
      if (g_U) { wsprintfA(l, TR("AKTUELL: WEITE %d  NAH %d  WINKEL %d", "CURRENT: RANGE %d  NEAR %d  ANGLE %d"), (int)PF(g_U, 0xE28), (int)PF(g_U, 0xE2C), (int)PF(g_U, 0xE30)); text(x, y, l, 0xFF909090); } }
    return y + lh + 7 * s;
}
/* ---- Buff display: effect list of the unit [U+0xCEC] (managed by 0x42FA60 every frame):
   +0xC count, +0x18 array of 0x18 bytes each: +0 GoalQuality ID (1..25), +4 remaining time (s, counts down), +8 value ---- */
/* GoalQuality ID -> display name (typical spell according to force data) */
static const char *const buf_name_l[2][33] = { { "GIFT / SAEURE", "SICHT", "GEHOER", "BLIND", "EINGEFROREN", "VERLANGSAMT",
    "SCHUTZHAUT", "RESISTENZ", "UNSICHTBAR", "UNSICHTBAR (FEUER)", "ANGRIFFSTEMPO", "FURCHT", "BEKEHRUNG", "EILE",
    "REGENERATION", "BANNEN", "IMMUN (KATASTROPHEN)", "ZIELEN", "MAGEN", "MANAFLUSS", "AUSDAUER", "FEUERKRAFT",
    "FEUERQUELLE", "RUESTUNG", "RESISTENZ", "SPIEGEL", "SUPERSPIEGEL", "MONSTER AUFSPUEREN", "LAIRS AUFSPUEREN",
    "MISSION AUFSPUEREN", "BLINK", "BLINK (ERWEITERT)", "HIMMELSSCHUTZ" },
  { "POISON / ACID", "SIGHT", "HEARING", "BLIND", "FROZEN", "SLOWED", "SKIN SHIELD", "RESISTANCE", "INVISIBLE",
    "INVISIBLE (FIRE)", "ATTACK SPEED", "FEAR", "CONVERT", "HASTE", "REGENERATION", "DISPEL", "IMMUNE (DISASTERS)", "AIM",
    "STOMACH", "MANA INFLOW", "STAMINA", "FIRE POWER", "FIRE SOURCE", "ARMOR", "RESISTANCE", "MIRROR", "SUPER MIRROR",
    "DETECT MONSTERS", "DETECT LAIRS", "DETECT MISSION", "BLINK", "BLINK (EXTENDED)", "HEAVEN DEFENSE" } };
#define buf_name buf_name_l[g_en]
static struct { int id, occ, seen; float mx, last; } g_bt[32]; static int g_nbt; static BYTE *g_btU;
static int buff_list(BYTE **arr)
{
    BYTE *m; int n;
    if (!g_U || !rd(g_U + 0xCEC, 4) || !(m = (BYTE *)P32(g_U, 0xCEC)) || !rd(m, 0x1C)) return 0;
    n = (int)P32(m, 0xC); *arr = (BYTE *)P32(m, 0x18);
    if (n <= 0 || n > 64 || !rd(*arr, n * 0x18)) return 0;
    return n;
}
static int buff_ok(BYTE *e) { int id = (int)P32(e, 0); float t = PF(e, 4); return id >= 0 && id <= 32 && t > 0 && t < 1e8f; }
/* measure the time unit: decrease of remaining time per real second (1 = seconds, ~1000 = milliseconds) */
static float g_brate = 1; static float g_bsum; static DWORD g_bms, g_btick;
static int g_blog;
static void buff_diag(BYTE *a, int n)   /* log when the effect list changes (max. 40 lines) */
{
    static int ln = -1, lid[8]; char b[300]; int i, ch = n != ln;
    for (i = 0; i < n && i < 8; i++) if ((int)P32(a + i * 0x18, 0) != lid[i]) ch = 1;
    if (!ch || g_blog >= 40) return;
    ln = n; g_blog++;
    wsprintfA(b, "Effekte n=%d (Einheit/s %d):", n, (int)g_brate);
    for (i = 0; i < n && i < 8; i++) { BYTE *e = a + i * 0x18; char t[40]; lid[i] = (int)P32(e, 0);
        wsprintfA(t, " [id %d t %d w %d]", lid[i], (int)PF(e, 4), (int)(PF(e, 8) * 100)); scat(b, t); }
    dlogw(b);
}
static int buff_active(void)
{
    BYTE *a; int n = buff_list(&a), i;
    static BYTE *lastm; BYTE *m = g_U && rd(g_U + 0xCEC, 4) ? (BYTE *)P32(g_U, 0xCEC) : 0;
    if (m != lastm && g_blog < 40) { char b[64]; lastm = m; g_blog++; wsprintfA(b, "Effektliste U+0xCEC = %08X", (DWORD)m); dlogw(b); }
    buff_diag(a, n);
    for (i = 0; i < n; i++) if (buff_ok(a + i * 0x18)) return 1;
    g_nbt = 0;
    return 0;
}
static void buff_hud(void)
{
    BYTE *a; int n = buff_list(&a), i, j, k, rows = 0, s = g_s, lh = 10 * s, pad = 3 * s, rh = lh + 4 * s, w, h, x, y, mg = 8 * s;
    int idx[32], slot[32]; char l[24];
    if (g_btU != g_U) { g_nbt = 0; g_btU = g_U; }
    { DWORD now = GetTickCount(), dms = now - g_btick; float d = 0; int c = 0;   /* estimate the time unit from the decrease */
      for (j = 0; j < g_nbt; j++) for (i = 0; i < n; i++) { BYTE *e = a + i * 0x18;
          if (buff_ok(e) && (int)P32(e, 0) == g_bt[j].id && g_bt[j].occ == 0 && PF(e, 4) < g_bt[j].last) { d += g_bt[j].last - PF(e, 4); c++; break; } }
      if (c && g_btick && dms < 500) { g_bsum += d / c; g_bms += dms;
          if (g_bms >= 1000) { float r = g_bsum * 1000.0f / g_bms; if (r > 0.05f) g_brate = r > 200 ? 1000 : r > 20 ? 100 : 1; g_bsum = 0; g_bms = 0; } }
      g_btick = now; }
    for (j = 0; j < g_nbt; j++) g_bt[j].seen = 0;
    for (i = 0; i < n && rows < 32; i++) {
        BYTE *e = a + i * 0x18; int id, occ = 0; float t;
        if (!buff_ok(e)) continue;
        id = (int)P32(e, 0); t = PF(e, 4);
        for (k = 0; k < rows; k++) if ((int)P32(a + idx[k] * 0x18, 0) == id) occ++;
        for (j = 0; j < g_nbt; j++) if (g_bt[j].id == id && g_bt[j].occ == occ) break;
        if (j == g_nbt) { if (g_nbt >= 32) continue; g_nbt++; g_bt[j].id = id; g_bt[j].occ = occ; g_bt[j].mx = t; }
        else if (t > g_bt[j].last + 0.5f * g_brate || t > g_bt[j].mx) g_bt[j].mx = t;   /* newly cast / extended */
        g_bt[j].last = t; g_bt[j].seen = 1; slot[rows] = j; idx[rows++] = i;
    }
    if (rows) {
        /* v42: one line per effect; only merge known combinations of one spell (same remaining time) */
        static const struct { unsigned need, eat; const char *de, *en; } cmb[] = {
            { (1u << 21) | (1u << 10), (1u << 21) | (1u << 10), "RAGE (WUT)", "RAGE" },
            { (1u << 5) | (1u << 10), (1u << 5) | (1u << 10), "VERLANGSAMT", "SLOWED" },
            { 1u << 6, (1u << 6) | (1u << 7) | (1u << 23) | (1u << 24), "SCHUTZHAUT", "SKIN SHIELD" },
            { 1u << 13, (1u << 13) | (1u << 10), "EILE", "HASTE" },
            { 1u << 3, (1u << 3) | (1u << 1) | (1u << 2), "BLIND", "BLIND" } };
        int rk[64], nr = 0, cols, per, cw, k2, ss, avail; const char *rn[64]; unsigned used[32];
        for (k = 0; k < rows; k++) used[k] = 0;
        for (k = 0; k < rows && nr < 64; k++) {
            float t = PF(a + idx[k] * 0x18, 4); unsigned m = 0; int c;
            if (used[k]) continue;
            for (k2 = k; k2 < rows; k2++) { float d = PF(a + idx[k2] * 0x18, 4) - t; if (!used[k2] && d < 0.05f * g_brate && d > -0.05f * g_brate) m |= 1u << ((int)P32(a + idx[k2] * 0x18, 0) & 31); }
            for (c = 0; c < (int)(sizeof(cmb) / sizeof(cmb[0])); c++) if ((m & cmb[c].need) == cmb[c].need) break;
            if (c < (int)(sizeof(cmb) / sizeof(cmb[0]))) {          /* combination: consume all matching parts */
                for (k2 = k; k2 < rows; k2++) { float d = PF(a + idx[k2] * 0x18, 4) - t; int id2 = (int)P32(a + idx[k2] * 0x18, 0);
                    if (!used[k2] && d < 0.05f * g_brate && d > -0.05f * g_brate && (cmb[c].eat & (1u << (id2 & 31)))) used[k2] = 1; }
                rk[nr] = k; rn[nr++] = g_en ? cmb[c].en : cmb[c].de;
            } else {                                                   /* single effect; same ID + remaining time only once */
                int id = (int)P32(a + idx[k] * 0x18, 0);
                for (k2 = k; k2 < rows; k2++) { float d = PF(a + idx[k2] * 0x18, 4) - t;
                    if (!used[k2] && (int)P32(a + idx[k2] * 0x18, 0) == id && d < 0.05f * g_brate && d > -0.05f * g_brate) used[k2] = 1; }
                rk[nr] = k; rn[nr++] = id >= 0 && id <= 32 ? buf_name[id] : "?";
            }
        }
        /* size: with many lines use columns (max. 3) and a smaller scale until it fits */
        ss = s; avail = g_uh * 3 / 4;
        for (;;) {
            lh = 10 * ss; pad = 3 * ss; rh = lh + 4 * ss; per = (avail - 2 * pad) / rh; if (per < 1) per = 1;
            cols = (nr + per - 1) / per;
            if (cols <= 3 || ss <= 1) break;
            ss--;
        }
        if (cols > 3) cols = 3;
        per = (nr + cols - 1) / cols;
        { int os = g_s; g_s = ss; s = ss;
          cw = 24 * 6 * s + 2 * pad; w = cols * cw; h = per * rh + 2 * pad - 2 * s;
          x = cfg.bufpos % 2 == 0 ? g_uw - w - mg : mg;
          y = cfg.bufpos < 2 ? g_uh / 8 : cfg.bufpos < 4 ? (g_uh - h) / 2 : g_uh - h - g_uh / 8;
          rect((float)x, (float)y, (float)w, (float)h, 0x90000000);
          for (j = 0; j < nr; j++) {
              int k = rk[j]; float t = PF(a + idx[k] * 0x18, 4), mx = g_bt[slot[k]].mx;
              int sec = (int)(t / g_brate + 0.99f), xx = x + (j / per) * cw, yy = y + pad + (j % per) * rh, bw = cw - 2 * pad; char nm[20];
              { int q = 0; while (q < 17 && rn[j][q]) { nm[q] = rn[j][q]; q++; } nm[q] = 0; }
              if (sec >= 60) wsprintfA(l, "%d:%02d", sec / 60, sec % 60); else wsprintfA(l, "%d S", sec);
              text(xx + pad, yy, nm, 0xFFFFE0A0);
              text(xx + cw - pad - slen(l) * 6 * s, yy, l, sec <= 10 ? 0xFFFF7050 : 0xFFFFFFFF);
              rect((float)(xx + pad), (float)(yy + 8 * s), (float)bw, (float)(2 * s), 0x50FFFFFF);
              rect((float)(xx + pad), (float)(yy + 8 * s), bw * (mx > 0 ? (t < mx ? t / mx : 1) : 1), (float)(2 * s), sec <= 10 ? 0xFFFF7050 : 0xFF60C0FF);
          }
          g_s = os; }
    }
    for (i = j = 0; i < g_nbt; i++) if (g_bt[i].seen) g_bt[j++] = g_bt[i];   /* forget expired ones */
    g_nbt = j;
}

/* ==== Buffs + combat (v29) ====================================================================
   Apply spell: entity damage 0x43C7E0 (virtual, slot 0x34), thiscall(E_target, E_attacker, 0, damage, float *pos,
   force, 0, 0, 0, 1, 0) ret 0x28 -> for units calls U::0x4221F0 (damage after armour + effects of the spell).
   Damage x / one-hit: call 0x43CA9D (U::0x4221F0) -> hk_udmg (return value = final damage).
   Remove effects: 0x42F870(M=[U+0xCEC], id) restores old values. E -> U = [E+0xC4]. Target = [PC+0x5C]. */
static const int buf_mul[] = { 1, 2, 3, 5, 10 };
#define NBM 5
static const int dmg_mul[] = { 1, 2, 3, 5, 10, 25 };
#define NDM 6
static const int k_rad[] = { 50, 100, 200, 400, 800 };
#define NKR 5
static const int rng_mul[] = { 10, 15, 20, 30, 50, 75, 100, 200, 500, 1000 };   /* tenths; v0.64 up to x100 */
#define NRM 10                       /* keep in sync with LDK(rngm/splm) in load_cfg */
static const char *const self_buffs[] = { "Aim", "Rage", "Infuriate", "Mirror", "Super Mirror", "EarthSkin", "Fire Shield",
    "DeathSkin", "AddBlackSkin", "Force of Regeneration", "Spirits of wind", "Hast", "Invisibility", "ExtendedInvisibility",
    "AdvancedInvisibility", "InvisibilityHunter", "Immune to Disaster", "HeavenDefense", "DetectMonsters", "DetectLairs", "DetectMission" };
#define NSB ((int)(sizeof(self_buffs) / sizeof(self_buffs[0])))
static int g_req_cast = -1, g_req_dispel, g_req_reveal, g_req_tgt, g_req_area, g_req_marker;   /* tgt/area: 1 kill, 2 freeze, 3 convert (tgt v0.69/70: 4 +1 level, 5 max, 6 -1, 7 copy) */
static int g_req_spawn, g_req_inv; static BYTE *g_copy_src;   /* v0.70: spawn request (also used by COPY TARGET); v0.73: invasion 1..3 */
/* Mission targets: living units whose type (0x446DF0([App+0x4C], E+0xB8)) has the flag MissionEntity (+0xC0)
   (UnitDescription "MissionEntity = 1", e.g. ZealotMaster). List via mission_scan() (game thread, 1x/s). */
static int g_mnum, g_mdm; static float g_mpos[32][2];   /* g_mdm: first n = DetectMission markers (priority) */
static char g_mnames[160]; static int g_mnl;
static const char *ent_name(BYTE *e);
static int marker_count(void) { return g_mnum; }
static int marker_nearest(float *ox, float *oy)   /* nearest target (>= 30 away), destination 15 in front of it */
{
    int i, best = -1; float bd = 1e30f, px, py;
    if (!g_mnum || !g_E) return 0;
    px = PF(g_E, 0x144); py = PF(g_E, 0x148);
    for (i = 0; i < (g_mdm ? g_mdm : g_mnum); i++) { float dx = g_mpos[i][0] - px, dy = g_mpos[i][1] - py, d = dx * dx + dy * dy; if (d >= 900 && d < bd) { bd = d; best = i; } }
    if (best < 0) return 0;
    { float tx = g_mpos[best][0], ty = g_mpos[best][1], dx = px - tx, dy = py - ty, g = bd / 2; int k;
      for (k = 0; k < 14; k++) g = (g + bd / g) / 2;                      /* square root without CRT */
      *ox = tx + dx / g * 15; *oy = ty + dy / g * 15; }
    return 1;
}
static int area_list(float rad, BYTE ***out);
static void area_free(void);
static int ent_ok(BYTE *e);
/* Mission targets global (v37): active script events (EnableEvent) of all running scripts.
   Script manager [App+0x6C]: +4 count, +0x10 array -> script: +8 count, +0x14 events (0x58 bytes):
   +0 type (2 PlayerAtPlace, 0xB EntityCaught, 0xD EntityDropped, 0xE EntityKilled, 0xF EntityAtPlace, 0x10 EntityNearTown),
   +0x10 area name (char*), +0x18/+0x1C pos, +0x24 entity ID (E+0xB4), +0x28 type index (E+0xB8, -1 = any), +0x2C/+0x30 destination.
   Entities: hash table [App+0x50]+4 (+0x10 buckets, +0x14 count; node +0 next, +4 entry {id, E}; E+8 & 8 = entity).
   Additionally units with MissionEntity (type +0xC0). */
static void m_add(float x, float y)
{
    int i;
    if (g_mnum >= 32) return;
    for (i = 0; i < g_mnum; i++) if (g_mpos[i][0] == x && g_mpos[i][1] == y) return;
    g_mpos[g_mnum][0] = x; g_mpos[g_mnum][1] = y; g_mnum++;
}
static int m_live(BYTE *e)   /* entity exists and (if it has HP) is alive */
{
    if (!e || e == g_E || !rd(e, 0x150)) return 0;
    if ((P32(e, 8) & 0x20) || ((BYTE (__thiscall *)(void*))0x43BD50)(e)) return 0;   /* 0x43BD50 = IsDead (HP <= 0), like IsEntitysByTypeAlive 0x48D830 */
    return 1;
}
static void m_addE(BYTE *e)
{
    int k = g_mnum;
    m_add(PF(e, 0x144), PF(e, 0x148));
    if (g_mnum > k && g_mnl < 140) g_mnl += wsprintfA(g_mnames + g_mnl, " %.20s", ent_name(e));
}
static int g_mty[32], g_nmty;   /* v44: searched type indices, one table pass per scan (m_types) */
static void m_target(int id, int type)
{
    int i;
    if (id > 0) { BYTE *e = ((BYTE *(__thiscall *)(void*, int))0x442090)((void *)P32(g_app, 0x50), id);
        if (m_live(e)) m_addE(e);
        return; }
    if (type < 0) return;
    for (i = 0; i < g_nmty; i++) if (g_mty[i] == type) return;
    if (g_nmty < 32) g_mty[g_nmty++] = type;
}
static int m_tyin(int t) { int i; for (i = 0; i < g_nmty; i++) if (g_mty[i] == t) return 1; return 0; }
static void m_types(void)
{
    BYTE *h, **bk; int nb, b, guard = 0;
    if (!g_nmty) return;
    h = (BYTE *)P32(g_app, 0x50) + 4;
    if (!rd(h, 0x18) || (nb = (int)P32(h, 0x14)) <= 0 || nb > 65536 || !(bk = (BYTE **)P32(h, 0x10)) || !rd(bk, nb * 4)) return;
    for (b = 0; b < nb && g_mnum < 32; b++) {
        BYTE *nd = bk[b];
        while (nd && rd(nd, 8) && guard++ < 100000) {
            BYTE *it = (BYTE *)P32(nd, 4), *e;
            if (it && rd(it, 8) && (e = (BYTE *)P32(it, 4)) && rd(e, 0x150) && (P32(e, 8) & 8) && m_tyin((int)P32(e, 0xB8)) && m_live(e))
                m_addE(e);
            nd = (BYTE *)P32(nd, 0);
        }
    }
}
static void mission_scan(void)
{
    BYTE *sm, **sa, *w, *a; const char *area = 0; int ns, i, j; static int lastc = -1, lastsig = -1; int sig = 0;
    char lg[256]; int lp = 0;
    BYTE *ui, *ml, **ma; int nm;
    g_mnum = g_mdm = 0; g_mnl = 0; g_mnames[0] = 0; g_nmty = 0;
    if (!g_app || !rd(g_app, 0x70)) return;
    /* DetectMission markers: [[App+0x5C]+0x35E0] +0x68 count, +0x74 entities (type MissionEntity) */
    if ((ui = (BYTE *)P32(g_app, 0x5C)) && rd(ui + 0x35E0, 4) && (ml = (BYTE *)P32(ui, 0x35E0)) && rd(ml, 0x88)
        && (nm = (int)P32(ml, 0x68)) > 0 && nm < 1024 && (ma = (BYTE **)P32(ml, 0x74)) && rd(ma, nm * 4))
        for (i = 0; i < nm; i++) if (m_live(ma[i])) m_addE(ma[i]);
    g_mdm = g_mnum;
    if ((w = (BYTE *)P32(g_app, 0x1C)) && rd(w + 0x38, 4) && (a = (BYTE *)P32(w, 0x38)) && rd(a + 0xAC, 4)
        && (area = (const char *)P32(a, 0xAC)) && !rd(area, 1)) area = 0;
    lg[0] = 0;
    if ((sm = (BYTE *)P32(g_app, 0x6C)) && rd(sm, 0x14) && (ns = (int)P32(sm, 4)) > 0 && ns < 256 && (sa = (BYTE **)P32(sm, 0x10)) && rd(sa, ns * 4))
    for (i = 0; i < ns; i++) {
        BYTE *s = sa[i], **ev; int ne;
        if (!s || !rd(s, 0x18) || (ne = (int)P32(s, 8)) <= 0 || ne > 256 || !(ev = (BYTE **)P32(s, 0x14)) || !rd(ev, ne * 4)) continue;
        for (j = 0; j < ne; j++) {
            BYTE *e = ev[j]; int t; const char *ar;
            if (!e || !rd(e, 0x58)) continue;
            t = (int)P32(e, 0); sig = sig * 31 + t + (int)P32(e, 0x24) * 7 + (int)P32(e, 0x28);
            if (lp < 200) lp += wsprintfA(lg + lp, " [%d id %d typ %d]", t, (int)P32(e, 0x24), (int)P32(e, 0x28));
            switch (t) {
            case 2: case 0xF:   /* (player/entity) at place */
                ar = (const char *)P32(e, 0x10);
                if (!ar || !rd(ar, 1) || !ar[0] || !area || !lstrcmpiA(ar, area)) m_add(PF(e, 0x18), PF(e, 0x1C));
                if (t == 0xF) m_target((int)P32(e, 0x24), -1);
                break;
            case 0xB: case 0xE: case 0x10: m_target((int)P32(e, 0x24), t == 0x10 ? -1 : (int)P32(e, 0x28)); break;
            case 0xD: m_target((int)P32(e, 0x24), (int)P32(e, 0x28)); m_target((int)P32(e, 0x2C), (int)P32(e, 0x30)); break;
            }
        }
    }
    m_types();
    area_free();
    if (g_mnum != lastc || sig != lastsig) { char b[600]; wsprintfA(b, "Missionsziele: %d (DetectMission %d), Gebiet '%s', Ereignisse:%s, Ziele:%s", g_mnum, g_mdm, area ? area : "?", lg, g_mnames); dlogw(b); lastc = g_mnum; lastsig = sig; }
}
static int force_idx(const char *name)
{
    BYTE *fm; int n, i; const char *f;
    if (!g_app || !rd(g_app + 0x58, 4) || !(fm = (BYTE *)P32(g_app, 0x58)) || !rd(fm + 8, 0x10)) return -1;
    n = (int)P32(fm, 8);
    for (i = 0; i < n && i < 2048; i++) if ((f = force_name(i)) && !lstrcmpiA(f, name)) return i;
    return -1;
}
typedef void (__thiscall *PFN_EDMG)(void*, void*, int, float, float*, int, int, int, int, int, int);
static int ent_ok(BYTE *e) { return e && rd(e, 0x150) && rd(e + 0xC8, 4); }
static float ent_hp(BYTE *e, float *mx) { BYTE *h = (BYTE *)P32(e, 0xC8); if (!h || !rd(h, 0x14)) { if (mx) *mx = 0; return 0; } if (mx) *mx = PF(h, 0xC); return PF(h, 8); }
/* apply a spell (force) to an entity or deal damage; att 0 = without attacker (self buff) */
static void ent_hit(BYTE *e, BYTE *att, float dmg, int force)
{
    if (!ent_ok(e)) return;
    ((PFN_EDMG)0x43C7E0)(e, att, 0, dmg, (float *)((att ? att : e) + 0x144), force, 0, 0, 0, 1, 0);
}
static BYTE *cur_target(void)
{
    BYTE *a, *b, *pc, *t;
    if (!g_app || !(a = (BYTE *)P32(g_app, 0x44)) || !rd(a + 0x28, 4) || !(b = (BYTE *)P32(a, 0x28)) || !rd(b + 0x88, 4)) return 0;
    if (!(pc = (BYTE *)P32(b, 0x88)) || !rd(pc + 0x5C, 4) || !(t = (BYTE *)P32(pc, 0x5C)) || !ent_ok(t) || t == g_E) return 0;
    return t;
}
/* v0.69: unit level (stars) U+0xE44 (int, 1 = no star), XP U+0xE40 (float), U = [E+0xC4].
   U::AddXP 0x41E700 (via E wrapper 0x43D000, thiscall float): while XP >= L*L*500 -> L+1; non-player units max. level 4,
   per level max HP += 0.5 * type MaxHP, full heal afterwards. XP on death = ExperienceCost * level (0x446309). */
static int ent_level(BYTE *e)
{
    BYTE *u;
    if (!rd(e + 0xC4, 4) || !(u = (BYTE *)P32(e, 0xC4)) || !rd(u + 0xE40, 0xC)) return 0;
    return (int)P32(u, 0xE44);
}
static int ent_lvlup(BYTE *e, int tomax)   /* new level, 0 = already max, -1 = no unit */
{
    BYTE *u; int L, T; float need;
    if (!(L = ent_level(e)) || L < 1 || L > 100) return -1;
    u = (BYTE *)P32(e, 0xC4);
    if (L >= 4 && (int)P32(e, 0x120) != 1) return 0;
    T = tomax ? 4 : L + 1;
    need = (float)((T - 1) * (T - 1) * 500) - PF(u, 0xE40) + 1.0f;
    if (need > 0) ((void (__thiscall *)(void*, float))0x43D000)(e, need);
    return (int)P32(u, 0xE44);
}
/* v0.70: level down = undo one AddXP level step (0x41E7AB-0x41E853): level-1, U+0xE48 -= 25,
   HP object max (+0xC) / regen (+0x10) -= 0.5 * type MaxHP / SpeedRestoreHP (TypeInfo 0x43BD30(E), [TI+0x20]),
   XP = threshold of the new level, current HP capped via 0x446070. Returns new level, 0 = already 1, -1 = no unit. */
static int ent_lvldown(BYTE *e)
{
    BYTE *u, *h, *ti, *tv; int L; float c;
    if (!(L = ent_level(e)) || L < 1 || L > 100) return -1;
    if (L == 1) return 0;
    u = (BYTE *)P32(e, 0xC4);
    P32(u, 0xE44) = (DWORD)(L - 1);
    if ((int)P32(u, 0xE48) >= 25) P32(u, 0xE48) -= 25;
    PF(u, 0xE40) = (float)((L - 2) * (L - 2) * 500);
    if ((int)P32(e, 0x120) != 1 && rd(e + 0xC8, 4) && (h = (BYTE *)P32(e, 0xC8)) && rd(h, 0x14)
        && (ti = ((BYTE *(__thiscall *)(void*))0x43BD30)(e)) && rd(ti + 0x20, 4) && (tv = (BYTE *)P32(ti, 0x20)) && rd(tv, 0xC)) {
        float m = PF(h, 0xC) - PF(tv, 0) * 0.5f, r = PF(h, 0x10) - PF(tv, 4) * 0.5f;
        if (m >= 1.0f) PF(h, 0xC) = m;
        if (r >= 0.0f) PF(h, 0x10) = r;
        if ((c = PF(h, 8)) > PF(h, 0xC)) ((void (__thiscall *)(void*, float))0x446070)(h, PF(h, 0xC));
    }
    return L - 1;
}
/* v0.70: bring a (fresh) unit to the XP of another one (copy) or to a level (spawn); AddXP raises the level */
static void ent_xpto(BYTE *e, float xp)
{
    BYTE *u; float d;
    if (!ent_level(e)) return;
    u = (BYTE *)P32(e, 0xC4); d = xp - PF(u, 0xE40);
    if (d > 0) ((void (__thiscall *)(void*, float))0x43D000)(e, d);
}
static const char *ent_name(BYTE *e)
{
    BYTE *db, *r; int idx; const char *s;
    if (!rd(e + 0xB8, 4) || (idx = (int)P32(e, 0xB8)) < 0 || !g_app || !(db = (BYTE *)P32(g_app, 0x4C)) || !rd(db, 4) || idx >= (int)P32(db, 0)) return "?";
    r = ((BYTE *(__thiscall *)(void*, int))0x446DF0)(db, idx);
    if (r && rd(r, 4) && (s = (const char *)P32(r, 0)) && rd(s, 2) && s[0] >= 'A' && s[0] <= 'z') return s;
    if (r && rd(r, 2) && r[0] >= 'A' && r[0] <= 'z') return (const char *)r;
    return "?";
}
/* Enemies in radius (v40): entity hash table [App+0x50]+4 (search 0x406EC0 only returns dead ones).
   Units (E+0xC4) alive, not own side, not civilian (2), within the radius around the player. */
static BYTE *g_al[256];
static void area_free(void) { }
static int area_list(float rad, BYTE ***out)
{
    BYTE *h, **bk; int nb, b, n = 0, guard = 0, side; float px, py, r2 = rad * rad;
    *out = g_al;
    if (!g_app || !g_E || !rd(g_app + 0x50, 4) || !(h = (BYTE *)P32(g_app, 0x50))) return 0;
    h += 4; side = (int)P32(g_E, 0x120); px = PF(g_E, 0x144); py = PF(g_E, 0x148);
    if (!rd(h, 0x18) || (nb = (int)P32(h, 0x14)) <= 0 || nb > 65536 || !(bk = (BYTE **)P32(h, 0x10)) || !rd(bk, nb * 4)) return 0;
    for (b = 0; b < nb && n < 256; b++) {
        BYTE *nd = bk[b];
        while (nd && rd(nd, 8) && guard++ < 100000 && n < 256) {
            BYTE *it = (BYTE *)P32(nd, 4), *e; float dx, dy; int s;
            if (it && rd(it, 8) && (e = (BYTE *)P32(it, 4)) && rd(e, 0x150) && (P32(e, 8) & 8) && !(P32(e, 8) & 0x20) && e != g_E
                && P32(e, 0xC4) && P32(e, 0xC8) && (s = (int)P32(e, 0x120)) != side && s != 2 && !((BYTE (__thiscall *)(void*))0x43BD50)(e)) {
                dx = PF(e, 0x144) - px; dy = PF(e, 0x148) - py;
                if (dx * dx + dy * dy <= r2) g_al[n++] = e;
            }
            nd = (BYTE *)P32(nd, 0);
        }
    }
    return n;
}
static void ent_action(BYTE *e, int what)
{
    static int fz = -2, cv = -2;
    if (fz == -2) { fz = force_idx("Freeze"); cv = force_idx("AdvancedConvert"); }
    if (what == 1) ent_hit(e, g_E, 1e7f, -1);
    else if (what == 2 && fz >= 0) ent_hit(e, g_E, 0, fz);
    else if (what == 3 && cv >= 0) {   /* convert the game's way; lift the limit "max HP <= spell value" (0x422A34) only during the call */
        BYTE *h = (BYTE *)P32(e, 0xC8); float mx = 0;
        if (h && rd(h, 0x10)) { mx = PF(h, 0xC); PF(h, 0xC) = 0; }
        ent_hit(e, g_E, 0, cv);
        if (h && rd(h, 0x10)) PF(h, 0xC) = mx;
    }
    { char b[96]; wsprintfA(b, "Kampf: Aktion %d auf %s", what, ent_name(e)); dlogw(b); }
}

/* ---- damage hook ---- */
typedef float (__thiscall *PFN_UDMG)(void*, int, float, int, int, void*, int, int);
static float __fastcall hk_udmg(BYTE *u, void *edx, int a1, float a2, int a3, int a4, void *att, int a6, int a7)
{
    float r = ((PFN_UDMG)0x4221F0)(u, a1, a2, a3, a4, att, a6, a7);
    if (att && att == (void *)g_E && u != g_U && r > 0) {
        if (cfg.onehit) r = 1e7f;
        else if (cfg.dmgm) r *= (float)dmg_mul[cfg.dmgm];
    }
    if (u && u == g_U && r > 0 && cfg.dpd != DIF1) r *= dif_f[cfg.dpd] / 100.0f;   /* v0.71: difficulty, damage to the player */
    return r;
}
/* ---- v0.71: XP reward. Death of a unit (0x446140): each living damage dealer gets its share via
   0x4463F8 "call 0x43D000" (ecx = E_dealer, float share) -> hk_killxp, x factor when the dealer is the player ---- */
static void __fastcall hk_killxp(BYTE *e, void *edx, float x)
{
    if (e && e == g_E && cfg.dxp != DIF1) x *= dif_f[cfg.dxp] / 100.0f;
    ((void (__thiscall *)(void*, float))0x43D000)(e, x);
}
static void patch_killxp(void)
{
    BYTE *p = (BYTE *)0x4463F8; DWORD op;
    if (p[0] != 0xE8 || *(int *)(p + 1) != 0x43D000 - 0x4463FD) { logw("XP-Hook: Bytes passen nicht"); return; }
    VirtualProtect(p, 5, 0x40, &op); *(int *)(p + 1) = (int)((BYTE *)hk_killxp - (p + 5)); VirtualProtect(p, 5, op, &op);
    logw("XP-Hook 0x4463F8 aktiv");
}
static void patch_dmg(void)
{
    BYTE *p = (BYTE *)0x43CA9D; DWORD op;
    if (p[0] != 0xE8 || *(int *)(p + 1) != 0x4221F0 - 0x43CAA2) { logw("Schaden-Hook: Bytes passen nicht"); return; }
    VirtualProtect(p, 5, 0x40, &op); *(int *)(p + 1) = (int)((BYTE *)hk_udmg - (p + 5)); VirtualProtect(p, 5, op, &op);
    logw("Schaden-Hook 0x43CA9D aktiv");
}
/* ---- v0.51: player kills. HP object damage 0x446140 (VTable 0x61D2BC slot +0x18 = 0x61D2D4) remembers the attacker;
   death finalisation call 0x446737 -> 0x440BC0(E_victim) runs exactly once per death (HP+0x19). Attacker chain E+0x98 up to the dragon. ---- */
static BYTE *g_att;
typedef int (__thiscall *PFN_HPD)(void*, void*, float, float);
static int __fastcall hk_hpdmg(void *hp, void *edx, BYTE *att, float d, float x)
{
    BYTE *o = g_att; int r; g_att = att; r = ((PFN_HPD)0x446140)(hp, att, d, x); g_att = o; return r;
}
static void __fastcall hk_die(BYTE *e, void *edx)
{
    BYTE *a = g_att; int i;
    for (i = 0; i < 16 && a && rd(a + 0x98, 4) && P32(a, 0x98); i++) a = (BYTE *)P32(a, 0x98);
    if (a && g_E && a == g_E && e && e != g_E && rd(e + 0x120, 4) && P32(e, 0x120) != 1 && rd(e + 0xC4, 4) && P32(e, 0xC4)) g_st_kills++;
    ((void (__thiscall *)(void*))0x440BC0)(e);
}
static void patch_kills(void)
{
    DWORD *vs = (DWORD *)0x61D2D4; BYTE *p = (BYTE *)0x446737; DWORD op;
    if (*vs != 0x446140 || p[0] != 0xE8 || *(int *)(p + 1) != 0x440BC0 - 0x44673C) { logw("Kill-Zaehler: Bytes passen nicht"); return; }
    VirtualProtect(vs, 4, 0x04, &op); *vs = (DWORD)hk_hpdmg; VirtualProtect(vs, 4, op, &op);
    VirtualProtect(p, 5, 0x40, &op); *(int *)(p + 1) = (int)((BYTE *)hk_die - (p + 5)); VirtualProtect(p, 5, op, &op);
    logw("Kill-Zaehler aktiv (VTable 0x61D2D4, call 0x446737)");
}

/* ---- buff logic per frame (game thread) ---- */
static int buff_is_debuff(BYTE *a, int n, int i)
{
    int id = (int)P32(a + i * 0x18, 0), j; float t = PF(a + i * 0x18, 4);
    if (id == 0 || id == 3 || id == 4 || id == 5 || id == 11 || id == 12) return 1;
    if (id == 10) { for (j = 0; j < n; j++) { BYTE *e = a + j * 0x18; float d = PF(e, 4) - t;
            if (j != i && (int)P32(e, 0) == 21 && d < 0.1f && d > -0.1f) return 0; } return 1; }   /* Rage has 10+21 */
    return 0;
}
static void remove_debuffs(void)
{
    BYTE *a, *m; int n = buff_list(&a), i, k, ids[16], nid = 0;
    if (!n || !(m = (BYTE *)P32(g_U, 0xCEC))) return;
    for (i = 0; i < n && nid < 16; i++) if (buff_ok(a + i * 0x18) && buff_is_debuff(a, n, i)) {
        int id = (int)P32(a + i * 0x18, 0); for (k = 0; k < nid && ids[k] != id; k++) {} if (k == nid) ids[nid++] = id; }
    for (k = 0; k < nid; k++) ((void (__thiscall *)(void*, int))0x42F870)(m, ids[k]);
}
static void buff_logic(void)
{
    static struct { int id, occ; float fz, last; BYTE *u; } tr[32]; static int ntr; static DWORD trev;
    BYTE *a; int n, i, j, k, seen[32];
    if (!g_U) { ntr = 0; return; }
    if (cfg.debimm) remove_debuffs();
    n = buff_list(&a);
    for (j = 0; j < ntr; j++) seen[j] = 0;
    for (i = 0; i < n; i++) {
        BYTE *e = a + i * 0x18; int id, occ = 0; float t;
        if (!buff_ok(e) || buff_is_debuff(a, n, i)) continue;
        id = (int)P32(e, 0); t = PF(e, 4);
        for (k = 0; k < i; k++) if ((int)P32(a + k * 0x18, 0) == id) occ++;
        for (j = 0; j < ntr; j++) if (tr[j].id == id && tr[j].occ == occ && tr[j].u == g_U) break;
        if (j == ntr || t > tr[j].last + 0.5f) {                       /* newly cast */
            if (cfg.bmult > 0) { t *= (float)buf_mul[cfg.bmult]; PF(e, 4) = t; }
            if (j == ntr) { if (ntr >= 32) continue; ntr++; tr[j].id = id; tr[j].occ = occ; tr[j].u = g_U; }
            tr[j].fz = t;
        }
        if (cfg.bfreeze && t < tr[j].fz) { t = tr[j].fz; PF(e, 4) = t; }
        tr[j].last = t; seen[j] = 1;
    }
    for (i = j = 0; i < ntr; i++) if (seen[i]) { tr[j] = tr[i]; j++; }
    ntr = j;
    if (cfg.reveal && GetTickCount() - trev > 2000) {             /* detect buffs always on: recast missing effect */
        static const int rid[3] = { 27, 28, 29 }; static const char *const rnm[3] = { "DetectMonsters", "DetectLairs", "DetectMission" };
        trev = GetTickCount();
        for (k = 0; k < 3; k++) { int have = 0; for (i = 0; i < n; i++) if ((int)P32(a + i * 0x18, 0) == rid[k] && PF(a + i * 0x18, 4) > 1) have = 1;
            if (!have) { int f = force_idx(rnm[k]); if (f >= 0) ent_hit(g_E, 0, 0, f); } }
    }
}
static void apply_range(void)   /* spell objects (0x6C) carry a copy of the force values from +0x10 (= force+8): +0x28 range, +0x3C area radius */
{
    static BYTE *sp[512]; static float sd[512], sr[512]; static int nsav, lastr, lasts, nlog; static DWORD tick;
    BYTE **l; int i, k, w, n;
    if (GetTickCount() - tick < 1000 && lastr == cfg.rngm && lasts == cfg.splm) return;
    tick = GetTickCount();
    if (lastr != cfg.rngm || lasts != cfg.splm || (!cfg.rngm && !cfg.splm)) {   /* reset everything first */
        for (i = 0; i < nsav; i++) if (rd(sp[i], 0x6C)) { PF(sp[i], 0x28) = sd[i]; PF(sp[i], 0x3C) = sr[i]; }
        nsav = 0; lastr = cfg.rngm; lasts = cfg.splm;
    }
    if ((!cfg.rngm && !cfg.splm) || !g_U) return;
    for (w = 0; w < 2; w++) {
        n = spell_list(w, &l);
        for (i = 0; i < n; i++) {
            BYTE *o = l[i];
            if (!o || !rd(o, 0x6C)) continue;
            for (k = 0; k < nsav && sp[k] != o; k++);
            if (k < nsav || nsav >= 512) continue;
            sp[nsav] = o; sd[nsav] = PF(o, 0x28); sr[nsav] = PF(o, 0x3C); nsav++;
            PF(o, 0x28) = sd[nsav - 1] * rng_mul[cfg.rngm] / 10.0f;
            PF(o, 0x3C) = sr[nsav - 1] * rng_mul[cfg.splm] / 10.0f;
            if (nlog < 12) { char b[96]; const char *f = force_name((int)P32(o, 0x64)); nlog++;
                wsprintfA(b, "Reichweite: %s weite %d -> %d, radius %d -> %d", f ? f : "?", (int)sd[nsav - 1], (int)PF(o, 0x28), (int)sr[nsav - 1], (int)PF(o, 0x3C)); dlogw(b); }
        }
    }
}
static void combat_requests(void)   /* from do_requests */
{
    if (!find_player() || !g_E) { g_req_cast = -1; g_req_dispel = g_req_reveal = g_req_tgt = g_req_area = 0; return; }
    buff_logic();
    apply_range();
    { static DWORD mt; if (GetTickCount() - mt > 2000) { mt = GetTickCount(); mission_scan(); } }
    if (g_req_cast >= 0) {
        int f = force_idx(self_buffs[g_req_cast]);
        if (f >= 0) { ent_hit(g_E, 0, 0, f); wsprintfA(g_msg, TR("%s GEWIRKT", "%s CAST"), self_buffs[g_req_cast]); }
        else wsprintfA(g_msg, TR("%s NICHT GEFUNDEN", "%s NOT FOUND"), self_buffs[g_req_cast]);
        g_msgt = 180; g_req_cast = -1;
    }
    if (g_req_marker) { float tx, ty; g_req_marker = 0;
        mission_scan();
        if (marker_nearest(&tx, &ty)) { G_TELEPORT(g_U, tx, ty); scpy(g_msg, TR("ZUM MISSIONSZIEL TELEPORTIERT", "TELEPORTED TO TARGET")); }
        else scpy(g_msg, TR("KEIN MISSIONSZIEL GEFUNDEN", "NO MISSION TARGET FOUND"));
        g_msgt = 180; }
    if (g_req_dispel) { remove_debuffs(); scpy(g_msg, TR("DEBUFFS ENTFERNT", "DEBUFFS REMOVED")); g_msgt = 180; g_req_dispel = 0; }
    if (g_req_reveal) { static const char *const rnm[3] = { "DetectMission", "DetectLairs", "DetectMonsters" }; int k;
        for (k = 0; k < 3; k++) { int f = force_idx(rnm[k]); if (f >= 0) ent_hit(g_E, 0, 0, f); }
        scpy(g_msg, TR("DETECT-BUFFS GEWIRKT", "DETECTION BUFFS CAST")); g_msgt = 180; g_req_reveal = 0; }
    if (g_req_tgt) { BYTE *t = cur_target();
        if (t && g_req_tgt == 6) {                  /* v0.70: level down */
            int r = ent_lvldown(t);
            if (r > 0) wsprintfA(g_msg, TR("ZIEL JETZT STUFE %d", "TARGET NOW LEVEL %d"), r);
            else scpy(g_msg, r < 0 ? TR("ZIEL HAT KEINE STUFE", "TARGET HAS NO LEVEL") : TR("ZIEL SCHON STUFE 1", "TARGET ALREADY AT LEVEL 1"));
        }
        else if (t && g_req_tgt == 7) { g_copy_src = t; g_req_spawn = spn_n[cfg.spn]; }   /* v0.70: copy -> spawn code */
        else if (t && g_req_tgt >= 4) {                  /* v0.69: level up (4 = +1, 5 = max) */
            int r = ent_lvlup(t, g_req_tgt == 5);
            if (r > 0) wsprintfA(g_msg, TR("ZIEL JETZT STUFE %d", "TARGET NOW LEVEL %d"), r);
            else scpy(g_msg, r < 0 ? TR("ZIEL HAT KEINE STUFE", "TARGET HAS NO LEVEL") : TR("ZIEL SCHON MAX. STUFE", "TARGET ALREADY AT MAX LEVEL"));
        }
        else if (t) { ent_action(t, g_req_tgt); scpy(g_msg, g_req_tgt == 1 ? TR("ZIEL GETOETET", "TARGET KILLED") : g_req_tgt == 2 ? TR("ZIEL EINGEFROREN", "TARGET FROZEN") : TR("ZIEL BEKEHRT", "TARGET CONVERTED")); }
        else scpy(g_msg, TR("KEIN ZIEL (AUTO-ZIEL-TASTE)", "NO TARGET (AUTO TARGET KEY)"));
        g_msgt = 180; g_req_tgt = 0; }
    if (g_req_area) { BYTE **l; int n = area_list((float)k_rad[cfg.krad], &l), i, c = 0;
        BYTE *cp[256]; int nc = 0;
        for (i = 0; i < n && nc < 256; i++) if (ent_ok(l[i]) && l[i] != g_E && (int)P32(l[i], 0x120) != 2) cp[nc++] = l[i];   /* without civilians */
        for (i = 0; i < nc; i++) { ent_action(cp[i], g_req_area); c++; }
        area_free();
        wsprintfA(g_msg, g_req_area == 1 ? TR("%d GEGNER GETOETET", "%d ENEMIES KILLED") : TR("%d GEGNER EINGEFROREN", "%d ENEMIES FROZEN"), c);
        g_msgt = 180; g_req_area = 0; }
}

/* ---- tab COMBAT ---- */
/* v45: tab COMBAT = firepower/charge/speed + damage (previously CHEATS or COMBAT) */
static void tab_fight(int x, int y, int w)
{
    char l[80]; int s = g_s, lh = 10 * s, n, sx = x + w * 11 / 20, sw = w - (sx - x) - 6 * s;
    sect(x, &y, w, TR("FEUERKRAFT UND TEMPO", "FIRE POWER AND SPEED"));
#define TOG(lbl, var, key) n = toggle(x, y, w, lbl, cfg.var); if (n != cfg.var) { cfg.var = n; ini_set("Cheats", key, n); } y += lh + 3 * s;
    TOG(TR("UNENDL. FEUERKRAFT", "INFINITE FIRE POWER"), infres, "InfiniteFirepower")
    TOG(TR("IMMER VOLLE LADUNG", "ALWAYS FULL CHARGE"), fullcharge, "FullCharge")
    TOG(TR("ZAUBER SOFORT GELADEN", "SPELLS CHARGE INSTANTLY"), instspell, "InstantSpells")
    TOG(TR("ZAUBER-RAPIDFIRE (BLEIBT GEWAEHLT)", "SPELL RAPIDFIRE (STAYS SELECTED)"), rapid, "SpellRapidfire")
    TOG(TR("  + DAUERFEUER (TASTE HALTEN)", "  + AUTO FIRE (HOLD KEY)"), rhold, "RapidfireHold")
#undef TOG
    y += 4 * s;
    wsprintfA(l, TR("ZAUBER-/ANGRIFFSTEMPO x%d.%d (RAGE)", "SPELL/ATTACK SPEED x%d.%d (RAGE)"), atk_f[cfg.atkf] / 10, atk_f[cfg.atkf] % 10); text(x, y, l, 0xFFFFFFFF); y += lh;
    cfg.atkf = slider(16, x + 3 * s, y + 3 * s, w - 6 * s, NAF, cfg.atkf); y += lh + 7 * s;
    sect(x, &y, w, TR("SCHADEN", "DAMAGE"));
    n = toggle(x, y, w, TR("ONE-HIT-KILL (EIGENE ANGRIFFE)", "ONE HIT KILL (OWN ATTACKS)"), cfg.onehit); if (n != cfg.onehit) { cfg.onehit = n; ini_set("Combat", "OneHit", n); } y += lh + 3 * s;
    wsprintfA(l, TR("SCHADEN: x%d", "DAMAGE: x%d"), dmg_mul[cfg.dmgm]); text(x, y, l, cfg.dmgm ? 0xFFFFFFFF : 0xFFA0A0A0);
    cfg.dmgm = slider(16384, sx, y + 3 * s, sw, NDM, cfg.dmgm); y += lh + 4 * s;
    if (rng_mul[cfg.rngm] % 10) wsprintfA(l, TR("ZAUBER-REICHWEITE: x%d.%d", "SPELL RANGE: x%d.%d"), rng_mul[cfg.rngm] / 10, rng_mul[cfg.rngm] % 10);
    else wsprintfA(l, TR("ZAUBER-REICHWEITE: x%d", "SPELL RANGE: x%d"), rng_mul[cfg.rngm] / 10); text(x, y, l, cfg.rngm ? 0xFFFFFFFF : 0xFFA0A0A0);
    cfg.rngm = slider(32768, sx, y + 3 * s, sw, NRM, cfg.rngm); y += lh + 4 * s;
    if (rng_mul[cfg.splm] % 10) wsprintfA(l, TR("FLAECHENRADIUS: x%d.%d", "SPLASH RADIUS: x%d.%d"), rng_mul[cfg.splm] / 10, rng_mul[cfg.splm] % 10);
    else wsprintfA(l, TR("FLAECHENRADIUS: x%d", "SPLASH RADIUS: x%d"), rng_mul[cfg.splm] / 10); text(x, y, l, cfg.splm ? 0xFFFFFFFF : 0xFFA0A0A0);
    cfg.splm = slider(65536, sx, y + 3 * s, sw, NRM, cfg.splm);
}
/* v45: tab BUFFS = own buffs + buff display */
static void tab_buffs(int x, int y, int w, int ingame)
{
    char l[96]; int s = g_s, lh = 10 * s, n, bw = 4 * 6 * s, sx = x + w * 11 / 20, sw = w - (sx - x) - 6 * s;
    sect(x, &y, w, TR("EIGENE BUFFS", "OWN BUFFS"));
#define TOGC(lbl, var, key) n = toggle(x, y, w, lbl, cfg.var); if (n != cfg.var) { cfg.var = n; ini_set("Combat", key, n); } y += lh + 3 * s;
    TOGC(TR("EIGENE BUFFS EINFRIEREN", "FREEZE OWN BUFFS"), bfreeze, "FreezeBuffs")
    TOGC(TR("DEBUFF-IMMUNITAET", "DEBUFF IMMUNITY"), debimm, "DebuffImmune")
#undef TOGC
    wsprintfA(l, TR("BUFF-DAUER: x%d", "BUFF DURATION: x%d"), buf_mul[cfg.bmult]); text(x, y, l, cfg.bmult ? 0xFFFFFFFF : 0xFFA0A0A0);
    cfg.bmult = slider(8192, sx, y + 3 * s, sw, NBM, cfg.bmult); y += lh + 4 * s;
    if (button(x, y, w, lh, TR("DEBUFFS BANNEN", "DISPEL DEBUFFS"), ingame)) g_req_dispel = 1;
    y += lh + 4 * s;
    if (cfg.cbuf < 0 || cfg.cbuf >= NSB) cfg.cbuf = 0;
    if (button(x, y, bw, lh, "<", 1)) { cfg.cbuf = (cfg.cbuf + NSB - 1) % NSB; ini_set("Combat", "Buff", cfg.cbuf); }
    text(x + bw + 3 * s, y + 2 * s, self_buffs[cfg.cbuf], 0xFFFFE0A0);
    if (button(x + w - 2 * bw - 2 * s - 7 * 6 * s, y, bw, lh, ">", 1)) { cfg.cbuf = (cfg.cbuf + 1) % NSB; ini_set("Combat", "Buff", cfg.cbuf); }
    if (button(x + w - 7 * 6 * s - bw, y, 7 * 6 * s + bw, lh, TR("WIRKEN", "CAST"), ingame)) g_req_cast = cfg.cbuf;
    y += lh + 10 * s;
    sect(x, &y, w, TR("BUFF-ANZEIGE (RESTZEITEN IM SPIEL)", "BUFF DISPLAY (REMAINING TIMES)"));
    n = toggle(x, y, w, TR("RESTZEITEN IM SPIEL ANZEIGEN", "SHOW REMAINING TIMES IN GAME"), cfg.buff); if (n != cfg.buff) { cfg.buff = n; ini_set("Buffs", "Display", n); }
    y += lh + 3 * s;
    if (button(x, y, bw, lh, "<", 1)) { cfg.bufpos = (cfg.bufpos + NBP - 1) % NBP; ini_set("Buffs", "Position", cfg.bufpos); }
    wsprintfA(l, "POSITION: %s", buf_posn[cfg.bufpos]); text(x + (w - slen(l) * 6 * s) / 2, y + 2 * s, l, 0xFFFFFFFF);
    if (button(x + w - bw, y, bw, lh, ">", 1)) { cfg.bufpos = (cfg.bufpos + 1) % NBP; ini_set("Buffs", "Position", cfg.bufpos); }
    y += lh + 4 * s;
    wsprintfA(l, TR("GROESSE: %d%%", "SIZE: %d%%"), buf_pct[cfg.bufsz]); text(x, y, l, 0xFFFFFFFF);
    cfg.bufsz = slider(4096, sx, y + 3 * s, sw, NBS, cfg.bufsz);
}
/* v45: tab TARGET = auto target + target actions + radius */
static void tab_target(int x, int y, int w, int ingame)
{
    char l[96]; int s = g_s, lh = 10 * s, sx = x + w * 11 / 20, sw = w - (sx - x) - 6 * s, hw = (w - 2 * s) / 2, tw3 = (w - 4 * s) / 3;
    y = aim_settings(x, y, w);
    sect(x, &y, w, TR("AKTUELLES ZIEL", "CURRENT TARGET"));
    { BYTE *t = ingame ? cur_target() : 0;
      if (t) { float mx, hp = ent_hp(t, &mx), dx = PF(t, 0x144) - PF(g_E, 0x144), dy = PF(t, 0x148) - PF(g_E, 0x148); char nm[20]; const char *q = ent_name(t); int i;
          float d2 = dx * dx + dy * dy, d = d2 > 0 ? d2 : 0; int di;
          { float g = d > 1 ? d / 2 : 1; for (i = 0; i < 12; i++) g = (g + d / g) / 2; di = (int)g; }   /* square root without CRT */
          for (i = 0; i < 18 && q[i]; i++) nm[i] = q[i]; nm[i] = 0;
          wsprintfA(l, TR("%s  ST.%d  HP %d/%d  ABST. %d", "%s  LV%d  HP %d/%d  DIST %d"), nm, ent_level(t), (int)hp, (int)mx, di); text(x, y, l, 0xFFFFFFFF);
          if (mx > 0) { rect((float)x, (float)(y + 8 * s), (float)w, (float)(2 * s), 0x50FFFFFF); rect((float)x, (float)(y + 8 * s), w * (hp > 0 ? (hp < mx ? hp / mx : 1) : 0), (float)(2 * s), 0xFFFF5040); } }
      else text(x, y, TR("KEIN ZIEL (AUTO-ZIEL-TASTE DRUECKEN)", "NO TARGET (PRESS AUTO TARGET KEY)"), 0xFF909090);
      y += lh + 4 * s;
      if (button(x, y, tw3, lh, TR("TOETEN", "KILL"), t != 0)) g_req_tgt = 1;
      if (button(x + tw3 + 2 * s, y, tw3, lh, TR("EINFRIEREN", "FREEZE"), t != 0)) g_req_tgt = 2;
      if (button(x + 2 * (tw3 + 2 * s), y, tw3, lh, TR("BEKEHREN", "CONVERT"), t != 0)) g_req_tgt = 3;
      y += lh + 3 * s;   /* v0.69: level up the target (monsters max. level 4 = 3 stars) */
      { int lv = t ? ent_level(t) : 0;
        if (button(x, y, tw3, lh, TR("-1 STUFE", "-1 LEVEL"), lv > 1)) g_req_tgt = 6;
        if (button(x + tw3 + 2 * s, y, tw3, lh, TR("+1 STUFE", "+1 LEVEL"), lv > 0)) g_req_tgt = 4;
        if (button(x + 2 * (tw3 + 2 * s), y, tw3, lh, TR("MAX. STUFE", "MAX LEVEL"), lv > 0)) g_req_tgt = 5; }
      y += lh + 3 * s;   /* v0.70: spawn copies of the target (same type, same XP/level; count from tab SPAWN) */
      wsprintfA(l, TR("ZIEL KOPIEREN: %d X (ANZAHL/ABSTAND WIE SPAWN)", "COPY TARGET: %d X (COUNT/DISTANCE AS SPAWN)"), spn_n[cfg.spn]);
      if (button(x, y, w, lh, l, t != 0)) g_req_tgt = 7; }
    y += lh + 7 * s;
    sect(x, &y, w, TR("UMKREIS (OHNE ZIVILISTEN)", "AREA (NO CIVILIANS)"));
    wsprintfA(l, TR("RADIUS: %d", "RADIUS: %d"), k_rad[cfg.krad]); text(x, y, l, 0xFFFFFFFF);
    cfg.krad = slider(131072, sx, y + 3 * s, sw, NKR, cfg.krad); y += lh + 4 * s;
    if (button(x, y, hw, lh, TR("ALLE TOETEN", "KILL ALL"), ingame)) g_req_area = 1;
    if (button(x + hw + 2 * s, y, hw, lh, TR("ALLE EINFRIEREN", "FREEZE ALL"), ingame)) g_req_area = 2;
}

static void tab_world(int x, int y, int w, int ingame)
{
    char l[80], a[24]; int s = g_s, lh = 10 * s, n;
    sect(x, &y, w, TR("POSITIONEN (NUR DIESES LEVEL) UND REISEN", "POSITIONS (THIS LEVEL ONLY) AND TRAVEL"));
    { const char *ar = ingame ? cur_area() : 0; int k;
      for (k = 0; k < 3; k++) {
          int bw3 = 3 * 6 * s + 4 * s, bw2 = 5 * 6 * s + 4 * s, bw1 = 9 * 6 * s + 4 * s;
          int bx3 = x + w - bw3, bx2 = bx3 - 2 * s - bw2, bx1 = bx2 - 2 * s - bw1, same = slot_ok(k, ar);
          if (same) { char t[16]; int i; for (i = 0; i < 9 && g_slot[k].area[i]; i++) t[i] = g_slot[k].area[i]; t[i] = 0;
              wsprintfA(l, "%d: %s", k + 1, t); }
          else wsprintfA(l, TR("%d: LEER", "%d: EMPTY"), k + 1);
          text(x, y + 2 * s, l, same ? 0xFFFFFFFF : 0xFF909090);
          if (button(bx1, y, bw1, lh, TR("SPEICHERN", "SAVE"), ar != 0)) g_req_save = k + 1;
          if (button(bx2, y, bw2, lh, TR("LADEN", "LOAD"), same)) g_req_load = k + 1;
          if (button(bx3, y, bw3, lh, "X", same)) { g_slot[k].aobj = 0; g_slot[k].area[0] = 0; }
          y += lh + 3 * s;
      } }
    {   /* v0.51: area teleport. World W=[App+0x1C]: +0x50 count, +0x5C array area*, area +0xAC name, +0x110 available */
        BYTE *wd, **ga; int na = 0, bw = 4 * 6 * s, tb = 8 * 6 * s + 4 * s; const char *an = 0, *ar = ingame ? cur_area() : 0;
        if (ingame && g_app && (wd = (BYTE *)P32(g_app, 0x1C)) && rd(wd + 0x50, 0x10) && (na = (int)P32(wd, 0x50)) > 0 && na < 256
            && (ga = (BYTE **)P32(wd, 0x5C)) && rd(ga, na * 4)) {
            if (g_areasel >= na) g_areasel = 0;
            if (ga[g_areasel] && rd(ga[g_areasel] + 0xAC, 4) && (an = (const char *)P32(ga[g_areasel], 0xAC)) && !rd(an, 1)) an = 0;
        } else na = 0;
        y += 2 * s;
        if (button(x, y, bw, lh, "<", na > 1)) g_areasel = (g_areasel + na - 1) % na;
        { int here = an && ar && !lstrcmpiA(an, ar), lock = an && rd(ga[g_areasel] + 0x110, 1) && !P8(ga[g_areasel], 0x110);
          char t[40]; int i; for (i = 0; i < 20 && an && an[i]; i++) t[i] = an[i]; t[i] = 0;
          if (!an) scpy(l, TR("GEBIET: -", "AREA: -"));
          else wsprintfA(l, "%s%s", t, here ? TR(" (HIER)", " (HERE)") : lock ? TR(" (GESPERRT)", " (LOCKED)") : "");
          text(x + bw + 3 * s, y + 2 * s, l, here ? 0xFF80FF80 : lock ? 0xFF909090 : 0xFFFFFFFF);
          if (button(x + w - tb - 2 * s - bw, y, bw, lh, ">", na > 1)) g_areasel = (g_areasel + 1) % na;
          if (button(x + w - tb, y, tb, lh, TR("REISEN", "TRAVEL"), an && !here)) g_req_areatp = g_areasel + 1; }
        y += lh + 3 * s;
    }
    {   /* Quest: SetMissionDescription -> string [App+0x5C]+0x39A0; SetTargetArea -> [App+0x1C]+0x6C count, +0x78 array */
        BYTE *ui, *wd, **ta; const char *mt = 0, *ar = ingame ? cur_area() : 0; int cpl = w / (6 * s), nl = 0, i, nta;
        sect(x, &y, w, TR("AKTUELLER AUFTRAG", "CURRENT MISSION"));
        if (ingame && g_app && (ui = (BYTE *)P32(g_app, 0x5C)) && rd(ui + 0x39A0, 4) && (mt = (const char *)P32(ui, 0x39A0)) && !rd(mt, 1)) mt = 0;
        if (mt && *mt) {
            const char *p = mt; if (cpl > 78) cpl = 78;
            while (*p && nl < 4) {
                int n2 = 0, br = -1;
                while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
                while (p[n2] && p[n2] != '\n' && n2 < cpl) { if (p[n2] == ' ') br = n2; n2++; }
                if (p[n2] && p[n2] != '\n' && br > 0) n2 = br;
                for (i = 0; i < n2; i++) l[i] = p[i] == '\t' ? ' ' : p[i]; l[n2] = 0;
                if (nl == 3 && p[n2]) { if (n2 > 3) { l[n2 - 3] = '.'; l[n2 - 2] = '.'; l[n2 - 1] = '.'; } }
                text(x, y + 2 * s, l, 0xFFFFE0A0); y += lh; nl++; p += n2;
            }
        } else { text(x, y + 2 * s, TR("KEIN AUFTRAG", "NO MISSION"), 0xFF909090); y += lh; }
        if (ingame && g_app && (wd = (BYTE *)P32(g_app, 0x1C)) && rd(wd + 0x6C, 0x10) && (nta = (int)P32(wd, 0x6C)) > 0 && nta < 16
            && (ta = (BYTE **)P32(wd, 0x78)) && rd(ta, nta * 4)) {
            int here = 0, lp = 0; char b[80];
            lp = wsprintfA(b, "%s", TR("ZIELGEBIET:", "TARGET AREA:"));
            for (i = 0; i < nta; i++) { const char *an; if (!ta[i] || !rd(ta[i], 4) || !(an = (const char *)P32(ta[i], 0)) || !rd(an, 1)) continue;
                if (ar && !lstrcmpiA(an, ar)) here = 1;
                if (lp < 60) lp += wsprintfA(b + lp, " %.20s", an); }
            if (here && lp < 66) wsprintfA(b + lp, "%s", TR(" (HIER)", " (HERE)"));
            text(x, y + 2 * s, b, here ? 0xFF80FF80 : 0xFFFFFFFF); y += lh;
        }
        y += 3 * s;
    }
    { int nm = ingame ? marker_count() : 0, bw = 22 * 6 * s;   /* mission markers */
      wsprintfA(l, TR("MISSIONSZIELE: %d", "MISSION TARGETS: %d"), nm); text(x, y + 2 * s, l, nm ? 0xFFFFFFFF : 0xFF909090);
      if (button(x + w - bw, y, bw, lh, TR("ZUM NAECHSTEN ZIEL", "TO NEAREST TARGET"), nm > 0)) g_req_marker = 1;
      y += lh + 3 * s; }
    y += 6 * s;
    sect(x, &y, w, TR("DETECT-BUFFS (MONSTER, LAIRS, MISSION)", "DETECTION BUFFS (MONSTERS, LAIRS, MISSION)"));
    { int bw = 17 * 6 * s;
      n = toggle(x, y, w - bw - 6 * s, TR("IMMER AKTIV", "ALWAYS ON"), cfg.reveal); if (n != cfg.reveal) { cfg.reveal = n; ini_set("Combat", "Reveal", n); }
      if (button(x + w - bw, y, bw, lh, TR("JETZT WIRKEN", "CAST NOW"), ingame)) g_req_reveal = 1;
      y += lh + 9 * s; }
    {   /* v0.51: time of day W=[App+0xA8]+0x58 (double s, day = 86400) */
        static int hsel = 12; BYTE *wt = ingame ? world_time() : 0; int hw = (w - 2 * s) / 2, sbw = 14 * 6 * s;
        sect(x, &y, w, TR("TAGESZEIT UND SPIELTEMPO", "TIME OF DAY AND GAME SPEED"));
        if (wt) { double t = PD(wt, 0x58); int day = (int)(t / 86400.0), sec = (int)(t - (double)day * 86400.0);
            wsprintfA(l, TR("JETZT %02d:%02d (TAG %d)", "NOW %02d:%02d (DAY %d)"), sec / 3600, sec / 60 % 60, day + 1); }
        else scpy(l, TR("JETZT -", "NOW -"));
        text(x, y + 2 * s, l, wt ? 0xFFFFFFFF : 0xFF909090);
        {   /* v0.58: time-of-day speed instead of the FREEZE switch (STOP = frozen, x1 = game) */
            int tx = x + hw + 2 * s, tw = 9 * 6 * s, t = cfg.tdi;
            if (!t) scpy(a, TR("TAG STOP", "DAY STOP"));
            else if (tdf[t] % 10) wsprintfA(a, TR("TAG x%d.%d", "DAY x%d.%d"), tdf[t] / 10, tdf[t] % 10);
            else wsprintfA(a, TR("TAG x%d", "DAY x%d"), tdf[t] / 10);
            text(tx, y + 2 * s, a, t == 2 ? 0xFFA0A0A0 : 0xFFFFFFFF);
            n = slider(2097152, tx + tw, y + 3 * s, hw - tw - 3 * s, NTD, t);
            if (n != t) { cfg.tdi = n; cfg.tfreeze = n == 0; ini_set("World", "DaySpeed", n); }
        }
        y += lh + 4 * s;
        hsel = slider(262144, x + 3 * s, y + 3 * s, w - sbw - 12 * s, 24, hsel);
        wsprintfA(l, TR("%02d:00 SETZEN", "SET %02d:00"), hsel);
        if (button(x + w - sbw, y, sbw, lh, l, wt != 0)) { double t = PD(wt, 0x58); int day = (int)(t / 86400.0);
            PD(wt, 0x58) = (double)day * 86400.0 + hsel * 3600.0; g_tday_held = g_tday_last = PD(wt, 0x58);
            wsprintfA(g_msg, TR("TAGESZEIT %02d:00", "TIME OF DAY %02d:00"), hsel); g_msgt = 180; }
        y += lh + 4 * s;
    }
    {   /* v0.56: game speed, one row (tab has a fixed height); overrides the game keys +/- unless OFF */
        /* v0.57: cfg.gsp = percent (0 = OFF, 1..1000). Slider snaps to gsp_f, buttons -10/-1/+1/+10 */
        int bw = 3 * 6 * s + 4 * s, tw = 15 * 6 * s, n0 = cfg.gsp, i, idx = 0, ni, bx = x + w - 4 * bw - 6 * s;
        if (cfg.gsp < 0) scpy(l, TR("TEMPO 0 % STOP", "SPEED 0 % FROZEN")); else if (cfg.gsp) wsprintfA(l, TR("TEMPO %d %%", "SPEED %d %%"), cfg.gsp); else scpy(l, TR("TEMPO: SPIEL", "SPEED: GAME"));
        text(x, y + 2 * s, l, cfg.gsp ? 0xFFFFFFFF : 0xFFA0A0A0);
        for (i = 1; i < NGS; i++) if (gsp_f[i] <= cfg.gsp) idx = i;                    /* nearest step below */
        if (idx < NGS - 1 && cfg.gsp - gsp_f[idx] > gsp_f[idx + 1] - cfg.gsp) idx++;
        if (!cfg.gsp) idx = 0;                                                         /* v0.65: OFF is not the -1 step */
        ni = slider(1048576, x + tw, y + 3 * s, bx - x - tw - 8 * s, NGS, idx);
        if (ni != idx) cfg.gsp = gsp_f[ni];
        if (button(bx, y, bw, lh, "--", cfg.gsp > 0))              { cfg.gsp -= 10; if (cfg.gsp < 1) cfg.gsp = -1; }   /* v0.65: down to 0 % (frozen), OFF only via slider */
        if (button(bx + bw + 2 * s, y, bw, lh, "-", cfg.gsp > 0))  { cfg.gsp--; if (cfg.gsp < 1) cfg.gsp = -1; }
        if (button(bx + 2 * (bw + 2 * s), y, bw, lh, "+", cfg.gsp < 1000))  { cfg.gsp = cfg.gsp < 0 ? 1 : cfg.gsp + 1; }
        if (button(bx + 3 * (bw + 2 * s), y, bw, lh, "++", cfg.gsp < 1000)) { cfg.gsp = cfg.gsp < 0 ? 10 : cfg.gsp + 10; if (cfg.gsp > 1000) cfg.gsp = 1000; }
        if (cfg.gsp != n0) ini_set("World", "GameSpeedPercent", cfg.gsp);
        y += lh + 8 * s;
    }
    sect(x, &y, w, TR("STADT (DIESES LEVEL)", "TOWN (THIS LEVEL)"));
    { BYTE *t = ingame ? cur_town() : 0; int L = 0, mx = 0, ok;
      if (t) { int e = (int)P32(t, 0x14), lo, hi; L = (int)P32(t, 4); mx = town_max(t);
          lo = 300 * (L - 1) * (L - 1); hi = 300 * L * L;
          if (L < mx) wsprintfA(l, TR("STUFE %d/%d  ENERGIE %d/%d", "LEVEL %d/%d  ENERGY %d/%d"), L, mx, e - lo, hi - lo); else wsprintfA(l, TR("STUFE %d/%d (MAXIMUM)", "LEVEL %d/%d (MAXIMUM)"), L, mx);
          text(x, y, l, 0xFFC0C0C0); }
      else text(x, y, ingame ? TR("KEINE STADT IN DIESEM LEVEL", "NO TOWN IN THIS LEVEL") : "-", 0xFF909090);
      y += lh + 4 * s;
      ok = t && L >= 1 && L < mx;
      { int tw3 = (w - 4 * s) / 3;
        if (button(x, y, tw3, lh, TR("ENERGIE VOLL", "ENERGY FULL"), ok)) g_req_town = 1;
        if (button(x + tw3 + 2 * s, y, tw3, lh, "UPGRADE", ok)) g_req_town = 2;
        if (button(x + 2 * (tw3 + 2 * s), y, tw3, lh, "DOWNGRADE", t && L >= 2)) g_req_town = 3; }
      y += lh + 6 * s;
      wsprintfA(l, TR("SEELEN-ENERGIE BEIM ABLIEFERN x%d", "SOUL ENERGY ON DELIVERY x%d"), town_f[cfg.townf]); text(x, y, l, 0xFFFFFFFF); y += lh;
      cfg.townf = slider(4, x + 3 * s, y + 3 * s, w - 6 * s, NTF, cfg.townf); y += lh + 4 * s;
      fmt_num(a, en_steps[cfg.enstep]); wsprintfA(l, TR("ENERGIE-MENGE: %s", "ENERGY AMOUNT: %s"), a); text(x, y, l, 0xFFFFFFFF); y += lh;
      cfg.enstep = slider(8, x + 3 * s, y + 3 * s, w - 6 * s, NEN, cfg.enstep); y += lh + 2 * s;
      wsprintfA(l, TR("+ %s ENERGIE (SEELEN)", "+ %s ENERGY (SOULS)"), a);
      if (button(x, y, w, lh + 2 * s, l, t != 0)) g_req_en = en_steps[cfg.enstep]; }
}

/* ---- tab SPAWN: create units via 0x522FE0 (like console CreateMonster) ---- */
static signed char foe_ok[NFOE];   /* 0 = unchecked, 1 = type exists, -1 = missing */
static int g_foepage, g_req_spawn;
typedef int (__thiscall *PFN_TYPEIDX)(void*, const char*);
static int foe_check(int i)
{
    BYTE *db;
    if (foe_ok[i] || !g_app || !rd(g_app + 0x4C, 4) || !(db = (BYTE *)P32(g_app, 0x4C)) || !rd(db, 4)) return foe_ok[i];
    foe_ok[i] = ((PFN_TYPEIDX)0x4471F0)(db, foes[i].name) >= 0 ? 1 : -1;
    return foe_ok[i];
}
static void tab_foes(int x, int y, int w, int h, int ingame)
{
    static const char *const artl[2][5] = { { "", "", "ZIVIL", "MONSTER", "MENSCH" }, { "", "", "CIVILIAN", "MONSTER", "HUMAN" } };
    const char *const *artn = artl[g_en];
    static const DWORD artc[5] = { 0, 0, 0xFF80C0FF, 0xFFFF8060, 0xFFE0E080 };
    char l[80]; int s = g_s, lh = 10 * s, rh = lh + 2 * s, y0 = y, rows, pages, i, ybot;
    sect(x, &y, w, TR("EINHEIT WAEHLEN", "SELECT UNIT"));
    ybot = y0 + h - (12 * s + 3 * (lh + lh + 2 * s) + 4 * s + lh + 2 * s);   /* space for the lower part (v0.70: + level slider) */
    rows = (ybot - y - rh - 4 * s) / rh; if (rows < 3) rows = 3;
    pages = (NFOE + rows - 1) / rows; if (g_foepage >= pages) g_foepage = pages - 1; if (g_foepage < 0) g_foepage = 0;
    for (i = g_foepage * rows; i < NFOE && i < (g_foepage + 1) * rows; i++) {
        int ok = ingame ? foe_check(i) : 0, sel = i == cfg.foe, over = hit(x, y, w, rh - s);
        if (sel || over) rect((float)x, (float)y, (float)w, (float)(rh - s), sel ? 0xC0804018 : 0x60604020);
        text(x + 3 * s, y + 2 * s, foes[i].name, ok < 0 ? 0xFF606060 : sel ? 0xFFFFFFFF : 0xFFD0D0D0);
        if (!lstrcmpiA(foes[i].name, "Silemakh"))   /* v0.68: end boss of Skarborr (user note) */
            text(x + 3 * s + (slen(foes[i].name) + 1) * 6 * s, y + 2 * s, TR("(ENDBOSS SKARBORR)", "(SKARBORR END BOSS)"), ok < 0 ? 0xFF606060 : 0xFFFFC040);
        text(x + w - 3 * s - slen(artn[foes[i].art]) * 6 * s, y + 2 * s, ok < 0 ? TR("FEHLT", "MISSING") : artn[foes[i].art], ok < 0 ? 0xFF606060 : artc[foes[i].art]);
        if (over && g_click && ok >= 0 && !sel) { cfg.foe = i; ini_set("Spawn", "Unit", i); }
        y += rh;
    }
    y = ybot - rh - 2 * s;
    if (button(x, y, 4 * 6 * s, lh, "<", g_foepage > 0)) g_foepage--;
    wsprintfA(l, TR("SEITE %d/%d", "PAGE %d/%d"), g_foepage + 1, pages); text(x + (w - slen(l) * 6 * s) / 2, y + 2 * s, l, 0xFFC0C0C0);
    if (button(x + w - 4 * 6 * s, y, 4 * 6 * s, lh, ">", g_foepage < pages - 1)) g_foepage++;
    y = ybot;
    sect(x, &y, w, TR("ERZEUGEN (RING UM DEN DRACHEN)", "SPAWN (RING AROUND THE DRAGON)"));
    wsprintfA(l, TR("ANZAHL: %d", "COUNT: %d"), spn_n[cfg.spn]); text(x, y, l, 0xFFFFFFFF); y += lh;
    cfg.spn = slider(32, x + 3 * s, y + 3 * s, w - 6 * s, NSN, cfg.spn); y += lh + 2 * s;
    wsprintfA(l, TR("ABSTAND: %d", "DISTANCE: %d"), spd_d[cfg.spd]); text(x, y, l, 0xFFFFFFFF); y += lh;
    cfg.spd = slider(128, x + 3 * s, y + 3 * s, w - 6 * s, NSD, cfg.spd); y += lh + 2 * s;
    wsprintfA(l, TR("STUFE: %d (%d STERNE)", "LEVEL: %d (%d STARS)"), cfg.spl + 1, cfg.spl); text(x, y, l, cfg.spl ? 0xFFFFC040 : 0xFFFFFFFF); y += lh;
    cfg.spl = slider(8388608, x + 3 * s, y + 3 * s, w - 6 * s, 4, cfg.spl); y += lh + 2 * s + 4 * s;
    wsprintfA(l, TR("SPAWNEN: %d X %s", "SPAWN: %d X %s"), spn_n[cfg.spn], foes[cfg.foe].name);
    if (button(x, y, w, lh + 2 * s, l, ingame && foe_ok[cfg.foe] >= 0)) g_req_spawn = spn_n[cfg.spn];
}



/* ---- v0.51: profiles (cheat combinations) in [Profile1..4] ---- */
#define NPROF 4
static const struct { int *v; const char *sec, *key; int nmax; } prof_f[] = {   /* nmax 0 = switch 0/1 */
    { &cfg.god, "Cheats", "Godmode", 0 }, { &cfg.stamina, "Cheats", "MaxStamina", 0 }, { &cfg.nohunger, "Cheats", "NeverHungry", 0 },
    { &cfg.infres, "Cheats", "InfiniteFirepower", 0 }, { &cfg.fullcharge, "Cheats", "FullCharge", 0 }, { &cfg.instspell, "Cheats", "InstantSpells", 0 },
    { &cfg.atkf, "Cheats", "AttackSpeed", NAF }, { &cfg.townf, "Cheats", "TownFactor", NTF },
    { &cfg.bfreeze, "Combat", "FreezeBuffs", 0 }, { &cfg.debimm, "Combat", "DebuffImmune", 0 }, { &cfg.reveal, "Combat", "Reveal", 0 },
    { &cfg.bmult, "Combat", "BuffDuration", NBM }, { &cfg.onehit, "Combat", "OneHit", 0 }, { &cfg.dmgm, "Combat", "Damage", NDM },
    { &cfg.rngm, "Combat", "Range", NRM }, { &cfg.splm, "Combat", "Area", NRM },
    { &cfg.fly, "Cheats", "FlightSpeed", NFL },
    { &cfg.nohlim, "Cheats", "NoHeightLimit", 0 }, { &cfg.rapid, "Cheats", "SpellRapidfire", 0 }, { &cfg.rhold, "Cheats", "RapidfireHold", 0 },
    { &cfg.climb, "Cheats", "ClimbSpeed", NCL },
};
#define NPF ((int)(sizeof(prof_f) / sizeof(prof_f[0])))
static void prof_name(int k, char *out)
{
    static const char *const defl[2][NPROF] = { { "ERKUNDEN", "KAMPF", "PROFIL 3", "PROFIL 4" }, { "EXPLORE", "COMBAT", "PROFILE 3", "PROFILE 4" } };
    char sec[16]; wsprintfA(sec, "Profile%d", k + 1);
    GetPrivateProfileStringA(sec, "Name", defl[g_en][k], out, 20, g_ini);
}
static void prof_save(int k)
{
    char sec[16]; int i; wsprintfA(sec, "Profile%d", k + 1);
    for (i = 0; i < NPF; i++) ini_set(sec, prof_f[i].key, *prof_f[i].v);
    ini_set(sec, "Saved", 1);
}
static int prof_load(int k)
{
    char sec[16]; int i; wsprintfA(sec, "Profile%d", k + 1);
    if (!ini_int(sec, "Saved", 0)) return 0;
    for (i = 0; i < NPF; i++) {
        int v = ini_int(sec, prof_f[i].key, *prof_f[i].v);
        if (prof_f[i].nmax ? (v < 0 || v >= prof_f[i].nmax) : (v != 0 && v != 1)) continue;
        *prof_f[i].v = v; ini_set(prof_f[i].sec, prof_f[i].key, v);
    }
    return 1;
}
static int g_profc[NPROF] = { -1, -1, -1, -1 }, g_profl; static char g_profn[NPROF][24];
static void sect_profiles(int x, int *py, int w)
{
    char l[40], nm[24]; int s = g_s, lh = 10 * s, y = *py, k, bw1 = 9 * 6 * s + 4 * s, bw2 = 5 * 6 * s + 4 * s;
    sect(x, &y, w, TR("PROFILE (SCHALTER UND REGLER VON DRACHE/KAMPF/BUFFS)", "PROFILES (SWITCHES AND SLIDERS)"));
    for (k = 0; k < NPROF; k++) {
        int has, bx2 = x + w - bw2, bx1 = bx2 - 2 * s - bw1;
        if (g_profc[k] < 0 || g_profl != g_en) { char sec[16]; wsprintfA(sec, "Profile%d", k + 1); g_profc[k] = ini_int(sec, "Saved", 0); prof_name(k, g_profn[k]); }   /* cache */
        has = g_profc[k];
        scpy(nm, g_profn[k]); wsprintfA(l, "%d: %s", k + 1, nm);
        text(x, y + 2 * s, l, has ? 0xFFFFFFFF : 0xFF909090);
        if (!has) text(bx1 - 6 * 6 * s, y + 2 * s, TR("LEER", "EMPTY"), 0xFF707070);
        if (button(bx1, y, bw1, lh, TR("SPEICHERN", "SAVE"), 1)) { prof_save(k); g_profc[k] = 1; wsprintfA(g_msg, TR("PROFIL %s GESPEICHERT", "PROFILE %s SAVED"), nm); g_msgt = 180; }
        if (button(bx2, y, bw2, lh, TR("LADEN", "LOAD"), has)) { if (prof_load(k)) { wsprintfA(g_msg, TR("PROFIL %s GELADEN", "PROFILE %s LOADED"), nm); g_msgt = 180; } }
        y += lh + 3 * s;
    }
    text(x, y + 2 * s, TR("NAMEN AENDERN: ROAR.INI [PROFILE1..4] NAME=", "RENAME: ROAR.INI [PROFILE1..4] NAME="), 0xFF707070);
    g_profl = g_en; *py = y + lh + 8 * s;
}
/* ---- v0.50: debug page (header button DBG, cfg.tab = 8) ---- */
static void tab_debug(int x, int y, int w)
{
    int s = g_s, lh = 10 * s, n;
    sect(x, &y, w, TR("DEBUG (STANDARD: AUS)", "DEBUG (DEFAULT: OFF)"));
    n = toggle(x, y, w, TR("DETAIL-LOG IN ROAR.LOG", "DETAILED LOG IN ROAR.LOG"), g_dbglog); if (n != g_dbglog) { g_dbglog = n; ini_set("Debug", "Log", n); } y += lh + 1 * s;
    text(x + 3 * s, y, TR("ZIELE, KAMPF, EFFEKTE, TASTEN, SPAWN, ZAUBER", "TARGETS, COMBAT, EFFECTS, KEYS, SPAWN, SPELLS"), 0xFF909090); y += lh + 4 * s;
    n = toggle(x, y, w, TR("DSOUND-ZEITMESSUNG", "DSOUND TIMING"), g_dsmeas); if (n != g_dsmeas) { g_dsmeas = n; ini_set("Trainer", "DSoundTiming", n); } y += lh + 1 * s;
    text(x + 3 * s, y, TR("ALLE 5 S IN ROAR.LOG - WIRKT NACH SPIEL-NEUSTART", "EVERY 5 S IN ROAR.LOG - APPLIES AFTER GAME RESTART"), 0xFF909090); y += lh + 8 * s;
    text(x, y, TR("IMMER GELOGGT: VERSION, HOOKS, FEHLER", "ALWAYS LOGGED: VERSION, HOOKS, ERRORS"), 0xFF909090); y += lh;
    text(x, y, TR("DBG IM KOPF ERNEUT: ZURUECK ZU DEN REITERN", "DBG IN HEADER AGAIN: BACK TO TABS"), 0xFF909090);
}
static void stat_time(char *o, DWORD ms) { DWORD sec = ms / 1000; wsprintfA(o, "%u:%02u:%02u", sec / 3600, sec / 60 % 60, sec % 60); }
static void sect_stats(int x, int *py, int w, int ingame)
{
    char a[24], b[24]; int s = g_s, lh = 10 * s, y = *py, cx = x + w * 9 / 20, cg = x + w * 3 / 4;
    sect(x, &y, w, TR("STATISTIK", "STATISTICS"));
    text(cx, y, TR("SITZUNG", "SESSION"), 0xFF909090); text(cg, y, TR("GESAMT", "TOTAL"), 0xFF909090); y += lh + 2 * s;
    text(x, y, TR("KILLS (DRACHE)", "KILLS (DRAGON)"), 0xFFC0C0C0); fmt_num(a, g_st_kills); fmt_num(b, g_stt_kills + g_st_kills); text(cx, y, a, 0xFFFFFFFF); text(cg, y, b, 0xFFFFFFFF); y += lh + 2 * s;
    text(x, y, TR("SEELEN ABGELIEFERT", "SOULS DELIVERED"), 0xFFC0C0C0); fmt_num(a, g_st_souls); fmt_num(b, g_stt_souls + g_st_souls); text(cx, y, a, 0xFFFFFFFF); text(cg, y, b, 0xFFFFFFFF); y += lh + 2 * s;
    text(x, y, TR("SEELEN-ENERGIE", "SOUL ENERGY"), 0xFFC0C0C0); fmt_num(a, (int)g_st_en); fmt_num(b, (int)(g_stt_en + g_st_en)); text(cx, y, a, 0xFFFFFFFF); text(cg, y, b, 0xFFFFFFFF); y += lh + 2 * s;
    text(x, y, TR("SPIELZEIT", "PLAY TIME"), 0xFFC0C0C0); stat_time(a, g_st_ms); stat_time(b, g_stt_ms + g_st_ms); text(cx, y, a, 0xFFFFFFFF); text(cg, y, b, 0xFFFFFFFF); y += lh + 5 * s;
    if (button(x, y, w, lh, TR("STATISTIK ZURUECKSETZEN", "RESET STATISTICS"), 1)) {
        g_stt_kills = g_st_kills = g_stt_souls = g_st_souls = 0; g_stt_en = g_st_en = 0; g_stt_ms = g_st_ms = 0; stats_save();
        scpy(g_msg, TR("STATISTIK ZURUECKGESETZT", "STATISTICS RESET")); g_msgt = 180; }
    y += lh + 4 * s;
    text(x, y, TR("ZAEHLT AB V0.51. KILLS: TOD DURCH DRACHEN-SCHADEN.", "COUNTS SINCE V0.51. KILLS: DEATH BY DRAGON DAMAGE."), 0xFF707070);
    *py = y + lh;
}
/* v0.51: tab EXTRA = profiles + statistics */
/* ---- v0.71: tab DIFFICULTY (global). Damage to the player: hk_udmg; XP reward: hk_killxp; enemies (area_list = not own side,
   not civilians) every 0.5 s: max HP = type MaxHP ([TI+0x20][0]) * (1 + 0.5 * (level - 1)) * factor (HP kept in proportion),
   attack speed U+0xC7C, move speed U+0xC84, regeneration factor H+0x14 set when they are at 1.0 or at the previous factor
   (values changed by buffs are left alone). Everything at 100 % = no writes. ---- */
#define DFABS(v) ((v) < 0 ? -(v) : (v))
/* ---- v0.73: invasions. GlobalWorld G = [App+0x1C]: +0x38 current Area*. Area: +0xAC name, +0x58/+0x64 linked areas,
   Area::Invasion 0x518EE0 (thiscall, int size 0..2, Area *source) queues the monsters (from the source area's lairs);
   0x512EE0(area) = sum of lair product counts (> 0 = can deliver monsters). Console "Invasion n" = 0x51B590(int*). ---- */
static BYTE *inv_area(void)
{
    BYTE *g;
    if (!g_app || !rd(g_app + 0x1C, 4) || !(g = (BYTE *)P32(g_app, 0x1C)) || !rd(g + 0x38, 4)) return 0;
    g = (BYTE *)P32(g, 0x38);
    return g && rd(g, 0x1B8) ? g : 0;
}
static int inv_start(int idx)   /* 1 = from a neighbour with lairs, 0 = console way (random neighbour), -1 = not in game */
{
    BYTE *a = inv_area(), **nb, *c[32]; int n, i, nc = 0;
    if (!a || !g_U || idx < 0 || idx > 2) return -1;
    n = (int)P32(a, 0x58); nb = (BYTE **)P32(a, 0x64);
    if (n > 0 && n <= 64 && rd(nb, n * 4))
        for (i = 0; i < n && nc < 32; i++) if (nb[i] && rd(nb[i], 0x1B8) && ((int (__thiscall *)(void*))0x512EE0)(nb[i]) > 0) c[nc++] = nb[i];
    if (nc) { ((void (__thiscall *)(void*, int, void*))0x518EE0)(a, idx, c[GetTickCount() % (DWORD)nc]); return 1; }
    { int v = idx; ((void (__cdecl *)(int*))0x51B590)(&v); }
    return 0;
}
/* ---- v0.74: lairs. New lairs come only from the .lair sites of an area (Area::UpdateLairs 0x518D00); a living town
   (Area+0x24, kind 2, 0x51DE40 > 0) blocks it for the whole area: 0x518DE6 "je" 74 1C -> EB 1C lifts that.
   Build like console BuildLair 0x512950: new(0x80) 0x5C2E85, ctor 0x5927F0, init 0x5935F0(area, typeId, &pos, 0) retl 0x10,
   pos = { 0x61D240, x, y, 0, 0, 0, 0, heading }. Lair types = unit types with lair block [desc+0x80] != 0
   (+4 ProductionTime, +8 MonsterHoursToBuild, +0xC ProductRespawnDelay; tempo divides them, originals kept). ---- */
static const short lt_f[] = { 100, 150, 200, 300, 500, 1000 };
#define NLT 6
static int g_lt[128], g_nlt, g_lsel, g_req_lair; static BYTE *g_ltdb;
static float g_lorig[128][3]; static int g_lapplied = 100;
static int lair_types(void)   /* refresh the list when the type DB changes */
{
    BYTE *db, *d; int n, i;
    if (!g_app || !rd(g_app + 0x4C, 4) || !(db = (BYTE *)P32(g_app, 0x4C)) || !rd(db, 4)) return g_nlt = 0;
    if (db == g_ltdb && g_nlt) return g_nlt;
    g_ltdb = db; g_nlt = 0; g_lapplied = 100;
    n = (int)P32(db, 0); if (n <= 0 || n > 4096) return 0;
    for (i = 0; i < n && g_nlt < 128; i++) {
        d = ((BYTE *(__thiscall *)(void*, int))0x446DF0)(db, i);
        if (d && rd(d + 0x80, 4) && P32(d, 0x80) && rd((void *)P32(d, 0x80), 0x10) && rd(d, 4) && rd((void *)P32(d, 0), 2)) {
            BYTE *l = (BYTE *)P32(d, 0x80);
            g_lorig[g_nlt][0] = PF(l, 4); g_lorig[g_nlt][1] = PF(l, 8); g_lorig[g_nlt][2] = PF(l, 0xC);
            g_lt[g_nlt++] = i;
        }
    }
    return g_nlt;
}
static const char *lair_name(int k)
{
    BYTE *d;
    if (k < 0 || k >= g_nlt || !g_ltdb) return "?";
    d = ((BYTE *(__thiscall *)(void*, int))0x446DF0)(g_ltdb, g_lt[k]);
    return d && rd(d, 4) && rd((void *)P32(d, 0), 2) ? (const char *)P32(d, 0) : "?";
}
static void lair_tick(void)
{
    static int lastnb = -1; BYTE *p = (BYTE *)0x518DE6; int k, f = lt_f[cfg.lairsp];
    if (cfg.lairnb != lastnb && (p[0] == 0x74 || p[0] == 0xEB) && p[1] == 0x1C) {
        DWORD op; VirtualProtect(p, 1, 0x40, &op); p[0] = cfg.lairnb ? 0xEB : 0x74; VirtualProtect(p, 1, op, &op); lastnb = cfg.lairnb;
    }
    if (!g_U || !lair_types() || f == g_lapplied) return;
    for (k = 0; k < g_nlt; k++) {
        BYTE *d = ((BYTE *(__thiscall *)(void*, int))0x446DF0)(g_ltdb, g_lt[k]), *l;
        if (!d || !rd(d + 0x80, 4) || !(l = (BYTE *)P32(d, 0x80)) || !rd(l, 0x10)) continue;
        PF(l, 4) = g_lorig[k][0] * 100.0f / f; PF(l, 8) = g_lorig[k][1] * 100.0f / f; PF(l, 0xC) = g_lorig[k][2] * 100.0f / f;
    }
    g_lapplied = f;
}
static int lair_build(int k)   /* 1 ok, 0 failed */
{
    BYTE *a = inv_area(), *o; DWORD pos[8];
    if (!a || !g_E || !lair_types() || k < 0 || k >= g_nlt) return 0;
    pos[0] = 0x61D240; ((float *)pos)[1] = PF(g_E, 0x144) + 30.0f; ((float *)pos)[2] = PF(g_E, 0x148);
    pos[3] = pos[4] = pos[5] = pos[6] = 0; ((float *)pos)[7] = 0.0f;
    if (!(o = ((BYTE *(__cdecl *)(DWORD))0x5C2E85)(0x80))) return 0;
    o = ((BYTE *(__thiscall *)(void*))0x5927F0)(o);
    ((void (__thiscall *)(void*, void*, int, void*, int))0x5935F0)(o, a, g_lt[k], pos, 0);
    return 1;
}
static void diff_save(void)
{
    ini_set("Difficulty", "DamageToPlayer", cfg.dpd); ini_set("Difficulty", "EnemyHP", cfg.dhp); ini_set("Difficulty", "EnemyAttackSpeed", cfg.das);
    ini_set("Difficulty", "EnemyMoveSpeed", cfg.dms); ini_set("Difficulty", "EnemyRegen", cfg.drg); ini_set("Difficulty", "XPReward", cfg.dxp);
}
static void diff_tick(void)
{
    static DWORD last; static float php = 1, pas = 1, pms = 1, prg = 1;
    float fhp = dif_f[cfg.dhp] / 100.0f, fas = dif_f[cfg.das] / 100.0f, fms = dif_f[cfg.dms] / 100.0f, frg = dif_f[cfg.drg] / 100.0f;
    DWORD now = GetTickCount(); BYTE **l; int n, i;
    if (!g_U || !g_E || now - last < 500) return;
    last = now;
    if (fhp == 1 && php == 1 && fas == 1 && pas == 1 && fms == 1 && pms == 1 && frg == 1 && prg == 1) return;
    n = area_list(1e9f, &l);
    for (i = 0; i < n; i++) {
        BYTE *e = l[i], *u = (BYTE *)P32(e, 0xC4), *h = (BYTE *)P32(e, 0xC8), *ti, *tv; float v;
        if (!rd(u + 0xC7C, 0xC) || !rd(h, 0x18)) continue;
        if (!(fhp == 1 && php == 1) && (ti = ((BYTE *(__thiscall *)(void*))0x43BD30)(e)) && rd(ti + 0x20, 4) && (tv = (BYTE *)P32(ti, 0x20)) && rd(tv, 4)) {
            int L = ent_level(e); float base = PF(tv, 0) * (1.0f + 0.5f * (float)((L >= 1 && L <= 100 ? L : 1) - 1)), tg = base * fhp, mx = PF(h, 0xC);
            if (base > 0 && mx > 0 && PF(h, 8) > 0 && DFABS(mx - tg) > 0.5f) { PF(h, 8) = PF(h, 8) / mx * tg; PF(h, 0xC) = tg; }
        }
        v = PF(u, 0xC7C); if (v != fas && (DFABS(v - pas) < 1e-4f || DFABS(v - 1.0f) < 1e-4f)) PF(u, 0xC7C) = fas;
        v = PF(u, 0xC84); if (v != fms && (DFABS(v - pms) < 1e-4f || DFABS(v - 1.0f) < 1e-4f)) PF(u, 0xC84) = fms;
        v = PF(h, 0x14);  if (v != frg && (DFABS(v - prg) < 1e-4f || DFABS(v - 1.0f) < 1e-4f)) PF(h, 0x14) = frg;
    }
    area_free();
    php = fhp; pas = fas; pms = fms; prg = frg;
}
static void tab_diff(int x, int y, int w)
{
    static const char pre[4][6] = { { 1, 1, 2, 3, 1, 4 }, { 4, 4, 4, 4, 4, 4 }, { 7, 8, 6, 5, 8, 7 }, { 9, 10, 7, 6, 10, 9 } };   /* dpd dhp das dms drg dxp */
    static const char *const pn[2][4] = { { "LEICHT", "NORMAL", "SCHWER", "ALBTRAUM" }, { "EASY", "NORMAL", "HARD", "NIGHTMARE" } };
    char l[80]; int s = g_s, lh = 10 * s, sx = x + w * 11 / 20, sw = w - (sx - x) - 6 * s, bw = (w - 6 * s) / 4, k, *dv[6];
    dv[0] = &cfg.dpd; dv[1] = &cfg.dhp; dv[2] = &cfg.das; dv[3] = &cfg.dms; dv[4] = &cfg.drg; dv[5] = &cfg.dxp;
    sect(x, &y, w, TR("VOREINSTELLUNG", "PRESET"));
    for (k = 0; k < 4; k++) {
        int j, on = 1; for (j = 0; j < 6; j++) if (*dv[j] != pre[k][j]) on = 0;
        if (button(x + k * (bw + 2 * s), y, bw, lh + 2 * s, pn[g_en][k], !on)) { for (j = 0; j < 6; j++) *dv[j] = pre[k][j]; diff_save(); }
    }
    y += lh + 8 * s;
#define DROW(lbl, var, id) wsprintfA(l, lbl, dif_f[cfg.var]); text(x, y, l, cfg.var != DIF1 ? 0xFFFFFFFF : 0xFFA0A0A0); \
    cfg.var = slider(id, sx, y + 3 * s, sw, NDIF, cfg.var); y += lh + 4 * s;
    sect(x, &y, w, TR("SPIELER", "PLAYER"));
    DROW(TR("SCHADEN AM SPIELER: %d %%", "DAMAGE TO PLAYER: %d %%"), dpd, 16777216)
    y += 3 * s;
    sect(x, &y, w, TR("ALLE GEGNER (AUCH NEUE)", "ALL ENEMIES (ALSO NEW ONES)"));
    DROW(TR("LEBENSPUNKTE: %d %%", "HIT POINTS: %d %%"), dhp, 33554432)
    DROW(TR("ANGRIFFSTEMPO: %d %%", "ATTACK SPEED: %d %%"), das, 67108864)
    DROW(TR("LAUFTEMPO: %d %%", "MOVE SPEED: %d %%"), dms, 134217728)
    DROW(TR("REGENERATION: %d %%", "REGENERATION: %d %%"), drg, 268435456)
    y += 3 * s;
    sect(x, &y, w, TR("BELOHNUNG", "REWARD"));
    DROW(TR("XP FUER KILLS: %d %%", "XP FOR KILLS: %d %%"), dxp, 536870912)
#undef DROW
    y += 4 * s;
    text(x, y, TR("GEGNER = ALLE NICHT EIGENEN, OHNE ZIVILISTEN.", "ENEMIES = ALL NOT OWN SIDE, NO CIVILIANS."), 0xFF909090); y += lh;
    text(x, y, TR("WERTE VON BUFFS (Z.B. RAGE) BLEIBEN UNBERUEHRT.", "VALUES CHANGED BY BUFFS (E.G. RAGE) ARE KEPT."), 0xFF909090); y += lh + 6 * s;
    {   /* v0.73: invasions of the current area (timers Area+0x18C.., rate +0x198, period +0x174.., group size +0x180..) */
        static const char *const iz[2][3] = { { "KLEIN", "MITTEL", "GROSS" }, { "SMALL", "MEDIUM", "BIG" } };
        BYTE *a = inv_area(); int k, hw3 = (w - 4 * s) / 3;
        if (a && rd(a + 0xAC, 4) && rd((void *)P32(a, 0xAC), 2)) wsprintfA(l, TR("INVASION: %s", "INVASION: %s"), (const char *)P32(a, 0xAC));
        else scpy(l, TR("INVASION (NUR IM SPIEL)", "INVASION (IN GAME ONLY)"));
        sect(x, &y, w, l);
        for (k = 0; k < 3; k++) {
            char b[40]; int bx = x + k * (hw3 + 2 * s);
            wsprintfA(b, TR("%s AUSLOESEN", "START %s"), iz[g_en][k]);
            if (button(bx, y, hw3, lh, b, a != 0)) g_req_inv = k + 1;
            if (a) {
                float t = PF(a, 0x18C + k * 4), r = PF(a, 0x198), p = PF(a, 0x174 + k * 4);
                if (p <= 0) scpy(b, TR("NIE VON SELBST", "NEVER BY ITSELF"));
                else if (t > 0 && r > 0) wsprintfA(b, TR("IN %d S, ~%d MONSTER", "IN %d S, ~%d MONSTERS"), (int)(t / r), (int)PF(a, 0x180 + k * 4));
                else wsprintfA(b, TR("PAUSIERT, ~%d MONSTER", "PAUSED, ~%d MONSTERS"), (int)PF(a, 0x180 + k * 4));
                text(bx, y + lh + 2 * s, b, 0xFF909090);
            }
        }
        y += 2 * lh + 6 * s;
    }
    {   /* v0.74: lairs */
        int n, bw = 4 * 6 * s, bb = 12 * 6 * s;
        sect(x, &y, w, TR("LAIRS", "LAIRS"));
        n = toggle(x, y, w, TR("NEUE LAIRS TROTZ STADT", "NEW LAIRS DESPITE TOWN"), cfg.lairnb);
        if (n != cfg.lairnb) { cfg.lairnb = n; ini_set("Difficulty", "LairsIgnoreTown", n); } y += lh + 3 * s;
        n = g_U ? lair_types() : 0; if (g_lsel >= n) g_lsel = 0;
        if (button(x, y, bw, lh, "<", n > 1)) g_lsel = (g_lsel + n - 1) % n;
        text(x + bw + 3 * s, y + 2 * s, n ? lair_name(g_lsel) : TR("(NUR IM SPIEL)", "(IN GAME ONLY)"), 0xFFFFE0A0);
        if (button(x + w - bb - 2 * s - bw, y, bw, lh, ">", n > 1)) g_lsel = (g_lsel + 1) % n;
        if (button(x + w - bb, y, bb, lh, TR("HIER BAUEN", "BUILD HERE"), n > 0)) g_req_lair = g_lsel + 1;
        y += lh + 4 * s;
        wsprintfA(l, TR("LAIR-TEMPO (BAU + PRODUKTION): x%d.%d", "LAIR SPEED (BUILD + PRODUCTION): x%d.%d"), lt_f[cfg.lairsp] / 100, lt_f[cfg.lairsp] % 100 / 10);
        text(x, y, l, cfg.lairsp ? 0xFFFFFFFF : 0xFFA0A0A0); y += lh;
        cfg.lairsp = slider(1073741824, x + 3 * s, y + 3 * s, w - 6 * s, NLT, cfg.lairsp);
    }
}
static void tab_extra(int x, int y, int w, int ingame)
{
    sect_profiles(x, &y, w);
    sect_stats(x, &y, w, ingame);
}
#define NTABS 10
static void ui(void)
{
    char l[96]; int s = g_s, pad = 5 * s, lh = 10 * s, w = 72 * 6 * s + 2 * pad, cw = w - 2 * pad, hh = lh + 2 * pad, th = lh + 4 * s, h, x0, y0, y, yc, ch, xa, t, ingame, dragw;
    static int prevbtn, dragdx, dragdy, prevtab;
    static const char *const tabl[2][NTABS] = { { "DRACHE", "KAMPF", "ZIEL", "BUFFS", "WELT", "GEGNER", "SCHWIERIG", "ZAUBER", "TASTEN", "EXTRA" }, { "DRAGON", "COMBAT", "TARGET", "BUFFS", "WORLD", "SPAWN", "DIFFICULTY", "SPELLS", "KEYS", "EXTRA" } };
    const char *const *tabs = tabl[g_en];
    g_click = g_mousemode && g_btn && !prevbtn && !g_drag; prevbtn = g_btn;
    ingame = g_U != 0;
    ch = 34 * lh;                                   /* content height (fixed, same for all tabs) */
    h = hh + 3 * s + th + 6 * s + ch + 4 * s + lh + pad;

    x0 = cfg.x < 0 ? 10 * s : cfg.x;
    y0 = cfg.y < 0 ? g_uh / 8 : cfg.y;
    if (g_drag == 64) { x0 = g_ux - dragdx; y0 = g_uy - dragdy; }
    if (x0 > g_uw - w) x0 = g_uw - w; if (x0 < 0) x0 = 0;
    if (y0 > g_uh - h) y0 = g_uh - h; if (y0 < 0) y0 = 0;
    xa = x0 + pad;

    /* header: title, zoom (- 80% +), drag */
    rect((float)x0, (float)y0, (float)w, (float)h, 0xC0000000);
    rect((float)x0, (float)y0, (float)w, (float)hh, g_drag == 64 ? 0xD0602020 : 0xC0301818);
    y = y0 + pad;
    text(xa, y, "ROAR TRAINER", 0xFFFF7040); text(xa + 13 * 6 * s, y, "V" ROAR_VER, 0xFF909090);
    { int bw = 3 * 6 * s + 2 * s, bp = x0 + w - pad - bw, bm = bp - 2 * s - 4 * 6 * s - 2 * s - bw;
      if (button(bp, y0 + s * 2, bw, hh - 4 * s, "+", cfg.pct < 200)) { cfg.pct += 10; ini_set("Overlay", "Percent", cfg.pct); }
      wsprintfA(l, "%d%%", cfg.pct); text(bm + bw + 2 * s + (4 * 6 * s - slen(l) * 6 * s) / 2, y, l, 0xFFC0C0C0);
      if (button(bm, y0 + s * 2, bw, hh - 4 * s, "-", cfg.pct > 40)) { cfg.pct -= 10; ini_set("Overlay", "Percent", cfg.pct); }
      text(bm - 5 * 6 * s, y, "ZOOM", 0xFF909090);
      { int bl = bm - 5 * 6 * s - 4 * s - bw - 6 * s;   /* language DE/EN */
        if (button(bl, y0 + s * 2, bw + 6 * s, hh - 4 * s, g_en ? "EN" : "DE", 1)) { g_en = !g_en; ini_set("Overlay", "Language", g_en); }
        { int bd = bl - 2 * s - (bw + 6 * s);   /* v0.50: debug page */
          if (button(bd, y0 + s * 2, bw + 6 * s, hh - 4 * s, "DBG", 1)) { if (cfg.tab == NTABS) cfg.tab = prevtab; else { prevtab = cfg.tab; cfg.tab = NTABS; g_capture = -1; } ini_set("Overlay", "Tab", cfg.tab); }
          dragw = bd - 2 * s - x0; } } }
    if (g_mousemode && g_btn && !g_drag && g_ux >= x0 && g_ux < x0 + dragw && g_uy >= y0 && g_uy < y0 + hh)
        { g_drag = 64; dragdx = g_ux - x0; dragdy = g_uy - y0; }
    y = y0 + hh + 3 * s;

    /* tabs */
    if (cfg.tab < 0 || cfg.tab > NTABS) cfg.tab = 0;
    {   /* v0.63: menu 64 chars wide, tab width follows the label, gap 6 px */
      int gap = 6 * s, nch = 0, extra, tx = xa;
      for (t = 0; t < NTABS; t++) nch += slen(tabs[t]);
      extra = cw - (NTABS - 1) * gap - nch * 6 * s;
      if (extra < NTABS * 2 * s) { gap = (cw - nch * 6 * s - NTABS * 2 * s) / (NTABS - 1); if (gap < s) gap = s; extra = cw - (NTABS - 1) * gap - nch * 6 * s; }   /* v0.71: 10 tabs */
      for (t = 0; t < NTABS; t++) {
        int tw = slen(tabs[t]) * 6 * s + (t == NTABS - 1 ? xa + cw - tx - slen(tabs[t]) * 6 * s : extra / NTABS), over = hit(tx, y, tw, th);
        rect((float)tx, (float)y, (float)tw, (float)th, t == cfg.tab ? 0xF0A05A20 : over ? 0xC0604020 : 0xA0302010);
        text(tx + (tw - slen(tabs[t]) * 6 * s) / 2, y + (th - 7 * s) / 2, tabs[t], t == cfg.tab ? 0xFFFFFFFF : 0xFFFFE0A0);
        if (over && g_click && t != cfg.tab) { cfg.tab = t; ini_set("Overlay", "Tab", t); if (t != 8) g_capture = -1; }   /* 8 = KEYS (v0.72) */
        tx += tw + gap;
      } }
    rect((float)xa, (float)(y + th), (float)cw, (float)s, 0xFFA05A20);
    yc = y + th + 6 * s;

    switch (cfg.tab) {
    case 0: tab_player(xa, yc, cw, ingame); break;
    case 1: tab_fight(xa, yc, cw); break;
    case 2: tab_target(xa, yc, cw, ingame); break;
    case 3: tab_buffs(xa, yc, cw, ingame); break;
    case 4: tab_world(xa, yc, cw, ingame); break;
    case 5: tab_foes(xa, yc, cw, ch, ingame); break;
    case 6: tab_diff(xa, yc, cw); break;
    case 7: spell_menu(xa, yc, cw, ch); break;
    case 8: key_menu(xa, yc, cw, ch); break;
    case 9: tab_extra(xa, yc, cw, ingame); break;
    case NTABS: tab_debug(xa, yc, cw); break;
    }

    /* footer: message or hint */
    y = y0 + h - pad - lh + 2 * s;
    rect((float)xa, (float)(y - 4 * s), (float)cw, (float)s, 0x40FFFFFF);
    if (g_msgt > 0) { g_msgt--; text(xa, y, g_msg, 0xFF80FF80); }
    else { char kn[16]; vk_label(cfg.key, kn); wsprintfA(l, TR("%s: SCHLIESSEN  -  KOPF ZIEHEN: VERSCHIEBEN", "%s: CLOSE  -  DRAG HEADER: MOVE"), kn); text(xa, y, l, 0xFF707070); }

    if (!g_btn && g_drag) {
        if (g_save & 1) ini_set("Cheats", "XpStep", cfg.xpstep);
        if (g_save & 2) ini_set("Cheats", "PointsStep", cfg.cpstep);
        if (g_save & 4) ini_set("Cheats", "TownFactor", cfg.townf);
        if (g_save & 8) ini_set("Cheats", "EnergyStep", cfg.enstep);
        if (g_save & 16) ini_set("Cheats", "AttackSpeed", cfg.atkf);
        if (g_save & 32) ini_set("Spawn", "Count", cfg.spn);
        if (g_save & 128) ini_set("Spawn", "Distance", cfg.spd);
        if (g_save & 8388608) ini_set("Spawn", "Level", cfg.spl);
        if (g_save & DIF_BITS) diff_save();
        if (g_save & 1073741824) ini_set("Difficulty", "LairSpeed", cfg.lairsp);
        if (g_save & 256) ini_set("AutoTarget", "Range", cfg.aimrng);
        if (g_save & 512) ini_set("AutoTarget", "NearRadius", cfg.aimnear);
        if (g_save & 1024) ini_set("AutoTarget", "Angle", cfg.aimang);
        if (g_save & 2048) ini_set("AutoTarget", "MinDistance", cfg.aimmin);
        if (g_save & 4096) ini_set("Buffs", "Size", cfg.bufsz);
        if (g_save & 8192) ini_set("Combat", "BuffDuration", cfg.bmult);
        if (g_save & 16384) ini_set("Combat", "Damage", cfg.dmgm);
        if (g_save & 32768) ini_set("Combat", "Range", cfg.rngm);
        if (g_save & 65536) ini_set("Combat", "Area", cfg.splm);
        if (g_save & 131072) ini_set("Combat", "Radius", cfg.krad);
        if (g_save & 524288) ini_set("Cheats", "FlightSpeed", cfg.fly);
        if (g_save & 4194304) ini_set("Cheats", "ClimbSpeed", cfg.climb);
        if (g_drag == 64) { cfg.x = x0; cfg.y = y0; ini_set("Overlay", "X", x0); ini_set("Overlay", "Y", y0); }
        g_save = 0; g_drag = 0;
    }
    if (g_mousemode) { float k = g_k; g_k = 1; cursor(g_cx, g_cy); g_k = k; } else g_drag = 0;
}

/* --- overlay with saved render states ---------------------------------- */
static const DWORD rs_ids[] = { 7, 8, 14, 15, 19, 20, 22, 27, 28, 29, 52, 136, 137, 168, 171, 151 };
#define NRS (sizeof(rs_ids) / sizeof(rs_ids[0]))
static const DWORD rs_val[NRS] = { 0, 3, 0, 0, 5, 6, 1, 1, 0, 0, 0, 1, 0, 0xF, 1, 0 };
static const DWORD ts_ids[] = { 1, 2, 4, 5 };
static const DWORD ts_val[] = { 2, 0, 2, 0 };

static void draw_overlay(void *dev)
{
    DWORD rs_old[NRS], ts_old[4], ts1c, ts1a, vs, ps = 0, vpo[6], vpf[6]; void *tex = 0; unsigned i; int vpok;
    g_dev = dev;
    if (((PFN_v)VT(dev)[D_BeginScene])(dev) < 0) return;
    vpok = ((PFN_vp)VT(dev)[D_GetViewport])(dev, vpo) >= 0;
    vpf[0] = vpf[1] = 0; vpf[2] = g_gw; vpf[3] = g_gh; ((float *)vpf)[4] = 0; ((float *)vpf)[5] = 1;
    ((PFN_vp)VT(dev)[D_SetViewport])(dev, vpf);
    for (i = 0; i < NRS; i++) ((PFN_up)VT(dev)[D_GetRenderState])(dev, rs_ids[i], &rs_old[i]);
    for (i = 0; i < 4; i++) ((PFN_uup)VT(dev)[D_GetTSS])(dev, 0, ts_ids[i], &ts_old[i]);
    ((PFN_uup)VT(dev)[D_GetTSS])(dev, 1, 1, &ts1c); ((PFN_uup)VT(dev)[D_GetTSS])(dev, 1, 4, &ts1a);
    ((PFN_upp)VT(dev)[D_GetTexture])(dev, 0, &tex);
    ((PFN_p)VT(dev)[D_GetVertexShader])(dev, &vs);
    ((PFN_p)VT(dev)[D_GetPixelShader])(dev, &ps);

    for (i = 0; i < NRS; i++) ((PFN_uu)VT(dev)[D_SetRenderState])(dev, rs_ids[i], rs_val[i]);
    for (i = 0; i < 4; i++) ((PFN_uuu)VT(dev)[D_SetTSS])(dev, 0, ts_ids[i], ts_val[i]);
    ((PFN_uuu)VT(dev)[D_SetTSS])(dev, 1, 1, 1); ((PFN_uuu)VT(dev)[D_SetTSS])(dev, 1, 4, 1);
    ((PFN_upv)VT(dev)[D_SetTexture])(dev, 0, 0);
    ((PFN_u)VT(dev)[D_SetPixelShader])(dev, 0);
    ((PFN_u)VT(dev)[D_SetVertexShader])(dev, 0x44 /*XYZRHW|DIFFUSE*/);

    g_s = cfg.scale > 0 ? cfg.scale : (g_gh + 240) / 480; if (g_s < 1) g_s = 1;
    if (cfg.buff && g_U) { g_k = buf_pct[cfg.bufsz] / 100.0f; g_uw = (int)(g_gw / g_k); g_uh = (int)(g_gh / g_k); buff_hud(); }
    g_k = cfg.pct / 100.0f; g_uw = (int)(g_gw / g_k); g_uh = (int)(g_gh / g_k); g_ux = (int)(g_cx / g_k); g_uy = (int)(g_cy / g_k);
    if (cfg.visible) ui();
    flush();

    for (i = 0; i < NRS; i++) ((PFN_uu)VT(dev)[D_SetRenderState])(dev, rs_ids[i], rs_old[i]);
    for (i = 0; i < 4; i++) ((PFN_uuu)VT(dev)[D_SetTSS])(dev, 0, ts_ids[i], ts_old[i]);
    ((PFN_uuu)VT(dev)[D_SetTSS])(dev, 1, 1, ts1c); ((PFN_uuu)VT(dev)[D_SetTSS])(dev, 1, 4, ts1a);
    ((PFN_upv)VT(dev)[D_SetTexture])(dev, 0, tex);
    if (tex) ((PFN_v)VT(tex)[D_Release])(tex);
    ((PFN_u)VT(dev)[D_SetPixelShader])(dev, ps);
    ((PFN_u)VT(dev)[D_SetVertexShader])(dev, vs);
    if (vpok) ((PFN_vp)VT(dev)[D_SetViewport])(dev, vpo);
    ((PFN_v)VT(dev)[D_EndScene])(dev);
}

static void game_size(void)   /* logical game resolution from the renderer */
{
    BYTE *r;
    if (!g_app || !rd(g_app + 8, 4) || !(r = (BYTE *)P32(g_app, 8)) || !rd(r + 0x514, 8)) return;
    if ((int)P32(r, 0x514) >= 320 && (int)P32(r, 0x518) >= 200) { g_gw = (int)P32(r, 0x514); g_gh = (int)P32(r, 0x518); }
}

static void poll_keys(void)
{
    DWORD pid = 0; int d;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid != GetCurrentProcessId()) { g_kd = 0; return; }
    d = (GetAsyncKeyState(cfg.key) & 0x8000) != 0;
    if (d && !g_kd) {
        cfg.visible = !cfg.visible; g_mousemode = cfg.visible; g_capture = -1;
        if (g_mousemode) { DIMOUSE ms; int vi;
            init_input();
            vi = g_mouse ? vt_idx(g_mouse) : -1;
            g_cx = g_gw / 2; g_cy = g_gh / 2; g_accx = g_accy = 0;
            if (vi >= 0) { ((PFN_v)VT(g_mouse)[7])(g_mouse); g_divt[vi].st(g_mouse, sizeof(ms), &ms); }
        }
    }
    g_kd = d;
}

/* ======================================================================= */
/* D3D chain                                                                 */
/* ======================================================================= */
typedef HRESULT (WINAPI *PFN_Present)(void*, const void*, const void*, HWND, const void*);
typedef HRESULT (WINAPI *PFN_CreateDevice)(void*, UINT, DWORD, HWND, DWORD, void*, void**);
typedef void *(WINAPI *PFN_Create8)(UINT);
static PFN_Present o_Present; static void **g_devvt;
static PFN_CreateDevice o_CreateDevice; static void **g_d3dvt;
static PFN_Create8 o_Create8;

/* like script RotatePlayer (0x490880): unit 0x416AD0(degrees), matrix 0x4AEB50(rad), entity 0x440AE0(0, &m), camera 0x43AEB0(0) */
static void rotate_player(float deg)
{
    float m[16];
    ((PFN_tF)0x416AD0)(g_U, deg);
    ((void (__thiscall *)(void*, float))0x4AEB50)(m, deg * 0.0174532924f);
    ((void (__thiscall *)(void*, void*, void*))0x440AE0)(g_E, 0, m);
    if (rd(g_app + 0x34, 4) && P32(g_app, 0x34)) ((void (__thiscall *)(void*, int))0x43AEB0)((void *)P32(g_app, 0x34), 0);
}
/* like script GiveSpell (0x48E360): build the string in an argument slot (0x4A7DA0), U::GiveSpell 0x41E5F0 frees it */
static void give_spell(void *unit, const char *name)
{
    __asm__ volatile(
        "subl $8, %%esp\n\t"
        "movl %%esp, %%ecx\n\t"
        "pushl %1\n\t"
        "movl $0x4A7DA0, %%eax\n\t"
        "call *%%eax\n\t"
        "movl %0, %%ecx\n\t"
        "movl $0x41E5F0, %%eax\n\t"
        "call *%%eax\n\t"
        : : "S"(unit), "D"(name) : "eax", "ecx", "edx", "memory", "cc");
    if (rd(g_app + 0x5C, 4) && P32(g_app, 0x5C)) ((void (__thiscall *)(void*, const char*))0x4F2180)((void *)P32(g_app, 0x5C), name);
}

static void do_requests(void)   /* call game functions outside of Begin/EndScene */
{
    char a[24];
    combat_requests();
    if (g_req_areatp) {   /* v0.51: like script TeleportPlayerToArea 0x48E900: App::0x46A5A0(name, 1) queues the change (frame update 0x46CEF5 -> World::0x51CE20) */
        int k = g_req_areatp - 1; BYTE *wd, **ga; const char *an; int na;
        g_req_areatp = 0;
        if (find_player() && g_app && rd(g_app + 0xD8, 0xC) && (int)P32(g_app, 0xDC) <= 0 && (wd = (BYTE *)P32(g_app, 0x1C)) && rd(wd + 0x38, 0x28)
            && P32(wd, 0x38) && (na = (int)P32(wd, 0x50)) > k && na < 256 && (ga = (BYTE **)P32(wd, 0x5C)) && rd(ga, na * 4)
            && ga[k] && rd(ga[k] + 0xAC, 4) && (an = (const char *)P32(ga[k], 0xAC)) && rd(an, 1) && *an) {
            ((void (__thiscall *)(void*, const char*, int))0x46A5A0)(g_app, an, 1);
            wsprintfA(g_msg, TR("REISE NACH %.20s", "TRAVEL TO %.20s"), an); g_msgt = 180;
            { char b[64]; wsprintfA(b, "Reise: %.40s", an); dlogw(b); }
        } else { scpy(g_msg, TR("REISE GERADE NICHT MOEGLICH", "TRAVEL NOT POSSIBLE NOW")); g_msgt = 180; }
    }
    if (g_req_town) {
        int r = g_req_town; BYTE *t;
        g_req_town = 0;
        if (find_player() && (t = cur_town())) {
            int L = (int)P32(t, 4), mx = town_max(t);
            if (r == 3) {   /* v0.49: downgrade = level-1 + building sync 0x51E3C0, energy at the start of the new level */
                if (L < 2) { scpy(g_msg, TR("KEIN DOWNGRADE MOEGLICH", "NO DOWNGRADE POSSIBLE")); g_msgt = 180; }
                else if (((char (__thiscall *)(void*, int))0x51EAF0)(t, -1)) { int n2 = (int)P32(t, 4) - 1; P32(t, 0x14) = 300 * n2 * n2;
                    wsprintfA(g_msg, TR("STADT AUF STUFE %d", "TOWN AT LEVEL %d"), (int)P32(t, 4)); g_msgt = 180;
                    { char b[64]; wsprintfA(b, "Stadt: Downgrade %d -> %d", L, (int)P32(t, 4)); dlogw(b); } }
                else { scpy(g_msg, TR("DOWNGRADE FEHLGESCHLAGEN", "DOWNGRADE FAILED")); g_msgt = 180; }
            }
            else if (L < 1 || L >= mx) { scpy(g_msg, TR("KEIN UPGRADE MOEGLICH", "NO UPGRADE POSSIBLE")); g_msgt = 180; }
            else if (r == 1) { if ((int)P32(t, 0x14) < 300 * L * L) P32(t, 0x14) = 300 * L * L;
                wsprintfA(g_msg, TR("ENERGIE FUER STUFE %d VOLL", "ENERGY FOR LEVEL %d FULL"), L + 1); g_msgt = 180; }
            else if (((char (__thiscall *)(void*, int))0x51EAF0)(t, 1)) { wsprintfA(g_msg, TR("STADT AUF STUFE %d", "TOWN AT LEVEL %d"), (int)P32(t, 4)); g_msgt = 180; }
            else { scpy(g_msg, TR("UPGRADE FEHLGESCHLAGEN", "UPGRADE FAILED")); g_msgt = 180; }
        }
    }
    if (g_req_en) {   /* like soul delivery (original AddEnergy, without factor) */
        int v = g_req_en; g_req_en = 0;
        if (find_player() && cur_town()) { ((PFN_AE)0x513350)(g_aobj, (float)v); fmt_num(a, v); wsprintfA(g_msg, TR("%s STADT-ENERGIE HINZUGEFUEGT", "%s TOWN ENERGY ADDED"), a); g_msgt = 180; }
    }
    if (g_req_spawn) {   /* 0x522FE0([App+0x44], name, kind, pos) - like console CreateMonster; height 0 like Populate */
        static const float dx[16] = { 1, .924f, .707f, .383f, 0, -.383f, -.707f, -.924f, -1, -.924f, -.707f, -.383f, 0, .383f, .707f, .924f };
        int n = g_req_spawn, i, ok = 0, a0 = (int)(GetTickCount() & 15); FOE fc = foes[cfg.foe]; const FOE *f = &fc; BYTE *mgr, *cs = g_copy_src;
        char cn[48]; float xpt = cfg.spl > 0 ? (float)(cfg.spl * cfg.spl * 500) : 0.0f;   /* v0.70: level L+1 needs L*L*500 XP */
        g_req_spawn = 0; g_copy_src = 0;
        if (cs) {                                   /* v0.70: copy the target: same type and side, same XP (= level) */
            const char *q; int k;
            if (!ent_ok(cs) || !(q = ent_name(cs)) || q[0] == '?') { scpy(g_msg, TR("ZIEL NICHT KOPIERBAR", "TARGET CANNOT BE COPIED")); g_msgt = 180; n = 0; }
            else { for (k = 0; k < 47 && q[k]; k++) cn[k] = q[k]; cn[k] = 0;
              fc.name = cn; fc.art = (int)P32(cs, 0x120); if (fc.art < 2 || fc.art > 4) fc.art = 3;
            xpt = ent_level(cs) ? PF((BYTE *)P32(cs, 0xC4), 0xE40) : 0.0f; }
        }
        if (n <= 0) ;
        else if (find_player() && rd(g_app + 0x44, 4) && (mgr = (BYTE *)P32(g_app, 0x44)) && (cs || foe_check(cfg.foe) > 0)) {
            float px = PF(g_E, 0x144), py = PF(g_E, 0x148), r = (float)spd_d[cfg.spd];
            for (i = 0; i < n; i++) {
                int d = (a0 + i * 16 / (n < 16 ? n : 16)) & 15; float rr = r * (i < 16 ? 1.0f : 1.4f), p[3]; BYTE *e;
                p[0] = px + dx[d] * rr; p[1] = py + dx[(d + 12) & 15] * rr; p[2] = 0;
                e = ((BYTE *(__thiscall *)(void*, const char*, int, float*))0x522FE0)(mgr, f->name, f->art, p);
                if (e) { ok++; if (xpt > 0) ent_xpto(e, xpt); }
                if (i == 0) { char b[160]; wsprintfA(b, "Spawn %s art=%d: spieler x=%d y=%d z=%d -> e=%08X z=%d", f->name, f->art, (int)px, (int)py, (int)PF(g_E, 0x14C),
                    (DWORD)e, e && rd(e + 0x14C, 4) ? (int)PF(e, 0x14C) : -9999); dlogw(b); }
            }
            if (cs) wsprintfA(g_msg, TR("%d X %s KOPIERT", "%d X %s COPIED"), ok, f->name);
            else wsprintfA(g_msg, TR("%d X %s ERZEUGT (STUFE %d)", "%d X %s SPAWNED (LEVEL %d)"), ok, f->name, cfg.spl + 1);
            g_msgt = 180;
        } else { scpy(g_msg, TR("SPAWNEN NICHT MOEGLICH", "SPAWN NOT POSSIBLE")); g_msgt = 180; }
    }
    if (g_req_lair) {   /* v0.74 */
        int k = g_req_lair - 1; g_req_lair = 0;
        if (lair_build(k)) wsprintfA(g_msg, TR("LAIR %s GEBAUT", "LAIR %s BUILT"), lair_name(k)); else scpy(g_msg, TR("LAIR BAUEN NICHT MOEGLICH", "CANNOT BUILD LAIR"));
        g_msgt = 180;
    }
    if (g_req_inv) {   /* v0.73 */
        int k = g_req_inv - 1, r = inv_start(k); static const char *const iz[2][3] = { { "KLEINE", "MITTLERE", "GROSSE" }, { "SMALL", "MEDIUM", "BIG" } };
        g_req_inv = 0;
        if (r < 0) scpy(g_msg, TR("INVASION NICHT MOEGLICH", "INVASION NOT POSSIBLE"));
        else if (r) wsprintfA(g_msg, TR("%s INVASION GESTARTET", "%s INVASION STARTED"), iz[g_en][k]);
        else wsprintfA(g_msg, TR("%s INVASION (NACHBARN OHNE LAIRS?)", "%s INVASION (NEIGHBOURS WITHOUT LAIRS?)"), iz[g_en][k]);
        g_msgt = 180;
    }
    if (g_req_xp) {
        if (find_player() && g_E) { G_ADDXP(g_E, (float)g_req_xp); fmt_num(a, g_req_xp); wsprintfA(g_msg, TR("%s XP HINZUGEFUEGT", "%s XP ADDED"), a); g_msgt = 180; }
        g_req_xp = 0;
    }
    if (g_req_cp) {
        if (find_player()) { G_SETCP(g_P, G_GETCP(g_P) + g_req_cp); wsprintfA(g_msg, TR("%d SKILLPUNKTE HINZUGEFUEGT", "%d SKILL POINTS ADDED"), g_req_cp); g_msgt = 180; }
        g_req_cp = 0;
    }
    if (g_req_spell_tab >= 0) {
        int t = g_req_spell_tab, i = g_req_spell_idx; g_req_spell_tab = -1;
        if (find_player() && i < sp_tabs[t].n) {
            char b2[80], nm[24]; int k; const char *name = sp_tabs[t].list[i].name;
            for (k = 0; k < 20 && name[k]; k++) nm[k] = name[k]; nm[k] = 0;
            if (!g_req_spell_del) {
                wsprintfA(b2, "GiveSpell %s", name); dlogw(b2);
                give_spell(g_U, name);
                wsprintfA(g_msg, TR("ZAUBER %s GEGEBEN", "SPELL %s GIVEN"), nm);
            } else if (spell_remove(name)) {
                wsprintfA(b2, "RemoveSpell %s", name); dlogw(b2);
                wsprintfA(g_msg, TR("ZAUBER %s ENTFERNT", "SPELL %s REMOVED"), nm);
            } else wsprintfA(g_msg, TR("ERST AUS ZAUBERPLATZ NEHMEN", "REMOVE FROM SPELL SLOT FIRST"));
            g_msgt = 180;
        }
    }
    if (g_req_save) {
        int k = g_req_save - 1; const char *ar;
        g_req_save = 0;
        if (find_player() && (ar = cur_area())) {
            int i; for (i = 0; i < 47 && ar[i]; i++) g_slot[k].area[i] = ar[i]; g_slot[k].area[i] = 0;
            g_slot[k].aobj = g_aobj; g_slot[k].x = PF(g_E, 0x144); g_slot[k].y = PF(g_E, 0x148);
            { BYTE *mv = (BYTE *)P32(g_U, 0xF88); g_slot[k].hasHead = mv && rd(mv + 0x110, 4);
              if (g_slot[k].hasHead) g_slot[k].head = PF(mv, 0x110);
              { char b2[96]; wsprintfA(b2, "Slot %d: x=%d y=%d blick=%d", k + 1, (int)g_slot[k].x, (int)g_slot[k].y, (int)g_slot[k].head); dlogw(b2); } }
            wsprintfA(g_msg, TR("POSITION %d GESPEICHERT", "POSITION %d SAVED"), k + 1); g_msgt = 180;
        }
    }
    if (g_req_load) {
        int k = g_req_load - 1; const char *ar;
        g_req_load = 0;
        if (find_player() && (ar = cur_area()) && slot_ok(k, ar)) {
            G_TELEPORT(g_U, g_slot[k].x, g_slot[k].y);
            if (g_slot[k].hasHead) rotate_player(g_slot[k].head);
            wsprintfA(g_msg, TR("POSITION %d GELADEN", "POSITION %d LOADED"), k + 1); g_msgt = 180;
        }
    }
    { int k; static const char *const nml[2][4] = { { "", "ROTER", "GRUENER", "BLAUER" }, { "", "RED", "GREEN", "BLUE" } }; const char *const *nm = nml[g_en];
      for (k = 1; k <= 3; k++) if (g_req_st[k]) {
          int n = g_req_st[k]; g_req_st[k] = 0;
          if (n > 50) n = 50;
          if (find_player()) { int i; for (i = 0; i < n; i++) G_ADDSTONE(g_P, k);
              wsprintfA(g_msg, n == 1 ? TR("%d %s KRISTALL HINZUGEFUEGT", "%d %s CRYSTAL ADDED") : TR("%d %s KRISTALLE HINZUGEFUEGT", "%d %s CRYSTALS ADDED"), n, nm[k]); g_msgt = 180; }
      } }
}

static HRESULT WINAPI hk_Present(void *dev, const void *a, const void *b, HWND w, const void *r)
{
    static int first = 1;
    if (first) { first = 0; logw("Present-Hook aktiv"); }
    if (find_player()) { static BYTE *lastU; if (g_U != lastU) { char b[96]; lastU = g_U;
        wsprintfA(b, "Spieler: P=%08X U=%08X E=%08X H=%08X", (DWORD)g_P, (DWORD)g_U, (DWORD)g_E, (DWORD)g_H); dlogw(b); } }
    dsm_frame();
    apply_cheats();
    slots_check();
    game_size();
    poll_keys();
    km_capture_poll(); if (g_capblock > 0) g_capblock--;
    if (g_mousemode) read_mouse();
    if (cfg.visible || (cfg.buff && buff_active())) draw_overlay(dev);
    do_requests();
    return o_Present(dev, a, b, w, r);
}

static HRESULT WINAPI hk_CreateDevice(void *d3d, UINT ad, DWORD type, HWND wnd, DWORD flags, void *pp, void **out)
{
    HRESULT hr; DWORD *p = (DWORD *)pp; char buf[96];
    /* remove our own Present hook first so that a predecessor (dragon_gfx) does not chain onto us */
    if (g_devvt && g_devvt[15] == (void *)hk_Present && o_Present) set_slot(&g_devvt[15], (void *)o_Present);
    hr = o_CreateDevice(d3d, ad, type, wnd, flags, pp, out);
    if (hr >= 0 && out && *out) {
        void *old;
        g_hwnd = p[6] ? (HWND)p[6] : wnd;
        g_devvt = VT(*out);
        if ((old = hook_slot(g_devvt, 15, (void *)hk_Present))) o_Present = (PFN_Present)old;
    }
    wsprintfA(buf, "CreateDevice hr=0x%08X", hr); logw(buf);
    return hr;
}

static void *WINAPI my_Create8(UINT sdk)
{
    void *d3d, *old;
    if (g_d3dvt && g_d3dvt[15] == (void *)hk_CreateDevice && o_CreateDevice) set_slot(&g_d3dvt[15], (void *)o_CreateDevice);
    d3d = o_Create8(sdk);
    if (d3d) {
        g_d3dvt = VT(d3d);
        if ((old = hook_slot(g_d3dvt, 15, (void *)hk_CreateDevice))) { o_CreateDevice = (PFN_CreateDevice)old; logw("CreateDevice-Hook aktiv"); }
    }
    return d3d;
}

#define IAT_D3DCREATE8 0x61B334
static void hook_iat(void)
{
    void **slot = (void **)IAT_D3DCREATE8; char buf[96];
    if (!rd(slot, 4)) { logw("FEHLER: IAT nicht lesbar"); return; }
    wsprintfA(buf, "IAT Direct3DCreate8 = 0x%08X", (DWORD)*slot); logw(buf);
    if ((DWORD)*slot < 0x00300000) { logw("FEHLER: IAT noch nicht aufgeloest"); return; }
    o_Create8 = (PFN_Create8)*slot;
    set_slot(slot, (void *)my_Create8);
}

BOOL WINAPI DllMain(HMODULE h, DWORD reason, void *r)
{
    (void)r;
    if (reason == 1) { g_self = h; init_paths(); hook_iat(); hook_iat_di(); patch_energy(); patch_aim(); patch_reserve(); patch_climb(); patch_rapid(); patch_dmg(); patch_killxp(); patch_kills(); }
    return 1;
}
