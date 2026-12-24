# Code map

How the code is organised, and where a frame goes from the camera to the game. Each folder has
its own README with a file-by-file list:

| Folder | Language | Built for | README |
|---|---|---|---|
| `shared/` | C99, no dependencies | iOS (through Swift), Windows x86 and x64, macOS / Linux tools | [shared/README.md](../../shared/README.md) |
| `ios/` | Swift | the iPhone / iPad app and the `L2KKit` Swift package | [ios/README.md](../../ios/README.md) |
| `windows/` | C++17 | `Kinect10.dll`, `l2k_spicehook.dll` (x86) | [windows/README.md](../../windows/README.md) |
| `windows/openni/` | C++17 | `OpenNI.dll` (x86) | [windows/openni/README.md](../../windows/openni/README.md) |
| `windows/vp4u/` | C++17 | `visionposewrapper.dll` (x64) | [windows/vp4u/README.md](../../windows/vp4u/README.md) |

`Package.swift` at the root builds `shared/` and `ios/Sources/L2KKit` as a Swift package, so
`swift test` runs on a Mac without Xcode's app project.

## A frame's journey

```
 ios/Sources/L2KKit                                 shared/                         windows/
 ─────────────────                                  ───────                         ────────
 capture source  ──▶  l2k_src_body (19–28 joints)
 (VisionDepthSource,                │
  UltraWideSource, …)               ▼
                          L2KPipeline ──▶ l2k_mapper_map ──▶ l2k_skeleton_frame (20 joints)
                                    │     l2k_mapper_body_frame ─▶ l2k_body_frame (30 joints)
                                    │     l2k_depth_render / _rasterize ─▶ 320×240 depth
                                    ▼
                          L2KSender ──▶ l2k_encode_* ──▶ UDP ──▶ l2k_decode_*  ◀── core/l2kw_receiver
                                                                      │
                                                                      ▼
                                                              hub_skeleton / hub_body /
                                                              hub_depth / hub_color
                                                                      │
                                          ┌───────────────────────────┴──────────────┐
                                          ▼                                          ▼
                               core/l2kw_sensor.cpp                       vp4u/vp4u_wrapper.cpp
                               (INuiSensor, Kinect10 exports)             (vp4u API 210 table,
                                          │                                callbacks, vp4u_map)
                                          ▼                                          ▼
                                   Dance Evolution                              DanceAround
```

1. **Capture** (`ios/`): a source turns a camera frame into `l2k_src_body` — anatomical joints in
   the camera's own space, metres — plus optional depth and person-mask buffers.
2. **Mapping** (`shared/src/l2k_map.c`): `l2k_mapper_map` changes axes into Kinect skeleton
   space, builds the 20 Kinect joints, assigns slots and tracking ids, holds bodies through
   dropouts, estimates the floor, and optionally fits or normalises the player into the game's
   play area. `l2k_mapper_body_frame` adds the 10 extra joints of the 30-joint body.
3. **Images** (`shared/src/l2k_depth.c`): `l2k_depth_render` resamples the camera's depth and mask
   into the virtual Kinect's 320×240 depth + player-index image; `l2k_depth_rasterize` draws one
   from the skeleton when there is no depth. The colour image is resampled the same way in Swift.
4. **Wire** (`shared/src/l2k_protocol.c`): `l2k_encode_*` / `l2k_decode_*` for each packet,
   `l2k_assembler` to put image chunks back together, `l2k_depth_d1_*` to compress depth.
5. **Receiving** (`windows/core/l2kw_receiver.cpp`): one thread, one socket. It answers HELLO with
   CONFIG (asking the consumer what it needs through `hub_wanted` / `hub_rate`), decodes, and
   hands the newest data to the consumer through the `hub_*` functions declared in
   `windows/core/l2kw_base.h`.
6. **The consumer** links its own hub: the virtual Kinect for Dance Evolution, the vp4u wrapper
   for DanceAround, and `windows/openni/xn_hub.cpp` for DANZ BASE (not in the drawing). A new game means a new consumer behind the same hub interface.

## Where to look for…

| Question | File |
|---|---|
| packet layouts | `shared/include/l2k/l2k_protocol.h`, [protocol.md](protocol.md) |
| axes, units, joint conventions | `shared/include/l2k/l2k_types.h`, [coordinates.md](coordinates.md) |
| how the 20 Kinect joints are built, hold, play area, normalising | `shared/src/l2k_map.c`, [coordinates.md §4](coordinates.md#4-skeleton) |
| the virtual camera and depth image | `shared/src/l2k_depth.c`, [coordinates.md §3](coordinates.md#3-images) |
| what each capture source does | `ios/Sources/L2KKit/*Source.swift`, [capture-sources.md](capture-sources.md) |
| what Dance Evolution calls and expects | `windows/core/l2kw_sensor.cpp`, [games/dance-evolution.md](games/dance-evolution.md) |
| what DanceAround calls and expects | `windows/vp4u/vp4u_wrapper.cpp`, [games/dancearound.md](games/dancearound.md) |
| what DANZ BASE calls and expects | `windows/openni/openni.cpp`, [games/danz-base.md](games/danz-base.md) |
| the test figure | `shared/src/l2k_synth.c` |
| golden packets both sides must match | `shared/tests/vectors/` |
