# Paradox abilities and Mega Evolutions

## Installing the patch

Back up your current in-game save and source. Extract the ZIP into the directory containing your existing `source` folder, allowing matching files to be replaced. The ZIP is an overlay for the supplied Kleen 2.1 source. Build with your usual Build.cmd. Choose **A** to include the mGBA tests. Keep the new JASC palette files in CRLF format.

Load your normal version 9 in-game save after starting the new ROM. Old emulator save states contain live pointers and are unsafe across builds. Keep your backup if you plan to go back to an older ROM. It cannot recognize newly added IDs.

## Safari and Pokédex

- Releasing an eligible run catch or replacing it with a new catch now sends the outgoing Pokémon to the Safari before its party slot is cleared. Regular Pokémon have 60 slots and legendaries have 25. An empty slot in the corresponding group always accepts the catch. Priority affects replacement only when that group is full. Releases start at zero base priority, finishers keep their level bonus and shinies keep their bonus of 42.
- Eggs, imported hub partners, previously recorded Pokémon and temporary teams remain excluded. The update cannot restore a Pokémon already discarded by an earlier build.
- The Pokédex now keeps the title counters and variant selector off all species detail pages. Fixed leftover icon references, long ability names, four-digit grid numbers, cursor placement on return, scrolling past the final row and cycling through sparse seen entries. Viewing a different form or evolution no longer borrows the party member's custom data.
- Checked all 34 static lists and their membership masks, the nine National orders, every ability label, 851 move labels and the names and learnsets of 1,520 species and forms. In mGBA, checked Articuno and Great Tusk across the detail pages, entry 29 on return and the National grid through 1025. These are sample visual checks. The list and text checks run automatically.

## What changed in battle

- Protosynthesis checks actual sunlight and Quark Drive checks actual Electric Terrain. Personal weather or terrain from custom move abilities cannot activate them. Airborne users qualify for Quark Drive. Cloud Nine and Air Lock suppress sun activation.
- Each ability takes a snapshot of the highest staged stat when it activates. Ties resolve in Attack, Defense, Sp. Atk, Sp. Def, Speed order. The modifier is 1.5× for Speed and 1.3× otherwise. Defensive boosts now modify the defending stat.
- Field activation takes precedence over Booster Energy. The item can take over when the field expires, is replaced, or is cleared. Its boost stays until switching out. Scripted consumption uses the standard held-item removal path. Preview calculations cannot spend the item.
- Fixed Defog checking and clearing terrain in the same step, the evasiveness drop through Substitute, terrain replacement and removal leaving stale Mimicry types, and Steel Roller checking whether the target was grounded. Checked the move effect table and animation pointers in the compiled release. The behavioral review focused on these paths and Mega Evolution.

## Mega Evolution

The 49 entries use 45 stones. The two Meowstic forms share one set of graphics. The bag, shop price logic, battle check and trainer stone limits recognize the new IDs. Runs require Mega Evolution and a matching species in the current Dex. Eligible offensive trainer sets with an interchangeable held item have a 50% chance of receiving a matching new stone when the team still has room for one. Existing base learnsets and tutor lists carry over to Mega forms.

- **Floette** — Use Floettite on Red Flower Floette to change it to Eternal Flower. Give Eternal Flower Floette the stone to hold. Using the stone on it again outside battle reverses the flower change. This is a local way to obtain the required form.
- **Zygarde** — Give Zygardite to a Power Construct form and let it become Complete. Mega Evolution then changes Core Enforcer to Nihil Light in battle. The original slot and its remaining PP are shared. Nihil Light uses the Core Enforcer animation and hits both enemies through Fairy immunity and defensive and evasiveness stages.
- **Swirling Blade** — The uploaded revised data provides the implemented Steel attack with 70 power, 100 accuracy, 15 PP, high critical-hit ratio, slicing and contact. It uses the Sacred Sword animation. Honedge learns it at level 26, Doublade at 26 and 38, and Aegislash at 1. Eleven tutor lists include it. Other revised-mode balance and team changes were left out.
- **New abilities** — Dragonize converts Normal moves to Dragon with 20% more power. Fire Mane boosts Fire moves by 50%. Eelevate combines Levitate and Beast Boost. Piercing Drill lets contact moves bypass ordinary protection. Spicy Spray burns attackers that damage the holder, including at range, subject to burn immunity. Aura Guard halves contact damage. Special Order raises Sp. Atk on entry. Mega Absol Z uses Super Luck as its innate to avoid duplicating Sharpness.

## Art and data sources

The supplied [expansion-dev snapshot](https://github.com/Pokabbie/pokeemerald-rogue/tree/853b671b39d9ef371e97c8de0c954a6e6ec10a60) contains all stone graphics and 34 sets of front and back sprites, palettes, and normal and shiny icons for 35 forms. The project keeps its original icon system and uses separate shiny tiles in the party, Dex information and level-up display for supported forms. The single-frame front sprites use frame zero. No dedicated overworld sprites for these Megas were present. Every new form maps to the existing follower for its corresponding species.

For 14 forms the archive only provides IDs and stones. Their stats, typing, weight and abilities use [Pokémon Showdown species data](https://github.com/smogon/pokemon-showdown/blob/master/data/pokedex.ts). [Move data](https://github.com/smogon/pokemon-showdown/blob/master/data/moves.ts) informed Nihil Light. The last column identifies the actual art in this build. Earlier Mega means the existing non-Z Mega artwork. Base means the corresponding existing form, including Complete Zygarde.

| ID | Form | Stone | Typing | Main ability | Innate | Battle art |
| --- | --- | --- | --- | --- | --- | --- |
| 1526 | Clefable Mega | Clefablite | Fairy/Flying | Magic Bounce | Misty Surge | expansion-dev |
| 1527 | Victreebel Mega | Victreebelite | Grass/Poison | Innards Out | Triage | expansion-dev |
| 1528 | Starmie Mega | Starminite | Water/Psychic | Huge Power | Dazzling | expansion-dev |
| 1529 | Dragonite Mega | Dragoninite | Dragon/Flying | Multiscale | Gale Wings | expansion-dev |
| 1530 | Meganium Mega | Meganiumite | Grass/Fairy | Mega Sol | Triage | expansion-dev |
| 1531 | Feraligatr Mega | Feraligite | Water/Dragon | Dragonize | Strong Jaw | expansion-dev |
| 1532 | Skarmory Mega | Skarmorite | Steel/Flying | Stalwart | Rough Skin | expansion-dev |
| 1533 | Froslass Mega | Froslassite | Ice/Ghost | Snow Warning | Infiltrator | expansion-dev |
| 1534 | Emboar Mega | Emboarite | Fire/Fighting | Mold Breaker | Rock Head | expansion-dev |
| 1535 | Excadrill Mega | Excadrite | Ground/Steel | Piercing Drill | Sand Veil | expansion-dev |
| 1536 | Scolipede Mega | Scolipite | Bug/Poison | Shell Armor | Swift Swim | expansion-dev |
| 1537 | Scrafty Mega | Scraftinite | Dark/Fighting | Intimidate | Infiltrator | expansion-dev |
| 1538 | Eelektross Mega | Eelektrossite | Electric | Eelevate | Transistor | expansion-dev |
| 1539 | Chandelure Mega | Chandelurite | Ghost/Fire | Infiltrator | Tinted Lens | expansion-dev |
| 1540 | Chesnaught Mega | Chesnaughtite | Grass/Fighting | Bulletproof | Iron Barbs | expansion-dev |
| 1541 | Delphox Mega | Delphoxite | Fire/Psychic | Levitate | Chlorophyll | expansion-dev |
| 1542 | Greninja Mega | Greninjite | Water/Dark | Protean | Infiltrator | expansion-dev |
| 1543 | Pyroar Mega | Pyroarite | Fire/Normal | Fire Mane | Intimidate | expansion-dev |
| 1544 | Malamar Mega | Malamarite | Dark/Psychic | Contrary | Simple | expansion-dev |
| 1545 | Dragalge Mega | Dragalgite | Poison/Dragon | Regenerator | Stakeout | expansion-dev |
| 1546 | Hawlucha Mega | Hawluchanite | Fighting/Flying | No Guard | Electric Surge | expansion-dev |
| 1547 | Floette Mega | Floettite | Fairy | Fairy Aura | Triage | expansion-dev |
| 1548 | Barbaracle Mega | Barbaracite | Rock/Fighting | Tough Claws | Storm Drain | expansion-dev |
| 1549 | Zygarde Mega | Zygardite | Dragon/Ground | Aura Break | Inner Focus | Base |
| 1550 | Drampa Mega | Drampanite | Normal/Dragon | Berserk | Dragons Maw | expansion-dev |
| 1551 | Falinks Mega | Falinksite | Fighting | Defiant | Simple | expansion-dev |
| 1552 | Heatran Mega | Heatranite | Fire/Steel | Water Compaction | White Smoke | Base |
| 1553 | Darkrai Mega | Darkranite | Dark | Bad Dreams | Infiltrator | Base |
| 1554 | Zeraora Mega | Zeraorite | Electric | Volt Absorb | Surge Surfer | Base |
| 1555 | Raichu Mega X | Raichunite X | Electric | Electric Surge | Quick Feet | expansion-dev |
| 1556 | Raichu Mega Y | Raichunite Y | Electric | No Guard | Quick Feet | expansion-dev |
| 1557 | Chimecho Mega | Chimechite | Psychic/Steel | Levitate | Magic Bounce | expansion-dev |
| 1558 | Absol Mega Z | Absolite Z | Dark/Ghost | Sharpness | Super Luck | Earlier Mega |
| 1559 | Staraptor Mega | Staraptite | Fighting/Flying | Contrary | Aerilate | expansion-dev |
| 1560 | Garchomp Mega Z | Garchompite Z | Dragon | Levitate | Battle Armor | Earlier Mega |
| 1561 | Lucario Mega Z | Lucarionite Z | Fighting/Steel | Aura Guard | Iron Fist | Earlier Mega |
| 1562 | Golurk Mega | Golurkite | Ground/Ghost | Unseen Fist | Scrappy | expansion-dev |
| 1563 | Meowstic Male Mega | Meowsticite | Psychic | Trace | Synchronize | expansion-dev |
| 1564 | Meowstic Female Mega | Meowsticite | Psychic | Trace | Synchronize | expansion-dev |
| 1565 | Crabominable Mega | Crabominite | Fighting/Ice | Iron Fist | Refrigerate | expansion-dev |
| 1566 | Golisopod Mega | Golisopite | Bug/Steel | Tough Claws | Regenerator | Base |
| 1567 | Magearna Mega | Magearnite | Steel/Fairy | Soul-Heart | Battle Armor | Base |
| 1568 | Magearna Original Color Mega | Magearnite | Steel/Fairy | Soul-Heart | Battle Armor | Base |
| 1569 | Scovillain Mega | Scovillainite | Grass/Fire | Spicy Spray | Solar Power | expansion-dev |
| 1570 | Baxcalibur Mega | Baxcalibrite | Dragon/Ice | Thermal Exchange | Own Tempo | Base |
| 1571 | Tatsugiri Curly Mega | Tatsugirinite | Dragon/Water | Special Order | Shell Armor | Base |
| 1572 | Tatsugiri Droopy Mega | Tatsugirinite | Dragon/Water | Special Order | Shell Armor | Base |
| 1573 | Tatsugiri Stretchy Mega | Tatsugirinite | Dragon/Water | Special Order | Shell Armor | Base |
| 1574 | Glimmora Mega | Glimmoranite | Rock/Poison | Adaptability | Poison Touch | expansion-dev |

## Verification and save format

- Release build uses 30,582,484 bytes of ROM and 258,702 bytes of EWRAM. ROM is 91.14% full and EWRAM is 98.69% full.
- The 1,412 mGBA tests include two Safari release tests, 13 Booster Energy and terrain tests and 14 Mega and move tests. The 49 evolution paths are parameters of one test. The eight Python suites run compiled ARM functions. To run focused cases use `make -j8 check TESTS='Booster Energy'` and `make -j8 check TESTS='ZA Mega'` separately.
- Verified 434 compiled battle effect dispatch entries and the pointers for all 851 ordinary moves. This checks table alignment and destinations. Automated tests do not cover every interaction or rendered frame.
- Preserved existing species, item, ability and ordinary move IDs. Species 1525 remains Kyurem Complete. Added species 1526–1574, items 1028–1072 and moves 850–851. Battle-only Z and Max indexes follow the expanded ordinary move table. Saved Pokémon remain 60 bytes boxed and 72 bytes in the party.
- The old 191-byte Pokédex arrays stay in place. Additional flags use 132 bytes of reserved space including alignment. The run's existing 128 form-item bits keep their original indices. New stone availability is computed directly. The battle-only state uses existing padding.
- Compared 12 compiled structure sizes and 253 prior member locations. Only the unused world padding moved. In emulated flash, the original ROM wrote two version 9 slots with a full 450-Pokémon PC. The new ROM loaded the fixture and verified party, storage, bag, settings and hub records. It saved and reloaded all 49 new shiny flags alongside Kyurem Complete. No personal save was available for testing.
