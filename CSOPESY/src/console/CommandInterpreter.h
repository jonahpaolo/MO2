#pragma once
#include <string>
#include <vector>
#include "console/AppContext.h"
#include "console/MainMenu.h"

// Tokenizes input, checks syntax, and dispatches to MainMenu.
// Before "initialize", only the initialization command is recognized.
class CommandInterpreter {
public:
    explicit CommandInterpreter(AppContext& ctx);
    void execute(const std::string& input);

private:
    static std::vector<std::string> tokenize(const std::string& input);

    // Prints an error and returns false if args is non-empty.
    bool requireNoArgs(const std::string& cmd, const std::vector<std::string>& args) const;
    // Validates "screen" syntax, then calls MainMenu.
    void handleScreen(const std::vector<std::string>& args, const std::string& rawInput);
    // screen -c <name> <memory size> "<instructions>" (needs the raw line: the
    // instruction string contains spaces and quotes).
    void handleScreenCustom(const std::string& rawInput);

    AppContext& ctx;
    MainMenu    menu;
};
