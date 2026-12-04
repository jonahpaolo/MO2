#pragma once
#include <memory>
#include "process/Process.h"

// Attached screen for one process. Commands: process-smi, exit.
class ProcessScreen {
public:
    explicit ProcessScreen(std::shared_ptr<Process> p);
    void run();          // clear console, own input loop until "exit"

private:
    void processSmi();   // name, ID, logs, current line, lines of code, "Finished!"

    std::shared_ptr<Process> process;
};
