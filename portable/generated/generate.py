"""Refresh generated C declarations for the remaining standalone globals."""

import argparse
import functools
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools" / "portable"))
import datagen


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare regenerated files in a temporary directory")
    args = parser.parse_args()
    retired = set(Path(__file__).with_name("run-owned.txt").read_text().split())
    datagen.HEADER_BANNER = datagen.HEADER_BANNER.replace(
        "Regenerate with: python tools/portable/datagen.py",
        "Regenerate with: python portable/generated/generate.py",
    )

    def output_filter(emit, symbol_index, extra_index):
        @functools.wraps(emit)
        def emit_remaining(*args):
            args = list(args)
            for symbol in args[symbol_index]:
                if symbol["primary"] in retired:
                    symbol["definition_site"] = "run-owned"
            extra = args[extra_index]
            extra["interior_alias"] = [
                alias for alias in extra["interior_alias"]
                if alias["array_name"] not in retired and alias["name"] not in retired
            ]
            return emit(*args)

        return emit_remaining

    datagen.emit_game_data = output_filter(datagen.emit_game_data, 2, 5)
    datagen.emit_game_state = output_filter(datagen.emit_game_state, 0, 1)
    if not args.check:
        datagen.generate()
        return
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        generated = root / "generated"
        docs = root / "docs"
        datagen.generate(out_generated=generated, out_docs=docs, verbose=False)
        for expected, actual in (
            *((datagen.GENERATED_DIR / file.name, file) for file in sorted(generated.iterdir())),
            (datagen.DOCS_DIR / "state-map.md", docs / "state-map.md"),
        ):
            if expected.read_bytes() != actual.read_bytes():
                raise SystemExit(f"stale generated file: {expected}")
    print("Portable generated files are up to date.")


if __name__ == "__main__":
    main()
