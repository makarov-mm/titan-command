"""Build a Windows local relay zip from an existing, pinned wheel. Never downloads."""

import argparse
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

from launcher import ROOT, WHEEL, check_wheel


def bundle(wheel, output):
    check_wheel(wheel)
    with ZipFile(wheel) as source:
        license_text = source.read("websockets-15.0.1.dist-info/LICENSE")
    output.parent.mkdir(exist_ok=True, parents=True)
    with ZipFile(output, "x", ZIP_DEFLATED) as archive:
        for name in ("Start-Relay.cmd", "launcher.py", "relay.py", "requirements.txt",
                     "test_relay.py", "README.md", "Caddyfile", "compose.yaml",
                     "Dockerfile", ".dockerignore", "package_windows.py"):
            archive.write(ROOT / name, name)
        archive.write(wheel, "wheels/" + WHEEL)
        archive.writestr("LICENSE-websockets.txt", license_text)
    print(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("wheel", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    bundle(args.wheel, args.output)
