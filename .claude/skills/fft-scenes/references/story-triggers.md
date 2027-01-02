# When every scene and story battle starts, chapters I to IV

Written by `games/fft/tools/story_triggers.py DISC.cue` from the disc; do not edit by hand (the TI column is
its `TI` table). Numbers are hexadecimal event ids; 0x6e is the story counter the step waits for.

**The rule** (`wldcore_location_process_entry`, `wldcore_map_step_route_travel`): the map starts an event by
itself at two moments only. **Leaving**: the player confirms a destination, the place they stand on is looked at
first, its scene plays instead of the journey and the map comes back where it was. **Arriving**: the party
reaches a place, a stop on the way included. A menu line is the only other way in.

So a scene waiting where the party already stands is easy to miss: nothing on the map says it is there.
On the TI both are one `from_map` step of the chapter package (`worldmap.c` `story_door`).

**Opens in the towns**: what the event writes for the shops (0x6f, the stock tier) and the bar. The step that
ships the event ships it too: `TIER_FLAG` in `tools/shop_assets.py`, `rumor_events` in the chapter file.

## Chapter I

| Event | What | Map | 0x6e | What starts it | Opens in the towns | TI |
|---|---|---|---|---|---|---|
| 001 | scene | Chapel of Orbonne Monastery | 0 | New Game |  | in the game |
| 003 | battle | Orbonne Monastery | 0 | follows 001 at once |  | in the game |
| 007 | scene | Military Academy's Auditorium | 0 | follows 003 at once |  | in the game (fixed picture) |
| 009 | battle | Magic City Gariland | 0 | right after the previous one | shops: tier 1, bar: rumours | in the game |
| 00D | scene | Beoulve Residence Room | 1 | **leaving** Magic City Gariland: any destination starts it |  | in the game: on leaving Gariland |
| 00F | battle | Mandalia Plains | 2 | arriving at Mandalia Plains |  | in the game |
| 018 | scene | Mandalia Plains | 2 | follows 00F at once |  | in the game |
| 01A | scene | Office of Igros Castle | 3 | arriving at Igros Castle |  | in the game: on arriving at Igros |
| 01C | scene | Citadel of Igros Castle | 3 | follows 01A at once | shops: tier 2 | in the game |
| 01E | battle | Sweegy Woods | 4 | arriving at Sweegy Woods |  | in the game |
| 021 | battle | Slums in Dorter | 5 | arriving at Dorter Trade City |  | in the game, Wiegraf's scene (022) between the deployment and the battle |
| 025 | scene | Broke down shed - Wooden building | 5 | follows 021 at once |  | in the game |
| 027 | battle | Cellar of Sand Mouse | 6 | arriving at Zeklaus Desert |  | in the game: on arriving at Zeklaus Desert |
| 02A | scene | Broke down shed - Stone building | 6 | follows 027 at once | shops: tier 3 | in the game |
| 02C | scene | Office of Igros Castle | 7 | arriving at Igros Castle | bar: rumours | in the game: on arriving at Igros after the cellar |
| 02E | battle | Thieves Fort | 8 | arriving at Thieves Fort |  | in the game |
| 033 | scene | Thieves Fort | 8 | follows 02E at once |  | in the game |
| 035 | scene | Beoulve residence | 8 | follows 033 at once |  | in the game |
| 037 | scene | Beoulve Residence Room | 9 | arriving at Igros Castle |  | in the game: on arriving at Igros after the residence |
| 039 | scene | Beoulve residence | 9 | follows 037 at once | bar: rumours | in the game |
| 03B | scene | Mandalia Plains | 10 | arriving at Mandalia Plains |  | in the game: on arriving at Mandalia Plains |
| 03D | battle | Lenalia Plateau | 11 | arriving at Lenalia Plateau | shops: tier 4 | in the game: on arriving at Lenalia Plateau |
| 044 | scene | Inside of Windmill Shed | 12 | arriving at Fovoham Plains |  | in the game: on arriving at Fovoham Plains |
| 046 | battle | Windmill Shed | 12 | follows 044 at once |  | in the game |
| 04C | scene | Inside of Windmill Shed | 12 | follows 046 at once |  | in the game |
| 04E | battle | Fort Zeakden | 13 | arriving at Fort Zeakden |  | in the game: on arriving at Fort Zeakden, its scene 04F first |
| 059 | scene | Fort Zeakden | 13 | follows 04E at once | shops: tier 5 | in the game: the chapter's last scene, then the Save screen |

**The map unveils**, one after the other, the first time it is seen with that count (`world_assets.py` `reveals`):

| 0x6e | Where the party stands | What is drawn |
|---|---|---|
| 1 | at Magic City Gariland | road Magic City Gariland - Mandalia Plains, then Mandalia Plains, then road Mandalia Plains - Igros Castle, then Igros Castle |
| 1 | event 00C, with no drawing | **Magic City Gariland** |
| 4 | at Igros Castle | road Magic City Gariland - Sweegy Woods, then Sweegy Woods, then road Sweegy Woods - Dorter Trade City, then Dorter Trade City |
| 6 | at Dorter Trade City | road Dorter Trade City - Zeklaus Desert, then Zeklaus Desert |
| 8 | at Igros Castle | road Mandalia Plains - Thieves Fort, then Thieves Fort |
| 10 | at Igros Castle | road Magic City Gariland - Lenalia Plateau, then Lenalia Plateau, then road Lenalia Plateau - Fovoham Plains, then Fovoham Plains, then road Fovoham Plains - Fort Zeakden, then Fort Zeakden |

## Chapter II

| Event | What | Map | 0x6e | What starts it | Opens in the towns | TI |
|---|---|---|---|---|---|---|
| 074 | scene | Orbonne Monastery | 14 | follows 059 at once | bar: rumours |  |
| 076 | battle | Dorter Trade City | 15 | arriving at Dorter Trade City |  |  |
| 079 | battle | Araguay Woods | 16 | arriving at Araguay Woods |  |  |
| 080 | battle | Zirekile Falls | 17 | arriving at Zirekile Falls |  |  |
| 089 | scene | Zirekile Falls | 17 | follows 080 at once | shops: tier 6, bar: rumours |  |
| 08B | battle | Zaland Fort City | 18 | arriving at Zaland Fort City |  |  |
| 092 | scene | Broke down shed - Stone building | 18 | follows 08B at once |  |  |
| 094 | scene | Ruins outside Zaland | 19 | **leaving** Zaland Fort City: any destination starts it |  |  |
| 096 | battle | Bariaus Hill | 20 | arriving at Bariaus Hill |  |  |
| 099 | scene | Office of Igros Castle | 20 | follows 096 at once |  |  |
| 09B | scene | Gate of Lionel Castle | 21 | arriving at Lionel Castle |  |  |
| 09D | scene | Office of Lionel Castle | 21 | follows 09B at once | shops: tier 7, bar: rumours |  |
| 0A1 | battle | Zigolis Swamp | 22 | arriving at Zigolis Swamp |  |  |
| 0A4 | scene | Goug Machine City | 23 | arriving at Goug Machine City |  |  |
| 0A6 | battle | Slums in Goug | 24 | **leaving** Goug Machine City: any destination starts it |  |  |
| 0A9 | scene | Broke down shed - Wooden building | 24 | follows 0A6 at once |  |  |
| 0AB | scene | Port of Warjilis | 25 | arriving at Warjilis Trade City |  |  |
| 0AD | scene | Office of Lionel Castle | 26 | **leaving** Warjilis Trade City: any destination starts it |  |  |
| 0AF | battle | Bariaus Valley | 27 | arriving at Bariaus Valley | shops: tier 8 |  |
| 0B4 | battle | Golgorand Execution Site | 28 | arriving at Golgorand Execution Site |  |  |
| 0BD | scene | Broke down shed - Stone building | 28 | follows 0B4 at once |  |  |
| 0BF | battle | Gate of Lionel Castle | 29 | picked in the menu of Lionel Castle |  |  |
| 0C4 | battle | Inside of Lionel Castle | 29 | follows 0BF at once |  |  |
| 0C8 | scene | Inside of Zeltennia Castle | 29 | follows 0C4 at once | shops: tier 9 |  |

**The map unveils**, one after the other, the first time it is seen with that count (`world_assets.py` `reveals`):

| 0x6e | Where the party stands | What is drawn |
|---|---|---|
| 15 | event 075, with no drawing | **Orbonne Monastery**, then **road Igros Castle - Fort Zeakden**, then **road Dorter Trade City - Orbonne Monastery** |
| 16 | at Dorter Trade City | road Dorter Trade City - Araguay Woods, then Araguay Woods, then road Araguay Woods - Zirekile Falls, then Zirekile Falls, then road Zirekile Falls - Bethla Garrison, then Bethla Garrison |
| 18 | at Zirekile Falls | Bethla Garrison gone, then road Zirekile Falls - Bethla Garrison closed, then road Zirekile Falls - Zaland Fort City, then Zaland Fort City, then road Zaland Fort City - Bariaus Hill, then Bariaus Hill, then road Bariaus Hill - Lionel Castle, then Lionel Castle |
| 22 | at Lionel Castle | road Lionel Castle - Zigolis Swamp, then Zigolis Swamp, then road Zigolis Swamp - Goug Machine City, then Goug Machine City |
| 25 | at Goug Machine City | road Zigolis Swamp - Lionel Castle closed, then Zigolis Swamp gone, then road Goug Machine City - Zigolis Swamp closed, then road Goug Machine City - Warjilis Trade City, then Warjilis Trade City, then road Warjilis Trade City - Bariaus Valley, then Bariaus Valley, then road Bariaus Valley - Lionel Castle |
| 28 | at Bariaus Valley | road Lionel Castle - Bariaus Valley closed, then road Bariaus Valley - Golgorand Execution Site, then Golgorand Execution Site |
| 29 | at Golgorand Execution Site | road Bariaus Valley - Lionel Castle |

## Chapter III

| Event | What | Map | 0x6e | What starts it | Opens in the towns | TI |
|---|---|---|---|---|---|---|
| 0CA | scene | Bethla Garrison | 30 | follows 0C8 at once | bar: rumours |  |
| 0CC | battle | Goland Coal City | 31 | arriving at Goland Coal City |  |  |
| 0D0 | scene | Goland Coal City | 31 | follows 0CC at once |  |  |
| 0DF | scene | Office of Lesalia Castle | 32 | arriving at Lesalia Imperial Capital |  |  |
| 0E1 | battle | Back Gate of Lesalia Castle | 33 | **leaving** Lesalia Imperial Capital: any destination starts it |  |  |
| 0E6 | scene | Back Gate of Lesalia Castle | 33 | follows 0E1 at once | shops: tier 10 |  |
| 0E8 | scene | Underground Book Storage, First Floor | 34 | picked in the menu of Orbonne Monastery |  |  |
| 0EA | battle | Underground Book Storage, Second Floor | 34 | follows 0E8 at once |  |  |
| 0ED | battle | Underground Book Storage, Third Floor | 34 | follows 0EA at once |  |  |
| 0F2 | battle | Underground Book Storage, First Floor | 34 | follows 0ED at once |  |  |
| 0F8 | scene | Orbonne Monastery | 34 | follows 0F2 at once | shops: tier 11, bar: rumours |  |
| 0FA | scene | Dorter Trade City | 35 | arriving at Dorter Trade City |  |  |
| 0FE | scene | Ruins of Zeltennia Castle's church | 36 | **leaving** Dorter Trade City: any destination starts it |  |  |
| 100 | battle | Grog Hill | 37 | arriving at Grog Hill |  |  |
| 103 | scene | Grog Hill | 37 | follows 100 at once |  |  |
| 105 | battle | Yardow Fort City | 38 | arriving at Yardow Fort City |  |  |
| 10D | scene | Weapon storage of Yardow | 38 | follows 105 at once | shops: tier 12 |  |
| 10F | battle | Yuguo Woods | 39 | arriving at Yuguo Woods |  |  |
| 112 | scene | Riovanes Castle | 40 | picked in the menu of Riovanes Castle |  |  |
| 114 | battle | Gate of Riovanes Castle | 40 | follows 112 at once |  |  |
| 11A | scene | Broke down shed - Stone building | 40 | follows 114 at once |  |  |
| 11C | battle | Inside of Riovanes Castle | 40 | follows 11A at once |  |  |
| 121 | scene | Riovanes Castle | 40 | follows 11C at once |  |  |
| 123 | battle | Roof of Riovanes Castle | 40 | follows 121 at once |  |  |
| 127 | scene | Roof of Riovanes Castle | 40 | follows 123 at once |  |  |
| 129 | scene | Riovanes Castle | 40 | follows 127 at once | shops: tier 13, bar: rumours |  |

**The map unveils**, one after the other, the first time it is seen with that count (`world_assets.py` `reveals`):

| 0x6e | Where the party stands | What is drawn |
|---|---|---|
| 30 | event 0C9, with no drawing | **Orbonne Monastery** closed, then **Zigolis Swamp**, then **road Dorter Trade City - Orbonne Monastery** closed, then **road Zigolis Swamp - Lionel Castle**, then **road Zigolis Swamp - Goug Machine City**, then **road Goug Machine City - Warjilis Trade City** closed |
| 31 | at Dorter Trade City | road Zeklaus Desert - Goland Coal City, then Goland Coal City, then road Goland Coal City - Lesalia Imperial Capital, then Lesalia Imperial Capital |
| 34 | at Lesalia Imperial Capital | road Dorter Trade City - Orbonne Monastery, then Orbonne Monastery |
| 36 | at Dorter Trade City | road Lesalia Imperial Capital - Grog Hill, then Grog Hill, then road Grog Hill - Yardow Fort City, then Yardow Fort City, then road Yardow Fort City - Yuguo Woods, then Yuguo Woods, then road Yuguo Woods - Riovanes Castle, then Riovanes Castle |

## Chapter IV

| Event | What | Map | 0x6e | What starts it | Opens in the towns | TI |
|---|---|---|---|---|---|---|
| 12B | scene | Ruins of Zeltennia Castle's church | 41 | follows 129 at once |  |  |
| 148 | scene | Inside of Riovanes Castle | 41 | follows 129 at once |  |  |
| 14A | scene | Zeltennia Castle | 41 | follows 148 at once | bar: rumours |  |
| 14C | battle | Doguola Pass | 41 | arriving at Doguola Pass |  |  |
| 14F | battle | Bervenia Free City | 42 | arriving at Bervenia Free City |  |  |
| 155 | battle | Finath River | 43 | arriving at Finath River |  |  |
| 158 | scene | Church | 44 | arriving at Zeltennia Castle |  |  |
| 15A | battle | Church outside the town | 44 | follows 158 at once |  |  |
| 15F | scene | Church outside the town | 44 | follows 15A at once | bar: rumours |  |
| 161 | battle | Bed Desert | 45 | arriving at Bed Desert |  |  |
| 165 | scene | Bethla Garrison | 46 | follows 161 at once |  |  |
| 167 | battle | South Wall of Bethla Garrison | 46 | picked in the menu of Bethla Garrison |  |  |
| 16A | battle | North Wall of Bethla Garrison | 46 | picked in the menu of Bethla Garrison |  |  |
| 16D | scene | Banished fort | 46 | follows 167 at once |  |  |
| 16F | battle | In front of Bethla Garrison's Sluice | 46 | follows 16D at once |  |  |
| 175 | scene | Granary of Bethla Garrison | 46 | follows 16F at once |  |  |
| 177 | scene | Bethla Garrison | 46 | follows 175 at once | shops: tier 14, bar: rumours |  |
| 179 | battle | Germinas Peak | 47 | arriving at Germinas Peak |  |  |
| 1CA | scene | Slums of Zarghidas | 47 | arriving at Zarghidas Trade City; flag 0xa2 = 0 |  |  |
| 17C | battle | Poeskas Lake | 48 | arriving at Poeskas Lake |  |  |
| 17F | scene | Igros - Beoulve residence | 49 | follows 17C at once |  |  |
| 181 | battle | Gate of Limberry Castle (2) | 49 | picked in the menu of Limberry Castle |  |  |
| 184 | scene | Office of Limberry Castle | 49 | follows 181 at once |  |  |
| 186 | battle | Inside of Limberry Castle | 49 | follows 184 at once |  |  |
| 18B | battle | Underground Cemetery of Limberry Castle | 49 | follows 186 at once |  |  |
| 1AA | scene | Underground Cemetery of Limberry Castle | 49 | follows 18B at once | shops: tier 15 |  |
| 1AC | scene | Inside of Zeltennia Castle | 50 | **leaving** Limberry Castle: any destination starts it |  |  |
| 1AF | scene | Cemetery of Heavenly Knight, Balbanes | 51 | follows 1AC at once |  |  |
| 1B1 | scene | Main Gate of Igros Castle | 51 | arriving at Igros Castle |  |  |
| 1B3 | battle | Inside of Igros Castle | 51 | follows 1B1 at once |  |  |
| 1B9 | scene | St. Murond Temple | 52 | arriving at Murond Holy Place |  |  |
| 1BB | battle | St. Murond Temple | 52 | follows 1B9 at once |  |  |
| 1BE | battle | Hall of St. Murond Temple | 52 | follows 1BB at once |  |  |
| 1C3 | battle | Chapel of St. Murond Temple | 52 | follows 1BE at once |  |  |
| 1C8 | scene | St. Murond Temple | 52 | follows 1C3 at once | shops: tier 16 |  |
| 12D | battle | Underground Book Storage, Fourth Floor | 53 | picked in the menu of Orbonne Monastery; flag 0x9f = 1 (set by 146, 1C8) |  |  |
| 130 | battle | Underground Book Storage, Fifth Floor | 53 | follows 12D at once |  |  |
| 134 | scene | Entrance to Death City | 53 | follows 130 at once |  |  |
| 136 | battle | Murond Death City | 53 | follows 134 at once |  |  |
| 13A | battle | Lost Sacred Precincts | 53 | follows 136 at once |  |  |
| 13E | battle | Graveyard of Airships | 53 | follows 13A at once |  |  |
| 142 | battle | Graveyard of Airships | 53 | follows 13E at once |  |  |
| 146 | scene | Public Cemetery | 53 | follows 142 at once | bar: rumours |  |

**The map unveils**, one after the other, the first time it is seen with that count (`world_assets.py` `reveals`):

| 0x6e | Where the party stands | What is drawn |
|---|---|---|
| 41 | at Riovanes Castle | road Grog Hill - Doguola Pass, then Doguola Pass, then road Doguola Pass - Bervenia Free City, then Bervenia Free City, then road Bervenia Free City - Finath River, then Finath River, then road Finath River - Zeltennia Castle, then Zeltennia Castle |
| 41 | event 12A, with no drawing | **Orbonne Monastery** closed, then **Bervenia Volcano**, then **road Fovoham Plains - Riovanes Castle**, then **road Riovanes Castle - Bervenia Volcano**, then **road Bervenia Volcano - Zeklaus Desert**, then **road Dorter Trade City - Orbonne Monastery** closed |
| 45 | at Zeltennia Castle | road Bervenia Free City - Bed Desert, then Bed Desert, then road Bed Desert - Bethla Garrison, then Bethla Garrison |
| 47 | at Bethla Garrison | road Zeltennia Castle - Zarghidas Trade City, then Zarghidas Trade City, then road Zarghidas Trade City - Germinas Peak, then Germinas Peak, then road Germinas Peak - Poeskas Lake, then Poeskas Lake, then road Poeskas Lake - Limberry Castle, then Limberry Castle |
| 47 | event 178, with no drawing | **road Zirekile Falls - Bethla Garrison** |
| 50 | event 1AB, with no drawing | **Dolbodar Swamp**, then **road Limberry Castle - Dolbodar Swamp**, then **road Dolbodar Swamp - Bethla Garrison** |
| 52 | at Igros Castle | road Magic City Gariland - Murond Holy Place, then Murond Holy Place |
| 53 | at Murond Holy Place | road Dorter Trade City - Orbonne Monastery, then Orbonne Monastery |
| 53 | event 1C9, with no drawing | **Orbonne Monastery**, then **road Dorter Trade City - Orbonne Monastery**, then **road Goug Machine City - Murond Holy Place** |
| 99 | event 147, with no drawing | **Orbonne Monastery** closed, then **road Dorter Trade City - Orbonne Monastery** closed |

## Side content (no story step waits for it)

| Event | What | Map | 0x6e | What starts it | Opens in the towns | TI |
|---|---|---|---|---|---|---|
| 05B | battle | NOGIAS |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 05F | battle | TERMINATE |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 061 | battle | DELTA |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 063 | battle | VALKYRIES |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 065 | battle | MLAPAN |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 067 | battle | TIGER |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 069 | battle | BRIDGE |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 06B | battle | VOYAGE |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 06D | battle | HORROR |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 06F | battle | END |  | Deep Dungeon, WLDCORE script flags, set by 1CE |  |  |
| 072 | battle | END |  | Deep Dungeon, WLDCORE script flags, set by 06F, 1CE |  |  |
| 0D2 | scene | Besrodio's House |  | arriving at (or leaving) Goug Machine City; flag 0x94 = 1 (set by 129); flag 0x34d = 0; flag 0x99 = 0; mustadio join in the party; flag 0x9a = 0 |  |  |
| 0D4 | scene | Besrodio's House |  | arriving at (or leaving) Goug Machine City; flag 0x94 = 1 (set by 129); flag 0x34d = 1 (set by 1E2); flag 0x99 = 1 (set by 0D2); mustadio join in the party; flag 0x9a = 0 |  |  |
| 0D6 | scene | Besrodio's House |  | arriving at (or leaving) Goug Machine City; flag 0xa1 = 1; flag 0x346 = 0; flag 0x9b = 0; mustadio join in the party; flag 0x9a = 1 (set by 0D4); flag 0x275 = 1 (set by 1CA) |  |  |
| 0D8 | scene | Besrodio's House |  | arriving at (or leaving) Goug Machine City; flag 0xa1 = 1; flag 0x346 = 1 (set by 1E4); flag 0x9b = 1 (set by 0D6); mustadio join in the party; flag 0x9c = 0; flag 0x275 = 1 (set by 1CA) |  |  |
| 0DA | battle | Zarghidas Trade City |  | arriving at (or leaving) Zarghidas Trade City; flag 0x9c = 1 (set by 0D8); flag 0xa1 = 1; flag 0xa3 = 0; flag 0x210 = 1 |  |  |
| 1CE | scene | Pub |  | arriving at (or leaving) Warjilis Trade City; flag 0xa4 = 1 (set by 1C8); flag 0xa5 = 0 |  |  |
| 1D0 | scene | Pub |  | arriving at (or leaving) Lesalia Imperial Capital; flag 0x99 = 1 (set by 0D2); flag 0xa6 = 1; flag 0xa7 = 0 |  |  |
| 1D4 | battle | Colliery Underground Third Floor |  | picked in the menu of Goland Coal City; flag 0xa7 = 1 (set by 1D0); flag 0xa8 = 1; flag 0xa9 = 0; beowulf in the party |  |  |
| 1D7 | battle | Colliery Underground Second Floor |  | follows 1D4 at once |  |  |
| 1DA | battle | Colliery Underground First Floor |  | follows 1D7 at once |  |  |
| 1DD | battle | Underground Passage in Goland |  | follows 1DA at once |  |  |
| 1E2 | scene | Underground Passage in Goland |  | follows 1DD at once |  |  |
| 1E4 | battle | Nelveska Temple |  | arriving at (or leaving) Nelveska Temple; flag 0x9b = 1 (set by 0D6); flag 0xaa = 1; flag 0xab = 0 |  |  |
| 1E8 | scene | Nelveska Temple |  | arriving at (or leaving) Nelveska Temple; flag 0xab = 1 (set by 1E4); flag 0xac = 0; reis dragon in the party; beowulf in the party |  |  |
