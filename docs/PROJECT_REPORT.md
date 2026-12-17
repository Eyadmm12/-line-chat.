---
title: "Line Chat Server"
subtitle: "Systems Programming Project #86: Project Report"
---

# Team information
Course: [course name and code] · Instructor: [name] · Submission date: [date]

| # | Name | ID | Proposed responsibility |
|---|---|---|---|
| 1 | [Name] | [ID] | Team lead, integration |
| 2 | [Name] | [ID] | Networking layer |
| 3 | [Name] | [ID] | Server event loop |
| 4 | [Name] | [ID] | Commands and protocol |
| 5 | [Name] | [ID] | Data structures and algorithms |
| 6 | [Name] | [ID] | Console client |
| 7 | [Name] | [ID] | GUI |
| 8 | [Name] | [ID] | Unit tests |
| 9 | [Name] | [ID] | Integration and Windows testing |
| 10 | [Name] | [ID] | Report and presentation |

# Overview
**Problem:** several users need to exchange text live over a network, where data arrives in
arbitrary pieces and some receivers are slow. **Scope:** one chat room over TCP with a server, a
console client and a GUI. **Users:** people on the same computer or a trusted network.

# Requirements and use cases
**Functional:** broadcast lines; unique nicknames; list users; join/leave notices; recent history;
statistics; commands for help and quit.
**Quality:** never block on a slow client; bounded memory; reject invalid input; clean compilation.
**Constraints:** C11, MinGW-w64, Winsock2, CMake. **Assumption:** a trusted network.
**Out of scope:** encryption, accounts, private messages, multiple rooms, saved history.

**Scenarios:** (1) Alice starts the server, Alice and Bob connect and chat. (2) Carol joins later and
sees the last 20 messages. (3) Bob picks a taken name and is asked for another. (4) A frozen client
stops reading; the server drops it and others continue.

# Design and architecture
```
 GUI / console client --TCP--> server.c (poll loop)
                                 |-> line_buffer -> scheduler -> commands.c
                                 |-> nick_table, history
                                 `-> ring_buffer (per client) --TCP--> clients
```
The server is one thread. Each iteration polls, reads, processes lines fairly, flushes output and
closes finished connections. A single thread avoids locks and races; the trade-off is that it uses
one CPU core. `net.c` isolates operating-system differences.

**Data structures:** per-client line buffer (2 KiB) and circular output queue (128 KiB), a
linear-probing nickname hash table, and a 20-entry history ring. Round-robin processing limits each
client to 4 lines per turn. The algorithms document gives complexity.

# Implementation
C11 with the standard library, Winsock2 (`ws2_32`) or BSD sockets, and Win32 (`user32`, `gdi32`).
The protocol is newline-terminated UTF-8, maximum 512 bytes; no file formats are used.

- TCP gives bytes, not messages: `line_buffer` keeps partial lines and splits combined ones.
- `send` may be partial: only the accepted bytes are removed from the queue.
- A full input buffer stops reading that client, so TCP slows the sender down.
- A full output queue disconnects that client instead of stalling everyone.
- Control characters are rejected to prevent terminal escape injection.

**Trade-offs:** dropping slow clients loses their messages; fixed limits simplify memory safety but
cap size. Limitations are listed in the README.

# GUI design and operation
Top row: server address, port, name, **Connect/Disconnect**, **Change name** and
**Start/Stop local server**. Middle: chat log and online users with **Refresh list** and
**Server stats**. Bottom: message box, **Send** (or Enter) and a status line. The port and name are
validated; errors appear in the status line. The GUI uses the same TCP protocol as the console
client and checks the socket every 50 ms. Connecting may pause the window for up to 3 seconds.

![Chat between the GUI (alice) and console client (bob), with server statistics](docs/screenshots/gui-chat.png)

![After stopping the local server](docs/screenshots/gui-disconnected.png)

# Testing and results
Environment: Ubuntu 24.04, MinGW-w64 GCC 13 cross-compiler, Wine 9; also native GCC 13 with
AddressSanitizer and UndefinedBehaviorSanitizer. All 22 automated tests passed in both. The console
programs and GUI were also exercised end to end under Wine. Testing on a physical Windows PC is
still outstanding. Details and expected/actual results are in `docs/TEST_REPORT.md`.

**Defects found and resolved:** a signed/unsigned conversion broke the Linux build; the console of
a GUI-started server covered the GUI (it now starts minimized).

# Build and run
```
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
build\bin\chat_server.exe
build\bin\chat_gui.exe
```
Full beginner instructions: `docs/SETUP_WINDOWS.md`.

# Conclusion and future work
The server meets brief #86: broadcasting, `poll`, disconnect handling and protection from slow
clients. The main lesson is that framing and back-pressure, not sending, are the hard parts of TCP
chat. Future work: TLS and authentication, rooms, IPv6, saved history and a non-blocking GUI connect.

# References
- Microsoft, Windows Sockets 2 documentation (WSAStartup, WSAPoll).
- The Open Group, POSIX specification of `poll`, `send` and `recv`.
- G. Fowler, L. C. Noll and K.-P. Vo, the FNV hash function.
- Systems Programming Project Catalog, brief 86.

The code was produced with the help of an AI assistant (Claude); check your course's rules on
disclosing this.
