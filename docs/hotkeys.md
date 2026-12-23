# Hotkeys

[Documentation index](index.md)

`macos.hotkeys` listens for global keyboard shortcuts with a `CGEventTap`. Its declarations are in [`hotkeys.blood`](../pkg/macos/src/hotkeys.blood).

## Calls

| Call | Result |
| --- | --- |
| `permitted()` | Whether the process has Accessibility permission. Never prompts. |
| `bind(l, bindings)` | Starts listening, or swaps every binding at once if already listening. |
| `unbind(l)` | Stops listening. Hits that are already waiting still arrive. |

`bind` fails with `NotPermitted` without Accessibility permission, or `TapFailed` when macOS refuses the tap for another reason.

## Bindings

A `Binding` has an `id` you choose, a `Chord`, and a `delivery`:

- `.Swallow` (the default) hides a matching press from other applications.
- `.Forward` lets the frontmost application see it too.

A chord's `key` is a virtual key code, which names a physical key rather than the character it types. [Key names](keyboard.md) builds chords from text such as `cmd+k`. Combine modifiers from `macos.keys` with `|`. `CMD` accepts either Command key; `LCMD` and `RCMD` accept only that side. Extra modifiers, including `FN`, prevent a match.

The first matching binding wins. Applications listed in `Bindings.ignored_apps`, by localized name, keep all their keys.

A `Hit` carries the binding's `id` and the chord that was pressed, with the side of each modifier. Holding the key repeats it.

## Limits

- The tap only runs inside `next`. Key presses across the Mac wait while your program is busy, and macOS turns the tap off if it waits too long.
- macOS hides key presses from event taps during secure input, such as in password fields.
