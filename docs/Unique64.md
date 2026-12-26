# Emerald Rogue 2.1 Kleen

## Older Tweaks installation

For the current patch, follow [Development](Development.md). The following steps describe the earlier standalone Tweaks release.

1. Keep a backup of your in-game save and local edits. Start with the source that already has `Kleen-2.1-Battle-Tests.zip` applied.
2. Run **Open source.cmd**. Merge `Kleen-2.1-Tweaks.zip` into the folder containing the Makefile. Replace matching files, including `.clangd`.
3. Choose **A** in **Build.cmd** to build and run the project suites and C tests.
4. Continue your existing v9 game from the title screen using its `.sav`. Use the same ROM basename. Emulator save states carry old code addresses, so keep them with the old ROM. Version 9 still rejects both v8 layouts.
5. For VS Code, run **Tasks → Run Task → Kleen - Refresh clangd** from the WSL window. Run **clangd: Restart language server**. The command-line equivalent for refreshing is `python3 tools/refresh_clangd.py` in the source folder. The first run backs up an existing compilation database inside `.cache/kleen-clangd/contexts/`. Refresh after moving the checkout or adding C files. The Makefile works independently of these editor files.

## Tweaks and summaries

Open **Options → Tweaks**, just above **Cheats**. Both settings apply to both sides, including damage estimates. Neither changes the difficulty preset.

| Option | On by default | Off |
| --- | --- | --- |
| Illusion +30% | Multiplies base power by 1.3 while the disguise is intact | Keeps the disguise without the bonus |
| Speed Electro Ball | 80 base power, using the user's Speed and Speed stages in place of Sp. Atk | Uses Sp. Atk. Divide the user's effective Speed by the target's and round down. Ratios of 0, 1, 2, 3 and 4 or higher give 40, 60, 80, 120 and 150 power respectively. |

`SaveBlockPlayer.disabledTweaks` occupies the first four bytes of the v9 reserve at offset 3272. Bit 0 disables the Illusion bonus. Bit 1 disables the Speed version of Electro Ball. A zero word enables both. Additional bits should keep the same meaning once assigned. The remaining 127 words provide 508 bytes of space. The block size, sector signatures, Pokémon records and existing option offsets are unchanged.

The summary uses the primary ability and active innate, including All Innates, for both learned moves and the proposed move. Hyper Voice shows Flying and 108 power with Aerilate, or 140 with Aerilate plus Punk Rock. Only the first applicable type conversion wins. Liquid Voice changes type without adding a power bonus. The displayed value is base power before STAB, target defenses and temporary battle conditions. The summary cannot know whether an Illusion will still be intact. Classic Electro Ball shows dashes because it needs an opponent.

Charmander, Charmeleon, Charizard, both Mega forms and Gigantamax Charizard use Turboblaze. A normal unlock saved with the previous species default resolves to the new default. Locked slots remain locked and explicit custom innates keep their IDs.

## Safari summaries

Select **Summary** in either Safari area. Use **Up** and **Down** to browse the current group, including on the skills and moves pages. Leave move details first if the cursor is selecting moves. As in the party screen, navigation stops at either end. **B** returns to the action menu for the Pokémon you just viewed. The grid scrolls only far enough to keep that entry visible.

The grid omits empty records. Summary navigation uses the actual save slot and expands a single preview at a time. On exit, the grid counts occupied slots before it. This keeps two Pokémon of the same species distinguishable when choosing Battle or Release.

Each of the 60 ordinary and 25 legendary slots owns its original 32-byte record and 20 bytes in reserved v9 space. All three parts move together when the list is compacted. New entries keep exact stat bonuses, both type overrides, EVs, friendship and met level alongside their original traits and permanent tutor IDs. The encounter still starts at the family’s usual Safari species and level with fresh PP and no carried equipment. Permanent custom moves take priority over the species’ starting moves. The preview and encounter ignore any equipped run moves and PP Ups stored by earlier builds. Hub partners recover their exact pre-run moves and PP bonuses. See [the current install and persistence guide](Development.md).

## Current changes

- **Options → Cheats** contains **100% Catch** and **Keep Fainted**. Both default to On for new games. Existing profiles keep their saved choices. All Innates remains off by default. Keep Fainted prevents releasing fainted party members and includes them in scripted party heals. It does not revive them in battle. The two options leave difficulty presets, rewards and quest checks in place.
- The player, hub, party and PC naming entry points now live in `src/naming_screen.c`. Room decorations, balloons, breakable doors, music mats, the adventure doorway and the house tilesets remain available. The old base registry, broadcast shows, record exchange packets and Walda passwords have been removed. The 16 ordinary box wallpapers remain. A discontinued wallpaper falls back to Forest.
- The Enigma Berry is an ordinary item (585). Placeholder 592 is retired. The save has no e-Reader berry payload.
- The battle AI considers the active innate for immunity, redirection, priority and switch checks. Simulated replacements bring their own traits and item. Speed and accuracy estimates account for custom signature moves. These are targeted changes. Some legacy rules still only consider the main ability.
- Battle buttons now use bounded slide offsets relative to the owning healthbox. The Mega sprite swap uses the assigned background layer. Razor Wind with Power Herb plays the strike separately from the charge. Drain Punch no longer consumes the user's Disguise.
- The Pokédex keeps its two 32×32 tilemaps allocated through page changes and waits for pending background copies. Gen 5, 6 and 7 end at 649, 721 and 809. The generator uses the National entry number. The order and lookup masks are checked against the compiled data for all nine generations. The [National list](https://bulbapedia.bulbagarden.net/wiki/List_of_Pok%C3%A9mon_by_National_Pok%C3%A9dex_number) gives the generation boundaries.

## Pokémon records

- `BoxPokemon` now occupies 60 bytes and `Pokemon` occupies 72. Removing the seven-byte trainer name and one byte of end padding saves eight bytes per Pokémon. The 450 PC slots account for 3,600 bytes. The party, daycare, lab and hub copies account for another 184 bytes per save slot.
- `MON_DATA_OT_NAME` reads the current player name and ignores writes. A caught or traded Pokémon no longer carries an independent trainer name. Trainer IDs still control ownership checks, traded experience and Unique data. A Unique that displays a rarity label uses the saved traits or the authored gift data. Nicknames and marking bits are unchanged.
- Before adding the reserves below, the original v8 build freed 4,008 bytes of EWRAM and 3,784 bytes per save slot compared with v7. These gains overlap because the game keeps the save structures in EWRAM. The flash file stays at 128 KiB. Use the same build at both ends of a link that exchanges party data.

## Other retained features

- Turning on **100% Catch** guarantees eligible wild captures. Trainer restrictions, tutorials and Safari rules still apply.
- In the PC, choose **Mark**, toggle symbols and confirm with **OK**. **B** and **Cancel** discard edits. The four symbols share a byte with ribbon flags.
- The 257 paths retired in v7 include generated assets. The total on disk varies by build. Cleanup removes the partner fusion system, Pokémon Jump, the disabled HGSS Pokédex, the old Pokéblock Case and feeding interface, and unused size records.
- Separate forms including Kyurem Complete, Fusion Bolt and Fusion Flare still work independently of partner storage. Rogue keeps its own Pokédex, Novice and Master blenders, bag-based Pokéblocks, pies, route scattering, shiny bonuses and Honey Trees.

## Edit Pokémon profiles

Use `src/data/rogue_pokemon_profiles/gen_1.h` through `gen_9.h`. The grouping follows `src/data/pokemon/species_info`. For example, Kyurem Complete lives in Gen 5. Search for the species constant to find its profile. Forms can refer to another species' move pool. Editing a shared pool affects every form that uses it.

Each file contains definitions above the `#else` and entries for the species array below it. The small parent header includes all nine files twice so cross-generation references work. Keep both passes and avoid adding include guards or `#pragma once` to the children. Shared usage statistics stay in the parent header. Normal builds use these files directly. The dependency scanner tracks each header through `src/data.c`.

### Optional bulk import

The C# generator stages its export under `build/`. From the source directory, split a fresh export into a new, empty directory with the following command.

```sh
python3 tools/split_rogue_profiles.py build/rogue_pokemon_profiles.generated.h build/profile-review
```

Compare the resulting parent header and generation folder with `src/data/` before merging. Check your hand-edited forms and custom moves. The generator may lack those changes. The normal build never runs the importer.

## Retire files in a future update

The launcher runs a preflight before Make. It checks all retired sources against the list of accepted file hashes in `tools/retired_files.txt`. A modified retired file stops cleanup. Review the reported diff and preserve your edits before removing that file. Missing files are fine. Only corresponding generated artifacts in known build directories are targeted.

For a manual preview and cleanup from the source directory, run the commands below in order. The first is a dry run.

```sh
python3 tools/cleanup_retired.py --check
python3 tools/cleanup_retired.py --apply
```

For a removal or merge, record the old path and its SHA-256 digest (normalize CRLF for source, scripts and text palettes, and use raw bytes for binary assets) in the manifest before removing the file. Keep older entries for users who skip updates. Remove obsolete includes, symbols and linker references in the same change. Leave retired paths out of the ZIP so the preflight can see local edits. The Makefile also excludes retired compilation units when building directly.

An earlier update retired the standalone systems for apprentices, Lilycove Lady, Berry Crush, Mauville Old Man, Dewford trends, e-Reader, mail, Mystery Gift and Wonder Card events. It removed unused records including berry picking and Secret Base parties. Some numeric IDs, shared map assets, decorations, labels and link packet fields remain. Rogue uses its own chat words for seeds, campaigns and the game show.

## Unique Pokémon

`UniqueTraits` is a four-byte value stored directly in each Pokémon, Safari record and encounter. A single assignment copies all the trait fields together. The size assertion catches changes that would grow the structure.

The custom flag identifies both authored gifts and generated Pokémon. The dynamic flag identifies generated ones. The generated ID holds three 10-bit move IDs plus those two flags. The second word holds two 9-bit ability IDs, two type overrides, six stat selections, a custom innate marker, rarity and three spare bits. Reordering the selection pools leaves saved move IDs intact. Renumbering the underlying move or ability constants would still change their meaning.

An encounter adds an 11-bit species and a 14-bit countdown. Each selected type uses the corresponding custom move. Captured Pokémon store the resulting types explicitly, including Normal. Type Master checks use effective types. Up to two selected stats each receive three units of ten base points. Adjust `UNIQUE_STAT_UNITS` in `include/rogue_gifts.h` to change this default within the three-bit field. Innate activation is separate from the choice of innate.

## Save layout and checks

All four root structures and their declarations are in `include/global.h`. Capacity and sector counts are in `include/save.h`. Each copy holds 15 sectors of 4,084 data bytes and 12 footer bytes. The table uses logical IDs within a slot, before rotation.

| Root | Previous name | IDs | Used bytes | Free bytes |
| --- | --- | --- | ---: | ---: |
| `SaveBlockPlayer` | `SaveBlock2` | 0 | 3,784 | 300 |
| `SaveBlockWorld` | `SaveBlock1` | 1–3 | 10,748 | 1,504 |
| `SaveBlockPc` | PC portion of `PokemonStorage` | 4–11 | 32,672 | 0 |
| `SaveBlockRogue` | Rogue data inside PC storage | 12–14 | 9,216 | 3,036 |
| **Total** | | **15** | **56,420** | **4,840** |

`SaveBlockPlayer` holds the trainer profile, options and records. `SaveBlockWorld` includes the current map, party, bag, flags and variables. `SaveBlockPc` holds 15 boxes of 30, names and wallpapers. Within `SaveBlockRogue`, `RogueProgress` holds permanent progress including Safari and Unique encounters. The separate `hubReturn` member preserves what the player left at home.

Slot A uses physical sectors 0–13 and 30. Slot B uses 14–27 and 31. The Hall of Fame keeps 28 and 29. Each save rotates its logical sectors. All fifteen positions are written, including reserved capacity. Each block has its own budget. Growth of the PC does not move Rogue data. Compile-time checks reserve at least 1,024 spare bytes in the Rogue region. Update the version, header and sector signature on incompatible layout changes.

The loader checks the header, sector IDs, signature, checksums and consistent save counters before selecting a slot. If a save is interrupted, the previous complete slot remains available. The read and write paths in `src/save.c` share one physical mapping. Trainer Hill and replay data no longer have flash access.

### Finding a block

Search for `struct SaveBlock` in `include/global.h`. The four global instances are `gSaveBlockPlayer`, `gSaveBlockWorld`, `gSaveBlockPc` and `gSaveBlockRogue`. The first three have matching pointers ending in `Ptr`. Use `gRogueProgressPtr` for the progress member. The live run is `gRogueRun`.

The unnamed `u32 : 0;` fields round the end of small records to the next word. The ARM compiler already did this implicitly. Making the boundary explicit lets clangd check the same sizes and offsets. These fields do not provide extra usable data. Outfit colours start at byte 28 of the player block and use aligned RGB555 halfwords. The title variant at byte 26 is checked separately.

### Adding boxes or fields

The used column includes reserved words and three future boxes. The free column is unallocated space within that block's flash sectors. Static EWRAM has a separate budget. Moving bytes between those columns can use up EWRAM.

- In `include/global.h` change only `TOTAL_BOXES_COUNT` from 15 to 16, 17 or 18. The box array, extra names and wallpapers are already allocated. Never lower the count after players have used the extra boxes. Beyond 18, plan a new layout and migration.
- Use `padSaveBlockPlayer[127]`, `padSaveBlockWorld[256]`, `padSaveBlockPc[22]` or `padSaveBlockRogue[307]` for extensions. Three reclaimed areas in SaveBlockWorld offer another 1,316 bytes across `padWorldCare[78]`, `padWorldRoom[6]` and `padWorldEvents[245]`. The Rogue reserve has 1,228 bytes remaining after the Safari expansion.
- To add two 32-bit player fields, replace `u32 padSaveBlockPlayer[127];` in place with the following lines. Initialize both new fields on new games and define what zero means for existing saves.

```c
u32 wins;
u32 bestStreak;
u32 padSaveBlockPlayer[125];
```

Check the readable size and offset assertions in `src/save.c` and header checks in `src/rogue_save.c`. Add an offset check for any new permanent field. A same-size edit can still change a bitfield's meaning or a stored ID. Keep old IDs stable or implement a migration. Run **A** and verify a fresh in-game save. Test a previous build’s save separately when preserving compatibility.

### Quicksave and the live run

The live `gRogueRun` occupies 1,128 bytes. The save writer copies it into `gSaveBlockRogue.run` at the start of saving. This lets a multi-frame save finish with a consistent run even when the live values change. Quicksave uses the ordinary slots. On resuming an unfinished run, the field callback consumes the flag. The script forces another save, so loading again normally takes the retirement branch. The two temporary 432-byte battle parties are used for simulations and team swaps. Neither is the hub return party.

### EWRAM budget

The release linker reports 258,694 of 262,144 bytes allocated, leaving 3,450 bytes. The extra flash sector costs no full-sector EWRAM allocation. The heap reserves 114,688 bytes, the four save roots use 56,420 bytes, the map buffer uses 20,480 bytes and decompression uses 16,384 bytes. Remaining static allocations include graphics, link state and a reusable 4,096-byte flash buffer.

Before shrinking the heap, measure peak use during battles, menus, hub transitions and multiplayer. The largest layout in the supplied map data uses 9,828 of 10,240 map entries with borders. Shrinking it saves little and risks breaking future maps. A more promising audit would check when the 2,212-byte decoration graphics buffer and 1,800-byte link bag copy are needed. Both have live references.

### Testing

See [Kleen-Tests.md](Kleen-Tests.md) for automated coverage and manual checks.

`tools/test_kleen.py` drives the PC marking menu, OT and rarity summary labels and ball throw command in ARM emulation. It skips rendering and sound.

`tools/test_unique_save.py` runs the ARM code with simulated flash. It also checks the two Market blender payouts and runs the field script for typed and Shiny Pokéblocks and Honey Trees. It checks slot rotation, interruptions, the delayed commit byte, damage recovery, Hall of Fame isolation, counter rollover, hub return, a full PC, Safari, and Unique traits. The quicksave test calls the menu and field callbacks, skips rendering, and drives the two saves at the points where the scripts request them. Test the complete UI in an emulator with a separate save before relying on a long run.
