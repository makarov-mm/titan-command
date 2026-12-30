"""Run independent macOS clients and check each peer's lockstep receipts."""
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

mode, game, output = sys.argv[1:]
room = mode in ("eight", "mixed")
peers = {"eight": 8, "mixed": 4, "duel": 2, "coop": 2, "migration": 3}[mode]
folder = Path(tempfile.mkdtemp(prefix=mode + "-", dir=output))
children = []
deadline = time.monotonic() + 130


def directory(i):
    return folder if room else folder / ("guest%d" % i if i else "host")


def log(i):
    return folder / ("peer-%d.log" % i)


def start(i, port):
    directory(i).mkdir(exist_ok=True)
    if room:
        args = [str(port)] + (["4"] if peers == 4 else [])
    else:
        api = "--opengl" if mode == "coop" and i else "--metal"
        args = ["--smoke-" + mode, str(port), "--windowed", api, "--width", "960", "--height", "540"]
        if mode == "migration":
            # Keep three simultaneous game windows within the probe timeout.
            args.extend(["--rt", "off"])
    with log(i).open("wb") as stream:
        children.append(subprocess.Popen([game] + args, cwd=directory(i), stdout=stream, stderr=subprocess.STDOUT))


def wait_for(predicate, description):
    while True:
        for i, child in enumerate(children):
            if child.poll() not in (0, None):
                raise RuntimeError(f"Peer {i} exited with {child.returncode}")
        value = predicate()
        if value:
            return value
        if time.monotonic() > deadline or all(p.poll() is not None for p in children):
            raise RuntimeError("Missing " + description)
        time.sleep(0.05)


def listener():
    if room:
        path = folder / "listener.txt"
        return int(path.read_text()) if path.exists() else None
    match = re.search(r"DUEL HOST (\d+)\s", log(0).read_text())
    return int(match[1]) if match else None


def verify(i, pattern):
    match = re.search(pattern, log(i).read_text(), re.MULTILINE)
    if not match:
        raise RuntimeError(f"Peer {i} missing {pattern}")
    return match


def survivors_ready():
    seats = set()
    for i in range(1, peers):
        match = re.search(r"DUEL MIGRATED seat=([12]) host=1 tick=", log(i).read_text())
        if not match or not (directory(i) / "new-host.png").is_file():
            return False
        seats.add(match[1])
    return len(seats) == 2


def check_room():
    seats = set()
    for i in range(peers):
        seat = verify(i, f"^INITIAL seat=([0-7]) orders={peers} tick=181$")[1]
        seats.add(int(seat))
        if i:
            verify(i, f"^PASS seat={seat} host=1 orders={peers-1} tick=302 winner=7$")
        else:
            verify(i, "^INITIAL seat=0 ")
            verify(i, "^PASS host=closed$")
    if seats != set(range(peers)):
        raise RuntimeError("Incorrect seat assignment")


def check_game():
    for i in range(peers):
        verify(i, "DUEL GUEST PASS" if i else "DUEL HOST PASS")
        if mode == "duel" and not (directory(i) / "shared-pause.png").is_file():
            raise RuntimeError("Missing pause and chat capture")
    if mode == "coop":
        verify(1, "VIA DISCOVERY")
    if mode != "migration":
        for event in ("MINIMIZED", "RESTORED", "RECOVERED"):
            verify(1, "DUEL " + event)


print("Logs in", folder, flush=True)
try:
    start(0, 0)
    port = wait_for(listener, "loopback listener")
    if not 0 < port <= 65535:
        raise RuntimeError("Invalid port")
    for index in range(1, peers):
        start(index, port)
    if mode == "migration":
        wait_for(survivors_ready, "migration receipts")
        for index in range(1, peers):
            (directory(index) / "migration.done").touch()
    wait_for(lambda: all(p.poll() == 0 for p in children), "clean exits")
    if room:
        check_room()
    else:
        check_game()
finally:
    for process in children:
        if process.poll() is None:
            process.kill()
        process.wait()
    for index in range(len(children)):
        print(log(index).read_text(errors="replace")[-2000:])
