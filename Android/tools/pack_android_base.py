"""Pack a clean release ZEQ2 directory into the two assets consumed by AscendantHome."""
import argparse
import hashlib
import zipfile
from pathlib import Path


def pack(game, out, modules=None):
    """Pack a fresh game directory. Optionally overlay the newly built VMs."""
    if not (game / "default.cfg").is_file() or not (game / "vm" / "game.qvm").is_file():
        raise ValueError("Select the ZEQ2 subfolder from the extracted Windows release.")
    if any((game / f).exists() for f in ("zeq2config.cfg", "zeq2config_server.cfg",
                                        "ascendant_server_creator.cfg", "qconsole.log", "autoexec.cfg")):
        raise ValueError("This looks like a player or server installation. Extract a clean copy first.")
    if game.resolve() in (out.resolve(), *out.resolve().parents):
        raise ValueError("Output must be outside the game directory.")
    vms = {f"vm/{name}.qvm" for name in ("game", "cgame", "ui")}
    for name in vms:
        if not (game / name).is_file() or (modules and not (modules / Path(name).name).is_file()):
            raise FileNotFoundError(f"Missing module {name}")
    out.mkdir(parents=True, exist_ok=True)
    canonical = {}
    with zipfile.ZipFile(out / "ascendant-base.zip", "w", zipfile.ZIP_DEFLATED, compresslevel=6) as data, (
        out / "ascendant-copies.tsv"
    ).open("w", encoding="utf8", newline="\n") as copies:
        for file in sorted(game.rglob("*")):
            if not file.is_file():
                continue
            name = file.relative_to(game).as_posix()
            if modules and name in vms:
                file = modules / file.name
            if any(c in name for c in "\n\r\t"):
                raise ValueError(name)
            with file.open("rb") as stream:
                key = (file.stat().st_size, hashlib.file_digest(stream, "sha256").digest())
            if key in canonical:
                copies.write(f"{canonical[key]}\t{name}\n")
            else:
                data.write(file, "ZEQ2/" + name)
                canonical[key] = name


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--modules", type=Path, help="Use freshly built .qvm files from this directory")
    args = parser.parse_args()
    if not (args.game / "vm" / "game.qvm").is_file():
        parser.error("Expected the cleaned distribution's ZEQ2 directory")
    pack(args.game, args.output, args.modules)
