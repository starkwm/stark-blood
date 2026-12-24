#!/bin/sh
# Builds external consumers against the last commit of `macos` and `configuration`.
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
