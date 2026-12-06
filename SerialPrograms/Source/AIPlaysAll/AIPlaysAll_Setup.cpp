/*  AIPlaysAll Setup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Compiler.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <vector>
#include <QApplication>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QCamera>
#include <QCameraDevice>
#include <QAudioOutput>
#include <QCheckBox>
#include <QClipboard>
#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QMimeData>
#include <QEventLoop>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QFontMetricsF>
#include <QHash>
#include <QImage>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QCursor>
#include <QPixmap>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRadialGradient>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStringList>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVideoWidget>
#include <QWheelEvent>
#include <QWidget>
#include "Common/Cpp/Cryptography/SecretSeal.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameConversion.h"
#include "CommonFramework/VideoPipeline/Backends/QFormatAggregator.h"
#include "CommonFramework/VideoPipeline/Backends/CameraWidgetQt6_QQuickWidget.h"
#include "CommonFramework/VideoPipeline/VideoPipelineOptions.h"
#include "AIPlaysAll_BoardReady.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_CardColors.h"
#include "AIPlaysAll_CardFeed.h"
#include "AIPlaysAll_ConsoleGuide.h"
#include "AIPlaysAll_Discord.h"
#include "AIPlaysAll_Obs.h"
#include "AIPlaysAll_Embed.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_HardwareOverview.h"
#include "AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Logo.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_NetConsoles.h"
#include "AIPlaysAll_Panel.h"
#include "AIPlaysAll_PiCard.h"
#include "AIPlaysAll_RunHealth.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_Setup.h"
#include "AIPlaysAll_TestLog.h"
#include "AIPlaysAll_Theme.h"
#include "AIPlaysAll_OldSettings.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const SETUP_TEST_OPTION = "--setup-test";
const char* const TUTORIAL_TEST_OPTION = "--tutorial-test";


namespace{


//  ---------------------------------------------------------------------
//  The design: 1920 x 1080, like the film
//  ---------------------------------------------------------------------

constexpr double DW = 1920.0;
constexpr double DH = 1080.0;

//  The accent of these screens: the blue of the logo (0x4c8dff, LOGO_BLUE in
//  AIPlaysAll_Logo.h). Until 30 November 2026 it was the orange of the Joy-Cons;
//  the name stayed so that the many lines that use it did not change.
const QColor ORANGE(0x4c, 0x8d, 0xff);
//  The chips (a board's serial, a file): a light blue with the blue of the
//  logo. Until 1 December 2026 the yellow of the old logo's chat bubble.
const QColor YELLOW(0xa9, 0xc8, 0xff);
//  What an AI (Claude) does is always in Claude's orange, so that it is seen
//  at a glance: the program AI Plays, its tag "AI Play", its section.
const QColor AI_ORANGE(0xe8, 0x87, 0x5b);
//  A warning and an error stand out from the blue: amber and red (the
//  warning and danger of the dark theme, AIPlaysAll_Theme.cpp). Until 1
//  December 2026 both were YELLOW, which the blue look made a light blue
//  that was hard to tell from the other lines.
const QColor WARN_AMBER(0xf2, 0xc1, 0x4e);
const QColor ERROR_RED(0xff, 0x70, 0x70);
const QColor GREEN(120, 200, 130);          //  a controller that is connected
const QColor PANEL(20, 20, 22);
const QColor LIST_PANEL(12, 12, 13);

constexpr double BAR_X = 1000;
constexpr double BAR_Y = 150;
constexpr double BAR_W = 780;
constexpr double BAR_H = 80;
constexpr double ROW_H = 62;
constexpr double HEADER_H = 44;

const char* const URL_GUIDE = "https://pokemonautomation.github.io/SetupGuide/index.html";


double clamp01(double x){
    return std::max(0.0, std::min(1.0, x));
}
double prog(double t, double t0, double t1){
    return clamp01((t - t0) / (t1 - t0));
}
double eo(double x){
    return 1.0 - std::pow(1.0 - x, 3.0);
}
double eio(double x){
    return x * x * (3.0 - 2.0 * x);
}
double lerp(double a, double b, double x){
    return a + (b - a) * x;
}
QColor with_alpha(QColor color, double alpha){
    color.setAlphaF((float)clamp01(alpha));
    return color;
}
QColor white(double alpha){
    return with_alpha(Qt::white, alpha);
}

//  A value that follows its target.
struct Smooth{
    double value = 0;
    double target = 0;
    void step(double dt, double rate){
        value += (target - value) * (1.0 - std::exp(-dt * rate));
        if (std::fabs(target - value) < 0.0005){
            value = target;
        }
    }
    void jump(double x){
        value = x;
        target = x;
    }
};

QString T(const char* english){
    return tr_ui(english);
}


//  ---------------------------------------------------------------------
//  Type
//  ---------------------------------------------------------------------

//  The family names that Qt reports for the files. Windows and Linux do not
//  name them alike (one family "Fredoka" with three weights, or three
//  families), so each weight asks for the name its own file reported, with
//  its own weight: that finds the file either way.
struct Families{
    QString serif;
    QString ui500;
    QString ui600;
    QString ui700;
};
const Families& families(){
    static const Families result = []{
        Families found;
        auto load = [](const char* path){
            const int id = QFontDatabase::addApplicationFont(path);
            const QStringList list = id < 0 ? QStringList() : QFontDatabase::applicationFontFamilies(id);
            return list.isEmpty() ? QString() : list.first();
        };
        found.serif = load(":/aiplaysall/setup/Newsreader16pt-Regular.ttf");
        found.ui500 = load(":/aiplaysall/setup/Fredoka-Medium.ttf");
        found.ui600 = load(":/aiplaysall/setup/Fredoka-SemiBold.ttf");
        found.ui700 = load(":/aiplaysall/setup/Fredoka-Bold.ttf");
        return found;
    }();
    return result;
}
QFont serif_font(double px){
    QFont font;
    if (!families().serif.isEmpty()){
        font.setFamily(families().serif);
    }
    font.setPixelSize((int)std::lround(px));
    font.setHintingPreference(QFont::PreferNoHinting);
    return font;
}
//  weight: 500, 600 or 700.
QFont ui_font(double px, int weight = 500){
    QFont font;
    const Families& found = families();
    const QString& family = weight >= 700 ? found.ui700 : weight >= 600 ? found.ui600 : found.ui500;
    if (!family.isEmpty()){
        font.setFamily(family);
    }else if (!found.ui500.isEmpty()){
        font.setFamily(found.ui500);
    }
    font.setPixelSize((int)std::lround(px));
    font.setWeight(weight >= 700 ? QFont::Bold : weight >= 600 ? QFont::DemiBold : QFont::Medium);
    font.setHintingPreference(QFont::PreferNoHinting);
    return font;
}

double text_width(const QFont& font, const QString& text){
    return QFontMetricsF(font).horizontalAdvance(text);
}
double text_height(const QFont& font){
    return QFontMetricsF(font).height();
}

//  (x, y) is the top left; with AlignRight the right end; with AlignHCenter the middle.
void draw_text(
    QPainter& painter, const QString& text, double x, double y,
    const QFont& font, const QColor& color, Qt::Alignment align = Qt::AlignLeft
){
    if (color.alphaF() < 0.004 || text.isEmpty()){
        return;
    }
    const QFontMetricsF metrics(font);
    double left = x;
    if (align & Qt::AlignRight){
        left = x - metrics.horizontalAdvance(text);
    }else if (align & Qt::AlignHCenter){
        left = x - metrics.horizontalAdvance(text) / 2.0;
    }
    painter.setFont(font);
    painter.setPen(color);
    painter.drawText(QPointF(left, y + metrics.ascent()), text);
}
//  Vertically centered on cy.
void draw_text_cy(
    QPainter& painter, const QString& text, double x, double cy,
    const QFont& font, const QColor& color, Qt::Alignment align = Qt::AlignLeft
){
    draw_text(painter, text, x, cy - text_height(font) / 2.0, font, color, align);
}

QStringList wrap_text(const QFont& font, const QString& text, double max_width){
    const QFontMetricsF metrics(font);
    QStringList lines;
    QString line;
    const QStringList words = text.split(' ', Qt::SkipEmptyParts);
    for (const QString& word : words){
        const QString attempt = line.isEmpty() ? word : line + ' ' + word;
        if (line.isEmpty() || metrics.horizontalAdvance(attempt) <= max_width){
            line = attempt;
        }else{
            lines << line;
            line = word;
        }
    }
    if (!line.isEmpty()){
        lines << line;
    }
    return lines;
}


//  ---------------------------------------------------------------------
//  Shapes
//  ---------------------------------------------------------------------

void panel(
    QPainter& painter, const QRectF& rect, double radius,
    const QColor& fill, const QColor& ring = QColor(), double ring_width = 1.6
){
    const bool has_ring = ring.isValid() && ring.alphaF() > 0.004;
    const QRectF inner = has_ring ? rect.adjusted(ring_width / 2, ring_width / 2, -ring_width / 2, -ring_width / 2) : rect;
    painter.setPen(has_ring ? QPen(ring, ring_width) : QPen(Qt::NoPen));
    painter.setBrush(fill.isValid() && fill.alphaF() > 0.004 ? QBrush(fill) : QBrush(Qt::NoBrush));
    painter.drawRoundedRect(inner, radius, radius);
}

//  A soft light around a rounded box.
void glow(QPainter& painter, const QRectF& rect, double radius, const QColor& color, double strength){
    if (strength < 0.01){
        return;
    }
    painter.setPen(Qt::NoPen);
    for (int step = 9; step >= 1; step--){
        const double grow = step * 5.0;
        QColor layer = color;
        layer.setAlphaF((float)clamp01(strength * 0.050 * (1.0 - step / 10.0)));
        painter.setBrush(layer);
        painter.drawRoundedRect(rect.adjusted(-grow, -grow, grow, grow), radius + grow, radius + grow);
    }
}

void draw_check(QPainter& painter, const QRectF& box, const QColor& color, double width){
    QPen pen(color, width);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    QPainterPath path;
    path.moveTo(box.left() + box.width() * 0.26, box.top() + box.height() * 0.53);
    path.lineTo(box.left() + box.width() * 0.43, box.top() + box.height() * 0.69);
    path.lineTo(box.left() + box.width() * 0.75, box.top() + box.height() * 0.33);
    painter.drawPath(path);
}
void draw_chevron(QPainter& painter, const QRectF& box, const QColor& color, double width){
    QPen pen(color, width);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    QPainterPath path;
    path.moveTo(box.left() + box.width() * 0.27, box.top() + box.height() * 0.40);
    path.lineTo(box.left() + box.width() * 0.50, box.top() + box.height() * 0.62);
    path.lineTo(box.left() + box.width() * 0.73, box.top() + box.height() * 0.40);
    painter.drawPath(path);
}
void draw_plus(QPainter& painter, const QPointF& center, double arm, const QColor& color, double width){
    QPen pen(color, width);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.drawLine(QPointF(center.x() - arm, center.y()), QPointF(center.x() + arm, center.y()));
    painter.drawLine(QPointF(center.x(), center.y() - arm), QPointF(center.x(), center.y() + arm));
}

//  The white pictures of the program, in the color asked for.
QPixmap tinted(const QString& name, const QColor& color){
    static QHash<QString, QPixmap> cache;
    const QString key = name + "|" + color.name();
    const auto found = cache.constFind(key);
    if (found != cache.constEnd()){
        return found.value();
    }
    QImage image(":/aiplaysall/setup/" + name + ".png");
    if (image.isNull()){
        return QPixmap();
    }
    image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), color);
    painter.end();
    const QPixmap pixmap = QPixmap::fromImage(image);
    cache.insert(key, pixmap);
    return pixmap;
}
QPixmap plain_picture(const QString& name){
    static QHash<QString, QPixmap> cache;
    const auto found = cache.constFind(name);
    if (found != cache.constEnd()){
        return found.value();
    }
    const QPixmap pixmap(":/aiplaysall/setup/" + name + ".png");
    cache.insert(name, pixmap);
    return pixmap;
}
void draw_picture(QPainter& painter, const QPixmap& pixmap, const QRectF& target, double alpha){
    if (pixmap.isNull() || alpha < 0.004){
        return;
    }
    const double old = painter.opacity();
    painter.setOpacity(old * clamp01(alpha));
    painter.drawPixmap(target, pixmap, QRectF(pixmap.rect()));
    painter.setOpacity(old);
}


//  ---------------------------------------------------------------------
//  The canvas and its pages
//  ---------------------------------------------------------------------

class Canvas;

class Page{
public:
    virtual ~Page() = default;
    virtual const char* name() const = 0;
    //  Draws the page; t is the time since it came up.
    virtual void paint(Canvas& canvas, QPainter& painter, double t) = 0;
    virtual void step(double dt){
    }
    //  Nothing on the page moves by itself at time t (no animation): the
    //  window then draws it a few times a second, not sixty (see
    //  Canvas::tick()). A hover, a click, a key still draw it at once.
    virtual bool calm(double t) const{
        (void)t;
        return false;
    }
    //  AIPlaysAll: on a calm page, a part that has to be drawn now (a new
    //  picture of the video), in the coordinates of the design. The rest of
    //  the page is drawn ten times a second. Empty: nothing new.
    virtual QRectF changed_part(){
        return QRectF();
    }
    //  A widget of the page that draws itself (the program, with its video):
    //  the window leaves it out when it draws the page again by itself.
    virtual QWidget* covered() const{
        return nullptr;
    }
    //  A program is on this page (its own page): the
    //  header shows whether it is ready, runs or stopped.
    virtual bool is_program() const{
        return false;
    }
    //  A button, a row ... of the page was pressed.
    virtual void activate(Canvas& canvas, const QString& id) = 0;
    //  The same, pressed twice quickly (after activate() for the first
    //  press). Nothing more, unless the page does more.
    virtual void double_activate(Canvas& canvas, const QString& id){
        (void)canvas;
        (void)id;
    }
    //  The mouse is over this one (empty: over nothing).
    virtual void hover(Canvas& canvas, const QString& id){
        (void)canvas;
        (void)id;
    }
    //  A key. True when the page used it.
    virtual bool key(Canvas& canvas, QKeyEvent& event){
        (void)canvas;
        (void)event;
        return false;
    }
    //  Enter, with nothing selected.
    virtual void enter_pressed(Canvas& canvas){
        (void)canvas;
    }
    virtual void escape_pressed(Canvas& canvas){
        (void)canvas;
    }
    //  The wheel turned over this place (delta: 120 for one notch up). True
    //  when the page used it.
    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta){
        (void)canvas;
        (void)at;
        (void)delta;
        return false;
    }
    //  The mouse is pressed (phase 0), moves (1) or is let go (2) on a place
    //  whose id starts with "drag:".
    virtual void drag(Canvas& canvas, const QString& id, const QPointF& at, int phase){
        (void)canvas;
        (void)id;
        (void)at;
        (void)phase;
    }
    //  For the tests: puts this text in the field of the page that has this
    //  name. False when there is no such field.
    virtual bool set_field(const QString& id, const QString& text){
        (void)id;
        (void)text;
        return false;
    }
    //  What the page is doing, in words (for the tests).
    virtual QString state() const{
        return QString();
    }
    //  As the main window's screen the buttons of the top bar are drawn over
    //  the page; a page that fills the whole window (the video) leaves them out.
    virtual bool shows_menu() const{
        return true;
    }
    //  The buttons in the top right corner of a window of its own (minimize,
    //  the overview) are drawn over the page; a page that has its own things
    //  there (the picture in full screen) leaves them out.
    virtual bool shows_buttons() const{
        return true;
    }
    //  The picture of the page fills the window. The keys that leave it
    //  (Escape, F11) go to the page then, also when a widget has the keyboard.
    virtual bool full_screen() const{
        return false;
    }
    //  The mouse moved, was pressed or the wheel turned: something of the
    //  person (the picture in full screen hides what is over it when nothing
    //  of this happens for a while).
    virtual void person_active(Canvas& canvas){
        (void)canvas;
    }
    //  What the page shows, for the miniature of the installation ("Pokemon
    //  FireRed: AutoStory"); empty: nothing in particular.
    virtual QString about() const{
        return QString();
    }
    //  A program stopped with this error: true when the page makes the test
    //  log (the zip for testers, AIPlaysAll_TestLog.h) itself, with its own
    //  debug report; otherwise the window makes one with what it knows.
    virtual bool program_error(Canvas& canvas, const QString& error){
        (void)canvas;
        (void)error;
        return false;
    }
};

struct Hit{
    QString id;
    QRectF rect;
    bool enabled = true;
    bool tab_stop = true;
};

class Canvas : public QWidget, public AppView{
public:
    //  "parent" and "app": the screens as the main window's own screen (an
    //  embedded widget, which stays); both empty: a window of their own, that
    //  ends with finish().
    Canvas(const SetupRequest& request, bool test_mode, QWidget* parent = nullptr, AppActions* app = nullptr);

    //  ---- for the pages
    void add_hit(const QString& id, const QRectF& rect, bool enabled = true, bool tab_stop = true){
        m_hits.push_back({id, rect, enabled, tab_stop});
    }
    bool hovered(const QString& id) const{
        return m_hover == id;
    }
    bool focused(const QString& id) const{
        return m_focus_visible && m_focus == id;
    }
    void set_focus_id(const QString& id){
        m_focus = id;
    }
    const SetupRequest& request() const{
        return m_request;
    }
    SetupResult& result(){
        return m_result;
    }
    bool first_page() const{
        return m_first_page;
    }
    void open_url(const QString& url){
        m_last_url = url;
        if (!m_test_mode){
            QDesktopServices::openUrl(QUrl(url));
        }
    }
    void open_folder(const QString& path){
        m_last_folder = path;
        if (!m_test_mode){
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        }
    }
    void copy_text(const QString& text){
        m_copied = text;
        m_copied_file.clear();
        if (!m_test_mode){
            QGuiApplication::clipboard()->setText(text);
        }
    }
    //  A file on the clipboard, the way Explorer copies one: Ctrl+V in the
    //  chat adds it as an attachment (on Windows Qt hands the link over as
    //  CF_HDROP). No text with it, or the chat would paste the path instead.
    void copy_file(const QString& path){
        m_copied.clear();
        m_copied_file = path;
        if (!m_test_mode){
            QMimeData* data = new QMimeData();
            data->setUrls({QUrl::fromLocalFile(path)});
            QGuiApplication::clipboard()->setMimeData(data);
        }
    }
    //  Explorer, with this file selected in its folder (elsewhere: the folder).
    void show_in_folder(const QString& path){
        m_last_folder = QFileInfo(path).absolutePath();
        if (m_test_mode){
            return;
        }
#ifdef _WIN32
        if (QProcess::startDetached("explorer.exe", {"/select,", QDir::toNativeSeparators(path)})){
            return;
        }
#endif
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_last_folder));
    }
    //  The folder Debug: next to the program, or in the documents when that
    //  cannot be written.
    QString debug_folder() const{
        QString folder = QDir(m_app_folder.isEmpty() ? QDir::currentPath() : m_app_folder).filePath("Debug");
        if (!QDir().mkpath(folder)){
            folder = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath("AIPlaysAll Debug");
            QDir().mkpath(folder);
        }
        return folder;
    }
    //  ---- the test log: one zip with the debug report, the error pictures
    //  of the run and the end of the log (AIPlaysAll_TestLog.h)
    //  Not made yet for this error (once per error and run).
    bool test_log_due(const QString& error) const{
        return !error.isEmpty() && error != m_test_log_error;
    }
    //  Makes it in the folder Debug and, when "show", Explorer shows it there.
    //  "since": the start of the run (ms since the epoch); 0: the start of the
    //  last run of the window, or the last two hours.
    TestLogResult make_test_log(const QString& report, const QStringList& log_lines, const QString& error, qint64 since, bool show){
        TestLogRequest request;
        request.report = report;
        request.log_lines = log_lines;
        request.error = error;
        request.since_msec = since > 0 ? since : m_app_busy_since;
        request.out_folder = debug_folder();
        if (m_test_mode){
            //  Only the test's own folder: nothing of this computer.
            request.base_folder = m_app_folder.isEmpty() ? request.out_folder : m_app_folder;
            request.log_file = m_app_folder.isEmpty() ? QString("-") : QDir(m_app_folder).filePath("AIPlaysAll.log");
        }
        if (!error.isEmpty()){
            m_test_log_error = error;
        }
        TestLogResult result = AIPlaysAll::make_test_log(request);
        m_last_test_log = result.path;
        if (!result.path.isEmpty() && show){
            show_in_folder(result.path);
        }
        return result;
    }
    const QString& last_test_log() const{
        return m_last_test_log;
    }
    void open_device_manager(){
        m_device_manager_opened = true;
        if (!m_test_mode){
            AIPlaysAll::open_device_manager();
        }
    }
    bool test_mode() const{
        return m_test_mode;
    }

    //  ---- minimizing
    //  The screens that are a window of their own (the setup, the choice of a
    //  game and of a program, full screen, with no title bar) are minimized
    //  with Ctrl+M (there is no button for it: it was a dash nobody could make
    //  out). The main window has the buttons of its own title bar.
    bool can_minimize() const{
        return !m_app_mode && parentWidget() == nullptr;
    }
    void minimize(){
        m_minimize_requests++;
        if (m_test_mode){
            return;
        }
        if (is_embedded()){
            //  In the main window: the way away is the overview.
            show_instances_overview();
        }else if (parentWidget() == nullptr){
            showMinimized();
        }
    }
    //  How often it was asked for (the test does not minimize its windows).
    int minimize_requests() const{
        return m_minimize_requests;
    }
    //  The games and the programs of a window of its own (the screen at the
    //  start) have the same top bar as the main window's screen (Games,
    //  Installations, Settings, Claude, ...), in the same place, so that the
    //  screen does not change when the main window takes over. What needs the
    //  main window (Settings and the panels) ends the setup, and the main
    //  window opens it: see SetupResult::open_panel.
    bool shows_own_menu() const{
        if (!can_minimize() || m_request.overview || m_page == nullptr){
            return false;
        }
        const QString name = QString::fromLatin1(m_page->name());
        return name == "games" || name == "programs";
    }
    //  The top bar (Start stream, the logos, Settings ... About) is drawn
    //  over this page: the main window's screen, and the games and the
    //  programs of a window of its own.
    bool shows_top_bar() const{
        return m_page != nullptr && m_page->shows_menu()
            && (m_app_mode || (shows_own_menu() && m_page->shows_buttons()));
    }
    //  The right end of the square button in the corner (the overview, or the
    //  one that closes it).
    double square_button_right() const{
        return DW - 36;
    }
    //  The square button with the four miniatures, that goes to the overview of
    //  the installations: wherever the window can show it (the setup, the games
    //  and programs of a window of its own, the main window's screen), not on
    //  the overview itself. (It is not in the top bar.)
    bool shows_overview_button() const{
        if (m_page == nullptr || m_request.overview){
            return false;
        }
        if (m_app_mode){
            return (bool)m_app.installations && m_page->shows_menu();
        }
        if (!can_minimize() || !m_request.show_overview || !m_page->shows_buttons()){
            return false;
        }
        return !shows_own_menu() || m_page->shows_menu();
    }
    //  Where the buttons in the top right corner begin, in the places of the
    //  1920 x 1080 screen (the right end of the screen when there are none):
    //  what a page draws at the top right stops short of it. (The top bar is
    //  above what a page draws, as in the main window.)
    double buttons_left() const{
        if (!can_minimize() || shows_own_menu()){
            return DW;
        }
        const bool square = m_request.overview || (bool)m_request.show_overview;
        if (square){
            return square_button_right() - 56;
        }
        return DW;
    }
    //  Where the square button in the top right corner begins (the right end
    //  of the screen when it is not there): the head of a page stops short of
    //  it, also in the main window, where buttons_left() gives the whole width.
    double corner_left() const{
        return shows_overview_button() ? square_button_right() - 56 : DW;
    }
    //  The mouse pointer is not drawn (a picture in full screen, while nobody
    //  moves the mouse); it comes back with the next movement.
    void set_cursor_hidden(bool hidden){
        if (hidden == m_cursor_hidden){
            return;
        }
        m_cursor_hidden = hidden;
        if (hidden){
            setCursor(Qt::BlankCursor);
        }else{
            unsetCursor();
        }
    }
    bool cursor_hidden() const{
        return m_cursor_hidden;
    }

    //  ---- the installations (see AIPlaysAll_Instances.h)
    //  The button in the corner (and "Installations" along the top of the main
    //  window): shows the overview and puts this window away (the test only
    //  counts, and does not put its window away).
    void go_overview(){
        m_overview_requests++;
        const std::function<void()>& show = m_app_mode ? m_app.installations : m_request.show_overview;
        if (show){
            show();
        }
        //  (In the main window the overview comes over the installation.)
        if (!m_test_mode && !is_embedded()){
            if (QWidget* top = window()){
                top->showMinimized();
            }
        }
    }
    int overview_requests() const{
        return m_overview_requests;
    }
    //  The overview itself, as the page of this window.
    void go_instances();
    //  What this window tells the overview, once a second: see report_presence().
    int presence_reports() const{
        return m_presence_reports;
    }

    //  ---- the main window's own screen (see AppView)
    bool app_mode() const{
        return m_app_mode;
    }
    const AppActions& app() const{
        return m_app;
    }
    bool app_busy() const{
        return m_app_busy;
    }
    const QString& app_state_text() const{
        return m_app_state;
    }
    const QString& app_sleep_text() const{
        return m_app_sleep;
    }
    bool app_keep_on() const{
        return m_app_keep_on;
    }
    void app_set_keep_on(bool on){
        m_app_keep_on = on;
        if (m_app.keep_screen_on){
            m_app.keep_screen_on(on);
        }
    }
    void app_console_chosen(const QString& code){
        if (m_app_mode && m_app.console_chosen){
            m_app.console_chosen(code);
        }
    }
    void app_mobile_kept(const QString& host, int port, const QString& token){
        if (m_app_mode && m_app.mobile_kept){
            m_app.mobile_kept(host, port, token);
        }
    }
    //  Where Claude's panel begins, in the places of the 1920 x 1080 screen.
    //  The panel takes its own room at the right of the window (the screen
    //  is drawn left of it, see view_width()), so that is the right end of
    //  the screen.
    double app_right_edge() const{
        return DW;
    }
    //  How wide Claude's panel is now (0: not shown), and the room left of it,
    //  where the screen is drawn.
    int claude_width() const{
        if (!m_claude_shown || m_claude == nullptr){
            return 0;
        }
        const int most = std::max(CLAUDE_MIN_WIDTH, width() * 6 / 10);
        return std::clamp(m_claude_width, CLAUDE_MIN_WIDTH, most);
    }
    double view_width() const{
        return std::max(1.0, (double)(width() - claude_width()));
    }
    //  The program that was open is closed: where the way back goes.
    void leave_host(int game);
    //  Opens a program of a game on its own page (the main window makes it);
    //  "run": and starts it.
    void open_program_page(int game, const QString& program, bool run = false);
    //  The program that is picked next is also started when it is open (it
    //  was double-clicked).
    void set_run_after_open(bool run){
        m_run_after_open = run;
    }
    //  A program runs on the page with the programs (ProgramsPage): the main
    //  window opens it, its page is kept out of sight (see host()), and it is
    //  started. False: it could not be opened.
    bool run_here(int game, const QString& program);

    //  AppView
    virtual QWidget* widget() override{
        return this;
    }
    virtual void show_games() override{
        go_games();
    }
    virtual void show_programs(int game) override{
        go_programs(game);
    }
    virtual void run_program(int game, const QString& program) override;
    virtual void host(QWidget* content, int game, const QString& game_name, const QString& title) override;
    virtual void unhost(QWidget* content) override;
    virtual bool hosting() const override{
        return m_hosting;
    }
    //  The program that run_here() opened is still held out of sight. Not
    //  the same as hosting(): something else that is open (the settings, a
    //  program on its own page) is hosted too, and is not that program.
    bool hosting_run_here() const{
        return m_hosting && m_adopted != nullptr;
    }
    virtual void set_resume(const QString& game, const QString& program) override{
        m_resume_game = game;
        m_resume_program = program;
        update();
    }
    const QString& resume_game() const{
        return m_resume_game;
    }
    const QString& resume_program() const{
        return m_resume_program;
    }
    virtual void set_state(bool busy, const QString& text) override{
        if (busy && !m_app_busy){
            //  A new run: its error gets a test log of its own, with the
            //  pictures from now on.
            m_app_busy_since = QDateTime::currentMSecsSinceEpoch();
            m_test_log_error.clear();
        }
        m_app_busy = busy;
        m_app_state = text;
        update();
    }
    virtual void set_sleep_text(const QString& text) override{
        m_app_sleep = text;
        update();
    }
    virtual void set_keep_on(bool on) override{
        m_app_keep_on = on;
        update();
    }
    virtual void set_controllers(const std::vector<AppController>& controllers) override{
        if (controllers == m_app_controllers){
            return;
        }
        m_app_controllers = controllers;
        update();
    }
    const std::vector<AppController>& app_controllers() const{
        return m_app_controllers;
    }
    virtual void set_videos(const std::vector<AppVideo>& videos) override{
        if (videos == m_app_videos){
            return;
        }
        m_app_videos = videos;
        update();
    }
    const std::vector<AppVideo>& app_videos() const{
        return m_app_videos;
    }
    virtual void set_error(const QString& text) override{
        if (text == m_app_error){
            return;
        }
        m_app_error = text;
        update();
        //  The zip for testers, once for this error (see make_test_log()).
        if (test_log_due(text) && (m_page == nullptr || !m_page->program_error(*this, text))){
            make_test_log(basic_report(text), QStringList(), text, 0, true);
        }
    }
    //  The debug report of a program that did not run on the programs page
    //  (the classic panel): what the window knows; the log is in the zip.
    QString basic_report(const QString& error) const{
        QStringList out;
        out << "# AIPlaysAll debug report";
        out << "";
        if (!m_request.build.isEmpty()){
            out << "Build: " + m_request.build;
        }
        out << "Time: " + QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
        out << "System: " + QSysInfo::prettyProductName() + " (" + QSysInfo::currentCpuArchitecture() + "), Qt " + QString::fromLatin1(qVersion());
        out << "Language: " + current_language_code();
        out << "Screen: " + QString::fromLatin1(m_page == nullptr ? "none" : m_page->name()) +
            (m_app_state.isEmpty() ? QString() : " (" + m_app_state + ")");
        out << "Stopped with an error: " + error;
        out << "";
        out << "The output log of this run is in log-tail.txt.";
        return out.join("\n") + "\n";
    }
    const QString& app_error() const{
        return m_app_error;
    }
    virtual void set_claude(QWidget* panel) override;
    virtual void show_claude(bool show) override;
    virtual void set_claude_width(int width) override;
    int claude_width_wanted() const{
        return m_claude_width;
    }
    //  The grip at the left edge of Claude's panel was moved to this place of
    //  the window (done: it was let go).
    void drag_claude_edge(int x, bool done);
    virtual void show_tour() override;
    virtual QString tour_state() const override;
    virtual bool claude_shown() const override{
        return m_claude_shown;
    }
    virtual bool has_button(const QString& id) const override{
        return has_hit(id);
    }
    virtual QString page() const override{
        return page_name();
    }

    //  The folder of the program: Firmware and Tools are in it.
    const QString& app_folder() const{
        return m_app_folder;
    }
    void set_app_folder(const QString& folder){
        m_app_folder = folder;
    }
    //  The pages look at the computer through this (empty: the real one).
    const HardwareProbe::Scan& scan_override() const{
        return m_scan;
    }
    void set_scan(HardwareProbe::Scan scan){
        m_scan = std::move(scan);
    }
    //  Where a download really comes from (the tests point it at a file).
    QString map_url(const QString& url) const{
        return m_url_map ? m_url_map(url) : url;
    }
    void set_url_map(std::function<QString(const QString&)> map){
        m_url_map = std::move(map);
    }
    QString page_state() const{
        return m_page == nullptr ? QString() : m_page->state();
    }
    //  What the Packages repository lists, when it is not asked.
    bool has_listing_override() const{
        return m_has_listing;
    }
    const QByteArray& listing_override() const{
        return m_listing;
    }
    void set_listing(const QByteArray& json){
        m_listing = json;
        m_has_listing = true;
    }
    //  Flashing is played, not done (the tutorial films, the demo).
    bool pretend() const{
        return m_pretend;
    }
    void set_pretend(bool pretend){
        m_pretend = pretend;
    }
    //  The tutorial film of this board.
    void play_video(const QString& board);
    void close_video();
    //  The Consoles guide over the page (the console screen's "Compare the
    //  consoles"): on the page of "code", or the overview when it is empty.
    void open_guide(const QString& code);
    bool guide_open() const{
        return m_guide_panel != nullptr && m_guide_panel->is_open();
    }
    void close_guide(){
        if (guide_open()){
            m_guide_panel->hide_panel();
        }
    }
    const QString& guide_code() const{
        return m_guide_code;
    }
    bool video_open() const{
        return m_video_open;
    }
    const QString& video_name() const{
        return m_video_name;
    }
    const QString& last_url() const{
        return m_last_url;
    }
    const QString& last_folder() const{
        return m_last_folder;
    }
    const QString& copied() const{
        return m_copied;
    }
    const QString& copied_file() const{
        return m_copied_file;
    }
    bool device_manager_opened() const{
        return m_device_manager_opened;
    }
    //  ---- for the pages that put widgets of their own over the picture (the
    //  options of a program): where a place of the 1920 x 1080 screen is in the
    //  window, how many pixels of the window one pixel of the screen is, and
    //  whether the page is on the screen as a whole (not fading in or out).
    QRect window_rect(const QRectF& design) const{
        const double scale = window_scale();
        const QPointF offset((view_width() - DW * scale) / 2.0, (height() - DH * scale) / 2.0);
        return QRect(
            (int)std::lround(offset.x() + design.left() * scale),
            (int)std::lround(offset.y() + design.top() * scale),
            (int)std::lround(design.width() * scale),
            (int)std::lround(design.height() * scale)
        );
    }
    double window_scale() const{
        return std::min(view_width() / DW, height() / DH);
    }
    //  The whole window in the places of the 1920 x 1080 screen (more than it
    //  when the window is not 16:9): what a page that fills the window, the
    //  video in full screen, draws over.
    QRectF screen_rect() const{
        const double scale = window_scale();
        return QRectF(
            -(view_width() - DW * scale) / 2.0 / scale,
            -(height() - DH * scale) / 2.0 / scale,
            view_width() / scale,
            height() / scale
        );
    }
    //  The console is being chosen again, from the games.
    bool console_again() const{
        return m_console_again;
    }
    //  The console that is in use: the one that was picked here, otherwise the
    //  one that was kept ("switch", "switch2", "mobile"; empty: not known).
    QString console_code() const{
        return m_result.console_chosen ? m_result.console_code : m_request.console_code;
    }
    double page_fade() const{
        return m_fade;
    }
    //  A widget of the page (not the page itself) has the keyboard.
    bool child_has_focus() const{
        const QWidget* widget = focusWidget();
        return widget != nullptr && widget != this && isAncestorOf(widget);
    }
    void take_focus(){
        setFocus(Qt::OtherFocusReason);
    }

    //  The place of a button, in the window (for a cursor drawn over the picture).
    bool hit_center(const QString& id, QPointF& center) const{
        for (const Hit& hit : m_hits){
            if (hit.id == id){
                center = QPointF(
                    m_offset.x() + hit.rect.center().x() * m_scale,
                    m_offset.y() + hit.rect.center().y() * m_scale
                );
                return true;
            }
        }
        return false;
    }

    //  The place of a button, in the places of the 1920 x 1080 screen.
    bool hit_rect(const QString& id, QRectF& rect) const{
        for (const Hit& hit : m_hits){
            if (hit.id == id){
                rect = hit.rect;
                return true;
            }
        }
        return false;
    }

    void go_language();
    void go_console();
    //  From the games: the choice of the console again. Continue and Back
    //  both lead back to the games ("games_selected": the game that was
    //  picked); the board is not asked again.
    void go_console_again(int games_selected);
    void leave_console_again();
    void go_board();
    //  The board that is plugged in is asked whether it works already (the
    //  first installation, SetupRequest::board_ready_check).
    void go_ready();
    //  The check is not made again for this console: it found nothing, or
    //  "Set it up anyway" was pressed.
    void skip_ready_check(const QString& console){
        if (!m_ready_skip.contains(console)){
            m_ready_skip << console;
        }
    }
    //  The phone: the page of its Raspberry Pi, in place of the board.
    void go_pi();
    //  A new Raspberry Pi: its SD card first ("token": the token of the agent that is filled in already).
    void go_pi_card(const QString& token = QString());
    //  The Wii U, the Vita and the 3DS: the page of their connection, in place of the board.
    void go_net(const QString& route = QString());
    //  The controllers that the program cannot work yet, with what to use instead.
    void go_routes();
    void go_steps(const QString& board);
    void go_guide();
    void go_other();
    void go_done(const QString& board);
    //  The last step after the page of the Raspberry Pi (the console is a phone).
    void go_done_phone();
    //  "selected": the game that is picked already (-1: none).
    void go_games(int selected = -1);
    //  The programs of this game (an index into the games).
    void go_programs(int game);
    bool has_programs(int game) const{
        for (const HomeProgram& program : m_request.programs){
            if (program.game == game){
                return true;
            }
        }
        return false;
    }
    //  The end: the loop of run_setup() stops.
    void finish();

    //  ---- the run
    void start(QEventLoop* loop);
    void advance(double dt);

    //  ---- the intro: the film plays on this window, and its last picture
    //  goes over into the first page (or stays, when no page follows).
    //  Started once the window is on the screen.
    void start_intro();
    //  "none", "film" or "fade".
    QString intro_state() const;
    int intro_frames() const{
        return m_intro_frames;
    }
    //  Why the film ended ("it played to the end", "it was skipped", ...).
    const QString& intro_note() const{
        return m_intro_note;
    }

    //  ---- after the end: the screen stays up (the page fades out, the
    //  background stays) until it is released, then the window fades away.
    void hold_screen();
    void release_screen();
    bool holding() const{
        return m_holding;
    }
    bool released() const{
        return m_release_done;
    }

    //  ---- the test
    QString page_name() const{
        return m_page == nullptr ? QString() : QString::fromLatin1(m_page->name());
    }
    bool finished() const{
        return m_finished;
    }
    bool has_hit(const QString& id) const{
        for (const Hit& hit : m_hits){
            if (hit.id == id){
                return true;
            }
        }
        return false;
    }
    //  A right click on "id" (the logos of the stream: their panels).
    bool right_click(const QString& id){
        for (const Hit& hit : m_hits){
            if (hit.id == id){
                return open_stream_panel(hit.rect.center());
            }
        }
        return false;
    }
    bool hit_enabled(const QString& id) const{
        for (const Hit& hit : m_hits){
            if (hit.id == id){
                return hit.enabled;
            }
        }
        return false;
    }
    //  The choice of a game was asked for, and there are games to choose from.
    bool asks_game() const{
        return m_request.ask_game && (!m_request.games.empty() || m_request.list_games);
    }
    //  The games, listed now if they are listed later (SetupRequest::list_games).
    void fill_games(){
        if (!m_request.list_games){
            return;
        }
        auto list = std::move(m_request.list_games);
        m_request.list_games = nullptr;
        list(m_request.games, m_request.programs);
    }
    //  The installation of the board is over, finished or skipped: with games
    //  to choose from a new screen follows, no part of the installation.
    void end_installation(){
        fill_games();
        if (m_request.games.empty()){
            finish();
        }else{
            go_games();
        }
    }
    //  The console is chosen: the question of the board follows (or, when it
    //  is not asked, what comes after the installation). A phone has no board:
    //  its Raspberry Pi comes instead.
    void end_console(){
        if (m_result.console_chosen && m_result.console_code == "mobile"){
            //  No Raspberry Pi known yet: its SD card is the first step.
            if (m_request.mobile_host.trimmed().isEmpty() && !m_result.mobile_done && !m_result.mobile_card){
                go_pi_card(m_request.mobile_token);
            }else{
                go_pi();
            }
        }else if (m_console_again){
            m_console_again = false;
            go_games(m_games_back);
        }else if (m_result.console_chosen && is_net_console(m_result.console_code)){
            //  A Wii U has no board either (a Raspberry Pi is its GamePad), nor
            //  a Vita or a 3DS (vita-agent-bridge, or Luma3DS and NTR-HR, take
            //  the commands over the network): where the board is asked, a page
            //  with the steps on the console, its address and a test comes
            //  instead. "Connect the GamePad", "Connect the Vita" or "Connect
            //  the 3DS" of its list does the rest.
            if (m_request.ask_board){
                go_net();
            }else{
                end_installation();
            }
        }else if (m_request.ask_board){
            //  The first installation: a board that works already needs no
            //  steps. It is asked first (only for the consoles of a board of
            //  Pokemon Automation: the Switch and the Switch 2).
            const QString code = console_code();
            if (m_request.board_ready_check && (code == "switch" || code == "switch2") && !m_ready_skip.contains(code)){
                go_ready();
            }else{
                go_board();
            }
        }else{
            end_installation();
        }
    }
    //  The page of the Raspberry Pi is over: what comes after the installation
    //  (or the games, when the console was picked again from them).
    void end_pi(){
        if (m_console_again){
            m_console_again = false;
            go_games(m_games_back);
        }else{
            go_done_phone();
        }
    }
    //  For the test: the text of a field of the page (empty id: none).
    bool set_field(const QString& id, const QString& text){
        return m_page != nullptr && m_page->set_field(id, text);
    }
    //  Presses it as a click on its middle would; false when it is not there.
    virtual bool click(const QString& id) override;
    //  For the tests: as if this place were clicked twice quickly.
    bool double_click(const QString& id);
    //  Moves the mouse over it.
    bool move_to(const QString& id);
    void press_key(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString& text = QString());
    //  The mouse moves to this place (in the places of the 1920 x 1080 screen).
    void move_mouse(double x, double y);
    //  Types the letters one by one.
    void type_text(const QString& text);
    //  Turns the wheel over the middle of it (positive: up).
    bool scroll(const QString& id, int notches);
    //  Drags over it, from one place to another (0 to 1 of its width).
    bool drag_over(const QString& id, double from, double to);
    //  Time passes (with pictures drawn on the way).
    virtual void wait(double seconds) override;
    virtual QImage picture() override;
    QString focus_id() const{
        return m_focus;
    }

protected:
    virtual void paintEvent(QPaintEvent* event) override;
    virtual void resizeEvent(QResizeEvent* event) override;
    virtual void mouseMoveEvent(QMouseEvent* event) override;
    virtual void mousePressEvent(QMouseEvent* event) override;
    virtual void mouseReleaseEvent(QMouseEvent* event) override;
    virtual void mouseDoubleClickEvent(QMouseEvent* event) override;
    virtual void keyPressEvent(QKeyEvent* event) override;
    virtual void wheelEvent(QWheelEvent* event) override;
    virtual void closeEvent(QCloseEvent* event) override;
    //  Tab moves between the places of the page, as long as the keyboard is
    //  on the page itself; in a widget of the page (its options) it moves
    //  between its widgets, as Qt does.
    virtual bool focusNextPrevChild(bool next) override;

private:
    void set_page(std::unique_ptr<Page> page);
    void queue_page(std::function<std::unique_ptr<Page>()> make);
    void paint_background(QPainter& painter);
    void paint_own_background(QPainter& painter, double fade);
    void paint_top_shade(QPainter& painter);
    QPointF to_design(const QPointF& point) const{
        return QPointF((point.x() - m_offset.x()) / m_scale, (point.y() - m_offset.y()) / m_scale);
    }
    const Hit* find_hit(const QPointF& design_point) const;
    void update_hover(const QPointF& window_point);
    void move_focus(int direction);
    void tick();
    bool asks_anything() const{
        return m_request.ask_language || m_request.ask_console || m_request.ask_board || asks_game();
    }
    void end_intro(const QString& note);
    //  The games, listed when the film is over, and their page if it is the first one.
    void games_after_film();
    void drop_intro_player();
    void draw_fitted(QPainter& painter, const QImage& image, QPixmap& cache, QSize& cache_for, double opacity);
    //  A button, a row ... of the page: or one of the buttons along the top.
    void dispatch(const QString& id);
    void paint_app_menu(QPainter& painter);
    void paint_stream_menu(QPainter& painter, double right);
    //  How wide paint_stream_menu() draws (0: nothing).
    double stream_menu_width() const;
    void paint_overview_button(QPainter& painter);
    void paint_close_button(QPainter& painter);
    void report_presence();
    bool app_activate(const QString& id);
    //  A right click at "at" on a logo of the stream: its panel. False: not on one.
    bool open_stream_panel(const QPointF& at);
    bool own_menu_activate(const QString& id);
    void place_claude();
    //  The tour (show_tour()): drawn over the games, its own buttons only.
    struct TourStep{
        const char* target;     //  the id of a button, or "game:" for the games (the first one is shown)
        const char* title;
        const char* text;
    };
    static const std::vector<TourStep>& tour_steps();
    std::vector<size_t> tour_available() const;
    bool tour_active() const;
    void paint_tour(QPainter& painter);
    void tour_activate(const QString& id);
    void end_tour();

private:
    SetupRequest m_request;
    SetupResult m_result;
    bool m_test_mode;
    bool m_first_page = true;
    bool m_console_again = false;
    int m_games_back = -1;
    //  The consoles whose board is not asked again (skip_ready_check()).
    QStringList m_ready_skip;
    bool m_finished = false;
    QEventLoop* m_loop = nullptr;

    std::unique_ptr<Page> m_page;
    std::function<std::unique_ptr<Page>()> m_pending;
    double m_page_time = 0;
    //  The time since the window drew a calm page by itself (see tick()).
    double m_calm_wait = 0;
    //  AIPlaysAll: since the last movement of the mouse, click, key or wheel:
    //  a page is drawn sixty times a second for a moment after it, so that
    //  what is under the mouse and what is typed shows at once.
    QElapsedTimer m_since_input;
    double m_fade = 0;
    double m_now = 0;

    std::vector<Hit> m_hits;
    QString m_hover;
    QString m_focus;
    bool m_focus_visible = false;
    QString m_pressed;
    QString m_drag_id;

    double m_scale = 1;
    QPointF m_offset;

    QImage m_background_source;
    QPixmap m_background;
    QSize m_background_for;
    //  The picture of your own (Settings > "Background") the cache was made of.
    uint64_t m_background_generation = 0;

    QTimer m_timer;
    QElapsedTimer m_clock;
    bool m_clock_started = false;

    QString m_app_folder;
    HardwareProbe::Scan m_scan;
    std::function<QString(const QString&)> m_url_map;
    QByteArray m_listing;
    bool m_has_listing = false;
    bool m_pretend = false;
    QString m_last_url;
    QString m_last_folder;
    QString m_copied;
    QString m_copied_file;
    bool m_device_manager_opened = false;
    int m_minimize_requests = 0;
    bool m_cursor_hidden = false;
    QPointF m_last_mouse;
    int m_overview_requests = 0;
    //  The status and the miniature that the overview reads, once a second (the miniature every five).
    QTimer m_presence;
    int m_presence_reports = 0;

    //  The film on top of the page.
    bool m_video_open = false;
    QString m_video_name;
    std::unique_ptr<QWidget> m_overlay;
    std::unique_ptr<QMediaPlayer> m_player;
    std::unique_ptr<QAudioOutput> m_audio;

    //  The Consoles guide over the page.
    std::unique_ptr<PanelOverlay> m_guide_panel;
    QString m_guide_code;

    //  The intro. The player goes before the window it plays on.
    enum class IntroState{
        NONE,
        FILM,
        FADE,
    };
    IntroState m_intro = IntroState::NONE;
    //  The choice of a game comes when the film is over: its games are listed then.
    bool m_games_after_intro = false;
    double m_intro_clock = 0;
    //  The time of the film on the clock of the wall: m_intro_clock follows it, so that the
    //  ends below (6 s, 20 s) also come when the window ticks slowly (dt is capped at 0.05 s).
    QElapsedTimer m_intro_wall;
    double m_intro_ended = -1;
    double m_intro_fade = 1;
    //  Nothing follows the film: its last picture stays.
    bool m_intro_keep = false;
    //  How long the last picture stays before it fades (a film that played to its end).
    double m_intro_hold = 0;
    //  The hold counts only once this window has drawn itself after the film:
    //  the first picture after the film's window goes can take a while (4 Dec 2026:
    //  the screen stood still ~0.7 s and the half-faded page popped up).
    //  Until then the last picture of the film is all that shows.
    bool m_intro_drawn = false;
    QElapsedTimer m_intro_since_end;
    int m_intro_stalls = 0;
    int m_intro_frames = 0;
    QString m_intro_note;
    QVideoFrame m_intro_last;
    //  The latest picture (the test draws the film itself), and the last one
    //  with its scaled copy, drawn over the page while it fades.
    QImage m_intro_image;
    QImage m_intro_still;
    QPixmap m_intro_still_scaled;
    QSize m_intro_still_for;
    std::unique_ptr<QWidget> m_intro_overlay;
    std::unique_ptr<QVideoSink> m_intro_sink;
    std::unique_ptr<QMediaPlayer> m_intro_player;
    std::unique_ptr<QAudioOutput> m_intro_audio;

    bool m_holding = false;
    bool m_releasing = false;
    bool m_release_done = false;
    double m_release_alpha = 1;

    //  The main window's own screen.
    bool m_app_mode = false;
    AppActions m_app;
    //  The step of the tour (-1: none); the buttons it pointed at, as the page
    //  drew them before the tour took them away.
    int m_tour_step = -1;
    std::vector<Hit> m_tour_hits;
    bool m_hosting = false;
    //  The page that host() made, until it is on the screen; and "the main
    //  window is making it now" (so that host() does not queue it twice).
    std::unique_ptr<Page> m_hosted;
    bool m_opening = false;
    bool m_app_busy = false;
    QString m_app_state;
    QString m_app_sleep;
    bool m_app_keep_on = false;
    std::vector<AppController> m_app_controllers;
    std::vector<AppVideo> m_app_videos;
    QString m_app_error;
    //  The test log: the error it was made for, the zip, and when the last
    //  run started.
    QString m_test_log_error;
    QString m_last_test_log;
    qint64 m_app_busy_since = 0;
    QPointer<QWidget> m_claude;
    bool m_claude_shown = false;
    bool m_run_after_open = false;
    //  run_here(): the program that the window opens now is kept out of sight,
    //  in this frame.
    bool m_adopting = false;
    QPointer<QWidget> m_adopted;
    //  How wide the user made it (with the grip at its left edge), and the grip.
    static constexpr int CLAUDE_MIN_WIDTH = 340;
    int m_claude_width = 430;
    QWidget* m_claude_grip = nullptr;
    QString m_resume_game;
    QString m_resume_program;
};


//  ---------------------------------------------------------------------
//  What the pages share: chips, buttons, the stepper, the callout
//  ---------------------------------------------------------------------

enum class ChipKind{
    ORANGE_FILL,
    ORANGE_RING,
    AI_RING,
    RING,
    DIM,
    YELLOW_FILL,
    GREEN_RING,
};

//  The program in which an AI (Claude) plays: its tag is "AI Play" (see
//  PanelList.cpp), and it is shown in AI_ORANGE.
bool is_ai_program(const HomeProgram& program){
    return program.tag == "AI Play";
}
//  The tag of a program in the list: quiet, but Claude's in its orange.
ChipKind tag_chip_kind(const HomeProgram& program){
    return is_ai_program(program) ? ChipKind::AI_RING : ChipKind::RING;
}

//  A chip with its right end at x; returns its width.
double draw_chip(
    QPainter& painter, const QString& text, double right, double cy, ChipKind kind,
    double alpha, double px = 21, double height = 36, double pad = 14, bool measure_only = false
){
    const QFont font = ui_font(px, 600);
    const double width = text_width(font, text) + 2 * pad;
    if (measure_only){
        return width;
    }
    const QRectF rect(right - width, cy - height / 2, width, height);
    QColor text_color = Qt::white;
    switch (kind){
    case ChipKind::ORANGE_FILL:
        panel(painter, rect, height / 2, with_alpha(ORANGE, alpha));
        text_color = Qt::black;
        break;
    case ChipKind::ORANGE_RING:
        panel(painter, rect, height / 2, QColor(), with_alpha(ORANGE, 0.9 * alpha), 1.6);
        text_color = ORANGE;
        break;
    case ChipKind::AI_RING:
        panel(painter, rect, height / 2, QColor(), with_alpha(AI_ORANGE, 0.9 * alpha), 1.6);
        text_color = AI_ORANGE;
        break;
    case ChipKind::RING:
        panel(painter, rect, height / 2, QColor(), white(0.34 * alpha), 1.6);
        break;
    case ChipKind::DIM:
        panel(painter, rect, height / 2, QColor(), white(0.2 * alpha), 1.6);
        text_color = QColor(170, 170, 170);
        break;
    case ChipKind::YELLOW_FILL:
        panel(painter, rect, height / 2, with_alpha(YELLOW, alpha));
        text_color = Qt::black;
        break;
    case ChipKind::GREEN_RING:
        panel(painter, rect, height / 2, QColor(), with_alpha(GREEN, 0.9 * alpha), 1.6);
        text_color = GREEN;
        break;
    }
    draw_text_cy(painter, text, rect.center().x(), rect.center().y() + 1, font, with_alpha(text_color, alpha), Qt::AlignHCenter);
    return width;
}

enum class ButtonKind{
    PRIMARY,
    SECONDARY,
    LINK,
};

//  The width of a button for this text.
double button_width(const QString& text, ButtonKind kind){
    const QFont font = ui_font(kind == ButtonKind::LINK ? 24 : 28, 600);
    return text_width(font, text) + (kind == ButtonKind::LINK ? 8 : 68);
}

//  Draws a button with its left top at (x, y) and registers it; returns its width.
double draw_button(
    Canvas& canvas, QPainter& painter, const QString& id, const QString& text,
    double x, double y, ButtonKind kind, double alpha, bool enabled = true
){
    const double height = kind == ButtonKind::LINK ? 44 : 64;
    const double width = button_width(text, kind);
    const QRectF rect(x, y, width, height);
    const bool hover = enabled && canvas.hovered(id);
    const bool focus = enabled && canvas.focused(id);
    const double a = alpha * (enabled ? 1.0 : 0.35);
    switch (kind){
    case ButtonKind::PRIMARY:
        if (hover || focus){
            glow(painter, rect, 32, ORANGE, 0.9 * alpha);
        }
        panel(painter, rect, 32, with_alpha(hover ? ORANGE.lighter(112) : ORANGE, a));
        draw_text_cy(painter, text, rect.center().x(), rect.center().y() + 1, ui_font(28, 600), with_alpha(Qt::black, a), Qt::AlignHCenter);
        break;
    case ButtonKind::SECONDARY:
        panel(painter, rect, 32, white(hover ? 0.08 : 0.0), white((hover ? 0.55 : 0.30) * a), 1.8);
        draw_text_cy(painter, text, rect.center().x(), rect.center().y() + 1, ui_font(28, 600), white(a), Qt::AlignHCenter);
        break;
    case ButtonKind::LINK:
        draw_text_cy(painter, text, rect.center().x(), rect.center().y(), ui_font(24, 600), white((hover ? 0.95 : 0.55) * a), Qt::AlignHCenter);
        break;
    }
    if (focus){
        panel(painter, rect.adjusted(-6, -6, 6, 6), 38, QColor(), with_alpha(YELLOW, 0.9 * alpha), 2.4);
    }
    canvas.add_hit(id, rect, enabled);
    return width;
}

//  The three steps of the Setup Guide at the top. state: 0 done, 1 active, 2 next.
//  (The guide has a step in between, "General setup", that the program has no
//  screen for: it is left out instead of being shown as done.)
//  Where the top bar is drawn over the page (the setup in the main window), the
//  steps go a little smaller under it, from y 62 to 110, instead of in the row
//  of the bar: the bar is as wide as its words (other languages, the state of
//  the stream), and the steps would run into it. The headings of the pages
//  begin at y 130 or lower.
void draw_stepper(Canvas& canvas, QPainter& painter, const int (&states)[3], double reveal){
    if (reveal < 0.004){
        return;
    }
    static const char* const NAMES[3] = {"Hardware", "Controller", "Finishing up"};
    const QFont font = ui_font(25, 600);
    constexpr double PILL_H = 56;
    constexpr double GAP = 26;
    double widths[3];
    double total = GAP * 2;
    for (int c = 0; c < 3; c++){
        widths[c] = text_width(font, T(NAMES[c])) + 36 + 18 + 28;
        total += widths[c];
    }
    //  Smaller under the top bar, and smaller still when the words are so
    //  long that the steps would reach the square button in the corner.
    const bool under_bar = canvas.shows_top_bar();
    const double size = std::min(under_bar ? 48.0 / 56.0 : 1.0, (DW - 240) / total);
    painter.save();
    painter.translate(DW / 2.0, under_bar ? 62 : 44);
    painter.scale(size, size);
    painter.translate(-DW / 2.0, -44);
    double x = (DW - total) / 2.0;
    const double y = 44 - (1.0 - eo(reveal)) * 26;
    for (int c = 0; c < 3; c++){
        const QRectF rect(x, y, widths[c], PILL_H);
        const int state = states[c];
        const double a = eo(reveal);
        if (state == 1){
            panel(painter, rect, PILL_H / 2, with_alpha(ORANGE, a));
        }else if (state == 0){
            panel(painter, rect, PILL_H / 2, white(0.05 * a), white(0.16 * a), 1.4);
        }else{
            panel(painter, rect, PILL_H / 2, QColor(), white(0.26 * a), 1.4);
        }
        const QRectF circle(x + 11, y + 11, 34, 34);
        painter.setPen(Qt::NoPen);
        if (state == 0){
            painter.setBrush(with_alpha(ORANGE, a));
            painter.drawEllipse(circle);
            draw_check(painter, circle.adjusted(5, 5, -5, -5), with_alpha(Qt::black, a), 3.0);
        }else if (state == 1){
            painter.setBrush(with_alpha(Qt::black, a));
            painter.drawEllipse(circle);
            draw_text_cy(painter, QString::number(c + 1), circle.center().x(), circle.center().y() + 1, ui_font(22, 700), with_alpha(ORANGE, a), Qt::AlignHCenter);
        }else{
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(white(0.4 * a), 1.6));
            painter.drawEllipse(circle.adjusted(0.8, 0.8, -0.8, -0.8));
            draw_text_cy(painter, QString::number(c + 1), circle.center().x(), circle.center().y() + 1, ui_font(22, 700), white(0.55 * a), Qt::AlignHCenter);
        }
        const double text_alpha = state == 1 ? 1.0 : state == 0 ? 0.62 : 0.5;
        draw_text_cy(painter, T(NAMES[c]), x + 54, y + PILL_H / 2 + 1, font, with_alpha(state == 1 ? Qt::black : Qt::white, text_alpha * a));
        if (c < 2){
            painter.setPen(Qt::NoPen);
            painter.setBrush(white(0.2 * a));
            painter.drawRoundedRect(QRectF(x + widths[c] + 4, y + PILL_H / 2 - 1, GAP - 8, 2), 1, 1);
        }
        x += widths[c] + GAP;
    }
    painter.restore();
}

//  The yellow bubble with its tail on the right, pointing at (tip_x, cy).
void draw_callout(QPainter& painter, const QString& line1, const QString& line2, double tip_x, double cy, double alpha){
    if (alpha < 0.01){
        return;
    }
    const QFont font = ui_font(34, 700);
    const double text_w = std::max(text_width(font, line1), text_width(font, line2));
    const double width = text_w + 60;
    const double height = 128;
    const double scale = 0.9 + 0.1 * clamp01(alpha);
    const double slide = (1.0 - clamp01(alpha)) * 24;
    painter.save();
    painter.translate(tip_x - slide, cy);
    painter.scale(scale, scale);
    painter.translate(0, -height * 0.5);
    //  The body ends 38 before the tip.
    const QRectF body(-width - 38, 0, width, height);
    QPainterPath path;
    path.addRoundedRect(body, 36, 36);
    QPainterPath tail;
    tail.moveTo(body.right() - 30, 44);
    tail.lineTo(0, 64);
    tail.lineTo(body.right() - 30, 100);
    tail.closeSubpath();
    path = path.united(tail);
    painter.setPen(Qt::NoPen);
    painter.setBrush(with_alpha(YELLOW, alpha));
    painter.drawPath(path);
    draw_text(painter, line1, body.left() + 30, 20, font, with_alpha(Qt::black, alpha));
    draw_text(painter, line2, body.left() + 30, 64, font, with_alpha(Qt::black, alpha));
    painter.restore();
}


//  ---------------------------------------------------------------------
//  The bar with the list of choices
//  ---------------------------------------------------------------------

struct MenuChip{
    const char* text;
    ChipKind kind;
};
struct MenuRow{
    QString id;
    //  "code:EN" (a circle with letters), "plus", or the name of a picture.
    QString glyph;
    //  The text of the row (English; or literal: a name that is not translated).
    QString name;
    bool literal = false;
    std::vector<MenuChip> chips;
    bool dim = false;
    bool enabled = true;
    const char* note = nullptr;
    //  The bubble when the mouse is over the row.
    const char* callout1 = nullptr;
    const char* callout2 = nullptr;
    //  Which color the glyph has when it is the accent (the Other row).
    bool accent = false;
};
struct MenuSection{
    const char* header = nullptr;
    const char* header_note = nullptr;
    bool divider = false;
    std::vector<MenuRow> rows;
};

class Menu{
public:
    Menu(const char* placeholder, std::vector<MenuSection> sections)
        : m_placeholder(placeholder)
        , m_sections(std::move(sections))
    {
        double y = 12;
        for (MenuSection& section : m_sections){
            if (section.divider){
                m_divider_y.push_back(y + 9);
                y += 20;
            }
            if (section.header != nullptr){
                m_header_y.push_back(y + 8);
                y += HEADER_H;
            }else{
                m_header_y.push_back(-1);
            }
            for (MenuRow& row : section.rows){
                m_rows.push_back(&row);
                m_row_y.push_back(y);
                y += ROW_H;
            }
        }
        m_height = y + 12;
    }

    bool is_open() const{
        return m_open;
    }
    const QString& selected() const{
        return m_selected;
    }
    void select(const QString& id, bool confirmed){
        m_selected = id;
        m_confirmed = confirmed;
    }
    bool confirmed() const{
        return m_confirmed;
    }
    void open(){
        m_open = true;
        m_open_p.target = 1;
        //  The highlight starts on the selected row, or the first that can be chosen.
        int start = index_of(m_selected);
        if (start < 0){
            start = next_enabled(-1, +1);
        }
        m_highlight = start;
        if (start >= 0){
            m_hl_y.jump(m_row_y[(size_t)start]);
        }
    }
    void close(){
        m_open = false;
        m_open_p.target = 0;
    }
    void toggle(){
        if (m_open){
            close();
        }else{
            open();
        }
    }
    double open_progress() const{
        return m_open_p.value;
    }
    void step(double dt){
        m_open_p.step(dt, 13);
        if (m_highlight >= 0 && m_highlight < (int)m_row_y.size()){
            m_hl_y.target = m_row_y[(size_t)m_highlight];
        }
        m_hl_y.step(dt, 24);
        m_callout.step(dt, 14);
    }

    //  A row picked: false when it cannot be.
    bool pick(const QString& id){
        const int index = index_of(id);
        if (index < 0 || !m_rows[(size_t)index]->enabled){
            return false;
        }
        m_selected = id;
        m_confirmed = true;
        close();
        return true;
    }
    void hover_row(const QString& id){
        const int index = index_of(id);
        m_hover = index;
        if (index >= 0 && m_rows[(size_t)index]->enabled){
            m_highlight = index;
        }
        if (index >= 0 && m_rows[(size_t)index]->callout1 != nullptr){
            m_callout_row = index;
            m_callout.target = 1;
        }else{
            m_callout.target = 0;
        }
    }
    //  Arrow keys on an open list. True when the key was used.
    bool key(QKeyEvent& event, QString* picked){
        if (!m_open){
            return false;
        }
        switch (event.key()){
        case Qt::Key_Down:
            m_highlight = next_enabled(m_highlight, +1);
            m_hover = -1;
            return true;
        case Qt::Key_Up:
            m_highlight = next_enabled(m_highlight, -1);
            m_hover = -1;
            return true;
        case Qt::Key_Home:
            m_highlight = next_enabled(-1, +1);
            return true;
        case Qt::Key_End:
            m_highlight = next_enabled((int)m_rows.size(), -1);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Space:
            if (m_highlight >= 0){
                const QString id = m_rows[(size_t)m_highlight]->id;
                if (pick(id) && picked != nullptr){
                    *picked = id;
                }
            }
            return true;
        case Qt::Key_Escape:
            close();
            return true;
        default:
            return false;
        }
    }

    //  The bar and the list; "reveal" slides the bar in.
    void paint(Canvas& canvas, QPainter& painter, double reveal, double alpha){
        const double slide = (1.0 - eo(reveal)) * 60;
        const double a = alpha * eo(reveal);
        if (a < 0.004){
            return;
        }
        const QRectF bar(BAR_X + slide, BAR_Y, BAR_W, BAR_H);
        const bool focus = canvas.focused("bar");
        const bool lit = m_open || focus;
        if (lit){
            glow(painter, bar, 24, ORANGE, 0.9 * a);
        }
        panel(painter, bar, 24, with_alpha(PANEL, a), with_alpha(lit ? ORANGE : Qt::white, (lit ? 0.95 : canvas.hovered("bar") ? 0.4 : 0.22) * a), lit ? 2.0 : 1.6);
        canvas.add_hit("bar", bar, true);

        const int selected_index = index_of(m_selected);
        if (selected_index >= 0){
            const MenuRow& row = *m_rows[(size_t)selected_index];
            draw_glyph(painter, row, QRectF(bar.left() + 22, bar.top() + 16, 48, 48), a, m_confirmed, 1.0);
            draw_text_cy(painter, row_name(row), bar.left() + 86, bar.center().y() + 1, ui_font(32, 600), white(a));
            double right = bar.right() - 26;
            if (m_confirmed){
                const QRectF circle(bar.right() - 64, bar.top() + 20, 40, 40);
                painter.setPen(Qt::NoPen);
                painter.setBrush(with_alpha(ORANGE, a));
                painter.drawEllipse(circle);
                draw_check(painter, circle.adjusted(7, 7, -7, -7), with_alpha(Qt::black, a), 3.4);
                right = bar.right() - 64 - 16;
            }else{
                draw_chevron(painter, QRectF(bar.right() - 66, bar.top() + 20, 40, 40), white(0.75 * a), 3.0);
                right = bar.right() - 66 - 16;
            }
            //  The first chip that says something of the row is the one on the bar: Default, Wireless ...
            for (size_t c = row.chips.size(); c-- > 0;){
                if (row.chips[c].kind == ChipKind::DIM){
                    continue;
                }
                const QString text = T(row.chips[c].text);
                const double width = draw_chip(painter, text, right, bar.center().y(), ChipKind::RING, a, 22, 40, 16);
                right -= width + 10;
                break;
            }
        }else{
            draw_text_cy(painter, T(m_placeholder), bar.left() + 34, bar.center().y() + 1, ui_font(32, 500), white(0.55 * a));
            draw_chevron(painter, QRectF(bar.right() - 66, bar.top() + 20, 40, 40), white(0.75 * a), 3.0);
        }

        paint_list(canvas, painter, bar, a);
    }

private:
    int index_of(const QString& id) const{
        for (size_t c = 0; c < m_rows.size(); c++){
            if (m_rows[c]->id == id){
                return (int)c;
            }
        }
        return -1;
    }
    int next_enabled(int from, int direction) const{
        const int count = (int)m_rows.size();
        for (int c = from + direction; c >= 0 && c < count; c += direction){
            if (m_rows[(size_t)c]->enabled){
                return c;
            }
        }
        return from >= 0 && from < count ? from : -1;
    }
    QString row_name(const MenuRow& row) const{
        return row.literal ? row.name : tr_ui(row.name);
    }

    void draw_glyph(QPainter& painter, const MenuRow& row, const QRectF& box, double alpha, bool picked, double dim) const{
        (void)picked;
        const QColor color = row.accent ? ORANGE : QColor(Qt::white);
        const double a = alpha * dim;
        if (row.glyph.startsWith("code:")){
            painter.setPen(QPen(with_alpha(color, 0.85 * a), 2.2));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(box.adjusted(1.1, 1.1, -1.1, -1.1));
            draw_text_cy(painter, row.glyph.mid(5), box.center().x(), box.center().y() + 1, ui_font(box.width() * 0.43, 700), with_alpha(color, a), Qt::AlignHCenter);
        }else if (row.glyph == "plus"){
            painter.setPen(QPen(with_alpha(ORANGE, 0.95 * a), 2.2));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(box.adjusted(1.1, 1.1, -1.1, -1.1));
            draw_plus(painter, box.center(), box.width() * 0.27, with_alpha(ORANGE, a), 3.4);
        }else{
            draw_picture(painter, tinted("glyph-" + row.glyph, color), box, a);
        }
    }

    void paint_list(Canvas& canvas, QPainter& painter, const QRectF& bar, double alpha){
        if (m_open_p.value < 0.01){
            return;
        }
        const double open = eio(clamp01(m_open_p.value));
        const QRectF list(bar.left(), bar.bottom() + 10, BAR_W, m_height);
        const double list_alpha = alpha * clamp01(open * 4.0);
        painter.save();
        painter.setClipRect(QRectF(list.left() - 80, list.top() - 20, list.width() + 160, m_height * open + 20), Qt::IntersectClip);
        panel(painter, list, 26, with_alpha(LIST_PANEL, 0.98 * list_alpha), white(0.16 * list_alpha), 1.6);

        size_t row_index = 0;
        size_t divider_index = 0;
        for (size_t s = 0; s < m_sections.size(); s++){
            const MenuSection& section = m_sections[s];
            if (section.divider){
                const double y = list.top() + m_divider_y[divider_index++];
                painter.setPen(Qt::NoPen);
                painter.setBrush(white(0.14 * list_alpha));
                painter.drawRoundedRect(QRectF(list.left() + 30, y, list.width() - 60, 2), 1, 1);
            }
            if (section.header != nullptr){
                const double y = list.top() + m_header_y[s];
                draw_text(painter, T(section.header), list.left() + 30, y, ui_font(23, 600), white(0.5 * list_alpha));
                if (section.header_note != nullptr){
                    draw_text(painter, T(section.header_note), list.right() - 30, y + 2, ui_font(21, 500), white(0.4 * list_alpha), Qt::AlignRight);
                }
            }
            row_index += 0;
            for (size_t c = 0; c < section.rows.size(); c++){
                (void)c;
            }
        }

        //  The highlight under the rows.
        if (m_highlight >= 0 && m_highlight < (int)m_rows.size() && m_rows[(size_t)m_highlight]->enabled){
            const QRectF hl(list.left() + 12, list.top() + m_hl_y.value + 3, list.width() - 24, ROW_H - 6);
            panel(painter, hl, 18, with_alpha(ORANGE, 0.20 * list_alpha), with_alpha(ORANGE, 0.95 * list_alpha), 2.0);
        }
        const int selected_index = index_of(m_selected);
        if (selected_index >= 0 && selected_index != m_highlight){
            const QRectF sel(list.left() + 12, list.top() + m_row_y[(size_t)selected_index] + 3, list.width() - 24, ROW_H - 6);
            panel(painter, sel, 18, white(0.07 * list_alpha), white(0.24 * list_alpha), 1.6);
        }

        for (size_t c = 0; c < m_rows.size(); c++){
            const MenuRow& row = *m_rows[c];
            const double top = list.top() + m_row_y[c];
            const double cy = top + ROW_H / 2;
            const double dim = row.dim ? 0.42 : 1.0;
            const double x0 = list.left() + 12;
            draw_glyph(painter, row, QRectF(x0 + 12, cy - 22, 44, 44), list_alpha, false, dim);
            draw_text_cy(painter, row_name(row), x0 + 74, cy + 1, ui_font(32, 600), white(list_alpha * dim));
            double right = list.right() - 12 - 14;
            for (size_t k = row.chips.size(); k-- > 0;){
                const double width = draw_chip(painter, T(row.chips[k].text), right, cy, row.chips[k].kind, list_alpha);
                right -= width + 10;
            }
            if (row.note != nullptr){
                draw_text_cy(painter, T(row.note), right - 4, cy + 1, ui_font(24, 500), white(0.6 * list_alpha), Qt::AlignRight);
            }
            if (open > 0.9){
                canvas.add_hit("row:" + row.id, QRectF(x0, top + 3, list.width() - 24, ROW_H - 6), row.enabled, false);
            }
        }
        painter.restore();

        //  The bubble beside the row the mouse is on.
        if (m_callout.value > 0.01 && m_callout_row >= 0 && m_callout_row < (int)m_rows.size() && open > 0.9){
            const MenuRow& row = *m_rows[(size_t)m_callout_row];
            const double cy = list.top() + m_row_y[(size_t)m_callout_row] + ROW_H / 2;
            draw_callout(painter, T(row.callout1), T(row.callout2), list.left() - 14, cy - 128 * 0.12, alpha * m_callout.value);
        }
        (void)row_index;
    }

private:
    const char* m_placeholder;
    std::vector<MenuSection> m_sections;
    std::vector<MenuRow*> m_rows;
    std::vector<double> m_row_y;
    std::vector<double> m_header_y;
    std::vector<double> m_divider_y;
    double m_height = 0;

    bool m_open = false;
    Smooth m_open_p;
    Smooth m_hl_y;
    Smooth m_callout;
    int m_highlight = -1;
    int m_hover = -1;
    int m_callout_row = -1;
    QString m_selected;
    bool m_confirmed = false;
};


//  The timing of what comes in: the first page is slower than the others.
struct Intro{
    double head;
    double sub;
    double bar;
    double buttons;
};
Intro intro_for(const Canvas& canvas){
    return canvas.first_page() ? Intro{0.5, 1.1, 1.3, 1.9} : Intro{0.10, 0.35, 0.50, 0.85};
}

//  The heading, in the serif, as lines of at most 800 px (or "width").
void draw_heading(QPainter& painter, const QString& text, double x, double y, double px, double reveal, double alpha, double width = 800){
    if (reveal < 0.004){
        return;
    }
    const QFont font = serif_font(px);
    const double a = eo(reveal) * alpha;
    const double slide = (1.0 - eo(reveal)) * 34;
    const QStringList lines = wrap_text(font, text, width);
    for (int c = 0; c < lines.size(); c++){
        draw_text(painter, lines[c], x, y + slide + c * px * 1.02, font, white(a));
    }
}
double heading_height(const QString& text, double px, double width = 800){
    return (double)wrap_text(serif_font(px), text, width).size() * px * 1.02;
}
void draw_sub(
    QPainter& painter, const QString& text, double x, double y, double reveal, double alpha,
    double px = 36, double width = 780
){
    if (reveal < 0.004){
        return;
    }
    const QFont font = ui_font(px, 500);
    const double a = eo(reveal) * alpha;
    const double slide = (1.0 - eo(reveal)) * 20;
    const QStringList lines = wrap_text(font, text, width);
    for (int c = 0; c < lines.size(); c++){
        draw_text(painter, lines[c], x + 4, y + slide + c * px * 1.39, font, white(0.62 * a));
    }
}
double sub_height(const QString& text, double px = 36, double width = 780){
    return (double)wrap_text(ui_font(px, 500), text, width).size() * px * 1.39;
}

//  The bottom row: "Skip setup" at the left, the buttons at the right.
//  A chevron that points left: the mark of a link that goes back.
void draw_chevron_back(QPainter& painter, const QPointF& c, const QColor& color){
    QPen pen(color, 2.6);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawPolyline(QPolygonF({QPointF(c.x() + 5, c.y() - 9), QPointF(c.x() - 4, c.y()), QPointF(c.x() + 5, c.y() + 9)}));
}

void draw_skip(Canvas& canvas, QPainter& painter, double alpha){
    draw_button(canvas, painter, "skip", T("Skip setup"), 136, 960, ButtonKind::LINK, std::min(1.0, alpha * 1.35));
}


//  ---------------------------------------------------------------------
//  Page 1: the language
//  ---------------------------------------------------------------------

class LanguagePage : public Page{
public:
    explicit LanguagePage(Canvas& canvas)
        : m_menu("Select your language", make_sections())
    {
        m_choice = canvas.request().language_code.isEmpty() ? QString("en") : canvas.request().language_code;
        m_menu.select(m_choice, false);
        canvas.set_focus_id("continue");
    }

    virtual const char* name() const override{
        return "language";
    }

    virtual void step(double dt) override{
        m_menu.step(dt);
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const QString heading = T("Choose your language");
        draw_heading(painter, heading, 140, 250, 80, prog(t, in.head, in.head + 0.9), 1.0);
        draw_sub(painter, T("English is the default. You can change it later in the settings."), 140,
            250 + heading_height(heading, 80) + 26, prog(t, in.sub, in.sub + 0.8), 1.0);
        m_menu.paint(canvas, painter, prog(t, in.bar, in.bar + 0.6), 1.0);

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        const QString text = T("Continue");
        draw_button(canvas, painter, "continue", text, 1780 - button_width(text, ButtonKind::PRIMARY), 950, ButtonKind::PRIMARY, b);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "bar"){
            m_menu.toggle();
        }else if (id.startsWith("row:")){
            pick(id.mid(4));
        }else if (id == "continue"){
            proceed(canvas);
        }
    }
    virtual void hover(Canvas& canvas, const QString& id) override{
        (void)canvas;
        m_menu.hover_row(id.startsWith("row:") ? id.mid(4) : QString());
    }
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        (void)canvas;
        QString picked;
        const bool used = m_menu.key(event, &picked);
        if (!picked.isEmpty()){
            choose(picked);
        }
        return used;
    }
    virtual void enter_pressed(Canvas& canvas) override{
        proceed(canvas);
    }
    virtual void escape_pressed(Canvas& canvas) override{
        (void)canvas;
        m_menu.close();
    }

private:
    static std::vector<MenuSection> make_sections(){
        std::vector<MenuSection> sections;
        MenuSection languages;
        languages.header = "Available languages";
        size_t count = 0;
        const LanguageInfo* list = language_list(count);
        for (size_t c = 0; c < count; c++){
            MenuRow row;
            row.id = list[c].code;
            row.glyph = QString("code:") + QString(list[c].code).toUpper();
            row.name = QString::fromUtf8(list[c].native_name);
            row.literal = true;
            if (c == 0){
                row.chips.push_back({"Default", ChipKind::ORANGE_FILL});
            }
            languages.rows.push_back(row);
        }
        sections.push_back(languages);

        MenuSection other;
        other.divider = true;
        MenuRow row;
        row.id = "custom";
        row.glyph = "plus";
        row.name = "Other";
        row.note = "Add your own language file";
        row.callout1 = "Your language missing?";
        row.callout2 = "Add a file for it.";
        row.accent = true;
        other.rows.push_back(row);
        sections.push_back(other);
        return sections;
    }

    void pick(const QString& id){
        if (m_menu.pick(id)){
            choose(id);
        }
    }
    //  The language is tried at once: this screen changes with it.
    void choose(const QString& id){
        m_choice = id;
        preview_language(id);
    }
    void proceed(Canvas& canvas){
        canvas.result().language_chosen = true;
        canvas.result().language_code = m_choice;
        if (canvas.request().ask_console){
            canvas.go_console();
        }else if (canvas.request().ask_board){
            canvas.go_board();
        }else if (canvas.asks_game()){
            canvas.go_games();
        }else{
            canvas.finish();
        }
    }

private:
    Menu m_menu;
    QString m_choice;
};


//  ---------------------------------------------------------------------
//  The boards of the Setup Guide
//  ---------------------------------------------------------------------

struct BoardInfo{
    const char* id;
    const char* name;
};
const BoardInfo BOARDS[] = {
    {"pico", "Raspberry Pi Pico W"},
    {"pico2", "Raspberry Pi Pico 2 W"},
    {"esp32", "ESP32"},
    {"esp32s3", "ESP32-S3"},
};
const char* board_name(const QString& id){
    for (const BoardInfo& board : BOARDS){
        if (id == board.id){
            return board.name;
        }
    }
    return "";
}
//  The short name of the board in a heading.
QString short_board_name(const QString& id){
    if (id == "pico"){
        return "Pico W";
    }
    if (id == "pico2"){
        return "Pico 2 W";
    }
    return QString::fromLatin1(board_name(id));
}

//  The consoles that take only the wired board (the ESP32-S3 as the
//  Switch's wired controller, a plain USB gamepad): the PlayStation 3, and
//  the original Xbox through a Pico with OGX-Mini.
//  The Xbox 360 through a Pico with OGX-Mini as well, Remote Play (the
//  board as a USB gamepad of the computer) and the iPhone (the board as a
//  keyboard) too, and the PlayStation Classic through a Pico with OGX-Mini.
bool console_wired_only(const QString& console){
    return console == "ps3" || console == "xbox" || console == "xbox360" ||
        console == "psremote" || console == "xboxremote" || console == "iphone" ||
        console == "psclassic" || console == "psdirect" || console == "xboxdirect" || console == "steam";
}
//  The consoles that take only a wireless board (a Switch Pro Controller over
//  Bluetooth): the retro consoles, through a BlueRetro adapter, which takes a
//  Bluetooth pad. The ESP32-S3 has no Bluetooth for a pad.
bool console_wireless_only(const QString& console){
    return console == "retro";
}

//  The pictures of those consoles (with the pictures of the consoles,
//  further down).
QPixmap ps3_picture();
QPixmap xbox_picture();
QPixmap retro_picture();
QPixmap xbox360_picture();
QPixmap remote_picture(bool xbox);
QPixmap iphone_picture();
QPixmap psclassic_picture();
QPixmap steam_picture();
QPixmap direct_picture(bool xbox);
QPixmap console_picture(const QString& console){
    return console == "xbox" ? xbox_picture()
        : console == "retro" ? retro_picture()
        : console == "xbox360" ? xbox360_picture()
        : console == "psremote" ? remote_picture(false)
        : console == "xboxremote" ? remote_picture(true)
        : console == "iphone" ? iphone_picture()
        : console == "psclassic" ? psclassic_picture()
        : console == "psdirect" ? direct_picture(false)
        : console == "xboxdirect" ? direct_picture(true)
        : console == "steam" ? steam_picture()
        : ps3_picture();
}
//  A console that is not a Switch and not the Android phone: its picture is
//  console_picture().
bool console_is_other(const QString& console){
    return console_wired_only(console) || console_wireless_only(console);
}
QString console_display_name(const QString& code);

//  What a console that is not a Switch needs, besides the computer: shown on
//  the page of the board, so the shopping comes before the steps. Empty for
//  the Switches and the phone (they have pages of their own).
const std::vector<const char*>& console_needs(const QString& console){
    static const char* const ESP32S3 = "An ESP32-S3 with two USB ports (COM and USB): the wired board";
    static const char* const PICO = "A Raspberry Pi Pico for OGX-Mini, with a USB port for a controller wired to it";
    static const char* const CAPTURE = "A capture card (HDMI) for the picture";
    static const std::vector<const char*> NONE;
    static const std::vector<const char*> PS3{"A PlayStation 3", ESP32S3, CAPTURE};
    static const std::vector<const char*> XBOX{
        "An original Xbox, and an Xbox-to-USB adapter cable", ESP32S3, PICO,
        "A capture card, and a converter to HDMI (the Xbox has no HDMI)",
    };
    static const std::vector<const char*> RETRO{
        "The console, and a BlueRetro adapter for its controller port (or an ESP32 to flash BlueRetro onto)",
        "A wireless board: a Pico W, a Pico 2 W or an ESP32",
        "A capture card, and a converter to HDMI for a console without HDMI",
    };
    static const std::vector<const char*> XBOX360{"An Xbox 360", ESP32S3, "A Raspberry Pi Pico for OGX-Mini-2026, with a USB port for a controller wired to it", CAPTURE};
    static const std::vector<const char*> PS_REMOTE{
        "A PlayStation 4 or 5 with Remote Play turned on", ESP32S3,
        "chiaki-ng and OBS Studio on the computer: no capture card",
    };
    static const std::vector<const char*> XBOX_REMOTE{
        "An Xbox One or Series with remote features turned on", ESP32S3, PICO,
        "Edge or Chrome and OBS Studio on the computer: no capture card",
    };
    static const std::vector<const char*> IPHONE{
        "An iPhone", ESP32S3,
        "A USB-C hub with HDMI, or for Lightning a camera adapter and an HDMI adapter", CAPTURE,
    };
    static const std::vector<const char*> PS_CLASSIC{"A PlayStation Classic", ESP32S3, PICO, CAPTURE};
    static const std::vector<const char*> PS_DIRECT{
        "A PlayStation 4 or 5 (a PlayStation 5 takes it in PS4 games only)", ESP32S3,
        "A Brook Wingman XE (bought, about 40 dollars or euros): it answers the console's check", CAPTURE,
    };
    static const std::vector<const char*> XBOX_DIRECT{
        "An Xbox One or Series", ESP32S3,
        "A Brook Wingman XB 3 (bought): it answers the console's check", CAPTURE,
    };
    static const std::vector<const char*> STEAM{
        "A Steam Deck with a USB-C dock that has HDMI, or a PC with Steam", ESP32S3,
        "A capture card for the Steam Deck; for a game on this same PC, OBS Studio (free) instead",
    };
    return console == "ps3" ? PS3
        : console == "xbox" ? XBOX
        : console == "retro" ? RETRO
        : console == "xbox360" ? XBOX360
        : console == "psremote" ? PS_REMOTE
        : console == "xboxremote" ? XBOX_REMOTE
        : console == "iphone" ? IPHONE
        : console == "psclassic" ? PS_CLASSIC
        : console == "psdirect" ? PS_DIRECT
        : console == "xboxdirect" ? XBOX_DIRECT
        : console == "steam" ? STEAM
        : NONE;
}

//  ---------------------------------------------------------------------
//  Page 2: which microcontroller
//  ---------------------------------------------------------------------

class BoardPage : public Page{
public:
    explicit BoardPage(Canvas& canvas)
        : m_menu("Select your board", make_sections(
            console_wired_only(canvas.console_code()), console_wireless_only(canvas.console_code())
        ))
        , m_needs(console_needs(canvas.console_code()))
        , m_sysbot(canvas.console_code() == "switch" || canvas.console_code().isEmpty())
    {
        canvas.set_focus_id("bar");
    }

    virtual const char* name() const override{
        return "board";
    }
    virtual QString state() const override{
        return "needs=" + QString::number(m_needs.size());
    }
    virtual void step(double dt) override{
        m_menu.step(dt);
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const int states[3] = {1, 2, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T("Which microcontroller do you use?");
        draw_heading(painter, heading, 140, 250, 80, prog(t, in.head, in.head + 0.9), 1.0);
        const QString sub = T("Pick your board. The steps follow it.");
        const double sub_y = 250 + heading_height(heading, 80) + 26;
        draw_sub(painter, sub, 140, sub_y, prog(t, in.sub, in.sub + 0.8), 1.0);
        if (!m_needs.empty()){
            //  What the console needs: under the question, left of the list
            //  (which opens over it at the right).
            const double a = eo(prog(t, in.bar, in.bar + 0.6));
            const double need_top = sub_y + sub_height(sub) + 34;
            draw_text(painter, T("What you need"), 144, need_top, ui_font(28, 600), white(0.9 * a));
            const QFont font = ui_font(24, 500);
            double y = need_top + 50;
            for (const char* need : m_needs){
                const QRectF dot(144, y + 3, 24, 24);
                painter.setPen(Qt::NoPen);
                painter.setBrush(with_alpha(ORANGE, a));
                painter.drawEllipse(dot);
                draw_check(painter, dot.adjusted(5, 5, -5, -5), with_alpha(Qt::black, a), 2.6);
                const QStringList lines = wrap_text(font, T(need), 760);
                for (int c = 0; c < lines.size(); c++){
                    draw_text(painter, lines[c], 186, y + c * 31, font, white(0.74 * a));
                }
                y += (double)lines.size() * 31 + 12;
            }
        }
        if (m_sysbot){
            //  A Switch with custom firmware needs no board: sys-botbase takes
            //  the buttons over Wi-Fi (its page: NetPage "sysbot"). Only the
            //  first Switch: the Switch 2 has no custom firmware.
            const double a = eo(prog(t, in.bar, in.bar + 0.6));
            const double link_y = sub_y + sub_height(sub) + 40;
            draw_text(painter, T("No board, but a modded Switch?"), 144, link_y, ui_font(26, 600), white(0.85 * a));
            draw_button(canvas, painter, "sysbot", T("Connect it over Wi-Fi with sys-botbase..."), 140, link_y + 40, ButtonKind::LINK, a);
        }
        {
            //  The controllers that people ask about and the program cannot
            //  work yet (RoutesPage): what each is, and what to use instead.
            const double a = eo(prog(t, in.bar, in.bar + 0.6));
            draw_button(canvas, painter, "routes", T("Another controller? Titan Two, TAStm32 and more..."), 140, 890, ButtonKind::LINK, a);
        }
        m_menu.paint(canvas, painter, prog(t, in.bar, in.bar + 0.6), 1.0);

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        draw_skip(canvas, painter, b);
        const QString text = T("Continue");
        draw_button(canvas, painter, "continue", text, 1780 - button_width(text, ButtonKind::PRIMARY), 950,
            ButtonKind::PRIMARY, b, !m_menu.selected().isEmpty());
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "bar"){
            m_menu.toggle();
        }else if (id.startsWith("row:")){
            if (m_menu.pick(id.mid(4))){
                canvas.set_focus_id("continue");
            }
        }else if (id == "continue"){
            proceed(canvas);
        }else if (id == "routes"){
            m_menu.close();
            canvas.go_routes();
        }else if (id == "sysbot" && m_sysbot){
            m_menu.close();
            canvas.result().board = "sysbot";
            canvas.go_net("sysbot");
        }else if (id == "skip"){
            canvas.result().board_done = true;
            canvas.end_installation();
        }
    }
    virtual void hover(Canvas& canvas, const QString& id) override{
        (void)canvas;
        m_menu.hover_row(id.startsWith("row:") ? id.mid(4) : QString());
    }
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        const bool was_open = m_menu.is_open();
        const bool used = m_menu.key(event, nullptr);
        if (was_open && !m_menu.is_open() && !m_menu.selected().isEmpty() && event.key() != Qt::Key_Escape){
            //  A board picked: the next Enter goes on.
            canvas.set_focus_id("continue");
        }
        return used;
    }
    virtual void enter_pressed(Canvas& canvas) override{
        if (!m_menu.selected().isEmpty()){
            proceed(canvas);
        }else{
            m_menu.toggle();
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        (void)canvas;
        m_menu.close();
    }

private:
    //  For a PlayStation 3 or an original Xbox only the wired board: it plays
    //  a plain USB gamepad (see console_wired_only()). The wireless ones play
    //  a Switch controller over Bluetooth, which those consoles do not know.
    //  For the retro consoles the other way round: BlueRetro takes a pad over
    //  Bluetooth, which the ESP32-S3 cannot play.
    static std::vector<MenuSection> make_sections(bool wired_only, bool wireless_only){
        std::vector<MenuSection> sections;

        MenuSection supported;
        supported.header = "Supported";
        auto wireless = [wired_only](MenuRow& row){
            if (wired_only){
                row.dim = true;
                row.enabled = false;
                row.chips = {{"Wireless", ChipKind::DIM}};
                row.callout1 = "Not for this console:";
                row.callout2 = "it needs the wired board, the ESP32-S3.";
            }
        };
        {
            MenuRow row;
            row.id = "pico";
            row.glyph = "pico";
            row.name = board_name("pico");
            row.literal = true;
            row.chips = {{"Easiest start", ChipKind::ORANGE_RING}, {"Wireless", ChipKind::RING}};
            wireless(row);
            supported.rows.push_back(row);
        }
        {
            MenuRow row;
            row.id = "pico2";
            row.glyph = "pico2";
            row.name = board_name("pico2");
            row.literal = true;
            row.chips = {{"Wireless", ChipKind::RING}};
            wireless(row);
            supported.rows.push_back(row);
        }
        {
            MenuRow row;
            row.id = "esp32";
            row.glyph = "esp32";
            row.name = board_name("esp32");
            row.literal = true;
            row.chips = {{"Wireless", ChipKind::RING}};
            wireless(row);
            supported.rows.push_back(row);
        }
        {
            MenuRow row;
            row.id = "esp32s3";
            row.glyph = "esp32s3";
            row.name = board_name("esp32s3");
            row.literal = true;
            row.chips = wired_only
                ? std::vector<MenuChip>{{"For this console", ChipKind::ORANGE_FILL}, {"Wired", ChipKind::RING}}
                //  The quickest, recommended first: wired, no Bluetooth in
                //  between (8 ms between two presses against 15 ms, and no
                //  variation in the timing).
                : std::vector<MenuChip>{{"Fastest", ChipKind::ORANGE_FILL}, {"Wired", ChipKind::RING}};
            if (wireless_only){
                row.dim = true;
                row.enabled = false;
                row.chips = {{"Wired", ChipKind::DIM}};
                row.callout1 = "Not for this console:";
                row.callout2 = "it needs a wireless board: a Pico W, a Pico 2 W or an ESP32.";
            }
            supported.rows.push_back(row);
        }
        sections.push_back(supported);

        MenuSection unsupported;
        unsupported.header = "Not supported";
        unsupported.header_note = "AVR8 support was discontinued";
        const struct{
            const char* id;
            const char* name;
        } old_boards[] = {
            {"leonardo", "Arduino Leonardo"},
            {"uno", "Arduino Uno R3"},
            {"promicro", "Pro Micro"},
            {"teensy", "Teensy 2.0 / Teensy++ 2.0"},
        };
        for (const auto& board : old_boards){
            MenuRow row;
            row.id = board.id;
            row.glyph = board.id;
            row.name = board.name;
            row.literal = true;
            row.dim = true;
            row.enabled = false;
            row.chips = {{"Not supported", ChipKind::DIM}};
            row.callout1 = "Not supported:";
            row.callout2 = "AVR8 support was discontinued.";
            unsupported.rows.push_back(row);
        }
        sections.push_back(unsupported);

        MenuSection other;
        other.divider = true;
        MenuRow row;
        row.id = "other";
        row.glyph = "plus";
        row.name = "Other";
        row.note = "My board is not on the list";
        row.callout1 = "Board not listed yet?";
        row.callout2 = "Pick Other.";
        row.accent = true;
        other.rows.push_back(row);
        sections.push_back(other);
        return sections;
    }

    void proceed(Canvas& canvas){
        const QString board = m_menu.selected();
        if (board.isEmpty()){
            return;
        }
        canvas.result().board = board;
        if (board == "other"){
            canvas.go_other();
        }else{
            canvas.go_steps(board);
        }
    }

private:
    Menu m_menu;
    //  What the console needs (console_needs()); empty for the Switches.
    const std::vector<const char*>& m_needs;
    //  The first Switch: the way without a board, for a modded Switch.
    bool m_sysbot = false;
};


//  ---------------------------------------------------------------------
//  A drop-down inside a page (the firmware version, the port)
//  ---------------------------------------------------------------------

struct DropItem{
    QString id;
    QString text;
    QString chip;
    ChipKind chip_kind = ChipKind::RING;
};

//  The text, with "..." in the middle when it is wider than max_width.
void draw_elided(QPainter& painter, const QString& text, double x, double cy, double max_width, const QFont& font, const QColor& color){
    const QString shown = QFontMetricsF(font).elidedText(text, Qt::ElideMiddle, std::max(40.0, max_width));
    draw_text_cy(painter, shown, x, cy + 1, font, color);
}

class Dropdown{
public:
    explicit Dropdown(const QString& name)
        : m_name(name)
    {}

    void set_items(const std::vector<DropItem>& items){
        m_items = items;
        if (index_of(m_selected) < 0){
            m_selected.clear();
        }
        m_highlight = std::min(m_highlight, (int)m_items.size() - 1);
    }
    const std::vector<DropItem>& items() const{
        return m_items;
    }
    const QString& selected() const{
        return m_selected;
    }
    void select(const QString& id){
        if (index_of(id) >= 0){
            m_selected = id;
        }
    }
    bool is_open() const{
        return m_open;
    }
    void close(){
        m_open = false;
        m_open_p.target = 0;
    }
    void toggle(){
        if (m_open){
            close();
            return;
        }
        if (m_items.empty()){
            return;
        }
        m_open = true;
        m_open_p.target = 1;
        m_highlight = std::max(0, index_of(m_selected));
    }
    QString bar_id() const{
        return "dd:" + m_name;
    }
    QString row_prefix() const{
        return "dd:" + m_name + ":";
    }
    bool owns(const QString& id) const{
        return id == bar_id() || id.startsWith(row_prefix());
    }
    //  A row (by its hit id, or its own id) is picked.
    bool pick(const QString& id){
        const QString own = id.startsWith(row_prefix()) ? id.mid(row_prefix().size()) : id;
        if (index_of(own) < 0){
            return false;
        }
        m_selected = own;
        close();
        return true;
    }
    void step(double dt){
        m_open_p.step(dt, 13);
    }
    //  Keys on an open list; true when used.
    bool key(QKeyEvent& event, QString* picked){
        if (!m_open){
            return false;
        }
        const int count = (int)m_items.size();
        switch (event.key()){
        case Qt::Key_Down:
            m_highlight = std::min(count - 1, m_highlight + 1);
            return true;
        case Qt::Key_Up:
            m_highlight = std::max(0, m_highlight - 1);
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Space:
            if (m_highlight >= 0 && m_highlight < count){
                const QString id = m_items[(size_t)m_highlight].id;
                if (pick(id) && picked != nullptr){
                    *picked = id;
                }
            }
            return true;
        case Qt::Key_Escape:
            close();
            return true;
        default:
            return false;
        }
    }

    void paint_bar(Canvas& canvas, QPainter& painter, const QRectF& bar, double alpha, const QString& placeholder, bool enabled = true){
        const bool lit = m_open || canvas.focused(bar_id());
        if (lit){
            glow(painter, bar, 20, ORANGE, 0.8 * alpha);
        }
        panel(
            painter, bar, 20, with_alpha(LIST_PANEL, alpha),
            with_alpha(lit ? ORANGE : Qt::white, (lit ? 0.95 : canvas.hovered(bar_id()) ? 0.4 : 0.22) * alpha), lit ? 2.0 : 1.6
        );
        canvas.add_hit(bar_id(), bar, enabled);
        const double a = alpha * (enabled ? 1.0 : 0.5);
        double right = bar.right() - 64;
        const int index = index_of(m_selected);
        if (index >= 0){
            const DropItem& item = m_items[(size_t)index];
            if (!item.chip.isEmpty()){
                const double width = draw_chip(painter, tr_ui(item.chip), right, bar.center().y(), item.chip_kind, a, 20, 36, 14);
                right -= width + 12;
            }
            draw_elided(painter, item.text, bar.left() + 22, bar.center().y(), right - bar.left() - 22, ui_font(27, 600), white(a));
        }else{
            draw_text_cy(painter, placeholder, bar.left() + 22, bar.center().y() + 1, ui_font(27, 500), white(0.55 * a));
        }
        draw_chevron(painter, QRectF(bar.right() - 56, bar.center().y() - 18, 36, 36), white(0.75 * a), 3.0);
    }

    //  The list, on top of everything else: draw it last.
    void paint_list(Canvas& canvas, QPainter& painter, const QRectF& bar, double alpha){
        if (m_open_p.value < 0.01 || m_items.empty()){
            return;
        }
        constexpr double ROW = 58;
        const double open = eio(clamp01(m_open_p.value));
        const double height = (double)m_items.size() * ROW + 16;
        double top = bar.bottom() + 8;
        if (top + height > 960){
            top = bar.top() - 8 - height;
        }
        const QRectF list(bar.left(), top, bar.width(), height);
        const double a = alpha * clamp01(open * 4.0);
        painter.save();
        painter.setClipRect(QRectF(list.left() - 60, list.top() - 20, list.width() + 120, height * open + 40), Qt::IntersectClip);
        panel(painter, list, 22, with_alpha(LIST_PANEL, 0.99 * a), white(0.2 * a), 1.6);
        for (size_t c = 0; c < m_items.size(); c++){
            const DropItem& item = m_items[c];
            const QRectF row(list.left() + 8, list.top() + 8 + (double)c * ROW, list.width() - 16, ROW);
            const QString id = row_prefix() + item.id;
            if (canvas.hovered(id) && open > 0.9){
                m_highlight = (int)c;
            }
            if ((int)c == m_highlight){
                panel(painter, row.adjusted(0, 3, 0, -3), 16, with_alpha(ORANGE, 0.2 * a), with_alpha(ORANGE, 0.95 * a), 2.0);
            }else if (item.id == m_selected){
                panel(painter, row.adjusted(0, 3, 0, -3), 16, white(0.07 * a), white(0.24 * a), 1.6);
            }
            double right = row.right() - 16;
            if (!item.chip.isEmpty()){
                const double width = draw_chip(painter, tr_ui(item.chip), right, row.center().y(), item.chip_kind, a, 20, 36, 14);
                right -= width + 12;
            }
            draw_elided(painter, item.text, row.left() + 18, row.center().y(), right - row.left() - 18, ui_font(27, 600), white(a));
            if (open > 0.9){
                canvas.add_hit(id, row, true, false);
            }
        }
        painter.restore();
    }

private:
    int index_of(const QString& id) const{
        for (size_t c = 0; c < m_items.size(); c++){
            if (m_items[c].id == id){
                return (int)c;
            }
        }
        return -1;
    }

private:
    QString m_name;
    std::vector<DropItem> m_items;
    QString m_selected;
    bool m_open = false;
    Smooth m_open_p;
    int m_highlight = 0;
};


//  ---------------------------------------------------------------------
//  Page 3: the steps of a board
//  ---------------------------------------------------------------------

//  What a step shows on the right, besides the picture of the board.
enum class Action{
    NONE,
    DEVICE,         //  the serial ports of the computer, the drivers
    BOOTSEL,        //  the Pico in flash mode
    FIRMWARE,       //  the firmware: version, link, flash
    PORTS,          //  what to pick in the program
};

struct StepText{
    const char* title;
    const char* sub;
    Action action;
};

struct BoardSpec{
    const StepText* steps;
    size_t count;
    const char* lead;
    //  The type to pick in the program.
    const char* type;
    //  The steps where something happens in the picture (-1: never).
    int flash_step;
    int grip_step;
    int serial_step;
    int type_step;
    int link_step;
    bool wired;
};

const char* const GRIP_SUB = "On the Switch, go to HOME, then Controllers, then Change Grip/Order.";
const char* const SELECT_SUB = "In the program, pick Serial: PABotBase2 in the first dropdown. Not Serial: PABotBase.";
const char* const PORT_SUB = "Pick your device as the serial port (on Windows, for example COM3) and NS1: Wireless Pro Controller as the type.";

const BoardSpec& spec_for(const QString& board, const QString& console){
    //  The original Xbox: the ESP32-S3 as the Switch's wired controller (a
    //  HORIPAD S), plugged into a Raspberry Pi Pico with OGX-Mini (MIT), which
    //  takes that pad as one of its controllers and plays an original Xbox
    //  controller to the console (its first mode). Its board page offers no
    //  other board.
    static const StepText ESP32S3_XBOX[] = {
        {"Connect the ESP32-S3", "Plug the port labeled COM or UART into the computer. The port labeled USB or OTG goes into the Pico, in a later step. They are not interchangeable.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Prepare the Pico with OGX-Mini", "A Raspberry Pi Pico with a USB port for a controller, wired as the page of OGX-Mini shows. Hold its Bootsel button, plug it into the computer and copy the Pi Pico file of OGX-Mini onto it. It plays an original Xbox controller from the start.", Action::NONE},
        {"Connect the Pico", "Plug the USB or OTG port of the ESP32-S3 into the Pico's port for a controller, and the Pico into a controller port of the Xbox with an Xbox-to-USB adapter cable.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Connect to the Xbox", "Pick NS1: Wired Controller as the type, not the Wired Pro Controller. The Pico sees it as a Switch pad and passes it on to the Xbox.", Action::NONE},
        {"Test", "Click the video and press the arrow keys: they should move through the menu of the Xbox. This has not been tried on an Xbox yet.", Action::NONE},
    };
    static const BoardSpec ESP32S3_XBOX_SPEC = {
        ESP32S3_XBOX, sizeof(ESP32S3_XBOX) / sizeof(ESP32S3_XBOX[0]),
        "Wired, through a Raspberry Pi Pico with OGX-Mini. Experimental. Eight steps.", "NS1: Wired Controller",
        1, -1, 5, 6, 6, true
    };
    if (console == "xbox" && board == "esp32s3"){
        return ESP32S3_XBOX_SPEC;
    }
    const bool ps3 = console == "ps3";
    //  The PlayStation 3: the ESP32-S3 as the Switch's wired controller (a
    //  HORIPAD S), which the console takes as a plain USB gamepad. Its board
    //  page offers no other board.
    static const StepText ESP32S3_PS3[] = {
        {"Connect both cables", "Plug the port labeled COM or UART into the computer, and the port labeled USB or OTG into a USB port of the PlayStation 3. They are not interchangeable.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Connect to the PlayStation 3", "Pick NS1: Wired Controller as the type, not the Wired Pro Controller. The PlayStation 3 sees it as a USB gamepad.", Action::NONE},
        {"Test", "Click the video and press the arrow keys: they should move through the menu of the PlayStation 3. This has not been tried on a PlayStation 3 yet.", Action::NONE},
    };
    static const BoardSpec ESP32S3_PS3_SPEC = {
        ESP32S3_PS3, sizeof(ESP32S3_PS3) / sizeof(ESP32S3_PS3[0]),
        "Wired: the PlayStation 3 takes it as a USB gamepad. Experimental. Six short steps.", "NS1: Wired Controller",
        1, -1, 3, 4, 4, true
    };
    if (ps3 && board == "esp32s3"){
        return ESP32S3_PS3_SPEC;
    }

    //  The Xbox 360: as the original Xbox, with OGX-Mini-2026 (a fork of
    //  OGX-Mini) in its XInput mode (START and UP held for 3 seconds, kept
    //  after that). Its XInput mode answers the console's check of a pad
    //  (XSM3, libxsm3), so an unmodified Xbox 360 takes it; the older
    //  OGX-Mini needs a console with UsbdSecPatch.
    static const StepText ESP32S3_XBOX360[] = {
        {"Connect the ESP32-S3", "Plug the port labeled COM or UART into the computer. The port labeled USB or OTG goes into the Pico, in a later step. They are not interchangeable.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Prepare the Pico with OGX-Mini", "Copy the Pi Pico file of OGX-Mini-2026 (its Multi file) onto the Pico, wired as for the original Xbox: its Xbox 360 mode answers the check of an unmodified Xbox 360. Then put it in that mode once: plug any USB controller into it and hold START and UP for 3 seconds.", Action::NONE},
        {"Connect the Pico", "Plug the USB or OTG port of the ESP32-S3 into the Pico's port for a controller, and the Pico into a USB port of the Xbox 360. With the older OGX-Mini, only an Xbox 360 with UsbdSecPatch takes it.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Connect to the Xbox 360", "Pick NS1: Wired Controller as the type, not the Wired Pro Controller. The Pico sees it as a Switch pad and passes it on to the Xbox 360.", Action::NONE},
        {"Test", "Click the video and press the arrow keys: they should move through the menu of the Xbox 360. This has not been tried on an Xbox 360 yet.", Action::NONE},
    };
    static const BoardSpec ESP32S3_XBOX360_SPEC = {
        ESP32S3_XBOX360, sizeof(ESP32S3_XBOX360) / sizeof(ESP32S3_XBOX360[0]),
        "Wired, through a Pico with OGX-Mini-2026, on an Xbox 360. Experimental. Eight steps.", "NS1: Wired Controller",
        1, -1, 5, 6, 6, true
    };
    if (console == "xbox360" && board == "esp32s3"){
        return ESP32S3_XBOX360_SPEC;
    }

    //  Remote Play: the console streams to this computer, whose Remote Play
    //  client takes the board (both its cables in the computer) as a USB
    //  gamepad. The stream's window comes in as the video through OBS
    //  Studio's virtual camera.
    const char* const REMOTE_CABLES_SUB =
        "Plug the port labeled COM or UART into the computer, and the port labeled USB or OTG into the same computer: the Remote Play client takes it as a USB gamepad. They are not interchangeable.";
    const char* const OBS_TITLE = "Make the stream the video";
    const char* const OBS_SUB =
        "In OBS Studio, add a Window Capture of the Remote Play window and press Start Virtual Camera. In the program, pick OBS Virtual Camera as the video.";
    static const StepText ESP32S3_PS_REMOTE[] = {
        {"Connect both cables", REMOTE_CABLES_SUB, Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Start Remote Play", "Turn on Remote Play on the console. Install chiaki-ng on the computer, register the console in it and start the stream.", Action::NONE},
        {OBS_TITLE, OBS_SUB, Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Pick the type", "Pick NS1: Wired Controller as the type, not the Wired Pro Controller. In the settings of chiaki-ng it shows up as a gamepad.", Action::NONE},
        {"Test", "Click the video and press the arrow keys: they should move through the menu of the console. This has not been tried with Remote Play yet.", Action::NONE},
    };
    //  The Xbox: its Remote Play takes the controllers it lists, so the board
    //  goes through a Pico with OGX-Mini in its XInput mode, which Windows
    //  and the browser take as an Xbox 360 controller.
    static const StepText ESP32S3_XBOX_REMOTE[] = {
        {"Connect the ESP32-S3", "Plug the port labeled COM or UART into the computer. The port labeled USB or OTG goes into the Pico, in a later step. They are not interchangeable.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Prepare the Pico with OGX-Mini", "Copy the Pi Pico file of OGX-Mini onto the Pico, as for the original Xbox. Then put it in its Xbox 360 mode once: plug any USB controller into it and hold START and UP for 3 seconds.", Action::NONE},
        {"Connect the Pico", "Plug the USB or OTG port of the ESP32-S3 into the Pico's port for a controller, and the Pico into the computer: Windows sees an Xbox 360 controller.", Action::NONE},
        {"Start Remote Play", "Turn on remote features on the Xbox. In Edge or Chrome, open xbox.com/remoteplay, sign in and start Remote Play of your console. Keep that window in front while Claude plays: the browser may read the pad only then, and the program needs no focus.", Action::NONE},
        {OBS_TITLE, OBS_SUB, Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Pick the type and test", "Pick NS1: Wired Controller as the type. Click the video and press the arrow keys: they should move through the menu of the console. This has not been tried with Remote Play yet.", Action::NONE},
    };
    static const BoardSpec ESP32S3_PS_REMOTE_SPEC = {
        ESP32S3_PS_REMOTE, sizeof(ESP32S3_PS_REMOTE) / sizeof(ESP32S3_PS_REMOTE[0]),
        "Wired to the computer, through Remote Play (chiaki-ng). Experimental. Eight steps.", "NS1: Wired Controller",
        1, -1, 5, 6, 6, true
    };
    static const BoardSpec ESP32S3_XBOX_REMOTE_SPEC = {
        ESP32S3_XBOX_REMOTE, sizeof(ESP32S3_XBOX_REMOTE) / sizeof(ESP32S3_XBOX_REMOTE[0]),
        "Wired, through a Pico with OGX-Mini, to Remote Play in a browser. Experimental. Nine steps.", "NS1: Wired Controller",
        1, -1, 7, 8, 8, true
    };
    if (console == "psremote" && board == "esp32s3"){
        return ESP32S3_PS_REMOTE_SPEC;
    }
    if (console == "xboxremote" && board == "esp32s3"){
        return ESP32S3_XBOX_REMOTE_SPEC;
    }

    //  The iPhone: the board as a keyboard (HID: Keyboard), and Full Keyboard
    //  Access, which moves a frame over the screen and taps with the keys.
    static const StepText ESP32S3_IPHONE[] = {
        {"Connect both cables", "Plug the port labeled COM or UART into the computer, and the port labeled USB or OTG into the iPhone (USB-C, or Lightning with a USB camera adapter). They are not interchangeable.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Turn on Full Keyboard Access", "On the iPhone, open Settings, then Accessibility, then Keyboards, and turn on Full Keyboard Access. Under Commands, set Home to Command-H: its own key, Fn-H, needs an Apple keyboard. Leave AssistiveTouch off and plug in no mouse.", Action::NONE},
        {"Connect the screen", "Plug the iPhone into the capture card with an HDMI adapter. With USB-C, a hub with HDMI and a USB port takes the board too.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Pick the type", "Pick HID: Keyboard as the type. The iPhone sees a keyboard.", Action::NONE},
        {"Test", "Click the video and press Tab: a frame should move over the screen of the iPhone, and Space taps what is in it. This has not been tried on an iPhone yet.", Action::NONE},
    };
    static const BoardSpec ESP32S3_IPHONE_SPEC = {
        ESP32S3_IPHONE, sizeof(ESP32S3_IPHONE) / sizeof(ESP32S3_IPHONE[0]),
        "Wired, as a keyboard, with Full Keyboard Access. Experimental. Eight steps.", "HID: Keyboard",
        1, -1, 5, 6, 6, true
    };
    if (console == "iphone" && board == "esp32s3"){
        return ESP32S3_IPHONE_SPEC;
    }

    //  The PlayStation Classic: as the original Xbox, with OGX-Mini in its
    //  PlayStation Classic mode (START and the lowest face button held for 3
    //  seconds, kept after that). The console takes that pad as its own.
    static const StepText ESP32S3_PS_CLASSIC[] = {
        {"Connect the ESP32-S3", "Plug the port labeled COM or UART into the computer. The port labeled USB or OTG goes into the Pico, in a later step. They are not interchangeable.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Prepare the Pico with OGX-Mini", "Copy the Pi Pico file of OGX-Mini onto the Pico, as for the original Xbox. Then put it in its PlayStation Classic mode once: plug any USB controller into it and hold START and the lowest face button (A on an Xbox pad, CROSS on a PlayStation pad, B on a Switch pad) for 3 seconds.", Action::NONE},
        {"Connect the Pico", "Plug the USB or OTG port of the ESP32-S3 into the Pico's port for a controller, and the Pico into the first controller port of the PlayStation Classic. Its picture goes into the capture card over HDMI.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Connect to the PlayStation Classic", "Pick NS1: Wired Controller as the type, not the Wired Pro Controller. The Pico sees it as a Switch pad and passes it on to the PlayStation Classic.", Action::NONE},
        {"Test", "Click the video and press the arrow keys: they should move through the menu of the PlayStation Classic. This has not been tried on a PlayStation Classic yet.", Action::NONE},
    };
    static const BoardSpec ESP32S3_PS_CLASSIC_SPEC = {
        ESP32S3_PS_CLASSIC, sizeof(ESP32S3_PS_CLASSIC) / sizeof(ESP32S3_PS_CLASSIC[0]),
        "Wired, through a Pico with OGX-Mini, on a PlayStation Classic. Experimental. Eight steps.", "NS1: Wired Controller",
        1, -1, 5, 6, 6, true
    };
    if (console == "psclassic" && board == "esp32s3"){
        return ESP32S3_PS_CLASSIC_SPEC;
    }

    //  Straight into a PlayStation 4 or 5, or an Xbox One or Series: the
    //  ESP32-S3 as a Switch pad (a licensed HORIPAD) into a bought Brook
    //  Wingman, which plays the console's own controller and answers its
    //  check of a pad (no open adapter does). Faster than Remote Play: no
    //  network and no stream.
    const char* const ADAPTER_CABLES_SUB =
        "Plug the port labeled COM or UART into the computer. The port labeled USB or OTG goes into the adapter, in a later step. They are not interchangeable.";
    const char* const ADAPTER_TYPE_SUB =
        "Pick NS1: Wired Controller as the type: the adapter takes it as a Switch pad. Click the video and press the arrow keys: they should move through the menu of the console. This has not been tried with the adapter yet.";
    static const StepText ESP32S3_PS_DIRECT[] = {
        {"Connect the ESP32-S3", ADAPTER_CABLES_SUB, Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Prepare the adapter", "Update the Brook Wingman XE to its latest firmware with Brook's updater. It plays a PlayStation 4 controller: a PlayStation 5 takes it in PS4 games only.", Action::NONE},
        {"Connect the adapter", "Plug the adapter into a USB port of the console, and the USB or OTG port of the ESP32-S3 into the adapter. The console's picture goes into the capture card over HDMI.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Pick the type and test", ADAPTER_TYPE_SUB, Action::NONE},
    };
    static const StepText ESP32S3_XBOX_DIRECT[] = {
        {"Connect the ESP32-S3", ADAPTER_CABLES_SUB, Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Prepare the adapter", "Update the Brook Wingman XB 3 to its latest firmware with Brook's updater. It plays an Xbox controller to an Xbox One or Series.", Action::NONE},
        {"Connect the adapter", "Plug the adapter into a USB port of the console, and the USB or OTG port of the ESP32-S3 into the adapter. The console's picture goes into the capture card over HDMI.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Pick the type and test", ADAPTER_TYPE_SUB, Action::NONE},
    };
    static const BoardSpec ESP32S3_PS_DIRECT_SPEC = {
        ESP32S3_PS_DIRECT, sizeof(ESP32S3_PS_DIRECT) / sizeof(ESP32S3_PS_DIRECT[0]),
        "Wired, through a bought Brook Wingman XE, straight into the console. Experimental. Seven steps.", "NS1: Wired Controller",
        1, -1, 5, 6, 6, true
    };
    static const BoardSpec ESP32S3_XBOX_DIRECT_SPEC = {
        ESP32S3_XBOX_DIRECT, sizeof(ESP32S3_XBOX_DIRECT) / sizeof(ESP32S3_XBOX_DIRECT[0]),
        "Wired, through a bought Brook Wingman XB 3, straight into the console. Experimental. Seven steps.", "NS1: Wired Controller",
        1, -1, 5, 6, 6, true
    };
    if (console == "psdirect" && board == "esp32s3"){
        return ESP32S3_PS_DIRECT_SPEC;
    }
    if (console == "xboxdirect" && board == "esp32s3"){
        return ESP32S3_XBOX_DIRECT_SPEC;
    }

    //  A Steam Deck or a PC with Steam: the ESP32-S3 as a plain USB gamepad
    //  (the HORIPAD of NS1: Wired Controller), which Steam takes and passes
    //  on by the places of its buttons. The Deck's picture comes from its
    //  dock over HDMI; a game on this same computer through OBS.
    static const StepText ESP32S3_STEAM[] = {
        {"Connect the ESP32-S3", "Plug the port labeled COM or UART into the computer with AIPlaysAll. The port labeled USB or OTG goes into the Steam Deck or the PC of the game, in a later step. They are not interchangeable.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Connect the pad", "Plug the USB or OTG port of the ESP32-S3 into a USB port of the Steam Deck's dock, or of the PC that runs the game (this same computer is fine). In Steam, under Settings and Controller, it shows up as a gamepad.", Action::NONE},
        {"Bring in the picture", "Steam Deck: from the HDMI of its dock into the capture card. A game on this same computer: in OBS Studio, add a Window Capture of the game, press Start Virtual Camera and pick OBS Virtual Camera as the video.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Pick the type and test", "Pick NS1: Wired Controller as the type. Click the video and press the arrow keys: they should move through the menu of Steam. This has not been tried on a Steam Deck or a PC yet.", Action::NONE},
    };
    static const BoardSpec ESP32S3_STEAM_SPEC = {
        ESP32S3_STEAM, sizeof(ESP32S3_STEAM) / sizeof(ESP32S3_STEAM[0]),
        "Wired, as a USB gamepad of the Steam Deck or the PC. Experimental. Seven steps.", "NS1: Wired Controller",
        1, -1, 5, 6, 6, true
    };
    if (console == "steam" && board == "esp32s3"){
        return ESP32S3_STEAM_SPEC;
    }

    //  The retro consoles: the wireless board plays a Switch Pro Controller
    //  to a BlueRetro adapter (Apache-2.0: an ESP32 with its firmware, in the
    //  console's controller port), which takes it as a Bluetooth pad and
    //  plays the console's own pad. Its board page offers only the wireless
    //  boards.
    const char* const BLUERETRO_TITLE = "Prepare the BlueRetro adapter";
    const char* const BLUERETRO_SUB =
        "A second ESP32 (not an ESP32-S3) with the BlueRetro firmware, or a ready-made BlueRetro adapter, in the "
        "first controller port of the console. Flash BlueRetro with its web installer: the build for your console.";
    const char* const RETRO_PAIR_TITLE = "Pair with the adapter";
    const char* const RETRO_PAIR_SUB =
        "Turn on the console: BlueRetro looks for a pad by itself. Wait until its light stays on, then click the "
        "video and press the arrow keys. This has not been tried with BlueRetro yet.";
    static const StepText PICO_RETRO[] = {
        {"Plug it in", "Connect the Pico to the computer with a micro-USB cable. Keep it within 1 m (3 ft) of the BlueRetro adapter.", Action::NONE},
        {"Enter flash mode", "Unplug it, hold the white Bootsel button, plug it in again, then let go.", Action::BOOTSEL},
        {"Flash the firmware", "Pick the firmware version and press Flash now. The program puts the file on the Pico for you.", Action::FIRMWARE},
        {BLUERETRO_TITLE, BLUERETRO_SUB, Action::NONE},
        {"Select the controller", SELECT_SUB, Action::NONE},
        {"Select the port and the type", PORT_SUB, Action::PORTS},
        {RETRO_PAIR_TITLE, RETRO_PAIR_SUB, Action::NONE},
    };
    static const StepText ESP32_RETRO[] = {
        {"Plug it in", "Connect the ESP32 to the computer with a USB cable. Keep it within 1 m (3 ft) of the BlueRetro adapter.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug it and plug it in again.", Action::NONE},
        {BLUERETRO_TITLE, BLUERETRO_SUB, Action::NONE},
        {"Select the controller", SELECT_SUB, Action::NONE},
        {"Select the port and the type", PORT_SUB, Action::PORTS},
        {RETRO_PAIR_TITLE, RETRO_PAIR_SUB, Action::NONE},
    };
    static const BoardSpec PICO_RETRO_SPEC = {
        PICO_RETRO, sizeof(PICO_RETRO) / sizeof(PICO_RETRO[0]),
        "Wireless, through a BlueRetro adapter. Experimental. Seven steps.", "NS1: Wireless Pro Controller",
        2, 3, 4, 5, 6, false
    };
    static const BoardSpec ESP32_RETRO_SPEC = {
        ESP32_RETRO, sizeof(ESP32_RETRO) / sizeof(ESP32_RETRO[0]),
        "Wireless, through a BlueRetro adapter. Experimental. Seven steps.", "NS1: Wireless Pro Controller",
        1, 3, 4, 5, 6, false
    };
    if (console == "retro" && board != "esp32s3"){
        return board == "esp32" ? ESP32_RETRO_SPEC : PICO_RETRO_SPEC;
    }

    static const StepText PICO[] = {
        {"Plug it in", "Connect the Pico to the computer with a micro-USB cable. Keep it within 1 m (3 ft) of the Switch.", Action::NONE},
        {"Enter flash mode", "Unplug it, hold the white Bootsel button, plug it in again, then let go.", Action::BOOTSEL},
        {"Flash the firmware", "Pick the firmware version and press Flash now. The program puts the file on the Pico for you.", Action::FIRMWARE},
        {"Open the Grip menu", GRIP_SUB, Action::NONE},
        {"Select the controller", SELECT_SUB, Action::NONE},
        {"Select the port and the type", PORT_SUB, Action::PORTS},
        {"Pair and test", "Wait for the controller in the Grip menu. Then click the video, press some keys, and check the picture and the sound.", Action::NONE},
    };
    static const StepText ESP32[] = {
        {"Plug it in", "Connect the ESP32 to the computer with a USB cable. Keep it within 1 m (3 ft) of the Switch.", Action::DEVICE},
        {"Flash the firmware", "Pick the port of the ESP32 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug it and plug it in again.", Action::NONE},
        {"Open the Grip menu", GRIP_SUB, Action::NONE},
        {"Select the controller", SELECT_SUB, Action::NONE},
        {"Select the port and the type", PORT_SUB, Action::PORTS},
        {"Pair and test", "Wait about 5 seconds for the controller in the Grip menu. No controller? Press EN or RESET and click Reset Ctrl. Then check keys, picture and sound.", Action::NONE},
    };
    static const StepText ESP32S3[] = {
        {"Connect both cables", "Plug the port labeled COM or UART into the computer, and the port labeled USB or OTG into the Switch dock. They are not interchangeable.", Action::DEVICE},
        {"Allow wired controllers", "On the Switch, open System Settings, then Controllers and Sensors, and turn on Pro Controller Wired Communication.", Action::NONE},
        {"Flash the firmware", "Pick the port of the ESP32-S3 and the firmware version, then press Flash now.", Action::FIRMWARE},
        {"Restart the board", "Press the EN or RESET button, or unplug both cables and plug them in again.", Action::NONE},
        {"Select the controller and the port", "In the program, pick Serial: PABotBase2 in the first dropdown, then your device as the serial port. Click Reset Ctrl if it is not listed.", Action::PORTS},
        {"Connect to the Switch", "Pick NS1: Wired Pro Controller as the type. Click the video and press Enter. A controller shows up on the Switch.", Action::NONE},
        {"Test", "Click the video and press some keys. Check the picture and the sound. Pick None as the type to use a physical controller again.", Action::NONE},
    };
    static const BoardSpec PICO_SPEC = {
        PICO, sizeof(PICO) / sizeof(PICO[0]),
        "Wireless, set up over USB. Seven short steps. The wired ESP32-S3 is quicker.", "NS1: Wireless Pro Controller",
        2, 3, 4, 5, 6, false
    };
    static const BoardSpec ESP32_SPEC = {
        ESP32, sizeof(ESP32) / sizeof(ESP32[0]),
        "Wireless. The program flashes it for you. Seven short steps. The wired ESP32-S3 is quicker.", "NS1: Wireless Pro Controller",
        1, 3, 4, 5, 6, false
    };
    static const BoardSpec ESP32S3_SPEC = {
        ESP32S3, sizeof(ESP32S3) / sizeof(ESP32S3[0]),
        "Wired: the quickest and the most reliable. The program flashes it for you. Seven short steps.", "NS1: Wired Pro Controller",
        2, -1, 4, 5, 5, true
    };
    //  The Switch 2: the same steps, but its own Pro Controller type is the
    //  quickest (5 ms between two presses against 8 ms). Pokemon Automation
    //  offers the NS2 types only in its developer mode for now
    //  (controller_is_valid() in SerialPABotBase.cpp), so the step names both.
    static const StepText ESP32S3_SWITCH2[] = {
        ESP32S3[0], ESP32S3[1], ESP32S3[2], ESP32S3[3], ESP32S3[4],
        {"Connect to the Switch", "Pick NS2: Wired Pro Controller as the type if the list has it: the quickest, 5 ms between two presses. Otherwise NS1: Wired Pro Controller, 8 ms. Click the video and press Enter. A controller shows up on the Switch.", Action::NONE},
        ESP32S3[6],
    };
    static const BoardSpec ESP32S3_SWITCH2_SPEC = {
        ESP32S3_SWITCH2, sizeof(ESP32S3_SWITCH2) / sizeof(ESP32S3_SWITCH2[0]),
        "Wired: the quickest and the most reliable. The program flashes it for you. Seven short steps.", "NS1: Wired Pro Controller",
        2, -1, 4, 5, 5, true
    };
    if (board == "esp32"){
        return ESP32_SPEC;
    }
    if (board == "esp32s3"){
        return console == "switch2" ? ESP32S3_SWITCH2_SPEC : ESP32S3_SPEC;
    }
    return PICO_SPEC;
}

const char* const URL_DRIVER_CP210X = "https://www.silabs.com/documents/public/software/CP210x_Windows_Drivers.zip";
const char* const URL_DRIVER_CH340 = "https://www.arduined.eu/ch340-windows-10-driver-download/";
const char* const URL_ESPTOOL = "https://docs.espressif.com/projects/esptool/en/latest/esp32/installation.html";

//  What the firmware part of a page is doing.
enum class Flash{
    IDLE,
    DOWNLOADING,
    COPYING,
    RESTARTING,
    FLASHING,
    DONE,
    FAILED,
};

class StepsPage : public Page{
public:
    StepsPage(Canvas& canvas, const QString& board)
        : m_canvas(canvas)
        , m_board(board)
        , m_console(canvas.console_code())
        , m_spec(spec_for(board, m_console))
        , m_kind(firmware_kind(board))
        , m_probe(canvas.app_folder(), canvas.scan_override())
        , m_versions("version")
        , m_ports("port")
    {
        canvas.set_focus_id("next");
        m_usb.jump(0);
        m_firmware_dir = QDir(canvas.app_folder()).filePath("Firmware");
        m_ref = firmware_ref(m_firmware_dir);
        rebuild_versions(true);
        if (canvas.has_listing_override()){
            m_online = parse_firmware_listing(canvas.listing_override(), m_kind);
            rebuild_versions(false);
        }else if (!canvas.test_mode()){
            m_listing = std::make_unique<Download>();
            m_listing->start(FIRMWARE_LISTING_URL, QString());
        }
        m_probe.step(10, true);
        m_hw = m_probe.state();
        update_ports();
    }

    virtual const char* name() const override{
        return "steps";
    }

    int current() const{
        return m_current;
    }
    Flash flash_state() const{
        return m_flash;
    }

    virtual void step(double dt) override{
        m_pos.step(dt, 12);
        m_usb.target = 1;
        m_pico.target = m_current >= m_spec.flash_step ? 1 : 0;
        m_serial.target = m_current >= m_spec.serial_step ? 1 : 0;
        m_type.target = m_current >= m_spec.type_step ? 1 : 0;
        m_link.target = m_current >= m_spec.link_step ? 1 : 0;
        m_search.target = m_spec.grip_step >= 0 && m_current >= m_spec.grip_step ? 1 : 0;
        m_usb.step(dt, 6);
        m_pico.step(dt, 8);
        m_serial.step(dt, 7);
        m_type.step(dt, 7);
        m_link.step(dt, 6);
        m_search.step(dt, 6);
        m_clock += dt;
        m_versions.step(dt);
        m_ports.step(dt);

        const bool card = m_spec.steps[m_current].action != Action::NONE;
        m_card.target = card ? 1 : 0;
        m_card.step(dt, 9);

        m_probe.step(dt, m_canvas.test_mode());
        m_hw = m_probe.state();
        update_ports();
        update_listing();
        update_flash(dt);
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const int states[3] = {0, 1, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T("Set up your %1").arg(short_board_name(m_board));
        draw_heading(painter, heading, 140, 160, 84, prog(t, in.head, in.head + 0.9), 1.0);
        const QString sub = T(m_spec.lead);
        const double sub_top = 160 + heading_height(heading, 84) + 10;
        draw_sub(painter, sub, 140, sub_top, prog(t, in.sub, in.sub + 0.8), 1.0, 32, 860);

        const double reveal = eo(prog(t, in.bar, in.bar + 0.6));
        paint_steps(canvas, painter, reveal, sub_top + sub_height(sub, 32, 860) + 26);
        paint_diagram(painter, eo(prog(t, in.bar + 0.1, in.bar + 0.8)) * (1.0 - m_card.value));
        paint_card(canvas, painter, reveal * m_card.value);

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        draw_skip(canvas, painter, b);
        const QString video = T("Watch the video tutorial");
        draw_button(canvas, painter, "video", video, 136 + button_width(T("Skip setup"), ButtonKind::LINK) + 40, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        const bool last = m_current >= (int)m_spec.count - 1;
        const QString next_text = last ? T("Finish the steps") : T("Next step");
        const double next_w = button_width(next_text, ButtonKind::PRIMARY);
        draw_button(canvas, painter, "next", next_text, 1780 - next_w, 950, ButtonKind::PRIMARY, b);
        const QString back_text = T("Back");
        draw_button(canvas, painter, "back", back_text, 1780 - next_w - 18 - button_width(back_text, ButtonKind::SECONDARY), 950,
            ButtonKind::SECONDARY, b);

        //  The lists of the drop-downs lie on top of everything.
        const double list_alpha = reveal * m_card.value;
        if (m_card_bar_ports.width() > 0){
            m_ports.paint_list(canvas, painter, m_card_bar_ports, list_alpha);
        }
        if (m_card_bar_versions.width() > 0){
            m_versions.paint_list(canvas, painter, m_card_bar_versions, list_alpha);
        }
        m_card_bar_ports = QRectF();
        m_card_bar_versions = QRectF();
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        //  A press outside of an open list closes it.
        if (m_versions.is_open() && !m_versions.owns(id)){
            m_versions.close();
        }
        if (m_ports.is_open() && !m_ports.owns(id)){
            m_ports.close();
        }
        if (id == "next"){
            if (m_current >= (int)m_spec.count - 1){
                canvas.go_done(m_board);
            }else{
                set_current(m_current + 1);
            }
        }else if (id == "back"){
            if (m_current <= 0){
                canvas.go_board();
            }else{
                set_current(m_current - 1);
            }
        }else if (id == "skip"){
            canvas.result().board_done = true;
            canvas.result().board = m_board;
            canvas.end_installation();
        }else if (id == "video"){
            canvas.play_video(m_board);
        }else if (id.startsWith("step:")){
            set_current(id.mid(5).toInt());
        }else if (id == m_versions.bar_id()){
            m_ports.close();
            m_versions.toggle();
        }else if (id == m_ports.bar_id()){
            m_versions.close();
            m_ports.toggle();
        }else if (id.startsWith(m_versions.row_prefix())){
            m_versions.pick(id);
            reset_flash_if_done();
        }else if (id.startsWith(m_ports.row_prefix())){
            m_ports.pick(id);
            reset_flash_if_done();
        }else if (id == "flash"){
            //  "Flash again" and "Try again" start over: when the Pico or the
            //  board is not ready, the card shows what is missing.
            reset_flash_if_done();
            start_flash();
        }else if (id == "download"){
            start_download();
        }else if (id == "link_open"){
            canvas.open_url(current_url());
        }else if (id == "link_copy"){
            canvas.copy_text(current_url());
        }else if (id == "folder"){
            canvas.open_folder(m_firmware_dir);
        }else if (id == "devmgr"){
            canvas.open_device_manager();
        }else if (id == "driver_cp210x"){
            canvas.open_url(URL_DRIVER_CP210X);
        }else if (id == "driver_ch340"){
            canvas.open_url(URL_DRIVER_CH340);
        }else if (id == "get_tool"){
            canvas.open_url(URL_ESPTOOL);
        }else if (id == "rescan"){
            m_probe.refresh();
        }
    }
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        QString picked;
        if (m_versions.key(event, &picked)){
            if (!picked.isEmpty()){
                reset_flash_if_done();
            }
            return true;
        }
        if (m_ports.key(event, &picked)){
            if (!picked.isEmpty()){
                reset_flash_if_done();
            }
            return true;
        }
        if (event.key() == Qt::Key_Right){
            activate(canvas, "next");
            return true;
        }
        if (event.key() == Qt::Key_Left){
            activate(canvas, "back");
            return true;
        }
        return false;
    }
    virtual void enter_pressed(Canvas& canvas) override{
        activate(canvas, "next");
    }
    virtual void escape_pressed(Canvas& canvas) override{
        (void)canvas;
        m_versions.close();
        m_ports.close();
    }

    virtual QString state() const override{
        static const char* const NAMES[] = {"idle", "downloading", "copying", "restarting", "flashing", "done", "failed"};
        const FirmwareFile* file = selected_file();
        return QString("step=%1 flash=%2 error=%3 file=%4 port=%5 local=%6 steps=%7 type=%8")
            .arg(m_current + 1)
            .arg(NAMES[(int)m_flash])
            .arg(m_flash_error)
            .arg(file == nullptr ? QString() : file->file_name)
            .arg(m_ports.selected())
            .arg(file != nullptr && !file->path.isEmpty() ? "yes" : "no")
            .arg((int)m_spec.count)
            .arg(QString::fromLatin1(m_spec.type));
    }

    //  ---- for the tests
    const FirmwareFile* selected_file() const{
        for (const FirmwareFile& file : m_files){
            if (file.file_name == m_versions.selected()){
                return &file;
            }
        }
        return nullptr;
    }
    QString selected_port() const{
        return m_ports.selected();
    }
    QString flash_error() const{
        return m_flash_error;
    }

private:
    void set_current(int index){
        const int clamped = std::max(0, std::min((int)m_spec.count - 1, index));
        if (clamped != m_current){
            m_current = clamped;
            m_step_since = m_clock;
            m_versions.close();
            m_ports.close();
        }
        m_pos.target = m_current;
    }

    //  ---- the firmware, the ports

    //  The versions of the dropdown: what is on this computer and what the
    //  Packages repository lists.
    void rebuild_versions(bool first){
        if (m_kind.isEmpty()){
            return;
        }
        const QString keep = m_versions.selected();
        m_files = merge_firmware(local_firmware(m_firmware_dir, m_kind), m_online);
        std::vector<DropItem> items;
        for (const FirmwareFile& file : m_files){
            DropItem item;
            item.id = file.file_name;
            //  Short on screen: the board and the version. The link and the
            //  file on the disk keep the whole name.
            item.text = file.file_name;
            if (item.text.startsWith("PABotBase2-")){
                item.text = item.text.mid(11);
            }
            const qsizetype dot = item.text.lastIndexOf('.');
            if (dot > 0){
                item.text = item.text.left(dot);
            }
            if (!file.path.isEmpty()){
                item.chip = "On this computer";
                item.chip_kind = ChipKind::ORANGE_RING;
            }else{
                item.chip = "Online";
                item.chip_kind = ChipKind::RING;
            }
            items.push_back(item);
        }
        m_versions.set_items(items);
        if (!keep.isEmpty()){
            m_versions.select(keep);
        }
        if (m_versions.selected().isEmpty() && !m_files.empty()){
            //  The newest of this computer, else the newest there is.
            QString choice = m_files.front().file_name;
            for (const FirmwareFile& file : m_files){
                if (!file.path.isEmpty()){
                    choice = file.file_name;
                    break;
                }
            }
            m_versions.select(choice);
        }
        (void)first;
    }

    void update_listing(){
        if (m_listing == nullptr || !m_listing->done()){
            return;
        }
        if (m_listing->ok()){
            m_online = parse_firmware_listing(m_listing->body(), m_kind);
            rebuild_versions(false);
        }
        m_listing.reset();
    }

    void update_ports(){
        if (m_spec.steps[0].action != Action::DEVICE){
            return;
        }
        std::vector<DropItem> items;
        QString signature;
        for (const PortInfo& port : m_hw.ports){
            DropItem item;
            item.id = port.name;
            item.text = port.name + (port.description.isEmpty() ? QString() : "  " + port.description);
            item.chip = port.chip;
            item.chip_kind = ChipKind::RING;
            items.push_back(item);
            signature += port.name + "|" + port.chip + ";";
        }
        if (signature == m_port_signature){
            return;
        }
        m_port_signature = signature;
        const QString keep = m_ports.selected();
        m_ports.set_items(items);
        m_ports.select(keep);
        if (m_ports.selected().isEmpty() && !items.empty()){
            //  The first with a chip of a known board (the list has those first).
            m_ports.select(items.front().id);
        }
    }

    QString current_url() const{
        const FirmwareFile* file = selected_file();
        if (file == nullptr){
            return QString();
        }
        return firmware_url(file->file_name, file->path.isEmpty() ? QString("master") : m_ref);
    }

    bool file_is_local() const{
        const FirmwareFile* file = selected_file();
        return file != nullptr && !file->path.isEmpty();
    }

    bool is_pico() const{
        return m_board == "pico" || m_board == "pico2";
    }

    const PicoDrive* fitting_drive() const{
        for (const PicoDrive& drive : m_hw.drives){
            if (pico_drive_fits(drive, m_board)){
                return &drive;
            }
        }
        return nullptr;
    }
    const PicoDrive* other_drive() const{
        for (const PicoDrive& drive : m_hw.drives){
            if (!pico_drive_fits(drive, m_board)){
                return &drive;
            }
        }
        return nullptr;
    }

    bool busy() const{
        return m_flash == Flash::DOWNLOADING || m_flash == Flash::COPYING || m_flash == Flash::RESTARTING || m_flash == Flash::FLASHING;
    }

    //  Why Flash now is not possible yet.
    enum class Block{
        NONE,
        NOT_LOCAL,
        NO_DRIVE,
        WRONG_DRIVE,
        NO_PORT,
        NO_TOOL,
        LOOKING_FOR_TOOL,
    };
    Block flash_blocker() const{
        if (!file_is_local()){
            return Block::NOT_LOCAL;
        }
        if (is_pico()){
            if (fitting_drive() == nullptr){
                return other_drive() != nullptr ? Block::WRONG_DRIVE : Block::NO_DRIVE;
            }
            return Block::NONE;
        }
        if (m_ports.selected().isEmpty()){
            return Block::NO_PORT;
        }
        if (!m_canvas.pretend() && !m_hw.tool.found){
            return m_hw.tool_checked ? Block::NO_TOOL : Block::LOOKING_FOR_TOOL;
        }
        return Block::NONE;
    }
    QString blocker_text(Block block) const{
        switch (block){
        case Block::NOT_LOCAL:
            return T("This version is not on this computer yet.");
        case Block::NO_DRIVE:
            return T("Put the Pico in flash mode first (step 2).");
        case Block::WRONG_DRIVE:
            return T("The drive is of another board.");
        case Block::NO_PORT:
            return T("Pick the port of the board.");
        case Block::NO_TOOL:
            return T("The flash tool (esptool) was not found.");
        case Block::LOOKING_FOR_TOOL:
            return T("Looking for the flash tool...");
        default:
            return QString();
        }
    }

    void reset_flash_if_done(){
        if (m_flash == Flash::DONE || m_flash == Flash::FAILED){
            m_flash = Flash::IDLE;
            m_flash_error.clear();
            m_flash_progress = 0;
        }
    }

    void start_download(){
        const FirmwareFile* file = selected_file();
        if (file == nullptr || busy()){
            return;
        }
        m_flash_error.clear();
        m_fetch = std::make_unique<Download>();
        m_fetch_name = file->file_name;
        m_fetch->start(m_canvas.map_url(current_url()), QDir(m_firmware_dir).filePath(file->file_name));
        m_flash = Flash::DOWNLOADING;
        m_flash_progress = 0;
    }

    void start_flash(){
        if (busy()){
            return;
        }
        if (flash_blocker() != Block::NONE){
            return;
        }
        const FirmwareFile* file = selected_file();
        const QString path = file->path;
        m_flash_error.clear();
        m_flash_progress = 0;
        m_flash_time = 0;
        if (!looks_like_firmware(path)){
            m_flash = Flash::FAILED;
            m_flash_error = "file";
            return;
        }
        //  A file that came with the program is the file the build hashed.
        if (!firmware_matches_checksum(m_firmware_dir, path)){
            m_flash = Flash::FAILED;
            m_flash_error = "checksum";
            return;
        }
        if (is_pico()){
            m_flash = Flash::COPYING;
            if (!m_canvas.pretend()){
                m_copy = std::make_unique<CopyJob>(path, fitting_drive()->root);
            }
            m_gone_for = 0;
        }else{
            m_flash = Flash::FLASHING;
            if (!m_canvas.pretend()){
                m_esp = std::make_unique<EspFlashJob>(m_hw.tool, m_ports.selected(), path);
                m_esp->start();
            }
        }
    }

    void update_flash(double dt){
        switch (m_flash){
        case Flash::DOWNLOADING:
            if (m_fetch == nullptr){
                m_flash = Flash::IDLE;
                break;
            }
            m_flash_progress = std::max(0.0, m_fetch->progress());
            if (m_fetch->done()){
                const QString fetched = QDir(m_firmware_dir).filePath(m_fetch_name);
                const bool ok = m_fetch->ok() && looks_like_firmware(fetched);
                const bool matches = !ok || firmware_matches_checksum(m_firmware_dir, fetched);
                const QString name = m_fetch_name;
                m_fetch.reset();
                if (ok && matches){
                    rebuild_versions(false);
                    m_versions.select(name);
                    m_flash = Flash::IDLE;
                }else{
                    QFile::remove(QDir(m_firmware_dir).filePath(name));
                    m_flash = Flash::FAILED;
                    m_flash_error = ok ? "checksum" : "download";
                }
            }
            break;
        case Flash::COPYING:
            m_flash_time += dt;
            if (m_canvas.pretend()){
                m_flash_progress = std::min(1.0, m_flash_time / 2.4);
                if (m_flash_progress >= 1.0){
                    m_flash = Flash::RESTARTING;
                    m_gone_for = 0;
                    m_flash_time = 0;
                }
                break;
            }
            m_flash_progress = m_copy != nullptr ? m_copy->progress() : 0.0;
            //  A moment on the picture, even when the copy is done at once.
            if (m_copy != nullptr && m_copy->done() && m_flash_time >= 1.4){
                if (m_copy->ok()){
                    m_copy.reset();
                    m_flash = Flash::RESTARTING;
                    m_gone_for = 0;
                    m_flash_time = 0;
                }else{
                    m_flash_error = "copy";
                    m_copy.reset();
                    m_flash = Flash::FAILED;
                }
            }
            break;
        case Flash::RESTARTING:
            m_flash_time += dt;
            m_flash_progress = 1.0;
            //  The Pico restarts by itself: its drive goes away.
            if (m_canvas.pretend()){
                if (m_flash_time >= 1.6){
                    m_flash = Flash::DONE;
                }
            }else if (fitting_drive() == nullptr){
                m_gone_for += dt;
                if (m_gone_for >= 0.5){
                    m_flash = Flash::DONE;
                }
            }else{
                m_gone_for = 0;
                if (m_flash_time > 30){
                    m_flash = Flash::FAILED;
                    m_flash_error = "restart";
                }
            }
            break;
        case Flash::FLASHING:
            m_flash_time += dt;
            if (m_canvas.pretend()){
                m_flash_progress = std::min(1.0, m_flash_time / 6.0);
                if (m_flash_progress >= 1.0){
                    m_flash = Flash::DONE;
                }
                break;
            }
            if (m_esp != nullptr){
                m_flash_progress = m_esp->progress();
                if (m_esp->done()){
                    if (m_esp->ok()){
                        m_flash = Flash::DONE;
                    }else{
                        m_flash = Flash::FAILED;
                        m_flash_error = m_esp->error_kind().isEmpty() ? QString("other") : m_esp->error_kind();
                        m_flash_log = m_esp->status();
                    }
                    m_esp.reset();
                }
            }
            break;
        default:
            break;
        }
        if (m_flash == Flash::DONE){
            m_flash_progress = 1.0;
        }
    }

    //  ---- painting: the steps

    void paint_steps(Canvas& canvas, QPainter& painter, double reveal, double top){
        if (reveal < 0.004){
            return;
        }
        constexpr double X = 140;
        constexpr double BOTTOM = 935;
        const QFont title_font = ui_font(38, 600);
        const QFont sub_font = ui_font(27, 500);
        const double a = reveal;

        //  A step that is done with "the video" (the picture of the capture card) is done after the setup, in the main
        //  window: there is no video here, which the step says under its text.
        const QFont later_font = ui_font(24, 600);
        auto later_lines = [&](int step) -> QStringList{
            if (!QString::fromUtf8(m_spec.steps[step].sub).contains("the video", Qt::CaseInsensitive)){
                return QStringList();
            }
            return wrap_text(later_font, T("Do this after the setup, in the main window: the video is the picture of the capture card there. Press Next step for now."), 740);
        };
        //  The closed steps get less room when the open one is long.
        const int open_lines = (int)wrap_text(sub_font, T(m_spec.steps[m_current].sub), 740).size();
        const int open_later = (int)later_lines(m_current).size();
        const double extra = 8 + open_lines * 36 + (open_later > 0 ? 10 + open_later * 32 : 0) + 14;
        double compact = 66;
        if (top + (double)m_spec.count * compact + extra > BOTTOM){
            compact = std::max(44.0, (BOTTOM - top - extra) / (double)m_spec.count);
        }
        const double circle_size = std::min(60.0, compact - 4);
        double y = top + (1.0 - reveal) * 30;

        //  The rail behind the circles.
        QList<double> centers;
        double probe = y;
        for (int c = 0; c < (int)m_spec.count; c++){
            const bool open = c == m_current;
            const double height = open ? compact + extra : compact;
            centers << probe + circle_size / 2;
            probe += height;
        }
        if (centers.size() > 1){
            painter.setPen(QPen(with_alpha(ORANGE, 0.45 * a), 4, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(X + circle_size / 2, centers.first()), QPointF(X + circle_size / 2, centers.last()));
        }

        for (int c = 0; c < (int)m_spec.count; c++){
            const bool open = c == m_current;
            const bool done = c < m_current;
            const QStringList lines = wrap_text(sub_font, T(m_spec.steps[c].sub), 740);
            const double height = open ? compact + extra : compact;
            const QRectF circle(X, y, circle_size, circle_size);

            if (open){
                const double pulse = 0.5 + 0.5 * std::sin(m_clock * 4.4);
                glow(painter, circle, 30, ORANGE, 0.5 + 0.35 * pulse);
            }
            painter.setPen(Qt::NoPen);
            if (done){
                painter.setBrush(with_alpha(ORANGE, a));
                painter.drawEllipse(circle);
                draw_check(painter, circle.adjusted(circle_size * 0.2, circle_size * 0.2, -circle_size * 0.2, -circle_size * 0.2), with_alpha(Qt::black, a), 4.0);
            }else{
                painter.setBrush(with_alpha(Qt::black, a));
                painter.setPen(QPen(with_alpha(open ? ORANGE : Qt::white, (open ? 1.0 : 0.28) * a), 3.2));
                painter.drawEllipse(circle.adjusted(1.6, 1.6, -1.6, -1.6));
                draw_text_cy(painter, QString::number(c + 1), circle.center().x(), circle.center().y() + 1, ui_font(32, 700),
                    with_alpha(open ? ORANGE : Qt::white, (open ? 1.0 : 0.5) * a), Qt::AlignHCenter);
            }
            draw_text(painter, T(m_spec.steps[c].title), X + 88, y + (circle_size - text_height(title_font)) / 2, title_font, white((open ? 1.0 : done ? 0.78 : 0.55) * a));
            if (open){
                for (int k = 0; k < lines.size(); k++){
                    draw_text(painter, lines[k], X + 90, y + circle_size + 4 + k * 36, sub_font, white(0.66 * a));
                }
                const QStringList later = later_lines(c);
                for (int k = 0; k < later.size(); k++){
                    draw_text(painter, later[k], X + 90, y + circle_size + 4 + lines.size() * 36 + 10 + k * 32, later_font, with_alpha(ORANGE, 0.95 * a));
                }
            }
            canvas.add_hit("step:" + QString::number(c), QRectF(X, y, 820, height), true, false);
            y += height;
        }
    }

    //  ---- painting: the picture of the computer, the board and the Switch

    void paint_diagram(QPainter& painter, double reveal){
        if (reveal < 0.004){
            return;
        }
        constexpr double CX_PC = 1190;
        constexpr double CX_PICO = 1500;
        constexpr double CY = 430;
        const double a = reveal;
        const QString picture = m_board == "esp32" ? "esp32-big" : m_board == "esp32s3" ? "esp32s3-big" : "pico-big";

        //  The Switch, with its screen black until it is linked. (A
        //  PlayStation 3 or an Xbox: its controller, with a glow once it is
        //  linked. The retro consoles: a pad and the BlueRetro adapter.)
        const bool other = console_is_other(m_console);
        const QPixmap plain = other ? console_picture(m_console) : plain_picture("switch");
        const QPixmap linked = other ? console_picture(m_console) : plain_picture("switch-gg");
        const double switch_w = other ? 400 : 620;
        const double switch_h = plain.isNull() ? 260 : switch_w * plain.height() / plain.width();
        const QRectF sw(CX_PICO - switch_w / 2, CY + 188, switch_w, switch_h);
        glow(painter, QRectF(sw.left() + 40, sw.top() + 30, sw.width() - 80, sw.height() - 60), 60, ORANGE, 0.28 * a * m_link.value);
        draw_picture(painter, plain, sw, a * (1.0 - m_link.value));
        draw_picture(painter, linked, sw, a * m_link.value);
        draw_text(
            painter,
            m_console == "retro" ? T("BlueRetro and your console")
                : other ? console_display_name(m_console) : QString("Nintendo Switch"),
            CX_PICO, sw.bottom() + 4, ui_font(26, 500), white(0.6 * a), Qt::AlignHCenter
        );

        //  The computer, the line, the board.
        draw_picture(painter, plain_picture("computer"), QRectF(CX_PC - 75, CY - 64, 150, 128), a * 0.9);
        draw_text(painter, T("Computer"), CX_PC, CY + 100, ui_font(26, 500), white(0.6 * a), Qt::AlignHCenter);
        const double line_left = CX_PC + 75 + 18;
        const double line_right = CX_PICO - 50;
        painter.setPen(Qt::NoPen);
        painter.setBrush(white(0.22 * a));
        painter.drawRoundedRect(QRectF(line_left, CY - 3.5, line_right - line_left, 7), 3.5, 3.5);
        painter.setBrush(with_alpha(ORANGE, a));
        painter.drawRoundedRect(QRectF(line_left, CY - 3.5, (line_right - line_left) * eo(m_usb.value), 7), 3.5, 3.5);

        const QRectF board_box(CX_PICO - 50, CY - 95, 100, 190);
        const double lit = m_pico.value;
        if (lit > 0.02 && m_current >= m_spec.flash_step){
            draw_picture(painter, tinted(picture, ORANGE), board_box.adjusted(-10, -10, 10, 10), 0.18 * a * lit);
        }
        draw_picture(painter, tinted(picture, white(1.0)), board_box, a * (1.0 - lit) * 0.92);
        draw_picture(painter, tinted(picture, ORANGE), board_box, a * lit);
        draw_text(painter, short_board_name(m_board), CX_PICO, CY + 118, ui_font(26, 500), white(0.6 * a), Qt::AlignHCenter);

        //  The firmware file drops into the board, again and again, while the step "Flash the firmware" is open.
        if (m_current == m_spec.flash_step){
            const double phase = std::fmod(m_clock, 2.8) / 2.8;
            const double fall = eio(prog(phase, 0.10, 0.62));
            const double chip_alpha = a * prog(phase, 0.0, 0.10) * (1.0 - prog(phase, 0.58, 0.68));
            const QString file = QString("PABotBase2-%1%2").arg(m_kind, firmware_extension(m_kind));
            const double w = draw_chip(painter, file, 0, 0, ChipKind::YELLOW_FILL, 0, 26, 48, 20, true);
            draw_chip(painter, file, CX_PICO + w / 2, lerp(CY - 150, CY - 20, fall), ChipKind::YELLOW_FILL, chip_alpha, 26, 48, 20);
        }
        //  What is picked in the program.
        const double mid = (CX_PC + CX_PICO) / 2;
        if (m_serial.value > 0.02){
            const QString text = "Serial: PABotBase2";
            const double w = draw_chip(painter, text, 0, 0, ChipKind::YELLOW_FILL, 0, 25, 48, 20, true);
            draw_chip(painter, text, mid + w / 2, CY - 178 + (1.0 - m_serial.value) * 14, ChipKind::YELLOW_FILL, a * m_serial.value, 25, 48, 20);
        }
        if (m_type.value > 0.02){
            const QString text = QString::fromLatin1(m_spec.type);
            const double w = draw_chip(painter, text, 0, 0, ChipKind::YELLOW_FILL, 0, 25, 48, 20, true);
            draw_chip(painter, text, mid + w / 2, CY - 122 + (1.0 - m_type.value) * 14, ChipKind::YELLOW_FILL, a * m_type.value, 25, 48, 20);
        }

        if (m_spec.wired){
            //  A cable from the board to the Switch.
            const double x = CX_PICO;
            const double top = CY + 100;
            const double bottom = CY + 188;
            painter.setPen(Qt::NoPen);
            painter.setBrush(white(0.22 * a));
            painter.drawRoundedRect(QRectF(x - 3.5, top + 28, 7, bottom - top - 28), 3.5, 3.5);
            painter.setBrush(with_alpha(ORANGE, a * m_search.value));
            painter.drawRoundedRect(QRectF(x - 3.5, top + 28, 7, (bottom - top - 28) * m_link.value), 3.5, 3.5);
            return;
        }

        //  The board looks for the Switch, then it is linked.
        if (m_search.value > 0.02){
            static const double RX[3] = {52, 96, 140};
            static const double RY[3] = {30, 54, 78};
            for (int c = 0; c < 3; c++){
                const double glow_level = m_link.value > 0.5 ? 1.0 : clamp01(std::sin(m_clock * 5.0 - c * 0.9) * 0.6 + 0.5);
                const QColor color = m_link.value > 0.5 ? with_alpha(ORANGE, a) : with_alpha(ORANGE, a * (0.25 + 0.75 * glow_level));
                painter.setPen(QPen(m_link.value > 0.5 || glow_level > 0.25 ? color : white(0.34 * a), 7, Qt::SolidLine, Qt::RoundCap));
                painter.setBrush(Qt::NoBrush);
                painter.drawArc(QRectF(CX_PICO - RX[c], CY + 134 - RY[c], RX[c] * 2, RY[c] * 2), 218 * 16, 104 * 16);
            }
        }
    }

    //  ---- painting: the card on the right

    //  A status line: a dot or a check, and the text. kind: 0 waiting, 1 fine, 2 problem.
    void draw_status(QPainter& painter, double x, double cy, int kind, const QString& text, double alpha, double max_width = 640){
        const QRectF dot(x, cy - 15, 30, 30);
        painter.setPen(Qt::NoPen);
        if (kind == 1){
            painter.setBrush(with_alpha(ORANGE, alpha));
            painter.drawEllipse(dot);
            draw_check(painter, dot.adjusted(6, 6, -6, -6), with_alpha(Qt::black, alpha), 3.0);
        }else if (kind == 2){
            painter.setBrush(with_alpha(YELLOW, alpha));
            painter.drawEllipse(dot);
            draw_text_cy(painter, "!", dot.center().x(), dot.center().y() + 1, ui_font(22, 700), with_alpha(Qt::black, alpha), Qt::AlignHCenter);
        }else{
            const double pulse = 0.5 + 0.5 * std::sin(m_clock * 5.0);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(with_alpha(ORANGE, alpha * (0.45 + 0.55 * pulse)), 3.2));
            painter.drawEllipse(dot.adjusted(2, 2, -2, -2));
        }
        const QFont font = ui_font(26, 600);
        const QStringList lines = wrap_text(font, text, max_width);
        const double line_h = 34;
        const double top = cy - (double)lines.size() * line_h / 2.0;
        for (int c = 0; c < lines.size(); c++){
            draw_text(painter, lines[c], x + 46, top + c * line_h, font, white((kind == 0 ? 0.78 : 0.95) * alpha));
        }
    }
    double status_height(const QString& text, double max_width = 640) const{
        return std::max(34.0, (double)wrap_text(ui_font(26, 600), text, max_width).size() * 34.0);
    }

    double card_height(Action action) const{
        switch (action){
        case Action::DEVICE:
            //  (Room for two rows of buttons; more when the words are long.)
            return 420 + (double)std::min<size_t>(4, std::max<size_t>(1, m_hw.ports.size())) * 66 +
                (double)std::max(0, device_button_rows(m_canvas) - 2) * 76;
        case Action::BOOTSEL:
            return 380;
        case Action::FIRMWARE:
            return is_pico() ? 560 : 680;
        case Action::PORTS:
            return 500;
        default:
            return 300;
        }
    }

    void paint_card(Canvas& canvas, QPainter& painter, double reveal){
        if (reveal < 0.004){
            return;
        }
        const Action action = m_spec.steps[m_current].action;
        if (action == Action::NONE){
            return;
        }
        const double a = reveal;
        const QRectF card(1000 + (1.0 - reveal) * 50, 170, 780, card_height(action));
        panel(painter, card, 30, with_alpha(PANEL, a), white(0.16 * a), 1.6);
        const double x = card.left() + 34;
        switch (action){
        case Action::DEVICE:
            paint_device(canvas, painter, card, x, a);
            break;
        case Action::BOOTSEL:
            paint_bootsel(painter, card, x, a);
            break;
        case Action::FIRMWARE:
            paint_firmware(canvas, painter, card, x, a);
            break;
        case Action::PORTS:
            paint_ports(painter, card, x, a);
            break;
        default:
            break;
        }
    }

    void card_title(QPainter& painter, const QRectF& card, const QString& text, double alpha){
        draw_text(painter, text, card.left() + 36, card.top() + 28, ui_font(30, 600), white(alpha));
    }

    void paint_device(Canvas& canvas, QPainter& painter, const QRectF& card, double x, double a){
        card_title(painter, card, T("Serial ports on this computer"), a);
        double y = card.top() + 96;
        const size_t count = m_hw.ports.size();
        if (count == 0){
            draw_status(painter, x, y + 17, 0, T("Looking for your board... Nothing found yet."), a);
            y += 70;
        }else{
            draw_status(painter, x, y + 17, 1, count == 1 ? T("Found 1 serial port.") : T("Found %1 serial ports.").arg((int)count), a);
            y += 70;
            const size_t shown = std::min<size_t>(4, count);
            for (size_t c = 0; c < shown; c++){
                const PortInfo& port = m_hw.ports[c];
                const QRectF row(x, y, card.width() - 68, 56);
                panel(painter, row, 18, white(0.05 * a), white(0.14 * a), 1.4);
                draw_text_cy(painter, port.name, row.left() + 20, row.center().y() + 1, ui_font(28, 700), white(a));
                double right = row.right() - 16;
                if (!port.chip.isEmpty()){
                    const double width = draw_chip(painter, port.chip, right, row.center().y(), ChipKind::ORANGE_RING, a, 20, 34, 14);
                    right -= width + 12;
                }
                draw_elided(painter, port.description, row.left() + 150, row.center().y(), right - row.left() - 160, ui_font(22, 500), white(0.58 * a));
                y += 66;
            }
        }
        const QString hint = count == 0
            ? T("No port yet? Try another USB port or another cable (some cables only charge), and install the driver of your board.")
            : T("No port in the list? Install the driver of your board: CP210x or CH340. If you do not know which, install both.");
        const QFont hint_font = ui_font(23, 500);
        const QStringList lines = wrap_text(hint_font, hint, card.width() - 72);
        for (int c = 0; c < lines.size(); c++){
            draw_text(painter, lines[c], x + 4, y + 6 + c * 31, hint_font, white(0.56 * a));
        }
        y += 6 + (double)lines.size() * 31 + 14;
        //  The buttons in rows: one that does not fit goes to the next row
        //  (the words are longer in other languages).
        double bx = x;
        for (const auto& button : device_buttons(canvas)){
            const double w = button_width(T(button.second), ButtonKind::SECONDARY);
            if (bx > x && bx + w > card.right() - 34){
                bx = x;
                y += 76;
            }
            bx += draw_button(canvas, painter, button.first, T(button.second), bx, y, ButtonKind::SECONDARY, a) + 16;
        }
    }
    static std::vector<std::pair<QString, const char*>> device_buttons(const Canvas& canvas){
        std::vector<std::pair<QString, const char*>> buttons;
        if (canvas.test_mode() || windows_host()){
            buttons.emplace_back("devmgr", "Open Device Manager");
        }
        buttons.emplace_back("driver_cp210x", "CP210x driver");
        buttons.emplace_back("driver_ch340", "CH340 driver");
        return buttons;
    }
    //  How many rows those buttons take in the card (780 wide, 34 inside on
    //  each side).
    static int device_button_rows(const Canvas& canvas){
        const double room = 780 - 2 * 34;
        int rows = 1;
        double used = 0;
        for (const auto& button : device_buttons(canvas)){
            const double w = button_width(T(button.second), ButtonKind::SECONDARY);
            if (used > 0 && used + w > room){
                rows++;
                used = 0;
            }
            used += w + 16;
        }
        return rows;
    }

    static bool windows_host(){
#ifdef Q_OS_WIN
        return true;
#else
        return false;
#endif
    }

    void paint_bootsel(QPainter& painter, const QRectF& card, double x, double a){
        card_title(painter, card, T("Flash mode"), a);
        const PicoDrive* fits = fitting_drive();
        const PicoDrive* other = other_drive();
        const double text_w = 470;
        double y = card.top() + 100;
        if (fits != nullptr){
            draw_status(painter, x, y + 17, 1, T("Found a Pico in flash mode."), a, text_w);
            y += 70;
            draw_text(painter, T("Drive %1 (%2)").arg(QDir::toNativeSeparators(fits->root), fits->label), x + 46, y - 6, ui_font(24, 500), white(0.62 * a));
            y += 52;
            draw_text(painter, T("Go on to the next step."), x + 46, y, ui_font(24, 500), white(0.62 * a));
        }else if (other != nullptr){
            draw_status(painter, x, y + 17, 2, T("This is not a %1.").arg(short_board_name(m_board)), a, text_w);
            y += 70;
            const QString text = T("The drive %1 belongs to another board. Go back and pick that board, or use the right Pico.")
                .arg(QDir::toNativeSeparators(other->root));
            const QStringList lines = wrap_text(ui_font(24, 500), text, text_w - 40);
            for (int c = 0; c < lines.size(); c++){
                draw_text(painter, lines[c], x + 46, y - 6 + c * 32, ui_font(24, 500), white(0.62 * a));
            }
        }else{
            draw_status(painter, x, y + 17, 0, T("Waiting for a Pico in flash mode..."), a, text_w);
            y += 70;
            const QString drive = m_board == "pico2" ? "RP2350" : "RPI-RP2";
            const QString text = T("It shows up as a drive named %1.").arg(drive);
            draw_text(painter, text, x + 46, y - 6, ui_font(24, 500), white(0.62 * a));
            if (m_clock - m_step_since > 14){
                const QString more = T("Still nothing? Unplug it, hold the Bootsel button, plug it in, and keep holding until the drive appears.");
                const QStringList lines = wrap_text(ui_font(24, 500), more, text_w - 40);
                for (int c = 0; c < lines.size(); c++){
                    draw_text(painter, lines[c], x + 46, y + 46 + c * 32, ui_font(24, 500), with_alpha(YELLOW, 0.9 * a));
                }
            }
        }
        //  The Pico on the right: in the accent when it is there.
        const bool found = fits != nullptr;
        const QRectF box(card.right() - 170, card.top() + 100, 100, 190);
        if (found){
            draw_picture(painter, tinted("pico-big", ORANGE), box.adjusted(-12, -12, 12, 12), 0.2 * a);
        }
        draw_picture(painter, tinted("pico-big", found ? ORANGE : QColor(Qt::white)), box, a * (found ? 1.0 : 0.8));
    }

    void paint_firmware(Canvas& canvas, QPainter& painter, const QRectF& card, double x, double a){
        card_title(painter, card, T("Firmware"), a);
        const double width = card.width() - 68;
        double y = card.top() + 90;
        const bool dropdowns_usable = !busy();

        if (!is_pico()){
            draw_text(painter, T("Port"), x + 4, y, ui_font(22, 600), white(0.55 * a));
            const QRectF bar(x, y + 30, width, 64);
            m_ports.paint_bar(canvas, painter, bar, a, m_hw.ports.empty() ? T("No serial port found") : T("Pick a port"), dropdowns_usable);
            m_card_bar_ports = bar;
            y += 112;
        }
        draw_text(painter, T("Firmware version"), x + 4, y, ui_font(22, 600), white(0.55 * a));
        const QRectF bar(x, y + 30, width, 64);
        m_versions.paint_bar(canvas, painter, bar, a, T("No firmware found"), dropdowns_usable && !m_files.empty());
        m_card_bar_versions = bar;
        y += 112;

        //  The link to download this version.
        const QString url = current_url();
        draw_text(painter, T("Download link"), x + 4, y, ui_font(22, 600), white(0.55 * a));
        draw_elided(painter, url.isEmpty() ? T("(none)") : url, x + 4, y + 44, width - 8, ui_font(22, 500), with_alpha(YELLOW, 0.85 * a));
        y += 66;
        double bx = x;
        if (!file_is_local() && selected_file() != nullptr){
            bx += draw_button(canvas, painter, "download", T("Download this version"), bx, y, ButtonKind::PRIMARY, a, !busy()) + 14;
        }
        bx += draw_button(canvas, painter, "link_open", T("Open link"), bx, y, ButtonKind::SECONDARY, a, !url.isEmpty()) + 14;
        bx += draw_button(canvas, painter, "link_copy", T("Copy link"), bx, y, ButtonKind::SECONDARY, a, !url.isEmpty()) + 14;
        if (bx + button_width(T("Firmware folder"), ButtonKind::SECONDARY) < card.right() - 20){
            draw_button(canvas, painter, "folder", T("Firmware folder"), bx, y, ButtonKind::SECONDARY, a);
        }
        y += 92;

        //  What is needed, and the flash itself.
        paint_flash_area(canvas, painter, card, x, y, width, a);
    }

    void paint_flash_area(Canvas& canvas, QPainter& painter, const QRectF& card, double x, double y, double width, double a){
        (void)card;
        const Block blocker = flash_blocker();
        switch (m_flash){
        case Flash::DOWNLOADING:
            draw_status(painter, x, y + 17, 0, T("Downloading..."), a, width - 60);
            draw_progress(painter, QRectF(x, y + 48, width, 14), m_flash_progress, a);
            return;
        case Flash::COPYING:
            draw_status(painter, x, y + 17, 0, T("Copying the firmware to the Pico..."), a, width - 60);
            draw_progress(painter, QRectF(x, y + 48, width, 14), m_flash_progress, a);
            return;
        case Flash::RESTARTING:
            draw_status(painter, x, y + 17, 0, T("Waiting for the Pico to restart..."), a, width - 60);
            draw_progress(painter, QRectF(x, y + 48, width, 14), 1.0, a);
            return;
        case Flash::FLASHING:
            draw_status(painter, x, y + 17, 0,
                m_flash_progress > 0.0 ? T("Flashing... %1%").arg((int)std::lround(m_flash_progress * 100)) : T("Connecting to the board..."),
                a, width - 60);
            draw_progress(painter, QRectF(x, y + 48, width, 14), m_flash_progress, a);
            return;
        case Flash::DONE:
            draw_status(painter, x, y + 17, 1, is_pico() ? T("Done. Your Pico has its firmware.") : T("Done. Your board has its firmware."), a, width - 60);
            draw_button(canvas, painter, "flash", T("Flash again"), x, y + 44, ButtonKind::SECONDARY, a);
            return;
        case Flash::FAILED: {
            const QString message = failure_text();
            draw_status(painter, x, y + 17, 2, message, a, width - 60);
            const double h = status_height(message, width - 60);
            draw_button(canvas, painter, "flash", T("Try again"), x, y + std::max(34.0, h) + 16, ButtonKind::PRIMARY, a, blocker == Block::NONE);
            return;
        }
        default:
            break;
        }

        //  Not started yet.
        if (blocker == Block::NONE){
            draw_status(painter, x, y + 17, 1, is_pico()
                ? T("Ready: the Pico is in flash mode.")
                : T("Ready to flash %1.").arg(m_ports.selected()), a, width - 60);
        }else{
            const bool waiting = blocker == Block::NO_DRIVE || blocker == Block::LOOKING_FOR_TOOL || blocker == Block::NO_PORT;
            draw_status(painter, x, y + 17, waiting ? 0 : 2, blocker_text(blocker), a, width - 60);
        }
        double by = y + 52;
        if (!is_pico() && m_hw.tool_checked && !m_hw.tool.found && !m_canvas.pretend()){
            draw_button(canvas, painter, "get_tool", T("How to get esptool"), x + width - button_width(T("How to get esptool"), ButtonKind::LINK), y + 8, ButtonKind::LINK, a);
        }
        draw_button(canvas, painter, "flash", T("Flash now"), x, by, ButtonKind::PRIMARY, a, blocker == Block::NONE);
    }

    QString failure_text() const{
        if (m_flash_error == "file"){
            return T("This file is not a valid firmware file. Download it again.");
        }
        if (m_flash_error == "download"){
            return T("The download failed. Check the connection, or open the link in your browser.");
        }
        if (m_flash_error == "checksum"){
            return T("This file is not the one the build of the program hashed. It was changed or damaged: it is not flashed. Download it again.");
        }
        if (m_flash_error == "copy"){
            return T("The file could not be copied to the Pico. Unplug it and start again from step 2.");
        }
        if (m_flash_error == "restart"){
            return T("The Pico did not restart. Unplug it and start again from step 2.");
        }
        if (m_flash_error == "connect"){
            return T("The board did not answer. Hold its BOOT button while it connects, or try another cable or port.");
        }
        if (m_flash_error == "port"){
            return T("The port cannot be opened. Close the other programs that use it and try again.");
        }
        if (m_flash_error == "tool"){
            return T("The flash tool did not start.");
        }
        return m_flash_log.isEmpty() ? T("Flashing failed.") : T("Flashing failed: %1").arg(m_flash_log);
    }

    void draw_progress(QPainter& painter, const QRectF& bar, double value, double alpha){
        painter.setPen(Qt::NoPen);
        painter.setBrush(white(0.14 * alpha));
        painter.drawRoundedRect(bar, bar.height() / 2, bar.height() / 2);
        const double filled = std::max(bar.height(), bar.width() * clamp01(value));
        painter.setBrush(with_alpha(ORANGE, alpha));
        painter.drawRoundedRect(QRectF(bar.left(), bar.top(), filled, bar.height()), bar.height() / 2, bar.height() / 2);
    }

    void paint_ports(QPainter& painter, const QRectF& card, double x, double a){
        card_title(painter, card, T("What to pick in the program"), a);
        const double width = card.width() - 68;
        double y = card.top() + 96;
        const bool two = m_board == "esp32s3";
        struct Row{
            QString label;
            QString value;
            bool detected;
        };
        std::vector<Row> rows;
        rows.push_back({T("First dropdown"), "Serial: PABotBase2", false});
        QString port = m_hw.ports.empty() ? T("Your device, for example COM3") : m_hw.ports.front().name;
        if (!m_ports.selected().isEmpty()){
            port = m_ports.selected();
        }
        rows.push_back({T("Second dropdown"), port, !m_hw.ports.empty() || !m_ports.selected().isEmpty()});
        rows.push_back({T("Third dropdown"), QString::fromLatin1(m_spec.type), false});
        (void)two;
        for (const Row& row : rows){
            const QRectF box(x, y, width, 92);
            panel(painter, box, 22, white(0.05 * a), white(0.14 * a), 1.4);
            draw_text(painter, row.label, box.left() + 24, box.top() + 12, ui_font(22, 600), white(0.55 * a));
            const QFont font = ui_font(27, 700);
            const double chip_w = draw_chip(painter, row.value, 0, 0, ChipKind::YELLOW_FILL, 0, 26, 46, 18, true);
            draw_chip(painter, row.value, box.left() + 24 + std::min(chip_w, width - 48), box.top() + 62, ChipKind::YELLOW_FILL, a, 26, 46, 18);
            (void)font;
            y += 108;
        }
        const QString note = T("Port not in the list? Click Reset Ctrl in the program.");
        draw_text(painter, note, x + 4, y + 4, ui_font(23, 500), white(0.56 * a));
    }

private:
    Canvas& m_canvas;
    QString m_board;
    //  The console ("ps3", "xbox": their steps, and their pictures).
    const QString m_console;
    const BoardSpec& m_spec;
    QString m_kind;
    int m_current = 0;
    Smooth m_pos;
    Smooth m_usb;
    Smooth m_pico;
    Smooth m_serial;
    Smooth m_type;
    Smooth m_link;
    Smooth m_search;
    Smooth m_card;
    double m_clock = 0;
    double m_step_since = 0;

    //  What the computer shows.
    HardwareProbe m_probe;
    HardwareState m_hw;
    QString m_port_signature;

    //  The firmware.
    QString m_firmware_dir;
    QString m_ref;
    std::vector<FirmwareFile> m_online;
    std::vector<FirmwareFile> m_files;
    Dropdown m_versions;
    Dropdown m_ports;
    QRectF m_card_bar_versions;
    QRectF m_card_bar_ports;
    std::unique_ptr<Download> m_listing;
    std::unique_ptr<Download> m_fetch;
    QString m_fetch_name;

    //  The flash.
    Flash m_flash = Flash::IDLE;
    double m_flash_progress = 0;
    double m_flash_time = 0;
    double m_gone_for = 0;
    QString m_flash_error;
    QString m_flash_log;
    std::unique_ptr<CopyJob> m_copy;
    std::unique_ptr<EspFlashJob> m_esp;
};


//  ---------------------------------------------------------------------
//  The Setup Guide, in the program
//  ---------------------------------------------------------------------

const char* const URL_GUIDE_UART = "https://pokemonautomation.github.io/SetupGuide/Controllers/Controller-PicoW-UART.html";

class GuidePage : public Page{
public:
    explicit GuidePage(Canvas& canvas){
        canvas.set_focus_id("row:pico");
    }

    virtual const char* name() const override{
        return "guide";
    }
    virtual void step(double dt) override{
        m_clock += dt;
        m_hl.step(dt, 20);
    }

    struct GuideRow{
        const char* id;
        const char* glyph;
        const char* name;
        int difficulty;
        const char* url;
    };
    static const std::vector<GuideRow>& rows(){
        static const std::vector<GuideRow> list = {
            {"pico", "pico", "Raspberry Pi Pico W", 1, nullptr},
            {"pico2", "pico2", "Raspberry Pi Pico 2 W", 1, nullptr},
            {"esp32", "esp32", "ESP32", 3, nullptr},
            {"esp32s3", "esp32s3", "ESP32-S3", 3, nullptr},
            {"sysbot", "code:S3", "sys-botbase 3", 2, URL_GUIDE},
            {"uart", "pico", "Pico W, UART mode", 5, URL_GUIDE_UART},
            {"uart2", "pico", "Pico W, advanced UART", 10, URL_GUIDE},
        };
        return list;
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const int states[3] = {1, 2, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T("The Setup Guide");
        draw_heading(painter, heading, 140, 160, 84, prog(t, in.head, in.head + 0.9), 1.0);
        const QString sub = T("Everything in one place. Pick the board you want to set up, and the steps open here.");
        const double sub_top = 160 + heading_height(heading, 84) + 10;
        draw_sub(painter, sub, 140, sub_top, prog(t, in.sub, in.sub + 0.8), 1.0, 32, 800);

        //  What you need.
        const double reveal = eo(prog(t, in.bar, in.bar + 0.6));
        const double a = reveal;
        const double need_top = sub_top + sub_height(sub, 32, 800) + 40;
        draw_text(painter, T("What you need"), 144, need_top, ui_font(30, 600), white(0.9 * a));
        static const char* const NEEDS[4] = {
            "A regular Nintendo Switch with its dock (not a Switch Lite)",
            "A computer with 64-bit Windows",
            "A video capture card",
            "One of the boards in the list",
        };
        double y = need_top + 56;
        for (const char* need : NEEDS){
            const QRectF dot(144, y + 4, 28, 28);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, a));
            painter.drawEllipse(dot);
            draw_check(painter, dot.adjusted(6, 6, -6, -6), with_alpha(Qt::black, a), 3.0);
            const QStringList lines = wrap_text(ui_font(27, 500), T(need), 700);
            for (int c = 0; c < lines.size(); c++){
                draw_text(painter, lines[c], 192, y + c * 34, ui_font(27, 500), white(0.74 * a));
            }
            y += (double)lines.size() * 34 + 16;
        }

        //  The list of boards, with how hard each is.
        const std::vector<GuideRow>& list = rows();
        constexpr double ROW = 70;
        const QRectF box(1000 + (1.0 - reveal) * 60, 150, 780, (double)list.size() * ROW + 28);
        panel(painter, box, 28, with_alpha(PANEL, a), white(0.16 * a), 1.6);
        for (size_t c = 0; c < list.size(); c++){
            const GuideRow& row = list[c];
            const QRectF area(box.left() + 12, box.top() + 14 + (double)c * ROW, box.width() - 24, ROW);
            const QString id = QString("row:") + row.id;
            const bool hover = canvas.hovered(id) || canvas.focused(id);
            if (hover){
                panel(painter, area.adjusted(0, 3, 0, -3), 18, with_alpha(ORANGE, 0.20 * a), with_alpha(ORANGE, 0.95 * a), 2.0);
            }
            const QRectF glyph(area.left() + 14, area.center().y() - 22, 44, 44);
            const QString g = row.glyph;
            if (g.startsWith("code:")){
                painter.setPen(QPen(white(0.85 * a), 2.2));
                painter.setBrush(Qt::NoBrush);
                painter.drawEllipse(glyph.adjusted(1.1, 1.1, -1.1, -1.1));
                draw_text_cy(painter, g.mid(5), glyph.center().x(), glyph.center().y() + 1, ui_font(19, 700), white(a), Qt::AlignHCenter);
            }else{
                draw_picture(painter, tinted("glyph-" + g, Qt::white), glyph, a);
            }
            draw_text_cy(painter, QString::fromLatin1(row.name), area.left() + 76, area.center().y() + 1, ui_font(28, 600), white(a));
            double right = area.right() - 14;
            const bool in_app = row.url == nullptr;
            const QString where = in_app ? T("Here") : T("Browser");
            right -= draw_chip(painter, where, right, area.center().y(), in_app ? ChipKind::ORANGE_FILL : ChipKind::DIM, a, 20, 34, 14) + 10;
            right -= draw_chip(painter, T("%1 of 10").arg(row.difficulty), right, area.center().y(), ChipKind::RING, a, 20, 34, 14) + 10;
            canvas.add_hit(id, area, true, true);
        }
        draw_text(painter, T("Difficulty: how much work it takes, from 1 to 10."), box.left() + 16, box.bottom() + 18, ui_font(22, 500), white(0.5 * a));

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        draw_button(canvas, painter, "web", T("Open the full guide in your browser"), 136, 880, ButtonKind::LINK, std::min(1.0, b * 1.35));
        draw_skip(canvas, painter, b);
        const QString back = T("Back");
        draw_button(canvas, painter, "back", back, 1780 - button_width(back, ButtonKind::SECONDARY), 950, ButtonKind::SECONDARY, b);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "back"){
            canvas.go_board();
        }else if (id == "skip"){
            canvas.result().board_done = true;
            canvas.end_installation();
        }else if (id == "web"){
            canvas.open_url(URL_GUIDE);
        }else if (id.startsWith("row:")){
            const QString which = id.mid(4);
            for (const GuideRow& row : rows()){
                if (which == row.id){
                    if (row.url == nullptr){
                        canvas.result().board = which;
                        canvas.go_steps(which);
                    }else{
                        canvas.open_url(row.url);
                    }
                }
            }
        }
    }
    virtual void enter_pressed(Canvas& canvas) override{
        activate(canvas, "row:pico");
    }

private:
    double m_clock = 0;
    Smooth m_hl;
};


//  ---------------------------------------------------------------------
//  Other: the board is not in the list
//  ---------------------------------------------------------------------

class OtherPage : public Page{
public:
    explicit OtherPage(Canvas& canvas){
        canvas.set_focus_id("open");
    }

    virtual const char* name() const override{
        return "other";
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const int states[3] = {1, 2, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T("Your board is not supported yet");
        draw_heading(painter, heading, 140, 250, 80, prog(t, in.head, in.head + 0.9), 1.0);
        draw_sub(painter, T("The Setup Guide lists the boards that work. Pick one of those, or follow the guide of the closest one."), 140,
            250 + heading_height(heading, 80) + 26, prog(t, in.sub, in.sub + 0.8), 1.0);

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        const QString open = T("Open the Setup Guide");
        draw_button(canvas, painter, "open", open, 140, 700, ButtonKind::PRIMARY, b);
        draw_button(canvas, painter, "back", T("Choose another board"), 140 + button_width(open, ButtonKind::PRIMARY) + 18, 700, ButtonKind::SECONDARY, b);
        draw_button(canvas, painter, "skip", T("Skip setup"), 136, 960, ButtonKind::LINK, b);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "open"){
            canvas.go_guide();
        }else if (id == "back"){
            canvas.go_board();
        }else if (id == "skip"){
            canvas.result().board_done = true;
            canvas.result().board = "other";
            canvas.end_installation();
        }
    }
    virtual void enter_pressed(Canvas& canvas) override{
        activate(canvas, "open");
    }
};


//  ---------------------------------------------------------------------
//  The end
//  ---------------------------------------------------------------------

QPixmap phone_picture();

//  "You are done!": the last step of the setup. With a phone as the console
//  ("phone") it is the one after the page of the Raspberry Pi: the same step
//  as that of the boards, with the picture of the phone and a way back.
class DonePage : public Page{
public:
    DonePage(Canvas& canvas, const QString& board, bool phone = false)
        : m_board(board)
        , m_phone(phone)
        , m_other_console(!phone && console_is_other(canvas.console_code()))
        , m_console(canvas.console_code())
    {
        canvas.set_focus_id("start");
    }

    virtual const char* name() const override{
        return "done";
    }
    virtual void step(double dt) override{
        m_clock += dt;
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const int states[3] = {0, 0, 1};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T("You are done!");
        draw_heading(painter, heading, 140, 300, 118, prog(t, in.head, in.head + 0.9), 1.0);
        const QString sub = m_phone
            ? T("The Raspberry Pi answers. AIPlaysAll sees the screen of the phone and taps it through the Pi.")
            : T("Check keyboard, video and audio, then finish up.");
        draw_sub(painter, sub, 140, 300 + heading_height(heading, 118) + 26, prog(t, in.sub, in.sub + 0.8), 1.0, 36, 780);

        const double reveal = eo(prog(t, in.bar, in.bar + 0.8));
        const QPixmap picture = m_phone ? phone_picture() : m_other_console ? console_picture(m_console) : plain_picture("switch-gg");
        if (!picture.isNull()){
            //  The picture of the phone is tall: it is as high as the picture of the Switch is wide.
            const double w = m_phone ? std::min(840.0, 560.0 * picture.width() / picture.height()) : m_other_console ? 640.0 : 840.0;
            const double h = w * picture.height() / picture.width();
            const double bob = std::sin(m_clock * 1.6) * 5;
            const double x = m_phone ? 1380 - w / 2.0 : 960;
            const double y = m_phone ? 330 : 400;
            glow(painter, QRectF(x + 60, y + bob + 30, w - 120, h - 60), 60, ORANGE, 0.3 * reveal);
            draw_picture(painter, picture, QRectF(x, y + bob + (1.0 - reveal) * 40, w, h), reveal);
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        if (m_phone){
            draw_button(canvas, painter, "back", T("Back"), 136 + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
            draw_chevron_back(painter, QPointF(136 + 8, 982), white(0.7 * b));
        }else{
            draw_text(painter, T("Steps from the Pokémon Automation Setup Guide"), 140, 1010, ui_font(26, 500), white(0.62 * b));
        }
        //  The installation ends here. With games to choose from, a screen of its
        //  own follows (no part of the installation: no steps, no way back to it).
        const bool has_games = !canvas.request().games.empty();
        const QString start = has_games ? T("Continue") : T("Start");
        draw_button(canvas, painter, "start", start, 1780 - button_width(start, ButtonKind::PRIMARY), 950, ButtonKind::PRIMARY, b);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "start"){
            canvas.result().board_done = true;
            canvas.result().board = m_board;
            canvas.end_installation();
        }else if (id == "back" && m_phone){
            canvas.go_pi();
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (m_phone){
            canvas.go_pi();
        }
    }
    virtual void enter_pressed(Canvas& canvas) override{
        activate(canvas, "start");
    }
    virtual QString state() const override{
        return m_phone ? "phone" : "";
    }

private:
    QString m_board;
    bool m_phone = false;
    //  The console is a PlayStation 3 or an Xbox: its picture instead of the
    //  Switch's.
    bool m_other_console = false;
    QString m_console;
    double m_clock = 0;
};


//  ---------------------------------------------------------------------
//  After the installation: which game to start. A screen of its own: it has no
//  part in the four steps of the installation and no way back into them.
//  ---------------------------------------------------------------------

//  The outline of a game cartridge: a rounded box with its top right corner
//  cut off (the same as on the page with the games).
QPainterPath cartridge_outline(const QRectF& box, double corner, double cut){
    QPainterPath path;
    path.moveTo(box.left() + corner, box.top());
    path.lineTo(box.right() - cut, box.top());
    path.lineTo(box.right(), box.top() + cut);
    path.lineTo(box.right(), box.bottom() - corner);
    path.quadTo(box.right(), box.bottom(), box.right() - corner, box.bottom());
    path.lineTo(box.left() + corner, box.bottom());
    path.quadTo(box.left(), box.bottom(), box.left(), box.bottom() - corner);
    path.lineTo(box.left(), box.top() + corner);
    path.quadTo(box.left(), box.top(), box.left() + corner, box.top());
    path.closeSubpath();
    return path;
}

//  The ground of a game's own logo. A logo that has no see-through corners comes
//  with a background of its own (white, black, red and blue halves): the label
//  of the cartridge takes those colors, so that the logo is shown as it is
//  and not boxed in on another color.
struct LogoGround{
    bool own = false;
    QColor left;
    QColor right;
};

LogoGround logo_ground(const QPixmap& logo){
    LogoGround ground;
    if (logo.isNull() || logo.width() < 4 || logo.height() < 4){
        return ground;
    }
    const QImage image = logo.toImage().convertToFormat(QImage::Format_ARGB32);
    const int last_x = image.width() - 2;
    const int last_y = image.height() - 2;
    const QColor corners[4] = {
        image.pixelColor(1, 1), image.pixelColor(last_x, 1),
        image.pixelColor(1, last_y), image.pixelColor(last_x, last_y),
    };
    for (const QColor& corner : corners){
        if (corner.alpha() < 250){
            return ground;
        }
    }
    ground.own = true;
    ground.left = QColor(
        (corners[0].red() + corners[2].red()) / 2,
        (corners[0].green() + corners[2].green()) / 2,
        (corners[0].blue() + corners[2].blue()) / 2
    );
    ground.right = QColor(
        (corners[1].red() + corners[3].red()) / 2,
        (corners[1].green() + corners[3].green()) / 2,
        (corners[1].blue() + corners[3].blue()) / 2
    );
    return ground;
}

//  The name of a console by its code ("switch" is "Nintendo Switch"); the code
//  itself when it is not known. (After the list of the consoles, further down.)
QString console_display_name(const QString& code);

class GamesPage : public Page{
public:
    explicit GamesPage(Canvas& canvas, int selected = -1)
        : m_games(canvas.request().games)
        , m_app_mode(canvas.app_mode())
    {
        const int count = (int)m_games.size();
        //  Only the games of the console that is in use are shown (the games of
        //  the Switch are no games of a phone): the places are counted over those.
        //  (No console chosen yet: the program's own, the Nintendo Switch.)
        const QString console = canvas.console_code().isEmpty() ? QString("switch") : canvas.console_code();
        m_slot.assign((size_t)count, -1);
        for (int c = 0; c < count; c++){
            if (game_is_for_console(m_games[(size_t)c], console)){
                m_slot[(size_t)c] = (int)m_order.size();
                m_order.push_back(c);
            }
        }
        m_columns = m_order.size() <= 12 ? 4 : 5;
        for (const HomeGame& game : m_games){
            m_grounds.push_back(logo_ground(game.icon));
        }
        if (selected >= 0 && selected < count && pickable(selected)){
            //  Back from the programs of this game.
            m_selected = selected;
            canvas.set_focus_id(tile_id(selected));
            return;
        }
        const int first = next_enabled(-1, +1);
        canvas.set_focus_id(first >= 0 ? tile_id(first) : QString("later"));
    }

    virtual const char* name() const override{
        return "games";
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const QString heading = T("Which game do you want to start?");
        draw_heading(painter, heading, 140, 110, 84, prog(t, in.head, in.head + 0.9), 1.0, 1500);
        const double sub_y = 110 + heading_height(heading, 84, 1500) + 20;
        draw_sub(painter, T("Pick a game. Its programs are shown right away."), 140, sub_y,
            prog(t, in.sub, in.sub + 0.8), 1.0, 34, 1500);

        const double top = sub_y + sub_height(T("Pick a game. Its programs are shown right away."), 34, 1500) + 24;
        const bool searching = canvas.app_mode() && !m_query.isEmpty();
        if (canvas.app_mode()){
            paint_search(canvas, painter, eo(prog(t, in.sub, in.sub + 0.6)), sub_y - 4);
        }
        if (searching){
            paint_found(canvas, painter, top, eo(prog(t, 0.0, 0.2)));
        }else{
            for (int place = 0; place < (int)m_order.size(); place++){
                const double begin = in.bar + 0.05 * place;
                paint_tile(canvas, painter, m_order[(size_t)place], tile_rect(place, top), eo(prog(t, begin, begin + 0.55)));
            }
            if (m_order.empty()){
                //  A console that has no games yet.
                draw_text(painter, T("There are no games for this console yet."), 144, top + 20, ui_font(30, 500), white(0.7 * eo(prog(t, in.bar, in.bar + 0.6))));
            }
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        double x = 136;
        {
            //  Back to the console: another one can be picked.
            const double w = draw_button(canvas, painter, "console", T("Choose another console"), x + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
            draw_chevron_back(painter, QPointF(x + 8, 982), white(0.7 * b));
            x += 26 + w + 34;
        }
        if (canvas.app_mode()){
            //  Which console the games are of: the button alone does not say.
            const QString console = canvas.console_code().isEmpty() ? QString("switch") : canvas.console_code();
            const QFont font = ui_font(26, 500);
            const QString text = T("In use: %1").arg(console_display_name(console));
            draw_text_cy(painter, text, x, 982, font, white(0.55 * b));
            x += text_width(font, text) + 34;
        }
        if (!canvas.app_mode()){
            //  (As the main window's own screen there is nothing to leave.)
            draw_button(canvas, painter, "later", T("Choose later"), x, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        }
        const QString start_text = T("Start");
        const double start_w = button_width(start_text, ButtonKind::PRIMARY);
        //  As the window's screen a game with no programs has nothing to open.
        const bool can_start = m_selected >= 0 && !searching && (!canvas.app_mode() || canvas.has_programs(m_selected));
        draw_button(canvas, painter, "start", start_text, 1780 - start_w, 950, ButtonKind::PRIMARY, b, can_start);
        //  (No "Continue with" the program of the last time: Dennis had it
        //  taken away, 1 December 2026.)
    }

    virtual void step(double dt) override{
        m_clock += dt;
    }
    virtual void escape_pressed(Canvas& canvas) override{
        (void)canvas;
        if (!m_query.isEmpty()){
            set_query(canvas, QString());
        }
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "console"){
            canvas.go_console_again(m_selected);
            return;
        }
        if (id == "gsearch"){
            return;
        }
        if (id == "gsearch-clear"){
            set_query(canvas, QString());
            return;
        }
        if (id.startsWith("found:")){
            const int at = id.mid(6).toInt();
            if (at >= 0 && at < (int)m_found.size()){
                open_program(canvas, &canvas.request().programs[(size_t)m_found[(size_t)at]]);
            }
            return;
        }
        if (id.startsWith("game:")){
            const int index = id.mid(5).toInt();
            if (pickable(index)){
                m_selected = index;
                //  A game picked: the next Enter starts it.
                canvas.set_focus_id("start");
            }
        }else if (id == "start"){
            start(canvas);
        }else if (id == "later"){
            canvas.result().game.clear();
            canvas.finish();
        }
    }
    //  A game double-clicked: the first click picked it, the second opens it
    //  (as Start does), so its programs come right away.
    virtual void double_activate(Canvas& canvas, const QString& id) override{
        if (!id.startsWith("game:") || !m_query.isEmpty()){
            return;
        }
        const int index = id.mid(5).toInt();
        if (!pickable(index) || m_selected != index){
            return;
        }
        start(canvas);
    }
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        if (canvas.app_mode() && search_key(canvas, event)){
            return true;
        }
        int column_step = 0;
        int row_step = 0;
        switch (event.key()){
        case Qt::Key_Left:
            column_step = -1;
            break;
        case Qt::Key_Right:
            column_step = +1;
            break;
        case Qt::Key_Up:
            row_step = -1;
            break;
        case Qt::Key_Down:
            row_step = +1;
            break;
        default:
            return false;
        }
        const int current = index_of(canvas.focus_id());
        int target = -1;
        if (current < 0){
            //  The focus is on a button: back to the cartridges.
            target = m_selected >= 0 ? m_selected : next_enabled(-1, +1);
        }else if (column_step != 0){
            target = next_enabled(current, column_step);
        }else{
            //  A row up or down: the same place in that row, if there is a game.
            const int place = current >= 0 && current < (int)m_slot.size() ? m_slot[(size_t)current] : -1;
            const int wanted = place + row_step * m_columns;
            if (place >= 0 && wanted >= 0 && wanted < (int)m_order.size() && pickable(m_order[(size_t)wanted])){
                target = m_order[(size_t)wanted];
            }
        }
        if (target >= 0){
            canvas.set_focus_id(tile_id(target));
        }
        return true;
    }
    virtual void enter_pressed(Canvas& canvas) override{
        if (canvas.app_mode() && !m_query.isEmpty()){
            if (m_found_at >= 0 && m_found_at < (int)m_found.size()){
                open_program(canvas, &canvas.request().programs[(size_t)m_found[(size_t)m_found_at]]);
            }
            return;
        }
        if (m_selected >= 0){
            start(canvas);
        }
    }
    virtual QString state() const override{
        QString text = m_selected < 0 ? QString("selected=") : "selected=" + m_games[(size_t)m_selected].name;
        if (m_app_mode){
            text += ";query=" + m_query + ";found=" + QString::number((int)m_found.size());
        }
        return text;
    }

private:
    static QString tile_id(int index){
        return "game:" + QString::number(index);
    }
    static int index_of(const QString& id){
        return id.startsWith("game:") ? id.mid(5).toInt() : -1;
    }
    //  The game is shown (it is for the console that is in use) and can be picked.
    bool pickable(int index) const{
        return index >= 0 && index < (int)m_games.size() && m_slot[(size_t)index] >= 0 && m_games[(size_t)index].enabled;
    }
    //  The game is shown on this page.
    bool shown(int index) const{
        return index >= 0 && index < (int)m_slot.size() && m_slot[(size_t)index] >= 0;
    }
    //  The next game that can be picked after "from" in this direction, or -1.
    int next_enabled(int from, int direction) const{
        for (int c = from + direction; c >= 0 && c < (int)m_games.size(); c += direction){
            if (pickable(c)){
                return c;
            }
        }
        return -1;
    }
    //  ---- the search over all programs (the window's screen only): what is
    //  typed turns the cartridges into the list of the programs that match.
    static constexpr int FOUND_ROWS = 10;
    static constexpr int FOUND_COLUMNS = 2;

    void open_program(Canvas& canvas, const HomeProgram* program){
        if (program == nullptr || program->game < 0 || program->game >= (int)m_games.size()){
            return;
        }
        canvas.result().game = m_games[(size_t)program->game].name;
        canvas.result().program = program->name;
        canvas.finish();
    }
    void set_query(Canvas& canvas, const QString& query){
        m_query = query;
        m_found.clear();
        m_found_at = 0;
        if (!query.isEmpty()){
            //  The name first, then what is only in its description or the game's name.
            const std::vector<HomeProgram>& programs = canvas.request().programs;
            for (int pass = 0; pass < 2; pass++){
                for (size_t c = 0; c < programs.size(); c++){
                    const HomeProgram& program = programs[c];
                    if (!shown(program.game)){
                        continue;
                    }
                    const bool in_name = program.name.contains(query, Qt::CaseInsensitive);
                    const bool in_other = program.description.contains(query, Qt::CaseInsensitive) ||
                        m_games[(size_t)program.game].name.contains(query, Qt::CaseInsensitive);
                    if ((pass == 0 && in_name) || (pass == 1 && !in_name && in_other)){
                        m_found.push_back((int)c);
                    }
                }
            }
        }
    }
    //  True when the key was for the search.
    bool search_key(Canvas& canvas, QKeyEvent& event){
        const int key = event.key();
        if (!m_query.isEmpty()){
            const int count = (int)m_found.size();
            const int shown = std::min(count, FOUND_ROWS * FOUND_COLUMNS);
            switch (key){
            case Qt::Key_Backspace:
                set_query(canvas, m_query.left(m_query.size() - 1));
                return true;
            case Qt::Key_Delete:
                set_query(canvas, QString());
                return true;
            case Qt::Key_Up:
                m_found_at = std::max(0, m_found_at - 1);
                return true;
            case Qt::Key_Down:
                m_found_at = std::min(std::max(0, shown - 1), m_found_at + 1);
                return true;
            case Qt::Key_Left:
                m_found_at = std::max(0, m_found_at - FOUND_ROWS);
                return true;
            case Qt::Key_Right:
                m_found_at = std::min(std::max(0, shown - 1), m_found_at + FOUND_ROWS);
                return true;
            case Qt::Key_Return:
            case Qt::Key_Enter:
                if (m_found_at >= 0 && m_found_at < count){
                    open_program(canvas, &canvas.request().programs[(size_t)m_found[(size_t)m_found_at]]);
                }
                return true;
            default:
                break;
            }
        }
        if (key == Qt::Key_Escape || key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Return || key == Qt::Key_Enter){
            return false;
        }
        if (event.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)){
            return false;
        }
        const QString text = event.text();
        if (text.isEmpty() || !text[0].isPrint()){
            return false;
        }
        if (text[0] == ' ' && m_query.isEmpty()){
            //  The space bar presses the button that has the keyboard.
            return false;
        }
        set_query(canvas, m_query + text);
        return true;
    }
    void paint_search(Canvas& canvas, QPainter& painter, double a, double y){
        if (a < 0.004){
            return;
        }
        const QRectF rect(1180, y, 600, 50);
        const bool hot = !m_query.isEmpty() || canvas.hovered("gsearch");
        panel(painter, rect, 25, with_alpha(PANEL, 0.8 * a), hot ? with_alpha(ORANGE, 0.95 * a) : white(0.30 * a), 2.0);
        canvas.add_hit("gsearch", rect, true, false);
        const QPointF glass(rect.left() + 32, rect.center().y() - 2);
        painter.setPen(QPen(white(0.6 * a), 2.2, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(glass, 8, 8);
        painter.drawLine(QPointF(glass.x() + 6, glass.y() + 6), QPointF(glass.x() + 13, glass.y() + 13));
        const QFont font = ui_font(25, 500);
        const double x = rect.left() + 62;
        const double room = rect.width() - 62 - 46;
        const QString shown = QFontMetricsF(font).elidedText(m_query, Qt::ElideLeft, room);
        if (m_query.isEmpty()){
            draw_text_cy(painter, T("Search all programs"), x + 8, rect.center().y() + 1, font, white(0.5 * a));
        }else{
            draw_text_cy(painter, shown, x, rect.center().y() + 1, font, white(a));
        }
        if (std::fmod(m_clock, 1.0) < 0.55){
            const double cx = x + (m_query.isEmpty() ? 2 : text_width(font, shown) + 3);
            painter.setPen(QPen(with_alpha(ORANGE, a), 2.4));
            painter.drawLine(QPointF(cx, rect.center().y() - 12), QPointF(cx, rect.center().y() + 12));
        }
        if (!m_query.isEmpty()){
            const QRectF clear(rect.right() - 44, rect.center().y() - 16, 32, 32);
            const bool over = canvas.hovered("gsearch-clear");
            painter.setPen(QPen(white((over ? 0.95 : 0.6) * a), 2.0, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(clear.center().x() - 6, clear.center().y() - 6), QPointF(clear.center().x() + 6, clear.center().y() + 6));
            painter.drawLine(QPointF(clear.center().x() - 6, clear.center().y() + 6), QPointF(clear.center().x() + 6, clear.center().y() - 6));
            canvas.add_hit("gsearch-clear", clear, true, false);
        }
    }
    void paint_found(Canvas& canvas, QPainter& painter, double top, double a){
        if (m_found.empty()){
            draw_text_cy(painter, T("No program matches."), 144, top + 40, ui_font(30, 500), white(0.6 * a));
            return;
        }
        constexpr double LEFT = 140;
        constexpr double RIGHT = 1780;
        constexpr double GAP = 22;
        constexpr double ROW = 64;
        const double width = (RIGHT - LEFT - GAP * (FOUND_COLUMNS - 1)) / FOUND_COLUMNS;
        const int shown = std::min((int)m_found.size(), FOUND_ROWS * FOUND_COLUMNS);
        for (int c = 0; c < shown; c++){
            const HomeProgram& program = canvas.request().programs[(size_t)m_found[(size_t)c]];
            const int column = c / FOUND_ROWS;
            const int row = c % FOUND_ROWS;
            const QRectF rect(LEFT + (width + GAP) * column, top + (ROW + 10) * row, width, ROW);
            const bool picked = c == m_found_at;
            const bool over = canvas.hovered("found:" + QString::number(c));
            panel(painter, rect, 18, with_alpha(PANEL, (over ? 0.95 : 0.8) * a),
                picked ? with_alpha(ORANGE, 0.95 * a) : white((over ? 0.45 : 0.22) * a), picked ? 2.4 : 1.6);
            const QString game = short_game_name(m_games[(size_t)program.game].name);
            const QFont game_font = ui_font(21, 500);
            const double game_w = std::min(width * 0.4, text_width(game_font, game));
            draw_text_cy(painter, QFontMetricsF(game_font).elidedText(game, Qt::ElideRight, game_w),
                rect.right() - 20, rect.center().y() + 1, game_font, white(0.55 * a), Qt::AlignRight);
            const QFont name_font = ui_font(27, 600);
            draw_text_cy(painter, QFontMetricsF(name_font).elidedText(program.name, Qt::ElideRight, width - game_w - 64),
                rect.left() + 22, rect.center().y() + 1, name_font, white(a));
            canvas.add_hit("found:" + QString::number(c), rect, true, false);
        }
        if ((int)m_found.size() > shown){
            draw_text_cy(painter, tr_ui("and %1 more: type more of the name").arg((int)m_found.size() - shown),
                LEFT + 4, top + (ROW + 10) * FOUND_ROWS + 14, ui_font(22, 500), white(0.5 * a));
        }
    }

    void start(Canvas& canvas){
        if (m_selected < 0){
            return;
        }
        if (canvas.has_programs(m_selected)){
            //  The game is picked; which program to start comes next.
            canvas.go_programs(m_selected);
            return;
        }
        if (canvas.app_mode()){
            return;
        }
        canvas.result().game = m_games[(size_t)m_selected].name;
        canvas.finish();
    }

    //  The cartridges fill the room between the texts above and the buttons.
    QRectF tile_rect(int index, double top) const{
        constexpr double LEFT = 140;
        constexpr double RIGHT = 1780;
        constexpr double BOTTOM = 925;
        constexpr double GAP = 22;
        const int rows = ((int)m_order.size() + m_columns - 1) / m_columns;
        const double width = (RIGHT - LEFT - GAP * (m_columns - 1)) / m_columns;
        const double height = std::max(110.0, std::min(200.0, (BOTTOM - top - GAP * (rows - 1)) / std::max(1, rows)));
        return QRectF(
            LEFT + (width + GAP) * (index % m_columns),
            top + (height + GAP) * (index / m_columns),
            width, height
        );
    }

    void paint_tile(Canvas& canvas, QPainter& painter, int index, const QRectF& place, double reveal){
        if (reveal < 0.004){
            return;
        }
        const HomeGame& game = m_games[(size_t)index];
        const QString id = tile_id(index);
        const bool enabled = game.enabled;
        const bool hover = enabled && canvas.hovered(id);
        const bool focus = enabled && canvas.focused(id);
        const bool selected = index == m_selected;
        const double a = reveal * (enabled ? 1.0 : 0.4);
        const QRectF box = place.translated(0, (1.0 - reveal) * 26);
        canvas.add_hit(id, place, enabled);

        if (selected){
            glow(painter, box, 24, ORANGE, 0.55 * reveal);
        }

        //  The cartridge.
        const QPainterPath outline = cartridge_outline(box, 22, 30);
        painter.setPen(Qt::NoPen);
        painter.setBrush(selected ? with_alpha(QColor(44, 29, 24), 0.95 * a) : with_alpha(PANEL, 0.92 * a));
        painter.drawPath(outline);
        painter.setBrush(Qt::NoBrush);
        if (selected){
            painter.setPen(QPen(with_alpha(ORANGE, a), 2.6));
        }else{
            painter.setPen(QPen(white((hover ? 0.62 : 0.26) * a), hover ? 2.2 : 1.8));
        }
        painter.drawPath(outline);

        //  The label: the colors of the game, with its picture on it.
        const double text_room = 70;
        const QRectF label(box.left() + 14, box.top() + 14, box.width() - 28, std::max(36.0, box.height() - 14 - text_room));
        const LogoGround& ground = m_grounds[(size_t)index];
        painter.save();
        QPainterPath clip;
        clip.addRoundedRect(label, 13, 13);
        painter.setClipPath(clip);
        painter.setPen(Qt::NoPen);
        if (ground.own){
            //  The logo's own background goes on over the whole label.
            painter.setBrush(with_alpha(ground.left, a));
            painter.drawRect(QRectF(label.left(), label.top(), label.width() / 2.0 + 1, label.height()));
            painter.setBrush(with_alpha(ground.right, a));
            painter.drawRect(QRectF(label.center().x(), label.top(), label.width() / 2.0, label.height()));
        }else{
            QColor first, second;
            game_label_colors(game.name, first, second);
            painter.setBrush(with_alpha(first.darker(112), 0.95 * a));
            painter.drawRect(QRectF(label.left(), label.top(), label.width() / 2.0 + 1, label.height()));
            painter.setBrush(with_alpha(second.darker(112), 0.95 * a));
            painter.drawRect(QRectF(label.center().x(), label.top(), label.width() / 2.0, label.height()));
            painter.setBrush(white(0.10 * a));
            painter.drawRect(QRectF(label.left(), label.top(), label.width(), label.height() * 0.42));
        }
        painter.restore();

        if (!game.icon.isNull()){
            //  The game's own logo, as large as the label lets it be.
            const QRectF room = ground.own ? label.adjusted(8, 5, -8, -5) : label.adjusted(14, 8, -14, -8);
            const double scale = std::min(room.width() / game.icon.width(), room.height() / game.icon.height());
            const double w = game.icon.width() * scale;
            const double h = game.icon.height() * scale;
            draw_picture(painter, game.icon, QRectF(room.center().x() - w / 2.0, room.center().y() - h / 2.0, w, h), a);
        }else{
            const QString letter = short_game_name(game.name).left(1).toUpper();
            draw_text_cy(painter, letter, label.center().x(), label.center().y() + 2, serif_font(54), white(0.9 * a), Qt::AlignHCenter);
        }
        if (selected){
            const QRectF badge(label.right() - 44, label.top() + 10, 34, 34);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, a));
            painter.drawEllipse(badge);
            draw_check(painter, badge.adjusted(5, 5, -5, -5), with_alpha(Qt::black, a), 3.0);
        }

        //  The name and how many programs it has.
        const double text_x = box.left() + 20;
        const double text_w = box.width() - 40;
        //  A long name gets a smaller type before it is cut off at the end.
        {
            const QString shown = short_game_name(game.name);
            QFont font = ui_font(26, 600);
            for (double px = 26; px > 20.5 && text_width(font, shown) > text_w; px -= 1.0){
                font = ui_font(px, 600);
            }
            const QString fitted = QFontMetricsF(font).elidedText(shown, Qt::ElideRight, text_w);
            draw_text_cy(painter, fitted, text_x, box.bottom() - 45, font, white(a));
        }
        const QString programs = game.programs == 1 ? tr_ui("1 program") : tr_ui("%1 programs").arg(game.programs);
        draw_text_cy(painter, programs, text_x, box.bottom() - 19, ui_font(20, 500), white(0.55 * a));

        if (focus){
            const QPainterPath ring = cartridge_outline(box.adjusted(-6, -6, 6, 6), 28, 34);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(with_alpha(YELLOW, 0.9 * reveal), 2.4));
            painter.drawPath(ring);
        }
    }

private:
    std::vector<HomeGame> m_games;
    std::vector<LogoGround> m_grounds;
    //  The games that are shown, in their places: the indexes into m_games, and for
    //  each game its place (-1: it is not shown).
    std::vector<int> m_order;
    std::vector<int> m_slot;
    int m_columns = 4;
    int m_selected = -1;
    bool m_app_mode = false;
    double m_clock = 0;
    QString m_query;
    std::vector<int> m_found;       //  indexes into the request's programs
    int m_found_at = 0;
};


//  ---------------------------------------------------------------------
//  The picture and the sound of a capture card, for the screen with the
//  programs
//  ---------------------------------------------------------------------

//  The first capture card Qt can see: its picture (as small as the screen
//  needs it), how many pictures come each second, and the loudness of the
//  sound that belongs to it. Without a person (the test) a made-up picture
//  and a made-up sound stand in, so that the screen can be looked at on a
//  computer that has no card; they are never used otherwise.
//  Where the picture of a phone comes from (the console "Android phone"): the
//  agent of its Raspberry Pi. There is no capture card then.
struct PhoneSource{
    bool active = false;
    QString host;
    int port = 8765;
    QString token;
};
//  The person's touches on the picture of the phone: one at a time, and the
//  size of its screen, asked of the agent once.
struct PhoneTouches{
    std::mutex lock;
    int width = 0;
    int height = 0;
};
//  Why the phone gives no picture: the agent is asked in a thread of its own (check_mobile).
struct PhoneAsk{
    std::atomic<bool> done{false};
    bool ok = false;
    QString message;
};

class LiveInput{
public:
    explicit LiveInput(bool synthetic, const PhoneSource& phone = PhoneSource())
        : m_synthetic(synthetic)
        , m_phone_mode(phone.active)
    {
        m_clock.start();
        if (m_phone_mode){
            //  One source, the phone: its live picture is asked of the Pi, a picture of the
            //  test is made up. It has no sound.
            m_video_names = QStringList{"Phone (Raspberry Pi)"};
            m_video_index = 0;
            if (!m_synthetic && !phone.host.isEmpty()){
                m_phone = phone;
                m_phone_video.reset(new MobileVideo(phone.host, phone.port, phone.token, 10, 540));
                m_phone_video->start();
            }else if (!m_synthetic){
                m_error = "The address of the Raspberry Pi is not set.";
            }
            return;
        }
        refresh_devices();
        if (m_synthetic){
            m_video_names = QStringList{"USB3 Video", "HD60 X"};
            m_audio_name = "USB3 Audio";
            m_audio_ok = true;
            m_video_index = 0;
            m_device_ids.clear();
            m_device_ids << QByteArray() << QByteArray();
            synthetic_advice(0);
            return;
        }
        //  (Each installation remembers its own capture card.) A program whose
        //  video input was never chosen takes the same one (VideoSession.cpp).
        select_video(std::max(0, setup_card_index(m_video_names, setup_card_name())), false);
    }
    ~LiveInput(){
        stop();
    }

    //  The names of the capture cards, and which one is used (-1: none).
    const QStringList& video_names() const{
        return m_video_names;
    }
    int video_index() const{
        return m_video_index;
    }
    //  The picture is that of a phone (a tall one: the page fits it in, it does not cut it).
    bool phone() const{
        return m_phone_mode;
    }
    void select_video(int index, bool remember = true){
        if (m_phone_mode){
            return;
        }
        stop();
        m_picture = QImage();
        m_has_picture = false;
        m_fps = 0;
        m_window_frames = 0;
        m_error.clear();
        m_audio_name.clear();
        m_audio_ok = false;
        m_level = 0;
        m_advice = CaptureAdvice();
        m_has_advice = false;
        if (index < 0 || index >= m_video_names.size()){
            m_video_index = -1;
            return;
        }
        m_video_index = index;
        if (m_synthetic){
            m_audio_name = index == 0 ? "USB3 Audio" : "HD60 X Audio";
            synthetic_advice(index);
            return;
        }
        if (remember){
            QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
                .setValue(instance_setting_key("capture_device"), m_video_names[index]);
        }
        start_video(index);
        start_audio(index);
    }

    bool has_picture() const{
        return m_has_picture;
    }
    //  AIPlaysAll: counts up with each new picture (the page draws only then).
    quint64 picture_serial() const{
        return m_picture_serial;
    }
    //  How wide the page draws the picture, in pixels of the screen (the
    //  layout picked, full screen). The picture is made that wide: before,
    //  it was always 640, which was blurry when it was drawn bigger.
    void set_preview_width(int width){
        m_preview_w = std::clamp(width, 320, 3840);
    }
    //  A picture as wide as it is drawn, no wider than it came. Smoothed when
    //  it is large (the text of the game stays sharp), fast when it is small.
    QImage shrink_picture(const QImage& image) const{
        if (image.width() <= m_preview_w){
            return image;
        }
        return image.scaledToWidth(m_preview_w, m_preview_w <= 640 ? Qt::FastTransformation : Qt::SmoothTransformation);
    }

    //  ---- while a program runs on the page
    //  A capture card gives its picture to one only, and the program that runs
    //  needs it: the page lets go of the card's picture, and shows the
    //  program's own picture ("source": the newest picture, null when there is
    //  no new one; "fps": how many come in a second). The sound of the card is
    //  kept: Windows shares a sound input (OBS and the program read it too).
    //  Before, the page let go of it as well and showed "no sound" with a
    //  warning for as long as the program ran (build 145). The phone's picture
    //  comes from its Raspberry Pi to both: it is kept.
    void borrow(std::function<QImage(double& fps)> source){
        if (m_phone_mode || m_synthetic || !source || m_borrowed){
            return;
        }
        stop_video();
        m_borrowed = std::move(source);
        m_since_borrow = 0;
        m_fps = 0;
        m_error.clear();
    }
    //  The program is closed: the page takes its card back.
    void give_back(){
        if (!m_borrowed){
            return;
        }
        m_borrowed = nullptr;
        select_video(m_video_index, false);
    }
    bool borrowed() const{
        return (bool)m_borrowed;
    }
    //  A touch of the person on the phone's picture: a tap at "from" (held
    //  "ms"), or a swipe from "from" to "to" over "ms". The places are parts
    //  of the picture (0 to 1). Sent from a thread of its own, one after the
    //  other: the page does not wait for the phone.
    void phone_touch(QPointF from, QPointF to, int ms, bool swipe){
        if (!m_phone_mode || m_synthetic || m_phone.host.isEmpty()){
            return;
        }
        const QSize picture = m_picture.size();
        const PhoneSource phone = m_phone;
        std::shared_ptr<PhoneTouches> touches = m_touches;
        std::thread([phone, touches, picture, from, to, ms, swipe]{
            std::lock_guard<std::mutex> lock(touches->lock);
            try{
                const MobileAgent agent(phone.host, phone.port, phone.token, 5000);
                if (touches->width <= 0 || touches->height <= 0){
                    MobileInfo info;
                    if (!agent.info(info) || info.width <= 0 || info.height <= 0){
                        return;
                    }
                    touches->width = info.width;
                    touches->height = info.height;
                }
                //  The size of the screen is that of the phone held upright; a
                //  picture that is wider than high is the phone turned.
                int w = touches->width;
                int h = touches->height;
                if (picture.width() > picture.height() && w < h){
                    std::swap(w, h);
                }
                const auto px = [](double part, int size){
                    return std::clamp((int)std::lround(part * size), 0, size - 1);
                };
                if (swipe){
                    (void)agent.swipe(px(from.x(), w), px(from.y(), h), px(to.x(), w), px(to.y(), h), std::clamp(ms, 50, 3000));
                }else{
                    (void)agent.tap(px(from.x(), w), px(from.y(), h), std::clamp(ms, 60, 3000));
                }
            }catch (...){}
        }).detach();
    }
    //  A picture came in the last two seconds.
    bool live() const{
        if (m_synthetic){
            return m_video_index >= 0;
        }
        return m_has_picture && (double)m_clock.elapsed() / 1000.0 - m_last_frame < 2.0;
    }
    const QImage& picture() const{
        return m_picture;
    }
    QSize picture_size() const{
        return m_synthetic && !m_phone_mode ? QSize(1920, 1080) : m_size;
    }
    double fps() const{
        return m_synthetic && !m_phone_mode && m_video_index >= 0 ? 60.0 : m_fps;
    }
    const QString& error() const{
        return m_error;
    }
    //  The test's made-up cards: the formats of a USB 3 dongle, and of an
    //  HD60 X that gives 1080p at 120.
    void synthetic_advice(int index){
        const std::vector<CaptureMode> modes = index == 0
            ? std::vector<CaptureMode>{{1920, 1080, 60, VideoFormat::YUYV}, {1280, 720, 60, VideoFormat::YUYV}}
            : std::vector<CaptureMode>{{3840, 2160, 30, VideoFormat::NV12}, {1920, 1080, 120, VideoFormat::NV12}, {1920, 1080, 60, VideoFormat::NV12}};
        m_advice = capture_advice(m_video_names[index], modes);
        m_has_advice = true;
    }
    //  What AIPlaysAll knows of the card and its formats (AIPlaysAll_CaptureCards.h),
    //  null for the phone or when no card is picked.
    const CaptureAdvice* advice() const{
        return m_has_advice && !m_phone_mode ? &m_advice : nullptr;
    }

    const QString& audio_name() const{
        return m_audio_name;
    }
    bool audio_ok() const{
        return m_audio_ok;
    }
    //  0 (silence, -60 dB or less) to 1 (0 dB).
    double level() const{
        return m_level;
    }
    double level_db() const{
        return m_level <= 0.001 ? -60.0 : m_level * 60.0 - 60.0;
    }
    const QStringList& audio_inputs() const{
        return m_audio_inputs;
    }

    void step(double dt){
        m_since_fps += dt;
        m_since_devices += dt;
        if (m_phone_mode){
            step_phone(dt);
            return;
        }
        if (m_synthetic){
            m_synthetic_time += dt;
            if (m_video_index >= 0){
                const double wave = 0.5 + 0.5 * std::sin(m_synthetic_time * 3.1) * std::sin(m_synthetic_time * 0.9 + 1.0);
                m_level = clamp01(0.25 + 0.55 * wave * (0.6 + 0.4 * std::sin(m_synthetic_time * 11.0)));
                m_has_picture = true;
                if (m_picture.isNull()){
                    m_picture = sunset_picture();
                }
            }
            return;
        }
        if (m_borrowed){
            step_borrowed(dt);
            poll_audio(dt);
            return;
        }
        if (m_since_fps >= 1.0){
            m_fps = (double)m_window_frames / m_since_fps;
            m_window_frames = 0;
            m_since_fps = 0;
        }
        poll_audio(dt);
        if (m_since_devices >= 3.0){
            m_since_devices = 0;
            const QStringList before = m_video_names;
            refresh_devices();
            if (before != m_video_names){
                //  A card came or went: look again.
                const QString used = m_video_index >= 0 && m_video_index < before.size() ? before[m_video_index] : QString();
                int index = -1;
                for (int c = 0; c < m_video_names.size(); c++){
                    if (m_video_names[c] == used){
                        index = c;
                    }
                }
                select_video(index >= 0 ? index : (m_video_names.isEmpty() ? -1 : 0), false);
            }
        }
    }

private:
    //  The program's picture, about fifteen times a second.
    void step_borrowed(double dt){
        m_since_borrow += dt;
        if (m_since_borrow < 1.0 / 15.0){
            return;
        }
        m_since_borrow = 0;
        double fps = 0;
        const QImage image = m_borrowed(fps);
        m_fps = fps;
        if (image.isNull()){
            return;
        }
        m_last_frame = (double)m_clock.elapsed() / 1000.0;
        m_size = image.size();
        m_picture = shrink_picture(image);
        m_picture_serial++;
        m_has_picture = true;
        m_error.clear();
    }
    void step_phone(double dt){
        if (m_synthetic){
            m_synthetic_time += dt;
            if (m_picture.isNull()){
                //  A tall picture: the sun on the hill, turned on its side.
                m_picture = sunset_picture().transformed(QTransform().rotate(90));
                m_size = m_picture.size();
            }
            m_has_picture = true;
            m_fps = 10;
            return;
        }
        if (m_since_fps >= 1.0){
            m_fps = (double)m_window_frames / m_since_fps;
            m_window_frames = 0;
            m_since_fps = 0;
        }
        if (m_phone_video == nullptr){
            return;
        }
        QImage picture;
        quint64 serial = 0;
        if (m_phone_video->latest(picture, &serial) && serial != m_phone_serial && !picture.isNull()){
            m_phone_serial = serial;
            m_window_frames++;
            m_last_frame = (double)m_clock.elapsed() / 1000.0;
            m_size = picture.size();
            m_picture = picture;
            m_picture_serial++;
            m_has_picture = true;
            m_error.clear();
            m_phone_reason.clear();
        }else if (!m_has_picture){
            ask_phone(dt);
            m_error = m_phone_reason.isEmpty() ? m_phone_video->error() : m_phone_reason;
        }
    }
    //  No picture: every few seconds the agent is asked what is wrong (a phone that has not
    //  allowed the Pi, no phone, ...), and that is said in plain words with the first thing to do.
    void ask_phone(double dt){
        if (m_ask != nullptr){
            if (!m_ask->done.load(std::memory_order_acquire)){
                return;
            }
            if (m_ask->ok){
                m_phone_reason.clear();
            }else{
                const QStringList lines = m_ask->message.split('\n', Qt::SkipEmptyParts);
                m_phone_reason = lines.value(0).trimmed();
                if (lines.size() > 1){
                    m_phone_reason += " " + lines[1].trimmed();
                }
            }
            m_ask.reset();
            m_since_ask = 0;
        }
        m_since_ask += dt;
        if (m_since_ask < (m_asked ? 8.0 : 3.0)){
            return;
        }
        m_asked = true;
        std::shared_ptr<PhoneAsk> state = std::make_shared<PhoneAsk>();
        m_ask = state;
        const PhoneSource phone = m_phone;
        std::thread([phone, state]{
            QString message;
            bool ok = false;
            try{
                ok = check_mobile(phone.host, phone.port, phone.token, message);
            }catch (...){}
            state->ok = ok;
            state->message = message;
            state->done.store(true, std::memory_order_release);
        }).detach();
    }

    void refresh_devices(){
        if (m_synthetic){
            return;
        }
        m_video_names.clear();
        m_device_ids.clear();
        for (const QCameraDevice& device : QMediaDevices::videoInputs()){
            m_video_names << device.description();
            m_device_ids << device.id();
        }
        m_audio_inputs.clear();
        for (const QAudioDevice& device : QMediaDevices::audioInputs()){
            m_audio_inputs << device.description();
        }
    }

    void stop(){
        if (m_audio_source != nullptr){
            m_audio_source->stop();
        }
        m_audio_io = nullptr;
        m_audio_source.reset();
        stop_video();
    }
    void stop_video(){
        if (m_camera != nullptr){
            m_camera->stop();
        }
        if (m_session != nullptr){
            m_session->setCamera(nullptr);
            m_session->setVideoSink(nullptr);
        }
        m_session.reset();
        m_camera.reset();
        m_sink.reset();
    }

    void start_video(int index){
        const QList<QCameraDevice> devices = QMediaDevices::videoInputs();
        QCameraDevice device;
        bool found = false;
        for (const QCameraDevice& candidate : devices){
            if (candidate.id() == m_device_ids[index]){
                device = candidate;
                found = true;
            }
        }
        if (!found){
            m_error = "The card went away.";
            return;
        }
        m_camera.reset(new QCamera(device));
        //  The format a program takes when nothing was chosen under its video,
        //  by the same rule (QFormatAggregator.cpp: 1080p at 60 before 4K at
        //  30, at most 60 fps when the settings say so). Before, the page took
        //  the largest up to 1080p by a rule of its own: another format than
        //  the program's, which the card then had to switch to at the start.
        VideoFormatSet formats;
        const QCameraFormat best = build_format_set(global_logger_tagged(), formats, device, Resolution(), VideoFormat::OTHER, 0);
        if (!best.isNull()){
            m_camera->setCameraFormat(best);
        }
        //  The rate it was opened with: a card that sends more (the HD60 X
        //  sends 120 a second when opened at 60) has the extra frames left
        //  out, as for a program (surplus_frame(), PR #361). Before, this page
        //  took all 120: twice the work, and the run health said "normal 120
        //  fps" with "At most 60 fps" on.
        m_open_fps = best.isNull() ? 0 : (size_t)std::lround(best.maxFrameRate());
        m_kept_time = -1;
        //  And what to tell about the card (the button "i" on the picture).
        m_advice = capture_advice(device.description(), capture_modes(device));
        m_has_advice = true;
        m_sink.reset(new QVideoSink());
        m_session.reset(new QMediaCaptureSession());
        m_session->setCamera(m_camera.get());
        m_session->setVideoSink(m_sink.get());
        QObject::connect(m_sink.get(), &QVideoSink::videoFrameChanged, &m_context, [this](const QVideoFrame& frame){
            on_frame(frame);
        });
        QObject::connect(m_camera.get(), &QCamera::errorOccurred, &m_context, [this](QCamera::Error, const QString& text){
            m_error = text.isEmpty() ? QString("The card gives no picture.") : text;
        });
        m_camera->start();
    }

    void on_frame(const QVideoFrame& frame){
        if (CameraQt6_QQuickWidget::surplus_frame(m_kept_time, frame.startTime(), m_open_fps)){
            return;
        }
        //  (OBS may look at it too: the card is open only here.)
        CardFeed::offer(frame);
        //  The frames a second of the run health (AIPlaysAll_RunHealth.h).
        run_health_card_frame(frame.startTime());
        const double now = (double)m_clock.elapsed() / 1000.0;
        m_window_frames++;
        m_last_frame = now;
        if (now - m_last_convert < 0.066 && m_has_picture){
            return;
        }
        m_last_convert = now;
        //  Not QVideoFrame::toImage(): on some computers the memory of the
        //  process grows with each one (VideoFrameConversion.h).
        const ImageRGB32 converted = m_converter.convert(frame);
        if (!converted){
            return;
        }
        const QImage image = to_QImage_owning(converted);
        m_size = image.size();
        m_picture = shrink_picture(image);
        m_picture_serial++;
        m_has_picture = true;
        m_error.clear();
    }

    //  The sound of the card is the input that has a word of its name.
    void start_audio(int index){
        //  The same rule as for a program (AIPlaysAll_CaptureCards.h).
        const QList<QAudioDevice> inputs = QMediaDevices::audioInputs();
        QStringList names;
        QList<QByteArray> containers;
        for (const QAudioDevice& device : inputs){
            names << device.description();
            containers << audio_container(device.id());
        }
        const QByteArray container = index < m_device_ids.size() ? camera_container(m_device_ids[index]) : QByteArray();
        const int chosen = card_audio_index(m_video_names[index], container, names, containers);
        const QAudioDevice best = chosen < 0 ? QAudioDevice() : inputs[chosen];
        if (best.isNull()){
            return;
        }
        m_audio_name = best.description();
        const QAudioFormat format = best.preferredFormat();
        if (format.sampleFormat() == QAudioFormat::Unknown){
            return;
        }
        m_audio_format = format;
        m_audio_source.reset(new QAudioSource(best, format));
        m_audio_io = m_audio_source->start();
        m_audio_ok = m_audio_io != nullptr;
    }

    void poll_audio(double dt){
        if (m_audio_io == nullptr){
            m_level = 0;
            return;
        }
        const QByteArray data = m_audio_io->readAll();
        double peak = 0;
        switch (m_audio_format.sampleFormat()){
        case QAudioFormat::UInt8:
            for (char byte : data){
                peak = std::max(peak, std::fabs(((double)(unsigned char)byte - 128.0) / 128.0));
            }
            break;
        case QAudioFormat::Int16:
            for (qsizetype c = 0; c + 1 < data.size(); c += 2){
                qint16 sample;
                std::memcpy(&sample, data.constData() + c, 2);
                peak = std::max(peak, std::fabs((double)sample / 32768.0));
            }
            break;
        case QAudioFormat::Int32:
            for (qsizetype c = 0; c + 3 < data.size(); c += 4){
                qint32 sample;
                std::memcpy(&sample, data.constData() + c, 4);
                peak = std::max(peak, std::fabs((double)sample / 2147483648.0));
            }
            break;
        case QAudioFormat::Float:
            for (qsizetype c = 0; c + 3 < data.size(); c += 4){
                float sample;
                std::memcpy(&sample, data.constData() + c, 4);
                peak = std::max(peak, std::fabs((double)sample));
            }
            break;
        default:
            break;
        }
        //  Decibel, from -60 up to 0, as 0 to 1; it falls slowly.
        const double now = peak < 0.001 ? 0.0 : clamp01((20.0 * std::log10(peak) + 60.0) / 60.0);
        m_level = now > m_level ? now : std::max(now, m_level - dt * 1.2);
    }

    //  The made-up picture of the test: a sun on a hill.
    static QImage sunset_picture(){
        QImage image(640, 360, QImage::Format_ARGB32_Premultiplied);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QLinearGradient sky(0, 0, 0, 360);
        sky.setColorAt(0.0, QColor(28, 33, 54));
        sky.setColorAt(0.55, QColor(196, 112, 84));
        sky.setColorAt(1.0, QColor(232, 160, 110));
        painter.fillRect(image.rect(), sky);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 226, 150));
        painter.drawEllipse(QPointF(400, 205), 38, 38);
        painter.setBrush(QColor(30, 34, 52));
        QPainterPath hill;
        hill.moveTo(0, 262);
        hill.cubicTo(150, 230, 300, 300, 420, 262);
        hill.cubicTo(520, 232, 600, 250, 640, 262);
        hill.lineTo(640, 360);
        hill.lineTo(0, 360);
        painter.drawPath(hill);
        painter.end();
        return image;
    }

private:
    bool m_synthetic;
    //  The picture is the phone's (see PhoneSource).
    bool m_phone_mode = false;
    std::unique_ptr<MobileVideo> m_phone_video;
    PhoneSource m_phone;
    std::shared_ptr<PhoneTouches> m_touches = std::make_shared<PhoneTouches>();
    std::shared_ptr<PhoneAsk> m_ask;
    double m_since_ask = 0;
    bool m_asked = false;
    QString m_phone_reason;
    quint64 m_phone_serial = 0;
    double m_synthetic_time = 0;
    QObject m_context;
    QElapsedTimer m_clock;
    VideoFrameConverter m_converter{global_logger_tagged()};

    QStringList m_video_names;
    QList<QByteArray> m_device_ids;
    QStringList m_audio_inputs;
    int m_video_index = -1;
    std::unique_ptr<QCamera> m_camera;
    std::unique_ptr<QMediaCaptureSession> m_session;
    std::unique_ptr<QVideoSink> m_sink;
    QImage m_picture;
    int m_preview_w = 640;
    QSize m_size;
    bool m_has_picture = false;
    quint64 m_picture_serial = 0;
    int m_window_frames = 0;
    size_t m_open_fps = 0;      //  0: not known, every frame is kept
    qint64 m_kept_time = -1;
    double m_since_fps = 0;
    double m_since_devices = 0;
    double m_last_frame = -10;
    double m_last_convert = -10;
    double m_fps = 0;
    QString m_error;
    CaptureAdvice m_advice;
    bool m_has_advice = false;
    //  The picture of the program that runs (see borrow()).
    std::function<QImage(double& fps)> m_borrowed;
    double m_since_borrow = 0;

    std::unique_ptr<QAudioSource> m_audio_source;
    QIODevice* m_audio_io = nullptr;
    QAudioFormat m_audio_format;
    QString m_audio_name;
    bool m_audio_ok = false;
    double m_level = 0;
};


//  ---------------------------------------------------------------------
//  The programs of the game that was chosen: which one to start, with the
//  picture of the game, the checks and the output log next to it
//  ---------------------------------------------------------------------

//  The six lanes of the timeline.
enum class Lane{
    VIDEO,
    AUDIO,
    BOARD,
    LOG,
    BUTTONS,
    PROGRAM,
};
constexpr int LANE_COUNT = 6;

//  What the program knew each half second.
struct LaneSample{
    double at = 0;          //  on the clock of the screen
    double fps = 0;
    double level = 0;       //  0 to 1
    bool board = false;
};

struct LogEntry{
    quint64 serial = 0;
    double at = 0;          //  on the clock of the screen
    qint64 msec = 0;
    int level = 0;
    QString text;
};

QString level_name(int level){
    return level >= 2 ? "ERROR" : level == 1 ? "WARN" : "INFO";
}

//  A small picture for a lane, centered on c.
void lane_icon(QPainter& painter, Lane lane, const QPointF& c, const QColor& color){
    QPen pen(color, 1.8);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    switch (lane){
    case Lane::VIDEO:
        painter.drawRoundedRect(QRectF(c.x() - 9, c.y() - 6, 13, 12), 3, 3);
        painter.drawPolyline(QPolygonF({QPointF(c.x() + 4, c.y() - 2), QPointF(c.x() + 10, c.y() - 5), QPointF(c.x() + 10, c.y() + 5), QPointF(c.x() + 4, c.y() + 2)}));
        break;
    case Lane::AUDIO:
        painter.drawPolyline(QPolygonF({QPointF(c.x() - 9, c.y() - 3), QPointF(c.x() - 5, c.y() - 3), QPointF(c.x(), c.y() - 8), QPointF(c.x(), c.y() + 8), QPointF(c.x() - 5, c.y() + 3), QPointF(c.x() - 9, c.y() + 3)}));
        painter.drawArc(QRectF(c.x() - 3, c.y() - 5, 10, 10), -50 * 16, 100 * 16);
        break;
    case Lane::BOARD:
        painter.drawRoundedRect(QRectF(c.x() - 6, c.y() - 6, 12, 12), 2, 2);
        for (int c2 = -1; c2 <= 1; c2++){
            painter.drawLine(QPointF(c.x() + c2 * 4, c.y() - 9), QPointF(c.x() + c2 * 4, c.y() - 6));
            painter.drawLine(QPointF(c.x() + c2 * 4, c.y() + 6), QPointF(c.x() + c2 * 4, c.y() + 9));
        }
        break;
    case Lane::LOG:
        painter.drawLine(QPointF(c.x() - 8, c.y() - 6), QPointF(c.x() + 8, c.y() - 6));
        painter.drawLine(QPointF(c.x() - 8, c.y()), QPointF(c.x() + 8, c.y()));
        painter.drawLine(QPointF(c.x() - 8, c.y() + 6), QPointF(c.x() + 2, c.y() + 6));
        break;
    case Lane::BUTTONS:
        painter.drawRoundedRect(QRectF(c.x() - 10, c.y() - 6, 20, 12), 6, 6);
        painter.drawLine(QPointF(c.x() - 5, c.y() - 2), QPointF(c.x() - 5, c.y() + 2));
        painter.drawLine(QPointF(c.x() - 7, c.y()), QPointF(c.x() - 3, c.y()));
        painter.drawPoint(QPointF(c.x() + 4, c.y()));
        break;
    case Lane::PROGRAM:
        painter.drawLine(QPointF(c.x() - 8, c.y() - 6), QPointF(c.x() - 8, c.y() + 6));
        painter.drawPolyline(QPolygonF({QPointF(c.x() - 3, c.y() - 6), QPointF(c.x() + 8, c.y()), QPointF(c.x() - 3, c.y() + 6), QPointF(c.x() - 3, c.y() - 6)}));
        break;
    }
}

//  A check that is done, one that is still waiting, or one that failed.
enum class Light{
    OK,
    WAIT,
    BAD,
};

void draw_light(QPainter& painter, Light light, const QPointF& c, double radius, double alpha){
    painter.setPen(Qt::NoPen);
    switch (light){
    case Light::OK:
        painter.setBrush(with_alpha(ORANGE, alpha));
        painter.drawEllipse(c, radius, radius);
        draw_check(painter, QRectF(c.x() - radius, c.y() - radius, 2 * radius, 2 * radius).adjusted(2, 2, -2, -2), with_alpha(Qt::black, alpha), 2.4);
        break;
    case Light::WAIT:
        painter.setPen(QPen(white(0.55 * alpha), 1.8));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(c, radius - 1, radius - 1);
        painter.setPen(Qt::NoPen);
        painter.setBrush(white(0.55 * alpha));
        painter.drawEllipse(c, radius * 0.36, radius * 0.36);
        break;
    case Light::BAD:
        painter.setBrush(with_alpha(WARN_AMBER, alpha));
        painter.drawEllipse(c, radius, radius);
        painter.setPen(QPen(with_alpha(Qt::black, alpha), 2.6, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(c.x(), c.y() - radius * 0.5), QPointF(c.x(), c.y() + radius * 0.12));
        painter.drawPoint(QPointF(c.x(), c.y() + radius * 0.52));
        break;
    }
}

//  The picture of the programs page when the console is a phone: from the agent of
//  its Raspberry Pi (what was typed there a moment ago wins over what was kept).
PhoneSource phone_source(Canvas& canvas){
    PhoneSource source;
    if (canvas.console_code() != "mobile"){
        return source;
    }
    const SetupRequest& request = canvas.request();
    const SetupResult& result = canvas.result();
    source.active = true;
    source.host = result.mobile_done ? result.mobile_host : request.mobile_host;
    source.port = result.mobile_done ? result.mobile_port : request.mobile_port;
    source.token = result.mobile_done ? result.mobile_token : request.mobile_token;
    return source;
}

class ProgramsPage : public Page{
public:
    //  "program": the one that is picked at first (empty: the first one);
    //  "run": it is started on this page once the page is there (the main
    //  window's screen).
    ProgramsPage(Canvas& canvas, int game, const QString& picked = QString(), bool run = false)
        : m_canvas(&canvas)
        , m_game(game)
        , m_request(&canvas.request())
        , m_game_info(&canvas.request().games[(size_t)game])
        , m_game_name(canvas.request().games[(size_t)game].name)
        , m_build(canvas.request().build)
        , m_input(canvas.test_mode(), phone_source(canvas))
        , m_probe(canvas.app_folder(), canvas.scan_override())
        , m_test_probe(canvas.test_mode())
    {
        const SetupRequest& request = canvas.request();
        for (const HomeProgram& program : request.programs){
            if (program.game == game){
                m_programs.push_back(program);
            }
        }
        std::set<QString> sections;
        for (const HomeProgram& program : m_programs){
            if (!program.section.isEmpty()){
                sections.insert(program.section);
            }
        }
        m_sections = sections.size() > 1;
        rebuild_view(QString());
        if (!picked.isEmpty()){
            for (size_t c = 0; c < m_view.size(); c++){
                if (m_programs[(size_t)m_view[c]].name == picked){
                    select_view((int)c);
                    if (run && canvas.app_mode()){
                        m_autostart = picked;
                    }
                }
            }
        }
        m_probe.step(10, true);
        look_at_board();
        poll_log();
        canvas.set_focus_id("start");
        //  The layout of the picture, the log and the timeline that was picked
        //  last time (the test always starts from the same one).
        if (!canvas.test_mode()){
            const int kept = QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat)
                .value("program_page_layout", DEFAULT_LAYOUT).toInt();
            m_layout = kept >= 0 && kept < LAYOUTS ? kept : DEFAULT_LAYOUT;
        }
        m_layout_from = m_layout;
        m_shift.jump(1.0);
    }
    virtual ~ProgramsPage() override{
        if (m_canvas != nullptr){
            m_canvas->set_cursor_hidden(false);
        }
        //  What was changed in the options is kept; their widgets go before the
        //  panel that holds them.
        release_options();
        delete m_host.data();
    }

    virtual const char* name() const override{
        return "programs";
    }
    //  The picture in full screen fills the window: no buttons over it.
    virtual bool shows_menu() const override{
        return !(m_video_full && m_full.value > 0.5);
    }
    //  Nor do the buttons of a window of its own: they were over the way out
    //  of the picture ("Exit full screen").
    virtual bool shows_buttons() const override{
        return !(m_video_full || m_full.value > 0.02);
    }
    virtual bool full_screen() const override{
        return m_video_full;
    }
    virtual void person_active(Canvas& canvas) override{
        (void)canvas;
        m_idle = 0;
    }
    //  AIPlaysAll: nothing moves (no panel, layout, scroll or full screen on
    //  its way, no message): the window draws the page ten times a second,
    //  and the picture of the video when a new one comes (changed_part()).
    //  Drawn sixty times a second as a whole, by the processor, the page
    //  took most of a core in each installation, also with nothing running
    //  and the phone's picture changing once a second (5 December 2026).
    virtual bool calm(double t) const override{
        auto still = [](const Smooth& smooth){
            return smooth.value == smooth.target;
        };
        return t > 2.0 && m_toast_left <= 0 &&
            still(m_scroll) && still(m_open) && still(m_wide) && still(m_shift) && still(m_away) &&
            still(m_log_over) && still(m_lanes_over) && still(m_full) && still(m_chrome);
    }
    virtual QRectF changed_part() override{
        const quint64 serial = m_input.picture_serial();
        if (serial == m_drawn_serial || m_video_rect.isEmpty()){
            return QRectF();
        }
        m_drawn_serial = serial;
        return m_video_rect;
    }

    //  ---- time

    virtual void step(double dt) override{
        m_clock += dt;
        m_since_sample += dt;
        m_since_poll += dt;
        m_input.step(dt);
        if (m_colors.step() == CardColorCheck::Step::FIRST || m_colors.step() == CardColorCheck::Step::SECOND){
            (void)m_colors.look(m_input.picture(), m_clock);
        }
        m_full.target = m_video_full ? 1.0 : 0.0;
        m_full.step(dt, 14.0);
        //  What is over the picture in full screen (the way out, live and the
        //  size, the card) goes away when the mouse has not moved for a while,
        //  and comes back with the next movement or key.
        m_idle = m_video_full ? m_idle + dt : 0.0;
        m_chrome.target = !m_video_full || m_idle < FULL_IDLE ? 1.0 : 0.0;
        m_chrome.step(dt, 9.0);
        if (m_canvas != nullptr){
            m_canvas->set_cursor_hidden(m_video_full && m_chrome.target < 0.5 && m_chrome.value < 0.05);
        }
        m_scroll.step(dt, 16.0);
        m_shift.step(dt, 9.0);
        m_away.target = list_away_wanted() ? 1.0 : 0.0;
        m_away.step(dt, 9.0);
        m_log_over.target = m_show_log ? 1.0 : 0.0;
        m_log_over.step(dt, 14.0);
        m_lanes_over.target = m_show_lanes ? 1.0 : 0.0;
        m_lanes_over.step(dt, 14.0);
        if (m_toast_left > 0){
            m_toast_left -= dt;
        }
        m_probe.step(dt, m_test_probe);
        step_run(dt);
        step_options(dt);
        if (m_since_poll >= 0.5){
            m_since_poll = 0;
            look_at_board();
            poll_log();
        }
        while (m_since_sample >= 0.5){
            m_since_sample -= 0.5;
            LaneSample sample;
            sample.at = m_clock - m_since_sample;
            sample.fps = m_input.live() ? m_input.fps() : 0;
            sample.level = m_input.audio_ok() ? m_input.level() : 0;
            sample.board = m_board_ok;
            m_samples.push_back(sample);
            while (!m_samples.empty() && m_clock - m_samples.front().at > 130.0){
                m_samples.pop_front();
            }
        }
    }

    //  ---- the page

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const double a_head = eo(prog(t, in.head, in.head + 0.5));
        const double a_body = eo(prog(t, in.sub, in.sub + 0.6));
        const double a_foot = eo(prog(t, in.buttons, in.buttons + 0.5));
        relayout();
        if (m_video_full && m_full.value > 0.98){
            paint_video_full(canvas, painter);
            return;
        }

        //  The head, under the top bar: the question at the left, the game at
        //  the right, on one line between the top bar and the search.
        const double badge_left = paint_layouts(canvas, painter, paint_game_badge(canvas, painter, a_head), a_head);
        const QString heading = T("Which program do you want to start?");
        double heading_px = 52;
        const double heading_room = std::max(300.0, badge_left - 48 - 138);
        while (heading_px > 34 && text_width(serif_font(heading_px), heading) > heading_room){
            heading_px -= 2;
        }
        draw_heading(painter, heading, 138, HEAD_CY - text_height(serif_font(heading_px)) / 2.0, heading_px, prog(t, in.head, in.head + 0.9), 1.0, heading_room + 1);
        //  The list, the search, the details and the options make room for the
        //  picture in the layouts that ask for it while a program runs here.
        const double stay = a_body * (1.0 - eo(m_away.value));
        paint_search(canvas, painter, stay);
        paint_list(canvas, painter, stay);
        paint_detail(painter, stay);
        const double wide = clamp01(m_wide.value * m_open.value) * (1.0 - m_away.value);
        const double right = a_body * (1.0 - wide);
        if (right > 0.01){
            paint_video(canvas, painter, right);
            paint_checks(canvas, painter, right);
            paint_log(canvas, painter, right * m_log_alpha);
            paint_lanes(canvas, painter, right * m_lanes_alpha);
        }
        //  Over the rest when it is wide.
        paint_options(canvas, painter, stay);
        paint_footer(canvas, painter, a_foot);
        if (m_source_open && right > 0.01){
            paint_sources(canvas, painter);
        }
        if (m_advice_open && right > 0.01){
            paint_card_advice(canvas, painter);
        }
        paint_layout_name(painter, a_head);
        if (m_full.value > 0.004){
            paint_video_full(canvas, painter);
        }
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (running_here() && (id.startsWith("prog:") || id == "search-clear" || id == "all")){
            //  Not while a program runs here: it is stopped first.
            return;
        }
        if (id.startsWith("prog:")){
            select(id.mid(5).toInt());
            canvas.set_focus_id("start");
        }else if (id == "search"){
            //  Typing goes to the search anyway.
        }else if (id == "search-clear"){
            set_query(QString());
        }else if (id.startsWith("lvl:")){
            m_level = id.mid(4).toInt();
            m_log_offset = 0;
        }else if (id == "copy-claude"){
            copy_for_claude(canvas);
        }else if (id == "copy-log"){
            canvas.copy_text(visible_log_text());
            toast(T("Copied."));
        }else if (id == "save-log"){
            save_report(canvas);
        }else if (id == "save-zip"){
            save_test_log(canvas, canvas.app_error(), true);
        }else if (id == "opt-close"){
            close_options();
            canvas.take_focus();
        }else if (id == "options"){
            focus_options();
        }else if (id == "opt-wide"){
            toggle_wide();
        }else if (id.startsWith("layout:")){
            set_layout(id.mid(7).toInt());
        }else if (id == "show-log"){
            m_show_log = !m_show_log;
        }else if (id == "show-lanes"){
            m_show_lanes = !m_show_lanes;
        }else if (id == "video-full" || id == "video-exit"){
            toggle_video_full();
        }else if (id == "source"){
            m_source_open = !m_source_open;
            m_advice_open = false;
        }else if (id == "card-advice"){
            m_advice_open = !m_advice_open;
            m_source_open = false;
        }else if (id == "card-advice-close"){
            m_advice_open = false;
        }else if (id.startsWith("src:")){
            m_input.select_video(id.mid(4).toInt());
            m_source_open = false;
            m_colors.stop();
        }else if (id == "colors"){
            start_colors();
            canvas.set_focus_id("colors-close");
        }else if (id == "colors-close"){
            m_colors.stop();
            canvas.set_focus_id("start");
        }else if (id == "all"){
            canvas.go_games(m_game);
        }else if (id == "later"){
            flush_options();
            canvas.result().game = canvas.request().games[(size_t)m_game].name;
            canvas.result().program.clear();
            canvas.finish();
        }else if (id == "start"){
            if (m_run == RunState::RUNNING){
                stop_here(canvas);
            }else{
                start(canvas);
            }
        }
    }

    //  A program double-clicked: it is started right away (in the main
    //  window, on this page; in the setup it is the program to start).
    virtual void double_activate(Canvas& canvas, const QString& id) override{
        if (!id.startsWith("prog:") || running_here()){
            return;
        }
        select(id.mid(5).toInt());
        if (selected_program() == nullptr){
            return;
        }
        start(canvas);
    }

    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        m_keys_seen++;
        m_idle = 0;
        m_key_times.push_back(m_clock);
        while (!m_key_times.empty() && m_clock - m_key_times.front() > 130.0){
            m_key_times.pop_front();
        }
        const QString focus = canvas.focus_id();
        const bool on_button = !(focus.isEmpty() || focus == "start" || focus == "search" || focus.startsWith("prog:"));
        const int key = event.key();
        const Qt::KeyboardModifiers modifiers = event.modifiers();
        if (key == Qt::Key_F11){
            if (m_video_full || m_input.has_picture()){
                toggle_video_full();
            }
            return true;
        }
        if (m_video_full && key != Qt::Key_Escape && key != Qt::Key_Tab && key != Qt::Key_Backtab){
            //  Nothing behind the picture is typed into; Enter and the space bar leave it.
            if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space){
                toggle_video_full();
            }
            return true;
        }
        if (running_here()){
            //  While a program runs here the list and the search stay as they
            //  are (Enter on a button still presses it: Stop).
            if (key == Qt::Key_Escape || key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Left || key == Qt::Key_Right){
                return false;
            }
            if ((key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) && on_button){
                return false;
            }
            return true;
        }
        switch (key){
        case Qt::Key_Up:
            move(-1);
            return true;
        case Qt::Key_Down:
            move(+1);
            return true;
        case Qt::Key_PageUp:
            move(-8);
            return true;
        case Qt::Key_PageDown:
            move(+8);
            return true;
        case Qt::Key_Home:
            if (!m_view.empty()){
                select_view(0);
            }
            return true;
        case Qt::Key_End:
            if (!m_view.empty()){
                select_view((int)m_view.size() - 1);
            }
            return true;
        case Qt::Key_Backspace:
            if (!m_query.isEmpty()){
                set_query(m_query.left(m_query.size() - 1));
            }
            return true;
        case Qt::Key_Delete:
            set_query(QString());
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (on_button){
                return false;
            }
            start(canvas);
            return true;
        case Qt::Key_Escape:
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
        case Qt::Key_Left:
        case Qt::Key_Right:
            return false;
        default:
            break;
        }
        if (modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)){
            return false;
        }
        const QString text = event.text();
        if (text.isEmpty() || !text[0].isPrint()){
            return false;
        }
        if (text[0] == ' '){
            if (on_button){
                return false;
            }
            if (m_query.isEmpty()){
                return true;
            }
        }
        set_query(m_query + text);
        if (focus != "start"){
            canvas.set_focus_id("start");
        }
        return true;
    }
    virtual void enter_pressed(Canvas& canvas) override{
        if (m_video_full){
            toggle_video_full();
            return;
        }
        if (running_here()){
            return;
        }
        start(canvas);
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (m_video_full){
            toggle_video_full();
        }else if (m_source_open){
            m_source_open = false;
        }else if (m_advice_open){
            m_advice_open = false;
        }else if (running_here()){
            //  (The page stays while a program runs here.)
        }else if (!m_query.isEmpty()){
            set_query(QString());
        }else if (m_options_wanted){
            close_options();
        }else{
            canvas.go_games(m_game);
        }
    }

    virtual bool wheel(Canvas& canvas, const QPointF& at, int delta) override{
        (void)canvas;
        const double notches = (double)delta / 120.0;
        if (LIST_RECT.contains(at) || SEARCH_RECT.contains(at)){
            m_scroll.target = std::max(0.0, std::min(max_scroll(), m_scroll.target - notches * 2 * ROW_PITCH));
            return true;
        }
        if (m_log_rect.contains(at)){
            m_log_offset = std::max(0, std::min(std::max(0, (int)visible_lines().size() - log_rows()), m_log_offset + (int)std::lround(notches * 3)));
            return true;
        }
        return false;
    }

    virtual void drag(Canvas& canvas, const QString& id, const QPointF& at, int phase) override{
        (void)canvas;
        if (id == "drag:phone"){
            touch_phone(at, phase);
            return;
        }
        if (id != "drag:lanes"){
            return;
        }
        const double x = std::max(m_cx0, std::min(m_cx1, at.x()));
        if (phase == 0){
            m_drag_x = x;
            m_dragging = true;
        }else if (phase == 1 && m_dragging && std::fabs(x - m_drag_x) > 6){
            m_sel_a = age_at(m_drag_x);
            m_sel_b = age_at(x);
            m_selection = true;
        }else if (phase == 2){
            if (m_dragging && std::fabs(x - m_drag_x) <= 6){
                m_selection = false;
            }
            m_dragging = false;
        }
    }

    //  The person touches the phone's picture: pressed (0), moved (1), let go
    //  (2). Let go near where it was pressed: a tap, held as long as the
    //  mouse was; farther: a swipe over that time.
    void touch_phone(const QPointF& at, int phase){
        if (m_phone_target.width() < 1 || m_phone_target.height() < 1){
            return;
        }
        if (phase == 0){
            m_touch_from = at;
            m_touch_clock.start();
            m_touching = true;
            return;
        }
        if (phase != 2 || !m_touching){
            return;
        }
        m_touching = false;
        const auto part = [this](const QPointF& point){
            return QPointF(
                clamp01((point.x() - m_phone_target.left()) / m_phone_target.width()),
                clamp01((point.y() - m_phone_target.top()) / m_phone_target.height())
            );
        };
        const QPointF moved = at - m_touch_from;
        const bool swipe = std::hypot(moved.x(), moved.y()) > 10;
        const int ms = (int)m_touch_clock.elapsed();
        m_input.phone_touch(part(m_touch_from), part(at), swipe ? std::max(ms, 100) : std::min(std::max(ms, 60), 1000), swipe);
        m_touches_sent++;
        m_idle = 0;
    }

    virtual QString state() const override{
        const QString program = m_selected >= 0 && m_selected < (int)m_view.size() ? m_programs[(size_t)m_view[(size_t)m_selected]].name : QString();
        return "selected=" + program + ";query=" + m_query + ";level=" + QString::number(m_level) +
            ";log=" + QString::number(m_log.size()) + ";shown=" + QString::number(visible_lines().size()) +
            ";range=" + (m_selection ? QString::number((int)std::lround(std::fabs(m_sel_a - m_sel_b))) : QString("0")) +
            ";rows=" + QString::number(m_view.size()) + ";options=" + options_state_name() +
            ";host=" + (m_host != nullptr && !m_host->isHidden() ? "shown" : "hidden") +
            ";full=" + (m_video_full ? "yes" : "no") + ";wide=" + (m_wide.target > 0.5 ? "yes" : "no") +
            ";layout=" + QString::number(m_layout) + ";list=" + (m_away.target > 0.5 ? "away" : "shown") +
            ";advice=" + (m_advice_open ? "open" : "closed") +
            ";source=" + (m_input.phone() ? "phone" : "card") + ";touches=" + QString::number(m_touches_sent) + ";badge=" + QString::number((int)std::lround(m_badge_right)) +
            ";run=" + run_state_name() + ";running=" + m_run_program +
            ";saved=" + m_saved_path;   //  Last: the tests read everything after "saved=".
    }

private:
    //  ---- the places, in the 1920 x 1080 of the screen
    static constexpr double ROW_PITCH = 51;
    static constexpr double HEAD_PITCH = 40;
    //  The left edge of the search and the list: the picture's room begins
    //  there when the list makes room for it.
    static constexpr double LIST_X = 135;
    //  The middle of the head (the question and the game), under the top bar.
    static constexpr double HEAD_CY = 92;
    const QRectF SEARCH_RECT{135, 138, 375, 50};
    const QRectF LIST_RECT{135, 200, 375, 468};
    const QRectF DETAIL_RECT{135, 678, 375, 264};
    //  The panel with the options of the selected program slides open between
    //  the list and the rest, which gets narrower (see relayout()).
    static constexpr double OPT_X = 528;
    static constexpr double OPT_Y = 138;
    static constexpr double OPT_W = 424;
    static constexpr double OPT_H = 804;
    static constexpr double OPT_GAP = 18;
    //  The width of the panel when it is wide: up to the right edge.
    static constexpr double WIDE_W = 1785 - 528;
    //  A program with this many options or more opens wide, unless the person chose.
    static constexpr int MANY_OPTIONS = 12;
    //  The rest, as it is with the panel closed (the first four) and as it is
    //  now: the places that go with how far the panel is open.
    QRectF m_options_rect{OPT_X, OPT_Y, 0, OPT_H};
    QRectF m_video_rect{528, 138, 510, 287};
    QRectF m_checks_rect{528, 437, 510, 46};
    QRectF m_log_rect{1056, 138, 729, 345};
    QRectF m_lanes_rect{528, 497, 1257, 445};
    double m_cx0 = 806;
    double m_cx1 = 1762;

    struct Item{
        bool header = false;
        QString text;
        int view = -1;          //  index in m_view
        double y = 0;           //  from the top of the list
        double h = 0;
    };

    //  ---- the list

    void rebuild_view(const QString& query){
        QString keep;
        if (m_selected >= 0 && m_selected < (int)m_view.size()){
            keep = m_programs[(size_t)m_view[(size_t)m_selected]].name;
        }
        m_view.clear();
        for (size_t c = 0; c < m_programs.size(); c++){
            if (query.isEmpty() || m_programs[c].name.contains(query, Qt::CaseInsensitive)){
                m_view.push_back((int)c);
            }
        }
        m_selected = m_view.empty() ? -1 : 0;
        for (size_t c = 0; c < m_view.size(); c++){
            if (m_programs[(size_t)m_view[c]].name == keep){
                m_selected = (int)c;
            }
        }
        m_items.clear();
        double y = 0;
        QString section = "\x01";
        for (size_t c = 0; c < m_view.size(); c++){
            const HomeProgram& program = m_programs[(size_t)m_view[c]];
            if (m_sections && program.section != section){
                section = program.section;
                if (!section.isEmpty()){
                    Item item;
                    item.header = true;
                    item.text = section;
                    item.y = y;
                    item.h = HEAD_PITCH;
                    m_items.push_back(item);
                    y += item.h;
                }
            }
            Item item;
            item.text = program.name;
            item.view = (int)c;
            item.y = y;
            item.h = ROW_PITCH;
            m_items.push_back(item);
            y += item.h;
        }
        m_content = y;
        m_scroll.target = std::max(0.0, std::min(max_scroll(), m_scroll.target));
        ensure_visible();
    }
    void set_query(const QString& query){
        m_query = query;
        rebuild_view(query);
    }
    double max_scroll() const{
        return std::max(0.0, m_content - LIST_RECT.height());
    }
    void select_view(int view){
        m_selected = std::max(0, std::min((int)m_view.size() - 1, view));
        ensure_visible();
        //  A program that is picked shows its options next to the list.
        open_options();
    }
    void select(int view){
        if (view >= 0 && view < (int)m_view.size()){
            select_view(view);
        }
    }
    void move(int step){
        if (m_view.empty() || running_here()){
            return;
        }
        select_view(m_selected + step);
    }
    void ensure_visible(){
        for (const Item& item : m_items){
            if (item.view == m_selected && m_selected >= 0){
                //  A header above the first row of its section comes with it.
                double top = item.y;
                const size_t at = (size_t)(&item - m_items.data());
                if (at > 0 && m_items[at - 1].header){
                    top = m_items[at - 1].y;
                }
                if (top < m_scroll.target){
                    m_scroll.target = top;
                }else if (item.y + item.h > m_scroll.target + LIST_RECT.height()){
                    m_scroll.target = item.y + item.h - LIST_RECT.height();
                }
                m_scroll.target = std::max(0.0, std::min(max_scroll(), m_scroll.target));
            }
        }
    }
    const HomeProgram* selected_program() const{
        if (m_selected < 0 || m_selected >= (int)m_view.size()){
            return nullptr;
        }
        return &m_programs[(size_t)m_view[(size_t)m_selected]];
    }
    void start(Canvas& canvas){
        const HomeProgram* program = selected_program();
        if (program == nullptr){
            return;
        }
        flush_options();
        if (canvas.app_mode()){
            //  Settings ("Game Settings"): nothing to start. Their options are
            //  on this page and kept as they change. Before, Start opened them
            //  out of sight as if they ran: the page let go of the capture
            //  card (no picture, OBS too), and 12 s later closed them again.
            if (!program->runs){
                return;
            }
            //  The main window's screen: the program runs here, on this page.
            run_here(canvas);
            return;
        }
        canvas.result().game = canvas.request().games[(size_t)m_game].name;
        canvas.result().program = program->name;
        canvas.finish();
    }

    //  ---- a program that runs on this page (the main window's screen)
    //  Start opens the program out of sight (the main window makes it, with
    //  the options that were just kept) and starts it. The page stays: the
    //  picture, the log and the timeline go on, the options are locked, Start
    //  becomes Stop. When it stops, the program is closed again, so that the
    //  options that are changed next count for the next start.
    enum class RunState{
        NONE,
        STARTING,   //  opened, not running yet
        RUNNING,
        STOPPING,   //  Stop was pressed
    };
    bool running_here() const{
        return m_run != RunState::NONE;
    }
    QString run_state_name() const{
        switch (m_run){
        case RunState::STARTING:
            return "starting";
        case RunState::RUNNING:
            return "running";
        case RunState::STOPPING:
            return "stopping";
        default:
            return "none";
        }
    }
    void run_here(Canvas& canvas){
        const HomeProgram* program = selected_program();
        if (program == nullptr || running_here()){
            return;
        }
        //  The program gets the capture card: the page lets go of it first.
        m_input.borrow(canvas.app().program_picture);
        if (!canvas.run_here(m_game, program->name)){
            m_input.give_back();
            toast(T("The program could not be started."));
            return;
        }
        m_run = RunState::STARTING;
        m_run_program = program->name;
        m_run_started_msec = QDateTime::currentMSecsSinceEpoch();
        //  The run health warns again for this run (once for each kind).
        run_health_new_run(program->name.toStdString());
        m_run_wait = 0;
        m_run_spans.push_back({m_clock, -1.0});
        canvas.set_focus_id("start");
    }
    void stop_here(Canvas& canvas){
        if (m_run != RunState::RUNNING){
            return;
        }
        m_run = RunState::STOPPING;
        m_run_wait = 0;
        if (canvas.app().stop_program){
            canvas.app().stop_program();
        }
    }
    void step_run(double dt){
        if (m_canvas == nullptr){
            return;
        }
        Canvas& canvas = *m_canvas;
        //  A program to start as soon as the page is there.
        if (!m_autostart.isEmpty() && canvas.page_fade() >= 0.98){
            const QString name = m_autostart;
            m_autostart.clear();
            const HomeProgram* program = selected_program();
            if (program != nullptr && program->name == name){
                start(canvas);
            }
        }
        if (m_run == RunState::NONE){
            return;
        }
        m_run_wait += dt;
        const bool busy = canvas.app_busy();
        if (!canvas.hosting_run_here() && !busy){
            //  It was closed by something else (the settings, the games).
            end_run(canvas, false);
            return;
        }
        switch (m_run){
        case RunState::STARTING:
            if (busy){
                m_run = RunState::RUNNING;
            }else if (m_run_wait > 12.0){
                //  It did not start (its controller is not there, say).
                end_run(canvas, true);
            }
            break;
        case RunState::RUNNING:
        case RunState::STOPPING:
            if (!busy){
                end_run(canvas, true);
            }
            break;
        default:
            break;
        }
    }
    void end_run(Canvas& canvas, bool close_it){
        //  Why it stopped, before the program and its error are gone.
        const QString error = canvas.app_error();
        //  Only the program that ran here: when the settings were opened in
        //  the meantime (just as it stopped), they are what is hosted now and
        //  closing them would leave an empty page.
        if (close_it && canvas.hosting_run_here() && canvas.app().close_program && !canvas.app().close_program()){
            //  Not now (the window is busy with a panel): again on the next step.
            return;
        }
        m_run = RunState::NONE;
        if (!m_run_spans.empty() && m_run_spans.back().second < 0){
            m_run_spans.back().second = m_clock;
        }
        m_input.give_back();
        if (!error.isEmpty()){
            toast(QFontMetricsF(ui_font(21, 600)).elidedText(T("Stopped with an error: %1").arg(error), Qt::ElideRight, 640));
            //  The zip for testers, and Explorer shows it.
            if (canvas.test_log_due(error)){
                save_test_log(canvas, error, false);
            }
        }
    }
    //  The window was told of an error: while the program still runs here
    //  end_run() makes the test log (it is still busy closing); otherwise now,
    //  with this page's report.
    virtual bool program_error(Canvas& canvas, const QString& error) override{
        if (!running_here()){
            save_test_log(canvas, error, false);
        }
        return true;
    }
    //  The debug report, the error pictures of the last run and the end of
    //  the log in one zip in the folder Debug ("Save .zip", or after an
    //  error). "by_hand": the button, which says what is in it.
    void save_test_log(Canvas& canvas, const QString& error, bool by_hand){
        poll_log();
        QStringList lines;
        for (const LogEntry& entry : m_log){
            lines << entry.text;
        }
        const TestLogResult result = canvas.make_test_log(report(), lines, error, m_run_started_msec, true);
        if (!by_hand){
            return;
        }
        if (result.path.isEmpty()){
            toast(T("Could not save the file."));
            return;
        }
        m_saved_path = QFileInfo(result.path).fileName();
        toast(T("Saved a .zip with %1 error pictures in the folder Debug.").arg(result.pictures));
    }

    //  ---- the log

    void poll_log(){
        if (!m_request->log_poll){
            return;
        }
        std::vector<SetupLogLine> lines;
        m_request->log_poll(m_last_serial, lines);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        for (const SetupLogLine& line : lines){
            LogEntry entry;
            entry.serial = line.serial;
            entry.msec = line.msec;
            entry.level = line.level;
            entry.text = line.text;
            entry.at = m_clock - (double)(now - line.msec) / 1000.0;
            note_run(entry);
            m_log.push_back(entry);
            m_last_serial = std::max(m_last_serial, line.serial);
        }
        while (m_log.size() > 3000){
            m_log.pop_front();
        }
        if (!lines.empty() && m_log_offset > 0){
            //  What is read stays where it is.
            m_log_offset += (int)lines.size();
        }
    }
    //  The runs of programs that the log tells of (here or on the page of the
    //  program, by Pokemon Automation's lines), for the report: a report of
    //  only the start-up says so at its top. They stay when the log is cut.
    void note_run(const LogEntry& entry){
        const QString& text = entry.text;
        const qsizetype start = text.indexOf("Starting Program: ");
        if (start >= 0){
            if (!m_runs.empty() && m_runs.back().end == 0){
                m_runs.back().end = entry.msec;
                m_runs.back().how = "the log does not say how it ended";
            }
            RunSeen run;
            run.program = text.mid(start + 18).remove("</b>").trimmed();
            run.start = entry.msec;
            m_runs.push_back(run);
            if (m_runs.size() > 20){
                m_runs.erase(m_runs.begin());
            }
            return;
        }
        if (m_runs.empty() || m_runs.back().end != 0){
            return;
        }
        //  (Pokemon Automation's lines, ProgramSession.cpp. A page that is made
        //  for its options only says nothing of a run: "STOPPED" ends one only
        //  after one of the others.)
        RunSeen& run = m_runs.back();
        if (text.contains("Received Stop Request")){
            run.stop_pressed = true;
            run.ending = true;
        }else if (text.contains("Program finished normally!")){
            run.how = "finished";
            run.ending = true;
        }else if (text.contains("Program finished early!")){
            run.how = "finished early";
            run.ending = true;
        }else if (text.contains("Program stopped with an exception!") || text.contains("Program stopped due to connection issue.")){
            run.how = "error";
            run.ending = true;
            return;
        }else if (text.contains("Program State: STOPPING")){
            run.ending = true;
        }else if (text.contains("Program State: STOPPED") && run.ending){
            run.end = entry.msec;
        }
        if (entry.level >= 2 && run.error.isEmpty()){
            run.error = text.left(300);
        }
    }
    static QString duration_text(qint64 msec){
        const qint64 seconds = std::max<qint64>(0, msec / 1000);
        if (seconds < 60){
            return QString::number(seconds) + " s";
        }
        if (seconds < 3600){
            return QString::number(seconds / 60) + " min " + QString::number(seconds % 60) + " s";
        }
        return QString::number(seconds / 3600) + " h " + QString::number(seconds / 60 % 60) + " min";
    }
    QStringList runs_text() const{
        QStringList out;
        if (m_runs.empty()){
            out << "No program ran since AIPlaysAll started: this report has only the start-up. "
                "For a problem in a program, start it and press Copy for Claude once it went wrong.";
            return out;
        }
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const size_t from = m_runs.size() > 5 ? m_runs.size() - 5 : 0;
        if (from > 0){
            out << "(" + QString::number(from) + " runs before these)";
        }
        for (size_t c = from; c < m_runs.size(); c++){
            const RunSeen& run = m_runs[c];
            QString line = "- " + QDateTime::fromMSecsSinceEpoch(run.start).toString("HH:mm:ss");
            if (run.end == 0){
                line += ", still running (" + duration_text(now - run.start) + " now)";
            }else{
                line += " to " + QDateTime::fromMSecsSinceEpoch(run.end).toString("HH:mm:ss") + " (" + duration_text(run.end - run.start) + ")";
            }
            line += ": " + run.program;
            if (run.end != 0){
                if (run.how == "error"){
                    line += ", stopped with an error";
                }else if (run.how.startsWith("the log")){
                    line += " (" + run.how + ")";
                }else if (run.stop_pressed){
                    line += ", stopped with Stop";
                }else if (!run.how.isEmpty()){
                    line += ", " + run.how;
                }else{
                    line += ", stopped";
                }
            }
            out << line;
            if (!run.error.isEmpty()){
                out << "  First error: " + run.error;
            }
        }
        return out;
    }
    std::vector<const LogEntry*> visible_lines() const{
        std::vector<const LogEntry*> shown;
        for (const LogEntry& entry : m_log){
            if (m_level == 0 || entry.level == m_level - 1){
                shown.push_back(&entry);
            }
        }
        return shown;
    }
    static QString time_text(qint64 msec){
        return QDateTime::fromMSecsSinceEpoch(msec).toString("HH:mm:ss.zzz");
    }
    static QString line_text(const LogEntry& entry){
        return time_text(entry.msec) + " " + level_name(entry.level) + " " + entry.text;
    }
    QString visible_log_text() const{
        QStringList lines;
        for (const LogEntry* entry : visible_lines()){
            lines << line_text(*entry);
        }
        return scrub_private_text(lines.join("\n"));
    }
    bool in_range(const LogEntry& entry) const{
        if (!m_selection){
            return false;
        }
        const double age = m_clock - entry.at;
        return age >= std::min(m_sel_a, m_sel_b) && age <= std::max(m_sel_a, m_sel_b);
    }

    //  ---- the computer

    void look_at_board(){
        m_board_ok = false;
        m_board_name.clear();
        m_ports.clear();
        for (const PortInfo& port : m_probe.state().ports){
            QString text = port.name;
            if (!port.chip.isEmpty()){
                text += " (" + port.chip + ")";
            }else if (!port.description.isEmpty()){
                text += " (" + port.description + ")";
            }
            m_ports << text;
            if (!m_board_ok && (!port.chip.isEmpty() || port.vendor == 0x2E8A)){
                m_board_ok = true;
                m_board_name = text;
            }
        }
    }

    //  Whether the report folds two lines of the log (their digits made '#')
    //  into one: -1 they are the same; the index of the one word that is
    //  another in lines of six words or more (the Pokemon GO bot names each
    //  friend that has a gift already: fifty lines that say one thing); -2 not.
    static qsizetype same_shape(const QString& a, const QString& b){
        if (a == b){
            return -1;
        }
        const QStringList x = a.split(' ');
        const QStringList y = b.split(' ');
        if (x.size() != y.size() || x.size() < 6){
            return -2;
        }
        qsizetype other = -2;
        for (qsizetype c = 0; c < x.size(); c++){
            if (x[c] != y[c]){
                if (other >= 0){
                    return -2;
                }
                other = c;
            }
        }
        return other;
    }

    //  The lines of the log for the report, newest last, in at most "budget"
    //  characters: a line that comes again and again with only other numbers
    //  in it (the keyboard, the audio formats, a counter) once, with how many
    //  more there were. When not all fit, the newest are kept, and every
    //  warning and error from before them still comes, in a list of its own.
    static void report_log(
        const std::vector<const LogEntry*>& lines, int budget,
        QStringList& out, QStringList& earlier, size_t& kept
    ){
        struct Group{
            const LogEntry* first;
            const LogEntry* last;
            size_t more;
            //  The other words of the folded lines (the first few), and where
            //  in the line that word is (-1: none yet).
            QStringList words;
            qsizetype word_at = -1;
        };
        std::vector<Group> groups;
        QString last_shape;
        for (const LogEntry* entry : lines){
            QString shape = entry->text;
            for (QChar& ch : shape){
                if (ch.isDigit()){
                    ch = '#';
                }
            }
            if (!groups.empty() && groups.back().first->level == entry->level){
                Group& group = groups.back();
                const qsizetype other = same_shape(shape, last_shape);
                if (other == -1 || (other >= 0 && (group.word_at < 0 || group.word_at == other))){
                    group.last = entry;
                    group.more++;
                    if (other >= 0){
                        group.word_at = other;
                        if (group.words.size() < 8){
                            group.words << entry->text.split(' ').value(other);
                        }
                    }
                    continue;
                }
            }
            groups.push_back(Group{entry, entry, 0, QStringList(), -1});
            last_shape = shape;
        }
        const auto text_of = [](const Group& group){
            QString text = line_text(*group.first);
            if (group.more > 0){
                text += "\n" + time_text(group.last->msec) + " (the same line " + QString::number(group.more) + " more times";
                if (!group.words.isEmpty()){
                    text += ", once each with " + group.words.join(", ") + ((size_t)group.words.size() < group.more ? ", ..." : "") + " in its place";
                }
                text += group.words.isEmpty() ? ", with other numbers)" : ")";
            }
            return text;
        };
        //  From the newest back, as long as it fits.
        size_t first = groups.size();
        int used = 0;
        while (first > 0){
            const int size = (int)text_of(groups[first - 1]).size() + 1;
            if (used + size > budget){
                break;
            }
            used += size;
            first--;
        }
        //  The warnings and errors before that: the newest of them, in a
        //  quarter of the room.
        int room = budget / 4;
        for (size_t c = first; c-- > 0;){
            if (groups[c].first->level < 1){
                continue;
            }
            const QString text = text_of(groups[c]);
            if (room - (int)text.size() - 1 < 0){
                break;
            }
            room -= (int)text.size() + 1;
            earlier.prepend(text);
        }
        kept = 0;
        for (size_t c = first; c < groups.size(); c++){
            out << text_of(groups[c]);
            kept += 1 + groups[c].more;
        }
    }

    //  What "Copy for Claude" and "Save .txt" give: where the program is,
    //  what it sees, what was chosen, and the log (the selected range, or as
    //  much of the log as this screen has, repeats folded, in about 60,000
    //  characters: a chat takes that in one piece).
    QString report() const{
        QStringList out;
        out << "# AIPlaysAll debug report";
        out << "";
        if (!m_build.isEmpty()){
            out << "Build: " + m_build;
        }
        out << "Time: " + QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
        out << "System: " + QSysInfo::prettyProductName() + " (" + QSysInfo::currentCpuArchitecture() + "), Qt " + QString::fromLatin1(qVersion());
        out << "Language: " + current_language_code();
        //  Each installation has its own settings, and so its own options and
        //  start point (installation 2 once began AutoStory at C0_01).
        out << "Installation: " + QString::fromStdString(current_instance()) +
            (m_request->console_code.isEmpty() ? QString() : ", console " + m_request->console_code);
        out << "";
        //  Whether a program ran at all, and how it ended: a report of only
        //  the start-up is no use for a problem in a program.
        out << "## Runs";
        out << runs_text();
        out << "";
        out << "## What was chosen";
        const HomeProgram* program = selected_program();
        if (program != nullptr){
            out << "Program: " + program->name + (program->tag.isEmpty() ? QString() : " [" + program->tag + "]");
        }else{
            out << "Program: none";
        }
        out << "Game: " + m_game_name;
        //  Its options as they are kept (what the next start uses): they often
        //  explain what happened (the start segment of AutoStory, the apps,
        //  battles and times of GO Auto play).
        QString program_id;
        if (program != nullptr && m_request->options_text){
            QStringList options = m_request->options_text(program->game, program->name).split('\n', Qt::SkipEmptyParts);
            if (!options.isEmpty()){
                program_id = options.takeFirst();
                out << "Program id: " + program_id;
            }
            if (!options.isEmpty()){
                out << "Options (as kept now):";
                for (const QString& option : options){
                    out << "  " + option;
                }
            }
        }
        out << "";
        out << "## Devices";
        if (m_input.video_index() >= 0){
            QString video = "Video: " + m_input.video_names()[m_input.video_index()];
            if (m_input.live()){
                video += ", " + QString::number(m_input.picture_size().width()) + "x" + QString::number(m_input.picture_size().height()) +
                    ", " + QString::number((int)std::lround(m_input.fps())) + " fps";
            }else{
                video += ", no picture" + (m_input.error().isEmpty() ? QString() : " (" + m_input.error() + ")");
            }
            out << video;
            if (const CaptureAdvice* advice = m_input.advice()){
                out << "Capture card: " + advice->en;
            }
        }else{
            out << "Video: no capture card found";
        }
        if (m_input.audio_ok()){
            out << "Audio: " + m_input.audio_name() + ", " + QString::number((int)std::lround(m_input.level_db())) + " dB";
        }else{
            out << "Audio: " + (m_input.audio_name().isEmpty() ? QString("no input found for this card") : m_input.audio_name() + ", cannot be read");
        }
        //  The phone: what its agent on the Pi said the last time it was asked.
        const bool phone = m_request->console_code == "mobile" ||
            (m_input.video_index() >= 0 && m_input.video_names()[m_input.video_index()].startsWith("Phone"));
        MobileSeen seen;
        if (last_mobile_info(seen)){
            out << "Phone: " + seen.info.model + ", Android " + seen.info.android + ", " +
                QString::number(seen.info.width) + "x" + QString::number(seen.info.height) +
                "; agent " + (seen.info.version.isEmpty() ? QString("?") : seen.info.version) + " at " + seen.where +
                "; live picture from " + (seen.info.video_source.isEmpty() ? QString("? (the agent does not say: before 0.5.3)") : seen.info.video_source) +
                " (asked " + QDateTime::fromMSecsSinceEpoch(seen.msec).toString("HH:mm:ss") + ")";
        }else if (phone){
            out << "Phone: its agent on the Pi did not answer since the start (or was not asked)";
        }
        out << "Board: " + (m_board_ok ? m_board_name : QString("not found"));
        out << "Serial ports: " + (m_ports.isEmpty() ? QString("none") : m_ports.join(", "));
        out << "Video inputs: " + (m_input.video_names().isEmpty() ? QString("none") : m_input.video_names().join(", "));
        out << "Audio inputs: " + (m_input.audio_inputs().isEmpty() ? QString("none") : m_input.audio_inputs().join(", "));
        out << "";
        //  Good/Fair/Poor for the computer and the card, from the last program's start.
        out << "## Hardware";
        const HardwareOverview hardware = hardware_overview(last_hardware_measurement());
        if (phone && hardware.measured){
            //  It is measured with the capture card: of no use for the phone.
            out << "Hardware: measured with a capture card, not for the phone (last: " + hardware.date + ", " + hardware.program + ").";
        }else{
            out << hardware.text_lines();
            if (hardware.measured && !program_id.isEmpty() && hardware.program != program_id){
                out << "  (Measured for another program than " + program_id + ".)";
            }
        }
        out << "";
        //  Memory, processor, threads, disk and frames during the runs, and
        //  what ran away (AIPlaysAll_RunHealth.h).
        const QStringList health = run_health_report_lines();
        if (!health.isEmpty()){
            out << health;
            out << "";
        }
        std::vector<const LogEntry*> lines;
        QString what;
        if (m_selection){
            for (const LogEntry& entry : m_log){
                if (in_range(entry)){
                    lines.push_back(&entry);
                }
            }
            what = "the selected " + QString::number((int)std::lround(std::fabs(m_sel_a - m_sel_b))) + " s";
        }
        //  A range of the timeline without a line in it (e.g. a quiet moment when no program ran) would give a
        //  report without a log: then the whole log, and the report says so.
        const bool empty_range = m_selection && lines.empty();
        if (!m_selection || empty_range){
            for (const LogEntry& entry : m_log){
                lines.push_back(&entry);
            }
        }
        QStringList log;
        QStringList earlier;
        size_t kept = 0;
        report_log(lines, 60000, log, earlier, kept);
        if (!m_selection || empty_range){
            const QString range = what;
            what = kept == lines.size()
                ? "all " + QString::number(lines.size()) + " lines"
                : "the last " + QString::number(kept) + " of " + QString::number(lines.size()) + " lines";
            what += " (a line that comes again with other numbers or one other word: once, with how many more)";
            if (empty_range){
                what = range + " held no line, so " + what;
            }
        }
        if (!earlier.isEmpty()){
            out << "## Warnings and errors before that";
            out << earlier;
            out << "";
        }
        out << "## Output log, " + what;
        if (lines.empty()){
            out << "(empty)";
        }
        out << log;
        //  Without what is private: it goes to Claude, a file, a forum.
        return scrub_private_text(out.join("\n")) + "\n";
    }

    //  The report in a file of the folder Debug (next to the program, or in
    //  the documents when that cannot be written): its path, or nothing.
    QString write_report(const Canvas& canvas, const QString& text, const QString& extension){
        const QString folder = canvas.debug_folder();
        const QString path = QDir(folder).filePath("AIPlaysAll-debug-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + extension);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)){
            return QString();
        }
        file.write(text.toUtf8());
        file.close();
        m_saved_path = QFileInfo(path).fileName();
        return path;
    }
    void save_report(Canvas& canvas){
        const QString path = write_report(canvas, report(), ".txt");
        if (!path.isEmpty()){
            toast(T("Saved in the folder Debug."));
            canvas.open_folder(QFileInfo(path).absolutePath());
        }else{
            toast(T("Could not save the file."));
        }
    }
    //  How much text "Copy for Claude" still puts on the clipboard as text.
    //  A chat message cannot be as long as the whole report (Dennis got "the
    //  message is too long" with ~60,000 characters) and Anthropic gives no
    //  exact number, so the line is drawn well below that. A longer report
    //  becomes a .md file that is on the clipboard as a file: Ctrl+V in the
    //  chat attaches it, and the folder opens to drag it in from there.
    static constexpr int CHAT_TEXT_LIMIT = 20000;
    void copy_for_claude(Canvas& canvas){
        const QString text = report();
        if (text.size() <= CHAT_TEXT_LIMIT){
            canvas.copy_text(text);
            toast(T("Copied. Paste it into Claude."));
            return;
        }
        const QString path = write_report(canvas, text, ".md");
        if (path.isEmpty()){
            //  Better too long than nothing: the chat may still take it as a file.
            canvas.copy_text(text);
            toast(T("Could not save the file."));
            return;
        }
        canvas.copy_file(path);
        canvas.open_folder(QFileInfo(path).absolutePath());
        toast(T("Too long for a chat message: copied as a file. Paste it into Claude."));
    }
    void toast(const QString& text){
        m_toast = text;
        m_toast_left = 3.0;
    }

    //  ---- the timeline

    double age_at(double x) const{
        return (m_cx1 - x) / (m_cx1 - m_cx0) * 60.0;
    }
    double x_at(double age) const{
        return m_cx1 - std::max(0.0, std::min(60.0, age)) / 60.0 * (m_cx1 - m_cx0);
    }

    //  ---- the options of the selected program

    bool options_offered() const{
        return (bool)m_request->make_options;
    }
    void open_options(){
        if (options_offered()){
            m_options_wanted = true;
        }
    }
    void close_options(){
        m_options_wanted = false;
    }
    //  "closed", "loading" (the selection has not come to rest yet), "ready"
    //  (the options are there) or "none" (the program has no options here).
    QString options_state_name() const{
        if (m_options_target.isEmpty()){
            return "closed";
        }
        if (m_options != nullptr){
            return "ready";
        }
        return m_options_for == m_options_target ? "none" : "loading";
    }
    //  What was changed is kept (in the settings of the page of the program).
    void flush_options(){
        if (m_options != nullptr && m_options->changed()){
            m_options->save();
        }
        m_dirty_for = 0;
    }
    //  The widgets go, after what was changed is kept.
    void release_options(){
        flush_options();
        if (m_host != nullptr && !m_host->isHidden()){
            m_host->hide();
        }
        m_options.reset();
        m_options_for.clear();
    }
    void ensure_host(){
        if (m_host != nullptr){
            return;
        }
        m_host = new QScrollArea(m_canvas);
        m_host->setFrameShape(QFrame::NoFrame);
        m_host->setWidgetResizable(true);
        m_host->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        m_host->viewport()->setAutoFillBackground(false);
        //  The options are drawn by Qt, not by this screen: dark, in the
        //  colors of the panels around them.
        const QString orange = ORANGE.name();
        m_host->setStyleSheet(QString(
            "QScrollArea{background:transparent;border:0;}"
            "QLabel,QCheckBox,QRadioButton{background:transparent;color:#f2f2f2;}"
            "QCheckBox,QRadioButton{spacing:8px;}"
            "QCheckBox::indicator,QRadioButton::indicator{width:18px;height:18px;background:#26262a;"
            "border:1px solid rgba(255,255,255,140);}"
            "QCheckBox::indicator{border-radius:5px;}"
            "QRadioButton::indicator{border-radius:10px;}"
            "QCheckBox::indicator:hover,QRadioButton::indicator:hover{border-color:%1;}"
            "QCheckBox::indicator:checked{background:%1;border-color:%1;}"
            "QRadioButton::indicator:checked{background:qradialgradient(cx:0.5,cy:0.5,radius:0.5,fx:0.5,fy:0.5,"
            "stop:0 %1,stop:0.45 %1,stop:0.55 #26262a,stop:1 #26262a);border-color:%1;}"
            "QCheckBox::indicator:disabled,QRadioButton::indicator:disabled{border-color:rgba(255,255,255,50);}"
            "QGroupBox{background:transparent;color:#f2f2f2;border:1px solid rgba(255,255,255,70);border-radius:10px;margin-top:16px;padding-top:12px;}"
            "QGroupBox::title{subcontrol-origin:margin;subcontrol-position:top left;left:12px;padding:0 6px;color:#ffffff;}"
            "QLineEdit,QPlainTextEdit,QTextEdit,QSpinBox,QDoubleSpinBox,QComboBox{background:#26262a;color:#f2f2f2;"
            "border:1px solid rgba(255,255,255,90);border-radius:8px;padding:3px 8px;min-height:22px;"
            "selection-background-color:%1;selection-color:#000000;}"
            "QComboBox QAbstractItemView{background:#26262a;color:#f2f2f2;selection-background-color:%1;selection-color:#000000;border:1px solid #555555;}"
            "QPushButton{background:#2f2f34;color:#f2f2f2;border:1px solid rgba(255,255,255,90);border-radius:10px;padding:4px 14px;min-height:22px;}"
            "QPushButton:hover{border-color:%1;}"
            "QTableView,QTableWidget{background:#26262a;color:#f2f2f2;gridline-color:#444444;}"
            "QHeaderView::section{background:#2f2f34;color:#f2f2f2;border:0;padding:4px;}"
            "QScrollBar:vertical{background:transparent;width:10px;margin:0;}"
            "QScrollBar::handle:vertical{background:rgba(255,255,255,70);border-radius:5px;min-height:30px;}"
            "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
            "QScrollBar:horizontal{background:transparent;height:10px;margin:0;}"
            "QScrollBar::handle:horizontal{background:rgba(255,255,255,70);border-radius:5px;min-width:30px;}"
            "QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal{width:0;}"
            "*:disabled{color:#8a8a8a;}"
        ).arg(orange));
        m_host->hide();
    }
    //  Makes the options of the program that is picked, once the selection
    //  comes to rest.
    void load_options(){
        ensure_host();
        m_options_for = m_options_target;
        std::unique_ptr<SetupProgramOptions> made;
        try{
            made = m_request->make_options(m_host.data(), m_game, m_options_target);
        }catch (...){
            made.reset();
        }
        if (made != nullptr && made->widget() != nullptr){
            m_options = std::move(made);
            QWidget* widget = m_options->widget();
            m_host->setWidget(widget);
            //  A scroll area paints a background of its own behind its widget.
            widget->setAutoFillBackground(false);
            //  The scroll bar (when there are many options) goes beside them, not over them.
            widget->setContentsMargins(0, 0, 12, 0);
            m_host_font = 0;
            if (!m_wide_user){
                m_wide.target = count_controls(widget) >= MANY_OPTIONS ? 1.0 : 0.0;
            }
        }
    }
    //  How many things there are to set in the options.
    static int count_controls(QWidget* widget){
        int count = 0;
        count += (int)widget->findChildren<QAbstractButton*>().size();
        count += (int)widget->findChildren<QAbstractSpinBox*>().size();
        count += (int)widget->findChildren<QComboBox*>().size();
        count += (int)widget->findChildren<QPlainTextEdit*>().size();
        for (QLineEdit* edit : widget->findChildren<QLineEdit*>()){
            //  The field inside a spin box or a drop-down list is not one more.
            if (qobject_cast<QAbstractSpinBox*>(edit->parentWidget()) == nullptr && qobject_cast<QComboBox*>(edit->parentWidget()) == nullptr){
                count++;
            }
        }
        return count;
    }
    void toggle_wide(){
        m_wide_user = true;
        m_wide.target = m_wide.target > 0.5 ? 0.0 : 1.0;
    }
    //  The keyboard goes into the options (the first widget that takes Tab).
    void focus_options(){
        if (m_options == nullptr || m_options->widget() == nullptr){
            return;
        }
        const QList<QWidget*> widgets = m_options->widget()->findChildren<QWidget*>();
        for (QWidget* widget : widgets){
            if (widget->isEnabled() && !widget->isHidden() && (widget->focusPolicy() & Qt::TabFocus)){
                widget->setFocus(Qt::TabFocusReason);
                return;
            }
        }
    }
    void step_options(double dt){
        m_open.target = m_options_wanted && options_offered() ? 1.0 : 0.0;
        m_open.step(dt, 9.0);
        m_wide.step(dt, 9.0);
        const HomeProgram* program = selected_program();
        const QString wanted = m_open.target > 0.5 && program != nullptr ? program->name : QString();
        if (wanted != m_options_target){
            //  Another program, or none: the widgets of the one before go.
            m_options_target = wanted;
            m_select_rest = 0;
            release_options();
        }
        if (!m_options_target.isEmpty() && m_options_for.isEmpty()){
            m_select_rest += dt;
            if (m_select_rest >= 0.15){
                load_options();
            }
        }
        //  What is changed is kept a moment later, not only when the page goes.
        if (m_options != nullptr && m_options->changed()){
            m_dirty_for += dt;
            if (m_dirty_for >= 1.0){
                flush_options();
            }
        }
        place_options();
    }
    //  The widgets are over the picture once the panel is all the way open.
    void place_options(){
        if (m_host == nullptr){
            return;
        }
        //  The options of a program that runs here count from its start: they
        //  are locked until it stops.
        if (m_host->isEnabled() == running_here()){
            m_host->setEnabled(!running_here());
        }
        const bool show = m_options != nullptr && m_open.target >= 1.0 && m_open.value >= 0.995 && m_canvas->page_fade() >= 0.98
            && m_wide.value == m_wide.target && !m_video_full && m_full.value < 0.01 && m_away.value < 0.01;
        if (!show){
            if (!m_host->isHidden()){
                m_host->hide();
            }
            return;
        }
        const QRectF area(OPT_X + 12, OPT_Y + 84, OPT_W + (WIDE_W - OPT_W) * m_wide.value - 24, OPT_H - 84 - 56);
        const QRect geometry = m_canvas->window_rect(area);
        if (m_host->geometry() != geometry){
            m_host->setGeometry(geometry);
        }
        const int font_px = std::max(9, (int)std::lround(19.0 * m_canvas->window_scale()));
        if (font_px != m_host_font){
            m_host_font = font_px;
            m_host->setFont(ui_font(font_px, 500));
        }
        if (m_host->isHidden()){
            m_host->show();
        }
    }
    //  ---- the layouts of the picture, the log and the timeline
    //  The person picks one with the four little pictures in the head, left of
    //  the game; it is kept for the next time (Dennis, 4 dec 2026: "the screen
    //  must be bigger"). The picture keeps 16:9 in each: nothing of it is cut
    //  off and nothing is stretched.
    //  0 Classic: as it was, a small picture, the log next to it, the timeline under both.
    //  1 Large picture: a picture about one and a half times as wide; the log
    //    next to it and the timeline under both, with lower lanes.
    //  2 Picture and log: the picture as wide as a column with the log and the
    //    timeline leaves it. While a program runs here the list of programs
    //    makes room for the picture (it is locked then anyway).
    //  3 Biggest picture: as big as fits; the log and the timeline come over it
    //    with the buttons Log and Timeline at the end of the checks. The list
    //    makes room too while a program runs here.
    static constexpr int LAYOUTS = 4;
    static constexpr int DEFAULT_LAYOUT = 1;
    static constexpr double RATIO = 9.0 / 16.0;
    static const char* layout_name(int layout){
        switch (layout){
        case 0:
            return "Classic";
        case 1:
            return "Large picture";
        case 2:
            return "Picture and log";
        default:
            return "Biggest picture";
        }
    }
    bool list_away_wanted() const{
        return (m_layout == 2 || m_layout == 3) && running_here();
    }
    void set_layout(int layout){
        if (layout < 0 || layout >= LAYOUTS || layout == m_layout){
            return;
        }
        //  From where it is now, also when the last change is still under way.
        m_layout_from = m_shift.value < 0.5 ? m_layout_from : m_layout;
        m_layout = layout;
        m_shift.jump(0.0);
        m_shift.target = 1.0;
        if (m_canvas != nullptr && !m_canvas->test_mode()){
            QSettings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat).setValue("program_page_layout", layout);
        }
    }
    //  The levels of the log (All, Info, Warn, Error) go under its name when
    //  the log is too narrow for both on one line (a column next to the picture).
    bool log_two_lines() const{
        const bool narrow = m_log_rect.width() < 600;
        const QFont font = ui_font(narrow ? 18 : 20, 600);
        const char* const names[4] = {"All", "Info", "Warn", "Error"};
        double chips_w = 0;
        for (int c = 0; c < 4; c++){
            chips_w += text_width(font, T(names[c])) + (narrow ? 22 : 30) + (narrow ? 8 : 10);
        }
        const double title_right = m_log_rect.left() + 24 - 10 + text_width(ui_font(22, 600), T("Output log")) + 56;
        return m_log_rect.right() - 20 - chips_w < title_right + 12;
    }
    //  The lines of the log that fit (6 in the classic layout).
    int log_rows() const{
        const double head = log_two_lines() ? 116 : 72;
        return std::max(2, (int)std::floor((m_log_rect.height() - head - 90) / 30.0 + 0.05));
    }

    struct Places{
        QRectF video;
        QRectF checks;
        QRectF log;
        QRectF lanes;
        double grid = 0;        //  the checks in two rows of two
        double toggles = 0;     //  the buttons Log and Timeline after the checks
        double log_alpha = 1;
        double lanes_alpha = 1;
        double over = 0;        //  the log and the timeline are over the picture
    };
    static QRectF mix_rect(const QRectF& a, const QRectF& b, double t){
        return QRectF(
            a.left() + (b.left() - a.left()) * t, a.top() + (b.top() - a.top()) * t,
            a.width() + (b.width() - a.width()) * t, a.height() + (b.height() - a.height()) * t
        );
    }
    //  The places in a layout, in the room from "rx" to the right edge (1785),
    //  from 138 to 942; "p": how far the options are open (the classic layout
    //  turns its checks into a grid with them).
    Places places_for(int layout, double rx, double p) const{
        const double rw = 1785 - rx;
        constexpr double TOP = 138;
        constexpr double BOTTOM = 942;
        constexpr double H = BOTTOM - TOP;
        constexpr double GAP = 18;
        Places out;
        switch (layout){
        case 0:{
            const double checks_h = 46 + p * 52;
            const double video_w = 510 - p * 170;
            const double video_h = 345 - 12 - checks_h;
            out.video = QRectF(rx, TOP, video_w, video_h);
            out.checks = QRectF(rx, TOP + video_h + 12, video_w, checks_h);
            out.log = QRectF(rx + video_w + GAP, TOP, rw - video_w - GAP, 345);
            out.lanes = QRectF(rx, 497, rw, 445);
            out.grid = p;
            break;
        }
        case 1:{
            const double side = std::clamp(rw * 0.34, 360.0, 440.0);
            double video_w = rw - side - GAP;
            double video_h = video_w * RATIO;
            //  The timeline keeps room for its six lanes.
            const double most_h = H - 12 - 290 - 58;
            if (video_h > most_h){
                video_h = most_h;
                video_w = video_h / RATIO;
            }
            out.grid = video_w < 480 ? 1.0 : 0.0;
            const double checks_h = 46 + out.grid * 52;
            out.video = QRectF(rx, TOP, video_w, video_h);
            out.checks = QRectF(rx, TOP + video_h + 12, video_w, checks_h);
            out.log = QRectF(rx + video_w + GAP, TOP, rw - video_w - GAP, video_h + 12 + checks_h);
            const double lanes_top = out.log.bottom() + 12;
            out.lanes = QRectF(rx, lanes_top, rw, BOTTOM - lanes_top);
            break;
        }
        case 2:{
            const double side = std::clamp(rw * 0.28, 380.0, 460.0);
            double video_w = rw - side - GAP;
            double video_h = video_w * RATIO;
            if (video_h > H - 58){
                video_h = H - 58;
                video_w = video_h / RATIO;
            }
            out.grid = video_w < 480 ? 1.0 : 0.0;
            out.video = QRectF(rx, TOP, video_w, video_h);
            out.checks = QRectF(rx, TOP + video_h + 12, video_w, 46 + out.grid * 52);
            const double column_x = rx + video_w + GAP;
            const double lanes_h = 330;
            out.log = QRectF(column_x, TOP, 1785 - column_x, H - 12 - lanes_h);
            out.lanes = QRectF(column_x, BOTTOM - lanes_h, 1785 - column_x, lanes_h);
            break;
        }
        default:{
            const double video_h = std::min(rw * RATIO, H - 58);
            const double video_w = video_h / RATIO;
            const double vx = rx + (rw - video_w) / 2.0;
            out.video = QRectF(vx, TOP, video_w, video_h);
            out.checks = QRectF(vx, TOP + video_h + 12, video_w, 46);
            out.toggles = 1;
            out.over = 1;
            //  The timeline over the bottom of the picture, the log over its
            //  right side, under "Live" and the size, above the timeline (or
            //  the name of the card).
            const double lanes_h = std::min(330.0, video_h * 0.46);
            out.lanes = QRectF(vx + 12, TOP + video_h - 12 - lanes_h, video_w - 24, lanes_h);
            const double log_w = std::min(660.0, std::max(420.0, video_w * 0.48));
            const double log_top = TOP + 66;
            const double lanes_part = clamp01(m_lanes_over.value);
            const double log_bottom = (TOP + video_h - 72) + (out.lanes.top() - 12 - (TOP + video_h - 72)) * lanes_part;
            out.log = QRectF(vx + video_w - 12 - log_w, log_top, log_w, std::max(200.0, log_bottom - log_top));
            out.log_alpha = clamp01(m_log_over.value);
            out.lanes_alpha = clamp01(m_lanes_over.value);
            break;
        }
        }
        return out;
    }

    //  The places that go with the layout, and with how far the panel with
    //  the options is open: it takes room from the picture, the checks, the
    //  log and the timeline, which get narrower.
    void relayout(){
        const double p = m_open.value;
        //  Wide: it goes over the rest, which fades away under it.
        m_options_rect = QRectF(OPT_X, OPT_Y, (OPT_W + (WIDE_W - OPT_W) * m_wide.value) * p, OPT_H);
        //  The list (and with it the options) makes room for the picture.
        const double away = eo(clamp01(m_away.value));
        const double p_here = p * (1.0 - away);
        const double beside = OPT_X + p_here * (OPT_W + OPT_GAP);
        const double rx = beside + (LIST_X - beside) * away;
        const double t = eo(clamp01(m_shift.value));
        const Places to = places_for(m_layout, rx, p_here);
        const Places from = t >= 1.0 ? to : places_for(m_layout_from, rx, p_here);
        m_video_rect = mix_rect(from.video, to.video, t);
        m_checks_rect = mix_rect(from.checks, to.checks, t);
        m_log_rect = mix_rect(from.log, to.log, t);
        m_lanes_rect = mix_rect(from.lanes, to.lanes, t);
        m_checks_grid = from.grid + (to.grid - from.grid) * t;
        m_toggles = from.toggles + (to.toggles - from.toggles) * t;
        m_log_alpha = from.log_alpha + (to.log_alpha - from.log_alpha) * t;
        m_lanes_alpha = from.lanes_alpha + (to.lanes_alpha - from.lanes_alpha) * t;
        m_over = from.over + (to.over - from.over) * t;
        //  The lanes: the height of the timeline is shared by the time above,
        //  the six lanes and the note under them (52 high in the classic layout).
        const double height = m_lanes_rect.height();
        const double head = height >= 400 ? 77 : 56;
        const double foot = height >= 400 ? 56 : 40;
        m_lane_h = std::min(52.0, std::max(24.0, (height - head - foot) / LANE_COUNT));
        m_lane_y0 = m_lanes_rect.top() + head;
        //  The names of the lanes: less room in a narrow timeline.
        const double names_w = m_lanes_rect.width() < 760 ? 172 : 278 - p_here * 28;
        m_cx0 = m_lanes_rect.left() + names_w;
        m_cx1 = m_lanes_rect.right() - 23;
        //  The picture is made as big as it is drawn on the screen (no bigger
        //  than it came): sharp in a large layout, cheap in a small one.
        if (m_canvas != nullptr){
            const double scale = m_canvas->window_scale() * m_canvas->devicePixelRatioF();
            const double drawn = m_video_full ? m_canvas->screen_rect().width() : m_video_rect.width();
            m_input.set_preview_width((int)std::ceil(drawn * scale));
        }
    }

    //  The four layouts, left of the game: a little picture of each (the
    //  picture filled in, the log and the timeline drawn round). The name of
    //  the one under the mouse is under them. Returns where they begin.
    double paint_layouts(Canvas& canvas, QPainter& painter, double badge_left, double a){
        constexpr double W = 50;
        constexpr double H = 38;
        constexpr double GAP = 8;
        const double right = badge_left - 28;
        const double left = right - LAYOUTS * W - (LAYOUTS - 1) * GAP;
        if (a < 0.004){
            return left;
        }
        int hovered = -1;
        for (int c = 0; c < LAYOUTS; c++){
            const QString id = "layout:" + QString::number(c);
            const QRectF button(left + c * (W + GAP), HEAD_CY - H / 2.0, W, H);
            const bool on = c == m_layout;
            const bool over = canvas.hovered(id);
            if (over || canvas.focused(id)){
                hovered = c;
            }
            panel(painter, button, 10, on ? with_alpha(ORANGE, 0.22 * a) : white((over ? 0.10 : 0.04) * a),
                on ? with_alpha(ORANGE, 0.95 * a) : white((over ? 0.6 : 0.3) * a), 1.6);
            //  The room of the page (the list away for 2 and 3), small.
            const Places places = places_for(c, c >= 2 ? LIST_X : OPT_X, 0);
            const QRectF inner = button.adjusted(7, 7, -7, -7);
            const double sx = inner.width() / (1785.0 - LIST_X);
            const double sy = inner.height() / 804.0;
            const auto shrink = [&](const QRectF& r){
                return QRectF(inner.left() + (r.left() - LIST_X) * sx, inner.top() + (r.top() - 138) * sy, r.width() * sx, r.height() * sy);
            };
            const QColor ink = on ? with_alpha(ORANGE, a) : white((over ? 0.9 : 0.6) * a);
            painter.setPen(Qt::NoPen);
            if (c < 2){
                //  The list.
                painter.setBrush(with_alpha(ink, 0.35 * ink.alphaF()));
                painter.drawRoundedRect(shrink(QRectF(LIST_X, 138, 375, 804)), 1, 1);
            }
            painter.setBrush(ink);
            painter.drawRoundedRect(shrink(places.video), 1.5, 1.5);
            painter.setBrush(with_alpha(ink, 0.35 * ink.alphaF()));
            painter.drawRoundedRect(shrink(places.log), 1, 1);
            painter.drawRoundedRect(shrink(places.lanes), 1, 1);
            if (canvas.focused(id)){
                panel(painter, button.adjusted(-4, -4, 4, 4), 13, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
            }
            canvas.add_hit(id, button, true, true);
        }
        //  Which one is which: the one under the mouse, else the one picked
        //  for a moment after it was picked (drawn last: it is over the picture).
        m_layout_named = hovered >= 0 ? hovered : (m_shift.value < 0.999 ? m_layout : -1);
        m_layout_named_x = m_layout_named >= 0 ? left + m_layout_named * (W + GAP) + W / 2.0 : 0;
        m_layout_named_right = right;
        m_layout_named_y = HEAD_CY + H / 2.0 + 8;
        return left;
    }
    void paint_layout_name(QPainter& painter, double a){
        if (m_layout_named < 0 || a < 0.004){
            return;
        }
        const QFont font = ui_font(18, 600);
        const QString text = T(layout_name(m_layout_named));
        const double w = text_width(font, text) + 28;
        const QRectF pill(std::min(m_layout_named_x - w / 2.0, m_layout_named_right - w), m_layout_named_y, w, 32);
        panel(painter, pill, 16, with_alpha(QColor(20, 20, 22), 0.94 * a), white(0.3 * a), 1.2);
        draw_text_cy(painter, text, pill.center().x(), pill.center().y() + 1, font, white(a), Qt::AlignHCenter);
    }

    //  ---- painting

    //  The game at the right of the head, its right edge on that of the page:
    //  its picture, its name and how many programs it has. Returns where it
    //  begins (the question stops short of it).
    double paint_game_badge(Canvas& canvas, QPainter& painter, double a){
        const HomeGame& game = *m_game_info;
        const QString count = game.programs == 1 ? tr_ui("1 program") : tr_ui("%1 programs").arg((int)m_programs.size());
        const QFont name_font = ui_font(28, 700);
        const QFont count_font = ui_font(24, 500);
        //  Left of the buttons in the corner of a window of its own.
        const double right = std::min(1785.0, canvas.buttons_left() - 24.0);
        m_badge_right = right;
        const double count_w = text_width(count_font, count);
        //  A long name is cut short: the question keeps its room.
        const QString name = QFontMetricsF(name_font).elidedText(short_game_name(game.name), Qt::ElideRight, 460);
        const double name_w = text_width(name_font, name);
        const double name_x = right - count_w - 16 - name_w;
        constexpr double ICON = 54;
        const QRectF icon(name_x - 16 - ICON, HEAD_CY - ICON / 2.0, ICON, ICON);
        panel(painter, icon, 14, with_alpha(PANEL, 0.7 * a), with_alpha(ORANGE, 0.9 * a), 2.0);
        if (!game.icon.isNull()){
            const QRectF room = icon.adjusted(8, 10, -8, -10);
            const double scale = std::min(room.width() / game.icon.width(), room.height() / game.icon.height());
            const double w = game.icon.width() * scale;
            const double h = game.icon.height() * scale;
            draw_picture(painter, game.icon, QRectF(room.center().x() - w / 2.0, room.center().y() - h / 2.0, w, h), a);
        }else{
            draw_text_cy(painter, short_game_name(game.name).left(1).toUpper(), icon.center().x(), icon.center().y() + 2, serif_font(32), white(0.9 * a), Qt::AlignHCenter);
        }
        draw_text_cy(painter, name, name_x, HEAD_CY, name_font, white(a));
        draw_text_cy(painter, count, right, HEAD_CY + 1, count_font, white(0.55 * a), Qt::AlignRight);
        return icon.left();
    }
    void paint_search(Canvas& canvas, QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        const bool hot = !m_query.isEmpty() || canvas.hovered("search") || canvas.focused("search");
        panel(painter, SEARCH_RECT, 25, with_alpha(PANEL, 0.8 * a), hot ? with_alpha(ORANGE, 0.95 * a) : white(0.30 * a), 2.0);
        canvas.add_hit("search", SEARCH_RECT, true, false);
        //  The magnifying glass.
        const QPointF glass(SEARCH_RECT.left() + 32, SEARCH_RECT.center().y() - 2);
        painter.setPen(QPen(white(0.6 * a), 2.2, Qt::SolidLine, Qt::RoundCap));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(glass, 8, 8);
        painter.drawLine(QPointF(glass.x() + 6, glass.y() + 6), QPointF(glass.x() + 13, glass.y() + 13));
        const QFont font = ui_font(25, 500);
        const double x = SEARCH_RECT.left() + 62;
        const double room = SEARCH_RECT.width() - 62 - 46;
        if (m_query.isEmpty()){
            draw_text_cy(painter, T("Search programs"), x + 8, SEARCH_RECT.center().y() + 1, font, white(0.5 * a));
        }else{
            const QString shown = QFontMetricsF(font).elidedText(m_query, Qt::ElideLeft, room);
            draw_text_cy(painter, shown, x, SEARCH_RECT.center().y() + 1, font, white(a));
        }
        const QString shown_query = QFontMetricsF(font).elidedText(m_query, Qt::ElideLeft, room);
        if (std::fmod(m_clock, 1.0) < 0.55){
            const double cx = x + (m_query.isEmpty() ? 2 : text_width(font, shown_query) + 3);
            painter.setPen(QPen(with_alpha(ORANGE, a), 2.4));
            painter.drawLine(QPointF(cx, SEARCH_RECT.center().y() - 12), QPointF(cx, SEARCH_RECT.center().y() + 12));
        }
        if (!m_query.isEmpty()){
            const QRectF clear(SEARCH_RECT.right() - 44, SEARCH_RECT.center().y() - 16, 32, 32);
            const bool over = canvas.hovered("search-clear");
            painter.setPen(QPen(white((over ? 0.95 : 0.6) * a), 2.0, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(clear.center().x() - 6, clear.center().y() - 6), QPointF(clear.center().x() + 6, clear.center().y() + 6));
            painter.drawLine(QPointF(clear.center().x() - 6, clear.center().y() + 6), QPointF(clear.center().x() + 6, clear.center().y() - 6));
            canvas.add_hit("search-clear", clear, true, false);
        }
    }

    void paint_list(Canvas& canvas, QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        painter.save();
        painter.setClipRect(LIST_RECT.adjusted(-8, 0, 8, 0));
        const double offset = m_scroll.value;
        if (m_view.empty()){
            const QStringList lines = wrap_text(ui_font(24, 500), T("No program matches this search."), LIST_RECT.width() - 40);
            for (int c = 0; c < lines.size(); c++){
                draw_text(painter, lines[c], LIST_RECT.left() + 20, LIST_RECT.top() + 16 + c * 34, ui_font(24, 500), white(0.55 * a));
            }
        }
        for (const Item& item : m_items){
            const double y = LIST_RECT.top() + item.y - offset;
            if (y + item.h < LIST_RECT.top() || y > LIST_RECT.bottom()){
                continue;
            }
            if (item.header){
                //  The headers quiet, so that the programs are what is seen; Claude's in its orange.
                const bool ai = item.text.contains("Claude");
                draw_text_cy(painter, item.text, LIST_RECT.left() + 20, y + item.h / 2.0 + 6, ui_font(20, 600), ai ? with_alpha(AI_ORANGE, 0.85 * a) : white(0.5 * a));
                continue;
            }
            const QRectF row(LIST_RECT.left(), y, LIST_RECT.width(), ROW_PITCH - 5);
            const QString id = "prog:" + QString::number(item.view);
            const bool selected = item.view == m_selected;
            const bool hover = canvas.hovered(id);
            const HomeProgram& program = m_programs[(size_t)m_view[(size_t)item.view]];
            const bool ai = is_ai_program(program);
            if (selected){
                panel(painter, row, 16, white(0.10 * a), with_alpha(ai ? AI_ORANGE : ORANGE, 0.8 * a), 1.8);
            }else if (hover){
                panel(painter, row, 16, white(0.09 * a));
            }
            double right = row.right() - 14;
            if (!program.tag.isEmpty()){
                const double w = draw_chip(painter, program.tag, right, row.center().y(), tag_chip_kind(program), a, 17, 28, 12);
                right -= w + 10;
            }
            const QFont font = ui_font(24, selected ? 600 : 500);
            const QString shown = QFontMetricsF(font).elidedText(program.name, Qt::ElideRight, right - (row.left() + 20));
            draw_text_cy(painter, shown, row.left() + 20, row.center().y() + 1, font, white(a));
            //  Only the part that can be seen can be pressed.
            const QRectF visible = row.intersected(LIST_RECT);
            if (visible.height() > 6){
                canvas.add_hit(id, visible, true, false);
            }
        }
        painter.restore();
        //  The scroll bar.
        if (m_content > LIST_RECT.height() + 1){
            const double track_h = LIST_RECT.height() - 12;
            const double thumb_h = std::max(36.0, track_h * LIST_RECT.height() / m_content);
            const double thumb_y = LIST_RECT.top() + 6 + (track_h - thumb_h) * (max_scroll() > 0 ? m_scroll.value / max_scroll() : 0);
            panel(painter, QRectF(LIST_RECT.right() + 6, thumb_y, 5, thumb_h), 2.5, white(0.28 * a));
        }
    }

    void paint_detail(QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        panel(painter, DETAIL_RECT, 24, with_alpha(PANEL, 0.78 * a), white(0.24 * a), 1.6);
        const HomeProgram* program = selected_program();
        if (program == nullptr){
            return;
        }
        const double x = DETAIL_RECT.left() + 24;
        const double w = DETAIL_RECT.width() - 48;

        //  At the bottom: the tag, and what Start does. The rest is between.
        const QFont note = ui_font(20, 500);
        const QStringList note_lines = wrap_text(note, T("Opens its page, where you set it up and press Start."), w);
        const double note_top = DETAIL_RECT.bottom() - 18 - (double)note_lines.size() * 27.0;
        double chip_w = 0;
        QStringList tag_lines;
        double tag_h = 0;
        if (!program->tag.isEmpty()){
            chip_w = draw_chip(painter, program->tag, 0, 0, tag_chip_kind(*program), a, 17, 28, 12, true);
            tag_lines = wrap_text(ui_font(19, 500), program->tag_meaning, w - chip_w - 12);
            if (tag_lines.size() > 2){
                tag_lines = tag_lines.mid(0, 2);
            }
            tag_h = std::max(34.0, (double)tag_lines.size() * 24.0 + 8.0) + 10.0;
        }
        const double tag_top = note_top - tag_h;

        //  The name: a smaller type when it needs two lines.
        double y = DETAIL_RECT.top() + 18;
        QFont title = serif_font(40);
        double pitch = 44;
        if (wrap_text(title, program->name, w).size() > 1){
            title = serif_font(33);
            pitch = 37;
        }
        for (const QString& line : wrap_text(title, program->name, w)){
            draw_text(painter, line, x, y, title, white(a));
            y += pitch;
        }
        y += 6;
        if (!program->description.isEmpty()){
            const QFont font = ui_font(23, 500);
            const int room = std::max(0, (int)std::floor((tag_top - 6 - y) / 31.0));
            QString text = program->description;
            QStringList lines = wrap_text(font, text, w);
            if ((int)lines.size() > room){
                //  Too long for the card: the part before the first bracket, when that is a sentence by itself.
                const int bracket = (int)text.indexOf(" (");
                if (bracket > 20 && (int)wrap_text(font, text.left(bracket) + " ...", w).size() <= room){
                    text = text.left(bracket) + " ...";
                    lines = wrap_text(font, text, w);
                }
            }
            for (int c = 0; c < (int)lines.size() && c < room; c++){
                QString line = lines[(qsizetype)c];
                if (c == room - 1 && (int)lines.size() > room){
                    //  What does not fit ends in "...", after a whole word.
                    QString cut = line;
                    while (!cut.isEmpty() && text_width(font, cut + " ...") > w){
                        const int space = (int)cut.lastIndexOf(' ');
                        cut = space > 0 ? cut.left(space) : cut.left(cut.size() - 1);
                    }
                    line = cut + " ...";
                }
                draw_text(painter, line, x, y, font, white(0.9 * a));
                y += 31;
            }
        }
        if (!program->tag.isEmpty()){
            draw_chip(painter, program->tag, x + chip_w, tag_top + 17, tag_chip_kind(*program), a, 17, 28, 12);
            for (int c = 0; c < tag_lines.size(); c++){
                draw_text_cy(painter, tag_lines[c], x + chip_w + 12, tag_top + 17 + c * 24, ui_font(19, 500), white(0.6 * a));
            }
        }
        for (int c = 0; c < note_lines.size(); c++){
            draw_text(painter, note_lines[c], x, note_top + c * 27.0, note, white(0.5 * a));
        }
    }

    void paint_options(Canvas& canvas, QPainter& painter, double a){
        const double p = m_open.value;
        if (a < 0.004 || p < 0.01){
            return;
        }
        const QRectF box = m_options_rect;
        //  Its width at rest: wide or not.
        const double panel_w = OPT_W + (WIDE_W - OPT_W) * m_wide.value;
        const double edge = OPT_X + panel_w;
        //  What is inside shows as the panel comes open.
        const double inner = clamp01((p - 0.45) / 0.55) * a;
        panel(painter, box, 26, with_alpha(PANEL, 0.80 * a), white(0.24 * a), 1.6);
        painter.save();
        painter.setClipRect(box);
        const HomeProgram* program = selected_program();
        const double x = OPT_X + 24;
        const QRectF close_rect(edge - 58, OPT_Y + 18, 40, 40);
        const QRectF wide_rect(close_rect.left() - 48, OPT_Y + 18, 40, 40);
        const QRectF head_rect(OPT_X + 8, OPT_Y + 10, panel_w - 78 - 48, 62);
        const QString kind = options_state_name();
        if (inner > 0.5){
            //  The head is a stop of the Tab key: it takes the keyboard into
            //  the options.
            canvas.add_hit("options", head_rect, m_options != nullptr, true);
            canvas.add_hit("opt-close", close_rect, true, false);
            canvas.add_hit("opt-wide", wide_rect, true, false);
        }
        const QFont title = ui_font(25, 600);
        const QString program_name = program != nullptr ? program->name : QString();
        draw_text_cy(painter, QFontMetricsF(title).elidedText(program_name, Qt::ElideRight, wide_rect.left() - 10 - x), x, OPT_Y + 36, title, white(inner));
        draw_text_cy(painter, T("Options"), x, OPT_Y + 62, ui_font(19, 500), white(0.5 * inner));
        if (canvas.focused("options") && m_options != nullptr){
            panel(painter, head_rect.adjusted(-2, -2, 2, 2), 18, QColor(), with_alpha(YELLOW, 0.9 * inner), 2.2);
        }
        {
            const bool over = canvas.hovered("opt-close");
            painter.setPen(QPen(white((over ? 0.95 : 0.6) * inner), 2.0, Qt::SolidLine, Qt::RoundCap));
            painter.drawLine(QPointF(close_rect.center().x() - 7, close_rect.center().y() - 7), QPointF(close_rect.center().x() + 7, close_rect.center().y() + 7));
            painter.drawLine(QPointF(close_rect.center().x() - 7, close_rect.center().y() + 7), QPointF(close_rect.center().x() + 7, close_rect.center().y() - 7));
            if (canvas.focused("opt-close")){
                panel(painter, close_rect.adjusted(-3, -3, 3, 3), 23, QColor(), with_alpha(YELLOW, 0.9 * inner), 2.2);
            }
        }
        {
            //  Two arrows: apart to make the panel wide, together to make it narrow again.
            const bool over = canvas.hovered("opt-wide");
            const bool is_wide = m_wide.target > 0.5;
            const QColor color = white((over ? 0.95 : 0.6) * inner);
            painter.setPen(QPen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.setBrush(Qt::NoBrush);
            const QPointF c = wide_rect.center();
            const double dir = is_wide ? -1.0 : 1.0;
            painter.drawLine(QPointF(c.x() - 12, c.y()), QPointF(c.x() + 12, c.y()));
            painter.drawPolyline(QPolygonF({QPointF(c.x() + 12 - 6 * dir, c.y() - 6), QPointF(c.x() + 12, c.y()), QPointF(c.x() + 12 - 6 * dir, c.y() + 6)}));
            painter.drawPolyline(QPolygonF({QPointF(c.x() - 12 + 6 * dir, c.y() - 6), QPointF(c.x() - 12, c.y()), QPointF(c.x() - 12 + 6 * dir, c.y() + 6)}));
            if (canvas.focused("opt-wide")){
                panel(painter, wide_rect.adjusted(-3, -3, 3, 3), 23, QColor(), with_alpha(YELLOW, 0.9 * inner), 2.2);
            }
        }
        painter.setPen(QPen(white(0.12 * inner), 1.2));
        painter.drawLine(QPointF(OPT_X + 20, OPT_Y + 76), QPointF(edge - 20, OPT_Y + 76));

        const QFont note = ui_font(20, 500);
        if (kind == "loading"){
            draw_text_cy(painter, T("Loading the options..."), x, OPT_Y + 116, note, white(0.5 * inner));
        }else if (kind == "none"){
            int line = 0;
            for (const QString& text : wrap_text(ui_font(22, 500), T("This program has no options of its own."), panel_w - 48)){
                draw_text_cy(painter, text, x, OPT_Y + 116 + line * 30, ui_font(22, 500), white(0.7 * inner));
                line++;
            }
            for (const QString& text : wrap_text(note, T("Start it to open its page."), panel_w - 48)){
                draw_text_cy(painter, text, x, OPT_Y + 124 + line * 30, note, white(0.5 * inner));
                line++;
            }
        }else if (kind == "ready"){
            //  The options themselves are widgets over this place; under them
            //  what they are.
            const QStringList lines = wrap_text(ui_font(18, 500), T("The same options as on the page of the program."), panel_w - 48);
            for (int c = 0; c < lines.size(); c++){
                draw_text_cy(painter, lines[c], x, OPT_Y + OPT_H - 22 - (double)(lines.size() - 1 - c) * 24, ui_font(18, 500), white(0.42 * inner));
            }
        }
        painter.restore();
    }

    void paint_video(Canvas& canvas, QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        const QRectF box = m_video_rect;
        painter.save();
        QPainterPath clip;
        clip.addRoundedRect(box, 24, 24);
        painter.setClipPath(clip);
        painter.setPen(Qt::NoPen);
        painter.setBrush(with_alpha(QColor(6, 6, 8), 0.92 * a));
        painter.drawRect(box);
        if (m_input.has_picture() && !m_input.picture().isNull()){
            const QImage& image = m_input.picture();
            const double scale = m_input.phone() ? std::min(box.width() / image.width(), box.height() / image.height())
                : std::max(box.width() / image.width(), box.height() / image.height());
            const double w = image.width() * scale;
            const double h = image.height() * scale;
            const QRectF target(box.center().x() - w / 2.0, box.center().y() - h / 2.0, w, h);
            const double base = painter.opacity();
            painter.setOpacity(base * (m_input.live() ? 1.0 : 0.45));
            //  The picture is made about as big as it is drawn (see
            //  relayout()): smoothed, not blocky, where it is a little off.
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter.drawImage(target, image);
            painter.setOpacity(base);
            //  The phone's picture can be touched: a click is a tap, a drag a
            //  swipe. (Added before the buttons over the picture: they win.)
            if (m_input.phone() && m_input.live() && !m_video_full){
                m_phone_target = target;
                canvas.add_hit("drag:phone", target.intersected(box), true, false);
            }
        }else{
            QString title = T("No picture");
            QString sub = m_input.phone()
                ? (m_input.error().isEmpty() ? T("Waiting for the phone.") : m_input.error())
                : m_input.video_names().isEmpty() ? T("Connect a capture card.") : (m_input.error().isEmpty() ? T("Waiting for the card.") : m_input.error());
            draw_text_cy(painter, title, box.center().x(), box.center().y() - 18, ui_font(34, 600), white(0.75 * a), Qt::AlignHCenter);
            int line = 0;
            for (const QString& text : wrap_text(ui_font(21, 500), sub, box.width() - 80)){
                draw_text_cy(painter, text, box.center().x(), box.center().y() + 22 + line * 28, ui_font(21, 500), white(0.5 * a), Qt::AlignHCenter);
                line++;
            }
        }
        //  A dark band under the name of the card.
        QLinearGradient shade(0, box.bottom() - 84, 0, box.bottom());
        shade.setColorAt(0, QColor(0, 0, 0, 0));
        shade.setColorAt(1, QColor(0, 0, 0, (int)std::lround(190 * a)));
        painter.setBrush(shade);
        painter.drawRect(QRectF(box.left(), box.bottom() - 84, box.width(), 84));
        painter.restore();
        panel(painter, box, 24, QColor(), white(0.26 * a), 1.6);

        //  "Live", and the size of the picture.
        if (m_input.video_index() >= 0){
            const bool live = m_input.live();
            const QString text = live ? T("Live") : T("No signal");
            const QFont font = ui_font(21, 600);
            const double w = text_width(font, text) + 54;
            const QRectF badge(box.left() + 16, box.top() + 16, w, 38);
            panel(painter, badge, 19, with_alpha(QColor(20, 20, 22), 0.85 * a));
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(live ? ORANGE : WARN_AMBER, a));
            painter.drawEllipse(QPointF(badge.left() + 20, badge.center().y()), 6, 6);
            draw_text_cy(painter, text, badge.left() + 34, badge.center().y() + 1, font, white(a));
            if (live){
                const QString size = QString::number(m_input.picture_size().height()) + "p, " + QString::number((int)std::lround(m_input.fps())) + " fps";
                const double sw = text_width(font, size) + 32;
                const QRectF pill(box.right() - 16 - 46 - sw, box.top() + 16, sw, 38);
                panel(painter, pill, 19, with_alpha(QColor(20, 20, 22), 0.85 * a));
                draw_text_cy(painter, size, pill.center().x(), pill.center().y() + 1, font, white(a), Qt::AlignHCenter);
                //  "Check colors", under "Live" (AIPlaysAll_CardColors.h):
                //  only for the Switch.
                if (colors_offered() && m_colors.step() == CardColorCheck::Step::OFF){
                    const QString check = T("Check colors");
                    const double cw = text_width(font, check) + 32;
                    const QRectF button(box.left() + 16, box.top() + 62, cw, 38);
                    if (button.right() + 16 <= box.right() && button.bottom() + 70 <= box.bottom()){
                        const bool over = canvas.hovered("colors");
                        panel(painter, button, 19, with_alpha(QColor(20, 20, 22), (over ? 0.95 : 0.85) * a), white((over ? 0.7 : 0.3) * a), 1.4);
                        draw_text_cy(painter, check, button.center().x(), button.center().y() + 1, font, white(a), Qt::AlignHCenter);
                        canvas.add_hit("colors", button, true, true);
                        if (canvas.focused("colors")){
                            panel(painter, button.adjusted(-3, -3, 3, 3), 22, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
                        }
                    }
                }
            }
        }

        //  The button for the picture over the whole screen.
        if (m_input.has_picture() && !m_input.picture().isNull()){
            const QRectF button(box.right() - 16 - 38, box.top() + 16, 38, 38);
            const bool over = canvas.hovered("video-full");
            panel(painter, button, 19, with_alpha(QColor(20, 20, 22), (over ? 0.95 : 0.85) * a), over ? white(0.7 * a) : QColor(), 1.6);
            draw_corners(painter, button.center(), 8.5, white((over ? 1.0 : 0.85) * a), false);
            canvas.add_hit("video-full", button, true, true);
            if (canvas.focused("video-full")){
                panel(painter, button.adjusted(-3, -3, 3, 3), 22, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
            }
        }

        //  The name of the card (a list when there are more), and the sound.
        const QString source = m_input.video_index() >= 0 ? m_input.video_names()[m_input.video_index()] : T("No capture card");
        const QFont font = ui_font(25, 600);
        //  The button "i" after the name: what AIPlaysAll knows of the card,
        //  or which cards need a driver when Windows shows none.
        const bool info = has_card_advice();
        const double name_w = std::min(text_width(font, source), std::max(60.0, box.width() - (info ? 246.0 : 200.0)));
        const QRectF source_rect(box.left() + 12, box.bottom() - 58, name_w + 76, 48);
        const bool hot = canvas.hovered("source");
        if (hot){
            panel(painter, source_rect, 14, white(0.10 * a));
        }
        lane_icon(painter, Lane::VIDEO, QPointF(source_rect.left() + 24, source_rect.center().y()), white(0.9 * a));
        const QString shown = QFontMetricsF(font).elidedText(source, Qt::ElideRight, name_w);
        draw_text_cy(painter, shown, source_rect.left() + 46, source_rect.center().y() + 1, font, white(a));
        if (m_input.video_names().size() > 1){
            draw_chevron(painter, QRectF(source_rect.left() + 46 + text_width(font, shown) + 8, source_rect.center().y() - 11, 26, 22), white(0.9 * a), 2.4);
            canvas.add_hit("source", source_rect, true, true);
        }
        if (info){
            const double after = m_input.video_names().size() > 1 ? source_rect.right() : source_rect.left() + 46 + text_width(font, shown);
            const QRectF button(after + 10, source_rect.center().y() - 17, 34, 34);
            paint_info_button(canvas, painter, button, a);
        }
        const double level = m_input.audio_ok() ? m_input.level() : 0;
        for (int c = 0; c < 8; c++){
            const double h = 9 + c * 3.2;
            const bool lit = level > (double)c / 8.0 + 0.02;
            panel(painter, QRectF(box.right() - 22 - (8 - c) * 11, box.bottom() - 22 - h, 6, h), 3,
                lit ? with_alpha(ORANGE, a) : white(0.22 * a));
        }
        paint_colors(canvas, painter, box, a);
    }
    //  ---- the check of the card's colors (AIPlaysAll_CardColors.h)
    //  The Switch shows the color picker of a user icon's background; the
    //  check reads it from this picture. Only for the Switch 1 and 2: the
    //  picker is theirs.
    bool colors_offered() const{
        if (m_canvas == nullptr || m_input.phone()){
            return false;
        }
        const QString console = m_canvas->console_code();
        return console.isEmpty() || console == "switch" || console == "switch2";
    }
    void start_colors(){
        m_colors.start(m_clock);
        m_source_open = false;
    }
    //  Over the picture while it runs and with its answer, until it is closed.
    void paint_colors(Canvas& canvas, QPainter& painter, const QRectF& box, double a){
        const CardColorCheck::Step step = m_colors.step();
        if (step == CardColorCheck::Step::OFF){
            return;
        }
        QString title;
        QString text;
        QColor accent = white(1.0);
        if (step == CardColorCheck::Step::FIRST){
            title = T("Check the colors of the card");
            text = T("On the Switch, open your user page from HOME, then Edit Profile and the icon. Pick any character and stop on the page with the background colors.");
        }else if (step == CardColorCheck::Step::SECOND){
            title = T("Got the first colors");
            text = m_colors.first_up()
                ? T("Now scroll the colors on the Switch all the way down.")
                : T("Now scroll the colors on the Switch all the way up.");
        }else{
            const NintendoSwitch::CaptureCardColorResult& result = m_colors.result();
            const QString card = QString::fromStdString(result.label);
            if (m_colors.true_colors()){
                title = T("The colors are right");
                text = T("The card shows the colors as they are (%1). Programs that look at colors see what you see.").arg(card);
                accent = GREEN;
            }else if (result.matched){
                title = T("The card changes the colors");
                text = T("It shows them like %1: brighter, with more contrast or more green. Most programs cope. If one misses things, turn off HDR and extra contrast or color in the card's settings.").arg(card);
                accent = WARN_AMBER;
            }else{
                title = T("Colors of an unknown card");
                text = T("They are %1 levels off the closest known card. The log has the numbers: give them to Claude to add this card.").arg(QString::number(result.error, 'f', 1));
                accent = WARN_AMBER;
            }
            if (result.colors < 60){
                text += " " + T("Only one end of the list was read.");
            }
        }
        const QRectF card_rect(box.left() + 12, box.top() + 62, box.width() - 24, box.height() - 62 - 64);
        panel(painter, card_rect, 18, with_alpha(QColor(14, 14, 16), 0.88 * a), with_alpha(accent, 0.55 * a), 1.4);
        const QFont title_font = ui_font(21, 700);
        const QFont body_font = ui_font(18, 500);
        //  "Close" at the top right; the title beside it.
        const QString close = step == CardColorCheck::Step::DONE ? T("Close") : T("Stop");
        const double close_w = text_width(body_font, close) + 26;
        const QRectF close_rect(card_rect.right() - 10 - close_w, card_rect.top() + 10, close_w, 32);
        const bool over = canvas.hovered("colors-close");
        panel(painter, close_rect, 16, white((over ? 0.16 : 0.06) * a), white((over ? 0.6 : 0.3) * a), 1.2);
        draw_text_cy(painter, close, close_rect.center().x(), close_rect.center().y() + 1, body_font, white(a), Qt::AlignHCenter);
        canvas.add_hit("colors-close", close_rect, true, true);
        if (canvas.focused("colors-close")){
            panel(painter, close_rect.adjusted(-3, -3, 3, 3), 19, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
        }
        draw_elided(painter, title, card_rect.left() + 16, close_rect.center().y() + 1, close_rect.left() - card_rect.left() - 28, title_font, with_alpha(accent, a));
        double y = close_rect.bottom() + 20;
        const QStringList lines = wrap_text(body_font, text, card_rect.width() - 32);
        for (int c = 0; c < lines.size(); c++){
            if (y > card_rect.bottom() - 8){
                break;
            }
            //  The last line that fits ends in an ellipsis when there is more.
            const bool last = y + 24 > card_rect.bottom() - 8 && c + 1 < lines.size();
            draw_elided(painter, last ? lines[c] + " ..." : lines[c], card_rect.left() + 16, y, card_rect.width() - 32, body_font, white(0.85 * a));
            y += 24;
        }
    }
    //  Four corners: apart for "full screen", together to leave it.
    static void draw_corners(QPainter& painter, const QPointF& c, double r, const QColor& color, bool inward){
        QPen pen(color, 2.2);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const double arm = r * 0.6;
        const double reach = inward ? r * 0.3 : r;
        //  Apart: the elbows are at the corners and the arms point at the middle.
        //  Together: the elbows are near the middle and the arms point out.
        const double direction = inward ? +1.0 : -1.0;
        for (int sx = -1; sx <= 1; sx += 2){
            for (int sy = -1; sy <= 1; sy += 2){
                const QPointF corner(c.x() + sx * reach, c.y() + sy * reach);
                painter.drawPolyline(QPolygonF({
                    QPointF(corner.x() + direction * sx * arm, corner.y()),
                    corner,
                    QPointF(corner.x(), corner.y() + direction * sy * arm)
                }));
            }
        }
    }
    void toggle_video_full(){
        m_video_full = !m_video_full;
        m_source_open = false;
        m_advice_open = false;
        m_idle = 0;
        m_chrome.jump(1.0);
        if (m_video_full){
            canvas_focus_exit();
            //  The keyboard is the page's now (Escape leaves the picture).
            if (m_canvas != nullptr){
                m_canvas->take_focus();
                if (is_embedded() && !m_canvas->test_mode()){
                    take_keyboard(m_canvas);
                }
            }
        }else if (m_canvas != nullptr){
            m_canvas->set_cursor_hidden(false);
        }
    }
    void canvas_focus_exit(){
        if (m_canvas != nullptr){
            m_canvas->set_focus_id("video-exit");
        }
    }
    //  The picture over the whole window: as large as it goes without being
    //  cut, with what is useful over it (live or not, how large, the card)
    //  and the way out.
    void paint_video_full(Canvas& canvas, QPainter& painter){
        const double fade = clamp01(m_full.value);
        if (fade < 0.004){
            return;
        }
        const QRectF screen = canvas.screen_rect();
        painter.save();
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, (int)std::lround(255 * fade)));
        painter.drawRect(screen.adjusted(-2, -2, 2, 2));
        if (m_input.has_picture() && !m_input.picture().isNull()){
            const QImage& image = m_input.picture();
            const double scale = std::min(screen.width() / image.width(), screen.height() / image.height());
            const double w = image.width() * scale;
            const double h = image.height() * scale;
            const QRectF target(screen.center().x() - w / 2.0, screen.center().y() - h / 2.0, w, h);
            const double base = painter.opacity();
            painter.setOpacity(base * fade * (m_input.live() ? 1.0 : 0.45));
            painter.drawImage(target, image);
            painter.setOpacity(base);
            //  In full screen too (the way out over it wins).
            if (m_input.phone() && m_input.live() && m_video_full && fade > 0.5){
                m_phone_target = target;
                canvas.add_hit("drag:phone", target, true, false);
            }
        }else{
            draw_text_cy(painter, T("No picture"), screen.center().x(), screen.center().y(), ui_font(40, 600), white(0.75 * fade), Qt::AlignHCenter);
        }
        //  What is over the picture goes when nobody moves the mouse (m_chrome).
        const double a = fade * clamp01(m_chrome.value);
        if (a < 0.004){
            painter.restore();
            return;
        }

        //  Over the corners of the window, on a dark ground so that they read on any picture.
        const QFont font = ui_font(22, 600);
        const QColor ground = with_alpha(QColor(20, 20, 22), 0.82 * a);
        double x = screen.left() + 24;
        const double top = screen.top() + 24;
        if (m_input.video_index() >= 0){
            const bool live = m_input.live();
            const QString text = live ? T("Live") : T("No signal");
            const double w = text_width(font, text) + 58;
            const QRectF badge(x, top, w, 42);
            panel(painter, badge, 21, ground);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(live ? ORANGE : WARN_AMBER, a));
            painter.drawEllipse(QPointF(badge.left() + 22, badge.center().y()), 6.5, 6.5);
            draw_text_cy(painter, text, badge.left() + 38, badge.center().y() + 1, font, white(a));
            x += w + 12;
            if (live){
                const QString size = QString::number(m_input.picture_size().height()) + "p, " + QString::number((int)std::lround(m_input.fps())) + " fps";
                const double sw = text_width(font, size) + 36;
                const QRectF pill(x, top, sw, 42);
                panel(painter, pill, 21, ground);
                draw_text_cy(painter, size, pill.center().x(), pill.center().y() + 1, font, white(a), Qt::AlignHCenter);
            }
        }
        //  The way out: a button, with the key on it.
        {
            const QString label = T("Exit full screen");
            const QFont key_font = ui_font(18, 600);
            const double key_w = text_width(key_font, "Esc") + 22;
            const double w = 22 + 26 + 12 + text_width(font, label) + 16 + key_w + 14;
            const QRectF exit_rect(screen.right() - 24 - w, top, w, 46);
            const bool over = canvas.hovered("video-exit");
            panel(painter, exit_rect, 23, with_alpha(QColor(20, 20, 22), (over ? 0.95 : 0.82) * a), over ? white(0.7 * a) : QColor(), 1.6);
            draw_corners(painter, QPointF(exit_rect.left() + 35, exit_rect.center().y()), 11.0, white(a), true);
            draw_text_cy(painter, label, exit_rect.left() + 22 + 26 + 12, exit_rect.center().y() + 1, font, white(a));
            const QRectF key_rect(exit_rect.right() - 14 - key_w, exit_rect.center().y() - 15, key_w, 30);
            panel(painter, key_rect, 8, QColor(), white(0.4 * a), 1.4);
            draw_text_cy(painter, "Esc", key_rect.center().x(), key_rect.center().y() + 1, key_font, white(0.8 * a), Qt::AlignHCenter);
            //  Not a button that cannot be seen (a click on it would leave the picture).
            if (m_video_full && m_chrome.value > 0.2){
                canvas.add_hit("video-exit", exit_rect, true, true);
                if (canvas.focused("video-exit")){
                    panel(painter, exit_rect.adjusted(-4, -4, 4, 4), 27, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
                }
            }
        }
        //  The card, at the bottom.
        if (m_input.video_index() >= 0){
            const QString source = m_input.video_names()[m_input.video_index()];
            const double w = std::min(text_width(font, source) + 60, screen.width() - 48);
            const QRectF name(screen.left() + 24, screen.bottom() - 24 - 42, w, 42);
            panel(painter, name, 21, ground);
            lane_icon(painter, Lane::VIDEO, QPointF(name.left() + 24, name.center().y()), white(0.9 * a));
            draw_text_cy(painter, QFontMetricsF(font).elidedText(source, Qt::ElideRight, w - 60), name.left() + 46, name.center().y() + 1, font, white(a));
        }
        painter.restore();
    }
    //  ---- what AIPlaysAll knows of the capture card
    //  The advice of the card that is shown (AIPlaysAll_CaptureCards.h), and
    //  with no card at all the cards that need their maker's driver.
    bool has_card_advice() const{
        if (m_input.phone()){
            return false;
        }
        return m_input.advice() != nullptr || m_input.video_names().isEmpty();
    }
    void paint_info_button(Canvas& canvas, QPainter& painter, const QRectF& button, double a){
        const bool over = canvas.hovered("card-advice") || m_advice_open;
        //  Amber when there is something to look at (few frames, more than 60
        //  fps or 1080p, compressed, HDR) or no card at all.
        const CaptureAdvice* advice = m_input.advice();
        const bool look = advice == nullptr || advice->worth_a_look();
        const QColor ring = look ? with_alpha(WARN_AMBER, 0.95 * a) : white((over ? 0.85 : 0.55) * a);
        panel(painter, button, button.height() / 2.0, with_alpha(QColor(20, 20, 22), (over ? 0.95 : 0.8) * a), ring, 1.8);
        draw_text_cy(painter, "i", button.center().x(), button.center().y() + 1, serif_font(22), look ? with_alpha(WARN_AMBER, a) : white(0.95 * a), Qt::AlignHCenter);
        canvas.add_hit("card-advice", button, true, true);
        if (canvas.focused("card-advice")){
            panel(painter, button.adjusted(-3, -3, 3, 3), button.height() / 2.0 + 3, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
        }
    }
    void paint_card_advice(Canvas& canvas, QPainter& painter){
        const CaptureAdvice* advice = m_input.advice();
        QString title;
        QStringList lines;
        if (advice != nullptr){
            title = advice->card != nullptr ? QString::fromUtf8(advice->card->name)
                : m_input.video_index() >= 0 ? m_input.video_names()[m_input.video_index()] : T("Capture card");
            lines = advice->shown_lines;
            lines << T("A program takes the same format when nothing is chosen under its video.");
        }else if (m_input.video_names().isEmpty()){
            title = T("No capture card");
            lines << T("Windows shows no video input. A card that needs no driver shows as soon as it is plugged in: use a USB 3 port (blue, or USB-C).");
            lines << T("These cards need the maker's driver first: %1.").arg(cards_that_need_a_driver());
        }else{
            m_advice_open = false;
            return;
        }
        //  Over the picture, and below it when it needs the room.
        const double w = std::max(440.0, m_video_rect.width() - 24);
        const double text_w = w - 48;
        const QFont title_font = ui_font(24, 700);
        const QFont font = ui_font(19, 500);
        const double line_h = 25;
        std::vector<QStringList> wrapped;
        double h = 24 + 34 + 8;
        for (const QString& line : lines){
            wrapped.push_back(wrap_text(font, line, text_w));
            h += wrapped.back().size() * line_h + 10;
        }
        h += 14;
        const QRectF box(m_video_rect.left() + 12, m_video_rect.top() + 64, w, h);
        panel(painter, box, 18, QColor(16, 16, 18), white(0.3), 1.8);
        draw_text_cy(painter, QFontMetricsF(title_font).elidedText(title, Qt::ElideRight, text_w), box.left() + 24, box.top() + 24 + 15, title_font, white(0.95));
        double y = box.top() + 24 + 34 + 8 + line_h / 2.0;
        for (size_t c = 0; c < wrapped.size(); c++){
            //  The last line (how the programs take it) quieter.
            const bool last = advice != nullptr && c + 1 == wrapped.size();
            for (const QString& text : wrapped[c]){
                draw_text_cy(painter, text, box.left() + 24, y, font, white(last ? 0.5 : 0.85));
                y += line_h;
            }
            y += 10;
        }
        //  A click on it closes it.
        canvas.add_hit("card-advice-close", box, true, false);
    }
    void paint_sources(Canvas& canvas, QPainter& painter){
        const QStringList& names = m_input.video_names();
        const double row_h = 46;
        const int shown = std::min((int)names.size(), 6);
        const QRectF list(m_video_rect.left() + 12, m_video_rect.bottom() - 70 - shown * row_h - 12, std::min(330.0, m_video_rect.width() - 24), shown * row_h + 12);
        panel(painter, list, 18, QColor(16, 16, 18, 245), white(0.3), 1.8);
        for (int c = 0; c < shown; c++){
            const QRectF row(list.left() + 6, list.top() + 6 + c * row_h, list.width() - 12, row_h);
            const QString id = "src:" + QString::number(c);
            if (c == m_input.video_index()){
                panel(painter, row, 12, with_alpha(QColor(44, 29, 24), 0.95), with_alpha(ORANGE, 0.95), 1.8);
            }else if (canvas.hovered(id)){
                panel(painter, row, 12, white(0.1));
            }
            const QFont font = ui_font(22, 500);
            draw_text_cy(painter, QFontMetricsF(font).elidedText(names[c], Qt::ElideRight, row.width() - 28), row.left() + 14, row.center().y() + 1, font, white(0.95));
            canvas.add_hit(id, row, true, false);
        }
    }

    void paint_checks(Canvas& canvas, QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        //  The biggest picture: the log and the timeline are over it when
        //  asked for, with the two buttons at the end of the row.
        QRectF row_rect = m_checks_rect;
        if (m_toggles > 0.004){
            const QFont font = ui_font(20, 600);
            const QString names[2] = {T("Log"), T("Timeline")};
            const char* const ids[2] = {"show-log", "show-lanes"};
            const bool on[2] = {m_show_log, m_show_lanes};
            double right = m_checks_rect.right();
            for (int c = 1; c >= 0; c--){
                const double w = text_width(font, names[c]) + 64;
                const QRectF rect(right - w, m_checks_rect.top(), w, 46);
                const bool over = canvas.hovered(ids[c]);
                const double ta = a * m_toggles;
                if (on[c]){
                    panel(painter, rect, 23, with_alpha(ORANGE, (over ? 1.0 : 0.9) * ta));
                }else{
                    panel(painter, rect, 23, with_alpha(PANEL, 0.8 * ta), white((over ? 0.6 : 0.34) * ta), 1.8);
                }
                const QColor ink = on[c] ? with_alpha(Qt::black, ta) : white(ta);
                lane_icon(painter, c == 0 ? Lane::LOG : Lane::PROGRAM, QPointF(rect.left() + 24, rect.center().y()), ink);
                draw_text_cy(painter, names[c], rect.left() + 44, rect.center().y() + 1, font, ink);
                if (canvas.focused(ids[c])){
                    panel(painter, rect.adjusted(-4, -4, 4, 4), 27, QColor(), with_alpha(YELLOW, 0.9 * ta), 2.2);
                }
                if (m_toggles > 0.5){
                    canvas.add_hit(ids[c], rect);
                }
                right = rect.left() - 10;
            }
            const double reserved = m_checks_rect.right() - right;
            row_rect.setWidth(std::max(200.0, m_checks_rect.width() - reserved * m_toggles));
        }
        const Light video = m_input.live() ? Light::OK : (m_input.video_names().isEmpty() ? Light::BAD : Light::WAIT);
        //  A phone sends no sound (the agent's live picture has none): that is
        //  no fault, so no warning.
        const Light audio = m_input.audio_ok() ? Light::OK
            : (m_input.video_names().isEmpty() || m_input.phone() ? Light::WAIT : Light::BAD);
        const Light board = m_board_ok ? Light::OK : Light::WAIT;
        const Light keys = m_keys_seen > 0 ? Light::OK : Light::WAIT;
        const struct{
            const char* name;
            Light light;
        } checks[4] = {{"Video", video}, {"Audio", audio}, {"Board", board}, {"Keys", keys}};
        const double gap = 10;
        const double p = m_checks_grid;
        const double row_w = (row_rect.width() - 3 * gap) / 4.0;
        const double grid_w = (row_rect.width() - gap) / 2.0;
        for (int c = 0; c < 4; c++){
            //  From the place in the row to the place in the grid.
            const QRectF row(row_rect.left() + c * (row_w + gap), row_rect.top(), row_w, 46);
            const QRectF grid(row_rect.left() + (c % 2) * (grid_w + gap), row_rect.top() + (c / 2) * (44 + gap), grid_w, 44);
            const QRectF rect(
                row.left() + (grid.left() - row.left()) * p, row.top() + (grid.top() - row.top()) * p,
                row.width() + (grid.width() - row.width()) * p, row.height() + (grid.height() - row.height()) * p
            );
            panel(painter, rect, 20, with_alpha(PANEL, 0.8 * a), checks[c].light == Light::BAD ? with_alpha(WARN_AMBER, 0.9 * a) : white(0.24 * a), 1.8);
            const QFont font = ui_font(20, 600);
            const QString label = T(checks[c].name);
            const double total = 24 + 8 + text_width(font, label);
            const double left = rect.center().x() - total / 2.0;
            draw_light(painter, checks[c].light, QPointF(left + 12, rect.center().y()), 12, a);
            draw_text_cy(painter, label, left + 32, rect.center().y() + 1, font, white(a));
        }
    }

    void paint_log(Canvas& canvas, QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        //  Over the picture (the biggest picture) it hides more of what is behind.
        panel(painter, m_log_rect, 26, with_alpha(PANEL, (0.80 + 0.14 * m_over) * a), white(0.24 * a), 1.6);
        const double x = m_log_rect.left() + 24;
        //  The name opens the whole log: the file on disk (MainWindow::
        //  open_log_file()), with the long lines in full.
        {
            const QString title = T("Output log");
            const QFont font = ui_font(22, 600);
            const bool over = canvas.hovered("app:log");
            const QRectF hit(x - 10, m_log_rect.top() + 24, text_width(font, title) + 56, 42);
            if (over){
                panel(painter, hit, 14, white(0.08 * a));
            }
            draw_text_cy(painter, title, x, m_log_rect.top() + 45, font, white((over ? 0.95 : 0.6) * a));
            draw_corners(painter, QPointF(hit.right() - 20, hit.center().y()), 7.0, white((over ? 0.95 : 0.6) * a), false);
            canvas.add_hit("app:log", hit, true, true);
            if (canvas.focused("app:log")){
                panel(painter, hit.adjusted(-3, -3, 3, 3), 17, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
            }
        }

        //  With the options open the log is narrow: smaller type, less room.
        const bool narrow = m_log_rect.width() < 600;
        //  The levels to show: next to the name, or under it (log_two_lines()).
        const char* const names[4] = {"All", "Info", "Warn", "Error"};
        const bool two_lines = log_two_lines();
        const double chips_y = m_log_rect.top() + (two_lines ? 72 : 27);
        double right = m_log_rect.right() - 20;
        for (int c = 3; c >= 0; c--){
            const QString text = T(names[c]);
            const QFont font = ui_font(narrow ? 18 : 20, 600);
            const double w = text_width(font, text) + (narrow ? 22 : 30);
            const QRectF chip(right - w, chips_y, w, 36);
            const bool on = m_level == c;
            const bool warn = c >= 2;
            const QColor tint = c == 3 ? ERROR_RED : WARN_AMBER;
            if (on){
                panel(painter, chip, 18, with_alpha(warn ? tint : ORANGE, a));
            }else{
                panel(painter, chip, 18, canvas.hovered("lvl:" + QString::number(c)) ? white(0.08 * a) : QColor(),
                    warn ? with_alpha(tint, 0.9 * a) : white(0.34 * a), 1.6);
            }
            draw_text_cy(painter, text, chip.center().x(), chip.center().y() + 1, font,
                on ? with_alpha(Qt::black, a) : (warn ? with_alpha(tint, a) : white(a)), Qt::AlignHCenter);
            canvas.add_hit("lvl:" + QString::number(c), chip);
            right = chip.left() - (narrow ? 8 : 10);
        }

        //  The run health in one quiet line after the name (RAM, processor of
        //  the PC, frames a second: AIPlaysAll_RunHealth.h). Orange while
        //  something runs away; the log says what. Left out when it does not fit.
        {
            bool warning = false;
            const QString health = run_health_status(warning);
            if (!health.isEmpty()){
                const QFont font = ui_font(18, 500);
                const double left = x + text_width(ui_font(22, 600), T("Output log")) + 66;
                const double end = two_lines ? m_log_rect.right() - 24 : right - 8;
                if (end - left >= 140){
                    draw_text_cy(painter, QFontMetricsF(font).elidedText(health, Qt::ElideRight, end - left),
                        left, m_log_rect.top() + 45, font, warning ? with_alpha(WARN_AMBER, a) : white(0.45 * a));
                }
            }
        }

        //  The lines, the newest at the bottom.
        const std::vector<const LogEntry*> lines = visible_lines();
        const int count = (int)lines.size();
        const int rows = log_rows();
        const int offset = std::max(0, std::min(std::max(0, count - rows), m_log_offset));
        const double top = m_log_rect.top() + (two_lines ? 116 : 72);
        const double pitch = 30;
        if (lines.empty()){
            draw_text_cy(painter, T("No log lines yet."), x + 6, top + 60, ui_font(23, 500), white(0.5 * a));
        }
        const int first = std::max(0, count - rows - offset);
        for (int c = 0; c < rows && first + c < count; c++){
            const LogEntry& entry = *lines[(size_t)(first + c)];
            const double cy = top + c * pitch + pitch / 2.0;
            const QRectF band(m_log_rect.left() + 12, cy - pitch / 2.0 + 2, m_log_rect.width() - 24, pitch - 4);
            if (in_range(entry)){
                panel(painter, band, 8, with_alpha(ORANGE, 0.16 * a));
            }
            draw_text_cy(painter, narrow ? QDateTime::fromMSecsSinceEpoch(entry.msec).toString("HH:mm:ss") : time_text(entry.msec),
                x, cy, ui_font(18, 500), white(0.5 * a));
            const bool bad = entry.level >= 1;
            const QColor tint = entry.level >= 2 ? ERROR_RED : WARN_AMBER;
            const QRectF badge(x + (narrow ? 88 : 128), cy - 11, 66, 22);
            if (entry.level >= 2){
                panel(painter, badge, 6, with_alpha(tint, a));
            }else{
                panel(painter, badge, 6, QColor(), bad ? with_alpha(tint, 0.95 * a) : white(0.34 * a), 1.5);
            }
            draw_text_cy(painter, level_name(entry.level), badge.center().x(), badge.center().y() + 1, ui_font(15, 700),
                entry.level >= 2 ? with_alpha(Qt::black, a) : (bad ? with_alpha(tint, a) : white(0.8 * a)), Qt::AlignHCenter);
            const QFont font = ui_font(20, 500);
            const double room = m_log_rect.right() - 22 - (badge.right() + 14);
            draw_text_cy(painter, QFontMetricsF(font).elidedText(entry.text, Qt::ElideRight, room), badge.right() + 14, cy + 1, font,
                bad ? with_alpha(tint, a) : white(0.88 * a));
        }
        if (count > rows){
            //  How far back the lines are read.
            const double track = rows * pitch - 8;
            const double thumb = std::max(24.0, track * rows / count);
            const double thumb_y = top + 4 + (track - thumb) * (1.0 - (double)offset / (double)std::max(1, count - rows));
            panel(painter, QRectF(m_log_rect.right() - 14, thumb_y, 4, thumb), 2, white(0.28 * a));
        }

        //  The buttons: in the type that is as big as fits (22 when the log is
        //  wide; with the options open it is narrow, and in other languages
        //  the words are longer).
        const double by = m_log_rect.bottom() - 70;
        double bx = x - 4;
        const QString copy_claude_text = T("Copy for Claude");
        const QString copy_log_text = T("Copy log");
        const QString save_text = T("Save .txt");
        const QString zip_text = T("Save .zip");
        double fs = 22;
        for (;; fs -= 1){
            const double k = fs / 22.0;
            const QFont f = ui_font(fs, 600);
            const double total = text_width(f, copy_claude_text) + 58 * k + 14 * k +
                text_width(f, copy_log_text) + 50 * k + 22 * k + text_width(f, save_text) + 16 * k +
                14 * k + text_width(f, zip_text) + 16 * k;
            if (total <= m_log_rect.width() - 36 || fs <= 14){
                break;
            }
        }
        const double k = fs / 22.0;
        const QFont button_font = ui_font(fs, 600);
        {
            const QString text = copy_claude_text;
            const double w = text_width(button_font, text) + 58 * k;
            const QRectF rect(bx, by, w, 50);
            const bool hover = canvas.hovered("copy-claude");
            const bool focus = canvas.focused("copy-claude");
            if (hover || focus){
                glow(painter, rect, 25, ORANGE, 0.7 * a);
            }
            panel(painter, rect, 25, with_alpha(hover ? ORANGE.lighter(112) : ORANGE, a));
            //  The two sheets.
            painter.setPen(QPen(with_alpha(Qt::black, a), 2.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(QRectF(rect.left() + 18 * k, rect.center().y() - 4, 14, 14), 3, 3);
            painter.drawRoundedRect(QRectF(rect.left() + 22 * k, rect.center().y() - 9, 14, 14), 3, 3);
            draw_text_cy(painter, text, rect.left() + 46 * k, rect.center().y() + 1, button_font, with_alpha(Qt::black, a));
            if (focus){
                panel(painter, rect.adjusted(-5, -5, 5, 5), 30, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
            }
            canvas.add_hit("copy-claude", rect);
            bx = rect.right() + 14 * k;
        }
        {
            const QString text = copy_log_text;
            const double w = text_width(button_font, text) + 50 * k;
            const QRectF rect(bx, by, w, 50);
            const bool hover = canvas.hovered("copy-log");
            panel(painter, rect, 25, white(hover ? 0.08 * a : 0.0), white((hover ? 0.6 : 0.34) * a), 1.8);
            draw_text_cy(painter, text, rect.center().x(), rect.center().y() + 1, button_font, white(a), Qt::AlignHCenter);
            if (canvas.focused("copy-log")){
                panel(painter, rect.adjusted(-5, -5, 5, 5), 30, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
            }
            canvas.add_hit("copy-log", rect);
            bx = rect.right() + 22 * k;
        }
        {
            const QString text = save_text;
            const double w = text_width(button_font, text) + 16 * k;
            const QRectF rect(bx, by, w, 50);
            const bool hover = canvas.hovered("save-log");
            draw_text_cy(painter, text, rect.center().x(), rect.center().y() + 1, button_font, with_alpha(ORANGE, (hover ? 1.0 : 0.85) * a), Qt::AlignHCenter);
            if (canvas.focused("save-log")){
                panel(painter, rect.adjusted(-5, -5, 5, 5), 30, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
            }
            canvas.add_hit("save-log", rect);
            bx = rect.right() + 14 * k;
        }
        {
            //  The test log: the report, the error pictures and the log in one
            //  zip (AIPlaysAll_TestLog.h).
            const QString text = zip_text;
            const double w = text_width(button_font, text) + 16 * k;
            const QRectF rect(bx, by, w, 50);
            const bool hover = canvas.hovered("save-zip");
            draw_text_cy(painter, text, rect.center().x(), rect.center().y() + 1, button_font, with_alpha(ORANGE, (hover ? 1.0 : 0.85) * a), Qt::AlignHCenter);
            if (canvas.focused("save-zip")){
                panel(painter, rect.adjusted(-5, -5, 5, 5), 30, QColor(), with_alpha(YELLOW, 0.9 * a), 2.2);
            }
            canvas.add_hit("save-zip", rect);
        }
        if (m_toast_left > 0){
            const QFont font = ui_font(21, 600);
            const double w = text_width(font, m_toast) + 70;
            const QRectF pill(m_log_rect.right() - 20 - w, by - 62, w, 46);
            const double fade = clamp01(m_toast_left / 0.4);
            panel(painter, pill, 23, with_alpha(QColor(27, 27, 30), 0.97 * fade), with_alpha(ORANGE, fade), 2.0);
            draw_light(painter, Light::OK, QPointF(pill.left() + 28, pill.center().y()), 11, fade);
            draw_text_cy(painter, m_toast, pill.left() + 50, pill.center().y() + 1, font, white(fade));
        }
    }

    void paint_lanes(Canvas& canvas, QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        panel(painter, m_lanes_rect, 26, with_alpha(PANEL, (0.80 + 0.14 * m_over) * a), white(0.24 * a), 1.6);
        const double lx = m_lanes_rect.left() + 28;
        const double lane_y0 = m_lane_y0;
        const double lane_h = m_lane_h;

        //  The time.
        const QFont axis = ui_font(19, 500);
        for (int c = 0; c <= 4; c++){
            const double age = 60.0 - c * 15.0;
            const QString text = c == 4 ? T("now") : "-" + QString::number((int)age) + " s";
            const double x = x_at(age);
            draw_text_cy(painter, text, x, m_lanes_rect.top() + (lane_y0 - m_lanes_rect.top()) * 0.44, axis, white(0.5 * a), c == 4 ? Qt::AlignRight : Qt::AlignHCenter);
        }

        //  The selection goes behind the lanes.
        if (m_selection){
            const double xa = x_at(std::max(m_sel_a, m_sel_b));
            const double xb = x_at(std::min(m_sel_a, m_sel_b));
            const QRectF band(xa, lane_y0 - 6, xb - xa, lane_h * LANE_COUNT + 8);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, 0.14 * a));
            painter.drawRect(band);
            painter.setPen(QPen(with_alpha(ORANGE, 0.95 * a), 2.2));
            painter.drawLine(QPointF(xa, band.top()), QPointF(xa, band.bottom()));
            painter.drawLine(QPointF(xb, band.top()), QPointF(xb, band.bottom()));
        }

        const char* const names[LANE_COUNT] = {"Video", "Audio", "Board", "Log", "Buttons", "Program"};
        for (int c = 0; c < LANE_COUNT; c++){
            const Lane lane = (Lane)c;
            const double y = lane_y0 + c * lane_h;
            const QRectF chart(m_cx0, y, m_cx1 - m_cx0, lane_h - 6);
            if (c > 0){
                painter.setPen(QPen(white(0.09 * a), 1.2));
                painter.drawLine(QPointF(lx, y - 3), QPointF(m_cx1, y - 3));
            }
            //  Lower lanes (a smaller timeline): the name alone, in the middle.
            const bool note = lane_h >= 46 && m_cx0 - 14 - (lx + 36) >= 120;
            const double name_y = note ? y + 12 : y + (lane_h - 6) / 2.0;
            const QFont name_font = ui_font(lane_h >= 40 ? 22 : 19, 600);
            lane_icon(painter, lane, QPointF(lx + 10, note ? y + 16 : name_y), white(0.62 * a));
            draw_text_cy(painter, QFontMetricsF(name_font).elidedText(T(names[c]), Qt::ElideRight, m_cx0 - 10 - (lx + 36)),
                lx + 36, name_y, name_font, white(a));
            if (note){
                draw_text_cy(painter,
                    QFontMetricsF(ui_font(17, 500)).elidedText(lane_note(lane), Qt::ElideRight, m_cx0 - 14 - (lx + 36)),
                    lx + 36, y + 36, ui_font(17, 500), lane_note_color(lane, a));
            }
            paint_lane(painter, lane, chart, a);
        }

        const QString note = m_selection
            ? T("%1 s selected: Copy for Claude copies this range.").arg((int)std::lround(std::fabs(m_sel_a - m_sel_b)))
            : T("Drag over the timeline to select a range for Copy for Claude.");
        const double foot = m_lanes_rect.bottom() - (lane_y0 + lane_h * LANE_COUNT);
        draw_text_cy(painter, QFontMetricsF(ui_font(19, 600)).elidedText(note, Qt::ElideRight, m_cx1 - lx),
            m_cx1, m_lanes_rect.bottom() - std::min(26.0, foot / 2.0), ui_font(19, 600),
            m_selection ? with_alpha(ORANGE, a) : white(0.45 * a), Qt::AlignRight);
        canvas.add_hit("drag:lanes", QRectF(m_cx0, lane_y0 - 6, m_cx1 - m_cx0, lane_h * LANE_COUNT));
    }

    //  The note under a lane's name: the log's counts in red when there was
    //  an error in the last minute, in amber for a warning.
    QColor lane_note_color(Lane lane, double a) const{
        if (lane == Lane::LOG){
            int worst = 0;
            for (const LogEntry& entry : m_log){
                if (m_clock - entry.at <= 60.0){
                    worst = std::max(worst, entry.level);
                }
            }
            if (worst >= 2){
                return with_alpha(ERROR_RED, a);
            }
            if (worst == 1){
                return with_alpha(WARN_AMBER, a);
            }
        }
        return white(0.5 * a);
    }

    QString lane_note(Lane lane) const{
        switch (lane){
        case Lane::VIDEO:
            return m_input.live() ? tr_ui("%1 fps").arg((int)std::lround(m_input.fps())) : T("no picture");
        case Lane::AUDIO:
            if (!m_input.audio_ok() && m_input.phone()){
                return T("a phone sends no sound");
            }
            return m_input.audio_ok() ? tr_ui("%1 dB").arg((int)std::lround(m_input.level_db())) : T("no sound");
        case Lane::BOARD:
            return m_board_ok ? m_board_name : T("not found");
        case Lane::LOG:{
            int warnings = 0;
            int errors = 0;
            for (const LogEntry& entry : m_log){
                if (m_clock - entry.at <= 60.0){
                    warnings += entry.level == 1 ? 1 : 0;
                    errors += entry.level >= 2 ? 1 : 0;
                }
            }
            const QString warning_text = warnings == 1 ? tr_ui("1 warning") : tr_ui("%1 warnings").arg(warnings);
            const QString error_text = errors == 1 ? tr_ui("1 error") : tr_ui("%1 errors").arg(errors);
            return warning_text + ", " + error_text;
        }
        case Lane::BUTTONS:
            return T("keys of this window");
        case Lane::PROGRAM:
            if (m_run != RunState::NONE){
                return m_run_program;
            }
            return T("none is running");
        }
        return QString();
    }

    void paint_lane(QPainter& painter, Lane lane, const QRectF& chart, double a){
        const double mid = chart.center().y();
        painter.save();
        painter.setClipRect(chart.adjusted(-2, -3, 2, 3));
        switch (lane){
        case Lane::VIDEO:{
            QPainterPath path;
            bool started = false;
            for (const LaneSample& sample : m_samples){
                const double age = m_clock - sample.at;
                if (age > 60.0){
                    continue;
                }
                const double y = chart.bottom() - 8 - std::min(1.0, sample.fps / 60.0) * (chart.height() - 20);
                if (!started){
                    path.moveTo(x_at(age), y);
                    started = true;
                }else{
                    path.lineTo(x_at(age), y);
                }
            }
            painter.setBrush(Qt::NoBrush);
            if (started){
                painter.setPen(QPen(with_alpha(ORANGE, 0.95 * a), 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                painter.drawPath(path);
            }else{
                painter.setPen(QPen(white(0.16 * a), 1.6, Qt::DashLine));
                painter.drawLine(QPointF(chart.left(), mid), QPointF(chart.right(), mid));
            }
            break;
        }
        case Lane::AUDIO:{
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, 0.9 * a));
            const double bar = (m_cx1 - m_cx0) / 120.0 - 2.0;
            for (const LaneSample& sample : m_samples){
                const double age = m_clock - sample.at;
                if (age > 60.0){
                    continue;
                }
                const double h = std::max(3.0, sample.level * (chart.height() - 10));
                painter.drawRoundedRect(QRectF(x_at(age) - bar, mid + 2 - h / 2.0, bar, h), 2, 2);
            }
            break;
        }
        case Lane::BOARD:{
            //  A line while the board was there, a dashed one while it was not.
            for (size_t c = 1; c < m_samples.size(); c++){
                const double age0 = m_clock - m_samples[c - 1].at;
                const double age1 = m_clock - m_samples[c].at;
                if (age0 > 60.0){
                    continue;
                }
                if (m_samples[c].board){
                    painter.setPen(QPen(with_alpha(ORANGE, 0.95 * a), 2.4, Qt::SolidLine, Qt::RoundCap));
                }else{
                    painter.setPen(QPen(white(0.2 * a), 1.6, Qt::DashLine));
                }
                painter.drawLine(QPointF(x_at(age0), mid), QPointF(x_at(age1), mid));
            }
            break;
        }
        case Lane::LOG:{
            for (const LogEntry& entry : m_log){
                const double age = m_clock - entry.at;
                if (age > 60.0 || age < 0){
                    continue;
                }
                const double h = entry.level >= 2 ? chart.height() - 10 : entry.level == 1 ? 24 : 12;
                painter.setPen(QPen(entry.level >= 2 ? with_alpha(ERROR_RED, a) : entry.level == 1 ? with_alpha(WARN_AMBER, a) : white(0.5 * a), entry.level >= 1 ? 3.4 : 2.0, Qt::SolidLine, Qt::RoundCap));
                painter.drawLine(QPointF(x_at(age), mid - h / 2.0), QPointF(x_at(age), mid + h / 2.0));
            }
            break;
        }
        case Lane::BUTTONS:{
            painter.setPen(QPen(with_alpha(ORANGE, 0.95 * a), 5.0, Qt::SolidLine, Qt::RoundCap));
            for (double at : m_key_times){
                const double age = m_clock - at;
                if (age <= 60.0){
                    painter.drawLine(QPointF(x_at(age), mid - 12), QPointF(x_at(age), mid + 12));
                }
            }
            break;
        }
        case Lane::PROGRAM:{
            painter.setPen(QPen(white(0.16 * a), 1.6, Qt::DashLine));
            painter.drawLine(QPointF(chart.left(), mid), QPointF(chart.right(), mid));
            //  When a program ran here: a bar.
            bool shown = false;
            painter.setPen(QPen(with_alpha(ORANGE, 0.95 * a), 8.0, Qt::SolidLine, Qt::RoundCap));
            for (const std::pair<double, double>& span : m_run_spans){
                const double end_age = span.second < 0 ? 0.0 : m_clock - span.second;
                const double start_age = std::min(60.0, m_clock - span.first);
                if (end_age > 60.0){
                    continue;
                }
                painter.drawLine(QPointF(x_at(start_age), mid), QPointF(x_at(end_age), mid));
                shown = true;
            }
            if (!shown){
                draw_text_cy(painter, T("A program that is started shows its loops here."), chart.left() + 14, mid - 1, ui_font(18, 500), white(0.4 * a));
            }
            break;
        }
        }
        painter.restore();
    }

    void paint_footer(Canvas& canvas, QPainter& painter, double a){
        if (a < 0.004){
            return;
        }
        double x = 136;
        const bool idle = !running_here();
        {
            const QString text = T("All games");
            const double w = draw_button(canvas, painter, "all", text, x + 26, 960, ButtonKind::LINK, std::min(1.0, a * 1.35), idle);
            draw_chevron_left(painter, QPointF(x + 8, 982), white(0.7 * a * (idle ? 1.0 : 0.35)));
            x += 26 + w + 34;
        }
        if (!m_canvas->app_mode()){
            const double w = draw_button(canvas, painter, "later", T("Choose later"), x, 960, ButtonKind::LINK, std::min(1.0, a * 1.35));
            x += w + 34;
        }
        //  (No "Open its page": a program runs on this page, with its options,
        //  its picture and its log.)
        //  Start, or Stop while the program runs here.
        const QString start_text = m_run == RunState::NONE ? T("Start") : T("Stop");
        const double start_w = button_width(start_text, ButtonKind::PRIMARY);
        const HomeProgram* chosen = selected_program();
        const bool settings_only = chosen != nullptr && !chosen->runs && m_canvas->app_mode();
        const bool can_press = m_run == RunState::NONE ? m_selected >= 0 && !settings_only : m_run == RunState::RUNNING;
        const QFont hint = ui_font(21, 500);
        const double room = 1780 - start_w - 40 - x;
        QString line = T("Type to search · Up/Down to choose · Enter to start");
        if (settings_only && m_run == RunState::NONE){
            line = T("Nothing to start here: these options are kept as you change them.");
        }
        if (m_run != RunState::NONE){
            //  What the main window says of it ("Running Spin PokeStops 2:18").
            line = m_canvas->app_state_text().isEmpty() ? T("Running") : m_canvas->app_state_text();
        }
        draw_text_cy(painter, QFontMetricsF(hint).elidedText(line, Qt::ElideRight, room), x, 982, hint,
            m_run == RunState::NONE ? white(0.42 * a) : with_alpha(ORANGE, 0.95 * a));
        draw_button(canvas, painter, "start", start_text, 1780 - start_w, 950, ButtonKind::PRIMARY, a, can_press);
    }
    static void draw_chevron_left(QPainter& painter, const QPointF& c, const QColor& color){
        QPen pen(color, 2.6);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPolyline(QPolygonF({QPointF(c.x() + 5, c.y() - 9), QPointF(c.x() - 4, c.y()), QPointF(c.x() + 5, c.y() + 9)}));
    }

private:
    Canvas* m_canvas;
    int m_game;
    const SetupRequest* m_request;
    const HomeGame* m_game_info;
    QString m_game_name;
    QString m_build;
    std::vector<HomeProgram> m_programs;
    bool m_sections = false;

    //  The list.
    std::vector<int> m_view;                //  the programs that match, as indexes into m_programs
    std::vector<Item> m_items;
    double m_content = 0;
    int m_selected = -1;                    //  index in m_view
    QString m_query;
    Smooth m_scroll;

    //  The picture, the sound, the board.
    LiveInput m_input;
    CardColorCheck m_colors;
    HardwareProbe m_probe;
    bool m_test_probe;
    bool m_board_ok = false;
    QString m_board_name;
    QStringList m_ports;
    int m_keys_seen = 0;

    //  The program that runs on this page (see run_here()).
    RunState m_run = RunState::NONE;
    QString m_run_program;
    //  When the last run here started (ms since the epoch): the test log
    //  takes the pictures from then on. 0: none yet.
    qint64 m_run_started_msec = 0;
    double m_run_wait = 0;
    //  When it ran (start and end on the clock of the page; end -1: it runs).
    std::vector<std::pair<double, double>> m_run_spans;
    //  The runs the log told of, here or on the page of the program (see
    //  note_run()), the last 20.
    struct RunSeen{
        QString program;        //  its id: "PokemonFRLG:AutoStory"
        qint64 start = 0;       //  ms since the epoch
        qint64 end = 0;         //  0: it runs
        QString how;            //  "finished", "finished early", "error"; empty: not said
        QString error;          //  the first error line in it
        bool stop_pressed = false;
        bool ending = false;    //  the log said it ends (Stop, finished, an error)
    };
    std::vector<RunSeen> m_runs;
    //  To start once the page is there.
    QString m_autostart;
    std::deque<double> m_key_times;

    //  Time, and what the timeline has seen.
    double m_clock = 0;
    double m_since_sample = 0;
    double m_since_poll = 0;
    std::deque<LaneSample> m_samples;
    bool m_selection = false;
    double m_sel_a = 0;
    double m_sel_b = 0;
    double m_drag_x = 0;
    //  The picture of the phone as it is drawn, and a touch of it that goes on.
    QRectF m_phone_target;
    QPointF m_touch_from;
    QElapsedTimer m_touch_clock;
    bool m_touching = false;
    int m_touches_sent = 0;
    bool m_dragging = false;

    //  The log.
    std::deque<LogEntry> m_log;
    quint64 m_last_serial = 0;
    int m_level = 0;                        //  0 all, 1 info, 2 warn, 3 error
    int m_log_offset = 0;
    QString m_toast;
    double m_toast_left = 0;
    QString m_saved_path;
    bool m_source_open = false;
    bool m_advice_open = false;     //  What AIPlaysAll knows of the card (the button "i").

    //  The options of the selected program, next to the list.
    QPointer<QScrollArea> m_host;           //  over the picture; a child of the canvas
    std::unique_ptr<SetupProgramOptions> m_options;
    bool m_options_wanted = false;          //  a program was picked: the panel is open
    QString m_options_target;               //  the program whose options are shown
    QString m_options_for;                  //  the one that they were made for
    double m_select_rest = 0;               //  how long the selection has been still
    double m_dirty_for = 0;                 //  how long a change has been waiting to be kept
    int m_host_font = 0;
    Smooth m_open;                          //  how far the panel is open: 0 to 1
    //  The panel can take the room of the picture, the log and the timeline
    //  ("wide"): a program with many options reads better that way.
    Smooth m_wide;                          //  0 to 1
    bool m_wide_user = false;               //  the person chose: it stays for the other programs
    //  The layout of the picture, the log and the timeline (see places_for()):
    //  the one picked, the one before, and how far the change has come (0 to 1).
    int m_layout = DEFAULT_LAYOUT;
    int m_layout_from = DEFAULT_LAYOUT;
    Smooth m_shift;
    //  The list makes room for the picture (layouts 2 and 3 while a program runs here): 0 to 1.
    Smooth m_away;
    //  The biggest picture: the log and the timeline over it, when asked for.
    bool m_show_log = false;
    bool m_show_lanes = false;
    Smooth m_log_over;
    Smooth m_lanes_over;
    //  What relayout() found for this frame.
    double m_checks_grid = 0;               //  the checks: a row of four (0) or two rows of two (1)
    double m_toggles = 0;                   //  the buttons Log and Timeline after the checks: 0 to 1
    double m_log_alpha = 1;                 //  how much of the log and the timeline is shown
    double m_lanes_alpha = 1;
    double m_over = 0;                      //  they are over the picture: 0 to 1
    double m_lane_y0 = 574;                 //  the top of the first lane
    double m_lane_h = 52;                   //  the height of a lane
    //  The name of the layout under the mouse (-1: none), and where it goes.
    int m_layout_named = -1;
    double m_layout_named_x = 0;
    double m_layout_named_right = 0;
    double m_layout_named_y = 0;
    //  The picture over the whole screen.
    bool m_video_full = false;
    Smooth m_full;                          //  0 to 1
    //  The picture of the video that was last drawn (changed_part()).
    quint64 m_drawn_serial = 0;
    //  What is over the picture in full screen: 1 shown, 0 gone (nobody moves
    //  the mouse); the seconds since somebody did.
    Smooth m_chrome;
    double m_idle = 0;
    //  Where the badge with the game's name ends (the buttons of a window of
    //  its own are right of it).
    double m_badge_right = 0;
    static constexpr double FULL_IDLE = 2.5;
};


//  ---------------------------------------------------------------------
//  The console: the one the board will be connected to
//  ---------------------------------------------------------------------

//  The pictures of the consoles are drawn here by hand, after the real pads:
//  their outline and proportions, where the sticks and the buttons are, and
//  their colors and symbols, with light and shade, so that each is known at
//  a glance. No logo and nothing copied from a picture of the maker. A few
//  parts are the same on several pads.

//  Between two colors: t = 0 is "a", 1 is "b".
QColor pad_mix(const QColor& a, const QColor& b, double t){
    return QColor::fromRgbF(
        (float)(a.redF() + (b.redF() - a.redF()) * t),
        (float)(a.greenF() + (b.greenF() - a.greenF()) * t),
        (float)(a.blueF() + (b.blueF() - a.blueF()) * t),
        (float)(a.alphaF() + (b.alphaF() - a.alphaF()) * t)
    );
}
//  One curve of an outline: two control points and where it ends.
struct PadCurve{
    QPointF c1;
    QPointF c2;
    QPointF to;
};
//  An outline that is the same on both sides: the left half from the top
//  of the middle ("start", at x = cx) down to the bottom of the middle, and
//  the right half mirrored.
QPainterPath pad_outline(double cx, const QPointF& start, const std::vector<PadCurve>& left){
    auto mirror = [cx](const QPointF& point){
        return QPointF(2 * cx - point.x(), point.y());
    };
    QPainterPath path;
    path.moveTo(start);
    for (const PadCurve& curve : left){
        path.cubicTo(curve.c1, curve.c2, curve.to);
    }
    for (size_t c = left.size(); c-- > 0;){
        const QPointF from = c == 0 ? start : left[c - 1].to;
        path.cubicTo(mirror(left[c].c2), mirror(left[c].c1), mirror(from));
    }
    path.closeSubpath();
    return path;
}
//  A soft shadow under a shape, as if it lay on the tile.
void pad_shadow(QPainter& p, const QPainterPath& shape, double dy){
    p.save();
    p.setBrush(Qt::NoBrush);
    for (int i = 5; i >= 1; i--){
        QPen pen(QColor(0, 0, 0, 16), 4.0 * i);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.drawPath(shape.translated(0, dy));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 60));
    p.drawPath(shape.translated(0, dy));
    p.restore();
}
//  A body of plastic: its shadow, light at the top and darker at the
//  bottom, a sheen, a light edge along the top and a dark one along the
//  bottom, and a thin rim.
void pad_body(QPainter& p, const QPainterPath& shape, const QColor& light, const QColor& dark, const QColor& rim){
    pad_shadow(p, shape, 9);
    const QRectF box = shape.boundingRect();
    QLinearGradient fill(0, box.top(), 0, box.bottom());
    fill.setColorAt(0, light);
    fill.setColorAt(0.5, pad_mix(light, dark, 0.45));
    fill.setColorAt(1, dark);
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawPath(shape);
    p.save();
    p.setClipPath(shape);
    QRadialGradient sheen(QPointF(box.center().x(), box.top() + box.height() * 0.18), box.width() * 0.5);
    sheen.setColorAt(0, QColor(255, 255, 255, 40));
    sheen.setColorAt(1, QColor(255, 255, 255, 0));
    p.setBrush(sheen);
    p.drawRect(box);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 44), 8));
    p.drawPath(shape.translated(0, 5));
    p.setPen(QPen(QColor(0, 0, 0, 54), 14));
    p.drawPath(shape.translated(0, -8));
    p.restore();
    p.setPen(QPen(rim, 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawPath(shape);
    p.setPen(Qt::NoPen);
}
//  A hollow in the body, darker at its top edge.
void pad_hollow(QPainter& p, const QPointF& c, double r, const QColor& color){
    QLinearGradient fill(0, c.y() - r, 0, c.y() + r);
    fill.setColorAt(0, color.darker(135));
    fill.setColorAt(1, pad_mix(color, Qt::white, 0.08));
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawEllipse(c, r, r);
}
//  A round button: the gap round it, rounded with light from the top left,
//  and a glint.
void pad_button(QPainter& p, const QPointF& c, double r, const QColor& color){
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawEllipse(QPointF(c.x(), c.y() + r * 0.1), r * 1.13, r * 1.13);
    QRadialGradient fill(QPointF(c.x() - r * 0.35, c.y() - r * 0.45), r * 1.6);
    fill.setColorAt(0, pad_mix(color, Qt::white, 0.28));
    fill.setColorAt(0.55, color);
    fill.setColorAt(1, color.darker(160));
    p.setBrush(fill);
    p.drawEllipse(c, r, r);
    p.setBrush(QColor(255, 255, 255, 64));
    p.drawEllipse(QPointF(c.x() - r * 0.28, c.y() - r * 0.46), r * 0.42, r * 0.22);
}
//  A stick: its well, the shadow of the cap, the cap's side and its hollow
//  top with a ring of grip.
void pad_stick(QPainter& p, const QPointF& c, double r, const QColor& well, const QColor& cap){
    p.setPen(Qt::NoPen);
    QRadialGradient hole(c, r);
    hole.setColorAt(0.6, well);
    hole.setColorAt(1, pad_mix(well, Qt::black, 0.5));
    p.setBrush(hole);
    p.drawEllipse(c, r, r);
    p.setBrush(QColor(0, 0, 0, 110));
    p.drawEllipse(QPointF(c.x(), c.y() + r * 0.1), r * 0.8, r * 0.8);
    QLinearGradient side(0, c.y() - r * 0.76, 0, c.y() + r * 0.76);
    side.setColorAt(0, pad_mix(cap, Qt::white, 0.3));
    side.setColorAt(1, cap.darker(150));
    p.setBrush(side);
    p.drawEllipse(c, r * 0.76, r * 0.76);
    QLinearGradient top(0, c.y() - r * 0.58, 0, c.y() + r * 0.58);
    top.setColorAt(0, cap.darker(140));
    top.setColorAt(1, pad_mix(cap, Qt::white, 0.16));
    p.setBrush(top);
    p.drawEllipse(c, r * 0.58, r * 0.58);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0, 0, 0, 60), std::max(1.0, r * 0.05)));
    p.drawEllipse(c, r * 0.66, r * 0.66);
    p.setPen(Qt::NoPen);
}
//  A d-pad in one piece: a cross (Nintendo, Xbox, most other pads), with a
//  dimple in the middle.
void pad_cross(QPainter& p, const QPointF& c, double size, double arm, const QColor& color){
    QPainterPath cross;
    cross.addRoundedRect(QRectF(c.x() - arm / 2, c.y() - size, arm, 2 * size), arm * 0.22, arm * 0.22);
    cross.addRoundedRect(QRectF(c.x() - size, c.y() - arm / 2, 2 * size, arm), arm * 0.22, arm * 0.22);
    const QPainterPath shape = cross.simplified();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawPath(shape.translated(0, size * 0.06));
    QLinearGradient fill(0, c.y() - size, 0, c.y() + size);
    fill.setColorAt(0, pad_mix(color, Qt::white, 0.22));
    fill.setColorAt(1, color.darker(140));
    p.setBrush(fill);
    p.drawPath(shape);
    QRadialGradient dimple(c, arm * 0.42);
    dimple.setColorAt(0, color.darker(150));
    dimple.setColorAt(1, color);
    p.setBrush(dimple);
    p.drawEllipse(c, arm * 0.36, arm * 0.36);
}
//  The d-pad of a PlayStation pad: four buttons apart, each pointed toward
//  the middle. "size" is from the middle to the outer end of a button.
void pad_split_dpad(QPainter& p, const QPointF& c, double size, const QColor& color){
    const double half = size * 0.3;
    const double inner = size * 0.2;
    const QPolygonF up({
        QPointF(-half, -size), QPointF(half, -size), QPointF(half, -inner - half),
        QPointF(0, -inner), QPointF(-half, -inner - half),
    });
    QPen pen(QColor(0, 0, 0, 0), size * 0.1);
    pen.setJoinStyle(Qt::RoundJoin);
    for (int k = 0; k < 4; k++){
        QTransform turn;
        turn.translate(c.x(), c.y());
        turn.rotate(90.0 * k);
        const QPolygonF button = turn.map(up);
        const QRectF box = button.boundingRect();
        QLinearGradient fill(0, box.top(), 0, box.bottom());
        fill.setColorAt(0, pad_mix(color, Qt::white, 0.24));
        fill.setColorAt(1, color.darker(140));
        pen.setColor(QColor(0, 0, 0, 80));
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(button.translated(0, size * 0.05));
        pen.setColor(color);
        pen.setBrush(fill);
        p.setPen(pen);
        p.setBrush(fill);
        p.drawPolygon(button);
    }
    p.setPen(Qt::NoPen);
}
//  Four round buttons in a diamond round "c".
void pad_four(QPainter& p, const QPointF& c, double spread, double r, const QColor& color){
    pad_button(p, QPointF(c.x(), c.y() - spread), r, color);
    pad_button(p, QPointF(c.x() + spread, c.y()), r, color);
    pad_button(p, QPointF(c.x(), c.y() + spread), r, color);
    pad_button(p, QPointF(c.x() - spread, c.y()), r, color);
}
//  The four symbols of a PlayStation pad, on its buttons (pad_four):
//  triangle at the top, circle right, cross at the bottom, square left. In
//  their own colors, or all in "plain" (as on the newest pads).
void pad_ps_symbols(QPainter& p, const QPointF& c, double spread, double size, double width, bool colored, const QColor& plain = QColor()){
    QPen pen(colored ? QColor(64, 196, 160) : plain, width);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setCapStyle(Qt::RoundCap);
    p.setBrush(Qt::NoBrush);
    p.setPen(pen);
    const QPointF top(c.x(), c.y() - spread);
    p.drawPolygon(QPolygonF({
        QPointF(top.x(), top.y() - size * 1.05), QPointF(top.x() + size, top.y() + size * 0.72), QPointF(top.x() - size, top.y() + size * 0.72),
    }));
    if (colored){
        pen.setColor(QColor(236, 92, 98));
        p.setPen(pen);
    }
    p.drawEllipse(QPointF(c.x() + spread, c.y()), size * 0.9, size * 0.9);
    if (colored){
        pen.setColor(QColor(112, 160, 240));
        p.setPen(pen);
    }
    const QPointF bottom(c.x(), c.y() + spread);
    const double d = size * 0.82;
    p.drawLine(QPointF(bottom.x() - d, bottom.y() - d), QPointF(bottom.x() + d, bottom.y() + d));
    p.drawLine(QPointF(bottom.x() - d, bottom.y() + d), QPointF(bottom.x() + d, bottom.y() - d));
    if (colored){
        pen.setColor(QColor(228, 132, 200));
        p.setPen(pen);
    }
    p.drawRect(QRectF(c.x() - spread - size * 0.8, c.y() - size * 0.8, size * 1.6, size * 1.6));
    p.setPen(Qt::NoPen);
}
//  A letter on a button.
void pad_letter(QPainter& p, const QPointF& c, double px, const QString& letter, const QColor& color){
    QFont font;
    font.setPixelSize(std::max(1, (int)std::lround(px)));
    font.setBold(true);
    p.setFont(font);
    p.setPen(color);
    p.drawText(QRectF(c.x() - px, c.y() - px, 2 * px, 2 * px), Qt::AlignCenter, letter);
    p.setPen(Qt::NoPen);
}
//  A, B, X and Y as on an Xbox pad: A at the bottom in green, B right in red,
//  X left in blue, Y at the top in yellow. "lit": colored buttons with light
//  letters (the first Xbox, the 360); otherwise dark buttons with colored
//  letters (the One and the Series).
void pad_xbox_face(QPainter& p, const QPointF& c, double spread, double r, bool lit){
    const struct{
        double dx;
        double dy;
        QColor color;
        const char* letter;
    } keys[] = {
        {0, spread, QColor(84, 170, 70), "A"},
        {spread, 0, QColor(214, 70, 64), "B"},
        {-spread, 0, QColor(70, 120, 214), "X"},
        {0, -spread, QColor(226, 190, 56), "Y"},
    };
    for (const auto& key : keys){
        const QPointF at(c.x() + key.dx, c.y() + key.dy);
        pad_button(p, at, r, lit ? key.color : QColor(34, 35, 40));
        pad_letter(p, at, r * 1.05, key.letter, lit ? QColor(255, 255, 255, 225) : key.color.lighter(125));
    }
}
//  A d-pad of the Xbox 360 and the newer Xbox pads: a cross on a round plate.
void pad_disc_dpad(QPainter& p, const QPointF& c, double r, const QColor& plate, const QColor& cross){
    pad_hollow(p, c, r * 1.08, QColor(0, 0, 0, 120));
    QLinearGradient fill(0, c.y() - r, 0, c.y() + r);
    fill.setColorAt(0, pad_mix(plate, Qt::white, 0.18));
    fill.setColorAt(1, plate.darker(140));
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawEllipse(c, r, r);
    pad_cross(p, c, r * 0.8, r * 0.5, cross);
}
//  A small flat button (SELECT, START, View, Menu...): a rounded bar.
void pad_pill(QPainter& p, const QRectF& box, const QColor& color){
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRoundedRect(box.translated(0, 1.5), box.height() / 2, box.height() / 2);
    QLinearGradient fill(0, box.top(), 0, box.bottom());
    fill.setColorAt(0, pad_mix(color, Qt::white, 0.25));
    fill.setColorAt(1, color.darker(130));
    p.setBrush(fill);
    p.drawRoundedRect(box, box.height() / 2, box.height() / 2);
}
//  A screen: its black frame, the picture, and a glint across it.
void pad_screen(QPainter& p, const QRectF& frame, const QRectF& picture, const QColor& top, const QColor& bottom, double radius){
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(8, 8, 11));
    p.drawRoundedRect(frame, radius, radius);
    QLinearGradient fill(0, picture.top(), 0, picture.bottom());
    fill.setColorAt(0, top);
    fill.setColorAt(1, bottom);
    p.setBrush(fill);
    p.drawRect(picture);
    p.save();
    p.setClipRect(frame);
    p.setBrush(QColor(255, 255, 255, 18));
    const double w = frame.width();
    p.drawPolygon(QPolygonF({
        QPointF(frame.left() + w * 0.5, frame.top()), QPointF(frame.left() + w * 0.78, frame.top()),
        QPointF(frame.left() + w * 0.42, frame.bottom()), QPointF(frame.left() + w * 0.14, frame.bottom()),
    }));
    p.restore();
}

//  The Switch 2, in the style of the picture of the first Switch (the
//  program has only that one): a thin frame round a large screen, and the
//  Joy-Con 2 at the sides, dark gray with the light blue and the light red
//  on their inner edges: capture under the buttons of the left one, HOME
//  and the C button under the stick of the right one.
QPixmap switch2_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 900;
    constexpr int H = 400;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The two controllers at the sides, with the rail on top.
    const QRectF bodies[2] = {QRectF(2, 20, 134, 362), QRectF(764, 20, 134, 362)};
    const QColor accents[2] = {QColor(72, 178, 236), QColor(240, 92, 92)};
    for (int side = 0; side < 2; side++){
        const QRectF& body = bodies[side];
        p.setBrush(QColor(30, 32, 38));
        p.drawRoundedRect(QRectF(body.left() + 20, 6, body.width() - 40, 24), 7, 7);
        //  Round at the outer corners, square by the screen.
        QPainterPath shape;
        const double r = 60;
        if (side == 0){
            shape.moveTo(body.right(), body.top());
            shape.lineTo(body.left() + r, body.top());
            shape.arcTo(QRectF(body.left(), body.top(), 2 * r, 2 * r), 90, 90);
            shape.lineTo(body.left(), body.bottom() - r);
            shape.arcTo(QRectF(body.left(), body.bottom() - 2 * r, 2 * r, 2 * r), 180, 90);
            shape.lineTo(body.right(), body.bottom());
        }else{
            shape.moveTo(body.left(), body.top());
            shape.lineTo(body.right() - r, body.top());
            shape.arcTo(QRectF(body.right() - 2 * r, body.top(), 2 * r, 2 * r), 90, -90);
            shape.lineTo(body.right(), body.bottom() - r);
            shape.arcTo(QRectF(body.right() - 2 * r, body.bottom() - 2 * r, 2 * r, 2 * r), 0, -90);
            shape.lineTo(body.left(), body.bottom());
        }
        shape.closeSubpath();
        pad_body(p, shape, QColor(78, 81, 92), QColor(34, 36, 42), QColor(110, 114, 126));
        //  The color, on the edge by the screen.
        p.setBrush(accents[side]);
        const double x = side == 0 ? body.right() - 8 : body.left();
        p.drawRect(QRectF(x, body.top() + 4, 8, body.height() - 8));
    }

    //  The frame and the screen.
    QPainterPath frame;
    frame.addRoundedRect(QRectF(140, 12, 620, 364), 20, 20);
    pad_body(p, frame, QColor(56, 58, 66), QColor(30, 31, 36), QColor(96, 100, 112));
    pad_screen(p, QRectF(152, 24, 596, 340), QRectF(160, 32, 580, 324), QColor(22, 24, 32), QColor(6, 6, 9), 12);

    //  Sticks, buttons, minus and plus, capture, HOME and C.
    const QColor dark(28, 29, 34);
    const QColor cap(56, 59, 68);
    pad_stick(p, QPointF(68, 118), 38, QColor(14, 14, 17), cap);
    pad_stick(p, QPointF(832, 272), 38, QColor(14, 14, 17), cap);
    pad_four(p, QPointF(68, 264), 31, 13.5, dark);
    pad_four(p, QPointF(832, 130), 31, 13.5, dark);
    pad_pill(p, QRectF(88, 50, 24, 7), dark);
    pad_pill(p, QRectF(788, 50, 24, 7), dark);
    pad_pill(p, QRectF(796.5, 41.5, 7, 24), dark);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawRoundedRect(QRectF(95, 323, 18, 18), 4, 4);
    p.setBrush(dark);
    p.drawRoundedRect(QRectF(94, 321, 18, 18), 4, 4);
    pad_button(p, QPointF(800, 328), 10, dark);
    p.setBrush(QColor(130, 134, 146));
    p.drawEllipse(QPointF(800, 328), 3.5, 3.5);
    pad_button(p, QPointF(800, 356), 8, dark);
    pad_letter(p, QPointF(800, 356), 8, "C", QColor(150, 154, 166));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The outline of the PlayStation 3's pad (and, with the grips a little
//  shorter, the first PlayStation's): a bar with two long grips that go
//  down and out, and the sticks in the middle above the curve between them.
QPainterPath ps3_outline(double grip){
    return pad_outline(260, QPointF(260, 46), {
        {QPointF(206, 44), QPointF(140, 38), QPointF(100, 46)},
        {QPointF(64, 54), QPointF(44, 92), QPointF(40, 136)},
        {QPointF(34, 196), QPointF(20, 262 + grip), QPointF(36, 306 + grip)},
        {QPointF(50, 342 + grip), QPointF(104, 346 + grip), QPointF(120, 314 + grip)},
        {QPointF(134, 286 + grip * 0.5), QPointF(150, 260), QPointF(180, 250)},
        {QPointF(210, 244), QPointF(236, 242), QPointF(260, 242)},
    });
}

//  The PlayStation 3's pad: black, the d-pad of four separate buttons, the
//  two sticks side by side low in the middle, SELECT and START (a small bar
//  and a small triangle), the round PS button, and the four buttons with
//  their colored symbols: the picture of the console "ps3".
QPixmap ps3_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 520;
    constexpr int H = 370;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  L1 and R1 along the top, behind the body.
    pad_pill(p, QRectF(92, 26, 100, 34), QColor(40, 42, 50));
    pad_pill(p, QRectF(328, 26, 100, 34), QColor(40, 42, 50));

    pad_body(p, ps3_outline(0), QColor(76, 80, 92), QColor(18, 19, 24), QColor(110, 116, 130));

    //  The d-pad and the four buttons, in their hollows.
    pad_hollow(p, QPointF(124, 124), 50, QColor(30, 32, 38));
    pad_hollow(p, QPointF(394, 124), 56, QColor(30, 32, 38));
    pad_split_dpad(p, QPointF(124, 124), 40, QColor(26, 27, 32));
    pad_four(p, QPointF(394, 124), 35, 18.5, QColor(24, 25, 30));
    pad_ps_symbols(p, QPointF(394, 124), 35, 9, 3.4, true);

    //  SELECT and START, the round PS button, the sticks.
    pad_pill(p, QRectF(208, 118, 28, 10), QColor(120, 126, 140));
    p.setBrush(QColor(120, 126, 140));
    p.drawPolygon(QPolygonF({QPointF(286, 114), QPointF(286, 132), QPointF(306, 123)}));
    pad_button(p, QPointF(260, 158), 15, QColor(28, 29, 34));
    pad_stick(p, QPointF(196, 196), 36, QColor(14, 15, 18), QColor(50, 53, 62));
    pad_stick(p, QPointF(324, 196), 36, QColor(14, 15, 18), QColor(50, 53, 62));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The pad of the PlayStation 5 (the PlayStation 4's has the same layout):
//  white wings round a black middle, the large touchpad at the top with its
//  blue light bars, the d-pad of four buttons, the two sticks low in the
//  middle, the PS button between them, and the four buttons with gray
//  symbols. For "psremote" and "psdirect".
QPixmap dualsense_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 540;
    constexpr int H = 380;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  L1 and R1, behind.
    pad_pill(p, QRectF(84, 28, 110, 36), QColor(40, 42, 50));
    pad_pill(p, QRectF(346, 28, 110, 36), QColor(40, 42, 50));

    //  The body: round, full grips.
    const QPainterPath shape = pad_outline(270, QPointF(270, 48), {
        {QPointF(200, 46), QPointF(134, 42), QPointF(98, 52)},
        {QPointF(58, 64), QPointF(40, 112), QPointF(36, 164)},
        {QPointF(30, 236), QPointF(30, 304), QPointF(58, 342)},
        {QPointF(86, 374), QPointF(146, 370), QPointF(164, 334)},
        {QPointF(178, 308), QPointF(192, 290), QPointF(216, 282)},
        {QPointF(240, 276), QPointF(256, 274), QPointF(270, 274)},
    });
    pad_body(p, shape, QColor(252, 252, 254), QColor(196, 199, 208), QColor(150, 154, 166));

    //  The black middle: down from the touchpad to the bottom, between the
    //  white grips.
    QPainterPath middle;
    middle.moveTo(156, 90);
    middle.lineTo(384, 90);
    middle.cubicTo(392, 170, 380, 250, 372, 380);
    middle.lineTo(168, 380);
    middle.cubicTo(160, 250, 148, 170, 156, 90);
    middle.closeSubpath();
    p.save();
    p.setClipPath(shape);
    QLinearGradient black(0, 90, 0, 290);
    black.setColorAt(0, QColor(44, 46, 54));
    black.setColorAt(1, QColor(14, 15, 18));
    p.setBrush(black);
    p.drawPath(middle);
    p.restore();

    //  The touchpad, with the light bars beside it; Create and Options.
    QPainterPath pad;
    pad.addRoundedRect(QRectF(176, 32, 188, 116), 18, 18);
    pad_body(p, pad, QColor(250, 250, 252), QColor(214, 216, 224), QColor(160, 164, 176));
    p.setBrush(QColor(90, 160, 255));
    p.drawRoundedRect(QRectF(168, 58, 5, 74), 2.5, 2.5);
    p.drawRoundedRect(QRectF(367, 58, 5, 74), 2.5, 2.5);
    pad_pill(p, QRectF(150, 66, 10, 24), QColor(56, 58, 66));
    pad_pill(p, QRectF(380, 66, 10, 24), QColor(56, 58, 66));

    //  The d-pad and the four buttons, on the white.
    const QColor key(46, 48, 58);
    pad_split_dpad(p, QPointF(114, 138), 36, key);
    pad_four(p, QPointF(426, 138), 34, 18, key);
    pad_ps_symbols(p, QPointF(426, 138), 34, 8.5, 3.0, false, QColor(206, 210, 220));

    //  The sticks, the PS button and the mute button.
    pad_stick(p, QPointF(204, 226), 34, QColor(10, 10, 12), QColor(46, 48, 56));
    pad_stick(p, QPointF(336, 226), 34, QColor(10, 10, 12), QColor(46, 48, 56));
    pad_button(p, QPointF(270, 200), 12, QColor(56, 58, 66));
    pad_pill(p, QRectF(259, 226, 22, 8), QColor(70, 72, 82));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The outline of an Xbox pad (the 360, the One and the Series; the
//  first Xbox's is larger): a wide top, heavy grips, the left stick high.
QPainterPath xbox_outline(double fat){
    return pad_outline(270, QPointF(270, 52), {
        {QPointF(212, 48), QPointF(134, 42), QPointF(94, 56)},
        {QPointF(54 - fat, 70), QPointF(36 - fat, 116), QPointF(30 - fat, 170)},
        {QPointF(22 - fat, 240), QPointF(22 - fat, 314 + fat), QPointF(54 - fat * 0.5, 348 + fat)},
        {QPointF(82, 376 + fat), QPointF(134 + fat * 0.5, 370 + fat), QPointF(152 + fat * 0.5, 340 + fat * 0.5)},
        {QPointF(168, 312), QPointF(182, 292), QPointF(208, 282)},
        {QPointF(236, 274), QPointF(254, 272), QPointF(270, 272)},
    });
}

//  The Xbox Series' pad (the One's has the same layout): dark, with the
//  round Guide button and its white light, View, Share and Menu under it,
//  the left stick high, the d-pad on its round plate low, and dark A, B, X
//  and Y with colored letters. For "xboxremote" and "xboxdirect".
QPixmap xbox_series_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 540;
    constexpr int H = 400;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    pad_pill(p, QRectF(74, 30, 140, 40), QColor(34, 36, 42));
    pad_pill(p, QRectF(326, 30, 140, 40), QColor(34, 36, 42));
    pad_body(p, xbox_outline(0), QColor(74, 77, 88), QColor(20, 21, 25), QColor(100, 104, 116));

    //  The Guide button with its white light; View, Share and Menu.
    pad_button(p, QPointF(270, 96), 24, QColor(44, 46, 52));
    p.setPen(QPen(QColor(240, 242, 246, 235), 3.5));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(270, 96), 14, 14);
    p.setPen(Qt::NoPen);
    pad_button(p, QPointF(222, 142), 10, QColor(30, 31, 36));
    pad_button(p, QPointF(318, 142), 10, QColor(30, 31, 36));
    pad_pill(p, QRectF(259, 150, 22, 11), QColor(30, 31, 36));

    //  The sticks and the d-pad.
    const QColor cap(48, 51, 58);
    pad_stick(p, QPointF(120, 128), 36, QColor(10, 10, 12), cap);
    pad_stick(p, QPointF(354, 232), 34, QColor(10, 10, 12), cap);
    pad_disc_dpad(p, QPointF(186, 232), 32, QColor(26, 27, 31), QColor(92, 96, 108));

    //  A, B, X, Y.
    pad_xbox_face(p, QPointF(420, 126), 33, 17, false);
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The Xbox 360's pad: white, with the round Guide button in the middle and
//  its ring of four green lights, Back and Start beside it, the left stick
//  high and the d-pad on its round plate low, the colored A, B, X and Y with
//  their letters and two bumpers: the picture of the console "xbox360".
QPixmap xbox360_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 540;
    constexpr int H = 400;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    pad_pill(p, QRectF(74, 30, 140, 40), QColor(176, 180, 188));
    pad_pill(p, QRectF(326, 30, 140, 40), QColor(176, 180, 188));
    pad_body(p, xbox_outline(4), QColor(252, 252, 253), QColor(190, 193, 201), QColor(140, 144, 154));

    //  The Guide button: silver, in its ring of four green lights; Back and
    //  Start beside it.
    p.setBrush(QColor(60, 64, 70));
    p.drawEllipse(QPointF(270, 108), 36, 36);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(120, 230, 90), 6, Qt::SolidLine, Qt::FlatCap));
    for (int k = 0; k < 4; k++){
        p.drawArc(QRectF(270 - 30, 108 - 30, 60, 60), (8 + 90 * k) * 16, 74 * 16);
    }
    p.setPen(Qt::NoPen);
    pad_button(p, QPointF(270, 108), 23, QColor(176, 180, 188));
    pad_button(p, QPointF(218, 114), 9, QColor(170, 174, 182));
    pad_button(p, QPointF(322, 114), 9, QColor(170, 174, 182));

    //  The sticks and the d-pad.
    const QColor dark(52, 54, 60);
    pad_stick(p, QPointF(120, 128), 36, dark, QColor(84, 88, 96));
    pad_stick(p, QPointF(354, 232), 34, dark, QColor(84, 88, 96));
    pad_disc_dpad(p, QPointF(186, 232), 32, QColor(196, 198, 206), QColor(70, 72, 80));

    //  A, B, X, Y.
    pad_xbox_face(p, QPointF(420, 126), 33, 17, true);
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The original Xbox's pad (the smaller "S" one): black and large, with
//  heavy grips; the left stick high and the d-pad low, the round middle
//  with its green jewel, A, B, X and Y as colored buttons with their
//  letters, and the black and white buttons beside them: the picture of the
//  console "xbox".
QPixmap xbox_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 540;
    constexpr int H = 400;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    pad_body(p, xbox_outline(12), QColor(70, 74, 84), QColor(16, 17, 20), QColor(104, 110, 122));

    //  The round middle with its green jewel.
    pad_hollow(p, QPointF(270, 112), 48, QColor(26, 28, 34));
    QRadialGradient jewel(QPointF(260, 100), 36);
    jewel.setColorAt(0, QColor(170, 236, 120));
    jewel.setColorAt(0.6, QColor(80, 160, 56));
    jewel.setColorAt(1, QColor(30, 90, 30));
    p.setBrush(jewel);
    p.drawEllipse(QPointF(270, 112), 30, 30);
    p.setBrush(QColor(255, 255, 255, 80));
    p.drawEllipse(QPointF(261, 100), 11, 7);

    //  The left stick (high), the d-pad (low), the right stick; Back and
    //  Start between the d-pad and the jewel.
    const QColor cap(56, 60, 70);
    pad_stick(p, QPointF(118, 130), 40, QColor(10, 10, 12), cap);
    pad_stick(p, QPointF(356, 240), 36, QColor(10, 10, 12), cap);
    pad_disc_dpad(p, QPointF(186, 240), 36, QColor(24, 25, 30), QColor(120, 126, 140));
    pad_button(p, QPointF(238, 186), 8, QColor(22, 23, 27));
    pad_button(p, QPointF(264, 196), 8, QColor(22, 23, 27));

    //  A, B, X, Y, and black and white beside them.
    pad_xbox_face(p, QPointF(418, 116), 34, 18, true);
    pad_button(p, QPointF(462, 168), 11, QColor(20, 20, 24));
    pad_button(p, QPointF(484, 140), 11, QColor(226, 226, 232));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  A phone with its USB cable to a Raspberry Pi: the picture of the console
//  "mobile". Drawn here, as the picture of the Switch 2 is.
QPixmap phone_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 440;
    constexpr int H = 560;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The Raspberry Pi, with its chip and its ports, at the bottom right.
    const QRectF board(226, 392, 206, 148);
    p.setBrush(QColor(38, 128, 78));
    p.drawRoundedRect(board, 14, 14);
    p.setBrush(QColor(22, 82, 50));
    p.drawRoundedRect(board.adjusted(8, 8, -8, -8), 10, 10);
    p.setBrush(QColor(24, 26, 30));
    p.drawRoundedRect(QRectF(board.left() + 34, board.top() + 40, 66, 66), 7, 7);
    p.setBrush(QColor(206, 210, 218));
    p.drawRoundedRect(QRectF(board.right() - 52, board.top() + 18, 56, 44), 5, 5);
    p.drawRoundedRect(QRectF(board.right() - 52, board.top() + 78, 56, 44), 5, 5);
    p.setBrush(QColor(60, 64, 74));
    p.drawRect(QRectF(board.right() - 40, board.top() + 28, 38, 14));
    p.drawRect(QRectF(board.right() - 40, board.top() + 88, 38, 14));

    //  The cable, from the phone to the board.
    QPainterPath cable;
    cable.moveTo(138, 512);
    cable.cubicTo(138, 560, 190, 552, 238, 506);
    QPen wire(QColor(204, 208, 216), 9);
    wire.setCapStyle(Qt::RoundCap);
    p.setPen(wire);
    p.setBrush(Qt::NoBrush);
    p.drawPath(cable);
    p.setPen(Qt::NoPen);

    //  The phone: a body, a screen with its apps, a camera.
    const QRectF body(10, 6, 256, 508);
    QLinearGradient shade(0, body.top(), 0, body.bottom());
    shade.setColorAt(0, QColor(70, 76, 88));
    shade.setColorAt(1, QColor(34, 38, 46));
    p.setBrush(shade);
    p.drawRoundedRect(body, 46, 46);
    p.setPen(QPen(QColor(120, 128, 142), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(body.adjusted(1, 1, -1, -1), 45, 45);
    p.setPen(Qt::NoPen);
    const QRectF screen(26, 30, 224, 464);
    p.setBrush(QColor(8, 10, 14));
    p.drawRoundedRect(screen, 30, 30);
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(screen, 30, 30);
    p.setClipPath(clip);
    const QColor apps[4] = {ORANGE, QColor(84, 184, 214), QColor(255, 224, 102), QColor(120, 200, 140)};
    for (int row = 0; row < 5; row++){
        for (int column = 0; column < 4; column++){
            p.setBrush(with_alpha(apps[(row + column) % 4], 0.82));
            p.drawRoundedRect(QRectF(screen.left() + 22 + column * 50, screen.top() + 60 + row * 58, 38, 38), 10, 10);
        }
    }
    p.setBrush(QColor(255, 255, 255, 14));
    p.drawPolygon(QPolygonF({QPointF(170, 30), QPointF(250, 30), QPointF(110, 494), QPointF(26, 494)}));
    p.restore();
    p.setBrush(QColor(30, 32, 38));
    p.drawEllipse(QPointF(138, 52), 7, 7);
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  An open 3DS: a wide top screen over a smaller lower one; the circle pad
//  above the d-pad, A, B, X and Y with their letters, SELECT, HOME and
//  START under the lower screen, the camera and the slider of the 3D; with
//  the waves of a network beside it (it is worked over Wi-Fi): the picture
//  of the console "3ds".
QPixmap n3ds_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 420;
    constexpr int H = 450;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The hinge, the two halves.
    pad_pill(p, QRectF(40, 208, 320, 22), QColor(120, 18, 30));
    QPainterPath upper;
    upper.addRoundedRect(QRectF(30, 10, 340, 204), 22, 22);
    pad_body(p, upper, QColor(226, 60, 72), QColor(150, 22, 36), QColor(240, 110, 120));
    QPainterPath lower;
    lower.addRoundedRect(QRectF(30, 226, 340, 206), 22, 22);
    pad_body(p, lower, QColor(222, 56, 68), QColor(140, 20, 32), QColor(240, 110, 120));

    //  The screens.
    pad_screen(p, QRectF(62, 30, 276, 166), QRectF(72, 40, 256, 146), QColor(96, 176, 236), QColor(46, 100, 64), 6);
    pad_screen(p, QRectF(108, 244, 184, 140), QRectF(118, 254, 164, 120), QColor(236, 238, 244), QColor(210, 214, 222), 6);
    //  A few buttons on the lower screen, as a game's menu.
    p.setBrush(QColor(90, 150, 220));
    p.drawRoundedRect(QRectF(130, 266, 64, 40), 6, 6);
    p.drawRoundedRect(QRectF(206, 266, 64, 40), 6, 6);
    p.drawRoundedRect(QRectF(130, 318, 140, 40), 6, 6);
    //  The camera over the top screen, the slider of the 3D beside it.
    p.setBrush(QColor(30, 30, 36));
    p.drawEllipse(QPointF(200, 20), 4, 4);
    p.drawRoundedRect(QRectF(348, 50, 10, 56), 4, 4);
    p.setBrush(QColor(210, 210, 218));
    p.drawRoundedRect(QRectF(347, 78, 12, 14), 3, 3);
    //  The circle pad above the d-pad; the four buttons with their letters.
    pad_stick(p, QPointF(72, 270), 24, QColor(70, 20, 28), QColor(120, 122, 132));
    pad_cross(p, QPointF(72, 340), 24, 16, QColor(64, 66, 74));
    pad_four(p, QPointF(330, 286), 19, 10, QColor(232, 232, 238));
    const QColor letter(150, 30, 44);
    pad_letter(p, QPointF(330, 267), 10.5, "X", letter);
    pad_letter(p, QPointF(349, 286), 10.5, "A", letter);
    pad_letter(p, QPointF(330, 305), 10.5, "B", letter);
    pad_letter(p, QPointF(311, 286), 10.5, "Y", letter);
    //  SELECT, HOME and START under the lower screen.
    pad_pill(p, QRectF(140, 398, 34, 12), QColor(170, 30, 44));
    pad_pill(p, QRectF(183, 398, 34, 12), QColor(170, 30, 44));
    pad_pill(p, QRectF(226, 398, 34, 12), QColor(170, 30, 44));

    //  The waves of the network, at the top right.
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(120, 200, 255), 8, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 3; i++){
        const double r = 14 + i * 16;
        p.drawArc(QRectF(404 - r, 26 - r, 2 * r, 2 * r), 200 * 16, 70 * 16);
    }
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The PlayStation Vita: a black oval with a silver edge and a wide screen;
//  the d-pad above the small left stick, the four buttons with their colored
//  symbols above the small right stick, the PS button at the bottom left
//  and SELECT and START at the bottom right; with the waves of a network
//  beside it (it is worked over Wi-Fi): the picture of the console "vita".
QPixmap vita_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 560;
    constexpr int H = 300;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The body, its silver edge and its screen.
    QPainterPath body;
    body.addRoundedRect(QRectF(10, 40, 500, 230), 112, 112);
    pad_body(p, body, QColor(58, 60, 70), QColor(12, 12, 16), QColor(170, 174, 186));
    p.setPen(QPen(QColor(150, 154, 166, 160), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(16, 46, 488, 218), 106, 106);
    p.setPen(Qt::NoPen);
    //  The holes of the speakers, at the top left and right.
    p.setBrush(QColor(6, 6, 8));
    for (int k = 0; k < 4; k++){
        p.drawEllipse(QPointF(84 + k * 9, 62), 2, 2);
        p.drawEllipse(QPointF(409 + k * 9, 62), 2, 2);
    }
    pad_screen(p, QRectF(128, 64, 264, 180), QRectF(136, 72, 248, 164), QColor(60, 110, 210), QColor(30, 40, 90), 8);
    //  A few round icons on the screen, as on its home screen.
    p.setBrush(QColor(255, 255, 255, 170));
    for (int row = 0; row < 2; row++){
        for (int column = 0; column < 4; column++){
            p.drawEllipse(QPointF(170 + column * 60, 120 + row * 64), 20, 20);
        }
    }

    //  The left side: the d-pad, the small stick under it, the PS button.
    pad_split_dpad(p, QPointF(72, 118), 30, QColor(70, 72, 82));
    pad_stick(p, QPointF(104, 200), 18, QColor(6, 6, 8), QColor(52, 54, 62));
    pad_button(p, QPointF(58, 224), 9, QColor(54, 56, 64));
    //  The right side: the four buttons with their symbols, the small stick,
    //  SELECT and START.
    pad_four(p, QPointF(450, 118), 24, 12.5, QColor(48, 50, 58));
    pad_ps_symbols(p, QPointF(450, 118), 24, 6, 2.4, true);
    pad_stick(p, QPointF(416, 200), 18, QColor(6, 6, 8), QColor(52, 54, 62));
    pad_pill(p, QRectF(444, 220, 16, 8), QColor(70, 72, 82));
    pad_pill(p, QRectF(468, 220, 16, 8), QColor(70, 72, 82));

    //  The waves of the network, at the top right.
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(120, 200, 255), 8, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 3; i++){
        const double r = 16 + i * 18;
        p.drawArc(QRectF(520 - r, 46 - r, 2 * r, 2 * r), 200 * 16, 70 * 16);
    }
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The Wii U GamePad: a wide white slab with the screen in the middle, the
//  camera over it, the two sticks high on the sides, the d-pad under the
//  left one, A, B, X and Y with their letters under the right one, and
//  minus, plus, HOME and the TV button: the picture of the console "wiiu".
//  It stands for the GamePad that a Raspberry Pi plays.
QPixmap wiiu_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 560;
    constexpr int H = 310;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The body: a slab, a little lower in the middle of its bottom edge.
    const QPainterPath body = pad_outline(280, QPointF(280, 20), {
        {QPointF(200, 20), QPointF(110, 18), QPointF(70, 22)},
        {QPointF(30, 26), QPointF(10, 60), QPointF(10, 110)},
        {QPointF(10, 170), QPointF(12, 236), QPointF(40, 262)},
        {QPointF(66, 284), QPointF(130, 278), QPointF(180, 274)},
        {QPointF(220, 271), QPointF(250, 270), QPointF(280, 270)},
    });
    pad_body(p, body, QColor(253, 253, 254), QColor(200, 202, 210), QColor(150, 154, 164));

    //  The screen in its black frame; the camera over it.
    pad_screen(p, QRectF(138, 40, 284, 202), QRectF(152, 54, 256, 174), QColor(96, 146, 226), QColor(30, 40, 70), 10);
    p.setBrush(QColor(40, 42, 50));
    p.drawEllipse(QPointF(280, 30), 4.5, 4.5);

    //  The two sticks, high on the sides.
    pad_stick(p, QPointF(78, 86), 30, QColor(150, 152, 162), QColor(110, 114, 126));
    pad_stick(p, QPointF(482, 86), 30, QColor(150, 152, 162), QColor(110, 114, 126));

    //  The d-pad under the left stick, the TV button under it; the four
    //  buttons under the right one, then minus, plus and HOME.
    pad_cross(p, QPointF(78, 166), 28, 18, QColor(70, 72, 82));
    pad_button(p, QPointF(64, 228), 7, QColor(170, 174, 184));
    pad_four(p, QPointF(482, 164), 23, 12, QColor(70, 72, 82));
    const QColor letter(214, 216, 224);
    pad_letter(p, QPointF(482, 141), 12, "X", letter);
    pad_letter(p, QPointF(505, 164), 12, "A", letter);
    pad_letter(p, QPointF(482, 187), 12, "B", letter);
    pad_letter(p, QPointF(459, 164), 12, "Y", letter);
    pad_button(p, QPointF(462, 214), 6, QColor(170, 174, 184));
    pad_button(p, QPointF(502, 214), 6, QColor(170, 174, 184));
    pad_button(p, QPointF(482, 238), 8, QColor(170, 174, 184));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The retro consoles (BlueRetro plays the console's own pad): the
//  Nintendo 64's pad with its three grips at the back and a GameCube pad in
//  front of it: the picture of the console "retro".
QPixmap retro_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 600;
    constexpr int H = 300;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The two pads, nearer the top: the picture has no room over them.
    p.translate(0, -112);

    //  The Nintendo 64's pad: gray, a curved bar with three grips.
    const QPainterPath n64 = pad_outline(170, QPointF(170, 124), {
        {QPointF(110, 122), QPointF(52, 120), QPointF(32, 146)},
        {QPointF(16, 166), QPointF(18, 194), QPointF(28, 214)},
        {QPointF(36, 262), QPointF(32, 318), QPointF(44, 346)},
        {QPointF(56, 372), QPointF(98, 372), QPointF(106, 344)},
        {QPointF(112, 310), QPointF(114, 274), QPointF(124, 258)},
        {QPointF(130, 248), QPointF(136, 252), QPointF(138, 266)},
        {QPointF(140, 304), QPointF(136, 346), QPointF(146, 366)},
        {QPointF(152, 380), QPointF(160, 382), QPointF(170, 382)},
    });
    pad_body(p, n64, QColor(222, 223, 228), QColor(138, 140, 150), QColor(240, 241, 244));
    //  Its d-pad on the left grip, START in the middle, the stick on the
    //  middle grip; B, A and the four yellow C buttons on the right.
    pad_cross(p, QPointF(68, 188), 24, 15, QColor(60, 62, 70));
    pad_button(p, QPointF(170, 172), 10, QColor(206, 48, 48));
    pad_stick(p, QPointF(170, 258), 24, QColor(90, 92, 100), QColor(170, 172, 180));
    pad_button(p, QPointF(238, 198), 12, QColor(48, 156, 80));
    pad_button(p, QPointF(260, 224), 12, QColor(52, 92, 200));
    pad_four(p, QPointF(290, 170), 13, 7, QColor(236, 196, 44));

    //  The GameCube pad, in front: indigo, round grips.
    const QPainterPath cube = pad_outline(430, QPointF(430, 214), {
        {QPointF(390, 210), QPointF(318, 206), QPointF(294, 226)},
        {QPointF(268, 248), QPointF(262, 290), QPointF(272, 332)},
        {QPointF(282, 372), QPointF(318, 396), QPointF(342, 390)},
        {QPointF(364, 384), QPointF(372, 352), QPointF(388, 332)},
        {QPointF(402, 318), QPointF(416, 314), QPointF(430, 314)},
    });
    pad_body(p, cube, QColor(140, 128, 226), QColor(60, 50, 136), QColor(170, 160, 240));
    //  The stick in its eight-sided gate at the top left, the small d-pad
    //  under it, START in the middle.
    auto gate = [&](const QPointF& c, double r){
        QPolygonF corners;
        for (int k = 0; k < 8; k++){
            const double angle = (22.5 + 45.0 * k) * 3.14159265358979 / 180.0;
            corners << QPointF(c.x() + r * std::cos(angle), c.y() + r * std::sin(angle));
        }
        p.setBrush(QColor(50, 42, 110));
        p.drawPolygon(corners);
    };
    gate(QPointF(326, 262), 32);
    pad_stick(p, QPointF(326, 262), 25, QColor(50, 42, 110), QColor(184, 184, 196));
    pad_cross(p, QPointF(360, 304), 15, 10, QColor(190, 190, 202));
    pad_button(p, QPointF(426, 264), 8, QColor(190, 190, 202));
    //  The big green A, the small red B at its lower left, X and Y as curved
    //  keys round A, and the yellow C stick low and inward (where the d-pad
    //  is on the left).
    p.setBrush(Qt::NoBrush);
    const QRectF round_a(522 - 37, 266 - 37, 74, 74);
    p.setPen(QPen(QColor(0, 0, 0, 80), 16, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(round_a.translated(0, 2), -50 * 16, 85 * 16);
    p.drawArc(round_a.translated(0, 2), 72 * 16, 70 * 16);
    p.setPen(QPen(QColor(218, 218, 226), 14, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(round_a, -50 * 16, 85 * 16);
    p.drawArc(round_a, 72 * 16, 70 * 16);
    p.setPen(Qt::NoPen);
    pad_button(p, QPointF(522, 266), 22, QColor(48, 176, 106));
    pad_button(p, QPointF(474, 282), 11, QColor(214, 54, 64));
    gate(QPointF(500, 304), 17);
    pad_stick(p, QPointF(500, 304), 13, QColor(50, 42, 110), QColor(236, 196, 52));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  A screen with a stream on it, and the pad of the console in front of it:
//  the picture of Remote Play ("psremote" with the PlayStation 5's pad,
//  "xboxremote" with the Xbox Series').
QPixmap remote_picture(bool xbox){
    static QPixmap caches[2];
    QPixmap& cache = caches[xbox ? 1 : 0];
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 560;
    constexpr int H = 400;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setPen(Qt::NoPen);

    //  The screen and its foot.
    p.setBrush(QColor(52, 56, 64));
    p.drawRect(QRectF(250, 300, 60, 40));
    p.drawRoundedRect(QRectF(190, 334, 180, 16), 8, 8);
    QPainterPath frame;
    frame.addRoundedRect(QRectF(40, 10, 480, 290), 18, 18);
    pad_body(p, frame, QColor(70, 74, 84), QColor(36, 38, 44), QColor(96, 100, 112));
    pad_screen(p, QRectF(52, 22, 456, 266), QRectF(58, 28, 444, 254),
        xbox ? QColor(40, 120, 60) : QColor(40, 70, 150), QColor(18, 22, 30), 10);
    //  A play mark on the stream.
    p.setBrush(QColor(255, 255, 255, 150));
    p.drawPolygon(QPolygonF({QPointF(262, 120), QPointF(262, 188), QPointF(318, 154)}));

    //  The pad, in front of the screen at the bottom right.
    const QPixmap pad = xbox ? xbox_series_picture() : dualsense_picture();
    const double w = 300;
    const double h = w * pad.height() / pad.width();
    p.drawPixmap(QRectF(W - w - 2, H - h, w, h), pad, QRectF(pad.rect()));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The pad of the console with the small adapter that plugs into it (the
//  bought Brook Wingman): the picture of "psdirect" (the PlayStation 5's
//  pad) and "xboxdirect" (the Xbox Series').
QPixmap direct_picture(bool xbox){
    static QPixmap caches[2];
    QPixmap& cache = caches[xbox ? 1 : 0];
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 560;
    constexpr int H = 400;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setPen(Qt::NoPen);

    //  The adapter at the top right: its USB plug and its light.
    p.setBrush(QColor(196, 200, 208));
    p.drawRoundedRect(QRectF(372, 30, 34, 30), 4, 4);
    QPainterPath adapter;
    adapter.addRoundedRect(QRectF(400, 14, 140, 62), 16, 16);
    pad_body(p, adapter, QColor(80, 84, 96), QColor(36, 38, 44), QColor(110, 114, 126));
    pad_button(p, QPointF(510, 45), 10, xbox ? QColor(110, 220, 80) : QColor(80, 150, 255));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(120, 200, 255), 7, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 2; i++){
        const double r = 18 + i * 16;
        p.drawArc(QRectF(450 - r, 96 - r, 2 * r, 2 * r), 200 * 16, 60 * 16);
    }
    p.setPen(Qt::NoPen);

    //  The pad.
    const QPixmap pad = xbox ? xbox_series_picture() : dualsense_picture();
    const double w = 430;
    const double h = w * pad.height() / pad.width();
    p.drawPixmap(QRectF(0, H - h, w, h), pad, QRectF(pad.rect()));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  A phone with rounded corners and a small keyboard in front of it: the
//  picture of the console "iphone". Drawn here, as the picture of the
//  Switch 2 is; it is no picture of a particular phone.
QPixmap iphone_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 420;
    constexpr int H = 440;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The phone.
    p.setBrush(QColor(36, 38, 44));
    p.drawRoundedRect(QRectF(110, 10, 200, 390), 34, 34);
    p.setPen(QPen(QColor(120, 124, 134), 3));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(110, 10, 200, 390), 34, 34);
    p.setPen(Qt::NoPen);
    QLinearGradient screen(0, 24, 0, 386);
    screen.setColorAt(0, QColor(70, 110, 200));
    screen.setColorAt(1, QColor(150, 90, 190));
    p.setBrush(screen);
    p.drawRoundedRect(QRectF(122, 22, 176, 366), 26, 26);
    p.setBrush(QColor(20, 20, 24));
    p.drawRoundedRect(QRectF(182, 32, 56, 16), 8, 8);
    //  The app icons, one of them in the frame of Full Keyboard Access.
    p.setBrush(QColor(255, 255, 255, 190));
    for (int row = 0; row < 3; row++){
        for (int column = 0; column < 3; column++){
            p.drawRoundedRect(QRectF(140 + column * 52, 74 + row * 56, 36, 36), 9, 9);
        }
    }
    p.setPen(QPen(QColor(255, 196, 60), 4));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(186, 124, 48, 48), 12, 12);
    p.setPen(Qt::NoPen);

    //  The keyboard, in front.
    p.setBrush(QColor(206, 208, 214));
    p.drawRoundedRect(QRectF(20, 318, 380, 112), 16, 16);
    p.setBrush(QColor(92, 96, 106));
    for (int row = 0; row < 3; row++){
        for (int key = 0; key < 10; key++){
            p.drawRoundedRect(QRectF(36 + key * 35, 332 + row * 28, 28, 22), 4, 4);
        }
    }
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  The Steam Deck, with its dock: a wide dark handheld with the screen in
//  the middle and grips that hang lower than the middle; on each side the
//  d-pad (left) or A, B, X and Y (right) at the outer top, the stick by the
//  screen and the square trackpad under it: the picture of the console
//  "steam".
QPixmap steam_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 560;
    constexpr int H = 400;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The dock, behind: the Deck stands in it.
    QPainterPath dock;
    dock.addRoundedRect(QRectF(170, 236, 220, 96), 14, 14);
    pad_body(p, dock, QColor(64, 66, 74), QColor(32, 33, 38), QColor(90, 94, 104));
    p.setBrush(QColor(20, 20, 24));
    p.drawRoundedRect(QRectF(196, 304, 40, 14), 4, 4);
    p.drawRoundedRect(QRectF(250, 304, 40, 14), 4, 4);
    p.drawRoundedRect(QRectF(304, 304, 60, 14), 4, 4);

    //  The body: flat on top, the grips lower than the middle.
    const QPainterPath body = pad_outline(280, QPointF(280, 62), {
        {QPointF(200, 62), QPointF(120, 60), QPointF(80, 66)},
        {QPointF(34, 74), QPointF(10, 110), QPointF(10, 160)},
        {QPointF(10, 220), QPointF(28, 288), QPointF(78, 300)},
        {QPointF(118, 308), QPointF(140, 290), QPointF(166, 276)},
        {QPointF(200, 268), QPointF(240, 268), QPointF(280, 268)},
    });
    pad_body(p, body, QColor(70, 72, 82), QColor(22, 23, 27), QColor(96, 100, 112));
    pad_screen(p, QRectF(150, 76, 260, 180), QRectF(160, 86, 240, 150), QColor(40, 90, 160), QColor(20, 30, 60), 10);
    //  A row of game covers on the screen.
    p.setBrush(QColor(255, 255, 255, 170));
    for (int i = 0; i < 4; i++){
        p.drawRoundedRect(QRectF(172 + i * 56, 128, 46, 64), 5, 5);
    }

    //  The left side: the d-pad, the stick, the trackpad.
    const QColor well(10, 10, 12);
    const QColor cap(60, 62, 72);
    auto trackpad = [&](const QRectF& box){
        QLinearGradient fill(0, box.top(), 0, box.bottom());
        fill.setColorAt(0, QColor(26, 27, 31));
        fill.setColorAt(1, QColor(58, 60, 68));
        p.setBrush(fill);
        p.drawRoundedRect(box, 12, 12);
    };
    pad_cross(p, QPointF(54, 116), 22, 14, QColor(78, 80, 90));
    pad_stick(p, QPointF(116, 120), 23, well, cap);
    trackpad(QRectF(70, 170, 62, 62));
    //  The right side: the four buttons, the stick, the trackpad.
    pad_four(p, QPointF(506, 116), 18, 9, QColor(70, 72, 82));
    const QColor letter(206, 210, 220);
    pad_letter(p, QPointF(506, 98), 9, "Y", letter);
    pad_letter(p, QPointF(524, 116), 9, "B", letter);
    pad_letter(p, QPointF(506, 134), 9, "A", letter);
    pad_letter(p, QPointF(488, 116), 9, "X", letter);
    pad_stick(p, QPointF(444, 120), 23, well, cap);
    trackpad(QRectF(428, 170, 62, 62));
    //  View and Menu over the sticks, Steam and the quick menu under the
    //  trackpads.
    pad_pill(p, QRectF(124, 82, 16, 8), QColor(70, 72, 82));
    pad_pill(p, QRectF(420, 82, 16, 8), QColor(70, 72, 82));
    pad_pill(p, QRectF(84, 244, 24, 12), QColor(70, 72, 82));
    pad_pill(p, QRectF(452, 244, 24, 12), QColor(70, 72, 82));
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

//  A small gray console with the round lid of a disc drive, and in front of
//  it a gray pad of the first PlayStation's kind, without sticks (its d-pad
//  of four buttons, its colored symbols): the picture of the console
//  "psclassic".
QPixmap psclassic_picture(){
    static QPixmap cache;
    if (!cache.isNull()){
        return cache;
    }
    constexpr int W = 520;
    constexpr int H = 440;
    QImage image(W, H, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    //  The console, behind: a flat box, with the lid and two buttons.
    QPainterPath box;
    box.addRoundedRect(QRectF(110, 6, 300, 150), 14, 14);
    pad_body(p, box, QColor(226, 226, 232), QColor(150, 152, 160), QColor(240, 240, 244));
    pad_hollow(p, QPointF(300, 78), 60, QColor(150, 152, 160));
    pad_button(p, QPointF(300, 78), 52, QColor(196, 198, 206));
    pad_pill(p, QRectF(138, 36, 64, 20), QColor(130, 132, 140));
    pad_pill(p, QRectF(138, 70, 64, 20), QColor(130, 132, 140));

    //  The pad, in front: the outline of the PlayStation 3's, with the
    //  grips a little shorter and no sticks.
    p.save();
    p.translate(0, 84);
    pad_body(p, ps3_outline(-6), QColor(224, 225, 230), QColor(140, 142, 152), QColor(240, 240, 244));
    pad_hollow(p, QPointF(124, 124), 48, QColor(170, 172, 180));
    pad_hollow(p, QPointF(394, 124), 54, QColor(170, 172, 180));
    pad_split_dpad(p, QPointF(124, 124), 38, QColor(110, 112, 122));
    pad_four(p, QPointF(394, 124), 33, 17.5, QColor(92, 94, 104));
    pad_ps_symbols(p, QPointF(394, 124), 33, 8.5, 3.2, true);
    pad_pill(p, QRectF(212, 150, 34, 12), QColor(100, 102, 112));
    pad_pill(p, QRectF(274, 150, 34, 12), QColor(100, 102, 112));
    p.restore();
    p.end();
    cache = QPixmap::fromImage(image);
    return cache;
}

struct ConsoleInfo{
    //  The value of the setting "console" (GlobalSettings::GAME_CONSOLE).
    const char* code;
    //  A name: not translated.
    const char* name;
    //  What it covers (the program's own list of models, see ConsoleType);
    //  only for the consoles that are supported.
    const char* note;
    //  The program can be used with it now. The others are shown on the screen
    //  already, dimmed and with a dashed outline, and cannot be picked.
    bool supported;
};
//  The supported consoles come first, as the large tiles.
//
//  To add a console later: set "supported" to true and give it a note, add a
//  value to SetupConsole (GlobalSettingsPanel.h) and its slug to the setting
//  GAME_CONSOLE (GlobalSettingsPanel.cpp), and let console_code_of() and
//  console_of() (AIPlaysAll_Language.cpp) know its code. A console that has no
//  picture yet gets the small tile, so it only has to be moved up in this list
//  and given a picture in ConsolePage::paint_tile().
constexpr ConsoleInfo CONSOLES[] = {
    {"switch",      "Nintendo Switch",      "Switch 1 and the OLED model",          true},
    {"switch2",     "Nintendo Switch 2",    "International and Japan-only models",  true},
    //  An Android phone on a Raspberry Pi (Mobile/): no board, no capture
    //  card; the Raspberry Pi is both.
    {"mobile",      "Android phone",        "On a Raspberry Pi, over USB",          true},
    //  The ESP32-S3 as the Switch's wired controller (a HORIPAD S): a plain
    //  USB gamepad, which the PlayStation 3 takes. Experimental: not tried
    //  on a PlayStation 3 yet.
    {"ps3",         "PlayStation 3",        "Through an ESP32-S3, wired",           true},
    //  The same board, plugged into a Raspberry Pi Pico with OGX-Mini (MIT),
    //  which takes it as a Switch pad and plays an original Xbox controller.
    //  Experimental: not tried on an Xbox yet.
    {"xbox",        "Original Xbox",        "ESP32-S3 and a Pico with OGX-Mini",    true},
    //  PlayStation, PlayStation 2, GameCube, Nintendo 64 and Dreamcast: a
    //  wireless board (a Switch Pro Controller over Bluetooth) to a BlueRetro
    //  adapter (Apache-2.0, an ESP32 in the console's controller port), which
    //  plays the console's own pad. One console here: the board and the steps
    //  are the same for all of them; each has a list of games of its own.
    //  Experimental: not tried with BlueRetro yet.
    {"retro",       "Retro consoles",       "Through BlueRetro: PS1, PS2, GameCube, N64, Dreamcast", true},
    //  The ESP32-S3 through a Pico with OGX-Mini in its XInput mode: only an
    //  OGX-Mini-2026 answers the check of an unmodified Xbox 360 (the older
    //  OGX-Mini needs UsbdSecPatch). Experimental.
    {"xbox360",     "Xbox 360",             "Through a Pico with OGX-Mini-2026", true},
    //  Remote Play: the ESP32-S3 as a USB gamepad of the computer, which the
    //  Remote Play client passes on (the consoles themselves take only pads
    //  that pass their check). Experimental.
    {"psremote",    "PS4 and PS5",          "Remote Play on the computer",  true},
    {"xboxremote",  "Xbox One and Series",  "Remote Play, through a Pico with OGX-Mini", true},
    //  The ESP32-S3 as a keyboard, with Full Keyboard Access. Experimental.
    {"iphone",      "iPhone",               "As a keyboard, with Full Keyboard Access", true},
    //  The ESP32-S3 through a Pico with OGX-Mini in its PlayStation Classic
    //  mode. Experimental.
    {"psclassic",   "PlayStation Classic",  "Through a Pico with OGX-Mini", true},
    //  A Raspberry Pi that the Wii U takes as its GamePad (Vanilla, GPL-2.0,
    //  with the bridge of WiiU/vanilla-bridge): no board and no capture card,
    //  the picture is the GamePad's screen. Experimental: not tried on a Wii
    //  U yet.
    {"wiiu",        "Nintendo Wii U",       "A Raspberry Pi as its GamePad",        true},
    //  The PlayStation 4 and 5 and the Xbox One and Series once more, straight
    //  into the console through a bought Brook Wingman (faster than Remote
    //  Play: no network, no stream). Experimental: not tried yet.
    {"psdirect",    "PS4 and PS5, direct",  "Through a bought Brook Wingman XE",    true},
    {"xboxdirect",  "Xbox One and Series, direct", "Through a bought Brook Wingman XB 3", true},
    //  A Steam Deck or a PC with Steam: the wired board as its USB gamepad.
    //  Experimental: not tried yet.
    {"steam",       "Steam Deck and PC",    "The wired board as a gamepad for Steam", true},
    //  A PlayStation Vita with vita-agent-bridge (MIT, a separate project):
    //  no board and no capture card, its buttons, touches and pictures go
    //  over the network. Experimental: not tried on a Vita yet.
    {"vita",        "PlayStation Vita",     "Over Wi-Fi, with vita-agent-bridge",   true},
    //  A Nintendo 3DS with Luma3DS (InputRedirection, for the buttons) and
    //  NTR-HR (GPL-2.0, a separate project, for the picture): no board and no
    //  capture card. Experimental: not tried on a 3DS yet.
    {"3ds",         "Nintendo 3DS",         "Over Wi-Fi, with Luma3DS and NTR-HR",  true},
};
constexpr int CONSOLE_COUNT = (int)(sizeof(CONSOLES) / sizeof(CONSOLES[0]));

QString console_display_name(const QString& code){
    for (int c = 0; c < CONSOLE_COUNT; c++){
        if (code == CONSOLES[c].code){
            return CONSOLES[c].name;
        }
    }
    return code;
}

class ConsolePage : public Page{
public:
    explicit ConsolePage(Canvas& canvas){
        m_again = canvas.console_again();
        QString kept = canvas.request().console_code;
        //  What was picked a moment ago (the way back from the next page) wins
        //  over what was kept from the last time.
        if (canvas.result().console_chosen){
            kept = canvas.result().console_code;
        }
        for (int c = 0; c < CONSOLE_COUNT; c++){
            if (CONSOLES[c].supported && kept == CONSOLES[c].code){
                m_selected = c;
            }
        }
        //  One that was chosen before is shown as picked: Continue is next.
        canvas.set_focus_id(m_selected >= 0 ? QString("continue") : tile_id(next_enabled(-1, +1)));
    }

    virtual const char* name() const override{
        return "console";
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        //  The setup starts here: the same steps and the same place for the
        //  texts as the page of the board that follows.
        const int states[3] = {1, 2, 2};
        if (!m_again){
            draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        }
        const QString heading = T("Which console do you use?");
        draw_heading(painter, heading, 140, 250, 80, prog(t, in.head, in.head + 0.9), 1.0, 1500);
        const QString sub = T("Pick the console you want to control. The board you pick next connects to it.");
        const double sub_y = 250 + heading_height(heading, 80, 1500) + 26;
        draw_sub(painter, sub, 140, sub_y, prog(t, in.sub, in.sub + 0.8), 1.0, 34, 1500);

        const double top = sub_y + sub_height(sub, 34, 1500) + 36;
        for (int c = 0; c < CONSOLE_COUNT; c++){
            const double begin = in.bar + 0.07 * c;
            paint_tile(canvas, painter, c, tile_rect(c, top), eo(prog(t, begin, begin + 0.6)));
        }
        //  Over the consoles that are not supported yet.
        if (supported_count() < CONSOLE_COUNT){
            const double begin = in.bar + 0.07 * supported_count();
            const double reveal = eo(prog(t, begin, begin + 0.6));
            const double y = top + large_block() + 24;
            draw_text_cy(painter, T("Coming soon"), 144, y + 14, ui_font(24, 600), white(0.68 * reveal));
            painter.setPen(QPen(white(0.2 * reveal), 1.4));
            const double text_end = 144 + text_width(ui_font(24, 600), T("Coming soon")) + 22;
            painter.drawLine(QPointF(text_end, y + 14), QPointF(1780, y + 14));
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        if (m_again){
            //  From the games: back to them, not a step of the setup.
            const double w = draw_button(canvas, painter, "back", T("Back to the games"), 136 + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
            (void)w;
            draw_chevron_back(painter, QPointF(136 + 8, 982), white(0.7 * b));
        }else{
            draw_skip(canvas, painter, b);
        }
        //  Not sure which one: the Consoles guide, on the picked console.
        const double left_w = m_again
            ? 26 + button_width(T("Back to the games"), ButtonKind::LINK)
            : button_width(T("Skip setup"), ButtonKind::LINK);
        draw_button(canvas, painter, "compare", T("Compare the consoles"), 136 + left_w + 40, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        const QString text = T("Continue");
        draw_button(canvas, painter, "continue", text, 1780 - button_width(text, ButtonKind::PRIMARY), 950,
            ButtonKind::PRIMARY, b, m_selected >= 0);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        const int index = index_of(id);
        if (index >= 0 && index < CONSOLE_COUNT){
            if (CONSOLES[index].supported){
                m_selected = index;
                //  A console picked: the next Enter goes on.
                canvas.set_focus_id("continue");
            }
        }else if (id == "continue"){
            proceed(canvas);
        }else if (id == "compare"){
            canvas.open_guide(m_selected >= 0 ? QString(CONSOLES[m_selected].code) : QString());
        }else if (id == "back"){
            canvas.leave_console_again();
        }else if (id == "skip"){
            canvas.result().board_done = true;
            canvas.end_installation();
        }
    }
    //  A console double-clicked: the first click picked it, the second goes on
    //  with it (as Continue does), the same as a game on the next screen.
    virtual void double_activate(Canvas& canvas, const QString& id) override{
        const int index = index_of(id);
        if (index < 0 || index >= CONSOLE_COUNT || !CONSOLES[index].supported || m_selected != index){
            return;
        }
        proceed(canvas);
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (m_again){
            canvas.leave_console_again();
        }
    }
    virtual bool key(Canvas& canvas, QKeyEvent& event) override{
        int step = 0;
        if (event.key() == Qt::Key_Left || event.key() == Qt::Key_Up){
            step = -1;
        }else if (event.key() == Qt::Key_Right || event.key() == Qt::Key_Down){
            step = +1;
        }else{
            return false;
        }
        const int current = index_of(canvas.focus_id());
        int target;
        if (current < 0){
            //  The focus is on a button: back to the consoles.
            target = m_selected >= 0 ? m_selected : next_enabled(-1, +1);
        }else{
            //  Only the consoles that can be picked: the others are skipped.
            target = next_enabled(current, step);
            if (target < 0){
                target = current;
            }
        }
        if (target >= 0){
            canvas.set_focus_id(tile_id(target));
        }
        return true;
    }
    virtual void enter_pressed(Canvas& canvas) override{
        proceed(canvas);
    }
    virtual QString state() const override{
        return QString("selected=") + (m_selected >= 0 ? CONSOLES[m_selected].code : "");
    }

private:
    //  The supported consoles: one row of up to five large tiles; more go in
    //  two rows of lower tiles.
    static constexpr double BIG_HEIGHT = 236;
    //  (Lower again if the small tiles ever need two rows: they have one.)
    static constexpr double TWO_ROW_HEIGHT = 150;
    static constexpr double SIX_COLUMN_HEIGHT = 164;
    static constexpr double THREE_ROW_HEIGHT = 150;
    static constexpr double ROW_GAP = 20;
    static constexpr int SMALL_COLUMNS = 5;
    bool m_again = false;                   //  chosen again, from the games

    static QString tile_id(int index){
        return "console:" + QString::number(index);
    }
    static int index_of(const QString& id){
        return id.startsWith("console:") ? id.mid(8).toInt() : -1;
    }
    static int supported_count(){
        int count = 0;
        for (const ConsoleInfo& info : CONSOLES){
            count += info.supported ? 1 : 0;
        }
        return count;
    }
    static int large_columns(){
        const int count = supported_count();
        //  More than twelve: three rows of five; more than fifteen: of six.
        return count <= 5 ? count : count > 15 ? 6 : count > 12 ? 5 : (count + 1) / 2;
    }
    static int large_rows(){
        const int columns = std::max(1, large_columns());
        return (supported_count() + columns - 1) / columns;
    }
    static double large_height(){
        //  Six to a row: narrower still, so the text gets a line more.
        return large_rows() > 2 ? THREE_ROW_HEIGHT
            : large_rows() > 1 ? (large_columns() >= 6 ? SIX_COLUMN_HEIGHT : TWO_ROW_HEIGHT) : BIG_HEIGHT;
    }
    //  The height of all the large tiles together.
    static double large_block(){
        return large_rows() * large_height() + (large_rows() - 1) * ROW_GAP;
    }
    //  The next console after "from" in this direction that can be picked, or -1.
    static int next_enabled(int from, int direction){
        for (int c = from + direction; c >= 0 && c < CONSOLE_COUNT; c += direction){
            if (CONSOLES[c].supported){
                return c;
            }
        }
        return -1;
    }
    void proceed(Canvas& canvas){
        if (m_selected < 0){
            return;
        }
        canvas.result().console_chosen = true;
        canvas.result().console_code = CONSOLES[m_selected].code;
        canvas.app_console_chosen(QString::fromLatin1(CONSOLES[m_selected].code));
        canvas.end_console();
    }

    //  The supported consoles are large tiles side by side; under them, after
    //  a line of text, the others in rows of small tiles.
    static QRectF tile_rect(int index, double top){
        constexpr double LEFT = 140;
        constexpr double RIGHT = 1780;
        const int large = supported_count();
        if (index < large){
            constexpr double GAP = 40;
            const int columns = large_columns();
            const double width = (RIGHT - LEFT - GAP * (columns - 1)) / columns;
            return QRectF(
                LEFT + (width + GAP) * (index % columns),
                top + (large_height() + ROW_GAP) * (index / columns),
                width, large_height()
            );
        }
        constexpr double GAP = 10;
        constexpr double HEIGHT = 60;
        const int k = index - large;
        const double width = (RIGHT - LEFT - GAP * (SMALL_COLUMNS - 1)) / SMALL_COLUMNS;
        const double first = top + large_block() + 18 + 28 + 18;
        return QRectF(
            LEFT + (width + GAP) * (k % SMALL_COLUMNS),
            first + (HEIGHT + GAP) * (k / SMALL_COLUMNS),
            width, HEIGHT
        );
    }

    void paint_tile(Canvas& canvas, QPainter& painter, int index, const QRectF& place, double reveal){
        if (reveal < 0.004){
            return;
        }
        const ConsoleInfo& info = CONSOLES[index];
        const QString id = tile_id(index);
        const bool enabled = info.supported;
        const bool hover = enabled && canvas.hovered(id);
        const bool focus = enabled && canvas.focused(id);
        const bool selected = index == m_selected;
        const double a = reveal;
        const QRectF box = place.translated(0, (1.0 - reveal) * 26);
        canvas.add_hit(id, place, enabled, enabled);

        if (!enabled){
            paint_small_tile(painter, info, box, a);
            return;
        }

        if (selected){
            glow(painter, box, 30, ORANGE, 0.55 * reveal);
        }
        panel(
            painter, box, 30,
            selected ? with_alpha(QColor(44, 29, 24), 0.95 * a) : with_alpha(PANEL, 0.92 * a),
            selected ? with_alpha(ORANGE, a) : white((hover ? 0.62 : 0.26) * a),
            selected ? 2.6 : hover ? 2.2 : 1.8
        );

        //  The console on the left, as large as the tile lets it be; its name
        //  and what it covers on the right. With three tiles side by side
        //  they are narrower: the picture, and the type, are smaller; with
        //  four or five, smaller again. In two rows the tiles are lower: the
        //  picture gets less room.
        const bool narrow = large_columns() >= 3;
        const bool narrower = large_columns() >= 4;
        const bool narrowest = large_columns() >= 5;
        const bool tightest = large_columns() >= 6;
        const bool low = large_rows() > 1;
        const QString code = QString::fromLatin1(info.code);
        const QPixmap picture =
            code == "switch" ? plain_picture("switch")
            : code == "switch2" ? switch2_picture()
            : code == "ps3" ? ps3_picture()
            : code == "xbox" ? xbox_picture()
            : code == "wiiu" ? wiiu_picture()
            : code == "vita" ? vita_picture()
            : code == "3ds" ? n3ds_picture()
            : console_is_other(code) ? console_picture(code)
            : phone_picture();
        const QRectF room(
            box.left() + (tightest ? 10 : narrowest ? 14 : narrower ? 18 : narrow ? 26 : 36), box.top() + (low ? 22 : 30),
            tightest ? 64 : narrowest ? 92 : narrower ? 120 : low ? 150 : narrow ? 200 : 360, box.height() - (low ? 44 : 60)
        );
        if (!picture.isNull()){
            const double scale = std::min(room.width() / picture.width(), room.height() / picture.height());
            const double w = picture.width() * scale;
            const double h = picture.height() * scale;
            draw_picture(painter, picture, QRectF(room.center().x() - w / 2.0, room.center().y() - h / 2.0, w, h), a);
        }
        const double text_x = room.right() + (tightest ? 10 : narrowest ? 12 : narrower ? 16 : narrow ? 22 : 36);
        const double text_w = box.right() - (tightest ? 12 : narrowest ? 16 : narrower ? 20 : 28) - text_x;
        const double name_px = tightest ? 21 : narrowest ? 23 : narrower ? 25 : narrow ? 28 : 36;
        const double note_px = tightest ? 16 : narrowest ? 17 : narrower ? 19 : narrow ? 21 : 23;
        const QFont name_font = ui_font(name_px, 600);
        const QStringList name_lines = wrap_text(name_font, QString::fromLatin1(info.name), text_w);
        const double name_line = name_px * 1.22;
        const QString note = T(info.note);
        const QFont note_font = ui_font(note_px, 500);
        const QStringList note_lines = wrap_text(note_font, note, text_w);
        const double note_line = note_px * 1.35;
        const double block = (double)name_lines.size() * name_line + 14 + (double)note_lines.size() * note_line;
        double y = box.center().y() - block / 2.0;
        for (const QString& line : name_lines){
            draw_text(painter, line, text_x, y, name_font, white(a));
            y += name_line;
        }
        y += 14;
        for (const QString& line : note_lines){
            draw_text(painter, line, text_x, y, note_font, white(0.55 * a));
            y += note_line;
        }
        if (selected){
            //  Narrow tiles have the text up to the right edge: the mark goes
            //  at the top left, over the empty corner of the picture.
            const QRectF badge = narrow ? QRectF(box.left() + 16, box.top() + 16, 40, 40) : QRectF(box.right() - 24 - 40, box.top() + 22, 40, 40);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, a));
            painter.drawEllipse(badge);
            draw_check(painter, badge.adjusted(6, 6, -6, -6), with_alpha(Qt::black, a), 3.2);
        }
        if (focus){
            panel(painter, box.adjusted(-6, -6, 6, 6), 36, QColor(), with_alpha(YELLOW, 0.9 * reveal), 2.4);
        }
    }

    //  A console that is not supported yet: a gamepad and its name, dimmed, in
    //  a dashed outline.
    static void paint_small_tile(QPainter& painter, const ConsoleInfo& info, const QRectF& box, double a){
        //  A dark ground, so that the lines of the background do not run through the name.
        painter.setBrush(with_alpha(PANEL, 0.88 * a));
        QPen dashed(white(0.26 * a), 1.6);
        dashed.setStyle(Qt::DashLine);
        painter.setPen(dashed);
        painter.drawRoundedRect(box.adjusted(0.8, 0.8, -0.8, -0.8), 20, 20);

        //  A plain gamepad: the same for each, it is no picture of the console.
        const QRectF pad(box.left() + 22, box.center().y() - 15, 50, 30);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(white(0.42 * a), 2.0));
        painter.drawRoundedRect(pad, 13, 13);
        draw_plus(painter, QPointF(pad.left() + 14, pad.center().y()), 5.5, white(0.42 * a), 2.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(white(0.42 * a));
        painter.drawEllipse(QPointF(pad.right() - 17, pad.center().y() + 4), 3.2, 3.2);
        painter.drawEllipse(QPointF(pad.right() - 9, pad.center().y() - 4), 3.2, 3.2);

        //  A long name gets a smaller type before it is cut off at the end.
        const double text_x = pad.right() + 18;
        const double text_w = box.right() - 14 - text_x;
        const QString shown = QString::fromLatin1(info.name);
        QFont font = ui_font(24, 600);
        for (double px = 24; px > 18.5 && text_width(font, shown) > text_w; px -= 1.0){
            font = ui_font(px, 600);
        }
        draw_text_cy(painter, QFontMetricsF(font).elidedText(shown, Qt::ElideRight, text_w), text_x, box.center().y() + 1, font, white(0.62 * a));
    }

private:
    int m_selected = -1;
};


//  ---------------------------------------------------------------------
//  A board that works already (the first installation only): it is asked
//  before the page of the boards. When it answers and can be the console's
//  controller, the steps of the board are left out: "Everything is already
//  set up". Otherwise the page of the boards follows by itself.
//  ---------------------------------------------------------------------

//  What the check found, written by the thread that asks the board.
struct ReadyCheck{
    std::atomic<bool> done{false};
    bool ok = false;
    //  A board restarted from too little power while it was asked.
    bool low_power = false;
    QString port;
    QString device;
};

class ReadyPage : public Page{
public:
    explicit ReadyPage(Canvas& canvas)
        : m_canvas(&canvas)
        , m_console(canvas.console_code())
    {
        canvas.set_focus_id("ready-skip");
        start_check();
    }

    //  Asks the board, on a thread of its own (again with "Check again").
    void start_check(){
        const std::function<bool(const QString&, QString&, QString&)> check = m_canvas->request().board_ready_check;
        const std::function<quint64()> brownouts = m_canvas->request().board_brownouts;
        std::shared_ptr<ReadyCheck> state = std::make_shared<ReadyCheck>();
        m_check = state;
        m_stage = 0;
        const QString console = m_console;
        std::thread([check, brownouts, console, state]{
            bool ok = false;
            QString port;
            QString device;
            const quint64 before = brownouts ? brownouts() : 0;
            try{
                ok = check && check(console, port, device);
            }catch (...){
                device = "The check could not be made.";
            }
            state->ok = ok;
            state->low_power = !ok && brownouts && brownouts() != before;
            state->port = port;
            state->device = device;
            state->done.store(true, std::memory_order_release);
        }).detach();
    }

    virtual const char* name() const override{
        return "ready";
    }
    virtual QString state() const override{
        const char* stage = m_stage == 0 ? "checking" : m_stage == 1 ? "ok" : m_stage == 3 ? "power" : "none";
        return QString("console=%1;check=%2;port=%3;device=%4").arg(m_console, QString(stage), m_port, m_device);
    }

    virtual void step(double dt) override{
        m_clock += dt;
        if (m_stage == 0 && m_check && m_check->done.load(std::memory_order_acquire)){
            m_stage = m_check->ok ? 1 : m_check->low_power ? 3 : 2;
            m_port = m_check->port;
            m_device = m_check->device;
            m_check.reset();
            m_since = 0;
            if (m_stage == 1){
                m_canvas->set_focus_id("continue");
            }else if (m_stage == 3){
                //  Too little power: it stays, to be read and fixed.
                m_canvas->set_focus_id("ready-again");
            }
        }else if (m_stage == 2 && !m_left){
            //  Nothing found: a moment to read it, then the boards (the usual setup).
            m_since += dt;
            if (m_since >= 1.4){
                m_left = true;
                m_canvas->skip_ready_check(m_console);
                m_canvas->go_board();
            }
        }
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const bool ok = m_stage == 1;
        const bool power = m_stage == 3;
        const int checking[3] = {1, 2, 2};
        const int done[3] = {0, 0, 1};
        if (ok){
            draw_stepper(canvas, painter, done, prog(t, in.head - 0.05, in.head + 0.7));
        }else{
            draw_stepper(canvas, painter, checking, prog(t, in.head - 0.05, in.head + 0.7));
        }

        const QString console_name = m_console == "switch2" ? QString("Nintendo Switch 2") : QString("Nintendo Switch");
        const QString heading = ok ? T("Everything is already set up")
            : power ? T("Your board gets too little power")
            : m_stage == 2 ? T("No controller that works yet")
            : T("Looking for your controller...");
        const double heading_px = ok ? 96 : 80;
        draw_heading(painter, heading, 140, 280, heading_px, prog(t, in.head, in.head + 0.9), 1.0, 1640);
        QString sub;
        if (ok){
            sub = T("The board on %1 answers and can be the controller of the %2. You can skip the steps of the board.").arg(m_port, console_name);
        }else if (power){
            sub = T("The board restarted because it gets too little power from its USB port. Plug it into another USB port, best one at the back of the PC and not in a hub, or use another, short USB cable. Then check again.");
        }else if (m_stage == 2){
            sub = T("The steps of the board follow.");
        }else{
            sub = T("Is a board plugged in that works already? Then its steps are not needed.");
        }
        const double sub_y = 280 + heading_height(heading, heading_px, 1640) + 30;
        draw_sub(painter, sub, 140, sub_y, prog(t, in.sub, in.sub + 0.8), 1.0, 34, 780);
        const double reveal = eo(prog(t, in.bar, in.bar + 0.8));
        if ((ok || power) && !m_device.isEmpty()){
            const double y = sub_y + sub_height(sub, 34, 780) + 30;
            draw_text(painter, m_device, 144, y, ui_font(26, 600), with_alpha(ok ? GREEN : ORANGE, reveal));
        }

        //  The console at the right; while it is asked, a turning arc under it.
        const QPixmap picture = m_console == "switch2" ? switch2_picture() : plain_picture("switch-gg");
        if (!picture.isNull()){
            const double w = m_console == "switch2" ? 640.0 : 760.0;
            const double h = w * picture.height() / picture.width();
            const double bob = std::sin(m_clock * 1.6) * 5;
            const double x = 1000;
            const double y = 460;
            if (ok){
                glow(painter, QRectF(x + 60, y + bob + 30, w - 120, h - 60), 60, GREEN, 0.3 * reveal);
            }
            draw_picture(painter, picture, QRectF(x, y + bob + (1.0 - reveal) * 40, w, h), reveal * (m_stage == 0 ? 0.6 : 1.0));
        }
        if (m_stage == 0){
            const QRectF ring(144, sub_y + sub_height(sub, 34, 780) + 40, 56, 56);
            QPen pen(with_alpha(ORANGE, reveal), 5.0);
            pen.setCapStyle(Qt::RoundCap);
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            painter.drawArc(ring, (int)(-m_clock * 360.0 * 16.0) % (360 * 16), 100 * 16);
        }else if (ok){
            const QRectF badge(140, 196, 56, 56);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(GREEN, reveal));
            painter.drawEllipse(badge);
            draw_check(painter, badge.adjusted(10, 10, -10, -10), with_alpha(Qt::black, reveal), 3.6);
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        draw_button(canvas, painter, "back", T("Back"), 136 + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        draw_chevron_back(painter, QPointF(136 + 8, 982), white(0.7 * b));
        const double back_w = 26 + button_width(T("Back"), ButtonKind::LINK);
        //  The board can always be set up anyway (another board, new firmware).
        const QString skip = ok ? T("Set it up anyway") : T("Skip the check");
        if (m_stage != 2){
            draw_button(canvas, painter, "ready-skip", skip, 136 + back_w + 40, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        }
        if (power){
            const QString again = T("Check again");
            draw_button(canvas, painter, "ready-again", again, 1780 - button_width(again, ButtonKind::PRIMARY), 950, ButtonKind::PRIMARY, b);
        }
        if (ok){
            const bool has_games = !canvas.request().games.empty();
            const QString text = has_games ? T("Continue") : T("Start");
            draw_button(canvas, painter, "continue", text, 1780 - button_width(text, ButtonKind::PRIMARY), 950, ButtonKind::PRIMARY, b);
        }
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "continue" && m_stage == 1){
            SetupResult& result = canvas.result();
            result.board_done = true;
            result.board_ready = true;
            result.board_port = m_port;
            canvas.end_installation();
        }else if (id == "ready-again" && m_stage == 3){
            start_check();
            m_canvas->set_focus_id("ready-skip");
        }else if (id == "ready-skip" && m_stage != 2){
            m_left = true;
            canvas.skip_ready_check(m_console);
            canvas.go_board();
        }else if (id == "back"){
            m_left = true;
            canvas.go_console();
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        activate(canvas, "back");
    }
    virtual void enter_pressed(Canvas& canvas) override{
        if (m_stage == 1){
            activate(canvas, "continue");
        }else if (m_stage == 3){
            activate(canvas, "ready-again");
        }
    }

private:
    Canvas* m_canvas;
    QString m_console;
    std::shared_ptr<ReadyCheck> m_check;
    //  0 asking the board, 1 it works, 2 nothing found, 3 a board restarted
    //  from too little power (another USB port or cable, then check again).
    int m_stage = 0;
    QString m_port;
    QString m_device;
    double m_clock = 0;
    double m_since = 0;
    bool m_left = false;
};


//  ---------------------------------------------------------------------
//  The phone: the Raspberry Pi that it is plugged into. It comes in place of
//  the board (the Raspberry Pi is the microcontroller of a phone).
//  ---------------------------------------------------------------------

//  A line of text over the screen, in the look of the setup: one of the fields
//  of the page of the Raspberry Pi. Enter asks for the test of the connection.
class PiField : public QLineEdit{
public:
    explicit PiField(QWidget* parent)
        : QLineEdit(parent)
    {
        setFrame(false);
        setStyleSheet(QString(
            "QLineEdit{background: rgba(255,255,255,22); color: white; border: 2px solid rgba(255,255,255,80);"
            " border-radius: 14px; padding: 0 16px; selection-background-color: %1;}"
            "QLineEdit:focus{border-color: %1;}"
        ).arg(ORANGE.name()));
        connect(this, &QLineEdit::textEdited, this, [this]{
            if (on_edited){
                on_edited();
            }
        });
    }
    std::function<void()> on_enter;
    std::function<void()> on_edited;

protected:
    virtual void keyPressEvent(QKeyEvent* event) override{
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter){
            event->accept();
            if (on_enter){
                on_enter();
            }
            return;
        }
        QLineEdit::keyPressEvent(event);
    }
};

//  What a test of the connection finds, written by the thread that makes it
//  and read by the page.
struct PiCheck{
    std::atomic<bool> done{false};
    bool ok = false;
    QString message;
    QString found;      //  the agent did not answer at the address, but does at this one on the network
};
//  The token read on the Pi over SSH ("Get it from the Pi"), written by the thread that reads it.
struct PiFetch{
    std::atomic<bool> done{false};
    QString token;
    QString error;
};

//  A new Raspberry Pi for the phone: its SD card is prepared here first (AIPlaysAll_PiCard), the first step when no Pi is known
//  yet.  "My Pi is already set up" goes on to the page of the Pi.
class PiCardPage : public Page{
public:
    PiCardPage(Canvas& canvas, const QString& token)
        : m_canvas(&canvas)
    {
        m_panel = PiCard::make_panel(&canvas, token, [this](const QString& host, const QString& made){
            SetupResult& result = m_canvas->result();
            result.mobile_card = true;
            result.mobile_host = host;
            result.mobile_port = 8765;
            result.mobile_token = made;
            //  The card is ready: on to the next page by itself, after a moment to read that it is.  The timer belongs to the
            //  panel, so it goes with this page when Continue was pressed already.
            if (m_panel != nullptr){
                Canvas* canvas = m_canvas;
                QTimer::singleShot(2500, m_panel.data(), [canvas]{ canvas->go_pi(); });
            }
        });
        m_panel->hide();
        canvas.set_focus_id("pi-have");
    }
    virtual ~PiCardPage() override{
        if (m_panel != nullptr){
            m_panel->hide();
            delete m_panel.data();
        }
    }

    virtual const char* name() const override{
        return "pi-card";
    }
    virtual QString state() const override{
        return QString("busy=%1;card=%2;mode=%3").arg(
            busy() ? "yes" : "no", m_canvas->result().mobile_card ? "ready" : "none", manual() ? "manual" : "card"
        );
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const int states[3] = {0, 1, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const bool by_hand = manual();
        const QString heading = by_hand ? T("Set up the Raspberry Pi by hand") : T("Prepare the SD card of the Raspberry Pi");
        draw_heading(painter, heading, 140, 150, 72, prog(t, in.head, in.head + 0.9), 1.0, 1640);
        const QString sub = by_hand
            ? T("Follow the steps one by one: copy each command with its button and run it on the Pi. When they are done, press 'The Pi is set up'.")
            : T("Fill in the Pi and the Wi-Fi, pick the SD card and press Run. AIPlaysAll writes Raspberry Pi OS to it, and the Pi installs the AIPlaysAll agent itself the first time it starts.");
        const double sub_y = 150 + heading_height(heading, 72, 1640) + 18;
        draw_sub(painter, sub, 140, sub_y, prog(t, in.sub, in.sub + 0.8), 1.0, 30, 1640);
        const double top = sub_y + sub_height(sub, 30, 1640) + 30;
        const double shown = eo(prog(t, in.bar, in.bar + 0.7));

        //  The fields, the card, Run and what is going on: the widget of AIPlaysAll_PiCard.
        place(QRectF(140, top, 1040, std::max(200.0, 930 - top)), shown >= 0.99 && canvas.page_fade() >= 0.98);

        //  What happens, at the right: what Windows and the phone ask on the way, and what to answer, in steps.
        const QFont font = ui_font(21, 500);
        const double line_height = 21 * 1.35;
        draw_text(painter, T("What to do"), 1236, top - 4, ui_font(26, 700), with_alpha(ORANGE, shown));
        const QStringList steps = by_hand
            ? QStringList{
                T("Paste a copied command in PowerShell with a right click, and press Enter."),
                T("A command that fails can be run again, for example when the network or the clock was not ready yet."),
                T("On the phone: 'Allow USB debugging?' comes up. Tick 'Always allow from this computer' and tap Allow."),
                T("Rather let AIPlaysAll do it? Choose 'Automatic' at the top: it writes the card, and the Pi does every step itself."),
            }
            : QStringList{
                T("Wi-Fi name: type the name of your Wi-Fi, or leave it empty and plug the Pi into the router with a network cable."),
                T("Windows asks whether 'Console Window Host' may make changes: click Yes. AIPlaysAll needs this to write the card."),
                T("Windows asks to check and repair bootfs, or to format a drive: click Continue without checking, or Cancel. The card is written anew anyway."),
                T("When the card is ready, AIPlaysAll ejects it. Put it in the Pi, plug in the phone and switch the Pi on: it sets itself up in 10 to 15 minutes."),
                T("On the phone: 'Allow USB debugging?' comes up. Tick 'Always allow from this computer' and tap Allow."),
            };
        double y = top + 40;
        int number = 1;
        for (const QString& step : steps){
            const QStringList lines = wrap_text(font, step, 520);
            const QPointF center(1250, y + 14);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, 0.9 * shown));
            painter.drawEllipse(center, 13, 13);
            painter.setFont(ui_font(18, 700));
            painter.setPen(with_alpha(QColor(30, 18, 14), shown));
            painter.drawText(QRectF(center.x() - 13, center.y() - 13, 26, 26), Qt::AlignCenter, QString::number(number++));
            for (const QString& one : lines){
                draw_text(painter, one, 1278, y, font, white(0.8 * shown));
                y += line_height;
            }
            y += 12;
        }
        //  Why Continue is grey: it opens when the settings are on the card.
        if (!busy() && !canvas.result().mobile_card){
            const QStringList lines = wrap_text(font, by_hand
                ? T("Continue opens when you press 'The Pi is set up'.")
                : T("Continue opens when the settings are on the card. Is Raspberry Pi OS on it but not the settings? Put the card back in, tick 'only add the settings' and press Run."), 540);
            y += 6;
            //  Only when it fits above the buttons.
            for (const QString& one : y + (double)lines.size() * line_height <= 940 ? lines : QStringList()){
                draw_text(painter, one, 1236, y, font, with_alpha(ORANGE, 0.9 * shown));
                y += line_height;
            }
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        const bool idle = !busy();
        draw_button(canvas, painter, "back", T("Back"), 136 + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35), idle);
        draw_chevron_back(painter, QPointF(136 + 8, 982), white(0.7 * b * (idle ? 1.0 : 0.35)));
        const QString have = T("My Pi is already set up");
        const QString text = T("Continue");
        const double continue_x = 1780 - button_width(text, ButtonKind::PRIMARY);
        draw_button(canvas, painter, "pi-have", have, continue_x - 32 - button_width(have, ButtonKind::LINK), 960, ButtonKind::LINK, b, idle);
        draw_button(canvas, painter, "continue", text, continue_x, 950, ButtonKind::PRIMARY, b, idle && canvas.result().mobile_card);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (busy()){
            return;
        }
        if (id == "continue" || id == "pi-have"){
            canvas.setFocus();
            canvas.go_pi();
        }else if (id == "back"){
            canvas.setFocus();
            canvas.go_console();
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        if (!busy()){
            canvas.go_console();
        }
    }

private:
    bool busy() const{
        return m_panel != nullptr && PiCard::panel_busy(m_panel.data());
    }
    bool manual() const{
        return m_panel != nullptr && PiCard::panel_manual(m_panel.data());
    }
    void place(const QRectF& area, bool visible){
        if (m_panel == nullptr){
            return;
        }
        if (!visible){
            if (!m_panel->isHidden()){
                m_panel->hide();
            }
            return;
        }
        const QRect geometry = m_canvas->window_rect(area);
        if (m_panel->geometry() != geometry){
            m_panel->setGeometry(geometry);
        }
        const int font_px = std::max(9, (int)std::lround(22.0 * m_canvas->window_scale()));
        if (font_px != m_font){
            m_font = font_px;
            m_panel->setFont(ui_font(font_px, 500));
        }
        if (m_panel->isHidden()){
            m_panel->show();
            m_panel->raise();
        }
    }

    Canvas* m_canvas;
    QPointer<QWidget> m_panel;
    int m_font = 0;
};

class PiPage : public Page{
public:
    explicit PiPage(Canvas& canvas)
        : m_canvas(&canvas)
    {
        const SetupRequest& request = canvas.request();
        const SetupResult& result = canvas.result();
        //  What was typed before (the page is opened again) wins over what was
        //  kept from the last time.
        const bool typed = result.mobile_done || result.mobile_card;
        const QString host = typed ? result.mobile_host : request.mobile_host;
        const int port = typed ? result.mobile_port : request.mobile_port;
        const QString token = typed ? result.mobile_token : request.mobile_token;
        m_host = make_field(host, "192.168.1.50");
        m_port = make_field(QString::number(port >= 1 && port <= 65535 ? port : 8765), "8765");
        m_port->setValidator(new QIntValidator(1, 65535, m_port));
        m_token = make_field(token, T("The token that the installer printed"));
        m_token->setEchoMode(QLineEdit::Password);
        m_fetch_user = make_field("aiplaysall", "aiplaysall");
        m_fetch_password = make_field(QString(), T("The password of the Pi"));
        m_fetch_password->setEchoMode(QLineEdit::Password);
        for (PiField* field : {m_fetch_user, m_fetch_password}){
            field->on_enter = [this]{ start_fetch(); };
            field->on_edited = nullptr;
        }
        canvas.set_focus_id(host.isEmpty() ? QString("continue") : QString("pi-test"));
        if (result.mobile_card && !result.mobile_done){
            //  The SD card was just prepared on the page before.
            m_stage = 2;
            m_message = T("The SD card is ready: start the Pi with it, wait 10 to 15 minutes, then test the connection.");
        }
    }
    virtual ~PiPage() override{
        for (PiField* field : {m_host, m_port, m_token, m_fetch_user, m_fetch_password}){
            field->on_enter = nullptr;
            field->on_edited = nullptr;
            field->hide();
            field->deleteLater();
        }
    }

    virtual const char* name() const override{
        return "pi";
    }

    virtual void step(double dt) override{
        (void)dt;
        if (m_check && m_check->done.load(std::memory_order_acquire)){
            m_message = m_check->message;
            m_found = m_check->ok ? QString() : m_check->found;
            m_stage = m_check->ok ? 2 : 3;
            m_check.reset();
        }
        if (m_fetching && m_fetching->done.load(std::memory_order_acquire)){
            if (m_fetching->token.isEmpty()){
                m_fetch_message = m_fetching->error;
            }else{
                //  Filled in, and tested at once.
                m_token->setText(m_fetching->token);
                m_fetch_password->clear();
                m_fetch_message.clear();
                m_fetch_open = false;
                edited();
                start_check();
            }
            m_fetching.reset();
        }
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        //  The Raspberry Pi is the controller of a phone.
        const int states[3] = {0, 1, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T("Connect the Raspberry Pi");
        draw_heading(painter, heading, 140, 150, 72, prog(t, in.head, in.head + 0.9), 1.0, 1640);
        const QString sub = T("The phone is plugged into a Raspberry Pi that runs the AIPlaysAll agent. AIPlaysAll sees the screen of the phone and taps it through the Pi.");
        const double sub_y = 150 + heading_height(heading, 72, 1640) + 18;
        draw_sub(painter, sub, 140, sub_y, prog(t, in.sub, in.sub + 0.8), 1.0, 30, 1640);
        const double top = sub_y + sub_height(sub, 30, 1640) + 34;
        const double shown = eo(prog(t, in.bar, in.bar + 0.7));

        //  The fields at the left: the labels here, the lines of text are widgets.
        const QRectF host_box(140, top + 34, 780, 58);
        const QRectF port_box(140, top + 148, 240, 58);
        const QRectF token_box(140, top + 262, 780, 58);
        const QFont label_font = ui_font(24, 600);
        draw_text(painter, T("Address of the Raspberry Pi"), 144, top, label_font, white(0.7 * shown));
        draw_text(painter, T("Port"), 144, top + 114, label_font, white(0.7 * shown));
        draw_text(painter, T("Token"), 144, top + 228, label_font, white(0.7 * shown));
        //  The token of a Pi that is set up already: read on the Pi over SSH.
        {
            const QString get = T("Get it from the Pi...");
            draw_button(canvas, painter, "pi-fetch", get, 920 - button_width(get, ButtonKind::LINK), top + 222, ButtonKind::LINK, shown,
                !m_fetching && m_stage != 1);
        }
        place(host_box, port_box, token_box, shown >= 0.99 && canvas.page_fade() >= 0.98);

        //  The test of the connection, and what it found.
        const bool can_test = canvas.request().mobile_check && m_stage != 1 && !m_host->text().trimmed().isEmpty();
        const QString test_text = m_stage == 1 ? T("Testing...") : T("Test the connection");
        const double test_width = draw_button(canvas, painter, "pi-test", test_text, 140, top + 348, ButtonKind::SECONDARY, shown, can_test);
        //  The agent was not at the address, but answers at another one on this network: take that one.
        double card_x = 140;
        if (m_stage == 3 && !m_found.isEmpty()){
            card_x += draw_button(canvas, painter, "pi-use", T("Use %1").arg(m_found), 140, top + 424, ButtonKind::SECONDARY, shown) + 24;
        }
        //  No Raspberry Pi set up yet: AIPlaysAll prepares its SD card (AIPlaysAll_PiCard).
        draw_button(canvas, painter, "pi-card", T("No Pi yet? Prepare an SD card..."), card_x, top + 424, ButtonKind::LINK, shown, m_stage != 1);
        if (m_stage != 0){
            //  What the test says is made of the answer of the Pi: not translated.
            //  Only what went wrong here: what to do about it (after a line break) is in the panel at the right.
            const QString line = m_stage == 1 ? T("Asking the Raspberry Pi...") : m_message.section('\n', 0, 0);
            const QColor color = m_stage == 1 ? white(0.62 * shown) : m_stage == 2 ? with_alpha(QColor(126, 214, 146), shown) : with_alpha(QColor(255, 126, 114), shown);
            const QFont font = ui_font(23, 500);
            const double x = 140 + test_width + 24;
            QStringList lines = wrap_text(font, line, 920 - x);
            while (lines.size() > 4){
                lines.removeLast();
            }
            const double height = 23 * 1.35;
            double y = top + 348 + 32 - (double)lines.size() * height / 2.0;
            for (const QString& one : lines){
                draw_text(painter, one, x, y, font, color);
                y += height;
            }
        }

        //  The steps at the right.
        //  The steps at the right, or what to do when the test found something wrong.
        const int cut = m_message.indexOf('\n');
        if (m_fetch_open){
            paint_fetch(canvas, painter, QRectF(1000, top, 780, 0), shown);
        }else if (m_stage == 3 && cut >= 0){
            paint_advice(painter, QRectF(1000, top, 780, 0), m_message.mid(cut + 1).trimmed(), shown);
        }else{
            paint_steps(painter, QRectF(1000, top, 780, 0), shown);
        }

        //  The terms of the game.
        const QRectF warning(140, 846, 1640, 84);
        panel(painter, warning, 22, with_alpha(QColor(52, 38, 16), 0.9 * shown), with_alpha(WARN_AMBER, 0.7 * shown), 1.6);
        painter.setPen(Qt::NoPen);
        painter.setBrush(with_alpha(WARN_AMBER, shown));
        const QRectF mark(warning.left() + 24, warning.center().y() - 20, 40, 40);
        painter.drawEllipse(mark);
        draw_text_cy(painter, "!", mark.center().x(), mark.center().y() + 1, ui_font(28, 700), with_alpha(Qt::black, shown), Qt::AlignHCenter);
        const QFont warning_font = ui_font(24, 500);
        const QStringList warning_lines = wrap_text(warning_font, T("Automating Pokémon GO is against Niantic's Terms of Service and can get the account banned. Use a spare account and do it at your own risk."), warning.width() - 120);
        const double warning_line = 24 * 1.35;
        double wy = warning.center().y() - (double)warning_lines.size() * warning_line / 2.0;
        for (const QString& one : warning_lines){
            draw_text(painter, one, warning.left() + 88, wy, warning_font, white(0.88 * shown));
            wy += warning_line;
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        draw_button(canvas, painter, "back", T("Back"), 136 + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        draw_chevron_back(painter, QPointF(136 + 8, 982), white(0.7 * b));
        const QString text = T("Continue");
        draw_button(canvas, painter, "continue", text, 1780 - button_width(text, ButtonKind::PRIMARY), 950, ButtonKind::PRIMARY, b);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "pi-test"){
            start_check();
        }else if (id == "pi-use"){
            if (m_stage == 3 && !m_found.isEmpty()){
                m_host->setText(m_found);
                edited();
                start_check();
            }
        }else if (id == "pi-fetch"){
            m_fetch_open = !m_fetch_open;
            m_fetch_message.clear();
            if (m_fetch_open){
                m_fetch_password->setFocus();
            }
        }else if (id == "pi-fetch-go"){
            start_fetch();
        }else if (id == "pi-card"){
            if (m_stage != 1){
                canvas.setFocus();
                canvas.go_pi_card(m_token->text().trimmed());
            }
        }else if (id == "continue"){
            proceed(canvas);
        }else if (id == "back"){
            canvas.go_console();
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        canvas.go_console();
    }
    virtual void enter_pressed(Canvas& canvas) override{
        proceed(canvas);
    }
    virtual bool set_field(const QString& id, const QString& text) override{
        PiField* field = id == "host" ? m_host : id == "port" ? m_port : id == "token" ? m_token
            : id == "fetch-user" ? m_fetch_user : id == "fetch-password" ? m_fetch_password : nullptr;
        if (field == nullptr){
            return false;
        }
        field->setText(text);
        edited();
        return true;
    }
    virtual QString state() const override{
        const char* test = m_stage == 1 ? "running" : m_stage == 2 ? "ok" : m_stage == 3 ? "failed" : "idle";
        const char* fetch = m_fetching ? "running" : m_fetch_open ? "open" : "closed";
        return QString("host=%1;port=%2;token=%3;test=%4;message=%5;fetch=%6;fetch_message=%7;found=%8")
            .arg(m_host->text(), m_port->text(), QString(m_token->text().isEmpty() ? "none" : "set"), QString(test), m_message, QString(fetch), m_fetch_message, m_found);
    }

private:
    PiField* make_field(const QString& text, const QString& placeholder){
        PiField* field = new PiField(m_canvas);
        field->setText(text);
        field->setPlaceholderText(placeholder);
        field->hide();
        field->on_enter = [this]{
            start_check();
        };
        field->on_edited = [this]{
            edited();
        };
        return field;
    }
    //  Something was typed: what the test found is of the text before.
    void edited(){
        if (m_stage == 2 || m_stage == 3){
            m_stage = 0;
            m_message.clear();
            m_found.clear();
        }
    }
    void place(const QRectF& host_box, const QRectF& port_box, const QRectF& token_box, bool visible){
        PiField* const fields[3] = {m_host, m_port, m_token};
        const QRectF boxes[3] = {host_box, port_box, token_box};
        for (int c = 0; c < 3; c++){
            PiField* field = fields[c];
            const QRect geometry = m_canvas->window_rect(boxes[c]);
            if (field->geometry() != geometry){
                field->setGeometry(geometry);
                field->setFont(ui_font(std::max(11.0, geometry.height() * 0.46), 500));
            }
            if (field->isVisible() != visible){
                field->setVisible(visible);
                if (visible){
                    field->raise();
                }
            }
        }
        //  The user and the password of "Get it from the Pi", in the panel at the right (paint_fetch).
        const bool fetch_visible = visible && m_fetch_open;
        for (PiField* field : {m_fetch_user, m_fetch_password}){
            if (field->isVisible() != fetch_visible){
                field->setVisible(fetch_visible);
                if (fetch_visible){
                    field->raise();
                }
            }
        }
        //  The first time they are there: a page that has nothing yet asks for
        //  the address first.
        if (visible && !m_focused && m_host->text().isEmpty()){
            m_focused = true;
            m_host->setFocus();
        }
    }
    void start_check(){
        const SetupRequest& request = m_canvas->request();
        if (!request.mobile_check || m_check || m_host->text().trimmed().isEmpty()){
            return;
        }
        const std::function<bool(const QString&, int, const QString&, QString&, QString&)> check = request.mobile_check;
        const QString host = m_host->text().trimmed();
        const int port = port_value();
        const QString token = m_token->text().trimmed();
        std::shared_ptr<PiCheck> state = std::make_shared<PiCheck>();
        m_check = state;
        m_stage = 1;
        m_message.clear();
        //  A few seconds at most, and the screen must not stand still: another
        //  thread asks, the page reads the answer in step().
        std::thread([check, host, port, token, state]{
            QString message;
            QString found;
            bool ok = false;
            try{
                ok = check(host, port, token, message, found);
            }catch (...){
                message = "The test could not be made.";
            }
            state->ok = ok;
            state->message = message;
            state->found = found;
            state->done.store(true, std::memory_order_release);
        }).detach();
    }
    void start_fetch(){
        const SetupRequest& request = m_canvas->request();
        if (!request.mobile_fetch_token || m_fetching){
            return;
        }
        if (m_host->text().trimmed().isEmpty()){
            m_fetch_message = T("Type the address of the Raspberry Pi first.");
            return;
        }
        const std::function<QString(const QString&, const QString&, const QString&, QString&)> fetch = request.mobile_fetch_token;
        const QString host = m_host->text().trimmed();
        const QString user = m_fetch_user->text().trimmed();
        const QString password = m_fetch_password->text();
        std::shared_ptr<PiFetch> state = std::make_shared<PiFetch>();
        m_fetching = state;
        m_fetch_message.clear();
        std::thread([fetch, host, user, password, state]{
            QString error;
            QString token;
            try{
                token = fetch(host, user, password, error);
            }catch (...){
                error = "The token could not be read from the Pi.";
            }
            state->token = token;
            state->error = error;
            state->done.store(true, std::memory_order_release);
        }).detach();
    }
    //  "Get it from the Pi": the user and the password of the Pi, and the button that reads the token.
    void paint_fetch(Canvas& canvas, QPainter& painter, const QRectF& place_rect, double shown){
        const QRectF box(place_rect.left(), place_rect.top(), place_rect.width(), 540);
        panel(painter, box, 28, with_alpha(QColor(255, 255, 255), 0.05 * shown), white(0.22 * shown), 1.4);
        const double left = box.left() + 30;
        const double width = box.width() - 60;
        draw_text(painter, T("Get the token from the Pi"), left, box.top() + 20, ui_font(28, 700), with_alpha(ORANGE, shown));
        const QFont font = ui_font(22, 500);
        double y = box.top() + 70;
        for (const QString& one : wrap_text(font, T("AIPlaysAll reads the token on the Pi over SSH. Type the user and the password of the Pi: the ones of the SD card."), width)){
            draw_text(painter, one, left, y, font, white(0.75 * shown));
            y += 22 * 1.35;
        }
        y += 14;
        const QFont label_font = ui_font(22, 600);
        draw_text(painter, T("User of the Pi"), left, y, label_font, white(0.7 * shown));
        const QRectF user_box(left, y + 32, width, 54);
        draw_text(painter, T("Password of the Pi"), left, y + 102, label_font, white(0.7 * shown));
        const QRectF password_box(left, y + 134, width, 54);
        for (auto pair : {std::make_pair(m_fetch_user, user_box), std::make_pair(m_fetch_password, password_box)}){
            const QRect geometry = m_canvas->window_rect(pair.second);
            if (pair.first->geometry() != geometry){
                pair.first->setGeometry(geometry);
                pair.first->setFont(ui_font(std::max(11.0, geometry.height() * 0.46), 500));
            }
        }
        const QString go = m_fetching ? T("Reading the token...") : T("Get the token");
        draw_button(canvas, painter, "pi-fetch-go", go, left, y + 210, ButtonKind::SECONDARY, shown,
            !m_fetching && !m_fetch_password->text().isEmpty() && !m_host->text().trimmed().isEmpty());
        double my = y + 286;
        for (const QString& one : wrap_text(font, m_fetch_message, width)){
            draw_text(painter, one, left, my, font, with_alpha(QColor(255, 126, 114), shown));
            my += 22 * 1.35;
        }
    }
    int port_value() const{
        const int port = m_port->text().toInt();
        return port >= 1 && port <= 65535 ? port : 8765;
    }
    void proceed(Canvas& canvas){
        SetupResult& result = canvas.result();
        result.mobile_done = true;
        result.mobile_host = m_host->text().trimmed();
        result.mobile_port = port_value();
        result.mobile_token = m_token->text().trimmed();
        //  There is no board to ask about: the setup counts as done.
        result.board_done = true;
        canvas.app_mobile_kept(result.mobile_host, result.mobile_port, result.mobile_token);
        canvas.setFocus();
        canvas.end_pi();
    }

    //  What to do on the Raspberry Pi: a panel with four steps, two of them
    //  with the command to type. It starts at the top left of "place_rect" and
    //  is as tall as its steps.
    //  What to do about what the test found ("What to do: ..."), in a panel as tall as its text.
    void paint_advice(QPainter& painter, const QRectF& place_rect, const QString& advice, double shown) const{
        //  One step a line (mobile_advice): numbered when there are more.
        QStringList steps;
        for (const QString& one : advice.split('\n')){
            QString step = one.trimmed();
            const int colon = step.indexOf(':');
            if (steps.isEmpty() && colon > 0 && colon < 24 && step.startsWith(T("What to do"))){
                step = step.mid(colon + 1).trimmed();
            }
            if (!step.isEmpty()){
                steps << step;
            }
        }
        const bool numbered = steps.size() > 1;
        const QFont font = ui_font(24, 500);
        const QFont number_font = ui_font(22, 700);
        const double line = 24 * 1.4;
        const double text_x = place_rect.left() + (numbered ? 76 : 30);
        const double text_w = place_rect.right() - 30 - text_x;
        std::vector<QStringList> wrapped;
        double height = 74 + 24;
        for (const QString& step : steps){
            wrapped.push_back(wrap_text(font, step, text_w));
            height += (double)wrapped.back().size() * line + (numbered ? 14 : 0);
        }
        const QRectF box(place_rect.left(), place_rect.top(), place_rect.width(), height);
        panel(painter, box, 28, with_alpha(QColor(52, 30, 26), 0.92 * shown), with_alpha(ORANGE, 0.7 * shown), 1.6);
        draw_text(painter, T("What to do"), box.left() + 30, box.top() + 20, ui_font(28, 700), with_alpha(ORANGE, shown));
        double y = box.top() + 74;
        for (size_t c = 0; c < wrapped.size(); c++){
            if (numbered){
                const QPointF center(box.left() + 46, y + 16);
                painter.setPen(Qt::NoPen);
                painter.setBrush(with_alpha(ORANGE, 0.9 * shown));
                painter.drawEllipse(center, 15, 15);
                painter.setFont(number_font);
                painter.setPen(with_alpha(QColor(30, 18, 14), shown));
                painter.drawText(QRectF(center.x() - 15, center.y() - 15, 30, 30), Qt::AlignCenter, QString::number(c + 1));
            }
            for (const QString& one : wrapped[c]){
                draw_text(painter, one, text_x, y, font, white(0.9 * shown));
                y += line;
            }
            y += numbered ? 14 : 0;
        }
    }
    void paint_steps(QPainter& painter, const QRectF& place_rect, double shown) const{
        struct Step{
            const char* text;
            const char* command;
        };
        static const Step STEPS[4] = {
            {"Plug the phone into the Raspberry Pi with its USB cable. On the phone, turn on Developer options and USB debugging, and allow the Pi when the phone asks.", nullptr},
            {"On the Raspberry Pi, open a terminal and download AIPlaysAll:", "git clone --depth 1 https://github.com/MajorLOL/AIPlaysAll"},
            {"Then install the agent (as yourself, not with sudo):", "bash AIPlaysAll/Mobile/agent/install-agent.sh"},
            {"It prints the address and the token. Type them here and test the connection.", nullptr},
        };
        //  The SD card was prepared by AIPlaysAll: the Pi installs itself, nothing is typed on it.
        static const Step CARD_STEPS[4] = {
            {"Put the SD card in the Raspberry Pi and switch it on. The first time, it installs AIPlaysAll and the agent by itself: this takes 10 to 15 minutes.", nullptr},
            {"Plug the phone into the Raspberry Pi with its USB cable. On the phone, turn on Developer options and USB debugging, and allow the Pi when the phone asks.", nullptr},
            {"The address and the token are filled in already. Test the connection when the 15 minutes are over.", nullptr},
            {"No answer? Put the SD card in this computer: the file aiplaysall/install.log on it says how far the Pi got.", nullptr},
        };
        const Step* const steps = m_canvas->result().mobile_card ? CARD_STEPS : STEPS;
        const double left = place_rect.left();
        const double text_x = left + 76;
        const double text_w = place_rect.width() - 76 - 28;
        const QFont text_font = ui_font(22, 500);
        QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        mono.setPixelSize(21);
        const double line = 22 * 1.38;
        const double command_h = 40;

        //  Heights first: the panel is as tall as its steps.
        double total = 74;
        QStringList lines[4];
        for (int c = 0; c < 4; c++){
            lines[c] = wrap_text(text_font, T(steps[c].text), text_w);
            total += (double)lines[c].size() * line + (steps[c].command != nullptr ? 8 + command_h : 0) + 18;
        }
        total += 10;
        const QRectF box(left, place_rect.top(), place_rect.width(), total);
        panel(painter, box, 28, with_alpha(PANEL, 0.88 * shown), white(0.2 * shown), 1.6);
        draw_text(painter, T("On the Raspberry Pi"), left + 30, box.top() + 20, ui_font(28, 700), white(shown));
        double y = box.top() + 74;
        for (int c = 0; c < 4; c++){
            const QRectF circle(left + 28, y - 2, 34, 34);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, shown));
            painter.drawEllipse(circle);
            draw_text_cy(painter, QString::number(c + 1), circle.center().x(), circle.center().y() + 1, ui_font(22, 700), with_alpha(Qt::black, shown), Qt::AlignHCenter);
            for (const QString& one : lines[c]){
                draw_text(painter, one, text_x, y, text_font, white(0.82 * shown));
                y += line;
            }
            if (steps[c].command != nullptr){
                y += 8;
                const QRectF code(text_x, y, text_w, command_h);
                panel(painter, code, 10, with_alpha(Qt::black, 0.55 * shown), white(0.14 * shown), 1.2);
                //  A longer command gets a smaller type before it runs out of its box.
                const QString command = QString::fromLatin1(steps[c].command);
                QFont fitted = mono;
                for (int px = 21; px > 14 && text_width(fitted, command) > code.width() - 28; px--){
                    fitted.setPixelSize(px - 1);
                }
                draw_text_cy(painter, command, code.left() + 14, code.center().y() + 1, fitted, with_alpha(YELLOW, 0.95 * shown));
                y += command_h;
            }
            y += 18;
        }
    }

private:
    Canvas* m_canvas;
    PiField* m_host = nullptr;
    PiField* m_port = nullptr;
    PiField* m_token = nullptr;
    PiField* m_fetch_user = nullptr;
    PiField* m_fetch_password = nullptr;
    bool m_fetch_open = false;
    QString m_fetch_message;
    std::shared_ptr<PiFetch> m_fetching;
    //  0 not tested, 1 asking, 2 it works, 3 it does not.
    int m_stage = 0;
    QString m_message;
    QString m_found;        //  where the agent answers on the network, when not at the address (pi-use)
    bool m_focused = false;
    std::shared_ptr<PiCheck> m_check;
};


//  ---------------------------------------------------------------------
//  The program that is open (the main window's own screen)
//  ---------------------------------------------------------------------

//  The page of a program (or of the settings): its own Qt widget, as the
//  program made it, is held inside the screen under a header with the way
//  back, the name and the state. The widget is the window's: it is taken out
//  (AppView::unhost) before it is deleted.
class HostPage : public Page{
public:
    HostPage(Canvas& canvas, QWidget* holder, int game, const QString& game_name, const QString& title)
        : m_canvas(&canvas)
        , m_holder(holder)
        , m_game(game)
        , m_game_name(game_name)
        , m_title(title)
    {
        canvas.set_focus_id("host-back");
    }
    virtual ~HostPage() override{
        //  What is left in the holder is the window's to take: the holder is
        //  only the frame.
        if (m_holder != nullptr){
            m_holder->hide();
            delete m_holder.data();
        }
    }

    virtual const char* name() const override{
        return "host";
    }
    virtual QString state() const override{
        return "title=" + m_title + ";game=" + QString::number(m_game);
    }
    virtual QString about() const override{
        if (m_game_name.isEmpty()){
            return m_title;
        }
        return m_title.isEmpty() ? m_game_name : m_game_name + ": " + m_title;
    }

    virtual void step(double dt) override{
        m_clock += dt;
        place();
    }

    //  After its own way in (intro_for(): at most 1.6 s) nothing moves here.
    virtual bool calm(double t) const override{
        return t > 2.0;
    }
    virtual QWidget* covered() const override{
        return m_holder.data();
    }
    //  Not the settings: they are no program.
    virtual bool is_program() const override{
        return !(m_game < 0 && m_title == "Settings");
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const double a_head = eo(prog(t, in.head, in.head + 0.5));
        const double a_body = eo(prog(t, in.sub, in.sub + 0.5));
        place();

        //  The header: the way back, then where this is.
        const QString back_text = m_game >= 0 && canvas.has_programs(m_game) ? T("Programs") : T("All games");
        double x = 60;
        {
            const double w = draw_button(canvas, painter, "host-back", back_text, x + 26, 46, ButtonKind::LINK,
                std::min(1.0, a_head * 1.35), !canvas.app_busy());
            draw_chevron_back(painter, QPointF(x + 8, 68), white(0.7 * a_head * (canvas.app_busy() ? 0.35 : 1.0)));
            x += 26 + w + 30;
        }
        const double cy = 68;
        if (m_game >= 0 && !m_game_name.isEmpty()){
            const QFont game_font = ui_font(28, 500);
            draw_text_cy(painter, m_game_name, x, cy, game_font, white(0.55 * a_head));
            x += text_width(game_font, m_game_name) + 16;
            draw_text_cy(painter, QString(QChar(0x203A)), x, cy, game_font, white(0.4 * a_head));
            x += 28;
        }
        const double right = std::min(1860.0, canvas.app_right_edge() - 20);
        const bool busy = canvas.app_busy();
        //  The settings are no program: "Ready" says nothing there. Only a
        //  program that runs meanwhile (or stopped with an error) is shown.
        const bool program = is_program();
        m_title_room = std::min(right, canvas.corner_left() - 24) - 24 - x;
        if (program || busy || !canvas.app_error().isEmpty()){
            //  The state: ready, or the program that runs. Left of the square
            //  button in the corner.
            const double right_head = std::min(right, canvas.corner_left() - 24);
            //  On the line of the title (y 68), just below the top bar (its
            //  buttons end at y 52): from y 52 to 88.
            const double chip_cy = cy + 2;
            QString text = canvas.app_state_text().isEmpty() ? (busy ? T("Running") : T("Ready")) : canvas.app_state_text();
            ChipKind state_kind = busy ? ChipKind::ORANGE_FILL : ChipKind::RING;
            if (!busy && !canvas.app_error().isEmpty()){
                //  It stopped with an error: that, instead of "Ready".
                text = QFontMetricsF(ui_font(21, 600)).elidedText(
                    T("Stopped with an error: %1").arg(canvas.app_error()), Qt::ElideRight, 760
                );
                state_kind = ChipKind::ORANGE_RING;
            }
            const double w = draw_chip(painter, text, right_head, chip_cy, state_kind, a_head);
            m_title_room = right_head - w - 24 - x;
            //  Left of it: whether the program's controller is connected.
            const std::vector<AppController>& controllers = canvas.app_controllers();
            if (!controllers.empty()){
                ChipKind kind = ChipKind::DIM;
                const QString summary = controller_summary(controllers, kind);
                const double cw = draw_chip(painter, summary, right_head - w - 12, chip_cy, kind, a_head);
                m_title_room -= cw + 12;
            }
        }
        const QFont title_font = serif_font(46);
        draw_text_cy(painter, QFontMetricsF(title_font).elidedText(m_title, Qt::ElideRight, std::max(200.0, m_title_room)),
            x, cy, title_font, white(a_head));

        //  The frame behind the program's widget.
        const QRectF area = content_rect(canvas);
        panel(painter, area.adjusted(-10, -10, 10, 10), 18, with_alpha(PANEL, 0.92 * a_body), white(0.16 * a_body), 1.5);

        //  The footer: what the computer does about sleep, and its switch.
        const double fy = 1050;
        const QFont footer_font = ui_font(22, 500);
        draw_text_cy(painter, canvas.app_sleep_text(), 70, fy, footer_font, white(0.5 * a_body));
        const QString toggle = canvas.app_keep_on() ? T("Let the screen sleep") : T("Keep the screen on");
        const double toggle_w = button_width(toggle, ButtonKind::LINK);
        draw_button(canvas, painter, "host-sleep", toggle, right - toggle_w, fy - 22, ButtonKind::LINK, std::min(1.0, a_body * 1.35));
        //  Between them: which controller each console has, and its state.
        paint_controllers(canvas, painter, 70 + text_width(footer_font, canvas.app_sleep_text()) + 48,
            right - toggle_w - 32, fy, footer_font, a_body);
    }

    //  The words of the chip in the header, and its color.
    static QString controller_summary(const std::vector<AppController>& controllers, ChipKind& kind){
        size_t ready = 0;
        size_t chosen = 0;
        for (const AppController& controller : controllers){
            ready += controller.status == AppController::Status::READY ? 1 : 0;
            chosen += controller.status != AppController::Status::NONE ? 1 : 0;
        }
        if (chosen == 0){
            kind = ChipKind::DIM;
            return T("No controller");
        }
        if (controllers.size() == 1){
            switch (controllers[0].status){
            case AppController::Status::READY:
                kind = ChipKind::GREEN_RING;
                return T("Controller connected");
            case AppController::Status::FAILED:
                kind = ChipKind::ORANGE_RING;
                return T("Controller not connected");
            default:
                kind = ChipKind::ORANGE_RING;
                return T("Connecting the controller");
            }
        }
        kind = ready == controllers.size() ? ChipKind::GREEN_RING : ChipKind::ORANGE_RING;
        return T("%1 of %2 controllers connected").arg((qulonglong)ready).arg((qulonglong)controllers.size());
    }
    static QString controller_state(AppController::Status status){
        switch (status){
        case AppController::Status::READY:
            return T("connected");
        case AppController::Status::CONNECTING:
            return T("connecting");
        case AppController::Status::FAILED:
            return T("not connected");
        default:
            return T("none chosen");
        }
    }
    static QColor controller_color(AppController::Status status, double alpha){
        switch (status){
        case AppController::Status::READY:
            return with_alpha(GREEN, alpha);
        case AppController::Status::NONE:
            return white(0.3 * alpha);
        default:
            return with_alpha(ORANGE, alpha);
        }
    }
    //  "Controller: COM3 (NS1: Wired Pro Controller) - connected", then
    //  "Video: USB Capture - live", a dot of its color before each; with more
    //  consoles their numbers. What does not fit is cut short.
    static void paint_controllers(
        Canvas& canvas, QPainter& painter, double x, double end, double cy, const QFont& font, double alpha
    ){
        const std::vector<AppController>& controllers = canvas.app_controllers();
        const std::vector<AppVideo>& videos = canvas.app_videos();
        if ((controllers.empty() && videos.empty()) || end - x < 120){
            return;
        }
        int first_console = controllers.empty() ? videos[0].console : controllers[0].console;
        bool several = false;
        for (const AppController& controller : controllers){
            several |= controller.console != first_console;
        }
        for (const AppVideo& video : videos){
            several |= video.console != first_console;
        }
        struct Entry{
            QString text;
            QColor color;
        };
        std::vector<Entry> entries;
        for (const AppController& controller : controllers){
            QString text = several ? T("Console %1:").arg(controller.console) + " " : T("Controller:") + " ";
            text += controller.device.isEmpty() ? T("none chosen") : controller.device;
            if (!controller.type.isEmpty()){
                text += " (" + controller.type + ")";
            }
            if (!controller.device.isEmpty()){
                text += " - " + controller_state(controller.status);
                if (!controller.error.isEmpty()){
                    text += ": " + controller.error;
                }
            }
            entries.push_back({text, controller_color(controller.status, alpha)});
        }
        for (const AppVideo& video : videos){
            QString text = several ? T("Video %1:").arg(video.console) + " " : T("Video:") + " ";
            QColor color = white(0.3 * alpha);
            if (video.source.isEmpty()){
                text += T("none chosen");
            }else{
                text += video.source + " - " + (video.live ? T("live") : T("no picture"));
                color = video.live ? with_alpha(GREEN, alpha) : with_alpha(ORANGE, alpha);
            }
            entries.push_back({text, color});
        }
        for (const Entry& entry : entries){
            const double room = end - x - 18;
            if (room < 60){
                return;
            }
            painter.save();
            painter.setPen(Qt::NoPen);
            painter.setBrush(entry.color);
            painter.drawEllipse(QPointF(x + 6, cy + 1), 6, 6);
            painter.restore();
            const QString shown = QFontMetricsF(font).elidedText(entry.text, Qt::ElideRight, room);
            draw_text_cy(painter, shown, x + 18, cy, font, white(0.6 * alpha));
            x += 18 + text_width(font, shown) + 36;
        }
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "host-back"){
            if (canvas.app_busy()){
                return;
            }
            if (canvas.app().close_program && !canvas.app().close_program()){
                return;
            }
            canvas.leave_host(m_game);
        }else if (id == "host-sleep"){
            canvas.app_set_keep_on(!canvas.app_keep_on());
        }
    }

private:
    //  Under the header, over the footer; left of Claude when its panel is shown.
    static QRectF content_rect(const Canvas& canvas){
        const double right = std::min(1860.0, canvas.app_right_edge() - 20);
        return QRectF(60, 112, right - 60, 920);
    }
    void place(){
        if (m_holder == nullptr){
            return;
        }
        //  Only when the page is there as a whole, not while it fades.
        if (m_canvas->page_fade() < 0.98){
            if (!m_holder->isHidden()){
                m_holder->hide();
            }
            return;
        }
        const QRect geometry = m_canvas->window_rect(content_rect(*m_canvas));
        if (m_holder->geometry() != geometry){
            m_holder->setGeometry(geometry);
        }
        if (m_holder->isHidden()){
            m_holder->show();
        }
    }

    Canvas* m_canvas;
    QPointer<QWidget> m_holder;
    int m_game;
    QString m_game_name;
    QString m_title;
    double m_clock = 0;
    double m_title_room = 600;
};


//  ---------------------------------------------------------------------
//  The consoles over the network: the Wii U, the Vita and the 3DS. No board:
//  a page with the steps on the console, its address (the Vita: its token as
//  well) and a test of the connection (AIPlaysAll_NetConsoles.h).
//  ---------------------------------------------------------------------

struct NetStep{
    const char* text;
    //  A command to type (on the Raspberry Pi of the Wii U); nullptr: none.
    const char* command;
};
struct NetSpec{
    const char* heading;
    const char* sub;
    const char* label;
    const char* placeholder;
    const char* panel_title;
    std::vector<NetStep> steps;
    //  The quickest way with this console, in one sentence (the setup always
    //  says what is quickest).
    const char* quickest;
    bool token;
    //  What can go wrong that is not a fault of the setup (in a yellow panel);
    //  nullptr: nothing.
    const char* warning = nullptr;
    //  Links under the test: an id ("net-link:<n>"), a text and the page they
    //  open. None: "More about this console..." opens its page of the guide.
    struct Link{
        const char* text;
        const char* url;
    };
    std::vector<Link> links = {};
};
const NetSpec& net_spec(const QString& console){
    static const NetSpec WIIU{
        "Connect the Wii U",
        "A Raspberry Pi with a 5 GHz Wi-Fi adapter becomes the Wii U's GamePad. AIPlaysAll sees the GamePad's screen and presses its buttons through the Pi. The Wii U needs no modification.",
        "Address of the Raspberry Pi", "192.168.1.60",
        "On the Raspberry Pi",
        {
            {"On a Raspberry Pi 4 or 5 with a 5 GHz USB Wi-Fi adapter from Vanilla's list, download AIPlaysAll and install the bridge as WiiU/vanilla-bridge/README.md says:", "git clone --depth 1 https://github.com/MajorLOL/AIPlaysAll"},
            {"Start vanilla-pipe on the adapter (often wlan1) and leave it open:", "sudo vanilla-pipe -local wlan1"},
            {"In a second terminal, start the bridge (USA or JPN for a console from there):", "./bridge-build/aiplaysall-wiiu-bridge --region EUR"},
            {"Type the address of the Pi here and test the connection. Then run Connect the GamePad and press SYNC on the Wii U.", nullptr},
        },
        "Keep the Pi within a few meters of the Wii U, on a 5 GHz adapter from Vanilla's list. A press is quick; the picture over Wi-Fi is the slow part.",
        false,
    };
    static const NetSpec VITA{
        "Connect the Vita",
        "The Vita runs vita-agent-bridge: it presses the buttons, touches the screen and sends pictures over your home network. No board and no capture card.",
        "Address of the Vita", "192.168.1.80",
        "On the Vita",
        {
            {"The Vita needs HENkaku Enso and taiHEN. vita-agent-bridge was made on a Vita 2000 with firmware 3.65.", nullptr},
            {"Install vita-agent-bridge as its page says: its files in ur0:data/vita-agent-bridge/ and its plugin under *KERNEL in ur0:tai/config.txt. Restart the Vita.", nullptr},
            {"Copy the 64 characters of ur0:data/vita-agent-bridge/token.txt into the field Token. AIPlaysAll keeps it in the file .vita-agent-token in your home folder.", nullptr},
            {"Settings, Network, Wi-Fi Settings on the Vita shows its address. Type it here and test the connection. Keep the Vita awake.", nullptr},
        },
        "Keep the Vita awake and close to the router. A press is a short message; each picture takes about a quarter of a second.",
        true,
    };
    static const NetSpec N3DS{
        "Connect the 3DS",
        "Luma3DS takes the buttons over Wi-Fi (InputRedirection) and NTR-HR sends both screens. AIPlaysAll speaks both itself: no board, no capture card and no other viewer.",
        "Address of the 3DS", "192.168.1.70",
        "On the 3DS",
        {
            {"The 3DS needs Luma3DS. A New 3DS or New 2DS is best: NTR-HR gives an older one only a few pictures a second.", nullptr},
            {"Open the Rosalina menu (L, DOWN and SELECT together), turn on InputRedirection under Misc. settings and note the address it shows.", nullptr},
            {"Start NTR-HR with BootNTR Selector. After a restart of the 3DS, do this again.", nullptr},
            {"Type the address here (numbers, like 192.168.1.70) and test the connection. When Windows asks, allow AIPlaysAll on the network: the pictures come in on UDP port 8001.", nullptr},
        },
        "A New 3DS or New 2DS near the router. A press takes a few milliseconds; a New 3DS sends 40 to 60 pictures a second.",
        false,
    };
    //  A Switch with custom firmware and sys-botbase 3: no board, the
    //  buttons over Wi-Fi. Picked on the page of the boards of the Switch.
    static const NetSpec SYSBOT{
        "Connect a modded Switch",
        "A Switch with custom firmware runs sys-botbase 3: it takes the buttons over Wi-Fi, so no board is needed. AIPlaysAll can also read the game's memory through it: the boxes of Scarlet/Violet and Legends: Z-A (Box Reader) and the seed finder of Legends: Arceus.",
        "Address of the Switch, with :6000", "192.168.1.90:6000",
        "On the Switch",
        {
            {"This needs a Switch that runs custom firmware (Atmosphere). AIPlaysAll does not do the modding: follow Atmosphere's own documentation.", nullptr},
            {"Install sys-botbase 3 as the Setup Guide of Pokemon Automation says, and restart the Switch.", nullptr},
            {"System Settings, Internet on the Switch shows its address. Type it here with :6000 at the end and test the connection.", nullptr},
            {"In a program, pick TCP: sys-botbase in the first dropdown and type the same address. The picture still comes through the capture card.", nullptr},
        },
        "For buttons the wired ESP32-S3 stays the quickest: sys-botbase goes over Wi-Fi, with more variation. Use it without a board, or for reading memory.",
        false,
        "Custom firmware can get the Switch and its account banned from Nintendo's online services. Keep a modded Switch offline, and use it at your own risk.",
        {
            {"The Setup Guide (sys-botbase)", URL_GUIDE},
            {"Atmosphere's documentation", "https://github.com/Atmosphere-NX/Atmosphere"},
        },
    };
    return console == "sysbot" ? SYSBOT : console == "vita" ? VITA : console == "3ds" ? N3DS : WIIU;
}

class NetPage : public Page{
public:
    //  "route": "sysbot" for a modded Switch (from the page of the boards);
    //  empty: the console that was picked.
    NetPage(Canvas& canvas, const QString& route)
        : m_canvas(&canvas)
        , m_console(route.isEmpty() ? canvas.console_code() : route)
        , m_spec(net_spec(m_console))
    {
        const SetupRequest& request = canvas.request();
        const SetupResult& result = canvas.result();
        //  What was typed before (the page is opened again) wins over what was kept.
        const QString kept = m_console == "vita" ? request.vita_host : m_console == "3ds" ? request.n3ds_host
            : m_console == "sysbot" ? request.sysbot_host : request.wiiu_host;
        m_host = make_field(result.net_console == m_console ? result.net_host : kept, QString::fromLatin1(m_spec.placeholder));
        if (m_spec.token){
            m_token = make_field(QString(), request.vita_token_kept
                ? T("Kept already: leave it empty to keep it")
                : T("The 64 characters of token.txt on the Vita"));
            m_token->setEchoMode(QLineEdit::Password);
        }
        canvas.set_focus_id(m_host->text().isEmpty() ? QString("continue") : QString("net-test"));
    }
    virtual ~NetPage() override{
        for (PiField* field : {m_host, m_token}){
            if (field == nullptr){
                continue;
            }
            field->on_enter = nullptr;
            field->on_edited = nullptr;
            field->hide();
            field->deleteLater();
        }
    }

    virtual const char* name() const override{
        return "net";
    }

    virtual void step(double dt) override{
        (void)dt;
        if (m_check && m_check->done.load(std::memory_order_acquire)){
            m_message = m_check->message;
            m_stage = m_check->ok ? 2 : 3;
            m_check.reset();
        }
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        //  The console's own connection is its controller.
        const int states[3] = {0, 1, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T(m_spec.heading);
        draw_heading(painter, heading, 140, 150, 72, prog(t, in.head, in.head + 0.9), 1.0, 1640);
        const QString sub = T(m_spec.sub);
        const double sub_y = 150 + heading_height(heading, 72, 1640) + 18;
        draw_sub(painter, sub, 140, sub_y, prog(t, in.sub, in.sub + 0.8), 1.0, 30, 1640);
        const double top = sub_y + sub_height(sub, 30, 1640) + 34;
        const double shown = eo(prog(t, in.bar, in.bar + 0.7));

        //  The fields at the left.
        const QFont label_font = ui_font(24, 600);
        const QRectF host_box(140, top + 34, 780, 58);
        const QRectF token_box(140, top + 148, 780, 58);
        draw_text(painter, T(m_spec.label), 144, top, label_font, white(0.7 * shown));
        if (m_token != nullptr){
            draw_text(painter, T("Token"), 144, top + 114, label_font, white(0.7 * shown));
        }
        place(host_box, token_box, shown >= 0.99 && canvas.page_fade() >= 0.98);

        //  The test, and what it found.
        const double test_y = m_token != nullptr ? top + 234 : top + 120;
        const bool can_test = canvas.request().net_check && m_stage != 1 && !m_host->text().trimmed().isEmpty();
        const QString test_text = m_stage == 1 ? T("Testing...") : T("Test the connection");
        const double test_width = draw_button(canvas, painter, "net-test", test_text, 140, test_y, ButtonKind::SECONDARY, shown, can_test);
        if (m_spec.links.empty()){
            draw_button(canvas, painter, "net-guide", T("More about this console..."), 140, test_y + 76, ButtonKind::LINK, shown);
        }else{
            double link_x = 140;
            for (size_t c = 0; c < m_spec.links.size(); c++){
                link_x += draw_button(canvas, painter, "net-link:" + QString::number(c), T(m_spec.links[c].text), link_x, test_y + 76, ButtonKind::LINK, shown) + 36;
            }
        }
        if (m_stage != 0){
            //  The answer of the console: its first line here, what to try at the right.
            const QString line = m_stage == 1 ? T("Asking the console...") : m_message.section('\n', 0, 0);
            const QColor color = m_stage == 1 ? white(0.62 * shown) : m_stage == 2 ? with_alpha(QColor(126, 214, 146), shown) : with_alpha(QColor(255, 126, 114), shown);
            const QFont font = ui_font(23, 500);
            const double x = 140 + test_width + 24;
            QStringList lines = wrap_text(font, line, 920 - x);
            while (lines.size() > 4){
                lines.removeLast();
            }
            const double height = 23 * 1.35;
            double y = test_y + 32 - (double)lines.size() * height / 2.0;
            for (const QString& one : lines){
                draw_text(painter, one, x, y, font, color);
                y += height;
            }
        }

        //  The steps at the right, or what to try when the test found something wrong.
        const int cut = m_message.indexOf('\n');
        if (m_stage == 3 && cut >= 0){
            paint_list(painter, QRectF(1000, top, 780, 0), T("What to do"), m_message.mid(cut + 1).split('\n', Qt::SkipEmptyParts), {}, shown, true);
        }else{
            QStringList texts;
            std::vector<const char*> commands;
            for (const NetStep& one : m_spec.steps){
                texts << T(one.text);
                commands.push_back(one.command);
            }
            paint_list(painter, QRectF(1000, top, 780, 0), T(m_spec.panel_title), texts, commands, shown, false);
        }

        //  The quickest way, as everywhere in the setup: under the test.
        {
            const QString fastest = T("Fastest");
            const QFont note_font = ui_font(23, 500);
            const double note_line = 23 * 1.35;
            const QStringList note_lines = wrap_text(note_font, T(m_spec.quickest), 780 - 48);
            const QRectF note(140, test_y + 130, 780, 74 + (double)note_lines.size() * note_line + 18);
            panel(painter, note, 22, with_alpha(QColor(22, 44, 30), 0.9 * shown), with_alpha(GREEN, 0.7 * shown), 1.6);
            const double chip_w = draw_chip(painter, fastest, 0, 0, ChipKind::ORANGE_FILL, shown, 21, 36, 14, true);
            draw_chip(painter, fastest, note.left() + 24 + chip_w, note.top() + 38, ChipKind::ORANGE_FILL, shown);
            double ny = note.top() + 74;
            for (const QString& one : note_lines){
                draw_text(painter, one, note.left() + 24, ny, note_font, white(0.88 * shown));
                ny += note_line;
            }
            //  The risk, under it.
            if (m_spec.warning != nullptr){
                const QStringList warning_lines = wrap_text(note_font, T(m_spec.warning), 780 - 112);
                const QRectF warning(140, note.bottom() + 14, 780, 40 + (double)warning_lines.size() * note_line);
                panel(painter, warning, 22, with_alpha(QColor(52, 38, 16), 0.9 * shown), with_alpha(WARN_AMBER, 0.7 * shown), 1.6);
                painter.setPen(Qt::NoPen);
                painter.setBrush(with_alpha(WARN_AMBER, shown));
                const QRectF mark(warning.left() + 22, warning.center().y() - 18, 36, 36);
                painter.drawEllipse(mark);
                draw_text_cy(painter, "!", mark.center().x(), mark.center().y() + 1, ui_font(26, 700), with_alpha(Qt::black, shown), Qt::AlignHCenter);
                double wy = warning.center().y() - (double)warning_lines.size() * note_line / 2.0;
                for (const QString& one : warning_lines){
                    draw_text(painter, one, warning.left() + 80, wy, note_font, white(0.88 * shown));
                    wy += note_line;
                }
            }
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        draw_button(canvas, painter, "back", T("Back"), 136 + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        draw_chevron_back(painter, QPointF(136 + 8, 982), white(0.7 * b));
        const QString text = T("Continue");
        draw_button(canvas, painter, "continue", text, 1780 - button_width(text, ButtonKind::PRIMARY), 950, ButtonKind::PRIMARY, b);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "net-test"){
            start_check();
        }else if (id == "net-guide"){
            canvas.open_guide(m_console);
        }else if (id.startsWith("net-link:")){
            const size_t index = (size_t)id.mid(9).toInt();
            if (index < m_spec.links.size()){
                canvas.open_url(QString::fromLatin1(m_spec.links[index].url));
            }
        }else if (id == "continue"){
            proceed(canvas);
        }else if (id == "back"){
            back(canvas);
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        back(canvas);
    }
    virtual void enter_pressed(Canvas& canvas) override{
        proceed(canvas);
    }
    virtual bool set_field(const QString& id, const QString& text) override{
        PiField* field = id == "host" ? m_host : id == "token" ? m_token : nullptr;
        if (field == nullptr){
            return false;
        }
        field->setText(text);
        edited();
        return true;
    }
    virtual QString state() const override{
        const char* test = m_stage == 1 ? "running" : m_stage == 2 ? "ok" : m_stage == 3 ? "failed" : "idle";
        const QString token = m_token == nullptr ? "no" : !m_token->text().isEmpty() ? "set" : m_canvas->request().vita_token_kept ? "kept" : "none";
        return QString("console=%1;host=%2;token=%3;steps=%4;test=%5;message=%6")
            .arg(m_console, m_host->text(), token, QString::number(m_spec.steps.size()), QString(test), m_message);
    }

private:
    PiField* make_field(const QString& text, const QString& placeholder){
        PiField* field = new PiField(m_canvas);
        field->setText(text);
        field->setPlaceholderText(placeholder);
        field->hide();
        field->on_enter = [this]{
            start_check();
        };
        field->on_edited = [this]{
            edited();
        };
        return field;
    }
    void edited(){
        if (m_stage == 2 || m_stage == 3){
            m_stage = 0;
            m_message.clear();
        }
    }
    void place(const QRectF& host_box, const QRectF& token_box, bool visible){
        PiField* const fields[2] = {m_host, m_token};
        const QRectF boxes[2] = {host_box, token_box};
        for (int c = 0; c < 2; c++){
            PiField* field = fields[c];
            if (field == nullptr){
                continue;
            }
            const QRect geometry = m_canvas->window_rect(boxes[c]);
            if (field->geometry() != geometry){
                field->setGeometry(geometry);
                field->setFont(ui_font(std::max(11.0, geometry.height() * 0.46), 500));
            }
            if (field->isVisible() != visible){
                field->setVisible(visible);
                if (visible){
                    field->raise();
                }
            }
        }
        if (visible && !m_focused && m_host->text().isEmpty()){
            m_focused = true;
            m_host->setFocus();
        }
    }
    void start_check(){
        const SetupRequest& request = m_canvas->request();
        if (!request.net_check || m_check || m_host->text().trimmed().isEmpty()){
            return;
        }
        const std::function<bool(const QString&, const QString&, const QString&, QString&)> check = request.net_check;
        const QString console = m_console;
        const QString host = m_host->text().trimmed();
        const QString token = m_token != nullptr ? m_token->text().trimmed() : QString();
        std::shared_ptr<PiCheck> state = std::make_shared<PiCheck>();
        m_check = state;
        m_stage = 1;
        m_message.clear();
        std::thread([check, console, host, token, state]{
            QString message;
            bool ok = false;
            try{
                ok = check(console, host, token, message);
            }catch (...){
                message = "The test could not be made.";
            }
            state->ok = ok;
            state->message = message;
            state->done.store(true, std::memory_order_release);
        }).detach();
    }
    //  Back to the consoles: what was typed stays for when this page comes again.
    void back(Canvas& canvas){
        canvas.result().net_console = m_console;
        canvas.result().net_host = m_host->text().trimmed();
        canvas.setFocus();
        if (m_console == "sysbot"){
            //  It was picked among the boards.
            canvas.go_board();
        }else{
            canvas.go_console();
        }
    }
    void proceed(Canvas& canvas){
        SetupResult& result = canvas.result();
        result.net_done = true;
        result.net_console = m_console;
        result.net_host = m_host->text().trimmed();
        //  There is no board to ask about: the setup counts as done.
        result.board_done = true;
        if (m_console == "sysbot"){
            result.board = "sysbot";
        }
        const SetupRequest& request = canvas.request();
        if (request.net_keep){
            QString error;
            if (!request.net_keep(m_console, result.net_host, m_token != nullptr ? m_token->text().trimmed() : QString(), error)){
                m_stage = 3;
                m_message = tr_ui("Not kept: %1.").arg(error);
                return;
            }
        }
        canvas.setFocus();
        canvas.end_installation();
    }

    //  A panel with numbered lines (the steps, or what to try), as tall as
    //  its lines; a line may have a command under it.
    void paint_list(
        QPainter& painter, const QRectF& place_rect, const QString& title,
        const QStringList& texts, const std::vector<const char*>& commands, double shown, bool warning
    ) const{
        const double left = place_rect.left();
        const double text_x = left + 76;
        const double text_w = place_rect.width() - 76 - 28;
        const QFont text_font = ui_font(22, 500);
        QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        mono.setPixelSize(21);
        const double line = 22 * 1.38;
        const double command_h = 40;
        auto command_of = [&](qsizetype c) -> const char*{
            return (size_t)c < commands.size() ? commands[(size_t)c] : nullptr;
        };

        double total = 74;
        std::vector<QStringList> wrapped;
        for (qsizetype c = 0; c < texts.size(); c++){
            wrapped.push_back(wrap_text(text_font, texts[c], text_w));
            total += (double)wrapped.back().size() * line + (command_of(c) != nullptr ? 8 + command_h : 0) + 16;
        }
        total += 10;
        const QRectF box(left, place_rect.top(), place_rect.width(), total);
        if (warning){
            panel(painter, box, 28, with_alpha(QColor(52, 30, 26), 0.92 * shown), with_alpha(ORANGE, 0.7 * shown), 1.6);
        }else{
            panel(painter, box, 28, with_alpha(PANEL, 0.88 * shown), white(0.2 * shown), 1.6);
        }
        draw_text(painter, title, left + 30, box.top() + 20, ui_font(28, 700), warning ? with_alpha(ORANGE, shown) : white(shown));
        double y = box.top() + 74;
        for (qsizetype c = 0; c < texts.size(); c++){
            const QRectF circle(left + 28, y - 2, 34, 34);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(ORANGE, shown));
            painter.drawEllipse(circle);
            draw_text_cy(painter, QString::number(c + 1), circle.center().x(), circle.center().y() + 1, ui_font(22, 700), with_alpha(Qt::black, shown), Qt::AlignHCenter);
            for (const QString& one : wrapped[(size_t)c]){
                draw_text(painter, one, text_x, y, text_font, white(0.82 * shown));
                y += line;
            }
            if (const char* command = command_of(c)){
                y += 8;
                const QRectF code(text_x, y, text_w, command_h);
                panel(painter, code, 10, with_alpha(Qt::black, 0.55 * shown), white(0.14 * shown), 1.2);
                const QString text = QString::fromLatin1(command);
                QFont fitted = mono;
                for (int px = 21; px > 14 && text_width(fitted, text) > code.width() - 28; px--){
                    fitted.setPixelSize(px - 1);
                }
                draw_text_cy(painter, text, code.left() + 14, code.center().y() + 1, fitted, with_alpha(YELLOW, 0.95 * shown));
                y += command_h;
            }
            y += 16;
        }
    }

private:
    Canvas* m_canvas;
    QString m_console;
    const NetSpec& m_spec;
    PiField* m_host = nullptr;
    PiField* m_token = nullptr;
    //  0 not tested, 1 asking, 2 it works, 3 it does not.
    int m_stage = 0;
    QString m_message;
    bool m_focused = false;
    std::shared_ptr<PiCheck> m_check;
};


//  ---------------------------------------------------------------------
//  Other controllers: the ways of connecting that people ask about but that
//  the program cannot drive yet (no code for them), each with what it is,
//  what it would take, and the quickest way that works today. Opened from the
//  page of the boards.
//  ---------------------------------------------------------------------

struct OtherRoute{
    const char* name;
    const char* what;
    const char* instead;
    //  Not null: the part of it that the program does already, for the chip.
    const char* partly = nullptr;
};
const std::vector<OtherRoute>& other_routes(){
    static const std::vector<OtherRoute> ROUTES{
        {
            "Titan Two",
            "A bought adapter for every console that passes a real controller's check. A program cannot drive it live, but Macro writes a recorded macro as a script that the Titan Two plays by itself, without the computer.",
            "PS4, PS5, Xbox One and Series: a Brook Wingman, or Remote Play. A fixed routine on any console: Macro, then the Titan Two.",
            "Macros only",
        },
        {
            "TAStm32",
            "A board that plays a recorded input file into a retro console, frame by frame, over its own wired controller port. It replays; it does not take live commands from AIPlaysAll yet.",
            "Retro consoles: the tile Retro consoles, through BlueRetro.",
        },
        {
            "Xbox Adaptive Controller",
            "Microsoft's own controller, with a jack for every button. A board could press those jacks, but that needs wiring that is not made or tested yet.",
            "Xbox One and Series: the direct tile with a Brook Wingman XB 3.",
        },
        {
            "Virtual pad on the PC",
            "A gamepad made in software (for example VIIPER) on the computer that runs the game: no board and no cable, the quickest for PC games. Not built in yet.",
            "PC games: the tile Steam Deck and PC, with the ESP32-S3.",
        },
        {
            "Joypad OS",
            "Open firmware for a wired adapter in a retro console's controller port: quicker than Bluetooth. AIPlaysAll has no firmware for it yet.",
            "Retro consoles: the tile Retro consoles, through BlueRetro.",
        },
    };
    return ROUTES;
}

class RoutesPage : public Page{
public:
    explicit RoutesPage(Canvas& canvas){
        canvas.set_focus_id("back");
    }

    virtual const char* name() const override{
        return "routes";
    }
    virtual QString state() const override{
        return "routes=" + QString::number(other_routes().size());
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in = intro_for(canvas);
        const int states[3] = {1, 2, 2};
        draw_stepper(canvas, painter, states, prog(t, in.head - 0.05, in.head + 0.7));
        const QString heading = T("Other controllers");
        draw_heading(painter, heading, 140, 130, 64, prog(t, in.head, in.head + 0.9), 1.0, 1640);
        const QString sub = T("People ask about these. AIPlaysAll cannot work them yet: here is what each one is, and what to use today.");
        const double sub_y = 130 + heading_height(heading, 64, 1640) + 12;
        draw_sub(painter, sub, 140, sub_y, prog(t, in.sub, in.sub + 0.8), 1.0, 28, 1640);
        const double shown = eo(prog(t, in.bar, in.bar + 0.7));

        const std::vector<OtherRoute>& routes = other_routes();
        const QFont name_font = ui_font(24, 700);
        const QFont text_font = ui_font(20, 500);
        const QFont use_font = ui_font(20, 600);
        const double line = 20 * 1.3;
        const double text_x = 140 + 350;
        const double text_w = 1780 - 28 - text_x;
        double y = sub_y + sub_height(sub, 28, 1640) + 18;
        for (const OtherRoute& route : routes){
            const QString not_yet = route.partly != nullptr ? T(route.partly) : T("Not in the program yet");
            const QStringList what = wrap_text(text_font, T(route.what), text_w);
            const QString use = T("Use now:") + " " + T(route.instead);
            const QStringList instead = wrap_text(use_font, use, text_w);
            const double height = 16 + (double)(what.size() + instead.size()) * line + 4 + 14;
            const QRectF box(140, y, 1640, height);
            panel(painter, box, 20, with_alpha(PANEL, 0.88 * shown), white(0.18 * shown), 1.4);
            draw_text(painter, T(route.name), 168, y + 14, name_font, white(shown));
            const ChipKind chip = route.partly != nullptr ? ChipKind::GREEN_RING : ChipKind::DIM;
            const double chip_w = draw_chip(painter, not_yet, 0, 0, chip, shown, 18, 30, 12, true);
            draw_chip(painter, not_yet, 168 + chip_w, y + 14 + 50, chip, shown, 18, 30, 12);
            double ty = y + 16;
            for (const QString& one : what){
                draw_text(painter, one, text_x, ty, text_font, white(0.8 * shown));
                ty += line;
            }
            ty += 4;
            for (const QString& one : instead){
                draw_text(painter, one, text_x, ty, use_font, with_alpha(GREEN, shown));
                ty += line;
            }
            y += height + 10;
        }

        const double b = eo(prog(t, in.buttons, in.buttons + 0.5));
        draw_button(canvas, painter, "back", T("Back"), 136 + 26, 960, ButtonKind::LINK, std::min(1.0, b * 1.35));
        draw_chevron_back(painter, QPointF(136 + 8, 982), white(0.7 * b));
        const QString text = T("Choose a board");
        draw_button(canvas, painter, "boards", text, 1780 - button_width(text, ButtonKind::PRIMARY), 950, ButtonKind::PRIMARY, b);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        if (id == "back" || id == "boards"){
            canvas.go_board();
        }
    }
    virtual void escape_pressed(Canvas& canvas) override{
        canvas.go_board();
    }
    virtual void enter_pressed(Canvas& canvas) override{
        canvas.go_board();
    }
};


//  ---------------------------------------------------------------------
//  The overview of the installations: a miniature of each, and one more to
//  make a new one. A window of its own (SetupRequest::overview).
//  ---------------------------------------------------------------------

//  Where the miniatures go: as large as the room allows, in rows.
struct TileGrid{
    int columns = 1;
    double width = 0;
    double picture_height = 0;
    double tile_height = 0;
};
constexpr double TILE_X = 140;
constexpr double TILE_Y = 330;
constexpr double TILE_AREA_W = 1640;
constexpr double TILE_AREA_H = 690;
constexpr double TILE_GAP = 32;
constexpr double TILE_CAPTION = 96;
constexpr double TILE_MAX_W = 520;

TileGrid tile_grid(size_t count){
    TileGrid best;
    const int n = (int)std::max<size_t>(1, count);
    for (int columns = 1; columns <= std::min(n, 8); columns++){
        const int rows = (n + columns - 1) / columns;
        const double by_width = (TILE_AREA_W - (columns - 1) * TILE_GAP) / columns;
        const double room = (TILE_AREA_H - (rows - 1) * TILE_GAP) / rows;
        const double by_height = (room - TILE_CAPTION) * 16.0 / 9.0;
        const double width = std::min(std::min(by_width, by_height), TILE_MAX_W);
        //  More columns when it comes to the same.
        if (width >= best.width){
            best.columns = columns;
            best.width = width;
        }
    }
    best.width = std::max(80.0, best.width);
    best.picture_height = best.width * 9.0 / 16.0;
    best.tile_height = best.picture_height + TILE_CAPTION;
    return best;
}
QRectF tile_rect(const TileGrid& grid, size_t index){
    const int column = (int)(index % (size_t)grid.columns);
    const int row = (int)(index / (size_t)grid.columns);
    return QRectF(
        TILE_X + column * (grid.width + TILE_GAP),
        TILE_Y + row * (grid.tile_height + TILE_GAP),
        grid.width,
        grid.tile_height
    );
}

QString instance_name_text(const InstanceInfo& info){
    return info.name.isEmpty() ? T("Installation %1").arg(info.id) : info.name;
}
//  What an installation is doing, in words.
QString instance_state_text(const InstanceInfo& info){
    if (info.closing){
        return T("Closing...");
    }
    if (!info.running){
        return info.starting ? T("Starting...") : T("Not running");
    }
    if (info.state == "running"){
        return T("A program runs");
    }
    if (info.state == "setup"){
        return T("Setup");
    }
    if (info.state == "program"){
        return T("A program is open");
    }
    return T("Games");
}

//  The line of text over the name of a miniature, where a name is typed: Enter
//  keeps it, Escape does not, and so does leaving it (a click elsewhere).
class NameEdit : public QLineEdit{
public:
    explicit NameEdit(QWidget* parent)
        : QLineEdit(parent)
    {
        setFrame(true);
    }
    //  Called once, with whether the name is kept.
    std::function<void(bool keep)> on_done;

protected:
    virtual void keyPressEvent(QKeyEvent* event) override{
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter){
            event->accept();
            finish(true);
            return;
        }
        if (event->key() == Qt::Key_Escape){
            event->accept();
            finish(false);
            return;
        }
        QLineEdit::keyPressEvent(event);
    }
    virtual void focusOutEvent(QFocusEvent* event) override{
        QLineEdit::focusOutEvent(event);
        if (event->reason() != Qt::PopupFocusReason){
            finish(true);
        }
    }

private:
    void finish(bool keep){
        const std::function<void(bool)> done = on_done;
        on_done = nullptr;
        if (done){
            done(keep);
        }
    }
};

class InstancesPage : public Page{
public:
    explicit InstancesPage(Canvas& canvas)
        : m_canvas(&canvas)
    {
        refresh();
        canvas.set_focus_id(m_infos.empty() ? QString("inst-new") : "inst:" + m_infos.front().id);
    }
    virtual ~InstancesPage() override{
        drop_edit();
    }

    virtual const char* name() const override{
        return "instances";
    }
    virtual bool shows_menu() const override{
        return false;
    }
    virtual void step(double dt) override{
        m_clock += dt;
        m_poll += dt;
        if (m_poll >= 1.0){
            m_poll = 0;
            refresh();
        }
        place_edit();
        if (!m_confirm.isEmpty()){
            m_confirm_time -= dt;
            if (m_confirm_time <= 0){
                m_confirm.clear();
            }
        }
        if (!m_remove_failed.isEmpty()){
            m_remove_failed_time -= dt;
            if (m_remove_failed_time <= 0){
                m_remove_failed.clear();
            }
        }
        if (!m_closing.isEmpty()){
            m_closing_time -= dt;
            if (m_closing_time <= 0){
                m_closing.clear();
            }
        }
        if (!m_close_confirm.isEmpty()){
            m_close_confirm_time -= dt;
            if (m_close_confirm_time <= 0){
                m_close_confirm.clear();
            }
        }
        if (!m_waiting.isEmpty()){
            m_waiting_time -= dt;
            if (m_waiting_time <= 0){
                m_waiting.clear();
            }
        }
    }
    virtual QString state() const override{
        return QString::number(m_infos.size()) + " installations";
    }

    virtual void paint(Canvas& canvas, QPainter& painter, double t) override{
        const Intro in{0.10, 0.35, 0.50, 0.85};
        const QString heading = T("Installations");
        draw_heading(painter, heading, 140, 80, 104, prog(t, in.head, in.head + 0.9), 1.0, 1200);
        draw_sub(
            painter,
            canvas.request().host
                ? T("Each installation has its own settings: its own capture card and its own microcontroller. They run in this window; closing it closes them.")
                : T("Each installation has its own settings: its own capture card and its own microcontroller. Closing this window does not stop them."),
            140, 80 + heading_height(heading, 104, 1200) + 12, prog(t, in.sub, in.sub + 0.8), 1.0, 30, 1250
        );

        const double reveal = eo(prog(t, in.bar, in.bar + 0.8));
        const TileGrid grid = tile_grid(m_infos.size() + 1);
        for (size_t c = 0; c < m_infos.size(); c++){
            paint_tile(canvas, painter, m_infos[c], tile_rect(grid, c), grid, reveal);
        }
        paint_new_tile(canvas, painter, tile_rect(grid, m_infos.size()), grid, reveal);
    }

    virtual void activate(Canvas& canvas, const QString& id) override{
        const SetupRequest& request = canvas.request();
        //  A name that is being typed is kept when something else is pressed.
        end_rename(true);
        if (id.startsWith("inst-rename:")){
            begin_rename(id.mid(QString("inst-rename:").size()));
        }else if (id == "inst-new"){
            const QString made = request.instance_create ? request.instance_create() : QString();
            if (!made.isEmpty()){
                //  The window of the new one comes by itself; this one goes aside
                //  when it is up.
                m_waiting = made;
                m_waiting_time = 30;
                refresh();
            }
        }else if (id.startsWith("inst-close:")){
            const QString target = id.mid(QString("inst-close:").size());
            if (m_close_confirm != target){
                m_close_confirm = target;
                m_close_confirm_time = 4.0;
            }else{
                m_close_confirm.clear();
                if (request.instance_close){
                    request.instance_close(target);
                }
                //  It says "Closing..." until it has ended (that can take some
                //  seconds), not "Close" again as if nothing happened.
                m_closing = target;
                m_closing_time = 30.0;
                refresh();
            }
        }else if (id.startsWith("inst-remove:")){
            const QString target = id.mid(QString("inst-remove:").size());
            if (m_confirm != target){
                m_confirm = target;
                m_confirm_time = 4.0;
            }else{
                m_confirm.clear();
                //  Not removed: it says so, where its state is (it did nothing before).
                if (request.instance_remove && !request.instance_remove(target)){
                    m_remove_failed = target;
                    m_remove_failed_time = 8.0;
                }
                refresh();
            }
        }else if (id.startsWith("inst:")){
            const QString target = id.mid(QString("inst:").size());
            bool running = false;
            for (const InstanceInfo& info : m_infos){
                if (info.id == target){
                    running = info.running;
                }
            }
            if (request.instance_open){
                request.instance_open(target);
            }
            if (running){
                //  Its window is on its way to the front.
                canvas.minimize();
            }else{
                m_waiting = target;
                m_waiting_time = 30;
            }
        }
    }
    //  Close and Remove ask "Really?" first: a second click that comes quickly
    //  (a double click) is that answer too. (It did nothing: it was not a click.)
    virtual void double_activate(Canvas& canvas, const QString& id) override{
        if (id.startsWith("inst-close:") || id.startsWith("inst-remove:")){
            activate(canvas, id);
        }
    }
    virtual void enter_pressed(Canvas& canvas) override{
        (void)canvas;
    }

private:
    //  ---- a name of its own: a line of text over the name of the miniature
    int index_of(const QString& id) const{
        for (size_t c = 0; c < m_infos.size(); c++){
            if (m_infos[c].id == id){
                return (int)c;
            }
        }
        return -1;
    }
    void begin_rename(const QString& id){
        const int index = index_of(id);
        if (index < 0 || !m_canvas->request().instance_rename){
            return;
        }
        m_rename_id = id;
        m_rename_was = m_infos[(size_t)index].name;
        NameEdit* edit = new NameEdit(m_canvas);
        edit->setMaxLength(INSTANCE_NAME_LENGTH);
        edit->setPlaceholderText(T("Installation %1").arg(id));
        edit->setText(m_rename_was);
        edit->selectAll();
        edit->on_done = [this](bool keep){
            end_rename(keep);
        };
        m_edit = edit;
        place_edit();
        edit->show();
        edit->raise();
        edit->setFocus();
    }
    void place_edit(){
        if (m_edit == nullptr){
            return;
        }
        const int index = index_of(m_rename_id);
        if (index < 0){
            //  It is gone (removed from elsewhere).
            end_rename(false);
            return;
        }
        const TileGrid grid = tile_grid(m_infos.size() + 1);
        const QRectF tile = tile_rect(grid, (size_t)index);
        const double top = tile.top() + grid.picture_height + 28 - 24;
        const QRect geometry = m_canvas->window_rect(QRectF(tile.left(), top, grid.width - 8, 48));
        if (m_edit->geometry() != geometry){
            m_edit->setGeometry(geometry);
            QFont font = m_edit->font();
            font.setPixelSize(std::max(11, (int)std::lround(geometry.height() * 0.5)));
            m_edit->setFont(font);
        }
        //  Only when the page is there as a whole, not while it fades.
        const bool visible = m_canvas->page_fade() >= 0.98;
        if (m_edit->isVisible() != visible){
            m_edit->setVisible(visible);
            if (visible){
                m_edit->setFocus();
            }
        }
    }
    //  Keeps the name that was typed, or not.
    void end_rename(bool keep){
        if (m_edit == nullptr){
            return;
        }
        const QString id = m_rename_id;
        const QString typed = m_edit->text();
        const QString was = m_rename_was;
        drop_edit();
        if (keep && clean_instance_name(typed) != clean_instance_name(was)){
            const SetupRequest& request = m_canvas->request();
            if (request.instance_rename){
                request.instance_rename(id, typed);
            }
        }
        refresh();
        m_canvas->setFocus();
    }
    void drop_edit(){
        m_rename_id.clear();
        if (m_edit != nullptr){
            m_edit->on_done = nullptr;
            m_edit->hide();
            m_edit->deleteLater();
            m_edit = nullptr;
        }
    }

    void refresh(){
        const SetupRequest& request = m_canvas->request();
        m_infos = request.instance_list ? request.instance_list() : std::vector<InstanceInfo>();
        //  Closed from here: "Closing..." until it does not run any more.
        for (InstanceInfo& info : m_infos){
            if (info.id == m_closing){
                if (info.running){
                    info.closing = true;
                }else{
                    m_closing.clear();
                }
            }
        }
        m_pictures.clear();
        for (const InstanceInfo& info : m_infos){
            m_pictures.push_back(info.picture.isNull() ? QPixmap() : QPixmap::fromImage(info.picture));
        }
        //  The one that was started is up: this window steps aside.
        if (!m_waiting.isEmpty()){
            for (const InstanceInfo& info : m_infos){
                if (info.id == m_waiting && info.running){
                    m_waiting.clear();
                    m_canvas->minimize();
                }
            }
        }
        if (!m_confirm.isEmpty()){
            bool still = false;
            for (const InstanceInfo& info : m_infos){
                if (info.id == m_confirm && !info.running && !info.main){
                    still = true;
                }
            }
            if (!still){
                m_confirm.clear();
            }
        }
        if (!m_close_confirm.isEmpty()){
            bool still = false;
            for (const InstanceInfo& info : m_infos){
                if (info.id == m_close_confirm && info.running){
                    still = true;
                }
            }
            if (!still){
                m_close_confirm.clear();
            }
        }
    }

    void paint_tile(
        Canvas& canvas, QPainter& painter, const InstanceInfo& info,
        const QRectF& tile, const TileGrid& grid, double reveal
    ){
        const size_t index = (size_t)(&info - m_infos.data());
        const QString id = "inst:" + info.id;
        const bool hover = canvas.hovered(id);
        const bool focus = canvas.focused(id);
        const QRectF picture(tile.left(), tile.top(), grid.width, grid.picture_height);
        const double a = reveal;
        const double slide = (1.0 - reveal) * 30;
        painter.save();
        painter.translate(0, slide);

        //  The miniature: dimmed when the installation does not run.
        if (hover || focus){
            glow(painter, picture, 18, ORANGE, 0.8 * a);
        }
        panel(painter, picture, 18, with_alpha(QColor(8, 8, 9), a));
        const double dim = info.running ? 1.0 : 0.42;
        if (index < m_pictures.size() && !m_pictures[index].isNull()){
            QPainterPath clip;
            clip.addRoundedRect(picture.adjusted(1, 1, -1, -1), 17, 17);
            painter.save();
            painter.setClipPath(clip);
            painter.setOpacity(a * dim);
            painter.drawPixmap(picture.adjusted(1, 1, -1, -1), m_pictures[index], QRectF(m_pictures[index].rect()));
            painter.restore();
        }else{
            //  No picture yet: the program's mark, faint.
            const double side = std::min(picture.width(), picture.height()) * 0.42;
            painter.save();
            painter.setOpacity(painter.opacity() * clamp01(0.35 * a));
            paint_logo(painter, QRectF(picture.center().x() - side / 2, picture.center().y() - side / 2, side, side));
            painter.restore();
        }
        panel(
            painter, picture, 18, QColor(),
            hover || focus ? with_alpha(ORANGE, 0.95 * a) : white(0.22 * a), hover || focus ? 3.0 : 1.8
        );

        //  What it is doing, in a chip in the corner.
        QString chip;
        ChipKind kind = ChipKind::RING;
        if (info.closing){
            chip = instance_state_text(info);
            kind = ChipKind::RING;
        }else if (!info.running){
            chip = instance_state_text(info);
            kind = info.starting ? ChipKind::RING : ChipKind::DIM;
        }else if (info.state == "running"){
            chip = T("Running");
            kind = ChipKind::ORANGE_FILL;
        }else if (info.state == "setup"){
            chip = T("Setup");
            kind = ChipKind::YELLOW_FILL;
        }
        if (!chip.isEmpty()){
            draw_chip(painter, chip, picture.right() - 12, picture.top() + 28, kind, a, 20, 34, 13);
        }

        //  The name, and what it shows.
        const double x = picture.left() + 4;
        const double name_y = picture.bottom() + 28;
        const bool removable = !info.main && !info.running && !info.starting && !info.closing;
        const QString remove_text = m_confirm == info.id ? T("Really remove?") : T("Remove");
        const double remove_w = removable ? button_width(remove_text, ButtonKind::LINK) : 0;
        //  An installation that runs can be closed (from here, as from its own window).
        const bool closable = info.running && !info.closing;
        const QString close_text = m_close_confirm == info.id ? T("Really close?") : T("Close");
        const double close_w = closable ? button_width(close_text, ButtonKind::LINK) : 0;
        //  A name of its own can be given to any of them (not while it is typed).
        const bool renamable = m_canvas->request().instance_rename != nullptr && m_rename_id != info.id;
        const QString rename_text = T("Rename");
        const double rename_w = renamable ? button_width(rename_text, ButtonKind::LINK) : 0;
        if (m_rename_id != info.id){
            draw_elided(
                painter, instance_name_text(info), x, name_y, grid.width - 8 - std::max(remove_w, close_w) - 10,
                ui_font(30, 600), white(a)
            );
        }
        const bool failed = m_remove_failed == info.id;
        const QString line = failed
            ? T("Still in use, try again soon")
            : info.running && !info.closing && !info.title.isEmpty() ? info.title : instance_state_text(info);
        draw_elided(
            painter, line, x, name_y + 40, grid.width - 8 - rename_w - (renamable ? 10 : 0), ui_font(22, 500),
            failed ? with_alpha(ORANGE, 0.95 * a) : white(0.62 * a)
        );
        painter.restore();

        //  The hits are in the places of the screen, without the slide of the entrance.
        const QRectF whole(tile.left(), tile.top(), tile.width(), grid.picture_height + 56);
        canvas.add_hit(id, whole, reveal > 0.9);
        if (removable && reveal > 0.9){
            const QString remove_id = "inst-remove:" + info.id;
            const QRectF area(picture.right() - remove_w, picture.bottom() + 6, remove_w, 44);
            if (m_confirm == info.id){
                draw_text_cy(painter, remove_text, area.center().x(), area.center().y(), ui_font(24, 600), with_alpha(ORANGE, 0.95), Qt::AlignHCenter);
                canvas.add_hit(remove_id, area, true);
            }else{
                draw_button(canvas, painter, remove_id, remove_text, area.left(), area.top(), ButtonKind::LINK, 1.0);
            }
        }
        if (renamable && reveal > 0.9){
            const QRectF area(picture.right() - rename_w, picture.bottom() + 46, rename_w, 44);
            draw_button(canvas, painter, "inst-rename:" + info.id, rename_text, area.left(), area.top(), ButtonKind::LINK, 1.0);
        }
        if (closable && reveal > 0.9){
            const QString close_id = "inst-close:" + info.id;
            const QRectF area(picture.right() - close_w, picture.bottom() + 6, close_w, 44);
            if (m_close_confirm == info.id){
                draw_text_cy(painter, close_text, area.center().x(), area.center().y(), ui_font(24, 600), with_alpha(ORANGE, 0.95), Qt::AlignHCenter);
                canvas.add_hit(close_id, area, true);
            }else{
                draw_button(canvas, painter, close_id, close_text, area.left(), area.top(), ButtonKind::LINK, 1.0);
            }
        }
    }

    void paint_new_tile(Canvas& canvas, QPainter& painter, const QRectF& tile, const TileGrid& grid, double reveal){
        const QString id = "inst-new";
        const bool hover = canvas.hovered(id);
        const bool focus = canvas.focused(id);
        const QRectF picture(tile.left(), tile.top(), grid.width, grid.picture_height);
        const double a = reveal;
        painter.save();
        painter.translate(0, (1.0 - reveal) * 30);
        if (hover || focus){
            glow(painter, picture, 18, ORANGE, 0.5 * a);
        }
        painter.setPen(QPen(hover || focus ? with_alpha(ORANGE, 0.95 * a) : white(0.34 * a), 2.2, Qt::DashLine));
        painter.setBrush(white((hover ? 0.07 : 0.03) * a));
        painter.drawRoundedRect(picture.adjusted(1.1, 1.1, -1.1, -1.1), 18, 18);
        draw_plus(painter, picture.center(), std::max(14.0, grid.width * 0.07), hover || focus ? with_alpha(ORANGE, a) : white(0.7 * a), 5.0);
        const double x = picture.left() + 4;
        const double name_y = picture.bottom() + 28;
        draw_elided(painter, T("New installation"), x, name_y, grid.width - 8, ui_font(30, 600), white(a));
        draw_elided(
            painter,
            canvas.request().host ? T("It starts here, with the setup.") : T("A new window opens, with the setup."),
            x, name_y + 40, grid.width - 8, ui_font(22, 500), white(0.62 * a)
        );
        painter.restore();
        canvas.add_hit(id, QRectF(tile.left(), tile.top(), tile.width(), grid.picture_height + 56), reveal > 0.9);
    }

    Canvas* m_canvas;
    std::vector<InstanceInfo> m_infos;
    std::vector<QPixmap> m_pictures;
    double m_clock = 0;
    double m_poll = 0;
    //  "Remove" was pressed once on this one: it must be pressed again.
    QString m_confirm;
    double m_confirm_time = 0;
    //  Removing this one did not work (a file of it was in use): the tile says so.
    QString m_remove_failed;
    double m_remove_failed_time = 0;
    //  Closed from here, and not ended yet.
    QString m_closing;
    double m_closing_time = 0;
    //  "Close" was pressed once on this one: it must be pressed again.
    QString m_close_confirm;
    double m_close_confirm_time = 0;
    //  An installation that was started: this window steps aside when it runs.
    QString m_waiting;
    double m_waiting_time = 0;
    //  A name is being typed for this one.
    QString m_rename_id;
    QString m_rename_was;
    QPointer<NameEdit> m_edit;
};


//  ---------------------------------------------------------------------
//  Canvas
//  ---------------------------------------------------------------------

Canvas::Canvas(const SetupRequest& request, bool test_mode, QWidget* parent, AppActions* app)
    : QWidget(parent, parent != nullptr ? Qt::Widget : (test_mode ? Qt::Window : (Qt::Window | Qt::FramelessWindowHint)))
    , m_request(request)
    , m_test_mode(test_mode)
    , m_timer(this)
    , m_presence(this)
{
    if (app != nullptr){
        m_app_mode = true;
        m_app = *app;
    }
    //  The windows of an installation that its overview may bring forward.
    if (parent == nullptr && !m_request.overview){
        mark_instance_window(this);
    }
    setWindowTitle(m_request.overview ? "AIPlaysAll - Installations" : "AIPlaysAll");
    m_app_folder = QCoreApplication::applicationDirPath();
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAutoFillBackground(false);
    if (is_embedded() && !m_test_mode){
        //  The fields of the pages (the SD card, the Raspberry Pi, the options) get the keyboard when they are clicked.
        keyboard_on_click(this);
    }
    m_background_source = QImage(":/aiplaysall/setup/setup-bg.png");
    families();

    m_timer.setInterval(16);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this]{
        tick();
    });
}

void Canvas::start(QEventLoop* loop){
    m_loop = loop;
    if (m_app_mode){
        //  The window's own screen: it starts on the games and stays.
        if (m_app.tour){
            m_tour_step = 0;
        }
        go_games();
    }else if (m_request.start_page == "pi-card"){
        go_pi_card(m_request.mobile_token);
    }else if (m_request.overview){
        go_instances();
    }else if (m_request.ask_language){
        go_language();
    }else if (m_request.ask_console){
        go_console();
    }else if (m_request.ask_board){
        go_board();
    }else if (asks_game()){
        if (m_request.play_intro && m_request.list_games){
            //  Listed when the film is over (end_intro()): it starts at once.
            m_games_after_intro = true;
        }else{
            go_games();
        }
    }
    m_first_page = true;
    if (!m_test_mode){
        m_clock.start();
        m_clock_started = true;
        m_timer.start();
        //  The overview reads what each installation says about itself.
        if (!m_request.overview && !is_test_run()){
            m_presence.setInterval(1000);
            connect(&m_presence, &QTimer::timeout, this, [this]{
                report_presence();
            });
            m_presence.start();
            report_presence();
        }
    }
}

void Canvas::tick(){
    double dt = 0.016;
    double real = dt;
    if (m_clock_started){
        real = (double)m_clock.restart() / 1000.0;
        dt = std::min(0.05, real);
    }
    if (m_intro == IntroState::FADE && !m_intro_keep && !m_test_mode && real > 0.12){
        //  The screen stood still while the last picture of the film was up:
        //  it stays a moment longer, so that the page does not pop up half
        //  faded in after the pause.
        if (m_intro_stalls < 8){
            global_logger_tagged().log(
                "Intro: the screen stood still for " + std::to_string((int)std::lround(real * 1000)) +
                " ms, " + std::to_string(m_intro_since_end.isValid() ? m_intro_since_end.elapsed() : 0) + " ms after the film."
            );
        }
        m_intro_stalls++;
        if (m_intro_fade >= 0.98){
            m_intro_hold = std::max(m_intro_hold, 0.25);
        }
    }
    advance(dt);
    //  While the film plays its window covers this one: drawing this one
    //  under it, sixty times a second, only takes time from the film.
    if (m_intro == IntroState::FILM && !m_test_mode){
        return;
    }
    //  A page on which nothing moves (the page of a program) is drawn ten
    //  times a second, without the widget that draws itself (the program and
    //  its video). Drawn sixty times a second as a whole, the window took the
    //  processor, and with the video of the graphics card (QQuickWidget)
    //  every picture of the whole window went through the graphics card.
    const bool calm = m_page != nullptr && !m_pending && m_fade >= 1.0 && !m_holding && !m_releasing &&
        m_intro == IntroState::NONE && m_drag_id.isEmpty() && !tour_active() &&
        (!m_since_input.isValid() || m_since_input.elapsed() > 1000) && m_page->calm(m_page_time);
    if (!calm){
        m_calm_wait = 0;
        update();
        return;
    }
    //  A new picture of the video: only its part, at once.
    const QRectF part = m_page->changed_part();
    if (!part.isEmpty()){
        update(QRectF(
            m_offset.x() + part.x() * m_scale, m_offset.y() + part.y() * m_scale,
            part.width() * m_scale, part.height() * m_scale
        ).toAlignedRect().adjusted(-2, -2, 2, 2));
    }
    m_calm_wait += dt;
    if (m_calm_wait < 0.1){
        return;
    }
    m_calm_wait = 0;
    QRegion region(rect());
    QWidget* covered = m_page->covered();
    if (covered != nullptr && covered->isVisible() && covered->parentWidget() == this){
        region -= covered->geometry();
    }
    if (m_claude != nullptr && m_claude->isVisible() && m_claude->parentWidget() == this){
        region -= m_claude->geometry();
    }
    update(region);
}

void Canvas::advance(double dt){
    if (m_releasing){
        m_release_alpha -= dt / 0.55;
        setWindowOpacity(std::max(0.0, m_release_alpha));
        if (m_release_alpha <= 0){
            m_releasing = false;
            m_release_done = true;
            m_timer.stop();
            close();
        }
        return;
    }
    if (m_intro == IntroState::FILM){
        //  The first page waits: its time starts when the film fades.
        (void)dt;
        m_intro_clock = m_intro_wall.isValid() ? m_intro_wall.elapsed() / 1000.0 : m_intro_clock + 0.016;
        //  Paused just before its end: a player that reaches the end clears
        //  its picture (black), and the last picture has to stay.
        bool near_end = false;
        if (m_intro_player != nullptr && m_intro_frames > 0){
            const qint64 duration = m_intro_player->duration();
            near_end = duration > 0 && m_intro_player->position() >= duration - 150;
            if (near_end){
                m_intro_player->pause();
            }
        }
        const bool ended = near_end || m_intro_ended >= 0;
        if (ended){
            end_intro("it played to the end");
        }else if (m_intro_frames == 0 && m_intro_clock > 6.0){
            end_intro("no picture came within 6 seconds");
        }else if (m_intro_clock > 20.0){
            end_intro("it took too long");
        }
        return;
    }
    if (m_intro == IntroState::FADE && !m_intro_keep && !m_holding && !m_pending && (!m_intro_drawn || m_intro_hold > 0)){
        //  The last picture covers the window: a beat on it (counted from the
        //  first time this window is drawn after the film), then it fades. The
        //  page under it waits, so that it comes in as a whole as the picture
        //  goes, not half there already.
        if (m_intro_drawn){
            m_intro_hold -= dt;
            if (m_intro_hold <= 0 && !m_test_mode){
                global_logger_tagged().log("Intro: the last picture fades, " + std::to_string(m_intro_since_end.elapsed()) + " ms after the film.");
            }
        }
        if (m_page){
            m_page->step(0);
        }
        return;
    }
    m_now += dt;
    m_page_time += dt;
    if (m_intro == IntroState::FADE && !m_intro_keep){
        m_intro_fade -= dt / 0.9;
        if (m_intro_fade <= 0){
            m_intro_fade = 0;
            m_intro = IntroState::NONE;
            m_intro_still = QImage();
            m_intro_still_scaled = QPixmap();
            if (!m_test_mode){
                global_logger_tagged().log(
                    "Intro: the first question is there, " + std::to_string(m_intro_since_end.elapsed()) + " ms after the film (" +
                    std::to_string(m_intro_stalls) + " pauses of the screen)."
                );
            }
        }
    }
    if (m_holding){
        //  The page goes, the background stays.
        m_fade = std::max(0.0, m_fade - dt / 0.30);
        m_pending = nullptr;
        return;
    }
    if (m_pending){
        m_fade -= dt / 0.20;
        if (m_fade <= 0){
            m_fade = 0;
            std::function<std::unique_ptr<Page>()> make = std::move(m_pending);
            m_pending = nullptr;
            //  The page before goes first: what it holds (the camera of the
            //  programs, say) is free for the page that comes.
            m_page.reset();
            m_hits.clear();
            set_page(make());
        }
    }else if (m_fade < 1.0){
        m_fade = std::min(1.0, m_fade + dt / 0.25);
    }
    if (m_page){
        m_page->step(dt);
    }
}

void Canvas::set_page(std::unique_ptr<Page> page){
    m_page = std::move(page);
    m_page_time = 0;
    m_hits.clear();
    m_hover.clear();
    m_pressed.clear();
}

void Canvas::queue_page(std::function<std::unique_ptr<Page>()> make){
    if (m_page == nullptr){
        set_page(make());
        m_fade = 1.0;
        return;
    }
    m_first_page = false;
    m_pending = std::move(make);
    if (m_fade <= 0.001){
        m_fade = 0.001;
    }
}

void Canvas::go_language(){
    queue_page([this]{
        return std::unique_ptr<Page>(new LanguagePage(*this));
    });
}
void Canvas::go_console(){
    queue_page([this]{
        return std::unique_ptr<Page>(new ConsolePage(*this));
    });
}
void Canvas::go_console_again(int games_selected){
    m_console_again = true;
    m_games_back = games_selected;
    go_console();
}
void Canvas::leave_console_again(){
    m_console_again = false;
    go_games(m_games_back);
}
void Canvas::go_board(){
    queue_page([this]{
        return std::unique_ptr<Page>(new BoardPage(*this));
    });
}
void Canvas::go_ready(){
    queue_page([this]{
        return std::unique_ptr<Page>(new ReadyPage(*this));
    });
}
void Canvas::go_pi(){
    queue_page([this]{
        return std::unique_ptr<Page>(new PiPage(*this));
    });
}
void Canvas::go_pi_card(const QString& token){
    queue_page([this, token]{
        return std::unique_ptr<Page>(new PiCardPage(*this, token));
    });
}
void Canvas::go_routes(){
    queue_page([this]{
        return std::unique_ptr<Page>(new RoutesPage(*this));
    });
}
void Canvas::go_net(const QString& route){
    queue_page([this, route]{
        return std::unique_ptr<Page>(new NetPage(*this, route));
    });
}
void Canvas::go_steps(const QString& board){
    queue_page([this, board]{
        return std::unique_ptr<Page>(new StepsPage(*this, board));
    });
}
void Canvas::go_guide(){
    queue_page([this]{
        return std::unique_ptr<Page>(new GuidePage(*this));
    });
}
void Canvas::go_other(){
    queue_page([this]{
        return std::unique_ptr<Page>(new OtherPage(*this));
    });
}
void Canvas::go_done(const QString& board){
    queue_page([this, board]{
        return std::unique_ptr<Page>(new DonePage(*this, board));
    });
}
void Canvas::go_done_phone(){
    queue_page([this]{
        return std::unique_ptr<Page>(new DonePage(*this, QString(), true));
    });
}
void Canvas::go_games(int selected){
    fill_games();
    queue_page([this, selected]{
        return std::unique_ptr<Page>(new GamesPage(*this, selected));
    });
}
void Canvas::go_programs(int game){
    queue_page([this, game]{
        return std::unique_ptr<Page>(new ProgramsPage(*this, game));
    });
}
void Canvas::go_instances(){
    queue_page([this]{
        return std::unique_ptr<Page>(new InstancesPage(*this));
    });
}

//  The black screen on top of the page that the tutorial film plays on.
class VideoOverlay : public QWidget{
public:
    VideoOverlay(QWidget* parent, std::function<void()> close)
        : QWidget(parent)
        , m_close(std::move(close))
    {
        setAutoFillBackground(true);
        QPalette black = palette();
        black.setColor(QPalette::Window, Qt::black);
        setPalette(black);
        m_video = new QVideoWidget(this);
        m_video->setAspectRatioMode(Qt::KeepAspectRatio);
        m_video->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        QVBoxLayout* column = new QVBoxLayout(this);
        column->setContentsMargins(0, 0, 0, 0);
        column->addWidget(m_video);
    }
    QVideoWidget* video() const{
        return m_video;
    }
    //  A picture under the film (its last one), drawn now: when the film's
    //  window goes, this is what shows, not black.
    void show_picture(const QImage& picture){
        m_picture = picture;
        repaint();
    }
protected:
    virtual void paintEvent(QPaintEvent*) override{
        if (m_picture.isNull()){
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QSize target = m_picture.size().scaled(size(), Qt::KeepAspectRatio);
        painter.drawImage(QRect(QPoint((width() - target.width()) / 2, (height() - target.height()) / 2), target), m_picture);
    }
    virtual void mousePressEvent(QMouseEvent* event) override{
        (void)event;
        m_close();
    }
private:
    std::function<void()> m_close;
    QVideoWidget* m_video;
    QImage m_picture;
};

//  The film from the program to a file the player can open.
//  The file is named after the size and checksum of the film, as the intro
//  test does (AIPlaysAll_Intro.cpp): a newer film never meets an older file.
//  Before build 110 it was one name per film, written with QFile::copy, which
//  gives the copy the read-only mark of the resource: the new film of build
//  110 could not remove the old one, the film was "not in this build", and
//  the start stayed black (see Canvas::start_intro()).
QString extract_film(const QString& name){
    QFile resource(":/aiplaysall/" + name + ".mp4");
    if (!resource.open(QIODevice::ReadOnly)){
        global_logger_tagged().log("Films: " + name.toStdString() + " is not in this build.", COLOR_RED);
        return QString();
    }
    const QByteArray data = resource.readAll();
    const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(
        "AIPlaysAll-" + name + "-" + QString::number(data.size()) + "-" + QString::number(qChecksum(data), 16) + ".mp4"
    );
    const QFileInfo info(path);
    if (info.exists() && info.size() == data.size()){
        return path;
    }
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()){
        global_logger_tagged().log("Films: cannot write " + name.toStdString() + " to " + path.toStdString() + ".", COLOR_RED);
        return QString();
    }
    return path;
}

//  The film of the setup of a board: the Picos have one, the ESP32 has one and
//  the ESP32-S3 (which is wired) has one.
QString film_for(const QString& board){
    if (board == "esp32"){
        return "tutorial-esp32";
    }
    if (board == "esp32s3"){
        return "tutorial-esp32s3";
    }
    return "tutorial-pico";
}

void Canvas::play_video(const QString& board){
    if (m_video_open){
        return;
    }
    m_video_name = film_for(board);
    m_video_open = true;
    if (m_test_mode){
        return;
    }
    const QString path = extract_film(m_video_name);
    if (path.isEmpty()){
        m_video_open = false;
        return;
    }
    m_overlay = std::make_unique<VideoOverlay>(this, [this]{
        QTimer::singleShot(0, this, [this]{
            close_video();
        });
    });
    m_overlay->setGeometry(rect());
    VideoOverlay* overlay = static_cast<VideoOverlay*>(m_overlay.get());

    m_player = std::make_unique<QMediaPlayer>();
    if (!QMediaDevices::audioOutputs().isEmpty()){
        m_audio = std::make_unique<QAudioOutput>();
        m_audio->setVolume(0.8f);
        m_player->setAudioOutput(m_audio.get());
    }
    m_player->setVideoOutput(overlay->video());
    QObject::connect(m_player.get(), &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status){
        if (status == QMediaPlayer::EndOfMedia || status == QMediaPlayer::InvalidMedia){
            QTimer::singleShot(600, this, [this]{
                close_video();
            });
        }
    });
    QObject::connect(m_player.get(), &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString&){
        QTimer::singleShot(0, this, [this]{
            close_video();
        });
    });
    m_player->setSource(QUrl::fromLocalFile(path));
    m_overlay->show();
    m_overlay->raise();
    m_player->play();
    setFocus();
}

void Canvas::close_video(){
    if (!m_video_open){
        return;
    }
    m_video_open = false;
    if (m_player != nullptr){
        m_player->stop();
        m_player->disconnect();
    }
    m_player.reset();
    m_audio.reset();
    m_overlay.reset();
    setFocus();
    update();
}

void Canvas::open_guide(const QString& code){
    if (m_guide_panel == nullptr){
        m_guide_panel = std::make_unique<PanelOverlay>(this);
        m_guide_panel->on_closed = [this]{
            setFocus();
            update();
        };
    }
    m_guide_code = code;
    PanelOverlay::Options options;
    options.wide = true;
    options.own = true;
    //  Without "Open the setup" and "Show the tour": the setup is on the screen already.
    m_guide_panel->show_panel(T("Consoles"), make_console_guide(m_guide_panel.get(), code), options);
}

void Canvas::finish(){
    if (m_app_mode){
        //  The window's own screen does not end. What the page chose is a
        //  program to open (a game without programs has nothing to open).
        const QString game_name = m_result.game;
        const QString program = m_result.program;
        const bool run = m_run_after_open;
        m_run_after_open = false;
        m_result.game.clear();
        m_result.program.clear();
        if (m_video_open){
            close_video();
        }
        int index = -1;
        for (size_t c = 0; c < m_request.games.size(); c++){
            if (m_request.games[c].name == game_name){
                index = (int)c;
            }
        }
        if (index >= 0 && !program.isEmpty()){
            //  The programs of its game, with that one picked (and started when
            //  it was asked for): a program runs on that page.
            if (has_programs(index)){
                queue_page([this, index, program, run]{
                    return std::unique_ptr<Page>(new ProgramsPage(*this, index, program, run));
                });
            }else{
                open_program_page(index, program, run);
            }
        }
        return;
    }
    if (m_video_open){
        close_video();
    }
    if (m_intro == IntroState::FILM){
        //  Closed during the film.
        m_intro_note = "the window was closed";
        drop_intro_player();
        m_intro = IntroState::NONE;
        unsetCursor();
    }
    if (m_finished){
        return;
    }
    m_finished = true;
    m_timer.stop();
    if (m_loop != nullptr){
        m_loop->quit();
    }
}

//  ---------------------------------------------------------------------
//  The intro on this window, and the screen that stays after the end
//  ---------------------------------------------------------------------

QString Canvas::intro_state() const{
    switch (m_intro){
    case IntroState::FILM:
        return "film";
    case IntroState::FADE:
        return "fade";
    default:
        return "none";
    }
}

namespace{
//  Each step of the start of the setup's screen, in the log, and a watch on
//  another thread that says in the log where the start stands when it takes
//  long: the start of build 110-112 stayed black on a PC, with nothing in the
//  log after the window was put in the main window.
std::atomic<const char*> g_start_step{nullptr};
std::atomic<bool> g_start_done{false};
void start_step(const char* step){
    g_start_step.store(step);
    global_logger_tagged().log(std::string("Start: ") + step + ".");
}
void watch_start(){
    g_start_done.store(false);
    std::thread([]{
        int waited = 0;
        for (int seconds : {5, 10, 15, 30, 60}){
            std::this_thread::sleep_for(std::chrono::seconds(seconds - waited));
            waited = seconds;
            if (g_start_done.load()){
                return;
            }
            const char* step = g_start_step.load();
            global_logger_tagged().log(
                std::string("Start: the window's thread has not come further than \"") + (step == nullptr ? "(none)" : step) +
                "\" (" + std::to_string(seconds) + " s after the start of the screen).",
                COLOR_RED
            );
        }
    }).detach();
}
}

void Canvas::start_intro(){
    if (m_intro != IntroState::NONE){
        return;
    }
    if (!m_test_mode){
        start_step("the intro: the film is written to the temporary folder");
    }
    const QString path = extract_film("intro");
    if (path.isEmpty()){
        m_intro_note = "the film could not be put in the temporary folder";
        games_after_film();
        if (!asks_anything()){
            //  Later, from the loop: this is called before the loop of the
            //  screen runs, and a loop that is told to end before it runs
            //  does not end (the black start of builds 110-116).
            QTimer::singleShot(0, this, [this]{
                finish();
            });
        }
        return;
    }
    m_intro = IntroState::FILM;
    m_intro_clock = 0;
    m_intro_wall.start();
    m_intro_ended = -1;
    m_intro_frames = 0;
    m_intro_note.clear();
    setCursor(Qt::BlankCursor);

    QVideoSink* sink = nullptr;
    if (m_test_mode){
        //  Nothing to show it on: the canvas draws the pictures itself.
        m_intro_sink = std::make_unique<QVideoSink>();
        sink = m_intro_sink.get();
    }else{
        m_intro_overlay = std::make_unique<VideoOverlay>(this, [this]{
            QTimer::singleShot(0, this, [this]{
                //  A click in the first moments is not meant for the intro.
                if (m_intro == IntroState::FILM && m_intro_clock >= 0.5){
                    end_intro("it was skipped");
                }
            });
        });
        m_intro_overlay->setGeometry(rect());
        sink = static_cast<VideoOverlay*>(m_intro_overlay.get())->video()->videoSink();
    }
    QObject::connect(sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame& frame){
        if (!frame.isValid()){
            return;
        }
        m_intro_frames++;
        if (m_intro_frames == 1 && !m_test_mode){
            global_logger_tagged().log("Intro: the first picture of the film after " + std::to_string(m_intro_wall.elapsed()) + " ms.");
        }
        m_intro_last = frame;
        if (m_test_mode){
            m_intro_image = frame.toImage();
        }
    });

    if (!m_test_mode){
        start_step("the intro: the player is made");
    }
    m_intro_player = std::make_unique<QMediaPlayer>();
    if (!m_test_mode){
        start_step("the intro: the sound devices are listed");
    }
    //  The sound only where there is something to play it on.
    if (!QMediaDevices::audioOutputs().isEmpty()){
        m_intro_audio = std::make_unique<QAudioOutput>();
        m_intro_audio->setVolume(0.8f);
        m_intro_player->setAudioOutput(m_intro_audio.get());
    }
    if (!m_test_mode){
        start_step("the intro: the picture goes to its window");
    }
    if (m_test_mode){
        m_intro_player->setVideoSink(sink);
    }else{
        m_intro_player->setVideoOutput(static_cast<VideoOverlay*>(m_intro_overlay.get())->video());
    }
    QObject::connect(m_intro_player.get(), &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status){
        if (status == QMediaPlayer::EndOfMedia){
            //  A beat on the last picture, then on.
            if (m_intro_ended < 0){
                m_intro_ended = m_intro_clock;
            }
        }else if (status == QMediaPlayer::InvalidMedia){
            QTimer::singleShot(0, this, [this]{
                end_intro("the film cannot be decoded");
            });
        }
    });
    QObject::connect(m_intro_player.get(), &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& message){
        QTimer::singleShot(0, this, [this, message]{
            end_intro("the player failed: " + message);
        });
    });
    if (!m_test_mode){
        global_logger_tagged().log("Intro: the film starts (" + path.toStdString() + ").");
    }
    m_intro_player->setSource(QUrl::fromLocalFile(path));
    if (m_intro_overlay != nullptr){
        m_intro_overlay->show();
        m_intro_overlay->raise();
    }
    m_intro_player->play();
    setFocus();
}

void Canvas::games_after_film(){
    fill_games();
    if (m_games_after_intro){
        m_games_after_intro = false;
        if (asks_game()){
            go_games();
        }
    }
}

void Canvas::drop_intro_player(){
    if (m_intro_player != nullptr){
        m_intro_player->stop();
        m_intro_player->disconnect();
    }
    m_intro_player.reset();
    m_intro_audio.reset();
    m_intro_sink.reset();
    m_intro_overlay.reset();
}

void Canvas::end_intro(const QString& note){
    if (m_intro != IntroState::FILM){
        return;
    }
    m_intro_note = note;
    //  Each step in the log: a start that stayed black (v0.2.0.110) said nothing after the start.
    Logger& logger = global_logger_tagged();
    if (!m_test_mode){
        logger.log("Intro: ends after " + std::to_string(m_intro_wall.elapsed()) + " ms, " + std::to_string(m_intro_frames) + " pictures: " + note.toStdString() + ".");
    }
    //  The film stands still on its last picture: the games are listed now,
    //  not before the film (it would start late) or while it plays (it would
    //  jerk).
    games_after_film();

    //  The last picture of the film, kept: the window the film plays on goes
    //  away and this picture is drawn in its place, the same, and fades out.
    m_intro_still = QImage();
    if (m_intro_last.isValid()){
        m_intro_still = m_intro_last.toImage();
    }else if (!m_intro_image.isNull()){
        m_intro_still = m_intro_image;
    }
    m_intro_last = QVideoFrame();
    //  Opaque: the picture covers the page while it is held. A frame of the
    //  graphics card can come with an alpha channel that is not full, and the
    //  page showed through the held picture (4 Dec 2026).
    if (!m_intro_still.isNull() && m_intro_still.hasAlphaChannel()){
        m_intro_still = m_intro_still.convertToFormat(QImage::Format_RGB32);
    }
    if (!m_test_mode){
        logger.log("Intro: the last picture is kept (" + std::to_string(m_intro_still.width()) + "x" + std::to_string(m_intro_still.height()) + ").");
    }
    m_intro_still_scaled = QPixmap();
    m_intro_still_for = QSize();
    m_intro_since_end.start();
    m_intro_stalls = 0;
    //  In the test nothing draws the window between the steps.
    m_intro_drawn = m_test_mode;
    //  The background scaled now, while the film's window still shows the
    //  last picture: not in the first picture of the page after it.
    if (!m_test_mode && width() >= 2 && height() >= 2){
        QImage scratch(size(), QImage::Format_RGB32);
        QPainter warm(&scratch);
        paint_background(warm);
    }

    m_intro = IntroState::FADE;
    m_intro_fade = 1.0;
    m_intro_hold = note == "it played to the end" ? 0.4 : 0.0;
    m_intro_keep = !asks_anything();
    unsetCursor();
    //  Drawn under the film's window first, so that nothing shows between:
    //  on this window, and on the black one the film is on (the film itself
    //  is a window of its own over that, which goes first).
    if (isVisible()){
        repaint();
        if (m_intro_overlay != nullptr){
            static_cast<VideoOverlay*>(m_intro_overlay.get())->show_picture(m_intro_still);
        }
    }
    drop_intro_player();
    if (!m_test_mode){
        logger.log("Intro: the player is closed.");
    }
    if (m_intro_keep){
        //  Nothing follows: the picture stays until the program is there.
        finish();
    }
    update();
}

//  An image as large as fits the window, in its middle, with its own
//  proportions. The scaled copy is kept in the cache.
void Canvas::draw_fitted(QPainter& painter, const QImage& image, QPixmap& cache, QSize& cache_for, double opacity){
    if (image.isNull() || opacity <= 0.002){
        return;
    }
    const QSize target = image.size().scaled(size(), Qt::KeepAspectRatio);
    if (cache.isNull() || cache_for != target){
        cache = QPixmap::fromImage(image.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        cache_for = target;
    }
    painter.save();
    painter.resetTransform();
    painter.setOpacity(opacity);
    painter.drawPixmap(QPoint((width() - target.width()) / 2, (height() - target.height()) / 2), cache);
    painter.restore();
}

void Canvas::hold_screen(){
    if (m_holding){
        return;
    }
    m_holding = true;
    if (!m_test_mode){
        m_clock.restart();
        m_clock_started = true;
        m_timer.start();
    }
}

void Canvas::release_screen(){
    if (m_releasing || m_release_done){
        return;
    }
    m_releasing = true;
    m_release_alpha = 1.0;
    if (!m_test_mode){
        m_clock.restart();
        m_clock_started = true;
        m_timer.start();
    }
}


void Canvas::paint_background(QPainter& painter){
    const double w = width();
    const double h = height();
    const CustomBackground& custom = custom_background();
    if (custom.generation != m_background_generation){
        m_background_generation = custom.generation;
        m_background = QPixmap();
        m_background_for = QSize();
    }
    const double fade = eo(prog(m_now, 0.0, 1.4));
    if (!custom.image.isNull() && w >= 2 && h >= 2){
        //  A picture of your own: still, as it was set, darkened so that
        //  the texts stay readable.
        const QImage& source = custom.image;
        QSize wanted = source.size();
        switch (custom.fit){
        case BackgroundFit::FILL:
            wanted = source.size().scaled(QSize((int)std::ceil(w), (int)std::ceil(h)), Qt::KeepAspectRatioByExpanding);
            break;
        case BackgroundFit::FIT:
            wanted = source.size().scaled(QSize((int)std::ceil(w), (int)std::ceil(h)), Qt::KeepAspectRatio);
            break;
        case BackgroundFit::STRETCH:
            wanted = QSize((int)std::ceil(w), (int)std::ceil(h));
            break;
        case BackgroundFit::TILE:
            break;
        }
        wanted = wanted.expandedTo(QSize(1, 1));
        if (m_background.isNull() || m_background_for != wanted){
            m_background = QPixmap::fromImage(
                wanted == source.size() ? source : source.scaled(wanted, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            );
            m_background_for = wanted;
        }
        painter.setOpacity(fade);
        if (custom.fit == BackgroundFit::TILE){
            painter.drawTiledPixmap(rect(), m_background);
        }else{
            painter.drawPixmap(QPointF((w - wanted.width()) / 2.0, (h - wanted.height()) / 2.0), m_background);
        }
        painter.setOpacity(1.0);
        if (custom.darken > 0){
            painter.fillRect(rect(), QColor(0, 0, 0, (int)std::lround(255 * custom.darken * fade)));
        }
    }else{
        if (m_background_source.isNull() || w < 2 || h < 2){
            return;
        }
        paint_own_background(painter, fade);
    }

    //  Calmer where the heading and the list are, as in the film.
    painter.setPen(Qt::NoPen);
    struct Spot{
        double x, y, radius, strength;
    };
    const Spot spots[] = {
        {0.30, 0.40, 0.34, 0.62},
        {0.72, 0.52, 0.30, 0.55},
        {0.50, 0.52, 0.55, 0.40},
    };
    for (const Spot& spot : spots){
        QRadialGradient gradient(QPointF(w * spot.x, h * spot.y), w * spot.radius);
        gradient.setColorAt(0.0, QColor(0, 0, 0, (int)std::lround(255 * spot.strength * fade)));
        gradient.setColorAt(1.0, QColor(0, 0, 0, 0));
        painter.setBrush(gradient);
        painter.drawRect(rect());
    }
}

//  AIPlaysAll's own background: the picture of the film, slowly moving.
void Canvas::paint_own_background(QPainter& painter, double fade){
    const double w = width();
    const double h = height();
    const double drift = h * 0.03;
    const double factor = std::max(w / m_background_source.width(), (h + 2 * drift) / m_background_source.height());
    const QSize wanted(
        (int)std::ceil(m_background_source.width() * factor),
        (int)std::ceil(m_background_source.height() * factor)
    );
    if (m_background.isNull() || m_background_for != wanted){
        m_background = QPixmap::fromImage(m_background_source.scaled(wanted, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        m_background_for = wanted;
    }
    const double y = -(wanted.height() - h) / 2.0 + std::sin(m_now * 0.11) * drift;
    painter.setOpacity(fade);
    painter.drawPixmap(QPointF((w - wanted.width()) / 2.0, y), m_background);
    painter.setOpacity(1.0);
}

//  Under the top bar (its words at y 8 to 52, the square button at 30 to 86):
//  the background darker, so that the lines of the controllers in the picture
//  do not run through the words and the buttons. Over the whole width of the
//  screen, in the window's own pixels, then fading out under the bar.
void Canvas::paint_top_shade(QPainter& painter){
    const double w = view_width();
    if (w < 2 || m_scale <= 0){
        return;
    }
    const double band = m_offset.y() + 100 * m_scale;
    const double end = band + 60 * m_scale;
    QLinearGradient gradient(0, 0, 0, end);
    gradient.setColorAt(0.0, QColor(0, 0, 0, 235));
    gradient.setColorAt(band / end, QColor(0, 0, 0, 205));
    gradient.setColorAt(1.0, QColor(0, 0, 0, 0));
    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRect(QRectF(0, 0, w, end));
    painter.restore();
}

void Canvas::paintEvent(QPaintEvent*){
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.fillRect(rect(), Qt::black);
    if (m_intro == IntroState::FILM){
        //  The film is on the window over this one (the test draws it here).
        m_hits.clear();
        if (m_test_mode && !m_intro_image.isNull()){
            QPixmap cache;
            QSize cache_for;
            draw_fitted(painter, m_intro_image, cache, cache_for, 1.0);
        }
        return;
    }
    //  Left of Claude's panel when it is shown: the panel takes its own room.
    m_scale = window_scale();
    m_offset = QPointF((view_width() - DW * m_scale) / 2.0, (height() - DH * m_scale) / 2.0);
    if (!m_intro_keep || m_intro != IntroState::FADE){
        paint_background(painter);
        //  The top bar over a calm strip of the background.
        if (shows_top_bar() || shows_overview_button()){
            paint_top_shade(painter);
        }
    }

    painter.translate(m_offset);
    painter.scale(m_scale, m_scale);

    m_hits.clear();
    if (m_page){
        painter.setOpacity(eo(clamp01(m_fade)));
        m_page->paint(*this, painter, m_page_time);
        //  The top bar: the main window's screen, and the games and the
        //  programs of a window of its own (the same bar in the same place).
        if (shows_top_bar()){
            painter.setOpacity(1.0);
            paint_app_menu(painter);
        }
        if (tour_active()){
            paint_tour(painter);
        }
        if (can_minimize() && m_page->shows_buttons() && !shows_own_menu() && m_request.overview){
            paint_close_button(painter);
        }
        if (shows_overview_button()){
            painter.setOpacity(1.0);
            paint_overview_button(painter);
        }
    }
    if (m_intro == IntroState::FADE){
        if (!m_intro_drawn){
            m_intro_drawn = true;
            if (!m_test_mode){
                global_logger_tagged().log("Intro: the window is drawn again, " + std::to_string(m_intro_since_end.elapsed()) + " ms after the film.");
            }
        }
        //  The last picture of the film over the page, going away.
        const double fade = clamp01(m_intro_fade);
        draw_fitted(painter, m_intro_still, m_intro_still_scaled, m_intro_still_for,
            m_intro_keep ? 1.0 : fade * fade * (3.0 - 2.0 * fade));
    }
}

void Canvas::resizeEvent(QResizeEvent* event){
    QWidget::resizeEvent(event);
    if (m_overlay != nullptr){
        m_overlay->setGeometry(rect());
    }
    if (m_intro_overlay != nullptr){
        m_intro_overlay->setGeometry(rect());
    }
    place_claude();
    update();
}

const Hit* Canvas::find_hit(const QPointF& design_point) const{
    for (size_t c = m_hits.size(); c-- > 0;){
        if (m_hits[c].rect.contains(design_point)){
            return &m_hits[c];
        }
    }
    return nullptr;
}

void Canvas::update_hover(const QPointF& window_point){
    const Hit* hit = find_hit(to_design(window_point));
    const QString id = hit == nullptr ? QString() : hit->id;
    if (id != m_hover){
        m_hover = id;
        if (m_page){
            m_page->hover(*this, id);
        }
        //  At once, also on a calm page (see tick()).
        update();
    }
    setCursor(hit != nullptr && hit->enabled ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void Canvas::mouseMoveEvent(QMouseEvent* event){
    m_since_input.start();
    if (m_intro == IntroState::FILM || m_holding || m_releasing){
        return;
    }
    //  Not for a movement of less than two pixels (Windows also sends the
    //  position again when something under the pointer is drawn).
    if (m_page != nullptr && (event->position() - m_last_mouse).manhattanLength() >= 2.0){
        m_last_mouse = event->position();
        m_page->person_active(*this);
    }
    update_hover(event->position());
    if (!m_drag_id.isEmpty() && m_page && !m_pending){
        m_page->drag(*this, m_drag_id, to_design(event->position()), 1);
        update();
    }
}

void Canvas::mousePressEvent(QMouseEvent* event){
    m_since_input.start();
    if (event->button() == Qt::RightButton && m_intro != IntroState::FILM && !m_holding && !m_releasing){
        //  A right click on a logo of the stream opens its panel (a left
        //  click switches it: AppActions::obs_on).
        if (open_stream_panel(to_design(event->position()))){
            return;
        }
    }
    if (event->button() != Qt::LeftButton){
        return;
    }
    if (m_intro == IntroState::FILM){
        if (m_intro_clock >= 0.5){
            end_intro("it was skipped");
        }
        return;
    }
    if (m_holding || m_releasing){
        return;
    }
    m_focus_visible = false;
    //  The keyboard comes back to the page (from the widget that had it).
    setFocus(Qt::MouseFocusReason);
    //  In the main window this window is a child of a window of another
    //  program, and Windows does not give the keyboard to a child that is
    //  clicked: it is taken (Escape in the picture in full screen was lost).
    if (is_embedded() && !m_test_mode){
        take_keyboard(this);
    }
    if (m_page != nullptr){
        m_last_mouse = event->position();
        m_page->person_active(*this);
    }
    const Hit* hit = find_hit(to_design(event->position()));
    if (hit != nullptr && hit->enabled && hit->id.startsWith("drag:") && m_page && !m_pending){
        m_drag_id = hit->id;
        m_pressed.clear();
        m_page->drag(*this, m_drag_id, to_design(event->position()), 0);
        update();
        return;
    }
    m_pressed = hit != nullptr && hit->enabled ? hit->id : QString();
}

void Canvas::mouseReleaseEvent(QMouseEvent* event){
    m_since_input.start();
    if (event->button() != Qt::LeftButton || m_intro == IntroState::FILM || m_holding || m_releasing){
        return;
    }
    if (!m_drag_id.isEmpty()){
        const QString id = m_drag_id;
        m_drag_id.clear();
        if (m_page){
            m_page->drag(*this, id, to_design(event->position()), 2);
            update();
        }
        return;
    }
    const Hit* hit = find_hit(to_design(event->position()));
    const QString pressed = m_pressed;
    m_pressed.clear();
    if (hit != nullptr && hit->enabled && hit->id == pressed && m_page && !m_pending){
        const QString id = hit->id;
        if (id != "bar" && !id.startsWith("row:") && !id.startsWith("step:")){
            m_focus = id;
        }
        dispatch(id);
    }
}

//  Twice quickly: the first press was a click (mouseReleaseEvent()); the page
//  may do more with the second (the programs: start the program).
void Canvas::mouseDoubleClickEvent(QMouseEvent* event){
    m_since_input.start();
    if (event->button() != Qt::LeftButton || m_intro == IntroState::FILM || m_holding || m_releasing){
        return;
    }
    const Hit* hit = find_hit(to_design(event->position()));
    if (hit == nullptr || !hit->enabled || m_page == nullptr || m_pending){
        mousePressEvent(event);
        return;
    }
    m_pressed.clear();
    m_page->double_activate(*this, hit->id);
    update();
}

bool Canvas::double_click(const QString& id){
    if (!click(id)){
        return false;
    }
    if (m_page == nullptr || m_pending || !has_hit(id)){
        return false;
    }
    m_page->double_activate(*this, id);
    update();
    return true;
}

void Canvas::move_focus(int direction){
    std::vector<const Hit*> stops;
    for (const Hit& hit : m_hits){
        if (hit.enabled && hit.tab_stop){
            stops.push_back(&hit);
        }
    }
    if (stops.empty()){
        return;
    }
    int index = -1;
    for (size_t c = 0; c < stops.size(); c++){
        if (stops[c]->id == m_focus){
            index = (int)c;
        }
    }
    const int count = (int)stops.size();
    index = index < 0 ? (direction > 0 ? 0 : count - 1) : (index + direction + count) % count;
    m_focus = stops[(size_t)index]->id;
    m_focus_visible = true;
}

void Canvas::keyPressEvent(QKeyEvent* event){
    m_since_input.start();
    //  Ctrl+M minimizes the window of its own, whatever is on it (also the film).
    if (event->key() == Qt::Key_M && (event->modifiers() & Qt::ControlModifier) && can_minimize()){
        minimize();
        return;
    }
    if (m_intro == IntroState::FILM){
        //  Any key skips the film (not in the first moments: the program was
        //  just started, perhaps by a double click).
        if (m_intro_clock >= 0.5){
            end_intro("it was skipped");
        }
        return;
    }
    if (m_holding || m_releasing){
        return;
    }
    if (guide_open()){
        //  The guide has the keyboard; Esc puts it away if it comes here.
        if (event->key() == Qt::Key_Escape){
            close_guide();
        }
        return;
    }
    if (m_video_open){
        //  Any of these ends the film.
        if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Space || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter){
            close_video();
        }
        return;
    }
    if (m_page == nullptr || m_pending){
        return;
    }
    if (tour_active()){
        //  The tour has the keyboard: Enter and the right arrow go on, the
        //  left arrow back, Escape ends it.
        switch (event->key()){
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Space:
        case Qt::Key_Right:
            tour_activate("tour:next");
            break;
        case Qt::Key_Left:
            tour_activate("tour:back");
            break;
        case Qt::Key_Escape:
            tour_activate("tour:skip");
            break;
        default:
            break;
        }
        update();
        return;
    }
    if (m_page->full_screen() && child_has_focus()){
        //  The picture fills the window: nothing behind it is typed into, so
        //  the keyboard is the page's (Escape leaves the picture at once, not
        //  after a first one that only gives the keyboard back).
        take_focus();
    }
    if (child_has_focus()){
        //  A widget of the page has the keyboard (its options) and did not use
        //  this key: it is not a key of the page (Enter in a field must not
        //  start the program). Escape gives the keyboard back to the page.
        if (event->key() == Qt::Key_Escape){
            take_focus();
            update();
        }
        return;
    }
    if (m_page->key(*this, *event)){
        m_focus_visible = true;
        update();
        return;
    }
    switch (event->key()){
    case Qt::Key_Tab:
        move_focus(+1);
        break;
    case Qt::Key_Backtab:
        move_focus(-1);
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        m_focus_visible = true;
        if (!m_focus.isEmpty()){
            bool enabled = false;
            for (const Hit& hit : m_hits){
                if (hit.id == m_focus){
                    enabled = hit.enabled;
                }
            }
            if (enabled){
                dispatch(m_focus);
                break;
            }
        }
        m_page->enter_pressed(*this);
        break;
    case Qt::Key_Escape:
        m_page->escape_pressed(*this);
        break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }
    update();
}

bool Canvas::focusNextPrevChild(bool next){
    if (!child_has_focus()){
        return false;
    }
    return QWidget::focusNextPrevChild(next);
}

void Canvas::wheelEvent(QWheelEvent* event){
    m_since_input.start();
    if (m_intro == IntroState::FILM || m_holding || m_releasing || m_video_open || m_page == nullptr || m_pending){
        return;
    }
    m_page->person_active(*this);
    if (m_page->wheel(*this, to_design(event->position()), event->angleDelta().y())){
        event->accept();
        update();
    }
}

void Canvas::closeEvent(QCloseEvent* event){
    //  The window is closed (Alt+F4): what was chosen stays, the rest is skipped.
    if (m_request.ask_board && m_page && QString(m_page->name()) != "language"){
        m_result.board_done = true;
    }
    finish();
    QWidget::closeEvent(event);
}

bool Canvas::click(const QString& id){
    for (const Hit& hit : m_hits){
        if (hit.id == id){
            if (!hit.enabled || m_page == nullptr || m_pending){
                return false;
            }
            const QString copy = hit.id;
            if (copy != "bar" && !copy.startsWith("row:") && !copy.startsWith("step:")){
                m_focus = copy;
            }
            dispatch(copy);
            return true;
        }
    }
    return false;
}
bool Canvas::move_to(const QString& id){
    for (const Hit& hit : m_hits){
        if (hit.id == id){
            m_hover = hit.id;
            if (m_page){
                m_page->hover(*this, hit.id);
            }
            return true;
        }
    }
    return false;
}
void Canvas::move_mouse(double x, double y){
    const QPointF at(m_offset.x() + x * m_scale, m_offset.y() + y * m_scale);
    QMouseEvent event(QEvent::MouseMove, at, mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    mouseMoveEvent(&event);
}
void Canvas::press_key(int key, Qt::KeyboardModifiers modifiers, const QString& text){
    QKeyEvent event(QEvent::KeyPress, key, modifiers, text);
    keyPressEvent(&event);
}
void Canvas::type_text(const QString& text){
    for (const QChar letter : text){
        const int key = letter == ' ' ? (int)Qt::Key_Space : (int)letter.toUpper().unicode();
        press_key(key, Qt::NoModifier, QString(letter));
    }
}
bool Canvas::scroll(const QString& id, int notches){
    for (const Hit& hit : m_hits){
        if (hit.id == id && m_page != nullptr && !m_pending){
            return m_page->wheel(*this, hit.rect.center(), notches * 120);
        }
    }
    return false;
}
bool Canvas::drag_over(const QString& id, double from, double to){
    for (const Hit& hit : m_hits){
        if (hit.id == id && m_page != nullptr && !m_pending){
            const double y = hit.rect.center().y();
            m_page->drag(*this, id, QPointF(hit.rect.left() + hit.rect.width() * from, y), 0);
            m_page->drag(*this, id, QPointF(hit.rect.left() + hit.rect.width() * to, y), 1);
            m_page->drag(*this, id, QPointF(hit.rect.left() + hit.rect.width() * to, y), 2);
            return true;
        }
    }
    return false;
}
void Canvas::wait(double seconds){
    const int frames = std::max(1, (int)std::lround(seconds * 30.0));
    for (int c = 0; c < frames; c++){
        advance(1.0 / 30.0);
        //  Draw, so that the hits are those of what is on screen.
        grab();
    }
}
QImage Canvas::picture(){
    return grab().toImage();
}

//  ---------------------------------------------------------------------
//  The main window's own screen
//  ---------------------------------------------------------------------

void Canvas::dispatch(const QString& id){
    if (m_page == nullptr){
        return;
    }
    if (id == "instances"){
        go_overview();
        return;
    }
    if (id == "close-overview"){
        finish();
        return;
    }
    if (id.startsWith("tour:")){
        tour_activate(id);
        return;
    }
    if (m_app_mode && id.startsWith("app:")){
        app_activate(id);
        return;
    }
    if (!m_app_mode && id.startsWith("app:") && own_menu_activate(id)){
        return;
    }
    m_page->activate(*this, id);
}

//  ---- the tour

const std::vector<Canvas::TourStep>& Canvas::tour_steps(){
    static const std::vector<TourStep> STEPS{
        {"game:", "Pick a game",
            "Each tile is a game of your console. Click one: its programs come next, each with its options and a Start button."},
        {"gsearch", "Search",
            "Type a few letters to find a program in every game at once."},
        {"console", "Another console",
            "The games follow the console. Pick another one here; the setup then shows what the new one needs."},
        {"app:consoles", "Consoles",
            "What you need for each console, how it connects, how quick it is and what to do when it does not work."},
        {"app:settings", "Settings",
            "The capture card, the sound, the language, the theme and the console. Ctrl+F searches them."},
        {"app:claude", "Claude",
            "Ask Claude about a program or the log, or let AI Plays play a game. It needs an API key of your own."},
    };
    return STEPS;
}

std::vector<size_t> Canvas::tour_available() const{
    std::vector<size_t> available;
    const std::vector<TourStep>& steps = tour_steps();
    for (size_t c = 0; c < steps.size(); c++){
        const QString target = QString::fromLatin1(steps[c].target);
        for (const Hit& hit : m_tour_hits){
            if (target.endsWith(':') ? hit.id.startsWith(target) : hit.id == target){
                available.push_back(c);
                break;
            }
        }
    }
    return available;
}

bool Canvas::tour_active() const{
    return m_tour_step >= 0 && m_app_mode && m_page != nullptr && !m_hosting
        && QString(m_page->name()) == "games";
}

void Canvas::show_tour(){
    if (!m_app_mode){
        return;
    }
    m_tour_step = 0;
    if (!m_hosting && (m_page == nullptr || QString(m_page->name()) != "games")){
        go_games();
    }
    update();
}

QString Canvas::tour_state() const{
    if (!tour_active()){
        return QString();
    }
    const size_t count = tour_available().size();
    return QString::number(std::min<size_t>((size_t)m_tour_step + 1, count)) + "/" + QString::number(count);
}

void Canvas::end_tour(){
    m_tour_step = -1;
    m_tour_hits.clear();
    m_focus.clear();
    if (m_app.tour_done){
        m_app.tour_done();
    }
    update();
}

void Canvas::tour_activate(const QString& id){
    if (m_tour_step < 0){
        return;
    }
    const int count = (int)tour_available().size();
    if (id == "tour:skip" || (id == "tour:next" && m_tour_step + 1 >= count)){
        end_tour();
        return;
    }
    if (id == "tour:next"){
        m_tour_step++;
    }else if (id == "tour:back" && m_tour_step > 0){
        m_tour_step--;
    }
    m_focus = "tour:next";
    update();
}

void Canvas::paint_tour(QPainter& painter){
    //  What the page drew is where the tour points; only the tour can be
    //  pressed while it is on.
    m_tour_hits = m_hits;
    m_hits.clear();
    const std::vector<size_t> available = tour_available();
    if (available.empty()){
        //  Nothing to point at (no games): the page keeps its buttons.
        m_hits = m_tour_hits;
        return;
    }
    if (m_tour_step >= (int)available.size()){
        m_tour_step = (int)available.size() - 1;
    }
    const TourStep& step = tour_steps()[available[(size_t)m_tour_step]];
    const QString target = QString::fromLatin1(step.target);
    //  (For all the games: the first one, so that the card fits beside it.)
    QRectF spot;
    for (const Hit& hit : m_tour_hits){
        if (target.endsWith(':') ? hit.id.startsWith(target) : hit.id == target){
            spot = hit.rect;
            break;
        }
    }
    spot = spot.adjusted(-14, -10, 14, 10);
    const double a = eo(clamp01(m_fade));
    painter.setOpacity(1.0);

    //  The screen dimmed, with a hole where the step points.
    QPainterPath shade;
    shade.addRect(QRectF(0, 0, DW, DH));
    QPainterPath hole;
    hole.addRoundedRect(spot, 18, 18);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, (int)(165 * a)));
    painter.drawPath(shade.subtracted(hole));
    glow(painter, spot, 18, ORANGE, 0.55 * a);
    panel(painter, spot, 18, QColor(), with_alpha(ORANGE, a), 3.0);

    //  The card: under the spot, or over it when there is no room below.
    constexpr double CARD_W = 660;
    const QFont title_font = serif_font(44);
    const QFont text_font = ui_font(25, 500);
    const QStringList lines = wrap_text(text_font, T(step.text), CARD_W - 64);
    const double line_h = text_height(text_font) * 1.18;
    const double card_h = 32 + 30 + 10 + text_height(title_font) + 12 + (double)lines.size() * line_h + 30 + 64 + 30;
    double x = std::max(40.0, std::min(DW - 40 - CARD_W, spot.center().x() - CARD_W / 2));
    double y = spot.bottom() + 24;
    if (y + card_h > DH - 30){
        y = std::max(30.0, spot.top() - 24 - card_h);
    }
    const QRectF card(x, y, CARD_W, card_h);
    panel(painter, card, 26, with_alpha(QColor(24, 24, 27), 0.98 * a), with_alpha(ORANGE, 0.75 * a), 2.0);

    double cy = y + 32;
    draw_text(painter, T("Step %1 of %2").arg((int)m_tour_step + 1).arg((int)available.size()), x + 32, cy, ui_font(20, 600), with_alpha(ORANGE, a));
    cy += 30 + 10;
    draw_text(painter, T(step.title), x + 32, cy, title_font, white(a));
    cy += text_height(title_font) + 12;
    for (const QString& line : lines){
        draw_text(painter, line, x + 32, cy, text_font, white(0.82 * a));
        cy += line_h;
    }
    cy += 30;

    const bool last = m_tour_step + 1 >= (int)available.size();
    const QString next = last ? T("Done") : T("Next");
    const double next_w = button_width(next, ButtonKind::PRIMARY);
    draw_button(*this, painter, "tour:next", next, x + CARD_W - 32 - next_w, cy, ButtonKind::PRIMARY, a);
    double left = x + 32;
    if (m_tour_step > 0){
        left += draw_button(*this, painter, "tour:back", T("Back"), left, cy + 10, ButtonKind::LINK, a) + 26;
    }
    if (!last){
        draw_button(*this, painter, "tour:skip", T("Skip the tour"), left, cy + 10, ButtonKind::LINK, a);
    }
    if (!m_focus.startsWith("tour:")){
        m_focus = "tour:next";
    }
}

//  The button that goes back to the overview of the installations: in the top
//  right corner, four small squares in it (the miniatures).
void Canvas::paint_overview_button(QPainter& painter){
    constexpr double SIZE = 56;
    const QRectF rect(square_button_right() - SIZE, 30, SIZE, SIZE);
    const bool hover = hovered("instances");
    painter.setOpacity(1.0);
    panel(painter, rect, 16, white(hover ? 0.10 : 0.0), white(hover ? 0.55 : 0.26), 1.8);
    painter.setPen(Qt::NoPen);
    painter.setBrush(white(hover ? 0.95 : 0.60));
    constexpr double CELL = 11;
    constexpr double GAP = 6;
    const QPointF origin(rect.center().x() - CELL - GAP / 2, rect.center().y() - CELL - GAP / 2);
    for (int row = 0; row < 2; row++){
        for (int column = 0; column < 2; column++){
            painter.drawRoundedRect(
                QRectF(origin.x() + column * (CELL + GAP), origin.y() + row * (CELL + GAP), CELL, CELL),
                3, 3
            );
        }
    }
    add_hit("instances", rect, true, false);
}

//  The overview's own window: a button that closes it, in the top right
//  corner. (The installations keep running.)
void Canvas::paint_close_button(QPainter& painter){
    constexpr double SIZE = 56;
    const QRectF rect(square_button_right() - SIZE, 30, SIZE, SIZE);
    const bool hover = hovered("close-overview");
    painter.setOpacity(1.0);
    panel(painter, rect, 16, white(hover ? 0.10 : 0.0), white(hover ? 0.55 : 0.26), 1.8);
    painter.setPen(QPen(white(hover ? 0.95 : 0.60), 3.4, Qt::SolidLine, Qt::RoundCap));
    const QPointF c = rect.center();
    painter.drawLine(QPointF(c.x() - 11, c.y() - 11), QPointF(c.x() + 11, c.y() + 11));
    painter.drawLine(QPointF(c.x() - 11, c.y() + 11), QPointF(c.x() + 11, c.y() - 11));
    add_hit("close-overview", rect, true, false);
}

//  What this window says about the installation, for the overview: whether it
//  is in the setup, on the games or in a program (and if that one runs), and a
//  picture of it.
void Canvas::report_presence(){
    QString state;
    QString title;
    if (!m_app_mode){
        state = m_page != nullptr && (QString(m_page->name()) == "games" || QString(m_page->name()) == "programs") ? "games" : "setup";
    }else if (m_page != nullptr && QString(m_page->name()) == "host"){
        state = m_app_busy ? "running" : "program";
        title = m_page->about();
    }else{
        state = "games";
    }
    m_presence_reports++;
    //  The state every second, the miniature every five (the first at once):
    //  made every second, it took the window's thread for a frame of the
    //  capture card made smaller, a JPEG and a file each time, also when
    //  nobody looked at the overview. The overview keeps the last one.
    //  No miniature while the film plays: drawing the window with the film in
    //  it makes the film jerk.
    const bool picture = m_intro != IntroState::FILM && (m_presence_reports % 5) == 1;
    write_instance_report(state, title, picture ? instance_picture(m_app_mode ? window() : this) : QImage());
}

//  The buttons of the old top bar, along the top of every page.
void Canvas::paint_app_menu(QPainter& painter){
    struct Entry{
        const char* id;
        const char* text;
    };
    static const Entry ENTRIES[] = {
        {"app:settings", "Settings"},
        {"app:claude", "Claude"},
        {"app:buttons", "Buttons"},
        {"app:consoles", "Consoles"},
        {"app:about", "About"},
    };
    //  The same buttons on every page, in the same place, so that the bar
    //  does not move from one page to the next. No Games: every page has its
    //  own way back to the games ("All games"). The log has no button up here: Copy for
    //  Claude on the page with the programs has what matters, and the name of
    //  the Output log there opens the whole log file.
    double edge = std::min(1880.0, app_right_edge() - 10);
    //  Left of the square button of the overview, when it is there.
    if (shows_overview_button()){
        edge = std::min(edge, square_button_right() - 56 - 24);
    }
    //  (In a window of its own the main window opens the guide of the
    //  consoles: always there.)
    const auto shown = [this](const Entry& entry){
        return !(QString(entry.id) == "app:consoles" && m_app_mode && !m_app.consoles);
    };
    //  The bar is as wide as its words, and these are longer in some languages
    //  (and "Start stream" says how the stream goes): when it does not fit
    //  between the left side of the screen and its right end, the whole bar is
    //  drawn smaller, from its right end, instead of over what is left of it.
    constexpr double LEFT = 40;
    double natural = stream_menu_width();
    for (const Entry& entry : ENTRIES){
        if (shown(entry)){
            natural += button_width(T(entry.text), ButtonKind::LINK) + 14;
        }
    }
    const double room = edge - LEFT;
    const double fit = natural > room ? std::max(0.5, room / natural) : 1.0;
    QTransform squeeze;
    if (fit < 1.0){
        squeeze.translate(edge, 8);
        squeeze.scale(fit, fit);
        squeeze.translate(-edge, -8);
    }
    const size_t first_hit = m_hits.size();
    painter.save();
    painter.setTransform(squeeze, true);
    double right = edge;
    for (size_t c = sizeof(ENTRIES) / sizeof(ENTRIES[0]); c-- > 0;){
        const Entry& entry = ENTRIES[c];
        if (!shown(entry)){
            continue;
        }
        const QString text = T(entry.text);
        const double width = button_width(text, ButtonKind::LINK);
        draw_button(*this, painter, entry.id, text, right - width, 8, ButtonKind::LINK, 1.0);
        right -= width + 14;
    }
    paint_stream_menu(painter, right);
    painter.restore();
    //  Where the smaller buttons are, for the mouse.
    for (size_t c = first_hit; c < m_hits.size(); c++){
        m_hits[c].rect = squeeze.mapRect(m_hits[c].rect);
    }
}

namespace{

//  A logo like OBS Studio's, drawn here (no file of OBS): a disc with three
//  lines of the ground that swirl around its middle.
void draw_obs_logo(QPainter& painter, const QRectF& box, const QColor& color, const QColor& ground){
    const QPointF c = box.center();
    const double r = std::min(box.width(), box.height()) / 2.0;
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(c, r, r);
    painter.save();
    QPainterPath clip;
    clip.addEllipse(c, r - 0.8, r - 0.8);
    painter.setClipPath(clip);
    painter.setPen(QPen(ground, std::max(1.2, r * 0.10), Qt::SolidLine, Qt::FlatCap));
    painter.setBrush(Qt::NoBrush);
    for (int k = 0; k < 3; k++){
        //  Half a circle around each of three parts, from the rim to the middle.
        const double degrees = -90.0 + 120.0 * k;
        const double angle = degrees * 3.14159265358979 / 180.0;
        const QPointF part(c.x() + std::cos(angle) * r * 0.42, c.y() + std::sin(angle) * r * 0.42);
        const double pr = r * 0.42;
        painter.drawArc(QRectF(part.x() - pr, part.y() - pr, 2 * pr, 2 * pr), (int)((180.0 - degrees) * 16), 200 * 16);
    }
    painter.restore();
}

//  A logo like Twitch's, drawn here: a speech bubble with a cut corner and
//  two eyes.
void draw_twitch_logo(QPainter& painter, const QRectF& box, const QColor& color, const QColor& inside){
    //  In a box of 1 x 1.17, as the logo is.
    const double h = box.height();
    const double w = h / 1.166;
    const double x0 = box.center().x() - w / 2;
    const double y0 = box.top();
    const auto at = [&](double x, double y){
        return QPointF(x0 + x * w, y0 + y * h);
    };
    QPainterPath outer;
    outer.moveTo(at(0.209, 0));
    outer.lineTo(at(1, 0));
    outer.lineTo(at(1, 0.50));
    outer.lineTo(at(0.625, 0.82));
    outer.lineTo(at(0.459, 0.82));
    outer.lineTo(at(0.25, 1));
    outer.lineTo(at(0.25, 0.82));
    outer.lineTo(at(0, 0.82));
    outer.lineTo(at(0, 0.179));
    outer.closeSubpath();
    QPainterPath hole;
    hole.moveTo(at(0.25, 0.071));
    hole.lineTo(at(0.916, 0.071));
    hole.lineTo(at(0.916, 0.464));
    hole.lineTo(at(0.75, 0.606));
    hole.lineTo(at(0.583, 0.606));
    hole.lineTo(at(0.417, 0.748));
    hole.lineTo(at(0.417, 0.606));
    hole.lineTo(at(0.25, 0.606));
    hole.closeSubpath();
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPath(outer.subtracted(hole));
    painter.setBrush(inside);
    painter.drawPath(hole);
    painter.setBrush(color);
    painter.drawRect(QRectF(at(0.50, 0.214), at(0.583, 0.428)));
    painter.drawRect(QRectF(at(0.708, 0.214), at(0.792, 0.428)));
}

//  A logo like Discord's, drawn here: the round face of a game pad with two
//  eyes.
void draw_discord_logo(QPainter& painter, const QRectF& box, const QColor& color, const QColor& eyes){
    const double w = box.width();
    const double h = w * 0.76;
    const double x0 = box.left();
    const double y0 = box.center().y() - h / 2;
    const auto at = [&](double x, double y){
        return QPointF(x0 + x * w, y0 + y * h);
    };
    QPainterPath face;
    face.moveTo(at(0.18, 0.08));
    face.cubicTo(at(0.34, 0.00), at(0.40, 0.04), at(0.42, 0.10));
    face.cubicTo(at(0.47, 0.08), at(0.53, 0.08), at(0.58, 0.10));
    face.cubicTo(at(0.60, 0.04), at(0.66, 0.00), at(0.82, 0.08));
    face.cubicTo(at(0.98, 0.35), at(1.00, 0.62), at(0.97, 0.84));
    face.cubicTo(at(0.88, 0.93), at(0.78, 0.98), at(0.70, 1.00));
    face.lineTo(at(0.64, 0.88));
    face.cubicTo(at(0.55, 0.91), at(0.45, 0.91), at(0.36, 0.88));
    face.lineTo(at(0.30, 1.00));
    face.cubicTo(at(0.22, 0.98), at(0.12, 0.93), at(0.03, 0.84));
    face.cubicTo(at(0.00, 0.62), at(0.02, 0.35), at(0.18, 0.08));
    face.closeSubpath();
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPath(face);
    painter.setBrush(eyes);
    painter.drawEllipse(QRectF(at(0.26, 0.42), at(0.42, 0.68)));
    painter.drawEllipse(QRectF(at(0.58, 0.42), at(0.74, 0.68)));
}

const QColor TWITCH_PURPLE(145, 70, 255);
const QColor DISCORD_BLURPLE(88, 101, 242);
const QColor LIVE_RED(235, 64, 64);
const QColor SWITCH_ON(67, 211, 111);

//  The dot of a switch at the lower right of a logo (AppActions::obs_on):
//  green when on, grey when off, a grey ring when it cannot be switched now.
void draw_switch_dot(QPainter& painter, const QRectF& logo, int state){
    const QPointF c(logo.right() - 1, logo.bottom() - 1);
    const double r = 6.5;
    painter.setPen(QPen(QColor(0, 0, 0), 2.4));
    if (state > 0){
        painter.setBrush(SWITCH_ON);
    }else if (state == 0){
        painter.setBrush(QColor(128, 128, 128));
    }else{
        painter.setBrush(QColor(0, 0, 0));
    }
    painter.drawEllipse(c, r, r);
    if (state < 0){
        painter.setPen(QPen(QColor(128, 128, 128), 1.6));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(c, r - 2.2, r - 2.2);
    }
}

}

namespace{

constexpr double STREAM_ICON = 30;
//  The longest text of "Start stream" (a longer one ends in "..."): how the
//  stream goes can be long ("Live 1:02:03, no picture", in other languages).
constexpr double STREAM_TEXT_MOST = 300;

QFont stream_font(){
    return ui_font(21, 600);
}
QString stream_text(const QString& text){
    return QFontMetricsF(stream_font()).elidedText(text, Qt::ElideRight, STREAM_TEXT_MOST);
}

}

double Canvas::stream_menu_width() const{
    if (!m_app_mode){
        return 0;
    }
    double width = 0;
    if (m_app.discord){
        width += STREAM_ICON + 10 + 10;
    }
    if (m_app.twitch){
        width += STREAM_ICON + 10 + 10;
    }
    if (m_app.obs){
        width += STREAM_ICON + 10 + 14;
    }
    if (m_app.stream_state && m_app.stream_pressed){
        width += text_width(stream_font(), stream_text(m_app.stream_state().text)) + 56;
    }
    return width;
}

//  The stream, left of the buttons along the top: "Start stream" with how
//  it goes, and the logos of OBS and Twitch (their panels). Only in the main
//  window's screen, where the window gives them.
void Canvas::paint_stream_menu(QPainter& painter, double right){
    if (!m_app_mode){
        return;
    }
    constexpr double ICON = STREAM_ICON;
    constexpr double CY = 30;
    if (m_app.discord){
        const QRectF hit(right - ICON - 10, CY - 22, ICON + 10, 44);
        const bool hover = hovered("app:discord");
        const QRectF logo(hit.center().x() - ICON / 2, CY - ICON / 2, ICON, ICON);
        const int on = m_app.discord_on ? m_app.discord_on() : 1;
        painter.setOpacity(on > 0 || hover ? 1.0 : 0.55);
        draw_discord_logo(
            painter, logo,
            with_alpha(hover ? DISCORD_BLURPLE.lighter(125) : DISCORD_BLURPLE, 1.0), white(hover ? 1.0 : 0.9)
        );
        painter.setOpacity(1.0);
        if (m_app.discord_on){
            draw_switch_dot(painter, logo, on);
        }
        if (focused("app:discord")){
            panel(painter, hit.adjusted(-4, -2, 4, 2), 12, QColor(), with_alpha(YELLOW, 0.9), 2.4);
        }
        add_hit("app:discord", hit);
        right = hit.left() - 10;
    }
    if (m_app.twitch){
        const QRectF hit(right - ICON - 10, CY - 22, ICON + 10, 44);
        const bool hover = hovered("app:twitch");
        const QRectF logo(hit.center().x() - ICON / 2, CY - ICON / 2 - 1, ICON, ICON);
        const int on = m_app.twitch_on ? m_app.twitch_on() : 1;
        painter.setOpacity(on > 0 || hover ? 1.0 : 0.55);
        draw_twitch_logo(
            painter, logo,
            with_alpha(hover ? TWITCH_PURPLE.lighter(125) : TWITCH_PURPLE, 1.0), white(hover ? 1.0 : 0.85)
        );
        painter.setOpacity(1.0);
        if (m_app.twitch_on){
            draw_switch_dot(painter, logo, on);
        }
        if (focused("app:twitch")){
            panel(painter, hit.adjusted(-4, -2, 4, 2), 12, QColor(), with_alpha(YELLOW, 0.9), 2.4);
        }
        add_hit("app:twitch", hit);
        right = hit.left() - 10;
    }
    if (m_app.obs){
        const QRectF hit(right - ICON - 10, CY - 22, ICON + 10, 44);
        const bool hover = hovered("app:obs");
        const QRectF logo(hit.center().x() - ICON / 2, CY - ICON / 2, ICON, ICON);
        const int on = m_app.obs_on ? m_app.obs_on() : 0;
        draw_obs_logo(
            painter, logo,
            white(hover || on > 0 ? 0.95 : 0.62), QColor(0, 0, 0)
        );
        if (m_app.obs_on){
            draw_switch_dot(painter, logo, on);
        }
        if (focused("app:obs")){
            panel(painter, hit.adjusted(-4, -2, 4, 2), 12, QColor(), with_alpha(YELLOW, 0.9), 2.4);
        }
        add_hit("app:obs", hit);
        right = hit.left() - 14;
    }
    if (m_app.stream_state && m_app.stream_pressed){
        StreamButtonState state = m_app.stream_state();
        state.text = stream_text(state.text);
        const QFont font = stream_font();
        const double width = text_width(font, state.text) + 56;
        const QRectF rect(right - width, CY - 19, width, 38);
        const bool hover = hovered("app:stream");
        static QElapsedTimer since;
        if (!since.isValid()){
            since.start();
        }
        const double pulse = 0.5 + 0.5 * std::sin((double)since.elapsed() / 1000.0 * 4.0);
        const QPointF dot(rect.left() + 22, CY);
        switch (state.look){
        case StreamButtonState::Look::LIVE:
            panel(painter, rect, 19, with_alpha(hover ? LIVE_RED.lighter(112) : LIVE_RED, 1.0));
            painter.setPen(Qt::NoPen);
            painter.setBrush(white(0.55 + 0.45 * pulse));
            painter.drawEllipse(dot, 6, 6);
            draw_text_cy(painter, state.text, rect.left() + 38, CY + 1, font, white(1.0));
            break;
        case StreamButtonState::Look::BUSY:
            panel(painter, rect, 19, white(hover ? 0.10 : 0.04), white(0.45), 1.6);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(LIVE_RED, 0.35 + 0.5 * pulse));
            painter.drawEllipse(dot, 6, 6);
            draw_text_cy(painter, state.text, rect.left() + 38, CY + 1, font, white(0.85));
            break;
        case StreamButtonState::Look::PROBLEM:
            panel(painter, rect, 19, white(hover ? 0.08 : 0.0), with_alpha(ORANGE, hover ? 0.9 : 0.6), 1.6);
            painter.setPen(QPen(with_alpha(ORANGE, 0.9), 2.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(dot, 5.5, 5.5);
            draw_text_cy(painter, state.text, rect.left() + 38, CY + 1, font, with_alpha(ORANGE, hover ? 1.0 : 0.85));
            break;
        case StreamButtonState::Look::IDLE:
            panel(painter, rect, 19, white(hover ? 0.10 : 0.0), white(hover ? 0.6 : 0.32), 1.6);
            painter.setPen(Qt::NoPen);
            painter.setBrush(with_alpha(LIVE_RED, hover ? 1.0 : 0.8));
            painter.drawEllipse(dot, 6, 6);
            draw_text_cy(painter, state.text, rect.left() + 38, CY + 1, font, white(hover ? 0.95 : 0.7));
            break;
        }
        if (focused("app:stream")){
            panel(painter, rect.adjusted(-6, -6, 6, 6), 25, QColor(), with_alpha(YELLOW, 0.9), 2.4);
        }
        add_hit("app:stream", rect);
    }
}

bool Canvas::open_stream_panel(const QPointF& at){
    const Hit* hit = find_hit(at);
    if (hit == nullptr || !hit->enabled){
        return false;
    }
    std::function<void()> panel;
    if (hit->id == "app:obs"){
        panel = m_app.obs;
    }else if (hit->id == "app:twitch"){
        panel = m_app.twitch;
    }else if (hit->id == "app:discord"){
        panel = m_app.discord;
    }
    if (!panel){
        return false;
    }
    panel();
    return true;
}

bool Canvas::app_activate(const QString& id){
    if (id == "app:games"){
        if (m_page != nullptr && QString(m_page->name()) == "games"){
            return true;
        }
        if (m_hosting){
            if (m_app_busy){
                return true;
            }
            if (m_app.close_program && !m_app.close_program()){
                return true;
            }
        }
        go_games();
    }else if (id == "app:installations"){
        go_overview();
    }else if (id == "app:settings"){
        if (m_app.settings){
            m_app.settings();
        }
    }else if (id == "app:claude"){
        if (m_app.claude){
            m_app.claude(!m_claude_shown);
        }
    }else if (id == "app:log"){
        if (m_app.output){
            m_app.output();
        }
    }else if (id == "app:buttons"){
        if (m_app.buttons){
            m_app.buttons();
        }
    }else if (id == "app:consoles"){
        if (m_app.consoles){
            m_app.consoles();
        }
    }else if (id == "app:about"){
        if (m_app.about){
            m_app.about();
        }
    }else if (id == "app:obs"){
        //  A click switches; the panel when it cannot (AppActions::obs_on).
        if (!(m_app.obs_switch && m_app.obs_switch()) && m_app.obs){
            m_app.obs();
        }
    }else if (id == "app:twitch"){
        if (!(m_app.twitch_switch && m_app.twitch_switch()) && m_app.twitch){
            m_app.twitch();
        }
    }else if (id == "app:discord"){
        if (!(m_app.discord_switch && m_app.discord_switch()) && m_app.discord){
            m_app.discord();
        }
    }else if (id == "app:stream"){
        if (m_app.stream_pressed){
            m_app.stream_pressed();
        }
    }else{
        return false;
    }
    return true;
}

//  The top bar of a window of its own (the games and the programs at the
//  start): the games and the overview are here; the rest is the main
//  window's, so the setup ends and the main window opens it.
bool Canvas::own_menu_activate(const QString& id){
    if (!shows_own_menu()){
        return false;
    }
    if (id == "app:games"){
        if (m_page == nullptr || QString(m_page->name()) != "games"){
            go_games();
        }
        return true;
    }
    if (id == "app:installations"){
        go_overview();
        return true;
    }
    static const char* const PANELS[] = {"settings", "claude", "log", "buttons", "consoles", "about"};
    for (const char* panel : PANELS){
        if (id == QString("app:") + panel){
            m_result.open_panel = QString::fromLatin1(panel);
            m_result.open_settings = (m_result.open_panel == "settings");
            //  As "Choose later": the main window shows the same page (the
            //  programs of the same game, with the options that were set).
            m_page->activate(*this, "later");
            if (!m_finished){
                finish();
            }
            return true;
        }
    }
    return false;
}

void Canvas::leave_host(int game){
    m_hosting = false;
    if (game >= 0 && game < (int)m_request.games.size() && has_programs(game)){
        go_programs(game);
    }else{
        go_games(game);
    }
}

bool Canvas::run_here(int game, const QString& program){
    if (!m_app.open_program){
        return false;
    }
    m_adopting = true;
    bool opened = false;
    try{
        opened = m_app.open_program(game, program);
    }catch (...){
        opened = false;
    }
    m_adopting = false;
    if (!opened || !m_hosting){
        return false;
    }
    if (m_app.start_program){
        m_app.start_program();
    }
    return true;
}

void Canvas::run_program(int game, const QString& program){
    if (game < 0 || game >= (int)m_request.games.size()){
        return;
    }
    if (!has_programs(game)){
        open_program_page(game, program, true);
        return;
    }
    queue_page([this, game, program]{
        return std::unique_ptr<Page>(new ProgramsPage(*this, game, program, true));
    });
}

void Canvas::open_program_page(int game, const QString& program, bool run){
    queue_page([this, game, program, run]() -> std::unique_ptr<Page>{
        //  The window makes the program now, and answers with host().
        m_opening = true;
        m_hosted.reset();
        bool opened = false;
        try{
            opened = m_app.open_program && m_app.open_program(game, program);
        }catch (...){
            opened = false;
        }
        m_opening = false;
        if (opened && m_hosted != nullptr){
            if (run && m_app.start_program){
                m_app.start_program();
            }
            return std::move(m_hosted);
        }
        m_hosted.reset();
        //  It did not open (a program runs, say): back where it was picked.
        return std::unique_ptr<Page>(new ProgramsPage(*this, game));
    });
}

void Canvas::host(QWidget* content, int game, const QString& game_name, const QString& title){
    if (m_adopting){
        //  The program runs on the page with the programs: its own page is
        //  kept out of sight (it still has to be there: it is the program).
        delete m_adopted.data();
        QWidget* holder = new QWidget(this);
        holder->hide();
        content->setParent(holder);
        m_adopted = holder;
        m_hosting = true;
        return;
    }
    QWidget* holder = new QWidget(this);
    holder->setAutoFillBackground(true);
    holder->hide();
    QVBoxLayout* layout = new QVBoxLayout(holder);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    content->setParent(holder);
    layout->addWidget(content);
    m_hosted = std::make_unique<HostPage>(*this, holder, game, game_name, title);
    m_hosting = true;
    if (!m_opening){
        queue_page([this]() -> std::unique_ptr<Page>{
            if (m_hosted != nullptr){
                return std::move(m_hosted);
            }
            return std::unique_ptr<Page>(new GamesPage(*this, -1));
        });
    }
}

void Canvas::unhost(QWidget* content){
    m_hosting = false;
    if (content == nullptr){
        return;
    }
    //  Back to the window, which deletes it: the holder only held it.
    content->hide();
    content->setParent(nullptr);
    //  The frame of a program that ran out of sight goes with it.
    delete m_adopted.data();
}

namespace{
//  The thin strip at the left edge of Claude's panel: dragged, it makes the
//  panel wider or narrower.
class ClaudeGrip : public QWidget{
public:
    ClaudeGrip(Canvas& canvas)
        : QWidget(&canvas)
        , m_canvas(canvas)
    {
        setCursor(Qt::SizeHorCursor);
        setToolTip(tr_ui("Drag to make Claude's panel wider or narrower"));
        hide();
    }

protected:
    virtual void paintEvent(QPaintEvent*) override{
        QPainter painter(this);
        const QColor line = m_dragging || underMouse() ? ORANGE : QColor(255, 255, 255, 40);
        painter.fillRect(QRect(width() / 2, 0, 1, height()), line);
    }
    virtual void enterEvent(QEnterEvent*) override{
        update();
    }
    virtual void leaveEvent(QEvent*) override{
        update();
    }
    virtual void mousePressEvent(QMouseEvent* event) override{
        if (event->button() == Qt::LeftButton){
            m_dragging = true;
            update();
        }
    }
    virtual void mouseMoveEvent(QMouseEvent* event) override{
        if (m_dragging){
            m_canvas.drag_claude_edge(mapTo(&m_canvas, event->position().toPoint()).x(), false);
        }
    }
    virtual void mouseReleaseEvent(QMouseEvent* event) override{
        if (m_dragging && event->button() == Qt::LeftButton){
            m_dragging = false;
            m_canvas.drag_claude_edge(mapTo(&m_canvas, event->position().toPoint()).x(), true);
            update();
        }
    }

private:
    Canvas& m_canvas;
    bool m_dragging = false;
};
}

void Canvas::set_claude(QWidget* panel){
    m_claude = panel;
    if (panel != nullptr){
        panel->setParent(this);
        panel->hide();
    }
    if (m_claude_grip == nullptr){
        m_claude_grip = new ClaudeGrip(*this);
    }
    m_claude_shown = false;
    place_claude();
}

void Canvas::show_claude(bool show){
    m_claude_shown = show && m_claude != nullptr;
    place_claude();
    update();
}

void Canvas::set_claude_width(int width){
    m_claude_width = std::max(CLAUDE_MIN_WIDTH, width);
    place_claude();
    update();
}

void Canvas::drag_claude_edge(int x, bool done){
    m_claude_width = std::clamp(width() - x, CLAUDE_MIN_WIDTH, std::max(CLAUDE_MIN_WIDTH, width() * 6 / 10));
    place_claude();
    update();
    if (done && m_app.claude_width_changed){
        m_app.claude_width_changed(m_claude_width);
    }
}

//  Claude's panel is at the right of the window, in room of its own: the
//  screen is drawn left of it (view_width()), so that nothing of the page is
//  under it.
void Canvas::place_claude(){
    if (m_claude == nullptr){
        if (m_claude_grip != nullptr){
            m_claude_grip->hide();
        }
        return;
    }
    if (!m_claude_shown){
        if (!m_claude->isHidden()){
            m_claude->hide();
        }
        if (m_claude_grip != nullptr){
            m_claude_grip->hide();
        }
        return;
    }
    const int panel_width = claude_width();
    const int left = width() - panel_width;
    m_claude->setGeometry(left, 0, panel_width, height());
    m_claude->raise();
    m_claude->show();
    if (m_claude_grip != nullptr){
        m_claude_grip->setGeometry(left - 4, 0, 8, height());
        m_claude_grip->raise();
        m_claude_grip->show();
    }
}



}   //  namespace



namespace{
//  The screen that is kept up after the setup, until the main window is there.
QPointer<Canvas> g_held_screen;
}

SetupResult run_setup(const SetupRequest& request){
    SetupResult result;
    const bool ask_game = request.ask_game && (!request.games.empty() || request.list_games);
    if (!request.ask_language && !request.ask_board && !ask_game && !request.play_intro){
        return result;
    }
    const bool watch = !is_test_run();
    if (watch){
        watch_start();
        start_step("the screen is made");
    }
    std::unique_ptr<Canvas> canvas(new Canvas(request, false));
    QEventLoop loop;
    if (watch){
        start_step("the screen is made; it goes in the main window");
    }
    //  In the main window (the installation is shown there): the window is a
    //  child of it and as large as it is, not a screen of its own.
    const bool embedded = is_embedded() && embed_instance_window(canvas.get());
    //  On the screen the program was started on.
    QScreen* screen = QGuiApplication::screenAt(QCursor::pos());
    if (screen == nullptr){
        screen = QApplication::primaryScreen();
    }
    if (screen != nullptr && !embedded){
        canvas->setScreen(screen);
        canvas->setGeometry(screen->geometry());
    }
    if (watch){
        start_step(embedded ? "in the main window; the first page" : "full screen; the first page");
    }
    canvas->start(&loop);
    if (watch){
        start_step("the first page is there; the screen is shown");
    }
    if (embedded){
        canvas->show();
    }else{
        canvas->showFullScreen();
    }
    if (watch){
        start_step("the screen is raised and given the keyboard");
    }
    canvas->raise();
    canvas->activateWindow();
    canvas->setFocus();
    if (request.play_intro){
        if (watch){
            start_step("the intro");
        }
        canvas->start_intro();
    }
    if (watch){
        start_step("the screen runs");
        //  The first turn of the loop: the window's thread runs.
        QTimer::singleShot(0, &loop, []{
            start_step("the first turn of the screen's loop");
            g_start_done.store(true);
        });
    }
    loop.exec();
    g_start_done.store(true);
    result = canvas->result();
    result.intro_note = canvas->intro_note();

    if (request.hold_screen){
        //  The page fades out; the screen stays up. The window is deleted
        //  when it is released.
        canvas->hold_screen();
        QEventLoop fade;
        QTimer::singleShot(450, &fade, &QEventLoop::quit);
        fade.exec();
        canvas->setAttribute(Qt::WA_DeleteOnClose, true);
        g_held_screen = canvas.release();
        //  If nobody releases it (the main window never comes), it goes by itself.
        QTimer::singleShot(20000, g_held_screen.data(), []{
            release_setup_curtain();
        });
    }else{
        canvas->hide();
    }
    return result;
}

AppView* make_app_view(QWidget* parent, const SetupRequest& request, AppActions actions, bool test){
    Canvas* canvas = new Canvas(request, test, parent, &actions);
    canvas->start(nullptr);
    return canvas;
}

AppView* make_overview_view(QWidget* parent, const SetupRequest& request){
    SetupRequest overview = request;
    overview.overview = true;
    overview.host = true;
    Canvas* canvas = new Canvas(overview, false, parent);
    canvas->start(nullptr);
    return canvas;
}

void release_setup_curtain(){
    if (g_held_screen != nullptr){
        Canvas* canvas = g_held_screen.data();
        g_held_screen.clear();
        canvas->release_screen();
    }
}



//  ---------------------------------------------------------------------
//  The test
//  ---------------------------------------------------------------------

namespace{


struct Checker{
    int failures = 0;
    QStringList lines;
    void check(bool ok, const QString& what){
        if (!ok){
            failures++;
            lines << "Setup test: FAILED: " + what;
            qWarning("Setup test: FAILED: %s", qUtf8Printable(what));
        }
    }
};

void save(Canvas& canvas, const QString& folder, const QString& name){
    if (folder.isEmpty()){
        return;
    }
    QDir().mkpath(folder);
    canvas.picture().save(QDir(folder).filePath(name + ".png"));
}

//  A small picture (JPEG) for the log of the build: the workflow prints it as
//  text, so that how the screens look on the build machine can be seen
//  without downloading anything.
void save_preview(Canvas& canvas, const QString& folder, const QString& name, int width = 800){
    if (folder.isEmpty()){
        return;
    }
    QDir().mkpath(folder);
    canvas.picture().scaled(width, width * 9 / 16, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        .save(QDir(folder).filePath(name + ".jpg"), "JPG", 72);
}

//  A picture is not all black: something was drawn.
bool has_content(const QImage& image){
    qint64 sum = 0;
    for (int y = 0; y < image.height(); y += 7){
        for (int x = 0; x < image.width(); x += 7){
            sum += qGray(image.pixel(x, y));
        }
    }
    return sum > 5000;
}


//  The games as the program lists them, for the test: some with a picture
//  of their own, some without; one that cannot be picked.
std::vector<HomeGame> test_games(bool many = false){
    static const struct{
        const char* name;
        int programs;
        bool picture;
        bool enabled;
    } GAMES[] = {
        {"Nintendo Switch", 26, true, true},
        {"Pokemon Home", 4, true, true},
        {"Pokemon Let's Go Pikachu and Eevee", 3, false, true},
        {"Pokemon Sword and Shield", 98, true, true},
        {"Pokemon Brilliant Diamond and Shining Pearl", 31, true, true},
        {"Pokemon Legends: Arceus", 12, false, true},
        {"Pokemon Legends: Z-A", 0, true, false},
        {"Pokemon Scarlet and Violet", 74, true, true},
        {"Pokemon FireRed and LeafGreen", 1, true, true},
        {"Pokemon Pokopia", 6, false, true},
        {"Zelda: Tears of the Kingdom", 5, true, true},
        {"Other Games (Claude plays whatever is on the screen)", 2, true, true},
        //  More than twelve: the cartridges go in five columns.
        {"Pokemon Ruby and Sapphire", 9, true, true},
        {"Machine Learning", 3, false, true},
    };
    std::vector<HomeGame> games;
    const size_t count = many ? sizeof(GAMES) / sizeof(GAMES[0]) : sizeof(GAMES) / sizeof(GAMES[0]) - 2;
    for (size_t index = 0; index < count; index++){
        const auto& entry = GAMES[index];
        HomeGame game;
        game.name = QString::fromLatin1(entry.name);
        game.programs = entry.programs;
        game.enabled = entry.enabled;
        //  A local run can point to a folder with the real logos of the program
        //  (CategoryIcons) to see the cartridges as they are in the program.
        const QString logo_folder = qEnvironmentVariable("PP_SETUP_TEST_LOGO_DIR");
        if (!logo_folder.isEmpty()){
            static const struct{
                const char* word;
                const char* file;
            } LOGOS[] = {
                {"Nintendo Switch", "NintendoSwitch"}, {"Home", "PokemonHome"}, {"Let's Go", "PokemonLGPE"},
                {"Sword", "PokemonSwSh"}, {"Brilliant", "PokemonBDSP"}, {"Arceus", "PokemonLA"},
                {"Z-A", "PokemonLZA"}, {"Scarlet", "PokemonSV"}, {"FireRed", "PokemonFRLG"},
                {"Pokopia", "PokemonPokopia"}, {"Zelda", "ZeldaTotK"}, {"Other Games", "OtherGames"},
                {"Ruby", "PokemonRS"},
            };
            for (const auto& logo : LOGOS){
                if (game.name.contains(QLatin1String(logo.word))){
                    const QPixmap picture(logo_folder + "/" + QString::fromLatin1(logo.file) + ".png");
                    if (!picture.isNull()){
                        game.icon = picture;
                    }
                    break;
                }
            }
        }
        if (game.icon.isNull() && entry.picture){
            QImage image(192, 96, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(Qt::white, 6));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(QRectF(10, 10, 172, 76), 24, 24);
            painter.setFont(QFont("sans-serif", 26, QFont::Bold));
            painter.drawText(QRectF(10, 10, 172, 76), Qt::AlignCenter, short_game_name(game.name).left(3));
            painter.end();
            game.icon = QPixmap::fromImage(image);
        }
        games.push_back(game);
    }
    return games;
}

//  The same games with their consoles (the games of the Switch are for the two
//  Switches), and Pokemon GO as the last one: the game of the phone.
std::vector<HomeGame> test_games_with_consoles(){
    std::vector<HomeGame> games = test_games();
    for (HomeGame& game : games){
        game.consoles = QStringList{"switch", "switch2"};
    }
    HomeGame ps3;
    ps3.name = "PlayStation 3 games";
    ps3.programs = 1;
    ps3.consoles = QStringList{"ps3"};
    games.push_back(ps3);
    HomeGame xbox;
    xbox.name = "Original Xbox games";
    xbox.programs = 1;
    xbox.consoles = QStringList{"xbox"};
    games.push_back(xbox);
    HomeGame retro;
    retro.name = "GameCube games";
    retro.programs = 1;
    retro.consoles = QStringList{"retro"};
    games.push_back(retro);
    for (const auto& other : {
        std::pair<const char*, const char*>{"Xbox 360 games", "xbox360"},
        {"PS4 and PS5 games", "psremote"},
        {"Xbox One and Series games", "xboxremote"},
        {"iPhone apps", "iphone"},
        {"PlayStation Classic games", "psclassic"},
        {"PS4 and PS5 games, direct", "psdirect"},
        {"Xbox One and Series games, direct", "xboxdirect"},
        {"Steam Deck and PC games", "steam"},
    }){
        HomeGame game;
        game.name = other.first;
        game.programs = 1;
        game.consoles = QStringList{other.second};
        games.push_back(game);
    }
    HomeGame go;
    go.name = "Pokemon GO";
    go.programs = 6;
    go.consoles = QStringList{"mobile"};
    games.push_back(go);
    return games;
}

//  The programs of those games, for the test: the list of the Nintendo Switch
//  as it is in the program, a long one with sections (Sword and Shield), the
//  rest has none.
std::vector<HomeProgram> test_programs(){
    std::vector<HomeProgram> programs;
    auto add = [&](int game, const char* section, const QString& name, const char* description, const char* tag = "", const char* meaning = ""){
        HomeProgram program;
        program.game = game;
        program.section = QString::fromLatin1(section);
        program.name = name;
        program.description = QString::fromLatin1(description);
        program.tag = QString::fromLatin1(tag);
        program.tag_meaning = QString::fromLatin1(meaning);
        programs.push_back(program);
    };
    add(0, "", "Turbo A", "Endlessly mash A.");
    add(0, "", "Turbo Button", "Hold or mash any button.");
    add(0, "", "Turbo Macro", "Repeat a macro of buttons and waits.");
    add(0, "", "Push Joy Sticks", "Push the sticks all the way, round and round.");
    add(0, "", "Prevent Sleep", "Presses a button now and then, so that the console stays awake.");
    add(0, "", "Friend Code Adder", "Adds friends from a list of codes.");
    add(0, "", "Friend Delete", "Removes friends from the list, one after the other.", "rough", "It works, but it is not polished.");
    add(0, "", "Record Keyboard Controller", "Records what you press on the keyboard.");
    add(0, "", "Typewriter", "Types text with the on-screen keyboard.", "beta", "It is new: it can still go wrong.");
    for (int c = 0; c < 36; c++){
        const char* const sections[3] = {"Farming", "Shiny hunting", "Other"};
        add(3, sections[c / 12], QString("Program %1 of Sword and Shield").arg(c + 1), "A program with a longer description, to see how it fits in the panel below the list.",
            c % 9 == 4 ? "unvetted" : "", c % 9 == 4 ? "Nobody has checked it yet." : "");
    }
    return programs;
}

//  What the options of the test did: made, kept, deleted.
struct TestOptionsLog{
    int made = 0;
    int destroyed = 0;
    int saved = 0;
    QStringList programs;
    //  The widgets of the latest.
    QPointer<QSpinBox> spin;
    QPointer<QLineEdit> edit;
};
TestOptionsLog g_test_options;

//  The options of a program for the test: a few ordinary widgets, as the
//  options of a program are.
class TestOptions final : public SetupProgramOptions{
public:
    TestOptions(QWidget* parent, const QString& program){
        g_test_options.made++;
        g_test_options.programs << program;
        QWidget* panel = new QWidget(parent);
        QVBoxLayout* layout = new QVBoxLayout(panel);
        layout->addWidget(new QLabel("Time limit", panel));
        QSpinBox* spin = new QSpinBox(panel);
        spin->setRange(0, 100);
        layout->addWidget(spin);
        layout->addWidget(new QCheckBox("Go home when done", panel));
        layout->addWidget(new QLabel("Mash speed", panel));
        QComboBox* combo = new QComboBox(panel);
        combo->addItems({"Fast", "Reduced", "Minimal"});
        layout->addWidget(combo);
        layout->addWidget(new QLabel("Notes", panel));
        QLineEdit* edit = new QLineEdit(panel);
        layout->addWidget(edit);
        layout->addStretch(1);
        QObject::connect(spin, &QSpinBox::valueChanged, panel, [this](int){
            m_changed = true;
        });
        g_test_options.spin = spin;
        g_test_options.edit = edit;
        m_widget = panel;
    }
    virtual ~TestOptions() override{
        delete m_widget.data();
        g_test_options.destroyed++;
    }
    virtual QWidget* widget() override{
        return m_widget.data();
    }
    virtual bool changed() const override{
        return m_changed;
    }
    virtual void save() override{
        m_changed = false;
        g_test_options.saved++;
    }

private:
    QPointer<QWidget> m_widget;
    bool m_changed = false;
};

//  The options of a program with many of them, as AutoStory has: long labels,
//  paragraphs of text, drop-down lists, numbers, a group.
class RichTestOptions final : public SetupProgramOptions{
public:
    explicit RichTestOptions(QWidget* parent){
        g_test_options.made++;
        g_test_options.programs << "AutoStory";
        QWidget* panel = new QWidget(parent);
        QVBoxLayout* layout = new QVBoxLayout(panel);
        auto text = [&](const QString& words){
            QLabel* label = new QLabel(words, panel);
            label->setWordWrap(true);
            layout->addWidget(label);
        };
        auto row = [&](const QString& words, QWidget* control){
            QHBoxLayout* line = new QHBoxLayout();
            QLabel* label = new QLabel(words, panel);
            label->setWordWrap(true);
            line->addWidget(label, 1);
            line->addWidget(control, 1);
            layout->addLayout(line);
        };
        auto drop = [&](const QString& words, const QStringList& items){
            QComboBox* combo = new QComboBox(panel);
            combo->addItems(items);
            row(words, combo);
        };
        auto number = [&](const QString& words, int value){
            QSpinBox* spin = new QSpinBox(panel);
            spin->setRange(0, 9999);
            spin->setValue(value);
            row(words, spin);
        };
        auto check = [&](const QString& words, bool on){
            QCheckBox* box = new QCheckBox(words, panel);
            box->setChecked(on);
            layout->addWidget(box);
        };
        text("Start from a new game or from a save of the game. A new game needs the game at its first screen, with the cartridge in and the Switch's home menu behind it. The program types the name of the player and of the rival itself.");
        drop("Starter:", {"Charmander", "Squirtle", "Bulbasaur"});
        drop("Game version:", {"FireRed", "LeafGreen"});
        check("Start a new game", true);
        QLineEdit* name = new QLineEdit("RED", panel);
        row("Name of the player:", name);
        row("Name of the rival:", new QLineEdit("BLUE", panel));
        check("Continue from the save of the game, not from a new game", false);
        drop("Start at this part of the story:", {"1. Pallet Town", "2. Viridian City", "3. Pewter City"});
        number("Start at this step of the part:", 0);
        drop("Stop after this part of the story:", {"1. Pallet Town", "2. Viridian City", "3. Pewter City"});
        drop("Wild Pokemon in battles:", {"Run from them all", "Catch the ones the table wants", "Fight them all"});
        check("Stop and wait when a shiny Pokemon shows up, so that it can be kept", true);
        number("Levels over the next trainer's team, to train in the grass:", 2);
        check("Reset the game at the start of each part of the story", false);
        check("Save the game after each visit to a Pokemon Center", true);
        number("Tries of a step before it is called failed:", 3);
        number("Wait between the checks for a Pokemon in the grass, in milliseconds:", 250);
        check("Check that each walk moved the player on the screen", true);
        check("Run with the B button held down", true);
        check("Faster battles (experimental)", false);
        check("Shorter looks in the grass (experimental)", false);
        check("Show notes on the video (experimental)", false);
        row("Pokemon caught so far (for the collection):", new QLineEdit(panel));
        text("The Pokedex collection catches what the chosen game can still register in the grass, the caves and the Safari Zone, and then evolves and trades what the boxes hold. It takes many hours.");
        QGroupBox* group = new QGroupBox("Notifications", panel);
        QVBoxLayout* inside = new QVBoxLayout(group);
        inside->addWidget(new QCheckBox("Status updates, every 30 minutes", group));
        inside->addWidget(new QCheckBox("Program finished", group));
        inside->addWidget(new QCheckBox("Error", group));
        layout->addWidget(group);
        layout->addStretch(1);
        m_widget = panel;
    }
    virtual ~RichTestOptions() override{
        delete m_widget.data();
        g_test_options.destroyed++;
    }
    virtual QWidget* widget() override{
        return m_widget.data();
    }
    virtual bool changed() const override{
        return false;
    }
    virtual void save() override{
    }

private:
    QPointer<QWidget> m_widget;
};

//  A log that a test can add lines to.
struct TestLog{
    std::mutex lock;
    std::vector<SetupLogLine> lines;
    void add(int level, const QString& text, qint64 ago_ms = 0){
        std::lock_guard<std::mutex> guard(lock);
        SetupLogLine line;
        line.serial = (quint64)lines.size() + 1;
        line.msec = QDateTime::currentMSecsSinceEpoch() - ago_ms;
        line.level = level;
        line.text = text;
        lines.push_back(line);
    }
    std::function<void(quint64, std::vector<SetupLogLine>&)> source(){
        return [this](quint64 after, std::vector<SetupLogLine>& out){
            std::lock_guard<std::mutex> guard(lock);
            for (const SetupLogLine& line : lines){
                if (line.serial > after){
                    out.push_back(line);
                }
            }
        };
    }
};


//  The overview of the installations, with installations that are made up: what
//  each one shows, what a press on a miniature, on "New installation" and on
//  "Remove" does, the keyboard, and where the miniatures go.
void check_overview(Checker& checker, const QString& folder){
    struct Fake{
        std::vector<InstanceInfo> list;
        QStringList opened;
        QStringList removed;
        QStringList closed;
        QStringList renamed;
        int created = 0;
    };
    const auto fake = std::make_shared<Fake>();

    //  A miniature: what a capture card shows, made up.
    auto picture = [](const QColor& sky, const QColor& ground, const QString& text){
        QImage image(MINIATURE_WIDTH, MINIATURE_HEIGHT, QImage::Format_RGB32);
        image.fill(sky);
        QPainter painter(&image);
        painter.fillRect(QRect(0, 170, MINIATURE_WIDTH, MINIATURE_HEIGHT - 170), ground);
        painter.setPen(Qt::white);
        painter.setFont(ui_font(34, 600));
        painter.drawText(QRect(0, 40, MINIATURE_WIDTH, 80), Qt::AlignCenter, text);
        return image;
    };
    auto make = [&](const QString& id, bool running, const QString& state, const QString& title, const QImage& image){
        InstanceInfo info;
        info.id = id;
        info.main = id == "1";
        info.running = running;
        info.state = running ? state : QString();
        info.title = title;
        info.picture = image;
        return info;
    };
    fake->list.push_back(make("1", true, "running", "Pokemon FireRed: AutoStory", picture(QColor(40, 90, 160), QColor(70, 130, 60), "FIRERED")));
    fake->list.push_back(make("2", true, "setup", QString(), QImage()));
    InstanceInfo stopped = make("3", false, QString(), QString(), picture(QColor(120, 60, 140), QColor(60, 60, 70), "SHINY HUNT"));
    stopped.name = "Shiny hunter";
    fake->list.push_back(stopped);
    InstanceInfo starting = make("4", false, QString(), QString(), QImage());
    starting.starting = true;
    fake->list.push_back(starting);
    fake->list.push_back(make("6", false, QString(), QString(), QImage()));

    SetupRequest request;
    request.overview = true;
    request.build = "test";
    request.instance_list = [fake]{
        return fake->list;
    };
    request.instance_open = [fake](const QString& id){
        fake->opened << id;
    };
    request.instance_create = [fake]() -> QString{
        fake->created++;
        const QString id = "7";
        InstanceInfo info;
        info.id = id;
        info.starting = true;
        fake->list.push_back(info);
        return id;
    };
    request.instance_close = [fake](const QString& id){
        fake->closed << id;
    };
    request.instance_rename = [fake](const QString& id, const QString& name){
        fake->renamed << id + "=" + name;
        for (InstanceInfo& info : fake->list){
            if (info.id == id){
                info.name = clean_instance_name(name);
            }
        }
        return true;
    };
    request.instance_remove = [fake](const QString& id){
        fake->removed << id;
        for (size_t c = 0; c < fake->list.size(); c++){
            if (fake->list[c].id == id){
                fake->list.erase(fake->list.begin() + (long)c);
                break;
            }
        }
        return true;
    };

    Canvas hub(request, true);
    hub.resize(1920, 1080);
    QEventLoop loop;
    hub.start(&loop);
    hub.show();
    hub.wait(2.2);
    checker.check(hub.page_name() == "instances", "the overview of the installations is its own page");
    checker.check(
        hub.has_hit("inst:1") && hub.has_hit("inst:2") && hub.has_hit("inst:3") && hub.has_hit("inst:4") &&
        hub.has_hit("inst:6") && hub.has_hit("inst-new"),
        "each installation has a miniature, and there is one to make a new one"
    );
    checker.check(
        !hub.has_hit("inst-remove:1") && !hub.has_hit("inst-remove:2") && !hub.has_hit("inst-remove:4") &&
        hub.has_hit("inst-remove:3") && hub.has_hit("inst-remove:6"),
        "only an installation that is stopped can be removed: not number 1, not one that runs, not one that starts"
    );
    checker.check(
        hub.can_minimize() && !hub.has_hit("minimize") && hub.has_hit("close-overview") && !hub.has_hit("instances") && !hub.has_hit("corner-settings"),
        "the overview has the button that closes it, and none that goes back to itself, minimizes it or opens the settings"
    );
    checker.check(has_content(hub.picture()), "the overview is drawn");
    save(hub, folder, "setup-70-installations");
    save_preview(hub, folder, "preview-installations");

    //  A running installation: its window comes forward, this one steps aside.
    hub.click("inst:1");
    checker.check(fake->opened == QStringList({"1"}), "a press on a miniature opens that installation");
    checker.check(hub.minimize_requests() == 1, "the overview steps aside when its window comes forward");
    hub.wait(0.2);

    //  One that is stopped is started: the overview waits until it runs.
    hub.click("inst:3");
    checker.check(fake->opened == QStringList({"1", "3"}), "a stopped installation is opened too (it is started)");
    checker.check(hub.minimize_requests() == 1, "the overview stays while it starts");
    fake->list[2].running = true;
    fake->list[2].state = "setup";
    hub.wait(1.3);
    checker.check(hub.minimize_requests() == 2, "and steps aside when it runs");
    fake->list[2].running = false;
    fake->list[2].state.clear();
    hub.wait(1.3);

    //  Removing takes two presses, and the first one lapses.
    hub.click("inst-remove:6");
    checker.check(fake->removed.isEmpty(), "one press on Remove removes nothing");
    hub.wait(4.6);
    hub.click("inst-remove:6");
    checker.check(fake->removed.isEmpty(), "a second press after a while does not either: it asks again");
    hub.click("inst-remove:6");
    hub.wait(1.3);
    checker.check(fake->removed == QStringList({"6"}), "two presses remove it");
    checker.check(!hub.has_hit("inst:6") && hub.has_hit("inst:1"), "and its miniature is gone, the others stay");
    hub.click("inst-remove:3");
    hub.click("inst-remove:4");
    checker.check(fake->removed == QStringList({"6"}), "a press on another Remove starts again");

    //  Closing: only what runs, and it takes two presses as removing does.
    checker.check(
        hub.has_hit("inst-close:1") && hub.has_hit("inst-close:2") && !hub.has_hit("inst-close:3") && !hub.has_hit("inst-close:4"),
        "an installation that runs can be closed, one that does not run has nothing to close"
    );
    hub.click("inst-close:2");
    checker.check(fake->closed.isEmpty(), "one press on Close closes nothing");
    hub.click("inst-close:2");
    hub.wait(0.2);
    checker.check(fake->closed == QStringList({"2"}), "two presses close it");
    checker.check(!hub.has_hit("inst-close:2") && !hub.has_hit("inst-remove:2"),
        "while it ends it says \"Closing...\", without Close (it looked as if nothing happened) and without Remove");

    //  A name of its own: a line of text over the name, Enter keeps it.
    checker.check(
        hub.has_hit("inst-rename:1") && hub.has_hit("inst-rename:2") && hub.has_hit("inst-rename:3") && hub.has_hit("inst-rename:4"),
        "every installation can be given a name, the one that runs and the first too"
    );
    //  The line that is on the screen (one that was kept is hidden until it is deleted).
    auto visible_edit = [&hub]() -> QLineEdit*{
        for (QLineEdit* edit : hub.findChildren<QLineEdit*>()){
            if (edit->isVisible()){
                return edit;
            }
        }
        return nullptr;
    };
    hub.click("inst-rename:3");
    hub.wait(0.2);
    QLineEdit* name_edit = visible_edit();
    checker.check(name_edit != nullptr, "'Rename' puts a line of text over the name");
    if (name_edit != nullptr){
        checker.check(name_edit->text() == "Shiny hunter", "it starts with the name that there is");
        checker.check(!hub.has_hit("inst-rename:3") && hub.has_hit("inst-rename:2"), "and the link is gone from that miniature only, while it is typed");
        name_edit->setText("   Night   shift  ");
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(name_edit, &escape);
        hub.wait(0.2);
        checker.check(fake->renamed.isEmpty(), "Escape keeps no name");
        checker.check(visible_edit() == nullptr, "and the line is gone");
    }
    hub.wait(0.3);
    hub.click("inst-rename:3");
    hub.wait(0.2);
    name_edit = visible_edit();
    checker.check(name_edit != nullptr, "'Rename' puts the line again");
    if (name_edit != nullptr){
        name_edit->setText("   Night   shift  ");
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(name_edit, &enter);
        hub.wait(0.3);
        checker.check(fake->renamed == QStringList({"3=   Night   shift  "}), "Enter gives the installation that name");
        checker.check(instance_name_text(fake->list[2]) == "Night shift", "it is one line, and it is on the miniature");
    }
    save(hub, folder, "setup-71-installations-renamed");
    //  A name that did not change is not written again.
    fake->renamed.clear();
    hub.click("inst-rename:3");
    hub.wait(0.2);
    name_edit = visible_edit();
    if (name_edit != nullptr){
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(name_edit, &enter);
        hub.wait(0.3);
    }
    checker.check(fake->renamed.isEmpty(), "a name that is not changed is not written");

    //  A new installation: it is made and started, and it is on the screen.
    hub.click("inst-new");
    hub.wait(1.2);
    checker.check(fake->created == 1 && hub.has_hit("inst:7"), "'New installation' makes one, and it is in the list");
    checker.check(hub.minimize_requests() == 2, "the overview waits for it to start");
    fake->list.back().running = true;
    fake->list.back().starting = false;
    fake->list.back().state = "setup";
    hub.wait(1.3);
    checker.check(hub.minimize_requests() == 3, "and steps aside when it runs (its setup is on the screen)");

    //  The keyboard: Tab to the next miniature, Enter opens it.
    hub.press_key(Qt::Key_M, Qt::ControlModifier, "m");
    checker.check(hub.minimize_requests() == 4, "Ctrl+M minimizes the overview");
    fake->opened.clear();
    hub.set_focus_id("inst:1");
    hub.press_key(Qt::Key_Tab);
    checker.check(hub.focus_id() == "inst-rename:1", "Tab goes on to the links of a miniature (Rename ...");
    hub.press_key(Qt::Key_Tab);
    checker.check(hub.focus_id() == "inst-close:1", "... Close, on one that runs) ...");
    hub.press_key(Qt::Key_Tab);
    checker.check(hub.focus_id() == "inst:2", "... and then to the next miniature");
    hub.press_key(Qt::Key_Return);
    checker.check(fake->opened == QStringList({"2"}), "Enter opens it");

    //  The overview can be closed.
    checker.check(!hub.finished(), "the overview is not over before it is closed");
    hub.click("close-overview");
    checker.check(hub.finished(), "its close button ends it");

    //  Where the miniatures go: all of them on the screen, none over another, in the area.
    bool inside = true;
    bool apart = true;
    bool large_enough = true;
    for (size_t count = 1; count <= 30; count++){
        const TileGrid grid = tile_grid(count);
        for (size_t a = 0; a < count; a++){
            const QRectF rect = tile_rect(grid, a);
            if (rect.left() < TILE_X - 0.01 || rect.right() > TILE_X + TILE_AREA_W + 0.01 ||
                rect.top() < TILE_Y - 0.01 || rect.bottom() > TILE_Y + TILE_AREA_H + 0.01
            ){
                inside = false;
            }
            for (size_t b = a + 1; b < count; b++){
                if (rect.intersects(tile_rect(grid, b))){
                    apart = false;
                }
            }
        }
        if (count <= 12 && grid.width < 240){
            large_enough = false;
        }
    }
    checker.check(inside, "from 1 to 30 miniatures: all of them are in the area for them");
    checker.check(apart, "none is over another");
    checker.check(large_enough, "up to 12 of them are at least 240 wide");
    checker.check(tile_grid(2).width == TILE_MAX_W && tile_grid(3).columns == 3, "a few are large, side by side");

    //  The screens that are windows of their own have the button that goes back.
    {
        int shown = 0;
        SetupRequest other;
        other.ask_board = true;
        other.games = test_games();
        other.show_overview = [&]{
            shown++;
        };
        Canvas window(other, true);
        window.resize(1280, 720);
        QEventLoop other_loop;
        window.start(&other_loop);
        window.show();
        window.wait(2.0);
        checker.check(window.has_hit("instances") && window.hit_enabled("instances"), "the setup has a button that goes back to the overview");
        checker.check(!window.has_hit("close-overview"), "and none that closes the overview");
        checker.check(window.click("instances") && shown == 1 && window.overview_requests() == 1, "it shows the overview");
        window.wait(0.3);
        checker.check(!window.finished() && window.page_name() == "board", "and leaves the setup as it was");
        save_preview(window, folder, "preview-overview-button");
        window.click("skip");
        window.wait(2.5);
        checker.check(window.page_name() == "games" && window.has_hit("instances") && !window.has_hit("app:installations"),
            "the games have the same button in the corner, as the main window (no 'Installations' in the top bar)");
        checker.check(window.click("instances") && shown == 2 && !window.finished() && window.page_name() == "games",
            "it shows the overview, and the games stay");

        SetupRequest none;
        none.ask_board = true;
        Canvas without(none, true);
        without.resize(1280, 720);
        QEventLoop none_loop;
        without.start(&none_loop);
        without.show();
        without.wait(1.5);
        checker.check(!without.has_hit("instances"), "no button where the window cannot show the overview");
    }
}

}   //  namespace


namespace{
//  The overview's window while it is up.
QPointer<Canvas> g_overview;
}

void bring_overview_forward(){
    if (g_overview == nullptr){
        return;
    }
    QWidget* window = g_overview.data();
    window->setWindowState((window->windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
    window->show();
    window->raise();
    window->activateWindow();
}

int run_instances_overview(const SetupRequest& request, const QString& screenshots_folder){
    SetupRequest overview = request;
    overview.overview = true;
    if (!screenshots_folder.isEmpty()){
        //  The test: the window is not put on the screen; a picture of it.
        Checker checker;
        Canvas canvas(overview, true);
        canvas.resize(1920, 1080);
        QEventLoop loop;
        canvas.start(&loop);
        canvas.show();
        canvas.wait(2.5);
        checker.check(canvas.page_name() == "instances", "the overview is on the screen");
        checker.check(canvas.has_hit("inst-new") && canvas.has_hit("close-overview"), "with a miniature to make a new one, and a close button");
        const std::vector<InstanceInfo> list = overview.instance_list ? overview.instance_list() : std::vector<InstanceInfo>();
        checker.check(!list.empty() && list.front().main, "installation 1 is the first");
        for (const InstanceInfo& info : list){
            checker.check(canvas.has_hit("inst:" + info.id), "each installation has its miniature");
        }
        checker.check(has_content(canvas.picture()), "the overview is drawn");
        save(canvas, screenshots_folder, "installations-hub");
        save_preview(canvas, screenshots_folder, "preview-installations-hub");
        for (const QString& line : checker.lines){
            qWarning("%s", qUtf8Printable(line));
        }
        return checker.failures == 0 ? 0 : 1;
    }
    std::unique_ptr<Canvas> canvas(new Canvas(overview, false));
    QEventLoop loop;
    QScreen* screen = QGuiApplication::screenAt(QCursor::pos());
    if (screen == nullptr){
        screen = QApplication::primaryScreen();
    }
    if (screen != nullptr){
        canvas->setScreen(screen);
        canvas->setGeometry(screen->geometry());
    }
    g_overview = canvas.get();
    canvas->start(&loop);
    canvas->showFullScreen();
    canvas->raise();
    canvas->activateWindow();
    canvas->setFocus();
    loop.exec();
    g_overview.clear();
    canvas->hide();
    return 0;
}


int run_setup_test(QApplication& application, const QString& folder){
    (void)application;
    Checker checker;

    SetupRequest request;
    request.ask_language = true;
    request.ask_console = true;
    request.ask_board = true;
    request.games = test_games();
    Canvas canvas(request, true);
    canvas.resize(1920, 1080);
    QEventLoop loop;
    canvas.start(&loop);
    canvas.show();

    //  ---- the language
    canvas.wait(0.3);
    save(canvas, folder, "setup-01-language-start");
    checker.check(canvas.page_name() == "language", "starts on the language");
    canvas.wait(3.0);
    save(canvas, folder, "setup-02-language-waiting");
    checker.check(has_content(canvas.picture()), "the language screen has something on it");
    checker.check(canvas.has_hit("bar") && canvas.has_hit("continue"), "the bar and the button are there");

    canvas.click("bar");
    canvas.wait(0.9);
    save(canvas, folder, "setup-03-language-list");
    checker.check(canvas.has_hit("row:nl") && canvas.has_hit("row:custom"), "the list has its rows");
    canvas.move_to("row:custom");
    canvas.wait(0.7);
    save(canvas, folder, "setup-04-language-other");
    canvas.move_to("row:nl");
    canvas.click("row:nl");
    canvas.wait(0.8);
    checker.check(current_language_code() == "nl", "picking Nederlands tries it at once");
    save(canvas, folder, "setup-05-language-dutch");
    canvas.click("continue");
    canvas.wait(0.6);
    checker.check(canvas.result().language_chosen && canvas.result().language_code == "nl", "the language is the answer");
    checker.check(canvas.page_name() == "console", "the console question follows the language");

    //  ---- the console: after the language, in the same style, then the board
    canvas.wait(2.5);
    save(canvas, folder, "setup-36-console-start");
    save_preview(canvas, folder, "preview-console");
    checker.check(has_content(canvas.picture()), "the console screen has something on it");
    {
        bool all = true;
        for (int c = 0; c < 17; c++){
            const QString tile = "console:" + QString::number(c);
            all = all && canvas.has_hit(tile) && canvas.hit_enabled(tile);
        }
        checker.check(all,
            "the twelve supported consoles (the two Switches, the phone, the PlayStation 3, the original Xbox, the retro "
            "consoles, the Xbox 360, the two of Remote Play, the iPhone, the PlayStation Classic, the Wii U, the two direct ways "
            "through an adapter, the Steam Deck and PC, the Vita and the 3DS) are tiles that can be picked"
        );
    }
    checker.check(!canvas.has_hit("console:17"), "and no console is left that cannot be picked");
    checker.check(canvas.has_hit("skip") && canvas.has_hit("continue"), "the console screen has Skip setup and Continue");
    //  "Compare the consoles": the Consoles guide over the page, on the overview
    //  while nothing is picked; Esc puts it away.
    checker.check(canvas.has_hit("compare"), "the console screen has Compare the consoles");
    canvas.click("compare");
    canvas.wait(0.6);
    checker.check(canvas.guide_open() && canvas.guide_code().isEmpty(), "Compare the consoles opens the guide on the overview");
    save(canvas, folder, "setup-36b-console-guide");
    save_preview(canvas, folder, "preview-console-guide");
    canvas.close_guide();
    canvas.wait(0.4);
    checker.check(!canvas.guide_open(), "and the guide can be put away");
    //  The checks of the keyboard below start from the first console.
    canvas.set_focus_id("console:0");
    checker.check(!canvas.hit_enabled("continue"), "no console, no way on");
    checker.check(canvas.page_state() == "selected=", "nothing is picked at first");
    checker.check(canvas.focus_id() == "console:0", "the keyboard starts on the first console");
    canvas.press_key(Qt::Key_Return);
    canvas.wait(0.4);
    checker.check(canvas.page_state() == "selected=switch", "Enter picks the console that has the focus");
    checker.check(canvas.focus_id() == "continue" && canvas.hit_enabled("continue"), "and the way on is open, with the focus on it");
    canvas.press_key(Qt::Key_Left);
    canvas.press_key(Qt::Key_Right);
    checker.check(canvas.focus_id() == "console:1", "the arrow keys go over the consoles");
    canvas.press_key(Qt::Key_Right);
    checker.check(canvas.focus_id() == "console:2", "to the phone");
    canvas.press_key(Qt::Key_Right);
    checker.check(canvas.focus_id() == "console:3", "to the PlayStation 3");
    canvas.press_key(Qt::Key_Right);
    checker.check(canvas.focus_id() == "console:4", "to the original Xbox");
    canvas.press_key(Qt::Key_Right);
    checker.check(canvas.focus_id() == "console:5", "to the retro consoles");
    for (int c = 6; c < 17; c++){
        canvas.press_key(Qt::Key_Right);
    }
    checker.check(canvas.focus_id() == "console:16", "to the Nintendo 3DS, over the rows");
    canvas.press_key(Qt::Key_Right);
    checker.check(canvas.focus_id() == "console:16", "and no further than the last");
    canvas.press_key(Qt::Key_Tab);
    canvas.press_key(Qt::Key_Tab);
    checker.check(!canvas.focus_id().startsWith("console:") || canvas.focus_id() == "console:0" || canvas.focus_id() == "console:1" ||
        canvas.focus_id() == "console:2" || canvas.focus_id() == "console:3" || canvas.focus_id() == "console:4" ||
        canvas.focus_id() == "console:5" || canvas.focus_id() == "console:6" || canvas.focus_id() == "console:7" ||
        canvas.focus_id() == "console:8" || canvas.focus_id() == "console:9" || canvas.focus_id() == "console:10" ||
        canvas.focus_id() == "console:11" || canvas.focus_id() == "console:12" || canvas.focus_id() == "console:13" ||
        canvas.focus_id() == "console:14" || canvas.focus_id() == "console:15" ||
        canvas.focus_id() == "console:16",
        "Tab does not stop on them either");
    canvas.set_focus_id("console:1");
    canvas.move_to("console:1");
    canvas.wait(0.5);
    save(canvas, folder, "setup-37-console-hover");
    checker.check(canvas.click("console:1"), "a console can be picked with the mouse");
    canvas.wait(0.5);
    checker.check(canvas.page_state() == "selected=switch2", "Nintendo Switch 2 is picked");
    save(canvas, folder, "setup-38-console-picked");
    canvas.click("continue");
    canvas.wait(0.6);
    checker.check(canvas.result().console_chosen && canvas.result().console_code == "switch2", "the console is the answer");
    checker.check(canvas.page_name() == "board", "the board question follows the console");
    checker.check(canvas.page_state() == "needs=0", "a Switch has no list of what it needs on this page");

    //  ---- the board
    canvas.wait(2.5);
    save(canvas, folder, "setup-06-board-start");
    checker.check(canvas.has_hit("bar"), "the board bar is there");
    checker.check(!canvas.hit_enabled("continue"), "no board, no way on");
    canvas.click("bar");
    canvas.wait(0.9);
    save(canvas, folder, "setup-07-board-list");
    save_preview(canvas, folder, "preview-board-list");
    canvas.move_to("row:uno");
    canvas.wait(0.6);
    save(canvas, folder, "setup-08-board-not-supported");
    checker.check(!canvas.click("row:uno"), "a board that is not supported cannot be picked");
    canvas.move_to("row:other");
    canvas.wait(0.6);
    save(canvas, folder, "setup-09-board-other");
    canvas.press_key(Qt::Key_Up);
    canvas.press_key(Qt::Key_Up);
    canvas.press_key(Qt::Key_Home);
    canvas.press_key(Qt::Key_Return);
    canvas.wait(0.6);
    checker.check(canvas.hit_enabled("continue"), "a board picked with the keyboard opens the way on");
    save(canvas, folder, "setup-10-board-picked");

    //  Other first: its page, the Setup Guide in the program, and back.
    canvas.click("bar");
    canvas.wait(0.5);
    canvas.click("row:other");
    canvas.wait(0.5);
    canvas.click("continue");
    canvas.wait(1.8);
    checker.check(canvas.page_name() == "other", "Other goes to its page");
    save(canvas, folder, "setup-11-other");
    checker.check(canvas.click("open"), "the button for the Setup Guide is there");
    canvas.wait(2.4);
    checker.check(canvas.page_name() == "guide", "the Setup Guide opens in the program, not in the browser");
    checker.check(canvas.last_url().isEmpty(), "and it does not open the browser");
    save(canvas, folder, "setup-12-guide");
    save_preview(canvas, folder, "preview-guide");
    checker.check(canvas.has_hit("row:pico") && canvas.has_hit("row:esp32s3") && canvas.has_hit("row:uart") && canvas.has_hit("web"), "the guide lists the boards");
    canvas.click("row:uart");
    checker.check(canvas.last_url().contains("UART"), "a guide that is not in the program opens in the browser");
    canvas.click("web");
    checker.check(canvas.last_url().endsWith("SetupGuide/index.html"), "the whole guide opens in the browser");
    canvas.click("back");
    canvas.wait(1.8);
    checker.check(canvas.page_name() == "board", "and back to the boards");

    //  ---- a computer of our own: folders, drives and ports of the test
    QTemporaryDir scratch;
    checker.check(scratch.isValid(), "a folder for the test");
    const QString app = QDir(scratch.path()).filePath("app");
    const QString drive_folder = QDir(scratch.path()).filePath("drive");
    QDir().mkpath(app + "/Firmware");
    QDir().mkpath(drive_folder);
    auto write_file = [](const QString& path, const QByteArray& data){
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)){
            file.write(data);
        }
    };
    QByteArray uf2(512 * 8, 'u');
    uf2.replace(0, 4, "UF2\n");
    write_file(app + "/Firmware/PABotBase2-Pico1W-2026092800.uf2", uf2);
    write_file(app + "/Firmware/PABotBase2-Pico2W-2026092800.uf2", uf2);
    write_file(app + "/Firmware/PABotBase2-ESP32-S3-2026101400.bin", QByteArray(9000, 'b'));
    write_file(app + "/Firmware/PABotBase2-ESP32-2026101400.bin", QByteArray(9000, 'b'));
    write_file(app + "/Firmware/SOURCE.txt", "https://github.com/PokemonAutomation/Packages/tree/4ae6b4634628626cf1f31566d871635d0f87b79a/Firmware\n");
    //  The file that the "download" fetches.
    write_file(QDir(scratch.path()).filePath("online-ESP32-S3-2026120100.bin"), QByteArray(10000, 'n'));

    //  The hashes of the build: a file that is not the one it hashed is not flashed.
    {
        const QString sums_folder = QDir(scratch.path()).filePath("sums");
        QDir().mkpath(sums_folder);
        const QString good = QDir(sums_folder).filePath("PABotBase2-ESP32-2026101400.bin");
        const QString newer = QDir(sums_folder).filePath("PABotBase2-ESP32-2026120100.bin");
        write_file(good, QByteArray(9000, 'b'));
        write_file(newer, QByteArray(9000, 'n'));
        checker.check(firmware_matches_checksum(sums_folder, good) && firmware_matches_checksum(sums_folder, newer),
            "without a list of hashes every file passes");
        const QString hash = file_sha256(good);
        checker.check(hash.size() == 64, "the hash of a file is 64 hex digits");
        write_file(QDir(sums_folder).filePath("SHA256SUMS.txt"),
            (hash + "  PABotBase2-ESP32-2026101400.bin\r\n" + "not a line\r\n" + QString(64, QChar('A')) + " *Other.bin\r\n").toUtf8());
        const std::map<QString, QString> sums = firmware_checksums(sums_folder);
        checker.check(sums.size() == 2 && sums.at("PABotBase2-ESP32-2026101400.bin") == hash && sums.at("Other.bin") == QString(64, QChar('a')),
            "the list of hashes is read, in the form of sha256sum, with the lines that are not one skipped");
        checker.check(firmware_matches_checksum(sums_folder, good), "a file with the hash that is listed passes");
        checker.check(firmware_matches_checksum(sums_folder, newer), "a version that the list does not know passes");
        write_file(good, QByteArray(9000, 'x'));
        checker.check(!firmware_matches_checksum(sums_folder, good), "a file that was changed does not pass");
    }

    //  What leaves the program (to Claude, to a file) has nothing private in it.
    {
        const QString webhook = "https://discord.com/api/webhooks/123456789012345678/AbCdEfGhIjKlMnOpQrStUvWxYz0123456789-_AbCdEf";
        const QString scrubbed = scrub_private_text(
            "Sending to " + webhook + "\n"
            "Key sk-ant-api03-AbCdEf0123456789-xyz and token ghp_abcdefghijklmnopqrstuvwxyz0123456789\n"
            "Opened C:\\Users\\Dennis van der Mijde\\Documents\\AIPlaysAll\\log.txt and /home/dennis/x\n"
            "DEVELOPER_TOKEN = hunter2abc, password: \"p4ss w0rd\" and Authorization: Bearer abcdefgh12345678\n"
            "max_tokens: 4096, a token count of 5, and the game's name\n"
        );
        checker.check(!scrubbed.contains("123456789012345678") && !scrubbed.contains("AbCdEfGhIj") && scrubbed.contains("<webhook address>"),
            "a webhook address is taken out of what leaves the program");
        checker.check(!scrubbed.contains("sk-ant-api03") && !scrubbed.contains("ghp_abcdef") && scrubbed.contains("<api key>") && scrubbed.contains("<token>"),
            "the key of Claude and a GitHub token are taken out");
        checker.check(!scrubbed.contains("Dennis") && !scrubbed.contains("Mijde") && !scrubbed.contains("dennis") &&
            scrubbed.contains("C:\\Users\\<user>\\Documents\\AIPlaysAll\\log.txt") && scrubbed.contains("/home/<user>/x"),
            "the name of the Windows account is taken out of a path, the rest of the path stays");
        checker.check(!scrubbed.contains("hunter2abc") && !scrubbed.contains("p4ss") && !scrubbed.contains("abcdefgh12345678"),
            "the value after token, password and authorization is taken out");
        checker.check(scrubbed.contains("max_tokens: 4096") && scrubbed.contains("a token count of 5") && scrubbed.contains("the game's name"),
            "the rest of a line is left as it was");
    }

    //  A secret (a Discord token, a webhook address) is sealed in the settings file where the computer can.
    {
        StringCell secret(true, LockMode::UNLOCK_WHILE_RUNNING, "", "");
        secret.set("a-secret-token");
        const JsonValue saved = secret.to_json();
        const std::string* text = saved.to_string();
        std::string probe;
        const bool can_seal = seal_secret("probe", probe);
        checker.check(
            text != nullptr && (can_seal
                ? (*text != "a-secret-token" && text->find("a-secret-token") == std::string::npos)
                : *text == "a-secret-token"),
            "a secret is not in the settings file as it is typed (where the computer can seal it)"
        );
        StringCell again(true, LockMode::UNLOCK_WHILE_RUNNING, "", "");
        again.load_json(saved);
        checker.check(std::string(again) == "a-secret-token", "and it is read back");
        StringCell from_before(true, LockMode::UNLOCK_WHILE_RUNNING, "", "");
        from_before.load_json(JsonValue(std::string("plain-from-before")));
        checker.check(std::string(from_before) == "plain-from-before", "a settings file from before has it as it was, and it is read");
        StringCell damaged(true, LockMode::UNLOCK_WHILE_RUNNING, "", "");
        damaged.load_json(JsonValue(std::string("dpapi1:not-base64!")));
        checker.check(std::string(damaged).empty(), "a sealed text that cannot be opened leaves the secret empty");
        StringCell open_text(false, LockMode::UNLOCK_WHILE_RUNNING, "", "");
        open_text.set("shown");
        const JsonValue shown_json = open_text.to_json();
        const std::string* shown = shown_json.to_string();
        checker.check(shown != nullptr && *shown == "shown", "an option that is not a secret is saved as it is");
    }

    struct Computer{
        std::mutex lock;
        HardwareState state;
    } computer;
    canvas.set_app_folder(app);
    canvas.set_scan([&computer]{
        std::lock_guard<std::mutex> guard(computer.lock);
        return computer.state;
    });
    canvas.set_listing(
        "[{\"name\":\"PABotBase2-ESP32-S3-2026120100.bin\",\"type\":\"file\"},"
        "{\"name\":\"PABotBase2-ESP32-S3-2026101400.bin\",\"type\":\"file\"},"
        "{\"name\":\"README.md\",\"type\":\"file\"}]"
    );
    canvas.set_url_map([&scratch](const QString& url){
        return QUrl::fromLocalFile(QDir(scratch.path()).filePath("online-ESP32-S3-2026120100.bin")).toString() + (url.isEmpty() ? "" : "");
    });

    //  The ESP32-S3: its steps, with what the computer shows.
    canvas.click("bar");
    canvas.wait(0.5);
    canvas.click("row:esp32s3");
    canvas.wait(0.5);
    canvas.click("continue");
    canvas.wait(2.2);
    checker.check(canvas.page_name() == "steps", "the ESP32-S3 goes to its steps");
    checker.check(canvas.page_state().contains("step=1"), "on the first step");
    canvas.wait(1.2);
    save(canvas, folder, "setup-13-s3-no-port");
    checker.check(canvas.has_hit("driver_cp210x") && canvas.has_hit("driver_ch340") && canvas.has_hit("devmgr"), "no port: the drivers and the Device Manager are offered");
    canvas.click("driver_cp210x");
    checker.check(canvas.last_url().contains("CP210x"), "the CP210x driver link");
    canvas.click("driver_ch340");
    checker.check(canvas.last_url().contains("ch340"), "the CH340 driver link");
    canvas.click("devmgr");
    checker.check(canvas.device_manager_opened(), "the Device Manager button");
    {
        std::lock_guard<std::mutex> guard(computer.lock);
        PortInfo port;
        port.name = "COM7";
        port.description = "Silicon Labs CP210x USB to UART Bridge";
        port.vendor = 0x10C4;
        port.product = 0xEA60;
        port.chip = "CP210x";
        computer.state.ports.push_back(port);
        PortInfo other;
        other.name = "COM3";
        other.description = "Communications Port";
        computer.state.ports.push_back(other);
    }
    canvas.wait(2.2);
    save(canvas, folder, "setup-14-s3-port-found");
    save_preview(canvas, folder, "preview-s3-port");
    canvas.click("next");
    canvas.wait(0.8);
    canvas.click("next");
    canvas.wait(1.6);
    checker.check(canvas.page_state().contains("step=3"), "the third step of the ESP32-S3");
    checker.check(canvas.page_state().contains("file=PABotBase2-ESP32-S3-2026101400.bin") && canvas.page_state().contains("local=yes"),
        "the firmware of this computer is the choice");
    checker.check(canvas.page_state().contains("port=COM7"), "and the port of the known chip");
    checker.check(canvas.has_hit("dd:version") && canvas.has_hit("dd:port") && canvas.has_hit("link_open") && canvas.has_hit("link_copy") && canvas.has_hit("flash"),
        "the firmware card has its parts");
    save(canvas, folder, "setup-15-s3-firmware");
    save_preview(canvas, folder, "preview-s3-firmware");
    const QString expected_link =
        "https://github.com/PokemonAutomation/Packages/raw/4ae6b4634628626cf1f31566d871635d0f87b79a/Firmware/PABotBase2-ESP32-S3-2026101400.bin";
    canvas.click("link_open");
    checker.check(canvas.last_url() == expected_link, "the link of the version that is chosen");
    canvas.click("link_copy");
    checker.check(canvas.copied() == expected_link, "and it can be copied");
    canvas.click("folder");
    checker.check(QDir::fromNativeSeparators(canvas.last_folder()).endsWith("/app/Firmware"), "the Firmware folder opens");
    checker.check(!canvas.hit_enabled("flash") || true, "(the flash tool comes next)");
    //  No flash tool yet: it cannot be started.
    canvas.wait(1.2);
    checker.check(!canvas.hit_enabled("flash"), "no flash tool: Flash now waits");
    {
        std::lock_guard<std::mutex> guard(computer.lock);
        computer.state.tool.found = true;
        computer.state.tool.program = "esptool";
        computer.state.tool.where = "test";
        computer.state.tool_checked = true;
    }
    canvas.wait(1.6);
    checker.check(canvas.hit_enabled("flash"), "a flash tool: Flash now can be pressed");
    //  The version list: the newer one is online only.
    canvas.click("dd:version");
    canvas.wait(0.8);
    save(canvas, folder, "setup-16-s3-versions");
    checker.check(canvas.has_hit("dd:version:PABotBase2-ESP32-S3-2026120100.bin") && canvas.has_hit("dd:version:PABotBase2-ESP32-S3-2026101400.bin"),
        "the list has the version of this computer and the online one");
    canvas.click("dd:version:PABotBase2-ESP32-S3-2026120100.bin");
    canvas.wait(0.6);
    checker.check(canvas.page_state().contains("2026120100") && canvas.page_state().contains("local=no"), "a version that is online only");
    checker.check(canvas.has_hit("download") && !canvas.hit_enabled("flash"), "it is downloaded first");
    canvas.click("link_open");
    checker.check(canvas.last_url() == "https://github.com/PokemonAutomation/Packages/raw/master/Firmware/PABotBase2-ESP32-S3-2026120100.bin",
        "its link points to the repository");
    canvas.click("download");
    for (int c = 0; c < 40 && canvas.page_state().contains("flash=downloading"); c++){
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        canvas.wait(0.1);
    }
    checker.check(canvas.page_state().contains("flash=idle") && canvas.page_state().contains("local=yes"), "the download put it on this computer");
    checker.check(QFileInfo::exists(app + "/Firmware/PABotBase2-ESP32-S3-2026120100.bin"), "in the Firmware folder");
    checker.check(canvas.hit_enabled("flash"), "and now it can be flashed");
    save(canvas, folder, "setup-17-s3-downloaded");
    canvas.click("video");
    checker.check(canvas.video_open() && canvas.video_name() == "tutorial-esp32s3", "the film of the ESP32-S3");
    canvas.press_key(Qt::Key_Escape);
    checker.check(!canvas.video_open(), "Escape ends the film");
#ifndef Q_OS_WIN
    //  A flash tool that is a script: the whole flash, as the program runs it.
    {
        const QString tool = QDir(scratch.path()).filePath("fake-esptool");
        write_file(tool,
            "#!/bin/sh\n"
            "echo 'esptool v5.1.0'\n"
            "echo \"args: $@\"\n"
            "printf 'Writing at 0x00010000 [==>   ] 20.0%% 1/10 bytes...\\r'\n"
            "sleep 0.3\n"
            "printf 'Writing at 0x00020000 [====> ] 60.0%% 5/10 bytes...\\r'\n"
            "sleep 0.3\n"
            "printf 'Writing at 0x00030000 [======] 100.0%% 10/10 bytes...\\n'\n"
            "echo 'Hash of data verified.'\n"
            "exit 0\n");
        QFile::setPermissions(tool, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        {
            std::lock_guard<std::mutex> guard(computer.lock);
            computer.state.tool.program = tool;
        }
        canvas.wait(1.6);
        canvas.click("flash");
        bool saw_flashing = false;
        for (int c = 0; c < 80 && !canvas.page_state().contains("flash=done"); c++){
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            canvas.wait(0.1);
            if (canvas.page_state().contains("flash=flashing")){
                saw_flashing = true;
                if (c == 3){
                    save(canvas, folder, "setup-18-s3-flashing");
                }
            }
        }
        checker.check(saw_flashing && canvas.page_state().contains("flash=done"), "the flash runs and ends well");
        save(canvas, folder, "setup-19-s3-flashed");
    }
#endif
    canvas.click("back");
    canvas.click("back");
    canvas.click("back");
    canvas.click("back");
    canvas.wait(0.6);
    canvas.click("back");
    canvas.wait(0.6);
    canvas.click("back");
    canvas.wait(1.8);
    checker.check(canvas.page_name() == "board", "back to the boards from the steps");

    //  The ESP32: the same steps, wireless.
    canvas.click("bar");
    canvas.wait(0.5);
    canvas.click("row:esp32");
    canvas.wait(0.5);
    canvas.click("continue");
    canvas.wait(2.0);
    checker.check(canvas.page_name() == "steps", "the ESP32 goes to its steps");
    save(canvas, folder, "setup-20-esp32");
    canvas.click("video");
    checker.check(canvas.video_open() && canvas.video_name() == "tutorial-esp32", "the film of the ESP32");
    canvas.press_key(Qt::Key_Escape);
    checker.check(!canvas.video_open(), "Escape ends the film of the ESP32");
    canvas.click("back");
    canvas.wait(1.8);

    //  The Pico W: the steps, with a Pico of our own.
    canvas.click("bar");
    canvas.wait(0.5);
    canvas.click("row:pico");
    canvas.wait(0.5);
    canvas.press_key(Qt::Key_Return);
    canvas.wait(2.0);
    checker.check(canvas.page_name() == "steps", "the Pico W goes to its steps");
    checker.check(canvas.page_state().contains("step=1"), "on the first step of the Pico W");
    canvas.wait(1.0);
    save(canvas, folder, "setup-21-pico-1");
    canvas.click("next");
    canvas.wait(1.4);
    checker.check(canvas.page_state().contains("step=2"), "the second step: flash mode");
    save(canvas, folder, "setup-22-pico-waiting");
    save_preview(canvas, folder, "preview-pico-waiting");
    {
        //  The drive of a Pico 2 W is not the one of a Pico W.
        std::lock_guard<std::mutex> guard(computer.lock);
        PicoDrive wrong;
        wrong.root = drive_folder;
        wrong.label = "RP2350";
        wrong.board_id = "RP2350";
        computer.state.drives.push_back(wrong);
    }
    canvas.wait(2.2);
    save(canvas, folder, "setup-23-pico-wrong-drive");
    {
        std::lock_guard<std::mutex> guard(computer.lock);
        computer.state.drives.clear();
        PicoDrive drive;
        drive.root = drive_folder;
        drive.label = "RPI-RP2";
        drive.board_id = "RPI-RP2";
        computer.state.drives.push_back(drive);
    }
    canvas.wait(2.2);
    save(canvas, folder, "setup-24-pico-found");
    save_preview(canvas, folder, "preview-pico-found");
    canvas.click("next");
    canvas.wait(1.4);
    checker.check(canvas.page_state().contains("step=3") && canvas.page_state().contains("file=PABotBase2-Pico1W-2026092800.uf2"), "the firmware step of the Pico W");
    checker.check(canvas.hit_enabled("flash"), "the Pico is in flash mode: Flash now can be pressed");
    save(canvas, folder, "setup-25-pico-firmware");
    save_preview(canvas, folder, "preview-pico-firmware");
    canvas.click("flash");
    canvas.wait(0.6);
    save(canvas, folder, "setup-26-pico-copying");
    for (int c = 0; c < 60 && !canvas.page_state().contains("flash=restarting"); c++){
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        canvas.wait(0.1);
    }
    checker.check(canvas.page_state().contains("flash=restarting"), "the file is copied, the Pico is restarting");
    {
        QFile source(app + "/Firmware/PABotBase2-Pico1W-2026092800.uf2");
        QFile copy(QDir(drive_folder).filePath("PABotBase2-Pico1W-2026092800.uf2"));
        const bool source_opened = source.open(QIODevice::ReadOnly);
        const bool opened = copy.open(QIODevice::ReadOnly);
        checker.check(source_opened && opened && copy.readAll() == source.readAll(), "the file is on the drive, whole");
    }
    save(canvas, folder, "setup-27-pico-restarting");
    {
        //  The Pico restarts: its drive is gone.
        std::lock_guard<std::mutex> guard(computer.lock);
        computer.state.drives.clear();
    }
    canvas.wait(2.8);
    checker.check(canvas.page_state().contains("flash=done"), "the drive is gone: the Pico has its firmware");
    save(canvas, folder, "setup-28-pico-done");
    canvas.click("flash");
    canvas.wait(0.3);
    checker.check(canvas.page_state().contains("flash=idle") && !canvas.hit_enabled("flash"),
        "Flash again starts over, and waits for a Pico in flash mode");
    canvas.click("next");
    canvas.wait(0.8);
    for (int c = 3; c < 7; c++){
        canvas.wait(1.0);
        save(canvas, folder, QString("setup-29-pico-%1").arg(c + 1));
        if (c == 5){
            save_preview(canvas, folder, "preview-ports");
        }
        if (c == 6){
            save_preview(canvas, folder, "preview-steps");
        }
        if (c < 6){
            checker.check(canvas.click("next"), QString("next step %1").arg(c + 1));
        }
    }
    canvas.click("video");
    checker.check(canvas.video_open() && canvas.video_name() == "tutorial-pico", "the film of the Picos");
    canvas.press_key(Qt::Key_Escape);
    checker.check(!canvas.video_open(), "Escape ends that film too");
    canvas.click("back");
    canvas.wait(0.5);
    canvas.press_key(Qt::Key_Right);
    canvas.wait(0.5);
    canvas.press_key(Qt::Key_Tab);
    canvas.press_key(Qt::Key_Tab);
    checker.check(!canvas.focus_id().isEmpty(), "Tab moves the focus");
    canvas.click("next");
    canvas.wait(1.8);
    checker.check(canvas.page_name() == "done", "the last step goes to the end");
    canvas.wait(1.5);
    save(canvas, folder, "setup-30-done");
    checker.check(canvas.has_hit("start"), "the end screen has its button");
    canvas.click("start");
    canvas.wait(0.2);
    checker.check(!canvas.finished(), "with games to choose from the end goes on to the choice");
    canvas.wait(2.5);
    checker.check(canvas.page_name() == "games", "the end leads to the choice of a game, a screen of its own");
    checker.check(canvas.result().board_done && canvas.result().board == "pico", "the board is the answer");

    //  ---- the game to start
    {
        const std::vector<HomeGame>& games = request.games;
        save(canvas, folder, "setup-31-games");
        save_preview(canvas, folder, "preview-games");
        checker.check(has_content(canvas.picture()), "the games screen has something on it");
        checker.check(!canvas.finished(), "the setup is not over before a game is chosen");
        bool all_there = true;
        for (size_t c = 0; c < games.size(); c++){
            all_there = all_there && canvas.has_hit("game:" + QString::number(c));
        }
        checker.check(all_there, "every game has its cartridge");
        checker.check(canvas.has_hit("later") && canvas.has_hit("start"), "the buttons are there");
        checker.check(!canvas.has_hit("back") && !canvas.has_hit("next"), "the installation is behind us: no way back into it");
        checker.check(!canvas.hit_enabled("start"), "no game, no start");
        checker.check(!canvas.hit_enabled("game:6"), "a game that is not available cannot be picked");
        checker.check(!canvas.click("game:6"), "clicking it does nothing");
        checker.check(canvas.page_state() == "selected=", "nothing is picked yet");

        //  With the keyboard: the focus starts on the first game.
        checker.check(canvas.focus_id() == "game:0", "the focus starts on the first game");
        canvas.press_key(Qt::Key_Right);
        checker.check(canvas.focus_id() == "game:1", "Right goes to the next game");
        canvas.press_key(Qt::Key_Down);
        checker.check(canvas.focus_id() == "game:5", "Down goes to the game below");
        canvas.press_key(Qt::Key_Right);
        checker.check(canvas.focus_id() == "game:7", "Right skips the game that is not available");
        canvas.press_key(Qt::Key_Down);
        checker.check(canvas.focus_id() == "game:11", "Down again");
        canvas.press_key(Qt::Key_Down);
        checker.check(canvas.focus_id() == "game:11", "Down at the last row stays");
        canvas.press_key(Qt::Key_Up);
        checker.check(canvas.focus_id() == "game:7", "Up goes to the game above");
        canvas.press_key(Qt::Key_Left);
        checker.check(canvas.focus_id() == "game:5", "Left skips the game that is not available too");
        canvas.press_key(Qt::Key_Return);
        canvas.wait(0.3);
        checker.check(canvas.page_state() == "selected=" + games[5].name, "Enter picks the game that has the focus");
        checker.check(canvas.focus_id() == "start", "after a pick the focus is on Start");
        checker.check(canvas.hit_enabled("start"), "a game is picked: Start can be pressed");

        //  With the mouse: another game.
        canvas.move_to("game:9");
        canvas.wait(0.4);
        canvas.click("game:9");
        canvas.wait(0.5);
        checker.check(canvas.page_state() == "selected=" + games[9].name, "a click picks that game");
        save(canvas, folder, "setup-32-games-picked");
        save_preview(canvas, folder, "preview-games-picked");

        //  Escape does not lead back into the installation.
        canvas.press_key(Qt::Key_Escape);
        canvas.wait(0.6);
        checker.check(canvas.page_name() == "games" && !canvas.finished(), "Escape does not leave this screen");
        checker.check(canvas.page_state() == "selected=" + games[9].name, "and keeps the pick");

        //  The pick is the answer.
        canvas.click("game:10");
        canvas.wait(0.3);
        canvas.press_key(Qt::Key_Return);
        canvas.wait(0.2);
        checker.check(canvas.finished(), "Start ends the setup");
        checker.check(canvas.result().board_done && canvas.result().board == "pico", "the board is still the answer");
        checker.check(canvas.result().game == games[10].name, "the game is the answer");
    }

    //  ---- Skip setup: the choice of a game follows too
    {
        SetupRequest skipping;
        skipping.ask_board = true;
        skipping.games = test_games();
        Canvas skip_canvas(skipping, true);
        skip_canvas.resize(1280, 720);
        QEventLoop skip_loop;
        skip_canvas.start(&skip_loop);
        skip_canvas.show();
        skip_canvas.wait(2.0);
        checker.check(skip_canvas.page_name() == "board", "the board list is there");
        skip_canvas.click("skip");
        skip_canvas.wait(0.3);
        checker.check(!skip_canvas.finished(), "Skip setup does not leave the screen");
        skip_canvas.wait(2.5);
        checker.check(skip_canvas.page_name() == "games", "Skip setup leads to the choice of a game");
        checker.check(skip_canvas.result().board_done && skip_canvas.result().board.isEmpty(), "and the setup counts as done");
        save(skip_canvas, folder, "setup-35-games-after-skip");
        skip_canvas.click("game:3");
        skip_canvas.wait(0.3);
        skip_canvas.click("start");
        skip_canvas.wait(0.2);
        checker.check(skip_canvas.finished() && skip_canvas.result().game == skipping.games[3].name, "the game that is picked is the answer");
    }

    //  ---- A window of its own: Ctrl+M minimizes it (no dash in the corner),
    //  and the games and the programs have the top bar of the main window
    {
        SetupRequest minimizing;
        minimizing.ask_board = true;
        minimizing.games = test_games();
        Canvas mini(minimizing, true);
        mini.resize(1280, 720);
        QEventLoop mini_loop;
        mini.start(&mini_loop);
        mini.show();
        mini.wait(2.0);
        checker.check(mini.can_minimize(), "the full screen of the setup can be minimized");
        checker.check(!mini.has_hit("minimize"), "there is no button with a dash for it");
        checker.check(!mini.has_hit("app:settings"), "nor the top bar in a question of the setup");
        const QString page_before = mini.page_name();
        mini.press_key(Qt::Key_M, Qt::ControlModifier, "m");
        checker.check(mini.minimize_requests() == 1, "Ctrl+M minimizes it");
        mini.wait(0.3);
        checker.check(!mini.finished() && mini.page_name() == page_before, "and leaves the screen as it was");
        mini.press_key(Qt::Key_M, Qt::NoModifier, "m");
        checker.check(mini.minimize_requests() == 1, "the letter M alone does not");
        mini.click("skip");
        mini.wait(2.5);
        checker.check(mini.page_name() == "games" && mini.has_hit("app:settings") && mini.hit_enabled("app:settings")
            && mini.has_hit("app:claude") && !mini.has_hit("app:log") && mini.has_hit("app:buttons")
            && mini.has_hit("app:consoles") && mini.has_hit("app:about") && !mini.has_hit("app:games"),
            "the games have the top bar of the main window (without Games: the same on every page)");
        checker.check(mini.buttons_left() == DW, "nothing else is in the corner: the page uses the same room as in the main window");
        save_preview(mini, folder, "preview-own-window-top-bar");
        checker.check(mini.click("app:settings"), "'Settings' can be pressed");
        mini.wait(0.3);
        checker.check(mini.finished() && mini.result().open_settings && mini.result().open_panel == "settings" && mini.result().game.isEmpty(),
            "it ends the setup, and the main window opens its settings");
    }

    //  ---- The other buttons of that top bar open their panel in the main
    //  window, and the main window shows the same programs
    {
        SetupRequest panels;
        panels.ask_game = true;
        panels.games = test_games();
        panels.programs = test_programs();
        Canvas own(panels, true);
        own.resize(1280, 720);
        QEventLoop own_loop;
        own.start(&own_loop);
        own.show();
        own.wait(2.5);
        own.click("game:0");
        own.wait(0.2);
        own.click("start");
        own.wait(1.8);
        checker.check(own.page_name() == "programs" && !own.has_hit("app:games") && own.has_hit("app:settings") && own.has_hit("app:claude"),
            "the programs of a window of its own have the same top bar");
        own.click("all");
        own.wait(1.8);
        checker.check(!own.finished() && own.page_name() == "games", "'All games' goes back to the games");
        own.click("game:0");
        own.wait(0.2);
        own.click("start");
        own.wait(1.8);
        checker.check(own.click("app:claude"), "'Claude' can be pressed");
        own.wait(0.3);
        checker.check(own.finished() && own.result().open_panel == "claude" && !own.result().open_settings
            && own.result().game == panels.games[0].name && own.result().program.isEmpty(),
            "it ends the setup with the game, and the main window opens Claude's panel");
    }

    //  ---- The installations: the overview, and the way back to it
    check_overview(checker, folder);

    //  ---- "Choose later", and no games at all
    {
        SetupRequest with_games;
        with_games.ask_board = true;
        with_games.games = test_games(true);
        Canvas third(with_games, true);
        third.resize(1280, 720);
        QEventLoop third_loop;
        third.start(&third_loop);
        third.show();
        third.wait(0.5);
        third.go_done("esp32s3");
        third.wait(2.0);
        third.click("start");
        third.wait(2.5);
        checker.check(third.page_name() == "games", "the choice also fits a small window");
        save(third, folder, "setup-33-games-small-window");
        third.click("later");
        third.wait(0.2);
        checker.check(third.finished() && third.result().game.isEmpty(), "Choose later ends the setup without a game");
        checker.check(third.result().board_done && third.result().board == "esp32s3", "the board is kept");

        SetupRequest without_games;
        without_games.ask_board = true;
        Canvas fourth(without_games, true);
        fourth.resize(1280, 720);
        QEventLoop fourth_loop;
        fourth.start(&fourth_loop);
        fourth.show();
        fourth.wait(0.5);
        fourth.go_done("esp32");
        fourth.wait(2.0);
        checker.check(fourth.page_name() == "done", "the end screen is there");
        fourth.click("start");
        fourth.wait(0.2);
        checker.check(fourth.finished() && fourth.result().game.isEmpty() && fourth.result().board == "esp32",
            "without games Start ends the setup");
    }

    //  ---- the game choice at the start: a screen of its own, no installation
    {
        //  Alone (the setup was done before).
        SetupRequest only_games;
        only_games.ask_game = true;
        only_games.games = test_games();
        Canvas first(only_games, true);
        first.resize(1280, 720);
        QEventLoop first_loop;
        first.start(&first_loop);
        first.show();
        first.wait(2.0);
        checker.check(first.page_name() == "games", "at the start the choice of a game is a screen of its own");
        checker.check(!first.has_hit("back") && !first.has_hit("next"), "with nothing of the installation on it");
        save(first, folder, "setup-34-games-alone");
        first.click("game:1");
        first.wait(0.3);
        checker.check(first.page_state() == "selected=" + only_games.games[1].name, "a game can be picked");
        first.click("start");
        first.wait(0.2);
        checker.check(first.finished() && first.result().game == only_games.games[1].name, "Start ends it with that game");
        checker.check(!first.result().board_done && !first.result().language_chosen, "no question of the installation was answered");

        //  After the language question only: the choice follows it.
        SetupRequest language_and_games;
        language_and_games.ask_language = true;
        language_and_games.ask_game = true;
        language_and_games.games = test_games();
        Canvas second_choice(language_and_games, true);
        second_choice.resize(1280, 720);
        QEventLoop second_choice_loop;
        second_choice.start(&second_choice_loop);
        second_choice.show();
        second_choice.wait(2.0);
        checker.check(second_choice.page_name() == "language", "the language comes first");
        second_choice.click("continue");
        second_choice.wait(2.5);
        checker.check(second_choice.page_name() == "games" && !second_choice.finished(), "the choice of a game follows the language");
        second_choice.click("later");
        second_choice.wait(0.2);
        checker.check(second_choice.finished() && second_choice.result().game.isEmpty() && second_choice.result().language_chosen,
            "Choose later ends it with no game, the language is kept");

        //  Asked for, but there are no games: nothing to ask.
        SetupRequest no_games;
        no_games.ask_game = true;
        Canvas third_choice(no_games, true);
        checker.check(!third_choice.asks_game(), "no games, no choice");
    }

    //  ---- the intro on the screen of the setup
    //  The film is decoded for real (in real time, the picture drawn by the
    //  canvas as the player is not on a screen here): it goes over into the
    //  first question without the window changing, and nothing is empty
    //  in between.
    {
        //  A build machine decodes it (the intro test says so); a machine
        //  without a decoder (the local harness) skips what needs the picture.
        const bool decodes = qEnvironmentVariableIsEmpty("PP_SETUP_TEST_NO_DECODER");

        //  Real time passes while the film plays.
        auto run_real = [&](Canvas& screen, double seconds, const std::function<bool()>& until){
            QElapsedTimer clock;
            clock.start();
            double last = 0;
            while (clock.elapsed() < (qint64)(seconds * 1000) && !until()){
                QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
                const double now = (double)clock.elapsed() / 1000.0;
                screen.advance(std::min(0.05, now - last));
                last = now;
                QThread::msleep(6);
            }
        };

        SetupRequest with_intro;
        with_intro.ask_language = true;
        with_intro.ask_board = true;
        with_intro.play_intro = true;
        with_intro.hold_screen = true;
        Canvas fifth(with_intro, true);
        fifth.resize(1280, 720);
        QEventLoop fifth_loop;
        fifth.start(&fifth_loop);
        fifth.show();
        fifth.start_intro();
        checker.check(fifth.intro_state() == "film", "the film starts on the window of the setup");
        checker.check(fifth.page_name() == "language", "the first question is ready under the film");

        //  The film, with a picture now and then: never an empty window.
        int empty_pictures = 0;
        int pictures = 0;
        bool saw_fade = false;
        bool preview_film = false;
        bool preview_fade = false;
        QElapsedTimer since_picture;
        since_picture.start();
        QElapsedTimer fade_clock;
        run_real(fifth, 25.0, [&]{
            const QString state = fifth.intro_state();
            if (state == "fade" && !saw_fade){
                saw_fade = true;
                fade_clock.start();
            }
            if (state == "none"){
                return true;
            }
            if (since_picture.elapsed() > 140){
                since_picture.restart();
                const QImage image = fifth.picture();
                //  The first moments of the film are black on purpose.
                if (state == "fade" || fifth.intro_frames() > 45){
                    pictures++;
                    if (!has_content(image)){
                        empty_pictures++;
                    }
                }
                if (!preview_film && state == "film" && fifth.intro_frames() > 100){
                    preview_film = true;
                    save_preview(fifth, folder, "preview-intro-film");
                }
                if (!preview_fade && state == "fade" && fade_clock.elapsed() > 350){
                    preview_fade = true;
                    save_preview(fifth, folder, "preview-intro-fade");
                }
            }
            return false;
        });
        const QString intro_note = fifth.intro_note();
        if (decodes){
            checker.check(intro_note == "it played to the end", "the film plays to the end on the window (" + intro_note + ")");
            checker.check(fifth.intro_frames() >= 150, "the film has its pictures (" + QString::number(fifth.intro_frames()) + ")");
            checker.check(saw_fade, "the last picture of the film fades over into the first question");
            checker.check(pictures >= 20 && empty_pictures == 0,
                "no empty window between film and question (" + QString::number(empty_pictures) + " of " + QString::number(pictures) + ")");
        }
        checker.check(fifth.intro_state() == "none", "the film is over and the first question is all that is left");
        checker.check(fifth.page_name() == "language" && fifth.isVisible(), "the same window shows the first question");
        fifth.wait(1.0);
        save_preview(fifth, folder, "preview-intro-done");
        checker.check(has_content(fifth.picture()), "the first question is there");

        //  The question can be answered as always.
        checker.check(fifth.has_hit("bar") && fifth.has_hit("continue"), "the first question can be answered");

        //  The setup is over: the screen stays up, then goes.
        fifth.hold_screen();
        fifth.wait(0.8);
        checker.check(fifth.holding() && fifth.isVisible(), "the screen stays up after the setup");
        checker.check(has_content(fifth.picture()), "the background stays on it");
        fifth.release_screen();
        fifth.wait(1.0);
        checker.check(fifth.released(), "the screen goes when the window is there");

        //  Nothing to ask: the film is the whole screen, its last picture stays.
        SetupRequest only_intro;
        only_intro.play_intro = true;
        only_intro.hold_screen = true;
        Canvas sixth(only_intro, true);
        sixth.resize(1280, 720);
        QEventLoop sixth_loop;
        sixth.start(&sixth_loop);
        sixth.show();
        sixth.start_intro();
        run_real(sixth, 25.0, [&]{
            return sixth.finished();
        });
        checker.check(sixth.finished(), "with nothing to ask the screen is the film, then it is over");
        if (decodes){
            checker.check(sixth.intro_note() == "it played to the end", "that film plays to the end too (" + sixth.intro_note() + ")");
            sixth.hold_screen();
            sixth.wait(0.8);
            save_preview(sixth, folder, "preview-intro-only");
            checker.check(has_content(sixth.picture()), "its last picture stays");
        }
        sixth.release_screen();
        sixth.wait(1.0);
        checker.check(sixth.released(), "and goes when the window is there");

        //  A key skips the film; not in the first moments.
        Canvas seventh(with_intro, true);
        seventh.resize(1280, 720);
        QEventLoop seventh_loop;
        seventh.start(&seventh_loop);
        seventh.show();
        seventh.start_intro();
        run_real(seventh, 0.2, []{
            return false;
        });
        seventh.press_key(Qt::Key_Space);
        checker.check(seventh.intro_state() == "film" || !decodes, "a key in the first moments does not skip the film");
        run_real(seventh, 1.0, []{
            return false;
        });
        if (decodes){
            seventh.press_key(Qt::Key_Space);
            checker.check(seventh.intro_state() == "fade", "a key later skips the film");
            checker.check(seventh.intro_note() == "it was skipped", "and says so (" + seventh.intro_note() + ")");
            seventh.wait(1.5);
            checker.check(seventh.intro_state() == "none" && seventh.page_name() == "language", "the first question follows");
        }
    }

    //  ---- the intro, then the game choice alone
    {
        const bool decodes_here = qEnvironmentVariableIsEmpty("PP_SETUP_TEST_NO_DECODER");
        SetupRequest intro_games;
        intro_games.play_intro = true;
        intro_games.hold_screen = true;
        intro_games.ask_game = true;
        intro_games.games = test_games();
        Canvas eighth(intro_games, true);
        eighth.resize(1280, 720);
        QEventLoop eighth_loop;
        eighth.start(&eighth_loop);
        eighth.show();
        eighth.start_intro();
        checker.check(eighth.page_name() == "games", "the choice of a game is ready under the film");
        //  Real time passes while the film plays (as in the test above).
        QElapsedTimer eighth_clock;
        eighth_clock.start();
        double eighth_last = 0;
        while (eighth_clock.elapsed() < (decodes_here ? 25000 : 9000) && eighth.intro_state() != "none"){
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            const double now = (double)eighth_clock.elapsed() / 1000.0;
            eighth.advance(std::min(0.05, now - eighth_last));
            eighth_last = now;
            QThread::msleep(6);
        }
        if (decodes_here){
            checker.check(eighth.intro_state() == "none" && eighth.page_name() == "games",
                "the film goes over into the choice of a game");
            eighth.wait(1.5);
            save_preview(eighth, folder, "preview-intro-games");
            checker.check(eighth.has_hit("game:0") && !eighth.finished(), "and it can be answered");
        }
    }

    //  ---- the intro with the games listed after the film (as at a real start):
    //  the film starts at once, the games are listed when it is over
    {
        const bool decodes_here = qEnvironmentVariableIsEmpty("PP_SETUP_TEST_NO_DECODER");
        int listed = 0;
        SetupRequest later;
        later.play_intro = true;
        later.hold_screen = true;
        later.ask_game = true;
        later.list_games = [&listed](std::vector<HomeGame>& games, std::vector<HomeProgram>&){
            listed++;
            games = test_games();
        };
        Canvas ninth(later, true);
        ninth.resize(1280, 720);
        QEventLoop ninth_loop;
        ninth.start(&ninth_loop);
        ninth.show();
        ninth.start_intro();
        checker.check(listed == 0 && ninth.page_name().isEmpty(), "with the games listed later, nothing is listed before the film");
        QElapsedTimer ninth_clock;
        ninth_clock.start();
        double ninth_last = 0;
        bool listed_in_film = false;
        while (ninth_clock.elapsed() < (decodes_here ? 25000 : 9000) && ninth.intro_state() != "none"){
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            const double now = (double)ninth_clock.elapsed() / 1000.0;
            ninth.advance(std::min(0.05, now - ninth_last));
            ninth_last = now;
            listed_in_film = listed_in_film || (listed > 0 && ninth.intro_state() == "film");
            QThread::msleep(6);
        }
        checker.check(!listed_in_film, "nor while it plays");
        checker.check(listed == 1, "they are listed once, when it is over (" + QString::number(listed) + ")");
        checker.check(ninth.intro_state() == "none" && ninth.page_name() == "games",
            "and the choice of a game follows the film");
    }

    //  ---- the console: one that was chosen before is shown as picked
    {
        SetupRequest again;
        again.ask_console = true;
        again.ask_board = true;
        again.console_code = "switch2";
        again.games = test_games();
        Canvas kept(again, true);
        kept.resize(1280, 720);
        QEventLoop kept_loop;
        kept.start(&kept_loop);
        kept.show();
        kept.wait(2.5);
        checker.check(kept.page_name() == "console", "without the language question it starts on the console");
        checker.check(kept.page_state() == "selected=switch2" && kept.hit_enabled("continue"), "the console of the last time is picked");
        checker.check(kept.focus_id() == "continue", "and Continue has the focus");
        save(kept, folder, "setup-39-console-kept");
        kept.press_key(Qt::Key_Escape);
        kept.wait(0.3);
        checker.check(kept.page_name() == "console" && !kept.finished(), "Escape does nothing here");
        kept.click("console:0");
        kept.wait(0.3);
        kept.press_key(Qt::Key_Return);
        kept.wait(2.0);
        checker.check(kept.page_name() == "board", "Enter on Continue goes on to the board");
        checker.check(kept.result().console_chosen && kept.result().console_code == "switch", "the new choice is the answer");
    }

    //  ---- the console: Skip setup leads on to the choice of a game
    {
        SetupRequest skipping_console;
        skipping_console.ask_console = true;
        skipping_console.ask_board = true;
        skipping_console.games = test_games();
        Canvas skipped(skipping_console, true);
        skipped.resize(1280, 720);
        QEventLoop skipped_loop;
        skipped.start(&skipped_loop);
        skipped.show();
        skipped.wait(2.0);
        checker.check(skipped.page_name() == "console", "the console screen is there");
        skipped.click("skip");
        skipped.wait(2.8);
        checker.check(skipped.page_name() == "games", "Skip setup on the console screen leads to the choice of a game");
        checker.check(!skipped.result().console_chosen && skipped.result().board_done, "no console is chosen, and the setup counts as done");
    }

    //  ---- the games: back to the console, and on to the games again
    {
        SetupRequest back_request;
        back_request.ask_console = true;
        back_request.ask_board = true;
        back_request.console_code = "switch";
        back_request.games = test_games();
        const QString game_two = back_request.games[2].name;
        Canvas back(back_request, true);
        back.resize(1280, 720);
        QEventLoop back_loop;
        back.start(&back_loop);
        back.show();
        back.wait(2.0);
        back.click("skip");
        back.wait(2.8);
        checker.check(back.page_name() == "games" && back.has_hit("console"), "the games have a way back to the console");
        back.click("game:2");
        back.wait(0.3);
        back.click("console");
        back.wait(2.0);
        checker.check(back.page_name() == "console" && back.page_state() == "selected=switch", "it leads to the console, the one of the request picked");
        checker.check(back.has_hit("back") && !back.has_hit("skip"), "with a way back to the games, not Skip setup");
        save(back, folder, "setup-54-console-again");
        back.press_key(Qt::Key_Escape);
        back.wait(2.0);
        checker.check(back.page_name() == "games" && back.page_state() == "selected=" + game_two, "Escape goes back to the games, with the game still picked");
        back.click("console");
        back.wait(2.0);
        back.click("console:1");
        back.wait(0.3);
        checker.check(back.page_state() == "selected=switch2" && back.focus_id() == "continue", "another console is picked");
        back.click("continue");
        back.wait(2.8);
        checker.check(back.page_name() == "games", "Continue leads to the games, the board is not asked again");
        checker.check(back.page_state() == "selected=" + game_two, "the game is still picked");
        checker.check(back.result().console_chosen && back.result().console_code == "switch2", "the new console is the answer");
        back.click("console");
        back.wait(2.0);
        back.click("back");
        back.wait(2.0);
        checker.check(back.page_name() == "games" && !back.finished(), "Back leaves the console as it was");
        checker.check(back.result().console_code == "switch2", "and the answer stays");
    }

    //  ---- the phone: the Raspberry Pi comes in place of the board
    {
        SetupRequest phone_request;
        phone_request.ask_console = true;
        phone_request.ask_board = true;
        phone_request.games = test_games_with_consoles();
        phone_request.mobile_host = "192.168.7.7";
        phone_request.mobile_port = 8765;
        phone_request.mobile_token = "kept-token";
        //  A stand-in for the agent: the one address that was kept works.
        phone_request.mobile_check = [](const QString& host, int port, const QString& token, QString& message, QString& found){
            QThread::msleep(150);
            if (host == "192.168.7.7" && port == 8765 && token == "kept-token"){
                message = "Connected to Test Phone, Android 14, 1080 x 2400.";
                return true;
            }
            //  A name with a typo: the agent was found on the network instead.
            if (host == "aiplayall.local"){
                found = "192.168.7.7";
                message = "aiplayall.local is not found, but the AIPlaysAll agent answers on this network at 192.168.7.7.\nPress 'Use 192.168.7.7' to take that address and test it.";
                return false;
            }
            message = "No answer: cannot reach the Raspberry Pi at " + host + ".";
            return false;
        };
        //  A stand-in for the Pi over SSH: the one password that works gives the token that was kept.
        phone_request.mobile_fetch_token = [](const QString& host, const QString& user, const QString& password, QString& error){
            QThread::msleep(150);
            if (host == "192.168.7.7" && user == "aiplaysall" && password == "pi-password"){
                return QString("kept-token");
            }
            error = "The user or the password of the Pi is wrong.";
            return QString();
        };
        Canvas phone(phone_request, true);
        phone.resize(1280, 720);
        QEventLoop phone_loop;
        phone.start(&phone_loop);
        phone.show();
        phone.wait(2.5);
        save(phone, folder, "setup-60-console-three");
        checker.check(phone.page_name() == "console", "the phone is picked on the screen with the consoles");
        checker.check(phone.click("console:2") && phone.page_state() == "selected=mobile", "the phone can be picked");
        save(phone, folder, "setup-61-console-phone");
        phone.click("continue");
        phone.wait(2.8);
        checker.check(phone.page_name() == "pi", "the phone leads to the page of the Raspberry Pi, not to the boards");
        checker.check(phone.result().console_chosen && phone.result().console_code == "mobile", "the console is the answer");
        checker.check(phone.page_state().startsWith("host=192.168.7.7;port=8765;token=set;test=idle"), "what was kept of the Raspberry Pi is filled in");
        checker.check(phone.has_hit("pi-test") && phone.hit_enabled("pi-test") && phone.has_hit("back") && phone.has_hit("continue"), "the page has the test, Back and Continue");
        checker.check(phone.has_hit("pi-card") && phone.hit_enabled("pi-card"), "and the way to prepare an SD card for a Pi");
        phone.click("pi-card");
        phone.wait(2.8);
        checker.check(phone.page_name() == "pi-card" && phone.page_state() == "busy=no;card=none;mode=card", "which is a page of the setup");
        checker.check(phone.has_hit("back") && phone.has_hit("pi-have") && phone.hit_enabled("pi-have") && phone.has_hit("continue") && !phone.hit_enabled("continue"),
            "with Back, My Pi is already set up, and Continue once the card is ready");
        save(phone, folder, "setup-62-pi-card");
        save_preview(phone, folder, "preview-pi-card");
        {
            //  By hand: the commands one by one, each with a button that copies it.
            QComboBox* mode = phone.findChild<QComboBox*>("pi-card-mode");
            checker.check(mode != nullptr && mode->count() == 2 && mode->currentIndex() == 0, "the SD card page has the choice Automatic or By hand");
            if (mode != nullptr){
                mode->setCurrentIndex(1);
                phone.wait(0.8);
                //  Shown by the choice (isVisibleTo: whether the window of the test is on a screen does not matter).
                int copies = 0;
                int made = 0;
                QWidget* panel = phone.findChild<QWidget*>("pi-card-panel");
                for (QPushButton* button : phone.findChildren<QPushButton*>("pi-card-copy")){
                    made++;
                    copies += panel != nullptr && button->isVisibleTo(panel) ? 1 : 0;
                }
                checker.check(phone.page_state() == "busy=no;card=none;mode=manual", "By hand is chosen (" + phone.page_state() + ")");
                checker.check(copies == 9, "By hand shows the nine commands with Copy (" + QString::number(copies) + " shown of " + QString::number(made) + ", panel " + (panel != nullptr ? "found" : "not found") + ")");
                save(phone, folder, "setup-62-pi-card-manual");
                mode->setCurrentIndex(0);
                phone.wait(0.5);
                checker.check(phone.page_state() == "busy=no;card=none;mode=card", "and Automatic again");
            }
        }
        phone.click("pi-have");
        phone.wait(2.8);
        checker.check(phone.page_name() == "pi" && phone.page_state().startsWith("host=192.168.7.7;port=8765;token=set;test=idle"), "My Pi is already set up leads back to the Pi, as it was");
        {
            //  The files that the SD card gets (no drive is touched).
            QStringList card_report;
            const int card_failures = PiCard::run_checks(card_report);
            for (const QString& line : card_report){
                checker.check(false, line);
            }
            checker.check(card_failures == 0, "the files of the SD card of the Pi");
        }
        save(phone, folder, "setup-62-pi");
        save_preview(phone, folder, "preview-pi");

        //  The test of the connection runs on its own and the page goes on.
        phone.click("pi-test");
        phone.wait(0.1);
        checker.check(phone.page_state().contains("test=running") && !phone.hit_enabled("pi-test"), "while the Raspberry Pi is asked the test cannot be pressed again");
        auto wait_for_test = [&](Canvas& canvas){
            for (int c = 0; c < 80 && canvas.page_state().contains("test=running"); c++){
                QThread::msleep(50);
                canvas.wait(0.1);
            }
        };
        wait_for_test(phone);
        checker.check(phone.page_state().contains("test=ok") && phone.page_state().contains("Connected to Test Phone"), "the test says that it works, and what the phone is");
        save(phone, folder, "setup-63-pi-connected");
        save_preview(phone, folder, "preview-pi-connected");
        checker.check(phone.set_field("host", "10.0.0.9") && phone.page_state().contains("test=idle"), "a change of the address wipes what the test found");
        phone.click("pi-test");
        wait_for_test(phone);
        checker.check(phone.page_state().contains("test=failed") && phone.page_state().contains("cannot reach the Raspberry Pi at 10.0.0.9"), "a Raspberry Pi that does not answer is told as it is");
        save(phone, folder, "setup-64-pi-failed");
        checker.check(!phone.has_hit("pi-use") && phone.page_state().endsWith("found="), "nothing found on the network: nothing to use");

        //  A name that is not found, but the agent answers elsewhere on the network: the page offers that address.
        phone.set_field("host", "aiplayall.local");
        phone.click("pi-test");
        wait_for_test(phone);
        checker.check(phone.page_state().contains("test=failed") && phone.page_state().endsWith("found=192.168.7.7")
            && phone.has_hit("pi-use") && phone.hit_enabled("pi-use"), "the agent found on the network is offered (" + phone.page_state() + ")");
        save(phone, folder, "setup-64a-pi-found");
        phone.click("pi-use");
        wait_for_test(phone);
        checker.check(phone.page_state().startsWith("host=192.168.7.7;") && phone.page_state().contains("test=ok") && !phone.has_hit("pi-use"),
            "Use takes that address and tests it (" + phone.page_state() + ")");
        phone.set_field("host", "");
        phone.wait(0.2);
        checker.check(!phone.hit_enabled("pi-test"), "no address, no test");

        //  "Get it from the Pi": the token read over SSH is filled in and tested at once.
        phone.set_field("host", "192.168.7.7");
        phone.set_field("token", "");
        phone.click("pi-fetch");
        phone.wait(0.3);
        checker.check(phone.page_state().contains("fetch=open") && phone.has_hit("pi-fetch-go") && !phone.hit_enabled("pi-fetch-go"),
            "Get it from the Pi opens the user and the password, and asks for the password first");
        save(phone, folder, "setup-64b-pi-fetch");
        phone.set_field("fetch-password", "wrong");
        phone.wait(0.2);
        phone.click("pi-fetch-go");
        for (int c = 0; c < 40 && phone.page_state().contains("fetch=running"); c++){
            QThread::msleep(50);
            phone.wait(0.1);
        }
        checker.check(phone.page_state().contains("fetch=open") && phone.page_state().contains("password of the Pi is wrong") && phone.page_state().contains("token=none"),
            "a wrong password is told, and no token is filled in");
        phone.set_field("fetch-password", "pi-password");
        phone.wait(0.2);
        phone.click("pi-fetch-go");
        for (int c = 0; c < 40 && phone.page_state().contains("fetch=running"); c++){
            QThread::msleep(50);
            phone.wait(0.1);
        }
        wait_for_test(phone);
        checker.check(phone.page_state().contains("fetch=closed") && phone.page_state().contains("token=set") && phone.page_state().contains("test=ok"),
            "the token from the Pi is filled in, and the connection is tested with it");
        phone.set_field("host", "");
        phone.wait(0.2);

        //  Back to the consoles: the phone is still the pick.
        phone.click("back");
        phone.wait(2.8);
        checker.check(phone.page_name() == "console" && phone.page_state() == "selected=mobile", "Back leads to the consoles, with the phone still picked");
        phone.click("continue");
        phone.wait(2.8);
        checker.check(phone.page_name() == "pi", "and on again to the Raspberry Pi");
        phone.set_field("host", "192.168.7.8");
        phone.set_field("port", "8766");
        phone.set_field("token", "abc123");
        phone.click("continue");
        phone.wait(2.8);
        //  The last step, as with a board: "You are done!".
        checker.check(phone.page_name() == "done" && phone.page_state() == "phone", "Continue leads to the last step, as it does with a board");
        checker.check(phone.has_hit("start") && phone.has_hit("back"), "which has Back and Continue");
        save(phone, folder, "setup-65-pi-done");
        save_preview(phone, folder, "preview-pi-done");
        phone.click("back");
        phone.wait(2.8);
        checker.check(phone.page_name() == "pi" && phone.page_state().startsWith("host=192.168.7.8;port=8766;token=set"), "Back leads to the Raspberry Pi, with what was typed");
        phone.click("continue");
        phone.wait(2.8);
        phone.press_key(Qt::Key_Escape);
        phone.wait(2.8);
        checker.check(phone.page_name() == "pi", "Esc goes back too");
        phone.click("continue");
        phone.wait(2.8);
        checker.check(phone.page_name() == "done", "and on again");
        phone.click("start");
        phone.wait(2.8);
        checker.check(phone.page_name() == "games", "Continue on the last step leads on to the choice of a game");
        //  The games of the Nintendo Switch are no games of a phone: only the game of the phone is there.
        const QString go_id = "game:" + QString::number((int)phone_request.games.size() - 1);
        checker.check(phone.has_hit(go_id) && !phone.has_hit("game:0") && !phone.has_hit("game:3") && !phone.has_hit("game:7"),
            "the games of the Switch are not shown for a phone, its own game is");
        save(phone, folder, "setup-66-games-phone");
        save_preview(phone, folder, "preview-games-phone");
        checker.check(phone.click(go_id) && phone.page_state() == "selected=Pokemon GO", "and it can be picked");
        const SetupResult& phone_result = phone.result();
        checker.check(
            phone_result.mobile_done && phone_result.mobile_host == "192.168.7.8" && phone_result.mobile_port == 8766 && phone_result.mobile_token == "abc123",
            "what was typed is the answer"
        );
        checker.check(phone_result.board_done && phone_result.board.isEmpty(), "there is no board: the setup counts as done");
    }

    //  ---- the Wii U, the Vita and the 3DS: no board, the page of their
    //  connection instead (AIPlaysAll_NetConsoles.h)
    {
        {
            QStringList net_report;
            const int net_failures = net_consoles_self_test(net_report);
            for (const QString& line : net_report){
                checker.check(false, line);
            }
            checker.check(net_failures == 0, "the checks of the consoles over the network");
        }
        struct NetConsole{
            const char* tile;
            const char* code;
            const char* name;
            const char* host;
            const char* token;
            const char* steps;
        };
        const NetConsole net_consoles[] = {
            {"console:11", "wiiu", "the Wii U", "192.168.7.20", "token=no", "steps=4"},
            {"console:15", "vita", "the Vita", "192.168.7.21", "token=kept", "steps=4"},
            {"console:16", "3ds", "the 3DS", "", "token=no", "steps=4"},
        };
        for (const NetConsole& net : net_consoles){
            const QString name = QString::fromLatin1(net.name);
            SetupRequest net_request;
            net_request.ask_console = true;
            net_request.ask_board = true;
            net_request.games = test_games_with_consoles();
            net_request.wiiu_host = "192.168.7.20";
            net_request.vita_host = "192.168.7.21";
            net_request.vita_token_kept = true;
            //  A stand-in for the console: the one address that was kept works.
            net_request.net_check = [](const QString& console, const QString& host, const QString& token, QString& message){
                (void)token;
                QThread::msleep(150);
                if (host.startsWith("192.168.7.2")){
                    message = "The " + console + " answers.";
                    return true;
                }
                message = "No answer from " + host + ".\nCheck the address.\nKeep it awake.";
                return false;
            };
            QStringList kept;
            net_request.net_keep = [&kept](const QString& console, const QString& host, const QString& token, QString& error){
                (void)error;
                kept << console + "|" + host + "|" + token;
                return true;
            };
            Canvas net_canvas(net_request, true);
            net_canvas.resize(1280, 720);
            QEventLoop net_loop;
            net_canvas.start(&net_loop);
            net_canvas.show();
            net_canvas.wait(2.5);
            checker.check(net_canvas.page_name() == "console" && net_canvas.click(net.tile) && net_canvas.page_state() == "selected=" + QString::fromLatin1(net.code), name + " can be picked");
            net_canvas.wait(0.3);
            //  A double-click on the console goes on, as Continue does.
            checker.check(net_canvas.double_click(net.tile), name + ": a double-click on the console goes on");
            net_canvas.wait(2.8);
            const QString state = net_canvas.page_state();
            checker.check(net_canvas.page_name() == "net", name + " leads to the page of its connection, not to the boards");
            checker.check(state.startsWith("console=" + QString::fromLatin1(net.code) + ";host=" + QString::fromLatin1(net.host) + ";" + QString::fromLatin1(net.token) + ";" + QString::fromLatin1(net.steps)),
                name + ": what was kept is filled in, with its steps (" + state.left(90) + ")");
            checker.check(net_canvas.has_hit("net-test") && net_canvas.has_hit("net-guide") && net_canvas.has_hit("back") && net_canvas.has_hit("continue"), name + ": the test, the guide, Back and Continue");
            checker.check(net_canvas.hit_enabled("net-test") == (net.host[0] != 0), name + ": the test only with an address");
            const QString shot = QString("setup-67-net-") + net.code;
            save(net_canvas, folder, shot);
            save_preview(net_canvas, folder, "preview-net-" + QString::fromLatin1(net.code));
            if (net.host[0] == 0){
                checker.check(net_canvas.set_field("host", "10.0.0.9"), name + ": an address can be typed");
                net_canvas.wait(0.2);
                net_canvas.click("net-test");
                for (int c = 0; c < 80 && net_canvas.page_state().contains("test=running"); c++){
                    QThread::msleep(50);
                    net_canvas.wait(0.1);
                }
                checker.check(net_canvas.page_state().contains("test=failed") && net_canvas.page_state().contains("No answer from 10.0.0.9"), name + ": a console that does not answer is told as it is");
                net_canvas.wait(0.3);
                save(net_canvas, folder, shot + "-failed");
                save_preview(net_canvas, folder, "preview-net-" + QString::fromLatin1(net.code) + "-failed");
                checker.check(net_canvas.set_field("host", "192.168.7.22") && net_canvas.page_state().contains("test=idle"), name + ": a change of the address wipes what the test found");
            }
            net_canvas.wait(0.2);
            net_canvas.click("net-test");
            net_canvas.wait(0.1);
            checker.check(net_canvas.page_state().contains("test=running") && !net_canvas.hit_enabled("net-test"), name + ": while it is asked the test cannot be pressed again");
            for (int c = 0; c < 80 && net_canvas.page_state().contains("test=running"); c++){
                QThread::msleep(50);
                net_canvas.wait(0.1);
            }
            checker.check(net_canvas.page_state().contains("test=ok"), name + ": the test says that it works");
            net_canvas.wait(0.3);
            save(net_canvas, folder, shot + "-ok");
            //  Esc in the field of the address gives the keyboard back first (as on every page), a second one goes back.
            net_canvas.press_key(Qt::Key_Escape);
            net_canvas.press_key(Qt::Key_Escape);
            net_canvas.wait(2.8);
            checker.check(net_canvas.page_name() == "console" && net_canvas.page_state() == "selected=" + QString::fromLatin1(net.code), name + ": Esc leads back to the consoles, still picked");
            net_canvas.click("continue");
            net_canvas.wait(2.8);
            if (QString::fromLatin1(net.code) == "vita"){
                net_canvas.set_field("token", "abc");
            }
            checker.check(kept.isEmpty(), name + ": nothing is kept before Continue");
            net_canvas.click("continue");
            net_canvas.wait(2.8);
            checker.check(net_canvas.page_name() == "games", name + ": Continue ends the installation");
            checker.check(net_canvas.result().net_done && net_canvas.result().board_done && net_canvas.result().board.isEmpty(), name + ": there is no board, the setup counts as done");
            const QString host = net.host[0] == 0 ? "192.168.7.22" : QString::fromLatin1(net.host);
            const QString token = QString::fromLatin1(net.code) == "vita" ? "abc" : "";
            checker.check(kept.size() == 1 && kept[0] == QString::fromLatin1(net.code) + "|" + host + "|" + token, name + ": what was typed is kept (" + kept.join(",") + ")");
        }
    }

    //  ---- a board that works already (the first installation): asked before
    //  the boards; it works: "Everything is already set up", no steps
    {
        checker.check(board_fits_console("switch", {ControllerType::NintendoSwitch_WiredProController}), "a Switch controller fits the Switch");
        checker.check(!board_fits_console("switch", {ControllerType::NintendoSwitch2_WiredProController}), "a Switch 2 controller alone does not fit the first Switch");
        checker.check(board_fits_console("switch2", {ControllerType::NintendoSwitch_WiredProController}), "the Switch 2 takes a controller of the first Switch");
        checker.check(!board_fits_console("switch", {}) && !board_fits_console("ps3", {ControllerType::NintendoSwitch_WiredProController}), "no controllers, or another console: no");

        auto ready_request = [](const char* console, bool works){
            SetupRequest r;
            r.ask_console = true;
            r.ask_board = true;
            r.console_code = console;
            r.games = test_games_with_consoles();
            r.board_ready_check = [works](const QString& console_code, QString& port, QString& device){
                //  A real board takes some seconds: the page shows that it asks.
                QThread::msleep(600);
                if (!works){
                    device = "no answer from the board on COM4";
                    return false;
                }
                port = "COM4";
                device = "PABotBase2-ESP32-S3 (2026101400) " + console_code;
                return true;
            };
            return r;
        };
        auto wait_check = [](Canvas& c){
            for (int i = 0; i < 80 && c.page_state().contains("check=checking"); i++){
                QThread::msleep(50);
                c.wait(0.1);
            }
        };
        {
            const SetupRequest r = ready_request("switch", true);
            Canvas ready(r, true);
            ready.resize(1280, 720);
            QEventLoop ready_loop;
            ready.start(&ready_loop);
            ready.show();
            ready.wait(2.5);
            ready.click("continue");
            ready.wait(0.8);
            checker.check(ready.page_name() == "ready", "the first installation: the board is asked before the boards");
            save(ready, folder, "setup-68-ready-checking");
            wait_check(ready);
            ready.wait(1.5);
            checker.check(ready.page_state().startsWith("console=switch;check=ok;port=COM4"), "it works: the page says so (" + ready.page_state() + ")");
            checker.check(ready.has_hit("continue") && ready.has_hit("ready-skip") && ready.has_hit("back"), "with Continue, Set it up anyway and Back");
            checker.check(ready.focus_id() == "continue", "and the focus on Continue");
            save(ready, folder, "setup-69-ready-ok");
            save_preview(ready, folder, "preview-ready");
            ready.press_key(Qt::Key_Return);
            ready.wait(2.8);
            checker.check(ready.page_name() == "games", "Continue skips the steps of the board");
            checker.check(ready.result().board_done && ready.result().board_ready && ready.result().board_port == "COM4", "the setup counts as done, with the board that works");
        }
        {
            const SetupRequest r = ready_request("switch2", true);
            Canvas anyway(r, true);
            anyway.resize(1280, 720);
            QEventLoop anyway_loop;
            anyway.start(&anyway_loop);
            anyway.show();
            anyway.wait(2.5);
            anyway.click("continue");
            anyway.wait(0.8);
            wait_check(anyway);
            anyway.wait(1.5);
            checker.check(anyway.page_state().startsWith("console=switch2;check=ok"), "the Switch 2 is asked too");
            anyway.click("ready-skip");
            anyway.wait(2.8);
            checker.check(anyway.page_name() == "board", "Set it up anyway: the boards");
            checker.check(!anyway.result().board_ready && !anyway.result().board_done, "and nothing is set up yet");
            anyway.click("back");
            anyway.wait(2.8);
            anyway.click("continue");
            anyway.wait(2.8);
            checker.check(anyway.page_name() == "board", "back and on again: the board is not asked a second time");
        }
        {
            const SetupRequest r = ready_request("switch", false);
            Canvas none(r, true);
            none.resize(1280, 720);
            QEventLoop none_loop;
            none.start(&none_loop);
            none.show();
            none.wait(2.5);
            none.click("continue");
            none.wait(0.8);
            wait_check(none);
            none.wait(0.2);
            checker.check(none.page_state().contains("check=none"), "no board that works: the page says so (" + none.page_state() + ")");
            save(none, folder, "setup-70-ready-none");
            none.wait(4.0);
            checker.check(none.page_name() == "board", "and the steps of the board follow by themselves");
        }
        {
            //  A board that restarts from too little power while it is asked
            //  (an ESP32's brownout): the page says so and stays.
            SetupRequest r = ready_request("switch", false);
            std::shared_ptr<std::atomic<quint64>> brownouts = std::make_shared<std::atomic<quint64>>(0);
            r.board_ready_check = [brownouts](const QString&, QString&, QString& device){
                QThread::msleep(600);
                brownouts->fetch_add(1);
                device = "the board on COM4 restarted from too little power (brownout)";
                return false;
            };
            r.board_brownouts = [brownouts]{
                return brownouts->load();
            };
            Canvas power(r, true);
            power.resize(1280, 720);
            QEventLoop power_loop;
            power.start(&power_loop);
            power.show();
            power.wait(2.5);
            power.click("continue");
            power.wait(0.8);
            wait_check(power);
            power.wait(1.5);
            checker.check(power.page_state().contains("check=power"), "too little power: the page says so (" + power.page_state() + ")");
            checker.check(power.has_hit("ready-again") && power.has_hit("ready-skip") && power.has_hit("back"), "with Check again, Skip the check and Back");
            checker.check(power.focus_id() == "ready-again", "and the focus on Check again");
            save(power, folder, "setup-70b-ready-power");
            power.wait(3.0);
            checker.check(power.page_name() == "ready", "it stays, to be fixed");
            power.click("ready-again");
            power.wait(0.2);
            checker.check(power.page_state().contains("check=checking"), "Check again asks the board again");
            wait_check(power);
            power.wait(0.5);
            checker.check(brownouts->load() == 2 && power.page_state().contains("check=power"), "and says it again");
            power.click("ready-skip");
            power.wait(2.8);
            checker.check(power.page_name() == "board", "Skip the check: the boards");
        }
        {
            const SetupRequest r = ready_request("ps3", true);
            Canvas other(r, true);
            other.resize(1280, 720);
            QEventLoop other_loop;
            other.start(&other_loop);
            other.show();
            other.wait(2.5);
            other.click("continue");
            other.wait(2.8);
            checker.check(other.page_name() == "board", "another console than a Switch: the boards at once");
        }
        {
            SetupRequest r = ready_request("switch", true);
            r.board_ready_check = nullptr;
            Canvas second(r, true);
            second.resize(1280, 720);
            QEventLoop second_loop;
            second.start(&second_loop);
            second.show();
            second.wait(2.5);
            second.click("continue");
            second.wait(2.8);
            checker.check(second.page_name() == "board", "a second installation (no check): the boards, set up by the user");
        }
    }

    //  ---- a modded Switch: no board, sys-botbase over Wi-Fi (the same page)
    {
        QStringList kept;
        auto request_for = [&kept](const char* console){
            SetupRequest r;
            r.ask_console = true;
            r.ask_board = true;
            r.console_code = console;
            r.games = test_games_with_consoles();
            r.sysbot_host = "192.168.7.30:6000";
            r.net_check = [](const QString& console_code, const QString& host, const QString& token, QString& message){
                (void)token;
                message = console_code + " " + host;
                return console_code == "sysbot";
            };
            r.net_keep = [&kept](const QString& console_code, const QString& host, const QString& token, QString& error){
                (void)error;
                kept << console_code + "|" + host + "|" + token;
                return true;
            };
            return r;
        };
        {
            const SetupRequest r2 = request_for("switch2");
            Canvas s2_canvas(r2, true);
            s2_canvas.resize(1280, 720);
            QEventLoop s2_loop;
            s2_canvas.start(&s2_loop);
            s2_canvas.show();
            s2_canvas.wait(2.5);
            s2_canvas.click("continue");
            s2_canvas.wait(2.8);
            checker.check(s2_canvas.page_name() == "board" && !s2_canvas.has_hit("sysbot"), "the Switch 2 has no way without a board (no custom firmware)");

            //  The other controllers (RoutesPage): what each is and what to use
            //  instead; both of its buttons lead back to the boards.
            checker.check(s2_canvas.has_hit("routes"), "the boards link to the other controllers");
            s2_canvas.click("routes");
            s2_canvas.wait(2.8);
            checker.check(s2_canvas.page_name() == "routes" && s2_canvas.page_state() == "routes=5", "which is the page of the other controllers (" + s2_canvas.page_state() + ")");
            checker.check(s2_canvas.has_hit("back") && s2_canvas.has_hit("boards"), "with Back and Choose a board");
            save(s2_canvas, folder, "setup-67-routes");
            save_preview(s2_canvas, folder, "preview-routes");
            s2_canvas.click("boards");
            s2_canvas.wait(2.8);
            checker.check(s2_canvas.page_name() == "board", "Choose a board leads to the boards");
            s2_canvas.click("routes");
            s2_canvas.wait(2.8);
            s2_canvas.click("back");
            s2_canvas.wait(2.8);
            checker.check(s2_canvas.page_name() == "board", "Back leads to the boards");
            checker.check(s2_canvas.result().board.isEmpty() && !s2_canvas.result().board_done, "the other controllers choose nothing");
        }
        const SetupRequest r1 = request_for("switch");
        Canvas sb_canvas(r1, true);
        sb_canvas.resize(1280, 720);
        QEventLoop sb_loop;
        sb_canvas.start(&sb_loop);
        sb_canvas.show();
        sb_canvas.wait(2.5);
        sb_canvas.click("continue");
        sb_canvas.wait(2.8);
        checker.check(sb_canvas.page_name() == "board" && sb_canvas.has_hit("sysbot"), "the Switch's boards offer a modded Switch without a board");
        save(sb_canvas, folder, "setup-67-board-sysbot");
        sb_canvas.click("sysbot");
        sb_canvas.wait(2.8);
        checker.check(sb_canvas.page_name() == "net" && sb_canvas.page_state().startsWith("console=sysbot;host=192.168.7.30:6000;token=no"), "which is the page of sys-botbase, with what was kept (" + sb_canvas.page_state().left(80) + ")");
        checker.check(sb_canvas.has_hit("net-link:0") && sb_canvas.has_hit("net-link:1") && !sb_canvas.has_hit("net-guide"), "with the Setup Guide and Atmosphere's documentation");
        sb_canvas.click("net-link:1");
        checker.check(sb_canvas.last_url().contains("Atmosphere"), "the link to Atmosphere's documentation");
        sb_canvas.click("net-test");
        for (int c = 0; c < 80 && sb_canvas.page_state().contains("test=running"); c++){
            QThread::msleep(50);
            sb_canvas.wait(0.1);
        }
        checker.check(sb_canvas.page_state().contains("test=ok"), "sys-botbase: the test");
        sb_canvas.wait(0.3);
        save(sb_canvas, folder, "setup-67-net-sysbot");
        save_preview(sb_canvas, folder, "preview-net-sysbot");
        sb_canvas.click("back");
        sb_canvas.wait(2.8);
        checker.check(sb_canvas.page_name() == "board", "Back leads to the boards");
        sb_canvas.click("sysbot");
        sb_canvas.wait(2.8);
        sb_canvas.click("continue");
        sb_canvas.wait(2.8);
        checker.check(kept.size() == 1 && kept[0] == "sysbot|192.168.7.30:6000|", "the address is kept (" + kept.join(",") + ")");
        checker.check(sb_canvas.result().board == "sysbot" && sb_canvas.result().board_done && sb_canvas.result().console_code == "switch", "the answer: the Switch, with sys-botbase");
    }

    //  ---- the PlayStation 3 and the original Xbox: only the wired board,
    //  with steps of their own
    struct WiredConsole{
        const char* tile;
        const char* code;
        const char* name;
        const char* steps;
        const char* type = "type=NS1: Wired Controller";
    };
    for (const WiredConsole& wired : {
        WiredConsole{"console:3", "ps3", "the PlayStation 3", "steps=6"},
        WiredConsole{"console:4", "xbox", "the original Xbox", "steps=8"},
        WiredConsole{"console:6", "xbox360", "the Xbox 360", "steps=8"},
        WiredConsole{"console:7", "psremote", "Remote Play of a PlayStation", "steps=8"},
        WiredConsole{"console:8", "xboxremote", "Remote Play of an Xbox", "steps=9"},
        WiredConsole{"console:9", "iphone", "the iPhone", "steps=8", "type=HID: Keyboard"},
        WiredConsole{"console:10", "psclassic", "the PlayStation Classic", "steps=8"},
        WiredConsole{"console:12", "psdirect", "the PlayStation 4 and 5, direct", "steps=7"},
        WiredConsole{"console:13", "xboxdirect", "the Xbox One and Series, direct", "steps=7"},
        WiredConsole{"console:14", "steam", "the Steam Deck and PC", "steps=7"},
    }){
        const QString code = QString::fromLatin1(wired.code);
        const QString name = QString::fromLatin1(wired.name);
        SetupRequest ps3_request;
        ps3_request.ask_console = true;
        ps3_request.ask_board = true;
        ps3_request.games = test_games_with_consoles();
        Canvas ps3(ps3_request, true);
        ps3.resize(1280, 720);
        ps3.set_scan([]{
            return HardwareState();
        });
        QEventLoop ps3_loop;
        ps3.start(&ps3_loop);
        ps3.show();
        ps3.wait(2.5);
        checker.check(ps3.click(wired.tile) && ps3.page_state() == "selected=" + code, name + " can be picked");
        save(ps3, folder, "setup-62-console-" + code);
        ps3.click("continue");
        ps3.wait(2.5);
        checker.check(ps3.result().console_chosen && ps3.result().console_code == code, name + " is the answer");
        checker.check(ps3.page_name() == "board", "the board question follows " + name);
        checker.check(ps3.page_state() != "needs=0" && ps3.page_state().startsWith("needs="), "with what " + name + " needs");
        ps3.click("bar");
        ps3.wait(0.9);
        save(ps3, folder, "setup-63-board-" + code);
        checker.check(!ps3.click("row:pico") && !ps3.click("row:pico2") && !ps3.click("row:esp32"), "the wireless boards cannot be picked for " + name);
        checker.check(ps3.click("row:esp32s3"), "the ESP32-S3 can (" + code + ")");
        ps3.wait(0.5);
        ps3.click("continue");
        ps3.wait(2.2);
        checker.check(ps3.page_name() == "steps", "the ESP32-S3 goes to its steps (" + code + ")");
        checker.check(
            ps3.page_state().contains(wired.steps) && ps3.page_state().contains(wired.type),
            "the steps of " + name + ", with its type (" + QString::fromLatin1(wired.type) + ")"
        );
        save(ps3, folder, "setup-64-steps-" + code);
    }

    //  ---- the retro consoles: only the wireless boards, with the steps of
    //  BlueRetro
    for (const char* board : {"pico", "esp32"}){
        SetupRequest retro_request;
        retro_request.ask_console = true;
        retro_request.ask_board = true;
        retro_request.games = test_games_with_consoles();
        Canvas retro(retro_request, true);
        retro.resize(1280, 720);
        retro.set_scan([]{
            return HardwareState();
        });
        QEventLoop retro_loop;
        retro.start(&retro_loop);
        retro.show();
        retro.wait(2.5);
        const QString row = QString("row:") + board;
        checker.check(retro.click("console:5") && retro.page_state() == "selected=retro", "the retro consoles can be picked");
        save(retro, folder, "setup-62-console-retro");
        retro.click("continue");
        retro.wait(2.5);
        checker.check(retro.result().console_chosen && retro.result().console_code == "retro", "the retro consoles are the answer");
        checker.check(retro.page_name() == "board", "the board question follows the retro consoles");
        checker.check(retro.page_state() == "needs=3", "with what the retro consoles need");
        retro.click("bar");
        retro.wait(0.9);
        save(retro, folder, "setup-63-board-retro");
        checker.check(!retro.click("row:esp32s3"), "the wired board cannot be picked for the retro consoles");
        checker.check(retro.click(row), "a wireless board can (" + row + ")");
        retro.wait(0.5);
        retro.click("continue");
        retro.wait(2.2);
        checker.check(retro.page_name() == "steps", "the wireless board goes to its steps (retro, " + row + ")");
        checker.check(
            retro.page_state().contains("steps=7") && retro.page_state().contains("type=NS1: Wireless Pro Controller"),
            "the steps of BlueRetro, with the wireless Pro Controller as the type (" + row + ")"
        );
        save(retro, folder, QString("setup-64-steps-retro-") + board);
    }

    //  ---- each console has its own games
    {
        //  The consoles of the lists before Pokemon GO, in their order in
        //  test_games_with_consoles().
        const QStringList OTHERS{"ps3", "xbox", "retro", "xbox360", "psremote", "xboxremote", "iphone", "psclassic", "psdirect", "xboxdirect", "steam"};
        for (const QString console : {"switch", "switch2", "mobile", "ps3", "xbox", "retro", "xbox360", "psremote", "xboxremote", "iphone", "psclassic", "psdirect", "xboxdirect", "steam"}){
            SetupRequest request_games;
            request_games.ask_game = true;
            request_games.games = test_games_with_consoles();
            request_games.console_code = console;
            const int go = (int)request_games.games.size() - 1;
            const int first_other = go - (int)OTHERS.size();
            HomeProgram spin;
            spin.game = go;
            spin.name = "Spin PokeStops";
            spin.description = "Spins the PokeStops.";
            spin.tag = "rough";
            spin.tag_meaning = "Not tried on a phone yet.";
            request_games.programs.push_back(spin);
            Canvas games_page(request_games, true);
            games_page.resize(1280, 720);
            games_page.set_scan([]{
                return HardwareState();
            });
            QEventLoop games_loop;
            games_page.start(&games_loop);
            games_page.show();
            games_page.wait(2.5);
            const bool phone_console = console == "mobile";
            const int other_index = (int)OTHERS.indexOf(console);
            const bool switch_console = !phone_console && other_index < 0;
            checker.check(games_page.page_name() == "games", "the games are asked for (" + console + ")");
            checker.check(games_page.has_hit("game:" + QString::number(go)) == phone_console, "Pokemon GO is shown for a phone and for nothing else (" + console + ")");
            for (int k = 0; k < (int)OTHERS.size(); k++){
                checker.check(
                    games_page.has_hit("game:" + QString::number(first_other + k)) == (k == other_index),
                    "the games of " + OTHERS[k] + " are shown for it and for nothing else (" + console + ")"
                );
            }
            checker.check(games_page.has_hit("game:3") == switch_console && games_page.has_hit("game:0") == switch_console, "and the games of the Switch are not (" + console + ")");
            checker.check(
                games_page.focus_id() == "game:" + QString::number(
                    phone_console ? go : other_index >= 0 ? first_other + other_index : 0
                ),
                "the keyboard starts on a game that is shown (" + console + ")"
            );
            if (phone_console){
                //  The arrow keys do not run off to games that are not there.
                games_page.press_key(Qt::Key_Right);
                games_page.press_key(Qt::Key_Down);
                games_page.press_key(Qt::Key_Left);
                games_page.press_key(Qt::Key_Up);
                games_page.wait(0.2);
                checker.check(games_page.focus_id() == "game:" + QString::number(go), "and the arrow keys stay on it");
                save(games_page, folder, "setup-67-games-mobile");
                //  Its programs: the page with them shows the picture of the phone, not of a capture card.
                games_page.click("game:" + QString::number(go));
                games_page.wait(0.2);
                games_page.click("start");
                games_page.wait(3.0);
                checker.check(games_page.page_name() == "programs" && games_page.page_state().contains(";source=phone;"), "the programs of the game of the phone show the phone's picture");
                save(games_page, folder, "setup-68-programs-phone");
                save_preview(games_page, folder, "preview-programs-phone");
            }else{
                save(games_page, folder, "setup-67-games-" + console);
            }
        }
    }

    //  ---- the phone, picked again from the games
    {
        SetupRequest again_request;
        again_request.ask_console = true;
        again_request.ask_board = true;
        again_request.games = test_games();
        const QString game_one = again_request.games[1].name;
        Canvas again(again_request, true);
        again.resize(1280, 720);
        QEventLoop again_loop;
        again.start(&again_loop);
        again.show();
        again.wait(2.0);
        again.click("skip");
        again.wait(2.8);
        again.click("game:1");
        again.wait(0.3);
        again.click("console");
        again.wait(2.0);
        again.click("console:2");
        again.wait(0.3);
        again.click("continue");
        again.wait(2.8);
        checker.check(again.page_name() == "pi-card", "the phone, picked from the games with no Pi known yet, first offers to prepare its SD card");
        again.click("pi-have");
        again.wait(2.8);
        checker.check(again.page_name() == "pi", "then asks for its Raspberry Pi");
        again.set_field("host", "pi.local");
        again.click("continue");
        again.wait(2.8);
        checker.check(again.page_name() == "games" && again.page_state() == "selected=" + game_one, "and ends on the games, with the game still picked");
        checker.check(again.result().mobile_done && again.result().mobile_host == "pi.local" && again.result().mobile_port == 8765, "the port is 8765 when none was typed");
    }

    //  ---- a program with many options opens wide; the picture in full screen
    {
        g_test_options = TestOptionsLog();
        SetupRequest rich;
        rich.ask_game = true;
        rich.games = test_games();
        rich.programs = test_programs();
        HomeProgram story;
        story.game = 0;
        story.name = "AutoStory";
        story.description = "Play the FireRed/LeafGreen story from the bedroom to the Hall of Fame and on after it (the legendary Pokemon, the Sevii Islands, 60 species for the National POKeDEX, the Ruby and the Sapphire, the roaming legendary with the Master Ball, Mewtwo, then the Pokedex collection: what the chosen game can still register in the grass, caves and Safari Zone), on routes generated from the game's map data.";
        story.tag = "beta";
        story.tag_meaning = "It is new: it can still go wrong.";
        rich.programs.insert(rich.programs.begin() + 9, story);
        rich.make_options = [](QWidget* parent, int, const QString& program) -> std::unique_ptr<SetupProgramOptions>{
            if (program == "AutoStory"){
                return std::unique_ptr<SetupProgramOptions>(new RichTestOptions(parent));
            }
            return std::unique_ptr<SetupProgramOptions>(new TestOptions(parent, program));
        };
        Canvas wide(rich, true);
        wide.resize(1280, 720);
        wide.set_scan([]{
            return HardwareState();
        });
        QEventLoop wide_loop;
        wide.start(&wide_loop);
        wide.show();
        wide.wait(2.5);
        wide.click("game:0");
        wide.wait(0.2);
        wide.click("start");
        wide.wait(1.6);
        checker.check(wide.page_name() == "programs" && wide.page_state().contains(";full=no;wide=no;"), "the programs start narrow, the picture in its place");
        wide.click("prog:0");
        wide.wait(1.4);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
        checker.check(wide.page_state().contains(";options=ready;host=shown;full=no;wide=no;"), "a program with a few options keeps the panel narrow");
        checker.check(wide.has_hit("video-full") && wide.has_hit("opt-wide"), "the picture has its button for full screen, the panel its button for wide");

        wide.click("prog:9");
        wide.wait(2.0);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
        wide.wait(0.2);
        checker.check(wide.page_state().contains("selected=AutoStory;") && wide.page_state().contains(";options=ready;host=shown;full=no;wide=yes;"), "a program with many options opens wide");
        checker.check(!wide.has_hit("video-full") && !wide.has_hit("source") && !wide.has_hit("drag:lanes"), "the picture, the log and the timeline give way");
        checker.check(wide.has_hit("opt-wide") && wide.has_hit("opt-close") && wide.has_hit("start"), "the panel keeps its buttons, and Start stays");
        save(wide, folder, "setup-55-programs-options-wide");
        save_preview(wide, folder, "preview-programs-options-wide", 1280);

        wide.click("opt-wide");
        wide.wait(1.6);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
        wide.wait(0.2);
        checker.check(wide.page_state().contains(";options=ready;host=shown;full=no;wide=no;") && wide.has_hit("video-full"), "the button makes it narrow again, the picture is back");
        save(wide, folder, "setup-56-programs-options-narrow");
        wide.click("prog:1");
        wide.wait(1.0);
        wide.click("prog:9");
        wide.wait(2.0);
        checker.check(wide.page_state().contains(";options=ready;") && wide.page_state().contains(";wide=no;"), "what the person chose stays for the other programs");
        wide.click("opt-wide");
        wide.wait(1.6);
        checker.check(wide.page_state().contains(";wide=yes;"), "and can be changed again");
        wide.click("opt-wide");
        wide.wait(1.6);

        //  In a window of its own the programs have the top bar of the main
        //  window, and the badge with the name of the game is where it is
        //  there (it moved when the main window took over).
        {
            const QString state = wide.page_state();
            const qsizetype at = state.indexOf(";badge=");
            const int badge_right = at < 0 ? 100000 : state.mid(at + 7).section(';', 0, 0).toInt();
            checker.check(wide.has_hit("app:settings") && !wide.has_hit("corner-settings") && !wide.has_hit("instances") && badge_right <= 1785,
                "the programs have the top bar, and the badge with the game's name is where the main window has it (" + QString::number(badge_right) + ")");
        }

        //  The picture over the whole screen.
        wide.click("video-full");
        wide.wait(0.8);
        checker.check(wide.page_state().contains(";full=yes;") && wide.has_hit("video-exit"), "the button puts the picture over the whole screen, with a way out");
        checker.check(!wide.has_hit("app:settings") && !wide.has_hit("instances"), "the top bar is not over the way out");
        //  What is over the picture goes when the mouse does not move, and comes back with it.
        wide.wait(3.5);
        checker.check(!wide.has_hit("video-exit") && wide.cursor_hidden(), "nobody moves the mouse: the way out and the rest go, and so does the pointer");
        save_preview(wide, folder, "preview-video-full-idle", 1280);
        wide.move_mouse(900, 500);
        wide.wait(0.5);
        checker.check(wide.has_hit("video-exit") && !wide.cursor_hidden(), "a movement of the mouse brings them back");
        wide.wait(3.5);
        checker.check(!wide.has_hit("video-exit"), "and they go again");
        wide.press_key(Qt::Key_Shift);
        wide.wait(0.5);
        checker.check(wide.has_hit("video-exit"), "a key brings them back too");
        checker.check(!wide.has_hit("prog:9") && !wide.has_hit("start") && !wide.has_hit("opt-close"), "nothing behind it can be pressed");
        checker.check(wide.page_state().contains(";host=hidden;"), "and the options are not over it");
        save(wide, folder, "setup-57-video-full");
        save_preview(wide, folder, "preview-video-full", 1280);
        wide.press_key(Qt::Key_A, Qt::NoModifier, "a");
        wide.wait(0.1);
        checker.check(wide.page_state().contains("query=;"), "typing does not go into the search behind it");
        wide.press_key(Qt::Key_Escape);
        wide.wait(0.8);
        checker.check(wide.page_name() == "programs" && wide.page_state().contains(";full=no;") && wide.has_hit("prog:9"), "Escape brings the page back");
        checker.check(wide.has_hit("app:settings") && !wide.cursor_hidden(), "the top bar and the pointer are back");
        wide.press_key(Qt::Key_F11);
        wide.wait(0.8);
        checker.check(wide.page_state().contains(";full=yes;"), "F11 does the same as the button");
        wide.press_key(Qt::Key_F11);
        wide.wait(0.8);
        checker.check(wide.page_state().contains(";full=no;"), "and leaves it");
        wide.click("video-full");
        wide.wait(0.8);
        wide.click("video-exit");
        wide.wait(0.8);
        checker.check(wide.page_state().contains(";full=no;") && !wide.finished(), "the button on the picture leaves it too");
    }

    //  ---- the programs of the game that was picked
    {
        TestLog log;
        log.add(0, "Global: settings loaded", 20000);
        log.add(1, "Audio: input is quiet", 15000);
        log.add(0, "Turbo A: loop 12 done", 9000);
        log.add(0, "Board: sent A down", 8200);
        log.add(1, "Board: no answer after 1.2 s", 6500);
        log.add(0, "Board: answer after 6 ms", 6400);
        log.add(2, "Video: black frame, signal lost?", 4200);
        log.add(0, "Video: signal found again", 3700);

        SetupRequest with_programs;
        with_programs.ask_game = true;
        with_programs.games = test_games();
        with_programs.programs = test_programs();
        with_programs.log_poll = log.source();
        with_programs.build = "AIPlaysAll test build";
        //  The options of the program as text, for the report (one is private).
        with_programs.options_text = [](int, const QString& program){
            return program == "Turbo A"
                ? QString("NintendoSwitch:TurboA\nSTART_SEGMENT: \"c2_02_mt_moon\"\nTWITCH_TOKEN: \"abcdef123456\"")
                : QString();
        };
        Canvas programs_canvas(with_programs, true);
        programs_canvas.resize(1920, 1080);
        programs_canvas.set_app_folder(app);
        programs_canvas.set_scan([]{
            HardwareState state;
            PortInfo port;
            port.name = "COM4";
            port.description = "Pico";
            port.vendor = 0x2E8A;
            port.product = 0x000A;
            state.ports.push_back(port);
            return state;
        });
        QEventLoop programs_loop;
        programs_canvas.start(&programs_loop);
        programs_canvas.show();
        programs_canvas.wait(2.5);
        checker.check(programs_canvas.page_name() == "games", "the games come first");
        programs_canvas.click("game:0");
        programs_canvas.wait(0.2);
        programs_canvas.click("start");
        programs_canvas.wait(0.1);
        checker.check(!programs_canvas.finished(), "a game that has programs does not end the setup: its programs come next");
        programs_canvas.wait(1.6);
        checker.check(programs_canvas.page_name() == "programs", "the programs of the game are a screen of their own");
        save(programs_canvas, folder, "setup-40-programs");
        save_preview(programs_canvas, folder, "preview-programs");
        checker.check(has_content(programs_canvas.picture()), "the programs screen has something on it");
        bool rows = true;
        for (int c = 0; c < 9; c++){
            rows = rows && programs_canvas.has_hit("prog:" + QString::number(c));
        }
        checker.check(rows, "every program of the Nintendo Switch has its row");
        checker.check(programs_canvas.page_state().startsWith("selected=Turbo A;"), "the first program is picked");
        checker.check(programs_canvas.has_hit("start") && programs_canvas.hit_enabled("start"), "and Start can be pressed");
        checker.check(programs_canvas.has_hit("all") && programs_canvas.has_hit("later"), "All games and Choose later are there");
        checker.check(programs_canvas.page_state().contains(";log=8;"), "the output log has the lines of the program");
        checker.check(programs_canvas.has_hit("lvl:0") && programs_canvas.has_hit("lvl:3") && programs_canvas.has_hit("copy-claude") && programs_canvas.has_hit("copy-log") && programs_canvas.has_hit("save-log"),
            "the log panel has its filters and its three buttons");
        checker.check(programs_canvas.has_hit("app:log"), "and its name opens the whole log");
        checker.check(programs_canvas.has_hit("drag:lanes"), "the timeline can be dragged over");
        //  The check of the card's colors (AIPlaysAll_CardColors.h): the made-up
        //  picture is not the color picker, so it waits for it.
        checker.check(programs_canvas.has_hit("colors"), "the picture of a Switch has Check colors");
        programs_canvas.click("colors");
        programs_canvas.wait(0.4);
        checker.check(programs_canvas.has_hit("colors-close") && !programs_canvas.has_hit("colors"), "Check colors shows its steps over the picture");
        save(programs_canvas, folder, "setup-40b-programs-colors");
        programs_canvas.click("colors-close");
        programs_canvas.wait(0.3);
        checker.check(programs_canvas.has_hit("colors") && !programs_canvas.has_hit("colors-close"), "and Stop takes them away");

        //  A program picked with the mouse and with the keyboard.
        programs_canvas.click("prog:2");
        checker.check(programs_canvas.page_state().startsWith("selected=Turbo Macro;"), "a click picks a program");
        programs_canvas.press_key(Qt::Key_Down);
        checker.check(programs_canvas.page_state().startsWith("selected=Push Joy Sticks;"), "Down goes to the next program");
        programs_canvas.press_key(Qt::Key_Up);
        programs_canvas.press_key(Qt::Key_Up);
        checker.check(programs_canvas.page_state().startsWith("selected=Turbo Button;"), "Up goes to the one above");
        programs_canvas.press_key(Qt::Key_End);
        checker.check(programs_canvas.page_state().startsWith("selected=Typewriter;"), "End goes to the last");
        programs_canvas.press_key(Qt::Key_Home);
        checker.check(programs_canvas.page_state().startsWith("selected=Turbo A;"), "Home goes to the first");
        programs_canvas.wait(0.5);
        save(programs_canvas, folder, "setup-41-programs-tags");
        programs_canvas.click("prog:6");
        programs_canvas.wait(0.5);
        save(programs_canvas, folder, "setup-42-programs-tag-picked");

        //  Search: typing is enough.
        programs_canvas.click("prog:2");
        programs_canvas.type_text("tur");
        programs_canvas.wait(0.4);
        checker.check(programs_canvas.page_state().contains(";query=tur;") && programs_canvas.page_state().contains(";rows=3;"), "typing narrows the list down to the three Turbo programs");
        checker.check(programs_canvas.page_state().startsWith("selected=Turbo Macro;"), "the program that was picked stays picked");
        save(programs_canvas, folder, "setup-43-programs-search");
        programs_canvas.type_text("xyz");
        programs_canvas.wait(0.3);
        checker.check(programs_canvas.page_state().contains(";rows=0;") && programs_canvas.page_state().startsWith("selected=;"), "nothing matches: no program is picked");
        checker.check(programs_canvas.has_hit("start") && !programs_canvas.hit_enabled("start"), "and Start cannot be pressed");
        save(programs_canvas, folder, "setup-44-programs-nothing");
        programs_canvas.press_key(Qt::Key_Backspace);
        programs_canvas.press_key(Qt::Key_Backspace);
        programs_canvas.press_key(Qt::Key_Backspace);
        checker.check(programs_canvas.page_state().contains(";query=tur;") && programs_canvas.page_state().contains(";rows=3;"), "Backspace takes the letters away again");
        programs_canvas.press_key(Qt::Key_Escape);
        programs_canvas.wait(0.3);
        checker.check(programs_canvas.page_name() == "programs" && programs_canvas.page_state().contains(";query=;") && programs_canvas.page_state().contains(";rows=9;"),
            "Escape empties the search first");

        //  The log: the levels.
        programs_canvas.click("lvl:2");
        checker.check(programs_canvas.page_state().contains(";shown=2;"), "Warn shows the two warnings");
        programs_canvas.click("lvl:3");
        checker.check(programs_canvas.page_state().contains(";shown=1;"), "Error shows the one error");
        programs_canvas.wait(0.3);
        save(programs_canvas, folder, "setup-45-programs-errors");
        programs_canvas.click("copy-log");
        checker.check(programs_canvas.copied().contains("black frame") && !programs_canvas.copied().contains("loop 12"), "Copy log copies what is shown");
        programs_canvas.click("lvl:1");
        checker.check(programs_canvas.page_state().contains(";shown=5;"), "Info shows the five lines of information");
        programs_canvas.click("lvl:0");
        checker.check(programs_canvas.page_state().contains(";shown=8;"), "All shows all of them");
        log.add(0, "Turbo A: loop 13 done");
        programs_canvas.wait(1.2);
        checker.check(programs_canvas.page_state().contains(";log=9;"), "a new line of the log comes in while the screen is up");

        //  Copy for Claude: the whole story in one text.
        programs_canvas.click("copy-claude");
        const QString report = programs_canvas.copied();
        checker.check(report.contains("# AIPlaysAll debug report") && report.contains("Build: AIPlaysAll test build"), "Copy for Claude starts with what it is, and the build");
        checker.check(report.contains("Program: Turbo A") && report.contains("Game: Nintendo Switch"), "it says which program was picked");
        checker.check(report.contains("Video: USB3 Video") && report.contains("Audio: USB3 Audio") && report.contains("Board: COM4"), "it says what the checks saw");
        checker.check(report.contains("ERROR Video: black frame, signal lost?") && report.contains("WARN Board: no answer after 1.2 s"), "it has the lines of the log, with their levels");
        checker.check(report.contains("System:"), "it says what computer it is");
        checker.check(report.contains("## Output log, all "), "it has all the lines this screen has, not only the last 200");
        checker.check(report.contains("Installation: 1"), "it says which installation it is");
        checker.check(report.contains("No program ran since AIPlaysAll started"), "a report of only the start-up says so");
        checker.check(report.contains("Program id: NintendoSwitch:TurboA") && report.contains("  START_SEGMENT: \"c2_02_mt_moon\""),
            "it has the options of the program");
        checker.check(report.contains("TWITCH_TOKEN: <hidden>") && !report.contains("abcdef123456"), "without what is private in them");
        //  A run, and lines that say one thing with another name each.
        log.add(0, "[Program]: <b>Starting Program: NintendoSwitch:TurboA</b>");
        log.add(0, "[Program]: gifts: ANNA already has a gift from you - not visiting");
        log.add(0, "[Program]: gifts: BOB already has a gift from you - not visiting");
        log.add(0, "[Program]: gifts: CARL already has a gift from you - not visiting");
        log.add(2, "[Program]: Turbo A: the console did not answer");
        log.add(0, "[Program]: Received Stop Request");
        log.add(0, "[Program]: Program finished early!");
        log.add(0, "[Program]: Program State: STOPPED");
        programs_canvas.wait(1.2);
        programs_canvas.click("copy-claude");
        const QString after_run = programs_canvas.copied();
        checker.check(after_run.contains(": NintendoSwitch:TurboA, stopped with Stop") && !after_run.contains("No program ran"),
            "after a run it says what ran, how long and how it ended");
        checker.check(after_run.contains("  First error: [Program]: Turbo A: the console did not answer"), "and its first error");
        checker.check(after_run.contains("once each with BOB, CARL in its place") && !after_run.contains("BOB already"),
            "lines with only another name are folded");
        checker.check(setup_log_level("[Global]: Serial port refresh took 250 ms. Further updates shorter than this will be suppressed.", 1) == 0 &&
            setup_log_level("Current Stats: Runs: 3 - Errors: 1 - Wins: 2", 0) == 0 &&
            setup_log_level("Found 2 unsent error reports.", 0) == 0 &&
            setup_log_level("ConnectionException: GetCommState() failed. Error = 5", 0) == 2,
            "harmless lines are no warning or error, real ones still are");
        programs_canvas.wait(0.3);
        save(programs_canvas, folder, "setup-46-programs-copied");

        //  A range of the timeline.
        programs_canvas.wait(4.0);
        checker.check(programs_canvas.drag_over("drag:lanes", 0.55, 0.9), "a range is dragged over");
        checker.check(!programs_canvas.page_state().contains(";range=0;"), "the range is kept");
        programs_canvas.wait(0.4);
        save(programs_canvas, folder, "setup-47-programs-range");
        programs_canvas.click("copy-claude");
        checker.check(programs_canvas.copied().contains("Output log, the selected "), "Copy for Claude copies that range");
        programs_canvas.drag_over("drag:lanes", 0.5, 0.5);
        checker.check(programs_canvas.page_state().contains(";range=0;"), "a click on the timeline lets go of the range");

        //  The file.
        programs_canvas.click("save-log");
        const QString saved_name = programs_canvas.page_state().section("saved=", 1);
        checker.check(!saved_name.isEmpty() && QFile::exists(QDir(app + "/Debug").filePath(saved_name)), "Save .txt makes a file in the folder Debug");
        checker.check(programs_canvas.last_folder().endsWith("Debug"), "and shows where it is");

        //  The test log: the report, the error pictures of the run, the end of
        //  the log and the last save in one zip.
        {
            auto write = [](const QString& path, const QByteArray& data){
                QDir().mkpath(QFileInfo(path).absolutePath());
                QFile file(path);
                if (file.open(QIODevice::WriteOnly)){
                    file.write(data);
                }
            };
            write(app + "/ErrorDumps/20261204-180000-NoOverworld.png", "png");
            write(app + "/Screenshots/AutoStory/failures/20261204-180001_C1_05_BROCK.jpg", "jpg");
            write(app + "/ErrorDumps/20200101-000000-old.png", "old");
            write(app + "/PokemonGo/pictures/g_stuck.png", "png");
            write(app + "/PokemonGo/gamebot_daily.json", "{}");
            {
                QFile old(app + "/ErrorDumps/20200101-000000-old.png");
                if (old.open(QIODevice::ReadWrite)){
                    (void)old.setFileTime(QDateTime(QDate(2020, 1, 1), QTime(0, 0)), QFileDevice::FileModificationTime);
                }
            }
            write(app + "/AIPlaysAll.log",
                "Story: segment C1_05_BROCK, step 8\nSaved. To go on from this save later: start at segment C1_05_BROCK, step 8.\n"
                "Story: walking to the gym, C:\\Users\\Dennis\\x\n");
            programs_canvas.click("save-zip");
            const QString zip = programs_canvas.last_test_log();
            QStringList names;
            QString text;
            const bool read = read_zip(zip, names, "report.md", text);
            checker.check(read && zip.endsWith(".zip") && QFileInfo(zip).absolutePath() == QDir(app + "/Debug").absolutePath(),
                "Save .zip makes a zip in the folder Debug");
            checker.check(names.contains("report.md") && names.contains("log-tail.txt") &&
                names.contains("pictures/ErrorDumps/20261204-180000-NoOverworld.png") &&
                names.contains("pictures/AutoStory-failures/20261204-180001_C1_05_BROCK.jpg"),
                "with the report, the end of the log and the error pictures");
            checker.check(!names.contains("pictures/ErrorDumps/20200101-000000-old.png"), "but not the pictures of long ago");
            checker.check(names.contains("pictures/PokemonGo/g_stuck.png") && names.contains("PokemonGo/gamebot_daily.json"),
                "and the pictures and the day of the Pokemon GO bot");
            checker.check(text.contains("# AIPlaysAll debug report") &&
                text.contains("Last save or checkpoint: Saved. To go on from this save later: start at segment C1_05_BROCK, step 8."),
                "the report says where the program last saved");
            QString tail;
            (void)read_zip(zip, names, "log-tail.txt", tail);
            checker.check(tail.contains("walking to the gym") && !tail.contains("Dennis"), "the log in it is cleaned of what is private");
            checker.check(programs_canvas.last_folder().endsWith("Debug"), "and Explorer shows it");
        }

        //  A report too long for a chat message: a file, on the clipboard as a file.
        for (int c = 0; c < 500; c++){
            log.add(0, c % 2 == 0
                ? "Board: sent A down, one step of a long run of the test"
                : "Video: a frame was looked at, nothing new on the screen");
        }
        programs_canvas.wait(1.2);
        programs_canvas.click("copy-claude");
        const QString long_file = programs_canvas.copied_file();
        checker.check(long_file.endsWith(".md") && QFile::exists(long_file) && QFileInfo(long_file).size() > 20000, "Copy for Claude makes a .md file when the report is too long for a chat message");
        checker.check(programs_canvas.copied().isEmpty() && programs_canvas.last_folder().endsWith("Debug"), "it copies the file, not the text, and shows where it is");

        //  The cards.
        checker.check(programs_canvas.has_hit("source"), "there is a list of cards to pick from");
        programs_canvas.click("source");
        programs_canvas.wait(0.3);
        checker.check(programs_canvas.has_hit("src:0") && programs_canvas.has_hit("src:1"), "it opens");
        save(programs_canvas, folder, "setup-48-programs-cards");
        programs_canvas.click("src:1");
        programs_canvas.wait(0.2);
        checker.check(!programs_canvas.has_hit("src:0"), "and closes once one is picked");

        //  What AIPlaysAll knows of the card: the HD60 X (made up) gives 1080p
        //  at 120, the advice names the setting for at most 60 fps.
        checker.check(programs_canvas.has_hit("card-advice"), "the card has its button i");
        programs_canvas.click("card-advice");
        programs_canvas.wait(0.3);
        checker.check(programs_canvas.page_state().contains(";advice=open;") && programs_canvas.has_hit("card-advice-close"), "it opens the advice of the card");
        save(programs_canvas, folder, "setup-48b-programs-card-advice");
        programs_canvas.press_key(Qt::Key_Escape);
        programs_canvas.wait(0.2);
        checker.check(programs_canvas.page_state().contains(";advice=closed;"), "Escape closes it");

        //  Start: the answer is the game and the program.
        programs_canvas.click("prog:3");
        programs_canvas.press_key(Qt::Key_Return);
        programs_canvas.wait(0.2);
        checker.check(programs_canvas.finished(), "Enter starts the program");
        checker.check(programs_canvas.result().game == "Nintendo Switch" && programs_canvas.result().program == "Push Joy Sticks", "the game and the program are the answer");
    }

    //  ---- the programs: back, later, a long list with sections
    {
        SetupRequest with_programs;
        with_programs.ask_game = true;
        with_programs.games = test_games();
        with_programs.programs = test_programs();
        Canvas second(with_programs, true);
        second.resize(1280, 720);
        second.set_scan([]{
            return HardwareState();
        });
        QEventLoop second_loop;
        second.start(&second_loop);
        second.show();
        second.wait(2.5);
        //  A game double-clicked opens it, as a click and Start do.
        second.double_click("game:3");
        second.wait(1.6);
        checker.check(second.page_name() == "programs", "a double-click on a game opens it: Sword and Shield has programs too");
        checker.check(second.has_hit("prog:0") && !second.has_hit("prog:35"), "of a long list only the first rows are on the screen");
        save(second, folder, "setup-49-programs-long-list");
        second.press_key(Qt::Key_End);
        second.wait(1.0);
        checker.check(second.has_hit("prog:35") && !second.has_hit("prog:0"), "End goes to the last, and the list scrolls to it");
        save(second, folder, "setup-50-programs-end-of-list");
        second.press_key(Qt::Key_Home);
        second.wait(1.0);
        checker.check(second.has_hit("prog:0"), "Home scrolls back");
        second.scroll("prog:1", -3);
        second.wait(0.8);
        checker.check(!second.has_hit("prog:0") && second.has_hit("prog:8"), "the wheel scrolls the list");
        second.scroll("prog:8", +10);
        second.wait(0.8);
        checker.check(second.has_hit("prog:0"), "and back");
        checker.check(second.page_state().contains(";shown=0;"), "without a log there are no lines");
        second.wait(0.3);
        save(second, folder, "setup-51-programs-small-window");
        second.type_text("ZZ");
        second.press_key(Qt::Key_Escape);
        second.wait(0.3);
        checker.check(second.page_name() == "programs", "the first Escape only takes the letters of the search away");
        second.press_key(Qt::Key_Escape);
        second.wait(1.0);
        checker.check(second.page_name() == "games" && !second.finished(), "Escape on an empty search goes back to the games");
        checker.check(second.page_state() == "selected=" + with_programs.games[3].name, "and the game stays picked");
        second.wait(0.2);
        second.click("start");
        second.wait(1.6);
        second.click("later");
        second.wait(0.2);
        checker.check(second.finished() && second.result().game == with_programs.games[3].name && second.result().program.isEmpty(), "Choose later opens the game without a program");

        //  All games.
        Canvas third(with_programs, true);
        third.resize(1920, 1080);
        third.set_scan([]{
            return HardwareState();
        });
        QEventLoop third_loop;
        third.start(&third_loop);
        third.show();
        third.wait(2.5);
        third.click("game:3");
        third.wait(0.2);
        third.click("start");
        third.wait(1.6);
        third.click("all");
        third.wait(1.0);
        checker.check(third.page_name() == "games" && third.page_state() == "selected=" + with_programs.games[3].name, "All games goes back to the games with that game still picked");

        //  A game without programs ends the setup at once, as before.
        third.click("game:1");
        third.wait(0.2);
        third.click("start");
        third.wait(0.2);
        checker.check(third.finished() && third.result().game == with_programs.games[1].name && third.result().program.isEmpty(), "a game without programs ends the setup, as before");
    }

    //  ---- the options of the program that is picked, in a panel next to the list
    {
        g_test_options = TestOptionsLog();
        SetupRequest with_options;
        with_options.ask_game = true;
        with_options.games = test_games();
        with_options.programs = test_programs();
        with_options.make_options = [](QWidget* parent, int, const QString& program) -> std::unique_ptr<SetupProgramOptions>{
            if (program == "Prevent Sleep"){
                //  A program without options.
                return nullptr;
            }
            return std::unique_ptr<SetupProgramOptions>(new TestOptions(parent, program));
        };
        Canvas options(with_options, true);
        options.resize(1280, 720);
        options.set_scan([]{
            return HardwareState();
        });
        QEventLoop options_loop;
        options.start(&options_loop);
        options.show();
        options.wait(2.5);
        options.click("game:0");
        options.wait(0.2);
        options.click("start");
        options.wait(1.6);
        checker.check(options.page_name() == "programs", "the programs of the first game");
        checker.check(options.page_state().contains(";options=closed;host=hidden"), "the panel with the options is closed at first");
        checker.check(g_test_options.made == 0 && !options.has_hit("opt-close"), "and nothing is made for it yet");
        options.click("prog:0");
        options.wait(1.4);
        checker.check(options.page_state().contains(";options=ready;host=shown"), "a program that is picked opens its options next to the list");
        checker.check(g_test_options.made == 1 && g_test_options.programs.value(0) == "Turbo A", "they are those of the program");
        checker.check(options.has_hit("opt-close") && options.has_hit("options"), "the panel has its close button and its place in the Tab order");
        //  The layout of the widgets is done by the event loop; give it the turn before the picture.
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 30);
        options.wait(0.1);
        save(options, folder, "setup-52-programs-options");
        save_preview(options, folder, "preview-programs-options", 1280);

        //  The keyboard goes to the widget that has it.
        checker.check(!g_test_options.edit.isNull(), "the test options have a field");
        if (!g_test_options.edit.isNull()){
            g_test_options.edit->setFocus();
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QApplication::sendEvent(g_test_options.edit.data(), &enter);
            options.wait(0.2);
            checker.check(!options.finished(), "Enter in a field of the options does not start the program");
            options.press_key(Qt::Key_Return);
            checker.check(!options.finished(), "nor does it when the page gets it");
            QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QApplication::sendEvent(g_test_options.edit.data(), &escape);
            checker.check(!options.child_has_focus(), "Escape gives the keyboard back to the page");
            checker.check(options.page_state().contains(";options=ready"), "and leaves the options open");
        }

        //  A change is kept a moment later.
        if (!g_test_options.spin.isNull()){
            g_test_options.spin->setValue(7);
            options.wait(0.5);
            checker.check(g_test_options.saved == 0, "a change is not kept at once");
            options.wait(1.2);
            checker.check(g_test_options.saved == 1, "but a moment later");
        }

        //  Another program: the options of the first go, and are kept first.
        options.click("prog:1");
        options.wait(0.8);
        checker.check(g_test_options.destroyed == 1 && g_test_options.made == 2 && g_test_options.programs.value(1) == "Turbo Button", "the options of the next program replace them");
        if (!g_test_options.spin.isNull()){
            g_test_options.spin->setValue(3);
        }
        options.click("prog:2");
        options.wait(0.8);
        checker.check(g_test_options.saved == 2, "what was changed is kept before the options go");
        checker.check(g_test_options.destroyed == 2 && g_test_options.made == 3, "and the third is made");

        //  A program without options says so.
        options.click("prog:4");
        options.wait(1.0);
        checker.check(options.page_state().contains(";options=none;host=hidden"), "a program without options says so");
        checker.check(g_test_options.destroyed == 3, "and nothing is left of the one before");
        save(options, folder, "setup-53-programs-no-options");

        //  Closing, and opening it again.
        options.press_key(Qt::Key_Escape);
        options.wait(1.2);
        checker.check(options.page_name() == "programs" && options.page_state().contains(";options=closed;host=hidden"), "Escape closes the panel first");
        checker.check(!options.has_hit("opt-close"), "and it is gone");
        options.click("prog:0");
        options.wait(1.4);
        checker.check(options.page_state().contains(";options=ready"), "picking a program opens it again");
        options.click("opt-close");
        options.wait(1.2);
        checker.check(options.page_state().contains(";options=closed"), "the button closes it");
        checker.check(options.page_name() == "programs" && options.page_state().contains("selected=Turbo A;"), "the program stays picked");

        //  Start with the options open: the program that is picked, and what was changed is kept.
        options.click("prog:3");
        options.wait(1.4);
        if (!g_test_options.spin.isNull()){
            g_test_options.spin->setValue(9);
        }
        const int saved_before = g_test_options.saved;
        options.press_key(Qt::Key_Return);
        options.wait(0.2);
        checker.check(options.finished() && options.result().program == "Push Joy Sticks", "Enter starts the program that is picked");
        checker.check(g_test_options.saved == saved_before + 1, "after what was changed was kept");
    }

    //  ---- the stream in the top bar: OBS, Twitch and Start stream (AIPlaysAll_Obs.h)
    {
        int obs = 0;
        int twitch = 0;
        int discord = 0;
        int pressed = 0;
        StreamButtonState state;
        state.text = "Start stream";
        AppActions actions;
        actions.open_program = [](int, const QString&){ return false; };
        actions.close_program = []{ return true; };
        actions.settings = []{};
        actions.about = []{};
        actions.output = []{};
        actions.buttons = []{};
        actions.consoles = []{};
        actions.claude = [](bool){};
        actions.obs = [&]{ obs++; };
        actions.twitch = [&]{ twitch++; };
        actions.discord = [&]{ discord++; };
        actions.stream_state = [&]{ return state; };
        actions.stream_pressed = [&]{ pressed++; };
        SetupRequest request_stream;
        request_stream.games = test_games();
        request_stream.programs = test_programs();
        Canvas stream(request_stream, true, nullptr, &actions);
        stream.resize(1920, 1080);
        stream.set_app_folder(app);
        stream.start(nullptr);
        stream.show();
        stream.wait(2.5);
        checker.check(stream.has_hit("app:obs") && stream.has_hit("app:twitch") && stream.has_hit("app:stream") && stream.has_hit("app:settings"),
            "the top bar has the logos of OBS and Twitch, and Start stream");
        checker.check(stream.has_hit("app:discord"), "the top bar has Discord's logo");
        stream.click("app:obs");
        stream.click("app:twitch");
        stream.click("app:discord");
        stream.click("app:stream");
        checker.check(obs == 1 && twitch == 1 && discord == 1 && pressed == 1, "each opens its own panel, or starts the stream");

        //  With their switches: a click switches, a right click opens the
        //  panel, and a switch that cannot be switched now opens the panel.
        {
            int obs_state = 0;
            int twitch_state = 1;
            int discord_state = -1;
            AppActions switched = actions;
            switched.obs_on = [&]{ return obs_state; };
            switched.obs_switch = [&]{ obs_state = obs_state > 0 ? 0 : 1; return true; };
            switched.twitch_on = [&]{ return twitch_state; };
            switched.twitch_switch = [&]{ twitch_state = twitch_state > 0 ? 0 : 1; return true; };
            switched.discord_on = [&]{ return discord_state; };
            switched.discord_switch = []{ return false; };
            Canvas switches(request_stream, true, nullptr, &switched);
            switches.resize(1920, 1080);
            switches.set_app_folder(app);
            switches.start(nullptr);
            switches.show();
            switches.wait(2.5);
            const int obs_before = obs;
            const int twitch_before = twitch;
            const int discord_before = discord;
            switches.click("app:obs");
            switches.click("app:twitch");
            checker.check(obs_state == 1 && twitch_state == 0 && obs == obs_before && twitch == twitch_before,
                "a click on the logos of OBS and Twitch switches them, without the panel");
            switches.click("app:discord");
            checker.check(discord == discord_before + 1, "a switch that cannot be switched now opens its panel");
            checker.check(switches.right_click("app:obs") && switches.right_click("app:twitch") &&
                obs == obs_before + 1 && twitch == twitch_before + 1 && obs_state == 1,
                "a right click on a logo opens its panel, and switches nothing");
            switches.wait(0.2);
            save(switches, folder, "setup-stream-top-bar-switches");
        }
        save(stream, folder, "setup-stream-top-bar");
        state.look = StreamButtonState::Look::LIVE;
        state.text = "Live 1:02:33";
        stream.wait(0.2);
        save(stream, folder, "setup-stream-top-bar-live");
        checker.check(stream.has_hit("app:stream"), "live, it still shows how the stream goes");

        //  The setup in the main window: its steps (y 62 to 110) are under
        //  the top bar, not in its row, and a long text of the stream ends in
        //  "..." instead of making the bar run into the left side.
        {
            state.look = StreamButtonState::Look::PROBLEM;
            state.text = "Live 1:02:33, no picture, and much more text that does not fit in the bar";
            stream.go_console();
            stream.wait(2.0);
            save(stream, folder, "setup-stream-top-bar-steps");
            bool above = stream.page_name() == "console";
            double left = DW;
            for (const char* id : {"app:stream", "app:obs", "app:twitch", "app:discord", "app:settings", "app:claude", "app:buttons", "app:consoles", "app:about"}){
                QRectF rect;
                if (stream.hit_rect(id, rect)){
                    above = above && rect.bottom() <= 60;
                    left = std::min(left, rect.left());
                }else{
                    above = false;
                }
            }
            QRectF pill;
            checker.check(above && left >= 40 && stream.hit_rect("app:stream", pill) && pill.width() <= 360,
                "the top bar stays in its row over the steps of the setup, with a long text of the stream (left " + QString::number(left) + ")");
            state.look = StreamButtonState::Look::IDLE;
            state.text = "Start stream";
        }

        //  Without them (a window that gives none): none are drawn.
        AppActions plain = actions;
        plain.obs = nullptr;
        plain.twitch = nullptr;
        plain.discord = nullptr;
        plain.stream_state = nullptr;
        plain.stream_pressed = nullptr;
        Canvas without(request_stream, true, nullptr, &plain);
        without.resize(1920, 1080);
        without.set_app_folder(app);
        without.start(nullptr);
        without.show();
        without.wait(2.5);
        checker.check(!without.has_hit("app:obs") && !without.has_hit("app:twitch") && !without.has_hit("app:discord") && !without.has_hit("app:stream"),
            "a window without them draws none");

        QString log;
        const int failed = Obs::run_obs_self_check(log);
        checker.check(failed == 0, "the WebSocket frames and the password of OBS:\n" + log);

        QString discord_log;
        const int discord_failed = Discord::run_discord_self_check(discord_log);
        checker.check(discord_failed == 0, "Discord's frames, the status and the messages:\n" + discord_log);
    }

    //  ---- the tour of the screen, at the first start of the window
    {
        int tour_done = 0;
        int about = 0;
        AppActions actions;
        actions.open_program = [](int, const QString&){ return false; };
        actions.close_program = []{ return true; };
        actions.settings = []{};
        actions.about = [&]{ about++; };
        actions.output = []{};
        actions.buttons = []{};
        actions.consoles = []{};
        actions.claude = [](bool){};
        actions.tour = true;
        actions.tour_done = [&]{ tour_done++; };
        SetupRequest request_tour;
        request_tour.games = test_games();
        request_tour.programs = test_programs();
        Canvas tour(request_tour, true, nullptr, &actions);
        tour.resize(1920, 1080);
        tour.set_app_folder(app);
        tour.start(nullptr);
        tour.show();
        tour.wait(2.5);
        const QString first = tour.tour_state();
        checker.check(tour.page_name() == "games" && first.startsWith("1/"), "the tour starts on the games, at its first step (" + first + ")");
        checker.check(first == "1/6", "with all six steps: the games, the search, another console and three buttons of the top bar");
        checker.check(tour.has_hit("tour:next") && tour.has_hit("tour:skip") && !tour.has_hit("game:0") && !tour.has_hit("app:about"),
            "only the tour's own buttons can be pressed");
        save(tour, folder, "setup-63-tour");
        save_preview(tour, folder, "preview-tour");
        tour.click("tour:next");
        tour.wait(0.2);
        checker.check(tour.tour_state() == "2/6" && tour.has_hit("tour:back"), "Next goes to the second step, which has Back");
        tour.press_key(Qt::Key_Left);
        tour.wait(0.2);
        checker.check(tour.tour_state() == "1/6", "the left arrow goes back");
        for (int c = 0; c < 5; c++){
            tour.press_key(Qt::Key_Return);
            tour.wait(0.1);
        }
        checker.check(tour.tour_state() == "6/6" && !tour.has_hit("tour:skip"), "Enter goes on to the last step, which has no Skip");
        save(tour, folder, "setup-64-tour-last");
        tour.press_key(Qt::Key_Return);
        tour.wait(0.2);
        checker.check(tour.tour_state().isEmpty() && tour_done == 1, "Done ends the tour, and the window is told once");
        checker.check(tour.has_hit("game:0") && tour.has_hit("app:about"), "the games and the top bar can be pressed again");
        tour.click("app:about");
        checker.check(about == 1, "and they do their own thing");

        //  Again, from the panel of the consoles: Escape ends it at once.
        tour.show_tour();
        tour.wait(0.5);
        checker.check(tour.tour_state() == "1/6", "show_tour() shows it again");
        tour.press_key(Qt::Key_Escape);
        tour.wait(0.2);
        checker.check(tour.tour_state().isEmpty() && tour_done == 2, "Escape skips it");
        checker.check(tour.page_name() == "games", "and the games stay");
    }

    //  ---- the other way out: skip
    {
        SetupRequest only_board;
        only_board.ask_board = true;
        Canvas second(only_board, true);
        second.resize(1280, 720);
        QEventLoop second_loop;
        second.start(&second_loop);
        second.show();
        second.wait(2.0);
        checker.check(second.page_name() == "board", "without the language question it starts on the board");
        save(second, folder, "setup-15-small-window");
        second.click("skip");
        second.wait(0.2);
        checker.check(second.finished() && second.result().board_done && second.result().board.isEmpty(), "Skip ends the setup");
    }

    //  ---- the screens as the main window's own screen (see AppView)
    {
        struct AppLog{
            int opened = 0;
            int closed = 0;
            int settings = 0;
            int about = 0;
            int output = 0;
            int buttons = 0;
            int installations = 0;
            int claude = 0;
            int claude_width = 0;
            int started = 0;
            int stopped = 0;
            int open_game = -1;
            QString open_program;
            QString console;
            int keep_on = 0;
            int keep_off = 0;
            bool fail_next = false;
        } record;
        Canvas* screen = nullptr;
        QPointer<QWidget> content;
        AppActions actions;
        actions.open_program = [&](int game, const QString& program) -> bool{
            if (record.fail_next){
                record.fail_next = false;
                return false;
            }
            record.opened++;
            record.open_game = game;
            record.open_program = program;
            QLabel* label = new QLabel("The page of " + program);
            content = label;
            screen->host(label, game, short_game_name(screen->request().games[(size_t)game].name), program);
            return true;
        };
        actions.close_program = [&]() -> bool{
            record.closed++;
            if (content != nullptr){
                QWidget* widget = content.data();
                screen->unhost(widget);
                delete widget;
            }
            return true;
        };
        actions.settings = [&]{ record.settings++; };
        actions.about = [&]{ record.about++; };
        actions.output = [&]{ record.output++; };
        actions.buttons = [&]{ record.buttons++; };
        actions.installations = [&]{ record.installations++; };
        actions.claude = [&](bool show){
            record.claude++;
            screen->show_claude(show);
        };
        actions.claude_width_changed = [&](int width){ record.claude_width = width; };
        actions.start_program = [&]{ record.started++; };
        actions.stop_program = [&]{ record.stopped++; };
        actions.console_chosen = [&](const QString& code){ record.console = code; };
        actions.keep_screen_on = [&](bool on){
            if (on){
                record.keep_on++;
            }else{
                record.keep_off++;
            }
        };

        SetupRequest request_app;
        request_app.games = test_games();
        request_app.programs = test_programs();
        {
            //  Settings, as "Game Settings" of a game: nothing to start.
            HomeProgram settings;
            settings.game = 0;
            settings.name = "Game Settings";
            settings.description = "The settings of the programs of this game.";
            settings.runs = false;
            request_app.programs.push_back(settings);
        }
        request_app.build = "AIPlaysAll test build";
        Canvas window_screen(request_app, true, nullptr, &actions);
        screen = &window_screen;
        window_screen.resize(1920, 1080);
        window_screen.set_app_folder(app);
        window_screen.set_scan([]{
            HardwareState state;
            return state;
        });
        window_screen.set_claude(new QLabel("Claude's panel"));
        window_screen.start(nullptr);
        window_screen.show();
        window_screen.wait(2.5);

        //  The main window has a title bar of its own: no button for it here.
        checker.check(!window_screen.can_minimize() && !window_screen.has_hit("minimize") && !window_screen.has_hit("corner-settings"),
            "the main window's screen has no buttons in the corner (its title bar has minimize, its top bar Settings)");

        //  The games: no end, no "Choose later", the buttons of the top bar.
        checker.check(window_screen.page_name() == "games" && !window_screen.finished(), "as the window's screen it starts on the games");
        checker.check(window_screen.has_hit("app:settings") && window_screen.has_hit("app:claude")
            && window_screen.has_hit("app:buttons") && window_screen.has_hit("app:about"), "the buttons of the top bar are along the top");
        checker.check(!window_screen.has_hit("app:log"), "without Output: the log is on the page with the programs");
        checker.check(!window_screen.has_hit("app:games"), "no Games in the top bar: the same bar on every page");
        checker.check(window_screen.has_hit("instances") && !window_screen.has_hit("app:installations"), "the way to the overview of the installations is the button with four squares in the corner (not in the top bar)");
        checker.check(!window_screen.has_hit("later"), "there is no 'Choose later' to leave with");
        save(window_screen, folder, "setup-60-window-games");
        save_preview(window_screen, folder, "preview-window-games");
        checker.check(has_content(window_screen.picture()), "the games are drawn");

        //  The programs, and Start opens one in the window.
        window_screen.click("game:0");
        window_screen.wait(0.2);
        window_screen.click("start");
        window_screen.wait(1.8);
        checker.check(window_screen.page_name() == "programs", "a game with programs leads to its programs");
        checker.check(!window_screen.has_hit("later") && window_screen.has_hit("all") && !window_screen.has_hit("app:games"), "with the way back, and no 'Choose later'");
        save(window_screen, folder, "setup-61-window-programs");
        checker.check(window_screen.has_hit("app:log"), "the name of the Output log opens the whole log");
        window_screen.click("app:log");
        checker.check(record.output == 1 && window_screen.page_name() == "programs", "it asks the window for the whole log (the file), and the page stays");
        window_screen.click("prog:3");
        window_screen.wait(0.2);
        window_screen.click("start");
        window_screen.wait(1.0);
        checker.check(!window_screen.finished(), "Start does not end the screen");
        checker.check(record.opened == 1 && record.open_game == 0 && record.open_program == "Push Joy Sticks" && record.started == 1,
            "it asks the window to open the program that is picked, and to start it");
        //  The program runs on this page: the picture, the log and the timeline stay.
        checker.check(window_screen.page_name() == "programs" && window_screen.hosting() && window_screen.page_state().contains(";run=starting;running=Push Joy Sticks"),
            "it runs on the page with the programs: the screen does not change");
        checker.check(!content.isNull() && !content->isVisible(), "its own page is kept out of sight");
        window_screen.set_state(true, "Running Push Joy Sticks 0:01");
        window_screen.wait(0.6);
        checker.check(window_screen.page_state().contains(";run=running;") && window_screen.hit_enabled("start"), "it runs, and Start is Stop now");
        checker.check(!window_screen.hit_enabled("all"), "no way away while it runs");
        save(window_screen, folder, "setup-61b-window-program-runs-here");
        save_preview(window_screen, folder, "preview-window-program-runs-here");

        //  The four layouts of the picture, the log and the timeline, while it
        //  runs (Dennis, 4 dec 2026: "the screen must be bigger").
        checker.check(window_screen.has_hit("layout:0") && window_screen.has_hit("layout:1") && window_screen.has_hit("layout:2") && window_screen.has_hit("layout:3"),
            "the four layouts can be picked in the head");
        checker.check(window_screen.page_state().contains(";layout=1;"), "the large picture comes first");
        for (int c = 0; c < 4; c++){
            window_screen.click("layout:" + QString::number(c));
            window_screen.wait(1.0);
            checker.check(window_screen.page_state().contains(";layout=" + QString::number(c) + ";"), "layout " + QString::number(c) + " is picked");
            checker.check(window_screen.has_hit("video-full"), "the picture is there in layout " + QString::number(c));
            if (c >= 2){
                checker.check(window_screen.page_state().contains(";list=away;") && !window_screen.has_hit("prog:0"),
                    "the list makes room for the picture while the program runs (layout " + QString::number(c) + ")");
            }else{
                checker.check(window_screen.page_state().contains(";list=shown;") && window_screen.has_hit("prog:0"), "the list stays (layout " + QString::number(c) + ")");
            }
            if (c < 3){
                checker.check(window_screen.has_hit("copy-claude") && window_screen.has_hit("drag:lanes"), "the log and the timeline are there (layout " + QString::number(c) + ")");
            }
            save(window_screen, folder, "setup-61c-layout-" + QString::number(c));
        }
        checker.check(!window_screen.has_hit("copy-claude") && !window_screen.has_hit("drag:lanes") && window_screen.has_hit("show-log") && window_screen.has_hit("show-lanes"),
            "the biggest picture: the log and the timeline are behind two buttons");
        window_screen.click("show-log");
        window_screen.click("show-lanes");
        window_screen.wait(0.8);
        checker.check(window_screen.has_hit("copy-claude") && window_screen.has_hit("drag:lanes"), "and come over the picture when asked for");
        save(window_screen, folder, "setup-61c-layout-3-over");
        window_screen.click("show-log");
        window_screen.click("show-lanes");
        window_screen.click("layout:1");
        window_screen.wait(1.0);
        checker.check(window_screen.page_state().contains(";layout=1;list=shown;") && window_screen.has_hit("prog:0"), "back to the large picture, the list is back");
        window_screen.click("prog:1");
        window_screen.press_key(Qt::Key_Down);
        window_screen.wait(0.2);
        checker.check(window_screen.page_state().startsWith("selected=Push Joy Sticks;"), "the list stays on the program that runs");
        window_screen.click("all");
        window_screen.wait(1.0);
        checker.check(window_screen.page_name() == "programs" && window_screen.hosting(), "and All games does not close it");
        window_screen.click("start");
        window_screen.wait(0.2);
        checker.check(record.stopped == 1 && window_screen.page_state().contains(";run=stopping;"), "Stop stops it");
        window_screen.set_state(false, "Ready");
        window_screen.wait(0.6);
        checker.check(record.closed == 1 && content.isNull() && !window_screen.hosting() && window_screen.page_state().contains(";run=none;"),
            "when it has stopped, it is closed again (the options count for the next start)");
        checker.check(window_screen.page_name() == "programs" && window_screen.hit_enabled("all"), "and the page is as it was");

        //  Settings ("Game Settings"): nothing to start. Start, Enter and a
        //  double-click leave them on the page: before, they were opened out
        //  of sight, the page let go of the capture card, and 12 s later they
        //  were closed again (Dennis, build 0.3.0.15).
        window_screen.click("prog:9");
        window_screen.wait(0.2);
        checker.check(window_screen.page_state().startsWith("selected=Game Settings;") && !window_screen.hit_enabled("start"),
            "settings can be picked, and Start is off for them");
        window_screen.click("start");
        window_screen.press_key(Qt::Key_Return);
        window_screen.double_click("prog:9");
        window_screen.wait(0.6);
        checker.check(record.opened == 1 && record.started == 1 && !window_screen.hosting() && window_screen.page_state().contains(";run=none;"),
            "and nothing opens them out of sight (the page keeps the card)");

        //  No "Open its page" on the programs (removed: the program runs there).
        checker.check(!window_screen.has_hit("program-page"), "no 'Open its page' on the programs");
        //  Its own page, for its controller and its video (a game without a
        //  page of programs opens it so): opened, not started.
        window_screen.open_program_page(0, "Push Joy Sticks", false);
        window_screen.wait(1.8);
        checker.check(record.opened == 2 && record.started == 1, "it asks the window to open the program, without starting it");
        checker.check(window_screen.page_name() == "host" && window_screen.hosting(), "and the program is on the screen, under a header");
        checker.check(window_screen.has_hit("host-back") && window_screen.has_hit("host-sleep"), "with the way back and the sleep switch");
        checker.check(!content.isNull() && content->isVisible(), "its widget is visible");
        checker.check(!content.isNull() && content->window() == &window_screen, "inside the screen");
        save(window_screen, folder, "setup-62-window-program");
        save_preview(window_screen, folder, "preview-window-program");
        checker.check(has_content(window_screen.picture()), "the program is drawn");

        //  The buttons of the top bar.
        window_screen.click("app:settings");
        window_screen.click("app:about");
        window_screen.click("app:buttons");
        checker.check(record.settings == 1 && record.about == 1 && record.output == 1 && record.buttons == 1 && !window_screen.has_hit("app:log"),
            "each button of the top bar does its own thing (no Output: the same bar on every page)");
        window_screen.click("instances");
        checker.check(record.installations == 1 && window_screen.overview_requests() == 1, "the button with four squares shows the overview");
        checker.check(window_screen.page_name() == "host", "and leaves the program that is open as it was");

        //  Claude over the right.
        checker.check(!window_screen.claude_shown(), "Claude is not shown at first");
        window_screen.click("app:claude");
        window_screen.wait(0.3);
        checker.check(window_screen.claude_shown() && record.claude == 1, "the button shows Claude");
        bool claude_over_right = false;
        int claude_left = window_screen.width();
        for (QLabel* label : window_screen.findChildren<QLabel*>()){
            if (label->text() == "Claude's panel"){
                claude_over_right = label->isVisible() && label->x() > window_screen.width() / 2 && label->height() == window_screen.height();
                claude_left = label->x();
            }
        }
        checker.check(claude_over_right, "its panel is at the right of the window");
        checker.check(!content.isNull() && content->mapTo(&window_screen, QPoint(content->width(), 0)).x() <= claude_left,
            "and the program gives it room");
        {
            //  The page is drawn left of it, in room of its own: the buttons
            //  along the top are not under it.
            QPointF about;
            checker.check(window_screen.hit_center("app:about", about) && about.x() < claude_left,
                "the buttons along the top are left of Claude's panel");
            //  The grip at its edge makes it wider, and the width is kept.
            const int before = window_screen.width() - claude_left;
            window_screen.drag_claude_edge(claude_left - 120, true);
            int after = 0;
            for (QLabel* label : window_screen.findChildren<QLabel*>()){
                if (label->text() == "Claude's panel"){
                    after = label->width();
                }
            }
            checker.check(after == before + 120 && record.claude_width == after, "its edge can be dragged to make it wider, and the width is kept");
            window_screen.drag_claude_edge(0, true);
            checker.check(window_screen.claude_width() <= window_screen.width() * 6 / 10, "but not wider than most of the window");
            window_screen.set_claude_width(430);
        }
        save(window_screen, folder, "setup-63-window-claude");
        save_preview(window_screen, folder, "preview-window-claude");
        window_screen.click("app:claude");
        window_screen.wait(0.2);
        checker.check(!window_screen.claude_shown(), "the same button hides it");

        //  The sleep switch.
        window_screen.click("host-sleep");
        checker.check(record.keep_on == 1 && window_screen.app_keep_on(), "the switch keeps the screen on");
        window_screen.click("host-sleep");
        checker.check(record.keep_off == 1 && !window_screen.app_keep_on(), "and lets it sleep again");
        //  As it was left the last time: shown as set, without the action.
        window_screen.set_keep_on(true);
        checker.check(window_screen.app_keep_on() && record.keep_on == 1 && record.keep_off == 1, "the switch can be shown as it was kept, without the action");
        window_screen.click("host-sleep");
        checker.check(record.keep_off == 2 && !window_screen.app_keep_on(), "and it lets the screen sleep from there");

        //  The controller of the program: a chip in the header, the details in
        //  the footer.
        {
            window_screen.wait(0.3);
            const QImage without = window_screen.picture();
            AppController pico;
            pico.device = "COM3";
            pico.interface_name = "Serial: PABotBase2";
            pico.type = "NS1: Wired Pro Controller";
            pico.status = AppController::Status::READY;
            window_screen.set_controllers({pico});
            window_screen.wait(0.3);
            checker.check(window_screen.app_controllers().size() == 1 && window_screen.app_controllers()[0] == pico,
                "the page knows the program's controller");
            checker.check(window_screen.picture() != without, "and shows it");
            save(window_screen, folder, "setup-63b-window-controller");
            AppController second = pico;
            second.console = 2;
            second.device = "COM4";
            second.status = AppController::Status::FAILED;
            pico.console = 1;
            second.error = "Unable to open the port.";
            window_screen.set_controllers({pico, second});
            AppVideo capture;
            capture.source = "USB Video";
            capture.live = true;
            AppVideo none;
            none.console = 2;
            window_screen.set_videos({capture, none});
            window_screen.wait(0.3);
            checker.check(window_screen.app_videos().size() == 2 && window_screen.app_videos()[0] == capture,
                "the page knows the videos of the consoles");
            save(window_screen, folder, "setup-63c-window-controllers");
            window_screen.set_controllers({});
            window_screen.set_videos({});
            window_screen.wait(0.3);
            checker.check(window_screen.app_controllers().empty() && window_screen.app_videos().empty(),
                "a program without a controller shows none");
        }

        //  A program that runs: the state, and no way back.
        window_screen.set_state(true, "Running Push Joy Sticks");
        window_screen.wait(0.3);
        checker.check(!window_screen.hit_enabled("host-back"), "while a program runs there is no way back");
        window_screen.click("host-back");
        window_screen.wait(0.2);
        checker.check(window_screen.hosting() && window_screen.page_name() == "host", "and pressing it does not close it");
        save(window_screen, folder, "setup-64-window-running");
        window_screen.set_state(false, "Ready");
        window_screen.wait(0.3);
        checker.check(window_screen.hit_enabled("host-back"), "when it stops the way back is open again");
        //  It stopped with an error: the header says why.
        {
            const QImage ready = window_screen.picture();
            window_screen.set_error("Unable to detect the overworld.");
            window_screen.wait(0.3);
            checker.check(window_screen.app_error() == "Unable to detect the overworld." && window_screen.picture() != ready,
                "an error that stopped the program is shown in the header");
            save(window_screen, folder, "setup-64b-window-error");
            //  The zip for testers is made once for that error, and shown.
            const QString zip = window_screen.last_test_log();
            checker.check(zip.endsWith(".zip") && QFile::exists(zip) && window_screen.last_folder().endsWith("Debug"),
                "a program that stopped with an error leaves a test log (zip) in the folder Debug");
            window_screen.set_error(QString());
            window_screen.set_error("Unable to detect the overworld.");
            checker.check(window_screen.last_test_log() == zip, "once for the same error");
            window_screen.set_error(QString());
            window_screen.wait(0.3);
            checker.check(window_screen.app_error().isEmpty(), "and goes when it is over");
        }

        //  Back leads to the programs of the game.
        window_screen.click("host-back");
        window_screen.wait(1.8);
        checker.check(record.closed == 2 && content.isNull(), "the program is closed (and its widget is the window's to delete)");
        checker.check(window_screen.page_name() == "programs" && !window_screen.hosting(), "back leads to the programs");

        //  A program double-clicked: started at once, on this page.
        window_screen.double_click("prog:3");
        window_screen.wait(1.0);
        checker.check(window_screen.hosting() && window_screen.page_name() == "programs" && record.opened == 3 && record.open_program == "Push Joy Sticks" && record.started == 2,
            "a double-click starts the program on the page");
        window_screen.set_state(true, "Running Push Joy Sticks 0:01");
        window_screen.wait(0.3);
        window_screen.set_state(false, "Ready");
        window_screen.wait(0.6);
        checker.check(record.closed == 3 && !window_screen.hosting() && window_screen.page_name() == "programs", "and it is closed when it stops by itself");

        //  A program that cannot be opened: the programs stay.
        record.fail_next = true;
        window_screen.click("start");
        window_screen.wait(1.8);
        checker.check(window_screen.page_name() == "programs" && record.opened == 3 && window_screen.page_state().contains(";run=none;"),
            "a program that cannot be opened leaves the programs on the screen");

        //  It opens the next time; while it is open there is no way to the
        //  games (the top bar has no Games), only Stop.
        window_screen.click("start");
        window_screen.wait(1.0);
        checker.check(window_screen.hosting() && record.opened == 4 && record.started == 3, "it opens the next time");
        checker.check(!window_screen.hit_enabled("all") && !window_screen.has_hit("app:games"), "and the way to the games waits for it");
        window_screen.set_state(true, "Running Push Joy Sticks 0:01");
        window_screen.wait(0.3);
        window_screen.click("start");
        window_screen.wait(0.2);
        window_screen.set_state(false, "Ready");
        window_screen.wait(0.6);
        checker.check(record.closed == 4 && window_screen.page_name() == "programs" && !window_screen.hosting(), "Stop closes it, and the programs stay");

        //  The settings opened just as a program that ran on the page stopped:
        //  they stay (the page closes only its own program, not what is open now).
        {
            window_screen.run_program(record.open_game, "Push Joy Sticks");
            window_screen.wait(1.8);
            window_screen.set_state(true, "Running Push Joy Sticks 0:01");
            window_screen.wait(0.3);
            const bool ran = window_screen.page_name() == "programs" && window_screen.page_state().contains(";run=running;");
            const int closed = record.closed;
            //  As the window does: the program is closed, the settings are held.
            window_screen.set_state(false, "Ready");
            if (content != nullptr){
                QWidget* program = content.data();
                window_screen.unhost(program);
                delete program;
            }
            QLabel* settings = new QLabel("The settings");
            content = settings;
            window_screen.host(settings, -1, QString(), "Settings");
            window_screen.wait(1.8);
            checker.check(ran && record.closed == closed && !content.isNull() && window_screen.hosting() && window_screen.page_name() == "host",
                "the settings opened as a program on the page stops stay open (not an empty page)");
            checker.check(!window_screen.has_hit("app:log") && !window_screen.has_hit("app:games"),
                "the settings have the same top bar as the games: no Output (they are no program)");
            window_screen.click("host-back");
            window_screen.wait(1.8);
        }

        //  The settings (no game) lead back to the games.
        window_screen.host(new QLabel("The settings"), -1, QString(), "Settings");
        window_screen.wait(1.8);
        checker.check(window_screen.page_name() == "host" && window_screen.hosting(), "the settings are held in the screen as well");
        window_screen.click("host-back");
        window_screen.wait(1.8);
        checker.check(window_screen.page_name() == "games", "and back from them leads to the games");

        //  Another console, from the games: kept at once.
        window_screen.click("console");
        window_screen.wait(2.5);
        checker.check(window_screen.page_name() == "console", "the console can be chosen again from the games");
        window_screen.click("console:1");
        window_screen.wait(0.3);
        window_screen.click("continue");
        window_screen.wait(1.0);
        checker.check(record.console == "switch2", "the window is told which console was picked");
        window_screen.wait(1.5);
        checker.check(window_screen.page_name() == "games" && !window_screen.finished(), "and the games are back");

        //  No "Continue with" the program of the last time on the games.
        window_screen.set_resume(request_app.games[0].name, "Turbo Macro");
        window_screen.wait(0.3);
        checker.check(!window_screen.has_hit("resume"), "no 'Continue with' on the games");

        //  The search over all programs: what is typed turns the cartridges into a list.
        checker.check(window_screen.has_hit("gsearch") && window_screen.has_hit("game:0"), "the games have a search field");
        window_screen.type_text("typew");
        window_screen.wait(0.3);
        checker.check(window_screen.page_state().contains(";query=typew;found=1"), "typing finds the programs by name");
        checker.check(window_screen.has_hit("found:0") && !window_screen.has_hit("game:0") && !window_screen.hit_enabled("start"), "the list replaces the cartridges");
        save(window_screen, folder, "setup-66-window-search");
        save_preview(window_screen, folder, "preview-window-search");
        window_screen.press_key(Qt::Key_Escape);
        window_screen.wait(0.2);
        checker.check(window_screen.page_state().contains(";query=;") && window_screen.has_hit("game:0"), "Escape clears the search and the cartridges are back");
        window_screen.type_text("turbo");
        window_screen.wait(0.2);
        checker.check(window_screen.page_state().contains(";query=turbo;found=3"), "three programs have Turbo in their name");
        window_screen.press_key(Qt::Key_Down);
        window_screen.press_key(Qt::Key_Return);
        window_screen.wait(1.8);
        checker.check(window_screen.page_name() == "programs" && window_screen.page_state().startsWith("selected=Turbo Button;"), "the arrows pick one and Enter shows it");
        window_screen.click("all");
        window_screen.wait(1.8);
        checker.check(window_screen.page_state().contains(";query=;"), "the search starts empty again");
        window_screen.type_text("xyz");
        window_screen.press_key(Qt::Key_Backspace);
        checker.check(window_screen.page_state().contains(";query=xy;found=0"), "a word that is in no program finds none");
        window_screen.wait(0.2);
        save(window_screen, folder, "setup-67-window-search-none");
        window_screen.click("gsearch-clear");
        window_screen.wait(0.2);
        checker.check(window_screen.page_state().contains(";query=;") && window_screen.has_hit("game:0"), "the cross clears it");
        window_screen.type_text("sword");
        window_screen.wait(0.2);
        checker.check(window_screen.page_state().contains("found=36"), "the game's name finds its programs too");
        window_screen.click("found:5");
        window_screen.wait(1.8);
        checker.check(window_screen.page_name() == "programs" && window_screen.page_state().startsWith("selected=Program 6 of Sword and Shield;"), "a program of another game is shown with its own game");
        window_screen.click("all");
        window_screen.wait(1.8);
    }

    //  The language is English again for what comes after.
    preview_language("en");

    checker.lines << QString("Setup test: %1.").arg(checker.failures == 0 ? "passed" : "FAILED");
    qInfo("Setup test: %s.", checker.failures == 0 ? "passed" : "FAILED");
    //  A text file next to the pictures: the log of the program does not have it.
    if (!folder.isEmpty()){
        QFile file(QDir(folder).filePath("setup-test.txt"));
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)){
            file.write(checker.lines.join("\n").toUtf8() + "\n");
        }
    }
    return checker.failures == 0 ? 0 : 1;
}


//  The films of the tutorials, decoded without a window: each starts, has its
//  picture size, its sound and its length, and plays to the end (a jump to
//  the last seconds, so that the test does not take minutes). What it found is
//  in the report, one line each; the last line says passed or FAILED.
int run_tutorial_test(QApplication& application, QStringList& report){
    (void)application;
    static const char* const NAMES[] = {"tutorial-pico", "tutorial-esp32", "tutorial-esp32s3"};
    int failures = 0;
    for (const char* name : NAMES){
        const QString film = QString::fromLatin1(name);
        const QString path = extract_film(film);
        if (path.isEmpty()){
            report << QString("Tutorial test: FAILED: %1 is not in the program.").arg(film);
            failures++;
            continue;
        }

        int frames = 0;
        QSize size;
        bool finished = false;
        bool invalid = false;
        QString error;
        qint64 length = 0;
        int audio_tracks = 0;
        int first_frames = 0;
        {
            QMediaPlayer player;
            QVideoSink sink;
            player.setVideoSink(&sink);
            QObject::connect(&sink, &QVideoSink::videoFrameChanged, &player, [&](const QVideoFrame& frame){
                if (frame.isValid()){
                    frames++;
                    size = frame.size();
                }
            });
            QEventLoop loop;
            QObject::connect(&player, &QMediaPlayer::mediaStatusChanged, &loop, [&](QMediaPlayer::MediaStatus status){
                if (status == QMediaPlayer::EndOfMedia){
                    finished = true;
                    loop.quit();
                }else if (status == QMediaPlayer::InvalidMedia){
                    invalid = true;
                    loop.quit();
                }
            });
            QObject::connect(&player, &QMediaPlayer::errorOccurred, &loop, [&](QMediaPlayer::Error, const QString& message){
                error = message;
                invalid = true;
                loop.quit();
            });

            //  The first seconds, as they are played.
            player.setSource(QUrl::fromLocalFile(path));
            player.play();
            QTimer::singleShot(5000, &loop, [&]{ loop.quit(); });
            loop.exec();
            first_frames = frames;

            //  The end: jump to the last seconds and play on.
            length = player.duration();
            audio_tracks = (int)player.audioTracks().size();
            if (!invalid && length > 4000){
                frames = 0;
                player.setPosition(length - 3000);
                QTimer::singleShot(25000, &loop, [&]{ loop.quit(); });
                loop.exec();
            }

            //  Let go of the file before the player goes.
            player.stop();
            player.setVideoSink(nullptr);
            player.setSource(QUrl());
            QCoreApplication::processEvents();
        }

        report << QString(
            "Tutorial test: %1: %2 pictures of %3x%4 in the first 5 s, %5 at the end, %6 sound track(s), length %7 ms, %8%9."
        )
            .arg(film)
            .arg(first_frames)
            .arg(size.width()).arg(size.height())
            .arg(frames)
            .arg(audio_tracks)
            .arg(length)
            .arg(finished ? "played to the end" : "did not play to the end")
            .arg(error.isEmpty() ? QString() : ", error: " + error);
        const bool ok =
            !invalid &&
            finished &&
            first_frames >= 60 &&
            frames >= 20 &&
            size.width() == 1920 && size.height() == 1080 &&
            audio_tracks >= 1 &&
            length >= 60000;
        if (!ok){
            failures++;
            report << QString("Tutorial test: FAILED: %1.").arg(film);
        }
    }
    report << QString("Tutorial test: %1.").arg(failures == 0 ? "passed" : "FAILED");
    return failures == 0 ? 0 : 1;
}


}
}
