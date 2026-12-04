#include "console/ProcessScreen.h"
#include "console/ConsoleUI.h"
#include "util/Timestamp.h"

#include <algorithm>
#include <cctype>
#include <sstream>

ProcessScreen::ProcessScreen(std::shared_ptr<Process> p) : process(std::move(p)) {}

void ProcessScreen::run() {
    ConsoleUI::clearScreen();
    processSmi();

    while (true) {
        ConsoleUI::printPrompt();
        std::string input;
        if (!ConsoleUI::readLine(input)) return;

        // First word only, case-insensitive, '_' == '-' (same rules as the main menu).
        std::istringstream iss(input);
        std::string cmd;
        if (!(iss >> cmd)) continue;                           // blank line
        std::transform(cmd.begin(), cmd.end(), cmd.begin(),
                       [](unsigned char c) { return static_cast<char>(c == '_' ? '-' : std::tolower(c)); });

        if      (cmd == "exit")        return;
        else if (cmd == "process-smi") processSmi();
        else                           ConsoleUI::println("Unknown command: " + input);
    }
}

void ProcessScreen::processSmi() {
    ConsoleUI::println();
    ConsoleUI::println("Process name: " + process->getName());
    ConsoleUI::println("ID: " + std::to_string(process->getId()));
    ConsoleUI::println("Memory size: " + std::to_string(process->getMemorySize()) + " bytes");
    ConsoleUI::println("Logs:");
    for (const auto& log : process->getLogs()) {
        ConsoleUI::println("(" + log.timestamp + ") Core:" + std::to_string(log.coreId) +
                           " \"" + log.message + "\"");
    }
    ConsoleUI::println();

    if (process->isTerminated()) {
        ConsoleUI::println("Process " + process->getName() +
                           " shut down due to memory access violation error that occurred at " +
                           process->getViolationTime() + ". " +
                           Timestamp::hex(process->getViolationAddress()) + " invalid.");
    } else if (process->isFinished()) {
        ConsoleUI::println("Finished!");
    } else {
        ConsoleUI::println("Current instruction line: " + std::to_string(process->getCurrentLine()));
        ConsoleUI::println("Lines of code: " + std::to_string(process->getTotalLines()));
    }
    ConsoleUI::println();
}
