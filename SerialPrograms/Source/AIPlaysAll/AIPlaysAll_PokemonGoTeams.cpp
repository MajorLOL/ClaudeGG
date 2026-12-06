/*  AIPlaysAll Pokemon GO Teams (your Pokémon on the phone: the scan of the storage, the leagues, the tags and the moves of the teams)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoTeams.h.  What gamebot.py does is followed line by line, down to the order of the taps, the waits and the log lines.
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <opencv2/imgproc.hpp>
#include <QDateTime>
#include <QRegularExpression>
#include <QSet>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPy.h"
#include "AIPlaysAll_PokemonGoTeams.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Teams{

namespace{

using Py::py_strip;
using Py::py_title;
using Py::py_repr;

const char* const TYPE_WORDS[] = {
    "NORMAL", "FIRE", "WATER", "GRASS", "ELECTRIC", "ICE", "FIGHTING", "POISON", "GROUND", "FLYING",
    "PSYCHIC", "BUG", "ROCK", "GHOST", "DRAGON", "DARK", "STEEL", "FAIRY",
};

const QRegularExpression::PatternOptions UCP = QRegularExpression::UseUnicodePropertiesOption;

struct Word{
    QString w;
    int x;
    int y;
};
std::vector<Word> words_of(const Nav::Lines& lines){
    std::vector<Word> out;
    for (const Nav::Line& line : lines){
        for (const Nav::Word& w : line.words){
            out.push_back(Word{w.text, w.x, w.y});
        }
    }
    return out;
}

bool like(const QString& word, const QString& target, double th = 0.8){
    return Nav::similarity(word, target) >= th;
}

//  _xy(img, frac)
std::pair<int, int> xy(const cv::Mat& img, double fx, double fy){
    return {(int)(fx * img.cols), (int)(fy * img.rows)};
}
void tap_at(Host& host, const std::pair<int, int>& p){
    host.tap(p.first, p.second);
}

//  What Python prints of a number that may be None, and of a list of numbers.
QString py_opt(const std::optional<int>& x){
    return x.has_value() ? QString::number(*x) : QString("None");
}
QString py_list(const std::optional<std::vector<int>>& x){
    if (!x.has_value()){
        return "None";
    }
    QStringList parts;
    for (int v : *x){
        parts.append(QString::number(v));
    }
    return "[" + parts.join(", ") + "]";
}
QString py_name(const QString& name){
    return name.isEmpty() ? QString("None") : name;
}
//  repr of a level: 21.0, 21.5
QString py_level(double level){
    return level == std::floor(level) ? QString::number(level, 'f', 1) : QString::number(level, 'g', 17);
}

void type_text(Host& host, const QString& text){
    QString t = text;
    t.remove('\'');
    t.replace(" ", "%s");
    host.shell({"shell", "input text '" + t + "'"});
}

//  _bag_to_map() where Python has it in a finally: also when the phone (or the person) throws.
template <typename Fn>
auto with_way_back(Host& host, Fn fn) -> decltype(fn()){
    try{
        return fn();
    }catch (const std::exception&){
        Bag::bag_to_map(host);
        throw;
    }
}

cv::Mat gray_crop(const cv::Mat& img, const double box[4]){
    //  box: (y0, y1, x0, x1) fractions; numpy cuts the end at the edge
    const int h = img.rows;
    const int w = img.cols;
    const int y0 = std::clamp((int)(box[0] * h), 0, h);
    const int y1 = std::clamp((int)(box[1] * h), y0, h);
    const int x0 = std::clamp((int)(box[2] * w), 0, w);
    const int x1 = std::clamp((int)(box[3] * w), x0, w);
    cv::Mat g;
    if (y1 <= y0 || x1 <= x0){
        return g;
    }
    cv::cvtColor(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)), g, cv::COLOR_BGR2GRAY);
    return g;
}

cv::Mat scaled(const cv::Mat& g, double target){
    const double sc = target / g.rows;
    cv::Mat out;
    cv::resize(g, out, cv::Size(), sc, sc, cv::INTER_CUBIC);
    return out;
}

cv::Mat otsu_dark_text(const cv::Mat& g, int border){
    cv::Mat b;
    cv::threshold(g, b, 0, 255, cv::THRESH_BINARY + cv::THRESH_OTSU);
    if ((double)(b.total() - (size_t)cv::countNonZero(b)) / (double)b.total() > 0.5){
        b = 255 - b;
    }
    cv::Mat out;
    cv::copyMakeBorder(b, out, border, border, border, border, cv::BORDER_CONSTANT, cv::Scalar(255));
    return out;
}

std::optional<int> cp_in(const QString& t, bool plain_number_too){
    static const QRegularExpression with_p("[Pp]\\s*(\\d{2,5})", UCP);
    static const QRegularExpression only("^(\\d{2,5})$", UCP);
    QRegularExpressionMatch m = with_p.match(t);
    if (m.hasMatch()){
        return m.captured(1).toInt();
    }
    if (plain_number_too){
        m = only.match(t);
        if (m.hasMatch()){
            return m.captured(1).toInt();
        }
    }
    return std::nullopt;
}

std::optional<int> read_cp_white(Host& host, const cv::Mat& img){
    const int h = img.rows;
    const int w = img.cols;
    const int y0 = (int)(CP_BOX[0] * h);
    const int y1 = std::min((int)(CP_BOX[1] * h), h);
    const int x0 = (int)(CP_BOX[2] * w);
    const int x1 = std::min((int)(CP_BOX[3] * w), w);
    if (y1 <= y0 || x1 <= x0){
        return std::nullopt;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)), hsv, cv::COLOR_BGR2HSV);
    cv::Mat mask(hsv.rows, hsv.cols, CV_8U, cv::Scalar(0));
    for (int r = 0; r < hsv.rows; r++){
        const cv::Vec3b* p = hsv.ptr<cv::Vec3b>(r);
        uchar* m = mask.ptr<uchar>(r);
        for (int c = 0; c < hsv.cols; c++){
            m[c] = (p[c][2] > 200 && p[c][1] < 70) ? 1 : 0;
        }
    }
    cv::Mat lab, st, cen;
    const int n = cv::connectedComponentsWithStats(mask, lab, st, cen, 8);
    const int ch = mask.rows;
    const int cw = mask.cols;
    cv::Mat keep(ch, cw, CV_8U, cv::Scalar(0));
    bool any = false;
    for (int i = 1; i < n; i++){
        const int bw = st.at<int>(i, cv::CC_STAT_WIDTH);
        const int bh = st.at<int>(i, cv::CC_STAT_HEIGHT);
        const int area = st.at<int>(i, cv::CC_STAT_AREA);
        if (0.12 * ch < bh && bh < 0.7 * ch && bw < 0.2 * cw && area > 4){       //  (letters; not the arc, not specks)
            keep.setTo(255, lab == i);
            any = true;
        }
    }
    if (!any){
        return std::nullopt;
    }
    const double sc = 100.0 / ch;
    cv::Mat pic;
    cv::resize(255 - keep, pic, cv::Size(), sc, sc, cv::INTER_CUBIC);
    cv::copyMakeBorder(pic, pic, 20, 20, 20, 20, cv::BORDER_CONSTANT, cv::Scalar(255));
    return cp_in(host.tess_line(pic, CP_CHARS), true);
}

//  _bar_row(): (start, end, filled length) of the longest bar on one row of pixels.
std::optional<std::array<int, 3>> bar_row(const cv::Vec3b* row, int n, double k){
    std::vector<bool> fill((size_t)n);
    std::vector<int> cols;
    for (int c = 0; c < n; c++){
        const int h = row[c][0];
        const int s = row[c][1];
        const int v = row[c][2];
        fill[(size_t)c] = s > 60 && v > 150 && (h <= 25 || h >= 160);
        const bool grey = s < 40 && v > 170 && v < 242;
        if (fill[(size_t)c] || grey){
            cols.push_back(c);
        }
    }
    if (cols.size() < 2){
        return std::nullopt;
    }
    std::vector<std::pair<int, int>> runs;
    int start = cols[0];
    int prev = cols[0];
    for (size_t i = 1; i < cols.size(); i++){
        const int c = cols[i];
        if (c - prev > 24 * k){
            runs.emplace_back(start, prev);
            start = c;
        }
        prev = c;
    }
    runs.emplace_back(start, prev);
    size_t best = 0;
    for (size_t i = 1; i < runs.size(); i++){
        if (runs[i].second - runs[i].first > runs[best].second - runs[best].first){
            best = i;
        }
    }
    const int a = runs[best].first;
    const int b = runs[best].second;
    int filled = 0;
    for (int c = a; c <= b; c++){
        if (fill[(size_t)c]){
            filled = c - a + 1;
        }
    }
    return std::array<int, 3>{a, b, filled};
}

QString reads_of(const Nav::Lines& lines, int n){
    return Nav::reads(lines, n);
}

QString plain_name(const QString& text){
    return Bag::plain_name(text);
}

}


//  ---------------------------------------------------------------------
//  The readers
//  ---------------------------------------------------------------------

std::optional<std::pair<int, int>> green_button(const cv::Mat& img, double y0, double y1){
    const int h = img.rows;
    const int w = img.cols;
    const int r0 = (int)(y0 * h);
    const int r1 = std::min((int)(y1 * h), h);
    if (r1 <= r0){
        return std::nullopt;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Rect(0, r0, w, r1 - r0)), hsv, cv::COLOR_BGR2HSV);
    cv::Mat mask(hsv.rows, hsv.cols, CV_8U, cv::Scalar(0));
    for (int r = 0; r < hsv.rows; r++){
        const cv::Vec3b* p = hsv.ptr<cv::Vec3b>(r);
        uchar* m = mask.ptr<uchar>(r);
        for (int c = 0; c < hsv.cols; c++){
            m[c] = (p[c][0] >= 35 && p[c][0] <= 90 && p[c][1] > 70 && p[c][2] > 140) ? 1 : 0;
        }
    }
    cv::Mat lab, st, cen;
    const int n = cv::connectedComponentsWithStats(mask, lab, st, cen, 8);
    bool found = false;
    int best_area = 0;
    std::pair<int, int> best;
    for (int i = 1; i < n; i++){
        const int bw = st.at<int>(i, cv::CC_STAT_WIDTH);
        const int bh = st.at<int>(i, cv::CC_STAT_HEIGHT);
        const int area = st.at<int>(i, cv::CC_STAT_AREA);
        if (bw > 0.25 * w && 0.03 * h < bh && bh < 0.15 * h && area > 0.5 * bw * bh && (!found || area > best_area)){
            found = true;
            best_area = area;
            best = {(int)cen.at<double>(i, 0), (int)(cen.at<double>(i, 1) + y0 * h)};
        }
    }
    if (!found){
        return std::nullopt;
    }
    return best;
}

std::optional<std::vector<int>> bars(const cv::Mat& img){
    const int H = img.rows;
    const int W = img.cols;
    const double k = H / 2208.0;
    const int x0 = (int)(BARS_BOX[0] * W);
    const int y0 = (int)(BARS_BOX[1] * H);
    const int x1 = std::min((int)(BARS_BOX[2] * W), W);
    const int y1 = std::min((int)(BARS_BOX[3] * H), H);
    if (x1 <= x0 || y1 <= y0){
        return std::nullopt;
    }
    cv::Mat hsv;
    cv::cvtColor(img(cv::Rect(x0, y0, x1 - x0, y1 - y0)), hsv, cv::COLOR_BGR2HSV);
    struct Band{
        std::vector<std::array<int, 3>> rows;
        int last = 0;
        int y = 0;
    };
    std::vector<Band> bands;
    int cur = -1;
    const int step = std::max(1, (int)(3 * k));
    for (int r = 0; r < hsv.rows; r += step){
        const std::optional<std::array<int, 3>> got = bar_row(hsv.ptr<cv::Vec3b>(r), hsv.cols, k);
        if (got.has_value() && (*got)[1] - (*got)[0] >= 0.15 * W){
            if (cur >= 0 && r - bands[(size_t)cur].last <= 12 * k){
                bands[(size_t)cur].rows.push_back(*got);
                bands[(size_t)cur].last = r;
            }else{
                Band b;
                b.rows.push_back(*got);
                b.last = r;
                b.y = r;
                bands.push_back(b);
                cur = (int)bands.size() - 1;
            }
        }
    }
    struct Best{
        int y, a, e, f;
    };
    std::vector<Best> best;
    for (const Band& b : bands){                            //  per band: its longest row (the middle of the bar)
        size_t i = 0;
        for (size_t j = 1; j < b.rows.size(); j++){
            if (b.rows[j][1] - b.rows[j][0] > b.rows[i][1] - b.rows[i][0]){
                i = j;
            }
        }
        best.push_back(Best{b.y, b.rows[i][0], b.rows[i][1], b.rows[i][2]});
    }
    for (int i = 0; i + 2 < (int)best.size(); i++){         //  three bars in a row of (nearly) the same length
        const Best* trio = &best[(size_t)i];
        int lo = trio[0].e - trio[0].a;
        int hi = lo;
        int shift = 0;
        for (int t = 0; t < 3; t++){
            lo = std::min(lo, trio[t].e - trio[t].a);
            hi = std::max(hi, trio[t].e - trio[t].a);
            shift = std::max(shift, std::abs(trio[t].a - trio[0].a));
        }
        if (hi - lo <= 0.08 * hi && shift <= 20 * k){
            std::vector<int> out;
            for (int t = 0; t < 3; t++){
                out.push_back(Collection::bar_value(trio[t].f, trio[t].e - trio[t].a + 1).value_or(0));
            }
            return out;
        }
    }
    return std::nullopt;
}

std::optional<int> read_cp(Host& host, const cv::Mat& img){
    const cv::Mat g0 = gray_crop(img, CP_TEXT);
    if (!g0.empty()){
        const cv::Mat g = scaled(g0, 110);
        cv::Mat th;
        cv::morphologyEx(g, th, cv::MORPH_TOPHAT, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(41, 41)));
        cv::Mat b;
        cv::threshold(th, b, 0, 255, cv::THRESH_BINARY + cv::THRESH_OTSU);
        cv::Mat pic;
        cv::copyMakeBorder(255 - b, pic, 20, 20, 20, 20, cv::BORDER_CONSTANT, cv::Scalar(255));
        const std::optional<int> cp = cp_in(host.tess_line(pic, CP_CHARS), false);
        if (cp.has_value()){
            return cp;
        }
    }
    return read_cp_white(host, img);
}

QString read_name(Host& host, const cv::Mat& img){
    const cv::Mat g = gray_crop(img, NAME_BOX);
    if (g.empty()){
        return QString();
    }
    const QString t = host.tess_line(otsu_dark_text(scaled(g, 90), 15), NAME_CHARS);
    QStringList words = Py::py_split(t);
    auto bit = [](const QString& w){                        //  w.strip(".'-")
        int a = 0;
        int b = (int)w.size();
        static const QString chars = ".'-";
        while (a < b && chars.contains(w[a])){
            a++;
        }
        while (b > a && chars.contains(w[b - 1])){
            b--;
        }
        return b - a;
    };
    while (!words.isEmpty() && bit(words.last()) < 2){      //  (the pencil and the gender sign: 'Eevee .')
        words.removeLast();
    }
    QString out = words.join(' ');
    static const QString strip = " .-";
    int a = 0;
    int b = (int)out.size();
    while (a < b && strip.contains(out[a])){
        a++;
    }
    while (b > a && strip.contains(out[b - 1])){
        b--;
    }
    return out.mid(a, b - a);
}

std::optional<int> read_hp(Host& host, const cv::Mat& img){
    const cv::Mat g = gray_crop(img, HP_BOX);
    if (g.empty()){
        return std::nullopt;
    }
    static const QRegularExpression slash("(\\d{1,4})\\s*/\\s*(\\d{1,4})", UCP);
    const QRegularExpressionMatch m = slash.match(host.tess_line(otsu_dark_text(scaled(g, 70), 15), HP_CHARS));
    if (m.hasMatch()){
        return m.captured(2).toInt();
    }
    return std::nullopt;
}

namespace{

struct MonRead{
    QString name;
    QString sid;
    std::optional<int> cp;
};

//  _read_mon(): (name, species id, CP) of the Pokémon on its page.
MonRead read_mon(Host& host, const cv::Mat& img, const Nav::Lines& lines){
    const double k = img.rows / 2208.0;
    MonRead out;
    static const QRegularExpression cp_re("[CE]{0,2}\\s*P\\s*(\\d{2,5})\\b", UCP);
    for (const Nav::Line& l : lines){
        if (l.y < 700 * k){
            const QRegularExpressionMatch m = cp_re.match(QString(l.text).replace('O', '0'));
            if (m.hasMatch()){
                out.cp = m.captured(1).toInt();
                break;
            }
        }
    }
    static const QRegularExpression skip("\\d|/|HP|WEIGHT|HEIGHT|STARDUST|CANDY|ATTACK|DEFENSE", UCP);
    static const QRegularExpression junk("[^\\w .'\\-:()]+", UCP);
    static const QRegularExpression tail("\\s+[^\\w(]{0,2}$", UCP);
    Nav::Lines sorted = lines;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Nav::Line& a, const Nav::Line& b){ return a.y < b.y; });
    for (const Nav::Line& l : sorted){
        if (l.y < 500 * k || l.y > 1500 * k || skip.match(l.text).hasMatch()){
            continue;
        }
        const QString found = Collection::find_species(py_title(l.text), host.table());
        if (!found.isEmpty()){
            //  (without the bits OCR makes of the pencil and the gender sign: 'Latios ~', 24 November)
            QString first = QString(l.text).replace(junk, " ").split("  ")[0];
            static const QString strip = " .-";
            int a = 0;
            int b = (int)first.size();
            while (a < b && strip.contains(first[a])){
                a++;
            }
            while (b > a && strip.contains(first[b - 1])){
                b--;
            }
            QString name = py_title(first.mid(a, b - a));
            if (name.isEmpty()){
                name = py_title(l.text);
            }
            name.replace(tail, "");
            out.name = py_strip(name);
            out.sid = found;
            break;
        }
    }
    return out;
}

}

Page read_page(Host& host, const cv::Mat& img, const Nav::Lines& lines){
    const double k = img.rows / 2208.0;
    const MonRead mon = read_mon(host, img, lines);
    Page page;
    page.name = mon.name;
    std::optional<int> cp = mon.cp;
    std::optional<int> hp;
    static const QRegularExpression hp_re("(\\d{1,4})\\s*/\\s*(\\d{1,4})\\s*HP", UCP);
    for (const Nav::Line& l : lines){
        const QRegularExpressionMatch m = hp_re.match(QString(l.text).replace('O', '0'));
        if (m.hasMatch() && !hp.has_value()){
            hp = m.captured(2).toInt();
        }
        QStringList found;
        for (const char* w : TYPE_WORDS){
            const QRegularExpression word("\\b" + QString::fromLatin1(w) + "\\b", UCP);
            if (word.match(l.text).hasMatch()){
                found.append(QString::fromLatin1(w));
            }
        }
        const QString stripped = py_strip(l.text);
        bool is_type = false;
        for (const char* w : TYPE_WORDS){
            if (stripped == QString::fromLatin1(w)){
                is_type = true;
            }
        }
        if ((!found.isEmpty() && l.text.contains('/')) || (!found.isEmpty() && found.size() == 1 && is_type)){
            if (700 * k < l.y && l.y < 1700 * k && !page.types.has_value()){
                QStringList t;
                for (int i = 0; i < found.size() && i < 2; i++){
                    t.append(found[i].toLower());
                }
                page.types = t;
            }
        }
    }
    const std::optional<int> cp2 = read_cp(host, img);
    page.cp = (cp2.has_value() && *cp2 != 0) ? cp2 : cp;
    const std::optional<int> hp2 = read_hp(host, img);
    page.hp = (hp2.has_value() && *hp2 != 0) ? hp2 : hp;
    const QString own = read_name(host, img);
    if (!own.isEmpty() && (page.name.isEmpty() || !Collection::find_species(py_title(own), host.table()).isEmpty())){
        page.name = py_title(own);                          //  (the name read on its own is the better one)
    }
    if (page.name.isEmpty()){
        static const QRegularExpression nick("^[A-Z0-9 .'\\-]{2,14}$", UCP);
        Nav::Lines sorted = lines;
        std::stable_sort(sorted.begin(), sorted.end(), [](const Nav::Line& a, const Nav::Line& b){ return a.y < b.y; });
        for (const Nav::Line& l : sorted){                  //  (a nickname: the line above the HP bar)
            const QString t = py_strip(l.text);
            if (600 * k < l.y && l.y < 1300 * k && nick.match(t).hasMatch() && !l.text.contains("HP")){
                page.name = py_title(t);
                break;
            }
        }
    }
    return page;
}


//  ---------------------------------------------------------------------
//  The storage
//  ---------------------------------------------------------------------

std::optional<std::pair<cv::Mat, Nav::Lines>> open_storage(Host& host, const QString& tab){
    host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
    std::optional<std::vector<std::pair<int, int>>> spots;
    for (int step = 0; step < 8; step++){
        cv::Mat shot = Flow::settled(host, 2.2);
        const Nav::Lines lines = host.ocr_lines(shot, 60, 2150);
        const std::vector<Word> ws = words_of(lines);
        const double k = shot.rows / 2208.0;
        //  {word: place} of the tab names at the top (a word read twice keeps its first place in the order and its last place)
        std::vector<std::pair<QString, std::pair<int, int>>> tabs;
        for (const Word& w : ws){
            if (w.y < 420 * k && (like(w.w, "TAGS") || like(w.w, "POKEMON") || like(w.w, "EGGS"))){
                bool seen = false;
                for (auto& t : tabs){
                    if (t.first == w.w){
                        t.second = {w.x, w.y};
                        seen = true;
                    }
                }
                if (!seen){
                    tabs.emplace_back(w.w, std::make_pair(w.x, w.y));
                }
            }
        }
        bool storage = false;
        for (const auto& t : tabs){
            if (like(t.first, "EGGS") || like(t.first, "TAGS")){
                storage = true;
            }
        }
        if (storage){
            std::optional<std::pair<int, int>> want;
            for (const auto& t : tabs){
                if (like(t.first, tab)){
                    want = t.second;
                    break;
                }
            }
            if (!want.has_value()){
                host.log(QString("storage: the tab %1 is not read (%2)").arg(tab, reads_of(lines, 80)));
                return std::nullopt;
            }
            tap_at(host, *want);
            shot = Flow::settled(host, 1.8);
            return std::make_pair(shot, host.ocr_lines(shot, 60, 2150));
        }
        if (host.on_map(shot)){
            host.tap(Bag::MENU_BTN.x, Bag::MENU_BTN.y);
            continue;
        }
        if (Catch::screen_kind(host, shot, lines) == "menu"){
            if (!spots.has_value()){
                std::vector<std::pair<int, int>> found;
                for (const Word& w : ws){
                    if (like(w.w, "POKEMON", 0.75) && 1250 * k < w.y && w.y < 1700 * k && w.x < shot.cols / 2){
                        found.emplace_back(w.x, w.y);
                    }
                }
                std::stable_sort(found.begin(), found.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b){ return a.first < b.first; });
                if (found.empty()){
                    break;
                }
                spots = std::vector<std::pair<int, int>>{{found[0].first, found[0].second + (int)(Bag::ITEMS_ICON_DY * k)}, found[0]};
            }
            if (spots->empty()){
                break;
            }
            tap_at(host, spots->front());
            spots->erase(spots->begin());
        }else{
            host.back();
        }
    }
    host.log("storage: the Pokémon storage did not open");
    return std::nullopt;
}

std::vector<Collection::League> read_leagues(Host& host){
    const Flow::Info info = Flow::open_menu(host, false, false, true);
    if (info.leagues.empty()){
        host.log("leagues: not read - " + (info.why.isEmpty() ? QString("unknown") : info.why));
        return {};
    }
    const QJsonArray formats = host.formats();
    std::vector<Collection::League> leagues;
    QStringList said;
    for (const std::pair<QString, int>& lg : info.leagues){
        const std::pair<QString, int> f = Collection::match_format(lg.first, lg.second, formats);
        leagues.push_back(Collection::League{lg.first, lg.second, f.first});
        said.append(QString("%1 = PvPoke %2 %3").arg(lg.first, f.first).arg(lg.second));
    }
    QJsonObject c = host.load_collection();
    c["game"] = host.game();
    c["leagues"] = Collection::leagues_json(leagues);
    c["leagues_read"] = host.now_text();
    host.save_collection(c);
    host.log("leagues: " + said.join("; "));
    return leagues;
}

namespace{

//  _all_tag_text(): the text of every tag on the TAGS tab (the cards are scrolled through, up to five times, and back).
QString all_tag_text(Host& host, cv::Mat shot, const Nav::Lines& lines){
    QStringList texts;
    for (const Nav::Line& l : lines){
        texts.append(l.text);
    }
    std::set<QString> seen;
    int i = 0;
    int h = shot.rows;
    int w = shot.cols;
    for (i = 0; i < 5; i++){
        h = shot.rows;
        w = shot.cols;
        host.swipe(w / 2, (int)(h * 0.75), w / 2, (int)(h * 0.35), 350);
        host.sleep(1.0);
        shot = host.screenshot();
        QStringList fresh;
        for (const Nav::Line& l : host.ocr_lines(shot, 60, 2150)){
            fresh.append(l.text);
        }
        bool all_seen = true;
        for (const QString& t : fresh){
            if (!seen.count(t)){
                all_seen = false;
            }
        }
        if (all_seen){
            break;
        }
        for (const QString& t : fresh){
            seen.insert(t);
        }
        texts += fresh;
    }
    if (i == 5){
        i = 4;                                              //  (Python's loop variable stays at its last value)
    }
    for (int j = 0; j < i + 1; j++){
        host.swipe(w / 2, (int)(h * 0.35), w / 2, (int)(h * 0.80), 300);
        host.sleep(0.6);
    }
    return texts.join(" | ");
}

bool any_text(const Nav::Lines& lines, std::initializer_list<const char*> parts){
    for (const Nav::Line& l : lines){
        for (const char* p : parts){
            if (l.text.contains(QString::fromUtf8(p))){
                return true;
            }
        }
    }
    return false;
}

std::optional<std::pair<int, int>> done_spot(const Nav::Lines& lines){
    for (const Nav::Line& l : lines){
        if (QString(l.text).remove(' ').contains("DONE")){
            return std::make_pair(l.x, l.y);
        }
    }
    return std::nullopt;
}

}

QStringList make_league_tags(Host& host, const std::vector<Collection::League>& leagues){
    if (leagues.empty()){
        return {};
    }
    const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "TAGS");
    if (!got.has_value()){
        Bag::bag_to_map(host);
        return {};
    }
    QStringList made;
    with_way_back(host, [&](){
        cv::Mat shot = got->first;
        const QString have = all_tag_text(host, shot, got->second);
        shot = host.screenshot();
        for (size_t i = 0; i < leagues.size(); i++){
            const Collection::League& lg = leagues[i];
            const QString name = Collection::tag_name(lg.title, 60);
            if (plain_name(have).contains(plain_name(name))){
                host.log("tags: '" + name + "' is there already");
                made.append(name);
                continue;
            }
            const QString names[2] = {name, Collection::tag_name(lg.title, 24)};
            for (int attempt = 0; attempt < 2; attempt++){
                const QString& nm = names[attempt];
                tap_at(host, xy(shot, TAG_PLUS[0], TAG_PLUS[1]));
                cv::Mat form = Flow::settled(host, 1.6);
                Nav::Lines fl = host.ocr_lines(form, 60, 2150);
                if (!any_text(fl, {"CREATE TAG", "TAG NAME"})){
                    host.save_picture("g_tag_create.png", form);
                    host.log(QString("tags: CREATE TAG did not open (%1) - see debug/g_tag_create.png").arg(reads_of(fl, 80)));
                    Bag::bag_to_map(host);
                    return;
                }
                std::pair<int, int> field = xy(form, 0.35, 0.255);
                for (const Nav::Line& l : fl){
                    if (l.text.contains("TAG NAME") || l.text.contains("ENTER")){
                        field = {l.x, l.y};
                        break;
                    }
                }
                host.tap(field.first + 120, field.second);
                host.sleep(0.8);
                type_text(host, nm);
                host.sleep(0.6);
                host.shell({"shell", "input", "keyevent", "66"});
                host.sleep(0.6);
                tap_at(host, xy(form, TAG_COLOURS[i % 4][0], TAG_COLOURS[i % 4][1]));
                host.sleep(0.4);
                form = Flow::settled(host, 1.0);
                fl = host.ocr_lines(form, 60, 2150);
                std::optional<std::pair<int, int>> done = done_spot(fl);
                if (!done.has_value()){
                    done = green_button(form);
                }
                if (!done.has_value()){
                    host.save_picture("g_tag_form.png", form);
                    host.log("tags: DONE is not read (debug/g_tag_form.png)");
                    host.back();
                    Bag::bag_to_map(host);
                    return;
                }
                tap_at(host, *done);
                const cv::Mat after = Flow::settled(host, 1.6);
                const Nav::Lines al = host.ocr_lines(after, 60, 2150);
                if (any_text(al, {"CREATE TAG"})){                 //  not taken (a name too long?)
                    host.save_picture(QString("g_tag_refused%1.png").arg(attempt), after);
                    host.log(QString("tags: the game did not take the name '%1' (%2)").arg(nm, reads_of(al, 80)));
                    host.back();
                    host.sleep(1.2);
                    continue;
                }
                host.log("tags: made the tag '" + nm + "' for " + lg.title);
                made.append(nm);
                shot = after;
                break;
            }
        }
        QJsonObject c = host.load_collection();
        QJsonObject tags;
        for (size_t i = 0; i < leagues.size() && i < (size_t)made.size(); i++){
            tags[leagues[i].title] = made[(qsizetype)i];
        }
        c["tags"] = tags;
        host.save_collection(c);
        Bag::bag_to_map(host);
    });
    return made;
}


//  ---------------------------------------------------------------------
//  The scan
//  ---------------------------------------------------------------------

namespace{

bool appraise_here(Host& host, cv::Mat page){
    if (page.empty()){
        page = host.screenshot();
    }
    tap_at(host, xy(page, MENU_RB[0], MENU_RB[1]));
    const cv::Mat menu = Flow::settled(host, 1.5);
    const Nav::Lines ml = host.ocr_lines(menu, 60, 2150);
    std::optional<std::pair<int, int>> spot;
    for (const Word& w : words_of(ml)){
        if (like(w.w, "APPRAISE")){
            spot = {w.x, w.y};
            break;
        }
    }
    if (!spot.has_value()){
        host.save_picture("g_scan_menu.png", menu);
        host.log(QString("scan: APPRAISE is not in the menu (%1) - see debug/g_scan_menu.png").arg(reads_of(ml, 80)));
        return false;
    }
    tap_at(host, *spot);
    cv::Mat img;
    for (int i = 0; i < 6; i++){                            //  the leader talks first: tap until the bars are there
        host.sleep(1.2);
        img = host.screenshot();
        if (bars(img).has_value()){
            return true;
        }
        tap_at(host, xy(img, 0.5, 0.80));
    }
    host.save_picture("g_scan_appraise.png", img);
    host.log("scan: the appraisal bars did not come (debug/g_scan_appraise.png)");
    return false;
}

void search_for(Host& host, const Nav::Lines& lines, const cv::Mat& shot, const QString& text){
    std::pair<int, int> field = xy(shot, 0.5, 0.275);
    for (const Word& w : words_of(lines)){
        if (like(w.w, "SEARCH")){
            field = {w.x, w.y};
            break;
        }
    }
    tap_at(host, field);
    host.sleep(1.2);
    type_text(host, text);
    host.sleep(0.6);
    host.shell({"shell", "input", "keyevent", "66"});
}

bool open_first_and_appraise(Host& host, const QString& search){
    const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "POKEMON");
    if (!got.has_value()){
        return false;
    }
    cv::Mat shot = got->first;
    Nav::Lines lines = got->second;
    if (!search.isEmpty()){
        search_for(host, lines, shot, search);
        shot = Flow::settled(host, 2.0);
        lines = host.ocr_lines(shot, 60, 2150);
    }
    const double k = shot.rows / 2208.0;
    static const QRegularExpression cp_word("^C?P?\\d{2,5}$", UCP);
    std::vector<std::pair<int, int>> cps;                   //  (y, x)
    for (const Word& w : words_of(lines)){
        if (cp_word.match(w.w).hasMatch() && 400 * k < w.y && w.y < 900 * k){
            cps.emplace_back(w.y, w.x);
        }
    }
    std::sort(cps.begin(), cps.end());
    const std::pair<int, int> spot = cps.empty() ? xy(shot, FIRST_TILE[0], FIRST_TILE[1])
                                                 : std::make_pair(cps[0].second, (int)(cps[0].first + 170 * k));
    tap_at(host, spot);
    const cv::Mat page = Flow::settled(host, 2.0);
    host.save_picture("g_scan_page.png", page);
    return appraise_here(host, page);
}

struct Scanned{
    QString name;
    QString species;
    int cp = 0;
    std::vector<int> ivs;
    double level = 0;
    std::optional<int> hp;
    QString how;
};

std::optional<Scanned> scan_one(Host& host, const cv::Mat& img, const Nav::Lines& lines, QString& why){
    const Page page = read_page(host, img, lines);
    const std::optional<std::vector<int>> ivs = bars(img);
    if (!ivs.has_value() || !page.cp.has_value() || *page.cp == 0){
        why = QString("name %1 CP %2 bars %3").arg(py_name(page.name), py_opt(page.cp), py_list(ivs));
        return std::nullopt;
    }
    const int iv[3] = {(*ivs)[0], (*ivs)[1], (*ivs)[2]};
    const Collection::Identified id = Collection::identify(*page.cp, iv, page.hp, page.types, page.name, host.table());
    if (id.sid.isEmpty()){
        why = QString("%1 CP %2 HP %3 %4: %5").arg(py_name(page.name), QString::number(*page.cp), py_opt(page.hp), py_list(ivs), id.how);
        return std::nullopt;
    }
    Scanned s;
    s.name = page.name.isEmpty() ? host.table().get(id.sid)->name : page.name;
    s.species = id.sid;
    s.cp = *page.cp;
    s.ivs = *ivs;
    s.level = id.level.value_or(0);
    s.hp = page.hp;
    s.how = id.how;
    why.clear();
    return s;
}

QJsonObject scanned_json(const Scanned& s){
    QJsonObject o;
    o["name"] = s.name;
    o["species"] = s.species;
    o["cp"] = s.cp;
    o["ivs"] = QJsonArray{s.ivs[0], s.ivs[1], s.ivs[2]};
    o["level"] = s.level;
    o["hp"] = s.hp.has_value() ? QJsonValue(*s.hp) : QJsonValue();
    o["how"] = s.how;
    return o;
}

//  An ordered dict of the Pokémon by id.
struct Mons{
    std::vector<QString> order;
    QHash<QString, QJsonObject> by;
    void set(const QString& id, const QJsonObject& m){
        if (!by.contains(id)){
            order.push_back(id);
        }
        by.insert(id, m);
    }
    QJsonArray list() const{
        QJsonArray out;
        for (const QString& id : order){
            out.append(by.value(id));
        }
        return out;
    }
};

}

int scan_collection(Host& host, std::optional<int> limit, const QString& search, const Stop& stop, const QString& flag){
    const QString game = host.game();
    QJsonObject c = host.load_collection();
    c["game"] = game;
    Mons old;
    for (const QJsonValue& v : c.value("mons").toArray()){
        const QJsonObject m = v.toObject();
        old.set(m.value("id").toString(), m);
    }
    Mons seen;
    std::map<QString, int> dup;
    std::set<QString> flagged;
    int n = 0;
    int tried = 0;
    int same = 0;
    int reopen = 0;
    std::optional<QString> last;
    const double t0 = host.wall();
    if (!open_first_and_appraise(host, flag.isEmpty() ? search : flag)){
        Bag::bag_to_map(host);
        return 0;
    }
    auto finish = [&](){
        if (!flag.isEmpty()){
            Mons marked;
            for (const QString& id : old.order){
                QJsonObject m = old.by.value(id);
                m[flag] = flagged.count(id) > 0;
                marked.set(id, m);
            }
            c["mons"] = marked.list();
            host.log(QString("scan: %1 Pokémon are %2").arg(flagged.size()).arg(flag));
        }else{
            if (limit.has_value() || !search.isEmpty()){
                Mons both = old;
                for (const QString& id : seen.order){
                    both.set(id, seen.by.value(id));
                }
                c["mons"] = both.list();
            }else{
                c["mons"] = seen.order.empty() ? old.list() : seen.list();
            }
            c["scanned"] = host.now_text();
        }
        host.save_collection(c);
        host.log(QString("scan: %1 Pokémon read in %2 min (%3 in the collection of %4)")
            .arg(n).arg(Py::fixed((host.wall() - t0) / 60, 0)).arg(c.value("mons").toArray().size()).arg(game));
        Bag::bag_to_map(host);
    };
    try{
        while ((!limit.has_value() || tried < *limit) && !(stop && stop())){
            tried++;                                        //  (the limit counts the Pokémon looked at, read or not)
            cv::Mat img = host.quick_screenshot();
            Nav::Lines lines = host.ocr_lines(img, 60, 2150);
            QString why;
            std::optional<Scanned> mon = scan_one(host, img, lines, why);
            if (!mon.has_value() || mon->how != "name"){
                const cv::Mat sharp = host.screenshot();    //  (once more on a sharp screenshot)
                const Nav::Lines sl = host.ocr_lines(sharp, 60, 2150);
                QString why2;
                const std::optional<Scanned> mon2 = scan_one(host, sharp, sl, why2);
                if (mon2.has_value() && (!mon.has_value() || mon2->how == "name")){
                    mon = mon2;
                    why = why2;
                    img = sharp;
                }else if (!mon.has_value() && !bars(sharp).has_value()){
                    //  the appraisal closed: open it again, then this Pokémon once more
                    reopen++;
                    if (reopen > 3){
                        host.save_picture("g_scan_lost.png", sharp);
                        host.log("scan: the appraisal does not open again - stopped (debug/g_scan_lost.png)");
                        break;
                    }
                    host.log("scan: the appraisal closed - opening it again");
                    if (!appraise_here(host, sharp)){
                        host.log("scan: the appraisal did not open again - stopped");
                        break;
                    }
                    tried--;
                    continue;
                }
            }
            reopen = 0;
            if (!mon.has_value() && why.contains("CP None")){
                host.save_picture("g_scan_nocp.png", img);      //  (to see why the CP was not read)
            }
            const QString key = mon.has_value()
                ? QString("%1|%2|%3,%4,%5").arg(mon->species).arg(mon->cp).arg(mon->ivs[0]).arg(mon->ivs[1]).arg(mon->ivs[2])
                : "?|" + why;
            if (last.has_value() && key == *last && !mon.has_value()){     //  (a Pokémon not read ends the list only after many)
                same++;
                if (same >= 8){
                    host.log(QString("scan: the same unread page after %1 swipes - stopped").arg(same));
                    break;
                }
            }else if (last.has_value() && key == *last){
                same++;
                if (same >= SCAN_SAME){
                    host.log(QString("scan: the same Pokémon after %1 swipes - the end of the list").arg(same));
                    break;
                }
            }else{
                same = 0;
                last = key;
                if (mon.has_value()){
                    const QString base_id = QString("%1-%2-%3-%4-%5").arg(mon->species).arg(mon->cp).arg(mon->ivs[0]).arg(mon->ivs[1]).arg(mon->ivs[2]);
                    const int count = ++dup[base_id];
                    const QString mid = base_id + (count > 1 ? QString("#%1").arg(count) : QString());     //  (two that are the same)
                    if (!flag.isEmpty()){
                        flagged.insert(mid);
                    }else{
                        const QJsonObject prev = old.by.value(mid);
                        QJsonObject entry;
                        for (const char* kept : {"shadow", "lucky", "purified", "moves", "candy", "xl"}){
                            if (prev.contains(kept)){
                                entry[kept] = prev.value(kept);
                            }
                        }
                        entry["id"] = mid;
                        const QJsonObject read = scanned_json(*mon);
                        for (auto it = read.begin(); it != read.end(); ++it){
                            entry[it.key()] = it.value();
                        }
                        entry["scanned"] = host.now_text();
                        seen.set(mid, entry);
                    }
                    n++;
                    if (n <= 3 || n % 25 == 0){
                        host.log(QString("scan: %1: %2 CP %3 IVs %4/%5/%6 level %7 (%8)").arg(n).arg(mon->species).arg(mon->cp)
                            .arg(mon->ivs[0]).arg(mon->ivs[1]).arg(mon->ivs[2]).arg(py_level(mon->level), mon->how));
                    }
                }else{
                    host.save_picture(QString("g_scan_unread%1.png").arg(tried % 5), img);
                    host.log(QString("scan: not read (%1; debug/g_scan_unread%2.png)").arg(why).arg(tried % 5));
                }
                if (n != 0 && n % SCAN_EVERY_SAVE == 0 && flag.isEmpty()){
                    Mons both = old;
                    for (const QString& id : seen.order){
                        both.set(id, seen.by.value(id));
                    }
                    c["mons"] = both.list();
                    host.save_collection(c);
                }
            }
            if (limit.has_value() && tried >= *limit){
                break;                                      //  (no swipe past the last one)
            }
            const std::pair<int, int> a = xy(img, SCAN_SWIPE[0], SCAN_SWIPE[1]);
            const std::pair<int, int> b = xy(img, SCAN_SWIPE[2], SCAN_SWIPE[3]);
            host.swipe(a.first, a.second, b.first, b.second, 220);
            host.sleep(0.9);
        }
    }catch (const std::exception&){
        finish();
        throw;
    }
    finish();
    return n;
}


//  ---------------------------------------------------------------------
//  The teams on the phone
//  ---------------------------------------------------------------------

namespace{

cv::Mat search_and_open(Host& host, const Nav::Lines& lines, const cv::Mat& shot, const QString& text){
    search_for(host, lines, shot, text);
    const cv::Mat res = Flow::settled(host, 2.0);
    tap_at(host, xy(res, FIRST_TILE[0], FIRST_TILE[1]));
    return Flow::settled(host, 2.0);
}

std::optional<long long> number_above(const Nav::Lines& lines, const QString& word, double k, const QString& exclude = QString()){
    static const QRegularExpression number("\\d[\\d.,]*", UCP);
    static const QRegularExpression marks("[.,]");
    for (const Nav::Line& l : lines){
        if (l.text.contains(word) && !(!exclude.isEmpty() && l.text.contains(exclude))){
            std::vector<std::pair<int, QString>> above;
            for (const Nav::Line& l2 : lines){
                if (0 < l.y - l2.y && l.y - l2.y < 130 * k && std::abs(l2.x - l.x) < 260 * k){
                    above.emplace_back(l.y - l2.y, l2.text);
                }
            }
            std::sort(above.begin(), above.end());
            for (const std::pair<int, QString>& a : above){
                const QRegularExpressionMatch m = number.match(a.second);
                if (m.hasMatch()){
                    return QString(m.captured(0)).remove(marks).toLongLong();
                }
            }
        }
    }
    return std::nullopt;
}

QJsonValue opt_number(const std::optional<long long>& x){
    return x.has_value() ? QJsonValue((double)*x) : QJsonValue();
}
QString py_value(const QJsonValue& v){
    if (v.isNull() || v.isUndefined()){
        return "None";
    }
    return QString::number((long long)v.toDouble());
}

//  The members and reserves of every team, in the order of the teams file: (league title, the id of the Pokémon, its entry).
std::vector<std::pair<QString, QJsonObject>> members_of(const QJsonObject& teams){
    std::vector<std::pair<QString, QJsonObject>> out;
    const QJsonObject all = teams.value("teams").toObject();
    const QStringList titles = team_titles(teams);
    for (const QString& title : titles){
        const QJsonObject tm = all.value(title).toObject();
        for (const char* part : {"team", "reserves"}){
            for (const QJsonValue& e : tm.value(part).toArray()){
                out.emplace_back(title, e.toObject());
            }
        }
    }
    return out;
}

}

int check_team(Host& host, const Stop& stop){
    QJsonObject c = host.load_collection();
    const QJsonObject t = host.load_teams();
    QJsonArray mons = c.value("mons").toArray();
    QHash<QString, int> by_id;
    for (int i = 0; i < mons.size(); i++){
        by_id.insert(mons[i].toObject().value("id").toString(), i);
    }
    const Collection::Table& table = host.table();
    int done = 0;
    for (const std::pair<QString, QJsonObject>& e : members_of(t)){
        if (stop && stop()){
            break;                                          //  (Python stops the members of this league; the next league asks again)
        }
        const QString id = e.second.value("mon").toObject().value("id").toString();
        const auto found = by_id.constFind(id);
        if (found == by_id.constEnd()){
            continue;
        }
        QJsonObject m = mons[found.value()].toObject();
        const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "POKEMON");
        if (!got.has_value()){
            return done;
        }
        with_way_back(host, [&](){
            const Collection::Species* row = table.get(m.value("species").toString());
            const QString name = row != nullptr ? row->name : m.value("name").toString();
            const cv::Mat page = search_and_open(host, got->second, got->first, QString("%1&cp%2").arg(name).arg(m.value("cp").toInt()));
            const Nav::Lines pl = host.ocr_lines(page, 60, 2150);
            const double k = page.rows / 2208.0;
            m["candy"] = opt_number(number_above(pl, "CANDY", k, "XL"));
            m["xl"] = opt_number(number_above(pl, "XL", k));
            m["stardust"] = opt_number(number_above(pl, "STARDUST", k));
            const int h = page.rows;
            const int w = page.cols;
            host.swipe(w / 2, (int)(h * 0.80), w / 2, (int)(h * 0.35), 400);     //  down to the moves
            host.sleep(1.2);
            const cv::Mat low = host.screenshot();
            const Nav::Lines ll = host.ocr_lines(low, 60, 2150);
            QString fast;
            QStringList charged;
            for (const Nav::Line& l : ll){
                const QString mv = Battle::find_move(l.text);
                if (mv.isEmpty()){
                    continue;
                }
                if (row != nullptr && row->fast.contains(mv) && fast.isEmpty()){
                    fast = mv;
                }else if (row != nullptr && row->charged.contains(mv) && !charged.contains(mv)){
                    charged.append(mv);
                }
            }
            if (!fast.isEmpty() || !charged.isEmpty()){
                m["moves"] = QJsonObject{{"fast", fast.isEmpty() ? QJsonValue() : QJsonValue(fast)}, {"charged", QJsonArray::fromStringList(charged)}};
            }
            done++;
            host.log(QString("teams: %1 CP %2: moves %3 / %4, candy %5, XL %6").arg(m.value("species").toString()).arg(m.value("cp").toInt())
                .arg(fast.isEmpty() ? QString("None") : fast, charged.isEmpty() ? QString("?") : charged.join(", "),
                     py_value(m.value("candy")), py_value(m.value("xl"))));
            if (fast.isEmpty() && charged.isEmpty()){
                host.save_picture("g_moves.png", low);
            }
            mons[found.value()] = m;
            Bag::bag_to_map(host);
        });
    }
    c["mons"] = mons;
    host.save_collection(c);
    if (done != 0){
        host.make_teams(c);
    }
    return done;
}

int tag_team_members(Host& host, const QJsonObject& teams){
    const QJsonObject names = host.load_collection().value("tags").toObject();
    int done = 0;
    static const QRegularExpression form(" [(].*", UCP);
    for (const std::pair<QString, QJsonObject>& e : members_of(teams)){
        const QString title = e.first;
        const QString tag = names.value(title).toString().isEmpty() ? Collection::tag_name(title, 60) : names.value(title).toString();
        const QJsonObject m = e.second.value("mon").toObject();
        const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, "POKEMON");
        if (!got.has_value()){
            return done;
        }
        const bool go_on = with_way_back(host, [&]() -> bool{
            const Collection::Species* row = host.table().get(m.value("species").toString());
            QString sp_name = row != nullptr ? row->name : m.value("name").toString();
            sp_name.replace(form, "");
            cv::Mat page = search_and_open(host, got->second, got->first, QString("%1&cp%2").arg(sp_name).arg(m.value("cp").toInt()));
            Nav::Lines pl = host.ocr_lines(page, 60, 2150);
            auto tag_button = [](const Nav::Lines& lines) -> std::optional<std::pair<int, int>>{
                for (const Word& w : words_of(lines)){
                    if (like(w.w, "TAG", 0.9) || like(w.w, "TAGS", 0.9)){
                        return std::make_pair(w.x, w.y);
                    }
                }
                return std::nullopt;
            };
            std::optional<std::pair<int, int>> spot = tag_button(pl);
            if (!spot.has_value()){
                tap_at(host, xy(page, MENU_RB[0], MENU_RB[1]));
                const cv::Mat menu = Flow::settled(host, 1.5);
                pl = host.ocr_lines(menu, 60, 2150);
                spot = tag_button(pl);
                page = menu;
            }
            if (!spot.has_value()){
                host.save_picture("g_tag_page.png", page);
                host.log(QString("tags: no tag button for %1 CP %2 (%3) - see debug/g_tag_page.png; send this picture so the tag screens can be added")
                    .arg(m.value("name").toString()).arg(m.value("cp").toInt()).arg(reads_of(pl, 80)));
                Bag::bag_to_map(host);
                return false;
            }
            tap_at(host, *spot);
            const cv::Mat pick = Flow::settled(host, 1.6);
            const Nav::Lines pk = host.ocr_lines(pick, 60, 2150);
            const QString want = plain_name(tag);
            std::optional<std::pair<int, int>> row_spot;
            for (const Nav::Line& l : pk){
                if (like(plain_name(l.text), want, 0.8)){
                    row_spot = {l.x, l.y};
                    break;
                }
            }
            if (!row_spot.has_value()){
                host.save_picture("g_tag_pick.png", pick);
                host.log(QString("tags: the tag '%1' is not in the list (%2) - see debug/g_tag_pick.png").arg(tag, reads_of(pk, 80)));
                Bag::bag_to_map(host);
                return false;
            }
            tap_at(host, *row_spot);
            host.sleep(0.8);
            const cv::Mat after = Flow::settled(host, 1.0);
            const Nav::Lines al = host.ocr_lines(after, 60, 2150);
            std::optional<std::pair<int, int>> ok = done_spot(al);
            if (!ok.has_value()){
                for (const Word& w : words_of(al)){
                    if (w.w == "OK" || w.w == "SAVE"){
                        ok = {w.x, w.y};
                        break;
                    }
                }
            }
            if (!ok.has_value()){
                ok = green_button(after);
            }
            if (!ok.has_value()){
                host.save_picture("g_tag_done.png", after);
                host.log("tags: DONE is not read (debug/g_tag_done.png)");
                Bag::bag_to_map(host);
                return false;
            }
            tap_at(host, *ok);
            done++;
            host.log(QString("tags: %1 CP %2 has the tag '%3'").arg(m.value("name").toString()).arg(m.value("cp").toInt()).arg(tag));
            Bag::bag_to_map(host);
            return true;
        });
        if (!go_on){
            return done;
        }
    }
    return done;
}




QStringList team_titles(const QJsonObject& teams){
    const QJsonObject all = teams.value("teams").toObject();
    //  (the teams file keeps the leagues in their order: its "leagues" list says it, the object of Qt sorts its keys)
    QStringList titles;
    for (const QJsonValue& v : teams.value("leagues").toArray()){
        const QString t = v.toObject().value("title").toString();
        if (all.contains(t) && !titles.contains(t)){
            titles.append(t);
        }
    }
    for (auto it = all.begin(); it != all.end(); ++it){
        if (!titles.contains(it.key())){
            titles.append(it.key());
        }
    }
    return titles;
}

QJsonArray battle_team_from_file(const QJsonObject& teams, const QString& league){
    const QStringList list = Collection::norm(league).split(' ', Qt::SkipEmptyParts);
    const QSet<QString> words(list.begin(), list.end());
    QJsonArray out;
    if (words.isEmpty()){
        return out;
    }
    QString title;
    for (const QString& t : team_titles(teams)){
        const QStringList tl = Collection::norm(t).split(' ', Qt::SkipEmptyParts);
        if (QSet<QString>(tl.begin(), tl.end()).contains(words)){
            title = t;
            break;
        }
    }
    const QJsonArray team = teams.value("teams").toObject().value(title).toObject().value("team").toArray();
    if (title.isEmpty() || team.size() < 3){
        return out;
    }
    for (const QJsonValue& v : team){
        const QJsonObject ev = v.toObject().value("eval").toObject();
        const QJsonObject m = v.toObject().value("mon").toObject();
        const QJsonArray mv = ev.value("moveset").toArray();
        QJsonObject o;
        o["species"] = ev.value("form");
        o["shadow"] = m.value("shadow").toBool();
        o["level"] = ev.value("level");
        o["ivs"] = m.value("ivs");
        o["fast"] = mv.isEmpty() ? QJsonValue() : mv.at(0);
        QJsonArray charged;
        for (qsizetype i = 1; i < mv.size(); i++){
            charged.append(mv.at(i));
        }
        o["charged"] = charged.isEmpty() ? QJsonValue() : QJsonValue(charged);
        out.append(o);
    }
    return out;
}

bool teams_due(const QJsonObject& collection, double now){
    QDateTime last = QDateTime::fromString(collection.value("refreshed").toString("2000-01-01 00:00"), "yyyy-MM-dd HH:mm");
    const double then = last.isValid() ? (double)last.toSecsSinceEpoch() : 0.0;
    return now - then > TEAMS_EVERY;
}

bool teams_refresh(Host& host, const Stop& stop){
    const auto stopped = [&]{ return stop && stop(); };
    QJsonObject c = host.load_collection();
    QStringList before;
    for (const QJsonValue& v : c.value("leagues").toArray()){
        before.append(v.toObject().value("title").toString());
    }
    const std::vector<Collection::League> leagues = read_leagues(host);
    if (leagues.empty()){
        return false;
    }
    QStringList titles;
    for (const Collection::League& lg : leagues){
        titles.append(lg.title);
    }
    const bool changed = titles != before;
    host.log(QString("teams: weekly round for %1 - the leagues %2").arg(host.game(), changed ? "changed" : "are the same"));
    if (changed){
        make_league_tags(host, leagues);
    }
    const bool first = c.value("mons").toArray().isEmpty();
    if (!stopped()){
        scan_collection(host, std::nullopt, first ? QString() : QString("age0-7"), stop);
    }
    for (const char* flag : {"shadow", "lucky", "purified"}){
        if (stopped()){
            break;
        }
        scan_collection(host, std::nullopt, QString(), stop, QString::fromLatin1(flag));
    }
    host.make_teams(host.load_collection());
    QJsonObject t = host.load_teams();
    if (!stopped()){
        check_team(host, stop);
        t = host.load_teams();
    }
    if (changed && !stopped()){
        tag_team_members(host, t);
    }
    host.write_battle_team(t);
    c = host.load_collection();
    c["refreshed"] = host.now_text();
    host.save_collection(c);
    QStringList lines;
    const QJsonObject all = t.value("teams").toObject();
    for (const QString& title : team_titles(t)){
        QStringList members;
        for (const QJsonValue& e : all.value(title).toObject().value("team").toArray()){
            const QJsonObject o = e.toObject();
            members.append(o.value("role").toString() + " " + o.value("eval").toObject().value("form_name").toString());
        }
        lines.append(title + ": " + members.join(", "));
    }
    host.log("teams: " + lines.join(" | "));
    return true;
}

}
}
}
}
