"""Build an unsigned Ascendant APK with the game data embedded."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

from embed_android_apk import embed
from pack_android_base import pack

ANDROID = Path(__file__).resolve().parents[1]
ROOT = ANDROID.parent
PROJECT = ANDROID / "q3e-base"
OUT = ROOT / "Build" / "Android"
MODULES = ROOT / "Build" / "ZEQ2" / "vm"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path, help="Clean ZEQ2 directory from the Windows release")
    parser.add_argument("--build-tools", type=Path, help="Directory containing zipalign from Build Tools 36")
    parser.add_argument("--shell", type=Path, help="Use an existing unsigned launcher APK and skip Gradle")
    parser.add_argument("--reuse-data", action="store_true", help="Use the previous data pack if the game data has not changed")
    args = parser.parse_args()
    if sys.version_info < (3, 11):
        parser.error("Use Python 3.11 or later.")
    game = args.game.resolve()
    if not (game / "default.cfg").is_file() or not (game / "vm/game.qvm").is_file():
        parser.error("Select the ZEQ2 subfolder of the extracted Windows release.")
    sdk = os.environ.get("ANDROID_SDK_ROOT") or os.environ.get("ANDROID_HOME")
    if not args.build_tools and not sdk:
        parser.error("Set ANDROID_SDK_ROOT or specify --build-tools.")
    tools = args.build_tools or Path(sdk) / "build-tools" / "36.0.0"
    align = tools / ("zipalign.exe" if os.name == "nt" else "zipalign")
    if not align.is_file():
        parser.error(f"Missing {align}. Install Android Build Tools 36.0.0.")
    patch = PROJECT / "idTech4Amm/src/main/assets/mobile-patch/vm"
    for name in ("game.qvm", "cgame.qvm", "ui.qvm"):
        if not (MODULES / name).is_file():
            parser.error("Build the Windows QVMs first. See BUILDING.md.")
    OUT.mkdir(parents=True, exist_ok=True)
    shell = args.shell
    if not shell:
        patch.mkdir(parents=True, exist_ok=True)
        for name in ("game.qvm", "cgame.qvm", "ui.qvm"):
            shutil.copyfile(MODULES / name, patch / name)
        env = os.environ.copy()
        for key in ("ASCENDANT_KEYSTORE", "ASCENDANT_STORE_PASS"):
            env.pop(key, None)
        wrapper = PROJECT / ("gradlew.bat" if os.name == "nt" else "gradlew")
        subprocess.run([str(wrapper), "--max-workers=3", ":idTech4Amm:assembleRelease"],
                       cwd=PROJECT, env=env, check=True)
        outputs = list((PROJECT / "idTech4Amm/build/outputs/apk/release").glob("*-unsigned.apk"))
        if len(outputs) != 1:
            parser.error("Expected one unsigned release APK from Gradle.")
        shell = outputs[0]
    if not shell.is_file():
        parser.error(f"Launcher APK missing at {shell}")
    data = OUT / "data"
    if not args.reuse_data:
        print("Packing game data. This may take several minutes.", flush=True)
        pack(game, data, MODULES)
    target = OUT / "ZEQ2-Ascendant-unsigned.apk"
    with tempfile.TemporaryDirectory(dir=OUT) as tmp:
        raw = Path(tmp) / "embedded.apk"
        ready = Path(tmp) / "aligned.apk"
        embed(shell, data, raw)
        subprocess.run([str(align), "-P", "16", "4", str(raw), str(ready)], check=True)
        subprocess.run([str(align), "-c", "-P", "16", "4", str(ready)], check=True)
        with zipfile.ZipFile(ready) as apk:
            for abi in ("arm64-v8a", "armeabi-v7a"):
                for lib in ("libioquake3.so", "libq3eloader.so", "libq3e_bt.so", "liboboe.so"):
                    apk.getinfo(f"lib/{abi}/{lib}")
            for name in ("game.qvm", "cgame.qvm", "ui.qvm"):
                if apk.read(f"assets/mobile-patch/vm/{name}") != (MODULES / name).read_bytes():
                    raise ValueError(f"Rebuild the launcher and data to update {name}")
        ready.replace(target)
    print(f"Unsigned APK ready for signing with your own key: {target}")


if __name__ == "__main__":
    main()
