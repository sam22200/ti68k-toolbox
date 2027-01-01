// Cold input for two overlays (SCREENS op13 on the TI; direct in builds without modules).
// The turn order's own keys (M_ORDER) are ORDER's, turn_order.inc's order_keys.
// M_QUIT, "Quit?": No unless Yes is picked; or a crystal's question (st.back M_PICK, crystal.inc):
// full HP and MP, or what it teaches, and no way out but an answer. M_AUTO: Manual / This unit / All allies.
// Returns 1 when "Quit?" is answered Yes (the resident leaves the battle).
#ifdef FFT_CHAPTER
static void crystal_answer(void)
{
    Unit *u=&st.unit[st.act];
    u8 n,k,c,own=(u8)(u->job-0x4A),two=CAREER_N;
    if(!st.quit){u->hp=u->max_hp;u->mp=u->max_mp;st.pick=0xFF;}
    else {
        if(own>=CAREER_N)own=0;
        while(--two&&job_sets[0x4A+two]!=u->set2);       // 0: the Squire's, Ramza's own Guts too
        for(n=battle_save.offered;n;n--) {
            const u8 *p=battle_save.crystal[battle_save.ncrystal++];
            c=p[1];
            for(k=0;k<SET_N;k++)if(p[2+(k>>3)]&(0x80>>(k&7))) {
                if(c==own)u->learned|=(LearnBits)(1U<<k);
                if(u->set2&&c==two)u->learned2|=(LearnBits)(1U<<k);
            }
        }
        st.pick=PICK_TAUGHT;
    }
    battle_save.offered=0;st.back=M_BROWSE;st.mode=M_PICK;st.pick_t=0;
}
#endif
static u8 modal_keys(void)
{
    if (st.mode == M_QUIT) {
        if (input_pressed(K_UP | K_DOWN)) st.quit ^= 1;
#ifdef FFT_CHAPTER
        if (st.back == M_PICK) { if (input_pressed(K_A | K_ENTER)) crystal_answer(); return 0; }
#endif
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
