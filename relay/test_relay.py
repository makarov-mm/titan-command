"""Protocol tests over live loopback WebSockets with ephemeral ports."""

import asyncio
import unittest
from unittest.mock import patch

from websockets.asyncio.client import connect
from websockets.exceptions import ConnectionClosed, InvalidStatus

from relay import MAX_WIRE, Relay


class RoomTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.relay = Relay()
        self.server = await self.relay.serve("127.0.0.1", 0)
        self.url = f"ws://127.0.0.1:{self.server.sockets[0].getsockname()[1]}"
        self.clients = []

    async def asyncTearDown(self):
        for client in self.clients:
            # A rejected oversized frame may have already closed the transport.
            # Don't abort it again after asyncio has released its event loop.
            if client.close_code is None:
                await client.close()
        self.server.close()
        await self.server.wait_closed()
        self.assertEqual(self.relay.queued, 0)
        self.assertFalse(self.relay.clients)

    async def client(self):
        ws = await connect(self.url + "/tc", proxy=None, max_size=MAX_WIRE)
        self.clients.append(ws)
        return ws

    async def read(self, ws):
        return await asyncio.wait_for(ws.recv(), 3)

    async def ask(self, ws, command):
        await ws.send(command)
        return await self.read(ws)

    async def member(self, ws, command, expected_id):
        response = await self.ask(ws, command)
        self.assertRegex(response, rb"^OK [A-Z2-9]{10} [1-8] [0-9a-f]{32}$")
        _, code, ident, token = response.split()
        self.assertEqual(int(ident), expected_id)
        return code, token

    async def open(self, sender, target, source_id=2, target_id=1):
        await sender.send(b"O" + bytes([target_id]))
        self.assertEqual(await self.read(sender), b"A" + bytes([target_id]))
        self.assertEqual(await self.read(target), b"I" + bytes([source_id]))

    async def test_host_before_lock_vacancy_and_browser(self):
        viewer, host, guest, another = [await self.client() for _ in range(4)]
        self.assertEqual(await self.ask(host, b"LIST 27"), b"LIST")
        code, _ = await self.member(host, b"HOST 27 1 19 6 2", 1)
        listing = b"LIST\n" + code + b" 19 6 2 1"
        self.assertEqual(await self.ask(guest, b"LIST 27"), listing)
        await self.member(guest, b"JOIN 27 " + code, 2)
        self.assertEqual(await self.ask(viewer, b"LIST 27"), b"LIST")
        self.assertEqual(await self.ask(another, b"JOIN 27 " + code), b"ERR FULL")
        await self.open(guest, host)
        await guest.close()
        self.assertEqual(await self.read(host), b"C\x02")
        self.assertEqual(await self.ask(viewer, b"LIST 27"), listing)
        await self.member(another, b"JOIN 27 " + code, 2)
        await host.close()
        with self.assertRaises(ConnectionClosed):
            await self.read(another)
        self.assertEqual(await self.ask(viewer, b"JOIN 27 " + code), b"ERR NOT_FOUND")

    async def test_private_isolation_and_message_boundaries(self):
        host, guest, stranger, browser = [await self.client() for _ in range(4)]
        code, _ = await self.member(host, b"HOST 27 0 0 4 4", 1)
        await self.member(guest, b"JOIN 27 " + code, 2)
        await self.member(stranger, b"HOST 27 0 1 2 2", 1)
        self.assertEqual(await self.ask(browser, b"LIST 27"), b"LIST")
        self.assertEqual(await self.ask(stranger, b"O\x02"), b"C\x02")
        await stranger.send(b"D\x02discard")
        await host.send(b"D\x02not open")
        await self.open(guest, host)
        payload = bytes(range(256)) * ((MAX_WIRE - 2) // 256)
        self.assertEqual(len(payload), MAX_WIRE - 2)
        await guest.send(b"D\x01" + payload)
        self.assertEqual(await self.read(host), b"D\x02" + payload)
        await host.send(b"D\x02reply")
        self.assertEqual(await self.read(guest), b"D\x01reply")
        await host.send(b"C\x02")
        self.assertEqual(await self.read(guest), b"C\x01")
        await guest.send(b"D\x01stale")
        self.assertEqual(await self.ask(host, b"PING 123"), b"PONG 123")

    async def test_migration_and_reconnect(self):
        host, a, b, outsider = [await self.client() for _ in range(4)]
        code, token = await self.member(host, b"HOST 27 1 18 8 8", 1)
        for i, peer in enumerate((a, b), 2):
            await self.member(peer, b"JOIN 27 " + code, i)
            await self.open(peer, host, i)
        self.assertEqual(await self.ask(a, b"LOCK"), b"ERR INVALID")
        await host.send(b"LOCK")
        self.assertEqual(await self.ask(host, b"PING 1"), b"PONG 1")
        self.assertEqual(await self.ask(outsider, b"LIST 27"), b"LIST")
        self.assertEqual(await self.ask(outsider, b"JOIN 27 " + code), b"ERR LOCKED")
        await host.close()
        for peer in (a, b):
            self.assertEqual(await self.read(peer), b"C\x01")
        await self.open(b, a, 3, 2)
        await a.send(b"D\x03new host")
        self.assertEqual(await self.read(b), b"D\x02new host")
        resume = b"RESUME 27 " + code + b" "
        self.assertEqual(await self.ask(outsider, resume + b"0" * 32), b"ERR INVALID")
        replacement = await self.client()
        self.assertEqual(await self.member(replacement, resume + token, 1), (code, token))
        self.assertEqual(await self.ask(outsider, resume + token), b"ERR FULL")
        await self.open(replacement, a, 1, 2)
        await replacement.send(b"D\x02recover")
        self.assertEqual(await self.read(a), b"D\x01recover")
        for peer in (a, b, replacement):
            await peer.close()
        for _ in range(100):
            if not self.relay.rooms[code].members:
                break
            await asyncio.sleep(.01)
        self.assertEqual(len(self.relay.rooms[code].reservations), 3)
        # Drive expiration without sleeping for the entire grace period.
        room = self.relay.rooms[code]
        room.reservations = {key: (ident, 0) for key, (ident, _) in room.reservations.items()}
        self.relay.expire()
        self.assertNotIn(code, self.relay.rooms)

    async def test_unlinked_guest_does_not_hold_a_slot(self):
        host, absent, guest = [await self.client() for _ in range(3)]
        code, _ = await self.member(host, b"HOST 27 1 4 4 3", 1)
        await self.member(absent, b"JOIN 27 " + code, 2)
        await self.member(guest, b"JOIN 27 " + code, 3)
        await self.open(guest, host, 3)
        members = self.relay.rooms[code].members
        for member in members.values():
            member.entered -= 16
        self.relay.expire()
        with self.assertRaises(ConnectionClosed):
            await self.read(absent)
        for _ in range(100):
            if 2 not in members:
                break
            await asyncio.sleep(.01)
        self.assertEqual(await self.ask(guest, b"PING 1"), b"PONG 1")
        replacement = await self.client()
        await self.member(replacement, b"JOIN 27 " + code, 2)
        await self.open(replacement, host)
        # Repeated or crossing opens get an ACK and never duplicate an incoming link.
        self.assertEqual(await self.ask(host, b"O\x02"), b"A\x02")
        self.assertEqual(await self.ask(replacement, b"PING 1"), b"PONG 1")

    async def test_eight_participants(self):
        host = await self.client()
        code, _ = await self.member(host, b"HOST 27 0 0 8 8", 1)
        guests = []
        for i in range(2, 9):
            ws = await self.client()
            await self.member(ws, b"JOIN 27 " + code, i)
            await self.open(ws, host, i)
            guests.append(ws)
        for i, ws in enumerate(guests, 2):
            await host.send(b"D" + bytes([i]) + b"game")
            self.assertEqual(await self.read(ws), b"D\x01game")
        self.assertEqual(await self.ask(await self.client(), b"JOIN 27 " + code), b"ERR FULL")

    async def test_directory_lifetime_and_health(self):
        port = self.server.sockets[0].getsockname()[1]
        reader, writer = await asyncio.open_connection("127.0.0.1", port)
        writer.write(b"GET /healthz HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n")
        await writer.drain()
        reply = await asyncio.wait_for(reader.read(), 3)
        writer.close()
        await writer.wait_closed()
        self.assertIn(b"200 OK", reply)
        self.assertTrue(reply.endswith(b"ready\n"))
        for _ in range(65):
            self.relay.create(True, 0, 8, 8)
        self.assertEqual(len(self.relay.listing().splitlines()), 65)
        for room in self.relay.rooms.values():
            room.created -= 1801
        self.relay.expire()
        self.assertEqual(self.relay.listing(), b"LIST")
        self.assertFalse(self.relay.rooms)

    async def test_failed_registration_is_retryable(self):
        host = await self.client()
        self.assertEqual(await self.ask(host, b"JOIN 27 MISSING"), b"ERR NOT_FOUND")
        self.assertEqual(await self.ask(host, b"LIST 27"), b"LIST")
        code, _ = await self.member(host, b"HOST 27 1 4 4 3", 1)
        guest = await self.client()
        await self.member(guest, b"JOIN 27 " + code, 2)
        self.assertEqual(await self.ask(guest, b"O\x02"), b"C\x02")
        await self.open(guest, host)
        await guest.send(b"D\x01" + bytes(MAX_WIRE - 1))
        with self.assertRaises(ConnectionClosed):
            await self.read(guest)
        self.assertEqual(await self.read(host), b"C\x02")

    async def test_protocol_and_limits(self):
        with self.assertRaises(InvalidStatus):
            await connect(self.url + "/other", proxy=None)
        with self.assertRaises(InvalidStatus):
            await connect(self.url + "/tc", origin="https://invalid.example", proxy=None)
        ws = await self.client()
        self.assertEqual(await self.ask(ws, b"HOST 26 1 0 8 8"), b"ERR VERSION")
        for bad in (b"HOST 27 2 0 4 4", b"HOST 27 1 20 8 8", b"HOST 27 0 1 2 9",
                    b"HOST 27 1 0 1 1", b"LIST 27\nextra", b"O\x01"):
            self.assertTrue((await self.ask(ws, bad)).startswith(b"ERR "))
        self.assertFalse(self.relay.rooms)
        await ws.send("LIST 27")
        with self.assertRaises(ConnectionClosed):
            await self.read(ws)
        host = await self.client()
        await self.member(host, b"HOST 27 1 0 2 2", 1)
        self.relay.max_rooms = 1
        self.assertEqual(await self.ask(await self.client(), b"HOST 27 1 0 2 2"), b"ERR FULL")
        with patch("relay.MAX_QUEUED", 5):
            await host.send(b"PING 1234")
            with self.assertRaises(ConnectionClosed):
                await self.read(host)


if __name__ == "__main__":
    unittest.main()
