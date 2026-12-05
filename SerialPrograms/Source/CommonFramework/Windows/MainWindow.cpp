/*  Main Window UI
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <utility>
//#include <QStatusBar>
#include <QApplication>
#include <QMessageBox>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QTextDocumentFragment>
#include <QTimer>
#include <QDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/MultiOutputLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/LastLogTracker.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/CpuId/CpuId.h"
#include "Common/Cpp/ColoredText.h"
#include "Common/Qt/UiStateQtWidget.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/ControllerTypeStrings.h"
#include "CommonFramework/ProgramSession.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonFramework/VideoPipeline/VideoSourceDescriptor.h"
#include "PanelLists.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Logging/LoggerWindow.h"
#include "CommonFramework/Options/ResolutionOption.h"
#include "CommonFramework/Options/Environment/ThemeSelectorOption.h"
#include "CommonFramework/Options/QtWidget/WallpaperWidget.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Windows/DpiScaler.h"
#include "Common/Cpp/Color.h"
#include "AIPlaysAll/AIPlaysAll_About.h"
#include "AIPlaysAll/AIPlaysAll_Watch.h"
#include "AIPlaysAll/AIPlaysAll_ButtonMap.h"
#include "AIPlaysAll/AIPlaysAll_ConsoleGuide.h"
#include "AIPlaysAll/AIPlaysAll_Discord.h"
#include "AIPlaysAll/AIPlaysAll_Obs.h"
#include "AIPlaysAll/AIPlaysAll_DirectStream.h"
#include "AIPlaysAll/AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll/AIPlaysAll_Embed.h"
#include "AIPlaysAll/AIPlaysAll_Home.h"
#include "AIPlaysAll/AIPlaysAll_Instances.h"
#include "AIPlaysAll/AIPlaysAll_Language.h"
#include "AIPlaysAll/AIPlaysAll_Logo.h"
#include "AIPlaysAll/AIPlaysAll_Panel.h"
#include "AIPlaysAll/AIPlaysAll_Setup.h"
#include "AIPlaysAll/AIPlaysAll_UpdateDialog.h"
#include "AIPlaysAll/AIPlaysAll_Checkup.h"
#include "AIPlaysAll/Assistant/Assistant_Http.h"
#include "AIPlaysAll/Assistant/Assistant_Panel.h"
#include "AIPlaysAll/Assistant/Assistant_Play.h"
#include "AIPlaysAll/Assistant/Assistant_Service.h"
#include "WindowTracker.h"
#include "MainWindow.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{


MainWindow::MainWindow(QWidget* parent, bool app_test)
    : QMainWindow(parent)
    , m_current_panel_widget(nullptr)
{
    global_panel_holder() = this;

    //  (The theme has been applied before this window was made: Main.cpp.)

    if (objectName().isEmpty()){
        setObjectName(QString::fromUtf8("MainWindow"));
    }
    this->setWindowIcon(AIPlaysAll::app_icon());
    //  The overview of the installations brings this window forward, and makes
    //  its miniature from it.
    AIPlaysAll::mark_instance_window(this);
//    QSize window_size = PERSISTENT_SETTINGS().window_size;
    resize(
        GlobalSettings::instance().WINDOW_SIZE->WIDTH,
        GlobalSettings::instance().WINDOW_SIZE->HEIGHT
    );
    // move main window to desired position on startup
    // auto const screen_geometry = QGuiApplication::primaryScreen()->availableGeometry();
    // uint32_t const screen_width = (uint32_t)screen_geometry.width();
    // uint32_t const screen_height = (uint32_t)screen_geometry.height();
    int32_t x_pos_main = GlobalSettings::instance().WINDOW_SIZE->X_POS;
    int32_t y_pos_main = GlobalSettings::instance().WINDOW_SIZE->Y_POS;
    int32_t move_x_main = move_x_within_screen_bounds(x_pos_main);
    int32_t move_y_main = move_y_within_screen_bounds(y_pos_main);
    move(move_x_main, move_y_main);

    centralwidget = new WallpaperWidget(this);
    centralwidget->setObjectName(QString::fromUtf8("centralwidget"));
    setCentralWidget(centralwidget);
    //  What was a window of its own (the output log, the buttons, About) is a panel over this
    //  one: one program, one window. It is hidden until a button asks for it.
    m_panel = new AIPlaysAll::PanelOverlay(centralwidget);
    m_panel->on_closed = [this]{
        m_window_panel = WindowPanel::NONE;
    };
//    statusbar = new QStatusBar(this);
//    statusbar->setObjectName(QString::fromUtf8("statusbar"));
//    setStatusBar(statusbar);
    std::string title = PROGRAM_NAME + " (build " + PROGRAM_BUILD + ")";
#if defined(__APPLE__)
    if (!Filesystem::STARTUP_PROFILE().empty()){
        setWindowTitle(QString::fromStdString(title + " [Profile: " + Filesystem::STARTUP_PROFILE() + "]"));
    }else{
        setWindowTitle(QString::fromStdString(title));
    }
#else
    setWindowTitle(QString::fromStdString(title));
#endif
    m_base_title = windowTitle();

    //  The list of programs stays, out of sight: it makes the programs and
    //  loads their panels, as it always did. (The screens show them.)
    m_program_list = new ProgramSelect(*centralwidget, *this);
    m_program_list->hide();

    //  The log and the diagram of the buttons, for the panel (they are no windows: the panel
    //  holds them, see show_window_panel()).
    m_output_window.reset(new LoggerWindow(nullptr));
    global_multi_logger().add_listener(*m_output_window);

    //  The screens first (they start on the games): no program is loaded at
    //  the start, the games are shown, as at a first start.
    make_app_view(app_test);

    //  Claude, in the panel at the right. Open if it was when the program
    //  closed.
    make_assistant(nullptr, SETTINGS_PATH());

    GlobalSettings::instance().WINDOW_SIZE->WIDTH.add_listener(*this);
    GlobalSettings::instance().WINDOW_SIZE->HEIGHT.add_listener(*this);
    GlobalSettings::instance().WINDOW_SIZE->X_POS.add_listener(*this);
    GlobalSettings::instance().WINDOW_SIZE->Y_POS.add_listener(*this);    
    GlobalSettings::instance().THEME->add_listener(*this);
    GlobalSettings::instance().WALLPAPER.add_listener(*this);
    SystemSleepController::instance().add_listener(*this);
    update_wallpaper();

    //  A program asks for its options to be written to the settings file
    //  (request_panel_settings_save(), from its own thread): done here, on
    //  the interface's thread, like every other write of the settings.
    set_panel_settings_saver([this]{
        QMetaObject::invokeMethod(this, [this]{
            if (m_current_panel != nullptr){
                try{
                    m_current_panel->save_settings();
                }catch (...){}
            }
        }, Qt::QueuedConnection);
    });

    //  The game that was chosen at the end of the setup: shown once the
    //  window is up (at the first start there was no window to show it in).
    //  And the setup that is opened from the settings later shows it at once.
    {
        const QString chosen = AIPlaysAll::take_chosen_game();
        const QString chosen_program = AIPlaysAll::take_chosen_program();
        if (!chosen.isEmpty()){
            QMetaObject::invokeMethod(this, [this, chosen, chosen_program]{
                open_game(chosen, chosen_program);
            }, Qt::QueuedConnection);
        }
        AIPlaysAll::set_game_opener([this](const QString& game, const QString& program){
            open_game(game, program);
        });
        //  A button of the top bar of the screen with the games or the
        //  programs (Settings, Claude, Output, ...), before this window was
        //  there (or while it is).
        {
            const QString panel = AIPlaysAll::take_open_panel();
            if (!panel.isEmpty()){
                QMetaObject::invokeMethod(this, [this, panel]{
                    open_start_panel(panel);
                }, Qt::QueuedConnection);
            }
        }
        //  (Later, not from inside the setup: it may have been opened from the
        //  settings that are open now.)
        AIPlaysAll::set_panel_opener([this](const QString& panel){
            QMetaObject::invokeMethod(this, [this, panel]{
                open_start_panel(panel);
            }, Qt::QueuedConnection);
        });
    }
    //  Whether a newer build is out (and how the last update went), a while
    //  after the window is up: not in the tests, not in a window of the host.
    if (!app_test && !AIPlaysAll::is_embedded()){
        const AIPlaysAll::AboutInfo info = about_info();
        AIPlaysAll::start_update_check_at_start(this, info.project_url, info.build);
        //  The self-test of the setup, in the background: a message only when
        //  something broke since the last time (AIPlaysAll_Checkup.h).
        AIPlaysAll::start_checkup_at_start(this);
    }
    //  "Open Output Window at startup": the log, in its panel, once the window is up.
    if (GlobalSettings::instance().LOG_WINDOW_STARTUP && !app_test){
        QMetaObject::invokeMethod(this, [this]{
            show_window_panel(WindowPanel::OUTPUT);
        }, Qt::QueuedConnection);
    }
//    cout << "Done constructing" << endl;
}
MainWindow::~MainWindow(){
    if (m_panel != nullptr){
        m_panel->hide_panel();
    }
    AIPlaysAll::set_game_opener(nullptr);
    AIPlaysAll::set_panel_opener(nullptr);
    set_panel_settings_saver(nullptr);
    //  The panel before what it shows.
    delete m_assistant_panel;
    m_assistant_panel = nullptr;
    m_assistant.reset();
    close_panel();
    SystemSleepController::instance().remove_listener(*this);
    GlobalSettings::instance().WINDOW_SIZE->WIDTH.remove_listener(*this);
    GlobalSettings::instance().WINDOW_SIZE->HEIGHT.remove_listener(*this);
    GlobalSettings::instance().WINDOW_SIZE->X_POS.remove_listener(*this);
    GlobalSettings::instance().WINDOW_SIZE->Y_POS.remove_listener(*this);
    GlobalSettings::instance().THEME->remove_listener(*this);
    GlobalSettings::instance().WALLPAPER.remove_listener(*this);
    if (m_output_window){
        global_multi_logger().remove_listener(*m_output_window);
    }
}

AIPlaysAll::AboutInfo MainWindow::about_info() const{
    AIPlaysAll::AboutInfo info;
    info.name = QString::fromStdString(PROGRAM_NAME);
    info.build = QString::fromStdString(PROGRAM_BUILD);
    info.upstream_name = QString::fromStdString(UPSTREAM_PROGRAM_NAME);
    info.upstream_version = QString::fromStdString(PROGRAM_VERSION);
    info.architecture = PA_ARCH_STRING;
    info.compiler = QString::fromStdString(COMPILER_VERSION);
    info.project_url = QString::fromStdString(PROJECT_HOME_URL);
    info.upstream_url = QString::fromStdString(PROJECT_SOURCE_URL);
    return info;
}

void MainWindow::open_log_file(){
    //  The same name as the file logger's (Main.cpp, global_file_logger()).
    const QString path = QString::fromStdString(
        USER_FILE_PATH() + Filesystem::application_binary_name().stem().string() +
        (AIPlaysAll::is_overview_process() ? "-Installations" : "") + ".log"
    );
    if (!QFileInfo::exists(path) || !QDesktopServices::openUrl(QUrl::fromLocalFile(path))){
        //  No file (--disable-file-logger) or nothing that opens it: the panel.
        show_window_panel(WindowPanel::OUTPUT);
    }
}

void MainWindow::open_start_panel(const QString& panel){
    if (panel == "settings"){
        show_settings();
    }else if (panel == "claude"){
        show_assistant(true);
    }else if (panel == "log"){
        open_log_file();
    }else if (panel == "buttons"){
        show_window_panel(WindowPanel::BUTTONS);
    }else if (panel == "consoles"){
        show_window_panel(WindowPanel::CONSOLES);
    }else if (panel == "obs"){
        show_window_panel(WindowPanel::OBS);
    }else if (panel == "twitch"){
        show_window_panel(WindowPanel::TWITCH);
    }else if (panel == "discord"){
        show_window_panel(WindowPanel::DISCORD);
    }else if (panel == "about"){
        show_window_panel(WindowPanel::ABOUT);
    }
}

//  The page with the games instead of the program that is open. Not while
//  a program runs.
void MainWindow::show_games(){
    if (m_busy || m_panel_transition){
        return;
    }
    m_panel_transition = true;
    ScopeExit cleanup([&]{
        m_panel_transition = false;
    });
    close_panel();
    m_program_list->clear_current();
    m_app->show_games();
}
void MainWindow::show_settings(){
    if (m_busy){
        return;
    }
    if (report_new_panel_intent(GlobalSettings_Descriptor::instance())){
        m_program_list->clear_current();
        load_panel(nullptr, GlobalSettings_Descriptor::instance().make_panel());
    }
}
bool MainWindow::open_program(const std::string& game, const std::string& program){
    if (m_busy){
        return false;
    }
    return m_program_list->open_program(game, program);
}
bool MainWindow::open_game(const QString& game){
    if (m_busy || m_panel_transition){
        return false;
    }
    //  Not over a panel that is open (the settings, say): the page with the
    //  games first, then the game on it.
    if (m_current_panel_widget != nullptr){
        show_games();
    }
    //  Its programs, on the screen after the games.
    for (size_t c = 0; c < m_game_list.size(); c++){
        if (m_game_list[c].name == game){
            m_app->show_programs((int)c);
            return true;
        }
    }
    return false;
}
bool MainWindow::open_game(const QString& game, const QString& program){
    if (!open_game(game)){
        return false;
    }
    if (program.isEmpty()){
        return true;
    }
    //  The program that was started on the screen at the start: it runs on
    //  the page with the game's programs, as Start does there.
    for (size_t c = 0; c < m_game_list.size(); c++){
        if (m_game_list[c].name == game){
            m_app->run_program((int)c, program);
            return true;
        }
    }
    return false;
}

//  Claude: the service with what the tools may look at in this program, and
//  the panel that shows it.
void MainWindow::make_assistant(
    std::unique_ptr<AIPlaysAll::Assistant::HttpTransport> transport,
    const std::string& settings_folder
){
    namespace Assistant = AIPlaysAll::Assistant;
    delete m_assistant_panel;
    m_assistant_panel = nullptr;
    m_assistant.reset();

    Assistant::AppHooks hooks;
    hooks.name = QString::fromStdString(PROGRAM_NAME);
    hooks.build = QString::fromStdString(PROGRAM_BUILD);
    hooks.upstream = QString::fromStdString(UPSTREAM_PROGRAM_NAME + " " + PROGRAM_VERSION);
    hooks.settings_folder = QString::fromStdString(settings_folder);
    //  Where this build's source is: "https://github.com/<owner>/<name>/tree/<branch>".
    {
        const QStringList parts = QString::fromStdString(PROJECT_HOME_URL).split('/', Qt::SkipEmptyParts);
        const qsizetype host = parts.indexOf("github.com");
        if (host >= 0 && parts.size() >= host + 5 && parts[host + 3] == "tree"){
            hooks.repository.owner = parts[host + 1];
            hooks.repository.name = parts[host + 2];
            hooks.repository.base_branch = parts.mid(host + 4).join('/');
        }
    }
    //  The programs, as the page with the games lists them.
    {
        std::vector<AIPlaysAll::HomeGame> games;
        std::vector<AIPlaysAll::HomeProgram> programs;
        m_program_list->describe(games, programs);
        std::vector<Assistant::ProgramInfo> list;
        for (const AIPlaysAll::HomeProgram& program : programs){
            if (program.game < 0 || program.game >= (int)games.size()){
                continue;
            }
            Assistant::ProgramInfo info;
            info.game = games[(size_t)program.game].name;
            info.section = program.section;
            info.name = program.name;
            info.description = program.description;
            list.emplace_back(std::move(info));
        }
        hooks.programs = [list]{
            return list;
        };
    }
    hooks.open_program = [this]{
        Assistant::OpenProgramInfo open;
        if (m_current_panel == nullptr){
            return open;
        }
        const PanelDescriptor& descriptor = m_current_panel->descriptor();
        open.open = true;
        open.name = QString::fromStdString(descriptor.display_name());
        //  The program's own settings have things that are nobody else's
        //  (where notifications go): only their name is told.
        if (&descriptor == &GlobalSettings_Descriptor::instance()){
            open.name = "Settings";
            return open;
        }
        open.game = QString::fromStdString(m_program_list->current_game());
        open.description = QString::fromStdString(descriptor.description());
        open.running = m_busy;
        try{
            open.settings = QString::fromStdString(m_current_panel->to_json().dump(2));
        }catch (...){}
        return open;
    };
    hooks.recent_log = [](int lines){
        QStringList text;
        for (const LogLine& line : global_last_log_history().get_recent((size_t)std::max(lines, 0))){
            text += (line.color == COLOR_RED ? "(red) " : "") + QString::fromStdString(line.text);
        }
        return text;
    };
    //  What the console of the open program shows now, for the chat (the
    //  tool look_at_game). In the thread of the interface, like the video's
    //  own "save a screenshot".
    hooks.look_at_game = [this](const QString& area_name, int console){
        Assistant::GameLook look;
        const Assistant::LookArea* area = Assistant::find_look_area(area_name.toStdString());
        if (area == nullptr){
            look.error = "That is not a part of the screen.";
            return look;
        }
        if (m_current_panel == nullptr){
            look.error = "No program is open: there is no game to look at. The user has to open a program of a game first.";
            return look;
        }
        const size_t index = (size_t)std::max(console - 1, 0);
        VideoFeed* video = m_current_panel->console_video(index);
        if (video == nullptr){
            look.error = "The open program (\"" + QString::fromStdString(m_current_panel->descriptor().display_name()) +
                "\") has no console " + QString::number(console) + " with a video. Programs of the Nintendo Switch have one, "
                "or as many as the user set; the page with the games and the settings have none.";
            return look;
        }
        const VideoSnapshot snapshot = video->snapshot();
        if (!snapshot){
            look.error = "The console gives no video: no capture card or camera is chosen, the video is off, or it shows "
                "nothing yet. The user can look at the video's own source in the program.";
            return look;
        }
        const ImageViewRGB32 frame(*snapshot.frame);
        int width = 0;
        int height = 0;
        const std::string jpeg = Assistant::look_picture(frame, *area, 800, &width, &height);
        if (jpeg.empty()){
            look.error = "The picture could not be made.";
            return look;
        }
        look.image = QByteArray(jpeg.data(), (qsizetype)jpeg.size());
        look.note = "Console " + QString::number(console) + " of \"" + QString::fromStdString(m_current_panel->descriptor().display_name()) +
            "\": " + (QString(area->name) == "full" ? QString("the whole screen") : QString("the ") + area->name + " of the screen") +
            ", " + QString::number(width) + " x " + QString::number(height) + " pixels (the video is " +
            QString::number(frame.width()) + " x " + QString::number(frame.height()) + ").";
        return look;
    };

    m_assistant = std::make_unique<Assistant::Service>(std::move(hooks), std::move(transport));
    //  Over the right of the window's screen.
    m_assistant_panel = new Assistant::Panel(*m_app->widget(), *m_assistant);
    m_assistant_panel->on_close = [this]{
        show_assistant(false);
    };
    m_app->set_claude(m_assistant_panel);
    m_app->set_claude_width(m_assistant->settings().panel_width);
    m_app->show_claude(m_assistant->settings().panel_open);
    m_assistant_panel->set_program_state(m_busy, QString());
    update_busy_text();
}

void MainWindow::remake_assistant(
    std::unique_ptr<AIPlaysAll::Assistant::HttpTransport> transport,
    const std::string& settings_folder
){
    m_app->show_claude(false);
    make_assistant(std::move(transport), settings_folder);
}

void MainWindow::show_assistant(bool show){
    m_app->show_claude(show);
    if (m_assistant->settings().panel_open != show){
        m_assistant->settings().panel_open = show;
        m_assistant->save_settings();
    }
    if (show){
        m_assistant_panel->show_start_page();
        m_assistant_panel->focus_input();
    }
}

int32_t move_x_within_screen_bounds(int32_t x_pos){
    auto static const screen_geometry = QGuiApplication::primaryScreen()->availableGeometry();
    uint32_t static const screen_width = (uint32_t)screen_geometry.width();    
     // ensure move_x is greater than 0, but less than screen_width
    return scale_dpi_width(std::max(0, std::min(x_pos, (int32_t)(screen_width*0.97))));

}

int32_t move_y_within_screen_bounds(int32_t y_pos){
    auto static const screen_geometry = QGuiApplication::primaryScreen()->availableGeometry();
    uint32_t const screen_height = (uint32_t)screen_geometry.height();  
    // ensure move_y is greater than 0, but less than screen_height
    return scale_dpi_width(std::max(0, std::min(y_pos, (int32_t)(screen_height*0.97))));

}


void MainWindow::show_window_panel(WindowPanel panel){
    if (m_panel == nullptr){
        return;
    }
    //  The same button again puts the panel away.
    if (panel == WindowPanel::NONE || (panel == m_window_panel && m_panel->is_open())){
        m_panel->hide_panel();
        m_window_panel = WindowPanel::NONE;
        return;
    }
    AIPlaysAll::PanelOverlay::Options options;
    switch (panel){
    case WindowPanel::OUTPUT:
        options.wide = true;
        m_panel->show_panel(AIPlaysAll::tr_ui("Output"), m_output_window.get(), options);
        break;
    case WindowPanel::BUTTONS:
        //  Made anew each time, with the keys as they are in the settings now,
        //  on the pad of the console in use.
        options.wide = true;
        options.own = true;
        m_panel->show_panel(
            AIPlaysAll::tr_ui("Buttons"),
            AIPlaysAll::make_button_map(m_panel, nullptr, AIPlaysAll::current_console_code() == "switch" ? 1 : 0),
            options
        );
        break;
    case WindowPanel::CONSOLES:{
        //  Made anew each time, on the page of the console in use; the panel
        //  deletes it when it is put away.
        const QString console = AIPlaysAll::current_console_code();
        options.wide = true;
        options.own = true;
        //  "Show the tour" puts the panel away first: the tour is on the screen under it.
        QWidget* guide = AIPlaysAll::make_console_guide(m_panel, console, &AIPlaysAll::open_setup, [this]{
            QTimer::singleShot(0, this, [this]{
                show_window_panel(WindowPanel::NONE);
                if (m_app != nullptr){
                    m_app->show_tour();
                }
            });
        });
        m_panel->show_panel(AIPlaysAll::tr_ui("Consoles"), guide, options);
        break;
    }
    case WindowPanel::OBS:
        //  Made anew each time; its settings are written when it is put away.
        options.wide = true;
        options.own = true;
        m_panel->show_panel(AIPlaysAll::tr_ui("OBS Studio"), AIPlaysAll::Obs::make_obs_panel(m_panel), options);
        break;
    case WindowPanel::TWITCH:
        options.wide = true;
        options.own = true;
        m_panel->show_panel(AIPlaysAll::tr_ui("Twitch stream"), AIPlaysAll::Obs::make_twitch_panel(m_panel), options);
        break;
    case WindowPanel::DISCORD:
        //  Made anew each time; its settings are written when it is put away.
        options.wide = true;
        options.own = true;
        m_panel->show_panel(AIPlaysAll::tr_ui("Discord"), AIPlaysAll::Discord::make_discord_panel(m_panel), options);
        break;
    case WindowPanel::ABOUT:{
        //  The window of "About" as a widget of the panel; its connection for the check
        //  for updates lives as long as it does.
        std::shared_ptr<AIPlaysAll::Assistant::HttpTransport> transport(AIPlaysAll::Assistant::make_network_transport());
        std::unique_ptr<QDialog> dialog = AIPlaysAll::make_about(m_panel, about_info(), transport.get());
        QDialog* raw = dialog.release();
        //  (Its own context: the connection, and with it the transport, go after the window's widgets.)
        QObject::connect(raw, &QObject::destroyed, raw, [transport]{});
        //  Its own Close button (and Esc) ends the dialog: the panel goes with it.
        QObject::connect(raw, &QDialog::finished, m_panel, [this]{
            m_panel->hide_panel();
        });
        options.own = true;
        m_panel->show_panel(AIPlaysAll::tr_ui("About"), raw, options);
        break;
    }
    case WindowPanel::NONE:
        break;
    }
    m_window_panel = panel;
}

void MainWindow::closeEvent(QCloseEvent* event){
    //  AIPlaysAll: the options of the panel that is open are written here,
    //  before anything is taken down. They were written only when the window
    //  was destroyed, after the assistant's panel: a close that did not get
    //  that far kept the settings of days before (the AutoStory's start and
    //  end, 17 and 18 November 2026).
    if (m_current_panel != nullptr){
        try{
            m_current_panel->save_settings();
        }catch (...){}
    }
    close_all_windows();
    //  No window is left behind: what is open next to this one (a window that a program
    //  opened, a dialog) closes with it, so that the program ends with its window.
    if (m_panel != nullptr){
        m_panel->hide_panel();
    }
    for (QWidget* widget : QApplication::topLevelWidgets()){
        if (widget != this && widget->isVisible() && !widget->isAncestorOf(this) && widget->windowType() != Qt::Desktop){
            widget->close();
        }
    }
    QMainWindow::closeEvent(event);
}
void MainWindow::resizeEvent(QResizeEvent* event){
    //  In the main window of the program (an installation shown in it) this
    //  window is as large as that one: not the size that is kept.
    if (AIPlaysAll::is_embedded()){
        return;
    }
    m_pending_resize = true;
    GlobalSettings::instance().WINDOW_SIZE->WIDTH.set(width());
    GlobalSettings::instance().WINDOW_SIZE->HEIGHT.set(height());
    m_pending_resize = false;
}

void MainWindow::moveEvent(QMoveEvent* event){
    if (AIPlaysAll::is_embedded()){
        return;
    }
    m_pending_move = true;
    GlobalSettings::instance().WINDOW_SIZE->X_POS.set(x());
    GlobalSettings::instance().WINDOW_SIZE->Y_POS.set(y());
    m_pending_move = false;
}

void MainWindow::close_panel() noexcept{
//    cout << "close_panel(): enter: " << m_current_panel_widget << endl;
    //  Must destroy the widget first since it references the instance.
    if (m_current_panel_widget != nullptr){
        //  Possible optimization. Hide it so Qt doesn't need to recalculate
        //  all the layouts.
        m_current_panel_widget->hide();

        //  The screen gives it back (it was only held there).
        m_app->unhost(m_current_panel_widget);
        QWidget* widget = m_current_panel_widget;
        m_current_panel_widget = nullptr;
        delete widget;
    }

//    cout << "close_panel(): mid: " << m_current_panel_widget << endl;

    //  Now it's safe to destroy the instance.
    if (m_current_panel == nullptr){
        return;
    }

    try{
        m_current_panel->save_settings();
    }catch (...){}

    m_current_panel.reset();
    m_current_panel_descriptor.reset();
}

bool MainWindow::report_new_panel_intent(const PanelDescriptor& descriptor){
    //  No active panel. Proceed with panel change.
    if (m_current_panel == nullptr){
        return true;
    }

    //  Panel is already active. Don't change.
    if (&m_current_panel->descriptor() == &descriptor){
        m_current_panel->save_settings();
        return false;
    }

    return true;
}
void MainWindow::load_panel(
    std::shared_ptr<const PanelDescriptor> descriptor,
    std::unique_ptr<PanelSession> panel
){
    if (m_panel_transition){
        global_logger_tagged().log(
            "Ignoring attempted panel change while existing one is still in progress.",
            COLOR_RED
        );
        return;
    }

    m_panel_transition = true;
    ScopeExit cleanup([&]{
        m_panel_transition = false;
    });
    close_panel();

    //  Make new widget.
    //  (No check for a new version here: that check is for Pokemon
    //  Automation's own releases, not for this fork's builds.)
    try{
        m_current_panel_widget = &dynamic_cast<UiComponentQtWidget*>(
            panel->make_ui_component(this).release()
        )->widget();
//        cout << "load_panel() = " << m_current_panel_widget << endl;
        m_current_panel_descriptor = std::move(descriptor);
        m_current_panel = std::move(panel);
        //  Held by the window's screen, under its header.
        const PanelDescriptor& current = m_current_panel->descriptor();
        int game = -1;
        QString game_name;
        QString title = "Settings";
        //  AIPlaysAll: the settings page has larger letters and more room
        //  (widgets.qss, "ppSettingsPage"); a program's options do not.
        m_current_panel_widget->setProperty("ppSettingsPage", &current == &GlobalSettings_Descriptor::instance());
        //  The widgets of the page were styled when they were made, before the
        //  property was there, so those rules of the application's sheet do not
        //  reach them (v0.2.0.160: the settings kept their small letters). The
        //  page gets the same rules as a sheet of its own, which styles it again.
        if (&current == &GlobalSettings_Descriptor::instance()){
            const QString sheet = qApp->styleSheet();
            const qsizetype start = sheet.indexOf("/* ---- The page Settings");
            if (start >= 0){
                QString own = sheet.mid(start);
                const qsizetype next = own.indexOf("/* ----", 10);
                if (next > 0){
                    own = own.left(next);
                }
                own.replace("QWidget[ppSettingsPage=\"true\"] ", "");
                m_current_panel_widget->setStyleSheet(own);
            }
        }
        if (&current != &GlobalSettings_Descriptor::instance()){
            title = QString::fromStdString(current.display_name());
            const QString name = QString::fromStdString(m_program_list->current_game());
            for (size_t c = 0; c < m_game_list.size(); c++){
                if (m_game_list[c].name == name){
                    game = (int)c;
                }
            }
            game_name = AIPlaysAll::short_game_name(name);
        }
        m_app->host(m_current_panel_widget, game, game_name, title);
        update_resume();
        update_controllers();
        return;
    }catch (Exception& e){
        e.log(global_logger_tagged());
    }catch (std::exception& e){
        global_logger_tagged().log(std::string("MainWindow::load_panel() - Exception: ") + e.what(), COLOR_RED);
    }catch (...){
        global_logger_tagged().log("MainWindow::load_panel() - Unknown Exception", COLOR_RED);
    }
    if (m_current_panel_widget != nullptr){
        m_app->unhost(m_current_panel_widget);
        delete m_current_panel_widget;
        m_current_panel_widget = nullptr;
    }
}
void MainWindow::on_busy(){
    m_busy = true;
    m_busy_since = QDateTime::currentMSecsSinceEpoch();
    m_busy_name = m_current_panel != nullptr
        ? QString::fromStdString(m_current_panel->descriptor().display_name())
        : QString();
    update_busy_text();
}
void MainWindow::start_open_program(int tries){
    ProgramSession* program = dynamic_cast<ProgramSession*>(m_current_panel.get());
    if (program == nullptr){
        return;
    }
    switch (program->current_state()){
    case ProgramState::STOPPED:{
        global_logger_tagged().log("Starting " + m_current_panel->descriptor().display_name() + ": Start was pressed (or the program was double-clicked).");
        const std::string error = program->start_program();
        if (!error.empty()){
            program->report_error(error);
        }
        return;
    }
    case ProgramState::NOT_READY:
        //  Still getting ready (its console, its resources): again soon, for
        //  at most 10 seconds.
        if (tries < 50){
            const PanelSession* panel = m_current_panel.get();
            QTimer::singleShot(200, this, [this, panel, tries]{
                if (m_current_panel.get() == panel){
                    start_open_program(tries + 1);
                }
            });
        }
        return;
    default:
        return;
    }
}
void MainWindow::on_idle(){
    m_busy = false;
    //  (Empty: the header says "Ready" in the language in use.)
    m_app->set_state(false, QString());
    if (m_assistant_panel != nullptr){
        m_assistant_panel->set_program_state(false, QString());
    }
    setWindowTitle(m_base_title);
}
void MainWindow::update_busy_text(){
    if (!m_busy || m_app == nullptr){
        return;
    }
    const qint64 seconds = std::max<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - m_busy_since) / 1000);
    const qint64 hours = seconds / 3600;
    const qint64 minutes = seconds / 60 % 60;
    QString time = QString("%1:%2").arg(minutes, hours > 0 ? 2 : 1, 10, QChar('0')).arg(seconds % 60, 2, 10, QChar('0'));
    if (hours > 0){
        time = QString::number(hours) + ":" + time;
    }
    QString text = AIPlaysAll::tr_ui("Running");
    if (!m_busy_name.isEmpty()){
        text += " " + m_busy_name;
    }
    text += "  " + time;
    m_app->set_state(true, text);
    //  Also along the top of Claude's panel: a run is seen with it open.
    if (m_assistant_panel != nullptr){
        m_assistant_panel->set_program_state(true, text);
    }
    setWindowTitle(text + " - " + m_base_title);
}


void MainWindow::on_config_value_changed(void* object){
    if (object == &GlobalSettings::instance().WINDOW_SIZE->WIDTH || object == &GlobalSettings::instance().WINDOW_SIZE->HEIGHT){
        QMetaObject::invokeMethod(this, [this]{
            if (!m_pending_resize){
                resize(
                    GlobalSettings::instance().WINDOW_SIZE->WIDTH,
                    GlobalSettings::instance().WINDOW_SIZE->HEIGHT
                );
            }
        });
    }else if (object == &GlobalSettings::instance().WINDOW_SIZE->X_POS || object == &GlobalSettings::instance().WINDOW_SIZE->Y_POS){
        QMetaObject::invokeMethod(this, [this]{
            if (!m_pending_move){
                move(
                    move_x_within_screen_bounds(GlobalSettings::instance().WINDOW_SIZE->X_POS),
                    move_y_within_screen_bounds(GlobalSettings::instance().WINDOW_SIZE->Y_POS)
                );
            }
        });        
    }else if (
        object == &*GlobalSettings::instance().THEME ||
        object == &GlobalSettings::instance().WALLPAPER
    ){
        update_wallpaper();
    }
}

void MainWindow::changeEvent(QEvent* event){
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange){
        update_wallpaper();
    }
}

void MainWindow::update_wallpaper(){
    //  A change of style or palette can arrive while the constructor has
    //  not made the central widget yet.
    if (centralwidget == nullptr){
        return;
    }
    GlobalSettings& settings = GlobalSettings::instance();
    const QColor surface_color = palette().color(QPalette::Active, QPalette::Window);
    centralwidget->set_appearance(
        settings.WALLPAPER.IMAGE_FIT,
        settings.WALLPAPER.IMAGE_OVERLAY,
        surface_color
    );
    //  AIPlaysAll: the picture of the setting is drawn by the screens, which
    //  cover this widget (AIPlaysAll::set_custom_background()). Here it would
    //  be read for nothing, and its sheet would change the program's widgets.
    apply_custom_background(settings.WALLPAPER);
    centralwidget->set_image(false, QString());
    const QString error = centralwidget->take_error();

    if (!error.isEmpty()){
        global_logger_tagged().log(
            "Unable to load background image: " + error.toStdString(),
            COLOR_RED
        );
    }

    if (!centralwidget->active()){
        if (!centralwidget->styleSheet().isEmpty()){
            centralwidget->setStyleSheet(QString());
        }
        return;
    }

    const QString surface = QStringLiteral("rgba(%1, %2, %3, 215)")
        .arg(surface_color.red()).arg(surface_color.green()).arg(surface_color.blue());
    const QString stylesheet = QString::fromLatin1(
        // Shared wallpaper surfaces: apply the same translucent theme color.
        "QWidget#backgroundProgramHeader { background-color: %1; }"
        "QWidget#backgroundScrollContents { background-color: %1; }"

        // Shared layout containers and viewports: reveal the wallpaper surfaces.
        "QWidget#backgroundPanelRoot { background-color: transparent; }"
        "QScrollArea#backgroundScrollArea { background-color: transparent; border: none; }"
        "QWidget#backgroundScrollViewport { background-color: transparent; }"

        // QDarkStyle compatibility: its global QWidget background makes these containers opaque.
        "QLabel, QLabel:disabled { background-color: transparent; }"
        "QGroupBox, QGroupBox:disabled { background-color: transparent; }"
        "QWidget[backgroundContainer=\"true\"] { background-color: transparent; }"
    ).arg(surface);
    if (centralwidget->styleSheet() != stylesheet){
        centralwidget->setStyleSheet(stylesheet);
    }
}

void MainWindow::sleep_suppress_state_changed(SleepSuppress new_state){
    //  In words, without colors: the strip has the theme's color.
    QMetaObject::invokeMethod(this, [=, this]{
        switch (new_state){
        case PokemonAutomation::SleepSuppress::NONE:
            set_sleep_label("The computer may sleep");
            break;
        case PokemonAutomation::SleepSuppress::NO_SLEEP:
            set_sleep_label("The computer stays awake");
            break;
        case PokemonAutomation::SleepSuppress::SCREEN_ON:
            set_sleep_label("The screen stays on");
            break;
        }
    });
}
void MainWindow::update_resume(){
    if (m_app == nullptr){
        return;
    }
    std::string game, program;
    m_program_list->persistent_panel(game, program);
    m_app->set_resume(QString::fromStdString(game), QString::fromStdString(program));
}
void MainWindow::update_controllers(){
    if (m_app == nullptr){
        return;
    }
    std::vector<AIPlaysAll::AppController> list;
    if (m_current_panel != nullptr){
        for (const PanelSession::ConsoleController& entry : m_current_panel->console_controllers()){
            if (entry.session == nullptr){
                continue;
            }
            const ControllerSession& session = *entry.session;
            AIPlaysAll::AppController controller;
            controller.console = (int)entry.console;
            const std::shared_ptr<ControllerDescriptor> descriptor = session.descriptor();
            if (descriptor != nullptr){
                const std::string name = descriptor->display_name();
                if (!name.empty() && name != "(none)"){
                    controller.device = QString::fromStdString(name);
                }
                try{
                    controller.interface_name = QString::fromStdString(
                        CONTROLLER_INTERFACE_STRINGS.get_string(descriptor->interface_type)
                    );
                }catch (...){}
            }
            const ControllerType type = session.controller_type();
            if (type != ControllerType::None){
                try{
                    controller.type = QString::fromStdString(CONTROLLER_TYPE_STRINGS.get_string(type));
                }catch (...){}
            }
            if (controller.device.isEmpty()){
                controller.status = AIPlaysAll::AppController::Status::NONE;
            }else{
                switch (session.connection_status()){
                case ControllerConnection::Status::READY:
                    controller.status = AIPlaysAll::AppController::Status::READY;
                    break;
                case ControllerConnection::Status::FAILED_TO_CONNECT:{
                    controller.status = AIPlaysAll::AppController::Status::FAILED;
                    //  The program says why in markup, for its own page.
                    controller.error = QTextDocumentFragment::fromHtml(
                        QString::fromStdString(session.status_text())
                    ).toPlainText().simplified();
                    break;
                }
                default:
                    controller.status = AIPlaysAll::AppController::Status::CONNECTING;
                    break;
                }
            }
            list.push_back(std::move(controller));
        }
    }
    m_app->set_controllers(list);

    std::vector<AIPlaysAll::AppVideo> videos;
    if (m_current_panel != nullptr){
        for (size_t index = 0; index < 16; index++){
            VideoSession* session = m_current_panel->console_video_session(index);
            if (session == nullptr){
                break;
            }
            AIPlaysAll::AppVideo video;
            video.console = (int)index + 1;
            const std::shared_ptr<const VideoSourceDescriptor> descriptor = session->descriptor();
            if (descriptor != nullptr){
                const std::string name = descriptor->display_name();
                if (!name.empty() && name != "(none)"){
                    video.source = QString::fromStdString(name);
                }
            }
            video.live = !video.source.isEmpty() && session->fps_source() >= 1.0;
            videos.push_back(std::move(video));
        }
    }
    m_app->set_videos(videos);

    //  Why the program stopped, when that was an error.
    QString error;
    if (const ProgramSession* program = dynamic_cast<const ProgramSession*>(m_current_panel.get())){
        error = QString::fromStdString(program->last_error()).simplified();
    }
    m_app->set_error(error);
}
void MainWindow::set_sleep_label(const QString& text){
    if (m_app != nullptr){
        m_app->set_sleep_text(text);
    }
}

//  The screens of the setup are the window. What the buttons along the top
//  do is what the buttons of the old top bar did.
void MainWindow::make_app_view(bool test){
    //  The games and their programs, as the list makes them.
    std::vector<AIPlaysAll::HomeProgram> programs;
    m_game_list.clear();
    m_program_list->describe(m_game_list, programs);

    AIPlaysAll::AppActions actions;
    actions.open_program = [this](int game, const QString& program){
        if (m_busy || m_panel_transition || game < 0 || game >= (int)m_game_list.size()){
            return false;
        }
        m_program_list->open_program(game, program.toStdString());
        return m_current_panel != nullptr;
    };
    actions.close_program = [this]{
        if (m_busy || m_panel_transition){
            return false;
        }
        m_panel_transition = true;
        ScopeExit cleanup([&]{
            m_panel_transition = false;
        });
        close_panel();
        m_program_list->clear_current();
        return true;
    };
    actions.settings = [this]{
        show_settings();
    };
    //  (Panels over this window, not windows of their own.)
    actions.about = [this]{
        show_window_panel(WindowPanel::ABOUT);
    };
    actions.output = [this]{
        open_log_file();
    };
    actions.buttons = [this]{
        show_window_panel(WindowPanel::BUTTONS);
    };
    actions.consoles = [this]{
        show_window_panel(WindowPanel::CONSOLES);
    };
    //  The stream: OBS, Twitch and "Start stream" (AIPlaysAll_Obs.h). Not in a
    //  run of the tests: the connection to OBS is made at the first look.
    if (!test && !AIPlaysAll::is_test_run()){
        actions.obs = [this]{
            show_window_panel(WindowPanel::OBS);
        };
        actions.twitch = [this]{
            show_window_panel(WindowPanel::TWITCH);
        };
        actions.discord = [this]{
            show_window_panel(WindowPanel::DISCORD);
        };
        //  A click on a logo switches it, with a dot for on or off; a right
        //  click opens its panel (AppActions::obs_on). The panel opens too
        //  when it cannot be switched (OBS not found or on another computer,
        //  no Twitch channel). OBS: the logo opens OBS and connects, or
        //  closes OBS (asked first while live).
        actions.obs_on = []{
            return AIPlaysAll::Obs::obs().logo_state();
        };
        actions.obs_switch = [this]{
            using AIPlaysAll::Obs::State;
            AIPlaysAll::Obs::Connection& obs = AIPlaysAll::Obs::obs();
            const int on = obs.logo_state();
            if (on < 0){
                return false;
            }
            if (on == 0){
                //  The first time the panel opens too, with its steps.
                return obs.open_from_logo() && AIPlaysAll::Obs::obs_steps_done();
            }
            const State state = obs.status().state;
            if (state == State::LIVE || state == State::RECONNECTING || state == State::STARTING || obs.status().recording){
                AIPlaysAll::confirm_in_panel(
                    this, AIPlaysAll::tr_ui("Close OBS"),
                    AIPlaysAll::tr_ui("OBS is streaming or recording. Close OBS? That stops the stream and the recording."),
                    AIPlaysAll::tr_ui("Close OBS"),
                    []{ (void)AIPlaysAll::Obs::obs().close_obs(); }
                );
                return true;
            }
            //  Not found: the panel opens, with why in its tab Debug.
            return obs.close_obs();
        };
        actions.twitch_on = []{
            return AIPlaysAll::Twitch::global_twitch_settings().CHAT_DETOURS ? 1 : 0;
        };
        actions.twitch_switch = []{
            AIPlaysAll::Twitch::TwitchStreamOption& twitch = AIPlaysAll::Twitch::global_twitch_settings();
            const bool on = !twitch.CHAT_DETOURS;
            if (on && ((std::string)twitch.CHANNEL).empty()){
                return false;
            }
            twitch.CHAT_DETOURS = on;
            AIPlaysAll::Twitch::save_global_twitch_settings();
            global_logger_tagged().log(
                std::string("Twitch: the chat that may deviate is ") + (on ? "on" : "off") +
                " (the Twitch logo); a program that runs takes it at its next start.",
                COLOR_BLUE
            );
            return true;
        };
        actions.discord_on = []{
            return AIPlaysAll::Discord::discord_settings().PRESENCE.ON ? 1 : 0;
        };
        actions.discord_switch = []{
            AIPlaysAll::Discord::PresenceOption& presence = AIPlaysAll::Discord::discord_settings().PRESENCE;
            const bool on = !presence.ON;
            presence.ON = on;
            AIPlaysAll::Discord::save_discord_settings();
            global_logger_tagged().log(
                std::string("Discord: the status is ") + (on ? "on" : "off") + " (the Discord logo).",
                COLOR_BLUE
            );
            return true;
        };
        //  The status in Discord and the messages of the stream (once).
        AIPlaysAll::Discord::start();
        actions.stream_state = []{
            using AIPlaysAll::Obs::State;
            using Look = AIPlaysAll::StreamButtonState::Look;
            //  AIPlaysAll: the stream without OBS (panel Twitch), when it is on.
            if (AIPlaysAll::DirectStream::in_use() || AIPlaysAll::DirectStream::running()){
                using Direct = AIPlaysAll::DirectStream::State;
                const AIPlaysAll::DirectStream::Status direct = AIPlaysAll::DirectStream::status();
                AIPlaysAll::StreamButtonState out;
                switch (direct.state){
                case Direct::LIVE:
                    out.look = direct.picture ? Look::LIVE : Look::PROBLEM;
                    out.text = direct.picture
                        ? AIPlaysAll::tr_ui("Live %1").arg(AIPlaysAll::Obs::duration_text(direct.live_ms))
                        : AIPlaysAll::tr_ui("Live %1, no picture").arg(AIPlaysAll::Obs::duration_text(direct.live_ms));
                    break;
                case Direct::STARTING:
                case Direct::RECONNECTING:
                case Direct::STOPPING:
                    out.look = Look::BUSY;
                    out.text = AIPlaysAll::DirectStream::state_text(direct.state);
                    break;
                case Direct::OFF:
                    out.look = direct.error.isEmpty() ? Look::IDLE : Look::PROBLEM;
                    out.text = AIPlaysAll::tr_ui("Start stream");
                    break;
                }
                return out;
            }
            const AIPlaysAll::Obs::Status& status = AIPlaysAll::Obs::obs().status();
            AIPlaysAll::StreamButtonState out;
            //  A new try on its own while OBS is closed: shown as before the try.
            const State state = status.state == State::CONNECTING && status.quiet_retry ? State::NO_OBS : status.state;
            switch (state){
            case State::LIVE:
                out.look = Look::LIVE;
                out.text = AIPlaysAll::tr_ui("Live %1").arg(AIPlaysAll::Obs::duration_text(status.live_ms));
                //  The phone is streamed, and its picture is gone.
                if (status.phone_lost){
                    out.look = Look::PROBLEM;
                    out.text = AIPlaysAll::tr_ui("Live %1, no phone").arg(AIPlaysAll::Obs::duration_text(status.live_ms));
                }
                break;
            case State::RECONNECTING:
            case State::STARTING:
            case State::STOPPING:
            case State::OPENING_OBS:
            case State::CONNECTING:
                out.look = Look::BUSY;
                out.text = AIPlaysAll::Obs::state_text(status.state);
                break;
            case State::NO_PASSWORD:
            case State::WRONG_PASSWORD:
                out.look = Look::PROBLEM;
                out.text = AIPlaysAll::tr_ui("OBS: password");
                break;
            case State::OFF:
            case State::NO_OBS:
            case State::READY:
                out.look = status.error.isEmpty() ? Look::IDLE : Look::PROBLEM;
                out.text = AIPlaysAll::tr_ui("Start stream");
                break;
            }
            return out;
        };
        actions.stream_pressed = [this]{
            using AIPlaysAll::Obs::State;
            //  AIPlaysAll: the stream without OBS (panel Twitch), when it is on.
            if (AIPlaysAll::DirectStream::in_use() || AIPlaysAll::DirectStream::running()){
                if (AIPlaysAll::DirectStream::running()){
                    const AIPlaysAll::DirectStream::Status direct = AIPlaysAll::DirectStream::status();
                    if (direct.state == AIPlaysAll::DirectStream::State::LIVE && AIPlaysAll::Obs::obs_settings().ASK_BEFORE_STOP){
                        AIPlaysAll::confirm_in_panel(
                            this, AIPlaysAll::tr_ui("Stop stream"),
                            AIPlaysAll::tr_ui("Stop the stream? It has been live for %1.").arg(AIPlaysAll::Obs::duration_text(direct.live_ms)),
                            AIPlaysAll::tr_ui("Stop stream"),
                            []{ AIPlaysAll::DirectStream::stop(); }
                        );
                        return;
                    }
                    AIPlaysAll::DirectStream::stop();
                    return;
                }
                QString error;
                if (!AIPlaysAll::DirectStream::start(error)){
                    //  Something to set first (the key): the panel says what.
                    show_window_panel(WindowPanel::TWITCH);
                }
                return;
            }
            AIPlaysAll::Obs::Connection& obs = AIPlaysAll::Obs::obs();
            switch (obs.status().state){
            case State::LIVE:
            case State::RECONNECTING:
                if (AIPlaysAll::Obs::obs_settings().ASK_BEFORE_STOP){
                    //  Asked in the panel of the window, not in a window of its own.
                    AIPlaysAll::confirm_in_panel(
                        this, AIPlaysAll::tr_ui("Stop stream"),
                        AIPlaysAll::tr_ui("Stop the stream? It has been live for %1.").arg(AIPlaysAll::Obs::duration_text(obs.status().live_ms)),
                        AIPlaysAll::tr_ui("Stop stream"),
                        []{ AIPlaysAll::Obs::obs().stop_stream(); }
                    );
                    return;
                }
                obs.stop_stream();
                return;
            case State::STARTING:
            case State::STOPPING:
            case State::OPENING_OBS:
            case State::CONNECTING:
                return;
            case State::READY:
                if (!obs.start_stream()){
                    show_window_panel(WindowPanel::OBS);
                }
                return;
            case State::OFF:
            case State::NO_PASSWORD:
            case State::WRONG_PASSWORD:
                //  Something to set first: the panel says what.
                show_window_panel(WindowPanel::OBS);
                return;
            case State::NO_OBS:
                if (!obs.start_stream()){
                    show_window_panel(WindowPanel::OBS);
                }
                return;
            }
        };
    }
    //  The tour of the screen, once: a file in the settings folder says it was seen.
    {
        const QString seen = QString::fromStdString(SETTINGS_PATH()) + "tour-seen.txt";
        //  Not in a run of the tests, nor in an installation inside the main window.
        actions.tour = !test && !AIPlaysAll::is_test_run() && !AIPlaysAll::is_embedded() && !QFileInfo::exists(seen);
        actions.tour_done = [seen, test]{
            if (test){
                return;
            }
            QFile file(seen);
            if (file.open(QIODevice::WriteOnly)){
                file.write("The tour of the screen was shown. Delete this file to see it at the next start.\n");
            }
        };
    }
    actions.claude = [this](bool show){
        show_assistant(show);
    };
    actions.claude_width_changed = [this](int width){
        if (m_assistant != nullptr && m_assistant->settings().panel_width != width){
            m_assistant->settings().panel_width = width;
            m_assistant->save_settings();
        }
    };
    //  Start on the page with the programs: started once it is open.
    actions.start_program = [this]{
        QTimer::singleShot(0, this, [this]{
            start_open_program(0);
        });
    };
    //  Stop there.
    actions.stop_program = [this]{
        if (ProgramSession* program = dynamic_cast<ProgramSession*>(m_current_panel.get())){
            global_logger_tagged().log("Stopping " + m_current_panel->descriptor().display_name() + ": Stop on the page with the programs.");
            const std::string error = program->stop_program();
            if (!error.empty()){
                program->report_error(error);
            }
        }
    };
    //  The program's picture for that page while it runs there (it has the
    //  capture card): the newest one, once, up to 1920 wide (the page makes
    //  it as big as it draws it: its large layouts were blurry at 960).
    {
        std::shared_ptr<WallClock> last = std::make_shared<WallClock>(WallClock::min());
        actions.program_picture = [this, last](double& fps) -> QImage{
            fps = 0;
            if (m_current_panel == nullptr){
                return QImage();
            }
            VideoSession* session = m_current_panel->console_video_session(0);
            if (session == nullptr){
                return QImage();
            }
            fps = session->fps_source();
            const VideoSnapshot snapshot = session->snapshot_recent_nonblocking(current_time() - std::chrono::seconds(2));
            if (!snapshot.frame || snapshot.frame->width() == 0 || snapshot.frame->height() == 0 || snapshot.timestamp == *last){
                return QImage();
            }
            *last = snapshot.timestamp;
            const size_t width = std::min<size_t>(1920, snapshot.frame->width());
            const size_t height = std::max<size_t>(1, snapshot.frame->height() * width / snapshot.frame->width());
            return scaled_to_QImage(*snapshot.frame, width, height);
        };
    }
    //  The overview of the installations (the screen puts this window away).
    actions.installations = []{
        AIPlaysAll::show_instances_overview();
    };
    actions.keep_screen_on = [this, test](bool on){
        if (on){
            m_sleep_scope.reset(new SleepSuppressScope(SleepSuppress::SCREEN_ON));
        }else{
            m_sleep_scope.reset();
        }
        //  Kept for the next start. (The test must not change the settings.)
        if (!test){
            GlobalSettings::instance().KEEP_SCREEN_ON = on;
            try{
                PERSISTENT_SETTINGS().write();
            }catch (...){
                global_logger_tagged().log("The switch for the screen could not be written to the settings file.", COLOR_RED);
            }
        }
    };

    m_app = AIPlaysAll::make_main_view(centralwidget, m_game_list, std::move(programs), std::move(actions), test);
    QVBoxLayout* layout = new QVBoxLayout(centralwidget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_app->widget());
    update_resume();
    //  Which controller the open program has, in the header of its page. (The
    //  test has no event loop: there the timer never fires.)
    update_controllers();
    QTimer* controllers = new QTimer(this);
    controllers->setInterval(500);
    connect(controllers, &QTimer::timeout, this, [this]{
        update_controllers();
        update_busy_text();
    });
    controllers->start();
    //  AIPlaysAll: the watch page in the browser, if it is turned on.
    if (!test){
        AIPlaysAll::start_watch_service();
        //  What the page may open: the games and programs of the lists, and
        //  opening one as a click on it does (the page then starts it).
        AIPlaysAll::WatchOpener opener;
        opener.catalog = [this]{
            std::vector<AIPlaysAll::HomeGame> games;
            std::vector<AIPlaysAll::HomeProgram> programs;
            m_program_list->describe(games, programs);
            std::vector<AIPlaysAll::WatchSource::Game> list;
            for (const AIPlaysAll::HomeGame& game : games){
                AIPlaysAll::WatchSource::Game item;
                item.name = game.name.toStdString();
                list.push_back(std::move(item));
            }
            for (const AIPlaysAll::HomeProgram& program : programs){
                if (program.game >= 0 && program.game < (int)list.size()){
                    list[(size_t)program.game].programs.push_back(program.name.toStdString());
                }
            }
            //  A game that is greyed out in the window, or has no program.
            std::vector<AIPlaysAll::WatchSource::Game> shown;
            for (size_t c = 0; c < list.size(); c++){
                if (games[c].enabled && !list[c].programs.empty()){
                    shown.push_back(std::move(list[c]));
                }
            }
            return shown;
        };
        opener.open = [this](const std::string& game, const std::string& program) -> std::string{
            if (m_busy || m_panel_transition){
                return "AIPlaysAll is busy. Try again in a moment.";
            }
            if (!m_program_list->open_program(game, program)){
                return "There is no game \"" + game + "\".";
            }
            if (m_current_panel == nullptr){
                return "The program \"" + program + "\" did not open.";
            }
            return "";
        };
        AIPlaysAll::set_watch_opener(std::move(opener));
    }
    //  As it was left the last time.
    if (!test && GlobalSettings::instance().KEEP_SCREEN_ON){
        m_sleep_scope.reset(new SleepSuppressScope(SleepSuppress::SCREEN_ON));
        m_app->set_keep_on(true);
    }
    MainWindow::sleep_suppress_state_changed(SystemSleepController::instance().current_state());
}




}

