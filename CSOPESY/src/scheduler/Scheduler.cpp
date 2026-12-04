#include "scheduler/Scheduler.h"
#include "util/CpuClock.h"

Scheduler::Scheduler(const Config& cfg, ProcessTable& t, MemoryManager& m)
    : config(cfg), table(t), memory(m) {
    for (int i = 0; i < config.numCpu; ++i) {
        cores.push_back(std::make_unique<CpuCore>(i, *this));
    }
}

Scheduler::~Scheduler() { stop(); }

// ---------------- ready queue ----------------
void Scheduler::addProcess(std::shared_ptr<Process> p) {
    p->setCoreId(-1);
    p->setState(ProcessState::READY);
    std::lock_guard<std::mutex> lock(mtx);
    readyQueue.push(std::move(p));
}

std::shared_ptr<Process> Scheduler::nextProcess() {
    std::lock_guard<std::mutex> lock(mtx);
    if (readyQueue.empty()) return nullptr;
    auto p = readyQueue.front();
    readyQueue.pop();
    return p;
}

void Scheduler::onProcessYield(std::shared_ptr<Process> p) { addProcess(std::move(p)); }

void Scheduler::onProcessSleep(std::shared_ptr<Process> p) {
    p->setCoreId(-1);
    std::lock_guard<std::mutex> lock(mtx);
    sleeping.push_back(std::move(p));
}

void Scheduler::onProcessFinished(std::shared_ptr<Process> p) {
    p->setCoreId(-1);
    memory.release(*p);              // frames and backing-store slots go back to the pool
    table.moveToFinished(std::move(p));
}

// Runs at the end of a tick, so SLEEP(X) keeps the process off the CPU for X full ticks.
void Scheduler::wakeSleepers(uint64_t nowTick) {
    std::vector<std::shared_ptr<Process>> woken;
    {
        std::lock_guard<std::mutex> lock(mtx);
        for (auto it = sleeping.begin(); it != sleeping.end();) {
            if ((*it)->shouldWake(nowTick)) { woken.push_back(*it); it = sleeping.erase(it); }
            else                            { ++it; }
        }
    }
    for (auto& p : woken) addProcess(std::move(p));
}

// ---------------- clock + barrier ----------------
void Scheduler::setTickListener(std::function<void()> listener) {
    tickListener = std::move(listener);
}

void Scheduler::start() {
    if (started) return;
    started = true;
    for (auto& core : cores) core->start();
    clock = std::thread(&Scheduler::clockLoop, this);
}

void Scheduler::stop() {
    {
        std::lock_guard<std::mutex> lock(tickMtx);
        stopping = true;
    }
    tickCv.notify_all();
    doneCv.notify_all();
    if (clock.joinable()) clock.join();
    for (auto& core : cores) core->stop();
}

void Scheduler::clockLoop() {
    const int numCores = static_cast<int>(cores.size());
    // Fixed deadlines (not sleep_for) so OS timer granularity doesn't slow the average tick rate.
    auto nextTick = std::chrono::steady_clock::now();
    while (true) {
        CpuClock::increment();

        {
            std::unique_lock<std::mutex> lock(tickMtx);
            if (stopping) return;
            ++tickGen;
            coresDone = 0;
            tickCv.notify_all();
            doneCv.wait(lock, [&] { return coresDone == numCores || stopping; });
            if (stopping) return;
        }

        wakeSleepers(CpuClock::now());
        if (tickListener) tickListener();

        const std::chrono::milliseconds period(config.tickMs);   // tick-ms in config.txt (default 10)
        nextTick += period;
        const auto now = std::chrono::steady_clock::now();
        if (now - nextTick > 10 * period) nextTick = now;   // far behind (heavy load): don't burst
        std::this_thread::sleep_until(nextTick);
    }
}

bool Scheduler::waitForTick(uint64_t& lastSeen) {
    std::unique_lock<std::mutex> lock(tickMtx);
    tickCv.wait(lock, [&] { return tickGen > lastSeen || stopping; });
    if (stopping) return false;
    lastSeen = tickGen;
    return true;
}

void Scheduler::tickDone() {
    std::lock_guard<std::mutex> lock(tickMtx);
    if (++coresDone == static_cast<int>(cores.size())) doneCv.notify_one();
}

// ---------------- report helpers ----------------
int Scheduler::coresUsed() const {
    int used = 0;
    for (const auto& core : cores) if (core->isBusy()) ++used;
    return used;
}

int Scheduler::coresAvailable() const { return static_cast<int>(cores.size()) - coresUsed(); }

float Scheduler::cpuUtilization() const {
    if (cores.empty()) return 0.f;
    return 100.f * static_cast<float>(coresUsed()) / static_cast<float>(cores.size());
}

uint64_t Scheduler::activeTicks() const {
    uint64_t total = 0;
    for (const auto& core : cores) total += core->getActiveTicks();
    return total;
}

uint64_t Scheduler::idleTicks() const {
    uint64_t total = 0;
    for (const auto& core : cores) total += core->getIdleTicks();
    return total;
}
