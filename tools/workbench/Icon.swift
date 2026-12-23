import AppKit

let source = URL(fileURLWithPath: "docs/brand/AppIcon.svg")
let destination = URL(fileURLWithPath: "build/OpenNPU.iconset")
try FileManager.default.createDirectory(at: destination, withIntermediateDirectories: true)
guard let image = NSImage(contentsOf: source) else { fatalError("SVG unavailable") }
for size in [16, 32, 128, 256, 512] {
    for scale in [1, 2] {
        let n = size * scale
        let bitmap = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: n, pixelsHigh: n,
            bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
            colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bitmap)
        NSGraphicsContext.current?.imageInterpolation = .high
        image.draw(in: NSRect(x: 0, y: 0, width: n, height: n))
        NSGraphicsContext.restoreGraphicsState()
        let suffix = scale == 1 ? "" : "@2x"
        try bitmap.representation(using: .png, properties: [:])!.write(to:
            destination.appendingPathComponent("icon_\(size)x\(size)\(suffix).png"))
    }
}
