#include "action_resolve.inc"
#include "gesture_start.inc"
u16 mod_entry(u8 op,u8 a)
{
    if(op==0)return action_commit();
    if(op==1){act_start(st.formula.actor,st.formula.target);return 0;}
    if(op==7){rewards(st.formula.actor,st.formula.target,(u8)st.formula.roll);return 0;}
    if(op==8){gesture_start();return 0;}
    return action_reaction_blocked(st.formula.target);
}
