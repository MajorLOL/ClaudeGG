Part of the [AIPlaysAll roadmap](../../ROADMAP.md).

## 5. Keeping up with Pokémon Automation

The branch takes Pokémon Automation's changes commit by commit (`git cherry-pick -x`), since this repository starts as a snapshot and shares no history with it; what was taken last is in [CHANGES.md](../../CHANGES.md), section 1. AIPlaysAll's own code sits in one folder (`SerialPrograms/Source/AIPlaysAll`) to keep those merges small; the files it changes elsewhere are the main window, the program list, the theme option, the global names and the handful of files of the fixes.

The fixes and the video frame conversion are separate commits, so that they can be offered to Pokémon Automation one at a time (its rules: new contributors at most two open pull requests, opened and answered by a person).

### What Pokémon Automation is working on (read on 28 November 2026)

From the channel #program-development of Pokémon Automation's Discord, 7 to 28 November 2026:

- **Home Box Sorter, new navigation** (dolphincurry): it moves through the boxes in the box view or the page view, and sorting 100 boxes (about 2,500 swaps) took 12.4 hours instead of 29.2 in its first test. Not on upstream's main yet. Take it with `git cherry-pick -x` once it is.
- **BDSP AutoStory** (Butters): not finished, but it can be tested from a pull request to upstream's packages repository. It comes in small pieces (OCR dictionaries, a menu cursor detector).
- **The structure of an AutoStory**: upstream (jw) does not want an AutoStory driven by JSON data; new ones follow the segments in C++ of the SV and LZA AutoStory. AIPlaysAll's FRLG AutoStory, with its route data in `SerialPrograms/Scripts/PokemonFRLG`, stays AIPlaysAll's own and is not offered upstream.
- **One language**: Pokémon Automation stays C and C++. Python is for trying things out and never goes into a release. AIPlaysAll's Pokémon GO bot moves to C++ for the same reason.
- **mGBA as a device, and the program without a window** (dayfine, in his fork and in GamePilot, MIT): FRLG played on the emulator at double speed, which found the hardest checkpoints of his AutoStory in one night. AIPlaysAll takes the idea: see section 3.
- **ONNX Runtime**: a security problem took its download offline and stopped upstream's builds for Linux and Mac (fixed with a NuGet copy, upstream PR #1928). AIPlaysAll built for Windows only then, from the copies in `3rdPartyBinaries`, and was not affected. Since 5 December 2026 it also builds for Linux and macOS (`aiplaysall-linux-mac.yml`): Linux downloads ONNX Runtime as upstream does (with the NuGet copy as a fallback), macOS uses the copy in `3rdPartyBinaries`.
- **A crash in the controller list** (the list of serial ports updated from the poller's thread): fixed in AIPlaysAll already, the update goes to the GUI thread (`SerialPABotBase2_SelectorWidget.h`).
