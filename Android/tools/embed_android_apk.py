"""Embed the Ascendant game and archive aliases before zipalign and apksigner."""
import argparse
import copy
import shutil
import zipfile
from pathlib import Path


def embed(shell, assets, target):
    with zipfile.ZipFile(shell) as source, zipfile.ZipFile(target, "w") as apk:
        # AscendantPatch reads these on first install and on subsequent launches.
        config = "assets/mobile-patch/zeq2config.cfg"
        patch = {config, "assets/mobile-patch/effects/aura/models/TrunksSuper/tier2/idle-user.cfg"}
        patch.update("assets/mobile-patch/vm/" + name + ".qvm" for name in ("ui","game","cgame"))
        patch.update("assets/mobile-patch/interface/portraits/trunkssuper/" + icon
                     for icon in ("icon_default.png", "tier2/icon.png"))
        missing = patch.difference(source.namelist())
        if missing:
            raise ValueError("Missing mobile runtime files: " + ", ".join(sorted(missing)))
        with zipfile.ZipFile(assets / "ascendant-base.zip") as base:
            for name in patch - {config}:
                if source.read(name) != base.read(name.replace("assets/mobile-patch/", "ZEQ2/")):
                    raise ValueError("Mobile patch and bundled file differ: " + name)
        for item in source.infolist():
            key = item.filename
            if key.startswith("assets/mobile-patch/") and key not in patch:
                continue
            if key.startswith("META-INF/") and key.upper().endswith((".SF", ".RSA", ".DSA", ".EC", "MANIFEST.MF")):
                continue
            if key in ("assets/ascendant-base.zip", "assets/ascendant-copies.tsv"):
                continue
            with source.open(item) as old, apk.open(copy.copy(item), "w") as new:
                shutil.copyfileobj(old, new, 1024 * 1024)
        apk.write(assets / "ascendant-base.zip", "assets/ascendant-base.zip", zipfile.ZIP_STORED)
        apk.write(assets / "ascendant-copies.tsv", "assets/ascendant-copies.tsv", zipfile.ZIP_DEFLATED)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("shell", "assets", "target"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    embed(args.shell, args.assets, args.target)
