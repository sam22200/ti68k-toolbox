// Cached menu compositor; RESULTS owns the native entry.
// Cached one part per frame: raised title/frame, then each line. Glove sways into the box.
#ifdef __m68k__
#include <alloc.h>
#include <vat.h>
#include <stdio.h>
// GCC4TI's strputchar is an external library callback, unsuitable for a PIC
// image. Keep the same ROM formatter with a local C callback, no relocation.
static void __ATTR_TIOS_CALLBACK__ heap_log_putchar(char c,void **out){*(*(char **)out)++=c;}
// GCC4TI's whole-program pass otherwise inlines this variadic function and
// leaves va_start pointing at make_window's frame instead of its arguments.
static void tilog(const char *fmt,...) __attribute__((noinline));
#define strputchar heap_log_putchar
#include "../../lib/tilog.h"
#undef strputchar
#endif
static u8 win_lines(u8 m)
{
    u8 n = 0;
    if (m == M_MENU) return MN_N;
    if (m == M_AUTO) return AUTO_N<SKILL_ROWS?AUTO_N:SKILL_ROWS;
    if (m == M_QUIT) return 3;
    if (m == M_ORDER) { while (n < ORDER_N && st.turns[n] != 0xFF) n++; return n; }
    if (m == M_ACTS) return (u8)(2 + ACTS_TWO(W->win_k[2]) + st.unit[W->win_k[2]].defend
#ifdef FFT_CHAPTER
        +cj_support(common,st.unit[W->win_k[2]].job,st.support[W->win_k[2]],480)
#endif
    );
    if (m == M_ACT || m == M_PICK) return 1;
    while (n < SKILL_ROWS && known_cmd(W->win_k[2], (u8)(n + (W->win_k[1] & 0x7F))) != NO_ABIL) n++; // M_SKILLS
    return n;
}


#include "order_rows.h"
#include "window_label.inc"
// Where a window's frame starts in its cache: it ends on a word, which window_blit puts
// against the screen's right edge (a fitted Menu, Act or Turn window; 64 pixels: 0).
#define WIN_LEFT() ((u8)(-W->win_w & 15))
static void make_window(void)
{

    u16 *l = WIN_PLANE(0), *d = WIN_PLANE(1);
    const Unit *u = &st.unit[W->win_k[2]];
    u8 r, i, k, m = W->win_k[0], c = C_BLACK, x0;
    char s[40];         // the longest label: a Turn row "NN " + a 14-letter ability + " [" + a 15-letter name + "]"
next_part:
    k=W->win_n++;
    if (!k) {
#ifdef __m68k__
        // RAM-only opt-in, consumed once. No allocation, ABI field or ordinary
        // per-frame heap scan; the production program is exactly what is measured.
        if(st.dbg&DBG_HEAP){st.dbg&=(u8)~DBG_HEAP;tilog("battle heap free %lu max %lu",HeapAvail(),HeapMax());}
#endif
        u8 h = win_lines(m) * 6 + (m == M_MENU || m == M_AUTO || m == M_ACTS || m == M_SKILLS || m == M_QUIT ? 15 : 11);
        const char *title = m == M_MENU ? "Menu" : m == M_ACTS || m == M_ACT ? "Act"
            : m == M_AUTO ? "Auto-battle" : m == M_SKILLS ? SKILL_NAME(CMD_SET(u)) : m == M_ORDER ? "Turn order" : m == M_PICK ? "Found" : st.back == M_PICK ? "Crystal" : "Quit?";
#ifdef FFT_CHAPTER
        if(m==M_PICK&&W->trap_message)title="Trap";
#endif
        u8 pixels=64;
#ifndef FFT_CHOICE_LEGACY_WIDTH
        if(m==M_MENU||m==M_ACTS) {
            u8 widest=0;
            for(r=0;r<win_lines(m);r++) {
                u8 width;W->win_n=(u8)(r+2);window_label(s);width=ui_width(s);if(width>widest)widest=width;
            }
            W->win_n=1;pixels=(u8)(widest+12);if(pixels>64)pixels=64;
        }
        if(m==M_AUTO){W->win_n=(u8)(AUTO_N+1-W->win_k[1]);window_label(s);W->win_n=1;pixels=(u8)(ui_width(s)+12);}   // its longest, the last
#endif
#ifdef FFT_CHAPTER
        // The Turn window is fitted to its whole list (turn_page), wider with a bracketed
        // action as the source's (option_menu_init_at_list: 0x84 -> 0xe8).
        if(m==M_ORDER)pixels=W->win_w;
#endif
        W->win_w = pixels; W->win_h = h; W->win_m = (u8)(win_lines(m) + 1); x0 = WIN_LEFT();
        // Keep the existing strided cache and incremental one-row-per-part schedule; cleared
        // whole (both planes share its rows), once per window.
        memset(l,0,WIN_ROWS*RT_PBYTES);
        {
            // limit ORDER_WIDE: the cache's planes share a row (WIN_PLANE), and a window ends
            // by x = 112, so nothing drawn past it can reach the other plane.
            ChoiceLayout menu={0,0,64,0,3,CHOICE_TAB,3,1,0,6,10,6,ORDER_WIDE,-16,7};
            void *sl=rt_light,*sd=rt_dark;menu.height=h;menu.x=x0;menu.width=pixels;
            rt_light=l;rt_dark=d;choice_frame(&menu,title);rt_light=sl;rt_dark=sd;
        }
        if (m == M_SKILLS || m == M_ORDER || m == M_AUTO) {
            // Cached with the page: triangles occupy its unused top/bottom margin. The
            // turn list has six rows and no bottom margin, so its lower mark sits in the
            // last row's right edge, which no name reaches.
            void *sl = rt_light, *sd = rt_dark;
            rt_light = l; rt_dark = d;
            for (i = 0; i < 2; i++) if (m == M_ORDER
                    ? (i ? (u8)((u8)W->win_k[1] + ORDER_N) < (u8)(W->win_k[1] >> 8) : (u8)W->win_k[1] != 0)
                    : m == M_AUTO ? (i ? W->win_k[1]+SKILL_ROWS<AUTO_N : W->win_k[1] != 0)
                    : (i ? known_cmd(W->win_k[2], (u8)((W->win_k[1] & 0x7F) + SKILL_ROWS)) != NO_ABIL : (W->win_k[1] & 0x7F) != 0)) {
                u8 y = i ? (u8)(h - (m == M_ORDER ? 4 : 5)) : 5;
                for (r = 0; r < 3; r++) {
                    u8 width = i ? 5 - 2 * r : 1 + 2 * r;
                    draw_rect(x0 + pixels - 7 - (width >> 1), y + r, width, 1, C_BLACK);
                }
            }
            rt_light = sl; rt_dark = sd;
        }
        goto part_done;
    }
    c = window_label(s);
    k--;
    {
        ChoiceLayout menu={0,0,64,0,3,CHOICE_TAB,3,1,0,6,10,6,ORDER_WIDE,-16,7};
        void *sl=rt_light,*sd=rt_dark;
        menu.x = x0 = WIN_LEFT();
        if(!(m==M_MENU||m==M_AUTO||m==M_ACTS||m==M_SKILLS||m==M_QUIT))menu.text_x=3;
        rt_light=l;rt_dark=d;
#ifdef FFT_CHAPTER
        // A Turn row ends at the frame's inner edge (a long action [name] was clipped only by
        // the screen, past the window); an enemy's (dark grey) before the right column, where
        // its diamond goes.
        if(m==M_ORDER)menu.limit=(u8)(x0+W->win_w-(c!=C_BLACK?14:10));
#endif
        choice_row(&menu,k,s,c);rt_light=sl;rt_dark=sd;
    }
    if (m == M_ORDER && st.unit[st.turns[k] & 0x7F].team == TEAM_ENEMY) {
        // The source colours an enemy's row red; four greys cannot, so the dark-grey
        // name also carries the diamond the map already puts above an enemy's head.
        void *sl = rt_light, *sd = rt_dark;
        rt_light = l; rt_dark = d;
        for (i = 0; i < 5; i++) {
            u8 edge = i < 3 ? i : (u8)(4 - i);
            draw_rect((s16)(x0 + W->win_w - 11 - edge), (s16)(11 + 6 * k + i), (u8)(1 + 2 * edge), 1, C_BLACK);
        }
        rt_light = sl; rt_dark = sd;
    }

part_done:
    // The high sub bit identifies Math's staged skill menu; complete it now.
    if(m==M_SKILLS&&(st.sub&128)&&W->win_n<W->win_m){W->left-=HUD_K;goto next_part;}

}

