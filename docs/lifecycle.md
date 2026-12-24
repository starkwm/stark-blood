# Workspace and display lifecycle

[Documentation index](index.md)

Provide `macos.Live` on the main thread. For an agent that must never take focus, call
`macos.lifecycle.Lifecycle.prohibit_activation()` at startup and check its Boolean result.
This initializes NSApplication and sets the process activation policy to prohibited.
Keep using `MainLoop.next` without calling `NSApplication.run`.
If you use [SkyLight window](skylight-wm.md) notifications, call `Events.start` first.

```rust
let l = macos.loop.MainLoop.open()?
defer macos.loop.MainLoop.close(move l)
let fd = macos.lifecycle.Lifecycle.observe(l)?
while macos.loop.MainLoop.next(l, .None)? is .Some(event) {
    if event == .Ready(fd) {
        for change in macos.lifecycle.Lifecycle.drain(l) {
            std.sys.Stdio.eprintln("${change}")
        }
    }
}
```

Observation installs its own watch. Repeated calls return the same descriptor.
`Lifecycle.unobserve(l)` or loop close removes the watch and discards pending changes.
Leave descriptor ownership with the loop. Registration failure raises `WatchFailed`.

NSWorkspace reports `Hidden(pid)`, `Unhidden(pid)`, `SpaceChanged`, `WillSleep`,
`DidWake`, `SessionActive` and `SessionResigned`. CoreGraphics reports
`DisplaysChanged` after display reconfiguration. Several displays can change together,
so refresh geometry once per batch. The C callbacks write small packets to a nonblocking
pipe. Events can be lost if the reader stalls and the pipe fills.

Use [Apps.observe](apps.md) separately for launch, activation and quit.
The [fake Mac](testing.md) accepts the same lifecycle events.
