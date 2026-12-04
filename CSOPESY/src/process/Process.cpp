#include "process/Process.h"
#include "process/InstructionGenerator.h"
#include "util/CpuClock.h"
#include "util/Timestamp.h"

#include <algorithm>

Process::Process(int i, std::string n, uint64_t memSize)
    : id(i), name(std::move(n)), memorySize(memSize), createdAt(Timestamp::now()) {}

// ---------------- identity / state ----------------
int          Process::getId() const { return id; }
std::string  Process::getName() const { return name; }
ProcessState Process::getState() const { return state.load(); }
void         Process::setState(ProcessState s) { state.store(s); }
int          Process::getCoreId() const { return coreId.load(); }
void         Process::setCoreId(int core) { coreId.store(core); }
std::string  Process::getCreatedAt() const { return createdAt; }
uint64_t     Process::getMemorySize() const { return memorySize; }
uint64_t     Process::getAddressSpaceSize() const { return std::max(memorySize, SYMBOL_TABLE_BYTES); }

// ---------------- memory ----------------
void Process::setMemoryManager(MemoryManager* mm) {
    memory = mm;
    memory->attach(*this);
}

std::unordered_map<uint64_t, PageEntry>& Process::pageTable() { return pages; }

uint16_t Process::readMemory(uint64_t addr)                 { return memory->read16(*this, addr); }
void     Process::writeMemory(uint64_t addr, uint16_t value) { memory->write16(*this, addr, value); }

// ---------------- instructions ----------------
void Process::setInstructions(std::vector<std::unique_ptr<Instruction>> ins) {
    instructions = std::move(ins);
    linesToGenerate = 0;

    totalLines = 0;
    for (const auto& i : instructions) totalLines += i->lineCount();
    currentLine = 0;

    callStack.clear();
    callStack.push_back(Frame{&instructions, 0, 1});   // root "loop" that runs once
    settle();
}

void Process::setGeneratedProgram(uint64_t lines) {
    instructions.clear();
    callStack.clear();
    totalLines      = lines;
    linesToGenerate = lines;
    currentLine     = 0;
    // The first chunk is built when the process first runs (executeNextInstruction),
    // so processes waiting in the ready queue hold no instructions yet.
}

uint64_t Process::getCurrentLine() const { return currentLine.load(); }
uint64_t Process::getTotalLines() const { return totalLines; }
bool     Process::isFinished() const { return state.load() == ProcessState::FINISHED; }
bool     Process::isTerminated() const { return state.load() == ProcessState::TERMINATED; }
bool     Process::isDone() const { return isFinished() || isTerminated(); }

// After this returns, the top frame points at a real (non-FOR) instruction,
// or the call stack is empty (= program finished).
void Process::settle() {
    while (true) {
        if (callStack.empty()) {
            if (linesToGenerate == 0) return;                // program finished
            // Build the next chunk of the random program.
            const uint64_t chunk = std::min<uint64_t>(linesToGenerate, InstructionGenerator::CHUNK_LINES);
            instructions = InstructionGenerator::buildChunk(chunk, getAddressSpaceSize());
            linesToGenerate -= chunk;
            callStack.push_back(Frame{&instructions, 0, 1});
            continue;
        }

        Frame& f = callStack.back();

        if (f.index >= f.list->size()) {                 // reached the end of this body
            if (f.remaining > 1) { --f.remaining; f.index = 0; }   // next iteration
            else                 { callStack.pop_back(); }          // loop done
            continue;
        }

        Instruction* ins = (*f.list)[f.index].get();
        if (ins->type() == InstructionType::FOR) {       // enter the loop (not a "line")
            auto* loop = static_cast<ForInstruction*>(ins);
            ++f.index;                                   // resume after the FOR when it ends
            if (loop->getRepeats() > 0 && !loop->getBody().empty()) {
                callStack.push_back(Frame{&loop->getBody(), 0, loop->getRepeats()});   // 'f' is invalid now
            }
            continue;
        }

        return;                                          // a real instruction is ready
    }
}

void Process::executeNextInstruction(int core) {
    if (isDone()) return;
    if (callStack.empty()) settle();                 // first run of a generated program: build a chunk
    if (callStack.empty()) { finish(); return; }

    Frame& f = callStack.back();
    Instruction* ins = (*f.list)[f.index].get();

    try {
        // Page faults are serviced inside the memory accesses, so the
        // instruction only completes once every page it needs is resident.
        ins->execute(*this, core);
    } catch (const AccessViolation& av) {
        terminate(core, av.address);
        return;
    }
    ++f.index;                       // execute() never touches callStack, so 'f' is still valid
    ++currentLine;

    settle();
    if (callStack.empty()) finish();
}

void Process::finish() {
    callStack.clear();
    instructions.clear();
    symbols.clear();                 // variables are released when the process finishes
    state.store(ProcessState::FINISHED);
}

void Process::terminate(int core, uint64_t addr) {
    {
        std::lock_guard<std::mutex> lock(mtx);
        violationTime    = Timestamp::clockTime();
        violationAddress = addr;
    }
    addLog(core, "Memory access violation: " + Timestamp::hex(addr) + " invalid.");
    callStack.clear();
    instructions.clear();
    linesToGenerate = 0;
    symbols.clear();
    state.store(ProcessState::TERMINATED);
}

std::string Process::getViolationTime() const {
    std::lock_guard<std::mutex> lock(mtx);
    return violationTime;
}

uint64_t Process::getViolationAddress() const {
    std::lock_guard<std::mutex> lock(mtx);
    return violationAddress;
}

// ---------------- variables ----------------
bool Process::slotFor(const std::string& varName, uint64_t& addr) {
    auto it = symbols.find(varName);
    if (it != symbols.end()) { addr = it->second * 2; return true; }
    if (symbols.size() >= MAX_VARIABLES) return false;   // symbol table full: ignored
    const size_t slot = symbols.size();
    symbols[varName] = slot;
    addr = slot * 2;
    memory->write16(*this, addr, 0);                     // a new variable starts at 0
    return true;
}

uint16_t Process::getVariable(const std::string& varName) {
    uint64_t addr = 0;
    if (!slotFor(varName, addr)) return 0;
    return memory->read16(*this, addr);
}

void Process::setVariable(const std::string& varName, uint16_t value) {
    uint64_t addr = 0;
    if (!slotFor(varName, addr)) return;
    memory->write16(*this, addr, value);
}

// ---------------- logs ----------------
void Process::addLog(int core, const std::string& msg) {
    LogEntry entry{Timestamp::now(), core, msg};
    std::lock_guard<std::mutex> lock(mtx);
    logs.push_back(std::move(entry));
}

std::vector<LogEntry> Process::getLogs() const {
    std::lock_guard<std::mutex> lock(mtx);
    return logs;
}

// ---------------- sleeping ----------------
void Process::sleepFor(uint64_t ticks) {
    sleepUntilTick.store(CpuClock::now() + ticks);
    state.store(ProcessState::SLEEPING);
}

bool Process::isSleeping() const { return state.load() == ProcessState::SLEEPING; }
bool Process::shouldWake(uint64_t nowTick) const {
    return isSleeping() && nowTick >= sleepUntilTick.load();
}
