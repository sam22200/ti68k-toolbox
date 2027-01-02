// The source draws an enemy's name among those nobody of the battle bears
// (main_unit_store_character_names): the next one where a member has the one drawn.
static void names_apart(void)
{
    u8 i,j;
    for(i=0;i<NUNIT;i++){
        Unit *u=&st.unit[i];
        if(u->slot!=0xFF||UNIT_NAMED(u->gfx))continue;
        for(j=0;j<NUNIT;j++){
            const Unit *o=&st.unit[j];
            if(j!=i&&o->name==u->name&&o->female==u->female&&unit_monster(o)==unit_monster(u)&&!UNIT_NAMED(o->gfx)){
                u->name=u->name==254?0:(u8)(u->name+1);j=255;   // (and again from the first)
            }
        }
    }
}
