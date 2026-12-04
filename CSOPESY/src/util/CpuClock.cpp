#include "util/CpuClock.h"

std::atomic<uint64_t> CpuClock::cpuCycles{0};

uint64_t CpuClock::now() { return cpuCycles.load(); }
void CpuClock::increment() { cpuCycles++; }
void CpuClock::reset() { cpuCycles = 0; }
