# windows/ — the receiving end

The DLLs that make the games believe their sensor is attached, fed by the app's stream. How to
install and configure them: [docs/guide/setup.md](../docs/guide/setup.md),
[docs/guide/windows.md](../docs/guide/windows.md).

## Folders

| Folder | Builds | What it is |
|---|---|---|
| `core/` | static library (x86; the base part also x64) | the receiver and the virtual Kinect, shared by everything below |
| `kinect10/` | `Kinect10.dll` (x86) | **Dance Evolution**: replaces Microsoft's Kinect runtime DLL; all 26 exports at their original ordinals |
| `spicehook/` | `l2k_spicehook.dll` (x86) | **Dance Evolution**, alternative: loaded by spice2x with `-k`, redirects the game's Kinect imports to the core |
| `openni/` | `OpenNI.dll` (x86) | **DANZ BASE**: replaces the OpenNI library it reads its Xtion Pro Live with ([openni/README.md](openni/README.md)) |
| `vp4u/` | `visionposewrapper.dll` (x64), own CMake project | **DanceAround**: replaces its VisionPose wrapper ([vp4u/README.md](vp4u/README.md)) |
| `probe/` | `l2k_probe.exe` | drives `Kinect10.dll` exactly the way the game does; the main regression test |
| `tests/` | `test_core.exe` | the virtual sensor without the network |
| `tools/` | `l2k_smoothcmp.exe` | compares `shared/`'s smoothing filter with Microsoft's |

## core/, file by file

| File | What it does |
|---|---|
| `l2kw_base.h` | what every consumer needs and nothing Kinect-specific: config, log, clock, the receiver, and the **hub** interface the receiver feeds (`hub_skeleton`, `hub_body`, `hub_depth`, `hub_color`, `hub_wanted`, `hub_rate`, …). Builds for x86 and x64. |
| `l2kw.h` | adds the Kinect parts on top of `l2kw_base.h` |
| `nui_abi.h` | the slice of the Kinect SDK 1.x ABI the game uses, declared from the documentation (not Microsoft's headers), with `static_assert`s on every size and offset the game relies on |
| `l2kw_receiver.cpp` | the L2K1 receiver: one UDP socket, one thread. Answers HELLO with CONFIG, keeps the newest skeleton / body, reassembles and decodes depth and colour, notices a silent sender |
| `l2kw_sensor.cpp` | the virtual Kinect: the hub for the Kinect side, the `INuiSensor` object and its frame textures, the events, the status callback, and the flat `Nui*` functions |
| `l2kw_convert.cpp` | `l2k_skeleton_frame` ↔ `NUI_SKELETON_FRAME` |
| `l2kw_jpeg.cpp` | JPEG → BGRX with the Windows Imaging Component |
| `l2kw_dnssd.cpp` | advertises the PC as `_l2k._udp` so the app lists it (looked up at run time; absent on old Windows) |
| `l2kw_util.cpp` | `l2k.ini`, `l2k.log`, the clock |

### Threads

The receiver owns one thread. The game calls the sensor from its own thread. They meet in the hub
(`l2kw_sensor.cpp`) under one lock: the receiver publishes the newest frame and sets the stream's
event; the game takes it and the event is reset. Events are set and reset under the same lock,
so a frame published between "no data" and the reset cannot be lost.

### How the virtual Kinect behaves

Every rule here was read from the game ([dance-evolution.md](../docs/reference/games/dance-evolution.md) §3–6):

- stream and skeleton events are manual-reset: set when a new frame is ready, reset when it is
  taken, so the game's thread does not spin;
- asking for a frame when there is none fails with `E_NUI_FRAME_NO_DATA`, never with the two
  codes the game reads as "sensor missing";
- the frame-end event is set after every frame, and at least every 100 ms while the sensor runs;
- the sensor status and the device status callback follow whether a phone is connected
  ([no-sender.md](../docs/reference/games/dance-evolution/no-sender.md));
- the elevation angle is read from the phone's tilt; setting it is accepted and ignored;
- without a depth image from the phone, one is drawn from the skeleton.

## Build and test

Visual Studio 2022 (its bundled CMake is enough). This project is **32-bit**:

```
cmake -S windows -B build/windows -A Win32
cmake --build build/windows --config Release
ctest --test-dir build/windows -C Release --output-on-failure
```

Everything lands in `build/windows/bin/Release/`. The tests:

| Test | What it checks |
|---|---|
| `l2k` | `shared/`'s unit tests and golden packets |
| `core` | the virtual sensor without the network: conversions, events, status, depth from the skeleton |
| `probe_stream` | `l2k_probe` against `Kinect10.dll` fed by `l2k_fake_sender`: 30 frames a second of all three streams with two players |
| `probe_reconnect` | the phone saying goodbye, coming back through the status callback, and going silent |
| `openni_map` | DANZ BASE: joints, silhouette, picture and projection |
| `openni_probe` | `openni_probe` calls `OpenNI.dll` in DANZ BASE's order, two players from `l2k_fake_sender`: start-up, calibration, tracking, update time, loss, shutdown |

DanceAround's DLL is a separate 64-bit build: [vp4u/README.md](vp4u/README.md).

### l2k_probe

Drives `Kinect10.dll` the way the game's `gamekdm.dll` does ([dance-evolution.md](../docs/reference/games/dance-evolution.md) §3–6):
the same five imports by ordinal, the same call order, the same five events and
`WaitForMultipleObjects` loop, the same status handling. It prints what it receives once a second.
It loads whichever `Kinect10.dll` the loader finds: the replacement next to it, otherwise
Microsoft's from SysWOW64.

```
l2k_probe [-t seconds] [-o dir] [-v] [--check] [--sender exe] [--jpeg file] [--players n] [--reconnect]
```

| Option | Meaning |
|---|---|
| `--sender` | start this `l2k_fake_sender` against 127.0.0.1 (port from `L2K_PORT`, else 24810) |
| `--jpeg` | the colour image the sender sends; with `--check` every received colour frame is compared with it byte for byte |
| `--check` | exit 1 unless the streams meet the requirements (rates, events, contents) |
| `--reconnect` | after the first run the sender says goodbye and is started again, later killed without goodbye: the probe must see the sensor go and come back both times |

### l2k_smoothcmp

Compares `l2k_smoother_apply` with `NuiTransformSmooth` of Microsoft's `Kinect10.dll` 1.8.0.595
on the same synthetic frames ([smoothing.md](../docs/reference/games/dance-evolution/smoothing.md)).

```
l2k_smoothcmp [path\to\Kinect10.dll] [-n frames] [-noise metres] [-csv file]
```

The default DLL is `%SystemRoot%\SysWOW64\Kinect10.dll` (the tool is 32-bit).

## Try it without a phone

```
build\windows\bin\Release\l2k_fake_sender.exe -n 1 -t 3600 -j shared\tests\vectors\testcard_640x480.jpg 127.0.0.1
build\windows\bin\Release\l2k_probe.exe -t 10
```

The fake sender films its figure like the cabinet's Kinect, from 2 m up tilted −24°; `-H` and `-a`
place it elsewhere ([skeleton-panel.md](../docs/reference/games/dance-evolution/skeleton-panel.md)
explains what the game's SENSOR CHECK makes of the placement).
