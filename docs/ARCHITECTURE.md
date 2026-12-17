# Architecture

```
 chat_gui.exe        chat_client.exe
        \                 /
         \   TCP lines   /
          v             v
 +----------- chat_server.exe -------------+
 | server.c    accept, poll loop, flush    |
 | commands.c  /nick /who /stats broadcast |
 |   line_buffer  nick_table  history      |
 |   ring_buffer  scheduler   protocol     |
 | net.c       Winsock2 / BSD sockets      |
 +-----------------------------------------+
```

| Module | Responsibility |
|---|---|
| `net.c` | All platform differences; non-blocking connect, send, receive, poll |
| `line_buffer.c` | Rebuilds lines from the TCP byte stream, with a length limit |
| `protocol.c` | Name, text and number validation |
| `ring_buffer.c` | Bounded per-client output queue |
| `history.c` | Last 20 messages |
| `nick_table.c` | Name to client lookup |
| `scheduler.c` | Fair processing order |
| `server.c`, `commands.c` | Connections and message handling |
| `client_main.c`, `gui_main.c` | User interfaces |

## One server loop iteration
1. Poll the listener and clients (read if input space is free, write only if output is queued).
2. Read once from each ready client; accept new connections.
3. Round-robin: handle at most 4 buffered lines per client.
4. Send as much queued output as each socket accepts.
5. Close dead or finished clients and announce it.

## Concurrency and memory
The server is single-threaded, so it has no data races. Clients are marked dead and closed only at
the end of an iteration, so no slot is freed while in use. Memory is allocated at start-up, plus one
output ring per connection, freed on close. The console client uses a second thread to receive; the
GUI uses a 50 ms timer on its own thread.
