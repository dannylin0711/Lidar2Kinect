// A camera-only source's view: the widest format, the zoom that shows all of it, the camera's mounting.
import Foundation
import L2KShared
import simd

public struct L2KCameraFormat: Equatable {
    public var width: Int
    public var height: Int
    /// Horizontal, degrees, as delivered (after distortion correction when that is on).
    public var fieldOfView: Float
    public var maxFrameRate: Double

    public init(width: Int, height: Int, fieldOfView: Float, maxFrameRate: Double) {
        self.width = width
        self.height = height
        self.fieldOfView = fieldOfView
        self.maxFrameRate = maxFrameRate
    }

    var tanHalfWidth: Float { tan(fieldOfView * .pi / 360) }
    var tanHalfHeight: Float { width > 0 ? tanHalfWidth * Float(height) / Float(width) : 0 }
    /// Degrees.
    public var verticalFieldOfView: Float { 2 * atan(tanHalfHeight) * 180 / .pi }
    var viewArea: Float { tanHalfWidth * tanHalfHeight }
}

public enum L2KCameraView {
    /// The format that shows the most at `frameRate` (a 4:3 format reads the whole sensor, 16:9 crops it). Frames
    /// wider than `maximumWidth` are left out when smaller ones exist. Within 2 % of the largest view: the smallest
    /// at least `minimumWidth` wide, else the largest below that. nil for an empty list.
    public static func widestFormat(_ formats: [L2KCameraFormat], frameRate: Double = 30, minimumWidth: Int = 1280,
                                    maximumWidth: Int = 2048) -> Int? {
        var candidates = formats.indices.filter { formats[$0].maxFrameRate >= frameRate - 0.5 && formats[$0].viewArea > 0 }
        if candidates.isEmpty { candidates = formats.indices.filter { formats[$0].viewArea > 0 } }
        let modest = candidates.filter { formats[$0].width <= maximumWidth }
        if !modest.isEmpty { candidates = modest }
        guard let best = candidates.map({ formats[$0].viewArea }).max() else { return nil }
        let widest = candidates.filter { formats[$0].viewArea >= best * 0.98 }
        let enough = widest.filter { formats[$0].width >= minimumWidth }
        if let index = enough.min(by: { (formats[$0].width, formats[$0].height) < (formats[$1].width, formats[$1].height) }) { return index }
        return widest.max { (formats[$0].width, formats[$0].height) < (formats[$1].width, formats[$1].height) }
    }

    /// Whether `frameRate` costs no view: its widest format shows, within 2 %, as much as the widest at 30.
    public static func fastFormatKeepsView(_ formats: [L2KCameraFormat], frameRate: Double = 60) -> Bool {
        guard let slow = widestFormat(formats), let fast = widestFormat(formats, frameRate: frameRate) else { return false }
        return formats[fast].maxFrameRate >= frameRate - 0.5 && formats[fast].viewArea >= formats[slow].viewArea * 0.98
    }

    /// Whether to detect on the frame taken at `time` (s) when the last one used was taken at `last`, for `rate`
    /// detections a second: every second frame of a 60 fps camera, every frame of one at `rate`, early or late.
    public static func usesFrame(at time: Double, last: Double?, rate: Double = 30) -> Bool {
        guard let last, rate > 0 else { return true }
        let gap = time - last
        return gap < 0 || gap >= 0.75 / rate
    }

    /// How many Kinect views (around the same centre) a virtual image must span to show the whole camera image at
    /// roll `quadrant`; 1 when the camera sees no more than the Kinect.
    public static func zoomToFit(camera: l2k_src_camera, quadrant: Int32, limit: Float = 8) -> Float {
        var cam = camera
        func source(_ un: Float, _ vn: Float) -> SIMD2<Float> {
            var sx: Float = 0, sy: Float = 0
            l2k_virtual_to_source(&cam, quadrant, un, vn, &sx, &sy)
            return SIMD2(sx, sy)
        }
        // Affine: source = s0 + J * (virtual - 0.5).
        let s0 = source(0.5, 0.5)
        let jx = source(1.5, 0.5) - s0, jy = source(0.5, 1.5) - s0
        let det = jx.x * jy.y - jy.x * jx.y
        guard abs(det) > 1e-9 else { return 1 }
        var reach: Float = 0
        for corner in [SIMD2<Float>(0, 0), SIMD2(1, 0), SIMD2(0, 1), SIMD2(1, 1)] {
            let d = corner - s0
            let a = (d.x * jy.y - jy.x * d.y) / det, b = (jx.x * d.y - d.x * jx.y) / det
            reach = max(reach, abs(a), abs(b))
        }
        return min(max(2 * reach, 1), limit)
    }

    /// The roll quadrant for the system's level angle (degrees clockwise, `RotationCoordinator`).
    public static func quadrant(forLevelAngle degrees: Float) -> Int32 {
        let turns = Int32((degrees / 90).rounded()) & 3
        return (4 - turns) & 3
    }

    /// Degrees clockwise (0 ..< 360) still to turn for a level horizon, when the connection has already turned
    /// the frames by `applied`.
    public static func remainingTurn(levelAngle: Float, applied: Float) -> Float {
        let turn = (levelAngle - applied).truncatingRemainder(dividingBy: 360)
        return turn < 0 ? turn + 360 : turn
    }

    /// `up` with its in-image part turned by `quarterTurns` quarter turns (the part along the optical axis is kept).
    static func turned(_ up: SIMD3<Float>, quarterTurns: Int32) -> SIMD3<Float> {
        switch quarterTurns & 3 {
        case 1: return SIMD3(-up.y, up.x, up.z)
        case 2: return SIMD3(-up.x, -up.y, up.z)
        case 3: return SIMD3(up.y, -up.x, up.z)
        default: return up
        }
    }
}

/// Finds out which way round a camera sits in its device, from the system's level angle
/// (docs/reference/capture-sources.md "Front camera").
public struct L2KCameraMounting {
    /// Applied to the in-image part of "up" worked out with the assumed mounting.
    public private(set) var quarterTurns: Int32 = 0
    /// Frames compared, and how many agreed (after the correction).
    public private(set) var compared = 0, agreed = 0
    private var candidate: Int32 = 0
    private var streak = 0
    /// A different mounting must be seen this many frames in a row.
    public var framesToBelieve = 15
    /// False: only compare and count (a camera whose mounting is known).
    public var adopts = true

    public init(adopts: Bool = true) { self.adopts = adopts }

    /// Takes up from gravity under the assumed mounting and, when known, the system's level angle (degrees
    /// clockwise); returns the up vector to use.
    public mutating func correct(up: SIMD3<Float>, levelAngle: Float?) -> SIMD3<Float> {
        // Only a clearly rolled device says anything: not one lying flat, and not one near a diagonal.
        if let levelAngle, simd_length(SIMD2(up.x, up.y)) > 0.5, abs(abs(up.x) - abs(up.y)) > 0.4 {
            let wanted = L2KCameraView.quadrant(forLevelAngle: levelAngle)
            if let turns = (0..<4).map({ Int32($0) }).first(where: { k in
                let u = L2KCameraView.turned(up, quarterTurns: k)
                return Int32(l2k_quadrant_from_up(u.x, u.y)) == wanted
            }) {
                compared += 1
                if turns == quarterTurns {
                    agreed += 1
                    streak = 0
                } else {
                    if turns == candidate { streak += 1 } else { candidate = turns; streak = 1 }
                    if adopts, streak >= framesToBelieve {
                        quarterTurns = turns
                        streak = 0
                        compared = 0
                        agreed = 0
                    }
                }
            }
        }
        return L2KCameraView.turned(up, quarterTurns: quarterTurns)
    }

    public var summary: String {
        if compared == 0 { return "Camera mounting: not checked yet (the device has to stand up, not lie flat)" }
        let which = quarterTurns == 0 ? "as assumed" : "turned \(quarterTurns * 90)° from the assumed one (taken from the system)"
        return "Camera mounting: \(which); roll agrees with the system in \(agreed) of \(compared) checks"
    }
}
