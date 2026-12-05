# AIPlaysAll

<img src="IconResource/aiplaysall-logo.png" width="560" alt="AIPlaysAll: four blue direction keys around a round button with a play sign, and the name AIPlaysAll">

**AIPlaysAll plays games for you.** It watches the screen through a capture card and presses the buttons through a small controller board (or a Raspberry Pi, or the network). Run a ready-made program, record and replay a macro, or let Claude, Anthropic's AI, play toward a goal you write down.

It is a Windows program and a personal fork of [Pokémon Automation](https://github.com/PokemonAutomation/Arduino-Source)'s SerialPrograms. On the Nintendo Switch it has all of Pokémon Automation's programs, plus a program that plays the whole story of Pokémon FireRed and LeafGreen. More than a dozen other consoles and an Android phone are new and **experimental**.

Live on Twitch, where the chat votes on what it does next: [twitch.tv/aiplaysall](https://www.twitch.tv/aiplaysall).

## Start here

1. **Download** `AIPlaysAll-Windows.zip` from [releases](https://github.com/MajorLOL/AIPlaysAll/releases), unzip it into a folder of its own and run `AIPlaysAll.exe`.
2. **Follow the setup** at the first start: language, console, board, game.
3. **Read the [quick start for testers](docs/QUICKSTART.md)**: the setup, a first program and how to report a problem, on one page.

The program updates itself and keeps your settings. Problems and questions: [issues](https://github.com/MajorLOL/AIPlaysAll/issues) or the [AIPlaysAll Discord](https://discord.gg/Nph2NBR4cr), not the Pokémon Automation team.

## What works, and what is not tried yet

Every change is built and tested by GitHub Actions (the interface, the setup, every language, the update, a simulated phone, and Pokémon Automation's own image tests). But a build machine has no console, so most new parts have **never run on real hardware**.

| | Status |
|---|---|
| Nintendo Switch and Switch 2 with Pokémon Automation's programs (Pico W, Pico 2 W, ESP32, ESP32-S3) | **Works**, as in Pokémon Automation |
| FireRed / LeafGreen **AutoStory** on a Switch | **Beta**: runs on a real Switch, still stops at some places |
| The setup, the self-test, the updates, the OBS panel, an Elgato HD60 X capture card | Used on a real PC |
| **AI Plays** (Claude plays toward a goal) and **Macro**, on every console | Experimental |
| Android phone with a Raspberry Pi: Pokémon GO **Auto play** (every GO app in turn, GO Battle League) | Experimental, first runs on a real phone |
| PlayStation 3, Xbox, Xbox 360, retro consoles (BlueRetro), PS4/PS5 and Xbox One/Series, Steam Deck, iPhone, PlayStation Classic, Wii U, Vita, 3DS | Experimental, **not tried on the console yet** |
| Twitch stream with chat votes, streaming without OBS | Experimental |
| **Linux** (AppImage) and **macOS** (Apple Silicon, not signed by Apple), and remote control in the browser | Experimental, built and tested without a screen only: [Linux and macOS](docs/LINUX-MAC.md) |

Have one of these? The [hardware test list](docs/HARDWARE-TESTS.md) says what to try and what you should see.

## Which build to take

| Channel | What it is | When |
|---|---|---|
| **Stable** | A beta that ran a week without a serious report. For new users. | About once a month (none yet) |
| **Beta** | A dev build that ran two days without a new error, and was tried by hand on a console. For testers. | About once a week |
| **Dev** | Every change merged into `main` whose tests passed. For whoever develops. | Several a day |

Until the first stable build, take the newest beta, or the newest build when there is no beta yet. In the program, **About** chooses which channel it follows.

## Read more

| | |
|---|---|
| [Quick start for testers](docs/QUICKSTART.md) | Install, set up, a first program, report a problem |
| [What it does](docs/FEATURES.md) | Every feature, the setup, the languages, the phone, a Claude API key, and what differs from Pokémon Automation |
| [Consoles](docs/CONSOLES.md) | Every console: what goes in between, which buttons, what is not known yet |
| [Hardware tests](docs/HARDWARE-TESTS.md) | What to try on real hardware, item by item |
| [Streaming](docs/STREAMING.md) | OBS, Twitch and Discord |
| [Linux and macOS](docs/LINUX-MAC.md) | The experimental builds, how to open the unsigned Mac app, and the remote control in the browser |
| [Pokémon GO Auto play](docs/GO-AUTOPLAY.md) | What Auto play does, its options, and what to do when it gets stuck; [every step](docs/GO-AUTOPLAY-STEPS.md) of a run |
| [The phone](Mobile) | The Pokémon GO bot for a Raspberry Pi and an Android phone |
| [Claude in the program](SerialPrograms/Source/AIPlaysAll/ASSISTANT.md) | The Claude panel and AI Plays, and what Claude may and may not do |
| [Developing](docs/DEVELOPING.md) | Building, the tests, where the code is, translations |
| [Milestones](MILESTONES.md) | What each version (0.3, 0.4, ... 1.0) stands for, and what is left for 1.0 |
| [Roadmap](ROADMAP.md) and [changes](CHANGES.md) | What is planned, and everything that differs from Pokémon Automation |
| [Licenses](docs/LICENSES.md) | The licenses of the code, the fonts and the libraries |

The Switch hardware and its setup are the same as for Pokémon Automation: see [its documentation](https://pokemonautomation.github.io/).

## At your own risk

AIPlaysAll presses buttons for you, and a game or a console maker can see that as cheating. **Playing online with automation can get an account or a console banned.** Pokémon GO's bot is against Niantic's Terms of Service (see [Mobile/DISCLAIMER.md](Mobile/DISCLAIMER.md)); a Switch with custom firmware (sys-botbase) can be banned as soon as it goes online, so keep it offline. Do not stream automation of an online game: Twitch does not allow content that promotes cheating in online games. For the emulator (mGBA), use a copy of a game you own; this repository has no games or BIOS files. The software comes without any warranty, as the [MIT license](LICENSE) says. None of this is legal advice.

AIPlaysAll is not made, endorsed or supported by Nintendo, Game Freak, Creatures or The Pokémon Company, nor by Niantic, Sony, Microsoft, Valve or Anthropic, nor by Twitch, the OBS Project or Discord, nor by the Pokémon Automation project. Nintendo Switch, Pokémon, Pokémon GO, Claude, Twitch, OBS Studio, Discord and the names of the consoles and games are trademarks of their owners, used here only to say what AIPlaysAll works with.

## License

MIT: see [LICENSE](LICENSE). Pokémon Automation's code is Copyright (c) 2021 Alexander J. Yee; AIPlaysAll's own changes and additions are Copyright (c) 2026 MajorLOL. Folders with a license of their own keep it, and the board firmware and resources the program downloads are Pokémon Automation's, for non-commercial use. Everything else: [docs/LICENSES.md](docs/LICENSES.md).
