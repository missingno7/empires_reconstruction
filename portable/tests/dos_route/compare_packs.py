"""Replay existing client actions through the faithful and generated packs."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("assets", type=Path)
    parser.add_argument("client_proof", type=Path)
    parser.add_argument("pack", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--changed", action="store_true")
    args = parser.parse_args()
    args.output.mkdir()
    env = dict(os.environ, EMPIRES_PACK_PROBE=str(args.pack.resolve()))
    env.pop("EMPIRES_PACK_CHANGED", None)
    if args.changed:
        env["EMPIRES_PACK_CHANGED"] = "1"

    for source in sorted(args.client_proof.iterdir()):
        if not (source / "actions.txt").is_file():
            continue
        out = args.output / source.name
        out.mkdir()
        for name in ("actions.txt", "pictures.txt"):
            shutil.copyfile(source / name, out / name)
        if (source / "import").is_dir():
            shutil.copytree(source / "import", out / "import")
        print(source.name, flush=True)
        subprocess.run([args.probe.resolve(), args.assets, out, "2"], env=env, check=True, timeout=180)
        expected = {p.name: p for p in source.glob("*.client")}
        actual = {p.name: p for p in out.glob("*.client")}
        if actual.keys() != expected.keys():
            raise SystemExit(f"{source.name}: a DOS-matched native publication is missing")
        for name, result in actual.items():
            if result.read_bytes() != expected[name].read_bytes():
                raise SystemExit(f"{source.name}: native indices or palette differ in {name}")


if __name__ == "__main__":
    main()
