/*  AIPlaysAll Pokemon GO Teams Files (the collection and the teams of each game, and PvPoke's data, on this computer)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <exception>
#include <stdexcept>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTemporaryDir>
#include "AIPlaysAll_PokemonGoTeamsFiles.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Teams{


QString game_key(const QString& package){
    const QString pkg = package.trimmed().isEmpty() ? QString(MAIN_PACKAGE) : package.trimmed();
    if (pkg == MAIN_PACKAGE){
        return QString();
    }
    QString tail = pkg.startsWith(MAIN_PACKAGE) ? pkg.mid((qsizetype)QString(MAIN_PACKAGE).size()) : pkg;
    while (tail.startsWith('.')){
        tail.remove(0, 1);
    }
    while (tail.endsWith('.')){
        tail.chop(1);
    }
    static const QRegularExpression other("[^a-z0-9]+");
    QString key = tail.toLower().replace(other, "_");
    while (key.startsWith('_')){
        key.remove(0, 1);
    }
    while (key.endsWith('_')){
        key.chop(1);
    }
    return key.isEmpty() ? QString("other") : key;
}

QString collection_file(const QString& folder, const QString& package){
    const QString k = game_key(package);
    return folder + (k.isEmpty() ? QString("/collection.json") : "/collection-" + k + ".json");
}

QString teams_file(const QString& folder, const QString& package){
    const QString k = game_key(package);
    return folder + (k.isEmpty() ? QString("/collection_teams.json") : "/collection_teams-" + k + ".json");
}

QJsonObject read_object(const QString& file){
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly)){
        return QJsonObject();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(in.readAll());
    return doc.isObject() ? doc.object() : QJsonObject();
}

bool write_object(const QString& file, const QJsonObject& object){
    QDir().mkpath(QFileInfo(file).absolutePath());
    const QString tmp = file + ".tmp";
    {
        QFile out(tmp);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            return false;
        }
        const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Indented);
        if (out.write(data) != data.size()){
            return false;
        }
    }
    QFile::remove(file);
    return QFile::rename(tmp, file);
}


//  ---- PvPoke

PvPoke::PvPoke(Fetch fetch, const QString& folder, std::function<void(const QString&)> log, Clock clock)
    : m_fetch(std::move(fetch))
    , m_folder(folder)
    , m_log(std::move(log))
    , m_clock(std::move(clock))
{
    if (!m_clock){
        m_clock = []{ return (double)QDateTime::currentMSecsSinceEpoch() / 1000.0; };
    }
}

std::optional<QJsonValue> PvPoke::get(const QString& path){
    const QString local = m_folder + "/" + QString(path).replace('/', '_');
    const auto parsed = [](const QByteArray& raw) -> std::optional<QJsonValue>{
        QJsonParseError error;
        const QJsonDocument doc = QJsonDocument::fromJson(raw, &error);
        if (error.error != QJsonParseError::NoError){
            return std::nullopt;
        }
        return doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
    };
    const auto cached = [&]() -> std::optional<QJsonValue>{
        QFile in(local);
        if (!in.open(QIODevice::ReadOnly)){
            return std::nullopt;
        }
        return parsed(in.readAll());
    };
    const QFileInfo info(local);
    if (info.exists() && m_clock() - (double)info.lastModified().toMSecsSinceEpoch() / 1000.0 < PVPOKE_FRESH){
        const std::optional<QJsonValue> got = cached();
        if (got.has_value()){
            return got;
        }
    }
    try{
        const QByteArray raw = m_fetch(QString(PVPOKE_RAW) + path);
        const std::optional<QJsonValue> got = parsed(raw);
        if (!got.has_value()){
            throw std::runtime_error("not JSON");
        }
        QDir().mkpath(m_folder);
        QFile out(local + ".tmp");
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(raw) == raw.size()){
            out.close();
            QFile::remove(local);
            QFile::rename(local + ".tmp", local);
        }
        return got;
    }catch (const std::exception& e){
        const std::optional<QJsonValue> got = cached();
        if (m_log){
            m_log(QString("teams: PvPoke's %1 could not be downloaded (%2)%3").arg(path, QString::fromUtf8(e.what()),
                got.has_value() ? " - the copy of an earlier day is used" : ""));
        }
        return got;
    }
}

const Collection::Table& PvPoke::table(){
    if (!m_table || m_table->rows().empty()){
        const std::optional<QJsonValue> rows = get("gamemaster/pokemon.json");
        m_table = std::make_unique<Collection::Table>(Collection::species_table(rows.has_value() ? rows->toArray() : QJsonArray()));
    }
    return *m_table;
}

QJsonArray PvPoke::formats(){
    const std::optional<QJsonValue> got = get("gamemaster/formats.json");
    return got.has_value() ? got->toArray() : QJsonArray();
}

Collection::Ranks PvPoke::ranks(const std::vector<Collection::League>& leagues){
    Collection::Ranks out;
    for (const Collection::League& lg : leagues){
        const std::optional<QJsonValue> got = get(QString("rankings/%1/overall/rankings-%2.json").arg(lg.cup).arg(lg.cap));
        out.insert(lg.title, Collection::ranking_from(got.has_value() ? got->toArray() : QJsonArray()));
    }
    return out;
}


QJsonObject make_teams_file(const QString& folder, const QString& package, const QJsonObject& collection, PvPoke& pvpoke, const QString& now,
                            bool simulate){
    const std::vector<Collection::League> leagues = Collection::leagues_from(collection.value("leagues").toArray());
    const Collection::Table& table = pvpoke.table();
    const Collection::Ranks ranks = pvpoke.ranks(leagues);
    QJsonObject out = Collection::make_teams(collection, leagues, table, ranks, simulate);
    out["made"] = now;
    const QString game = collection.value("game").toString();
    out["game"] = !game.isEmpty() ? game : (!package.isEmpty() ? package : QString(MAIN_PACKAGE));
    write_object(teams_file(folder, !package.isEmpty() ? package : game), out);
    return out;
}


//  ---- the checks

int run_teams_files_checks(QStringList& report){
    int failed = 0;
    const auto check = [&](bool ok, const QString& what){
        if (!ok){
            report << "FAILED: " + what;
            failed++;
        }
    };
    check(game_key("com.nianticlabs.pokemongo").isEmpty(), "the Play Store app has no key");
    check(game_key("").isEmpty(), "no package is the Play Store app");
    check(game_key("com.nianticlabs.pokemongo.ares") == "ares", "the key of .ares: " + game_key("com.nianticlabs.pokemongo.ares"));
    check(game_key("com.nianticlabs.pokemongo.Second-App") == "second_app", "the key of .Second-App: " + game_key("com.nianticlabs.pokemongo.Second-App"));
    check(game_key("org.other") == "org_other", "the key of another package: " + game_key("org.other"));
    check(game_key("com.nianticlabs.pokemongo.!!") == "other", "a key of nothing is 'other'");
    check(collection_file("F", "com.nianticlabs.pokemongo") == "F/collection.json", "the collection of the Play Store app");
    check(collection_file("F", "com.nianticlabs.pokemongo.ares") == "F/collection-ares.json", "the collection of another app");
    check(teams_file("F", "com.nianticlabs.pokemongo.ares") == "F/collection_teams-ares.json", "the teams of another app");

    QTemporaryDir dir;
    if (!dir.isValid()){
        report << "FAILED: no folder for the check of the PvPoke cache";
        return failed + 1;
    }
    double t = 1.0e9;
    int downloads = 0;
    bool down = false;
    PvPoke pvpoke(
        [&](const QString& url) -> QByteArray{
            downloads++;
            if (down){
                throw std::runtime_error("no internet");
            }
            if (url.endsWith("gamemaster/formats.json")){
                return R"([{"title":"Great League","cup":"all","cp":1500}])";
            }
            return "[]";
        },
        dir.path(), std::function<void(const QString&)>(),
        [&]{ return t; }
    );
    t = (double)QDateTime::currentMSecsSinceEpoch() / 1000.0;
    check(pvpoke.formats().size() == 1 && downloads == 1, "PvPoke's formats are downloaded");
    check(QFile::exists(dir.path() + "/gamemaster_formats.json"), "and kept");
    check(pvpoke.formats().size() == 1 && downloads == 1, "not downloaded again the same day");
    t += PVPOKE_FRESH + 60;
    down = true;
    check(pvpoke.formats().size() == 1 && downloads == 2, "a day later it is downloaded again; when that fails the old copy is used");
    check(!pvpoke.get("rankings/all/overall/rankings-1500.json").has_value(), "nothing kept and no internet: nothing");

    QJsonObject c{{"mons", QJsonArray{QJsonObject{{"id", "x"}}}}};
    check(write_object(dir.path() + "/sub/collection.json", c) && read_object(dir.path() + "/sub/collection.json") == c, "a file is written whole and read back");
    check(read_object(dir.path() + "/none.json").isEmpty(), "a file that is not there is {}");

    report << QString("the files of your Pokémon and teams: %1 checks failed").arg(failed);
    return failed;
}


}
}
}
}
