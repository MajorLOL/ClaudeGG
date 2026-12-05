/*  AIPlaysAll AI Plays: taking over with the keyboard, in a program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What a program in which Claude plays needs for the user to take the
 *  controller with the keyboard (ClaudePlays_Takeover.h): the two options
 *  (seconds for the controller to go back by itself, and the button that
 *  gives it back), and while a session runs, the listener on the console's
 *  keyboard input. Shared by AI Plays of every game, FireRed/LeafGreen's AI
 *  Plays and the detours of a Twitch stream in the AutoStory.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_KeyboardTakeover_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_KeyboardTakeover_H

#include <mutex>
#include "Common/Cpp/Options/ButtonOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "ClaudePlays_Takeover.h"

namespace PokemonAutomation{

class Logger;

namespace AIPlaysAll{
namespace ClaudePlays{


//  The options. A program adds both (add_option(TAKEOVER.GIVE_BACK_SECONDS,
//  "GIVE_BACK_SECONDS"), the same for GIVE_BACK).
class TakeoverOptions : public ButtonListener{
public:
    TakeoverOptions();
    ~TakeoverOptions();

    SimpleIntegerOption<uint32_t> GIVE_BACK_SECONDS;
    ButtonOption GIVE_BACK;

    //  "Give control back to Claude".
    virtual void on_press(ButtonCell& button) override;

private:
    friend class KeyboardTakeover;
    //  The session's, while one runs.
    std::mutex m_lock;
    Takeover* m_takeover = nullptr;
};


//  While a session runs: the user's keys take the controller. The program
//  gives takeover() to its host (Host::takeover()) and to its console.
class KeyboardTakeover final : private GameConsole::ConsoleSystemSession::Listener{
public:
    //  "open_keyboard": the program does not let the keyboard work the
    //  controller while it runs (the AutoStory): it does until this ends.
    KeyboardTakeover(
        Logger& logger, GameConsole::ConsoleSystemSession& session,
        TakeoverOptions& options, bool open_keyboard = false
    );
    ~KeyboardTakeover();

    Takeover& takeover(){
        return m_takeover;
    }

private:
    virtual void on_controller_input(const ControllerInputState& state) override;

    Logger& m_logger;
    GameConsole::ConsoleSystemSession& m_session;
    TakeoverOptions& m_options;
    Takeover m_takeover;
    bool m_opened = false;
    bool m_was_open = false;
};



}
}
}
#endif
