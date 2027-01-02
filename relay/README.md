# Titan Command room relay

Every Internet player makes an outbound WebSocket connection to the same service. Only the server operator needs a public address. Players need no VPN, router changes or inbound game ports. The service forwards game messages between members of the same room. The original host runs the simulation and the game elects a successor after a host failure. The relay has no access to the game installation or player profiles.

## Run locally

### Windows launcher

Extract the entire Windows relay ZIP and double-click `Start-Relay.cmd`. Keep the console open while playing. Press Ctrl+C to stop the server. It listens only on `ws://127.0.0.1:38619/tc` and makes no firewall changes. On this computer the game uses that address when both relay configuration files are absent. Players on other computers need a shared Internet service.

The ZIP includes the pinned websockets 15.0.1 wheel for CPython 3.12 x64 and its BSD license. Python itself is separate. The launcher checks the wheel's SHA-256 digest and reads its Python modules directly without installing anything. It also works in a source checkout with the same wheel under `wheels/`. Run `.\Start-Relay.cmd --check` to test the service on temporary loopback ports and exit.

To choose a Python executable, set `TC_RELAY_PYTHON` to its full path. The default search checks a local `.venv`, a per-user Python 3.12 installation, an existing Codex development runtime, the Windows Python launcher and finally the system PATH. If no suitable runtime exists, install 64-bit CPython 3.12 or follow the virtual environment steps below. The launcher never installs Python or downloads dependencies.

To build a local ZIP from an existing copy of the exact wheel, use a new output filename and run

```powershell
py -3.12 -B package_windows.py wheels/websockets-15.0.1-cp312-cp312-win_amd64.whl TitanCommand-Relay-Win64.zip
```

### Virtual environment

Use Python 3.11 or newer. From this directory on Windows

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -B test_relay.py -v
.\.venv\Scripts\python.exe -B relay.py --port 38619
```

On Linux or macOS

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/python -B test_relay.py -v
.venv/bin/python -B relay.py --port 38619
```

To override the default endpoint, set `relay.txt` alongside `blueprints.txt` in the local profile, or use `assets/relay.txt` next to the executable for a shared installation. The profile takes precedence. Enter one URL on the first line. The client accepts plain WebSocket only at `127.0.0.1` with an explicit port. Use `wss://` for all Internet endpoints.

## Host an Internet service

Use a publicly reachable Linux machine with Docker Compose, a DNS record pointing at it, and TCP ports 80 and 443 open. Allow IPv6 only when the server is reachable there as well. Choose a hostname dedicated to this service. Replace the sample domain below with a domain you control.

```sh
cd relay
printf '%s\n' 'RELAY_HOST=play.example.org' > .env
docker compose config
docker compose up -d --build
docker compose ps
docker compose logs --tail 50 proxy
```

The Compose stack runs one relay and a Caddy reverse proxy. Caddy terminates TLS and forwards `/tc` to the internal WebSocket listener. Certificate data persists in named volumes. The relay listens on port 8765 inside the Compose network. Keep it private. The container health check reads the internal `/healthz` endpoint. If an existing proxy already serves the hostname, forward only the exact path `/tc` with WebSocket upgrades enabled and an idle timeout longer than 60 seconds.

Use `wss://play.example.org/tc` in the players' `relay.txt`. A code is scoped to one deployment. Invite players using the same game protocol and the same relay URL. Before distributing an endpoint, test a private match from two different networks. Check public discovery, joining by code, chat, shared pause, recovery and migration with three or more human players. Shut down the service with `docker compose down` when no matches are active.

## Automated checks

`test_relay.py` opens real loopback sockets on ephemeral ports. The repository also includes C++ lobby and migration checks. Set up the Python environment above, then run these commands from the repository root on Windows

```powershell
$python = (Resolve-Path .\relay\.venv\Scripts\python.exe).Path
cmake -S . -B build/relay-tests -DBUILD_TESTING=ON -DTC_RELAY_TESTS=ON "-DPython3_EXECUTABLE=$python"
cmake --build build/relay-tests --config Release --target room_process relay_tests
ctest --test-dir build/relay-tests -C Release -R "^relay_" --output-on-failure
```

The four checks cover the relay protocol, a game lobby and two multi-process matches. The room runner starts an isolated relay, then launches eight C++ clients or four clients and four AI commanders. Every human issues orders. The host drops the connection at tick 181. The remaining clients check takeover of its army by AI, commands after migration, and a shared scripted headquarters victory. Each run gets a new directory with per-process logs.

## Wire protocol and lifetime

The service accepts binary WebSocket messages at `/tc`. The current game protocol is 29. Control messages contain ASCII without a trailing newline. Browser-origin traffic is rejected. This relay has no generic TCP proxy, URL fetch or file transfer API.

| Request | Result |
| --- | --- |
| `LIST 29` | `LIST` followed by at most 64 newline-prefixed rows of code, map index, player count, human capacity and joined humans. Only available public rooms appear. |
| `HOST 29 PUBLIC MAP PLAYERS HUMANS` | Create a room. Public is 0 or 1. Indices 0–18 are stock maps and index 19 denotes a custom layout. A host reserves 2–8 human slots up to the number of commanders. |
| `JOIN 29 CODE` | Join a public or private waiting room by its ten-character code. |
| `RESUME 29 CODE TOKEN` | Restore a disconnected member’s identity within 60 seconds after a sealed room loses that socket. `ERR FULL` means the previous connection still occupies this slot. |
| `LOCK` | The host closes membership when the match starts. No further joins or listings are allowed. |
| `PING N` | The server returns `PONG N`. |

A successful host, join or resume request returns `OK CODE ID TOKEN`. The host has ID 1. Other relay IDs are scoped to this room and can differ from game seat numbers. An error is `ERR REASON`. The server generates random codes and separate 128-bit resume tokens. Keep invitations and credentials private.

For data messages the first byte is the ASCII tag and the second is a numeric peer ID from 1 to 8. The caller sends `O` to open a link. The server sends `A` to the caller and `I` to the destination. An unavailable peer returns `C`. Send `D` with a payload of 1–1,126,400 bytes over an open link. The server replaces the destination ID with the authenticated sender's ID. Either end can send `C` to close the link. A socket disconnect closes all its links.

Waiting rooms disappear after 30 minutes or when their host disconnects. A guest has 15 seconds to establish a lobby link to the host. A departing guest frees a seat before launch. In a sealed game the room survives host departure. A reconnect reserves only the disconnected player's slot. The game has its own recovery deadlines which can expire sooner.

## Operations and limits

Room state is held in one process. A server restart loses active rooms. Do not spread connections across independent replicas. Use a single shared instance per advertised endpoint. Connections use TLS between clients and the proxy. The service can see game data in transit. Public rooms can be joined by strangers. Use a private room for an invited group.

Defaults are 128 rooms and 256 clients per instance, adjustable with `--rooms` and `--clients`. Outbound queues are bounded per peer and across the process. Slow peers are dropped. Compression is disabled. Control requests and forwarded traffic have rate limits. Unregistered clients expire after two idle minutes. At a public endpoint, monitor bandwidth, memory, active sockets and failed handshakes. Apply edge traffic limits appropriate to the host. A deployment owner should establish an abuse-reporting process before public testing.
