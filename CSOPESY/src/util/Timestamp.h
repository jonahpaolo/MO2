#pragma once
#include <cstdint>
#include <string>

namespace Timestamp {
    // Returns "MM/DD/YYYY HH:MM:SSAM" (or PM)
    std::string now();

    // Returns the 24-hour time "HH:MM:SS"
    std::string clockTime();

    // 1280 -> "0x500"
    std::string hex(uint64_t value);
}
