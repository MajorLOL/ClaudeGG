/*  AIPlaysAll Direct Stream: to Twitch without OBS
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QIODevice>
#include <QLibrary>
#include <QLibraryInfo>
#include <QMediaDevices>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll/Assistant/Assistant_Settings.h"
#include "AIPlaysAll_CaptureCards.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_TwitchStream.h"
#include "AIPlaysAll_DirectStreamScene.h"
#include "AIPlaysAll_DirectStream.h"

//  FFmpeg 7.1 (the headers of 3rdParty/FFmpeg-7.1; the libraries are the
//  ones of Qt Multimedia, loaded when they are needed).
#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
extern "C"{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DirectStream{



//  ---------------------------------------------------------------------
//  The settings
//  ---------------------------------------------------------------------

namespace{

const char* const SETTINGS_FILE = "AIPlaysAll-DirectStream.json";
const char* const KEY_FILE = "AIPlaysAll-DirectStream-Key.json";

//  The sound of the stream.
const int AUDIO_RATE = 48000;
const int AUDIO_CHANNELS = 2;

//  A picture of the card no older than this counts as "there is a picture".
const int64_t PICTURE_RECENT_MS = 3000;
//  Between two tries after the connection was lost.
const int RETRY_MS = 5000;
//  How long the network may keep FFmpeg waiting.
const char* const NETWORK_TIMEOUT_US = "10000000";

int64_t now_ms(){
    return QDateTime::currentMSecsSinceEpoch();
}

QString settings_file(){
    return QString::fromStdString(SETTINGS_PATH()) + SETTINGS_FILE;
}
Assistant::SecretStore make_key_store(){
    return Assistant::SecretStore(QString::fromStdString(SETTINGS_PATH()) + KEY_FILE);
}

void log_line(const std::string& text, bool problem = false){
    direct_debug().add(text, problem);
    global_logger_tagged().log("Stream without OBS: " + text, problem ? COLOR_RED : COLOR_BLUE);
}

}


QualitySpec quality_spec(Quality quality){
    switch (quality){
    case Quality::HD720_30:
        return {1280, 720, 30, 3000, 160};
    case Quality::HD720_60:
        return {1280, 720, 60, 4500, 160};
    case Quality::HD1080_30:
        return {1920, 1080, 30, 4500, 160};
    case Quality::HD1080_60:
        return {1920, 1080, 60, 6000, 160};
    }
    return {1280, 720, 30, 3000, 160};
}


DirectStreamOption::DirectStreamOption()
    : GroupOption(
        "Stream without OBS (experimental)",
        LockMode::UNLOCK_WHILE_RUNNING,
        GroupOption::EnableMode::ALWAYS_ENABLED, false
    )
    , USE(
        "<b>Start stream without OBS:</b><br>The button Start stream of the top bar sends the game "
        "to Twitch itself, with the overlay and the chat around it: no OBS. Its picture is made H.264 on the "
        "graphics chip (Intel QuickSync) when there is one.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
    , SERVER(
        false,
        "<b>Server:</b><br>Twitch's ingest. The standard one picks the nearest server by itself.",
        LockMode::UNLOCK_WHILE_RUNNING,
        TWITCH_SERVER,
        TWITCH_SERVER
    )
    , QUALITY(
        "<b>Quality of the stream:</b><br>Higher needs a faster internet upload.",
        {
            {Quality::HD720_30,     "720p30",   "720p, 30 fps, 3000 kbps (light)"},
            {Quality::HD720_60,     "720p60",   "720p, 60 fps, 4500 kbps"},
            {Quality::HD1080_30,    "1080p30",  "1080p, 30 fps, 4500 kbps"},
            {Quality::HD1080_60,    "1080p60",  "1080p, 60 fps, 6000 kbps (heavy)"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        Quality::HD720_30
    )
    , ENCODER(
        "<b>Encoder:</b><br>Automatic: the graphics chip (Intel QuickSync, NVIDIA, AMD), else the processor.",
        {
            {EncoderChoice::AUTOMATIC,  "auto",     "Automatic (graphics chip first)"},
            {EncoderChoice::PROCESSOR,  "cpu",      "The processor only"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        EncoderChoice::AUTOMATIC
    )
    , PICTURE(
        "<b>The game on the stream:</b><br>Automatic: the capture card while it gives pictures, else the phone "
        "(the Raspberry Pi of the setup). The phone's picture and sound come from the Pi.",
        {
            {PictureChoice::AUTOMATIC,      "auto",     "Automatic (capture card, else the phone)"},
            {PictureChoice::CAPTURE_CARD,   "card",     "The capture card"},
            {PictureChoice::PHONE,          "phone",    "The phone"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        PictureChoice::AUTOMATIC
    )
    , SOUND(
        "<b>Sound of the capture card:</b><br>Off: the stream is silent.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , OVERLAY(
        "<b>Overlay of the chat's game:</b><br>The vote, the detour and its timer on the picture, as the page "
        "/overlay shows them in OBS, while a program reads the chat.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , CHAT(
        "<b>Chat column:</b><br>The chat of the channel (tab Settings) as a column on the right, the game "
        "next to it. Read without an account; what a moderator deletes leaves the column too.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
{
    PA_ADD_OPTION(USE);
    PA_ADD_OPTION(SERVER);
    PA_ADD_OPTION(QUALITY);
    PA_ADD_OPTION(ENCODER);
    PA_ADD_OPTION(PICTURE);
    PA_ADD_OPTION(SOUND);
    PA_ADD_OPTION(OVERLAY);
    PA_ADD_OPTION(CHAT);
}

DirectStreamOption& direct_settings(){
    static DirectStreamOption* settings = []{
        DirectStreamOption* option = new DirectStreamOption();
        try{
            if (QFileInfo::exists(settings_file())){
                option->load_json(load_json_file(settings_file().toStdString()));
            }
        }catch (...){
            global_logger_tagged().log("Stream without OBS: its settings could not be read; the standard ones are used.", COLOR_ORANGE);
        }
        return option;
    }();
    return *settings;
}
void save_direct_settings(){
    try{
        QDir().mkpath(QString::fromStdString(SETTINGS_PATH()));
        direct_settings().to_json().dump(settings_file().toStdString());
    }catch (...){
        global_logger_tagged().log("Stream without OBS: its settings could not be written.", COLOR_RED);
    }
}
bool in_use(){
    return direct_settings().USE;
}


QString stream_key(){
    return make_key_store().get(Assistant::Secret::TWITCH_STREAM_KEY);
}
bool set_stream_key(const QString& key, QString& error){
    Assistant::SecretStore store = make_key_store();
    return store.set(Assistant::Secret::TWITCH_STREAM_KEY, key.trimmed(), error);
}

QString ingest_url(const QString& server, const QString& key){
    QString base = server.trimmed();
    const QString secret = key.trimmed();
    if (base.isEmpty() || secret.isEmpty()){
        return QString();
    }
    while (base.endsWith('/')){
        base.chop(1);
    }
    return base + "/" + secret;
}
QString shown_url(const QString& server){
    QString base = server.trimmed();
    while (base.endsWith('/')){
        base.chop(1);
    }
    return base + "/<stream key>";
}

Twitch::DebugLog& direct_debug(){
    static Twitch::DebugLog log;
    return log;
}

QString state_text(State state){
    switch (state){
    case State::OFF:            return tr_ui("Not live");
    case State::STARTING:       return tr_ui("Starting...");
    case State::LIVE:           return tr_ui("Live");
    case State::RECONNECTING:   return tr_ui("Reconnecting...");
    case State::STOPPING:       return tr_ui("Stopping...");
    }
    return QString();
}



//  ---------------------------------------------------------------------
//  FFmpeg, loaded when it is needed
//  ---------------------------------------------------------------------

namespace{

#define AIPA_FFMPEG_FUNCTIONS(X)                        \
    X(avutil,       avutil_version)                     \
    X(avutil,       av_frame_alloc)                     \
    X(avutil,       av_frame_free)                      \
    X(avutil,       av_frame_get_buffer)                \
    X(avutil,       av_frame_make_writable)             \
    X(avutil,       av_frame_copy)                      \
    X(avutil,       av_dict_set)                        \
    X(avutil,       av_dict_free)                       \
    X(avutil,       av_strerror)                        \
    X(avutil,       av_channel_layout_default)          \
    X(avutil,       av_channel_layout_uninit)           \
    X(avutil,       av_mallocz)                         \
    X(avcodec,      avcodec_version)                    \
    X(avcodec,      avcodec_find_encoder_by_name)       \
    X(avcodec,      avcodec_find_encoder)               \
    X(avcodec,      avcodec_alloc_context3)             \
    X(avcodec,      avcodec_free_context)               \
    X(avcodec,      avcodec_open2)                      \
    X(avcodec,      avcodec_send_frame)                 \
    X(avcodec,      avcodec_receive_packet)             \
    X(avcodec,      avcodec_parameters_from_context)    \
    X(avcodec,      av_packet_alloc)                    \
    X(avcodec,      av_packet_free)                     \
    X(avcodec,      av_packet_clone)                    \
    X(avcodec,      av_packet_rescale_ts)               \
    X(avformat,     avformat_version)                   \
    X(avformat,     avformat_network_init)              \
    X(avformat,     avformat_alloc_output_context2)     \
    X(avformat,     avformat_new_stream)                \
    X(avformat,     avformat_free_context)              \
    X(avformat,     avformat_write_header)              \
    X(avformat,     av_interleaved_write_frame)         \
    X(avformat,     av_write_trailer)                   \
    X(avformat,     avio_open2)                         \
    X(avformat,     avio_closep)                        \
    X(avformat,     avformat_open_input)                \
    X(avformat,     avformat_find_stream_info)          \
    X(avformat,     avformat_close_input)               \
    X(swscale,      sws_getCachedContext)               \
    X(swscale,      sws_scale)                          \
    X(swscale,      sws_freeContext)                    \
    X(swscale,      sws_setColorspaceDetails)           \
    X(swscale,      sws_getCoefficients)                \
    X(swresample,   swr_alloc_set_opts2)                \
    X(swresample,   swr_init)                           \
    X(swresample,   swr_convert)                        \
    X(swresample,   swr_free)

struct FFmpeg{
    QLibrary avutil;
    QLibrary avcodec;
    QLibrary avformat;
    QLibrary swscale;
    QLibrary swresample;

#define AIPA_FFMPEG_POINTER(library, name) decltype(&::name) name = nullptr;
    AIPA_FFMPEG_FUNCTIONS(AIPA_FFMPEG_POINTER)
#undef AIPA_FFMPEG_POINTER

    bool ok = false;
    QString error;      //  English
    QString version;
};

void set_library(QLibrary& library, const char* name, int major){
#if defined(_WIN32)
    //  As Qt brings them: "avcodec-61.dll" next to the program.
    library.setFileName(QString("%1-%2").arg(name).arg(major));
#else
    //  Linux and macOS: the copies that came with Qt first, wherever the
    //  package put them (macOS: the app's Frameworks; the AppImage: usr/lib
    //  next to the program's bin; else Qt's own lib folder), then what the
    //  system finds. A plain name only searches the system's folders, where
    //  another major version of FFmpeg may be (Ubuntu 24.04 has 6.1).
#if defined(__APPLE__)
    const QString file = QString("lib%1.%2.dylib").arg(name).arg(major);
#else
    const QString file = QString("lib%1.so.%2").arg(name).arg(major);
#endif
    const QString app = QCoreApplication::applicationDirPath();
    for (const QString& folder : {
        app + "/../Frameworks",
        app + "/../lib",
        app,
        QLibraryInfo::path(QLibraryInfo::LibrariesPath),
    }){
        if (QFileInfo::exists(folder + "/" + file)){
            library.setFileName(QDir::cleanPath(folder + "/" + file));
            return;
        }
    }
    library.setFileNameAndVersion(name, major);
#endif
}

FFmpeg* load_ffmpeg(){
    FFmpeg* ff = new FFmpeg();
    set_library(ff->avutil, "avutil", LIBAVUTIL_VERSION_MAJOR);
    set_library(ff->avcodec, "avcodec", LIBAVCODEC_VERSION_MAJOR);
    set_library(ff->avformat, "avformat", LIBAVFORMAT_VERSION_MAJOR);
    set_library(ff->swscale, "swscale", LIBSWSCALE_VERSION_MAJOR);
    set_library(ff->swresample, "swresample", LIBSWRESAMPLE_VERSION_MAJOR);
    for (QLibrary* library : {&ff->avutil, &ff->avcodec, &ff->avformat, &ff->swscale, &ff->swresample}){
        if (!library->load()){
            ff->error = "the library " + library->fileName() + " of FFmpeg is missing (it comes with Qt Multimedia): " + library->errorString();
            return ff;
        }
    }
#define AIPA_FFMPEG_RESOLVE(library, name)                                              \
    ff->name = reinterpret_cast<decltype(&::name)>(ff->library.resolve(#name));         \
    if (ff->name == nullptr){                                                           \
        ff->error = QString("FFmpeg has no %1 in %2.").arg(#name).arg(ff->library.fileName());  \
        return ff;                                                                      \
    }
    AIPA_FFMPEG_FUNCTIONS(AIPA_FFMPEG_RESOLVE)
#undef AIPA_FFMPEG_RESOLVE

    //  The headers are of FFmpeg 7.1: the libraries must be of the same
    //  major versions, or the structures do not match.
    const unsigned codec = ff->avcodec_version();
    const unsigned format = ff->avformat_version();
    const unsigned util = ff->avutil_version();
    ff->version = QString("avcodec %1.%2.%3, avformat %4.%5.%6, avutil %7.%8.%9")
        .arg(codec >> 16).arg((codec >> 8) & 0xff).arg(codec & 0xff)
        .arg(format >> 16).arg((format >> 8) & 0xff).arg(format & 0xff)
        .arg(util >> 16).arg((util >> 8) & 0xff).arg(util & 0xff);
    if ((int)(codec >> 16) != LIBAVCODEC_VERSION_MAJOR || (int)(format >> 16) != LIBAVFORMAT_VERSION_MAJOR || (int)(util >> 16) != LIBAVUTIL_VERSION_MAJOR){
        ff->error = "FFmpeg is of another version (" + ff->version + ") than this program was built for (FFmpeg 7.1).";
        return ff;
    }
    ff->avformat_network_init();
    ff->ok = true;
    return ff;
}

//  Loaded once, the first time; never unloaded.
const FFmpeg& ffmpeg(){
    static FFmpeg* ff = load_ffmpeg();
    return *ff;
}

QString ff_error(int code){
    char text[256] = {};
    ffmpeg().av_strerror(code, text, sizeof(text));
    return QString::fromUtf8(text);
}

}



//  ---------------------------------------------------------------------
//  Annex B
//  ---------------------------------------------------------------------

QByteArray annexb_parameter_sets(const uint8_t* data, size_t size){
    //  The units: each starts after 00 00 01 (or 00 00 00 01).
    struct Unit{
        size_t start;
        size_t end;
    };
    std::vector<Unit> units;
    size_t c = 0;
    while (c + 3 <= size){
        if (data[c] == 0 && data[c + 1] == 0 && data[c + 2] == 1){
            if (!units.empty()){
                size_t end = c;
                while (end > units.back().start && data[end - 1] == 0){
                    end--;
                }
                units.back().end = end;
            }
            units.push_back({c + 3, size});
            c += 3;
            continue;
        }
        c++;
    }
    QByteArray out;
    const char start_code[4] = {0, 0, 0, 1};
    for (const Unit& unit : units){
        if (unit.end <= unit.start){
            continue;
        }
        const int type = data[unit.start] & 0x1f;
        if (type == 7 || type == 8){       //  SPS, PPS
            out.append(start_code, 4);
            out.append(reinterpret_cast<const char*>(data + unit.start), static_cast<qsizetype>(unit.end - unit.start));
        }
    }
    return out;
}



//  ---------------------------------------------------------------------
//  The sound of the card
//  ---------------------------------------------------------------------

namespace{

//  What the QAudioSource writes: kept as float, interleaved, until the
//  thread of the stream takes it. Any thread.
class SoundBuffer : public QIODevice{
public:
    void set_format(const QAudioFormat& format){
        std::lock_guard<std::mutex> lg(m_lock);
        m_format = format;
        m_samples.clear();
    }
    int rate() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_format.sampleRate();
    }
    int channels() const{
        std::lock_guard<std::mutex> lg(m_lock);
        return m_format.channelCount();
    }
    //  All that came since the last time (interleaved).
    std::vector<float> take(){
        std::lock_guard<std::mutex> lg(m_lock);
        std::vector<float> out;
        out.swap(m_samples);
        return out;
    }
    void clear(){
        std::lock_guard<std::mutex> lg(m_lock);
        m_samples.clear();
    }
    int64_t last_ms() const{
        return m_last_ms.load();
    }

protected:
    virtual qint64 readData(char*, qint64) override{
        return -1;
    }
    virtual qint64 writeData(const char* data, qint64 bytes) override{
        std::lock_guard<std::mutex> lg(m_lock);
        m_last_ms.store(now_ms());
        switch (m_format.sampleFormat()){
        case QAudioFormat::UInt8:
            for (qint64 c = 0; c < bytes; c++){
                m_samples.push_back(((float)(unsigned char)data[c] - 128.0f) / 128.0f);
            }
            break;
        case QAudioFormat::Int16:
            for (qint64 c = 0; c + 1 < bytes; c += 2){
                int16_t sample;
                std::memcpy(&sample, data + c, 2);
                m_samples.push_back((float)sample / 32768.0f);
            }
            break;
        case QAudioFormat::Int32:
            for (qint64 c = 0; c + 3 < bytes; c += 4){
                int32_t sample;
                std::memcpy(&sample, data + c, 4);
                m_samples.push_back((float)((double)sample / 2147483648.0));
            }
            break;
        case QAudioFormat::Float:
            for (qint64 c = 0; c + 3 < bytes; c += 4){
                float sample;
                std::memcpy(&sample, data + c, 4);
                m_samples.push_back(sample);
            }
            break;
        default:
            break;
        }
        //  At most a few seconds, when nobody takes it.
        const size_t most = (size_t)std::max(1, m_format.sampleRate()) * (size_t)std::max(1, m_format.channelCount()) * 3;
        if (m_samples.size() > most){
            m_samples.erase(m_samples.begin(), m_samples.begin() + (std::ptrdiff_t)(m_samples.size() - most));
        }
        return bytes;
    }

private:
    mutable std::mutex m_lock;
    QAudioFormat m_format;
    std::vector<float> m_samples;
    std::atomic<int64_t> m_last_ms{0};
};

}



//  ---------------------------------------------------------------------
//  The picture of the card
//  ---------------------------------------------------------------------

namespace{

std::mutex g_frame_lock;
QVideoFrame g_frame;
std::atomic<int64_t> g_frame_ms{0};
//  A stream runs: offer() keeps the frames.
std::atomic<bool> g_wanted{false};

//  The pixel format of FFmpeg for a frame of Qt. NONE: not taken.
//  "swap": the planes U and V are the other way round (YV12).
AVPixelFormat av_format_of(QVideoFrameFormat::PixelFormat format, bool& swap){
    swap = false;
    switch (format){
    case QVideoFrameFormat::Format_NV12:        return AV_PIX_FMT_NV12;
    case QVideoFrameFormat::Format_NV21:        return AV_PIX_FMT_NV21;
    case QVideoFrameFormat::Format_YUV420P:     return AV_PIX_FMT_YUV420P;
    case QVideoFrameFormat::Format_YV12:        swap = true; return AV_PIX_FMT_YUV420P;
    case QVideoFrameFormat::Format_YUV422P:     return AV_PIX_FMT_YUV422P;
    case QVideoFrameFormat::Format_YUYV:        return AV_PIX_FMT_YUYV422;
    case QVideoFrameFormat::Format_UYVY:        return AV_PIX_FMT_UYVY422;
    case QVideoFrameFormat::Format_P010:        return AV_PIX_FMT_P010LE;
    case QVideoFrameFormat::Format_ARGB8888:
    case QVideoFrameFormat::Format_ARGB8888_Premultiplied:
                                                return AV_PIX_FMT_ARGB;
    case QVideoFrameFormat::Format_XRGB8888:    return AV_PIX_FMT_0RGB;
    case QVideoFrameFormat::Format_BGRA8888:
    case QVideoFrameFormat::Format_BGRA8888_Premultiplied:
                                                return AV_PIX_FMT_BGRA;
    case QVideoFrameFormat::Format_BGRX8888:    return AV_PIX_FMT_BGR0;
    case QVideoFrameFormat::Format_ABGR8888:    return AV_PIX_FMT_ABGR;
    case QVideoFrameFormat::Format_XBGR8888:    return AV_PIX_FMT_0BGR;
    case QVideoFrameFormat::Format_RGBA8888:    return AV_PIX_FMT_RGBA;
    case QVideoFrameFormat::Format_RGBX8888:    return AV_PIX_FMT_RGB0;
    default:                                    return AV_PIX_FMT_NONE;
    }
}
bool is_rgb(AVPixelFormat format){
    switch (format){
    case AV_PIX_FMT_ARGB:
    case AV_PIX_FMT_0RGB:
    case AV_PIX_FMT_BGRA:
    case AV_PIX_FMT_BGR0:
    case AV_PIX_FMT_ABGR:
    case AV_PIX_FMT_0BGR:
    case AV_PIX_FMT_RGBA:
    case AV_PIX_FMT_RGB0:
        return true;
    default:
        return false;
    }
}

//  The largest even size of "width" x "height" that fits in "out_width" x
//  "out_height", in the middle (x and y even too).
void fit(int width, int height, int out_width, int out_height, int& x, int& y, int& w, int& h){
    if (width <= 0 || height <= 0){
        x = y = 0;
        w = out_width;
        h = out_height;
        return;
    }
    if ((int64_t)width * out_height >= (int64_t)height * out_width){
        w = out_width;
        h = (int)((int64_t)out_width * height / width);
    }else{
        h = out_height;
        w = (int)((int64_t)out_height * width / height);
    }
    w = std::max(2, w & ~1);
    h = std::max(2, h & ~1);
    x = ((out_width - w) / 2) & ~1;
    y = ((out_height - h) / 2) & ~1;
}

void fill_black(AVFrame* frame){
    for (int row = 0; row < frame->height; row++){
        std::memset(frame->data[0] + (ptrdiff_t)row * frame->linesize[0], 16, (size_t)frame->width);
    }
    for (int row = 0; row < frame->height / 2; row++){
        std::memset(frame->data[1] + (ptrdiff_t)row * frame->linesize[1], 128, (size_t)frame->width);
    }
}

//  Makes the frames of the card (or the pictures of the phone) NV12, in the
//  part "area" of the picture of the stream.
class Scaler{
public:
    ~Scaler(){
        if (m_context != nullptr){
            ffmpeg().sws_freeContext(m_context);
        }
    }
    //  False: this frame could not be used ("problem" says why, once).
    bool scale(const QVideoFrame& source, AVFrame* out, const QRect& area, QString& problem){
        QVideoFrame frame = source;
        bool swap = false;
        const AVPixelFormat format = av_format_of(frame.pixelFormat(), swap);
        if (format == AV_PIX_FMT_NONE){
            problem = QString("the card gives its pictures as %1, which this cannot take yet.")
                .arg(QVideoFrameFormat::pixelFormatToString(frame.pixelFormat()));
            return false;
        }
        if (!frame.map(QVideoFrame::ReadOnly)){
            problem = "a picture of the card could not be read.";
            return false;
        }
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        const bool full_range = frame.surfaceFormat().colorRange() == QVideoFrameFormat::ColorRange_Full;
#else
        const bool full_range = false;
#endif
        const uint8_t* planes[4] = {};
        int strides[4] = {};
        const int count = std::min(frame.planeCount(), 3);
        for (int c = 0; c < count; c++){
            planes[c] = frame.bits(c);
            strides[c] = frame.bytesPerLine(c);
        }
        if (swap){
            std::swap(planes[1], planes[2]);
            std::swap(strides[1], strides[2]);
        }
        const bool ok = scale_planes(format, planes, strides, frame.width(), frame.height(), full_range, out, area, problem);
        frame.unmap();
        return ok;
    }
    //  A picture of the phone (any format of QImage).
    bool scale(const QImage& source, AVFrame* out, const QRect& area, QString& problem){
        const QImage image = source.format() == QImage::Format_RGB32 || source.format() == QImage::Format_ARGB32
            ? source
            : source.convertToFormat(QImage::Format_RGB32);
        if (image.isNull()){
            problem = "a picture of the phone could not be read.";
            return false;
        }
        //  0xffRRGGBB in memory: B, G, R, A.
        const uint8_t* planes[4] = {image.constBits(), nullptr, nullptr, nullptr};
        int strides[4] = {(int)image.bytesPerLine(), 0, 0, 0};
        return scale_planes(AV_PIX_FMT_BGR0, planes, strides, image.width(), image.height(), true, out, area, problem);
    }

private:
    bool scale_planes(
        AVPixelFormat format, const uint8_t* const planes[4], const int strides[4],
        int width, int height, bool full_range,
        AVFrame* out, const QRect& area, QString& problem
    ){
        const FFmpeg& ff = ffmpeg();
        const int area_x = std::max(0, area.x()) & ~1;
        const int area_y = std::max(0, area.y()) & ~1;
        const int area_w = std::min(area.width(), out->width - area_x);
        const int area_h = std::min(area.height(), out->height - area_y);
        if (area_w < 2 || area_h < 2){
            return true;
        }
        int x, y, w, h;
        fit(width, height, area_w, area_h, x, y, w, h);
        x += area_x;
        y += area_y;
        m_context = ff.sws_getCachedContext(
            m_context, width, height, format, w, h, AV_PIX_FMT_NV12,
            SWS_BILINEAR, nullptr, nullptr, nullptr
        );
        if (m_context == nullptr){
            problem = "the pictures could not be scaled.";
            return false;
        }
        const bool rgb = is_rgb(format);
        const int key = (int)format * 4 + (rgb || full_range ? 1 : 0);
        if (key != m_details){
            m_details = key;
            //  To BT.709, limited range (what a stream says it is).
            ff.sws_setColorspaceDetails(
                m_context,
                ff.sws_getCoefficients(rgb ? SWS_CS_DEFAULT : SWS_CS_ITU709), rgb || full_range ? 1 : 0,
                ff.sws_getCoefficients(SWS_CS_ITU709), 0,
                0, 1 << 16, 1 << 16
            );
        }
        if (w != area_w || h != area_h){
            fill_nv12(
                QRect(area_x, area_y, area_w, area_h), Qt::black,
                out->data[0], out->linesize[0], out->data[1], out->linesize[1], out->width, out->height
            );
        }
        uint8_t* targets[4] = {
            out->data[0] + (ptrdiff_t)y * out->linesize[0] + x,
            out->data[1] + (ptrdiff_t)(y / 2) * out->linesize[1] + x,
            nullptr, nullptr
        };
        const int target_strides[4] = {out->linesize[0], out->linesize[1], 0, 0};
        ff.sws_scale(m_context, planes, strides, 0, height, targets, target_strides);
        return true;
    }

private:
    SwsContext* m_context = nullptr;
    int m_details = -1;
};

}



//  ---------------------------------------------------------------------
//  Encoders and the output
//  ---------------------------------------------------------------------

namespace{

struct CodecDeleter{
    void operator()(AVCodecContext* context) const{
        ffmpeg().avcodec_free_context(&context);
    }
};
using CodecPtr = std::unique_ptr<AVCodecContext, CodecDeleter>;

struct FrameDeleter{
    void operator()(AVFrame* frame) const{
        ffmpeg().av_frame_free(&frame);
    }
};
using FramePtr = std::unique_ptr<AVFrame, FrameDeleter>;

struct PacketDeleter{
    void operator()(AVPacket* packet) const{
        ffmpeg().av_packet_free(&packet);
    }
};
using PacketPtr = std::unique_ptr<AVPacket, PacketDeleter>;


//  The H.264 encoders to try, in order, on this system. All take NV12.
//  Windows: Media Foundation (on the graphics chip, "hardware", or Windows'
//  own encoder on the processor). macOS: VideoToolbox (Apple's encoder; with
//  "hardware" off it may fall back to the processor). Linux: NVIDIA's
//  encoder, then x264 if the FFmpeg that came with Qt has them (Linux and
//  macOS: built, not tried on a real stream yet).
std::vector<const char*> video_encoders(bool hardware){
#if defined(_WIN32)
    (void)hardware;
    return {"h264_mf"};
#elif defined(__APPLE__)
    (void)hardware;
    return {"h264_videotoolbox"};
#else
    if (hardware){
        return {"h264_nvenc", "libx264"};
    }
    return {"libx264", "h264_nvenc"};
#endif
}

CodecPtr open_video(const QualitySpec& spec, bool hardware, QString& error){
    const FFmpeg& ff = ffmpeg();
    const AVCodec* codec = nullptr;
    std::string name;
    for (const char* candidate : video_encoders(hardware)){
        codec = ff.avcodec_find_encoder_by_name(candidate);
        if (codec != nullptr){
            name = candidate;
            break;
        }
    }
    if (codec == nullptr){
        QString names;
        for (const char* candidate : video_encoders(hardware)){
            names += (names.isEmpty() ? "" : ", ") + QString(candidate);
        }
        error = "FFmpeg has no H.264 encoder that AIPlaysAll can use here (" + names + ").";
        return nullptr;
    }
    CodecPtr context(ff.avcodec_alloc_context3(codec));
    if (!context){
        error = "out of memory.";
        return nullptr;
    }
    context->width = spec.width;
    context->height = spec.height;
    context->time_base = AVRational{1, spec.fps};
    context->framerate = AVRational{spec.fps, 1};
    context->pix_fmt = AV_PIX_FMT_NV12;
    context->bit_rate = (int64_t)spec.video_kbps * 1000;
    context->rc_max_rate = context->bit_rate;
    context->rc_buffer_size = (int)(context->bit_rate * 2);
    //  A key frame every 2 seconds (what Twitch asks), no B-frames.
    context->gop_size = spec.fps * 2;
    context->max_b_frames = 0;
    context->color_range = AVCOL_RANGE_MPEG;
    context->colorspace = AVCOL_SPC_BT709;
    context->color_primaries = AVCOL_PRI_BT709;
    context->color_trc = AVCOL_TRC_BT709;
    context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

    AVDictionary* options = nullptr;
    if (name == "h264_mf"){
        ff.av_dict_set(&options, "rate_control", "cbr", 0);
        ff.av_dict_set(&options, "hw_encoding", hardware ? "1" : "0", 0);
    }else if (name == "h264_videotoolbox"){
        ff.av_dict_set(&options, "realtime", "1", 0);
        ff.av_dict_set(&options, "allow_sw", hardware ? "0" : "1", 0);
        ff.av_dict_set(&options, "constant_bit_rate", "1", 0);
    }else if (name == "h264_nvenc"){
        ff.av_dict_set(&options, "preset", "p4", 0);
        ff.av_dict_set(&options, "tune", "ll", 0);
        ff.av_dict_set(&options, "rc", "cbr", 0);
    }else if (name == "libx264"){
        ff.av_dict_set(&options, "preset", "veryfast", 0);
        ff.av_dict_set(&options, "tune", "zerolatency", 0);
        ff.av_dict_set(&options, "x264-params", "nal-hrd=cbr", 0);
    }
    const int result = ff.avcodec_open2(context.get(), codec, &options);
    ff.av_dict_free(&options);
    if (result < 0){
        error = QString("the H.264 encoder on the %1 did not open: %2")
            .arg(hardware ? "graphics chip" : "processor")
            .arg(ff_error(result));
        return nullptr;
    }
    return context;
}

CodecPtr open_audio(const QualitySpec& spec, QString& error){
    const FFmpeg& ff = ffmpeg();
    const AVCodec* codec = ff.avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (codec == nullptr){
        error = "FFmpeg has no AAC encoder.";
        return nullptr;
    }
    CodecPtr context(ff.avcodec_alloc_context3(codec));
    if (!context){
        error = "out of memory.";
        return nullptr;
    }
    context->sample_fmt = AV_SAMPLE_FMT_FLTP;
    context->sample_rate = AUDIO_RATE;
    ff.av_channel_layout_default(&context->ch_layout, AUDIO_CHANNELS);
    context->bit_rate = (int64_t)spec.audio_kbps * 1000;
    context->time_base = AVRational{1, AUDIO_RATE};
    context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    const int result = ff.avcodec_open2(context.get(), codec, nullptr);
    if (result < 0){
        error = "the AAC encoder did not open: " + ff_error(result);
        return nullptr;
    }
    return context;
}


//  The FLV that goes to the server (or to a file, for the test). Until the
//  H.264 header is known (from the encoder, else from the first key frame),
//  the packets wait.
class Output{
public:
    Output(const std::atomic<bool>& stop)
        : m_stop(stop)
    {}
    ~Output(){
        close(false);
    }

    static int interrupt(void* opaque){
        return static_cast<const std::atomic<bool>*>(opaque)->load() ? 1 : 0;
    }

    bool open(const QString& url, bool network, AVCodecContext* video, AVCodecContext* audio, QString& error){
        const FFmpeg& ff = ffmpeg();
        m_video_codec = video;
        m_audio_codec = audio;
        const QByteArray url_bytes = url.toUtf8();
        int result = ff.avformat_alloc_output_context2(&m_context, nullptr, "flv", url_bytes.constData());
        if (result < 0 || m_context == nullptr){
            error = "FLV: " + ff_error(result);
            return false;
        }
        m_context->interrupt_callback.callback = &Output::interrupt;
        m_context->interrupt_callback.opaque = const_cast<std::atomic<bool>*>(&m_stop);

        m_video = ff.avformat_new_stream(m_context, nullptr);
        m_audio = ff.avformat_new_stream(m_context, nullptr);
        if (m_video == nullptr || m_audio == nullptr){
            error = "out of memory.";
            return false;
        }
        ff.avcodec_parameters_from_context(m_video->codecpar, video);
        ff.avcodec_parameters_from_context(m_audio->codecpar, audio);
        m_video->time_base = video->time_base;
        m_audio->time_base = audio->time_base;

        AVDictionary* options = nullptr;
        if (network){
            ff.av_dict_set(&options, "rw_timeout", NETWORK_TIMEOUT_US, 0);
        }
        result = ff.avio_open2(&m_context->pb, url_bytes.constData(), AVIO_FLAG_WRITE, &m_context->interrupt_callback, &options);
        ff.av_dict_free(&options);
        if (result < 0){
            error = ff_error(result);
            return false;
        }
        m_network = network;
        if (m_video->codecpar->extradata_size > 0){
            return write_header(error);
        }
        return true;
    }

    //  Takes the packet of "codec" (its time base) and sends it (or keeps it
    //  until the header is written).
    bool write(AVPacket* packet, bool is_video, QString& error){
        const FFmpeg& ff = ffmpeg();
        if (packet->dts == AV_NOPTS_VALUE){
            packet->dts = packet->pts;
        }
        //  Which stream it is, in "stream_index"; its times stay in the time
        //  base of its encoder until it is written (the header of FLV sets
        //  the time base of the streams).
        packet->stream_index = is_video ? m_video->index : m_audio->index;
        m_bytes += (uint64_t)packet->size;

        if (!m_header){
            if (is_video && m_video->codecpar->extradata_size == 0 && (packet->flags & AV_PKT_FLAG_KEY)){
                const QByteArray sets = annexb_parameter_sets(packet->data, (size_t)packet->size);
                if (!sets.isEmpty()){
                    uint8_t* extradata = static_cast<uint8_t*>(ff.av_mallocz((size_t)sets.size() + AV_INPUT_BUFFER_PADDING_SIZE));
                    if (extradata == nullptr){
                        error = "out of memory.";
                        return false;
                    }
                    std::memcpy(extradata, sets.constData(), (size_t)sets.size());
                    m_video->codecpar->extradata = extradata;
                    m_video->codecpar->extradata_size = (int)sets.size();
                }
            }
            if (m_video->codecpar->extradata_size == 0){
                AVPacket* copy = ff.av_packet_clone(packet);
                if (copy == nullptr){
                    error = "out of memory.";
                    return false;
                }
                m_waiting.emplace_back(copy);
                if (m_waiting.size() > 1000){
                    error = "the H.264 encoder gives no header (SPS and PPS).";
                    return false;
                }
                return true;
            }
            if (!write_header(error)){
                return false;
            }
        }
        return send(packet, error);
    }

    bool header_written() const{
        return m_header;
    }
    uint64_t bytes() const{
        return m_bytes;
    }

    void close(bool trailer){
        const FFmpeg& ff = ffmpeg();
        m_waiting.clear();
        if (m_context == nullptr){
            return;
        }
        if (trailer && m_header){
            ff.av_write_trailer(m_context);
        }
        if (m_context->pb != nullptr){
            ff.avio_closep(&m_context->pb);
        }
        ff.avformat_free_context(m_context);
        m_context = nullptr;
    }

private:
    bool write_header(QString& error){
        const FFmpeg& ff = ffmpeg();
        AVDictionary* options = nullptr;
        if (m_network){
            //  Live: no length and size at the end.
            ff.av_dict_set(&options, "flvflags", "no_duration_filesize", 0);
        }
        const int result = ff.avformat_write_header(m_context, &options);
        ff.av_dict_free(&options);
        if (result < 0){
            error = "the header: " + ff_error(result);
            return false;
        }
        m_header = true;
        std::vector<PacketPtr> waiting;
        waiting.swap(m_waiting);
        for (PacketPtr& packet : waiting){
            if (!send(packet.get(), error)){
                return false;
            }
        }
        return true;
    }

    //  To the time base of its stream, and out.
    bool send(AVPacket* packet, QString& error){
        const FFmpeg& ff = ffmpeg();
        const bool is_video = packet->stream_index == m_video->index;
        AVCodecContext* codec = is_video ? m_video_codec : m_audio_codec;
        AVStream* stream = is_video ? m_video : m_audio;
        ff.av_packet_rescale_ts(packet, codec->time_base, stream->time_base);
        const int result = ff.av_interleaved_write_frame(m_context, packet);
        if (result < 0){
            error = ff_error(result);
            return false;
        }
        return true;
    }

private:
    const std::atomic<bool>& m_stop;
    AVFormatContext* m_context = nullptr;
    AVStream* m_video = nullptr;
    AVStream* m_audio = nullptr;
    AVCodecContext* m_video_codec = nullptr;
    AVCodecContext* m_audio_codec = nullptr;
    bool m_network = false;
    bool m_header = false;
    uint64_t m_bytes = 0;
    std::vector<PacketPtr> m_waiting;
};


//  Sends a frame (null: the end) and writes what comes out.
bool encode(AVCodecContext* codec, AVFrame* frame, Output& output, bool is_video, QString& error){
    const FFmpeg& ff = ffmpeg();
    int result = ff.avcodec_send_frame(codec, frame);
    //  A full encoder first gives its packets.
    PacketPtr packet(ff.av_packet_alloc());
    if (!packet){
        error = "out of memory.";
        return false;
    }
    bool sent = result >= 0;
    if (result < 0 && result != AVERROR(EAGAIN) && result != AVERROR_EOF){
        error = (is_video ? "H.264: " : "AAC: ") + ff_error(result);
        return false;
    }
    for (int round = 0; round < 2; round++){
        while (true){
            result = ff.avcodec_receive_packet(codec, packet.get());
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF){
                break;
            }
            if (result < 0){
                error = (is_video ? "H.264: " : "AAC: ") + ff_error(result);
                return false;
            }
            if (!output.write(packet.get(), is_video, error)){
                return false;
            }
        }
        if (sent){
            break;
        }
        //  The encoder was full: now that its packets are out, the frame again.
        result = ff.avcodec_send_frame(codec, frame);
        if (result < 0 && result != AVERROR(EAGAIN) && result != AVERROR_EOF){
            error = (is_video ? "H.264: " : "AAC: ") + ff_error(result);
            return false;
        }
        sent = true;
    }
    return true;
}


//  The sound: from the card (any rate and channels) to 48 kHz stereo, in
//  frames of the AAC encoder, with silence where the card gives none.
class SoundTrack{
public:
    SoundTrack(AVCodecContext* codec)
        : m_codec(codec)
        , m_frame_size(codec->frame_size > 0 ? codec->frame_size : 1024)
    {}
    ~SoundTrack(){
        if (m_resampler != nullptr){
            ffmpeg().swr_free(&m_resampler);
        }
    }

    //  Samples of the card (interleaved float, "rate" and "channels").
    bool add(const std::vector<float>& samples, int rate, int channels, QString& error){
        if (samples.empty() || rate <= 0 || channels <= 0){
            return true;
        }
        const FFmpeg& ff = ffmpeg();
        if (m_resampler == nullptr || rate != m_in_rate || channels != m_in_channels){
            if (m_resampler != nullptr){
                ff.swr_free(&m_resampler);
            }
            AVChannelLayout in_layout{};
            AVChannelLayout out_layout{};
            ff.av_channel_layout_default(&in_layout, channels);
            ff.av_channel_layout_default(&out_layout, AUDIO_CHANNELS);
            int result = ff.swr_alloc_set_opts2(
                &m_resampler,
                &out_layout, AV_SAMPLE_FMT_FLTP, AUDIO_RATE,
                &in_layout, AV_SAMPLE_FMT_FLT, rate,
                0, nullptr
            );
            ff.av_channel_layout_uninit(&in_layout);
            ff.av_channel_layout_uninit(&out_layout);
            if (result >= 0){
                result = ff.swr_init(m_resampler);
            }
            if (result < 0){
                error = "the sound could not be converted: " + ff_error(result);
                return false;
            }
            m_in_rate = rate;
            m_in_channels = channels;
        }
        const int in_count = (int)(samples.size() / (size_t)channels);
        const int out_most = (int)((int64_t)in_count * AUDIO_RATE / rate) + 256;
        std::vector<float> left((size_t)out_most);
        std::vector<float> right((size_t)out_most);
        uint8_t* outs[2] = {reinterpret_cast<uint8_t*>(left.data()), reinterpret_cast<uint8_t*>(right.data())};
        const uint8_t* ins[1] = {reinterpret_cast<const uint8_t*>(samples.data())};
        const int made = ff.swr_convert(m_resampler, outs, out_most, ins, in_count);
        if (made < 0){
            error = "the sound could not be converted: " + ff_error(made);
            return false;
        }
        m_left.insert(m_left.end(), left.begin(), left.begin() + made);
        m_right.insert(m_right.end(), right.begin(), right.begin() + made);
        return true;
    }

    //  Keeps the sound near the clock of the stream ("expected" samples by
    //  now): silence when the card gives too little, less when too much.
    void keep_time(int64_t expected){
        const int64_t have = m_sent + (int64_t)m_left.size();
        if (have < expected - AUDIO_RATE * 3 / 10){
            const size_t add = (size_t)(expected - AUDIO_RATE / 10 - have);
            m_left.insert(m_left.end(), add, 0.0f);
            m_right.insert(m_right.end(), add, 0.0f);
        }else if (have > expected + AUDIO_RATE / 2 && !m_left.empty()){
            const size_t drop = std::min(m_left.size(), (size_t)(have - expected - AUDIO_RATE / 10));
            m_left.erase(m_left.begin(), m_left.begin() + (std::ptrdiff_t)drop);
            m_right.erase(m_right.begin(), m_right.begin() + (std::ptrdiff_t)drop);
        }
    }

    //  Encodes all whole frames.
    bool flush(Output& output, QString& error){
        const FFmpeg& ff = ffmpeg();
        while (m_left.size() >= (size_t)m_frame_size){
            FramePtr frame(ff.av_frame_alloc());
            if (!frame){
                error = "out of memory.";
                return false;
            }
            frame->format = AV_SAMPLE_FMT_FLTP;
            frame->sample_rate = AUDIO_RATE;
            frame->nb_samples = m_frame_size;
            ff.av_channel_layout_default(&frame->ch_layout, AUDIO_CHANNELS);
            int result = ff.av_frame_get_buffer(frame.get(), 0);
            if (result < 0){
                error = "AAC: " + ff_error(result);
                return false;
            }
            std::memcpy(frame->data[0], m_left.data(), sizeof(float) * (size_t)m_frame_size);
            std::memcpy(frame->data[1], m_right.data(), sizeof(float) * (size_t)m_frame_size);
            m_left.erase(m_left.begin(), m_left.begin() + m_frame_size);
            m_right.erase(m_right.begin(), m_right.begin() + m_frame_size);
            frame->pts = m_sent;
            m_sent += m_frame_size;
            if (!encode(m_codec, frame.get(), output, false, error)){
                return false;
            }
        }
        return true;
    }

private:
    AVCodecContext* m_codec;
    const int m_frame_size;
    SwrContext* m_resampler = nullptr;
    int m_in_rate = 0;
    int m_in_channels = 0;
    std::vector<float> m_left;
    std::vector<float> m_right;
    int64_t m_sent = 0;
};

}



//  ---------------------------------------------------------------------
//  The stream
//  ---------------------------------------------------------------------

namespace{

//  What a run of the stream needs, fixed at its start.
struct Plan{
    QString url;            //  with the key: never in the log
    QString shown;          //  for the log
    bool network = true;
    QualitySpec spec;
    EncoderChoice encoder = EncoderChoice::AUTOMATIC;
    //  For the test: this many pictures, then the end (0: until stop).
    int test_frames = 0;
    //  The test makes its own pictures and sound (no card).
    bool test_pattern = false;
    //  The scene (AIPlaysAll_DirectStreamScene.h).
    PictureChoice picture = PictureChoice::CAPTURE_CARD;
    bool overlay = false;
    bool chat = false;
    std::string channel;
    //  The phone: the agent on the Pi (empty host: no phone is set up).
    QString phone_host;
    int phone_port = 0;
    QString phone_token;
};

//  The phone's picture is asked of the agent at this rate and width at most.
const int PHONE_FPS = 30;
const int PHONE_WIDTH = 720;
//  How often the overlay is drawn again (its timer counts seconds).
const int64_t OVERLAY_REDRAW_MS = 200;
//  The chat column is drawn again at least this often (and at each message).
const int64_t CHAT_REDRAW_MS = 5000;

class Streamer{
public:
    static Streamer& instance(){
        static Streamer streamer;
        return streamer;
    }
    ~Streamer(){
        m_stop.store(true);
        m_wake.notify_all();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }

    bool start(QString& error){
        if (running()){
            return true;
        }
        const FFmpeg& ff = ffmpeg();
        if (!ff.ok){
            error = ff.error;
            log_line("cannot start: " + ff.error.toStdString(), true);
            return false;
        }
        const DirectStreamOption& settings = direct_settings();
        Plan plan;
        plan.url = ingest_url(QString::fromStdString(settings.SERVER), stream_key());
        if (plan.url.isEmpty()){
            error = "no stream key is saved (panel Twitch, Stream without OBS).";
            log_line("cannot start: " + error.toStdString(), true);
            return false;
        }
        plan.shown = shown_url(QString::fromStdString(settings.SERVER));
        plan.spec = quality_spec(settings.QUALITY);
        plan.encoder = settings.ENCODER;
        plan.picture = settings.PICTURE;
        plan.overlay = settings.OVERLAY;
        plan.chat = settings.CHAT;
        plan.channel = Twitch::global_twitch_settings().CHANNEL;
        plan.phone_host = QString::fromStdString(std::string(GlobalSettings::instance().MOBILE_HOST)).trimmed();
        plan.phone_port = (int)GlobalSettings::instance().MOBILE_PORT.current_value();
        if (!plan.phone_host.isEmpty()){
            plan.phone_token = mobile_token();
        }
        if (plan.picture == PictureChoice::PHONE && plan.phone_host.isEmpty()){
            error = "no phone is set up (the Raspberry Pi in the setup), and the panel asks for the phone.";
            log_line("cannot start: " + error.toStdString(), true);
            return false;
        }
        if (plan.chat && plan.channel.empty()){
            log_line("no channel is set (panel Twitch, tab Settings): the stream has no chat column.", true);
        }
        if (m_thread.joinable()){
            m_thread.join();
        }
        //  Stopped and waited for when the program closes (not later, when
        //  the sound of Qt is gone).
        static bool quit_connected = false;
        QCoreApplication* app = QCoreApplication::instance();
        if (!quit_connected && app != nullptr){
            quit_connected = true;
            QObject::connect(app, &QCoreApplication::aboutToQuit, app, []{
                Streamer::instance().shutdown();
            });
        }
        start_sound(settings.SOUND);
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_status = Status();
            m_status.state = State::STARTING;
            m_status.sound = m_audio != nullptr;
            m_card_sound = m_audio != nullptr;
        }
        m_phone_ms.store(0);
        m_stop.store(false);
        m_running.store(true);
        g_wanted.store(true);
        log_line("starting to " + plan.shown.toStdString() + ", " +
            std::to_string(plan.spec.width) + "x" + std::to_string(plan.spec.height) + " " +
            std::to_string(plan.spec.fps) + " fps, " + std::to_string(plan.spec.video_kbps) + " kbps (" +
            ff.version.toStdString() + ").");
        m_thread = std::thread([this, plan]{
            run(plan);
        });
        return true;
    }

    void stop(){
        if (!running()){
            return;
        }
        log_line("stopping.");
        set_state(State::STOPPING);
        m_stop.store(true);
        m_wake.notify_all();
        stop_sound();
    }

    bool running() const{
        return m_running.load();
    }

    //  The program closes: stops and waits.
    void shutdown(){
        m_stop.store(true);
        m_wake.notify_all();
        stop_sound();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }

    Status status(){
        std::lock_guard<std::mutex> lg(m_lock);
        Status out = m_status;
        if (out.state == State::LIVE || out.state == State::RECONNECTING){
            out.live_ms = m_live_since > 0 ? now_ms() - m_live_since : 0;
        }
        const int64_t last = out.phone ? m_phone_ms.load() : g_frame_ms.load();
        out.picture = last != 0 && now_ms() - last <= PICTURE_RECENT_MS;
        out.chat = out.chat && m_chat.connected();
        return out;
    }

    //  The test of the program: the same path to a file, with made-up
    //  pictures and sound, in this thread. Returns what went wrong, empty
    //  when it went well; "encoder" says which one was used.
    static QString run_test(const QString& file, bool& skipped, QString& encoder){
        Plan plan;
        plan.url = file;
        plan.shown = file;
        plan.network = false;
        plan.spec = {640, 360, 30, 1000, 128};
        plan.test_frames = 60;
        plan.test_pattern = true;
        plan.overlay = true;
        plan.chat = true;
        plan.channel = "aiplaysall";
        std::atomic<bool> stop{false};
        Session session(plan, stop, nullptr, nullptr);
        QString error;
        const Session::Result result = session.run(error);
        skipped = result == Session::Result::NO_ENCODER;
        encoder = session.encoder_text();
        return result == Session::Result::DONE ? QString() : error;
    }

private:
    Streamer() = default;

    void set_state(State state, const QString& error = QString()){
        std::lock_guard<std::mutex> lg(m_lock);
        if (state == State::LIVE && m_live_since == 0){
            m_live_since = now_ms();
        }
        if (state == State::OFF){
            m_live_since = 0;
        }
        m_status.state = state;
        if (!error.isEmpty() || state == State::LIVE){
            m_status.error = error;
        }
    }

    void start_sound(bool on){
        stop_sound();
        if (!on){
            log_line("sound off (settings): the stream is silent.");
            return;
        }
        const std::string id = setup_card_audio_id();
        QAudioDevice device;
        for (const QAudioDevice& input : QMediaDevices::audioInputs()){
            if (!id.empty() && input.id().toStdString() == id){
                device = input;
                break;
            }
        }
        if (device.isNull()){
            log_line("no sound of a capture card is known (the setup page picks it): the stream is silent.", true);
            return;
        }
        QAudioFormat format;
        format.setSampleRate(AUDIO_RATE);
        format.setChannelCount(AUDIO_CHANNELS);
        format.setSampleFormat(QAudioFormat::Float);
        if (!device.isFormatSupported(format)){
            format = device.preferredFormat();
        }
        m_sound.set_format(format);
        if (!m_sound.isOpen()){
            m_sound.open(QIODevice::WriteOnly);
        }
        m_audio.reset(new QAudioSource(device, format));
        m_audio->start(&m_sound);
        log_line("sound: " + device.description().toStdString() + ", " +
            std::to_string(format.sampleRate()) + " Hz, " + std::to_string(format.channelCount()) + " channels.");
    }
    void stop_sound(){
        if (m_audio){
            m_audio->stop();
            m_audio.reset();
        }
        m_sound.clear();
    }

    class Session;

    void run(Plan plan){
        if (plan.chat && !plan.channel.empty()){
            m_chat.start(plan.channel);
            std::lock_guard<std::mutex> lg(m_lock);
            m_status.chat = true;
        }
        bool first = true;
        while (!m_stop.load()){
            set_state(first ? State::STARTING : State::RECONNECTING);
            Session session(plan, m_stop, this, &m_sound);
            QString error;
            const Session::Result result = session.run(error);
            {
                std::lock_guard<std::mutex> lg(m_lock);
                m_status.encoder = session.encoder_text();
            }
            if (m_stop.load()){
                break;
            }
            if (result == Session::Result::NO_ENCODER || result == Session::Result::FATAL){
                log_line("stopped: " + error.toStdString(), true);
                std::lock_guard<std::mutex> lg(m_lock);
                m_status.error = error;
                break;
            }
            log_line("the connection was lost (" + error.toStdString() + "); trying again in " +
                std::to_string(RETRY_MS / 1000) + " seconds.", true);
            {
                std::lock_guard<std::mutex> lg(m_lock);
                m_status.error = error;
                m_status.state = State::RECONNECTING;
            }
            first = false;
            std::unique_lock<std::mutex> lg(m_wait_lock);
            m_wake.wait_for(lg, std::chrono::milliseconds(RETRY_MS), [this]{ return m_stop.load(); });
        }
        m_chat.stop();
        g_wanted.store(false);
        {
            std::lock_guard<std::mutex> lg(g_frame_lock);
            g_frame = QVideoFrame();
        }
        {
            std::lock_guard<std::mutex> lg(m_lock);
            const QString error = m_status.error;
            m_status = Status();
            m_status.error = error;
            m_live_since = 0;
        }
        log_line("stopped.");
        m_running.store(false);
    }

    //  One connection: from opening the encoders to the end of the stream
    //  or a lost connection.
    class Session{
    public:
        enum class Result{
            DONE,           //  stopped, or the test is done
            LOST,           //  the connection: try again
            NO_ENCODER,     //  no H.264 encoder here
            FATAL,          //  something else that another try will not fix
        };

        Session(const Plan& plan, const std::atomic<bool>& stop, Streamer* owner, SoundBuffer* sound)
            : m_plan(plan)
            , m_stop(stop)
            , m_owner(owner)
            , m_sound(sound)
        {}

        QString encoder_text() const{
            return m_encoder;
        }

        Result run(QString& error){
            const FFmpeg& ff = ffmpeg();
            if (!ff.ok){
                error = ff.error;
                return Result::FATAL;
            }
            //  The encoder: the graphics chip first, unless the processor is asked.
            CodecPtr video;
            QString video_error;
            if (m_plan.encoder == EncoderChoice::AUTOMATIC){
                video = open_video(m_plan.spec, true, video_error);
                if (video){
                    m_encoder = "the graphics chip";
                }
            }
            if (!video){
                QString software_error;
                video = open_video(m_plan.spec, false, software_error);
                if (video){
                    m_encoder = "the processor";
                    if (!video_error.isEmpty()){
                        log_line("no H.264 on the graphics chip (" + video_error.toStdString() + "): the processor makes it.");
                    }
                }else{
                    error = video_error.isEmpty() ? software_error : video_error + " " + software_error;
                    return Result::NO_ENCODER;
                }
            }
            CodecPtr audio = open_audio(m_plan.spec, error);
            if (!audio){
                return Result::FATAL;
            }
            log_line("H.264 on " + m_encoder.toStdString() + ", AAC " + std::to_string(m_plan.spec.audio_kbps) + " kbps.");
            if (m_owner != nullptr){
                m_owner->set_encoder(m_encoder);
            }

            Output output(m_stop);
            if (!output.open(m_plan.url, m_plan.network, video.get(), audio.get(), error)){
                error = QString("%1 does not answer: %2").arg(m_plan.shown, error);
                return m_plan.network ? Result::LOST : Result::FATAL;
            }
            if (m_plan.network){
                log_line("connected to " + m_plan.shown.toStdString() + ".");
            }

            //  "base": the game and the chat column, as they last came;
            //  "picture": a copy of it with the overlay, for the encoder.
            FramePtr base(ff.av_frame_alloc());
            FramePtr picture(ff.av_frame_alloc());
            if (!base || !picture){
                error = "out of memory.";
                return Result::FATAL;
            }
            int result = 0;
            for (AVFrame* frame : {base.get(), picture.get()}){
                frame->format = AV_PIX_FMT_NV12;
                frame->width = m_plan.spec.width;
                frame->height = m_plan.spec.height;
                result = ff.av_frame_get_buffer(frame, 0);
                if (result < 0){
                    error = "a picture: " + ff_error(result);
                    return Result::FATAL;
                }
                fill_black(frame);
            }
            const SceneParts parts = scene_parts(
                m_plan.spec.width, m_plan.spec.height,
                m_plan.chat && !m_plan.channel.empty(), m_plan.overlay
            );
            const QString channel = QString::fromStdString(m_plan.channel);
            QImage overlay_image;
            int64_t overlay_drawn = 0;
            uint64_t chat_serial = 0;
            bool chat_connected = false;
            int64_t chat_drawn = 0;
            //  The phone, opened when its picture is wanted.
            std::unique_ptr<MobileVideo> phone_video;
            std::unique_ptr<MobileAudio> phone_audio;
            quint64 phone_serial = 0;
            quint64 phone_sound_at = 0;
            int64_t phone_unused_since = 0;
            bool showing_phone = false;
            const int64_t session_start = now_ms();

            SoundTrack sound(audio.get());
            Scaler scaler;
            QString said_problem;
            if (m_sound != nullptr){
                m_sound->clear();
            }

            const int fps = m_plan.spec.fps;
            const auto start = std::chrono::steady_clock::now();
            int64_t index = 0;
            int64_t last_frame_ms = -1;
            bool live_said = false;
            //  For the rates.
            int64_t window_start = now_ms();
            int64_t window_frames = 0;
            uint64_t window_bytes = 0;

            while (!m_stop.load()){
                if (m_plan.test_frames > 0 && index >= m_plan.test_frames){
                    break;
                }
                //  The time of this picture; late: leave some out.
                if (!m_plan.test_pattern){
                    const auto due = start + std::chrono::microseconds(index * 1000000 / fps);
                    const auto now = std::chrono::steady_clock::now();
                    if (now < due){
                        std::this_thread::sleep_until(due);
                    }else{
                        const int64_t behind = std::chrono::duration_cast<std::chrono::microseconds>(now - due).count() * fps / 1000000;
                        if (behind >= 2){
                            index += behind;
                            if (m_owner != nullptr){
                                m_owner->add_late((uint64_t)behind);
                            }
                        }
                    }
                }

                const int64_t now_tick = now_ms();

                //  The game: the card or the phone.
                bool use_phone = false;
                if (!m_plan.test_pattern && !m_plan.phone_host.isEmpty()){
                    switch (m_plan.picture){
                    case PictureChoice::PHONE:
                        use_phone = true;
                        break;
                    case PictureChoice::CAPTURE_CARD:
                        break;
                    case PictureChoice::AUTOMATIC:{
                        const int64_t last = g_frame_ms.load();
                        const bool card = last != 0 && now_tick - last <= PICTURE_RECENT_MS;
                        use_phone = !card && now_tick - session_start >= PICTURE_RECENT_MS;
                        break;
                    }
                    }
                }
                if (use_phone && !phone_video){
                    log_line("the phone's picture and sound, from the agent on " + m_plan.phone_host.toStdString() + ".");
                    phone_video = std::make_unique<MobileVideo>(
                        m_plan.phone_host, m_plan.phone_port, m_plan.phone_token,
                        std::min(PHONE_FPS, m_plan.spec.fps), PHONE_WIDTH, true
                    );
                    phone_video->start();
                    phone_audio = std::make_unique<MobileAudio>(m_plan.phone_host, m_plan.phone_port, m_plan.phone_token);
                    phone_audio->start();
                    phone_serial = 0;
                    phone_sound_at = 0;
                }
                if (use_phone){
                    phone_unused_since = 0;
                }else if (phone_video){
                    //  The card is back: the Pi rests after a while.
                    if (phone_unused_since == 0){
                        phone_unused_since = now_tick;
                    }else if (now_tick - phone_unused_since > 30000){
                        log_line("the capture card gives pictures again: the phone is closed.");
                        phone_video.reset();
                        phone_audio.reset();
                    }
                }
                if (use_phone != showing_phone){
                    showing_phone = use_phone;
                    last_frame_ms = -1;
                    phone_serial = 0;
                    fill_nv12(parts.game, Qt::black, base->data[0], base->linesize[0], base->data[1], base->linesize[1], base->width, base->height);
                    if (m_owner != nullptr){
                        m_owner->set_phone(use_phone, phone_audio != nullptr);
                    }
                }

                if (m_plan.test_pattern){
                    draw_test_pattern(base.get(), parts.game, index);
                }else if (use_phone){
                    QImage image;
                    quint64 serial = 0;
                    if (phone_video->latest(image, &serial) && serial != phone_serial){
                        phone_serial = serial;
                        QString problem;
                        if (!scaler.scale(image, base.get(), parts.game, problem) && problem != said_problem){
                            said_problem = problem;
                            log_line(problem.toStdString(), true);
                        }
                        if (m_owner != nullptr){
                            m_owner->phone_picture();
                        }
                    }
                }else{
                    QVideoFrame frame;
                    int64_t frame_ms = 0;
                    {
                        std::lock_guard<std::mutex> lg(g_frame_lock);
                        frame = g_frame;
                        frame_ms = g_frame_ms.load();
                    }
                    if (frame.isValid() && frame_ms != last_frame_ms){
                        last_frame_ms = frame_ms;
                        QString problem;
                        if (!scaler.scale(frame, base.get(), parts.game, problem) && problem != said_problem){
                            said_problem = problem;
                            log_line(problem.toStdString(), true);
                            if (m_owner != nullptr){
                                m_owner->set_error(problem);
                            }
                        }
                    }
                }

                //  The chat column: at each change, and now and then.
                if (!parts.chat.isEmpty()){
                    uint64_t serial = 0;
                    std::vector<ChatLine> lines;
                    bool connected = m_plan.test_pattern;
                    if (m_owner != nullptr){
                        serial = m_owner->chat().serial();
                        connected = m_owner->chat().connected();
                    }
                    if (chat_drawn == 0 || serial != chat_serial || connected != chat_connected || now_tick - chat_drawn >= CHAT_REDRAW_MS){
                        if (m_owner != nullptr){
                            lines = m_owner->chat().lines(serial);
                        }
                        chat_serial = serial;
                        chat_connected = connected;
                        chat_drawn = now_tick;
                        const QImage column = draw_chat(lines, channel, connected, parts.chat.size());
                        blend_nv12(
                            column, parts.chat.x(), parts.chat.y(),
                            base->data[0], base->linesize[0], base->data[1], base->linesize[1], base->width, base->height
                        );
                    }
                }

                //  The picture for the encoder: the base with the overlay on it.
                result = ff.av_frame_make_writable(picture.get());
                if (result < 0){
                    error = "a picture: " + ff_error(result);
                    return Result::FATAL;
                }
                result = ff.av_frame_copy(picture.get(), base.get());
                if (result < 0){
                    error = "a picture: " + ff_error(result);
                    return Result::FATAL;
                }
                if (!parts.overlay.isEmpty()){
                    if (now_tick - overlay_drawn >= OVERLAY_REDRAW_MS){
                        overlay_drawn = now_tick;
                        Twitch::StreamStatus game;
                        const bool have = m_plan.test_pattern ? (game = test_status(index), true) : overlay_status(game);
                        overlay_image = have ? draw_overlay(game, parts.overlay.size()) : QImage();
                        if (m_owner != nullptr){
                            m_owner->set_overlay(have);
                        }
                    }
                    if (!overlay_image.isNull()){
                        blend_nv12(
                            overlay_image, parts.overlay.x(), parts.overlay.y(),
                            picture->data[0], picture->linesize[0], picture->data[1], picture->linesize[1],
                            picture->width, picture->height
                        );
                    }
                }
                picture->pts = index;
                if (!encode(video.get(), picture.get(), output, true, error)){
                    return lost_or_fatal(output);
                }

                //  The sound up to the time of this picture.
                if (m_plan.test_pattern){
                    std::vector<float> tone((size_t)(AUDIO_RATE / fps) * AUDIO_CHANNELS);
                    for (size_t c = 0; c < tone.size() / AUDIO_CHANNELS; c++){
                        const double t = (double)(index * (AUDIO_RATE / fps) + (int64_t)c) / AUDIO_RATE;
                        const float value = (float)(0.2 * std::sin(2 * 3.14159265358979 * 440.0 * t));
                        tone[2 * c] = value;
                        tone[2 * c + 1] = value;
                    }
                    if (!sound.add(tone, AUDIO_RATE, AUDIO_CHANNELS, error)){
                        return Result::FATAL;
                    }
                }else{
                    if (m_sound != nullptr){
                        //  (Taken also while the phone is shown: none piles up.)
                        const std::vector<float> samples = m_sound->take();
                        if (!showing_phone && !sound.add(samples, m_sound->rate(), m_sound->channels(), error)){
                            return Result::FATAL;
                        }
                    }
                    if (showing_phone && phone_audio){
                        const QByteArray bytes = phone_audio->read_after(phone_sound_at);
                        std::vector<float> samples((size_t)bytes.size() / 2);
                        for (size_t c = 0; c < samples.size(); c++){
                            int16_t sample;
                            std::memcpy(&sample, bytes.constData() + 2 * c, 2);
                            samples[c] = (float)sample / 32768.0f;
                        }
                        if (!sound.add(samples, MobileAudio::SAMPLE_RATE, MobileAudio::CHANNELS, error)){
                            return Result::FATAL;
                        }
                    }
                    sound.keep_time((index + 1) * AUDIO_RATE / fps);
                }
                if (!sound.flush(output, error)){
                    return lost_or_fatal(output);
                }

                if (!live_said && output.header_written()){
                    live_said = true;
                    if (m_owner != nullptr){
                        m_owner->set_state(State::LIVE);
                        log_line("live.");
                    }
                }
                window_frames++;
                const int64_t now = now_ms();
                if (now - window_start >= 2000){
                    const uint64_t bytes = output.bytes();
                    if (m_owner != nullptr){
                        m_owner->set_rates(
                            (double)window_frames * 1000.0 / (double)(now - window_start),
                            (double)(bytes - window_bytes) * 8.0 / (double)(now - window_start)
                        );
                    }
                    window_start = now;
                    window_frames = 0;
                    window_bytes = bytes;
                }
                index++;
            }

            //  The end: what the encoders still have.
            if (!encode(video.get(), nullptr, output, true, error) ||
                !sound.flush(output, error) ||
                !encode(audio.get(), nullptr, output, false, error)
            ){
                if (m_plan.network){
                    return Result::DONE;    //  (stopped anyway)
                }
                return Result::FATAL;
            }
            output.close(true);
            return Result::DONE;
        }

    private:
        Result lost_or_fatal(Output& output){
            output.close(false);
            if (m_stop.load()){
                return Result::DONE;
            }
            return m_plan.network ? Result::LOST : Result::FATAL;
        }

        //  A picture that moves in "area", for the test.
        static void draw_test_pattern(AVFrame* frame, const QRect& area, int64_t index){
            const int x0 = std::max(0, area.left()) & ~1;
            const int y0 = std::max(0, area.top()) & ~1;
            const int x1 = std::min(frame->width, area.left() + area.width()) & ~1;
            const int y1 = std::min(frame->height, area.top() + area.height()) & ~1;
            for (int y = y0; y < y1; y++){
                uint8_t* row = frame->data[0] + (ptrdiff_t)y * frame->linesize[0];
                for (int x = x0; x < x1; x++){
                    row[x] = (uint8_t)(16 + ((x + y + index * 4) % 220));
                }
            }
            for (int y = y0 / 2; y < y1 / 2; y++){
                uint8_t* row = frame->data[1] + (ptrdiff_t)y * frame->linesize[1];
                for (int x = x0; x < x1; x += 2){
                    row[x] = (uint8_t)(64 + (x % 128));
                    row[x + 1] = (uint8_t)(64 + (y % 128));
                }
            }
        }
        //  The chat's game for the test: a vote that counts down.
        static Twitch::StreamStatus test_status(int64_t index){
            Twitch::StreamStatus status;
            status.phase = Twitch::Phase::VOTING;
            status.game = "Test: the stream without OBS";
            status.remaining_ms = std::max<int64_t>(0, 30000 - index * 1000 / 30);
            Twitch::Choice choice;
            choice.idea = "catch a Pikachu";
            choice.by = "ash";
            choice.votes = 2;
            status.choices.push_back(choice);
            return status;
        }

    private:
        const Plan m_plan;
        const std::atomic<bool>& m_stop;
        Streamer* m_owner;
        SoundBuffer* m_sound;
        QString m_encoder;
    };

    void add_late(uint64_t count){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.late += count;
    }
    void set_error(const QString& error){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.error = error;
    }
    void set_encoder(const QString& encoder){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.encoder = encoder;
    }
    void set_rates(double fps, double kbps){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.fps = fps;
        m_status.kbps = kbps;
    }
    //  The picture is the phone's (true) or the card's.
    void set_phone(bool phone, bool sound){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.phone = phone;
        m_status.sound = phone ? sound : m_card_sound;
    }
    void phone_picture(){
        m_phone_ms.store(now_ms());
    }
    void set_overlay(bool on){
        std::lock_guard<std::mutex> lg(m_lock);
        m_status.overlay = on;
    }
    const ChatReader& chat() const{
        return m_chat;
    }

private:
    std::mutex m_lock;
    Status m_status;
    int64_t m_live_since = 0;

    std::atomic<bool> m_stop{false};
    std::atomic<bool> m_running{false};
    std::mutex m_wait_lock;
    std::condition_variable m_wake;
    std::thread m_thread;

    //  The sound: made and stopped in the window's thread.
    SoundBuffer m_sound;
    std::unique_ptr<QAudioSource> m_audio;
    bool m_card_sound = false;
    //  When the last picture of the phone was taken.
    std::atomic<int64_t> m_phone_ms{0};
    //  The chat column: started and stopped in the thread of the stream.
    ChatReader m_chat;
};

}



//  ---------------------------------------------------------------------
//  The functions of the header
//  ---------------------------------------------------------------------

void offer(const QVideoFrame& frame){
    if (!g_wanted.load(std::memory_order_relaxed) || !frame.isValid()){
        return;
    }
    std::lock_guard<std::mutex> lg(g_frame_lock);
    g_frame = frame;
    g_frame_ms.store(now_ms());
}

bool start(QString& error){
    return Streamer::instance().start(error);
}
void stop(){
    Streamer::instance().stop();
}
Status status(){
    return Streamer::instance().status();
}
bool running(){
    return Streamer::instance().running();
}


void test_connection(std::function<void(bool ok)> done){
    const QString url = ingest_url(QString::fromStdString(direct_settings().SERVER), stream_key());
    const QString shown = shown_url(QString::fromStdString(direct_settings().SERVER));
    std::thread([url, shown, done]{
        bool ok = false;
        const FFmpeg& ff = ffmpeg();
        log_line("Test: start (" + shown.toStdString() + ").");
        if (!ff.ok){
            log_line("Test: FAILED: " + ff.error.toStdString(), true);
        }else if (url.isEmpty()){
            log_line("Test: FAILED: no stream key is saved.", true);
        }else{
            AVIOContext* io = nullptr;
            AVDictionary* options = nullptr;
            ff.av_dict_set(&options, "rw_timeout", NETWORK_TIMEOUT_US, 0);
            const QByteArray bytes = url.toUtf8();
            const int result = ff.avio_open2(&io, bytes.constData(), AVIO_FLAG_WRITE, nullptr, &options);
            ff.av_dict_free(&options);
            if (result < 0){
                log_line("Test: FAILED: " + shown.toStdString() + " does not take the stream: " + ff_error(result).toStdString(), true);
            }else{
                ok = true;
                ff.avio_closep(&io);
                log_line("Test: passed: Twitch's server answers and takes the key (" + ff.version.toStdString() + ").");
            }
        }
        QCoreApplication* app = QCoreApplication::instance();
        if (app != nullptr && done){
            QMetaObject::invokeMethod(app, [done, ok]{ done(ok); }, Qt::QueuedConnection);
        }
    }).detach();
}



//  ---------------------------------------------------------------------
//  The checks
//  ---------------------------------------------------------------------

int run_direct_stream_self_check(QString& log){
    int failed = 0;
    const auto check = [&](bool ok, const char* what){
        log += QString(ok ? "  OK      " : "  FAILED  ") + "stream without OBS: " + what + "\n";
        if (!ok){
            failed++;
        }
    };

    //  The qualities: even sizes, within what Twitch takes.
    bool qualities = true;
    for (Quality quality : {Quality::HD720_30, Quality::HD720_60, Quality::HD1080_30, Quality::HD1080_60}){
        const QualitySpec spec = quality_spec(quality);
        qualities &= spec.width % 2 == 0 && spec.height % 2 == 0 && spec.fps > 0 && spec.video_kbps <= 6000 && spec.audio_kbps <= 320;
    }
    check(qualities, "the qualities have even sizes and at most 6000 kbps");

    //  The address: the key in it, never in what the log shows.
    check(ingest_url(" rtmps://example/app/ ", " live_123 ") == "rtmps://example/app/live_123", "the address of the server and the key");
    check(ingest_url(TWITCH_SERVER, "").isEmpty() && ingest_url("", "live_1").isEmpty(), "no address without a server or a key");
    check(!shown_url("rtmps://example/app").contains("live_") && shown_url("rtmps://example/app//") == "rtmps://example/app/<stream key>",
        "the log shows the address without the key");

    //  The H.264 header from a key frame.
    {
        const uint8_t frame[] = {
            0, 0, 0, 1, 0x09, 0xf0,                 //  AUD
            0, 0, 0, 1, 0x67, 0x64, 0x00, 0x1f,     //  SPS
            0, 0, 1, 0x68, 0xee, 0x3c, 0x80,        //  PPS
            0, 0, 0, 1, 0x65, 0x88, 0x84, 0x00,     //  IDR
        };
        const uint8_t expected[] = {
            0, 0, 0, 1, 0x67, 0x64, 0x00, 0x1f,
            0, 0, 0, 1, 0x68, 0xee, 0x3c, 0x80,
        };
        const QByteArray sets = annexb_parameter_sets(frame, sizeof(frame));
        check(sets == QByteArray(reinterpret_cast<const char*>(expected), sizeof(expected)), "SPS and PPS are taken from a key frame");
        const uint8_t plain[] = {0, 0, 0, 1, 0x41, 0x9a, 0x00};
        check(annexb_parameter_sets(plain, sizeof(plain)).isEmpty(), "a frame without SPS gives no header");
    }

    //  The formats of the card.
    {
        bool swap = false;
        bool ok = av_format_of(QVideoFrameFormat::Format_NV12, swap) == AV_PIX_FMT_NV12 && !swap;
        ok &= av_format_of(QVideoFrameFormat::Format_YUYV, swap) == AV_PIX_FMT_YUYV422 && !swap;
        ok &= av_format_of(QVideoFrameFormat::Format_YV12, swap) == AV_PIX_FMT_YUV420P && swap;
        ok &= av_format_of(QVideoFrameFormat::Format_BGRA8888, swap) == AV_PIX_FMT_BGRA;
        ok &= av_format_of(QVideoFrameFormat::Format_Jpeg, swap) == AV_PIX_FMT_NONE;
        check(ok, "the pixel formats of a capture card");
    }
    {
        int x, y, w, h;
        fit(1920, 1080, 1280, 720, x, y, w, h);
        bool ok = x == 0 && y == 0 && w == 1280 && h == 720;
        fit(640, 480, 1280, 720, x, y, w, h);
        ok &= w == 960 && h == 720 && x == 160 && y == 0;
        fit(720, 480, 1280, 720, x, y, w, h);
        ok &= h == 720 && w % 2 == 0 && x % 2 == 0;
        check(ok, "a 4:3 picture gets black bars at the sides");
    }

    //  The scene: overlay, chat column, laying them on NV12.
    {
        QString scene_log;
        const int scene_failed = run_scene_self_check(scene_log);
        check(scene_failed == 0, "the scene (overlay, chat column) is drawn and laid on the picture");
        log += scene_log;
    }

    //  The libraries, and two seconds to a file (in a thread of its own:
    //  Media Foundation does not work in the window's thread, whose COM is
    //  single-threaded).
    const FFmpeg& ff = ffmpeg();
    check(ff.ok, ff.ok ? "FFmpeg of Qt Multimedia is loaded" : "FFmpeg of Qt Multimedia is loaded (it is not: see below)");
    if (!ff.ok){
        log += "    " + ff.error + "\n";
        return failed;
    }
    log += "    " + ff.version + "\n";
    const QString file = QDir::temp().filePath(QString("AIPlaysAll-DirectStream-test-%1.flv").arg(QCoreApplication::applicationPid()));
    QFile::remove(file);
    QString error;
    QString encoder;
    bool skipped = false;
    std::thread worker([&]{
        error = Streamer::run_test(file, skipped, encoder);
    });
    worker.join();
    if (skipped){
        log += "  SKIPPED stream without OBS: encoding (no H.264 encoder of Media Foundation here: " + error + ")\n";
        QFile::remove(file);
        return failed;
    }
    check(error.isEmpty(), "two seconds of a made-up picture with the overlay and the chat column, and a tone, are encoded to FLV");
    if (!error.isEmpty()){
        log += "    " + error + "\n";
    }else{
        log += "    H.264 on " + encoder + ", " + QString::number(QFileInfo(file).size()) + " bytes\n";
    }
    //  The file read back: one H.264 and one AAC stream.
    if (error.isEmpty()){
        AVFormatContext* input = nullptr;
        const QByteArray name = file.toUtf8();
        bool ok = ff.avformat_open_input(&input, name.constData(), nullptr, nullptr) >= 0;
        if (ok){
            ok = ff.avformat_find_stream_info(input, nullptr) >= 0 && input->nb_streams == 2;
            bool h264 = false;
            bool aac = false;
            for (unsigned c = 0; ok && c < input->nb_streams; c++){
                h264 |= input->streams[c]->codecpar->codec_id == AV_CODEC_ID_H264;
                aac |= input->streams[c]->codecpar->codec_id == AV_CODEC_ID_AAC;
            }
            ok = ok && h264 && aac;
            if (ok){
                const double seconds = input->duration > 0 ? (double)input->duration / AV_TIME_BASE : 0;
                log += "    read back: " + QString::number(seconds, 'f', 2) + " s\n";
                ok = seconds > 1.5 && seconds < 2.6;
            }
            ff.avformat_close_input(&input);
        }
        check(ok, "the file has H.264 and AAC and lasts about two seconds");
    }
    QFile::remove(file);
    return failed;
}



}
}
}
