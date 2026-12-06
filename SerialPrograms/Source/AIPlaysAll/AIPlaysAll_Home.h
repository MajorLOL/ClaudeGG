/*  AIPlaysAll Home
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the screens of the window show of the games: the games as the list
 *  of programs has them (the cartridges) and the programs of each, the name
 *  of a game as it is shown, and the colors of its cartridge label. (The
 *  screens themselves are in AIPlaysAll_Setup.h.)
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Home_H
#define PokemonAutomation_AIPlaysAll_Home_H

#include <QColor>
#include <QPixmap>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{


struct HomeGame{
    QString name;           //  As in the list of games.
    QPixmap icon;           //  May be empty.
    int programs = 0;
    bool enabled = true;
    //  The consoles it is for ("switch", "switch2", "mobile", "ps3", "xbox", "retro", "xbox360", "psremote", "xboxremote", "iphone", "psclassic", "wiiu"). Empty: every
    //  console. The page with the games shows only the games of the console
    //  that is in use.
    QStringList consoles;
};

struct HomeProgram{
    int game = 0;           //  Index into the games.
    QString section;        //  The title of its section in the game's list. May be empty.
    QString name;
    QString description;
    QString tag;            //  "beta", "rough", ...; empty for a regular program.
    QString tag_meaning;
    bool runs = true;       //  false: settings ("Game Settings"), nothing to start.
};


//  The name of a game without the series in front of it:
//  "Pokemon FireRed and LeafGreen" becomes "FireRed and LeafGreen".
QString short_game_name(const QString& name);

//  The consoles that a game (by the name of its list) is for: "Pokémon GO" is a
//  game of the phone, "PlayStation 3 games" and "Original Xbox games" (Claude
//  Plays) of those consoles, the others are games of the Nintendo Switch and
//  the Switch 2.
QStringList consoles_of_game(const QString& name);

//  The game is for this console. An empty console (not known yet) shows
//  every game.
bool game_is_for_console(const HomeGame& game, const QString& console_code);

//  The two colors of a game's cartridge label. Games that come as a pair of
//  versions get the colors of both; the others the same color twice.
void game_label_colors(const QString& name, QColor& first, QColor& second);



}
}
#endif
