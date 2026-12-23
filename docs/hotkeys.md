# Hotkeys

[Project README](../README.md)

`macos.hotkeys` listens for global keyboard shortcuts with a `CGEventTap`. Its declarations are in [`hotkeys.blood`](../pkg/macos/src/hotkeys.blood).

## Layers

| Layer | Use |
| --- | --- |
| `HotKeys.Live` | The real event tap. Provide `macos.system.Mac` with it. |
| `HotKeys.Test` | An in-memory keyboard, controlled through `Keyboard`. |

Functions that need `HotKeys` work with either.

## Bindings

A `Binding` has an `id` you choose, a `Chord`, and a `delivery`:

- `.Swallow` (the default) hides a matching press from other applications.
- `.Forward` lets the frontmost application see it too.

A chord's `key` is a virtual key code, which names a physical key rather than the character it types. Combine modifiers from `macos.keys` with `|`. `CMD` accepts either Command key; `LCMD` and `RCMD` accept only that side. Extra modifiers, including `FN`, prevent a match.

The first matching binding wins. Applications listed in `Bindings.ignored_apps`, by localized name, keep all their keys.

## Calls

| Call | Result |
| --- | --- |
| `permitted()` | Whether the process has Accessibility permission. Never prompts. |
| `open(bindings)` | Starts a tap. The compiler requires you to close it. |
| `replace(tap, bindings)` | Swaps every binding at once. |
| `watch(tap, fd)` | Also wakes `next` when `fd` is readable. Keep `fd` open until the tap is closed. |
| `next(tap, timeout_ns)` | Waits for an event. `.None` waits forever; `.Some(0)` polls. |
| `close(tap)` | Stops the tap. |

Make every call on the main thread. `open` and `next` fail with `NotMainThread` elsewhere; the others do not check.

## Events

- `Pressed(Hit)` carries the binding's `id` and the chord that was pressed, with the side of each modifier. Holding the key repeats it.
- `Restarted` means macOS disabled the tap and it was enabled again. Keys pressed in between were missed.
- `Ready(fd)` means a watched descriptor is readable. It repeats until you read it, so one loop can handle hotkeys, signals and file changes.

## Errors

- `NotPermitted`: the process lacks Accessibility permission.
- `NotMainThread`: `open` or `next` was called on another thread.
- `TapFailed`: macOS refused or removed the tap for another reason.
- `WatchFailed`: the descriptor could not be watched.

## Limits

- The tap only runs inside `next`. Key presses across the Mac wait while your program is busy, and macOS disables the tap if it waits too long.
- Up to 64 events wait between calls. After that, matching keys reach the application instead of being swallowed.
- macOS hides key presses from event taps during secure input, such as in password fields.

## Memory safety

The callbacks run outside Blood's ownership checks, so their state lives in C memory. The package reads and writes it with `memcpy`, because Blood does not let another project provide a layer that needs `std.Unsafe`. That code is in [`hotkeys_live.blood`](../pkg/macos/src/hotkeys_live.blood) and [`system.blood`](../pkg/macos/src/system.blood).

`macos.system` is there for `HotKeys.Live` to use. Do not call it directly.
