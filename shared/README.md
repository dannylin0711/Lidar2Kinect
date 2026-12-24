# shared/ — the portable core

Plain C99, no dependencies, no allocation. The iOS app compiles it through `Package.swift`; the
Windows DLLs and tools compile it with MSVC (x86 and x64). It is the **contract** between the two
sides: the packet layouts, the coordinate conventions and the golden test packets live here, and a
change to them has to be made on both sides at once ([working-here](../docs/dev/working-here.md)).

## Files

| File | What it does |
|---|---|
| `include/l2k/l2k.h` | includes everything below |
| `include/l2k/l2k_types.h` | the Kinect-shaped data: `l2k_skeleton_frame` (20 joints × 6 slots), `l2k_body_frame` (30 joints), joint and state numbers (same values as the Kinect SDK), depth pixel packing |
| `include/l2k/l2k_protocol.h`, `src/l2k_protocol.c` | the L2K1 wire protocol: encode / decode each packet type, split images into chunks and reassemble them (`l2k_assembler`) |
| `include/l2k/l2k_depth.h`, `src/l2k_depth.c` | the virtual Kinect camera: phone camera space → Kinect space, the device-roll quadrant, rendering depth + player index from a depth map and person mask, drawing it from a skeleton, the D1 depth codec |
| `include/l2k/l2k_map.h`, `src/l2k_map.c` | the mapper: anatomical joints from a capture source → Kinect skeleton frame and 30-joint body (slots, ids, hold through dropouts, floor, play-area fit, normalising, upper-body mode); the Kinect joint smoothing filter |
| `include/l2k/l2k_synth.h`, `src/l2k_synth.c` | a deterministic dancing figure, so everything can run without a camera |
| `tools/l2k_dump.c` | the smallest complete receiver: asks for streams, decodes, prints a line a second |
| `tools/l2k_fake_sender.c` | a sender without a camera: streams the synthetic figure like the app does |
| `tools/l2k_net.h` | the few socket calls the two tools need, for POSIX and Windows |
| `tests/test_l2k.c` | unit tests and the golden packets check |
| `tests/vectors/` | golden packets (`*.bin`) every implementation must produce byte for byte, and a test card JPEG |

The conventions behind these files — axes, units, how each Kinect joint is placed, the play
area — are in [coordinates.md](../docs/reference/coordinates.md); the packet layouts in
[protocol.md](../docs/reference/protocol.md).

## Build and test

macOS / Linux:

```sh
make -C shared test   # tests against the golden packets (with address and UB sanitizers)
make -C shared        # also builds build/shared/l2k_dump and l2k_fake_sender
```

Windows (also built as part of `windows/` and `windows/vp4u/`):

```
cmake -S shared -B build/shared -A Win32
cmake --build build/shared --config Release
ctest --test-dir build/shared -C Release
```

After a deliberate change to a packet layout, regenerate the golden packets with
`test_l2k shared/tests/vectors --write` and commit them with the change.

## Tools

**`l2k_dump`** — the reference receiver. It answers the sender's HELLO with a CONFIG asking for
streams, decodes everything and prints one status line a second. The Windows DLLs and the game
port follow the same steps.

```
l2k_dump [-p port] [-s streams] [-m depth_mode] [-r rate] [-k consumer_kind] [-o dir] [-t seconds]
```

| Option | Meaning |
|---|---|
| `-s` | stream bits wanted: 1 skeleton, 2 depth, 4 colour, 8 30-joint body (default 7) |
| `-m` | 0 = depth on player pixels only (default), 1 = full depth |
| `-r` | skeleton / body frames a second to ask for (default 0 = the sender's default, 30) |
| `-k` | consumer kind to announce (default 1, monitor; 5 = DanceAround, 6 = DANZ BASE, to see what the app sends them) |
| `-o` | write the newest depth image (`depth.pgm`, 16-bit mm; `players.pgm`) and colour image (`color.jpg`) there |
| `-t` | stop after this many seconds (default: run until stopped) |

**`l2k_fake_sender`** — a sender without a camera. It streams the synthetic figure (skeleton,
30-joint body, a depth image drawn from the figure, and optionally one JPEG repeated as the colour
image) and follows the same HELLO / CONFIG rules as the app.

```
l2k_fake_sender [-p port] [-n players] [-f fps] [-j colour.jpg] [-t seconds] [-H metres] [-a degrees] host
```

| Option | Meaning |
|---|---|
| `-n` | players, 1 or 2 |
| `-f` | skeleton / body frames a second when the receiver asks for no rate (default 30); a receiver that asks for a rate gets it. Images: at most 30 a second, like the app |
| `-j` | a JPEG to send as the colour image |
| `-H` | sensor height above the floor (default 2 m, like Dance Evolution's cabinet) |
| `-a` | sensor tilt in degrees, negative = looking down (default −24) |

**`test_l2k [vectors_dir] [--write]`** — runs the tests and compares against the golden packets;
`--write` rewrites them. The golden packets are built from integer arithmetic only, so every
compiler must produce and accept the same bytes.

## Try it

```sh
build/shared/l2k_dump &
build/shared/l2k_fake_sender -n 2 -j shared/tests/vectors/testcard_640x480.jpg 127.0.0.1
```

`l2k_dump -s 9 -r 60 -k 5` asks the way DanceAround's DLL does (skeleton + body, 60 a second).
