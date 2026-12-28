#ifndef EATS_EVALUATOR_HPP
#define EATS_EVALUATOR_HPP

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <variant>
#include "ast.hpp"

namespace eatsbits::eatscript {

struct Value;

using HostFunction = std::function<Value(const std::vector<Value>& args,
                                         const std::map<std::string, Value>& kwargs)>;

using RawHostFunction = Value(*)(void* ctx,
                                 const std::vector<Value>& args,
                                 const std::map<std::string, Value>& kwargs);

struct NativeMethodEntry {
    const char* name;
    RawHostFunction fn;
};

struct NativeMethodBinding {
    RawHostFunction fn{nullptr};
    void* ctx{nullptr};
};

/**
 * Dynamically-typed Value representation for Eatscript control-plane evaluation.
 * Used for presets, GUI definitions, tracker note structures, and DAW macros.
 */
struct Value {
    enum class Type : uint8_t {
        Nil,
        Number,
        String,
        Boolean,
        List,
        Dict,
        Function
    };

    using ListPtr   = std::shared_ptr<std::vector<Value>>;
    using DictPtr   = std::shared_ptr<std::map<std::string, Value>>;
    using HostFnPtr = std::shared_ptr<HostFunction>;
    using FuncDefPtr = std::shared_ptr<FunctionDef>;
    using Storage   = std::variant<
        std::monostate,
        double,
        bool,
        std::string,
        ListPtr,
        DictPtr,
        HostFnPtr,
        FuncDefPtr
    >;

    Type type{Type::Nil};
    Storage data_{std::monostate{}};

    Value() noexcept = default;
    explicit Value(double num) noexcept : type(Type::Number), data_(num) {}
    explicit Value(int num) noexcept : type(Type::Number), data_(static_cast<double>(num)) {}
    explicit Value(uint32_t num) noexcept : type(Type::Number), data_(static_cast<double>(num)) {}
    explicit Value(std::string str) : type(Type::String), data_(std::move(str)) {}
    explicit Value(const char* str) : type(Type::String), data_(std::string(str ? str : "")) {}
    explicit Value(bool b) noexcept : type(Type::Boolean), data_(b) {}
    explicit Value(std::vector<Value> list)
        : type(Type::List), data_(std::make_shared<std::vector<Value>>(std::move(list))) {}
    explicit Value(std::map<std::string, Value> dict)
        : type(Type::Dict), data_(std::make_shared<std::map<std::string, Value>>(std::move(dict))) {}
    explicit Value(HostFunction fn)
        : type(Type::Function), data_(std::make_shared<HostFunction>(std::move(fn))) {}
    explicit Value(std::shared_ptr<FunctionDef> fn)
        : type(Type::Function), data_(std::move(fn)) {}

    Value(const Value&) = default;
    Value(Value&&) noexcept = default;
    Value& operator=(const Value&) = default;
    Value& operator=(Value&&) noexcept = default;
    ~Value() = default;

    [[nodiscard]] bool isNil() const noexcept { return type == Type::Nil; }
    [[nodiscard]] bool isNumber() const noexcept { return type == Type::Number; }
    [[nodiscard]] bool isString() const noexcept { return type == Type::String; }
    [[nodiscard]] bool isBoolean() const noexcept { return type == Type::Boolean; }
    [[nodiscard]] bool isList() const noexcept { return type == Type::List; }
    [[nodiscard]] bool isDict() const noexcept { return type == Type::Dict; }
    [[nodiscard]] bool isFunction() const noexcept { return type == Type::Function; }

    [[nodiscard]] double asNumber(double fallback = 0.0) const noexcept {
        if (isNumber()) return std::get<double>(data_);
        if (isBoolean()) return std::get<bool>(data_) ? 1.0 : 0.0;
        return fallback;
    }

    [[nodiscard]] float asFloat(float fallback = 0.0f) const noexcept {
        return static_cast<float>(asNumber(fallback));
    }

    [[nodiscard]] int asInt(int fallback = 0) const noexcept {
        return static_cast<int>(asNumber(fallback));
    }

    [[nodiscard]] const std::string& asString() const noexcept {
        static const std::string empty;
        return isString() ? std::get<std::string>(data_) : empty;
    }

    [[nodiscard]] bool asBoolean(bool fallback = false) const noexcept {
        if (isBoolean()) return std::get<bool>(data_);
        if (isNumber()) return std::get<double>(data_) != 0.0;
        if (isString()) return !std::get<std::string>(data_).empty();
        return fallback;
    }

    [[nodiscard]] const std::vector<Value>& asList() const noexcept {
        static const std::vector<Value> empty;
        if (auto* p = std::get_if<ListPtr>(&data_); p && *p) return **p;
        return empty;
    }

    [[nodiscard]] std::vector<Value>& mutableList() {
        auto* p = std::get_if<ListPtr>(&data_);
        if (!p || !*p) {
            type = Type::List;
            data_ = std::make_shared<std::vector<Value>>();
            p = std::get_if<ListPtr>(&data_);
        } else if (p->use_count() > 1) {
            *p = std::make_shared<std::vector<Value>>(**p);
        }
        return **p;
    }

    [[nodiscard]] const std::map<std::string, Value>& asDict() const noexcept {
        static const std::map<std::string, Value> empty;
        if (auto* p = std::get_if<DictPtr>(&data_); p && *p) return **p;
        return empty;
    }

    [[nodiscard]] std::map<std::string, Value>& mutableDict() {
        auto* p = std::get_if<DictPtr>(&data_);
        if (!p || !*p) {
            type = Type::Dict;
            data_ = std::make_shared<std::map<std::string, Value>>();
            p = std::get_if<DictPtr>(&data_);
        } else if (p->use_count() > 1) {
            *p = std::make_shared<std::map<std::string, Value>>(**p);
        }
        return **p;
    }

    [[nodiscard]] const HostFunction* asHostFn() const noexcept {
        if (auto* p = std::get_if<HostFnPtr>(&data_); p && *p && **p) return p->get();
        return nullptr;
    }

    [[nodiscard]] const std::shared_ptr<FunctionDef>& asFuncDef() const noexcept {
        static const std::shared_ptr<FunctionDef> empty;
        if (auto* p = std::get_if<FuncDefPtr>(&data_); p && *p) return *p;
        return empty;
    }

    [[nodiscard]] std::string toString() const;

    [[nodiscard]] bool hasKey(const std::string& key) const {
        if (auto* p = std::get_if<DictPtr>(&data_); p && *p) {
            return (*p)->find(key) != (*p)->end();
        }
        return false;
    }

    [[nodiscard]] Value get(const std::string& key) const {
        return get(key, Value{});
    }

    [[nodiscard]] Value get(const std::string& key, const Value& fallback) const {
        if (auto* p = std::get_if<DictPtr>(&data_); p && *p) {
            auto it = (*p)->find(key);
            if (it != (*p)->end()) return it->second;
        }
        return fallback;
    }
};

/**
 * Helper to resolve positional or keyword arguments from CallExpr execution.
 */
inline Value resolveArg(const std::vector<Value>& args,
                        const std::map<std::string, Value>& kwargs,
                        size_t pos,
                        const std::string& name,
                        Value fallback = Value()) {
    auto it = kwargs.find(name);
    if (it != kwargs.end()) return it->second;
    if (pos < args.size()) return args[pos];
    return fallback;
}

/**
 * Eatscript AST Evaluator for Control Plane operations (presets, GUI metadata, macros).
 * Completely safe for UI and background threads.
 */
class Evaluator {
public:
    Evaluator();

    // Variable and Function Registration
    void setVariable(const std::string& name, Value val);
    [[nodiscard]] Value getVariable(const std::string& name) const;
    [[nodiscard]] bool hasVariable(const std::string& name) const;

    void registerFunction(const std::string& name, HostFunction fn);
    void registerMemberFunction(const std::string& objectName, const std::string& methodName, HostFunction fn);
    void registerNativeFunction(const std::string& name, RawHostFunction fn, void* ctx = nullptr);
    void registerNativeFunctionTable(const NativeMethodEntry* entries, size_t count, void* ctx = nullptr);
    void registerNativeMemberFunction(const std::string& objectName, const std::string& methodName, RawHostFunction fn, void* ctx = nullptr);
    void registerNativeMemberTable(const std::string& objectName, const NativeMethodEntry* entries, size_t count, void* ctx = nullptr);
    [[nodiscard]] HostFunction getMemberFunction(const std::string& objectName, const std::string& methodName) const;

    // Evaluation
    Value evaluate(const Program& program);
    Value evaluateSource(const std::string& source);

    [[nodiscard]] bool hasFunction(const std::string& funcName) const;
    [[nodiscard]] std::vector<std::string> getFunctionNames() const;
    Value callFunction(const std::string& funcName,
                       const std::vector<Value>& args = {},
                       const std::map<std::string, Value>& kwargs = {});
    Value invokeCallable(const Value& callable,
                         const std::vector<Value>& args = {},
                         const std::map<std::string, Value>& kwargs = {});

    // Logging
    void addLog(std::string msg) { logs_.push_back(std::move(msg)); }
    [[nodiscard]] const std::vector<std::string>& getLogs() const noexcept { return logs_; }
    void clearLogs() noexcept { logs_.clear(); }

    [[nodiscard]] const std::string& getLastError() const noexcept { return lastError_; }

private:
    Value evalStmt(Stmt* stmt);
    Value evalExpr(Expr* expr);
    Value evalCall(CallExpr* call);

    void registerBuiltins();

    std::map<std::string, Value> globals_;
    std::vector<std::map<std::string, Value>> localScopes_;
    std::map<std::string, std::map<std::string, HostFunction>> memberFunctions_;
    std::map<std::string, std::map<std::string, NativeMethodBinding>> nativeMemberFunctions_;
    std::map<std::string, NativeMethodBinding> nativeFunctions_;
    std::vector<std::string> logs_;
    std::string lastError_;
    bool returning_{false};
    Value returnValue_;
};

} // namespace eatsbits::eatscript

#endif // EATS_EVALUATOR_HPP
