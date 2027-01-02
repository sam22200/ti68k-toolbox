// Shared deployment state: local edits until explicit confirmation, real world
// coordinates from the observed oriented squad bitmap, and no reserve losses.
typedef struct {u8 row,col,unit,n,confirm,note,done,squad;u8 placed[25],other[25];} Deployment;   // placed, n: the squad on screen's
static Deployment dp;
static const u8 *flowbank;
static const u8 *deploy_stage;              // the battle placed for (flow.h Q_STAGED)
static const u8 *deploy_rules(void){return QS_DEPLOY(flowbank,deploy_stage)+(dp.squad?QD_BYTES:0);}
static u8 deploy_two(void){return QS_DEPLOY(flowbank,deploy_stage)[3]&QD_TWO;}   // a second squad, elsewhere on the map
static const u8 *deploy_cell(u8 n){return deploy_rules()+4+3*n;}
static void deploy_move(s16 dr,s16 dc)
{
    s16 row=dp.row+dr,col=dp.col+dc;
    while((u16)row<5&&(u16)col<5) {
        if(deploy_cell((u8)(row*5+col))[0]){dp.row=(u8)row;dp.col=(u8)col;return;}
        row+=dr;col+=dc;
    }
}
static u8 deploy_where(u8 unit)
{
    u8 i;for(i=0;i<25;i++)if(dp.placed[i]==unit)return i;
    return 255;
}
static u8 deploy_ready(void)
{
    u8 i,ramza=0;
    if(!dp.n||dp.n>deploy_rules()[2])return 0;
    for(i=0;i<50;i++){
        u8 slot=i<25?dp.placed[i]:dp.other[i-25];if(slot==255)continue;
        if(slot>=save.n||save_egg(&save,slot)||prop_away(&save.missions.dispatches,slot))return 0;
        if(save.unit[slot].type==2)ramza=1;
    }
    return ramza;
}
static u8 deploy_other(u8 unit)
{
    u8 i;for(i=0;i<25;i++)if(dp.other[i]==unit)return 1;
    return 0;
}
// The other squad's grid (attack_deploy_run_screen: START goes on to the next squad, CROSS back to the one before).
static void deploy_swap(void)
{
    u8 i,first=255;
    dp.squad^=1;dp.n=0;
    for(i=0;i<25;i++) {
        u8 was=dp.placed[i];
        dp.placed[i]=dp.other[i];dp.other[i]=was;
        if(dp.placed[i]!=255){if(!dp.n++)first=i;}
    }
    for(i=0;first==255&&i<25;i++)if(deploy_cell(i)[0])first=i;
    dp.row=first/5;dp.col=first%5;
    if(dp.placed[first]!=255)dp.unit=dp.placed[first];
    else for(i=0;i<save.n&&(deploy_other(dp.unit)||save_egg(&save,dp.unit));i++)dp.unit=dp.unit+1<save.n?dp.unit+1:0;
}
static void deploy_init(void)
{
    const u8 *boot=qpart(flowbank,Q_ROSTER);u8 i;
    memset(&dp,0,sizeof dp);memset(dp.placed,255,sizeof dp.placed);memset(dp.other,255,sizeof dp.other);
    if(!save.n) {
        if(!save_world_valid(&save))save_init(&save);
        save.n=boot[0];memcpy(save.money,boot+1,4);memcpy(save.inv,boot+5,256);
        memcpy(save.unit,boot+261,(u16)save.n*sizeof(SaveUnit));
        memcpy(save.magic,SAVE_MAGIC,4);
        {   // a new campaign: its own recruits, its own world (a seeded check keeps the source's: ti3ds_ram.py SEED)
            u16 seed=rt_file("fftseed",RT_NULL)?0:luck_clock();
            first_party_roll(&save,boot+262+(u16)save.n*sizeof(SaveUnit),seed);
        }
        save_generic_legacy(&save);
    }
    dp.row=2;dp.col=2;
    // Restore only a placement for this encounter; never commit a default party.
    if(qword(save.deploy_battle)==qword(deploy_rules())) {
        u8 k,two;
        for(two=deploy_two()?2:1;two;two--) {
            for(k=0;k<save.deploy_n&&k<5;k++)for(i=0;i<25;i++) {
                const u8 *c=deploy_cell(i),*p=save.deploy[k];
                if(c[0]&&c[1]==p[1]&&c[2]==p[2]&&p[0]<save.n&&!save_egg(&save,p[0])&&!prop_away(&save.missions.dispatches,p[0])&&dp.placed[i]==255&&deploy_where(p[0])==255) {
                    dp.placed[i]=p[0];dp.n++;break;
                }
            }
            if(deploy_two())deploy_swap();
        }
    }
    if(!dp.n) {
        u8 cell=deploy_rules()[79];
        for(i=0;i<save.n;i++)if(save.unit[i].type==2&&!deploy_other(i)&&cell<25&&deploy_cell(cell)[0]) {
            dp.placed[cell]=i;dp.n=1;dp.unit=i;dp.row=cell/5;dp.col=cell%5;break;
        }
    }
    if(!deploy_cell((u8)(dp.row*5+dp.col))[0])for(i=0;i<25;i++)if(deploy_cell(i)[0]) {
        dp.row=i/5;dp.col=i%5;break;
    }
}
static u8 deploy_place(void)
{
    u8 cell=(u8)(dp.row*5+dp.col),old=deploy_where(dp.unit);
    if(save_egg(&save,dp.unit)){dp.note=6;return 0;}   // an egg is not a fighter
    if(deploy_other(dp.unit)){dp.note=9;return 0;}
    if(prop_away(&save.missions.dispatches,dp.unit)){dp.note=7;return 0;}
    if(!deploy_cell(cell)[0]){dp.note=1;return 0;}
    if(dp.placed[cell]!=255&&dp.placed[cell]!=dp.unit){dp.note=2;return 0;}
    if(old==255&&dp.n==deploy_rules()[2]){dp.note=3;return 0;}
    if(old!=255)dp.placed[old]=255;else dp.n++;
    dp.placed[cell]=dp.unit;return 1;
}
static u8 deploy_commit(void)
{
    u8 i,n=0,k;
    if(!deploy_ready()){dp.note=4;return 0;}
    for(k=deploy_two()?2:1;k;k--) {                 // (two swaps: back on the squad it came from)
        for(i=0;i<25&&n<5;i++)if(dp.placed[i]!=255) {
            const u8 *c=deploy_cell(i);u8 *p=save.deploy[n++];
            p[0]=dp.placed[i];p[1]=c[1];p[2]=c[2];p[3]=deploy_rules()[3]&3;
        }
        if(deploy_two())deploy_swap();
    }
    save.deploy_n=n;memcpy(save.deploy_battle,deploy_rules(),2);
    if(qword(deploy_rules())==200)save.flow=2;       // Gariland: the first chain's steps count on it
    if(!rt_save(SAVE_NAME,&save,sizeof save)){dp.note=5;return 0;}
    dp.done=1;return 1;
}
