# Development log

Newest first. Each side adds its own entries; the Windows side also keeps `docs/dev/log-windows.md`.
Until 2026-12-21 this file was `docs/04-status.md`; older entries name the old paths in places
(rewritten where they were plain file references).

## 2026-12-25 — the app knows DANZ BASE (Apple side)

Branch `ios-danz-base`, from `windows-openni` (dea1924).

- **`L2KGame.danzBase`** (raw value 2, from consumer kind 6). It has the name "DANZ BASE" and takes
  one or two players. Its play area and standing points come from `l2k_map_params_set_game`, and
  `standingSpacing` is new, so the two-player text no longer has 0.61 m written into it.
  `-l2kGame 2` starts the app on DANZ BASE.
- **Texts:** the Receiver card says where to stand: 2.1–3.0 m, within 0.7 m, and 1P on the left. The
  fit switch and the Distance line say that DANZ BASE asks a player nearer than 2 m to step back,
  instead of saying it ignores them.
- **Tests:** `testGameChoosesThePlayArea` covers DANZ BASE's numbers, the fit (1.7 m, 1.0 m to the
  left → 2.10 m, −0.70 m) and two players under "Best position" (2.55 m, ±0.5 m, each on their own
  side). The DanceAround session test is now a helper used by two tests. The new
  `testDanzBaseReceiverGetsSkeletonsAtSixty` sets up a receiver that announces kind 6 and asks for
  skeleton, depth and colour at 60. It gets 60 skeletons, 30 depth and 30 colour images a second and
  no BODY, and two test figures swaying to 0.85 m are kept within ±0.70 m.
- **Verified (Mac):** `make -C shared test` 1475 checks, 0 failed, on `windows-openni` before any
  change and again after. `shared/` builds and passes with clang, ASan and UBSan, and needed no change.
  `swift test` went from 26 tests (2 skipped, 0 failures) to 27 tests (2 skipped, 0 failures). The iOS
  build succeeds (`xcodebuild`, generic iOS, unsigned).
- **Not verified:** the app against `windows/openni`, on a device, or in the game. Nothing has been
  played.

## 2026-12-24 — DANZ BASE: OpenNI.dll in place of the Xtion Pro Live (Windows side)

- **New: `windows/openni`**, a 32-bit `OpenNI.dll` for DANZ BASE (M-154FA). It exports the 398
  functions the game declares and answers NITE's skeleton calls itself. What the game asks of it:
  `docs/reference/games/danz-base.md`.
- **`shared/`:** `L2K_CONSUMER_OPENNI` = 6 and `L2K_GAME_DANZ_BASE` = 2 with its play area. No packet
  layout changed and the golden packets are the same.
- **`windows/`:** the part of `core/` without the Kinect is now its own library, `l2kw_base`, in the
  32-bit build too.
- **Verified (Windows):** x86 ctest 6/6 (new: `openni_map`, `openni_probe`), x64 ctest 4/4, no
  compiler warnings. The game's own `XtionSystem.exe`, run from a copy, tracks one and two test
  players through the DLL (details in `log-windows.md`).
- **Not verified:** `DanzBase.exe` and a song; the app; anything on the Mac. `swift test` and
  `make -C shared test` have to be run there because `shared/` changed.
- **For the Mac:** add DANZ BASE to `L2KGame` (`ios/CLAUDE.md`, item 5).

## 2026-12-21 (2) — ios/ comments trimmed, docs for people (Apple side)

Branch `docs-for-humans-ios` (commit 7cfe2d1), to be merged with the Windows side's
`docs-for-humans`. **No change to behaviour.**

- Comments in `ios/` go from 19.4 % to 11.7 % of the Swift characters (sources 21.6 → 12.7 %,
  tests 11.9 → 8.3 %). The explanation, history and measurements moved to the new
  `docs/reference/capture-sources.md` (the old docs/03 §7, rewritten for a reader),
  `ios/README.md` (code map, launch arguments) and `docs/guide/the-app.md` (the app for a player);
  `ios/CLAUDE.md` is now rules, links and the open Apple-side items. One doc comment that sat on
  the wrong property (`UltraWideSource.usesCameraIntrinsics`) now sits on the right one.
- **Verified (Mac):** no code change (every Swift file with comments stripped and whitespace
  normalised is identical to ff49fa0); `swift test` 26 tests, 2 skipped (need `L2K_TEST_IMAGE`),
  0 failures; the iOS build succeeds (`xcodebuild`, generic iOS, unsigned), before and after.
- **Not reached:** the 8–10 % target; what is left is 177 one-line API summaries with units,
  coordinate frames or the queue a call runs on.

## 2026-12-21 — documentation for people; comments moved into it (Windows side)

Danny: the source had too many comments, and `docs/` mixed what people read with what agents work
from. **No change to behaviour, to the protocol or to the golden packets.**

- **New layout** (`docs/README.md` has a map of every document): `docs/guide/` for players
  (how-it-works, setup, windows, the-app), `docs/reference/` for developers (code-map,
  building-and-testing, protocol, coordinates, capture-sources, games/…), `docs/dev/` for the
  people and agents working on it (working-here, open-questions, this log, log-windows,
  briefs/windows). `CHANGELOG.md` at the root; a README in `shared/`, `windows/`, `windows/vp4u/`
  (and `ios/`, from the Apple side) lists every file. Moves kept their history (`git mv`):
  00 → guide/how-it-works, 01 → reference/games/dance-evolution, 02 → reference/protocol,
  03 §1–6 → reference/coordinates (§7 → reference/capture-sources, written by the Apple side),
  04 → dev/log, `windows/STATUS.md` → dev/log-windows, `windows/AGENT_PROMPT.md` → dev/briefs/windows,
  `windows/docs/vp4u-interface.md` → reference/games/dancearound, the other `windows/docs/*` →
  reference/games/dance-evolution/ or guide/windows.
- **Comment rules** in `docs/dev/working-here.md` (and in short in `CLAUDE.md`): what a thing is,
  units and frame, a one-line reason; explanations, history and measurements in the docs.
- **Comments in `shared/` and `windows/`** shortened: file-header essays, the mapper's
  play-area / dropout / upper-body / normalising notes, tool and probe option lists, the
  smoothing-routine and D3D10Warp explanations moved into the docs (all were already there or
  were added). Every doc reference in the code points at the new paths; edited sources are ASCII.
  Comment share by characters (whitespace ignored): `shared/` + `windows/` 20 % → 15 %; the
  heaviest headers `l2k_map.h` 73 → 52 %, `l2k_depth.h` 70 → 59 %. What is left is mostly one
  line per field with its unit.
- **Verified (Windows):** a script compared every edited C / C++ file with the previous commit
  with comments and whitespace removed: identical. x86 build and ctest 4/4, x64 build and ctest
  4/4, `test_l2k` 1470 checks, no compiler warnings. Golden packets unchanged.
- `docs/reference/games/dancearound.md` §9 (new): what to check in a run with the app (the
  checklist that was in `ios/CLAUDE.md`). A comment in `l2k_map.c` pointed to the play area as
  docs/01 §8; it is §7.
- **After merging both sides (main 7b44ee4):** on the Mac, `make -C shared test` 1470 checks,
  0 failed (ASan and UBSan builds); `swift test` 26 tests, 2 skipped, 0 failures; the iOS build
  succeeds. On Windows, x86 and x64 ctest 4/4, no warnings; every relative link in the docs
  resolves.

## 2026-11-26 (3) — vp4u takes kind 5, rate 60, BODY (Windows side)

- `windows/vp4u` now sends `consumer_kind` 5 and CONFIG `rate` 60 and asks for SKELETON + BODY; each
  frame comes from its BODY, or from its SKELETON through `l2k_body_frame_from_skeleton` (no BODY
  offered, or the BODY lost). The core asks each consumer for its rate (Kinect side: 0) and decodes
  BODY. **No change to `shared/`.** Details: `docs/dev/log-windows.md`.
- Verified on Windows: `shared/` builds with MSVC x86 and x64, `test_l2k` 1470 checks on both; with
  `l2k_fake_sender`, 60.0 pose frames/s from BODY (and from SKELETON with `body=0`), all 30 joints,
  every frame in the play area; x86 ctest 4/4, x64 ctest 4/4. Not yet in the game at 60, not with
  the app.

## 2026-11-26 (2) — DanceAround on the Apple side: its game, 60 frames a second, 30 joints; app 0.10.0 (Apple side)

Danny: "let's finish the l2k of the dar support on ios" — asks 2–4 of `ios/CLAUDE.md`. **`shared/` and the
protocol change, by additions only** (version stays 1; old receivers and old apps are unaffected; the existing
golden packets are byte-for-byte the same, `body.bin` is new). Layout as the Windows side proposed it.

- **`consumer_kind` 5 = `L2K_CONSUMER_VP4U`.** `l2k_game_of_consumer` / `l2k_map_params_set_game`: kind 5 is
  DanceAround, every other kind Dance Evolution (so today's vp4u, which sends 0, still gets Dance Evolution's).
  DanceAround's fit keeps the hips at 1.90–2.70 m and ±0.80 m (its play area 1.80–2.81 m, ±0.9 m, with vp4u's
  default phone placement), "Best position" puts one player at 2.3 m (reach 0.4 m), and only one player is sent
  when normalising. The app follows the connected receiver (`L2KPipeline.game`, set by `L2KSession`; sticky while
  none is connected; `-l2kGame 1` to start on DanceAround): its texts, the "Best position for …" switch and the
  distance warnings name the game and its numbers; the DanceAround placement text is shown for it. docs/reference/coordinates.md §4.
- **CONFIG `rate`** (byte 43, reserved and 0 until now): skeleton / body frames a second wanted, 0 = 30. The
  session asks the source for it (`L2KSource.requestFrameRate`): the ultra-wide and front cameras detect on every
  frame of a 60 fps camera (only with "Faster camera" on; else 30, and the app says the receiver asked for more),
  the LiDAR source processes up to 60 ARKit frames, ARKit body tracking passes its 60, the test figure follows.
  Depth and colour stay at 30 a second at most. docs/reference/protocol.md §3.
- **BODY packet (0x13), stream bit 0x8:** the 30 joints of vp4u (Kinect v2's 25 + nose, eyes, ears), same
  header, space and slots as SKELETON, 412 bytes per tracked body (two fit a datagram; a third is sent as
  position only). `l2k_encode_body` / `l2k_decode_body`, `l2k_body_frame`. docs/reference/protocol.md §4b.
- **The ten extra joints** (`l2k_mapper_body_frame`): source joints `L2K_SRC_NOSE` … `L2K_SRC_THUMB_RIGHT`
  (`L2K_SRC_JOINT_COUNT` 19 → 28; the skeleton is built from the first 19, `L2K_SRC_SKELETON_COUNT`, and is
  unchanged by the others); what a source does not give is placed from the skeleton with the Windows side's
  formulas, moved into `shared/` (`l2k_body_frame_from_skeleton` for a receiver given only SKELETON). Moved with
  the skeleton by the hold, the fit and the normalising. Face from Vision 2D in the LiDAR source (lifted with the
  depth map) and in the camera-only sources (on their rays around the placed head:
  `VisionHybridDetector.placeFace`); ARKit's nose and eyes; hand tips and thumbs are placed everywhere (no source
  tracks them). The synthetic figure has its own face (its head turns ±20°) and hands. docs/reference/coordinates.md §4b.
- Tools: `l2k_fake_sender` announces BODY, sends it when asked and follows the receiver's rate;
  `l2k_dump -s 9 -r 60 -k 5` asks like vp4u will and prints the first body.
- **Verified (Mac):** `make -C shared test` 1470 checks (new: CONFIG rate byte, BODY packet and golden, games,
  body mapping through fit / normalising / hold, two players in one BODY datagram); `swift test` 26 tests (new:
  a vp4u-like receiver gets 59 skeletons, 59 bodies and 29 depth images a second from the test figure and
  DanceAround's play area is chosen; the rate rule; the game's play area through the pipeline; face placement),
  the two picture tests with a frame of the Dance Evolution port's reference video (face points 7–8 cm in front of
  the head, ears beside it); `l2k_fake_sender` ↔ `l2k_dump` over loopback: 60 skeleton and 60 body frames a
  second; the app builds for iOS (0.10.0 build 18, Xcode project regenerated).
- **Not verified:** anything on a device (whether Vision keeps up with 60 a second, and the face points on a
  person); anything in DanceAround — **the Windows side has to adopt it first** (kind 5, rate 60, ask for BODY;
  `docs/dev/briefs/windows.md` "DanceAround: what the Apple side added"). Until then DanceAround keeps getting what it
  got: SKELETON at 30, Dance Evolution's play area. Not built with MSVC.

## 2026-11-26 — second game: DanceAround (Windows side)

Details: `docs/dev/log-windows.md`, `docs/reference/games/dancearound.md`, `windows/vp4u/README.md`.

- DanceAround (Konami, UDN) tracks the player with two RealSense cameras and VisionPose, behind
  one native plugin, `VisionPoseWrapper.dll` (vp4u API 210). `windows/vp4u` replaces it, fed by
  the existing L2K1 stream: 64-bit, its own CMake project.
- Phase 1 uses the stream as it is: the Kinect v1 skeleton is levelled with `up`, placed in the
  game's coordinates using the floor plane, and its 20 joints extended to the game's 30.
  **No change to `shared/` or `ios/`; golden packets unchanged.**
- **In the game with `l2k_fake_sender`** (spice2x, RTX 4070 Ti): the game's player calibration
  measures the figure mid play area; two songs played to the result screen, 30 pose frames/s with
  one body throughout. Game-side fixes on the way: the stereo-calibration file the game requires,
  written into its VFS through `kamunity.dll`; a crash in the game's video playback worked around
  by pinning `D3D10Warp.dll` (`docs/reference/games/dancearound.md` §4, §6b). Not run with the app.
- Rebased onto app 0.9.4: x86 ctest 4/4, x64 ctest 3/3, `test_l2k` 1136 checks on both.
- **For the Apple side:** `ios/CLAUDE.md` (new) — what DanceAround relies on, how the app's Dance
  Evolution fit / normalising options affect it, and the asks: a run with the app, a
  `consumer_kind` for vp4u (to pick DanceAround's play area), 60 fps per receiver, a 30-joint body
  stream. All additions, no packet change yet — a decision for both sides.

## 2026-11-10 — Windows side working in the game (Windows side)

Details and measurements: `docs/dev/log-windows.md`.

- `shared/` builds with MSVC x86 without changes or warnings; 732 checks pass, golden packets
  match; `l2k_dump` ↔ `l2k_fake_sender` run over loopback at 30 fps. **No change to `shared/`.**
- 2b `Kinect10.dll` (all 26 exports at the real ordinals) and 2a spice2x hook built on one core.
  Probe (game's call pattern, imports by ordinal) passes at 30 fps per stream, including
  disconnect / reconnect. In the game under spice2x, fed by `l2k_fake_sender`: no sensor error,
  SENSOR CHECK shows camera, silhouette and skeleton, a song was played; both 2b and 2a.
- docs/reference/games/dance-evolution.md: ordinal 9 corrected to `NuiImageGetColorPixelCoordinatesFromDepthPixel`; open points
  1 and 2 resolved (`l2k_smoother_apply` equals Microsoft's filter to float precision); recovery
  logic of the Nui thread, held frames and tracked-skeleton calls added; new open point 6 (the
  SENSOR CHECK skeleton panel sits higher than the silhouette).
- Not done: a run with the real iPhone app.
- **`shared/` change (synthetic scene only, no protocol change, golden packets unchanged):**
  `l2k_synth_body_at(t, player, players, height, tilt, out)` and `l2k_synth_up(tilt)` place the
  synthetic camera anywhere; `L2K_SYNTH_CABINET_HEIGHT` 2.0 m / `L2K_SYNTH_CABINET_TILT` −24° is the
  cabinet-like scene (Danny: the cabinet's Kinect is about 2 m up). `l2k_synth_body` and the
  `L2K_SYNTH_UP_*` / `L2K_SYNTH_CAMERA_HEIGHT` macros are unchanged, so `SyntheticSource` and the
  Swift tests are unaffected. `l2k_fake_sender` now uses the cabinet scene, `-H` / `-a` override it.
  New test `test_cabinet_scene` (782 checks pass on Windows). **Not run on macOS:** `make -C shared
  test` and `swift test` — please run them.

## 2026-11-22 — 0.9.4: limb depths from one camera, measured against known poses (Apple side)

Danny (iPad Pro 11" M2, front camera, in the Dance Evolution port): "Some body note does not recognize". Measured
with the port's sensor bench (its `docs/47`): the port's dancer rendered from a front camera (exact poses) and two
videos of players, through `VisionHybridDetector` → `L2KPipeline` → the game's judges. **No change to `shared/` or
to the packets.**

- **Cause.** The game's pose and shake notes compare the 3D directions of the arms and legs (all three axes on 76 % of
  pose notes). With the 3D model choosing each bone's towards / away, the limbs' tilt out of the picture came out
  with the wrong sign more often than not (render: forearms −25° true / +27° measured, thighs −15° / +15°, shins
  +16° / −24°; median errors 59° forearm, 42° shin), and the 2D joints' bone lengths are 10–20 % off the model's.
  Pose notes 75 % hit and shake notes 14–31 % on the player videos; position notes (which ignore depth) ~100 %.
- **0.9.4** (`VisionPose.swift`, docs/reference/capture-sources.md §7 "Limb depths since 0.9.4"): `VisionHybridDetector` split into
  `observe` / `combine`; bone lengths = 90th percentile of the bone's span in the picture (`LengthSource.picture`);
  `DepthRule.adaptive`: a limb bone parallel to the picture unless shortened below 0.8 (arms) / 0.75 (legs) of its
  length, then towards the camera (upper arm, forearm, thigh) or away (shin); `VisionKinematics.Placement`.
  `UltraWideSource.depthFromModel` / app `-l2kDepthModel 1` = the 0.9.3 rule. App 0.9.4 build 17 (`project.yml`).
- **Bench, before → after:** player videos poses 75 % → 100 %, shake ends 19–25 % → 78 %, steps 76–88 % → 83–95 %;
  rendered dancer shakes 29 % → 100 %, limb errors 31–60° → 9–35°; position notes unchanged.
- **Also measured:** the iPad's 39–49 ms is not what loses notes (an ideal sensor keeps poses / shakes / ripples at
  100 % up to 267 ms); the tracked test never failed (missing joints are inferred, dropouts held); Vision's left /
  right are the person's own.
- Verified: `swift test` 22 tests (new `testPlanarUnlessShortPlacement`), `make -C shared test` 1136 checks, the
  picture tests with a rendered frame (`L2K_TEST_IMAGE`). **Not verified:** anything on a device; Vision on iOS
  against macOS; Danny's own play. The old report "left hand wrong in the game though right in the app" fits this
  mechanism (2D right, depth wrong) but was on another source and was not reproduced.

## 2026-11-22 — 0.9.3: less delay from the camera-only sources (Apple side)

Danny: "is there any way to improve front camera latency" → "do 1 and 2" (skeleton before the mask;
60 fps capture).

- **The skeleton is handed on before any image work.** `L2KPipeline.process` is now
  `skeletonFrame` + `addImages` (`process` still does both). `L2KSession` sends the skeleton
  packet and calls the new `onSkeleton` first; the images, their packets and `onFrame` follow.
  `UltraWideSource` no longer makes Vision's person mask before the skeleton: the mask is made on
  demand (`L2KSourceFrame.makeSegmentation` / `personMask`) when a depth image wants it, and not at
  all when nothing does. `L2KSender.send(skeleton:)` / `sendImages(of:depth:jpeg:)`.
  **No change to `shared/` or to the packets**: same packets in the same order; the skeleton packet
  leaves 6–10 ms before the images instead of in one batch with them.
- **60 fps capture** (`UltraWideSource(lens:captureRate:)`, both lenses): the widest format at
  60 frames a second, every second frame detected on, so still 30 skeleton frames a second. App:
  "Faster camera (60 frames a second)" for the ultra-wide and front sources, `-l2kFastCamera 0|1`;
  on by default only where the fast format shows the same view (`fastCameraKeepsView`).
- "Timing" line: "… skeleton handed on N ms after the picture was taken"; "Camera frames … (60/s,
  30/s used)"; "Format … at 60 fps"; "Person mask (Vision): … made after the skeleton in N ms".
- **Measured on the iPad Pro 11" (M2), front camera, on the device (app 0.9.3 build 16):** 30 fps:
  picture 46–48 ms old on arrival, skeleton ready 64–68 ms after the picture; 60 fps (the default
  there: 1920×1440, 107° × 91° at both rates): 28–32 ms and 44–52 ms, 59–61 camera frames a second,
  30 used; mask made after the skeleton in 6–7 ms. Table in `docs/reference/capture-sources.md` §7.
- Verified: `swift test` 21 tests (2 new: the fast format choice and frame thinning; skeleton
  before images and the mask on demand), `make -C shared test` 1136 checks, device build.
- **Not verified:** 60 fps on the iPhone 17 Pro (its fast front format sees 84° × 68° instead of
  84° × 84°, so it is off by default there); tracking quality at 60 fps under room light (the
  exposure limit is 1/120 s at both rates); the delay of the whole chain up to the game's screen;
  the Windows side with the skeleton packet arriving ahead of the images (same order as before).
- `VisionDepthSource` (LiDAR) still makes its mask before the skeleton; not changed.

## 2026-11-11 (5) — 0.9.2: the preview jumping, the game's images on the player (Apple side)

Danny sent a screen recording from the iPhone 17 Pro (front camera, landscape, "Best position" on,
a receiver connected): the preview jumped between the whole camera picture and a close-up several
times a second, and "the game is not reading a full view of the camera". **No change to `shared/`.**

- **Jumping preview.** While a receiver takes the colour picture every frame carries the Kinect
  colour image, but only every second one the whole-camera picture made for the preview; the
  preview showed whichever came. Frames are now marked (`L2KFrame.forLocal`) and the preview only
  shows the ones made for it.
- **The game's images.** With the skeleton normalised to 2.5 m and the player standing close to a
  wide camera, the images sent were still the middle of the camera picture at the Kinect's field of
  view: a face and chest. They are now framed on the skeleton that is sent (`L2KGameView`, docs/reference/coordinates.md
  "Where the images look"); the preview's dashed rectangle shows that part, and the skeleton drawn
  over a picture made for the game is the sent one.
- The recording also shows 0.9.1's front camera working in landscape: picture upright, skeleton on
  the body from head to feet.
- Verified: `swift test` 19 tests (1 new: the fit, the camera that renders it for the four rolls,
  and through the pipeline a player at 1.2 m normalised to 2.5 m whose mask lies on the sent
  skeleton's joints, view scale 2.05); `make -C shared test` 1136 checks; the app builds and is
  installed on the iPhone and the iPad. **Not verified on a device**: both fixes by eye (Danny to
  confirm), the picture a receiver gets, two players.

## 2026-11-11 (4) — 0.9.1: front camera crash, picture a quarter turn off, camera menu (Apple side)

Danny, on the iPhone 17 Pro with 0.9.0: the app crashes when switching to the front camera, "huge
performance lag", later "I can't select any other options", and the front picture turned 90° to
the right in portrait and landscape. **No change to `shared/`.**

- **Crash.** Crash log: EXC_BAD_ACCESS in `padImage` (AltruisticBodyPoseKit) under
  `VNHumanBodyPose3DDetector` — Vision's own code, on the front camera's square 1280×1280 format,
  once a body is in view. The app remembers the camera, so it then crashed at every start. Vision
  now gets a fixed upright 720×1280 / 1280×720 picture with the camera's intrinsics (`VisionCanvas`;
  docs/reference/capture-sources.md "The picture Vision gets"), new requests when the shape changes, and a steady roll.
- **Picture a quarter turn off.** The mounting check compared against the system's level angle
  alone; the capture connection had already turned the frames by 270° (docs/reference/capture-sources.md "Front camera").
  Now the difference is used (`L2KCameraView.remainingTurn`).
- **Camera menu.** Every picture republished the whole app state, so the page was redrawn 15 times
  a second with the menu in it. In the simulator (camera choices listed with `-l2kFakeSources 1`)
  the menu opened but a tap on a choice did nothing. The per-picture state is now its own object
  (`LiveState`) observed only by the preview, the readings and the diagnostics card, and the menu
  is an equatable view.
- **Lag.** Not reproduced: with nobody in view the ultra-wide (1920×1440 and 1280×720) and the
  front camera all ran at 30 fps with 21–23 ms of work per frame, 15 preview pictures a second and
  the main queue idle; with a body in front of the front camera the same. The page being redrawn
  15 times a second (above) is the one thing found that could be felt as lag. New diagnostics:
  "Timing: picture … ms old on arrival, … ms of work per frame, device cool/warm/hot" and, with
  `-l2kLog 1`, "Screen: … pictures per second, the main queue up to … ms behind".
- New switches: `-l2kFormat 1280x720` (force a capture format), `-l2kVisionCamera 0` (no intrinsics
  for Vision), `-l2kFakeSources 1` (simulator only).
- Verified: `swift test` 18 tests (3 new: the picture's layout and intrinsics, the drawn picture
  against the layout for the four rolls, the camera detector through turns and formats on a
  picture with `L2K_TEST_IMAGE`); `make -C shared test` 1136 checks. **On the iPhone 17 Pro**
  (`-l2kLog 1` over `devicectl`): formats chosen 1920×1440 (rear) and 1280×1280 (front), 30 fps;
  front camera with a body in view: no crash, 15 joints, "Camera mounting: as assumed; roll agrees
  with the system in 99 of 103 checks (level angle 0°, frames already turned 270°)".
- **Not verified:** the menu on a device (no way to tap from the Mac: Xcode's device interaction
  offers simulators only; Danny to confirm); the front picture's direction by eye; that Vision on
  iOS uses the intrinsics (385 px against 494 px given in the one close-up reading); distances
  against a tape measure; the turn between portrait and landscape with a body in view; the iPad.
  Log sessions started with `devicectl … launch --console` end the app when the console is closed.

## 2026-11-11 (3) — the camera's whole view, front camera (Apple side)

Danny: "Make ultrawide detect in full view, add the front camera option." **No change to `shared/`**
(a front camera frame is `L2K_SOURCE_VISION_3D`, like the ultra-wide's).

- **Whole view.** `UltraWideSource` ran the 1280×720 preset, a 16:9 cut of the 4:3 sensor (measured
  105° × 73°). It now picks the capture format with the largest view (`L2KCameraView.widestFormat`:
  largest view in tangent space at 30 fps, frames up to 2048 px wide, the smallest one at least
  1280 px wide), keeps geometric distortion correction on (the maths assumes a pinhole picture),
  and switches off everything that crops: stabilisation, zoom, Center Stage (front). For a 4:3
  format at 105° that is 105° × 89°. Vision already got the whole frame.
- **Preview.** The app's colour preview for these cameras showed twice the Kinect's view (about
  96° × 80°, cutting the picture's sides). It now zooms out exactly as far as the whole camera image
  needs, for every roll (`L2KCameraView.zoomToFit`, `L2KSession.localColorPreviewFitsCamera`).
- **Front camera.** `UltraWideSource(lens: .front)`: the camera on the screen's side with the widest
  view, same Vision 2D + 3D pose and bone-length depths as the ultra-wide, picture not mirrored.
  Where "up" is in a front camera's picture depends on how the sensor is mounted, which differs
  between devices; the assumed mounting is checked against the system's own level angle
  (`AVCaptureDevice.RotationCoordinator`) and corrected when they steadily disagree
  (`L2KCameraMounting`; the rear camera only reports the comparison). App 0.9.0: "Front camera" in
  the camera list (now a menu), `-l2kSource front`; `-l2kLog 1` lists both lenses' formats.
- Verified: `swift test` 15 tests (3 new: format choice, preview fit for the four rolls, mounting
  from the level angle); the app builds for iOS. **Not run on a device** (iPad and iPhone were
  locked or out of reach): the format actually chosen and its measured view, the front camera's
  mounting check, the frame rate with the larger frames, and body detection through the front
  camera are all unverified. First thing to read on a device: the "Format …" and "Camera
  mounting …" lines of the live diagnostics.

## 2026-11-11 (2) — normalising for Dance Evolution (Apple side)

- Danny asked for an option that sends the skeleton at the optimal position for the game.
- **`shared/` addition** (`docs/reference/coordinates.md`, "Normalising"): `l2k_map_params.normalize`, `norm_players`,
  `norm_distance` 2.5, `norm_spacing` 0.61, `norm_follow_seconds` 2, `norm_reach` 0.5; the mapper
  levels the frame, puts one player at (0, 2.5 m) or two at ±0.61 m, keeps short movements, drops
  other bodies. `l2k_mapper.picture` (pre-fit skeletons) replaces `fit_shift`. The fit is now a final
  pass over tracked and held bodies. No packet change. 1136 checks.
- App 0.8.0: "Best position for Dance Evolution" with 1 / 2 players (off by default; `-l2kNormalize 1`,
  `-l2kNormalizePlayers 2`); the picture overlay draws the real skeletons, the top view the reported
  ones. Checked in the simulator with two test figures. **Not tried in the game or on a person.**
- `L2KReceiver` now hands out one frame without bodies when the sender goes away.

## 2026-11-11 — `L2KReceiver`: a game port can take its sensor from another device (Apple side)

- Danny asked for the Dance Evolution iPad port to accept the sensor feed of another device.
- `ios/Sources/L2KKit/L2KReceiver.swift`: the receiving end of L2K1 in Swift. Opens the UDP port
  (24810 by default), optionally advertises `_l2k._udp`, answers HELLO with CONFIG
  (`L2K_CONSUMER_GAME_PORT`), takes one sender at a time (a second device is ignored while the first
  is alive, 3 s timeout, BYE honoured), drops late or repeated skeleton datagrams, reassembles and
  decodes the depth image (D1 or raw) and the JPEG colour image, and hands out `L2KFrame`s like an
  in-process `L2KSession` does. No protocol change.
- Verified: `testReceiverGetsFramesFromSender` (the real sender against the receiver on localhost:
  two tracked skeletons, depth with player pixels, 640x480 colour, frames in order, back to listening
  after BYE). Not yet run between two devices.

## 2026-11-10 (late night, 6) — preview overlay follows the real player again (Apple side)

- 0.7.0 drew the skeleton over the camera picture from the skeleton the game is told about. With the
  play-area fit moving a player who stands outside the box, the 2D points sat off the person.
- `shared/`: `l2k_mapper.fit_shift[slot]` = what the fit added to each body in the last frame (state
  only; no packet or convention change). The app's overlay subtracts it; the top-down inset keeps
  showing the reported position. 1037 checks. Not checked with a person in view.
- App 0.7.1.

## 2026-11-10 (late night, 5) — why a player cannot come back; play-area fit; ultra-wide depths (Apple side)

- Danny, playing the real game with the app: (1) the left hand is wrong in the game though right
  in the app's picture; (2) after a detection failure mid-game the player cannot reconnect.
- (2) is the game's own rule, now read from the DLL and run under the emulator (`docs/reference/games/dance-evolution.md` §7): a
  body is a player candidate only 1.80–3.20 m from the sensor, ±1.25 m sideways, hip 0–2 m above
  the reported floor; 5 cm slack to enter, 20 cm to stay. The tracking id is not what blocks a
  return. In ultra-wide mode Danny stood about 1.2–1.6 m away, and that mode's floor estimate was
  unstable.
- **`shared/` addition:** `fit_play_area` (+ area parameters) in `l2k_map_params`: slides a tracked
  body outside the box to just inside, keeps the floor consistent. Off by default in the library,
  on by default in the app ("Fit me into the game's play area"). 1033 checks.
- (1): the app's picture only shows the 2D projection; in ultra-wide mode the depths came from the
  3D model, which does not fit the picture well. Depths are now solved from the picture and bone
  lengths (`VisionKinematics`, `docs/reference/capture-sources.md` §7). Also new: a top-down inset in the preview so depth
  errors can be seen. **Not yet checked on a person.** If Danny plays in LiDAR mode instead, this
  change does not apply and (1) is still unexplained.
- App 0.7.0.

## 2026-11-10 (late night, 4) — colour stream can be switched off (Apple side)

- Danny asked for an option to disable the RGB camera feed. App 0.6.2: "Send the camera picture"
  (Receiver card, on by default, `-l2kSendColor 0`). Off: HELLO no longer offers the colour stream
  and no colour packet is sent even if the receiver asks (`testColourCanBeSwitchedOff`). The
  skeleton and the depth image are unaffected; the on-device preview still shows the camera.
- Windows side: with colour off the game's colour texture gets no frames — the DLL should keep
  showing black (or its last frame) and must not treat that as a sensor error.

## 2026-11-10 (late night, 3) — hands lost at times; measuring before changing more (Apple side)

- Danny: the left hand is still missed sometimes. Not yet reproduced or measured on the device.
- What a picture already shows (Vision 2D on a frame of five small dancers): wrist confidences sit
  around the 0.2 cut-off (0.14–0.58), so wrists of a small or blurred figure are dropped often.
- App 0.6.1, low-risk changes: exposures limited to 1/120 s in both camera sources (less motion blur);
  in the ultra-wide source a joint the picture does not show keeps the 3D model's offset from its
  parent, hung on the parent as placed (an unseen wrist follows the seen elbow); a diagnostics line
  with how often each wrist and ankle was seen over the last 60 frames.
- **"Record 10 s"** (diagnostics card, or `-l2kRecord 10`): saves the camera to
  `Documents/l2k_record.mov` + `.json`. Plan: pull a clip of Danny moving, run the detectors over
  it on the Mac, and decide from the numbers between cropping to the person, a lower cut-off, and
  temporal filtering. None of those is implemented yet.

## 2026-11-10 (late night, 2) — players kept through dropouts (Apple side)

- Danny: when the game loses the player and the player comes back, the game does not see the same
  person and will not go on. Cause on our side: any missed detection gave the body a new tracking id.
- **`shared/` behaviour change (mapper):** tracking ids are now the mapper's own (1, 2, …); a lost
  body is held for 0.5 s with its last skeleton (joints inferred); a returning body takes back the
  nearest remembered slot and id (`keep_identity`, on by default). `l2k_mapper` and
  `l2k_map_params` grew fields; the wire format and golden packets are unchanged.
  `make -C shared test`: 941 checks. Windows side: rebuild; no code change expected.
- Ultra-wide source: joint positions now come from Vision's 2D pose and distances from its 3D pose,
  after device snapshots showed the 3D request's own image positions sitting off the body. Checked
  on a picture on the Mac; not yet seen on a person on the device.
- App 0.6.0: "Keep the same player" switch.
- Open: what the game itself does when its tracked id disappears (to be read in the port's RE).

## 2026-11-10 (late night) — first runs on the iPhone, ultra-wide source (Apple side)

- Signed builds now work from the command line (`xcodebuild -allowProvisioningUpdates`, a profile
  for `dev.latowolf.lidar2kinect` exists). The app is installed on Danny's iPhone 17 Pro; its
  diagnostics are read with `devicectl device process launch --console … -- <bundle> -l2kLog 1`.
- LiDAR source on the device: depth map present once camera tracking is normal, person mask from
  ARKit, 30 processed frames/s. No person was in view, so the lifted skeleton is still unseen.
- New `UltraWideSource` (app: "Ultra-wide"): rear ultra-wide camera + Vision 3D pose, no LiDAR
  (`docs/reference/capture-sources.md` §7). On the device: 30 fps, a body tracked. Its accuracy has not been assessed.
- App 0.5.0: the ultra-wide option; a colour preview zoomed out to twice the Kinect's view for it;
  `-l2kLog 1` console logging; `-l2kVisionMask 1`. Fixed in passing: the preview flashed, because
  frames without a picture (between the 15-per-second preview frames) blanked it.
- Vision's left/right confirmed as the person's own on a picture of dancers facing the viewer.

## 2026-11-10 (night) — device facts, LiDAR depth source rebuilt on Vision (Apple side)

- Danny ran 0.3.0 on an iPad Pro (M2) and an iPhone 17 Pro: no skeleton, no depth. The "This
  device" card on both: 3D body tracking yes; world tracking + LiDAR depth yes; every combination
  of the depth map with a body (2D or 3D) no. So `ARKitDepthSource` (ARKit 2D body + depth) could
  never start on these devices; it is removed.
- New `VisionDepthSource` (app: "LiDAR depth"): ARKit world tracking for the depth map, Vision for
  the 2D body pose of up to two people, lifted with the depth map (`docs/reference/capture-sources.md` §7). Vision's
  orientation handling is tested on the Mac with a QR code in all four device rolls.
- App 0.4.0: live diagnostics card (frame counts, depth map size / centre distance / range, person
  mask coverage, people seen, joints placed, errors) with a "Copy diagnostics" button; the depth
  preview now shows the raw depth map (before the Kinect range and players-only filters, which made
  it black when no person was in view); the skeleton's left side is orange and right side blue.
- ARKit's 2D and 3D joint names used by the sources were checked: the 2D list printed from the
  simulator, the 3D names against Apple's motion-capture documentation. All present.
- Not established: why the 3D body-tracking source showed no skeleton on the devices.
- **Nothing in this entry has run on a device yet.**
- Simulator test (new `L2K iPhone 17 Pro` simulator, synthetic figure → `l2k_dump` on the Mac): two
  players with the colour preview, and one player in upper-body mode with the depth preview, both a
  steady 30 fps on all three streams with nothing lost — once the Mac was idle. Under heavy load the
  rate collapsed, which exposed that the preview picture was built on the capture queue. App 0.4.1:
  the preview is built on its own queue and preview-only images are made 15 times a second.

## 2026-11-10 (evening) — upper-body mode (Apple side)

- Danny asked for tracking of just the upper half of the body, with leg notes left to miss.
- **`shared/` addition:** `l2k_map_params.upper_body` (+ three ratio fields) and the frame flag
  `L2K_FRAME_UPPER_BODY` (flags bit 1; `docs/reference/protocol.md` §4, `docs/reference/coordinates.md` §4). Existing packets and golden
  files are unchanged; a receiver that ignores the flag keeps working. `make -C shared test`: 902 checks.
- App 0.3.0: "Upper body only" switch (off by default, `-l2kUpperBody 1`).
- Not run on a device. Whether ARKit detects a body at all with the legs out of frame is unknown.
- Seen in passing: the app (in the simulator on the Mac) lists the PC's DNS-SD advertisement,
  "DESKTOP-77BJ5IQ Lidar2Kinect", under "Found on this network" — the Windows side's open point
  about the advertisement not having been seen from the app is answered for the simulator.

## 2026-11-10 (later) — first device run, LiDAR depth source (Apple side)

- Danny installed 0.1.0 on a device: the body-tracking source reported no depth. ARKit's
  documentation gives `sceneDepth` to the world-tracking configuration only.
- New source `ARKitDepthSource` (app: "LiDAR depth", the default where supported): world tracking
  with scene depth, person segmentation and 2D body detection; joints lifted with the depth map
  (`DepthLift`, `docs/reference/capture-sources.md` §7). The lifting maths is tested on the Mac
  (`testDepthLiftRecoversTheBody`); **the source itself has not run on a device.**
- App 0.2.0: three-way source picker, a "This device" card listing what ARKit supports.
- **`shared/` behaviour change (mapper):** a joint the source does not give is now reported
  INFERRED at its last known offset from its parent, never NOT_TRACKED — Dance Evolution drops a
  player unless all 20 joint states are nonzero. `l2k_mapper` grew a `memory` field; the wire
  format and the golden packets are unchanged. `make -C shared test`: 809 checks. Windows side:
  rebuild against the new `shared/`; no code change expected.

## 2026-11-10 — project start (Apple side)

Done and verified on the Mac:

- Kinect surface of `gamekdm.dll` read from the DLL (`docs/reference/games/dance-evolution.md`).
- Shared C library: types, protocol L2K1, depth codec D1, mapper, virtual camera, smoother,
  synthetic figure. `make -C shared test`: 732 checks pass under ASan/UBSan. Golden packets written.
- Tools: `l2k_dump` (reference receiver), `l2k_fake_sender`. Loopback run: 30 fps of skeleton,
  depth and colour, no loss, colour file identical after reassembly.
- Swift package: `swift test` passes (golden packets decode, pipeline, sender ↔ receiver handshake).
- App: builds for simulator and device. In the iPad simulator with the test figure it streams all
  three streams at 30 fps to `l2k_dump` on the Mac.

Not verified:

- **Nothing has run on a real device.** `ARKitBodySource` compiles but has never seen a camera:
  joint names, depth and segmentation availability, frame rate and latency are all unchecked.
- The Windows build of `shared/` (CMake, Winsock branch of the tools) has not been compiled.
- Calibration against a real Kinect (`docs/reference/coordinates.md` §6) and the open points of `docs/reference/games/dance-evolution.md` §7.

Next on the Apple side:

1. Run the app on an iPhone/iPad with LiDAR; fix what the camera source gets wrong; measure latency.
2. Decide the second source (Vision + depth) once the ARKit numbers are known.
3. Start the game port's RE of how the skeleton is judged (`docs/reference/games/dance-evolution.md` §7 points 3–5).
