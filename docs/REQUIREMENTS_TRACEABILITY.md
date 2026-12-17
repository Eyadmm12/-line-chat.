# Requirements Traceability Matrix
Sources: course catalog (B = brief #86, L = level, G = GUI, I = implementation, R = report,
T = team rules) and your project prompt (P). Test names are in [TEST_REPORT.md](TEST_REPORT.md).

| ID | Requirement | Implemented in | Status | Test / evidence |
|---|---|---|---|---|
| B1 | TCP server broadcasts lines | server.c, commands.c | Done | join_and_broadcast, many_clients |
| B2 | Uses select or poll | server.c, net.c | Done | many_clients |
| B3 | Handles disconnects | server.c | Done | disconnects |
| B4 | Never blocks on slow clients | server.c, ring_buffer.c | Done | slow_client_is_dropped |
| L1 | Error handling, clean compile, safe memory | all, CMakeLists.txt | Done | -Werror; ASan/UBSan run |
| G1 | GUI shows operations and status | gui_main.c | Done | screenshots |
| G2 | Controls with feedback | gui_main.c | Done | screenshots |
| G3 | Validates input, handles unavailable server | gui_main.c | Done; error paths reviewed, not GUI-automated | manual code review |
| G4 | Uses the real implementation | gui_main.c | Done | GUI with console client |
| G5 | GUI documented with launch steps | README, report | Done | README |
| I1 | Organized source and build files | repository | Done | build |
| I2 | README with usage and tests | README.md | Done | - |
| I3 | No secrets or machine paths | repository | Done | review |
| I4 | Clear error messages | server, clients | Done | invalid_input, errors_and_shutdown |
| I5 | Reproducible tests | tests/ | Done | ctest |
| I6 | Comments on non-obvious code | include/, src/ | Done | review |
| I7 | Limitations stated | README.md | Done | - |
| I8 | Builds and launches in a clean environment | CMakeLists.txt | **Partly: cross-built and run under Wine; check on real Windows** | - |
| R1 | Title page, members, responsibilities | PROJECT_REPORT.md | **Team must fill in** | - |
| R2 | Overview, requirements, use cases, design, implementation, GUI, testing, build, conclusion, references | PROJECT_REPORT.md | Done | - |
| T1 | Team of 8-10 | - | **Team action** | - |
| T2 | Meet the deadline | - | **Team action** | - |
| T3 | Test normal, edge and error cases | tests/ | Done | TEST_REPORT.md |
| P1 | C11, CMake, MinGW GCC, ws2_32 | CMakeLists.txt | Done | build |
| P2 | Three extra algorithms with analysis | ALGORITHMS.md | Done | unit tests |
| P3 | User identification | commands.c | Done | identity_rules |
| P4 | Line framing, partial send/receive | line_buffer.c, net.c, server.c | Done | framing_*, partial_and_batched_lines |
| P5 | Meaningful Git history | .git | Done | git log |
| P6 | Published to GitHub | - | **Not done: needs your account** | - |
| P7 | One-page summary | PROJECT_SUMMARY.md | Done | exported to PDF: 1 page |
| P8 | Beginner VS Code guide | SETUP_WINDOWS.md | Done; not tried on a new PC | - |
| P9 | Linux-ready networking | net.c | Done | native build and tests |
