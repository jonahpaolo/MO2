#include "process/InstructionGenerator.h"
#include "process/Process.h"

#include <algorithm>
#include <random>
#include <string>
#include <vector>

namespace {

std::mt19937_64& rng() {
    thread_local std::mt19937_64 engine{std::random_device{}()};   // can run on several threads
    return engine;
}

uint64_t randRange(uint64_t lo, uint64_t hi) {                     // inclusive
    return std::uniform_int_distribution<uint64_t>(lo, hi)(rng());
}

std::string randomVarName() { return "v" + std::to_string(randRange(0, 9)); }

Operand randomOperand() {
    return randRange(0, 1) ? Operand::variable(randomVarName())
                           : Operand::literal(static_cast<uint16_t>(randRange(0, 1000)));
}

// Even address inside the process's memory, past the symbol table when possible.
uint64_t randomAddress(uint64_t memorySize) {
    // Room for at least one uint16 past the symbol table? (sizes like 65 have none)
    const uint64_t lo = memorySize >= Process::SYMBOL_TABLE_BYTES + 2 ? Process::SYMBOL_TABLE_BYTES : 0;
    const uint64_t hi = memorySize - 2;   // memorySize >= 64 (address space), so no underflow
    return lo + 2 * randRange(0, (hi - lo) / 2);
}

} // namespace

uint64_t InstructionGenerator::randomLineCount(uint64_t minIns, uint64_t maxIns) {
    if (minIns > maxIns) std::swap(minIns, maxIns);
    if (minIns < 1) minIns = 1;
    if (maxIns < minIns) maxIns = minIns;
    return randRange(minIns, maxIns);
}

uint64_t InstructionGenerator::randomMemorySize(uint64_t minMem, uint64_t maxMem) {
    if (minMem > maxMem) std::swap(minMem, maxMem);
    // Powers of 2 inside [minMem, maxMem] (the spec's format)...
    std::vector<uint64_t> powers;
    for (int e = 0; e < 64; ++e) {
        const uint64_t v = 1ULL << e;
        if (v >= minMem && v <= maxMem) powers.push_back(v);
    }
    if (!powers.empty()) return powers[randRange(0, powers.size() - 1)];
    // ...or any value if the range holds no power of 2 (e.g. 100..120).
    return randRange(minMem, maxMem);
}

std::vector<std::unique_ptr<Instruction>>
InstructionGenerator::buildChunk(uint64_t lines, uint64_t memorySize) {
    return buildBlock(lines, 0, memorySize);
}

std::unique_ptr<Instruction> InstructionGenerator::randomSimple(uint64_t memorySize) {
    const uint64_t roll = randRange(1, 100);
    if (roll <= 30) return std::make_unique<PrintInstruction>();                                    // 30%
    if (roll <= 45) return std::make_unique<DeclareInstruction>(randomVarName(),
                                   Operand::literal(static_cast<uint16_t>(randRange(0, 65535))));   // 15%
    if (roll <= 63) return std::make_unique<AddInstruction>(randomVarName(),
                                   randomOperand(), randomOperand());                               // 18%
    if (roll <= 78) return std::make_unique<SubtractInstruction>(randomVarName(),
                                   randomOperand(), randomOperand());                               // 15%
    if (roll <= 87) return std::make_unique<WriteInstruction>(randomAddress(memorySize),
                                   randomOperand());                                                //  9%
    if (roll <= 96) return std::make_unique<ReadInstruction>(randomVarName(),
                                   randomAddress(memorySize));                                      //  9%
    return std::make_unique<SleepInstruction>(randRange(1, 5));               //  4%
}

std::vector<std::unique_ptr<Instruction>>
InstructionGenerator::buildBlock(uint64_t lines, int depth, uint64_t memorySize) {
    std::vector<std::unique_ptr<Instruction>> block;
    uint64_t remaining = lines;

    while (remaining > 0) {
        // ~15% of the time, make a FOR loop (if nesting allows and there is room).
        if (depth < MAX_FOR_DEPTH && remaining >= 2 && randRange(1, 100) <= 15) {
            const uint64_t repeats = randRange(2, std::min<uint64_t>(10, remaining));
            const uint64_t maxBody = std::min<uint64_t>(5, remaining / repeats);   // >= 1
            const uint64_t bodyLines = randRange(1, maxBody);

            block.push_back(std::make_unique<ForInstruction>(
                buildBlock(bodyLines, depth + 1, memorySize), static_cast<uint32_t>(repeats)));
            remaining -= repeats * bodyLines;
        } else {
            block.push_back(randomSimple(memorySize));
            --remaining;
        }
    }
    return block;
}
