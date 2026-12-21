# Working in this repository

For anyone changing the code, people and agents alike. The root `CLAUDE.md` points here.

## Two sides, one contract

Two agents work on this project: one on macOS (`shared/`, `ios/`) and one on Windows
(`windows/`).

- **`shared/` is the contract.** A change to a packet layout, a convention in
  [coordinates.md](../reference/coordinates.md) or a public header affects the other side. Make it
  in one commit with the code, the tests, the golden packets (`test_l2k shared/tests/vectors --write`)
  and the document, and add an entry to [log.md](log.md). Run `make -C shared test` and
  `swift test` (macOS) or the CMake tests (Windows) before committing.
- **Stay in your folder otherwise.** The Windows agent does not edit `ios/`; the macOS agent does
  not edit `windows/`. Requests for the other side go into its brief: `ios/CLAUDE.md` for the
  Apple side, [briefs/windows.md](briefs/windows.md) for the Windows side.

## Facts about the games

- Facts come from the game's own files (`docs/reference/games/*` say where and give addresses).
  Do not guess a behaviour: read it, or mark it as open ([open-questions.md](open-questions.md)).
- Never commit game files, decompiled game code, or Microsoft SDK headers or binaries. ABI
  declarations are written from documentation and from what the game's code shows.

## Where things go

| Kind of text | Where |
|---|---|
| what a type, function or field is; units; coordinate frame | a short comment in the code |
| why the code looks the way it does, in one or two lines | a short comment in the code, with a link to the doc |
| how a part works, conventions, design reasons | `docs/reference/` |
| what a game does and where that was read | `docs/reference/games/` |
| how to install, configure, play | `docs/guide/` |
| measurements, experiments, history, what was verified and how | `docs/dev/log.md` (and the reference doc, if it is still true) |
| what is not known yet | `docs/dev/open-questions.md` |
| what changed in a release, for users | `CHANGELOG.md` |

## Comments

- **Write:** a one-line summary on a public type, function or field when the name is not enough;
  units and coordinate frames (`metres, Kinect space`); a short reason where the code would
  otherwise look wrong (a workaround, a number read from a game), with a pointer to the doc.
- **Do not write:** file-header essays, design history ("since 0.9.4"), measurement results,
  reports of who saw what, examples, or comments that restate the code. Those belong in the docs.
- A comment block longer than about three lines is a sign the text belongs in a document.
- Doc pointers name the file and section: `docs/reference/coordinates.md §4`.

## Keeping the record

After a piece of work, add an entry at the top of [log.md](log.md): what was done, what was
verified and how, what was not. The Windows side keeps its detailed measurements in
[log-windows.md](log-windows.md). User-visible changes also go into `CHANGELOG.md`.
