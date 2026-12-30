"""Start a local Titan Command relay without installing or fetching packages."""

import hashlib
from pathlib import Path
import runpy
import sys
import sysconfig

ROOT = Path(__file__).resolve().parent
WHEEL = "websockets-15.0.1-cp312-cp312-win_amd64.whl"
SHA256 = "fcd5cf9e305d7b8338754470cf69cf81f420459dbae8a3b40cee57417f4614a7"


def check_wheel(path):
    if hashlib.sha256(path.read_bytes()).hexdigest() != SHA256:
        raise SystemExit(f"Unexpected checksum for {WHEEL}. Use a fresh copy of the relay.")


def launch():
    if sys.version_info < (3, 11):
        raise SystemExit("Python 3.11 or newer is required.")
    wheel = ROOT / "wheels" / WHEEL
    if (wheel.is_file() and sys.implementation.cache_tag == "cpython-312"
            and sysconfig.get_platform() == "win-amd64"):
        check_wheel(wheel)
        # zipimport loads the pure-Python implementation. Its native accelerator is optional.
        sys.path.insert(0, str(wheel))
    try:
        import websockets
    except ImportError:
        raise SystemExit("Missing websockets 15.0.1. Use the x64 Python 3.12 bundle or set up .venv.")
    if websockets.__version__ != "15.0.1":
        raise SystemExit("Use websockets 15.0.1 from requirements.txt.")
    print(f"Python {sys.version.split()[0]}   websockets {websockets.__version__}", flush=True)
    if sys.argv[1:] == ["--check"]:
        sys.argv = ["test_relay.py", "-v"]
    elif sys.argv[1:] in ([], [""]):
        print("Local only   ws://127.0.0.1:38619/tc   Press Ctrl+C to stop.", flush=True)
        sys.argv = ["relay.py", "--bind", "127.0.0.1", "--port", "38619"]
    else:
        raise SystemExit("Usage: Start-Relay.cmd [--check]")
    try:
        runpy.run_path(str(ROOT / sys.argv[0]), run_name="__main__")
    except OSError as exc:
        raise SystemExit(f"Cannot start the relay. Is another copy running? {exc}")


if __name__ == "__main__":
    launch()
