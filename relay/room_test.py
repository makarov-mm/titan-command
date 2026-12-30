"""Exercise the actual room_process C++ clients against an isolated loopback relay."""

import argparse
import asyncio
import re
import subprocess
import tempfile
from pathlib import Path

from relay import Peer, Relay


def simulate_delay(milliseconds):
    """Delay only this test process. WebSockets always deliver in send order."""
    send = Peer.send

    def enqueue(peer, data):
        loop = asyncio.get_running_loop()
        # Windows timers can give several sends the same timestamp.
        # Ties in asyncio's timer heap have no guaranteed order.
        due = max(loop.time() + milliseconds / 1000, getattr(peer, "_test_delivery", 0) + .0001)
        peer._test_delivery = due
        loop.call_at(due, send, peer, data)

    Peer.send = enqueue


def receipts(folder, count):
    seats = set()
    for i in range(count):
        log = (folder / f"peer-{i}.log").read_text(encoding="utf-8", errors="replace")
        print(log.strip())
        match = re.search(rf"^INITIAL seat=([0-7]) orders={count} tick=181$", log, re.M)
        if not match:
            raise RuntimeError(f"No order receipt from process {i}")
        seat = int(match[1])
        seats.add(seat)
        if i == 0:
            if seat != 0 or "PASS host=closed" not in log:
                raise RuntimeError("The original host did not disconnect")
        elif f"PASS seat={seat} host=1 orders={count - 1} tick=302 winner=7" not in log:
            raise RuntimeError(f"No migration receipt from seat {seat}")
    if seats != set(range(count)):
        raise RuntimeError("Incorrect assignment of human seats")


async def exercise(args, folder):
    relay = Relay()
    game = args.game.resolve(strict=True)
    clients = []
    async with relay.serve("127.0.0.1", 0) as server:
        port = server.sockets[0].getsockname()[1]
        url = f"ws://127.0.0.1:{port}/tc"

        async def launch(code):
            log = folder / f"peer-{len(clients)}.log"
            with log.open("wb") as stream:
                child = await asyncio.create_subprocess_exec(
                    str(game), "--relay", url, code, str(args.peers),
                    cwd=folder, stdout=stream, stderr=subprocess.STDOUT,
                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            clients.append(child)

        try:
            async with asyncio.timeout(120):
                await launch("host")
                marker = folder / "listener.txt"
                while not marker.is_file():
                    if clients[0].returncode is not None:
                        raise RuntimeError("Host exited before creating the relay room")
                    await asyncio.sleep(.05)
                code = marker.read_text(encoding="ascii")
                room = relay.rooms.get(code.encode())
                if room is None or room.humans != args.peers or room.players != 8:
                    raise RuntimeError("Incorrect relay room")
                for _ in range(1, args.peers):
                    await launch(code)
                while True:
                    for i, child in enumerate(clients):
                        if child.returncode not in (None, 0):
                            raise RuntimeError(f"Peer {i} exited with code {child.returncode}")
                    if all(child.returncode == 0 for child in clients):
                        break
                    await asyncio.sleep(.05)
                if not room.locked:
                    raise RuntimeError("Room was never sealed for battle")
                receipts(folder, args.peers)
        finally:
            for child in clients:
                if child.returncode is None:
                    try:
                        child.kill()
                    except ProcessLookupError:
                        pass
            await asyncio.gather(*(child.wait() for child in clients))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--peers", type=int, choices=(4, 8), default=8)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--delay-ms", type=int, default=0,
                        help="Delay each outbound delivery on this loopback service by 0 to 200 ms.")
    options = parser.parse_args()
    if not 0 <= options.delay_ms <= 200:
        parser.error("Expected a delay between 0 and 200 ms")
    if options.delay_ms:
        simulate_delay(options.delay_ms)
    options.output.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix="relay-", dir=options.output.resolve()))
    print(f"Logs in {run}", flush=True)
    try:
        asyncio.run(exercise(options, run))
    except Exception:
        for record in sorted(run.glob("peer-*.log")):
            print(record.name, record.read_text(encoding="utf-8", errors="replace")[-2000:])
        raise
