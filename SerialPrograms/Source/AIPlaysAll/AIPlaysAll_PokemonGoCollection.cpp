/*  AIPlaysAll Pokemon GO Collection (your Pokémon and the best teams for the leagues of now)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoCollection.h.  collection.py is followed line by line, down to the order in which ties are broken.
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <QRegularExpression>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoNav.h"
#include "AIPlaysAll_PokemonGoPy.h"
#include "AIPlaysAll_PokemonGoCollection.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Collection{

namespace{

const char* const FORM_DEFAULTS[] = {"average", "normal", "standard", "incarnate", "ordinary", "male", "hero"};
const char* const TYPES[] = {
    "normal", "fire", "water", "electric", "grass", "ice", "fighting", "poison", "ground", "flying",
    "psychic", "bug", "rock", "ghost", "dragon", "dark", "steel", "fairy",
};

//  round(x, digits) of Python: the nearest number with that many digits, of the number as it is.
double py_round(double x, int digits){
    return Py::fixed(x, digits).toDouble();
}

bool plain_species(const Species& row){
    for (const QString& t : row.tags){
        if (t == "mega" || t == "shadow"){
            return false;
        }
    }
    return !(row.id.endsWith("_shadow") || row.id.endsWith("_mega") || row.id.endsWith("_mega_x") || row.id.endsWith("_mega_y"));
}

QStringList strings(const QJsonValue& value){
    QStringList out;
    for (const QJsonValue& v : value.toArray()){
        out.append(v.toString());
    }
    return out;
}

bool truthy(const QJsonValue& v){
    if (v.isBool()){
        return v.toBool();
    }
    if (v.isDouble()){
        return v.toDouble() != 0;
    }
    if (v.isString()){
        return !v.toString().isEmpty();
    }
    if (v.isArray()){
        return !v.toArray().isEmpty();
    }
    if (v.isObject()){
        return !v.toObject().isEmpty();
    }
    return false;
}

std::set<QString> weak_to(const QStringList& types){
    std::set<QString> out;
    for (const char* t : TYPES){
        if (Battle::type_mult(QString::fromLatin1(t), types) > 1.0){
            out.insert(QString::fromLatin1(t));
        }
    }
    return out;
}

bool shares(const std::set<QString>& a, const std::set<QString>& b){
    for (const QString& x : a){
        if (b.count(x)){
            return true;
        }
    }
    return false;
}

//  _mon_for(): a Pokémon of the simulator, or nothing when the data does not know the species or a move.
std::optional<Battle::Mon> mon_for(const QString& sid, const int ivs[3], double level, const QStringList& moveset, bool shadow){
    Battle::MonSpec spec;
    spec.species = sid;
    spec.level = level;
    spec.ivs = std::vector<int>{ivs[0], ivs[1], ivs[2]};
    spec.shadow = shadow;
    if (!moveset.isEmpty()){
        spec.fast = moveset[0];
    }
    if (moveset.size() > 1){
        spec.charged = moveset.mid(1);
    }
    Battle::Mon mon;
    try{
        if (!Battle::make_mon(spec, mon)){
            return std::nullopt;
        }
    }catch (...){
        return std::nullopt;
    }
    return mon;
}

std::vector<Battle::Mon> meta_mons(const Ranking& ranks, int cap, const Table& table, int n = SIM_META){
    std::vector<std::pair<QString, Rank>> rows = ranks.rows();
    std::stable_sort(rows.begin(), rows.end(), [](const std::pair<QString, Rank>& a, const std::pair<QString, Rank>& b){
        return a.second.rank < b.second.rank;
    });
    std::vector<Battle::Mon> out;
    static const int build[3] = {0, 15, 15};
    for (size_t i = 0; i < rows.size() && (int)i < n; i++){
        const QString& rid = rows[i].first;
        const bool shadow = rid.endsWith("_shadow");
        const QString sid = shadow ? rid.left(rid.size() - 7) : rid;
        const Species* row = table.get(sid);
        if (row == nullptr){
            continue;
        }
        const std::optional<Under> b = best_under(row->base, build, cap);
        if (!b.has_value()){
            continue;
        }
        const std::optional<Battle::Mon> m = mon_for(sid, build, b->level, rows[i].second.moveset, shadow);
        if (m.has_value()){
            out.push_back(*m);
        }
    }
    return out;
}

double coverage(const std::vector<const Battle::Mon*>& members, const std::vector<Battle::Mon>& meta){
    if (members.empty() || meta.empty()){
        return 0.0;
    }
    double tot = 0.0;
    for (const Battle::Mon& foe : meta){
        double best = 0;
        bool first = true;
        for (const Battle::Mon* m : members){
            const double v = (Battle::matchup(*m, foe, 1, 1) + 1) / 2;
            if (first || v > best){
                best = v;
                first = false;
            }
        }
        tot += best;
    }
    return tot / (double)meta.size();
}

std::vector<Entry> team_roles(std::vector<Entry> team){
    static const char* const ROLES[] = {"Lead", "Switch", "Closer"};
    if (team.size() < 3){
        for (size_t i = 0; i < team.size(); i++){
            team[i].role = ROLES[i];
        }
        return team;
    }
    std::vector<Entry> left = team;
    auto take_max = [&](int role){
        size_t best = 0;
        for (size_t i = 1; i < left.size(); i++){
            if (left[i].eval.roles[role] > left[best].eval.roles[role]){
                best = i;
            }
        }
        Entry e = left[best];
        left.erase(left.begin() + (std::ptrdiff_t)best);
        return e;
    };
    Entry lead = take_max(0);
    Entry closer = take_max(1);
    lead.role = "Lead";
    left[0].role = "Switch";
    closer.role = "Closer";
    return {lead, left[0], closer};
}

//  The candidates of a league: (value, mon id), best first (ties: the larger id first, as Python's reverse sort).
typedef std::vector<std::pair<double, QString>> Cands;

void simulated_team(
    Team& tm, const League& lg, const Cands& cands, const Evals& evals, const QHash<QString, const MonEvals*>& eval_of,
    const QHash<QString, const Mon*>& by_id, const Ranking& rk, std::set<QString>& used, const Table& table
){
    std::set<QString> mine;
    for (const Entry& e : tm.team){
        mine.insert(e.mon->id);
    }
    for (const Entry& e : tm.reserves){
        mine.insert(e.mon->id);
    }
    QStringList pool;
    for (const std::pair<double, QString>& c : cands){
        if (mine.count(c.second) || !used.count(c.second)){
            pool.append(c.second);
            if (pool.size() >= SIM_CANDIDATES){
                break;
            }
        }
    }
    if (pool.size() < 3){
        return;
    }
    const std::vector<Battle::Mon> meta = meta_mons(rk, lg.cap, table);
    std::map<QString, std::optional<Battle::Mon>> mons;
    for (const QString& mid : pool){
        const Eval* ev = eval_of[mid]->get(lg.title);
        const Mon* m = by_id[mid];
        mons[mid] = mon_for(ev->form, m->ivs, ev->level, ev->moveset, m->shadow);
    }
    QStringList kept;
    for (const QString& mid : pool){
        if (mons[mid].has_value()){
            kept.append(mid);
        }
    }
    pool = kept;
    if (pool.size() < 3 || meta.empty()){
        return;
    }
    (void)evals;
    int best[3] = {-1, -1, -1};
    double best_score = -1.0;
    const int n = (int)pool.size();
    for (int a = 0; a < n; a++){
        for (int b = a + 1; b < n; b++){
            for (int c = b + 1; c < n; c++){
                const Eval* ea = eval_of[pool[a]]->get(lg.title);
                const Eval* eb = eval_of[pool[b]]->get(lg.title);
                const Eval* ec = eval_of[pool[c]]->get(lg.title);
                if (ea->form == eb->form || ea->form == ec->form || eb->form == ec->form){
                    continue;
                }
                const double cov = coverage({&*mons[pool[a]], &*mons[pool[b]], &*mons[pool[c]]}, meta);
                const double val = (((0 + ea->value) + eb->value) + ec->value) / 300.0;
                const double score = 0.7 * cov + 0.3 * val;
                if (score > best_score){
                    best[0] = a;
                    best[1] = b;
                    best[2] = c;
                    best_score = score;
                }
            }
        }
    }
    if (best[0] < 0){
        return;
    }
    for (const Entry& e : tm.team){
        used.erase(e.mon->id);
    }
    for (const Entry& e : tm.reserves){
        used.erase(e.mon->id);
    }
    tm.team.clear();
    std::vector<const Battle::Mon*> members;
    for (int k = 0; k < 3; k++){
        const QString& mid = pool[best[k]];
        Entry e;
        e.mon = by_id[mid];
        e.eval = *eval_of[mid]->get(lg.title);
        tm.team.push_back(e);
        members.push_back(&*mons[mid]);
        used.insert(mid);
    }
    tm.coverage = py_round(coverage(members, meta), 3);
    tm.reserves.clear();
    for (const std::pair<double, QString>& c : cands){
        if (tm.reserves.size() >= (size_t)RESERVES){
            break;
        }
        if (!used.count(c.second)){
            Entry e;
            e.mon = by_id[c.second];
            e.eval = *eval_of[c.second]->get(lg.title);
            tm.reserves.push_back(e);
        }
    }
    for (const Entry& e : tm.reserves){
        used.insert(e.mon->id);
    }
}

}


//  ---------------------------------------------------------------------
//  The species
//  ---------------------------------------------------------------------

const Species* Table::get(const QString& id) const{
    const auto found = m_index.constFind(id);
    return found == m_index.constEnd() ? nullptr : &m_rows[(size_t)found.value()];
}

void Table::add(const Species& row){
    const auto found = m_index.constFind(row.id);
    if (found != m_index.constEnd()){
        m_rows[(size_t)found.value()] = row;
        return;
    }
    m_index.insert(row.id, (int)m_rows.size());
    m_rows.push_back(row);
}

Table species_table(const QJsonArray& rows){
    Table out;
    for (const QJsonValue& value : rows){
        const QJsonObject p = value.toObject();
        if ((p.contains("released") && !truthy(p.value("released"))) || !truthy(p.value("baseStats"))){
            continue;
        }
        const QJsonObject b = p.value("baseStats").toObject();
        Species row;
        row.id = p.value("speciesId").toString();
        row.name = p.value("speciesName").toString();
        row.base[0] = b.value("atk").toInt();
        row.base[1] = b.value("def").toInt();
        row.base[2] = b.value("hp").toInt();
        for (const QJsonValue& t : p.value("types").toArray()){
            const QString s = t.toString();
            if (!s.isEmpty() && s != "none"){
                row.types.append(s);
            }
        }
        row.evolutions = strings(p.value("family").toObject().value("evolutions"));
        row.tags = strings(p.value("tags"));
        row.fast = strings(p.value("fastMoves"));
        row.charged = strings(p.value("chargedMoves"));
        row.elite = strings(p.value("eliteMoves")) + strings(p.value("legacyMoves"));
        out.add(row);
    }
    return out;
}

QString norm(const QString& text){
    static const QRegularExpression other("[^a-z0-9]+");
    const QString decomposed = text.normalized(QString::NormalizationForm_KD);
    QString kept;
    for (const QChar ch : decomposed){
        if (ch.unicode() < 128){
            kept += ch;
        }
    }
    kept = kept.toLower();
    kept.replace(other, " ");
    return kept.trimmed();
}

QString find_species(const QString& name, const Table& table){
    const QString want = norm(name);
    if (want.isEmpty()){
        return QString();
    }
    static const QRegularExpression paren("^(.+?) \\((.+)\\)$");
    QHash<QString, QString> plain;
    QStringList order;
    auto set_default = [&](const QString& key, const QString& sid){
        if (!plain.contains(key)){
            plain.insert(key, sid);
            order.append(key);
        }
    };
    for (const Species& row : table.rows()){
        if (!plain_species(row)){
            continue;
        }
        set_default(norm(row.name), row.id);
        const QRegularExpressionMatch m = paren.match(row.name);
        if (m.hasMatch()){
            set_default(norm(m.captured(2) + " " + m.captured(1)), row.id);
        }
    }
    const auto exact = plain.constFind(want);
    if (exact != plain.constEnd()){
        return exact.value();
    }
    QStringList forms;
    for (const QString& n : order){
        if (n.startsWith(want + " ")){
            forms.append(n);
        }
    }
    std::sort(forms.begin(), forms.end());
    if (!forms.isEmpty()){
        for (const QString& n : forms){
            const QStringList words = n.split(' ');
            for (const char* d : FORM_DEFAULTS){
                if (words.contains(QString::fromLatin1(d))){
                    return plain.value(n);
                }
            }
        }
        return plain.value(forms[0]);
    }
    QString best;
    if (Battle::close_match(want, order, 0.8, best)){
        return plain.value(best);
    }
    return QString();
}

QStringList family_forms(const QString& sid, const Table& table){
    QStringList out;
    QStringList todo{sid};
    while (!todo.isEmpty()){
        const QString s = todo.takeFirst();
        const Species* row = table.get(s);
        if (out.contains(s) || row == nullptr){
            continue;
        }
        out.append(s);
        todo.append(row->evolutions);
    }
    return out;
}


//  ---------------------------------------------------------------------
//  The leagues
//  ---------------------------------------------------------------------

std::optional<int> parse_cap(const QString& text){
    const QString t = text.toLower();
    if (t.contains("no limit") || t.contains("unlimited")){
        return 10000;
    }
    static const QRegularExpression grouped("(\\d)[.,\\s]?(\\d{3})");
    QRegularExpressionMatch m = grouped.match(t);
    if (m.hasMatch()){
        return (m.captured(1) + m.captured(2)).toInt();
    }
    static const QRegularExpression plain("\\b(\\d{3,4})\\b");
    m = plain.match(t);
    if (m.hasMatch()){
        return m.captured(1).toInt();
    }
    return std::nullopt;
}

std::pair<QString, int> match_format(const QString& title, int cap, const QJsonArray& formats){
    static const QSet<QString> stop{"league", "edition", "cup", "go", "the", "great", "ultra", "master", "gbl"};
    static const QRegularExpression year("^\\d{4}$");
    QSet<QString> words;
    for (const QString& w : norm(title).split(' ', Qt::SkipEmptyParts)){
        if (!stop.contains(w) && !year.match(w).hasMatch()){
            words.insert(w);
        }
    }
    if (words.isEmpty()){
        return {"all", cap};
    }
    //  (the order of the words does not matter: a count and a sum)
    QString best;
    double best_score = 0.0;
    for (const QJsonValue& value : formats){
        const QJsonObject f = value.toObject();
        const QString cup = f.value("cup").toString();
        if ((int)f.value("cp").toDouble(0) != cap || cup == "custom"){
            continue;
        }
        QSet<QString> fw;
        for (const QString& w : norm(f.value("title").toString()).split(' ', Qt::SkipEmptyParts)){
            fw.insert(w);
        }
        for (const QString& w : norm(cup).split(' ', Qt::SkipEmptyParts)){
            fw.insert(w);
        }
        double score = 0;
        for (const QString& w : words){
            if (fw.contains(w)){
                score += 1;
            }
        }
        int inside = 0;
        for (const QString& w : words){
            for (const QString& x : fw){
                if (x.contains(w)){
                    inside++;
                    break;
                }
            }
        }
        score += 0.5 * inside;
        if (fw.contains("gbl") || cup.contains("gbl")){
            score += 0.25;
        }
        if (score > best_score){
            best = cup;
            best_score = score;
        }
    }
    if (best.isEmpty()){
        return {"all", cap};
    }
    return {best, cap};
}

const Rank* Ranking::get(const QString& id) const{
    const auto found = m_index.constFind(id);
    return found == m_index.constEnd() ? nullptr : &m_rows[(size_t)found.value()].second;
}

void Ranking::add(const QString& id, const Rank& rank){
    const auto found = m_index.constFind(id);
    if (found != m_index.constEnd()){
        m_rows[(size_t)found.value()].second = rank;
        return;
    }
    m_index.insert(id, (int)m_rows.size());
    m_rows.emplace_back(id, rank);
}

Ranking ranking_from(const QJsonArray& rows){
    Ranking out;
    int i = 0;
    for (const QJsonValue& value : rows){
        const QJsonObject r = value.toObject();
        Rank rank;
        rank.score = r.value("score").toDouble(0);
        rank.moveset = strings(r.value("moveset"));
        const QJsonArray scores = r.value("scores").toArray();
        for (int k = 0; k < 3; k++){                        //  (a row with fewer scores: 0)
            rank.roles[k] = k < scores.size() ? scores[k].toDouble() : 0;
        }
        rank.rank = ++i;
        out.add(r.value("speciesId").toString(), rank);
    }
    return out;
}


//  ---------------------------------------------------------------------
//  The stats
//  ---------------------------------------------------------------------

int cp_of(const int base[3], const int ivs[3], double level){
    return Battle::calc_cp(base, ivs, level);
}

int hp_of(const int base[3], const int ivs[3], double level){
    return std::max(10, (int)((base[2] + ivs[2]) * Battle::cpm(level)));
}

const std::vector<double>& levels(){
    static const std::vector<double> all = [](){
        std::vector<double> out;
        for (int i = 0; i < (int)((MAX_LEVEL - 1) * 2) + 1; i++){
            out.push_back(1 + i / 2.0);
        }
        return out;
    }();
    return all;
}

std::optional<double> level_from_cp(const int base[3], const int ivs[3], int cp, bool exact){
    bool have = false;
    int best_diff = 0;
    double best_level = 0;
    for (double lv : levels()){
        const int c = cp_of(base, ivs, lv);
        if (c == cp){
            return lv;
        }
        if (!exact && (!have || std::abs(c - cp) < best_diff)){
            have = true;
            best_diff = std::abs(c - cp);
            best_level = lv;
        }
    }
    if (have){
        return best_level;
    }
    return std::nullopt;
}

namespace{

//  closest_name(): of these species, the one whose name looks most like what was read, when it is clearly the closest.
QString closest_name(const QString& name, const QStringList& sids, const Table& table){
    std::vector<std::pair<double, QString>> near;
    for (const QString& sid : sids){
        near.emplace_back(Nav::similarity(name.toLower(), table.get(sid)->name.toLower()), sid);
    }
    std::sort(near.begin(), near.end(), [](const std::pair<double, QString>& a, const std::pair<double, QString>& b){
        return a.first != b.first ? a.first > b.first : a.second > b.second;
    });
    if (!near.empty() && near[0].first >= 0.6 && (near.size() == 1 || near[0].first - near[1].first >= 0.15)){
        return near[0].second;
    }
    return QString();
}

}

Identified identify(
    int cp, const int ivs[3], std::optional<int> hp, const std::optional<QStringList>& types, const QString& name, const Table& table
){
    auto fits = [&](const Species& row) -> std::optional<double>{
        const std::optional<double> lv = level_from_cp(row.base, ivs, cp);
        if (!lv.has_value()){
            return std::nullopt;
        }
        if (hp.has_value() && hp_of(row.base, ivs, *lv) != *hp){
            return std::nullopt;
        }
        return lv;
    };
    const QString by_name = name.isEmpty() ? QString() : find_species(name, table);
    if (!by_name.isEmpty()){
        const std::optional<double> lv = fits(*table.get(by_name));
        if (lv.has_value()){
            return {by_name, lv, "name"};
        }
    }
    QSet<QString> want;
    if (types.has_value()){
        for (const QString& t : *types){
            if (!t.isEmpty()){
                want.insert(t.toLower());
            }
        }
    }
    std::vector<std::pair<QString, double>> hits;
    for (const Species& row : table.rows()){
        if (!plain_species(row)){
            continue;
        }
        if (!want.isEmpty()){
            const QSet<QString> have(row.types.begin(), row.types.end());
            if (have != want){
                continue;
            }
        }
        const std::optional<double> lv = fits(row);
        if (lv.has_value()){
            hits.emplace_back(row.id, *lv);
        }
    }
    std::set<std::vector<int>> stats;
    for (const std::pair<QString, double>& h : hits){
        const Species* row = table.get(h.first);
        stats.insert({row->base[0], row->base[1], row->base[2]});
    }
    if (!hits.empty() && stats.size() == 1){
        return {hits[0].first, hits[0].second, "stats"};
    }
    if (!by_name.isEmpty()){
        return {by_name, level_from_cp(table.get(by_name)->base, ivs, cp, false), "name, HP does not fit"};
    }
    if (!hits.empty() && !name.isEmpty()){
        QStringList sids;
        for (const std::pair<QString, double>& h : hits){
            sids.append(h.first);
        }
        const QString sid = closest_name(name, sids, table);
        if (!sid.isEmpty()){
            double lv = 0;
            for (const std::pair<QString, double>& h : hits){
                if (h.first == sid){
                    lv = h.second;
                }
            }
            return {sid, lv, "stats, name like"};
        }
    }
    return {QString(), std::nullopt, hits.empty() ? QString("no species fits") : QString("%1 species fit").arg(stats.size())};
}

Cost power_cost(double from_level, double to_level, bool lucky, bool shadow, bool purified){
    static const int DUST[] = {200, 400, 600, 800, 1000, 1300, 1600, 1900, 2200, 2500, 3000, 3500, 4000, 4500, 5000, 6000, 7000, 8000, 9000, 10000};
    static const int CANDY[] = {1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 4, 4, 6, 8, 10, 12, 15};
    static const int DUST_XL[] = {10000, 11000, 11000, 12000, 12000, 13000, 13000, 14000, 14000, 15000};
    static const int CANDY_XL[] = {10, 10, 12, 12, 15, 15, 17, 17, 20, 20};
    long long dust = 0;
    long long candy = 0;
    long long xl = 0;
    double lv = from_level;
    while (lv < to_level - 1e-6){
        if (lv < 40){
            int i = std::min((int)std::floor((lv - 1) / 2), 19);
            if (i < 0){
                i += 20;                                    //  (a negative index counts from the end in Python)
            }
            dust += DUST[i];
            candy += CANDY[i];
        }else{
            const int i = std::min((int)(lv - 40), 9);
            dust += DUST_XL[i];
            xl += CANDY_XL[i];
        }
        lv += 0.5;
    }
    const double f = shadow ? 1.2 : purified ? 0.9 : 1.0;
    const double d = (double)dust * f * (lucky ? 0.5 : 1.0);
    Cost out;
    out.dust = (int)std::nearbyint(d);
    out.candy = (int)std::ceil((double)candy * f);
    out.xl = (int)std::ceil((double)xl * f);
    return out;
}

std::optional<Under> best_under(const int base[3], const int ivs[3], int cap, double min_level){
    const std::vector<double>& all = levels();
    int lo = -1;
    for (size_t i = 0; i < all.size(); i++){
        if (all[i] >= min_level){
            lo = (int)i;
            break;
        }
    }
    if (lo < 0 || cp_of(base, ivs, all[(size_t)lo]) > cap){
        return std::nullopt;
    }
    int hi = (int)all.size() - 1;
    while (lo < hi){
        const int mid = (lo + hi + 1) / 2;
        if (cp_of(base, ivs, all[(size_t)mid]) <= cap){
            lo = mid;
        }else{
            hi = mid - 1;
        }
    }
    const double lv = all[(size_t)lo];
    const double c = Battle::cpm(lv);
    Under out;
    out.level = lv;
    out.cp = cp_of(base, ivs, lv);
    out.sp = (base[0] + ivs[0]) * c * (base[1] + ivs[1]) * c * std::floor((base[2] + ivs[2]) * c);
    return out;
}

double max_stat_product(const int base[3], int cap){
    static std::map<std::vector<int>, double> cache;
    const std::vector<int> key{base[0], base[1], base[2], cap};
    const auto found = cache.find(key);
    if (found != cache.end()){
        return found->second;
    }
    double top = 0.0;
    for (int a = 0; a < 16; a++){
        for (int d = 0; d < 16; d++){
            for (int s = 0; s < 16; s++){
                const int ivs[3] = {a, d, s};
                const std::optional<Under> b = best_under(base, ivs, cap);
                if (b.has_value() && b->sp > top){
                    top = b->sp;
                }
            }
        }
    }
    cache[key] = top;
    return top;
}

double iv_fit(const int base[3], const int ivs[3], int cap){
    if (cap >= 10000){
        return (ivs[0] + ivs[1] + ivs[2]) / 45.0;
    }
    const std::optional<Under> b = best_under(base, ivs, cap);
    const double top = max_stat_product(base, cap);
    return (b.has_value() && top != 0) ? b->sp / top : 0.0;
}


//  ---------------------------------------------------------------------
//  Your Pokémon and the teams
//  ---------------------------------------------------------------------

Mon mon_from(const QJsonObject& raw){
    Mon m;
    m.raw = raw;
    m.id = raw.value("id").toString();
    m.name = raw.value("name").toString();
    m.species = raw.value("species").toString();
    m.cp = raw.value("cp").toInt();
    const QJsonArray ivs = raw.value("ivs").toArray();
    m.has_ivs = !ivs.isEmpty();
    for (int k = 0; k < 3 && k < ivs.size(); k++){
        m.ivs[k] = ivs[k].toInt();
    }
    if (raw.value("level").isDouble()){
        m.level = raw.value("level").toDouble();
    }
    m.shadow = truthy(raw.value("shadow"));
    m.lucky = truthy(raw.value("lucky"));
    m.purified = truthy(raw.value("purified"));
    if (raw.value("candy").isDouble()){
        m.candy = raw.value("candy").toInt();
    }
    if (raw.value("xl").isDouble()){
        m.xl = raw.value("xl").toInt();
    }
    const QJsonObject moves = raw.value("moves").toObject();
    m.has_moves = !moves.isEmpty();
    m.fast = moves.value("fast").toString();
    m.charged = strings(moves.value("charged"));
    return m;
}

const Eval* MonEvals::get(const QString& title) const{
    for (const std::pair<QString, Eval>& p : per){
        if (p.first == title){
            return &p.second;
        }
    }
    return nullptr;
}

QString moves_status(const Mon& m, const QString& form, const QStringList& moveset, const Table& table){
    const QSet<QString> want(moveset.begin(), moveset.end());
    if (want.isEmpty()){
        return "?";
    }
    QSet<QString> elite;
    if (const Species* row = table.get(form)){
        elite = QSet<QString>(row->elite.begin(), row->elite.end());
    }
    if (!m.has_moves){
        return want.intersects(elite) ? "elite TM?" : "?";
    }
    QSet<QString> got(m.charged.begin(), m.charged.end());
    got.insert(m.fast);
    const QSet<QString> missing = QSet<QString>(want).subtract(got);
    if (missing.isEmpty()){
        return "ok";
    }
    return missing.intersects(elite) ? "elite TM" : "TM";
}

Evals evaluate(const std::vector<Mon>& mons, const std::vector<League>& leagues, const Table& table, const Ranks& ranks){
    static const Ranking none;
    Evals out;
    for (const Mon& m : mons){
        const Species* own = table.get(m.species);
        if (m.species.isEmpty() || own == nullptr || !m.has_ivs){
            continue;
        }
        double now_level = 1.0;
        if (m.level.has_value() && *m.level != 0){
            now_level = *m.level;
        }else{
            const std::optional<double> lv = level_from_cp(own->base, m.ivs, m.cp != 0 ? m.cp : 10, false);
            now_level = (lv.has_value() && *lv != 0) ? *lv : 1.0;
        }
        MonEvals per;
        per.id = m.id;
        for (const League& lg : leagues){
            const auto found = ranks.constFind(lg.title);
            const Ranking& rk = found == ranks.constEnd() ? none : found.value();
            std::optional<Eval> best;
            for (const QString& form : family_forms(m.species, table)){
                const QString rid = (m.shadow && rk.get(form + "_shadow") != nullptr) ? form + "_shadow" : form;
                const Rank* r = rk.get(rid);
                if (r == nullptr){
                    continue;
                }
                const Species* row = table.get(form);
                const std::optional<Under> where = best_under(row->base, m.ivs, lg.cap, now_level);
                if (!where.has_value()){
                    continue;
                }
                const double fit = iv_fit(row->base, m.ivs, lg.cap);
                double value = r->score * (0.8 + 0.2 * fit);
                const Cost cost = power_cost(now_level, where->level, m.lucky, m.shadow, m.purified);
                QStringList notes;
                if (m.candy.has_value() && cost.candy > *m.candy){
                    value *= 0.6;
                    notes.append(QString("needs %1 candy, has %2").arg(cost.candy).arg(*m.candy));
                }
                if (m.xl.has_value() && cost.xl > *m.xl){
                    value *= 0.6;
                    notes.append(QString("needs %1 candy XL, has %2").arg(cost.xl).arg(*m.xl));
                }
                const QString moves = moves_status(m, form, r->moveset, table);
                if (moves == "elite TM"){
                    value *= 0.85;
                }else if (moves == "TM"){
                    value *= 0.95;
                }
                if (!best.has_value() || value > best->value){        //  (the one kept has its value rounded)
                    Eval e;
                    e.form = form;
                    e.rid = rid;
                    e.form_name = row->name + (rid != form ? " (Shadow)" : "");
                    e.score = r->score;
                    e.rank = r->rank;
                    for (int k = 0; k < 3; k++){
                        e.roles[k] = r->roles[k];
                    }
                    e.fit = py_round(fit, 4);
                    e.value = py_round(value, 2);
                    e.level = where->level;
                    e.cp = where->cp;
                    e.moveset = r->moveset;
                    e.evolve = form != m.species;
                    e.now_level = now_level;
                    e.cost = cost;
                    e.moves = moves;
                    e.notes = notes;
                    best = e;
                }
            }
            if (best.has_value()){
                per.per.emplace_back(lg.title, *best);
            }
        }
        if (!per.per.empty()){
            out.push_back(per);
        }
    }
    return out;
}

Teams build_teams(const std::vector<Mon>& mons, const Evals& evals, const std::vector<League>& leagues, const Table& table, const Ranks* ranks){
    QHash<QString, const Mon*> by_id;
    for (const Mon& m : mons){
        by_id.insert(m.id, &m);                             //  (the last of an id, as a dict)
    }
    QHash<QString, const MonEvals*> eval_of;
    for (const MonEvals& e : evals){
        eval_of.insert(e.id, &e);
    }
    std::set<QString> used;
    Teams teams;
    std::map<QString, std::vector<std::set<QString>>> weak;
    std::map<QString, Cands> cands;
    for (const League& lg : leagues){
        Team tm;
        tm.cup = lg.cup;
        tm.cap = lg.cap;
        bool seen = false;
        for (std::pair<QString, Team>& t : teams){
            if (t.first == lg.title){
                t.second = tm;
                seen = true;
            }
        }
        if (!seen){
            teams.emplace_back(lg.title, tm);
        }
        weak[lg.title].clear();
        Cands c;
        for (const MonEvals& e : evals){
            if (const Eval* ev = e.get(lg.title)){
                c.emplace_back(ev->value, e.id);
            }
        }
        std::sort(c.begin(), c.end(), [](const std::pair<double, QString>& a, const std::pair<double, QString>& b){
            return a.first != b.first ? a.first > b.first : a.second > b.second;
        });
        cands[lg.title] = c;
    }
    auto team_of = [&](const QString& title) -> Team&{
        for (std::pair<QString, Team>& t : teams){
            if (t.first == title){
                return t.second;
            }
        }
        throw std::logic_error("no team");
    };
    std::vector<League> order = leagues;
    std::stable_sort(order.begin(), order.end(), [&](const League& a, const League& b){
        return cands[a.title].size() < cands[b.title].size();
    });

    auto pick = [&](const QString& title, bool strict){
        Team& tm = team_of(title);
        std::vector<std::set<QString>>& tw = weak[title];
        for (const std::pair<double, QString>& c : cands[title]){
            if (used.count(c.second)){
                continue;
            }
            const Eval* ev = eval_of[c.second]->get(title);
            bool same = false;
            for (const Entry& t : tm.team){
                if (t.eval.form == ev->form){
                    same = true;
                }
            }
            if (same){
                continue;                                   //  (not the same species twice)
            }
            const std::set<QString> w = weak_to(table.get(ev->form)->types);
            if (strict && !tm.team.empty()){
                size_t n = 0;
                for (const std::set<QString>& s : tw){
                    if (shares(w, s)){
                        n++;
                    }
                }
                if (n >= tm.team.size()){
                    continue;                               //  shares a weakness with every one already in
                }
            }
            Entry e;
            e.mon = by_id[c.second];
            e.eval = *ev;
            tm.team.push_back(e);
            tw.push_back(w);
            used.insert(c.second);
            return true;
        }
        return false;
    };

    for (int round = 0; round < TEAM_SIZE; round++){
        for (const League& lg : order){
            if ((int)team_of(lg.title).team.size() <= round){
                if (!pick(lg.title, true)){
                    pick(lg.title, false);
                }
            }
        }
    }
    for (const League& lg : order){                         //  then the reserves
        Team& tm = team_of(lg.title);
        for (const std::pair<double, QString>& c : cands[lg.title]){
            if (tm.reserves.size() >= (size_t)RESERVES){
                break;
            }
            if (!used.count(c.second)){
                Entry e;
                e.mon = by_id[c.second];
                e.eval = *eval_of[c.second]->get(lg.title);
                tm.reserves.push_back(e);
                used.insert(c.second);
            }
        }
    }
    if (ranks != nullptr && !ranks->isEmpty()){             //  the simulator: the trio that covers the top of the league best
        static const Ranking none;
        for (const League& lg : leagues){
            const auto found = ranks->constFind(lg.title);
            simulated_team(team_of(lg.title), lg, cands[lg.title], evals, eval_of, by_id,
                           found == ranks->constEnd() ? none : found.value(), used, table);
        }
    }
    for (std::pair<QString, Team>& t : teams){
        t.second.team = team_roles(t.second.team);
    }
    return teams;
}

std::vector<std::pair<QString, std::vector<Wanted>>> wanted_list(const Evals& evals, const std::vector<League>& leagues, const Ranks& ranks){
    static const Ranking none;
    std::vector<std::pair<QString, std::vector<Wanted>>> out;
    for (const League& lg : leagues){
        const auto found = ranks.constFind(lg.title);
        const Ranking& rk = found == ranks.constEnd() ? none : found.value();
        QHash<QString, double> have;
        for (const MonEvals& e : evals){
            if (const Eval* ev = e.get(lg.title)){
                const QString key = ev->rid;
                have.insert(key, std::max(have.value(key, 0), ev->fit));
            }
        }
        std::vector<std::pair<QString, Rank>> rows = rk.rows();
        std::stable_sort(rows.begin(), rows.end(), [](const std::pair<QString, Rank>& a, const std::pair<QString, Rank>& b){
            return a.second.rank < b.second.rank;
        });
        std::vector<Wanted> list;
        for (size_t i = 0; i < rows.size() && (int)i < WANTED_TOP; i++){
            const auto fit = have.constFind(rows[i].first);
            if (fit == have.constEnd() || fit.value() < WANTED_FIT){
                Wanted w;
                w.species = rows[i].first;
                w.rank = rows[i].second.rank;
                w.score = rows[i].second.score;
                if (fit != have.constEnd()){
                    w.best_fit = py_round(fit.value(), 3);
                }
                list.push_back(w);
            }
        }
        bool seen = false;
        for (std::pair<QString, std::vector<Wanted>>& p : out){
            if (p.first == lg.title){
                p.second = list;
                seen = true;
            }
        }
        if (!seen){
            out.emplace_back(lg.title, list);
        }
    }
    return out;
}

QStringList protected_ids(const Evals& evals, const Teams& teams){
    std::set<QString> out;
    for (const std::pair<QString, Team>& t : teams){
        for (const Entry& e : t.second.team){
            out.insert(e.mon->id);
        }
        for (const Entry& e : t.second.reserves){
            out.insert(e.mon->id);
        }
    }
    for (const MonEvals& e : evals){
        for (const std::pair<QString, Eval>& p : e.per){
            if (p.second.fit >= PROTECT_FIT && p.second.score >= PROTECT_SCORE){
                out.insert(e.id);
                break;
            }
        }
    }
    QStringList list;
    for (const QString& id : out){
        list.append(id);
    }
    return list;
}

QJsonArray battle_team_entries(const Teams& teams, const QString& league){
    const QStringList list = norm(league).split(' ', Qt::SkipEmptyParts);
    const QSet<QString> words(list.begin(), list.end());
    const Team* team = nullptr;
    if (!words.isEmpty()){
        for (const std::pair<QString, Team>& t : teams){
            const QStringList tl = norm(t.first).split(' ', Qt::SkipEmptyParts);
            const QSet<QString> tw(tl.begin(), tl.end());
            if (tw.contains(words)){
                team = &t.second;
                break;
            }
        }
    }
    QJsonArray out;
    if (team == nullptr || team->team.size() < 3){
        return out;
    }
    for (const Entry& e : team->team){
        QJsonObject o;
        o["species"] = e.eval.form;
        o["shadow"] = e.mon->shadow;
        o["level"] = e.eval.level;
        o["ivs"] = QJsonArray{e.mon->ivs[0], e.mon->ivs[1], e.mon->ivs[2]};
        o["fast"] = e.eval.moveset.isEmpty() ? QJsonValue() : QJsonValue(e.eval.moveset[0]);
        o["charged"] = e.eval.moveset.size() > 1 ? QJsonValue(QJsonArray::fromStringList(e.eval.moveset.mid(1))) : QJsonValue();
        out.append(o);
    }
    return out;
}


//  ---------------------------------------------------------------------
//  The names and the bars
//  ---------------------------------------------------------------------

QString tag_name(const QString& title, int limit){
    QString t = Py::py_split(title).join(' ');
    if (t.size() <= limit){
        return t;
    }
    static const QRegularExpression colon("\\s*:\\s*");
    static const QRegularExpression year("^\\d{4}\\s+");
    t.replace(colon, " ");
    t.replace(" Edition", "");
    t.replace(year, "");
    QString s = t.left(limit);                              //  t[:limit].rstrip()
    while (!s.isEmpty() && Py::py_space(s.back())){
        s.chop(1);
    }
    return s;
}

std::optional<int> bar_value(int fill, int total){
    if (total == 0){
        return std::nullopt;
    }
    return std::max(0, std::min(15, (int)std::nearbyint(15.0 * fill / total)));
}


//  ---------------------------------------------------------------------
//  As JSON
//  ---------------------------------------------------------------------

QJsonObject eval_json(const Eval& e){
    QJsonObject o;
    o["form"] = e.form;
    o["rid"] = e.rid;
    o["form_name"] = e.form_name;
    o["score"] = e.score;
    o["rank"] = e.rank;
    o["roles"] = QJsonArray{e.roles[0], e.roles[1], e.roles[2]};
    o["fit"] = e.fit;
    o["value"] = e.value;
    o["level"] = e.level;
    o["cp"] = e.cp;
    o["moveset"] = QJsonArray::fromStringList(e.moveset);
    o["evolve"] = e.evolve;
    o["now_level"] = e.now_level;
    o["dust"] = e.cost.dust;
    o["candy"] = e.cost.candy;
    o["xl"] = e.cost.xl;
    o["moves"] = e.moves;
    o["notes"] = QJsonArray::fromStringList(e.notes);
    return o;
}

QJsonObject evals_json(const Evals& evals){
    QJsonObject out;
    for (const MonEvals& e : evals){
        QJsonObject per;
        for (const std::pair<QString, Eval>& p : e.per){
            per[p.first] = eval_json(p.second);
        }
        out[e.id] = per;
    }
    return out;
}

namespace{
QJsonArray entries_json(const std::vector<Entry>& entries, bool roles){
    QJsonArray out;
    for (const Entry& e : entries){
        QJsonObject o;
        o["mon"] = e.mon->raw;
        o["eval"] = eval_json(e.eval);
        if (roles){
            o["role"] = e.role;
        }
        out.append(o);
    }
    return out;
}
}

QJsonObject teams_json(const Teams& teams){
    QJsonObject out;
    for (const std::pair<QString, Team>& t : teams){
        QJsonObject o;
        o["team"] = entries_json(t.second.team, true);
        o["reserves"] = entries_json(t.second.reserves, false);
        o["cup"] = t.second.cup;
        o["cap"] = t.second.cap;
        if (t.second.coverage.has_value()){
            o["coverage"] = *t.second.coverage;
        }
        out[t.first] = o;
    }
    return out;
}

std::vector<League> leagues_from(const QJsonArray& rows){
    std::vector<League> out;
    for (const QJsonValue& v : rows){
        const QJsonObject o = v.toObject();
        League lg;
        lg.title = o.value("title").toString();
        lg.cap = o.value("cap").toInt();
        lg.cup = o.value("cup").toString();
        out.push_back(lg);
    }
    return out;
}

QJsonArray leagues_json(const std::vector<League>& leagues){
    QJsonArray out;
    for (const League& lg : leagues){
        out.append(QJsonObject{{"title", lg.title}, {"cap", lg.cap}, {"cup", lg.cup}});
    }
    return out;
}

QJsonObject make_teams(const QJsonObject& collection, const std::vector<League>& leagues, const Table& table, const Ranks& ranks, bool simulate){
    std::vector<Mon> mons;
    for (const QJsonValue& v : collection.value("mons").toArray()){
        mons.push_back(mon_from(v.toObject()));
    }
    const Evals evals = evaluate(mons, leagues, table, ranks);
    const Teams teams = build_teams(mons, evals, leagues, table, simulate ? &ranks : nullptr);
    QJsonObject out;
    out["leagues"] = leagues_json(leagues);
    out["teams"] = teams_json(teams);
    QJsonObject best;
    for (const MonEvals& e : evals){
        const std::pair<QString, Eval>* top = nullptr;
        for (const std::pair<QString, Eval>& p : e.per){
            if (top == nullptr || p.second.value > top->second.value){
                top = &p;
            }
        }
        best[e.id] = top->first;
    }
    out["best_league"] = best;
    out["evals"] = evals_json(evals);
    QJsonObject wanted;
    for (const std::pair<QString, std::vector<Wanted>>& p : wanted_list(evals, leagues, ranks)){
        QJsonArray rows;
        for (const Wanted& w : p.second){
            rows.append(QJsonObject{
                {"species", w.species}, {"rank", w.rank}, {"score", w.score},
                {"best_fit", w.best_fit.has_value() ? QJsonValue(*w.best_fit) : QJsonValue()},
            });
        }
        wanted[p.first] = rows;
    }
    out["wanted"] = wanted;
    out["protected"] = QJsonArray::fromStringList(protected_ids(evals, teams));
    return out;
}


}
}
}
}
