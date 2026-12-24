# Windows

[Documentation index](index.md)

`macos.windows` queries the CoreGraphics window server list through `CGWindowListCopyWindowInfo`, needing neither Accessibility nor Screen Recording permission. Its declarations are in [`windows.blood`](../pkg/macos/src/windows.blood).

## Calls

| Call | Result |
| --- | --- |
| `window_list(on_screen_only, exclude_desktop)` | Windows in front-to-back z-order, or `.None` if CoreGraphics returns null. |

Each `WindowInfo` carries the window's CoreGraphics `id`, owning process `pid`, and window server `layer`. Passing `on_screen_only: false` includes off-screen windows on other Spaces (useful for checking window liveness); passing `on_screen_only: true` restricts results to visible windows in front-to-back order (useful for finding the frontmost window or inspecting overview layers).
