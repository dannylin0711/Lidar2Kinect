# The PC side: settings, log, troubleshooting

Each DLL (`Kinect10.dll`, `l2k_spicehook.dll`, `visionposewrapper.dll`, `OpenNI.dll`) reads an optional
`l2k.ini` from its own folder and writes `l2k.log` there. Every setting is optional; the defaults
are what was tested in the games.

## l2k.ini

### `[l2k]` — the receiver (all DLLs)

```ini
[l2k]
port=24810          ; UDP port to listen on
log=l2k.log         ; relative to the DLL's folder; "none" = no log
dnssd=1             ; advertise the PC on the network so the app lists it (Windows 10 1809+)
name=               ; the name the app shows; default: the computer's name
verbose=0           ; 1 = log every call the game makes, not only the 5-second summaries
```

Dance Evolution (DanceAround's DLL ignores these; DANZ BASE's uses the last three, and always shows a
sensor that sees nobody while no phone is connected):

```ini
no_sender=missing   ; missing | idle — what the game sees while no phone is connected (below)
depth=auto          ; auto | sender | skeleton — where the depth image comes from:
                    ;   auto: the phone's depth image while it sends one (< 0.5 s old),
                    ;         else a silhouette drawn from the skeleton
depth_mode=players  ; players | full — ask the phone for depth on the player only (small), or everywhere
color_quality=0     ; JPEG quality to ask of the phone, 1..100; 0 = the app's default
```

**`no_sender`** — `missing` (default) behaves like an unplugged Kinect: the game shows a sensor
error until the phone connects, then recovers by itself within a second. `idle` always shows a
sensor that sees nobody, so the game never shows a sensor error. Both were seen in the game
([details](../reference/games/dance-evolution/no-sender.md)).

### `[vp4u]` — DanceAround

```ini
[vp4u]
no_sender=idle        ; idle: cameras always reported active, empty frames until the app connects
                      ; missing: cameras reported inactive without the app (the game shows error 11/12)
rate=60               ; body frames a second to ask of the app (the original cameras ran at 60)
body=1                ; ask for the 30-joint body; 0 = skeleton only, the extra joints made up on the PC
phone_x=0.55          ; metres, the phone's place along the game's x axis (0.55 = centre of the play area)
phone_z=0             ; metres, along the depth axis: 2.3 − (your distance from the phone)
phone_height=auto     ; metres above the floor; auto = from the app's floor estimate
default_phone_height=1.0 ; used while auto has no floor estimate yet
camera_height=auto    ; metres, the height of the game's origin; auto = read from the game's
                      ;   VisionPoseForUnityConfig.json (LeftCameraPose.Y), else 1.16
yaw=0                 ; degrees about the vertical, if sideways steps come out diagonal
mirror_x=0            ; 1 swaps the player's left and right
video_width=480       ; size of the placeholder camera picture (test mode, play video)
video_height=480
calibration_file=dev/nvram/stereo_cam.yml ; written so the game sees its cameras as calibrated; "none" = never
pin_d3d10warp=1       ; keep Windows' D3D10Warp.dll loaded (works around a crash when a song starts)
```

### Environment variables

`L2K_INI` (another ini file), `L2K_PORT` and `L2K_LOG` override the file. The tests use them to
stay off the default port.

## l2k.log

Rewritten at each start. Lines look like `[seconds thread] text`.

- **`receiver: …`** — a phone appearing (its address, name, what it can send), the streams asked
  for, the phone leaving (goodbye or 3 s of silence), and every 5 s: frames received per stream,
  packets lost or late, pictures that failed to decode.
- **`status: …`** (Dance Evolution) — the phone coming and going, and what the game was told.
- **`game: …`** (Dance Evolution) — every call that changes state (initialise, open a stream,
  tracking on or off, tilt set, shutdown) and every 5 s a summary of the frames the game took.
- DanceAround's DLL logs the game's calls (`Initialize`, cameras, calibration, analysis start
  and stop) and every 5 s the pose frames per second and bodies per frame. It writes the same
  lines, prefixed `l2k:`, into the game's own log (`game\dev\raw\log\output_log.txt`). If it cannot
  write `l2k.log` next to the DLL (spice2x redirects the game's files), it writes
  `dev/raw/log/l2k.log` inside the game's file system instead; the game log says where.

- DANZ BASE's DLL logs `game: …` lines for the nodes the game creates, each player found, tracked and
  lost, and every 5 s the updates per second and how long they take. The log starts afresh whenever
  the game restarts its sensor process.

A good Dance Evolution start looks like: `NuiGetSensorCount -> 0`, `HELLO from …`,
`status: sender present -> device status callback`, `NuiGetSensorCount -> 1`, `NuiInitialize(0xb)`,
two `NuiImageStreamOpen`, `NuiSkeletonTrackingEnable(…)`, then about 150 frames per stream per 5 s.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| The app gets no answer; `l2k.log` has no `receiver:` line | Firewall rule missing, the network is not set to Private, or the phone's Local Network permission is off ([setup](setup.md#2-let-the-phone-reach-the-pc)) |
| The PC is not listed in the app | Bonjour advertising needs Windows 10 1809 or later; type the PC's address instead |
| Dance Evolution shows a sensor error | No phone connected (expected with `no_sender=missing`; it clears when the app connects) |
| The player is not taken on in Dance Evolution | Standing outside 1.8–3.2 m / ±1.25 m; turn on "Fit me into the game's play area" or "Best position" in the app |
| DanceAround: `CameraErrorUncalibrated 5-1503-1001` | The calibration placeholder was not written; leave `calibration_file` at its default |
| DanceAround crashes when a song starts (`D3D10Warp.dll_unloaded`) | `pin_d3d10warp=0`; set it back to 1 |
| DanceAround does not see the player | Not about 2.3 m from the phone, or the phone not centred; adjust `phone_z` / `phone_x` |
| Left and right swapped in DanceAround | `mirror_x=1` (not yet confirmed with a person either way) |
| DANZ BASE shows its sensor error page | `XtionSystem.exe` did not start, or stopped: look for `l2k.log` next to it. No `game: xnInit` line means the replacement `OpenNI.dll` is not the one loaded |
| DANZ BASE does not take the player on | Standing outside 1.7–3.1 m / ±0.8 m |

## Building and testing

See [../reference/building-and-testing.md](../reference/building-and-testing.md).
