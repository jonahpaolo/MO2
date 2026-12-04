#pragma once
#include <memory>
#include <string>
#include <vector>
#include "console/AppContext.h"

// Main-menu command handlers.
class MainMenu {
public:
    explicit MainMenu(AppContext& ctx);

    // Reads the config (the given path, else config.txt in the current folder,
    // else config.txt next to the exe), builds memory + scheduler, starts the cores.
    void initialize(const std::string& path = "");
    void exitConsole();
    void schedulerStart();
    void schedulerStop();
    void reportUtil();                                      // writes csopesy-log.txt
    void processSmi();                                      // memory summary + processes in memory
    void vmstat();                                          // detailed memory / CPU / paging counters

    void screenCreate(const std::string& name, const std::string& memorySize);   // screen -s
    void screenCustom(const std::string& name, const std::string& memorySize,    // screen -c
                      const std::string& instructions);
    void screenResume(const std::string& name);                                  // screen -r
    void screenList();                                                           // screen -ls

private:
    // Parses and checks a process memory size; prints "invalid memory allocation" on failure.
    bool parseMemorySize(const std::string& text, uint64_t& out) const;
    void attach(std::shared_ptr<Process> p);   // run the process screen, then redraw the main menu

    AppContext& ctx;
};
