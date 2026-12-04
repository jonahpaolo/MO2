#include "console/ConsoleUI.h"
 
#include <iostream>
#include <algorithm>
#include <cstring>
 
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX 
#endif
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif
 
namespace ConsoleUI {
 
namespace {
 
const char* DEVELOPERS[] = {
    "Ronnie Abiog Jr.",
    "Dlareinnej Jherby Jaime",
    "Jonah Paolo Pajarillo"
};
const char* LAST_UPDATED = "11-26-2026";   // MM-DD-YYYY

 
const char* BANNER[] = {
    "  ____  ____    ___   ____   _____  ____  __   __",
    " / ___|/ ___|  / _ \\ |  _ \\ | ____|/ ___| \\ \\ / /",
    "| |    \\___ \\ | | | || |_) ||  _|  \\___ \\  \\ V /",
    "| |___  ___) || |_| ||  __/ | |___  ___) |  | |",
    " \\____||____/  \\___/ |_|    |_____||____/   |_|"
};
 
// Enables ANSI escape codes on Windows 10+ consoles (no-op elsewhere). Runs once.
void ensureAnsi() {
    static bool done = false;
    if (done) return;
    done = true;
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode)) {
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}
 
const char* colorCode(Color c) {
    switch (c) {
        case Color::Red:     return "\033[31m";
        case Color::Green:   return "\033[32m";
        case Color::Yellow:  return "\033[33m";
        case Color::Blue:    return "\033[34m";
        case Color::Magenta: return "\033[35m";
        case Color::Cyan:    return "\033[36m";
        case Color::Gray:    return "\033[90m";
        default:             return "";
    }
}
 
} // namespace
 
std::string colorize(const std::string& text, Color c) {
    if (c == Color::Default) return text;
    ensureAnsi();
    return std::string(colorCode(c)) + text + "\033[0m";
}
 
void printBanner() {
    size_t width = 0;
    for (const char* line : BANNER) width = std::max(width, std::strlen(line));
    const std::string separator(width, '-');
 
    for (const char* line : BANNER) println(colorize(line, Color::Cyan));
    println(colorize(separator, Color::Blue));
    println("Welcome to CSOPESY Emulator!");
    println();
    println("Developers:");
    for (const char* dev : DEVELOPERS) println(dev);
    println();
    println("Last updated: " + colorize(LAST_UPDATED, Color::Yellow));
    println(colorize(separator, Color::Blue));
    println();
}
 
void clearScreen() {
    ensureAnsi();
    std::cout << "\033[2J\033[H" << std::flush;   // erase screen, cursor to top-left
}
 
void printPrompt() { std::cout << "root:\\> " << std::flush; }
 
void print(const std::string& s)   { std::cout << s << std::flush; }
void println(const std::string& s) { std::cout << s << '\n'; }
 
std::string readLine() {
    std::string line;
    if (!std::getline(std::cin, line)) return "exit";   // EOF: avoid an endless prompt loop
    return line;
}
 
} // namespace ConsoleUI
