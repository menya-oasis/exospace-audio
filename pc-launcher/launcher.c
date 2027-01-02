// ExoSpace PC launcher: while the ExoSpace window is open, Windows plays into VB-CABLE ("CABLE Input");
// the page takes "CABLE Output", adds the space and plays it on the real DAC. When the window closes, the
// Windows output goes back to the device it was on before.
//
// Safety: the device to go back to is written to a file before anything is switched, and a RunOnce entry
// is set, so after a crash of this program, or a power cut / restart while it runs, the next start (or the
// next sign-in) puts the output back.
//
// Built without the Windows SDK or a C runtime (clang + lld-link, see build.sh), so everything it uses is
// declared here. The default device is set through IPolicyConfig, the interface Windows' own sound panel
// uses (not documented, used the same way by EarTrumpet / SoundSwitch since Windows 7).

typedef __WCHAR_TYPE__ WCHAR;
typedef unsigned int UINT, DWORD;
typedef int BOOL, HRESULT;
typedef unsigned short WORD, USHORT;
typedef unsigned char BYTE;
typedef void *HANDLE, *HWND, *HKEY, *HINSTANCE;
typedef unsigned long long SIZE_T;
typedef struct { DWORD a; WORD b, c; BYTE d[8]; } GUID;
typedef struct { GUID fmtid; DWORD pid; } PROPERTYKEY;
typedef struct { USHORT vt; WORD r1, r2, r3; union { WCHAR *pwsz; unsigned long long pad[2]; } u; } PROPVARIANT;
typedef struct { DWORD cb; WCHAR *lpReserved, *lpDesktop, *lpTitle; DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
  WORD wShowWindow, cbReserved2; BYTE *lpReserved2; HANDLE hStdInput, hStdOutput, hStdError; } STARTUPINFOW;
typedef struct { HANDLE hProcess, hThread; DWORD dwProcessId, dwThreadId; } PROCESS_INFORMATION;
_Static_assert(sizeof(STARTUPINFOW) == 104 && sizeof(PROCESS_INFORMATION) == 24 && sizeof(PROPVARIANT) == 24 && sizeof(WCHAR) == 2, "layout");

#define IMP __declspec(dllimport)
IMP HRESULT CoInitializeEx(void *, DWORD);
IMP HRESULT CoCreateInstance(const GUID *, void *, DWORD, const GUID *, void **);
IMP void CoTaskMemFree(void *);
IMP HRESULT PropVariantClear(PROPVARIANT *);
IMP int MessageBoxW(HWND, const WCHAR *, const WCHAR *, UINT);
IMP HINSTANCE ShellExecuteW(HWND, const WCHAR *, const WCHAR *, const WCHAR *, const WCHAR *, int);
IMP WCHAR *GetCommandLineW(void);
IMP DWORD ExpandEnvironmentStringsW(const WCHAR *, WCHAR *, DWORD);
IMP DWORD GetFileAttributesW(const WCHAR *);
IMP BOOL CreateDirectoryW(const WCHAR *, void *);
IMP HANDLE CreateFileW(const WCHAR *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
IMP BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
IMP BOOL WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
IMP BOOL FlushFileBuffers(HANDLE);
IMP BOOL CloseHandle(HANDLE);
IMP BOOL DeleteFileW(const WCHAR *);
IMP HANDLE CreateMutexW(void *, BOOL, const WCHAR *);
IMP DWORD GetLastError(void);
IMP DWORD GetModuleFileNameW(HANDLE, WCHAR *, DWORD);
IMP BOOL CreateProcessW(const WCHAR *, WCHAR *, void *, void *, BOOL, DWORD, void *, const WCHAR *, STARTUPINFOW *, PROCESS_INFORMATION *);
IMP DWORD WaitForSingleObject(HANDLE, DWORD);
IMP void ExitProcess(UINT);
IMP int RegCreateKeyExW(HKEY, const WCHAR *, DWORD, WCHAR *, DWORD, DWORD, void *, HKEY *, DWORD *);
IMP int RegSetValueExW(HKEY, const WCHAR *, DWORD, DWORD, const BYTE *, DWORD);
IMP int RegDeleteValueW(HKEY, const WCHAR *);
IMP int RegCloseKey(HKEY);
IMP int RegOpenKeyExW(HKEY, const WCHAR *, DWORD, DWORD, HKEY *);
IMP int RegQueryValueExW(HKEY, const WCHAR *, DWORD *, DWORD *, BYTE *, DWORD *);
IMP BOOL EnumWindows(BOOL (*)(HWND, long long), long long);
IMP int GetWindowTextW(HWND, WCHAR *, int);
IMP BOOL IsWindowVisible(HWND);
IMP void Sleep(DWORD);

// no C runtime: the compiler may still emit calls to these
void *memset(void *d, int c, SIZE_T n) { BYTE *p = d; while (n--) *p++ = (BYTE)c; return d; }
void *memcpy(void *d, const void *s, SIZE_T n) { BYTE *p = d; const BYTE *q = s; while (n--) *p++ = *q++; return d; }
int _fltused = 0;

// ---- COM: the three interfaces used, as plain vtables ---------------------------------------------------------------
typedef struct { void **vt; } Obj;
#define CALL(o, i, T, ...) ((T)((Obj *)(o))->vt[i])((o), __VA_ARGS__)
#define REL(o) do { if (o) ((DWORD (*)(void *))((Obj *)(o))->vt[2])(o); } while (0)

static const GUID CLSID_MMDeviceEnumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static const GUID IID_IMMDeviceEnumerator = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static const GUID CLSID_PolicyConfigClient = { 0x870AF99C, 0x171D, 0x4F9E, { 0xAF, 0x0D, 0xE6, 0x3D, 0xF4, 0x0C, 0x2B, 0xC9 } };
static const GUID IID_IPolicyConfig = { 0xF8679F50, 0x850A, 0x41CF, { 0x9C, 0x72, 0x43, 0x0F, 0x29, 0x02, 0x90, 0xC8 } };
static const PROPERTYKEY PKEY_Device_FriendlyName = { { 0xA45C254E, 0xDF1C, 0x4EFD, { 0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0 } }, 14 };
// IMMDeviceEnumerator: 3 EnumAudioEndpoints, 4 GetDefaultAudioEndpoint, 5 GetDevice
// IMMDeviceCollection: 3 GetCount, 4 Item
// IMMDevice: 4 OpenPropertyStore, 5 GetId
// IPropertyStore: 5 GetValue
// IPolicyConfig (Windows 7 and later): 13 SetDefaultEndpoint(id, role)
typedef HRESULT (*EnumFn)(void *, int, DWORD, void **);
typedef HRESULT (*DefFn)(void *, int, int, void **);
typedef HRESULT (*CountFn)(void *, UINT *);
typedef HRESULT (*ItemFn)(void *, UINT, void **);
typedef HRESULT (*StoreFn)(void *, DWORD, void **);
typedef HRESULT (*IdFn)(void *, WCHAR **);
typedef HRESULT (*StateFn)(void *, DWORD *);
typedef HRESULT (*GetValFn)(void *, const PROPERTYKEY *, PROPVARIANT *);
typedef HRESULT (*SetDefFn)(void *, const WCHAR *, int);
// the DAC's Windows format (the "詳細" tab): IPolicyConfig 3 GetMixFormat, 4 GetDeviceFormat, 6 SetDeviceFormat;
// IMMDevice 3 Activate -> IAudioClient 7 IsFormatSupported (exclusive: what the DAC itself takes)
typedef HRESULT (*PcMixFn)(void *, const WCHAR *, void **);
typedef HRESULT (*PcGetFn)(void *, const WCHAR *, int, void **);
typedef HRESULT (*PcSetFn)(void *, const WCHAR *, void *, void *);
typedef HRESULT (*ActFn)(void *, const GUID *, DWORD, void *, void **);
typedef HRESULT (*GetDevFn)(void *, const WCHAR *, void **);
typedef HRESULT (*IsFmtFn)(void *, int, const void *, void **);
static const GUID IID_IAudioClient = { 0x1CB9AD4C, 0xDBFA, 0x4C32, { 0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2 } };

enum { eRender = 0, eConsole = 0, eMultimedia = 1, DEVICE_STATE_ACTIVE = 1, CLSCTX_ALL = 0x17, VT_LPWSTR = 31 };

// ---- small string helpers ---------------------------------------------------------------------------------------------
static int wlen(const WCHAR *s) { int n = 0; while (s && s[n]) n++; return n; }
static void wcpy(WCHAR *d, const WCHAR *s, int cap) { int i = 0; while (s && s[i] && i < cap - 1) { d[i] = s[i]; i++; } d[i] = 0; }
static void wcat(WCHAR *d, const WCHAR *s, int cap) { int n = wlen(d); wcpy(d + n, s, cap - n); }
static int weq(const WCHAR *a, const WCHAR *b) { if (!a || !b) return 0; while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int whas(const WCHAR *s, const WCHAR *f) {
  if (!s) return 0;
  for (; *s; s++) { int i = 0; while (f[i] && s[i] == f[i]) i++; if (!f[i]) return 1; }
  return 0;
}
// a device name into the page's address: UTF-8, then %XX for everything but letters and digits
static void urlenc(WCHAR *d, const WCHAR *s, int cap) {
  static const char hx[] = "0123456789ABCDEF"; int n = wlen(d);
  for (int i = 0; s && s[i] && n < cap - 13; i++) {
    unsigned c = s[i]; BYTE u[4]; int k = 0;
    if (c >= 0xD800 && c <= 0xDBFF && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) { c = 0x10000 + ((c - 0xD800) << 10) + (s[i + 1] - 0xDC00); i++; }
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) { d[n++] = (WCHAR)c; continue; }
    if (c < 0x80) u[k++] = (BYTE)c;
    else if (c < 0x800) { u[k++] = 0xC0 | (c >> 6); u[k++] = 0x80 | (c & 63); }
    else if (c < 0x10000) { u[k++] = 0xE0 | (c >> 12); u[k++] = 0x80 | ((c >> 6) & 63); u[k++] = 0x80 | (c & 63); }
    else { u[k++] = 0xF0 | (c >> 18); u[k++] = 0x80 | ((c >> 12) & 63); u[k++] = 0x80 | ((c >> 6) & 63); u[k++] = 0x80 | (c & 63); }
    for (int j = 0; j < k; j++) { d[n++] = '%'; d[n++] = hx[u[j] >> 4]; d[n++] = hx[u[j] & 15]; }
  }
  d[n] = 0;
}

// ---- files: %LOCALAPPDATA%\ExoSpacePC\ ---------------------------------------------------------------------------------
static WCHAR gDir[300], gRestore[340], gLast[340], gExe[300];
static void filePath(WCHAR *out, const WCHAR *name) { wcpy(out, gDir, 340); wcat(out, L"\\", 340); wcat(out, name, 340); }
static int fileWrite(const WCHAR *path, const WCHAR *a, const WCHAR *b) {   // "a\nb", UTF-16
  HANDLE h = CreateFileW(path, 0x40000000 /*GENERIC_WRITE*/, 0, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0);
  if (h == (HANDLE)-1) return 0;
  DWORD w; WCHAR nl = '\n';
  WriteFile(h, a, wlen(a) * 2, &w, 0); WriteFile(h, &nl, 2, &w, 0); if (b) WriteFile(h, b, wlen(b) * 2, &w, 0);
  FlushFileBuffers(h); CloseHandle(h); return 1;
}
static int fileRead(const WCHAR *path, WCHAR *a, WCHAR *b, int cap) {
  static WCHAR buf[2048]; HANDLE h = CreateFileW(path, 0x80000000 /*GENERIC_READ*/, 1, 0, 3 /*OPEN_EXISTING*/, 0x80, 0);
  if (h == (HANDLE)-1) return 0;
  DWORD r = 0; ReadFile(h, buf, sizeof(buf) - 2, &r, 0); CloseHandle(h);
  buf[r / 2] = 0; int i = 0, j = 0;
  while (buf[i] && buf[i] != '\n' && j < cap - 1) a[j++] = buf[i++];
  a[j] = 0; if (buf[i] == '\n') i++;
  if (b) wcpy(b, buf + i, cap);
  return a[0] != 0;
}

// ---- RunOnce: put the output back at the next sign-in if this program never got to do it -----------------------------
#define HKCU ((HKEY)(unsigned long long)0x80000001)
static const WCHAR RUNONCE[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", RUNVAL[] = L"ExoSpacePC-restore";
static void runOnce(int on) {
  HKEY k; if (RegCreateKeyExW(HKCU, RUNONCE, 0, 0, 0, 0x20006 /*KEY_WRITE*/, 0, &k, 0)) return;
  if (on) { static WCHAR cmd[400]; cmd[0] = 0; wcat(cmd, L"\"", 400); wcat(cmd, gExe, 400); wcat(cmd, L"\" --restore", 400);
    RegSetValueExW(k, RUNVAL, 0, 1 /*REG_SZ*/, (const BYTE *)cmd, (wlen(cmd) + 1) * 2); }
  else RegDeleteValueW(k, RUNVAL);
  RegCloseKey(k);
}

// ---- audio devices ------------------------------------------------------------------------------------------------------
static void *gEnum;
static int setDefault(const WCHAR *id) {
  void *pc = 0; int ok = 0;
  if (CoCreateInstance(&CLSID_PolicyConfigClient, 0, CLSCTX_ALL, &IID_IPolicyConfig, &pc) == 0 && pc) {
    ok = CALL(pc, 13, SetDefFn, id, eConsole) == 0;
    ok = (CALL(pc, 13, SetDefFn, id, eMultimedia) == 0) && ok;
    REL(pc);
  }
  return ok;
}
// ---- the DAC's sample rate ------------------------------------------------------------------------------------------------
// A format is kept as raw WAVEFORMATEX(TENSIBLE) bytes; only the rate (offset 4) and bytes per second (offset 8) change.
#define FMTCAP 96
static int fmtLen(const BYTE *f) { int n = 18 + (f[16] | (f[17] << 8)); return n > FMTCAP ? FMTCAP : n; }
static DWORD rd32(const BYTE *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((DWORD)p[3] << 24); }
static void wr32(BYTE *p, DWORD v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void fmtRate(BYTE *f, DWORD r) { DWORD ba = f[12] | (f[13] << 8); wr32(f + 4, r); wr32(f + 8, r * ba); }
static int getFormats(const WCHAR *id, BYTE *ep, BYTE *mix) {     // the device format and the mix format now
  void *pc = 0, *a = 0, *b = 0; int ok = 0;
  if (CoCreateInstance(&CLSID_PolicyConfigClient, 0, CLSCTX_ALL, &IID_IPolicyConfig, &pc) || !pc) return 0;
  if (CALL(pc, 4, PcGetFn, id, 0, &a) == 0 && a && CALL(pc, 3, PcMixFn, id, &b) == 0 && b) {
    memcpy(ep, a, fmtLen(a)); memcpy(mix, b, fmtLen(b)); ok = 1;
  }
  if (a) CoTaskMemFree(a); if (b) CoTaskMemFree(b); REL(pc); return ok;
}
static int setFormats(const WCHAR *id, BYTE *ep, BYTE *mix) {
  void *pc = 0; int ok = 0;
  if (CoCreateInstance(&CLSID_PolicyConfigClient, 0, CLSCTX_ALL, &IID_IPolicyConfig, &pc) || !pc) return 0;
  ok = CALL(pc, 6, PcSetFn, id, ep, mix) == 0; REL(pc); return ok;
}
static DWORD curRate(const WCHAR *id) { static BYTE e[FMTCAP], m[FMTCAP]; return getFormats(id, e, m) ? rd32(e + 4) : 0; }
static int setRate(const WCHAR *id, DWORD r) {                    // same bits and channels, another rate
  static BYTE e[FMTCAP], m[FMTCAP];
  if (!getFormats(id, e, m)) return 0;
  if (rd32(e + 4) == r) return 1;
  fmtRate(e, r); fmtRate(m, r);
  return setFormats(id, e, m) && curRate(id) == r;
}
static const DWORD RATES[] = { 44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000, 705600, 768000 };
static int probeRates(const WCHAR *id, WCHAR *out, int cap) {    // "44100,48000,..." the DAC takes in its current bits
  static BYTE e[FMTCAP], m[FMTCAP], t[FMTCAP]; void *dev = 0, *ac = 0; int got = 0; out[0] = 0;   // returns how many the DAC really said yes to
  if (!getFormats(id, e, m)) return 0;
  if (CALL(gEnum, 5, GetDevFn, id, &dev) || !dev) return 0;
  if (CALL(dev, 3, ActFn, &IID_IAudioClient, CLSCTX_ALL, 0, &ac) == 0 && ac) {
    for (int i = 0; i < 10; i++) {
      memcpy(t, e, FMTCAP); fmtRate(t, RATES[i]);
      if (CALL(ac, 7, IsFmtFn, 1 /*EXCLUSIVE*/, t, 0) == 0) {
        WCHAR num[12]; int k = 0; DWORD v = RATES[i]; WCHAR rev[12]; do { rev[k++] = '0' + v % 10; v /= 10; } while (v);
        int j = 0; while (k) num[j++] = rev[--k]; num[j] = 0;
        if (out[0]) wcat(out, L",", cap); wcat(out, num, cap); got++;
      }
    }
    REL(ac);
  }
  REL(dev);
  // nothing came back (another app holds the DAC, or Windows does not allow exclusive control): the usual rates, so the
  // page still offers a choice; a rate the DAC does not take is refused when it is picked (setRate checks, a message says so)
  if (!out[0]) wcat(out, L"44100,48000,88200,96000,176400,192000,352800,384000", cap);
  return got;
}
// the original formats, kept in a file before anything changes (a crash or a restart is undone from it)
static WCHAR gFmtFile[340], gPref[340];
static int saveFormats(const WCHAR *id) {
  static BYTE e[FMTCAP], m[FMTCAP]; if (!getFormats(id, e, m)) return 0;
  HANDLE h = CreateFileW(gFmtFile, 0x40000000, 0, 0, 2, 0x80, 0); if (h == (HANDLE)-1) return 0;
  DWORD w, n = (wlen(id) + 1) * 2; WriteFile(h, &n, 4, &w, 0); WriteFile(h, id, n, &w, 0);
  WriteFile(h, e, FMTCAP, &w, 0); WriteFile(h, m, FMTCAP, &w, 0); FlushFileBuffers(h); CloseHandle(h); return 1;
}
static int loadFormats(WCHAR *id, int cap, BYTE *e, BYTE *m) {
  HANDLE h = CreateFileW(gFmtFile, 0x80000000, 1, 0, 3, 0x80, 0); if (h == (HANDLE)-1) return 0;
  DWORD r = 0, n = 0; int ok = 0;
  if (ReadFile(h, &n, 4, &r, 0) && r == 4 && n > 2 && n <= (DWORD)cap * 2 && ReadFile(h, id, n, &r, 0) && r == n) {
    id[n / 2 - 1] = 0;
    ok = ReadFile(h, e, FMTCAP, &r, 0) && r == FMTCAP && ReadFile(h, m, FMTCAP, &r, 0) && r == FMTCAP;
  }
  CloseHandle(h); return ok;
}
static void restoreFormats(void) {
  static WCHAR id[512]; static BYTE e[FMTCAP], m[FMTCAP];
  if (loadFormats(id, 512, e, m)) setFormats(id, e, m);
  DeleteFileW(gFmtFile);
}
static DWORD parseNum(const WCHAR *s) { DWORD v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return v; }
static DWORD readPref(void) { static WCHAR a[64]; return fileRead(gPref, a, 0, 64) ? parseNum(a) : 0; }
static void writePref(DWORD r) { WCHAR num[12], rev[12]; int k = 0, j = 0; do { rev[k++] = '0' + r % 10; r /= 10; } while (r); while (k) num[j++] = rev[--k]; num[j] = 0; fileWrite(gPref, num, 0); }

static void devName(void *dev, WCHAR *out, int cap) {
  void *ps = 0; PROPVARIANT v; memset(&v, 0, sizeof v); out[0] = 0;
  if (CALL(dev, 4, StoreFn, 0 /*STGM_READ*/, &ps) == 0 && ps) {
    if (CALL(ps, 5, GetValFn, &PKEY_Device_FriendlyName, &v) == 0 && v.vt == VT_LPWSTR) wcpy(out, v.u.pwsz, cap);
    PropVariantClear(&v); REL(ps);
  }
}
static int devId(void *dev, WCHAR *out, int cap) {
  WCHAR *id = 0; out[0] = 0;
  if (CALL(dev, 5, IdFn, &id) == 0 && id) { wcpy(out, id, cap); CoTaskMemFree(id); }
  return out[0] != 0;
}
// "CABLE Input (VB-Audio Virtual Cable)"; some versions say "CABLE In 16ch", and the first part can be renamed by the user,
// so either part is enough. (VB-Cable A/B are "CABLE-A Input (VB-Audio Cable A)": not this one.)
static int startsWith(const WCHAR *s, const WCHAR *f) { while (*f && *s == *f) { s++; f++; } return !*f; }
static int isCable(const WCHAR *name) { return startsWith(name, L"CABLE In") || whas(name, L"VB-Audio Virtual Cable"); }
// 1 = found and active; -1 = there but disabled / unplugged; 0 = none. seen = the playback devices that are there, for the message
static int findCable(WCHAR *id, int cap, WCHAR *seen, int seenCap) {
  void *col = 0; UINT n = 0; int found = 0; static WCHAR nm[260]; DWORD st;
  seen[0] = 0;
  if (CALL(gEnum, 3, EnumFn, eRender, 0xF /*active, disabled, not present, unplugged*/, &col) || !col) return 0;
  CALL(col, 3, CountFn, &n);
  for (UINT i = 0; i < n && found != 1; i++) {
    void *d = 0; if (CALL(col, 4, ItemFn, i, &d) || !d) continue;
    devName(d, nm, 260); st = 0; CALL(d, 6, StateFn, &st);
    if (isCable(nm)) { if (st == DEVICE_STATE_ACTIVE) found = devId(d, id, cap); else found = -1; }
    if (st == DEVICE_STATE_ACTIVE && wlen(seen) < seenCap - 300) { wcat(seen, L"\n・", seenCap); wcat(seen, nm, seenCap); }
    REL(d);
  }
  REL(col); return found;
}
static int getDefault(WCHAR *id, WCHAR *name, int cap) {
  void *d = 0; id[0] = name[0] = 0;
  if (CALL(gEnum, 4, DefFn, eRender, eMultimedia, &d) || !d) return 0;
  devId(d, id, cap); devName(d, name, cap); REL(d); return id[0] != 0;
}

static int isActive(const WCHAR *id) {
  void *d = 0; DWORD st = 0; if (!id[0] || CALL(gEnum, 5, GetDevFn, id, &d) || !d) return 0;
  int ok = CALL(d, 6, StateFn, &st) == 0 && st == DEVICE_STATE_ACTIVE; REL(d); return ok;
}
// The device remembered from before may be gone (Bluetooth headphones switched off, a DAC on another USB port). Then Windows
// would stay on CABLE for good and the page would get no list of rates. Take a device that is there: the one that
// accepts the most rates (a DAC rather than a monitor's or the PC's own output).
static int pickDevice(WCHAR *id, WCHAR *name, int cap) {
  void *col = 0; UINT n = 0; int best = -1; static WCHAR nm[512], di[512], r[200];
  if (CALL(gEnum, 3, EnumFn, eRender, DEVICE_STATE_ACTIVE, &col) || !col) return 0;
  CALL(col, 3, CountFn, &n);
  for (UINT i = 0; i < n; i++) {
    void *d = 0; if (CALL(col, 4, ItemFn, i, &d) || !d) continue;
    devName(d, nm, 512); int have = devId(d, di, 512); REL(d);
    if (!have || isCable(nm) || whas(nm, L"VB-Audio")) continue;
    int c = probeRates(di, r, 200);
    if (c > best) { best = c; wcpy(id, di, cap); wcpy(name, nm, cap); }
  }
  REL(col); return best >= 0;
}

// put the output back to what the restore file says, then forget it
static int restore(void) {
  static WCHAR id[512], nm[512];
  if (!gEnum) CoCreateInstance(&CLSID_MMDeviceEnumerator, 0, CLSCTX_ALL, &IID_IMMDeviceEnumerator, &gEnum);
  restoreFormats();                                    // the DAC's own rate first
  if (!fileRead(gRestore, id, nm, 512)) { DeleteFileW(gRestore); return 0; }
  if (gEnum && !isActive(id)) pickDevice(id, nm, 512);   // it has been unplugged: a device that is there
  int ok = setDefault(id);
  DeleteFileW(gRestore); runOnce(0);
  return ok;
}

// The browser the user browses with (Edge or Chrome, by the default for https), in its own profile: the page then has
// the same settings (HRTF, head size, EQ, modes ...) as when it is opened in that browser.
static int findBrowser(WCHAR *out, int cap) {
  static const WCHAR *c[] = {
    L"%ProgramFiles%\\Google\\Chrome\\Application\\chrome.exe", L"%ProgramFiles(x86)%\\Google\\Chrome\\Application\\chrome.exe",
    L"%LOCALAPPDATA%\\Google\\Chrome\\Application\\chrome.exe", L"%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe",
    L"%ProgramFiles%\\Microsoft\\Edge\\Application\\msedge.exe" };
  int edgeFirst = 0; HKEY k; static WCHAR prog[128]; DWORD n = sizeof prog, ty = 0; prog[0] = 0;
  if (RegOpenKeyExW(HKCU, L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\https\\UserChoice", 0, 0x20019 /*KEY_READ*/, &k) == 0) {
    if (RegQueryValueExW(k, L"ProgId", 0, &ty, (BYTE *)prog, &n) == 0) { prog[127] = 0; edgeFirst = startsWith(prog, L"MSEdge"); }
    RegCloseKey(k);
  }
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < 5; i++) {
      if ((i >= 3) != (pass == 0 ? edgeFirst : !edgeFirst)) continue;
      ExpandEnvironmentStringsW(c[i], out, cap); if (GetFileAttributesW(out) != 0xFFFFFFFF) return 1;
    }
  return 0;
}
// the ExoSpace window: the page names itself "ExoSpace パソコン全体" when ExoSpacePC opens it
static int gWinSeen; static const WCHAR *gWinTitle = L"ExoSpace パソコン全体";   // "ExoSpace DAC" in the DAC-only mode
static BOOL winCb(HWND h, long long l) {
  static WCHAR t[300]; (void)l;
  if (IsWindowVisible(h) && GetWindowTextW(h, t, 300) > 0 && whas(t, gWinTitle)) { gWinSeen = 1; return 0; }
  return 1;
}
static int exoWindowOpen(void) { gWinSeen = 0; EnumWindows(winCb, 0); return gWinSeen; }

// exospace://rate/384000 from the page: a second copy of this program changes the DAC's rate and ends
static void regProtocol(void) {
  HKEY k; static WCHAR cmd[400];
  if (RegCreateKeyExW(HKCU, L"Software\\Classes\\exospace", 0, 0, 0, 0x20006, 0, &k, 0) == 0) {
    static const WCHAR d[] = L"URL:ExoSpace"; RegSetValueExW(k, 0, 0, 1, (const BYTE *)d, sizeof d);
    RegSetValueExW(k, L"URL Protocol", 0, 1, (const BYTE *)L"", 2); RegCloseKey(k);
  }
  if (RegCreateKeyExW(HKCU, L"Software\\Classes\\exospace\\shell\\open\\command", 0, 0, 0, 0x20006, 0, &k, 0) == 0) {
    cmd[0] = 0; wcat(cmd, L"\"", 400); wcat(cmd, gExe, 400); wcat(cmd, L"\" \"%1\"", 400);
    RegSetValueExW(k, 0, 0, 1, (const BYTE *)cmd, (wlen(cmd) + 1) * 2); RegCloseKey(k);
  }
}

static const WCHAR TITLE[] = L"ExoSpace パソコン全体";
static void say(const WCHAR *t, UINT icon) { MessageBoxW(0, t, TITLE, icon); }

void start(void) {
  WCHAR *cl = GetCommandLineW(); int restoreOnly = whas(cl, L"--restore");
  CoInitializeEx(0, 2 /*COINIT_APARTMENTTHREADED*/);
  ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\ExoSpacePC", gDir, 300); CreateDirectoryW(gDir, 0);
  filePath(gRestore, L"restore.txt"); filePath(gLast, L"last-device.txt");
  GetModuleFileNameW(0, gExe, 300);
  // the same program opens the ASMR page when it is named ExoSpaceASMR.exe (or started with --asmr)
  const WCHAR *base = gExe; for (const WCHAR *p = gExe; *p; p++) if (*p == '\\' || *p == '/') base = p + 1;   // the file name only
  int asmr = whas(base, L"ASMR") || whas(base, L"asmr") || whas(base, L"Asmr") || whas(cl, L"--asmr");
  // ... and only looks after the DAC's rate (no CABLE, the songs in the page play on the DAC) when named ...-DAC.exe
  int dacOnly = whas(base, L"DAC") || whas(base, L"dac") || whas(cl, L"--dac");

  filePath(gFmtFile, L"restore-format.bin"); filePath(gPref, L"rate.txt");
  if (restoreOnly) { restore(); ExitProcess(0); }      // RunOnce at sign-in after a crash / power cut
  {
    WCHAR *u = cl; while (*u && !startsWith(u, L"exospace:")) u++;
    if (*u) {                                          // from the page: change the DAC's rate while the window is open
      while (*u && !startsWith(u, L"rate/")) u++;
      DWORD r = *u ? parseNum(u + 5) : 0; writePref(r);
      static WCHAR id[512]; static BYTE e[FMTCAP], m[FMTCAP];
      if (loadFormats(id, 512, e, m)) {                // only while ExoSpacePC is running (it saved the original)
        if (CoCreateInstance(&CLSID_MMDeviceEnumerator, 0, CLSCTX_ALL, &IID_IMMDeviceEnumerator, &gEnum) == 0 && gEnum) {
          if (r == 0) setFormats(id, e, m);
          else if (!setRate(id, r)) say(L"DAC の周波数を切り替えられませんでした。この DAC がその周波数に対応していないか、ほかのアプリが DAC を使っています。", 0x30);
        }
      }
      ExitProcess(0);
    }
  }
  CreateMutexW(0, 0, L"ExoSpacePC.Launcher");
  if (GetLastError() == 183 /*ERROR_ALREADY_EXISTS*/) { say(L"すでに起動しています。開いている ExoSpace のウィンドウを使ってください。", 0x40); ExitProcess(0); }
  restore();                                           // left over from a crash: put it back first

  if (CoCreateInstance(&CLSID_MMDeviceEnumerator, 0, CLSCTX_ALL, &IID_IMMDeviceEnumerator, &gEnum) || !gEnum) {
    say(L"Windows の音声機器を調べられませんでした。", 0x10); ExitProcess(1);
  }
  static WCHAR cable[512], cur[512], curName[512], orig[512], origName[512], browser[400], cmd[4096], prof[340], seen[3000], msg[3600];
  if (dacOnly) {                                       // only the DAC's rate: Windows stays on the DAC, nothing else changes
    if (!asmr) { say(L"DAC の周波数だけを切り替えるモードは、今は ExoSpace ASMR 用です。ファイル名を ExoSpaceASMR-DAC.exe にしてください。", 0x40); ExitProcess(0); }
    if (!findBrowser(browser, 400)) { say(L"Chrome も Edge も見つかりませんでした。どちらかを入れてから起動してください。", 0x10); ExitProcess(0); }
    getDefault(cur, curName, 512);
    if (!cur[0] || isCable(curName)) {                 // left on CABLE: the DAC used last time, if known
      fileRead(gLast, orig, origName, 512);
      if (orig[0] && setDefault(orig)) { wcpy(cur, orig, 512); wcpy(curName, origName, 512); }
      else { say(L"Windows の出力が CABLE Input になっています。タスクバーのスピーカーから DAC やヘッドホンを選んでから、もう一度起動してください。", 0x30); ExitProcess(0); }
    }
    static WCHAR drates[200]; DWORD dnow = 0, dpref = readPref();
    regProtocol();
    if (saveFormats(cur)) {                            // the original rate, kept before anything changes
      runOnce(1);                                      // (a crash: put back at the next sign-in)
      probeRates(cur, drates, 200);
      if (dpref) setRate(cur, dpref);
      dnow = curRate(cur);
    }
    gWinTitle = L"ExoSpace DAC";
    cmd[0] = 0;
    wcat(cmd, L"\"", 4096); wcat(cmd, browser, 4096);
    wcat(cmd, L"\" --window-size=560,900 --app=\"https://menya-oasis.github.io/exospace-audio/asmr.html#dac", 4096);
    if (curName[0]) { wcat(cmd, L"&out=", 4096); urlenc(cmd, curName, 4000); }
    if (dnow) { WCHAR num[12], rev[12]; int k = 0, j = 0; DWORD v = dnow; do { rev[k++] = '0' + v % 10; v /= 10; } while (v); while (k) num[j++] = rev[--k]; num[j] = 0;
      wcat(cmd, L"&rate=", 4096); wcat(cmd, num, 4096); wcat(cmd, L"&rates=", 4096); urlenc(cmd, drates, 4000); }
    wcat(cmd, L"\"", 4096);
    STARTUPINFOW si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); memset(&pi, 0, sizeof pi); si.cb = sizeof si;
    if (CreateProcessW(0, cmd, 0, 0, 0, 0, 0, 0, &si, &pi)) {
      CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
      int seen = 0;
      for (int i = 0; i < 1800 && !seen; i++) { if (exoWindowOpen()) seen = 1; else Sleep(100); }
      if (seen) { int miss = 0; while (miss < 15) { Sleep(200); if (exoWindowOpen()) miss = 0; else miss++; } }
      else say(L"ExoSpace ASMR のウィンドウが開きませんでした。DAC の周波数を元に戻して終わります。", 0x30);
    } else say(L"ブラウザを開けませんでした。", 0x30);
    restoreFormats(); runOnce(0);                      // the DAC's own rate back
    REL(gEnum);
    ExitProcess(0);
  }
  int fc = findCable(cable, 512, seen, 3000);
  if (fc == -1) {
    say(L"VB-CABLE は入っていますが、無効になっています。\n\nWindows の「設定 → システム → サウンド → サウンドの詳細設定」の「再生」タブで、何もないところを右クリック →「無効なデバイスの表示」にチェック → CABLE Input を右クリック →「有効」にしてから、もう一度起動してください。", 0x30);
    ExitProcess(0);
  }
  if (fc != 1) {
    msg[0] = 0;
    wcat(msg, L"VB-CABLE (CABLE Input) が見つかりません。\n\n・入れたあと、パソコンを再起動しましたか?\n・ZIP を「すべて展開」してから、VBCABLE_Setup_x64.exe を右クリック →「管理者として実行」→「Install Driver」を押しましたか?\n\nいま見えている再生機器:", 3600);
    wcat(msg, seen[0] ? seen : L"\n(なし)", 3600);
    wcat(msg, L"\n\nダウンロードのページを開きますか?", 3600);
    if (MessageBoxW(0, msg, TITLE, 0x34 /*YESNO|EXCLAMATION*/) == 6) ShellExecuteW(0, L"open", L"https://vb-audio.com/Cable/", 0, 0, 1);
    ExitProcess(0);
  }
  if (!findBrowser(browser, 400)) { say(L"Chrome も Edge も見つかりませんでした。どちらかを入れてから起動してください。", 0x10); ExitProcess(0); }

  getDefault(cur, curName, 512);
  if (cur[0] && !weq(cur, cable) && !isCable(curName)) { wcpy(orig, cur, 512); wcpy(origName, curName, 512); fileWrite(gLast, orig, origName); }
  else {
    fileRead(gLast, orig, origName, 512);              // already on CABLE: go back to the device used last time
    if (!isActive(orig) && pickDevice(orig, origName, 512)) fileWrite(gLast, orig, origName);   // (it is gone: one that is there)
  }

  if (orig[0]) { fileWrite(gRestore, orig, origName); runOnce(1); }   // written before switching, so a crash can be undone
  static WCHAR rates[200]; DWORD pref = readPref(), now = 0;
  regProtocol();
  if (orig[0]) {
    if (saveFormats(orig)) {
      probeRates(orig, rates, 200);
      if (pref) setRate(orig, pref);                   // the rate chosen in the page last time (if the DAC takes it)
      now = curRate(orig);
    }
  }
  if (!setDefault(cable)) {
    restore();                                         // the DAC's rate back too
    say(L"Windows の出力を CABLE Input に切り替えられませんでした。\n手動で CABLE Input にして、ブラウザで ExoSpace の「パソコン全体の音」を使ってください。", 0x30);
    ExitProcess(0);
  }

  // an app window in the user's own browser profile (the same settings as the browser version); its closing is seen by
  // its title, since the browser may well be running already (then the process started here ends at once)
  (void)prof;
  cmd[0] = 0;
  wcat(cmd, L"\"", 4096); wcat(cmd, browser, 4096);
  wcat(cmd, L"\" --window-size=560,900 --app=\"https://menya-oasis.github.io/exospace-audio/", 4096);
  wcat(cmd, asmr ? L"asmr.html#pc" : L"#pc", 4096);   // the page names itself "ExoSpace パソコン全体" (+ " (ASMR)"): see winCb
  if (origName[0]) { wcat(cmd, L"&out=", 4096); urlenc(cmd, origName, 4000); }
  if (now) { WCHAR num[12], rev[12]; int k = 0, j = 0; DWORD v = now; do { rev[k++] = '0' + v % 10; v /= 10; } while (v); while (k) num[j++] = rev[--k]; num[j] = 0;
    wcat(cmd, L"&rate=", 4096); wcat(cmd, num, 4096); wcat(cmd, L"&rates=", 4096); urlenc(cmd, rates, 4000); }
  wcat(cmd, L"\"", 4096);
  STARTUPINFOW si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); memset(&pi, 0, sizeof pi); si.cb = sizeof si;
  if (CreateProcessW(0, cmd, 0, 0, 0, 0, 0, 0, &si, &pi)) {
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    int seen = 0;
    for (int i = 0; i < 1800 && !seen; i++) { if (exoWindowOpen()) seen = 1; else Sleep(100); }   // up to 3 minutes to open
    if (seen) { int miss = 0; while (miss < 15) { Sleep(200); if (exoWindowOpen()) miss = 0; else miss++; } }   // closed for 3 s: done
    else say(L"ExoSpace のウィンドウが開きませんでした。出力を元に戻して終わります。", 0x30);
  } else say(L"ブラウザを開けませんでした。出力を元に戻して終わります。", 0x30);

  if (orig[0]) {
    if (!restore()) say(L"Windows の出力を元の機器に戻せませんでした。タスクバーのスピーカーから、いつもの機器を選び直してください。", 0x30);
  } else say(L"元の出力機器が分からなかったため、出力は CABLE Input のままです。タスクバーのスピーカーから、いつもの機器を選び直してください。", 0x30);
  REL(gEnum);
  ExitProcess(0);
}
