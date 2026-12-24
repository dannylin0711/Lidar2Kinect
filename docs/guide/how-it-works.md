# How Lidar2Kinect works

## The problem

Three arcade dance games watch the player with a camera that is hard to get today:

| Game | Original sensor | Why it is a problem |
|---|---|---|
| **Dance Evolution Arcade** (Konami) | an Xbox 360 Kinect (Kinect v1) and Microsoft's Kinect runtime | the Kinect v1 is long discontinued; without its runtime the game does not even start |
| **DanceAround** (Konami) | two Intel RealSense cameras and NEXT-SYSTEM's VisionPose body tracker | VisionPose runs on TensorRT 7.2, which has no support for RTX 40 cards, and needs a licence tied to the original hardware |
| **DANZ BASE** | an ASUS Xtion Pro Live, read through OpenNI and NITE | the Xtion is no longer made, and it needs its own driver and NITE installed |

Lidar2Kinect replaces the sensor with an **iPhone or iPad**. The phone tracks the player with its
camera (and its LiDAR, where it has one) and streams the body over the local network. On the game
PC a small replacement DLL receives the stream and hands it to the game in exactly the form the
original sensor's software would have.

The game is not modified. It loads what it thinks is its usual sensor library.

## The big picture

```
  iPhone / iPad                                           Windows PC running the game
 ┌───────────────────────────────────┐                  ┌──────────────────────────────────────┐
 │ Lidar2Kinect app                  │                  │                                      │
 │                                   │                  │  replacement DLL                     │
 │  camera + LiDAR                   │   L2K1 over UDP  │   ├ receiver (UDP 24810)             │
 │     │  find the body (Vision,     │  ──────────────▶ │   └ speaks the game's sensor API     │
 │     ▼  ARKit)                     │  skeleton,       │        │                             │
 │  body joints                      │  30-joint body,  │        ▼                             │
 │     │  turn into Kinect data      │  depth, colour   │   Dance Evolution  (Kinect10.dll)    │
 │     ▼  (shared C library)         │  ◀────────────── │   DanceAround      (visionposewrapper│
 │  sender                           │   what to send   │                     .dll)            │
 │                                   │                  │   DANZ BASE        (OpenNI.dll)      │
 └───────────────────────────────────┘                  └──────────────────────────────────────┘
```

### On the phone

1. **A capture source** finds the player in each camera frame. There are several, because phones
   differ: the rear camera with LiDAR (Vision finds the joints in the picture, the LiDAR gives
   their distance), the ultra-wide camera or the front camera alone (Vision estimates the body in
   3D), ARKit's own body tracking, and a synthetic dancing figure for testing.
   The app's guide, [the-app.md](the-app.md), explains which to pick.
2. **The pipeline** turns those anatomical joints into what the game expects: a Kinect v1
   skeleton (20 joints), the 30-joint body DanceAround uses, a 320×240 depth image with the
   player marked in it, and a 640×480 colour picture. It keeps a player through short tracking
   dropouts, can level the picture of a tilted phone, and can move the player into the area where
   the game accepts one.
3. **The sender** packs each frame into UDP datagrams and sends them to the PC the user picked.

The translation into Kinect data happens on the phone, in a small C library (`shared/`) that
both the phone and the PC compile. The PC side only unpacks it.

### On the network

The app and the PC speak a small protocol called **L2K1** (one UDP datagram per packet, port
24810). The app says hello; the PC answers with what it wants: which streams, how many frames a
second, and which game it feeds. After that the app streams. The newest frame always wins: a late
frame is dropped rather than delivered late, because dance judging depends on timing.

### On the PC

Each game gets a DLL that imitates the one library it uses for its sensor:

| Game | DLL | What it imitates |
|---|---|---|
| Dance Evolution | `Kinect10.dll` (32-bit) | Microsoft's Kinect for Windows runtime 1.8: sensor object, skeleton, depth and colour streams, status events |
| Dance Evolution (alternative) | `l2k_spicehook.dll` | the same, hooked in through spice2x instead of replacing the file |
| DanceAround | `visionposewrapper.dll` (64-bit) | the VisionPose wrapper's API version 210: cameras, calibration, pose callbacks |
| DANZ BASE | `OpenNI.dll` (32-bit) | OpenNI 1.5 with NITE's skeleton: users, calibration, joints, silhouette, colour picture |

All of them share one receiver (`windows/core`). There is also an iPad port of Dance Evolution (in a
separate repository) that uses the phone-side library directly, with no network in between.

## Design choices

1. **The phone does the translation.** The wire carries data already shaped like a Kinect's, so
   the PC side stays thin and the iPad port can use the same code without a network.
2. **UDP on the local network, newest frame wins.** No retransmission, no queue.
3. **Behave like a real sensor.** A tilted phone reports a tilted skeleton and says how far it is
   tilted, as a tilted Kinect would; the game corrects it the way it corrects a real one. Options
   in the app can go further (level the sensor, place the player on the game's standing point).
4. **Replace the DLL, not the device.** No virtual USB device and no driver: a file next to the
   game. Only the parts of each API the game actually uses are implemented, and which parts that
   is was read from the game's own code.

## Where to go next

- Set it up and play: [setup.md](setup.md).
- The PC side's settings and log: [windows.md](windows.md).
- How the code is organised: [../reference/code-map.md](../reference/code-map.md).
- The protocol and the coordinate conventions: [../reference/protocol.md](../reference/protocol.md),
  [../reference/coordinates.md](../reference/coordinates.md).
