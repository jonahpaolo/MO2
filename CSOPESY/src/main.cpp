#include "console/AppContext.h"
#include "console/CommandInterpreter.h"
#include "console/ConsoleUI.h"
#include "console/MainMenu.h"

// The CPU tick loop is started by "initialize" (see Scheduler::clockLoop).
int main() {
    AppContext         ctx;
    CommandInterpreter interpreter(ctx);

    ConsoleUI::printBanner();
    while (ctx.running) {
        ConsoleUI::printPrompt();
        std::string input;
        if (!ConsoleUI::readLine(input)) {
            MainMenu(ctx).exitConsole();
            break;
        }
        interpreter.execute(input);
    }
    return 0;
}
