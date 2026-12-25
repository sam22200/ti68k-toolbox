#include <stdio.h>
#include <string.h>
#include "emu.h"
#include "audio.h"
#include "audio_layout.h"

#define EV_N 256u
static AuEvent ev[EV_N];
static volatile uint32_t ev_n;                       /* one producer: the emulation thread */
static uint32_t now;

static void put(int kind, int id)
{
    AuEvent *e = &ev[ev_n % EV_N];
    e->frame = now; e->kind = (uint8_t)kind; e->id = (uint16_t)id;
    __sync_synchronize();
    ev_n++;
}

int audio_next(uint32_t *cursor, AuEvent *out)
{
    uint32_t n = ev_n;
    if (*cursor == n) return 0;
    if (n - *cursor > EV_N / 2) *cursor = n - EV_N / 2;
    *out = ev[(*cursor)++ % EV_N];
    return 1;
}

size_t audio_json(uint32_t since, char *out, size_t n)
{
    static const char *const kind[] = { "", "music", "fade", "sfx", "tune", "off" };
    AuEvent e;
    size_t at = (size_t)snprintf(out, n, "{\"ok\": true, \"next\": %u, \"events\": [", (unsigned)ev_n);
    int k = 0;
    while (at + 100 < n && audio_next(&since, &e))
        at += (size_t)snprintf(out + at, n - at, "%s[%u, \"%s\", %u]", k++ ? ", " : "", (unsigned)e.frame, kind[e.kind], e.id);
    return at + (size_t)snprintf(out + at, n - at, "]}");
}

/* ---- the disc's tables (audio_rip.py): each map's tunes, the items' types, the weapons' sounds ---- */
static struct { char magic[4]; uint8_t map[128][4], type[256], swing[32], hit[32], guard[32]; } tab;

int audio_tables(const char *path)
{
    FILE *f = fopen(path, "rb");
    int ok = f && fread(&tab, 1, sizeof tab, f) == sizeof tab && !memcmp(tab.magic, "FAT1", 4);
    if (f) fclose(f);
    if (!ok) memset(&tab, 0, sizeof tab);
    return ok ? 0 : -1;
}

/* ---- the battle, read in RAM: no code in the game ---- */
#define RAM 0x40000u
static const uint8_t *m;
static uint32_t st, st_slot;                         /* the State and its AMS handle's slot */
static uint32_t mod, desc;                           /* the module's bindings, the chapter descriptor */
static volatile int reloaded;                        /* a saved state was loaded: another battle, or none */
static uint32_t rd32(uint32_t a) { return (uint32_t)m[a] << 24 | (uint32_t)m[a + 1] << 16 | (uint32_t)m[a + 2] << 8 | m[a + 3]; }
static unsigned rd16(uint32_t a) { return (unsigned)(m[a] << 8 | m[a + 1]); }
static unsigned get(uint32_t a, unsigned n)          /* RAM or Flash; 0 outside */
{
    uint8_t b[2] = { 0, 0 };
    if (emu_read(a, b, n)) return 0;
    return n == 2 ? (unsigned)(b[0] << 8 | b[1]) : b[0];
}
#define B(f) m[st + L_State__##f]
#define H(f) rd16(st + L_State__##f)
#define UNIT(i) (st + L_State__unit + (uint32_t)(i) * L_Unit)
#define UB(i, f) m[UNIT(i) + L_Unit__##f]
#define UH(i, f) rd16(UNIT(i) + L_Unit__##f)

static int is_state(uint32_t p)                      /* fftmem.py Battle.find */
{
    int i, live = 0;
    if (p < 0x100 || p >= RAM - (L_State + L_BattleBag) - 4) return 0;
    if (((rd16(p - 2) & 0x7FFF) - 1) * 2 != L_State + L_BattleBag + 2) return 0;
    st = p + 2;
    if (B(rot) > 3 || B(mode) > 18 || B(end) > 2) return 0;
    for (i = 0; i < L_UNITS; i++) {
        unsigned hp = UH(i, hp), mx = UH(i, max_hp);
        if (hp > mx || mx > 9999) return 0;
        live += mx > 0;
    }
    return live > 0;
}

static int find_state(void)
{
    uint32_t table = rd32(0x7FCE), a;
    if (st_slot && is_state(rd32(st_slot))) return 1;
    st_slot = 0;
    if ((now % 10 && !reloaded) || table >= RAM - 16004) return 0;
    for (a = table + 4; a < table + 16000; a += 4)
        if (is_state(rd32(a))) { st_slot = a; return 1; }
    return 0;
}

/* the loaded module's ModCtx: the State's address, with the descriptor's "FCD5" at its pointer */
static int find_module(void)
{
    uint32_t a, d;
    uint8_t b[4];
    mod = 0;
    for (a = 0x4000; a < RAM - 256; a += 2)
        if (rd32(a) == st) {
            d = rd32(a - L_ModCtx__state + L_ModCtx__cdesc);
            if (!emu_read(d, b, 4) && !memcmp(b, "FCD5", 4)) { mod = a - L_ModCtx__state; desc = d; return 1; }
        }
    return 0;
}

static int weapon_type(int who, int hand)            /* hands.inc hand_weapon, then the source item's type */
{
    uint32_t items = rd32(mod + L_ModCtx__items);
    int right = m[UNIT(who) + L_Unit__eq + 3], left = m[UNIT(who) + L_Unit__eq + 4], w, t;
    if (left != 255 && !get(items + (uint32_t)left * L_Item + L_Item__wp, 1)) left = 255;
    w = right == 255 ? (hand ? 255 : left) : hand ? left : right;
    if (w == 255) return 0;
    t = tab.type[get(items + (uint32_t)w * L_Item, 1)];
    return t < 32 ? t : 1;                           /* battle_sound_select_weapon_hit: thrown as a knife */
}

/* 0 before the battle (its opening), 1 in it, 2 after it */
static int stage(void)
{
    unsigned s = B(open_stage), script = get(desc + 2 * 37, 2), n, i;   /* CD_MAP_SCRIPT */
    if (s == 0 || s == 7) return B(end) ? 2 : 1;     /* OPEN_PLAY, OPEN_BEGIN */
    if (s == 4 || s == 5) return 2;                  /* OPEN_AFTER, OPEN_DONE */
    for (n = script ? get(desc + script + 1, 1) : 0, i = 0; i < n; i++)
        if (get(desc + script + 2 + 8 * i, 1) == s) return get(desc + script + 4 + 8 * i, 1) & 1 ? 2 : 0;
    return 0;
}

/* how deep each mode is in the player's menus: deeper = confirm, shallower = cancel */
static const int8_t depth[19] = { 0, 2, 9, 1, 9, 2, 5, 9, 2, 3, 9, 9, 2, 2, 2, 5, 5, -1, 4 };
enum { M_WALK = 2, M_STATUS = 5, M_ACT = 7, M_PICK = 10, M_CLOCK = 17 };
enum { S_CURSOR = 3, S_CONFIRM = 1, S_CANCEL = 2, S_REFUSED = 5, S_PAGE = 6, S_TURN_L = 0x0B, S_TURN_R = 0x0C, S_TURN_END = 0x0D,
       S_UNARMED = 0x18, S_LAND_WATER = 0x23, S_JUMP = 0x27, S_LAND = 0x29, S_TEXT_PAGE = 0x2D, S_WOMAN = 0x45, S_MONSTER = 0x46,
       S_STATUS = 0x71, S_CRITICAL = 0x72, S_LETTER = 0x73, S_DONE = 0x85, S_BITE = 0x92, S_MAN = 0x9A };
enum { T_LEVEL = 45, T_DEFEAT = 50, ACT_WIND = 5, ACT_HIT = 16, ACT_CHEER = 45, MONSTER = 0x5E };

static struct {
    int on, seen, tick, music, mode, cx, cz, menu, sub, skill, page, deny, act_t, turn, turner, path_i, air, reveal, offset, beat, stage;
    unsigned hp[L_UNITS];
} o;

static void play(int tune, int fade)
{
    if (tune == o.music) return;
    if (o.music) put(AU_FADE, fade);
    if (tune) put(AU_MUSIC, tune);
    o.music = tune;
}

static void music(void)
{
    static const uint8_t random[4] = { 4, 5, 14, 15 };          /* a map the story never fights on */
    const uint8_t *t = tab.map[get(desc + L_CD_SOURCE_MAP + 1, 1) & 127];
    int s = stage(), end = B(end);
    if (!t[0] && !t[1]) { if (s < 2) play(random[get(desc + L_CD_SOURCE_MAP + 1, 1) & 3], 60); else play(end == 2 ? T_DEFEAT : 0, 60); }
    else if (s < 2) play(t[s], 60);
    else if (end == 1) play(t[2], t[2] ? 60 : 120);  /* Orbonne: no tune, a longer fade */
    else play(end == 2 ? T_DEFEAT : 0, end == 2 ? 90 : 60);
}

static void menus(int mode)
{
    if (B(ai) || !stage()) return;
    if (mode == M_STATUS && o.mode != M_STATUS) put(AU_SFX, S_STATUS);
    else if (mode == M_PICK && o.mode != M_PICK) put(AU_SFX, S_DONE);
    else if (mode != o.mode) {
        if (o.mode == M_CLOCK || depth[mode] < 0 || depth[o.mode] >= 9) return;
        if (depth[mode] > depth[o.mode]) put(AU_SFX, S_CONFIRM);
        else if (depth[mode] < depth[o.mode]) put(AU_SFX, S_CANCEL);
    } else if (mode == M_STATUS && B(page) != o.page) put(AU_SFX, S_PAGE);
    else if (B(deny) > o.deny) put(AU_SFX, S_REFUSED);
    else if (depth[mode] >= 0 && depth[mode] < 9
             && (B(cx) != o.cx || B(cz) != o.cz || B(menu) != o.menu || B(sub) != o.sub || B(skill) != o.skill)) put(AU_SFX, S_CURSOR);
}

static void walk(int mode)                           /* flat steps are silent, as in the original */
{
    uint32_t w = rd32(mod + L_ModCtx__w), at = st + L_State__path;
    int i = B(path_i);
    if (o.air && (mode != M_WALK || i != o.path_i)) {
        uint32_t tile = rd32(mod + L_ModCtx__map_tiles) + m[at + (uint32_t)o.path_i + 1] * (uint32_t)L_Tile;
        put(AU_SFX, get(tile + L_Tile__water, 1) ? S_LAND_WATER : S_LAND);
        o.air = 0;
    }
    if (mode == M_WALK && !o.air && B(walk_t) && w < RAM - 32768 && m[w + L_Work__path_step + (uint32_t)i] >> 6 == 1) {
        put(AU_SFX, S_JUMP);
        o.air = 1;
    }
}

static void action(int mode, int t)
{
    int p = o.mode == M_ACT && o.act_t <= t ? o.act_t : 0, who = B(atk), monster, w;
    if (mode != M_ACT || who >= L_UNITS) return;
    if (B(lvup) && p < ACT_CHEER && t >= ACT_CHEER) put(AU_TUNE, T_LEVEL);
    monster = UB(who, job) >= MONSTER;
    if (H(abil) == 0xFFFF) {
        w = weapon_type(who, B(hand) & 1);
        if (p < ACT_WIND && t >= ACT_WIND) put(AU_SFX, monster ? S_BITE : tab.swing[w]);
        if (p < ACT_HIT && t >= ACT_HIT && B(hit)) put(AU_SFX, B(crit) ? S_CRITICAL : tab.hit[w]);
    } else if (p < ACT_HIT && t >= ACT_HIT && B(hit) && B(tgt) < L_UNITS && UH(B(tgt), hp) < o.hp[B(tgt)])
        put(AU_SFX, S_UNARMED);                      /* an ability's own sound: its effect file, not read yet */
}

void audio_reload(void) { reloaded = 1; }

void audio_frame(uint64_t frame)
{
    int i, mode, t;
    now = (uint32_t)frame;
    m = emu_ram();
    if (!tab.magic[0]) return;
    if (reloaded) { st_slot = 0; i = o.music; memset(&o, 0, sizeof o); o.music = i; }
    if (!find_state()) {
        if (o.seen || reloaded) { if (o.turner) put(AU_OFF, o.turner); play(0, 30); memset(&o, 0, sizeof o); }
        reloaded = 0; mod = 0;
        return;
    }
    if (!o.on || rd32(mod + L_ModCtx__state) != st) {           /* the bindings come a little after the State */
        if (!reloaded && now % 10) return;
        reloaded = 0;
        if (!find_module()) return;
    }
    if (!o.on) {                                     /* a new State: whole at its first game frame, not before */
        if (!o.seen) { o.seen = 1; o.tick = B(tick); }
        if (B(tick) == o.tick) return;
    }
    mode = B(mode); t = B(act_t);
    music();
    if (o.on) {
        menus(mode);
        walk(mode);
        action(mode, t);
        for (i = 0; i < L_UNITS; i++)
            if (o.hp[i] && !UH(i, hp)) put(AU_SFX, UB(i, job) >= MONSTER ? S_MONSTER : UB(i, female) ? S_WOMAN : S_MAN);
        if (B(turn) != o.turn) {
            if (o.turner) { put(AU_OFF, o.turner); put(AU_SFX, S_TURN_END); o.turner = 0; }
            /* [F1] or [F5] only: the game's own turns go through `want`, Move's starts at turn_t 0xFF */
            if (B(turn) && !B(ai) && B(want) == 0xFF && B(turn_t) != 0xFF && stage() == 1) put(AU_SFX, o.turner = B(turn) == 1 ? S_TURN_L : S_TURN_R);
        }
        if (stage() != 1 && !B(open_fade)) {                   /* a dialogue: its letters, its pages */
            int reveal = (int)H(open_reveal);
            if (reveal > o.reveal) put(AU_SFX, S_LETTER);
            if (o.reveal && ((int)H(open_offset) != o.offset || B(open_beat) != o.beat) && B(open_stage) == o.stage) put(AU_SFX, S_TEXT_PAGE);
        }
    }
    o.on = 1; o.mode = mode; o.act_t = t; o.cx = B(cx); o.cz = B(cz); o.menu = B(menu); o.sub = B(sub); o.skill = B(skill);
    o.page = B(page); o.deny = B(deny); o.turn = B(turn); o.path_i = B(path_i);
    o.reveal = (int)H(open_reveal); o.offset = (int)H(open_offset); o.beat = B(open_beat); o.stage = B(open_stage);
    for (i = 0; i < L_UNITS; i++) o.hp[i] = UH(i, hp);
}
