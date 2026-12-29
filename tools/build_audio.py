"""Extract original German voice masters and build the game's editable Vorbis assets."""
import argparse
import concurrent.futures
import json
import re
import struct
import subprocess
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets"
MASTERS = ROOT / "audio-source" / "radio" / "de"


def names():
    script = (ROOT / 'docs/radio.md').read_text(encoding="utf-8")
    return dict(re.findall(r"^\| `(\w+)` \| (.+) \|$", script, re.MULTILINE))


def extract(bank, cues):
    data = bank.read_bytes()
    signature, hz, count = struct.unpack_from("<4sII", data)
    if signature != b"TCR1" or hz != 24000 or not 1 <= count <= len(cues):
        raise ValueError("Unexpected bank header")
    lengths = struct.unpack_from(f"<{count}I", data, 12)
    start = 12 + count * 4
    if start + sum(lengths) * 2 != len(data) or not min(lengths):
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


def encode(job):
    source, output, rate, channels, raw = job
    output.parent.mkdir(exist_ok=True, parents=True)
    args = [options.ffmpeg, "-nostdin", "-v", "error", "-y"]
    if raw:
        args += ["-f", "s16le", "-ar", str(rate), "-ac", str(channels)]
    else:
        with wave.open(str(source), "rb") as w:
            if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (rate, channels, 2):
                raise ValueError(f"{source} must be {rate} Hz, {channels} channels, PCM16")
    temp = output.with_suffix(".tmp.ogg")
    subprocess.run(args + ["-i", str(source), "-map_metadata", "-1", "-c:a", "libvorbis",
                           "-q:a", "5" if channels == 1 else "6", str(temp)], check=True)
    temp.replace(output)


def main():
    cues = names()
    if options.extract:
        extract(options.extract, cues)
    if options.only and options.only not in cues:
        raise ValueError("Unknown line name")
    jobs = []
    for name in cues:
        if options.only and name != options.only:
            continue
        jobs.append((MASTERS / f"{name}.wav", ASSETS / "radio/de" / f"{name}.ogg", 24000, 1, False))
    if not options.only:
        for name in ["title", "command", "mission-1", "mission-2", "mission-3"]:
            rate = 24000 if name.startswith("mission") else 48000
            jobs.append((ASSETS / f"{name}.pcm", ASSETS / "music" / f"{name}.ogg", rate, 2, True))
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(encode, jobs))
    print(f"Encoded {len(jobs)} Vorbis files.")
    if not options.only:
        (MASTERS / "script.json").write_text(json.dumps(cues, ensure_ascii=False, indent=2) + "\n",
                                              encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--extract", type=Path, help="TCR1 bank to unpack, preserving existing WAVs")
    parser.add_argument("--only", help="Encode only one named voice")
    options = parser.parse_args()
    main()
