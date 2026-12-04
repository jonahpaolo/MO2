#pragma once
#include "scheduler/Scheduler.h"

// Runs a process until it finishes or sleeps.
class FCFSScheduler : public Scheduler {
public:
    using Scheduler::Scheduler;
    bool shouldPreempt(const Process& p) const override;
};
