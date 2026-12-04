#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>

class Scheduler;
class Process;

// One worker per emulated CPU core. Runs exactly one step per CPU tick.
class CpuCore {
public:
    CpuCore(int id, Scheduler& scheduler);
    ~CpuCore();

    void start();
    void stop();   // joins; Scheduler::stop() wakes the worker first
    bool isBusy() const;
    int  getId() const;
    uint64_t getActiveTicks() const { return activeTicks.load(); }
    uint64_t getIdleTicks() const   { return idleTicks.load(); }

private:
    void run();    // worker loop: wait for a tick, step, report done
    void step();   // fetch a process if idle, busy-wait delaysPerExec, execute one instruction
    void runProcess();
    void dispatch();   // take the next ready process (if any)

    int                      id;
    Scheduler&               scheduler;
    std::shared_ptr<Process> current;
    std::thread              worker;
    std::atomic<bool>        busy{false};
    std::atomic<uint64_t>    activeTicks{0};
    std::atomic<uint64_t>    idleTicks{0};
};
