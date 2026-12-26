# Kleen 2.1 test guide

Use **Y** for eight Python suites running compiled ARM code in Unicorn. Use **A** to include the C scenarios in mGBA. **N** builds the ROM only. Results are printed live and appended to the build log.

| Suite | Coverage |
| --- | --- |
| `test_dialga.py` | Foreseen Path, accuracy, Roar of Time, spread damage and Quash |
| `test_double_trainer_parties.py` | Single and paired trainers, team size and party restoration |
| `test_dual_abilities.py` | Trait assignment, activation, suppression, forms, damage and options |
| `test_kleen.py` | PC markings, item IDs, catch checks, fainted allies, rewards and naming dispatch |
| `test_kleen_ui.py` | Five battle buttons, 34 Dex lists and masks, nine National orders, grid limits, window layout, name widths, learnsets and background size |
| `test_shell_bell.py` | Healing from actual damage, spread and repeated hits, Quash targeting |
| `test_summary_scroll.py` | Both ability rows, move descriptions, wrapping and scroll bounds |
| `test_unique_save.py` | v9 format, v8 rejection, PC limits, quicksave, interrupted writes, custom catches, release and replacement through Safari recapture, Safari scrolling, Rogue EXP, market blenders and field Pokéblocks |

## C tests

This build registers 1,458 C tests, including 19 overworld tests, four ledge tests, five mastery tests and 18 battle and interface tests added since [the Paradox and Mega update](Paradox-and-Megas.md). A parameterized test can run several scenarios under one name. Use **Build.cmd → A** to run them with all eight ARM suites.

### Overworld Pokémon

Run `make -j8 check TESTS='Kleen overworld'` to run the 19 tests in `test/kleen_overworld.c`.

- Zorua can change size without releasing a nearby sprite’s tiles. Reverting from Groudon or Wailord returns all 64 tiles across 32 cycles.
- Every 64×64 follower is checked in long grass at two elevations, with opposite facing directions, and again on leaving the grass. When there are too few hardware sprite slots for the grass effect, the game draws the Pokémon whole to keep other objects visible.
- Split water tiles trigger reflections only within the follower’s width. Mount tests cover the local player, a simulated remote rider, dismounting near water and a retry after sprite memory runs out.
- With only the Gold Whistle registered to Select, it calls Reshiram even when Charizard leads and the previously selected item was the Basic Whistle.
- Mounting at the water’s edge creates a reflection for both rider and Pokémon. Reshiram’s wings reach water two tiles to the side. Warping during flight clears the shadow and restores normal reflection behavior.
- One test temporarily grants Reshiram swimming and climbing alongside riding and flight. It checks uphill ledge access, tracks the sprite through eight shoreline jumps in rain, then verifies that its normal skills return.
- Rain, thunderstorms and downpours share a single sprite sheet. Tests check tile usage after the rain clears, with only three free sprite slots and with no free tiles.
- A partner that spawns on the player waits for the first step before appearing. Reloading a partner without a map template and failing to allocate its 64 tiles must leave player state intact.

For a separate in-game check, approach Zorua in the ride park with Reshiram following. Register Reshiram, use the Gold Whistle, dismount, then clear the registration. Check that Zorua returns to its small sprite, the whistle no longer calls Reshiram and the partner reappears after a step. In normal gameplay Reshiram can ride and fly. The extra skills are confined to testing.

### Masteries and uphill ledges

Apply this incremental ZIP over the Overworld Combined update in the directory containing `Makefile`. Back up your in-game save. Rebuild with `Build.cmd`, keep the ROM and save filenames paired and start the game with **Continue**. An emulator save state can retain code or data from the earlier build.

Run `make -j8 check TESTS='Kleen mastery'` for five tests in `test/kleen_masteries.c`. The table in that file maps all 47 shop rewards to their quests.

- Claim Silvally Mastery for Legend Memory and Arceus Mastery for Legend Plate. The 45 new stones cover 49 Mega forms. Pichu Mastery unlocks both Raichu stones. Mastery controls hub purchases. Normal run item rules still apply.
- The 34 stones available in the supplied expansion-dev source follow the same mastery lines here. That source disables 11 more stones for Zygarde, Heatran, Darkrai, Zeraora, Absol Z, Garchomp Z, Lucario Z, Golisopod, Magearna, Baxcalibur and Tatsugiri. Kleen adds mastery rewards for all 11.
- All 198 original quest IDs remain fixed. The 36 new quests use reserved v9 save space and appear beside related entries in the Quest Book. Ten existing quests gained rewards. A previously claimed quest unlocks its new shop items automatically.
- If the lifetime tracker already records a newly added mastery, collect the standard reward once at the Quest Board. The tracker stores no difficulty. Save and reload to verify the reward stays claimed. A run in progress can qualify when it reaches the Hall of Fame.

Run `make -j8 check TESTS='Kleen ledge'` for four tests in `test/kleen_overworld.c`. Approach a ledge from below on a climbing mount. A blocked or occupied landing two tiles away must keep the rider in place without counting a jump. Check open ground, a waterfall and open water with and without swimming. Only open ground and water the mount can swim in should allow the climb. Check the return jump downhill.

### Battle and interface fixes

Run `make -j8 check TESTS='Kleen '` to include all 18 cases below and the earlier tests with that prefix.

| File | What the tests check |
| --- | --- |
| `test/battle/kleen_reports.c` | Tidy Up boosts the user, Substitute keeps Air Balloon intact, and catch restoration preserves exactly one copy of each exchanged item. Mega Gengar retains its hit-time traits at faint. Annihilape gets Defiant on switching into Rock Tomb as either a main ability or an innate. |
| `test/battle/kleen_reports.c` | Max and Z turn order, normal and Z-status priority, Max Guard, a pending Stoked Sparksurfer during switch cleanup, and a separate doubles switch from Alolan Raichu to Charizard using Heat Wave in the same slot. |
| `test/kleen_party.c` | The selected item matches its icon pixels, empty slots clear the preview and closing the menu releases resources. |
| `test/kleen_safari.c` | The trainer sprite stays independent of the ball display after the bag closes. Switching from Poké Ball to Cherish Ball and using one leaves the same pixels as a fresh display, even with a fragment of the old count injected into the border. |
| `test/kleen_animations.c` | Spread targeting, sprite and palette tags, graphics limits and control flow in selected compiled animations, including Mega Evolution, Core Enforcer and Sacred Sword. |

Recorded battles skip the move-selection UI. The pending Z-Move case queues the real signature move and runs switch cleanup directly. The catch case supplies the pre-battle held-item snapshot before running Rogue's normal end-of-battle restoration. The Safari test simulates the stray pixels because the original overlap did not appear consistently in the emulator.

### Paralysis

Run `make -j8 check TESTS='Paralysis'` from the source directory to run the seven tests in `test/battle/status1/paralysis.c`.

- Full paralysis blocks 25% of eligible actions on either side. The Speed penalty is a separate 50% reduction.
- The tests check both sides, including an opponent with an active innate. They count actual paralysis checks so a second roll cannot hide behind an identical result. Hyper Voice in doubles, Double Kick and Metronome calling Tackle each roll once.
- Two blocked turns followed by a successful Tackle should spend only one PP. Each turn gets a fresh roll.
- With the default generator, the test passes the battle's weights to the release sampler and checks every possible 16-bit roll. Exactly 16,384 of 65,536 rolls must block the action. The test restores the RNG state afterwards. The counters exist only in the test build.

### Tweaks and reported bugs

| C file | What would fail if the bug returned |
| --- | --- |
| `test/battle/tweaks.c` | Electro Ball crosses a Speed threshold incorrectly, scales with the wrong stat or uses the wrong stages. Illusion loses its disguise with the option off or keeps the bonus after breaking. |
| `test/move_preview.c` | Summary type or power disagrees with active traits, a locked innate leaks into the calculation, or a v9 Charmander-family custom override is lost. |
| `test/battle/ability/magic_bounce.c` | Skarmory and Forretress put a layer of Spikes on each side against Blastoise and Espeon. Also covers swapped slots, innate Magic Bounce, Toxic, a second reflector and Mold Breaker. |
| `test/battle/move_effect/thousand_arrows.c` | The predictor shows immunity or Flying Tera Chansey avoids damage or grounding. Earthquake remains ineffective while Chansey is airborne. |
| `test/battle/ability/flash_fire_max.c` | Gigantamax Venusaur hits Ferrothorn through Flash Fire. Hidden Power Fire and Flamethrower each become Max Flare against a custom primary and an active innate. |
| `test/battle/move_effect/hit_escape.c` | Sheer Force Darmanitan is recalled after U-turn and Life Orb cause a double KO. Both replacements must complete another turn. |
| `test/battle/move_effect/core_enforcer.c` | Core Enforcer misses a foe, damages its ally or suppresses the ability of a slower opponent before it moves. |
| `test/battle/move_data.c` | Wrong targets for Avalanche, Doodle or Springtide Storm, protection removal by Mighty Cleave, incorrect PP or move flags, or lost Kleen overrides. |

The ARM suites additionally press the actual Options buttons, check label widths, toggle the two settings independently, preserve unknown bits and load alternating settings from both flash slots. The C tests exercise the battle scripts and state transitions. They cannot establish which sprite an older emulator session destroyed.

### Move table review

Reviewed all 937 table slots, including the empty entry, Max and Z moves. Compared the 934 named standard entries against [Pokémon Showdown](https://github.com/smogon/pokemon-showdown/blob/master/data/moves.ts) and checked differences against [Emerald Rogue expansion-dev](https://github.com/Pokabbie/pokeemerald-rogue/blob/expansion-dev/src/data/battle_moves.h) and [PokéAPI](https://github.com/PokeAPI/pokeapi/blob/master/data/v2/csv/moves.csv). Fields reviewed include targets, category, type, priority, power, accuracy, PP, selected flags and secondary chances. Scripted effects and special move placeholders require separate checks. This comparison does not certify every possible interaction.

- Core Enforcer and Springtide Storm hit both opponents. Avalanche and Doodle select one target. Doodle copies that target's ability for both allies.
- Mighty Cleave bypasses protection without removing it. Sky Attack has its increased critical-hit flag. Electro Shot has its two-turn flag.
- Mat Block, Psychic Fangs, Mountain Gale, Victory Dance and Bitter Malice have 10 PP. Lunar Blessing has 5 and Take Heart has 15. Existing remaining PP are stored individually and refresh at the next full heal.
- Dark Void keeps 80 accuracy. Existing custom changes to Roar of Time, Electro Ball, Ice Burn, Freeze Shock, Make It Rain, the edited ice attacks, Wyrmfire and Absolute Zero are preserved. Engine-specific targets for side effects, computed power and Max Move placeholders are not replaced wholesale.

### Save and run checks

- `test/custom_catch.c` exercises immediate release, victory, defeat, forfeiting, daycare, release after fainting and keeping a fainted Pokémon. Each test checks both locked and active innates. The fixture sets the outcome and difficulty and calls the real run exit. It compares identity, abilities, typing, boosted stats, nature, IVs, markings, ball and custom move data after saving, previewing, fleeing and recapturing.
- `tools/test_unique_save.py` also drives the capture commands for all 14 combinations. It fills the 60 ordinary slots with different custom IDs, deletes two and checks compaction. Separate simulated flash tests cover both slots, corrupt sectors, interrupted writes and recovery.
- `test/safari_navigation.c` checks boundaries and holes. The ARM suite sends Up, Down and B to the input handler and checks the raw slot, cursor, scroll offset and action target. No party, encounter queue or RNG state may change while browsing.
- `test/storage.c` checks that the next boxed Pokémon cannot change a stat calculation and that all three daycare records stay independent. `test/outfit.c` verifies RGB555 storage, variation across repeated rolls and adjacent settings.
- `test/battle/exp.c` checks hub EXP, catch-up levels, Exp Share, Exp All and the cap. The ARM suite independently checks 300 EXP per level and 102 EXP at the boss cap with Overlevel enabled, at zero, four and eight badges.

### Battle checks

`test/battle_items.c` checks Elixir, Ether and Leppa Berry against individual move slots. The battle suite also exercises Harvest and Pickup in both speed orders, stat protection, White Herb timing, Prankster Z-Moves, Leech Seed, revival, Embargo, multi-hit moves, capture restrictions and Aurora Veil. The confusion test compares the same self-hit with and without a screen.

In `test/battle/parting_shot_traits.c`, the target has both Defiant and Competitive. Each is tested as the main ability and as the active innate. Parting Shot separately lowers Attack and Special Attack. Both reactions can fire on each drop. From neutral, each stat ends at +3. Opportunist sees the two +2 increases in each stat, so it gets +4. Costar copies the current +3 when entering later. A partner already on the field does not recopy. Other cases repeat the move with no bench or with a switching user and check the +6 cap.

In `test/battle/ability/disguise.c`, Recover, Heal Pulse and creating Substitute preserve Disguise. The Drain Punch regressions check HP gain, Liquid Ooze damage and a later direct attack. The existing confusion, hazards, recoil from contact, direct damage and Air Balloon cases still run.

In `test/battle/kleen.c`, the AI chooses between moves around active immunities, bypass effects and priority blockers. Other scenarios check the custom speed bonuses and targets of Roar of Time and Absolute Zero, Protect and Kyurem's charging shortcuts.

## Manual checks for a release

Test both an existing v9 save and a new game. Check the outfit on the trainer and walking sprites. Browse both Safari groups and verify that B returns to the last entry after crossing rows. Confirm the selected Battle target before catching it. Open the Dex from the party and the menu, page through forms, switch Dex variants and close the Safari summary. In doubles, alternate the active battler while the trigger slides. Check Mega, Ultra Burst, Z, Tera and Dynamax, including a Gigantamax candidate. Try renaming a boxed Pokémon, the hub and a party member, and interact with a balloon or door in the house. Automated checks cover mechanics and data. They do not inspect every rendered frame, Windows integration or link session.
