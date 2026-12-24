# CoreGraphics drawing

[Documentation index](index.md)

`macos.graphics.CG` is included in `macos.Live` and `skylight.fake.WindowServer`.
Provide it alone for headless bitmap tests. Every successful creation transfers
one linear context to the caller. Close it before releasing its backing window.

```rust
let c = macos.graphics.create_bitmap(52, 42)?
defer macos.graphics.Context.close(move c)
let bounds = macos.Rect { x: 0.0, y: 0.0, width: 52.0, height: 42.0 }
c.save()
defer c.restore()
c.clear(bounds)
c.clip(bounds)
c.fill_ring(
    macos.Rect { x: 2.0, y: 2.0, width: 48.0, height: 38.0 },
    macos.Rect { x: 6.0, y: 6.0, width: 40.0, height: 30.0 },
    .Round { outer: 12.0, inner: 8.0 },
    macos.graphics.Color { r: 1.0, g: 0.0, b: 0.0, a: 1.0 }
)?
c.flush()
assert c.pixel(3, 21) == .Some([255, 0, 0, 255])
```

Colors use straight sRGB components from 0 to 1. Both `.Square` and `.Round` use
even-odd fill. For a perimeter tile, clear and clip to its local bounds, then
`c.translate(-tile.x, -tile.y)` before drawing the full ring. `c.scale(x, y)`
changes the transform. Bitmap drawing starts at the lower left. Pixel inspection
uses top-first memory rows with premultiplied RGBA8 and no row padding.
`pixel` returns `.None` outside the bitmap. `bytes()` copies the full buffer.

[Surfaces.context](skylight-wm.md) wraps an owned SLWindowContextCreate result.
Only call `macos.graphics.adopt(raw)` yourself with a valid, owned CGContext pointer
that has never been adopted. Window contexts return empty bytes and no pixels.
