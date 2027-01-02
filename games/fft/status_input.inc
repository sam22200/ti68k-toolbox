// Status input shared by the PC engine and the calculator screens overlay.
// The sheet's pages: five equipment slots, and the four ability slots a unit carries under
// its job's own primary set, which no menu can change.
#ifdef FFT_CHAPTER
static u8 status_ability_count(void) { return 4; }
static void item_page(u8 id);            // a piece's second page (item_help.inc)
#else
static u8 status_ability_count(void)
{
    u8 n = 0;
    n=(u8)known(st.sel,255);
    n += st.unit[st.sel].defend;
    if (n > US_SET_ROWS) n = US_SET_ROWS;   // a sixth row's glove stands off the screen
    return n ? n : 1;
}

static AbId status_ability(void)
{
    AbId ab = known(st.sel, st.status_row);
    return ab == NO_ABIL && st.unit[st.sel].defend ? ABIL_DEFEND : ab;
}
#endif

// The tabs, as the management sheet has them: Eqp., Abil., Status, and Jobs for a unit that
// shows its jobs (its page, 3, and a job's abilities, 4, are mastery.inc's). Left and right ([F2], [F4]) change
// tab, up and down walk the page's rows, ENTER opens the detail of whatever is under the
// glove. st.status_col stays as the detail panel's own question -- an item or an ability.
#if defined(FFT_CHAPTER) && MOD_CORE
static u8 mastery_keys(void);           // in one piece, the job mastery's (mastery.inc)
#endif
static void status_keys(void)
{
    u8 count, last = 2;
#ifdef FFT_CHAPTER
    if (unit_shows_jobs(&st.unit[st.sel])) last = 3;
#if MOD_CORE
    if (st.page > 2 && mastery_keys()) return;
#endif
#endif
    if (st.status_info) {
        if (input_pressed(K_A | K_ENTER | K_ESC | K_B)) st.status_info = 0;
#ifdef FFT_CHAPTER
        else if (!st.page) item_page(st.unit[st.sel].eq[status_slot_order[st.status_row]]);
#endif
        return;
    }
    if (input_pressed(K_LEFT | K_F2)) { st.page = (u8)(st.page ? st.page - 1 : last); st.status_row = 0; }
    if (input_pressed(K_RIGHT | K_F4)) { st.page = (u8)(st.page + 1 > last ? 0 : st.page + 1); st.status_row = 0; }
    st.status_col = (u8)(st.page == 1);
    count = st.page == 0 ? 5 : st.page == 1 ? status_ability_count() : 0;
    if (count) {
        if (st.status_row >= count) st.status_row = (u8)(count - 1);
        if (input_pressed(K_UP)) st.status_row = st.status_row ? (u8)(st.status_row - 1) : (u8)(count - 1);
        if (input_pressed(K_DOWN)) st.status_row = (u8)(st.status_row + 1 < count ? st.status_row + 1 : 0);
        if (input_pressed(K_A | K_ENTER)) st.status_info = 1;
    } else if (input_pressed(K_A | K_ENTER)) st.mode = st.back;
    if (input_pressed(K_ESC | K_B)) st.mode = st.back;
#ifdef FFT_CHAPTER
    if(st.mode!=M_STATUS){W->ai_k=0;if(W->edge_phase){W->edge_phase=0;W->ej=255;}W->pan_ok[0]=W->pan_ok[1]=0;W->pan_k[0][0]=W->pan_k[1][0]=0;}
#endif
}
