# AIPlaysAll: what to test on real hardware

New to AIPlaysAll? Install it first with [QUICKSTART.md](QUICKSTART.md).

Most of AIPlaysAll is built and tested by GitHub Actions on every change, but on a build machine: no console, no capture card, no board, no phone. The items below have **only been compiled and checked against made-up input**. Each one says what to do and what you should see. Tick what works, and report what does not.

Only test what you have. One item done well helps more than ten done in a hurry.

## Before you start

- Use the newest build (the program updates itself, or see the Releases page). Write the build number (`0.3.0.N`, in the title bar) in your report.
- **How to report:** in the program, the log's **Copy for Claude** button copies the log (a long one becomes a file). Open an issue on GitHub with the form **Bug report (testers)** ([new issue](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=bug_report.yml)), with: the item's number below, what you saw, the build number, and the log or the self-test report. A short screen recording helps a lot when something moves wrong.
- Nothing here changes your game's save, except where an item says so (marked **deletes the save**).

## 1. The computer, the capture card and the board

- [ ] **1.1 Self-test.** Do: run `AIPlaysAll.exe --self-test report.json` (or ask Claude's panel to run the self-test). Expect: a `report.json` and a `.txt` next to it; every line PASSED or SKIPPED, and exit code 0. A FAILED line names its part.
- [ ] **1.2 Capture card known by name.** Do: open a program with your card as the video input. Expect: the log has a line `Capture card: <your card>`, and the picture is 1080p at 60 fps (not 4K at 30) when the card can do both. Tell us your card's name if the line says it is unknown.
- [ ] **1.3 Wait times fitted to the computer.** Do: start any Switch program and let it run a few minutes; run the self-test again. Expect: the log at the start gives the measured picture (fps, age, resolution) and a wait-time factor between 1 and 3; the self-test check "Speed of the computer and the picture" gives advice that fits your PC. `AIPlaysAll-WaitTimes.json` appears in the settings folder.
- [ ] **1.4 Setup skips the board.** Do: on a fresh install with the board already flashed and plugged in, start the setup and pick Switch or Switch 2. Expect: the setup finds the board and goes straight past the board steps.
- [ ] **1.5 Input Timing Test** (FRLG, Switch). Do: in FireRed or LeafGreen, stand in the overworld and run *Pokémon FRLG > Input Timing Test*. Expect: it opens and closes the start menu a few hundred times and ends with the delay of the picture in ms (median and spread). Send us the numbers and your card.
- [ ] **1.6 Capture Card Calibration** (developer mode only; for everyone the button *Check colors* on the picture of the programs page does the same check). Do: Switch on the user-icon "Edit Background" color picker, run *Nintendo Switch > Developer Tools > Capture Card Calibration*. Expect: it walks both color pages and names your card's color profile (or prints a 3x4 transform). Send us the log lines.
- [ ] **1.7 Run health.** Do: let any program run for an hour or more. Expect: every 10 minutes a log line with the memory, the CPU, the threads and the card's fps; the line next to *Output log* stays quiet (not orange) on a computer that keeps up, and *Copy for Claude* has a block "Run health". Send us that block.

## 2. Switch programs

- [ ] **2.1 FRLG AutoStory, game options** (**deletes the save**). Do: run the AutoStory with *Start a new game* on. Expect: after the save is wiped and NEW GAME starts, the program sets Text Speed Fast, Battle Scene Off and Battle Style Set by itself before its first save.
- [ ] **2.2 FRLG AutoStory, saving with slow text.** Do: set Text Speed to Slow or Mid in the game, then run the AutoStory from a save. Expect: it waits for YES/NO when it saves and does not get stuck; going on from a save, it checks the game options first. At the end the log names the last save.
- [ ] **2.3 FRLG Level Trainer.** Do: run it with a low-level Pokémon first in the party next to grass. Expect: it battles until the level you set, then stops.
- [ ] **2.4 FRLG Box Namer.** Do: give it a short box name and run it in front of the PC. Expect: the box gets that name; no other box changes.
- [ ] **2.5 FRLG Shiny Hunt - Sweet Scent.** Do: a Pokémon with Sweet Scent first in the party, in grass; run it. Expect: a battle starts each round, runs away, and the program stops on a shiny (a long run may be needed; a few rounds without a crash already helps).
- [ ] **2.6 Splatoon 3, Tableturf Battle.** Do: start a Tableturf match against the computer, then run the program. Expect: it reads your squares as yellow/orange and the other side as blue/light blue (the log shows the board), places a card each turn, and passes when nothing fits. A wrong color read is the most likely failure: send a screenshot.
- [ ] **2.7 Splatoon 3, Draw a post.** Do: open the post drawing screen and run it with a small picture. Expect: the picture is drawn dot by dot in the right place.
- [ ] **2.8 Zelda: BotW, Snowball bowling.** Do: record one throw with *Macro*, then run the program at Pondo. Expect: it plays the game again and again with your throw.
- [ ] **2.9 Animal Crossing NH, Wish on stars / Craft in bulk.** Do: run *Wish on stars* outside on a night with shooting stars; *Craft in bulk* at a workbench. Expect: a wish on each star; the same recipe crafted until the materials run out.
- [ ] **2.10 Box Reader** (modded Switch with sys-botbase 3 only). Do: in Scarlet/Violet or Legends: Z-A, run *Box Reader (modded Switch only)*. Expect: every box listed (species, nickname, level, shiny) and matching the game.
- [ ] **2.11 Legends: Arceus Seed Finder.** Do: give it the EC, PID and IVs of a wild Pokémon (typed in, or read over sys-botbase). Expect: a seed in about half a minute, and shiny rolls that match what you see in the game.
- [ ] **2.12 FRLG Starter RNG, Find the target myself.** Do: turn on *Find the target myself*, give your TID and the SID list of SID Helper, and run it. Expect: it picks a target, and after a starter that is not shiny the log says which SIDs are ruled out (*SIDs Ruled Out*) and it picks the next; it stops at a shiny or when no SID is left.
- [ ] **2.13 FRLG shiny hunts, Encounters per Species.** Do: in Shiny Hunt Overworld, Fishing or Sweet Scent, set the game language under *Encounters per Species* and run it. Expect: *Seen this run* on the page and the log count each species that appears, and the names match the game.
- [ ] **2.14 FRLG AI Plays in another language** (Spanish, French, German or Italian game). Do: leave *Game language* on *Automatic* and start AI Plays in the overworld. Expect: it presses START and B once at the start and the log names your game's language; Claude is not let through a menu it may not use (for example the PC's release).

## 3. FireRed and LeafGreen on mGBA (no Switch needed)

- [ ] **3.1 mGBA as a console.** Do: follow [mGBA/README.md](../mGBA/README.md) (mGBA 0.10.5+, load `bridge.lua`, pick *mGBA Link* and *TCP: mGBA Link*). Expect: the game picture fills the video area, and a button pressed in the program moves the game.
- [ ] **3.2 AutoStory on mGBA.** Do: Device "GBA Emulator (mGBA)", run the AutoStory from a new game. Expect: it plays the intro and the first route like on a Switch.
- [ ] **3.3 Memory reader.** Do: run FRLG *AI Plays* on mGBA. Expect: the log after each action has the team (species, level, HP), the badges, the Pokédex and the money, and they match the game.

## 4. Nintendo 3DS (Luma3DS with InputRedirection and NTR-HR)

- [ ] **4.1 Connect the 3DS.** Do: run *Connect the 3DS* with the 3DS's address. Expect: a picture of both screens saved, and the test button pressed on the 3DS.
- [ ] **4.2 Touch screen.** Do: run 3DS *AI Plays* with a goal that needs a touch (for example, open the map in Ultra Sun). Expect: the touch lands where Claude aimed on the lower screen.
- [ ] **4.3 Ultra Sun and Ultra Moon, Shiny Hunt - Soft Reset.** Do: save in front of a standing Pokémon (a legendary or an Ultra Beast) and run it. Expect: the game soft-resets each round, the battle starts, and the log gives the time each battle takes to start; a shiny takes about 1.5 s longer and stops the program.

## 5. Phone and Raspberry Pi

- [ ] **5.1 SD card, Automatic.** Do: in the setup, *Prepare an SD card*, write it, put it in the Pi and power it with the phone plugged in. Expect: the Pi sets itself up with no typing and the setup finds it.
- [ ] **5.2 Connect the phone.** Do: run *Android games > Connect the phone*. Expect: a picture of the phone's screen saved.
- [ ] **5.3 scrcpy picture** (the default since agent 0.5.3; see [Mobile/agent/README.md](../Mobile/agent/README.md)). Do: let the Pi update itself, then open a phone program and watch the live picture. Expect: `/v1/info` says `video_source` is scrcpy; the picture lags less than before, about ten pictures a second also on a still screen, and keeps going past three minutes.
- [ ] **5.4 Phone picture in OBS.** Do: *Prepare everything* in the OBS panel while the phone runs. Expect: the phone's picture shows in the scene (browser source on port 8766).
- [ ] **5.5 Find the Pi without its name.** Do: in the setup, fill in a wrong name for the Pi and press *Test the connection*. Expect: the program finds the Pi on your network and offers *Use <address>*.
- [ ] **5.6 Pokémon GO Auto play.** Do: run *Auto play* with a start time of now and a limit of 30 minutes (GO Battle League first off). Expect: it goes through every Pokémon GO app on the phone in turn, stops by itself at the limit without an error window, and a stuck game gives a test log zip in `Debug`.

## 6. Other consoles

Each is described in [CONSOLES.md](CONSOLES.md). For any of them: do the setup for that console, then run its *AI Plays* with a simple goal in a menu, and *Measure the timing first*. Expect: the board is found, the cursor moves the way Claude asks, and the measured delay is a sensible number (tell us the number).

- [ ] **6.1 PlayStation 3** (ESP32-S3 as NS1: Wired Controller, straight in).
- [ ] **6.2 Original Xbox** (ESP32-S3 into a Pico with OGX-Mini).
- [ ] **6.3 Xbox 360** (ESP32-S3 into a Pico with OGX-Mini-2026).
- [ ] **6.4 Retro through BlueRetro** (PS1, PS2, GameCube, N64, Dreamcast). First check only that a wireless board pairs with BlueRetro at all: that is not known yet.
- [ ] **6.5 PS4/PS5 or Xbox through Remote Play** (board as the PC's pad, OBS Virtual Camera as the picture).
- [ ] **6.6 PS4/PS5 or Xbox One/Series direct** (Brook Wingman adapter).
- [ ] **6.7 Steam Deck and PC** (ESP32-S3 as a USB pad). Also *Forza Horizon > Drive on its own* on a track made for it.
- [ ] **6.8 iPhone** (ESP32-S3 as a keyboard, Full Keyboard Access on).
- [ ] **6.9 PlayStation Classic** (Pico with OGX-Mini in its PS Classic mode).
- [ ] **6.10 Wii U** (Raspberry Pi with a 5 GHz USB Wi-Fi adapter as the GamePad). Testers wanted. Steps: [WiiU/vanilla-bridge/README.md](../WiiU/vanilla-bridge/README.md). Send with your report: the AIPlaysAll log, `~/wiiu-bridge.log` and `~/vanilla-pipe.log` from the Pi, and the two pictures in the folder `WiiU`.
- [ ] **6.11 PlayStation Vita** (HENkaku with vita-agent-bridge).
- [ ] **6.12 Titan Two.** Do: record a macro with a Pro Controller, then *Macro > Write a script for a Titan Two*, and compile the `.gpc` in Gtuner IV. Expect: it compiles without errors, and on the console ZL+MINUS starts and stops the macro.

## 7. Streaming and Discord

- [ ] **7.1 OBS logo.** Do: click the OBS logo in the top bar, then again. Expect: OBS opens (in the background) and its dot turns green; the second click closes OBS and it keeps its settings.
- [ ] **7.2 Game picture in OBS.** Do: *Prepare everything* in the OBS panel with the capture card in use by AIPlaysAll. Expect: scene "AIPlaysAll game" shows the card's picture at once, without a manual refresh; sound comes through.
- [ ] **7.3 Stream without OBS.** Do: in the Twitch panel, *Stream without OBS*, give your stream key, start it. Expect: the stream is live on Twitch at 720p30 with picture and sound, and stops cleanly. Tell us the CPU use while it runs.
- [ ] **7.4 Chat detours.** Do: turn on *Let the chat deviate*, run the FRLG AutoStory and type `!detour <idea>` in the chat. Expect: the vote shows on the overlay, AI Plays carries out the winner for at most 10 minutes, then the AutoStory goes on.
- [ ] **7.5 Discord.** Do: add a webhook in the Discord panel and turn on the status. Expect: a message in the channel, and your Discord status shows what runs.
