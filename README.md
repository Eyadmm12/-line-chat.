# Line Chat Server (Systems Programming Project #86)

A TCP chat room written in C11. One server thread uses `poll` (`WSAPoll` on Windows) to broadcast
lines to all named clients without ever blocking on a slow one. Includes a console client and a
Win32 GUI.

## Prerequisites
Windows 10/11, MinGW-w64 GCC, CMake 3.16+, Ninja, Git. See [docs/SETUP_WINDOWS.md](docs/SETUP_WINDOWS.md).
No third-party libraries; the only networking link dependency is `ws2_32`.

## Build and test
```powershell
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```
If a newer compiler reports a new warning that stops the build, add `-DLC_WERROR=OFF` to the first
command (and please note the warning).

## Run
```powershell
.\build\bin\chat_server.exe --port 5555              # terminal 1
.\build\bin\chat_client.exe --port 5555 --nick alice # terminal 2
.\build\bin\chat_client.exe --port 5555 --nick bob   # terminal 3
.\build\bin\chat_gui.exe                             # GUI
```
Server options: `--host` (default `127.0.0.1`; use `0.0.0.0` to accept other computers on a trusted
network), `--port` (5555), `--max-clients` (64, up to 256).
Client options: `--host`, `--port`, `--nick`.

## Protocol
UTF-8 text, one command or message per line (`\n` or `\r\n`), at most 512 bytes.

| Client sends | Effect |
|---|---|
| `/nick NAME` | Choose or change name (1-16 of `A-Z a-z 0-9 _ -`, unique ignoring case) |
| `/who` | List users |
| `/stats` | Connected, messages, slow clients dropped |
| `/help` | List commands |
| `/quit` | Leave |
| any other text | Broadcast as `<name> text` to every named user, including you |

Server notices begin with `*`, errors with `!`. A new user receives the last 20 messages.

## Limitations
- No encryption, passwords or authentication. Use only on trusted networks.
- IPv4 only; one chat room; history is lost when the server stops.
- The console client's non-ASCII keyboard input depends on the Windows code page (use the GUI).
- An unfinished line (no newline) is discarded on disconnect.
- A client that half-closes gets one flush attempt; data still queued after it is discarded.
- A slow client is disconnected once 128 KiB is queued for it.
- If the GUI is force-killed, a server it started keeps running.
- Verified with MinGW GCC 13 under Wine on Linux, **not yet on a physical Windows PC**.

## Documentation
[Report](docs/PROJECT_REPORT.md) · [Architecture](docs/ARCHITECTURE.md) · [Algorithms](docs/ALGORITHMS.md) ·
[Traceability](docs/REQUIREMENTS_TRACEABILITY.md) · [Test report](docs/TEST_REPORT.md) ·
[Summary](PROJECT_SUMMARY.md)

## Publish to GitHub
1. Create an **empty** repository on github.com (no README, no .gitignore).
2. In this folder run:
```powershell
git remote add origin https://github.com/YOUR-USERNAME/line-chat.git
git push -u origin main
```
Git opens a browser window for sign-in. To put your own name on future commits:
`git config user.name "Your Name"` and `git config user.email "you@example.com"`.
