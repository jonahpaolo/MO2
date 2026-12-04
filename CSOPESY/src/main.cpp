#include "console/AppContext.h"
#include "console/CommandInterpreter.h"
#include "console/ConsoleUI.h"

// The CPU tick loop is started by "initialize" (see Scheduler::clockLoop).
int main() {
    AppContext         ctx;
    CommandInterpreter interpreter(ctx);

    ConsoleUI::printBanner();
    while (ctx.running) {
        ConsoleUI::printPrompt();
        interpreter.execute(ConsoleUI::readLine());
    }
    return 0;
}
