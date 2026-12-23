# Main loop

[Documentation index](index.md)

`macos.loop` runs the main run loop and returns everything that happens, in order, from one call. Its declarations are in [`loop.blood`](../pkg/macos/src/loop.blood).

## Calls

| Call | Result |
| --- | --- |
| `open()` | Opens the loop. The compiler requires you to close it. |
| `next(l, timeout_ns)` | Waits for an event. `.None` waits forever; `.Some(0)` polls. |
| `watch(l, fd)` | Reports when `fd` is readable. |
| `unwatch(l, fd)` | Stops watching, and drops any waiting event. Call it before closing `fd`. |
| `after(l, id, delay_ns)` | Fires a timer once. Reusing an id restarts its timer. |
| `cancel(l, id)` | Stops a timer, and drops its event if it already fired. |
| `close(l)` | Stops every source, including hotkeys, application changes and layout changes. |

One loop can be open at a time. Make every call on the main thread: `open` and `next` fail elsewhere, and the others do not check.

## Events

| Event | Meaning |
| --- | --- |
| `Hotkey(Hit)` | A [bound key](hotkeys.md) was pressed. |
| `HotkeysRestarted` | macOS turned the event tap off and it was turned back on. Keys may have been missed. |
| `App(Change)` | An [application](apps.md) launched, quit or came to the front. |
| `LayoutChanged` | The [keyboard layout](keyboard.md) may have changed. |
| `Ready(fd)` | A watched descriptor is readable. This repeats until you read it. |
| `Timer(id)` | A timer fired. |

New versions may add events, so a `match` that names every event may need another arm.

## Debounce a change

Restart one timer each time something happens, and act when it fires:

```rust
match event {
    .Ready(_) => {
        read_changes(fd)
        macos.loop.MainLoop.after(l, RELOAD, 200_000_000)
    }
    .Timer(id) if id == RELOAD => reload()
    _ => {}
}
```

The [`debounce` example](../examples/debounce/src/main.blood) is a complete program that does this with standard input.

Timers do not count time while the Mac is asleep.

## Errors

- `NotMainThread`: `open` or `next` was called on another thread.
- `AlreadyOpen`: another loop is open.
- `WatchFailed`: the descriptor could not be watched.
- `LoopFailed`: `next` was asked to wait forever with nothing to wait for.
