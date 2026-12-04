#include "process/Instruction.h"
#include "process/Process.h"

namespace {

// A variable operand reads (and auto-declares as 0 if missing); a literal is used as-is.
uint16_t resolve(Process& p, const Operand& op) {
    return op.isVariable ? p.getVariable(op.varName) : op.value;
}

constexpr uint32_t UINT16_MAX_VALUE = 65535;

} // namespace

// ---------------- PRINT ----------------
PrintInstruction::PrintInstruction(std::vector<PrintPart> p) : parts(std::move(p)) {}

void PrintInstruction::execute(Process& p, int coreId) {
    std::string text;
    if (parts.empty()) {
        text = "Hello world from " + p.getName() + "!";
    } else {
        for (const auto& part : parts) {
            text += part.isVariable ? std::to_string(p.getVariable(part.text)) : part.text;
        }
    }
    p.addLog(coreId, text);
}

// ---------------- DECLARE ----------------
DeclareInstruction::DeclareInstruction(std::string v, Operand val)
    : var(std::move(v)), value(std::move(val)) {}

void DeclareInstruction::execute(Process& p, int /*coreId*/) {
    p.setVariable(var, resolve(p, value));
}

// ---------------- ADD ----------------
AddInstruction::AddInstruction(std::string d, Operand l, Operand r)
    : dest(std::move(d)), lhs(std::move(l)), rhs(std::move(r)) {}

void AddInstruction::execute(Process& p, int /*coreId*/) {
    const uint32_t sum = static_cast<uint32_t>(resolve(p, lhs)) + resolve(p, rhs);
    p.setVariable(dest, static_cast<uint16_t>(sum > UINT16_MAX_VALUE ? UINT16_MAX_VALUE : sum));
}

// ---------------- SUBTRACT ----------------
SubtractInstruction::SubtractInstruction(std::string d, Operand l, Operand r)
    : dest(std::move(d)), lhs(std::move(l)), rhs(std::move(r)) {}

void SubtractInstruction::execute(Process& p, int /*coreId*/) {
    const uint16_t a = resolve(p, lhs);
    const uint16_t b = resolve(p, rhs);
    p.setVariable(dest, a > b ? static_cast<uint16_t>(a - b) : static_cast<uint16_t>(0));
}

// ---------------- SLEEP ----------------
SleepInstruction::SleepInstruction(uint64_t t) : ticks(t) {}

void SleepInstruction::execute(Process& p, int /*coreId*/) {
    p.sleepFor(ticks);
}

// ---------------- READ ----------------
ReadInstruction::ReadInstruction(std::string v, uint64_t addr) : var(std::move(v)), address(addr) {}

void ReadInstruction::execute(Process& p, int /*coreId*/) {
    const uint16_t value = p.readMemory(address);   // may throw AccessViolation
    p.setVariable(var, value);
}

// ---------------- WRITE ----------------
WriteInstruction::WriteInstruction(uint64_t addr, Operand v) : address(addr), value(std::move(v)) {}

void WriteInstruction::execute(Process& p, int /*coreId*/) {
    p.writeMemory(address, resolve(p, value));      // may throw AccessViolation
}

// ---------------- FOR ----------------
ForInstruction::ForInstruction(std::vector<std::unique_ptr<Instruction>> b, uint32_t r)
    : body(std::move(b)), repeats(r) {}

void ForInstruction::execute(Process&, int) {
    // Intentionally empty: Process::executeNextInstruction() walks the loop body itself.
}

uint64_t ForInstruction::lineCount() const {
    uint64_t perIteration = 0;
    for (const auto& ins : body) perIteration += ins->lineCount();
    return perIteration * repeats;
}
