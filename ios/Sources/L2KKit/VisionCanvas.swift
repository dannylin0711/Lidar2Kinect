// The picture given to Vision's body pose: the camera buffer turned upright and fitted into 720 × 1280 or
// 1280 × 720. Why: docs/reference/capture-sources.md "The picture Vision gets".
import CoreGraphics
import CoreImage
import CoreVideo
import Foundation
import L2KShared
import simd

/// Where a camera buffer, turned upright for a device rolled by `quadrant`, sits in the picture given to Vision.
struct VisionCanvasLayout: Equatable {
    static let longSide = 1280, shortSide = 720

    let width: Int, height: Int
    let bufferWidth: Int, bufferHeight: Int
    let quadrant: Int32
    /// Camera buffer pixels to picture pixels.
    let scale: CGFloat
    /// The upright camera image inside the picture (pixels, origin top-left); the rest is black.
    let content: CGRect

    init(bufferWidth: Int, bufferHeight: Int, quadrant: Int32) {
        self.bufferWidth = bufferWidth
        self.bufferHeight = bufferHeight
        self.quadrant = quadrant & 3
        let turned = quadrant & 1 == 1
        let uprightWidth = CGFloat(turned ? bufferHeight : bufferWidth), uprightHeight = CGFloat(turned ? bufferWidth : bufferHeight)
        // Wide image → wide picture; tall or square → tall picture (a standing person is tall).
        let wide = uprightWidth > uprightHeight
        width = wide ? Self.longSide : Self.shortSide
        height = wide ? Self.shortSide : Self.longSide
        scale = min(CGFloat(width) / max(uprightWidth, 1), CGFloat(height) / max(uprightHeight, 1))
        let w = uprightWidth * scale, h = uprightHeight * scale
        content = CGRect(x: (CGFloat(width) - w) / 2, y: (CGFloat(height) - h) / 2, width: w, height: h)
    }

    var isWide: Bool { width > height }

    /// Vision point (normalised, origin bottom-left) → camera buffer position (normalised, origin top-left).
    func bufferPoint(fromVision p: CGPoint) -> (u: Float, v: Float) {
        let x = (p.x * CGFloat(width) - content.minX) / content.width
        let fromTop = ((1 - p.y) * CGFloat(height) - content.minY) / content.height
        return VisionOrientation.bufferPoint(fromVision: CGPoint(x: x, y: 1 - fromTop), quadrant: quadrant)
    }

    /// Camera buffer position (normalised, origin top-left) → picture pixels (origin top-left).
    func picturePoint(fromBuffer u: Float, _ v: Float) -> CGPoint {
        let ox: Float, oy: Float // in the upright image, origin top-left
        switch quadrant & 3 {
        case 1: (ox, oy) = (v, 1 - u)
        case 2: (ox, oy) = (1 - u, 1 - v)
        case 3: (ox, oy) = (1 - v, u)
        default: (ox, oy) = (u, v)
        }
        return CGPoint(x: content.minX + CGFloat(ox) * content.width, y: content.minY + CGFloat(oy) * content.height)
    }

    /// The picture's pinhole camera for a buffer with `camera`, laid out as AVFoundation and Vision do (columns
    /// (fx 0 0) (0 fy 0) (cx cy 1), pixels, origin top-left).
    func intrinsics(of camera: l2k_src_camera) -> matrix_float3x3 {
        let fx = camera.fxn * Float(bufferWidth) * Float(scale), fy = camera.fyn * Float(bufferHeight) * Float(scale)
        let turned = quadrant & 1 == 1
        let centre = picturePoint(fromBuffer: camera.cxn, camera.cyn)
        return matrix_float3x3(columns: (SIMD3(turned ? fy : fx, 0, 0), SIMD3(0, turned ? fx : fy, 0), SIMD3(Float(centre.x), Float(centre.y), 1)))
    }
}

final class VisionCanvas {
    private let context = CIContext(options: [.cacheIntermediates: false])
    private var pictures: [Bool: CVPixelBuffer] = [:] // by `isWide`

    func draw(_ buffer: CVPixelBuffer, quadrant: Int32) -> (picture: CVPixelBuffer, layout: VisionCanvasLayout)? {
        let layout = VisionCanvasLayout(bufferWidth: CVPixelBufferGetWidth(buffer), bufferHeight: CVPixelBufferGetHeight(buffer), quadrant: quadrant)
        guard layout.content.width >= 1, layout.content.height >= 1, let picture = picture(for: layout) else { return nil }
        var image = CIImage(cvPixelBuffer: buffer).oriented(VisionOrientation.orientation(forQuadrant: quadrant))
        image = image.transformed(by: CGAffineTransform(translationX: -image.extent.minX, y: -image.extent.minY))
        image = image.transformed(by: CGAffineTransform(scaleX: layout.scale, y: layout.scale))
        // Core Image's origin is bottom-left.
        image = image.transformed(by: CGAffineTransform(translationX: layout.content.minX,
                                                        y: CGFloat(layout.height) - layout.content.maxY))
        let bounds = CGRect(x: 0, y: 0, width: layout.width, height: layout.height)
        context.render(image.composited(over: CIImage(color: .black)).cropped(to: bounds), to: picture, bounds: bounds, colorSpace: nil)
        return (picture, layout)
    }

    private func picture(for layout: VisionCanvasLayout) -> CVPixelBuffer? {
        if let made = pictures[layout.isWide] { return made }
        var made: CVPixelBuffer?
        CVPixelBufferCreate(nil, layout.width, layout.height, kCVPixelFormatType_32BGRA,
                            [kCVPixelBufferIOSurfacePropertiesKey: [:] as CFDictionary] as CFDictionary, &made)
        pictures[layout.isWide] = made
        return made
    }
}
