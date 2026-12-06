/*  AIPlaysAll Pokemon GO Collection - the check against collection.py
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads tests/fixtures/collection_golden.json.qz (Mobile/tools/make_collection_golden.py), asks the port the same questions on the same data and
 *  compares the answers as JSON (numbers that are not whole may differ in the last bits).
 *
 */

#include <cmath>
#include <QFile>
#include <QJsonDocument>
#include "AIPlaysAll_PokemonGoBattle.h"
#include "AIPlaysAll_PokemonGoCollection.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Collection{

namespace{

bool same(const QJsonValue& a, const QJsonValue& b, QString& where, const QString& path){
    if (a.isDouble() && b.isDouble()){
        const double x = a.toDouble();
        const double y = b.toDouble();
        if (x == y || std::abs(x - y) <= 1e-9 * std::max(1.0, std::max(std::abs(x), std::abs(y)))){
            return true;
        }
        where = QString("%1: %2 instead of %3").arg(path).arg(x, 0, 'g', 17).arg(y, 0, 'g', 17);
        return false;
    }
    if (a.type() != b.type()){
        where = QString("%1: %2 instead of %3").arg(path,
            QString::fromUtf8(QJsonDocument(QJsonArray{a}).toJson(QJsonDocument::Compact)),
            QString::fromUtf8(QJsonDocument(QJsonArray{b}).toJson(QJsonDocument::Compact)));
        return false;
    }
    if (a.isArray()){
        const QJsonArray x = a.toArray();
        const QJsonArray y = b.toArray();
        if (x.size() != y.size()){
            where = QString("%1: %2 items instead of %3").arg(path).arg(x.size()).arg(y.size());
            return false;
        }
        for (int i = 0; i < x.size(); i++){
            if (!same(x[i], y[i], where, path + QString("[%1]").arg(i))){
                return false;
            }
        }
        return true;
    }
    if (a.isObject()){
        const QJsonObject x = a.toObject();
        const QJsonObject y = b.toObject();
        for (auto it = y.begin(); it != y.end(); ++it){
            if (!x.contains(it.key())){
                where = path + "." + it.key() + ": missing";
                return false;
            }
        }
        for (auto it = x.begin(); it != x.end(); ++it){
            if (!y.contains(it.key())){
                where = path + "." + it.key() + ": not in the file";
                return false;
            }
            if (!same(it.value(), y.value(it.key()), where, path + "." + it.key())){
                return false;
            }
        }
        return true;
    }
    if (a != b){
        where = path + ": differs";
        return false;
    }
    return true;
}

QJsonValue opt(const QString& s){
    return s.isEmpty() ? QJsonValue() : QJsonValue(s);
}
QJsonValue opt(const std::optional<double>& x){
    return x.has_value() ? QJsonValue(*x) : QJsonValue();
}
QJsonValue opt(const std::optional<int>& x){
    return x.has_value() ? QJsonValue(*x) : QJsonValue();
}

void ivs_of(const QJsonValue& v, int out[3]){
    const QJsonArray a = v.toArray();
    for (int k = 0; k < 3; k++){
        out[k] = k < a.size() ? a[k].toInt() : 0;
    }
}

}

int run_collection_checks(const QString& golden, QStringList& report){
    QFile file(golden);
    if (!file.open(QIODevice::ReadOnly)){
        report.append("FAILED: " + golden + " cannot be read");
        return 1;
    }
    const QJsonObject root = QJsonDocument::fromJson(qUncompress(file.readAll())).object();
    const QJsonObject want = root.value("answers").toObject();
    if (want.isEmpty()){
        report.append("FAILED: " + golden + " has no answers");
        return 1;
    }
    if (!Battle::data_loaded()){
        QString error;
        if (!Battle::load_data(Battle::BUILT_IN_DATA, error)){
            report.append("FAILED: the data of the battles: " + error);
            return 1;
        }
    }
    const Table table = species_table(root.value("table").toArray());
    const QJsonArray formats = root.value("formats").toArray();
    const std::vector<League> leagues = leagues_from(root.value("leagues").toArray());
    Ranks ranks;
    const QJsonObject raw_ranks = root.value("ranks").toObject();
    for (auto it = raw_ranks.begin(); it != raw_ranks.end(); ++it){
        ranks.insert(it.key(), ranking_from(it.value().toArray()));
    }

    QJsonObject got;
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("find_species").toArray()){
            const QString name = v.toArray()[0].toString();
            rows.append(QJsonArray{name, opt(find_species(name, table))});
        }
        got["find_species"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("family_forms").toArray()){
            const QString sid = v.toArray()[0].toString();
            rows.append(QJsonArray{sid, QJsonArray::fromStringList(family_forms(sid, table))});
        }
        got["family_forms"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("parse_cap").toArray()){
            const QString t = v.toArray()[0].toString();
            rows.append(QJsonArray{t, opt(parse_cap(t))});
        }
        got["parse_cap"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("match_format").toArray()){
            const QJsonArray a = v.toArray();
            const std::pair<QString, int> f = match_format(a[0].toString(), a[1].toInt(), formats);
            rows.append(QJsonArray{a[0], a[1], QJsonArray{f.first, f.second}});
        }
        got["match_format"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("identify").toArray()){
            const QJsonArray q = v.toArray()[0].toArray();
            int ivs[3];
            ivs_of(q[1], ivs);
            std::optional<int> hp;
            if (q[2].isDouble()){
                hp = q[2].toInt();
            }
            std::optional<QStringList> types;
            if (q[3].isArray()){
                QStringList t;
                for (const QJsonValue& x : q[3].toArray()){
                    t.append(x.toString());
                }
                types = t;
            }
            const Identified r = identify(q[0].toInt(), ivs, hp, types, q[4].toString(), table);
            rows.append(QJsonArray{q, QJsonArray{opt(r.sid), opt(r.level), r.how}});
        }
        got["identify"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("level_from_cp").toArray()){
            const QJsonArray a = v.toArray();
            int ivs[3];
            ivs_of(a[1], ivs);
            const Species* row = table.get(a[2].toString());
            rows.append(QJsonArray{a[0], a[1], a[2], row ? opt(level_from_cp(row->base, ivs, a[0].toInt(), false)) : QJsonValue()});
        }
        got["level_from_cp"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("power_cost").toArray()){
            const QJsonArray a = v.toArray();
            const QJsonArray f = a[2].toArray();
            const Cost c = power_cost(a[0].toDouble(), a[1].toDouble(), f[0].toBool(), f[1].toBool(), f[2].toBool());
            rows.append(QJsonArray{a[0], a[1], f, QJsonArray{c.dust, c.candy, c.xl}});
        }
        got["power_cost"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("best_under").toArray()){
            const QJsonArray a = v.toArray();
            int ivs[3];
            ivs_of(a[1], ivs);
            const Species* row = table.get(a[0].toString());
            const std::optional<Under> b = best_under(row->base, ivs, a[2].toInt(), a[3].toDouble());
            rows.append(QJsonArray{a[0], a[1], a[2], a[3],
                                   b.has_value() ? QJsonValue(QJsonArray{b->level, b->cp, b->sp}) : QJsonValue(),
                                   iv_fit(row->base, ivs, a[2].toInt())});
        }
        got["best_under"] = rows;
    }
    std::vector<Mon> mons;
    for (const QJsonValue& v : want.value("mons").toArray()){
        mons.push_back(mon_from(v.toObject()));
    }
    got["mons"] = want.value("mons");
    const Evals evals = evaluate(mons, leagues, table, ranks);
    got["evaluate"] = evals_json(evals);
    {
        QJsonArray rows;
        const Ranking& rk = ranks[leagues[0].title];
        for (size_t i = 0; i < mons.size() && i < 40; i++){
            const QStringList forms = family_forms(mons[i].species, table);
            for (int k = 0; k < forms.size() && k < 2; k++){
                const Rank* r = rk.get(forms[k]);
                rows.append(QJsonArray{mons[i].id, forms[k], moves_status(mons[i], forms[k], r ? r->moveset : QStringList(), table)});
            }
        }
        got["moves_status"] = rows;
    }
    got["teams_plain"] = teams_json(build_teams(mons, evals, leagues, table, nullptr));
    const Teams teams = build_teams(mons, evals, leagues, table, &ranks);
    got["teams"] = teams_json(teams);
    {
        const QJsonObject made = make_teams(QJsonObject{{"mons", want.value("mons")}}, leagues, table, ranks);
        got["wanted"] = made.value("wanted");
        got["protected"] = made.value("protected");
        got["best_league"] = made.value("best_league");
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("battle_team").toArray()){
            const QString lg = v.toArray()[0].toString();
            const QJsonArray e = battle_team_entries(teams, lg);
            rows.append(QJsonArray{lg, e.isEmpty() ? QJsonValue() : QJsonValue(e)});
        }
        got["battle_team"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("tag_name").toArray()){
            const QJsonArray a = v.toArray();
            rows.append(QJsonArray{a[0], a[1], tag_name(a[0].toString(), a[1].toInt())});
        }
        got["tag_name"] = rows;
    }
    {
        QJsonArray rows;
        for (const QJsonValue& v : want.value("bar_value").toArray()){
            const QJsonArray a = v.toArray();
            rows.append(QJsonArray{a[0], a[1], opt(bar_value(a[0].toInt(), a[1].toInt()))});
        }
        got["bar_value"] = rows;
    }

    int differ = 0;
    for (auto it = want.begin(); it != want.end(); ++it){
        QString where;
        if (!got.contains(it.key())){
            report.append("FAILED: collection: " + it.key() + " is not asked");
            differ++;
        }else if (!same(got.value(it.key()), it.value(), where, it.key())){
            report.append("FAILED: collection: " + where);
            differ++;
        }
    }
    report.append(QString("collection: %1 parts of %2 answered as collection.py answers them").arg(want.size() - differ).arg(want.size()));
    return differ;
}


}
}
}
}
