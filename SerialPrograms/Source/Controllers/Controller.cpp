/*  Controller
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/ListenerSet.h"
#include "Common/Cpp/RecursiveThrottler.h"
#include "Common/Cpp/Containers/Pimpl.tpp"
#include <cstring>
#include "NullController.h"
#include "Controller.h"

namespace PokemonAutomation{




struct AbstractController::Data{
    RecursiveThrottler recursive_throttler;
    ListenerSet<InputSniffer> input_sniffers;
};
void AbstractController::add_input_sniffer(InputSniffer& listener){
    m_data->input_sniffers.add(listener);
}
void AbstractController::remove_input_sniffer(InputSniffer& listener){
    m_data->input_sniffers.remove(listener);
}
void AbstractController::on_command_input(WallClock timestamp, const ControllerState& state){
    m_data->input_sniffers.run_method(&InputSniffer::on_command_input, timestamp, state);
}


AbstractController::AbstractController()
    : m_data(CONSTRUCT_TOKEN)
{}
AbstractController::~AbstractController() = default;


RecursiveThrottler& AbstractController::logging_throttler(){
    return m_data->recursive_throttler;
}


void AbstractController::throw_bad_cast(const char* desired_typename){
    //  AIPlaysAll: with no controller at all the message named "(none)" as the
    //  wrong kind, which did not say what to do. A board falls back to no
    //  controller when the console goes off or to sleep, so say that.
    if (std::strcmp(name(), NullController::NAME) == 0){
        throw UserSetupError(
            logger(),
            std::string("No controller is chosen:\n\n") +
            "This program needs a " + desired_typename + ", but the board is not a controller now.\n\n"
            "This happens when the console was turned off or went to sleep: the board then stops being a controller. "
            "Choose the controller again in the box next to the board (below the program), "
            "wait until it says it is connected (press A on the console's \"Change Grip/Order\" screen if it asks to pair), "
            "and press Start again."
        );
    }
    throw UserSetupError(
        logger(),
        std::string("Incompatible Controller:\n\n") +
        "Required:\n    " + desired_typename + "\n"
        "Actual:\n    " + name()
    );
}



}


