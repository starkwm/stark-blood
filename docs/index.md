# Documentation

[Project README](../README.md)

- [Main loop](loop.md): events, timers, watching descriptors, and errors.
- [Hotkeys](hotkeys.md): bindings, permission, and limits.
- [Key names](keyboard.md): naming keys and following the keyboard layout.
- [Applications](apps.md): running applications and their changes.
- [Testing](testing.md): the fake Mac.

## Layers

Provide `macos.Live` in `main` for every live layer, or `macos.fake.Mac` in a test. Functions that need `MainLoop`, `HotKeys`, `Apps` or `Keyboard` work with either.

`macos.system` is there for the live layers to use. Do not call it directly.

## Memory safety

macOS calls back into the package outside Blood's ownership checks, so the state those callbacks use lives in C memory. The package reads and writes it with `memcpy`, because Blood does not let another project provide a layer that needs `std.Unsafe`. That code is in the `*_live.blood` files and [`system.blood`](../pkg/macos/src/system.blood).
