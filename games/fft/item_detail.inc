#ifndef FFT_ITEM_DETAIL_INC
#define FFT_ITEM_DETAIL_INC
// The campaign's one item detail panel, opened by [MODE] wherever an item can be pointed at:
// the shop's Buy and Sell lists, management's Equip, the battle's and deployment's equipment
// views. It is drawn from ffmg's item record, so it needs no allocation and no state, over
// whatever is behind it.
// The includer defines ID_TEXT(x,y,s,color,limit), ID_NUM(x,y,n), ID_ICON(x,y,id) and
// ID_ADV(c) (its font's advance for one character), and has item_help, item_effect and
// item_jobs (FFT's own texts in ffid).
#ifdef ID_ICON
enum { IR_TYPE = 3, IR_HP = 5, IR_WP = 13, IR_EV = 14 };    // ffmg's record: the category, HP MP PA MA SP Move Jump, WP, evade %

// The family names the Shop Guide uses, by the item's category byte (a run of strings: an image of
// the battle has no table of pointers).
static const char *item_family(u8 kind)
{
    const char *s = "\0Dagger\0Ninja Sword\0Sword\0Knight Sword\0Katana\0Axe\0Rod\0Staff\0Flail\0Gun\0Crossbow\0Bow\0"
        "Harp\0Book\0Spear\0Stick\0Bag\0Cloth\0Shield\0Helmet\0Hat\0Hair Adornment\0Armor\0Clothing\0Robe\0Shoes\0"
        "Armguard\0Ring\0Armlet\0Cloak\0Perfume\0Shuriken\0Bomb\0Item";
    for (kind = kind > 34 ? 34 : kind; kind; kind--) while (*s++) {}
    return s;
}
#endif

// FFT's description, wrapped on the caller's own font. Three lines are enough for every one of
// the 253 the disc carries. `item_detail_line` gives one line at a time, so a caller that draws
// a line a frame (the battle's status page) and one that draws a whole panel share the wrap.
static u8 item_detail_line(const char *s, u8 limit, u8 want, char *out)
{
    u8 row;
    for (row = 0; *s; row++) {
        u8 n = 0, last = 0, width = 0;
        if (*s == 1) s += (u16)((u16)(u8)s[1] << 8 | (u8)s[2]);   // on to an ability's reach (item_help.py)
        while ((u8)s[n] > '\n' && n < 63) {
            u8 adv = ID_ADV(s[n]);
            if (width + adv > limit) break;
            if (s[n] == ' ') last = n;
            width = (u8)(width + adv); n++;
        }
        if ((u8)s[n] > '\n' && last) n = last;
        if (row == want) { memcpy(out, s, n); out[n] = 0; return n; }
        s += n;
        if (*s == '\n') s++;               // an effect's own line
        while (*s == ' ') s++;
    }
    out[0] = 0;
    return 0;
}
#ifdef ID_TEXT
// The menus' [MODE] help (CHOICE_MENU.md rule 10): the entry described across the top of the
// screen, white on a black strip of up to four lines (the last an ability's reach) -- the battle's charge note's look.
static void help_strip(const char *t)
{
    char line[64];
    u8 r;
    for (r = 0; r < 4 && item_detail_line(t, 156, r, line); r++) {
        draw_rect(0, (s16)(7 * r), 160, 9, C_BLACK);
        ID_TEXT(2, (s16)(1 + 7 * r), line, C_WHITE, 158);
    }
}
#endif
#ifdef ID_ICON
// `effect`: the source's effect lines, their values grey and the label before the colon black
// (drawn again over the grey one, glyph for glyph). Returns the lines drawn.
static u8 item_detail_text(const char *s, s16 x, s16 y, u8 limit, u8 lines, u8 effect)
{
    char line[64];
    u8 row, k;
    for (row = 0; row < lines; row++) {
        if (!item_detail_line(s, limit, row, line)) break;
        ID_TEXT(x, (s16)(y + 7 * row), line, effect ? C_DGRAY : C_BLACK, 158);
        for (k = 0; effect && line[k] && line[k] != ' '; k++)
            if (line[k] == ':') { line[k + 1] = 0; ID_TEXT(x, (s16)(y + 7 * row), line, C_BLACK, 158); break; }
    }
    return row;
}
static void item_detail_wrap(const char *s, s16 x, s16 y, u8 limit, u8 lines)
{ item_detail_text(s, x, y, limit, lines, 0); }
#endif

#ifdef ID_ICON
// The piece `id`, of ffmg's record r; page 2: who may wear it.
static void item_detail_draw(const u8 *r, u8 id, const char *name, u8 page)
{
    static const char label[7][4] = { "HP", "MP", "PA", "MA", "Spd", "Mov", "Jmp" };
    const char *help = item_help(id), *effect = item_effect(id), *who = item_jobs(id);
    const s8 *stat = (const s8 *)r + IR_HP;
    char line[64];
    s16 y;
    u8 i, shown = 0, h = 0, e = 0, n = 0;
    // The panel grows to the screen's foot, its hint dropped, only when the description, the
    // effects and the bonuses do not fit its usual 74 rows (Ribbon's eighteen immunities).
    while (h < 3 && item_detail_line(help, 140, h, line)) h++;
    while (e < 7 && item_detail_line(effect, 140, e, line)) e++;
    for (i = 0; i < 7; i++) n = (u8)(n + !!stat[i]);
    y = (s16)(36 + 7 * (h + e) + (n ? 2 + 9 * ((n + 3) >> 2) : 0));
    i = y > 76;
    draw_rect(5, 13, 150, i ? 86 : 74, C_BLACK);
    draw_rect(6, 14, 148, i ? 84 : 72, C_WHITE);
    ID_ICON(10, 16, id);
    ID_TEXT(22, 17, name, C_BLACK, 152);
    ID_TEXT(22, 26, item_family(r[IR_TYPE]), C_DGRAY, 152);
    if (*who) ID_TEXT(132, 17, page > 1 ? "< 2/2" : "1/2 >", C_DGRAY, 152);
    // The source's own Help box prints "Attack power:13  Evade:5%" under the name.
    if (r[IR_WP]) { ID_TEXT(80, 26, "Power", C_DGRAY, 152); ID_NUM(106, 26, r[IR_WP]); }
    // (a shield's, a cloak's: their two evades are the first line of its effects)
    if (r[IR_WP] && r[IR_EV]) { ID_TEXT(118, 26, "Ev", C_DGRAY, 152); ID_NUM(130, 26, r[IR_EV]);
                    ID_TEXT((s16)(130 + (r[IR_EV] > 9 ? 9 : 5)), 26, "%", C_DGRAY, 152); }
    if (!i) ID_TEXT(10, 78, "MODE or SHIFT closes", C_DGRAY, 152);
    y = 36;
    if (page > 1) { item_detail_text(who, 10, y, 140, 6, 0); return; }
    if (h) y = (s16)(y + 7 * item_detail_text(help, 10, y, 140, h, 0));
    if (e) y = (s16)(y + 7 * item_detail_text(effect, 10, y, 140, e, 1));
    y = (s16)(y + 2);
    if (y < 60 && !e) y = 60;                // the usual place, under a full description
    for (i = 0; i < 7; i++) {
        if (!stat[i]) continue;
        ID_TEXT((s16)(10 + 36 * (shown & 3)), y, label[i], C_BLACK, 152);
        ID_TEXT((s16)(10 + 36 * (shown & 3) + 16), y, stat[i] > 0 ? "+" : "-", C_BLACK, 152);
        ID_NUM((s16)(10 + 36 * (shown & 3) + 22), y, (u16)(stat[i] > 0 ? stat[i] : -stat[i]));
        if ((shown & 3) == 3) y += 9;
        shown++;
    }
}
#endif
#endif
