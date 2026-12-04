#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "process/Process.h"

// Thread-safe registry of running and finished processes.
class ProcessTable {
public:
    void                          add(std::shared_ptr<Process> p);
    std::shared_ptr<Process>      find(const std::string& name) const;          // running only
    std::shared_ptr<Process>      findAny(const std::string& name) const;       // running, finished or terminated
    bool                          isActive(const std::string& name) const;      // a live process has this name
    void                          moveToFinished(std::shared_ptr<Process> p);
    std::vector<std::shared_ptr<Process>> getRunning() const;
    std::vector<std::shared_ptr<Process>> getFinished() const;
    int                           nextId();
    bool                          nameExists(const std::string& name) const;

private:
    mutable std::mutex mtx;
    std::vector<std::shared_ptr<Process>> running;
    std::vector<std::shared_ptr<Process>> finished;
    int idCounter = 0;
};
