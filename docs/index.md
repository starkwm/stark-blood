# Documentation

[Project README](../README.md)

- [Main loop](loop.md): events, timers, watching descriptors, and errors.
- [Hotkeys](hotkeys.md): bindings, permission, and limits.
- [Key names](keyboard.md): naming keys and following the keyboard layout.
- [Applications](apps.md): running applications, activation, and changes.
- [Workspace lifecycle](lifecycle.md) covers application visibility, Spaces, sleep, sessions and display changes.
- [CoreGraphics drawing](graphics.md) covers window contexts and offscreen pixel tests.
- [SkyLight window management](skylight-wm.md) covers window queries, notifications, transactions and border surfaces.
- [Displays](displays.md): active screen geometry and backing scale factors.
- [Windows](windows.md): CoreGraphics window-list queries in z-order.
- [Accessibility](accessibility.md): inspecting, moving, and raising application windows.
- [Testing](testing.md): the fake Mac.
- [Configuration](configuration.md): JSONC normalization, `kqueue` file watching, and the fake watcher.
- [Control IPC](ipc.md): Unix-domain control socket client, poll-driven server, wire messages, and fake bus.
- [SkyLight Spaces](skylight.md): read-only WindowServer Space queries and the fake layer.

## Layers

Provide `macos.Live` in `main` for every live macOS layer, or `macos.fake.Mac` in a test. Functions that need `MainLoop`, `HotKeys`, `Apps`, `Keyboard`, `Displays`, `Lifecycle`, `Windows` or `Accessibility` work with either.

Provide `configuration.Live` in `main` beside `std.sys.Host` for the live file watcher, or `configuration.fake.Watcher` in a test. `configuration.jsonc` needs no layer.

Provide `ipc.Live` in `main` beside `std.sys.Host` for the live control socket layer, or `ipc.fake.Bus` in a test. Functions that need `ipc.service.ControlSocket` work with either.

Provide `skylight.Live` in `main` for live WindowServer Space queries, or `skylight.fake.Spaces` in a test. Functions that need `skylight.spaces.Spaces` work with either.

`macos.system`, `configuration.system`, `ipc.posix`, `skylight.system` and `skylight.server` are there for the live layers to use. Do not call them directly.

`skylight.Live` also covers window management. Provide `skylight.fake.WindowServer` for in-memory tests of it. Both use the geometry and drawing types in `macos`.

## Memory safety

macOS calls back into the package outside Blood's ownership checks, so the state those callbacks use lives in C memory. The package reads and writes it with `memcpy`, because Blood does not let another project provide a layer that needs `std.Unsafe`. That code is in the `*_live.blood` files and [`system.blood`](../pkg/macos/src/system.blood).
