/*  AIPlaysAll Embedding
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdlib>
#include <atomic>
#include <chrono>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <thread>
#include <vector>
#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QKeyEvent>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QScreen>
#include <QStringList>
#include <QTextStream>
#include <QTimer>
#include <QWidget>
#include <QWindow>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Embed.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_Setup.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const EMBED_IN_OPTION = "--embed-in";
const char* const EMBED_PROBE_OPTION = "--embed-probe";
const char* const EMBED_TEST_OPTION = "--embed-test";


#ifdef _WIN32
namespace{

//  For the tests: where the keyboard goes. Every key, character and change of the keyboard that a window of this
//  process gets, one line each ("keydown 0x4B to 0x1234 (class)"), kept and, in a probe, written to a file.
class KeyWatch : public QAbstractNativeEventFilter{
public:
    explicit KeyWatch(QString file)
        : m_file(std::move(file))
    {}
    virtual bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override{
        if (type != "windows_generic_MSG" || m_lines.size() >= 60){
            return false;
        }
        const MSG* msg = (const MSG*)message;
        const char* what = nullptr;
        switch (msg->message){
        case WM_KEYDOWN: what = "keydown"; break;
        case WM_CHAR: what = "char"; break;
        case WM_SETFOCUS: what = "setfocus"; break;
        case WM_KILLFOCUS: what = "killfocus"; break;
        case WM_ACTIVATE: what = "activate"; break;
        case WM_MOUSEACTIVATE: what = "mouseactivate"; break;
        case WM_LBUTTONDOWN: what = "lbuttondown"; break;
        default: return false;
        }
        wchar_t kind[64] = {0};
        GetClassNameW(msg->hwnd, kind, 63);
        const QString line = QString("%1 0x%2 to 0x%3 (%4), focus 0x%5, foreground 0x%6")
            .arg(what)
            .arg((qulonglong)msg->wParam, 0, 16)
            .arg((qulonglong)(quintptr)msg->hwnd, 0, 16)
            .arg(QString::fromWCharArray(kind))
            .arg((qulonglong)(quintptr)GetFocus(), 0, 16)
            .arg((qulonglong)(quintptr)GetForegroundWindow(), 0, 16);
        m_lines << line;
        if (!m_file.isEmpty()){
            QFile out(m_file);
            if (out.open(QIODevice::WriteOnly | QIODevice::Append)){
                out.write((line + "\n").toUtf8());
            }
        }
        return false;
    }
    QStringList take(){
        QStringList out;
        out.swap(m_lines);
        return out;
    }
private:
    QString m_file;
    QStringList m_lines;
};

KeyWatch* g_key_watch = nullptr;

void start_key_watch(const QString& file){
    if (g_key_watch != nullptr || QCoreApplication::instance() == nullptr){
        return;
    }
    if (!file.isEmpty()){
        QFile::remove(file);
    }
    g_key_watch = new KeyWatch(file);
    QCoreApplication::instance()->installNativeEventFilter(g_key_watch);
}
//  In normal use, for the log: the keys, characters and changes of the keyboard that a window of this process gets, a
//  few lines after each click in a field (and after the main window gives the keyboard to an installation). When
//  nothing can be typed (v0.2.0.79 on a person's computer, while the tests pass) the log says where the keys went.
class KeyLog : public QAbstractNativeEventFilter{
public:
    explicit KeyLog(std::string who)
        : m_who(std::move(who))
    {}
    void allow(int lines){
        m_budget = lines < m_total ? lines : m_total;
    }
    virtual bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override{
        if (m_budget <= 0 || type != "windows_generic_MSG"){
            return false;
        }
        const MSG* msg = (const MSG*)message;
        const char* what = nullptr;
        switch (msg->message){
        case WM_KEYDOWN: what = "keydown"; break;
        case WM_SYSKEYDOWN: what = "syskeydown"; break;
        case WM_CHAR: what = "char"; break;
        case WM_SETFOCUS: what = "setfocus"; break;
        case WM_KILLFOCUS: what = "killfocus"; break;
        case WM_ACTIVATE: what = "activate"; break;
        default: return false;
        }
        m_budget--;
        m_total--;
        wchar_t kind[64] = {0};
        GetClassNameW(msg->hwnd, kind, 63);
        global_logger_tagged().log(
            QString("Keyboard (%1): %2 0x%3 to 0x%4 (%5), focus 0x%6, foreground 0x%7")
                .arg(QString::fromStdString(m_who))
                .arg(what)
                .arg((qulonglong)msg->wParam, 0, 16)
                .arg((qulonglong)(quintptr)msg->hwnd, 0, 16)
                .arg(QString::fromWCharArray(kind))
                .arg((qulonglong)(quintptr)GetFocus(), 0, 16)
                .arg((qulonglong)(quintptr)GetForegroundWindow(), 0, 16)
                .toStdString()
        );
        return false;
    }
private:
    std::string m_who;
    int m_budget = 0;
    //  Lines for the whole run: enough for the first clicks after the start, where typing broke before
    //  (v0.2.0.79-87), without a dozen lines in the log for every click and key after that.
    int m_total = 60;
};
KeyLog* g_key_log = nullptr;

void allow_key_log(const std::string& who, int lines){
    if (QCoreApplication::instance() == nullptr){
        return;
    }
    if (g_key_log == nullptr){
        g_key_log = new KeyLog(who);
        QCoreApplication::instance()->installNativeEventFilter(g_key_log);
    }
    g_key_log->allow(lines);
}

QString probe_keys_file(qint64 pid){
    return QDir::temp().filePath("aiplaysall-embed-probe-" + QString::number(pid) + ".keys");
}

}
#endif


namespace{

quintptr g_parent = 0;
[[maybe_unused]] QWindow* g_foreign = nullptr;
[[maybe_unused]] QTimer* g_fit_timer = nullptr;
std::vector<QPointer<QWidget>> g_windows;


#ifdef _WIN32

//  The size of the window we were given, in pixels of the screen.
bool parent_size(QSize& size){
    RECT rect;
    if (!GetClientRect((HWND)g_parent, &rect)){
        return false;
    }
    size = QSize(rect.right - rect.left, rect.bottom - rect.top);
    return true;
}

//  The windows of this process follow the size of the window they are in.
void fit_windows(){
    if (g_parent == 0 || !IsWindow((HWND)g_parent)){
        return;
    }
    QSize physical;
    if (!parent_size(physical) || physical.isEmpty()){
        return;
    }
    for (const QPointer<QWidget>& window : g_windows){
        if (window.isNull()){
            continue;
        }
        //  Qt makes the native window anew at times (a program's page with
        //  its video was put in it: build 122). The new one is not a child of
        //  the main window: the installation had a window of its own on the
        //  taskbar and the main window showed black. It is put back.
        QWindow* handle = window->windowHandle();
        if (handle != nullptr && g_foreign != nullptr && handle->handle() != nullptr){
            const bool qt_parent = handle->parent() == g_foreign;
            const bool native_parent = GetAncestor((HWND)handle->winId(), GA_PARENT) == (HWND)g_parent;
            if (!qt_parent || !native_parent){
                static int told = 0;
                if (told < 5){
                    told++;
                    global_logger_tagged().log("Embedding: the window was made anew; it is put back in the main window.");
                }
                if (qt_parent){
                    handle->setParent(nullptr);
                }
                handle->setParent(g_foreign);
            }
        }
        const qreal ratio = window->devicePixelRatioF();
        const QSize wanted(qRound(physical.width() / ratio), qRound(physical.height() / ratio));
        if (window->size() != wanted || window->pos() != QPoint(0, 0)){
            window->setGeometry(QRect(QPoint(0, 0), wanted));
        }
    }
}

struct ChildSearch{
    HWND parent = nullptr;
    DWORD pid = 0;
    std::vector<HWND> found;
};

BOOL CALLBACK collect_child(HWND window, LPARAM parameter){
    ChildSearch& search = *(ChildSearch*)parameter;
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == search.pid && GetParent(window) == search.parent){
        search.found.push_back(window);
    }
    return TRUE;
}

//  The windows on the taskbar of a process.
struct TopSearch{
    DWORD pid = 0;
    int count = 0;
};
BOOL CALLBACK collect_top(HWND window, LPARAM parameter){
    TopSearch& search = *(TopSearch*)parameter;
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid != search.pid || !IsWindowVisible(window) || GetParent(window) != nullptr || GetWindow(window, GW_OWNER) != nullptr){
        return TRUE;
    }
    if ((GetWindowLongW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0){
        return TRUE;
    }
    search.count++;
    return TRUE;
}

//  The window that this process was given goes (the main window was closed, or
//  ended): what is open here is closed as its window would be, and when that
//  does not end the process, it ends. A thread of its own, because the loop of
//  events may be what does not answer.
void start_guard(){
    static std::atomic<bool> started(false);
    if (started.exchange(true)){
        return;
    }
    const HWND parent = (HWND)g_parent;
    std::thread([parent]{
        while (IsWindow(parent)){
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        global_logger_tagged().log("Embedding: the window that this was given is gone: the windows are closed.");
        QCoreApplication* application = QCoreApplication::instance();
        if (application == nullptr){
            std::_Exit(0);
        }
        QMetaObject::invokeMethod(application, []{
            close_instance_windows();
        }, Qt::QueuedConnection);
        std::this_thread::sleep_for(std::chrono::milliseconds(2500));
        QMetaObject::invokeMethod(application, []{
            QCoreApplication::quit();
        }, Qt::QueuedConnection);
        std::this_thread::sleep_for(std::chrono::milliseconds(8000));
        global_logger_tagged().log("Embedding: the process did not end: it ends now.", COLOR_RED);
        std::_Exit(0);
    }).detach();
}

#endif

}


void read_embed_options(int argc, char* argv[]){
    for (int c = 1; c + 1 < argc; c++){
        if (std::strcmp(argv[c], EMBED_IN_OPTION) == 0){
            bool fine = false;
            const qulonglong value = QString::fromUtf8(argv[c + 1]).toULongLong(&fine);
            if (fine){
                g_parent = (quintptr)value;
            }
        }
    }
}

bool is_embedded(){
    return g_parent != 0;
}
quintptr embed_parent(){
    return g_parent;
}

#ifdef _WIN32
namespace{
//  The keyboard of this process and of the main window (the window it was given) are one. A child window of another
//  process does not share the keyboard state of its parent by itself: GetFocus() here was 0 and SetFocus() of a window of
//  this process failed, so the keys went to the main window (seen in the embedding test: WM_KEYDOWN to the main window,
//  only WM_LBUTTONDOWN here). With the input of both threads attached, a click in a field here gives it the keyboard, and
//  the main window can give the keyboard to this one.
void attach_keyboard_to_parent(){
    static DWORD attached_to = 0;
    if (g_parent == 0 || !IsWindow((HWND)g_parent)){
        return;
    }
    const DWORD parent_thread = GetWindowThreadProcessId((HWND)g_parent, nullptr);
    const DWORD own_thread = GetCurrentThreadId();
    if (parent_thread == 0 || parent_thread == own_thread || parent_thread == attached_to){
        return;
    }
    if (AttachThreadInput(own_thread, parent_thread, TRUE)){
        attached_to = parent_thread;
        global_logger_tagged().log("Embedding: the keyboard of this installation is joined to the main window's.");
    }else{
        global_logger_tagged().log(
            "Embedding: the keyboard could not be joined to the main window's (error " + std::to_string(GetLastError()) + ").",
            COLOR_RED
        );
    }
}
}
#else
namespace{
[[maybe_unused]] void attach_keyboard_to_parent(){}
}
#endif

bool embed_instance_window(QWidget* window){
#ifdef _WIN32
    if (g_parent == 0 || window == nullptr || !IsWindow((HWND)g_parent)){
        return false;
    }
    if (g_foreign == nullptr){
        g_foreign = QWindow::fromWinId((WId)g_parent);
    }
    if (g_foreign == nullptr){
        return false;
    }
    //  No frame; a window that is a child has none either way. The native
    //  window is made now, so that it can be given its parent before it is shown.
    window->setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    window->setAttribute(Qt::WA_NativeWindow, true);
    window->winId();
    QWindow* handle = window->windowHandle();
    if (handle == nullptr){
        return false;
    }
    handle->setParent(g_foreign);
    attach_keyboard_to_parent();
    g_windows.push_back(window);
    start_guard();
    if (g_fit_timer == nullptr){
        g_fit_timer = new QTimer(QCoreApplication::instance());
        g_fit_timer->setInterval(100);
        QObject::connect(g_fit_timer, &QTimer::timeout, QCoreApplication::instance(), []{
            fit_windows();
        });
        g_fit_timer->start();
    }
    fit_windows();
    return true;
#else
    (void)window;
    return false;
#endif
}

int count_top_level_windows(qint64 pid){
#ifdef _WIN32
    TopSearch search;
    search.pid = (DWORD)pid;
    EnumWindows(collect_top, (LPARAM)&search);
    return search.count;
#else
    (void)pid;
    return 0;
#endif
}

QString describe_process_windows(qint64 pid){
#ifdef _WIN32
    struct Listing{
        DWORD pid = 0;
        QStringList lines;
    } listing;
    listing.pid = (DWORD)pid;
    EnumWindows([](HWND window, LPARAM parameter) -> BOOL{
        Listing& found = *(Listing*)parameter;
        DWORD owner_pid = 0;
        GetWindowThreadProcessId(window, &owner_pid);
        if (owner_pid != found.pid || found.lines.size() >= 12){
            return TRUE;
        }
        wchar_t title[128] = {0};
        wchar_t kind[128] = {0};
        GetWindowTextW(window, title, 127);
        GetClassNameW(window, kind, 127);
        RECT area = {0, 0, 0, 0};
        GetWindowRect(window, &area);
        found.lines.append(
            QString("'%1' (%2) %3, %4x%5%6")
                .arg(QString::fromWCharArray(title))
                .arg(QString::fromWCharArray(kind))
                .arg(IsWindowVisible(window) ? "visible" : "hidden")
                .arg(area.right - area.left)
                .arg(area.bottom - area.top)
                .arg(GetWindow(window, GW_OWNER) != nullptr ? ", with an owner" : "")
        );
        return TRUE;
    }, (LPARAM)&listing);
    return listing.lines.isEmpty() ? QString("no window at all") : listing.lines.join("; ");
#else
    (void)pid;
    return QString();
#endif
}

#ifdef _WIN32
namespace{
//  The installation that is shown in this main window: what is typed goes to it.
QString describe_window(HWND window);
HWND g_forward_place = nullptr;
DWORD g_forward_pid = 0;

//  A field of this main window itself that takes typing (then the keys are its own).
bool typing_here(){
    const QWidget* widget = QApplication::focusWidget();
    if (widget == nullptr){
        return false;
    }
    if (qobject_cast<const QLineEdit*>(widget) != nullptr || qobject_cast<const QTextEdit*>(widget) != nullptr ||
        qobject_cast<const QPlainTextEdit*>(widget) != nullptr || qobject_cast<const QAbstractSpinBox*>(widget) != nullptr){
        return true;
    }
    const QComboBox* box = qobject_cast<const QComboBox*>(widget);
    return box != nullptr && box->isEditable();
}

//  Keys that come to this main window while an installation is shown go on to the installation, to the window that has
//  its keyboard. Windows should send them there itself (the keyboards of both are joined), and in the tests it does; on
//  a person's computer (v0.2.0.87 to 90) the installation got the clicks but not one key: the search of the programs,
//  the search of the settings and the goal of AI Plays could not be typed in.
class KeyForward : public QAbstractNativeEventFilter{
public:
    virtual bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override{
        if (type != "windows_generic_MSG"){
            return false;
        }
        const MSG* msg = (const MSG*)message;
        UINT kind = msg->message;
        switch (kind){
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_CHAR:
            break;
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_SYSCHAR:
            //  Without Alt these are keys that came while no window had the keyboard: plain keys.
            if ((msg->lParam & (1 << 29)) != 0){
                return false;
            }
            kind = kind == WM_SYSKEYDOWN ? WM_KEYDOWN : kind == WM_SYSKEYUP ? WM_KEYUP : WM_CHAR;
            break;
        default:
            return false;
        }
        const HWND place = g_forward_place;
        if (place == nullptr || !IsWindow(place) || !IsWindowVisible(place) || msg->hwnd == nullptr){
            return false;
        }
        const HWND root = GetAncestor(place, GA_ROOT);
        if (root == nullptr || GetAncestor(msg->hwnd, GA_ROOT) != root || typing_here()){
            return false;
        }
        //  The installation's window in the place, and the window in it that has its keyboard.
        ChildSearch search;
        search.parent = place;
        search.pid = g_forward_pid;
        EnumChildWindows(place, collect_child, (LPARAM)&search);
        HWND child = nullptr;
        for (const HWND window : search.found){
            if (IsWindowVisible(window)){
                child = window;
                break;
            }
        }
        if (child == nullptr){
            return false;
        }
        HWND target = child;
        GUITHREADINFO info;
        std::memset(&info, 0, sizeof(info));
        info.cbSize = sizeof(info);
        if (GetGUIThreadInfo(GetWindowThreadProcessId(child, nullptr), &info) && info.hwndFocus != nullptr &&
            (info.hwndFocus == child || IsChild(child, info.hwndFocus))){
            target = info.hwndFocus;
        }
        PostMessageW(target, kind, msg->wParam, msg->lParam);
        if (m_told < 10){
            m_told++;
            global_logger_tagged().log(
                QString("Keyboard (main window): a key 0x%1 came here (to %2) and goes on to the installation, %3")
                    .arg((qulonglong)msg->wParam, 0, 16)
                    .arg(describe_window(msg->hwnd))
                    .arg(describe_window(target))
                    .toStdString()
            );
        }
        return true;
    }
private:
    int m_told = 0;
};
KeyForward* g_key_forward = nullptr;
}
#endif

bool focus_child_window(quintptr parent, qint64 pid){
#ifdef _WIN32
    ChildSearch search;
    search.parent = (HWND)parent;
    search.pid = (DWORD)pid;
    EnumChildWindows(search.parent, collect_child, (LPARAM)&search);
    //  The one that is seen and on top (an installation can have more: the setup over its main window, or one that is
    //  hidden). Before, the first one was taken, also when it was hidden, and what was typed went nowhere.
    allow_key_log("main window", 12);
    g_forward_place = search.parent;
    g_forward_pid = search.pid;
    if (g_key_forward == nullptr && QCoreApplication::instance() != nullptr){
        g_key_forward = new KeyForward();
        QCoreApplication::instance()->installNativeEventFilter(g_key_forward);
    }
    for (const HWND window : search.found){
        if (IsWindowVisible(window)){
            return SetFocus(window) != nullptr || GetFocus() == window;
        }
    }
    return false;
#else
    (void)parent;
    (void)pid;
    return false;
#endif
}

#ifdef _WIN32
namespace{
//  What a window is, for the log: its class, its process and its thread.
QString describe_window(HWND window){
    if (window == nullptr){
        return "none";
    }
    wchar_t kind[64] = {0};
    GetClassNameW(window, kind, 63);
    DWORD pid = 0;
    const DWORD thread = GetWindowThreadProcessId(window, &pid);
    return QString("0x%1 (%2, process %3%4, thread %5%6)")
        .arg((qulonglong)(quintptr)window, 0, 16)
        .arg(QString::fromWCharArray(kind))
        .arg(pid)
        .arg(pid == GetCurrentProcessId() ? QString(", this one") : QString())
        .arg(thread)
        .arg(thread == GetCurrentThreadId() ? QString(", this one") : QString());
}
bool retake_keyboard_from_focus(HWND handle){
    const HWND front = GetForegroundWindow();
    if (front == nullptr){
        return false;
    }
    const DWORD front_thread = GetWindowThreadProcessId(front, nullptr);
    GUITHREADINFO info;
    std::memset(&info, 0, sizeof(info));
    info.cbSize = sizeof(info);
    if (!GetGUIThreadInfo(front_thread, &info)){
        return false;
    }
    const HWND focus = info.hwndFocus;
    static int told = 0;
    if (told < 6){
        told++;
        global_logger_tagged().log(
            ("Keyboard (installation): the keyboard is in " + describe_window(focus) + ", the window in front is " +
             describe_window(front) + ", this window is " + describe_window(handle)).toStdString()
        );
    }
    if (focus == nullptr || focus == handle || IsChild(handle, focus)){
        return false;
    }
    const DWORD own_thread = GetCurrentThreadId();
    const DWORD focus_thread = GetWindowThreadProcessId(focus, nullptr);
    if (focus_thread != 0 && focus_thread != own_thread){
        AttachThreadInput(own_thread, focus_thread, TRUE);
    }
    if (front_thread != 0 && front_thread != own_thread && front_thread != focus_thread){
        AttachThreadInput(own_thread, front_thread, TRUE);
    }
    SetLastError(0);
    SetFocus(handle);
    const bool fine = GetFocus() == handle || IsChild(handle, GetFocus());
    if (told < 12){
        told++;
        global_logger_tagged().log(
            std::string("Keyboard (installation): joined to the thread of that window, and asked again: ") +
            (fine ? "this window has the keyboard now." : ("still not (error " + std::to_string(GetLastError()) + ").")),
            fine ? COLOR_BLUE : COLOR_RED
        );
    }
    return fine;
}
}
#endif

void take_keyboard(QWidget* window){
#ifdef _WIN32
    if (window == nullptr || !is_embedded()){
        return;
    }
    QWidget* top = window->window();
    if (top == nullptr || !top->isVisible()){
        return;
    }
    const HWND handle = (HWND)top->winId();
    if (handle == nullptr){
        return;
    }
    attach_keyboard_to_parent();
    //  The main window (the root of the window this one is in) must be the one in front: keys go to the window in front.
    //  The person just clicked in it, so Windows lets this process bring it forward.
    const HWND root = GetAncestor(handle, GA_ROOT);
    if (root != nullptr && GetForegroundWindow() != root){
        SetForegroundWindow(root);
    }
    allow_key_log("installation", 12);
    {
        static int told_state = 0;
        if (told_state < 20){
            told_state++;
            wchar_t kind[64] = {0};
            GetClassNameW(GetFocus(), kind, 63);
            //  Where the thread of the window in front has the keyboard: the keys go there.
            GUITHREADINFO front;
            std::memset(&front, 0, sizeof(front));
            front.cbSize = sizeof(front);
            const DWORD front_thread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
            const bool known = front_thread != 0 && GetGUIThreadInfo(front_thread, &front);
            global_logger_tagged().log(
                QString("Keyboard (installation): a click, this window 0x%1, its root 0x%2, focus 0x%3 (%4), foreground 0x%5, Qt's focus window %6, keys of the window in front go to %7")
                    .arg((qulonglong)(quintptr)handle, 0, 16)
                    .arg((qulonglong)(quintptr)root, 0, 16)
                    .arg((qulonglong)(quintptr)GetFocus(), 0, 16)
                    .arg(QString::fromWCharArray(kind))
                    .arg((qulonglong)(quintptr)GetForegroundWindow(), 0, 16)
                    .arg(QGuiApplication::focusWindow() == nullptr ? QString("none") : QString("'%1'").arg(QGuiApplication::focusWindow()->title()))
                    .arg(known ? describe_window(front.hwndFocus) : QString("(not known)"))
                    .toStdString()
            );
        }
    }
    //  Always, not only when GetFocus() says another window has it: the main window may have given the keyboard to
    //  itself in between without this process seeing it.
    SetLastError(0);
    //  With the keyboard joined to the main window's (attach_keyboard_to_parent), SetFocus can answer "no" while the
    //  keyboard is in this window or in a field in it: only a keyboard that is somewhere else is noted, once, and not as
    //  an error (typing is tested in CI: --embed-test, --host-test).
    if (SetFocus(handle) == nullptr && GetLastError() != 0){
        //  The keyboard is in a window of a thread that this one is not joined to (v0.2.0.82 on a person's computer,
        //  after the screen at the start gave way to the main window: GetFocus() 0, error 87, nothing could be typed).
        //  The thread of the window in front says where its keyboard is: this thread is joined to that one too, and
        //  asks again.
        if (retake_keyboard_from_focus(handle)){
            return;
        }
        const DWORD error = GetLastError();
        const HWND focus = GetFocus();
        static bool told = false;
        if (focus != handle && (focus == nullptr || !IsChild(handle, focus)) && !told){
            told = true;
            global_logger_tagged().log("Embedding: Windows did not give the keyboard to this installation at once (error " + std::to_string(error) + ").");
        }
    }
#else
    (void)window;
#endif
}

namespace{

//  A press on a widget of "window" (a field, a list, a button): the keyboard is taken for the window, at once and once
//  more after the press is handled (the widget that was clicked has the focus of Qt by then).
class KeyboardOnClick : public QObject{
public:
    explicit KeyboardOnClick(QWidget* window)
        : QObject(window)
        , m_window(window)
    {}
    virtual bool eventFilter(QObject* object, QEvent* event) override{
        if (event->type() == QEvent::KeyPress && m_keys > 0 && m_key_lines > 0 && object->isWidgetType()){
            //  Where Qt sends a key, a few after each click (v0.2.0.87: nothing could be typed in the search of the
            //  programs or in the goal of AI Plays, and the log said nothing about the keys).
            m_keys--;
            m_key_lines--;
            const QKeyEvent* key = static_cast<const QKeyEvent*>(event);
            global_logger_tagged().log(
                QString("Keyboard (installation, Qt): key 0x%1 to %2, focus widget %3")
                    .arg(key->key(), 0, 16)
                    .arg(name_of(object))
                    .arg(name_of(QApplication::focusWidget()))
                    .toStdString()
            );
        }
        if (event->type() == QEvent::MouseButtonPress && object->isWidgetType() && !m_window.isNull()){
            QWidget* widget = static_cast<QWidget*>(object);
            if (widget == m_window.data() || m_window->isAncestorOf(widget)){
                m_keys = 6;
                if (m_clicks < 20){
                    m_clicks++;
                    global_logger_tagged().log(
                        QString("Keyboard (installation, Qt): a click on %1, focus widget %2")
                            .arg(name_of(widget))
                            .arg(name_of(QApplication::focusWidget()))
                            .toStdString()
                    );
                }
                take_keyboard(m_window.data());
                QPointer<QWidget> window = m_window;
                QTimer::singleShot(0, window.data(), [window]{
                    if (!window.isNull()){
                        take_keyboard(window.data());
                    }
                });
            }
        }
        return false;
    }

private:
    static QString name_of(const QObject* object){
        if (object == nullptr){
            return "none";
        }
        QString name = object->metaObject()->className();
        if (!object->objectName().isEmpty()){
            name += " '" + object->objectName() + "'";
        }
        return name;
    }

private:
    QPointer<QWidget> m_window;
    int m_keys = 0;
    int m_key_lines = 30;   //  For the whole run, like the clicks.
    int m_clicks = 0;
};

}

void keyboard_on_click(QWidget* window){
    if (window == nullptr || !is_embedded() || QCoreApplication::instance() == nullptr){
        return;
    }
    QCoreApplication::instance()->installEventFilter(new KeyboardOnClick(window));
}

bool describe_child_window(quintptr parent, qint64 pid, QSize* child_size, QSize* parent_size, bool* visible, bool* child_style){
#ifdef _WIN32
    ChildSearch search;
    search.parent = (HWND)parent;
    search.pid = (DWORD)pid;
    EnumChildWindows(search.parent, collect_child, (LPARAM)&search);
    if (search.found.empty()){
        return false;
    }
    const HWND window = search.found.front();
    RECT inside = {0, 0, 0, 0};
    RECT outside = {0, 0, 0, 0};
    GetClientRect(window, &inside);
    GetClientRect(search.parent, &outside);
    if (child_size != nullptr){
        *child_size = QSize(inside.right - inside.left, inside.bottom - inside.top);
    }
    if (parent_size != nullptr){
        *parent_size = QSize(outside.right - outside.left, outside.bottom - outside.top);
    }
    if (visible != nullptr){
        *visible = IsWindowVisible(window) != 0;
    }
    if (child_style != nullptr){
        *child_style = (GetWindowLongW(window, GWL_STYLE) & WS_CHILD) != 0;
    }
    return true;
#else
    (void)parent;
    (void)pid;
    (void)child_size;
    (void)parent_size;
    (void)visible;
    (void)child_style;
    return false;
#endif
}

int count_child_windows(quintptr parent, qint64 pid){
#ifdef _WIN32
    ChildSearch search;
    search.parent = (HWND)parent;
    search.pid = (DWORD)pid;
    EnumChildWindows(search.parent, collect_child, (LPARAM)&search);
    return (int)search.found.size();
#else
    (void)parent;
    (void)pid;
    return 0;
#endif
}


//  ---------------------------------------------------------------------
//  The probe: a window that is a colour, in the window it was given
//  ---------------------------------------------------------------------

namespace{

//  Where the probe writes what is typed in its field (for the test to read).
QString probe_text_file(qint64 pid){
    return QDir::temp().filePath("aiplaysall-embed-probe-" + QString::number(pid) + ".txt");
}
//  The field of the probe, in its window (pixels): at the bottom right, away from where the test looks at the colour.
const QRect PROBE_FIELD(560, 440, 280, 44);

//  The probe on a real page of the setup (AIPLAYSALL_EMBED_PROBE_PAGE=pi-card): where the first field of the page is on the
//  screen ("x y"), for the test to click in it.
QString probe_field_file(qint64 pid){
    return QDir::temp().filePath("aiplaysall-embed-probe-" + QString::number(pid) + ".field");
}
void write_probe_file(const QString& path, const QString& text){
    QFile out(path);
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        out.write(text.toUtf8());
    }
}

//  The setup itself, in the window it was given, on the page "pi-card": the page of the SD card of the Raspberry Pi, with
//  its fields (in v0.2.0.58 nothing could be typed in them in the main window). Where its first field is, and what is in it, go to files.
int run_embed_probe_page(const QString& page){
    const qint64 pid = QCoreApplication::applicationPid();
    const QString text_file = probe_text_file(pid);
    const QString field_file = probe_field_file(pid);
    QFile::remove(text_file);
    QFile::remove(field_file);
    QTimer watch;
    watch.setInterval(200);
    QObject::connect(&watch, &QTimer::timeout, [&]{
        QLineEdit* first = nullptr;
        QPoint first_at;
        for (QWidget* top : QApplication::topLevelWidgets()){
            if (!top->isVisible()){
                continue;
            }
            for (QLineEdit* edit : top->findChildren<QLineEdit*>()){
                if (!edit->isVisible() || !edit->isEnabled() || edit->isReadOnly() || edit->echoMode() != QLineEdit::Normal){
                    continue;
                }
                const QPoint at = edit->mapToGlobal(edit->rect().center());
                if (first == nullptr || at.y() < first_at.y() || (at.y() == first_at.y() && at.x() < first_at.x())){
                    first = edit;
                    first_at = at;
                }
            }
        }
        if (first != nullptr){
            write_probe_file(field_file, QString("%1 %2").arg(first_at.x()).arg(first_at.y()));
            write_probe_file(text_file, first->text());
        }
    });
    watch.start();
    SetupRequest request;
    request.ask_board = true;
    request.start_page = page;
    global_logger_tagged().log("Embedding probe: the setup, on the page " + page.toStdString() + ".");
    run_setup(request);
    return 0;
}

//  Where the probe of the settings writes what Qt and Windows say about the keyboard, a line each time it changes.
QString probe_state_file(qint64 pid){
    return QDir::temp().filePath("aiplaysall-embed-probe-" + QString::number(pid) + ".state");
}
QString describe_object(const QObject* object){
    if (object == nullptr){
        return "none";
    }
    QString name = object->metaObject()->className();
    if (!object->objectName().isEmpty()){
        name += " '" + object->objectName() + "'";
    }
    return name;
}

}

bool is_embed_settings_probe(int argc, char* argv[]){
    bool probe = false;
    for (int c = 1; c < argc; c++){
        if (std::strcmp(argv[c], EMBED_PROBE_OPTION) == 0){
            probe = true;
        }
    }
    return probe && qEnvironmentVariable("AIPLAYSALL_EMBED_PROBE_PAGE") == "settings";
}

void start_embed_settings_probe(){
    const qint64 pid = QCoreApplication::applicationPid();
#ifdef _WIN32
    start_key_watch(probe_keys_file(pid));
#endif
    const QString text_file = probe_text_file(pid);
    const QString field_file = probe_field_file(pid);
    const QString state_file = probe_state_file(pid);
    QFile::remove(text_file);
    QFile::remove(field_file);
    QFile::remove(state_file);
    global_logger_tagged().log("Embedding probe: the main window, with the search of the settings.");
    QTimer* watch = new QTimer(QCoreApplication::instance());
    watch->setInterval(100);
    auto last = std::make_shared<QString>();
    auto lines = std::make_shared<int>(0);
    QObject::connect(watch, &QTimer::timeout, [=]{
        QLineEdit* search = nullptr;
        for (QWidget* top : QApplication::topLevelWidgets()){
            if (!top->isVisible()){
                continue;
            }
            for (QLineEdit* edit : top->findChildren<QLineEdit*>("ppOptionsSearch")){
                if (edit->isVisible() && edit->isEnabled()){
                    search = edit;
                }
            }
        }
        if (search != nullptr){
            const QPoint at = search->mapToGlobal(search->rect().center());
            write_probe_file(field_file, QString("%1 %2").arg(at.x()).arg(at.y()));
            write_probe_file(text_file, search->text());
        }
        //  Where the keyboard is, for Qt and for Windows.
        QString state = QString("Qt: focus window %1, active window %2, focus widget %3; the search %4")
            .arg(QGuiApplication::focusWindow() == nullptr ? QString("none") : "'" + QGuiApplication::focusWindow()->title() + "' (" + describe_object(QGuiApplication::focusWindow()) + ")")
            .arg(describe_object(QApplication::activeWindow()))
            .arg(describe_object(QApplication::focusWidget()))
            .arg(search == nullptr ? QString("is not there") : (search->hasFocus() ? QString("has the focus") : QString("has no focus")));
#ifdef _WIN32
        if (search != nullptr){
            state += QString("; Windows: focus 0x%1, the window of the search 0x%2, foreground 0x%3")
                .arg((qulonglong)(quintptr)GetFocus(), 0, 16)
                .arg((qulonglong)search->window()->winId(), 0, 16)
                .arg((qulonglong)(quintptr)GetForegroundWindow(), 0, 16);
        }
#endif
        if (state != *last && *lines < 40){
            *last = state;
            (*lines)++;
            QFile out(state_file);
            if (out.open(QIODevice::WriteOnly | QIODevice::Append)){
                out.write((state + "\n").toUtf8());
            }
        }
    });
    watch->start();
}

namespace{

class ProbeWindow : public QWidget{
public:
    ProbeWindow()
        : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint)
    {
        setWindowTitle("AIPlaysAll embedding probe");
        //  A field, as the pages of an installation have them: what is typed in it is written to a file.
        QLineEdit* field = new QLineEdit(this);
        field->setGeometry(PROBE_FIELD);
        const QString file = probe_text_file(QCoreApplication::applicationPid());
        QFile::remove(file);
        connect(field, &QLineEdit::textChanged, this, [file](const QString& text){
            QFile out(file);
            if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                out.write(text.toUtf8());
            }
        });
    }
protected:
    virtual void paintEvent(QPaintEvent*) override{
        QPainter painter(this);
        painter.fillRect(rect(), QColor(200, 30, 30));
        painter.setPen(Qt::white);
        QFont font = painter.font();
        font.setPixelSize(32);
        painter.setFont(font);
        painter.drawText(rect(), Qt::AlignCenter, "an installation, embedded");
    }
};

}

int run_embed_probe(QApplication& application){
    Logger& logger = global_logger_tagged();
#ifdef _WIN32
    start_key_watch(probe_keys_file(QCoreApplication::applicationPid()));
#endif
    const QString page = qEnvironmentVariable("AIPLAYSALL_EMBED_PROBE_PAGE");
    if (!page.isEmpty()){
        if (!is_embedded()){
            logger.log("Embedding probe: no window was given, or it is not there.");
            return 2;
        }
        return run_embed_probe_page(page);
    }
    ProbeWindow window;
    const bool embedded = embed_instance_window(&window);
    logger.log(std::string("Embedding probe: ") + (embedded ? "the window is a child of the window it was given." : "no window was given, or it is not there."));
    if (!embedded){
        return 2;
    }
    window.show();
    keyboard_on_click(&window);

    //  As an installation does, when it is not the first: a link that the main
    //  window can ask to close it on, and a status that says it runs (the
    //  main window shows that in its list).
    std::unique_ptr<InstanceLink> link;
    std::unique_ptr<QTimer> report;
    const std::string id = current_instance();
    if (id != MAIN_INSTANCE){
        link = std::make_unique<InstanceLink>(
            instance_link_name(shared_base_path(), QString::fromStdString("i" + id)),
            [&application](const QString& command){
                if (command == "close"){
                    QMetaObject::invokeMethod(&application, []{
                        QCoreApplication::quit();
                    }, Qt::QueuedConnection);
                }
            }
        );
        const QString folder = InstanceRegistry(shared_base_path()).folder(QString::fromStdString(id));
        const qint64 pid = QCoreApplication::applicationPid();
        auto write = [folder, pid]{
            write_instance_report_to(folder, pid, QDateTime::currentMSecsSinceEpoch(), "games", "Embedding probe", QImage());
        };
        write();
        report = std::make_unique<QTimer>();
        report->setInterval(1000);
        QObject::connect(report.get(), &QTimer::timeout, report.get(), write);
        report->start();
    }

    //  A minute at most, for a probe that nobody asked to go. (It goes when the
    //  window it was given goes: see start_guard().)
    QTimer watch;
    watch.setInterval(250);
    int ticks = 0;
    QObject::connect(&watch, &QTimer::timeout, &application, [&]{
        ticks++;
        if (ticks > 240){
            application.quit();
        }
    });
    watch.start();
    application.exec();
    logger.log("Embedding probe: ended.");
    return 0;
}


//  ---------------------------------------------------------------------
//  The test: a window, a probe in it, and what Windows says about both
//  ---------------------------------------------------------------------

namespace{

[[maybe_unused]] void wait_for(int msec){
    QEventLoop loop;
    QTimer::singleShot(msec, &loop, &QEventLoop::quit);
    loop.exec();
}

}

#ifdef _WIN32
namespace{

//  Input as a person gives it: through Windows, to whatever window has the keyboard.
void click_on_screen(const QPoint& at){
    SetCursorPos(at.x(), at.y());
    INPUT click[2] = {};
    click[0].type = INPUT_MOUSE;
    click[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    click[1].type = INPUT_MOUSE;
    click[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, click, sizeof(INPUT));
}
void press_keys(std::initializer_list<WORD> keys){
    for (const WORD key : keys){
        INPUT press[2] = {};
        press[0].type = INPUT_KEYBOARD;
        press[0].ki.wVk = key;
        press[1].type = INPUT_KEYBOARD;
        press[1].ki.wVk = key;
        press[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, press, sizeof(INPUT));
        wait_for(80);
    }
}
QString read_probe_file(const QString& path){
    QFile in(path);
    return in.open(QIODevice::ReadOnly) ? QString::fromUtf8(in.readAll()) : QString();
}

//  As the main window does (AIPlaysAll_Host.cpp): when it is active again, the keyboard goes to the installation in it.
class GiveKeyboardOnActivation : public QObject{
public:
    GiveKeyboardOnActivation(QWidget& host, QWidget& place, qint64 pid)
        : QObject(&host), m_host(host), m_place(place), m_pid(pid)
    {
        host.installEventFilter(this);
    }
    virtual bool eventFilter(QObject* object, QEvent* event) override{
        if (object == &m_host && event->type() == QEvent::ActivationChange && m_host.isActiveWindow()){
            QTimer::singleShot(0, this, [this]{
                focus_child_window((quintptr)m_place.winId(), m_pid);
            });
        }
        return false;
    }
private:
    QWidget& m_host;
    QWidget& m_place;
    qint64 m_pid;
};

}

ProbePageTyping type_in_probe_page(qint64 pid, QWidget& host, const QString& picture_path){
    ProbePageTyping out;
    start_key_watch(QString());
    //  Where the keyboard went: what this process (the main window) and the installation got.
    auto diagnose = [&](const QString& when){
        if (g_key_watch != nullptr){
            for (const QString& line : g_key_watch->take()){
                out.notes << when + ", main window: " + line;
            }
        }
        const QString keys = read_probe_file(probe_keys_file(pid));
        QFile::remove(probe_keys_file(pid));
        for (const QString& line : keys.split('\n', Qt::SkipEmptyParts)){
            out.notes << when + ", installation: " + line;
        }
        const QString state = read_probe_file(probe_state_file(pid));
        QFile::remove(probe_state_file(pid));
        for (const QString& line : state.split('\n', Qt::SkipEmptyParts)){
            out.notes << when + ", installation: " + line;
        }
    };
    //  The page is there, with its fields.
    for (int tries = 0; tries < 300 && out.field.isEmpty(); tries++){
        wait_for(200);
        out.field = read_probe_file(probe_field_file(pid));
    }
    wait_for(1500);     //  (The page has come in.)
    out.field = read_probe_file(probe_field_file(pid));
    const QStringList numbers = out.field.split(' ');
    out.found = numbers.size() == 2;
    if (!out.found){
        return out;
    }
    const QPoint at(numbers[0].toInt(), numbers[1].toInt());
    if (!picture_path.isEmpty()){
        if (QScreen* screen = host.screen()){
            const QPoint origin = host.mapToGlobal(QPoint(0, 0));
            screen->grabWindow(0, origin.x(), origin.y(), host.width(), host.height()).toImage().save(picture_path);
        }
    }

    //  1. The main window is in front: a click in the field, End, and three letters.
    host.raise();
    host.activateWindow();
    SetForegroundWindow((HWND)host.winId());
    wait_for(400);
    out.before = read_probe_file(probe_text_file(pid));
    diagnose("before");
    click_on_screen(at);
    wait_for(500);
    press_keys({VK_END, (WORD)'K', (WORD)'E', (WORD)'Y'});
    for (int tries = 0; tries < 20 && !out.front.endsWith("key", Qt::CaseInsensitive); tries++){
        wait_for(150);
        out.front = read_probe_file(probe_text_file(pid));
    }
    diagnose("1");

    //  2. Another window was in front: the click brings the main window back, and the typing still arrives.
    QWidget other(nullptr, Qt::Window);
    other.setWindowTitle("AIPlaysAll embedding test: another program");
    other.resize(300, 200);
    if (QScreen* screen = host.screen()){
        const QRect free = screen->availableGeometry();
        other.move(free.right() - 320, free.bottom() - 240);
    }
    other.show();
    other.raise();
    other.activateWindow();
    SetForegroundWindow((HWND)other.winId());
    wait_for(600);
    click_on_screen(at);
    wait_for(600);
    press_keys({VK_END, (WORD)'P', (WORD)'I'});
    for (int tries = 0; tries < 20 && !out.after_other.endsWith("pi", Qt::CaseInsensitive); tries++){
        wait_for(150);
        out.after_other = read_probe_file(probe_text_file(pid));
    }
    diagnose("2");
    other.hide();
    return out;
}

namespace{

//  The real page of the SD card of the Raspberry Pi, in a main window: a click in its first field and typing arrive
//  there, also when the main window was not in front (another program was) before the click.
//  page: "pi-card" (the setup on that page) or "settings" (the program itself, its main window with the settings open:
//  the search of the settings, where nothing could be typed in v0.2.0.79). what: what it is called in the checks.
template <typename Check>
void page_typing_test(Check& check, const QString& folder, const QString& page, const QString& what){
    QWidget host(nullptr, Qt::Window | Qt::FramelessWindowHint);
    host.resize(1280, 720);
    QWidget* place = new QWidget(&host);
    place->setAttribute(Qt::WA_NativeWindow, true);
    place->setGeometry(0, 0, 1280, 720);
    host.show();
    place->show();
    host.raise();
    wait_for(300);
    const quintptr place_window = (quintptr)place->winId();

    QProcess child;
    child.setProgram(QCoreApplication::applicationFilePath());
    child.setArguments(QStringList{EMBED_PROBE_OPTION, EMBED_IN_OPTION, QString::number((qulonglong)place_window)});
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("AIPLAYSALL_EMBED_PROBE_PAGE", page);
    child.setProcessEnvironment(environment);
    child.setProcessChannelMode(QProcess::ForwardedChannels);
    child.start();
    check(child.waitForStarted(20000), what + ": starts as a process of its own");
    if (child.state() == QProcess::NotRunning){
        return;
    }
    const qint64 pid = child.processId();
    GiveKeyboardOnActivation give(host, *place, pid);

    const QString picture = folder.isEmpty() ? QString() : folder + "/embed-test-" + page + ".png";
    const ProbePageTyping typing = type_in_probe_page(pid, host, picture);
    check(typing.found, what + ": its field is there in the main window (" + (typing.field.isEmpty() ? QString("none") : typing.field) + ")");
    if (typing.found){
        check(typing.front.endsWith("key", Qt::CaseInsensitive),
            what + ": what is typed in the field arrives ('" + typing.before + "' became '" + typing.front + "')");
        check(typing.after_other.endsWith("pi", Qt::CaseInsensitive),
            what + ": after another program was in front, a click in the field and typing arrive ('" + typing.after_other + "')");
        if (!typing.front.endsWith("key", Qt::CaseInsensitive) || !typing.after_other.endsWith("pi", Qt::CaseInsensitive)){
            for (const QString& line : typing.notes){
                check(true, "  (where the keyboard went) " + line);
            }
        }
    }

    child.kill();
    child.waitForFinished(5000);
    QFile::remove(probe_text_file(pid));
    QFile::remove(probe_field_file(pid));
    host.hide();
}

}
#endif

int run_embed_test(QApplication& application, const QString& folder){
    (void)application;
    Logger& logger = global_logger_tagged();
    QStringList report;
    int wrong = 0;
    auto check = [&](bool fine, const QString& what){
        report << (fine ? "ok:     " : "FAILED: ") + what;
        if (!fine){
            wrong++;
            logger.log("Embedding test: FAILED: " + what.toStdString(), COLOR_RED);
        }
    };
    (void)check;
    auto finish = [&]() -> int{
        if (!folder.isEmpty()){
            QDir().mkpath(folder);
            QFile file(folder + "/embed-test.txt");
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                QTextStream(&file) << report.join("\n") << "\n";
            }
        }
        logger.log(
            wrong == 0
                ? "Embedding test: passed."
                : "Embedding test: " + std::to_string(wrong) + " failed.",
            wrong == 0 ? COLOR_BLUE : COLOR_RED
        );
        return wrong == 0 ? 0 : 1;
    };

#ifndef _WIN32
    report << "skipped: embedding is for Windows";
    return finish();
#else
    start_key_watch(QString());
    //  The main window, with a place in it for an installation.
    QWidget host(nullptr, Qt::Window | Qt::FramelessWindowHint);
    host.resize(900, 560);
    QWidget* place = new QWidget(&host);
    place->setAttribute(Qt::WA_NativeWindow, true);
    place->setGeometry(0, 0, 900, 560);
    host.show();
    place->show();
    host.raise();
    wait_for(300);
    const quintptr place_window = (quintptr)place->winId();

    //  The installation (the probe), told where its windows go.
    QProcess child;
    child.setProgram(QCoreApplication::applicationFilePath());
    child.setArguments(QStringList{EMBED_PROBE_OPTION, EMBED_IN_OPTION, QString::number((qulonglong)place_window)});
    child.setProcessChannelMode(QProcess::ForwardedChannels);
    child.start();
    check(child.waitForStarted(20000), "the probe starts as a process of its own");
    if (child.state() == QProcess::NotRunning){
        return finish();
    }
    const qint64 pid = child.processId();

    //  Its window is there, in the place we made.
    int children = 0;
    for (int tries = 0; tries < 150 && children == 0; tries++){
        wait_for(200);
        children = count_child_windows(place_window, pid);
    }
    check(children >= 1, "the probe has made a window, and it is a child of the place in this window (" + QString::number(children) + ")");
    if (children == 0){
        child.kill();
        child.waitForFinished(5000);
        return finish();
    }

    //  It is visible and fills the place.
    ChildSearch search;
    search.parent = (HWND)place_window;
    search.pid = (DWORD)pid;
    EnumChildWindows(search.parent, collect_child, (LPARAM)&search);
    const HWND window = search.found.front();
    RECT place_rect = {0, 0, 0, 0};
    RECT window_rect = {0, 0, 0, 0};
    bool fills = false;
    for (int tries = 0; tries < 50 && !fills; tries++){
        wait_for(100);
        if (GetClientRect(search.parent, &place_rect) && GetClientRect(window, &window_rect)){
            fills =
                std::abs((window_rect.right - window_rect.left) - (place_rect.right - place_rect.left)) <= 2 &&
                std::abs((window_rect.bottom - window_rect.top) - (place_rect.bottom - place_rect.top)) <= 2;
        }
    }
    check(IsWindowVisible(window) != 0, "its window is visible");
    check(fills, "its window is as large as the place (" +
        QString::number(window_rect.right - window_rect.left) + "x" + QString::number(window_rect.bottom - window_rect.top) + " in " +
        QString::number(place_rect.right - place_rect.left) + "x" + QString::number(place_rect.bottom - place_rect.top) + ")");
    check((GetWindowLongW(window, GWL_STYLE) & WS_CHILD) != 0, "it is a child window, with no frame and no place on the taskbar");

    //  The place follows when the window is made larger.
    host.resize(1000, 600);
    place->setGeometry(0, 0, 1000, 600);
    bool follows = false;
    for (int tries = 0; tries < 50 && !follows; tries++){
        wait_for(100);
        if (GetClientRect(search.parent, &place_rect) && GetClientRect(window, &window_rect)){
            follows =
                std::abs((window_rect.right - window_rect.left) - (place_rect.right - place_rect.left)) <= 2 &&
                std::abs((window_rect.bottom - window_rect.top) - (place_rect.bottom - place_rect.top)) <= 2;
        }
    }
    check(follows, "its window follows when the place is made larger");

    //  A click in a field of the probe gives it the keyboard: what is typed arrives there (and not in this window).
    {
        host.raise();
        host.activateWindow();
        SetForegroundWindow((HWND)host.winId());
        wait_for(300);
        const QPoint at = place->mapToGlobal(PROBE_FIELD.center());
        SetCursorPos(at.x(), at.y());
        INPUT click[2] = {};
        click[0].type = INPUT_MOUSE;
        click[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        click[1].type = INPUT_MOUSE;
        click[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput(2, click, sizeof(INPUT));
        wait_for(500);
        for (const WORD key : {(WORD)'K', (WORD)'E', (WORD)'Y'}){
            INPUT press[2] = {};
            press[0].type = INPUT_KEYBOARD;
            press[0].ki.wVk = key;
            press[1].type = INPUT_KEYBOARD;
            press[1].ki.wVk = key;
            press[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, press, sizeof(INPUT));
            wait_for(80);
        }
        QString typed;
        for (int tries = 0; tries < 20 && typed.isEmpty(); tries++){
            wait_for(150);
            QFile in(probe_text_file(pid));
            if (in.open(QIODevice::ReadOnly)){
                typed = QString::fromUtf8(in.readAll());
            }
        }
        QFile::remove(probe_text_file(pid));
        check(typed.compare("key", Qt::CaseInsensitive) == 0,
            "a click in a field of the probe gives it the keyboard: what is typed arrives (" + (typed.isEmpty() ? QString("nothing") : "'" + typed + "'") + ")");
        if (typed.compare("key", Qt::CaseInsensitive) != 0){
            for (const QString& line : g_key_watch->take()){
                report << "        (where the keyboard went) main window: " + line;
            }
            for (const QString& line : read_probe_file(probe_keys_file(pid)).split('\n', Qt::SkipEmptyParts)){
                report << "        (where the keyboard went) probe: " + line;
            }
        }
        QFile::remove(probe_keys_file(pid));
    }

    //  What is on the screen: red, as the probe paints it.
    wait_for(500);
    if (QScreen* screen = host.screen()){
        const QPoint origin = place->mapToGlobal(QPoint(0, 0));
        const QImage shot = screen->grabWindow(0, origin.x(), origin.y(), place->width(), place->height()).toImage();
        if (!folder.isEmpty()){
            QDir().mkpath(folder);
            shot.save(folder + "/embed-test.png");
        }
        const QColor color = shot.isNull() ? QColor() : shot.pixelColor(shot.width() / 4, shot.height() / 4);
        check(
            !shot.isNull() && color.red() > 150 && color.green() < 90 && color.blue() < 90,
            "the place is red on the screen, as the probe paints it (" +
                (shot.isNull() ? QString("no picture") : QString("%1,%2,%3").arg(color.red()).arg(color.green()).arg(color.blue())) + ")"
        );
    }else{
        check(false, "the window is on a screen");
    }

    //  The probe goes with the window it was given.
    host.close();
    place->hide();
    host.hide();
    delete place;
    //  The window of this process keeps answering while it waits: a window that
    //  is in another one is tied to it, and the one that holds it must not stand
    //  still while the other is busy with it.
    bool ended = false;
    for (int tries = 0; tries < 75 && !ended; tries++){
        wait_for(200);
        ended = child.state() == QProcess::NotRunning;
    }
    if (!ended){
        child.kill();
        child.waitForFinished(5000);
    }
    check(ended && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0,
        "the probe ends by itself when the window it was given goes (" +
        QString(ended ? ("exit code " + QString::number(child.exitCode())) : QString("it did not end")) + ")");

    page_typing_test(check, folder, "pi-card", "the page of the SD card");
    page_typing_test(check, folder, "settings", "the search of the settings");
    return finish();
#endif
}


}
}
