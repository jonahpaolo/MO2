#pragma once
#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include "config/Config.h"
#include "memory/BackingStore.h"

class Process;

// Thrown when a process touches an address outside [0, memory size).
struct AccessViolation {
    uint64_t address;
};

// One entry of a process's page table.
struct PageEntry {
    bool resident = false;   // true if the page is in a physical frame
    int  frame    = -1;      // frame number when resident
    long slot     = -1;      // backing-store slot when paged out (-1: never paged out -> zero page)
};

// Demand-paging memory manager.
//
// Physical memory is max-overall-mem bytes, pre-allocated at startup and split
// into frames of mem-per-frame bytes. Processes own a virtual address space of
// <memory size> bytes split into pages of the same size. No page is loaded
// until it is referenced: a reference to a non-resident page is a PAGE FAULT,
// which brings the page into a free frame (from the backing store, or zero-filled
// if it was never paged out). If no frame is free, the FIFO replacement policy
// evicts the page that has been resident the longest, writing it to the backing store.
//
// All methods are thread-safe (one global lock; CPU cores call read16/write16).
class MemoryManager {
public:
    // Allocates physical memory and creates the backing-store file.
    bool init(const Config& config, std::string& error);

    // Clears the page table of a new process (pages are created on first touch).
    void attach(Process& p);

    // uint16 access, little-endian. Throws AccessViolation if addr or addr+1 is
    // outside the process's memory. Page faults are serviced transparently.
    uint16_t read16(Process& p, uint64_t addr);
    void     write16(Process& p, uint64_t addr, uint16_t value);

    // Frees every frame and backing-store slot of a finished/terminated process.
    void release(Process& p);

    // ---- statistics ----
    uint64_t frameSize() const   { return pageBytes; }
    uint64_t numFrames() const   { return frames.size(); }
    uint64_t totalBytes() const  { return physical.size(); }
    uint64_t usedBytes() const;
    uint64_t freeBytes() const   { return totalBytes() - usedBytes(); }
    uint64_t residentBytes(Process& p) const;
    uint64_t pagedIn() const     { return pagesIn.load(); }
    uint64_t pagedOut() const    { return pagesOut.load(); }

private:
    struct Frame {
        Process* owner = nullptr;
        uint64_t page  = 0;
    };

    uint8_t readByte(Process& p, uint64_t addr);
    void    writeByte(Process& p, uint64_t addr, uint8_t value);
    int     ensureResident(Process& p, uint64_t page);   // page-fault handler, returns the frame
    int     takeFrame();                               // free frame, or evict the FIFO victim

    mutable std::mutex    mtx;
    std::vector<uint8_t>  physical;
    uint64_t              pageBytes = 0;
    std::vector<Frame>    frames;
    std::vector<int>      freeFrames;
    std::deque<int>       fifo;          // resident frames, oldest first
    BackingStore          store;
    std::atomic<uint64_t> pagesIn{0};
    std::atomic<uint64_t> pagesOut{0};
};
