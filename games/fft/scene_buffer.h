#ifndef FFT_SCENE_BUFFER_H
#define FFT_SCENE_BUFFER_H
// Cold load request: the scene/Work slot, its current color capacity and the wide
// monster body slots held past Work (monster_shift_slots).
typedef struct { u8 **slot;u16 *capacity;u8 *shifts; } SceneBuffer;
#endif
