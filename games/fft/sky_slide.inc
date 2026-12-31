#ifndef FFT_SKY_SLIDE_INC
#define FFT_SKY_SLIDE_INC
// Rows of sky past what copy_view can take (99 above the scene): the drawn plane slid down, white above.
// The battle's last picture (campaign/brave_faith_ui.inc) and its opening (mapbeats.inc map_fall).
static void sky_slide(u8 *p, s16 rows)
{
    u16 n = (u16)((rows < RT_H ? rows : RT_H) * RT_PBYTES);
    memmove(p + n, p, RT_H * RT_PBYTES - n); memset(p, 0, n);
}
#endif
