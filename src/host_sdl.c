/* The application: window, sound, controllers, disc selection (SDL3). */
#include "psx.h"
#include <stdarg.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#if !defined _WIN32 && defined CLEAN
#define STEERING                         /* controllers steer and accelerate by degrees: src/gamepad.c */
#include "gamepad.h"
#endif
int drive_open(char *letter);
static SDL_Window *win; static SDL_Renderer *ren; static SDL_Texture *tex; static int tw, th; static SDL_AudioStream *aud; static SDL_Gamepad *pads[2];
static FILE *logfile; static char base[1024], disc[1024]; static u64 next_t; static int fast;
void logf_(const char *f, ...) { if (!logfile) return; va_list v; va_start(v, f); fprintf(logfile, "[%u] ", frame_count); vfprintf(logfile, f, v); fputc('\n', logfile); va_end(v); fflush(logfile); }
void host_fatal(const char *m) { logf_("FATAL %s", m); fprintf(stderr, "%s\n", m); SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Motor Toon Grand Prix", m, win); }
static void quit(void) { SDL_Quit(); exit(0); }

/* PlayStation bits: select l3 r3 start up right down left l2 r2 l1 r1 triangle circle cross square */
static const struct { SDL_Scancode k; int bit; } keys[] = { {SDL_SCANCODE_BACKSPACE, 0}, {SDL_SCANCODE_RETURN, 3}, {SDL_SCANCODE_UP, 4}, {SDL_SCANCODE_RIGHT, 5}, {SDL_SCANCODE_DOWN, 6}, {SDL_SCANCODE_LEFT, 7},
    {SDL_SCANCODE_1, 8}, {SDL_SCANCODE_3, 9}, {SDL_SCANCODE_Q, 10}, {SDL_SCANCODE_E, 11}, {SDL_SCANCODE_W, 12}, {SDL_SCANCODE_D, 13}, {SDL_SCANCODE_S, 14}, {SDL_SCANCODE_A, 15} };
static const struct { SDL_GamepadButton b; int bit; } btn[] = { {SDL_GAMEPAD_BUTTON_BACK, 0}, {SDL_GAMEPAD_BUTTON_START, 3}, {SDL_GAMEPAD_BUTTON_DPAD_UP, 4}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 5}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, 6}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, 7},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 10}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 11}, {SDL_GAMEPAD_BUTTON_NORTH, 12}, {SDL_GAMEPAD_BUTTON_EAST, 13}, {SDL_GAMEPAD_BUTTON_SOUTH, 14}, {SDL_GAMEPAD_BUTTON_WEST, 15} };
u32 host_pad(int p) {
    u32 b = 0; SDL_Gamepad *g = pads[p]; if (p && !g) return ~0u;
    if (!p) { const bool *k = SDL_GetKeyboardState(0); if (!k[SDL_SCANCODE_LALT] && !k[SDL_SCANCODE_RALT]) for (size_t i = 0; i < SDL_arraysize(keys); i++) if (k[keys[i].k]) b |= 1u << keys[i].bit; }
#ifdef STEERING
    if (!p) {                            /* the game sees the kind of controller that was used last */
        static int in_use; Gamepad n = {0};
        if (g) {
            static const struct { SDL_GamepadButton b; int as; } as[] = { {SDL_GAMEPAD_BUTTON_SOUTH, GP_A}, {SDL_GAMEPAD_BUTTON_EAST, GP_B}, {SDL_GAMEPAD_BUTTON_WEST, GP_X}, {SDL_GAMEPAD_BUTTON_NORTH, GP_Y}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, GP_LB}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, GP_RB},
                {SDL_GAMEPAD_BUTTON_BACK, GP_BACK}, {SDL_GAMEPAD_BUTTON_START, GP_START}, {SDL_GAMEPAD_BUTTON_DPAD_UP, GP_UP}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, GP_RIGHT}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, GP_DOWN}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, GP_LEFT} };
            for (size_t i = 0; i < SDL_arraysize(as); i++) if (SDL_GetGamepadButton(g, as[i].b)) n.buttons |= as[i].as;
            n.x = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX); n.y = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
            n.lt = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER); n.rt = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        }
        if (!g || b) in_use = 0; else if (n.buttons || abs(n.x) > 8000 || abs(n.y) > 16000 || n.lt > 4000 || n.rt > 4000) in_use = 1;
        pad_real = in_use && gamepad_can_steer(); pad_kinds[0] = pad_real ? 0x23 : 0x41;
        if (pad_real) return gamepad_step(&n, pad_four);
    }
#endif
    if (g) {
        for (size_t i = 0; i < SDL_arraysize(btn); i++) if (SDL_GetGamepadButton(g, btn[i].b)) b |= 1u << btn[i].bit;
        int x = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
        if (x < -12000) b |= 1 << 7; if (x > 12000) b |= 1 << 5; if (y < -16000) b |= 1 << 4; if (y > 16000) b |= 1 << 6;
        if (SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 8000) b |= 1 << 8; if (SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000) b |= 1 << 9;
    }
    return b;
}
void host_audio(const s16 *s, int n) { if (aud && !fast && SDL_GetAudioStreamQueued(aud) < 44100 * 4 / 4) SDL_PutAudioStreamData(aud, s, n * 4); }
/* ---- several threads for the sharper picture ---- */
static SDL_Semaphore *go[8], *done; static int nthread; static void (*job)(int, int);
static int SDLCALL worker(void *u) { int id = (int)(intptr_t)u; for (;;) { SDL_WaitSemaphore(go[id]); job(id, nthread); SDL_SignalSemaphore(done); } return 0; }
void host_parallel(void (*fn)(int, int)) {
    if (!nthread) {
        int n = SDL_GetNumLogicalCPUCores() - 1, i; if (n > 6) n = 6; done = SDL_CreateSemaphore(0);
        for (i = 1; i < n; i++) { go[i] = SDL_CreateSemaphore(0); SDL_Thread *t = SDL_CreateThread(worker, "draw", (void *)(intptr_t)i); if (!t) break; SDL_DetachThread(t); }
        nthread = i;
    }
    job = fn; for (int i = 1; i < nthread; i++) SDL_SignalSemaphore(go[i]);
    fn(0, nthread); for (int i = 1; i < nthread; i++) SDL_WaitSemaphore(done);
}
static int sharp = HI_MAX; static char setfile[1100];
static void set_sharp(int s) {
    sharp = gpu_set_scale(s); char t[80]; if (sharp > 1) SDL_snprintf(t, sizeof t, "Motor Toon Grand Prix - %dx sharper (F2)", sharp); else SDL_strlcpy(t, "Motor Toon Grand Prix - original picture (F2)", sizeof t);
    SDL_SetWindowTitle(win, t); logf_("picture %dx", sharp);
}
static void load_settings(void) { FILE *f = fopen(setfile, "r"); int v; if (f) { if (fscanf(f, "sharpness %d", &v) == 1) sharp = v; fclose(f); } set_sharp(sharp); }
static void save_settings(void) { FILE *f = fopen(setfile, "w"); if (f) { fprintf(f, "sharpness %d\n", sharp); fclose(f); } }
static void choose_game(void) {       /* F1: the bonus games are locked in the game itself until earned */
    static const char *const prog[] = {0, "SCUS_943.55", "TANK/TANK.EXE", "SUB/SUB.EXE", "R.EXE"};
    static const SDL_MessageBoxButtonData b[] = { {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, "Cancel"}, {0, 4, "Grand Prix R"}, {0, 3, "Submarine-X"}, {0, 2, "Tank Combat"}, {0, 1, "Main game"} };
    SDL_MessageBoxData d = {SDL_MESSAGEBOX_INFORMATION, win, "Choose a game", "Which game do you want to start?\n\nThe current game stops, and anything not saved is lost.", 5, b, 0};
    int id = 0; if (!SDL_ShowMessageBox(&d, &id)) logf_("game box: %s", SDL_GetError()); if (id > 0 && id < 5) { hw_restart = prog[id]; if (aud) SDL_ClearAudioStream(aud); } next_t = 0; fast = 0;
}
static void events(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) switch (e.type) {
    case SDL_EVENT_QUIT: quit(); break;
    case SDL_EVENT_KEY_DOWN: if (!e.key.repeat && (e.key.scancode == SDL_SCANCODE_F11 || (e.key.scancode == SDL_SCANCODE_RETURN && e.key.mod & SDL_KMOD_ALT))) SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
        if (e.key.scancode == SDL_SCANCODE_ESCAPE && SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) SDL_SetWindowFullscreen(win, false);
        if (e.key.scancode == SDL_SCANCODE_F2 && !e.key.repeat) { set_sharp(sharp % HI_MAX + 1); save_settings(); }
        if (e.key.scancode == SDL_SCANCODE_TAB) fast = 1; if (e.key.scancode == SDL_SCANCODE_F1 && !e.key.repeat) choose_game(); break;
    case SDL_EVENT_KEY_UP: if (e.key.scancode == SDL_SCANCODE_TAB) { fast = 0; next_t = 0; } break;
    case SDL_EVENT_GAMEPAD_ADDED: for (int i = 0; i < 2; i++) if (!pads[i]) { pads[i] = SDL_OpenGamepad(e.gdevice.which); logf_("controller %d: %s", i + 1, pads[i] ? SDL_GetGamepadName(pads[i]) : SDL_GetError()); break; } break;
    case SDL_EVENT_GAMEPAD_REMOVED: for (int i = 0; i < 2; i++) if (pads[i] && SDL_GetGamepadID(pads[i]) == e.gdevice.which) { SDL_CloseGamepad(pads[i]); pads[i] = 0; } break;
    }
}
static void show(void) {
    static u32 px[1024 * 512 * HI_MAX * HI_MAX]; int w, h, on = gpu_display(px, 1024 * 512 * HI_MAX * HI_MAX, &w, &h);
    if (on && (w != tw || h != th)) { SDL_DestroyTexture(tex); tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, w, h); SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR); tw = w; th = h; }
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
    if (on && tex) { SDL_UpdateTexture(tex, 0, px, w * 4); int W, H; SDL_GetCurrentRenderOutputSize(ren, &W, &H); SDL_FRect r; r.h = (float)H; r.w = r.h * 4 / 3; if (r.w > W) { r.w = (float)W; r.h = r.w * 3 / 4; } r.x = (W - r.w) / 2; r.y = (H - r.h) / 2; SDL_RenderTexture(ren, tex, 0, &r); }
    SDL_RenderPresent(ren);
}
void host_frame(void) {
    events(); if (fast && frame_count & 7) return; show(); if (fast) return;
    u64 n = SDL_GetTicksNS(), per = 1000000000ull * FRAME_CYCLES / CPU_HZ;
    if (!next_t || n > next_t + per * 4) next_t = n; if (n < next_t) SDL_DelayPrecise(next_t - n); next_t += per;
}
/* ---- choosing the disc ---- */
static volatile int picked; static void SDLCALL chosen(void *u, const char *const *f, int i) { (void)u; (void)i; if (f && *f) { SDL_strlcpy(disc, *f, sizeof disc); picked = 1; } else picked = f ? 2 : 3; }
static int choose(void) {
    char err[1200] = "", letter, cfg[1100]; SDL_snprintf(cfg, sizeof cfg, "%sdisc.txt", base);
    if (!*disc) { FILE *f = fopen(cfg, "rb"); if (f) { size_t n = fread(disc, 1, sizeof disc - 1, f); disc[n] = 0; fclose(f); } }
#ifndef _WIN32                           /* an image in the game's folder is found without asking; Windows has the installer for that */
    if (!*disc) for (int k = 0; k < 2; k++) {
        int n = 0; char **l = SDL_GlobDirectory(base, k ? "*.bin" : "*.cue", SDL_GLOB_CASEINSENSITIVE, &n);
        for (int i = 0; l && i < n; i++) { char full[2100]; SDL_snprintf(full, sizeof full, "%s%s", base, l[i]); if (disc_open(full, err, sizeof err)) { logf_("playing from %s", l[i]); SDL_free(l); return 1; } }
        SDL_free(l); err[0] = 0;
    }
#endif
    if (!*disc && drive_open(&letter)) { logf_("playing from drive %c:", letter); return 1; }
    for (;;) {
        if (*disc) {
            if (!SDL_strcmp(disc, "drive")) { if (drive_open(&letter)) return 1; SDL_strlcpy(err, "No drive contains the Motor Toon Grand Prix (USA) CD.", sizeof err); }
            else if (!SDL_strpbrk(disc, "/\\")) { char full[2100]; SDL_snprintf(full, sizeof full, "%s%s", base, disc); if (disc_open(full, err, sizeof err)) return 1; }      /* next to the program, as the installer puts it */
            else if (disc_open(disc, err, sizeof err)) { FILE *f = fopen(cfg, "wb"); if (f) { fputs(disc, f); fclose(f); } return 1; }
        }
        const SDL_MessageBoxButtonData b[] = { {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"}, {0, 2, "Use CD drive"}, {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose .cue file"} };
        char msg[1500]; SDL_snprintf(msg, sizeof msg, "%s%sChoose your Motor Toon Grand Prix (USA) disc: a .cue/.bin image, or the original CD in a drive.", err, *err ? "\n\n" : "");
        SDL_MessageBoxData d = {SDL_MESSAGEBOX_INFORMATION, win, "Motor Toon Grand Prix", msg, 3, b, 0}; int id = 0; SDL_ShowMessageBox(&d, &id); if (id <= 0) return 0;
        if (id == 2) { SDL_strlcpy(disc, "drive", sizeof disc); continue; }
        static const SDL_DialogFileFilter ft[] = {{"Disc image", "cue;bin"}}; picked = 0; SDL_ShowOpenFileDialog(chosen, 0, win, ft, 1, 0, false); while (!picked) { SDL_Event e; SDL_WaitEventTimeout(&e, 20); } if (picked == 2) disc[0] = err[0] = 0;
        if (picked == 3) { disc[0] = 0; SDL_snprintf(err, sizeof err, "The window for choosing a file cannot be shown (%s).\nPut the .cue and .bin files into the folder of the game and start it again.", SDL_GetError()); }
    }
}
int main(int c, char **v) {
    static char p[1100], c1[1100], c2[1100]; int frames = 0;
#ifdef CLEAN
    if (!mem_map()) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Motor Toon", "The memory the game needs is not free. Please start it again.", 0); return 1; }
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) { fprintf(stderr, "Motor Toon cannot start: %s\n", SDL_GetError()); SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Motor Toon", SDL_GetError(), 0); return 1; }
    SDL_strlcpy(base, SDL_GetBasePath(), sizeof base); SDL_snprintf(p, sizeof p, "%slog.txt", base); logfile = fopen(p, "w");
    SDL_snprintf(c1, sizeof c1, "%scard1.mcd", base); SDL_snprintf(c2, sizeof c2, "%scard2.mcd", base); card_path[0] = c1; card_path[1] = c2;
    if (c > 1) SDL_strlcpy(disc, v[1], sizeof disc); (void)frames;
    int ww = 1280, wh = 960;
#ifndef _WIN32                           /* older screens are smaller, and older processors need an easier picture until F2 says otherwise */
    SDL_Rect room; if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &room) && room.h > 200) { int most = room.h - room.h / 12; if (wh > most) wh = most; if (wh * 4 / 3 > room.w) wh = room.w * 3 / 4; ww = wh * 4 / 3; }
    { int n = SDL_GetNumLogicalCPUCores(); sharp = n >= 4 ? HI_MAX : n >= 2 ? 2 : 1; }
#endif
    if (!SDL_CreateWindowAndRenderer("Motor Toon Grand Prix", ww, wh, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &win, &ren)) { host_fatal(SDL_GetError()); return 1; }
    logf_("display %s, drawn by %s", SDL_GetCurrentVideoDriver(), SDL_GetRendererName(ren));
    if (!choose()) return 0;
    SDL_snprintf(setfile, sizeof setfile, "%ssettings.txt", base); load_settings();
    SDL_AudioSpec a = {SDL_AUDIO_S16LE, 2, 44100}; aud = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &a, 0, 0); if (aud) { static u8 z[44100 / 25 * 4]; SDL_PutAudioStreamData(aud, z, sizeof z); SDL_ResumeAudioStreamDevice(aud); } logf_("sound %s", aud ? SDL_GetCurrentAudioDriver() : SDL_GetError());
    machine_reset(); bios_run(); return 0;
}
