# Displays

[Documentation index](index.md)

`macos.displays` reads active display bounds and backing scale factors through CoreGraphics, and needs no special permission. Its declarations are in [`displays.blood`](../pkg/macos/src/displays.blood), and geometry types (`macos.Point`, `macos.Size`, `macos.Rect`) are in [`geometry.blood`](../pkg/macos/src/geometry.blood).

## Calls

| Call | Result |
| --- | --- |
| `screen_frames()` | Bounds of every active display in global top-left main-display coordinates, main display first. |
| `display_for_rect(rect)` | The first active display intersecting `rect`, if any. |
| `backing_scale(display_id)` | Pixel-to-point scale factor (`pixel width / point width`) for `display_id`, defaulting to `1.0`. |

## Coordinates

Frames use CoreGraphics / Accessibility global display coordinates: `(0, 0)` is the top-left corner of the main display, with `x` increasing right and `y` increasing downward. Secondary displays positioned above or left of the main display have negative `y` or `x` coordinates, matching `Accessibility` window frames directly.
