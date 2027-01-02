// The management menus' rules (manage.c) on a party saved by a Gariland victory
// (x/check/ffsave_won.sav, campaign check.py), headless.
#include "manage.c"
#include "../../../runtime/platform-sw/rt_sw.h"
#include <assert.h>
#include "fixture_save.h"
#include <unistd.h>
static u8 find(u16 *list, u8 n, u16 v) { u8 i; for (i = 0; i < n; i++) if (list[i] == v) return i; return 0xFF; }
int main(void)
{
    SaveUnit *r, *c;
    Stats s;
    u8 what, i, before;
    if (access("ffmg.bin", R_OK)) assert(!chdir("data"));
    remove("ffsave.sav");
    {   // the fixture save as this program's own
        FILE *f = fopen("../x/check/ffsave_won.sav", "rb"); assert(f);
        assert(read_save_fixture(f,&save)); fclose(f);
        assert(rt_save(SAVE_NAME, &save, sizeof save));
    }
    sw_init(0); assert(sw_step(0));
    assert(bank && save.n == 5);
    r = unit(0); c = unit(3);
    assert(r->type == 2 && career(r) == 0 && c->job == 0x4B && career(c) == 1);
    // levels and unlocks: Ramza 242 JP earned as a Squire: level 2, Knight and Archer open
    assert(job_level(r, 0) == 2 && unlocked(r, 2, RT_NULL) && unlocked(r, 3, RT_NULL));
    assert(!unlocked(r, 4, &what) && what == 2);           // Monk: Knight first
    assert(!unlocked(r, 18, &what) && what == 0xFF);       // Dancer: women only
    assert(!unlocked(c, 2, &what) && what == 0);           // the Chemist's Squire: 169 JP, level 1
    assert(!job_visible(r,4));                         // no one has discovered Monk
    { u16 old=tjp(c,2),sq=tjp(c,0);set16(c->tjp[2],200);set16(c->tjp[0],200);
      assert(job_visible(r,4)&&!unlocked(r,4,RT_NULL));  // known by another unit only
      { u8 k=0,j; while((j=jobtable_entry(r,k))<CAREERS){assert(unlocked(r,j,RT_NULL));k++;}   // ...on the wheel, not in Learn
        assert(k==4); }                                // Squire, Chemist, Knight, Archer
      set16(c->tjp[2],old);set16(c->tjp[0],sq); }
    // the battle's statistics, from the same records
    s = stats(r); assert(s.move == 5 && s.jump == 3 && s.hp == 51);   // this native party's generated HP
    {
        SaveUnit original = *r;
        // Original Gariland oracle (oracle.h): raw HP 0x07E86D, same job/equipment,
        // 52 HP. The native seed drew 0x07C272 (51); neither loses HP in the save.
        original.raw[0][0] = 7; original.raw[0][1] = 0xE8; original.raw[0][2] = 0x6D;
        assert(stats(&original).hp == 52);
    }
    {
        SaveUnit chemist = *c;
        // An action above 255, beyond the old battle's six-entry lists: learn the
        // Chemist's slot 13 (Phoenix Down), paying its shared FFT cost of 90 JP.
        memset(chemist.learned[1], 0, sizeof chemist.learned[1]);
        set16(chemist.jp[1], 300);
        assert(job_ability(job_rec(1), 13) == 0x17D);
        assert(learn(&chemist, 1, 13) && learned(&chemist, 1, 13) && jp(&chemist, 1) == 210);
        assert(!learn(&chemist, 1, 13));                  // already learned: no second charge
    }
    // a job change keeps what the job can equip, takes off the rest into the inventory
    before = save.inv[r->eq[EQ_WEAPON]];
    change_job(r, 3);                                     // Archer: no sword
    assert(r->job == 0x4D && r->eq[EQ_WEAPON] == 0 && save.inv[0x13] == before + 1 && r->gfx == UG_RAMZA);
    change_job(c, 3); assert(c->gfx == 0xFF && picture(c, 3) == 6);   // a recruit: the Archer's
    assert(!can_equip(r, EQ_WEAPON, 0x13));
    change_job(r, 0); assert(r->job == 0x01 && r->gfx == UG_RAMZA);
    equip(r, EQ_WEAPON, 0x13); assert(r->eq[EQ_WEAPON] == 0x13 && save.inv[0x13] == before);
    // learning: Ramza's JP pay for the job's next ability
    {
        u16 left = jp(r, 0); u8 k, done = 0;
        for (k = 0; k < 22 && !done; k++) {
            const u8 *j = job_rec(record(r, 0));
            if (job_ability(j, k) && !learned(r, 0, k) && ability_cost(job_ability(j, k)) <= left) {
                assert(learn(r, 0, k) && learned(r, 0, k) && jp(r, 0) == left - ability_cost(job_ability(j, k))); done = 1;
            }
        }
        assert(done);
    }
    // the slots: the Chemist knows Squire actions (a secondary), Equip Change (a support)
    choices(c, 0); assert(find(mg.pick, mg.pick_n, 0x05) != 0xFF);
    choices(c, 2); assert(find(mg.pick, mg.pick_n, 0x1E0) != 0xFF);
    choices(c, 1); assert(mg.pick_n == 1);                 // no reaction learned
    // the Secondary lists every job the unit has unlocked, nothing learned needed
    // (world_ability_list_secondary_skillsets): Ramza's Item, Battle Skill and Charge
    memset(r->learned[2], 0, sizeof r->learned[2]); memset(r->learned[3], 0, sizeof r->learned[3]);
    choices(r, 0);
    for (i = 1; i < 4; i++) assert(find(mg.pick, mg.pick_n, job_rec(i)[J_SET]) != 0xFF);
    assert(find(mg.pick, mg.pick_n, job_rec(record(r, 0))[J_SET]) == 0xFF);   // not his own
    assert(find(mg.pick, mg.pick_n, job_rec(4)[J_SET]) == 0xFF);              // Monk: locked
    assert(mg.pick_n == 4);
    // the tabs: Formation -> the unit's sheet -> Job tab -> Knight -> yes, then ESC saves
    sw_init(0);
    assert(sw_step(K_RIGHT)&&mg.slide==4&&sw_step(0)&&mg.slide==3);
    for(i=0;i<4;i++)assert(sw_step(0));
    assert(!mg.slide&&mg.unit==1);assert(sw_step(K_LEFT)&&sw_step(0));
    for(i=0;i<4;i++)assert(sw_step(0));
    assert(mg.unit==0&&!mg.slide);
    assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.screen == S_EQUIP);
    assert(sw_step(K_RIGHT)); assert(sw_step(0)); assert(mg.screen == S_SET);
    assert(sw_step(K_RIGHT)); assert(sw_step(0)); assert(mg.screen == S_JOBTABLE);
    assert(sw_step(K_RIGHT)); assert(sw_step(0)); assert(mg.screen == S_JOBS);
    assert(sw_step(K_LEFT)); do { assert(sw_step(0)); } while (mg.spin);        // the wheel keeps its arrows
    assert(mg.screen == S_JOBS);
    // [shift] leaves the wheel for the sheet's tab it came from, then the sheet for Formation
    assert(sw_step(K_B)); assert(sw_step(0)); assert(mg.screen == S_JOBTABLE);
    assert(sw_step(K_LEFT)); assert(sw_step(0)); assert(mg.screen == S_SET);
    // [MODE] on the Abil. tab: Reaction/Support/Movement open the ability detail
    mg.row = 0; assert(sw_step(K_MODE)); assert(sw_step(0)); assert(!mg.detail);   // Secondary: a set
    set16(slot_of(unit(0), 2), 0x1C6);         // a support, as the tester's Ramza had (Defend)
    for (before = 0, i = 1; i < 4; i++) {
        mg.row = i;
        if (slot_value(unit(0), i)) { assert(sw_step(K_MODE)); assert(sw_step(0)); assert(mg.detail);
            assert(sw_step(K_MODE)); assert(sw_step(0)); assert(!mg.detail); before++; }
    }
    assert(before); set16(slot_of(unit(0), 2), 0);
    assert(sw_step(K_B)); assert(sw_step(0)); assert(mg.screen == S_FORM);
    assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.screen == S_EQUIP);
    for (i = 0; i < 3; i++) { assert(sw_step(K_RIGHT)); assert(sw_step(0)); }
    assert(mg.screen == S_JOBS);
    for (i = 0; i < 2; i++) { assert(sw_step(K_DOWN)); do {assert(sw_step(0));}while(mg.spin); }
    assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.confirm);
    assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(unit(0)->job == 0x4C);
    assert(mg.job_anim);for(i=0;i<JOB_CHANGE_FRAMES;i++)assert(sw_step(0));assert(!mg.job_anim);
    assert(sw_step(K_B)); assert(sw_step(0)); assert(mg.screen == S_JOBTABLE);
    assert(sw_step(K_B)); assert(sw_step(0)); assert(mg.screen == S_FORM);
    assert(!sw_step(K_B));                     // [shift] leaves Formation (no 3DS button is [ESC])
    {
        Save back; assert(rt_load(SAVE_NAME, &back, sizeof back) && back.unit[0].job == 0x4C);
    }
    remove("ffsave.sav");
    // Dense pages: all 16 units, five columns, last row and portrait selection.
    save.n=PARTY_MAX;for(i=3;i<PARTY_MAX;i++)save.unit[i]=save.unit[i%3];
    mg.screen=S_FORM;mg.unit=mg.top=0;
    for(i=0;i<15;i++){assert(sw_step(K_RIGHT));assert(sw_step(0));}
    assert(mg.unit==15&&mg.top==2);
    assert(sw_step(K_UP));assert(sw_step(0));assert(mg.unit==10);
    assert(sw_step(K_LEFT));assert(sw_step(0));assert(mg.unit==9&&mg.top==1);
    assert(sw_step(K_ENTER));assert(sw_step(0));assert(mg.screen==S_EQUIP);
    for(i=0;i<6;i++){assert(sw_step(K_F5));assert(sw_step(0));}
    assert(mg.unit==15);
    assert(sw_step(K_B));assert(sw_step(0));assert(mg.screen==S_FORM&&mg.top==2);
    // Remove Unit: the source returns the equipment to the bag and closes the gap.
    {
        u8 n0 = save.n, id, before_count;
        u8 target = 1;
        char keep[13];
        const char *nm = unit_name(unit(2));
        for (i = 0; i < 12 && nm[i]; i++) keep[i] = nm[i];
        keep[i] = 0;
        id = unit(target)->eq[EQ_HEAD];
        before_count = id ? save.inv[id] : 0;
        assert(!roster_remove(&save, 0) || unit(0)->type != 2);   // Ramza stays
        assert(roster_remove(&save, target));
        assert(save.n == n0 - 1);
        if (id) assert(save.inv[id] == before_count + 1);
        assert(!strcmp(unit_name(unit(1)), keep));                // the next unit moved up
    }
    // Order Unit: Level ranks the strongest first, Number leaves the roster alone.
    {
        u8 k;
        for (k = 0; k < save.n; k++) save.unit[k].level = (u8)(k + 1);
        for (i = 0; i + 1 < save.n; i++) {
            u8 best = i, j2;
            for (j2 = (u8)(i + 1); j2 < save.n; j2++) {
                Stats a = stats(&save.unit[best]), b = stats(&save.unit[j2]);
                if (roster_key(&save, j2, ORD_LEVEL, b.hp, b.mp) <
                    roster_key(&save, best, ORD_LEVEL, a.hp, a.mp)) best = j2;
            }
            if (best != i) roster_slot_swap(&save, i, best);
        }
        for (i = 0; i + 1 < save.n; i++) assert(save.unit[i].level >= save.unit[i + 1].level);
    }
    // Inventory: Eqp. keeps what this unit could wear, All the whole bag.
    {
        u8 all, fit;
        memset(save.inv, 0, sizeof save.inv);
        save.inv[0x13] = 2; save.inv[0x9D] = 1; save.inv[0xFD] = 3;   // sword, hat, Phoenix Down
        mg.unit = 0; mg.top = mg.row = 0;
        mg.inv_all = 1; build_inventory(unit(0)); all = mg.inv_n;
        mg.inv_all = 0; build_inventory(unit(0)); fit = mg.inv_n;
        assert(all == 3 && fit < all && fit >= 1);
    }
    // Best fit: never worse than what the unit wears, and the bag stays consistent.
    {
        u8 k, held[5];
        u16 before, after;
        memset(save.inv, 0, sizeof save.inv);
        save.inv[0x13] = 1; save.inv[0x1D] = 1; save.inv[0x9D] = 1;
        for (k = 0; k < SLOTS; k++) held[k] = unit(0)->eq[k];
        before = mg_fit(unit(0));
        best_fit_unit(unit(0));
        after = mg_fit(unit(0));
        assert(after >= before);
        for (k = 0; k < SLOTS; k++) if (unit(0)->eq[k] && unit(0)->eq[k] != held[k])
            assert(save.inv[unit(0)->eq[k]] < 99);
        remove_all_equipment(unit(0));
        for (k = 0; k < SLOTS; k++) assert(!unit(0)->eq[k]);
    }
    // Best and Remove all show first what would change, and only Yes does it.
    {
        u8 worn[5], inv[256], k, diff = 0;
        remove_all_equipment(unit(0));
        memcpy(worn, unit(0)->eq, 5); memcpy(inv, save.inv, sizeof inv);
        mg.screen = S_ITEM; mg.unit = 0; mg.row = 1; mg.note = mg.confirm = 0;
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.confirm == 1 && mg.screen == S_ITEM);
        assert(!memcmp(worn, unit(0)->eq, 5) && !memcmp(inv, save.inv, sizeof inv));
        for (k = 0; k < 5; k++) diff |= mg.outfit[k] != worn[k];
        assert(diff);
        assert(sw_step(K_DOWN)); assert(sw_step(0)); assert(sw_step(K_ENTER)); assert(sw_step(0));       // No
        assert(!mg.confirm && !memcmp(worn, unit(0)->eq, 5) && !memcmp(inv, save.inv, sizeof inv));
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(sw_step(K_ENTER)); assert(sw_step(0));       // Yes
        assert(!mg.confirm && !memcmp(mg.outfit, unit(0)->eq, 5));
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.note == NOTE_BEST && !mg.confirm);        // nothing better
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(!mg.note);
        memcpy(worn, unit(0)->eq, 5); mg.row = 2;
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.confirm == 1 && !memcmp(worn, unit(0)->eq, 5));
        assert(sw_step(K_ESC)); assert(sw_step(0)); assert(!mg.confirm && !memcmp(worn, unit(0)->eq, 5));
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(sw_step(K_ENTER)); assert(sw_step(0));
        for (k = 0; k < 5; k++) assert(!unit(0)->eq[k]);
    }
    // Optimum Equipment follows the source's per-slot criterion, not one aggregate:
    // with the whole item table in the bag -- where the two rules really diverge,
    // a bag of a few Gariland items cannot tell them apart -- nothing the unit
    // could wear in a ranked slot beats what it ended up wearing there.
    {
        static const u8 ranked[4] = { EQ_WEAPON, EQ_SHIELD, EQ_HEAD, EQ_BODY };
        u8 kept[256], i, id, seen = 0;
        SaveUnit *u = unit(0);
        memcpy(kept, save.inv, sizeof kept);
        for (id = 1; id; id++) if (!save.inv[id]) save.inv[id] = 1;
        remove_all_equipment(u);
        best_fit_unit(u);
        for (i = 0; i < 4; i++) {
            u8 slot = ranked[i];
            u16 worn = u->eq[slot] ? slot_rank(slot, u->eq[slot]) : 0;
            for (id = 1; id; id++) {
                if (!save.inv[id] || !can_equip(u, slot, id)) continue;
                assert(slot_rank(slot, id) <= worn);
                if (slot == EQ_SHIELD && slot_rank(slot, id)) seen = 1;
            }
        }
        assert(seen);          // the shield slot really had ranked candidates
        memcpy(save.inv, kept, sizeof kept);
    }
    // The Remove Unit screens: the check, the unit's own answer, then the party is shorter.
    {
        u8 n0;
        mg.unit = 0;
        while (mg.unit < save.n && unit(mg.unit)->type == 2) mg.unit++;
        assert(mg.unit < save.n);
        n0 = save.n;
        mg.screen = S_FORM; mg.row = 0;
        assert(sw_step(K_C)); assert(sw_step(0)); assert(mg.screen == S_MENU);
        assert(mg.row == 0);
        // [MODE] on a command: its help strip (CHOICE_MENU.md rule 10, 3DS KCK_09); up and
        // down move under it, [shift] closes it and does nothing else.
        assert(sw_step(K_MODE)); assert(sw_step(0)); assert(mg.help && mg.screen == S_MENU && !mg.remove);
        if (getenv("SHOT_HELP")) sw_write_png(getenv("SHOT_HELP"), 3);
        assert(sw_step(K_DOWN)); assert(sw_step(0)); assert(mg.help && mg.row == 1);
        assert(sw_step(K_UP)); assert(sw_step(0)); assert(mg.help && mg.row == 0);
        assert(sw_step(K_B)); assert(sw_step(0)); assert(!mg.help && mg.screen == S_MENU);
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.remove == 1);
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.remove == 2);
        assert(sw_step(K_DOWN)); assert(sw_step(0));            // Quit
        assert(sw_step(K_ENTER)); assert(sw_step(0));
        assert(!mg.remove && save.n == n0);
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.remove == 1);
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.remove == 2);
        assert(sw_step(K_ENTER)); assert(sw_step(0));
        assert(!mg.remove && save.n == n0 - 1 && mg.screen == S_FORM);
    }
    // The job table opens on the unit's own jobs and leads to that job's abilities.
    {
        mg.unit = 0; mg.screen = S_EQUIP; mg.row = 0; mg.top = 0; mg.ljob = career(unit(0));
        for (i = 0; i < 2; i++) { assert(sw_step(K_RIGHT)); assert(sw_step(0)); }
        assert(mg.screen == S_JOBTABLE);
        assert(jobtable_count(unit(0)) >= 2 && jobtable_entry(unit(0), 0) < CAREERS);
        assert(sw_step(K_ENTER)); assert(sw_step(0));
        assert(mg.screen == S_LEARN && mg.ljob == jobtable_entry(unit(0), 0));
        assert(sw_step(K_B)); assert(sw_step(0)); assert(mg.screen == S_JOBTABLE);
    }
    // Learning goes through the chosen job: its abilities, its JP, never the current job's
    // (QA 2026-12-05, as the source's Learn).
    {
        SaveUnit *u = unit(0); u8 c, k, row, own = career(u); u16 own_jp = jp(u, own), cost;
        for (i = 0; (c = jobtable_entry(u, i)) == own; i++) {}
        assert(c < CAREERS);
        mg.screen = S_JOBTABLE; mg.top = 0; mg.row = i;
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.screen == S_LEARN && mg.ljob == c);
        for (row = 0; (k = learn_entry(u, row)) < 22 && learned(u, c, k); row++) {}
        assert(k < 22);
        cost = ability_cost(job_ability(job_rec(record(u, c)), k)); set16(u->jp[c], cost);
        mg.top = 0; mg.row = row;
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.confirm == 1);
        assert(sw_step(K_ENTER)); assert(sw_step(0));
        assert(learned(u, c, k) && jp(u, c) == 0 && jp(u, own) == own_jp);
    }
    // Learn's tabs list one ability kind each, [F2]/[F4] turn them; [F1]/[F5] on Learn go to
    // the next unit's job table, on its own job (KCK_16).
    {
        SaveUnit *u = unit(0); u8 t, row, k, n[4], all = 0;
        const u8 *j = job_rec(record(u, career(u)));
        mg.unit = 0; mg.screen = S_JOBTABLE; mg.top = mg.row = 0;
        while (jobtable_entry(u, (u8)mg.row) != career(u)) mg.row++;
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.screen == S_LEARN && mg.lcat == 0);
        assert(sw_step(K_RIGHT)); assert(sw_step(0)); assert(mg.screen == S_LEARN && mg.lcat == 1);   // its tabs, not the sheet's
        assert(sw_step(K_LEFT)); assert(sw_step(0)); assert(mg.screen == S_LEARN && mg.lcat == 0);
        for (t = 0; t < 4; t++) {
            n[t] = learn_count(u); all = (u8)(all + n[t]);
            for (row = 0; row < n[t]; row++) { k = learn_entry(u, row); assert(kind(job_ability(j, k)) == t); }
            mg.row = 1; assert(sw_step(K_F4)); assert(sw_step(0)); assert(mg.lcat == ((t + 1) & 3) && !mg.row);
        }
        for (k = 0, t = 0; k < 22; k++) t = (u8)(t + !!job_ability(j, k));
        assert(all == t && n[0] && (n[1] || n[2] || n[3]));   // every ability in one tab, actions not alone
        assert(sw_step(K_F2)); assert(sw_step(0)); assert(mg.lcat == 3);
        assert(sw_step(K_F5)); assert(sw_step(0));
        assert(mg.screen == S_JOBTABLE && mg.unit != 0 && mg.ljob == career(unit(mg.unit)) && !mg.row && !mg.top);
        mg.screen = S_LEARN; mg.lcat = 2;
        assert(sw_step(K_F1)); assert(sw_step(0));
        assert(mg.screen == S_JOBTABLE && mg.ljob == career(unit(mg.unit)));
    }
    // [MODE] describes whatever the cursor is on: a job of the table, the Secondary command,
    // an item's effects after its prose (KCK_08: Antidote's "Cancel:Poison").
    {
        mg.unit = 0; mg.screen = S_JOBTABLE; mg.top = mg.row = 0;
        assert(detail_job() == 0x01 && *job_help(0x01) && *job_help(0x4B));
        assert(sw_step(K_MODE)); assert(sw_step(0)); assert(mg.detail);
        assert(sw_step(K_MODE)); assert(sw_step(0)); assert(!mg.detail);
        mg.screen = S_SET; mg.row = 0;
        if (unit(0)->secondary) {
            assert(*set_help(unit(0)->secondary));
            assert(sw_step(K_MODE)); assert(sw_step(0)); assert(mg.detail);
            assert(sw_step(K_MODE)); assert(sw_step(0)); assert(!mg.detail);
        }
        assert(*set_help(5) && *set_help(6));                       // Basic Skill, Item
        assert(!strcmp(item_effect(0xF6), "Cancel:Poison") && !*item_effect(0xF0));
        assert(!strcmp(item_effect(83), "Range:5") && !strncmp(item_effect(85), "Range:5\n", 8));
        assert(!strcmp(item_effect(0xDF), "Cancel:Dead - Darkness\nAlways:Reraise"));
        assert(!strcmp(item_jobs(2), "2-swords\nJobs: Squire, Chemist, Thief, Mediator, Ninja, Dancer"));
        assert(!strcmp(item_jobs(0xA9), "Women only") && !*item_jobs(0xF0));
        mg.screen = S_EQUIP; mg.row = 0; mg.unit = 0;               // a piece's second page: who may wear it
        assert(*item_jobs(detail_item()));
        assert(sw_step(K_MODE)); assert(sw_step(0)); assert(mg.detail == 1);
        assert(sw_step(K_RIGHT)); assert(sw_step(0)); assert(mg.detail == 2 && mg.screen == S_EQUIP);
        assert(sw_step(K_F2)); assert(sw_step(0)); assert(mg.detail == 1);
        assert(sw_step(K_MODE)); assert(sw_step(0)); assert(!mg.detail);
        assert(sw_step(K_F4)); assert(sw_step(0)); assert(mg.screen != S_EQUIP);   // [F4]: the next tab, as [right]
    }
    {   // 3DS 1c419f1d: a held arrow repeats (after 8 frames, one step every 3), a press steps once
        unsigned f, steps = 0;
#define HELD() (list_repeat(K_UP | K_DOWN), rt_keys & ~rt_prev)
        rt_prev = 0; rt_keys = K_DOWN; steps += !!(HELD() & K_DOWN);
        for (f = 1; f < 30; f++) { rt_prev = rt_keys; steps += !!(HELD() & K_DOWN); }
        assert(steps == 1 + 8);                      // frame 0, then frames 8, 11, ... 29 (8 steps)
        rt_prev = rt_keys; rt_keys = 0; assert(!HELD());
        rt_prev = 0; rt_keys = K_UP; assert(HELD() == K_UP);
        rt_prev = K_UP; assert(!HELD());             // held one frame: no repeat yet
        rt_prev = rt_keys = 0;
    }
    {   // 3DS 81d30356 / 91a0b2ba: a story guest is in Formation, last, with every screen but
        // Remove Unit (world_formation_can_dismiss_unit; 3DS 2026-12-21: "il peut équiper et tout")
        u8 n = save.n, f;
        memset(save.guest_id, 0, sizeof save.guest_id);
        save.guest_id[2][1] = 4; save.guest[2] = save.unit[1];      // a guest in slot 18
        assert(roster_n() == n + 1 && roster_slot(n) == PARTY_MAX + 2 && unit(n) == &save.guest[2]);
        // ...and as himself: the guest record keeps a generic's type, so 0x0004 alone makes him
        // Delita, his name and his picture (41), not the generic name his record would give
        assert(!strcmp(unit_name(unit(n)), "Delita") && picture(unit(n), career(unit(n))) == 41);
        assert(strcmp(unit_name(unit(1)), "Delita") && picture(unit(1), career(unit(1))) != 41);
        mg.screen = S_FORM; mg.unit = 0; mg.top = 0; mg.note = mg.detail = mg.confirm = mg.remove = 0;
        assert(sw_step(K_LEFT)); assert(sw_step(0)); assert(mg.unit == n);    // wraps to the last entry
        assert(sw_step(K_C)); assert(sw_step(0)); assert(mg.screen == S_MENU && mg.row == 0);
        assert(sw_step(K_ENTER)); assert(sw_step(0));        // Remove Unit: refused, nothing removed
        assert(mg.note == NOTE_GUEST && !mg.remove && roster_n() == n + 1 && unit(n) == &save.guest[2]);
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(!mg.note);
        assert(sw_step(K_B)); assert(sw_step(0)); assert(mg.screen == S_FORM && mg.unit == n);
        assert(sw_step(K_ENTER)); assert(sw_step(0)); assert(mg.screen == S_EQUIP && mg.unit == n);
        {   // every tab of his sheet, Status to the job wheel, as a party member's
            mg.screen = S_STATUS; mg.row = mg.top = 0;
            for (f = 1; f < TAB_N; f++) {
                assert(sw_step(K_RIGHT)); assert(sw_step(0)); assert(screen_tab(mg.screen) == f && mg.unit == n);
            }
            assert(mg.screen == S_JOBS);
        }
        {   // his changes are his record's, the one the Save writes and the battle loads
            u8 e = save.guest[2].eq[EQ_WEAPON];
            remove_all_equipment(unit(n)); assert(!save.guest[2].eq[EQ_WEAPON] && (!e || save.unit[1].eq[EQ_WEAPON] == e));
        }
        mg.screen = S_STATUS; mg.row = mg.top = 0;
        assert(sw_step(K_F5)); assert(sw_step(0)); assert(mg.unit == 0);    // F1/F5 go round, guest included
        assert(sw_step(K_F1)); assert(sw_step(0)); assert(mg.unit == n);
        mg.screen = S_EQUIP;
        assert(sw_step(K_F5)); assert(sw_step(0)); assert(mg.unit == 0 && mg.screen == S_EQUIP);
        assert(sw_step(K_F1)); assert(sw_step(0)); assert(mg.unit == n && mg.screen == S_EQUIP);
        assert(sw_step(K_B)); assert(sw_step(0)); assert(mg.screen == S_FORM);   // back to the roster
        memset(save.guest_id, 0, sizeof save.guest_id); memset(save.guest, 0, sizeof save.guest);
        assert(roster_n() == n);
    }
    puts("Management: levels, unlocks, statistics, job change, equipment, learning, slots,\n            Remove Unit, Order Unit, Best fit, the inventory, the job table and the save");
    return 0;
}
