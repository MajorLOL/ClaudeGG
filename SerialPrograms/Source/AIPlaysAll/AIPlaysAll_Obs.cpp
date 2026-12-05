/*  AIPlaysAll OBS: the stream in OBS Studio, from the top bar
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <thread>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHostAddress>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QCameraDevice>
#include <QMediaDevices>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QSettings>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>
#include <QSslSocket>
#include <QTabWidget>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Qt/Options/ConfigWidget.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll/Assistant/Assistant_Settings.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_DirectStream.h"
#include "AIPlaysAll_PhoneFeed.h"
#include "AIPlaysAll_TwitchOverlay.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_Obs.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <wchar.h>
//  windows.h makes TEXT a macro; ObsOption has a TEXT of its own.
#ifdef TEXT
#undef TEXT
#endif
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Obs{

namespace{

const char* const SETTINGS_FILE = "AIPlaysAll-OBS.json";
const char* const PASSWORD_FILE = "AIPlaysAll-OBS-Password.json";
const char* const WEBSOCKET_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
//  The name of the Browser source that "Add the overlay to OBS" makes.
const char* const OVERLAY_SOURCE = "AIPlaysAll overlay";
//  The name of the Browser source with the picture of the phone.
const char* const PHONE_SOURCE = "AIPlaysAll phone";

//  Said whenever the phone goes into the scene: Pokémon GO played by a bot
//  is against Niantic's terms and against Twitch's rule on cheating in online
//  games, so it must not be on a stream (other phone games may).
QString PHONE_GO_WARNING(){
    return tr_ui("The phone is on the stream. Do not stream Pokémon GO played by AIPlaysAll or the bot: Niantic's terms forbid it, and Twitch does not allow cheating in online games. Other phone games are fine.");
}

//  The other sources of "Prepare everything".
const char* const CAPTURE_SOURCE = "AIPlaysAll capture card";
//  The capture card through AIPlaysAll (a Browser source of AIPlaysAll_CardFeed).
const char* const GAME_SOURCE = "AIPlaysAll game";
const char* const CHAT_SOURCE = "AIPlaysAll chat";
//  How long "Prepare everything" may take, at most.
const int PREPARE_WAIT_MS = 30 * 1000;
//  How long Start stream waits for an OBS that it opened.
const int64_t OPEN_WAIT_MS = 60 * 1000;
//  A message larger than this is not OBS.
const qint64 MAX_MESSAGE = 16 * 1024 * 1024;

//  The protocol's numbers (obs-websocket 5).
const int OP_HELLO = 0;
const int OP_IDENTIFY = 1;
const int OP_IDENTIFIED = 2;
const int OP_EVENT = 5;
const int OP_REQUEST = 6;
const int OP_RESPONSE = 7;
//  The events of the outputs (the stream starts and stops).
const int SUBSCRIBE_OUTPUTS = 1 << 6;
//  Close codes of OBS.
const int CLOSE_AUTHENTICATION_FAILED = 4009;
//  How long the login may take, from the connection to "Identified".
const int LOGIN_WAIT_MS = 8000;

Assistant::SecretStore make_password_store(){
    return Assistant::SecretStore(QString::fromStdString(SETTINGS_PATH()) + PASSWORD_FILE);
}

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

QString settings_file(){
    return QString::fromStdString(SETTINGS_PATH()) + SETTINGS_FILE;
}

}



//  ---------------------------------------------------------------------
//  The settings
//  ---------------------------------------------------------------------

ObsOption::ObsOption()
    : GroupOption("OBS Studio", LockMode::UNLOCK_WHILE_RUNNING)
    , TEXT(
        "<b>Once, in OBS:</b> Tools &gt; WebSocket Server Settings &gt; <i>Enable WebSocket server</i>. "
        "<i>Show Connect Info</i> shows the port and the password: save the password above. "
        "OBS itself streams to Twitch: in OBS, Settings &gt; Stream &gt; Service <i>Twitch</i> and "
        "<i>Connect Account</i>."
    )
    , CONNECT(
        "<b>Connect to OBS:</b><br>AIPlaysAll shows how the stream goes in the top bar, and Start stream "
        "starts it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , HOST(
        false,
        "<b>Computer with OBS:</b><br>127.0.0.1 is this computer.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "127.0.0.1",
        "127.0.0.1"
    )
    , PORT(
        "<b>Port of the WebSocket server:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        OBS_PORT_DEFAULT, 1, 65535
    )
    , OPEN_OBS(
        "<b>Open OBS for Start stream:</b><br>When OBS is closed, Start stream opens it and starts the stream "
        "once it is ready.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , OBS_PATH(
        false,
        "<b>Where OBS is:</b><br>obs64.exe.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "C:\\Program Files\\obs-studio\\bin\\64bit\\obs64.exe",
        "C:\\Program Files\\obs-studio\\bin\\64bit\\obs64.exe"
    )
    , IN_BACKGROUND(
        "<b>Start OBS in the background:</b><br>The OBS logo and Start stream open OBS in the system tray "
        "(by the clock): no window, and OBS does not draw its preview, which saves the graphics chip and the "
        "processor. The first time, while OBS is not set up yet, OBS opens with its window. A click on the "
        "tray icon of OBS shows it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , ASK_BEFORE_STOP(
        "<b>Ask before the stream stops:</b><br>A click on the live button in the top bar asks first.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , PHONE_IN_OBS(
        "<b>Phone in OBS:</b><br>Start stream puts the picture of the phone on the Raspberry Pi in the scene, "
        "when a phone is set up and the scene shows no capture card.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , PHONE_PORT(
        "<b>Port of the picture of the phone:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        PhoneFeed::PHONE_PORT_DEFAULT, 1, 65535
    )
    , SCENE_NAME(
        false,
        "<b>Scene of Prepare everything:</b><br>Made when OBS does not have it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "AIPlaysAll",
        "AIPlaysAll"
    )
    , SCENE_PICTURE(
        "<b>Picture of the game in that scene:</b>",
        {
            {ScenePicture::AUTOMATIC,       "automatic",    "Automatic: the capture card, else the phone"},
            {ScenePicture::CAPTURE_CARD,    "capture",      "The capture card"},
            {ScenePicture::PHONE,           "phone",        "The phone (Raspberry Pi)"},
            {ScenePicture::NOTHING,         "nothing",      "Nothing (I add the game myself)"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        ScenePicture::AUTOMATIC
    )
    , CAPTURE_DEVICE(
        false,
        "<b>Capture card for OBS:</b><br>A piece of its name as OBS lists it (\"HD60 X\"). Empty: the first "
        "capture card that OBS lists, one that a scene of OBS has already first.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "",
        "HD60 X"
    )
    , GAME_FROM_AIPLAYSALL(
        "<b>Capture card through AIPlaysAll:</b><br>Windows gives a capture card to one program at a time. "
        "With this on, AIPlaysAll keeps the card and Prepare everything shows its picture in OBS (a Browser source), "
        "so both have the game. Off: OBS opens the card itself, and AIPlaysAll has no picture while OBS has it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , GAME_QUALITY(
        "<b>Quality of the game for OBS:</b><br>The pictures are made for OBS only while it looks. Higher costs more of the processor.",
        {
            {CardFeed::Quality::LIGHT,      "light",    "720p, 30 fps (light)"},
            {CardFeed::Quality::FULL_30,    "full30",   "1080p, 30 fps"},
            {CardFeed::Quality::FULL_60,    "full60",   "1080p, 60 fps (heavy)"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        CardFeed::Quality::LIGHT
    )
    , SCENE_CHAT(
        "<b>Chat in that scene:</b><br>The chat of your Twitch channel (panel Twitch) as a column on the right; "
        "the game gets the rest.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
{
    PA_ADD_OPTION(CONNECT);
    PA_ADD_OPTION(HOST);
    PA_ADD_OPTION(PORT);
    PA_ADD_OPTION(OPEN_OBS);
    PA_ADD_OPTION(OBS_PATH);
    PA_ADD_OPTION(IN_BACKGROUND);
    PA_ADD_OPTION(ASK_BEFORE_STOP);
    PA_ADD_OPTION(PHONE_IN_OBS);
    PA_ADD_OPTION(PHONE_PORT);
    PA_ADD_OPTION(SCENE_NAME);
    PA_ADD_OPTION(SCENE_PICTURE);
    PA_ADD_OPTION(CAPTURE_DEVICE);
    PA_ADD_OPTION(GAME_FROM_AIPLAYSALL);
    PA_ADD_OPTION(GAME_QUALITY);
    PA_ADD_OPTION(SCENE_CHAT);
    PA_ADD_STATIC(TEXT);
}

ObsOption& obs_settings(){
    static ObsOption* settings = []{
        ObsOption* option = new ObsOption();
        try{
            const std::string path = settings_file().toStdString();
            if (QFileInfo::exists(settings_file())){
                option->load_json(load_json_file(path));
            }
        }catch (...){
            global_logger_tagged().log("OBS: its settings could not be read; the standard ones are used.", COLOR_ORANGE);
        }
        CardFeed::set_quality((CardFeed::Quality)option->GAME_QUALITY);
        return option;
    }();
    return *settings;
}

void save_obs_settings(){
    try{
        QDir().mkpath(QString::fromStdString(SETTINGS_PATH()));
        obs_settings().to_json().dump(settings_file().toStdString());
        CardFeed::set_quality((CardFeed::Quality)obs_settings().GAME_QUALITY);
    }catch (...){
        global_logger_tagged().log("OBS: its settings could not be written.", COLOR_RED);
    }
}

namespace{

//  The obs64.exe in the folder of an installation of OBS.
QString obs_exe_in(const QString& folder){
    QString dir = folder.trimmed();
    if (dir.startsWith('"')){
        dir = dir.mid(1);
    }
    if (dir.endsWith('"')){
        dir.chop(1);
    }
    if (dir.isEmpty()){
        return QString();
    }
    if (dir.endsWith(".exe", Qt::CaseInsensitive)){
        return dir;
    }
    return QDir(dir).filePath("bin/64bit/obs64.exe");
}

}

QString find_obs(){
    const QString configured = QString::fromStdString(obs_settings().OBS_PATH).trimmed();
    if (!configured.isEmpty() && QFileInfo::exists(configured)){
        return configured;
    }
    QStringList places;
#ifdef _WIN32
    //  The installer of OBS writes its folder here; Uninstall has its icon
    //  (the path of obs64.exe, sometimes with ",0").
    for (QSettings::Format format : {QSettings::Registry64Format, QSettings::Registry32Format}){
        QSettings obs_key("HKEY_LOCAL_MACHINE\\SOFTWARE\\OBS Studio", format);
        places << obs_exe_in(obs_key.value("Default").toString());
        QSettings uninstall("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\OBS Studio", format);
        QString icon = uninstall.value("DisplayIcon").toString();
        const int comma = icon.lastIndexOf(',');
        if (comma > 0 && !icon.mid(comma + 1).contains('\\')){
            icon = icon.left(comma);
        }
        places << obs_exe_in(icon);
    }
    for (const char* variable : {"ProgramW6432", "ProgramFiles", "ProgramFiles(x86)"}){
        const QString root = qEnvironmentVariable(variable);
        if (!root.isEmpty()){
            places << QDir(root).filePath("obs-studio/bin/64bit/obs64.exe");
            places << QDir(root).filePath("Steam/steamapps/common/OBS Studio/bin/64bit/obs64.exe");
        }
    }
#endif
    for (const QString& place : places){
        if (place.isEmpty() || !QFileInfo::exists(place)){
            continue;
        }
        const QString found = QDir::toNativeSeparators(QFileInfo(place).absoluteFilePath());
        obs_settings().OBS_PATH.set(found.toStdString());
        save_obs_settings();
        global_logger_tagged().log("OBS: found at " + found.toStdString() + ".", COLOR_BLUE);
        return found;
    }
    return QString();
}

bool obs_running(){
#ifdef _WIN32
    static int64_t looked_ms = 0;
    static bool running = false;
    const int64_t now = now_ms();
    if (now - looked_ms < 1000){
        return running;
    }
    looked_ms = now;
    running = false;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE){
        return false;
    }
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)){
        if (_wcsicmp(entry.szExeFile, L"obs64.exe") == 0){
            running = true;
            break;
        }
    }
    CloseHandle(snapshot);
    return running;
#else
    return false;
#endif
}

bool obs_is_local(){
    const std::string host = obs_settings().HOST;
    return host.empty() || host == "127.0.0.1" || host == "localhost" || host == "::1";
}

QString obs_password(){
    return make_password_store().get(Assistant::Secret::OBS_PASSWORD);
}
bool set_obs_password(const QString& password, QString& error){
    Assistant::SecretStore store = make_password_store();
    return store.set(Assistant::Secret::OBS_PASSWORD, password.trimmed(), error);
}

bool obs_is_on_this_computer(){
    const QString host = QString::fromStdString((std::string)obs_settings().HOST).trimmed().toLower();
    return host.isEmpty() || host == "127.0.0.1" || host == "localhost" || host == "::1";
}

//  obs-websocket 5 keeps its settings in plugin_config/obs-websocket/config.json
//  of OBS's folder (since 5.1); before that in the section [OBSWebSocket] of
//  global.ini. OBS's folder is %APPDATA%\obs-studio (~/.config/obs-studio
//  elsewhere); a portable OBS keeps it next to obs64.exe (config/obs-studio).
ObsLocalConfig local_obs_config(){
    ObsLocalConfig out;
    QStringList folders;
    const QString appdata = qEnvironmentVariable("APPDATA");
    if (!appdata.isEmpty()){
        folders << appdata + "/obs-studio";
    }
    folders << QDir::homePath() + "/.config/obs-studio";
    const QString exe = QString::fromStdString((std::string)obs_settings().OBS_PATH);
    if (!exe.isEmpty()){
        //  ...\obs-studio\bin\64bit\obs64.exe -> ...\obs-studio\config\obs-studio
        folders << QFileInfo(exe).absoluteDir().absoluteFilePath("../../config/obs-studio");
    }
    for (const QString& folder : folders){
        QFile json(folder + "/plugin_config/obs-websocket/config.json");
        if (json.open(QIODevice::ReadOnly)){
            const QJsonObject o = QJsonDocument::fromJson(json.readAll()).object();
            if (!o.isEmpty()){
                out.found = true;
                out.file = QDir::toNativeSeparators(json.fileName());
                out.enabled = o.value("server_enabled").toBool(false);
                out.auth = o.value("auth_required").toBool(true);
                out.port = (uint16_t)o.value("server_port").toInt(0);
                out.password = o.value("server_password").toString();
                return out;
            }
        }
        //  The older place: an .ini file, read by hand (QSettings would
        //  need QtCore's ini support to be the same as OBS's).
        QFile ini(folder + "/global.ini");
        if (!ini.open(QIODevice::ReadOnly | QIODevice::Text)){
            continue;
        }
        bool inside = false;
        bool any = false;
        while (!ini.atEnd()){
            const QString line = QString::fromUtf8(ini.readLine()).trimmed();
            if (line.startsWith('[')){
                inside = line.compare("[OBSWebSocket]", Qt::CaseInsensitive) == 0;
                continue;
            }
            const qsizetype eq = line.indexOf('=');
            if (!inside || eq <= 0){
                continue;
            }
            const QString key = line.left(eq).trimmed();
            const QString value = line.mid(eq + 1).trimmed();
            any = true;
            if (key == "ServerEnabled"){
                out.enabled = value == "true";
            }else if (key == "AuthRequired"){
                out.auth = value == "true";
            }else if (key == "ServerPort"){
                out.port = (uint16_t)value.toUInt();
            }else if (key == "ServerPassword"){
                out.password = value;
            }
        }
        if (any){
            out.found = true;
            out.file = QDir::toNativeSeparators(ini.fileName());
            return out;
        }
    }
    return out;
}

QString password_for_obs(bool& taken){
    taken = false;
    const QString saved = obs_password();
    if (!obs_is_on_this_computer()){
        return saved;
    }
    const ObsLocalConfig local = local_obs_config();
    if (!local.found || !local.auth || local.password.isEmpty() || local.password == saved){
        return saved;
    }
    QString error;
    set_obs_password(local.password, error);
    taken = true;
    return local.password;
}


QString state_text(State state){
    switch (state){
    case State::OFF:            return tr_ui("Not connected to OBS");
    case State::NO_OBS:         return tr_ui("OBS does not answer");
    case State::CONNECTING:     return tr_ui("Connecting to OBS...");
    case State::OPENING_OBS:    return tr_ui("Opening OBS...");
    case State::NO_PASSWORD:    return tr_ui("OBS asks for its password");
    case State::WRONG_PASSWORD: return tr_ui("The password of OBS is wrong");
    case State::READY:          return tr_ui("Ready, not live");
    case State::STARTING:       return tr_ui("Starting...");
    case State::LIVE:           return tr_ui("Live");
    case State::RECONNECTING:   return tr_ui("Reconnecting...");
    case State::STOPPING:       return tr_ui("Stopping...");
    }
    return QString();
}

QString duration_text(int64_t ms){
    const int64_t seconds = std::max<int64_t>(0, ms / 1000);
    const int64_t h = seconds / 3600;
    const int64_t m = seconds / 60 % 60;
    const int64_t s = seconds % 60;
    if (h > 0){
        return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    }
    return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}


QString explain_close_code(int code){
    switch (code){
    case 1000:
    case 1001:
        return tr_ui("OBS closed the connection (OBS was closed, or its WebSocket server was turned off).");
    case 4009:
        return tr_ui("The password is wrong. In OBS: Tools > WebSocket Server Settings > Show Connect Info, copy the password and save it again in the tab Settings.");
    case 4010:
        return tr_ui("This OBS speaks another version of the WebSocket protocol. AIPlaysAll needs OBS 28 or newer (obs-websocket 5).");
    case 4011:
        return tr_ui("OBS ended the session (someone pressed \"Disconnect\" in OBS, or its WebSocket settings changed).");
    default:
        break;
    }
    if (code >= 4000 && code < 5000){
        return tr_ui("OBS refused what AIPlaysAll sent (code %1). Please send the tab Debug with Copy to the makers.").arg(code);
    }
    return tr_ui("OBS closed the connection (code %1).").arg(code);
}

QString explain_socket_error(int error, const QString& host, uint16_t port, const QString& error_string){
    const QString where = host + ":" + QString::number(port);
    switch ((QAbstractSocket::SocketError)error){
    case QAbstractSocket::ConnectionRefusedError:
        return tr_ui("Nothing answers at %1. Is OBS open, and is its WebSocket server on (in OBS: Tools > WebSocket Server Settings > Enable WebSocket server)? Is the port the same as there?").arg(where);
    case QAbstractSocket::HostNotFoundError:
        return tr_ui("The computer \"%1\" is not found. Check the name or the IP address in the tab Settings (127.0.0.1 is this computer).").arg(host);
    case QAbstractSocket::SocketTimeoutError:
    case QAbstractSocket::NetworkError:
        return tr_ui("%1 does not answer. Is that computer on and in the same network, and does its firewall let port %2 through?").arg(host).arg(port);
    case QAbstractSocket::RemoteHostClosedError:
        return tr_ui("OBS closed the connection.");
    case QAbstractSocket::SocketAccessError:
        return tr_ui("Windows does not let AIPlaysAll connect (a firewall or an antivirus?): %1").arg(error_string);
    default:
        return tr_ui("The connection to %1 failed: %2").arg(where, error_string);
    }
}



//  ---------------------------------------------------------------------
//  The WebSocket bits
//  ---------------------------------------------------------------------

QByteArray websocket_accept(const QByteArray& key){
    return QCryptographicHash::hash(key + WEBSOCKET_GUID, QCryptographicHash::Sha1).toBase64();
}

QString obs_authentication(const QString& password, const QString& salt, const QString& challenge){
    const QByteArray secret = QCryptographicHash::hash((password + salt).toUtf8(), QCryptographicHash::Sha256).toBase64();
    return QString::fromLatin1(
        QCryptographicHash::hash(secret + challenge.toUtf8(), QCryptographicHash::Sha256).toBase64()
    );
}

namespace{
//  A byte of a frame (not a constant cast: MSVC warns when one is cut).
char frame_byte(qint64 value){
    return static_cast<char>(static_cast<uint8_t>(value & 0xff));
}
}

QByteArray client_frame(int opcode, const QByteArray& payload, const QByteArray& mask){
    QByteArray frame;
    frame.append(frame_byte(0x80 | (opcode & 0x0f)));
    const qint64 size = payload.size();
    if (size < 126){
        frame.append(frame_byte(0x80 | size));
    }else if (size < 65536){
        frame.append(frame_byte(0x80 | 126));
        frame.append(frame_byte(size >> 8));
        frame.append(frame_byte(size));
    }else{
        frame.append(frame_byte(0x80 | 127));
        for (int shift = 56; shift >= 0; shift -= 8){
            frame.append(frame_byte(size >> shift));
        }
    }
    frame.append(mask.left(4));
    QByteArray masked = payload;
    for (qint64 c = 0; c < masked.size(); c++){
        masked[c] = (char)(masked[c] ^ mask[c % 4]);
    }
    frame.append(masked);
    return frame;
}

bool read_frame(const QByteArray& buffer, bool& fin, int& opcode, QByteArray& payload, int& used){
    if (buffer.size() < 2){
        return false;
    }
    const uint8_t b0 = (uint8_t)buffer[0];
    const uint8_t b1 = (uint8_t)buffer[1];
    fin = (b0 & 0x80) != 0;
    opcode = b0 & 0x0f;
    const bool masked = (b1 & 0x80) != 0;
    qint64 size = b1 & 0x7f;
    qint64 pos = 2;
    if (size == 126){
        if (buffer.size() < 4){
            return false;
        }
        size = ((qint64)(uint8_t)buffer[2] << 8) | (uint8_t)buffer[3];
        pos = 4;
    }else if (size == 127){
        if (buffer.size() < 10){
            return false;
        }
        size = 0;
        for (int c = 2; c < 10; c++){
            size = (size << 8) | (uint8_t)buffer[c];
        }
        pos = 10;
    }
    if (size < 0 || size > MAX_MESSAGE){
        //  Not OBS: taken as a close.
        opcode = 8;
        payload.clear();
        used = (int)buffer.size();
        return true;
    }
    QByteArray mask;
    if (masked){
        if (buffer.size() < pos + 4){
            return false;
        }
        mask = buffer.mid(pos, 4);
        pos += 4;
    }
    if (buffer.size() < pos + size){
        return false;
    }
    payload = buffer.mid(pos, size);
    if (masked){
        for (qint64 c = 0; c < payload.size(); c++){
            payload[c] = (char)(payload[c] ^ mask[c % 4]);
        }
    }
    used = (int)(pos + size);
    return true;
}

namespace{
//  OBS's canvas from GetVideoSettings (1920 x 1080 when it does not say).
QSize canvas_of(bool got, const QJsonObject& video){
    const int width = got ? video.value("baseWidth").toInt(1920) : 1920;
    const int height = got ? video.value("baseHeight").toInt(1080) : 1080;
    return QSize(width > 0 ? width : 1920, height > 0 ? height : 1080);
}

//  A Window or Game Capture of the program's own window ("window" is
//  "title:class:file" in OBS on Windows), or of Pokemon Automation's.
bool is_own_window_capture(const QString& kind, const QJsonObject& settings){
    if (kind != "window_capture" && kind != "game_capture"){
        return false;
    }
    const QString window = settings.value("window").toString().toLower();
    return window.endsWith(":aiplaysall.exe") || window.endsWith(":serialprograms.exe");
}
}

int run_obs_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        log += (ok ? "  OK      " : "  FAILED  ") + what + "\n";
        if (!ok){
            failed++;
        }
    };
    //  RFC 6455, 1.3.
    check(websocket_accept("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", "the answer of the WebSocket handshake");
    //  Two frames, one short and one with a 16-bit length, read back.
    const QByteArray mask("\x01\x02\x03\x04", 4);
    const QByteArray small = client_frame(1, "{\"op\":1}", mask);
    QByteArray big_text(300, 'x');
    const QByteArray big = client_frame(1, big_text, mask);
    bool fin = false;
    int opcode = 0;
    QByteArray payload;
    int used = 0;
    check(read_frame(small, fin, opcode, payload, used) && fin && opcode == 1 && payload == "{\"op\":1}" && used == small.size(),
        "a short masked frame is read back");
    check(read_frame(big, fin, opcode, payload, used) && payload == big_text && used == big.size(),
        "a frame of 300 bytes is read back");
    check(!read_frame(big.left(100), fin, opcode, payload, used), "half a frame waits for the rest");
    //  The same password, salt and challenge give the same answer, and
    //  another password another one.
    const QString a = obs_authentication("secret", "salt", "challenge");
    check(a.size() == 44 && a == obs_authentication("secret", "salt", "challenge") && a != obs_authentication("other", "salt", "challenge"),
        "the answer to OBS's password challenge");
    check(duration_text(3723000) == "1:02:03" && duration_text(65000) == "1:05", "the time of the stream");
    //  The layout of Prepare everything.
    {
        const SceneLayout layout_plain = scene_layout(1920, 1080, false);
        check(layout_plain.game == QRect(0, 0, 1920, 1080) && layout_plain.chat.isEmpty(), "Prepare everything: the game fills a scene without the chat");
        check(layout_plain.overlay == QRect(1920 - 600 - 24, 24, 600, 300), "Prepare everything: the overlay in the top right corner");
        const SceneLayout layout_chat = scene_layout(1920, 1080, true);
        const QRect canvas_1080(0, 0, 1920, 1080);
        check(!layout_chat.chat.isEmpty() && layout_chat.chat.right() == 1919 && layout_chat.chat.height() == 1080 && !layout_chat.chat.intersects(layout_chat.game),
            "Prepare everything: the chat is a column on the right, beside the game");
        check(std::abs(layout_chat.game.width() * 9 - layout_chat.game.height() * 16) <= 16 && layout_chat.game.x() == 0,
            "Prepare everything: the game keeps 16:9 beside the chat");
        check(canvas_1080.contains(layout_chat.overlay) && !layout_chat.overlay.intersects(layout_chat.game) && !layout_chat.overlay.intersects(layout_chat.chat),
            "Prepare everything: with the chat, the overlay is under the game");
        const SceneLayout layout_720 = scene_layout(1280, 720, true);
        check(QRect(0, 0, 1280, 720).contains(layout_720.overlay) && QRect(0, 0, 1280, 720).contains(layout_720.chat),
            "Prepare everything: a 720p canvas holds everything");
        const SceneLayout layout_none = scene_layout(0, 0, true);
        check(layout_none.game.width() > 0 && layout_none.overlay.width() > 0, "Prepare everything: a canvas without a size gives no empty boxes");
        check(chat_url(" #AIPlaysAll ") == "https://www.twitch.tv/popout/aiplaysall/chat?popout=&darkpopout=" && chat_url("").isEmpty(),
            "Prepare everything: the address of the chat");
    }
    //  The explanations of the tab Debug.
    check(!explain_close_code(4009).isEmpty() && explain_close_code(4009) != explain_close_code(1000), "a wrong password is explained");
    check(explain_close_code(4999).contains("4999"), "an unknown close code is named");
    check(explain_socket_error(QAbstractSocket::ConnectionRefusedError, "127.0.0.1", 4455, "x").contains("127.0.0.1:4455"),
        "a refused connection names the computer and the port");
    {
        Twitch::DebugLog debug;
        debug.add("a");
        debug.add("a");
        debug.add("b", true);
        const std::vector<Twitch::DebugLine> lines = debug.lines();
        check(lines.size() == 2 && lines[0].repeats == 2 && lines[1].problem && debug.text().find("(x2)") != std::string::npos,
            "the tab Debug counts a line that comes again");
        const uint64_t version = debug.version();
        debug.clear();
        check(debug.lines().empty() && debug.version() != version, "the tab Debug is cleared");
    }
    check(is_own_window_capture("window_capture", QJsonObject{{"window", "SerialPrograms [Profile: x]:Qt6110QWindowIcon:SerialPrograms.exe"}}) &&
        is_own_window_capture("game_capture", QJsonObject{{"window", "AIPlaysAll:Qt6110QWindowIcon:AIPlaysAll.exe"}}) &&
        !is_own_window_capture("window_capture", QJsonObject{{"window", "OBS:Qt6QWindowIcon:obs64.exe"}}) &&
        !is_own_window_capture("browser_source", QJsonObject{{"window", "x:y:AIPlaysAll.exe"}}),
        "a Window Capture of the program (also of SerialPrograms) is found, and nothing else");
    check(canvas_of(true, QJsonObject{{"baseWidth", 1280}, {"baseHeight", 720}}) == QSize(1280, 720) && canvas_of(false, QJsonObject()) == QSize(1920, 1080),
        "the canvas of OBS for the phone");
    //  The picture of the phone for OBS.
    QString phone_log;
    const int phone_failed = PhoneFeed::run_phone_feed_self_check(phone_log);
    log += phone_log;
    failed += phone_failed;
    //  The picture of the capture card for OBS.
    QString card_log;
    const int card_failed = CardFeed::run_card_feed_self_check(card_log);
    log += card_log;
    failed += card_failed;
    //  The stream without OBS.
    QString direct_log;
    const int direct_failed = DirectStream::run_direct_stream_self_check(direct_log);
    log += direct_log;
    failed += direct_failed;
    return failed;
}



//  ---------------------------------------------------------------------
//  The connection
//  ---------------------------------------------------------------------

Connection::Connection(QObject* parent)
    : QObject(parent)
    , m_socket(this)
    , m_retry(this)
    , m_poll(this)
{
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, [this]{
        connect_now();
    });
    m_poll.setInterval(500);
    connect(&m_poll, &QTimer::timeout, this, [this]{
        poll();
    });
    m_stuck.setSingleShot(true);
    connect(&m_stuck, &QTimer::timeout, this, [this]{
        on_stuck();
    });
    connect(&m_socket, &QTcpSocket::connected, this, [this]{
        on_connected();
    });
    //  The page of the card answers, or not (probe_card_feed()).
    connect(&m_probe, &QTcpSocket::connected, this, [this]{
        m_probe.abort();
        const int before = m_feed_up;
        m_feed_up = 1;
        if (before != 1 && m_status.game_shown == 1){
            refresh_game();
        }
    });
    connect(&m_probe, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError){
        m_probe.abort();
        m_feed_up = 0;
    });
    connect(&m_socket, &QTcpSocket::readyRead, this, [this]{
        on_ready_read();
    });
    connect(&m_socket, &QTcpSocket::disconnected, this, [this]{
        on_disconnected();
    });
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error){
        std::string host = obs_settings().HOST;
        const QString why = explain_socket_error(
            error, QString::fromStdString(host.empty() ? std::string("127.0.0.1") : host),
            (uint16_t)obs_settings().PORT, m_socket.errorString()
        );
        //  (Closed after a close frame of OBS: that one says why.)
        if (!(error == QAbstractSocket::RemoteHostClosedError && m_close_code != 0)){
            note(why, true);
            if (!m_identified && m_start_when_ready_until == 0){
                m_status.error = why;
            }
        }
        if (m_socket.state() != QAbstractSocket::ConnectedState){
            on_disconnected();
        }
    });
    reconnect();
}

Connection::~Connection(){
    m_socket.abort();
}

void Connection::note(const QString& text, bool problem){
    Twitch::obs_debug().add(text.toStdString(), problem);
}

void Connection::on_stuck(){
    if (m_identified || m_socket.state() == QAbstractSocket::UnconnectedState){
        return;
    }
    std::string host = obs_settings().HOST;
    const QString where = QString::fromStdString(host.empty() ? std::string("127.0.0.1") : host) + ":" +
        QString::number((uint16_t)obs_settings().PORT);
    QString why;
    if (m_socket.state() != QAbstractSocket::ConnectedState){
        why = tr_ui("%1 does not answer within %2 seconds. Is that computer on, and does its firewall let the port through?")
            .arg(where).arg(LOGIN_WAIT_MS / 1000);
    }else if (!m_upgraded){
        why = tr_ui("Something at %1 accepts the connection, but does not answer like OBS's WebSocket server. Is the port the one of OBS (Tools > WebSocket Server Settings)?").arg(where);
    }else if (!m_hello){
        why = tr_ui("OBS's WebSocket server does not say hello. Restart OBS, or turn its WebSocket server off and on.");
    }else{
        why = tr_ui("OBS does not finish the login. Restart OBS, or turn its WebSocket server off and on.");
    }
    note(why, true);
    if (m_start_when_ready_until == 0){
        m_status.error = why;
    }
    drop(State::NO_OBS);
}

bool Connection::connected() const{
    return m_identified && m_socket.state() == QAbstractSocket::ConnectedState;
}

void Connection::reconnect(){
    m_retry.stop();
    m_poll.stop();
    m_socket.abort();
    m_waiting.clear();
    m_identified = false;
    m_upgraded = false;
    m_status.error.clear();
    if (obs_settings().PHONE_IN_OBS){
        QString error;
        if (!ensure_phone_feed(error)){
            note("The picture of the phone cannot be served: " + error, true);
        }
    }
    if (!obs_settings().CONNECT){
        m_start_when_ready_until = 0;
        set_state(State::OFF);
        note("\"Connect to OBS\" is off: not connected.");
        return;
    }
    std::string host = obs_settings().HOST;
    note(QString("Connecting to OBS at %1:%2.")
        .arg(QString::fromStdString(host.empty() ? std::string("127.0.0.1") : host))
        .arg((uint16_t)obs_settings().PORT));
    connect_now();
}

void Connection::connect_now(){
    if (!obs_settings().CONNECT){
        set_state(State::OFF);
        return;
    }
    if (m_socket.state() != QAbstractSocket::UnconnectedState){
        return;
    }
    m_buffer.clear();
    m_fragments.clear();
    m_upgraded = false;
    m_identified = false;
    m_hello = false;
    m_close_code = 0;
    m_stuck.start(LOGIN_WAIT_MS);
    if (m_status.state != State::OPENING_OBS){
        const bool quiet = m_status.state == State::NO_OBS;
        set_state(State::CONNECTING);
        m_status.quiet_retry = quiet;
    }
    std::string host = obs_settings().HOST;
    if (host.empty()){
        host = "127.0.0.1";
    }
    m_socket.connectToHost(QString::fromStdString(host), (uint16_t)obs_settings().PORT);
}

void Connection::on_connected(){
    QByteArray random(16, '\0');
    for (int c = 0; c < random.size(); c++){
        random[c] = (char)QRandomGenerator::global()->bounded(256);
    }
    m_key = random.toBase64();
    std::string host = obs_settings().HOST;
    const QByteArray handshake =
        "GET / HTTP/1.1\r\n"
        "Host: " + QByteArray::fromStdString(host.empty() ? std::string("127.0.0.1") : host) + ":" +
        QByteArray::number((uint16_t)obs_settings().PORT) + "\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: " + m_key + "\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Protocol: obswebsocket.json\r\n"
        "\r\n";
    m_socket.write(handshake);
}

void Connection::on_ready_read(){
    m_buffer += m_socket.readAll();
    if (!m_upgraded){
        const qsizetype end = m_buffer.indexOf("\r\n\r\n");
        if (end < 0){
            if (m_buffer.size() > 64 * 1024){
                drop(State::NO_OBS);
            }
            return;
        }
        const QByteArray head = m_buffer.left(end);
        m_buffer.remove(0, end + 4);
        const QByteArray accept = websocket_accept(m_key);
        if (!head.startsWith("HTTP/1.1 101") || !head.contains(accept)){
            m_status.error = tr_ui("Something answers at that port, but it is not OBS's WebSocket server (it said \"%1\"). Is the port the one of OBS (Tools > WebSocket Server Settings)?")
                .arg(QString::fromLatin1(head.left(head.indexOf('\r') < 0 ? 80 : head.indexOf('\r')).left(80)));
            note(m_status.error, true);
            drop(State::NO_OBS);
            return;
        }
        m_upgraded = true;
    }
    while (true){
        bool fin = false;
        int opcode = 0;
        QByteArray payload;
        int used = 0;
        if (!read_frame(m_buffer, fin, opcode, payload, used)){
            return;
        }
        m_buffer.remove(0, used);
        if (opcode == 0){
            m_fragments += payload;
            if (fin){
                on_frame(m_fragment_opcode, m_fragments);
                m_fragments.clear();
            }
        }else if (opcode < 8 && !fin){
            m_fragment_opcode = opcode;
            m_fragments = payload;
        }else{
            on_frame(opcode, payload);
        }
        if (m_socket.state() != QAbstractSocket::ConnectedState){
            return;
        }
    }
}

void Connection::on_frame(int opcode, const QByteArray& payload){
    switch (opcode){
    case 1:{
        const QJsonDocument document = QJsonDocument::fromJson(payload);
        if (document.isObject()){
            on_message(document.object());
        }
        return;
    }
    case 8:
        if (payload.size() >= 2){
            m_close_code = ((uint8_t)payload[0] << 8) | (uint8_t)payload[1];
        }
        send_frame(8, payload.left(2));
        m_socket.disconnectFromHost();
        return;
    case 9:
        send_frame(10, payload);
        return;
    default:
        return;
    }
}

void Connection::on_message(const QJsonObject& message){
    const int op = message.value("op").toInt(-1);
    const QJsonObject d = message.value("d").toObject();
    switch (op){
    case OP_HELLO:{
        m_hello = true;
        QJsonObject identify;
        identify["rpcVersion"] = 1;
        identify["eventSubscriptions"] = SUBSCRIBE_OUTPUTS;
        if (d.contains("authentication")){
            bool taken = false;
            const QString password = password_for_obs(taken);
            if (taken){
                note(tr_ui("The password was taken from the settings of OBS on this computer, and saved."), false);
            }
            if (password.isEmpty()){
                note(tr_ui("OBS asks for a password, and none is saved. In OBS: Tools > WebSocket Server Settings > Show Connect Info, copy the password and save it in the tab Settings (or turn \"Enable Authentication\" off there)."), true);
                drop(State::NO_PASSWORD);
                return;
            }
            const QJsonObject challenge = d.value("authentication").toObject();
            identify["authentication"] = obs_authentication(
                password, challenge.value("salt").toString(), challenge.value("challenge").toString()
            );
        }
        m_status.obs_version.clear();
        send_json(OP_IDENTIFY, identify);
        return;
    }
    case OP_IDENTIFIED:{
        m_identified = true;
        m_stuck.stop();
        m_status.error.clear();
        global_logger_tagged().log("OBS: connected.", COLOR_BLUE);
        note("Logged in to OBS.");
        set_state(State::READY);
        const QString version = request("GetVersion");
        m_waiting[version] = [this](bool ok, const QString&, const QJsonObject& data){
            if (ok){
                m_status.obs_version = data.value("obsVersion").toString();
                note("OBS " + m_status.obs_version + ", obs-websocket " + data.value("obsWebSocketVersion").toString() + ".");
            }
        };
        poll();
        m_poll.start();
        //  Start stream was pressed while OBS was closed.
        if (m_start_when_ready_until != 0){
            const bool in_time = now_ms() < m_start_when_ready_until;
            m_start_when_ready_until = 0;
            const bool start = m_start_after_open;
            m_start_after_open = false;
            if (in_time && start){
                start_stream();
            }
        }
        return;
    }
    case OP_EVENT:{
        if (d.value("eventType").toString() == "StreamStateChanged"){
            const QString state = d.value("eventData").toObject().value("outputState").toString();
            note("The stream: " + QString(state).remove("OBS_WEBSOCKET_OUTPUT_").toLower() + ".");
            if (state == "OBS_WEBSOCKET_OUTPUT_STARTING"){
                set_state(State::STARTING);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_STARTED" || state == "OBS_WEBSOCKET_OUTPUT_RECONNECTED"){
                set_state(State::LIVE);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_RECONNECTING"){
                set_state(State::RECONNECTING);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_STOPPING"){
                set_state(State::STOPPING);
            }else if (state == "OBS_WEBSOCKET_OUTPUT_STOPPED"){
                set_state(State::READY);
                m_status.live_ms = 0;
                m_status.kbps = 0;
                m_last_bytes = -1;
            }
        }
        return;
    }
    case OP_RESPONSE:{
        const QJsonObject status = d.value("requestStatus").toObject();
        on_response(
            d.value("requestType").toString(), d.value("requestId").toString(),
            status.value("result").toBool(), status.value("comment").toString(),
            d.value("responseData").toObject()
        );
        //  (A code of its own for the callers that want it.)
        return;
    }
    default:
        return;
    }
}

void Connection::on_response(const QString& type, const QString& id, bool ok, const QString& comment, const QJsonObject& data){
    auto iter = m_waiting.find(id);
    if (iter != m_waiting.end()){
        auto callback = std::move(iter->second);
        m_waiting.erase(iter);
        if (callback){
            callback(ok, comment, data);
        }
        return;
    }
    if (type == "GetStreamStatus" && ok){
        const bool active = data.value("outputActive").toBool();
        const bool reconnecting = data.value("outputReconnecting").toBool();
        m_status.live_ms = active ? (int64_t)data.value("outputDuration").toDouble() : 0;
        m_status.skipped_frames = (int64_t)data.value("outputSkippedFrames").toDouble();
        m_status.total_frames = (int64_t)data.value("outputTotalFrames").toDouble();
        const int64_t bytes = (int64_t)data.value("outputBytes").toDouble();
        const int64_t now = now_ms();
        if (active && m_last_bytes >= 0 && bytes >= m_last_bytes && now > m_last_bytes_ms){
            const double kbps = (double)(bytes - m_last_bytes) * 8.0 / (double)(now - m_last_bytes_ms);
            m_status.kbps = m_status.kbps <= 0 ? kbps : m_status.kbps * 0.7 + kbps * 0.3;
        }
        m_last_bytes = active ? bytes : -1;
        m_last_bytes_ms = now;
        if (!active){
            m_status.kbps = 0;
        }
        //  The events say when it starts and stops; this keeps it right when
        //  one was missed (and at the first look).
        if (active){
            if (reconnecting){
                set_state(State::RECONNECTING);
            }else if (m_status.state != State::STOPPING){
                set_state(State::LIVE);
            }
        }else if (m_status.state == State::LIVE || m_status.state == State::RECONNECTING){
            set_state(State::READY);
        }
        return;
    }
    if (type == "GetRecordStatus" && ok){
        m_status.recording = data.value("outputActive").toBool();
        return;
    }
    if (type == "GetCurrentProgramScene" && ok){
        m_status.scene = data.value("currentProgramSceneName").toString();
        return;
    }
    if ((type == "StartStream" || type == "StopStream") && !ok){
        m_status.error = QString(type == "StartStream" ? "OBS did not start the stream" : "OBS did not stop the stream");
        m_status.error += comment.isEmpty() ? QString(".") : ": " + comment;
        global_logger_tagged().log("OBS: " + m_status.error.toStdString(), COLOR_RED);
        note(m_status.error, true);
        set_state(State::READY);
        poll();
    }
}

void Connection::on_disconnected(){
    if (m_socket.state() == QAbstractSocket::ConnectedState){
        return;
    }
    const bool was_connected = m_identified;
    m_identified = false;
    m_upgraded = false;
    m_stuck.stop();
    m_poll.stop();
    if (m_close_code != 0){
        const QString why = explain_close_code(m_close_code);
        note(why, m_close_code != 1000);
        if (m_start_when_ready_until == 0 && !was_connected){
            m_status.error = why;
        }
    }
    //  What waited for an answer hears that none comes.
    {
        std::map<QString, std::function<void(bool ok, const QString& comment, const QJsonObject& data)>> waiting;
        waiting.swap(m_waiting);
        for (auto& item : waiting){
            if (item.second){
                item.second(false, "The connection to OBS is gone.", QJsonObject());
            }
        }
    }
    State next = State::NO_OBS;
    if (m_close_code == CLOSE_AUTHENTICATION_FAILED){
        next = State::WRONG_PASSWORD;
    }else if (m_status.state == State::NO_PASSWORD || m_status.state == State::WRONG_PASSWORD){
        next = m_status.state;
    }else if (m_start_when_ready_until != 0 && now_ms() < m_start_when_ready_until){
        next = State::OPENING_OBS;
    }else if (m_start_when_ready_until != 0){
        m_start_when_ready_until = 0;
        m_status.error =
            "OBS did not answer in time. Is its WebSocket server on? (In OBS: Tools > WebSocket Server Settings.)";
        note(m_status.error, true);
    }
    if (was_connected){
        global_logger_tagged().log("OBS: the connection is gone.", COLOR_ORANGE);
        note("The connection to OBS is gone.", true);
    }
    m_status.live_ms = 0;
    m_status.kbps = 0;
    m_last_bytes = -1;
    m_status.game_shown = -1;
    m_game_item = -1;
    m_game_asked = false;
    m_feed_up = -1;
    set_state(obs_settings().CONNECT ? next : State::OFF);
    //  A password that is wrong is not tried again and again: the panel
    //  connects again when a new one is saved.
    if (!obs_settings().CONNECT || next == State::NO_PASSWORD || next == State::WRONG_PASSWORD){
        return;
    }
    m_retry.start(next == State::OPENING_OBS ? 1000 : 4000);
}

void Connection::drop(State state){
    set_state(state);
    m_socket.abort();
    on_disconnected();
}

void Connection::send_frame(int opcode, const QByteArray& payload){
    if (m_socket.state() != QAbstractSocket::ConnectedState){
        return;
    }
    QByteArray mask(4, '\0');
    for (int c = 0; c < 4; c++){
        mask[c] = (char)QRandomGenerator::global()->bounded(256);
    }
    m_socket.write(client_frame(opcode, payload, mask));
}

void Connection::send_json(int op, const QJsonObject& data){
    QJsonObject message;
    message["op"] = op;
    message["d"] = data;
    send_frame(1, QJsonDocument(message).toJson(QJsonDocument::Compact));
}

QString Connection::request(const QString& type, const QJsonObject& data){
    const QString id = QString("aiplaysall-%1").arg(m_next_id++);
    QJsonObject d;
    d["requestType"] = type;
    d["requestId"] = id;
    if (!data.isEmpty()){
        d["requestData"] = data;
    }
    send_json(OP_REQUEST, d);
    return id;
}

void Connection::ask(const QString& type, const QJsonObject& data, std::function<void(bool ok, const QString& comment, const QJsonObject& data)> then){
    m_waiting[request(type, data)] = std::move(then);
}

void Connection::poll(){
    if (!connected()){
        return;
    }
    request("GetStreamStatus");
    request("GetRecordStatus");
    request("GetCurrentProgramScene");
    poll_game();
    probe_card_feed();
    //  Served by another AIPlaysAll window: when that one closes, this one
    //  takes the port (asked again every 10 s, so this costs nothing).
    if (obs_settings().PHONE_IN_OBS && PhoneFeed::server().shared()){
        QString error;
        ensure_phone_feed(error);
    }

    //  The picture of the phone, while live: gone, or back.
    const bool live = m_status.state == State::LIVE || m_status.state == State::RECONNECTING;
    const bool lost = live && PhoneFeed::server().picture_lost();
    if (lost != m_status.phone_lost){
        m_status.phone_lost = lost;
        if (lost){
            const QString why = PhoneFeed::server().status_text();
            note("The picture of the phone is gone while live: " + why, true);
            global_logger_tagged().log("OBS: the picture of the phone is gone while live: " + why.toStdString(), COLOR_ORANGE);
        }else if (live){
            note("The picture of the phone is back.");
            global_logger_tagged().log("OBS: the picture of the phone is back.", COLOR_BLUE);
        }
    }
}

void Connection::poll_game(){
    const QString scene = m_status.scene;
    if (!connected() || m_game_asked || scene.isEmpty()){
        return;
    }
    m_game_asked = true;
    const int64_t asked_ms = now_ms();
    QJsonObject find;
    find["sceneName"] = scene;
    find["sourceName"] = GAME_SOURCE;
    ask("GetSceneItemId", find, [this, scene, asked_ms](bool found, const QString&, const QJsonObject& data){
        const int id = data.value("sceneItemId").toInt(-1);
        if (!found || id < 0){
            m_game_asked = false;
            if (asked_ms >= m_game_switched_ms){
                m_status.game_shown = -1;
                m_game_item = -1;
            }
            return;
        }
        QJsonObject item;
        item["sceneName"] = scene;
        item["sceneItemId"] = id;
        ask("GetSceneItemEnabled", item, [this, scene, id, asked_ms](bool ok, const QString&, const QJsonObject& state){
            m_game_asked = false;
            //  (An answer from before a click on the logo is old.)
            if (!ok || asked_ms < m_game_switched_ms){
                return;
            }
            m_game_scene = scene;
            m_game_item = id;
            m_status.game_shown = state.value("sceneItemEnabled").toBool() ? 1 : 0;
        });
    });
}

void Connection::probe_card_feed(){
    //  Only while the game is shown: hidden, OBS's page is closed anyway.
    if (!connected() || m_status.game_shown != 1){
        m_feed_up = -1;
        return;
    }
    const int64_t now = now_ms();
    if (now - m_probe_ms < 2000 || m_probe.state() != QAbstractSocket::UnconnectedState){
        return;
    }
    m_probe_ms = now;
    m_probe.connectToHost(QHostAddress(QHostAddress::LocalHost), CardFeed::CARD_PORT);
}

void Connection::refresh_game(){
    if (!connected()){
        return;
    }
    QJsonObject press;
    press["inputName"] = GAME_SOURCE;
    press["propertyName"] = "refreshnocache";
    request("PressInputPropertiesButton", press);
    note(QString("The picture of the card answers: \"%1\" loads its page again.").arg(GAME_SOURCE));
    global_logger_tagged().log("OBS: the picture of the card answers; \"" + std::string(GAME_SOURCE) + "\" loads its page again.", COLOR_BLUE);
}

bool Connection::switch_game(){
    if (!connected() || m_status.game_shown < 0 || m_game_item < 0){
        note(QString("The OBS logo: no \"%1\" in the scene that is shown (Prepare everything puts it there), or not connected; the panel opens.").arg(GAME_SOURCE));
        return false;
    }
    const bool show = m_status.game_shown == 0;
    QJsonObject enable;
    enable["sceneName"] = m_game_scene;
    enable["sceneItemId"] = m_game_item;
    enable["sceneItemEnabled"] = show;
    request("SetSceneItemEnabled", enable);
    m_status.game_shown = show ? 1 : 0;
    m_game_switched_ms = now_ms();
    //  Shown: the next look at the page of the card loads it again when it
    //  answers (a page that found nobody stays black).
    m_feed_up = -1;
    m_probe_ms = 0;
    const std::string line = std::string("OBS: the game (\"") + GAME_SOURCE + "\") is " +
        (show ? "shown" : "hidden") + " in \"" + m_game_scene.toStdString() + "\" (the OBS logo).";
    global_logger_tagged().log(line, COLOR_BLUE);
    note(QString::fromStdString(line.substr(5)));
    return true;
}

void Connection::set_state(State state){
    m_status.state = state;
    m_status.quiet_retry = false;
}

bool Connection::open_obs(){
    const QString path = find_obs();
    if (path.isEmpty()){
        m_status.error = tr_ui("OBS is not found, also not at the place that the panel OBS says (%1). Install OBS, or set where obs64.exe is in the tab Settings.")
            .arg(QString::fromStdString(obs_settings().OBS_PATH));
        note(m_status.error, true);
        return false;
    }
    //  In the system tray only once OBS was set up (a password is saved, or
    //  it answered before): the first time its window is needed.
    QStringList arguments;
    const bool background = obs_settings().IN_BACKGROUND &&
        (!obs_password().isEmpty() || !m_status.obs_version.isEmpty());
    if (background){
        arguments << "--minimize-to-tray";
    }
    //  OBS finds its files only when it starts in its own folder.
    if (!QProcess::startDetached(path, arguments, QFileInfo(path).absolutePath())){
        m_status.error = tr_ui("OBS could not be opened.");
        note(m_status.error, true);
        return false;
    }
    const QString how = background ? " (in the system tray)" : "";
    global_logger_tagged().log("OBS: opened " + path.toStdString() + how.toStdString() + ".", COLOR_BLUE);
    note("Opened " + path + how + ".");
    return true;
}

int Connection::logo_state(){
    if (!obs_is_local()){
        return connected() ? 1 : -1;
    }
    if (connected() || m_status.state == State::OPENING_OBS || obs_running()){
        return 1;
    }
    return 0;
}

bool Connection::open_from_logo(){
    m_status.error.clear();
    if (!obs_is_local()){
        m_status.error = tr_ui("OBS is on another computer (%1): AIPlaysAll cannot open or close it there.")
            .arg(QString::fromStdString(obs_settings().HOST));
        return false;
    }
    if (!obs_settings().CONNECT){
        obs_settings().CONNECT = true;
        save_obs_settings();
    }
    if (!open_obs()){
        return false;
    }
    m_start_when_ready_until = now_ms() + OPEN_WAIT_MS;
    m_start_after_open = false;
    set_state(State::OPENING_OBS);
    m_retry.start(3000);
    return true;
}

bool Connection::close_obs(){
    m_start_when_ready_until = 0;
    m_start_after_open = false;
#ifdef _WIN32
    //  The processes of OBS.
    std::vector<DWORD> pids;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE){
        PROCESSENTRY32W entry;
        entry.dwSize = sizeof(entry);
        for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)){
            if (_wcsicmp(entry.szExeFile, L"obs64.exe") == 0){
                pids.push_back(entry.th32ProcessID);
            }
        }
        CloseHandle(snapshot);
    }
    //  Its main window ("OBS 31.0.0 - Profile: ..."), also when it is hidden
    //  in the system tray: WM_CLOSE is its own close button, so OBS saves
    //  its settings and does not think it crashed (no question about the
    //  safe mode at its next start). Never killed.
    struct Search{
        std::vector<DWORD>* pids;
        std::vector<HWND> windows;
    } search{&pids, {}};
    EnumWindows([](HWND hwnd, LPARAM param) -> BOOL{
        Search& s = *reinterpret_cast<Search*>(param);
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (std::find(s.pids->begin(), s.pids->end(), pid) == s.pids->end()){
            return TRUE;
        }
        if (GetWindow(hwnd, GW_OWNER) != nullptr){
            return TRUE;
        }
        wchar_t title[256] = {};
        GetWindowTextW(hwnd, title, 255);
        if (wcsncmp(title, L"OBS ", 4) == 0){
            s.windows.push_back(hwnd);
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&search));
    if (search.windows.empty()){
        m_status.error = pids.empty()
            ? tr_ui("OBS does not run.")
            : tr_ui("The window of OBS was not found: close OBS yourself.");
        note(m_status.error, !pids.empty());
        return false;
    }
    for (HWND hwnd : search.windows){
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    global_logger_tagged().log("OBS: asked to close (the OBS logo).", COLOR_BLUE);
    note("Asked OBS to close (the OBS logo).");
    return true;
#else
    m_status.error = tr_ui("AIPlaysAll can close OBS only on Windows.");
    return false;
#endif
}

namespace{

//  The Browser sources of AIPlaysAll that show text (the overlay, the chat):
//  15 pictures a second is plenty, and closed while hidden. Each Browser
//  source is a small Chromium of its own in OBS.
void make_browser_light(QJsonObject& settings){
    settings["fps_custom"] = true;
    settings["fps"] = 15;
    settings["shutdown"] = true;
}

}

void Connection::make_lighter(std::function<void(bool ok, const QStringList& lines)> done){
    if (!connected()){
        done(false, {tr_ui("Not connected to OBS.")});
        return;
    }
    struct Job{
        std::function<void(bool ok, const QStringList& lines)> done;
        QStringList lines;
        bool ok = true;
        int waiting = 0;
        void end(){
            if (--waiting == 0 && done){
                for (const QString& line : lines){
                    Twitch::obs_debug().add(("Make OBS lighter: " + line).toStdString(), false);
                }
                done(ok, lines);
                done = nullptr;
            }
        }
    };
    std::shared_ptr<Job> job = std::make_shared<Job>();
    job->done = std::move(done);
    job->waiting = 3;

    //  1. The output: at most 720p and 30 fps. Encoding fewer and smaller
    //  pictures is what saves the most; Twitch shows 720p30 well.
    const bool busy = m_status.state == State::LIVE || m_status.state == State::STARTING ||
        m_status.state == State::RECONNECTING || m_status.state == State::STOPPING || m_status.recording;
    ask("GetVideoSettings", QJsonObject(), [this, job, busy](bool ok, const QString& comment, const QJsonObject& data){
        if (!ok){
            job->lines << tr_ui("OBS did not give its video settings: %1").arg(comment);
            job->ok = false;
            job->end();
            return;
        }
        const int base_w = data.value("baseWidth").toInt();
        const int base_h = data.value("baseHeight").toInt();
        const int out_w = data.value("outputWidth").toInt();
        const int out_h = data.value("outputHeight").toInt();
        const int num = data.value("fpsNumerator").toInt();
        const int den = (std::max)(1, data.value("fpsDenominator").toInt());
        const double fps = (double)num / den;
        const bool too_big = out_h > 720 && base_w > 0 && base_h > 0;
        const bool too_fast = fps > 30.5;
        if (!too_big && !too_fast){
            job->lines << tr_ui("The output of OBS is %1x%2 at %3 fps already: light enough.")
                .arg(out_w).arg(out_h).arg(QString::number(fps, 'g', 4));
            job->end();
            return;
        }
        if (busy){
            job->lines << tr_ui("The output of OBS is %1x%2 at %3 fps; OBS changes it only while it does not stream or record. Try again after the stream.")
                .arg(out_w).arg(out_h).arg(QString::number(fps, 'g', 4));
            job->end();
            return;
        }
        QJsonObject set;
        int new_w = out_w;
        int new_h = out_h;
        if (too_big){
            //  720 high, as wide as the canvas allows (even numbers).
            new_h = 720;
            new_w = (int)std::lround((double)base_w * 720 / base_h / 2) * 2;
            set["outputWidth"] = new_w;
            set["outputHeight"] = new_h;
        }
        int new_num = num;
        int new_den = den;
        if (too_fast){
            new_num = 30;
            new_den = 1;
            set["fpsNumerator"] = new_num;
            set["fpsDenominator"] = new_den;
        }
        ask("SetVideoSettings", set, [job, out_w, out_h, fps, new_w, new_h, new_num, new_den](bool set_ok, const QString& why, const QJsonObject&){
            if (set_ok){
                job->lines << tr_ui("The output of OBS: %1x%2 at %3 fps, was %4x%5 at %6 fps.")
                    .arg(new_w).arg(new_h).arg(QString::number((double)new_num / new_den, 'g', 4))
                    .arg(out_w).arg(out_h).arg(QString::number(fps, 'g', 4));
            }else{
                job->lines << tr_ui("OBS did not change its output: %1").arg(why);
                job->ok = false;
            }
            job->end();
        });
    });

    //  2. The Browser sources of AIPlaysAll with text.
    std::shared_ptr<int> light = std::make_shared<int>(0);
    std::shared_ptr<int> left = std::make_shared<int>(2);
    for (const char* name : {OVERLAY_SOURCE, CHAT_SOURCE}){
        QJsonObject settings;
        make_browser_light(settings);
        QJsonObject set;
        set["inputName"] = name;
        set["inputSettings"] = settings;
        set["overlay"] = true;
        ask("SetInputSettings", set, [job, light, left](bool ok, const QString&, const QJsonObject&){
            if (ok){
                ++*light;
            }
            if (--*left == 0){
                if (*light > 0){
                    job->lines << tr_ui("The overlay and the chat of AIPlaysAll in OBS: 15 fps, and closed while hidden.");
                }
                job->end();
            }
        });
    }

    //  3. The encoder: the processor (x264) or the graphics chip.
    QJsonObject mode;
    mode["parameterCategory"] = "Output";
    mode["parameterName"] = "Mode";
    ask("GetProfileParameter", mode, [this, job](bool ok, const QString&, const QJsonObject& data){
        const bool advanced = ok && data.value("parameterValue").toString().compare("Advanced", Qt::CaseInsensitive) == 0;
        QJsonObject encoder;
        encoder["parameterCategory"] = advanced ? "AdvOut" : "SimpleOutput";
        encoder["parameterName"] = advanced ? "Encoder" : "StreamEncoder";
        ask("GetProfileParameter", encoder, [job](bool ok2, const QString&, const QJsonObject& data2){
            QString value = data2.value("parameterValue").toString();
            if (value.isEmpty()){
                value = data2.value("defaultParameterValue").toString();
            }
            if (!ok2 || value.isEmpty()){
                job->lines << tr_ui("Which encoder OBS uses is not known. In OBS: Settings > Output > Video Encoder: a hardware encoder (QuickSync, NVENC or AMD) takes the work off the processor.");
            }else if (value.contains("x264", Qt::CaseInsensitive)){
                job->lines << tr_ui("OBS encodes with the processor (x264): that is the heaviest part. In OBS: Settings > Output > Video Encoder: pick Hardware (QuickSync on an Intel processor, NVENC on NVIDIA, AMD on Radeon).");
                job->ok = false;
            }else{
                job->lines << tr_ui("OBS encodes with the graphics chip (%1): light for the processor.").arg(value);
            }
            job->end();
        });
    });
}

bool Connection::start_stream(){
    m_status.error.clear();
    if (!obs_settings().CONNECT){
        m_status.error = "\"Connect to OBS\" is off, in the panel OBS.";
        return false;
    }
    if (connected()){
        if (m_status.state == State::LIVE || m_status.state == State::STARTING){
            return true;
        }
        global_logger_tagged().log("OBS: starting the stream.", COLOR_BLUE);
        set_state(State::STARTING);
        //  The phone, when it is not in the scene yet (it comes in a moment
        //  after the start; the stream does not wait for it).
        if (obs_settings().PHONE_IN_OBS){
            add_phone_source(true, [this](bool ok, bool added, const QString& text){
                if (!ok || added){
                    note(text, !ok);
                }
                if (added){
                    global_logger_tagged().log("OBS: the phone was put in the scene.", COLOR_BLUE);
                    note(PHONE_GO_WARNING(), true);
                }
            });
        }
        request("StartStream");
        return true;
    }
    if (m_status.state == State::NO_PASSWORD || m_status.state == State::WRONG_PASSWORD){
        return false;
    }
    //  OBS is closed: open it, and start once it answers.
    if (!obs_settings().OPEN_OBS){
        m_status.error = "OBS does not answer. Open OBS, and turn its WebSocket server on.";
        return false;
    }
    std::string host = obs_settings().HOST;
    if (!host.empty() && host != "127.0.0.1" && host != "localhost"){
        m_status.error = "OBS does not answer on " + QString::fromStdString(host) + ".";
        return false;
    }
    if (!open_obs()){
        return false;
    }
    m_start_when_ready_until = now_ms() + OPEN_WAIT_MS;
    m_start_after_open = true;
    set_state(State::OPENING_OBS);
    m_retry.start(3000);
    return true;
}

bool Connection::stop_stream(){
    m_status.error.clear();
    m_start_when_ready_until = 0;
    if (!connected()){
        return false;
    }
    global_logger_tagged().log("OBS: stopping the stream.", COLOR_BLUE);
    set_state(State::STOPPING);
    request("StopStream");
    return true;
}

void Connection::add_browser_source(const QString& url, int width, int height, std::function<void(bool ok, const QString& text)> done){
    if (!connected()){
        done(false, "Not connected to OBS.");
        return;
    }
    QJsonObject settings;
    settings["url"] = url;
    settings["width"] = width;
    settings["height"] = height;
    make_browser_light(settings);
    const QString scene_id = request("GetCurrentProgramScene");
    m_waiting[scene_id] = [this, settings, done](bool ok, const QString& comment, const QJsonObject& data){
        if (!ok){
            done(false, "OBS did not say which scene is shown: " + comment);
            return;
        }
        const QString scene = data.value("currentProgramSceneName").toString();
        QJsonObject create;
        create["sceneName"] = scene;
        create["inputName"] = OVERLAY_SOURCE;
        create["inputKind"] = "browser_source";
        create["inputSettings"] = settings;
        create["sceneItemEnabled"] = true;
        const QString create_id = request("CreateInput", create);
        m_waiting[create_id] = [this, settings, scene, done](bool created, const QString& why, const QJsonObject&){
            if (created){
                done(true, "Added to the scene \"" + scene + "\" of OBS, as \"" + OVERLAY_SOURCE + "\".");
                return;
            }
            //  There already: its address is set again.
            QJsonObject update;
            update["inputName"] = OVERLAY_SOURCE;
            update["inputSettings"] = settings;
            const QString update_id = request("SetInputSettings", update);
            m_waiting[update_id] = [why, done](bool updated, const QString& reason, const QJsonObject&){
                if (updated){
                    done(true, QString("OBS has \"") + OVERLAY_SOURCE + "\" already: its address is set again.");
                }else{
                    done(false, "OBS did not add it: " + (why.isEmpty() ? reason : why));
                }
            };
        };
    };
}

void Connection::fit_to_canvas(const QString& scene, int id, const QSize& canvas){
    if (id < 0){
        return;
    }
    QJsonObject t;
    t["positionX"] = 0;
    t["positionY"] = 0;
    t["rotation"] = 0;
    t["alignment"] = 5;         //  top left
    t["boundsType"] = "OBS_BOUNDS_SCALE_INNER";
    t["boundsAlignment"] = 0;   //  in the middle of the box
    t["boundsWidth"] = canvas.width();
    t["boundsHeight"] = canvas.height();
    t["cropLeft"] = 0;
    t["cropRight"] = 0;
    t["cropTop"] = 0;
    t["cropBottom"] = 0;
    QJsonObject set;
    set["sceneName"] = scene;
    set["sceneItemId"] = id;
    set["sceneItemTransform"] = t;
    request("SetSceneItemTransform", set);
}

void Connection::hide_own_window_captures(const QString& scene, std::function<void(const QStringList& hidden)> done){
    QJsonObject list;
    list["sceneName"] = scene;
    ask("GetSceneItemList", list, [this, scene, done](bool ok, const QString&, const QJsonObject& data){
        auto hidden = std::make_shared<QStringList>();
        auto left = std::make_shared<int>(1);
        const auto one_done = [left, hidden, done](){
            if (--*left == 0){
                done(*hidden);
            }
        };
        if (ok){
            for (const QJsonValue& value : data.value("sceneItems").toArray()){
                const QJsonObject item = value.toObject();
                const QString kind = item.value("inputKind").toString();
                if (!item.value("sceneItemEnabled").toBool(true) || (kind != "window_capture" && kind != "game_capture")){
                    continue;
                }
                const QString name = item.value("sourceName").toString();
                const int id = item.value("sceneItemId").toInt(-1);
                ++*left;
                QJsonObject which;
                which["inputName"] = name;
                ask("GetInputSettings", which, [this, scene, name, id, kind, hidden, one_done](bool got, const QString&, const QJsonObject& input){
                    if (got && id >= 0 && is_own_window_capture(kind, input.value("inputSettings").toObject())){
                        QJsonObject off;
                        off["sceneName"] = scene;
                        off["sceneItemId"] = id;
                        off["sceneItemEnabled"] = false;
                        request("SetSceneItemEnabled", off);
                        *hidden << name;
                    }
                    one_done();
                });
            }
        }
        one_done();
    });
}

void Connection::add_phone_source(bool automatic, std::function<void(bool ok, bool added, const QString& text)> done){
    if (!connected()){
        done(false, false, tr_ui("Not connected to OBS."));
        return;
    }
    const bool phone = !QString::fromStdString(std::string(GlobalSettings::instance().MOBILE_HOST)).trimmed().isEmpty();
    if (automatic && !phone){
        done(true, false, tr_ui("No phone is set up: the phone is not put in OBS."));
        return;
    }
    QString error;
    if (!ensure_phone_feed(error)){
        done(false, false, tr_ui("The picture of the phone cannot be served: %1").arg(error));
        return;
    }
    const QString url = phone_url();
    if (url.isEmpty()){
        done(false, false, tr_ui("OBS is on another computer, and this computer has no address in its network (or no phone is set up)."));
        return;
    }
    const QString scene_id = request("GetCurrentProgramScene");
    m_waiting[scene_id] = [this, automatic, url, done](bool ok, const QString& comment, const QJsonObject& data){
        if (!ok){
            done(false, false, tr_ui("OBS did not say which scene is shown: %1").arg(comment));
            return;
        }
        const QString scene = data.value("currentProgramSceneName").toString();
        QJsonObject list;
        list["sceneName"] = scene;
        const QString list_id = request("GetSceneItemList", list);
        m_waiting[list_id] = [this, automatic, url, scene, done](bool listed, const QString& why, const QJsonObject& items){
            if (!listed){
                done(false, false, tr_ui("OBS did not say what the scene \"%1\" shows: %2").arg(scene, why));
                return;
            }
            int overlay_index = -1;
            bool has_phone = false;
            int phone_id = -1;
            bool capture_card = false;
            for (const QJsonValue& value : items.value("sceneItems").toArray()){
                const QJsonObject item = value.toObject();
                const QString name = item.value("sourceName").toString();
                const QString kind = item.value("inputKind").toString();
                if (name == PHONE_SOURCE){
                    has_phone = true;
                    phone_id = item.value("sceneItemId").toInt(-1);
                }
                if (name == OVERLAY_SOURCE){
                    overlay_index = item.value("sceneItemIndex").toInt(-1);
                }
                //  (The capture card through AIPlaysAll is a capture card too.)
                if (name == GAME_SOURCE){
                    capture_card = true;
                }
                if (kind == "dshow_input" || kind == "av_capture_input" || kind == "av_capture_input_v2" ||
                    kind == "v4l2_input" || kind == "macos-avcapture"
                ){
                    capture_card = true;
                }
            }
            QJsonObject settings;
            settings["url"] = url;
            //  The sound of the phone (the page plays it) goes through OBS, as a source of its own.
            settings["reroute_audio"] = true;
            if (has_phone && automatic){
                //  Start stream: where the user put it stays; only its
                //  address is set again.
                QJsonObject update;
                update["inputName"] = PHONE_SOURCE;
                update["inputSettings"] = settings;
                request("SetInputSettings", update);
                done(true, false, tr_ui("The phone is in the scene \"%1\" already.").arg(scene));
                return;
            }
            if (has_phone){
                //  By hand: it fills the scene again, in the middle, and an
                //  old Window Capture of the program is hidden.
                ask("GetVideoSettings", QJsonObject(), [this, settings, scene, phone_id, done](bool got, const QString&, const QJsonObject& video) mutable{
                    const QSize canvas = canvas_of(got, video);
                    settings["width"] = canvas.width();
                    settings["height"] = canvas.height();
                    QJsonObject update;
                    update["inputName"] = PHONE_SOURCE;
                    update["inputSettings"] = settings;
                    request("SetInputSettings", update);
                    fit_to_canvas(scene, phone_id, canvas);
                    hide_own_window_captures(scene, [scene, done](const QStringList& hidden){
                        QString text = tr_ui("The phone is in the scene \"%1\" already: it fills the scene again.").arg(scene);
                        for (const QString& name : hidden){
                            text += "\n" + tr_ui("Hid \"%1\", a Window Capture of AIPlaysAll: the phone comes straight from AIPlaysAll now.").arg(name);
                        }
                        done(true, false, text);
                    });
                });
                return;
            }
            if (automatic && capture_card){
                done(true, false, tr_ui("The scene \"%1\" shows a capture card: the phone is not put in it.").arg(scene));
                return;
            }
            const QString video_id = request("GetVideoSettings");
            m_waiting[video_id] = [this, settings, scene, overlay_index, done](bool got, const QString&, const QJsonObject& video) mutable{
                const QSize canvas = canvas_of(got, video);
                settings["width"] = canvas.width();
                settings["height"] = canvas.height();
                //  Not shown: the page closes, and so does the stream of the Pi.
                settings["shutdown"] = true;
                settings["restart_when_active"] = true;
                //  Under the overlay (OBS puts a new source on top).
                const auto placed = [this, scene, overlay_index, canvas, done](const QJsonObject& answer){
                    const int id = answer.value("sceneItemId").toInt(-1);
                    if (overlay_index >= 0 && id >= 0){
                        QJsonObject order;
                        order["sceneName"] = scene;
                        order["sceneItemId"] = id;
                        order["sceneItemIndex"] = overlay_index;
                        request("SetSceneItemIndex", order);
                    }
                    //  The whole scene, in the middle (the page keeps the
                    //  phone in the middle, upright or on its side).
                    fit_to_canvas(scene, id, canvas);
                    hide_own_window_captures(scene, [scene, done](const QStringList& hidden){
                        QString text = tr_ui("Added the phone to the scene \"%1\" of OBS.").arg(scene);
                        for (const QString& name : hidden){
                            text += "\n" + tr_ui("Hid \"%1\", a Window Capture of AIPlaysAll: the phone comes straight from AIPlaysAll now.").arg(name);
                        }
                        done(true, true, text);
                    });
                };
                QJsonObject create;
                create["sceneName"] = scene;
                create["inputName"] = PHONE_SOURCE;
                create["inputKind"] = "browser_source";
                create["inputSettings"] = settings;
                create["sceneItemEnabled"] = true;
                const QString create_id = request("CreateInput", create);
                m_waiting[create_id] = [this, settings, scene, placed, done](bool created, const QString& reason, const QJsonObject& answer){
                    if (created){
                        placed(answer);
                        return;
                    }
                    //  OBS has it already, in another scene: that one is put in this scene too.
                    QJsonObject update;
                    update["inputName"] = PHONE_SOURCE;
                    update["inputSettings"] = settings;
                    request("SetInputSettings", update);
                    QJsonObject item;
                    item["sceneName"] = scene;
                    item["sourceName"] = PHONE_SOURCE;
                    const QString item_id = request("CreateSceneItem", item);
                    m_waiting[item_id] = [placed, reason, done](bool put, const QString& put_why, const QJsonObject& put_answer){
                        if (put){
                            placed(put_answer);
                        }else{
                            done(false, false, tr_ui("OBS did not add the phone: %1").arg(put_why.isEmpty() ? reason : put_why));
                        }
                    };
                };
            };
        };
    };
}

//  ---------------------------------------------------------------------
//  Prepare everything: the scene in one click
//  ---------------------------------------------------------------------

namespace{
QString overlay_url();
}

SceneLayout scene_layout(int width, int height, bool chat){
    width = std::max(width, 16);
    height = std::max(height, 16);
    SceneLayout layout;
    if (!chat){
        layout.game = QRect(0, 0, width, height);
        //  The overlay in the top right corner, over the game (it is
        //  transparent around its box).
        const double scale = std::min((double)width / 1920.0, (double)height / 1080.0);
        const int overlay_width = std::max(1, (int)std::lround(600 * scale));
        const int overlay_height = std::max(1, (int)std::lround(300 * scale));
        const int margin = (int)std::lround(24 * scale);
        layout.overlay = QRect(width - overlay_width - margin, margin, overlay_width, overlay_height);
        return layout;
    }
    //  The chat: about a fifth of the width, as a column on the right.
    const int chat_width = std::clamp(width * 22 / 100, std::min(320, width / 3), width / 3);
    layout.chat = QRect(width - chat_width, 0, chat_width, height);
    //  The game (16:9) at the top of the rest, the overlay in the strip under it.
    const int game_width = width - chat_width;
    const int game_height = std::min(height, game_width * 9 / 16);
    layout.game = QRect(0, 0, game_width, game_height);
    const double scale = std::min((double)game_width / 1920.0, (double)height / 1080.0);
    const int margin = std::max(1, (int)std::lround(16 * scale));
    const int strip = height - game_height - 2 * margin;
    if (strip >= (int)std::lround(120 * scale)){
        const int overlay_height = std::min(strip, (int)std::lround(300 * scale));
        const int overlay_width = std::min(game_width - 2 * margin, overlay_height * 2);
        layout.overlay = QRect(margin, game_height + margin, overlay_width, overlay_height);
    }else{
        const int overlay_width = std::max(1, (int)std::lround(600 * scale));
        const int overlay_height = std::max(1, (int)std::lround(300 * scale));
        layout.overlay = QRect(game_width - overlay_width - margin, margin, overlay_width, overlay_height);
    }
    return layout;
}

QString chat_url(const QString& channel){
    QString name = channel.trimmed().toLower();
    if (name.startsWith('#')){
        name = name.mid(1);
    }
    name = QString::fromLatin1(QUrl::toPercentEncoding(name));
    if (name.isEmpty()){
        return QString();
    }
    return "https://www.twitch.tv/popout/" + name + "/chat?popout=&darkpopout=";
}

struct PrepareJob{
    std::function<void(bool ok, const QStringList& lines)> done;
    QStringList lines;
    bool ok = true;
    bool finished = false;
    QString scene;
    SceneLayout layout;
    //  The source with the game in the scene (empty: none).
    QString game_source;
    //  The sources of AIPlaysAll that this click put in the scene.
    QStringList used;

    void line(const QString& text, bool problem = false){
        lines << text;
        if (problem){
            ok = false;
        }
        Twitch::obs_debug().add(("Prepare everything: " + text).toStdString(), problem);
    }
};

namespace{

//  A name of a device as OBS lists it ("Game Capture HD60 X"; its id is that
//  name, a ':' and the path of the device).
QString device_name(const QString& id_or_name){
    const int colon = (int)id_or_name.indexOf(':');
    return colon < 0 ? id_or_name : id_or_name.left(colon);
}
//  "wanted" (a piece of the name), or else a capture card that AIPlaysAll
//  knows by its name (no virtual camera, no webcam).
bool is_wanted_card(const QString& name, const QString& wanted){
    if (name.isEmpty()){
        return false;
    }
    if (!wanted.isEmpty()){
        return name.contains(wanted, Qt::CaseInsensitive);
    }
    const KnownCaptureCard* card = recognize_capture_card(name);
    return card != nullptr && card->link != CaptureLink::VIRTUAL && card->link != CaptureLink::CAMERA;
}
QString wanted_card(){
    return QString::fromStdString(std::string(obs_settings().CAPTURE_DEVICE)).trimmed();
}

}

void Connection::prepare_scene(std::function<void(bool ok, const QStringList& lines)> done){
    if (!connected()){
        done(false, QStringList() << tr_ui("Not connected to OBS."));
        return;
    }
    auto job = std::make_shared<PrepareJob>();
    job->done = std::move(done);
    job->scene = QString::fromStdString(std::string(obs_settings().SCENE_NAME)).trimmed();
    if (job->scene.isEmpty()){
        job->scene = "AIPlaysAll";
    }
    global_logger_tagged().log("OBS: preparing the scene \"" + job->scene.toStdString() + "\".", COLOR_BLUE);
    QTimer::singleShot(PREPARE_WAIT_MS, this, [this, job]{
        if (!job->finished){
            job->line(tr_ui("OBS did not finish in time. Click again; the tab Debug shows how far it got."), true);
            prepare_end(job);
        }
    });
    ask("GetVideoSettings", QJsonObject(), [this, job](bool got, const QString&, const QJsonObject& video){
        if (!prepare_alive(job)){
            return;
        }
        int width = got ? video.value("baseWidth").toInt(1920) : 1920;
        int height = got ? video.value("baseHeight").toInt(1080) : 1080;
        if (width <= 0 || height <= 0){
            width = 1920;
            height = 1080;
        }
        bool chat = obs_settings().SCENE_CHAT;
        if (chat && chat_url(QString::fromStdString(std::string(Twitch::global_twitch_settings().CHANNEL))).isEmpty()){
            job->line(tr_ui("No Twitch channel is set (panel Twitch): the chat is left out."));
            chat = false;
        }
        job->layout = scene_layout(width, height, chat);
        QJsonObject scene;
        scene["sceneName"] = job->scene;
        ask("CreateScene", scene, [this, job, width, height](bool made, const QString&, const QJsonObject&){
            if (!prepare_alive(job)){
                return;
            }
            if (made){
                job->line(tr_ui("Made the scene \"%1\" (%2 x %3).").arg(job->scene).arg(width).arg(height));
            }else{
                //  (It is there already: its sources are put back in their places.)
                job->line(tr_ui("The scene \"%1\" is there already (%2 x %3).").arg(job->scene).arg(width).arg(height));
            }
            prepare_game(job);
        });
    });
}

bool Connection::prepare_alive(const std::shared_ptr<PrepareJob>& job){
    if (job->finished){
        return false;
    }
    if (!connected()){
        job->line(tr_ui("The connection to OBS is gone."), true);
        prepare_end(job);
        return false;
    }
    return true;
}

void Connection::prepare_end(const std::shared_ptr<PrepareJob>& job){
    if (job->finished){
        return;
    }
    job->finished = true;
    global_logger_tagged().log(
        std::string("OBS: Prepare everything ") + (job->ok ? "is done." : "did not do everything."),
        job->ok ? COLOR_BLUE : COLOR_ORANGE
    );
    if (job->done){
        auto done = std::move(job->done);
        done(job->ok, job->lines);
    }
}

void Connection::prepare_game(const std::shared_ptr<PrepareJob>& job){
    switch ((ScenePicture)obs_settings().SCENE_PICTURE){
    case ScenePicture::NOTHING:
        job->line(tr_ui("No picture of the game, as the panel says: add it to the scene yourself."));
        prepare_overlay(job);
        return;
    case ScenePicture::PHONE:
        prepare_phone(job);
        return;
    case ScenePicture::AUTOMATIC:
    case ScenePicture::CAPTURE_CARD:
        break;
    }
    if (obs_settings().GAME_FROM_AIPLAYSALL){
        prepare_card_feed(job);
        return;
    }
    //  A capture card that OBS has already is used again: OBS opens a card
    //  only once, and a second source of the same card stays black.
    QJsonObject list;
    list["inputKind"] = "dshow_input";
    ask("GetInputList", list, [this, job](bool ok, const QString&, const QJsonObject& data){
        if (!prepare_alive(job)){
            return;
        }
        auto inputs = std::make_shared<QStringList>();
        if (ok){
            for (const QJsonValue& value : data.value("inputs").toArray()){
                const QString name = value.toObject().value("inputName").toString();
                //  Its own first.
                if (name == CAPTURE_SOURCE){
                    inputs->prepend(name);
                }else if (!name.isEmpty()){
                    inputs->append(name);
                }
            }
        }
        prepare_capture_look(job, inputs, 0);
    });
}

void Connection::prepare_capture_look(const std::shared_ptr<PrepareJob>& job, std::shared_ptr<QStringList> inputs, int index){
    if (index >= inputs->size()){
        prepare_capture_create(job);
        return;
    }
    const QString input = inputs->at(index);
    QJsonObject which;
    which["inputName"] = input;
    ask("GetInputSettings", which, [this, job, inputs, index, input](bool ok, const QString&, const QJsonObject& data){
        if (!prepare_alive(job)){
            return;
        }
        const QString device = ok ? data.value("inputSettings").toObject().value("video_device_id").toString() : QString();
        const QString name = device_name(device);
        if (is_wanted_card(name, wanted_card())){
            prepare_capture_use(job, input, name);
            return;
        }
        if (input == CAPTURE_SOURCE){
            //  Its own, without the card that is wanted: its device is set.
            prepare_capture_device(job, false);
            return;
        }
        prepare_capture_look(job, inputs, index + 1);
    });
}

void Connection::prepare_capture_create(const std::shared_ptr<PrepareJob>& job){
    QJsonObject create;
    create["sceneName"] = job->scene;
    create["inputName"] = CAPTURE_SOURCE;
    create["inputKind"] = "dshow_input";
    create["inputSettings"] = QJsonObject();
    create["sceneItemEnabled"] = true;
    ask("CreateInput", create, [this, job](bool ok, const QString& why, const QJsonObject&){
        if (!prepare_alive(job)){
            return;
        }
        if (ok){
            prepare_capture_device(job, true);
            return;
        }
        if ((ScenePicture)obs_settings().SCENE_PICTURE == ScenePicture::AUTOMATIC){
            prepare_phone(job);
            return;
        }
        job->line(tr_ui("OBS did not add a capture card: %1").arg(why), true);
        prepare_overlay(job);
    });
}

void Connection::prepare_capture_device(const std::shared_ptr<PrepareJob>& job, bool created){
    QJsonObject property;
    property["inputName"] = CAPTURE_SOURCE;
    property["propertyName"] = "video_device_id";
    ask("GetInputPropertiesListPropertyItems", property, [this, job, created](bool ok, const QString&, const QJsonObject& data){
        if (!prepare_alive(job)){
            return;
        }
        const bool automatic = (ScenePicture)obs_settings().SCENE_PICTURE == ScenePicture::AUTOMATIC;
        const QString wanted = wanted_card();
        QString chosen_id;
        QString chosen_name;
        QString fallback_id;
        QString fallback_name;
        QStringList seen;
        if (ok){
            for (const QJsonValue& value : data.value("propertyItems").toArray()){
                const QJsonObject item = value.toObject();
                const QString name = item.value("itemName").toString();
                const QString id = item.value("itemValue").toString();
                if (id.isEmpty() || !item.value("itemEnabled").toBool(true)){
                    continue;
                }
                seen << name;
                if (chosen_id.isEmpty() && is_wanted_card(name, wanted)){
                    chosen_id = id;
                    chosen_name = name;
                }
                //  Without a name in the panel, a device that AIPlaysAll does
                //  not know is taken when nothing else is there (not for
                //  Automatic: that may be a webcam).
                if (fallback_id.isEmpty() && wanted.isEmpty() && !name.contains("virtual", Qt::CaseInsensitive)){
                    const KnownCaptureCard* card = recognize_capture_card(name);
                    if (card == nullptr){
                        fallback_id = id;
                        fallback_name = name;
                    }
                }
            }
        }
        if (chosen_id.isEmpty() && !automatic){
            chosen_id = fallback_id;
            chosen_name = fallback_name;
        }
        if (chosen_id.isEmpty()){
            if (created){
                QJsonObject remove;
                remove["inputName"] = CAPTURE_SOURCE;
                request("RemoveInput", remove);
            }
            const QString list = seen.isEmpty() ? tr_ui("none") : seen.join(", ");
            if (automatic){
                job->line(tr_ui("OBS sees no capture card (its video devices: %1).").arg(list));
                prepare_phone(job);
                return;
            }
            job->line(wanted.isEmpty()
                ? tr_ui("OBS sees no capture card (its video devices: %1).").arg(list)
                : tr_ui("OBS sees no capture card with \"%1\" in its name (its video devices: %2).").arg(wanted, list),
                true
            );
            prepare_overlay(job);
            return;
        }
        QJsonObject settings;
        settings["video_device_id"] = chosen_id;
        if (created){
            //  1080p, the best of most cards for a stream (the card's own
            //  choice may be 4K at 30 frames a second).
            const KnownCaptureCard* card = recognize_capture_card(chosen_name);
            if (card != nullptr && (card->link == CaptureLink::USB3 || card->link == CaptureLink::INTERNAL)){
                settings["res_type"] = 1;
                settings["resolution"] = "1920x1080";
            }
        }
        QJsonObject update;
        update["inputName"] = CAPTURE_SOURCE;
        update["inputSettings"] = settings;
        ask("SetInputSettings", update, [this, job, chosen_name](bool, const QString&, const QJsonObject&){
            if (!prepare_alive(job)){
                return;
            }
            prepare_capture_use(job, CAPTURE_SOURCE, chosen_name);
        });
    });
}

void Connection::prepare_capture_use(const std::shared_ptr<PrepareJob>& job, const QString& input, const QString& device){
    place_source(job, input, job->layout.game, [this, job, input, device](bool ok, const QString& why){
        if (!prepare_alive(job)){
            return;
        }
        if (ok){
            job->game_source = input;
            job->line(input == CAPTURE_SOURCE
                ? tr_ui("The game: the capture card %1.").arg(device)
                : tr_ui("The game: the capture card %1, from the source \"%2\" that OBS has already.").arg(device, input)
            );
        }else{
            job->line(tr_ui("OBS did not put the capture card in the scene: %1").arg(why), true);
        }
        prepare_overlay(job);
    });
}

void Connection::prepare_card_feed(const std::shared_ptr<PrepareJob>& job){
    const bool automatic = (ScenePicture)obs_settings().SCENE_PICTURE == ScenePicture::AUTOMATIC;
    if (automatic && QMediaDevices::videoInputs().isEmpty()){
        //  This computer has no capture card: the phone, when there is one.
        prepare_phone(job);
        return;
    }
    //  OBS's own sources of the card let it go (they would keep it from
    //  AIPlaysAll): each is shown only while visible, and hidden in this scene.
    QJsonObject list;
    list["inputKind"] = "dshow_input";
    ask("GetInputList", list, [this, job](bool ok, const QString&, const QJsonObject& data){
        if (!prepare_alive(job)){
            return;
        }
        auto inputs = std::make_shared<QStringList>();
        if (ok){
            for (const QJsonValue& value : data.value("inputs").toArray()){
                const QString name = value.toObject().value("inputName").toString();
                if (!name.isEmpty()){
                    inputs->append(name);
                }
            }
        }
        prepare_card_feed_release(job, inputs, 0);
    });
}

void Connection::prepare_card_feed_release(const std::shared_ptr<PrepareJob>& job, std::shared_ptr<QStringList> inputs, int index){
    if (index >= inputs->size()){
        prepare_card_feed_source(job);
        return;
    }
    const QString input = inputs->at(index);
    QJsonObject which;
    which["inputName"] = input;
    ask("GetInputSettings", which, [this, job, inputs, index, input](bool ok, const QString&, const QJsonObject& data){
        if (!prepare_alive(job)){
            return;
        }
        const QString device = ok ? data.value("inputSettings").toObject().value("video_device_id").toString() : QString();
        const QString name = device_name(device);
        const bool card = input == CAPTURE_SOURCE || is_wanted_card(name, wanted_card()) ||
            (wanted_card().isEmpty() && recognize_capture_card(name) != nullptr);
        if (!card){
            prepare_card_feed_release(job, inputs, index + 1);
            return;
        }
        QJsonObject settings;
        settings["deactivate_when_not_showing"] = true;
        QJsonObject update;
        update["inputName"] = input;
        update["inputSettings"] = settings;
        request("SetInputSettings", update);
        QJsonObject find;
        find["sceneName"] = job->scene;
        find["sourceName"] = input;
        ask("GetSceneItemId", find, [this, job, inputs, index, input](bool found, const QString&, const QJsonObject& item){
            if (!prepare_alive(job)){
                return;
            }
            if (found){
                QJsonObject hide;
                hide["sceneName"] = job->scene;
                hide["sceneItemId"] = item.value("sceneItemId").toInt(-1);
                hide["sceneItemEnabled"] = false;
                request("SetSceneItemEnabled", hide);
            }
            job->line(tr_ui("\"%1\" of OBS lets the capture card go, so that AIPlaysAll keeps it: hidden here, and shown only while visible.").arg(input));
            prepare_card_feed_release(job, inputs, index + 1);
        });
    });
}

void Connection::prepare_card_feed_source(const std::shared_ptr<PrepareJob>& job){
    const std::string host = obs_settings().HOST;
    if (!host.empty() && host != "127.0.0.1" && host != "localhost" && host != "::1"){
        job->line(tr_ui("OBS is on another computer: the capture card through AIPlaysAll works only with OBS on this computer."), true);
        prepare_overlay(job);
        return;
    }
    QJsonObject settings;
    settings["url"] = CardFeed::page_url();
    settings["width"] = job->layout.game.width();
    settings["height"] = job->layout.game.height();
    //  Not shown: the page closes, and AIPlaysAll makes no pictures for it.
    settings["shutdown"] = true;
    settings["restart_when_active"] = true;
    browser_source(job, GAME_SOURCE, settings, job->layout.game, [this, job](bool ok, const QString& why){
        if (!prepare_alive(job)){
            return;
        }
        if (ok){
            job->game_source = GAME_SOURCE;
            job->line(tr_ui("The game: the capture card through AIPlaysAll (%1). Its sound: add the card's audio device in OBS (Audio Input Capture).").arg(CardFeed::page_url()));
        }else{
            job->line(tr_ui("OBS did not add the game: %1").arg(why), true);
        }
        prepare_overlay(job);
    });
}

void Connection::prepare_phone(const std::shared_ptr<PrepareJob>& job){
    const bool automatic = (ScenePicture)obs_settings().SCENE_PICTURE == ScenePicture::AUTOMATIC;
    const bool phone = !QString::fromStdString(std::string(GlobalSettings::instance().MOBILE_HOST)).trimmed().isEmpty();
    if (!phone){
        job->line(automatic
            ? tr_ui("No capture card and no phone: add the picture of the game to the scene yourself.")
            : tr_ui("No phone is set up: the phone is not put in OBS."),
            !automatic
        );
        prepare_overlay(job);
        return;
    }
    QString error;
    if (!ensure_phone_feed(error)){
        job->line(tr_ui("The picture of the phone cannot be served: %1").arg(error), true);
        prepare_overlay(job);
        return;
    }
    const QString url = phone_url();
    if (url.isEmpty()){
        job->line(tr_ui("OBS is on another computer, and this computer has no address in its network (or no phone is set up)."), true);
        prepare_overlay(job);
        return;
    }
    QJsonObject settings;
    settings["url"] = url;
    //  The sound of the phone (the page plays it) goes through OBS, as a source of its own.
    settings["reroute_audio"] = true;
    settings["width"] = job->layout.game.width();
    settings["height"] = job->layout.game.height();
    //  Not shown: the page closes, and so does the stream of the Pi.
    settings["shutdown"] = true;
    settings["restart_when_active"] = true;
    browser_source(job, PHONE_SOURCE, settings, job->layout.game, [this, job](bool ok, const QString& why){
        if (!prepare_alive(job)){
            return;
        }
        if (ok){
            job->game_source = PHONE_SOURCE;
            job->line(tr_ui("The game: the phone on the Raspberry Pi."));
            job->line(PHONE_GO_WARNING(), true);
        }else{
            job->line(tr_ui("OBS did not add the phone: %1").arg(why), true);
        }
        prepare_overlay(job);
    });
}

void Connection::prepare_overlay(const std::shared_ptr<PrepareJob>& job){
    QJsonObject settings;
    settings["url"] = overlay_url();
    settings["width"] = 600;
    settings["height"] = 300;
    make_browser_light(settings);
    browser_source(job, OVERLAY_SOURCE, settings, job->layout.overlay, [this, job](bool ok, const QString& why){
        if (!prepare_alive(job)){
            return;
        }
        if (ok){
            job->line(tr_ui("The overlay of the Twitch stream, on top."));
        }else{
            job->line(tr_ui("OBS did not add the overlay: %1").arg(why), true);
        }
        prepare_chat(job);
    });
}

void Connection::prepare_chat(const std::shared_ptr<PrepareJob>& job){
    if (job->layout.chat.isEmpty()){
        prepare_finish(job);
        return;
    }
    const QString channel = QString::fromStdString(std::string(Twitch::global_twitch_settings().CHANNEL)).trimmed();
    QJsonObject settings;
    settings["url"] = chat_url(channel);
    settings["width"] = job->layout.chat.width();
    settings["height"] = job->layout.chat.height();
    make_browser_light(settings);
    browser_source(job, CHAT_SOURCE, settings, job->layout.chat, [this, job, channel](bool ok, const QString& why){
        if (!prepare_alive(job)){
            return;
        }
        if (ok){
            job->line(tr_ui("The chat of %1, on the right.").arg(channel));
        }else{
            job->line(tr_ui("OBS did not add the chat: %1").arg(why), true);
        }
        prepare_finish(job);
    });
}

void Connection::prepare_finish(const std::shared_ptr<PrepareJob>& job){
    QJsonObject list;
    list["sceneName"] = job->scene;
    ask("GetSceneItemList", list, [this, job](bool ok, const QString&, const QJsonObject& data){
        if (!prepare_alive(job)){
            return;
        }
        if (ok){
            const QJsonArray items = data.value("sceneItems").toArray();
            const QStringList own{CAPTURE_SOURCE, GAME_SOURCE, PHONE_SOURCE, OVERLAY_SOURCE, CHAT_SOURCE};
            for (const QJsonValue& value : items){
                const QJsonObject item = value.toObject();
                const QString name = item.value("sourceName").toString();
                const int id = item.value("sceneItemId").toInt(-1);
                if (id < 0){
                    continue;
                }
                QJsonObject which;
                which["sceneName"] = job->scene;
                which["sceneItemId"] = id;
                //  One of AIPlaysAll's from an earlier click that is not
                //  wanted now (the chat turned off, the phone instead of
                //  the card): hidden, not removed.
                if (own.contains(name) && !job->used.contains(name)){
                    which["sceneItemEnabled"] = false;
                    request("SetSceneItemEnabled", which);
                    job->line(tr_ui("Hid \"%1\", which this click does not use.").arg(name));
                    continue;
                }
                //  The game at the bottom, the overlay on top.
                if (name == job->game_source){
                    which["sceneItemIndex"] = 0;
                    request("SetSceneItemIndex", which);
                }else if (name == OVERLAY_SOURCE){
                    which["sceneItemIndex"] = std::max(0, (int)items.size() - 1);
                    request("SetSceneItemIndex", which);
                }
            }
        }
        hide_own_window_captures(job->scene, [this, job](const QStringList& hidden){
            if (!prepare_alive(job)){
                return;
            }
            for (const QString& name : hidden){
                job->line(tr_ui("Hid \"%1\", a Window Capture of AIPlaysAll: the phone comes straight from AIPlaysAll now.").arg(name));
            }
            prepare_show(job);
        });
    });
}

void Connection::prepare_show(const std::shared_ptr<PrepareJob>& job){
    const State state = m_status.state;
    if (state == State::LIVE || state == State::RECONNECTING || state == State::STARTING){
        job->line(tr_ui("You are live, so OBS keeps showing the scene it shows: switch to \"%1\" in OBS when you want.").arg(job->scene));
        prepare_end(job);
        return;
    }
    QJsonObject show;
    show["sceneName"] = job->scene;
    ask("SetCurrentProgramScene", show, [this, job](bool shown, const QString& why, const QJsonObject&){
        if (job->finished){
            return;
        }
        if (shown){
            job->line(tr_ui("OBS shows the scene \"%1\" now.").arg(job->scene));
        }else{
            job->line(tr_ui("OBS did not show the scene: %1").arg(why), true);
        }
        prepare_end(job);
    });
}

void Connection::place_source(const std::shared_ptr<PrepareJob>& job, const QString& name, const QRect& rect, std::function<void(bool ok, const QString& why)> then){
    const auto transform = [this, job, name, rect, then](int id){
        QJsonObject t;
        t["positionX"] = rect.x();
        t["positionY"] = rect.y();
        t["rotation"] = 0;
        t["alignment"] = 5;     //  top left
        t["boundsType"] = "OBS_BOUNDS_SCALE_INNER";
        t["boundsAlignment"] = 0;   //  in the middle of the box
        t["boundsWidth"] = std::max(1, rect.width());
        t["boundsHeight"] = std::max(1, rect.height());
        QJsonObject set;
        set["sceneName"] = job->scene;
        set["sceneItemId"] = id;
        set["sceneItemTransform"] = t;
        QJsonObject enable;
        enable["sceneName"] = job->scene;
        enable["sceneItemId"] = id;
        enable["sceneItemEnabled"] = true;
        request("SetSceneItemEnabled", enable);
        ask("SetSceneItemTransform", set, [job, name, then](bool ok, const QString& why, const QJsonObject&){
            if (ok && !job->used.contains(name)){
                job->used << name;
            }
            then(ok, why);
        });
    };
    QJsonObject find;
    find["sceneName"] = job->scene;
    find["sourceName"] = name;
    ask("GetSceneItemId", find, [this, job, find, transform, then](bool found, const QString&, const QJsonObject& data){
        if (job->finished){
            return;
        }
        if (found){
            transform(data.value("sceneItemId").toInt(-1));
            return;
        }
        ask("CreateSceneItem", find, [job, transform, then](bool made, const QString& why, const QJsonObject& made_data){
            if (job->finished){
                return;
            }
            if (!made){
                then(false, why);
                return;
            }
            transform(made_data.value("sceneItemId").toInt(-1));
        });
    });
}

void Connection::browser_source(const std::shared_ptr<PrepareJob>& job, const QString& name, const QJsonObject& settings, const QRect& rect, std::function<void(bool ok, const QString& why)> then){
    QJsonObject create;
    create["sceneName"] = job->scene;
    create["inputName"] = name;
    create["inputKind"] = "browser_source";
    create["inputSettings"] = settings;
    create["sceneItemEnabled"] = true;
    ask("CreateInput", create, [this, job, name, settings, rect, then](bool created, const QString&, const QJsonObject&){
        if (job->finished){
            return;
        }
        if (created){
            place_source(job, name, rect, then);
            return;
        }
        //  OBS has it already (in this scene or another): its settings are
        //  set again, and it is put in this scene.
        QJsonObject update;
        update["inputName"] = name;
        update["inputSettings"] = settings;
        ask("SetInputSettings", update, [this, job, name, rect, then](bool updated, const QString& why, const QJsonObject&){
            if (job->finished){
                return;
            }
            if (!updated){
                then(false, why);
                return;
            }
            place_source(job, name, rect, then);
        });
    });
}

bool ensure_phone_feed(QString& error){
    const std::string host = obs_settings().HOST;
    const bool home_network = !host.empty() && host != "127.0.0.1" && host != "localhost" && host != "::1";
    return PhoneFeed::server().ensure((uint16_t)obs_settings().PHONE_PORT, home_network, error);
}

QString phone_url(){
    const std::string host = obs_settings().HOST;
    return PhoneFeed::server().page_url(QString::fromStdString(host));
}

Connection& obs(){
    static QPointer<Connection> connection;
    if (connection.isNull()){
        connection = new Connection(QCoreApplication::instance());
    }
    return *connection;
}



//  ---------------------------------------------------------------------
//  The tests of the tabs Debug
//  ---------------------------------------------------------------------

namespace{

//  A test writes its steps to a debug log ("Test: ..."), and ends with done(ok).
class ConnectionTest : public QObject{
public:
    ConnectionTest(Twitch::DebugLog& log, std::function<void(bool ok)> done)
        : QObject(QCoreApplication::instance())
        , m_log(log)
        , m_done(std::move(done))
        , m_timer(this)
    {
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, [this]{
            fail(m_timeout_text);
        });
    }

protected:
    void ok(const QString& text){
        m_log.add(("Test: OK: " + text).toStdString(), false);
    }
    void info(const QString& text){
        m_log.add(("Test: " + text).toStdString(), false);
    }
    void warn(const QString& text){
        m_log.add(("Test: " + text).toStdString(), true);
    }
    void fail(const QString& text){
        if (m_finished){
            return;
        }
        m_log.add(("Test: FAILED: " + text).toStdString(), true);
        finish(false);
    }
    void finish(bool passed){
        if (m_finished){
            return;
        }
        m_finished = true;
        m_timer.stop();
        closing();
        m_log.add(passed ? "Test: done, all is well." : "Test: stopped at the line above.", !passed);
        if (m_done){
            m_done(passed);
        }
        deleteLater();
    }
    //  The step that comes now may take "ms"; "text" says what it means when not.
    void expect(int ms, const QString& text){
        m_timeout_text = text;
        m_timer.start(ms);
    }
    virtual void closing() = 0;

    bool m_finished = false;

private:
    Twitch::DebugLog& m_log;
    std::function<void(bool ok)> m_done;
    QTimer m_timer;
    QString m_timeout_text;
};


//  OBS: connects (a connection of its own, next to the one of the top bar),
//  logs in, and asks for its version, where it streams to and how the
//  stream goes.
//  What the tests found last.
int& obs_result(){
    static int result = -1;
    return result;
}
int& twitch_result(){
    static int result = -1;
    return result;
}
//  What each test was done with (a hash of the password or the token): an
//  outcome only counts while the same one is saved. (A test that passed as a
//  guest says nothing about a token saved after it.)
QByteArray& obs_tested_with(){
    static QByteArray hash;
    return hash;
}
QByteArray& twitch_tested_with(){
    static QByteArray hash;
    return hash;
}
QByteArray secret_hash(const QString& secret){
    return QCryptographicHash::hash(secret.toUtf8(), QCryptographicHash::Sha256);
}
QByteArray current_twitch_hash(){
    return secret_hash(QString::fromStdString(Twitch::twitch_token_identity()));
}
QString& last_service(){
    static QString service;
    return service;
}


class ObsTest : public ConnectionTest{
public:
    explicit ObsTest(std::function<void(bool ok)> done)
        : ConnectionTest(Twitch::obs_debug(), std::move(done))
        , m_socket(this)
    {
        std::string host = obs_settings().HOST;
        m_host = QString::fromStdString(host.empty() ? std::string("127.0.0.1") : host).trimmed();
        m_port = (uint16_t)obs_settings().PORT;
        connect(&m_socket, &QTcpSocket::connected, this, [this]{ on_connected(); });
        connect(&m_socket, &QTcpSocket::readyRead, this, [this]{ on_ready_read(); });
        connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error){
            if (m_finished){
                return;
            }
            if (error == QAbstractSocket::RemoteHostClosedError && m_close_code != 0){
                fail(explain_close_code(m_close_code));
            }else if (error == QAbstractSocket::RemoteHostClosedError && m_upgraded){
                fail(tr_ui("OBS closed the connection during the login."));
            }else{
                fail(explain_socket_error(error, m_host, m_port, m_socket.errorString()));
            }
        });
        connect(&m_socket, &QTcpSocket::disconnected, this, [this]{
            if (!m_finished){
                fail(m_close_code != 0 ? explain_close_code(m_close_code) : tr_ui("OBS closed the connection during the login."));
            }
        });
    }

    void start(){
        info(tr_ui("Testing the connection to OBS at %1:%2.").arg(m_host).arg(m_port));
        if (!obs_settings().CONNECT){
            warn(tr_ui("\"Connect to OBS\" is off in the tab Settings: the top bar does not connect until it is on."));
        }
        expect(5000, tr_ui("%1 does not answer within %2 seconds. Is that computer on, and does its firewall let the port through?")
            .arg(m_host + ":" + QString::number(m_port)).arg(5));
        m_socket.connectToHost(m_host, m_port);
    }

private:
    virtual void closing() override{
        m_socket.abort();
    }

    void on_connected(){
        ok(tr_ui("something answers at %1.").arg(m_host + ":" + QString::number(m_port)));
        QByteArray random(16, '\0');
        for (int c = 0; c < random.size(); c++){
            random[c] = (char)QRandomGenerator::global()->bounded(256);
        }
        m_key = random.toBase64();
        m_socket.write(
            "GET / HTTP/1.1\r\n"
            "Host: " + m_host.toUtf8() + ":" + QByteArray::number(m_port) + "\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Key: " + m_key + "\r\n"
            "Sec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Protocol: obswebsocket.json\r\n"
            "\r\n"
        );
        expect(5000, tr_ui("Something at %1 accepts the connection, but does not answer like OBS's WebSocket server. Is the port the one of OBS (Tools > WebSocket Server Settings)?")
            .arg(m_host + ":" + QString::number(m_port)));
    }

    void on_ready_read(){
        m_buffer += m_socket.readAll();
        if (!m_upgraded){
            const qsizetype end = m_buffer.indexOf("\r\n\r\n");
            if (end < 0){
                return;
            }
            const QByteArray head = m_buffer.left(end);
            m_buffer.remove(0, end + 4);
            if (!head.startsWith("HTTP/1.1 101") || !head.contains(websocket_accept(m_key))){
                const qsizetype line_end = head.indexOf('\r');
                fail(tr_ui("Something answers at that port, but it is not OBS's WebSocket server (it said \"%1\"). Is the port the one of OBS (Tools > WebSocket Server Settings)?")
                    .arg(QString::fromLatin1(head.left(line_end < 0 ? 80 : line_end).left(80))));
                return;
            }
            m_upgraded = true;
            ok(tr_ui("it is a WebSocket server."));
            expect(5000, tr_ui("OBS's WebSocket server does not say hello. Restart OBS, or turn its WebSocket server off and on."));
        }
        while (!m_finished){
            bool fin = false;
            int opcode = 0;
            QByteArray payload;
            int used = 0;
            if (!read_frame(m_buffer, fin, opcode, payload, used)){
                return;
            }
            m_buffer.remove(0, used);
            if (opcode == 8){
                if (payload.size() >= 2){
                    m_close_code = ((uint8_t)payload[0] << 8) | (uint8_t)payload[1];
                }
                fail(explain_close_code(m_close_code));
                return;
            }
            if (opcode == 9){
                send_frame(10, payload);
                continue;
            }
            if (opcode == 1){
                const QJsonDocument document = QJsonDocument::fromJson(payload);
                if (document.isObject()){
                    on_message(document.object());
                }
            }
        }
    }

    void on_message(const QJsonObject& message){
        const int op = message.value("op").toInt(-1);
        const QJsonObject d = message.value("d").toObject();
        if (op == OP_HELLO){
            ok(tr_ui("OBS says hello (obs-websocket %1).").arg(d.value("obsWebSocketVersion").toString()));
            QJsonObject identify;
            identify["rpcVersion"] = 1;
            identify["eventSubscriptions"] = 0;
            if (d.contains("authentication")){
                bool taken = false;
                const QString password = password_for_obs(taken);
                if (taken){
                    info(tr_ui("The password was taken from the settings of OBS on this computer, and saved."));
                }
                if (password.isEmpty()){
                    fail(tr_ui("OBS asks for a password, and none is saved. In OBS: Tools > WebSocket Server Settings > Show Connect Info, copy the password and save it in the tab Settings (or turn \"Enable Authentication\" off there)."));
                    return;
                }
                info(tr_ui("OBS asks for a password; the saved one is tried."));
                const QJsonObject challenge = d.value("authentication").toObject();
                identify["authentication"] = obs_authentication(
                    password, challenge.value("salt").toString(), challenge.value("challenge").toString()
                );
            }else{
                info(tr_ui("OBS asks for no password (\"Enable Authentication\" is off)."));
            }
            send_json(OP_IDENTIFY, identify);
            expect(5000, tr_ui("OBS does not finish the login. Restart OBS, or turn its WebSocket server off and on."));
            return;
        }
        if (op == OP_IDENTIFIED){
            ok(tr_ui("logged in."));
            request("GetVersion");
            request("GetStreamServiceSettings");
            request("GetStreamStatus");
            expect(5000, tr_ui("OBS does not answer its requests."));
            return;
        }
        if (op != OP_RESPONSE){
            return;
        }
        const QString type = d.value("requestType").toString();
        const QJsonObject status = d.value("requestStatus").toObject();
        const QJsonObject data = d.value("responseData").toObject();
        const bool fine = status.value("result").toBool();
        if (type == "GetVersion" && fine){
            ok(tr_ui("OBS %1.").arg(data.value("obsVersion").toString()));
        }else if (type == "GetStreamServiceSettings" && fine){
            const QString kind = data.value("streamServiceType").toString();
            const QJsonObject settings = data.value("streamServiceSettings").toObject();
            const QString service = settings.value("service").toString();
            last_service() = kind == "rtmp_custom" ? QString("custom") : service;
            if (kind == "rtmp_custom"){
                warn(tr_ui("OBS streams to a server of its own (%1), not to the service Twitch. That works, but Connect Account is not used.")
                    .arg(settings.value("server").toString()));
            }else if (service.compare("Twitch", Qt::CaseInsensitive) == 0){
                ok(tr_ui("OBS streams to Twitch."));
            }else{
                warn(tr_ui("OBS streams to \"%1\", not to Twitch. In OBS: Settings > Stream > Service Twitch.").arg(service));
            }
        }else if (type == "GetStreamStatus" && fine){
            info(data.value("outputActive").toBool() ? tr_ui("The stream is live.") : tr_ui("The stream is not live."));
        }else if (!fine){
            warn(tr_ui("OBS did not answer %1: %2").arg(type, status.value("comment").toString()));
        }
        if (++m_answers >= 3){
            finish(true);
            //  The connection of the top bar tries again at once.
            if (!obs().connected()){
                obs().reconnect();
            }
        }
    }

    void send_frame(int opcode, const QByteArray& payload){
        QByteArray mask(4, '\0');
        for (int c = 0; c < 4; c++){
            mask[c] = (char)QRandomGenerator::global()->bounded(256);
        }
        m_socket.write(client_frame(opcode, payload, mask));
    }
    void send_json(int op, const QJsonObject& data){
        QJsonObject message;
        message["op"] = op;
        message["d"] = data;
        send_frame(1, QJsonDocument(message).toJson(QJsonDocument::Compact));
    }
    void request(const QString& type){
        QJsonObject d;
        d["requestType"] = type;
        d["requestId"] = "test-" + type;
        send_json(OP_REQUEST, d);
    }

private:
    QTcpSocket m_socket;
    QString m_host;
    uint16_t m_port = 0;
    QByteArray m_key;
    QByteArray m_buffer;
    bool m_upgraded = false;
    int m_close_code = 0;
    int m_answers = 0;
};


//  Twitch: the token (Twitch says whose it is and what it may), the chat's
//  server, the login and the channel. Nothing is said in the chat.
class TwitchTest : public ConnectionTest{
public:
    explicit TwitchTest(std::function<void(bool ok)> done)
        : ConnectionTest(Twitch::twitch_debug(), std::move(done))
        , m_network(this)
        , m_socket(this)
    {
        const Twitch::TwitchStreamOption& settings = Twitch::global_twitch_settings();
        m_channel = lower(QString::fromStdString((std::string)settings.CHANNEL));
        const QString account = lower(QString::fromStdString((std::string)settings.ACCOUNT));
        m_account = account.isEmpty() ? m_channel : account;
        m_token = QString::fromStdString(Twitch::twitch_token()).trimmed();
        if (m_token.startsWith("oauth:")){
            m_token = m_token.mid(6);
        }
        connect(&m_socket, &QSslSocket::encrypted, this, [this]{ on_encrypted(); });
        connect(&m_socket, &QSslSocket::readyRead, this, [this]{ on_ready_read(); });
        connect(&m_socket, &QSslSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error){
            if (m_finished){
                return;
            }
            switch (error){
            case QAbstractSocket::HostNotFoundError:
                fail(tr_ui("irc.chat.twitch.tv is not found. Is this computer online?"));
                return;
            case QAbstractSocket::SslHandshakeFailedError:
                fail(tr_ui("The secure connection to Twitch failed (%1). Is the date and time of this computer right? Does an antivirus or a proxy look into secure connections?").arg(m_socket.errorString()));
                return;
            case QAbstractSocket::RemoteHostClosedError:
                fail(m_logged_in ? tr_ui("Twitch closed the connection.") : tr_ui("Twitch closed the connection during the login: the token is probably wrong or expired."));
                return;
            default:
                fail(tr_ui("Twitch's chat could not be reached: %1").arg(m_socket.errorString()));
                return;
            }
        });
    }

    void start(){
        info(tr_ui("Testing the connection to Twitch's chat."));
        if (m_channel.isEmpty()){
            warn(tr_ui("No channel is set in the tab Settings: the test logs in, but joins no chat."));
        }else{
            info(tr_ui("Channel: #%1.").arg(m_channel));
        }
        if (m_token.isEmpty()){
            info(tr_ui("No token is saved: the chat is read as a guest, and nothing is answered."));
            connect_chat();
            return;
        }
        //  Twitch says whose the token is, what it may do and for how long.
        QNetworkRequest request(QUrl("https://id.twitch.tv/oauth2/validate"));
        request.setRawHeader("Authorization", "OAuth " + m_token.toUtf8());
        request.setTransferTimeout(10000);
        QNetworkReply* reply = m_network.get(request);
        expect(12000, tr_ui("id.twitch.tv does not answer. Is this computer online?"));
        connect(reply, &QNetworkReply::finished, this, [this, reply]{
            reply->deleteLater();
            if (m_finished){
                return;
            }
            on_validated(
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                reply->readAll(), reply->errorString()
            );
        });
    }

private:
    static QString lower(const QString& text){
        QString out = text.trimmed().toLower();
        out.remove('#');
        out.remove(' ');
        return out;
    }

    virtual void closing() override{
        if (m_socket.state() == QAbstractSocket::ConnectedState){
            m_socket.write("QUIT\r\n");
            m_socket.flush();
        }
        m_socket.abort();
    }

    void on_validated(int status, const QByteArray& body, const QString& error){
        if (status == 401){
            fail(tr_ui("Twitch says the token is not valid (wrong, expired or taken back). Make a new one (How to get a Twitch token) and save it."));
            return;
        }
        if (status != 200){
            fail(tr_ui("id.twitch.tv could not be reached: %1").arg(status == 0 ? error : "HTTP " + QString::number(status)));
            return;
        }
        const QJsonObject answer = QJsonDocument::fromJson(body).object();
        const QString login = answer.value("login").toString().toLower();
        QStringList scopes;
        for (const QJsonValue& scope : answer.value("scopes").toArray()){
            scopes << scope.toString();
        }
        const int64_t seconds = (int64_t)answer.value("expires_in").toDouble();
        ok(tr_ui("the token is of the account %1 (scopes: %2).").arg(login, scopes.join(", ")));
        if (seconds > 0){
            info(tr_ui("The token is valid for %1 more hours.").arg(seconds / 3600));
        }
        if (!scopes.contains("chat:read") || !scopes.contains("chat:edit")){
            fail(tr_ui("The token lacks chat:read or chat:edit: make a new one with both scopes."));
            return;
        }
        if (!login.isEmpty() && login != m_account){
            fail(tr_ui("The token is of %1, but the account that answers is %2. Set \"The account that answers\" to %1, or save a token of %2.").arg(login, m_account));
            return;
        }
        connect_chat();
    }

    void connect_chat(){
        if (!QSslSocket::supportsSsl()){
            fail(tr_ui("This computer cannot make a secure connection (TLS): AIPlaysAll cannot reach Twitch's chat. Reinstall AIPlaysAll."));
            return;
        }
        expect(10000, tr_ui("irc.chat.twitch.tv does not answer within 10 seconds. Does a firewall block port 6697?"));
        m_socket.connectToHostEncrypted("irc.chat.twitch.tv", 6697);
    }

    void on_encrypted(){
        ok(tr_ui("Twitch's chat server answers (irc.chat.twitch.tv:6697, secure)."));
        m_socket.write("CAP REQ :twitch.tv/tags twitch.tv/commands\r\n");
        if (m_token.isEmpty()){
            m_socket.write("NICK justinfan" + QByteArray::number(10000 + QRandomGenerator::global()->bounded(80000)) + "\r\n");
        }else{
            m_socket.write("PASS oauth:" + m_token.toUtf8() + "\r\n");
            m_socket.write("NICK " + m_account.toUtf8() + "\r\n");
        }
        expect(10000, tr_ui("Twitch does not answer the login."));
    }

    void on_ready_read(){
        m_buffer += m_socket.readAll();
        while (!m_finished){
            const qsizetype end = m_buffer.indexOf('\n');
            if (end < 0){
                return;
            }
            const std::string line = m_buffer.left(end).toStdString();
            m_buffer.remove(0, end + 1);
            Twitch::IrcLine parsed;
            if (!Twitch::parse_irc_line(line, parsed)){
                continue;
            }
            on_line(parsed);
        }
    }

    void on_line(const Twitch::IrcLine& line){
        const QString last = line.params.empty() ? QString() : QString::fromStdString(line.params.back());
        if (line.command == "PING"){
            m_socket.write("PONG :" + last.toUtf8() + "\r\n");
            return;
        }
        if (line.command == "NOTICE"){
            QString why = tr_ui("Twitch says: %1").arg(last);
            if (!m_logged_in && last.contains("authentication failed", Qt::CaseInsensitive)){
                why += " " + tr_ui("The token is wrong or expired, or not of the account %1.").arg(m_account);
            }else if (!m_logged_in && last.contains("improperly formatted", Qt::CaseInsensitive)){
                why += " " + tr_ui("The token is not a user access token (oauth:...).");
            }
            fail(why);
            return;
        }
        if (line.command == "001"){
            m_logged_in = true;
            ok(m_token.isEmpty() ? tr_ui("logged in to the chat as a guest.") : tr_ui("logged in to the chat as %1.").arg(m_account));
            if (m_channel.isEmpty()){
                finish(true);
                return;
            }
            m_socket.write("JOIN #" + m_channel.toUtf8() + "\r\n");
            expect(8000, tr_ui("Twitch does not confirm the chat of #%1. Is the name of the channel right?").arg(m_channel));
            return;
        }
        if (line.command == "USERSTATE"){
            //  What the account may do in this chat (comes with the JOIN).
            const auto tag = [&](const char* name){
                const auto iter = line.tags.find(name);
                return iter == line.tags.end() ? std::string() : iter->second;
            };
            const std::string badges = tag("badges");
            m_rights_known = true;
            m_moderator = tag("mod") == "1" ||
                badges.find("broadcaster/") != std::string::npos ||
                badges.find("moderator/") != std::string::npos ||
                m_account == m_channel;
            if (m_joined){
                report_rights();
                finish(true);
            }
            return;
        }
        if (line.command == "ROOMSTATE" && !m_joined){
            m_joined = true;
            ok(tr_ui("joined the chat of #%1. (Nothing was said in it.)").arg(m_channel));
            report_room(line);
            if (m_token.isEmpty() || m_rights_known){
                report_rights();
                finish(true);
                return;
            }
            //  (USERSTATE may come just after.)
            QTimer::singleShot(2000, this, [this]{
                if (!m_finished){
                    report_rights();
                    finish(true);
                }
            });
            return;
        }
    }

    //  The modes of the chat that stop viewers or the answers.
    void report_room(const Twitch::IrcLine& line){
        const auto number = [&](const char* name) -> int{
            const auto iter = line.tags.find(name);
            return iter == line.tags.end() || iter->second.empty() ? -1 : std::atoi(iter->second.c_str());
        };
        const int followers_only = number("followers-only");
        if (followers_only >= 0){
            warn(tr_ui("The chat is in followers-only mode (%1 minutes): a viewer who just followed cannot vote at first.").arg(followers_only));
        }
        if (number("emote-only") == 1){
            warn(tr_ui("The chat is in emote-only mode: nobody can vote with !1 or propose with !detour. Turn it off."));
        }
        if (number("subs-only") == 1){
            warn(tr_ui("The chat is in subscribers-only mode: only subscribers can vote."));
        }
        if (number("slow") > 0){
            info(tr_ui("Slow mode is on: %1 seconds between two lines of a viewer.").arg(number("slow")));
        }
    }
    void report_rights(){
        if (m_token.isEmpty()){
            return;
        }
        if (m_account == m_channel || m_moderator){
            ok(tr_ui("the account %1 is the streamer or a moderator in this chat: its answers get through, also in followers-only mode.").arg(m_account));
        }else if (m_rights_known){
            warn(tr_ui("The account %1 is no moderator in #%2: in followers-only or slow mode Twitch may drop its answers. Type /mod %1 in your chat.").arg(m_account, m_channel));
        }
    }

private:
    QNetworkAccessManager m_network;
    QSslSocket m_socket;
    QString m_channel;
    QString m_account;
    QString m_token;
    QByteArray m_buffer;
    bool m_logged_in = false;
    bool m_joined = false;
    bool m_rights_known = false;
    bool m_moderator = false;
};

}



//  ---------------------------------------------------------------------
//  The panels
//  ---------------------------------------------------------------------

namespace{

QLabel* label(QWidget* parent, const char* object_name, const QString& text, bool rich = false){
    QLabel* out = new QLabel(text, parent);
    out->setObjectName(object_name);
    out->setWordWrap(true);
    out->setTextFormat(rich ? Qt::RichText : Qt::PlainText);
    return out;
}

QPushButton* button(QWidget* parent, const char* object_name, const QString& text){
    QPushButton* out = new QPushButton(text, parent);
    out->setObjectName(object_name);
    out->setCursor(Qt::PointingHandCursor);
    return out;
}

//  A page that scrolls, with a column of its own.
QWidget* scrolling_page(QWidget* parent, QVBoxLayout*& layout){
    QScrollArea* scroll = new QScrollArea(parent);
    scroll->setObjectName("ppStreamPanel");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(720, 520);
    QWidget* page = new QWidget(scroll);
    layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 12, 4);
    layout->setSpacing(10);
    scroll->setWidget(page);
    return scroll;
}

void section(QWidget* page, QVBoxLayout* layout, const char* text){
    layout->addSpacing(6);
    layout->addWidget(label(page, "ppCardTitle", text));
}

//  A saved secret (a password or a token), so that one can see that it is
//  there: once saved, the field shows dots and "Saved", with Change, Test and
//  Forget. Change empties the field to type a new one (Show shows what is
//  typed); Save saves it, shows "Saved" again and tests it at once, and the
//  outcome of the test stays under the field.
struct SecretBox{
    const char* placeholder = "";
    std::function<bool()> saved;
    //  Saves "value" (not empty). Returns an error (English), empty when saved.
    std::function<QString(const QString& value)> save;
    std::function<void()> forget;
    //  The test of the tab Debug, and where it writes its steps (for the
    //  reason when it fails).
    std::function<void(std::function<void(bool ok)>)> test;
    Twitch::DebugLog* log = nullptr;
    //  The texts of the box (English): when saved, when not, and when the
    //  test passed.
    const char* saved_text = "";
    const char* none_text = "";
    const char* passed_text = "";
    //  Optional: what the live connection says about the saved secret now
    //  (empty: nothing). "problem" makes it red.
    std::function<QString(bool& problem)> live;
    //  Optional: a button that gets the secret by itself (OBS: from its own
    //  settings on this computer). "fetch" returns it, or empty when it
    //  cannot; "can_fetch" says whether to show the button now.
    const char* fetch_text = "";
    std::function<bool()> can_fetch;
    std::function<QString()> fetch;
};

//  The line that says why a test failed: the last "FAILED" line of its log.
QString failed_reason(Twitch::DebugLog* log){
    if (log == nullptr){
        return QString();
    }
    const std::string head = "Test: FAILED: ";
    const std::vector<Twitch::DebugLine> lines = log->lines();
    for (auto it = lines.rbegin(); it != lines.rend(); ++it){
        if (it->text.rfind(head, 0) == 0){
            return QString::fromStdString(it->text.substr(head.size()));
        }
    }
    return QString();
}

void secret_box(QWidget* page, QVBoxLayout* layout, SecretBox box){
    //  The dots shown for a saved secret (never the secret itself).
    const QString DOTS(12, QChar('x'));

    QLineEdit* field = new QLineEdit(page);
    field->setObjectName("ppAssistantField");
    field->setEchoMode(QLineEdit::Password);
    QPushButton* show = button(page, "ppSecondary", "Show");
    show->setCheckable(true);
    QHBoxLayout* field_row = new QHBoxLayout();
    field_row->setSpacing(8);
    field_row->addWidget(field, 1);
    field_row->addWidget(show);
    layout->addLayout(field_row);

    QLabel* state = label(page, "ppAssistantSmall", QString());
    QLabel* result = label(page, "ppAssistantSmall", QString());
    QLabel* result_problem = label(page, "ppAssistantProblem", QString());
    layout->addWidget(state);
    layout->addWidget(result);
    layout->addWidget(result_problem);
    result->setVisible(false);
    result_problem->setVisible(false);

    QPushButton* save_button = button(page, "ppPrimary", "Save");
    QPushButton* cancel_button = button(page, "ppSecondary", "Cancel");
    QPushButton* change_button = button(page, "ppSecondary", "Change");
    QPushButton* test_button = button(page, "ppSecondary", "Test");
    QPushButton* forget_button = button(page, "ppSecondary", "Forget");
    QPushButton* fetch_button = button(page, "ppPrimary", box.fetch_text);
    fetch_button->setVisible(false);
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    row->addWidget(fetch_button);
    row->addWidget(save_button);
    row->addWidget(cancel_button);
    row->addWidget(change_button);
    row->addWidget(test_button);
    row->addWidget(forget_button);
    row->addStretch(1);
    layout->addLayout(row);

    //  Typing a new one (or none is saved): the field is open.
    std::shared_ptr<bool> editing = std::make_shared<bool>(false);
    //  What was shown last, so that the timer only draws a change.
    std::shared_ptr<int> shown = std::make_shared<int>(-1);
    std::shared_ptr<bool> testing = std::make_shared<bool>(false);

    const auto draw = [=]{
        const bool is_saved = box.saved();
        const bool open = *editing || !is_saved;
        const int now = (open ? 1 : 0) + (is_saved ? 2 : 0) + (*editing ? 4 : 0);
        if (*shown != now){
            *shown = now;
            field->setReadOnly(!open);
            if (open){
                if (field->text() == DOTS){
                    field->clear();
                }
                field->setPlaceholderText(tr_ui(box.placeholder));
            }else{
                field->setText(DOTS);
                field->setEchoMode(QLineEdit::Password);
                show->setChecked(false);
            }
            show->setVisible(open);
            save_button->setVisible(open);
            cancel_button->setVisible(*editing && is_saved);
            change_button->setVisible(!open);
            forget_button->setVisible(!open);
        }
        test_button->setVisible(!open || !is_saved);
        fetch_button->setVisible(box.fetch && box.can_fetch && box.can_fetch());
        test_button->setEnabled(!*testing);
        test_button->setText(*testing ? tr_ui("Testing...") : tr_ui("Test"));

        QString text = is_saved
            ? QString(QChar(0x2713)) + " " + tr_ui(box.saved_text)
            : tr_ui(box.none_text);
        bool problem = false;
        if (box.live && is_saved && !*testing){
            const QString live = box.live(problem);
            if (!live.isEmpty()){
                text += "\n" + live;
            }
        }
        if (state->text() != text){
            state->setText(text);
        }
        const QString style = problem ? "ppAssistantProblem" : "ppAssistantSmall";
        if (state->objectName() != style){
            state->setObjectName(style);
            state->style()->unpolish(state);
            state->style()->polish(state);
        }
    };

    const auto show_result = [=](bool ok, const QString& text){
        result->setText(text);
        result_problem->setText(text);
        result->setVisible(ok && !text.isEmpty());
        result_problem->setVisible(!ok && !text.isEmpty());
    };

    const auto run_test = [=]{
        if (!box.test || *testing){
            return;
        }
        *testing = true;
        show_result(true, tr_ui("Testing..."));
        draw();
        QPointer<QLabel> alive(state);
        Twitch::DebugLog* log = box.log;
        const char* passed_text = box.passed_text;
        const std::function<bool()> saved_now = box.saved;
        box.test([=](bool ok){
            *testing = false;
            if (!alive){
                return;
            }
            if (ok){
                const QString passed = saved_now() ? tr_ui(passed_text) : tr_ui("Tested: the connection works.");
                show_result(true, QString(QChar(0x2713)) + " " + passed);
            }else{
                QString reason = failed_reason(log);
                if (reason.isEmpty()){
                    reason = tr_ui("the tab Debug shows at which step.");
                }
                show_result(false, QString(QChar(0x2717)) + " " + tr_ui("The test failed: %1").arg(reason));
            }
            draw();
        });
    };

    const auto save_now = [=]{
        const QString value = field->text().trimmed();
        if (value.isEmpty() || value == DOTS || field->isReadOnly()){
            return;
        }
        const QString error = box.save(value);
        if (!error.isEmpty()){
            show_result(false, error);
            return;
        }
        field->clear();
        *editing = false;
        show_result(true, QString());
        draw();
        run_test();
    };

    QObject::connect(save_button, &QPushButton::clicked, field, [save_now](bool){ save_now(); });
    QObject::connect(field, &QLineEdit::returnPressed, field, save_now);
    QObject::connect(show, &QPushButton::toggled, field, [field](bool on){
        field->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    QObject::connect(change_button, &QPushButton::clicked, field, [=](bool){
        *editing = true;
        field->clear();
        show_result(true, QString());
        draw();
        field->setFocus();
    });
    QObject::connect(cancel_button, &QPushButton::clicked, field, [=](bool){
        *editing = false;
        field->clear();
        draw();
    });
    QObject::connect(test_button, &QPushButton::clicked, field, [run_test](bool){ run_test(); });
    QObject::connect(fetch_button, &QPushButton::clicked, field, [=](bool){
        if (!box.fetch){
            return;
        }
        const QString value = box.fetch();
        if (value.isEmpty()){
            show_result(false, QString(QChar(0x2717)) + " " + tr_ui("It could not be found: type it in by hand."));
            return;
        }
        const QString error = box.save(value);
        if (!error.isEmpty()){
            show_result(false, error);
            return;
        }
        field->clear();
        *editing = false;
        show_result(true, QString());
        draw();
        run_test();
    });
    QObject::connect(forget_button, &QPushButton::clicked, field, [=](bool){
        box.forget();
        *editing = false;
        field->clear();
        show_result(true, QString());
        draw();
    });

    draw();
    //  Saved in the other tab, or the connection changed: drawn again.
    QTimer* timer = new QTimer(field);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, field, draw);
    timer->start();
    on_language_changed(field, [shown, draw]{
        *shown = -1;
        draw();
    });
}

QString overlay_url(){
    const uint16_t port = Twitch::global_twitch_settings().OVERLAY_PORT;
    return QString("http://127.0.0.1:%1/overlay").arg(port == 0 ? Twitch::OVERLAY_PORT_DEFAULT : port);
}

//  "Show a sample": the overlay with a vote in it, for two minutes, so OBS
//  can be set up without a program that runs.
std::unique_ptr<Twitch::OverlayServer>& sample_server(){
    static std::unique_ptr<Twitch::OverlayServer> server;
    return server;
}
//  Each sample has a number: the timer of an older one does not end a newer one.
int& sample_number(){
    static int number = 0;
    return number;
}
Twitch::StreamStatus sample_status(){
    Twitch::StreamStatus status;
    status.phase = Twitch::Phase::VOTING;
    status.game = "Pokemon FireRed: AutoStory";
    status.remaining_ms = 42000;
    Twitch::Choice a;
    a.idea = "catch a Pidgey on Route 1";
    a.by = "viewer1";
    a.votes = 4;
    Twitch::Choice b;
    b.idea = "talk to everyone in Viridian City";
    b.by = "viewer2";
    b.votes = 2;
    status.choices = {a, b};
    status.note = "This is a sample of AIPlaysAll's overlay.";
    return status;
}

}


namespace{

//  The chat test: the chat of the channel is read for 10 minutes as in a
//  program with a Twitch stream (!help, !detour, the votes, the overlay,
//  the coins), but without a game: a winner "plays" for at most a minute,
//  in which nothing is pressed. To try the chat on a real stream without a
//  console. One at a time; it lives on when the panel is put away.
class ChatTest{
public:
    static ChatTest& instance(){
        static ChatTest test;
        return test;
    }
    ~ChatTest(){
        //  At the program's end: left to the end of the process, after Qt.
        (void)m_timer.release();
        (void)m_stream.release();
    }
    bool running() const{ return m_stream != nullptr; }
    int64_t seconds_left() const{
        return running() ? std::max<int64_t>(0, (m_ends - QDateTime::currentMSecsSinceEpoch()) / 1000) : 0;
    }

    void start(){
        if (running()){
            return;
        }
        Twitch::save_global_twitch_settings();
        Twitch::twitch_debug().add(
            "Chat test started for 10 minutes: the chat is read as in a program with a Twitch stream, "
            "but no game is played. Type !help, propose with !detour <idea> and vote with !1, !2 ..."
        );
        m_stream = std::make_unique<Twitch::Stream>(
            global_logger_tagged(), Twitch::global_twitch_settings(), "Chat test (no game)"
        );
        m_ends = QDateTime::currentMSecsSinceEpoch() + 10 * 60 * 1000;
        m_playing = false;
        m_timer = std::make_unique<QTimer>();
        m_timer->setInterval(500);
        QObject::connect(m_timer.get(), &QTimer::timeout, [this]{ tick(); });
        m_timer->start();
    }

    void stop(const char* why){
        if (!running()){
            return;
        }
        m_timer.reset();
        Twitch::twitch_debug().add(std::string("Chat test ended: ") + why);
        //  (Ending the connection may wait for Twitch a moment: not on the
        //  thread of the window.)
        std::thread([stream = std::shared_ptr<Twitch::Stream>(std::move(m_stream))]() mutable {
            stream.reset();
        }).detach();
    }

private:
    void tick(){
        const int64_t now = QDateTime::currentMSecsSinceEpoch();
        Twitch::Stream& stream = *m_stream;
        if (m_playing){
            if (stream.stop_asked() || now >= m_play_ends){
                stream.returning(stream.stop_asked()
                    ? "A moderator ended the detour (chat test)."
                    : "The detour is over (chat test: no game was played)."
                );
                stream.deviation_ended();
                m_playing = false;
                Twitch::twitch_debug().add("Chat test: the detour ended; the chat may propose again after the cooldown.");
            }
        }else if (const std::optional<Twitch::Choice> winner = stream.waiting()){
            const int64_t limit = std::min<int64_t>(stream.next_limit(), 60 * 1000);
            stream.deviation_begins(limit);
            stream.thought("This is a chat test: no game is played, the detour only runs its clock.");
            m_playing = true;
            m_play_ends = now + limit;
            Twitch::twitch_debug().add(
                "Chat test: the chat chose \"" + winner->idea + "\" (by " + winner->by + ", " +
                std::to_string(winner->votes) + " votes). In a real run Claude plays it now; the test only "
                "runs the clock for " + std::to_string(limit / 1000) + " s."
            );
        }
        if (now >= m_ends){
            if (m_playing){
                stream.returning("The chat test is over.");
                stream.deviation_ended();
                m_playing = false;
            }
            stop("the 10 minutes are over.");
        }
    }

private:
    std::unique_ptr<Twitch::Stream> m_stream;
    std::unique_ptr<QTimer> m_timer;
    int64_t m_ends = 0;
    bool m_playing = false;
    int64_t m_play_ends = 0;
};

//  The tab "Debug": what happened with the connection ("log"), a button that
//  tests it ("test" starts one and calls back when it ends), Copy and Clear.
//  "status" gives a line on how the connection goes now.
QWidget* debug_page(
    QWidget* parent, Twitch::DebugLog& log, const char* intro,
    std::function<QString()> status,
    std::function<void(std::function<void(bool ok)> done)> test,
    std::function<void(QWidget* page, QVBoxLayout* layout)> extra = nullptr
){
    QVBoxLayout* layout = nullptr;
    QWidget* root = scrolling_page(parent, layout);
    QWidget* page = static_cast<QScrollArea*>(root)->widget();

    QLabel* now = label(page, "ppAssistantTitle", QString());
    layout->addWidget(now);
    layout->addWidget(label(page, "ppCardText", intro));

    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    QPushButton* run = button(page, "ppPrimary", "Test the connection");
    QPushButton* copy = button(page, "ppSecondary", "Copy");
    QPushButton* clear = button(page, "ppSecondary", "Clear");
    row->addWidget(run);
    row->addWidget(copy);
    row->addWidget(clear);
    row->addStretch(1);
    layout->addLayout(row);
    QLabel* verdict = label(page, "ppAssistantSmall", QString());
    verdict->setVisible(false);
    layout->addWidget(verdict);
    if (extra){
        extra(page, layout);
    }

    QTextEdit* view = new QTextEdit(page);
    view->setObjectName("ppDebugLog");
    view->setReadOnly(true);
    view->setLineWrapMode(QTextEdit::WidgetWidth);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    view->setMinimumHeight(320);
    layout->addWidget(view, 1);

    QPointer<QPushButton> run_ptr(run);
    QPointer<QLabel> verdict_ptr(verdict);
    QObject::connect(run, &QPushButton::clicked, page, [test, run_ptr, verdict_ptr](bool){
        if (run_ptr){
            run_ptr->setEnabled(false);
        }
        if (verdict_ptr){
            verdict_ptr->setText(tr_ui("Testing..."));
            verdict_ptr->setVisible(true);
        }
        //  (The panel may be put away before the test ends.)
        test([run_ptr, verdict_ptr](bool passed){
            if (run_ptr){
                run_ptr->setEnabled(true);
            }
            if (verdict_ptr){
                verdict_ptr->setText(passed
                    ? tr_ui("The test passed: the connection works.")
                    : tr_ui("The test failed: the red line in the list below says why and what to do."));
            }
        });
    });
    //  (The logs live as long as the program.)
    Twitch::DebugLog* const log_ptr = &log;
    QObject::connect(copy, &QPushButton::clicked, page, [log_ptr](bool){
        QApplication::clipboard()->setText(QString::fromStdString(log_ptr->text()));
    });
    QObject::connect(clear, &QPushButton::clicked, page, [log_ptr](bool){
        log_ptr->clear();
    });

    //  Drawn again when the log changes.
    std::shared_ptr<uint64_t> shown = std::make_shared<uint64_t>(UINT64_MAX);
    const auto refresh = [log_ptr, now, view, status, shown]{
        now->setText(status());
        const uint64_t version = log_ptr->version();
        if (version == *shown){
            return;
        }
        *shown = version;
        QScrollBar* bar = view->verticalScrollBar();
        const bool at_end = bar->value() >= bar->maximum() - 4;
        QString html;
        const std::vector<Twitch::DebugLine> lines = log_ptr->lines();
        if (lines.empty()){
            html = "<i>" + tr_ui("Nothing yet.").toHtmlEscaped() + "</i>";
        }
        for (const Twitch::DebugLine& line : lines){
            QString text = QDateTime::fromMSecsSinceEpoch(line.time_ms).toString("HH:mm:ss") + "  " +
                QString::fromStdString(line.text);
            if (line.repeats > 1){
                text += " (x" + QString::number(line.repeats) + ")";
            }
            html += line.problem
                ? "<div style=\"color:#ff6b6b\">" + text.toHtmlEscaped() + "</div>"
                : "<div>" + text.toHtmlEscaped() + "</div>";
        }
        view->setHtml(html);
        if (at_end){
            bar->setValue(bar->maximum());
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(500);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, [refresh, shown]{
        *shown = UINT64_MAX;
        refresh();
    });
    return root;
}

//  The tabs "Steps", "Settings" and "Debug" (PanelTab). It opens on Steps
//  until those are all done.
QWidget* with_tabs(
    QWidget* parent, QWidget* settings, QWidget* debug, bool done,
    std::function<QWidget*(QWidget*, std::function<void(PanelTab)>)> make_steps
){
    QTabWidget* tabs = new QTabWidget(parent);
    tabs->setObjectName("ppStreamTabs");
    tabs->setDocumentMode(true);
    QPointer<QTabWidget> tabs_ptr(tabs);
    QWidget* steps = make_steps(parent, [tabs_ptr](PanelTab tab){
        if (tabs_ptr){
            tabs_ptr->setCurrentIndex((int)tab);
        }
    });
    tabs->addTab(steps, "Steps");
    tabs->addTab(settings, "Settings");
    tabs->addTab(debug, "Debug");
    tabs->setCurrentIndex((int)(done ? PanelTab::SETTINGS : PanelTab::STEPS));
    return tabs;
}

}


void run_obs_test(std::function<void(bool ok)> done){
    //  (What the tab Settings has now, also when it was not put away yet.)
    save_obs_settings();
    const QByteArray tested = secret_hash(obs_password());
    (new ObsTest([done, tested](bool passed){
        obs_result() = passed ? 1 : 0;
        obs_tested_with() = tested;
        if (done){
            done(passed);
        }
    }))->start();
}
void run_twitch_test(std::function<void(bool ok)> done){
    Twitch::save_global_twitch_settings();
    {
        //  A token of "Log in with Twitch" that (nearly) expired is renewed first.
        std::string error;
        if (!Twitch::refresh_twitch_token(false, error)){
            Twitch::twitch_debug().add("Test: " + error, true);
        }
    }
    const QByteArray tested = current_twitch_hash();
    (new TwitchTest([done, tested](bool passed){
        twitch_result() = passed ? 1 : 0;
        twitch_tested_with() = tested;
        if (done){
            done(passed);
        }
    }))->start();
}
int last_obs_test(){
    return obs_tested_with() == secret_hash(obs_password()) ? obs_result() : -1;
}
int last_twitch_test(){
    return twitch_tested_with() == current_twitch_hash() ? twitch_result() : -1;
}
QString last_obs_service(){
    return last_service();
}


void add_obs_password_box(QWidget* parent, QVBoxLayout* layout){
    SecretBox box;
    box.placeholder = "The password (OBS: Tools > WebSocket Server Settings > Show Connect Info)";
    box.saved = []{ return !obs_password().isEmpty(); };
    box.save = [](const QString& value){
        QString error;
        set_obs_password(value, error);
        obs().reconnect();
        return error;
    };
    box.forget = []{
        QString error;
        set_obs_password(QString(), error);
        obs().reconnect();
    };
    box.test = run_obs_test;
    box.log = &Twitch::obs_debug();
    box.saved_text = "A password is saved, encrypted for your Windows account.";
    box.none_text = "No password is saved. (OBS asks for one unless \"Enable Authentication\" is off.)";
    box.passed_text = "Tested: OBS accepted the password.";
    box.fetch_text = "Take it from OBS";
    box.can_fetch = []{
        if (!obs_is_on_this_computer()){
            return false;
        }
        const ObsLocalConfig local = local_obs_config();
        return local.found && local.auth && !local.password.isEmpty() && local.password != obs_password();
    };
    box.fetch = []{
        const ObsLocalConfig local = local_obs_config();
        return local.found && local.auth ? local.password : QString();
    };
    box.live = [](bool& problem){
        const State state = obs().status().state;
        if (state == State::WRONG_PASSWORD){
            problem = true;
            return tr_ui("OBS says this password is wrong. Copy it again in OBS (Show Connect Info) and press Change.");
        }
        if (obs().connected()){
            return tr_ui("OBS is connected with it.");
        }
        return QString();
    };
    secret_box(parent, layout, std::move(box));
}


void add_twitch_token_box(QWidget* parent, QVBoxLayout* layout){
    SecretBox box;
    box.placeholder = "A Twitch token (oauth:...)";
    box.saved = []{ return !Twitch::twitch_token().empty(); };
    box.save = [](const QString& value){
        std::string error;
        Twitch::set_twitch_token(value.toStdString(), error);
        return QString::fromStdString(error);
    };
    box.forget = []{
        std::string error;
        Twitch::set_twitch_token(std::string(), error);
    };
    box.test = run_twitch_test;
    box.log = &Twitch::twitch_debug();
    box.saved_text = "A token is saved, encrypted for your Windows account.";
    box.none_text = "No token is saved: the chat is only read.";
    box.passed_text = "Tested: Twitch's chat works with this token.";
    box.live = [](bool& problem){
        switch (last_twitch_test()){
        case 1:
            return tr_ui("Tested: Twitch's chat works with this token.");
        case 0:
            problem = true;
            return tr_ui("The test failed with this token: Twitch does not accept it. Make sure you pasted the token itself (not the Client ID or the Client Secret), and press Change.");
        default:
            return tr_ui("Not tested yet: press Test.");
        }
    };
    secret_box(parent, layout, std::move(box));
}


QWidget* make_obs_panel(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* root = scrolling_page(parent, layout);
    QWidget* page = static_cast<QScrollArea*>(root)->widget();

    //  How it goes.
    QLabel* state = label(page, "ppAssistantTitle", QString());
    QLabel* details = label(page, "ppCardText", QString());
    QLabel* problem = label(page, "ppAssistantProblem", QString());
    layout->addWidget(state);
    layout->addWidget(details);
    layout->addWidget(problem);
    QHBoxLayout* actions = new QHBoxLayout();
    actions->setSpacing(8);
    QPushButton* start = button(page, "ppPrimary", QString());
    QPushButton* open = button(page, "ppSecondary", "Open OBS");
    QPushButton* again = button(page, "ppSecondary", "Connect again");
    actions->addWidget(start);
    actions->addWidget(open);
    actions->addWidget(again);
    //  What "Connect again" came to: green when connected, red with why not.
    QLabel* again_result = label(page, "ppAssistantSmall", QString());
    again_result->setVisible(false);
    actions->addWidget(again_result, 1);
    actions->addStretch(1);
    layout->addLayout(actions);

    QObject::connect(start, &QPushButton::clicked, page, [](bool){
        Connection& c = obs();
        const State s = c.status().state;
        if (s == State::LIVE || s == State::RECONNECTING || s == State::STARTING){
            c.stop_stream();
        }else{
            c.start_stream();
        }
    });
    QObject::connect(open, &QPushButton::clicked, page, [](bool){
        obs().open_obs();
    });
    QPointer<QLabel> again_ptr(again_result);
    std::shared_ptr<int> again_round = std::make_shared<int>(0);
    QObject::connect(again, &QPushButton::clicked, page, [again_ptr, again_round](bool){
        save_obs_settings();
        obs().reconnect();
        const int round = ++*again_round;
        again_ptr->setStyleSheet(QString());
        again_ptr->setText(tr_ui("Connecting to OBS..."));
        again_ptr->setVisible(true);
        //  Looked at four times a second until OBS answers or the login
        //  fails (the connection gives up after 8 seconds itself).
        std::shared_ptr<int> ticks = std::make_shared<int>(0);
        QTimer* watch = new QTimer(again_ptr);
        watch->setInterval(250);
        QObject::connect(watch, &QTimer::timeout, again_ptr, [again_ptr, again_round, round, ticks, watch]{
            if (!again_ptr || round != *again_round){
                watch->deleteLater();
                return;
            }
            const Status& s = obs().status();
            const bool failed = s.state == State::NO_OBS || s.state == State::NO_PASSWORD ||
                s.state == State::WRONG_PASSWORD || s.state == State::OFF;
            const bool too_long = ++*ticks > 48;
            if (!obs().connected() && !failed && !too_long){
                return;
            }
            watch->stop();
            watch->deleteLater();
            if (obs().connected()){
                again_ptr->setStyleSheet("color: #4caf50;");
                again_ptr->setText(QString(QChar(0x2713)) + " " + (s.obs_version.isEmpty()
                    ? tr_ui("Connected to OBS.")
                    : tr_ui("Connected to OBS %1.").arg(s.obs_version)));
            }else{
                again_ptr->setStyleSheet("color: #ff6b6b;");
                again_ptr->setText(QString(QChar(0x2717)) + " " + (s.error.isEmpty() ? state_text(s.state) : s.error));
            }
        });
        watch->start();
    });

    //  Lighter on the computer.
    section(page, layout, "Lighter on the computer");
    layout->addWidget(label(page, "ppCardText",
        "OBS costs the most when it encodes with the processor, at a large size or more than 30 pictures a second. "
        "Make OBS lighter sets the output to at most 720p and 30 fps (not while live), the overlay and the chat of "
        "AIPlaysAll to 15 fps, and says which encoder OBS uses. The OBS logo in the top bar opens and closes OBS, so "
        "it runs only when you stream; with Start OBS in the background (Settings below) it has no window."
    ));
    QHBoxLayout* lighter_row = new QHBoxLayout();
    lighter_row->setSpacing(8);
    QPushButton* lighter = button(page, "ppSecondary", "Make OBS lighter");
    lighter_row->addWidget(lighter);
    lighter_row->addStretch(1);
    layout->addLayout(lighter_row);
    QLabel* lighter_result = label(page, "ppAssistantSmall", QString());
    lighter_result->setVisible(false);
    lighter_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(lighter_result);
    QPointer<QLabel> lighter_result_ptr(lighter_result);
    QObject::connect(lighter, &QPushButton::clicked, page, [lighter_result_ptr](bool){
        if (lighter_result_ptr){
            lighter_result_ptr->setText(tr_ui("Asking OBS..."));
            lighter_result_ptr->setVisible(true);
        }
        obs().make_lighter([lighter_result_ptr](bool, const QStringList& lines){
            if (!lighter_result_ptr){
                return;
            }
            QStringList shown;
            for (const QString& line : lines){
                shown << QString(QChar(0x2022)) + " " + line;
            }
            lighter_result_ptr->setText(shown.join("\n"));
            lighter_result_ptr->setVisible(true);
        });
    });

    //  Everything in one click.
    section(page, layout, "Everything in one click");
    layout->addWidget(label(page, "ppCardText",
        "Prepare everything makes a scene \"AIPlaysAll\" in OBS with the picture of the game (the capture card, or "
        "the phone on the Raspberry Pi), the overlay of the Twitch stream on top and, when Chat in that scene is on, "
        "the chat of your channel on the right, each scaled to the canvas of OBS, and shows that scene. Click it "
        "again to put everything back in its place; your own sources in that scene stay. What goes in it is under "
        "Settings below. A capture card that a scene of OBS has already is used again, not opened twice. If OBS or "
        "AIPlaysAll shows the card black, Windows gives the card to one program at a time: then pick OBS Virtual "
        "Camera as the video in AIPlaysAll and start the Virtual Camera in OBS."
    ));
    QHBoxLayout* prepare_row = new QHBoxLayout();
    prepare_row->setSpacing(8);
    QPushButton* prepare = button(page, "ppPrimary", "Prepare everything");
    prepare_row->addWidget(prepare);
    prepare_row->addStretch(1);
    layout->addLayout(prepare_row);
    QLabel* prepare_result = label(page, "ppAssistantSmall", QString());
    prepare_result->setVisible(false);
    prepare_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(prepare_result);
    QPointer<QLabel> prepare_result_ptr(prepare_result);
    QPointer<QPushButton> prepare_ptr(prepare);
    QObject::connect(prepare, &QPushButton::clicked, page, [prepare_result_ptr, prepare_ptr](bool){
        save_obs_settings();
        if (prepare_ptr){
            prepare_ptr->setEnabled(false);
        }
        if (prepare_result_ptr){
            prepare_result_ptr->setText(tr_ui("Preparing the scene in OBS..."));
            prepare_result_ptr->setVisible(true);
        }
        obs().prepare_scene([prepare_result_ptr, prepare_ptr](bool ok, const QStringList& lines){
            if (prepare_ptr){
                prepare_ptr->setEnabled(true);
            }
            if (prepare_result_ptr){
                QStringList shown;
                for (const QString& line : lines){
                    shown << QString(QChar(0x2022)) + " " + line;
                }
                const QString head = ok ? tr_ui("Ready.") : tr_ui("Not everything worked:");
                prepare_result_ptr->setText(head + "\n" + shown.join("\n"));
                prepare_result_ptr->setVisible(true);
            }
        });
    });

    //  The password.
    section(page, layout, "Password of OBS's WebSocket server");
    add_obs_password_box(page, layout);

    //  The overlay.
    section(page, layout, "The overlay of the Twitch stream");
    layout->addWidget(label(page, "ppCardText",
        "While a program with a Twitch stream runs, AIPlaysAll shows the chat's vote and the detour with its "
        "timer on a page for a Browser source of OBS (600 x 300, a transparent background). Its port is in the "
        "panel Twitch."
    ));
    QLabel* address = label(page, "ppAssistantSmall", QString());
    address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(address);
    QHBoxLayout* overlay_row = new QHBoxLayout();
    overlay_row->setSpacing(8);
    QPushButton* add = button(page, "ppSecondary", "Add the overlay to OBS");
    QPushButton* copy = button(page, "ppSecondary", "Copy the address");
    QPushButton* sample = button(page, "ppSecondary", "Show a sample for 2 minutes");
    overlay_row->addWidget(add);
    overlay_row->addWidget(copy);
    overlay_row->addWidget(sample);
    overlay_row->addStretch(1);
    layout->addLayout(overlay_row);
    QLabel* overlay_result = label(page, "ppAssistantSmall", QString());
    overlay_result->setVisible(false);
    layout->addWidget(overlay_result);

    QPointer<QLabel> result_ptr(overlay_result);
    QObject::connect(add, &QPushButton::clicked, page, [result_ptr](bool){
        obs().add_browser_source(overlay_url(), 600, 300, [result_ptr](bool, const QString& text){
            if (result_ptr){
                result_ptr->setText(tr_ui(text));
                result_ptr->setVisible(true);
            }
        });
    });
    QObject::connect(copy, &QPushButton::clicked, page, [result_ptr](bool){
        QApplication::clipboard()->setText(overlay_url());
        if (result_ptr){
            result_ptr->setText(tr_ui("Copied."));
            result_ptr->setVisible(true);
        }
    });
    QObject::connect(sample, &QPushButton::clicked, page, [result_ptr](bool){
        const uint16_t port = Twitch::global_twitch_settings().OVERLAY_PORT;
        sample_server().reset();
        sample_server() = std::make_unique<Twitch::OverlayServer>(
            global_logger_tagged(), port == 0 ? Twitch::OVERLAY_PORT_DEFAULT : port,
            []{ return sample_status(); },
            []{ return std::string("{\"best\":[],\"worst\":[]}"); }
        );
        const int number = ++sample_number();
        QTimer::singleShot(120 * 1000, QCoreApplication::instance(), [number]{
            if (number == sample_number()){
                sample_server().reset();
            }
        });
        QDesktopServices::openUrl(QUrl(overlay_url()));
        if (result_ptr){
            result_ptr->setText(tr_ui("The sample is shown for 2 minutes (not while a program with a Twitch stream runs: it has the port then)."));
            result_ptr->setVisible(true);
        }
    });

    //  The phone.
    section(page, layout, "The phone (Raspberry Pi) in OBS");
    layout->addWidget(label(page, "ppCardText",
        "A phone has no capture card: AIPlaysAll passes the picture of the Raspberry Pi on to OBS as a Browser "
        "source, as big as the scene and under the overlay. No Window Capture: the window of AIPlaysAll may be "
        "covered. Start stream does this by itself (see Phone in OBS below). The sound of the phone comes along "
        "(Android 11 or newer, agent 0.4.0): OBS shows it as the source's own sound."
    ));
    QLabel* phone_address = label(page, "ppAssistantSmall", QString());
    phone_address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(phone_address);
    QLabel* phone_state = label(page, "ppAssistantSmall", QString());
    layout->addWidget(phone_state);
    QHBoxLayout* phone_row = new QHBoxLayout();
    phone_row->setSpacing(8);
    QPushButton* add_phone = button(page, "ppSecondary", "Add the phone to OBS");
    QPushButton* copy_phone = button(page, "ppSecondary", "Copy the address");
    QPushButton* view_phone = button(page, "ppSecondary", "Open in the browser");
    phone_row->addWidget(add_phone);
    phone_row->addWidget(copy_phone);
    phone_row->addWidget(view_phone);
    phone_row->addStretch(1);
    layout->addLayout(phone_row);
    QLabel* phone_result = label(page, "ppAssistantSmall", QString());
    phone_result->setVisible(false);
    layout->addWidget(phone_result);

    QPointer<QLabel> phone_result_ptr(phone_result);
    const auto show_phone_result = [phone_result_ptr](const QString& text){
        if (phone_result_ptr){
            phone_result_ptr->setText(text);
            phone_result_ptr->setVisible(true);
        }
    };
    QObject::connect(add_phone, &QPushButton::clicked, page, [show_phone_result](bool){
        obs().add_phone_source(false, [show_phone_result](bool, bool, const QString& text){
            show_phone_result(text);
        });
    });
    QObject::connect(copy_phone, &QPushButton::clicked, page, [show_phone_result](bool){
        QString error;
        if (!ensure_phone_feed(error)){
            show_phone_result(tr_ui("The picture of the phone cannot be served: %1").arg(error));
            return;
        }
        QApplication::clipboard()->setText(phone_url());
        show_phone_result(tr_ui("Copied."));
    });
    QObject::connect(view_phone, &QPushButton::clicked, page, [show_phone_result](bool){
        QString error;
        if (!ensure_phone_feed(error)){
            show_phone_result(tr_ui("The picture of the phone cannot be served: %1").arg(error));
            return;
        }
        //  (The browser of this computer: always 127.0.0.1.)
        QDesktopServices::openUrl(QUrl(PhoneFeed::server().page_url("127.0.0.1")));
    });

    //  The settings.
    section(page, layout, "Settings");
    ConfigWidget* options = ConfigWidget::make_from_option(obs_settings(), page);
    layout->addWidget(&options->widget());
    layout->addStretch(1);

    //  Kept, and used, when the panel is put away. The connection starts
    //  again only when "Connect to OBS", the computer or the port changed: a
    //  look at the panel does not drop a connection that works.
    const auto connection_settings = []{
        const ObsOption& o = obs_settings();
        return QString("%1|%2|%3").arg((bool)o.CONNECT).arg(QString::fromStdString(o.HOST)).arg((uint16_t)o.PORT);
    };
    const QString opened_with = connection_settings();
    QObject::connect(root, &QObject::destroyed, [opened_with, connection_settings]{
        save_obs_settings();
        const bool changed = connection_settings() != opened_with || !obs().connected();
        QTimer::singleShot(0, QCoreApplication::instance(), [changed]{
            if (changed){
                obs().reconnect();
                return;
            }
            //  (The port of the phone's picture may have changed.)
            if (obs_settings().PHONE_IN_OBS){
                QString error;
                ensure_phone_feed(error);
            }
        });
    });

    const auto refresh = [state, details, problem, start, open, address, phone_address, phone_state]{
        const Status& s = obs().status();
        QString head = state_text(s.state);
        if (s.state == State::LIVE || s.state == State::RECONNECTING){
            head += "  " + duration_text(s.live_ms);
        }
        state->setText(head);
        QStringList parts;
        if (s.state == State::LIVE || s.state == State::RECONNECTING){
            parts << tr_ui("%1 kb/s").arg((int)s.kbps);
            if (s.total_frames > 0){
                parts << tr_ui("%1 frames dropped (%2%)").arg(s.skipped_frames)
                    .arg(100.0 * (double)s.skipped_frames / (double)s.total_frames, 0, 'f', 1);
            }
        }
        if (s.recording){
            parts << tr_ui("recording");
        }
        if (!s.scene.isEmpty()){
            parts << tr_ui("scene: %1").arg(s.scene);
        }
        if (s.phone_lost){
            parts << tr_ui("the picture of the phone is gone");
        }
        if (!s.obs_version.isEmpty()){
            parts << "OBS " + s.obs_version;
        }
        details->setText(parts.join("  \u00b7  "));
        details->setVisible(!parts.isEmpty());
        problem->setText(tr_ui(s.error));
        problem->setVisible(!s.error.isEmpty());
        const bool live = s.state == State::LIVE || s.state == State::RECONNECTING || s.state == State::STARTING;
        start->setText(live ? tr_ui("Stop stream") : tr_ui("Start stream"));
        start->setEnabled(s.state != State::STOPPING && s.state != State::OFF);
        open->setVisible(!obs().connected());
        address->setText(overlay_url());
        const QString phone = phone_url();
        phone_address->setText(phone.isEmpty() ? tr_ui("OBS is on another computer, and this computer has no address in its network (or no phone is set up).") : phone);
        PhoneFeed::Server& feed = PhoneFeed::server();
        if (feed.shared()){
            phone_state->setText(tr_ui("Served by another AIPlaysAll window, on the same port: OBS gets the phone from there."));
        }else if (!feed.port_problem().isEmpty()){
            phone_state->setText(feed.port_problem());
        }else if (!feed.listening()){
            phone_state->setText(tr_ui("Not served yet: Add the phone to OBS, or Start stream, starts it."));
        }else if (feed.viewers() == 0){
            phone_state->setText(tr_ui("Nobody looks at the phone now."));
        }else{
            phone_state->setText(tr_ui("OBS looks at the phone (%1): %2").arg(feed.viewers()).arg(feed.status_text()));
        }
        if (feed.listeners() > 0){
            phone_state->setText(phone_state->text() + "  " + tr_ui("(with its sound)"));
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(500);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);

    QWidget* debug = debug_page(parent, Twitch::obs_debug(),
        "What happened with the connection to OBS, newest last. \"Test the connection\" connects once more, step by "
        "step (the computer, the port, the WebSocket server, the password, where OBS streams to), and says at the "
        "step that fails what to do about it. Copy puts the list on the clipboard, to send along with a question.",
        []{
            const Status& s = obs().status();
            std::string host = obs_settings().HOST;
            return tr_ui("Now: %1 (%2:%3)").arg(state_text(s.state))
                .arg(QString::fromStdString(host.empty() ? std::string("127.0.0.1") : host))
                .arg((uint16_t)obs_settings().PORT);
        },
        [](std::function<void(bool ok)> done){
            run_obs_test(std::move(done));
        }
    );
    return with_tabs(parent, root, debug, obs_steps_done(), make_obs_steps);
}


//  The stream without OBS: the key, its settings, and Start / Stop with how
//  it goes (AIPlaysAll_DirectStream.h).
void add_direct_stream_section(QWidget* page, QVBoxLayout* layout){
    section(page, layout, "Stream without OBS (experimental)");
    layout->addWidget(label(page, "ppCardText",
        "AIPlaysAll sends the game and its sound to Twitch itself, with the overlay of the chat's game and the "
        "chat as a column next to it, as \"Prepare everything\" sets up OBS: no OBS, which is lighter for the "
        "computer. The game is the capture card, or the phone of the Raspberry Pi. The stream key is on Twitch: "
        "Creator Dashboard > Settings > Stream > Primary Stream key. With \"Start stream without OBS\" on, the "
        "button Start stream of the top bar uses it."
    ));

    SecretBox box;
    box.placeholder = "The stream key of Twitch (live_...)";
    box.saved = []{ return !DirectStream::stream_key().isEmpty(); };
    box.save = [](const QString& value){
        QString error;
        DirectStream::set_stream_key(value, error);
        return error;
    };
    box.forget = []{
        QString error;
        DirectStream::set_stream_key(QString(), error);
    };
    box.test = DirectStream::test_connection;
    box.log = &DirectStream::direct_debug();
    box.saved_text = "A stream key is saved, encrypted for your Windows account.";
    box.none_text = "No stream key is saved.";
    box.passed_text = "Tested: Twitch's server takes the key.";
    secret_box(page, layout, std::move(box));

    ConfigWidget* options = ConfigWidget::make_from_option(DirectStream::direct_settings(), page);
    layout->addWidget(&options->widget());

    QPushButton* toggle = button(page, "ppPrimary", QString());
    QLabel* state = label(page, "ppAssistantSmall", QString());
    QLabel* problem = label(page, "ppAssistantProblem", QString());
    QHBoxLayout* row = new QHBoxLayout();
    row->setSpacing(8);
    row->addWidget(toggle);
    row->addWidget(state, 1);
    layout->addLayout(row);
    layout->addWidget(problem);

    const auto redraw = [toggle, state, problem]{
        const DirectStream::Status status = DirectStream::status();
        const bool on = DirectStream::running();
        const QString text = on ? tr_ui("Stop the stream") : tr_ui("Start the stream without OBS");
        if (toggle->text() != text){
            toggle->setText(text);
        }
        QStringList parts;
        parts << (status.state == DirectStream::State::LIVE
            ? tr_ui("Live %1").arg(duration_text(status.live_ms))
            : DirectStream::state_text(status.state));
        if (on){
            parts << tr_ui("%1 fps").arg(QString::number(status.fps, 'f', 0));
            parts << tr_ui("%1 kbps").arg(QString::number(status.kbps, 'f', 0));
            if (!status.encoder.isEmpty()){
                parts << tr_ui("H.264 on %1").arg(tr_ui(status.encoder));
            }
            if (status.phone){
                parts << (status.picture ? tr_ui("picture of the phone") : tr_ui("no picture of the phone"));
            }else{
                parts << (status.picture ? tr_ui("picture of the card") : tr_ui("no picture of the card"));
            }
            parts << (status.sound ? tr_ui("with sound") : tr_ui("no sound"));
            if (status.overlay){
                parts << tr_ui("overlay");
            }
            if (status.chat){
                parts << tr_ui("chat column");
            }
            if (status.late > 0){
                parts << tr_ui("%1 pictures late").arg(status.late);
            }
        }
        const QString line = parts.join(QString(" \u00b7 "));
        if (state->text() != line){
            state->setText(line);
        }
        const QString error = status.error.isEmpty() ? QString() : QString(QChar(0x2717)) + " " + status.error;
        if (problem->text() != error){
            problem->setText(error);
        }
        problem->setVisible(!error.isEmpty());
    };
    QObject::connect(toggle, &QPushButton::clicked, page, [problem, redraw](bool){
        if (DirectStream::running()){
            DirectStream::stop();
        }else{
            DirectStream::save_direct_settings();
            QString error;
            if (!DirectStream::start(error)){
                problem->setText(QString(QChar(0x2717)) + " " + tr_ui("The stream did not start: %1").arg(error));
                problem->setVisible(true);
                return;
            }
        }
        redraw();
    });
    redraw();
    QTimer* timer = new QTimer(page);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, page, redraw);
    timer->start();
    on_language_changed(page, redraw);
}


QWidget* make_twitch_panel(QWidget* parent){
    QVBoxLayout* layout = nullptr;
    QWidget* root = scrolling_page(parent, layout);
    QWidget* page = static_cast<QScrollArea*>(root)->widget();

    QLabel* state = label(page, "ppAssistantTitle", QString());
    layout->addWidget(state);
    layout->addWidget(label(page, "ppCardText",
        "Everything of the Twitch stream is here: with \"Let the chat deviate\" on (tab Settings), a program "
        "with an auto play (the AutoStory of FireRed and LeafGreen) reads the chat while it runs. "
        "OBS, the overlay and Start stream are in the panel OBS."
    ));
    QLabel* channel_link = label(page, "ppAssistantLink", QString(), true);
    channel_link->setOpenExternalLinks(true);
    layout->addWidget(channel_link);

    //  The settings.
    section(page, layout, "Settings");
    ConfigWidget* options = ConfigWidget::make_from_option(Twitch::global_twitch_settings(), page);
    layout->addWidget(&options->widget());

    //  The stream without OBS (AIPlaysAll_DirectStream.h).
    add_direct_stream_section(page, layout);
    layout->addStretch(1);

    QObject::connect(root, &QObject::destroyed, []{
        Twitch::save_global_twitch_settings();
        DirectStream::save_direct_settings();
    });

    const auto refresh = [state, channel_link]{
        const QString channel = QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().toLower();
        state->setText(channel.isEmpty() ? tr_ui("No channel set yet") : tr_ui("Channel: %1").arg(channel));
        channel_link->setVisible(!channel.isEmpty());
        if (!channel.isEmpty()){
            const QString url = "https://www.twitch.tv/" + QString::fromLatin1(QUrl::toPercentEncoding(channel));
            const QString text = "<a href=\"" + url + "\">" + tr_ui("Open the channel").toHtmlEscaped() + "</a> \u00b7 "
                "<a href=\"https://dashboard.twitch.tv/u/" + QString::fromLatin1(QUrl::toPercentEncoding(channel)) +
                "/stream-manager\">" + tr_ui("Stream manager").toHtmlEscaped() + "</a>";
            if (channel_link->text() != text){
                channel_link->setText(text);
            }
        }
    };
    refresh();
    QTimer* timer = new QTimer(page);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, page, refresh);
    timer->start();
    on_language_changed(page, refresh);

    QWidget* debug = debug_page(parent, Twitch::twitch_debug(),
        "What happened with Twitch's chat, newest last: the chat is read while a program with a Twitch stream runs, "
        "and its login, the messages of Twitch (NOTICE) and lost connections come here. \"Test the connection\" "
        "checks the token (whose it is, its scopes, how long it is valid), logs in to the chat and joins your "
        "channel, without saying anything in it. Copy puts the list on the clipboard.",
        []{
            const QString channel = QString::fromStdString((std::string)Twitch::global_twitch_settings().CHANNEL).trimmed().toLower();
            return channel.isEmpty() ? tr_ui("No channel set yet") : tr_ui("Channel: %1").arg(channel);
        },
        [](std::function<void(bool ok)> done){
            run_twitch_test(std::move(done));
        },
        [](QWidget* tab, QVBoxLayout* column){
            //  The chat test (ChatTest): a real chat, no game.
            column->addWidget(label(tab, "ppCardText", tr_ui(
                "Chat test: reads your chat for 10 minutes as a program with a Twitch stream does, without a game. "
                "Type !help, !detour <idea> and !1 in your chat (or let a friend do it) and watch this list and the "
                "overlay. A winner only runs its clock, for at most a minute. Nothing is pressed on a console."
            )));
            QHBoxLayout* row = new QHBoxLayout();
            row->setSpacing(8);
            QPushButton* toggle = button(tab, "ppSecondary", QString());
            QLabel* left = label(tab, "ppAssistantSmall", QString());
            row->addWidget(toggle);
            row->addWidget(left, 1);
            column->addLayout(row);
            const auto redraw = [toggle, left]{
                ChatTest& test = ChatTest::instance();
                const QString text = test.running() ? tr_ui("Stop the chat test") : tr_ui("Start the chat test");
                if (toggle->text() != text){
                    toggle->setText(text);
                }
                left->setText(test.running()
                    ? tr_ui("The chat test runs: %1 s left.").arg(test.seconds_left())
                    : QString());
            };
            QObject::connect(toggle, &QPushButton::clicked, tab, [redraw](bool){
                ChatTest& test = ChatTest::instance();
                if (test.running()){
                    test.stop("stopped with the button.");
                }else{
                    test.start();
                }
                redraw();
            });
            redraw();
            QTimer* clock = new QTimer(tab);
            clock->setInterval(1000);
            QObject::connect(clock, &QTimer::timeout, tab, redraw);
            clock->start();
            on_language_changed(tab, redraw);
        }
    );
    return with_tabs(parent, root, debug, twitch_steps_done(), make_twitch_steps);
}



}
}
}
