# AIPlaysAll agent: a Raspberry Pi as the controller of an Android phone

For a Nintendo Switch, AIPlaysAll looks at the game through a capture card and presses the buttons through a
board (a Pico or an ESP32 that the Switch takes for a controller). For an Android phone the Raspberry Pi is that
board: the phone is on its USB cable, and the Pi gives the computer what the capture card and the board give
for a console: **a picture of the screen, and taps, swipes and keys.**

```
 AIPlaysAll (computer) ──network──► Raspberry Pi (this agent) ──USB (ADB)──► Android phone
   looks at the picture,              the hands and eyes:                       the game
   decides what to press              no thinking of its own
```

The agent has no thinking of its own. AIPlaysAll does the thinking, so the Pi can be a Pi Zero 2 or a 3 as
well as a 4, and the program that decides is one for all consoles. (The older bot in the folder above this one,
`gamebot.py`, does everything on the Pi, in Python; it stays here until AIPlaysAll does what it does.)

> **Automating Pokémon GO is against Niantic's Terms of Service.** Accounts that do it can be warned,
> suspended or banned. Use it at your own risk, on an account you can afford to lose. This is not affiliated
> with Niantic, Nintendo, The Pokémon Company or Google. The agent itself works for any app.

## Install

On the Pi (Raspberry Pi OS, 64-bit is not needed for the agent):

```bash
git clone --depth 1 https://github.com/MajorLOL/AIPlaysAll.git
cd AIPlaysAll/Mobile/agent
bash install-agent.sh
```

(Run the installer as yourself, not with `sudo`: it asks for `sudo` where it needs it, and the service runs as you.)
It installs `adb`, Python 3 and `ffmpeg` (for the live picture), copies the agent to `~/aiplaysall-agent`, starts it as a service on port 8765
and prints the address and the token to enter in AIPlaysAll (under the setup of a Raspberry Pi). The token is
made the first time and kept in `~/.aiplaysall-agent/token`; `aiplaysall_agent.py --print-token` shows it again.

**Updating** an agent that is installed: in the folder of the clone on the Pi, `git pull`, then `bash Mobile/agent/install-agent.sh`
again. The token stays the same, and the service is restarted with the new file. `python3 ~/aiplaysall-agent/aiplaysall_agent.py --version`
says which version is installed; AIPlaysAll's own GO Battle League needs 0.2.0 or later and says so when the agent is older; 0.2.1 taps faster (see *Speed*); AIPlaysAll's own daily run needs 0.2.3 (the list of the installed apps); 0.2.4 gives the temperatures, so that AIPlaysAll can pause when the phone or the Pi gets hot (without them it plays on, as before). 0.2.5 says whether the phone is awake and shows its lock screen, and takes that away, so that AIPlaysAll can do what the bot of the Pi does when the phone locks itself (without them it takes the phone as awake and unlocked). 0.2.6 can change the display size of the phone and put it back, and keeps the record of that, so that AIPlaysAll can let Android draw the game in the right shape on a phone whose screen is shaped differently from the one the bot is written for, as the bot of the Pi does (without it AIPlaysAll does not check the shape of the screen and plays as it did). 0.5.0: the service `aiplaysall-agent` in `~/aiplaysall-agent`, the token in `~/.aiplaysall-agent/token`. An agent older than 0.5.0 does not update itself to it: set that Pi up again with a new SD card. 0.5.1 updates itself to the commit that AIPlaysAll was built from (`POST /v1/update {commit}`), in place of the newest `main`. 0.5.2: root does the update (the service `aiplaysall-update`, from its own clone in `/opt/aiplaysall`) and puts back the USB rule (`aiplaysall-usb`); the user keeps sudo without a password only for those two and the bot, any other sudo asks for the password (`AIPLAYSALL_KEEP_SUDO=1 bash install-agent.sh` keeps it as it was). 0.5.3: the live picture comes from scrcpy's server whenever it is on the Pi (see below), with `screenrecord` when that gives no picture. 0.5.4 gives the screen as a JPEG when asked (`GET /v1/screen?format=jpeg`): the phone does not make a PNG and the Pi sends about a quarter of the bytes, which makes a screenshot about twice to four times faster (an older agent gives the PNG, as before). 0.5.5 also types `&` (`POST /v1/text`, in quotes for the phone's shell), which the search of the Pokémon storage needs (`Lapras&cp1745`): AIPlaysAll's own scan and tags of your Pokémon need it.

**A quicker live picture with scrcpy** (agent 0.3.0, the default since 0.5.3, experimental, not tried on a phone yet): the live picture comes from the server of
[scrcpy](https://github.com/Genymobile/scrcpy) (Apache-2.0, a separate project) in place of Android's `screenrecord`: less delay, no
restart every three minutes, and a still screen still sends pictures. Only its server is needed, not scrcpy itself: download the file
`scrcpy-server-vX.Y.Z` of a release (2.0 or newer) to the Pi, and install with `bash install-agent.sh --scrcpy ~/Downloads/scrcpy-server-v3.3.1`
(the version comes from the file name, and it must be exact). The agent pushes the server to the phone, starts it there with only the video
(no control: the touches stay `input`), reads it over an `adb forward` and gives the H.264 to `ffmpeg` as before. Since 0.5.3 the server that
`install-agent.sh` downloads for the sound gives the picture too (`--video-source auto`, the default), for speed: the phone makes the video
small itself (the longest side about 2.5 times the width asked for), so the Pi decodes about a third of the pixels of a full-size
`screenrecord` (a Galaxy Z Fold3 is 1768x2208), and it repeats its picture every 100 ms while the screen stands still, so a still screen
gives about ten pictures a second in place of one. When the server gives no picture twice in a row, that run goes back to `screenrecord`
(the agent's log says why); the next start tries the server again. `--video-source screenrecord` keeps `screenrecord`.
`/v1/info` says which one is used now (`video_source`).

The phone: Settings → About phone → tap *Build number* seven times → Developer options → *USB debugging* on;
connect it to the Pi and accept the question *Allow USB debugging?* on the phone (*Always allow*). `adb
devices` on the Pi must show it as `device`. The lock screen must be *swipe* or *none* for a program that
runs unattended.

## The protocol (version 1)

HTTP with JSON on the local network. Everything but `/v1/ping` and the status page needs the header
`Authorization: Bearer <token>`. It is plain HTTP: use it on a network you trust, not over the internet.

| Request | What it does |
|---|---|
| `GET /` or `GET /status` | the status page, for a browser on the network (no token: the page holds nothing secret, it asks for the token and keeps it in the tab until the tab is closed; a bookmark with `#token=...` opens it at once and takes the token out of the address). It shows whether the bot runs, the last screenshot (every ten seconds, not while the tab is hidden), today's counters (caught, fled, stops, won, lost), the GO Battle League matches of today, the switches that are on, and the end of the log. It only looks: it starts and stops nothing. One file with no address of anywhere else in it; the browser is told (`Content-Security-Policy`) to run nothing but that script and to speak to nobody but the agent, and what the agent says is put on the screen as text, never as markup |
| `GET /v1/ping` | `{"ok": true, version, features}`: is it there (no token) |
| `GET /v1/info` | `{model, android, width, height, display, version, features}`: the phone (`Override size` of `wm size` when set). `features` is what the agent can do beyond version 0.1.0: `tap_kind` (the `kind` of `/v1/tap`), `app` (`/v1/app`), `bot_file` (`/v1/bot/file`), `touch` (`/v1/touch`, 0.2.2), `app_list` (`"list"` of `/v1/app`, 0.2.3), `heat` (`/v1/heat`, 0.2.4), `power` (`/v1/power` and `/v1/unlock`, 0.2.5), `display` (`/v1/display`, 0.2.6) |
| `GET /v1/heat` | (0.2.4) `{ok, phone, pi}`: the temperature of the phone's battery in °C (`dumpsys battery`, which says it in tenths of a degree) and of the processor of the machine the agent runs on (`/sys/class/thermal/thermal_zone0/temp`, thousandths of a degree); `null` for what cannot be read (a phone that does not answer, a machine without that file). This is `read_heat()` of the bot: AIPlaysAll pauses its play from 43 °C of the phone or 82 °C of the Pi until it is below 39 / 72 °C, at most 45 minutes |
| `GET /v1/power` | (0.2.5) `{ok, awake, locked}`: is the screen of the phone on (`dumpsys power` says `mWakefulness=Awake`) and does it show the lock screen (`dumpsys window` has `mKeyguardShowing=true`, `isKeyguardShowing=true`, `mShowingLockscreen=true` or `KeyguardShowing=true`; these are the words that `keyguard_showing()` of the bot looks for). `?only=awake` or `?only=locked` asks for one of the two (the other is left out; `dumpsys window` is the slow one). A phone that does not answer is a 502, not a yes or a no; another value of `only` is a 400 |
| `POST /v1/unlock` | (0.2.5) `wm dismiss-keyguard`: the swipe lock screen goes away (a PIN or a pattern does not; the bot swipes up once more and says when it stays). 502 for a phone that does not answer |
| `GET /v1/display` | (0.2.6) `{ok, wm, record, allow, no_adapt, paths}`: `wm` is what `wm size` says (`Physical size: 1080x2340`, and `Override size: ...` when the size was changed); `record` is the text of the record of a change that the bot made (`~/gamebot_wm_override.json`; `null` when there is none), `allow` and `no_adapt` say whether the two switch files `~/gamebot_allow_unsupported` (play on a screen of any shape) and `~/gamebot_no_display_change` (never change the display size) exist, `paths` where the three are. `?only=wm` or `?only=files` asks for one part (`files` does not ask the phone). A phone that does not answer is a 502 for `wm`; another value of `only` is a 400 |
| `POST /v1/display` | (0.2.6) `{action}`: `record` (`{set: "1080x1348", time, model, was: "1080x2340"}`) writes down what is going to be changed, `size` (`{size: "1080x1348"}`) runs `wm size` with it, `reset` runs `wm size reset`, `forget` removes the record. A size is only set when the record names exactly that size (409 otherwise: there must always be a way back) and not while `~/gamebot_no_display_change` exists (409); the size has to be two numbers of three to five digits (`WxH`), the record is checked as well (400). `reset` and `forget` are always allowed. If the bot stops without putting it back: `adb shell wm size reset` |
| `GET /v1/screen` | the screen as a PNG (`X-Screen-Width`, `X-Screen-Height`) |
| `GET /v1/video?fps=10&width=540` | the screen live, about ten pictures a second (a screenshot takes one to three seconds): JPEG pictures in a `multipart/x-mixed-replace` stream (boundary `frame`, each part with its `Content-Length`). `screenrecord` (H.264) goes through `ffmpeg` on the Pi; one pipeline serves all who look, starts with the first and stops five seconds after the last, and is started again every 170 seconds (`screenrecord` ends after 180) without the viewer noticing. A screen that does not change gives the last picture again once a second. `fps` 1 to 30, `width` 100 to 2000 (a pipeline that is running keeps the values it started with) |
| `GET /v1/audio` | the sound of the phone live, for the stream in OBS (agent 0.4.0, Android 11 or newer): raw PCM, 16-bit little-endian, 48000 Hz, two channels (header `X-Audio-Format`), from scrcpy's server with sound only. `install-agent.sh` downloads that server (scrcpy 3.3.3, its SHA-256 checked), also when the picture stays `screenrecord`'s. One listener at a time: a new one ends the one before (AIPlaysAll listens and passes it on). 501 without scrcpy's server, 502 with what went wrong when the phone gives no sound |
| `POST /v1/update`, `GET /v1/update` | the agent updates itself when AIPlaysAll asks (the checkup does when the agent is older than the newest one it knows): `git pull` in the clone it was installed from (`install-agent.sh` writes its folder to `~/aiplaysall-agent/source`), then its `install-agent.sh`, in a unit of its own (`sudo -n systemd-run`, so the restart of the agent does not end it); the log is `~/aiplaysall-agent/update.log`. Needs sudo without a password, which the SD card of AIPlaysAll sets up. `GET` says whether it runs and gives the end of its log. An agent older than 0.4.0 has no update yet: update that one once by hand |
| `POST /v1/tap` `{x, y, ms, kind}` | a press of `ms` milliseconds (120): a very short tap is missed by Unity games. `kind`: `"press"` (the default), `"tap"` (a plain `input tap`, finger down and up at once: some screens of a game take this and not a press) or `"motion"` (finger down, `ms`, finger up as separate touch events, Android 11 and newer) |
| `POST /v1/swipe` `{x1, y1, x2, y2, ms}` | a swipe (300 ms) |
| `POST /v1/swipes` `{strokes: [[x1, y1, x2, y2, ms], ...]}` | up to 50 swipes one after the other in ONE `adb` command: the phone starts the next the moment one is done |
| `POST /v1/touch` `{events: [[action, x, y], ...]}` | up to 64 touch events (`DOWN`, `MOVE`, `UP`; Android 11 and later) one after the other in ONE `adb` command: a finger that is held, moved and let go, as the throw of a ball needs. Answers `{out}`, what the phone wrote (an Android that does not know these events says so) |
| `POST /v1/key` `{key}` or `{keycode}` | `BACK`, `HOME`, `APP_SWITCH`, `POWER`, `WAKEUP`, `ENTER`, ... or a number 0 to 300 |
| `POST /v1/text` `{text}` | letters, digits, spaces and `. , _ @ : / + - &`, up to 200 |
| `POST /v1/wake` | wakes the screen |
| `POST /v1/app` `{action, package}` | the Pokémon GO app of the phone (`package` is `com.nianticlabs.pokemongo` or another one that starts with that, such as the Galaxy Store one; nothing else is closed or started). `"stop"`: `am force-stop`. `"start"`: `monkey -p <package> -c android.intent.category.LAUNCHER 1` as the bot starts the game; `monkey` does not come back while the game is starting (it waits for the app, up to half a minute), so the call does not wait for it: the answer is `{ok: true}` at once and the screen can be looked at meanwhile. `"state"`: how that start is going, `{ok, running, code, error}` (`code` and `error`, what `monkey` wrote on stderr, are only set when it has ended; 409 when the game was not started). `"end"`: lets go of the start command that still runs (the game itself goes on). A new `"start"` lets go of the one before. `"list"` (0.2.3, no package): `pm list packages pokemongo`, answers `{ok, packages}` with the apps that could be closed and started, the Play Store one first (what `game_packages()` of the bot does; the daily run of AIPlaysAll plays them one after the other). This is what `restart_game()` of the bot does, in the pieces that a program on another computer needs |
| `GET /v1/bot?lines=40` | the Pokémon GO bot of `Mobile/` (`gamebot.py`, installed in the home folder as the service `spin-stop`): `{installed, running, options, throw_target, daily_time, daily_max_min, battle_app, battle_league, battle_count, today, battles, test, log}`, with the last `lines` (1 to 200) of `~/spin.log`. `today` are the counters the bot keeps for the day, as its last `(today: ...)` line of today says: `{caught, fled, stops, won, lost, day}` (zero until the bot has counted). `battles` are the GO Battle League matches of today as the log tells them: `{won, lost, list: [{time, league, result, gave_up}]}`; `test` is the part of the bot that runs or ran last: `{key, title, running, ok, result, seconds}` |
| `POST /v1/bot/start` `{options, throw_target, daily_time, daily_max_min, daily_now, battle_app, battle_league, battle_count}` | sets what is asked in the bot's control file (`~/gamebot_control.json`, as its web interface does) and starts the service (restarts it when it runs). `options` are only switches of this list, true or false: `spin`, `catch`, `gifts_open`, `gifts_send`, `daily_cycle`, `curveball`, `fast_catch`, `spin_only_when_full`, `close_when_full`, `rocket_fight`, `quests`, `bag_clean`, `buddy`, `fast_look`, `heat_pause`, `live_look`, `battle` (the daily run fights GO Battle League battles first), `battle_give_up`, `teams_weekly`. `battle_app` is empty (the Play Store app) or a Pokémon GO package, `battle_league` the league as the game names it, `battle_count` 1 to 50. `daily_now` makes the daily run begin at once. 409: the bot is not installed, or a test of it runs |
| `POST /v1/bot/stop` | stops the service, and a test of the bot that runs |
| `GET /v1/bot/tests` | the parts of the bot that run on their own, `{tests: [{key, group, title, start, what}]}`, as the bot's own `chapters.py` in the home folder lists them (empty without it) |
| `POST /v1/bot/test` `{key, ...}` | runs one part of the bot (`gamebot.py chapter <key>` with the python of `~/gbvenv`: what *Test* in the bot's web interface does): stops the service, sets what is asked (the same fields as `/v1/bot/start`), starts the part. What it says of itself (`TEST <key>: done - ...`) is its result in `test` of `GET /v1/bot`. 400: no such part, 409: not installed, no `chapters.py`, or a test runs already |
| `POST /v1/bot/test/stop` | ends that test (it says `stopped` and goes back to the map; that can take half a minute) |
| `GET /v1/bot/file?name=battle_team.json` | one of the files the bot keeps of its battles, as it is: `battle_team.json` (the team that the bot's teams step made), `battle_seen.json`, `battle_minigame.json`. Read only, nothing else of the home folder; 404 when the file is not there. AIPlaysAll takes the team from here when it plays GO Battle League itself |

Errors are `{"error": "..."}` with 400 (an argument is wrong), 401 (the token), 413, 502 (`adb` says no: the phone is
off, not authorised, or not there) or 504 (`adb` does not answer).

The bot is started and stopped with `sudo -n /usr/bin/systemctl`: the user of the agent needs a sudoers rule for
`start`, `stop` and `restart` of `spin-stop`, and nothing else. `install-agent.sh` checks one with `visudo` and writes it
to `/etc/sudoers.d/aiplaysall-agent` (the bot's web interface needs the same rule, see the page *Installation* of the wiki);
without it the answer is a 502 that says so.

What it will not do: run a program of its caller or write a file on the phone. Every argument is checked
before a command is made: only numbers, the names of keys, and text of letters, digits and `. , _ @ : / + -`
reach the phone. On the Pi, `adb` is called with a list of arguments, never a line for a shell.

## Speed

Since 0.2.1 the taps, swipes, keys and text go through one `adb shell` that stays open, instead of a new
`adb shell ...` for every one. A new one starts the adb program on the Pi, connects to the adb server and
has the phone start a shell before the tap itself begins: tens of milliseconds on a fast computer, often
100 to 200 on a Raspberry Pi. Through the shell that stays open, a tap is one line written to it.

- A command waits for the one before it to end, as it did before (the answer comes once the swipe is done).
  When the shell is busy with a long swipe, another command goes the old way at once instead of waiting.
- When the phone goes away, the command in the shell is an error (502, as before) and is never tried twice;
  the next one starts a new shell.
- `--no-shell-session` goes back to a new `adb shell` for every command.
- `aiplaysall_agent.py --measure` measures it on your own phone: it sends 20 times a key that does nothing
  (`input keyevent 0`) each way and prints the middle and slowest time. Leave the bot and AIPlaysAll stopped
  while it runs.

What else takes time with a phone:

- The command `input` itself. On older Android it starts a small Java program for every tap (about half a
  second); newer Android has `input` call `cmd input`, which asks the system directly (under 10 ms, by the
  change "Accelerate input commands execution" in Android itself). An old phone is therefore slower to tap:
  `--measure` shows it (a middle time of several hundred ms with the shell that stays open).
- A screenshot (`/v1/screen`, `screencap`) takes one to three seconds while the game runs. The live
  picture (`/v1/video`) has a new picture about every 100 ms; AIPlaysAll uses that one when it can.
- Wi-Fi between the computer and the Pi: a cable (or the Pi and the computer on the same 5 GHz network)
  keeps each request to a few milliseconds.

`aiplaysall_agent.py --help` lists the options (`--port`, `--serial` for more than one phone, `--display` for a
foldable's second screen, `--host 127.0.0.1` to listen on the Pi itself only).

## Tests

```bash
python3 -m unittest discover -s tests
```

`fake_adb.py` is a phone that is not there, `fake_systemctl.py` a service manager that is not one. AIPlaysAll's own test (`AIPlaysAll.exe --mobile-test`) starts this
agent with it and goes through the protocol with the code that AIPlaysAll uses.
