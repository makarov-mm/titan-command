"""Extract original German voice masters and build the game's editable Vorbis assets."""
import argparse
import concurrent.futures
import json
import re
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets"
MASTERS = ROOT / "audio-source" / "radio" / "de"
# These crew lines shipped as finished Vorbis recordings without WAV masters.
OGG_ONLY = frozenset({
    "CrewStandBy", "CrewLocked", "CrewOpenFire", "CrewAdvanceNow", "CrewHold",
    "CrewEngine", "CrewEnRoute", "CrewCopy", "CrewStopping", "CrewPush",
    "CrewPenetration", "CrewTurretFire", "CrewEvade",
})


def names():
    # TCR1 and script.json use the game's stable line indices. Translators
    # may group dialogue differently in the human-readable tables.
    header = (ROOT / 'src/radio_lines.hpp').read_text(encoding="utf-8")
    order = re.findall(r"^[ \t]*X\((\w+)\)", header, re.MULTILINE)
    script = (ROOT / 'docs/radio.md').read_text(encoding="utf-8")
    rows = re.findall(r"^\| `(\w+)` \| (.+) \|$", script, re.MULTILINE)
    lines = dict(rows)
    if not order or len(order) != len(set(order)) or len(lines) != len(rows):
        raise ValueError("Missing or duplicate radio line identifiers")
    if set(order) != lines.keys():
        raise ValueError(f"Radio script and game disagree on {sorted(set(order) ^ lines.keys())}")
    return {name: lines[name] for name in order}


def extract(bank, cues):
    data = bank.read_bytes()
    if len(data) < 12:
        raise ValueError("Truncated bank header")
    signature, hz, count = struct.unpack_from("<4sII", data)
    if signature != b"TCR1" or hz != 24000 or not 1 <= count <= len(cues):
        raise ValueError("Unexpected bank header")
    start = 12 + count * 4
    if len(data) < start:
        raise ValueError("Truncated bank lengths")
    lengths = struct.unpack_from(f"<{count}I", data, 12)
    if start + sum(lengths) * 2 != len(data) or not min(lengths) or max(lengths) > hz * 10:
        raise ValueError("Invalid bank lengths")
    MASTERS.mkdir(exist_ok=True, parents=True)
    for name, length in zip(cues, lengths):
        dst = MASTERS / (name + ".wav")
        end = start + length * 2
        if not dst.exists():
            with wave.open(str(dst), "wb") as w:
                w.setparams((1, 2, hz, 0, "NONE", "NONE"))
                w.writeframes(data[start:end])
        start = end


def check_master(job):
    source, _, rate, channels, raw = job
    if raw:
        size = source.stat().st_size
        if size % (2 * channels) or not rate <= size // (2 * channels) <= rate * 180:
            raise ValueError(f"{source} must contain 1 to 180 seconds of stereo PCM16")
    else:
        with wave.open(str(source), "rb") as w:
            if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (rate, channels, 2):
                raise ValueError(f"{source} must be {rate} Hz, {channels} channels, PCM16")
            frames = w.getnframes()
            if not 0 < frames <= rate * 10 or len(w.readframes(frames)) != frames * channels * 2:
                raise ValueError(f"Bad voice length or truncated data in {source}")


def plan(cues, only=None):
    jobs = []
    preserved = []
    for name in cues:
        if only and name != only:
            continue
        source = MASTERS / f"{name}.wav"
        output = ASSETS / "radio/de" / f"{name}.ogg"
        if name in OGG_ONLY and not source.exists():
            # The first Vorbis packet identifies the codec, channels and rate.
            with output.open("rb") as stream:
                header = stream.read(44)
            if (header[:4] != b"OggS" or header[28:] != b"\x01vorbis" + struct.pack("<IBI", 0, 1, 24000)):
                raise ValueError(f"Expected a 24 kHz mono Vorbis recording in {output}")
            preserved.append(output)
        else:
            jobs.append((source, output, 24000, 1, False))
    if not only:
        for name in ["title", "command", "mission-1", "mission-2", "mission-3"]:
            rate = 24000 if name.startswith("mission") else 48000
            jobs.append((ASSETS / f"{name}.pcm", ASSETS / "music" / f"{name}.ogg", rate, 2, True))
    for job in jobs:
        check_master(job)
    return jobs, preserved


def encode(job, ffmpeg, stage):
    source, output, rate, channels, raw = job
    temp = stage / output.relative_to(ASSETS)
    temp.parent.mkdir(exist_ok=True, parents=True)
    args = [ffmpeg, "-nostdin", "-v", "error", "-y"]
    if raw:
        args += ["-f", "s16le", "-ar", str(rate), "-ac", str(channels)]
    subprocess.run(args + ["-i", str(source), "-map_metadata", "-1", "-c:a", "libvorbis",
                           "-q:a", "5" if channels == 1 else "6", str(temp)], check=True)
    if not temp.stat().st_size:
        raise ValueError(f"Empty encoder output for {source}")
    return temp, output


def main(options):
    cues = names()
    if options.only and options.only not in cues:
        raise ValueError("Unknown line name")
    if options.extract:
        extract(options.extract, cues)
    jobs, preserved = plan(cues, options.only)
    if not jobs:
        print(f"Preserved {options.only}. No WAV master supplied.")
        return
    # Finish every encode before replacing any shipped clip. Keep staging
    # on the same filesystem so each final replacement is atomic.
    with tempfile.TemporaryDirectory(dir=ASSETS) as folder:
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            outputs = list(pool.map(lambda job: encode(job, options.ffmpeg, Path(folder)), jobs))
        for temp, output in outputs:
            output.parent.mkdir(exist_ok=True, parents=True)
            temp.replace(output)
    if not options.only:
        (MASTERS / "script.json").write_text(json.dumps(cues, ensure_ascii=False, indent=2) + "\n",
                                              encoding="utf-8")
    print(f"Encoded {len(jobs)} Vorbis files. Preserved {len(preserved)} finished recordings.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--extract", type=Path, help="TCR1 bank to unpack, preserving existing WAVs")
    parser.add_argument("--only", help="Encode only one named voice")
    main(parser.parse_args())
