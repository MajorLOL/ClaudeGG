/*  AIPlaysAll Pokemon GO Text (the text reader of the Pokemon GO bot, in C++)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include "AIPlaysAll_PokemonGoText.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Text{


namespace{

//  Python's str.isspace() (Qt's QChar::isSpace() does not have the separators of the old ASCII).
bool is_space(QChar c){
    return c.isSpace() || (c.unicode() >= 0x1c && c.unicode() <= 0x1f);
}
//  str.strip() and str.split().
QString stripped(const QString& text){
    qsizetype begin = 0;
    qsizetype end = text.size();
    while (begin < end && is_space(text[begin])){
        begin++;
    }
    while (end > begin && is_space(text[end - 1])){
        end--;
    }
    return text.mid(begin, end - begin);
}
QStringList split_white(const QString& text){
    QStringList words;
    QString word;
    for (QChar c : text){
        if (is_space(c)){
            if (!word.isEmpty()){
                words << word;
                word.clear();
            }
        }else{
            word += c;
        }
    }
    if (!word.isEmpty()){
        words << word;
    }
    return words;
}
//  Python's //.
int floor_div(int a, int b){
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))){
        q--;
    }
    return q;
}

//  int() and float() of a field of the table.
int to_int(const QString& field, const char* what){
    bool ok = false;
    const int value = stripped(field).toInt(&ok);
    if (!ok){
        throw std::runtime_error(std::string("the table of the text reader has no number in '") + what + "': " + field.toStdString());
    }
    return value;
}
double to_float(const QString& field){
    bool ok = false;
    const double value = stripped(field).toDouble(&ok);
    if (!ok){
        throw std::runtime_error("the table of the text reader has no number in 'conf': " + field.toStdString());
    }
    return value;
}

struct Piece{
    QString text;
    int x = 0;
    int y = 0;
    int h = 0;
};

}


Nav::Lines lines_from_tsv(const QString& tsv, double scale, int y0){
    //  (The table is read without quoting rules: a word that is read as a single double quote would otherwise swallow
    //  every word after it.)
    QStringList rows = tsv.split('\n');
    QStringList head;
    int left = -1, top = -1, width = -1, height = -1, conf = -1, text = -1;
    bool first = true;
    std::vector<Piece> words;
    for (QString row : rows){
        if (row.endsWith('\r')){
            row.chop(1);
        }
        if (first){
            first = false;
            head = row.split('\t');
            left = (int)head.indexOf("left");
            top = (int)head.indexOf("top");
            width = (int)head.indexOf("width");
            height = (int)head.indexOf("height");
            conf = (int)head.indexOf("conf");
            text = (int)head.indexOf("text");
            continue;
        }
        if (row.isEmpty()){
            continue;
        }
        const QStringList parts = row.split('\t');
        auto field = [&](int index) -> std::optional<QString>{
            if (index < 0 || index >= parts.size()){
                return std::nullopt;
            }
            return parts[index];
        };
        const QString t = stripped(field(text).value_or(QString()));
        if (t.isEmpty()){
            continue;
        }
        const std::optional<QString> c = field(conf);
        const double confidence = (c.has_value() && !c->isEmpty()) ? to_float(*c) : -1.0;      //  (float(r.get("conf") or -1))
        if (!(confidence >= 40)){
            continue;
        }
        const int l = to_int(field(left).value_or(QString()), "left");
        const int w = to_int(field(width).value_or(QString()), "width");
        const int tp = to_int(field(top).value_or(QString()), "top");
        const int h = to_int(field(height).value_or(QString()), "height");
        Piece piece;
        piece.text = t.toUpper();
        piece.x = (int)(((double)l + (double)w / 2) / scale);
        piece.y = (int)(((double)tp + (double)h / 2) / scale) + y0;
        piece.h = (int)((double)h / scale);
        words.push_back(piece);
    }
    std::stable_sort(words.begin(), words.end(), [](const Piece& a, const Piece& b){
        return a.y != b.y ? a.y < b.y : a.x < b.x;
    });
    std::vector<std::vector<Piece>> lines;
    for (const Piece& w : words){
        if (!lines.empty() && std::abs(lines.back().back().y - w.y) < w.h * 0.7){
            lines.back().push_back(w);
        }else{
            lines.push_back({w});
        }
    }
    Nav::Lines result;
    for (std::vector<Piece>& line : lines){
        std::stable_sort(line.begin(), line.end(), [](const Piece& a, const Piece& b){ return a.x < b.x; });
        Nav::Line out;
        int sum = 0;
        QStringList texts;
        for (const Piece& w : line){
            texts << w.text;
            sum += w.y;
            out.words.push_back(Nav::Word{w.text, w.x, w.y});
        }
        out.text = texts.join(' ');
        out.x = line.front().x;
        out.y = floor_div(sum, (int)line.size());
        result.push_back(out);
    }
    return result;
}

QString one_line(const QString& raw){
    return split_white(raw).join(' ');
}


QString Reader::find_program(){
    const QString given = qEnvironmentVariable("AIPLAYSALL_TESSERACT");
    if (!given.isEmpty() && QFile::exists(given)){
        return given;
    }
    QString found = QStandardPaths::findExecutable("tesseract");
    if (!found.isEmpty()){
        return found;
    }
#ifdef Q_OS_WIN
    const QStringList folders = {
        "C:/Program Files/Tesseract-OCR",
        "C:/Program Files (x86)/Tesseract-OCR",
        qEnvironmentVariable("LOCALAPPDATA") + "/Programs/Tesseract-OCR",
    };
    for (const QString& folder : folders){
        found = QStandardPaths::findExecutable("tesseract", {folder});
        if (!found.isEmpty()){
            return found;
        }
    }
#endif
    return QString();
}

struct Reader::Cache{
    struct Entry{
        QString key;
        QByteArray output;
    };
    std::mutex lock;
    std::deque<Entry> entries;          //  the newest at the back
};

Reader::Reader(const QString& program)
    : m_program(program.isEmpty() ? find_program() : program)
    , m_cache(std::make_shared<Cache>())
{}

namespace{

const size_t CACHE_ENTRIES = 24;

//  A fingerprint of the pixels (FNV-1a, row by row: a part of a picture need not be one block).
uint64_t fingerprint(const cv::Mat& img){
    uint64_t hash = 14695981039346656037ull;
    const size_t row_bytes = (size_t)img.cols * img.elemSize();
    for (int r = 0; r < img.rows; r++){
        const uchar* p = img.ptr<uchar>(r);
        for (size_t i = 0; i < row_bytes; i++){
            hash = (hash ^ p[i]) * 1099511628211ull;
        }
    }
    return hash;
}

//  Runs the program with a picture on its standard input.  false: it did not start.
bool run_program(const QString& program, const QStringList& arguments, const std::vector<uchar>& png, int timeout_msec, QByteArray& output){
    QProcess process;
    //  One thread for each reading: the pictures are small, and with OpenMP's many threads on a busy computer a
    //  reading took several times as long (Tesseract's own advice for many small pictures).
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    if (!environment.contains("OMP_THREAD_LIMIT")){
        environment.insert("OMP_THREAD_LIMIT", "1");
    }
    process.setProcessEnvironment(environment);
    process.start(program, arguments);
    if (!process.waitForStarted(10000)){
        return false;
    }
    process.write(reinterpret_cast<const char*>(png.data()), (qint64)png.size());
    process.closeWriteChannel();
    if (!process.waitForFinished(timeout_msec)){
        process.kill();
        process.waitForFinished(2000);
        throw std::runtime_error("the tesseract program did not answer in " + std::to_string(timeout_msec / 1000) + " s");
    }
    output = process.readAllStandardOutput();
    return true;
}

cv::Mat grey_of(const cv::Mat& crop, double scale){
    cv::Mat work = crop;
    if (scale != 1.0){
        cv::resize(crop, work, cv::Size(), scale, scale, cv::INTER_AREA);
    }
    if (work.channels() == 1){
        return work;
    }
    cv::Mat grey;
    cv::cvtColor(work, grey, work.channels() == 4 ? cv::COLOR_BGRA2GRAY : cv::COLOR_BGR2GRAY);
    return grey;
}

}

bool Reader::run(const QStringList& arguments, const cv::Mat& grey, int timeout_msec, QByteArray& output) const{
    const QString key = arguments.join(' ') + QString(" %1x%2x%3 %4").arg(grey.cols).arg(grey.rows).arg(grey.type())
        .arg(QString::number((qulonglong)fingerprint(grey), 16));
    {
        std::lock_guard<std::mutex> lg(m_cache->lock);
        for (const Cache::Entry& entry : m_cache->entries){
            if (entry.key == key){
                output = entry.output;
                return true;
            }
        }
    }
    std::vector<uchar> png;
    cv::imencode(".png", grey, png);
    if (!run_program(m_program, arguments, png, timeout_msec, output)){
        return false;
    }
    std::lock_guard<std::mutex> lg(m_cache->lock);
    m_cache->entries.push_back(Cache::Entry{key, output});
    while (m_cache->entries.size() > CACHE_ENTRIES){
        m_cache->entries.pop_front();
    }
    return true;
}

Nav::Lines Reader::lines(const cv::Mat& img, int y0, std::optional<int> y1, double scale) const{
    if (!available()){
        return {};
    }
    //  (img[y0:y1] of Python: the rows that are there)
    const int from = std::clamp(y0, 0, img.rows);
    const int to = std::clamp(y1.has_value() ? *y1 : img.rows, from, img.rows);
    if (to <= from || img.cols <= 0){
        return {};
    }
    QByteArray output;
    if (!run({"stdin", "stdout", "--psm", "11", "tsv"}, grey_of(img.rowRange(from, to), scale), 40000, output)){
        return {};
    }
    return lines_from_tsv(QString::fromUtf8(output), scale, y0);
}

std::optional<QString> Reader::table(const cv::Mat& img) const{
    if (!available() || img.empty()){
        return std::nullopt;
    }
    QByteArray output;
    if (!run({"stdin", "stdout", "--psm", "11", "tsv"}, img.channels() == 1 ? img : grey_of(img, 1.0), 30000, output)){
        return std::nullopt;
    }
    return QString::fromUtf8(output);
}

QString Reader::line(const cv::Mat& img, int lines) const{
    if (!available() || img.empty()){
        return QString();
    }
    QByteArray output;
    try{
        if (!run({"stdin", "stdout", "--psm", lines == 1 ? "7" : "6"}, img.channels() == 1 ? img : grey_of(img, 1.0), 20000, output)){
            return QString();
        }
    }catch (const std::runtime_error&){
        return QString();                       //  (a reading that takes too long is no reading)
    }
    return one_line(QString::fromUtf8(output));
}

QString Reader::chars_line(const cv::Mat& img, const QString& chars) const{
    if (!available() || img.empty()){
        return QString();
    }
    QByteArray output;
    try{
        if (!run({"stdin", "stdout", "--psm", "7", "-c", "tessedit_char_whitelist=" + chars}, img.channels() == 1 ? img : grey_of(img, 1.0), 20000, output)){
            return QString();
        }
    }catch (const std::runtime_error&){
        return QString();                       //  (a reading that takes too long is no reading: subprocess.TimeoutExpired)
    }
    return QString::fromUtf8(output).trimmed();
}


//  ---- the check

namespace{

QString describe(const Nav::Lines& lines){
    QStringList parts;
    for (const Nav::Line& line : lines){
        QStringList words;
        for (const Nav::Word& w : line.words){
            words << QString("%1@%2,%3").arg(w.text).arg(w.x).arg(w.y);
        }
        parts << QString("[%1 | %2,%3 | %4]").arg(line.text).arg(line.x).arg(line.y).arg(words.join(' '));
    }
    return parts.join(' ');
}

Nav::Lines lines_of(const QJsonArray& array){
    Nav::Lines lines;
    for (const QJsonValue& v : array){
        const QJsonArray a = v.toArray();
        Nav::Line line;
        line.text = a.at(0).toString();
        line.x = a.at(1).toInt();
        line.y = a.at(2).toInt();
        for (const QJsonValue& w : a.at(3).toArray()){
            const QJsonArray word = w.toArray();
            line.words.push_back(Nav::Word{word.at(0).toString(), word.at(1).toInt(), word.at(2).toInt()});
        }
        lines.push_back(line);
    }
    return lines;
}

bool same(const Nav::Lines& a, const Nav::Lines& b){
    if (a.size() != b.size()){
        return false;
    }
    for (size_t i = 0; i < a.size(); i++){
        if (a[i].text != b[i].text || a[i].x != b[i].x || a[i].y != b[i].y || a[i].words.size() != b[i].words.size()){
            return false;
        }
        for (size_t k = 0; k < a[i].words.size(); k++){
            if (a[i].words[k].text != b[i].words[k].text || a[i].words[k].x != b[i].words[k].x || a[i].words[k].y != b[i].words[k].y){
                return false;
            }
        }
    }
    return true;
}

}

int run_text_checks(const QString& golden, QStringList& report){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the tables of the text reader are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    const QJsonArray texts = root.value("texts").toArray();
    if (cases.isEmpty() || texts.isEmpty()){
        report << "FAILED: the file of tables of the text reader is empty or not right: " + golden;
        return 1;
    }
    int wrong = 0;
    for (const QJsonValue& value : cases){
        const QJsonObject one = value.toObject();
        const Nav::Lines want = lines_of(one.value("lines").toArray());
        Nav::Lines got;
        try{
            got = lines_from_tsv(one.value("tsv").toString(), one.value("scale").toDouble(), one.value("y0").toInt());
        }catch (const std::exception& e){
            wrong++;
            report << "FAILED: " + one.value("id").toString() + ": " + e.what();
            continue;
        }
        if (!same(got, want)){
            wrong++;
            if (wrong <= 8){
                report << "FAILED: " + one.value("id").toString() + ": gamebot.py made " + describe(want) + ", the port " + describe(got);
            }
        }
    }
    for (const QJsonValue& value : texts){
        const QJsonObject one = value.toObject();
        if (one_line(one.value("raw").toString()) != one.value("line").toString()){
            wrong++;
            report << "FAILED: the text '" + one.value("raw").toString() + "' is one line '" + one_line(one.value("raw").toString()) + "', gamebot.py says '" + one.value("line").toString() + "'";
        }
    }
    report << QString("%1 tables and %2 texts made into lines as gamebot.py makes them, %3 of them went another way").arg(cases.size()).arg(texts.size()).arg(wrong);

    //  The program itself, where there is one: a picture with words drawn on it.
    const Reader reader;
    if (reader.available()){
        cv::Mat picture(600, 1768, CV_8UC3, cv::Scalar(255, 255, 255));
        cv::putText(picture, "NEXT BATTLE", cv::Point(300, 200), cv::FONT_HERSHEY_SIMPLEX, 4.0, cv::Scalar(0, 0, 0), 8);
        cv::putText(picture, "GOOD EFFORT", cv::Point(300, 450), cv::FONT_HERSHEY_SIMPLEX, 4.0, cv::Scalar(0, 0, 0), 8);
        bool found_next = false;
        bool found_effort = false;
        QString seen;
        try{
            for (const Nav::Line& line : reader.lines(picture)){
                seen += line.text + "; ";
                found_next = found_next || line.text.contains("NEXT");
                found_effort = found_effort || line.text.contains("EFFORT");
            }
        }catch (const std::exception& e){
            seen = e.what();
        }
        const cv::Mat plain = picture(cv::Rect(0, 100, 1768, 150)).clone();
        const QString one = reader.line(plain);
        if (!(found_next && found_effort) || !one.contains("NEXT")){
            wrong++;
            report << "FAILED: the tesseract program (" + reader.program() + ") read '" + seen + "' and '" + one + "' from a picture of NEXT BATTLE and GOOD EFFORT";
        }else{
            report << "the tesseract program (" + reader.program() + ") reads words with their places";
        }
    }else{
        report << "no tesseract program here: only the tables were tried";
    }
    return wrong;
}


}
}
}
}
