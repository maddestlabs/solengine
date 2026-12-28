#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/eatscript/lexer.hpp"
#include "eatsbits/eatscript/parser.hpp"
#include "solengine/deterministic_rng.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <numbers>
#include <sstream>
#include <iostream>
#include <unordered_map>

namespace eatsbits::eatscript {

std::string Value::toString() const {
    thread_local int sToStringDepth = 0;
    if (sToStringDepth >= 32) {
        return (type == Type::List) ? "[...]" : (type == Type::Dict ? "{...}" : "...");
    }
    struct DepthGuard {
        int& d;
        explicit DepthGuard(int& depth) : d(depth) { ++d; }
        ~DepthGuard() { --d; }
    } guard{sToStringDepth};

    switch (type) {
        case Type::Nil: return "None";
        case Type::Number: {
            std::ostringstream ss;
            ss << asNumber();
            return ss.str();
        }
        case Type::String: return asString();
        case Type::Boolean: return asBoolean() ? "True" : "False";
        case Type::List: {
            const auto& lst = asList();
            std::string out = "[";
            for (size_t i = 0; i < lst.size(); ++i) {
                if (i > 0) out += ", ";
                out += lst[i].toString();
            }
            out += "]";
            return out;
        }
        case Type::Dict: {
            std::string out = "{";
            bool first = true;
            for (const auto& [k, v] : asDict()) {
                if (!first) out += ", ";
                first = false;
                out += "\"" + k + "\": " + v.toString();
            }
            out += "}";
            return out;
        }
        case Type::Function: return "<function>";
    }
    return "";
}

Evaluator::Evaluator() {
    registerBuiltins();
}

void Evaluator::registerBuiltins() {
    // Constants
    globals_["pi"] = Value(std::numbers::pi_v<double>);
    globals_["True"] = Value(true);
    globals_["False"] = Value(false);
    globals_["None"] = Value();

    // Math object namespace
    std::map<std::string, Value> mathDict;
    mathDict["pi"] = Value(std::numbers::pi_v<double>);
    globals_["math"] = Value(mathDict);

    using Args = const std::vector<Value>&;
    using Kwargs = const std::map<std::string, Value>&;

    static constexpr RawHostFunction kSin   = +[](void*, Args a, Kwargs) -> Value { return Value(std::sin(a.empty() ? 0.0 : a[0].asNumber())); };
    static constexpr RawHostFunction kCos   = +[](void*, Args a, Kwargs) -> Value { return Value(std::cos(a.empty() ? 0.0 : a[0].asNumber())); };
    static constexpr RawHostFunction kTanh  = +[](void*, Args a, Kwargs) -> Value { return Value(std::tanh(a.empty() ? 0.0 : a[0].asNumber())); };
    static constexpr RawHostFunction kFloor = +[](void*, Args a, Kwargs) -> Value { return Value(std::floor(a.empty() ? 0.0 : a[0].asNumber())); };
    static constexpr RawHostFunction kSqrt  = +[](void*, Args a, Kwargs) -> Value { return Value(std::sqrt(a.empty() ? 0.0 : a[0].asNumber())); };
    static constexpr RawHostFunction kExp   = +[](void*, Args a, Kwargs) -> Value { return Value(std::exp(a.empty() ? 0.0 : a[0].asNumber())); };
    static constexpr RawHostFunction kAtan2 = +[](void*, Args a, Kwargs) -> Value {
        return Value(std::atan2(a.size() > 0 ? a[0].asNumber() : 0.0, a.size() > 1 ? a[1].asNumber() : 1.0));
    };
    static constexpr RawHostFunction kAbs   = +[](void*, Args a, Kwargs) -> Value { return Value(std::abs(a.empty() ? 0.0 : a[0].asNumber())); };
    static constexpr RawHostFunction kMin   = +[](void*, Args a, Kwargs) -> Value {
        if (a.empty()) return Value(0.0);
        double m = a[0].asNumber();
        for (size_t i = 1; i < a.size(); ++i) m = std::min(m, a[i].asNumber());
        return Value(m);
    };
    static constexpr RawHostFunction kMax   = +[](void*, Args a, Kwargs) -> Value {
        if (a.empty()) return Value(0.0);
        double m = a[0].asNumber();
        for (size_t i = 1; i < a.size(); ++i) m = std::max(m, a[i].asNumber());
        return Value(m);
    };
    static constexpr RawHostFunction kClamp = +[](void*, Args a, Kwargs) -> Value {
        if (a.size() < 3) return Value(a.empty() ? 0.0 : a[0].asNumber());
        return Value(std::clamp(a[0].asNumber(), a[1].asNumber(), a[2].asNumber()));
    };
    static constexpr RawHostFunction kStr   = +[](void*, Args a, Kwargs) -> Value { return Value(a.empty() ? std::string() : a[0].toString()); };
    static constexpr RawHostFunction kInt   = +[](void*, Args a, Kwargs) -> Value { return Value(static_cast<double>(a.empty() ? 0 : a[0].asInt(0))); };
    static constexpr RawHostFunction kLen   = +[](void*, Args a, Kwargs) -> Value {
        if (a.empty()) return Value(0.0);
        const auto& v = a[0];
        if (v.isString()) return Value(static_cast<double>(v.asString().size()));
        if (v.isList()) return Value(static_cast<double>(v.asList().size()));
        if (v.isDict()) return Value(static_cast<double>(v.asDict().size()));
        return Value(0.0);
    };
    static constexpr RawHostFunction kEatParam = +[](void*, Args args, Kwargs kwargs) -> Value {
        std::string name = resolveArg(args, kwargs, 0, "name", Value("Param")).asString();
        double minVal = resolveArg(args, kwargs, 1, "min", Value(0.0)).asNumber();
        double maxVal = resolveArg(args, kwargs, 2, "max", Value(1.0)).asNumber();
        double defVal = resolveArg(args, kwargs, 3, "default", Value(minVal)).asNumber();
        double step = resolveArg(args, kwargs, 4, "step", Value(0.0)).asNumber();
        std::string unit = resolveArg(args, kwargs, 5, "unit", Value("")).asString();
        bool allowVar = resolveArg(args, kwargs, 6, "allow_variance", Value(true)).asBoolean(true);
        std::map<std::string, Value> p;
        p["name"] = Value(name);
        p["min"] = Value(minVal);
        p["max"] = Value(maxVal);
        p["default"] = Value(defVal);
        p["step"] = Value(step);
        p["unit"] = Value(unit);
        p["allow_variance"] = Value(allowVar);
        return Value(p);
    };

    static constexpr NativeMethodEntry kMathBuiltins[] = {
        {"sin", kSin}, {"cos", kCos}, {"tanh", kTanh}, {"floor", kFloor},
        {"sqrt", kSqrt}, {"atan2", kAtan2}, {"exp", kExp}
    };
    static constexpr NativeMethodEntry kGlobalBuiltins[] = {
        {"sin", kSin}, {"cos", kCos}, {"sqrt", kSqrt}, {"atan2", kAtan2},
        {"tanh", kTanh}, {"abs", kAbs}, {"min", kMin}, {"max", kMax},
        {"clamp", kClamp}, {"str", kStr}, {"int", kInt}, {"len", kLen},
        {"param", kEatParam}
    };

    registerNativeMemberTable("math", kMathBuiltins, sizeof(kMathBuiltins) / sizeof(kMathBuiltins[0]));
    registerMemberFunction("math", "random", [rng = solengine::DeterministicRng{42u}](const auto&, const auto&) mutable {
        return Value(rng.nextDouble01());
    });
    registerNativeFunctionTable(kGlobalBuiltins, sizeof(kGlobalBuiltins) / sizeof(kGlobalBuiltins[0]));
    registerNativeMemberFunction("eat", "param", kEatParam);

    // Initial namespace objects
    globals_["eat"] = Value(std::map<std::string, Value>{});
    globals_["project"] = Value(std::map<std::string, Value>{});
}

void Evaluator::setVariable(const std::string& name, Value val) {
    if (!localScopes_.empty()) {
        localScopes_.back()[name] = std::move(val);
        return;
    }
    nativeFunctions_.erase(name);
    globals_[name] = std::move(val);
}

Value Evaluator::getVariable(const std::string& name) const {
    if (!localScopes_.empty()) {
        auto lit = localScopes_.back().find(name);
        if (lit != localScopes_.back().end()) return lit->second;
    }
    auto it = globals_.find(name);
    if (it != globals_.end()) return it->second;
    auto nit = nativeFunctions_.find(name);
    if (nit != nativeFunctions_.end() && nit->second.fn) {
        const NativeMethodBinding binding = nit->second;
        return Value(HostFunction([binding](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) {
            return binding.fn(binding.ctx, args, kwargs);
        }));
    }
    return Value();
}

bool Evaluator::hasVariable(const std::string& name) const {
    if (!localScopes_.empty() && localScopes_.back().find(name) != localScopes_.back().end()) {
        return true;
    }
    return globals_.find(name) != globals_.end() || nativeFunctions_.find(name) != nativeFunctions_.end();
}

void Evaluator::registerFunction(const std::string& name, HostFunction fn) {
    nativeFunctions_.erase(name);
    globals_[name] = Value(std::move(fn));
}

void Evaluator::registerMemberFunction(const std::string& objectName, const std::string& methodName, HostFunction fn) {
    if (auto objIt = nativeMemberFunctions_.find(objectName); objIt != nativeMemberFunctions_.end()) {
        objIt->second.erase(methodName);
    }
    memberFunctions_[objectName][methodName] = std::move(fn);
}

void Evaluator::registerNativeFunction(const std::string& name, RawHostFunction fn, void* ctx) {
    if (!fn) return;
    globals_.erase(name);
    nativeFunctions_[name] = NativeMethodBinding{fn, ctx};
}

void Evaluator::registerNativeFunctionTable(const NativeMethodEntry* entries, size_t count, void* ctx) {
    if (!entries) return;
    for (size_t i = 0; i < count; ++i) {
        if (entries[i].name && entries[i].fn) {
            registerNativeFunction(entries[i].name, entries[i].fn, ctx);
        }
    }
}

void Evaluator::registerNativeMemberFunction(const std::string& objectName, const std::string& methodName, RawHostFunction fn, void* ctx) {
    if (!fn) return;
    if (auto objIt = memberFunctions_.find(objectName); objIt != memberFunctions_.end()) {
        objIt->second.erase(methodName);
    }
    nativeMemberFunctions_[objectName][methodName] = NativeMethodBinding{fn, ctx};
}

void Evaluator::registerNativeMemberTable(const std::string& objectName, const NativeMethodEntry* entries, size_t count, void* ctx) {
    if (!entries) return;
    auto& target = nativeMemberFunctions_[objectName];
    auto mIt = memberFunctions_.find(objectName);
    for (size_t i = 0; i < count; ++i) {
        if (entries[i].name && entries[i].fn) {
            if (mIt != memberFunctions_.end()) mIt->second.erase(entries[i].name);
            target[entries[i].name] = NativeMethodBinding{entries[i].fn, ctx};
        }
    }
}

HostFunction Evaluator::getMemberFunction(const std::string& objectName, const std::string& methodName) const {
    auto nObjIt = nativeMemberFunctions_.find(objectName);
    if (nObjIt != nativeMemberFunctions_.end()) {
        auto mIt = nObjIt->second.find(methodName);
        if (mIt != nObjIt->second.end() && mIt->second.fn) {
            const NativeMethodBinding binding = mIt->second;
            return [binding](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) {
                return binding.fn(binding.ctx, args, kwargs);
            };
        }
    }
    auto objIt = memberFunctions_.find(objectName);
    if (objIt != memberFunctions_.end()) {
        auto mIt = objIt->second.find(methodName);
        if (mIt != objIt->second.end()) {
            return mIt->second;
        }
    }
    return nullptr;
}

Value Evaluator::evaluate(const Program& program) {
    returning_ = false;
    returnValue_ = Value();
    lastError_.clear();

    Value lastVal;
    try {
        for (const auto& stmt : program.statements) {
            lastVal = evalStmt(stmt.get());
            if (returning_) {
                returning_ = false;
                return returnValue_;
            }
        }
    } catch (const std::exception& e) {
        lastError_ = e.what();
    }
    return lastVal;
}

Value Evaluator::evaluateSource(const std::string& source) {
    try {
        static std::mutex sAstCacheMutex;
        static std::unordered_map<std::string, std::shared_ptr<const Program>> sAstCache;

        std::shared_ptr<const Program> prog;
        {
            std::lock_guard<std::mutex> lock(sAstCacheMutex);
            auto it = sAstCache.find(source);
            if (it != sAstCache.end()) {
                prog = it->second;
            }
        }
        if (!prog) {
            Lexer lexer(source);
            auto tokens = lexer.tokenize();
            Parser parser(std::move(tokens));
            auto parsed = parser.parse();
            if (!parsed) {
                lastError_ = "Failed to parse program";
                return Value();
            }
            prog = std::shared_ptr<const Program>(std::move(parsed));
            std::lock_guard<std::mutex> lock(sAstCacheMutex);
            if (sAstCache.size() >= 64) {
                sAstCache.clear();
            }
            sAstCache[source] = prog;
        }
        return evaluate(*prog);
    } catch (const std::exception& e) {
        lastError_ = e.what();
        return Value();
    }
}

bool Evaluator::hasFunction(const std::string& funcName) const {
    auto it = globals_.find(funcName);
    return it != globals_.end() && it->second.isFunction();
}

std::vector<std::string> Evaluator::getFunctionNames() const {
    std::vector<std::string> names;
    names.reserve(globals_.size());
    for (const auto& [name, val] : globals_) {
        if (val.isFunction()) {
            names.push_back(name);
        }
    }
    return names;
}

Value Evaluator::callFunction(const std::string& funcName,
                              const std::vector<Value>& args,
                              const std::map<std::string, Value>& kwargs) {
    auto it = globals_.find(funcName);
    if (it == globals_.end() || !it->second.isFunction()) {
        lastError_ = "Function not found: " + funcName;
        return Value();
    }

    return invokeCallable(it->second, args, kwargs);
}

Value Evaluator::invokeCallable(const Value& callable,
                                const std::vector<Value>& args,
                                const std::map<std::string, Value>& kwargs) {
    if (const auto* hfn = callable.asHostFn()) {
        return (*hfn)(args, kwargs);
    }

    if (const auto& fdef = callable.asFuncDef()) {
        constexpr size_t kMaxCallDepth = 128;
        if (localScopes_.size() >= kMaxCallDepth) {
            lastError_ = "Maximum recursion depth exceeded";
            return Value();
        }
        auto* def = fdef.get();
        std::map<std::string, Value> frame;
        for (size_t i = 0; i < def->params.size(); ++i) {
            const std::string& pName = def->params[i];
            frame[pName] = resolveArg(args, kwargs, i, pName, Value());
        }
        localScopes_.push_back(std::move(frame));
        struct ScopePop {
            std::vector<std::map<std::string, Value>>& stack;
            ~ScopePop() {
                if (!stack.empty()) stack.pop_back();
            }
        } popGuard{localScopes_};

        returning_ = false;
        returnValue_ = Value();
        for (const auto& stmt : def->body) {
            evalStmt(stmt.get());
            if (returning_) {
                break;
            }
        }
        returning_ = false;
        return returnValue_;
    }

    return Value();
}

Value Evaluator::evalStmt(Stmt* stmt) {
    if (!stmt) return Value();

    if (auto* e = ast_cast<ExprStmt>(stmt)) {
        return evalExpr(e->expression.get());
    }
    if (auto* a = ast_cast<AssignStmt>(stmt)) {
        Value val = evalExpr(a->value.get());
        setVariable(a->variableName, val);
        return val;
    }
    if (auto* ia = ast_cast<IndexAssignStmt>(stmt)) {
        Value idx = evalExpr(ia->index.get());
        Value val = evalExpr(ia->value.get());
        // Mutate existing container in-place to avoid O(N) deep-copying dicts/lists on every indexed write
        Value* target = nullptr;
        if (!localScopes_.empty()) {
            auto lit = localScopes_.back().find(ia->variableName);
            if (lit != localScopes_.back().end()) {
                target = &lit->second;
            }
        }
        if (!target) {
            auto git = globals_.find(ia->variableName);
            if (git != globals_.end()) {
                target = &git->second;
            }
        }
        if (target && target->isDict()) {
            target->mutableDict()[idx.toString()] = val;
        } else if (target && target->isList()) {
            const double numIdx = idx.asNumber();
            if (std::isfinite(numIdx) && numIdx >= 0.0) {
                size_t i = static_cast<size_t>(numIdx);
                if (i < target->asList().size()) {
                    target->mutableList()[i] = val;
                }
            }
        } else {
            Value created(std::map<std::string, Value>{{idx.toString(), val}});
            setVariable(ia->variableName, std::move(created));
        }
        return val;
    }
    if (auto* r = ast_cast<ReturnStmt>(stmt)) {
        returnValue_ = r->value ? evalExpr(r->value.get()) : Value();
        returning_ = true;
        return returnValue_;
    }
    if (auto* ifs = ast_cast<IfStmt>(stmt)) {
        Value cond = evalExpr(ifs->condition.get());
        if (cond.asBoolean()) {
            for (const auto& s : ifs->thenBranch) {
                evalStmt(s.get());
                if (returning_) return returnValue_;
            }
        } else {
            for (const auto& s : ifs->elseBranch) {
                evalStmt(s.get());
                if (returning_) return returnValue_;
            }
        }
        return Value();
    }
    if (auto* ws = ast_cast<WhileStmt>(stmt)) {
        constexpr int kMaxWhileIterations = 100000;
        int iter = 0;
        while (evalExpr(ws->condition.get()).asBoolean()) {
            if (++iter > kMaxWhileIterations) {
                lastError_ = "While loop exceeded maximum iteration limit";
                break;
            }
            for (const auto& s : ws->body) {
                evalStmt(s.get());
                if (returning_) return returnValue_;
            }
        }
        return Value();
    }
    if (auto* f = ast_cast<FunctionDef>(stmt)) {
        auto sharedDef = std::make_shared<FunctionDef>(f->name, f->params, f->body);
        setVariable(f->name, Value(sharedDef));
        return Value();
    }

    return Value();
}

Value Evaluator::evalExpr(Expr* expr) {
    if (!expr) return Value();

    if (auto* num = ast_cast<NumberLiteral>(expr)) {
        return Value(num->value);
    }
    if (auto* str = ast_cast<StringLiteral>(expr)) {
        return Value(str->value);
    }
    if (auto* b = ast_cast<BooleanLiteral>(expr)) {
        return Value(b->value);
    }
    if (auto* id = ast_cast<IdentifierExpr>(expr)) {
        return getVariable(id->name);
    }
    if (auto* list = ast_cast<ListLiteral>(expr)) {
        std::vector<Value> elements;
        elements.reserve(list->elements.size());
        for (const auto& elem : list->elements) {
            elements.push_back(evalExpr(elem.get()));
        }
        return Value(std::move(elements));
    }
    if (auto* dict = ast_cast<DictLiteral>(expr)) {
        std::map<std::string, Value> entries;
        for (const auto& entry : dict->entries) {
            entries[entry.key] = evalExpr(entry.value.get());
        }
        return Value(std::move(entries));
    }
    if (auto* mem = ast_cast<MemberExpr>(expr)) {
        // Namespace or property lookup: e.g. eat.daw, math.pi, dict["key"]
        if (auto* baseId = ast_cast<IdentifierExpr>(mem->object.get())) {
            // Check member functions first: e.g. math.sin
            if (auto fn = getMemberFunction(baseId->name, mem->member)) {
                return Value(std::move(fn));
            }
        }

        Value obj = evalExpr(mem->object.get());
        if (obj.isDict()) {
            return obj.get(mem->member);
        }
        return Value();
    }
    if (auto* bin = ast_cast<BinaryExpr>(expr)) {
        Value left = evalExpr(bin->left.get());
        // Short-circuit logical operators before evaluating RHS
        if (bin->op == TokenType::And) {
            if (!left.asBoolean()) return Value(false);
            return Value(evalExpr(bin->right.get()).asBoolean());
        }
        if (bin->op == TokenType::Or) {
            if (left.asBoolean()) return Value(true);
            return Value(evalExpr(bin->right.get()).asBoolean());
        }
        Value right = evalExpr(bin->right.get());

        switch (bin->op) {
            case TokenType::Plus:
                if (left.isString() || right.isString()) {
                    return Value(left.toString() + right.toString());
                }
                return Value(left.asNumber() + right.asNumber());
            case TokenType::Minus:
                return Value(left.asNumber() - right.asNumber());
            case TokenType::Multiply:
                return Value(left.asNumber() * right.asNumber());
            case TokenType::Divide: {
                double denom = right.asNumber();
                return Value(denom != 0.0 ? left.asNumber() / denom : 0.0);
            }
            case TokenType::Modulo: {
                double denom = right.asNumber();
                return Value(denom != 0.0 ? std::fmod(left.asNumber(), denom) : 0.0);
            }
            case TokenType::Power:
                return Value(std::pow(left.asNumber(), right.asNumber()));
            case TokenType::Equals:
                if (left.isNumber() && right.isNumber()) return Value(left.asNumber() == right.asNumber());
                if (left.isString() && right.isString()) return Value(left.asString() == right.asString());
                if (left.isBoolean() && right.isBoolean()) return Value(left.asBoolean() == right.asBoolean());
                return Value(false);
            case TokenType::NotEquals:
                if (left.isNumber() && right.isNumber()) return Value(left.asNumber() != right.asNumber());
                if (left.isString() && right.isString()) return Value(left.asString() != right.asString());
                if (left.isBoolean() && right.isBoolean()) return Value(left.asBoolean() != right.asBoolean());
                return Value(true);
            case TokenType::Less:
                return Value(left.asNumber() < right.asNumber());
            case TokenType::LessEqual:
                return Value(left.asNumber() <= right.asNumber());
            case TokenType::Greater:
                return Value(left.asNumber() > right.asNumber());
            case TokenType::GreaterEqual:
                return Value(left.asNumber() >= right.asNumber());
            case TokenType::And:
                return Value(left.asBoolean() && right.asBoolean());
            case TokenType::Or:
                return Value(left.asBoolean() || right.asBoolean());
            default:
                break;
        }
        return Value();
    }
    if (auto* un = ast_cast<UnaryExpr>(expr)) {
        Value op = evalExpr(un->operand.get());
        if (un->op == TokenType::Minus) return Value(-op.asNumber());
        if (un->op == TokenType::Not) return Value(!op.asBoolean());
        return op;
    }
    if (auto* call = ast_cast<CallExpr>(expr)) {
        return evalCall(call);
    }
    if (auto* idxExpr = ast_cast<IndexExpr>(expr)) {
        Value obj = evalExpr(idxExpr->object.get());
        Value idx = evalExpr(idxExpr->index.get());
        if (obj.isDict()) {
            return obj.get(idx.toString());
        }
        if (obj.isList()) {
            const double numIdx = idx.asNumber();
            if (std::isfinite(numIdx) && numIdx >= 0.0) {
                size_t i = static_cast<size_t>(numIdx);
                const auto& lst = obj.asList();
                if (i < lst.size()) {
                    return lst[i];
                }
            }
            return Value();
        }
        return Value();
    }

    return Value();
}

Value Evaluator::evalCall(CallExpr* call) {
    if (!call) return Value();

    // Evaluate arguments and map kwargs
    std::vector<Value> args;
    args.reserve(call->args.size());
    std::map<std::string, Value> kwargs;

    for (size_t i = 0; i < call->args.size(); ++i) {
        Value v = evalExpr(call->args[i].get());
        if (i < call->argNames.size() && !call->argNames[i].empty()) {
            kwargs[call->argNames[i]] = std::move(v);
        } else {
            args.push_back(std::move(v));
        }
    }

    // Special check for member method calls: e.g. eat.daw.set_tempo(...) or project.log(...)
    if (auto* mem = ast_cast<MemberExpr>(call->callee.get())) {
        const std::string& methodName = mem->member;

        // Check if object is a nested member like eat.daw
        if (auto* parentMem = ast_cast<MemberExpr>(mem->object.get())) {
            if (auto* rootId = ast_cast<IdentifierExpr>(parentMem->object.get())) {
                std::string fullObj = rootId->name + "." + parentMem->member; // e.g. "eat.daw"
                auto nObjIt = nativeMemberFunctions_.find(fullObj);
                if (nObjIt != nativeMemberFunctions_.end()) {
                    auto mIt = nObjIt->second.find(methodName);
                    if (mIt != nObjIt->second.end() && mIt->second.fn) {
                        return mIt->second.fn(mIt->second.ctx, args, kwargs);
                    }
                }
                auto objIt = memberFunctions_.find(fullObj);
                if (objIt != memberFunctions_.end()) {
                    auto methodIt = objIt->second.find(methodName);
                    if (methodIt != objIt->second.end()) {
                        return methodIt->second(args, kwargs);
                    }
                }
            }
        }

        // Single object member: e.g. project.set_tempo or eat.param
        if (auto* rootId = ast_cast<IdentifierExpr>(mem->object.get())) {
            auto nObjIt = nativeMemberFunctions_.find(rootId->name);
            if (nObjIt != nativeMemberFunctions_.end()) {
                auto mIt = nObjIt->second.find(methodName);
                if (mIt != nObjIt->second.end() && mIt->second.fn) {
                    return mIt->second.fn(mIt->second.ctx, args, kwargs);
                }
            }
            auto objIt = memberFunctions_.find(rootId->name);
            if (objIt != memberFunctions_.end()) {
                auto methodIt = objIt->second.find(methodName);
                if (methodIt != objIt->second.end()) {
                    return methodIt->second(args, kwargs);
                }
            }
        }
    }

    // Fast path for direct native global function calls
    if (auto* idExpr = ast_cast<IdentifierExpr>(call->callee.get())) {
        auto nIt = nativeFunctions_.find(idExpr->name);
        if (nIt != nativeFunctions_.end() && nIt->second.fn) {
            return nIt->second.fn(nIt->second.ctx, args, kwargs);
        }
    }

    // Otherwise evaluate callee to a callable Value
    Value fnVal = evalExpr(call->callee.get());
    return invokeCallable(fnVal, args, kwargs);

    return Value();
}

} // namespace eatsbits::eatscript
