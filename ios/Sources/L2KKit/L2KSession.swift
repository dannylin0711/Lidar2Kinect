// One capture source → pipeline → a local consumer (`onFrame`) and the network sender.
import CoreImage
import Foundation
import L2KShared

public final class L2KSession {
    public let pipeline = L2KPipeline()
    public let sender = L2KSender()
    public let recorder = L2KRecorder()
    public private(set) var source: L2KSource?

    /// Every frame, on the source's queue. Keep the work short.
    public var onFrame: ((L2KFrame) -> Void)?
    /// As soon as the skeleton is known, before the images (nil here) and `onFrame`. On the source's queue.
    public var onSkeleton: ((L2KFrame) -> Void)?
    /// Wanted in `onFrame` even when the receiver does not ask for them.
    public var localWantsDepth = false
    public var localWantsColor = false
    public var localWantsDepthPreview = false
    /// Above 1: `L2KFrame.colorPreview` shows this many times the Kinect's view.
    public var localColorPreviewZoom: Float = 1
    /// `colorPreview` shows the whole camera image (replaces `localColorPreviewZoom`).
    public var localColorPreviewFitsCamera = false
    /// Frames a second when the receiver asks for none; an asked rate (up to 120) wins, images stay at 30 at most.
    public var outputRate: Double = L2K.defaultRate
    public var deviceName = "Lidar2Kinect"
    public var defaultJPEGQuality = 0.6

    /// Frames a second that carry the local-only images.
    public var localRate: Double = 15

    private var lastOutput: TimeInterval = 0
    private var lastLocal: TimeInterval = 0
    private var lastImages: TimeInterval = 0
    private var requestedRate: Double = 0
    private let settingsLock = NSLock()
    private var wantedColorEnabled = true

    /// Off: colour is not offered, so only the skeleton and depth leave the device. Thread-safe.
    public var colorEnabled: Bool {
        get { settingsLock.lock(); defer { settingsLock.unlock() }; return wantedColorEnabled }
        set {
            settingsLock.lock()
            wantedColorEnabled = newValue
            settingsLock.unlock()
            if let source { announce(source) }
        }
    }

    static func capabilities(providesImages: Bool, colorEnabled: Bool) -> UInt32 {
        var capabilities = L2K.streamSkeleton | L2K.streamBody | L2K.streamDepth
        if providesImages && colorEnabled { capabilities |= L2K.streamColor }
        return capabilities
    }

    private func announce(_ source: L2KSource) {
        sender.setIdentity(.init(name: deviceName,
                                 capabilities: Self.capabilities(providesImages: source.providesImages, colorEnabled: colorEnabled),
                                 maxTracked: UInt8(source.maxTracked), sourceKind: source.kind))
    }

    public init() {}

    public func start(_ source: L2KSource) throws {
        stop()
        self.source = source
        lastOutput = 0
        lastImages = 0
        requestedRate = 0
        announce(source)
        source.onFrame = { [weak self] frame in self?.handle(frame) }
        do {
            try source.start()
        } catch {
            source.onFrame = nil
            self.source = nil
            throw error
        }
    }

    public func stop() {
        source?.stop()
        source?.onFrame = nil
        source = nil
    }

    static func frameRate(asked: UInt8, otherwise: Double) -> Double {
        asked > 0 ? min(Double(asked), 120) : otherwise
    }

    private func handle(_ sourceFrame: L2KSourceFrame) {
        guard let source else { return }
        let wanted = sender.wanted
        // Kept while no receiver is there, so a short silence does not move the player.
        if wanted.streams != 0 { pipeline.game = L2KGame(consumerKind: wanted.consumerKind) }
        // 60 fps capture → every second frame, unless 60 is asked for.
        let rate = Self.frameRate(asked: wanted.streams != 0 ? wanted.rate : 0, otherwise: outputRate)
        if rate != requestedRate {
            requestedRate = rate
            source.requestFrameRate(rate)
        }
        let interval = 1.0 / rate
        if lastOutput > 0, sourceFrame.timestamp - lastOutput < interval * 0.75 { return }
        lastOutput = sourceFrame.timestamp

        recorder.append(sourceFrame.image, timestamp: sourceFrame.timestamp, extra: [
            "up": [sourceFrame.upCamera.x, sourceFrame.upCamera.y, sourceFrame.upCamera.z],
            "quadrant": Int(l2k_quadrant_from_up(sourceFrame.upCamera.x, sourceFrame.upCamera.y)),
            "camera": [sourceFrame.camera.fxn, sourceFrame.camera.fyn, sourceFrame.camera.cxn, sourceFrame.camera.cyn],
        ])
        let imagesDue = lastImages == 0 || sourceFrame.timestamp - lastImages >= (1 / L2K.defaultRate) * 0.75
        if imagesDue { lastImages = sourceFrame.timestamp }
        let sendDepth = imagesDue && wanted.streams & L2K.streamDepth != 0
        let sendColor = imagesDue && wanted.streams & L2K.streamColor != 0 && colorEnabled
        let localDue = sourceFrame.timestamp - lastLocal >= (1 / localRate) * 0.9
        if localDue { lastLocal = sourceFrame.timestamp }
        // The skeleton first, before any image is made (docs/reference/capture-sources.md "Delay").
        var frame = pipeline.skeletonFrame(sourceFrame, kind: source.kind)
        frame.forLocal = localDue
        if wanted.streams != 0 { sender.send(skeleton: frame.skeleton, body: wanted.streams & L2K.streamBody != 0 ? frame.body : nil) }
        onSkeleton?(frame)
        pipeline.addImages(to: &frame, from: sourceFrame,
                           wantDepth: sendDepth || (localWantsDepth && localDue),
                           wantColor: sendColor || (localWantsColor && localDue),
                           playersOnly: wanted.depthMode == UInt8(L2K_DEPTH_MODE_PLAYERS),
                           wantDepthPreview: localWantsDepthPreview && localDue,
                           colorPreviewZoom: (localWantsColor && localDue) ? localColorPreviewZoom : 1,
                           colorPreviewFit: localWantsColor && localDue && localColorPreviewFitsCamera)
        if wanted.streams != 0, sendDepth || sendColor {
            var jpeg: Data?
            if sendColor, let color = frame.color {
                let quality = wanted.quality == 0 ? defaultJPEGQuality : Double(min(wanted.quality, 100)) / 100
                jpeg = pipeline.jpeg(color, quality: quality)
            }
            sender.sendImages(of: frame.skeleton, depth: sendDepth ? frame.depth : nil, jpeg: jpeg)
        }
        onFrame?(frame)
    }
}
