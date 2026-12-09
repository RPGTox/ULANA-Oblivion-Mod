"""Packs the release archives into dist/ (run by tools/build.ps1 -Package after the builds):

  dist/ULANA-Oblivion-<version>.zip       the game mod (install with a mod manager): Data layout
      OBSE/Plugins/ULANA.dll, ULANA.esp, ULANA-README.md
  dist/oblivion-profile-<version>.zip     the ULANA game profile (ULANA: Settings > Game > Import game)
      game.json, characters.csv, characters_csv_attribution.txt (the bios' CC BY-SA 3.0 attribution, kept with
      them), lore.txt, actions/*.json, prompts/*.txt  (no voices)

Usage: python tools/package.py <version>
"""
import os
import subprocess
import sys
import time
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def archive_time():
    """The last commit's time: equal inputs give equal archives (SOURCE_DATE_EPOCH overrides it)."""
    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if not epoch:
        try:
            epoch = subprocess.check_output(["git", "-C", ROOT, "log", "-1", "--format=%ct"], text=True).strip()
        except (OSError, subprocess.CalledProcessError):
            epoch = "315532800"  # the earliest time a zip can hold
    return time.gmtime(int(epoch))[:6]


FIXED_TIME = archive_time()


def add(z, src, name):
    with open(src, "rb") as f:
        add_bytes(z, f.read(), name)


def add_bytes(z, data, name):
    info = zipfile.ZipInfo(name.replace("\\", "/"), FIXED_TIME)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.flag_bits |= 0x800  # UTF-8 names
    z.writestr(info, data, compresslevel=6)


def need(path):
    if not os.path.isfile(path):
        raise SystemExit(f"missing {path}: build first (tools/build.ps1 -Package)")
    return path


def main():
    version = sys.argv[1]
    dist = os.path.join(ROOT, "dist")
    os.makedirs(dist, exist_ok=True)

    mod_zip = os.path.join(dist, f"ULANA-Oblivion-{version}.zip")
    entries = [
        (need(os.path.join(ROOT, "build", "ULANA.dll")), "OBSE/Plugins/ULANA.dll"),
        (need(os.path.join(ROOT, "build", "plugin", "ULANA.esp")), "ULANA.esp"),
        (need(os.path.join(ROOT, "README.md")), "ULANA-README.md"),
    ]
    with zipfile.ZipFile(mod_zip, "w") as z:
        for src, name in sorted(entries, key=lambda e: e[1]):
            add(z, src, name)
    print(f"{mod_zip}: {len(entries)} files")

    prof = os.path.join(ROOT, "profile", "oblivion")
    prof_zip = os.path.join(dist, f"oblivion-profile-{version}.zip")
    files = []
    for dirpath, _, names in os.walk(prof):
        for n in names:
            full = os.path.join(dirpath, n)
            rel = os.path.relpath(full, prof).replace("\\", "/")
            low = rel.lower()
            if low.endswith((".wav", ".mp3", ".ogg", ".flac", ".xwm", ".fuz", ".lip")):
                raise SystemExit(f"voices never go in the profile: {rel}")
            files.append((full, rel))
    # The bios are CC BY-SA 3.0: never shipped without their attribution.
    if not any(rel == "characters_csv_attribution.txt" for _, rel in files):
        raise SystemExit("missing profile/oblivion/characters_csv_attribution.txt (the bios' attribution)")
    with zipfile.ZipFile(prof_zip, "w") as z:
        for src, name in sorted(files, key=lambda e: e[1]):
            add(z, src, name)
    print(f"{prof_zip}: {len(files)} files")


if __name__ == "__main__":
    main()
