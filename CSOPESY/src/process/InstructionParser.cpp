#include "process/InstructionParser.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <limits>
#include "util/NumberParse.h"

namespace InstructionParser {

namespace {

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string toUpper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

// Splits on any character in 'seps' that is outside quotes and brackets.
// Empty pieces are dropped when dropEmpty is true.
std::vector<std::string> splitTopLevel(const std::string& s, const std::string& seps, bool dropEmpty) {
    std::vector<std::string> parts;
    std::string current;
    int  depth   = 0;
    bool inQuote = false;

    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (inQuote) {
            current.push_back(c);
            if (c == '\\' && i + 1 < s.size()) { current.push_back(s[++i]); continue; }
            if (c == '"') inQuote = false;
            continue;
        }
        if (c == '"') { inQuote = true; current.push_back(c); continue; }
        if (c == '(' || c == '[') ++depth;
        if ((c == ')' || c == ']') && depth > 0) --depth;

        if (depth == 0 && seps.find(c) != std::string::npos) {
            std::string piece = trim(current);
            if (!piece.empty() || !dropEmpty) parts.push_back(piece);
            current.clear();
            continue;
        }
        current.push_back(c);
    }
    std::string piece = trim(current);
    if (!piece.empty() || !dropEmpty) parts.push_back(piece);
    return parts;
}

// Index of the bracket that closes the one at 'open', or npos.
size_t matchingClose(const std::string& s, size_t open) {
    const char o = s[open];
    const char c = (o == '(') ? ')' : ']';
    int  depth   = 0;
    bool inQuote = false;
    for (size_t i = open; i < s.size(); ++i) {
        const char ch = s[i];
        if (inQuote) {
            if (ch == '\\') { ++i; continue; }
            if (ch == '"') inQuote = false;
            continue;
        }
        if (ch == '"') { inQuote = true; continue; }
        if (ch == o) ++depth;
        else if (ch == c && --depth == 0) return i;
    }
    return std::string::npos;
}

bool isIdentifier(const std::string& s) {
    if (s.empty()) return false;
    if (!(std::isalpha(static_cast<unsigned char>(s[0])) || s[0] == '_')) return false;
    for (unsigned char c : s) {
        if (!(std::isalnum(c) || c == '_')) return false;
    }
    return true;
}

bool parseHexDigits(const std::string& digits, uint64_t& out) {
    if (digits.empty()) return false;
    uint64_t v = 0;
    for (unsigned char c : digits) {
        if (!std::isxdigit(c)) return false;
        const uint64_t d = std::isdigit(c) ? c - '0' : (std::toupper(c) - 'A' + 10);
        if (v > (std::numeric_limits<uint64_t>::max() >> 4)) {
            v = std::numeric_limits<uint64_t>::max();     // far outside any process: access violation
        } else {
            v = (v << 4) | d;
        }
    }
    out = v;
    return true;
}

// Memory address: hexadecimal, with or without a 0x prefix.
bool parseAddress(const std::string& s, uint64_t& out) {
    std::string digits = s;
    if (digits.size() >= 2 && digits.front() == '[' && digits.back() == ']') digits = trim(digits.substr(1, digits.size() - 2));
    if (digits.size() > 1 && (digits.back() == 'h' || digits.back() == 'H')) digits.pop_back();   // 500h
    if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) digits = digits.substr(2);
    return parseHexDigits(digits, out);
}

// uint16 literal: decimal or 0x hex, clamped to [0, 65535]. A leading '-' clamps to 0.
bool parseNumber(const std::string& s, uint16_t& out) {
    if (s.empty()) return false;
    std::string body = s;
    bool negative = false;
    if (body[0] == '-' || body[0] == '+') { negative = body[0] == '-'; body = body.substr(1); }
    if (body.empty()) return false;

    uint64_t v = 0;
    if (body.size() > 2 && body[0] == '0' && (body[1] == 'x' || body[1] == 'X')) {
        if (!parseHexDigits(body.substr(2), v)) return false;
    } else {
        for (unsigned char c : body) {
            if (!std::isdigit(c)) return false;
            v = (v > 100000) ? v : v * 10 + (c - '0');   // saturate; clamped below anyway
        }
    }
    out = negative ? 0 : static_cast<uint16_t>(std::min<uint64_t>(v, 65535));
    return true;
}

// Tick / repeat counts: any non-negative number (decimal, 0x hex, 2^n), capped at 2^32 - 1.
bool parseCount(const std::string& s, uint64_t& out) {
    if (!NumberParse::parseSize(s, out)) return false;
    out = std::min<uint64_t>(out, 0xFFFFFFFFULL);
    return true;
}

bool parseOperand(const std::string& s, Operand& out) {
    uint16_t v = 0;
    if (parseNumber(s, v)) { out = Operand::literal(v); return true; }
    if (isIdentifier(s))   { out = Operand::variable(s); return true; }
    return false;
}

// "abc \"x\"" (with quotes) -> abc "x"
bool parseStringLiteral(const std::string& s, std::string& out) {
    if (s.size() < 2 || !((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) return false;
    out.clear();
    for (size_t i = 1; i + 1 < s.size(); ++i) {
        if (s[i] == '\\' && i + 2 < s.size()) {
            const char n = s[++i];
            out.push_back(n == 'n' ? '\n' : n == 't' ? '\t' : n);
        } else {
            out.push_back(s[i]);
        }
    }
    return true;
}

bool parsePrint(const std::string& expr, std::vector<PrintPart>& parts) {
    parts.clear();
    if (trim(expr).empty()) return true;   // PRINT() -> default message
    for (const std::string& piece : splitTopLevel(expr, "+", false)) {
        PrintPart part;
        std::string text;
        if (parseStringLiteral(piece, text)) {
            part.text = text;
        } else if (isIdentifier(piece)) {
            part.isVariable = true;
            part.text = piece;
        } else {
            part.text = piece;   // bare text, printed as written (e.g. PRINT(Hello world))
        }
        parts.push_back(part);
    }
    return true;
}

bool parseList(const std::string& source, int depth,
               std::vector<std::unique_ptr<Instruction>>& out, std::string& error);

std::unique_ptr<Instruction> parseStatement(const std::string& stmt, int depth, std::string& error) {
    // Opcode: leading letters.
    size_t i = 0;
    while (i < stmt.size() && (std::isalpha(static_cast<unsigned char>(stmt[i])) || stmt[i] == '_')) ++i;
    std::string op = toUpper(stmt.substr(0, i));
    if (op == "SUB") op = "SUBTRACT";
    std::string rest = trim(stmt.substr(i));
    if (op.empty()) { error = "missing instruction name in '" + stmt + "'"; return nullptr; }

    // Call form: OP( ... ) -> use what is inside the parentheses.
    if (!rest.empty() && rest[0] == '(') {
        const size_t close = matchingClose(rest, 0);
        if (close != rest.size() - 1) { error = "unbalanced parentheses in '" + stmt + "'"; return nullptr; }
        rest = trim(rest.substr(1, rest.size() - 2));
    }

    if (op == "PRINT") {
        std::vector<PrintPart> parts;
        parsePrint(rest, parts);
        return std::make_unique<PrintInstruction>(std::move(parts));
    }

    const std::vector<std::string> args = splitTopLevel(rest, " \t,=", true);   // DECLARE x = 5 also works
    auto argCount = [&](size_t n) {
        if (args.size() == n) return true;
        error = op + " expects " + std::to_string(n) + " argument(s) in '" + stmt + "'";
        return false;
    };

    if (op == "DECLARE") {
        Operand value;
        if (!argCount(2)) return nullptr;
        if (!isIdentifier(args[0]) || !parseOperand(args[1], value)) { error = "bad DECLARE in '" + stmt + "'"; return nullptr; }
        return std::make_unique<DeclareInstruction>(args[0], value);
    }
    if (op == "ADD" || op == "SUBTRACT") {
        Operand a, b;
        if (!argCount(3)) return nullptr;
        if (!isIdentifier(args[0]) || !parseOperand(args[1], a) || !parseOperand(args[2], b)) {
            error = "bad " + op + " in '" + stmt + "'";
            return nullptr;
        }
        if (op == "ADD") return std::make_unique<AddInstruction>(args[0], a, b);
        return std::make_unique<SubtractInstruction>(args[0], a, b);
    }
    if (op == "READ") {
        uint64_t addr = 0;
        if (!argCount(2)) return nullptr;
        if (!isIdentifier(args[0]) || !parseAddress(args[1], addr)) { error = "bad READ in '" + stmt + "'"; return nullptr; }
        return std::make_unique<ReadInstruction>(args[0], addr);
    }
    if (op == "WRITE") {
        uint64_t addr = 0;
        Operand value;
        if (!argCount(2)) return nullptr;
        if (!parseAddress(args[0], addr) || !parseOperand(args[1], value)) { error = "bad WRITE in '" + stmt + "'"; return nullptr; }
        return std::make_unique<WriteInstruction>(addr, value);
    }
    if (op == "SLEEP") {
        uint64_t ticks = 0;
        if (!argCount(1)) return nullptr;
        if (!parseCount(args[0], ticks)) { error = "bad SLEEP in '" + stmt + "'"; return nullptr; }
        return std::make_unique<SleepInstruction>(ticks);
    }
    if (op == "FOR") {
        uint64_t repeats = 0;
        if (!argCount(2)) return nullptr;
        const std::string& body = args[0];
        if (body.size() < 2 || body.front() != '[' || matchingClose(body, 0) != body.size() - 1 ||
            !parseCount(args[1], repeats)) {
            error = "bad FOR in '" + stmt + "' (expected FOR([ins; ins], repeats))";
            return nullptr;
        }
        std::vector<std::unique_ptr<Instruction>> inner;
        if (!parseList(body.substr(1, body.size() - 2), depth + 1, inner, error)) return nullptr;
        return std::make_unique<ForInstruction>(std::move(inner), static_cast<uint32_t>(repeats));
    }

    error = "unknown instruction '" + op + "'";
    return nullptr;
}

bool parseList(const std::string& source, int depth,
               std::vector<std::unique_ptr<Instruction>>& out, std::string& error) {
    for (const std::string& stmt : splitTopLevel(source, ";", true)) {
        auto ins = parseStatement(stmt, depth, error);
        if (!ins) return false;
        out.push_back(std::move(ins));
    }
    return true;
}

} // namespace

bool parse(const std::string& source,
           std::vector<std::unique_ptr<Instruction>>& out,
           std::string& error) {
    out.clear();
    error.clear();
    return parseList(source, 0, out, error);
}

} // namespace InstructionParser
