#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "config/Config.h"
#include "memory/MemoryManager.h"
#include "process/Instruction.h"
#include "process/ProcessTable.h"
#include "scheduler/Scheduler.h"

// Backs scheduler-start / scheduler-stop, and creates the processes for
// "screen -s" and "screen -c". Driven by the scheduler's clock: every
// batchProcessFreq CPU ticks it creates p01, p02, ... and enqueues them.
class ProcessGenerator {
public:
    ProcessGenerator(const Config& cfg, Scheduler& sched, ProcessTable& table, MemoryManager& memory);

    void start();
    void stop();
    bool isRunning() const;

    void onTick();   // called by the clock thread at the end of every tick

    // Random instructions (min-ins..max-ins), registers the process and puts it in the ready queue.
    std::shared_ptr<Process> spawn(const std::string& name, uint64_t memorySize);

    // User-defined instructions (screen -c).
    std::shared_ptr<Process> spawn(const std::string& name, uint64_t memorySize,
                                   std::vector<std::unique_ptr<Instruction>> program);

private:
    std::string              nextName();   // p01, p02, ..., skipping names already taken
    std::shared_ptr<Process> create(const std::string& name, uint64_t memorySize);
    void                     enqueue(const std::shared_ptr<Process>& p);

    const Config&     config;
    Scheduler&        scheduler;
    ProcessTable&     table;
    MemoryManager&    memory;
    std::atomic<bool> running{false};
    uint64_t          ticksSinceLast = 0;   // clock thread only
    uint64_t          nameCounter    = 0;   // clock thread only
};
