#ifndef FFT_STATUS_ROW_H
#define FFT_STATUS_ROW_H
// An ability's status record (ffcj CJ_STATUS, 6 bytes: chance kind, then five status bytes):
// Charge (0x24), Holy Sword (0x2D), Self Destruct (0x52) and Draw Out name it in their range
// row, the others in their y. Shared by the rule (status_spell.h) and the word above an area's
// victims (area_number_prepare.inc).
static const u8 *ability_status_row(AbId ab)
{
    u8 f=abilities[ab].formula;
    return cj_section(common,CJ_STATUS)+6*((f==0x24||f==0x2D||f==0x52||draw_out_formula(f))?cj_range(common,ab)[11]:abilities[ab].y);
}
#endif
