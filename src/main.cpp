#include "solengine/solitaire_board.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/table_renderer.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/procedural_background.hpp"
#include "solengine/proctex_api.hpp"
#include "solengine/settings_manager.hpp"
#include "solengine/setting_registry.hpp"
#include "solengine/i18n.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/solitaire_solver.hpp"
#include "solengine/auto_play_controller.hpp"
#include "eatstextures/png_io.hpp"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <memory>
#include <unordered_set>
#ifdef _WIN32
#include <windows.h>
#include <cstdio>
#endif

int main(int argc, char** argv) {
    solengine::SettingsManager::instance().load();
    const auto& loadedSettings = solengine::SettingsManager::instance().settings();
    solengine::I18n::instance().initialize(loadedSettings.language, "locales");

    uint32_t seed = loadedSettings.lastSeed;
    bool seedExplicitlySet = false;
    uint32_t width = 1280u;
    uint32_t height = 720u;
    std::string outputPngPath;
    solengine::GameVariant variant = loadedSettings.variant;
    solengine::TableThemeId theme = loadedSettings.tableTheme;
    int effectiveAa = loadedSettings.aaMode;
    bool aaExplicitlySet = false;
    float cardDeviation = loadedSettings.cardDeviation;
    std::string bakeScript;
    std::string exportPbrPrefix;
    std::string gameSlug;
    bool startScreensaver = false;
    bool dumpMoves = false;
    std::string dumpMovesPath;
    solengine::DirectorOptions directorOpts;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--game" && i + 1 < argc) {
            gameSlug = argv[++i];
            directorOpts.skipSessionRestore = true;
        } else if (arg == "--director" && i + 1 < argc) {
            directorOpts.timelinePath = argv[++i];
            directorOpts.skipSessionRestore = true;
        } else if (arg == "--hide-hud") {
            directorOpts.hideHud = true;
        } else if (arg == "--director-exit") {
            directorOpts.autoExit = true;
        } else if (arg == "--export-video" && i + 1 < argc) {
            directorOpts.exportVideoDir = argv[++i];
            directorOpts.hideHud = true;
            directorOpts.autoExit = true;
            directorOpts.skipSessionRestore = true;
        } else if (arg == "--export-thumb" && i + 1 < argc) {
            directorOpts.exportThumbPngPath = argv[++i];
            directorOpts.hideHud = true;
            directorOpts.autoExit = true;
            directorOpts.skipSessionRestore = true;
        } else if (arg == "--preset" && i + 1 < argc) {
            directorOpts.presetOverride = argv[++i];
        } else if (arg == "--fps" && i + 1 < argc) {
            directorOpts.exportFps = std::clamp<uint32_t>(static_cast<uint32_t>(std::stoul(argv[++i])), 15u, 120u);
        } else if (arg == "--ffmpeg-bin" && i + 1 < argc) {
            directorOpts.ffmpegBin = argv[++i];
        } else if ((arg == "--video-encoder" || arg == "--encoder") && i + 1 < argc) {
            directorOpts.videoEncoder = argv[++i];
        } else if (arg == "--record-moves" && i + 1 < argc) {
            directorOpts.recordMovesPath = argv[++i];
            directorOpts.skipSessionRestore = true;
        } else if (arg == "--dump-moves") {
            dumpMoves = true;
            directorOpts.skipSessionRestore = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                dumpMovesPath = argv[++i];
            }
        } else if (arg == "--seed" && i + 1 < argc) {
            seed = static_cast<uint32_t>(std::stoul(argv[++i]));
            seedExplicitlySet = true;
            directorOpts.skipSessionRestore = true;
        } else if (arg == "--width" && i + 1 < argc) {
            width = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--height" && i + 1 < argc) {
            height = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if ((arg == "--aa" || arg == "--msaa") && i + 1 < argc) {
            effectiveAa = (std::stoi(argv[++i]) >= 4) ? 4 : 1;
            aaExplicitlySet = true;
            solengine::SettingsManager::instance().settings().aaMode = effectiveAa;
        } else if (arg == "--freecell") {
            variant = solengine::GameVariant::FreeCell;
        } else if (arg == "--spider" || arg == "--spider-4") {
            variant = solengine::GameVariant::Spider4Suits;
        } else if (arg == "--spider-1") {
            variant = solengine::GameVariant::Spider1Suit;
        } else if (arg == "--spider-2") {
            variant = solengine::GameVariant::Spider2Suits;
        } else if (arg == "--spider-3") {
            variant = solengine::GameVariant::Spider3Suits;
        } else if (arg == "--golf") {
            variant = solengine::GameVariant::Golf;
        } else if (arg == "--theme" && i + 1 < argc) {
            std::string tName = argv[++i];
            std::string lowerT;
            for (char c : tName) lowerT += static_cast<char>(std::tolower(c));
            if (lowerT == "tan" || lowerT == "pasteltan" || lowerT == "pastel" || lowerT == "brown") {
                theme = solengine::TableThemeId::PastelTan;
            } else if (lowerT == "emerald" || lowerT == "lawn" || lowerT == "linen" || lowerT == "green") {
                theme = solengine::TableThemeId::EmeraldLawn;
            } else if (lowerT == "tweed" || lowerT == "hopsack") {
                theme = solengine::TableThemeId::HopsackTweed;
            } else if (lowerT == "denim" || lowerT == "chambray" || lowerT == "blue") {
                theme = solengine::TableThemeId::DenimChambray;
            } else if (lowerT == "jersey" || lowerT == "knit" || lowerT == "striped") {
                theme = solengine::TableThemeId::StripedJersey;
            } else if (lowerT == "sanctum" || lowerT == "onyx" || lowerT == "obsidian") {
                theme = solengine::TableThemeId::SunkenSanctum;
            } else if (lowerT == "shores" || lowerT == "perilous" || lowerT == "ground" || lowerT == "moss") {
                theme = solengine::TableThemeId::PerilousShores;
            } else if (lowerT == "cowhide" || lowerT == "pebbled") {
                theme = solengine::TableThemeId::PebbledCowhide;
            } else if (lowerT == "leather" || lowerT == "nubuck" || lowerT == "distressed") {
                theme = solengine::TableThemeId::LeatherNubuck;
            } else if (lowerT == "paintedwood" || lowerT == "wood" || lowerT == "barnwood") {
                theme = solengine::TableThemeId::PaintedWood;
            } else if (lowerT == "dungeon" || lowerT == "brick" || lowerT == "pixeldungeon") {
                theme = solengine::TableThemeId::PixelDungeon;
            } else if (lowerT == "water" || lowerT == "ocean" || lowerT == "pixelwater") {
                theme = solengine::TableThemeId::PixelWater;
            } else if (!lowerT.empty() && std::isdigit(lowerT[0])) {
                int tIdx = std::clamp(std::stoi(lowerT), 0, static_cast<int>(solengine::TableThemeId::Count) - 1);
                theme = static_cast<solengine::TableThemeId>(tIdx);
            }
        } else if ((arg == "--option" || arg == "--theme-option") && i + 1 < argc) {
            std::string optArg = argv[++i];
            solengine::ProceduralBackgroundSystem::instance().setThemeOption(optArg);
            solengine::SettingsManager::instance().settings().tableThemeOption = optArg;
        } else if ((arg == "--tint" || arg == "--table-tint") && i + 1 < argc) {
            std::string tintArg = argv[++i];
            solengine::TableTintPreset tp = solengine::parseTableTint(tintArg);
            solengine::ProceduralBackgroundSystem::instance().setTableTint(tp);
            solengine::SettingsManager::instance().settings().tableTint = tp;
        } else if (arg == "--no-pbr") {
            solengine::ProceduralBackgroundSystem::instance().setPbrTexturesEnabled(false);
        } else if (arg == "--pbr") {
            solengine::ProceduralBackgroundSystem::instance().setPbrTexturesEnabled(true);
        } else if ((arg == "--bake-texture" || arg == "--bake-proctex" || arg == "--bake") && i + 1 < argc) {
            bakeScript = argv[++i];
        } else if ((arg == "--export-pbr" || arg == "--pbr-export") && i + 1 < argc) {
            exportPbrPrefix = argv[++i];
        } else if ((arg == "--deviation" || arg == "--skew" || arg == "--jitter") && i + 1 < argc) {
            cardDeviation = std::clamp(std::stof(argv[++i]), 0.0f, 1.0f);
        } else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            outputPngPath = argv[++i];
        } else if (arg == "--screensaver") {
            startScreensaver = true;
        } else if (arg == "--low-power" || arg == "--gpu-low-power" || arg == "--gpu=integrated") {
            solengine::SettingsManager::instance().settings().preferLowPowerGpu = true;
        } else if (arg == "--high-performance" || arg == "--gpu-high-performance" || arg == "--gpu=discrete") {
            solengine::SettingsManager::instance().settings().preferLowPowerGpu = false;
        } else if (arg == "--set" && i + 1 < argc) {
            const std::string kv = argv[++i];
            const size_t eq = kv.find('=');
            if (eq != std::string::npos && eq > 0) {
                const std::string k = kv.substr(0, eq);
                const std::string v = kv.substr(eq + 1);
                if (!solengine::SettingRegistry::instance().setFromString(k, v, solengine::SettingsManager::instance().settings())) {
                    std::cerr << "[SolEngine] Warning: Unknown or invalid --set '" << kv << "'\n";
                }
            } else {
                std::cerr << "[SolEngine] Warning: Expected --set key=value, got '" << kv << "'\n";
            }
        } else if (arg == "--list-settings") {
            const auto& reg = solengine::SettingRegistry::instance();
            const auto& cur = solengine::SettingsManager::instance().settings();
            for (const auto& d : reg.descriptors()) {
                std::cout << d.key << " (" << solengine::SettingRegistry::typeName(d.type) << ") = "
                          << reg.getDisplayValue(d.key, cur) << "\n";
            }
            return 0;
        }
    }

    // 0. Check for Headless Procedural Texture Baking CLI Command
    if (!bakeScript.empty()) {
        solengine::ProceduralBakeOptions opts;
        opts.width = width;
        opts.height = height;
        opts.seed = seed;
        opts.overrideDimensions = true;
        opts.overrideSeed = true;

        if (!exportPbrPrefix.empty()) {
            std::cout << "[SolEngine] Baking procedural PBR bundle: " << bakeScript << " ("
                      << opts.width << "x" << opts.height << ") -> " << exportPbrPrefix << "_*.png ...\n";
            if (solengine::exportProceduralPbrToDisk(bakeScript, exportPbrPrefix, opts)) {
                std::cout << "[SolEngine] Successfully exported PBR maps to " << exportPbrPrefix << "_*.png\n";
                return 0;
            }
            std::cerr << "[SolEngine] Failed to export procedural PBR maps.\n";
            return 1;
        } else {
            std::string outPath = !outputPngPath.empty() ? outputPngPath : "baked_texture.png";
            std::cout << "[SolEngine] Baking procedural texture: " << bakeScript << " ("
                      << opts.width << "x" << opts.height << ") -> " << outPath << " ...\n";
            std::vector<uint8_t> rgba;
            uint32_t outW = 0, outH = 0;
            if (solengine::bakeProceduralTexture(bakeScript, rgba, outW, outH, opts)) {
                if (eatstextures::writePngRGBA(outPath, outW, outH, rgba.data())) {
                    std::cout << "[SolEngine] Successfully wrote " << outPath << " (" << outW << "x" << outH << ")\n";
                    return 0;
                }
            }
            std::cerr << "[SolEngine] Failed to bake procedural texture.\n";
            return 1;
        }
    }

    auto board = std::make_unique<solengine::SolitaireBoard>();
    board->setTableTheme(theme);
    board->setCardDeviation(cardDeviation);
    board->setLayoutMode(loadedSettings.layoutMode);
    board->setStockPosition(loadedSettings.stockPosition);
    if (!gameSlug.empty()) {
        auto& reg = solengine::GameRegistry::instance();
        reg.scanDirectory("games");
        const solengine::SolitaireGameDef* gdef = reg.findById(gameSlug);
        if (!gdef) gdef = reg.findByName(gameSlug);
        solengine::SolitaireGameDef loadedDef;
        if (!gdef && reg.loadGameFile(gameSlug, loadedDef)) {
            gdef = &loadedDef;
        }
        if (gdef) {
            uint32_t effectiveSeed = (!seedExplicitlySet && gdef->demoSeed > 0) ? gdef->demoSeed : seed;
            board->newDeal(effectiveSeed, *gdef);
        } else {
            std::cerr << "[SolEngine] Warning: Game '" << gameSlug << "' not found, using default variant.\n";
            board->newDeal(seed, variant);
        }
    } else if (!loadedSettings.lastGameId.empty()) {
        auto& reg = solengine::GameRegistry::instance();
        reg.initialize();
        if (const solengine::SolitaireGameDef* gdef = reg.findById(loadedSettings.lastGameId)) {
            board->newDeal(seed, *gdef);
        } else {
            board->newDeal(seed, variant);
        }
    } else {
        board->newDeal(seed, variant);
    }
    board->computeLayout(static_cast<float>(width), static_cast<float>(height));

    std::cout << "[SolEngine] Initialized Deal #" << board->seed()
              << " | Variant: " << solengine::SolitaireBoard::variantName(board->variant())
              << " | Theme: " << solengine::SolitaireBoard::themeName(board->tableTheme())
              << "\n";

    if (dumpMoves) {
        solengine::SolitaireSolver solver;
        auto res = solver.solve(*board, 120000, 3000.0f);
        std::ostringstream oss;
        oss << "[SolEngine] Initialized Deal #" << board->seed()
            << " | Variant: " << solengine::SolitaireBoard::variantName(board->variant())
            << " | Game: " << board->activeGameDef().id << "\n";
        oss << "[SolEngine] Solver " << (res.solved ? "SOLVED" : "PARTIAL")
            << " (" << res.moves.size() << " moves in " << res.solveTimeMs << " ms):\n";
        std::unordered_set<std::string> seenHints;
        for (size_t i = 0; i < res.moves.size(); ++i) {
            const auto& m = res.moves[i];
            std::string ruleHint = solengine::AutoPlayController::buildAutoRuleNote(*board, m);
            bool isNewHint = !ruleHint.empty() && seenHints.insert(ruleHint).second;
            oss << "  " << i << ": " << m.notation
                << " (pile " << static_cast<int>(m.fromPile)
                << "[" << static_cast<int>(m.cardIndex) << "]"
                << " -> " << static_cast<int>(m.toPile) << ")";
            if (isNewHint) {
                oss << "  [HINT: " << ruleHint << "]";
            }
            oss << "\n";

            if (m.action == solengine::SolverMove::Action::DrawStock) {
                board->drawFromStock();
            } else if (m.action == solengine::SolverMove::Action::PairPyramid) {
                board->executePyramidPair(m.fromPile, m.secondFromPile, m.toPile);
            } else if (m.action == solengine::SolverMove::Action::ClickCard) {
                board->smartMove(m.fromPile, m.cardIndex);
            } else if (m.action == solengine::SolverMove::Action::CardAction) {
                board->invokeCardAction(m.actionId);
            } else {
                board->executeMove(m.fromPile, m.cardIndex, m.toPile, true);
            }
        }
        const std::string dumpText = oss.str();
        std::string targetPath = !dumpMovesPath.empty() ? dumpMovesPath : outputPngPath;
        if (targetPath.empty()) {
            const std::string slug = !board->activeGameDef().id.empty()
                ? board->activeGameDef().id
                : (!gameSlug.empty() ? gameSlug : "game");
            targetPath = "tools/video_director/out/" + slug + "_seed" + std::to_string(board->seed()) + "_moves.txt";
        }
        std::error_code ec;
        std::filesystem::path outFsPath(targetPath);
        if (outFsPath.has_parent_path()) {
            std::filesystem::create_directories(outFsPath.parent_path(), ec);
        }
        std::ofstream outFile(targetPath, std::ios::binary);
        if (outFile) {
            outFile.write(dumpText.data(), static_cast<std::streamsize>(dumpText.size()));
            outFile.flush();
        }
#ifdef _WIN32
        if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) == FILE_TYPE_UNKNOWN) {
            if (AttachConsole(ATTACH_PARENT_PROCESS)) {
                std::freopen("CONOUT$", "w", stdout);
            }
        }
#endif
        std::cout << "[SolEngine] Wrote move dump -> " << targetPath << "\n" << std::flush;
        return 0;
    }

    if (!outputPngPath.empty()) {
        std::cout << "[SolEngine] Rendering procedural table snapshot (" << width << "x" << height
                  << ") -> " << outputPngPath << " ...\n";
        auto& cache = solengine::CardTextureCache::instance();
        cache.scanDecksFolder("decks");
        cache.setCornerStyle(loadedSettings.cardCorners);
        cache.setLowPolySeed(loadedSettings.lowPolySeed);
        size_t dIdx = cache.findDeckIndex(loadedSettings.deckSlug, loadedSettings.deckTheme);
        if (const auto* def = cache.getDeckDef(dIdx)) {
            cache.loadDeckByDef(*def);
        } else {
            cache.loadDeckTheme(loadedSettings.deckTheme);
        }
        cache.setCardStyle(loadedSettings.cardStyleId, loadedSettings.cardStyleOption);
        cache.applyConditioningAndSync(loadedSettings.cardWear, loadedSettings.cardStock, loadedSettings.cardColorMode);

        if (solengine::TableRenderer::renderToPng(*board, width, height, outputPngPath, effectiveAa)) {
            std::cout << "[SolEngine] Successfully wrote " << outputPngPath << "\n";
            return 0;
        }
        std::cerr << "[SolEngine] Failed to write PNG snapshot.\n";
        return 1;
    }

    if (!aaExplicitlySet && (!directorOpts.timelinePath.empty() || !directorOpts.exportVideoDir.empty() || !directorOpts.exportThumbPngPath.empty())) {
        // Always use 4x MSAA for director playback, 4K video export & thumbnail capture so vector hints and card edges are crisp
        effectiveAa = 4;
        solengine::SettingsManager::instance().settings().aaMode = 4;
    }

    auto foley = std::make_unique<solengine::AudioFoleyEngine>();
    foley->init(directorOpts.exportVideoDir.empty() && directorOpts.exportThumbPngPath.empty());
#if defined(__EMSCRIPTEN__)
    // Keep board and foley alive after main() returns to the browser event loop
    auto* rawBoard = board.release();
    auto* rawFoley = foley.release();
    return solengine::TableRenderer::runInteractiveWindow(*rawBoard, *rawFoley, width, height, effectiveAa, startScreensaver, directorOpts);
#else
    return solengine::TableRenderer::runInteractiveWindow(*board, *foley, width, height, effectiveAa, startScreensaver, directorOpts);
#endif
}
