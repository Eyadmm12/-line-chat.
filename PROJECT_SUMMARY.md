# Line Chat Server: Project Summary (#86)

**Overview.** A TCP chat room in C: one server, a console client and a Windows GUI.

**Objectives.** Broadcast lines to many clients, handle TCP framing and disconnects correctly, and
never let a slow client block others.

**Technologies.** C11, Winsock2, Win32, CMake, GCC (MinGW-w64), CTest, Git.

**Features.** Unique nicknames, broadcast, join/leave notices, user list, last-20 history,
statistics, input validation, local server control from the GUI.

**Architecture.** A single-threaded `WSAPoll`/`poll` event loop with separate networking, framing,
command-handling and data-structure modules.

**Additional algorithms.** Circular buffers (bounded output queues and history), linear-probing hash
table (nicknames), round-robin scheduling (fairness).

**Testing and results.** 10 unit and 12 integration tests passed on the Windows build under Wine and
natively with AddressSanitizer/UBSan. Not yet tested on a physical Windows PC.

**GitHub repository.** [URL after publishing]

**Team members (8-10).**

1. [Name, ID]  2. [Name, ID]  3. [Name, ID]  4. [Name, ID]  5. [Name, ID]
6. [Name, ID]  7. [Name, ID]  8. [Name, ID]  9. [Name, ID]  10. [Name, ID]
