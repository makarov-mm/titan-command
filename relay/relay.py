"""Room-scoped Titan Command relay. All mutations run on one asyncio event loop."""

import argparse
import asyncio
import contextlib
import logging
import re
import secrets
import signal
import time
from dataclasses import dataclass, field
from http import HTTPStatus

from websockets.asyncio.server import ServerConnection, serve
from websockets.exceptions import ConnectionClosed

VERSION = b"27"
ALPHABET = b"ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
MAX_WIRE = 1100 * 1024 + 2
MAX_QUEUED = 4 * 1024 * 1024
MAX_TOTAL_QUEUED = 64 * 1024 * 1024
RESUME_SECONDS = 60
LOBBY_SECONDS = 30 * 60
JOIN_SECONDS = 15


class Budget:
    """Token bucket with two seconds of burst capacity."""
    def __init__(self, rate):
        self.rate = rate
        self.credit = 2 * rate
        self.last = time.monotonic()

    def allow(self, amount=1):
        now = time.monotonic()
        self.credit = min(2 * self.rate, self.credit + (now - self.last) * self.rate)
        self.last = now
        if amount > self.credit:
            return False
        self.credit -= amount
        return True


@dataclass
class Room:
    code: bytes
    public: bool
    arena: int
    players: int
    humans: int
    locked: bool = False
    created: float = field(default_factory=time.monotonic)
    members: dict = field(default_factory=dict)
    # A disconnected member retains its ID only after the join window closes.
    reservations: dict = field(default_factory=dict)


class Peer:
    def __init__(self, relay, ws):
        self.relay = relay
        self.ws = ws
        self.room = None
        self.id = 0
        self.token = b""
        self.links = set()
        self.outbox = asyncio.Queue(maxsize=2048)
        self.queued = 0
        self.closing = False
        self.frames = Budget(1024)
        self.traffic = Budget(5 * 1024 * 1024)
        self.requests = Budget(4)

    def stop(self, code=1001):
        if not self.closing:
            self.closing = True
            self.close_task = asyncio.create_task(self.ws.close(code))

    def send(self, payload):
        if self.closing:
            return
        size = len(payload)
        if (self.outbox.full() or self.queued + size > MAX_QUEUED or
                self.relay.queued + size > MAX_TOTAL_QUEUED):
            self.stop(1013)
            return
        self.queued += size
        self.relay.queued += size
        self.outbox.put_nowait(payload)

    async def writer(self):
        try:
            while True:
                data = await self.outbox.get()
                async with asyncio.timeout(10):
                    await self.ws.send(data)
                self.queued -= len(data)
                self.relay.queued -= len(data)
        except (ConnectionClosed, TimeoutError):
            self.stop(1013)

    def enter(self, room, ident, token=None):
        self.room, self.id = room, ident
        self.entered = time.monotonic()
        self.token = token or secrets.token_hex(16).encode()
        room.members[ident] = self
        self.send(b"OK %s %d %s" % (room.code, ident, self.token))

    def detach(self):
        room = self.room
        if room is None:
            return
        for other in self.links:
            other.links.discard(self)
            other.send(bytes((ord("C"), self.id)))
        self.links.clear()
        del room.members[self.id]
        self.room = None
        if room.locked:
            room.reservations[self.token] = self.id, time.monotonic() + RESUME_SECONDS
        elif self.id == 1:
            self.relay.disband(room)

    def edge(self, data):
        ident = data[1]
        other = self.room.members.get(ident)
        if other is self:
            other = None
        if data[0] == ord("O"):
            if not other or other.closing:
                self.send(bytes((ord("C"), ident)))
                return
            if other not in self.links:
                self.links.add(other)
                other.links.add(self)
                other.send(bytes((ord("I"), self.id)))
            self.send(bytes((ord("A"), ident)))
        elif other in self.links:
            if data[0] == ord("C"):
                self.links.remove(other)
                other.links.remove(self)
                other.send(bytes((ord("C"), self.id)))
            else:
                other.send(bytes((ord("D"), self.id)) + data[2:])
        # Frames can cross a link close. Such traffic never creates a new link.

    def handle(self, data):
        if self.closing:
            return
        if not isinstance(data, bytes):
            self.stop(1003)
            return
        if not self.frames.allow() or not self.traffic.allow(len(data)):
            self.stop(1008)
            return
        room = self.room
        if room:
            if ((len(data) == 2 and data[:1] in (b"O", b"C")) or
                    (3 <= len(data) <= MAX_WIRE and data[:1] == b"D")) and 1 <= data[1] <= 8:
                self.edge(data)
            elif data == b"LOCK" and self.id == 1:
                room.locked = True
            elif len(data) <= 25 and re.fullmatch(rb"PING [0-9]{1,20}", data):
                self.send(b"PONG " + data[5:])
            else:
                self.send(b"ERR INVALID")
            return

        if not self.requests.allow():
            self.send(b"ERR RATE")
            return
        if not 6 <= len(data) <= 100 or not data.isascii():
            self.send(b"ERR INVALID")
            return
        args = data.split(b" ")
        if len(args) < 2:
            self.send(b"ERR INVALID")
        elif args[1] != VERSION:
            self.send(b"ERR VERSION")
        elif args[0] == b"LIST" and len(args) == 2:
            self.send(self.relay.listing())
        elif args[0] == b"HOST" and len(args) == 6:
            if not all(1 <= len(s) <= 2 and s.isdigit() for s in args[2:]):
                self.send(b"ERR INVALID")
                return
            public, arena, players, humans = map(int, args[2:])
            if public > 1 or arena > 19 or not 2 <= humans <= players <= 8:
                self.send(b"ERR INVALID")
            elif len(self.relay.rooms) >= self.relay.max_rooms:
                self.send(b"ERR FULL")
            else:
                self.enter(self.relay.create(bool(public), arena, players, humans), 1)
        elif (args[0] == b"JOIN" and len(args) == 3) or (args[0] == b"RESUME" and len(args) == 4):
            room = self.relay.rooms.get(args[2])
            if not room:
                self.send(b"ERR NOT_FOUND")
            elif args[0] == b"RESUME":
                previous = room.reservations.pop(args[3], None)
                if previous and previous[1] > time.monotonic():
                    self.enter(room, previous[0], args[3])
                elif room.locked and any(p.token == args[3] for p in room.members.values()):
                    # A reconnect can race the old connection's close callback.
                    # Let the game retry without assigning the same seat twice.
                    self.send(b"ERR FULL")
                else:
                    self.send(b"ERR INVALID")
            elif room.locked:
                self.send(b"ERR LOCKED")
            elif len(room.members) >= room.humans:
                self.send(b"ERR FULL")
            else:
                ident = next(i for i in range(2, room.humans + 1) if i not in room.members)
                self.enter(room, ident)
        else:
            self.send(b"ERR INVALID")


class Relay:
    def __init__(self, max_rooms=128, max_clients=256):
        self.max_rooms = max_rooms
        self.max_clients = max_clients
        self.clients = set()
        self.rooms = {}
        self.queued = 0
        self.connections = Budget(64)

    def create(self, public, arena, players, humans):
        while True:
            code = bytes(secrets.choice(ALPHABET) for _ in range(10))
            if code not in self.rooms:
                room = Room(code, public, arena, players, humans)
                self.rooms[code] = room
                return room

    def listing(self):
        rows = [b"LIST"]
        for room in self.rooms.values():
            if room.public and not room.locked and len(room.members) < room.humans:
                rows.append(b"%s %d %d %d %d" % (room.code, room.arena, room.players,
                                                 room.humans, len(room.members)))
                if len(rows) == 65:
                    break
        return b"\n".join(rows)

    def disband(self, room):
        self.rooms.pop(room.code, None)
        for peer in room.members.values():
            peer.stop()

    def expire(self):
        now = time.monotonic()
        for room in list(self.rooms.values()):
            if room.locked:
                for token, (_, until) in list(room.reservations.items()):
                    if until <= now:
                        del room.reservations[token]
                if not room.members and not room.reservations:
                    self.disband(room)
            elif now - room.created >= LOBBY_SECONDS:
                self.disband(room)
            else:
                # A partially joined client cannot reserve a full lobby indefinitely.
                host = room.members[1]
                for peer in room.members.values():
                    if peer is not host and host not in peer.links and now - peer.entered >= JOIN_SECONDS:
                        peer.stop()

    async def sweep(self):
        while True:
            await asyncio.sleep(1)
            self.expire()

    def handshake(self, ws: ServerConnection, request):
        if request.path == "/healthz":
            return ws.respond(HTTPStatus.OK, "ready\n")
        if "Origin" in request.headers:
            return ws.respond(HTTPStatus.FORBIDDEN, "Desktop clients only\n")
        if request.path != "/tc":
            return ws.respond(HTTPStatus.NOT_FOUND, "Unknown path\n")
        if len(self.clients) >= self.max_clients or not self.connections.allow():
            return ws.respond(HTTPStatus.SERVICE_UNAVAILABLE, "Busy\n")

    async def connection(self, ws):
        if len(self.clients) >= self.max_clients:
            await ws.close(1013)
            return
        peer = Peer(self, ws)
        self.clients.add(peer)
        output = asyncio.create_task(peer.writer())
        try:
            while not peer.closing:
                command = await asyncio.wait_for(ws.recv(), timeout=None if peer.room else 120)
                peer.handle(command)
        except (ConnectionClosed, TimeoutError):
            pass
        finally:
            peer.detach()
            output.cancel()
            self.clients.remove(peer)
            self.queued -= peer.queued
            with contextlib.suppress(asyncio.CancelledError):
                await output

    def serve(self, bind, port):
        return serve(self.connection, bind, port, origins=[None], compression=None,
                     process_request=self.handshake, open_timeout=10, close_timeout=3,
                     # Free stale seats before the client exhausts its 20-second resume window.
                     ping_interval=6, ping_timeout=8, max_size=MAX_WIRE, max_queue=2,
                     write_limit=65536)


async def main(args):
    relay = Relay(args.rooms, args.clients)
    stop = asyncio.Event()
    with contextlib.suppress(NotImplementedError):
        asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, stop.set)
    async with relay.serve(args.bind, args.port) as server:
        print(f"Titan Command relay {VERSION.decode()} on {server.sockets[0].getsockname()}", flush=True)
        cleanup = asyncio.create_task(relay.sweep())
        try:
            await stop.wait()
        finally:
            cleanup.cancel()
            with contextlib.suppress(asyncio.CancelledError):
                await cleanup


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--rooms", type=int, default=128)
    parser.add_argument("--clients", type=int, default=256)
    arguments = parser.parse_args()
    if not (0 <= arguments.port <= 65535 and arguments.rooms >= 1 and arguments.clients >= 2):
        parser.error("Expected a valid port, positive room count and at least two clients")
    logging.basicConfig(level=logging.WARNING)
    try:
        asyncio.run(main(arguments))
    except KeyboardInterrupt:
        pass
