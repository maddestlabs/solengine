#ifndef EATS_WGSL_TRANSPILER_HPP
#define EATS_WGSL_TRANSPILER_HPP

#include <string>
#include <unordered_set>
#include "ast.hpp"

namespace eatsbits::eatscript {

/**
 * Transpiles an Eatscript pixel/post-processing shader FunctionDef AST
 * into a self-contained WGSL fullscreen vertex + fragment shader.
 */
class WgslShaderTranspiler {
public:
    WgslShaderTranspiler() = default;

    /// Transpiles a FunctionDef AST into a full WGSL shader module (vs_main + fs_main).
    /// Returns empty string on failure and populates errorOut if provided.
    std::string transpilePostFx(const FunctionDef* func, std::string* errorOut = nullptr);

    /// Convenience: parses Eatscript source, finds `funcName` (or the first function), and transpiles.
    std::string transpilePostFxSource(const std::string& source,
                                      const std::string& funcName = "",
                                      std::string* errorOut = nullptr);

    /// Transpiles a FunctionDef AST into a self-contained WGSL background-bake shader (vs_main + fs_main).
    /// Renders directly into bgTexture_ with BgBakeUniforms at @group(0) @binding(0).
    std::string transpileBackground(const FunctionDef* func, std::string* errorOut = nullptr);

    /// Convenience: parses Eatscript source, finds `funcName` (or first shader function), and transpiles for GPU background baking.
    std::string transpileBackgroundSource(const std::string& source,
                                          const std::string& funcName = "",
                                          std::string* errorOut = nullptr);

    /// Returns true if the most recently transpiled shader referenced the `time` uniform.
    [[nodiscard]] bool lastUsedTime() const noexcept { return usesTime_; }

    /// Returns the shared WGSL preamble (Uniforms, Texture/Sampler bindings, vs_main, math/noise/sample helpers).
    static std::string buildPostFxPreamble();

    /// Returns the WGSL preamble for GPU background baking (BgBakeUniforms, vs_main, math/noise helpers).
    static std::string buildBackgroundPreamble();

private:
    void emitStmt(const Stmt* stmt);
    std::string emitExpr(const Expr* expr);
    std::string indent() const;

    std::string body_;
    int indentLevel_{1};
    std::unordered_set<std::string> declaredLocals_;
    std::string error_;
    bool usesTime_{false};
};

} // namespace eatsbits::eatscript

#endif // EATS_WGSL_TRANSPILER_HPP
