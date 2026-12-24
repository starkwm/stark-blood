# SkyLight window management

[Documentation index](index.md)

Use `skylight.Live` beside `macos.Live` on the main thread. A logged-in desktop is
required. The services are `skylight.windows.Windows`, `skylight.events.Events` and
`skylight.surfaces.Surfaces`. They load private functions on first use and keep
SkyLight open for the process lifetime. macOS updates can change these interfaces.
[Space queries](skylight.md) load their symbols separately.

## Query windows

Pass `skylight.spaces.Spaces.snapshot()?.all_space_ids()` to
`skylight.windows.Windows.windows`. Each row includes ID, parent, owner connection and
PID, frame, tags, attributes, level, sublevel, ordered state and first corner
radius (fallback 9 points). Rows without usable bounds or ownership are skipped.
Choose eligible applications and windows in the caller. Use `Spaces.space_ids(id)`
for membership and the Space snapshot for visibility.

`Windows.snapshot(id)?` fetches one row. `bounds(id)` skips metadata.
`owner(id)` returns the connection and PID. `exists(id)` checks ownership even for
offscreen windows. For a complete liveness check use `macos.windows.Windows.window_list(false, true)`.

## Notifications

```rust
skylight.events.Events.start()?
defer skylight.events.Events.stop()
let fd = skylight.events.Events.poll_fd()
macos.loop.MainLoop.watch(l, fd)?
defer macos.loop.MainLoop.unwatch(l, fd)
skylight.windows.Windows.subscribe(ids)?
```

Start one stream per process. On `.Ready(fd)`, call `Events.drain_events()` and
process the batch in order. Unwatch before stopping. Send an empty subscription
to clear the tracked IDs. A stopped stream reports fd -1. Failed registration
removes previously installed callbacks.

Call `Events.start` before anything creates `NSApplication`, including
[Lifecycle.prohibit_activation](lifecycle.md). SkyLight only runs callbacks while its
event queue is drained. `Events.start` adds a run loop source that does this, but
AppKit takes over the queue's port if `NSApplication` exists first, and then no
notifications arrive.

C callbacks copy the window ID from byte 8 for 1325 and 1326, otherwise byte 0.
Mission Control (1204), Space changes (1401) and global focus (1508) carry ID 0.
`WindowEvent.decode(code, bytes)` implements the same rules in Blood. Use
`event.kind()` for dispatch. A full pipe produces a synthetic `.Refresh` (code 0)
after draining. Rescan windows when this happens.

## Border surfaces

`Surfaces.create(size)?` creates a linear surface offscreen. Configure
`opacity`, `shadow`, `tags` (set mask followed by clear mask), `add_spaces`,
`remove_spaces`, `resolution` and `shape`. Recreate the [drawing context](graphics.md)
after size or scale changes. Flush the context and then call `Surfaces.flush(s)`.

Submit all tile changes in a single `Surfaces.commit(changes)?`. Changes include
`.Move(id, point)`, `.SetLevel(id, level)`, `.SetSublevel(id, sublevel)` and
`.OrderWindow(id, .Below, target)`. Use `.Out` to hide or `.Above` to order above.
Use IDs from `s.id()` while their surfaces are alive. Transaction creation can
fail. The private setters give no individual success indication.
Close each context before `Surfaces.release(move s)`.

## Tests

Provide `skylight.fake.WindowServer` with `macos.fake.Mac`. Use
`skylight.fake.WindowControl.set_window(window, spaces)` and `remove_window(id)`.
Queue packets with `emit(event)`, then call `macos.fake.Control.ready(fd)` to
schedule delivery. Inspect `record(id)`, `subscriptions()`, `commits()` and
`released()`. Use `set_error(.Some(.Transaction))` to fail commits without
applying any changes, `set_error(.None)` to recover and `fail_context(true)`
to exercise drawing allocation failure. Fake contexts use scaled bitmaps.
`WindowServer` includes `skylight.fake.Spaces`, and both share window memberships:
`Spaces.space_ids(id)` reflects `set_window` and `add_spaces`, and
`skylight.fake.Control.set_window_spaces` changes what `Windows.windows` returns.
