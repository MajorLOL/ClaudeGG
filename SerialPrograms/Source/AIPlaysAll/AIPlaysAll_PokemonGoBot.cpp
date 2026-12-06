/*  AIPlaysAll Pokemon GO Bot (AIPlaysAll itself plays Pokémon GO on the phone of the Pi: the steps of the bot over the agent)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  See AIPlaysAll_PokemonGoBot.h.
 *
 */

#include <chrono>
#include <cmath>
#include <future>
#include <stdexcept>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTime>
#include <QRegularExpression>
#include <QTimeZone>
#include "AIPlaysAll_PokemonGoBot.h"
#include "AIPlaysAll_PokemonGoCatch.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoRocketFight.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Bot{

namespace{
const double BAG_FULL_WAIT = 30 * 60;               //  s: no spinning after the message that the bag is full (spin_stop.BAG_FULL_WAIT)
const double STEP_ERROR_WAIT = 10;                  //  s after a step that failed (the loop of gamebot.py)
}


std::vector<Detection> PhoneDetector::map(const cv::Mat& img, const cv::Rect& box, double threshold, int top){
    const cv::Rect inside = box & cv::Rect(0, 0, img.cols, img.rows);
    if (inside.width <= 0 || inside.height <= 0){
        return {};
    }
    return m_phone.map_objects(img(inside), threshold, top);
}


Switches playable(const Switches& asked, bool heat){
    Switches out = asked;
    //  Not ported yet: off, so that the steps leave them alone.
    for (const char* key : {"teams_weekly"}){
        out[QString::fromLatin1(key)] = false;
    }
    //  The pause for the heat needs the temperatures, and only an agent of 0.2.4 or later can give them.
    if (!heat){
        out["heat_pause"] = false;
    }
    return out;
}


PhoneBot::PhoneBot(Phone::AgentHost& phone, const Switches& switches, const Texts& texts, const QString& folder)
    : m_phone(phone)
    , m_switches(playable(switches, phone.reads_heat()))
    , m_texts(texts)
    , m_folder(folder)
    , m_detector(phone)
    , m_eyes(m_detector)
    , m_random(std::random_device{}())
{
    m_map.catching = m_switches["catch"];
    m_map.spin = m_switches["spin"];
    //  The data of the Pokémon and their moves (battles, Team GO Rocket): in the program itself (build 0.3.0.6 never loaded it).
    QString data_error;
    if (!Battle::data_loaded() && !Battle::load_data(Battle::BUILT_IN_DATA, data_error)){
        m_phone.log("battle: the data of the battles could not be loaded (" + data_error + ")");
    }
    //  The layout check tells the log of a new size of the screen (and judges its shape) when it is on.
    m_phone.watch_size(layout_active());
    //  The Start button of the program: a new run right away ("button"); otherwise (the bot was started again) a run that is still going carries on.
    const auto force = m_texts.find("daily_force");
    m_daily.force = force == m_texts.end() ? QString("button") : force->second;
    //  What the throws learned before (load_cal()).
    if (!m_folder.isEmpty()){
        QFile file(m_folder + "/gamebot_throw.json");
        if (file.open(QIODevice::ReadOnly)){
            const QJsonObject saved = QJsonDocument::fromJson(file.readAll()).object();
            if (Throw::cal_load(m_memory.cal, saved)){
                log("throw: what was learned of the throws is taken from gamebot_throw.json");
            }
        }
    }
}

PhoneBot::~PhoneBot(){
    m_phone.watch_size(false);
    std::lock_guard<std::mutex> lock(m_running_lock);
    for (auto& one : m_running){
        if (one.second->thread.joinable()){
            one.second->thread.join();
        }
    }
}

cv::Mat PhoneBot::quick_screenshot(){
    return quick_screenshot_grab(std::function<void()>());
}

void PhoneBot::timers(){
    if (m_spin_at.has_value() && wall() >= *m_spin_at){
        m_spin_at.reset();
        m_map.spin = m_switches["spin"];
        m_map.bag_is_full = false;
        log("spinning PokéStops again (the pause for the full bag is over)");
    }
    if (m_catch_at.has_value() && wall() >= *m_catch_at){
        m_catch_at.reset();
        Step::resume_catching(*this, m_map);
    }
}

QString PhoneBot::counts() const{
    return QString("(this run: %1 stops, %2 caught, %3 fled)").arg(m_stops).arg(m_caught).arg(m_fled);
}

double PhoneBot::uniform(double lo, double hi){
    return std::uniform_real_distribution<double>(lo, hi)(m_random);
}
double PhoneBot::unit(){
    return std::uniform_real_distribution<double>(0.0, 1.0)(m_random);
}

bool PhoneBot::setting(const QString& key, bool fallback){
    const auto it = m_switches.find(key);
    return it == m_switches.end() ? fallback : it->second;
}
bool PhoneBot::wanted(const QString& key){
    //  (gamebot.wanted(): on when the web interface does not say; the two of the daily run and the full storage are off then.)
    const auto it = m_switches.find(key);
    if (it == m_switches.end()){
        return key != "spin_only_when_full" && key != "daily_cycle";
    }
    return it->second;
}

QString PhoneBot::count(const QString& key){
    if (key == "stops"){
        m_stops++;
    }else if (key == "caught"){
        m_caught++;
    }else if (key == "fled"){
        m_fled++;
    }
    return counts();
}

void PhoneBot::gifts_round(){
    Gifts::gifts_round(*this);
}
bool PhoneBot::quests_due(const cv::Mat& img){
    return Quests::quests_due(*this, m_quests, img);
}
QString PhoneBot::claim_quests(){
    return Quests::claim_quests(*this, m_quests);
}
QString PhoneBot::screen_state(const cv::Mat& small){
    return Loop::fight_state(*this, small);
}
void PhoneBot::rocket_fight(){
    RocketFight::rocket_fight(*this);
}
void PhoneBot::check_menu_full(){
    Bag::check_menu_full(*this, m_map);
}
void PhoneBot::check_all_full(){
    Bag::check_all_full(*this, m_map);
}
int PhoneBot::clean_bag(){
    return Bag::clean_bag(*this, m_bag);
}
void PhoneBot::bag_to_map(){
    Bag::bag_to_map(*this);
}

QString PhoneBot::shell(const QStringList& args){
    QStringList words = args;
    if (!words.isEmpty() && words.front() == "adb"){
        words.pop_front();
    }
    if (!words.isEmpty() && words.front() == "shell"){
        words.pop_front();
    }
    QString error;
    if (words.size() == 3 && words[0] == "am" && words[1] == "force-stop"){
        if (words[2] != m_phone.package()){
            throw std::runtime_error("only the Pokémon GO app that is played can be closed: " + words[2].toStdString());
        }
        if (!m_phone.agent().app_stop(words[2], &error)){
            throw std::runtime_error("closing the game failed: " + error.toStdString());
        }
        return QString();
    }
    if (words.size() == 3 && words[0] == "input" && words[1] == "keyevent" && words[2].startsWith("KEYCODE_")){
        if (!m_phone.agent().key(words[2].mid(8), &error)){
            throw std::runtime_error(("the key " + words[2] + " did not reach the phone: " + error).toStdString());
        }
        return QString();
    }
    if (words.size() == 2 && words[0] == "pidof"){
        //  gamebot.py waits here until the game runs again; the agent cannot say whether it does, so the bot ends the run.
        log("the game is closed and the agent cannot tell when it is open again: the bot stops here - start it again when the game is open");
        throw Flow::Interrupted();
    }
    //  `input text '<text>'` (the search of the Pokémon storage, the name of a tag; gamebot._type_text()): /v1/text of the agent, which takes
    //  letters, digits, spaces and . , _ @ : / + - & (the & of a search from agent 0.5.5 on).  What it does not take is left out.
    const QString line = words.join(' ');
    if (line.startsWith("input text ")){
        QString typed = line.mid(11).trimmed();
        if (typed.size() >= 2 && typed.startsWith('\'') && typed.endsWith('\'')){
            typed = typed.mid(1, typed.size() - 2);
        }
        typed.replace("%s", " ");
        static const QRegularExpression not_taken("[^A-Za-z0-9 ._@:,/+&-]");
        const QString sent = QString(typed).remove(not_taken);
        if (sent != typed){
            log("the phone is given '" + sent + "' in place of '" + typed + "' (the agent types only letters, digits and . , _ @ : / + - &)");
        }
        if (!m_phone.agent().text(sent.left(200), &error)){
            throw std::runtime_error(("the text '" + sent + "' did not reach the phone: " + error
                + (sent.contains('&') ? " (typing & needs agent 0.5.5: update the Pi)" : "")).toStdString());
        }
        return QString();
    }
    throw std::runtime_error("not a command that the agent can give the phone: " + words.join(" ").toStdString());
}

QJsonValue PhoneBot::bag_keep_saved(){
    const auto it = m_texts.find("bag_keep");
    if (it == m_texts.end()){
        return QJsonValue();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(it->second.toUtf8());
    return doc.isObject() ? QJsonValue(doc.object()) : QJsonValue();
}

void PhoneBot::run_done(){
    m_daily.done = true;                                //  (the daily run goes on with the next app)
}

std::optional<QByteArray> PhoneBot::read_file(const QString& file){
    if (m_folder.isEmpty()){
        const auto it = m_files.find(file);
        return it == m_files.end() ? std::nullopt : std::optional<QByteArray>(it->second);
    }
    QFile in(m_folder + "/" + file);
    if (!in.open(QIODevice::ReadOnly)){
        return std::nullopt;
    }
    return in.readAll();
}

bool PhoneBot::write_file(const QString& file, const QByteArray& data){
    if (m_folder.isEmpty()){
        m_files[file] = data;
        return true;
    }
    QFile out(m_folder + "/" + file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        return false;
    }
    out.write(data);
    return true;
}

std::optional<QByteArray> PhoneBot::gift_state_read(const QString& file){
    return read_file(file);
}

void PhoneBot::gift_state_write(const QString& file, const QByteArray& json){
    if (!write_file(file, json)){
        log("gifts: the memory of the day cannot be written to " + m_folder + "/" + file);
    }
}

void PhoneBot::resume_spin_later(){
    m_spin_at = wall() + BAG_FULL_WAIT;
}

//  ---- the daily run

namespace{
const char* const DAILY_FILE = "gamebot_daily.json";
}

double PhoneBot::daily_step(){
    timers();
    return Step::step(*this, m_map, m_step);
}

std::optional<QJsonObject> PhoneBot::read_daily(){
    const std::optional<QByteArray> data = read_file(DAILY_FILE);
    if (!data.has_value()){
        return std::nullopt;
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(*data, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()){
        return std::nullopt;                            //  (no file that can be used: the daily run starts as if there were none)
    }
    return doc.object();
}

void PhoneBot::write_daily(const QJsonObject& daily){
    if (!write_file(DAILY_FILE, QJsonDocument(daily).toJson(QJsonDocument::Compact))){
        log("daily run: the file of the run cannot be written to " + m_folder + "/" + DAILY_FILE);
    }
}

QJsonValue PhoneBot::setting_value(const QString& key){
    const auto it = m_texts.find(key);
    return it == m_texts.end() ? QJsonValue(QJsonValue::Undefined) : QJsonValue(it->second);
}

QStringList PhoneBot::game_packages(){
    const QStringList only{QString(Start::MAIN_PACKAGE)};
    QStringList packages;
    QString error;
    if (!m_phone.agent().app_list(packages, &error)){
        if (!m_told_packages){
            m_told_packages = true;
            log("the installed Pokémon GO apps cannot be listed (" + error + ") - only the Play Store app is played");
        }
        return only;
    }
    return packages.isEmpty() ? only : packages;
}

Start::Settings PhoneBot::battle_settings(){
    Start::Settings settings;
    const auto on = m_switches.find("battle");
    settings.battle = on != m_switches.end() && on->second;
    const auto text = [&](const char* key) -> std::optional<QString>{
        const auto it = m_texts.find(QString::fromLatin1(key));
        return it == m_texts.end() ? std::nullopt : std::optional<QString>(it->second);
    };
    settings.app = text("battle_app").value_or(QString());
    settings.league = text("battle_league");
    if (const std::optional<QString> count = text("battle_count")){
        bool ok = false;
        const int n = count->trimmed().toInt(&ok);
        if (ok){
            settings.count = n;
        }
    }
    return settings;
}

bool PhoneBot::battle_wanted(){
    return Start::choose(battle_settings(), m_phone.battles_done_today()).wanted;
}

QString PhoneBot::battle_app(){
    return Start::choose(battle_settings(), m_phone.battles_done_today()).app;
}

void PhoneBot::reset_for_game(){
    //  reset_for_game() of gamebot.py: the game is played from the start.
    m_map.spin = true;
    m_map.catching = true;
    m_map.storage_full = false;
    m_map.bag_is_full = false;
    m_map.menu_check_last = 0.0;
    m_map.gift_last = 0.0;                              //  (the gifts round straight away)
    m_map.bag_start.reset();                            //  (and before it, the bag: is there room?)
    m_map.rotation.steps = 0;
    m_map.cooldown.clear();
    m_spin_at.reset();                                  //  (the pauses of the last game are over)
    m_catch_at.reset();
    m_daily.done = false;
}

void PhoneBot::close_game_completely(){
    Bag::close_game_completely(*this);
}

Start::AutoBattle PhoneBot::auto_battle(const QString& package, const Daily::Beat& beat, const Daily::Ask&, const Daily::Ask& time_up){
    //  What the battles are asked for and told while they go on (see Phone::Hooks): the run's beat() and time_up(), the names of the team, the count.
    Phone::Hooks hooks;
    hooks.beat = beat;
    hooks.no_more = time_up;
    hooks.team_names = [this]{ return m_team_names; };
    hooks.day_count = [this](const QString& key){
        (key == "won" ? m_won : m_lost)++;
        return QString("(this run: %1 won, %2 lost)").arg(m_won).arg(m_lost);
    };
    struct Hooked{
        Phone::AgentHost& phone;
        ~Hooked(){ phone.set_hooks(Phone::Hooks()); }
    } hooked{m_phone};
    m_phone.set_hooks(hooks);
    return Start::auto_battle(m_phone, package, battle_settings(), m_phone.battles_done_today(), [&]{
        const std::vector<Battle::Mon> team = m_phone.load_team();
        m_team_names.clear();
        for (const Battle::Mon& mon : team){
            m_team_names << mon.name;
        }
        return team;
    });
}

bool PhoneBot::teams_due(const QString&){
    if (!wanted("teams_weekly")){
        return false;
    }
    if (m_pvpoke == nullptr){
        if (!m_told_teams){
            m_told_teams = true;
            log("teams: keeping the teams up to date needs PvPoke's data, which this run does not have");
        }
        return false;
    }
    return Teams::teams_due(load_collection(), wall());
}

void PhoneBot::teams_refresh(const QString&, const Daily::Ask& stop){
    Teams::teams_refresh(*this, [&]{ return stop && stop(); });
}


//  ---- your Pokémon and the teams

QJsonObject PhoneBot::read_json(const QString& file){
    const std::optional<QByteArray> data = read_file(file);
    if (!data.has_value()){
        return QJsonObject();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(*data);
    return doc.isObject() ? doc.object() : QJsonObject();
}

void PhoneBot::write_json(const QString& file, const QJsonObject& object){
    if (m_folder.isEmpty()){
        m_files[file] = QJsonDocument(object).toJson(QJsonDocument::Compact);
        return;
    }
    if (!Teams::write_object(m_folder + "/" + file, object)){
        throw std::runtime_error(("the file " + file + " cannot be written in " + m_folder).toStdString());
    }
}

QJsonObject PhoneBot::load_collection(){
    return read_json(QFileInfo(Teams::collection_file(QString(), package())).fileName());
}

void PhoneBot::save_collection(const QJsonObject& collection){
    write_json(QFileInfo(Teams::collection_file(QString(), package())).fileName(), collection);
}

QJsonObject PhoneBot::load_teams(){
    return read_json(QFileInfo(Teams::teams_file(QString(), package())).fileName());
}

void PhoneBot::make_teams(const QJsonObject& collection){
    if (m_pvpoke == nullptr){
        throw std::runtime_error("the teams cannot be made without PvPoke's data");
    }
    const std::vector<Collection::League> leagues = Collection::leagues_from(collection.value("leagues").toArray());
    QJsonObject out = Collection::make_teams(collection, leagues, m_pvpoke->table(), m_pvpoke->ranks(leagues));
    out["made"] = now_text();
    const QString game_of = collection.value("game").toString();
    out["game"] = game_of.isEmpty() ? package() : game_of;
    write_json(QFileInfo(Teams::teams_file(QString(), package())).fileName(), out);
}

const Collection::Table& PhoneBot::table(){
    if (m_pvpoke == nullptr){
        throw std::runtime_error("PvPoke's species are not there");
    }
    return m_pvpoke->table();
}

QJsonArray PhoneBot::formats(){
    return m_pvpoke == nullptr ? QJsonArray() : m_pvpoke->formats();
}

bool PhoneBot::write_battle_team(const QJsonObject& teams){
    const Start::Settings settings = battle_settings();
    const QString app = settings.app.isEmpty() ? QString(Teams::MAIN_PACKAGE) : settings.app;
    if (package() != app){
        return false;
    }
    QString league = settings.league.value_or(QString()).trimmed();
    if (league.isEmpty()){
        league = QString::fromUtf8(Start::BATTLE_LEAGUE);
    }
    league = league.left(40);
    const QJsonArray entries = Teams::battle_team_from_file(teams, league);
    if (entries.isEmpty()){
        return false;
    }
    const QByteArray data = QJsonDocument(entries).toJson(QJsonDocument::Indented);
    if (!write_file("battle_team.json", data)){
        throw std::runtime_error(("battle_team.json cannot be written in " + m_folder).toStdString());
    }
    QStringList names;
    for (const QJsonValue& e : entries){
        names.append(e.toObject().value("species").toString());
    }
    log("teams: the battle team is now " + names.join(", ") + " (" + league + ")");
    return true;
}

double PhoneBot::slot_time(double now, int hours, int minutes){
    //  time.mktime((year, month, day, hours, minutes, 0, 0, 0, -1)) of the day of `now`: hours and minutes that are too big or too small go to the
    //  next or the last day (in clock time, as mktime does).
    const QDate day = QDateTime::fromSecsSinceEpoch((qint64)std::floor(now), QTimeZone::systemTimeZone()).date();
    const long long total = (long long)hours * 60 + minutes;
    const long long days = total >= 0 ? total / 1440 : -((-total + 1439) / 1440);
    const long long rest = total - days * 1440;
    const QDateTime moment(day.addDays((qint64)days), QTime((int)(rest / 60), (int)(rest % 60)), QTimeZone::systemTimeZone());
    return (double)moment.toSecsSinceEpoch();
}

QString PhoneBot::local_text(double moment){
    return QDateTime::fromSecsSinceEpoch((qint64)std::floor(moment), QTimeZone::systemTimeZone()).toString("yyyy-MM-dd HH:mm");
}

std::vector<Events::Window> PhoneBot::event_windows(double now){
    if (m_events == nullptr || !setting("events", false)){
        return {};
    }
    return m_events->windows(now);
}

QStringList PhoneBot::event_notes(double now){
    if (m_events == nullptr || !setting("events", false)){
        return {};
    }
    return Events::today_notes(m_events->windows(now), now, m_events->zone());
}


double PhoneBot::throw_ball(std::optional<bool>& hit){
    const double t = Throw::throw_ball(*this, m_memory);
    hit = m_memory.hit;
    return t;
}

QString PhoneBot::ball(){
    const QString chosen = setting_text("ball", "poke").toLower();
    return chosen == "great" || chosen == "ultra" ? chosen : QString("poke");
}

QStringList PhoneBot::berry_order(){
    const auto it = m_texts.find("berries");
    if (it == m_texts.end()){
        return {"pinap", "razz", "nanab"};              //  BERRY_ORDER of gamebot.py
    }
    QStringList out;
    for (const QString& one : it->second.split(',', Qt::SkipEmptyParts)){
        out << one.trimmed().toLower();
    }
    return out;
}

Point PhoneBot::to_real(double x, double y){
    const int width = m_phone.screen_width();
    const int height = m_phone.screen_height();
    if (width <= 0 || height <= 0){
        return Point{(int)std::nearbyint(x), (int)std::nearbyint(y)};
    }
    //  int(round(x * w / REF_W)) of spin_stop.to_real (round() goes to the even one at a half, as nearbyint does).
    return Point{(int)std::nearbyint(x * width / Loop::REF_W), (int)std::nearbyint(y * height / Loop::REF_H)};
}

double PhoneBot::gauss(double mu, double sigma){
    return std::normal_distribution<double>(mu, sigma)(m_random);
}

QString PhoneBot::setting_text(const QString& key, const QString& fallback){
    const auto text = m_texts.find(key);
    if (text != m_texts.end()){
        return text->second;
    }
    const auto on = m_switches.find(key);
    if (on != m_switches.end()){
        return on->second ? "True" : "False";               //  str() of a yes or no of Python
    }
    return fallback;
}

Throw::Later PhoneBot::screenshot_later(){
    std::shared_future<cv::Mat> shot = std::async(std::launch::async, [this]{ return m_phone.screenshot(); }).share();
    return [shot]{ return shot.get(); };
}

QString PhoneBot::send(const QStringList& args){
    //  The commands of the throw (see Throw::touch_line(), aim()): "input swipe x1 y1 x2 y2 ms", "input motionevent ACTION x y", or a
    //  shell line with motionevents.  The places are on the real screen already.
    QStringList words = args;
    if (!words.isEmpty() && words.front() == "adb"){
        words.pop_front();
    }
    if (!words.isEmpty() && words.front() == "shell"){
        words.pop_front();
    }
    const QString line = words.join(" ");
    QString error;
    static const QRegularExpression swipe_re("^input swipe (\\d+) (\\d+) (\\d+) (\\d+) (\\d+)$");
    const QRegularExpressionMatch swipe = swipe_re.match(line.trimmed());
    if (swipe.hasMatch()){
        if (!m_phone.agent().swipe(swipe.captured(1).toInt(), swipe.captured(2).toInt(), swipe.captured(3).toInt(), swipe.captured(4).toInt(),
                                   swipe.captured(5).toInt(), &error)){
            throw std::runtime_error("the swipe did not reach the phone: " + error.toStdString());
        }
        return QString();
    }
    static const QRegularExpression touch_re("motionevent (DOWN|MOVE|UP) (\\d+) (\\d+)");
    std::vector<MobileTouch> events;
    QRegularExpressionMatchIterator it = touch_re.globalMatch(line);
    while (it.hasNext()){
        const QRegularExpressionMatch m = it.next();
        events.push_back(MobileTouch{m.captured(1), m.captured(2).toInt(), m.captured(3).toInt()});
    }
    if (events.empty()){
        throw std::runtime_error("not a command that the agent can give the phone: " + line.toStdString());
    }
    QString out;
    if (!m_phone.agent().touch(events, out, &error)){
        throw std::runtime_error("the touch did not reach the phone: " + error.toStdString());
    }
    return out;
}

int PhoneBot::adb_start(const QStringList& argv, bool capture){
    (void)capture;
    std::lock_guard<std::mutex> lock(m_running_lock);
    const int handle = m_next_handle++;
    std::unique_ptr<Running> running = std::make_unique<Running>();
    Running* slot = running.get();
    slot->thread = std::thread([this, argv, slot]{
        try{
            slot->out = send(argv);
        }catch (const std::exception& e){
            slot->error = QString::fromUtf8(e.what());
        }
    });
    m_running.emplace(handle, std::move(running));
    return handle;
}

QString PhoneBot::adb_communicate(int handle){
    std::unique_ptr<Running> running;
    {
        std::lock_guard<std::mutex> lock(m_running_lock);
        const auto it = m_running.find(handle);
        if (it == m_running.end()){
            return QString();
        }
        running = std::move(it->second);
        m_running.erase(it);
    }
    if (running->thread.joinable()){
        running->thread.join();
    }
    //  (an error of the agent is what the phone "wrote": the throw looks for the words of a phone that does not know touch events)
    return running->error.isEmpty() ? running->out : running->error;
}

void PhoneBot::adb_wait(int handle){
    adb_communicate(handle);
}

void PhoneBot::adb(const QStringList& args){
    send(args);
}

std::pair<double, double> PhoneBot::throw_params(double cx, double cy, double w, double h){
    const std::optional<std::pair<double, double>> p = m_phone.throw_params(cx, cy, w, h);
    return p.has_value() ? *p : std::make_pair(Throw::THROW_FALLBACK_DY, Throw::THROW_FALLBACK_MS);
}

void PhoneBot::save_cal(const Throw::Cal& cal){
    if (m_folder.isEmpty()){
        return;
    }
    QFile file(m_folder + "/gamebot_throw.json");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        log("throw: what was learned cannot be written to " + file.fileName());
        return;
    }
    file.write(QJsonDocument(Throw::cal_file(cal)).toJson(QJsonDocument::Indented));
}

std::pair<std::optional<double>, std::optional<double>> PhoneBot::read_heat(){
    //  read_heat() of gamebot.py: (the phone's battery, the Pi's processor), nothing for what cannot be read.
    std::optional<double> phone;
    std::optional<double> pi;
    QString error;
    if (!m_phone.agent().heat(phone, pi, &error)){
        if (!m_told_heat){
            m_told_heat = true;
            log("the temperatures cannot be read through the agent (" + error + "): no pause for the heat until it can");
        }
        return {std::nullopt, std::nullopt};
    }
    return {phone, pi};
}

void PhoneBot::told_no_power(){
    if (!m_told_power){
        m_told_power = true;
        log("the agent cannot say whether the phone is awake or shows its lock screen (agent 0.2.5 and later can): the phone is taken as awake and unlocked");
    }
}

QString PhoneBot::power_state(){
    //  "mWakefulness=Awake" in S.adb("shell", "dumpsys", "power"): the agent looks for it, here it is said again for what asks.
    if (!m_phone.reads_power()){
        told_no_power();
        return "mWakefulness=Awake";
    }
    bool awake = false;
    QString error;
    if (!m_phone.agent().power_awake(awake, &error)){
        throw std::runtime_error(("the power of the phone could not be asked: " + error).toStdString());
    }
    return awake ? "mWakefulness=Awake" : "mWakefulness=Asleep";
}

cv::Mat PhoneBot::screenshot(){
    cv::Mat img = m_phone.screenshot();
    if (layout_active()){
        //  (the log of the new size, and whether the shape of the screen is supported, are the layout check's: _normalize() of spin_stop.py)
        Layout::screen_seen(m_layout, *this, m_phone.screen_width(), m_phone.screen_height());
    }
    return img;
}

std::optional<MobileDisplayFiles> PhoneBot::display_files(){
    MobileDisplayFiles files;
    QString error;
    if (!m_phone.agent().display_files(files, &error)){
        return std::nullopt;
    }
    return files;
}

QString PhoneBot::wm_size_text(){
    QString text;
    QString error;
    if (!m_phone.agent().display_wm(text, &error)){
        throw std::runtime_error(error.toStdString());
    }
    return text;
}

void PhoneBot::wm_size_set(const QString& size){
    QString error;
    if (!m_phone.agent().display_size(size, &error)){
        throw std::runtime_error(error.toStdString());
    }
}

void PhoneBot::wm_size_reset(){
    QString error;
    if (!m_phone.agent().display_reset(&error)){
        throw std::runtime_error(error.toStdString());
    }
}

std::optional<QString> PhoneBot::record_text(){
    const std::optional<MobileDisplayFiles> files = display_files();
    return files.has_value() ? files->record : std::nullopt;
}

QString PhoneBot::record_write(const QJsonObject& record){
    QString error;
    if (m_phone.agent().display_record(record, &error)){
        return QString();
    }
    return error.isEmpty() ? QString("the agent refused it") : error;
}

void PhoneBot::record_forget(){
    QString error;
    m_phone.agent().display_forget(&error);
}

bool PhoneBot::file_exists(const QString& which){
    const std::optional<MobileDisplayFiles> files = display_files();
    if (!files.has_value()){
        return false;
    }
    if (which == "allow"){
        return files->allow;
    }
    if (which == "no_adapt"){
        return files->no_adapt;
    }
    return which == "record" && files->record.has_value();
}

QString PhoneBot::file_path(const QString& which){
    //  (the places of the bot of the Pi, when the agent cannot say)
    const std::optional<MobileDisplayFiles> files = display_files();
    if (which == "allow"){
        return files.has_value() && !files->allow_path.isEmpty() ? files->allow_path : QString("~/gamebot_allow_unsupported");
    }
    if (which == "no_adapt"){
        return files.has_value() && !files->no_adapt_path.isEmpty() ? files->no_adapt_path : QString("~/gamebot_no_display_change");
    }
    return files.has_value() && !files->record_path.isEmpty() ? files->record_path : QString("~/gamebot_wm_override.json");
}

std::optional<Layout::ScreenRead> PhoneBot::read_screen(bool){
    //  detect_screen() of spin_stop.py looks at every display of the phone with `screencap` and wakes the phone up when all are black.  The agent plays on
    //  one display (its option --display) and says its size, which does not depend on whether the screen is lit: nothing to wake up here.
    MobileInfo info;
    QString error;
    if (!m_phone.agent().info(info, &error) || info.width <= 0 || info.height <= 0){
        return std::nullopt;
    }
    return Layout::ScreenRead{info.width, info.height, info.model};
}

void PhoneBot::layout_start(){
    if (!layout_active()){
        log("the agent cannot change the display size or read the switch files of the Pi (agent 0.2.6 and later can): the shape of the screen is not checked");
        return;
    }
    try{
        if (Layout::detect_screen(m_layout, *this, true)){
            const Layout::Screen& screen = m_layout.screen;
            log(QString("screen check: %1; using the display %2x%3").arg(screen.model.isEmpty() ? QString("unknown phone") : screen.model).arg(screen.w).arg(screen.h));
            if (!screen.note.isEmpty()){
                log("screen check: " + screen.note);
            }
        }else{
            log("screen check: no display can be captured (is the phone connected, and is USB debugging on?)");
        }
        Layout::layout_init(m_layout, *this);
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        log(QString("screen check failed: ") + QString::fromUtf8(e.what()));
    }
}

void PhoneBot::layout_end(){
    if (!layout_active()){
        return;
    }
    try{
        Layout::restore_display(m_layout, *this);
    }catch (...){
        //  (it is the end of the run: whatever was not put back can be with `adb shell wm size reset`, and the log said so)
    }
}

bool PhoneBot::keyguard_showing(){
    if (!m_phone.reads_power()){
        told_no_power();
        return false;
    }
    bool locked = false;
    QString error;
    if (!m_phone.agent().power_locked(locked, &error)){
        throw std::runtime_error(("the lock screen of the phone could not be asked: " + error).toStdString());
    }
    return locked;
}

void PhoneBot::dismiss_keyguard(){
    QString error;
    if (!m_phone.agent().unlock(&error)){
        throw std::runtime_error(("the lock screen of the phone could not be taken away: " + error).toStdString());
    }
}

cv::Mat PhoneBot::quick_screenshot_grab(const std::function<void()>& on_grab){
    //  spin_stop.quick_screenshot(): a picture of the live video (a tenth of a second) when it runs, else a screenshot.  For looking
    //  at the map, the ring and the ball; text that has to be read sharply wants screenshot().
    cv::Mat img;
    std::optional<std::pair<cv::Mat, double>> live;
    try{
        live = m_phone.live_picture();
    }catch (const Flow::Interrupted&){
        throw;
    }catch (const std::exception& e){
        log(QString("live video picture failed: ") + QString::fromUtf8(e.what()));
    }
    if (live.has_value()){
        img = live->first;
        m_quick_live = true;
        m_quick_t = live->second;
    }else{
        m_quick_live = false;
        m_quick_t = monotonic();
        img = m_phone.screenshot();
    }
    if (on_grab){
        try{
            on_grab();
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            log(QString("action after the screenshot failed: ") + QString::fromUtf8(e.what()));
        }
    }
    return img;
}

double PhoneBot::do_map(const cv::Mat& img){
    return Map::do_map(*this, m_map, m_eyes, img);
}
double PhoneBot::do_pokestop(const cv::Mat& img){
    return Map::do_pokestop(*this, m_map, img);
}
double PhoneBot::do_encounter(const cv::Mat& img){
    if (m_map.catching && wanted("catch")){
        return Catch::do_encounter(*this, m_map, img);
    }
    //  Not catching (only spinning, or the storage is full): the catch screen opened anyway (a Pokémon came up by itself, or was tapped
    //  by the person).
    log("catch screen, but catching is off - running away");
    tap(Catch::RUN_BTN.x, Catch::RUN_BTN.y);
    Map::reset_encounter(*this, m_map);
    return 3;
}

void PhoneBot::resume_catch_later(double seconds){
    m_catch_at = wall() + seconds;
}


void run(PhoneBot& bot, const std::function<void()>& beat){
    bot.layout_start();
    //  A display size that this run changed is put back when it ends, however it ends (atexit of gamebot.layout_init()).
    class PutBack{
    public:
        explicit PutBack(PhoneBot& owner) : m_bot(owner){}
        PutBack(const PutBack&) = delete;
        PutBack& operator=(const PutBack&) = delete;
        ~PutBack(){ m_bot.layout_end(); }
    private:
        PhoneBot& m_bot;
    } put_back(bot);
    const bool daily = bot.wanted("daily_cycle");
    //  A step that takes long is told, with where its time went (the phone, the text, the models, the touches, the waits).
    const double SLOW_STEP = 5.0;
    while (!bot.stop()){
        double wait = 0.0;
        (void)bot.take_timing();
        const auto step_start = std::chrono::steady_clock::now();
        try{
            if (!bot.screen_ok()){
                //  A screen shape that the bot cannot play on: do not tap (main() of gamebot.py).  The display is adapted when that is possible, and
                //  the bot waits for a screen that can be played on (a foldable may be unfolded) when it is not.
                if (bot.layout_adapt("the screen has another shape than the canvas")){
                    continue;
                }
                bot.wait_unsupported();
                continue;
            }
            if (daily){
                wait = Daily::daily_cycle(bot, bot.daily_state());
            }else{
                bot.timers();
                wait = Step::step(bot, bot.map_state(), bot.step_state());
            }
        }catch (const Flow::Interrupted&){
            throw;
        }catch (const std::exception& e){
            if (bot.stop()){
                break;
            }
            bot.log(QString("error: ") + QString::fromUtf8(e.what()));
            wait = STEP_ERROR_WAIT;
        }
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - step_start).count();
        if (took >= SLOW_STEP){
            const QString spent = bot.take_timing();
            bot.log(QString("slow step: %1 s%2, then a pause of %3 s").arg(took, 0, 'f', 1)
                .arg(spent.isEmpty() ? QString() : " (" + spent + ")")
                .arg(wait, 0, 'f', 1));
        }
        if (beat){
            beat();
        }
        bot.sleep(wait);
    }
    throw Flow::Interrupted();
}


}
}
}
}
