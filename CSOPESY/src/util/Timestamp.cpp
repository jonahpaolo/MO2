#include "util/Timestamp.h"

#include <ctime>
#include <mutex>

namespace Timestamp {

namespace {

std::string format(const char* pattern) {
    const std::time_t t = std::time(nullptr);

    std::tm local{};
    {
        // std::localtime returns a shared static buffer, so copy it under a lock.
        static std::mutex m;
        std::lock_guard<std::mutex> lock(m);
        local = *std::localtime(&t);
    }

    char buf[32];
    std::strftime(buf, sizeof(buf), pattern, &local);
    return buf;
}

} // namespace

std::string now()       { return format("%m/%d/%Y %I:%M:%S%p"); }   // e.g. 08/06/2024 09:15:22AM
std::string clockTime() { return format("%H:%M:%S"); }              // e.g. 21:15:22

std::string hex(uint64_t value) {
    static const char* DIGITS = "0123456789ABCDEF";
    std::string out;
    do {
        out.insert(out.begin(), DIGITS[value & 0xF]);
        value >>= 4;
    } while (value != 0);
    return "0x" + out;
}

} // namespace Timestamp
