#include "eatsbits/eatscript/stdlib.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/abi/host_registry.hpp"
#include <iostream>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <thread>
#include <cmath>
#include <algorithm>
#include <limits>
#include <numbers>

namespace eatsbits::eatscript {

namespace {

using Args = const std::vector<Value>&;
using Kwargs = const std::map<std::string, Value>&;

Value fnPrint(void* ctx, Args args, Kwargs) {
    std::ostringstream ss;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) ss << " ";
        ss << args[i].toString();
    }
    std::string out = ss.str();
    std::cout << out << std::endl;
    if (ctx) static_cast<Evaluator*>(ctx)->addLog(out);
    return Value();
}

Value fnWarn(void* ctx, Args args, Kwargs) {
    std::ostringstream ss;
    ss << "[WARN] ";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) ss << " ";
        ss << args[i].toString();
    }
    std::string out = ss.str();
    std::cerr << out << std::endl;
    if (ctx) static_cast<Evaluator*>(ctx)->addLog(out);
    return Value();
}

Value fnError(void* ctx, Args args, Kwargs) {
    std::ostringstream ss;
    ss << "[ERROR] ";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) ss << " ";
        ss << args[i].toString();
    }
    std::string out = ss.str();
    std::cerr << out << std::endl;
    if (ctx) static_cast<Evaluator*>(ctx)->addLog(out);
    return Value();
}

Value fnAbs(void*, Args args, Kwargs) { return Value(std::abs(args.empty() ? 0.0 : args[0].asNumber())); }

Value fnMin(void*, Args args, Kwargs) {
    if (args.empty()) return Value(0.0);
    if (args.size() == 1) return args[0];
    double m = args[0].asNumber();
    for (size_t i = 1; i < args.size(); ++i) m = std::min(m, args[i].asNumber());
    return Value(m);
}

Value fnMax(void*, Args args, Kwargs) {
    if (args.empty()) return Value(0.0);
    if (args.size() == 1) return args[0];
    double m = args[0].asNumber();
    for (size_t i = 1; i < args.size(); ++i) m = std::max(m, args[i].asNumber());
    return Value(m);
}

Value fnClamp(void*, Args args, Kwargs) {
    if (args.size() < 3) return args.empty() ? Value(0.0) : args[0];
    return Value(std::clamp(args[0].asNumber(), args[1].asNumber(), args[2].asNumber()));
}

Value fnMix(void*, Args args, Kwargs) {
    if (args.size() < 3) return args.empty() ? Value(0.0) : args[0];
    double a = args[0].asNumber();
    double b = args[1].asNumber();
    double t = args[2].asNumber();
    return Value(a * (1.0 - t) + b * t);
}

Value fnRound(void*, Args args, Kwargs) { return Value(std::round(args.empty() ? 0.0 : args[0].asNumber())); }
Value fnCeil(void*, Args args, Kwargs) { return Value(std::ceil(args.empty() ? 0.0 : args[0].asNumber())); }
Value fnPow(void*, Args args, Kwargs) {
    return Value(std::pow(args.size() > 0 ? args[0].asNumber() : 0.0, args.size() > 1 ? args[1].asNumber() : 1.0));
}
Value fnLog(void*, Args args, Kwargs) {
    double v = args.empty() ? 1.0 : args[0].asNumber();
    return Value(v > 0.0 ? std::log(v) : -std::numeric_limits<double>::infinity());
}
Value fnLog10(void*, Args args, Kwargs) {
    double v = args.empty() ? 1.0 : args[0].asNumber();
    return Value(v > 0.0 ? std::log10(v) : -std::numeric_limits<double>::infinity());
}
Value fnTan(void*, Args args, Kwargs) { return Value(std::tan(args.empty() ? 0.0 : args[0].asNumber())); }
Value fnAsin(void*, Args args, Kwargs) { return Value(std::asin(std::clamp(args.empty() ? 0.0 : args[0].asNumber(), -1.0, 1.0))); }
Value fnAcos(void*, Args args, Kwargs) { return Value(std::acos(std::clamp(args.empty() ? 0.0 : args[0].asNumber(), -1.0, 1.0))); }
Value fnAtan(void*, Args args, Kwargs) { return Value(std::atan(args.empty() ? 0.0 : args[0].asNumber())); }
Value fnAtan2(void*, Args args, Kwargs) {
    return Value(std::atan2(args.size() > 0 ? args[0].asNumber() : 0.0, args.size() > 1 ? args[1].asNumber() : 0.0));
}
Value fnLerp(void*, Args args, Kwargs) {
    double a = args.size() > 0 ? args[0].asNumber() : 0.0;
    double b = args.size() > 1 ? args[1].asNumber() : 0.0;
    double t = args.size() > 2 ? args[2].asNumber() : 0.0;
    return Value(a + (b - a) * t);
}

Value fnStr(void*, Args args, Kwargs) { return Value(args.empty() ? "" : args[0].toString()); }

Value fnLen(void*, Args args, Kwargs) {
    if (args.empty()) return Value(0.0);
    const auto& v = args[0];
    if (v.isString()) return Value(static_cast<double>(v.asString().length()));
    if (v.isList()) return Value(static_cast<double>(v.asList().size()));
    if (v.isDict()) return Value(static_cast<double>(v.asDict().size()));
    return Value(0.0);
}

Value fnStrUpper(void*, Args args, Kwargs) {
    if (args.empty()) return Value("");
    std::string s = args[0].asString();
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return Value(s);
}

Value fnStrLower(void*, Args args, Kwargs) {
    if (args.empty()) return Value("");
    std::string s = args[0].asString();
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return Value(s);
}

Value fnStrTrim(void*, Args args, Kwargs) {
    if (args.empty()) return Value("");
    std::string s = args[0].asString();
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return Value("");
    size_t end = s.find_last_not_of(" \t\r\n");
    return Value(s.substr(start, end - start + 1));
}

Value fnStrStartsWith(void*, Args args, Kwargs) {
    if (args.size() < 2) return Value(false);
    return Value(args[0].asString().rfind(args[1].asString(), 0) == 0);
}

Value fnStrEndsWith(void*, Args args, Kwargs) {
    if (args.size() < 2) return Value(false);
    const std::string& s = args[0].asString();
    const std::string& suffix = args[1].asString();
    if (s.length() < suffix.length()) return Value(false);
    return Value(s.compare(s.length() - suffix.length(), suffix.length(), suffix) == 0);
}

Value fnStrContains(void*, Args args, Kwargs) {
    if (args.size() < 2) return Value(false);
    return Value(args[0].asString().find(args[1].asString()) != std::string::npos);
}

Value fnStrFind(void*, Args args, Kwargs) {
    if (args.size() < 2) return Value(-1.0);
    auto pos = args[0].asString().find(args[1].asString());
    return Value(pos != std::string::npos ? static_cast<double>(pos) : -1.0);
}

Value fnStrReplace(void*, Args args, Kwargs) {
    if (args.size() < 3) return args.empty() ? Value("") : args[0];
    std::string s = args[0].asString();
    const std::string& target = args[1].asString();
    const std::string& repl = args[2].asString();
    if (target.empty()) return Value(s);
    size_t pos = 0;
    while ((pos = s.find(target, pos)) != std::string::npos) {
        s.replace(pos, target.length(), repl);
        pos += repl.length();
    }
    return Value(s);
}

Value fnStrSplit(void*, Args args, Kwargs) {
    if (args.empty()) return Value(std::vector<Value>{});
    std::string s = args[0].asString();
    std::string delim = args.size() > 1 ? args[1].asString() : " ";
    std::vector<Value> tokens;
    if (delim.empty()) {
        for (char c : s) tokens.emplace_back(std::string(1, c));
        return Value(tokens);
    }
    size_t start = 0;
    size_t end = s.find(delim);
    while (end != std::string::npos) {
        tokens.emplace_back(s.substr(start, end - start));
        start = end + delim.length();
        end = s.find(delim, start);
    }
    tokens.emplace_back(s.substr(start));
    return Value(tokens);
}

Value fnStrJoin(void*, Args args, Kwargs) {
    if (args.size() < 2) return Value("");
    std::string delim = args[0].asString();
    const auto& listVal = args[1].asList();
    std::string result;
    for (size_t i = 0; i < listVal.size(); ++i) {
        if (i > 0) result += delim;
        result += listVal[i].toString();
    }
    return Value(result);
}

Value fnStrSubstr(void*, Args args, Kwargs) {
    if (args.empty()) return Value("");
    const std::string& s = args[0].asString();
    size_t start = args.size() > 1 ? static_cast<size_t>(std::max(0.0, args[1].asNumber())) : 0;
    if (start >= s.length()) return Value("");
    size_t count = args.size() > 2 ? static_cast<size_t>(std::max(0.0, args[2].asNumber())) : std::string::npos;
    return Value(s.substr(start, count));
}

Value fnSysTime(void*, Args, Kwargs) {
    using namespace std::chrono;
    return Value(duration<double>(system_clock::now().time_since_epoch()).count());
}

Value fnSysClock(void*, Args, Kwargs) {
    using namespace std::chrono;
    return Value(duration<double>(steady_clock::now().time_since_epoch()).count());
}

Value fnSysSleep(void*, Args args, Kwargs) {
    double sec = args.empty() ? 0.0 : args[0].asNumber();
    if (sec > 0.0) std::this_thread::sleep_for(std::chrono::duration<double>(sec));
    return Value(true);
}

Value fnSysGetEnv(void*, Args args, Kwargs) {
    if (args.empty()) return Value("");
    const char* val = std::getenv(args[0].asString().c_str());
    if (val) return Value(std::string(val));
    return args.size() > 1 ? args[1] : Value("");
}

Value fnSysCwd(void*, Args, Kwargs) {
    std::error_code ec;
    auto p = std::filesystem::current_path(ec);
    return Value(ec ? "" : p.string());
}

Value fnFsExists(void*, Args args, Kwargs) {
    if (args.empty()) return Value(false);
    std::error_code ec;
    return Value(std::filesystem::exists(args[0].asString(), ec));
}

Value fnFsFileSize(void*, Args args, Kwargs) {
    if (args.empty()) return Value(-1.0);
    std::error_code ec;
    auto size = std::filesystem::file_size(args[0].asString(), ec);
    return Value(ec ? -1.0 : static_cast<double>(size));
}

Value fnFsReadFile(void*, Args args, Kwargs) {
    if (args.empty()) return Value("");
    std::ifstream file(args[0].asString(), std::ios::in | std::ios::binary);
    if (!file.is_open()) return Value("");
    std::ostringstream ss;
    ss << file.rdbuf();
    return Value(ss.str());
}

Value fnFsWriteFile(void*, Args args, Kwargs) {
    if (args.size() < 2) return Value(false);
    std::ofstream file(args[0].asString(), std::ios::out | std::ios::binary);
    if (!file.is_open()) return Value(false);
    file << args[1].asString();
    return Value(true);
}

Value fnFsListDir(void*, Args args, Kwargs) {
    std::string dirPath = args.empty() ? "." : args[0].asString();
    std::error_code ec;
    std::vector<Value> files;
    for (const auto& entry : std::filesystem::directory_iterator(dirPath, ec)) {
        files.emplace_back(entry.path().filename().string());
    }
    return Value(files);
}

constexpr NativeMethodEntry kGlobalFuncs[] = {
    {"print",   fnPrint},
    {"println", fnPrint},
    {"abs",     fnAbs},
    {"min",     fnMin},
    {"max",     fnMax},
    {"clamp",   fnClamp},
    {"mix",     fnMix},
    {"lerp",    fnMix},
    {"str",     fnStr},
    {"len",     fnLen}
};

constexpr NativeMethodEntry kConsoleMethods[] = {
    {"log",   fnPrint},
    {"info",  fnPrint},
    {"warn",  fnWarn},
    {"error", fnError}
};

constexpr NativeMethodEntry kMathMethods[] = {
    {"abs",   fnAbs},
    {"min",   fnMin},
    {"max",   fnMax},
    {"clamp", fnClamp},
    {"mix",   fnMix},
    {"lerp",  fnLerp},
    {"round", fnRound},
    {"ceil",  fnCeil},
    {"pow",   fnPow},
    {"log",   fnLog},
    {"log10", fnLog10},
    {"tan",   fnTan},
    {"asin",  fnAsin},
    {"acos",  fnAcos},
    {"atan",  fnAtan},
    {"atan2", fnAtan2}
};

constexpr NativeMethodEntry kStringMethods[] = {
    {"len",         fnLen},
    {"upper",       fnStrUpper},
    {"lower",       fnStrLower},
    {"trim",        fnStrTrim},
    {"starts_with", fnStrStartsWith},
    {"ends_with",   fnStrEndsWith},
    {"contains",    fnStrContains},
    {"find",        fnStrFind},
    {"replace",     fnStrReplace},
    {"split",       fnStrSplit},
    {"join",        fnStrJoin},
    {"substr",      fnStrSubstr}
};

constexpr NativeMethodEntry kSysMethods[] = {
    {"time",   fnSysTime},
    {"clock",  fnSysClock},
    {"sleep",  fnSysSleep},
    {"getenv", fnSysGetEnv},
    {"cwd",    fnSysCwd}
};

constexpr NativeMethodEntry kFsMethods[] = {
    {"exists",     fnFsExists},
    {"file_size",  fnFsFileSize},
    {"read_file",  fnFsReadFile},
    {"write_file", fnFsWriteFile},
    {"list_dir",   fnFsListDir}
};

#define TABLE_ARGS(arr) (arr), (sizeof(arr) / sizeof((arr)[0]))

} // namespace

void registerStandardLibrary(Evaluator& evaluator, abi::HostRegistry* hostRegistry) {
    evaluator.registerNativeFunctionTable(TABLE_ARGS(kGlobalFuncs), &evaluator);

    evaluator.setVariable("console", Value(std::map<std::string, Value>{}));
    evaluator.registerNativeMemberTable("console", TABLE_ARGS(kConsoleMethods), &evaluator);
    evaluator.registerNativeMemberTable("math", TABLE_ARGS(kMathMethods), nullptr);

    evaluator.setVariable("string", Value(std::map<std::string, Value>{}));
    evaluator.registerNativeMemberTable("string", TABLE_ARGS(kStringMethods), nullptr);

    std::map<std::string, Value> sysDict;
    sysDict["version"] = Value("1.0.0");
#if defined(_WIN32)
    sysDict["platform"] = Value("windows");
#elif defined(__APPLE__)
    sysDict["platform"] = Value("darwin");
#elif defined(__EMSCRIPTEN__)
    sysDict["platform"] = Value("wasm");
#else
    sysDict["platform"] = Value("linux");
#endif
    evaluator.setVariable("sys", Value(sysDict));
    evaluator.registerNativeMemberTable("sys", TABLE_ARGS(kSysMethods), nullptr);

    evaluator.setVariable("fs", Value(std::map<std::string, Value>{}));
    evaluator.registerNativeMemberTable("fs", TABLE_ARGS(kFsMethods), nullptr);

    if (hostRegistry) {
        hostRegistry->bindToEvaluator(evaluator);
    }
}

void registerHostStdlib(abi::HostRegistry& hostRegistry) {
    hostRegistry.registerHostFunction("math_clamp", EATS_ABI_TYPE_F64,
        {EATS_ABI_TYPE_F64, EATS_ABI_TYPE_F64, EATS_ABI_TYPE_F64},
        [](const std::vector<EatsAbiValue>& args) -> EatsAbiValue {
            double v = args.size() > 0 ? args[0].as.f64 : 0.0;
            double lo = args.size() > 1 ? args[1].as.f64 : 0.0;
            double hi = args.size() > 2 ? args[2].as.f64 : 0.0;
            return eats_abi_value_f64(std::clamp(v, lo, hi));
        }, "Clamps value between low and high limits");

    hostRegistry.registerHostFunction("math_lerp", EATS_ABI_TYPE_F64,
        {EATS_ABI_TYPE_F64, EATS_ABI_TYPE_F64, EATS_ABI_TYPE_F64},
        [](const std::vector<EatsAbiValue>& args) -> EatsAbiValue {
            double a = args.size() > 0 ? args[0].as.f64 : 0.0;
            double b = args.size() > 1 ? args[1].as.f64 : 0.0;
            double t = args.size() > 2 ? args[2].as.f64 : 0.0;
            return eats_abi_value_f64(a + (b - a) * t);
        }, "Linearly interpolates between a and b by factor t");
}

} // namespace eatsbits::eatscript
