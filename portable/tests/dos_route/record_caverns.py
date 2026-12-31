"""Extend the pinned DOS coverage with independently recorded cavern entries."""

import argparse
from pathlib import Path

from record_dos_route import PINS, ROOT, RUNNER, SIGNIN, file_hash, new_recording_dir, run


ENTER = ["24200 key enter", "27000 key enter", "29000 key enter", "30800 key enter"]
PLAY = ["32000 keydown kp_6", "33300 keyup kp_6", "33700 key enter",
        "34400 key space", "35100 keydown kp_8", "35800 keyup kp_8", "38000 exit"]

# The map starts at Near East for slot 9. Left selects Greece and Rome,
# Right selects India and China, and a second Right selects Egypt.
# The Expert route instead selects the original supplied slot 2. That slot
# has a genuine resume node in the second Greece and Rome round.
ROUTES = {
    "near-east": (0, 9, SIGNIN + ["23200 key f2", "23500 key esc",
                                  "23700 key f3", "24000 key esc"] + ENTER + PLAY),
    "egypt": (8, 9, SIGNIN + ["23500 key kp_6", "23800 key kp_6"] + ENTER + PLAY),
    "greece-rome": (16, 9, SIGNIN + ["23500 key kp_4"] + ENTER + PLAY),
    "india-china": (24, 9, SIGNIN + ["23500 key kp_6"] + ENTER + PLAY),
    "expert-resume": (18, 2, SIGNIN[:4] + ["21800 key kp_2", "22100 key kp_2",
                                           "22600 key enter"] + ENTER[1:] + PLAY),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("route", choices=ROUTES)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    assets = ROOT / "assets"
    for name, digest in PINS.items():
        path = RUNNER if name == RUNNER.name else assets / name
        if file_hash(path) != digest:
            raise ValueError(f"{path}: SHA-256 differs from the pinned input")
    node, slot, actions = ROUTES[args.route]
    original = new_recording_dir(args.out) / "original"
    observed = run(original, assets, RUNNER, actions, clock=True, material=True, timeout=100)
    first = next(event for event in observed if event["event"] == "turn")
    if (first["node"], first["slot"]) != (node, slot):
        raise ValueError(f"expected node {node} and slot {slot}, got {first}")
    if not any(event["event"] == "board_horizontal" for event in observed):
        raise ValueError("the route missed horizontal board collision")
    for name in ("events.jsonl", "clock.jsonl"):
        print(file_hash(original / name), name)


if __name__ == "__main__":
    main()
