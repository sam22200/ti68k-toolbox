// The terrain graph's buffer for count nodes (1: W points into it). The resident's for the
// one-piece builds and the tests' graph injection; MOD_SCENARIO's chapter load includes it too,
// with navbuf and nav_capacity reached through its table (scenario_load.inc).
static u8 nav_reserve(u16 count,u8 upper)
{
    // Bit1 selects the live builder's proven8/16-link maximum. Diagnostic
    // graph injection retains its wider16/32-link reserve with flags0/1.
    u8 shift=(upper&1)?6:5;if(upper&2)shift--;u16 bytes=(u16)((count<<shift)+(count<<2));
    if(bytes<NAV_FLOOR)bytes=NAV_FLOOR;     // the effect pool's block 1, above
    if(bytes>nav_capacity) {
        u8 *next=malloc(bytes);
        if(!next)return 0;
        if(navbuf)free(navbuf);
        navbuf=next;nav_capacity=bytes;
    }
    W->eg=navbuf;W->via=(u8 (*)[4])(navbuf+(count<<shift));W->edge_shift=shift;
    return 1;
}
