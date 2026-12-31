/* The installer: puts the game (inside this program as resources) in a folder, and copies the player's own disc there from a backup or from the
   original CD, checking every sector. The same program, copied as uninstall.exe, removes it again. None of the files, pictures or music of the game disc are inside.
   Without a window:  MotorToonSetup.exe /silent "/source:C:\my\game.cue" (or /source:drive, /source:keep) ["/dir:C:\folder"] [/nocopy] [/nodesktop]
                      [/portable: no shortcuts and nothing in Windows' list of programs] [/force: damaged sectors too]
                      uninstall.exe /uninstall /silent [/saves: the saves too]          exit code 0 when all went well; %TEMP%\MotorToonSetup.log */
#define COBJMACROS
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <stdarg.h>
#include <stdlib.h>
#include "psx.h"
#include "setup.h"
int drive_open(char *letter); int drive_read(u32 at, u32 n, u8 *d);
#define NAME "Motor Toon Grand Prix"
#define KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MotorToonGrandPrix"
enum { LEN = 1024, RAW = 2352, BLOCK = 16, M_STEP = WM_APP, M_DONE, M_DRIVE };
enum { FROM_IMAGE, FROM_DRIVE, FROM_KEPT };
static struct { int from, copy, desktop, portable, force, silent, saves; char path[LEN], dir[LEN]; } want;
static HWND win; static volatile int stop; static char problem[2 * LEN]; static int working, finished;

static int fail(const char *f, ...) { va_list v; va_start(v, f); vsnprintf(problem, sizeof problem, f, v); va_end(v); return 0; }
static void in_dir(char *to, const char *name) { snprintf(to, LEN, "%s\\%s", want.dir, name); }
static int exists(const char *p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }
static void tell(int promille, const char *f, ...) {
    static char s[2][300]; static int i; va_list v; i ^= 1; va_start(v, f); vsnprintf(s[i], sizeof s[i], f, v); va_end(v);
    if (win) SendMessageA(win, M_STEP, promille, (LPARAM)s[i]);
}
static int ask(const char *q) { return !want.silent && MessageBoxA(win, q, NAME, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES; }

/* ---- the disc's own check codes ---- */
static u32 codes[256];
static u32 code(const u8 *p, int n) { u32 c = 0; while (n--) c = codes[(c ^ *p++) & 255] ^ c >> 8; return c; }
static u32 le(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u8 bcd(u32 n) { return (u8)(n / 10 * 16 + n % 10); }
static int sector_good(const u8 *s, u32 number) {
    static const u8 sync[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0}; u32 a = number + 150;
    if (memcmp(s, sync, 12) || s[12] != bcd(a / 4500) || s[13] != bcd(a / 75 % 60) || s[14] != bcd(a % 75)) return 0;
    if (s[15] != 2) return 0;                                              /* the whole disc is of this kind */
    if (s[18] & 0x20) { u32 c = le(s + 0x92c); return !c || c == code(s + 16, 0x91c); }      /* music and movies: the code may be left out */
    return le(s + 0x818) == code(s + 16, 0x808);
}

/* ---- the copy ---- */
static int read_block(int drive, u32 at, u32 n, u8 *b, u8 *bad) {         /* `bad` marks sectors that could not be read or are damaged */
    int whole = drive ? drive_read(at, n, b) || drive_read(at, n, b) : disc_read_many(at, n, b), any = 0;
    for (u32 i = 0; i < n; i++) {
        u8 *s = b + i * RAW; bad[i] = 0;
        if (whole && sector_good(s, at + i)) continue;
        bad[i] = 1;
        for (int t = 0; t < (drive ? 8 : 1) && bad[i] && !stop; t++)       /* one by one: a scratched disc often gives it in the end */
            if (drive ? drive_read(at + i, 1, s) : disc_read_many(at + i, 1, s)) { if (sector_good(s, at + i)) bad[i] = 0; } else if (!drive || t == 7) memset(s, 0, RAW);
        any |= bad[i];
    }
    return any;
}
static int copy_disc(void) {
    char to[LEN], part[LEN], cue[LEN]; static u8 b[BLOCK * RAW * 8]; u8 bad[BLOCK * 8], s[RAW]; int drive = want.from == FROM_DRIVE;
    u32 total = disc_sectors(), size, damaged = 0, first = 0, start = GetTickCount(), step = drive ? BLOCK : BLOCK * 8; FILE *f; ULARGE_INTEGER room;
    if (!disc_read_raw(16, s)) return fail("The disc could not be read.");
    size = le(s + 24 + 80);                                                /* the sectors the disc says it has. A drive may count some empty ones after them */
    if (total < size) return fail("This copy of the disc is not complete: %u of %u sectors are there.\nPlease make the backup again.", total, size);
    total = size;
    if (GetDiskFreeSpaceExA(want.dir, &room, 0, 0) && room.QuadPart < (ULONGLONG)total * RAW + (16 << 20)) return fail("There is not enough free space in\n%s\n\n%u MB are needed.", want.dir, (u32)((ULONGLONG)total * RAW >> 20) + 16);
    in_dir(to, "disc.bin"); in_dir(part, "disc.bin.part"); in_dir(cue, "disc.cue");
    if (!(f = fopen(part, "wb"))) return fail("Cannot write in\n%s", want.dir);
    for (u32 at = 0; at < total; at += step) {
        u32 n = total - at < step ? total - at : step, now = GetTickCount() - start, left;
        if (read_block(drive, at, n, b, bad)) for (u32 i = 0; i < n; i++) if (bad[i] && !damaged++) first = at + i;
        if (stop) { fclose(f); DeleteFileA(part); return fail("Stopped. The disc was not copied."); }
        if (damaged > 2000) { fclose(f); DeleteFileA(part); return fail("Too much of this disc cannot be read (from sector %u on).\n%s", first, drive ? "Please clean the CD and try again." : "Please make the backup again."); }
        if (fwrite(b, RAW, n, f) != n) { fclose(f); DeleteFileA(part); return fail("Writing the disc failed. Is the drive full?"); }
        left = (u32)((ULONGLONG)now * (total - at) / (at + n) / 1000);
        if (at / step % (drive ? 8 : 16) == 0) {
            char time[60] = ""; if (now > 3000) snprintf(time, sizeof time, left >= 90 ? ", about %u minutes left" : ", less than %u seconds left", left >= 90 ? (left + 30) / 60 : left / 10 * 10 + 10);
            tell((int)((ULONGLONG)at * 1000 / total), "Copying and checking the disc: %u of %u MB%s%s", (u32)((ULONGLONG)at * RAW >> 20), (u32)((ULONGLONG)total * RAW >> 20), time, damaged ? "\nSome sectors are damaged." : "");
        }
    }
    if (fclose(f)) { DeleteFileA(part); return fail("Writing the disc failed. Is the drive full?"); }
    if (damaged) {
        char q[400]; snprintf(q, sizeof q, "%u sectors of this disc are damaged (the first is %u).\n%s\n\nInstall it all the same? The game may stop or show or play something wrong.", damaged, first, drive ? "Cleaning the CD may help." : "Making the backup again may help.");
        if (!want.force && !ask(q)) { DeleteFileA(part); return fail("%u sectors of this disc are damaged (the first is %u).\nThe disc was not copied.", damaged, first); }
    }
    disc_close();
    if (!MoveFileExA(part, to, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(part); return fail("Cannot replace\n%s\n\nPlease close the game and try again.", to); }
    if (!(f = fopen(cue, "wb"))) return fail("Cannot write in\n%s", want.dir);
    fputs("FILE \"disc.bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\n    INDEX 01 00:00:00\r\n", f); return !fclose(f) || fail("Cannot write in\n%s", want.dir);
}

/* ---- the program ---- */
static int put(int resource, const char *name) {
    HRSRC r = FindResourceA(0, MAKEINTRESOURCEA(resource), (LPCSTR)RT_RCDATA); HGLOBAL g = r ? LoadResource(0, r) : 0; u32 n = r ? SizeofResource(0, r) : 0; char p[LEN]; FILE *f; int ok;
    if (!g) return fail("This installer is damaged. Please get it again.");
    in_dir(p, name); if (!(f = fopen(p, "wb"))) return fail("Cannot write\n%s\n\nIf the game is running, please close it.", p);
    ok = fwrite(LockResource(g), 1, n, f) == n; return (!fclose(f) && ok) || fail("Cannot write\n%s\n\nIs the drive full?", p);
}
static int write_text(const char *name, const char *text) { char p[LEN]; FILE *f; in_dir(p, name); if (!(f = fopen(p, "wb"))) return fail("Cannot write\n%s", p); fputs(text, f); return !fclose(f) || fail("Cannot write\n%s", p); }
static void link_path(char *to, int folder) { if (SHGetFolderPathA(0, folder, 0, 0, to) != S_OK) *to = 0; else { size_t n = strlen(to); snprintf(to + n, LEN - n, "\\" NAME ".lnk"); } }
static void shortcut(int folder) {
    char at[LEN], exe[LEN]; WCHAR w[LEN]; IShellLinkA *l; IPersistFile *f; link_path(at, folder); if (!*at) return; in_dir(exe, "MotorToon.exe");
    if (CoCreateInstance(&CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, &IID_IShellLinkA, (void **)&l) != S_OK) return;
    IShellLinkA_SetPath(l, exe); IShellLinkA_SetWorkingDirectory(l, want.dir);
    if (IShellLinkA_QueryInterface(l, &IID_IPersistFile, (void **)&f) == S_OK) { MultiByteToWideChar(CP_ACP, 0, at, -1, w, LEN); IPersistFile_Save(f, w, TRUE); IPersistFile_Release(f); }
    IShellLinkA_Release(l);
}
static void remember(void) {                                              /* in Windows' list of programs */
    HKEY k; char p[LEN], u[LEN + 40]; DWORD one = 1, kb = want.copy || want.from == FROM_KEPT ? 562000 : 13000;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, KEY, 0, 0, 0, KEY_WRITE, 0, &k, 0)) return;
#define SET(name, s) RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)(s), (DWORD)strlen(s) + 1)
    in_dir(p, "uninstall.exe"); snprintf(u, sizeof u, "\"%s\" /uninstall", p); SET("DisplayName", NAME); SET("UninstallString", u); SET("InstallLocation", want.dir); SET("DisplayVersion", "1.0");
    snprintf(u, sizeof u, "\"%s\" /uninstall /silent", p); SET("QuietUninstallString", u); in_dir(p, "MotorToon.exe"); SET("DisplayIcon", p);
    RegSetValueExA(k, "NoModify", 0, REG_DWORD, (BYTE *)&one, 4); RegSetValueExA(k, "NoRepair", 0, REG_DWORD, (BYTE *)&one, 4); RegSetValueExA(k, "EstimatedSize", 0, REG_DWORD, (BYTE *)&kb, 4); RegCloseKey(k);
}
static int same_file(const char *a, const char *b) {
    BY_HANDLE_FILE_INFORMATION x, y; int same = 0; HANDLE h = CreateFileA(a, 0, 7, 0, OPEN_EXISTING, 0, 0), k = CreateFileA(b, 0, 7, 0, OPEN_EXISTING, 0, 0);
    if (h != INVALID_HANDLE_VALUE && k != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &x) && GetFileInformationByHandle(k, &y)) same = x.dwVolumeSerialNumber == y.dwVolumeSerialNumber && x.nFileIndexLow == y.nFileIndexLow && x.nFileIndexHigh == y.nFileIndexHigh;
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h); if (k != INVALID_HANDLE_VALUE) CloseHandle(k); return same;
}
static int install(void) {
    char p[LEN], self[LEN], err[LEN + 200], letter; size_t n = strlen(want.dir); HANDLE h; int made;
    while (n > 3 && (want.dir[n - 1] == '\\' || want.dir[n - 1] == '/')) want.dir[--n] = 0;
    if (n < 4 || want.dir[1] != ':' || n > 200) return fail("Please choose a folder to install in, like C:\\Games\\" NAME ".");
    for (char *c = want.dir; *c; c++) if (*c == '/') *c = '\\';
    tell(0, "Looking at the disc...");                                     /* first everything that can go wrong without having changed anything */
    if (want.from == FROM_IMAGE) {
        if (!*want.path) return fail("Please choose your backup: a .cue or .bin file.");
        if (!disc_open(want.path, err, sizeof err)) return fail("%s", err);
        in_dir(p, "disc.bin"); if (same_file(disc_image(), p)) want.from = FROM_KEPT;
    } else if (want.from == FROM_DRIVE) { if (!drive_open(&letter)) return fail("No drive has the " NAME " (USA) CD in it.\nPlease put it in and wait a moment."); }
    if (want.from == FROM_KEPT) { in_dir(p, "disc.cue"); if (!disc_open(p, err, sizeof err)) return fail("%s", err); disc_close(); }
    made = !exists(want.dir); n = (size_t)SHCreateDirectoryExA(0, want.dir, 0);
    if (n && n != ERROR_ALREADY_EXISTS && n != ERROR_FILE_EXISTS) return fail("Cannot make the folder\n%s\n\nPlease choose another one.", want.dir);
    in_dir(p, "MotorToon.exe"); h = CreateFileA(p, GENERIC_WRITE, 0, 0, OPEN_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) { int in_use = exists(p); if (made) RemoveDirectoryA(want.dir); return in_use ? fail("The game is running. Please close it and try again.") : fail("Windows does not let me write in\n%s\n\nPlease choose another folder. The game keeps its saves there too.", want.dir); }
    { LARGE_INTEGER size; int empty = GetFileSizeEx(h, &size) && !size.QuadPart; CloseHandle(h); if (empty) DeleteFileA(p); }
    if (want.from != FROM_KEPT && want.copy && !copy_disc()) { if (made) RemoveDirectoryA(want.dir); return 0; }
    if (stop) { if (made) RemoveDirectoryA(want.dir); return fail("Stopped."); }
    tell(1000, "Installing the game...");
    if (!put(R_GAME, "MotorToon.exe") || !put(R_SDL, "SDL3.dll") || !put(R_LICENSE, "SDL3 license.txt")) return 0;
    if (want.from == FROM_KEPT || want.copy) { if (!write_text("disc.txt", "disc.cue")) return 0; }
    else if (want.from == FROM_DRIVE) { if (!write_text("disc.txt", "drive")) return 0; }
    else { char full[LEN]; if (!GetFullPathNameA(want.path, sizeof full, full, 0) || !write_text("disc.txt", full)) return 0; }
    GetModuleFileNameA(0, self, sizeof self); in_dir(p, "uninstall.exe");
    if (!same_file(self, p) && !CopyFileA(self, p, FALSE)) return fail("Cannot write\n%s", p);
    disc_close();
    if (!want.portable) { shortcut(CSIDL_PROGRAMS); if (want.desktop) shortcut(CSIDL_DESKTOPDIRECTORY); remember(); }
    return 1;
}

/* ---- removing it ---- */
static int uninstall(void) {                                              /* only files this program or the game made, by name */
    static const char *const files[] = { "SDL3.dll", "SDL3 license.txt", "disc.bin", "disc.bin.part", "disc.cue", "disc.txt", "log.txt", "settings.txt" }, *const saves[] = { "card1.mcd", "card2.mcd" };
    char p[LEN], old[LEN] = "", at[LEN]; DWORD n = sizeof old; int have = 0;
    in_dir(p, "MotorToon.exe"); if (!exists(p)) return fail(NAME " is not in\n%s", want.dir);
    for (int i = 0; i < 2; i++) { in_dir(p, saves[i]); have |= exists(p); }
    if (!want.silent) {
        if (MessageBoxA(0, "Remove " NAME " and its copy of the disc from this computer?", NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return fail("%s", "");
        if (have) want.saves = MessageBoxA(0, "Delete your saved games too?\n\nNo keeps them; they are found again when you install in the same folder.", NAME, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
    }
    in_dir(p, "MotorToon.exe"); for (int t = 0; !DeleteFileA(p); t++) { if (t == 10) return fail("The game is running. Please close it and try again."); Sleep(200); }
    for (int i = 0; i < 8; i++) { in_dir(p, files[i]); DeleteFileA(p); }
    if (want.saves) for (int i = 0; i < 2; i++) { in_dir(p, saves[i]); DeleteFileA(p); }
    if (!RegGetValueA(HKEY_CURRENT_USER, KEY, "InstallLocation", RRF_RT_REG_SZ, 0, old, &n) && !lstrcmpiA(old, want.dir)) {      /* not when another folder's was installed later */
        RegDeleteKeyA(HKEY_CURRENT_USER, KEY); link_path(at, CSIDL_PROGRAMS); if (*at) DeleteFileA(at); link_path(at, CSIDL_DESKTOPDIRECTORY); if (*at) DeleteFileA(at);
    }
    in_dir(p, "uninstall.exe"); for (int t = 0; exists(p) && !DeleteFileA(p) && t < 25; t++) Sleep(200);
    RemoveDirectoryA(want.dir);                                            /* stays when something else is in it */
    return 1;
}
/* A program cannot delete itself: a copy in the temporary folder does the work, and is deleted by the command line after it */
static int run(char *line) { STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION i; DWORD c = 1; if (!CreateProcessA(0, line, 0, 0, FALSE, CREATE_NO_WINDOW, 0, 0, &s, &i)) return -1; if (want.silent) { WaitForSingleObject(i.hProcess, INFINITE); GetExitCodeProcess(i.hProcess, &c); } else c = 0; CloseHandle(i.hProcess); CloseHandle(i.hThread); return (int)c; }

/* ---- the window ---- */
static HFONT big;
static void enable(HWND d, int on) { static const int c[] = { C_IMAGE, C_PATH, C_PATHB, C_DRIVE, C_AGAIN, C_KEEP, C_COPY, C_DIR, C_DIRB, C_DESK, IDOK }; for (int i = 0; i < 11; i++) EnableWindow(GetDlgItem(d, c[i]), on); }
static int kept(HWND d) { char p[2 * LEN]; GetDlgItemTextA(d, C_DIR, want.dir, LEN); snprintf(p, sizeof p, "%s\\disc.bin", want.dir); return exists(p); }
static void refresh(HWND d) {
    int k = kept(d); if (working) return;
    if (!k && IsDlgButtonChecked(d, C_KEEP)) CheckRadioButton(d, C_IMAGE, C_KEEP, C_IMAGE);
    EnableWindow(GetDlgItem(d, C_KEEP), k); int image = IsDlgButtonChecked(d, C_IMAGE) != 0;
    EnableWindow(GetDlgItem(d, C_PATH), image); EnableWindow(GetDlgItem(d, C_PATHB), image); EnableWindow(GetDlgItem(d, C_COPY), !IsDlgButtonChecked(d, C_KEEP));
}
static DWORD WINAPI look(void *d) { char c = 0; if (!drive_open(&c)) { c = 0; for (char l = 'A'; l <= 'Z'; l++) { char r[] = { l, ':', '\\', 0 }; if (GetDriveTypeA(r) == DRIVE_CDROM) c = 1; } } PostMessageA(d, M_DRIVE, c, 0); return 0; }
static void look_again(HWND d) { SetDlgItemTextA(d, C_DRIVET, "Looking..."); EnableWindow(GetDlgItem(d, C_AGAIN), FALSE); EnableWindow(GetDlgItem(d, IDOK), FALSE); CloseHandle(CreateThread(0, 0, look, d, 0, 0)); }
static DWORD WINAPI work(void *d) { CoInitializeEx(0, COINIT_APARTMENTTHREADED); int ok = install(); disc_close(); CoUninitialize(); PostMessageA(d, M_DONE, ok, 0); return 0; }
static void choose_dir(HWND d) {
    IFileDialog *f; IShellItem *i; PWSTR w; char p[LEN]; DWORD o;
    if (CoCreateInstance(&CLSID_FileOpenDialog, 0, CLSCTX_INPROC_SERVER, &IID_IFileDialog, (void **)&f) != S_OK) return;
    IFileDialog_GetOptions(f, &o); IFileDialog_SetOptions(f, o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    if (IFileDialog_Show(f, d) == S_OK && IFileDialog_GetResult(f, &i) == S_OK) {
        if (IShellItem_GetDisplayName(i, SIGDN_FILESYSPATH, &w) == S_OK) {
            WideCharToMultiByte(CP_ACP, 0, w, -1, p, LEN - 40, 0, 0); CoTaskMemFree(w); size_t n = strlen(p); char exe[LEN + 20]; snprintf(exe, sizeof exe, "%s\\MotorToon.exe", p);
            if (!exists(exe) && !(n > strlen(NAME) && !lstrcmpiA(p + n - strlen(NAME), NAME))) snprintf(p + n, LEN - n, "%s" NAME, p[n - 1] == '\\' ? "" : "\\");      /* a folder of its own */
            SetDlgItemTextA(d, C_DIR, p);
        }
        IShellItem_Release(i);
    }
    IFileDialog_Release(f);
}
static INT_PTR CALLBACK window(HWND d, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_INITDIALOG: {
        LOGFONTA f; HFONT h = (HFONT)SendMessageA(d, WM_GETFONT, 0, 0); win = d; GetObjectA(h, sizeof f, &f); f.lfHeight = f.lfHeight * 3 / 2; f.lfWeight = FW_SEMIBOLD; big = CreateFontIndirectA(&f); SendDlgItemMessageA(d, C_TITLE, WM_SETFONT, (WPARAM)big, 0);
        SendMessageA(d, WM_SETICON, ICON_BIG, (LPARAM)LoadIconA(GetModuleHandleA(0), MAKEINTRESOURCEA(I_APP))); SendMessageA(d, WM_SETICON, ICON_SMALL, (LPARAM)LoadIconA(GetModuleHandleA(0), MAKEINTRESOURCEA(I_APP)));
        SendDlgItemMessageA(d, C_BAR, PBM_SETRANGE32, 0, 1000); SetDlgItemTextA(d, C_DIR, want.dir); SetDlgItemTextA(d, C_PATH, want.path); CheckDlgButton(d, C_COPY, BST_CHECKED); CheckDlgButton(d, C_DESK, BST_CHECKED);
        CheckRadioButton(d, C_IMAGE, C_KEEP, kept(d) ? C_KEEP : C_IMAGE); SetDlgItemTextA(d, C_STATUS, "This installer does not contain the game's files, pictures or music: it takes them from your own copy."); refresh(d); look_again(d); return TRUE; }
    case M_DRIVE: {
        char s[60]; if (w > 1) snprintf(s, sizeof s, "Found in drive %c:", (char)w); else strcpy(s, w ? "Not in the drive" : "This computer has no CD drive"); SetDlgItemTextA(d, C_DRIVET, s);
        if (!working) { EnableWindow(GetDlgItem(d, C_AGAIN), TRUE); EnableWindow(GetDlgItem(d, IDOK), TRUE); if (w > 1 && !GetWindowTextLengthA(GetDlgItem(d, C_PATH)) && !IsDlgButtonChecked(d, C_KEEP)) { CheckRadioButton(d, C_IMAGE, C_KEEP, C_DRIVE); refresh(d); } } return TRUE; }
    case M_STEP: SendDlgItemMessageA(d, C_BAR, PBM_SETPOS, w, 0); SetDlgItemTextA(d, C_STATUS, (const char *)l); return TRUE;
    case M_DONE:
        working = 0; enable(d, TRUE); refresh(d); EnableWindow(GetDlgItem(d, IDCANCEL), TRUE); SendDlgItemMessageA(d, C_BAR, PBM_SETPOS, w ? 1000 : 0, 0);
        if (w) { finished = 1; enable(d, FALSE); EnableWindow(GetDlgItem(d, IDOK), TRUE); SetDlgItemTextA(d, IDOK, "Play"); SetDlgItemTextA(d, IDCANCEL, "Close"); SetDlgItemTextA(d, C_STATUS, "Done. " NAME " is installed; it is in the Start menu.\nF1 in the game chooses between its four games."); SetFocus(GetDlgItem(d, IDOK)); }
        else { SetDlgItemTextA(d, C_STATUS, ""); MessageBoxA(d, problem, NAME, stop ? MB_ICONINFORMATION : MB_ICONWARNING); } return TRUE;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case C_IMAGE: case C_DRIVE: case C_KEEP: refresh(d); return TRUE;
        case C_DIR: if (HIWORD(w) == EN_CHANGE) refresh(d); return TRUE;
        case C_AGAIN: look_again(d); return TRUE;
        case C_DIRB: choose_dir(d); return TRUE;
        case C_PATHB: {
            char p[LEN] = ""; OPENFILENAMEA o = { sizeof o }; o.hwndOwner = d; o.lpstrFilter = "Disc backup (*.cue;*.bin;*.img)\0*.cue;*.bin;*.img\0All files\0*.*\0"; o.lpstrFile = p; o.nMaxFile = sizeof p; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            if (GetOpenFileNameA(&o)) SetDlgItemTextA(d, C_PATH, p); return TRUE; }
        case IDOK:
            if (working) return TRUE;
            if (finished) { char p[LEN]; in_dir(p, "MotorToon.exe"); ShellExecuteA(d, "open", p, 0, want.dir, SW_SHOWNORMAL); EndDialog(d, 0); return TRUE; }
            GetDlgItemTextA(d, C_PATH, want.path, LEN); GetDlgItemTextA(d, C_DIR, want.dir, LEN);
            want.from = IsDlgButtonChecked(d, C_KEEP) ? FROM_KEPT : IsDlgButtonChecked(d, C_DRIVE) ? FROM_DRIVE : FROM_IMAGE; want.copy = IsDlgButtonChecked(d, C_COPY) != 0; want.desktop = IsDlgButtonChecked(d, C_DESK) != 0;
            stop = 0; working = 1; enable(d, FALSE); CloseHandle(CreateThread(0, 0, work, d, 0, 0)); return TRUE;
        case IDCANCEL: if (!working) EndDialog(d, 0); else if (!stop) { stop = 1; EnableWindow(GetDlgItem(d, IDCANCEL), FALSE); } return TRUE;
        }
    }
    return FALSE;
}

static int after(const char *a, const char *what, char *to) { size_t n = strlen(what); if (_strnicmp(a, what, n)) return 0; if (to) snprintf(to, LEN, "%s", a + n); return 1; }
int main(void) {                                                          /* the arguments from the C library: with its own code page */
    int c = __argc, remove = 0, helper = 0, ok; char **v = __argv, source[LEN] = "", temp[LEN], self[LEN];
    INITCOMMONCONTROLSEX cc = { sizeof cc, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES }; InitCommonControlsEx(&cc); CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    for (u32 i = 0; i < 256; i++) { u32 e = i; for (int k = 0; k < 8; k++) e = e >> 1 ^ (e & 1 ? 0xD8018001u : 0); codes[i] = e; }
    want.copy = want.desktop = 1; GetTempPathA(sizeof temp, temp); GetModuleFileNameA(0, self, sizeof self);
    { DWORD n = sizeof want.dir; if (RegGetValueA(HKEY_CURRENT_USER, KEY, "InstallLocation", RRF_RT_REG_SZ, 0, want.dir, &n) || !*want.dir) { char p[LEN]; if (SHGetFolderPathA(0, CSIDL_LOCAL_APPDATA, 0, 0, p) == S_OK) snprintf(want.dir, LEN, "%.900s\\Programs\\" NAME, p); } }
    for (int i = 1; i < c; i++) {
        if (after(v[i], "/source:", source) || after(v[i], "/dir:", want.dir)) continue;
        if (!lstrcmpiA(v[i], "/silent")) want.silent = 1; else if (!lstrcmpiA(v[i], "/nocopy")) want.copy = 0; else if (!lstrcmpiA(v[i], "/nodesktop")) want.desktop = 0; else if (!lstrcmpiA(v[i], "/portable")) want.portable = 1;
        else if (!lstrcmpiA(v[i], "/force")) want.force = 1; else if (!lstrcmpiA(v[i], "/uninstall")) remove = 1; else if (after(v[i], "/remove:", want.dir)) remove = helper = 1; else if (!lstrcmpiA(v[i], "/saves")) want.saves = 1;
    }
    if (remove && !helper) {                                              /* uninstall.exe: its folder is the one */
        char copy[LEN], line[3 * LEN], *e = strrchr(self, '\\'); int r; snprintf(copy, sizeof copy, "%.900sMotorToonUninstall%lu.exe", temp, GetCurrentProcessId());
        if (!CopyFileA(self, copy, FALSE)) return 1; if (e) *e = 0;
        snprintf(line, sizeof line, "\"%s\" \"/remove:%s\"%s%s", copy, self, want.silent ? " /silent" : "", want.saves ? " /saves" : "");
        if (!want.silent) return run(line) < 0;                           /* and ends, so that uninstall.exe can be deleted */
        { STARTUPINFOA s = { sizeof s }; PROCESS_INFORMATION i; r = !CreateProcessA(0, line, 0, 0, FALSE, 0, 0, 0, &s, &i); } return r;
    }
    if (*source) { if (!lstrcmpiA(source, "drive")) want.from = FROM_DRIVE; else if (!lstrcmpiA(source, "keep")) want.from = FROM_KEPT; else snprintf(want.path, LEN, "%s", source); }
    if (!remove && !want.silent) { DialogBoxParamA(GetModuleHandleA(0), MAKEINTRESOURCEA(D_MAIN), 0, window, 0); return 0; }
    ok = remove ? uninstall() : install();
    { char p[LEN]; FILE *f; snprintf(p, sizeof p, "%.900sMotorToonSetup.log", temp); if (want.silent && (f = fopen(p, "wb"))) { fprintf(f, "%s\n", ok ? remove ? "removed" : "installed" : problem); fclose(f); } }
    if (remove && !want.silent && (ok || *problem)) MessageBoxA(0, ok ? NAME " was removed." : problem, NAME, ok ? MB_ICONINFORMATION : MB_ICONWARNING);
    if (helper) { char line[2 * LEN]; snprintf(line, sizeof line, "cmd.exe /d /c ping -n 3 127.0.0.1 >nul & del \"%s\"", self); want.silent = 0; run(line); }
    return !ok;
}
