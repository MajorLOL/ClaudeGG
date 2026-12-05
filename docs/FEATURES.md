# AIPlaysAll: what it does

Every feature of AIPlaysAll, and what is different from Pokémon Automation. The short version is the [README](../README.md); how far each part was tested is there too.

A program of AIPlaysAll plays a game by itself. It watches the game (through a capture card, a stream or the device's own pictures) and presses the buttons (through a controller board such as an ESP32, a Raspberry Pi, or the network). The Nintendo Switch is supported the way Pokémon Automation supports it, with its many Pokémon programs; the other consoles and the phone are new and **experimental** (see [CONSOLES.md](CONSOLES.md)).

## Features

| | |
|---|---|
| **Programs for the Switch** | All of Pokémon Automation's programs (shiny hunting, eggs, farming, and more for most Pokémon games), plus **FRLG AutoStory**: FireRed or LeafGreen from a new game to the Hall of Fame and on, up to a Pokédex collection. See [the program's folder](../SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory). |
| **AI Plays** | In the list of every console: Claude, Anthropic's AI, looks at the screen and plays toward a goal you write down ("get to the next town"). It knows the buttons of each console by their own names, the timing of each console, and many well-known games; on the Wii U, Vita and 3DS it can also touch the screen. Runs on your own Claude API key, or without a key through a Claude Code of your own (see [below](#a-claude-api-key)). In the list of programs it is orange, with the tag "AI Play". |
| **Claude in the program** | A panel to ask about the programs. It builds or fixes a program on a branch `claude/...` that becomes a pull request, built and tested before you merge it. See [ASSISTANT.md](../SerialPrograms/Source/AIPlaysAll/ASSISTANT.md). |
| **Macro** | Record what you press (keyboard or a controller of the computer) with its timing, and play it back in rounds, slower or faster, on every console. It can stop as soon as the screen looks like a goal picture you saved. |
| **Pokémon GO Auto play** | An Android phone with a Raspberry Pi in between. One program, **Auto play**, plays every Pokémon GO app on the phone in turn (spin, catch, gifts, Team GO Rocket, the GO Pass rewards, the daily run), from a start time and for at most the minutes you set, with GO Battle League first if you want. See [the phone](#a-phone-pokémon-go). |
| **Consoles panel** | A page per console in the program: what you need, how it connects, the steps, the reaction time, the games, and what to do when it does not work. **Set up this console** opens the setup for it. |
| **Setup and tour** | The first start leads through the language, the console, the board (with a video of each board, and the installation of its drivers and firmware from the menu) and the game. A tour of six steps then shows the screen. See [below](#the-setup-and-the-languages). |
| **Automatic updates** | The program finds a newer build of this repository, shows what is new in it, downloads it, checks it and installs it, keeping your settings and going back to the old build if something fails. It follows the **betas**, builds that were tried by hand on a console first, about one a week; About can set it to **every build**, each change as soon as it is built and tested, several a day. A build older than v0.2.0.31 cannot update itself: download the newest one once by hand and copy the old `UserSettings` folder into it. |
| **Several installations** | Several consoles side by side, each a process of its own with its own settings, capture card and board, shown inside the one main window (no second window on the taskbar). The button with four squares in the top right corner opens the overview, with a miniature of each, where an installation is opened, closed or removed. |
| **Five languages** | English, Dutch, German, French and Spanish, and a file of your own. |
| **Test log zip** | After a program stops with an error, one zip in the folder `Debug` holds the debug report, the error pictures, the end of the log and the last save; Explorer shows it. **Save .zip** under the output log makes one by hand. The Pokémon GO bot makes one too when it has to restart the game three times in 30 minutes. |
| **Run health** (experimental) | While a program runs, the program measures its memory, the processor, its threads, the free disk and the frames a second of the capture card and the phone every 10 seconds. A quiet line next to *Output log* turns orange, and the log warns once, when something runs away; **Copy for Claude** and the test log zip (`run-health.csv`) carry the numbers. |
| **Self-test** | **About**, then **Run the self-test** (or `AIPlaysAll.exe --self-test report.json`) checks the capture card, the board, the timing, the API key, the Pi and the phone, the resources and the updates, without pressing anything. |
| **Reaction time** | Where the time goes between a press and the picture of its result, on every route (wired and wireless boards, capture cards, Remote Play, the phone, AI Plays), what AIPlaysAll does about it and what you can do yourself: [LATENCY.md](../SerialPrograms/Source/AIPlaysAll/LATENCY.md). AI Plays measures the timing of a console first. |
| **Capture cards** | Every card Windows lists as a video input works. The program knows about 30 by name: the log and the self-test say whether it needs a driver and what is best for it, and a card that gives 4K at 30 and 1080p at 60 gets 1080p at 60. The card's sound is taken from the same USB device. See [CAPTURE-CARDS.md](../SerialPrograms/Source/AIPlaysAll/CAPTURE-CARDS.md). |
| **Twitch stream** (experimental) | The chat votes on a detour (`!detour <idea>`) from an auto play; AI Plays carries it out for at most 10 minutes, then the auto play goes on. The top bar has **Start stream** and the logos of OBS, Twitch and Discord, which open their settings; **Prepare everything** makes the whole scene in OBS in one click. See [STREAMING.md](STREAMING.md). |

<img src="images/programs-page.jpg" width="720" alt="The programs of FireRed and LeafGreen in AIPlaysAll: the list with AI Plays tagged AI Play, the place for the capture card's picture, the checks, the output log and a timeline">

<img src="images/consoles-panel.jpg" width="720" alt="The Consoles panel of AIPlaysAll: a table of every console with the board, the video, the reaction time and the status of each">

*The programs of a game, here FireRed and LeafGreen, and the Consoles panel. Pictures that the build itself takes on GitHub Actions (`--ui-screenshots`), on a machine without a capture card or board. In the first picture the name AI Plays was put in by hand after the program was renamed from Claude Plays.*

## The setup and the languages

The first start goes through a setup in the style of the intro. Menus wait for your choice (mouse or keyboard). Settings can open the setup again.

- **Language.** English is the default. Dutch, German, French and Spanish come with the program; **Other** reads your own file, `Languages/custom.json`. A language applies at once and can be changed in Settings. German, French and Spanish are machine translations, so corrections are welcome. Names of programs and games, and the game terms that a program reads from the screen, stay English.
- **Console.** The Switch or Switch 2, an Android phone, or one of the experimental consoles (see [CONSOLES.md](CONSOLES.md)). The link **Compare the consoles** shows them side by side. For the Switch the choice is only kept; the programs detect the console themselves.
- **Microcontroller.** Raspberry Pi Pico W, Pico 2 W, ESP32 and ESP32-S3 get their steps in the program, with a video of each, and the installation (drivers, firmware, flashing) can be done from the menu. The steps are those of the [Pokémon Automation Setup Guide](https://pokemonautomation.github.io/SetupGuide/index.html). On a Switch whose board already works, the setup skips this.
- **Firmware.** The firmware of the boards is Pokémon Automation's (for non-commercial use). It is not in the zip: the program downloads it from Pokémon Automation's [Packages](https://github.com/PokemonAutomation/Packages/tree/master/Firmware) at its first start, at the commit the build lists, and checks each file by its SHA-256.
- **Game and program.** After the setup comes the choice of the game, then of its program, with the live picture (four layouts, top right next to the picture, up to a picture that fills nearly the whole page), the checks, the log (with **Copy for Claude**, a text that is ready to paste into Claude) and the program's options next to it. The name **Output log** opens the whole log, with a search and a **Copy** button.

## A Claude API key

AI Plays and the Claude panel talk to Anthropic's Claude. Two ways:

1. **Your own API key.** Make one in [Anthropic's console](https://platform.claude.com/docs/en/get-api-key): "Connect to the Claude API", then "Somewhere else", then "Create API key", leaving **Scope** on a workspace as it comes ("Default workspace"). Paste the key in the Claude panel. The API is billed by Anthropic per token; a subscription to the Claude apps does not pay for it.
2. **Without a key, through Claude Code.** With a Claude subscription and Claude Code, set **Who plays** to "Claude Code plays" in AI Plays. The program starts a small local server, and the command that adds it to Claude Code (once) is in `UserSettings/AIPlaysAll-Mcp-Connect.txt`.

The details, with a key of more than one workspace and what Claude may and may not do: [ASSISTANT.md](../SerialPrograms/Source/AIPlaysAll/ASSISTANT.md).

## A phone: Pokémon GO

The Pokémon GO bot for a Raspberry Pi and an Android phone is in [Mobile](../Mobile). The phone hangs on the Pi by USB (ADB); the small [agent](../Mobile/agent) on the Pi gives AIPlaysAll the picture of the phone and takes its taps and swipes. Everything here is experimental.

- **No Pi yet?** On the page of the Raspberry Pi in the setup, **Prepare an SD card** writes Raspberry Pi OS Lite to a card, with the name, the password and the Wi-Fi you give. At its first start the Pi installs the agent itself, and AIPlaysAll fills in its address and token. When the Pi's name is not found on the network, **Test the connection** looks for the Pi itself and offers its address. The Pi updates its agent to the build of AIPlaysAll by itself.
- **Programs.** **Auto play** does it all: every Pokémon GO app on the phone one after the other (spin, catch, gifts, Team GO Rocket, the GO Pass rewards, the daily run, and Community Day and Spotlight Hour when they are on), from a start time and for at most the minutes you set. **GO Battle League first** is off by default: those battles are against real players, so never on a stream. The live picture of the phone, about ten pictures a second (agent 0.5.3 and later), is on the page. How to use it and what to do when it gets stuck: [the Auto play guide](GO-AUTOPLAY.md) and [its steps](GO-AUTOPLAY-STEPS.md).
- **AI Plays on the phone.** Claude does not touch buttons for buying, signing out or deleting, and in Pokémon GO not for transfer, evolve, power up, trade, discard or battles against players (the checkboxes *What Claude may not do*).
- **Who plays.** The bot was written in Python and runs on the Pi. More and more of it is ported to C++ and held to the Python bot's answers, so that AIPlaysAll plays it itself and the Pi only gives the picture and the taps. AIPlaysAll pauses when the phone or the Pi gets hot.
- **On stream.** The phone's picture and sound can go straight into OBS, without a capture card: see [STREAMING.md](STREAMING.md#the-phone-in-obs).

Automating Pokémon GO is against Niantic's Terms of Service; use it at your own risk.

## What is different from Pokémon Automation

| | |
|---|---|
| **Interface** | A new window made of the screens of the setup: the games, the programs of a game (with the live picture, the checks, the log and the options) and the program itself. Two themes, Night and Day, in quiet grays with the blue of the logo for what is pressed and selected, and Claude's orange only where an AI plays; the old looks are still there as "Classic". The games and the programs have a search field: just start typing. |
| **Intro** | A short film at startup. Settings or `--no-intro` turns it off. |
| **Experimental programs** | New programs and options that have not run on a console yet carry the tag "experimental"; AI Plays carries the orange tag "AI Play" instead. How far each was tested: the [roadmap](../ROADMAP.md), sections [6](roadmap/06-what-people-ask-for.md) and [7](roadmap/07-world-records.md). |
| **Fixes** | Fixes for bugs found in a review of the whole code: [FIXES.md](../SerialPrograms/Source/AIPlaysAll/FIXES.md). Pokémon Automation's open issues and where this fork stands on each: [ISSUES.md](../SerialPrograms/Source/AIPlaysAll/ISSUES.md), [OTHERS.md](../SerialPrograms/Source/AIPlaysAll/OTHERS.md). |
| **Less load** | A page where nothing moves is drawn 10 times a second instead of 60, without redrawing the video. Pictures of the screen are made without Qt's `QVideoFrame::toImage()`, which on some computers grows the memory by up to 1.6 GB an hour, and *Run health* (above) warns when the memory keeps growing. |
| **Builds** | Each build starts once on the build machine, as on a computer that never ran it, goes through its pages and saves a picture of each. A build that fails is not published. |
| **Left out** | Pokémon Automation's check for a new version (AIPlaysAll updates from this repository instead), Discord Rich Presence by default (it is in the Discord panel now, off until you switch it on), and the Discord bot and Social SDK in the Windows build. |

Everything that differs, with the reason for each change: [CHANGES.md](../CHANGES.md); every file that differs: [CHANGED-FILES.md](../CHANGED-FILES.md).
