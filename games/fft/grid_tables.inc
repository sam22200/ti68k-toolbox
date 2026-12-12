// Cold coordinate-cache setup, identical on either side of the image boundary.
static void grid_tables(void)
{
    u8 z;u16 offset=0;
#ifndef FFT_TABLES_ARCHIVED                 // no archive tail (PC builds): TILE_AT reads Work
    u8 x,*col=W->col,*row=W->row;
    for(x=0;x<MAP_W;x++,col+=28)memset(col,x,28);
#endif
    W->edge_phase=0;
    for(z=0;z<MAP_H;z++) {              // TILE_AT reads rows through grid_row
        W->grid_row[z]=(u8)offset;
#ifndef FFT_TABLES_ARCHIVED
        memset(row,(u8)offset,28);row+=28;
#endif
        offset+=MAP_W;
    }
}
