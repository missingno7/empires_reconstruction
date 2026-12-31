"""Play two original input tapes singly and with two workers in one process."""

import argparse
from pathlib import Path
import subprocess

from compare_route import ASCII, archive_record, events, sha


def write_tape(source, output):
    original = events(source / "events.jsonl")
    seed = next(event["random_state"] for event in original if event["event"] == "seed")
    stop = max(event["tick"] for event in original) + 32
    with output.open("w", encoding="ascii") as tape:
        tape.write(f"{seed} {stop}\n")
        for event in original:
            if event["event"] == "irq":
                scan = event["value"]
                tape.write(f'{event["tick"]} {scan} {ASCII.get(scan, 0)}\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("headless", type=Path)
    parser.add_argument("assets", type=Path)
    parser.add_argument("recordings", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    dat_before = {path: sha(path.read_bytes()) for path in args.assets.glob("*.DAT")}
    near_east = args.output / "near-east.tape"
    egypt = args.output / "egypt.tape"
    resume = args.output / "resume.tape"
    round_end = args.output / "round-end.tape"
    write_tape(args.recordings / "material-main/fresh", near_east)
    write_tape(args.recordings / "material-egypt/original", egypt)
    write_tape(args.recordings / "material-main/resume", resume)
    write_tape(args.recordings / "material-round/original", round_end)

    def replay(*tapes):
        return subprocess.check_output(
            [args.headless.resolve(), args.assets, *tapes], text=True, timeout=60
        ).splitlines()

    single = replay(near_east, "--save-out", resume) + replay(egypt)
    alternating = replay(near_east, egypt)
    if alternating != single:
        raise SystemExit(f"interleaved results differ\nsingle: {single}\nalternating: {alternating}")
    if any(field not in single[0] for field in ("chamber=1000", "finished=1", " save61=", " save62=")):
        raise SystemExit(f"Near East tape missed the save and exit: {single[0]}")
    if "chamber=1004" not in single[1]:
        raise SystemExit(f"Egypt tape missed the recorded chamber: {single[1]}")
    original_save = args.recordings / "material-main/fresh/AE000.DAT"
    for record in (61, 62):
        if Path(f"{resume}.{record}").read_bytes() != archive_record(original_save, record)[2:]:
            raise SystemExit(f"Near East save payload {record} differs from DOS")
    resumed = replay(resume)[0]
    if "chamber=1000" not in resumed:
        raise SystemExit(f"resume tape missed the saved chamber: {resumed}")
    cancellation = replay(round_end, "--stop-at-cue")[0]
    if "stopped=1" not in cancellation:
        raise SystemExit(f"round tape missed the cue wait: {cancellation}")
    if any(sha(path.read_bytes()) != digest for path, digest in dat_before.items()):
        raise SystemExit("headless session changed an original DAT")
    print("Near East and Egypt handoffs equal in single and interleaved runs")
    print("\n".join(single))
    print("Both save payloads equal DOS, resume reached Near East, and DAT hashes agree")
    print("Round playback stopped at a cue wait")


if __name__ == "__main__":
    main()
