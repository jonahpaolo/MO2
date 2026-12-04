#pragma once
#include <memory>
#include <string>
#include <vector>
#include "process/Instruction.h"

// Parses the user-defined program of "screen -c", e.g.
//   DECLARE varA 10; DECLARE varB 5; ADD varA varA varB; WRITE 0x500 varA;
//   READ varC 0x500; PRINT("Result: " + varC)
//
// Instructions are separated by ';'. Opcodes are case-insensitive, and the
// arguments may be written with spaces (ADD a b c) or as a call (ADD(a, b, c)):
//   DECLARE var value         ADD dest a b          SUBTRACT dest a b
//   READ var address          WRITE address value   SLEEP ticks
//   PRINT("text" + var ...)   FOR([ins; ins], repeats)   (any nesting depth)
// Also accepted: SUB for SUBTRACT, "DECLARE x = 5", 'single quoted' PRINT text,
// bare PRINT text, and addresses written as [0x500] or 500h.
// Addresses are hexadecimal (0x prefix optional). Values are decimal (or 0x hex)
// and are clamped to [0, 65535].
namespace InstructionParser {

// Returns false (with a reason in 'error') if any instruction is malformed.
// 'out' receives the top-level instructions.
bool parse(const std::string& source,
           std::vector<std::unique_ptr<Instruction>>& out,
           std::string& error);

} // namespace InstructionParser
