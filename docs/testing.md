# Testing

[Documentation index](index.md)

`macos.fake.Mac` provides `MainLoop`, `HotKeys`, `Apps`, `Keyboard`, `Displays`, `Windows` and `Accessibility` from memory. It needs no permission or desktop, and each `provide` starts a new Mac.

Use `macos.fake.Control` to make things happen and inspect recorded actions:

| Call | Effect |
| --- | --- |
| `press(chord)` | Presses a key, and returns whether the application would see it. |
| `activate(app)` | Brings an application to the front, launching it if needed. |
| `quit(pid)` | Quits an application and removes its windows. |
| `advance(ns)` | Moves time forward and fires the timers that are due. |
| `set_layout(layout)` | Switches the keyboard layout, which starts as `macos.fake.us_layout()`. |
| `ready(fd)` | Makes a watched descriptor readable once. |
| `permit(allowed)` | Grants or removes Accessibility permission (for both `HotKeys` and `Accessibility`). |
| `interrupt()` | Acts as if macOS had turned the event tap off. |
| `set_displays(frames)` | Replaces active displays with `frames` (ids `1, 2, ...`, scale `1.0`). |
| `set_display_scale(display_id, scale)` | Sets the backing scale factor for a display. |
| `set_window_list_available(available)` | Controls whether `Windows.window_list` returns `.Some(...)` (default) or `.None`. |
| `set_window(spec)` | Adds a fake `WindowSpec`, or updates an existing window with the same `id` in place. |
| `remove_window(id)` | Removes a fake window and clears focus if it was focused. |
| `set_focused_window(id)` | Sets the window id returned by `Accessibility.focused_window_id()`. |
| `moves()` | Accepted `Accessibility.move_window` calls (`WindowMove`), in order. |
| `raises()` | Accepted `Accessibility.raise_window` calls (`WindowRaise`), in order. |
| `activations()` | Accepted `Apps.activate(pid)` calls requested by the program under test, in order. |
| `clear_history()` | Clears recorded moves, raises and activations. |

The [`debounce` example's tests](../examples/debounce/src/main_tests.blood) use it to check how a program handles events.

`next` never waits. It returns `.None` when nothing has happened, even without a timeout, so a loop over `next` ends once it has handled every event.
