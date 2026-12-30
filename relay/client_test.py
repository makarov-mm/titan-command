"""Run the C++ lobby with a fresh local WebSocket service."""
import asyncio
import subprocess
import sys
from relay import Relay


async def run(game):
    relay = Relay()
    async with relay.serve("127.0.0.1", 0) as server:
        port = server.sockets[0].getsockname()[1]
        child = await asyncio.create_subprocess_exec(
            game, f"ws://127.0.0.1:{port}/tc", stdout=asyncio.subprocess.PIPE,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        try:
            async with asyncio.timeout(125):
                async for line in child.stdout:
                    print(line.decode(errors="replace").strip(), flush=True)
                    if line.strip() == b"DROP GUEST":
                        room, = relay.rooms.values()
                        assert room.locked
                        room.members[2].ws.transport.abort()
                return await child.wait()
        finally:
            if child.returncode is None:
                child.kill()
                await child.wait()


if __name__ == "__main__":
    sys.exit(asyncio.run(run(sys.argv[1])))
