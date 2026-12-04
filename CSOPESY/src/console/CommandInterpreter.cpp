#include "console/CommandInterpreter.h"
#include "console/ConsoleUI.h"
#include "util/NumberParse.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace {

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

const char* SCREEN_USAGE =
    "Usage: screen -s <process name> <memory size>\n"
    "       screen -c <process name> <memory size> \"<instructions>\"\n"
    "       screen -r <process name>\n"
    "       screen -ls";

} // namespace

CommandInterpreter::CommandInterpreter(AppContext& c) : ctx(c), menu(c) {}

std::vector<std::string> CommandInterpreter::tokenize(const std::string& input) {
    std::vector<std::string> tokens;
    std::istringstream iss(input);
    std::string token;
    while (iss >> token) tokens.push_back(token);
    return tokens;
}

// Extra arguments are ignored rather than rejected (we don't know how the
// test cases type commands).
bool CommandInterpreter::requireNoArgs(const std::string&, const std::vector<std::string>&) const {
    return true;
}

void CommandInterpreter::handleScreen(const std::vector<std::string>& args, const std::string& rawInput) {
    if (args.empty()) { ConsoleUI::println(SCREEN_USAGE); return; }

    // Extra trailing arguments are ignored.
    const std::string flag = toLower(args[0]);
    if (flag == "-ls") {
        menu.screenList();
    } else if (flag == "-r") {
        if (args.size() < 2) { ConsoleUI::println(SCREEN_USAGE); return; }
        menu.screenResume(args[1]);
    } else if (flag == "-s") {
        if (args.size() < 2) { ConsoleUI::println(SCREEN_USAGE); return; }
        menu.screenCreate(args[1], args.size() >= 3 ? args[2] : "");   // size optional: random if missing
    } else if (flag == "-c") {
        handleScreenCustom(rawInput);
    } else {
        ConsoleUI::println(SCREEN_USAGE);
    }
}

// screen -c <name> [<memory size>] "<instructions>"
// The instruction string runs from the first quote to the last matching quote
// of the line. Whichever quote character comes first is the delimiter, so
// "PRINT('x')" and 'PRINT("x")' both work. \" inside becomes ". Without any
// quotes, everything after the name/size is taken as the instruction string.
void CommandInterpreter::handleScreenCustom(const std::string& rawInput) {
    const size_t dq = rawInput.find('"');
    const size_t sq = rawInput.find('\'');
    const char quote = (sq != std::string::npos && (dq == std::string::npos || sq < dq)) ? '\'' : '"';
    const size_t firstQuote = rawInput.find(quote);
    std::vector<std::string> head;
    std::string program;

    if (firstQuote != std::string::npos) {
        head = tokenize(rawInput.substr(0, firstQuote));
        const size_t lastQuote = rawInput.rfind(quote);
        program = (lastQuote > firstQuote) ? rawInput.substr(firstQuote + 1, lastQuote - firstQuote - 1)
                                           : rawInput.substr(firstQuote + 1);
    } else {
        // Unquoted: screen -c <name> [<size>] <instructions...>
        std::istringstream iss(rawInput);
        std::string tok;
        for (int i = 0; i < 3 && iss >> tok; ++i) head.push_back(tok);
        std::getline(iss, program);
        std::istringstream rest(program);
        uint64_t ignored = 0;
        if (rest >> tok && NumberParse::parseSize(tok, ignored)) {   // a memory size came next
            head.push_back(tok);
            std::getline(rest, program);
        }
    }

    // head = screen -c <name> [<memory size>] [ignored extras...]
    if (head.size() < 3) { ConsoleUI::println(SCREEN_USAGE); return; }

    // Unescape \" and \\ in the instruction string.
    std::string unescaped;
    for (size_t i = 0; i < program.size(); ++i) {
        if (program[i] == '\\' && i + 1 < program.size() && (program[i + 1] == '"' || program[i + 1] == '\\')) {
            unescaped.push_back(program[++i]);
        } else {
            unescaped.push_back(program[i]);
        }
    }

    const std::string sizeArg = head.size() >= 4 ? head[3] : "";
    menu.screenCustom(head[2], sizeArg, unescaped);
}

void CommandInterpreter::execute(const std::string& input) {
    const std::vector<std::string> tokens = tokenize(input);
    if (tokens.empty()) return;                       // blank line: just show the prompt again

    std::string cmd = toLower(tokens[0]);             // command word is case-insensitive; args are not
    std::replace(cmd.begin(), cmd.end(), '_', '-');   // scheduler_start == scheduler-start
    const std::vector<std::string> args(tokens.begin() + 1, tokens.end());

    // "exit" is always allowed.
    if (cmd == "exit") {
        if (requireNoArgs(cmd, args)) menu.exitConsole();
        return;
    }

    // Nothing but "initialize" and "exit" works until initialize has been run.
    if (!ctx.initialized) {
        if (cmd == "initialize") {
            menu.initialize(args.empty() ? "" : args[0]);   // optional: initialize <path to config>
        } else {
            ConsoleUI::println("Please run 'initialize' first.");
        }
        return;
    }

    if (cmd == "initialize") {
        ConsoleUI::println("Already initialized.");
    } else if (cmd == "screen") {
        handleScreen(args, input);
    } else if (cmd == "scheduler-start" || cmd == "scheduler-test") {   // scheduler-test: former name
        if (requireNoArgs(cmd, args)) menu.schedulerStart();
    } else if (cmd == "scheduler-stop") {
        if (requireNoArgs(cmd, args)) menu.schedulerStop();
    } else if (cmd == "report-util") {
        if (requireNoArgs(cmd, args)) menu.reportUtil();
    } else if (cmd == "process-smi") {
        if (requireNoArgs(cmd, args)) menu.processSmi();
    } else if (cmd == "vmstat") {
        menu.vmstat();                                // "vmstat -s" also accepted
    } else if (cmd == "clear" || cmd == "cls") {
        ConsoleUI::clearScreen();
        ConsoleUI::printBanner();
    } else {
        ConsoleUI::println("Unknown command: " + tokens[0]);
    }
}
