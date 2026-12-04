#pragma once
#include <string>
#include "memory/MemoryManager.h"
#include "process/ProcessTable.h"
#include "scheduler/Scheduler.h"

// Output of the main-menu "process-smi" and "vmstat" commands.
class MemoryReport {
public:
    MemoryReport(const Scheduler& sched, const ProcessTable& table, MemoryManager& memory);

    // nvidia-smi style summary: CPU util, memory usage/util, processes in memory.
    std::string processSmi() const;

    // vmstat -s style: memory in bytes, processes, CPU ticks, pages paged in/out.
    std::string vmstat() const;

private:
    const Scheduler&    scheduler;
    const ProcessTable& table;
    MemoryManager&      memory;
};
