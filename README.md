# Lidar2Kinect

Use an iPhone or iPad (camera + LiDAR) as the body tracker for three arcade dance games:

- **Dance Evolution Arcade**: the game thinks a Kinect v1 is attached.
- **DanceAround**: the game thinks its two RealSense cameras and VisionPose are attached. No
  RealSense, CUDA, TensorRT or VisionPose licence is needed, so it runs on any GPU.
- **DANZ BASE**: the game thinks its ASUS Xtion Pro Live is attached. Not in a release yet, and not
  yet played: see [State](#state).

The app tracks the player and streams the body over the local network to the Windows PC running
the game. There a replacement DLL receives the stream and hands it to the game as if it came from
the original sensor. The game itself is not changed.

**New here?** Read [how it works](docs/guide/how-it-works.md), then [set it up](docs/guide/setup.md).
All documentation: [docs/](docs/README.md).

## Download

[Releases](https://github.com/dannylin0711/Lidar2Kinect/releases); the latest is
[0.10.0](https://github.com/dannylin0711/Lidar2Kinect/releases/tag/v0.10.0). What changed:
[CHANGELOG.md](CHANGELOG.md).

| File | For | Where it goes |
|---|---|---|
| `Lidar2Kinect-<version>.ipa` | iPhone / iPad, iOS 17+ | unsigned: sideload it (Xcode, AltStore, Sideloadly, …) |
| `Kinect10.dll` (x86) | Dance Evolution Arcade | the game's `contents\` folder, next to `spice.exe` |
| `visionposewrapper.dll` (x64) | DanceAround | `game\dancearound_data\plugins\x86_64\`; rename the original to `visionposewrapper.dll.orig` first |

In short: allow UDP 24810 through the Windows firewall for the game, turn on Local Network for
the app on the phone, start the game, start the app, pick the PC. Details, where to stand and
troubleshooting: [docs/guide/setup.md](docs/guide/setup.md).

## State

| Part | State |
|---|---|
| Dance Evolution | played in the game on the PC with the test sender; the app has been played with the iPad port of the game |
| DanceAround | played in the game with the test sender (player calibration, songs to the end); not yet with the app |
| DANZ BASE | the game's own sensor process runs on the DLL and tracks two test players; the game itself and the app have not been tried |
| App 0.10.0 | runs on iPhone and iPad with the LiDAR, ultra-wide and front-camera sources; 60 frames a second and the 30-joint body not yet tried on a device |

What is still unknown: [docs/dev/open-questions.md](docs/dev/open-questions.md). The development
log: [docs/dev/log.md](docs/dev/log.md).

## What is here

| Folder | What |
|---|---|
| [`shared/`](shared/README.md) | portable C library: the wire protocol and the translation into Kinect data; the contract between both sides |
| [`ios/`](ios/README.md) | the Swift package `L2KKit` and the iPhone / iPad app |
| [`windows/`](windows/README.md) | the receiver and `Kinect10.dll` / spice2x hook for Dance Evolution (x86) |
| [`windows/openni/`](windows/openni/README.md) | `OpenNI.dll` for DANZ BASE (x86) |
| [`windows/vp4u/`](windows/vp4u/README.md) | `visionposewrapper.dll` for DanceAround (x64) |
| [`docs/`](docs/README.md) | guide, reference, development notes |

How the code fits together: [docs/reference/code-map.md](docs/reference/code-map.md). Building and
testing on macOS and Windows: [docs/reference/building-and-testing.md](docs/reference/building-and-testing.md).

## Not included

No game files, no Konami code, no Microsoft SDK files. The game dumps and the reverse-engineering
projects live outside this repository.
