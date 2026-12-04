#include "console/MainMenu.h"
#include "console/ConsoleUI.h"
#include "console/ProcessScreen.h"
#include "process/InstructionGenerator.h"
#include "process/InstructionParser.h"
#include "util/NumberParse.h"
#include "report/MemoryReport.h"
#include "report/ReportGenerator.h"
#include "scheduler/FCFSScheduler.h"
#include "scheduler/RRScheduler.h"
#include "util/Timestamp.h"

#include <cctype>
#include <filesystem>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

constexpr uint64_t DEFAULT_CUSTOM_MEMORY = Config::MAX_MEM;   // screen -c without a size

// Folder that holds the running executable ("" if unknown).
std::string executableDirectory() {
    std::error_code ec;
#ifdef _WIN32
    char buf[MAX_PATH * 4] = {0};
    const DWORD n = GetModuleFileNameA(nullptr, buf, sizeof(buf));
    if (n == 0 || n >= sizeof(buf)) return "";
    return std::filesystem::path(buf).parent_path().string();
#else
    const auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    return ec ? "" : exe.parent_path().string();
#endif
}

std::string violationMessage(const Process& p) {
    return "Process " + p.getName() + " shut down due to memory access violation error that occurred at " +
           p.getViolationTime() + ". " + Timestamp::hex(p.getViolationAddress()) + " invalid.";
}

} // namespace

MainMenu::MainMenu(AppContext& c) : ctx(c) {}

void MainMenu::initialize(const std::string& path) {
    std::vector<std::string> candidates;
    if (!path.empty()) candidates.push_back(path);
    candidates.push_back("config.txt");
    const std::string exeDir = executableDirectory();
    if (!exeDir.empty()) candidates.push_back((std::filesystem::path(exeDir) / "config.txt").string());

    std::string used;
    for (const auto& c : candidates) {
        if (ctx.config.loadFromFile(c)) { used = c; break; }
        if (c == path) ConsoleUI::println("Could not open '" + path + "', trying config.txt instead.");
    }
    if (used.empty()) {
        ConsoleUI::println("Initialization failed: " + ctx.config.lastError);
        return;   // stays uninitialized so the user can fix config.txt and retry
    }
    if (used != "config.txt") ConsoleUI::println("Using " + used);
    for (const auto& w : ctx.config.warnings) ConsoleUI::println("Warning: " + w);

    ctx.memory = std::make_unique<MemoryManager>();
    std::string error;
    if (!ctx.memory->init(ctx.config, error)) {
        ConsoleUI::println("Initialization failed: " + error);
        ctx.memory.reset();
        return;
    }

    if (ctx.config.scheduler == "fcfs") ctx.scheduler = std::make_unique<FCFSScheduler>(ctx.config, ctx.table, *ctx.memory);
    else                                ctx.scheduler = std::make_unique<RRScheduler>(ctx.config, ctx.table, *ctx.memory);
    ctx.generator = std::make_unique<ProcessGenerator>(ctx.config, *ctx.scheduler, ctx.table, *ctx.memory);

    // The CPU runs for as long as the console is alive; scheduler-start only controls the generator.
    ProcessGenerator* generator = ctx.generator.get();
    ctx.scheduler->setTickListener([generator] { generator->onTick(); });
    ctx.scheduler->start();

    ctx.initialized = true;
    ConsoleUI::println("Initialized from " + std::filesystem::path(used).filename().string() + ".");
}

void MainMenu::exitConsole() {
    ctx.running = false;
    if (ctx.generator) ctx.generator->stop();
    if (ctx.scheduler) ctx.scheduler->stop();
}

void MainMenu::schedulerStart() {
    if (ctx.generator->isRunning()) { ConsoleUI::println("Scheduler is already generating processes."); return; }
    ctx.generator->start();
    ConsoleUI::println("Scheduler started generating processes.");
}

void MainMenu::schedulerStop() {
    if (!ctx.generator->isRunning()) { ConsoleUI::println("Scheduler is not generating processes."); return; }
    ctx.generator->stop();
    ConsoleUI::println("Scheduler stopped generating processes.");
}

void MainMenu::reportUtil() {
    const std::string path = "csopesy-log.txt";
    ReportGenerator report(*ctx.scheduler, ctx.table);
    if (!report.saveToFile(path)) {
        ConsoleUI::println("Could not write " + path + ".");
        return;
    }
    std::error_code ec;
    const auto full = std::filesystem::absolute(path, ec);
    ConsoleUI::println("Report generated at " + (ec ? path : full.generic_string()) + "!");
}

void MainMenu::processSmi() {
    ConsoleUI::print(MemoryReport(*ctx.scheduler, ctx.table, *ctx.memory).processSmi());
}

void MainMenu::vmstat() {
    ConsoleUI::print(MemoryReport(*ctx.scheduler, ctx.table, *ctx.memory).vmstat());
}

// Accepts 256, 0x100, 2^8, 256B, 1K, ... (see NumberParse). With
// enforce-mem-limits (default, as the spec requires) the size must be a power
// of 2 in [64, 65536]; without it any number is accepted.
bool MainMenu::parseMemorySize(const std::string& text, uint64_t& out) const {
    uint64_t v = 0;
    if (!NumberParse::parseSize(text, v) ||
        (ctx.config.enforceMemLimits && !Config::isValidMemorySize(v))) {
        ConsoleUI::println("invalid memory allocation");
        return false;
    }
    out = v;
    return true;
}

void MainMenu::screenCreate(const std::string& name, const std::string& memorySize) {
    uint64_t size = 0;
    if (memorySize.empty()) {   // old MO1 form "screen -s <name>": roll a size like scheduler-start
        size = InstructionGenerator::randomMemorySize(ctx.config.minMemPerProc, ctx.config.maxMemPerProc);
    } else if (!parseMemorySize(memorySize, size)) {
        return;
    }
    if (ctx.table.isActive(name)) {
        ConsoleUI::println("Process " + name + " already exists.");
        return;
    }
    attach(ctx.generator->spawn(name, size));
}

void MainMenu::screenCustom(const std::string& name, const std::string& memorySize,
                            const std::string& instructions) {
    uint64_t size = DEFAULT_CUSTOM_MEMORY;
    if (!memorySize.empty() && !parseMemorySize(memorySize, size)) return;

    std::vector<std::unique_ptr<Instruction>> program;
    std::string error;
    if (!InstructionParser::parse(instructions, program, error)) {
        ConsoleUI::println("invalid command");
        ConsoleUI::println(ConsoleUI::colorize("(" + error + ")", ConsoleUI::Color::Gray));
        return;
    }
    const uint64_t limit = ctx.config.maxCustomIns;   // 0 = no limit
    if (limit != 0 && (program.empty() || program.size() > limit)) {
        ConsoleUI::println("invalid command");
        return;
    }
    if (ctx.table.isActive(name)) {
        ConsoleUI::println("Process " + name + " already exists.");
        return;
    }
    attach(ctx.generator->spawn(name, size, std::move(program)));
}

void MainMenu::screenResume(const std::string& name) {
    auto p = ctx.table.findAny(name);
    if (p && p->isTerminated()) {
        ConsoleUI::println(violationMessage(*p));
        return;
    }
    if (!p || p->isDone()) {
        ConsoleUI::println("Process " + name + " not found.");
        return;
    }
    attach(p);
}

void MainMenu::screenList() {
    ReportGenerator(*ctx.scheduler, ctx.table).print();
}

void MainMenu::attach(std::shared_ptr<Process> p) {
    ProcessScreen(std::move(p)).run();
    ConsoleUI::clearScreen();          // back to the main menu
    ConsoleUI::printBanner();
}
