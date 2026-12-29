# Emerald Rogue · Kleen source reference

[Overview](Kleen-Overview.md) · **154 searchable topics** · **8,309 source and configuration lines** · **3,225 lines shared by multiple topics**

This is a guide to the current behavior, including the earlier custom work that survived. Each entry describes one feature or a related group of fixes. Repeated attempts to solve the same issue appear once.

## Find a change in VS Code

1. Open `~/emeraldrogue-dual/source/` in WSL. Press **Ctrl+Shift+F** and paste the keyword from a heading, for example `RIDE_WARP`. Use an ordinary text search.
2. Exclude `docs/**` if you only want the implementation and tests. Include `src/**, include/**, data/**, gflib/**` to narrow the results to the game. Clear those filters to see scripts, tools and tests too.
3. For a direct jump, press **Ctrl+P** and paste one of the `path:line` locations under the entry. Line numbers refer to the supplied source. The comments stay with their code after later edits.

In `src/rogue_ridemon.c`, the existing function definition now reads

```c
void Rogue_GetOnOffRideMon(u8 whistleType, bool8 forWarp)  /* RIDE_WARP REGISTERED_WHISTLE */
```

Either keyword finds this line. The same convention connects `ABSOLUTE_ZERO_ATTACK` and `ROAR_OF_TIME_ATTACK` to `MOVE_ORDER_SPEED` in `src/battle_main.c`. The comments have no runtime function. New comments use the normal syntax of each file. An existing comment can carry the words in brackets.

**How to read an entry.** The listed locations are starting points. Searching the heading keyword reveals the other marked definitions, callers, data, scripts and tests. A comment on a function, branch or table entry covers the relevant block. Some locations are shared engine code. A test location identifies a scenario to read or run, without asserting a passing result.

## Scope of the comparison

| Evidence | What it establishes |
| --- | --- |
| First saved Kleen import, `4b4f78bdb` | The title strings in `src/data/rogue_strings.h` identify the expansion as **EX v2.0.1a**. The import already contains custom work. |
| Uploaded `source.tar.gz` | The title is **2.1.1 Kleen**, the save layout is **v9**, and the five files from the Ride Warp and Whistle update match. This is the source annotated here. |
| Supplied expansion-dev archive, `853b671` | A later **2.2.1** reference for mechanics, data and comparisons. |
| Supplied rebalance-expansion archive, `8a00e2e` | A later **2.2.0** reference. Agreement across the two references helps identify differences worth examining. |

The reconstructed history starts with an imported fork. It cannot establish which July 2024 upstream commit immediately preceded that import. A difference from the later branches alone cannot establish authorship. The guide distinguishes earlier behavior, changes visible since the import and expectations recorded by tests. It does not count every inherited Emerald or expansion feature as new.

**Things already in the first copy** include the custom stat and type fields, expanded Dynamic Mon choices, the rarity distribution, the Illusion damage bonus, Legend Plate, the roaming ownership check, mounted L/R controls, the Gooey script restoration, the Mega sprite argument, 14 visible PC boxes and the 60 + 25 Safari split. Several now use different storage or broader logic.

## Contents

| Topic | Entries | A useful first search |
| --- | --- | --- |
| [Abilities and turn order](#abilities-and-turn-order) | 21 | `DUAL_ABILITY_LOGIC` |
| [Signature moves and new forms](#signature-moves-and-new-forms) | 22 | `COMPLETE_KYUREM` |
| [Battle rules, scripts and items](#battle-rules-scripts-and-items) | 29 | `SHELL_BELL_HEALING` |
| [Encounters, catches and returning home](#encounters-catches-and-returning-home) | 18 | `DYNAMIC_MON_POOLS` |
| [Trainers, rewards and menus](#trainers-rewards-and-menus) | 16 | `BATTLE_OVERVIEW_MENU` |
| [Battle graphics and animations](#battle-graphics-and-animations) | 10 | `IDLE_PLAYBACK` |
| [Overworld, riding and field resources](#overworld-riding-and-field-resources) | 15 | `RIDE_WARP` |
| [Data, saves and retired systems](#data-saves-and-retired-systems) | 11 | `FOUR_SAVE_BLOCKS` |
| [Debugging, maintenance and tests](#debugging-maintenance-and-tests) | 12 | `ANIMATION_LAB_CONTROLS` |

**Tables and lookups**  ·  [Dynamic Mons and Uniques](#dynamic-mons-and-uniques)  ·  [Move data comparison](#move-data-comparison)  ·  [Mega roster and mastery rewards](#mega-roster-and-mastery-rewards)  ·  [Idle registration index](#idle-registration-index)  ·  [Data files and checks](#data-files-and-checks)

## Abilities and turn order

**Check in game**  Try the same trigger with only the primary, only the innate, both and neither. Repeat with suppression, capped stages and two living opponents. Compare the popup with the actual stat change.

### Two ability slots · `DUAL_ABILITY_LOGIC`

Both sides resolve a primary ability and an active innate. Identical results count once. Checks for presence can read either slot, while effects that run scripts process a specific slot and preserve the primary. A form change can change the species default. Some older checks still query only the primary.

A saved Pokémon has an individual activation bit. The battle copy receives the active ID in the 16-bit field at byte 70. This distinction matters when the global option is switched off mid-session.

**Source**  `src/battle_util.c:4544` · `src/battle_script_commands.c:1241` · `src/pokemon.c:1939`  
**Checks**  `test/daycare_rogue.c:207` · `test/move_preview.c:61`

### Species and form assignments · `INNATE_ASSIGNMENTS`

The fixed table provides a separate choice for each listed form. Hisuian Sneasel and Sneasler have Libero, Volcarona has Mega Sol and the Charmander family uses Turboblaze. Ordinary stored unlocks for that family follow the new default. Explicit custom choices survive.

**Source**  `src/data/rogue/species_innates.h:1` · `src/pokemon.c:2658` · `src/development.c:507`  
**Checks**  `test/custom_catch.c:43` · `test/development.c:380`

### Permanent Innate Patch · `PERMANENT_INNATE`

Item 37 opens a confirmation. It checks the recipient again before committing and rejects Eggs, redundant choices and already active slots. Cancelling leaves the item and individual flag alone. A permanent unlock follows the original partner home.

**Source**  `src/party_menu.c:5169` · `src/pokemon.c:1996` · `src/data/items.h:990`  
**Checks**  `test/daycare_rogue.c:147` · `test/move_preview.c:24`

### Temporary global activation · `GLOBAL_INNATES`

Options → Cheats → All Innates exposes eligible locked traits on both teams. Turning it off restores individual locks. A global activation must never spend a Patch or stamp a trainer’s Pokémon as permanently unlocked.

**Source**  `src/option_menu.c:285` · `src/pokemon.c:1957` · `src/new_game.c:101`  
**Checks**  `test/move_preview.c:44`

### Unsafe secondary abilities · `INNATE_SUBSTITUTIONS`

The resolver makes deterministic substitutions without extra random rolls. Trace becomes Illuminate, Receiver becomes Tangling Hair, Power of Alchemy becomes Beast Boost and Neutralizing Gas becomes Pastel Veil. Identity and sleep abilities have dedicated replacements too.

The remaining mappings are Wandering Spirit → Perish Body, Multitype → Reckless, Illusion → Analytic, Imposter → Infiltrator and Comatose → Corrosion. Out-of-range IDs return no ability. The gift roller skips unsafe candidates instead of treating a replacement as a rolled prize.

**Source**  `include/innate.h:11` · `src/rogue_gifts.c:696` · `src/pokemon.c:1944`  
**Checks**  `test/test_runner_battle.c:1645` · `tools/test_dual_abilities.py:560`

### Suppression and ability bypass · `TRAIT_SUPPRESSION`

A temporary suppression can hide a trait without clearing its stored ID. Mold Breaker and equivalent effects consult the current attacker and the ability’s bypass rules. Persistent suppression still applies when the move finishes. Foreseen Path has an explicit exemption.

**Source**  `src/battle_util.c:6748` · `src/battle_ai_util.c:708` · `src/battle_script_commands.c:7484`  
**Checks**  `test/battle/move_effect/core_enforcer.c:5` · `tools/test_dual_abilities.py:1229`

### Competing switch-in effects · `ENTRY_TRAITS`

The engine finishes a queued entry script before advancing to the next battler. Ranked setters select one weather and one terrain per holder. Special climates take priority and a tie favors the primary. An extra reaction needs enough room on both script stacks.

**Source**  `src/battle_util.c:1339` · `src/battle_script_commands.c:5987` · `src/battle_main.c:3698`  
**Checks**  `tools/test_dual_abilities.py:420`

### Correct ability name · `TRIGGERED_ABILITY_NAME`

The battle controller carries the triggering ID through delayed text and popups. A secondary Libero activation should display Libero even when the main slot is Inner Focus. Looking up an Illusion name must leave the pending identity intact.

**Source**  `src/battle_controllers.c:1107` · `src/battle_script_commands.c:2944` · `src/battle_util.c:4544`

### Contrary, Simple and actual stage changes · `STAT_STAGE_RULES`

Contrary determines direction and Simple scales magnitude. Stat caps limit the result before other battlers copy it. Arrows and failure messages follow the final direction. Reflection sends the original amount so the recipient scales it once.

**Source**  `src/battle_script_commands.c:11982` · `src/battle_ai_main.c:1190` · `src/battle_ai_util.c:1059`  
**Checks**  `test/battle/ability/stat_protection.inc.c:3`

### Spectral Thief timing · `SPECTRAL_THIEF_TIMING`

The hit path performs its accuracy check and transfers eligible positive stages before calculating damage. Check one boosted foe and one missed attack. The user must not gain stages for the miss.

**Source**  `src/battle_script_commands.c:9436` · `data/battle_scripts_1.s:2015` · `src/data/battle_moves.h:11584`  
**Checks**  `test/battle/ability/stat_protection.inc.c:109`

### Defiant and Competitive · `DROP_REACTIONS`

Opponent-caused losses may activate both traits. The event is consumed before running the reaction so its own changes cannot retrigger it. Weak Armor is self-inflicted. A stat at its ceiling does not prevent the other stat from reacting.

**Source**  `src/battle_util.c:1352` · `data/battle_scripts_1.s:2020` · `src/battle_script_commands.c:11990`  
**Checks**  `test/battle/parting_shot_traits.c:7` · `test/battle/hold_effect/white_herb.c:170`

### Copying gains through the end of the turn · `OPPORTUNIST_COPY`

Each eligible opposing copy resolves before turn cleanup. Speed Boost can feed both opposing allies. Gains from allies, a stat already at its cap and another Opportunist copy do not start a chain. Haze permits later gains again. Mirror Herb also uses the actual increase.

For a boundary check, give a foe +5 Speed before a two-stage gain. A neutral copier should receive only the one stage the foe actually gained.

**Source**  `src/battle_script_commands.c:6011` · `src/battle_main.c:238` · `src/battle_util.c:6361`  
**Checks**  `test/battle/ability/opportunist.c:4` · `test/battle/parting_shot_traits.c:87`

### Protosynthesis and Quark Drive · `PARADOX_BOOSTS`

Real sunlight or Electric Terrain activates the corresponding ability. Airborne holders can use Quark Drive. The highest staged stat is chosen once, breaking ties in Attack, Defense, Sp. Atk, Sp. Def, Speed order. Speed gains 50% and another stat gains 30%. Defense boosts affect the defender.

**Source**  `src/battle_util.c:4397` · `src/battle_script_commands.c:17614` · `data/battle_scripts_1.s:7282`  
**Checks**  `test/battle/ability/protosynthesis.c:4` · `test/battle/ability/quark_drive.c:4`

### Booster Energy handoff · `BOOSTER_HANDOFF`

A matching field takes priority, including activation by a slower entrant. When that field ends, changes or is suppressed, an eligible item can take over until switch-out. Calculations for a preview must never consume the held item.

**Source**  `src/battle_util.c:4417` · `data/battle_scripts_1.s:9246` · `src/battle_script_commands.c:17614`  
**Checks**  `test/battle/hold_effect/booster_energy.c:6`

### Move-local sun · `PERSONAL_SUN`

Mega Sol, Turboblaze and Trinity Core can give the user sun-dependent move effects. Solar attacks and the Ice Burn shortcut use this path. It leaves the real weather, the partner’s conditions and field-driven abilities alone.

**Source**  `src/battle_util.c:6948` · `src/battle_script_commands.c:1511` · `src/battle_ai_util.c:301`  
**Checks**  `test/battle/kleen.c:114` · `test/battle/form_change/za_mega.c:18`

### Move-local Electric Terrain · `PERSONAL_TERRAIN`

Teravolt and Trinity Core can power the holder’s attacks even when airborne. Terrain Pulse and Psyblade use the attacker’s context. Rising Voltage checks the victim separately. The personal effect does not ground the user or give the team field-wide sleep protection.

**Source**  `src/battle_util.c:6960` · `src/battle_script_commands.c:14481` · `src/battle_ai_util.c:303`  
**Checks**  `test/battle/kleen.c:114`

### Thermal Mastery · `THERMAL_ACCURACY`

White and Complete Kyurem have this innate. Fire and Ice attacks skip the ordinary accuracy roll. Protect, semi-invulnerability and the special one-hit KO rules still apply. The AI checks the same exception.

**Source**  `src/battle_ai_util.c:302` · `src/battle_script_commands.c:1883` · `src/data/text/abilities.h:630`

### Dialga’s Foreseen Path · `FORESEEN_ACCURACY`

Dialga and its Origin form have Foreseen Path with Dazzling as the species innate. The holder avoids allied attacks. Its side bypasses ordinary accuracy against a target with a pending move. Each foe is checked independently in the live queue. Gas, move bypass and ability transfers cannot remove this protection.

**Source**  `src/battle_util.c:967` · `src/battle_script_commands.c:1799` · `src/battle_ai_util.c:304`  
**Checks**  `tools/test_dialga.py:3`

### Order comparisons · `MOVE_ORDER_SPEED`

Roar of Time compares at 150% Speed and Absolute Zero at 120%. The actual stat and stages are unchanged. Converted moves use their own priority. The sorter also resolves tied battler IDs consistently when the same draw is examined in reverse.

Example with no priority differences or Trick Room. A Speed of 100 compares as 150 with Roar of Time and 120 with Absolute Zero. An ordinary move at 130 falls between them.

**Source**  `src/battle_main.c:4809` · `src/battle_ai_switch_items.c:1575` · `src/battle_ai_util.c:1226`  
**Checks**  `tools/test_dialga.py:74`

### Illusion bonus switch · `ILLUSION_POWER`

The starting fork already rewarded an intact disguise. Options → Tweaks now controls its 30% power bonus on both sides. Disabling the bonus leaves the disguise itself in place. The party summary cannot predict a future disguise break.

**Source**  `src/battle_util.c:9696` · `src/option_menu.c:176` · `src/pokemon_summary_screen.c:3696`  
**Checks**  `test/battle/tweaks.c:72`

### Speed-based Electro Ball · `ELECTRO_BALL_TWEAK`

The default tweak uses 80 power and the user’s Speed and stages as the offensive stat. With the switch off, Sp. Atk is used and the whole-number Speed ratio selects 40, 60, 80, 120 or 150 power. The summary leaves variable power blank without an opponent.

**Source**  `src/battle_util.c:9907` · `src/option_menu.c:177` · `src/pokemon_summary_screen.c:3700`  
**Checks**  `test/battle/tweaks.c:14`

[Back to contents](#contents)

## Signature moves and new forms

**Check in game**  Use a fresh run for encounter rolls. In battle, compare a single target, two targets and a missing far-side battler. Check the user’s PP, item, order and position after a second use.

### Complete form and encounter selection · `COMPLETE_KYUREM`

A selected Kyurem, Black Kyurem or White Kyurem candidate receives a 50% Complete roll when the run is built. That percentage applies only after a Kyurem candidate wins. The room, preview and capture share the result. Complete has 125/155/110/155/110/125 base stats in HP/Atk/Def/SpA/SpD/Spe order and Trinity Core as its primary.

The species constant is `SPECIES_KYUREM_COMPLETE`, decimal 1525 or `0x05F5`. The base stat total is 780. The form has its own battle pictures, palettes, icon and field graphics. Look in `graphics/pokemon/kyurem/` for its asset family.

**Source**  `src/rogue_controller.c:1916` · `src/data/pokemon/species_info/gen_5.h:9131` · `src/data/rogue_pokemon_profiles/gen_5.h:51160`  
**Checks**  `test/za_megas.c:39` · `test/battle/kleen.c:114`

### Black and White Kyurem in the field · `FUSED_KYUREM`

The BW2 filter is applied during legendary selection. The old last-minute battle replacement is gone. Black and White Kyurem and the Therian forms have dedicated field art and palette references. Start a fresh run when testing a change to the pool.

The base form, Black and White are independent entries. The old unused fusion storage removed from the save does not disable their encounters.

**Source**  `src/rogue_controller.c:4500` · `src/rogue_followmon.c:55` · `src/rogue_query.c:819`

### Ice Burn and Freeze Shock · `ICE_CHARGE_MOVES`

Both have 100 accuracy. The charge raises Sp. Atk for Ice Burn or Attack for Freeze Shock. Sun and Electric Terrain respectively let the attack land on the charge turn. A qualifying field shortcut takes precedence over Power Herb, so it leaves the item held.

**Source**  `data/battle_scripts_1.s:1274` · `src/data/battle_moves.h:9678` · `src/battle_script_commands.c:17252`  
**Checks**  `test/battle/kleen.c:109`

### Absolute Zero · `ABSOLUTE_ZERO_ATTACK`

Complete Kyurem learns this 100-power, 10-PP Ice attack at level 40. It is non-contact, hits both foes and chooses physical only when Attack is higher. It reaches semi-invulnerable targets, bypasses accuracy and screens, then removes applicable guards and screens. Its ice script has separate art and impact logic.

A tie in the offensive stats selects special. Its 120% Speed comparison applies to this action only. Test a physical set, an equal-stat set, an intact screen and a protected partner.

**Source**  `src/data/battle_moves.h:14761` · `src/battle_script_commands.c:17628` · `src/battle_util.c:10428`  
**Checks**  `test/battle/kleen.c:70` · `test/custom_catch.c:274`

### Roar of Time · `ROAR_OF_TIME_ATTACK`

A 130-power Dragon spread move with 100 accuracy and no recharge. It ignores the Fairy component of immunity, leaving secondary resistances in place. Directly damaged survivors with pending moves are delayed through Quash. A Substitute absorbing the damage does not qualify.

The 150% Speed comparison is independent of the move’s priority. Test a Fairy/Steel foe separately from a pure Fairy. Steel still resists the Dragon attack.

**Source**  `src/battle_script_commands.c:4206` · `src/battle_main.c:4809` · `src/data/battle_moves.h:8100`  
**Checks**  `tools/test_dialga.py:74` · `test/battle/kleen.c:55`

### Roar of Time in doubles · `ROAR_OF_TIME_DOUBLES`

The pull, impact and release share a script phase. Explosions recalculate positions as the targets move. With two live foes the effect centers between them and shakes both. With one target it follows that battler. Check the return to each home position after the last shake.

**Source**  `src/battle_anim_effects_2.c:1310` · `data/battle_anim_scripts.s:4466` · `src/battle_anim.c:1359`

### Wyrmfire and its side timer · `WYRMFIRE_EFFECT`

The Charmander line learns this spread attack at level 50. It uses 90 power, 95 accuracy and 10 PP. Fire sets STAB, weather and item bonuses while Dragon determines matchups. A successful hit starts four turns, including this turn. Further hits do not refresh it. Each living non-Dragon without Magic Guard loses one sixth of normal maximum HP, minimum one. Non-link, non-recorded foes get Flamethrower or Dragon Pulse on their battle copy.

The initial attack is special and targets both opponents. It can affect the two sides differently. Check a fresh use followed by another on turn two and verify the same expiry turn.

**Source**  `src/battle_util.c:2591` · `src/battle_script_commands.c:4197` · `src/data/battle_moves.h:14749`

### Temporary Charizard reveal and Blue Flare · `WYRMFIRE_ANIMATION`

Eligible members of the Charmander line temporarily show Mega Charizard X. The script backs up tiles, palette and height, then restores them. Other users still play the fire effect. Blue Flare shares ember motion. Residual Wyrmfire shows only the affected battler’s spiral.

**Source**  `data/battle_anim_scripts.s:8028` · `src/battle_anim_new.c:1075` · `src/battle_anim.c:1352`

### Fickle Beam · `FICKLE_BEAM_ROLL`

One roll selects 80 or 160 power, the all-heads message and the matching beam. The ordinary estimate is 104 using a 30% boost chance. Planning must not spend that roll. The second Parental Bond hit does not reroll the branch.

**Source**  `src/battle_script_commands.c:2342` · `src/battle_util.c:9578` · `src/battle_anim_dragon.c:691`

### Legend Plate and Legend Memory · `LEGEND_TYPE_SELECTION`

The imported fork already had Legend Plate. Judgment and Silvally’s Multi-Attack now share a type selector with separate form tables. It skips primal-weather failures and absorption, ranks effectiveness against the selected target, breaks ties defensively against each foe type in order and randomizes remaining ties only. A simulated hit must not announce an ability. Legend Memory uses item 36.

The first archive identifies item 38 as the reserved slot used for Legend Plate. While the type calculation is shared, Arceus and Silvally still use separate form lookups.

**Source**  `src/battle_script_commands.c:1376` · `src/battle_util.c:9514` · `src/rogue_baked.c:1237`  
**Checks**  `test/kleen_masteries.c:62`

### Z-A forms and stones · `MEGA_ROSTER`

The form and stone tables add 49 entries and 45 stones. Of those, 35 forms and 34 stones are enabled with the supplied settings. The two Meowstic forms share artwork. Base learnsets and tutor pools are reused. The bag, form checks, trainer sets, pricing, Dex flags, shiny icons and overworld mappings recognize the new range.

**Source**  `src/data/pokemon/species_info/za_megas.h:3` · `src/data/pokemon/form_change_tables.h:1122` · `src/data/rogue_pokemon_profiles/za_megas.h:1`  
**Checks**  `test/battle/form_change/za_mega.c:11` · `test/za_megas.c:13`

### Preview-only Megas · `PREVIEW_ONLY_MEGAS`

The preview flag defaults to zero in both builds. Eleven stones cover fourteen forms that still borrow artwork. Six dedicated quests stay hidden. Shared existing quests retain their other rewards. Debug alone does not enable these forms. See the roster below for every affected ID.

**Source**  `include/config/za_megas.h:35` · `src/data/pokemon/species_info/za_megas.h:1161` · `src/data/rogue_pokemon_profiles/za_megas.h:185`  
**Checks**  `test/battle/form_change/za_mega.c:250` · `test/development.c:209`

### Floettite · `FLOETTE_SWITCH`

Use the stone in the field to change Red Flower Floette into Eternal Flower and back. The Eternal form can hold the stone for the battle transformation. Test changing the flower separately from triggering Mega Evolution.

**Source**  `src/data/pokemon/form_change_tables.h:1227` · `include/constants/items.h:1016` · `src/data/items.h:9867`  
**Checks**  `test/battle/form_change/za_mega.c:106` · `test/za_megas.c:25`

### Nihil Light · preview only · `NIHIL_LIGHT_REPLACEMENT`

Mega Zygarde substitutes this 100-power special Dragon attack for Core Enforcer in battle, sharing its slot and remaining PP. It hits both foes, bypasses Fairy immunity and ignores defensive and evasion stages. The party keeps Core Enforcer. The required Mega is disabled by default.

**Source**  `src/battle_util.c:10713` · `src/data/battle_moves.h:14737` · `data/battle_anim_scripts.s:880`  
**Checks**  `test/battle/form_change/za_mega.c:124`

### Swirling Blade · `SWIRLING_BLADE_MOVE`

This Steel cutting move has 70 power, 100 accuracy, 15 PP, contact and a high critical-hit ratio. Sharpness applies. Honedge learns it at 26, Doublade at 26 and 38 and Aegislash at 1. Tutor entries extend access beyond the line. It uses Sacred Sword’s animation.

**Source**  `src/data/battle_moves.h:14720` · `src/data/rogue_pokemon_profiles/gen_6.h:6353` · `data/battle_anim_scripts.s:881`  
**Checks**  `test/za_megas.c:78` · `test/battle/kleen_playback.c:72`

### Dragonize · `DRAGONIZE_CONVERSION`

Normal moves become Dragon and get a 20% power boost. Conversion takes place once, even when both active traits could change the type. The move preview uses the same conversion order.

**Source**  `src/battle_util.c:9390` · `src/data/text/abilities.h:631` · `include/constants/abilities.h:351`  
**Checks**  `test/za_megas.c:13`

### Fire Mane · `FIRE_MANE_BOOST`

Fire attacks receive a 50% power boost. Check a Fire move and a non-Fire move with the trait first in the main slot and then active as an innate.

**Source**  `src/battle_util.c:9451` · `src/data/text/abilities.h:634` · `include/constants/abilities.h:354`  
**Checks**  `test/za_megas.c:13`

### Eelevate · `EELEVATE_EFFECT`

Combines Levitate’s Ground protection with a Beast Boost-style gain after a knockout. Check grounding and the knockout script independently, including which name is shown.

**Source**  `src/battle_util.c:874` · `src/battle_script_commands.c:2984` · `src/battle_ai_main.c:814`

### Piercing Drill · `PIERCING_DRILL_CONTACT`

Contact moves bypass ordinary protection for this hit. Check the contact flag on the move and compare with a non-contact move against the same target.

**Source**  `src/battle_util.c:8812` · `src/data/text/abilities.h:632` · `include/constants/abilities.h:352`

### Spicy Spray · `SPICY_SPRAY_BURN`

A damaging attacker can be burned even at range. Check a contact hit, a ranged hit and a burn-immune attacker. A hit that deals no damage must not produce a free burn.

**Source**  `src/battle_util.c:6048` · `src/data/text/abilities.h:635` · `include/constants/abilities.h:355`

### Aura Guard · `AURA_GUARD_REDUCTION`

Contact damage is halved. The move’s contact flag controls the reduction independently of whether it is physical or special.

**Source**  `src/battle_util.c:875` · `src/data/text/abilities.h:636` · `include/constants/abilities.h:356`  
**Checks**  `test/battle/form_change/za_mega.c:204`

### Special Order · `SPECIAL_ORDER_BOOST`

The entry effect raises Sp. Atk. Check both ability positions, re-entry and the stage ceiling. This uses the shared entry sequence and ability display.

**Source**  `src/battle_util.c:5081` · `src/data/pokemon/species_info/za_megas.h:2217` · `src/data/text/abilities.h:637`

[Back to contents](#contents)

## Battle rules, scripts and items

**Check in game**  Repeat from both doubles slots. Record HP, status, item and stage changes on all four battlers. Start a second turn to catch a stale target or an effect carried over from the previous move.

### Resolving the actual target · `MOVE_TARGET_RESOLUTION`

Called moves, copies and redirections use the move being executed. A deliberate ally target stays on that side. A fainted ally cannot turn support into an attack on a foe. A live opposing redirector can draw an eligible single-target move. The script and knockout credit use the same result.

**Source**  `src/battle_util.c:273` · `src/battle_script_commands.c:1207` · `src/battle_ai_main.c:986`

### Restoring script participants · `SCRIPT_BATTLER_RESTORE`

Multi-battler loops restore the attacker and target before move-end effects. This matters for Rototiller, Teeter Dance, Jungle Healing, Perish Song, Bad Dreams, Cotton Down, Anger Shell and Red Card. In doubles, repeat from the right slot and with an empty partner position.

**Source**  `data/battle_scripts_1.s:1763` · `src/battle_util.c:5915` · `include/battle_scripts.h:450`

### Gooey and Tangling Hair after contact · `GOOEY_TARGET_RESTORE`

The early fork already included the second attacker/target swap. Both abilities call the same script. It temporarily reverses the battlers for the Speed drop and restores them before the move continues. Check Knock Off against a holder with Gooey. The attacker should lose Speed and the original defender should lose the removable item.

The comment on the restoring swap in the earliest import explicitly mentions Knock Off. That is why this particular fix is listed as earlier work.

**Source**  `data/battle_scripts_1.s:9918` · `src/battle_util.c:5928` · `include/battle_scripts.h:450`

### Parting Shot, copies and switches · `PARTING_SHOT_REACTIONS`

Attack and Sp. Atk drops resolve separately. Defiant and Competitive reactions and copied gains finish before the user leaves. A transformed Ditto without a reserve must return control to the next turn. With a healthy reserve the switch should proceed. Check Costar after the change.

**Source**  `data/battle_scripts_1.s:715` · `src/battle_script_commands.c:5769` · `src/battle_util.c:8000`  
**Checks**  `test/battle/parting_shot_traits.c:7` · `test/battle/parting_shot_ditto.c:8`

### Knockouts during a pivot · `PIVOT_FAINT_CHECK`

After a hit-and-run attack, Life Orb or contact damage can knock out the user before the switch. The script must use normal faint handling instead of recalling a fainted sprite. Check the last opponent and a surviving reserve separately.

**Source**  `data/battle_scripts_1.s:3509`  
**Checks**  `test/battle/move_effect/hit_escape.c:182`

### Shell Bell recovery · `SHELL_BELL_HEALING`

The accumulator counts HP actually removed from others across spread targets and repeated hits. It caps overkill and counts the remaining HP of a Substitute. A sentinel is never interpreted as damage. Healing uses the holder even if the script ended on another target. Check two low-HP opponents and a subsequent Quash.

For example, if the two targets only have 3 and 5 HP remaining, even a huge spread attack contributes at most 8 HP to the damage total. The holder’s missing HP still limits recovery.

**Source**  `src/battle_script_commands.c:2714` · `src/battle_util.c:8425` · `include/battle.h:225`  
**Checks**  `tools/test_shell_bell.py:164`

### White Herb after reactions · `WHITE_HERB_TIMING`

White Herb checks the final holder after all hits, ability reactions and item transfers. Each activation completes before another is queued. Intimidate has a dedicated pass because a switch-in has no normal move-end phase. Berries keep their between-hit checks.

**Source**  `src/battle_script_commands.c:17621` · `src/battle_util.c:8324` · `data/battle_scripts_1.s:9130`  
**Checks**  `test/battle/hold_effect/white_herb.c:126`

### Pickup, Recycle and Harvest · `ITEM_RECOVERY_ORDER`

Pickup scans items used by another active Pokémon this turn. Taking one consumes that source’s recoverable item and preserves the recipient’s own earlier recovery record. Recheck a field-dependent ability after a recycled Booster Energy.

**Source**  `src/battle_util.c:4362` · `src/battle_ai_util.c:1721` · `src/battle_script_commands.c:8333`

### Preventing item duplication on capture · `CAPTURE_ITEM_OWNERSHIP`

Run battles restore party equipment. Exchange tracking follows the actual item through swaps so a catch cannot duplicate an item that will return to its original holder. Two separate copies of the same item remain distinguishable.

**Source**  `src/battle_script_commands.c:3207` · `src/battle_main.c:2966` · `include/battle.h:520`  
**Checks**  `test/battle/kleen_reports.c:82`

### Air Balloon and retaliating berries · `HIT_ITEM_TRIGGERS`

A damaging hit pops Air Balloon. Paying HP for Substitute or Shed Tail does not. A surviving Jaboca holder retaliates before Bug Bite or Pluck can consume it. Magic Guard prevents retaliation damage.

**Source**  `src/battle_script_commands.c:3862` · `src/battle_ai_switch_items.c:1250` · `src/battle_ai_util.c:2631`  
**Checks**  `test/battle/hold_effect/jaboca_berry.c:43` · `test/battle/hold_effect/air_balloon.c:4`

### Poison Heal with Magic Guard · `POISON_HEAL_CONFLICT`

Poison damage and Poison Heal recovery are separate decisions for both regular and bad poison. Magic Guard can stop the damage without suppressing the recovery. Check above and below full HP.

**Source**  `src/battle_util.c:2721` · `src/battle_ai_util.c:2455` · `src/battle_ai_switch_items.c:1310`

### Disguise belongs to the defender · `DISGUISE_DEFENDER`

The break check uses the affected battler’s species and damage context. Healing from Drain Punch must not break the user’s disguise. Check hits with a Substitute and direct attacks separately.

**Source**  `src/battle_script_commands.c:15405` · `src/pokemon_summary_screen.c:3696` · `src/data/text/summary_descriptions.h:119`  
**Checks**  `test/battle/ability/disguise.c:126` · `test/battle/tweaks.c:72`

### Tidy Up cleanup · `TIDY_UP_CLEANUP`

The script checks first and clears afterward. Hazards on either side or a Substitute count, and clearing them must leave the user as the recipient of the boosts. Test with only the opposing side’s Sticky Web and a right-slot user.

**Source**  `src/battle_script_commands.c:8911` · `data/battle_scripts_1.s:577` · `src/data/battle_moves.h:14035`  
**Checks**  `test/battle/kleen_reports.c:11`

### Defog, Steel Roller and changing terrain · `TERRAIN_REMOVAL`

Defog separates detection from removal and respects Substitute for the evasion drop. Steel Roller checks the field independently of the victim’s footing. Terrain replacement, removal and expiry refresh Mimicry and field-dependent boosts.

**Source**  `data/battle_scripts_1.s:2430` · `src/battle_script_commands.c:8850` · `src/battle_util.c:1870`  
**Checks**  `test/battle/hold_effect/booster_energy.c:218`

### Side effects and hazards · `HAZARD_OWNERSHIP`

A side-targeted hazard must survive a vacant selected slot. Toxic Debris always faces away from the holder. Sticky Web keeps the setter’s position for Mirror Armor. The checks distinguish a grounded switch from a target still under Magnet Rise.

**Source**  `src/battle_script_commands.c:1625` · `src/battle_util.c:305` · `data/battle_scripts_1.s:4106`  
**Checks**  `test/battle/ability/mirror_armor.c:4` · `test/battle/move_effect/toxic_spikes.c:190`

### Screen damage and removal · `SCREEN_REDUCTION`

Aurora Veil reduces eligible physical and special hits without stacking with the matching screen. The reduction is one half in singles and one third in doubles. Critical hits, fixed damage and confusion bypass it. Screen breaking and damage reduction are separate steps.

**Source**  `src/battle_util.c:10421` · `src/battle_script_commands.c:17651` · `data/battle_scripts_1.s:6335`  
**Checks**  `test/battle/move_effect/aurora_veil.c:28`

### Thousand Arrows against Flying Tera · `THOUSAND_ARROWS_TERA`

The first hit can reach an airborne Flying target for neutral damage and ground it. The prediction checks the current defensive typing, including Tera. Ordinary Ground moves still see the initial immunity.

**Source**  `src/battle_util.c:10809` · `src/data/battle_moves.h:10732` · `src/data/text/summary_descriptions.h:245`  
**Checks**  `test/battle/move_effect/thousand_arrows.c:5`

### Roost and copied typing · `ROOST_TYPES`

Roost rounds half of an odd maximum HP upward under the current generation rules. Transform copies the base Flying type without inheriting temporary Roost suppression. A Terastallized Ditto retains its own Tera type.

**Source**  `src/battle_script_commands.c:11530` · `src/data/battle_moves.h:6352`  
**Checks**  `test/battle/move_effect/roost.c:441` · `test/battle/gimmick/terastal.c:481`

### One-hit KO accuracy · `OHKO_ACCURACY_RULES`

The one-hit KO path checks levels separately. Fissure cannot remove a higher-level target. Standard accuracy boosts do not replace the per-level roll. Thermal Mastery excludes these attacks. Check both sides of the level boundary.

**Source**  `src/battle_script_commands.c:1885` · `src/battle_ai_util.c:1585` · `src/data/text/summary_descriptions.h:195`  
**Checks**  `test/battle/move_effect/ohko.c:24`

### Rampage interruption · `RAMPAGE_INTERRUPTION`

Protection on the final locked turn still allows fatigue. An earlier failure ends the lock without confusing the attacker. Keep the generation condition with this distinction.

**Source**  `src/battle_script_commands.c:1718` · `data/battle_scripts_1.s:1275`  
**Checks**  `test/battle/move_effect/rampage.c:4`

### Instruct and Dancer · `INSTRUCT_DANCER`

Instruct validates the repeated move and remaining PP before changing the acting Pokémon. A failed request belongs to the original user. A Dancer copy resolves from its new position and cannot target an invalid slot left by the original dancer.

**Source**  `src/battle_script_commands.c:6614` · `src/battle_util.c:6330` · `src/data/battle_moves.h:11351`

### Core Enforcer in doubles · `CORE_ENFORCER_SPREAD`

Both opposing positions are hit. The effect checks each target’s action history before suppression. Compare one opponent that has moved with one still waiting. Mega Zygarde uses a different battle move in the preview configuration.

**Source**  `src/battle_script_commands.c:4029` · `src/battle_util.c:12100` · `data/battle_anim_scripts.s:880`  
**Checks**  `test/battle/form_change/za_mega.c:295` · `test/battle/move_effect/core_enforcer.c:5`

### Move table corrections · `MOVE_TABLE_FIXES`

Avalanche and Doodle select one target. Springtide Storm hits both foes. Sky Attack gains its high critical-hit flag and Electro Shot its two-turn flag. Mighty Cleave bypasses protection without lifting it for the next ally. See the field-by-field comparison below for PP and targeting edits.

**Source**  `src/battle_script_commands.c:14717` · `src/data/battle_moves.h:2539` · `src/data/text/summary_descriptions.h:281`  
**Checks**  `test/battle/move_data.c:67`

### Z, Max and G-Max moves · `POWERED_MOVE_RULES`

Conversion determines the played animation and priority. A damaging conversion drops the base attack’s priority. Max Guard uses its own priority. The queue is cleared so a replacement cannot execute the outgoing battler’s Z choice. Check regular attacks in the same move slot after a switch.

From the turn a trainer plans to Dynamax, the AI scores status moves as Max Guard. It weighs protection against an incoming attack and penalizes repeated use. In doubles, an ally can recognize when the Max user has chosen to guard. After Dynamax ends, the original moves regain their usual effects.

**Source**  `src/battle_ai_main.c` · `src/battle_ai_util.c` · `src/battle_main.c:4636` · `src/battle_controller_player.c:471` · `src/battle_z_move.c:149`  
**Checks**  `test/kleen_gimmick_ai.c` · `test/battle/kleen_reports.c:219` · `test/battle/kleen_playback.c:31`

### Max Move absorption · `MAX_MOVE_ABSORPTION`

The normal hit path still checks Flash Fire and Water Absorb for Max Moves. Guaranteed accuracy alone must not bypass an ability immunity. Compare a matching absorber with an ordinary target.

**Source**  `data/battle_scripts_1.s:11003` · `src/battle_script_commands.c:1759` · `src/battle_util.c:4527`  
**Checks**  `test/battle/ability/flash_fire_max.c:5`

### Battle items and Embargo · `BATTLE_ITEM_CHECKS`

Embargo checks the intended recipient, including a partner or reserve. Queued actions revalidate the target. Revive requires a fainted recipient and ordinary healing cannot act as Revive. A selected Ether or Leppa Berry checks its slot. Elixir checks all four.

**Source**  `src/battle_util.c:507` · `src/battle_script_commands.c:1087` · `src/party_menu.c:4836`  
**Checks**  `test/battle/move_effect/embargo.c:49` · `test/battle/item_effect/revive.c:4`

### AI and ability-aware decisions · `AI_TRAIT_CHECKS`

Move scoring uses active traits for immunity, redirection, priority blockers and ally protection. Accuracy reads the defending ability and the real move conditions. Signature attacks use their own category, targeting, order and guard behavior. Compare the same choice with the innate locked, unlocked and bypassed.

**Source**  `src/battle_ai_main.c:32` · `src/battle_ai_util.c:718` · `src/battle_ai_switch_items.c:383`  
**Checks**  `test/battle/kleen.c:9`

### Switch candidates and hazards · `AI_SWITCH_PREDICTION`

The AI checks the candidate’s own item and traits. It separates entry damage from later poison and works on a local simulation. A failed prediction cannot damage or poison the real party member. Bounded simulation avoids endless healing cycles.

**Source**  `src/battle_ai_switch_items.c:36` · `src/battle_ai_util.c:2640`

### Priority denial on either ally · `ALLY_PRIORITY_GUARD`

Dazzling, Armor Tail and Queenly Majesty are checked on both the intended recipient and its live partner. An active innate can stop a priority attack. The AI also considers that blocker.

**Source**  `src/battle_util.c:4334` · `src/battle_ai_main.c:908` · `src/data/rogue/species_innates.h:124`  
**Checks**  `test/battle/kleen.c:34` · `tools/test_dialga.py:158`

[Back to contents](#contents)

## Encounters, catches and returning home

**Check in game**  Keep a copy of the in-game save. Compare the preview with the caught Pokémon and its later PC or Safari record. Test one full party, one gap and one cancellation before saving and reopening.

### Persistent Unique identity · `UNIQUE_IDENTITY`

Each individual carries a custom ID and a traits word. Generated IDs hold three 10-bit move IDs plus flags. The traits carry ability choices, type overrides, bonus selections, custom-innate identity and rarity. A custom secondary choice can remain locked. Authored gifts and generated rolls follow distinct paths.

**Source**  `src/rogue_gifts.c:707` · `include/pokemon_types.h:25` · `src/pokemon.c:1939`  
**Checks**  `test/unique_preview.c:13` · `test/custom_catch.c:167`

### Dynamic pool and roll construction · `DYNAMIC_MON_POOLS`

Both reference branches have a dynamic gift system. The first Kleen archive already had a larger move pool and a different ability list. The current generator excludes ordinary level and tutor moves, samples without replacement and requests two moves for Common, one for Rare and three for Epic. Rare rolls either the primary or the innate. Epic can roll either or both. The old pool-index encoding has been superseded. The candidate lists are still live.

The ability search starts at a random list offset and walks forward. It skips invalid choices, the species innate, ordinary abilities and any already selected primary. See the [earlier fork comparison](#dynamic-mons-and-uniques) for the exact pool changes.

**Source**  `src/rogue_gifts.c:707` · `src/rogue_controller.c:1102` · `src/development.c:361`  
**Checks**  `test/unique_preview.c:85` · `test/development.c:342`

### Rarity and expiry · `UNIQUE_RARITY_ROLLS`

The early fork and current code use 21 outcomes before upgrade checks. Nine yield Epic, six Rare and six Common. Missing lab upgrades downgrade a result. The ordinary switch never selects Exotic even though a separate authored-gift branch remains. A new slot starts at 60 plus 30 times its zero-based index. An expired record cannot be selected as active.

The first three slot timers therefore start at 60, 90 and 120. An empty species, zero custom ID or zero countdown makes a slot invalid.

**Source**  `src/rogue_gifts.c:780` · `include/rogue_gifts.h:8` · `src/development.c:504`

### Types and base-stat bonuses · `UNIQUE_TYPES_AND_STATS`

A type override can explicitly be Normal. Duplicate type rolls are resolved consistently in the preview and encounter. For example, two Ghost choices on Larvitar retain Ground. Up to two rolled stats receive three ten-point units each. Party type checks use effective types.

The first two rolled moves supply possible replacement types. A move whose type differs from the original slot gets its own coin flip, then the duplicate-type check runs. The stat count is a uniform choice of zero, one or two. Each selected base stat gets +30, and the same stat cannot be drawn twice.

**Source**  `src/rogue_gifts.c:443` · `src/pokemon.c:2599` · `include/pokemon_types.h:69`  
**Checks**  `test/custom_catch.c:48` · `test/unique_preview.c:35`

### Individual colors · `UNIQUE_COLORS`

The custom move and type choices feed a hue adjustment that accounts for shiny state. The individual palette is carried through the preview, summary, battle and evolution. Test two members of one species with different custom IDs.

**Source**  `src/rogue_gifts.c:1271` · `src/evolution_scene.c:269` · `src/pokemon.c:4873`

### Unique PC and Bill’s Lab · `UNIQUE_PC_MENU`

The shortcut requires the lab upgrade and meeting Bill. Empty unlocked slots can be populated without replacing existing rolls. Portraits use their own palette, type icons and an optional idle. Long lists keep the traits visible. A crowded map can show details without allocating the full portrait.

**Source**  `src/rogue_gifts.c:837` · `src/script_menu.c:638` · `src/start_menu.c:396`

### Tracked legends and roamers · `LEGEND_TRACKING`

Eligible tracked families weigh 100 against 1 for an ordinary candidate. One tracked candidate and four ordinary ones therefore give 100/104. The separate Complete roll still applies. An eligible tracked roamer uses a 35% return check versus 7% and remains limited to one appearance per path.

**Source**  `src/rogue_controller.c:4511` · `src/rogue_gifts.c:1098` · `src/battle_ai_main.c:5433`

### Roaming AI and custom ownership · `ROAMER_FLEE_RULES`

The early fork’s roaming AI already skipped fleeing when trapped or when the opponent’s trainer ID passed IsOtherTrainer. That ownership test survives. It is broader than an explicit check for a Unique flag. Tracking affects the spawn roll independently.

**Source**  `src/battle_ai_main.c:5433` · `src/rogue_controller.c:4853` · `src/battle_setup.c:382`

### Catching during a run · `RUN_CATCH_FLOW`

Run catches bypass the naming prompt. Preparation, acceptance and decline remain separate so a full party still gets a choice. Outside the run the naming setting remains in force. A gap in a party no longer makes a first catch look like a full roster.

**Source**  `src/rogue_controller.c:1095` · `src/battle_script_commands.c:15634` · `src/rogue_settings.c:631`  
**Checks**  `test/battle/item_effect/throw_ball.c:23` · `test/daycare_rogue.c:130`

### Compare before releasing · `CATCH_COMPARISON`

With a full party, New Catch opens the caught Pokémon’s summary. Select switches comparison and scrolling can reach the catch beyond the party ends. Closing restores the last party selection. The battle position is translated back to its party index before release.

**Source**  `src/party_menu.c:2969` · `src/pokemon_summary_screen.c:1466` · `src/battle_script_commands.c:15975`  
**Checks**  `test/battle/item_effect/throw_ball.c:23`

### 100% Catch and throw restrictions · `GUARANTEED_CATCH`

The cheat defaults on for new games. A valid wild throw succeeds, but two live opponents, forbidden captures and unreachable targets still block attempts. A full party can use available PC storage where applicable. Existing profiles keep their saved switch.

**Source**  `src/option_menu.c:279` · `src/battle_script_commands.c:15892` · `src/item_use.c:1276`  
**Checks**  `test/battle/item_effect/throw_ball.c:6` · `tools/test_dual_abilities.py:1166`

### Keep Fainted and scripted heals · `KEEP_FAINTED_RULES`

The new-game default keeps fainted partners instead of automatically releasing them. Scripted party heals include them and clear the whole status word. It grants no mid-battle revival. Changing the option leaves difficulty rewards separate.

**Source**  `src/option_menu.c:273` · `src/rogue_script.c:1688` · `src/new_game.c:104`  
**Checks**  `tools/test_dual_abilities.py:1166` · `tools/test_kleen.py:216`

### Safari retention and priority · `SAFARI_RETENTION`

The imported fork already had 85 slots. Ordinary and legendary lists use 60 and 25. Eligible declines, replacements, releases, finishers and daycare catches share a writer. Empty slots win first. Replacement priority matters only in a full group. Eggs, imported partners and excluded temporary teams cannot create copies. Nickname termination stays out of the priority byte.

Inspect the ordinary and legendary boundaries separately. Their zero-based ranges are 0–59 and 60–84. A free ordinary slot cannot expand a full legendary group.

**Source**  `src/rogue_safari.c:99` · `src/rogue_controller.c:7988` · `include/constants/rogue.h:726`  
**Checks**  `test/custom_catch.c:167` · `test/safari_navigation.c:8`

### Rebuilding an individual · `SAFARI_RECONSTRUCTION`

Each real Safari slot has a 32-byte record with 12 extra bytes in Rogue and 8 in World. Tagging distinguishes untouched legacy entries from deliberately cleared values. The arrays follow the record through compaction. Recovery preserves individual choices, bonuses, EVs, friendship and met level. Permanent custom moves come first without duplicates. Equipped run moves, PP Ups and equipment do not carry over.

**Source**  `src/rogue_safari.c:123` · `include/global.h:762` · `src/rogue_controller.c:7988`  
**Checks**  `test/custom_catch.c:492` · `tools/test_unique_save.py:923`

### Safari navigation, release and ball count · `SAFARI_SELECTION`

Summary navigation skips holes and stops at the current group’s boundaries. Returning reopens the action menu on the same saved slot even for duplicate species. Release starts with the safe choice and clamps the final page. The battle window refreshes the count after changing balls and throwing.

**Source**  `src/rogue_safari.c:177` · `src/rogue_pokedex.c:997` · `src/battle_interface.c:878`  
**Checks**  `tools/test_unique_save.py:951` · `test/custom_catch.c:167`

### Hub partner persistence · `HUB_PARTNER_RETURN`

Original party and daycare partners return to their own hub slots. Improved IVs, saved nature and permanent innate unlocks follow the individual through swaps and departures. Original equipped moves, PP and PP Ups return. Normal run levels, evolution and equipment do not replace the hub build. Explicit editor commits have a separate path.

To reproduce the distinction, note a hub member’s nature, IVs, moves, item and PP. Improve an IV, teach a different run move and switch slots before returning. Check the original partner by identity.

**Source**  `src/rogue_save.c:259` · `src/rogue_controller.c:3951` · `src/party_menu.c:1121`  
**Checks**  `test/daycare_rogue.c:63` · `test/custom_catch.c:433`

### Day Care slots, exchange and eggs · `DAYCARE_EXCHANGE`

Fresh Start hides the temporary residents for that run. Other runs start occupied slots at starter level. The phone and attendant keep fixed slot numbers through gaps. Cancelling leaves the charge intact. Withdrawal raises low levels to the target minus five, minimum one, without lowering higher ones. A ready egg stays available when both destinations are full.

**Source**  `src/rogue_controller.c:3749` · `src/daycare.c:117` · `src/rogue_save.c:259`  
**Checks**  `test/daycare_rogue.c:23` · `test/za_megas.c:34`

### Post-run experience · `DAYCARE_REWARDS`

Day Care upgrades grant 25%, 50% or 100% of the partner level reward. A positive fractional award gives at least one level. A capped party still contributes the full rate. No progress gives zero. Long Victory Laps cap safely and Eggs stay excluded. Try four badges, one capped partner and the top upgrade to take a resident from 20 to 28.

**Source**  `src/rogue_controller.c:3749` · `src/rogue_save.c:48` · `include/rogue_controller.h:122`  
**Checks**  `test/daycare_rogue.c:23`

[Back to contents](#contents)

## Trainers, rewards and menus

**Check in game**  Open and close each affected menu twice. Change pages and cancel from the final slot. For a seeded run compare the next opponent before and after a save, then compare Standard and Debug.

### Trainer identity across builds · `TRAINER_ID_STABILITY`

Debug-only entries follow normal trainers. Older runs are checked against leader and rival roles before translating legacy IDs. The schedule, actors and defeated flags must agree. Gym spectators keep their own graphics and palettes. See `src/data/rogue/trainers.json` and `src/data/rogue/trainers/debug.json`.

The ordering also depends on `src/data/rogue/trainers/misc.json`. Keep the final debug group last when changing the JSON include order.

**Source**  `src/rogue_trainers.c:123` · `src/rogue_save.c:157` · `Makefile:426`  
**Checks**  `tools/test_unique_save.py:666` · `tools/test_kleen_ui.py:227`

### Boss selection and history · `BOSS_ROTATION`

Official Sinnoh now assigns Bertha second and Flint third in `src/data/rogue/trainers/sinnoh.json`. Small regional pools can reuse specialties. The selection avoids back-to-back opponents when a valid alternative exists. The history shift uses its final slot without reading before the array.

**Source**  `src/rogue_trainers.c:123` · `src/rogue_baked.c:88` · `src/rogue_settings_ui.c:33`

### Even trainer rosters · `EVEN_DOUBLE_TEAMS`

A double battle rounds an odd enemy total up when space permits. With paired trainers it plans across two three-member halves and preserves the seed. A gap at the end of one half cannot hide the other. Rival, battle simulation and swapped teams need separate completion and restoration paths.

**Source**  `src/rogue_trainers.c:1904` · `src/rogue_controller.c:6309` · `src/development_anim.c:273`  
**Checks**  `tools/test_double_trainer_parties.py:107` · `test/battle/move_effect/revival_blessing.c:63`

### Trainer innate eligibility · `TRAINER_ACE_INNATES`

The Tera candidate takes precedence, then the Dynamax candidate, then the last team member. Rivals qualify from badge four. The regular Elite Four interval is excluded from the boss branch. Route aces use a deterministic one-in-32 test based on the run seed, trainer and progress.

The boss path applies to qualifying gym and champion fights. The code only rolls the one-in-32 check for route trainers. It calls the same unlock routine used by individual players.

**Source**  `src/rogue_trainers.c:2013`

### Mastery claims and shop stock · `MASTERY_REWARDS`

The 198 original quest IDs are followed by 36 records. Six dedicated preview quests are dormant. Prior tracker credit can seed a claim once without overwriting pins or existing progress. Claim the reward before checking the hub shop. Shared quests keep other rewards. Inspect `src/data/rogue/quests.json`, `src/data/rogue/quests/default_masteries.json` and `src/data/rogue/quests/kleen_2_1_masteries.json`.

**Source**  `src/rogue_quest.c:146` · `src/rogue_controller.c:2178` · `tools/Pokabbie/Build/CustomJson/QuestExporter.cpp:8`  
**Checks**  `test/kleen_masteries.c:114`

### Form and species query bounds · `SPECIES_QUERY_BOUNDS`

Explicit queries have room for the extended form range. Automatic pools still stop at the intended cutoff. The bitset is sized for whole-word reads. The form-item checks keep new stones and Legend Memory from shifting the older baked indices.

**Source**  `src/rogue_controller.c:2178` · `src/rogue_query.c:50` · `src/rogue_baked.c:1212`

### Battle overview · `BATTLE_OVERVIEW_MENU`

Press L on Fight / Bag / Pokémon / Run, or Select with L=A. Left and Right cycle living battlers, Up and Down scroll conditions and B restores the same decision. The screen pauses callbacks, borrows idle buffers and publishes on VBlank. It declines link and recorded battles. R remains available for balls.

The controller input stays in `src/battle_controller_player.c`. The layout, colors, rendering and handoff back to the battle live in `src/battle_overview.h`. The header relies on that include order.

**Source**  `src/battle_controller_player.c:286` · `src/battle_overview.h:78` · `.clangd:71`  
**Checks**  `test/kleen_battle_overview.c:215`

### Move Pokémon or held items · `PARTY_SHORTCUTS`

In the ordinary field party, Select picks up an item for a move or swap. L or R reorders Pokémon. B cancels before either record changes. Swapping items needs no free bag space and refreshes both item-dependent forms. Battle, bag and scripted targeting keep their own controls.

**Source**  `src/party_menu.c:1323`  
**Checks**  `test/kleen_party.c:31`

### Held item under the cursor · `HELD_ITEM_CURSOR`

The highlighted Pokémon shows its real item icon and the other slots keep small markers. Cursor movement restores the previous badge. Dialogue must cover the icon, including on the sixth party member. Closing releases the icon tiles and palette.

**Source**  `src/party_menu.c:3278`  
**Checks**  `test/kleen_party.c:31`

### Party compatibility in TM shops · `TM_SHOP_PREVIEW`

A highlighted machine opens a party panel. Incompatible members are gray. Private sprite palettes let two species sharing colors display different results. A failed allocation hides the panel and releases resources. Switching to another item hides it too.

**Source**  `src/shop.c:663`

### Vending window refresh · `VENDING_BALANCE`

Redrawing a smaller balance clears the previous digits. Closing removes the frame before the reward uses the window. A full sprite pool should leave the balance readable. Test a purchase that crosses a digit boundary.

**Source**  `src/money.c:181` · `src/item_menu.c:2927` · `src/scrcmd.c:1903`  
**Checks**  `test/kleen_money.c:33`

### Long ability and move text · `SUMMARY_SCROLLING`

Both ability rows have independent horizontal scrolling. The move panel measures glyph widths, wraps text and slides a hidden line vertically within its borders. Changing Pokémon or pages stops the old update first. Short text stays still. The longer summary descriptions have their own table.

**Source**  `src/pokemon_summary_screen.c:3741` · `src/data/text/summary_descriptions.h:7`  
**Checks**  `tools/test_dual_abilities.py:967` · `tools/test_summary_scroll.py:3`

### Move type and power previews · `MOVE_POWER_PREVIEW`

Summary and learning previews consider the primary and active innate, including the global override. Only one type conversion wins. Trait multipliers round after both slots. Aerilate Hyper Voice displays Flying and 108 power, or 140 with Punk Rock. Target-dependent values cannot be known from the party.

**Source**  `src/battle_util.c:9372` · `src/pokemon_summary_screen.c:3698` · `src/move_relearner.c:1336`  
**Checks**  `test/move_preview.c:10`

### National and regional lists · `NATIONAL_DEX_LISTS`

National uses the chosen generation rather than a trainer region. Correct endpoints are 151, 251, 386, 493, 649, 721, 809, 905 and 1,025. National numbers drive list generation. The lookup masks and eligibility checks must agree with the order.

**Source**  `src/rogue_pokedex.c:491` · `src/pokedex.c:4232` · `src/rogue_controller.c:4544`  
**Checks**  `tools/test_kleen_ui.py:61` · `tools/test_dual_abilities.py:516`

### Dex pages and cursor · `DEX_PAGE_LAYOUT`

Two 32×32 tilemaps stay allocated through pending background copies. Four-digit entries share the first two digits in one tile. Long abilities wrap and title counters stay off detail pages. Returning restores the cursor. A different form must not borrow a party member’s custom fields.

**Source**  `src/rogue_pokedex.c:1366`  
**Checks**  `tools/test_kleen_ui.py:138`

### Outfit color storage · `OUTFIT_COLORS`

Outfit layers use aligned RGB555 values. Saving or randomizing one layer must preserve the neighboring channels, outfit identity and title selection. The layout is part of the v9 save contract.

**Source**  `src/rogue_player_customisation.c:1348` · `src/union_room.c:306` · `src/braille.c:174`  
**Checks**  `test/outfit.c:6`

[Back to contents](#contents)

## Battle graphics and animations

**Check in game**  Use Animation Lab to check positions and frame timing. Repeat in battle to check who actually took damage. Switch or transform during the sequence and confirm idle playback resumes correctly.

### Front and back idle playback · `IDLE_PLAYBACK`

Each species entry can choose separate front, back and female views. Poses are independent of send-out animations. The engine resolves the visible form, reconstructs tiles from the base sheet and advances once per display frame. It yields to move scripts and resets when a slot changes owner. See the species index below.

The [idle index](#idle-registration-index) distinguishes the two views, special timelines, shared art and coordinate-only playback. A front entry frame alone is insufficient evidence of an idle loop.

**Source**  `src/battle_gfx_sfx_util.c:675` · `include/mon_idle.h:137` · `src/data/mon_idle.h:5`  
**Checks**  `test/battler_idle.c:49` · `test/kleen_unova_idle.c:132`

### Travel, clipping and shadows · `IDLE_MOTION_PATHS`

A path can move one picture or accompany a timed pose sequence. Backs mirror horizontal travel. Display offsets are applied for OAM construction and restored before scripts read positions. Check the leftmost ally, tall hovering foes and their shadows in doubles. The edge cases include Beedrill, Solrock and Claydol.

**Source**  `src/battle_gfx_sfx_util.c:869` · `src/battle_anim_mons.c:200` · `src/pokemon_debug.c:1145`  
**Checks**  `test/kleen_unova_idle.c:367`

### Darkrai’s pulse · `DARKRAI_PULSE`

Darkrai requests a black glow every 400 eligible idle ticks. The displayed palette changes for the pulse while the two software buffers remain intact. A switch, weather or status effect must still find its own palette.

**Source**  `src/battle_gfx_sfx_util.c:893` · `src/palette.c:141` · `include/mon_idle.h:87`  
**Checks**  `test/kleen_unova_idle.c:816`

### Unsigned palette pulse limits · `PULSE_BLEND_RANGE`

The maximum blend coefficient now uses an unsigned four-bit field, like the current coefficient. Values 8 through 15 can therefore compare equal in the wraparound path. The availability and fade-control bits are unsigned as well. This fixes a latent arithmetic issue. It does not show that a pulse caused any particular overworld glitch.

**Source**  `src/palette_util.c:372` · `include/palette_util.h:4`

### Idle assets and build rules · `IDLE_ASSETS`

The packer produces deltas against the matching base picture. An optional finish replaces a pose for idle use. Keep the second front entry picture and inspect slot order before changing from a forward loop to a timeline. Staravia’s female back uses the separate backf source.

**Source**  `tools/pack_battler_idle.py:8` · `src/data/mon_idle.h:5` · `Makefile:410`

### Doubles animation coordinates · `SPREAD_POSITIONING`

Shared selectors inspect the actual move range, side, partner and living targets. Position helpers distinguish the sprite box from visible art. Test from all four positions, then remove one target. A centered effect should fall back to the remaining target and leave the attacker’s ally alone for foe-only moves.

**Source**  `src/battle_anim_effects_2.c:1310` · `src/battle_anim_mons.c:91` · `src/battle_anim.c:673`  
**Checks**  `test/kleen_animations.c:11`

### Mega and Transform graphics · `TRANSFORMATION_GRAPHICS`

The first fork already passed the animation argument through the Mega swap to preserve shiny appearance. The sprite swap loads the assigned BG layer, which can be BG2 in doubles. Mega keeps the evolving Pokémon’s form, gender, shiny state and tint. Transform records the selected slot’s shiny state for reloads. Compare opposite shiny states and return from the party screen.

**Source**  `src/battle_anim_effects_3.c:2381` · `src/battle_gfx_sfx_util.c:1586` · `src/battle_script_commands.c:13059`  
**Checks**  `tools/test_kleen_ui.py:106` · `test/kleen_animations.c:175`

### Battle transformation buttons · `BATTLE_BUTTON_SLIDE`

The trigger slide follows the current healthbox and uses bounded progress. A reused button can change owner before a slide completes. Sprite creation and deletion guard the failure sentinel. Check the Mega, Ultra, Z, Dynamax and Tera controls across both allies.

**Source**  `src/battle_interface.c:1437` · `src/battle_terastal.c:316` · `src/battle_dynamax.c:1208`  
**Checks**  `tools/test_kleen_ui.py:34`

### Animation scripts and resource lifetime · `ANIMATION_RESOURCES`

Scripts load their tiles and palettes before spawning effects, wait for the intended tasks and release temporary resources. Corrections touch Dive droplets, Esper Wing, Savage Spin-Out, Z finishers and transformations. The script audit checks resource tags and budget. A separate visual check is still needed for alignment.

**Source**  `src/battle_anim.c:750` · `data/battle_anim_scripts.s:8028` · `src/battle_anim_dragon.c:652`  
**Checks**  `test/kleen_animations.c:11`

### Charge and strike playback · `CHARGE_ANIMATION`

Razor Wind using Power Herb still needs a separate strike animation before spread-target reuse. Electro Shot announces before charging even in rain or with a Herb. Compare a normal two-turn attack with each instant path.

**Source**  `data/battle_scripts_1.s:1278` · `data/battle_anim_scripts.s:8096` · `src/battle_anim_new.c:1255`

[Back to contents](#contents)

## Overworld, riding and field resources

**Check in game**  Try on foot and mounted. Cross each boundary both ways. Cancel an action once, complete it once and open Start immediately afterward. Compare a quiet scene with rain and several followers.

### Town Map and forced dismounts · `RIDE_WARP`

A successful teleport lands the rider before another whistle. Forced dismounts clear both the flight state and the residual vertical offset. A fresh call repairs stale descent data. Cancelling the map, refusing a dismount in midair and intentionally reloading while mounted preserve the ride.

**Source**  `src/rogue_ridemon.c:818` · `src/overworld.c:719` · `src/field_control_avatar.c:205`  
**Checks**  `test/kleen_ride_warp.c:143` · `test/kleen_overworld.c:549`

### Registered whistle and bridge dismount · `REGISTERED_WHISTLE`

A single registered whistle passes its own item ID just like the wheel. The Gold Whistle can dismiss the mount on a supported Urban 0 deck or ramp with Cycling Road set. Water beneath the same map tiles keeps its normal riding restriction.

**Source**  `src/item_menu.c:2630` · `src/item_use.c:285` · `src/rogue_ridemon.c:294`  
**Checks**  `test/kleen_overworld.c:556` · `test/kleen_ride_warp.c:143`

### Ride Training Ditto · `RIDE_TRAINING_DITTO`

When changing Ditto’s displayed mount, the event removes the old actor before assigning the new graphics and adding it back. The sequence applies to registration and reset. Try a large mount and then clear the registration. This is separate from Ditto’s battle Transform and Parting Shot.

**Source**  `data/maps/Rogue_Area_RideTraining/scripts.pory:12`

### Mounted controls · `MOUNT_CONTROLS`

The early fork and current source put mount cycling on L. A basic whistle can cycle, and the Gold Whistle needs Day Care access. R toggles flight while stationary when the mount can fly or is already airborne. Taking off requires a charge. The other R cycling branch in the file is a disabled comment.

**Source**  `src/rogue_ridemon.c:348` · `src/rogue_controller.c:3383` · `include/rogue_ridemon.h:8`

### Bridge layers and railings · `BRIDGE_LAYERS`

Urban 0 separates the deck, the road below and the water below. Side edges block drops while both ramps remain usable. A follower summoned after dismount starts at the player’s height. Test walking, riding, swimming below and both directions across a ramp.

**Source**  `src/overworld.c:1592` · `src/item_use.c:277` · `src/rogue_followmon.c:288`  
**Checks**  `test/kleen_overworld.c:1558`

### Trees, rider and mount layering · `RIDER_OCCLUSION`

The depth pass samples map tiles and visible artwork, including flipped frames and partially covered rows. It can hide a hind leg behind a foreground tree while leaving the rider and cap in front. Check Mountain 1’s north bank, neighboring tree caps, movement and the shoreline.

**Source**  `src/event_object_movement.c:8724` · `src/rogue_ridemon.c:834` · `src/overworld.c:1592`  
**Checks**  `test/kleen_overworld.c:212`

### Large followers, Zorua and sprite budgets · `LARGE_FOLLOWERS`

Large frames need 64 consecutive tiles. Changing Zorua’s disguise must release only its own tiles. A failed mount allocation retries. A remote rider uses its own follower slot. In crowded grass the OAM builder can draw an intact frame when there is no room for all the strips.

**Source**  `src/rogue_ridemon.c:720` · `src/overworld.c:1845` · `src/event_object_movement.c:1823`  
**Checks**  `test/kleen_overworld.c:72`

### Rider and follower reflections · `MOUNT_REFLECTIONS`

The rider and mount have separate reflected copies. Width checks account for wings beside water and a whistle can refresh both without a step. Taking off or dismounting clears obsolete copies. Ride Training’s rock faces cover dry pixels without hiding the pond or changing collision.

**Source**  `src/field_effect_helpers.c:20` · `src/rogue_ridemon.c:807` · `src/event_object_movement.c:8724`  
**Checks**  `test/kleen_overworld.c:212`

### Weather graphics under load · `RAIN_SPRITE_LIMITS`

Rain, thunderstorms and downpours share the rain sheet. Check for an existing tag before loading and handle failed tile or sprite allocations. In a crowded scene the weather can lose drops without replacing the follower’s artwork.

**Source**  `src/field_weather_effect.c:19`  
**Checks**  `test/kleen_overworld.c:585`

### Reverse ledge jumps · `REVERSE_LEDGES`

The second square is checked before motion or counting a jump. A wall, occupant, incompatible elevation, waterfall or out-of-map landing blocks a climb. A water landing needs the riding skill. A reverse climb is resolved before shoreline logic can shorten it to one tile.

**Source**  `src/field_player_avatar.c:687` · `src/rogue_ridemon.c:856` · `include/rogue_ridemon.h:30`  
**Checks**  `test/kleen_overworld.c:820`

### Follower and wild object creation · `FIELD_SPAWN_LIMITS`

A free wild encounter slot does not guarantee an object-event slot or sprite tiles. Failed creation skips writes through the failure ID. A summoned follower starts at the player and separates on a real step. Turning in place must not consume the reveal.

**Source**  `src/rogue_followmon.c:288` · `src/event_object_movement.c:1943` · `src/rogue_ridemon.c:713`  
**Checks**  `test/kleen_overworld.c:749`

### Route preview and Start menu · `START_MENU_ICONS`

Start records only the icons it actually created. They share one grayscale palette and keep a stable template. Closing frees that palette once, even after a partial load or terrain change. Opening the menu mid-step must leave weather, active effects, route species and levels intact. Repeated forest checks cover exhausted pools.

**Source**  `src/rogue_controller.c:137` · `src/start_menu.c:638` · `src/pokemon_icon.c:1690`  
**Checks**  `test/kleen_encounter_preview.c:81`

### Field palette exhaustion · `FIELD_PALETTE_LIMITS`

Failed palette allocation must be handled before the index is used. A failure value can otherwise alias palette 15 or send a write beyond the buffers. The field releases unused reservations and checks destinations in test builds. Repeat with zero and one free OBJ palettes.

These guards address unsafe palette and sprite allocations. A report of unexpectedly low wild levels on a forest route still needs its own reproduction. The allocation checks alone cannot prove the cause of a level change.

**Source**  `src/field_effect_helpers.c:20` · `src/rogue_controller.c:137` · `src/rogue_followmon.c:402`  
**Checks**  `test/kleen_encounter_preview.c:315`

### Concurrent effects and the item wheel · `FIELD_EFFECT_LIFETIME`

Water, dust and spawn effects retain shared colors while still in use. The cleanup removes the script ID that actually started the effect. Failure advances the waiting script. The item wheel checks both palette and sheet, returning partial allocations and the input lock on failure.

**Source**  `src/field_effect_helpers.c:20` · `src/event_object_movement.c:7439` · `src/field_effect.c:800`  
**Checks**  `test/kleen_encounter_preview.c:219`

### Map loading and decoration bounds · `MAP_LOAD_BOUNDS`

The loader limits tile reads to the actual raw or compressed size and clears the unused tail when changing maps. Adventure-path tree placement tests capacity before writing. These checks also apply in standard gameplay.

**Source**  `src/fieldmap.c:884` · `src/rogue_adventurepaths.c:29` · `src/data/tilesets/headers.h:280`

[Back to contents](#contents)

## Data, saves and retired systems

**Check in game**  Use a duplicate v9 save. Put different Pokémon and markings at neighboring boundaries, save normally and reopen the same ROM. Use the automated storage tests for interrupted writes.

### Four save blocks · `FOUR_SAVE_BLOCKS`

The player, world, PC and Rogue roots have separate budgets of 1, 3, 8 and 3 sectors. A sector contains 4,084 data bytes and a 12-byte footer. Rogue progress and the hub return snapshot no longer borrow the end of PC storage. The save image includes the complete hub map. The schema is v9. Older v8 layouts are rejected.

**Source**  `src/rogue_save.c:38` · `src/save.c:18` · `include/global.h:717`  
**Checks**  `tools/test_unique_save.py:578` · `test/development.c:8`

### Interrupted writes and quicksaves · `FLASH_RECOVERY`

A 128 KiB flash image retains two rotating 15-sector saves. Sectors 30 and 31 extend the two copies. Hall of Fame keeps 28 and 29. Load checks logical IDs, counters, signatures, checksums and layout before selecting a complete copy. Ordinary and incremental writes use the same physical mapping. Old replay and Trainer Hill storage cannot claim those sectors.

The tests cover interrupted writes and recovery. Keep a backup of the matching in-game save before trying any new ROM. Emulator states also include RAM and code addresses.

**Source**  `src/save.c:28` · `src/rogue_save.c:38` · `src/berry_blender.c:2461`  
**Checks**  `tools/test_unique_save.py:578`

### PC capacity and labels · `PC_BOX_EXPANSION`

The early fork exposed 14 boxes while allocating 19 with storage shared elsewhere. The current layout exposes 15 boxes of 30, or 450 real slots. Box metadata stays in the PC block. Unrecognized wallpapers fall back to Forest. Test storing into and withdrawing from the last slot.

**Source**  `src/pokemon_storage_system.c:1732` · `include/pokemon_storage_system.h:34` · `src/save.c:49`  
**Checks**  `test/battle/item_effect/throw_ball.c:23`

### Shared boxed and party access · `MON_DATA_ACCESS`

The early fork already routed personality changes through the boxed setter. A boxed record is 60 bytes and a party record is 72. The shared reader and writer distinguish a real party member from a PC entry. Box levels derive from experience. Reads supply an explicit output argument where required. A neighboring record’s trainer ID must never affect a boxed stat.

The original custom stat arithmetic already added ten base points per unit. The current compact stat fields each use three bits. A unique choice of three units fits that width.

**Source**  `src/pokemon.c:1907` · `include/pokemon_types.h:112` · `include/pokemon.h:452`  
**Checks**  `test/custom_catch.c:308` · `test/storage.c:6`

### Trainer names and naming dispatch · `TRAINER_NAME_STORAGE`

The compact record omits the independent seven-byte OT name. Reading it uses the current player name and writing it does nothing. Trainer IDs still drive ownership. Player, hub, party and PC naming use the naming screen dispatch. Existing nicknames remain individual.

**Source**  `src/pokemon.c:2055` · `src/naming_screen.c:34` · `src/menu_specialized.c:781`  
**Checks**  `tools/test_kleen.py:171`

### PC markings · `PC_MARKING_BITS`

Four marking bits share storage with ribbon flags. OK commits just those symbols. B and Cancel discard the draft. A carried Pokémon is updated instead of the occupied slot underneath it. Verify the neighboring ribbon bits after a move.

**Source**  `src/pokemon_storage_system.c:6895` · `src/pokemon.c:2066` · `src/development.c:569`  
**Checks**  `tools/test_kleen.py:76`

### Retired Emerald features · `RETIRED_SYSTEMS`

Unused fusion storage, Pokémon Jump, HGSS Dex, old Pokéblock Case and feeders, mail, broadcast and base registry, record mixing, Mystery Gift, e-Reader and several legacy NPC activities were removed or disconnected. Some numeric slots and script stubs remain for compatibility. Separate Kyurem forms, room tiles and Rogue systems remain. The retirement manifest lists exact paths.

The exact removed paths and expected file hashes are in `tools/retired_files.txt`. A source overlay cannot delete old files. The launcher checks them and stops on conflicting edits before the build.

**Source**  `tools/retired_files.txt:1` · `tools/cleanup_retired.py:10` · `Makefile:284`  
**Checks**  `tools/test_kleen.py:87`

### Stable script numbers after cleanup · `SCRIPT_NUMBER_STABILITY`

Removed special functions still occupy their original numbers. Their shared replacement reports failure and clears the result variable. A later Rogue script still calls the same function even when older features disappear. Cable Club keeps the trade and battle choices. International names in surviving records use their own copy helper after the TV code was removed.

**Source**  `data/specials.inc:10` · `src/frontier_util.c:2150` · `src/battle_tower.c:1436`

### Hub decorations and naming · `HUB_DECORATIONS`

The home step callback handles interactive tiles once per step without maintaining legacy visitor records. Balloons, doors, mats and room decoration actions remain independent of the retired Secret Base registry. Hub naming stays available.

**Source**  `src/decoration.c:670` · `src/field_tasks.c:46` · `data/maps/Rogue_Interior_Home/scripts.pory:6`

### Enigma Berry and bag Pokéblocks · `BAG_POKEBLOCKS`

Enigma is an ordinary berry at ID 585. The old placeholder at 592 is retired. Rogue’s market blenders create bag items and route scattering consumes the selected item. Legacy feeder and e-Reader payloads are gone. Nature flavor preferences still apply to held berries.

**Source**  `src/battle_util.c:7535` · `src/item_menu_icons.c:685` · `src/berry_blender.c:43`  
**Checks**  `tools/test_kleen.py:87` · `tools/test_unique_save.py:757`

### Berry picture bounds · `BERRY_PICTURE_BOUNDS`

The picture loader checks the array length before reading artwork. It falls back to entry zero for an invalid index. Regular Enigma uses the ordinary berry picture. The retired e-Reader slot no longer has a separate picture entry. The save-side BerryTree layout also keeps the word stride expected by ARM GCC.

**Source**  `src/item_menu_icons.c:685`

[Back to contents](#contents)

## Debugging, maintenance and tests

**Check in game**  Run Build.cmd with A for both test layers. Use a separate save copy for the Debug editors. Check one cancelled edit and one confirmed edit, then reopen the same Pokémon.

### Debug access and native commands · `DEBUG_MENU_ACCESS`

Debug builds always offer Start → Debug in the hub and on runs. Hold R and press Start to open the grid directly. The standard build hides the tools. Both builds ignore the retired access preference in older saves. Native commands handle unsigned variables, gift IVs, shiny and ability choices, move 255, Pokédex rebuild and picker cancellation.

**Source**  `src/development.c:5` · `src/debug.c:1156` · `src/start_menu.c:361`  
**Checks**  `test/development.c:6`

### Live battle inspector · `BATTLE_INSPECTOR`

Queue a single opening from Battle Debug or use Select during command selection. With L=A, hold R and press Select. L/R changes battler. Only the edited field is committed. Temporary Transform and Mimic moves cannot leak back. Perish Song, Sure Hit, item IDs and hazard layers have separate limits.

**Source**  `src/battle_debug.c:2065` · `src/debug.c:1143` · `src/battle_controller_player.c:274`  
**Checks**  `test/development.c:283`

### Party Editor · `PARTY_EDITING`

Edit a draft across identity, traits, moves, item, capture ball, stat additions, IVs and EVs. L/R changes page. Select moves to another non-Egg. Start then A applies and B then A discards. Gaps and illegal EV totals are rejected together. Replacing a move resets its PP Ups. An explicit commit can persist to the matching hub snapshot.

**Source**  `src/development.c:113` · `src/debug.c:95` · `src/battle_debug.c:2080`  
**Checks**  `test/development.c:124`

### Unique Editor · `UNIQUE_EDITING`

Edit the pending encounter’s moves, types, traits and stat bonuses. Expired slots are skipped. A fixed gift stays authored until explicitly converted. All proposed changes are validated before the game writes them. Test the actual encounter after applying.

**Source**  `src/development.c:354` · `src/debug.c:712`  
**Checks**  `test/development.c:350`

### Editor and lab searches · `EDITOR_FILTERS`

A opens a list and Select opens filters. Moves combine initial, family, type and category. Select resets controls inside the filter view. B leaves the prior results intact. Results move by one vertically, seven horizontally or fifty with L/R. Species scrolling accelerates in stages.

**Source**  `src/development.c:921` · `include/development.h:43`  
**Checks**  `test/development.c:438`

### Animation Lab · `ANIMATION_LAB_CONTROLS`

Temporary actors can play regular, Z, Max and G-Max moves and transformations in singles or doubles. Start plays or replays. A pauses and Right steps. L/R changes move and B returns. Slow, loop and phase settings are independent. Frame and peak resource counters describe playback only. Damage, legality and ability triggers require a battle test.

**Source**  `src/development_anim.c:70` · `src/development.c:57` · `src/debug.c:688`  
**Checks**  `test/development.c:223` · `tools/test_kleen_ui.py:273`

### Sprite viewer · `SPRITE_VIEWER_CONTROLS`

Pick a species and use L/R for back/front animations, Start for shiny and Select for gender. A reaches form and position controls. Switching cancels stale sprite tasks. The follower has a 64×64 interior and can display No sprite. Returning must restore the live map’s follower choice.

**Source**  `src/debug.c:3968` · `src/pokemon_debug.c:970` · `src/pokemon_animation.c:558`  
**Checks**  `test/development.c:526` · `tools/test_kleen_ui.py:273`

### Generation-based move pools · `GENERATION_LEARNSETS`

Nine generation files separate level moves, tutors and competitive sets. The parent includes definitions first and indexed entries second, allowing cross-generation aliases. Do not put an include guard in a child. Stage generated exports separately so splitting them cannot erase custom forms or move additions.

The profile files live under `src/data/rogue_pokemon_profiles/`. The split preserves a separate Z-A file for form aliases. Changing a level alone does not change move power or targeting.

**Source**  `src/data/rogue_pokemon_profiles.h:1364` · `src/data/rogue_pokemon_profiles/za_megas.h:1` · `src/data/rogue_pokemon_profiles/gen_5.h:49760`

### Build, tests and cleanup · `BUILD_WORKFLOW`

Build.cmd asks for N, Y or A for coverage, then N or D for the build. It checks retired paths before compiling. The Makefile separates standard and debug object trees and tracks generated inputs. Eight Python suites exercise ARM code through Unicorn. C scenarios use mGBA. The status reporter distinguishes passed, failed, pending and known failures. Review the first logged error and the final exit code.

The launcher is in the Windows kit outside this source tree. Read `START HERE.txt` for its two prompts. The test scripts under `tools/` and the C scenarios under `test/` remain separate.

**Source**  `Makefile:284` · `tools/rogue_test_report.py:2` · `src/fieldmap.c:894`  
**Checks**  `test/test_runner.c:12` · `test/test_runner_battle.c:18`

### Battle test corrections and coverage · `BATTLE_TEST_COVERAGE`

The C suite adds cases and updates older assumptions about forms, item restrictions, priority, switching, turn order, residual effects and move data. A scenario records an expectation. It does not by itself establish that Kleen introduced the underlying rule. The test runner supplies secondary abilities to actual incoming slots and separates recorded events from rendered playback.

**Source**  `src/battle_controller_recorded_opponent.c:496` · `src/battle_controller_recorded_player.c:504` · `src/battle_main.c:3119`  
**Checks**  `test/test_runner_battle.c:1653` · `test/test_runner.c:12`

### VS Code and private headers · `CLANGD_HEADERS`

The WSL workspace uses clangd and the compile database. Refresh it after moving the tree. Opened alone, the private overview header lacked the parent controller’s prior declarations. A file-specific clangd rule supplies those includes. The ROM still compiles the implementation only through the player controller.

The screenshot’s U is the Git decoration for an untracked file. Include this private header in any Git snapshot you intend to build elsewhere. The 9+ badge is the separate Problems count.

**Source**  `.clangd:71` · `src/battle_controller_player.c:260` · `tools/refresh_clangd.py:47`

### Title and attribution · `TITLE_AND_CREDITS`

The title identifies the fork as 2.1.1 Kleen. The public label is independent of the save schema. The credits identify the custom work and acknowledge bassforte123’s traits system. Expansion-dev and rebalance are donor references, separate from the starting fork.

**Source**  `src/data/rogue_strings.h:2` · `src/data/credits.h:1` · `Makefile:432`

[Back to contents](#contents)

## Dynamic Mons and Uniques

**The original idea survives in two different places.** The dynamic pools still tell the generator what it may choose. Today’s Unique record describes what it actually chose. Reordering candidates can change a future roll, but an existing individual no longer decodes its three attacks through the current list.

Search `DYNAMIC_MON_POOLS` for the lists and roller, `UNIQUE_IDENTITY` for the saved result, `UNIQUE_TYPES_AND_STATS` for its type and stat choices and `UNIQUE_RARITY_ROLLS` for eligibility and timers.

### What survived the first fork

| Expansion choices | expansion-dev | rebalance | First fork | Current | Common to first and current |
| --- | --- | --- | --- | --- | --- |
| Moves | 63 | 63 | 75 | 75 | 75 |
| Abilities | 63 | 63 | 63 | 63 | 60 |

Counts are distinct candidates in the expansion parts of `sDynamicCustomMonMoves` and `sDynamicCustomMonAbilities` in `src/rogue_gifts.c`. The two later references contain identical sets for these two lists. A species can have fewer eligible choices after filtering.

**20 moves in both Kleen copies and absent from both comparison lists**  Body Press, Boomburst, Dragon Energy, Dynamic Punch, Fickle Beam, Flower Trick, Frost Breath, Inferno, Make It Rain, Mind Blown, Power Trip, Rage Fist, Shed Tail, Shell Smash, Steel Beam, Stored Power, Storm Throw, Thousand Arrows, Victory Dance, Zap Cannon.

**13 abilities in both Kleen copies and absent from both comparison lists**  Aerilate, Corrosion, Earth Eater, Galvanize, Ice Scales, Imposter, Magic Guard, Motor Drive, Pixilate, Refrigerate, Storm Drain, Tera Shell, Triage.

**Added to the ability pool since the import**  Competitive, Teravolt, Turboblaze.  
**Removed from that pool**  Mold Breaker, Power Of Alchemy, Unaware. This changes future selections. The abilities themselves can still exist in other systems.

### How a roll becomes an individual

| Rarity | Outcomes before lab checks | Requested extra moves | Ability choice |
| --- | --- | --- | --- |
| Common | 6 of 21 | 2 | No random ability override |
| Rare | 6 of 21 | 1 | Either primary or innate |
| Epic | 9 of 21 | 3 | Primary, innate or both |
| Exotic | 0 of 21 | Defined by the authored gift | The separate gift path remains in the source |

The generator removes level-up and tutor moves, picks a remaining move and removes it before the next draw. An empty set ends selection early. The lab checks can downgrade an Epic result to Rare and then to Common. The preview and encounter must agree even if an innate is still locked.

| Field | First saved implementation | Current implementation |
| --- | --- | --- |
| Moves | Three eight-bit indices, with zero meaning absent | Three ten-bit move IDs plus two identifier flags |
| Abilities | One six-bit candidate index in the compressed dynamic record | Nine bits each for primary and innate IDs in `UniqueTraits` |
| Typing | Two custom type fields and a mask in the Pokémon accessor | Two flags choose which of the first two rolled moves supply types. The resulting type bytes are applied to the individual. |
| Stats | Six four-bit fields and ten base points per unit | Six selection bits in the roll and three-bit units on the Pokémon. Each chosen stat receives three units. |
| Identity | The dynamic ID depended on the candidate tables | A separate 32-bit traits word also contains the custom-innate flag, two rarity bits and three reserved bits. The permanent activation bit is stored separately. |

The old fields and calculations show that custom types and stat changes were already being developed. The old compressed record could not by itself describe the current complete roll. The new generator ties those choices to the saved Pokémon and its preview.

**Follow one example.** Start at `RogueGift_CreateDynamicMonId` in `src/rogue_gifts.c`. Follow `struct UniqueTraits` into `include/pokemon_types.h`. Then use `UNIQUE_COLORS`, `UNIQUE_PC_MENU`, `RUN_CATCH_FLOW` and `SAFARI_RECONSTRUCTION` to compare the same individual at each step. An unusual color alone does not establish a shiny flag.

[Back to contents](#contents)

## Move data comparison

These are the existing move entries whose assigned fields differ in `src/data/battle_moves.h`. A dash means the first table omitted that field. Separate script and damage changes also have their own entries above.

| Move | Field | First fork | Current | Search |
| --- | --- | --- | --- | --- |
| Sky Attack | `highCritRatio` | — | TRUE | `MOVE_TABLE_FIXES` |
| Avalanche | `target` | MOVE_TARGET_BOTH | MOVE_TARGET_SELECTED | `MOVE_TABLE_FIXES` |
| Roar Of Time | `accuracy` | 90 | 100 | `ROAR_OF_TIME_ATTACK` |
| Roar Of Time | `effect` | EFFECT_RECHARGE | EFFECT_HIT | `ROAR_OF_TIME_ATTACK` |
| Roar Of Time | `power` | 150 | 130 | `ROAR_OF_TIME_ATTACK` |
| Roar Of Time | `target` | MOVE_TARGET_SELECTED | MOVE_TARGET_BOTH | `ROAR_OF_TIME_ATTACK` |
| Freeze Shock | `accuracy` | 90 | 100 | `ICE_CHARGE_MOVES` |
| Freeze Shock | `effect` | EFFECT_TWO_TURNS_ATTACK | EFFECT_FREEZE_SHOCK | `ICE_CHARGE_MOVES` |
| Ice Burn | `accuracy` | 90 | 100 | `ICE_CHARGE_MOVES` |
| Ice Burn | `effect` | EFFECT_TWO_TURNS_ATTACK | EFFECT_ICE_BURN | `ICE_CHARGE_MOVES` |
| Mat Block | `pp` | 15 | 10 | `MOVE_TABLE_FIXES` |
| Core Enforcer | `target` | MOVE_TARGET_SELECTED | MOVE_TARGET_BOTH | `CORE_ENFORCER_SPREAD` |
| Psychic Fangs | `pp` | 15 | 10 | `MOVE_TABLE_FIXES` |
| Springtide Storm | `target` | MOVE_TARGET_SELECTED | MOVE_TARGET_BOTH | `MOVE_TABLE_FIXES` |
| Mountain Gale | `pp` | 5 | 10 | `MOVE_TABLE_FIXES` |
| Victory Dance | `pp` | 20 | 10 | `MOVE_TABLE_FIXES` |
| Bitter Malice | `pp` | 15 | 10 | `MOVE_TABLE_FIXES` |
| Lunar Blessing | `pp` | 10 | 5 | `MOVE_TABLE_FIXES` |
| Take Heart | `pp` | 10 | 15 | `MOVE_TABLE_FIXES` |
| Doodle | `target` | MOVE_TARGET_BOTH | MOVE_TARGET_SELECTED | `MOVE_TABLE_FIXES` |
| Electro Shot | `twoTurnMove` | — | TRUE | `CHARGE_ANIMATION` |
| Mighty Cleave | `effect` | EFFECT_FEINT | EFFECT_HIT | `MOVE_TABLE_FIXES` |
| Mighty Cleave | `ignoresProtect` | — | TRUE | `MOVE_TABLE_FIXES` |
| Mighty Cleave | `secondaryEffectChance` | 100 | 0 | `MOVE_TABLE_FIXES` |

### New move IDs

| ID | Move | Power | Accuracy | PP | Targets | Search |
| --- | --- | --- | --- | --- | --- | --- |
| 848 | Absolute Zero | 100 | Always hits | 10 | Both foes | `ABSOLUTE_ZERO_ATTACK` |
| 849 | Wyrmfire | 90 | 95 | 10 | Both foes | `WYRMFIRE_EFFECT` |
| 850 | Nihil Light | 100 | 100 | 10 | Both foes, preview path | `NIHIL_LIGHT_REPLACEMENT` |
| 851 | Swirling Blade | 70 | 100 | 15 | Selected target | `SWIRLING_BLADE_MOVE` |

The ID constants are in `include/constants/moves.h`. Absolute Zero uses the zero-accuracy convention for a guaranteed hit. The conditional category, Wyrmfire’s defensive matchup and Roar of Time’s turn-order effects also require the battle code. Electro Ball’s alternate calculation lives outside this table.

[Back to contents](#contents)

## Mega roster and mastery rewards

Search `MEGA_ROSTER`, `PREVIEW_ONLY_MEGAS`, `MASTERY_REWARDS` or `GENERATION_LEARNSETS`. The table joins the species definitions, form changes, innate table, preview settings and mastery reward data. The **line** column points into `src/data/pokemon/species_info/za_megas.h`. **Mastery** names the family key attached to the stone reward. A preview row describes dormant data with the supplied settings.

Stats are HP / Attack / Defense / Sp. Atk / Sp. Def / Speed. A repeated ability is printed once. Shared stones can unlock more than one battle form.

### Enabled · 35 forms and 34 stones

| ID | Form | Stone | Mastery | Type | Ability | Innate | Stats | Line |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1526 | Clefable Mega | Clefablite | Cleffa | Fairy/Flying | Magic Bounce | Misty Surge | 95/80/93/135/110/70 | 3 |
| 1527 | Victreebel Mega | Victreebelite | Bellsprout | Grass/Poison | Innards Out | Triage | 80/125/85/135/95/70 | 54 |
| 1528 | Starmie Mega | Starminite | Staryu | Water/Psychic | Huge Power | Dazzling | 60/100/105/130/105/120 | 104 |
| 1529 | Dragonite Mega | Dragoninite | Dratini | Dragon/Flying | Multiscale | Gale Wings | 91/124/115/145/125/100 | 154 |
| 1530 | Meganium Mega | Meganiumite | Chikorita | Grass/Fairy | Mega Sol | Triage | 80/92/115/143/115/80 | 204 |
| 1531 | Feraligatr Mega | Feraligite | Totodile | Water/Dragon | Dragonize | Strong Jaw | 85/160/125/89/93/78 | 255 |
| 1532 | Skarmory Mega | Skarmorite | Skarmory | Steel/Flying | Stalwart | Rough Skin | 65/140/110/40/100/110 | 307 |
| 1533 | Froslass Mega | Froslassite | Snorunt | Ice/Ghost | Snow Warning | Infiltrator | 70/80/70/140/100/120 | 357 |
| 1534 | Emboar Mega | Emboarite | Tepig | Fire/Fighting | Mold Breaker | Rock Head | 110/148/75/110/110/75 | 408 |
| 1535 | Excadrill Mega | Excadrite | Drilbur | Ground/Steel | Piercing Drill | Sand Veil | 110/165/100/65/65/103 | 459 |
| 1536 | Scolipede Mega | Scolipite | Venipede | Bug/Poison | Shell Armor | Swift Swim | 60/140/149/75/99/62 | 510 |
| 1537 | Scrafty Mega | Scraftinite | Scraggy | Dark/Fighting | Intimidate | Infiltrator | 65/130/135/55/135/68 | 560 |
| 1538 | Eelektross Mega | Eelektrossite | Tynamo | Electric | Eelevate | Transistor | 85/145/80/135/90/80 | 611 |
| 1539 | Chandelure Mega | Chandelurite | Litwick | Ghost/Fire | Infiltrator | Tinted Lens | 60/75/110/175/110/90 | 662 |
| 1540 | Chesnaught Mega | Chesnaughtite | Chespin | Grass/Fighting | Bulletproof | Iron Barbs | 88/137/172/74/115/44 | 713 |
| 1541 | Delphox Mega | Delphoxite | Fennekin | Fire/Psychic | Levitate | Chlorophyll | 75/69/72/159/125/134 | 763 |
| 1542 | Greninja Mega | Greninjite | Froakie | Water/Dark | Protean | Infiltrator | 72/125/77/133/81/142 | 813 |
| 1543 | Pyroar Mega | Pyroarite | Litleo | Fire/Normal | Fire Mane | Intimidate | 86/88/92/129/86/126 | 859 |
| 1544 | Malamar Mega | Malamarite | Inkay | Dark/Psychic | Contrary | Simple | 86/102/88/98/120/88 | 909 |
| 1545 | Dragalge Mega | Dragalgite | Skrelp | Poison/Dragon | Regenerator | Stakeout | 65/85/105/132/163/44 | 959 |
| 1546 | Hawlucha Mega | Hawluchanite | Hawlucha | Fighting/Flying | No Guard | Electric Surge | 78/137/100/74/93/118 | 1009 |
| 1547 | Floette Mega | Floettite | Flabebe | Fairy | Fairy Aura | Triage | 74/85/87/155/148/102 | 1059 |
| 1548 | Barbaracle Mega | Barbaracite | Binacle | Rock/Fighting | Tough Claws | Storm Drain | 72/140/130/64/106/88 | 1110 |
| 1550 | Drampa Mega | Drampanite | Drampa | Normal/Dragon | Berserk | Dragons Maw | 78/85/110/160/116/36 | 1208 |
| 1551 | Falinks Mega | Falinksite | Falinks | Fighting | Defiant | Simple | 65/135/135/70/65/100 | 1258 |
| 1555 | Raichu Mega X | Raichunite X | Pichu | Electric | Electric Surge | Quick Feet | 60/135/95/90/95/110 | 1444 |
| 1556 | Raichu Mega Y | Raichunite Y | Pichu | Electric | No Guard | Quick Feet | 60/100/55/160/80/130 | 1494 |
| 1557 | Chimecho Mega | Chimechite | Chingling | Psychic/Steel | Levitate | Magic Bounce | 75/50/110/135/120/65 | 1544 |
| 1559 | Staraptor Mega | Staraptite | Starly | Fighting/Flying | Contrary | Aerilate | 85/140/100/60/90/110 | 1643 |
| 1562 | Golurk Mega | Golurkite | Golett | Ground/Ghost | Unseen Fist | Scrappy | 89/159/105/70/105/55 | 1784 |
| 1563 | Meowstic Male Mega | Meowsticite | Espurr | Psychic | Trace | Synchronize | 74/48/76/143/101/124 | 1835 |
| 1564 | Meowstic Female Mega | Meowsticite | Espurr | Psychic | Trace | Synchronize | 74/48/76/143/101/124 | 1885 |
| 1565 | Crabominable Mega | Crabominite | Crabrawler | Fighting/Ice | Iron Fist | Refrigerate | 97/157/122/62/107/33 | 1935 |
| 1569 | Scovillain Mega | Scovillainite | Capsakid | Grass/Fire | Spicy Spray | Solar Power | 65/138/85/138/85/75 | 2118 |
| 1574 | Glimmora Mega | Glimmoranite | Glimmet | Rock/Poison | Adaptability | Poison Touch | 83/90/105/150/96/101 | 2333 |

### Preview only · 14 forms and 11 stones

| ID | Form | Stone | Mastery | Type | Ability | Innate | Stats | Line |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1549 | Zygarde Mega | Zygardite | Zygarde | Dragon/Ground | Aura Break | Inner Focus | 216/70/91/216/85/100 | 1161 |
| 1552 | Heatran Mega | Heatranite | Heatran | Fire/Steel | Water Compaction | White Smoke | 91/120/106/175/141/67 | 1305 |
| 1553 | Darkrai Mega | Darkranite | Darkrai | Dark | Bad Dreams | Infiltrator | 70/120/130/165/130/85 | 1351 |
| 1554 | Zeraora Mega | Zeraorite | Zeraora | Electric | Volt Absorb | Surge Surfer | 88/157/75/147/80/153 | 1399 |
| 1558 | Absol Mega Z | Absolite Z | Absol | Dark/Ghost | Sharpness | Super Luck | 65/154/60/75/60/151 | 1596 |
| 1560 | Garchomp Mega Z | Garchompite Z | Gible | Dragon | Levitate | Battle Armor | 108/130/85/141/85/151 | 1693 |
| 1561 | Lucario Mega Z | Lucarionite Z | Riolu | Fighting/Steel | Aura Guard | Iron Fist | 70/100/70/164/70/151 | 1738 |
| 1566 | Golisopod Mega | Golisopite | Wimpod | Bug/Steel | Tough Claws | Regenerator | 75/150/175/70/120/40 | 1984 |
| 1567 | Magearna Mega | Magearnite | Magearna | Steel/Fairy | Soul Heart | Battle Armor | 80/125/115/170/115/95 | 2028 |
| 1568 | Magearna Original Color Mega | Magearnite | Magearna | Steel/Fairy | Soul Heart | Battle Armor | 80/125/115/170/115/95 | 2073 |
| 1570 | Baxcalibur Mega | Baxcalibrite | Frigibax | Dragon/Ice | Thermal Exchange | Own Tempo | 115/175/117/105/101/87 | 2165 |
| 1571 | Tatsugiri Curly Mega | Tatsugirinite | Tatsugiri | Dragon/Water | Special Order | Shell Armor | 68/65/90/135/125/92 | 2207 |
| 1572 | Tatsugiri Droopy Mega | Tatsugirinite | Tatsugiri | Dragon/Water | Special Order | Shell Armor | 68/65/90/135/125/92 | 2249 |
| 1573 | Tatsugiri Stretchy Mega | Tatsugirinite | Tatsugiri | Dragon/Water | Special Order | Shell Armor | 68/65/90/135/125/92 | 2291 |

The 36 added mastery records are in `src/data/rogue/quests/kleen_2_1_masteries.json`. Existing families can also receive stones through `default_masteries.json`. Setting `KLEEN_PREVIEW_MEGAS` affects availability and rewards. IDs stay in place in both builds.

[Back to contents](#contents)

## Idle registration index

Use `IDLE_PLAYBACK` for registration and the runtime, `IDLE_ASSETS` for the data declarations and packer, `IDLE_MOTION_PATHS` for travel and shadows, and `DARKRAI_PULSE` for the periodic glow.

The current five species headers contain **557 idle declarations**. Of these, **535** explicitly register both standard views, **11** only a front and **11** only a back. There are also **72 female front** and **69 female back** overrides. These are counts of source declarations. A shared macro such as Unown covers multiple forms. A view can use shared art or coordinates without its own extra sheet. A dash means the block has no explicit entry for that view.

The index follows source-file order. A later evolution may be defined with its earlier family, as Glaceon is in `gen_1.h`. The **line** points to `BATTLE_IDLE` in that header. For an exact species match, append the identifier shown to `SPECIES_`. Follow the view’s `.sheet` symbol into `src/data/mon_idle.h` to locate the asset under `graphics/pokemon/`.

**Timing.** “Loop 9” holds each pose for nine ticks. “Return 9” uses nine as its base with longer holds at the ends. “Pairs” alternates pose pairs. “Timeline” lists each pose followed by its hold in ticks. Breathing and glyph playback use the engine presets. A path can accompany any of these. See `include/mon_idle.h` for the playback macros.

[File 1](#species-file-1)  ·  [File 2](#species-file-2)  ·  [File 3](#species-file-3)  ·  [File 4](#species-file-4)  ·  [File 5](#species-file-5)

### Species file 1

`src/data/pokemon/species_info/gen_1.h` · 176 declarations

| Species suffix | Line | Front | Back | Overrides and notes |
| --- | --- | --- | --- | --- |
| `BULBASAUR` | 41 | Loop 9 | Loop 15 | — |
| `IVYSAUR` | 94 | Return 11 | Return 8 | — |
| `VENUSAUR` | 154 | Breathing | Breathing | ♀ front, ♀ back |
| `CHARMANDER` | 282 | Loop 10 | Loop 10 | — |
| `CHARMELEON` | 335 | Return 11 | Loop 14 | — |
| `CHARIZARD` | 394 | Timeline 1×13, 2×10, 3×12, 4×10 | Breathing | — |
| `SQUIRTLE` | 563 | Return 8 | Return 8 | — |
| `WARTORTLE` | 616 | Return 8 | Return 7 | — |
| `BLASTOISE` | 675 | Breathing | Return 8 | — |
| `CATERPIE` | 801 | Loop 11 | Loop 11 | — |
| `METAPOD` | 853 | Return 8 | Return 11 | — |
| `BUTTERFREE` | 914 | Return 6 + figure eight | Return 6 + figure eight | ♀ front Return 6, ♀ back Return 6 |
| `WEEDLE` | 999 | Return 7 | Return 7 | — |
| `KAKUNA` | 1052 | Return 7 | Return 7 | — |
| `BEEDRILL` | 1116 | Return 5 + figure eight | Return 5 + figure eight | wing beat, left start, shadow, top 6, drop 4 |
| `PIDGEY` | 1209 | Loop 12 | Loop 12 | — |
| `PIDGEOTTO` | 1261 | Breathing | Breathing | — |
| `PIDGEOT` | 1323 | Breathing | Breathing | wing beat |
| `RATTATA` | 1432 | Return 11 | Return 11 | ♀ front, ♀ back |
| `RATICATE` | 1476 | Return 11 | Loop 15 | ♀ front, ♀ back |
| `SPEAROW` | 1605 | Return 7 | Return 7 | — |
| `FEAROW` | 1658 | Breathing | Breathing | wing beat |
| `EKANS` | 1713 | Return 8 | Return 7 | — |
| `ARBOK` | 1766 | Breathing | Breathing | — |
| `PICHU` | 1822 | Return 8 | Return 8 | — |
| `PIKACHU` | 1894 | Return 8 | Return 8 | ♀ front, ♀ back |
| `RAICHU` | 2252 | Breathing | Breathing | ♀ front |
| `SANDSHREW` | 2367 | Return 7 | Return 11 | — |
| `SANDSLASH` | 2407 | Return 7 | Return 10 | — |
| `NIDORAN_F` | 2534 | Loop 15 | Loop 15 | — |
| `NIDORINA` | 2587 | Return 7 | Return 7 | — |
| `NIDOQUEEN` | 2639 | Breathing | Breathing | — |
| `NIDORAN_M` | 2690 | Return 11 | Return 7 | — |
| `NIDORINO` | 2742 | Return 11 | Loop 15 | — |
| `NIDOKING` | 2794 | Timeline 1×17, 2×8, 3×7, 4×11, 3×8, 2×9 | Breathing | — |
| `CLEFFA` | 2861 | Return 11 | Loop 15 | — |
| `CLEFAIRY` | 2916 | Loop 14 | Loop 14 | — |
| `CLEFABLE` | 2970 | Return 7 | Return 7 | — |
| `VULPIX` | 3053 | Loop 13 | Loop 13 | — |
| `NINETALES` | 3088 | Breathing | Breathing | — |
| `IGGLYBUFF` | 3207 | Return 9 | Return 9 | — |
| `JIGGLYPUFF` | 3262 | Loop 15 | Return 11 | — |
| `WIGGLYTUFF` | 3316 | Return 9 | Return 9 | — |
| `ZUBAT` | 3369 | Return 5 | Return 5 | ♀ front, ♀ back, wing beat |
| `GOLBAT` | 3430 | Breathing | Breathing | ♀ front, ♀ back |
| `CROBAT` | 3488 | Breathing | Breathing | wing beat |
| `ODDISH` | 3544 | Return 10 | Return 11 | — |
| `GLOOM` | 3597 | Return 11 | Return 7 | ♀ front, ♀ back |
| `VILEPLUME` | 3655 | Return 7 | Return 11 | ♀ front, ♀ back |
| `BELLOSSOM` | 3712 | Loop 15 | Loop 15 | — |
| `PARAS` | 3768 | Loop 15 | Return 11 | — |
| `PARASECT` | 3824 | Return 11 | Return 11 | — |
| `VENONAT` | 3878 | Return 7 | Return 11 | — |
| `VENOMOTH` | 3933 | Loop 6 + figure eight | Return 6 + figure eight | left edge |
| `DIGLETT` | 4020 | Return 10 | Return 8 | — |
| `DUGTRIO` | 4055 | Return 7 | Loop 15 | — |
| `MEOWTH` | 4195 | Return 11 | Loop 8 | — |
| `PERSIAN` | 4237 | Breathing | Breathing | — |
| `PSYDUCK` | 4494 | Return 11 | Return 11 | — |
| `GOLDUCK` | 4546 | Return 7 | Return 7 | — |
| `MANKEY` | 4599 | Loop 15 | Return 11 | — |
| `PRIMEAPE` | 4652 | Return 8 | Breathing | — |
| `GROWLITHE` | 4775 | Return 7 | Return 11 | — |
| `ARCANINE` | 4815 | Timeline 1×16, 2×12, 3×13, 4×12 | Breathing | — |
| `POLIWAG` | 4947 | Return 11 | Return 7 | — |
| `POLIWHIRL` | 5001 | Loop 9 | Breathing | — |
| `POLIWRATH` | 5058 | Breathing | Breathing | — |
| `POLITOED` | 5112 | Return 11 | Return 11 | ♀ front, ♀ back |
| `ABRA` | 5172 | Return 7 | Breathing | — |
| `KADABRA` | 5226 | Breathing | Breathing | ♀ front, ♀ back |
| `ALAKAZAM` | 5293 | Breathing | Breathing | ♀ front, ♀ back |
| `MACHOP` | 5386 | Return 7 | Return 7 | — |
| `MACHOKE` | 5440 | Breathing | Breathing | — |
| `MACHAMP` | 5501 | Timeline 1×14, 2×10, 3×13, 4×10 | Breathing | — |
| `BELLSPROUT` | 5584 | Return 11 | Loop 15 | — |
| `WEEPINBELL` | 5636 | Return 7 | Return 7 | — |
| `VICTREEBEL` | 5689 | Timeline 1×12, 2×11, 3×13, 4×11 | Breathing | — |
| `TENTACOOL` | 5749 | Return 7 | Breathing | — |
| `TENTACRUEL` | 5802 | Timeline 1×11, 2×10, 3×13, 4×11 | Breathing | — |
| `GEODUDE` | 5914 | Return 11 | Loop 8 | — |
| `GRAVELER` | 5942 | Breathing | Breathing | — |
| `GOLEM` | 5975 | Breathing | Breathing | — |
| `PONYTA` | 6145 | Return 7 | Return 7 | — |
| `RAPIDASH` | 6174 | Breathing | Breathing | — |
| `SLOWPOKE` | 6325 | Return 7 | Return 7 | — |
| `SLOWBRO` | 6368 | Return 11 | Breathing | — |
| `SLOWKING` | 6410 | Breathing | Breathing | — |
| `MAGNEMITE` | 6607 | Return 9 + small eight | Return 11 + small eight | — |
| `MAGNETON` | 6665 | Breathing + small eight | Return 11 + small eight | — |
| `FARFETCHD` | 6784 | Loop 15 | Return 7 | — |
| `DODUO` | 6924 | Return 10 | Return 7 | ♀ front, ♀ back |
| `DODRIO` | 6981 | Breathing | Breathing | ♀ front, ♀ back |
| `SEEL` | 7038 | Loop 14 | Return 7 | — |
| `DEWGONG` | 7090 | Breathing | Breathing | — |
| `GRIMER` | 7174 | Return 7 | Return 10 | — |
| `MUK` | 7206 | Breathing | Breathing | — |
| `SHELLDER` | 7325 | Return 7 | Return 7 | — |
| `CLOYSTER` | 7380 | Return 10 + hover | Return 10 + hover | — |
| `GASTLY` | 7433 | Breathing | Return 7 | — |
| `HAUNTER` | 7486 | Return 7 | Breathing | — |
| `GENGAR` | 7554 | Return 7 | Return 7 | — |
| `ONIX` | 7679 | Breathing | Breathing | — |
| `STEELIX` | 7741 | Timeline 1×16, 2×12, 3×14, 4×12 | Breathing | ♀ front, ♀ back |
| `DROWZEE` | 7843 | Return 7 | Return 7 | — |
| `HYPNO` | 7896 | Loop 14 | Return 8 | ♀ front, ♀ back |
| `KRABBY` | 7954 | Return 11 | Loop 15 | — |
| `KINGLER` | 8014 | Breathing | Breathing | — |
| `VOLTORB` | 8124 | Return 7 | Return 9 | — |
| `ELECTRODE` | 8152 | Return 11 | Return 11 | — |
| `EXEGGCUTE` | 8256 | Loop 15 | Loop 15 | — |
| `EXEGGUTOR` | 8316 | Breathing | Breathing | — |
| `CUBONE` | 8406 | Return 8 | Return 8 | — |
| `MAROWAK` | 8466 | Return 10 | Return 11 | — |
| `TYROGUE` | 8546 | Return 11 | Return 10 | — |
| `HITMONLEE` | 8601 | Breathing | Breathing | — |
| `HITMONCHAN` | 8652 | Return 7 | Return 7 | — |
| `HITMONTOP` | 8704 | Return 10 | Return 7 | — |
| `LICKITUNG` | 8759 | Breathing | Breathing | — |
| `KOFFING` | 8868 | Breathing | Breathing | — |
| `WEEZING` | 8933 | Breathing | Breathing | — |
| `RHYHORN` | 9020 | Return 10 | Breathing | ♀ front, ♀ back |
| `RHYDON` | 9076 | Breathing | Breathing | ♀ front, ♀ back |
| `HAPPINY` | 9188 | Loop 15 | Return 11 | — |
| `CHANSEY` | 9243 | Return 9 | Return 9 | — |
| `BLISSEY` | 9297 | Return 7 | Return 7 | — |
| `TANGELA` | 9351 | Return 7 | Return 7 | — |
| `KANGASKHAN` | 9462 | Breathing | Breathing | — |
| `HORSEA` | 9546 | Return 7 | Return 7 | — |
| `SEADRA` | 9600 | Return 7 | Return 7 | — |
| `KINGDRA` | 9657 | Breathing | Breathing | — |
| `GOLDEEN` | 9712 | Breathing | Breathing | ♀ front, ♀ back |
| `SEAKING` | 9769 | Return 7 | Breathing | ♀ front, ♀ back |
| `STARYU` | 9829 | Return 7 | Return 7 | — |
| `STARMIE` | 9883 | Loop 9 + hover | Loop 9 | — |
| `MIME_JR` | 9943 | Return 7 | Return 7 | — |
| `MR_MIME` | 10006 | Return 7 | Return 7 | — |
| `SCYTHER` | 10145 | Loop 14 | Return 7 | ♀ front |
| `SCIZOR` | 10210 | Breathing | Breathing | ♀ front |
| `SMOOCHUM` | 10352 | Loop 9 | Loop 9 | — |
| `JYNX` | 10406 | Return 11 | Return 7 | — |
| `ELEKID` | 10462 | Return 10 | Return 10 | — |
| `ELECTABUZZ` | 10517 | Return 11 | Loop 15 | — |
| `MAGBY` | 10625 | Return 8 | Return 11 | — |
| `MAGMAR` | 10679 | Return 8 | Return 8 | — |
| `PINSIR` | 10792 | Breathing | Breathing | — |
| `TAUROS` | 10888 | Breathing | Breathing | — |
| `MAGIKARP` | 11018 | Return 7 | Return 7 | ♀ front, ♀ back |
| `GYARADOS` | 11081 | Breathing | Breathing | ♀ front, ♀ back |
| `LAPRAS` | 11179 | Breathing | Breathing | — |
| `DITTO` | 11260 | Return 10 | Return 10 | — |
| `EEVEE` | 11320 | Return 11 | Return 11 | ♀ front, ♀ back |
| `VAPOREON` | 11411 | Return 9 | Return 9 | — |
| `JOLTEON` | 11462 | Return 7 | Return 7 | — |
| `FLAREON` | 11513 | Return 11 | Loop 15 | — |
| `ESPEON` | 11565 | Return 7 | Return 9 | — |
| `UMBREON` | 11616 | Return 8 | Return 8 | — |
| `LEAFEON` | 11669 | Loop 15 | Return 10 | — |
| `GLACEON` | 11720 | — | Return 11 | — |
| `PORYGON` | 11823 | Return 7 | Return 9 | — |
| `PORYGON2` | 11877 | Return 10 | Return 10 | — |
| `PORYGON_Z` | 11932 | Return 7 | Return 7 | — |
| `OMANYTE` | 11988 | Return 7 | Return 7 | — |
| `OMASTAR` | 12040 | Return 7 | Return 7 | — |
| `KABUTO` | 12093 | Return 7 | Return 9 | — |
| `KABUTOPS` | 12145 | Return 7 | Breathing | — |
| `AERODACTYL` | 12205 | Breathing | Breathing | wing beat |
| `MUNCHLAX` | 12297 | Return 8 | Return 8 | — |
| `SNORLAX` | 12359 | Breathing | Breathing | — |
| `ARTICUNO` | 12444 | Breathing | Breathing | — |
| `ZAPDOS` | 12544 | Breathing | Breathing | — |
| `MOLTRES` | 12639 | Breathing | Breathing | — |
| `DRATINI` | 12729 | Return 8 | Return 8 | — |
| `DRAGONAIR` | 12782 | Breathing | Breathing | — |
| `DRAGONITE` | 12835 | Breathing | Breathing | — |
| `MEWTWO` | 12898 | Breathing | Breathing | — |
| `MEW` | 13027 | Return 9 | Return 9 | — |

[Index](#idle-registration-index) · [Back to contents](#contents)

### Species file 2

`src/data/pokemon/species_info/gen_2.h` · 87 declarations

| Species suffix | Line | Front | Back | Overrides and notes |
| --- | --- | --- | --- | --- |
| `CHIKORITA` | 41 | Return 9 | Return 9 | — |
| `BAYLEEF` | 94 | Breathing | Return 7 | — |
| `MEGANIUM` | 147 | Breathing | Breathing | ♀ front, ♀ back |
| `CYNDAQUIL` | 206 | Pairs 3 | Pairs 3 | — |
| `QUILAVA` | 259 | Pairs 3 | Pairs 3 | — |
| `TYPHLOSION` | 317 | Breathing | Breathing | — |
| `TOTODILE` | 408 | Return 8 | Return 8 | — |
| `CROCONAW` | 462 | Return 7 | Return 7 | — |
| `FERALIGATR` | 515 | Breathing | Breathing | — |
| `SENTRET` | 571 | Return 11 | Return 11 | — |
| `FURRET` | 623 | Return 7 | Return 7 | — |
| `HOOTHOOT` | 676 | Loop 15 | Loop 15 | — |
| `NOCTOWL` | 728 | Return 7 | Breathing | — |
| `LEDYBA` | 781 | Return 7 | Return 7 | ♀ front, ♀ back |
| `LEDIAN` | 837 | Return 7 | Return 7 | ♀ front, ♀ back |
| `SPINARAK` | 895 | Return 7 | Return 11 | — |
| `ARIADOS` | 947 | Return 8 | Return 11 | — |
| `CHINCHOU` | 1001 | Return 9 | Return 9 | — |
| `LANTURN` | 1054 | Breathing | Breathing | — |
| `TOGEPI` | 1109 | Return 7 | Return 11 | — |
| `TOGETIC` | 1161 | Return 11 | Return 11 | — |
| `NATU` | 1271 | Return 11 | Return 7 | — |
| `XATU` | 1325 | Return 7 | Return 7 | ♀ front |
| `MAREEP` | 1380 | Return 11 | Return 11 | — |
| `FLAAFFY` | 1435 | Loop 15 | Return 11 | — |
| `AMPHAROS` | 1496 | Breathing | Return 11 | — |
| `AZURILL` | 1638 | Return 11 | Return 11 | — |
| `MARILL` | 1695 | Return 11 | Return 11 | — |
| `AZUMARILL` | 1751 | Return 7 | Return 7 | — |
| `BONSLY` | 1805 | Return 11 | Return 7 | — |
| `SUDOWOODO` | 1858 | Return 9 | Return 9 | ♀ front, ♀ back |
| `HOPPIP` | 1915 | Return 7 | Return 7 | — |
| `SKIPLOOM` | 1968 | Return 7 | Return 7 | — |
| `JUMPLUFF` | 2021 | Return 8 | Return 7 | — |
| `AIPOM` | 2075 | Return 11 | Return 11 | ♀ front, ♀ back |
| `SUNKERN` | 2184 | Return 11 | Return 11 | — |
| `SUNFLORA` | 2236 | Return 7 | Return 7 | — |
| `YANMA` | 2290 | Loop 7 + figure eight | Return 4 | wing beat, shadow |
| `WOOPER` | 2407 | Return 7 | Return 7 | ♀ front, ♀ back |
| `QUAGSIRE` | 2462 | Return 7 | Return 7 | ♀ front, ♀ back |
| `MURKROW` | 2595 | Return 11 | Return 10 | ♀ front, ♀ back, wing beat |
| `HONCHKROW` | 2657 | Loop 15 | Loop 15 | — |
| `MISDREAVUS` | 2711 | Return 9 | Return 7 | — |
| `UNOWN (shared)` | 2814 | Glyph | Glyph | — |
| `WYNAUT` | 3107 | Return 10 | Return 10 | — |
| `WOBBUFFET` | 3161 | Return 10 | Return 11 | ♀ front, ♀ back |
| `GIRAFARIG` | 3282 | Breathing | Breathing | ♀ front, ♀ back |
| `PINECO` | 3389 | Return 10 | Return 10 | — |
| `FORRETRESS` | 3441 | Return 9 + sway | Return 9 + sway | — |
| `DUNSPARCE` | 3494 | Return 8 | Return 7 | — |
| `GLIGAR` | 3615 | Breathing | Breathing | ♀ front, ♀ back |
| `SNUBBULL` | 3729 | Return 9 | Return 11 | — |
| `GRANBULL` | 3785 | Return 7 | Return 7 | — |
| `QWILFISH` | 3844 | Return 7 | Return 7 | — |
| `SHUCKLE` | 3974 | Return 9 | Return 7 | — |
| `HERACROSS` | 4034 | Return 9 | Breathing | ♀ front, ♀ back |
| `SNEASEL` | 4133 | Return 9 | Return 9 | ♀ front Return 11, ♀ back Return 7 |
| `WEAVILE` | 4192 | — | Return 7 | ♀ back |
| `TEDDIURSA` | 4327 | Return 8 | Return 9 | — |
| `URSARING` | 4379 | Breathing | Breathing | ♀ front, ♀ back |
| `SLUGMA` | 4527 | Return 10 | Return 10 | — |
| `MAGCARGO` | 4580 | Return 7 | Return 7 | — |
| `SWINUB` | 4633 | Loop 12 | Loop 12 | — |
| `PILOSWINE` | 4686 | Return 10 | Loop 14 | ♀ front, ♀ back |
| `CORSOLA` | 4804 | Return 7 | Return 7 | — |
| `REMORAID` | 4937 | Return 9 + hover | Return 9 + hover | — |
| `OCTILLERY` | 4990 | Return 7 | Breathing | ♀ front, ♀ back |
| `DELIBIRD` | 5048 | Loop 14 | Loop 15 | — |
| `MANTYKE` | 5102 | Return 11 | Return 7 | — |
| `MANTINE` | 5155 | Breathing | Breathing | — |
| `SKARMORY` | 5210 | Timeline 1×13, 2×7, 3×7, 4×10, 3×7, 2×7 | Breathing | — |
| `HOUNDOUR` | 5269 | Return 11 | Return 8 | — |
| `HOUNDOOM` | 5328 | Breathing | Breathing | ♀ front, ♀ back |
| `PHANPY` | 5419 | Return 11 | Loop 14 | — |
| `DONPHAN` | 5472 | Breathing | Breathing | ♀ front, ♀ back |
| `STANTLER` | 5529 | Breathing | Breathing | — |
| `SMEARGLE` | 5633 | Loop 15 | Return 11 | — |
| `MILTANK` | 5688 | Return 7 | Return 7 | — |
| `RAIKOU` | 5747 | Breathing | Breathing | — |
| `ENTEI` | 5806 | Breathing | Breathing | — |
| `SUICUNE` | 5865 | Breathing | Breathing | — |
| `LARVITAR` | 5918 | Return 11 | Return 11 | — |
| `PUPITAR` | 5970 | Return 7 | Return 11 | — |
| `TYRANITAR` | 6029 | Timeline 1×22, 2×10, 3×10, 4×12, 3×10, 2×10 | Breathing | — |
| `LUGIA` | 6123 | Timeline 1×9, 2×5, 3×5, 4×7, 3×5, 2×5 | Breathing | — |
| `HO_OH` | 6185 | Timeline 1×9, 2×6, 3×6, 4×9, 3×6, 2×6 | Breathing | — |
| `CELEBI` | 6246 | Return 8 | Return 8 | — |

[Index](#idle-registration-index) · [Back to contents](#contents)

### Species file 3

`src/data/pokemon/species_info/gen_3.h` · 99 declarations

| Species suffix | Line | Front | Back | Overrides and notes |
| --- | --- | --- | --- | --- |
| `TREECKO` | 41 | Loop 9 | Loop 9 | — |
| `GROVYLE` | 93 | Return 7 | Return 11 | — |
| `SCEPTILE` | 152 | Timeline 1×16, 2×12, 3×14, 4×10 | Return 8 | — |
| `TORCHIC` | 245 | Return 8 | Return 8 | ♀ back |
| `COMBUSKEN` | 300 | Return 7 | Return 10 | ♀ front, ♀ back |
| `BLAZIKEN` | 363 | Timeline 1×13, 2×10, 3×12, 4×9 | Return 7 | ♀ front |
| `MUDKIP` | 456 | Loop 15 | Loop 15 | — |
| `MARSHTOMP` | 508 | Return 7 | Return 7 | — |
| `SWAMPERT` | 567 | Timeline 1×19, 2×12, 3×16, 4×12 | Return 9 | — |
| `POOCHYENA` | 659 | Return 7 | Return 7 | — |
| `ZIGZAGOON` | 797 | Loop 14 | Return 11 | — |
| `WURMPLE` | 971 | Loop 15 | Return 11 | — |
| `SILCOON` | 1024 | Loop 15 | Loop 15 | — |
| `BEAUTIFLY` | 1077 | Loop 7 + figure eight | Loop 7 + figure eight | ♀ front Return 10, ♀ back Return 10 |
| `CASCOON` | 1133 | Return 7 | Return 7 | — |
| `DUSTOX` | 1186 | Loop 7 + figure eight | Loop 7 + figure eight | ♀ front Return 11, ♀ back Return 10 |
| `LOTAD` | 1245 | Loop 8 | Return 11 | — |
| `LOMBRE` | 1298 | Return 7 | Return 7 | — |
| `SEEDOT` | 1403 | Return 7 | Return 8 | — |
| `NUZLEAF` | 1456 | Return 7 | Return 7 | ♀ front, ♀ back |
| `TAILLOW` | 1568 | Return 11 | Loop 15 | — |
| `SWELLOW` | 1620 | Loop 14 | Return 11 | — |
| `WINGULL` | 1674 | Return 7 | Return 7 | — |
| `RALTS` | 1786 | Return 11 | Loop 15 | — |
| `KIRLIA` | 1838 | Return 11 | Return 11 | — |
| `SURSKIT` | 2067 | Return 10 | Loop 9 | — |
| `MASQUERAIN` | 2126 | — | Return 7 | — |
| `SHROOMISH` | 2181 | Return 7 | Return 7 | — |
| `BRELOOM` | 2235 | Return 11 | Loop 15 | — |
| `SLAKOTH` | 2288 | Loop 15 | Loop 15 | — |
| `VIGOROTH` | 2340 | — | Return 11 | — |
| `NINCADA` | 2441 | Loop 14 | Loop 14 | — |
| `NINJASK` | 2494 | Loop 3 + figure eight | Loop 3 + figure eight | shadow |
| `SHEDINJA` | 2547 | Return 9 | Return 9 | — |
| `WHISMUR` | 2601 | Return 10 | Return 7 | — |
| `LOUDRED` | 2653 | Loop 15 | Return 11 | — |
| `MAKUHITA` | 2755 | Return 9 | Return 10 | — |
| `NOSEPASS` | 2858 | Return 7 | Return 7 | — |
| `SKITTY` | 2965 | Return 7 | Return 7 | — |
| `DELCATTY` | 3018 | Return 10 | Return 10 | — |
| `SABLEYE` | 3080 | Loop 15 | Loop 15 | — |
| `MAWILE` | 3181 | Return 11 | — | — |
| `ARON` | 3269 | Return 11 | Loop 15 | — |
| `LAIRON` | 3322 | Return 7 | Return 7 | — |
| `MEDITITE` | 3467 | Return 7 | Return 7 | ♀ front, ♀ back |
| `MEDICHAM` | 3530 | — | Return 7 | ♀ back |
| `ELECTRIKE` | 3614 | Loop 15 | Loop 15 | — |
| `PLUSLE` | 3757 | Return 11 | Return 11 | — |
| `MINUN` | 3811 | Return 11 | Return 11 | — |
| `VOLBEAT` | 3870 | Loop 4 + figure eight | Loop 4 + figure eight | — |
| `ILLUMISE` | 3927 | Loop 4 + figure eight | Loop 4 + figure eight | — |
| `BUDEW` | 3983 | Return 11 | Return 7 | — |
| `ROSELIA` | 4038 | Return 7 | Return 7 | ♀ front, ♀ back |
| `ROSERADE` | 4097 | Return 8 | Return 8 | ♀ front, ♀ back |
| `GULPIN` | 4157 | Return 7 | Return 11 | ♀ front, ♀ back |
| `SWALOT` | 4215 | Return 7 | Return 7 | ♀ front, ♀ back |
| `CARVANHA` | 4273 | Loop 10 | Return 11 | — |
| `NUMEL` | 4516 | Return 11 | Return 8 | ♀ front, ♀ back |
| `TORKOAL` | 4667 | Return 11 | Return 10 | — |
| `SPOINK` | 4720 | Return 11 | Return 11 | — |
| `GRUMPIG` | 4772 | — | Return 7 | — |
| `SPINDA` | 4826 | Return 8 | Return 8 | spots |
| `TRAPINCH` | 4884 | Loop 15 | Return 7 | — |
| `VIBRAVA` | 4941 | Return 11 | Return 10 | — |
| `CACNEA` | 5049 | Return 11 | Return 11 | — |
| `ALTARIA` | 5208 | Return 10 | — | — |
| `ZANGOOSE` | 5299 | — | Return 11 | — |
| `LUNATONE` | 5405 | Return 8 | Return 8 | — |
| `SOLROCK` | 5461 | Motion only + hover | Motion only + hover | shadow, top 7, drop 4 |
| `BARBOACH` | 5518 | Return 7 | Return 7 | — |
| `CORPHISH` | 5620 | Return 9 | Return 9 | — |
| `BALTOY` | 5722 | Return 8 | Return 8 | — |
| `CLAYDOL` | 5776 | Motion only + hover | Motion only + hover | top 8 |
| `LILEEP` | 5832 | Return 8 | Return 10 | — |
| `ANORITH` | 5934 | Return 7 | Return 7 | — |
| `FEEBAS` | 6035 | Return 10 + hover | Return 10 + hover | — |
| `CASTFORM_NORMAL` | 6150 | Return 7 | Return 7 | — |
| `CASTFORM_SUNNY` | 6176 | Return 7 | Return 7 | — |
| `CASTFORM_RAINY` | 6202 | Return 7 | Return 7 | — |
| `CASTFORM_SNOWY` | 6228 | Return 7 | Return 7 | — |
| `KECLEON` | 6280 | Return 11 | Return 9 | — |
| `SHUPPET` | 6335 | Return 8 | Return 7 | — |
| `BANETTE` | 6396 | Return 10 | Return 7 | — |
| `DUSKULL` | 6485 | Return 11 | Return 10 | — |
| `CHINGLING` | 6695 | Return 8 | Return 11 | — |
| `CHIMECHO` | 6756 | Return 7 + small eight | Return 7 + small eight | shadow, top 10, ground 2 |
| `ABSOL` | 6823 | Return 8 | Return 9 | — |
| `SNORUNT` | 6908 | Return 11 | Return 11 | — |
| `GLALIE` | 6969 | Return 7 | Return 7 | — |
| `FROSLASS` | 7057 | Return 10 | Return 7 | — |
| `SPHEAL` | 7114 | Return 10 | Return 10 | — |
| `SEALEO` | 7167 | Return 8 | Return 11 | — |
| `CLAMPERL` | 7270 | Return 10 | Return 10 | — |
| `RELICANTH` | 7426 | Return 7 | Return 7 | ♀ front, ♀ back |
| `LUVDISC` | 7484 | Return 10 | Return 10 | — |
| `BAGON` | 7538 | Return 7 | Return 7 | — |
| `SHELGON` | 7591 | Loop 15 | Return 11 | — |
| `BELDUM` | 7737 | Loop 8 | Return 10 | — |
| `JIRACHI` | 8553 | Return 7 | Return 7 | — |

[Index](#idle-registration-index) · [Back to contents](#contents)

### Species file 4

`src/data/pokemon/species_info/gen_4.h` · 65 declarations

| Species suffix | Line | Front | Back | Overrides and notes |
| --- | --- | --- | --- | --- |
| `TURTWIG` | 41 | Return 11 | Return 11 | — |
| `GROTLE` | 94 | Return 8 | Return 9 | — |
| `CHIMCHAR` | 198 | Return 7 | Return 7 | — |
| `MONFERNO` | 252 | Return 7 | Return 7 | — |
| `PIPLUP` | 359 | Return 10 | Return 11 | — |
| `PRINPLUP` | 415 | Return 7 | Return 7 | — |
| `STARLY` | 520 | Return 9 | Return 9 | ♀ front Loop 12, ♀ back Loop 12 |
| `STARAVIA` | 576 | Loop 14 | Loop 15 | ♀ front, ♀ back |
| `STARAPTOR` | 632 | Return 11 | Return 7 | ♀ front |
| `BIDOOF` | 689 | Return 11 | Loop 15 | ♀ front, ♀ back |
| `BIBAREL` | 745 | — | Return 11 | — |
| `KRICKETOT` | 799 | Loop 14 | Return 7 | ♀ front, ♀ back |
| `KRICKETUNE` | 856 | Return 11 | Return 11 | ♀ front, ♀ back |
| `SHINX` | 913 | Return 7 | Return 11 | ♀ front, ♀ back |
| `LUXIO` | 969 | Return 7 | Return 7 | ♀ front, ♀ back |
| `CRANIDOS` | 1076 | Return 10 | Return 7 | — |
| `SHIELDON` | 1177 | Return 7 | Return 7 | — |
| `BURMY_PLANT_CLOAK` | 1289 | Return 8 | Return 8 | — |
| `BURMY_SANDY_CLOAK` | 1312 | Return 8 | Return 8 | — |
| `BURMY_TRASH_CLOAK` | 1335 | Return 8 | Return 8 | — |
| `WORMADAM_PLANT_CLOAK` | 1393 | Return 7 | Return 7 | — |
| `WORMADAM_SANDY_CLOAK` | 1423 | Return 7 | Return 7 | — |
| `WORMADAM_TRASH_CLOAK` | 1454 | Return 7 | Return 7 | — |
| `COMBEE` | 1554 | Return 3 + U path | Return 3 + U path | shadow |
| `VESPIQUEN` | 1611 | Loop 8 | Return 7 | — |
| `PACHIRISU` | 1665 | Return 11 | Return 11 | ♀ front |
| `BUIZEL` | 1720 | Return 11 | Return 11 | ♀ back |
| `CHERUBI` | 1825 | Return 11 | Return 7 | — |
| `CHERRIM_OVERCAST` | 1885 | Return 10 | Return 10 | — |
| `CHERRIM_SUNSHINE` | 1909 | Return 11 | Return 11 | — |
| `SHELLOS_WEST_SEA` | 1969 | Return 11 | Return 11 | — |
| `SHELLOS_EAST_SEA` | 1991 | Return 11 | Return 11 | — |
| `GASTRODON_WEST_SEA` | 2047 | Return 10 | Return 10 | — |
| `GASTRODON_EAST_SEA` | 2068 | Loop 15 | Loop 15 | — |
| `DRIFLOON` | 2116 | Loop 12 + figure eight | Loop 12 + figure eight | — |
| `DRIFBLIM` | 2169 | Return 7 | Return 7 | — |
| `BUNEARY` | 2223 | Return 11 | Return 11 | — |
| `LOPUNNY` | 2282 | Return 11 | Return 8 | — |
| `GLAMEOW` | 2371 | Return 9 | Return 7 | — |
| `PURUGLY` | 2423 | Return 7 | Return 7 | — |
| `STUNKY` | 2476 | Return 11 | Return 11 | — |
| `BRONZOR` | 2578 | Return 7 | Return 7 | — |
| `BRONZONG` | 2633 | Motion only + U path | Motion only + U path | shadow |
| `CHATOT` | 2689 | Return 7 | Return 7 | — |
| `SPIRITOMB` | 2743 | Loop 9 | Loop 9 | — |
| `GIBLE` | 2796 | Return 11 | Loop 15 | ♀ front, ♀ back |
| `RIOLU` | 2988 | Return 7 | Return 11 | — |
| `LUCARIO` | 3048 | Loop 14 | — | — |
| `HIPPOPOTAS` | 3135 | Return 11 | Return 11 | — |
| `SKORUPI` | 3245 | Return 11 | Return 7 | — |
| `CROAGUNK` | 3348 | Return 7 | Return 10 | ♀ front, ♀ back |
| `TOXICROAK` | 3405 | Return 7 | Return 7 | ♀ front, ♀ back |
| `FINNEON` | 3512 | Return 11 | Return 7 | ♀ front, ♀ back |
| `LUMINEON` | 3568 | Return 7 | Return 7 | ♀ front, ♀ back |
| `ROTOM` | 3778 | Return 11 | Return 11 | — |
| `ROTOM_HEAT` | 3813 | Return 7 | Return 7 | — |
| `ROTOM_MOW` | 3907 | — | Return 7 | — |
| `UXIE` | 3960 | Return 7 | Return 8 | — |
| `AZELF` | 4069 | Return 7 | Return 7 | — |
| `PHIONE` | 4537 | Return 7 | Return 7 | — |
| `MANAPHY` | 4590 | Return 11 | Return 11 | — |
| `DARKRAI` | 4646 | Timeline 1×10, 2×9, 3×10, 4×9 | Loop 9 | glow |
| `SHAYMIN_LAND` | 4717 | Return 11 | Loop 12 | — |
| `SHAYMIN_SKY` | 4757 | Return 8 | Return 10 | — |
| `ARCEUS_NORMAL` | 4823 | Timeline 1×18, 2×9, 3×10, 4×15, 3×10, 2×9 | Return 10 | — |

[Index](#idle-registration-index) · [Back to contents](#contents)

### Species file 5

`src/data/pokemon/species_info/gen_5.h` · 130 declarations

| Species suffix | Line | Front | Back | Overrides and notes |
| --- | --- | --- | --- | --- |
| `VICTINI` | 42 | Return 7 | Return 7 | — |
| `SNIVY` | 95 | Return 11 | Return 11 | — |
| `SERVINE` | 147 | Return 11 | Return 11 | — |
| `SERPERIOR` | 199 | Return 10 | Return 10 | — |
| `TEPIG` | 252 | Return 11 | Return 7 | — |
| `PIGNITE` | 304 | Return 7 | Return 7 | — |
| `EMBOAR` | 357 | Loop 12 | Loop 12 | — |
| `OSHAWOTT` | 412 | Return 7 | Return 7 | — |
| `DEWOTT` | 464 | Return 7 | Return 8 | — |
| `SAMUROTT` | 522 | Return 10 | Return 10 | — |
| `PATRAT` | 607 | Return 10 | Return 11 | — |
| `LILLIPUP` | 708 | Return 7 | Return 8 | — |
| `HERDIER` | 760 | Return 10 | Loop 12 | — |
| `PURRLOIN` | 861 | Return 7 | Return 7 | — |
| `PANSAGE` | 962 | Return 7 | Return 11 | — |
| `PANSEAR` | 1064 | Loop 15 | Return 11 | — |
| `SIMISEAR` | 1117 | Return 10 | — | — |
| `PANPOUR` | 1169 | Return 11 | Loop 15 | — |
| `SIMIPOUR` | 1221 | Return 8 | Return 8 | — |
| `MUNNA` | 1274 | Return 7 | Return 8 | — |
| `PIDOVE` | 1377 | Return 11 | Return 11 | — |
| `TRANQUILL` | 1429 | Return 7 | Return 7 | — |
| `BLITZLE` | 1534 | Return 10 | Return 10 | — |
| `ROGGENROLA` | 1637 | Return 10 | Return 10 | — |
| `BOLDORE` | 1692 | Return 7 | Return 10 | — |
| `DRILBUR` | 1896 | Return 9 | Return 7 | — |
| `AUDINO` | 2009 | Return 11 | Return 8 | — |
| `TIMBURR` | 2099 | Return 9 | Return 7 | — |
| `TYMPOLE` | 2249 | Return 11 | Return 11 | — |
| `PALPITOAD` | 2301 | Return 11 | Return 11 | — |
| `THROH` | 2403 | — | Return 7 | — |
| `SAWK` | 2457 | Return 7 | Return 7 | — |
| `SEWADDLE` | 2511 | Return 7 | Return 7 | — |
| `SWADLOON` | 2564 | Return 7 | Return 8 | — |
| `VENIPEDE` | 2671 | Loop 15 | Loop 15 | — |
| `WHIRLIPEDE` | 2728 | Return 9 | Return 9 | — |
| `COTTONEE` | 2843 | Loop 10 + wide eight | Loop 10 + wide eight | shadow, drop 3 |
| `WHIMSICOTT` | 2899 | Return 11 | Return 11 | — |
| `PETILIL` | 2953 | Return 11 | Return 11 | — |
| `BASCULIN_RED_STRIPED` | 3109 | Loop 8 | Loop 8 | — |
| `BASCULIN_BLUE_STRIPED` | 3136 | Loop 8 | Return 11 | — |
| `SANDILE` | 3288 | Return 7 | Return 7 | — |
| `KROKOROK` | 3341 | Return 11 | Return 11 | — |
| `DARUMAKA` | 3448 | Loop 15 | Loop 15 | — |
| `DARMANITAN_STANDARD_MODE` | 3518 | — | Return 7 | — |
| `DARMANITAN_ZEN_MODE` | 3548 | Return 10 | Return 11 | — |
| `DWEBBLE` | 3744 | Loop 12 | Return 7 | — |
| `SCRAGGY` | 3847 | Loop 15 | Loop 15 | — |
| `SCRAFTY` | 3901 | Return 7 | Return 7 | — |
| `YAMASK` | 4012 | Return 7 | Return 7 | — |
| `TIRTOUGA` | 4194 | Loop 15 | Loop 15 | — |
| `ARCHEN` | 4295 | Loop 8 | Loop 8 | — |
| `TRUBBISH` | 4398 | Return 7 | Return 8 | — |
| `ZORUA` | 4562 | Loop 15 | Loop 15 | — |
| `MINCCINO` | 4706 | Return 8 | Return 11 | — |
| `CINCCINO` | 4759 | Loop 13 | Return 10 | — |
| `GOTHITA` | 4812 | Return 7 | Return 10 | — |
| `GOTHORITA` | 4864 | Return 7 | Return 7 | — |
| `SOLOSIS` | 4966 | Return 7 | Return 7 | — |
| `DUOSION` | 5019 | Return 10 | Return 7 | — |
| `DUCKLETT` | 5122 | Return 7 | Return 10 | — |
| `SWANNA` | 5174 | Return 10 | Return 10 | — |
| `VANILLITE` | 5228 | Loop 10 + figure eight | Loop 10 + figure eight | shadow, drop 3 |
| `VANILLISH` | 5284 | Return 11 + figure eight | Return 10 + figure eight | shadow, top 4, drop 3 |
| `VANILLUXE` | 5341 | Loop 11 + figure eight | Return 11 + figure eight | shadow, top 9, ground 1, drop 3 |
| `DEERLING_SPRING` | 5405 | Return 8 | Return 8 | — |
| `DEERLING_SUMMER` | 5422 | Return 8 | Return 8 | — |
| `DEERLING_AUTUMN` | 5439 | Return 8 | Return 8 | — |
| `DEERLING_WINTER` | 5456 | Return 8 | Return 8 | — |
| `EMOLGA` | 5602 | Loop 24 + wide eight | Loop 24 + wide eight | — |
| `KARRABLAST` | 5656 | Loop 15 | Return 11 | — |
| `FOONGUS` | 5759 | Return 10 | Loop 12 | — |
| `AMOONGUSS` | 5814 | Return 7 | Return 10 | — |
| `FRILLISH` | 5867 | Return 9 | Return 9 | ♀ front, ♀ back |
| `JOLTIK` | 6027 | Loop 15 | Loop 15 | — |
| `FERROSEED` | 6129 | Loop 14 | Loop 15 | — |
| `FERROTHORN` | 6182 | Timeline 1×16, 2×10, 3×9, 4×13, 3×9, 2×10 | Return 10 | — |
| `KLINK` | 6241 | Loop 6 | Loop 6 | — |
| `KLANG` | 6295 | Loop 6 | Loop 6 | — |
| `KLINKLANG` | 6349 | Loop 6 | Loop 6 | — |
| `TYNAMO` | 6403 | Return 7 | Return 7 | — |
| `EELEKTRIK` | 6456 | Return 8 | — | — |
| `EELEKTROSS` | 6508 | Timeline 1×15, 2×9, 3×9, 4×12, 3×9, 2×9 | Return 9 | — |
| `ELGYEM` | 6568 | Return 7 | Return 7 | — |
| `BEHEEYEM` | 6620 | Loop 15 | Loop 15 | — |
| `LITWICK` | 6678 | Return 7 | Return 7 | — |
| `LAMPENT` | 6734 | Return 10 | Loop 15 | — |
| `CHANDELURE` | 6791 | Loop 8 | Loop 8 | — |
| `AXEW` | 6847 | Return 7 | Return 11 | — |
| `FRAXURE` | 6899 | Return 7 | — | — |
| `HAXORUS` | 6950 | Timeline 1×15, 2×10, 3×10, 4×15, 3×10, 2×10 | Return 10 | — |
| `CUBCHOO` | 7007 | Return 7 | Return 7 | — |
| `BEARTIC` | 7059 | Timeline 1×17, 2×9, 3×9, 4×12, 3×10, 2×10 | Return 10 | — |
| `SHELMET` | 7172 | Return 11 | Return 11 | — |
| `ACCELGOR` | 7224 | Return 11 | Return 10 | — |
| `STUNFISK` | 7283 | Return 11 | — | — |
| `MIENFOO` | 7368 | Return 11 | Return 11 | — |
| `DRUDDIGON` | 7470 | Timeline 1×16, 2×9, 3×9, 4×13, 3×9, 2×10 | Return 10 | — |
| `GOLETT` | 7529 | Return 11 | Return 11 | — |
| `GOLURK` | 7583 | Return 10 | Return 10 | — |
| `PAWNIARD` | 7638 | Return 11 | Return 11 | — |
| `BISHARP` | 7690 | Return 9 | Return 9 | — |
| `BOUFFALANT` | 7793 | Timeline 1×16, 2×11, 3×11, 4×16, 3×11, 2×11 | Return 11 | — |
| `RUFFLET` | 7850 | Return 11 | Return 11 | — |
| `BRAVIARY` | 7908 | Return 6 | Loop 10 | — |
| `VULLABY` | 8001 | Return 7 | Return 7 | — |
| `MANDIBUZZ` | 8053 | Return 10 | Return 10 | — |
| `HEATMOR` | 8106 | Return 10 | Return 10 | — |
| `DURANT` | 8159 | Return 11 | Loop 9 | — |
| `DEINO` | 8212 | Return 11 | Loop 15 | — |
| `ZWEILOUS` | 8264 | Return 9 | Return 7 | — |
| `HYDREIGON` | 8316 | Return 8 | Return 8 | — |
| `LARVESTA` | 8370 | Return 7 | Return 7 | — |
| `VOLCARONA` | 8424 | Return 7 | Return 7 | — |
| `COBALION` | 8479 | Return 10 | Return 10 | — |
| `TERRAKION` | 8533 | Return 11 | Return 11 | — |
| `VIRIZION` | 8587 | Return 10 | Return 10 | — |
| `TORNADUS_INCARNATE` | 8648 | Loop 12 | Loop 12 | — |
| `THUNDURUS_INCARNATE` | 8740 | Loop 11 | Loop 11 | — |
| `RESHIRAM` | 8827 | Return 11 | Return 11 | — |
| `ZEKROM` | 8881 | Return 12 | Return 12 | — |
| `LANDORUS_INCARNATE` | 8942 | Loop 11 | Loop 11 | — |
| `KYUREM` | 9036 | Timeline 1×18, 2×11, 3×15, 4×12 | Return 8 | — |
| `KELDEO_ORDINARY` | 9214 | Return 9 | Return 9 | — |
| `MELOETTA_ARIA` | 9298 | Return 8 | Return 8 | — |
| `GENESECT` | 9394 | Return 9 | Return 9 | — |
| `GENESECT_DOUSE_DRIVE` | 9400 | Return 9 | — | — |
| `GENESECT_SHOCK_DRIVE` | 9405 | Return 9 | — | — |
| `GENESECT_BURN_DRIVE` | 9410 | Return 9 | — | — |
| `GENESECT_CHILL_DRIVE` | 9415 | Return 9 | — | — |

[Index](#idle-registration-index) · [Back to contents](#contents)

## Data files and checks

Source comments use the bare search words. JSON data, artwork, compressed tiles, maps and compiled output have no safe place for these comments. The table points to the underlying data when a search lands on a loader, exporter or registration. A regenerated header can lose hand-added comments. Keep the corresponding source or generator as the long-term starting point.

| Search | Path | What to look for |
| --- | --- | --- |
| `MASTERY_REWARDS` | `src/data/rogue/quests.json` | Quest includes and ordering |
| `MASTERY_REWARDS` | `src/data/rogue/quests/default_masteries.json` | New stock on existing family quests |
| `MASTERY_REWARDS` | `src/data/rogue/quests/kleen_2_1_masteries.json` | Additional family quests, gates and stone rewards |
| `TRAINER_ID_STABILITY` | `src/data/rogue/trainers.json` | Trainer group order |
| `TRAINER_ID_STABILITY` | `src/data/rogue/trainers/debug.json` | Debug-only trainer definitions |
| `TRAINER_ID_STABILITY` | `src/data/rogue/trainers/misc.json` | Miscellaneous trainer records |
| `BOSS_ROTATION` | `src/data/rogue/trainers/sinnoh.json` | Official Sinnoh opponent order |
| `PREVIEW_ONLY_MEGAS` | `include/config/za_megas.h` | Preview switch and excluded stone and form lists |
| `MEGA_ROSTER` | `src/data/pokemon/form_change_tables.h` | Stone to Mega form mapping |
| `MEGA_ROSTER` | `src/data/rogue_pokemon_profiles/za_megas.h` | Base learnset aliases |
| `INNATE_ASSIGNMENTS` | `src/data/rogue/species_innates.h` | Assignment table by species and form |
| `COMPLETE_KYUREM` | `graphics/pokemon/kyurem/complete/` | Complete battle art, icon and palettes |
| `COMPLETE_KYUREM` | `graphics/object_events/pics/pokemon_ow/kyurem_complete.png` | Complete field sprite, with the matching palettes in this folder |
| `FUSED_KYUREM` | `graphics/object_events/pics/pokemon_ow/include/spritesheet_rules_gen.mk` | Field sheet conversion rules for the Kyurem and Therian forms |
| `IDLE_PLAYBACK` | `src/data/mon_idle.h` | Sheet symbols and packed paths |
| `IDLE_ASSETS` | `tools/pack_battler_idle.py` | Packing rules and matching base art |
| `GENERATION_LEARNSETS` | `src/data/rogue_pokemon_profiles/` | Generation and form profiles |
| `RETIRED_SYSTEMS` | `tools/retired_files.txt` | Retirement list with checksums |
| `CLANGD_HEADERS` | `.clangd` | Editor-only context for the private include |
| `CLANGD_HEADERS` | `tools/refresh_clangd.py` | Compile database helper |

### The header in the screenshot

`src/battle_overview.h` contains private function bodies, local state and drawing tables. The controller includes it at `src/battle_controller_player.c:260`, after the game headers have defined types such as `u8`. A standalone parse can start without those definitions. The first missing type then produces a cascade of editor errors.

The supplied `.clangd` rule provides that context only when clangd parses this file. It leaves the ROM’s include chain alone. A path under `src/` is reasonable for a private include. If the project later separates the module, a `.c` file could own the implementation and a small public header could expose the entry points. Simply moving this implementation into `include/` would still leave its dependency on prior includes.

### What was verified for this annotated copy

- Every keyword in the 154 entry headings occurs in the source or its tools. The unedited tree was checked for conflicting keyword matches. The only configuration edit is the targeted `.clangd` rule. All other changes to existing files append comments to existing lines.
- The edited C files gave matching host-preprocessor output in the checked configurations. The source dependency scanner returned matching include lists. The Python syntax trees matched. The six map scripts gave identical Poryscript output for Standard and Debug. The assembly checks compared content after removing the trailing comments.
- A standalone libclang check reproduced the missing-type error and cleared it with the file-specific include list. This used the controller’s compile arguments adapted to the local workspace and minimal system-header substitutes. It does not establish the state of a running VS Code session.
- The ARM compiler and a live GBA session were unavailable here. The ROM was not rebuilt or playtested for this documentation pass. The game checks under each heading are reproducible checks for the reader.

### Recheck without a debugger

Use the Windows launcher beside `START HERE.txt`. For full coverage choose **A**, then **N** for Standard or **D** for Debug. Check the console and `build.log`. Run a focused scenario in the WSL source directory if necessary.

```sh
make -j8 RELEASE=0 check TESTS='Kleen'
make -j8 RELEASE=0 check TESTS='Opportunist'
```

An expected failure or a placeholder is still outstanding. Separate the launcher’s final status from the result of an individual scenario. For a high-value manual pass, try a Town Map warp and a cancelled warp, register only the Gold Whistle, reopen the battle overview in doubles, and compare the same Unique before and after returning home.

[Back to contents](#contents) · [Overview](Kleen-Overview.md)
