"""Remove only obsolete files listed by a Rogue ZIP update.

Run from the source directory with --check to preview or --apply to clean.
For a future removal, record the path and SHA-256 (normalize CRLF only for text) of the OLD
file in retired_files.txt before deleting it. Keep entries for skipped updates.
Never ship a stub over a retired file. That would erase local edits before
the digest check. Remove obsolete includes and linker entries in the same patch.
"""

import argparse  # BUILD_WORKFLOW RETIRED_SYSTEMS
import fcntl
import hashlib
from pathlib import Path
import re
import stat
import sys

ROOT = Path(__file__).resolve().parents[1]
CONFIGS = (
    "modern_release",
    "modern_debug",
    "modern_test",
    "emerald_release",
    "emerald_debug",
    "test",
)


def inspect(path):
    # Reject symlinks in any component. In particular build/ can be a symlink.
    for parent in path.relative_to(ROOT).parents:
        if (ROOT / parent).is_symlink():
            raise ValueError(f"Refusing a linked directory under {parent}")
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    if not stat.S_ISREG(info.st_mode) or info.st_nlink != 1:
        raise ValueError(f"Refusing a linked or nonregular file: {path}")
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns


def plan():
    pending = {}
    changed = []
    manifest = ROOT / "tools/retired_files.txt"
    for line in manifest.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        name, *hashes = line.split()
        if (
            not re.fullmatch(
                r"(?:(?:src|include|data)/(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_.-]+\.(?:c|h|inc|s)"
                r"|graphics/(?:[A-Za-z0-9_-]+/)+[A-Za-z0-9_-]+\.(?:png|pal|bin|gbapal|4bpp|8bpp)(?:\.lz)?"
                r"|graphics/ramanimator/(?:[a-z0-9_]+/(?:front|back)f?\.ram|LICENSE)"
                r"|docs/sprite-review/(?:README\.md|choices\.csv)"
                r"|sound/songs/midi/[A-Za-z0-9_-]+\.(?:mid|s))",
                name,
            )
            or not hashes
            or not all(re.fullmatch("[0-9a-f]{64}", h) for h in hashes)
        ):
            raise ValueError(f"Invalid retirement entry: {name}")
        path = ROOT / name
        info = inspect(path)
        if info:
            contents = path.read_bytes()
            if path.suffix in (".c", ".h", ".inc", ".s", ".pal", ".md", ".csv") or name == "graphics/ramanimator/LICENSE":
                contents = contents.replace(b"\r\n", b"\n")
            if hashlib.sha256(contents).hexdigest() not in hashes:
                # A completed review sheet belongs to the player.
                if name == "docs/sprite-review/choices.csv":
                    print("Keeping edited review sheet", name)
                    continue
                changed.append(name)
            else:
                pending[path] = info

        # Match only this exact source stem in the known compiler output trees.
        if path.suffix in (".c", ".s"):
            for config in CONFIGS:
                for suffix in (".o", ".d", ".i"):
                    obj = (ROOT / "build" / config / name).with_suffix(suffix)
                    info = inspect(obj)
                    if info:
                        pending[obj] = info
    if changed:
        raise ValueError(
            "Local edits found. Nothing removed. Keep or move these files before retrying:\n"
            + "\n".join(changed)
        )
    return pending


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    if Path.cwd().resolve() != ROOT or not all(
        (ROOT / f).is_file()
        for f in ("Makefile", "src/rogue_controller.c", "include/global.h")
    ):
        raise ValueError("Run from the Emerald Rogue source directory.")
    # Use the same lock as kit/build.sh and the N/Y/A launcher.
    with (ROOT.parent / ".lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        pending = plan()
        for path, info in pending.items():
            if args.apply:
                if inspect(path) != info:
                    raise ValueError(f"File changed during cleanup: {path}")
                path.unlink()
            print("Removed" if args.apply else "Would remove", path.relative_to(ROOT))
        if args.apply:
            # Remove only empty, previously inspected comparison folders.
            parents = {p.parent for p in pending if p.suffix == ".ram"}
            for folder in sorted(parents) + [ROOT / "graphics/ramanimator", ROOT / "docs/sprite-review"]:
                if folder in parents or any(p.parent == folder for p in pending):
                    try:
                        folder.rmdir()
                    except OSError:
                        pass  # Keep local additions.
        print(
            "Rogue cleanup:",
            len(pending),
            "retired files" if args.apply else "candidates",
        )


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"Cleanup stopped: {error}")
