#include "memory/MemoryManager.h"
#include "process/Process.h"

#include <algorithm>
#include <cstring>

bool MemoryManager::init(const Config& config, std::string& error) {
    std::lock_guard<std::mutex> lock(mtx);

    pageBytes = config.memPerFrame;
    physical.assign(config.maxOverallMem, 0);

    const size_t count = static_cast<size_t>(config.numFrames());
    frames.assign(count, Frame{});
    freeFrames.clear();
    for (size_t i = count; i-- > 0;) freeFrames.push_back(static_cast<int>(i));   // frame 0 handed out first
    fifo.clear();
    pagesIn  = 0;
    pagesOut = 0;

    if (!store.open(BackingStore::FILE_NAME, pageBytes)) {
        error = std::string("Could not create ") + BackingStore::FILE_NAME + ".";
        return false;
    }
    return true;
}

void MemoryManager::attach(Process& p) {
    std::lock_guard<std::mutex> lock(mtx);
    p.pageTable().clear();
}

// ---------------- page fault handling ----------------

int MemoryManager::takeFrame() {
    if (!freeFrames.empty()) {
        const int f = freeFrames.back();
        freeFrames.pop_back();
        return f;
    }

    // FIFO replacement: evict the page that has been resident the longest.
    const int victim = fifo.front();
    fifo.pop_front();

    Frame&     fr  = frames[victim];
    PageEntry& pte = fr.owner->pageTable()[fr.page];
    pte.slot     = store.storePage(fr.owner->getId(), fr.owner->getName(), fr.page,
                                   &physical[static_cast<size_t>(victim) * pageBytes]);
    pte.resident = false;
    pte.frame    = -1;
    ++pagesOut;

    fr.owner = nullptr;
    return victim;
}

int MemoryManager::ensureResident(Process& p, uint64_t page) {
    PageEntry& pte = p.pageTable()[page];
    if (pte.resident) return pte.frame;

    // Page fault.
    const int f = takeFrame();
    uint8_t* dst = &physical[static_cast<size_t>(f) * pageBytes];
    if (pte.slot >= 0) {
        store.loadPage(pte.slot, dst);   // page in from the backing store
        store.freeSlot(pte.slot);
        pte.slot = -1;
    } else {
        std::memset(dst, 0, static_cast<size_t>(pageBytes));   // first touch: zero page
    }
    pte.resident = true;
    pte.frame    = f;
    frames[f]    = Frame{&p, page};
    fifo.push_back(f);
    ++pagesIn;
    return f;
}

// ---------------- access ----------------

uint8_t MemoryManager::readByte(Process& p, uint64_t addr) {
    const int f = ensureResident(p, addr / pageBytes);
    return physical[static_cast<size_t>(f) * pageBytes + static_cast<size_t>(addr % pageBytes)];
}

void MemoryManager::writeByte(Process& p, uint64_t addr, uint8_t value) {
    const int f = ensureResident(p, addr / pageBytes);
    physical[static_cast<size_t>(f) * pageBytes + static_cast<size_t>(addr % pageBytes)] = value;
}

uint16_t MemoryManager::read16(Process& p, uint64_t addr) {
    if (addr >= p.getAddressSpaceSize() || addr + 1 >= p.getAddressSpaceSize()) throw AccessViolation{addr};
    std::lock_guard<std::mutex> lock(mtx);
    // Byte by byte, so an access never needs two frames at once.
    const uint8_t lo = readByte(p, addr);
    const uint8_t hi = readByte(p, addr + 1);
    return static_cast<uint16_t>(lo | (hi << 8));
}

void MemoryManager::write16(Process& p, uint64_t addr, uint16_t value) {
    if (addr >= p.getAddressSpaceSize() || addr + 1 >= p.getAddressSpaceSize()) throw AccessViolation{addr};
    std::lock_guard<std::mutex> lock(mtx);
    writeByte(p, addr,     static_cast<uint8_t>(value & 0xFF));
    writeByte(p, addr + 1, static_cast<uint8_t>(value >> 8));
}

// ---------------- release ----------------

void MemoryManager::release(Process& p) {
    std::lock_guard<std::mutex> lock(mtx);
    for (auto& [page, pte] : p.pageTable()) {
        (void)page;
        if (pte.resident) {
            frames[pte.frame] = Frame{};
            freeFrames.push_back(pte.frame);
            fifo.erase(std::remove(fifo.begin(), fifo.end(), pte.frame), fifo.end());
        }
        if (pte.slot >= 0) store.freeSlot(pte.slot);
    }
    p.pageTable().clear();
}

// ---------------- statistics ----------------

uint64_t MemoryManager::usedBytes() const {
    std::lock_guard<std::mutex> lock(mtx);
    return static_cast<uint64_t>(frames.size() - freeFrames.size()) * pageBytes;
}

uint64_t MemoryManager::residentBytes(Process& p) const {
    std::lock_guard<std::mutex> lock(mtx);
    uint64_t count = 0;
    for (const auto& entry : p.pageTable()) if (entry.second.resident) ++count;
    return count * pageBytes;
}
