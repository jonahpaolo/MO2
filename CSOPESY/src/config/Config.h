#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Config {
    // ---- spec parameters (MO1) ----
    int         numCpu           = 4;      // spec: [1, 128]
    std::string scheduler        = "rr";   // "fcfs" | "rr"
    uint64_t    quantumCycles    = 5;      // spec: [1, 2^32]
    uint64_t    batchProcessFreq = 1;      // spec: [1, 2^32]
    uint64_t    minIns           = 1000;   // spec: [1, 2^32]
    uint64_t    maxIns           = 2000;   // spec: [1, 2^32]
    uint64_t    delaysPerExec    = 0;      // spec: [0, 2^32]

    // ---- spec parameters (MO2 memory; spec: powers of 2 in [2^6, 2^16] bytes) ----
    uint64_t    maxOverallMem    = 16384;  // total physical memory
    uint64_t    memPerFrame      = 256;    // frame size == page size
    uint64_t    minMemPerProc    = 1024;   // memory rolled for scheduler-start processes
    uint64_t    maxMemPerProc    = 4096;

    // ---- optional extras (not in the spec; for workarounds during the quiz) ----
    bool        enforceMemLimits = true;   // screen -s/-c: "invalid memory allocation" outside [64, 65536] / not a power of 2
    uint64_t    maxCustomIns     = 50;     // screen -c: "invalid command" above this many instructions (0 = no limit)
    uint64_t    tickMs           = 10;     // real milliseconds per CPU tick (0 = as fast as possible)

    static constexpr uint64_t MIN_MEM = 64;          // 2^6
    static constexpr uint64_t MAX_MEM = 65536;       // 2^16
    static constexpr uint64_t MAX_PHYSICAL = 1ULL << 30;   // practical cap: physical memory is really allocated
    static constexpr int      MAX_CPUS = 1024;       // practical cap: one thread per core

    // Reason for the last failure of loadFromFile() (only when the file can't be opened).
    std::string lastError;
    // Notes from the last load: unknown keys, missing keys, values that were
    // corrected, and values outside the spec ranges that were used anyway.
    std::vector<std::string> warnings;

    // Reads "<key> <value>" lines (also "<key>=<value>" / "<key>: <value>").
    // Keys are case-insensitive and '_' == '-'. Never rejects a value: an
    // unusable one is replaced (with a warning) so initialization still succeeds.
    bool loadFromFile(const std::string& path);

    uint64_t numFrames() const { return maxOverallMem / memPerFrame; }

    // True if v is a power of 2 within [2^6, 2^16] (the spec's memory format).
    static bool isValidMemorySize(uint64_t v);
};
