/*  AIPlaysAll Pokemon GO (the programs of the phone)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <stdexcept>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Tools/FileDownloader.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PhoneView.h"
#include "AIPlaysAll_PokemonGo.h"
#include "AIPlaysAll_PokemonGoBot.h"
#include "AIPlaysAll_PokemonGoChapter.h"
#include "AIPlaysAll_PokemonGoEvents.h"
#include "AIPlaysAll_PokemonGoFlow.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoTeamsFiles.h"
#include "AIPlaysAll_PokemonGoText.h"
#include "AIPlaysAll_Android.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{


namespace{


//  What a program is. A SERVICE program starts the bot with some of its switches
//  on (all the others off) and stays while it runs; the others run one part of
//  the bot (a "test" of its chapters.py) and end with it.
enum class Kind{
    SERVICE,        //  spin, catch, gifts, the daily run, Rocket, GO Pass
    BATTLES,        //  a set of GO Battle League battles
    TEAMS,          //  your Pokémon and the teams of the leagues
    PART,           //  any one part of the bot
};

struct Preset{
    const char* identifier;
    const char* name;
    const char* description;
    bool spin;
    bool catching;
    bool gifts;
    bool rocket;
    bool quests;
    Kind kind;
    bool choose = false;    //  Auto play: what it does (spin, catch, gifts, Rocket, GO Pass) is chosen with the options
};

//  Can AIPlaysAll play this preset itself (the parts of gamebot.py that are ported to C++)?  Spinning PokéStops, catching Pokémon, the gifts,
//  the GO Pass rewards, the clean-up of a full bag, Team GO Rocket and the daily run (the apps of the phone one after the other, the battles
//  first, and the weekly teams of each app).  "Your Pokémon and teams" has its own way (run_teams()).
bool claude_can_play(const Preset& preset){
    return preset.kind == Kind::SERVICE && (preset.spin || preset.catching || preset.gifts || preset.choose);
}

const Preset PRESETS[] = {
    {
        "AIPlaysAll:PokemonGO:AutoPlay", "Auto play",
        "Plays Pokémon GO on its own with the Pokémon GO bot on the Raspberry Pi of the phone, the way you choose "
        "below: spin PokéStops, catch Pokémon, open and send gifts, battle Team GO Rocket and claim the GO Pass "
        "rewards, each on or off, with all the options of the catch, the bag and the look. It is the normal play "
        "of the bot's own web interface. Pokémon GO must be on the map. AIPlaysAll starts the bot, shows what it "
        "writes and stops it when this program is stopped. Under Who plays AIPlaysAll can play itself instead "
        "(experimental): spin, catch, gifts, Team GO Rocket and the GO Pass, with the clean-up of a full bag. "
        "With \"Every Pokémon GO app\" on, it plays each Pokémon GO app of the phone (each one another account) "
        "one after the other, from a start time and for at most the minutes you give, and can fight GO Battle "
        "League battles first.",
        true, true, true, false, false, Kind::SERVICE, true,
    },
    {
        "AIPlaysAll:PokemonGO:Battles", "GO Battle League",
        "Fights GO Battle League battles on the phone of the Raspberry Pi: from the map to the party screen of the "
        "league (the rewards of a finished set and a new rank are collected on the way), the team of three, the "
        "fight (charged attacks, shields, switching, giving up a lost fight) and the result screen, as many battles "
        "as you set. AIPlaysAll itself plays (the Pi only gives the picture and the taps; Tesseract must be installed "
        "on this computer), or, as before, the Python bot on the Pi. Pokémon GO must be on the map. Experimental: "
        "not tried on a real phone with AIPlaysAll yet. Fighting real trainers with a bot is against Niantic's Terms "
        "of Service.",
        false, false, false, false, false, Kind::BATTLES,
    },
    {
        "AIPlaysAll:PokemonGO:Teams", "Your Pokémon and teams",
        "Reads your Pokémon and works out the best team of three for each league (the PvPoke rankings, how the "
        "IVs fit the CP cap, Pokémon that can still be powered up or evolved under the cap): the leagues of now, a tag "
        "per league, the scan of the Pokémon storage, shadow, lucky and purified, the teams, their moves and "
        "candy, and the tags of the team members; the team of the battle league becomes the team of GO Battle League. "
        "Pick the step; the weekly round does them all. Scanning everything takes an hour or more. Pokémon GO must "
        "be on the map. AIPlaysAll itself plays (the Pi only gives the picture and the taps; Tesseract must be "
        "installed on this computer, and the search of the storage needs agent 0.5.5 on the Pi), or the Python bot "
        "on the Pi. Experimental: not tried on a real phone with AIPlaysAll yet.",
        false, false, false, false, false, Kind::TEAMS,
    },
    {
        "AIPlaysAll:PokemonGO:Part", "One part of the bot",
        "Runs one part of the Pokémon GO bot on its own, from the screen the game is on: a look at what the bot sees "
        "(no taps), the live video, one GO Battle League battle or the fight that is going on, a Team GO Rocket "
        "battle, one throw, the bag, the GO Pass rewards, the Pokémon storage, gifts. It is what Test in the bot's "
        "own web interface does; the settings that are not shown here stay as the bot has them. Under Who plays, "
        "AIPlaysAll itself can run some of the parts (experimental): what the bot sees, normal play, catching, one "
        "throw, a Team GO Rocket battle and its fight, the bag, the GO Pass rewards and gifts.",
        false, false, false, false, false, Kind::PART,
    },
};
constexpr size_t PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);


//  The parts of the bot that run on their own: the chapters of Mobile/chapters.py (the test of
//  the programs checks that the bot knows each of these keys).
struct Part{
    const char* key;
    const char* group;
    const char* title;
};
const char* const TEAMS_GROUP = "Your Pokémon and teams";
const Part PARTS[] = {
    {"screen",       "Checks",              "What the bot sees"},
    {"video",        "Checks",              "Live video"},
    {"look",         "Checks",              "Looking: video against screenshots"},
    {"checks",       "Checks",              "All checks without taps"},
    {"play",         "Checks",              "Normal play for 3 minutes"},
    {"battle_menu",  "GO Battle League",    "To the party screen"},
    {"battle_one",   "GO Battle League",    "One battle"},
    {"battle_fight", "GO Battle League",    "The fight on the screen"},
    {"battle_set",   "GO Battle League",    "All battles of the setting"},
    {"rocket",       "Team GO Rocket",      "Rocket battle"},
    {"rocket_fight", "Team GO Rocket",      "The Rocket fight on the screen"},
    {"leagues",      TEAMS_GROUP,           "Read the leagues of now"},
    {"tags",         TEAMS_GROUP,           "Make a tag for each league"},
    {"scan_test",    TEAMS_GROUP,           "Scan the first 5 Pokémon"},
    {"scan",         TEAMS_GROUP,           "Scan all your Pokémon"},
    {"scan_new",     TEAMS_GROUP,           "Scan the Pokémon of the last week"},
    {"scan_flags",   TEAMS_GROUP,           "Find shadow, lucky and purified"},
    {"teams",        TEAMS_GROUP,           "Make the teams"},
    {"check_team",   TEAMS_GROUP,           "Check the moves and candy of the teams"},
    {"tag_teams",    TEAMS_GROUP,           "Tag the team members"},
    {"refresh",      TEAMS_GROUP,           "The weekly round"},
    {"catch",        "Catching",            "Catch this Pokémon"},
    {"throw",        "Catching",            "One throw"},
    {"bag",          "Items and rewards",   "Clean up the bag"},
    {"quests",       "Items and rewards",   "Claim GO Pass rewards"},
    {"storage",      "Items and rewards",   "Pokémon storage: look"},
    {"gifts",        "Items and rewards",   "Gifts"},
};
constexpr size_t PART_COUNT = sizeof(PARTS) / sizeof(PARTS[0]);

size_t part_index(const char* key){
    for (size_t c = 0; c < PART_COUNT; c++){
        if (std::string(PARTS[c].key) == key){
            return c;
        }
    }
    return 0;
}

//  A list for a dropdown: the numbers of the parts are the values.
IntegerEnumDropdownDatabase part_database(bool teams_only){
    IntegerEnumDropdownDatabase database;
    for (size_t c = 0; c < PART_COUNT; c++){
        const bool teams = std::string(PARTS[c].group) == TEAMS_GROUP;
        if (teams_only && !teams){
            continue;
        }
        database.add(c, PARTS[c].key, teams_only ? PARTS[c].title : std::string(PARTS[c].group) + ": " + PARTS[c].title);
    }
    return database;
}


//  Who fights the GO Battle League battles: the C++ port in AIPlaysAll (issue #31), or the Python bot on the Pi.
enum class Player{
    AIPLAYSALL,
    PI_BOT,
};

enum class Throw{
    REALISTIC,
    OFF,
    NICE,
    GREAT,
    EXCELLENT,
};

const char* throw_slug(Throw value){
    switch (value){
    case Throw::OFF:        return "off";
    case Throw::NICE:       return "nice";
    case Throw::GREAT:      return "great";
    case Throw::EXCELLENT:  return "excellent";
    case Throw::REALISTIC:  break;
    }
    return "realistic";
}

const QRegularExpression& time_pattern(){
    static const QRegularExpression pattern("^([01]\\d|2[0-3]):[0-5]\\d$");
    return pattern;
}

//  As the agent checks them (the bot reads them from its control file).
const QRegularExpression& league_pattern(){
    static const QRegularExpression pattern("^[A-Za-z0-9][A-Za-z0-9 '\\-]{0,39}$");
    return pattern;
}
const QRegularExpression& app_pattern(){
    static const QRegularExpression pattern("^(|com\\.nianticlabs\\.pokemongo[A-Za-z0-9._]{0,60})$");
    return pattern;
}


class GoProgram_Descriptor : public ComputerProgramDescriptor{
public:
    explicit GoProgram_Descriptor(const Preset& preset)
        : ComputerProgramDescriptor(
            preset.identifier,
            Pokemon::STRING_POKEMON + " GO", preset.name,
            "",
            preset.description,
            PanelQualityStanding::EXPERIMENTAL
        )
        , m_preset(preset)
    {}

    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;

private:
    const Preset& m_preset;
};


class GoProgram : public ComputerProgramInstance{
public:
    explicit GoProgram(const Preset& preset)
        : m_preset(preset)
        , SETUP_TEXT(
            "<b>The phone:</b> Pokémon GO runs on the phone that is plugged into the Raspberry Pi (Settings, "
            "Phone, or the console choice). The bot on the Pi does the playing; this program starts it with the "
            "options below and stops it when you press Stop. Use a spare account: automation is against "
            "Niantic's Terms of Service."
        )
        , GUIDE_TEXT(
            "<b>Guide:</b> what Auto play does, what each option means and what to do when it gets stuck: "
            "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/GO-AUTOPLAY.md\">the Auto play guide</a>. "
            "Every step of a run, with the log lines and the picture it saves in PokemonGo/pictures: "
            "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/GO-AUTOPLAY-STEPS.md\">the steps</a>."
        )
        , PART_CHOICE(
            "<b>Part:</b><br>Which part of the bot to run, from the screen the game is on now.",
            part_database(false),
            LockMode::LOCK_WHILE_RUNNING,
            part_index("screen")
        )
        , TEAMS_CHOICE(
            "<b>Step:</b><br>What to do with your Pokémon. The weekly round does the leagues, the tags, the Pokémon "
            "of the last week, shadow, lucky and purified, the teams, their moves and candy, the tags and the "
            "battle team in one go.",
            part_database(true),
            LockMode::LOCK_WHILE_RUNNING,
            part_index("refresh")
        )
        , BATTLE_AUTO(
            "GO Battle League: fight the battles first (the app below, then the rest). Against real trainers: the likeliest to be "
            "reported and banned, and never on a stream",
            LockMode::LOCK_WHILE_RUNNING, false
        )
        , SCHEDULE_ON(
            "Every Pokémon GO app of the phone (each one another account), one after the other: from the start time below, "
            "for at most the minutes below, and again the next day",
            LockMode::LOCK_WHILE_RUNNING, true
        )
        , TEAMS_WEEKLY("Keep the teams up to date: once a week the leagues, tags, new Pokémon and teams of each game", LockMode::LOCK_WHILE_RUNNING, false)
        , BATTLE_LEAGUE(
            false,
            "<b>League:</b><br>The league as the game names it (Great League, Ultra League, Master League, ...).",
            LockMode::LOCK_WHILE_RUNNING,
            "Great League", "Great League"
        )
        , BATTLE_COUNT(
            "<b>Battles:</b><br>How many battles in one run.",
            LockMode::LOCK_WHILE_RUNNING,
            5, 1, 50
        )
        , BATTLE_APP(
            false,
            "<b>Pokémon GO app:</b><br>Which of the Pokémon GO apps on the phone fights (each one is another "
            "account). Empty: the Play Store app. Otherwise the name of the app as the bot's web interface lists it, "
            "like com.nianticlabs.pokemongo.ares.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "com.nianticlabs.pokemongo"
        )
        , PLAYER(
            "<b>Who plays:</b><br>AIPlaysAll: this program looks at the phone and decides, the Pi only gives the "
            "picture and the taps (the team is taken from the bot on the Pi when it has one). The bot on the Pi: "
            "the Python bot plays, as before.",
            {
                {Player::AIPLAYSALL, "aiplaysall", "AIPlaysAll (on this computer)"},
                {Player::PI_BOT,    "pi",       "The Python bot on the Raspberry Pi"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Player::AIPLAYSALL       //  quicker (no Python bot in between) and nothing more to install on the Pi
        )
        , BATTLE_GIVE_UP("Give up a battle that is lost (when the last Pokémon cannot win any more)", LockMode::LOCK_WHILE_RUNNING, true)
        , THROW_TARGET(
            "<b>Throw:</b><br>Where the ball is aimed. Realistic: like a person does, no matter what the ring "
            "says. The others aim for that kind of throw.",
            {
                {Throw::REALISTIC,  "realistic",    "Realistic"},
                {Throw::NICE,       "nice",         "Nice"},
                {Throw::GREAT,      "great",        "Great"},
                {Throw::EXCELLENT,  "excellent",    "Excellent"},
                {Throw::OFF,        "off",          "No aiming (a plain throw)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Throw::REALISTIC
        )
        , CURVEBALL("Always throw a curveball", LockMode::LOCK_WHILE_RUNNING, false)
        , FAST_CATCH("Fast catch: after a clear hit press Back to skip the catch animation", LockMode::LOCK_WHILE_RUNNING, false)
        , BUDDY("My buddy walks along on the map", LockMode::LOCK_WHILE_RUNNING, false)
        , SPIN_ON("Spin PokéStops", LockMode::LOCK_WHILE_RUNNING, true)
        , CATCH_ON("Catch wild Pokémon", LockMode::LOCK_WHILE_RUNNING, true)
        , ROCKET_ON("Team GO Rocket at a PokéStop: go there first, before catching, and battle it with the recommended party (the Shadow Pokémon is caught afterwards)", LockMode::LOCK_WHILE_RUNNING, false)
        , QUESTS_ON("GO Pass: claim the rewards when the quest button on the map turns gold", LockMode::LOCK_WHILE_RUNNING, false)
        , SPIN_ONLY_WHEN_FULL("Spin PokéStops when the Pokémon storage is full (catching pauses until there is room)", LockMode::LOCK_WHILE_RUNNING, false)
        , GIFTS_OPEN("Open gifts from friends", LockMode::LOCK_WHILE_RUNNING, true)
        , GIFTS_SEND("Send gifts to friends", LockMode::LOCK_WHILE_RUNNING, true)
        , DAILY_TIME(false, "<b>Daily start (HH:MM):</b><br>When the day's run begins.", LockMode::LOCK_WHILE_RUNNING, "08:00", "08:00")
        , DAILY_MAX_MIN(
            "<b>Stop after (minutes):</b><br>How long a run may take, all games together.",
            LockMode::LOCK_WHILE_RUNNING,
            480, 5, 1440
        )
        , DAILY_NOW("Begin a run right away (otherwise it waits for the daily start)", LockMode::LOCK_WHILE_RUNNING, true)
        , EVENTS_ON(
            "Also play during Pokémon GO events (Community Day, Spotlight Hour): a run of its own when none is going, past the time limit when one is. "
            "The events come from the public calendar of LeekDuck.",
            LockMode::LOCK_WHILE_RUNNING, true
        )
        , CLOSE_WHEN_FULL("Close the game when the Pokémon storage and the bag are both full", LockMode::LOCK_WHILE_RUNNING, true)
        , BAG_CLEAN("Clean up a full bag (throws away what is above the numbers below)", LockMode::LOCK_WHILE_RUNNING, true)
        , KEEP_TEXT(
            "<b>What a clean-up keeps:</b> how many of each potion, revive, ball and berry stay in the bag; the rest is thrown away. 0: none, 9999: all of them. "
            "(When the bot on the Raspberry Pi plays, it keeps what its own web interface says.)"
        )
        , KEEP_POTION("<b>Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP_SUPER_POTION("<b>Super Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP_HYPER_POTION("<b>Hyper Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 0, 0, 9999)
        , KEEP_MAX_POTION("<b>Max Potion:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_REVIVE("<b>Revive:</b>", LockMode::LOCK_WHILE_RUNNING, 9999, 0, 9999)
        , KEEP_MAX_REVIVE("<b>Max Revive:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_POKE("<b>Poké Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 400, 0, 9999)
        , KEEP_GREAT("<b>Great Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 100, 0, 9999)
        , KEEP_ULTRA("<b>Ultra Ball:</b>", LockMode::LOCK_WHILE_RUNNING, 9999, 0, 9999)
        , KEEP_RAZZ("<b>Razz Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_NANAB("<b>Nanab Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_PINAP("<b>Pinap Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_GOLDEN_RAZZ("<b>Golden Razz Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , KEEP_SILVER_PINAP("<b>Silver Pinap Berry:</b>", LockMode::LOCK_WHILE_RUNNING, 30, 0, 9999)
        , HEAT_PAUSE("Pause when the phone (43 °C) or the Pi (82 °C) gets too hot, until it has cooled down", LockMode::LOCK_WHILE_RUNNING, true)
        , LIVE_LOOK("Look with the live video of the phone (a picture in a tenth of a second instead of 1 to 3 s)", LockMode::LOCK_WHILE_RUNNING, true)
        , FAST_LOOK("Look around like a person", LockMode::LOCK_WHILE_RUNNING, true)
    {
        PA_ADD_OPTION(SETUP_TEXT);
        if (preset.choose){
            PA_ADD_OPTION(GUIDE_TEXT);     //  Auto play: its guide (docs/GO-AUTOPLAY.md) and its steps
        }
        switch (preset.kind){
        case Kind::SERVICE:
            if (claude_can_play(preset)){
                PA_ADD_OPTION(PLAYER);
            }
            if (preset.choose){
                //  The battles first (Dennis, 5 December 2026): they come first in the run as well.
                PA_ADD_OPTION(BATTLE_AUTO);
                PA_ADD_OPTION(BATTLE_LEAGUE);
                PA_ADD_OPTION(BATTLE_COUNT);
                PA_ADD_OPTION(BATTLE_APP);
                PA_ADD_OPTION(BATTLE_GIVE_UP);
                PA_ADD_OPTION(ROCKET_ON);
                PA_ADD_OPTION(SPIN_ON);
                PA_ADD_OPTION(CATCH_ON);
                PA_ADD_OPTION(QUESTS_ON);
            }
            if (preset.catching){
                PA_ADD_OPTION(THROW_TARGET);
                PA_ADD_OPTION(CURVEBALL);
                PA_ADD_OPTION(FAST_CATCH);
                PA_ADD_OPTION(BUDDY);
            }
            if (preset.catching && preset.spin){
                PA_ADD_OPTION(SPIN_ONLY_WHEN_FULL);
            }
            if (preset.gifts){
                PA_ADD_OPTION(GIFTS_OPEN);
                PA_ADD_OPTION(GIFTS_SEND);
            }
            if (preset.choose){
                PA_ADD_OPTION(SCHEDULE_ON);
                PA_ADD_OPTION(DAILY_TIME);
                PA_ADD_OPTION(DAILY_MAX_MIN);
                PA_ADD_OPTION(DAILY_NOW);
                PA_ADD_OPTION(EVENTS_ON);
                PA_ADD_OPTION(TEAMS_WEEKLY);
            }
            PA_ADD_OPTION(CLOSE_WHEN_FULL);
            PA_ADD_OPTION(BAG_CLEAN);
            if (preset.choose){
                PA_ADD_OPTION(KEEP_TEXT);
                PA_ADD_OPTION(KEEP_POTION);
                PA_ADD_OPTION(KEEP_SUPER_POTION);
                PA_ADD_OPTION(KEEP_HYPER_POTION);
                PA_ADD_OPTION(KEEP_MAX_POTION);
                PA_ADD_OPTION(KEEP_REVIVE);
                PA_ADD_OPTION(KEEP_MAX_REVIVE);
                PA_ADD_OPTION(KEEP_POKE);
                PA_ADD_OPTION(KEEP_GREAT);
                PA_ADD_OPTION(KEEP_ULTRA);
                PA_ADD_OPTION(KEEP_RAZZ);
                PA_ADD_OPTION(KEEP_NANAB);
                PA_ADD_OPTION(KEEP_PINAP);
                PA_ADD_OPTION(KEEP_GOLDEN_RAZZ);
                PA_ADD_OPTION(KEEP_SILVER_PINAP);
            }
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            PA_ADD_OPTION(FAST_LOOK);
            break;
        case Kind::BATTLES:
            PA_ADD_OPTION(PLAYER);
            PA_ADD_OPTION(BATTLE_LEAGUE);
            PA_ADD_OPTION(BATTLE_COUNT);
            PA_ADD_OPTION(BATTLE_APP);
            PA_ADD_OPTION(BATTLE_GIVE_UP);
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            break;
        case Kind::TEAMS:
            PA_ADD_OPTION(PLAYER);
            PA_ADD_OPTION(TEAMS_CHOICE);
            PA_ADD_OPTION(BATTLE_LEAGUE);
            PA_ADD_OPTION(BATTLE_APP);
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            break;
        case Kind::PART:
            PA_ADD_OPTION(PLAYER);
            PA_ADD_OPTION(PART_CHOICE);
            PA_ADD_OPTION(BATTLE_LEAGUE);
            PA_ADD_OPTION(BATTLE_COUNT);
            PA_ADD_OPTION(BATTLE_APP);
            PA_ADD_OPTION(BATTLE_GIVE_UP);
            PA_ADD_OPTION(HEAT_PAUSE);
            PA_ADD_OPTION(LIVE_LOOK);
            break;
        }
        //  The phone itself, live, under the options: a click is a tap, a drag a swipe.
        PA_ADD_STATIC(PHONE_VIEW);
    }

    virtual std::string check_validity() const override{
        if (m_preset.choose && !SPIN_ON && !CATCH_ON && !GIFTS_OPEN && !GIFTS_SEND && !ROCKET_ON && !QUESTS_ON){
            return "Choose at least one thing to do: spin, catch, gifts, Team GO Rocket or the GO Pass.";
        }
        if (m_preset.gifts && !GIFTS_OPEN && !GIFTS_SEND){
            return "Choose to open gifts, to send gifts, or both.";
        }
        if (m_preset.choose && (bool)BATTLE_AUTO && !SCHEDULE_ON){
            return "The GO Battle League battles are fought at the start of a run: switch on \"Every Pokémon GO app\" as well.";
        }
        if (daily_on() && !time_pattern().match(QString::fromStdString(std::string(DAILY_TIME)).trimmed()).hasMatch()){
            return "The daily start must be a time as HH:MM, like 08:00.";
        }
        if (has_battle_options()){
            if (!league_pattern().match(league()).hasMatch()){
                return "The league must be a name like Great League (letters, digits, spaces, up to 40).";
            }
            if (!app_pattern().match(app()).hasMatch()){
                return "The Pokémon GO app must be empty (the Play Store app) or a name like com.nianticlabs.pokemongo.ares.";
            }
        }
        return std::string();
    }

    //  What the bot is asked to do.
    MobileBotStart settings() const{
        MobileBotStart start;
        auto add = [&](const char* key, bool on){
            start.options.emplace_back(QString::fromLatin1(key), on);
        };
        switch (m_preset.kind){
        case Kind::SERVICE:{
            const bool spin = m_preset.choose ? (bool)SPIN_ON : m_preset.spin;
            const bool catching = m_preset.choose ? (bool)CATCH_ON : m_preset.catching;
            const bool chosen = m_preset.choose;
            const bool daily = daily_on();
            add("spin", spin);
            add("catch", catching);
            add("gifts_open", m_preset.gifts && (bool)GIFTS_OPEN);
            add("gifts_send", m_preset.gifts && (bool)GIFTS_SEND);
            add("daily_cycle", daily);
            add("rocket_fight", m_preset.rocket || (chosen && (bool)ROCKET_ON));
            add("quests", m_preset.quests || (chosen && (bool)QUESTS_ON));
            add("curveball", catching && (bool)CURVEBALL);
            add("fast_catch", catching && (bool)FAST_CATCH);
            add("buddy", catching && (bool)BUDDY);
            add("spin_only_when_full", catching && spin && (bool)SPIN_ONLY_WHEN_FULL);
            add("close_when_full", (bool)CLOSE_WHEN_FULL);
            add("bag_clean", (bool)BAG_CLEAN);
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            add("fast_look", (bool)FAST_LOOK);
            add("battle", battles_on());
            add("battle_give_up", !has_battle_options() || (bool)BATTLE_GIVE_UP);
            add("teams_weekly", daily_on() && (bool)TEAMS_WEEKLY);
            if (catching){
                start.throw_target = QString::fromLatin1(throw_slug(THROW_TARGET.get()));
            }
            if (daily){
                start.daily_time = QString::fromStdString(std::string(DAILY_TIME)).trimmed();
                start.daily_max_min = (int)DAILY_MAX_MIN.current_value();
                start.daily_now = (bool)DAILY_NOW;
            }
            break;
        }
        case Kind::BATTLES:
            add("battle", true);
            add("battle_give_up", (bool)BATTLE_GIVE_UP);
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            break;
        case Kind::TEAMS:
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            break;
        case Kind::PART:
            add("battle_give_up", (bool)BATTLE_GIVE_UP);
            add("heat_pause", (bool)HEAT_PAUSE);
            add("live_look", (bool)LIVE_LOOK);
            break;
        }
        if (has_battle_options()){
            start.battle_league = league();
            start.battle_app_given = true;
            start.battle_app = app();
            if (m_preset.kind != Kind::TEAMS){
                start.battle_count = (int)BATTLE_COUNT.current_value();
            }
        }
        return start;
    }

    //  For a part of the bot: its key.
    QString part_key() const{
        switch (m_preset.kind){
        case Kind::BATTLES: return "battle_set";
        case Kind::TEAMS:   return QString::fromLatin1(PARTS[(size_t)TEAMS_CHOICE.current_value()].key);
        case Kind::PART:    return QString::fromLatin1(PARTS[(size_t)PART_CHOICE.current_value()].key);
        case Kind::SERVICE: break;
        }
        return QString();
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        GlobalSettings& global = GlobalSettings::instance();
        const QString host = QString::fromStdString(std::string(global.MOBILE_HOST)).trimmed();
        const int port = (int)global.MOBILE_PORT.current_value();
        if (host.isEmpty()){
            throw UserSetupError(env.logger(), "The address of the Raspberry Pi is not set. Open the setup (Settings, \"Open the setup\") and pick the Android phone as the console: it asks for the Raspberry Pi.");
        }
        const MobileAgent agent(host, port, mobile_token());
        //  GO Battle League is played against real people: the biggest risk of a ban, and not for a stream.
        if (m_preset.kind == Kind::BATTLES || battles_on()){
            env.log(
                "GO Battle League is played against real trainers. Niantic's Terms of Service forbid a bot, and a bot in "
                "battles against other players is the likeliest to be reported and banned: use an account you can afford "
                "to lose. Do not show this on a stream: Twitch does not allow cheating in online games either.",
                COLOR_ORANGE
            );
        }
        if (m_preset.kind == Kind::BATTLES && PLAYER == Player::AIPLAYSALL){
            run_battles(env, scope, host, port);
            return;
        }
        if (claude_can_play(m_preset) && PLAYER == Player::AIPLAYSALL){
            run_play(env, scope, host, port);
            return;
        }
        if (m_preset.kind == Kind::PART && PLAYER == Player::AIPLAYSALL){
            run_chapter(env, scope, host, port);
            return;
        }
        if (m_preset.kind == Kind::TEAMS && PLAYER == Player::AIPLAYSALL){
            run_teams(env, scope, host, port);
            return;
        }
        //  Stopping a test waits for the game to be back on the map: that takes longer than a tap.
        const MobileAgent patient(host, port, mobile_token(), 60000);
        const std::string where = host.toStdString() + ":" + std::to_string(port);

        QString error;
        MobileBotState state;
        if (!agent.bot_state(state, 5, &error)){
            throw UserSetupError(env.logger(), "Cannot reach the Raspberry Pi at " + where + ": " + error.toStdString());
        }
        if (!state.installed){
            throw UserSetupError(
                env.logger(),
                "The Python bot is not installed on the Raspberry Pi. Choose AIPlaysAll under Who plays (nothing to install), "
                "or install the bot on the Pi with  bash Mobile/install.sh."
            );
        }
        if (state.test.running){
            throw UserSetupError(
                env.logger(),
                "A test of the bot runs already (" + state.test.title.toStdString() + "): stop it first (in the web interface of the bot, or run this program and press Stop)."
            );
        }
        //  Only what the bot writes from now on is shown.
        QString last = state.log.isEmpty() ? QString() : state.log.back();

        if (m_preset.kind == Kind::SERVICE){
            run_service(env, scope, agent, patient, state, last, where);
        }else{
            run_part(env, scope, agent, patient, state, last, where);
        }
    }

    //  For the test: the switches that the program asks for.
    std::vector<std::pair<std::string, bool>> switches() const{
        std::vector<std::pair<std::string, bool>> list;
        for (const std::pair<QString, bool>& option : settings().options){
            list.emplace_back(option.first.toStdString(), option.second);
        }
        return list;
    }

private:
    bool has_battle_options() const{
        return m_preset.kind != Kind::SERVICE || m_preset.choose;
    }
    //  The daily run: Auto play with "Every Pokémon GO app" (the apps one after the other, from the start time; it was the program Daily run).
    bool daily_on() const{
        return m_preset.kind == Kind::SERVICE && m_preset.choose && (bool)SCHEDULE_ON;
    }
    //  What the clean-up of the bag keeps of the potions, revives, balls and berries ('bag_keep' of the bot: name -> number; 9999 keeps all).
    QString bag_keep() const{
        QJsonObject keep;
        keep[QString::fromUtf8("Potion")] = (int)KEEP_POTION.current_value();
        keep[QString::fromUtf8("Super Potion")] = (int)KEEP_SUPER_POTION.current_value();
        keep[QString::fromUtf8("Hyper Potion")] = (int)KEEP_HYPER_POTION.current_value();
        keep[QString::fromUtf8("Max Potion")] = (int)KEEP_MAX_POTION.current_value();
        keep[QString::fromUtf8("Revive")] = (int)KEEP_REVIVE.current_value();
        keep[QString::fromUtf8("Max Revive")] = (int)KEEP_MAX_REVIVE.current_value();
        keep[QString::fromUtf8("Poké Ball")] = (int)KEEP_POKE.current_value();
        keep[QString::fromUtf8("Great Ball")] = (int)KEEP_GREAT.current_value();
        keep[QString::fromUtf8("Ultra Ball")] = (int)KEEP_ULTRA.current_value();
        keep[QString::fromUtf8("Razz Berry")] = (int)KEEP_RAZZ.current_value();
        keep[QString::fromUtf8("Nanab Berry")] = (int)KEEP_NANAB.current_value();
        keep[QString::fromUtf8("Pinap Berry")] = (int)KEEP_PINAP.current_value();
        keep[QString::fromUtf8("Golden Razz Berry")] = (int)KEEP_GOLDEN_RAZZ.current_value();
        keep[QString::fromUtf8("Silver Pinap Berry")] = (int)KEEP_SILVER_PINAP.current_value();
        return QString::fromUtf8(QJsonDocument(keep).toJson(QJsonDocument::Compact));
    }
    //  GO Battle League battles at the start of the run of each day.
    bool battles_on() const{
        return m_preset.choose && daily_on() && (bool)BATTLE_AUTO;
    }
    QString league() const{
        return QString::fromStdString(std::string(BATTLE_LEAGUE)).trimmed();
    }
    QString app() const{
        return QString::fromStdString(std::string(BATTLE_APP)).trimmed();
    }

    //  The lines of the bot's log after the last one that was shown (all of them when that one is not in
    //  the log any more).
    static void show_new_lines(ProgramEnvironment& env, const MobileBotState& state, QString& last){
        qsizetype from = 0;
        if (!last.isEmpty()){
            for (qsizetype c = state.log.size(); c > 0; c--){
                if (state.log[c - 1] == last){
                    from = c;
                    break;
                }
            }
        }
        for (qsizetype c = from; c < state.log.size(); c++){
            env.log(state.log[c].toStdString());
        }
        if (!state.log.isEmpty()){
            last = state.log.back();
        }
    }

    void run_service(
        ProgramEnvironment& env, CancellableScope& scope,
        const MobileAgent& agent, const MobileAgent& patient,
        MobileBotState& state, QString& last, const std::string& where
    ){
        QString error;
        if (state.running){
            env.log("The bot runs already: it is started again with the options of this program.");
        }
        if (!agent.bot_start(settings(), &error)){
            throw UserSetupError(env.logger(), "The bot could not be started: " + error.toStdString());
        }
        env.log(std::string("The Pokémon GO bot on the Raspberry Pi (") + where + ") is started: " + m_preset.name + ".");

        try{
            int not_running = 0;
            int unreachable = 0;
            while (true){
                scope.wait_for(std::chrono::milliseconds(3000));
                if (!agent.bot_state(state, 80, &error)){
                    if (++unreachable >= 5){
                        throw UserSetupError(
                            env.logger(),
                            "The Raspberry Pi does not answer (" + error.toStdString() + "). The bot may still run there."
                        );
                    }
                    continue;
                }
                unreachable = 0;
                show_new_lines(env, state, last);

                //  The bot ended by itself (the game was closed, the time was up): so does the program.
                not_running = state.running ? 0 : not_running + 1;
                if (not_running >= 2){
                    env.log("The bot has stopped.");
                    return;
                }
            }
        }catch (OperationCancelledException&){
            QString stop_error;
            if (patient.bot_stop(&stop_error)){
                env.log("The bot on the Raspberry Pi is stopped.");
            }else{
                env.log("The bot could not be stopped: " + stop_error.toStdString(), COLOR_RED);
            }
            throw;
        }
    }

    void run_part(
        ProgramEnvironment& env, CancellableScope& scope,
        const MobileAgent& agent, const MobileAgent& patient,
        MobileBotState& state, QString& last, const std::string& where
    ){
        const QString key = part_key();
        QString error;
        //  (The bot's service is stopped by the agent for the test, and set going again by nothing.)
        if (!patient.bot_test(key, settings(), &error)){
            throw UserSetupError(env.logger(), "The part of the bot could not be started: " + error.toStdString());
        }
        env.log("The part \"" + key.toStdString() + "\" of the Pokémon GO bot on the Raspberry Pi (" + where + ") is started: " + m_preset.name + ".");

        try{
            int unreachable = 0;
            while (true){
                scope.wait_for(std::chrono::milliseconds(3000));
                if (!agent.bot_state(state, 80, &error)){
                    if (++unreachable >= 5){
                        throw UserSetupError(
                            env.logger(),
                            "The Raspberry Pi does not answer (" + error.toStdString() + "). The part may still run there."
                        );
                    }
                    continue;
                }
                unreachable = 0;
                show_new_lines(env, state, last);

                if (state.test.key == key && state.test.finished){
                    if (m_preset.kind == Kind::BATTLES){
                        env.log(
                            "Battles today: " + std::to_string(state.battles_won) + " won, " +
                            std::to_string(state.battles_lost) + " lost."
                        );
                    }
                    if (state.test.ok){
                        env.log("The part is done: " + state.test.result.toStdString());
                        return;
                    }
                    throw UserSetupError(env.logger(), "The part of the bot failed: " + state.test.result.toStdString());
                }
                if (state.test.key != key || (!state.test.running && !state.test.finished)){
                    throw UserSetupError(env.logger(), "The part of the bot is gone from the Raspberry Pi (the agent was restarted?).");
                }
            }
        }catch (OperationCancelledException&){
            QString stop_error;
            if (patient.bot_test_stop(&stop_error)){
                env.log("The part of the bot on the Raspberry Pi is stopped.");
            }else{
                env.log("The part could not be stopped: " + stop_error.toStdString(), COLOR_RED);
            }
            throw;
        }
    }

    //  What AIPlaysAll needs to play itself: an agent that is new enough, a phone that answers, Tesseract on this computer, and the Python bot
    //  not playing at the same time.  Returns the tesseract program.
    QString prepare_phone(ProgramEnvironment& env, const QString& address, int port, const QString& token, bool battles, bool catching = false, bool daily = false){
        const MobileAgent agent(address, port, token);
        const MobileAgent patient(address, port, token, 60000);
        const std::string where = address.toStdString() + ":" + std::to_string(port);
        QString error;

        //  The agent must be one that knows the kinds of a tap and the app (0.2.0 and later).
        MobileInfo info;
        if (!agent.info(info, &error)){
            throw UserSetupError(env.logger(), "Cannot reach the Raspberry Pi at " + where + ": " + error.toStdString());
        }
        for (const char* feature : {"tap_kind", "app", "bot_file"}){
            if (!info.features.contains(QString::fromLatin1(feature))){
                throw UserSetupError(
                    env.logger(),
                    "The agent on the Raspberry Pi is too old (" + (info.version.isEmpty() ? std::string("0.1.0") : info.version.toStdString()) +
                    ") for AIPlaysAll to play: on the Pi, in the folder of the clone, run  git pull  and then  bash Mobile/agent/install-agent.sh  "
                    "(the token stays the same). Or choose the Python bot on the Pi under Who plays."
                );
            }
        }
        if (catching && !info.features.contains("touch")){
            throw UserSetupError(
                env.logger(),
                "The agent on the Raspberry Pi is too old (" + info.version.toStdString() + ") for AIPlaysAll to throw a ball (0.2.2 and later): on the "
                "Pi, in the folder of the clone, run  git pull  and then  bash Mobile/agent/install-agent.sh. Or choose the Python bot on the Pi under Who plays."
            );
        }
        if (daily && !info.features.contains("app_list")){
            throw UserSetupError(
                env.logger(),
                "The agent on the Raspberry Pi is too old (" + info.version.toStdString() + ") for AIPlaysAll to play the daily run (0.2.3 and later: it lists the "
                "Pokémon GO apps of the phone): on the Pi, in the folder of the clone, run  git pull  and then  bash Mobile/agent/install-agent.sh. Or choose the "
                "Python bot on the Pi under Who plays."
            );
        }
        if (info.width <= 0 || info.height <= 0){
            throw UserSetupError(env.logger(), "The phone on the Raspberry Pi does not answer (is it on, unlocked, and does adb devices show it?).");
        }
        env.log(
            "The phone: " + info.model.toStdString() + ", Android " + info.android.toStdString() + ", " +
            std::to_string(info.width) + " x " + std::to_string(info.height) + " (agent " + info.version.toStdString() + " at " + where + ")."
        );

        //  The text reader.
        const QString tesseract = PokemonGo::Text::Reader::find_program();
        if (tesseract.isEmpty()){
            throw UserSetupError(
                env.logger(),
                std::string(battles
                    ? "Tesseract is not installed on this computer: AIPlaysAll reads the screens of the battles with it. Install it "
                      "(on Windows the installer of UB Mannheim, into C:\\Program Files\\Tesseract-OCR) and start the program again."
                    : "Tesseract is not installed on this computer: AIPlaysAll reads the text on the screens of the game with it. Install it "
                      "(on Windows the installer of UB Mannheim, into C:\\Program Files\\Tesseract-OCR) and start the program again.")
            );
        }
        env.log("The text reader: " + tesseract.toStdString());

        //  The Python bot must not play at the same time.
        MobileBotState state;
        if (agent.bot_state(state, 1, &error)){
            if (state.test.running){
                env.log("A part of the Python bot runs on the Pi (" + state.test.title.toStdString() + "): it is stopped first.");
                patient.bot_test_stop(&error);
            }
            if (state.running){
                env.log("The Python bot runs on the Pi: it is stopped first (AIPlaysAll plays now).");
                if (!patient.bot_stop(&error)){
                    throw UserSetupError(env.logger(), "The Python bot on the Pi could not be stopped: " + error.toStdString());
                }
            }
        }

        return tesseract;
    }

    //  The models that AIPlaysAll runs come from the Raspberry Pi when this computer does not have them (the Pi makes them
    //  at its first start, Mobile/agent/make-models.sh): nothing to copy by hand.  A failure is said; the caller decides
    //  whether the program can go on without them.
    static void fetch_models(
        ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port, const QString& token, const QString& folder
    ){
        //  A Stop while the phone was looked at ends the start here (it went on for 11 s in v0.2.0.86).
        scope.throw_if_cancelled();
        if (!qEnvironmentVariable("AIPLAYSALL_MODELS").isEmpty()){
            return;
        }
        const QString models = folder + "/models";
        bool all = true;
        for (const QString& name : mobile_model_files()){
            all = all && QFileInfo(models + "/" + name).size() > 0;
        }
        if (all){
            return;
        }
        env.log("Fetching the models of the bot from the Raspberry Pi (about 50 MB, once)...");
        QString message;
        const bool ok = fetch_mobile_models(address, port, token, models, message, [&]{ return scope.cancelled(); });
        scope.throw_if_cancelled();
        if (ok){
            env.log(message.toStdString());
        }else{
            env.log(message.toStdString(), COLOR_RED);
        }
    }

    //  The options of the phone for AIPlaysAll: the folder of the bot and the models in it.
    PokemonGo::Phone::Options phone_options(const QString& tesseract, const QString& folder){
        PokemonGo::Phone::Options options;
        options.video = (bool)LIVE_LOOK;
        options.give_up = (bool)BATTLE_GIVE_UP;
        options.league = league();
        options.folder = folder;
        options.tesseract = tesseract;
        if (!app().isEmpty()){
            options.package = app();
        }
        options.test_logs = QString::fromStdString(RUNTIME_BASE_PATH()) + "Debug";
        options.models = qEnvironmentVariable("AIPLAYSALL_MODELS");
        if (options.models.isEmpty() && QDir(folder + "/models").exists()){
            options.models = folder + "/models";
        }
        return options;
    }

    //  Spin PokéStops, catch Pokémon and do the gifts with AIPlaysAll itself (the steps of gamebot.py ported to C++, over the agent).  Experimental.
    void run_play(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        const QString token = mobile_token();
        const MobileBotStart start = settings();
        bool catching = false;
        for (const std::pair<QString, bool>& option : start.options){
            catching = catching || (option.first == "catch" && option.second);
        }
        const QString tesseract = prepare_phone(env, address, port, token, false, catching, daily_on());
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        fetch_models(env, scope, address, port, token, folder);
        const PokemonGo::Phone::Options options = phone_options(tesseract, folder);
        if (options.models.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll needs the models of the bot to see the map and the PokéStops (" + folder.toStdString() + "/models, the ONNX "
                "files). AIPlaysAll fetches them from the Raspberry Pi, which makes them at its first start: see the line about the models above."
            );
        }
        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (!phone.has_models()){
            throw UserSetupError(env.logger(), "The models of " + options.models.toStdString() + " cannot be used: see the log above.");
        }
        scope.throw_if_cancelled();
        PokemonGo::Bot::Switches switches;
        for (const std::pair<QString, bool>& option : start.options){
            switches[option.first] = option.second;
        }
        PokemonGo::Bot::Texts texts;
        if (!start.throw_target.isEmpty()){
            texts["throw_target"] = start.throw_target;
        }
        if (m_preset.choose){
            texts["bag_keep"] = bag_keep();             //  what a clean-up of the bag keeps of the balls and berries (bag_rules.py)
        }
        if (daily_on()){
            //  The daily run: when it starts, how long it may take, whether it begins at once, and what the battles are.
            texts["daily_time"] = start.daily_time;
            texts["daily_max_min"] = QString::number(start.daily_max_min);
            texts["daily_force"] = start.daily_now ? "button" : "start";
            if (start.battle_app_given){
                texts["battle_app"] = start.battle_app;
            }
            if (!start.battle_league.isEmpty()){
                texts["battle_league"] = start.battle_league;
            }
            if (start.battle_count > 0){
                texts["battle_count"] = QString::number(start.battle_count);
            }
        }
        //  The events of the game (only here: the bot on the Pi does not know them).  Not one of start.options, which go to the Pi.
        switches["events"] = daily_on() && (bool)EVENTS_ON;
        PokemonGo::Events::Calendar calendar(
            [&](const QString& url){
                try{
                    return QByteArray::fromStdString(FileDownloader::download_file(env.logger(), url.toStdString(), std::chrono::seconds(20)));
                }catch (const OperationFailedException& e){
                    throw std::runtime_error(e.message());     //  (Calendar knows std::exception)
                }
            },
            folder,
            [&](const QString& line){ env.log(line.toStdString()); }
        );
        PokemonGo::Teams::PvPoke pvpoke = make_pvpoke(env, folder);
        PokemonGo::Bot::PhoneBot bot(phone, switches, texts, folder);
        bot.set_events(&calendar);
        bot.set_pvpoke(&pvpoke);
        if (switches["heat_pause"] && !phone.reads_heat()){
            env.log(
                "The agent on the Raspberry Pi is older than 0.2.4 and cannot tell the temperatures: AIPlaysAll plays without a pause when the phone "
                "or the Pi gets hot. On the Pi, in the folder of the clone, run  git pull  and then  bash Mobile/agent/install-agent.sh.",
                COLOR_RED
            );
        }
        std::string does;
        const auto add_part = [&](const char* part){
            does += (does.empty() ? "" : ", ") + std::string(part);
        };
        if (switches["daily_cycle"]){
            add_part(("plays the daily run (from " + std::string(DAILY_TIME) + ", at most " + std::to_string(DAILY_MAX_MIN.current_value()) +
                " min, the apps of the phone one after the other)").c_str());
        }
        if (switches["events"]){
            add_part("also plays during Community Day and Spotlight Hour (the calendar of LeekDuck)");
        }
        if (switches["battle"]){
            add_part("fights GO Battle League battles first");
        }
        if (switches["spin"]){
            add_part("spins the PokéStops");
        }
        if (switches["catch"]){
            add_part("catches the Pokémon");
        }
        if (switches["gifts_open"]){
            add_part("opens the gifts");
        }
        if (switches["gifts_send"]){
            add_part("sends gifts");
        }
        if (switches["rocket_fight"]){
            add_part("battles Team GO Rocket");
        }
        if (switches["quests"]){
            add_part("claims the GO Pass rewards");
        }
        if (switches["bag_clean"]){
            add_part("cleans a full bag");
        }
        if (switches["daily_cycle"] && switches["teams_weekly"]){
            add_part("keeps the teams of each app up to date once a week");
        }
        env.log("AIPlaysAll itself " + does + " (experimental).");
        try{
            PokemonGo::Bot::run(bot);
        }catch (const PokemonGo::Flow::Interrupted&){
            env.log("Stopped " + bot.counts().toStdString() + ".");
            scope.throw_if_cancelled();
            //  The bot stopped itself (e.g. the storage and the bag are full and the game was closed): the log says why.
            //  That is the end of the run, not an error.
            return;
        }
    }

    //  One part of the bot on its own, run by AIPlaysAll itself (Chapter::run of AIPlaysAll_PokemonGoChapter, the C++ port of run_chapter() of gamebot.py).
    //  Experimental.  The parts that need the live video, the Pokémon of the person or the storage stay with the Python bot on the Pi.
    void run_chapter(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        const QString key = part_key();
        if (PokemonGo::Chapter::find(key) == nullptr){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll cannot run the part \"" + key.toStdString() + "\" itself yet (it can run: " + PokemonGo::Chapter::keys().toStdString() +
                "; the battles are the program GO Battle League). Choose the Python bot on the Raspberry Pi under Who plays."
            );
        }
        const QString token = mobile_token();
        //  The parts that throw a ball need the touch of the agent (0.2.2).
        const bool throwing = key == "play" || key == "catch" || key == "throw" || key == "rocket";
        const QString tesseract = prepare_phone(env, address, port, token, false, throwing, false);
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        fetch_models(env, scope, address, port, token, folder);
        const PokemonGo::Phone::Options options = phone_options(tesseract, folder);
        if (options.models.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll needs the models of the bot to see the screens of the game (" + folder.toStdString() + "/models, the ONNX "
                "files). AIPlaysAll fetches them from the Raspberry Pi, which makes them at its first start: see the line about the models above."
            );
        }
        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (!phone.has_models()){
            throw UserSetupError(env.logger(), "The models of " + options.models.toStdString() + " cannot be used: see the log above.");
        }
        scope.throw_if_cancelled();
        PokemonGo::Bot::Switches switches;
        for (const std::pair<QString, bool>& option : settings().options){
            switches[option.first] = option.second;
        }
        PokemonGo::Bot::PhoneBot bot(phone, switches, PokemonGo::Bot::Texts(), folder);
        env.log("The part \"" + key.toStdString() + "\" of the Pokémon GO bot, run by AIPlaysAll itself (experimental): " + m_preset.name + ".");
        const PokemonGo::Chapter::Result result = PokemonGo::Chapter::run(bot, key);
        scope.throw_if_cancelled();
        if (!result.ok){
            throw UserSetupError(env.logger(), "The part of the bot failed: " + result.how.toStdString());
        }
        env.log("The part is done: " + result.how.toStdString());
    }

    //  PvPoke's species, formats and rankings (github.com/pvpoke/pvpoke), downloaded at most once a day into the folder of the bot.
    PokemonGo::Teams::PvPoke make_pvpoke(ProgramEnvironment& env, const QString& folder){
        return PokemonGo::Teams::PvPoke(
            [&env](const QString& url){
                try{
                    return QByteArray::fromStdString(FileDownloader::download_file(env.logger(), url.toStdString(), std::chrono::seconds(60)));
                }catch (const OperationFailedException& e){
                    throw std::runtime_error(e.message());
                }
            },
            folder + "/pvpoke",
            [&env](const QString& line){ env.log(line.toStdString()); }
        );
    }

    //  Your Pokémon and teams, run by AIPlaysAll itself (AIPlaysAll_PokemonGoTeams, the C++ port of the steps of gamebot.py): the leagues, the
    //  tags, the scan of the storage, the teams (AIPlaysAll_PokemonGoCollection), their moves and tags, and the weekly round.  The collection
    //  and the teams of each app are files in the folder of the bot; the team of the battles becomes its battle_team.json.  Experimental.
    void run_teams(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        const QString key = part_key();
        const QString token = mobile_token();
        const QString tesseract = prepare_phone(env, address, port, token, false, false, false);
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        fetch_models(env, scope, address, port, token, folder);
        const PokemonGo::Phone::Options options = phone_options(tesseract, folder);
        if (options.models.isEmpty()){
            throw UserSetupError(
                env.logger(),
                "AIPlaysAll needs the models of the bot to see the screens of the game (" + folder.toStdString() + "/models, the ONNX "
                "files). AIPlaysAll fetches them from the Raspberry Pi, which makes them at its first start: see the line about the models above."
            );
        }
        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        if (!phone.has_models()){
            throw UserSetupError(env.logger(), "The models of " + options.models.toStdString() + " cannot be used: see the log above.");
        }
        if (!app().isEmpty()){
            phone.set_package(app());
        }
        scope.throw_if_cancelled();
        PokemonGo::Teams::PvPoke pvpoke = make_pvpoke(env, folder);
        if (pvpoke.table().empty()){
            throw UserSetupError(env.logger(), "PvPoke's list of Pokémon cannot be downloaded (raw.githubusercontent.com) and there is no copy of an earlier day: the teams need it.");
        }
        PokemonGo::Bot::Switches switches;
        for (const std::pair<QString, bool>& option : settings().options){
            switches[option.first] = option.second;
        }
        PokemonGo::Bot::Texts texts;
        texts["battle_app"] = app();
        texts["battle_league"] = league();
        PokemonGo::Bot::PhoneBot bot(phone, switches, texts, folder);
        bot.set_pvpoke(&pvpoke);
        const PokemonGo::Teams::Stop stop = [&]{ return scope.cancelled(); };
        env.log("Your Pokémon and teams, run by AIPlaysAll itself (experimental): \"" + key.toStdString() + "\" for " +
                bot.package().toStdString() + ". The files are in " + folder.toStdString() + ".");
        QString how;
        bool ok = true;
        try{
            if (key == "leagues"){
                const std::vector<PokemonGo::Collection::League> got = PokemonGo::Teams::read_leagues(bot);
                QStringList said;
                for (const PokemonGo::Collection::League& lg : got){
                    said << QString("%1 (max CP %2, PvPoke %3)").arg(lg.title).arg(lg.cap).arg(lg.cup);
                }
                ok = !got.empty();
                how = said.isEmpty() ? QString("the leagues were not read") : said.join("; ");
            }else if (key == "tags"){
                const std::vector<PokemonGo::Collection::League> got = PokemonGo::Teams::read_leagues(bot);
                const QStringList made = got.empty() ? QStringList() : PokemonGo::Teams::make_league_tags(bot, got);
                ok = !got.empty() && (size_t)made.size() == got.size();
                how = made.isEmpty() ? QString("no tags made") : "tags: " + made.join(", ");
            }else if (key == "scan_test" || key == "scan" || key == "scan_new"){
                const int n = PokemonGo::Teams::scan_collection(
                    bot, key == "scan_test" ? std::optional<int>(5) : std::nullopt, key == "scan_new" ? QString("age0-7") : QString(), stop
                );
                ok = n > 0;
                how = QString("%1 Pokémon scanned (%2)").arg(n).arg(bot.package());
            }else if (key == "scan_flags"){
                QStringList said;
                for (const char* flag : {"shadow", "lucky", "purified"}){
                    said << QString("%1 %2").arg(flag).arg(PokemonGo::Teams::scan_collection(bot, std::nullopt, QString(), stop, QString::fromLatin1(flag)));
                }
                how = said.join(", ");
            }else if (key == "check_team"){
                const int n = PokemonGo::Teams::check_team(bot, stop);
                ok = n > 0;
                how = QString("moves and candy read of %1 Pokémon; the teams were made again").arg(n);
            }else if (key == "tag_teams"){
                const int n = PokemonGo::Teams::tag_team_members(bot, bot.load_teams());
                ok = n > 0;
                how = QString("%1 Pokémon tagged").arg(n);
            }else if (key == "refresh"){
                ok = PokemonGo::Teams::teams_refresh(bot, stop);
                how = ok ? QString("the weekly round is done") : QString("the leagues were not read");
            }else if (key == "teams"){
                QJsonObject c = bot.load_collection();
                if (c.value("leagues").toArray().isEmpty()){
                    PokemonGo::Teams::read_leagues(bot);
                    c = bot.load_collection();
                }
                bot.make_teams(c);
                const QJsonObject t = bot.load_teams();
                bot.write_battle_team(t);
                const QJsonObject all = t.value("teams").toObject();
                for (const QString& title : PokemonGo::Teams::team_titles(t)){
                    QStringList members;
                    for (const QJsonValue& v : all.value(title).toObject().value("team").toArray()){
                        const QJsonObject e = v.toObject();
                        const QJsonObject m = e.value("mon").toObject();
                        const QJsonObject ev = e.value("eval").toObject();
                        members << QString("%1 %2 CP %3 -> %4 CP %5").arg(e.value("role").toString(), m.value("name").toString())
                            .arg(m.value("cp").toInt()).arg(ev.value("form_name").toString()).arg(ev.value("cp").toInt());
                    }
                    QStringList reserves;
                    for (const QJsonValue& v : all.value(title).toObject().value("reserves").toArray()){
                        reserves << v.toObject().value("mon").toObject().value("name").toString();
                    }
                    env.log(("teams: " + title + ": " + members.join(", ") + (reserves.isEmpty() ? QString() : " | reserves: " + reserves.join(", "))).toStdString());
                }
                ok = !all.isEmpty();
                how = ok ? QString("the teams are made") : QString("no teams: scan your Pokémon first");
            }else{
                throw UserSetupError(env.logger(), "AIPlaysAll does not know the step \"" + key.toStdString() + "\".");
            }
        }catch (const PokemonGo::Flow::Interrupted&){
            scope.throw_if_cancelled();
            throw;
        }catch (const std::runtime_error& e){
            scope.throw_if_cancelled();
            throw UserSetupError(env.logger(), std::string("Your Pokémon and teams stopped: ") + e.what());
        }
        scope.throw_if_cancelled();
        if (!ok){
            throw UserSetupError(env.logger(), "Your Pokémon and teams: " + how.toStdString());
        }
        env.log("Done: " + how.toStdString());
    }

    //  GO Battle League, played by AIPlaysAll itself (Flow::battle_run of AIPlaysAll_PokemonGoFlow, the C++ port of
    //  gamebot.battle_run): the agent on the Pi gives the picture and the taps, nothing more.
    void run_battles(ProgramEnvironment& env, CancellableScope& scope, const QString& address, int port){
        const QString token = mobile_token();
        const MobileAgent agent(address, port, token);
        QString error;
        const QString tesseract = prepare_phone(env, address, port, token, true);

        //  The folder of what the battles learn, and the team: taken from the bot on the Pi when it has them.
        const QString folder = QString::fromStdString(USER_FILE_PATH()) + "PokemonGo";
        QDir().mkpath(folder);
        for (const char* name : {"battle_team.json", "battle_seen.json", "battle_minigame.json"}){
            const QString file = folder + "/" + name;
            const bool team = std::string(name) == "battle_team.json";
            if (!team && QFile::exists(file)){
                continue;                   //  (what was learned here is kept; the Pi's copy is only a start)
            }
            if (team && QFile::exists(file) && QFile::exists(PokemonGo::Teams::teams_file(folder, app()))){
                env.log("The battle team of " + folder.toStdString() + " is used: AIPlaysAll made it from your Pokémon (Your Pokémon and teams).");
                continue;
            }
            QByteArray data;
            bool found = false;
            if (!agent.bot_file(QString::fromLatin1(name), data, found, &error)){
                env.log(std::string("The bot's ") + name + " could not be read from the Pi: " + error.toStdString(), COLOR_ORANGE);
                continue;
            }
            if (!found){
                if (team){
                    env.log(QFile::exists(file)
                        ? "The Pi has no battle_team.json: the one of " + folder.toStdString() + " is used."
                        : std::string("The Pi has no battle_team.json (the program Your Pokémon and teams makes one): the preset team is used."));
                }
                continue;
            }
            QFile out(file);
            if (out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(data) == data.size()){
                env.log(std::string("Taken from the Pi: ") + name);
            }
        }

        fetch_models(env, scope, address, port, token, folder);
        const PokemonGo::Phone::Options options = phone_options(tesseract, folder);
        if (options.models.isEmpty()){
            env.log("No models of the screen classifier (" + folder.toStdString() + "/models): a Pokémon to catch as a reward is not recognised.", COLOR_ORANGE);
        }

        PokemonGo::Phone::AgentHost phone(
            address, port, token, options,
            [&](const QString& line){ env.log(line.toStdString()); },
            [&]{ return scope.cancelled(); }
        );
        std::vector<PokemonGo::Battle::Mon> team;
        try{
            team = phone.load_team();
        }catch (const std::exception& e){
            throw UserSetupError(env.logger(), std::string("The team (battle_team.json) cannot be fought with: ") + e.what());
        }
        QStringList names;
        QStringList labels;
        for (const PokemonGo::Battle::Mon& mon : team){
            names << mon.name;
            labels << mon.label();
        }
        int won = 0;
        int lost = 0;
        PokemonGo::Phone::Hooks hooks;
        hooks.day_count = [&](const QString& key){
            (key == "won" ? won : lost)++;
            return QString("(this run: %1 won, %2 lost)").arg(won).arg(lost);
        };
        hooks.team_names = [names]{ return names; };
        phone.set_hooks(hooks);

        const int count = (int)BATTLE_COUNT.current_value();
        env.log(QString("battle: %1 battle(s) in '%2' with %3").arg(count).arg(league(), labels.join(", ")).toStdString());
        PokemonGo::Flow::Run run;
        try{
            run = PokemonGo::Flow::battle_run(phone, team, count);
        }catch (const PokemonGo::Flow::Interrupted&){
            scope.throw_if_cancelled();
            throw;
        }catch (const std::runtime_error& e){
            scope.throw_if_cancelled();
            throw UserSetupError(env.logger(), std::string("The battles stopped: ") + e.what());
        }
        scope.throw_if_cancelled();
        env.log(
            "Battles: " + std::to_string(run.fought) + " fought, " + std::to_string(run.wins) + " won" +
            (run.catch_reward.value_or(false) ? " - a Pokémon of the rewards is waiting to be caught" : "") +
            (run.done_today ? " - the battles are done for today" : "") + "."
        );
        if (run.fought == 0){
            throw UserSetupError(env.logger(), "No battle was fought: see the log above (the pictures are in " + folder.toStdString() + "/pictures).");
        }
    }

    const Preset& m_preset;
    StaticTextOption SETUP_TEXT;
    StaticTextOption GUIDE_TEXT;
    PhoneViewOption PHONE_VIEW;
    IntegerEnumDropdownOption PART_CHOICE;
    IntegerEnumDropdownOption TEAMS_CHOICE;
    BooleanCheckBoxOption BATTLE_AUTO;
    BooleanCheckBoxOption SCHEDULE_ON;
    BooleanCheckBoxOption TEAMS_WEEKLY;
    StringOption BATTLE_LEAGUE;
    SimpleIntegerOption<uint32_t> BATTLE_COUNT;
    StringOption BATTLE_APP;
    EnumDropdownOption<Player> PLAYER;
    BooleanCheckBoxOption BATTLE_GIVE_UP;
    EnumDropdownOption<Throw> THROW_TARGET;
    BooleanCheckBoxOption CURVEBALL;
    BooleanCheckBoxOption FAST_CATCH;
    BooleanCheckBoxOption BUDDY;
    BooleanCheckBoxOption SPIN_ON;
    BooleanCheckBoxOption CATCH_ON;
    BooleanCheckBoxOption ROCKET_ON;
    BooleanCheckBoxOption QUESTS_ON;
    BooleanCheckBoxOption SPIN_ONLY_WHEN_FULL;
    BooleanCheckBoxOption GIFTS_OPEN;
    BooleanCheckBoxOption GIFTS_SEND;
    StringOption DAILY_TIME;
    SimpleIntegerOption<uint32_t> DAILY_MAX_MIN;
    BooleanCheckBoxOption DAILY_NOW;
    BooleanCheckBoxOption EVENTS_ON;
    BooleanCheckBoxOption CLOSE_WHEN_FULL;
    BooleanCheckBoxOption BAG_CLEAN;
    StaticTextOption KEEP_TEXT;
    SimpleIntegerOption<uint32_t> KEEP_POTION;
    SimpleIntegerOption<uint32_t> KEEP_SUPER_POTION;
    SimpleIntegerOption<uint32_t> KEEP_HYPER_POTION;
    SimpleIntegerOption<uint32_t> KEEP_MAX_POTION;
    SimpleIntegerOption<uint32_t> KEEP_REVIVE;
    SimpleIntegerOption<uint32_t> KEEP_MAX_REVIVE;
    SimpleIntegerOption<uint32_t> KEEP_POKE;
    SimpleIntegerOption<uint32_t> KEEP_GREAT;
    SimpleIntegerOption<uint32_t> KEEP_ULTRA;
    SimpleIntegerOption<uint32_t> KEEP_RAZZ;
    SimpleIntegerOption<uint32_t> KEEP_NANAB;
    SimpleIntegerOption<uint32_t> KEEP_PINAP;
    SimpleIntegerOption<uint32_t> KEEP_GOLDEN_RAZZ;
    SimpleIntegerOption<uint32_t> KEEP_SILVER_PINAP;
    BooleanCheckBoxOption HEAT_PAUSE;
    BooleanCheckBoxOption LIVE_LOOK;
    BooleanCheckBoxOption FAST_LOOK;
};

std::unique_ptr<ComputerProgramInstance> GoProgram_Descriptor::make_instance() const{
    return std::make_unique<GoProgram>(m_preset);
}


//  A Poké Ball on the blue and the red of the cartridge's label (the label takes
//  those colors itself, AIPlaysAll_Home.cpp): the picture is the ball alone.
ImageRGB32 pokemon_go_picture(){
    QImage image(256, 128, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QPointF center(128, 64);
        const double radius = 52;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0xff, 0xff, 0xff));
        painter.drawEllipse(center, radius, radius);
        //  The red half.
        painter.setBrush(QColor(0xe6, 0x39, 0x46));
        painter.drawChord(QRectF(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius), 0, 180 * 16);
        //  The band and the button.
        painter.setBrush(QColor(0x22, 0x25, 0x30));
        painter.drawRect(QRectF(center.x() - radius, center.y() - 5, 2 * radius, 10));
        painter.drawEllipse(center, 17, 17);
        painter.setBrush(QColor(0xff, 0xff, 0xff));
        painter.drawEllipse(center, 10, 10);
        //  The outline.
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0x22, 0x25, 0x30), 5));
        painter.drawEllipse(center, radius, radius);
    }
    return QImage_to_ImageRGB32(std::move(image));
}


}   //  namespace


PokemonGoList::PokemonGoList()
    : PanelListDescriptor(Pokemon::STRING_POKEMON + " GO")
{
    m_icon = pokemon_go_picture();
}

std::vector<PanelEntry> PokemonGoList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- " + Pokemon::STRING_POKEMON + " GO ----");
    for (const Preset& preset : PRESETS){
        ret.emplace_back(std::make_unique<GoProgram_Descriptor>(preset));
    }
    //  Claude plays the game toward a goal (AIPlaysAll_Android.cpp).
    ret.emplace_back(Android::make_pokemon_go_claude_plays());
    return ret;
}

size_t pokemon_go_program_count(){
    return PRESET_COUNT;
}

std::vector<std::string> pokemon_go_part_keys(){
    std::vector<std::string> keys;
    for (const Part& part : PARTS){
        keys.emplace_back(part.key);
    }
    return keys;
}

std::vector<std::pair<std::string, bool>> pokemon_go_switches(const std::string& program){
    for (const Preset& preset : PRESETS){
        if (program == preset.name){
            return GoProgram(preset).switches();
        }
    }
    return {};
}


}
}
}
