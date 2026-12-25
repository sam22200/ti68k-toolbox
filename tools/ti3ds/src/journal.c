/* ti3ds: FFT's own events in plain words, beside the AMS errors in monitor.c's list (GET /events,
   `ti-3ds events`, and the last ones in every bug report). Like the sounds, they are read in the
   calculator's RAM after each frame: nothing runs in the game. This file: a battle, unit by unit,
   given the State and the module's bindings audio.c found; the other screens: audio_screens.c. */
#include <stdio.h>
#include <string.h>
#include "emu.h"
#include "audio_in.h"
#include "audio_layout.h"

#define B(f) au_m[st + L_State__##f]
#define H(f) au_rd16(st + L_State__##f)
#define UNIT(i) (st + L_State__unit + (uint32_t)(i) * L_Unit)
#define UB(i, f) au_m[UNIT(i) + L_Unit__##f]
#define UH(i, f) au_rd16(UNIT(i) + L_Unit__##f)
enum { M_WALK = 2, M_ACT = 7, ACT_HIT = 16, MONSTER = 0x5E, NAME = 24, STILL = 20 };
enum { JOB_NAMES = 1, ITEMS = 3, ABILITY_NAMES = 10 };           /* common.h CJ_* */

int au_journal;
static uint32_t st, mod, desc;
static struct {
    int on, act, turned, mode, atk, tgt, abil, act_t, rot, end;
    struct { uint8_t x, z, nx, nz, still, level, casting; uint16_t hp, mp; } u[L_UNITS];     /* x, z: the place told; nx, nz: the last seen */
} j;

static uint32_t word(uint32_t a) { return au_get(a, 2); }

static const char *text(uint32_t a, char *out)       /* a name of the archive, ASCII only */
{
    int i = 0;
    unsigned c;
    for (; i < NAME - 1 && (c = au_get(a + (uint32_t)i, 1)); i++) out[i] = c >= 32 && c < 127 ? (char)c : '?';
    out[i] = 0;
    return out;
}

static const char *unit(int i, char *out)            /* fft.c unit_name; an enemy keeps its number */
{
    uint32_t common = au_rd32(mod + L_ModCtx__common), igfx = au_rd32(mod + L_ModCtx__igfx), names = word(desc + L_CD_UNIT_NAMES), bank, meta;
    if (UB(i, job) >= MONSTER) text(common + word(common + 4 + 2 * JOB_NAMES) + 14u * UB(i, job), out);
    else if (names) text(igfx + word(igfx + names + 2 * (uint32_t)i), out);
    else {                                           /* identity_pool.h */
        bank = au_rd32(au_rd32(mod + L_ModCtx__pgfx)); meta = bank + word(bank + 4) - 10;
        names = bank + word(meta + 6);
        text(names + word(names + 2 * (UB(i, name) + (UB(i, female) ? 255u : 0))), out);
    }
    if (!out[0]) strcpy(out, "?");
    if (UB(i, team) == 1) { size_t n = strlen(out); snprintf(out + n, NAME + 6 - n, " #%d", i); }
    return out;
}

static const char *ability(int id, char *out)        /* common.h cj_battle_name */
{
    uint32_t common = au_rd32(mod + L_ModCtx__common), names = common + word(common + 4 + 2 * ABILITY_NAMES);
    if (id >= 512 && id < 640) return text(common + word(common + 4 + 2 * ITEMS) + (uint32_t)(id - 512) * 30 + 10, out);
    if (id < 512 && word(names + 2 * (uint32_t)id)) text(common + word(names + 2 * (uint32_t)id), out); else out[0] = 0;
    if (!out[0]) snprintf(out, NAME, "capacité %d", id);
    return out;
}

static void place(int i)                             /* where it stands now, when it is not where it was told */
{
    char a[NAME + 8];
    if (UB(i, x) == j.u[i].x && UB(i, z) == j.u[i].z) return;
    jot("%s : case %d,%d -> %d,%d", unit(i, a), j.u[i].x, j.u[i].z, UB(i, x), UB(i, z));
    j.u[i].x = UB(i, x); j.u[i].z = UB(i, z);
}

void journal_reset(void) { memset(&j, 0, sizeof j); }

void journal_battle(uint32_t state, uint32_t module, uint32_t descriptor)
{
    char a[NAME + 8], b[NAME + 8], c[NAME + 8];
    int i, mode, who, t, first, turn, ab;
    if (!au_journal) return;
    if (!state) { if (j.on) { jot("combat quitté"); journal_reset(); } return; }
    st = state; mod = module; desc = descriptor;
    mode = B(mode); who = B(act); t = B(act_t); first = !j.on;
    if (first) {
        int n[2] = { 0, 0 };
        for (i = 0; i < L_UNITS; i++) if (UH(i, max_hp)) n[UB(i, team) == 1]++;
        jot("combat : carte %u, %d contre %d", au_get(desc + L_CD_SOURCE_MAP + 1, 1), n[0], n[1]);
    }
    turn = !B(open_stage) && who < L_UNITS && mode != 17 && (who != j.act || (j.turned && !B(moved) && !B(acted)));
    if (turn && !B(end)) {
        if (!first && j.act >= 0) place(j.act);
        jot("tour de %s, PV %u/%u, PM %u, case %d,%d%s", unit(who, a), UH(who, hp), UH(who, max_hp), UH(who, mp), UB(who, x), UB(who, z), B(ai) ? " (IA)" : "");
        j.act = who;
    }
    j.turned = B(moved) || B(acted);
    ab = (int)H(abil);                               /* an area's victims follow by their hit points */
    if (mode == M_ACT && B(atk) < L_UNITS && (j.mode != M_ACT || B(atk) != j.atk || ab != j.abil || (t < j.act_t && B(tgt) == j.tgt))) {
        unit(B(atk), a); if (B(tgt) < L_UNITS) unit(B(tgt), b); else strcpy(b, "une case");
        if (ab == 0xFFFE) jot("%s se défend", a);
        else if (ab == 0xFFFF) jot("%s attaque %s", a, b);
        else if (B(tgt) == B(atk)) jot("%s : %s", a, ability(ab, c));       /* on itself, or an area not yet at its first victim */
        else jot("%s : %s sur %s", a, ability(ab, c), b);
    }
    if (mode == M_ACT && t >= ACT_HIT && (j.mode != M_ACT || j.act_t < ACT_HIT) && !first) {
        if (!B(hit) && (ab == 0xFFFF || (ab >= 0x196 && ab <= 0x19D))) jot("  raté");
        else if (B(crit)) jot("  coup critique");
    }
    for (i = 0; i < L_UNITS; i++) {
        int hp = (int)UH(i, hp), mp = (int)UH(i, mp), casting = au_m[st + L_State__pending + (uint32_t)i * L_Pending + L_Pending__state] == 1;
        if (!first && UH(i, max_hp)) {
            if (hp != j.u[i].hp) jot("  %s : PV %d -> %d (%+d)%s", unit(i, a), j.u[i].hp, hp, hp - j.u[i].hp, hp ? "" : ", KO");
            if (mp != j.u[i].mp) jot("  %s : PM %d -> %d", unit(i, a), j.u[i].mp, mp);
            if (UB(i, level) != j.u[i].level) jot("  %s : niveau %d", unit(i, a), UB(i, level));
            if (casting && !j.u[i].casting) jot("%s prépare %s", unit(i, a), ability((int)au_rd16(st + L_State__pending + (uint32_t)i * L_Pending), b));
            j.u[i].still = mode == M_WALK || UB(i, x) != j.u[i].nx || UB(i, z) != j.u[i].nz ? 0 : j.u[i].still + (j.u[i].still < STILL);
            if (j.u[i].still == STILL) place(i);     /* the AI tries places before it goes */
        }
        j.u[i].hp = (uint16_t)hp; j.u[i].mp = (uint16_t)mp; j.u[i].level = UB(i, level); j.u[i].casting = (uint8_t)casting;
        j.u[i].nx = UB(i, x); j.u[i].nz = UB(i, z);
        if (first) { j.u[i].x = UB(i, x); j.u[i].z = UB(i, z); }
    }
    if (!first && B(rot) != j.rot) jot("caméra : vue %d", B(rot));
    if (!first && B(end) != j.end && B(end)) jot(B(end) == 1 ? "victoire" : "défaite");
    j.on = 1; j.mode = mode; j.atk = B(atk); j.abil = ab; j.tgt = B(tgt); j.act_t = t; j.rot = B(rot); j.end = B(end);
    if (first && !turn) j.act = -1;
}
