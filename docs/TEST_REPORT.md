# Test report

Environment: Windows x64 binaries (MinGW-w64 GCC 13) run under Wine 9 on Ubuntu 24.04, 2026-12-17

**22 of 22 tests passed.**

PASS means every check inside the test held, so the actual behaviour matched the expected result. FAIL means at least one check did not; the file and line are printed.

| Test | What is tested | Why | Expected | Actual | Result |
|---|---|---|---|---|---|
| protocol_nick_rules | Nickname validation at length and character limits | Names are user identity and are echoed to others | Only 1-16 safe characters accepted | As expected | PASS |
| protocol_text_and_numbers | Control characters and numeric arguments | Stops terminal-escape injection and bad ports | Bad input rejected | As expected | PASS |
| framing_split_and_joined | Lines split over reads and several lines in one read | TCP is a byte stream | Exact lines recovered | As expected | PASS |
| framing_length_boundaries | Lines of max and max+1 bytes, CR before LF | Off-by-one protection | Max accepted, max+1 rejected | As expected | PASS |
| framing_overlong_without_newline | Endless line with no newline | Memory must stay bounded | Reported once, then recovers | As expected | PASS |
| ring_wraps_and_rejects_overflow | Circular buffer wrap-around and overflow | Core of the slow-client limit | Order kept; overflow stores nothing | As expected | PASS |
| history_keeps_newest | History ring overwrite | Replay must be bounded | Only the newest 20 kept, oldest first | As expected | PASS |
| hash_add_find_case | Hash table add, find, remove | Nicknames must be unique | Case-insensitive lookup; duplicates refused | As expected | PASS |
| hash_delete_keeps_chains | Backward-shift deletion with many collisions | A broken probe chain would lose users | Every remaining name still found | As expected | PASS |
| round_robin_budget_and_rotation | Round-robin budget and rotating start | No client may starve others | At most 2 steps each; start rotates | As expected | PASS |
| join_and_broadcast | Join, then broadcast to all named clients | Primary requirement | All named clients get the line; unnamed do not | As expected | PASS |
| identity_rules | Nickname required, unique, renamable; /who | User identification | Invalid or duplicate names refused | As expected | PASS |
| partial_and_batched_lines | Byte-by-byte and batched sends | recv() does not preserve lines | Each line delivered once, intact | As expected | PASS |
| invalid_input | Over-long, control, NUL and unknown-command input | Robustness and safety | Error reply; connection keeps working | As expected | PASS |
| disconnects | /quit and abrupt close | Resources and names must be released | Others told; name reusable | As expected | PASS |
| half_close_delivers_queued_lines | 12 lines followed by immediate end of stream | Queued work must not be lost | All 12 delivered, then 'left' | As expected | PASS |
| history_on_join | Replay after 25 messages | Bounded history | Newest 20 replayed in order | As expected | PASS |
| many_clients | 30 simultaneous clients | Concurrency through poll | All 30 receive the message | As expected | PASS |
| server_full | One client over the limit | Capacity must be enforced | Notice sent, then closed | As expected | PASS |
| fairness_under_flood | 100-line flood beside one quiet client | Round-robin fairness | Quiet line is not stuck behind the flood | As expected | PASS |
| slow_client_is_dropped | A client that stops reading | Server must never block on a slow client | Slow one dropped; others unaffected | As expected | PASS |
| errors_and_shutdown | Port in use, bad config, shutdown, refused connect | Error handling and cleanup | Failures reported; clients notified | As expected | PASS |

## Manual end-to-end checks (Windows executables under Wine)

| Check | Expected | Actual | Result |
|---|---|---|---|
| Server with two console clients | Messages, /who, /stats, leave notice | All seen | PASS |
| Client with no server | Clear error | "cannot connect" message | PASS |
| Server with --port abc | Usage message | Usage printed | PASS |
| GUI: start server, connect, chat with console client | Both see both messages | Seen on both | PASS |
| GUI: server stats, then stop server | Stats shown; disconnect reported | As expected | PASS |

The GUI's invalid-input messages have no automated test; try them before the demo.
