# Documentation

## Start here

1. [How it works](guide/how-it-works.md): what the project does and how the parts fit together.
2. [Setup](guide/setup.md): install, connect, where to stand, check that it works.

## Map

Every document in the repository, where it is, and who it is for.

```
Lidar2Kinect/
├── README.md ........................ what it is, download, state, folders                 people
├── CHANGELOG.md ..................... what changed in each release                           people
├── CLAUDE.md ........................ the working rules in short (agents load it)            agents
│
├── docs/
│   ├── README.md .................... this page: map and index
│   ├── guide/ ....................... using it                                               people
│   │   ├── how-it-works.md .......... the problem, the big picture, the design choices
│   │   ├── setup.md ................. install, firewall, connect, where to stand
│   │   ├── the-app.md ............... the iOS app: sources, settings, screens
│   │   └── windows.md ............... l2k.ini, l2k.log, troubleshooting
│   ├── reference/ ................... how it is built                                        developers
│   │   ├── code-map.md .............. folders, files, a frame's path from camera to game
│   │   ├── building-and-testing.md .. every build and test command
│   │   ├── protocol.md .............. L2K1, byte by byte
│   │   ├── coordinates.md ........... spaces, the virtual camera, skeleton and 30-joint body
│   │   ├── capture-sources.md ....... the phone's camera sources, with measurements
│   │   └── games/
│   │       ├── dance-evolution.md ... what Dance Evolution asks of the Kinect
│   │       ├── dance-evolution/
│   │       │   ├── kinect10-exports.md  Microsoft's Kinect10.dll: exports and ABI
│   │       │   ├── spice2x.md ........... how spice2x loads the game and the Kinect
│   │       │   ├── no-sender.md ......... what the game sees with no phone connected
│   │       │   ├── smoothing.md ......... shared/'s smoothing vs Microsoft's, measured
│   │       │   └── skeleton-panel.md .... sensor height and tilt as the game sees them
│   │       ├── dancearound.md ....... what DanceAround asks of its VisionPose wrapper
│   │       └── danz-base.md ......... what DANZ BASE asks of its Xtion (OpenNI)
│   └── dev/ ......................... working on it                                          maintainers, agents
│       ├── working-here.md .......... the rules: shared contract, where text goes, comments
│       ├── open-questions.md ........ what is not known yet
│       ├── log.md ................... development log, newest first
│       ├── log-windows.md ........... the Windows side's detailed log
│       └── briefs/windows.md ........ brief for the Windows agent
│
├── shared/README.md ................. the C library, file by file                             developers
├── ios/README.md .................... the Swift package and app, file by file                developers
├── ios/CLAUDE.md .................... brief for the Apple agent                               agents
├── windows/README.md ................ receiver and Kinect DLLs, file by file                  developers
├── windows/openni/README.md ......... DANZ BASE's DLL, file by file                           developers
└── windows/vp4u/README.md ........... DanceAround's DLL, file by file                         developers
```

## Guide — for players and operators

| Page | |
|---|---|
| [how-it-works.md](guide/how-it-works.md) | the problem, the big picture, the design choices |
| [setup.md](guide/setup.md) | install the app and the DLL, firewall, where to stand |
| [the-app.md](guide/the-app.md) | the iOS app: camera sources, settings, what the screens show |
| [windows.md](guide/windows.md) | `l2k.ini`, `l2k.log`, troubleshooting |

## Reference — for developers

| Page | |
|---|---|
| [code-map.md](reference/code-map.md) | the folders, the files, and a frame's path from camera to game |
| [building-and-testing.md](reference/building-and-testing.md) | every build and test command |
| [protocol.md](reference/protocol.md) | the L2K1 wire protocol, byte by byte |
| [coordinates.md](reference/coordinates.md) | spaces and axes, the virtual camera, how the Kinect skeleton and the 30-joint body are built |
| [capture-sources.md](reference/capture-sources.md) | how each camera source on the phone finds the body, with measurements |
| [games/dance-evolution.md](reference/games/dance-evolution.md) | what Dance Evolution asks of the Kinect, read from the game |
| [games/dance-evolution/](reference/games/dance-evolution) | Kinect10.dll's exports, spice2x, behaviour without a phone, smoothing, sensor placement |
| [games/dancearound.md](reference/games/dancearound.md) | what DanceAround asks of its VisionPose wrapper, read from the game |
| [games/danz-base.md](reference/games/danz-base.md) | what DANZ BASE asks of its Xtion Pro Live (OpenNI), read from the game |

## Development notes — for the people and agents working on it

| Page | |
|---|---|
| [working-here.md](dev/working-here.md) | the rules: the shared contract, where text goes, how to comment |
| [open-questions.md](dev/open-questions.md) | what is not known yet |
| [log.md](dev/log.md) | the development log, newest first: what was done, verified, and how |
| [log-windows.md](dev/log-windows.md) | the Windows side's detailed log and measurements |
| [briefs/windows.md](dev/briefs/windows.md) | the brief for the Windows agent (the Apple side's is `ios/CLAUDE.md`) |
