/*  AIPlaysAll Pi Card (an SD card for the Raspberry Pi of a phone: Raspberry Pi OS, and the agent installs itself)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PiCard.h.
 *
 */

#include <cmath>
#include <memory>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include "CommonFramework/GlobalAutoPaths.h"
#include "Assistant/Assistant_Service.h"
#include "Assistant/Assistant_Settings.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_PiCard.h"
#include "AIPlaysAll_OldSettings.h"

namespace PokemonAutomation{

//  Globals.cpp: the commit this build was made from ("" for a build by hand).
extern const std::string PROGRAM_COMMIT;

namespace AIPlaysAll{
namespace PiCard{

namespace{

const char* const IMAGE_URL = "https://downloads.raspberrypi.com/raspios_lite_arm64_latest";
const char* const IMAGER_PAGE = "https://www.raspberrypi.com/software/";
const char* const IMAGER_INSTALLER = "https://downloads.raspberrypi.com/imager/imager_latest.exe";
const char* const MARK = "aiplaysall/firstboot.sh";
const int CARD_WAIT_SECONDS = 180;      //  after the image is written: how long the boot partition is waited for

bool one_line(const QString& text){
    return !text.contains('\n') && !text.contains('\r');
}

bool write_file(const QString& path, const QString& text, QString& error){
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        error = path + ": " + file.errorString();
        return false;
    }
    const QByteArray bytes = text.toUtf8();
    if (file.write(bytes) != bytes.size()){
        error = path + ": " + file.errorString();
        return false;
    }
    file.close();
    return true;
}

QString random_hex(int bytes){
    QString out;
    for (int c = 0; c < bytes; c++){
        out += QString("%1").arg(QRandomGenerator::system()->bounded(256), 2, 16, QChar('0'));
    }
    return out;
}

}


QString problem(const Settings& settings){
    static const QRegularExpression HOSTNAME("^[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?$");
    static const QRegularExpression USER("^[a-z_][a-z0-9_-]{0,31}$");
    static const QRegularExpression COUNTRY("^[A-Z]{2}$");
    static const QRegularExpression TOKEN("^[A-Za-z0-9_-]{16,128}$");
    if (!HOSTNAME.match(settings.hostname).hasMatch()){
        return "The name of the Pi may only have small letters, digits and '-'.";
    }
    if (!USER.match(settings.user).hasMatch() || settings.user == "root"){
        return "The user may only have small letters, digits, '_' and '-', and cannot be root.";
    }
    if (settings.password.isEmpty() || !one_line(settings.password)){
        return "Choose a password for the user.";
    }
    if (!one_line(settings.wifi_name) || settings.wifi_name.toUtf8().size() > 32){
        return "The name of the Wi-Fi is too long.";
    }
    if (!settings.wifi_name.isEmpty() && !settings.wifi_password.isEmpty()
        && (settings.wifi_password.size() < 8 || settings.wifi_password.size() > 63 || !one_line(settings.wifi_password))){
        return "A Wi-Fi password has 8 to 63 characters.";
    }
    if (!COUNTRY.match(settings.country).hasMatch()){
        return "The country of the Wi-Fi is two letters, such as NL.";
    }
    if (!TOKEN.match(settings.token).hasMatch()){
        return "The token of the agent must be 16 or more letters and digits.";
    }
    static const QRegularExpression KEY("^[A-Za-z0-9_-]{1,300}$");
    if (!settings.claude_key.isEmpty() && !KEY.match(settings.claude_key).hasMatch()){
        return "The Claude API key of AIPlaysAll cannot be put on the card.";
    }
    return QString();
}

QString user_data(const Settings& settings){
    //  No password in here: firstboot.sh sets it from aiplaysall/settings, which it removes.
    return QString(
        "#cloud-config\n"
        "# Written by AIPlaysAll: the agent of the phone installs itself at the first start (aiplaysall/firstboot.sh).\n"
        "hostname: %1\n"
        "manage_etc_hosts: true\n"
        "users:\n"
        "  - name: %2\n"
        "    groups: users,adm,dialout,audio,netdev,video,plugdev,input,gpio,sudo\n"
        "    shell: /bin/bash\n"
        "    lock_passwd: false\n"
        "ssh_pwauth: true\n"
        "runcmd:\n"
        "  - [bash, /boot/firmware/%3]\n"
    ).arg(settings.hostname, settings.user, QString(MARK));
}

QString settings_file(const Settings& settings){
    //  One per line, read with "read -r" (never run): the password, the Wi-Fi, its password, the country, the token.
    return settings.password + "\n" + settings.wifi_name + "\n" + settings.wifi_password + "\n" + settings.country + "\n" + settings.token + "\n"
        + settings.claude_key + "\n";
}

QString firstboot_script(){
    return firstboot_script(QString::fromStdString(PROGRAM_COMMIT));
}

QString firstboot_script(const QString& commit){
    static const QRegularExpression COMMIT("^[0-9a-f]{40}$");
    //  Only 40 hex digits ever go into the script.
    const QString pinned = COMMIT.match(commit).hasMatch() ? commit : QString();
    return QString(
        "#!/bin/bash\n"
        "# AIPlaysAll: the first start of this Raspberry Pi (run once by cloud-init, as root).\n"
        "# It sets the password, the Wi-Fi and SSH, and installs the agent of the phone (Mobile/agent of AIPlaysAll).\n"
        "CARD=\"$(dirname \"$(readlink -f \"$0\")\")\"\n"
        "exec >>\"$CARD/install.log\" 2>&1\n"
        "echo \"== $(date) AIPlaysAll: first start ==\"\n"
        "U=\"$(getent passwd 1000 | cut -d: -f1)\"\n"
        "if [ -z \"$U\" ]; then echo \"There is no user: prepare the card again in AIPlaysAll.\"; exit 1; fi\n"
        "H=\"$(getent passwd \"$U\" | cut -d: -f6)\"\n"
        "G=\"$(id -gn \"$U\")\"\n"
        "PASSWORD=\"\"; WIFI=\"\"; WIFI_PASSWORD=\"\"; COUNTRY=\"\"; TOKEN=\"\"; CLAUDE_KEY=\"\"\n"
        "if [ -f \"$CARD/settings\" ]; then\n"
        "  { IFS= read -r PASSWORD; IFS= read -r WIFI; IFS= read -r WIFI_PASSWORD; IFS= read -r COUNTRY; IFS= read -r TOKEN; IFS= read -r CLAUDE_KEY; } < \"$CARD/settings\"\n"
        "  # Overwritten before it is removed: on the card (FAT) a removed file can be read back until it is overwritten.\n"
        "  shred -z -n 1 \"$CARD/settings\" 2>/dev/null || true\n"
        "  rm -f \"$CARD/settings\"\n"
        "  sync\n"
        "fi\n"
        "if [ -n \"$PASSWORD\" ]; then\n"
        "  printf '%s:%s\\n' \"$U\" \"$PASSWORD\" | chpasswd && echo \"The password of $U is set.\"\n"
        "fi\n"
        "if [ -n \"$COUNTRY\" ]; then raspi-config nonint do_wifi_country \"$COUNTRY\" || true; fi\n"
        "rfkill unblock wifi || true\n"
        "if [ -n \"$WIFI\" ]; then\n"
        "  for i in $(seq 1 30); do nmcli -t general status >/dev/null 2>&1 && break; sleep 2; done\n"
        "  nmcli connection delete aiplaysall-wifi >/dev/null 2>&1 || true\n"
        "  if [ -n \"$WIFI_PASSWORD\" ]; then\n"
        "    nmcli connection add type wifi ifname wlan0 con-name aiplaysall-wifi autoconnect yes ssid \"$WIFI\" wifi-sec.key-mgmt wpa-psk wifi-sec.psk \"$WIFI_PASSWORD\"\n"
        "  else\n"
        "    nmcli connection add type wifi ifname wlan0 con-name aiplaysall-wifi autoconnect yes ssid \"$WIFI\"\n"
        "  fi\n"
        "  nmcli connection up aiplaysall-wifi || true\n"
        "fi\n"
        "systemctl enable --now ssh && echo \"SSH is on.\"\n"
        "echo \"Waiting for the network...\"\n"
        "for i in $(seq 1 120); do getent hosts github.com >/dev/null && break; sleep 10; done\n"
        "# A Pi has no clock of its own: with a wrong date the certificate of GitHub is refused.  Wait until the time is set.\n"
        "echo \"Waiting for the clock ($(date))...\"\n"
        "timedatectl set-ntp true 2>/dev/null || true\n"
        "for i in $(seq 1 60); do [ \"$(timedatectl show -p NTPSynchronized --value 2>/dev/null)\" = \"yes\" ] && break; sleep 5; done\n"
        "echo \"The time is $(date).\"\n"
        "apt-get update && apt-get install -y git || { echo \"git could not be installed: is the Pi on the network?\"; exit 1; }\n"
        "if [ -n \"$TOKEN\" ]; then\n"
        "  install -d -m 700 -o \"$U\" -g \"$G\" \"$H/.aiplaysall-agent\"\n"
        "  ( umask 077; printf '%s\\n' \"$TOKEN\" > \"$H/.aiplaysall-agent/token\" )\n"
        "  chown \"$U:$G\" \"$H/.aiplaysall-agent/token\"\n"
        "  chmod 600 \"$H/.aiplaysall-agent/token\"\n"
        "fi\n"
        "if [ -n \"$CLAUDE_KEY\" ]; then\n"
        "  # The Claude API key of AIPlaysAll, for the chat with Claude of the bot on the Pi (Mobile/claude_chat.py).\n"
        "  sudo -u \"$U\" mkdir -p \"$H/.config/gamebot\" && chmod 700 \"$H/.config/gamebot\"\n"
        "  ( umask 077; printf '%s\\n' \"$CLAUDE_KEY\" > \"$H/.config/gamebot/anthropic_api_key\" )\n"
        "  chown \"$U:$G\" \"$H/.config/gamebot/anthropic_api_key\"\n"
        "  chmod 600 \"$H/.config/gamebot/anthropic_api_key\"\n"
        "  echo \"The Claude API key is put in ~/.config/gamebot.\"\n"
        "fi\n"
        "# The code goes to /opt/aiplaysall, owned by root: the user cannot change what root runs (the updates of the agent\n"
        "# run it too). The installer runs as root, for the user, so the user needs no sudo without a password.\n"
        "R=/opt/aiplaysall\n"
        "if [ ! -d \"$R/.git\" ]; then\n"
        "  for i in 1 2 3 4 5; do\n"
        "    git clone --depth 1 https://github.com/MajorLOL/AIPlaysAll \"$R\" && break\n"
        "    rm -rf \"$R\"; echo \"Download failed ($i of 5, $(date)): trying again in 30 seconds.\"; sleep 30\n"
        "  done\n"
        "  [ -d \"$R/.git\" ] || { echo \"AIPlaysAll could not be downloaded. Is the date right? $(date)\"; exit 1; }\n"
        "else\n"
        "  # The card was prepared again (only the settings): the newest agent and installer.\n"
        "  ( git -C \"$R\" fetch --depth 1 origin main && git -C \"$R\" checkout --detach --force FETCH_HEAD ) \\\n"
        "    || echo \"AIPlaysAll could not be updated: the one that is there is installed.\"\n"
        "fi\n"
        "# The code of the build of AIPlaysAll that prepared this card: exactly that commit (git checks the files against it).\n"
        "COMMIT=\"" + pinned + "\"\n"
        "if [ -n \"$COMMIT\" ]; then\n"
        "  if git -C \"$R\" fetch --depth 1 origin \"$COMMIT\" && git -C \"$R\" checkout --detach --force FETCH_HEAD \\\n"
        "      && [ \"$(git -C \"$R\" rev-parse HEAD)\" = \"$COMMIT\" ]; then\n"
        "    echo \"AIPlaysAll is at commit $COMMIT, the one of the program that prepared the card.\"\n"
        "  else\n"
        "    echo \"Commit $COMMIT could not be fetched: the newest main is installed.\"\n"
        "  fi\n"
        "fi\n"
        "# AIPLAYSALL_HIDE_TOKEN: the token is not written in install.log, which is on the card (AIPlaysAll has it already).\n"
        "cd \"$H\" && env AIPLAYSALL_USER=\"$U\" AIPLAYSALL_HIDE_TOKEN=1 bash \"$R/Mobile/agent/install-agent.sh\" </dev/null\n"
        "echo \"== $(date) AIPlaysAll: done ($?) ==\"\n"
    );
}

std::vector<ManualStep> manual_steps(const QString& hostname, const QString& user, const QString& token){
    const QString login = user + "@" + hostname + ".local";
    return {
        {"On this computer: write Raspberry Pi OS Lite (64-bit) to the SD card with Raspberry Pi Imager. In its settings, set "
         "the name %1, the user %2 with a password, your Wi-Fi and its country, and on the tab Services: Enable SSH with a "
         "password. Imager is at this address:",
         "https://www.raspberrypi.com/software/"},
        {"Put the card in the Pi (no Wi-Fi: plug it into the router with a network cable) and switch it on. Wait about two "
         "minutes, open PowerShell on this computer and log in to the Pi with this command. The first time, answer yes, then "
         "type the password. Every next command is run on the Pi.",
         "ssh " + login},
        {"The Pi has no clock of its own, and with a wrong date GitHub refuses it. Turn on the network time and check that "
         "'System clock synchronized' says yes (it says no: wait a minute and run it again).",
         "sudo timedatectl set-ntp true; timedatectl"},
        {"Fetch the newest lists of packages and install git.",
         "sudo apt-get update && sudo apt-get install -y git"},
        {"Download AIPlaysAll to the Pi (a copy that is there already is updated).",
         "if [ -d ~/AIPlaysAll ]; then git -C ~/AIPlaysAll pull --ff-only; else git clone --depth 1 https://github.com/MajorLOL/AIPlaysAll ~/AIPlaysAll; fi"},
        {"Give the agent the token of AIPlaysAll, so that only this AIPlaysAll can use the phone. Keep this command to yourself.",
         "install -d -m 700 ~/.aiplaysall-agent && (umask 077; echo " + token + " > ~/.aiplaysall-agent/token)"},
        {"Install the agent: adb and ffmpeg, the agent as a service that starts by itself, and the models of the Pokemon GO "
         "bot. This takes 5 to 15 minutes.",
         "bash ~/AIPlaysAll/Mobile/agent/install-agent.sh"},
        {"Plug the phone into the Pi with USB debugging on. 'Allow USB debugging?' comes up on the phone: tick 'Always allow "
         "from this computer' and tap Allow. Then check it: a line that ends in 'device' is a phone that works.",
         "adb devices"},
        {"Check that the agent runs: the line Active says 'active (running)'.",
         "systemctl status aiplaysall-agent --no-pager"},
        {"Done? Press 'The Pi is set up' below. AIPlaysAll fills in the address %1.local and the token, and tests the "
         "connection on the next page.",
         ""},
    };
}

QString new_token(){
    return random_hex(16);
}


QStringList find_boot_partitions(){
    QStringList out;
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()){
        if (!volume.isValid() || !volume.isReady() || volume.isReadOnly()){
            continue;
        }
        const QDir root(volume.rootPath());
        if (root.exists("cmdline.txt") && root.exists("config.txt")){
            out << volume.rootPath();
        }
    }
    return out;
}

bool write_boot_partition(const QString& root, const Settings& settings, QString& error){
    const QDir dir(root);
    if (!dir.exists("cmdline.txt") || !dir.exists("config.txt")){
        error = root + ": this is not the boot partition of a Raspberry Pi.";
        return false;
    }
    if (!dir.exists("aiplaysall") && !QDir(root).mkdir("aiplaysall")){
        error = root + ": the folder aiplaysall could not be made.";
        return false;
    }
    //  A new instance-id: cloud-init takes the card for a new Pi and runs user-data again (also on a card that started before).
    return write_file(dir.filePath("aiplaysall/firstboot.sh"), firstboot_script(), error)
        && write_file(dir.filePath("aiplaysall/settings"), settings_file(settings), error)
        && write_file(dir.filePath("meta-data"), "instance-id: aiplaysall-" + random_hex(8) + "\n", error)
        && write_file(dir.filePath("user-data"), user_data(settings), error);
}


std::vector<Disk> removable_disks(QString* error){
    std::vector<Disk> out;
    QProcess process;
#ifdef _WIN32
    //  USB, SD and MMC disks, never the one Windows starts from or lives on.
    process.start("powershell", {"-NoProfile", "-NonInteractive", "-Command",
        "Get-Disk | Where-Object { ($_.BusType -eq 'USB' -or $_.BusType -eq 'SD' -or $_.BusType -eq 'MMC') -and -not $_.IsBoot -and -not $_.IsSystem }"
        " | ForEach-Object { \"$($_.Number)`t$($_.FriendlyName)`t$($_.Size)\" }"});
#else
    process.start("lsblk", {"-d", "-b", "-n", "-P", "-o", "NAME,SIZE,RM,TRAN,MODEL,TYPE"});
#endif
    if (!process.waitForFinished(20000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0){
        if (error != nullptr){
            *error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
            if (error->isEmpty()){
                *error = process.errorString();
            }
        }
        return out;
    }
    const QStringList lines = QString::fromLocal8Bit(process.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
    for (const QString& raw : lines){
        const QString line = raw.trimmed();
#ifdef _WIN32
        const QStringList parts = line.split('\t');
        bool number_ok = false;
        const int number = parts.value(0).toInt(&number_ok);
        if (parts.size() < 3 || !number_ok){
            continue;
        }
        out.push_back(Disk{"\\\\.\\PhysicalDrive" + QString::number(number), parts[1].trimmed(), parts[2].toDouble() / 1e9});
#else
        static const QRegularExpression PAIR("(\\w+)=\"([^\"]*)\"");
        QHash<QString, QString> values;
        auto it = PAIR.globalMatch(line);
        while (it.hasNext()){
            const QRegularExpressionMatch match = it.next();
            values[match.captured(1)] = match.captured(2);
        }
        if (values.value("TYPE") != "disk" || (values.value("RM") != "1" && values.value("TRAN") != "usb" && values.value("TRAN") != "mmc")){
            continue;
        }
        out.push_back(Disk{"/dev/" + values.value("NAME"), values.value("MODEL").trimmed(), values.value("SIZE").toDouble() / 1e9});
#endif
    }
    return out;
}

namespace{

QSettings card_settings(){
    return QSettings(QString::fromStdString(settings_store("PiCard")), QSettings::IniFormat);
}

//  "C:\\...\\rpi-imager.exe",0 or a folder: the rpi-imager.exe that it points to (empty: none).
QString imager_in(const QString& text){
    QString path = text.trimmed();
    if (path.startsWith('"')){
        //  "C:\\...\\uninstall.exe" /S: the part in quotes.
        const int close = (int)path.indexOf('"', 1);
        path = close > 0 ? path.mid(1, close - 1) : path.mid(1);
    }else{
        //  C:\\...\\rpi-imager.exe,0: without the number of the icon.
        static const QRegularExpression ICON(",\\s*-?\\d+$");
        path.remove(ICON);
    }
    if (path.isEmpty()){
        return QString();
    }
    const QFileInfo info(path);
    if (info.isDir()){
        const QString exe = QDir(path).filePath("rpi-imager.exe");
        return QFileInfo::exists(exe) ? QDir::toNativeSeparators(exe) : QString();
    }
    if (info.isFile() && info.fileName().compare("rpi-imager.exe", Qt::CaseInsensitive) == 0){
        return QDir::toNativeSeparators(info.absoluteFilePath());
    }
    if (info.isFile()){
        const QString exe = info.dir().filePath("rpi-imager.exe");
        return QFileInfo::exists(exe) ? QDir::toNativeSeparators(exe) : QString();
    }
    return QString();
}

}


QString imager_path(){
    //  The one that the person showed us before.
    const QString chosen = card_settings().value("imager").toString();
    if (!chosen.isEmpty() && QFileInfo(chosen).isFile()){
        return chosen;
    }
#ifdef _WIN32
    //  Where its installers put it (Imager 1 and 2, for all users or for one).
    for (const char* variable : {"ProgramFiles", "ProgramW6432", "ProgramFiles(x86)", "LOCALAPPDATA"}){
        const QString base = qEnvironmentVariable(variable);
        if (base.isEmpty()){
            continue;
        }
        for (const char* folder : {"Raspberry Pi Imager", "Raspberry Pi Ltd/Imager", "Raspberry Pi Ltd/Raspberry Pi Imager",
                                   "Programs/Raspberry Pi Imager", "Programs/Raspberry Pi Ltd/Imager"}){
            const QString found = imager_in(QDir(base).filePath(folder));
            if (!found.isEmpty()){
                return found;
            }
        }
    }
    //  What Windows knows of it: the list of installed programs and the App Paths.
    for (const char* root : {"HKEY_LOCAL_MACHINE", "HKEY_CURRENT_USER"}){
        for (const char* key : {"\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
                                "\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall"}){
            QSettings list(QString(root) + key, QSettings::Registry64Format);
            for (const QString& program : list.childGroups()){
                list.beginGroup(program);
                const bool imager = list.value("DisplayName").toString().contains("Raspberry Pi Imager", Qt::CaseInsensitive);
                const QString location = list.value("InstallLocation").toString();
                const QString icon = list.value("DisplayIcon").toString();
                const QString uninstall = list.value("UninstallString").toString();
                list.endGroup();
                if (!imager){
                    continue;
                }
                for (const QString& place : {location, icon, uninstall}){
                    const QString found = imager_in(place);
                    if (!found.isEmpty()){
                        return found;
                    }
                }
            }
        }
        QSettings app(QString(root) + "\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\rpi-imager.exe", QSettings::Registry64Format);
        const QString found = imager_in(app.value("Default").toString());
        if (!found.isEmpty()){
            return found;
        }
    }
#endif
    return QStandardPaths::findExecutable("rpi-imager");
}

void remember_imager(const QString& path){
    QSettings settings = card_settings();
    settings.setValue("imager", QDir::toNativeSeparators(path));
}


QString imager_script(const QString& imager, const QString& url, const QString& device, const QString& log){
    auto quote = [](const QString& text){ return "'" + QString(text).replace("'", "''") + "'"; };
    return QString(
        "# AIPlaysAll: Raspberry Pi Imager writes the SD card; what its console shows goes to a file every second.\r\n"
        "$log = %1\r\n"
        "try {\r\n"
        "  $p = Start-Process -FilePath %2 -ArgumentList '--cli', '--disable-eject', %3, %4 -NoNewWindow -PassThru -ErrorAction Stop\r\n"
        "} catch {\r\n"
        "  Set-Content -Path $log -Value $_.Exception.Message -Encoding UTF8\r\n"
        "  exit 1\r\n"
        "}\r\n"
        "$null = $p.Handle\r\n"
        "$ui = $Host.UI.RawUI\r\n"
        "function Save-Screen {\r\n"
        "  try {\r\n"
        "    $y = $ui.CursorPosition.Y\r\n"
        "    $top = [Math]::Max(0, $y - 8)\r\n"
        "    $rect = New-Object System.Management.Automation.Host.Rectangle 0, $top, ($ui.BufferSize.Width - 1), $y\r\n"
        "    $cells = $ui.GetBufferContents($rect)\r\n"
        "    $lines = @()\r\n"
        "    for ($r = 0; $r -le $cells.GetUpperBound(0); $r++) {\r\n"
        "      $b = New-Object System.Text.StringBuilder\r\n"
        "      for ($c = 0; $c -le $cells.GetUpperBound(1); $c++) {\r\n"
        "        $cell = $cells.GetValue($r, $c)\r\n"
        "        [void]$b.Append($cell.Character)\r\n"
        "      }\r\n"
        "      $lines += $b.ToString().TrimEnd()\r\n"
        "    }\r\n"
        "    Set-Content -Path $log -Value $lines -Encoding UTF8\r\n"
        "  } catch {}\r\n"
        "}\r\n"
        "while (-not $p.HasExited) {\r\n"
        "  Start-Sleep -Milliseconds 800\r\n"
        "  Save-Screen\r\n"
        "}\r\n"
        "$p.WaitForExit()\r\n"
        "Save-Screen\r\n"
        "# The exit code of Imager, for AIPlaysAll: conhost, which this script runs in, does not pass it on.\r\n"
        "Set-Content -Path ($log + '.exit') -Value $p.ExitCode -Encoding ASCII\r\n"
        "# The card comes back by itself: Windows looks at the disks again, and the boot partition (the first) gets a drive letter\r\n"
        "# when it has none.  AIPlaysAll then writes its settings there; without a letter it asks to take the card out and in.\r\n"
        "if ($p.ExitCode -eq 0 -and %4 -match 'PhysicalDrive(\\d+)$') {\r\n"
        "  $n = [int]$Matches[1]\r\n"
        "  for ($i = 0; $i -lt 15; $i++) {\r\n"
        "    try {\r\n"
        "      Update-HostStorageCache -ErrorAction SilentlyContinue\r\n"
        "      if ((Get-Disk -Number $n -ErrorAction Stop).IsOffline) { Set-Disk -Number $n -IsOffline $false -ErrorAction SilentlyContinue }\r\n"
        "      $parts = @(Get-Partition -DiskNumber $n -ErrorAction Stop)\r\n"
        "      # The Linux partition: Windows cannot read it and offers to format it.  It gets no drive letter, so it does not ask.\r\n"
        "      foreach ($other in ($parts | Where-Object { $_.PartitionNumber -ne 1 -and $_.DriveLetter -and [int][char]$_.DriveLetter -ne 0 })) {\r\n"
        "        Remove-PartitionAccessPath -DiskNumber $n -PartitionNumber $other.PartitionNumber -AccessPath ($other.DriveLetter + ':\\') -ErrorAction SilentlyContinue\r\n"
        "      }\r\n"
        "      $part = $parts | Where-Object { $_.PartitionNumber -eq 1 }\r\n"
        "      if ($part) {\r\n"
        "        if (-not $part.DriveLetter -or [int][char]$part.DriveLetter -eq 0) { $part | Add-PartitionAccessPath -AssignDriveLetter -ErrorAction Stop }\r\n"
        "        break\r\n"
        "      }\r\n"
        "    } catch {}\r\n"
        "    Start-Sleep -Seconds 2\r\n"
        "  }\r\n"
        "}\r\n"
        "exit $p.ExitCode\r\n"
    ).arg(quote(log), quote(imager), quote(url), quote(device));
}

QString claude_key(){
    if (Assistant::Service* service = Assistant::Service::instance()){
        return service->secrets().get(Assistant::Secret::CLAUDE_API_KEY).trimmed();
    }
    const Assistant::SecretStore secrets(QString::fromStdString(SETTINGS_PATH()) + "AIPlaysAll-Assistant-Keys.json");
    return secrets.get(Assistant::Secret::CLAUDE_API_KEY).trimmed();
}
bool claude_key_unreadable(){
    if (Assistant::Service* service = Assistant::Service::instance()){
        return service->secrets().unreadable(Assistant::Secret::CLAUDE_API_KEY);
    }
    const Assistant::SecretStore secrets(QString::fromStdString(SETTINGS_PATH()) + "AIPlaysAll-Assistant-Keys.json");
    return secrets.unreadable(Assistant::Secret::CLAUDE_API_KEY);
}
bool save_claude_key(const QString& key, QString& error){
    if (Assistant::Service* service = Assistant::Service::instance()){
        return service->secrets().set(Assistant::Secret::CLAUDE_API_KEY, key, error);
    }
    Assistant::SecretStore secrets(QString::fromStdString(SETTINGS_PATH()) + "AIPlaysAll-Assistant-Keys.json");
    return secrets.set(Assistant::Secret::CLAUDE_API_KEY, key, error);
}

bool imager_progress(const QString& output, QString& step, int& percent){
    //  The last piece that has a percent in it (the bar is drawn again and again with \r).
    static const QRegularExpression PERCENT("(\\d{1,3})(?:\\.\\d+)?\\s*%");
    const QStringList pieces = output.split(QRegularExpression("[\\r\\n]"), Qt::SkipEmptyParts);
    for (qsizetype c = pieces.size() - 1; c >= 0; c--){
        const QRegularExpressionMatch match = PERCENT.match(pieces[c]);
        if (!match.hasMatch()){
            continue;
        }
        const int value = match.captured(1).toInt();
        if (value < 0 || value > 100){
            continue;
        }
        const QString line = pieces[c].toLower();
        step = line.contains("verif") ? "verify" : line.contains("writ") ? "write" : line.contains("download") ? "download" : QString();
        percent = value;
        return true;
    }
    return false;
}

//  The bar of a step. While its percent is not known yet (range 0 to 0) it
//  shows a short piece that goes from left to right, in the look of the
//  setup; Qt's own busy bar under a style sheet is a row of loose blocks.
class StepBar : public QProgressBar{
public:
    explicit StepBar(QWidget* parent)
        : QProgressBar(parent)
    {
        m_clock.start();
        m_tick.setInterval(33);
        connect(&m_tick, &QTimer::timeout, this, [this]{
            if (isVisible() && busy()){
                update();
            }
        });
        m_tick.start();
    }

protected:
    virtual void paintEvent(QPaintEvent* event) override{
        if (!busy()){
            QProgressBar::paintEvent(event);
            return;
        }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF track = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const double r = std::min(6.0, track.height() / 2);
        p.setPen(QPen(QColor(255, 255, 255, 80), 1));
        p.setBrush(QColor(24, 24, 28, 235));
        p.drawRoundedRect(track, r, r);
        //  A piece a quarter of the width, 1.6 s from one end to the other, softly in and out.
        const double t = std::fmod((double)m_clock.elapsed() / 1600.0, 1.0);
        const double eased = t < 0.5 ? 2 * t * t : 1 - std::pow(-2 * t + 2, 2) / 2;
        const double w = track.width() * 0.25;
        const double x = track.left() - w + (track.width() + w) * eased;
        QPainterPath clip;
        clip.addRoundedRect(track.adjusted(1, 1, -1, -1), r, r);
        p.setClipPath(clip);
        p.setPen(Qt::NoPen);
        QLinearGradient fill(x, 0, x + w, 0);
        fill.setColorAt(0, QColor(76, 141, 255, 0));
        fill.setColorAt(0.35, QColor(76, 141, 255));
        fill.setColorAt(0.65, QColor(76, 141, 255));
        fill.setColorAt(1, QColor(76, 141, 255, 0));
        p.setBrush(fill);
        p.drawRect(QRectF(x, track.top(), w, track.height()));
    }

private:
    bool busy() const{
        return minimum() == 0 && maximum() == 0;
    }

    QElapsedTimer m_clock;
    QTimer m_tick;
};

QString time_left(int percent, double seconds){
    if (percent < 3 || percent >= 100 || seconds < 10){
        return QString();
    }
    const double left = seconds * (100 - percent) / percent;
    if (left < 60){
        return tr_ui("less than a minute left");
    }
    return tr_ui("about %1 min left").arg((int)std::ceil(left / 60));
}


namespace{

QString what_disk(const Disk& disk){
    return QString("%1 (%2 GB)").arg(disk.name.isEmpty() ? disk.device : disk.name).arg(disk.gigabytes, 0, 'f', 1);
}

//  The card: the fields, the drive, Run, and what is going on.
class Panel : public QWidget{
public:
    Panel(QWidget* parent, const QString& token, const std::function<void(const QString&, const QString&)>& done)
        : QWidget(parent)
        , m_token(token)
        , m_claude_key(claude_key())
        , m_done(done)
    {
        setObjectName("pi-card-panel");
        setStyleSheet(QString(
            "QWidget#pi-card-panel{background: transparent;}"
            "QScrollArea, QWidget#pi-card-manual{background: transparent; border: none;}"
            "QLineEdit[readOnly=\"true\"]{background: rgba(10,10,12,235); border-color: rgba(255,255,255,50); font-family: Consolas, 'Courier New', monospace;}"
            "QPushButton#pi-card-manual-done{background: #4C8DFF; color: black; border-color: #4C8DFF; font-weight: 600;}"
            "QLabel, QCheckBox{color: white; background: transparent;}"
            //  Nearly opaque: the drawings of the background do not run through the text.
            "QLineEdit, QComboBox{background: rgba(24,24,28,235); color: white; border: 2px solid rgba(255,255,255,80);"
            " border-radius: 10px; padding: 2px 10px;}"
            "QLineEdit:focus, QComboBox:focus{border-color: #4C8DFF;}"
            "QComboBox QAbstractItemView{background: #1d1d1d; color: white; selection-background-color: #4C8DFF;}"
            "QPushButton{background: rgba(38,38,44,235); color: white; border: 2px solid rgba(255,255,255,90); border-radius: 10px; padding: 4px 16px;}"
            "QPushButton:disabled{color: rgba(255,255,255,90); border-color: rgba(255,255,255,40);}"
            "QPushButton#pi-card-run{background: #4C8DFF; color: black; border-color: #4C8DFF; font-weight: 600;}"
            "QPushButton#pi-card-run:disabled{background: rgba(76,141,255,90);}"
            "QProgressBar{background: rgba(24,24,28,235); border: 1px solid rgba(255,255,255,80); border-radius: 6px; color: white; text-align: center;}"
            "QProgressBar::chunk{background: #4C8DFF; border-radius: 5px;}"
        ));
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        QFormLayout* form = new QFormLayout();
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        //  How the Pi is made ready: AIPlaysAll writes the card (and the Pi does the rest itself), or the commands by hand.
        m_mode = new QComboBox(this);
        m_mode->setObjectName("pi-card-mode");
        m_mode->addItem(tr_ui("Automatic: AIPlaysAll writes the SD card"));
        m_mode->addItem(tr_ui("By hand: I run the commands myself"));
        form->addRow(tr_ui("How"), m_mode);
        m_hostname = add_field(form, tr_ui("Name of the Raspberry Pi"), "aiplaysall");
        m_user = add_field(form, tr_ui("User"), "aiplaysall");
        m_password = add_field(form, tr_ui("Password"), "");
        m_password->setEchoMode(QLineEdit::Password);
        m_wifi = add_field(form, tr_ui("Wi-Fi name"), "");
        m_wifi->setPlaceholderText(tr_ui("Empty: a network cable"));
        m_wifi_password = add_field(form, tr_ui("Wi-Fi password"), "");
        m_wifi_password->setEchoMode(QLineEdit::Password);
        m_country = add_field(form, tr_ui("Country of the Wi-Fi"), "NL");
        m_country->setMaxLength(2);

        QHBoxLayout* disk_row = new QHBoxLayout();
        m_disks = new QComboBox(this);
        disk_row->addWidget(m_disks, 1);
        QPushButton* refresh = new QPushButton(tr_ui("Look again"), this);
        disk_row->addWidget(refresh);
        form->addRow(tr_ui("SD card"), disk_row);
        m_disk_row = disk_row;
        layout->addLayout(form);

        //  The Claude API key: said whether there is one, and given along only when it is ticked.
        m_give_key = new QCheckBox(this);
        if (m_claude_key.isEmpty()){
            //  None yet (or one that cannot be read here): it can be typed here, and AIPlaysAll keeps it too.
            m_give_key->setText(claude_key_unreadable()
                ? tr_ui("A Claude API key is saved in AIPlaysAll but cannot be read on this computer: type it here to give it to the Pi")
                : tr_ui("No Claude API key is set in AIPlaysAll yet: type one here to give it to the Pi (AIPlaysAll keeps it too)"));
            m_give_key->setChecked(false);
            m_key_field = new QLineEdit(this);
            m_key_field->setEchoMode(QLineEdit::Password);
            m_key_field->setPlaceholderText(tr_ui("Claude API key (sk-ant-...), optional"));
            connect(m_key_field, &QLineEdit::textEdited, this, [this](const QString& text){
                m_give_key->setChecked(!text.trimmed().isEmpty());
            });
            //  AIPlaysAll keeps a typed key at once (its Claude panel uses it too), also when the
            //  card is not made now or the key is not given to the Pi.
            connect(m_key_field, &QLineEdit::editingFinished, this, [this]{
                keep_typed_key();
            });
            form->addRow(tr_ui("Claude API key"), m_key_field);
        }else{
            m_give_key->setText(tr_ui("Give the Claude API key of AIPlaysAll to the Pi (for the chat with Claude of the bot there)"));
            m_give_key->setChecked(true);
        }
        layout->addWidget(m_give_key);
        m_only_settings = new QCheckBox(tr_ui("Raspberry Pi OS is on the card already: only add the settings"), this);
        layout->addWidget(m_only_settings);

        QHBoxLayout* run_row = new QHBoxLayout();
        m_run = new QPushButton(tr_ui("Run"), this);
        m_run->setObjectName("pi-card-run");
        run_row->addWidget(m_run);
        m_bar = new StepBar(this);
        m_bar->setRange(0, 0);
        m_bar->setTextVisible(true);
        m_bar->hide();
        run_row->addWidget(m_bar, 1);
        layout->addLayout(run_row);
        //  By hand: the steps, each with its command and a button that copies it, and "The Pi is set up".
        m_manual_scroll = new QScrollArea(this);
        m_manual_scroll->setWidgetResizable(true);
        m_manual_scroll->setFrameShape(QFrame::NoFrame);
        m_manual_scroll->viewport()->setAutoFillBackground(false);
        m_manual = new QWidget();
        m_manual->setObjectName("pi-card-manual");
        m_manual->setAutoFillBackground(false);
        m_manual_layout = new QVBoxLayout(m_manual);
        m_manual_layout->setContentsMargins(0, 0, 12, 0);
        m_manual_scroll->setWidget(m_manual);
        layout->addWidget(m_manual_scroll, 1);
        m_manual_done = new QPushButton(tr_ui("The Pi is set up"), this);
        m_manual_done->setObjectName("pi-card-manual-done");
        QHBoxLayout* done_row = new QHBoxLayout();
        done_row->addWidget(m_manual_done);
        done_row->addStretch(1);
        layout->addLayout(done_row);

        m_status = new QLabel(this);
        m_status->setWordWrap(true);
        m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(m_status);
        m_stretch = new QWidget(this);
        m_stretch->setAttribute(Qt::WA_TransparentForMouseEvents);
        layout->addWidget(m_stretch, 1);
        m_form = form;

        connect(refresh, &QPushButton::clicked, this, [this]{ fill_disks(); });
        connect(m_only_settings, &QCheckBox::toggled, this, [this](bool on){ m_disks->setEnabled(!on); });
        connect(m_run, &QPushButton::clicked, this, [this]{ run(); });
        m_confirm_timer.setSingleShot(true);
        connect(&m_confirm_timer, &QTimer::timeout, this, [this]{ reset_confirm(); });
        connect(m_disks, &QComboBox::currentIndexChanged, this, [this]{ reset_confirm(); });
        connect(m_only_settings, &QCheckBox::toggled, this, [this]{ reset_confirm(); });
        connect(&m_timer, &QTimer::timeout, this, [this]{ look_for_card(); });
        connect(&m_watch, &QTimer::timeout, this, [this]{ watch(); });
        fill_disks();
        connect(m_manual_done, &QPushButton::clicked, this, [this]{ manual_done(); });
        connect(m_hostname, &QLineEdit::textChanged, this, [this]{ fill_manual(); });
        connect(m_user, &QLineEdit::textChanged, this, [this]{ fill_manual(); });
        m_mode->setCurrentIndex(card_settings().value("manual").toBool() ? 1 : 0);
        connect(m_mode, &QComboBox::currentIndexChanged, this, [this](int index){
            card_settings().setValue("manual", index == 1);
            show_mode();
        });
        show_mode();
    }
    ~Panel() override{
        m_timer.stop();
        m_watch.stop();
        if (m_download != nullptr){
            m_download->disconnect();
            m_download->abort();
        }
        if (m_process != nullptr){
            m_process->disconnect();
        }
    }

    bool busy() const{
        return m_process != nullptr || m_download != nullptr || m_timer.isActive();
    }
    bool manual() const{
        return m_mode->currentIndex() == 1;
    }

private:
    //  The card or the steps by hand: only what belongs to the one that is chosen is shown.
    void show_mode(){
        const bool by_hand = manual();
        m_mode->setEnabled(!busy());
        for (QWidget* field : {(QWidget*)m_password, (QWidget*)m_wifi, (QWidget*)m_wifi_password, (QWidget*)m_country, (QWidget*)m_key_field}){
            if (field != nullptr){
                m_form->setRowVisible(field, !by_hand);
            }
        }
        m_form->setRowVisible(m_disk_row, !by_hand);
        m_give_key->setVisible(!by_hand);
        m_only_settings->setVisible(!by_hand);
        m_run->setVisible(!by_hand);
        m_bar->setVisible(!by_hand && busy());
        m_manual_scroll->setVisible(by_hand);
        m_manual_done->setVisible(by_hand);
        m_stretch->setVisible(!by_hand);
        say(QString());
        if (by_hand){
            fill_manual();
        }
    }
    //  The token of the steps by hand: the one that is filled in already, or one made now that stays.
    QString manual_token(){
        if (m_token.trimmed().isEmpty()){
            m_token = new_token();
        }
        return m_token.trimmed();
    }
    static QString with_names(QString text, const QString& hostname, const QString& user){
        return text.replace("%1", hostname).replace("%2", user);
    }
    void fill_manual(){
        if (!manual()){
            return;
        }
        while (QLayoutItem* item = m_manual_layout->takeAt(0)){
            if (QWidget* widget = item->widget()){
                widget->deleteLater();
            }
            delete item;
        }
        const QString hostname = m_hostname->text().trimmed().toLower();
        const QString user = m_user->text().trimmed();
        int number = 1;
        for (const ManualStep& step : manual_steps(hostname, user, manual_token())){
            QLabel* text = new QLabel(QString::number(number++) + ".  " + with_names(tr_ui(step.text), hostname, user), m_manual);
            text->setWordWrap(true);
            text->setTextInteractionFlags(Qt::TextSelectableByMouse);
            m_manual_layout->addWidget(text);
            //  Shown now: a layout shows a new child only at the next turn of the event loop.
            text->show();
            if (step.command.isEmpty()){
                continue;
            }
            QWidget* row = new QWidget(m_manual);
            QHBoxLayout* row_layout = new QHBoxLayout(row);
            row_layout->setContentsMargins(0, 0, 0, 8);
            QLineEdit* command = new QLineEdit(step.command, row);
            command->setReadOnly(true);
            command->setCursorPosition(0);
            row_layout->addWidget(command, 1);
            QPushButton* copy = new QPushButton(tr_ui("Copy"), row);
            copy->setObjectName("pi-card-copy");
            const QString text_of_command = step.command;
            connect(copy, &QPushButton::clicked, this, [this, text_of_command]{
                QGuiApplication::clipboard()->setText(text_of_command);
                say(tr_ui("Copied. Paste it in PowerShell with a right click, and press Enter."));
            });
            row_layout->addWidget(copy);
            m_manual_layout->addWidget(row);
            row->show();
        }
        m_manual_layout->addStretch(1);
    }
    void manual_done(){
        Settings check;
        check.hostname = m_hostname->text().trimmed().toLower();
        check.user = m_user->text().trimmed();
        check.password = "-";
        check.token = manual_token();
        const QString wrong = problem(check);
        if (!wrong.isEmpty()){
            say(tr_ui(wrong), true);
            return;
        }
        if (m_done){
            m_done(check.hostname + ".local", check.token);
        }
        say(tr_ui("The address and the token are filled in. On the next page, test the connection."));
    }
    QLineEdit* add_field(QFormLayout* form, const QString& label, const QString& text){
        QLineEdit* field = new QLineEdit(text, this);
        form->addRow(label, field);
        return field;
    }
    QString title() const{
        return tr_ui("Prepare an SD card");
    }
    void set_busy(bool on){
        m_bar->setVisible(on);
        m_run->setEnabled(!on);
        m_mode->setEnabled(!on);
        if (!on){
            m_watch.stop();
        }
    }
    void say(const QString& text, bool bad = false){
        m_status->setStyleSheet(bad ? "color: #ff7e72;" : "");
        m_status->setText(text);
    }
    //  A step that is going on: the bar (empty: its percent is not known), the time it has taken, the time it may still take.
    void begin_step(const QString& text){
        m_step_text = text;
        m_step_clock.start();
        m_percent = -1;
        m_raw_step.clear();
        m_percent_step.clear();
        m_percent_from = 0;
        m_bar->setRange(0, 0);
        m_bar->setFormat(QString());
        show_step();
        m_watch.start(1000);
    }
    void show_step(){
        const double seconds = (double)m_step_clock.elapsed() / 1000.0;
        const int whole = (int)seconds;
        QString line = m_step_text + "  " + QString("%1:%2").arg(whole / 60).arg(whole % 60, 2, 10, QChar('0'));
        if (m_percent >= 0){
            const QString left = time_left(m_percent, seconds - m_percent_from);
            m_bar->setRange(0, 100);
            m_bar->setValue(m_percent);
            m_bar->setFormat(m_percent_step.isEmpty() ? QString("%p %") : m_percent_step + "  %p %");
            if (!left.isEmpty()){
                line += "  -  " + left;
            }
        }
        say(line);
    }
    //  Every second: what Imager wrote last (its log, or its output here), and the clock.
    void watch(){
        QString output;
        if (!m_log.isEmpty()){
            QFile file(m_log);
            if (file.open(QIODevice::ReadOnly)){
                const qint64 size = file.size();
                if (size > 8192 && !file.seek(size - 8192)){
                    file.close();
                }
                QByteArray bytes = file.isOpen() ? file.readAll() : QByteArray();
                //  Windows PowerShell writes what it redirects as UTF-16.
                const bool utf16 = bytes.count('\0') > bytes.size() / 4;
                if (utf16){
                    if (bytes.startsWith("\xff\xfe")){
                        bytes.remove(0, 2);
                    }
                    if (size > 8192 && (size - 8192) % 2 != 0){
                        bytes.remove(0, 1);
                    }
                    output = QString::fromUtf16(reinterpret_cast<const char16_t*>(bytes.constData()), bytes.size() / 2);
                }else{
                    output = bytes.startsWith("\xef\xbb\xbf") ? QString::fromUtf8(bytes.mid(3)) : QString::fromUtf8(bytes);
                }
            }
        }else{
            output = m_output.right(8192);
        }
        QString step;
        int percent = 0;
        if (imager_progress(output, step, percent)){
            if (m_percent < 0 || step != m_raw_step || percent < m_percent){
                //  A new step (the download, the writing, the check): its time starts now.
                m_raw_step = step;
                m_percent_step = step == "download" ? tr_ui("Downloading") : step == "write" ? tr_ui("Writing") : step == "verify" ? tr_ui("Checking") : QString();
                m_percent_from = (double)m_step_clock.elapsed() / 1000.0;
            }
            m_percent = percent;
        }
        show_step();
    }

    void fill_disks(){
        m_disks->clear();
        QString error;
        m_disk_list = removable_disks(&error);
        for (const Disk& disk : m_disk_list){
            m_disks->addItem(what_disk(disk));
        }
        if (m_disk_list.empty()){
            m_disks->addItem(tr_ui("No SD card found: put one in and press Look again"));
        }
        if (!error.isEmpty()){
            say(error, true);
        }
    }
    Settings settings() const{
        Settings out;
        out.hostname = m_hostname->text().trimmed().toLower();
        out.user = m_user->text().trimmed();
        out.password = m_password->text();
        out.wifi_name = m_wifi->text();
        out.wifi_password = m_wifi_password->text();
        out.country = m_country->text().trimmed().toUpper();
        out.token = m_token.trimmed().isEmpty() ? new_token() : m_token.trimmed();
        const QString key = m_claude_key.isEmpty() && m_key_field != nullptr ? m_key_field->text().trimmed() : m_claude_key;
        out.claude_key = m_give_key->isChecked() ? key : QString();
        return out;
    }

    //  A key typed in the field: AIPlaysAll keeps it as well (its Claude panel uses it too).
    void keep_typed_key(){
        if (!m_claude_key.isEmpty() || m_key_field == nullptr){
            return;
        }
        const QString key = m_key_field->text().trimmed();
        static const QRegularExpression KEY_FORM("^sk-ant-[A-Za-z0-9_-]{10,300}$");
        if (!KEY_FORM.match(key).hasMatch()){
            return;
        }
        QString error;
        if (save_claude_key(key, error)){
            m_claude_key = key;
            m_key_field->setEnabled(false);
            m_give_key->setText(tr_ui("Give the Claude API key of AIPlaysAll to the Pi (for the chat with Claude of the bot there)"));
            say(tr_ui("The Claude API key is kept in AIPlaysAll too: its Claude panel uses it."), false);
        }else{
            say(tr_ui("The Claude API key could not be kept in AIPlaysAll; it is still put on the card.") + "\n" + error, true);
        }
    }

    void reset_confirm(){
        m_confirm_timer.stop();
        if (!m_confirm.isEmpty()){
            m_confirm.clear();
            m_run->setText(tr_ui("Run"));
        }
    }

    void run(){
        m_settings = settings();
        const QString wrong = problem(m_settings);
        if (!wrong.isEmpty()){
            say(tr_ui(wrong), true);
            return;
        }
        keep_typed_key();
        if (m_only_settings->isChecked()){
            const QStringList cards = find_boot_partitions();
            if (cards.isEmpty()){
                say(tr_ui("No SD card with Raspberry Pi OS was found. Put it in and try again."), true);
                return;
            }
            //  Only files of AIPlaysAll are added: no question.
            finish(cards.first());
            return;
        }

        const int index = m_disks->currentIndex();
        if (index < 0 || index >= (int)m_disk_list.size()){
            say(tr_ui("No SD card found: put one in and press Look again"), true);
            return;
        }
        const Disk disk = m_disk_list[index];
        const QString what = QString("%1 (%2 GB)").arg(disk.name.isEmpty() ? disk.device : disk.name).arg(disk.gigabytes, 0, 'f', 1);
        //  Asked once more on this page, not in a window of its own: Run becomes "Yes, erase and write" for a while.
        if (m_confirm != disk.device){
            m_confirm = disk.device;
            m_run->setText(tr_ui("Yes, erase and write"));
            say(tr_ui("Everything on %1 is erased. Press 'Yes, erase and write' to go on.").arg(what), true);
            m_confirm_timer.start(20000);
            return;
        }
        reset_confirm();
        const QString imager = imager_path();
        if (!imager.isEmpty()){
            flash(imager, disk);
            return;
        }
#ifdef _WIN32
        //  Not on this computer: AIPlaysAll gets it and installs it itself (its own installer, without questions; Windows asks for the
        //  rights of an administrator), then writes the card.
        get_imager(disk);
#else
        ask_for_imager(disk);
#endif
    }

    //  Downloads the installer of Raspberry Pi Imager and runs it silently; then the card is written.
    void get_imager(const Disk& disk){
        set_busy(true);
        m_log.clear();
        m_output.clear();
        begin_step(tr_ui("Raspberry Pi Imager is not on this computer: AIPlaysAll downloads and installs it (Windows asks for permission)."));
        QNetworkReply* reply = m_network.get(QNetworkRequest(QUrl(IMAGER_INSTALLER)));
        m_download = reply;
        connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total){
            if (total > 0){
                m_output = QString("download %1 %").arg((int)(got * 100 / total));
            }
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply, disk]{
            m_download = nullptr;
            reply->deleteLater();
            const QByteArray bytes = reply->readAll();
            //  An installer is a Windows program of some megabytes ("MZ"): anything else (a page, an error) is not run.
            if (reply->error() != QNetworkReply::NoError || bytes.size() < 1000000 || !bytes.startsWith("MZ")){
                set_busy(false);
                say(tr_ui("Raspberry Pi Imager could not be downloaded.") + "\n" + reply->errorString(), true);
                ask_for_imager(disk);
                return;
            }
            const QString installer = QDir::temp().filePath("aiplaysall-rpi-imager-setup.exe");
            QFile::remove(installer);
            QFile file(installer);
            if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()){
                set_busy(false);
                say(tr_ui("Raspberry Pi Imager could not be downloaded.") + "\n" + installer + ": " + file.errorString(), true);
                return;
            }
            file.close();
            auto quote = [](const QString& text){ return "'" + QString(text).replace("'", "''") + "'"; };
            m_process = new QProcess(this);
            m_process->setProcessChannelMode(QProcess::MergedChannels);
            connect(m_process, &QProcess::finished, this, [this, installer, disk](int, QProcess::ExitStatus){
                const QString output = QString::fromLocal8Bit(m_process->readAll()).trimmed();
                m_process->deleteLater();
                m_process = nullptr;
                QFile::remove(installer);
                const QString imager = imager_path();
                if (imager.isEmpty()){
                    set_busy(false);
                    say(tr_ui("Raspberry Pi Imager could not be installed.") + (output.isEmpty() ? QString() : "\n" + output.right(400)), true);
                    ask_for_imager(disk);
                    return;
                }
                flash(imager, disk);
            });
            m_process->start("powershell", {"-NoProfile", "-NonInteractive", "-Command",
                "$p = Start-Process -FilePath " + quote(QDir::toNativeSeparators(installer)) + " -ArgumentList '/S' -Verb RunAs -Wait -PassThru; exit $p.ExitCode"});
        });
    }

    //  The last way: the person shows where rpi-imager.exe is (remembered), or opens its page.
    void ask_for_imager(const Disk& disk){
        QMessageBox ask(QMessageBox::Question, title(),
            tr_ui("Raspberry Pi Imager was not found on this computer. If it is installed, show where rpi-imager.exe is."), QMessageBox::NoButton, window());
        QPushButton* find = ask.addButton(tr_ui("Find rpi-imager.exe..."), QMessageBox::AcceptRole);
        QPushButton* get = ask.addButton(tr_ui("Download Raspberry Pi Imager"), QMessageBox::ActionRole);
        ask.addButton(QMessageBox::Cancel);
        ask.exec();
        if (ask.clickedButton() == get){
            QDesktopServices::openUrl(QUrl(IMAGER_PAGE));
            say(tr_ui("Raspberry Pi Imager is not installed. Its page is opened: install it, then press Run again."), true);
            return;
        }
        if (ask.clickedButton() != find){
            return;
        }
        const QString picked = QFileDialog::getOpenFileName(window(), tr_ui("Find rpi-imager.exe..."), qEnvironmentVariable("ProgramFiles"),
            "rpi-imager (rpi-imager.exe rpi-imager);;* (*)");
        if (picked.isEmpty()){
            return;
        }
        remember_imager(picked);
        flash(QDir::toNativeSeparators(picked), disk);
    }

    //  Raspberry Pi OS Lite onto the card with Imager's command line.
    void flash(const QString& imager, const Disk& disk){
        m_process = new QProcess(this);
        m_process->setProcessChannelMode(QProcess::MergedChannels);
        m_output.clear();
        m_log.clear();
#ifdef _WIN32
        //  Imager wants the rights of an administrator: Windows asks.  Imager's command line always writes to a console (its own when
        //  it finds none), never to a file that it is redirected to: so a hidden PowerShell with those rights starts it in its own
        //  console (hidden too, no window comes up), reads what that console shows every second and writes it to a file in the
        //  temporary folder, which is read here.
        m_log = QDir::toNativeSeparators(QDir::temp().filePath("aiplaysall-rpi-imager.log"));
        QFile::remove(m_log);
        const QString script = QDir::toNativeSeparators(QDir::temp().filePath("aiplaysall-rpi-imager.ps1"));
        QString error;
        //  With a byte order mark: Windows PowerShell reads a script without one as ANSI (a user folder with an accent).
        if (!write_file(script, QString(QChar(0xFEFF)) + imager_script(imager, QString(IMAGE_URL), disk.device, m_log), error)){
            m_process->deleteLater();
            m_process = nullptr;
            say(tr_ui("Raspberry Pi Imager could not write the card.") + "\n" + error, true);
            return;
        }
        auto quote = [](const QString& text){ return "'" + QString(text).replace("'", "''") + "'"; };
        //  In conhost, the old console of Windows: Windows 11 opens a console program in Windows Terminal, which shows a
        //  window even when it is asked to hide it.  conhost started by name keeps it hidden.  It does not pass on the
        //  exit code of what runs in it: the script writes Imager's to a file next to the log.
        const QString exit_file = m_log + ".exit";
        QFile::remove(exit_file);
        const QString arguments = "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + "\"";
        m_process->start("powershell", {"-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden", "-Command",
            "$p = Start-Process -FilePath (Join-Path $env:SystemRoot 'System32\\conhost.exe') -ArgumentList " + quote(arguments)
            + " -Verb RunAs -WindowStyle Hidden -Wait -PassThru; $f = " + quote(exit_file)
            + "; if (Test-Path $f) { exit [int](Get-Content $f -Raw).Trim() }; if ($p.ExitCode -ne 0) { exit $p.ExitCode }; exit 1"});
#else
        const QString pkexec = QStandardPaths::findExecutable("pkexec");
        if (pkexec.isEmpty()){
            m_process->start(imager, {"--cli", "--disable-eject", QString(IMAGE_URL), disk.device});
        }else{
            m_process->start(pkexec, {imager, "--cli", "--disable-eject", QString(IMAGE_URL), disk.device});
        }
#endif
        connect(m_process, &QProcess::readyRead, this, [this]{
            m_output += QString::fromLocal8Bit(m_process->readAll());
            m_output = m_output.right(16384);
        });
        connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status){ written(code, status); });
        connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error){
            if (error == QProcess::FailedToStart){
                written(-1, QProcess::CrashExit);
            }
        });
        set_busy(true);
        begin_step(tr_ui("Raspberry Pi OS is downloaded and written to the card. This takes a few minutes: leave the card in."));
    }

    void written(int code, QProcess::ExitStatus status){
        if (m_process == nullptr){
            return;
        }
        m_output += QString::fromLocal8Bit(m_process->readAll());
        QString output = m_output.trimmed();
        if (!m_log.isEmpty()){
            QFile log(m_log);
            if (log.open(QIODevice::ReadOnly)){
                const QByteArray bytes = log.readAll();
                const bool utf16 = bytes.count('\0') > bytes.size() / 4;
                const QString text = utf16 ? QString::fromUtf16(reinterpret_cast<const char16_t*>(bytes.constData() + (bytes.startsWith("\xff\xfe") ? 2 : 0)),
                                                                (bytes.size() - (bytes.startsWith("\xff\xfe") ? 2 : 0)) / 2)
                                           : QString::fromUtf8(bytes.startsWith("\xef\xbb\xbf") ? bytes.mid(3) : bytes);
                output += "\n" + text.trimmed();
            }
        }
        m_process->deleteLater();
        m_process = nullptr;
        if (status != QProcess::NormalExit || code != 0){
            set_busy(false);
            say(tr_ui("Raspberry Pi Imager could not write the card.") + (output.isEmpty() ? QString() : "\n" + output.right(400)), true);
            return;
        }
        m_waited = 0;
        m_timer.start(1000);
        m_log.clear();
        m_output.clear();
        begin_step(tr_ui("The card is written. Waiting for it to show up again: if it does not, take it out and put it back in."));
    }

    void look_for_card(){
        m_waited++;
        for (const QString& root : find_boot_partitions()){
            QFile user(QDir(root).filePath("user-data"));
            const bool ours = user.open(QIODevice::ReadOnly) && user.readAll().contains(MARK);
            if (!ours){
                m_timer.stop();
                finish(root);
                return;
            }
        }
        if (m_waited >= CARD_WAIT_SECONDS){
            m_timer.stop();
            set_busy(false);
            say(tr_ui("The card did not show up again. Take it out, put it back in, tick 'only add the settings' and press Run."), true);
        }
    }

    //  The card is ready: Windows ejects it, so that it can be taken out and does not ask to repair it the next time.
    void eject(const QString& root){
#ifdef _WIN32
        const QString drive = QDir::toNativeSeparators(root).left(2);
        if (drive.size() != 2 || drive[1] != ':'){
            return;
        }
        QProcess* process = new QProcess(this);
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        process->start("powershell", {"-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden", "-Command",
            "(New-Object -ComObject Shell.Application).Namespace(17).ParseName('" + drive + "').InvokeVerb('Eject')"});
#else
        (void)root;
#endif
    }

    void finish(const QString& root){
        set_busy(false);
        QString error;
        if (!write_boot_partition(root, m_settings, error)){
            say(tr_ui("The settings could not be written to the card.") + "\n" + error, true);
            return;
        }
        m_token = m_settings.token;
        if (m_done){
            m_done(m_settings.hostname + ".local", m_settings.token);
        }
        say(tr_ui("The card is ready. Put it in the Raspberry Pi, plug in the phone and switch the Pi on. After about 10 to 15 minutes, test the connection. If it does not work, aiplaysall/install.log on the card says why."));
        eject(root);
    }

    QString m_token;
    QString m_claude_key;
    std::function<void(const QString&, const QString&)> m_done;
    Settings m_settings;
    QLineEdit* m_hostname = nullptr;
    QLineEdit* m_user = nullptr;
    QLineEdit* m_password = nullptr;
    QLineEdit* m_wifi = nullptr;
    QLineEdit* m_wifi_password = nullptr;
    QLineEdit* m_country = nullptr;
    QComboBox* m_disks = nullptr;
    QCheckBox* m_give_key = nullptr;
    QLineEdit* m_key_field = nullptr;   //  only when AIPlaysAll has no key: one typed here
    QCheckBox* m_only_settings = nullptr;
    QProgressBar* m_bar = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_run = nullptr;
    QComboBox* m_mode = nullptr;
    QFormLayout* m_form = nullptr;
    QLayout* m_disk_row = nullptr;
    QScrollArea* m_manual_scroll = nullptr;
    QWidget* m_manual = nullptr;
    QVBoxLayout* m_manual_layout = nullptr;
    QPushButton* m_manual_done = nullptr;
    QWidget* m_stretch = nullptr;
    QString m_confirm;          //  the disk that "Yes, erase and write" is for (empty: Run asks first)
    QTimer m_confirm_timer;
    std::vector<Disk> m_disk_list;
    QProcess* m_process = nullptr;
    QNetworkAccessManager m_network;
    QNetworkReply* m_download = nullptr;
    QTimer m_timer;
    int m_waited = 0;
    //  What is going on: its text, its clock, and the percent of Imager's step (-1: not known).
    QTimer m_watch;
    QString m_step_text;
    QElapsedTimer m_step_clock;
    int m_percent = -1;
    QString m_raw_step;     //  "download", "write", "verify" or empty
    QString m_percent_step; //  the same, as it is shown
    double m_percent_from = 0;
    QString m_log;          //  the file that Imager's output goes to (Windows)
    QString m_output;       //  or its output here
};

}


QWidget* make_panel(QWidget* parent, const QString& token, const std::function<void(const QString& host, const QString& token)>& done){
    return new Panel(parent, token, done);
}
bool panel_busy(const QWidget* panel){
    const Panel* card = dynamic_cast<const Panel*>(panel);
    return card != nullptr && card->busy();
}
bool panel_manual(const QWidget* panel){
    const Panel* card = dynamic_cast<const Panel*>(panel);
    return card != nullptr && card->manual();
}


int run_checks(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report << "FAILED: SD card: " + what;
        }
    };
    Settings good;
    good.password = "secret pass";
    good.wifi_name = "Home Wi-Fi";
    good.wifi_password = "wifi-password";
    good.token = "0123456789abcdef0123456789abcdef";
    check(problem(good).isEmpty(), "good settings are accepted (" + problem(good) + ")");
    {
        Settings bad = good;
        bad.hostname = "My Pi";
        check(!problem(bad).isEmpty(), "a name with a space is refused");
        bad = good;
        bad.user = "root";
        check(!problem(bad).isEmpty(), "root is refused");
        bad = good;
        bad.password = "two\nlines";
        check(!problem(bad).isEmpty(), "a password of two lines is refused");
        bad = good;
        bad.wifi_password = "short";
        check(!problem(bad).isEmpty(), "a Wi-Fi password under 8 characters is refused");
        bad = good;
        bad.country = "nld";
        check(!problem(bad).isEmpty(), "a country of three letters is refused");
        bad = good;
        bad.token = "abc";
        check(!problem(bad).isEmpty(), "a short token is refused");
        bad = good;
        bad.wifi_name.clear();
        bad.wifi_password.clear();
        check(problem(bad).isEmpty(), "no Wi-Fi (a cable) is fine");
    }
    const QString data = user_data(good);
    check(data.startsWith("#cloud-config\n") && data.contains("hostname: aiplaysall\n") && data.contains("  - name: aiplaysall\n")
          && data.contains("  - [bash, /boot/firmware/aiplaysall/firstboot.sh]\n"), "user-data names the Pi, the user and the first start");
    check(!data.contains(good.password) && !data.contains(good.wifi_password) && !data.contains(good.token), "user-data holds no password and no token");
    check(settings_file(good) == "secret pass\nHome Wi-Fi\nwifi-password\nNL\n0123456789abcdef0123456789abcdef\n\n", "the settings are one per line");
    check(!data.contains("NOPASSWD"), "the user gets no sudo without a password (sudo asks for the password)");
    const QString script = firstboot_script();
    check(script.startsWith("#!/bin/bash\n") && !script.contains('\r') && !script.contains('\t'), "the script is a bash script with Linux line ends");
    check(script.contains("rm -f \"$CARD/settings\"") && script.contains("install-agent.sh") && script.contains(".aiplaysall-agent/token"),
          "the script removes the settings, puts the token in place and runs the installer of the agent");
    check(!script.contains("eval") && !script.contains("source "), "the script never runs what is in the settings");
    check(script.indexOf("NTPSynchronized") >= 0 && script.indexOf("NTPSynchronized") < script.indexOf("git clone") && script.contains("Download failed ($i of 5"),
          "the script waits for the clock before it downloads (a Pi has none), and tries the download again");
    check(new_token().size() == 32 && new_token() != new_token(), "a new token is 32 hex digits, and new each time");
    {
        const QString commit = "0123456789abcdef0123456789abcdef01234567";
        const QString pinned = firstboot_script(commit);
        check(pinned.contains("COMMIT=\"" + commit + "\"\n") && pinned.contains("fetch --depth 1 origin \"$COMMIT\"")
              && pinned.indexOf("COMMIT=") > pinned.indexOf("git clone") && pinned.indexOf("COMMIT=") < pinned.indexOf("install-agent.sh"),
              "the Pi downloads the commit of the build that prepared the card, before the agent is installed");
        check(pinned.contains("R=/opt/aiplaysall\n") && pinned.contains("AIPLAYSALL_USER=\"$U\"") && !pinned.contains("sudo -u \"$U\" -H git"),
              "the code is root's own clone in /opt, and the installer runs as root for the user");
        check(firstboot_script("main; reboot").contains("COMMIT=\"\"\n") && firstboot_script(QString()).contains("COMMIT=\"\"\n"),
              "anything but 40 hex digits is not put in the script (the newest main then)");
    }
    {
        //  The Claude API key goes only into the settings (removed at the first start), never into user-data.
        Settings keyed = good;
        keyed.claude_key = "sk-ant-api03-abc_DEF-123";
        check(problem(keyed).isEmpty(), "a Claude API key is accepted");
        check(settings_file(keyed).endsWith("\nsk-ant-api03-abc_DEF-123\n") && !user_data(keyed).contains(keyed.claude_key),
              "the Claude API key is in the settings and not in user-data");
        keyed.claude_key = "sk-ant\nrm -rf";
        check(!problem(keyed).isEmpty(), "a Claude API key of two lines is refused");
        check(script.contains("anthropic_api_key") && script.contains("chmod 600"), "the script puts the Claude API key where only the user reads it");
        check(script.indexOf("shred -z") >= 0 && script.indexOf("shred -z") < script.indexOf("rm -f \"$CARD/settings\"") && script.contains("AIPLAYSALL_HIDE_TOKEN=1"),
              "the settings on the card are overwritten before they are removed, and the token is not written in the log on the card");
    }
    {
        //  What Raspberry Pi Imager's command line says: its last percent and step.
        QString step;
        int percent = -1;
        check(!imager_progress("Starting\n", step, percent), "no percent: no progress");
        check(imager_progress("Downloading: [==>   ] 12 %\rDownloading: [===>  ] 45 %", step, percent) && step == "download" && percent == 45,
              "the last percent of the download is read");
        check(imager_progress("Writing: [=====] 100 %\nVerifying: [=>  ] 7.5 %\n", step, percent) && step == "verify" && percent == 7,
              "the check after the writing is read");
        check(imager_progress("  Writing  63%", step, percent) && step == "write" && percent == 63, "the writing is read");
        check(time_left(1, 100).isEmpty() && time_left(50, 5).isEmpty(), "too early: no time left is said");
        check(time_left(50, 300) == tr_ui("about %1 min left").arg(5), "half in 5 minutes: about 5 min left (" + time_left(50, 300) + ")");
        check(time_left(90, 60) == tr_ui("less than a minute left"), "almost done: less than a minute");
    }
    {
        //  Imager on Windows: started in the console of the script (no window of its own), what that console shows goes to the log.
        const QString ps = imager_script("C:\\Imager's\\rpi-imager.exe", "https://example.com/os", "\\\\.\\PhysicalDrive2", "C:\\Temp\\log.txt");
        check(ps.contains("-FilePath 'C:\\Imager''s\\rpi-imager.exe'") && ps.contains("'--cli', '--disable-eject', 'https://example.com/os', '\\\\.\\PhysicalDrive2'"),
              "the script starts Imager with the image and the drive, quoted, and Imager does not eject the card");
        check(ps.contains("Add-PartitionAccessPath -AssignDriveLetter") && ps.contains("'\\\\.\\PhysicalDrive2' -match 'PhysicalDrive(\\d+)$'"),
              "after writing, the boot partition of that disk gets a drive letter when it has none");
        check(ps.contains("-NoNewWindow") && ps.contains("GetBufferContents") && ps.contains("$log = 'C:\\Temp\\log.txt'") && ps.contains("exit $p.ExitCode"),
              "Imager gets no window of its own, and what its console shows is written to the log");
        check(!ps.contains('\t') && !ps.contains("Invoke-Expression"), "the script runs nothing else");
#ifdef _WIN32
        //  Windows PowerShell's own parser finds no error in it.
        const QString file = QDir::toNativeSeparators(QDir::temp().filePath("aiplaysall-picard-check-" + random_hex(4) + ".ps1"));
        QString written_error;
        if (write_file(file, QString(QChar(0xFEFF)) + ps, written_error)){
            QProcess parse;
            parse.start("powershell", {"-NoProfile", "-NonInteractive", "-Command",
                "$e = $null; $t = $null; [void][System.Management.Automation.Language.Parser]::ParseFile('" + QString(file).replace("'", "''")
                + "', [ref]$t, [ref]$e); if ($e.Count -gt 0) { $e | ForEach-Object { 'line ' + $_.Extent.StartLineNumber + ': ' + $_.Message }; exit 1 }; exit 0"});
            const bool finished = parse.waitForFinished(60000);
            const QString said = QString::fromLocal8Bit(parse.readAll()).trimmed();
            check(finished && parse.exitStatus() == QProcess::NormalExit && parse.exitCode() == 0, "PowerShell parses the script of Imager (" + said + ")");
            QFile::remove(file);
        }else{
            check(false, "the script of Imager could be written to check it (" + written_error + ")");
        }
#endif
    }

    //  A made-up boot partition.
    const QString folder = QDir::temp().filePath("aiplaysall-picard-" + random_hex(4));
    QDir().mkpath(folder);
    QString error;
    check(!write_boot_partition(folder, good, error), "a folder that is no boot partition is not written to");
    error.clear();
    check(write_file(folder + "/cmdline.txt", "console=tty1\n", error) && write_file(folder + "/config.txt", "", error), "a made-up card (" + error + ")");
    check(write_boot_partition(folder, good, error), "the boot partition is written (" + error + ")");
    for (const char* name : {"user-data", "meta-data", "aiplaysall/firstboot.sh", "aiplaysall/settings"}){
        check(QFileInfo::exists(folder + "/" + name), QString("it has ") + name);
    }
    QFile meta(folder + "/meta-data");
    check(meta.open(QIODevice::ReadOnly) && meta.readAll().startsWith("instance-id: aiplaysall-"), "meta-data gives the card a new instance-id");
    meta.close();
    //  Raspberry Pi Imager is found from what Windows keeps of it: a folder, the icon, the uninstaller with its arguments.
    const QString imager_folder = folder + "/Raspberry Pi Ltd/Imager";
    QDir().mkpath(imager_folder);
    check(write_file(imager_folder + "/rpi-imager.exe", "", error) && write_file(imager_folder + "/uninstall.exe", "", error), "a made-up Imager (" + error + ")");
    const QString want = QDir::toNativeSeparators(QFileInfo(imager_folder + "/rpi-imager.exe").absoluteFilePath());
    check(imager_in(imager_folder) == want, "Imager is found in its folder");
    check(imager_in(imager_folder + "/rpi-imager.exe,0") == want, "Imager is found from its icon");
    check(imager_in("\"" + imager_folder + "/uninstall.exe\" /S") == want, "Imager is found from its uninstaller");
    check(imager_in(folder).isEmpty() && imager_in("").isEmpty(), "and not where it is not");
    QDir(folder).removeRecursively();

    //  By hand: every step that has a command is one line, with the name, the user and the token where they belong.
    {
        const std::vector<ManualStep> steps = manual_steps("mypi", "dennis", good.token);
        bool one_line_each = !steps.empty();
        QString all;
        for (const ManualStep& step : steps){
            one_line_each = one_line_each && !step.text.isEmpty() && !step.command.contains('\n');
            all += step.command + "\n";
        }
        check(one_line_each, "by hand: every step has a text and commands of one line");
        check(all.contains("ssh dennis@mypi.local\n"), "by hand: the login has the user and the name");
        check(all.contains("echo " + good.token + " > ~/.aiplaysall-agent/token"), "by hand: the token goes where the agent reads it");
        check(all.contains("timedatectl") && all.contains("apt-get update") && all.contains("git clone --depth 1 https://github.com/MajorLOL/AIPlaysAll ~/AIPlaysAll")
              && all.contains("bash ~/AIPlaysAll/Mobile/agent/install-agent.sh") && all.contains("adb devices"),
              "by hand: the clock, the packages, the download, the agent and the phone");
        check(all.indexOf("timedatectl") < all.indexOf("git clone") && all.indexOf("/token") < all.indexOf("install-agent.sh"),
              "by hand: the clock before the download, and the token before the agent");
    }
    return failures;
}


}
}
}
