#include "config/Config.h"
#include "util/NumberParse.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>

namespace {

constexpr uint64_t TWO_POW_32 = 4294967296ULL;   // 2^32

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string stripQuotes(std::string s) {
    s = trim(s);
    if (s.size() >= 2 &&
        ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
        s = trim(s.substr(1, s.size() - 2));
    }
    return s;
}

// Parameters from the spec: a warning is printed if one is missing.
const char* const SPEC_KEYS[] = {
    "num-cpu", "scheduler", "quantum-cycles", "batch-process-freq",
    "min-ins", "max-ins", "delays-per-exec",
    "max-overall-mem", "mem-per-frame", "min-mem-per-proc", "max-mem-per-proc"
};
// Optional extras: silently default when missing.
const char* const EXTRA_KEYS[] = { "enforce-mem-limits", "max-custom-ins", "tick-ms" };

} // namespace

bool Config::isValidMemorySize(uint64_t v) {
    return v >= MIN_MEM && v <= MAX_MEM && (v & (v - 1)) == 0;
}

bool Config::loadFromFile(const std::string& path) {
    lastError.clear();
    std::vector<std::string> notes;
    auto warn = [&notes](const std::string& s) { notes.push_back(s); };

    std::ifstream file(path);
    if (!file.is_open()) {
        lastError = "Could not open '" + path + "'.";
        return false;
    }

    std::set<std::string> known(std::begin(SPEC_KEYS), std::end(SPEC_KEYS));
    known.insert(std::begin(EXTRA_KEYS), std::end(EXTRA_KEYS));
    std::set<std::string> seen;

    Config c;   // start from defaults; committed at the end
    uint64_t cpus = static_cast<uint64_t>(c.numCpu);

    std::string line;
    int lineNo = 0;
    while (std::getline(file, line)) {
        ++lineNo;
        // Strip comments and BOM.
        if (lineNo == 1 && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line = line.substr(3);
        const auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = trim(line);
        if (line.empty()) continue;

        // key / value split on whitespace, '=' or ':'
        size_t split = line.find_first_of(" \t=:");
        std::string key   = toLower(trim(line.substr(0, split)));
        std::string value = (split == std::string::npos) ? "" : line.substr(split + 1);
        value = trim(value);
        if (!value.empty() && (value[0] == '=' || value[0] == ':')) value = trim(value.substr(1));
        value = stripQuotes(value);

        std::replace(key.begin(), key.end(), '_', '-');
        key = stripQuotes(key);
        if (key == "delay-per-exec") key = "delays-per-exec";   // spec spells it both ways

        const std::string where = "Line " + std::to_string(lineNo) + ": ";
        if (known.find(key) == known.end()) {
            warn(where + "unknown parameter '" + key + "' ignored.");
            continue;
        }
        if (value.empty()) {
            warn(where + "no value for '" + key + "', default kept.");
            continue;
        }

        if (key == "scheduler") {
            std::string v = toLower(value);
            v.erase(std::remove_if(v.begin(), v.end(), [](unsigned char ch) { return ch == '-' || ch == '_' || ch == ' '; }), v.end());
            if (v == "rr" || v == "roundrobin") c.scheduler = "rr";
            else if (v == "fcfs" || v == "fifo" || v == "firstcomefirstserve" || v == "firstcomefirstserved") c.scheduler = "fcfs";
            else { warn(where + "unknown scheduler '" + value + "', using \"rr\"."); c.scheduler = "rr"; }
        } else if (key == "enforce-mem-limits") {
            bool b = true;
            if (!NumberParse::parseBool(value, b)) { warn(where + "'" + key + "' must be true/false, default kept."); continue; }
            c.enforceMemLimits = b;
        } else {
            uint64_t n = 0;
            if (!NumberParse::parseSize(value, n)) {
                warn(where + "'" + key + "' is not a number (got '" + value + "'), default kept.");
                continue;
            }
            if      (key == "num-cpu")            cpus                 = n;
            else if (key == "quantum-cycles")     c.quantumCycles      = n;
            else if (key == "batch-process-freq") c.batchProcessFreq   = n;
            else if (key == "min-ins")            c.minIns             = n;
            else if (key == "max-ins")            c.maxIns             = n;
            else if (key == "delays-per-exec")    c.delaysPerExec      = n;
            else if (key == "max-overall-mem")    c.maxOverallMem      = n;
            else if (key == "mem-per-frame")      c.memPerFrame        = n;
            else if (key == "min-mem-per-proc")   c.minMemPerProc      = n;
            else if (key == "max-mem-per-proc")   c.maxMemPerProc      = n;
            else if (key == "max-custom-ins")     c.maxCustomIns       = n;
            else if (key == "tick-ms")            c.tickMs             = n;
        }
        seen.insert(key);
    }

    for (const char* key : SPEC_KEYS) {
        if (seen.find(key) == seen.end()) warn(std::string("'") + key + "' not found, using the default value.");
    }

    // ---- make every value usable; note values outside the spec ----
    auto outsideSpec = [&](const std::string& key, uint64_t v, const std::string& range) {
        warn("'" + key + "' = " + std::to_string(v) + " is outside the spec range " + range + ", used anyway.");
    };

    if (cpus < 1)                 { warn("'num-cpu' must be at least 1, using 1."); cpus = 1; }
    if (cpus > MAX_CPUS)          { warn("'num-cpu' capped at " + std::to_string(MAX_CPUS) + "."); cpus = MAX_CPUS; }
    else if (cpus > 128)          outsideSpec("num-cpu", cpus, "[1, 128]");
    c.numCpu = static_cast<int>(cpus);

    if (c.quantumCycles < 1)      { warn("'quantum-cycles' must be at least 1, using 1."); c.quantumCycles = 1; }
    else if (c.quantumCycles > TWO_POW_32) outsideSpec("quantum-cycles", c.quantumCycles, "[1, 2^32]");
    if (c.batchProcessFreq < 1)   { warn("'batch-process-freq' must be at least 1, using 1."); c.batchProcessFreq = 1; }
    else if (c.batchProcessFreq > TWO_POW_32) outsideSpec("batch-process-freq", c.batchProcessFreq, "[1, 2^32]");
    if (c.minIns < 1)             { warn("'min-ins' must be at least 1, using 1."); c.minIns = 1; }
    else if (c.minIns > TWO_POW_32) outsideSpec("min-ins", c.minIns, "[1, 2^32]");
    if (c.maxIns < 1)             { warn("'max-ins' must be at least 1, using 1."); c.maxIns = 1; }
    else if (c.maxIns > TWO_POW_32) outsideSpec("max-ins", c.maxIns, "[1, 2^32]");
    if (c.minIns > c.maxIns)      { warn("'min-ins' > 'max-ins', the two were swapped."); std::swap(c.minIns, c.maxIns); }
    if (c.delaysPerExec > TWO_POW_32) outsideSpec("delays-per-exec", c.delaysPerExec, "[0, 2^32]");

    if (c.maxOverallMem < 1)      { warn("'max-overall-mem' must be at least 1, using 16384."); c.maxOverallMem = 16384; }
    if (c.maxOverallMem > MAX_PHYSICAL) {
        warn("'max-overall-mem' capped at 2^30 bytes (it is really allocated)."); c.maxOverallMem = MAX_PHYSICAL;
    }
    if (c.memPerFrame < 1)        { warn("'mem-per-frame' must be at least 1, using 64."); c.memPerFrame = 64; }
    if (c.memPerFrame > c.maxOverallMem) {
        warn("'mem-per-frame' > 'max-overall-mem', using one frame of " + std::to_string(c.maxOverallMem) + " bytes.");
        c.memPerFrame = c.maxOverallMem;
    }
    if (c.minMemPerProc < 1)      { warn("'min-mem-per-proc' must be at least 1, using 64."); c.minMemPerProc = 64; }
    if (c.maxMemPerProc < 1)      { warn("'max-mem-per-proc' must be at least 1, using 64."); c.maxMemPerProc = 64; }
    if (c.minMemPerProc > c.maxMemPerProc) {
        warn("'min-mem-per-proc' > 'max-mem-per-proc', the two were swapped."); std::swap(c.minMemPerProc, c.maxMemPerProc);
    }
    const std::pair<const char*, uint64_t> memKeys[] = {
        {"max-overall-mem", c.maxOverallMem}, {"mem-per-frame", c.memPerFrame},
        {"min-mem-per-proc", c.minMemPerProc}, {"max-mem-per-proc", c.maxMemPerProc}};
    for (const auto& [key, v] : memKeys) {
        if (!isValidMemorySize(v)) outsideSpec(key, v, "(power of 2 in [64, 65536])");
    }
    if (c.maxOverallMem % c.memPerFrame != 0) {
        warn("'max-overall-mem' is not a multiple of 'mem-per-frame'; the last " +
             std::to_string(c.maxOverallMem % c.memPerFrame) + " bytes are unused.");
    }

    *this = c;
    warnings = std::move(notes);
    return true;
}
