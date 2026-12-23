# stark-blood

Blood libraries for macOS system services.

## Requirements

- macOS 15 or later on Apple silicon
- [Blood](https://blood-lang.org) 0.0.19

Blood is pre-alpha and changes without backward compatibility, so other versions may not work.

## Packages

| Package | Contents |
| --- | --- |
| [`macos`](pkg/macos) | Global hotkeys, with a test layer that needs no permission |

## Usage

### Listen for a hotkey

The process needs Accessibility permission. Call `HotKeys` from the main thread:

```rust
provide { std.sys.Host, macos.hotkeys.HotKeys.Live, macos.system.Mac } {
    let modifiers = macos.keys.Modifiers { bits: macos.keys.CTRL | macos.keys.CMD }
    let binding = macos.hotkeys.Binding { id: 1, chord: macos.hotkeys.Chord { key: 90, modifiers } }
    let tap = macos.hotkeys.HotKeys.open(macos.hotkeys.Bindings { items: [binding] })?
    defer macos.hotkeys.HotKeys.close(move tap)
    while macos.hotkeys.HotKeys.next(tap, .None)? is .Some(event) {
        std.sys.Stdio.eprintln("${event}")
    }
}
```

`key` is a virtual key code. A matching press is hidden from the frontmost application unless the binding's `delivery` is `.Forward`.

The tap runs only inside `next`. While your program is busy between calls, key presses across the Mac wait for it, so hand slow work to another thread or process.

`HotKeys.watch(tap, fd)` also wakes `next` when a descriptor is readable, so one loop can handle hotkeys, signals and file changes.

See [`examples/listen`](examples/listen/src/main.blood) for a whole program. Build it with `make example`, then run `./listen`.

### Test without a keyboard

`HotKeys.Test` replaces the event tap, and `Keyboard` presses keys:

```rust
provide { macos.hotkeys.HotKeys.Test } {
    let tap = macos.hotkeys.HotKeys.open(bindings)?
    defer macos.hotkeys.HotKeys.close(move tap)
    assert macos.hotkeys.Keyboard.press(chord) == .Swallow
}
```

## Development

```sh
make check
make lint
make test
```

The tests do not create an event tap or need Accessibility permission.

## License

BSD 3-Clause. See [LICENSE](LICENSE).
