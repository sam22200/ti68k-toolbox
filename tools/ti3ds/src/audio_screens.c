/* ti3ds: the sounds outside the battle: title, saves, story scenes, deployment, world map, towns,
   formation. Like audio.c it only reads the calculator's RAM: each program's state is found through
   the instruction that names it, in the program AMS loaded; a scene's dialogue names the original
   event, whose script (audio_rip.py) says which tune and noises follow it. */
#include <string.h>
#include "keydefs.h"
#include "emu.h"
#include "audio_in.h"
#include "audio_layout.h"

enum { KEY_LIFE = 40, GRACE = 240, CUE_WAIT = 90, TEXT_KEY = 24, NENV = 27,        /* frames; letters */
       EV_BLASTS = 90 };        /* Chapter I's last scene keeps the original's pace (3/4 of its script's waits, measured): its blasts are seen */

/* ---- the story: which message of which event is on screen, and the cues that follow it ---- */
typedef struct { uint32_t key; uint16_t event, order; } Say;
typedef struct { uint16_t event, after, wait, kind, id, arg; } Cue;
static Say say[4096];
static Cue cue[4096];
static unsigned says, cues;
static struct { int event, closed, open, next, battle; uint32_t t0; int key; } sy;

int story_tables(const uint8_t *b, size_t n)
{
    uint32_t c[2];
    says = cues = 0;
    if (n < 8) return -1;
    memcpy(c, b, 8);
    if (c[0] > 4096 || c[1] > 4096 || n < 8 + c[0] * sizeof *say + c[1] * sizeof *cue) return -1;
    memcpy(say, b + 8, c[0] * sizeof *say);
    memcpy(cue, b + 8 + c[0] * sizeof *say, c[1] * sizeof *cue);
    says = c[0]; cues = c[1];
    return 0;
}

void story_reset(int in_battle) { memset(&sy, 0, sizeof sy); sy.battle = in_battle; sy.key = -1; }

static void fire(const Cue *q)
{
    if (q->kind == AU_MUSIC || q->kind == AU_FADE) {
        if (!sy.battle) au_play(q->kind == AU_MUSIC ? q->id : 0, q->kind == AU_MUSIC ? 30 : q->id);
    } else au_put(q->kind, q->id, q->arg);
}

/* the cues placed after message `upto` or before: all due, except those still waiting after the last one */
static void run(int upto, int late)
{
    for (; sy.next < (int)cues && cue[sy.next].event == sy.event && cue[sy.next].after <= upto; sy.next++) {
        const Cue *q = &cue[sy.next];
        int wait = sy.event == EV_BLASTS ? q->wait * 3 / 4 : q->wait < CUE_WAIT ? q->wait : CUE_WAIT;
        if (!late && q->after == upto && au_now - sy.t0 < (uint32_t)wait) return;
        if (!late || q->kind != AU_SFX) fire(q);     /* a noise whose moment is gone is not played late */
    }
}

static void enter(int event)
{
    sy.event = event; sy.closed = sy.open = 0; sy.t0 = au_now;
    for (sy.next = 0; sy.next < (int)cues && cue[sy.next].event != event; sy.next++) ;
}

typedef struct { uint32_t h; int n; } Hash;
static void letter(Hash *h, int c)
{
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c < 'a' || c > 'z' || h->n >= TEXT_KEY) return;
    h->h = (h->h ^ (uint32_t)c) * 0x01000193u; h->n++;
}

/* the message on screen: the current event's next one that reads so, else another event's */
static void spoken(uint32_t key)
{
    const Say *best = NULL;
    unsigned i;
    for (i = 0; i < says; i++)
        if (say[i].key == key) {
            if (say[i].event == sy.event) { if (say[i].order > sy.closed) { best = &say[i]; break; } }
            else if (!best || (best->event < sy.event && say[i].event > sy.event)) best = &say[i];
        }
    if (!best) return;
    jot("dialogue : événement %d, message %d", best->event, best->order);
    if (best->event != sy.event) enter(best->event);
    run(best->order - 1, 1);
    sy.open = best->order;
}

/* dialog: the shown page's six lines of 48; key: the beat they were laid out for */
void story_frame(uint32_t dialog, uint32_t key, int offset, int beat)
{
    if (sy.key >= 0 && beat != sy.key) {             /* that beat is over */
        if (sy.open) { sy.closed = sy.open; sy.open = 0; sy.t0 = au_now; }
        sy.key = -1;
    }
    if (sy.key < 0 && !offset && dialog && (int)au_rd16(key) == beat) {
        Hash h = { 0x811C9DC5u, 0 };
        int r, c;
        for (r = 0; r < 6; r++) for (c = 0; c < 48 && au_m[dialog + 48 * r + c]; c++) letter(&h, au_m[dialog + 48 * r + c]);
        if (h.n) { sy.key = beat; spoken(h.h); }
    }
    if (sy.event && !sy.open) run(sy.closed, 0);
}

/* ---- the running program ---- */
enum { P_NONE, P_TITLE, P_SCENE, P_DEPLOY, P_MAP, P_MANAGE, P_N };
static const uint16_t size[P_N] = { 0, L_Title, L_Scene, L_Deploy, L_Map, L_Manage };
static int prog, fresh, room;                        /* room: the bar's music goes on in its propositions */
static uint32_t slot, block, end, code, s, state_ptr, work, money, story, lost;
static uint8_t old[L_Manage];
static uint32_t old_money;

static int begins(uint32_t a)                        /* rt_state = &x; rt_state_size = sizeof x: whose code, run yet or not */
{
    int k;
    if (au_rd16(a) == 0x23FC && au_rd16(a + 10) == 0x33FC)
        for (k = P_TITLE; k < P_N; k++) if (k != P_SCENE && size[k] == au_rd16(a + 12)) return k;
    return P_NONE;
}

static int live(uint32_t a)                          /* begins(a), and its pointer holds its state */
{
    uint32_t x = au_rd32(a + 2), p = au_rd32(a + 6);
    return x < RAM - L_Manage && p < RAM - 4 && au_rd32(p) == x;
}

static int here(uint32_t a)                          /* the code at `a` names a program's state: which one */
{
    uint32_t v;
    int k = begins(a);
    if (k) {
        s = au_rd32(a + 2); state_ptr = au_rd32(a + 6);
        return live(a) ? k : P_NONE;
    } else if (au_rd16(a) == 0x4878 && au_rd32(a + 2) == (L_Scene << 16 | 0x4267u) && au_rd16(a + 6) == 0x487A) {
        v = a + 8 + (uint32_t)(int16_t)au_rd16(a + 8);           /* memset(&st, 0, sizeof st) */
        if (v >= RAM - L_Manage || !au_m[v + L_Scene__open_stage]) return P_NONE;
        s = v; state_ptr = 0;
        return P_SCENE;
    }
    return P_NONE;
}

static uint32_t handles(uint32_t a)                  /* the next used slot of the AMS handle table */
{
    uint32_t t = au_rd32(0x7FCE), p;
    if (t >= RAM - 16004) return 0;
    for (a = a ? a + 4 : t + 4; a < t + 16000; a += 4)
        if ((p = au_rd32(a)) >= 0x100 && p < RAM - 16 && !(p & 1) && p + (au_rd16(p - 2) & 0x7FFFu) * 2 <= RAM + 2) return a;
    return 0;
}

#define N(f) au_m[s + L_##f]
#define O(f) old[L_##f]
#define UP(f) (!O(f) && N(f))                        /* it opens */

enum { T_TITLE = 100, T_SAVE = 41, T_DEPLOY = 42, T_MAP = 27, T_SHOP = 28, T_OFFICE = 29, T_FUR = 30, T_BAR = 33, T_FORM = 31, T_CARD = 3, T_JOB = 49, T_PROLOGUE = 34, T_ENDED = 79 };
enum { S_DISMISS = 9, S_EQUIP = 0x0A, S_SWAP = 0x11, S_HELP = 0x12, S_TAKEN = 0x3C, S_ARRIVE = 0x43, S_LEAVE = 0x6C, S_STORY = 0x6D, S_PATH = 0x76, S_PLACE = 0x77, S_GIL = 0x97, S_LEARNED = 0x98 };

static int key;                                      /* the last key pressed, until something answered it */
static uint32_t key_at, held;
void audio_key(int k, int down)
{
    if (k >= TIKEY_DOWN && k <= TIKEY_LEFT) held = down ? held | 1u << (k - TIKEY_DOWN) : held & ~(1u << (k - TIKEY_DOWN));
    if (down) { key = k; key_at = au_now; }
}

static int answer(void)                              /* the sound of the key that changed the screen */
{
    if (held) return S_CURSOR;
    if (au_now - key_at > KEY_LIFE) return 0;
    switch (key) {
    case TIKEY_DOWN: case TIKEY_RIGHT: case TIKEY_UP: case TIKEY_LEFT: return S_CURSOR;
    case TIKEY_ENTER1: case TIKEY_ENTER2: case TIKEY_2ND: return S_CONFIRM;
    case TIKEY_SHIFT: case TIKEY_ESCAPE: case TIKEY_MODE: return S_CANCEL;       /* [MODE] closes the help it opened */
    case TIKEY_F1: case TIKEY_F2: case TIKEY_F3: case TIKEY_F4: case TIKEY_F5: return S_PAGE;
    }
    return key == TIKEY_VOID ? 0 : S_CONFIRM;
}

/* A program's block may still hold the last scene's code and state past its own (the formation's,
   2026-12-25: taken for a scene, it kept the map's tune): the program at the block's start is the one that runs.
   And a program may hold what looks like a scene before its own start (the deployment, 2026-12-28, the same
   tune kept): one whose pointer names its state runs, wherever it is. */
static int leftover(void)
{
    uint32_t a;
    if (prog == P_SCENE && !(au_now % 12))
        for (a = block; a + 16 < end; a += 2) if (begins(a) && (a < code || live(a))) return 1;
    return 0;
}

static void find_program(void)
{
    uint32_t a, h, p;
    int starts, k;
    if (prog) {
        if (!leftover() && au_rd32(slot) == block && (state_ptr ? here(code) == prog : au_rd32(code) == (0x48780000u | L_Scene))) return;
        if (prog != P_SCENE && !held && (h = (uint32_t)answer()))                /* the key that left it */
            au_put(AU_SFX, prog == P_MAP && h == S_CONFIRM && !O(Map__menu) && !O(Map__screen) ? S_LEAVE : (int)h, 0);
        key = TIKEY_VOID; prog = P_NONE; lost = au_now;
    }
    if (au_now % 12) return;
    for (h = handles(0); h; h = handles(h)) {
        p = au_rd32(h); end = p + ((au_rd16(p - 2) & 0x7FFFu) - 1) * 2;
        if (end < p + 4096 || end > RAM) continue;
        for (a = p, starts = 0; a + 16 < end; a += 2) {
            starts |= begins(a);                     /* a program not started yet: a scene past it is a leftover */
            if (!(k = here(a)) || (k == P_SCENE && (starts || prog))) continue;
            slot = h; block = p; code = a; prog = k;
            if (k != P_SCENE) break;                 /* a scene: unless a program further on runs */
        }
        if (!prog) continue;
        if (prog == P_SCENE) here(code);             /* its state again */
        fresh = 1; story = work = money = 0;
        return;
    }
}

static int moved(const uint16_t *f, int n)
{
    while (n--) if (au_m[s + f[n]] != old[f[n]]) return 1;
    return 0;
}
#define MOVED(...) moved((const uint16_t[]){ __VA_ARGS__ }, (int)(sizeof((const uint16_t[]){ __VA_ARGS__ }) / 2))

enum { SC_OVER = 3, T_OVER = 50 };                   /* title.c TITLE_OVER; audio.c T_DEFEAT */
static int title(void)
{
    int over = N(Title__screen) == SC_OVER;          /* a lost battle's: its tune goes on until the title */
    if (!N(Title__result)) au_play(over ? T_OVER : N(Title__screen) ? T_SAVE : T_TITLE, over ? 90 : N(Title__screen) ? 60 : 30);
    else if (N(Title__action) != 2) au_play(0, 24);
    if (UP(Title__result)) return N(Title__action) ? S_DONE : S_CONFIRM;
    if (UP(Title__notice)) return S_ERROR;
    if (UP(Title__help)) return S_HELP;
    return MOVED(L_Title__screen, L_Title__row, L_Title__answer, L_Title__notice, L_Title__help, L_Title__quit) ? answer() : 0;
}

static int deploy(void)
{
    int i, put = 0;
    au_play(T_DEPLOY, 30);
    for (i = 0; i < 25; i++) put |= au_m[s + L_Deploy__placed + i] != old[L_Deploy__placed + i];
    if (UP(Deploy__done)) return S_DONE;
    if (N(Deploy__squad) != O(Deploy__squad)) return N(Deploy__squad) ? S_DONE : S_CANCEL;   /* the other squad: START, CROSS */
    if (UP(Deploy__note)) return N(Deploy__note) == 2 ? S_TAKEN : S_REFUSED;
    if (put) return N(Deploy__n) == O(Deploy__n) ? S_SWAP : answer();
    return MOVED(L_Deploy__row, L_Deploy__col, L_Deploy__unit, L_Deploy__confirm, L_Deploy__note) ? answer() : 0;
}

/* worldmap.c's screens: map, town, store, shop, fitting, office, hire, rename, fur shop, bar, rumors, rumor, a random
   battle met: its effect, wldcore_menu_step_event_transition_level: the music leaves, one sound at its fourth step */
enum { SC_SHOP = 3, SC_BAR = 9, SC_MET = 12, SC_STORY = 13, MET_SOUND = 16, MAP_NOTE_SAVED = 4 };
static int map(void)
{
    static const uint8_t tune[12] = { T_MAP, T_MAP, T_SHOP, T_SHOP, T_SHOP, T_OFFICE, T_OFFICE, T_OFFICE, T_FUR, T_BAR, T_BAR, T_BAR };
    static int calm, came;
    int sc = N(Map__screen), result = (int)au_rd16(s + L_Map__result), was = old[L_Map__result] << 8 | old[L_Map__result + 1];
    calm = sc == O(Map__screen) ? calm + 1 : 0;      /* its fade draws with the screen that is left (worldmap.c) */
    if (sc == SC_MET || sc == SC_STORY) { came = 0; au_play(0, 60); key = TIKEY_VOID; return calm != MET_SOUND ? 0 : sc == SC_MET ? S_LEAVE : S_STORY; }
    if (N(Map__handoff) && N(Map__chapter)) {        /* the chapter is over: the burning fort's tune goes on, until the map */
        au_play(T_ENDED, 16);
        return N(Map__handoff) != O(Map__handoff) ? answer() : 0;
    }
    if (!result && sc < 12 && calm >= 6) au_play(sc == SC_SHOP && N(Map__fur) ? T_FUR : tune[sc], 16);
    if (money && old_money != au_rd32(money)) { jot("gils : %u -> %u", (unsigned)old_money, (unsigned)au_rd32(money)); return S_GIL; }
    if (O(Map__moving) && !N(Map__moving)) came = 1;   /* the arrival waits: the game saves before it says a battle is met */
    if (result) came = 0;
    if (result != was) return result >= 100 ? S_LEAVE : S_CONFIRM;
    if (N(Map__road) != O(Map__road)) {              /* wldcore_menu_step_map_path_level: a road is drawn, then its place appears */
        if (O(Map__road) == 1) au_put(AU_OFF, S_PATH, 0);
        if (N(Map__road)) return N(Map__road) == 1 ? S_PATH : S_PLACE;
    }
    if (came && ++came > 8) { came = 0; return S_ARRIVE; }
    if (UP(Map__note)) return N(Map__note) == MAP_NOTE_SAVED ? S_DONE : S_REFUSED;
    if (UP(Map__help) || UP(Map__detail) || UP(Map__who)) return S_HELP;
    if (N(Map__moving)) return O(Map__moving) ? 0 : answer();
    if (N(Map__rpage) != O(Map__rpage) && N(Map__screen) == O(Map__screen)) return S_TEXT_PAGE;      /* a rumor's next page */
    return MOVED(L_Map__menu, L_Map__row, L_Map__screen, L_Map__trow, L_Map__buy, L_Map__cat, L_Map__detail, L_Map__ask, L_Map__qty,
                 L_Map__digit, L_Map__no, L_Map__card, L_Map__rpage, L_Map__note, L_Map__handoff, L_Map__help, L_Map__who, L_Map__wrow) ? answer() : 0;
}

/* manage.c's screens */
enum { M_LEARN = 5, M_PICK = 7, M_ITEM = 8 };
static int manage(void)
{
    int sc = N(Manage__screen), was = O(Manage__screen), a = answer();
    if (room != T_BAR) au_play(T_FORM, 16);
    if (UP(Manage__job_anim)) { au_put(AU_TUNE, T_JOB, 0); return S_CONFIRM; }
    if (UP(Manage__note)) return S_ERROR;
    if (UP(Manage__help) || UP(Manage__detail)) return S_HELP;
    if (O(Manage__remove) == 1 && N(Manage__remove) == 2) return S_DISMISS;
    if (O(Manage__confirm) == 1 && !N(Manage__confirm) && sc == M_LEARN && a == S_CONFIRM) return S_LEARNED;
    if (was == M_PICK && sc != was && a == S_CONFIRM) return S_EQUIP;
    if (O(Manage__confirm) == 1 && !N(Manage__confirm) && sc == M_ITEM && a == S_CONFIRM) return S_EQUIP;   /* Best, Remove all: Yes */
    if (sc != was && a == S_CURSOR) return S_PAGE;   /* the sheet's tabs */
    return MOVED(L_Manage__screen, L_Manage__unit, L_Manage__row, L_Manage__top, L_Manage__confirm, L_Manage__note, L_Manage__detail, L_Manage__help,
                 L_Manage__job_pos, L_Manage__remove, L_Manage__remove_row, L_Manage__lcat, L_Manage__inv_all) ? a : 0;
}

/* ---- a story scene ---- */
static int is_story(uint32_t p)                      /* scene.c opening_story: count, offsets, beats */
{
    unsigned n = p & 1 ? 0 : au_get(p, 2);
    return n && n < 256 && au_get(p + 2, 2) == 2 + 2 * n && (n < 2 || au_get(p + 4, 2) >= 2 + 2 * n + 6);
}

/* the event most of the first messages belong to; 0: no message, -1: none known */
static int event_of(uint32_t p)
{
    static uint8_t votes[512];
    unsigned n = au_get(p, 2), i, k, c, best = 0, texts = 0;
    memset(votes, 0, sizeof votes);
    for (i = 0; i < n && texts < 8; i++) {
        uint32_t b = p + au_get(p + 2 + 2 * i, 2);
        Hash h = { 0x811C9DC5u, 0 };
        b += 4 + 8 * (au_get(b + 1, 1) & 15);
        for (k = 0; k < 40 && au_get(b, 1); k++) b++;            /* the speaker */
        for (b++, k = 0; k < 200 && (c = au_get(b + k, 1)); k++) letter(&h, (int)c);
        if (!h.n) continue;
        texts++;
        for (k = 0; k < says; k++) if (say[k].key == h.h && say[k].event < 512) votes[say[k].event]++;
    }
    for (i = 1; i < 512; i++) if (votes[i] > votes[best]) best = i;
    return best ? (int)best : texts ? -1 : 0;
}

static int is_card(uint32_t p)                       /* a scene set of titles only: a battle's name */
{
    uint32_t v = au_get(p, 2) << 16 | au_get(p + 2, 2), at;
    unsigned n, i, t;
    if (v != 0x46534331 && v != 0x46534332) return 0;            /* "FSC1", "FSC2" */
    at = p + (v & 1 ? 12 : 20);
    for (n = au_get(p + 10, 2), i = 0; i < n; i++)
        if ((t = au_get(at + 8 * i, 1)) != 1 && t != 3 && t != 5) return 0;
    return n > 0;
}

/* the scenes that are no event of the original, so whose text names no tune: theirs, by scene set */
static const struct { uint8_t set, tune; const char *name; } own[] = { { 9, T_PROLOGUE, "introduction d'Alazlam" } };

/* a scene that follows another one at once: the finished one's text stays in memory while the next loads,
   and named its tune again (Igros's office, then its citadel, 2026-12-26) */
static int past;
static uint32_t past_t0;
static void next_scene(void) { past = sy.event; past_t0 = au_now; story_reset(0); }

static int skip_prompt(void)                         /* "Skip scene?": No / Yes */
{
    if (UP(Scene__skip_ask)) return S_CONFIRM;
    if (O(Scene__skip_ask) && !N(Scene__skip_ask)) return N(Scene__done) ? S_DONE : S_CANCEL;
    return N(Scene__skip_ask) != O(Scene__skip_ask) ? S_CURSOR : 0;
}

static int scene(void)
{
    int reveal = (int)au_rd16(s + L_Scene__open_reveal), offset = (int)au_rd16(s + L_Scene__open_offset), beat = N(Scene__open_beat);
    int was = old[L_Scene__open_reveal] << 8 | old[L_Scene__open_reveal + 1];
    uint32_t a, v;
    unsigned k;
    static int alive, seen;                          /* it moved, or stays: a finished scene's memory does neither (journal_screen) */
    if (fresh) alive = seen = 0;
    if (N(Scene__set_id) != O(Scene__set_id)) { next_scene(); story = work = 0; fresh = 1; }   /* the next one, loaded at the same place */
    if (!fresh && N(Scene__skip_ask) != O(Scene__skip_ask)) return skip_prompt();
    for (k = 0; k < sizeof own / sizeof *own; k++)
        if (own[k].set == N(Scene__set_id)) {        /* the original's introduction types and turns in silence */
            if (!alive && (++seen > 72 || reveal != was || N(Scene__step) != O(Scene__step))) { alive = 1; jot("écran : %s", own[k].name); }
            if (alive) au_play(own[k].tune, 30);
            return 0;
        }
    if (!work || !au_block(work, L_SceneWork)) {
        work = 0;
        if (!(au_now % 6)) for (a = handles(0); a && !work; a = handles(a)) if (au_block(au_rd32(a) + 2, L_SceneWork)) work = au_rd32(a) + 2;
    }
    if (!(au_now % 6))
        for (a = s - 0x80; a < s + 0x100; a += 2) {              /* the program's own pointers, beside its state */
            v = au_rd32(a);
            if (v < 0x100 || v == story) continue;
            if (is_story(v)) { int e = event_of(v); if (e > 0 && e == past && au_now - past_t0 < GRACE) break; story = v; if (e > 0 && e != sy.event) enter(e); break; }
            if (!story && is_card(v)) { au_play(T_CARD, 30); story = v; break; }
        }
    story_frame(work ? work + L_SceneWork__dialog : 0, work + L_SceneWork__dialog_key, offset, beat);
    if (fresh || N(Scene__step) != O(Scene__step)) return 0;
    if (reveal > was) return S_LETTER;               /* its pages turn in silence: battle_text_character_handling_thread */
    return N(Scene__choice_row) != O(Scene__choice_row) ? answer() : 0;
}

/* the campaign's save in the program: its gil tells a sale from a refusal */
static void find_money(void)
{
    uint32_t a;
    for (a = block; a + L_Save < end; a += 2)
        if (au_rd32(a) == 0x46535639 && au_m[a + L_Save__n] && au_m[a + L_Save__n] <= 24 && au_rd32(a + L_Save__money) < 100000000u) {   /* "FSV9" */
            money = a + L_Save__money; old_money = au_rd32(money);
            return;
        }
}

static void still(void)                              /* the scenes' ambiences stop with them */
{
    if (au_ambient) au_put(AU_ENV, 0xFF, 30);
}

void screens_leave(void) { prog = P_NONE; lost = au_now; room = 0; key = TIKEY_VOID; still(); }

static void journal_screen(void)                     /* the program, then its own screen */
{
    static const char *const name[P_N] = { "", "titre", "scène", "déploiement", "carte du monde", "formation" };
    static const char *const place[13] = { "carte", "ville", "magasin", "achat ou vente", "essayage", "bureau", "recrutement", "renommer", "fourreur", "bar", "rumeurs", "rumeur", "combat aléatoire" };
    static const char *const sheet[13] = { "équipe", "menu", "statut", "équipement", "capacités", "apprendre", "jobs", "choix d'un objet", "objet", "inventaire", "ordre", "tableau des jobs", "" };
    static int was, screen, last, still, seen, held_for;
    int sc = prog == P_MAP ? N(Map__screen) : prog == P_MANAGE ? N(Manage__screen) : prog == P_TITLE ? N(Title__screen) : 0;
    held_for = prog == seen ? held_for + 1 : 0; seen = prog;
    if (prog == P_SCENE && held_for < 72) return;    /* a scene's leftovers, until the next program runs (48 frames, the formation) */
    if (prog != was) { if (prog) jot("écran : %s", name[prog]); was = prog; screen = 0; }
    still = sc == last ? still + 1 : 0; last = sc;   /* the map's fade draws both screens in turn */
    if (sc != screen && still >= 6) {
        if (prog == P_MAP && sc < 13) jot("écran : %s", place[sc]);
        else if (prog == P_MANAGE && sc < 13) jot("écran : %s", sheet[sc]);
        else if (prog == P_TITLE) jot("écran : %s", sc == SC_OVER ? "défaite" : sc ? "sauvegardes" : "titre");
        screen = sc;
    }
}

void screens_frame(void)
{
    static int (*const read[P_N])(void) = { NULL, title, scene, deploy, map, manage };
    int sound;
    find_program();
    journal_screen();
    if (!prog) { if (au_now - lost == GRACE) { au_play(0, 30); still(); } return; }
    if (fresh) {
        memcpy(old, au_m + s, size[prog]);
        if (prog == P_SCENE) next_scene(); else { still(); sy.event = 0; }
    }
    if (prog == P_MAP) { if (!money && !(au_now % 12)) find_money(); room = au_m[s + L_Map__screen] >= SC_BAR && au_m[s + L_Map__screen] < SC_MET ? T_BAR : 0; }
    sound = read[prog]();
    if (sound && !fresh) { au_put(AU_SFX, sound, 0); if (sound != S_LETTER) key = TIKEY_VOID; }
    memcpy(old, au_m + s, size[prog]);
    if (money) old_money = au_rd32(money);
    fresh = 0;
}
