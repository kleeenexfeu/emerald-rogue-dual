# Where to find the code

**This index may be out of date.** If a file moves, search for the name or keyword with **Ctrl + Shift + F** in VS Code.

[Species and forms](#species-and-forms) · [Battles](#battles) · [Menus and saves](#menus-and-saves) · [Graphics](#graphics) · [Tests](#tests) · [All guides](../README.md#guides)

## Species and forms

| Looking for | Start here |
| --- | --- |
| Types, stats and abilities | [Species by generation](../src/data/pokemon/species_info/) · [Learnsets](../src/data/rogue_pokemon_profiles/) |
| Second abilities | [Assignments](../src/data/rogue/species_innates.h) · [UnlockMonInnate](../src/pokemon.c) |
| Unique Pokémon | [Move pool and rolls](../src/rogue_gifts.c) · [Custom Pokémon](../src/data/rogue/custom_mons.json) |
| Mega Evolution | [New forms](../src/data/pokemon/species_info/za_megas.h) · [Form changes](../src/data/pokemon/form_change_tables.h) · [Enabled forms](../include/config/za_megas.h) |
| Encounters and trainers | [Legendary selection](../src/rogue_controller.c) · [Trainer data](../src/data/rogue/trainers/) · [Team selection](../src/rogue_trainers.c) |

## Battles

| Looking for | Start here |
| --- | --- |
| Move power, accuracy and targets | [battle_moves.h](../src/data/battle_moves.h) |
| Move effects | [Battle scripts](../data/battle_scripts_1.s) · [Script commands](../src/battle_script_commands.c) |
| Abilities and held items | [battle_util.c](../src/battle_util.c) · Search for `RunOneTrait` or `TryParadoxAbility` |
| Double battles | [Spread damage](../src/kleen_spread.inc.c) · [Stat changes](../src/kleen_spread_stats.c) · [Attacker and target](../src/kleen_battlers.c) |
| Battle gimmicks | [Fight icons](../src/battle_controller_player.c) · [Eligibility](../src/rogue_controller.c) · [Dynamax](../src/battle_dynamax.c) · [Tera](../src/battle_terastal.c) · [Z-Moves](../src/battle_z_move.c) |
| Trainer AI | [Move choice](../src/battle_ai_main.c) · [Switching](../src/battle_ai_switch_items.c) |

## Menus and saves

| Looking for | Start here |
| --- | --- |
| Gameplay, Minor Tweaks and Cheats | [Options menu](../src/option_menu.c) · [Gameplay settings](../include/battle_tweaks.h) |
| Party and battle screens | [Party](../src/party_menu.c) · [Summary](../src/pokemon_summary_screen.c) · [Battle overview](../src/battle_overview.h) |
| Unique PC | [Start menu](../src/start_menu.c) · [Preview](../src/script_menu.c) · [Bill’s Lab](../data/maps/Rogue_Interior_BillsLab/scripts.pory) |
| Returning from a run | [Hub party](../src/rogue_save.c) · [Safari](../src/rogue_safari.c) · [Save blocks](../src/save.c) |
| Debug tools | [Party Editor](../src/development.c) · [Animation Lab](../src/development_anim.c) |

## Graphics

| Looking for | Start here |
| --- | --- |
| Battle sprites | [Artwork](../graphics/pokemon/) · [Idle timing](../src/data/mon_idle.h) · [Playback](../src/battle_gfx_sfx_util.c) · [Packer](../tools/pack_battler_idle.py) |
| Move animations | [Animation scripts](../data/battle_anim_scripts.s) · [Engine](../src/battle_anim.c) |
| Overworld sprites | [Mounts](../src/rogue_ridemon.c) · [Followers](../src/rogue_followmon.c) · [Reflections](../src/field_effect_helpers.c) · [Packer](../tools/pack_overworld_mons.py) |

## Tests

[Battle scenarios](../test/battle/) · [Other game tests](../test/) · [Python checks](../tools/) · [Debug controls](Development.md)

Run `make -j8 RELEASE=0 check TESTS='Kleen spread'` from the project root to check spread moves.
