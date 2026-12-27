// Both images of the companion block (MOD_COMPANION, MOD_BODY) hold this strided
// cached-window compositor: whichever is installed draws the window (fft.c special).
// A fitted frame leaves scenery outside it intact, including partial words.
// No zone switch, allocation, extra plane, or second width/padding policy.
// The words a window covers against the right edge (make_window's WIN_LEFT): a fitted Menu or
// Act, or a Turn window fitted to its list, as the source widens its own (option_menu_init_at_list).
static void window_blit(u8 y)
{
    u8 i,r,n=(u8)((W->win_w+15)>>4);u16 pitch=RT_PBYTES/2,at=(u16)y*RT_PBYTES+20-2*n;
    const u8 *s0=(const u8 *)WIN_PLANE(0),*s1=(const u8 *)WIN_PLANE(1);
    u8 *d0=(u8 *)rt_light+at,*d1=(u8 *)rt_dark+at;
    for(i=0;i<n;i++,s0+=2,s1+=2,d0+=2,d1+=2) {
        const u8 *src0=s0,*src1=s1;
        u8 *dst0=d0,*dst1=d1;
        u16 mask=RD16(s0,0);
        for(r=0;r<3;r++) {
            WR16(dst0,0,(RD16(dst0,0)&~mask)|RD16(src0,0));
            WR16(dst1,0,(RD16(dst1,0)&~mask)|RD16(src1,0));
            src0+=RT_PBYTES;src1+=RT_PBYTES;dst0+=RT_PBYTES;dst1+=RT_PBYTES;
        }
        mask=RD16(s0,(W->win_h-1)*pitch);
        if(!mask)continue;
        if(mask==65535)for(;r<W->win_h;r++) {
            WR16(dst0,0,RD16(src0,0));WR16(dst1,0,RD16(src1,0));
            src0+=RT_PBYTES;src1+=RT_PBYTES;dst0+=RT_PBYTES;dst1+=RT_PBYTES;
        } else for(;r<W->win_h;r++) {
            WR16(dst0,0,(RD16(dst0,0)&~mask)|RD16(src0,0));
            WR16(dst1,0,(RD16(dst1,0)&~mask)|RD16(src1,0));
            src0+=RT_PBYTES;src1+=RT_PBYTES;dst0+=RT_PBYTES;dst1+=RT_PBYTES;
        }
    }
}
// The Act lists of a charging unit, once composed: the battle then draws the source's note
// 0x8001 (MOD_AREA_UI's strip, QA 2026-12-05 B3). Asked here because the blit runs every frame
// from the companion's spare bytes, so the resident only tests the answer. The menus' [MODE]
// help (CHOICE_MENU.md rule 10) is drawn in the same strip.
static u8 window_note(void)
{
#ifdef FFT_CHAPTER
    return W->help||(u8)(st.mode-M_ACTS)<2&&st.pending[st.act].state;   // or [MODE]'s help (help_key opens
                                        // it only over a menu: the turn menu, Act, a list, the Turn window)
#else
    return 0;
#endif
}
