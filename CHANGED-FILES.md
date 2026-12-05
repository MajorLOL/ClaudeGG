# AIPlaysAll: the files that differ from Pokémon Automation

Every file that was added (A), changed (M) or removed (D) compared with Pokémon Automation's Arduino-Source at commit `743ac0d225d1d7a756d4b861e901c0fc4217eaee` ("run distortion augmentation on test UI (#1949)", `main` of 21 November 2026), the base of this code; as of build 102. 278 added, 131 changed, 0 removed, 409 in all. The reasons are in [CHANGES.md](CHANGES.md). The lines of each change: `git remote add upstream https://github.com/PokemonAutomation/Arduino-Source.git`, `git fetch upstream`, then `git diff 743ac0d225d1d7a756d4b861e901c0fc4217eaee HEAD`.

| Where | Added | Changed | Removed |
|---|---|---|---|
| `(top folder)` | 4 | 2 | 0 |
| `.github/workflows` | 1 | 0 | 8 |
| `3rdParty/FFmpeg-7.1` | 41 | 0 | 0 |
| `Common/Cpp` | 2 | 8 | 0 |
| `Common/Qt` | 0 | 2 | 0 |
| `IconResource` | 3 | 6 | 0 |
| `SerialPrograms (build files)` | 0 | 1 | 0 |
| `SerialPrograms/Scripts` | 76 | 0 | 0 |
| `SerialPrograms/Source/CommonFramework` | 2 | 44 | 2 |
| `SerialPrograms/Source/CommonTools` | 0 | 3 | 0 |
| `SerialPrograms/Source/ComputerPrograms` | 0 | 2 | 0 |
| `SerialPrograms/Source/Controllers` | 0 | 2 | 0 |
| `SerialPrograms/Source/GameConsole` | 0 | 8 | 0 |
| `SerialPrograms/Source/Integrations` | 0 | 2 | 0 |
| `SerialPrograms/Source/ML` | 0 | 2 | 0 |
| `SerialPrograms/Source/NintendoSwitch` | 2 | 3 | 0 |
| `SerialPrograms/Source/PanelLists.cpp` | 0 | 1 | 0 |
| `SerialPrograms/Source/PanelLists.h` | 0 | 1 | 0 |
| `SerialPrograms/Source/AIPlaysAll` | 131 | 0 | 0 |
| `SerialPrograms/Source/PokemonBDSP` | 0 | 2 | 0 |
| `SerialPrograms/Source/Tests` | 0 | 1 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonFRLG` | 95 | 23 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonHome` | 0 | 1 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonLA` | 0 | 1 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonLGPE` | 0 | 3 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonLZA` | 0 | 2 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonPokopia` | 0 | 1 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonRSE` | 2 | 1 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonSV` | 0 | 6 | 0 |
| `SerialPrograms/Source/VideoGames/PokemonSwSh` | 0 | 4 | 0 |
| `SerialPrograms/Source/VideoGames/ZeldaTotK` | 0 | 1 | 0 |
| `SerialPrograms/cmake` | 0 | 1 | 0 |

## `(top folder)`

- M `.gitignore`
- A `CHANGES.md`
- A `GITHUB-SETUP.md`
- M `README.md`
- A `ROADMAP.md`
- A `SECURITY.md`

## `.github/workflows`

- D `.github/workflows/cpp-ci-python-bindings.yml`
- D `.github/workflows/cpp-ci-serial-programs-base.yml`
- D `.github/workflows/cpp-ci-serial-programs-mac-intel.yml`
- D `.github/workflows/cpp-ci-serial-programs-mac.yml`
- D `.github/workflows/cpp-ci-serial-programs-ubuntu-clang.yml`
- D `.github/workflows/cpp-ci-serial-programs-ubuntu-default.yml`
- D `.github/workflows/cpp-ci-serial-programs-windows-clang.yml`
- D `.github/workflows/cpp-ci-serial-programs-windows-default.yml`
- A `.github/workflows/aiplaysall-windows.yml`

## `3rdParty/FFmpeg-7.1`

- A `3rdParty/FFmpeg-7.1/` (39 public headers of FFmpeg 7.1, `README.md`, `COPYING.LGPLv2.1`: to compile against the FFmpeg that Qt Multimedia ships, for the stream without OBS)

## `Common/Cpp`

- M `Common/Cpp/ColoredText.cpp`
- M `Common/Cpp/ColoredText.h`
- M `Common/Cpp/Concurrency/PeriodicRunner.cpp`
- A `Common/Cpp/Cryptography/SecretSeal.cpp`
- A `Common/Cpp/Cryptography/SecretSeal.h`
- M `Common/Cpp/ExpressionEvaluator.cpp`
- M `Common/Cpp/ListenerSet.h`
- M `Common/Cpp/Logging/LastLogTracker.cpp`
- M `Common/Cpp/Options/StringOption.cpp`
- M `Common/Cpp/Sockets/Sockets_Tests.cpp`

## `Common/Qt`

- M `Common/Qt/Options/FloatingPointWidget.cpp`
- M `Common/Qt/Options/SimpleIntegerWidget.cpp`

## `IconResource`

- M `IconResource/IconResource.rc`
- M `IconResource/SerialPrograms.appdata.xml`
- M `IconResource/SerialPrograms.desktop`
- M `IconResource/SerialPrograms.png`
- A `IconResource/aiplaysall-logo.png`
- A `IconResource/aiplaysall.ico`
- A `IconResource/aiplaysall.png`
- M `IconResource/icon.icns`
- M `IconResource/icon.ico`

## `SerialPrograms (build files)`

- M `SerialPrograms/CMakeLists.txt`

## `SerialPrograms/Scripts`

- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/.gitignore`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/README.md`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/battle_sim.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/dex_availability.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/dex_report.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/engine.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/frlg_data.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/gen_dex.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/generate.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS.md`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeladonCity_48_12_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeladonCity_Gym_6_5_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeladonCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCave_B1F_7_13_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCity_22_20_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCity_Gym_9_6_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CeruleanCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CinnabarIsland_14_12_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CinnabarIsland_Gym_5_5_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/CinnabarIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FiveIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FourIsland_IcefallCave_1F_13_16_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FourIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FuchsiaCity_25_32_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FuchsiaCity_Gym_7_12_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/FuchsiaCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/IndigoPlateau_Exterior_11_7_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/IndigoPlateau_PokemonCenter_1F_0_9_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/IndigoPlateau_PokemonCenter_1F_13_12_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/LavenderTown_6_6_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/LavenderTown_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/MtEmber_Exterior_42_41_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/MtEmber_Summit_9_7_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/OneIsland_PokemonCenter_1F_5_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_6_8_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_PlayersHouse_2F_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_10_5_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_6_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PalletTown_ProfessorOaksLab_7_8_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PewterCity_Gym_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PewterCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_AgathasRoom_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_BrunosRoom_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_ChampionsRoom_6_19_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_LancesRoom_6_9_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PokemonLeague_LoreleisRoom_6_6_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/PowerPlant_5_10_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route10_13_21_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route10_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route16_House_4_3_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route23_5_35_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route4_12_6_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/Route4_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SaffronCity_Gym_14_12_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SaffronCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SeafoamIslands_B4F_9_3_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SeafoamIslands_B4F_9_3_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SevenIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/SixIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ThreeIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/TwoIsland_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/VermilionCity_Gym_4_2_right.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/VermilionCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_26_27_down.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_Gym_2_3_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_Mart_4_3_left.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide/images/ViridianCity_PokemonCenter_1F_7_4_up.png`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/league_again_sim.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/log_video_check.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/move_audit.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/nugget_bridge_walk.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/render.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/start_positions.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/story.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/story_spec.py`
- A `SerialPrograms/Scripts/PokemonFRLG/AutoStory/team_sim.py`
- A `SerialPrograms/Scripts/PokemonRSE/AutoStory/.gitignore`
- A `SerialPrograms/Scripts/PokemonRSE/AutoStory/README.md`
- A `SerialPrograms/Scripts/PokemonRSE/AutoStory/generate.py`
- A `SerialPrograms/Scripts/PokemonRSE/AutoStory/rse_data.py`
- A `SerialPrograms/Scripts/PokemonRSE/AutoStory/rse_engine.py`
- A `SerialPrograms/Scripts/PokemonRSE/AutoStory/story_spec_emerald.py`

## `SerialPrograms/Source/CommonFramework`

- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioOption.cpp`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/IO/AudioFileLoader.cpp`
- M `SerialPrograms/Source/CommonFramework/GlobalAutoPaths.cpp`
- M `SerialPrograms/Source/CommonFramework/GlobalAutoPaths.h`
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.cpp`
- M `SerialPrograms/Source/CommonFramework/GlobalSettingsPanel.h`
- M `SerialPrograms/Source/CommonFramework/Globals.cpp`
- M `SerialPrograms/Source/CommonFramework/Globals.h`
- M `SerialPrograms/Source/CommonFramework/Logging/LoggerWindow.cpp`
- M `SerialPrograms/Source/CommonFramework/Logging/LoggerWindow.h`
- M `SerialPrograms/Source/CommonFramework/Main.cpp`
- M `SerialPrograms/Source/CommonFramework/Notifications/ProgramNotifications.cpp`
- M `SerialPrograms/Source/CommonFramework/Options/Environment/ThemeSelectorOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Options/Environment/ThemeSelectorOption.h`
- M `SerialPrograms/Source/CommonFramework/Options/QtWidget/WallpaperWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Options/QtWidget/WallpaperWidget.h`
- M `SerialPrograms/Source/CommonFramework/Options/WallpaperOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/OptionsPanelSession.h`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelDescriptor.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelDescriptor.h`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelList.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelList.h`
- M `SerialPrograms/Source/CommonFramework/Panels/PanelSession.h`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/OptionsPanelWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/PanelElements.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/PanelListWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/Panels/UI/PanelListWidget.h`
- M `SerialPrograms/Source/CommonFramework/PersistentSettings.cpp`
- M `SerialPrograms/Source/CommonFramework/ProgramSession.cpp`
- M `SerialPrograms/Source/CommonFramework/PersistentSettings.h`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryOption.cpp`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_SaveFrames.cpp`
- M `SerialPrograms/Source/CommonFramework/Recording/StreamHistoryTracker_SaveFrames.h`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/DownloadThread.cpp`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ProgramMissingResourceTracker.cpp`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ResourceDownloadHelpers.cpp`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/ResourceDownloadHelpers.h`
- M `SerialPrograms/Source/CommonFramework/StaticGlobals.cpp`
- M `SerialPrograms/Source/CommonFramework/Tools/FileDownloader.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/CameraWidgetQt6.5.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/CameraWidgetQt6_QQuickWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/CameraWidgetQt6_QQuickWidget.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/QFormatAggregator.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/SnapshotManager.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/SnapshotManager.h`
- A `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion.cpp`
- A `SerialPrograms/Source/CommonFramework/VideoPipeline/Backends/VideoFrameConversion.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoPipelineOptions.h`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.h`
- D `SerialPrograms/Source/CommonFramework/Windows/ButtonDiagram.cpp`
- D `SerialPrograms/Source/CommonFramework/Windows/ButtonDiagram.h`
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.cpp`
- M `SerialPrograms/Source/CommonFramework/Windows/MainWindow.h`

## `SerialPrograms/Source/CommonTools`

- M `SerialPrograms/Source/CommonTools/Async/InferenceRoutines.h`
- M `SerialPrograms/Source/CommonTools/Async/InferenceSession.cpp`
- M `SerialPrograms/Source/CommonTools/Audio/AudioPerSpectrumDetectorBase.cpp`
- M `SerialPrograms/Source/CommonTools/Options/QtWidgets/StringSelectWidget.cpp`

## `SerialPrograms/Source/ComputerPrograms`

- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/Source/ComputerPrograms/Framework/ComputerProgramSession.h`

## `SerialPrograms/Source/Controllers`

- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`
- M `SerialPrograms/Source/Controllers/ControllerStateTable.cpp`
- M `SerialPrograms/Source/Controllers/StandardHid/StandardHid_Keyboard.cpp`

## `SerialPrograms/Source/GameConsole`

- M `SerialPrograms/Source/GameConsole/ConsoleHandle.cpp`
- M `SerialPrograms/Source/GameConsole/ConsoleHandle.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsolePanelSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleSystemSession.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleSystemSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleProgramSession.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/ConsoleProgramSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsolePanelSession.h`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsoleProgramSession.cpp`
- M `SerialPrograms/Source/GameConsole/Framework/MultiConsoleProgramSession.h`

## `SerialPrograms/Source/Integrations`

- M `SerialPrograms/Source/Integrations/DiscordSocial/DiscordSocial.cpp`
- M `SerialPrograms/Source/Integrations/DppIntegration/DppCommandHandler.cpp`

## `SerialPrograms/Source/ML`

- M `SerialPrograms/Source/ML/Inference/ML_PaddleOCRPipeline.cpp`
- M `SerialPrograms/Source/ML/Models/ML_ONNXRuntimeHelpers.cpp`

## `SerialPrograms/Source/NintendoSwitch`

- A `SerialPrograms/Source/NintendoSwitch/DevPrograms/CaptureCardCalibration.cpp`
- A `SerialPrograms/Source/NintendoSwitch/DevPrograms/CaptureCardCalibration.h`
- M `SerialPrograms/Source/NintendoSwitch/NintendoSwitch_Panels.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_TurboMacro.cpp`
- M `SerialPrograms/Source/NintendoSwitch/Programs/NintendoSwitch_TurboMacro.h`

## `SerialPrograms/Source/PanelLists.cpp`

- M `SerialPrograms/Source/PanelLists.cpp`

## `SerialPrograms/Source/PanelLists.h`

- M `SerialPrograms/Source/PanelLists.h`

## `SerialPrograms/Source/AIPlaysAll`

- A `SerialPrograms/Source/AIPlaysAll/ASSISTANT.md`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Agent.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Agent.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_ChatTools.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Claude.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Claude.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_GitHub.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_GitHub.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Http.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Http.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Panel.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Panel.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Play.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Play.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_SelfTest.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_SelfTest.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Service.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Service.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Settings.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Settings.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Tools.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Tools.h`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Workspace.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Assistant/Assistant_Workspace.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_AnyGame.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_AnyGame.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Calibrate.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Calibrate.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Consoles.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Consoles.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Engine.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Engine.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_GameCard.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_GameCard.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Games.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_KnownGames.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_KnownGames.h`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Program.cpp`
- A `SerialPrograms/Source/AIPlaysAll/ClaudePlays/ClaudePlays_Program.h`
- A `SerialPrograms/Source/AIPlaysAll/CAPTURE-CARDS.md`
- A `SerialPrograms/Source/AIPlaysAll/FIXES.md`
- A `SerialPrograms/Source/AIPlaysAll/ISSUES.md`
- A `SerialPrograms/Source/AIPlaysAll/Licenses/README.txt`
- A `SerialPrograms/Source/AIPlaysAll/OTHERS.md`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_About.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_About.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ButtonMap.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ButtonMap.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CaptureCards.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CaptureCards.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CardColors.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_CardColors.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Checkup.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Checkup.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Firmware.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Firmware.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Home.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_InstancePaths.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_InstancePaths.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Instances.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Instances.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Intro.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Intro.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_KeyboardState.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_KeyboardState.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedFinder.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_LASeedFinder.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Language.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Language.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Logo.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Logo.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Macro.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Macro.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Twitch.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Twitch.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TwitchOverlay.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TwitchOverlay.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TwitchStream.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_TwitchStream.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_OldSettings.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_OldSettings.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Packages.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Packages.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ProgramList.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ProgramList.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Scrub.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Scrub.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SelfTest.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SelfTest.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SettingsSearch.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SettingsSearch.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Setup.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ShinyClip.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_ShinyClip.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchBoxes.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchBoxes.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SwitchBoxesData.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SysBot.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_SysBot.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Theme.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Theme.h`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Update.cpp`
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Update.h`
- A `SerialPrograms/Source/AIPlaysAll/Resources/Jersey20-OFL.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/Jersey20-Regular.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-dark.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-dark@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-gray.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-gray@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-light.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/arrow-light@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-dark.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-dark@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-light.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/check-light@2x.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/intro.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/de.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/es.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/fr.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/lang/nl.json`
- A `SerialPrograms/Source/AIPlaysAll/Resources/aiplaysall.qrc`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-Bold.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-Medium.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-OFL.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-SemiBold.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Newsreader-OFL.txt`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/Newsreader16pt-Regular.ttf`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/computer.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/esp32-big.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/esp32s3-big.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-esp32.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-esp32s3.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-leonardo.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-pico.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-pico2.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-promicro.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-teensy.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/glyph-uno.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/pico-big.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/setup-bg.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/switch-gg.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/setup/switch.png`
- A `SerialPrograms/Source/AIPlaysAll/Resources/shell.qss`
- A `SerialPrograms/Source/AIPlaysAll/Resources/tutorial-esp32.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/tutorial-esp32s3.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/tutorial-pico.mp4`
- A `SerialPrograms/Source/AIPlaysAll/Resources/widgets.qss`
- A `SerialPrograms/Source/AIPlaysAll/Tools/TutorialFilms.cpp`
- A `SerialPrograms/Source/AIPlaysAll/Tools/make_films.sh`
- A `SerialPrograms/Source/AIPlaysAll/Tools/tutorial_audio.py`

## `SerialPrograms/Source/PokemonBDSP`

- M `SerialPrograms/Source/PokemonBDSP/Inference/ShinyDetection/PokemonBDSP_ShinyEncounterDetector.cpp`
- M `SerialPrograms/Source/PokemonBDSP/PokemonBDSP_Panels.cpp`

## `SerialPrograms/Source/Tests`

- M `SerialPrograms/Source/Tests/CommandLineTests.h`

## `SerialPrograms/Source/VideoGames/PokemonFRLG`

- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Box/PokemonFRLG_PcScreenReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Box/PokemonFRLG_PcScreenReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_ItemListReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_ItemListReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_MoneyBoxReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_MoneyBoxReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_NamingScreenDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_NamingScreenDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_OptionMenuReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_OptionMenuReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMemberMenuReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMemberMenuReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SaveCardReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SaveCardReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryMovesReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryMovesReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TeachScreenReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TeachScreenReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TeachTextReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BallReader.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BallReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleFlashWatcher.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleFlashWatcher.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleHpBarReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleHpBarReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleScreenDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleScreenDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleTextBoxDetector.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattleTextBoxDetector.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_NamingScreenText_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_PokemonSpriteReader.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinySymbolDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_StatsReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_TypeReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_TypeReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Overworld/PokemonFRLG_PokemonCenterFloorReader.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Overworld/PokemonFRLG_PokemonCenterFloorReader.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Navigation.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBoxScan.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBoxes.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBump.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCoins.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollection.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollection.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryCollectionText.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryData.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDexCollection.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryFerryTalk.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryFishing.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemoryTest.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNameMark.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNameMark.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNewGame.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryNewGame.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlaceList.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySafari.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScript.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySlowSteps.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStorySmallRoom.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTimes.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTimes.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/BoxOrganization/PokemonFRLG_BoxNamer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/BoxOrganization/PokemonFRLG_BoxNamer.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ClaudePlays/PokemonFRLG_ClaudePlays.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_EliteFourFarmer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_LevelTrainer.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_NuggetBridgeFarmer.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_NuggetBridgeFarmer.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/Farming/PokemonFRLG_PickupFarmer.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlan.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlan.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTestTargets.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTestTargets.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngPlanTracker_Tests.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch_Tests.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch_Tests.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SeedsDatabase.h`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_GiftReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_LegendaryReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_LegendaryRunAway.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_PrizeCornerReset.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Fishing.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-Overworld.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SweetScent.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_ShinyHunt-SweetScent.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SpeciesTally.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/ShinyHunting/PokemonFRLG_SpeciesTally.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/TestPrograms/PokemonFRLG_InputTimingTest.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/TestPrograms/PokemonFRLG_InputTimingTest.h`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleFaintCheck.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleFaintCheck.h`

## `SerialPrograms/Source/VideoGames/PokemonHome`

- M `SerialPrograms/Source/VideoGames/PokemonHome/PokemonHome_Panels.cpp`

## `SerialPrograms/Source/VideoGames/PokemonLA`

- M `SerialPrograms/Source/VideoGames/PokemonLA/PokemonLA_Panels.cpp`

## `SerialPrograms/Source/VideoGames/PokemonLGPE`

- M `SerialPrograms/Source/VideoGames/PokemonLGPE/PokemonLGPE_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_AlolanTrade.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/ShinyHunting/PokemonLGPE_FossilRevival.cpp`

## `SerialPrograms/Source/VideoGames/PokemonLZA`

- M `SerialPrograms/Source/VideoGames/PokemonLZA/PokemonLZA_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonLZA/Programs/PokemonLZA_FastTravelNavigation.cpp`

## `SerialPrograms/Source/VideoGames/PokemonPokopia`

- M `SerialPrograms/Source/VideoGames/PokemonPokopia/PokemonPokopia_Panels.cpp`

## `SerialPrograms/Source/VideoGames/PokemonRSE`

- M `SerialPrograms/Source/VideoGames/PokemonRSE/PokemonRSE_Panels.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStory.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryData.h`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Wild.cpp`
- A `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/ShinyHunting/PokemonRSE_ShinyHunt-Wild.h`

## `SerialPrograms/Source/VideoGames/PokemonSV`

- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogArrowDetector.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Options/PokemonSV_SinglesMoveTable.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Options/PokemonSV_SinglesMoveTable.h`
- M `SerialPrograms/Source/VideoGames/PokemonSV/PokemonSV_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.cpp`

## `SerialPrograms/Source/VideoGames/PokemonSwSh`

- M `SerialPrograms/Source/VideoGames/PokemonSwSh/MaxLair/Program/PokemonSwSh_MaxLair_Run_CaughtScreen.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Battle.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/PokemonSwSh_Panels.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/DateSpamFarmers/PokemonSwSh_DateSpam-PokeJobsFarmer.cpp`

## `SerialPrograms/Source/VideoGames/ZeldaTotK`

- M `SerialPrograms/Source/VideoGames/ZeldaTotK/ZeldaTotK_Panels.cpp`

## `SerialPrograms/cmake`

- M `SerialPrograms/cmake/SourceFiles.cmake`

## The emulator mGBA (after build 102, experimental)

Not counted in the table above. Taken from dayfine's fork (MIT); see [mGBA/README.md](mGBA/README.md).

- A `mGBA/` (`bridge.lua`, `bridge_test.lua`, `PROTOCOL.md`, `README.md`)
- A `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_FrlgMemory.*` (FRLG read from the game's memory, 3 December 2026; also `READ` in `bridge.lua` and the MgbaLink files, and `PokemonFRLG_ClaudePlays.cpp`)
- A `SerialPrograms/Source/AIPlaysAll/Licenses/dayfine-MIT-License.txt`
- A `SerialPrograms/Source/Controllers/MgbaLink/` (18 files)
- A `SerialPrograms/Source/NintendoSwitch/Controllers/MgbaLink/` (10 files)
- A `SerialPrograms/Source/CommonFramework/VideoPipeline/Sources/VideoSource_MgbaLink.*`, `VideoSource_MgbaLink_Tests.*`
- M `SerialPrograms/Source/Controllers/ControllerTypes.h`, `ControllerTypeStrings.cpp`, `ControllerSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSourceDescriptor.h`, `VideoSourceOption.cpp`, `UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/ComputerPrograms/ComputerPrograms_UnitTestRunner.cpp`
- M `SerialPrograms/Source/VideoGames/PokemonFRLG/PokemonFRLG_Settings.cpp`, `PokemonFRLG_Settings.h`

## FRLG RNG: advice when nothing matches (after build 102)

- M `SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngDisplays.cpp`, `PokemonFRLG_RngDisplays.h`
- M `.../RngManipulation/PokemonFRLG_StarterRng.h` (Find the target myself, 5 December 2026)
- M `.../RngManipulation/PokemonFRLG_GiftRng.cpp`, `PokemonFRLG_StarterRng.cpp`, `PokemonFRLG_WildRng.cpp`, `PokemonFRLG_RoamingLegendaryRng.cpp`, `PokemonFRLG_EggRng.cpp`

## A program without a video input takes the card of the setup page (after build 118)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSession.cpp`, `VideoSourceOption.h`, `UI/VideoSourceSelectorWidget.cpp`

## A program without a controller or audio input takes those of the setup page; downloads at the first start (after build 118)

- M `SerialPrograms/Source/Controllers/ControllerSession.cpp`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioSession.cpp`, `AudioOption.h`
- M `SerialPrograms/Source/CommonFramework/ResourceDownload/SettingsResourceDownloadTable.cpp`, `SettingsResourceDownloadTable.h`

## A program keeps "None" for video or audio only when it was picked by hand (after build 149)

- M `SerialPrograms/Source/CommonFramework/VideoPipeline/VideoSourceOption.cpp`, `VideoSourceOption.h`, `VideoSession.cpp`, `VideoSession.h`, `UI/VideoSourceSelectorWidget.cpp`
- M `SerialPrograms/Source/CommonFramework/AudioPipeline/AudioOption.cpp`, `AudioOption.h`, `AudioSession.cpp`
- M `SerialPrograms/Source/CommonTools/StartupChecks/StartProgramChecks.cpp`

## Start with no controller says that none is chosen, not "Incompatible Controller (none)" (5 December 2026)

- M `SerialPrograms/Source/Controllers/Controller.cpp`
