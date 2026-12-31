# Debug tools

[Getting around](#getting-around) · [Native menus](#native-menu-checks) · [Party Editor](#party-editor) · [After a run](#keeping-custom-changes-after-a-run) · [Animation Lab](#animation-lab) · [Verification](#verification-without-a-debugger) · [All guides](../README.md#guides)

## Getting around

In a debug build, choose **Start → Debug** or hold **R** and press **Start** in the field. Use the D-pad to move, **A** to open a tool and **B** to go back. **How to Debug** lists the controls for each tool.

## Native menu checks

- **Battle Debug** opens with **Select** at Fight / Bag. With **L = A**, use **R + Select**. Cycle through battlers with **L/R**.
- **Give X** lets you cancel a gift with **B** before confirming.
- Back up your save before changing flags or filling boxes and pockets. These changes take effect immediately.

## Party Editor

Use **Select** to change Pokémon and **L/R** to turn pages. Press **Up/Down** to choose a row, **Left/Right** to change its value and **A** to open a list or perform an action. Dismount before editing your mount’s appearance.

- **Start → A** applies all edits. Save in-game to keep them.
- **B → A** discards all unapplied edits.

## Keeping custom changes after a run

**Hub and Day Care partners** keep IV gains, nature changes, innate unlocks and applied edits to species, level, traits, types, stats and appearance. They regain their original moves, PP, PP Ups and held items.

**Safari catches** keep their nickname, nature, ability, innate and unlock, types, stat bonuses, IVs, EVs, permanent Unique moves, shininess, gender, friendship, markings, ball, met level, Tera type and G-Max factor.

## Animation Lab

Use **L/R** to set up **Scene**, **Cast** and **Playback**. Press **Start** to play or replay, **A** to pause or resume, **Right** to advance one frame while paused and **B** to return. During playback, **L/R** changes moves.

## Verification without a debugger

Run `make -j8 RELEASE=0 check TESTS='Development'` for editor and lab checks. Use `'Debug'` for menus or `'Kleen playback'` for move selection. Check the visuals in Animation Lab.

### Contest, Unique PC and Bag checks

Use the same command with one of these `TESTS` values.

- `'Kleen catching contest'` opens a contest with an empty tracker slot, refills it, then checks subsequent spawns, scoring, early exit and the restored party. A full tracker skips the species search and misses this case.
- `'Unique preview'` checks that both PCs preserve the order, traits and timers of the Pokémon that move up when a slot opens.
- `'Kleen berry party'` uses Oran, Pecha and Leppa from the Bag. Check repeated use, cancelling the move picker, full PP, invalid targets and returning to the Bag with **B** after the last Berry.

### Map loading and spawning

Run `make -j8 RELEASE=0 check TESTS='Kleen field'` to measure map loads and an adventure path with 64 object templates. The 113×66 layout fills the map buffer including its borders. The next cases change the row alignment and map dimensions to catch stale tiles. The connection check compares the west edge with the adjoining route.

The spawn test fixes the random seed, rejects a nearby tile, retries an occupied tile and replaces a Pokémon at the object limit. It checks the species, location, slot and next random roll. The palette test checks all four seasons in daylight and at night.

Use `TESTS='Kleen overworld field scroll'` to check what reaches video memory. A vertical step updates two rows on each map layer. Horizontal or diagonal steps, full redraws and conflicting changes still transfer the complete layers.

Use `TESTS='Kleen obstacle'` to walk through a cut tree and a smashed rock while both sprites finish blinking. The check reuses the object slots immediately and verifies that the replacement characters remain when the debris disappears. In game, hold a direction after pressing **A**. A Rock Smash encounter keeps control until the battle ends.

### Puddles and reflections

Run `make -j8 RELEASE=0 check TESTS='Kleen puddles'` to replay the crossings in the test ROM. The fixtures live in `test/kleen_overworld.c` and never add maps to a playable build.

The playable modern Debug build uses `-O2` for the field and sprite files listed in `FIELD_FRAME_OBJS` in the Makefile. Debug checks and symbols stay enabled. Release and test builds already use `-O2`.

- **Sinnoh 212 at (87, 23)** follows Arceus for 48 frames. Compare the dry control, water alone, water with five nearby Pokémon, and the same crowd in rain. Each run times sprite animation, camera scrolling, sprite ordering and queued image transfers.
- **The wet course** moves two actors along a grass edge for 16 steps. It times animation, sprite ordering and transfers with a stationary camera. The three peaks count simultaneous splashes, ripples and reflections in that order.
- **Sinnoh 212 at (33, 7)** times only the reflection clipping work. Separate checks cover the shoreline, changing poses, follower overlap, animation duration and cleanup when graphics memory is full.

Compare the same test and build configuration. One timer tick is 64 GBA cycles. Divide the total ticks by the frame count for the average, or use the reported worst frame to spot spikes. A full frame is 4,389 ticks. The crossing tests reserve at least a third of that time for other work. These measurements cover selected parts of the game loop and cannot predict the exact frame rate in a live run.
