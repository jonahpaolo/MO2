#include "scheduler/ProcessGenerator.h"
#include "process/InstructionGenerator.h"

ProcessGenerator::ProcessGenerator(const Config& c, Scheduler& s, ProcessTable& t, MemoryManager& m)
    : config(c), scheduler(s), table(t), memory(m) {}

void ProcessGenerator::start()           { running = true; }
void ProcessGenerator::stop()            { running = false; }
bool ProcessGenerator::isRunning() const { return running; }

void ProcessGenerator::onTick() {
    if (!running) { ticksSinceLast = 0; return; }
    if (++ticksSinceLast < config.batchProcessFreq) return;
    ticksSinceLast = 0;
    spawn(nextName(), InstructionGenerator::randomMemorySize(config.minMemPerProc, config.maxMemPerProc));
}

std::shared_ptr<Process> ProcessGenerator::create(const std::string& name, uint64_t memorySize) {
    auto p = std::make_shared<Process>(table.nextId(), name, memorySize);
    p->setMemoryManager(&memory);   // empty page table: pages are loaded on demand
    return p;
}

void ProcessGenerator::enqueue(const std::shared_ptr<Process>& p) {
    table.add(p);
    scheduler.addProcess(p);
}

std::shared_ptr<Process> ProcessGenerator::spawn(const std::string& name, uint64_t memorySize) {
    auto p = create(name, memorySize);
    p->setGeneratedProgram(InstructionGenerator::randomLineCount(config.minIns, config.maxIns));
    enqueue(p);
    return p;
}

std::shared_ptr<Process> ProcessGenerator::spawn(const std::string& name, uint64_t memorySize,
                                                 std::vector<std::unique_ptr<Instruction>> program) {
    auto p = create(name, memorySize);
    p->setInstructions(std::move(program));
    enqueue(p);
    return p;
}

std::string ProcessGenerator::nextName() {
    std::string name;
    do {
        const std::string n = std::to_string(++nameCounter);
        name = "p" + (n.size() < 2 ? "0" + n : n);
    } while (table.nameExists(name));
    return name;
}
