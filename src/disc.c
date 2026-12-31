/* Sector source: .cue/.bin image. A real drive uses the same three calls. */
#include "psx.h"
static FILE *f; static u32 total; static DiscReader reader; static char image[1024];
int disc_use_reader(DiscReader r, u32 sectors) {   /* e.g. a CD drive */
    u32 l, s; reader = r; total = sectors; if (disc_find("SCUS_943.55", &l, &s)) return 1; reader = 0; return 0;
}
static int ends(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); if (a < b) return 0; for (size_t i = 0; i < b; i++) if ((s[a - b + i] | 32) != e[i]) return 0; return 1; }
int disc_open(const char *path, char *err, int n) {
    char bin[1024]; snprintf(bin, sizeof bin, "%s", path);
    if (ends(path, ".cue")) {
        FILE *c = fopen(path, "rb"); char line[1024]; int ok = 0;
        if (!c) { snprintf(err, n, "Cannot open %s", path); return 0; }
        while (!ok && fgets(line, sizeof line, c)) {
            char *k = strstr(line, "FILE"), *a, *b; if (!k) continue;
            if ((a = strchr(k, '"')) && (b = strrchr(a + 1, '"'))) { *b = 0; a++; } else continue;
            const char *s = path; for (const char *p = path; *p; p++) if (*p == '/' || *p == '\\') s = p + 1;
            snprintf(bin, sizeof bin, "%.*s%s", (int)(s - path), path, a); ok = 1;
        }
        fclose(c); if (!ok) { snprintf(err, n, "No FILE line in %s", path); return 0; }
    }
    reader = 0; if (f) fclose(f);
    if (!(f = fopen(bin, "rb"))) { snprintf(err, n, "Cannot open disc image %s", bin); return 0; }
    u8 h[16]; static const u8 sync[12] = {0,255,255,255,255,255,255,255,255,255,255,0};
    fseek(f, 0, SEEK_END); total = (u32)(ftell(f) / 2352); fseek(f, 0, SEEK_SET);
    if (fread(h, 1, 16, f) != 16 || memcmp(h, sync, 12)) { snprintf(err, n, "%s is not a raw 2352-byte .bin image (a 2048-byte .iso has no music or movies)", bin); return 0; }
    u32 l, s; if (!disc_find("SCUS_943.55", &l, &s)) { snprintf(err, n, "%s is not Motor Toon Grand Prix (USA)", bin); return 0; }
    snprintf(image, sizeof image, "%s", bin); return 1;
}
u32 disc_sectors(void) { return total; }
const char *disc_image(void) { return reader ? 0 : image; }      /* the .bin that is open; 0 for a drive */
int disc_read_many(u32 lba, u32 n, u8 *o) {        /* from an image only */
    return f && !reader && lba + n <= total && !fseek(f, (long)lba * 2352, SEEK_SET) && fread(o, 2352, n, f) == n;
}
void disc_close(void) { if (f) fclose(f); f = 0; reader = 0; total = 0; }
int disc_read_raw(u32 lba, u8 *o) {
    if (reader) { if (lba < total && reader(lba, o)) return 1; memset(o, 0, 2352); return 0; }
    if (!f || lba >= total || fseek(f, (long)lba * 2352, SEEK_SET) || fread(o, 1, 2352, f) != 2352) { memset(o, 0, 2352); return 0; }
    return 1;
}
static u32 le(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
int disc_find(const char *path, u32 *lba, u32 *size) {
    u8 s[2352]; if (!disc_read_raw(16, s) || memcmp(s + 25, "CD001", 5)) return 0;
    u32 l = le(s + 24 + 158), n = le(s + 24 + 166);
    while (*path) {
        int k = 0, hit = 0; while (path[k] && path[k] != '/') k++;
        for (u32 q = 0; q < (n + 2047) / 2048 && !hit; q++) {
            if (!disc_read_raw(l + q, s)) return 0;
            for (u8 *e = s + 24; e < s + 24 + 2048 && *e; e += *e)
                if (e[32] >= k && !memcmp(e + 33, path, k) && (e[32] == k || e[33 + k] == ';')) { l = le(e + 2); n = le(e + 10); hit = 1; break; }
        }
        if (!hit) return 0;
        path += k; if (*path) path++;
    }
    *lba = l; *size = n; return 1;
}
int disc_read_file(const char *path, u8 *out, u32 max) {
    u32 l, n; u8 s[2352]; if (!disc_find(path, &l, &n)) return -1;
    if (n > max) n = max;
    for (u32 i = 0; i < n; i += 2048) { if (!disc_read_raw(l + i / 2048, s)) return -1; memcpy(out + i, s + 24, n - i < 2048 ? n - i : 2048); }
    return (int)n;
}
