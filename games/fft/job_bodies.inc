// A saved generic's body: his job's (tools/units.py JOBS), once the party and the guests are
// loaded (save.inc saved_unit_load leaves him 255, as a monster). Here, in the battle's cold load:
// in PARTY its table would grow every battle's module zone.
static void job_bodies(void)
{
    static const u8 body[CAREER_N][2]=UNIT_JOB_BODIES;
    u8 i,c;
    for(i=0;i<NUNIT;i++){
        Unit *u=&st.unit[i];
        if(u->gfx==255&&(c=(u8)(u->job-0x4A))<CAREER_N)u->gfx=body[c][u->female];
    }
}
