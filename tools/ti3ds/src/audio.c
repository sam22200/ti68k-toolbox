#include <stdio.h>
#include <string.h>
#include "emu.h"
#include "audio_in.h"
#include "audio_layout.h"

/* ---- the disc's tables (audio_rip.py): each map's tunes, the items' types, the weapons' sounds,
   the abilities' effect files (-1 none), then the story's cues (audio_screens.c) ---- */
static struct { char magic[4]; uint8_t map[128][4], type[256], swing[32], hit[32], guard[32]; int16_t effect[512]; } tab;

#define EV_N 256u
static AuEvent ev[EV_N];
static volatile uint32_t ev_n;                       /* one producer: the emulation thread */
uint32_t au_now;
int au_ambient, au_won;

void au_put(int kind, int id, int arg)
{
    AuEvent *e = &ev[ev_n % EV_N];
    if (!tab.magic[0]) return;                       /* no sound files: only the journal follows the game */
    if (kind == AU_ENV && id >> 8) au_ambient = 1;
    if ((kind == AU_ENV && id == 0xFF) || (kind == AU_OFF && id == 0xFFFF)) au_ambient = 0;
    e->frame = au_now; e->kind = (uint8_t)kind; e->id = (uint16_t)id; e->arg = (uint16_t)arg;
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

static const char *env_text(int frames) { static char t[16]; snprintf(t, sizeof t, ", %d", frames); return t; }

size_t audio_json(uint32_t since, char *out, size_t n)
{
    static const char *const kind[] = { "", "music", "fade", "sfx", "tune", "off", "env", "spell", "load" };
    AuEvent e;
    size_t at = (size_t)snprintf(out, n, "{\"ok\": true, \"next\": %u, \"events\": [", (unsigned)ev_n);
    int k = 0;
    while (at + 100 < n && audio_next(&since, &e))
        at += (size_t)snprintf(out + at, n - at, "%s[%u, \"%s\", %u%s]", k++ ? ", " : "", (unsigned)e.frame, kind[e.kind], e.id,
                               e.kind == AU_ENV ? env_text(e.arg) : "");
    return at + (size_t)snprintf(out + at, n - at, "]}");
}

int audio_tables(const char *path)
{
    FILE *f = fopen(path, "rb");
    static uint8_t rest[1 << 16];
    int ok = f && fread(&tab, 1, sizeof tab, f) == sizeof tab && !memcmp(tab.magic, "FAT2", 4)
             && !story_tables(rest, fread(rest, 1, sizeof rest, f));
    if (f) fclose(f);
    if (!ok) memset(&tab, 0, sizeof tab);
    return ok ? 0 : -1;
}

/* ---- the battle, read in RAM: no code in the game ---- */
const uint8_t *au_m;
#define m au_m
#define rd32 au_rd32
#define rd16 au_rd16
#define get au_get
#define play au_play
#define put(kind, id) au_put(kind, id, 0)
static uint32_t st, st_slot;                         /* the State and its AMS handle's slot */
static uint32_t mod, desc;                           /* the module's bindings, the chapter descriptor */
static volatile int reloaded;                        /* a saved state was loaded: another battle, or none */
uint32_t au_rd32(uint32_t a) { return (uint32_t)m[a] << 24 | (uint32_t)m[a + 1] << 16 | (uint32_t)m[a + 2] << 8 | m[a + 3]; }
unsigned au_rd16(uint32_t a) { return (unsigned)(m[a] << 8 | m[a + 1]); }
unsigned au_get(uint32_t a, unsigned n)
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

int au_block(uint32_t p, uint32_t size)              /* HeapAllocPtr: the size word, then the handle's, then the data */
{
    return p >= 0x102 && p < RAM - size - 4 && ((rd16(p - 4) & 0x7FFF) - 1) * 2 == size + 2;
}

static int is_state(uint32_t p)                      /* fftmem.py Battle.find */
{
    int i, live = 0;
    if (!au_block(p + 2, L_State + L_BattleBag)) return 0;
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
    if ((au_now % 10 && !reloaded) || table >= RAM - 16004) return 0;
    for (a = table + 4; a < table + 16000; a += 4)
        if (is_state(rd32(a))) { st_slot = a; return 1; }
    return 0;
}

/* the loaded module's ModCtx: the State's address, with the descriptor's "FCD5" at its pointer */
/* The bindings' copies (modules in the heap, low; the call's own on the stack, high). Those of the battle
   before can still lie in the heap while a new one starts, with the same State: the highest copy is the live
   one, and the lowest that shares its descriptor is kept, since it lasts. */
static int find_module(void)
{
    uint32_t a, d;
    uint8_t b[4];
    mod = desc = 0;
    for (a = RAM - 256; a >= 0x4000; a -= 2)
        if (rd32(a) == st) {
            d = rd32(a - L_ModCtx__state + L_ModCtx__cdesc);
            if ((desc && d != desc) || emu_read(d, b, 4) || memcmp(b, "FCD5", 4)) continue;
            mod = a - L_ModCtx__state; desc = d;
        }
    return mod != 0;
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
        if (get(desc + script + 2 + 8 * i, 1) == s) {
            unsigned f = get(desc + script + 4 + 8 * i, 1);
            return f & 1 ? 2 : f & 64 ? 1 : 0;       /* MS_AFTER; MS_CUE: lines during the battle, its tune goes on */
        }
    return 0;
}

/* how deep each mode is in the player's menus: deeper = confirm, shallower = cancel */
static const int8_t depth[19] = { 0, 2, 9, 1, 9, 2, 5, 9, 2, 3, 9, 9, 2, 2, 2, 5, 5, -1, 4 };
enum { M_WALK = 2, M_MENU = 3, M_FACE = 4, M_STATUS = 5, M_ACT = 7, M_PICK = 10, M_END = 11, M_CLOCK = 17 };
enum { S_GIL_ROLL = 4, S_TURN_L = 0x0B, S_TURN_R = 0x0C, S_TURN_END = 0x0D,
       S_UNARMED = 0x18, S_LAND_WATER = 0x23, S_JUMP = 0x27, S_LAND = 0x29, S_CHARGE = 0x1F, S_SUMMON = 0x21, S_WOMAN = 0x45, S_MONSTER = 0x46,
       S_STATUS = 0x71, S_CRITICAL = 0x72, S_BITE = 0x92, S_MAN = 0x9A };
enum { T_VICTORY = 43, T_LEVEL = 45, T_DEFEAT = 50, ACT_WIND = 5, ACT_HIT = 16, ACT_CHEER = 45, MONSTER = 0x5E,
       SUMMONS = 0x3C, SUMMONS_END = 0x4B, BOW_CHARGE = 0x196, BOW_CHARGE_END = 0x19D, CHARGE_TIME = 90, GIL_TIME = 60, RAIN = 2, THUNDER = 3, THUNDER_FAR = 0xE };

static struct {
    int on, seen, tick, mode, cx, cz, menu, sub, skill, page, deny, act_t, atk, tgt, abil, again, rain, charge, turn, turner, path_i, air, reveal, ai, face, reward, loaded;
    unsigned hp[L_UNITS];
    uint8_t pending[L_UNITS];
    uint32_t charged, gil;
} o;
static int tune_on;

void au_play(int tune, int fade)
{
    if (tune == tune_on) return;
    if (tune_on) put(AU_FADE, fade);
    if (tune) put(AU_MUSIC, tune);
    if (tune && tab.magic[0]) jot("musique %d", tune);
    tune_on = tune;
}

static void music(void)
{
    static const uint8_t random[4] = { 4, 5, 14, 15 };          /* a random battle: battle_map_step_init_sequence draws one */
    const uint8_t *t = tab.map[get(desc + L_CD_SOURCE_MAP + 1, 1) & 127];
    int s = stage(), end = B(end), i, n;
    if (get(desc + L_CD_PARTY + 1, 1) & 8 || (!t[0] && !t[1])) {   /* met on the world map (fft.c ROAD_BATTLE), or a map the story never fights on */
        for (n = i = 0; i < 6; i++) n += UH(i, max_hp);         /* its monsters' draw stands for the dice: the same all along */
        if (s < 2) play(random[n & 3], 60); else play(end == 2 ? T_DEFEAT : T_VICTORY, end == 2 ? 90 : 60);
    }
    else if (s < 2) play(t[s], 60);
    else if (end == 1) play(t[2], t[2] ? 60 : 120);  /* Orbonne: no tune, a longer fade */
    else play(end == 2 ? T_DEFEAT : 0, end == 2 ? 90 : 60);
}

static void result(void)                             /* the spoils' pages: the original's gil rolls in, then a page */
{
    int p = B(reward_page);
    if (p == o.reward) return;
    if (o.gil) put(AU_OFF, S_GIL_ROLL);
    o.gil = 0;
    if (p == 1 || p == 2) { put(AU_SFX, S_GIL_ROLL); o.gil = au_now; } else put(AU_SFX, S_CONFIRM);
}

static void menus(int mode)
{
    if (!stage()) return;
    if (mode == M_PICK && o.mode != M_PICK) { put(AU_SFX, S_DONE); return; }     /* a crystal or a chest, whoever takes it */
    if (o.mode == M_FACE && !o.ai && mode != M_FACE) { put(AU_SFX, mode == M_MENU ? S_CANCEL : S_CONFIRM); return; }
    if (B(ai)) return;
    if (mode == M_STATUS && o.mode != M_STATUS) put(AU_SFX, S_STATUS);
    else if (mode == M_FACE && o.mode == M_FACE) { if (UB(B(act), face) != o.face) put(AU_SFX, S_CURSOR); }
    else if (mode == M_END && B(end) == 1 && o.mode == M_END) result();
    else if (mode != o.mode) {
        if (o.mode == M_CLOCK || depth[mode] < 0 || depth[o.mode] >= 9) return;
        if (depth[mode] > depth[o.mode]) put(AU_SFX, S_CONFIRM);
        else if (depth[mode] < depth[o.mode]) put(AU_SFX, S_CANCEL);
    } else if (mode == M_STATUS && B(page) != o.page) put(AU_SFX, S_PAGE);
    else if (B(deny) > o.deny) put(AU_SFX, S_REFUSED);
    else if (depth[mode] >= 0 && depth[mode] < 9
             && (B(cx) != o.cx || B(cz) != o.cz || B(menu) != o.menu || B(sub) != o.sub || B(skill) != o.skill)) put(AU_SFX, S_CURSOR);
}

/* how much higher the path's next tile is where the two meet, in half units (step_profile.h) */
static int step_rise(uint32_t from, uint32_t to, int d)
{
    static const uint8_t near_[4][2] = { { 1, 2 }, { 0, 3 }, { 2, 3 }, { 0, 1 } }, far_[4][2] = { { 0, 3 }, { 1, 2 }, { 0, 1 }, { 2, 3 } };
    int k = d == 1 ? 0 : d == -1 ? 1 : d > 0 ? 2 : 3;
    return (int)(get(to + far_[k][0], 1) + get(to + far_[k][1], 1)) - (int)(get(from + near_[k][0], 1) + get(from + near_[k][1], 1));
}

/* battle_move_update_walking_step_at_tile_edge: only a rise of 8 half units or more is a jump, with
   its sound; lower ones are hops, silent but for a splash. A drop of 7 or more is a fall, heard when
   it lands. Everything else is walked, in silence. */
enum { HOP = 1, JUMP_PEAK = 24, FALL = -7 };
static void walk(int mode)
{
    uint32_t w = rd32(mod + L_ModCtx__w), at = st + L_State__path, tiles = rd32(mod + L_ModCtx__map_tiles);
    int i = B(path_i), from, to, k, wet;
    if (o.air && (mode != M_WALK || i != o.path_i)) {
        put(AU_SFX, o.air);
        o.air = 0;
    }
    if (mode != M_WALK || (o.mode == M_WALK && i == o.path_i) || w >= RAM - 32768 || i + 1 >= B(path_n)) return;
    from = m[at + (uint32_t)i]; to = m[at + (uint32_t)i + 1];
    k = m[w + L_Work__path_step + (uint32_t)i];
    wet = get(tiles + (uint32_t)to * L_Tile + L_Tile__water, 1) != 0;
    if (k >> 6 == HOP && (k & 63) >= JUMP_PEAK) { put(AU_SFX, S_JUMP); o.air = wet ? S_LAND_WATER : S_LAND; }
    else if (k >> 6 == HOP) o.air = wet ? S_LAND_WATER : 0;
    else if (!k && from != to && step_rise(tiles + (uint32_t)from * L_Tile, tiles + (uint32_t)to * L_Tile, to - from) <= FALL)
        o.air = wet ? S_LAND_WATER : S_LAND;
}

/* battle_sound_select_weapon_hit: a shield or a weapon in the way rings; an accessory's or the
   class's evasion has the one sound of a failure. The game leaves which it was in push_cell
   (magic_evasion.inc), a blow that misses pushing nobody. */
static void missed(int w)
{
    int by = B(push_cell);
    if (by == 1 || by == 2) put(AU_SFX, tab.guard[w]);
    else if (by == 0 || by == 3) put(AU_SFX, S_ERROR);
}

static void preload(int abil)                        /* the effect about to play: its file is read before it starts */
{
    int e = abil < 512 ? tab.effect[abil] : -1;
    if (e >= 0 && e != o.loaded - 1) { put(AU_LOAD, e & 511); o.loaded = e + 1; }
}

static void action(int mode, int t)
{
    int p = o.mode == M_ACT && o.act_t <= t ? o.act_t : 0, who = B(atk), abil = (int)H(abil), monster, w;
    if (mode == M_ACT || (o.on && abil != o.abil)) preload(abil);
    if (mode != M_ACT || who >= L_UNITS) return;
    if (B(lvup) && p < ACT_CHEER && t >= ACT_CHEER) put(AU_TUNE, T_LEVEL);
    monster = UB(who, job) >= MONSTER;
    if (abil < 512 && tab.effect[abil] >= 0) {       /* its effect file's own sounds */
        int e = tab.effect[abil] & 511;
        if (o.mode != M_ACT || o.atk != who || o.abil != abil) o.again = 0;
        else if (t < o.act_t && B(tgt) != o.tgt) o.again = 1;    /* fx_play.inc: an area's victims one by one */
        if (p < ACT_HIT - 1 && t >= ACT_HIT - 1) put(AU_SPELL, e | (o.again ? 2 : 0) << 12);
        if (p < ACT_HIT && t >= ACT_HIT && !o.again) put(AU_SPELL, e | 1 << 12);
    } else if (abil == 0xFFFF || (abil >= BOW_CHARGE && abil <= BOW_CHARGE_END)) {
        w = weapon_type(who, B(hand) & 1);
        if (p < ACT_WIND && t >= ACT_WIND) put(AU_SFX, monster ? S_BITE : tab.swing[w]);
        if (p < ACT_HIT && t >= ACT_HIT) { if (B(hit)) put(AU_SFX, B(crit) ? S_CRITICAL : tab.hit[w]); else missed(w); }
    } else if (p < ACT_HIT && t >= ACT_HIT && B(hit) && B(tgt) < L_UNITS && UH(B(tgt), hp) < o.hp[B(tgt)])
        put(AU_SFX, S_UNARMED);
    else if (p < ACT_HIT && t >= ACT_HIT && !B(hit)) missed(weapon_type(who, 0));
}

static void charges(void)                            /* a spell starts to charge: the circle's sound, as long as the original's */
{
    int i;
    for (i = 0; i < L_UNITS; i++) {
        uint32_t c = st + L_State__pending + (uint32_t)i * L_Pending;
        int s = m[c + L_Pending__state], abil = (int)rd16(c);
        if (s == 1 && !o.pending[i] && o.on && (abil < BOW_CHARGE || abil > BOW_CHARGE_END)) {
            if (o.charge) put(AU_OFF, o.charge);
            o.charge = abil >= SUMMONS && abil <= SUMMONS_END ? S_SUMMON : S_CHARGE; o.charged = au_now;
            put(AU_SFX, o.charge);
        }
        o.pending[i] = (uint8_t)s;
    }
    if (o.charge && au_now - o.charged >= CHARGE_TIME) { put(AU_OFF, o.charge); o.charge = 0; }
}

static void weather(void)                            /* battle_map_run_weather_command, battle_map_draw_mesh_and_weather */
{
    static uint32_t dice = 1;
    int w = B(weather), rain = w == 3 || w == 4;     /* weather_rules.h: 2 a drizzle, 5-7 snow, both silent */
    if (rain != o.rain) au_put(AU_ENV, RAIN | (rain ? 96 : 0) << 8, 30);
    o.rain = rain;
    if (w != 4 || !(o.tick != B(tick))) return;
    dice = dice * 1103515245u + 12345u;
    if ((dice >> 16) % 480 == 0) {                   /* a clap, dying in 6 s: the original's rolls on until a voice is taken */
        w = dice >> 28 & 1 ? THUNDER : THUNDER_FAR;
        au_put(AU_ENV, w | 96 << 8, 0);
        au_put(AU_ENV, w, 360);
    }
}

void audio_reload(void) { if (!reloaded) jot("état chargé"); reloaded = 1; }

void audio_frame(uint64_t frame)
{
    int i, mode, t;
    au_now = (uint32_t)frame;
    m = emu_ram();
    if (!tab.magic[0] && !au_journal) return;
    if (reloaded) { journal_reset(); st_slot = 0; memset(&o, 0, sizeof o); au_won = 0; screens_leave(); story_reset(1); }
    if (!find_state()) {
        if (o.turner) put(AU_OFF, o.turner);
        if (o.charge) put(AU_OFF, o.charge);
        memset(&o, 0, sizeof o);
        reloaded = 0; mod = 0;
        journal_battle(0, 0, 0);
        screens_frame();
        return;
    }
    if (!o.on || rd32(mod + L_ModCtx__state) != st) {           /* the bindings come a little after the State */
        if (!reloaded && au_now % 10) return;
        reloaded = 0;
        if (!find_module()) return;
    }
    if (!o.on) {                                     /* a new State: whole at its first game frame, not before */
        if (!o.seen) { o.seen = 1; o.tick = B(tick); screens_leave(); story_reset(1); }
        if (B(tick) == o.tick) return;
    }
    mode = B(mode); t = B(act_t);
    music();
    weather();
    charges();
    if (o.on) {
        menus(mode);
        walk(mode);
        action(mode, t);
        for (i = 0; i < L_UNITS; i++)
            if (o.hp[i] && !UH(i, hp)) put(AU_SFX, UB(i, job) >= MONSTER ? S_MONSTER : UB(i, female) ? S_WOMAN : S_MAN);
        if (B(turn) != o.turn) {
            if (o.turner) { put(AU_OFF, o.turner); put(AU_SFX, S_TURN_END); o.turner = 0; }
            /* the player's or the game's, as battle_camera_request_rotation */
            if (B(turn) && stage() == 1) put(AU_SFX, o.turner = B(turn) == 1 ? S_TURN_L : S_TURN_R);
        }
        if (o.gil && au_now - o.gil >= GIL_TIME) { put(AU_OFF, S_GIL_ROLL); o.gil = 0; }
        if (stage() != 1 && !B(open_fade) && (int)H(open_reveal) > o.reveal) put(AU_SFX, S_LETTER);  /* its pages turn in silence */
    }
    if (stage() != 1) {
        uint32_t w = rd32(mod + L_ModCtx__w);
        if (w < RAM - 32768) story_frame(w + L_Work__dialog, w + L_Work__dialog_key, (int)H(open_offset), B(open_beat));
    }
    journal_battle(st, mod, desc);
    o.on = 1; o.tick = B(tick); o.mode = mode; o.act_t = t; o.atk = B(atk); o.tgt = B(tgt); o.abil = (int)H(abil); o.cx = B(cx); o.cz = B(cz); o.menu = B(menu); o.sub = B(sub); o.skill = B(skill);
    o.page = B(page); o.deny = B(deny); o.turn = B(turn); o.path_i = B(path_i);
    o.reveal = (int)H(open_reveal); o.ai = B(ai); o.reward = B(reward_page); o.face = B(act) < L_UNITS ? UB(B(act), face) : 0;
    if (B(end) == 1 && !(get(desc + L_CD_PARTY + 1, 1) & 8)) au_won = 1;   /* a story battle: */
                                                                         /* the world map draws the way it opened (audio_screens.c) */
    for (i = 0; i < L_UNITS; i++) o.hp[i] = UH(i, hp);
}
