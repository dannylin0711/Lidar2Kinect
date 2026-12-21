# windows/vp4u/ — DanceAround

A replacement for DanceAround's `VisionPoseWrapper.dll` (64-bit, vp4u API version 210). The game
gets its player from the Lidar2Kinect app instead of from two RealSense cameras and VisionPose,
so it needs no RealSense, no CUDA / TensorRT and no VisionPose licence, and runs on any GPU.

- Install, firewall, where to stand: [docs/guide/setup.md](../../docs/guide/setup.md)
- `[vp4u]` settings and the log: [docs/guide/windows.md](../../docs/guide/windows.md)
- What the game asks of this DLL, and why each choice was made:
  [docs/reference/games/dancearound.md](../../docs/reference/games/dancearound.md)

## What it does

The DLL tells the app it feeds DanceAround (`consumer_kind` 5, so the app uses DanceAround's play
area) and asks for 60 frames a second of the skeleton and the 30-joint body. Each frame's body is
levelled (the phone's pitch and roll removed), placed in the game's coordinates and passed to the
game's pose callback. If the app sends no body (an app before 0.10.0) or a body datagram is lost,
the frame is made from the skeleton instead, with the ten extra joints placed from it.

## Files

| File | What it does |
|---|---|
| `vp4u_abi.h` | the vp4u interface as the game uses it: the 29-entry function table, the body and image structs, the callbacks. Declared from the game's managed metadata, not from any vendor header |
| `vp4u_wrapper.cpp` | the DLL: the four exports, the function table, `[vp4u]` settings, the dispatcher thread that calls the game's callbacks, the camera-preview and calibration stand-ins, and two game-specific workarounds (the calibration file, the `D3D10Warp.dll` pin) |
| `vp4u_map.h`, `vp4u_map.cpp` | body frame → vp4u bodies: level, yaw, place, mirror. Pure functions, tested directly |
| `visionposewrapper.def` | the exports at the original ordinals |
| `probe/vp4u_probe.cpp` | loads the DLL and calls it in the game's order; checks rates, joints, play area, timestamps |
| `tests/test_vp4u.cpp` | the mapping: axes, levelling, floor, play area, mirror, yaw, BODY against SKELETON |

It uses `core/l2kw_base.h` (receiver, config, log) but not the Kinect parts of `core/`.

### Threads

- **Receiver** (`core/l2kw_receiver.cpp`): the socket; hands each skeleton and body frame to the hub.
- **Dispatcher** (here): turns each frame into one pose frame and calls the game's callback. With no
  fresh frame for 250 ms (or no phone) it sends an empty pose frame every 33 ms, so the stream
  never stops. It also sends the preview frames at 30 a second while a preview is open.
- **The game's threads** call the table functions.

Callbacks run under one lock, and every Stop / Close function takes that lock before clearing a
callback: a callback is never called after its Stop has returned (the game's C# delegate may be
collected by then).

## Build and test

Visual Studio 2022, **64-bit**:

```
cmake -S windows/vp4u -B build/vp4u -A x64
cmake --build build/vp4u --config Release
ctest --test-dir build/vp4u -C Release --output-on-failure
```

Output in `build/vp4u/bin/Release/`: `visionposewrapper.dll`, `vp4u_probe.exe`, `test_vp4u.exe`,
`l2k_fake_sender.exe`, `l2k_dump.exe`.

| Test | What it checks |
|---|---|
| `l2k` | `shared/`'s unit tests and golden packets |
| `vp4u_map` | the mapping |
| `vp4u_probe` | the DLL driven like the game, fed by `l2k_fake_sender`: 60 frames a second from BODY |
| `vp4u_probe_skeleton` | the same with `body=0`: from SKELETON |

### vp4u_probe

Drives `visionposewrapper.dll` the way the game's `VisionPoseForUnity.dll` does (call order and
arguments: [dancearound.md](../../docs/reference/games/dancearound.md) §4) and checks what comes
back. With `--sender` it starts `l2k_fake_sender` on loopback and checks the pose stream too.

```
vp4u_probe [--check] [-t seconds] [--players n] [--sender path\l2k_fake_sender.exe] [--dll path]
```

The DLL and the sender use the port in `L2K_PORT` (default 24810).

## Try it without a phone

```
build\vp4u\bin\Release\vp4u_probe.exe -t 10 --sender build\vp4u\bin\Release\l2k_fake_sender.exe
```

or, with the game running, `l2k_fake_sender.exe -n 1 -t 3600 <the game PC's address>`: the fake
figure stands 2.5 m from a phone 2 m up, tilted −24°, which lands in the play area.
