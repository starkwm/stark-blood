# Applications

[Documentation index](index.md)

`macos.apps` reads running applications through `NSWorkspace`, and needs no permission. Its declarations are in [`apps.blood`](../pkg/macos/src/apps.blood).

## Calls

| Call | Result |
| --- | --- |
| `running()` | Every running application, including those without a Dock icon. |
| `frontmost()` | The application in front, if there is one. |
| `is_running(pid)` | Whether an application with `pid` is currently running. |
| `activate(pid)` | Requests that macOS bring the application with `pid` to the front. |
| `observe(l)` | Sends launches, quits and switches to the loop. |
| `unobserve(l)` | Stops sending them. Changes that are already waiting still arrive. |

An `App` has a `pid`, a localized `name`, an optional `bundle_id`, and a `kind`. Most entries from `running()` are background processes, so filter on `kind == .Regular` for the applications in the Dock.

The [`listen` example](../examples/listen/src/main.blood) prints the running applications, then each change.

## Changes

`Launched`, `Activated` and `Quit` each carry the `App`. macOS can report `Activated` before `Launched` for a new application, so do not rely on their order.

`observe` fails with `macos.apps.Error` if the Objective-C observer cannot be created.
