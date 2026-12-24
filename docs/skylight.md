# SkyLight Spaces

[Documentation index](index.md)

`skylight` queries macOS WindowServer Spaces through private `SkyLight.framework` symbols loaded at runtime. Its service declarations are in [`spaces.blood`](../pkg/skylight/src/spaces.blood), types in [`types.blood`](../pkg/skylight/src/types.blood), and errors in [`error.blood`](../pkg/skylight/src/error.blood).

This page covers `skylight.spaces`, which is strictly read-only. The same package also does [window management](skylight-wm.md). `skylight` declares no C callbacks of its own, so it only needs `--allow-ffi`.

## Calls

All queries live on `skylight.spaces.Spaces` and fail with `skylight.error.Error`:

| Call | Result |
| --- | --- |
| `snapshot()` | Managed displays with their Space lists, plus the active Space ID. |
| `active_space()` | The focused Space ID, or `.None` when WindowServer reports zero. |
| `current_space(display)` | The current Space ID on `display`, or `.None` for an unknown display or Space transition. |
| `space_type(space)` | The `SpaceType` of `space` (`.Desktop`, `.Fullscreen`, or `.Unknown(raw)`). |
| `space_ids(window_id)` | Deduplicated Space IDs containing `window_id`, in WindowServer order. Empty means no reported membership. |

Arguments are validated before contacting WindowServer: an empty `DisplayId`, a zero `SpaceId`, or a zero `window_id` fails with `InvalidArgument`.

## Types

- `SpaceId { value: u64 }`: a WindowServer Space identifier, not a Mission Control index.
- `DisplayId { value: str }`: an opaque managed display identifier (often `"Main"` or a UUID).
- `SpaceType`: `.Desktop` (`0`), `.Fullscreen` (`4`), or `.Unknown(i32)` for any other non-negative value.
- `Space { id, kind }`: one Space on a managed display.
- `DisplaySpaces { id, spaces, current_space_id }`: one display's Spaces in WindowServer order.
- `SpaceSnapshot { displays, active_space_id }`:
  - `all_space_ids()` returns every Space ID across all displays, deduplicated in order.
  - `visible_space_ids()` returns the `Set<SpaceId>` of each display's current Space.
  - `is_complete()` is `true` when `active_space_id` and every display's `current_space_id` appear in the copied Space lists.
  - `display_id_containing(space_id)` returns the first matching display in WindowServer order.

## Errors

- `FrameworkUnavailable(detail)`: `SkyLight.framework` could not be opened with `dlopen`.
- `SymbolUnavailable(name)`: one of the six required `SLS*` symbols could not be resolved with `dlsym`.
- `ConnectionUnavailable`: `SLSMainConnectionID` returned `0` (for example in a headless session).
- `QueryFailed(name)`: a WindowServer query returned null or a negative type code.
- `MalformedResponse(path)`: a WindowServer response was malformed at `path`. The parser rejects partial or inconsistent responses rather than silently skipping bad entries.
- `InvalidArgument(name)`: an argument failed validation (`"display"`, `"space"`, or `"window_id"`).

## Runtime loading, ABI, and threading

`skylight` never links `SkyLight.framework`. `skylight.Live` opens `/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight` on first query with `dlopen(..., RTLD_NOW | RTLD_LOCAL)`, resolves the six `SLS*` symbols with `dlsym`, and calls `dlclose` when the `provide { skylight.Live }` scope ends. Window management loads its own symbols separately, so a missing one there does not affect Space queries.

- **C trampoline**: Blood `0.0.20` classifies `@indirect` `extern service`s as `.Unsafe` (which cannot be granted to external packages), so the six resolved function pointers are invoked through a small C trampoline in [`skylight_call.c`](../pkg/skylight/src/skylight_call.c). All CoreFoundation decoding and response validation live in Blood.
- **Unsigned 64-bit `CFNumber` decoding**: CoreFoundation stores unsigned 64-bit integers above `i64.MAX` using its internal `kCFNumberSInt128Type` (`17`, `CFSInt128Struct { high: i64, low: u64 }`), while `kCFNumberSInt64Type` wraps them to negative signed values. [`system.blood`](../pkg/skylight/src/system.blood) reads integer `CFNumber`s through `kCFNumberSInt128Type` to preserve the full `u64` range and falls back to `kCFNumberSInt64Type` if `17` is rejected.
- **Threading**: `skylight.spaces.Spaces` is non-shareable (so Blood keeps it on the providing thread). Callers should run live WindowServer queries on the main thread, matching macOS SkyLight expectations. The internal `pthread_mutex_t` only guards one-time `dlopen`/`dlsym` initialization.

## Testing

`skylight.fake.Spaces` provides `skylight.spaces.Spaces` from memory alongside `skylight.fake.Control`, with no WindowServer connection required:

| Call | Effect |
| --- | --- |
| `set_displays(displays)` | Replaces the managed displays and their Spaces. |
| `set_active_space(space)` | Sets the active Space reported by `active_space` and `snapshot`. |
| `set_current_space(display, space)` | Overrides `current_space(display)` independently of `displays`. |
| `set_space_type(space, kind)` | Overrides `space_type(space)`. |
| `set_window_spaces(window_id, spaces)` | Sets the Space memberships for `window_id` (deduplicated in order). |
| `window_spaces(window_id)` | Returns the memberships for `window_id`, even while an error is injected. |
| `set_error(err)` | Fails subsequent queries with `err` after argument validation. |

Unconfigured Space IDs fail `space_type` with `QueryFailed("SLSSpaceGetType")`. Live desktop integration tests are gated behind `STARK_SKYLIGHT_LIVE=1` so `make test` stays green on headless CI runners.
