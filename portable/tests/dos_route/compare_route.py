"""Replay original scan transitions and compare ordered, exact observations."""
import argparse
import json
import os
from pathlib import Path
import subprocess

from record_dos_route import archive_record, new_recording_dir, sha


ASCII = {0x01: 27, 0x15: ord("y"), 0x1C: 13, 0x39: 32}
FIELDS = {
    "palette": ("tick", "dac"),
    "box": ("tick", "visible", "rows", "dac", "node", "x", "y", "slot", "energy", "tool", "artifacts"),
    "read": ("tick", "value", "visible", "rows", "dac"),
    "drain": ("tick", "value", "visible", "rows", "dac"),
    "irq": ("tick", "value", "visible", "rows", "dac"),
    "seed": ("tick", "random_state"),
    "random": ("tick", "value", "random_state"),
    "sound": ("tick", "value", "sound_pending"),
    "sound_done": ("tick",),
    "ray_pixel": ("tick", "ray_x", "ray_y", "value"),
    "ray_hit": ("tick", "ray_x", "ray_y", "value"),
    "board_horizontal": ("tick", "offset", "stride", "samples"),
    "board_vertical": ("tick", "offset", "stride", "samples"),
    "save": ("tick", "node", "x", "y", "slot", "energy", "tool", "artifacts"),
}


def events(path):
    return [json.loads(line) for line in path.read_text().splitlines()]


def read_key(word):
    return (word & 0xFF) or (0x100 | (word >> 8))


def compare(original, candidate, kinds, fields):
    dos = [event for event in original if event["event"] in kinds]
    port = [event for event in candidate if event["event"] in kinds]
    for ordinal, (a, b) in enumerate(zip(dos, port), 1):
        labels = ("event",) + fields.get(a["event"], ())
        diff = {}
        for label in labels:
            left = a.get(label)
            right = b.get(label)
            if a["event"] == "read" and label == "value":
                left = read_key(left)
            if left != right:
                diff[label] = {"dos": left, "core": right}
        if diff:
            return {"ordinal": ordinal, "event": a["event"], "fields": diff}
    if len(dos) != len(port):
        return {"counts": {"dos": len(dos), "core": len(port)}}
    return {"matched": len(dos)}


def clock_tape(original, boundaries, finite_capture):
    observed = {"palette", "box", "irq", "read", "drain", "save", "random", "sound_done"}
    observed |= {"board_horizontal", "board_vertical"}
    first_palette = next(e["ms"] for e in original if e["event"] == "palette")
    merged = sorted([*boundaries, *(e for e in original if e["event"] in observed)],
                    key=lambda e: e["ms"])
    for event in merged:
        kind = event["event"]
        if kind in {"load_alloc", "load_into"}:
            continue
        # DOS installs the VGA overlay from record 2. C17 already contains
        # those primitives. The first palette still anchors that elapsed time.
        if kind in {"load", "load_done"} and event["ms"] < first_palette:
            continue
        value = 0
        extent = 0
        if kind == "irq":
            value = event["value"] | (ASCII.get(event["value"], 0) << 8)
            interrupted = event.get("interrupted", {})
            if interrupted.get("cs") == 0x824:
                ip = interrupted["ip"]
                if interrupted["es"] == 0xA000 and ip in {0x417, 0x419, 0x41B, 0x41D}:
                    kind = "irq_box"
                    value |= interrupted["di"] << 16
                elif ip in {0x8B3, 0x9AA, 0x9E9}:
                    row, col = event["destination"]
                    kind = "irq_bitmap" if ip == 0x8B3 else "irq_sprite"
                    end_col = col + 2 * (interrupted["cx"] - (ip == 0x9E9))
                    extent = end_col | ((row + interrupted["dx"]) << 16)
                    if kind == "irq_sprite":
                        row -= 184
                    destination = row * 320 + col
                    if not 0 <= destination < 65536:
                        raise ValueError("interrupted draw outside the captured work rows")
                    value |= destination << 16
        elif kind in {"delay", "arm", "load"}:
            value = event["arg"] & 0xFFFF
        elif kind == "intro_due":
            value = event["target"]
        elif kind in {"key_ready", "load_done", "drain"}:
            value = event["value"]
        elif kind == "action":
            value = (event["action"] << 1) | event["held"]
        yield f'{kind} {event["tick"]} {value} {extent}\n'
    if finite_capture:
        yield f'end {merged[-1]["tick"]} 0 0\n'


def run(exe, assets, work, original, original_save=None, *, clock=None,
        memory_saves=False, finite_capture=False):
    work.mkdir()
    tape = work / "tape.txt"
    if clock is None:
        tape.write_text("".join(
            f'{event["tick"]} {event["value"]} {ASCII.get(event["value"], 0)}\n'
            for event in original if event["event"] == "irq"
        ))
    else:
        tape.write_text("".join(clock_tape(original, clock, finite_capture)))
    if original_save:
        for index in (61, 62):
            (work / f"AE000_{index:03d}.rec").write_bytes(archive_record(original_save, index)[2:])
    seed = next(event["random_state"] for event in original if event["event"] == "seed")
    stop = str(max(event["tick"] for event in original) + 32)
    trace = work / "events.jsonl"
    env = os.environ.copy()
    for name in ("EMPIRES_TRACE", "EMPIRES_NOSOUND"):
        env.pop(name, None)
    log_path = work / "host.log"
    command = [str(exe), str(assets), str(work), str(tape), stop, str(seed)]
    if clock is not None:
        command.append("--clock")
    if memory_saves:
        command.append("--memory-saves")
    with trace.open("wb") as stream, log_path.open("wb") as log:
        result = subprocess.run(command, cwd=work, stdout=stream, stderr=log, env=env, timeout=30)
    if result.returncode not in {0, 3}:
        result.check_returncode()
    return events(trace), log_path.read_text().strip() if result.returncode else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--assets", default=Path("assets"), type=Path)
    parser.add_argument("--clock", action="store_true", help="replay the original clock boundaries")
    parser.add_argument("--memory-saves", action="store_true", help="use the byte storage interface")
    parser.add_argument("--segment", action="store_true", help="compare one bounded recording")
    args = parser.parse_args()
    out = new_recording_dir(args.out)
    result = {}
    original_save = args.original / "fresh" / "AE000.DAT"
    stages = {"segment": args.original} if args.segment else {
        "fresh": args.original / "fresh", "resume": args.original / "resume",
    }
    for name, reference in stages.items():
        original = events(reference / "events.jsonl")
        clock = events(reference / "clock.jsonl") if args.clock else None
        candidate, driver_error = run(
            args.candidate.resolve(), args.assets.resolve(), out / name, original,
            original_save if name == "resume" else None, clock=clock, memory_saves=args.memory_saves,
            finite_capture=name != "fresh",
        )
        report = {"sequence": compare(original, candidate, FIELDS.keys(), FIELDS)}
        for kind in FIELDS:
            report[kind] = compare(original, candidate, {kind}, FIELDS)
        report["box_picture"] = compare(
            original, candidate, {"box"}, {"box": ("visible", "rows", "dac")},
        )
        report["read_keys"] = compare(original, candidate, {"read"}, {"read": ("value",)})
        if driver_error is not None:
            report["driver_error"] = driver_error
        if name == "fresh":
            records = {}
            for index in (61, 62):
                expected = archive_record(original_save, index)[2:]
                path = out / name / f"AE000_{index:03d}.rec"
                actual = path.read_bytes() if path.exists() else None
                records[str(index)] = {
                    "equal": actual == expected,
                    "dos": sha(expected), "core": sha(actual) if actual is not None else None,
                }
            report["save_records"] = records
        result[name] = report
    (out / "comparison.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))
    return int(any("matched" not in report["sequence"] or "driver_error" in report
                   for report in result.values())
               or any(not record["equal"] for record in result.get("fresh", {}).get("save_records", {}).values()))


if __name__ == "__main__":
    raise SystemExit(main())
