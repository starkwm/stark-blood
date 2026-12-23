# Testing

[Documentation index](index.md)

`macos.fake.Mac` provides `MainLoop`, `HotKeys`, `Apps` and `Keyboard` from memory. It needs no permission or desktop, and each `provide` starts a new Mac.

Use `macos.fake.Control` to make things happen:

| Call | Effect |
| --- | --- |
| `press(chord)` | Presses a key, and returns whether the application would see it. |
| `activate(app)` | Brings an application to the front, launching it if needed. |
| `quit(pid)` | Quits an application. |
| `advance(ns)` | Moves time forward and fires the timers that are due. |
| `set_layout(layout)` | Switches the keyboard layout, which starts as `macos.fake.us_layout()`. |
| `ready(fd)` | Makes a watched descriptor readable once. |
| `permit(allowed)` | Grants or removes Accessibility permission. |
| `interrupt()` | Acts as if macOS had turned the event tap off. |

The [`debounce` example's tests](../examples/debounce/src/main_tests.blood) use it to check how a program handles events.

`next` never waits. It returns `.None` when nothing has happened, even without a timeout, so a loop over `next` ends once it has handled every event.
