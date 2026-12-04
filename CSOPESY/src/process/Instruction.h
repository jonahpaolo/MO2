#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Process;

enum class InstructionType { PRINT, DECLARE, ADD, SUBTRACT, SLEEP, FOR, READ, WRITE };

// Either a variable name or a uint16 literal.
struct Operand {
    bool        isVariable = false;
    std::string varName;
    uint16_t    value = 0;

    static Operand variable(std::string name) {
        Operand o; o.isVariable = true; o.varName = std::move(name); return o;
    }
    static Operand literal(uint16_t v) {
        Operand o; o.value = v; return o;
    }
};

// One piece of a PRINT expression: a string literal or a variable.
struct PrintPart {
    bool        isVariable = false;
    std::string text;   // literal text, or the variable name
};

class Instruction {
public:
    virtual ~Instruction() = default;
    virtual void            execute(Process& p, int coreId) = 0;
    virtual InstructionType type() const = 0;

    // How many "lines of code" this instruction accounts for when executed.
    // Every instruction is 1 line, except FOR (see ForInstruction).
    virtual uint64_t lineCount() const { return 1; }
};

// PRINT(msg) - msg is a '+' joined list of string literals and variables,
// e.g. PRINT("Value from: " + x). With no parts, the default
// "Hello world from <process_name>!" is logged.
class PrintInstruction : public Instruction {
public:
    explicit PrintInstruction(std::vector<PrintPart> parts = {});
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::PRINT; }
private:
    std::vector<PrintPart> parts;
};

// DECLARE(var, value) - declares a uint16 variable with a value
class DeclareInstruction : public Instruction {
public:
    DeclareInstruction(std::string var, Operand value);
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::DECLARE; }
private:
    std::string var;
    Operand     value;
};

// ADD(var1, var2/value, var3/value): var1 = var2/value + var3/value, clamped to max(uint16)
class AddInstruction : public Instruction {
public:
    AddInstruction(std::string dest, Operand lhs, Operand rhs);
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::ADD; }
private:
    std::string dest;
    Operand     lhs, rhs;
};

// SUBTRACT(var1, var2/value, var3/value): var1 = var2/value - var3/value, clamped to 0
class SubtractInstruction : public Instruction {
public:
    SubtractInstruction(std::string dest, Operand lhs, Operand rhs);
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::SUBTRACT; }
private:
    std::string dest;
    Operand     lhs, rhs;
};

// SLEEP(X): X CPU ticks (uint8 in the spec; larger values are accepted); the process sleeps and relinquishes the CPU
class SleepInstruction : public Instruction {
public:
    explicit SleepInstruction(uint64_t ticks);
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::SLEEP; }
private:
    uint64_t ticks;
};

// READ(var, address): var = uint16 at address (0 if never written)
class ReadInstruction : public Instruction {
public:
    ReadInstruction(std::string var, uint64_t address);
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::READ; }
private:
    std::string var;
    uint64_t    address;
};

// WRITE(address, value): stores the uint16 value (or variable) at address
class WriteInstruction : public Instruction {
public:
    WriteInstruction(uint64_t address, Operand value);
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::WRITE; }
private:
    uint64_t address;
    Operand  value;
};

// FOR([instructions], repeats). Can be nested (the generator nests up to 3 levels).
//
// NOTE: Process steps through a FOR itself (one body instruction per step) so a
// process can be preempted in the middle of a loop. Because of that, execute()
// is intentionally a no-op and is never called by Process.
class ForInstruction : public Instruction {
public:
    ForInstruction(std::vector<std::unique_ptr<Instruction>> body, uint32_t repeats);
    void            execute(Process& p, int coreId) override;
    InstructionType type() const override { return InstructionType::FOR; }

    // repeats * (sum of the body's lines)
    uint64_t lineCount() const override;

    const std::vector<std::unique_ptr<Instruction>>& getBody() const { return body; }
    uint32_t                                         getRepeats() const { return repeats; }
private:
    std::vector<std::unique_ptr<Instruction>> body;
    uint32_t repeats;
};
