#include "scheduler/RRScheduler.h"

bool RRScheduler::shouldPreempt(const Process& p) const {
    return p.quantumUsed >= config.quantumCycles;
}
