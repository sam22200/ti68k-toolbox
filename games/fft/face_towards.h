#ifndef FFT_FACE_TOWARDS_H
#define FFT_FACE_TOWARDS_H
// A unit turns towards (dx, dz), the larger axis first; nothing when it is on it. The actor of
// a single-target action faces its target (action_start.inc), of an area its centre
// (batch_prepare.inc).
static void unit_face_towards(Unit *u,s16 dx,s16 dz)
{
    if(dx||dz)
        u->face=(dx<0?-dx:dx)>(dz<0?-dz:dz)?(dx>0?0:1):(dz>0?2:3);
}
#endif
