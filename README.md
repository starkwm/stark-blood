<p align="center">
    <img src="docs/stark-blood-banner.png" alt="stark-blood" width="600">
</p>

# stark-blood

Blood libraries for macOS system services.

## Requirements

- Apple silicon Mac with macOS 15 or later
- [Blood](https://blood-lang.org) 0.0.22

Tested on macOS 27. Blood is pre-alpha and changes without backward compatibility, so other versions may not work.

## Packages

| Package | Contents |
| --- | --- |
| [`macos`](docs/index.md) | Global hotkeys, key names, workspace lifecycle, CoreGraphics drawing, display geometry, CoreGraphics window lists, Accessibility window control, and timers/descriptors on one loop, with a fake Mac for tests |
| [`configuration`](docs/configuration.md) | Byte-offset-preserving JSONC normalization and `kqueue` file watching, with a fake watcher for tests |
| [`ipc`](docs/ipc.md) | Unix-domain control socket client, poll-driven server, Swift `StarkIPC`-compatible JSON messages, and an in-memory fake bus |
| [`skylight`](docs/skylight.md) | Read-only macOS WindowServer Space queries via runtime-loaded `SkyLight.framework`, with a fake layer for tests |
| [`skylight_wm`](docs/skylight-wm.md) | Window queries, event streams, border surfaces, atomic transactions and a fake server |

## Installation

Add `macos`, allowing its C calls and the four callbacks macOS makes:

```sh
blood pkg add github:starkwm/stark-blood --name=macos --path=pkg/macos --tag=v0.4.0 \
  --allow-ffi --allow-callback stark_macos_app_changed \
  --allow-callback stark_macos_layout_changed \
  --allow-callback stark_macos_ready --allow-callback stark_macos_tap
blood pkg lock
```

Add `configuration`, allowing filesystem inspection and its POSIX `kqueue` calls (no callbacks or Apple frameworks):

```sh
blood pkg add github:starkwm/stark-blood --name=configuration --path=pkg/configuration --tag=v0.4.0 \
  --caps=Fs --allow-ffi
blood pkg lock
```

Add `ipc` (no callbacks or Apple frameworks required):

```sh
blood pkg add github:starkwm/stark-blood --name=ipc --path=pkg/ipc --tag=v0.4.0 \
  --caps=Clock,Fs,Net --allow-ffi
blood pkg lock
```

Add `skylight` for read-only Space queries (no callbacks required):

```sh
blood pkg add github:starkwm/stark-blood --name=skylight --path=pkg/skylight --tag=v0.4.0 \
  --allow-ffi
blood pkg lock
```

For window management, add `macos`, `skylight` and `skylight_wm` at the same tag.
Use the `macos` and `skylight` commands above, then add `skylight_wm` (no additional callbacks required):

```sh
blood pkg add github:starkwm/stark-blood --name=skylight_wm --path=pkg/skylight_wm --tag=v0.4.0 \
  --allow-ffi
blood pkg lock
```

## Usage

### Listen for events

This hides Control-Command-K from other applications, and prints each press and each application switch:

```rust
namespace demo

pub fn main() -> () fails { macos.loop.Error, macos.hotkeys.Error, macos.apps.Error, macos.keyboard.Error, macos.keyboard.NameError } {
    provide { std.sys.Host, macos.Live } { listen()? }
}

fn bindings(shortcut: macos.hotkeys.Chord) -> macos.hotkeys.Bindings {
    macos.hotkeys.Bindings { items: [macos.hotkeys.Binding { id: 1, chord: shortcut }] }
}

fn listen() needs { macos.loop.MainLoop, macos.hotkeys.HotKeys, macos.apps.Apps, macos.keyboard.Keyboard, std.sys.Stdio } fails { macos.loop.Error, macos.hotkeys.Error, macos.apps.Error, macos.keyboard.Error, macos.keyboard.NameError } {
    let l = macos.loop.MainLoop.open()?
    defer macos.loop.MainLoop.close(move l)
    let shortcut = macos.keyboard.Keyboard.layout()?.chord("ctrl+cmd+k")?
    macos.hotkeys.HotKeys.bind(l, bindings(shortcut))?
    macos.apps.Apps.observe(l)?
    while macos.loop.MainLoop.next(l, .None)? is .Some(event) {
        std.sys.Stdio.eprintln("${event}")
    }
}
```

Hotkeys need Accessibility permission, in System Settings > Privacy & Security. A program started from a terminal uses the terminal's permission.

> [!IMPORTANT]
> While hotkeys are bound, key presses across the whole Mac wait while your program is busy between calls to `next`. Hand slow work to another thread or process.

### Test without a Mac desktop

`macos.fake.Mac` replaces every live layer, and `macos.fake.Control` presses keys, switches applications and moves time:

```rust
test "the shortcut is hidden from other applications" {
    provide { macos.fake.Mac } {
        let l = macos.loop.MainLoop.open()?
        defer macos.loop.MainLoop.close(move l)
        let shortcut = macos.keyboard.Keyboard.layout()?.chord("ctrl+cmd+k")?
        macos.hotkeys.HotKeys.bind(l, bindings(shortcut))?
        assert macos.fake.Control.press(shortcut) == .Swallow
        assert macos.loop.MainLoop.next(l, .None)? == .Some(.Hotkey(macos.hotkeys.Hit { id: 1, chord: shortcut }))
    }
}
```

## Documentation

Browse the [documentation index](docs/index.md):

- [Main loop](docs/loop.md): events, timers, watching descriptors, and errors.
- [Hotkeys](docs/hotkeys.md): bindings, permission, and limits.
- [Key names](docs/keyboard.md): naming keys and following the keyboard layout.
- [Applications](docs/apps.md): running applications, activation, and changes.
- [Workspace lifecycle](docs/lifecycle.md) covers application visibility, Spaces, sleep, sessions and display changes.
- [CoreGraphics drawing](docs/graphics.md) covers window contexts and offscreen pixel tests.
- [SkyLight window management](docs/skylight-wm.md) covers window queries, notifications, transactions and border surfaces.
- [Displays](docs/displays.md): active screen geometry and backing scale factors.
- [Windows](docs/windows.md): CoreGraphics window-list queries in z-order.
- [Accessibility](docs/accessibility.md): inspecting, moving, and raising application windows.
- [Testing](docs/testing.md): the fake Mac.
- [Configuration](docs/configuration.md): JSONC normalization, file watching, and the fake watcher.
- [Control IPC](docs/ipc.md): Unix-domain client, poll-driven server, wire messages, and fake bus.
- [SkyLight Spaces](docs/skylight.md): read-only WindowServer Space queries and fake layer.

## Development

```sh
make check
make lint
make test
make external
```

The tests do not create an event tap or need Accessibility permission. `make external` checks separate consumers of all five packages from the last commit, because some compiler rules only apply to external packages.

To try the live layers, run `make example`, then either program:

- [`./listen`](examples/listen/src/main.blood) prints the running applications, then hotkey presses, application switches and layout changes. Press Control-Option-Command-K. It needs Accessibility permission.
- [`./debounce`](examples/debounce/src/main.blood) watches standard input and reports it after a pause. Type some lines, then press Control-D to stop. It needs no permission, and [its tests](examples/debounce/src/main_tests.blood) use the fake Mac.

## License

BSD 3-Clause. See [LICENSE](LICENSE).
