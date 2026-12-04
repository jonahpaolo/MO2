#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>
#include "config/Config.h"
#include "memory/MemoryManager.h"
#include "process/Process.h"
#include "process/ProcessTable.h"
#include "scheduler/CpuCore.h"

// Abstract scheduler: owns the ready queue, the CPU cores and the CPU clock thread.
//
// Every tick the clock thread:
//   1. increments CpuClock
//   2. lets every core run exactly one step and waits for all of them (barrier)
//   3. wakes sleeping processes whose sleep is over
//   4. calls the tick listener (the process generator) - "end of each CPU cycle"
//   5. sleeps config.tickMs milliseconds of real time
class Scheduler {
public:
    Scheduler(const Config& cfg, ProcessTable& table, MemoryManager& memory);
    virtual ~Scheduler();

    // Policy hook: true if the process must leave its core now (RR quantum used up).
    virtual bool shouldPreempt(const Process& p) const = 0;

    // ---- ready queue (FIFO for both FCFS and RR) ----
    void                     addProcess(std::shared_ptr<Process> p);      // -> READY, back of the queue
    std::shared_ptr<Process> nextProcess();                               // called by CpuCore; nullptr if empty
    void                     onProcessYield(std::shared_ptr<Process> p);  // RR preempt
    void                     onProcessSleep(std::shared_ptr<Process> p);  // SLEEP: off the CPU until woken
    void                     onProcessFinished(std::shared_ptr<Process> p);  // finished or terminated: frees its memory

    void start();   // start all cores, then the clock
    void stop();    // stop the clock and all cores (safe to call twice)

    void setTickListener(std::function<void()> listener);   // call before start()

    // ---- tick barrier (called by CpuCore threads) ----
    bool waitForTick(uint64_t& lastSeen);   // false when stopping
    void tickDone();

    // for reports
    int   coresUsed() const;
    int   coresAvailable() const;
    float cpuUtilization() const;   // percent
    uint64_t activeTicks() const;   // core-ticks spent with a process on the core
    uint64_t idleTicks() const;     // core-ticks spent with no process
    int      numCores() const { return static_cast<int>(cores.size()); }
    const Config& getConfig() const { return config; }

protected:
    const Config&                         config;
    ProcessTable&                         table;
    MemoryManager&                        memory;

private:
    void clockLoop();
    void wakeSleepers(uint64_t nowTick);

    std::vector<std::unique_ptr<CpuCore>> cores;

    mutable std::mutex                    mtx;          // guards readyQueue + sleeping
    std::queue<std::shared_ptr<Process>>  readyQueue;
    std::vector<std::shared_ptr<Process>> sleeping;

    std::thread                           clock;
    std::function<void()>                 tickListener;
    bool                                  started = false;

    std::mutex                            tickMtx;      // guards the barrier state below
    std::condition_variable               tickCv;       // cores wait here for a new tick
    std::condition_variable               doneCv;       // clock waits here for all cores
    uint64_t                              tickGen   = 0;
    int                                   coresDone = 0;
    bool                                  stopping  = false;
};
