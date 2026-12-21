# Capture sources

How the app turns the camera into a body, source by source. Coordinates and the Kinect conventions
the result is mapped into are in [coordinates.md](coordinates.md); the code is described in
[ios/README.md](../../ios/README.md).

## What ARKit allows

ARKit cannot give a body and the LiDAR depth in the same session. Read on an iPad Pro (M2) and an
iPhone 17 Pro on 2026-11-10 (the app's "This device" card):

- world tracking gives the LiDAR depth map and a person mask, **but not 2D body detection** with
  them;
- 3D body tracking is supported, **but with neither the depth map nor a person mask**.

So every source that wants a body together with depth finds the body itself, with Vision.

| Source (app name) | Class | Body from | Bodies | Depth image | State |
|---|---|---|---|---|---|
| LiDAR depth | `VisionDepthSource` | Vision 2D pose on ARKit's camera image, lifted with the LiDAR depth map | up to 2 | the LiDAR depth map; players from ARKit's person mask where it comes with scene depth, else Vision's | written 2026-11-10; coordinate handling tested on the Mac; **not yet run with a person on a device** |
| Ultra-wide | `UltraWideSource` | the rear ultra-wide camera alone (no ARKit, no LiDAR); Vision 2D + 3D pose; gravity from the motion sensors | 1 | none measured: Vision's person mask at the body's distance | ran on an iPhone 17 Pro at 30 fps with a body seen (1920×1440); accuracy not assessed |
| Front camera | `UltraWideSource(lens: .front)` | the widest camera on the screen's side, otherwise as the ultra-wide | 1 | as the ultra-wide | ran on an iPhone 17 Pro at 30 fps, 1280×1280, body seen, mounting check agreeing; not played with |
| Body tracking | `ARKitBodySource` | ARKit's model-based 3D skeleton | 1 | no depth map on these devices: drawn from the skeleton | ran on Danny's devices without a skeleton appearing; **cause not established** |
| Test figure | `SyntheticSource` (`l2k_synth_body`) | generated | 1–2 | drawn from the skeleton | working; used by the tests, the simulator and `l2k_fake_sender` |

## LiDAR depth

ARKit world tracking supplies the camera image, its intrinsics, gravity and the LiDAR depth map
(256×192); Vision finds everyone's 2D body joints in the image; each joint takes the depth the LiDAR
measured at its pixel. The result is a metric skeleton for up to two people, and the depth map with
the person mask becomes the Kinect depth + player index image.

Step by step:

1. **Rate.** ARKit delivers 60 camera frames a second; at most 30 are processed (more when a receiver
   asks for a higher rate). A frame already 150 ms old is skipped, so frames never queue up behind
   Vision.
2. **Orientation.** Vision is told how the device is rolled, so it sees people upright. Its points
   come back in the upright image and are turned into buffer coordinates (`VisionOrientation`,
   tested for all four rolls with a QR code drawn at a known place).
3. **2D pose.** Points Vision is less than 0.2 sure of are dropped. Vision has no "centre of the
   head": the head joint is placed between the ears when both show, else at the nose.
4. **Depth** (`DepthLift`). Each joint gets the median depth of the person pixels in a 5×5 window
   around it (where the mask has none there, the nearer quarter of the window: the body is in front
   of the room), plus a per-joint distance from the visible surface to the joint inside the body
   (estimates; see coordinates.md §6). The torso (pelvis, neck, shoulders, hips) says where the body
   is: a limb joint more than 1 m from that depth took the background or something in front, so it
   is held at the torso's depth and reported as estimated.
5. **People.** Each person keeps an id from frame to frame by nearest position
   (`VisionPersonTracker`; a detection more than 0.25 of the image from everyone known is a new
   person). The two largest are sent.
6. **Player index.** The person mask does not say who is who: with two players, each person pixel
   goes to the player whose body centre is nearest by image column. Without a mask the players are
   labelled by drawing their skeletons over the depth.

The person mask is ARKit's own where it can be had together with the depth map, else Vision's
(`-l2kVisionMask 1` forces Vision's). Exposures are limited to 1/120 s, as in the camera sources.

Consequences: the skeleton is metric and the depth image is real; a joint hidden behind the body
gets the depth of what hides it. Vision's left and right are taken to be the person's own: on a
picture of five dancers facing the viewer every "left" shoulder and hip is on the image's right
(`testVisionOnAPicture`). The app draws the left side orange and the right side blue so that this
can be checked at a glance on a device.

## Ultra-wide

The LiDAR covers only the normal wide camera's view, and ARKit offers only that camera (every world-
and body-tracking video format on the iPhone 17 Pro is the wide-angle camera). A wider view therefore
means doing without measured depth. The ultra-wide camera measured 105° × 73° at 1280×720, against
the Kinect's 58.5° × 45.6°, so a standing person fits from about a metre away.

**The whole view is used.** The capture format is the one that shows the most
(`L2KCameraView.widestFormat`): a 4:3 format reads the whole sensor (about 105° × 89°), the 16:9
ones cut the top and bottom off. Frames wider than 2048 px are left out when smaller ones exist —
30 photo-sized frames a second are more than the detector can take — and among the formats within
2 % of the largest view the smallest one at least 1280 px wide is taken. Distortion correction is
on (the ultra-wide lens bends straight lines; the maths assumes a pinhole picture); stabilisation,
zoom and Center Stage are off, because each of them crops or moves the picture away from where the
intrinsics say it is. On the iPhone 17 Pro the source runs at 1920×1440, and the frame's own
intrinsics give 95–103° × 79–86° (they move with the focus). The live diagnostics show what the
device really delivers ("Format …", "Field of view …"); `-l2kFormat 1280x720` forces a format for
troubleshooting.

**Short exposures.** The longest exposure is 1/120 s: a hand smeared across the frame is a hand the
detector loses. The camera raises its gain instead; a noisier picture costs the detector less than
blur.

**Joints.** Each joint's position in the image comes from Vision's 2D pose, which follows the body
closely; how far away it is comes from Vision's 3D pose. The 3D pose fits a whole-body model and was
seen sitting visibly off the body when the person was close, leaning or cut off (device snapshots,
iPhone 17 Pro, 2026-11-10), so only two things are taken from it: each joint's distance along the
optical axis and, per bone, whether it leans towards the camera or away. The 3D point is rebuilt with
the camera's own intrinsics (`VisionBody3DDetector.place`), so it does not depend on Vision's axis
conventions and lines up with the picture exactly. A joint the 2D pose does not see keeps the 3D
model's offset from its parent, hung on the parent as placed — an unseen wrist follows the seen elbow
instead of jumping to the model's own position — and is reported estimated.

**Depths.** Each joint is placed on its image ray at the bone's length from its parent
(`VisionKinematics`); of the two points that satisfy that, one nearer the camera and one farther,
the depth rule picks one (see "Limb depths"). The root (pelvis, or the neck without one) keeps the
model's distance. Tested on the Mac against a known body; not yet judged on a person.

**Scale.** Vision assumes a body height of 1.80 m when it cannot measure one, so distances are right
in proportion but only roughly in scale: a person 1.62 m tall is reported 11 % too far. The
diagnostics line "Body height … (measured / assumed)" says which. Dance Evolution judges the
directions of the limbs, not their size.

**Depth image.** There is no measured depth: the depth image is Vision's person mask placed at the
body's distance. The mask is made only when an image is wanted, after the skeleton has gone, and is
kept for two frames (the silhouette changes slowly compared with the pose).

**Face points** (for the 30-joint body): without depth, each face point is placed on its own ray, a
typical head's distance from the head centre (coordinates.md §4b) — the nose and eyes on the side
towards the camera (a face the 2D detector sees is turned towards it), an ear at the point of its ray
nearest the head centre (beside the head).

**The Kinect images** still have the Kinect's field of view: they show part of what the camera sees,
while the skeleton carries every joint (those outside the image set the clipped-edge bits). Which
part: see "Where the images look". The app's colour preview zooms out until the whole camera image
shows (`L2KCameraView.zoomToFit`) and frames the Kinect's own image with a dashed rectangle.

## Front camera

The same source on the camera of the screen's side, for a player in front of the device's own
screen. Of the cameras on that side, the one that shows the most is used. Its picture is taken
unmirrored, so it is a camera facing the player like any other and Vision's left / right stay the
person's own.

World up comes from the motion sensors in device axes (Core Motion: x to the right of the screen, y
to its top in portrait, z out of the screen):

| Camera | Looks along | Image x | Image y |
|---|---|---|---|
| rear | −z(device) | −y(device) | +x(device) |
| front (assumed) | +z(device) | −y(device) | −x(device) |

Because the front camera's mounting differs between devices (the front camera of one iPad is on a
short edge, of another on a long edge), the roll worked out from gravity is compared with the angle
the system gives for a level picture of that camera (`AVCaptureDevice.RotationCoordinator`). Only a
clearly rolled device is compared — not one lying flat, not one near a diagonal — and a disagreement
seen 15 frames in a row turns the assumed mounting by the missing quarter turns
(`L2KCameraMounting`). The rear camera's mounting is known, so for it the check only counts.

The system's angle is the turn the capture connection has to apply to the camera's own frames; the
frames delivered have already been turned by the connection's angle, so what is compared is the
difference (`L2KCameraView.remainingTurn`). On the iPhone 17 Pro's front camera the level angle is
0° in portrait and the connection's angle is 270°: the frames arrive lying on their side, as the
assumed mounting says (0.9.0 took the 0° alone and showed the picture a quarter turn off). The
diagnostics line "Camera mounting: …" shows the result.

## Body tracking

ARKit's own model-based 3D skeleton on the rear camera: one body, joints in metres, 60 frames a
second. The hands are left out on purpose — ARKit does not track the wrist's rotation, so the mapper
extends the forearm instead. ARKit's head joint is where the head pivots on the neck; the head
centre is placed 0.09 m from it (an estimate, to be calibrated on a device). Depth and person
segmentation are asked for only where the device says it supports them together with body tracking;
on the devices tried it supports neither. On Danny's devices no skeleton appeared; the cause is not
established.

## Test figure

The shared library's dancing figure (`l2k_synth_body`) and a generated 640×480 colour picture
(colour bars, a red mark in the top-left corner, a white bar sweeping across every two seconds). Its
camera is identical to the virtual Kinect's. It runs everywhere — simulator, macOS tests — and
exercises the whole pipeline and the wire protocol.

## The picture Vision gets

The camera-only sources never give Vision the camera buffer. They give it the buffer turned upright
for the device's roll and fitted, with black bars, into a fixed 720×1280 picture (1280×720 when the
upright image is wider than high), drawn by `VisionCanvas`; Vision's points are mapped back through
`VisionCanvasLayout`. Three reasons, all seen on 2026-11-11:

- Vision's 3D request crashed inside its own padding (`padImage` in AltruisticBodyPoseKit,
  EXC_BAD_ACCESS) on the front camera's square 1280×1280 frames as soon as a body was in view
  (iPhone 17 Pro, iOS 27.3). Its model takes 288×192 or 192×288 input.
- A 3D request that has seen a wide picture fails on a tall one and the other way round ("Invalid
  X-dimension 288/192" on macOS 27, where a new request works again). On the iPhone the app twice
  printed "E5RT … Surface Object's width does not match" and exited while the phone was being picked
  up; that is taken to be the same failure (not reproduced on purpose). New requests are made when
  the picture's shape changes, and the roll used for Vision only changes when the picture is clearly
  turned (a device lying flat keeps the roll it had).
- Without intrinsics Vision assumes a focal length of 0.76 × the picture's height (measured on macOS
  27 at five picture sizes; the same body's distance doubles when the focal length given doubles).
  With an ultra-wide camera every distance was therefore about twice too large. The picture's own
  intrinsics are now given (`VNImageOption.cameraIntrinsics`); on the Mac Vision then works with the
  focal length given to within 2 %. On the iPhone the one reading with a body (close, upper body only)
  was 385 px used against 494 px given — **not settled on a device**; the diagnostics line "Picture
  for Vision …" shows both. `-l2kVisionCamera 0` leaves the intrinsics out.

720×1280 and 1280×720 are the sizes Vision ran on for days before this, whatever the capture format.

## Limb depths

Measured with the Dance Evolution port's sensor bench (its `docs/47`): the port's dancer rendered
from a front camera (a known pose in every picture) and two videos of players, run through this
detector.

With the 3D model choosing towards / away for every bone (the rule before 0.9.4), the limbs' tilt
out of the picture plane came out with the wrong sign more often than not. Rendered dancer:

| | true | measured |
|---|---|---|
| forearms | −25° | +27° |
| thighs | −15° | +15° |
| shins | +16° | −24° |

Median errors 59° on the forearm, 42° on the shin. And the 2D detector's joints do not match the 3D
model's bone lengths (its thigh ~15 % shorter, its shin up to ~15 % longer), so a limb lying in the
picture plane was lifted out of it. The game compares the 3D directions of the arms and legs on 3/4
of its pose notes, so those notes failed.

The rule since 0.9.4 (`VisionHybridDetector.DepthRule.adaptive`, `LengthSource.picture`):

- **Bone lengths** are the 90th percentile over time of the bone's span in the picture (both joints
  seen, at the parent's model distance), not the model's lengths: the length the bone shows when it
  lies flat.
- **A limb bone** (upper arm, forearm, thigh, shin) lies parallel to the picture unless the picture
  shows it shorter than 0.8 (arms) / 0.75 (legs) of its length. A shortened upper arm, forearm or
  thigh is placed towards the camera, a shortened shin away from it (a player facing the screen
  reaches towards it; a knee bends backwards).
- The torso, shoulders and hips keep the model's choice.

Other rules measured on the bench and kept in the code: `inverted`, `perpendicular` (each bone
square to its ray), `prior` (adaptive's towards / away without the parallel case) and `planar`
(limbs always parallel to the picture).

Rendered dancer, median angle error per limb (two songs, two camera placements):

| | before 0.9.4 | since 0.9.4 |
|---|---|---|
| upper arm | 31–41° | 20–22° |
| forearm | 35–60° | 24–35° |
| thigh | 13–37° | 10–34° |
| shin | 30–43° | 9–23° |

In the game (bench), on two videos of players: pose notes 75 % → 100 %, shake ends 19–25 % → 78 %,
position notes unchanged. `-l2kDepthModel 1` (app) / `UltraWideSource.depthFromModel` returns to the
earlier rule. **Not yet run on a device.**

## Delay

What the game gets is late by the camera's own delay (exposure to the frame arriving in the app) plus
Vision's pose. Two things keep the rest out of the skeleton's way in the camera-only sources:

- **The skeleton goes first.** `L2KPipeline.skeletonFrame` makes the Kinect skeleton (well under a
  millisecond); `L2KSession` sends its packet and calls `onSkeleton` before any image exists. The
  person mask is made on demand (`L2KSourceFrame.makeSegmentation`, asked for by the depth image),
  then the depth and colour images, then their packets and `onFrame`. The packets and their order
  are unchanged; the skeleton only leaves earlier. A consumer that judges movement takes the skeleton
  from `onSkeleton` and the images from `onFrame`.
- **A 60 fps camera, 30 skeletons a second** (`UltraWideSource(captureRate: 60)`). The camera runs
  at 60 frames a second in its widest format that fast; the body is still detected 30 times a
  second, on every second frame (`L2KCameraView.usesFrame`, which also takes a frame that arrives a
  little early or late), so the game's smoothing sees the Kinect's rate. A frame of a 60 fps stream
  reaches the app sooner after its exposure.

A receiver that asks for more (CONFIG `rate`; DanceAround asks for 60) gets it: the session asks
the source for that rate (`L2KSource.requestFrameRate`) and the body is detected on every frame
Vision keeps up with; the images stay at 30 a second. With the camera at 30 the receiver gets 30,
and the app says so.

The fast format can show less (`UltraWideSource.fastCameraKeepsView`). The app turns the faster
camera on by itself only where it shows the same ("Faster camera", `-l2kFastCamera 0|1`):

| Camera | 30 fps | 60 fps |
|---|---|---|
| iPad Pro 11" (M2) front | 1920×1440, 107° × 91° | the same |
| iPhone 17 Pro front | 1280×1280, 84° × 84° | 1024×768, 84° × 68° |

## Where the images look

When the skeleton is sent as the camera sees it, the depth and colour images are the middle of the
camera picture at the Kinect's field of view. But the skeleton can be moved: the play-area fit slides
a player who stands too near or too far to the edge of the game's area, and "Best position" puts the
player at the game's standing point in front of a level sensor wherever they really stand. The images
then have to move with it. Before 0.9.2 they did not, and a player normalised to 2.5 m while standing
close to a wide camera was sent with a picture of their face (Danny, 2026-11-11, front camera).

So the images are framed on the skeleton that is sent (`L2KGameView`,
`L2KPipeline.imagesFollowSkeleton`, on by default, every source):

1. The joints of the sent skeleton and of the skeleton as the camera sees it are both projected into
   a 320×240 Kinect image.
2. The images are scaled by the ratio of how far the two sets of points spread around their centres,
   and shifted by the difference of the centres, inside the camera picture, until the player lies
   where the sent skeleton is.
3. The scale and shift are applied as another focal length and principal point of the source camera
   (`L2KGameView.camera`): the virtual-to-source mapping is affine, so this is exact.
4. The view is eased over a few frames, so that it does not shake with the joints, and returns to the
   plain view when nobody is tracked.

Depth values are not changed: a measured depth map still carries the real distances. The app's
preview frames the part the game gets with the dashed rectangle. `-l2kImagesFollow 0` switches the
framing off.

## Measurements

**iPhone 17 Pro, 2026-11-10.**

- ARKit: world tracking + LiDAR depth yes, + person mask yes, + 2D body no; 3D body tracking yes,
  but with neither depth nor mask. `sceneDepth` is nil while camera tracking is still "limited" (the
  first seconds, or a phone lying still) and appears once tracking is normal: 256×192, 100 % valid.
- LiDAR depth source: 60 ARKit frames/s, 30 processed, Vision 2D pose 10–20 ms.
- Ultra-wide source: 30 frames/s, Vision 3D pose 17 ms, 23 ms with the person mask.
- Vision's left / right are the person's own (`testVisionOnAPicture`, above).

**Delay, iPad Pro 11" (M2),** front camera 1920×1440 (107° × 91° at both rates), nobody dancing,
2026-11-22, from the app's "Timing" line:

| | picture old on arrival | Vision pose | skeleton handed on after the picture was taken |
|---|---|---|---|
| 30 fps, 0.9.2 order (mask first on every second frame) | 46–48 ms | 18–21 ms | 64–68 ms, +6–7 ms on every second frame |
| 30 fps, skeleton first | 46–48 ms | 18–21 ms | 64–68 ms |
| 60 fps, skeleton first | 28–32 ms | 17–23 ms | 44–52 ms |

iPhone 17 Pro front camera: 60 ms on arrival at 30 fps in 1280×1280 (measured 2026-11-11); its
60 fps format is 1024×768 with 84° × 68° instead of 84° × 84° — **not measured at 60 fps yet**.

**Not measured anywhere:** the whole chain to the game's screen.
