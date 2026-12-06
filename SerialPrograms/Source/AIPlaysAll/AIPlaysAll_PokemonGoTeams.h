/*  AIPlaysAll Pokemon GO Teams (your Pokémon on the phone: the scan of the storage, the leagues, the tags and the moves of the teams)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port of the steps on the phone that Mobile/gamebot.py takes for "Your Pokémon and teams" (the sums are AIPlaysAll_PokemonGoCollection):
 *
 *  - open_storage(): from the map, main menu -> POKÉMON -> the tab POKEMON or TAGS (each screen is read before anything is tapped);
 *  - bars(), read_page(): the appraisal of a Pokémon: its three bars (their colours in the white panel at the bottom left), the CP above it (the
 *    text lighter than the background around it, read with only C, P and digits), the name on its card, the HP under it and its types;
 *  - scan_collection(): storage -> (search) -> the first Pokémon -> APPRAISE, then one Pokémon after the other with a swipe: name, CP, HP, IVs and
 *    the species and level that fit them (Collection::identify); a closed appraisal is opened again; the end of the list is the same Pokémon three
 *    times; kept in the collection every 20 Pokémon and at the end.  With a flag (shadow, lucky, purified) the search only marks those;
 *  - make_league_tags(): a tag for each league of now (TAGS -> + -> CREATE TAG: name, colour, DONE), unless it is there already;
 *  - tag_team_members(): the tag of its league on each team member and reserve (search it by name and CP, its page, the tag button);
 *  - check_team(): the candy, candy XL, stardust and moves of the team members and reserves, read on their pages;
 *  - read_leagues(): the leagues on the league list of the Battle screen (the walk of AIPlaysAll_PokemonGoFlow), matched to PvPoke's formats.
 *
 *  Like the rest it knows nothing of the phone: it is given a Host (that of the bag, with the text reader for one line, the collection of the game,
 *  the species of PvPoke and the clock of the wall).  run_teams_checks() holds it, in every build (--mobile-test), to
 *  tests/fixtures/teams_golden.json.qz that Mobile/tools/make_teams_golden.py made with the Python code: the same pictures and readings in, and the
 *  same taps, swipes, adb commands, log lines, sleeps and saved pictures out, at the same moments of a fake clock, with the same collection after.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoTeams_H
#define PokemonAutomation_AIPlaysAll_PokemonGoTeams_H

#include <functional>
#include <optional>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoCollection.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Teams{


//  ---- the numbers (fractions of the screen; the canvas is 1768 x 2208)

inline constexpr double TAG_PLUS[2] = {0.145, 0.885};       //  the round + on the TAGS tab
inline constexpr double FIRST_TILE[2] = {0.205, 0.45};      //  the first Pokémon of the storage (when its CP is not read)
inline constexpr double MENU_RB[2] = {0.88, 0.905};         //  the round menu button at the bottom right of a Pokémon's page
inline constexpr double SCAN_SWIPE[4] = {0.85, 0.30, 0.15, 0.30};   //  to the next Pokémon (from right to left, high on the screen)
inline constexpr int SCAN_SAME = 3;                         //  the same Pokémon this many times after a swipe: the end of the list
inline constexpr int SCAN_EVERY_SAVE = 20;                  //  the scan is kept every so many Pokémon
inline constexpr double TAG_COLOURS[4][2] = {{0.36, 0.405}, {0.475, 0.405}, {0.585, 0.405}, {0.695, 0.405}};
inline constexpr double BARS_BOX[4] = {0.02, 0.50, 0.45, 0.93};     //  the panel with the three appraisal bars (x0, y0, x1, y1)
inline constexpr double CP_BOX[4] = {0.035, 0.14, 0.25, 0.75};      //  (y0, y1, x0, x1): 'CP 3007' above the Pokémon, white on the background
inline constexpr double HP_BOX[4] = {0.56, 0.592, 0.38, 0.62};      //  '161 / 161 HP' under the name
inline constexpr double CP_TEXT[4] = {0.045, 0.122, 0.28, 0.72};    //  only the 'CP 3007' line, above the arc
inline constexpr double NAME_BOX[4] = {0.49, 0.545, 0.2, 0.8};      //  the name (or nickname) on the white card, above the HP bar
inline const char* const CP_CHARS = "CPcp0123456789";
inline const char* const NAME_CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.'- ";
inline const char* const HP_CHARS = "0123456789/HP ";


//  ---- the phone, the person and the files

class Host : public virtual Bag::Host{
public:
    //  _tess_line(img, chars): one line of text (tesseract --psm 7) with only these characters.
    virtual QString tess_line(const cv::Mat& img, const QString& chars) = 0;
    //  The collection of the game (collection.json of the app that is played; {} when there is none) and keeping it.
    virtual QJsonObject load_collection() = 0;
    virtual void save_collection(const QJsonObject& collection) = 0;
    //  The teams that were made last ({} when none were).
    virtual QJsonObject load_teams() = 0;
    //  Make the teams again from this collection (collection.make_teams()).
    virtual void make_teams(const QJsonObject& collection) = 0;
    //  PvPoke's species.
    virtual const Collection::Table& table() = 0;
    //  PvPoke's formats (for the names of the leagues).
    virtual QJsonArray formats() = 0;
    //  The package of the game that is played (each app another account).
    virtual QString game() = 0;
    //  time.strftime("%Y-%m-%d %H:%M").
    virtual QString now_text() = 0;
    //  write_battle_team(): the team of the league that is fought in (of the app that fights) becomes battle_team.json.  `teams`: the teams file.
    virtual bool write_battle_team(const QJsonObject& teams) = 0;
};

typedef std::function<bool()> Stop;


//  ---- the readers

std::optional<std::pair<int, int>> green_button(const cv::Mat& img, double y0 = 0.6, double y1 = 0.97);
//  The three appraisal bars [attack, defense, hp] (0..15), or nothing.
std::optional<std::vector<int>> bars(const cv::Mat& img);
std::optional<int> read_cp(Host& host, const cv::Mat& img);
QString read_name(Host& host, const cv::Mat& img);
std::optional<int> read_hp(Host& host, const cv::Mat& img);

struct Page{
    QString name;                       //  "" when not read
    std::optional<int> cp;
    std::optional<int> hp;
    std::optional<QStringList> types;
};
Page read_page(Host& host, const cv::Mat& img, const Nav::Lines& lines);


//  ---- the steps

//  From the map: main menu -> POKEMON -> the tab ("POKEMON" or "TAGS").  The picture and its lines, or nothing.
std::optional<std::pair<cv::Mat, Nav::Lines>> open_storage(Host& host, const QString& tab);
//  The leagues of the league list now, kept in the collection.  Empty when they were not read.
std::vector<Collection::League> read_leagues(Host& host);
//  A tag for every league, unless it is there already.  Returns the names.
QStringList make_league_tags(Host& host, const std::vector<Collection::League>& leagues);
//  Scan the storage (see the top).  Returns the number of Pokémon read.
int scan_collection(Host& host, std::optional<int> limit = {}, const QString& search = QString(), const Stop& stop = Stop(), const QString& flag = QString());
//  Moves, candy and stardust of the team members and reserves.  Returns how many were read.
int check_team(Host& host, const Stop& stop = Stop());
//  The tag of its league on each team member and reserve.  Returns how many got it.
int tag_team_members(Host& host, const QJsonObject& teams);


//  The titles of the teams of a teams file in the order of its leagues (the object of Qt sorts its keys).
QStringList team_titles(const QJsonObject& teams);
//  collection.battle_team_entries() on a teams file: the team of the league that is fought in (lead, switch, closer), empty when there is no
//  team of three for it.
QJsonArray battle_team_from_file(const QJsonObject& teams, const QString& league);

//  TEAMS_EVERY: the weekly round is due this long after the last one.
inline constexpr double TEAMS_EVERY = 6.5 * 24 * 3600;
//  teams_due(): the weekly round is due for a collection whose last round ("refreshed", local time) is this long ago.
bool teams_due(const QJsonObject& collection, double now);
//  teams_refresh(): the weekly round of a game: the leagues; when they changed (or never), a tag for each; the Pokémon of the last week (or all,
//  the first time); shadow, lucky and purified; the teams; their moves and candy; their tags (when the leagues changed); the battle team.
//  false: the leagues were not read.
bool teams_refresh(Host& host, const Stop& stop = Stop());


//  Plays the stories of tests/fixtures/teams_golden.json.qz (what the Python code did) on the port and says in `report` what went another way.
//  Returns how many stories went another way.
int run_teams_checks(const QString& golden, QStringList& report);


}
}
}
}
#endif
