# ios/ — the Apple side

The Swift library `L2KKit` (capture, the Kinect pipeline, the network sender and receiver) and the
universal iOS / iPadOS app built on it. The portable C library in `../shared` does the Kinect
translation itself; `L2KKit` feeds it and moves its packets.

```
ios/
  Sources/L2KKit/     the library (Swift package target, see ../Package.swift)
  Tests/L2KKitTests/  swift test
  App/                the Lidar2Kinect app (SwiftUI)
  Config/             build settings; Signing.xcconfig (not in git) holds the team for device builds
  project.yml         xcodegen spec → Lidar2Kinect.xcodeproj (both in git)
```

## How a frame flows

```
 capture source                L2KSession                                      out
┌───────────────────┐ onFrame ┌────────────────────────────────────────────┐
│ VisionDepthSource │────────▶│ thin to the asked rate                     │
│ UltraWideSource   │ L2K-    │ L2KPipeline.skeletonFrame ──────────────────┼──▶ L2KSender.send(skeleton:)
│ ARKitBodySource   │ Source- │   (shared C mapper: skeleton, 30-joint body)│──▶ onSkeleton (local consumer)
│ SyntheticSource   │ Frame   │ L2KPipeline.addImages                       │
└───────────────────┘         │   (depth + player index, colour, previews)  │──▶ L2KSender.sendImages
                              │                                            │──▶ onFrame (app preview, game port)
                              └────────────────────────────────────────────┘
```

1. A **source** turns one camera frame into an `L2KSourceFrame`: bodies in its own camera space
   (metres), world up, the camera's pinhole model, and the image, depth map and person mask it has.
   It calls `onFrame` on its own queue.
2. **`L2KSession`** reads what the receiver asked for (`L2KSender.wanted`: streams, rate, game),
   drops frames above that rate, and asks the source for the rate (`requestFrameRate`).
3. **`L2KPipeline.skeletonFrame`** runs the shared mapper: Kinect skeleton, 30-joint body, play-area
   fit or normalising, identity hold. The session sends it and calls `onSkeleton` at once.
4. **`L2KPipeline.addImages`** makes the 320×240 depth + player index image and the 640×480 colour
   image (at most 30 a second, framed on the sent skeleton by `L2KGameView`), and the local previews
   (15 a second). The session sends them and calls `onFrame`.

Everything from the source to `onFrame` runs on the source's queue. The app's `Previewer` builds
the preview picture on its own queue and hands it to the main queue; the network classes have their
own queues. Why the skeleton goes before the images: [capture-sources.md "Delay"](../docs/reference/capture-sources.md#delay).

A game port that reads the sensor in-process uses `L2KSession.onSkeleton` / `onFrame` without a
sender. One that takes its sensor from another device uses `L2KReceiver`, which turns the stream
back into `L2KFrame`s.

## Sources/L2KKit

| File | What is in it |
|---|---|
| `L2KSource.swift` | `L2KSourceFrame` (one capture instant) and the `L2KSource` protocol every source implements |
| `VisionDepthSource.swift` | "LiDAR depth": ARKit world tracking for image, gravity and LiDAR depth; Vision 2D pose; up to two people. Also `L2KDeviceSupport` (what ARKit offers on this device) |
| `UltraWideSource.swift` | "Ultra-wide" and "Front camera": one camera, no LiDAR, Vision 2D + 3D pose; capture format, exposure, 30 / 60 fps, mounting, diagnostics |
| `ARKitBodySource.swift` | "Body tracking": ARKit's 3D skeleton |
| `SyntheticSource.swift` | "Test figure": the shared library's dancing figure and a generated picture; used by tests and the simulator |
| `VisionPose.swift` | Everything Vision: roll ↔ orientation (`VisionOrientation`), 2D pose (`VisionBodyDetector`), 3D pose (`VisionBody3DDetector`), rebuilding a pose from bone lengths (`VisionKinematics`), the 2D + 3D combination and depth rules (`VisionHybridDetector`), person mask, person tracker, seen-rate counter |
| `VisionCanvas.swift` | The fixed-size upright picture Vision is given, and the mapping back to buffer coordinates |
| `DepthLift.swift` | Lifting 2D joints to 3D with a depth map (pure maths, tested on the Mac) |
| `CameraView.swift` | Choosing the widest capture format, the preview zoom that shows it all, which frames to detect on, the camera's mounting (`L2KCameraMounting`) |
| `L2KPipeline.swift` | `L2KFrame` and `L2KPipeline`: source frame → Kinect skeleton, body, depth and colour images, previews |
| `GameView.swift` | `L2KGameView`: which part of the camera picture the game's images show when the skeleton was moved |
| `KinectFrame.swift` | Swift conveniences over the C types: `KinectJoint`, `L2K` constants, `L2KGame` (which game a receiver feeds) |
| `L2KSession.swift` | One source → pipeline → local consumer and sender; rates and what to make when |
| `L2KSender.swift` | The L2K1 sender: HELLO / CONFIG handshake with one receiver over UDP, then its streams |
| `L2KReceiver.swift` | The L2K1 receiver, for a game port fed by another device |
| `L2KDiscovery.swift` | Finds receivers advertised with Bonjour (`_l2k._udp`) |
| `L2KRecorder.swift` | Records the camera to a movie for a few seconds, for troubleshooting on the Mac |

The wire protocol is [docs/reference/protocol.md](../docs/reference/protocol.md); spaces, units and
the Kinect conventions are [docs/reference/coordinates.md](../docs/reference/coordinates.md); how
each source works and what was measured is
[docs/reference/capture-sources.md](../docs/reference/capture-sources.md).

## App

| File | What is in it |
|---|---|
| `Lidar2KinectApp.swift` | Entry point; keeps the screen awake while the app runs |
| `SensorModel.swift` | `SensorModel`: owns the session, sender and discovery, the settings and the launch arguments. `LiveState`: what changes with every picture, kept apart so only the views that show it redraw 15 times a second (a whole-page redraw rebuilt the camera menu under the finger). `Previewer`: turns frames into preview pictures off the capture queue |
| `ContentView.swift` | The page: preview, Sensor card, Receiver card, live diagnostics, "This device" |
| `SensorPreview.swift` | The preview: the picture, the skeleton over it, the game's frame, the top view |

What the app looks like to a player: [docs/guide/the-app.md](../docs/guide/the-app.md).

## Which file for what

| To change … | Open |
|---|---|
| how a body is found in the picture | `VisionPose.swift` (and `VisionCanvas.swift` for what Vision is given) |
| how far away a joint is (camera only) | `VisionPose.swift`: `VisionHybridDetector.combine`, `VisionKinematics` |
| how far away a joint is (LiDAR) | `DepthLift.swift` |
| the camera format, frame rate, exposure | `UltraWideSource.swift`, `CameraView.swift` |
| what the game is told (joints, play area, identity) | the shared mapper (`../shared`); `L2KPipeline.swift` passes its settings |
| the depth or colour image | `L2KPipeline.swift`, `GameView.swift` |
| what is sent when | `L2KSession.swift`, `L2KSender.swift` |
| a switch or text in the app | `ContentView.swift`, `SensorModel.swift` |
| the preview drawing | `SensorPreview.swift`, `SensorModel.swift` (`Previewer`) |

## Launch arguments

The app reads these from its launch arguments (`-name value`) or its stored settings; a switch
changed in the app is stored under the same name.

| Argument | Effect |
|---|---|
| `-l2kSource lidar\|ultrawide\|front\|arkit\|synthetic` | the source to start with (default: the first camera source the device supports) |
| `-l2kHost <address>`, `-l2kPort <port>`, `-l2kAutoConnect 1` | the receiver, and connect at start |
| `-l2kPlayers <n>` | players of the test figure |
| `-l2kPreview depth` | start on the depth preview |
| `-l2kGame 1\|2` | assume DanceAround (1) or DANZ BASE (2) until a receiver says otherwise |
| `-l2kUpperBody 1`, `-l2kKeepPlayer 0`, `-l2kSendColor 0`, `-l2kFitArea 0`, `-l2kNormalize 1`, `-l2kNormalizePlayers 2` | the switches of the Sensor and Receiver cards |
| `-l2kFastCamera 0\|1` | the faster camera off / on |
| `-l2kImagesFollow 0` | the game's images are always the middle of the camera picture |
| `-l2kDepthModel 1` | limb depths as the 3D model leans them (the rule before 0.9.4) |
| `-l2kVisionCamera 0` | Vision assumes its own camera (distances about twice too large) |
| `-l2kVisionMask 1` | LiDAR source: Vision's person mask even where ARKit has one |
| `-l2kFormat 1280x720` | camera sources: this capture format instead of the widest |
| `-l2kLog 1` | print the status and diagnostics every two seconds, and the camera formats at start |
| `-l2kRecord <s>` | after 3 s, record that many seconds of camera to `Documents/l2k_record.mov` (+ `.json`) |
| `-l2kSnapshot 1` | every two seconds, write the preview with the skeleton to `Documents/l2k_snapshot.jpg` |
| `-l2kFakeSources 1` | simulator: list the camera choices (each runs the test figure) |
| `-l2kDumpJoints 1` | print ARKit's skeleton joint names, then carry on (works in the simulator) |

On a device, the console output is read with
`xcrun devicectl device process launch --console --device <device> dev.latowolf.lidar2kinect -l2kLog 1`.

## Building and testing

```sh
swift test                                  # L2KKit and the shared library, on the Mac
cd ios && xcodegen generate                 # only after editing project.yml
xcodebuild -project ios/Lidar2Kinect.xcodeproj -scheme Lidar2Kinect \
  -destination generic/platform=iOS CODE_SIGNING_ALLOWED=NO build
```

Device builds need `ios/Signing.xcconfig` (copy `Signing.xcconfig.example`). The simulator runs the
test figure; `-l2kSource synthetic -l2kHost 127.0.0.1 -l2kAutoConnect 1` streams it to
`build/shared/l2k_dump` on the same Mac. Two tests run Vision on a picture of a person and are skipped
without one: `L2K_TEST_IMAGE=/path/to/picture.png swift test`. More in
[docs/reference/building-and-testing.md](../docs/reference/building-and-testing.md).
