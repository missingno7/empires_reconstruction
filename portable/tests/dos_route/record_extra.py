"""Record bounded Egypt or solved-puzzle segments from the original."""

import argparse
import json
from pathlib import Path

from record_dos_route import ACTIONS, PINS, ROOT, RUNNER, file_hash, new_recording_dir, run


MAP_ENTRY = ACTIONS[0][:ACTIONS[0].index("24200 key enter")]
EGYPT = MAP_ENTRY + [
    "23500 key kp_6", "23800 key kp_6", "24200 key enter",
    "27000 key enter", "29000 key enter", "30800 key enter",
    "32000 keydown kp_6", "34400 keyup kp_6", "35000 key space", "36500 exit",
]
REFLECTOR = EGYPT[:EGYPT.index("34400 keyup kp_6")] + [
    "37000 keyup kp_6", "37400 key space",
    "38400 keydown kp_8", "38600 key space", "38700 keyup kp_8",
    "40000 keydown kp_8", "40100 key space", "40300 keyup kp_8",
    "41600 keydown kp_8", "41900 key space", "42000 keyup kp_8", "44000 exit",
]
PUZZLE_ENTRY = ACTIONS[0][:ACTIONS[0].index("36000 key esc")] + [
    "36000 key space", "36200 keydown kp_6", "39800 keyup kp_6",
    "40000 key space", "40200 keydown kp_6", "43100 keyup kp_6",
    "43200 keydown kp_8", "43600 keydown kp_6", "43800 keyup kp_8",
    "46200 keyup kp_6", "48000 key enter",
]
ENERGY_EXIT = [
    "60640 key enter", "61340 key enter", "62240 key enter",
    "63000 keydown kp_4", "66000 keyup kp_4",
    "66700 keydown kp_6", "69300 keyup kp_6",
    "70000 keydown kp_4", "72800 keyup kp_4",
    "73500 keydown kp_6", "75500 key enter", "76400 keyup kp_6",
    "77000 keydown kp_4", "79500 keyup kp_4",
    "80500 keydown kp_6", "83400 keyup kp_6",
    "84100 keydown kp_4", "87000 keyup kp_4",
    "87700 keydown kp_6", "90000 keyup kp_6",
    "90500 key kp_2", "91000 key enter", "93500 exit",
]
ENERGY_SITES = {
    "turn": 0x3A75, "level": 0x4713, "sound": 0xCAF1, "energy": 0x7389,
    "chamber_complete": 0x3986, "map": 0xD26C,
}


def solver_input(work, observations):
    # The first key read after the initial puzzle hint sees the complete
    # deal. The selected slot's puzzle pieces have no flips.
    before = next(e for e in observations if e["event"] == "read" and e["ms"] >= 49500)
    state = (work / f'read.{before["ordinal"]}.bin').read_bytes()
    grid = state[0xC316:0xC346]
    if sorted(piece for piece in grid[::2] if piece != 255) != list(range(12)) or any(grid[1::2]):
        raise ValueError("the original deal does not have twelve unflipped pieces")
    row, col = state[0xC346], state[0xC135]
    keys = []

    def go(r, c):
        nonlocal row, col
        vertical, horizontal = (r - row) % 4, (c - col) % 6
        keys.extend(["kp_2"] * vertical if vertical <= 2 else ["kp_8"] * (4 - vertical))
        keys.extend(["kp_6"] * horizontal if horizontal <= 3 else ["kp_4"] * (6 - horizontal))
        row, col = r, c

    for piece in range(12):
        go(*divmod(grid[::2].index(piece), 6))
        keys.append("enter")
        go(piece // 3, 3 + piece % 3)
        keys.append("enter")
    return keys


def record_puzzle(out, exhaust=False):
    probe = out / "deal"
    original = run(probe, ROOT / "assets", RUNNER,
                   PUZZLE_ENTRY + ["49500 key enter", "50000 exit"], timeout=100)
    keys = solver_input(probe, original)
    original = out / "original"
    actions = PUZZLE_ENTRY + [f"{49500 + i * 120} key {key}" for i, key in enumerate(keys)]
    if exhaust:
        observations = run(original, ROOT / "assets", RUNNER, actions + ENERGY_EXIT,
                           timeout=125, sites=ENERGY_SITES, picture_sites=())
        death = next((e for e in observations if e["event"] == "chamber_complete" and e["energy"] == 0), None)
        if death is None or not any(e["event"] == "map" and e["tick"] > death["tick"] for e in observations):
            raise ValueError("the original did not run out of energy and return to the map")
        return original
    actions.append(f"{49500 + len(keys) * 120} exit")
    observations = run(original, ROOT / "assets", RUNNER, actions, clock=True, timeout=150)
    stop = next((e["ms"] for e in observations if e["event"] == "sound" and e["value"] == 27), None)
    if stop is None:
        raise ValueError("the original did not request the solved-puzzle cue")
    last_box = next(e for e in reversed(observations) if e["event"] == "box" and e["ms"] < stop)
    state = (original / f'box.{last_box["ordinal"]}.bin').read_bytes()
    placed = bytes(state[0xC316 + r * 12 + 6 + c * 2] for r in range(4) for c in range(3))
    if state[0xC134] != 1 or placed != bytes(range(12)):
        raise ValueError("the original did not place all twelve pieces in the solution")

    checkpoint = out / "solved"
    checkpoint.mkdir()
    for name in ("events.jsonl", "clock.jsonl"):
        with (original / name).open(encoding="ascii") as source, (checkpoint / name).open("w", encoding="ascii") as target:
            target.writelines(line for line in source if json.loads(line)["ms"] <= stop)
    return checkpoint


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("route", choices=("egypt", "reflector", "puzzle", "energy"))
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    for name, digest in PINS.items():
        path = RUNNER if name == RUNNER.name else ROOT / "assets" / name
        if file_hash(path) != digest:
            raise ValueError(f"{path}: SHA-256 differs from the pinned input")
    out = new_recording_dir(args.out)
    if args.route in {"egypt", "reflector"}:
        segment = out / "original"
        tape = EGYPT if args.route == "egypt" else REFLECTOR
        events = run(segment, ROOT / "assets", RUNNER, tape, clock=True, timeout=100)
        if not any(e["event"] == "turn" and e["node"] == 8 for e in events):
            raise ValueError("the original did not enter the first Egypt chamber")
        if args.route == "reflector" and not any(e["event"] == "ray_hit" and e["value"] for e in events):
            raise ValueError("the original beam missed its reflector")
    else:
        segment = record_puzzle(out, exhaust=args.route == "energy")
    print(segment)
    for name in ("events.jsonl", "ticks.tsv" if args.route == "energy" else "clock.jsonl"):
        print(file_hash(segment / name), name)


if __name__ == "__main__":
    main()
