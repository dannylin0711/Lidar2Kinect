# The app

Lidar2Kinect runs on an iPhone or iPad and turns its camera into the body tracker the game expects.
It sends what it sees over the local network to the PC running the game. Installing it and the PC
side: [setup.md](setup.md); the PC side: [windows.md](windows.md).

The app is one page. In landscape the preview is on the left and the controls on the right; in
portrait they are stacked.

## Before you start

- The phone and the PC must be on the same network.
- On the iPhone: Settings → Privacy & Security → **Local Network** → Lidar2Kinect on. Without it the
  app cannot reach the PC.
- On the PC, the game's executable must be allowed to receive UDP on port 24810 through the firewall
  ([windows.md](windows.md)). Without it the phone seems to send nothing.
- Start the game first, then the app. The PC shows up under "Found on this network" in the Receiver
  card; tap it. Or type the PC's address (and port, 24810 by default) and tap **Connect**.

The status next to the button says how far it got: *Connecting*, *Waiting for the receiver* (the
app is calling, the PC has not answered — usually the firewall or the game is not running), or
*Streaming*.

## Which camera

Pick it under **Sensor → Camera**. Only the cameras this device has are listed.

| Camera | Use it when | What to know |
|---|---|---|
| **LiDAR depth** | you have an iPhone Pro or iPad Pro and room to stand back | Distances are measured, two players can be tracked, and the game gets a real depth image. It sees what the normal camera sees, so you stand at Kinect distances. |
| **Ultra-wide** | the room is small | Sees a whole standing person from about a metre away. One player. Distances are estimated from the picture: right in proportion, only roughly in scale. |
| **Front camera** | the game is on this device's own screen | The camera on the screen's side, so you can see the screen while you dance. One player, distances estimated as with the ultra-wide. |
| **Body tracking** | — | Apple's own body tracking. On the devices tried so far no skeleton appeared; not recommended. |
| **Test figure** | trying the connection without dancing | A generated dancer; no camera. The only choice in the simulator. |

Dance Evolution has been played with the app. DanceAround has run with the PC side's test sender,
not yet with the app. DANZ BASE: the game's sensor process has tracked the test sender; the game
has not been played, and not with the app.

**Faster camera (60 frames a second)** — shown for the ultra-wide and front cameras. At 60 frames a
second each picture reaches the game sooner (about 20 ms less on an iPad Pro). On some cameras the
fast format shows less of the room; the text under the switch says which. The app turns it on by
itself where it costs nothing; once you set it, your choice is kept. DanceAround and DANZ BASE ask for
60 frames a second: with the camera at 30 they get 30, and the app says so in orange.

## Where to put the device

Landscape, steady, facing where you dance. The device works out its own tilt; it does not have to
be level.

- **Dance Evolution:** the game only takes a player 1.8–3.2 m from the device and at most 1.25 m to
  either side. With "Fit me into the game's play area" (on by default) you can stand nearer or
  farther; the game is told you are just inside.
- **DanceAround:** the device centred in front of where you dance, camera towards you, about 1 m up.
  Stand about 2.3 m away (1.8–2.8 m), within 0.9 m of the middle. The Receiver card repeats this
  when the game is DanceAround.
- **DANZ BASE:** stand 2.1–3.0 m from the device, within 0.7 m of the middle. Nearer than 2 m the
  game asks you to step back. With two players, 1P is the one on the left as you face the screen.
  The Receiver card repeats this when the game is DANZ BASE.

Light matters: the app keeps exposures short (1/120 s) so that fast hands are not blurred, and in a
dim room the picture gets noisy.

## The settings

The game is chosen for you: the PC tells the app which game it feeds, and the texts and numbers in
the app follow it. The last game is kept while no PC is connected.

**Sensor card**

- **Upper body only** — for a camera that sees you from the waist up. Your arms and head are
  tracked; the legs are filled in standing still, so foot and step notes will miss.
- **Best position for *the game*** — the game is told you stand in the middle of its play area
  (2.5 m for Dance Evolution, 2.3 m for DanceAround, 2.55 m for DANZ BASE), in front of a level
  sensor, wherever you really are and however the device is tilted. Steps and leans are still sent;
  only your place in the room is not. For Dance Evolution and DANZ BASE you can choose 1 or 2 players
  (two players are put either side of the middle, 0.61 m for Dance Evolution and 0.5 m for DANZ BASE,
  each on the side they really stand on). DanceAround takes one player. Off by default.
- **Fit me into the game's play area** — on by default; greyed out while "Best position" is on. If
  you stand outside the game's area, the game is told you stand just inside it. Your pose is not
  changed. Off: you are reported where you really stand, and the game ignores you outside its area
  (DANZ BASE asks you to step back instead when you stand nearer than 2 m).
- **Keep the same player** — on by default. A player who is lost and comes back is the same player
  to the game, and a gap of up to half a second is not shown to the game at all. Off: someone lost
  for more than half a second comes back as a new player, as with a real Kinect.

**Receiver card**

- **Send the camera picture** — on by default. Off: the camera picture stays on the device; the game
  still gets the skeleton and the depth image, and where it would show your camera image it shows
  nothing.
- While streaming the card shows the receiver, the game, what is being sent (skeleton, 30-joint
  bodies, depth, colour), the frames a second asked for and the round trip time.

## The preview

The picker under the preview switches between **Colour** and **Depth**.

- **The skeleton** is what the game is told. Your left side is orange, your right side blue, the
  middle in the player's colour: raise your left hand and the orange arm must go up. Solid dots are
  joints the camera sees; hollow ones are filled in.
- **With the ultra-wide or front camera** the picture shows everything the camera sees. The dashed
  frame is the part the game's Kinect image shows. When "Best position" or the fit moves you, the
  frame moves with you, so that the game's picture shows you where it is told you are.
- **The small view in the top-right corner** looks down from above: the device at the bottom, the
  frame Dance Evolution's play area (1.8–3.2 m, 1.25 m either side). It shows how far each arm and
  leg reaches towards the device, which the front view cannot. It is drawn for Dance Evolution's area
  whatever the game.
- **Depth:** bright is near, dark is far; blue is outside the Kinect's 0.8–4 m (the device sees it, a
  Kinect would not); green is where the app sees a person; black is no reading. Without a depth
  sensor it shows the depth image the game gets: your silhouette at your distance, or a figure drawn
  from the skeleton.

## The readings

Under the Sensor card's switches:

- **Output** — frames a second sent to the game.
- **Bodies tracked** — how many players are being sent.
- **Tilt** — the device's tilt in degrees, positive when it looks upwards.
- **Height above floor** — the device's height, estimated from your feet; "not known yet" until it
  has seen them.
- **Distance** — how far you stand from the device. A line below says where the game is told you
  are, or warns in orange when the game will not take you there (or, for DANZ BASE nearer than 2 m,
  will ask you to step back).

## Live diagnostics

For troubleshooting. **Copy diagnostics** puts all of it, with the device's capabilities, on the
clipboard, to paste into a message. **Record 10 s** saves ten seconds of the camera in the app's
files, so the body tracking can be tested against it on a Mac.

Lines you may see with the ultra-wide or front camera:

| Line | Means |
|---|---|
| Camera frames … (… /s, … /s used), image …, roll quadrant … | frames the camera delivers and how many go to the body detector; which way the device is turned (0–3) |
| Field of view … × … | what the camera really sees, from the camera itself or from its format |
| Format … at … fps | the capture format chosen and how many there were to choose from |
| Gravity: … | where "up" is; without the motion sensors the device is assumed upright |
| Camera mounting: … | the check that the picture is the right way up (the front camera sits differently on different devices) |
| Vision 2D + 3D pose: … joints (… from the picture, … from the model), … ms | how many joints the picture showed and how many were filled in, and how long the detector took |
| Picture for Vision … | the picture the detector works on; the focal length given and the one it used (should agree) |
| Timing: picture … ms old on arrival, skeleton handed on … ms after the picture was taken … | the delay inside the device; "device hot" means the system is slowing it down |
| Seen in the picture (last … frames): … | how often each wrist and ankle was visible; low numbers mean the detector is losing them |
| Body height … (measured / assumed) | the detector assumes 1.80 m when it cannot measure you; distances are then off in proportion |
| Person mask (Vision): … | the silhouette used for the depth image |

With LiDAR depth:

| Line | Means |
|---|---|
| ARKit frames … processed … skipped as late … | camera frames, how many were worked on, and how many were too old |
| Image …, roll quadrant … | camera picture size; which way the device is turned |
| Depth map … / Depth map: none in this frame | the LiDAR reading; it appears only once camera tracking is "normal" (move the device a little at the start) |
| Camera tracking: … | ARKit's tracking state |
| Person mask (ARKit / Vision): … | the silhouette used for the player index |
| Vision: … people, … ms | how many people the detector found |
| Joints placed per person: … of 15 | how many joints got a depth |
| Seen in the picture … | as above |
| Exposure limited to 1/120 s: yes / no | whether the short exposure could be set |

The **This device** card lists what the device's camera system supports; it explains why some
cameras are missing from the list.

## When something is wrong

- **Waiting for the receiver, never Streaming:** the PC's firewall (UDP 24810), the game is not
  running, or Local Network is off for the app.
- **The game does not pick you up:** check Distance against the game's area, or turn on "Fit me into
  the game's play area". After losing you for a while Dance Evolution only takes you back inside its
  area.
- **Arms or legs point the wrong way in the top view:** with the ultra-wide or front camera, depth is
  estimated; face the device and keep the whole body in the picture.
- **Hands are lost:** more light, and keep the hands inside the picture; the "Seen in the picture"
  line shows how often they are found.
- **Left and right swapped:** raise your left hand; the orange arm must go up. If it does not, report
  it with the copied diagnostics.
