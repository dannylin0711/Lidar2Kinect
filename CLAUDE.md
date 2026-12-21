# Working in this repository

Full rules: `docs/dev/working-here.md`. Documentation map: `docs/README.md`. The essentials:

- Two agents: one on macOS (`shared/`, `ios/`), one on Windows (`windows/`). Stay in your folder:
  the Windows agent does not edit `ios/` (requests go in `ios/CLAUDE.md`), the macOS agent does
  not edit `windows/` (requests go in `docs/dev/briefs/windows.md`).
- `shared/` is the contract. A change to a packet layout, a convention in
  `docs/reference/coordinates.md` or a public header goes in one commit with the code, the tests,
  the golden packets (`test_l2k shared/tests/vectors --write`) and the document. Run
  `make -C shared test` and `swift test` (macOS) or the CMake tests (Windows) before committing.
- Facts about a game come from the game's own files (`docs/reference/games/` give addresses). Do
  not guess a behaviour: read it, or add it to `docs/dev/open-questions.md`.
- Never commit game files, decompiled game code, or Microsoft SDK headers / binaries.
- Comments stay short: what a thing is, its units and frame, and a one-line reason where the code
  would look wrong. Explanations, history and measurements go in the docs (table in
  `docs/dev/working-here.md`).
- After each piece of work, add an entry at the top of `docs/dev/log.md` (detailed Windows notes:
  `docs/dev/log-windows.md`): what was done, what was verified and how, what was not.
  User-visible changes also go in `CHANGELOG.md`.
