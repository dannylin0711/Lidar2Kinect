# DANZ BASE and its Xtion (OpenNI.dll, OpenNI 1.5)

What DANZ BASE (M-154FA, Unity 4.2.2f1 on Mono, 32-bit) needs from its ASUS Xtion Pro Live.
`windows/openni` replaces the game's `OpenNI.dll` with one fed by Lidar2Kinect.

Sources:

- **M**: the managed code, `XtionSystem_Data\Managed\Assembly-CSharp.dll` and
  `DanzBase_Data\Managed\Assembly-CSharp.dll`, read from metadata and IL. Class names below say
  where each fact is.
- **S**: the serialized scene of `XtionSystem_Data\mainData` (component settings).
- **N**: the game's own `OpenNI.dll`, 1.5.7 build 8: its exports, and its answers to
  `xnGetVersion`, `xnGetStatusName` and `xnIsTypeDerivedFrom`.
- **R**: `XtionSystem.exe` itself, run from a copy with the replacement DLL and the test sender.

No game code is reproduced here; only the facts.

## 1. Two processes

The game does not open the sensor itself (M):

- `DanzBase.exe` is the game. `XtionSystemProcessKeeper` looks for a process whose name starts with
  `XtionSystem` and otherwise starts `XtionSystem.exe -batchmode` from the game folder.
- `XtionSystem.exe` is a second Unity player with no window. It opens OpenNI, picks the players and
  writes the result to shared memory.
- The game reads only that memory. This is the default (`ReleaseCfg` sets `UseXtionMemFile` to 1, and
  the shipped `Media\releaseconfig.cfg` does not mention it).

So the replacement runs inside **`XtionSystem.exe`**: that is the program the firewall rule must
name, and the one that writes `l2k.log`. The receiver starts at `xnInit`, not when the DLL loads,
so the game process, which loads the DLL
too, never takes the UDP port or the log. It cannot reach `xnInit`: `OpenNISettingsManager::Awake`
switches itself off there when the memory file is in use (M).

The game kills and restarts the sensor process when (M: `XtionSystemProcessKeeper`,
`OpenNISystemKeeper`):

- its frame counter has not moved for 900 game frames;
- one OpenNI update took longer than 16 ms, 50 frames in a row;
- no player has been tracked for 60 s during a game, or 7200 s otherwise;
- the process has ended.

A restart is harmless to the app: it keeps saying HELLO and is answered again. It does start a new
`l2k.log`.

`XnVNITE` and the other NITE DLLs under `CoverFile\NITE` are never called by the game. With the
original they are OpenNI's plug-in for the skeleton, installed on the system. The replacement answers
the skeleton calls itself, so neither NITE, the OpenNI installer nor a sensor driver is needed.

## 2. The shared memory

`Global.XtionData`, 0xFFC00 bytes (M: `XtionMemData`). `openni_probe --watch` prints it.

| Offset | Type | What |
|---|---|---|
| 0 | int | sensor OK (OpenNI's global error state is 0) |
| 4 | int | two-player mode, written by the game |
| 8 | int | frame counter |
| 12 | int | time of the last OpenNI update, ms × 1000 |
| 16 | int | time without a player, s × 1000 |
| 20, 24 | int | start / stop the sensor's motor |
| 28, 32 | int | 1P / 2P is tracked |
| 36, 48 | float3 | 1P / 2P place: the centre of mass in mm, z negated |
| 60 | bytes | camera picture, 320×240 RGB, bottom row first |
| 307260 | bytes | silhouettes, 320×240 RGBA, bottom row first; 1P in red, 2P in green |
| 614460, 614640 | 15 × float3 | 1P / 2P joints |

A joint is OpenNI's position in mm × 0.005, relative to the torso. Order: head, neck, torso, left
shoulder, elbow, hand, right shoulder, elbow, hand, left hip, knee, foot, right hip, knee, foot. In
one-player mode the process writes the same player into both places (R).

## 3. What the process calls

`Assembly-CSharp.dll` contains OpenNI's own .NET wrapper, which declares 398 functions of
`OpenNI.dll`. They are cdecl; callbacks have no attribute and are therefore stdcall (M). The
replacement exports all 398 names: 125 do something, the rest answer with a fixed value
(`openni.def` lists which).

In order (M, confirmed by R):

| Call | What the game needs |
|---|---|
| `xnGetVersion` | at least 1.5.2.23; the replacement says 1.5.7.8 like the original |
| `xnInit`, `xnContextRegisterForShutdown` | |
| `xnFindExistingRefNodeByType` | an error while the node does not exist |
| `xnCreateAnyProductionTree` for depth, image, user | a node each. The queries carry no vendor, name or version (S) |
| `xnSetGlobalMirror(1)` | mirrored images and coordinates |
| `xnIsCapabilitySupported` | `User::Skeleton`, `User::PoseDetection`, `AlternativeViewPoint` on depth |
| `xnSetIntProperty("SkeletonHeuristics", 255)` | success: an error stops the start-up |
| `xnSetSkeletonProfile(all)`, `xnSetSkeletonSmoothing(0.5)`, `xnGetAllAvailablePoses` | success |
| `xnSetViewPoint(depth, image)` | the silhouette lies on the camera picture |

Then every update:

| Call | What the game needs |
|---|---|
| `xnWaitNoneUpdateAll` | returns at once; new and lost users are reported from inside it |
| `xnGetGlobalErrorState` | 0, or the game shows its sensor error page |
| `xnGetImageMap` | 320×240 RGB24. The game copies that size without ever setting a mode |
| `xnGetUserPixels(0)` | 320×240 16-bit user ids, 0 where nobody is |
| `xnGetUserCoM`, `xnGetSkeletonJoint` | mm. A torso confidence of 0.5 or less drops the whole frame; a z of 0 counts as no joint |

The metadata structs that `xnGetUserPixels` fills belong to the caller, including the two nested ones
it points to; the DLL writes through those pointers and never replaces them.

**From a new user to a tracked player** (M: `NIPlayerManager`, `NIPlayerCandidateObject`): the
"new user" callback; the manager waits until the user stands in the play area (section 4); it asks for a
calibration; the "calibration complete" callback with status 0 lets it start tracking. No pose is
asked for. Status 9 is ignored, any other failure is retried. The replacement completes a calibration
at the next update that sees the body, so a player is tracked about 50 ms after
stepping into the area (R).

**How the replacement answers:**

- A user is a skeleton slot of the stream, id = slot + 1. It appears once the app tracks it and is
  lost when its slot empties or changes tracking id.
- While a body is known but not tracked in a frame, its joints stay where they were with confidence 0.
- Without an app connected the sensor is still there and sees nobody. There is no "missing sensor" mode:
  the sensor process does not retry after a failed start.
- `AbortCalibration`, `StopTracking` and `Reset` succeed for a user who has just left, because the
  game deselects a player after losing them.
- Handles are never freed, because the wrapper's finalizers may still use them after a shutdown.
- Joint orientations are reported as unknown. Nothing the process hands to the game uses them.

## 4. Where the player must stand

`NIPlayerManagerDanzBase` takes on the nearest user whose centre of mass is inside a box, in
one-player mode either of two (M; mm from the sensor, y within ±1500):

| Mode | Sideways | Distance |
|---|---|---|
| one player | ±800 | 1700–3100 |
| one player, nearer | ±500 | 0–2500 |
| two players | ±1000; 1P is at x < 0, 2P at x > 0 | 1700–3100 |

A player who has been taken on may stray 50 mm further out on each side. Two more limits come from
the game itself: the "step back" message shows nearer than **2000 mm** (`PyCheckObj`),
and hand gestures in menus only work beyond 1500 mm (`HandCursor`).

`l2k_map_params_set_game(…, L2K_GAME_DANZ_BASE)` therefore keeps a player at 2.10–3.00 m and
±0.70 m, or puts them at 2.55 m (two players ±0.50 m), never more than 0.45 m from there
([coordinates.md §4](../coordinates.md#4-skeleton)).

## 5. Joints

With mirroring on, +x is the player's right: the same axes as Kinect skeleton space, in millimetres.
The game treats the right hand as the one that swings out towards +x, and the left towards −x
(`HandCursor`), which is the player's own right and left.

NITE has 15 joints. How they are made from the 20 Kinect joints:

| NITE | From |
|---|---|
| head, shoulders, elbows, hips, knees | the same joint |
| neck | shoulder centre |
| torso | the middle between the shoulder line and the hip line |
| hands, feet | the Kinect hand and foot, not the wrist and ankle |

The torso matters most, because every other joint is judged relative to it. The game divides each
joint's offset by half the distance between the shoulder line and the hip line (`SkelPlayer`).
With the torso in the middle, the shoulders are at +1 and the hips at −1. That this is where NITE puts
its torso is an inference from the scaling, not a measurement.

**Judging** (`SkelMatchCalc`) is flat: x and y only, in those units. A target is hit when a joint
is within 1.2 units (head 1.0), roughly 30 cm. Either hand, elbow or foot counts. "Turned" means the
shoulders are less than 0.5 units apart sideways.

The smoothing the game asks for (0.5) is accepted and not applied: the app's joints are already
filtered, and more would only add delay.

## 6. Tested

`XtionSystem.exe` from a copy of the dump, with the replacement DLL and `l2k_fake_sender` (R,
2026-12-24):

- it starts without errors in its log, reports the sensor as OK and tracks one and two players;
- two-player mode puts the left player in 1P and the right one in 2P, each with their own silhouette;
- the picture and silhouettes in the shared memory are upright, in the right colours and in place;
- 25 updates a second of 0.02–0.03 ms, worst 1.7 ms (the limit is 16);
- when the sender stops, both players are lost; when it comes back, the player is tracked again.

Not run: `DanzBase.exe`, a song, and the app with this DLL. The app has had DANZ BASE's play area
and standing points since 2026-12-25 (checked by the Mac's tests only).

## 7. Open

1. Where NITE puts the torso, neck, hands and feet compared with section 5.
2. Whether unsmoothed joints are steady enough for the menus.
3. Whether 1P and 2P keep their sides when two people cross.
