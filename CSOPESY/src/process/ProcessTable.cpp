#include "process/ProcessTable.h"
#include <algorithm>

void ProcessTable::add(std::shared_ptr<Process> p) {
    std::lock_guard<std::mutex> lock(mtx);
    running.push_back(std::move(p));
}

// A process that has finished can no longer be opened, even if the scheduler
// has not yet moved it to the finished list.
std::shared_ptr<Process> ProcessTable::find(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mtx);
    for (const auto& p : running) {
        if (p->getName() == name && !p->isDone()) return p;
    }
    return nullptr;
}

// Prefers a live process; otherwise the most recently created finished one
// (names can be reused once the old process has ended).
std::shared_ptr<Process> ProcessTable::findAny(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mtx);
    for (const auto& p : running) if (p->getName() == name && !p->isDone()) return p;
    for (const auto& p : running) if (p->getName() == name) return p;
    std::shared_ptr<Process> newest;
    for (const auto& p : finished) {
        if (p->getName() == name && (!newest || p->getId() > newest->getId())) newest = p;
    }
    return newest;
}

bool ProcessTable::isActive(const std::string& name) const {
    return find(name) != nullptr;
}

void ProcessTable::moveToFinished(std::shared_ptr<Process> p) {
    std::lock_guard<std::mutex> lock(mtx);
    auto it = std::find(running.begin(), running.end(), p);
    if (it != running.end()) running.erase(it);
    if (std::find(finished.begin(), finished.end(), p) == finished.end()) {
        finished.push_back(std::move(p));
    }
}

std::vector<std::shared_ptr<Process>> ProcessTable::getRunning() const {
    std::lock_guard<std::mutex> lock(mtx);
    return running;
}

std::vector<std::shared_ptr<Process>> ProcessTable::getFinished() const {
    std::lock_guard<std::mutex> lock(mtx);
    return finished;
}

int ProcessTable::nextId() {
    std::lock_guard<std::mutex> lock(mtx);
    return ++idCounter;
}

// Checks running AND finished processes.
bool ProcessTable::nameExists(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mtx);
    auto match = [&](const std::shared_ptr<Process>& p) { return p->getName() == name; };
    return std::any_of(running.begin(), running.end(), match) ||
           std::any_of(finished.begin(), finished.end(), match);
}
