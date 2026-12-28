# Control IPC

[Documentation index](index.md)

`ipc` provides a Unix-domain control socket client, a single-threaded poll-driven server, wire-compatible JSON messages matching Swift `StarkIPC`, and an in-memory test bus. It uses no Apple frameworks and no C callbacks; its only FFI symbols are `chmod`, `close`, `getuid`, `kevent`, `kqueue`, and `lstat`.

## Wire types

Declarations are in [`message.blood`](../pkg/ipc/src/message.blood).

- `ipc.message.ControlRequest { command: str, arguments: Vec<str> = [], value: Option<std.json.Value> = .None }`
- `ipc.message.ControlResponse { ok: bool, value: Option<std.json.Value> = .None, error: Option<str> = .None }`

Messages are newline-delimited (`\n`) JSON. `arguments` is always encoded so Swift `StarkIPC` decoders accept every request, `ok` is required on decode, and absent `value` and `error` fields are omitted on encode and accepted as either missing or `null` on decode.

## Client

`ipc.client.Client` ([`client.blood`](../pkg/ipc/src/client.blood)) is a linear synchronous Unix socket client with poll-based deadlines.

| Call | Result |
| --- | --- |
| `Client.connect(path, service_name, streaming, timeout_ms)` | Connects to `path` with explicit options. |
| `Client.connect_with(Options { path, .. })` | Connects using defaults (`service_name: "server"`, `streaming: false`, `timeout_ms: 5000`). |
| `send(value)` / `send_request(req)` | Encodes one JSON line and writes it before the send timeout. |
| `receive()` / `receive_response()` | Reads and decodes one JSON response line. |
| `receive_line()` | Reads one raw line without `\n`, enforcing the 1 MiB response limit. |
| `Client.close(move c)` | Closes the readiness queue and socket. |

Streaming clients (`streaming: true`) disable the receive timeout while keeping the send timeout.

## Server

`ipc.server.Server` ([`server.blood`](../pkg/ipc/src/server.blood)) is a non-blocking, linear server backed by `std.sys.Poller`.

| Call | Result |
| --- | --- |
| `Server.open(Config { path, .. })` | Validates config, acquires `<path>.lock`, binds `0600`, and starts listening. |
| `Server.new(config)` / `start()` | Creates a stopped server and starts it separately (idempotent). |
| `step(timeout_ns, on_error, on_request)` | Runs one poll step, honoring connection and write-stall deadlines. |
| `drain(on_error, on_request)` | Drains immediately ready accepts, reads, writes, and expired deadlines without blocking. |
| `step_watching` / `drain_watching` | Same as `step`/`drain`, reporting newly accepted fds and unwatching fds strictly before closing them. |
| `publish(response)` | Broadcasts a JSON line to every subscribed (`keep_open: true`) client. |
| `poll_fd()` / `next_deadline_ns()` / `has_pending_writes()` | Single `kqueue` descriptor for `macos.loop.MainLoop.watch` (wakes on accepts, client reads/EOF, and pending-write writability) plus deadline helper for `MainLoop.after`. |
| `stop()` / `Server.close(move s)` | Disconnects clients, removes the socket only if its `(dev, ino)` identity still matches, and releases the lock. |

Replies carry `AfterFlush`: `.None` closes one-shot connections after sending, `.Stop` stops the server once the reply finishes flushing (or the client disconnects), and `.Notify(tag)` records `tag` in `StepResult.completed` / `Event.Flushed(tag)`.

### Security and limits

- Rejects empty paths, interior NUL bytes, and paths longer than `std.os.UNIX_PATH_MAX`.
- Locks `<path>.lock` with `0o600`, `O_NOFOLLOW`, and non-blocking `flock`.
- Refuses to replace an existing path unless `lstat` reports a socket owned by the current UID.
- Sets `0o600` permissions on the bound socket immediately after `std.sys.Unix.listen` and verifies peer UID via `std.sys.Unix.peer` on every accepted connection.
- Enforces max 32 concurrent connections, 128 KiB request line cap, 5s default idle timeout for non-subscribed clients, max 256 queued writes and 1 MiB pending bytes per client, and 5s default write-stall timeout.

## Service and fake bus

`ipc.service.ControlSocket` ([`service.blood`](../pkg/ipc/src/service.blood)) exposes pull-based `poll`, `reply`, `publish`, `stop`, and `close` operations over `ControlRequest` and `ControlResponse`:

- Provide `ipc.Live` beside `std.sys.Host` in `main` for the live Unix socket layer.
- Provide `ipc.fake.Bus` in tests ([`fake.blood`](../pkg/ipc/src/fake.blood)), and drive it with `ipc.fake.Control` (`send`, `send_invalid`, `receive`, `receive_all`, `disconnect`, `fail_open`) without filesystem sockets.

```rust
test "daemon handles stop command" {
    provide { ipc.fake.Bus } {
        let sock = ipc.service.ControlSocket.open(ipc.server.Config { path: "/tmp/demo.sock" })?
        defer ipc.service.ControlSocket.close(move sock)
        let client = ipc.fake.Control.send(ipc.message.ControlRequest { command: "stop" })
        for ev in ipc.service.ControlSocket.poll(sock, .Some(0))? {
            if ev is .Request { id, .. } {
                ipc.service.ControlSocket.reply(sock, id, ipc.server.Reply {
                    response: ipc.message.ControlResponse.success()
                    after_flush: .Stop
                })
            }
        }
        assert ipc.fake.Control.receive(client) == .Some(ipc.message.ControlResponse.success())
        assert !ipc.service.ControlSocket.is_running(sock)
    }
}
```

### Custom JSON envelopes

Set `ipc.server.Config.json_payloads` to true for pull-based daemons with their own JSON protocol. The live socket puts the whole document in `request.value` and leaves the command and arguments empty. Reply or publish with `ControlResponse.with_value(document)`. Only that value goes on the wire, with an absent value encoded as JSON null. Handle malformed input through `InvalidRequest`. The fake bus works directly with the in-memory messages. The generic step and drain APIs still use the caller's types.
