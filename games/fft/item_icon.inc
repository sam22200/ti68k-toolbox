#ifndef FFT_ITEM_ICON_INC
#define FFT_ITEM_ICON_INC
// An item's 8x8 icon, read in place from ffmg -- the management bank, which already carries
// the source's own icon sheet, so the battle ships nothing of its own for them.
static const u8 *item_bank(void)
{
    static const u8 *mg;
    static u8 looked;
    if (!looked) {
        looked = 1;
        mg = flow_ui ? flow_ui : rt_file("ffmg", RT_NULL);
        if (mg && memcmp(mg, "FMG5", 4)) mg = RT_NULL;
    }
    return mg;
}
// Section 1: the sixteen-byte item records.
static const u8 *item_record(u8 id)
{
    const u8 *mg = item_bank();
    return !mg || id == 0xFF ? RT_NULL : mg + RD16(mg, 3) + (u16)id * 16;
}
static const u8 *status_icon(u8 id)
{
    const u8 *r = item_record(id), *mg = item_bank();
    return r ? mg + RD16(mg, 6) + (u16)r[12] * 24 : RT_NULL;  // section 4: the icon sheet itself
}
#endif
