#include <CoreGraphics/CoreGraphics.h>
#include <string.h>

CGContextRef stark_macos_bitmap(uint32_t width, uint32_t height) {
    if (!width || !height || width > SIZE_MAX / 4 / height) return NULL;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (!space) return NULL;
    CGContextRef ctx = CGBitmapContextCreate(NULL, width, height, 8, (size_t)width * 4,
        space, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(space);
    return ctx;
}

void stark_macos_pixels(CGContextRef ctx, size_t offset, void *out, size_t count) {
    memcpy(out, (uint8_t *)CGBitmapContextGetData(ctx) + offset, count);
}

int stark_macos_ring(CGContextRef ctx, const CGRect *outer, const CGRect *inner,
                     double outside, double inside, const double *rgba) {
    CGMutablePathRef path = CGPathCreateMutable();
    if (!path) return 0;
    CGColorRef color = CGColorCreateSRGB(rgba[0], rgba[1], rgba[2], rgba[3]);
    if (!color) { CGPathRelease(path); return 0; }
    if (outside > 0) CGPathAddRoundedRect(path, NULL, *outer, outside, outside);
    else CGPathAddRect(path, NULL, *outer);
    if (inside > 0) CGPathAddRoundedRect(path, NULL, *inner, inside, inside);
    else CGPathAddRect(path, NULL, *inner);
    CGContextBeginPath(ctx);
    CGContextAddPath(ctx, path);
    CGContextSetFillColorWithColor(ctx, color);
    CGContextEOFillPath(ctx);
    CGColorRelease(color);
    CGPathRelease(path);
    return 1;
}
