// Compact campaign-flow data shared by deployment, scenes and battle modules.
#ifndef FFT_LEGACY_SERIF
#define FFT_SHARED_SERIF
#endif
enum { Q_ROSTER,Q_DEPLOY,Q_REWARDS,Q_TITLES,Q_PRICES,Q_GARILAND,Q_STAGED,Q_FONT,Q_FACES };   // Q_FACES: the chapter's end, two faces of 32 x 48 (chapter_end.inc)
static u16 qword(const u8 *p){return (u16)((u16)p[0]<<8|p[1]);}
static u32 qlong(const u8 *p){return (u32)qword(p)<<16|qword(p+2);}
static void qput(u8 *p,u32 v){p[0]=(u8)(v>>24);p[1]=(u8)(v>>16);p[2]=(u8)(v>>8);p[3]=(u8)v;}
static const u8 *qpart(const u8 *bank,u8 n){return bank+qword(bank+4+2*n);}
// The staged battles (descriptor PARTY bit 4: the player places the party, beats before and after):
// Q_STAGED is a u16 count, then per battle its door, its world location (FFT id + 1), the story
// flag + 1 it sets, and the bank offsets of its deployment (Q_DEPLOY's layout), its beats and
// its deployment's title.
#define QS_BYTES 10
// A deployment: door, limit, facing, 25 tiles (legal, x, z), Ramza's; its facing's QD_TWO: a second squad's follows.
#define QD_BYTES 80
#define QD_TWO 0x80
#define QS_DOOR(e) qword(e)
#define QS_DEPLOY(bank,e) ((bank)+qword((e)+4))
#define QS_BEATS(bank,e) ((bank)+qword((e)+6))
#define QS_TITLE(bank,e) ((const char *)(bank)+qword((e)+8))
static const u8 *qstaged(const u8 *bank,u16 door,u8 location,u8 won)   // by door, or (0) by place and flag
{
    const u8 *e=qpart(bank,Q_STAGED);u8 n=e[1];
    for(e+=2;n;n--,e+=QS_BYTES)if(door?QS_DOOR(e)==door:e[2]==location&&e[3]==won)return e;
    return (const u8 *)0;
}
static u8 qvalid(const u8 *bank){return bank&&bank[0]=='F'&&bank[1]=='Q'&&bank[2]=='F'&&bank[3]==
#ifdef FFT_SHARED_SERIF
    '2';
#else
    '1';
#endif
}
