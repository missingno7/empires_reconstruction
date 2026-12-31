"""Record the Near East save and relaunch in the untouched VGA DOS program."""

import argparse
from decimal import Decimal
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
MATERIAL_SITES = {"board_horizontal": (0x1F85, 1), "board_vertical": (0x2001, 38)}
SITES = {
    "boot": 0x490D, "seed": 0xF90E, "random": 0xF936, "palette": 0x01CA,
    "box": 0x0424, "irq": 0x69B4, "read": 0x6B1F, "drain": 0x6B6A,
    "signin": 0xAB66, "map": 0xD26C, "level": 0x4713, "turn": 0x3A75,
    "deal": 0x8AA2, "sound": 0xCAF1, "save": 0xA13F, "shutdown": 0x49E3,
    "ray_pixel": 0x5F5B, "ray_hit": 0x601B,
}

# Sample successful polls and the entry/exit of blocking waits. Empty busy
# polls repeat between these boundaries and would swamp the recorder.
CLOCK_SITES = {
    "delay": 0x6C26, "delay_done": 0x6C56,
    "arm": 0x6C57, "wait": 0x6C6F, "wait_done": 0x6C86,
    "deadline_due": 0x6CA0, "intro_due": 0x53A5,
    "key_wait": 0x6B1A, "key_ready": 0x6B50,
    "load": 0x656C, "load_done": 0x6770, "load_alloc": 0x684A, "load_into": 0x68AA,
}

# Input loads in the original turn loop. Repeated reads of Up have distinct
# instruction sites so a release between them can affect the latter read.
ACTION_SITES = {
    0x3CAC: (0, 0xB68), 0x3DAF: (1, 0xB6E), 0x3DBA: (0, 0xB68),
    0x3E09: (2, 0xB6C), 0x3E14: (0, 0xB68), 0x3E60: (0, 0xB68),
    0x3F41: (3, 0xB6A), 0x40E3: (0, 0xB68), 0x40EA: (4, 0xB70),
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


def commands(clock=False, sites=SITES, picture_sites=SNAPSHOTS, material=False):
    def observe(ip, address, length, label, limit=LIMIT):
        return f"0 on_exec lin {CS + ip:x} {limit} dump {address} {length:x} {label}"

    for label, ip in sites.items():
        yield observe(ip, f"{DS:x}", 0xC580, label)
        if label in picture_sites:
            yield observe(ip, "a0000", 320 * 200, label + "-visible")
            yield observe(ip, f"{ROWS:x}", 320 * 200, label + "-rows")
        if label == "palette":
            yield observe(ip, "es:dx", 256 * 3, "dac")
        if label == "sound":
            yield observe(ip, "ss:sp+2", 2, "cue")
        if label == "drain":
            yield observe(ip, "400", 0x40, "bios")
        if label == "irq" and clock:
            yield observe(ip, "ss:sp+4", 24, "irq-interrupted")
    yield f"0 watch {DS + 0xB76:x} 4 ticks.tsv w"
    if material:
        for label, (ip, stride) in MATERIAL_SITES.items():
            # At the start of the actual OR loop DS:SI points into the board
            # records and CX holds the number of individual byte reads.
            yield observe(ip, "ds:si", 6 * stride, label)
            yield observe(ip, f"{DS + 0xB76:x}", 4, label + "-tick")
    if clock:
        for label, ip in CLOCK_SITES.items():
            yield observe(ip, f"{DS + 0xB76:x}", 4, label + "-clock")
            if label in {"arm", "delay", "wait", "key_wait", "load", "load_alloc", "load_into"}:
                yield observe(ip, "ss:sp", 4, label + "-stack")
        for ip, (_, address) in ACTION_SITES.items():
            yield observe(ip, f"{DS + 0xB68:x}", 0x12, f"action-{ip:x}")


def field(data, off, width=2, signed=False):
    return int.from_bytes(data[off:off + width], "little", signed=signed)


def snapshots(work, sites=SITES, picture_sites=SNAPSHOTS):
    events = []
    for label, ip in sites.items():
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
            if label in picture_sites:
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
            if label == "irq":
                interrupted = work / f"irq-interrupted.{ordinal}.bin"
                if interrupted.is_file():
                    registers = event["interrupted"] = dict(zip(
                        ("bp", "di", "si", "ds", "es", "dx", "cx", "bx", "ax", "ip", "cs", "flags"),
                        struct.unpack("<12H", interrupted.read_bytes()),
                    ))
                    if registers["cs"] * 16 == CS and registers["ip"] in {0x8B3, 0x9AA, 0x9E9}:
                        dest = registers["es"] * 16 + registers["di"]
                        for row in range(488):
                            off, seg = struct.unpack_from("<HH", data, 0x3924 + 4 * row)
                            col = dest - (seg * 16 + off)
                            if 0 <= col < 320:
                                event["destination"] = row, col
                                break
                        else:
                            raise ValueError(f"{prefix}: interrupted draw destination outside the row table")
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
            if label in picture_sites:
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

    events.sort(key=lambda event: (event["ms"], sites[event["event"]], event["ordinal"]))
    palette = None
    for event in events:
        if event["event"] == "palette":
            palette = event["dac"]
        if event["event"] in picture_sites:
            if palette is None:
                raise ValueError("snapshot before first VGA DAC write")
            event["dac"] = palette
    return events


def clock_samples(work):
    events = []
    for label, ip in CLOCK_SITES.items():
        for ordinal in range(1, LIMIT + 1):
            stem = work / f"{label}-clock.{ordinal}"
            metadata = Path(f"{stem}.json")
            if not metadata.is_file():
                break
            info = json.loads(metadata.read_text())
            reg = {name: int(value, 16) for name, value in info["registers"].items()}
            if reg["cs"] * 16 != CS or reg["eip"] != ip or info["hit"] != ordinal:
                raise ValueError(f"{metadata}: unexpected clock observation")
            tick, = struct.unpack("<I", Path(f"{stem}.bin").read_bytes())
            event = {"event": label, "tick": tick, "ms": info["emulated_ms"], "ordinal": ordinal}
            stack = work / f"{label}-stack.{ordinal}.bin"
            if stack.is_file():
                event["caller"], event["arg"] = struct.unpack("<Hh", stack.read_bytes())
            elif label == "key_ready":
                event["value"] = reg["eax"] & 0xFFFF
            elif label == "intro_due":
                event["target"] = ((reg["edx"] & 0xFFFF) << 16) | (reg["eax"] & 0xFFFF)
            elif label == "load_done":
                event["value"] = reg["eax"] & 0xFFFF
            events.append(event)
        else:
            raise ValueError(f"{label} hit observation limit {LIMIT}")
    return sorted(events, key=lambda event: event["ms"])


def action_samples(work):
    events = []
    for ip, (action, address) in ACTION_SITES.items():
        for ordinal in range(1, LIMIT + 1):
            stem = work / f"action-{ip:x}.{ordinal}"
            metadata = Path(f"{stem}.json")
            if not metadata.is_file():
                break
            info = json.loads(metadata.read_text())
            if (int(info["registers"]["eip"], 16) != ip
                    or int(info["registers"]["cs"], 16) * 16 != CS
                    or info["hit"] != ordinal):
                raise ValueError(f"{metadata}: unexpected held-action observation")
            state = Path(f"{stem}.bin").read_bytes()
            events.append({
                "event": "action", "tick": field(state, 14, 4), "ms": info["emulated_ms"],
                "site": ip, "action": action, "held": int(field(state, address - 0xB68) != 0),
            })
        else:
            raise ValueError(f"action site {ip:x} hit observation limit {LIMIT}")
    return events


def material_samples(work):
    for label, (ip, stride) in MATERIAL_SITES.items():
        for ordinal in range(1, LIMIT + 1):
            stem = work / f"{label}.{ordinal}"
            metadata = Path(f"{stem}.json")
            if not metadata.is_file():
                break
            info = json.loads(metadata.read_text())
            reg = {name: int(value, 16) for name, value in info["registers"].items()}
            if reg["cs"] * 16 != CS or reg["eip"] != ip or info["hit"] != ordinal:
                raise ValueError(f"{metadata}: unexpected collision read")
            size = reg["ecx"] & 0xFFFF
            offset = reg["ds"] * 16 + (reg["esi"] & 0xFFFF) - (DS + 0x43B4)
            data = Path(f"{stem}.bin").read_bytes()
            if not 0 <= offset < 1000 * 10 or not 1 <= size <= 6 or len(data) != 6 * stride:
                raise ValueError(f"{metadata}: unexpected collision span")
            tick, = struct.unpack("<I", (work / f"{label}-tick.{ordinal}.bin").read_bytes())
            yield {"event": label, "ms": info["emulated_ms"], "tick": tick,
                   "offset": offset, "stride": stride, "samples": data[:size * stride:stride].hex()}
        else:
            raise ValueError(f"{label} hit observation limit {LIMIT}")


def measure_pace(events, timing):
    """Keep emulated time separate from the logical tick tape."""
    def elapsed_ns(start, end):
        return int((Decimal(str(end["ms"])) - Decimal(str(start["ms"]))) * 1_000_000)

    milestones = {}
    for event in events:
        if event["event"] in {"boot", "palette", "box", "signin", "map", "level", "turn"}:
            milestones.setdefault(event["event"], {"tick": event["tick"], "ms": event["ms"]})

    waits, loads, key_waits = [], [], []
    active_loads = []
    arm = wait = delay = None
    for event in timing:
        kind = event["event"]
        if kind == "arm":
            arm = event
        elif kind == "wait":
            wait = event
        elif kind in {"wait_done", "deadline_due"}:
            work_end = wait if kind == "wait_done" else event
            waits.append({
                "kind": kind, "caller": arm["caller"], "requested_ticks": arm["arg"],
                "arm_tick": arm["tick"], "wait_tick": work_end["tick"], "end_tick": event["tick"],
                "work_ns": elapsed_ns(arm, work_end), "blocked_ns": elapsed_ns(work_end, event),
            })
        elif kind == "delay":
            delay = event
        elif kind == "delay_done":
            waits.append({
                "kind": kind, "caller": delay["caller"], "requested_ticks": delay["arg"],
                "wait_tick": delay["tick"], "end_tick": event["tick"],
                "blocked_ns": elapsed_ns(delay, event),
            })
        elif kind == "load":
            active_loads.append(event)
        elif kind == "load_done":
            start = active_loads.pop()
            loads.append({
                "record": start["arg"] & 0xFFFF, "caller": start["caller"],
                "start_tick": start["tick"], "end_tick": event["tick"],
                "decoded_bytes": event["value"], "elapsed_ns": elapsed_ns(start, event),
            })
    request = None
    reads = (event for event in events if event["event"] == "read")
    asks = (event for event in timing if event["event"] == "key_wait")
    for event in sorted((*reads, *asks), key=lambda entry: entry["ms"]):
        if event["event"] == "key_wait":
            if request is None:
                request = event
        elif request is not None:
            key_waits.append({
                "caller": request["caller"], "start_tick": request["tick"], "end_tick": event["tick"],
                "elapsed_ns": elapsed_ns(request, event),
            })
            request = None
    return {
        "schema": "empires-dos-pace-v1", "milestones": milestones,
        "waits": waits, "loads": loads, "key_waits": key_waits,
    }


def run(work, assets, runner, actions, previous_save=None, *, clock=False, timeout=70,
        sites=SITES, picture_sites=SNAPSHOTS, material=False):
    work.mkdir()
    shutil.copyfile(assets / "AEPROG.EXE", work / "AEPROG.EXE")
    shutil.copyfile(previous_save or assets / "AE000.DAT", work / "AE000.DAT")
    shutil.copyfile(assets / "AE001.DAT", work / "AE001.DAT")
    (work / "route.txt").write_text(
        "\n".join([*commands(clock, sites, picture_sites, material), *actions]) + "\n", encoding="ascii",
    )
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
            cwd=work, stdout=log, stderr=subprocess.STDOUT, timeout=timeout, check=True,
            env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
    events = snapshots(work, sites, picture_sites)
    if material:
        events = sorted([*events, *material_samples(work)], key=lambda event: event["ms"])
    (work / "events.jsonl").write_text(
        "".join(json.dumps(event, sort_keys=True) + "\n" for event in events), encoding="ascii",
    )
    if clock:
        timing = sorted(clock_samples(work) + action_samples(work), key=lambda event: event["ms"])
        (work / "clock.jsonl").write_text(
            "".join(json.dumps(event, sort_keys=True) + "\n" for event in timing),
            encoding="ascii",
        )
        (work / "pace.json").write_text(
            json.dumps(measure_pace(events, timing), indent=2) + "\n", encoding="ascii",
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
    parser.add_argument("--clock", action="store_true", help="capture the route's clock boundaries")
    parser.add_argument("--material", action="store_true", help="include each board collision byte span")
    args = parser.parse_args()
    if args.material and not args.clock:
        parser.error("--material requires --clock")
    for name, digest in PINS.items():
        path = args.assets / name if name != "dosbox-x-v3.exe" else args.runner
        if file_hash(path) != digest:
            raise ValueError(f"{path}: SHA-256 differs from the route input")
    out = new_recording_dir(args.out)

    start = out / "fresh"
    print("Recording DOS fresh game through Exit and Save", flush=True)
    first = run(start, args.assets.resolve(), args.runner.resolve(), ACTIONS[0],
                clock=args.clock, material=args.material)
    check_route(first, resume=False)
    saved = start / "AE000.DAT"
    if not (start / "RETURNED.TXT").is_file() or file_hash(saved) == PINS["AE000.DAT"]:
        raise ValueError("DOS did not return after changing the save archive")
    record = archive_record(saved, 61)
    if len(record) != 272 or record[2 + 9 * 27 + 12] != 1:
        raise ValueError("Exit and Save did not store the Near East resume round")

    resumed = out / "resume"
    print("Recording DOS relaunch from the saved archive", flush=True)
    second = run(resumed, args.assets.resolve(), args.runner.resolve(), ACTIONS[1], saved,
                 clock=args.clock, material=args.material)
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
    if args.clock:
        receipt["clock"] = {work.name: file_hash(work / "clock.jsonl") for work in (start, resumed)}
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="ascii")
    print(f"DOS route recorded with {len(first)} fresh and {len(second)} resumed events")


if __name__ == "__main__":
    main()
