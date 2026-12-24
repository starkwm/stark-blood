#!/bin/sh
# Builds external consumers against the last commit of `macos`, `configuration`, `ipc`, and `skylight`.
# Some compiler rules only apply across the external package boundary.
set -eu

blood=${BLOOD:-blood}
root=$(cd "$(dirname "$0")/.." && pwd)
rev=$(git -C "$root" rev-parse HEAD)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

cd "$work"
"$blood" new listen
cd listen
cp "$root/examples/listen/src/main.blood" main.blood
"$blood" pkg add "file://$root" --name=macos --path=pkg/macos --rev="$rev" \
  --allow-ffi --allow-callback stark_macos_app_changed --allow-callback stark_macos_layout_changed --allow-callback stark_macos_ready --allow-callback stark_macos_tap
"$blood" pkg lock
"$blood" build listen.main -o listen

cd "$work"
"$blood" new macos_windows_check
cd macos_windows_check
cat > main.blood <<'EOF'
namespace macos_windows_check

pub fn main() -> u8 {
    provide { std.sys.Host, macos.Live } {
        // Exercise display_for_rect first in a fresh process to catch uninitialized CoreGraphics state.
        let _ = macos.displays.Displays.display_for_rect(macos.Rect { x: 1.0, y: 1.0, width: 10.0, height: 10.0 })
        let _ = macos.displays.Displays.screen_frames()
        let _ = macos.displays.Displays.backing_scale(0)
        let _ = macos.windows.Windows.window_list(true, true)
        let _ = macos.ax.Accessibility.is_trusted(false)
        let _ = macos.ax.Accessibility.focused_window_id()
        let _ = macos.ax.Accessibility.app_windows(0)
        let _ = macos.ax.Accessibility.window_frame(0, 0)
        let _ = macos.ax.Accessibility.move_window(0, 0, macos.Point { x: 0.0, y: 0.0 })
        let _ = macos.ax.Accessibility.raise_window(0, 0)
        let _ = macos.apps.Apps.is_running(0)
        let _ = macos.apps.Apps.activate(0)
        if !macos.lifecycle.Lifecycle.prohibit_activation() { return 1 }
        if !macos.lifecycle.Lifecycle.prohibit_activation() { return 1 }
        0
    }
}

test "fake mac displays, windows, ax, and apps work across package boundary" {
    provide { macos.fake.Mac } {
        let screen = macos.Rect { x: 0.0, y: 0.0, width: 1440.0, height: 900.0 }
        let frame = macos.Rect { x: 100.0, y: 100.0, width: 800.0, height: 600.0 }
        macos.fake.Control.set_displays([screen])
        macos.fake.Control.set_display_scale(1, 2.0)
        macos.fake.Control.activate(macos.apps.App { pid: 42, name: "Finder" })
        macos.fake.Control.set_window(macos.fake.WindowSpec { id: 7, pid: 42, frame })
        macos.fake.Control.set_focused_window(.Some(7))

        assert macos.displays.Displays.display_for_rect(frame) == .Some(1)
        assert macos.displays.Displays.backing_scale(1) == 2.0
        assert macos.windows.Windows.window_list(true, true) == .Some([macos.windows.WindowInfo { id: 7, pid: 42, layer: 0 }])
        macos.fake.Control.set_window_list_available(false)
        assert macos.windows.Windows.window_list(true, true) is .None
        macos.fake.Control.set_window_list_available(true)

        assert macos.ax.Accessibility.focused_window_id() == .Some(7)
        assert macos.ax.Accessibility.move_window(42, 7, macos.Point { x: 10.0, y: 20.0 })
        assert macos.ax.Accessibility.raise_window(42, 7)
        assert macos.apps.Apps.is_running(42)
        assert macos.apps.Apps.activate(42)
        assert macos.fake.Control.activations() == [42]
    }
}
EOF
"$blood" pkg add "file://$root" --name=macos --path=pkg/macos --rev="$rev" \
  --allow-ffi --allow-callback stark_macos_app_changed --allow-callback stark_macos_layout_changed --allow-callback stark_macos_ready --allow-callback stark_macos_tap
"$blood" pkg lock
"$blood" check
"$blood" test
"$blood" build macos_windows_check.main -o macos_windows_check
./macos_windows_check
undefs=$(nm -u macos_windows_check)
if printf '%s\n' "$undefs" | grep -q _AXUIElementGetWindow; then
    echo "unexpected direct link to _AXUIElementGetWindow" >&2
    exit 1
fi

cd "$work"
"$blood" new config_check
cd config_check
cat > main.blood <<'EOF'
namespace config_check

pub fn main() -> u8 {
    provide { std.sys.Host, configuration.Live } {
        try {
            let normalized = configuration.jsonc.normalize_str("{\"ok\": true, /* comment */ }", true)?
            let _ = std.json.Value.parse(normalized)?
            let w = configuration.watcher.FileWatcher.open("/tmp")?
            defer configuration.watcher.FileWatcher.close(move w)
            let _ = configuration.watcher.FileWatcher.poll_fd(w)
            let _ = configuration.watcher.FileWatcher.poll(w)
            configuration.watcher.FileWatcher.renew(w)
            0
        } catch {
            configuration.jsonc.Error.UnterminatedBlockComment(_)
            | configuration.jsonc.Error.UnexpectedComma(_)
            | configuration.jsonc.Error.InvalidJson(_)
            | configuration.jsonc.Error.DuplicateKey(_) => 1
            std.json.Bad { .. } => 2
            configuration.watcher.Error.QueueFailed => 3
        }
    }
}

test "fake watcher works across package boundary" {
    provide { configuration.fake.Watcher } {
        let w = configuration.watcher.FileWatcher.open("/etc/app.jsonc")?
        defer configuration.watcher.FileWatcher.close(move w)
        let fd = configuration.watcher.FileWatcher.poll_fd(w)
        configuration.fake.Control.notify(fd)
        assert configuration.watcher.FileWatcher.poll(w)
        configuration.watcher.FileWatcher.renew(w)
        assert configuration.fake.Control.renewals(fd) == 1
    }
}
EOF
"$blood" pkg add "file://$root" --name=configuration --path=pkg/configuration --rev="$rev" --caps=Fs --allow-ffi
"$blood" pkg lock
"$blood" check
"$blood" test
"$blood" build config_check.main -o config_check

cd "$work"
"$blood" new ipc_check
cd ipc_check
cat > main.blood <<'EOF'
namespace ipc_check

pub fn main() -> u8 {
    provide { std.sys.Host, ipc.Live } {
        let args = std.os.args()
        if args.len() > 0 {
            let res = try run_once(args[0])
            if res.is_err() { return 1 }
        }
        0
    }
}

priv fn run_once(path: str) needs { std.sys.Unix, std.sys.Net, std.sys.Poll, std.sys.Clock, ipc.service.ControlSocket } fails { ipc.Error } {
    let sock = ipc.service.ControlSocket.open(ipc.server.Config { path: path.clone() })?
    defer ipc.service.ControlSocket.close(move sock)
    let _ = ipc.service.ControlSocket.poll_fd(sock)
    let client = ipc.client.Client.connect_with(ipc.client.Options { path: path.clone() })?
    defer ipc.client.Client.close(move client)
    client.send_request(ipc.message.ControlRequest { command: "ping" })?
    for ev in ipc.service.ControlSocket.poll(sock, .Some(0))? {
        if ev is .Request { id, .. } {
            ipc.service.ControlSocket.reply(sock, id, ipc.server.Reply {
                response: ipc.message.ControlResponse.success()
                after_flush: .Stop
            })
        }
    }
    let _ = client.receive_response()?
}

test "external ipc fake bus roundtrip" {
    provide { ipc.fake.Bus } {
        let sock = ipc.service.ControlSocket.open(ipc.server.Config { path: "/tmp/ext.sock" })?
        defer ipc.service.ControlSocket.close(move sock)
        let c = ipc.fake.Control.send(ipc.message.ControlRequest { command: "ping" })
        for ev in ipc.service.ControlSocket.poll(sock, .Some(0))? {
            if ev is .Request { id, .. } {
                ipc.service.ControlSocket.reply(sock, id, ipc.server.Reply {
                    response: ipc.message.ControlResponse.success()
                })
            }
        }
        assert ipc.fake.Control.receive(c) == .Some(ipc.message.ControlResponse.success())
    }
}
EOF
"$blood" pkg add "file://$root" --name=ipc --path=pkg/ipc --rev="$rev" --caps=Clock,Fs,Net --allow-ffi
"$blood" pkg lock
"$blood" check
"$blood" test
"$blood" build ipc_check.main -o ipc_check
./ipc_check "$work/ext.sock"

cd "$work"
"$blood" new ipc_loop_check
cd ipc_loop_check
cat > main.blood <<'EOF'
namespace ipc_loop_check

pub fn main() -> u8 {
    provide { std.sys.Host, ipc.Live, macos.Live, std.tasks.PoolTasks } {
        let args = std.os.args()
        if args.len() > 0 {
            let ok: Option<()> = try run_loop(args[0])
            if ok is .None { return 1 }
        }
        0
    }
}

priv fn push_client(ch: std.sync.Channel<ipc.client.Client>, move c: ipc.client.Client) needs { std.sys.Net, std.sys.Poll } {
    match move ch.try_send(move c) {
        .Ok(_) => {}
        .Err(.Full { item }) | .Err(.Closed { item }) => ipc.client.Client.close(move item)
    }
}

priv fn close_channel(move ch: std.sync.Channel<ipc.client.Client>) needs { std.sys.Net, std.sys.Poll } {
    std.sync.Channel.close_drain(move ch) { move c => ipc.client.Client.close(move c) }
}

priv fn run_loop(path: str) needs { std.sys.Unix, std.sys.Net, std.sys.Poll, std.sys.Clock, std.tasks.Tasks, ipc.service.ControlSocket, macos.loop.MainLoop } fails { ipc.Error, macos.loop.Error } {
    let l = macos.loop.MainLoop.open()?
    defer macos.loop.MainLoop.close(move l)

    let sock = ipc.service.ControlSocket.open(ipc.server.Config { path: path.clone() })?
    defer ipc.service.ControlSocket.close(move sock)
    let .Some(pfd) = ipc.service.ControlSocket.poll_fd(sock) else { fail ipc.Error.Io { message: "missing poll_fd" } }
    macos.loop.MainLoop.watch(l, pfd)?
    defer macos.loop.MainLoop.unwatch(l, pfd)

    let big_bytes = std.bytes.Bytes.with_capacity(800_000)
    for _ in 0..800_000 { big_bytes.push_byte('z') }
    let payload = std.text.from_utf8_lossy(std.bytes.Bytes.into_vec(move big_bytes))

    let ch = std.sync.Channel.new<ipc.client.Client>(1)
    defer close_channel(move ch)
    {
        let c = ipc.client.Client.connect_with(ipc.client.Options { path: path.clone(), timeout_ms: 5_000 })?
        push_client(ch, move c)
    }

    scope {
        let t = fork {
            let got_c = try ch.recv()
            match move got_c {
                .Ok(c) => {
                    let req = r#"{"command":"stop","arguments":[]}"#
                    let r = if (try c.send_raw(req[0..5])).is_err() {
                        Result<ipc.message.ControlResponse, ipc.Error>.Err(ipc.Error.WriteFailed { message: "p1" })
                    } else {
                        std.sys.Clock.sleep(std.time.millis(30))
                        let rest = std.bytes.Bytes.new()
                        rest.push_str(req[5..req.len()])
                        rest.push_byte('\n')
                        if (try c.send_raw(rest.view_of())).is_err() {
                            Result<ipc.message.ControlResponse, ipc.Error>.Err(ipc.Error.WriteFailed { message: "p2" })
                        } else {
                            std.sys.Clock.sleep(std.time.millis(30))
                            try c.receive_response()
                        }
                    }
                    ipc.client.Client.close(move c)
                    r
                }
                .Err(_) => Result<ipc.message.ControlResponse, ipc.Error>.Err(ipc.Error.ClosedOrTimedOut)
            }
        }

        let saw_stopped = false
        for _ in 0..400 {
            if saw_stopped { break }
            let ev_res = try macos.loop.MainLoop.next(l, .Some(3_000_000_000))
            let ev = match ev_res {
                .Ok(e) => e
                .Err(_) => break
            }
            if ev is .None { break }
            let poll_res = try ipc.service.ControlSocket.poll(sock, .Some(0))
            let events = match poll_res {
                .Ok(evs) => evs
                .Err(_) => break
            }
            for sev in events {
                match sev {
                    .Request { id, .. } => {
                        ipc.service.ControlSocket.reply(sock, id, ipc.server.Reply {
                            response: ipc.message.ControlResponse.with_value(.Str { value: payload.clone() })
                            after_flush: .Stop
                        })
                    }
                    .Stopped => { saw_stopped = true }
                    _ => {}
                }
            }
        }

        let resp = std.tasks.Task.join_ok(move t)
        if !saw_stopped || resp != .Ok(ipc.message.ControlResponse.with_value(.Str { value: payload })) {
            fail ipc.Error.Io { message: "MainLoop integration failed" }
        }
    }
}
EOF
"$blood" pkg add "file://$root" --name=macos --path=pkg/macos --rev="$rev" \
  --allow-ffi --allow-callback stark_macos_app_changed --allow-callback stark_macos_layout_changed --allow-callback stark_macos_ready --allow-callback stark_macos_tap
"$blood" pkg add "file://$root" --name=ipc --path=pkg/ipc --rev="$rev" --caps=Clock,Fs,Net --allow-ffi
"$blood" pkg lock
"$blood" build ipc_loop_check.main -o ipc_loop_check
./ipc_loop_check "$work/loop.sock"

cd "$work"
"$blood" new spaces_check
cd spaces_check
# Blood requires explicit local access for sibling dependencies of a file:// package.
export BLOOD_PKG_ALLOW_LOCAL=1
cat > main.blood <<'EOF'
namespace spaces_check

pub fn main() -> u8 {
    provide { std.sys.Host, skylight.Live } {
        try {
            let snap = skylight.spaces.Spaces.snapshot()?
            let _ = skylight.spaces.Spaces.active_space()?
            let _ = skylight.spaces.Spaces.current_space(skylight.types.DisplayId { value: "Main" })?
            let _ = skylight.spaces.Spaces.space_ids(1)?
            if snap.displays.len() > 0 && snap.displays[0].spaces.len() > 0 {
                let _ = skylight.spaces.Spaces.space_type(snap.displays[0].spaces[0].id)?
            }
            0
        } catch {
            e => {
                std.sys.Stdio.eprintln("${e}")
                1
            }
        }
    }
}

test "fake spaces works across external package boundary" {
    provide { skylight.fake.Spaces } {
        let s1 = skylight.types.SpaceId { value: 1 }
        skylight.fake.Control.set_displays([
            skylight.types.DisplaySpaces {
                id: skylight.types.DisplayId { value: "Main" }
                spaces: [skylight.types.Space { id: s1, kind: .Desktop }]
                current_space_id: .Some(s1)
            },
        ])
        skylight.fake.Control.set_active_space(.Some(s1))
        assert skylight.spaces.Spaces.snapshot()?.is_complete()
        assert skylight.spaces.Spaces.space_type(s1)? == .Desktop
    }
}
EOF
"$blood" pkg add "file://$root" --name=macos --path=pkg/macos --rev="$rev" \
  --allow-ffi --allow-callback stark_macos_app_changed --allow-callback stark_macos_layout_changed --allow-callback stark_macos_ready --allow-callback stark_macos_tap
"$blood" pkg add "file://$root" --name=skylight --path=pkg/skylight --rev="$rev" --allow-ffi
"$blood" pkg lock
"$blood" check
"$blood" test
"$blood" build spaces_check.main -o spaces_check
if otool -L spaces_check | grep -q SkyLight; then
    echo "unexpected direct link to SkyLight.framework" >&2
    exit 1
fi

cd "$work"
"$blood" new wm_check
cd wm_check
cat > main.blood <<'EOF'
namespace wm_check

pub fn main() -> () fails { macos.loop.Error, skylight.windows.Error } {
    provide { macos.Live, skylight.Live } {
        let l = macos.loop.MainLoop.open()?
        defer macos.loop.MainLoop.close(move l)
        let _ = macos.lifecycle.Lifecycle.prohibit_activation()
        let _ = macos.lifecycle.Lifecycle.observe(l)?
        let _ = macos.lifecycle.Lifecycle.drain(l)
        skylight.events.Events.start()?
        defer skylight.events.Events.stop()
        let fd = skylight.events.Events.poll_fd()
        macos.loop.MainLoop.watch(l, fd)?
        defer macos.loop.MainLoop.unwatch(l, fd)
        let _ = skylight.events.Events.drain_events()
        let _ = skylight.windows.Windows.snapshot(1)?
    }
}

test "external lifecycle and fake border context" {
    provide { macos.fake.Mac, skylight.fake.WindowServer } {
        let l = macos.loop.MainLoop.open()?
        defer macos.loop.MainLoop.close(move l)
        let fd = macos.lifecycle.Lifecycle.observe(l)?
        macos.fake.Control.lifecycle(.DidWake)
        assert macos.loop.MainLoop.next(l, .None)? == .Some(.Ready(fd))
        assert macos.lifecycle.Lifecycle.drain(l) == [.DidWake]
        let s = skylight.surfaces.Surfaces.create(macos.Size { width: 8.0, height: 8.0 })?
        defer skylight.surfaces.Surfaces.release(move s)
        skylight.surfaces.Surfaces.add_spaces(s, [skylight.types.SpaceId { value: 3 }])?
        skylight.surfaces.Surfaces.commit([.OrderWindow(s.id(), .Below, 42)])?
        let c = skylight.surfaces.Surfaces.context(s)?
        defer macos.graphics.Context.close(move c)
        c.fill_ring(macos.Rect { x: 0.0, y: 0.0, width: 8.0, height: 8.0 },
            macos.Rect { x: 2.0, y: 2.0, width: 4.0, height: 4.0 }, .Square,
            macos.graphics.Color { r: 1.0, g: 0.0, b: 0.0, a: 1.0 })?
        assert c.pixel(1, 4) == .Some([255, 0, 0, 255])
    }
}
EOF
"$blood" pkg add "file://$root" --name=macos --path=pkg/macos --rev="$rev" \
  --allow-ffi --allow-callback stark_macos_app_changed --allow-callback stark_macos_layout_changed --allow-callback stark_macos_ready --allow-callback stark_macos_tap
"$blood" pkg add "file://$root" --name=skylight --path=pkg/skylight --rev="$rev" --allow-ffi
"$blood" pkg lock
"$blood" check
"$blood" test
"$blood" build wm_check.main -o wm_check
if otool -L wm_check | grep -q SkyLight; then
    echo "unexpected direct link to SkyLight.framework" >&2
    exit 1
fi
