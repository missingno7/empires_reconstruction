"""Compare engine-client PCM and find exact client pictures in the existing DOS captures."""

import argparse
from pathlib import Path
import shutil
import struct
import subprocess
import zlib

from compare_route import ASCII, archive_record, events, sha
from record_dos_route import new_recording_dir


KEYS = {0x48: 0, 0x50: 1, 0x4B: 2, 0x4D: 3, 0x1C: 4, 1: 5, 0x39: 6, 0x0E: 7}
WIDTH, HEIGHT = 320, 200


def action_rows(recording):
    seed = next(event["random_state"] for event in recording if event["event"] == "seed")
    yield f"{seed} {max(event['tick'] for event in recording) + 32}\n"
    for event in recording:
        if event["event"] != "irq":
            continue
        raw = event["value"]
        scan, pressed = raw & 0x7F, int(raw < 0x80)
        if scan in KEYS:
            kind, value = KEYS[scan], 0
        elif 0x3B <= scan <= 0x44:
            kind, value = 9, scan - 0x3A
        elif scan == 0x45:
            continue
        elif raw in ASCII or not pressed:
            kind, value = 8, ASCII.get(raw, 0)
        else:
            raise ValueError(f"DOS scan {scan:02x} has no semantic action")
        yield f"{event['tick']} {kind} {pressed} {value}\n"


def write_pair(path, left, right, palette):
    colors = [bytes((value << 2) | (value >> 4) for value in palette[i:i + 3])
              for i in range(0, len(palette), 3)]

    def png_chunk(name, value):
        return (struct.pack(">I", len(value)) + name + value
                + struct.pack(">I", zlib.crc32(name + value)))

    rows = bytearray()
    for y in range(HEIGHT):
        rows.append(0)
        for plane in (left, right):
            rows.extend(b"".join(colors[i] for i in plane[y * WIDTH:(y + 1) * WIDTH]))
    header = struct.pack(">IIBBBBB", WIDTH * 2, HEIGHT, 8, 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", header)
                     + png_chunk(b"IDAT", zlib.compress(rows)) + png_chunk(b"IEND", b""))


def compare(exe, assets, source, out, saved=None, pictures=None):
    out.mkdir()
    raw = pictures or source
    recording = events(source / "events.jsonl")
    (out / "actions.txt").write_text("".join(action_rows(recording)), encoding="ascii")
    # Keep one instance of each indexed frame. Capture repeated cursor frames only once.
    palettes, frames = {}, {}
    for event in recording:
        if event["event"] == "palette":
            ordinal = event["ordinal"]
            data = (raw / f"dac.{ordinal}.bin").read_bytes()
            if sha(data) != event["dac"]:
                raise AssertionError(f"DOS palette hash differs at publication {ordinal}")
            palettes[event["dac"]] = data
        if event["event"] == "box":
            frames.setdefault((event["visible"], event["dac"]), event)
    (out / "pictures.txt").write_text("".join(
        f"{event['ordinal']} {index} {dac}\n" for (index, dac), event in frames.items()
    ), encoding="ascii")
    if saved is not None:
        (out / "import").mkdir()
        for record in (61, 62):
            (out / "import" / f"AE000_{record:03d}.rec").write_bytes(archive_record(saved, record)[2:])
    for backend in (0, 1, 2):
        subprocess.run([exe, assets, out, str(backend)], check=True, timeout=90)
    matched = []
    for event in frames.values():
        ordinal = event["ordinal"]
        result = out / f"{ordinal}.client"
        if not result.exists():
            continue
        original = (raw / f"box-visible.{ordinal}.bin").read_bytes()
        picture = result.read_bytes()
        palette = palettes[event["dac"]]
        if sha(original) != event["visible"] or original != picture[:WIDTH * HEIGHT] or palette != picture[WIDTH * HEIGHT:]:
            raise AssertionError(f"Picture bytes differ at DOS publication {ordinal}")
        write_pair(out / f"{ordinal:04}-dos-client.png", original, picture[:WIDTH * HEIGHT], palette)
        matched.append((ordinal, event["tick"], event["node"]))
    (out / "matched.txt").write_text("".join(f"{i} {t} {n:x}\n" for i, t, n in matched), encoding="ascii")
    print(f"{out.name}: {len(matched)} exact index and palette matches", flush=True)


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("probe", type=Path)
    args.add_argument("assets", type=Path)
    args.add_argument("recordings", type=Path)
    args.add_argument("output", type=Path)
    opts = args.parse_args()
    output = new_recording_dir(opts.output)
    original = opts.recordings
    stages = {"near-east": "material-main/fresh", "resume": "material-main/resume",
              "puzzle": "material-puzzle-solved"}
    stages.update((name, f"material-{name}/original") for name in
                  ("egypt", "energy", "reflector", "round", "round-win", "round-win-held"))
    before = {path: sha(path.read_bytes()) for path in opts.assets.glob("*.DAT")}
    for name, stage in stages.items():
        saved = original / "material-main/fresh/AE000.DAT" if name == "resume" else None
        raw = original / "material-round/original" if name == "puzzle" else None
        compare(opts.probe.resolve(), opts.assets, original / stage, output / name, saved, raw)
    gallery = output / "gallery"
    gallery.mkdir()
    examples = {
        "01-title": ("near-east", 2), "02-sign-in": ("near-east", 309),
        "03-map": ("near-east", 322), "04-near-east-chamber": ("near-east", 379),
        "05-puzzle": ("puzzle", 779), "06-egypt-chamber": ("egypt", 379),
        "07-dialog": ("egypt", 350),
    }
    for name, (route, ordinal) in examples.items():
        shutil.copyfile(output / route / f"{ordinal:04}-dos-client.png", gallery / f"{name}.png")
    if any(sha(path.read_bytes()) != old for path, old in before.items()):
        raise AssertionError("Client test changed an original DAT")


if __name__ == "__main__":
    main()
