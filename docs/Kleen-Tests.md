# Kleen 2.1 test guide

Use **Y** for eight Python suites running compiled ARM code in Unicorn. Use **A** to include the C scenarios in mGBA. **N** builds the ROM only. Results are printed live and appended to the build log.

| Suite | Coverage |
| --- | --- |
| `test_dialga.py` | Foreseen Path, accuracy, Roar of Time, spread damage and Quash |
| `test_double_trainer_parties.py` | Single and paired trainers, team size and party restoration |
| `test_dual_abilities.py` | Trait assignment, activation, suppression, forms, damage and options |
| `test_kleen.py` | PC markings, item IDs, catch checks, fainted allies, rewards and naming dispatch |
| `test_kleen_ui.py` | Five battle buttons, nine Dex lists and membership masks, background size |
| `test_shell_bell.py` | Healing from actual damage, spread and repeated hits, Quash targeting |
| `test_summary_scroll.py` | Both ability rows, move descriptions, wrapping and scroll bounds |
| `test_unique_save.py` | v9 format, v8 rejection, PC limits, quicksave, interrupted writes, custom catches, Safari scrolling, Rogue EXP, market blenders and field Pokéblocks |

## C battle tests

This build registers 1,359 C tests. There are no cases marked as known failures or pending. Some related scenarios share one parameterized test. For that reason the total is smaller than the original 1,374, which included 96 placeholders and 24 known failures.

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

Use a fresh v9 in-game save. Check the outfit on the trainer and walking sprites. Browse both Safari groups and verify that B returns to the last entry after crossing rows. Confirm the selected Battle target before catching it. Open the Dex from the party and the menu, page through forms, switch Dex variants and close the Safari summary. In doubles, alternate the active battler while the trigger slides. Check Mega, Ultra Burst, Z, Tera and Dynamax, including a Gigantamax candidate. Try renaming a boxed Pokémon, the hub and a party member, and interact with a balloon or door in the house. Automated checks cover mechanics and data. They do not inspect every rendered frame, Windows integration or link session.
