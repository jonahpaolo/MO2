#pragma once
#include <memory>
#include "config/Config.h"
#include "memory/MemoryManager.h"
#include "process/ProcessTable.h"
#include "scheduler/Scheduler.h"
#include "scheduler/ProcessGenerator.h"

// Shared application state passed to command handlers.
// Declaration order matters: the scheduler (and its threads) is destroyed
// before the memory manager it uses.
struct AppContext {
    bool                              running     = true;
    bool                              initialized = false;
    Config                            config;
    std::unique_ptr<MemoryManager>    memory;
    ProcessTable                      table;
    std::unique_ptr<Scheduler>        scheduler;
    std::unique_ptr<ProcessGenerator> generator;
};
