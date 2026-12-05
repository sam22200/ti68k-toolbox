// The black dither fade of the opening, the battle start (mapbeats.inc, campaign/scene.c) and
// the world map's town rooms: `f` 1..8 fades out, 9..16 back in, over four ordered steps on
// both planes. Needs base.inc (RMW16) and the runtime's planes.
static void fade_draw(u8 f)
{
    u8 level = f < 9 ? f : 17 - f;
    u8 phase = (level + 1) >> 1, r;
    u16 pat = phase >= 4 ? 0xFFFF : phase == 3 ? 0xEEEE : phase == 2 ? 0xAAAA : 0x8888;
    for (r = 0; r < 100; r++) {
        u8 *l = (u8 *)rt_light + (u16)r * RT_PBYTES, *d = (u8 *)rt_dark + (u16)r * RT_PBYTES, w;
        u16 bits = r & 1 ? (u16)((pat << 1) | (pat >> 15)) : pat;
        for (w = 0; w < 10; w++) { RMW16(l + 2 * w, bits, bits); RMW16(d + 2 * w, bits, bits); }
    }
}
