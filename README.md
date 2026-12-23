<p align="center">
    <img src="docs/stark-blood-banner.png" alt="stark-blood" width="600">
</p>

# stark-blood

Blood libraries for macOS system services.

## Requirements

- Apple silicon Mac with macOS 15 or later
- [Blood](https://blood-lang.org) 0.0.19

Tested on macOS 27. Blood is pre-alpha and changes without backward compatibility, so other versions may not work.

## Packages

| Package | Contents |
| --- | --- |
| [`macos`](docs/hotkeys.md) | Global hotkeys, with a test layer that needs no permission |

## Installation

Add the package, allowing its C calls and the two callbacks macOS makes:

```sh
blood pkg add github:starkwm/stark-blood --name=macos --path=pkg/macos --tag=v0.1.0 \
  --allow-ffi --allow-callback stark_macos_ready --allow-callback stark_macos_tap
blood pkg lock
```

## Usage

### Listen for a hotkey

This prints each press of Control-Command-K and hides it from other applications:

```rust
namespace demo

pub fn main() -> u8 {
    provide { std.sys.Host, macos.hotkeys.HotKeys.Live, macos.system.Mac } {
        try { listen()?; 0 } catch {
            e => {
                std.sys.Stdio.eprintln("demo failed: ${e}")
                1
            }
        }
    }
}

fn shortcut() -> macos.hotkeys.Chord {
    macos.hotkeys.Chord { key: 40, modifiers: macos.keys.Modifiers { bits: macos.keys.CTRL | macos.keys.CMD } }
}

fn listen() needs { macos.hotkeys.HotKeys, std.sys.Stdio } fails { macos.hotkeys.Error } {
    let tap = macos.hotkeys.HotKeys.open(macos.hotkeys.Bindings {
        items: [macos.hotkeys.Binding { id: 1, chord: shortcut() }]
    })?
    defer macos.hotkeys.HotKeys.close(move tap)
    while macos.hotkeys.HotKeys.next(tap, .None)? is .Some(event) {
        std.sys.Stdio.eprintln("${event}")
    }
}
```

The process needs Accessibility permission, in System Settings > Privacy & Security. A program started from a terminal uses the terminal's permission.

> [!IMPORTANT]
> Key presses across the whole Mac wait while your program is busy between calls to `next`. Hand slow work to another thread or process.

### Test without a keyboard

`HotKeys.Test` replaces the event tap, and `Keyboard` presses keys:

```rust
test "the shortcut is hidden from other applications" {
    provide { macos.hotkeys.HotKeys.Test } {
        let tap = macos.hotkeys.HotKeys.open(macos.hotkeys.Bindings {
            items: [macos.hotkeys.Binding { id: 1, chord: shortcut() }]
        })?
        defer macos.hotkeys.HotKeys.close(move tap)
        assert macos.hotkeys.Keyboard.press(shortcut()) == .Swallow
    }
}
```

## Documentation

- [Hotkeys](docs/hotkeys.md): bindings, events, errors, watching descriptors, and limits.

## Development

```sh
make check
make lint
make test
make external
```

The tests do not create an event tap or need Accessibility permission. `make external` builds the example in a separate project from the last commit, because some compiler rules only apply to external packages.

To try a real event tap, run `make example`, then `./listen`, and press Control-Option-Command-K.

## License

BSD 3-Clause. See [LICENSE](LICENSE).
