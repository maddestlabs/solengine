#include "solengine/procedural_background.hpp"
#include "solengine/card_canvas.hpp"
#include "solengine/solitaire_board.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/eatscript/stdlib.hpp"
#include "eatsbits/eatscript/wgsl_transpiler.hpp"
#include "eatsbits/ui/base64.hpp"
#include "stb_image.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>
#include <string>
#include <unordered_map>
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstring>
#include <filesystem>
#include <mutex>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace solengine {

namespace {

using eatsbits::ui::Point2D;

// Fast deterministic integer hash for procedural variations
[[maybe_unused]] inline float hash2D(int x, int y, uint32_t seed) noexcept {
    uint32_t n = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(y) * 668265263u +
                 seed * 1442695040888963407u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return static_cast<float>(n & 0x7FFFFFFF) / static_cast<float>(0x7FFFFFFF);
}

void renderVectorFallback(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    TableThemeId theme,
    [[maybe_unused]] const eatsbits::ui::LightSource2D& light,
    [[maybe_unused]] uint32_t seed
) {
    switch (theme) {
        case TableThemeId::PastelTan:
            r.drawRect(x, y, w, h, 0.83f, 0.77f, 0.69f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.15f, 0.68f, 0.61f, 0.52f);
            break;
        case TableThemeId::EmeraldLawn:
            r.drawRect(x, y, w, h, 0.08f, 0.28f, 0.14f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.02f, 0.12f, 0.05f);
            break;
        case TableThemeId::HopsackTweed:
            r.drawRect(x, y, w, h, 0.32f, 0.32f, 0.30f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.16f, 0.16f, 0.15f);
            break;
        case TableThemeId::DenimChambray:
            r.drawRect(x, y, w, h, 0.12f, 0.20f, 0.32f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.05f, 0.08f, 0.16f);
            break;
        case TableThemeId::StripedJersey:
            r.drawRect(x, y, w, h, 0.18f, 0.19f, 0.21f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.08f, 0.09f, 0.10f);
            break;
        case TableThemeId::SunkenSanctum:
            r.drawRect(x, y, w, h, 0.06f, 0.10f, 0.15f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.40f, 0.02f, 0.04f, 0.08f);
            break;
        case TableThemeId::PerilousShores:
            r.drawRect(x, y, w, h, 0.16f, 0.22f, 0.12f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.08f, 0.12f, 0.06f);
            break;
        case TableThemeId::PebbledCowhide:
            r.drawRect(x, y, w, h, 0.20f, 0.13f, 0.08f, 1.0f);
            r.drawDustSpecks(x, y, w, h, 60, seed, 0.12f, 0.07f, 0.04f, 0.25f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.08f, 0.05f, 0.03f);
            break;
        case TableThemeId::LeatherNubuck:
            r.drawRect(x, y, w, h, 0.22f, 0.16f, 0.12f, 1.0f);
            r.drawDustSpecks(x, y, w, h, 50, seed, 0.15f, 0.10f, 0.07f, 0.20f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.30f, 0.10f, 0.07f, 0.05f);
            break;
        case TableThemeId::PaintedWood:
            r.drawRect(x, y, w, h, 0.24f, 0.27f, 0.26f, 1.0f);
            r.drawPatternedRectGradient(x, y, w, h,
                                        0.24f, 0.27f, 0.26f, 0.18f, 0.20f, 0.20f, 1.0f,
                                        eatsbits::ui::VectorPatternType::WoodGrain, 0.12f, 20.0f, 0.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.30f, 0.08f, 0.10f, 0.10f);
            break;
        case TableThemeId::PixelDungeon:
            r.drawRect(x, y, w, h, 0.15f, 0.17f, 0.27f, 1.0f);
            r.drawPatternedRectGradient(x, y, w, h,
                                        0.18f, 0.20f, 0.30f, 0.12f, 0.14f, 0.22f, 1.0f,
                                        eatsbits::ui::VectorPatternType::DotGrid, 0.18f, 24.0f, 0.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.45f, 0.04f, 0.05f, 0.10f);
            break;
        case TableThemeId::PixelWater:
            r.drawRect(x, y, w, h, 0.07f, 0.31f, 0.54f, 1.0f);
            r.drawPatternedRectGradient(x, y, w, h,
                                        0.10f, 0.40f, 0.65f, 0.04f, 0.22f, 0.42f, 1.0f,
                                        eatsbits::ui::VectorPatternType::DiagonalMesh, 0.15f, 16.0f, 0.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.02f, 0.12f, 0.25f);
            break;
        case TableThemeId::ShaderVelvetNoir:
            r.drawRect(x, y, w, h, 0.07f, 0.08f, 0.09f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.45f, 0.02f, 0.02f, 0.03f);
            break;
        case TableThemeId::ShaderCarraraMarble:
            r.drawRect(x, y, w, h, 0.88f, 0.88f, 0.90f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.25f, 0.65f, 0.65f, 0.68f);
            break;
        case TableThemeId::ShaderWateredSilk:
            r.drawRect(x, y, w, h, 0.08f, 0.14f, 0.28f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.02f, 0.04f, 0.10f);
            break;
        case TableThemeId::ShaderPoolCaustics:
            r.drawRect(x, y, w, h, 0.05f, 0.24f, 0.38f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.01f, 0.10f, 0.18f);
            break;
        case TableThemeId::ShaderArcaneParchment:
            r.drawRect(x, y, w, h, 0.85f, 0.78f, 0.66f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.40f, 0.45f, 0.32f, 0.18f);
            break;
        case TableThemeId::ShaderCosmicNebula:
            r.drawRect(x, y, w, h, 0.05f, 0.06f, 0.12f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.45f, 0.02f, 0.02f, 0.05f);
            break;
        case TableThemeId::ShaderSynthwaveSunset:
            r.drawRect(x, y, w, h, 0.08f, 0.05f, 0.14f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.03f, 0.01f, 0.06f);
            break;
        case TableThemeId::ShaderTopographic:
            r.drawRect(x, y, w, h, 0.84f, 0.80f, 0.72f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.55f, 0.48f, 0.38f);
            break;
        default:
            r.drawRect(x, y, w, h, 0.08f, 0.28f, 0.14f, 1.0f);
            r.drawRectVignette(x, y, w, h, 0.0f, 0.35f, 0.02f, 0.12f, 0.05f);
            break;
    }
}

#pragma pack(push, 1)
struct BackgroundBlobHeader {
    char magic[4];          // "EBKG" (Eats Background)
    uint32_t version;       // 1
    uint32_t colorOffset;   // Byte offset from start of this header
    uint32_t colorSize;     // Byte size of Color image (JPEG/PNG)
    uint32_t normalOffset;  // Byte offset from start of this header
    uint32_t normalSize;    // Byte size of Normal image (JPEG/PNG)
    uint32_t ormOffset;     // Byte offset from start of this header
    uint32_t ormSize;       // Byte size of ORM image (JPEG/PNG)
};
#pragma pack(pop)

struct PbrMaterialDef {
    const char* materialName;
    const char* themeSlug;
    float uvScale;
    float normalStrength;
    float specularIntensity;
    float ambientLevel;
    float diffuseLevel;
    float tintR;
    float tintG;
    float tintB;
};

struct PbrTextureData {
    int width{0};
    int height{0};
    std::vector<uint8_t> color;     // RGB
    std::vector<uint8_t> normal;    // RGB
    std::vector<uint8_t> orm;       // RGB (Channel packed: R=AO, G=Roughness, B=Displacement/Metallic)
    std::vector<uint8_t> roughness; // 1-ch (fallback if loose textures loaded)
    std::vector<uint8_t> ao;        // 1-ch (fallback if loose textures loaded)
    bool loaded{false};
    bool loadAttempted{false};
};

std::string resolveThemePath(const std::string& filename) {
    const std::string candidates[] = {
        "/themes/" + filename,
        "themes/" + filename,
        "../themes/" + filename,
        "../../themes/" + filename,
        "assets/themes/" + filename,
        "../assets/themes/" + filename,
        filename
    };
    std::error_code ec;
    for (const auto& c : candidates) {
        if (std::filesystem::exists(c, ec)) {
            return c;
        }
    }
    return "";
}

bool loadMaterialFromBytes(const uint8_t* blobPtr, size_t blobSize, PbrTextureData& outTex, [[maybe_unused]] PbrMaterialDef& ioDef) {
    if (!blobPtr || blobSize == 0) return false;

    // 1. Check for EBKG container (Channel-packed PBR)
    if (blobSize >= sizeof(BackgroundBlobHeader) &&
        std::memcmp(blobPtr, "EBKG", 4) == 0) {
        const auto* header = reinterpret_cast<const BackgroundBlobHeader*>(blobPtr);
        if (header->version != 1) return false;

        if (static_cast<size_t>(header->colorOffset) + header->colorSize > blobSize ||
            static_cast<size_t>(header->normalOffset) + header->normalSize > blobSize ||
            static_cast<size_t>(header->ormOffset) + header->ormSize > blobSize) {
            return false;
        }

        int w = 0, h = 0, c = 0;
        stbi_uc* colorData = stbi_load_from_memory(blobPtr + header->colorOffset, static_cast<int>(header->colorSize), &w, &h, &c, 3);
        if (!colorData || w <= 0 || h <= 0) {
            if (colorData) stbi_image_free(colorData);
            return false;
        }
        outTex.width = w;
        outTex.height = h;
        outTex.color.assign(colorData, colorData + static_cast<size_t>(w * h * 3));
        stbi_image_free(colorData);

        int nw = 0, nh = 0;
        stbi_uc* normalData = stbi_load_from_memory(blobPtr + header->normalOffset, static_cast<int>(header->normalSize), &nw, &nh, &c, 3);
        if (!normalData || nw != w || nh != h) {
            if (normalData) stbi_image_free(normalData);
            outTex.color.clear();
            return false;
        }
        outTex.normal.assign(normalData, normalData + static_cast<size_t>(w * h * 3));
        stbi_image_free(normalData);

        int ow = 0, oh = 0;
        stbi_uc* ormData = stbi_load_from_memory(blobPtr + header->ormOffset, static_cast<int>(header->ormSize), &ow, &oh, &c, 3);
        if (!ormData || ow != w || oh != h) {
            if (ormData) stbi_image_free(ormData);
            outTex.color.clear();
            outTex.normal.clear();
            return false;
        }
        outTex.orm.assign(ormData, ormData + static_cast<size_t>(w * h * 3));
        stbi_image_free(ormData);

        outTex.loaded = true;
        return true;
    }

    // 2. Generic image fallback (PNG, JPEG, WebP, etc.)
    int w = 0, h = 0, c = 0;
    stbi_uc* imgData = stbi_load_from_memory(blobPtr, static_cast<int>(blobSize), &w, &h, &c, 3);
    if (imgData && w > 0 && h > 0) {
        outTex.width = w;
        outTex.height = h;
        outTex.color.assign(imgData, imgData + static_cast<size_t>(w * h * 3));
        stbi_image_free(imgData);

        // Synthesize flat tangent normal (128, 128, 255)
        outTex.normal.resize(static_cast<size_t>(w * h * 3));
        for (size_t i = 0; i < static_cast<size_t>(w * h); ++i) {
            outTex.normal[i * 3 + 0] = 128;
            outTex.normal[i * 3 + 1] = 128;
            outTex.normal[i * 3 + 2] = 255;
        }

        // Synthesize neutral ORM (R=AO=255, G=Roughness=140, B=Metallic=0)
        outTex.orm.resize(static_cast<size_t>(w * h * 3));
        for (size_t i = 0; i < static_cast<size_t>(w * h); ++i) {
            outTex.orm[i * 3 + 0] = 255;
            outTex.orm[i * 3 + 1] = 140;
            outTex.orm[i * 3 + 2] = 0;
        }

        outTex.loaded = true;
        return true;
    }

    return false;
}

bool loadMaterialFromEats(const std::string& filePath, PbrTextureData& outTex, PbrMaterialDef& ioDef) {
    if (outTex.loaded) return true;
    outTex.loadAttempted = true;

    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) return false;

    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    file.close();

    // Check if this package or script contains procedural Eatscript synthesis
    if (isProceduralScript(content)) {
        ProceduralPbrMaps maps;
        ProceduralBakeOptions opts;
        opts.width = 512;
        opts.height = 512;
        opts.overrideDimensions = true;
        if (bakeProceduralPbrBundle(content, maps, opts)) {
            outTex.width = maps.width;
            outTex.height = maps.height;
            outTex.color = std::move(maps.colorRgb);
            outTex.normal = std::move(maps.normalRgb);
            outTex.orm = std::move(maps.orm);
            outTex.loaded = true;
            std::cout << "[SolEngine] Successfully synthesized procedural theme script: " << filePath
                      << " (" << outTex.width << "x" << outTex.height << ")\n";
            return true;
        }
    }

    std::string scriptPart = content;
    std::string blobPart;
    size_t markerPos = content.find("__BLOB__");
    if (markerPos == std::string::npos) {
        markerPos = content.find("__DATA__");
    }
    if (markerPos != std::string::npos) {
        scriptPart = content.substr(0, markerPos);
        size_t nextLine = content.find('\n', markerPos);
        if (nextLine != std::string::npos) {
            blobPart = content.substr(nextLine + 1);
        }
    }

    // Evaluate script with API bindings
    eatsbits::eatscript::Evaluator evaluator;
    bool apiCalled = false;
    std::vector<uint8_t> apiBlob;

    auto setBgFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                       const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
        apiCalled = true;
        std::string rawStr;
        if (!args.empty() && args[0].isString()) {
            rawStr = args[0].asString();
        } else if (kwargs.find("blob") != kwargs.end()) {
            rawStr = kwargs.at("blob").asString();
        }

        if (rawStr.rfind("data:", 0) == 0) {
            auto parsed = eatsbits::ui::parseDataUri(rawStr);
            if (parsed && !parsed->data.empty()) {
                apiBlob = std::move(parsed->data);
            }
        }
        if (apiBlob.empty() && !rawStr.empty()) {
            apiBlob = eatsbits::ui::base64Decode(rawStr);
            if (apiBlob.empty()) {
                apiBlob.assign(rawStr.begin(), rawStr.end());
            }
        }

        const eatsbits::eatscript::Value* optsDict = nullptr;
        if (args.size() > 1 && args[1].isDict()) {
            optsDict = &args[1];
        }

        auto getOptFloat = [&](const std::string& key, float defVal) {
            if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asFloat(defVal);
            if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asFloat(defVal);
            return defVal;
        };

        ioDef.uvScale = getOptFloat("uv_scale", ioDef.uvScale);
        ioDef.normalStrength = getOptFloat("normal_strength", ioDef.normalStrength);
        ioDef.specularIntensity = getOptFloat("specular_intensity", ioDef.specularIntensity);
        ioDef.ambientLevel = getOptFloat("ambient_level", ioDef.ambientLevel);
        ioDef.diffuseLevel = getOptFloat("diffuse_level", ioDef.diffuseLevel);
        ioDef.tintR = getOptFloat("tint_r", ioDef.tintR);
        ioDef.tintG = getOptFloat("tint_g", ioDef.tintG);
        ioDef.tintB = getOptFloat("tint_b", ioDef.tintB);

        // Check array tint: [r, g, b]
        if (optsDict && optsDict->hasKey("tint")) {
            auto tintVal = optsDict->get("tint");
            if (tintVal.isList() && tintVal.asList().size() >= 3) {
                const auto& tl = tintVal.asList();
                ioDef.tintR = tl[0].asFloat(ioDef.tintR);
                ioDef.tintG = tl[1].asFloat(ioDef.tintG);
                ioDef.tintB = tl[2].asFloat(ioDef.tintB);
            }
        }

        return eatsbits::eatscript::Value(true);
    };

    auto themeDummyFn = [](const auto&, const auto&) { return eatsbits::eatscript::Value(true); };
    evaluator.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("sol", "create_theme", themeDummyFn);
    evaluator.registerMemberFunction("sol", "set_theme", themeDummyFn);
    evaluator.registerMemberFunction("sol", "define_theme", themeDummyFn);
    evaluator.registerMemberFunction("sol", "set_background", setBgFn);
    evaluator.registerFunction("create_theme", themeDummyFn);
    evaluator.registerFunction("set_theme", themeDummyFn);
    evaluator.registerFunction("set_background", setBgFn);

    evaluator.evaluateSource(scriptPart);

    std::vector<uint8_t> rawBytes;
    if (apiCalled && !apiBlob.empty()) {
        rawBytes = std::move(apiBlob);
    } else {
        if (evaluator.hasVariable("uv_scale")) {
            ioDef.uvScale = evaluator.getVariable("uv_scale").asFloat(ioDef.uvScale);
        }
        if (evaluator.hasVariable("normal_strength")) {
            ioDef.normalStrength = evaluator.getVariable("normal_strength").asFloat(ioDef.normalStrength);
        }
        if (evaluator.hasVariable("specular_intensity")) {
            ioDef.specularIntensity = evaluator.getVariable("specular_intensity").asFloat(ioDef.specularIntensity);
        }
        if (evaluator.hasVariable("ambient_level")) {
            ioDef.ambientLevel = evaluator.getVariable("ambient_level").asFloat(ioDef.ambientLevel);
        }
        if (evaluator.hasVariable("diffuse_level")) {
            ioDef.diffuseLevel = evaluator.getVariable("diffuse_level").asFloat(ioDef.diffuseLevel);
        }
        if (evaluator.hasVariable("tint_r")) {
            ioDef.tintR = evaluator.getVariable("tint_r").asFloat(ioDef.tintR);
        }
        if (evaluator.hasVariable("tint_g")) {
            ioDef.tintG = evaluator.getVariable("tint_g").asFloat(ioDef.tintG);
        }
        if (evaluator.hasVariable("tint_b")) {
            ioDef.tintB = evaluator.getVariable("tint_b").asFloat(ioDef.tintB);
        }

        if (!blobPart.empty()) {
            rawBytes.assign(blobPart.begin(), blobPart.end());
        } else {
            std::string blobStr;
            if (evaluator.hasVariable("bg_blob")) {
                blobStr = evaluator.getVariable("bg_blob").asString();
            } else if (evaluator.hasVariable("background_blob")) {
                blobStr = evaluator.getVariable("background_blob").asString();
            } else if (evaluator.hasVariable("blob")) {
                blobStr = evaluator.getVariable("blob").asString();
            }
            if (!blobStr.empty()) {
                rawBytes = eatsbits::ui::base64Decode(blobStr);
            }
        }
    }

    if (rawBytes.empty()) {
        std::cerr << "[SolEngine] No background payload found in Eatscript theme: " << filePath << "\n";
        return false;
    }

    if (!loadMaterialFromBytes(rawBytes.data(), rawBytes.size(), outTex, ioDef)) {
        std::cerr << "[SolEngine] Failed to decode background material in: " << filePath << "\n";
        return false;
    }

    std::cout << "[SolEngine] Successfully loaded single-file .eats theme: " << filePath
              << " (" << outTex.width << "x" << outTex.height << ", channel-packed ORM)\n";
    return true;
}

bool bakePbrSurface(
    const PbrTextureData& tex,
    const PbrMaterialDef& def,
    float x, float y, float w, float h,
    std::vector<uint8_t>& outRgba,
    int& outW, int& outH,
    const ThemeOptionChoice* optChoice = nullptr,
    TableTintPreset tint = TableTintPreset::Auto
) {
    int bakeW = static_cast<int>(std::ceil(w));
    int bakeH = static_cast<int>(std::ceil(h));
    const int texW = tex.width;
    const int texH = tex.height;
    if (bakeW <= 0 || bakeH <= 0 || !tex.loaded || texW <= 0 || texH <= 0 ||
        tex.color.size() < static_cast<size_t>(texW * texH * 3)) {
        return false;
    }

    outW = bakeW;
    outH = bakeH;
    outRgba.resize(static_cast<size_t>(bakeW) * bakeH * 4);

    const float uvScale = def.uvScale;
    const float normStrength = def.normalStrength;
    const float specIntensity = def.specularIntensity;
    const float amb = def.ambientLevel;
    const float diffLev = def.diffuseLevel;

    const auto* tintInfo = getTableTintInfo(tint);
    bool tintActive = (tint != TableTintPreset::Auto && tintInfo != nullptr);
    float tintR = tintActive ? tintInfo->r : def.tintR;
    float tintG = tintActive ? tintInfo->g : def.tintG;
    float tintB = tintActive ? tintInfo->b : def.tintB;
    if (optChoice && (optChoice->u[0] > 0.0f || optChoice->u[1] > 0.0f || optChoice->u[2] > 0.0f)) {
        tintR = optChoice->u[0];
        tintG = optChoice->u[1];
        tintB = optChoice->u[2];
    }

    const bool hasNormal = (tex.normal.size() >= static_cast<size_t>(texW * texH * 3));
    const bool hasOrm = (tex.orm.size() >= static_cast<size_t>(texW * texH * 3));

    // Neutral overhead directional reference vector for tactile surface relief
    // Slightly offset from top-left (0.12, 0.20, 0.96) to reveal normal-mapped weave/relief
    constexpr float lDirX = 0.12f;
    constexpr float lDirY = 0.20f;
    constexpr float lDirZ = 0.96f;

    // Blinn-Phong half-vector with view vector V = (0, 0, 1)
    constexpr float hx = lDirX * 0.505f;
    constexpr float hy = lDirY * 0.505f;
    constexpr float hz = (lDirZ + 1.0f) * 0.505f;

    const float span = std::max(1.0f, std::max(w, h) * 0.5f);
    const bool viewportNormalized = (uvScale <= 0.0f);

    std::vector<int> colX0(static_cast<size_t>(bakeW));
    std::vector<int> colX1(static_cast<size_t>(bakeW));
    std::vector<float> colWx(static_cast<size_t>(bakeW));
    for (int px = 0; px < bakeW; ++px) {
        float worldX = x + static_cast<float>(px);
        float uNorm = viewportNormalized
            ? (((static_cast<float>(px) + 0.5f) - w * 0.5f) / span + 0.5f)
            : ((worldX * uvScale) / static_cast<float>(texW));
        float uWrap = uNorm - std::floor(uNorm);
        float fx = uWrap * static_cast<float>(texW) - 0.5f;
        int x0 = static_cast<int>(std::floor(fx));
        float wx = fx - static_cast<float>(x0);
        int x1 = x0 + 1;
        colX0[static_cast<size_t>(px)] = (x0 % texW + texW) % texW;
        colX1[static_cast<size_t>(px)] = (x1 % texW + texW) % texW;
        colWx[static_cast<size_t>(px)] = wx;
    }

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int py = 0; py < bakeH; ++py) {
        float worldY = y + static_cast<float>(py);

        float vNorm = viewportNormalized
            ? (((static_cast<float>(py) + 0.5f) - h * 0.5f) / span + 0.5f)
            : ((worldY * uvScale) / static_cast<float>(texH));
        float vWrap = vNorm - std::floor(vNorm);
        float fy = vWrap * static_cast<float>(texH) - 0.5f;
        int y0 = static_cast<int>(std::floor(fy));
        float wy = fy - static_cast<float>(y0);
        int y1 = y0 + 1;
        y0 = (y0 % texH + texH) % texH;
        y1 = (y1 % texH + texH) % texH;

        uint8_t* dstRow = &outRgba[static_cast<size_t>(py * bakeW) * 4];
        const size_t rowBase0 = static_cast<size_t>(y0 * texW);
        const size_t rowBase1 = static_cast<size_t>(y1 * texW);

        for (int px = 0; px < bakeW; ++px) {
            const int x0 = colX0[static_cast<size_t>(px)];
            const int x1 = colX1[static_cast<size_t>(px)];
            const float wx = colWx[static_cast<size_t>(px)];

            float w00 = (1.0f - wx) * (1.0f - wy);
            float w10 = wx * (1.0f - wy);
            float w01 = (1.0f - wx) * wy;
            float w11 = wx * wy;

            size_t idx00 = rowBase0 + static_cast<size_t>(x0);
            size_t idx10 = rowBase0 + static_cast<size_t>(x1);
            size_t idx01 = rowBase1 + static_cast<size_t>(x0);
            size_t idx11 = rowBase1 + static_cast<size_t>(x1);

            // 1. Bilinear Sample Color (RGB)
            float colR = (tex.color[idx00 * 3 + 0] * w00 +
                          tex.color[idx10 * 3 + 0] * w10 +
                          tex.color[idx01 * 3 + 0] * w01 +
                          tex.color[idx11 * 3 + 0] * w11) * (1.0f / 255.0f) * tintR;
            float colG = (tex.color[idx00 * 3 + 1] * w00 +
                          tex.color[idx10 * 3 + 1] * w10 +
                          tex.color[idx01 * 3 + 1] * w01 +
                          tex.color[idx11 * 3 + 1] * w11) * (1.0f / 255.0f) * tintG;
            float colB = (tex.color[idx00 * 3 + 2] * w00 +
                          tex.color[idx10 * 3 + 2] * w10 +
                          tex.color[idx01 * 3 + 2] * w01 +
                          tex.color[idx11 * 3 + 2] * w11) * (1.0f / 255.0f) * tintB;

            // 2. Bilinear Sample Normal
            float nx = 0.0f, ny = 0.0f, nz = 1.0f;
            if (hasNormal) {
                float nr = (tex.normal[idx00 * 3 + 0] * w00 +
                            tex.normal[idx10 * 3 + 0] * w10 +
                            tex.normal[idx01 * 3 + 0] * w01 +
                            tex.normal[idx11 * 3 + 0] * w11) * (1.0f / 255.0f);
                float ng = (tex.normal[idx00 * 3 + 1] * w00 +
                            tex.normal[idx10 * 3 + 1] * w10 +
                            tex.normal[idx01 * 3 + 1] * w01 +
                            tex.normal[idx11 * 3 + 1] * w11) * (1.0f / 255.0f);
                float nb = (tex.normal[idx00 * 3 + 2] * w00 +
                            tex.normal[idx10 * 3 + 2] * w10 +
                            tex.normal[idx01 * 3 + 2] * w01 +
                            tex.normal[idx11 * 3 + 2] * w11) * (1.0f / 255.0f);

                nx = (nr * 2.0f - 1.0f) * normStrength;
                ny = -(ng * 2.0f - 1.0f) * normStrength;
                nz = (nb * 2.0f - 1.0f);
                float invLenN = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz + 1e-6f);
                nx *= invLenN;
                ny *= invLenN;
                nz *= invLenN;
            }

            // 3. Bilinear Sample Roughness and AO
            float rough = 0.5f;
            float aoVal = 1.0f;
            if (hasOrm) {
                aoVal = (tex.orm[idx00 * 3 + 0] * w00 +
                         tex.orm[idx10 * 3 + 0] * w10 +
                         tex.orm[idx01 * 3 + 0] * w01 +
                         tex.orm[idx11 * 3 + 0] * w11) * (1.0f / 255.0f);
                rough = (tex.orm[idx00 * 3 + 1] * w00 +
                         tex.orm[idx10 * 3 + 1] * w10 +
                         tex.orm[idx01 * 3 + 1] * w01 +
                         tex.orm[idx11 * 3 + 1] * w11) * (1.0f / 255.0f);
            } else {
                if (!tex.roughness.empty()) {
                    rough = (tex.roughness[idx00] * w00 +
                             tex.roughness[idx10] * w10 +
                             tex.roughness[idx01] * w01 +
                             tex.roughness[idx11] * w11) * (1.0f / 255.0f);
                }
                if (!tex.ao.empty()) {
                    aoVal = (tex.ao[idx00] * w00 +
                             tex.ao[idx10] * w10 +
                             tex.ao[idx01] * w01 +
                             tex.ao[idx11] * w11) * (1.0f / 255.0f);
                }
            }

            // Wrapped Lambertian diffuse for micro-relief
            float nDotL = nx * lDirX + ny * lDirY + nz * lDirZ;
            float diff = 0.35f + 0.65f * std::max(0.0f, nDotL);

            // Blinn-Phong specular sheen
            float nDotH = std::max(0.0f, nx * hx + ny * hy + nz * hz);
            float gloss = 1.0f - rough;
            float specPower = 4.0f + gloss * gloss * 128.0f;
            float spec = std::pow(nDotH, specPower) * (gloss * gloss) * specIntensity * 0.45f;

            // Composite physical tactile surface texture
            float litR = colR * aoVal * (amb + diffLev * diff) + spec;
            float litG = colG * aoVal * (amb + diffLev * diff) + spec;
            float litB = colB * aoVal * (amb + diffLev * diff) + spec;

            size_t pOffset = static_cast<size_t>(px) * 4;
            dstRow[pOffset + 0] = static_cast<uint8_t>(std::clamp(litR * 255.0f, 0.0f, 255.0f));
            dstRow[pOffset + 1] = static_cast<uint8_t>(std::clamp(litG * 255.0f, 0.0f, 255.0f));
            dstRow[pOffset + 2] = static_cast<uint8_t>(std::clamp(litB * 255.0f, 0.0f, 255.0f));
            dstRow[pOffset + 3] = 255;
        }
    }
    return true;
}

inline bool readTextFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    out.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return true;
}

static inline std::string toLowerStr(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

inline bool hasCanvasBackground(const std::string& script) {
    return script.find("on_draw_background") != std::string::npos ||
           script.find("on_draw_table") != std::string::npos ||
           script.find("background_shader") != std::string::npos;
}

bool bakeCanvasSurface(
    const std::string& scriptSource,
    float x, float y, float w, float h,
    const eatsbits::ui::LightSource2D& light,
    std::vector<uint8_t>& outRgba,
    int& outW, int& outH,
    const ThemeOptionChoice* optChoice = nullptr,
    TableTintPreset tint = TableTintPreset::Auto,
    float* outRoughness = nullptr,
    float* outRelief = nullptr
) {
    int bakeW = static_cast<int>(std::ceil(w));
    int bakeH = static_cast<int>(std::ceil(h));
    if (bakeW <= 0 || bakeH <= 0) return false;

    CardCanvas canvas(bakeW, bakeH);
    canvas.setCornerRadius(0.0f);
    canvas.setLightSource(light.x, light.y, light.z, light.intensity);

    eatsbits::eatscript::Evaluator evaluator;
    eatsbits::eatscript::registerStandardLibrary(evaluator);
    CardCanvas::bindToEvaluator(evaluator, &canvas);

    // Context & layout variables
    evaluator.setVariable("w", eatsbits::eatscript::Value(static_cast<double>(bakeW)));
    evaluator.setVariable("h", eatsbits::eatscript::Value(static_cast<double>(bakeH)));
    evaluator.setVariable("canvas_w", eatsbits::eatscript::Value(static_cast<double>(bakeW)));
    evaluator.setVariable("canvas_h", eatsbits::eatscript::Value(static_cast<double>(bakeH)));
    evaluator.setVariable("width", eatsbits::eatscript::Value(static_cast<double>(bakeW)));
    evaluator.setVariable("height", eatsbits::eatscript::Value(static_cast<double>(bakeH)));
    evaluator.setVariable("table_x", eatsbits::eatscript::Value(static_cast<double>(x)));
    evaluator.setVariable("table_y", eatsbits::eatscript::Value(static_cast<double>(y)));
    evaluator.setVariable("light_x", eatsbits::eatscript::Value(static_cast<double>(light.x)));
    evaluator.setVariable("light_y", eatsbits::eatscript::Value(static_cast<double>(light.y)));
    evaluator.setVariable("light_z", eatsbits::eatscript::Value(static_cast<double>(light.z)));
    evaluator.setVariable("light_intensity", eatsbits::eatscript::Value(static_cast<double>(light.intensity)));
    {
        const double lAspect = static_cast<double>(bakeH) / static_cast<double>(std::max(1, bakeW));
        const double lu = static_cast<double>(light.x) / static_cast<double>(std::max(1, bakeW - 1));
        const double lv = static_cast<double>(light.y) / static_cast<double>(std::max(1, bakeH - 1));
        evaluator.setVariable("light_u", eatsbits::eatscript::Value(lu));
        evaluator.setVariable("light_v", eatsbits::eatscript::Value(lv));
        evaluator.setVariable("light_nx", eatsbits::eatscript::Value(lu * 2.0 - 1.0));
        evaluator.setVariable("light_ny", eatsbits::eatscript::Value((lv * 2.0 - 1.0) * lAspect));
        evaluator.setVariable("light_nz", eatsbits::eatscript::Value((static_cast<double>(light.z) * 2.0) / static_cast<double>(std::max(1, bakeW))));
    }

    if (optChoice) {
        float u0 = optChoice->u[0];
        float u1 = optChoice->u[1];
        float u2 = optChoice->u[2];
        float u3 = optChoice->u[3];

        evaluator.setVariable("u0", eatsbits::eatscript::Value(static_cast<double>(u0)));
        evaluator.setVariable("u1", eatsbits::eatscript::Value(static_cast<double>(u1)));
        evaluator.setVariable("u2", eatsbits::eatscript::Value(static_cast<double>(u2)));
        evaluator.setVariable("u3", eatsbits::eatscript::Value(static_cast<double>(u3)));

        evaluator.setVariable("option_id", eatsbits::eatscript::Value(optChoice->id));
        evaluator.setVariable("option_name", eatsbits::eatscript::Value(optChoice->name));
        evaluator.setVariable("theme_option", eatsbits::eatscript::Value(optChoice->id));

        evaluator.setVariable("tint_r", eatsbits::eatscript::Value(static_cast<double>(u0)));
        evaluator.setVariable("tint_g", eatsbits::eatscript::Value(static_cast<double>(u1)));
        evaluator.setVariable("tint_b", eatsbits::eatscript::Value(static_cast<double>(u2)));
        evaluator.setVariable("tint_active", eatsbits::eatscript::Value(1.0));
    } else {
        const auto* tintInfo = getTableTintInfo(tint);
        bool tintActive = (tint != TableTintPreset::Auto && tintInfo != nullptr);
        float tR = tintActive ? tintInfo->r : 0.0f;
        float tG = tintActive ? tintInfo->g : 0.0f;
        float tB = tintActive ? tintInfo->b : 0.0f;
        float tAct = tintActive ? 1.0f : 0.0f;

        evaluator.setVariable("tint_r", eatsbits::eatscript::Value(static_cast<double>(tR)));
        evaluator.setVariable("tint_g", eatsbits::eatscript::Value(static_cast<double>(tG)));
        evaluator.setVariable("tint_b", eatsbits::eatscript::Value(static_cast<double>(tB)));
        evaluator.setVariable("tint_active", eatsbits::eatscript::Value(static_cast<double>(tAct)));
        evaluator.setVariable("u0", eatsbits::eatscript::Value(static_cast<double>(tR)));
        evaluator.setVariable("u1", eatsbits::eatscript::Value(static_cast<double>(tG)));
        evaluator.setVariable("u2", eatsbits::eatscript::Value(static_cast<double>(tB)));
        evaluator.setVariable("u3", eatsbits::eatscript::Value(static_cast<double>(tAct)));
        evaluator.setVariable("option_id", eatsbits::eatscript::Value(""));
        evaluator.setVariable("option_name", eatsbits::eatscript::Value(""));
        evaluator.setVariable("theme_option", eatsbits::eatscript::Value(""));
    }

    // Theme metadata & surface material API hooks
    float parsedRoughness = 0.85f;
    float parsedRelief = 1.6f;

    using HostArgs = const std::vector<eatsbits::eatscript::Value>&;
    using HostKwargs = const std::map<std::string, eatsbits::eatscript::Value>&;

    auto setThemeFn = [&](HostArgs args, HostKwargs kwargs) -> eatsbits::eatscript::Value {
        auto dictVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "theme", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
        if (dictVal.isDict()) {
            if (dictVal.hasKey("roughness")) parsedRoughness = dictVal.get("roughness").asFloat(0.85f);
            if (dictVal.hasKey("relief")) parsedRelief = dictVal.get("relief").asFloat(1.6f);
        }
        return eatsbits::eatscript::Value(true);
    };

    auto setMaterialFn = [&](HostArgs args, HostKwargs kwargs) -> eatsbits::eatscript::Value {
        parsedRoughness = eatsbits::eatscript::resolveArg(args, kwargs, 0, "roughness", eatsbits::eatscript::Value(0.85)).asFloat(0.85f);
        if (args.size() > 1 || kwargs.find("relief") != kwargs.end()) {
            parsedRelief = eatsbits::eatscript::resolveArg(args, kwargs, 1, "relief", eatsbits::eatscript::Value(1.6)).asFloat(1.6f);
        }
        return eatsbits::eatscript::Value(true);
    };

    auto dummyFn = [](HostArgs, HostKwargs) -> eatsbits::eatscript::Value { return eatsbits::eatscript::Value(true); };
    evaluator.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("sol", "set_theme", setThemeFn);
    evaluator.registerMemberFunction("sol", "define_theme", setThemeFn);
    evaluator.registerMemberFunction("sol", "create_theme", setThemeFn);
    evaluator.registerMemberFunction("sol", "set_background", dummyFn);
    evaluator.registerMemberFunction("sol", "set_material", setMaterialFn);

    evaluator.registerMemberFunction("ctx", "set_material", setMaterialFn);

    auto origApplyShader = evaluator.getMemberFunction("ctx", "apply_shader");
    auto applyShaderHandler = [origApplyShader](HostArgs args, HostKwargs kwargs) -> eatsbits::eatscript::Value {
        if (origApplyShader) {
            return origApplyShader(args, kwargs);
        }
        return eatsbits::eatscript::Value(false);
    };

    evaluator.registerMemberFunction("ctx", "apply_shader", applyShaderHandler);
    evaluator.registerMemberFunction("ctx", "draw_shader", applyShaderHandler);

    evaluator.registerFunction("set_theme", setThemeFn);
    evaluator.registerFunction("create_theme", setThemeFn);
    evaluator.registerFunction("set_background", dummyFn);
    evaluator.registerFunction("set_material", setMaterialFn);

    evaluator.evaluateSource(scriptSource);

    if (evaluator.hasVariable("roughness")) {
        parsedRoughness = static_cast<float>(evaluator.getVariable("roughness").asFloat(parsedRoughness));
    }
    if (evaluator.hasVariable("relief")) {
        parsedRelief = static_cast<float>(evaluator.getVariable("relief").asFloat(parsedRelief));
    }

    if (evaluator.hasFunction("on_draw_background")) {
        evaluator.callFunction("on_draw_background", {
            eatsbits::eatscript::Value("ctx"),
            eatsbits::eatscript::Value(static_cast<double>(bakeW)),
            eatsbits::eatscript::Value(static_cast<double>(bakeH))
        });
        if (!evaluator.getLastError().empty()) {
            std::cerr << "[SolEngine] on_draw_background error: " << evaluator.getLastError() << "\n";
        }
    } else if (evaluator.hasFunction("on_draw_table")) {
        evaluator.callFunction("on_draw_table", {
            eatsbits::eatscript::Value("ctx"),
            eatsbits::eatscript::Value(static_cast<double>(bakeW)),
            eatsbits::eatscript::Value(static_cast<double>(bakeH))
        });
        if (!evaluator.getLastError().empty()) {
            std::cerr << "[SolEngine] on_draw_table error: " << evaluator.getLastError() << "\n";
        }
    } else if (evaluator.hasFunction("background_shader")) {
        auto fnVal = evaluator.getVariable("background_shader");
        if (fnVal.isFunction() && fnVal.asFuncDef()) {
            float sU0 = static_cast<float>(evaluator.getVariable("u0").asFloat());
            float sU1 = static_cast<float>(evaluator.getVariable("u1").asFloat());
            float sU2 = static_cast<float>(evaluator.getVariable("u2").asFloat());
            float sU3 = static_cast<float>(evaluator.getVariable("u3").asFloat());
            canvas.applyShader(fnVal.asFuncDef().get(), "", 1, Suit::Spades, 1.0f, sU0, sU1, sU2, sU3);
        }
    }

    outW = bakeW;
    outH = bakeH;
    outRgba = std::move(canvas.rgba());
    if (outRoughness) *outRoughness = parsedRoughness;
    if (outRelief) *outRelief = parsedRelief;
    return true;
}

const char* getBuiltinGpuThemeWgsl(const std::string& themeId) {
    if (themeId == "checkerboard") {
        return R"(
struct BgBakeUniforms {
    u0: f32, u1: f32, u2: f32, u3: f32,
    base_r: f32, base_g: f32, base_b: f32, seed: f32,
    width: f32, height: f32, texel_x: f32, texel_y: f32,
    time: f32, _pad0: f32, _pad1: f32, _pad2: f32,
};
@group(0) @binding(0) var<uniform> ubg: BgBakeUniforms;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}
@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let px = in.uv.x * ubg.width;
    let py = in.uv.y * ubg.height;
    let tile = max(32.0, min(ubg.width, ubg.height) * 0.065);
    let cx = floor(px / tile);
    let cy = floor(py / tile);
    let parity = (cx + cy) - floor((cx + cy) * 0.5) * 2.0;
    let baseCol = vec3<f32>(ubg.u0, ubg.u1, ubg.u2);
    let darkCol = baseCol * 0.84;
    let col = mix(darkCol, baseCol, parity);
    let aspect = ubg.height / max(ubg.width, 1.0);
    let d = length(vec2<f32>((in.uv.x * 2.0 - 1.0) * 0.92, (in.uv.y * 2.0 - 1.0) * aspect));
    let vig = smoothstep(2.2, 0.25, d);
    return vec4<f32>(clamp(col * mix(0.76, 1.0, vig), vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
)";
    }
    if (themeId == "scanline_felt") {
        return R"(
struct BgBakeUniforms {
    u0: f32, u1: f32, u2: f32, u3: f32,
    base_r: f32, base_g: f32, base_b: f32, seed: f32,
    width: f32, height: f32, texel_x: f32, texel_y: f32,
    time: f32, _pad0: f32, _pad1: f32, _pad2: f32,
};
@group(0) @binding(0) var<uniform> ubg: BgBakeUniforms;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}
@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let px = in.uv.x * ubg.width;
    let py = in.uv.y * ubg.height;
    let rib = sin(py * (6.2831853 / 4.0)) * 0.045;
    let fine = sin(px * (6.2831853 / 2.0)) * 0.012;
    let baseCol = vec3<f32>(ubg.u0, ubg.u1, ubg.u2);
    let aspect = ubg.height / max(ubg.width, 1.0);
    let d = length(vec2<f32>((in.uv.x * 2.0 - 1.0) * 0.92, (in.uv.y * 2.0 - 1.0) * aspect));
    let vig = smoothstep(2.2, 0.25, d);
    let col = (baseCol + vec3<f32>(rib + fine)) * mix(0.74, 1.0, vig);
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
)";
    }
    if (themeId == "matte_grain") {
        return R"(
struct BgBakeUniforms {
    u0: f32, u1: f32, u2: f32, u3: f32,
    base_r: f32, base_g: f32, base_b: f32, seed: f32,
    width: f32, height: f32, texel_x: f32, texel_y: f32,
    time: f32, _pad0: f32, _pad1: f32, _pad2: f32,
};
@group(0) @binding(0) var<uniform> ubg: BgBakeUniforms;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}
fn ign(p: vec2<f32>) -> f32 {
    return fract(52.9829189 * fract(dot(p, vec2<f32>(0.06711056, 0.00583715))));
}
@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let p = floor(vec2<f32>(in.uv.x * ubg.width, in.uv.y * ubg.height));
    // High-frequency blue-noise-like Interleaved Gradient Noise grain
    let g1 = ign(p) - 0.5;
    let g2 = ign(floor(p * 0.5) + vec2<f32>(17.0, 31.0)) - 0.5;
    let grain = g1 * 0.036 + g2 * 0.018;
    let baseCol = vec3<f32>(ubg.u0, ubg.u1, ubg.u2);
    let aspect = ubg.height / max(ubg.width, 1.0);
    let d = length(vec2<f32>((in.uv.x * 2.0 - 1.0) * 0.92, (in.uv.y * 2.0 - 1.0) * aspect));
    let vig = smoothstep(2.2, 0.22, d);
    let col = (baseCol + vec3<f32>(grain)) * mix(0.78, 1.0, vig);
    return vec4<f32>(clamp(col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
)";
    }
    if (themeId == "marble") {
        return R"(// @compute_marble
struct BgBakeUniforms {
    u0: f32, u1: f32, u2: f32, u3: f32,
    base_r: f32, base_g: f32, base_b: f32, seed: f32,
    width: f32, height: f32, texel_x: f32, texel_y: f32,
    time: f32, _pad0: f32, _pad1: f32, _pad2: f32,
};
@group(0) @binding(0) var<uniform> ubg: BgBakeUniforms;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}

fn hash21(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + vec3<f32>(dot(p3, vec3<f32>(p3.y + 33.33, p3.z + 33.33, p3.x + 33.33)));
    return fract((p3.x + p3.y) * p3.z);
}

fn hash22(p: vec2<f32>) -> vec2<f32> {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * vec3<f32>(0.1031, 0.1030, 0.0973));
    p3 = p3 + vec3<f32>(dot(p3, vec3<f32>(p3.y + 33.33, p3.z + 33.33, p3.x + 33.33)));
    return fract(vec2<f32>((p3.x + p3.y) * p3.z, (p3.x + p3.z) * p3.y));
}

fn grad2(ip: vec2<f32>) -> vec2<f32> {
    let a = hash21(ip) * 6.2831853;
    return vec2<f32>(cos(a), sin(a));
}

fn gnoise(p: vec2<f32>) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    let a = dot(grad2(i + vec2<f32>(0.0, 0.0)), f - vec2<f32>(0.0, 0.0));
    let b = dot(grad2(i + vec2<f32>(1.0, 0.0)), f - vec2<f32>(1.0, 0.0));
    let c = dot(grad2(i + vec2<f32>(0.0, 1.0)), f - vec2<f32>(0.0, 1.0));
    let d = dot(grad2(i + vec2<f32>(1.0, 1.0)), f - vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y) * 0.5 + 0.5;
}

fn rot2(p: vec2<f32>, c: f32, s: f32) -> vec2<f32> {
    return vec2<f32>(p.x * c - p.y * s, p.x * s + p.y * c);
}

fn fbm5(pIn: vec2<f32>) -> f32 {
    var p = pIn;
    var v = 0.0;
    var a = 0.5;
    for (var i: i32 = 0; i < 5; i = i + 1) {
        v = v + a * gnoise(p);
        p = rot2(p * 2.03 + vec2<f32>(13.7, 7.3), 0.80, 0.60);
        a = a * 0.5;
    }
    return v;
}

fn fbm3(pIn: vec2<f32>) -> f32 {
    var p = pIn;
    var v = 0.0;
    var a = 0.5;
    for (var i: i32 = 0; i < 3; i = i + 1) {
        v = v + a * gnoise(p);
        p = rot2(p * 2.07 + vec2<f32>(5.9, 11.4), 0.80, 0.60);
        a = a * 0.5;
    }
    return v;
}

// Exact Euclidean Voronoi border distance + nearest cell hash (x = edgeDist, y = cellId, z = cellDist)
fn voronoiCrack(p: vec2<f32>) -> vec3<f32> {
    let n = floor(p);
    let f = fract(p);

    var mg = vec2<f32>(0.0, 0.0);
    var mr = vec2<f32>(0.0, 0.0);
    var md = 8.0;
    var cellId = 0.0;

    for (var j: i32 = -1; j <= 1; j = j + 1) {
        for (var i: i32 = -1; i <= 1; i = i + 1) {
            let g = vec2<f32>(f32(i), f32(j));
            let o = hash22(n + g) * 0.84 + vec2<f32>(0.08, 0.08);
            let r = g + o - f;
            let d = dot(r, r);
            if (d < md) {
                md = d;
                mr = r;
                mg = g;
                cellId = hash21(n + g + vec2<f32>(19.1, 47.3));
            }
        }
    }

    var edgeDist = 8.0;
    for (var j: i32 = -1; j <= 1; j = j + 1) {
        for (var i: i32 = -1; i <= 1; i = i + 1) {
            let g = mg + vec2<f32>(f32(i), f32(j));
            let o = hash22(n + g) * 0.84 + vec2<f32>(0.08, 0.08);
            let r = g + o - f;
            let diff = r - mr;
            if (dot(diff, diff) > 0.00001) {
                let d = dot(0.5 * (mr + r), normalize(diff));
                edgeDist = min(edgeDist, d);
            }
        }
    }
    return vec3<f32>(edgeDist, cellId, sqrt(md));
}

@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    // 1. Stone palette from uniforms (fallback to Bianco Carrara if unset)
    let hasOpt = step(0.001, ubg.u0 + ubg.u1 + ubg.u2);
    let baseCol = mix(vec3<f32>(0.89, 0.89, 0.88), vec3<f32>(ubg.u0, ubg.u1, ubg.u2), hasOpt);
    let uParam = mix(-0.5, ubg.u3, hasOpt);
    let isDark = step(0.0, uParam);
    let styleAmt = abs(uParam);

    // 2. Aspect-correct, seed-shifted geological slab space (~28 deg strike)
    let aspect = ubg.width / max(ubg.height, 1.0);
    let seedOff = vec2<f32>(
        fract(sin(ubg.seed * 12.9898 + 1.7) * 43758.5453) * 14.0,
        fract(sin(ubg.seed * 78.233 + 4.3) * 28461.9137) * 14.0
    );
    let p0 = vec2<f32>((in.uv.x - 0.5) * aspect, in.uv.y - 0.5) * 2.15;
    let slab = rot2(p0, 0.883, 0.469) + seedOff;

    // 3. Multi-scale metamorphic + tectonic domain warp
    let w1 = vec2<f32>(fbm5(slab * 1.15 + vec2<f32>(2.3, 5.7)), fbm5(slab * 1.15 + vec2<f32>(9.1, 1.4))) - vec2<f32>(0.5);
    let q = slab + w1 * mix(1.05, 0.72, isDark);

    // High-frequency jagged tectonic kink warp for crisp geological fractures
    let w2 = vec2<f32>(fbm5(q * 3.1 + vec2<f32>(4.2, 8.6)), fbm5(q * 3.1 + vec2<f32>(13.5, 3.1))) - vec2<f32>(0.5);
    let w3 = vec2<f32>(fbm3(q * 8.4 + vec2<f32>(1.7, 17.2)), fbm3(q * 8.4 + vec2<f32>(21.3, 6.8))) - vec2<f32>(0.5);
    let fracPos = q + w2 * 0.34 + w3 * 0.085;

    // 4. Voronoi breccia clasts & three-tier fracture networks
    let v1 = voronoiCrack(fracPos * 1.48);
    let v2 = voronoiCrack(rot2(fracPos, 0.68, 0.73) * 3.15 + vec2<f32>(7.4, 3.9));
    let v3 = voronoiCrack(rot2(fracPos, 0.34, -0.94) * 6.40 + vec2<f32>(15.2, 11.8));

    // Variable vein width modulation (veins pinch, swell, and occasionally bloom into pockets)
    let widthField1 = fbm3(q * 2.4 + vec2<f32>(6.1, 14.3));
    let widthField2 = fbm3(q * 4.6 + vec2<f32>(18.2, 2.7));
    let clusterMask = smoothstep(0.28, 0.76, fbm3(q * 1.75 + vec2<f32>(11.4, 19.6)));

    // Primary veins: sharp crisp fractures with pinching/swelling + calcite pocket blooms
    let wPrimary = mix(0.005, 0.036, pow(widthField1, 1.55)) * mix(0.85, 1.15, isDark);
    let vein1Core = 1.0 - smoothstep(wPrimary * 0.30, wPrimary * 1.25, v1.x);
    let pocketNoise = smoothstep(0.56, 0.86, fbm5(fracPos * 5.2 + vec2<f32>(3.3, 9.7)));
    let vein1Pocket = (1.0 - smoothstep(0.0, 0.11, v1.x)) * pocketNoise * smoothstep(0.52, 0.82, widthField1);
    let vein1 = clamp(vein1Core + vein1Pocket * 0.85, 0.0, 1.0);
    let halo1 = 1.0 - smoothstep(0.0, mix(0.18, 0.075, isDark), v1.x);

    // Secondary branching spiderweb cracks
    let wSecondary = mix(0.003, 0.015, widthField2);
    let vein2Raw = 1.0 - smoothstep(wSecondary * 0.25, wSecondary * 1.35, v2.x);
    let vein2 = vein2Raw * mix(0.35, 1.0, clusterMask);
    let halo2 = (1.0 - smoothstep(0.0, 0.06, v2.x)) * clusterMask;

    // Tertiary hairline micro-cracks & dark tectonic suture seams
    let hairline = (1.0 - smoothstep(0.001, 0.011, v3.x)) * smoothstep(0.38, 0.78, fbm3(q * 3.8 + vec2<f32>(2.1, 25.4)));

    // Metamorphic diagonal mineral ribbons (prominent in light crystalline marbles like Rosa Portogallo / Carrara)
    let metaCoord = vec2<f32>(q.x * 1.15, q.y * 2.85) + w2 * 0.55;
    let metaWave = fbm5(metaCoord + vec2<f32>(4.7, 1.9));
    let metaRidge = 1.0 - abs(metaWave * 2.0 - 1.0);
    let metaVein = smoothstep(0.80, 0.985, metaRidge);
    let metaHalo = smoothstep(0.56, 0.94, metaRidge);
    let metaThread = smoothstep(0.92, 0.996, metaRidge);

    // 5. Breccia clast body variation, milky translucency, & mineral inclusions
    let clastHash = v1.y;
    let darkClast = smoothstep(0.70, 0.96, clastHash);
    let warmClast = smoothstep(0.22, 0.62, clastHash) - darkClast;
    let bodyCloud = fbm5(q * 1.65 + vec2<f32>(15.2, 6.4));
    let milkyStreak = smoothstep(0.54, 0.86, fbm5(vec2<f32>(q.x * 0.9, q.y * 2.3) + vec2<f32>(8.3, 12.1)));

    // Fine dark iron-oxide flecks & pale mineral inclusions (authentic to brecciated stone)
    let fleckNoise = gnoise(fracPos * 38.0 + vec2<f32>(4.1, 9.2)) * gnoise(fracPos * 67.0 + vec2<f32>(17.3, 3.8));
    let darkFlecks = smoothstep(0.56, 0.74, fleckNoise);
    let paleInclusions = smoothstep(0.70, 0.86, gnoise(fracPos * 19.0 + vec2<f32>(29.4, 14.1)) * fbm3(fracPos * 7.5));

    // 6. Compose Dark/Brecciated Stone vs Light/Translucent Crystalline Stone
    // --- Dark / Brecciated branch (Rosso Levanto, Nero Marquina, Emperador Dark, Verde Alpi) ---
    var darkBody = baseCol;
    darkBody = darkBody * mix(0.86, 1.14, bodyCloud);
    darkBody = mix(darkBody, darkBody * vec3<f32>(0.54, 0.48, 0.46), darkClast * 0.72);
    darkBody = mix(darkBody, darkBody * vec3<f32>(1.14, 1.06, 0.98), warmClast * 0.28);
    // Subtle dark mineral flecks & pale mineral grains inside clasts
    darkBody = mix(darkBody, darkBody * 0.34, darkFlecks * 0.68);
    darkBody = mix(darkBody, mix(darkBody * 1.55, vec3<f32>(0.90, 0.82, 0.74), 0.45), paleInclusions * 0.48);

    // Dark unfilled tectonic suture seams bordering clasts
    let darkSuture = (1.0 - smoothstep(0.002, 0.016, v1.x)) * (1.0 - vein1 * 0.85) * smoothstep(0.32, 0.68, fbm3(q * 3.1));
    let darkCrack2 = (1.0 - smoothstep(0.001, 0.012, v2.x)) * (1.0 - vein2 * 0.85) * 0.55;
    darkBody = mix(darkBody, darkBody * 0.36, clamp(darkSuture * 0.85 + darkCrack2 * 0.55, 0.0, 0.85));

    // Crisp alabaster/calcite veins with subtle internal grey-crystalline depth
    let calciteShade = mix(0.84, 1.0, fbm3(fracPos * 12.0 + vec2<f32>(2.2, 8.8)));
    let calciteCol = mix(vec3<f32>(0.88, 0.85, 0.81), vec3<f32>(0.97, 0.95, 0.92), styleAmt) * calciteShade;
    let darkHaloCol = mix(darkBody * 1.28, calciteCol, 0.28);
    darkBody = mix(darkBody, darkHaloCol, halo1 * 0.32 * smoothstep(0.35, 0.75, widthField1));
    let darkVeinMask = clamp(vein1 * 0.96 + vein2 * 0.82 + hairline * 0.58, 0.0, 1.0);
    darkBody = mix(darkBody, calciteCol, darkVeinMask);

    // --- Light / Translucent Crystalline branch (Rosa Portogallo, Bianco Carrara, Calacatta Gold, Giallo Siena) ---
    var lightBody = baseCol;
    // Broad milky translucent calcite clouds + soft warm blush/cream depth
    let milkyWhite = mix(baseCol, vec3<f32>(0.985, 0.975, 0.965), 0.72);
    let warmCloud = baseCol * vec3<f32>(0.99, 0.93, 0.90);
    lightBody = mix(warmCloud, milkyWhite, milkyStreak * 0.62);
    lightBody = lightBody * mix(0.94, 1.05, bodyCloud);
    // Subtle clast translucency shifts
    lightBody = mix(lightBody, milkyWhite, smoothstep(0.55, 0.92, clastHash) * 0.24);

    // Soft feathered rose-taupe / warm grey mineral halo along metamorphic veins
    let haloMineral = baseCol * vec3<f32>(0.78, 0.62, 0.60);
    let lightHaloMask = clamp(halo1 * 0.48 + metaHalo * 0.44 + halo2 * 0.32, 0.0, 1.0);
    lightBody = mix(lightBody, haloMineral, lightHaloMask * 0.52);

    // Primary feathered veins (warm dusty rose/taupe on Rosa Portogallo, mineral grey on Carrara)
    let midMineral = baseCol * vec3<f32>(0.64, 0.52, 0.50);
    let lightVeinMid = clamp(vein1 * 0.68 + metaVein * 0.58 + vein2 * 0.55, 0.0, 1.0);
    lightBody = mix(lightBody, midMineral, lightVeinMid * 0.68);

    // Crisp dark mineral stylolite core threads (fine slate/olive-charcoal veins)
    let threadCol = baseCol * vec3<f32>(0.36, 0.35, 0.34);
    let lightThreadMask = clamp(vein1Core * 0.72 + metaThread * 0.78 + hairline * 0.62, 0.0, 1.0);
    lightBody = mix(lightBody, threadCol, lightThreadMask * 0.62);

    // Warm ochre/gold mineral accents (strongest on Calacatta Gold, warm trace on Rosa & Giallo)
    let goldWeight = smoothstep(0.45, 1.0, styleAmt) * 0.62;
    let goldCol = vec3<f32>(0.76, 0.58, 0.32);
    let goldMask = smoothstep(0.48, 0.88, fbm3(fracPos * 3.4 + vec2<f32>(1.1, 9.8))) * clamp(vein1 + metaVein * 0.7, 0.0, 1.0) * goldWeight;
    lightBody = mix(lightBody, goldCol, goldMask);

    // Tiny subtle mineral pinpoints on light stone
    lightBody = mix(lightBody, threadCol, darkFlecks * 0.14);

    // Select final stone chemistry
    var col = mix(lightBody, darkBody, isDark);

    // 7. Subtle micro-crystalline sparkle grain + gentle tabletop edge framing
    let px = in.uv.x * ubg.width;
    let py = in.uv.y * ubg.height;
    let grain = (fract(sin(px * 12.9898 + py * 78.233) * 43758.5453) - 0.5) * 0.012;
    let dVig = length(vec2<f32>((in.uv.x - 0.5) * 1.28, (in.uv.y - 0.5) * 1.28));
    let vig = 1.0 - smoothstep(0.48, 1.15, dVig) * 0.14;

    col = clamp((col + vec3<f32>(grain)) * vig, vec3<f32>(0.0), vec3<f32>(1.0));
    return vec4<f32>(col, 1.0);
}
)";
    }
    return nullptr;
}

bool resolveEatsGpuShader(
    const std::string& scriptSource,
    const ThemeOptionChoice* optChoice,
    TableTintPreset tint,
    std::string& outWgsl,
    float& outRoughness,
    float& outRelief,
    float& outBaseR,
    float& outBaseG,
    float& outBaseB,
    bool* outAnimated = nullptr,
    std::string* errorOut = nullptr
) {
    outWgsl.clear();
    if (outAnimated) *outAnimated = false;
    outBaseR = 0.10f;
    outBaseG = 0.14f;
    outBaseB = 0.12f;

    eatsbits::eatscript::Evaluator evaluator;
    eatsbits::eatscript::registerStandardLibrary(evaluator);

    evaluator.setVariable("w", eatsbits::eatscript::Value(1280.0));
    evaluator.setVariable("h", eatsbits::eatscript::Value(720.0));
    evaluator.setVariable("width", eatsbits::eatscript::Value(1280.0));
    evaluator.setVariable("height", eatsbits::eatscript::Value(720.0));

    if (optChoice) {
        evaluator.setVariable("u0", eatsbits::eatscript::Value(static_cast<double>(optChoice->u[0])));
        evaluator.setVariable("u1", eatsbits::eatscript::Value(static_cast<double>(optChoice->u[1])));
        evaluator.setVariable("u2", eatsbits::eatscript::Value(static_cast<double>(optChoice->u[2])));
        evaluator.setVariable("u3", eatsbits::eatscript::Value(static_cast<double>(optChoice->u[3])));
        evaluator.setVariable("option_id", eatsbits::eatscript::Value(optChoice->id));
        evaluator.setVariable("option_name", eatsbits::eatscript::Value(optChoice->name));
        evaluator.setVariable("theme_option", eatsbits::eatscript::Value(optChoice->id));
    } else {
        const auto* tintInfo = getTableTintInfo(tint);
        bool tintActive = (tint != TableTintPreset::Auto && tintInfo != nullptr);
        evaluator.setVariable("u0", eatsbits::eatscript::Value(tintActive ? static_cast<double>(tintInfo->r) : 0.0));
        evaluator.setVariable("u1", eatsbits::eatscript::Value(tintActive ? static_cast<double>(tintInfo->g) : 0.0));
        evaluator.setVariable("u2", eatsbits::eatscript::Value(tintActive ? static_cast<double>(tintInfo->b) : 0.0));
        evaluator.setVariable("u3", eatsbits::eatscript::Value(tintActive ? 1.0 : 0.0));
        evaluator.setVariable("option_id", eatsbits::eatscript::Value(""));
        evaluator.setVariable("option_name", eatsbits::eatscript::Value(""));
        evaluator.setVariable("theme_option", eatsbits::eatscript::Value(""));
    }

    using HostArgs = const std::vector<eatsbits::eatscript::Value>&;
    using HostKwargs = const std::map<std::string, eatsbits::eatscript::Value>&;

    std::string chosenShaderName;
    auto dummyFn = [](HostArgs, HostKwargs) -> eatsbits::eatscript::Value { return eatsbits::eatscript::Value(true); };
    auto setMaterialFn = [&](HostArgs args, HostKwargs kwargs) -> eatsbits::eatscript::Value {
        outRoughness = eatsbits::eatscript::resolveArg(args, kwargs, 0, "roughness", eatsbits::eatscript::Value(0.85)).asFloat(0.85f);
        if (args.size() > 1 || kwargs.find("relief") != kwargs.end()) {
            outRelief = eatsbits::eatscript::resolveArg(args, kwargs, 1, "relief", eatsbits::eatscript::Value(1.6)).asFloat(1.6f);
        }
        return eatsbits::eatscript::Value(true);
    };
    auto applyShaderFn = [&](HostArgs args, HostKwargs kwargs) -> eatsbits::eatscript::Value {
        auto nameVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "shader",
                       eatsbits::eatscript::resolveArg(args, kwargs, 0, "func", eatsbits::eatscript::Value("")));
        if (nameVal.isString()) {
            chosenShaderName = nameVal.asString();
        }
        return eatsbits::eatscript::Value(true);
    };

    evaluator.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("sol", "set_theme", dummyFn);
    evaluator.registerMemberFunction("sol", "define_theme", dummyFn);
    evaluator.registerMemberFunction("sol", "create_theme", dummyFn);
    evaluator.registerMemberFunction("sol", "set_background", dummyFn);
    evaluator.registerMemberFunction("sol", "set_material", setMaterialFn);

    evaluator.setVariable("ctx", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
    evaluator.registerMemberFunction("ctx", "set_material", setMaterialFn);
    evaluator.registerMemberFunction("ctx", "apply_shader", applyShaderFn);
    evaluator.registerMemberFunction("ctx", "draw_shader", applyShaderFn);
    evaluator.registerMemberFunction("ctx", "fill_rect", dummyFn);
    evaluator.registerMemberFunction("ctx", "stroke_rect", dummyFn);
    evaluator.registerMemberFunction("ctx", "clear", dummyFn);
    evaluator.registerMemberFunction("ctx", "fill_circle", dummyFn);
    evaluator.registerMemberFunction("ctx", "draw_line", dummyFn);

    evaluator.evaluateSource(scriptSource);
    if (evaluator.hasFunction("on_draw_background")) {
        evaluator.callFunction("on_draw_background", {
            eatsbits::eatscript::Value("ctx"),
            eatsbits::eatscript::Value(1280.0),
            eatsbits::eatscript::Value(720.0)
        });
    } else if (evaluator.hasFunction("on_draw_table")) {
        evaluator.callFunction("on_draw_table", {
            eatsbits::eatscript::Value("ctx"),
            eatsbits::eatscript::Value(1280.0),
            eatsbits::eatscript::Value(720.0)
        });
    } else if (evaluator.hasFunction("background_shader")) {
        chosenShaderName = "background_shader";
    }

    eatsbits::eatscript::WgslShaderTranspiler transpiler;
    outWgsl = transpiler.transpileBackgroundSource(scriptSource, chosenShaderName, errorOut);
    if (outAnimated) *outAnimated = transpiler.lastUsedTime();
    return !outWgsl.empty();
}

} // namespace

struct ProceduralBackgroundSystem::Impl {
    mutable std::recursive_mutex cacheMutex;
    std::atomic<bool> prebaking{false};
    std::atomic<bool> deferSyncBake{false};
    std::atomic<bool> bgTextureDirty{false};
    bool pbrEnabled{true};
    std::unordered_map<std::string, std::string> themeSources;

    bool customThemeLoaded{false};
    bool isCanvasTheme{false};
    std::string canvasThemeSource;
    PbrTextureData customTexture;
    PbrMaterialDef customDef;

    std::vector<TableThemeDef> scannedThemes;
    bool themesScanned{false};

    TableThemeId cachedTheme{static_cast<TableThemeId>(-1)};
    std::string cachedSlug;
    TableTintPreset currentTint{TableTintPreset::Auto};
    TableTintPreset cachedTint{TableTintPreset::Count};
    std::string currentOption;
    std::string cachedOption{"__none__"};
    TableThemeDef activeCustomThemeDef;
    bool cachedCustom{false};
    int cachedW{0};
    int cachedH{0};
    bool cachedGpuBaked{false};
    bool cachedAnimated{false};
    std::vector<uint8_t> cachedBakedRgba;
    struct CachedBgWgslEntry {
        std::string wgsl;
        bool animated{false};
        float roughness{0.85f};
        float relief{1.6f};
        float baseR{0.10f};
        float baseG{0.14f};
        float baseB{0.12f};
    };
    std::unordered_map<std::string, CachedBgWgslEntry> cachedWgslByKey;
    float activeRoughness{0.85f};
    float activeRelief{1.6f};

    void invalidate() noexcept {
        std::lock_guard<std::recursive_mutex> lock(cacheMutex);
        cachedTheme = static_cast<TableThemeId>(-1);
        cachedSlug.clear();
        cachedTint = TableTintPreset::Count;
        cachedOption = "__none__";
        cachedCustom = false;
        cachedW = 0;
        cachedH = 0;
        cachedGpuBaked = false;
        cachedAnimated = false;
        cachedBakedRgba.clear();
        activeRoughness = 0.85f;
        activeRelief = 1.6f;
        bgTextureDirty.store(true, std::memory_order_release);
    }

    static bool parseThemeMetadata(
        const std::string& content,
        std::string& outId,
        std::string& outName,
        float& outRoughness,
        float& outRelief,
        std::string& outOptionLabel,
        std::vector<ThemeOptionChoice>& outOptions
    ) {
        size_t callPos = content.find("define_theme");
        if (callPos == std::string::npos) callPos = content.find("set_theme");
        if (callPos == std::string::npos) return false;

        size_t openParen = content.find('(', callPos);
        if (openParen == std::string::npos) return false;

        int depth = 1;
        bool inQuote = false;
        char quoteChar = 0;
        size_t closeParen = std::string::npos;
        for (size_t i = openParen + 1; i < content.size(); ++i) {
            char ch = content[i];
            if (inQuote) {
                if (ch == '\\' && i + 1 < content.size()) {
                    ++i;
                } else if (ch == quoteChar) {
                    inQuote = false;
                }
            } else {
                if (ch == '"' || ch == '\'') {
                    inQuote = true;
                    quoteChar = ch;
                } else if (ch == '(' || ch == '{' || ch == '[') {
                    depth++;
                } else if (ch == ')' || ch == '}' || ch == ']') {
                    depth--;
                    if (depth == 0) {
                        closeParen = i;
                        break;
                    }
                }
            }
        }

        if (closeParen == std::string::npos) return false;

        std::string callCode = "sol = {}\nsol." + content.substr(callPos, closeParen - callPos + 1);

        eatsbits::eatscript::Evaluator eval;
        eval.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));

        bool parsed = false;
        auto handler = [&](const std::vector<eatsbits::eatscript::Value>& args,
                           const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
            auto dictVal = eatsbits::eatscript::resolveArg(args, kwargs, 0, "theme", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
            if (dictVal.isDict()) {
                if (dictVal.hasKey("id")) outId = dictVal.get("id").asString();
                if (dictVal.hasKey("name")) outName = dictVal.get("name").asString();
                if (dictVal.hasKey("roughness")) outRoughness = dictVal.get("roughness").asFloat(outRoughness);
                if (dictVal.hasKey("relief")) outRelief = dictVal.get("relief").asFloat(outRelief);
                if (dictVal.hasKey("option_label")) outOptionLabel = dictVal.get("option_label").asString();
                if (dictVal.hasKey("options")) {
                    auto opts = dictVal.get("options");
                    if (opts.isList()) {
                        for (const auto& item : opts.asList()) {
                            if (item.isDict()) {
                                ThemeOptionChoice choice;
                                choice.id = item.get("id").asString();
                                choice.name = item.get("name").asString();
                                if (item.hasKey("u")) {
                                    const auto uVal = item.get("u");
                                    if (uVal.isList()) {
                                        const auto& uList = uVal.asList();
                                        for (size_t ui = 0; ui < 4 && ui < uList.size(); ++ui) {
                                            choice.u[ui] = uList[ui].asFloat(0.0f);
                                        }
                                    }
                                }
                                if (!choice.id.empty()) {
                                    if (choice.name.empty()) choice.name = choice.id;
                                    outOptions.push_back(std::move(choice));
                                }
                            }
                        }
                    }
                }
                parsed = true;
            }
            return eatsbits::eatscript::Value(true);
        };

        eval.registerMemberFunction("sol", "set_theme", handler);
        eval.registerMemberFunction("sol", "define_theme", handler);
        eval.registerMemberFunction("sol", "create_theme", handler);
        eval.registerFunction("set_theme", handler);
        eval.registerFunction("create_theme", handler);

        eval.evaluateSource(callCode);
        return parsed;
    }

    void scanThemes(const std::string& themesDir = "themes") {
        std::lock_guard<std::recursive_mutex> lock(cacheMutex);
        scannedThemes.clear();

        // 1. Built-in instant non-CPU themes (Pastel + GPU fast-path patterns)
        scannedThemes.push_back(TableThemeDef{
            "pastel",
            "PASTEL",
            "",
            TableThemeId::PastelTan,
            false,
            0.95f,
            0.0f,
            "Color",
            {
                {"tan",        "Tan",        {0.83f, 0.77f, 0.69f, 1.0f}},
                {"olive",      "Olive",      {0.68f, 0.74f, 0.62f, 1.0f}},
                {"auburn",     "Auburn",     {0.74f, 0.56f, 0.49f, 1.0f}},
                {"slate_blue", "Slate Blue", {0.65f, 0.73f, 0.80f, 1.0f}},
                {"rose",       "Rose",       {0.80f, 0.68f, 0.70f, 1.0f}},
                {"lavender",   "Lavender",   {0.73f, 0.70f, 0.80f, 1.0f}},
                {"seafoam",    "Seafoam",    {0.63f, 0.76f, 0.74f, 1.0f}},
                {"stone",      "Stone",      {0.75f, 0.75f, 0.73f, 1.0f}}
            }
        });
        scannedThemes.push_back(TableThemeDef{
            "checkerboard",
            "CHECKERBOARD",
            "",
            TableThemeId::Count,
            true,
            0.88f,
            1.0f,
            "Palette",
            {
                {"slate",      "Slate Gray",   {0.24f, 0.25f, 0.27f, 1.0f}},
                {"emerald",    "Classic Felt", {0.11f, 0.29f, 0.16f, 1.0f}},
                {"stone",      "Warm Stone",   {0.62f, 0.59f, 0.54f, 1.0f}},
                {"blueprint",  "Blueprint",    {0.14f, 0.22f, 0.34f, 1.0f}},
                {"linen",      "Cream Linen",  {0.78f, 0.74f, 0.66f, 1.0f}}
            }
        });
        scannedThemes.push_back(TableThemeDef{
            "scanline_felt",
            "SCANLINE FELT",
            "",
            TableThemeId::Count,
            true,
            0.94f,
            1.6f,
            "Felt",
            {
                {"emerald",    "Emerald Baize", {0.09f, 0.28f, 0.15f, 1.0f}},
                {"navy",       "Midnight Navy", {0.10f, 0.17f, 0.30f, 1.0f}},
                {"burgundy",   "Burgundy",      {0.30f, 0.10f, 0.13f, 1.0f}},
                {"charcoal",   "Slate Gray",    {0.20f, 0.21f, 0.23f, 1.0f}},
                {"camel",      "Camel Tan",     {0.42f, 0.35f, 0.24f, 1.0f}}
            }
        });
        scannedThemes.push_back(TableThemeDef{
            "matte_grain",
            "MATTE GRAIN",
            "",
            TableThemeId::Count,
            true,
            0.92f,
            1.2f,
            "Tone",
            {
                {"parchment",  "Warm Parchment", {0.79f, 0.74f, 0.65f, 1.0f}},
                {"charcoal",   "Slate Charcoal", {0.19f, 0.20f, 0.22f, 1.0f}},
                {"sage",       "Sage Felt",      {0.34f, 0.44f, 0.36f, 1.0f}},
                {"rose",       "Dusty Rose",     {0.58f, 0.44f, 0.46f, 1.0f}},
                {"navy",       "Deep Navy",      {0.13f, 0.19f, 0.29f, 1.0f}},
                {"stone",      "Stone Gray",     {0.54f, 0.54f, 0.52f, 1.0f}}
            }
        });
        const size_t kBuiltinCount = scannedThemes.size();

        std::error_code ec;
        const std::string searchPaths[] = {
            themesDir,
            "/" + themesDir,
            "../" + themesDir,
            "../../" + themesDir,
            "../../../" + themesDir,
            "assets/" + themesDir,
            "../assets/" + themesDir,
            "./" + themesDir
        };

        std::string targetDir;
        for (const auto& sp : searchPaths) {
            if (std::filesystem::exists(sp, ec) && std::filesystem::is_directory(sp, ec)) {
                targetDir = sp;
                break;
            }
        }

        if (targetDir.empty()) {
            for (uint8_t i = 1; i < static_cast<uint8_t>(TableThemeId::Count); ++i) {
                TableThemeId t = static_cast<TableThemeId>(i);
                const char* nm = SolitaireBoard::themeName(t);
                scannedThemes.push_back(TableThemeDef{
                    toLowerStr(nm),
                    nm,
                    "",
                    t,
                    true
                });
            }
            themesScanned = true;
            return;
        }

        std::unordered_map<std::string, size_t> idToIndex;
        std::unordered_map<std::string, size_t> nameToIndex;

        for (const auto& entry : std::filesystem::directory_iterator(targetDir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string ext = entry.path().extension().string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".eats") continue;

            std::string filePath = entry.path().string();
            std::string stem = entry.path().stem().string();

            std::ifstream f(filePath);
            if (!f.is_open()) continue;
            std::string fileContent;
            {
                std::stringstream ss;
                ss << f.rdbuf();
                fileContent = ss.str();
            }

            std::string parsedId;
            std::string parsedName;
            float parsedRoughness = -1.0f;
            float parsedRelief = -1.0f;
            std::string parsedOptionLabel;
            std::vector<ThemeOptionChoice> parsedOptions;

            if (!parseThemeMetadata(fileContent, parsedId, parsedName, parsedRoughness, parsedRelief, parsedOptionLabel, parsedOptions)) {
                std::istringstream iss(fileContent);
                std::string line;
                int linesRead = 0;
                while (std::getline(iss, line) && linesRead++ < 50) {
                    size_t cPos = line.find('#');
                    if (cPos != std::string::npos && line.find('"') == std::string::npos && line.find('\'') == std::string::npos) {
                        line = line.substr(0, cPos);
                    }
                    auto extractQuoted = [](const std::string& l, const std::string& key) -> std::string {
                        size_t k = l.find(key);
                        if (k == std::string::npos) return "";
                        size_t q1 = l.find_first_of("\"'", k + key.size());
                        if (q1 == std::string::npos) return "";
                        char qChar = l[q1];
                        size_t q2 = l.find(qChar, q1 + 1);
                        if (q2 == std::string::npos) return "";
                        return l.substr(q1 + 1, q2 - q1 - 1);
                    };
                    auto extractNum = [](const std::string& l, const std::string& key) -> float {
                        size_t k = l.find(key);
                        if (k == std::string::npos) return -1.0f;
                        size_t colon = l.find(':', k + key.size());
                        if (colon == std::string::npos) return -1.0f;
                        size_t start = l.find_first_not_of(" \t", colon + 1);
                        if (start == std::string::npos) return -1.0f;
                        try {
                            return std::stof(l.substr(start));
                        } catch (...) {
                            return -1.0f;
                        }
                    };
                    if (parsedId.empty()) {
                        parsedId = extractQuoted(line, "id");
                    }
                    if (parsedName.empty()) {
                        parsedName = extractQuoted(line, "name");
                    }
                    if (parsedRoughness < 0.0f) {
                        float fVal = extractNum(line, "roughness");
                        if (fVal >= 0.0f) parsedRoughness = fVal;
                    }
                    if (parsedRelief < 0.0f) {
                        float bVal = extractNum(line, "relief");
                        if (bVal >= 0.0f) parsedRelief = bVal;
                    }
                }
            }

            float themeRoughness = (parsedRoughness >= 0.0f) ? parsedRoughness : 0.85f;
            float themeRelief = (parsedRelief >= 0.0f) ? parsedRelief : 1.6f;

            if (parsedId.empty()) parsedId = stem;
            if (parsedName.empty()) {
                std::string s = stem;
                if (s.rfind("shader_", 0) == 0) s = s.substr(7);
                for (char& c : s) if (c == '_') c = ' ';
                parsedName = s;
            }

            for (char& c : parsedName) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));

            TableThemeId legacy = (parsedId == "pastel" || parsedId == "pastel_tan") ? TableThemeId::PastelTan : TableThemeId::Count;

            std::string lowerId = toLowerStr(parsedId);
            std::string lowerName = toLowerStr(parsedName);

            auto itName = nameToIndex.find(lowerName);
            if (itName != nameToIndex.end()) {
                size_t existingIdx = itName->second;
                scannedThemes[existingIdx].filePath = filePath;
                scannedThemes[existingIdx].id = parsedId;
                scannedThemes[existingIdx].roughness = themeRoughness;
                scannedThemes[existingIdx].relief = themeRelief;
                scannedThemes[existingIdx].optionLabel = parsedOptionLabel;
                scannedThemes[existingIdx].options = std::move(parsedOptions);
                themeSources[parsedId] = std::move(fileContent);
                continue;
            }

            auto itId = idToIndex.find(lowerId);
            if (itId != idToIndex.end()) {
                size_t existingIdx = itId->second;
                scannedThemes[existingIdx].filePath = filePath;
                scannedThemes[existingIdx].name = parsedName;
                scannedThemes[existingIdx].roughness = themeRoughness;
                scannedThemes[existingIdx].relief = themeRelief;
                scannedThemes[existingIdx].optionLabel = parsedOptionLabel;
                scannedThemes[existingIdx].options = std::move(parsedOptions);
                themeSources[parsedId] = std::move(fileContent);
                continue;
            }

            // Gate CPU-only themes: only register .eats themes that transpile cleanly to GPU WGSL
            {
                std::string testWgsl;
                std::string testErr;
                float dummyRough = themeRoughness;
                float dummyRelief = themeRelief;
                float dummyR = 0.0f, dummyG = 0.0f, dummyB = 0.0f;
                const ThemeOptionChoice* firstOpt = parsedOptions.empty() ? nullptr : &parsedOptions[0];
                if (!resolveEatsGpuShader(fileContent, firstOpt, TableTintPreset::Auto,
                                          testWgsl, dummyRough, dummyRelief, dummyR, dummyG, dummyB, nullptr, &testErr)) {
                    std::cout << "[SolEngine] Skipping non-GPU theme '" << parsedId
                              << "' (CPU bake disabled): " << testErr << "\n";
                    continue;
                }
            }

            size_t newIdx = scannedThemes.size();
            scannedThemes.push_back(TableThemeDef{
                parsedId,
                parsedName,
                filePath,
                legacy,
                true,
                themeRoughness,
                themeRelief,
                parsedOptionLabel,
                std::move(parsedOptions)
            });
            themeSources[parsedId] = std::move(fileContent);
            idToIndex[lowerId] = newIdx;
            nameToIndex[lowerName] = newIdx;
        }

        // Sort dynamically discovered GPU themes alphabetically after built-ins
        if (scannedThemes.size() > kBuiltinCount + 1) {
            std::sort(scannedThemes.begin() + static_cast<ptrdiff_t>(kBuiltinCount), scannedThemes.end(), [](const TableThemeDef& a, const TableThemeDef& b) {
                return a.name < b.name;
            });
        }

        themesScanned = true;
    }
};

ProceduralBackgroundSystem::ProceduralBackgroundSystem()
    : impl_(std::make_unique<Impl>()) {
    impl_->scanThemes("themes");
}

ProceduralBackgroundSystem::~ProceduralBackgroundSystem() = default;

ProceduralBackgroundSystem& ProceduralBackgroundSystem::instance() {
    static ProceduralBackgroundSystem s_instance;
    return s_instance;
}

const std::vector<TableThemeDef>& ProceduralBackgroundSystem::availableThemes() const noexcept {
    if (impl_) {
        if (!impl_->themesScanned) {
            impl_->scanThemes("themes");
        }
        return impl_->scannedThemes;
    }
    static const std::vector<TableThemeDef> s_empty;
    return s_empty;
}

const TableThemeDef* ProceduralBackgroundSystem::getThemeDef(size_t index) const noexcept {
    const auto& list = availableThemes();
    if (index < list.size()) {
        return &list[index];
    }
    return nullptr;
}

size_t ProceduralBackgroundSystem::findThemeIndex(const std::string& idOrName, TableThemeId fallback) const noexcept {
    const auto& list = availableThemes();
    if (list.empty()) return 0;

    if (!idOrName.empty()) {
        std::string lower = toLowerStr(idOrName);
        for (size_t i = 0; i < list.size(); ++i) {
            std::string idLower = toLowerStr(list[i].id);
            std::string nameLower = toLowerStr(list[i].name);
            if (idLower == lower || nameLower == lower) {
                return i;
            }
        }
        for (size_t i = 0; i < list.size(); ++i) {
            std::string idLower = toLowerStr(list[i].id);
            std::string nameLower = toLowerStr(list[i].name);
            std::string pathLower = toLowerStr(list[i].filePath);
            if (idLower.find(lower) != std::string::npos || nameLower.find(lower) != std::string::npos ||
                pathLower.find(lower) != std::string::npos || lower.find(idLower) != std::string::npos) {
                return i;
            }
        }
    }

    if (fallback != TableThemeId::Count) {
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i].legacyId == fallback) {
                return i;
            }
        }
    }
    return 0;
}

void ProceduralBackgroundSystem::scanThemesFolder(const std::string& themesDir) {
    if (impl_) {
        impl_->scanThemes(themesDir);
    }
}

bool ProceduralBackgroundSystem::prebakeThemeDef(
    const TableThemeDef& /*def*/,
    float /*w*/, float /*h*/,
    const eatsbits::ui::LightSource2D& /*light*/,
    const std::function<bool(float progress, const std::string& status)>& onProgress
) {
    if (!impl_) return false;
    clearCustomEatsTheme();
    if (onProgress) onProgress(1.0f, "GPU table surface ready.");
    return true;
}

void ProceduralBackgroundSystem::setDeferSynchronousBake(bool defer) noexcept {
    if (impl_) {
        impl_->deferSyncBake.store(defer, std::memory_order_release);
    }
}

bool ProceduralBackgroundSystem::isDeferringSynchronousBake() const noexcept {
    return impl_ && impl_->deferSyncBake.load(std::memory_order_acquire);
}

bool ProceduralBackgroundSystem::needsBakeFor(
    const std::string& /*themeSlug*/,
    TableThemeId /*legacyTheme*/,
    float /*w*/, float /*h*/,
    TableTintPreset /*tint*/,
    const std::string& /*optionId*/
) const noexcept {
    // GPU background baking completes in <1ms on demand; no async CPU prebake needed.
    return false;
}

bool ProceduralBackgroundSystem::needsResizeBake(
    const std::string& /*themeSlug*/,
    TableThemeId /*legacyTheme*/,
    float /*w*/, float /*h*/
) const noexcept {
    // GPU background baking handles resizes instantaneously on demand.
    return false;
}

bool ProceduralBackgroundSystem::prebakeCurrentSurface(
    const std::string& /*themeSlug*/,
    TableThemeId /*legacyTheme*/,
    float /*w*/, float /*h*/,
    const eatsbits::ui::LightSource2D& /*light*/,
    const std::function<bool(float progress, const std::string& status)>& onProgress
) {
    if (!impl_) return false;
    impl_->invalidate();
    if (onProgress) onProgress(1.0f, "GPU display surface ready.");
    return true;
}

void ProceduralBackgroundSystem::invalidateCache() noexcept {
    if (impl_) {
        impl_->invalidate();
    }
}

void ProceduralBackgroundSystem::registerTheme(const TableThemeDef& def, const std::string& scriptSource) {
    if (!impl_ || def.id.empty()) return;
    std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
    if (!impl_->themesScanned) {
        scanThemesFolder("themes");
    }
    if (!scriptSource.empty()) {
        impl_->themeSources[def.id] = scriptSource;
    }
    for (auto& t : impl_->scannedThemes) {
        if (t.id == def.id) {
            t = def;
            if (impl_->cachedSlug == def.id) {
                impl_->invalidate();
            }
            return;
        }
    }
    impl_->scannedThemes.push_back(def);
}

bool ProceduralBackgroundSystem::prebakeTheme(
    TableThemeId theme,
    float w, float h,
    const eatsbits::ui::LightSource2D& light,
    const std::function<bool(float progress, const std::string& status)>& onProgress
) {
    if (!impl_) return false;
    size_t idx = findThemeIndex("", theme);
    const auto* def = getThemeDef(idx);
    if (def) return prebakeThemeDef(*def, w, h, light, onProgress);
    return false;
}

void ProceduralBackgroundSystem::setPbrTexturesEnabled(bool enable) noexcept {
    if (impl_) {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->pbrEnabled = enable;
        impl_->cachedTheme = static_cast<TableThemeId>(-1);
        impl_->cachedCustom = false;
        impl_->cachedW = 0;
        impl_->cachedH = 0;
        impl_->cachedBakedRgba.clear();
    }
}

bool ProceduralBackgroundSystem::isPbrTexturesEnabled() const noexcept {
    if (!impl_) return false;
    std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
    return impl_->pbrEnabled;
}

void ProceduralBackgroundSystem::setThemeOption(const std::string& optionId) noexcept {
    if (impl_) {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        if (impl_->currentOption != optionId) {
            impl_->currentOption = optionId;
            impl_->invalidate();
        }
    }
}

std::string ProceduralBackgroundSystem::themeOption() const noexcept {
    if (!impl_) return {};
    std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
    return impl_->currentOption;
}

const ThemeOptionChoice* ProceduralBackgroundSystem::getActiveOption(const TableThemeDef& def) const noexcept {
    if (def.options.empty()) return nullptr;
    std::string curOpt = themeOption();
    if (!curOpt.empty()) {
        for (const auto& opt : def.options) {
            if (opt.id == curOpt) return &opt;
        }
    }
    return &def.options[0];
}

void ProceduralBackgroundSystem::setTableTint(TableTintPreset tint) noexcept {
    if (impl_) {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        if (impl_->currentTint != tint) {
            impl_->currentTint = tint;
            impl_->invalidate();
        }
    }
}

TableTintPreset ProceduralBackgroundSystem::tableTint() const noexcept {
    if (!impl_) return TableTintPreset::Auto;
    std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
    return impl_->currentTint;
}

bool ProceduralBackgroundSystem::hasProceduralMaterial(TableThemeId theme) const noexcept {
    return theme != TableThemeId::PastelTan;
}

bool ProceduralBackgroundSystem::hasPbrMaterial(TableThemeId theme) const noexcept {
    return theme != TableThemeId::PastelTan;
}

bool ProceduralBackgroundSystem::loadCustomThemeFromMemory(
    const uint8_t* blobData,
    size_t blobSize,
    float uvScale,
    float normalStrength,
    float specularIntensity,
    float ambientLevel,
    float diffuseLevel,
    float tintR,
    float tintG,
    float tintB
) {
    if (!impl_ || !blobData || blobSize == 0) return false;

    PbrMaterialDef customDef{
        "CustomMaterial", "custom",
        uvScale, normalStrength, specularIntensity,
        ambientLevel, diffuseLevel,
        tintR, tintG, tintB
    };
    PbrTextureData customTex;
    if (loadMaterialFromBytes(blobData, blobSize, customTex, customDef)) {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->customThemeLoaded = true;
        impl_->customTexture = std::move(customTex);
        impl_->customDef = customDef;
        impl_->cachedTheme = static_cast<TableThemeId>(-1);
        impl_->cachedCustom = false;
        impl_->cachedW = 0;
        impl_->cachedH = 0;
        impl_->cachedBakedRgba.clear();
        return true;
    }
    return false;
}

bool ProceduralBackgroundSystem::loadProceduralTheme(
    const std::string& scriptPathOrSource,
    const ProceduralBakeOptions& options
) {
    if (!impl_) return false;

    std::string content = scriptPathOrSource;
    std::error_code ec;
    if (std::filesystem::exists(scriptPathOrSource, ec)) {
        readTextFile(scriptPathOrSource, content);
    } else {
        std::string resolved = resolveProceduralScriptPath(scriptPathOrSource);
        if (!resolved.empty() && std::filesystem::exists(resolved, ec)) {
            readTextFile(resolved, content);
        }
    }

    if (hasCanvasBackground(content)) {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->customThemeLoaded = true;
        impl_->isCanvasTheme = true;
        impl_->canvasThemeSource = std::move(content);
        impl_->customTexture = PbrTextureData{};
        if (impl_->activeCustomThemeDef.options.empty()) {
            std::string pId, pName, pOptLbl;
            float pRough = 0.85f, pRelief = 1.6f;
            std::vector<ThemeOptionChoice> pOpts;
            if (Impl::parseThemeMetadata(impl_->canvasThemeSource, pId, pName, pRough, pRelief, pOptLbl, pOpts)) {
                impl_->activeCustomThemeDef.id = pId;
                impl_->activeCustomThemeDef.name = pName;
                impl_->activeCustomThemeDef.optionLabel = pOptLbl;
                impl_->activeCustomThemeDef.options = std::move(pOpts);
                impl_->activeCustomThemeDef.roughness = pRough;
                impl_->activeCustomThemeDef.relief = pRelief;
            }
        }
        impl_->invalidate();
        std::cout << "[SolEngine] Successfully loaded canvas background theme script\n";
        return true;
    }

    TableThemeDef customThemeDefCopy;
    {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        if (impl_->activeCustomThemeDef.options.empty()) {
            std::string pId, pName, pOptLbl;
            float pRough = 0.85f, pRelief = 1.6f;
            std::vector<ThemeOptionChoice> pOpts;
            if (Impl::parseThemeMetadata(content, pId, pName, pRough, pRelief, pOptLbl, pOpts)) {
                impl_->activeCustomThemeDef.id = pId;
                impl_->activeCustomThemeDef.name = pName;
                impl_->activeCustomThemeDef.optionLabel = pOptLbl;
                impl_->activeCustomThemeDef.options = std::move(pOpts);
                impl_->activeCustomThemeDef.roughness = pRough;
                impl_->activeCustomThemeDef.relief = pRelief;
            }
        }
        customThemeDefCopy = impl_->activeCustomThemeDef;
    }

    const ThemeOptionChoice* initOpt = getActiveOption(customThemeDefCopy);
    ProceduralBakeOptions pbrOpts = options;
    pbrOpts.width = 512;
    pbrOpts.height = 512;
    if (initOpt) {
        pbrOpts.optionId = initOpt->id;
        pbrOpts.u[0] = initOpt->u[0];
        pbrOpts.u[1] = initOpt->u[1];
        pbrOpts.u[2] = initOpt->u[2];
        pbrOpts.u[3] = initOpt->u[3];
    }

    ProceduralPbrMaps maps;
    if (!bakeProceduralPbrBundle(content, maps, pbrOpts)) {
        std::cerr << "[SolEngine] Failed to synthesize procedural theme: " << maps.errorMessage << "\n";
        return false;
    }

    PbrTextureData customTex;
    customTex.width = maps.width;
    customTex.height = maps.height;
    customTex.color = std::move(maps.colorRgb);
    customTex.normal = std::move(maps.normalRgb);
    customTex.orm = std::move(maps.orm);
    customTex.loaded = true;

    const float normStr = (customThemeDefCopy.relief <= 0.05f) ? 0.0f : 1.35f;
    PbrMaterialDef customDef{
        "ProceduralTheme", "procedural",
        0.0f, normStr, 0.25f, 0.22f, 0.85f,
        1.0f, 1.0f, 1.0f
    };

    {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->customThemeLoaded = true;
        impl_->isCanvasTheme = false;
        impl_->canvasThemeSource = std::move(content);
        impl_->customTexture = std::move(customTex);
        impl_->customDef = customDef;
        impl_->activeRoughness = impl_->activeCustomThemeDef.roughness;
        impl_->activeRelief = impl_->activeCustomThemeDef.relief;
        impl_->invalidate();
    }
    std::cout << "[SolEngine] Successfully loaded procedural theme ("
              << impl_->customTexture.width << "x" << impl_->customTexture.height << ")\n";
    return true;
}

bool ProceduralBackgroundSystem::loadCustomEatsTheme(const std::string& eatsFilePath) {
    if (!impl_) return false;
    std::string resolved = resolveProceduralScriptPath(eatsFilePath);
    if (resolved.empty()) resolved = resolveThemePath(eatsFilePath);
    if (resolved.empty()) resolved = eatsFilePath;

    {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->activeCustomThemeDef = TableThemeDef{};
        for (const auto& d : impl_->scannedThemes) {
            if (d.filePath == resolved || d.filePath == eatsFilePath || d.id == eatsFilePath) {
                impl_->activeCustomThemeDef = d;
                break;
            }
        }
    }

    std::string lower = resolved;
    for (char& c : lower) c = static_cast<char>(std::tolower(c));
    if (lower.ends_with(".png") || lower.ends_with(".jpg") || lower.ends_with(".jpeg") || lower.ends_with(".webp")) {
        std::ifstream f(resolved, std::ios::binary);
        if (f.is_open()) {
            std::vector<uint8_t> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            return loadCustomThemeFromMemory(buf.data(), buf.size());
        }
    }

    if (isProceduralScript(resolved)) {
        return loadProceduralTheme(resolved);
    }

    PbrMaterialDef customDef{
        "CustomMaterial", "custom", 2.0f, 1.35f, 0.65f, 0.22f, 0.88f, 1.0f, 1.0f, 1.0f
    };
    PbrTextureData customTex;
    if (loadMaterialFromEats(resolved, customTex, customDef)) {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->customThemeLoaded = true;
        impl_->isCanvasTheme = false;
        impl_->canvasThemeSource.clear();
        impl_->customTexture = std::move(customTex);
        impl_->customDef = customDef;
        impl_->cachedTheme = static_cast<TableThemeId>(-1);
        impl_->cachedCustom = false;
        impl_->cachedW = 0;
        impl_->cachedH = 0;
        impl_->cachedBakedRgba.clear();
        return true;
    }
    return false;
}

void ProceduralBackgroundSystem::clearCustomEatsTheme() noexcept {
    if (impl_) {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->activeCustomThemeDef = TableThemeDef{};
        impl_->customThemeLoaded = false;
        impl_->isCanvasTheme = false;
        impl_->canvasThemeSource.clear();
        impl_->customTexture = PbrTextureData{};
        impl_->invalidate();
    }
}

bool ProceduralBackgroundSystem::hasCustomEatsTheme() const noexcept {
    if (!impl_) return false;
    std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
    return impl_->customThemeLoaded;
}

void ProceduralBackgroundSystem::renderBackground(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::string& themeSlug,
    const eatsbits::ui::LightSource2D& light,
    [[maybe_unused]] uint32_t seed
) {
    if (w <= 0.0f || h <= 0.0f) return;

    auto renderPastelFallback = [&]() {
        float baseR = 0.83f, baseG = 0.77f, baseB = 0.69f;
        if (impl_) {
            std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
            const TableThemeDef* pastelDef = getThemeDef(0);
            if (pastelDef) {
                if (const ThemeOptionChoice* opt = getActiveOption(*pastelDef)) {
                    baseR = opt->u[0];
                    baseG = opt->u[1];
                    baseB = opt->u[2];
                }
            }
        }
        r.setTableSurfaceMaterial(0.95f, 0.0f);
        r.drawRect(x, y, w, h, baseR, baseG, baseB, 1.0f);
        r.drawRectVignette(x, y, w, h, 0.0f, 0.15f, baseR * 0.80f, baseG * 0.79f, baseB * 0.76f);
    };

    if (themeSlug == "pastel" || themeSlug == "pastel_tan") {
        renderPastelFallback();
        return;
    }

    if (impl_ && impl_->pbrEnabled && r.supportsGpuBgBake()) {
        if (impl_->bgTextureDirty.exchange(false, std::memory_order_acq_rel)) {
            r.invalidateBgTexture();
            impl_->cachedGpuBaked = false;
        }

        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        const float maxDim = std::max(w, h);
        const float bakeScale = (maxDim > 2048.0f) ? (2048.0f / maxDim) : 1.0f;
        const int bakeW = std::clamp(static_cast<int>(std::lround(w * bakeScale)), 1, 2048);
        const int bakeH = std::clamp(static_cast<int>(std::lround(h * bakeScale)), 1, 2048);

        // Fast-path steady-state GPU cache hit: 0 CPU work, 1 accumulated quad (static themes only)
        if (!impl_->customThemeLoaded &&
            !impl_->cachedCustom &&
            impl_->cachedGpuBaked &&
            !impl_->cachedAnimated &&
            !themeSlug.empty() &&
            impl_->cachedSlug == themeSlug &&
            impl_->cachedTint == impl_->currentTint &&
            impl_->cachedOption == impl_->currentOption &&
            impl_->cachedW == bakeW &&
            impl_->cachedH == bakeH) {
            r.setTableSurfaceMaterial(impl_->activeRoughness, impl_->activeRelief);
            r.drawBakedBg(x, y, w, h, static_cast<uint32_t>(impl_->cachedW), static_cast<uint32_t>(impl_->cachedH), 1.0f);
            return;
        }

        const TableThemeDef* themeDef = nullptr;
        if (impl_->customThemeLoaded && !impl_->activeCustomThemeDef.id.empty()) {
            themeDef = &impl_->activeCustomThemeDef;
        } else if (!themeSlug.empty()) {
            size_t idx = findThemeIndex(themeSlug);
            themeDef = getThemeDef(idx);
        }

        if (!themeDef || themeDef->id == "pastel" || themeDef->id == "pastel_tan") {
            renderPastelFallback();
            return;
        }

        const ThemeOptionChoice* optChoice = getActiveOption(*themeDef);
        float u0 = 0.0f, u1 = 0.0f, u2 = 0.0f, u3 = 0.0f;
        if (optChoice) {
            u0 = optChoice->u[0];
            u1 = optChoice->u[1];
            u2 = optChoice->u[2];
            u3 = optChoice->u[3];
        } else if (impl_->currentTint != TableTintPreset::Auto) {
            if (const auto* tintInfo = getTableTintInfo(impl_->currentTint)) {
                u0 = tintInfo->r;
                u1 = tintInfo->g;
                u2 = tintInfo->b;
                u3 = 1.0f;
            }
        }

        // 1. Built-in instant GPU fast-path themes (checkerboard, scanline_felt, matte_grain)
        if (const char* builtinWgsl = getBuiltinGpuThemeWgsl(themeDef->id)) {
            impl_->activeRoughness = themeDef->roughness;
            impl_->activeRelief = themeDef->relief;
            if (r.bakeBgShader(builtinWgsl, static_cast<uint32_t>(bakeW), static_cast<uint32_t>(bakeH),
                               u0, u1, u2, u3, u0, u1, u2, static_cast<float>(seed),
                               impl_->activeRoughness, impl_->activeRelief)) {
                impl_->cachedCustom = false;
                impl_->cachedGpuBaked = true;
                impl_->cachedSlug = themeDef->id;
                impl_->cachedTint = impl_->currentTint;
                impl_->cachedOption = impl_->currentOption;
                impl_->cachedW = bakeW;
                impl_->cachedH = bakeH;
                r.setTableSurfaceMaterial(impl_->activeRoughness, impl_->activeRelief);
                r.drawBakedBg(x, y, w, h, static_cast<uint32_t>(bakeW), static_cast<uint32_t>(bakeH), 1.0f);
                return;
            }
            renderPastelFallback();
            return;
        }

        // 2. GPU-transpiled .eats shader themes (custom or scanned from themes/)
        const std::string* srcPtr = nullptr;
        if (impl_->customThemeLoaded && !impl_->canvasThemeSource.empty()) {
            srcPtr = &impl_->canvasThemeSource;
        } else {
            auto itSrc = impl_->themeSources.find(themeDef->id);
            if (itSrc == impl_->themeSources.end() && !themeDef->filePath.empty()) {
                std::string content;
                if (readTextFile(themeDef->filePath, content)) {
                    impl_->themeSources[themeDef->id] = std::move(content);
                    itSrc = impl_->themeSources.find(themeDef->id);
                }
            }
            if (itSrc != impl_->themeSources.end() && !itSrc->second.empty()) {
                srcPtr = &itSrc->second;
            }
        }

        if (srcPtr) {
            const bool isCustom = impl_->customThemeLoaded;
            const bool staticCacheHit = (impl_->cachedGpuBaked &&
                                         !impl_->cachedAnimated &&
                                         impl_->cachedCustom == isCustom &&
                                         impl_->cachedSlug == themeDef->id &&
                                         impl_->cachedTint == impl_->currentTint &&
                                         impl_->cachedOption == impl_->currentOption &&
                                         impl_->cachedW == bakeW &&
                                         impl_->cachedH == bakeH);
            if (!staticCacheHit) {
                float rough = themeDef->roughness;
                float rel = themeDef->relief;
                float baseR = 0.10f, baseG = 0.14f, baseB = 0.12f;
                bool isAnimated = false;
                const std::string wgslKey = themeDef->id + "|" + impl_->currentOption;
                std::string wgsl;
                auto itWgsl = impl_->cachedWgslByKey.find(wgslKey);
                if (itWgsl != impl_->cachedWgslByKey.end()) {
                    wgsl = itWgsl->second.wgsl;
                    isAnimated = itWgsl->second.animated;
                    rough = itWgsl->second.roughness;
                    rel = itWgsl->second.relief;
                    baseR = itWgsl->second.baseR;
                    baseG = itWgsl->second.baseG;
                    baseB = itWgsl->second.baseB;
                } else {
                    std::string err;
                    if (resolveEatsGpuShader(*srcPtr, optChoice, impl_->currentTint,
                                             wgsl, rough, rel, baseR, baseG, baseB, &isAnimated, &err)) {
                        impl_->cachedWgslByKey[wgslKey] = Impl::CachedBgWgslEntry{
                            wgsl, isAnimated, rough, rel, baseR, baseG, baseB
                        };
                    } else {
                        std::cerr << "[SolEngine] GPU background transpile failed for '" << themeDef->id << "': " << err << "\n";
                    }
                }
                if (!wgsl.empty() &&
                    r.bakeBgShader(wgsl, static_cast<uint32_t>(bakeW), static_cast<uint32_t>(bakeH),
                                   u0, u1, u2, u3, baseR, baseG, baseB, static_cast<float>(seed),
                                   rough, rel)) {
                    impl_->activeRoughness = rough;
                    impl_->activeRelief = rel;
                    impl_->cachedCustom = isCustom;
                    impl_->cachedGpuBaked = true;
                    impl_->cachedAnimated = isAnimated;
                    impl_->cachedSlug = themeDef->id;
                    impl_->cachedTint = impl_->currentTint;
                    impl_->cachedOption = impl_->currentOption;
                    impl_->cachedW = bakeW;
                    impl_->cachedH = bakeH;
                }
            }

            if (impl_->cachedGpuBaked && impl_->cachedW > 0 && impl_->cachedH > 0) {
                r.setTableSurfaceMaterial(impl_->activeRoughness, impl_->activeRelief);
                r.drawBakedBg(x, y, w, h, static_cast<uint32_t>(impl_->cachedW), static_cast<uint32_t>(impl_->cachedH), 1.0f);
                return;
            }
        }
    }

    renderPastelFallback();
}

void ProceduralBackgroundSystem::renderBackground(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    TableThemeId theme,
    const eatsbits::ui::LightSource2D& light,
    uint32_t seed
) {
    if (theme == TableThemeId::PastelTan) {
        renderBackground(r, x, y, w, h, "pastel", light, seed);
        return;
    }
    size_t idx = findThemeIndex("", theme);
    const auto* def = getThemeDef(idx);
    if (def && !def->id.empty()) {
        renderBackground(r, x, y, w, h, def->id, light, seed);
        return;
    }
    renderBackground(r, x, y, w, h, "pastel", light, seed);
}

float ProceduralBackgroundSystem::activeRoughness() const noexcept {
    return impl_ ? impl_->activeRoughness : 0.85f;
}

float ProceduralBackgroundSystem::activeRelief() const noexcept {
    return impl_ ? impl_->activeRelief : 1.6f;
}

void ProceduralBackgroundSystem::setActiveMaterial(float roughness, float relief) noexcept {
    if (impl_) {
        impl_->activeRoughness = std::clamp(roughness, 0.04f, 1.0f);
        impl_->activeRelief = std::max(0.0f, relief);
    }
}

bool ProceduralBackgroundSystem::renderThemeToRgba(
    const std::string& themeId,
    const std::string& optionId,
    int width,
    int height,
    std::vector<uint8_t>& outRgba
) {
    if (!impl_ || width <= 0 || height <= 0) return false;

    std::string scriptSrc;
    TableThemeDef defCopy;
    ThemeOptionChoice optCopy;
    bool hasOpt = false;
    bool foundDef = false;

    {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        if (!impl_->themesScanned) {
            scanThemesFolder("themes");
        }
        size_t idx = findThemeIndex(themeId, TableThemeId::Count);
        const TableThemeDef* def = getThemeDef(idx);
        if (!def && !impl_->scannedThemes.empty()) {
            def = &impl_->scannedThemes.front();
        }
        if (def) {
            defCopy = *def;
            foundDef = true;
            if (!def->options.empty()) {
                const ThemeOptionChoice* chosen = &def->options.front();
                if (!optionId.empty()) {
                    for (const auto& o : def->options) {
                        if (o.id == optionId) {
                            chosen = &o;
                            break;
                        }
                    }
                }
                optCopy = *chosen;
                hasOpt = true;
            }
            auto it = impl_->themeSources.find(def->id);
            if (it != impl_->themeSources.end() && !it->second.empty()) {
                scriptSrc = it->second;
            }
        }
    }

    if (!foundDef) return false;

    if (scriptSrc.empty() && !defCopy.filePath.empty()) {
        std::ifstream ifs(defCopy.filePath, std::ios::in | std::ios::binary);
        if (ifs.is_open()) {
            std::ostringstream ss;
            ss << ifs.rdbuf();
            scriptSrc = ss.str();
        }
    }

    if (!scriptSrc.empty() && hasCanvasBackground(scriptSrc)) {
        eatsbits::ui::LightSource2D studioLight;
        studioLight.x = static_cast<float>(width) * 0.25f;
        studioLight.y = static_cast<float>(height) * 0.20f;
        studioLight.z = static_cast<float>(std::max(width, height)) * 1.15f;
        studioLight.intensity = 1.0f;

        int outW = 0;
        int outH = 0;
        if (bakeCanvasSurface(
                scriptSrc,
                0.0f, 0.0f,
                static_cast<float>(width),
                static_cast<float>(height),
                studioLight,
                outRgba,
                outW,
                outH,
                hasOpt ? &optCopy : nullptr,
                TableTintPreset::Auto,
                nullptr,
                nullptr) &&
            outW == width && outH == height &&
            outRgba.size() == static_cast<size_t>(width) * static_cast<size_t>(height) * 4) {
            return true;
        }
    }

    // Fallback for built-in solid/pastel themes (e.g., "pastel") with no .eats script
    float br = 0.22f, bg = 0.27f, bb = 0.35f;
    if (hasOpt && (optCopy.u[0] + optCopy.u[1] + optCopy.u[2] > 0.01f)) {
        br = optCopy.u[0];
        bg = optCopy.u[1];
        bb = optCopy.u[2];
    } else if (defCopy.id == "pastel" || defCopy.id == "pastel_tan") {
        br = 0.78f; bg = 0.73f; bb = 0.64f;
    }

    outRgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    for (int y = 0; y < height; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(height);
        for (int x = 0; x < width; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(width);
            const float dx = (u - 0.5f) * 1.25f;
            const float dy = (v - 0.5f) * 1.25f;
            const float dist = std::sqrt(dx * dx + dy * dy);
            const float vig = 1.0f - std::clamp((dist - 0.35f) / 0.85f, 0.0f, 1.0f) * 0.22f;
            const float grain = (static_cast<float>(((x * 73856093u) ^ (y * 19349663u)) & 0xFFu) / 255.0f - 0.5f) * 0.025f;
            const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
            outRgba[idx + 0] = static_cast<uint8_t>(std::clamp((br * vig + grain) * 255.0f, 0.0f, 255.0f));
            outRgba[idx + 1] = static_cast<uint8_t>(std::clamp((bg * vig + grain) * 255.0f, 0.0f, 255.0f));
            outRgba[idx + 2] = static_cast<uint8_t>(std::clamp((bb * vig + grain) * 255.0f, 0.0f, 255.0f));
            outRgba[idx + 3] = 255u;
        }
    }
    return true;
}

bool ProceduralBackgroundSystem::resolveThemeGpuShader(
    const std::string& themeId,
    const std::string& optionId,
    std::string& outWgsl,
    std::array<float, 4>& outUniforms,
    std::array<float, 3>& outBaseRgb,
    bool* outAnimated
) {
    outWgsl.clear();
    outUniforms = {0.0f, 0.0f, 0.0f, 0.0f};
    outBaseRgb = {0.10f, 0.14f, 0.12f};
    if (outAnimated) *outAnimated = false;
    if (!impl_) return false;

    std::string scriptSrc;
    TableThemeDef defCopy;
    ThemeOptionChoice optCopy;
    bool hasOpt = false;
    bool foundDef = false;

    {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        if (!impl_->themesScanned) {
            scanThemesFolder("themes");
        }
        size_t idx = findThemeIndex(themeId, TableThemeId::Count);
        const TableThemeDef* def = getThemeDef(idx);
        if (!def && !impl_->scannedThemes.empty()) {
            def = &impl_->scannedThemes.front();
        }
        if (def) {
            defCopy = *def;
            foundDef = true;
            if (!def->options.empty()) {
                const ThemeOptionChoice* chosen = &def->options.front();
                if (!optionId.empty()) {
                    for (const auto& o : def->options) {
                        if (o.id == optionId) {
                            chosen = &o;
                            break;
                        }
                    }
                }
                optCopy = *chosen;
                hasOpt = true;
            }
            auto it = impl_->themeSources.find(def->id);
            if (it != impl_->themeSources.end() && !it->second.empty()) {
                scriptSrc = it->second;
            }
        }
    }

    if (!foundDef) return false;

    if (hasOpt) {
        outUniforms = {optCopy.u[0], optCopy.u[1], optCopy.u[2], optCopy.u[3]};
    }

    if (const char* builtinWgsl = getBuiltinGpuThemeWgsl(defCopy.id)) {
        outWgsl = builtinWgsl;
        return true;
    }

    if (scriptSrc.empty() && !defCopy.filePath.empty()) {
        std::ifstream ifs(defCopy.filePath, std::ios::in | std::ios::binary);
        if (ifs.is_open()) {
            std::ostringstream ss;
            ss << ifs.rdbuf();
            scriptSrc = ss.str();
        }
    }
    if (scriptSrc.empty()) return false;

    const std::string wgslKey = defCopy.id + "|" + (hasOpt ? optCopy.id : std::string{});
    {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        auto it = impl_->cachedWgslByKey.find(wgslKey);
        if (it != impl_->cachedWgslByKey.end() && !it->second.wgsl.empty()) {
            outWgsl = it->second.wgsl;
            outBaseRgb = {it->second.baseR, it->second.baseG, it->second.baseB};
            if (outAnimated) *outAnimated = it->second.animated;
            return true;
        }
    }

    float rough = defCopy.roughness;
    float relief = defCopy.relief;
    float baseR = 0.10f, baseG = 0.14f, baseB = 0.12f;
    bool animated = false;
    if (!resolveEatsGpuShader(
            scriptSrc,
            hasOpt ? &optCopy : nullptr,
            TableTintPreset::Auto,
            outWgsl,
            rough,
            relief,
            baseR,
            baseG,
            baseB,
            &animated,
            nullptr) ||
        outWgsl.empty()) {
        return false;
    }

    outBaseRgb = {baseR, baseG, baseB};
    if (outAnimated) *outAnimated = animated;
    {
        std::lock_guard<std::recursive_mutex> lock(impl_->cacheMutex);
        impl_->cachedWgslByKey[wgslKey] = Impl::CachedBgWgslEntry{
            outWgsl, animated, rough, relief, baseR, baseG, baseB
        };
    }
    return true;
}

} // namespace solengine
