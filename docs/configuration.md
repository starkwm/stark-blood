# Configuration

[Documentation index](index.md)

`configuration` normalizes JSONC without changing byte offsets and watches configuration paths with `kqueue`, with a fake watcher for tests. It needs no Accessibility permission, no Apple frameworks, and no C callbacks.

## JSONC

`configuration.jsonc` is pure Blood with no FFI. Its declarations are in [`jsonc.blood`](../pkg/configuration/src/jsonc.blood).

| Call | Result |
| --- | --- |
| `normalize(input, reject_duplicate_keys)` | Replaces `//` line comments, `/* ... */` block comments (keeping `\n` and `\r`), and trailing commas before `]` or `}` with spaces (`0x20`). `reject_duplicate_keys` defaults to `false`. |
| `normalize_str(input, reject_duplicate_keys)` | Convenience wrapper around `normalize` for `str`. |
| `reject_duplicate_keys(input)` | Validates strict RFC 8259 JSON via `std.json` and rejects duplicate keys in each object scope, decoding JSON escapes so equivalent spellings collide. |

Byte offsets and line endings are preserved so diagnostics from `std.json` still point to the original source position.

### JSONC errors

- `UnterminatedBlockComment(offset)`: a `/*` comment was not closed before the end of input (1-based byte offset).
- `UnexpectedComma(offset)`: a comma appeared at the start of input or directly after `[`, `{`, `:` or `,` (1-based byte offset).
- `InvalidJson(bad)`: the input is not valid RFC 8259 JSON.
- `DuplicateKey(key)`: the decoded key appeared more than once in the same object.

## File watcher

`configuration.watcher` watches a file or directory on a single `kqueue` descriptor without background threads or callbacks. Its declarations are in [`watcher.blood`](../pkg/configuration/src/watcher.blood).

| Call | Result |
| --- | --- |
| `FileWatcher.open(path)` | Starts watching `path`, even if `path` or its parent directories do not exist yet. The compiler requires you to close the `Watch`. |
| `FileWatcher.poll_fd(w)` | Returns the `kqueue` descriptor to pass to `macos.loop.MainLoop.watch`. It stays valid until `close`, including across `renew`. |
| `FileWatcher.poll(w)` | Non-blocking drain of pending filesystem events. Returns `true` if any arrived. |
| `FileWatcher.renew(w)` | Re-opens watched vnode descriptors for the current filesystem state. |
| `FileWatcher.close(w)` | Closes every watched descriptor and the `kqueue` descriptor. |

The live layer (`configuration.Live`, or `configuration.watcher.FileWatcher.Live` beside `configuration.system.Posix` and `std.sys.Fs`) watches:

- each symlink hop's parent directory,
- the closest existing ancestor directory,
- the target file, and
- when the target is a directory, its regular files.

Call `renew` before reloading so atomic write-rename replacement, first creation, newly created parent directories, and retargeted symlinks stay watched.

### Watch and debounce on `MainLoop`

Register `poll_fd(w)` on [`macos.loop.MainLoop`](loop.md), drain with `poll(w)` on `.Ready(fd)`, and debounce reloads with `MainLoop.after`:

```rust
let w = configuration.watcher.FileWatcher.open(path)?
defer configuration.watcher.FileWatcher.close(move w)
let watch_fd = configuration.watcher.FileWatcher.poll_fd(w)
macos.loop.MainLoop.watch(l, watch_fd)?
defer macos.loop.MainLoop.unwatch(l, watch_fd)

while macos.loop.MainLoop.next(l, .None)? is .Some(event) {
    match event {
        .Ready(fd) if fd == watch_fd => {
            if configuration.watcher.FileWatcher.poll(w) {
                macos.loop.MainLoop.after(l, RELOAD, 100_000_000)
            }
        }
        .Timer(id) if id == RELOAD => {
            configuration.watcher.FileWatcher.renew(w)
            reload(path)
        }
        _ => {}
    }
}
```

### Watcher errors

- `QueueFailed`: `kqueue` failed to create a queue descriptor.

## Testing

`configuration.fake.Watcher` provides `FileWatcher` and `configuration.fake.Control` from memory without touching the filesystem. Its declarations are in [`fake.blood`](../pkg/configuration/src/fake.blood).

| Call | Effect |
| --- | --- |
| `Control.notify(fd)` | Marks the watch with descriptor `fd` as having a pending change. |
| `Control.trigger()` | Marks every open watch as having a pending change. |
| `Control.watched_paths()` | Paths currently watched, in open order. |
| `Control.path_of(fd)` | The path watched by `fd`, or `.None`. |
| `Control.renewals(fd)` | How many times `renew` was called on `fd`. |
| `Control.total_renewals()` | Total `renew` calls across all watches, including closed ones. |
| `Control.set_fail_open(fail)` | Makes subsequent `open` calls fail with `QueueFailed` while `true`. |

Combine `provide { macos.fake.Mac, configuration.fake.Watcher }` in tests to drive `FileWatcher` and `MainLoop` together without touching disk or the desktop.
