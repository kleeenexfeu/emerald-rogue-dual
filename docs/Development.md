# Kleen 2.1 debug tools

## Installation

1. Close the emulator and back up your in-game save. Keep the ROM and save filenames paired.
2. Extract the patch directly into `~/emeraldrogue-dual/source`, where the Makefile lives. It includes the earlier Development, Masteries and Ledges changes and applies over Overworld Combined or either later patch.
3. Put the separate `Build.cmd` beside the Windows `kit` folder. Choose **N** to build, **Y** to include eight ARM suites or **A** to include the C tests as well. At the second prompt choose **N** for standard or **D** for debug. The selected mode and tests appear in the window title.
4. Boot the ROM and use **Continue**. An emulator state contains old code addresses, callbacks and graphics. Avoid loading it after switching ROMs.

Direct builds use `make -j8 RELEASE=0 all` for debug and `make -j8 RELEASE=1 all` for standard. Both use the same output filename. Their object directories are separate, including the test objects. No additional development switch is needed. In `include/config/development.h`, set either `DEV_ANIMATION_LAB` or `DEV_PARTY_EDITOR` to 0 to hide that tool. Restore `ROGUE_DEBUG_ACTIVE` to follow the build setting.

## Getting around

The debug build shows **Start → Debug** by default on new games and existing v9 saves. To hide it, open **Option → Debug** just below Cheats and change the single **Start option** setting to Off with Left or Right. Exit Option with B and save in-game to remember the choice. Turning it off hides the tools, disables their shortcuts and cancels any queued battle inspector. Existing edits and settings are retained. The standard build hides both entries, regardless of the stored preference.

With the switch on, open **Start → Debug** or hold **R** and press **Start** in the field. The top row, **How to Debug**, opens a ten-page reference. Turn pages with Left/Right or L/R. In the grid, move with the D-pad and press A to open a tool. Up from the top goes to Back. Press B to return to the grid. B at the grid returns to Start or directly to the field if you used the shortcut.

| Tool | What to expect |
| --- | --- |
| Animation Lab and Party Editor | See the controls below. The lab works with temporary actors. The editor commits only on confirmation. |
| Pokémon Sprites | Left/Right selects a digit, Up/Down changes species, L/R animates back/front, Start changes shiny, Select changes gender. A opens more controls. |
| Rogue Settings | Opens the native Debug section. B returns to the settings root, then Save & Exit returns to the grid. The info panel adds tabs to Start. |
| Battle Debug | A on the guide page queues or cancels one opening at the next eligible battle command screen. The request expires on restart. In battle press Select, or R + Select with L=A. L/R cycles battlers. B backs out and Select closes the inspector. Link battles, recordings and the Wally tutorial are excluded. |
| Utilities, Rogue Utils and Party/Boxes | Native field, run and storage actions. Config Lab opens the root of the difficulty settings. |
| Give X, Scripts, Flags & Vars, Fill PC/Pockets and Sound | Native commands for items, events, flags, bulk changes and audio. Some scripts are placeholders in the original source. |

Back up before changing flags, filling storage, warping or running scripts. Many native commands take effect immediately and can leave the grid to perform an action. Debug builds also include the original diagnostic checks and native debug settings. The standard build ignores stored debug settings and clears the native debug configuration when it saves. Applied party edits remain subject to normal game rules. The two legacy shortcut bits are ignored, including on saves that had both enabled.

## Native menu checks

- **Battle Debug** writes back only the edited field. Temporary Transform and Mimic moves stay in battle. Permanent move edits update the corresponding PP. Sure Hit and Perish Song use separate bits, and the Recharge through Torment rows target their displayed status. The item editor supports four-digit IDs. Toxic Spikes and Steelsurge use their battle limits.
- **Give X** uses the stored shiny flag and nature, cycles past empty ability slots and accepts Spit Up (move 255). A blank move ends move selection. Press B before confirmation to discard the gift.
- **Flags & Vars** reads the actual value at entry and supports 0 through 65,535. Pokédex All and Reset notify quests once after the complete edit. Reset rebuilds from the party, active PC boxes and daycare, including shiny records. Eggs do not count as caught. Vivillon patterns register Vivillon.
- **Utilities** includes the Leaves weather. The original wall clocks, Move Reminder and PokéNav toggle had no implementation here. Those rows are omitted. The unfinished legacy Daycare Egg action is inaccessible. Its assertion remains in the source. Normal egg requests use the hub breeder.
- Pickers release the list before opening a replacement window, even when both windows are assigned the same number. Scripts that already closed their menu cannot request a redraw of the old list.

## Run trainers and switching builds

Use the updated sources for both builds. A run stores trainer numbers. The old Debug build put two extra trainers at the start of the table, so a saved number could point to a different person after switching builds. The two test entries now follow the 287 ordinary trainers. Keep new debug-only entries at the end of the include list in `src/data/rogue/trainers.json`.

A Standard run uses the same numbers as before. On loading an older Debug run, the loader checks the team leader and rival roles before translating the old numbering in memory. It leaves the save layout unchanged. The last build that wrote a save is insufficient to identify which build originally chose the trainers. Loading cannot undo earlier battles or restore a consumed quicksave.

- Standard and Gauntlet shuffle trainers within each stage. Kanto Misty is eligible for any gym. Kanto Lance belongs to the Elite Four. Johto Lance is a Champion.
- Official uses numbered positions. Sinnoh now puts Bertha second and Flint third in the Elite Four.
- Rainbow and Rainbow Gauntlet allow cross-stage opponents. A small regional pool can run out of specialties. Boss selection avoids an immediate rematch when another valid opponent exists, including at the gym to Elite Four transition in regions with shared roles.
- The trainer, route and encounter history helper now fills its last slot and never reads before the start of the list. This can change later random choices compared with older builds.
- Debug settings can explicitly change the starting difficulty, force a route or team, or reduce trainer levels. Opening and closing the tools should leave the selected trainers and run seed intact.

## Pokémon Sprites

Press A to go from the species selector to animations and then position controls. B steps back one screen. Start toggles shiny and L/R play the back and front animations. Changing species while an animation is pending cancels the previous preview. The species index, name and footprint sit below the button hints. In the lower panel, L is the back animation, R is the front animation, and BG is the terrain. The extra Form row appears only when there are alternate forms. The position page compares the default and edited values.

The separate follower window reserves a full 64×64 interior for the largest sprites. It uses the same white background as the other panels. All sizes use the original field pixels. A form without follower art displays **No sprite**. The preview restores the map follower value immediately.

For a quick check, choose 0643 Reshiram and toggle shiny. Inspect the wing outlines, then try 0646 Kyurem and cycle through White, Black and Complete. Change forms during playback, visit the position page, then back out and reopen the viewer. Check that the icon, footprint and arrow still follow the selection. Returning to the field should leave the map sprites and upcoming boss unchanged.

The ARM tests exercise the trainer generator in all five modes, the old and current numbering, gym spectator palettes and the viewer layout. The C tests include history bounds and cancellation of active preview tasks.

## Sprite colors

Mega Evolution uses the evolving Pokémon's own form, gender, shiny state and individual tint. Transform uses the selected target under the current battle rules. Its shiny flag is recorded for sprite reloads. The lab's All shiny setting applies to every actor, so checking different shiny states on the same field requires a mixed battle or a test fixture.

## Day Care in a run

**Fresh Start** leaves the hub's daycare residents behind for that adventure. The hub snapshot still contains them. Otherwise occupied slots start at the starter level. An empty slot in the middle stays empty. Both the attendant and Pokégear address the slot you selected. A successful phone exchange uses a charge in the run. Cancelling leaves the charge intact.

During a run, withdrawing a resident raises a lower-level Pokémon to five levels behind the current player target, with a minimum of level one. A higher level is retained. Permanent hub EXP is a separate reward when you return.

The three Day Care Exp upgrades award 25%, 50% or 100% of the partner level reward to each unlocked resident. A nonzero share has a minimum of one level. A capped party still supplies the full partner rate, following the expansion branch. With four badges, one level-100 partner and Day Care Exp++, a level-20 resident returns at level 28. No badges and no Victory Lap wins give zero levels. Eggs do not gain levels.

On return, each original party or daycare Pokémon keeps its own IV improvements, saved nature and permanent innate unlock even if it ended the run in the other location. The original hub level, species and belongings are restored before rewards unless you explicitly edited the level or species. Equipment always follows the normal run rules. New run catches parked in daycare follow the existing Safari rules. If the breeder has a ready egg and both the party and PC are full, the request stays ready until you make room.

## Search

Press **A** on a list field, then **Select** for filters. Use Up/Down to select a filter and Left/Right to adjust it. **A** applies the filters, **Select** resets the filter controls and **B** returns without replacing your previous results. In the results, Up/Down advances one entry, Left/Right seven, and L/R fifty. A chooses the ID and B cancels. Filtering affects only the open picker.

- Species, abilities, innates and held items have first-letter search. “Other” includes names starting with a number.
- Moves combine first letter, family, type and category. For example, choose P, Regular, Normal and Status to find Protect. The editor offers regular moves only. The lab also offers Z, Max and G-Max. On the main Move ID row, Select jumps between these families.
- The filters use the listed type and category. Generic powered attacks whose category comes from a base move appear under both Physical and Special. Filters do not simulate dynamic type or stat changes.

## Party Editor

L/R changes page. Select moves to the next non-Egg party member. Up/Down chooses a row. Left/Right changes a value. Hold A with a direction for steps of ten on large ranges. A opens a list, increments a small field, or runs the displayed action.

| Page | Controls and effects |
| --- | --- |
| Identity | Species ID, level, shiny, gender flag, nature and friendship. Fixed genders still obey the species rule. Species changes keep a custom nickname and update default names. |
| Traits | Ability index, custom main ability, custom innate, innate activation and two type overrides. Clear the override to use the species slot again. The standard innate exclusions still apply. |
| Moves | Four move slots, held item and capture ball. Replacing a move resets its PP Ups. Start from slot one and leave no gaps. |
| Base bonus | Six individual additions in the existing save format, from +0 to +70 in units of ten. Speed is the agility stat. |
| IVs | Six values from 0 to 31. |
| EVs | Up to 252 per stat and 510 total. The footer tracks the total. |
| Details | Tera type, G-Max factor, met level, markings, full heal and party slot swap. Select the destination with Left/Right and press A to swap complete Pokémon records. |
| Training | PP Ups per occupied move, maximize all IVs or clear all EVs. |

**Start → A** applies the complete draft to the live party. Save in-game to keep it. **B → A** discards everything since the last Apply. B inside a confirmation resumes editing. If Apply fails, the live party stays untouched. Dismount before changing species, shiny sprites or swapping different ride sprites.

The editor allows combinations outside normal gameplay. Setting a held item directly leaves the bag unchanged. The editor never changes global move definitions, the lifetime tracker or PC storage.

## Keeping custom changes after a run

**Catches** use a single Safari writer for the ending party, all three daycare slots, a declined catch, replacement, voluntary release and eligible faint releases. Win, wipe and retirement all use the same return path. The original Safari eligibility and replacement rules remain in effect. Imported partners, eggs and excluded temporary teams do not create extra copies. A full group can still replace an older catch.

The original 32-byte record stores the personality, Unique ID with up to three permanent move IDs, ability and innate overrides, activation, IVs, nature, shiny state, gender, nickname, ball, markings, Tera type and G-Max factor. Every slot now also stores the six exact base bonuses, two type overrides, EVs, friendship and met level. These values apply to ordinary and Unique catches. Preview and actual encounter apply them after rebuilding the Unique, so even clearing a rolled bonus survives. Safari still uses its usual family and level, refills PP, and does not transfer held items or temporary battle effects.

**Hub partners** return to their own saved party or daycare slots. Apply commits individual edits there too, including ability, innate, typing, base bonuses, edited IVs or EV spread, shininess, level and species. Normal adventure level gains, evolutions, learned moves and automatically earned EVs do not overwrite the hub build. A later regular save is still required. Cancelling a draft never changes the snapshot. Healing, party ordering and inventory changes stay local to the adventure.

**Moves on return** depend on where the Pokémon came from.

- Hub party and daycare partners recover their exact pre-run move order, empty slots, PP and PP Ups. This includes any custom move intentionally left unequipped. A custom move stays available through the move reminder. Editing the four move slots or PP Ups during an adventure affects only that adventure.
- For a Safari catch, the preview and encounter start with the permanent custom moves, then fill open slots with distinct starting moves for the returning species and level. PP start full without PP Ups. Existing Safari records follow this rule even if an earlier build saved the four run moves. Pokémon already in the hub or PC are left alone.

**Save compatibility** stays at version 9. Each Safari slot has 12 bytes in the Rogue block and 8 in the world block, using previously reserved space. A record flag and a format tag distinguish old entries from deliberately cleared overrides. Existing Safari entries still load with their original data. Older builds never saved exact overrides, so those cannot be recovered retroactively. Use either the new standard or new debug build to maintain these records. An earlier build is unaware of the parallel arrays and may move a record without them.

## Animation Lab

- **Scene** chooses the move, singles or doubles, attacking position, target, battle weather and effect. Auto uses the move's target rules. An explicit position or spread overrides targeting for this preview. A spread override cannot force a script designed for one sprite to draw additional hits.
- **Cast** sets all four species, normal or shiny sprites and first or second Mega branch. Mega Evolution requires a matching entry in the form-change table. The other effects are Dynamax growth, Tera charge and Terastallization. The scene uses temporary actors and never awards items, experience or Pokédex credit.
- **Playback** sets normal, half, quarter or single-frame speed, once, loop or advance to the next move, and first or second move phase. Press Start to play. The scene is remembered until restart.
- **During playback** use A to pause or resume and Right to step while paused. In frame-step mode A or Right advances one update. Start replays, L/R loads the adjacent move and B returns. A also replays after completion. The 2,400-update limit stops automatic retries of a script that stays active.

The bottom text shows script frames and peak active sprites. Pausing shows the attacker position and a sampled effect position. The Playback page also shows peak task count and positive changes in occupied sprite slots and allocated OBJ tiles. An effect position comes from a visible sprite in a previously unused slot. Background-only effects have no such marker. Counts are diagnostic, and a zero difference alone cannot establish that an animation is visually correct.

The lab calls the game's animation engine without running turn logic. Weather is an engine flag for scripts that read it. Use battle tests for legality, move conversion, damage, ability triggers and end-of-turn effects.

## Verification without a debugger

Use `make -j8 RELEASE=0 check TESTS='Debug'` for the grid, guide and one-shot battle request. Use `make -j8 RELEASE=0 check TESTS='Development'` for ten editor and lab tests. Use `make -j8 RELEASE=0 check TESTS='Kleen playback'` for five battle tests covering 18 scenarios. The ordinary automated C runner logs animation IDs and skips drawing. To run the same battle scenarios with animation tasks enabled on Linux, use the unmodified test ELF immediately after the filtered build.

```sh
tools/mgba-rom-test-hydra/mgba-rom-test-hydra tools/mgba/mgba-rom-test arm-none-eabi-objcopy emeraldrogue-test.elf
```

| Group | Previewed in mGBA and tested in battle |
| --- | --- |
| Z | Breakneck Blitz, Catastropika, Stoked Sparksurfer, Genesis Supernova |
| Max | Max Airstream, Max Quake, Max Mindstorm, Max Wyrmwind |
| G-Max | G-Max Wildfire, G-Max Cannonade, G-Max Volt Crash, G-Max Resonance |
| Regular | Sacred Sword, Core Enforcer, Swirling Blade, Thunderbolt, Roar of Time, Absolute Zero |

The debug build also previewed Savage Spin-Out, Ice Burn, Surf and Protect. All 22 previews alternated singles and doubles, completed without timeout and returned to their initial sprite and tile allocation counts. Initial playback and replay of Savage Spin-Out showed a single white text panel after the scene-wide fade. Real battle windows retained the original palette. The existing scripts share some effects, including G-Max Wildfire with Max Flare, Cannonade with Geyser, and Resonance with Hailstorm.

1. Check Start in the hub and on a run. Verify a single Debug entry and no legacy shortcuts. Turn Debug off in Option, try R + Start and verify the ordinary menu opens. Re-enable Debug and reopen the grid. In standard, check that neither menu contains Debug. Use each direction, open every grid cell and back out. Repeat with R + Start. Cancel the item, flag, sound and warp pickers. Confirm movement resumes. Test the queued inspector, exit, then reopen with Select.
2. Launch Savage Spin-Out. The whole scene should fade in together with a white message panel. Check pause, step and replay. In a real battle verify the usual message and action windows.
3. Try every editor row. Cancel a list, back out of Apply, back out of Discard, then discard a draft. Repeat with Apply. Check swapped slots in the normal party screen. Save a private copy and load from a fresh boot.
4. Test Mega Charizard X and Y, an invalid Mega choice, Dynamax, both Tera phases and a four-actor shiny scene. Interrupt effects before and during the flash. Pause, step, loop and change moves repeatedly. Compare the field and the party before and after each return.
5. Test no matches, a single result and multiple combined filters. Check B returns to the preceding list. A cancelled search must never edit a Pokémon.

## Additional checks performed

- In mGBA, checked navigation in all eight original field submenus and all 17 inspector tabs. Cancelled at each of the 15 detailed gift prompts. Sound was checked for navigation and exit only. Destructive commands and every possible combination of flags were outside this pass.
- Played 84 available Mega forms in both colors with opposing shiny flags in the other slots. Compared the final palette in memory with the compiled asset. Both Metagross animations completed when allowed to finish beyond the initial sampling window. Checked 12 mixed-color Transform cases across both sides and allied targets.
- Cycled the National selector both ways through the nine generations, including wraparound. Checked the current number and eligibility for all 1,025 base species under each setting.
- Used a disposable copy of a v9 active-run save to write 60 regular and 25 legendary records with distinct values. Cleared RAM between flash saves and loads, then switched debug → standard → debug. Checked the stored custom data at each step. This used the game's ARM flash routines with emulated storage. It was independent of the C test runner.

## Save layout and deferred forms

All 198 original quest IDs and 36 additional IDs are unchanged from Masteries and Ledges. The latter occupy 72 previously reserved bytes. The reserved word at offset 3276 keeps bits 0 and 1 for the retired shortcuts. Bit 2 stores an explicit opt-out. A zero value shows Debug only in debug builds. Version 9 retains its existing block sizes. The supplied active-run save was round-tripped using a private flash copy and a standard → debug → standard sequence.

The 11 disabled stones cover 14 forms. Their mechanics are present but sprite and palette references reuse other forms. Zygarde uses Complete, Absol Z, Garchomp Z and Lucario Z reuse earlier Megas, and Heatran, Darkrai, Zeraora, Golisopod, Magearna in both colors, Baxcalibur and all three Tatsugiri forms use base art. The six standalone quests for Heatran, Darkrai, Zeraora, Wimpod, Frigibax and Tatsugiri remain hidden. Existing Absol, Gible, Riolu, Zygarde and Magearna quests keep their original rewards.

The separate `KLEEN_PREVIEW_MEGAS` setting in `include/config/za_megas.h` defaults to 0 in both modes. Keep it there for normal play. The debug build alone does not unlock these rewards.
