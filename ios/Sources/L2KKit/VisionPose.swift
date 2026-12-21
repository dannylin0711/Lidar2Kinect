// Body pose and person mask from the camera image with Vision. No ARKit, so it is tested on the Mac.
import CoreVideo
import Foundation
import ImageIO
import L2KShared
import Vision

/// Vision works on an upright image: the roll quadrant picks its orientation, and its points (normalised, origin
/// bottom-left) are turned back into buffer coordinates (origin top-left).
enum VisionOrientation {
    /// Which side of the buffer is up: 0 its top, 1 its right, 2 its bottom, 3 its left.
    static func orientation(forQuadrant quadrant: Int32) -> CGImagePropertyOrientation {
        switch quadrant & 3 {
        case 1: return .left
        case 2: return .down
        case 3: return .right
        default: return .up
        }
    }

    static func bufferPoint(fromVision p: CGPoint, quadrant: Int32) -> (u: Float, v: Float) {
        let ox = Float(p.x), oy = 1 - Float(p.y) // upright image, origin top-left
        switch quadrant & 3 {
        case 1: return (1 - oy, ox)
        case 2: return (1 - ox, 1 - oy)
        case 3: return (oy, 1 - ox)
        default: return (ox, oy)
        }
    }
}

struct VisionPerson {
    var joints: [DepthLiftJoint]
    var centre: SIMD2<Float> // buffer coordinates, normalised
    var size: Float          // neck-to-root distance in the buffer, normalised; 0 if unknown
    var face: [DepthLiftJoint] = []
}

final class VisionBodyDetector {
    private let request = VNDetectHumanBodyPoseRequest()
    var minimumConfidence: Float = 0.2
    private(set) var lastError: String?

    /// Vision joint → source joint (L2K_SRC_*), and the distance from the surface a depth sensor sees to the joint
    /// inside the body (metres, estimates). Vision's left / right are taken to be the person's own.
    private static let map: [(VNHumanBodyPoseObservation.JointName, Int, Float)] = [
        (.root, Int(L2K_SRC_PELVIS), 0.11),
        (.neck, Int(L2K_SRC_NECK), 0.07),
        (.leftShoulder, Int(L2K_SRC_SHOULDER_LEFT), 0.06),
        (.leftElbow, Int(L2K_SRC_ELBOW_LEFT), 0.04),
        (.leftWrist, Int(L2K_SRC_WRIST_LEFT), 0.03),
        (.rightShoulder, Int(L2K_SRC_SHOULDER_RIGHT), 0.06),
        (.rightElbow, Int(L2K_SRC_ELBOW_RIGHT), 0.04),
        (.rightWrist, Int(L2K_SRC_WRIST_RIGHT), 0.03),
        (.leftHip, Int(L2K_SRC_HIP_LEFT), 0.09),
        (.leftKnee, Int(L2K_SRC_KNEE_LEFT), 0.055),
        (.leftAnkle, Int(L2K_SRC_ANKLE_LEFT), 0.04),
        (.rightHip, Int(L2K_SRC_HIP_RIGHT), 0.09),
        (.rightKnee, Int(L2K_SRC_KNEE_RIGHT), 0.055),
        (.rightAnkle, Int(L2K_SRC_ANKLE_RIGHT), 0.04),
    ]
    private static let headRadius: Float = 0.10
    /// Face point → source joint, and its depth behind the surface (metres).
    private static let faceMap: [(VNHumanBodyPoseObservation.JointName, Int, Float)] = [
        (.nose, Int(L2K_SRC_NOSE), 0), (.leftEye, Int(L2K_SRC_EYE_LEFT), 0.01), (.rightEye, Int(L2K_SRC_EYE_RIGHT), 0.01),
        (.leftEar, Int(L2K_SRC_EAR_LEFT), 0), (.rightEar, Int(L2K_SRC_EAR_RIGHT), 0),
    ]

    func detect(in image: CVPixelBuffer, quadrant: Int32) -> [VisionPerson] {
        let handler = VNImageRequestHandler(cvPixelBuffer: image, orientation: VisionOrientation.orientation(forQuadrant: quadrant), options: [:])
        do {
            try handler.perform([request])
            lastError = nil
        } catch {
            lastError = error.localizedDescription
            return []
        }
        return (request.results ?? []).compactMap { person(from: $0, quadrant: quadrant) }
    }

    func person(from observation: VNHumanBodyPoseObservation, quadrant: Int32) -> VisionPerson? {
        person(from: observation) { VisionOrientation.bufferPoint(fromVision: $0, quadrant: quadrant) }
    }

    /// `bufferPoint`: Vision's picture point (origin bottom-left) → buffer position (origin top-left), normalised.
    func person(from observation: VNHumanBodyPoseObservation, bufferPoint: (CGPoint) -> (u: Float, v: Float)) -> VisionPerson? {
        guard let points = try? observation.recognizedPoints(.all) else { return nil }
        func position(_ name: VNHumanBodyPoseObservation.JointName) -> SIMD2<Float>? {
            guard let p = points[name], p.confidence >= minimumConfidence else { return nil }
            let b = bufferPoint(p.location)
            return SIMD2(b.u, b.v)
        }
        var joints: [DepthLiftJoint] = []
        for (name, source, radius) in Self.map {
            if let p = position(name) { joints.append(DepthLiftJoint(source: source, u: p.x, v: p.y, radius: radius)) }
        }
        // Vision has no "centre of the head": between the ears when both show, else the nose.
        if let l = position(.leftEar), let r = position(.rightEar) {
            joints.append(DepthLiftJoint(source: Int(L2K_SRC_HEAD), u: (l.x + r.x) / 2, v: (l.y + r.y) / 2, radius: Self.headRadius))
        } else if let nose = position(.nose) {
            joints.append(DepthLiftJoint(source: Int(L2K_SRC_HEAD), u: nose.x, v: nose.y, radius: Self.headRadius))
        }
        guard !joints.isEmpty else { return nil }
        let root = position(.root), neck = position(.neck)
        let centre = root ?? neck ?? SIMD2(joints[0].u, joints[0].v)
        let size: Float = (root != nil && neck != nil) ? simd_distance(root!, neck!) : 0
        let face = Self.faceMap.compactMap { name, source, radius in
            position(name).map { DepthLiftJoint(source: source, u: $0.x, v: $0.y, radius: radius) }
        }
        return VisionPerson(joints: joints, centre: centre, size: size, face: face)
    }
}

/// Buffer position (normalised, origin top-left) and distance along the optical axis (metres).
struct VisionJoint3D {
    var source: Int
    var u: Float
    var v: Float
    var depth: Float
    /// 2 = seen in the image, 1 = from the 3D model only
    var confidence: UInt8 = 2
}

/// One person's 3D pose; only the image positions and optical-axis distances are used (`place`).
final class VisionBody3DDetector {
    private let request = VNDetectHumanBodyPose3DRequest()
    private(set) var lastError: String?
    /// Metres; measured by Vision or assumed (`lastHeightMeasured`).
    private(set) var lastHeight: Float = 0
    private(set) var lastHeightMeasured = false

    /// Vision's left / right are taken to be the person's own; to be confirmed on a device.
    private static let map: [(VNHumanBodyPose3DObservation.JointName, Int)] = [
        (.root, Int(L2K_SRC_PELVIS)), (.centerShoulder, Int(L2K_SRC_NECK)), (.centerHead, Int(L2K_SRC_HEAD)),
        (.leftShoulder, Int(L2K_SRC_SHOULDER_LEFT)), (.leftElbow, Int(L2K_SRC_ELBOW_LEFT)), (.leftWrist, Int(L2K_SRC_WRIST_LEFT)),
        (.rightShoulder, Int(L2K_SRC_SHOULDER_RIGHT)), (.rightElbow, Int(L2K_SRC_ELBOW_RIGHT)), (.rightWrist, Int(L2K_SRC_WRIST_RIGHT)),
        (.leftHip, Int(L2K_SRC_HIP_LEFT)), (.leftKnee, Int(L2K_SRC_KNEE_LEFT)), (.leftAnkle, Int(L2K_SRC_ANKLE_LEFT)),
        (.rightHip, Int(L2K_SRC_HIP_RIGHT)), (.rightKnee, Int(L2K_SRC_KNEE_RIGHT)), (.rightAnkle, Int(L2K_SRC_ANKLE_RIGHT)),
    ]

    func detect(in image: CVPixelBuffer, quadrant: Int32) -> [VisionJoint3D] {
        let handler = VNImageRequestHandler(cvPixelBuffer: image, orientation: VisionOrientation.orientation(forQuadrant: quadrant), options: [:])
        do {
            try handler.perform([request])
            lastError = nil
        } catch {
            lastError = error.localizedDescription
            return []
        }
        guard let observation = request.results?.first else { return [] }
        lastHeight = observation.bodyHeight
        lastHeightMeasured = observation.heightEstimation == .measured
        return Self.joints(of: observation, quadrant: quadrant)
    }

    static func joints(of observation: VNHumanBodyPose3DObservation, quadrant: Int32) -> [VisionJoint3D] {
        joints(of: observation) { VisionOrientation.bufferPoint(fromVision: $0, quadrant: quadrant) }
    }

    static func joints(of observation: VNHumanBodyPose3DObservation, bufferPoint: (CGPoint) -> (u: Float, v: Float)) -> [VisionJoint3D] {
        var joints: [VisionJoint3D] = []
        for (name, source) in Self.map {
            guard let point = try? observation.pointInImage(name),
                  let position = try? observation.cameraRelativePosition(name) else { continue }
            let depth = abs(position.columns.3.z)
            guard depth.isFinite, depth > 0.05 else { continue }
            let b = bufferPoint(point.location)
            joints.append(VisionJoint3D(source: source, u: b.u, v: b.v, depth: depth))
        }
        return joints
    }

    /// The focal length (pixels of a picture `height` high) Vision placed the body with; nil when the body spans too
    /// little. For checking that it used the intrinsics given.
    static func focalLength(of observation: VNHumanBodyPose3DObservation, pictureHeight height: Float) -> Float? {
        var xs: [Float] = [], ys: [Float] = []
        for name in observation.availableJointNames {
            guard let point = try? observation.pointInImage(name),
                  let position = try? observation.cameraRelativePosition(name) else { continue }
            let p = position.columns.3
            guard abs(p.z) > 0.05 else { continue }
            xs.append(p.y / p.z)
            ys.append(Float(point.location.y) * height)
        }
        guard xs.count >= 6 else { return nil }
        let n = Float(xs.count), mx = xs.reduce(0, +) / n, my = ys.reduce(0, +) / n
        var sxy: Float = 0, sxx: Float = 0
        for i in xs.indices {
            sxy += (xs[i] - mx) * (ys[i] - my)
            sxx += (xs[i] - mx) * (xs[i] - mx)
        }
        guard sxx > 0.01 else { return nil }
        return abs(sxy / sxx)
    }

    /// In source camera space (+x image right, +y image up, looking along -z).
    static func place(_ joints: [VisionJoint3D], camera: l2k_src_camera, into body: inout l2k_src_body) {
        for joint in joints {
            let x = (joint.u - camera.cxn) / camera.fxn * joint.depth
            let y = -(joint.v - camera.cyn) / camera.fyn * joint.depth
            body.set(joint.source, SIMD3(x, y, -joint.depth), confidence: joint.confidence)
        }
    }
}

/// A 3D pose from picture positions, bone lengths and, per bone, towards or away from the camera
/// (docs/reference/capture-sources.md "Limb depths").
enum VisionKinematics {
    /// (joint, parent), from the trunk outwards, rooted at the pelvis.
    static let tree: [(Int, Int)] = [
        (Int(L2K_SRC_NECK), Int(L2K_SRC_PELVIS)), (Int(L2K_SRC_HEAD), Int(L2K_SRC_NECK)),
        (Int(L2K_SRC_SHOULDER_LEFT), Int(L2K_SRC_NECK)), (Int(L2K_SRC_ELBOW_LEFT), Int(L2K_SRC_SHOULDER_LEFT)), (Int(L2K_SRC_WRIST_LEFT), Int(L2K_SRC_ELBOW_LEFT)),
        (Int(L2K_SRC_SHOULDER_RIGHT), Int(L2K_SRC_NECK)), (Int(L2K_SRC_ELBOW_RIGHT), Int(L2K_SRC_SHOULDER_RIGHT)), (Int(L2K_SRC_WRIST_RIGHT), Int(L2K_SRC_ELBOW_RIGHT)),
        (Int(L2K_SRC_HIP_LEFT), Int(L2K_SRC_PELVIS)), (Int(L2K_SRC_KNEE_LEFT), Int(L2K_SRC_HIP_LEFT)), (Int(L2K_SRC_ANKLE_LEFT), Int(L2K_SRC_KNEE_LEFT)),
        (Int(L2K_SRC_HIP_RIGHT), Int(L2K_SRC_PELVIS)), (Int(L2K_SRC_KNEE_RIGHT), Int(L2K_SRC_HIP_RIGHT)), (Int(L2K_SRC_ANKLE_RIGHT), Int(L2K_SRC_KNEE_RIGHT)),
    ]

    /// Camera-space point (x right, y up, looking along -z) of an image position at an optical-axis distance.
    static func point(u: Float, v: Float, depth: Float, camera: l2k_src_camera) -> SIMD3<Float> {
        SIMD3((u - camera.cxn) / camera.fxn * depth, -(v - camera.cyn) / camera.fyn * depth, -depth)
    }

    /// The child joint on the ray through (u, v), `length` from `parent`; `away` picks the farther solution. When
    /// the ray misses that sphere, or with `perpendicular`, the ray's nearest point to the parent.
    static func child(parent: SIMD3<Float>, u: Float, v: Float, length: Float, away: Bool, camera: l2k_src_camera,
                      perpendicular: Bool = false) -> SIMD3<Float> {
        let ray = simd_normalize(point(u: u, v: v, depth: 1, camera: camera))
        let along = simd_dot(ray, parent) // the foot of the perpendicular from the parent
        let discriminant = along * along - simd_length_squared(parent) + length * length
        let t = discriminant > 0 && !perpendicular ? along + (away ? 1 : -1) * discriminant.squareRoot() : along
        return ray * max(t, 0.05)
    }

    /// Whether, in a model pose, the child is on the far side of the foot of the perpendicular from its parent.
    static func isAway(parent: SIMD3<Float>, child: SIMD3<Float>) -> Bool {
        let ray = simd_normalize(child)
        return simd_length(child) > simd_dot(ray, parent)
    }

    enum Placement: Equatable {
        /// On its ray at the bone's length: the far or the near solution (`away`).
        case length
        /// The foot of the perpendicular: the bone square to its ray, its length not kept.
        case perpendicular
        /// At the parent's distance from the camera: the bone parallel to the picture, its length not kept.
        case planar
        /// Planar, unless the picture shows the bone shorter than this fraction of its length: then `.length`.
        case planarUnlessShort(Float)
    }

    /// Re-place `joints` (u, v kept): the root keeps its depth, every other joint is placed from its parent by
    /// `placement`. A joint without a placed parent or a length keeps its depth.
    static func lift(_ joints: [VisionJoint3D], lengths: [Int: Float], away: [Int: Bool], camera: l2k_src_camera,
                     placement: [Int: Placement] = [:]) -> [VisionJoint3D] {
        var bySource = Dictionary(uniqueKeysWithValues: joints.map { ($0.source, $0) })
        var points: [Int: SIMD3<Float>] = [:]
        let root = bySource[Int(L2K_SRC_PELVIS)] != nil ? Int(L2K_SRC_PELVIS) : Int(L2K_SRC_NECK)
        guard let rootJoint = bySource[root] else { return joints }
        points[root] = point(u: rootJoint.u, v: rootJoint.v, depth: rootJoint.depth, camera: camera)
        var edges = tree
        if root == Int(L2K_SRC_NECK) { edges.removeFirst() } // no pelvis: the neck is the root
        for (joint, parent) in edges {
            guard var j = bySource[joint] else { continue }
            if let p = points[parent], let length = lengths[joint] {
                let onRay = { child(parent: p, u: j.u, v: j.v, length: length, away: away[joint] ?? false, camera: camera,
                                    perpendicular: placement[joint] == .perpendicular) }
                let flat = point(u: j.u, v: j.v, depth: -p.z, camera: camera)
                let c: SIMD3<Float>
                switch placement[joint] ?? .length {
                case .length, .perpendicular: c = onRay()
                case .planar: c = flat
                case .planarUnlessShort(let ratio): c = simd_distance(flat, p) < ratio * length ? onRay() : flat
                }
                j.depth = -c.z
                points[joint] = c
            } else {
                points[joint] = point(u: j.u, v: j.v, depth: j.depth, camera: camera)
            }
            bySource[joint] = j
        }
        return joints.map { bySource[$0.source] ?? $0 }
    }
}

/// Camera-only 3D pose that stays on the picture: image positions from Vision's 2D pose, distances from its 3D
/// pose (which can sit off the picture). A joint the 2D pose misses comes from the 3D model, reported estimated.
final class VisionHybridDetector {
    private var request2D = VNDetectHumanBodyPoseRequest()
    private var request3D = VNDetectHumanBodyPose3DRequest()
    private let detector2D = VisionBodyDetector()
    private let canvas = VisionCanvas()
    private var wide: Bool?
    /// Give Vision the camera's intrinsics (true distances); off: Vision assumes its own camera.
    var givesIntrinsics = true
    /// The last picture Vision got; with a body, the focal length it used against the one given (pixels).
    private(set) var lastLayout: VisionCanvasLayout?
    private(set) var lastFocalUsed: Float?, lastFocalGiven: Float = 0
    private(set) var lastDrawMs = 0.0
    private(set) var lastError: String?
    private(set) var lastHeight: Float = 0
    private(set) var lastHeightMeasured = false
    private(set) var lastSeen = 0, lastModelOnly = 0
    private(set) var lastSeenSources = Set<Int>()

    private static let hierarchy: [(Int, Int)] = [
        (Int(L2K_SRC_NECK), Int(L2K_SRC_PELVIS)), (Int(L2K_SRC_HEAD), Int(L2K_SRC_NECK)),
        (Int(L2K_SRC_SHOULDER_LEFT), Int(L2K_SRC_NECK)), (Int(L2K_SRC_ELBOW_LEFT), Int(L2K_SRC_SHOULDER_LEFT)), (Int(L2K_SRC_WRIST_LEFT), Int(L2K_SRC_ELBOW_LEFT)),
        (Int(L2K_SRC_SHOULDER_RIGHT), Int(L2K_SRC_NECK)), (Int(L2K_SRC_ELBOW_RIGHT), Int(L2K_SRC_SHOULDER_RIGHT)), (Int(L2K_SRC_WRIST_RIGHT), Int(L2K_SRC_ELBOW_RIGHT)),
        (Int(L2K_SRC_HIP_LEFT), Int(L2K_SRC_PELVIS)), (Int(L2K_SRC_KNEE_LEFT), Int(L2K_SRC_HIP_LEFT)), (Int(L2K_SRC_ANKLE_LEFT), Int(L2K_SRC_KNEE_LEFT)),
        (Int(L2K_SRC_HIP_RIGHT), Int(L2K_SRC_PELVIS)), (Int(L2K_SRC_KNEE_RIGHT), Int(L2K_SRC_HIP_RIGHT)), (Int(L2K_SRC_ANKLE_RIGHT), Int(L2K_SRC_KNEE_RIGHT)),
        (Int(L2K_SRC_PELVIS), Int(L2K_SRC_NECK)),
    ]

    /// Metres, keyed by the child joint; averaged over time from the 3D model.
    private var boneLengths: [Int: Float] = [:]

    /// How limb depths are chosen (docs/reference/capture-sources.md "Limb depths"): `adaptive` by default, `model` as
    /// the 3D model leans each bone; the others are alternatives measured on the bench.
    enum DepthRule { case model, inverted, perpendicular, prior, planar, adaptive }
    var depthRule = DepthRule.adaptive
    var armForeshortening: Float = 0.8, legForeshortening: Float = 0.75
    /// Bone lengths from the 3D model, or from the picture's own spans (default).
    enum LengthSource { case model, picture }
    var lengthSource = LengthSource.picture
    private var pictureLengths: [Int: Float] = [:]

    /// Vision's results for one picture, kept apart from `combine` so that a recorded one can be combined again.
    struct Observation {
        var model: [VisionJoint3D]
        var people: [VisionPerson]
    }

    func detect(in image: CVPixelBuffer, quadrant: Int32, camera: l2k_src_camera) -> [VisionJoint3D] {
        guard let observation = observe(image, quadrant: quadrant, camera: camera) else { return [] }
        return combine(observation, camera: camera)
    }

    func observe(_ image: CVPixelBuffer, quadrant: Int32, camera: l2k_src_camera) -> Observation? {
        // Vision sees an upright picture of a fixed size, never the camera buffer (VisionCanvas.swift).
        let drawStart = ProcessInfo.processInfo.systemUptime
        guard let (picture, layout) = canvas.draw(image, quadrant: quadrant) else {
            lastError = "the picture for Vision could not be made"
            return nil
        }
        lastDrawMs = (ProcessInfo.processInfo.systemUptime - drawStart) * 1000
        lastLayout = layout
        if wide != layout.isWide {
            // A request keeps the shape of the first picture it saw: a new shape needs new requests.
            if wide != nil {
                request2D = VNDetectHumanBodyPoseRequest()
                request3D = VNDetectHumanBodyPose3DRequest()
            }
            wide = layout.isWide
        }
        var options: [VNImageOption: Any] = [:]
        var k = layout.intrinsics(of: camera)
        lastFocalGiven = k.columns.1.y
        if givesIntrinsics {
            options[.cameraIntrinsics] = Data(bytes: &k, count: MemoryLayout<matrix_float3x3>.size) as CFData
        }
        let handler = VNImageRequestHandler(cvPixelBuffer: picture, orientation: .up, options: options)
        do {
            try handler.perform([request2D, request3D])
            lastError = nil
        } catch {
            lastError = error.localizedDescription
            return nil
        }
        lastFocalUsed = nil
        guard let observation = request3D.results?.first else { return nil }
        lastHeight = observation.bodyHeight
        lastHeightMeasured = observation.heightEstimation == .measured
        lastFocalUsed = VisionBody3DDetector.focalLength(of: observation, pictureHeight: Float(layout.height))
        let model = VisionBody3DDetector.joints(of: observation, bufferPoint: layout.bufferPoint(fromVision:))
        let people = (request2D.results ?? []).compactMap { detector2D.person(from: $0, bufferPoint: layout.bufferPoint(fromVision:)) }
        return Observation(model: model, people: people)
    }

    /// Positions from the 2D pose, depths from the bone lengths and the 3D model; updates the bone lengths.
    func combine(_ observation: Observation, camera: l2k_src_camera) -> [VisionJoint3D] {
        let model = observation.model
        guard !model.isEmpty else { return [] }
        let depth = Dictionary(uniqueKeysWithValues: model.map { ($0.source, $0.depth) })
        let modelRoot = model.first { $0.source == Int(L2K_SRC_PELVIS) } ?? model[0]

        // The 2D person that is the 3D request's person: the one whose centre is nearest to the model's root.
        let people = observation.people
        let person = people.min { simd_distance($0.centre, SIMD2(modelRoot.u, modelRoot.v)) < simd_distance($1.centre, SIMD2(modelRoot.u, modelRoot.v)) }
        var joints: [VisionJoint3D] = []
        var seen = Set<Int>()
        var face: [DepthLiftJoint] = []
        if let person, simd_distance(person.centre, SIMD2(modelRoot.u, modelRoot.v)) < 0.25 {
            face = person.face
            for joint in person.joints {
                guard let d = depth[joint.source] ?? depth[Int(L2K_SRC_PELVIS)] else { continue }
                joints.append(VisionJoint3D(source: joint.source, u: joint.u, v: joint.v, depth: d, confidence: 2))
                seen.insert(joint.source)
            }
        }
        lastSeen = joints.count
        lastSeenSources = seen
        // A joint the picture does not show keeps the model's offset from its parent, hung on the parent as placed,
        // so an unseen wrist follows the seen elbow.
        var placed = Dictionary(uniqueKeysWithValues: joints.map { ($0.source, $0) })
        let modelBySource = Dictionary(uniqueKeysWithValues: model.map { ($0.source, $0) })
        for (source, parent) in Self.hierarchy where placed[source] == nil {
            guard let m = modelBySource[source] else { continue }
            var joint = VisionJoint3D(source: source, u: m.u, v: m.v, depth: m.depth, confidence: 1)
            if let p = placed[parent], let mp = modelBySource[parent] {
                joint.u = p.u + (m.u - mp.u)
                joint.v = p.v + (m.v - mp.v)
            }
            placed[source] = joint
            joints.append(joint)
        }
        lastModelOnly = joints.count - lastSeen

        var modelPoints: [Int: SIMD3<Float>] = [:]
        for m in model { modelPoints[m.source] = VisionKinematics.point(u: m.u, v: m.v, depth: m.depth, camera: camera) }
        var away: [Int: Bool] = [:]
        for (joint, parent) in VisionKinematics.tree {
            guard let c = modelPoints[joint], let p = modelPoints[parent] else { continue }
            let length = simd_distance(c, p)
            if length > 0.02, length < 1.2 {
                boneLengths[joint] = boneLengths[joint].map { $0 * 0.9 + length * 0.1 } ?? length
            }
            away[joint] = VisionKinematics.isAway(parent: p, child: c)
            if depthRule == .inverted { away[joint]?.toggle() }
        }
        let arms = Set([L2K_SRC_ELBOW_LEFT, L2K_SRC_WRIST_LEFT, L2K_SRC_ELBOW_RIGHT, L2K_SRC_WRIST_RIGHT].map { Int($0) })
        let legs = Set([L2K_SRC_KNEE_LEFT, L2K_SRC_ANKLE_LEFT, L2K_SRC_KNEE_RIGHT, L2K_SRC_ANKLE_RIGHT].map { Int($0) })
        let shins: Set<Int> = [Int(L2K_SRC_ANKLE_LEFT), Int(L2K_SRC_ANKLE_RIGHT)]
        var placement: [Int: VisionKinematics.Placement] = [:]
        switch depthRule {
        case .model, .inverted: break
        case .perpendicular: for (j, _) in VisionKinematics.tree { placement[j] = .perpendicular }
        case .planar: for j in arms.union(legs) { placement[j] = .planar }
        case .prior, .adaptive:
            for j in arms.union(legs) {
                away[j] = shins.contains(j)
                if depthRule == .adaptive { placement[j] = .planarUnlessShort(arms.contains(j) ? armForeshortening : legForeshortening) }
            }
        }
        // Bone lengths as the picture shows them (the 2D joints are not the model's): the 90th percentile over time of
        // the bone's span in the picture, both joints seen, at the parent's model distance.
        var lengths = boneLengths
        if lengthSource == .picture {
            let seenAt = Dictionary(uniqueKeysWithValues: joints.filter { $0.confidence == 2 }.map { ($0.source, $0) })
            for (joint, parent) in VisionKinematics.tree {
                guard let a = seenAt[joint], let b = seenAt[parent], let d = depth[parent], let model = boneLengths[joint] else { continue }
                let span = simd_distance(VisionKinematics.point(u: a.u, v: a.v, depth: d, camera: camera),
                                         VisionKinematics.point(u: b.u, v: b.v, depth: d, camera: camera))
                var l = pictureLengths[joint] ?? model
                let step = 0.01 * l
                l += span > l ? step * 0.9 : -step * 0.1
                pictureLengths[joint] = min(max(l, 0.5 * model), 1.6 * model)
            }
            for (j, l) in pictureLengths { lengths[j] = l }
        }
        let lifted = VisionKinematics.lift(joints, lengths: lengths, away: away, camera: camera, placement: placement)
        guard !face.isEmpty, let head = lifted.first(where: { $0.source == Int(L2K_SRC_HEAD) }) else { return lifted }
        return lifted + Self.placeFace(face, head: head, camera: camera)
    }

    /// Metres from the head centre on a typical head (docs/reference/coordinates.md §4b).
    static let faceDistance: [Int: Float] = [
        Int(L2K_SRC_NOSE): 0.087, Int(L2K_SRC_EYE_LEFT): 0.087, Int(L2K_SRC_EYE_RIGHT): 0.087,
        Int(L2K_SRC_EAR_LEFT): 0.076, Int(L2K_SRC_EAR_RIGHT): 0.076,
    ]

    /// Face points without depth: each on its ray at its distance from the head centre, nose and eyes on the camera's
    /// side, ears at their ray's nearest point to the head centre.
    static func placeFace(_ face: [DepthLiftJoint], head: VisionJoint3D, camera: l2k_src_camera) -> [VisionJoint3D] {
        let centre = VisionKinematics.point(u: head.u, v: head.v, depth: head.depth, camera: camera)
        let ears: Set<Int> = [Int(L2K_SRC_EAR_LEFT), Int(L2K_SRC_EAR_RIGHT)]
        return face.map { point in
            let p = VisionKinematics.child(parent: centre, u: point.u, v: point.v, length: faceDistance[point.source] ?? 0.087,
                                           away: false, camera: camera, perpendicular: ears.contains(point.source))
            return VisionJoint3D(source: point.source, u: point.u, v: point.v, depth: -p.z, confidence: 2)
        }
    }
}

/// Person mask of a camera buffer (OneComponent8, buffer coordinates), where ARKit gives none with depth.
final class VisionPersonMask {
    private let request: VNGeneratePersonSegmentationRequest = {
        let request = VNGeneratePersonSegmentationRequest()
        request.qualityLevel = .fast
        request.outputPixelFormat = kCVPixelFormatType_OneComponent8
        return request
    }()
    private(set) var lastError: String?

    func mask(of image: CVPixelBuffer) -> CVPixelBuffer? {
        // Always in buffer orientation, so the mask stays registered to the depth map and the colour image.
        let handler = VNImageRequestHandler(cvPixelBuffer: image, orientation: .up, options: [:])
        do {
            try handler.perform([request])
            lastError = nil
            return request.results?.first?.pixelBuffer
        } catch {
            lastError = error.localizedDescription
            return nil
        }
    }
}

/// Stable ids across frames: each detection goes to the nearest person of the last frame.
struct VisionPersonTracker {
    private var tracks: [(id: UInt32, centre: SIMD2<Float>)] = []
    private var nextID: UInt32 = 1
    /// Normalised image units: farther than this from everyone known is a new person.
    var maximumJump: Float = 0.25

    mutating func assign(_ people: [VisionPerson]) -> [UInt32] {
        var ids = [UInt32](repeating: 0, count: people.count)
        var free = tracks
        var pairs: [(distance: Float, person: Int, track: Int)] = []
        for (i, person) in people.enumerated() {
            for (j, track) in free.enumerated() {
                pairs.append((simd_distance(person.centre, track.centre), i, j))
            }
        }
        var usedTracks = Set<Int>()
        for pair in pairs.sorted(by: { $0.distance < $1.distance }) where pair.distance <= maximumJump {
            guard ids[pair.person] == 0, !usedTracks.contains(pair.track) else { continue }
            ids[pair.person] = free[pair.track].id
            usedTracks.insert(pair.track)
        }
        free.removeAll()
        for i in people.indices where ids[i] == 0 {
            ids[i] = nextID
            nextID = nextID == UInt32.max ? 1 : nextID + 1
        }
        tracks = zip(ids, people).map { (id: $0.0, centre: $0.1.centre) }
        return ids
    }
}

/// How often the picture showed each wrist and ankle over the last two seconds of frames.
struct JointSeenRate {
    private static let watched: [(Int, String)] = [
        (Int(L2K_SRC_WRIST_LEFT), "L wrist"), (Int(L2K_SRC_WRIST_RIGHT), "R wrist"),
        (Int(L2K_SRC_ANKLE_LEFT), "L ankle"), (Int(L2K_SRC_ANKLE_RIGHT), "R ankle"),
    ]
    private var history: [Set<Int>] = []
    var window = 60

    mutating func note(_ seen: Set<Int>) {
        history.append(seen)
        if history.count > window { history.removeFirst(history.count - window) }
    }

    var summary: String {
        guard !history.isEmpty else { return "Seen in the picture: no body yet" }
        return "Seen in the picture (last \(history.count) frames): " + Self.watched.map { source, name in
            "\(name) \(history.filter { $0.contains(source) }.count * 100 / history.count)%"
        }.joined(separator: ", ")
    }
}
