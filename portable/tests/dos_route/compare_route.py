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
    "irq": ("tick", "value", "visible", "rows", "dac"),
    "seed": ("tick", "random_state"),
    "random": ("tick", "value", "random_state"),
    "sound": ("tick", "value", "sound_pending"),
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


def run(exe, assets, work, original, original_save=None):
    work.mkdir()
    tape = work / "irq.txt"
    tape.write_text("".join(
        f'{event["tick"]} {event["value"]} {ASCII.get(event["value"], 0)}\n'
        for event in original if event["event"] == "irq"
    ))
    if original_save:
        for index in (61, 62):
            (work / f"AE000_{index:03d}.rec").write_bytes(archive_record(original_save, index)[2:])
    seed = next(event["random_state"] for event in original if event["event"] == "seed")
    stop = str(max(event["tick"] for event in original) + 32)
    trace = work / "events.jsonl"
    env = os.environ.copy()
    for name in ("EMPIRES_TRACE", "EMPIRES_NOSOUND"):
        env.pop(name, None)
    with trace.open("wb") as stream, (work / "host.log").open("wb") as log:
        subprocess.run(
            [str(exe), str(assets), str(work), str(tape), stop, str(seed)],
            cwd=work, stdout=stream, stderr=log, env=env, timeout=30, check=True,
        )
    return events(trace)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--assets", default=Path("assets"), type=Path)
    args = parser.parse_args()
    out = new_recording_dir(args.out)
    result = {}
    original_save = args.original / "fresh" / "AE000.DAT"
    for name in ("fresh", "resume"):
        original = events(args.original / name / "events.jsonl")
        candidate = run(
            args.candidate.resolve(), args.assets.resolve(), out / name, original,
            original_save if name == "resume" else None,
        )
        report = {"sequence": compare(original, candidate, FIELDS.keys(), FIELDS)}
        for kind in FIELDS:
            report[kind] = compare(original, candidate, {kind}, FIELDS)
        report["box_picture"] = compare(
            original, candidate, {"box"}, {"box": ("visible", "rows", "dac")},
        )
        report["read_keys"] = compare(original, candidate, {"read"}, {"read": ("value",)})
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
    return int(any("matched" not in report["sequence"] for report in result.values())
               or any(not record["equal"] for record in result["fresh"]["save_records"].values()))


if __name__ == "__main__":
    raise SystemExit(main())
