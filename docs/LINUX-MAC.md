# AIPlaysAll on Linux and macOS (experimental)

Since December 2026 AIPlaysAll is also built for **Linux** (x86-64, an AppImage) and **macOS** (Apple Silicon, M1 and newer). The program is the same as on Windows: the board (ESP32 or Pico) goes into a USB port, the capture card too, and the console plays the game.

**Experimental.** These builds are made and checked by GitHub Actions with the program's own tests, without a screen. Nobody has tried them yet on a real Linux PC or Mac with a board and a capture card. Please tell us what works and what does not (the issue form "Tester report" on GitHub).

## Where to get it

In the run of the workflow **AIPlaysAll - Linux and macOS build** on GitHub (Actions), under *Artifacts*:

- `AIPlaysAll-Linux`: `AIPlaysAll-Linux-x86_64.tar.gz`
- `AIPlaysAll-macOS`: `AIPlaysAll-macOS-arm64.dmg`

Each has its SHA-256 next to it.

## Linux

1. Unpack it where you can write: `tar -xzf AIPlaysAll-Linux-x86_64.tar.gz`. The folder `AIPlaysAll` has `AIPlaysAll.AppImage` and the folders `Resources`, `Firmware` and `Scripts`. Keep them together: the program reads them, and writes its settings and logs, next to the AppImage.
2. Install what the AppImage does not bring: Tesseract (the text reader) and FUSE for AppImages. On Ubuntu or Debian: `sudo apt install tesseract-ocr libtesseract5 libfuse2`.
3. Let your user use the board's serial port: `sudo usermod -aG dialout $USER`, then log out and in again.
4. Start it: `./AIPlaysAll/AIPlaysAll.AppImage`.

The capture card works through Video4Linux (V4L2), as in Pokémon Automation.

## macOS

The Mac version is **not signed by Apple** (that needs a paid Apple Developer account). macOS therefore says that it cannot check the program the first time.

1. Open the .dmg and drag the folder `AIPlaysAll` to your Applications folder or your home folder (not only the app: the folders `Resources`, `Firmware` and `Scripts` must stay next to it).
2. Right-click `AIPlaysAll.app` and choose **Open**, then **Open** again. On newer macOS: try to open it once, then go to *System Settings > Privacy & Security* and click **Open Anyway**.
3. macOS asks for the camera (the capture card) and the microphone (its sound): allow both.

Or, in Terminal, once: `xattr -dr com.apple.quarantine ~/Applications/AIPlaysAll`.

## What is different from Windows

| Part | Linux and macOS |
|---|---|
| Programs, capture card, board, AI Play, Pokémon GO through the Pi, the watch page | The same as on Windows. |
| Several installations | Each opens its own window (on Windows they open inside the main window). |
| Writing the Pi's SD card | Linux: with Raspberry Pi Imager (`rpi-imager`), asking for the password with pkexec. macOS: use Raspberry Pi Imager yourself. |
| Streaming without OBS | Linux: NVIDIA's encoder or x264, if the FFmpeg that came with Qt has one. macOS: Apple's VideoToolbox. Not tried on a real stream yet. |
| Starting and closing OBS from the top bar | Windows only; start OBS yourself. Everything else of OBS (the connection, the scene) works. |
| Updates from inside the program | Windows only; download the new build yourself. |
| Crash report with a minidump | Windows only. |

## Remote control in the browser

The watch page works on every system. In the settings, turn on *Watch page in the browser* (and *also on the home network* for a phone). Its address, with the token, is in the log: `http://<this computer>:8770/?t=<token>`. With *Watch page, password* set, open `http://<this computer>:8770/login` on the phone and sign in with the password instead.

On the page you see each console's picture and the log, open a program of a game's list, and start and stop it. Start, Stop and Open need a header that a page of another site cannot send, the sign-in takes JSON from this page only, and five wrong passwords lock that device out for a minute.
