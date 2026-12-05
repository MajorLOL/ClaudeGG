# AIPlaysAll: developing

How AIPlaysAll is built and tested, where its code is, and how its translations work. Notes for Claude working in this repository: [CLAUDE.md](../CLAUDE.md). How to set the repository up on GitHub (workflows, releases, versions): [GITHUB-SETUP.md](../GITHUB-SETUP.md).

## Building

AIPlaysAll builds like Pokémon Automation's SerialPrograms: see [SerialPrograms/BuildInstructions](../SerialPrograms/BuildInstructions). The Windows builds are made by [this workflow](../.github/workflows/aiplaysall-windows.yml) with Qt 6.10.2. Every push to `main` is built, tested and published as a dev build (`v0.3.0.N`; the version comes from [VERSION.txt](../VERSION.txt) and goes up with the [milestones](../MILESTONES.md)) under [releases](https://github.com/MajorLOL/AIPlaysAll/releases).

## Tests

`SerialPrograms --ui-screenshots <folder>` starts the program, saves a picture of each page and exits; nothing is pressed on a console and no setting is saved. Its exit code is 0 when every picture was taken and every check passed. The other tests are `--language-test`, `--setup-test <folder>`, `--intro-test`, `--tutorial-test`, `--installation <name> --installation-test`, `--installations-hub-test <folder>`, `--embed-test`, `--host-test`, `--packages-test`, `--crash-test`, `--mobile-test` and `--self-test`, and Pokémon Automation's `--command-line-test-mode`; the Windows workflow runs them all on every pull request.

The Python bot in `Mobile` has its own tests (`python3 -m unittest discover -s tests`, and `-s agent/tests` for the Pi's agent), run by [another workflow](../.github/workflows/mobile-python.yml).

## Where the code is

AIPlaysAll's own code is in [SerialPrograms/Source/AIPlaysAll](../SerialPrograms/Source/AIPlaysAll): the themes, the frame of the main window, the Games page, the setup, the installations, the consoles, the phone and the tests of the interface. Claude is in its folder [Assistant](../SerialPrograms/Source/AIPlaysAll/Assistant), AI Plays in [ClaudePlays](../SerialPrograms/Source/AIPlaysAll/ClaudePlays). The rest of the tree is Pokémon Automation's, with the changes this fork needs. Pokémon Automation's commits are taken over one by one (`git cherry-pick -x`), and what was taken is recorded in [CHANGES.md](../CHANGES.md), section 1.

## Translations

The English text stays in the source. A language is a file, `Resources/lang/<code>.json`: the English text as the key, the translation as the value, plus small files per change in `Resources/lang/<code>/`. A file `Languages/<code>.json` next to the program wins over the built-in one, so a translation can be added or fixed without building. Everything a user reads is translated: the setup, AIPlaysAll's own windows, Claude's panel, the Global Settings and the option texts of the programs. German, French and Spanish are machine translations (marked `@quality` in their files). Names of programs and games, and the game terms that a program reads from the screen, stay English. What goes to the model (the instructions, the tool descriptions, the tool results) stays English on purpose, because Claude works best with it; Claude answers in the language of the user.
