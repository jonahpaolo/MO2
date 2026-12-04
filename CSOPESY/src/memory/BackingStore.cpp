#include "memory/BackingStore.h"

#include <algorithm>
#include <cstdio>

namespace {

std::string padNumber(long long value, int width) {
    std::string s = std::to_string(value);
    if (static_cast<int>(s.size()) < width) s.insert(0, width - s.size(), '0');
    return s;
}

std::string fitName(const std::string& name, size_t width) {
    if (name.size() >= width) return name.substr(0, width);
    return name + std::string(width - name.size(), ' ');
}

int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return 0;
}

constexpr size_t NAME_WIDTH = 16;

// "slot 00000000 | pid 000000 | name <16> | page 00000000000000 | "
std::string slotPrefix(long slot, int pid, const std::string& name, uint64_t page) {
    return "slot " + padNumber(slot, 8) + " | pid " + padNumber(pid, 6) +
           " | name " + fitName(name, NAME_WIDTH) + " | page " +
           padNumber(static_cast<long long>(page), 14) + " | ";
}

} // namespace

bool BackingStore::open(const std::string& path, size_t pageBytes) {
    if (file.is_open()) file.close();
    pageSize = pageBytes;
    freeSlots.clear();
    nextSlot = 0;
    used     = 0;

    file.open(path, std::ios::in | std::ios::out | std::ios::trunc | std::ios::binary);
    if (!file.is_open()) return false;

    const std::string header =
        "CSOPESY backing store - pages currently paged out of physical memory\n"
        "page size: " + std::to_string(pageSize) + " bytes (hex dump, byte 0 first)\n"
        "----------------------------------------------------------------------\n";
    file.write(header.data(), static_cast<std::streamsize>(header.size()));
    file.flush();

    headerLength = static_cast<std::streamoff>(header.size());
    prefixLength = slotPrefix(0, 0, "", 0).size();
    lineLength   = std::max(prefixLength + pageSize * 3 - 1,   // "XX " per byte, no trailing space
                            prefixLength);
    return true;
}

std::streamoff BackingStore::slotOffset(long slot) const {
    return headerLength + static_cast<std::streamoff>(slot) * static_cast<std::streamoff>(lineLength + 1);
}

void BackingStore::writeLine(long slot, const std::string& body) {
    std::string line = body;
    if (line.size() < lineLength) line.append(lineLength - line.size(), ' ');
    line.resize(lineLength);
    line.push_back('\n');

    file.clear();
    file.seekp(slotOffset(slot));
    file.write(line.data(), static_cast<std::streamsize>(line.size()));
    file.flush();
}

long BackingStore::storePage(int pid, const std::string& processName, uint64_t page, const uint8_t* data) {
    long slot;
    if (!freeSlots.empty()) { slot = freeSlots.back(); freeSlots.pop_back(); }
    else                    { slot = nextSlot++; }

    std::string body = slotPrefix(slot, pid, processName, page);
    body.reserve(lineLength);
    static const char* HEX = "0123456789ABCDEF";
    for (size_t i = 0; i < pageSize; ++i) {
        if (i) body.push_back(' ');
        body.push_back(HEX[data[i] >> 4]);
        body.push_back(HEX[data[i] & 0x0F]);
    }
    writeLine(slot, body);
    ++used;
    return slot;
}

void BackingStore::loadPage(long slot, uint8_t* out) {
    std::string hex(pageSize * 3 - 1, '0');
    file.clear();
    file.seekg(slotOffset(slot) + static_cast<std::streamoff>(prefixLength));
    file.read(&hex[0], static_cast<std::streamsize>(hex.size()));
    for (size_t i = 0; i < pageSize; ++i) {
        out[i] = static_cast<uint8_t>((hexValue(hex[i * 3]) << 4) | hexValue(hex[i * 3 + 1]));
    }
}

void BackingStore::freeSlot(long slot) {
    if (slot < 0) return;
    writeLine(slot, "slot " + padNumber(slot, 8) + " | free");
    freeSlots.push_back(slot);
    if (used > 0) --used;
}
