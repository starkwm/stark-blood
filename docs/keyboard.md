# Key names

[Documentation index](index.md)

`macos.keyboard` turns text such as `cmd+shift+k` into the chords that [hotkeys](hotkeys.md) bind, and back. It needs no permission. Its declarations are in [`keyboard.blood`](../pkg/macos/src/keyboard.blood).

## Calls

| Call | Result |
| --- | --- |
| `Keyboard.layout()` | The current layout. Call it on the main thread. |
| `Keyboard.observe_layout(l)` | Sends `LayoutChanged` to the loop when the input source changes. |
| `Keyboard.unobserve_layout(l)` | Stops sending it. One that is already waiting still arrives. |
| `layout.chord(text)` | The chord that `text` names. |
| `layout.describe(chord)` | The text for a chord. |
| `layout.key(name)`, `layout.name(key)` | One key, by name or by code. |

`named`, `modifier` and `sends_fn` look up single words, for programs with their own shortcut syntax.

If the current input source does not type ASCII, `layout()` returns the last one that did.

## Names

Write any modifiers, then one key, separated by `+`. Names are lowercase.

- Modifiers: `ctrl`, `alt` or `opt`, `shift`, `cmd` and `fn`. Add `l` or `r` in front of the first four for one side only, as in `lcmd`. `meh` is Control, Option and Shift, and `hyper` adds Command.
- Named keys: `return`, `tab`, `space`, `backspace`, `escape`, `delete` (forward delete), `insert`, `home`, `end`, `pageup`, `pagedown`, `left`, `right`, `up`, `down`, and `f1` to `f20`.
- Other keys: the character the key types without modifiers. On a US keyboard, `?` is `shift+/`. On a French one, the 1 key is `&`.

macOS reports fn as held for arrows, F-keys and the keys around them. `chord` adds `FN` for those, and `describe` leaves it out. Add it yourself when you build such a chord by hand.

## Follow the layout

A `Layout` does not change after it is read, so a chord stays on the same physical key. To move it when the user switches layout, bind again:

```rust
match event {
    .LayoutChanged => bind_shortcuts(l, macos.keyboard.Keyboard.layout()?)?
    _ => {}
}
```

## Errors

- `NotMainThread`: `layout` was called on another thread.
- `NoLayout`: macOS offered no layout data.
- `MissingKey`: the text has no key, as in `cmd+`.
- `UnknownModifier` and `UnknownKey`: the word that is not a name on this layout.
