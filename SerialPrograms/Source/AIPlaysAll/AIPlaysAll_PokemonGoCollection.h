/*  AIPlaysAll Pokemon GO Collection (your Pokémon and the best teams for the leagues of now)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port of Mobile/collection.py: the sums behind the teams, without the phone.  The scan of the Pokémon storage (AIPlaysAll_PokemonGoTeams)
 *  gives each Pokémon its name, CP, HP and the three appraisal bars; here that becomes
 *
 *  - the species and the level (identify(): the name decides when it fits the CP and HP; a nickname or a misread name is found by what fits);
 *  - for each league of now, the best form it can become that may play there (evaluate()): every form of its family (evolving keeps the level)
 *    at the highest level whose CP stays under the cap, starting from the level it has now (a Pokémon with a low CP can still be powered up; one
 *    that is over the cap already, or would be after evolving, is out), worth the PvPoke score of that form in that league times how well its
 *    IVs fit the cap (the stat product against the best one the species can reach; Master League: IV %), with the stardust and candy that
 *    powering up costs and whether it has the moves PvPoke recommends;
 *  - a team of three per league (build_teams()): the leagues take turns, each Pokémon goes to one league only, the members cover each other's
 *    weaknesses, and then the battle simulator of the bot (AIPlaysAll_PokemonGoBattle) picks the trio of the best candidates that does best
 *    against the top 30 of the league; lead, switch and closer from PvPoke's role scores;
 *  - the wanted list, the Pokémon that must never be sent away, and the team file the battles use (battle_team.json).
 *
 *  The data comes from PvPoke (https://github.com/pvpoke/pvpoke, MIT License, Copyright (c) 2019 pvpoke): the species (gamemaster/pokemon.json),
 *  the formats (gamemaster/formats.json) and the rankings of each league.  This file is given them; downloading them is not done here.
 *
 *  run_collection_checks() holds all of it, in every build (--mobile-test), to tests/fixtures/collection_golden.json.qz that
 *  Mobile/tools/make_collection_golden.py made with the Python code: the same data and questions in, the same answers out.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoCollection_H
#define PokemonAutomation_AIPlaysAll_PokemonGoCollection_H

#include <optional>
#include <utility>
#include <vector>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Collection{


inline constexpr double MAX_LEVEL = 50.0;           //  (51 for a best buddy: not counted)
inline constexpr int TEAM_SIZE = 3;
inline constexpr int RESERVES = 3;                  //  per league: this many more are kept in mind (in case one is needed)
inline constexpr int SIM_CANDIDATES = 9;            //  per league: the best this many are tried in teams of three with the simulator ...
inline constexpr int SIM_META = 30;                 //  ... against the top this many of the league (1 shield each)
inline constexpr int WANTED_TOP = 25;               //  the top this many of a league: wanted when you have none with good IVs for it
inline constexpr double WANTED_FIT = 0.9;
inline constexpr double PROTECT_FIT = 0.95;
inline constexpr double PROTECT_SCORE = 85;
//  The name of the battle party that the bot makes in the game for the team of a league (Battle -> Parties, in the section of the league).
inline const char* const PARTY_NAME = "AIPlaysAll";


//  ---- the species

struct Species{
    QString id;
    QString name;
    int base[3] = {0, 0, 0};            //  attack, defense, HP
    QStringList types;
    QStringList evolutions;
    QStringList tags;
    QStringList fast;
    QStringList charged;
    QStringList elite;                  //  elite and legacy moves
};

//  species_table(): the released species, in the order of the file.
class Table{
public:
    const Species* get(const QString& id) const;
    const std::vector<Species>& rows() const{ return m_rows; }
    void add(const Species& row);       //  (a second row of the same id takes the place of the first)
    bool empty() const{ return m_rows.empty(); }
private:
    std::vector<Species> m_rows;
    QHash<QString, int> m_index;
};
Table species_table(const QJsonArray& rows);

//  _norm(): lower case ASCII letters and digits with one space between the words (what is not ASCII is dropped).
QString norm(const QString& text);
//  The species id of a name as the game shows it ('Galarian Stunfisk', 'Zamazenta', 'Mr. Mime'), or "".
QString find_species(const QString& name, const Table& table);
//  The species itself and everything it can evolve into (in order).
QStringList family_forms(const QString& sid, const Table& table);


//  ---- the leagues

struct League{
    QString title;
    int cap = 1500;
    QString cup;
};
//  The CP cap of 'Max CP per Pokémon: 2.500' / '1,500' / 'No limit' (10000).
std::optional<int> parse_cap(const QString& text);
//  (cup, cap) of PvPoke for a league as the game names it; "all" when nothing fits better.
std::pair<QString, int> match_format(const QString& title, int cap, const QJsonArray& formats);

struct Rank{
    double score = 0;
    QStringList moveset;
    double roles[3] = {0, 0, 0};        //  lead, closer, switch
    int rank = 0;
};
//  rankings(): one league, in the order of PvPoke's file (best first).
class Ranking{
public:
    const Rank* get(const QString& id) const;
    const std::vector<std::pair<QString, Rank>>& rows() const{ return m_rows; }
    void add(const QString& id, const Rank& rank);
    bool empty() const{ return m_rows.empty(); }
private:
    std::vector<std::pair<QString, Rank>> m_rows;
    QHash<QString, int> m_index;
};
Ranking ranking_from(const QJsonArray& rows);
//  {league title: its ranking}
typedef QHash<QString, Ranking> Ranks;


//  ---- the stats

int cp_of(const int base[3], const int ivs[3], double level);
int hp_of(const int base[3], const int ivs[3], double level);
const std::vector<double>& levels();
//  The level at which this species with these IVs has this CP (the lowest one that fits); exact false: the level with the nearest CP.
std::optional<double> level_from_cp(const int base[3], const int ivs[3], int cp, bool exact = true);

struct Identified{
    QString sid;                        //  "" when nothing (or too much) fits
    std::optional<double> level;
    QString how;                        //  'name', 'stats', 'name, HP does not fit', 'stats, name like', or why not
};
Identified identify(
    int cp, const int ivs[3], std::optional<int> hp, const std::optional<QStringList>& types, const QString& name, const Table& table
);

struct Cost{
    int dust = 0;
    int candy = 0;
    int xl = 0;
};
Cost power_cost(double from_level, double to_level, bool lucky = false, bool shadow = false, bool purified = false);

struct Under{
    double level = 0;
    int cp = 0;
    double sp = 0;                      //  the stat product
};
//  The highest level <= MAX_LEVEL whose CP stays <= cap, from min_level up; nothing when min_level is over the cap already.
std::optional<Under> best_under(const int base[3], const int ivs[3], int cap, double min_level = 1.0);
double max_stat_product(const int base[3], int cap);
//  0..1: how good these IVs are for the league (Master League: IV %; else the stat product %).
double iv_fit(const int base[3], const int ivs[3], int cap);


//  ---- your Pokémon and the teams

//  A scanned Pokémon (an entry of 'mons' of the collection).
struct Mon{
    QJsonObject raw;                    //  as it is in the collection (what the teams file shows of it)
    QString id;
    QString name;
    QString species;
    int cp = 0;
    bool has_ivs = false;
    int ivs[3] = {0, 0, 0};
    std::optional<double> level;
    bool shadow = false;
    bool lucky = false;
    bool purified = false;
    std::optional<int> candy;
    std::optional<int> xl;
    bool has_moves = false;             //  its moves were read
    QString fast;
    QStringList charged;
};
Mon mon_from(const QJsonObject& raw);

//  What a Pokémon is worth in one league.
struct Eval{
    QString form;
    QString rid;                        //  the id of the rankings (form + "_shadow" for a shadow one that is ranked so)
    QString form_name;
    double score = 0;
    int rank = 0;
    double roles[3] = {0, 0, 0};
    double fit = 0;                     //  rounded to 4 digits
    double value = 0;                   //  rounded to 2 digits
    double level = 0;
    int cp = 0;
    QStringList moveset;
    bool evolve = false;
    double now_level = 0;
    Cost cost;
    QString moves;                      //  moves_status()
    QStringList notes;
};
//  {mon id: {league title: Eval}}, both in their order.
struct MonEvals{
    QString id;
    std::vector<std::pair<QString, Eval>> per;
    const Eval* get(const QString& title) const;
};
typedef std::vector<MonEvals> Evals;

QString moves_status(const Mon& m, const QString& form, const QStringList& moveset, const Table& table);
Evals evaluate(const std::vector<Mon>& mons, const std::vector<League>& leagues, const Table& table, const Ranks& ranks);

struct Entry{
    const Mon* mon = nullptr;
    Eval eval;
    QString role;
};
struct Team{
    std::vector<Entry> team;
    std::vector<Entry> reserves;
    QString cup;
    int cap = 0;
    std::optional<double> coverage;
};
typedef std::vector<std::pair<QString, Team>> Teams;
//  simulate: the battle simulator picks the trio (needs the data of the battles, AIPlaysAll_PokemonGoBattle).
Teams build_teams(const std::vector<Mon>& mons, const Evals& evals, const std::vector<League>& leagues, const Table& table, const Ranks* ranks);

struct Wanted{
    QString species;
    int rank = 0;
    double score = 0;
    std::optional<double> best_fit;
};
std::vector<std::pair<QString, std::vector<Wanted>>> wanted_list(const Evals& evals, const std::vector<League>& leagues, const Ranks& ranks);
QStringList protected_ids(const Evals& evals, const Teams& teams);
//  The team of the league the bot fights in, as battle_team.json has it (lead, switch, closer); empty when there is no team of three.
QJsonArray battle_team_entries(const Teams& teams, const QString& league);


//  ---- the names and the bars

//  The name of the tag of a league: the league's own name, shortened when the game would not take it.
QString tag_name(const QString& title, int limit = 30);
//  An appraisal bar: 0..15 from the filled length against the whole bar.
std::optional<int> bar_value(int fill, int total);


//  ---- as JSON (the teams file, as collection.make_teams() writes it)

QJsonObject eval_json(const Eval& e);
QJsonObject evals_json(const Evals& evals);
QJsonObject teams_json(const Teams& teams);
//  make_teams() without the time and the game: leagues, teams, best_league, evals, wanted, protected.
QJsonObject make_teams(const QJsonObject& collection, const std::vector<League>& leagues, const Table& table, const Ranks& ranks, bool simulate = true);
std::vector<League> leagues_from(const QJsonArray& rows);
QJsonArray leagues_json(const std::vector<League>& leagues);


//  Plays the questions of tests/fixtures/collection_golden.json.qz (what collection.py answered) on the port and says in `report` what is
//  answered another way.  Returns how many parts were answered another way.
int run_collection_checks(const QString& golden, QStringList& report);


}
}
}
}
#endif
