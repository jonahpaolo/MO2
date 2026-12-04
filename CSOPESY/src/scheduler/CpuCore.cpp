#include "scheduler/CpuCore.h"
#include "scheduler/Scheduler.h"
#include "process/Process.h"

CpuCore::CpuCore(int i, Scheduler& s) : id(i), scheduler(s) {}
CpuCore::~CpuCore() { stop(); }

void CpuCore::start() { if (!worker.joinable()) worker = std::thread(&CpuCore::run, this); }
void CpuCore::stop()  { if (worker.joinable()) worker.join(); }
bool CpuCore::isBusy() const { return busy; }
int  CpuCore::getId() const { return id; }

void CpuCore::run() {
    uint64_t lastTick = 0;
    while (scheduler.waitForTick(lastTick)) {
        step();
        scheduler.tickDone();
    }
}

// Puts the next ready process on this core (if any).
void CpuCore::dispatch() {
    current = scheduler.nextProcess();
    if (current) {
        current->setState(ProcessState::RUNNING);
        current->setCoreId(id);
        current->quantumUsed = 0;   // delay progress is NOT reset: it belongs to the process
    }
    busy = static_cast<bool>(current);
}

void CpuCore::step() {
    if (!current) dispatch();

    if (!current) { ++idleTicks; return; }           // idle this tick
    ++activeTicks;
    runProcess();
}

void CpuCore::runProcess() {
    // delays-per-exec: busy-wait on the core before each instruction. The
    // progress is stored in the process, so a process preempted mid-delay
    // (quantum-cycles <= delays-per-exec) resumes the delay instead of
    // restarting it - otherwise it would never execute anything.
    if (current->delayProgress < scheduler.getConfig().delaysPerExec) {
        ++current->delayProgress;
    } else {
        // Memory accesses (and the page faults they cause) happen in here.
        current->executeNextInstruction(id);
        current->delayProgress = 0;
    }
    ++current->quantumUsed;

    if (current->isDone()) {
        scheduler.onProcessFinished(current);        // finished, or shut down by an access violation
    } else if (current->isSleeping()) {
        scheduler.onProcessSleep(current);           // SLEEP relinquishes the CPU
    } else if (scheduler.shouldPreempt(*current)) {
        scheduler.onProcessYield(current);           // RR: back of the ready queue
    } else {
        return;                                      // keeps the core next tick
    }
    // Context switch right away, so between ticks the core already shows its
    // next process (screen -ls / process-smi would otherwise sample it as idle).
    current.reset();
    dispatch();
}
