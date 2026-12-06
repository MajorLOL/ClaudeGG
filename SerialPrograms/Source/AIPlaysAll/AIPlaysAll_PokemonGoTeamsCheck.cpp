/*  AIPlaysAll Pokemon GO Teams Check (your Pokémon on the phone, played on the stories of the Python code)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The file of Mobile/tools/make_teams_golden.py holds little stories of what gamebot.py does for "Your Pokémon and teams": the readers of a
 *  Pokémon's page and appraisal on drawn pictures, the way to the storage, the scan of the storage, the tags of the leagues, the tags of the team
 *  members and their moves.  Most of them are played on a pretend phone that changes its screen with every touch.  What the code was GIVEN: the
 *  screenshots, the text reader's lines, the one-line readings of tesseract, the answers of adb, the collection and the teams.  What it DID: the
 *  taps, swipes and BACK, the waits, the log lines, the pictures that are kept, the adb commands, the collection that is kept and the teams that are
 *  made again, and at the end of every call what it returned (or raised) and the collection.  The first event that differs ends that story.
 *
 */

#include <cmath>
#include <stdexcept>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoLoop.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Teams{

namespace{

using Story::Abort;
using Story::describe;


class Replay : public Story::Host, public Teams::Host{
public:
    Replay(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache,
           const Collection::Table& table, const QString& game, const QString& now)
        : Story::Host(test_case, start, cache)
        , m_table(table)
        , m_game(game)
        , m_now(now)
        , m_collection(m_spec.value("collection").toObject())
    {
    }

    const QJsonObject& collection() const{ return m_collection; }

    //  ---- Loop::Host (the check for the map is the real one: the pictures decide)
    bool on_map(const cv::Mat& img) override{ return Loop::map_visible(img); }

    //  ---- Flow::Host
    void swipe(int x1, int y1, int x2, int y2, int ms) override{
        const QString doing = QString("a swipe (%1, %2) to (%3, %4) in %5 ms").arg(x1).arg(y1).arg(x2).arg(y2).arg(ms);
        const QJsonArray event = out("swipe", doing);
        if (event.at(2).toInt() != x1 || event.at(3).toInt() != y1 || event.at(4).toInt() != x2 || event.at(5).toInt() != y2 || event.at(6).toInt() != ms){
            fail("the swipe differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
    }

    //  ---- Bag::Host
    void swipes(const std::vector<Loop::Stroke>&) override{ fail("the code sent several touches in one command"); }
    QString shell(const QStringList& args) override{
        const QString doing = "the adb command " + args.join(' ');
        const QJsonArray event = input("adb", doing);
        QStringList was;
        for (const QJsonValue& v : event.at(2).toArray()){
            was << v.toString();
        }
        if (was != args){
            fail("the adb command differs: the Python code did " + describe(event) + ", the port: " + doing);
        }
        if (event.at(4).isString()){
            throw std::runtime_error(event.at(4).toString().toStdString());
        }
        return event.at(3).toString();
    }
    QString package() override{ return m_game; }
    QJsonValue bag_keep_saved() override{ return QJsonValue(QJsonValue::Null); }
    void run_done() override{ fail("the code told the daily run that it is over"); }

    //  ---- Teams::Host
    QString tess_line(const cv::Mat& img, const QString& chars) override{
        const QString doing = QString("a reading of one line (%1 x %2) with only %3").arg(img.cols).arg(img.rows).arg(chars);
        const QJsonArray event = out("tess", doing);
        if (event.at(2).toInt() != img.rows || event.at(3).toInt() != img.cols || event.at(5).toString() != chars){
            fail("the reading differs: the Python code read " + describe(event) + ", the port: " + doing);
        }
        if (std::abs(event.at(4).toDouble() - Story::mean_of(img)) > Story::MEAN_TOLERANCE){
            fail(QString("the picture that was read differs: its mean is %1 and the Python code read one of %2 (%3)")
                .arg(Story::mean_of(img), 0, 'f', 2).arg(event.at(4).toDouble(), 0, 'f', 2).arg(describe(event)));
        }
        return event.at(6).toString();
    }
    QJsonObject load_collection() override{ return m_collection; }
    void save_collection(const QJsonObject& c) override{
        const QJsonArray event = out("save_collection", "the collection is kept");
        if (!Story::same(event.at(2), c)){
            fail("the collection that is kept differs: the Python code kept " + describe(event.at(2)) + ", the port: " + describe(c));
        }
        m_collection = c;
    }
    QJsonObject load_teams() override{ return m_spec.value("teams").toObject(); }
    void make_teams(const QJsonObject& c) override{
        const qsizetype n = c.value("mons").toArray().size();
        const QJsonArray event = out("make_teams", QString("the teams are made again from %1 Pokémon").arg(n));
        if (event.at(2).toInt() != n){
            fail("the teams were made from another collection: the Python code did " + describe(event) + QString(", the port: %1 Pokémon").arg(n));
        }
    }
    const Collection::Table& table() override{ return m_table; }
    QJsonArray formats() override{ fail("the code asked for the formats of PvPoke"); }
    QString game() override{ return m_game; }
    QString now_text() override{ return m_now; }
    bool write_battle_team(const QJsonObject&) override{ fail("the code wrote the battle team"); }

private:
    const Collection::Table& m_table;
    const QString m_game;
    const QString m_now;
    QJsonObject m_collection;
};


QJsonValue optional_int(const std::optional<int>& x){
    return x.has_value() ? QJsonValue(*x) : QJsonValue(QJsonValue::Null);
}
QJsonArray strings(const QStringList& list){
    QJsonArray out;
    for (const QString& s : list){
        out.append(s);
    }
    return out;
}

//  One call of a story; returns what it returned, as the stories hold it.
QJsonValue run_call(Replay& host, const QJsonObject& call){
    const QString fn = call.value("fn").toString();
    const auto picture = [&]{ return host.picture(call.value("img").toInt()); };
    const QJsonValue null = QJsonValue(QJsonValue::Null);
    if (fn == "bars"){
        const std::optional<std::vector<int>> got = bars(picture());
        if (!got.has_value()){
            return null;
        }
        QJsonArray out;
        for (int v : *got){
            out.append(v);
        }
        return out;
    }
    if (fn == "green_button"){
        const std::optional<std::pair<int, int>> got = green_button(picture());
        return got.has_value() ? QJsonValue(QJsonArray{got->first, got->second}) : null;
    }
    if (fn == "read_page"){
        const cv::Mat img = picture();
        const Nav::Lines lines = host.ocr_lines(img, 60, 2150, 1.0);
        const Page page = read_page(host, img, lines);
        return QJsonObject{
            {"cp", optional_int(page.cp)},
            {"hp", optional_int(page.hp)},
            {"name", page.name.isEmpty() ? null : QJsonValue(page.name)},
            {"types", page.types.has_value() ? QJsonValue(strings(*page.types)) : null},
        };
    }
    if (fn == "open_storage"){
        const std::optional<std::pair<cv::Mat, Nav::Lines>> got = open_storage(host, call.value("tab").toString());
        if (!got.has_value()){
            return null;
        }
        QJsonArray lines;
        for (const Nav::Line& line : got->second){
            lines.append(QJsonArray{line.text, line.x, line.y});
        }
        return QJsonObject{{"img", host.index_of(got->first)}, {"lines", lines}};
    }
    if (fn == "scan_collection"){
        const QJsonValue limit = call.value("limit");
        return scan_collection(host, limit.isDouble() ? std::optional<int>(limit.toInt()) : std::nullopt,
                               call.value("search").toString(), Stop(), call.value("flag").toString());
    }
    if (fn == "make_league_tags"){
        std::vector<Collection::League> leagues;
        for (const QJsonValue& v : call.value("leagues").toArray()){
            const QJsonObject o = v.toObject();
            leagues.push_back(Collection::League{o.value("title").toString(), o.value("cap").toInt(), o.value("cup").toString()});
        }
        return strings(make_league_tags(host, leagues));
    }
    if (fn == "tag_team_members"){
        return tag_team_members(host, host.load_teams());
    }
    if (fn == "check_team"){
        return check_team(host);
    }
    host.fail("the story asks for the call " + fn + ", which the check does not know");
}

//  One story; returns an empty text when the port did the same, or what went another way.
QString play(const QJsonObject& test_case, double start, std::vector<Story::Scene>& cache,
             const Collection::Table& table, const QString& game, const QString& now){
    Replay host(test_case, start, cache, table, game, now);
    try{
        for (const QJsonValue& v : host.spec().value("calls").toArray()){
            const QJsonObject call = v.toObject();
            host.begin(call);
            QJsonValue result;
            QString what;
            bool threw = false;
            try{
                result = run_call(host, call);
            }catch (const Abort&){
                throw;
            }catch (const std::exception& e){
                threw = true;
                what = QString::fromUtf8(e.what());
            }
            if (threw){
                host.raised(what);
            }else{
                host.result(result);
            }
            host.state(host.collection());
        }
        host.finish_story();
    }catch (const Abort&){
    }
    return host.failed ? host.message : QString();
}

}


int run_teams_checks(const QString& golden, QStringList& report){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report << "FAILED: the stories of your Pokémon and teams are not there: " + golden;
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonArray cases = root.value("cases").toArray();
    const double start = root.value("start").toDouble(1000.0);
    if (!Battle::data_loaded()){                    //  (the CP of a level needs the multipliers of the levels)
        QString error;
        if (!Battle::load_data(Battle::BUILT_IN_DATA, error)){
            report << "FAILED: the data of the battles: " + error;
            return 1;
        }
    }
    const Collection::Table table = Collection::species_table(root.value("species").toArray());
    const QString game = root.value("game").toString();
    const QString now = root.value("now").toString();
    int failed = 0;
    std::vector<Story::Scene> cache;
    for (const QJsonValue& v : cases){
        const QJsonObject test_case = v.toObject();
        const QString what = play(test_case, start, cache, table, game, now);
        if (!what.isEmpty()){
            report << QString("FAILED: in the story '%1' the port does something else than the Python code: %2").arg(test_case.value("id").toString(), what);
            failed++;
        }
    }
    if (cases.isEmpty()){
        report << "FAILED: the file of your Pokémon and teams has no stories";
        return failed + 1;
    }
    report << QString("your Pokémon and teams: %1 stories played, %2 went another way").arg(cases.size()).arg(failed);
    return failed;
}


}
}
}
}
