#ifndef FFT_CAMERA_CLAMP_H
#define FFT_CAMERA_CLAMP_H
#define CAM_MX 24                       // the margins (pixels) a unit's feet keep from the edges
#define CAM_MT 39                       // body, smaller round pointer and six pixels of headroom
#define CAM_HEAD 50                     // ...and the feet on the highest tile of a view's cut rows (Dorter)
#define CAM_MB 12                       // bottom margin while following the unit
static void cam_clamp(s16 *x, s16 *y)
{
    if (*x < 0) *x = 0;
    if (*x > SC_W - RT_W) *x = SC_W - RT_W;
    {   // virtual blank rows preserve actor/number headroom, above the rows a view's window cuts too
#ifdef FFT_BAND_LZSA1
        s16 top = RD16(views[st.rot], 2) ? -CAM_MT - CAM_HEAD : -CAM_MT;
#else
        s16 top = -CAM_MT;
#endif
        if (*y < top) *y = top;
    }
    if (*y > SC_H - RT_H) *y = SC_H - RT_H;
}

#endif
