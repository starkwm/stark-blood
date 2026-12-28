# Accessibility

[Documentation index](index.md)

`macos.ax` inspects and controls application windows through the macOS Accessibility API. Its declarations are in [`ax.blood`](../pkg/macos/src/ax.blood).

## Calls

| Call | Result |
| --- | --- |
| `is_trusted(prompt)` | Whether the process has Accessibility permission. Pass `true` to ask macOS to show the system prompt when untrusted. |
| `focused_window_id()` | The CoreGraphics window id of the frontmost application's focused window, if available. |
| `app_windows(pid)` | Snapshots of movable top-level windows belonging to `pid`. |
| `window_frame(pid, id)` | Current frame of window `id` owned by `pid`, in top-left main-display coordinates. |
| `move_window(pid, id, point)` | Sets window `id`'s `AXPosition` to `point`, returning whether Accessibility accepted the write. |
| `raise_window(pid, id)` | Performs `AXRaise` on window `id`, returning whether Accessibility accepted the action. |

## Windows and timeouts

Each `macos.ax.Window` is a value snapshot carrying `id`, `pid`, `frame` (`macos.Rect`), `is_minimized`, and `is_fullscreen`. `app_windows` keeps only windows whose `AXRole` is `AXWindow`, whose frame is finite and positive, and whose `AXPosition` is settable.

Every Accessibility element query sets a `0.25` second messaging timeout so an unresponsive application does not stall the caller. Because applications can clamp or ignore a move even when Accessibility accepts the write, re-read `window_frame` after `move_window` when verifying placement.

Window ids are resolved through the private `_AXUIElementGetWindow` symbol loaded dynamically via `dlsym` in [`ax_shim.c`](../pkg/macos/src/ax_shim.c). If the symbol is unavailable, window lookups return `.None`, `[]`, or `false` without trapping.

## Window control and observation

`Accessibility.resize_window(pid, id, size)` sets AXSize. Both dimensions must be finite and positive. `set_minimized(pid, id, minimized)` writes AXMinimized and `make_main(pid, id)` sets AXMain without issuing AXRaise. All three return whether the app accepted the write. Check the resulting state separately.

On the main thread call `macos.ax.Changes.subscribe(pid)?` once per application. Watch the returned observation's `fd` with `macos.loop.MainLoop.watch`. When it becomes readable, call `macos.ax.Changes.drain(watch)`. A true result means the application's windows need a fresh snapshot. Notifications coalesce until drained. Observe creation, destruction, focus, minimization, restoration, title, movement and size changes where supported. Some apps provide only a subset. If no registration succeeds, subscription fails with `Unavailable`.

Unwatch the descriptor before calling `macos.ax.Changes.close(move watch)` on the main thread, including when the app quits. The fake Mac delivers changes explicitly through `macos.ax.ChangeControl.changed(pid)`.
