/* ti3ds PC host: headless, for tests and state preparation; also serves the HTTP API.
   Arguments run in order:
     ti3ds-pc IMAGE.img [--tiemu F.sav] [--load F.t3s] [--send F.89g [--archive yes|no]
              [--accurate]] [--frames N] [--keys "HOME CLEAR ENTER"] [--type "fftstory()"]
              [--save F.t3s] [--shot F.png] [--hash] [--serve PORT [--realtime]]
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "emu.h"
#include "link.h"
#include "state.h"
#include "session.h"
#include "http.h"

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

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    char err[160];
    int i, archive = LINK_ARCHIVE_KEEP, fast = 1;
    if (argc < 2) { fprintf(stderr, "usage: ti3ds-pc IMAGE.img [options...]\n"); return 2; }
    if (emu_boot(argv[1])) return 1;
    session_init(argv[1]);
    for (i = 2; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--archive") && v) { archive = !strcmp(v, "yes") ? LINK_ARCHIVE_YES : !strcmp(v, "no") ? LINK_ARCHIVE_NO : LINK_ARCHIVE_KEEP; i++; }
        else if (!strcmp(a, "--accurate")) fast = 0;
        else if (!strcmp(a, "--tiemu") && v) {
            if (tiemu_sav_import(v, err, sizeof err)) { fprintf(stderr, "ti3ds: %s\n", err); return 1; }
            i++;
        } else if (!strcmp(a, "--load") && v) {
            if (t3s_load_file(v, err, sizeof err)) { fprintf(stderr, "ti3ds: %s\n", err); return 1; }
            i++;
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
    return 0;
}
