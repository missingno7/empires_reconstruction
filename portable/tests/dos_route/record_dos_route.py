"""Record the Near East save and relaunch in the untouched VGA DOS program."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess


ROOT = next(parent for parent in Path(__file__).resolve().parents
            if (parent / "docs/portable/architecture.md").is_file())
RUNNER = Path("C:/tools/dosbox-x-2026.08.31-simant-acceptance/dosbox-x-v3.exe")
PINS = {
    "dosbox-x-v3.exe": "e5b9a81acb208bab48cb01a7dac9691cd06674fac877abce54e4693ece6dbff9",
    "AEPROG.EXE": "1259348425483d8d97fd8821860b47cfdf58fc8029711eb0ed0e78ab33807a10",
    "AE000.DAT": "26948872ae87a62a881aa0845c76f99f7b0d81d1cd8a3b0dacf6b164e0ad6748",
    "AE001.DAT": "17f2351c561ab4b11b1fda7c53a3694d8d0de86fa0c74a7d2d408e172933c809",
}

# Real-mode load map under the pinned profile. Each picture sample checks
# the selector and the original row table against this mapping.
CS = 0x8240
DS = 0x17C70
ROWS = 0x43820
LIMIT = 4096
SNAPSHOTS = {"box", "irq", "read", "drain", "level", "turn"}
SITES = {
    "boot": 0x490D, "seed": 0xF90E, "random": 0xF936, "palette": 0x01CA,
    "box": 0x0424, "irq": 0x69B4, "read": 0x6B1F, "drain": 0x6B6A,
    "signin": 0xAB66, "map": 0xD26C, "level": 0x4713, "turn": 0x3A75,
    "deal": 0x8AA2, "sound": 0xCAF1, "save": 0xA13F, "shutdown": 0x49E3,
    "ray_pixel": 0x5F5B, "ray_hit": 0x601B,
}

SIGNIN = [
    "2500 key enter", "4000 key enter", "5500 key enter",
    "21600 key numlock", "22000 key kp_8", "22600 key enter",
]
ACTIONS = [
    SIGNIN + [
        "24200 key enter", "27000 key enter", "29000 key enter",
        "30000 keydown kp_6", "30900 key enter", "32000 keyup kp_6",
        "32200 key space", "33000 keydown kp_6", "35500 keyup kp_6",
        "36000 key esc", "37000 key y", "40000 exit",
    ],
    SIGNIN + ["25000 key enter", "27000 key enter", "30000 exit"],
]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def file_hash(path):
    return sha(path.read_bytes())


def new_recording_dir(path):
    out = path.resolve()
    if not out.is_relative_to(ROOT) or not out.relative_to(ROOT).parts:
        raise ValueError("use an ignored build-portable* directory in this checkout")
    if not out.relative_to(ROOT).parts[0].startswith("build-portable"):
        raise ValueError("use an ignored build-portable* directory in this checkout")
    out.mkdir(parents=True)
    return out


def archive_record(path, index):
    data = path.read_bytes()
    start, end = struct.unpack_from("<II", data, index * 4)
    if not 0 <= start < end <= len(data):
        raise ValueError(f"{path}: invalid record {index}")
    return data[start:end]


def commands():
    def observe(ip, address, length, label):
        return f"0 on_exec lin {CS + ip:x} {LIMIT} dump {address} {length:x} {label}"

    for label, ip in SITES.items():
        yield observe(ip, f"{DS:x}", 0xC580, label)
        if label in SNAPSHOTS:
            yield observe(ip, "a0000", 320 * 200, label + "-visible")
            yield observe(ip, f"{ROWS:x}", 320 * 200, label + "-rows")
        if label == "palette":
            yield observe(ip, "es:dx", 256 * 3, "dac")
        if label == "sound":
            yield observe(ip, "ss:sp+2", 2, "cue")
        if label == "drain":
            yield observe(ip, "400", 0x40, "bios")
    yield f"0 watch {DS + 0xB76:x} 4 ticks.tsv w"


def field(data, off, width=2, signed=False):
    return int.from_bytes(data[off:off + width], "little", signed=signed)


def snapshots(work):
    events = []
    for label, ip in SITES.items():
        for ordinal in range(1, LIMIT + 1):
            prefix = work / f"{label}.{ordinal}"
            metadata = Path(f"{prefix}.json")
            if not metadata.is_file():
                break
            info = json.loads(metadata.read_text())
            reg = {name: int(value, 16) for name, value in info["registers"].items()}
            if info["hit"] != ordinal or reg["cs"] * 16 != CS or reg["eip"] != ip:
                raise ValueError(f"{metadata}: unexpected execution address")
            data = Path(f"{prefix}.bin").read_bytes()
            if len(data) != 0xC580:
                raise ValueError(f"{prefix}: truncated DOS state")
            if label in SNAPSHOTS:
                off, seg = struct.unpack_from("<HH", data, 0x3924 + 184 * 4)
                if data[0xBFCD] != 5 or seg * 16 + off != ROWS:
                    raise ValueError(f"{prefix}: VGA selector or row mapping changed")
            event = {
                "event": label, "ordinal": ordinal, "ms": info["emulated_ms"],
                "tick": field(data, 0x0B76, 4), "node": field(data, 0x9ADE, signed=True),
                "slot": field(data, 0x13ED, signed=True),
                "x": field(data, 0x736, signed=True), "y": field(data, 0x738, signed=True),
                "energy": field(data, 0xB82, 1, signed=True), "tool": field(data, 0xB7E),
                "artifacts": list(data[0x437A:0x4380]),
                "random_state": field(data, 0x38F8, 4),
                "sound_pending": field(data, 0x237C),
            }
            if label in {"irq", "read", "random"}:
                event["value"] = reg["eax"] & (0xFF if label == "irq" else 0xFFFF)
            if label in {"ray_pixel", "ray_hit"}:
                event.update(
                    ray_x=reg["esi"] & 0xFFFF, ray_y=reg["edi"] & 0xFFFF,
                    value=reg["eax"] & 0xFFFF,
                )
            if label == "drain":
                bios = (work / f"bios.{ordinal}.bin").read_bytes()
                event["value"] = field(bios, field(bios, 0x1A))
            if label == "sound":
                event["value"] = field((work / f"cue.{ordinal}.bin").read_bytes(), 0)
            if label in SNAPSHOTS:
                for plane in ("visible", "rows"):
                    image = (work / f"{label}-{plane}.{ordinal}.bin").read_bytes()
                    if len(image) != 320 * 200:
                        raise ValueError(f"{prefix}: truncated {plane}")
                    event[plane] = sha(image)
            if label == "palette":
                dac = (work / f"dac.{ordinal}.bin").read_bytes()
                if len(dac) != 768 or any(component > 63 for component in dac):
                    raise ValueError(f"{prefix}: invalid VGA DAC block")
                event["dac"] = sha(dac)
            events.append(event)
        else:
            raise ValueError(f"{label} hit observation limit {LIMIT}")

    events.sort(key=lambda event: (event["ms"], SITES[event["event"]], event["ordinal"]))
    palette = None
    for event in events:
        if event["event"] == "palette":
            palette = event["dac"]
        if event["event"] in SNAPSHOTS:
            if palette is None:
                raise ValueError("snapshot before first VGA DAC write")
            event["dac"] = palette
    return events


def run(work, assets, runner, actions, previous_save=None):
    work.mkdir()
    shutil.copyfile(assets / "AEPROG.EXE", work / "AEPROG.EXE")
    shutil.copyfile(previous_save or assets / "AE000.DAT", work / "AE000.DAT")
    shutil.copyfile(assets / "AE001.DAT", work / "AE001.DAT")
    (work / "route.txt").write_text("\n".join([*commands(), *actions]) + "\n", encoding="ascii")
    (work / "RUN.BAT").write_bytes(
        b"@echo off\r\ndate 01-01-1990\r\ntime 00:00:00\r\n"
        b"AEPROG.EXE -V -SI\r\necho RETURNED>RETURNED.TXT\r\n"
    )
    (work / "dosbox.conf").write_text(
        "[sdl]\noutput=surface\nshowmenu=false\n"
        "[dosbox]\nmachine=svga_s3\nquit warning=false\n"
        "acceptance script=route.txt\nacceptance log=schedule.log\n"
        "[cpu]\ncore=normal\ncycles=fixed 12000\n"
        "[mixer]\nnosound=true\n"
        "[dos]\nsynchronize time=false\nkeyboardlayout=us\n"
        "[config]\nnumlock=on\n"
        f'[autoexec]\nmount c "{work.as_posix()}"\nc:\ncall RUN.BAT\nexit\n',
        encoding="ascii",
    )
    with (work / "host.log").open("wb") as log:
        subprocess.run(
            [str(runner), "-conf", "dosbox.conf", "-fastlaunch", "-exit", "-nomenu"],
            cwd=work, stdout=log, stderr=subprocess.STDOUT, timeout=70, check=True,
            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
    events = snapshots(work)
    (work / "events.jsonl").write_text(
        "".join(json.dumps(event, sort_keys=True) + "\n" for event in events), encoding="ascii",
    )
    return events


def check_route(events, resume):
    first = {}
    for event in events:
        first.setdefault(event["event"], event)
    required = {"boot", "signin", "level", "turn", "seed", "palette", "box", "read", "irq"}
    required |= set() if resume else {"map", "deal", "random", "save", "shutdown"}
    if missing := required - first.keys():
        raise ValueError(f"route missed {', '.join(sorted(missing))}")
    if first["seed"]["random_state"] != 0:
        raise ValueError("BIOS clock did not yield seed zero")
    if resume == ("map" in first) or first["turn"]["node"] != 0 or first["turn"]["slot"] != 9:
        raise ValueError("route did not enter the first Near East chamber in slot 9")
    if not resume:
        turns = [event for event in events if event["event"] == "box"
                 and first["turn"]["ms"] <= event["ms"] < first["shutdown"]["ms"]]
        if len({event["x"] for event in turns}) < 2 or not any(event["tool"] for event in turns):
            raise ValueError("walk or tool change missing")
        if not any(event["event"] == "save" and event["ms"] > first["deal"]["ms"] for event in events):
            raise ValueError("no slot write after the pickup")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path, help="new directory under an ignored build-portable* tree")
    parser.add_argument("--assets", default=ROOT / "assets", type=Path)
    parser.add_argument("--runner", default=RUNNER, type=Path)
    args = parser.parse_args()
    for name, digest in PINS.items():
        path = args.assets / name if name != "dosbox-x-v3.exe" else args.runner
        if file_hash(path) != digest:
            raise ValueError(f"{path}: SHA-256 differs from the route input")
    out = new_recording_dir(args.out)

    start = out / "fresh"
    print("Recording DOS fresh game through Exit and Save", flush=True)
    first = run(start, args.assets.resolve(), args.runner.resolve(), ACTIONS[0])
    check_route(first, resume=False)
    saved = start / "AE000.DAT"
    if not (start / "RETURNED.TXT").is_file() or file_hash(saved) == PINS["AE000.DAT"]:
        raise ValueError("DOS did not return after changing the save archive")
    record = archive_record(saved, 61)
    if len(record) != 272 or record[2 + 9 * 27 + 12] != 1:
        raise ValueError("Exit and Save did not store the Near East resume round")

    resumed = out / "resume"
    print("Recording DOS relaunch from the saved archive", flush=True)
    second = run(resumed, args.assets.resolve(), args.runner.resolve(), ACTIONS[1], saved)
    check_route(second, resume=True)
    first_turn = next(event for event in second if event["event"] == "turn")
    if first_turn["energy"] != record[2 + 9 * 27 + 21]:
        raise ValueError("DOS relaunch failed to restore the saved energy")
    receipt = {
        "schema": "empires-dos-route-v1", "inputs": PINS,
        "events": {work.name: file_hash(work / "events.jsonl") for work in (start, resumed)},
        "ticks": {work.name: file_hash(work / "ticks.tsv") for work in (start, resumed)},
        "event_counts": [len(first), len(second)],
        "save_archive": file_hash(saved),
        "save_records": {i: sha(archive_record(saved, i)[2:]) for i in (61, 62)},
    }
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="ascii")
    print(f"DOS route recorded with {len(first)} fresh and {len(second)} resumed events")


if __name__ == "__main__":
    main()
