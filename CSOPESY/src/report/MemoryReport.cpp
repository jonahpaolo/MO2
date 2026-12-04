#include "report/MemoryReport.h"

#include <cmath>
#include <iomanip>
#include <sstream>

MemoryReport::MemoryReport(const Scheduler& s, const ProcessTable& t, MemoryManager& m)
    : scheduler(s), table(t), memory(m) {}

std::string MemoryReport::processSmi() const {
    const std::string title = "| PROCESS-SMI V01.00 Driver Version: 01.00 |";
    const std::string dashes(title.size(), '-');
    const std::string equals(title.size(), '=');

    const uint64_t total = memory.totalBytes();
    const uint64_t used  = memory.usedBytes();
    const long     util  = total ? std::lround(100.0 * static_cast<double>(used) / static_cast<double>(total)) : 0;

    std::ostringstream out;
    out << '\n' << dashes << '\n' << title << '\n' << dashes << '\n';
    out << "CPU-Util: " << std::lround(scheduler.cpuUtilization()) << "%\n";
    out << "Memory Usage: " << used << "B / " << total << "B\n";
    out << "Memory Util: " << util << "%\n\n";
    out << equals << '\n';
    out << "Running processes and memory usage:\n";
    out << dashes << '\n';
    for (const auto& p : table.getRunning()) {
        if (p->isDone()) continue;
        const uint64_t bytes = memory.residentBytes(*p);
        if (bytes == 0) continue;                    // not occupying any frame right now
        out << p->getName() << ' ' << bytes << "B\n";
    }
    out << dashes << "\n\n";
    return out.str();
}

std::string MemoryReport::vmstat() const {
    int active = 0, inactive = 0;
    for (const auto& p : table.getRunning()) {
        if (p->isDone()) continue;
        if (p->getState() == ProcessState::RUNNING && p->getCoreId() >= 0) ++active;
        else                                                                ++inactive;
    }

    const uint64_t activeTicks = scheduler.activeTicks();
    const uint64_t idleTicks   = scheduler.idleTicks();

    std::ostringstream out;
    auto row = [&out](uint64_t value, const char* label) {
        out << std::setw(12) << value << ' ' << label << '\n';
    };
    out << '\n';
    row(memory.totalBytes(), "B total memory");
    row(memory.usedBytes(),  "B used memory");
    row(memory.freeBytes(),  "B free memory");
    row(static_cast<uint64_t>(active),   "active processes");
    row(static_cast<uint64_t>(inactive), "inactive processes");
    row(idleTicks,               "idle cpu ticks");
    row(activeTicks,             "active cpu ticks");
    row(idleTicks + activeTicks, "total cpu ticks");
    row(memory.pagedIn(),        "num paged in");
    row(memory.pagedOut(),       "num paged out");
    out << '\n';
    return out.str();
}
