# Changelog

What changed for someone using Lidar2Kinect. The full development record, with what was measured
and how, is in [docs/dev/log.md](docs/dev/log.md).

## Unreleased

- **DANZ BASE**: a replacement `OpenNI.dll` (32-bit) stands in for the ASUS Xtion Pro Live; no
  sensor, driver or NITE is needed. The game's own sensor process was run on it with the test
  sender and tracked one and two players. The game itself has not been played with it.
- **The app knows DANZ BASE**: when the PC is DANZ BASE's `OpenNI.dll`, the app keeps a player at
  2.1–3.0 m and within 0.7 m of the middle, "Best position" offers one or two players (2.55 m away,
  0.5 m either side), and the texts say where to stand. Not yet tried against the game.
- Documentation reorganised: a guide for players ([docs/guide](docs/guide)), a reference for
  developers ([docs/reference](docs/reference)) and the working notes ([docs/dev](docs/dev)).
  Long explanations moved out of the source code into those documents. No change in behaviour.

## 0.10.0 — 2026-11-26

- **DanceAround** is supported: `visionposewrapper.dll` (64-bit) replaces the game's VisionPose
  wrapper, so it runs without RealSense cameras, CUDA, TensorRT or a VisionPose licence, on any GPU.
  Tried in the game with the test sender (player calibration, songs played to the end); not yet
  with the app.
- The app follows the game it is connected to: DanceAround's play area and standing point,
  60 frames a second, and a 30-joint body (Kinect v2's joints plus nose, eyes and ears).
- Notes on the Windows firewall rule the phone needs.

## 0.9.4 — 2026-11-22

- Ultra-wide and front cameras: arms and legs are given the right depth much more often, so
  Dance Evolution's pose and shake notes are hit far more reliably (measured on recorded players:
  pose notes 75 % → 100 %, shake ends about 20 % → 78 %).

## 0.9.3 — 2026-11-22

- Less delay with the camera-only sources: the skeleton is sent before the pictures are made,
  and the camera can run at 60 frames a second ("Faster camera"). About 20 ms less on an iPad Pro.

## 0.9.2 — 2026-11-11

- The pictures the game gets follow the player when the app moves the player into the play area.
- The preview no longer jumps between two views while a PC takes the colour picture.

## 0.9.1 — 2026-11-11

- Front camera: no crash on square camera frames, picture the right way up, the camera menu works.

## 0.9.0 — 2026-11-11

- The ultra-wide camera's whole view is used; the front camera can be the sensor.

## 0.8.0 — 2026-11-11

- "Best position for Dance Evolution": players placed on the game's own standing points, as
  seen by a level sensor.

## 0.7.0 – 0.7.1 — 2026-11-10

- "Fit me into the game's play area": a player standing a little outside the area the game
  accepts is moved into it.
- Ultra-wide camera: distances from the picture and the bone lengths.

## 0.6.0 – 0.6.2 — 2026-11-10

- Players are kept through short tracking dropouts and keep their identity when they come back.
- Camera exposure limit, diagnostics, a 10-second recording, and the colour picture can be
  switched off.

## 0.2.0 – 0.5.0 — 2026-11-10

- LiDAR depth source (Vision finds the body, the LiDAR measures it), upper-body mode, the
  ultra-wide camera source, live diagnostics.

## Windows side — 2026-11-10

- `Kinect10.dll` replacement and spice2x hook: Dance Evolution runs a song with the phone's
  stream (tried with the test sender), with no Microsoft runtime installed.
