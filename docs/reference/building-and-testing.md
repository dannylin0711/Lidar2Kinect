# Building and testing

| What | Where | Command |
|---|---|---|
| shared library + tests | macOS / Linux | `make -C shared test` |
| shared tools (`l2k_dump`, `l2k_fake_sender`) | macOS / Linux | `make -C shared` → `build/shared/` |
| Swift package `L2KKit` + tests | macOS | `swift test` |
| the app | macOS, Xcode | `cd ios && xcodegen generate` (only after editing `project.yml`), then open `ios/Lidar2Kinect.xcodeproj` |
| Dance Evolution and DANZ BASE DLLs (x86) | Windows, Visual Studio 2022 | `cmake -S windows -B build/windows -A Win32` |
| DanceAround DLL (x64) | Windows, Visual Studio 2022 | `cmake -S windows/vp4u -B build/vp4u -A x64` |

## Windows

```
cmake -S windows -B build/windows -A Win32
cmake --build build/windows --config Release
ctest --test-dir build/windows -C Release --output-on-failure

cmake -S windows/vp4u -B build/vp4u -A x64
cmake --build build/vp4u --config Release
ctest --test-dir build/vp4u -C Release --output-on-failure
```

Visual Studio's bundled CMake is enough. Both builds link the C runtime statically, so the DLLs
need nothing installed next to them. Both builds also compile `shared/` and its tests, so one
ctest run checks the golden packets with that compiler and bitness. The test lists are in
[windows/README.md](../../windows/README.md) and [windows/vp4u/README.md](../../windows/vp4u/README.md).

The probe tests start `l2k_fake_sender` and talk to it over loopback on port 24811 (not the
default port), so they can run while a game is listening on 24810.

## macOS

```sh
make -C shared test
swift test
```

Device builds of the app need `ios/Signing.xcconfig` (copy `Signing.xcconfig.example`). The app
in the simulator runs without a camera with the launch arguments
`-l2kSource synthetic -l2kHost 127.0.0.1 -l2kAutoConnect 1`.

## Golden packets

`shared/tests/vectors/*.bin` are packets every encoder must produce byte for byte. They change
only when a packet layout changes on purpose:

```
test_l2k shared/tests/vectors --write
```

Commit them together with the change, the document and the code on both sides
([working-here](../dev/working-here.md)).

## End to end without a phone or a game

```sh
build/shared/l2k_dump &
build/shared/l2k_fake_sender -n 2 -j shared/tests/vectors/testcard_640x480.jpg 127.0.0.1
```

`l2k_fake_sender` also feeds any of the games in place of the phone, and `l2k_probe` / `openni_probe` /
`vp4u_probe` drive the DLLs the way the games do.
