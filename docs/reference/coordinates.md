# The virtual Kinect

What the translation layer pretends to be: a Kinect v1 sensor standing where the iPhone or iPad
camera is. This document fixes the conventions; `shared/src/l2k_map.c` and `l2k_depth.c`
implement them and `shared/tests/test_l2k.c` checks them.

## 1. Principle

The layer behaves like a physical Kinect, not like an idealised one. If the phone is tilted, the
skeleton coordinates are tilted with it, the reported elevation angle says by how much, and the
floor plane says where the floor is — exactly what a tilted Kinect reports. The game then applies
whatever correction it applies to a real sensor (it reads the elevation angle and the floor
plane, see `docs/reference/games/dance-evolution.md`).

Only the roll is normalised: the phone may be mounted in either landscape or in portrait, and the
virtual Kinect is always upright.

## 2. Spaces

**Source camera space** (what capture sources report; this is ARKit's camera space): origin at
the camera, +x to the right of the sensor's native landscape image, +y up in that image, +z
towards the viewer — the camera looks along −z. Metres.

**Kinect skeleton space** (what the layer outputs): origin at the sensor, +z out of the sensor
towards the player, +y up, +x to the sensor's left. A player facing the sensor has their right
hand at +x. Right-handed, metres.

**Roll quadrant** `q`, from the direction of gravity in the source image
(`l2k_quadrant_from_up`): 0 = the image's up is up (native landscape), 1 = the image's right is
up, 2 = the image's down is up, 3 = the image's left is up. The app only changes `q` when the
device is clearly past the diagonal.

Source → Kinect (`l2k_camera_to_kinect`), with `z_k = −z` always:

| q | x_k | y_k |
|---|---|---|
| 0 | −x | +y |
| 1 | +y | +x |
| 2 | +x | −y |
| 3 | −y | −x |

## 3. Images

The virtual Kinect has one pinhole camera for both images:

- focal length **285.63 px at 320×240** — the constant the Kinect SDK headers use to project
  skeleton points into the depth image, so the game's own projection of a joint lands on the
  right pixel. Field of view 58.5° × 45.6°.
- images are **mirrored**, as Kinect images are: a point at +x (the player's right, when facing
  the sensor) is on the right of the image.
- depth is 320×240, colour is 640×480 from the same camera: depth pixel (x, y) and colour pixel
  (2x, 2y) show the same point.

Skeleton point → depth pixel (`l2k_skeleton_to_depth_pixel`):
`u = 160 + 285.63 · x / z`, `v = 120 − 285.63 · y / z`.

The phone's wide camera is expected to see more than this in landscape (roughly 65° × 51°; the
real figure comes from the camera intrinsics and has not been read on a device yet), so the
virtual image is a crop of the camera image. In portrait the camera's horizontal view is then
narrower than the Kinect's 58.5° and the left and right edges of the virtual image are empty.
**Mount the device in landscape.**

`l2k_virtual_to_source` maps a virtual pixel to the source image using the camera's intrinsics;
the depth image, the person mask and the colour image are all resampled through it, so they stay
registered.

Depth pixels: `depth_mm << 3 | player_index`. Depth outside 800…4000 mm is 0. Player index n
means skeleton slot n−1.

## 4. Skeleton

Capture sources report anatomical joints (`l2k_src_body`, 19 joints, hands and toes optional).
The mapper produces the 20 Kinect joints:

| Kinect joint | From |
|---|---|
| shoulder centre, head | neck base, head centre |
| shoulders, elbows, wrists, hips, knees, ankles | the same source joints |
| hip centre | pelvis + `hip_center_lift` × (neck − pelvis) |
| spine | pelvis + `spine_fraction` × (neck − pelvis) |
| hand | the source's palm joint, else wrist + `hand_extension` × (wrist − elbow), marked inferred |
| foot | the source's toe joint, else a point `foot_length` in front of the ankle, marked inferred |

Joint state: source confidence 2 → tracked, 1 → inferred. A joint the source does not give (0)
is reported **inferred**, at its last known offset from its parent joint, or on the parent if it
was never seen. A tracked skeleton therefore never carries a "not tracked" joint. The reason is
the game: Dance Evolution drops a player to the rest pose unless all 20 joint states are nonzero
(read from the DLL in the port, `docs/16` there). A body with a pelvis (or both hips) and a neck
is *tracked*; with less it is *position only*.

**Upper-body mode** (`l2k_map_params.upper_body`, the app's "Upper body only" switch, off by
default) is for a camera that sees the player from about the waist up:

- a body is tracked from its neck and both shoulders; a pelvis is not required — when the source
  has none it is placed straight below the neck, 1.4 × the shoulder width away;
- the legs are never taken from the source: the hips sit 0.26 × the shoulder width either side of
  the pelvis, the ankles 1.6 × the neck-to-pelvis length straight below them, the knees half way,
  all reported inferred;
- every frame carries the flag `L2K_FRAME_UPPER_BODY`, so a receiver can tell the legs are made
  up; there is no floor estimate.

The arms, head and shoulders are the player's own. Whatever the game judges on the legs (foot
targets, step notes, the leg part of a pose) is judged against that standing pose: the layer does
not fake leg movement, so those notes miss unless the dancer happens to stand the same way. The
three ratios are estimates.


**Dropouts and identity.** A camera-based source loses a body far more easily than a Kinect (one
missed detection is enough), and the game follows its player by tracking id — Danny observed that
a player who is lost and comes back is not accepted as the same player, and the game does not go
on. So the mapper owns the identities, not the source:

- the tracking ids it reports are its own (1, 2, …);
- a body missing for up to `hold_seconds` (0.5 s) is still reported in its slot, with its last
  skeleton and every joint inferred: a short gap is invisible to the game;
- after that the slot is empty, but with `keep_identity` (on by default; the app's "Keep the same
  player" switch) the slot and tracking id stay reserved, and the next body the source reports
  takes over the reserved identity nearest to where it stands. With it off the identity is dropped
  when the hold ends and a returning body gets a new id, as on a Kinect.

This is a deliberate departure from a real Kinect, which gives a re-entering player a new id.
What exactly the game does when its tracked id disappears has not been read from the DLL yet.

**Play area.** The game only takes a body as a player inside a box in front of the sensor —
1.80 to 3.20 m away, 1.25 m either side, hip 0 to 2 m above the floor it is told about, with 5 cm
of slack to be taken on and 20 cm to be kept (`docs/reference/games/dance-evolution.md` §7). A wide lens invites standing closer
than that. The game's judging does not use where the player stands, so with `fit_play_area` (the
app's "Fit me into the game's play area", on by default in the app, off in the library) the mapper
slides a tracked body that is outside the box horizontally to 10 cm inside its edge, joints and
`Position` together, and keeps the floor it reports consistent with the body (hip between 0.4 and
1.6 m above it) when there is no measured floor. A body already inside is not touched. The depth
and colour images are not changed, so in this case they no longer line up with the skeleton.

**Normalising for Dance Evolution.** The game places its world 2.5 m in front of the sensor: the
middle of the play-area box, and where its dancer stands; its two-player rule expects the players
0.61 m either side of that (`docs/reference/games/dance-evolution.md` §7). With `normalize` (the app's "Best position for Dance
Evolution", off by default) the mapper reports, whatever the room looks like:

- a level sensor: every joint is turned about the sensor so that up is the y axis, `up` is sent as
  (0, 1, 0) (elevation 0) and the floor plane as (0, 1, 0, sensor height). Heights above the floor
  are unchanged;
- each player on a standing point: one player at x = 0, z = 2.5 m; two players at x = −0.61 m and
  +0.61 m, each on the side they really stand on. The standing point follows the player's own
  position with a time constant of 2 s (`norm_follow_seconds`; 0 pins the hips), so a step or a
  lean is sent as it is and only the place in the room is removed. A player is never reported more
  than 0.5 m (`norm_reach`) from the standing point, hence never outside the play area;
- only `norm_players` (1 or 2) players, those whose identity is the oldest. Other bodies are not
  sent as skeletons (they are still in the depth image's player index).

It replaces the fit when on. `l2k_mapper.picture` keeps every skeleton as it was before the fit or
the normalising, for drawing over the camera picture. Not yet tried in the game: whether any judge
depends on where the player stands rather than on the pose is not read from the DLL.

**The game decides the play area (since 2026-11-26).** The box above and the 2.5 m standing point
are Dance Evolution's. DanceAround (`windows/vp4u`) takes a player whose spine base is 1.80–2.81 m
from the phone and within 0.9 m of its axis (its play area with windows/vp4u's default placement of
the phone, `docs/reference/games/dancearound.md` §5), and it takes one player, the nearest. DANZ BASE
(`windows/openni`) takes players 1.70–3.10 m away and within 0.8 m of the axis, and asks them to step
back nearer than 2.0 m (`docs/reference/games/danz-base.md` §4). The receiver says which game it
feeds by its CONFIG `consumer_kind` (5 = DanceAround, 6 = DANZ BASE, anything else = Dance Evolution;
`l2k_game_of_consumer`), and `l2k_map_params_set_game` sets the play area and the standing point to
match:

| | fit keeps the hips within | standing point | reach | players |
|---|---|---|---|---|
| Dance Evolution | 1.90–3.10 m, ±1.15 m | 2.5 m (two players ±0.61 m) | 0.5 m | 1 or 2 |
| DanceAround | 1.90–2.70 m, ±0.80 m | 2.3 m | 0.4 m | 1 |
| DANZ BASE | 2.10–3.00 m, ±0.70 m | 2.55 m (two players ±0.50 m) | 0.45 m | 1 or 2 |

The app does not have the DANZ BASE case yet (2026-12-24): it uses Dance Evolution's row for it.

The app follows the connected receiver (`L2KSession` sets `L2KPipeline.game`) and keeps the last
receiver's game while none is connected; `-l2kGame 1` starts it on DanceAround. If `phone_x` /
`phone_z` in windows/vp4u's `l2k.ini` move the phone, DanceAround's box moves with them and the app
does not know: the fit then keeps to the wrong box.

Quality bits: a joint beyond 97 % of the half field of view sets the matching clipped-edge bit.
Which side the SDK calls "left" and "right" is taken to be the image's left and right — not yet
checked against a real sensor.

**Floor plane** `(A, B, C, D)`: `(A, B, C)` is the up vector in skeleton space and `D` the
sensor's height above the floor. The height is estimated from the lowest tracked ankle or foot
joint; it follows a lower reading quickly and a higher one slowly, so a jump does not raise the
floor. `l2k_mapper_set_floor` replaces the estimate with a measured height.

**Elevation angle** (`l2k_elevation_degrees`): `asin(up.z)`, positive when the sensor looks
upwards.

## 4b. The 30-joint body

DanceAround's skeleton is Kinect v2's 25 joints and five face points (`docs/reference/protocol.md` §4b,
`l2k_body_frame`). The mapper makes it from the same frame as the Kinect v1 skeleton
(`l2k_mapper_body_frame`): same slots, ids, states, positions, fit, normalising and hold.

- Joints 0–19 are the skeleton's joints; the skeleton's shoulder centre is the body's spine shoulder.
- Ten more: the neck, both hand tips and thumbs, the nose, eyes and ears. A capture source may give
  the last nine (`L2K_SRC_NOSE` … `L2K_SRC_THUMB_RIGHT`); they are then sent with the source's
  confidence (2 tracked, 1 inferred). The Kinect v1 skeleton is the same with or without them.
- Whatever the source does not give is placed from the skeleton and reported **inferred**:

| Joint | From |
|---|---|
| neck | shoulder centre + 0.35 × (head − shoulder centre) |
| hand tip | hand + 1.2 × (hand − wrist) |
| thumb | wrist + 0.8 × (hand − wrist) + 3 cm forward |
| nose | head + 8.5 cm forward − 2 cm up |
| eyes | head + 7.5 cm forward + 3 cm up ± 3.2 cm sideways |
| ears | head ± 7.5 cm sideways − 1 cm forward |

  "Forward" is where the shoulders face (perpendicular to the level shoulder line), "sideways" the
  player's right. These are the Windows side's first estimates (they were `windows/vp4u/vp4u_map.cpp`'s),
  moved here so both ends use the same; not compared with VisionPose or a Kinect v2.
- A receiver given only SKELETON gets the same derived joints with `l2k_body_frame_from_skeleton`.
- The hold, the fit and the normalising move the ten joints with the skeleton; a held body's are
  reported inferred.

What the capture sources give:

| Source | Face | Hand tips, thumbs |
|---|---|---|
| LiDAR depth | Vision 2D nose, eyes, ears, lifted with the depth map (nose and ears on the surface, eyes 1 cm behind it) | placed |
| Ultra-wide, front camera | Vision 2D nose, eyes, ears, each on its own ray at a typical distance from the head centre as placed (nose and eyes 8.7 cm, on the camera's side; ears 7.6 cm, beside the head) | placed |
| Body tracking (ARKit) | ARKit's nose and eye joints, inferred unless ARKit tracks them | placed (ARKit's hand joints follow the forearm) |
| Synthetic figure | its own: the head turns ±20° from side to side, which only the face shows | its own |

Not measured: whether DanceAround uses the face or the hands for anything but drawing.

## 5. Smoothing

`l2k_smoother_apply` is the Holt double-exponential joint filter from Microsoft's skeletal joint
smoothing white paper, with the SDK's parameter names. It stands in for `NuiTransformSmooth`,
which the game calls on every frame with the SDK default parameters (0.5, 0.5, 0.5, 0.05, 0.04).
Compared with the real DLL on 2026-11-10: the two agree to float precision
([games/dance-evolution/smoothing.md](games/dance-evolution/smoothing.md)).

## 6. Calibration (not done yet)

These numbers are first estimates, not measurements:

| Parameter | Default | Meaning |
|---|---|---|
| `hip_center_lift` | 0.10 | how far above the pelvis the Kinect puts the hip centre, as a fraction of the torso |
| `spine_fraction` | 0.30 | where the Kinect puts the spine joint along the torso |
| `hand_extension` | 0.30 | hand position past the wrist, as a fraction of the forearm |
| `foot_length`, `foot_drop` | 0.13 m, 0.06 m | foot joint relative to the ankle |
| head centre offset (ARKit source) | 0.09 m | from ARKit's head joint to the centre of the head |

To calibrate: record the same person in the same poses with a real Kinect v1 and with the app,
and fit the parameters. Until then the joints that depend on them are plausible but not matched.

## 7. Capture sources

How each capture source on the phone finds the body, with its measurements, is in
[capture-sources.md](capture-sources.md).
