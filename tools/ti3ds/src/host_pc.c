/* ti3ds PC host: headless, for tests and state preparation; also serves the HTTP API.
   Arguments run in order:
     ti3ds-pc IMAGE.img [--tiemu F.sav] [--load F.t3s] [--send F.89g [--archive yes|no]
              [--accurate]] [--frames N] [--keys "HOME CLEAR ENTER"] [--type "fftstory()"]
              [--save F.t3s] [--shot F.png] [--hash] [--pair-code CODE] [--tiemu-cycles]
              [--replay inputs.log [--png-dir DIR] [--every N]] (after --load start.t3s) [--serve PORT [--realtime]]
              [--t3sd STATE.t3s BASE.t3s BASE_NAME OUT.t3s]   (a bug-report delta, state.h)
              [--tiemu-out OUT.sav REF.sav]   (the machine as a TiEmu .sav, image paths from REF)
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "emu.h"
#include "link.h"
#include "state.h"
#include "session.h"
#include "audio.h"
#include "http.h"
#include "cycles.h"

static uint8_t *slurp(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b;
    long l;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); l = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc((size_t)l);
    *n = fread(b, 1, (size_t)l, f);
    fclose(f);
    return b;
}

int ti68k_kbd_push_chars(const char *chars);
uint32_t ram_hash_pc(void)
{
    uint32_t h = 2166136261u, k;
    for (k = 0; k < emu_ram_size(); k++) h = (h ^ emu_ram()[k]) * 16777619u;
    return h;
}

/* replays an inputs.log (session.c) from the state loaded before; PNG frames into dir every n */
static int replay(const char *path, const char *dir, int every)
{
    FILE *f = fopen(path, "r");
    char line[400];
    unsigned long long total = 0, at = 0, fr;
    unsigned end_ram = 0, end_lcd = 0;
    int datasheet = 0, was = ti3ds_datasheet;    /* no line: a 3DS recording, TiEmu's counts */
    long pos;
    int shots = 0;
    if (!f) { fprintf(stderr, "ti3ds: cannot read %s\n", path); return 1; }
    while (fgets(line, sizeof line, f) && line[0] == '#') {
        sscanf(line, "# frames %llu", &total);
        sscanf(line, "# end_ram %x", &end_ram);
        sscanf(line, "# end_lcd %x", &end_lcd);
        sscanf(line, "# datasheet %d", &datasheet);
    }
    ti3ds_datasheet = datasheet;
    pos = ftell(f) - (long)strlen(line);
    fseek(f, pos, SEEK_SET);
    for (fr = 0; fr <= total; fr++) {
        while (at <= fr) {                               /* the events of this frame, in order */
            long here = ftell(f);
            char kind[4] = "";
            int n = 0;
            if (!fgets(line, sizeof line, f)) { at = ~0ull; break; }
            if (sscanf(line, "%llu %3s %n", &at, kind, &n) < 2) continue;
            if (at > fr) { fseek(f, here, SEEK_SET); break; }
            if (kind[0] == 'K') { int k, d; if (sscanf(line + n, "%d %d", &k, &d) == 2) emu_key(k, d); }
            else if (kind[0] == 'T') { char *t = line + n, *nl = strchr(t, '\n'); if (nl) *nl = 0; ti68k_kbd_push_chars(t); }
        }
        if (fr == total) break;
        emu_frame();
        if (dir && every > 0 && fr % (unsigned)every == 0) {
            char out[512];
            uint8_t *png;
            size_t n = session_png(&png, 2);
            FILE *o;
            snprintf(out, sizeof out, "%s/f%06d.png", dir, shots++);
            if ((o = fopen(out, "wb"))) { fwrite(png, 1, n, o); fclose(o); }
            free(png);
        }
    }
    fclose(f);
    ti3ds_datasheet = was;
    printf("replay %llu frames: ram %08x (recorded %08x) lcd %08x (recorded %08x): %s\n", total, ram_hash_pc(), end_ram,
           emu_lcd_hash(), end_lcd, ram_hash_pc() == end_ram ? "MATCH" : "MISMATCH");
    return ram_hash_pc() == end_ram ? 0 : 3;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    char err[160];
    int i, archive = LINK_ARCHIVE_KEEP, fast = 1, status = 0;
    if (argc < 2) { fprintf(stderr, "usage: ti3ds-pc IMAGE.img [options...]\n"); return 2; }
    if (emu_boot(argv[1])) return 1;
    session_init(argv[1]);
    /* The PC measures the calculator, so its 68000 costs what the real one's does (cycles.c):
       MOVEM and register shifts from the datasheet. --tiemu-cycles (or TI3DS_TIEMU_CYCLES=1)
       keeps TiEmu's counts, as the 3DS does; a replay uses whatever its recording used. */
    ti3ds_datasheet = !getenv("TI3DS_TIEMU_CYCLES");
    for (i = 2; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--archive") && v) { archive = !strcmp(v, "yes") ? LINK_ARCHIVE_YES : !strcmp(v, "no") ? LINK_ARCHIVE_NO : LINK_ARCHIVE_KEEP; i++; }
        else if (!strcmp(a, "--accurate")) fast = 0;
        else if (!strcmp(a, "--tiemu-cycles")) ti3ds_datasheet = 0;
        else if (!strcmp(a, "--pair-code") && v) { session_set_pair_code(v); i++; }
        else if (!strcmp(a, "--replay") && v) {
            const char *dir = NULL; int every = 4;
            if (i + 3 < argc && !strcmp(argv[i + 2], "--png-dir")) { dir = argv[i + 3]; i += 2; }
            if (i + 3 < argc && !strcmp(argv[i + 2], "--every")) { every = atoi(argv[i + 3]); i += 2; }
            if (replay(v, dir, every)) status = 3;   /* a mismatch: the later options still run */
            i++;
        }
        else if (!strcmp(a, "--tiemu") && v) {
            if (tiemu_sav_import(v, err, sizeof err)) { fprintf(stderr, "ti3ds: %s\n", err); return 1; }
            i++;
        } else if (!strcmp(a, "--tiemu-out") && v && i + 2 < argc) {   /* --tiemu-out OUT.sav REF.sav */
            if (tiemu_sav_export(v, argv[i + 2], err, sizeof err)) { fprintf(stderr, "ti3ds: %s\n", err); return 1; }
            i += 2;
        } else if (!strcmp(a, "--load") && v) {
            if (t3s_load_file(v, err, sizeof err)) { fprintf(stderr, "ti3ds: %s\n", err); return 1; }
            i++;
        } else if (!strcmp(a, "--t3sd") && v && i + 3 < argc) {   /* --t3sd STATE BASE NAME OUT: a T3SD delta */
            size_t n, bn, dn;
            uint8_t *st = slurp(v, &n), *base = slurp(argv[i + 2], &bn), *d = NULL;
            if (!st || !base || !(dn = t3s_delta(st, n, base, bn, argv[i + 3], &d))) { fprintf(stderr, "ti3ds: no delta\n"); return 1; }
            { FILE *f = fopen(argv[i + 4], "wb"); if (!f || fwrite(d, 1, dn, f) != dn) return 1; fclose(f); }
            printf("t3sd %zu -> %zu bytes\n", n, dn);
            free(st); free(base); free(d);
            i += 4;
        } else if (!strcmp(a, "--save") && v) {
            if (t3s_save_file(v)) { fprintf(stderr, "ti3ds: cannot write %s\n", v); return 1; }
            i++;
        } else if (!strcmp(a, "--send") && v) {
            size_t n; uint8_t *f = slurp(v, &n);
            double t0 = now();
            if (!f) { fprintf(stderr, "ti3ds: cannot read %s\n", v); return 1; }
            if (link_send(f, n, archive, fast) && fast) { fprintf(stderr, "ti3ds: send: %s\n", link_error()); return 1; }
            while (link_busy()) emu_frame();
            if (link_error()[0]) { fprintf(stderr, "ti3ds: send: %s\n", link_error()); return 1; }
            printf("sent %s: %zu bytes in %.2f s host, %.2f s emulated\n", v, n, now() - t0,
                   link_last_cycles() / (double)(emu_cycles_per_frame() * EMU_FPS));
            free(f);
            i++;
        } else if (!strcmp(a, "--frames") && v) {
            int n = atoi(v); while (n-- > 0) session_frame();
            i++;
        } else if (!strcmp(a, "--keys") && v) { session_keys(v); session_run_queue(); i++; }
        else if (!strcmp(a, "--type") && v) { session_type(v); session_run_queue(); i++; }
        else if (!strcmp(a, "--shot") && v) {
            uint8_t *png; size_t n = session_png(&png, 1);
            FILE *f = fopen(v, "wb"); fwrite(png, 1, n, f); fclose(f); free(png);
            i++;
        } else if (!strcmp(a, "--audio-tables") && v) { if (audio_tables(v)) { fprintf(stderr, "ti3ds: cannot read %s\n", v); return 1; } i++;
        } else if (!strcmp(a, "--journal")) { au_journal = 1;      /* off here: the game's checks read the other events */
        } else if (!strcmp(a, "--audio")) { static char j[65536]; audio_json(0, j, sizeof j); puts(j);
        } else if (!strcmp(a, "--hash")) {
            uint32_t h = 2166136261u, k;
            for (k = 0; k < emu_ram_size(); k++) h = (h ^ emu_ram()[k]) * 16777619u;
            printf("lcd %08x ram %08x cycles %llu\n", emu_lcd_hash(), h, (unsigned long long)emu_total_cycles());
        }
        else if (!strcmp(a, "--serve") && v) {
            int realtime = i + 2 < argc && !strcmp(argv[i + 2], "--realtime");
            return http_serve_pc(atoi(v), realtime);
        } else { fprintf(stderr, "ti3ds: unknown argument %s\n", a); return 2; }
    }
    return status;
}
