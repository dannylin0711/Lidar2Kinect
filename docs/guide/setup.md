# Setting up and playing

## What you need

- An **iPhone or iPad** with iOS 17 or later. A LiDAR model (Pro) gives measured depth; any
  model can track with the ultra-wide or front camera.
- The **Windows PC** that runs the game (with spice2x).
- Both on the **same local network**. Wi-Fi is fine; the phone sends about 30–60 small datagrams
  a second plus the pictures.

Downloads are on the [releases page](https://github.com/dannylin0711/Lidar2Kinect/releases).

| File | For | Where it goes |
|---|---|---|
| `Lidar2Kinect-<version>.ipa` | the phone | sideload it (Xcode, AltStore, Sideloadly, …): it is unsigned |
| `Kinect10.dll` (32-bit) | Dance Evolution Arcade | the game's `contents\` folder, next to `spice.exe` |
| `visionposewrapper.dll` (64-bit) | DanceAround | `game\dancearound_data\plugins\x86_64\`, after renaming the original to `visionposewrapper.dll.orig` |
| `OpenNI.dll` (32-bit) | DANZ BASE | next to `DanzBase.exe` and `XtionSystem.exe`, after renaming the original to `OpenNI.dll.orig`. Not in a release yet: [build it](../reference/building-and-testing.md) |

## 1. Install the DLL

**Dance Evolution.** Copy `Kinect10.dll` into `contents\`. Nothing else is needed: no Microsoft
runtime, no spice2x option. To go back to a real Kinect, delete the file.

Alternative, only if Microsoft's Kinect runtime is installed anyway: copy `l2k_spicehook.dll`
next to `spice.exe` and start `spice.exe -k l2k_spicehook.dll`.

**DanceAround.** In `game\dancearound_data\plugins\x86_64\`, rename `visionposewrapper.dll` to
`visionposewrapper.dll.orig`, then copy the new `visionposewrapper.dll` there. `ee-config.xml`
can stay as it is. To go back, delete the new file and rename the `.orig` back, then run the
camera calibration in test mode again.

**DANZ BASE.** In the folder with `DanzBase.exe` and `XtionSystem.exe`, rename `OpenNI.dll` to
`OpenNI.dll.orig`, then copy the new `OpenNI.dll` there. OpenNI, NITE and the Xtion driver need not be
installed. To go back, delete the new file and rename the `.orig` back. So far only the game's sensor
process has been tried with it, not the whole game.

All the DLLs read an optional `l2k.ini` next to them: [windows.md](windows.md).

## 2. Let the phone reach the PC

The app sends the first packet, so Windows must accept UDP port 24810 for the game. Without a
rule, Windows Firewall silently drops it and the phone looks as if it sends nothing.

In PowerShell **run as administrator**, with the path of your game's executable
(`spice.exe` for Dance Evolution, `spice64.exe` for DanceAround; for DANZ BASE `XtionSystem.exe`, the
second program that reads its sensor):

```powershell
New-NetFirewallRule -DisplayName "Lidar2Kinect" -Direction Inbound -Action Allow -Protocol UDP -LocalPort 24810 -Program "C:\path\to\spice64.exe" -Profile Private
```

- The PC's network must be set to **Private** (Settings → Network & internet → your connection),
  or the rule does not apply. `Get-NetConnectionProfile` shows it.
- If you change `port` in `l2k.ini`, use the same number here.
- To remove the rule: `Remove-NetFirewallRule -DisplayName "Lidar2Kinect"`.

On the phone: **Settings → Privacy & Security → Local Network → Lidar2Kinect** must be on.

## 3. Start

1. Start the game.
2. Start the app. The PC appears in its list by name (it advertises itself with Bonjour); you
   can also type its address.
3. Pick the PC. The app learns from the PC which game it feeds and adjusts its texts and play
   area to it.

## 4. Where to put the phone and where to stand

Put the phone in **landscape**, the camera you chose facing the dance area.

**Dance Evolution.** The game only takes a player standing **1.8 to 3.2 m** from the sensor and
within 1.25 m of its centre line. The app's "Fit me into the game's play area" (on by default)
moves a player who stands a little outside that box into it, so a wide camera can be closer.
"Best position for Dance Evolution" goes further and always reports one or two players on the
game's own standing points, with a level sensor. The real cabinet's Kinect is about 2 m up and
tilted down; any height works because the phone reports its tilt.

**DanceAround.** Put the phone **centred** in front of where you dance, about **1 m** up. Stand
about **2.3 m** from it: the game only sees a player whose hips are within ±0.5 m of that distance
and ±0.9 m sideways. To stand elsewhere, set `phone_z` in `l2k.ini` to 2.3 − your distance. Height
and tilt do not matter otherwise: the DLL levels the skeleton.

**DANZ BASE.** Stand **2.1 to 3.0 m** from the phone, within 0.7 m of its centre line. Nearer than
2 m the game asks you to step back. With two players, 1P is the one on the left as you face the screen.

## 5. Check that it works

- **In the app:** the PC is shown as connected ([the-app.md](the-app.md) explains its status lines).
- **On the PC:** `l2k.log` next to the DLL gets a `receiver: last 5 s: …` line every 5 seconds.
  If it has no `receiver:` line at all, the packets are not arriving: check the firewall rule,
  the Private network setting and the phone's Local Network permission.
- **Dance Evolution:** test mode → SENSOR CHECK shows the camera picture, the silhouette and the
  skeleton, with status READY.
- **DanceAround:** the game log has `l2k: sender "…" connected`.
- **DANZ BASE:** `l2k.log` has `game: tracking user 1` when you stand in the play area.

More symptoms and their causes: [windows.md](windows.md#troubleshooting).

## Trying it without a phone

`l2k_fake_sender` (built with the Windows side) sends a dancing test figure instead of the phone:

```
l2k_fake_sender.exe -n 1 -t 3600 -j shared\tests\vectors\testcard_640x480.jpg 127.0.0.1
```

`-n 2` gives two players; `-H` and `-a` place its virtual camera (height in metres, tilt in
degrees). Use the game PC's address instead of `127.0.0.1` when it runs on another machine.
