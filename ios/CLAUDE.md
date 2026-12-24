# Working in ios/ (the Apple side)

The root `CLAUDE.md` applies. Shared agent material is in `docs/dev/` (`working-here.md`, `log.md`,
`open-questions.md`); this file adds what is particular to `ios/`.

## Rules

- **Comments:** a one-line summary where the name is not enough; units and coordinate frames; a short
  reason where the code would otherwise look wrong, with a pointer to the doc. Explanations, design
  history and measurements go to `docs/reference/capture-sources.md` (or the log), not into the code.
- **Before committing:** `swift test`, and the app builds for iOS
  (`xcodebuild -project ios/Lidar2Kinect.xcodeproj -scheme Lidar2Kinect -destination generic/platform=iOS
  CODE_SIGNING_ALLOWED=NO build`). After editing `project.yml`: `cd ios && xcodegen generate` and
  commit the project. A release bumps `MARKETING_VERSION` and `CURRENT_PROJECT_VERSION` there.
- **The stream is a contract.** Rates, streams, the play area, axes and units are what the Windows
  receivers (`windows/kinect10`, `windows/vp4u`) rely on; change them only as the root rules say.
- **Keep the human docs current:** `docs/guide/the-app.md` when a switch, text or diagnostics line
  changes; `ios/README.md` when a file is added or its job changes; `capture-sources.md` when a
  source's method or a measurement changes.
- Devices: Danny's iPhone 17 Pro and iPad Pro 11" (M2). Signed builds from the command line with
  `-allowProvisioningUpdates`; console with `xcrun devicectl device process launch --console … -l2kLog 1`.

## Where things are

- Code map, launch arguments: `ios/README.md`
- How each source works, what was measured: `docs/reference/capture-sources.md`
- Wire protocol: `docs/reference/protocol.md`; spaces, units, play areas: `docs/reference/coordinates.md`
- What each game needs from the stream: `docs/reference/games/dance-evolution.md`,
  `docs/reference/games/dancearound.md` (DanceAround: what it relies on, where to put the phone; what
  to watch in its log is §9 "Checking a run with the app")
- The app for a player: `docs/guide/the-app.md`

## Open on the Apple side

1. Run the app against DanceAround (`docs/reference/games/dancearound.md` §9); left / right there is
   open point 1 on the Windows side.
2. On a device: whether Vision keeps up with 60 frames a second; the face points on a person; the
   limb-depth rule of 0.9.4.
3. Hand tips and thumbs from the picture (Vision's hand pose) — only if DanceAround turns out to use
   the hands.
4. The LiDAR depth source with a person in view; why body tracking shows no skeleton.
5. **From the Windows side (2026-12-24):** `shared/` has a third game, DANZ BASE
   (`L2K_GAME_DANZ_BASE` = 2, from consumer kind 6). Please add its case to `L2KGame` with its name
   and texts; `l2k_map_params_set_game` already has the play area. It takes 1 or 2 players, like
   Dance Evolution, and asks for 60 skeletons a second, depth and colour, but not BODY. Until then
   the app treats it as Dance Evolution, whose fit lets a player stand up to 1.15 m to the side
   (DANZ BASE takes 0.8 m) and as near as 1.9 m (it asks for 2 m).
   What the game needs: `docs/reference/games/danz-base.md`.
