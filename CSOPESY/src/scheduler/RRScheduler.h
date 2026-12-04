#pragma once
#include "scheduler/Scheduler.h"

// Preempts a process after config.quantumCycles ticks on a core.
class RRScheduler : public Scheduler {
public:
    using Scheduler::Scheduler;
    bool shouldPreempt(const Process& p) const override;
};
