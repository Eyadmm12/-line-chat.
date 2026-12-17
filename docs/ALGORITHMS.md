# Algorithms
C = clients, L = line length, B = lines per turn (4), H = history size (20).

The project brief already requires `select`/`poll` I/O multiplexing (`server.c`: O(C) time and
space per iteration). The three algorithms below are additional.

## 1. Circular buffer (`ring_buffer.c`, `history.c`)
**Purpose:** queue output for each client and keep recent messages, both with fixed memory.
**How:** a head index and length wrap around a fixed array. A push is all-or-nothing, so a line is
never half queued. History overwrites the oldest entry.
**Why:** consuming after a partial `send` needs no data movement, and the fixed size gives a clear
rule for slow clients.
**Cost:** push O(L), consume O(1), history add O(L), replay O(H·L). Space O(capacity) per client.
**Tests:** `ring_wraps_and_rejects_overflow`, `history_keeps_newest`, `history_on_join`,
`slow_client_is_dropped`.

## 2. Hash table with linear probing (`nick_table.c`)
**Purpose:** find whether a nickname is taken, ignoring case.
**How:** FNV-1a hash of the lower-cased name; collisions probe the next entry. Deletion shifts later
entries back, so no tombstones build up. The table is at least twice the client limit.
**Why:** small, cache friendly, no allocation per name.
**Cost:** add, find, remove average O(1), worst O(C). Space O(C).
**Tests:** `hash_add_find_case`, `hash_delete_keeps_chains`, `identity_rules`.

## 3. Round-robin scheduling (`scheduler.c`)
**Purpose:** stop one flooding client from delaying the others.
**How:** each pass gives every slot at most B lines, and the starting slot rotates. Leftover lines
stay buffered and the next poll does not wait.
**Why:** simple, starvation-free, and cheap.
**Cost:** O(C·B) line operations per pass (broadcasting each costs O(C·L)). Extra space O(1).
**Tests:** `round_robin_budget_and_rotation`, `fairness_under_flood`,
`half_close_delivers_queued_lines`.
