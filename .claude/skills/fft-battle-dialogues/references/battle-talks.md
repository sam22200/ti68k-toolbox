# Dialogues on a battlefield: who decides where the speakers stand

Written by `games/fft/tools/battle_talks.py DISC.cue` from the disc; do not edit by hand.

- **fight**: nobody is placed by the script, two people or more talk: they may be at both ends of the map.
- **fight, partly**: some are placed, the others stand where the fight left them.
- fight, alone: one speaker, from his own tile: the camera goes to him.
- script: every speaker is placed (WARP_UNIT, WALK_TO, ADD_UNIT) before his first line.
- start: before the battle: the starting tiles, and the squad where the player deployed it (Ramza included).

Totals: **fight** 91, **fight, partly** 6, fight, alone 53, start 59.
In the game without the split they need: none.

## Chapter 1

| Event | Battle | When | Speakers | Camera | Positions | TI |
|---|---|---|---|---|---|---|
| 004 | 003 Orbonne Monastery | before the battle | Agrias, Goltana Knight, Gafgarion (placed) | set | start |  |
| 005 | 003 Orbonne Monastery | Gafgarion's turn | Gafgarion, Agrias | on a unit | **fight** | one camera (FACE_TO_FACE.md) |
| 006 | 003 Orbonne Monastery | every enemy beaten | Princess Ovelia (placed), Agrias, Knight (placed), Ramza (placed) | on a unit | **fight, partly** | in the game |
| 00A | 009 Magic City Gariland | before the battle | Thief | set | start |  |
| 00B | 009 Magic City Gariland | Ramza's turn | Delita, Ramza, Thief | on a unit | **fight** | VS |
| 00C | 009 Magic City Gariland | every enemy beaten | Ramza | on a unit | fight, alone | in the game |
| 010 | 00F Mandalia Plains | before the battle | Thief, Thief, Delita (placed), Ramza | on a unit | start | before |
| 011 | 00F Mandalia Plains | as soon as the one before is over | Ramza, Delita | on a unit | **fight** | before |
| 012 | 00F Mandalia Plains | as soon as the one before is over | Ramza | on a unit | fight, alone | before |
| 013 | 00F Mandalia Plains | Algus's turn | Algus | on a unit | fight, alone | one camera |
| 014 | 00F Mandalia Plains | Algus KO | Algus | on a unit | fight, alone | one camera |
| 015 | 00F Mandalia Plains | Algus KO | Algus | on a unit | fight, alone | one camera |
| 016 | 00F Mandalia Plains | every enemy beaten, Algus KO | Ramza | on a unit | fight, alone | VS if off screen |
| 017 | 00F Mandalia Plains | every enemy beaten | Ramza, Algus | on a unit | **fight** | VS if off screen |
| 01F | 01E Sweegy Woods | before the battle | Algus, Delita, Ramza | on a unit | start | before |
| 020 | 01E Sweegy Woods | every enemy beaten | Ramza | on a unit | fight, alone | one camera |
| 022 | 021 Slums in Dorter | before the battle | Fencer, Knight (placed), Ramza, Algus (placed), Delita (placed) | set | start | before |
| 023 | 021 Slums in Dorter | Delita's turn | Delita, Algus | on a unit | **fight** | VS if off screen |
| 028 | 027 Cellar of Sand Mouse | before the battle | Death Corps Knight, Archer, Soldier, Guard, Ramza | on a unit | start | before |
| 029 | 027 Cellar of Sand Mouse | every enemy beaten | Ramza | on a unit | fight, alone | one camera |
| 02F | 02E Thieves Fort | before the battle | Miluda, Death Corps Priest, Priest, Death Corps Guard, Algus (placed) | on a unit | start | before |
| 030 | 02E Thieves Fort | Miluda at 70 % HP or less, Miluda's turn | Miluda, Algus | on a unit | **fight** | VS if off screen |
| 031 | 02E Thieves Fort | as soon as the one before is over | Delita | on a unit | fight, alone | one camera |
| 032 | 02E Thieves Fort | Miluda KO | Ramza | on a unit | fight, alone | one camera |
| 03E | 03D Lenalia Plateau | before the battle | Miluda, Death Corps Soldier | on a unit | start | before |
| 03F | 03D Lenalia Plateau | Delita's turn | Delita, Miluda | on a unit | **fight** | VS if off screen |
| 040 | 03D Lenalia Plateau | Miluda at 75 % HP or less, Miluda's turn | Miluda | on a unit | fight, alone | one camera |
| 041 | 03D Lenalia Plateau | Ramza's turn | Ramza, Miluda | on a unit | **fight** | VS if off screen |
| 042 | 03D Lenalia Plateau | Miluda at 25 % HP or less, Miluda's turn | Miluda, Ramza | on a unit | **fight** | VS if off screen |
| 043 | 03D Lenalia Plateau | Miluda KO | Miluda, Ramza, Delita | on a unit | **fight** | VS if off screen |
| 047 | 046 Windmill Shed | before the battle | Wiegraf, Ramza | set | start | VS if off screen |
| 048 | 046 Windmill Shed | Delita's turn | Delita, Wiegraf, Ramza | on a unit | **fight** | VS if off screen |
| 049 | 046 Windmill Shed | Wiegraf at 75 % HP or less, Wiegraf's turn | Ramza, Wiegraf | on a unit | **fight** | VS if off screen |
| 04A | 046 Windmill Shed | Ramza's turn | Ramza, Wiegraf | on a unit | **fight** | VS if off screen |
| 04B | 046 Windmill Shed | Wiegraf at 25 % HP or less | Wiegraf, Ramza | on a unit | **fight** | VS if off screen |
| 04F | 04E Fort Zeakden | before the battle | Golagros (placed), Zalbag, Ramza (placed), Delita (placed), Teta (placed), Algus, Hokuten Knight (placed) | set | start |  |
| 050 | 04E Fort Zeakden | Ramza's turn | Ramza, Algus | on a unit | **fight** | VS if off screen |
| 051 | 04E Fort Zeakden | Algus's turn | Algus, Ramza | on a unit | **fight** | VS if off screen |
| 052 | 04E Fort Zeakden | Ramza's turn | Ramza, Algus | on a unit | **fight** | VS if off screen |
| 053 | 04E Fort Zeakden | Algus's turn | Algus, Ramza | on a unit | **fight** | VS if off screen |
| 054 | 04E Fort Zeakden | Algus's turn | Algus, Ramza | on a unit | **fight** | VS if off screen |
| 055 | 04E Fort Zeakden | Delita's turn | Delita | on a unit | fight, alone | VS if off screen |
| 056 | 04E Fort Zeakden | Algus's turn | Algus, Delita | on a unit | **fight** | VS if off screen |
| 057 | 04E Fort Zeakden | Delita at 50 % HP or less, Ramza's turn | Ramza, Delita | on a unit | **fight** | VS if off screen |
| 058 | 04E Fort Zeakden | Algus KO | Algus | on a unit | fight, alone | one camera |

## Chapter 2

| Event | Battle | When | Speakers | Camera | Positions | TI |
|---|---|---|---|---|---|---|
| 077 | 076 Dorter Trade City | before the battle | Knight, Mercenary, Gafgarion (placed), Agrias (placed) | set | start |  |
| 078 | 076 Dorter Trade City | every enemy beaten | Agrias, Gafgarion, Ramza | on a unit | **fight** |  |
| 07A | 079 Araguay Woods | before the battle | Black Goblin, Chocobo, Goblin, Agrias (placed), Gafgarion (placed), Ramza | on a unit | start |  |
| 07B | 079 Araguay Woods | as soon as the one before is over | Ramza, Gafgarion, Agrias | set | **fight** |  |
| 07C | 079 Araguay Woods | as soon as the one before is over | Ramza, Gafgarion, Agrias | set | **fight** |  |
| 07D | 079 Araguay Woods | Chocobo KO | Chocobo | on a unit | fight, alone |  |
| 07E | 079 Araguay Woods | Chocobo KO | Chocobo, Ramza | on a unit | **fight** |  |
| 07F | 079 Araguay Woods | every enemy beaten | Chocobo, Ramza, Gafgarion | on a unit | **fight** |  |
| 081 | 080 Zirekile Falls | before the battle | Hokuten Knight, Delita (placed), Agrias (placed), Ovelia (placed), Gafgarion (placed), Ramza | on a unit | start |  |
| 082 | 080 Zirekile Falls | Agrias's turn | Agrias, Gafgarion | on a unit | **fight** |  |
| 083 | 080 Zirekile Falls | Ramza's turn | Ramza, Delita, Gafgarion | on a unit | **fight** |  |
| 084 | 080 Zirekile Falls | Ovelia's turn | Ovelia, Delita | on a unit | **fight** |  |
| 085 | 080 Zirekile Falls | Ovelia KO | Ovelia, Ramza, Agrias | on a unit | **fight** |  |
| 086 | 080 Zirekile Falls | Ramza's turn | Ramza, Gafgarion | on a unit | **fight** |  |
| 087 | 080 Zirekile Falls | Gafgarion at 20 % HP or less | Gafgarion | on a unit | fight, alone |  |
| 08C | 08B Zaland Fort City | before the battle | Fencer (placed), Young man (placed), Agrias (placed), Ramza | on a unit | start |  |
| 08D | 08B Zaland Fort City | as soon as the one before is over | Ramza | set | fight, alone |  |
| 08E | 08B Zaland Fort City | as soon as the one before is over | Ramza | on a unit | fight, alone |  |
| 08F | 08B Zaland Fort City | Young man KO | Young man | on a unit | fight, alone |  |
| 090 | 08B Zaland Fort City | Young man KO | Young man | on a unit | fight, alone |  |
| 091 | 08B Zaland Fort City | every enemy beaten | Ramza, Young man | on a unit | **fight** |  |
| 097 | 096 Bariaus Hill | before the battle | Rudvich Mercenary, Agrias | set | start |  |
| 098 | 096 Bariaus Hill | every enemy beaten | Ramza, Mustadio | on a unit | **fight** |  |
| 0A2 | 0A1 Zigolis Swamp | before the battle | Ramza, Mustadio | on a unit | start |  |
| 0A3 | 0A1 Zigolis Swamp | every enemy beaten | Ramza, Mustadio | on a unit | **fight** |  |
| 0A7 | 0A6 Slums in Goug | before the battle | Ramza (placed), Man's voice (placed), Mustadio (placed), Besrodio (placed) | set | start |  |
| 0A8 | 0A6 Slums in Goug | every enemy beaten | Mustadio | on a unit | fight, alone |  |
| 0B0 | 0AF Bariaus Valley | before the battle | Man's voice (placed), Ramza | on a unit | start |  |
| 0B1 | 0AF Bariaus Valley | Agrias's turn | Agrias, Ramza | on a unit | **fight** |  |
| 0B2 | 0AF Bariaus Valley | Agrias KO | Agrias | on a unit | fight, alone |  |
| 0B3 | 0AF Bariaus Valley | every enemy beaten | Ramza, Agrias | on a unit | **fight** |  |
| 0B5 | 0B4 Golgorand Execution Site | before the battle | Executioner, Knight of Lionel troop (placed), Ramza | set | start |  |
| 0B6 | 0B4 Golgorand Execution Site | Agrias at 60 % HP or less, Agrias's turn | Agrias, Executioner | on a unit | **fight** |  |
| 0B7 | 0B4 Golgorand Execution Site | Executioner's turn | Executioner, Ramza | on a unit | **fight** |  |
| 0B8 | 0B4 Golgorand Execution Site | Ramza's turn | Ramza, Executioner | on a unit | **fight** |  |
| 0B9 | 0B4 Golgorand Execution Site | Executioner's turn | Executioner, Ramza | on a unit | **fight** |  |
| 0BA | 0B4 Golgorand Execution Site | Agrias's turn | Agrias, Executioner, Ramza | on a unit | **fight** |  |
| 0BB | 0B4 Golgorand Execution Site | Executioner at 20 % HP or less | Executioner | on a unit | fight, alone |  |
| 0BC | 0B4 Golgorand Execution Site | every enemy beaten | Ramza | on a unit | fight, alone |  |
| 0C0 | 0BF Gate of Lionel Castle | before the battle | Ramza (placed), Gafgarion (placed) | set | start |  |
| 0C1 | 0BF Gate of Lionel Castle | Ramza on tile 7,11 | Ramza | on a unit | fight, alone |  |
| 0C2 | 0BF Gate of Lionel Castle | Gafgarion KO | Gafgarion, Ramza | on a unit | **fight** |  |
| 0C3 | 0BF Gate of Lionel Castle | every enemy beaten | Ramza | on a unit | fight, alone |  |
| 0C5 | 0C4 Inside of Lionel Castle | before the battle | Draclau, Ramza (placed), Tainted King, Queklain (placed) | set | start |  |
| 0C6 | 0C4 Inside of Lionel Castle | Ramza at 50 % HP or less, Ramza's turn | Ramza, Tainted King, Queklain | on a unit | **fight** |  |
| 0C7 | 0C4 Inside of Lionel Castle | Tainted King, Queklain KO | Tainted King, Queklain | on a unit | fight, alone |  |

## Chapter 3

| Event | Battle | When | Speakers | Camera | Positions | TI |
|---|---|---|---|---|---|---|
| 0CD | 0CC Goland Coal City | before the battle | Roar (placed), Olan (placed), Thief (placed), Ramza | on a unit | start |  |
| 0CE | 0CC Goland Coal City | Olan KO | Olan | on a unit | fight, alone |  |
| 0E2 | 0E1 Back Gate of Lesalia Castle | before the battle | Alma, Ramza (placed), Man's voice (placed) | set | start |  |
| 0E3 | 0E1 Back Gate of Lesalia Castle | Man's voice at 70 % HP or less, Man's voice's turn | Man's voice, Ramza | on a unit | **fight** |  |
| 0E4 | 0E1 Back Gate of Lesalia Castle | Alma's turn | Alma, Ramza | on a unit | **fight** |  |
| 0E5 | 0E1 Back Gate of Lesalia Castle | Man's voice at 20 % HP or less | Man's voice | on a unit | fight, alone |  |
| 0EB | 0EA Underground Book Storage, Second Floor | before the battle | Izlude (placed), Shrine Knight Wizard, Ramza | on a unit | start |  |
| 0EC | 0EA Underground Book Storage, Second Floor | every enemy beaten | Izlude (placed), Ramza | on a unit | **fight, partly** |  |
| 0EE | 0ED Underground Book Storage, Third Floor | before the battle | Izlude, Ramza | on a unit | start |  |
| 0EF | 0ED Underground Book Storage, Third Floor | Izlude at 80 % HP or less, Izlude's turn | Izlude, Ramza | on a unit | **fight** |  |
| 0F0 | 0ED Underground Book Storage, Third Floor | Ramza's turn | Ramza, Izlude | on a unit | **fight** |  |
| 0F1 | 0ED Underground Book Storage, Third Floor | Izlude at 20 % HP or less | Izlude, Ramza | on a unit | **fight** |  |
| 0F3 | 0F2 Underground Book Storage, First Floor | before the battle | Alma, Wiegraf (placed), Izlude | set | start |  |
| 0F4 | 0F2 Underground Book Storage, First Floor | Wiegraf's turn | Wiegraf | on a unit | fight, alone |  |
| 0F5 | 0F2 Underground Book Storage, First Floor | Ramza's turn | Ramza, Wiegraf | on a unit | **fight** |  |
| 0F6 | 0F2 Underground Book Storage, First Floor | Wiegraf at 60 % HP or less, Wiegraf's turn | Ramza, Wiegraf | on a unit | **fight** |  |
| 0F7 | 0F2 Underground Book Storage, First Floor | Wiegraf KO | Wiegraf, Ramza | on a unit | **fight** |  |
| 101 | 100 Grog Hill | before the battle | Nanten Deserter, Ramza (placed), Deserter | set | start |  |
| 102 | 100 Grog Hill | every enemy beaten | Ramza | on a unit | fight, alone |  |
| 106 | 105 Yardow Fort City | before the battle | Exotic Wizard, Rafa, Riovanes Ninja (placed) | set | start |  |
| 107 | 105 Yardow Fort City | Ramza's turn | Ramza, Exotic Wizard | on a unit | **fight** |  |
| 108 | 105 Yardow Fort City | Exotic Wizard's turn | Riovanes Ninja, Exotic Wizard, Ramza | on a unit | **fight** |  |
| 109 | 105 Yardow Fort City | Exotic Wizard at 20 % HP or less | Exotic Wizard | on a unit | fight, alone |  |
| 10A | 105 Yardow Fort City | Rafa KO | Rafa, Exotic Wizard | on a unit | **fight** |  |
| 10B | 105 Yardow Fort City | Rafa KO | Rafa | on a unit | fight, alone |  |
| 10C | 105 Yardow Fort City | every enemy beaten | Ramza, Rafa | on a unit | **fight** |  |
| 110 | 10F Yuguo Woods | before the battle | Rafa | set | start |  |
| 111 | 10F Yuguo Woods | every enemy beaten | Ramza | on a unit | fight, alone |  |
| 115 | 114 Gate of Riovanes Castle | before the battle | Rafa, Malak | set | start |  |
| 116 | 114 Gate of Riovanes Castle | Ramza's turn | Ramza, Malak, Rafa | on a unit | **fight** |  |
| 117 | 114 Gate of Riovanes Castle | Malak at 40 % HP or less | Malak, Rafa | on a unit | **fight** |  |
| 118 | 114 Gate of Riovanes Castle | Rafa at 40 % HP or less | Rafa, Malak | on a unit | **fight** |  |
| 119 | 114 Gate of Riovanes Castle | every enemy beaten | Riovanes Knight (placed), Ramza | on a unit | **fight, partly** |  |
| 11D | 11C Inside of Riovanes Castle | before the battle | Ramza (placed), Wiegraf | set | start |  |
| 11E | 11C Inside of Riovanes Castle | Wiegraf at 75 % HP or less, Ramza's turn | Ramza, Wiegraf | on a unit | **fight** |  |
| 11F | 11C Inside of Riovanes Castle | Wiegraf at 25 % HP or less | Wiegraf, Ramza, Wiegraf (placed), Velius (placed) | on a unit | **fight, partly** |  |
| 120 | 11C Inside of Riovanes Castle | Velius KO | Velius, Ramza | on a unit | **fight** |  |
| 124 | 123 Roof of Riovanes Castle | before the battle | Barinten (placed), Rafa (placed), Malak (placed), Ramza (placed), Man's voice (placed) | set | start |  |
| 125 | 123 Roof of Riovanes Castle | Rafa KO | Rafa, Ramza | on a unit | **fight** |  |
| 126 | 123 Roof of Riovanes Castle | Man's voice at 20 % HP or less | Man's voice, Rafa | on a unit | **fight** |  |

## Chapter 4

| Event | Battle | When | Speakers | Camera | Positions | TI |
|---|---|---|---|---|---|---|
| 12E | 12D Underground Book Storage, Fourth Floor | before the battle | Rofel, Shrine Knight, Ramza | set | start |  |
| 12F | 12D Underground Book Storage, Fourth Floor | every enemy beaten | Rofel (placed), Ramza | on a unit | **fight, partly** |  |
| 131 | 130 Underground Book Storage, Fifth Floor | before the battle | Rofel | set | start |  |
| 132 | 130 Underground Book Storage, Fifth Floor | Rofel at 80 % HP or less, Ramza's turn | Ramza, Rofel | on a unit | **fight** |  |
| 133 | 130 Underground Book Storage, Fifth Floor | Rofel KO | Rofel | on a unit | fight, alone |  |
| 137 | 136 Murond Death City | before the battle | Kletian | set | start |  |
| 138 | 136 Murond Death City | Kletian at 70 % HP or less, Ramza's turn | Ramza, Kletian | on a unit | **fight** |  |
| 139 | 136 Murond Death City | Kletian KO | Kletian, Ramza | on a unit | **fight** |  |
| 13B | 13A Lost Sacred Precincts | before the battle | Balk | set | start |  |
| 13C | 13A Lost Sacred Precincts | Balk at 75 % HP or less, Ramza's turn | Ramza, Balk | on a unit | **fight** |  |
| 13D | 13A Lost Sacred Precincts | Balk KO | Balk, Ramza | on a unit | **fight** |  |
| 13F | 13E Graveyard of Airships | before the battle | Vormav, Ramza (placed), Hashmalum (placed) | set | start |  |
| 140 | 13E Graveyard of Airships | Ramza's turn | Ramza, Hashmalum | on a unit | **fight** |  |
| 141 | 13E Graveyard of Airships | Hashmalum KO | Hashmalum, Alma, Ramza, St. Ajora (placed) | on a unit | **fight, partly** |  |
| 143 | 142 Graveyard of Airships | before the battle | St. Ajora, Ramza (placed), Alma (placed), Altima (placed) | set | start |  |
| 144 | 142 Graveyard of Airships | Altima at 10 % HP or less | Altima, Altima | on a unit | **fight** |  |
| 145 | 142 Graveyard of Airships | Altima KO | Altima | on a unit | fight, alone |  |
| 14D | 14C Doguola Pass | before the battle | Nanten Guard | set | start |  |
| 150 | 14F Bervenia Free City | before the battle | Meliadoul, Ramza (placed) | set | start |  |
| 151 | 14F Bervenia Free City | Meliadoul at 80 % HP or less, Ramza's turn | Ramza, Meliadoul | on a unit | **fight** |  |
| 152 | 14F Bervenia Free City | Meliadoul at 50 % HP or less, Meliadoul's turn | Meliadoul | on a unit | fight, alone |  |
| 153 | 14F Bervenia Free City | Meliadoul at 50 % HP or less, Ramza's turn | Ramza, Meliadoul | on a unit | **fight** |  |
| 154 | 14F Bervenia Free City | Meliadoul at 15 % HP or less | Meliadoul | on a unit | fight, alone |  |
| 156 | 155 Finath River | before the battle | Ramza (placed) | set | start |  |
| 15B | 15A Church outside the town | before the battle | Zalmo, Delita, Ramza (placed) | set | start |  |
| 15C | 15A Church outside the town | Zalmo at 75 % HP or less, Zalmo's turn | Zalmo, Delita | on a unit | **fight** |  |
| 15D | 15A Church outside the town | Zalmo at 75 % HP or less, Ramza's turn | Ramza, Zalmo | on a unit | **fight** |  |
| 15E | 15A Church outside the town | Zalmo KO | Zalmo | on a unit | fight, alone |  |
| 162 | 161 Bed Desert | before the battle | Balk, Ramza (placed) | set | start |  |
| 163 | 161 Bed Desert | Balk at 75 % HP or less, Balk's turn | Balk, Ramza | on a unit | **fight** |  |
| 164 | 161 Bed Desert | Balk KO | Balk, Ramza | on a unit | **fight** |  |
| 168 | 167 South Wall of Bethla Garrison | before the battle | Nanten Knight, Ramza (placed) | set | start |  |
| 169 | 167 South Wall of Bethla Garrison | every enemy beaten | Ramza | on a unit | fight, alone |  |
| 16B | 16A North Wall of Bethla Garrison | before the battle | Knight | set | start |  |
| 16C | 16A North Wall of Bethla Garrison | every enemy beaten | Ramza | on a unit | fight, alone |  |
| 170 | 16F In front of Bethla Garrison's Sluice | before the battle | Ramza | set | start |  |
| 171 | 16F In front of Bethla Garrison's Sluice | Ramza on tile 8,7 | Ramza | on a unit | fight, alone |  |
| 172 | 16F In front of Bethla Garrison's Sluice | Ramza on tile 8,7 | Ramza | set | fight, alone |  |
| 173 | 16F In front of Bethla Garrison's Sluice | Ramza on tile 8,2 | Ramza | on a unit | fight, alone |  |
| 174 | 16F In front of Bethla Garrison's Sluice | Ramza on tile 8,2 | Ramza | set | fight, alone |  |
| 17A | 179 Germinas Peak | before the battle | Bandit Boss, Bandit | set | start |  |
| 17D | 17C Poeskas Lake | before the battle | Poeskas Lake Ghost | set | start |  |
| 182 | 181 Gate of Limberry Castle (2) | before the battle | Ramza (placed), Lady's Voice (placed), Lady's Voice (placed) | set | start |  |
| 183 | 181 Gate of Limberry Castle (2) | Lady's Voice at 20 % HP or less | Lady's Voice, Lady's Voice, Ramza | on a unit | **fight** |  |
| 187 | 186 Inside of Limberry Castle | before the battle | Elmdor, Ramza | on a unit | start |  |
| 18A | 186 Inside of Limberry Castle | Elmdor at 10 % HP or less | Elmdor, Ramza | on a unit | **fight** |  |
| 18C | 18B Underground Cemetery of Limberry Castle | before the battle | Ramza (placed), Elmdor, Zarela (placed), Meliadoul (placed) | set | start |  |
| 18D | 18B Underground Cemetery of Limberry Castle | Meliadoul's turn | Meliadoul, Ramza, Zarela | on a unit | **fight** |  |
| 18E | 18B Underground Cemetery of Limberry Castle | Ramza's turn | Meliadoul, Ramza | on a unit | **fight** |  |
| 18F | 18B Underground Cemetery of Limberry Castle | Zarela KO | Zarela | on a unit | fight, alone |  |
| 19B | 18B Underground Cemetery of Limberry Castle | called by another event | Instructor Daravon | set | fight, alone |  |
| 1B4 | 1B3 Inside of Igros Castle | before the battle | Dycedarg (placed), Zalbag, Hokuten Knight (placed), Ramza (placed) | set | start |  |
| 1B5 | 1B3 Inside of Igros Castle | Zalbag's turn | Zalbag, Ramza | on a unit | **fight** |  |
| 1B6 | 1B3 Inside of Igros Castle | Dycedarg's turn | Dycedarg, Zalbag | on a unit | **fight** |  |
| 1B7 | 1B3 Inside of Igros Castle | Dycedarg KO | Dycedarg, Adramelk | on a unit | **fight** |  |
| 1B8 | 1B3 Inside of Igros Castle | Adramelk KO | Adramelk, Ramza | on a unit | **fight** |  |
| 1BC | 1BB St. Murond Temple | before the battle | Shrine Knight Magician, Ramza | on a unit | start |  |
| 1BD | 1BB St. Murond Temple | every enemy beaten | Ramza | on a unit | fight, alone |  |
| 1BF | 1BE Hall of St. Murond Temple | before the battle | Vormav, Ramza (placed), rofel (placed) | set | start |  |
| 1C0 | 1BE Hall of St. Murond Temple | Meliadoul's turn | Meliadoul, Vormav | on a unit | **fight** |  |
| 1C1 | 1BE Hall of St. Murond Temple | Ramza's turn | Ramza, Vormav | on a unit | **fight** |  |
| 1C2 | 1BE Hall of St. Murond Temple | Vormav at 10 % HP or less | Vormav, Ramza | on a unit | **fight** |  |
| 1C4 | 1C3 Chapel of St. Murond Temple | before the battle | Vormav, Ramza (placed) | set | start |  |
| 1C5 | 1C3 Chapel of St. Murond Temple | Ramza's turn | Ramza, Zalbag | on a unit | **fight** |  |
| 1C6 | 1C3 Chapel of St. Murond Temple | Zalbag at 50 % HP or less, Zalbag's turn | Zalbag, Ramza | on a unit | **fight** |  |
| 1C7 | 1C3 Chapel of St. Murond Temple | Zalbag KO | Zalbag, Ramza | on a unit | **fight** |  |
| 05D | 05B NOGIAS | as soon as the one before is over | fixed female monk | set | fight, alone |  |
| 070 | 06F END | before the battle | Elidibs (placed) | set | start |  |
| 071 | 06F END | Elidibs KO | Elidibs | on a unit | fight, alone |  |
| 0DB | 0DA Zarghidas Trade City | before the battle | Flower Girl (placed), Cloud (placed), Town Knave (placed), Ramza (placed) | set | start |  |
| 0DC | 0DA Zarghidas Trade City | Cloud at 80 % HP or less, Cloud's turn | Cloud, Ramza | on a unit | **fight** |  |
| 0DD | 0DA Zarghidas Trade City | Cloud KO | Cloud | on a unit | fight, alone |  |
| 0DE | 0DA Zarghidas Trade City | every enemy beaten | Cloud, Ramza | on a unit | **fight** |  |
| 1DE | 1DD Underground Passage in Goland | before the battle | Schinoeg, Beowulf (placed) | set | start |  |
| 1DF | 1DD Underground Passage in Goland | reis dragon KO | Beowulf | on a unit | fight, alone |  |
| 1E5 | 1E4 Nelveska Temple | before the battle | generic male (placed) | set | start |  |
| 1E6 | 1E4 Nelveska Temple | generic male KO | generic male | on a unit | fight, alone |  |
| 1E7 | 1E4 Nelveska Temple | generic male KO | generic male | on a unit | fight, alone |  |
