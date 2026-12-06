/*  AIPlaysAll Pokemon GO Teams Files (the collection and the teams of each game, and PvPoke's data, on this computer)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What Mobile/collection.py keeps in files, kept in the folder of the bot on this computer (USER_FILE_PATH()/PokemonGo):
 *
 *  - collection.json: the Pokémon of the game that were scanned, its leagues and tags ("collection-<key>.json" for another Pokémon GO app:
 *    every app is another account, game_key() makes the key of its package);
 *  - collection_teams.json: the teams that were made last (make_teams_file(): the time and the game, then what Collection::make_teams() gives);
 *  - pvpoke/: PvPoke's species, formats and rankings (github.com/pvpoke/pvpoke, src/data), downloaded again when they are older than a day, the
 *    old copy when the download fails.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoTeamsFiles_H
#define PokemonAutomation_AIPlaysAll_PokemonGoTeamsFiles_H

#include <functional>
#include <memory>
#include <optional>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include "AIPlaysAll_PokemonGoCollection.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Teams{


inline constexpr const char* PVPOKE_RAW = "https://raw.githubusercontent.com/pvpoke/pvpoke/master/src/data/";
inline constexpr double PVPOKE_FRESH = 24 * 3600;       //  s: the downloaded PvPoke files are fetched again after this long
inline constexpr const char* MAIN_PACKAGE = "com.nianticlabs.pokemongo";

//  "" for the Play Store app, else a part of its package name ("com.nianticlabs.pokemongo.ares" -> "ares").
QString game_key(const QString& package);
//  The file names in `folder` of the collection and of the teams of a game.
QString collection_file(const QString& folder, const QString& package);
QString teams_file(const QString& folder, const QString& package);

//  A JSON object from a file ({} when there is none, or it is not an object), and one written whole (through a .tmp file).
QJsonObject read_object(const QString& file);
bool write_object(const QString& file, const QJsonObject& object);


//  PvPoke's data, downloaded with `fetch` (it throws std::exception when the download fails) and kept in `folder`.
class PvPoke{
public:
    using Fetch = std::function<QByteArray(const QString& url)>;
    using Clock = std::function<double()>;
    PvPoke(Fetch fetch, const QString& folder, std::function<void(const QString&)> log, Clock clock = Clock());

    //  fetch(): a file below src/data/ from the cache when it is fresh, else downloaded; the old copy when the download fails; nothing when
    //  there is neither.
    std::optional<QJsonValue> get(const QString& path);
    //  The species (gamemaster/pokemon.json); empty when PvPoke cannot be reached and nothing is kept.
    const Collection::Table& table();
    QJsonArray formats();
    Collection::Ranks ranks(const std::vector<Collection::League>& leagues);

private:
    Fetch m_fetch;
    QString m_folder;
    std::function<void(const QString&)> m_log;
    Clock m_clock;
    std::unique_ptr<Collection::Table> m_table;
};


//  collection.make_teams(): the teams of the leagues in the collection, kept in the teams file of the game (with the time and the game).
//  Returns what was kept.
QJsonObject make_teams_file(const QString& folder, const QString& package, const QJsonObject& collection, PvPoke& pvpoke, const QString& now,
                            bool simulate = true);


//  The checks of the names of the files and of the cache (no phone, no internet): "FAILED: ..." lines in `report`.  Returns how many failed.
int run_teams_files_checks(QStringList& report);


}
}
}
}
#endif
