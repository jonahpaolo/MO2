#include "report/ReportGenerator.h"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

ReportGenerator::ReportGenerator(const Scheduler& s, const ProcessTable& t) : scheduler(s), table(t) {}

std::string ReportGenerator::build() const {
    const std::string separator(38, '-');
    std::ostringstream out;

    out << "CPU utilization: " << std::lround(scheduler.cpuUtilization()) << "%\n";
    out << "Cores used: " << scheduler.coresUsed() << '\n';
    out << "Cores available: " << scheduler.coresAvailable() << "\n\n";
    out << separator << '\n';

    // Only processes currently on a core are listed as running.
    out << "Running processes:\n";
    for (const auto& p : table.getRunning()) {
        const int core = p->getCoreId();
        if (p->getState() != ProcessState::RUNNING || core < 0) continue;
        out << std::left << std::setw(12) << p->getName()
            << "(" << p->getCreatedAt() << ")   "
            << "Core: " << std::setw(5) << core
            << p->getCurrentLine() << " / " << p->getTotalLines() << '\n';
    }

    out << "\nFinished processes:\n";
    for (const auto& p : table.getFinished()) {
        const bool terminated = p->isTerminated();   // shut down by a memory access violation
        out << std::left << std::setw(12) << p->getName()
            << "(" << p->getCreatedAt() << ")   "
            << std::setw(11) << (terminated ? "Terminated" : "Finished")
            << (terminated ? p->getCurrentLine() : p->getTotalLines())
            << " / " << p->getTotalLines() << '\n';
    }
    out << separator << '\n';
    return out.str();
}

void ReportGenerator::print() const { std::cout << build() << std::endl; }

bool ReportGenerator::saveToFile(const std::string& path) const {
    std::ofstream file(path);
    if (!file) return false;
    file << build();
    return static_cast<bool>(file);
}
