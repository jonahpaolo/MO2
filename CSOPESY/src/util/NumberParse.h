#pragma once
#include <cstdint>
#include <string>

// Lenient number parsing shared by config.txt and the console.
namespace NumberParse {

// Accepts, case-insensitively and ignoring surrounding quotes/spaces:
//   1024   0x400   2^10   16,384   16_384
//   1K / 1KB / 1KiB (x1024)   1M / 1MB / 1MiB (x2^20)   1G / 1GB / 1GiB (x2^30)   256B / 256 bytes
// Values saturate at UINT64_MAX. Returns false if the text is not a number.
bool parseSize(const std::string& text, uint64_t& out);

// true/false, yes/no, on/off, 1/0.
bool parseBool(const std::string& text, bool& out);

} // namespace NumberParse
