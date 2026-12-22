# Emerald Rogue • fixed battle traits

This is a backport for the supplied Rogue fork based on Expansion 1.7.3. Keep a backup of your save and load an in-game save outside battle when changing ROMs. Emulator save states can retain obsolete code addresses.

## Editing the second ability

Edit **src/data/rogue/species_innates.h**. Every row uses a species or form ID on the left and a constant from **include/constants/abilities.h** on the right.

```c
[SPECIES_KYUREM_BLACK] = ABILITY_VOLT_ABSORB,
[SPECIES_KYUREM_WHITE] = ABILITY_FLASH_FIRE,
```

Replace the ability in the existing row. Use `ABILITY_NONE` to disable a trait. Rebuild the ROM after edits. The initial 1,470 assignments are a suggested set, mostly based on typing, with individual choices for some lines. They have not been balance tested. Forms have separate rows. The game reads the current species during battle, so a form change can change the trait. All sides use the same table, including wild encounters. The custom primary ability remains independent. A matching primary and trait only count once. No new fields are stored in the save.

## Conflict handling

- Same Pokémon, two entry weathers — primal climates or strong winds take priority, then Orichalcum Pulse, Drizzle, Drought, Snow Warning and Sand Stream, in that order. Ties favor the primary. Separate Pokémon still follow Rogue's entry order.
- Same Pokémon, two terrains — Hadron Engine, Electric Surge, Grassy Surge, Misty Surge, Psychic Surge. Weather and terrain can coexist.
- Weak Armor is self-inflicted. Its Defense loss cannot activate Defiant or Competitive. A qualifying stat drop from an opponent can activate both once each if both stats have room. Opportunist consumes a queued copy before the script runs and copied boosts cannot bounce between Opportunists.
- The old engine has eight script return slots and eight battle callback slots. Secondary scripts check for headroom first. An optional effect may be skipped when space is tight. The normal primary engine still has its original stack limits.
- A stored trait stays with its species through primary swaps and suppression such as Neutralizing Gas. Mold Breaker and equivalent effects can bypass applicable traits. Trace is rejected as a trait to avoid repeated self-replacement.
- Use ordinary battle effects for new assignments. Keep species-specific transformations, ability replacement and complex copying effects in the primary slot. Some special cases, ability messages, AI choices and overworld checks still use only the primary. Simultaneous effects that compete to block or absorb the same move can resolve through just one slot. This build does not aim to port the entire newer battle engine or its multi-item system.

## Kyurem

The original overworld mapping reduced both fused forms to regular Kyurem. This build includes [Pokabbie's overworld graphics and form fix](https://github.com/Pokabbie/pokeemerald-rogue/commit/8cc9ee738b5ce9059b3e7be702c111fca5522c01), including the Therian assets in that commit. It also moves your BW2 restriction into the legendary pool. The BW2 dex allows Black and White Kyurem there. Other dexes retain regular Kyurem wherever it is eligible. The late random replacement in battle setup is removed. Start a fresh adventure to roll a new legendary pool.

## Build and regression tests

Use Linux or WSL with the dependencies in INSTALL.md, including the ARM bare-metal GCC toolchain, newlib, make, pkg-config, libpng, zlib and libelf development packages. Tested with arm-none-eabi-gcc 12.2.1, binutils 2.40 and Poryscript 3.0.2. From the project root, install the Poryscript dependency with `sh init_deps.sh` or extract the [Linux 3.0.2 archive](https://github.com/huderlem/poryscript/releases/download/3.0.2/poryscript-linux.zip) under tools/poryscript so that tools/poryscript/poryscript-linux/poryscript is executable.

```sh
make -j8 -O all
# Optional, in a Python virtual environment
python3 -m pip install unicorn==2.1.4
python3 tools/test_dual_abilities.py
```

The tests use the linked emeraldrogue.elf and emeraldrogue.gba. They execute compiled Thumb routines in synthetic battle states. They skip rendering, popups and waits. The initial table check expects a distinct nonempty trait for every enabled species and some tests check specific example assignments. Update those expectations when customizing. The tests cover selected interactions and the BW/BW2 legendary pools. They cannot establish that every ability pair or an entire run will work.

## Reference implementation

Adapted the conflict rules and multi-ability approach from [bassforte123's Trait-and-Items branch](https://github.com/bassforte123/pokeemerald-complete/tree/9914f65c5d5211e0842a08b955763c1d30189d88), especially [battle_util.c](https://github.com/bassforte123/pokeemerald-complete/blob/9914f65c5d5211e0842a08b955763c1d30189d88/src/battle_util.c#L3391) and the [multi-ability tests](https://github.com/bassforte123/pokeemerald-complete/blob/9914f65c5d5211e0842a08b955763c1d30189d88/test/battle/multi_abilities.c). The reference uses Expansion 1.17.0. This backport uses the earlier Rogue script commands, stat-change messages and ability storage.
