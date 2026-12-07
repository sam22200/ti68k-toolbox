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
#ifdef FFT_CHAPTER
static const char *set_help(u8 set) { return set < 188 ? id_text((u16)(1184 + set)) : ""; }
#endif

#define ID_ADV(c) (UI_SHARED(ADV)[(u8)(c) - 32])
#define ID_TEXT(x, y, s, c, l) ui_text(x, y, s, c, l)
#include "item_detail.inc"
#endif
