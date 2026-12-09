// Cold input for two overlays (SCREENS op13 on the TI; direct in builds without modules).
// The turn order's own keys (M_ORDER) are ORDER's, turn_order.inc's order_keys.
// M_QUIT, "Quit?": No unless Yes is picked. M_AUTO: Manual / This unit / All allies.
// Returns 1 when "Quit?" is answered Yes (the resident leaves the battle).
static u8 modal_keys(void)
{
    if (st.mode == M_QUIT) {
        if (input_pressed(K_UP | K_DOWN)) st.quit ^= 1;
        if (input_pressed(K_A | K_ENTER)) { if (!st.quit) return 1; st.mode = st.back==M_CLOCK?M_CLOCK:M_BROWSE; }
        else if (input_pressed(K_ESC | K_B)) st.mode = st.back==M_CLOCK?M_CLOCK:M_BROWSE;
    } else {
        if (input_pressed(K_UP)) st.sub=st.sub ? st.sub-1:2;
        if (input_pressed(K_DOWN)) st.sub=st.sub<2 ? st.sub+1:0;
        if (input_pressed(K_A | K_ENTER)) {
            auto_control(st.sub);
            if (!st.sub) to_menu();
        } else if (input_pressed(K_ESC | K_B)) to_menu();
    }
    return 0;
}
