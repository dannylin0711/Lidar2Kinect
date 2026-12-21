import CoreVideo
import Foundation
import L2KShared

/// One capture instant, in the source camera's terms.
public struct L2KSourceFrame {
    /// Seconds, system uptime clock (ARFrame.timestamp's).
    public var timestamp: TimeInterval
    /// Metres, source camera space (+x image right, +y image up, +z towards the viewer).
    public var bodies: [l2k_src_body]
    /// World up (against gravity), source camera space.
    public var upCamera: SIMD3<Float>
    /// Pinhole model, normalised by the image size.
    public var camera: l2k_src_camera
    /// Metres along the optical axis (DepthFloat32), registered to `image`.
    public var depthMap: CVPixelBuffer?
    /// Person mask (OneComponent8), registered to `image`.
    public var segmentation: CVPixelBuffer?
    /// Instead of `segmentation`: a costly mask, made only when an image needs it (source's queue, in `onFrame`).
    public var makeSegmentation: (() -> CVPixelBuffer?)?
    public var image: CVPixelBuffer?

    public init(timestamp: TimeInterval, bodies: [l2k_src_body], upCamera: SIMD3<Float>, camera: l2k_src_camera,
                depthMap: CVPixelBuffer? = nil, segmentation: CVPixelBuffer? = nil, image: CVPixelBuffer? = nil) {
        self.timestamp = timestamp
        self.bodies = bodies
        self.upCamera = upCamera
        self.camera = camera
        self.depthMap = depthMap
        self.segmentation = segmentation
        self.image = image
    }

    public var personMask: CVPixelBuffer? { segmentation ?? makeSegmentation?() }
}

public enum L2KSourceError: LocalizedError {
    case unsupported(String)

    public var errorDescription: String? {
        switch self {
        case .unsupported(let reason): return reason
        }
    }
}

/// A body capture source. `onFrame` is called on the source's own queue, never the main queue.
public protocol L2KSource: AnyObject {
    /// L2K_SOURCE_*.
    var kind: UInt8 { get }
    var maxTracked: Int { get }
    /// Frames carry a camera image, so a colour stream is possible.
    var providesImages: Bool { get }
    var statusText: String { get }
    var diagnostics: [String] { get }
    var onFrame: ((L2KSourceFrame) -> Void)? { get set }
    func start() throws
    func stop()
    /// Frames a second at most, as it runs now (the camera's capture rate).
    var maxFrameRate: Double { get }
    /// Up to this many frames a second (a receiver can ask for 60). On the source's queue, inside `onFrame`.
    func requestFrameRate(_ rate: Double)
}

public extension L2KSource {
    var diagnostics: [String] { [] }
    var maxFrameRate: Double { L2K.defaultRate }
    func requestFrameRate(_ rate: Double) {}
}
