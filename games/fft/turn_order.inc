#include "order_rows.h"
#ifdef FFT_CHAPTER
static u8 pending_live(u8 i);                 // pending_next.inc
#include "cast_target.h"                      // [diamond] below: where the cast will land
#endif
// One entry into the sorted list: after every entry of a lower key (a tie keeps the order the
// entries came in), never above the first `lo`. The list's new length; 0 when the entry falls
// after every one kept.
static u8 order_put(u8 *out, u16 *tk, u8 n, u8 lo, u8 depth, u16 k, u8 code)
{
    u8 j;
    for (j = n; j > lo && tk[j - 1] > k; j--)
        if (j < depth) { tk[j] = tk[j - 1]; out[j] = out[j - 1]; }
    if (j >= depth) return 0;
    tk[j] = k; out[j] = code;
    return n < depth ? (u8)(n + 1) : n;
}
#ifdef FFT_CHAPTER
// A deferred action's rows (battle_action_calculate_at_list): at the tick its charge runs out,
// before every turn reached in that tick (its key's low byte is 0, a turn's is 100 - CT >= 1),
// after the actions already due then (the source places the units in slot order). A
// performance comes back every `every` ticks while the list lasts, as the source repeats it.
static u8 order_action(u8 *out, u16 *tk, u8 n, u8 lo, u8 depth, u16 tick, u8 every, u8 a)
{
    u8 m;
    while (tick < 256 && (m = order_put(out, tk, n, lo, depth, (u16)(tick << 8), (u8)(ORDER_ACT | a))) != 0) {
        n = m;
        if (!every) break;
        tick += every;
    }
    return n;
}
// The ticks the previewed action would charge (battle_action_prepare_attack, as COMMAND
// charges it: command_cast's core_cast_ticks, command_skill's charge_ticks, jump_order's 50 /
// Speed). 0: it happens at once.
static u8 order_ticks(u8 a, AbId ab)
{
    const u8 *r;
    if (ab >= ABIL_DEFEND || CMD_SET(&st.unit[a]) == 21) return 0;    // no ability; Math never charges
    if (jump_ability(ab)) { u8 t = (u8)(50U / (st.unit[a].sp ? st.unit[a].sp : 1U)); return t ? t : 1; }
    if (abilities[ab].flags & AF_CHARGE) return charge_ticks[ab - 0x196];
    r = cj_range(common, ab);
    return (abilities[ab].flags & AF_CAST) && r ? core_cast_ticks(r[12], r[5] & 4,
        st.support[a] == SUPPORT_SHORT_CHARGE, st.support[a] == SUPPORT_NON_CHARGE) : 0;
}
// A performance repeats (performance_pending: the same period again after each pulse).
static u8 order_every(AbId ab)
{
    const u8 *r = ab < ABIL_DEFEND ? cj_range(common, ab) : 0;
    return r && (r[5] & 4) && performance_formula(abilities[ab].formula) ? (u8)(r[12] & 127) : 0;
}
#endif

#ifdef FFT_CHAPTER
// [right] or [left] on an ability list's entry previews it
// (battle_menu_build_ability_preview_at_list): the ability under the glove. Only an ability
// list has the preview (battle_menu_run_scrolling_ability_list_thread, reached once a skill set
// is picked); the Act list, Attack included, has none.
static AbId order_planned(void) { return known_cmd(st.act, st.skill); }
#endif

// FFT's AT list: the active unit, then each living unit's next turns, its clock run alone
// (no bonus at their end), sorted by tick then by the CT reached (the higher first), a tie in
// unit order. At each turn change only; reciprocal products skip constant-speed
// segments. Haste/Slow need at most three segments, never a per-tick simulation.
// The deferred actions (Charge, casts, Jump, performances: st.pending) have their rows too,
// ORDER_ACT | the caster, as the source's own list mixes them (3DS KCK_19).
// The preview ([right]/[left] on an ability, ORDER_PREVIEW) is battle_action_preview_at_list's: the
// list without the active unit's current turn (battle_menu_build_ability_preview_at_list
// shows the entries after it), its deferred action replaced by the one planned -- at once
// (charge 0: first) or when its charge runs out.
u8 turn_forecast(u8 *out, u8 depth)
{
    u16 tk[ORDER_DEEP];
    u8 i, t, n = 1, lo = 1;
    Unit *u;
#ifdef FFT_CHAPTER
    u8 view = st.mode == M_ORDER && (st.status_info & ORDER_PREVIEW), due = 0, every = 0;
    AbId plan = NO_ABIL;
    if (view) {
        plan = order_planned();
        due = order_ticks(st.act, plan);
        every = order_every(plan);
        if (due) n = lo = 0;                           // no row at once: the list starts later
    }
    out[0] = view ? (u8)(ORDER_ACT | st.act) : st.act; tk[0] = 0;
#else
    out[0] = st.act; tk[0] = 0;
#endif
    for (i = 0, u = st.unit; i < NUNIT; i++, u++) {
        u16 tick = 0, ct = u->ct;
        u16 haste=0,slow=0;
        u8 speed=u->sp?u->sp:1; // original AT forecast clamps0, the real clock does not
        if (!u->hp) continue;
#ifdef FFT_CHAPTER
        if(!unit_on_field(u))continue;
        if(u->status_flags&STATUS_CT_FROZEN){
            u8 stop=core_status_current(&u->statuses,3)&2,sleep=core_status_current(&u->statuses,4)&0x10;
            if((!stop&&!sleep)||(u->statuses.innate[3]&2)||(u->statuses.innate[4]&0x10))continue;
            if(stop)tick=u->status_ct[SID_STOP-SID_POISON];
            if(sleep&&tick<u->status_ct[SID_SLEEP-SID_POISON])tick=u->status_ct[SID_SLEEP-SID_POISON];
        }
        // its action waits as its turns do (Stop, Sleep); one already due when the window
        // opened inside the clock's charge wave still lands in this tick
        if (view && i == st.act) {
            if (due) n = order_action(out, tk, n, lo, depth, (u16)(tick + due + st.open_ct_phase), every, i);
        } else if (st.pending[i].state && pending_live(i))
            n = order_action(out, tk, n, lo, depth, (u16)(tick + st.pending[i].ticks + st.open_ct_phase),
                             st.pending[i].state == DEFER_PERFORMING ? order_every(st.pending[i].ability) : 0, i);
        if(unit_airborne(u))continue;
        {
            u8 rate=core_status_current(&u->statuses,3),innate=u->statuses.innate[3];
            if(rate&8){haste=innate&8?512:u->status_ct[SID_HASTE-SID_POISON];haste=haste>tick?haste-tick:0;}
            if(rate&4){slow=innate&4?512:u->status_ct[SID_SLOW-SID_POISON];slow=slow>tick?slow-tick:0;}
        }
#endif
        for (t = 0; t + 1 < depth; t++) {
            u8 m;
            while (ct < 100) {
                u16 gain=speed,span=0,k2;
                if(slow){gain>>=1;if(!gain)gain=1;span=slow;}
                else if(haste){gain+=gain>>1;span=haste;}
                // Base Speed is at most50. Haste51..75 needs at most two ticks
                // from any CT below100, so the existing51-entry table suffices.
                k2=gain>50?(100-ct>gain?2:1):
                    (u16)(((u32)(u16)(100-ct+gain-1)*ct_recip[gain])>>15);
                if(span&&k2>span)k2=span;
                tick+=k2;ct+=k2*gain;
                slow=slow>k2?slow-k2:0;haste=haste>k2?haste-k2:0;
            }
            if (tick >= 256) break;
            ct = ct >= 200 ? ct - 200 : ct - 100; // source AT keeps Quick255's55 remainder
            m = order_put(out, tk, n, lo, depth, (u16)(tick << 8 | (100 - ct)), i);
            if (!m) break;                         // later than every turn kept
            n = m;
        }
    }
    for (t = n; t < depth; t++) out[t] = 0xFF;
    return n;
}

// The six an ordinary turn change forecasts.
void turn_order(void) { turn_forecast(st.turns, ORDER_N); }

// The unit a row stands for: the turn's own, or the action's caster.
#define ORDER_UNIT(code) ((u8)((code) & (u8)~ORDER_ACT))

// CHOICE_MENU.md rule 2: the Turn window is as wide as its widest row, measured over the whole
// list (every page, so paging never changes it) with the window's own font: the label + 13
// (text_x 3, one free pixel, the scroll triangle's 5 and 4 to the frame: rule 2's 12 plus the
// pixel the last row's triangle needs), an enemy's + 17 so that its name ends one pixel before
// its diamond (make_window), ORDER_WIDE at most.
#if MOD_CORE
static u8 ui_width(const char *s);          // fft.c's; in one piece this list comes first
#endif
static u8 order_width(const u8 *deep, u8 n)
{
    u8 i, w = 0;
    for (i = 0; i < n; i++) {
        u8 code = deep[i], a = ORDER_UNIT(code), v;
        char s[4];                             // the row's number, as window_label writes it
        s[0] = (char)('0' + (i + 1) / 10); s[1] = (char)('0' + (i + 1) % 10); s[2] = ' '; s[3] = 0;
        v = (u8)(ui_width(s) + ui_width(unit_name(a)) + (st.unit[a].team == TEAM_ENEMY ? 17 : 13));
#ifdef FFT_CHAPTER
        if (code & ORDER_ACT) v = (u8)(v + ui_width(ABIL_NAME(order_ability(code))) + ui_width(" []"));
#endif
        if (v > w) w = v;
    }
    return w < ORDER_WIDE ? w : ORDER_WIDE;
}

// The Turn window's page (fft.c, M_ORDER), kept in this cold image so the resident
// carries none of it. The whole list is made on the stack and only the six rows shown
// are kept, so the battle holds no second list and Work keeps its measured size. The
// window's own cache key carries the page and, above it, the whole list's length.
// ORDER_FIND: the row is the list's own to pick (the preview's action, else the unit's next
// turn) and st.status_row takes it. Returns the cell the selected row's unit stands on.
#define ORDER_FIND 0xFF
u8 turn_page(u8 row)
{
    u8 top = (u8)(row < ORDER_N ? 0 : row - ORDER_N + 1), i;
    if (row == ORDER_FIND || (u8)W->win_k[1] != top) {
        u8 deep[ORDER_DEEP], n = turn_forecast(deep, ORDER_DEEP);
        if (row == ORDER_FIND) {
            u8 want = (u8)(ORDER_ACT | st.act);
            for (row = 0; row < n && deep[row] != want; row++) {}
            if (row >= n) for (row = 0; row < n && deep[row] != st.act; row++) {}
            if (row >= n) row = 0;
            st.status_row = row;
            top = (u8)(row < ORDER_N ? 0 : row - ORDER_N + 1);
        }
        for (i = 0; i < ORDER_N; i++) st.turns[i] = (u8)(top + i) < n ? deep[top + i] : 0xFF;
        W->win_k[1] = (u16)(n << 8 | top);
        W->win_w = order_width(deep, n);       // make_window's width for this list
        W->win_k[0] = 0;                       // its rows are other units now
    }
    return UNIT_CELL(&st.unit[ORDER_UNIT(st.turns[row - top])]);
}

// [APPS] opens the Turn window from the turn menu, the map or an aim; [right] or [left] over
// an ability list's entry opens it as the source's preview of that entry
// (battle_menu_run_scrolling_ability_list_thread: LEFT/RIGHT start
// battle_menu_preview_ability_turn_at_list), the glove on the row the action lands on. The
// cursor is kept to come back to.
u8 order_open(u8 preview)
{
    u8 c;
    st.back = st.mode; st.mode = M_ORDER;
    st.status_col = (u8)CURSOR_CELL;
    st.status_info = (u8)(ORDER_SAVED | (preview ? ORDER_PREVIEW : 0));
    W->win_k[1] = 0xFFFF;                     // no page of that number: it is made
    c = turn_page(preview ? ORDER_FIND : (u8)(st.status_row = 0));
    if (preview) cursor_place(c);
    return 0;
}

#ifdef FFT_CHAPTER
// [diamond] held on a deferred action's row: the cursor (and the camera after it) on its
// target, ringed as an aimed tile is (st.back = M_AIM for the hold: rings() then draws
// st.reach); let go, the cursor is back on the row's unit (3DS KCK_19, as KCK_03 shows a
// unit's Move reach in browse). An area cast's footprint is TARGETS' own (ai_area_reach, the
// AI's aim shows it the same way): its caster + 1 is returned for the resident to ask it, so
// this image carries no second copy of the area rule. An aim's own rings behind the window
// are kept: the cursor alone goes. A previewed action has no target yet.
static u8 order_target(u8 code)
{
    u8 a = ORDER_UNIT(code), kind = st.pending[a].state, c;
    AbId ab = st.pending[a].ability;
    u16 cell;
    if (!(code & ORDER_ACT) || (st.status_info & ORDER_PREVIEW && a == st.act) || !kind) return 0;
    cell = kind == DEFER_PERFORMING ? UNIT_CELL(&st.unit[a])
         : kind >= DEFER_CAST_TILE ? cast_target_cell(kind == DEFER_CAST_UNIT, st.pending[a].tile)
         : st.pending[a].tile;
    if (cell >= MAP_N) return 0;
    cursor_place((u8)cell);
    st.status_info |= ORDER_AREA;
    if (st.back == M_TARGET || st.back == M_AIM || st.back == M_CAST_RANGE) return 0;   // its reach kept
    for (c = 0;; c++) {
        st.reach[c] = c == cell ? 1 : 255;
        if (c + 1 >= MAP_N) break;
    }
    st.status_info = (u8)(st.status_info | (st.back + 1) << 3);
    st.back = M_AIM; hl_seq++;
    if (kind < DEFER_CAST_TILE) return 0;
    st.ai_ab = ab; st.ai_tgt = (u8)cell;      // AI scratch: a player's turn plans nothing
    return (u8)(a + 1);
}
#endif

// M_ORDER's keys (moved here from modal_input.inc): UP/DOWN select an entry and scroll the
// window through the whole list (ORDER_DEEP entries, six shown), the cursor (and the camera,
// which follows it) goes to that row's unit; [diamond] held on an action's row shows its
// target (order_target, whose answer it returns); any other key closes it, puts the cursor
// back and makes the six the HUD's own again. st.status_row/status_col/status_info: the
// selection, the saved cursor, the ORDER_* bits.
u8 order_keys(void)
{
    u8 r = st.status_row, n = (u8)(W->win_k[1] >> 8);
    u16 c = 0x100;
#ifdef FFT_CHAPTER
    if (st.status_info & ORDER_AREA) {
        u8 back = (u8)(st.status_info >> 3);
        if (input_held(K_C)) return 0;         // while held nothing else is read
        if (back) { st.back = (u8)(back - 1); hl_seq++; }
        st.status_info &= ORDER_SAVED | ORDER_PREVIEW;
        c = turn_page(r);
    } else if (input_pressed(K_C)) return order_target(st.turns[r - (u8)W->win_k[1]]);
    else
#endif
    if (input_pressed(K_UP | K_DOWN)) {
        if (!n) n = 1;                         // the whole list's length, kept by the window
        r = input_pressed(K_UP) ? (r ? r - 1 : (u8)(n - 1)) : (u8)(r + 1 < n ? r + 1 : 0);
        st.status_row = r;
        c = turn_page(r);
    } else if (input_pressed(K_A | K_B | K_ENTER | K_ESC | K_APPS | K_LEFT | K_RIGHT)) {
        if (st.status_info & ORDER_SAVED) c = st.status_col;
        st.status_row = st.status_info = 0; st.mode = st.back;
        turn_order();                          // the six the scrolled window borrowed
    }
    if (c < 0x100) cursor_place((u8)c);
    return 0;
}

// [F2] / [F4]: the previous or next unit, FFT's START button (manual p.9, battlefield:
// "Cursor will point to units not associated with friendly/enemy forces"; with a menu
// open it does nothing, as there it points at no unit). The source's own unit list
// groups the player's units before the enemy's rather than following the encounter's
// order, so the walk is ranked the same way: the enemy's side after every other, each
// side in unit order, and it closes on itself. The original walks it one way, we walk
// it both. Returns the cell to move the cursor to.
#define CYCLE_RANK(i) ((s16)((st.unit[i].team == TEAM_ENEMY ? NUNIT : 0) + (i)))
u8 unit_cycle(u8 forward)
{
    u8 i, n = unit_at_cell(CURSOR_CELL), best = 0xFF, wrap = 0xFF;
    s16 here = n ? CYCLE_RANK(n - 1) : forward ? -1 : (s16)(2 * NUNIT);
    for (i = 0; i < NUNIT; i++) {
        s16 r;
        if (st.unit[i].x >= MAP_W || st.unit[i].z >= MAP_H || DC_OBJ(st.unit[i].dc)) continue;
#ifdef FFT_CHAPTER
        if ((st.scenery & SCENERY_CYCLE_LIVE) && !st.unit[i].hp) continue;   // Settings: living only
#endif
        r = CYCLE_RANK(i);
        if (forward) {
            if (r > here && (best == 0xFF || r < CYCLE_RANK(best))) best = i;
            if (wrap == 0xFF || r < CYCLE_RANK(wrap)) wrap = i;
        } else {
            if (r < here && (best == 0xFF || r > CYCLE_RANK(best))) best = i;
            if (wrap == 0xFF || r > CYCLE_RANK(wrap)) wrap = i;
        }
    }
    if (best == 0xFF) best = wrap;
    return best == 0xFF ? (u8)CURSOR_CELL : (u8)UNIT_CELL(&st.unit[best]);
}

// ORDER's mod_entry follows the status runtime in fft.c.
