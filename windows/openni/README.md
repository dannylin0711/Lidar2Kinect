# windows/openni/ — DANZ BASE

A replacement for DANZ BASE's `OpenNI.dll` (32-bit, OpenNI 1.5.7). The game gets its players from the
Lidar2Kinect app instead of from an ASUS Xtion Pro Live, so it needs no sensor, no driver and no NITE.

- Install, firewall, where to stand: [docs/guide/setup.md](../../docs/guide/setup.md)
- Settings and the log: [docs/guide/windows.md](../../docs/guide/windows.md)
- What the game asks of this DLL, and why each choice was made:
  [docs/reference/games/danz-base.md](../../docs/reference/games/danz-base.md)

## What it does

The game's sensor process, `XtionSystem.exe`, loads the DLL. The DLL offers it a depth, an image and a
user node, reports each body the app tracks as an OpenNI user, and answers NITE's skeleton calls from
the 20 Kinect joints. It tells the app it feeds DANZ BASE (`consumer_kind` 6), asks for 60 skeletons a
second and, while the nodes run, for depth and colour.

## Files

| File | What it does |
|---|---|
| `xn_abi.h` | the slice of OpenNI's C interface the DLL implements, declared from the game's managed wrapper, not from OpenNI's headers |
| `openni.cpp` | the DLL: contexts, nodes, users, calibration, skeleton, callbacks, and the stubs |
| `xn_hub.h`, `xn_hub.cpp` | the receiver's side: keeps the newest skeleton, depth and picture until the next update takes them |
| `xn_map.h`, `xn_map.cpp` | joints, silhouette, picture and projection. Pure functions, tested directly |
| `openni.def` | every name the game declares; the ones not implemented point at a stub |
| `probe/openni_probe.cpp` | calls the DLL in the game's order and checks the answers; `--watch` reads the game's shared memory |
| `tests/test_openni.cpp` | the mapping |

It uses `core/l2kw_base.h` (receiver, config, log) but not the Kinect parts of `core/`.

### Threads

The receiver's thread fills the hub. The game's thread takes a copy at each update, and callbacks
run there, inside the update. One lock covers every OpenNI call, callbacks included. The pointers the
game gets to pictures and silhouettes stay valid; their contents change only at an update.

## Build and test

Part of the 32-bit project ([windows/README.md](../README.md)). Tests: `openni_map` and `openni_probe`.

```
openni_probe [--check] [-t seconds] [--players n] [--sender exe [--jpeg file]] [--dll path]
openni_probe --watch [-t seconds]
```

`--watch` needs the game, or `XtionSystem.exe -batchmode` on its own, to be running. Once a second it
prints whether the sensor is OK, how long an update takes, and each tracked player's place and joints.
