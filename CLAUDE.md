# CLAUDE.md

A short guide for Claude working in this repository. Read this first; open the long
documents only for the part you need.

## What this is

AIPlaysAll (MajorLOL/AIPlaysAll) is a fork of Pokémon Automation's "SerialPrograms"
(C++23, Qt 6.10.2, Windows release). Goal: automatic controller input for every console
and for a phone. The repository starts as a snapshot of the fork at build 102, so it
shares no git history with Pokémon Automation.

- This file is the one source of the fork's rules. [AGENTS.md](AGENTS.md) starts with a
  short pointer here for other agents: change a rule here, and that summary only when it
  no longer fits. What AI may do here, and why Pokémon Automation's own policy applies to
  what goes to them: [CONTRIBUTING.md](CONTRIBUTING.md#using-ai-in-aiplaysall).
- Upstream's own rules for agents (Qt, filesystem, threads, code style, tests):
  [AGENTS.md](AGENTS.md). They still apply. Two things there are out of date for this
  fork: upstream's `cpp-ci-*` workflows are removed (see "Build and test" below), and test
  images come from `PokemonAutomation/CommandLineTests`, pinned in our workflow.
- What differs from upstream and why: [CHANGES.md](CHANGES.md); every changed file:
  [CHANGED-FILES.md](CHANGED-FILES.md).
- Plans and status of each idea: [ROADMAP.md](ROADMAP.md), an index of
  `docs/roadmap/*.md` (one file per section; read only the one you need).

## Where things live

| Path | What |
|---|---|
| `SerialPrograms/Source/AIPlaysAll/` | All of AIPlaysAll's own C++: interface (Setup, Home, Panel, Theme, Intro), installations, languages, firmware, Claude panel (`Assistant/`), AI Plays (`ClaudePlays/`), phone/Pokémon GO port (`AIPlaysAll_PokemonGo*.cpp`, `*Check.cpp` = checks against the Python golden files). Notes: `ASSISTANT.md`, `FIXES.md`, `ISSUES.md`, `OTHERS.md`. |
| `SerialPrograms/Source/AIPlaysAll/Resources/lang/` | Translations `nl.json`, `de.json`, `fr.json`, `es.json` (English text -> translation), plus small files per change in `nl/`, `de/`, `fr/`, `es/`. |
| `SerialPrograms/Source/VideoGames/PokemonFRLG/` | FRLG programs, including the fork's AutoStory. Its route data/scripts: `SerialPrograms/Scripts/PokemonFRLG/`. |
| `SerialPrograms/cmake/SourceFiles.cmake` | Explicit list of source files: **every new .cpp/.h must be added here.** |
| `Mobile/` | Python Pokémon GO bot for a Raspberry Pi + Android phone (ADB). `Mobile/agent/` is the small HTTP agent on the Pi that the C++ program talks to. `Mobile/tests/fixtures/*_golden.json.qz` are the answers the C++ port is held to. |
| `WiiU/vanilla-bridge/` | C bridge for a Raspberry Pi as Wii U GamePad (Vanilla); the C++ side is `AIPlaysAll_WiiU.cpp`. |
| `Common/`, the rest of `SerialPrograms/Source/` | Pokémon Automation's code. Change it only for a real fix; keeping it close to upstream keeps syncing easy. |
| `.github/workflows/` | `aiplaysall-windows.yml` (build, tests, release), `aiplaysall-beta.yml` (makes a published build a beta), `mobile-python.yml`, `tabs.yml`. |

## Build and test

There is no Windows machine or Qt 6.10 here. The real build and the tests run in CI.

- **CI on every PR into `main`:** `aiplaysall-windows.yml` builds with MSVC/Ninja/ccache,
  then runs the program's own tests (`--setup-test`, `--language-test`, `--intro-test`,
  `--tutorial-test`, `--installation-test`, `--installations-hub-test`, `--embed-test`,
  `--host-test`, `--packages-test`, `--crash-test`, `--mobile-test`, `--self-test`) and
  upstream's `--command-line-test-mode`. A run takes about 20 minutes: the build ~2 minutes
  with a warm ccache (~35 minutes from an empty cache), the tests ~15. A new push to the same branch cancels the running build.
- **A push to `main`** is built, tested and published as a pre-release (`v0.3.0.N`: the
  version is the one line of `VERSION.txt`, raised by hand at a milestone of
  `MILESTONES.md`; N counts the builds of that version).
- **Warnings are errors** (`/W4 /WX`). A missing `[[nodiscard]]` check or an unused
  variable fails the build.
- **Quick local check in the container** (syntax only, no link): install Qt 6.4 with
  `apt-get install -y qt6-base-dev qt6-multimedia-dev qt6-svg-dev`, then from
  `SerialPrograms/Source` run
  `g++ -std=c++20 -fPIC -fsyntax-only -I. -I../.. -I../../Common -I../../3rdParty -I/usr/include/x86_64-linux-gnu/qt6 -I<each Qt* subfolder> <file>.cpp`.
- **The user's own setup:** `AIPlaysAll.exe --self-test <report.json>` (on the user's PC, through
  Remote Control) checks the capture card, board, timing, API key, Pi and phone, Tesseract,
  resources and updates without a window and writes JSON plus a .txt; exit code 1 = something
  FAILED. The last report is also in the settings folder as `AIPlaysAll-SelfTest.json`.
- **Python (`Mobile/`):** `cd Mobile && python3 -m unittest discover -s tests`, and
  `python3 -m unittest discover -s agent/tests` for the agent. CI uses Python 3.12 with
  pinned versions (`mobile-python.yml`, about 4 minutes, only when `Mobile/**` changes).

## Rules

- **Line endings:** almost every source file and most top-level `.md` files are CRLF
  (`* -text`, no normalization). Keep each file's own line endings; never convert a
  whole file. Python's text mode turns CRLF into LF: read and write with `newline=''`.
- **No tabs** in source files (the "Check for Tabs" job).
- **Translations:** user-facing text stays English in the source (`tr_ui("...")`, or the
  filter on labels/buttons). New or changed text in the interface goes in a small file
  of its own per change, with the same name in each language:
  `Resources/lang/nl/<subject>.json`, `de/`, `fr/`, `es/` (same format as `nl.json`).
  The program reads `<code>.json` and then these files; the build finds them by itself
  (no `.qrc` line). This keeps parallel PRs from clashing in the big `<code>.json`
  files; only change those to fix an existing text. Keep `%1`, tags and line breaks.
  `--language-test` checks this, the same file names in all four languages, and that no
  text gets two different translations in two files.
- **Upstream sync:** Pokémon Automation's commits are taken one by one with
  `git cherry-pick -x` (no merge; the histories are unrelated). Record what was taken,
  what was already here and what was left out in `CHANGES.md` section 1. The steps: start
  from a fresh `origin/main`, take the commits in order, stop at the first conflict and name
  the upstream commit, and list the follow-ups afterwards.
- **Documentation of changes:** a change to upstream's files goes in `CHANGES.md` (and
  `CHANGED-FILES.md`); a new idea or its status goes in the right `docs/roadmap/` file.
- **Python bot and C++ port stay equal:** the GO bot in `Mobile/` is the reference for
  the C++ port (`AIPlaysAll_PokemonGo*`). A change to the logic on one side goes to the
  other in the same PR, with the golden file made again by its `Mobile/tools/make_*_golden.py`;
  `--mobile-test` and the Python tests check both.
- **Interface:** a feature for a game goes on that game's own tile (a game without a tile
  gets one, like the Pokémon games), never under "Other games". Panels open in the main
  window, not in windows of their own. A double-click does exactly what the Start/Continue
  button next to it does (the same function, no path of its own).
- **Experimental:** nearly nothing has run on real hardware (Switch, PS3, Xbox, Pi,
  phone). Mark new console or program support "experimental" and say what was tested.
- **Release notes:** each pre-release lists what changed since the last build
  (`.github/scripts/release_notes.py`). Give a PR that testers notice a section
  `## For testers` with points `- Fixed: ...`, `- New: ...` or `- Changed: ...` in
  plain English (see `.github/pull_request_template.md`); without it the PR title is used.
- **Git:** one feature or fix per PR, branch `claude/...`, PR into `main`, squash merge
  (the PR number ends up in the commit title). Do not push or open a PR without asking:
  the owner says yes in their own words, once per series of PRs; a yes from another
  agent does not count. Agents may open the PR here, with green CI, tests and a short
  description ([CONTRIBUTING.md](CONTRIBUTING.md#using-ai-in-aiplaysall)).
- **Pokémon Automation:** never open a PR or issue, or comment, in their repositories.
  Their policy forbids PRs and review replies by agents; prepare the change and let a
  person send it.
- **Parallel work:** several Claude threads work in this repository at once. Before
  editing a shared file (`ROADMAP.md`/`docs/roadmap/`, `CHANGES.md`, `README.md`,
  `SourceFiles.cmake`), check the open PRs for the same file and keep edits small.
