Part of the [AIPlaysAll roadmap](../../ROADMAP.md).

## 3. What could be added

Each idea in one row: what it is, how far it is, and what is next. **Experimental** means built and tested on the build machine, but not tried on a console. The longer history of each row (what was looked at, the sources, the dates) is in the history of this file, up to December 2026.

### The FRLG AutoStory and the Pokémon programs

| What | Status and next step | Size |
|---|---|---|
| **The lessons of a real Switch** (dayfine's [AutoStory-Lessons.md](https://github.com/dayfine/Arduino-Source/blob/frlg/mail-glitch-activation/docs/design/AutoStory-Lessons.md), MIT) | **Started.** Walks end on what the screen shows, readers are tested on re-coloured pictures, and the screen before a retry and each save card are kept (`Screenshots/AutoStory/failures/`, `saves/`). Next: stop at once when the same step fails the same way twice; read the save card and the PC after a reset. | Medium |
| **Navel Rock and Birth Island** (Lugia, Ho-Oh, Deoxys) as chapters | **Done, run on a console**: all three were caught. | - |
| **A complete Pokédex** as a goal (Pokémon HOME gives a Celebi for it) | **Started, experimental.** Catching, the PC boxes, evolutions by stone, level and friendship, trades, Day Care eggs, Tyrogue, Dratini, Unown and Porygon have segments of their own. A console run reached 163 of 175; 173 is the most one save can have. Next: the Porygon route and the vitamins. | Large |
| **Trading between two Switches** (trade evolutions, the other version) | Idea. Needs two consoles and two games. | Large |
| **Egg hatcher and breeder** (Four Island Day Care) | Idea; the AutoStory's Day Care stage does the part the Pokédex needs. | Medium |
| **The fanfare skip** in the farmers and shiny hunters | Idea. | Small |
| **RNG target search when the SID is not known** (from dayfine's fork) | **In Starter RNG, experimental** (5 December 2026): the option *Find the target myself* takes the TID and SID Helper's list, picks the shiny target with the shortest wait per shiny, and after a non-shiny hit drops the SIDs it was shiny for and picks the next. Tested with unit tests only. Next: a run on a console; the same option in Static and Gift RNG. | Medium |
| **Counts per species** in hunts, a clip at a shiny | **Done, experimental** (5 December 2026): with a game language set, Shiny Hunt Overworld, Fishing and Sweet Scent read each species from the foe's box and count it on the page and in the log (`PokemonFRLG_SpeciesTally`); the clip at a shiny was already there. Not tried on a console. | - |
| **The emulator mGBA as a console** | **Started, experimental**: controller "TCP: mGBA Link" and video "mGBA Link" ([mGBA/README.md](../../mGBA/README.md)); the bridge reads memory (team, badges, Pokédex, money) for AI Plays (`AIPlaysAll_FrlgMemory.*`). Next: save states as checkpoints, recorded runs in CI, the AutoStory and the hunts reading memory. | Medium |
| **Nugget Bridge as the story's source of money** | Idea. | Medium |
| **A second sign of a shiny**, next to its sound | Idea: the sparkles, or the species' colours. | Medium |
| **The AutoStory's readers tested on stored pictures** | **Partly done** (issue #16): 121 tests in every build, on upstream pictures re-coloured 10 ways (`PokemonFRLG_AutoStoryReaders_Tests.cpp`). Next: pictures of the load menu and the naming screen from a console. | Small |
| **Tester pictures kept as tests** | **Started** (4 December 2026): `SerialPrograms/TesterPictures/` and `add_picture.py`. Next: the testers' own frames (the gym exits of Brock and Surge). | Small |
| **Recorded runs replayed as tests** | **Started**: `SerialPrograms/FrameReplay/` with three watchers (`AIPlaysAll_FrameReplay.h`). Next: real cases from a console or mGBA. | Small |

### Consoles and controllers

| What | Status and next step | Size |
|---|---|---|
| **Other consoles as outputs** (PS3, original Xbox, Xbox 360, PlayStation Classic, the retro consoles through BlueRetro, the Wii U, the iPhone) | **Started, experimental, not tried on any of them.** Each has a tile in the setup and a list with AI Plays and Macro: see [CONSOLES.md](../CONSOLES.md). The board firmware is Pokémon Automation's and closed, so these go through what it already offers (the ESP32-S3 as a HORIPAD, OGX-Mini, BlueRetro) or without a board (the Wii U with Vanilla). Next: a first try on each, above all whether a wireless board pairs with BlueRetro. | Large |
| **PS4 and PS5, Xbox One and Series** | **Started, experimental**: through Remote Play (the board as the computer's pad) or direct through a bought Brook Wingman. These consoles authenticate their pads, so no board of our own can be one. | Large |
| **3DS, Vita, Steam Deck and PC** | **Started, experimental**: the 3DS over Luma3DS InputRedirection and NTR-HR, the Vita over vita-agent-bridge, the Steam Deck and PC with the ESP32-S3 as a USB pad. | Medium |
| **The quickest controller on every console** | **Started**: the setup marks the fastest route and the Consoles panel opens with it. Next: NS2 Wired Pro Controller by default on a Switch 2 (waits on Pokémon Automation), Android through scrcpy, a virtual pad for the PC, firmware of our own on the ESP32-S3, a wired route for retro, an Xbox Adaptive Controller or Titan Two to try. | Medium to large |
| **A setup for every way of connecting** | **Started, experimental**: a page for the Wii U, Vita and 3DS, and for a modded Switch with sys-botbase (`SYSBOT_HOST`); the page *Other controllers* explains the routes without code (Titan Two, TAStm32, XAC, a virtual pad, Joypad OS) and says the Titan Two plays the scripts that Macro writes. Next: TAStm32 as a controller (the movie files are read already, `AIPlaysAll_TasMovie`). | Small |
| **Macros on every console** | **Done, experimental** (PR #53): record, save and play back, with a goal picture to stop on (`AIPlaysAll_Macro.h`). | - |
| **A strict test of the reaction time** in AI Plays | **Done, experimental**: 100 presses, none missed, p99 at most 50 ms above the median (`steadiness()` in `ClaudePlays_Calibrate.cpp`). | - |

### Games besides Pokémon

| What | Status and next step | Size |
|---|---|---|
| **Games found elsewhere** (25 finds in "AIPlaysAll: controllers per console") | **Started, experimental, none tried on a console**: Splatoon 3 (Draw a post, Tableturf Battle), Animal Crossing: New Horizons (Wish on stars, Craft in bulk), Zelda: Breath of the Wild (Snowball bowling), Pokémon Ultra Sun and Ultra Moon on the 3DS (soft-reset shiny hunt, Wonder Trade give-away), Android games (AI Plays with touches), Gran Turismo 7 as a known game. Next: Tableturf special attacks, the ACNH catalogue. | Medium |

### Streaming and watching

| What | Status and next step | Size |
|---|---|---|
| **A Twitch stream in which the chat plays along** | **Started, experimental, not tried on a stream.** The chat votes on a detour (`!detour <idea>`) that AI Plays carries out for at most 10 minutes; also the shiny alarm, speedrun mode, mystery box, chaos coins with bets, the rescue mission, a hall of fame, and what Claude may not do in FRLG. OBS and Twitch panels with Steps and Debug, **Prepare everything**, the phone straight into OBS, and a stream without OBS. All in [STREAMING.md](../STREAMING.md). Next: a real stream with the HD60 X, and the stream without OBS measured against OBS. | Medium |
| **A watch page in the browser** for every run | **Done, experimental**: setting *Watch page in the browser* opens `http://127.0.0.1:8770/` with the picture, the log and Stop. Since 5 December 2026 also Open and Start, and a sign-in with a password on `/login`. **Linux and macOS builds** (experimental, built and tested without a screen): [docs/LINUX-MAC.md](../LINUX-MAC.md). | - |
| **A status page for the phone** | **Done** (issue #13): the agent serves it at `/` and `/status`. | - |

Left out on purpose: automating online battles on the Switch (Pokémon Champions is built around them), because that is unfair to the people on the other side. The one exception is the GO Battle League program of the phone (see [A phone as a console](03b-phone-as-console.md)).

pokebot-gen3 is under the GPL, which Pokémon Automation's license terms do not accept, so only its ideas can be used, not its code.
