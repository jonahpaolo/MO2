#pragma once
#include <string>

namespace ConsoleUI {
    enum class Color { Default, Red, Green, Yellow, Blue, Magenta, Cyan, Gray };
 
    void        printBanner();                       // ASCII logo + welcome / developers / last updated
    void        clearScreen();
    void        printPrompt();                       // root:\>
    void        print(const std::string& s);
    void        println(const std::string& s = "");
    std::string colorize(const std::string& text, Color c);   // wraps text in ANSI color codes
    bool        readLine(std::string& line);            // false when the input stream closes
}
