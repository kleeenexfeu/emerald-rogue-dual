"""Turn a full PokemonDataGenerator export into generation headers.

Usage from source/: python3 tools/split_rogue_profiles.py INPUT.h OUTPUT_DIR
Use an empty staging directory, compare against src/data, and merge intentional
changes. A generator export can lack manually added species or custom moves.
The normal build reads the checked-in generation headers directly.
"""

import argparse  # GENERATION_LEARNSETS
from pathlib import Path
import re


def split(source, dest):
    root = Path(__file__).resolve().parents[1]
    owners = {}
    for number in range(1, 10):
        info = root / f"src/data/pokemon/species_info/gen_{number}.h"
        for name in re.findall(
            r"^\s*\[(SPECIES_\w+)\]\s*=", info.read_text(encoding="utf-8"), re.M
        ):
            owners[name] = number

    def generation(name):
        # Species aliases can use a base name where species_info uses e.g.
        # DEOXYS_NORMAL. Only accept an unambiguous family in that case.
        if name in owners:
            return owners[name]
        prefix = name
        while prefix != "SPECIES":
            choices = {n for key, n in owners.items() if key.startswith(prefix + "_")}
            if len(choices) == 1:
                return choices.pop()
            prefix = prefix.rpartition("_")[0]
        raise ValueError(f"No unique generation for {name}")

    text = source.read_text(encoding="utf-8-sig")
    decl = "struct RoguePokemonProfile const gRoguePokemonProfiles[NUM_SPECIES]"
    definitions, index = text.split(decl)
    declarations = re.compile(
        r"^#ifdef APPEND_MON_FLAGS_(SPECIES_\w+)|^// Kyurem Complete uses both fusion forms",
        re.M,
    )
    blocks = list(declarations.finditer(definitions))
    common = definitions[: blocks[0].start()]
    common = (
        common[common.find("// == INFO ==") :] if "// == INFO ==" in common else common
    )
    groups = {i: [[], []] for i in range(1, 10)}
    names = set()
    for i, match in enumerate(blocks):
        name = match[1] or "SPECIES_KYUREM_COMPLETE"
        end = blocks[i + 1].start() if i + 1 < len(blocks) else len(definitions)
        body = definitions[match.start() : end]
        if name in names or re.findall(
            r"^static .*?sLevelUpMoves_(SPECIES_\w+)\[", body, re.M
        ) != [name]:
            raise ValueError(f"Unexpected definition block for {name}")
        names.add(name)
        groups[generation(name)][0].append(body.rstrip() + "\n\n")

    entries = list(
        re.finditer(r"^[ \t]*\[(SPECIES_\w+)\]\s*=\s*\{.*?^\s*},", index, re.M | re.S)
    )
    if len(entries) != index.count(".levelUpMoves") or len(
        {e[1] for e in entries}
    ) != len(entries):
        raise ValueError("Unexpected or duplicate profile entries")
    for entry in entries:
        groups[generation(entry[1])][1].append(entry[0] + "\n")

    if dest.exists() and any(dest.iterdir()):
        raise ValueError("Choose an empty staging directory to protect local edits")
    folder = dest / "rogue_pokemon_profiles"
    folder.mkdir(parents=True, exist_ok=True)
    includes = ""
    for number, (data, rows) in groups.items():
        includes += f'#include "rogue_pokemon_profiles/gen_{number}.h"\n'
        contents = f"""// Generation {number}. Forms follow pokemon/species_info/gen_{number}.h.
// Included twice by rogue_pokemon_profiles.h. Keep definitions above the
// separator and designated profile entries below it. Do not add pragma once.
#ifndef ROGUE_PROFILE_INDEX

{''.join(data).rstrip()}

#else // Entries in gRoguePokemonProfiles

{''.join(rows).rstrip()}

#endif
"""
        (folder / f"gen_{number}.h").write_text(contents, encoding="utf-8")
        print(f"Gen {number}: {len(data)} move pools, {len(rows)} species and forms")
    wrapper = f"""// Shared usage statistics and generation directory. Included from data.c.
// Edit move pools and species mappings in rogue_pokemon_profiles/gen_N.h.
// First declare every pool so aliases can reference data from another generation.
// Then populate the single species-indexed table used by the rest of the game.
#ifndef GUARD_ROGUE_POKEMON_PROFILES_H
#define GUARD_ROGUE_POKEMON_PROFILES_H

{common.rstrip()}

{includes}
#define ROGUE_PROFILE_INDEX
{decl} =
{{
{includes}}};
#undef ROGUE_PROFILE_INDEX

#endif
"""
    (dest / "rogue_pokemon_profiles.h").write_text(wrapper, encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    split(args.source, args.destination)
