"""Verify radio assets and editing workflows without running FFmpeg."""
import json
import struct
import sys
import tempfile
import unittest
import wave
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build_audio as audio


class AudioBuildTests(unittest.TestCase):
    def test_repository_inputs(self):
        cues = audio.names()
        index = json.loads((audio.MASTERS / "script.json").read_text(encoding="utf-8"))
        self.assertEqual(list(cues.items()), list(index.items()))
        self.assertEqual(list(cues)[168:174],
                         ["UnionRoll", "UnionPower", "UnionForge", "CaravanRoll", "CaravanBay", "CrewStandBy"])
        jobs, kept = audio.plan(cues)
        self.assertEqual(len(jobs) + len(kept), len(cues) + 5)
        self.assertEqual({p.stem for p in kept},
                         {k for k in audio.OGG_ONLY if not (audio.MASTERS / f"{k}.wav").exists()})

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=Path.cwd())
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def test_legacy_order(self):
        cues = audio.names()
        (self.root / "docs").mkdir()
        (self.root / "src").mkdir()
        (self.root / "src/radio_lines.hpp").write_bytes((audio.ROOT / "src/radio_lines.hpp").read_bytes())
        rows = [f"| `{name}` | {text} |" for name, text in reversed(cues.items())]
        script = self.root / "docs/radio.md"
        script.write_text("\n".join(rows), encoding="utf-8")
        count = 173
        bank = self.root / "legacy.pcm"
        bank.write_bytes(struct.pack("<4sII", b"TCR1", 24000, count) + struct.pack("<I", 1) * count
                         + struct.pack(f"<{count}h", *range(count)))
        with patch.multiple(audio, ROOT=self.root, MASTERS=self.root):
            audio.extract(bank, audio.names())
            for name, index in (("UnionRoll", 168), ("CaravanBay", 172)):
                with wave.open(str(self.root / f"{name}.wav"), "rb") as clip:
                    self.assertEqual(clip.readframes(1), struct.pack("<h", index))
            self.assertFalse((self.root / "CrewStandBy.wav").exists())
            script.write_text("\n".join(rows + rows[:1]), encoding="utf-8")
            with self.assertRaises(ValueError):
                audio.names()

    def test_preserve_and_stage(self):
        options = SimpleNamespace(only=None, extract=None, ffmpeg="unused")
        clips = self.root / "radio/de"
        clips.mkdir(parents=True)
        preserved = clips / "CrewStandBy.ogg"
        original = (audio.ASSETS / "radio/de/CrewStandBy.ogg").read_bytes()
        preserved.write_bytes(original)
        edited = clips / "CrewRing.ogg"
        edited.write_bytes(b"old")
        with wave.open(str(self.root / "CrewRing.wav"), "wb") as w:
            w.setparams((1, 2, 24000, 0, "NONE", "NONE"))
            w.writeframes(b"\0\0")
        for track in ("title", "command", "mission-1", "mission-2", "mission-3"):
            (self.root / f"{track}.pcm").write_bytes(bytes(48000 * 4))

        def fake_encoder(args, check):
            self.assertNotEqual(Path(args[-1]).name, preserved.name)
            Path(args[-1]).write_bytes(b"new")

        def late_failure(args, check):
            if Path(args[-1]).name == "mission-3.ogg":
                raise OSError("last song failed")
            fake_encoder(args, check)

        cues = {"CrewRing": "One", "CrewStandBy": "Two"}
        with patch.multiple(audio, ASSETS=self.root, MASTERS=self.root), \
                patch.object(audio, "names", return_value=cues), patch.object(audio.subprocess, "run") as run:
            preserved.write_bytes(b"broken")
            with self.assertRaises(ValueError):
                audio.main(options)
            run.assert_not_called()
            preserved.write_bytes(original)
            options.only = "CrewStandBy"
            audio.main(options)
            run.assert_not_called()
            options.only = None
            run.side_effect = late_failure
            with self.assertRaises(OSError):
                audio.main(options)
            self.assertEqual(edited.read_bytes(), b"old")
            run.side_effect = fake_encoder
            audio.main(options)
            self.assertEqual(edited.read_bytes(), b"new")
            self.assertEqual(preserved.read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
