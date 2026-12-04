#include "scheduler/FCFSScheduler.h"

bool FCFSScheduler::shouldPreempt(const Process&) const { return false; }
