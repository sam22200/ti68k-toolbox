// Cold input for two overlays (SCREENS op13 on the TI; direct in builds without modules).
// The turn order's own keys (M_ORDER) are ORDER's, turn_order.inc's order_keys.
// M_QUIT, "Quit?": No unless Yes is picked; or a crystal's question (st.back M_PICK, crystal.inc):
// full HP and MP, or what it teaches, and no way out but an answer. M_AUTO: Auto-battle's
// controls and orders (AUTO_BATTLE.md); two of them then ask for their unit on the map.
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
// The next unit the order can name from the cursor's (step 1, or NUNIT-1 backwards): 0, nobody.
static u8 auto_pick(u8 step)
{
    const Unit *u=&st.unit[st.act];u8 i=unit_at_cell(CURSOR_CELL),n;
    i=i?(u8)(i-1):st.act;
    for(n=0;n<NUNIT;n++){
        const Unit *o;
        i+=step;if(i>=NUNIT)i-=NUNIT;
        o=&st.unit[i];
        if(!o->hp||i==st.act||o->x>=MAP_W||((o->team==TEAM_ENEMY)==(u->team==TEAM_ENEMY))!=(st.sub==(AUTO_PICK|4)))continue;
#ifdef FFT_CHAPTER
        if(!unit_on_field(o)||unit_petrified(o)||unit_hidden_enemy(u,o))continue;
#endif
        cursor_place(UNIT_CELL(o));return 1;
    }
    return 0;
}
static u8 modal_keys(void)
{
    if (st.mode == M_QUIT) {
        st.quit = choice_move(st.quit, 2, rt_keys & ~rt_prev);
#ifdef FFT_CHAPTER
        if (st.back == M_PICK) { if (input_pressed(K_A | K_ENTER)) crystal_answer(); return 0; }
#endif
        if (input_pressed(K_A | K_ENTER)) { if (st.quit) return 1; st.mode = st.back==M_CLOCK?M_CLOCK:M_BROWSE; }
        else if (input_pressed(K_ESC | K_B)) st.mode = st.back==M_CLOCK?M_CLOCK:M_BROWSE;
    } else {
        u8 pick=st.sub&AUTO_PICK;
        if (pick) { if (input_pressed(K_UP|K_LEFT)) auto_pick(NUNIT-1); else if (input_pressed(K_DOWN|K_RIGHT)) auto_pick(1); }
        else st.sub=choice_move(st.sub,AUTO_N,rt_keys&~rt_prev);
        if (input_pressed(K_A | K_ENTER)) {
            if (!pick && (u8)(st.sub-3)<2) { st.sub|=AUTO_PICK; if (!auto_pick(1)) st.sub^=AUTO_PICK; }
            else { auto_control(st.sub); if (!st.sub) to_menu(); }
        } else if (input_pressed(K_ESC | K_B)) {
            if (pick) { st.sub^=AUTO_PICK; cursor_place(UNIT_CELL(&st.unit[st.act])); } else to_menu();
        }
    }
    return 0;
}
