#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include "process/Instruction.h"

// Random programs for "screen -s" and "scheduler-start".
class InstructionGenerator {
public:
    static constexpr int      MAX_FOR_DEPTH = 3;    // FOR loops can be nested up to 3 times
    static constexpr uint64_t CHUNK_LINES   = 16;   // lines generated at a time per process (keeps queued processes small)

    // Random total line count in [minIns, maxIns].
    static uint64_t randomLineCount(uint64_t minIns, uint64_t maxIns);

    // Random power of 2 in [minMem, maxMem]; any value in the range if it holds no power of 2.
    static uint64_t randomMemorySize(uint64_t minMem, uint64_t maxMem);

    // A block whose total executed lines (FOR bodies counted once per repeat)
    // is EXACTLY 'lines'. READ/WRITE addresses are valid for 'memorySize'.
    // Every PRINT uses the default "Hello world from <process_name>!" message.
    static std::vector<std::unique_ptr<Instruction>> buildChunk(uint64_t lines, uint64_t memorySize);

private:
    static std::vector<std::unique_ptr<Instruction>> buildBlock(uint64_t lines, int depth, uint64_t memorySize);
    static std::unique_ptr<Instruction>              randomSimple(uint64_t memorySize);
};
