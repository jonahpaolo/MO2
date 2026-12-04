#pragma once
#include <string>
#include "process/ProcessTable.h"
#include "scheduler/Scheduler.h"

// Shared by "screen -ls" (print) and "report-util" (saveToFile).
class ReportGenerator {
public:
    ReportGenerator(const Scheduler& sched, const ProcessTable& table);

    // CPU utilization, cores used/available, running (core, progress), finished
    std::string build() const;
    void        print() const;
    bool        saveToFile(const std::string& path = "csopesy-log.txt") const;

private:
    const Scheduler&    scheduler;
    const ProcessTable& table;
};
