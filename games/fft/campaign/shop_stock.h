#ifndef FFT_SHOP_STOCK_H
#define FFT_SHOP_STOCK_H
// ffsh (FSH3, tools/shop_assets.py): where its parts start, and the source's stock level,
// shared by the world map's shop and management's propositions so both read one rule.
// Layout: "FSH3", 255, towns, price[256] u16, tier[256], kind[256], the source's own
// availability masks [256] u16 (WORLD.BIN g_world_shop_item_availability), town[43],
// tierflag[16], place[43], office rows, jobs[2], encounters, rolls.
#define FSH_PRICE 6U
#define FSH_TIER (FSH_PRICE + 512U)
#define FSH_KIND (FSH_TIER + 256U)
#define FSH_AVAIL (FSH_KIND + 256U)
#define FSH_TOWN (FSH_AVAIL + 512U)
#define FSH_TIERFLAG (FSH_TOWN + 43U)
#define FSH_PLACE (FSH_TIERFLAG + 16U)
#define FSH_OFFICE (FSH_PLACE + 43U)
#define FSH_ROLL 1938U               // a road's random battle: place, road, chance %, since, u16 door;
                                     // since: 0, or the stock level from which one in three is door + 10
#define FSH_ROLLS 10U
#define FSH_BYTES (FSH_ROLL + 6U * FSH_ROLLS)
// Story variable 0x6f: the highest stock tier whose story flag (+1) is set; 0 a flag opens
// from the start, 255 never in this build. world_shop_build_item_list sells an item only
// when its tier is no higher than this.
static unsigned char shop_stock_level(const unsigned char *tierflag, const unsigned char *flags)
{
    unsigned char i, f, level = 0;
    for (i = 1; i < 16; i++) {
        f = tierflag[i];
        if (f != 255 && (!f || (flags[(f - 1) >> 3] >> ((f - 1) & 7) & 1))) level = i;
    }
    return level;
}
#endif
