"""Record bounded Egypt or solved-puzzle segments from the original."""

import argparse
import json
from pathlib import Path
import struct

from record_dos_route import ACTIONS, CS, PINS, ROOT, ROWS, RUNNER, SITES, file_hash, new_recording_dir, run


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
ROUND_ENTRY = [
    "60640 key enter", "61340 key enter", "62240 key enter",
    "63000 keydown kp_4", "64715 keyup kp_4", "64800 keydown kp_8", "65100 keyup kp_8",
    "67500 keydown kp_6", "72000 keyup kp_6", "73000 key enter", "74800 key enter",
]
ROUND_EXIT = ROUND_ENTRY + [
    "75500 keydown kp_6", "77030 keyup kp_6", "77200 key kp_8", "79000 key enter",
    "80500 key kp_8", "82500 key enter", "85000 exit",
]
ROUND_WIN = ROUND_ENTRY + [
    "75500 keydown kp_8", "78150 keyup kp_8", "78200 keydown kp_6", "79295 keyup kp_6",
    "79750 keydown kp_8", "80150 keyup kp_8", "82000 key enter", "85000 exit",
]
ROUND_SITES = {"round_setup": 0x9B68, "round_choice": 0x9DCC, "sound_done": 0x9D8D}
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


def record_puzzle(out, exhaust=False, probe=None, full_clock=False, round_route=None, material=False):
    if probe is None:
        probe = out / "deal"
        original = run(probe, ROOT / "assets", RUNNER,
                       PUZZLE_ENTRY + ["49500 key enter", "50000 exit"], timeout=100)
    else:
        original = [json.loads(line) for line in (probe / "events.jsonl").read_text().splitlines()]
    keys = solver_input(probe, original)
    original = out / "original"
    actions = PUZZLE_ENTRY + [f"{49500 + i * 120} key {key}" for i, key in enumerate(keys)]
    if round_route:
        won = round_route == "round-win"
        observations = run(original, ROOT / "assets", RUNNER, actions + (ROUND_WIN if won else ROUND_EXIT),
                           timeout=210, clock=True, sites=SITES | ROUND_SITES, material=material)
        choices = [e for e in observations if e["event"] == "round_choice"]
        next_node = 2 if won else 0
        if len(choices) != (1 if won else 2) or not any(
            e["event"] == "turn" and e["node"] == next_node and e["tick"] > choices[-1]["tick"]
            for e in observations
        ):
            raise ValueError(f"the original did not end the round and enter node {next_node}")
        return original
    if exhaust:
        if full_clock:
            observations = run(original, ROOT / "assets", RUNNER, actions + ENERGY_EXIT,
                               timeout=210, clock=True, sites=SITES | ENERGY_SITES, material=material)
        else:
            observations = run(original, ROOT / "assets", RUNNER, actions + ENERGY_EXIT,
                               timeout=125, sites=ENERGY_SITES, picture_sites=())
        death = next((e for e in observations if e["event"] == "chamber_complete" and e["energy"] == 0), None)
        if death is None or not any(e["event"] == "map" and e["tick"] > death["tick"] for e in observations):
            raise ValueError("the original did not run out of energy and return to the map")
        return original
    actions.append(f"{49500 + len(keys) * 120} exit")
    observations = run(original, ROOT / "assets", RUNNER, actions, clock=True, timeout=150, material=material)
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


def record_beam_writers(out, tape, reference):
    original = [e for e in reference if e["event"] == "ray_pixel"]
    points = {(e["ray_x"], e["ray_y"]) for e in original}
    watches = [f"0 watch {ROWS + 320 * y + x:x} 1 writes-{x}-{y}.tsv w" for x, y in sorted(points)]
    # Capture wipe arguments before the route's first flashlight cast.
    watches.append(f"36000 on_exec lin {CS + 0x53c:x} 4096 dump ss:sp e wipe-args")
    repeated = run(out, ROOT / "assets", RUNNER, watches + tape, timeout=100,
                   sites={"ray_pixel": SITES["ray_pixel"]}, picture_sites=())
    if original != repeated:
        raise ValueError("the writer capture changed the beam's samples")
    wipes = []
    for metadata in sorted(out.glob("wipe-args.*.json"), key=lambda p: int(p.name.split(".")[1])):
        info = json.loads(metadata.read_text())
        args = struct.unpack("<7H", metadata.with_suffix(".bin").read_bytes())
        wipes.append((info["emulated_ms"], args))
    provenance = []
    for sample in repeated:
        x, y = sample["ray_x"], sample["ray_y"]
        address = ROWS + y * 320 + x
        writes = (out / f"writes-{x}-{y}.tsv").read_text().splitlines()
        ms, writer, dest, width, _, value = next(
            parts for line in reversed(writes) if float((parts := line.split())[0]) <= sample["ms"]
        )
        byte = (int(value, 16) >> (8 * (address - int(dest, 16)))) & 255
        if byte != sample["value"] or writer != "0824:0000056D" or int(width) != 1:
            raise ValueError(f"unexpected writer for beam sample at ({x}, {y})")
        _, (caller, sx, sy, w, h, dx, dy) = next(wipe for wipe in reversed(wipes) if wipe[0] <= float(ms))
        if not (dx <= x < dx + w and dy <= y + 184 < dy + h):
            raise ValueError(f"wipe misses beam sample at ({x}, {y})")
        provenance.append({"tick": sample["tick"], "beam": [x, y], "index": byte, "address": address,
                           "writer_ip": 0x56D, "caller_ip": caller, "source": [sx + x - dx, sy + y + 184 - dy]})
    path = out / "beam-writers.jsonl"
    path.write_text("".join(json.dumps(e, sort_keys=True) + "\n" for e in provenance), encoding="ascii")
    print(file_hash(path), path.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("route", choices=("egypt", "reflector", "puzzle", "energy", "round", "round-win"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--deal", type=Path, help="reuse a recorded original puzzle deal")
    parser.add_argument("--clock", action="store_true", help="record all clock boundaries for energy")
    parser.add_argument("--material", action="store_true", help="include each board collision byte span")
    parser.add_argument("--beam-writers", action="store_true", help="record reflector sample provenance in a second run")
    args = parser.parse_args()
    if args.material and args.route == "energy" and not args.clock:
        parser.error("--material on energy requires --clock")
    if args.beam_writers and args.route != "reflector":
        parser.error("--beam-writers requires the reflector route")
    for name, digest in PINS.items():
        path = RUNNER if name == RUNNER.name else ROOT / "assets" / name
        if file_hash(path) != digest:
            raise ValueError(f"{path}: SHA-256 differs from the pinned input")
    out = new_recording_dir(args.out)
    if args.route in {"egypt", "reflector"}:
        segment = out / "original"
        tape = EGYPT if args.route == "egypt" else REFLECTOR
        events = run(segment, ROOT / "assets", RUNNER, tape, clock=True, timeout=100, material=args.material)
        if not any(e["event"] == "turn" and e["node"] == 8 for e in events):
            raise ValueError("the original did not enter the first Egypt chamber")
        if args.route == "reflector" and not any(e["event"] == "ray_hit" and e["value"] for e in events):
            raise ValueError("the original beam missed its reflector")
        if args.beam_writers:
            record_beam_writers(out / "writers", tape, events)
    else:
        segment = record_puzzle(out, exhaust=args.route == "energy", probe=args.deal,
                                full_clock=args.clock,
                                round_route=args.route if args.route in {"round", "round-win"} else None,
                                material=args.material)
    print(segment)
    for name in ("events.jsonl", "ticks.tsv" if args.route == "energy" and not args.clock else "clock.jsonl"):
        print(file_hash(segment / name), name)


if __name__ == "__main__":
    main()
