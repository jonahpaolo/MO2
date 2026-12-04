#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "process/Instruction.h"
#include "memory/MemoryManager.h"

// TERMINATED: shut down early because of a memory access violation.
enum class ProcessState { READY, RUNNING, SLEEPING, FINISHED, TERMINATED };

struct LogEntry {
    std::string timestamp;  // MM/DD/YYYY HH:MM:SSAM
    int         coreId;
    std::string message;
};

// Process control block.
//
// Memory layout of a process (virtual addresses, <memory size> bytes in total):
//   [0x00, 0x40)  symbol table segment: 32 uint16 variable slots, 2 bytes each
//   [0x40, size)  free for READ / WRITE
// Every address in [0, size) is valid; anything else is an access violation.
// A size below 64 still gets the full 64-byte symbol table (address space = max(size, 64)).
// Variables live in this emulated memory, so using one may cause a page fault.
//
// Threading: one CPU core executes a process at a time (executeNextInstruction),
// while the console thread may read it at any moment (process-smi, screen -ls).
class Process {
public:
    static constexpr uint64_t SYMBOL_TABLE_BYTES = 64;
    static constexpr size_t   MAX_VARIABLES      = SYMBOL_TABLE_BYTES / 2;   // 32

    Process(int id, std::string name, uint64_t memorySize);

    // ---- identity / state ----
    int          getId() const;
    std::string  getName() const;
    ProcessState getState() const;
    void         setState(ProcessState s);
    int          getCoreId() const;                 // -1 if not on a core
    void         setCoreId(int core);
    std::string  getCreatedAt() const;
    uint64_t     getMemorySize() const;             // as requested
    uint64_t     getAddressSpaceSize() const;       // max(requested, 64): valid addresses are [0, this)

    // ---- memory ----
    void                    setMemoryManager(MemoryManager* mm);
    // Sparse page table (only pages that were ever touched); guarded by MemoryManager's lock.
    std::unordered_map<uint64_t, PageEntry>& pageTable();
    uint16_t                readMemory(uint64_t addr);                 // READ
    void                    writeMemory(uint64_t addr, uint16_t value); // WRITE

    // ---- instructions ----
    // Fixed program (screen -c). Call once, before the process is scheduled.
    void     setInstructions(std::vector<std::unique_ptr<Instruction>> ins);
    // Random program of exactly 'lines' lines, generated lazily in small chunks
    // (screen -s / scheduler-start), so huge instruction counts cost no memory.
    void     setGeneratedProgram(uint64_t lines);

    uint64_t getCurrentLine() const;                // lines executed so far
    uint64_t getTotalLines() const;                 // FOR loops counted as repeats * body

    // Executes exactly ONE line (one non-FOR instruction). Marks the process
    // FINISHED after the last line, or TERMINATED on an access violation.
    void     executeNextInstruction(int coreId);
    bool     isFinished() const;                    // finished normally
    bool     isTerminated() const;                  // shut down by an access violation
    bool     isDone() const;                        // finished or terminated

    std::string getViolationTime() const;           // HH:MM:SS
    uint64_t    getViolationAddress() const;

    // ---- variables (uint16, stored in the symbol table segment) ----
    // An unknown name is declared on first use (value 0). Once 32 variables
    // exist, new declarations are ignored: reads give 0, writes do nothing.
    uint16_t getVariable(const std::string& name);
    void     setVariable(const std::string& name, uint16_t value);

    // ---- logs (PRINT output) ----
    void                  addLog(int coreId, const std::string& msg);
    std::vector<LogEntry> getLogs() const;

    // ---- sleeping ----
    void     sleepFor(uint64_t ticks);               // state -> SLEEPING, wake at now + ticks
    bool     isSleeping() const;
    bool     shouldWake(uint64_t nowTick) const;

    // ---- round-robin bookkeeping (touched only by the core running the process) ----
    uint64_t quantumUsed = 0;
    // delays-per-exec ticks already busy-waited before the next instruction (kept across preemption)
    uint64_t delayProgress = 0;

private:
    // One level of FOR nesting being executed.
    struct Frame {
        const std::vector<std::unique_ptr<Instruction>>* list;
        size_t   index;       // next instruction in 'list'
        uint32_t remaining;   // iterations left, including the current one
    };

    void settle();   // advance past loop bookkeeping until the next real instruction (or end)
    void finish();
    void terminate(int coreId, uint64_t addr);
    bool slotFor(const std::string& name, uint64_t& addr);   // declares if needed; false if table full

    const int                         id;
    const std::string                 name;
    const uint64_t                    memorySize;
    std::atomic<ProcessState>         state{ProcessState::READY};
    std::atomic<int>                  coreId{-1};
    const std::string                 createdAt;

    MemoryManager*                    memory = nullptr;
    std::unordered_map<uint64_t, PageEntry> pages;

    std::vector<std::unique_ptr<Instruction>> instructions;
    std::vector<Frame>                callStack;
    uint64_t                          linesToGenerate = 0;   // lazy random program still to build
    uint64_t                          totalLines = 0;
    std::atomic<uint64_t>             currentLine{0};
    std::atomic<uint64_t>             sleepUntilTick{0};

    std::map<std::string, size_t>     symbols;     // variable -> slot (core thread only)

    mutable std::mutex                mtx;         // guards logs + violation info
    std::vector<LogEntry>             logs;
    std::string                       violationTime;
    uint64_t                          violationAddress = 0;
};
