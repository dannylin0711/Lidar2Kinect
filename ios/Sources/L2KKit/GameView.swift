// The part of the camera picture sent to the game (docs/reference/capture-sources.md "Where the images look").
import Foundation
import L2KShared
import simd

public struct L2KGameView: Equatable {
    /// Field of view of the images in Kinect views (tangent space); 1 = the Kinect's own.
    public var scale: Float = 1
    /// Centre offset from the Kinect image's centre, in image widths (x, right) and heights (y, down).
    public var dx: Float = 0, dy: Float = 0

    public static let identity = L2KGameView()

    public init(scale: Float = 1, dx: Float = 0, dy: Float = 0) {
        self.scale = scale
        self.dx = dx
        self.dy = dy
    }

    /// The view in which `sent` (the sent skeleton's joints in a 320 × 240 Kinect image) lies on `picture` (the same
    /// joints in the camera picture). nil with too few points, or points that do not spread.
    public static func fitting(sent: [SIMD2<Float>], picture: [SIMD2<Float>]) -> L2KGameView? {
        guard sent.count == picture.count, sent.count >= 4 else { return nil }
        let n = Float(sent.count)
        let sentCentre = sent.reduce(SIMD2<Float>(), +) / n, pictureCentre = picture.reduce(SIMD2<Float>(), +) / n
        let sentSpread = (sent.reduce(Float(0)) { $0 + simd_length_squared($1 - sentCentre) } / n).squareRoot()
        let pictureSpread = (picture.reduce(Float(0)) { $0 + simd_length_squared($1 - pictureCentre) } / n).squareRoot()
        guard sentSpread > 4, pictureSpread > 1 else { return nil }
        let scale = min(max(pictureSpread / sentSpread, 0.25), 6)
        let centre = SIMD2<Float>(160, 120)
        let shift = (pictureCentre - centre) - scale * (sentCentre - centre)
        return L2KGameView(scale: scale, dx: shift.x / 320, dy: shift.y / 240)
    }

    public func eased(towards other: L2KGameView, by amount: Float) -> L2KGameView {
        L2KGameView(scale: scale + (other.scale - scale) * amount, dx: dx + (other.dx - dx) * amount, dy: dy + (other.dy - dy) * amount)
    }

    /// The Kinect's own view, to within about a pixel.
    public var isIdentity: Bool { abs(scale - 1) < 0.005 && abs(dx) < 0.003 && abs(dy) < 0.003 }

    /// The source camera that renders this view: another focal length and principal point (the mapping is affine).
    public func camera(_ camera: l2k_src_camera, quadrant: Int32) -> l2k_src_camera {
        var cam = camera
        var cx: Float = 0, cy: Float = 0
        l2k_virtual_to_source(&cam, quadrant, 0.5 + dx, 0.5 + dy, &cx, &cy)
        return l2k_src_camera(fxn: camera.fxn * scale, fyn: camera.fyn * scale, cxn: cx, cyn: cy)
    }
}
