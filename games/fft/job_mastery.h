#ifndef FFT_JOB_MASTERY_H
#define FFT_JOB_MASTERY_H
// A unit's job mastery, read from its saved career record (SaveUnit): the rules management's
// Learn tab (campaign/manage.c) and the battle's read-only job mastery (MOD_MASTERY, the
// source's JOBSTTS) share. The includer gives JM_JOB(c), career record c of ffmg's job table
// (JM_RAMZA_JOB: Ramza's own Squire), and `common` (cj_*). Pure reads: nothing here writes.
// Drawing is job_mastery.inc's.
enum { JM_CAREERS = 20, JM_RAMZA_JOB = 20, JM_NONE = 22 };
#define JM_SET 3                        // job record fields: the command set,
#define JM_REQ 20                       // the job levels it needs (a nibble per career),
#define JM_ONLY 30                      // the one sex it is for (1 male, 2 female; 0 both)
static u16 jm_b16(const u8 *p) { return (u16)((u16)p[0] << 8 | p[1]); }
// The career a job id stands for: a special job's is the Squire's.
static u8 jm_career(const SaveUnit *u) { u8 c = (u8)(u->job - 0x4A); return c < JM_CAREERS ? c : 0; }
// A career's job record: for the first one, the base job of who has his own (world_job_get_base):
// Ramza, then the guests Delita and Algus, known by their sprite whatever job they hold.
static u8 jm_record(const SaveUnit *u, u8 c)
{
    return c ? c : u->type == 2 ? JM_RAMZA_JOB : u->gfx == UG_DELITA ? JM_RAMZA_JOB + 1
         : u->gfx == UG_ALGUS ? JM_RAMZA_JOB + 2 : 0;
}
static u16 jm_jp(const SaveUnit *u, u8 c) { return jm_b16(u->jp[c]); }
static u16 jm_tjp(const SaveUnit *u, u8 c) { return jm_b16(u->tjp[c]); }
static const u16 jm_need[7] = { 200, 350, 550, 800, 1150, 1550, 2100 };
// FFT's job level: level 2 at 200 JP earned .. 8 at 2100.
static u8 jm_level(const SaveUnit *u, u8 c)
{
    u8 k = 0;
    while (k < 7 && jm_tjp(u, c) >= jm_need[k]) k++;
    return (u8)(k + 1);
}
// What the next level still needs; at level 8, the JP the job can spend.
static u16 jm_next(const SaveUnit *u, u8 c)
{
    u8 lv = jm_level(u, c);
    return lv < 8 ? (u16)(jm_need[lv - 1] - jm_tjp(u, c)) : jm_jp(u, c);
}
// FFT's bits: 0x800000 >> the k-th entry of the job's list.
static u8 jm_learned(const SaveUnit *u, u8 c, u8 k) { return (u->learned[c][k >> 3] >> (7 - (k & 7))) & 1; }
// FFT's four ability kinds, by id: action, reaction, support, movement.
static u8 jm_kind(u16 a) { return a >= 0x1E6 ? 3 : a >= 0x1C6 ? 2 : a >= 0x1A6 ? 1 : 0; }
static u16 jm_ability(const u8 *j, u8 k) { return cj_set_ability(common, j[JM_SET], k); }
static u16 jm_cost(u16 id)
{
    const u8 *p = cj_primary(common, id);
    return p ? cj_word(p) : 0;
}
// The job levels career c needs, met; 0: locked (and *what: the first career short of it).
static u8 jm_unlocked(const SaveUnit *u, u8 c, u8 *what)
{
    const u8 *j = JM_JOB(c);
    u8 r, only = j[JM_ONLY];
    if (u->type == 3) { if (what) *what = 255; return 0; }
    if (only && only != (u->type == 1 ? 2 : 1)) { if (what) *what = 0xFF; return 0; }
    for (r = 0; r < JM_CAREERS; r++) {
        u8 need = (u8)(j[JM_REQ + (r >> 1)] >> (r & 1 ? 0 : 4) & 15);
        if (need && jm_level(u, r) < need) { if (what) *what = r; return 0; }
    }
    return 1;
}
// Source world_job_build_unit_list(mode2): reveal jobs unlocked by any party member (the n
// records of `party`), hide those this unit's sex cannot take and the undiscovered ones.
static u8 jm_visible(const SaveUnit *u, u8 c, const SaveUnit *party, u8 n)
{
    u8 i, only = JM_JOB(c)[JM_ONLY];
    if (u->type == 3) return 0;
    if (only && only != (u->type == 1 ? 2 : 1)) return 0;
    if (c == jm_career(u) || jm_unlocked(u, c, RT_NULL)) return 1;
    for (i = 0; i < n; i++) if (jm_unlocked(&party[i], c, RT_NULL)) return 1;
    return 0;
}
// The job table's row-th career (JM_CAREERS: none), and how many rows it has.
static u8 jm_job_entry(const SaveUnit *u, u8 row, const SaveUnit *party, u8 n)
{
    u8 c;
    for (c = 0; c < JM_CAREERS; c++) if (jm_visible(u, c, party, n) && !row--) return c;
    return JM_CAREERS;
}
// Every ability of the career's list learned.
static u8 jm_mastered(const SaveUnit *u, u8 c)
{
    const u8 *j = JM_JOB(jm_record(u, c));
    u8 k;
    for (k = 0; k < JM_NONE; k++) if (jm_ability(j, k) && !jm_learned(u, c, k)) return 0;
    return 1;
}
// The row-th entry of job record j's list of kind `cat` (JM_NONE: none).
static u8 jm_entry(const u8 *j, u8 cat, u8 row)
{
    u8 k;
    for (k = 0; k < JM_NONE; k++) if (jm_ability(j, k) && jm_kind(jm_ability(j, k)) == cat && !row--) return k;
    return JM_NONE;
}
#endif
