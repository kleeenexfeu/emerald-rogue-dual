"""Rebuild VS Code's ARM compilation database from this checkout, using Python 3."""
import json
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
CACHE = ROOT / ".cache" / "kleen-clangd" / "contexts"
DATABASE = ROOT / "compile_commands.json"  # CLANGD_HEADERS

# These headers are normally included in the middle of a C file. Give clangd  # CLANGD_HEADERS
# the declarations that precede that include, even when opened on their own.
CONTEXTS = {  # CLANGD_HEADERS
    "item.c": ("text/item_descriptions.h", "items.h", "rogue_items.h"),
    "item_icon.c": ("item_icon_table.h",),
    "trade.c": ("trade.h",),
    "battle_main.c": ("text/abilities.h",),
    "pokemon.c": ("battle_moves.h", "pokemon/species_info.h"),
    "rogue_quest.c": ("rogue/quests.h",),
    "rogue_hub.c": ("rogue/decorations.h",),
    "rogue_gifts.c": ("rogue/custom_mons.h",),
    "rogue_settings.c": ("rogue/pokemon_nicknames.h",),
    "data.c": ("rogue/battle_music.h", "rogue/trainers.h"),
}


def system_headers():
    # Prefer the same GCC 12 kit as Build.cmd. Support a system installation
    # and keep the developer's existing database intact if headers are missing.
    kit = ROOT.parent / "gcc12" / "usr"
    gcc = kit / "bin" / "arm-none-eabi-gcc"
    if not gcc.is_file():
        gcc = shutil.which("arm-none-eabi-gcc")
    if gcc is None:
        raise SystemExit("Build the ROM once so the ARM compiler is installed.")
    paths = [Path(subprocess.check_output([gcc, "-print-file-name=" + name], text=True).strip())
             for name in ("include", "include-fixed")]
    candidates = [kit / "include/newlib", paths[0].resolve().parents[4] / "include/newlib",
                  Path("/usr/include/newlib"), Path("/usr/lib/arm-none-eabi/include")]
    newlib = next((p for p in candidates if (p / "string.h").exists()), None)
    if not newlib or not (paths[0] / "stddef.h").exists():
        raise SystemExit("Missing ARM headers. Install libnewlib-dev in Ubuntu and retry.")
    return [p.resolve() for p in paths + [newlib] if p.is_dir()]


def main():  # CLANGD_HEADERS
    args = ["clang", "--target=arm-none-eabi", "-mcpu=arm7tdmi", "-mthumb",
            "-mabi=apcs-gnu", "-std=gnu17", "-iquote", str(ROOT / "include"),
            "-iquote", str(ROOT / "gflib"), "-nostdinc", "-DMODERN=1",
            "-DROGUE_RELEASE=1", "-DROGUE_EXPANSION=1",
            "-Wno-trigraphs", "-Wno-gnu-designator", "-Wno-gnu-alignof-expression"]
    # Model the build preprocessor without enabling __INTELLISENSE__ globally.
    # That symbol makes the individual generation files open their own arrays,
    # which breaks the real combined species table in pokemon.c.
    args += ["-D_(x)={x}", "-D__(x)={x}", "-DINCBIN(...)={0}"]
    for width in ("U8", "U16", "U32", "S8", "S16", "S32"):
        args.append(f"-DINCBIN_{width}(...)={{0}}")
    for path in system_headers():
        args.extend(["-isystem", str(path)])
    CACHE.mkdir(parents=True, exist_ok=True)
    records = []

    def add(path, extra=()):
        testing = int(path.is_relative_to(ROOT / "test"))
        command = args + [f"-DTESTING={testing}", *extra, "-c", str(path)]
        records.append(dict(directory=str(ROOT), file=str(path), arguments=command))

    for folder in ("src", "gflib", "test"):
        for path in sorted((ROOT / folder).rglob("*.c")):
            if not path.name.endswith(".inc.c"):
                add(path)

    # No generated context file is included in the game or committed to source.
    for owner, headers in CONTEXTS.items():
        code = (ROOT / "src" / owner).read_text()
        for header in headers:
            path = ROOT / "src/data" / header
            prefix, marker, _ = code.partition(f'#include "data/{header}"')
            if not marker or not path.is_file():
                print("Skipping missing or moved include", header)
                continue
            context = CACHE / ("prefix-" + header.replace("/", "-"))
            context.write_text(prefix)
            # Static callback definitions follow these tables in the owner.
            # They are checked normally when the owning C file is opened.
            add(path, ["-x", "c-header", "-iquote", str(ROOT / "src"),
                       "-include", str(context), "-Wno-undefined-internal"])

    # The standalone initializer fragment needs the same ID definitions.
    add(ROOT / "src/data/rogue/species_innates.h",
        ["-x", "c-header", "-include", "global.h", "-include", "constants/abilities.h"])

    # The stat protection scenarios share a template. Pick Clear Body for
    # navigation only. The real suite compiles all three ability variants.
    add(ROOT / "test/battle/ability/stat_protection.inc.c",
        ["-include", "test/battle.h", "-DGUARD_ABILITY=ABILITY_CLEAR_BODY",
         '-DGUARD_NAME="Clear Body"'])
    backup = CACHE / "compile_commands.before-kleen.json"
    if DATABASE.exists() and not backup.exists():
        shutil.copy2(DATABASE, backup)
    temp = DATABASE.with_suffix(".json.tmp")
    temp.write_text(json.dumps(records, indent=1) + "\n")
    os.replace(temp, DATABASE)
    print(f"Updated {len(records)} entries in {DATABASE}. Restart clangd in VS Code.")


if __name__ == "__main__":
    main()
