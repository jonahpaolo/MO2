#pragma once
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

// The backing store: a text file ("csopesy-backing-store.txt") that holds every
// page that is currently paged OUT of physical memory.
//
// The file is made of fixed-width lines ("slots"), one page per slot, so a
// single page can be written or read in place without rewriting the file:
//
//   slot 000003 | pid 00002 | name p02              | page 00001 | 00 2A 00 ...
//   slot 000004 | free
//
// A slot is filled when a page is paged out and freed (rewritten as "free")
// when that page is paged back in or its process ends. Free slots are reused.
// Not thread-safe: MemoryManager serializes all calls.
class BackingStore {
public:
    static constexpr const char* FILE_NAME = "csopesy-backing-store.txt";

    // Creates/truncates the file and writes the header.
    bool open(const std::string& path, size_t pageSize);

    // Stores one page in a free slot. Returns the slot number.
    long storePage(int pid, const std::string& processName, uint64_t page, const uint8_t* data);

    // Reads the page held in 'slot' into 'out' (pageSize bytes).
    void loadPage(long slot, uint8_t* out);

    // Marks the slot as free.
    void freeSlot(long slot);

    size_t usedSlots() const { return used; }

private:
    std::streamoff slotOffset(long slot) const;
    void           writeLine(long slot, const std::string& body);   // pads to the fixed width

    std::fstream      file;
    size_t            pageSize   = 0;
    size_t            lineLength = 0;   // without the trailing '\n'
    size_t            prefixLength = 0; // characters before the hex bytes
    std::streamoff    headerLength = 0;
    std::vector<long> freeSlots;
    long              nextSlot = 0;
    size_t            used     = 0;
};
