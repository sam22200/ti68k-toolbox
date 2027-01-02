#ifndef FFT_ITEM_HELP_INC
#define FFT_ITEM_HELP_INC
// FFT's own texts for the battle's screens: the Status sheet (SCREENS) and the menus' [MODE]
// help (AREA_UI, CHOICE_MENU.md rule 10) include it, each into its own image.
// Details describe the equipped item or learned ability; browsing never changes the loadout.
// ffid (tools/item_help.py): FFT's own description, read in place from the archive. The
// pointer is cached in this image; a module swap only makes the next call bind it again.
static const u8 *id_bank(void)
{
    static const u8 *help;
    static u8 looked;
    if (!looked) {
        looked = 1;
        help = rt_file("ffid", RT_NULL);
        // FID3: the magic, the item count, the ability count, then one u16 offset each.
        if (help && (memcmp(help, "FID3", 4) || RD16(help, 2) != 256 || RD16(help, 3) != 512))
            help = RT_NULL;
    }
    return help;
}
static const char *id_text(u16 k)
{
    const u8 *help = id_bank();
    u16 at;
    if (!help) return "";
    at = RD16(help, 4 + k);
    return at ? (const char *)help + at : "";
}
static const char *item_help(u8 id) { return id_text(id); }
// The same bank's second table: the source's own text for all 512 abilities, which is what
// the Abil. page's Reaction, Support and Movement rows describe.
static const char *ability_help(u16 a) { return a < 512 ? id_text((u16)(256 + a)) : ""; }
// Its third table, an item's effects ("Cancel:Poison", KCK_08), and its fifth, a command set's.
static const char *item_effect(u8 id) { return id_text((u16)(768 + id)); }
// Its sixth, how a piece is held and the jobs that may wear it: the description's second page.
static const char *item_jobs(u8 id) { return id_text((u16)(1372 + id)); }
// That page's turn, 1 or 2 in st.status_info: [left] / [right], [F2] / [F4].
static void item_page(u8 id)
{ if (input_pressed(K_LEFT | K_RIGHT | K_F2 | K_F4) && id != 0xFF && *item_jobs(id)) st.status_info ^= 3; }
#ifdef FFT_CHAPTER
static const char *set_help(u8 set) { return set < 188 ? id_text((u16)(1184 + set)) : ""; }
#endif

#define ID_ADV(c) (UI_SHARED(ADV)[(u8)(c) - 32])
#define ID_TEXT(x, y, s, c, l) ui_text(x, y, s, c, l)
#if defined(FFT_CHAPTER) && defined(US_PAGES)   // where the sheet's icons are, the items' panel too
#include "item_icon.inc"
static void id_number(s16 x, s16 y, u16 n) { char s[6]; s[put_n(s, 0, n)] = 0; ui_text(x, y, s, C_BLACK, 159); }
#define ID_NUM(x, y, n) id_number(x, y, n)
#define ID_ICON(x, y, id) us_icon(x, y, status_icon(id))
#endif
#include "item_detail.inc"
#endif
