#pragma once
#include <atomic>
#include <cstdint>

// Global CPU tick counter ("cpuCycles++" per frame pass).
class CpuClock {
public:
    static uint64_t now();        // current tick
    static void     increment();  // advance one tick
    static void     reset();

private:
    static std::atomic<uint64_t> cpuCycles;
};
