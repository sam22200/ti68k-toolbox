#ifndef FFT_LOOT_BAR_INC
#define FFT_LOOT_BAR_INC
// The bar at the top of the battle's screen: who turns into a crystal or a chest, and what a
// unit finds (a chest, a crystal, Move-Find Item, a trap, a movement ability's gain).
#include "item_icon.inc"
static void loot_bar(const char *s,s16 x,u8 icon)   // icon: two rows taller, for its 8
{
    draw_rect(0,0,160,11+2*icon,C_BLACK);draw_rect(0,1,160,9+2*icon,C_WHITE);
    ui_text(x,3+icon,s,C_BLACK,158);
}
// While it dissolves (FFT's messages 0x183D and 0x183C): the name, after the diamond the map
// puts above an enemy's head.
static void loot_draw(u8 i)
{
    const Unit *u=&st.unit[i];char s[64];u8 n,k,foe=u->team==TEAM_ENEMY;
    n=put_s(s,0,unit_name(i));
    n=put_s(s,n,u->dc==DC_CHEST?" dropped a treasure chest":"'s spirit turned to crystal");s[n]=0;
    loot_bar(s,foe?11:3,0);
    if(foe)for(k=0;k<5;k++){u8 e=k<3?k:(u8)(4-k);draw_rect((s16)(5-e),(s16)(3+k),(u8)(1+2*e),1,C_BLACK);}
}
// M_PICK, for PICK_LAST frames (the user, 2027-01-01: the small "Found" window went too fast and
// had no icon): the item's own icon, who got it and its name.
static void found_draw(void)
{
    char s[64];u8 n=put_s(s,0,unit_name(st.act));const u8 *p=RT_NULL;
    if(W->trap_message){
        n=put_s(s,n,": ");
        n=put_s(s,n,W->trap_message==1?"Degenerator":W->trap_message==2?"Deathtrap":W->trap_message==3?"Sleeping gas":"Steel needle");
    }else if(st.pick==254&&(u16)(st.abil-493)<4U){
        n=put_s(s,n,st.abil==493?": HP+":st.abil==494?": MP+":st.abil==495?": EXP+":": JP+");n=put_n(s,n,st.dmg);
    }else if(st.pick==PICK_TAUGHT)n=put_s(s,n," learned new abilities");
    else if(st.pick==0xFF)n=put_s(s,n,": HP and MP full");
    else{n=put_s(s,n," found ");n=put_s(s,n,items[st.pick].name);p=status_icon(st.pick);}
    s[n]=0;
    loot_bar(s,p?13:3,p!=RT_NULL);
    if(p){RtSprite i;i.w=i.h=8;i.light=p;i.dark=p+8;i.mask=p+16;draw_sprite(2,2,&i);}
}
#endif
