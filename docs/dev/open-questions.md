# Open questions

What is not known yet, in one place. Each entry links to where it is discussed in full. When one
is settled, strike it through here with the date, and update the reference doc.

## Dance Evolution and DanceAround

- **Left and right.** Which side the Kinect SDK and VisionPose call "left" is taken to be the
  player's own left; Vision's left / right were checked on a picture to be the person's own. Not
  yet confirmed with a person in front of the phone in either game.
  ([coordinates.md §4](../reference/coordinates.md#4-skeleton), [dancearound.md §7](../reference/games/dancearound.md#7-open))
- **Joint placement constants.** `hip_center_lift`, `spine_fraction`, `hand_extension`, the foot
  and head offsets, and the ten extra joints of the 30-joint body are first estimates, never fitted
  against a real Kinect or VisionPose. ([coordinates.md §6](../reference/coordinates.md#6-calibration-not-done-yet))
- **The whole delay** from the player moving to the game's screen has not been measured.
- **With the app:** DanceAround has only run with `l2k_fake_sender`; not with the app, and not at
  60 frames a second in the game.

## Dance Evolution

From [dance-evolution.md §8](../reference/games/dance-evolution.md#8-open-points):

- What the game does with the depth and colour images on screen, and whether it needs depth
  outside the player.
- The quaternion the game applies to the joints, and how judging uses joint states.
- A second mode of `hid::Natal::Update` that plays recorded skeletons (demos, probably).
- **Sensor placement.** RESET ELEVATION ANGLE asks for +27°; the cabinet's Kinect mount angle is
  not confirmed. ([skeleton-panel.md](../reference/games/dance-evolution/skeleton-panel.md))
- What the game does when its tracked player's id disappears (the app keeps ids across dropouts
  instead).
- Whether any judge depends on where the player stands rather than the pose (matters for the
  app's "Best position").

## DanceAround

From [dancearound.md §7](../reference/games/dancearound.md#7-open):

- Whether a person stepping 0.5 m forward or back is lost, as the inferred origin predicts.
- The play video: nothing is recorded; what the game does when the file is missing.
- Recovery from error 11 / 12 with `no_sender=missing`.
- `vp4uPreboot`'s second and third arguments.
- Whether the game uses the face or hand joints for anything but drawing.

## DANZ BASE

From [danz-base.md §7](../reference/games/danz-base.md#7-open):

- **The game itself has not been run** on the new `OpenNI.dll`, only its sensor process
  (`XtionSystem.exe`) with the test sender; and nothing with the app.
- Where NITE puts the torso, neck, hands and feet compared with the Kinect joints. The torso matters
  most: every joint is judged relative to it.
- Whether the joints are steady enough without the smoothing the game asks for.
- Whether 1P and 2P keep their sides when two people cross.

## The app

- Tracking quality at 60 frames a second, and whether Vision keeps up on each device.
- The ultra-wide / front camera's focal length as Vision uses it on a device (385 px used against
  494 px given in one reading). ([capture-sources.md](../reference/capture-sources.md))
- ARKit body tracking ran on the test devices without a skeleton appearing; cause not found.
