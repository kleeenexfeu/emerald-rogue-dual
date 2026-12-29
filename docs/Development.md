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
