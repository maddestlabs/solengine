#include "solengine/table_renderer.hpp"
#include "solengine/move_command_parser.hpp"
#include "solengine/deterministic_rng.hpp"
#include "solengine/auto_play_controller.hpp"
#include "solengine/dynamic_light.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/lowpoly_deck_generator.hpp"
#include "solengine/classic_deck_symbols.hpp"
#include "solengine/procedural_background.hpp"
#include "solengine/postfx_system.hpp"
#include "solengine/settings_manager.hpp"
#include "solengine/setting_registry.hpp"
#include "solengine/victory_anim_registry.hpp"
#include "solengine/victory_script_runtime.hpp"
#include "solengine/session_manager.hpp"
#include "solengine/card_layout_codec.hpp"
#include "solengine/campaign_store.hpp"
#include "solengine/stats_manager.hpp"
#include "solengine/ui/vector_icon_renderer.hpp"
#include "solengine/ui/settings_dialog.hpp"
#include "solengine/ui/seed_dialog.hpp"
#include "solengine/ui/stats_dialog.hpp"
#include "solengine/ui/gist_import_dialog.hpp"
#include "solengine/ui/loading_dialog.hpp"
#include "solengine/ui/live_demo_stage.hpp"
#include "solengine/ui/game_browser_dialog.hpp"
#include "solengine/ui/command_palette_dialog.hpp"
#include "solengine/ui/kinetic_scroller.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "solengine/ui/app_icon_data.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/platform_url.hpp"
#include "solengine/command_registry.hpp"
#include "solengine/eats_package_loader.hpp"
#include "solengine/gist_loader.hpp"
#include "solengine/json_parser.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"
#include "eatsbits/ui/blit_fonts.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/ui/base64.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <limits>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>
#include <random>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <wincodec.h>
#include <io.h>
#include <fcntl.h>
#if defined(_MSC_VER)
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "comdlg32.lib")
#endif
#endif

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/html5.h>
#include <GLFW/glfw3.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#else
#include <GLFW/glfw3.h>
#endif

namespace solengine {

namespace {

constexpr float kPi = 3.14159265359f;
constexpr float kHalfPi = 1.5707963267948966f;
using eatsbits::ui::Point2D;

enum HudButtonId : int {
    BtnNone       = -1,
    BtnNewDeal    = 0,
    BtnRestart    = 1,
    BtnVariant    = 2,
    BtnTheme      = 3,
    BtnDeck       = 4,
    BtnUndo       = 5,
    BtnRedo       = 6,
    BtnHint       = 7,
    BtnMenuToggle = 9,
    BtnMenuAnchor = 10,
    BtnCardWear   = 11,
    BtnCardStock  = 12,
    BtnCardCorners= 13,
    BtnSettings   = 14,
    BtnDeviation  = 15,
    BtnVariantPrev= 16,
    BtnVariantNext= 17,
    BtnRollSeed   = 18,
    BtnAutoPlay   = 19,
    // Transport controls
    BtnPlayRestart= 20,
    BtnStepBack   = 21,
    BtnPlayPause  = 22,
    BtnStepFwd    = 23,
    BtnSpeedToggle= 24,
    BtnTakeOver   = 25,
    BtnSolvableDeal=26,
    BtnSeedDialog = 28,
    BtnToolbarResize = 29,
    BtnHelp       = 30,
    BtnGameTitlePill = 31,
    BtnGuidedToggle = 32,
    BtnRewindBranch = 33,
    BtnAutoPlayFxToggle = 34,
    BtnAutoPlayFxMenu = 35,
    BtnJumpEnd = 36,
    BtnCopyMoves = 37,
    BtnCopyMovesMenu = 38,
    BtnStatsDialog = 39
};

struct StatCardButtonHit {
    float x{0.0f};
    float y{0.0f};
    float w{0.0f};
    float h{0.0f};
    std::string actionId;
};

struct StatHudHitState {
    float mouseX{-1000.0f};
    float mouseY{-1000.0f};
    std::vector<std::array<float, 4>> toggleRects;
    std::vector<StatCardButtonHit> buttonRects;
    float lastCardX{0.0f};
    float lastCardY{0.0f};
    float lastCardW{0.0f};
    float lastCardH{0.0f};
    bool hasLastCard{false};
};
static StatHudHitState s_statHudHit;
static float s_cardBadgeScale = 1.0f;

struct TransportUiTransient {
    bool copyFeedbackActive{false};
    bool scrubberHovered{false};
};
static TransportUiTransient s_transportUi;

struct HudButtonRect {
    int id;
    float x;
    float y;
    float w;
    float h;
    const char* label;
    const char* glyph{""};
    VectorIconId iconId{VectorIconId::None};
};

struct ClockworkBarLayout {
    float barX{0.0f};
    float barY{0.0f};
    float barW{0.0f};
    float barH{0.0f};
    bool isVertical{false};
    std::vector<HudButtonRect> buttons;
};

ClockworkBarLayout computeClockworkBarLayout(
    float width,
    float height,
    const SolitaireBoard& board,
    MenuAnchor anchor = MenuAnchor::BottomLeft,
    bool isVertical = false
) {
    const auto& s = SettingsManager::instance().settings();
    float orbSize = 38.0f;
    float orbGap = 5.0f;
    float padX = 8.0f;
    float padY = 6.0f;
    constexpr float margin = 14.0f;

    if (s.toolbarScale == ToolbarScale::Compact) {
        orbSize = 30.0f;
        orbGap = 4.0f;
        padX = 6.0f;
        padY = 5.0f;
    } else if (s.toolbarScale == ToolbarScale::Large) {
        orbSize = 46.0f;
        orbGap = 6.0f;
        padX = 10.0f;
        padY = 7.0f;
    }

    struct BtnDef {
        HudButtonId id;
        const char* label;
        const char* glyph;
    };
    std::vector<BtnDef> sDefs;
    sDefs.reserve(12);

    const uint32_t flags = s.toolbarItems;

    // Master orb always first
    if (flags & ToolbarItem_Settings) {
        sDefs.push_back({ BtnMenuToggle,   "[O] Settings / Drag",     "S" });
    }
    if (flags & ToolbarItem_Play) {
        sDefs.push_back({ BtnNewDeal,      "[N]ew Game (Hold for Options)", "▶" });
    }
    if (flags & ToolbarItem_Undo) {
        sDefs.push_back({ BtnUndo,         "[z]Undo (Hold / Right-Click: History)", "<" });
    }
    if (flags & ToolbarItem_Redo) {
        sDefs.push_back({ BtnRedo,         "[y]Redo (Hold / Right-Click: History)", ">" });
    }
    if (flags & ToolbarItem_AutoPlay) {
        sDefs.push_back({ BtnAutoPlay,     "[A]uto-Play",             ">>" });
    }
    if (flags & ToolbarItem_Restart) {
        sDefs.push_back({ BtnRestart,      "[R]estart",               "↺" });
    }
    if (flags & ToolbarItem_Solvable) {
        sDefs.push_back({ BtnSolvableDeal, "[Shift+N] Solvable Deal", "*" });
    }
    if (flags & ToolbarItem_Seed) {
        sDefs.push_back({ BtnSeedDialog,   "[#] Deal Seed",           "#" });
    }
    if (flags & ToolbarItem_GameSelect) {
        sDefs.push_back({ BtnVariant,      "[G]ame Library",           "G" });
    }
    // Always place Statistics (%) and Help (?) last before Scale/Configure
    sDefs.push_back({ BtnStatsDialog,      "[F2] Statistics & Graphs", "%" });
    sDefs.push_back({ BtnHelp,             "[?] Help & Rules",        "?" });
    if (flags & ToolbarItem_Resize) {
        sDefs.push_back({ BtnToolbarResize,"[Scale] Tap: Size / Hold: Config", "⤢" });
    }

    if (sDefs.empty()) {
        sDefs.push_back({ BtnMenuToggle, "[O] Settings / Drag", "S" });
    }

    const int kNumButtons = static_cast<int>(sDefs.size());

    ClockworkBarLayout layout;
    layout.isVertical = isVertical;

    if (!isVertical) {
        layout.barW = static_cast<float>(kNumButtons) * orbSize + static_cast<float>(kNumButtons - 1) * orbGap + 2.0f * padX;
        layout.barH = orbSize + 2.0f * padY;
    } else {
        layout.barW = orbSize + 2.0f * padX;
        layout.barH = static_cast<float>(kNumButtons) * orbSize + static_cast<float>(kNumButtons - 1) * orbGap + 2.0f * padY;
    }

    const float insetLeft = board.safeLeft() * 0.45f;
    const float insetRight = board.safeRight() * 0.45f;
    const float insetTop = board.safeTop() * 0.75f;
    const float insetBottom = board.safeBottom() * 0.55f;

    const float marginLeft = std::max(margin, insetLeft);
    const float marginRight = std::max(margin, insetRight);
    const float marginTop = std::max(margin, insetTop);
    const float marginBottom = std::max(margin, insetBottom);

    if (anchor == MenuAnchor::BottomLeft) {
        layout.barX = marginLeft;
        layout.barY = height - marginBottom - layout.barH;
    } else if (anchor == MenuAnchor::BottomRight) {
        layout.barX = width - marginRight - layout.barW;
        layout.barY = height - marginBottom - layout.barH;
    } else if (anchor == MenuAnchor::TopLeft) {
        layout.barX = marginLeft;
        layout.barY = marginTop;
    } else if (anchor == MenuAnchor::TopRight) {
        layout.barX = width - marginRight - layout.barW;
        layout.barY = marginTop;
    }

    // Ergonometric clearance: avoid overlapping bottom stock/waste piles if present
    const bool isKlondikeColumnLayout =
        (board.variant() == GameVariant::KlondikeDraw1 || board.variant() == GameVariant::KlondikeDraw3) &&
        (board.activeGameDef().layout.empty() || board.activeGameDef().layout == "columns");
    if (isKlondikeColumnLayout && !board.piles().empty()) {
        const auto& stockPile = board.piles()[0];
        if (stockPile.y > height * 0.5f) {
            const bool stockOnRight = (stockPile.x > width * 0.5f);
            const float stockLeft = stockPile.x;
            const float stockRight = stockPile.x + board.cardWidth();
            const bool overlapsHoriz = (layout.barX < stockRight + 8.0f) && (layout.barX + layout.barW > stockLeft - 8.0f);
            if (!isVertical && overlapsHoriz) {
                if (anchor == MenuAnchor::BottomRight && stockOnRight) {
                    layout.barY = std::max(6.0f + insetTop, stockPile.y - layout.barH - 8.0f);
                } else if (anchor == MenuAnchor::BottomLeft && !stockOnRight) {
                    layout.barY = std::max(6.0f + insetTop, stockPile.y - layout.barH - 8.0f);
                }
            }
        }
    }

    const float minBarX = std::max(4.0f, insetLeft);
    const float maxBarX = std::max(minBarX, width - layout.barW - std::max(4.0f, insetRight));
    const float minBarY = std::max(4.0f, insetTop);
    const float maxBarY = std::max(minBarY, height - layout.barH - std::max(4.0f, insetBottom));
    layout.barX = std::clamp(layout.barX, minBarX, maxBarX);
    layout.barY = std::clamp(layout.barY, minBarY, maxBarY);

    layout.buttons.reserve(kNumButtons);
    for (int i = 0; i < kNumButtons; ++i) {
        float btnX = 0.0f;
        float btnY = 0.0f;

        if (!isVertical) {
            btnY = layout.barY + padY;
            if (anchor == MenuAnchor::BottomLeft || anchor == MenuAnchor::TopLeft) {
                btnX = layout.barX + padX + static_cast<float>(i) * (orbSize + orbGap);
            } else {
                btnX = layout.barX + layout.barW - padX - orbSize - static_cast<float>(i) * (orbSize + orbGap);
            }
        } else {
            btnX = layout.barX + padX;
            if (anchor == MenuAnchor::TopLeft || anchor == MenuAnchor::TopRight) {
                btnY = layout.barY + padY + static_cast<float>(i) * (orbSize + orbGap);
            } else {
                btnY = layout.barY + layout.barH - padY - orbSize - static_cast<float>(i) * (orbSize + orbGap);
            }
        }

        layout.buttons.push_back(HudButtonRect{
            sDefs[i].id,
            btnX,
            btnY,
            orbSize,
            orbSize,
            sDefs[i].label,
            sDefs[i].glyph,
            VectorIconId::None
        });
    }

    // 1-tap Icon-Only Active Game Layout Badge anchored directly above (or below, for top anchors) the toolbar.
    // Same height as the other toolbar medallions (orbSize), edge-to-edge layout preview without inner border/padding.
    {
        float gapY = 5.0f;
        if (s.toolbarScale == ToolbarScale::Compact) {
            gapY = 4.0f;
        } else if (s.toolbarScale == ToolbarScale::Large) {
            gapY = 6.0f;
        }

        const float pillH = orbSize;
        const float pillW = isVertical ? orbSize : std::round(orbSize * 1.32f);

        const bool isRight = (anchor == MenuAnchor::BottomRight || anchor == MenuAnchor::TopRight);
        const bool isTop = (anchor == MenuAnchor::TopLeft || anchor == MenuAnchor::TopRight);

        float pillX = isRight ? (layout.barX + layout.barW - padX - pillW) : (layout.barX + padX);
        float pillY = isTop ? (layout.barY + layout.barH - padY + gapY) : (layout.barY + padY - gapY - pillH);

        const float minPillX = std::max(4.0f, insetLeft);
        const float maxPillX = std::max(minPillX, width - pillW - std::max(4.0f, insetRight));
        const float minPillY = std::max(4.0f, insetTop);
        const float maxPillY = std::max(minPillY, height - pillH - std::max(4.0f, insetBottom));
        pillX = std::clamp(pillX, minPillX, maxPillX);
        pillY = std::clamp(pillY, minPillY, maxPillY);

        layout.buttons.push_back(HudButtonRect{
            BtnGameTitlePill,
            pillX,
            pillY,
            pillW,
            pillH,
            "[G]ame Library",
            "",
            VectorIconId::None
        });
    }

    return layout;
}

std::vector<HudButtonRect> buildHudButtons(
    float width,
    float height,
    const SolitaireBoard& board,
    bool /*menuOpen*/ = false,
    MenuAnchor anchor = MenuAnchor::BottomLeft,
    bool isVertical = false
) {
    return computeClockworkBarLayout(width, height, board, anchor, isVertical).buttons;
}

std::vector<HudButtonRect> buildTransportButtons(
    float width,
    float height,
    const AutoPlayController& controller,
    float safeBottom = 0.0f
) {
    std::vector<HudButtonRect> btns;
    if (!controller.isActive()) {
        return btns;
    }

    constexpr float btnW = 38.0f;
    constexpr float btnH = 32.0f;
    constexpr float gap = 6.0f;

    auto makeBtn = [](HudButtonId id, float x, float y, float w, float h, const char* label, VectorIconId iconId) -> HudButtonRect {
        return HudButtonRect{id, x, y, w, h, label, "", iconId};
    };

    if (controller.isBranched()) {
        constexpr float rewindW = 148.0f;
        constexpr float exitW = 64.0f;
        const float totalW = rewindW + exitW + gap + 24.0f;
        const float barX = (width - totalW) * 0.5f;
        const float barY = height - 52.0f - safeBottom;
        float curX = barX + 12.0f;
        const float curY = barY + 5.0f;

        btns.push_back(makeBtn(BtnRewindBranch, curX, curY, rewindW, btnH, "REWIND TO LESSON", VectorIconId::None));
        curX += rewindW + gap;
        btns.push_back(makeBtn(BtnTakeOver, curX, curY, exitW, btnH, "EXIT", VectorIconId::None));
        return btns;
    }

    const bool isHistory = controller.isHistoryMode();
    const bool showGuidedBtn = controller.isReplayMode();
    const bool showJumpEnd = isHistory && controller.totalMoves() > 0;
    const bool showFxSplit = !isHistory;
    const bool showCopySplit = !controller.isLiveDemoMode() && controller.totalMoves() > 0;

    const float guidedW = showGuidedBtn ? 56.0f : 0.0f;
    const float jumpEndW = showJumpEnd ? btnW : 0.0f;
    constexpr float fxMainW = 36.0f;
    constexpr float fxMenuW = 16.0f;
    const float fxSplitW = showFxSplit ? (fxMainW + fxMenuW) : 0.0f;
    constexpr float copyMainW = 34.0f;
    constexpr float copyMenuW = 16.0f;
    const float copySplitW = showCopySplit ? (copyMainW + copyMenuW) : 0.0f;
    const float takeOverW = btnW;

    int groupCount = 6; // Restart, StepBack, PlayPause, StepFwd, Speed, Stop
    if (showJumpEnd) ++groupCount;
    if (showGuidedBtn) ++groupCount;
    if (showFxSplit) ++groupCount;
    if (showCopySplit) ++groupCount;

    const float totalW = 5.0f * btnW + jumpEndW + guidedW + fxSplitW + copySplitW + takeOverW
                       + static_cast<float>(groupCount - 1) * gap + 24.0f;
    const float barX = (width - totalW) * 0.5f;
    const float barY = height - 52.0f - safeBottom;

    float curX = barX + 12.0f;
    float curY = barY + 5.0f;

    // 1. Restart Deal / Jump to Start
    btns.push_back(makeBtn(BtnPlayRestart, curX, curY, btnW, btnH, "", VectorIconId::Restart));
    curX += btnW + gap;

    // 2. Step Backward (Rewind)
    btns.push_back(makeBtn(BtnStepBack, curX, curY, btnW, btnH, "", VectorIconId::StepBackward));
    curX += btnW + gap;

    // 3. Play / Pause
    VectorIconId playPauseIcon = controller.isPlaying() ? VectorIconId::Pause : VectorIconId::Play;
    btns.push_back(makeBtn(BtnPlayPause, curX, curY, btnW, btnH, "", playPauseIcon));
    curX += btnW + gap;

    // 4. Step Forward
    btns.push_back(makeBtn(BtnStepFwd, curX, curY, btnW, btnH, "", VectorIconId::StepForward));
    curX += btnW + gap;

    // 4b. Jump to End (Latest move in History mode)
    if (showJumpEnd) {
        btns.push_back(makeBtn(BtnJumpEnd, curX, curY, jumpEndW, btnH, "", VectorIconId::FastForward));
        curX += jumpEndW + gap;
    }

    // 5. Speed Toggle (1x, 2x, 4x)
    btns.push_back(makeBtn(BtnSpeedToggle, curX, curY, btnW, btnH, controller.speedLabel(), VectorIconId::None));
    curX += btnW + gap;

    // 5b. Guided / Watch Mode Toggle (for replays & tutorials)
    if (showGuidedBtn) {
        btns.push_back(makeBtn(BtnGuidedToggle, curX, curY, guidedW, btnH,
                               controller.isGuidedMode() ? "GUIDE" : "WATCH", VectorIconId::None));
        curX += guidedW + gap;
    }

    // 5c. Auto-Play FX Split Button (Master toggle + attached upward popover chevron)
    if (showFxSplit) {
        btns.push_back(makeBtn(BtnAutoPlayFxToggle, curX, curY, fxMainW, btnH, "FX", VectorIconId::None));
        curX += fxMainW;
        btns.push_back(makeBtn(BtnAutoPlayFxMenu, curX, curY, fxMenuW, btnH, "", VectorIconId::None));
        curX += fxMenuW + gap;
    }

    // 5d. Export / Copy Moves Split Button (Quick copy text + upward popover chevron)
    if (showCopySplit) {
        btns.push_back(makeBtn(BtnCopyMoves, curX, curY, copyMainW, btnH, "", VectorIconId::Copy));
        curX += copyMainW;
        btns.push_back(makeBtn(BtnCopyMovesMenu, curX, curY, copyMenuW, btnH, "", VectorIconId::None));
        curX += copyMenuW + gap;
    }

    // 6. Stop / Take Over
    btns.push_back(makeBtn(BtnTakeOver, curX, curY, takeOverW, btnH, "", VectorIconId::Stop));

    return btns;
}

struct TransportScrubberRect {
    float trackX{0.0f};
    float trackY{0.0f};
    float trackW{0.0f};
    float trackH{4.0f};
    float hitX{0.0f};
    float hitY{0.0f};
    float hitW{0.0f};
    float hitH{16.0f};
    bool visible{false};
};

TransportScrubberRect computeTransportScrubberRect(
    const std::vector<HudButtonRect>& buttons,
    const AutoPlayController& controller
) noexcept {
    TransportScrubberRect sc{};
    if (buttons.empty() || !controller.isActive() || controller.isBranched() ||
        controller.isLiveDemoMode() || controller.totalMoves() == 0) {
        return sc;
    }
    const float barX = buttons.front().x - 12.0f;
    const float barY = buttons.front().y - 5.0f;
    const float barW = (buttons.back().x + buttons.back().w + 12.0f) - barX;

    sc.visible = true;
    sc.trackX = barX + 14.0f;
    sc.trackW = std::max(80.0f, barW - 28.0f);
    sc.trackH = 4.0f;
    sc.trackY = barY - 12.0f;
    sc.hitX = sc.trackX - 6.0f;
    sc.hitW = sc.trackW + 12.0f;
    sc.hitY = sc.trackY - 7.0f;
    sc.hitH = 18.0f;
    return sc;
}

int hitTestTransportButtons(
    float mx,
    float my,
    float width,
    float height,
    const AutoPlayController& controller,
    float safeBottom = 0.0f
) {
    if (!controller.isActive()) return BtnNone;
    if (!SettingsManager::instance().settings().autoPlayProfile(controller.activeContext()).showTransportBar) {
        return BtnNone;
    }
    auto btns = buildTransportButtons(width, height, controller, safeBottom);
    for (const auto& b : btns) {
        if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h) {
            return b.id;
        }
    }
    return BtnNone;
}

int hitTestHudButtons(
    float mx,
    float my,
    float width,
    float height,
    const SolitaireBoard& board,
    MenuAnchor anchor = MenuAnchor::BottomLeft,
    bool isVertical = false
) {
    auto btns = buildHudButtons(width, height, board, true, anchor, isVertical);
    for (const auto& b : btns) {
        if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h) {
            return b.id;
        }
    }
    return BtnNone;
}

bool isPointInsideMenuPopover(
    float mx,
    float my,
    float width,
    float height,
    const SolitaireBoard& board,
    MenuAnchor anchor = MenuAnchor::BottomLeft,
    bool isVertical = false
) {
    auto layout = computeClockworkBarLayout(width, height, board, anchor, isVertical);
    return (mx >= layout.barX && mx <= layout.barX + layout.barW &&
            my >= layout.barY && my <= layout.barY + layout.barH);
}

} // namespace

ThemePalette getPalette([[maybe_unused]] TableThemeId theme) noexcept {
    // Single unified core palette harmonized with the SolEngine ClockworkEngine aesthetic:
    // Cast iron boilerplate chassis (wood), polished Viktoria brass (trim), and molten furnace amber (accent).
    static const ThemePalette kCorePalette{
        0.20f, 0.18f, 0.16f,  // woodR0, woodG0, woodB0: Cast iron / boilerplate chassis
        0.13f, 0.12f, 0.11f,  // woodR1, woodG1, woodB1: Deep seam shadow
        0.94f, 0.80f, 0.36f,  // trimR, trimG, trimB: Polished Viktoria brass
        0.07f, 0.25f, 0.13f,  // feltR0, feltG0, feltB0: Rich tournament baize
        0.03f, 0.14f, 0.07f,  // feltR1, feltG1, feltB1: Deep shadow baize
        0.18f, 0.15f, 0.12f,  // cardBackR0, cardBackG0, cardBackB0: Dark iron cardstock
        0.10f, 0.08f, 0.06f,  // cardBackR1, cardBackG1, cardBackB1
        0.95f, 0.52f, 0.12f   // accentR, accentG, accentB: Molten furnace amber glow
    };
    return kCorePalette;
}

namespace {
const char* rankString(Rank r) noexcept {
    switch (r) {
        case Rank::Ace:   return "A";
        case Rank::Two:   return "2";
        case Rank::Three: return "3";
        case Rank::Four:  return "4";
        case Rank::Five:  return "5";
        case Rank::Six:   return "6";
        case Rank::Seven: return "7";
        case Rank::Eight: return "8";
        case Rank::Nine:  return "9";
        case Rank::Ten:   return "10";
        case Rank::Jack:  return "J";
        case Rank::Queen: return "Q";
        case Rank::King:  return "K";
        default:          return "?";
    }
}

void drawSuitPip(
    eatsbits::ui::BatchRenderer2D& r,
    Suit suit,
    float cx,
    float cy,
    float radiusX,
    float radiusY,
    float red,
    float green,
    float blue,
    float alpha = 1.0f
) {
    drawClassicSuitPip(r, suit, cx, cy, radiusX, radiusY, red, green, blue, alpha);
}

struct Card3DTransform {
    float cx{0.0f};
    float cy{0.0f};
    float cz{0.0f};
    float baseW{0.0f};
    float baseH{0.0f};
    float yaw{0.0f};
    float pitch{0.0f};
    float roll{0.0f};
    float thickness{2.4f};
    float fovDist{720.0f};

    mutable float cachedYaw_{1e9f};
    mutable float cachedPitch_{1e9f};
    mutable float cachedRoll_{1e9f};
    mutable float cosY_{1.0f}, sinY_{0.0f};
    mutable float cosP_{1.0f}, sinP_{0.0f};
    mutable float cosR_{1.0f}, sinR_{0.0f};

    void ensureTrig() const noexcept {
        if (yaw != cachedYaw_) {
            cachedYaw_ = yaw;
            cosY_ = std::cos(yaw);
            sinY_ = std::sin(yaw);
        }
        if (pitch != cachedPitch_) {
            cachedPitch_ = pitch;
            cosP_ = std::cos(pitch);
            sinP_ = std::sin(pitch);
        }
        if (roll != cachedRoll_) {
            cachedRoll_ = roll;
            cosR_ = std::cos(roll);
            sinR_ = std::sin(roll);
        }
    }

    Point2D projectLocal(float lx, float ly, float lz) const {
        ensureTrig();
        // 1. Yaw around Y (local 3D card turn-over)
        const float yx = lx * cosY_ + lz * sinY_;
        const float yy = ly;
        const float yz = -lx * sinY_ + lz * cosY_;

        // 2. Pitch around X (subtle 3D lift tilt)
        const float px = yx;
        const float py = yy * cosP_ - yz * sinP_;
        const float pz = yy * sinP_ + yz * cosP_;

        // 3. Roll around Z in table plane (matches 2D card angle at both yaw=pi and yaw=0)
        const float wx = px * cosR_ - py * sinR_;
        const float wy = px * sinR_ + py * cosR_;
        const float wz = cz + pz;

        // 4. Perspective projection
        const float dist = std::max(60.0f, fovDist - wz);
        const float s = fovDist / dist;

        return Point2D{
            cx + wx * s,
            cy + wy * s
        };
    }

    Point2D projectUV(float u, float v, float zSign = 1.0f) const {
        const float lx = (u - 0.5f) * baseW;
        const float ly = (v - 0.5f) * baseH;
        const float lz = zSign * (thickness * 0.5f);
        return projectLocal(lx, ly, lz);
    }

    float getScaleUV(float u, float v, float zSign = 1.0f) const {
        ensureTrig();
        const float lx = (u - 0.5f) * baseW;
        const float ly = (v - 0.5f) * baseH;
        const float lz = zSign * (thickness * 0.5f);

        const float yy = ly;
        const float yz = -lx * sinY_ + lz * cosY_;
        const float pz = yy * sinP_ + yz * cosP_;

        const float wz = cz + pz;
        const float dist = std::max(60.0f, fovDist - wz);
        return fovDist / dist;
    }

    Point2D projectShadow(float u, float v, const eatsbits::ui::LightSource2D& light) const {
        ensureTrig();
        const float lx = (u - 0.5f) * baseW;
        const float ly = (v - 0.5f) * baseH;
        const float lz = 0.0f;

        const float yx = lx * cosY_ + lz * sinY_;
        const float yy = ly;
        const float yz = -lx * sinY_ + lz * cosY_;

        const float px = yx;
        const float py = yy * cosP_ - yz * sinP_;
        const float pz = yy * sinP_ + yz * cosP_;

        const float wx = px * cosR_ - py * sinR_;
        const float wy = px * sinR_ + py * cosR_;

        const float vx = cx + wx;
        const float vy = cy + wy;
        // Total elevation off table plane: base elevation cz + 3D tilt pz + physical card thickness (0.75px)
        const float wz = std::max(0.0f, cz + pz) + 0.75f;

        // Perspective shadow projection from light (light.x, light.y, light.z) to table plane (z=0)
        const float lightZ = std::max(100.0f, light.z);
        const float t = wz / std::max(50.0f, lightZ - wz);
        const float sOffX = (vx - light.x) * t;
        const float sOffY = (vy - light.y) * t;

        return Point2D{
            vx + sOffX,
            vy + sOffY
        };
    }

    float frontArea() const {
        Point2D p0 = projectUV(0.0f, 0.0f, 1.0f);
        Point2D p1 = projectUV(1.0f, 0.0f, 1.0f);
        Point2D p2 = projectUV(1.0f, 1.0f, 1.0f);
        return (p1.x - p0.x) * (p2.y - p0.y) - (p2.x - p0.x) * (p1.y - p0.y);
    }

    bool isFrontFacing() const {
        return frontArea() > 0.0f;
    }
};

inline std::array<Point2D, 16> getCardPerimeterUV(float ru = 0.065f, float rv = 0.046f, float marginU = 0.0f, float marginV = 0.0f) {
    const float l = marginU;
    const float r = 1.0f - marginU;
    const float t = marginV;
    const float b = 1.0f - marginV;

    if (ru <= 0.001f || rv <= 0.001f) {
        return {{
            Point2D{r, t}, Point2D{r, t}, Point2D{r, t}, Point2D{r, t},
            Point2D{r, b}, Point2D{r, b}, Point2D{r, b}, Point2D{r, b},
            Point2D{l, b}, Point2D{l, b}, Point2D{l, b}, Point2D{l, b},
            Point2D{l, t}, Point2D{l, t}, Point2D{l, t}, Point2D{l, t}
        }};
    }

    constexpr float kC30 = 0.8660254f;
    constexpr float kS30 = 0.5000000f;

    return {{
        Point2D{r - ru, t},
        Point2D{r - ru + ru * kS30, t + rv - rv * kC30},
        Point2D{r - ru + ru * kC30, t + rv - rv * kS30},
        Point2D{r, t + rv},

        Point2D{r, b - rv},
        Point2D{r - ru + ru * kC30, b - rv + rv * kS30},
        Point2D{r - ru + ru * kS30, b - rv + rv * kC30},
        Point2D{r - ru, b},

        Point2D{l + ru, b},
        Point2D{l + ru - ru * kS30, b - rv + rv * kC30},
        Point2D{l + ru - ru * kC30, b - rv + rv * kS30},
        Point2D{l, b - rv},

        Point2D{l, t + rv},
        Point2D{l + ru - ru * kC30, t + rv - rv * kS30},
        Point2D{l + ru - ru * kS30, t + rv - rv * kC30},
        Point2D{l + ru, t}
    }};
}

inline uint32_t packColorU32(float r, float g, float b, float a = 1.0f) {
    uint32_t ur = static_cast<uint32_t>(std::clamp(r * 255.0f + 0.5f, 0.0f, 255.0f));
    uint32_t ug = static_cast<uint32_t>(std::clamp(g * 255.0f + 0.5f, 0.0f, 255.0f));
    uint32_t ub = static_cast<uint32_t>(std::clamp(b * 255.0f + 0.5f, 0.0f, 255.0f));
    uint32_t ua = static_cast<uint32_t>(std::clamp(a * 255.0f + 0.5f, 0.0f, 255.0f));
    return ur | (ug << 8) | (ub << 16) | (ua << 24);
}

void draw3DRoundedSurface(
    eatsbits::ui::BatchRenderer2D& r,
    const Card3DTransform& xf,
    const std::array<Point2D, 16>& uvs,
    float zSign,
    float r0, float g0, float b0,
    float r1, float g1, float b1,
    float alpha = 1.0f
) {
    std::array<Point2D, 16> pts;
    for (size_t i = 0; i < 16; ++i) {
        pts[i] = xf.projectUV(uvs[i].x, uvs[i].y, zSign);
    }

    if (std::abs(r0 - r1) < 0.005f && std::abs(g0 - g1) < 0.005f && std::abs(b0 - b1) < 0.005f) {
        r.drawConvexPolygon(pts.data(), 16, r0, g0, b0, alpha);
    } else {
        Point2D gp0 = xf.projectUV(0.5f, uvs[0].y, zSign);
        Point2D gp1 = xf.projectUV(0.5f, uvs[7].y, zSign);
        r.drawConvexPolygonGradient(pts.data(), 16, r0, g0, b0, r1, g1, b1, gp0, gp1, alpha);
    }
}

void draw3DRoundedOutline(
    eatsbits::ui::BatchRenderer2D& r,
    const Card3DTransform& xf,
    const std::array<Point2D, 16>& uvs,
    float zSign,
    float cr, float cg, float cb, float ca = 1.0f, float lineWidth = 1.0f
) {
    std::array<Point2D, 16> pts;
    for (size_t i = 0; i < 16; ++i) {
        pts[i] = xf.projectUV(uvs[i].x, uvs[i].y, zSign);
    }
    for (size_t i = 0; i < 16; ++i) {
        size_t next = (i + 1) % 16;
        r.drawLine(pts[i].x, pts[i].y, pts[next].x, pts[next].y, cr, cg, cb, ca, lineWidth);
    }
}

enum class CardRenderPass : uint8_t {
    ShadowAndBody = 0,
    ShadowOnly = 1,
    BodyOnly = 2
};

void render3DCard(
    eatsbits::ui::BatchRenderer2D& r,
    const Card& c,
    const Card3DTransform& xf,
    const ThemePalette& pal,
    const eatsbits::ui::LightSource2D& light,
    CardRenderPass pass = CardRenderPass::ShadowAndBody,
    float alpha = 1.0f
) {
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    if (alpha <= 0.002f) return;
    // 16-point perimeter polygons with deck or user-configured corner radius
    const float effRu = CardTextureCache::instance().effectiveRu();
    const float effRv = CardTextureCache::instance().effectiveRv();

    // 1. Dynamic Detached 3D Gradient Shadow with Rounded Corners
    if (pass != CardRenderPass::BodyOnly) {
        Point2D s0 = xf.projectShadow(0.0f, 0.0f, light);
        Point2D s1 = xf.projectShadow(1.0f, 0.0f, light);
        Point2D s2 = xf.projectShadow(1.0f, 1.0f, light);
        Point2D s3 = xf.projectShadow(0.0f, 1.0f, light);

        const float scx = 0.25f * (s0.x + s1.x + s2.x + s3.x);
        const float scy = 0.25f * (s0.y + s1.y + s2.y + s3.y);

        const float ux = 0.25f * ((s1.x - s0.x) + (s2.x - s3.x));
        const float uy = 0.25f * ((s1.y - s0.y) + (s2.y - s3.y));
        const float vx = 0.25f * ((s3.x - s0.x) + (s2.x - s1.x));
        const float vy = 0.25f * ((s3.y - s0.y) + (s2.y - s1.y));

        const float halfWProj = std::max(3.0f, std::hypot(ux, uy));
        const float halfHProj = std::max(3.0f, std::hypot(vx, vy));
        const float invW = 1.0f / halfWProj;
        const float invH = 1.0f / halfHProj;
        const float uHatX = ux * invW;
        const float uHatY = uy * invW;
        const float vHatX = vx * invH;
        const float vHatY = vy * invH;

        const float effElev = std::max(0.0f, xf.cz) + 0.75f;
        const float shadowLen = std::hypot(scx - xf.cx, scy - xf.cy);
        const float blur = effElev * 0.40f + std::min(14.0f, shadowLen * 0.28f);
        const float feather = std::clamp(std::max(2.0f, blur * 1.15f), 2.0f, 24.0f);
        const float totalHalfW = halfWProj + feather;
        const float totalHalfH = halfHProj + feather;

        const float baseCornerRad = (effRu <= 0.001f) ? 0.0f : std::max(1.0f, effRu * xf.baseW);
        const float foreshorten = std::min(halfWProj / std::max(1.0f, xf.baseW * 0.5f),
                                           halfHProj / std::max(1.0f, xf.baseH * 0.5f));
        const float shadowCornerRad = baseCornerRad * std::clamp(foreshorten, 0.15f, 1.25f);

        const float stretchAtten = std::max(0.45f, 1.0f / (1.0f + shadowLen * 0.016f));
        const float heightFade = std::clamp(1.0f - xf.cz * 0.0042f, 0.42f, 1.0f);
        const float baseShadowOpacity = 0.32f;
        const float sAlpha = std::clamp(baseShadowOpacity * light.intensity * stretchAtten * heightFade * 0.62f, 0.05f, 0.34f) * alpha;

        // Subtle zero-offset contact AO when a 3D card rests nearly flat on the table
        // (e.g. DeckDrop scattered cards at rest or start/end of 3D flips)
        const float flatFactor = std::clamp(1.0f - std::abs(std::sin(xf.yaw)) * 4.0f, 0.0f, 1.0f) *
                                 std::clamp(1.0f - std::abs(std::sin(xf.pitch)) * 4.0f, 0.0f, 1.0f);
        const float groundedFactor = std::clamp(1.0f - xf.cz * 0.25f, 0.0f, 1.0f) * flatFactor;
        if (groundedFactor > 0.01f) {
            const float aoOpacity = std::clamp(baseShadowOpacity * 0.56f * std::clamp(light.intensity, 0.45f, 1.15f), 0.0f, 0.24f) * groundedFactor * alpha;
            const bool hasRoll = std::abs(xf.roll) > 0.0001f;
            if (hasRoll) {
                r.setRotation(xf.roll * (180.0f / 3.14159265358979323846f), xf.cx, xf.cy);
            }
            r.drawRectContactShadow(xf.cx - xf.baseW * 0.5f, xf.cy - xf.baseH * 0.5f,
                                    xf.baseW, xf.baseH, baseCornerRad, 2.4f, aoOpacity);
            if (hasRoll) {
                r.resetRotation();
            }
        }

        const float q0x = scx - uHatX * totalHalfW - vHatX * totalHalfH;
        const float q0y = scy - uHatY * totalHalfW - vHatY * totalHalfH;
        const float q1x = scx + uHatX * totalHalfW - vHatX * totalHalfH;
        const float q1y = scy + uHatY * totalHalfW - vHatY * totalHalfH;
        const float q2x = scx + uHatX * totalHalfW + vHatX * totalHalfH;
        const float q2y = scy + uHatY * totalHalfW + vHatY * totalHalfH;
        const float q3x = scx - uHatX * totalHalfW + vHatX * totalHalfH;
        const float q3y = scy - uHatY * totalHalfW + vHatY * totalHalfH;

        r.drawOrientedDropShadowQuad(q0x, q0y, q1x, q1y, q2x, q2y, q3x, q3y,
                                     totalHalfW, totalHalfH, shadowCornerRad, feather, sAlpha);
    }

    if (pass == CardRenderPass::ShadowOnly) {
        return;
    }

    const auto outerUV = getCardPerimeterUV(effRu, effRv, 0.0f, 0.0f);

    // 2. Physical Cardstock Rim along the rounded boundary
    {
        std::array<Point2D, 16> frontPts;
        std::array<Point2D, 16> backPts;
        for (size_t i = 0; i < 16; ++i) {
            frontPts[i] = xf.projectUV(outerUV[i].x, outerUV[i].y, 1.0f);
            backPts[i]  = xf.projectUV(outerUV[i].x, outerUV[i].y, -1.0f);
        }

        for (size_t i = 0; i < 16; ++i) {
            size_t next = (i + 1) % 16;
            Point2D f0 = frontPts[i];
            Point2D f1 = frontPts[next];
            Point2D b1 = backPts[next];
            Point2D b0 = backPts[i];

            float area = (f1.x - f0.x) * (b1.y - f0.y) - (b1.x - f0.x) * (f1.y - f0.y);
            if (area > 0.0f) {
                float lightShade = 0.88f + (outerUV[i].x - 0.5f) * 0.08f;
                float rimR = 0.91f * lightShade;
                float rimG = 0.88f * lightShade;
                float rimB = 0.82f * lightShade;
                r.drawTriangle(f0.x, f0.y, f1.x, f1.y, b1.x, b1.y, rimR, rimG, rimB, alpha);
                r.drawTriangle(f0.x, f0.y, b1.x, b1.y, b0.x, b0.y, rimR, rimG, rimB, alpha);
            }
        }
    }

    const bool geomFront = xf.isFrontFacing();
    const bool front = c.faceUp && geomFront;
    const float zSign = geomFront ? 1.0f : -1.0f;

    // Smooth directional lighting from light source based on 3D surface normal
    const float cosY = std::cos(xf.yaw);
    const float sinY = std::sin(xf.yaw);
    const float cosP = std::cos(xf.pitch);
    const float sinP = std::sin(xf.pitch);
    const float nx = zSign * sinY;
    const float ny = -zSign * cosY * sinP;
    const float nz = zSign * cosY * cosP;

    const float toLightX = light.x - xf.cx;
    const float toLightY = light.y - xf.cy;
    const float toLightZ = light.z - xf.cz;
    const float invLen = 1.0f / std::max(1.0f, std::sqrt(toLightX * toLightX + toLightY * toLightY + toLightZ * toLightZ));
    const float lx = toLightX * invLen;
    const float ly = toLightY * invLen;
    const float lz = toLightZ * invLen;

    const float nDotL = std::clamp(nx * lx + ny * ly + nz * lz, -0.25f, 1.0f);
    const float cardLight = std::clamp(0.86f + 0.14f * nDotL, 0.72f, 1.04f);

    // 3. Card Surface with Texture Mapping
    const bool isJoker3D = front && c.hasTag("joker");
    const bool isRedJoker3D = (c.suit == Suit::Hearts || c.suit == Suit::Diamonds);
    const CardTexture* tex = front
        ? (isJoker3D
            ? CardTextureCache::instance().getJokerTexture(isRedJoker3D)
            : CardTextureCache::instance().getCardTexture(c.suit, c.rank))
        : CardTextureCache::instance().getCardBackTexture(c.id);

    Point2D p0 = xf.projectUV(0.0f, 0.0f, zSign);
    Point2D p1 = xf.projectUV(1.0f, 0.0f, zSign);
    Point2D p2 = xf.projectUV(1.0f, 1.0f, zSign);
    Point2D p3 = xf.projectUV(0.0f, 1.0f, zSign);

    float w0 = xf.getScaleUV(0.0f, 0.0f, zSign);
    float w1 = xf.getScaleUV(1.0f, 0.0f, zSign);
    float w2 = xf.getScaleUV(1.0f, 1.0f, zSign);
    float w3 = xf.getScaleUV(0.0f, 1.0f, zSign);

    std::array<Point2D, 16> pts;
    for (size_t i = 0; i < 16; ++i) {
        pts[i] = xf.projectUV(outerUV[i].x, outerUV[i].y, zSign);
    }

    float scratchDistort = 0.0f;
    const auto wearLvl = CardTextureCache::instance().cardWearLevel();
    if (wearLvl == CardWearLevel::Played) scratchDistort = 0.0018f;
    else if (wearLvl == CardWearLevel::Vintage) scratchDistort = 0.0035f;

    const float condParam = static_cast<float>(wearLvl) + 10.0f * static_cast<float>(CardTextureCache::instance().cardStock());

    if (eatsbits::ui::isGpuBackend(r.getBackendType()) && CardTextureCache::instance().hasGpuAtlas()) {
        const auto& slot = front
            ? (isJoker3D
                ? CardTextureCache::instance().getJokerAtlasSlot(isRedJoker3D)
                : CardTextureCache::instance().getAtlasSlot(c.suit, c.rank))
            : CardTextureCache::instance().getBackAtlasSlot(c.id);

        std::array<Point2D, 16> atlasUVs;
        for (size_t i = 0; i < 16; ++i) {
            atlasUVs[i].x = slot.u0 + outerUV[i].x * (slot.u1 - slot.u0);
            atlasUVs[i].y = slot.v0 + outerUV[i].y * (slot.v1 - slot.v0);
        }
        const float cardRainExposure = (c.flipAngle > 0.05f || (c.rainFaceInitialized && c.faceUp != c.rainLastFaceUp))
            ? 0.0f
            : c.rainExposureSec;
        r.drawTexturedPolygon(pts.data(), atlasUVs.data(), 16, cardLight, cardLight, cardLight, alpha, scratchDistort, condParam, outerUV.data(), cardRainExposure);
    } else if (tex && (!tex->argb32.empty() || !tex->rgba.empty())) {
        int mipW = tex->width;
        int mipH = tex->height;
        const uint32_t* mipData = tex->getMipData(xf.baseW, mipW, mipH);
        if (mipData) {
            r.drawTexturedConvexPolygon(pts.data(), 16, mipData, mipW, mipH,
                                        p0, p1, p2, p3, w0, w1, w2, w3, cardLight);
        } else if (!tex->rgba.empty()) {
            r.drawTexturedConvexPolygon(pts.data(), 16, tex->rgba.data(), tex->width, tex->height,
                                        p0, p1, p2, p3, w0, w1, w2, w3, cardLight);
        }
    } else {
        // Fallback to solid surface
        draw3DRoundedSurface(r, xf, outerUV, zSign,
                             0.98f * cardLight, 0.96f * cardLight, 0.90f * cardLight,
                             0.92f * cardLight, 0.88f * cardLight, 0.79f * cardLight, alpha);
    }

    if (c.enshadedGlow || c.hasTag("selected")) {
        draw3DRoundedOutline(r, xf, outerUV, zSign, pal.accentR, pal.accentG, pal.accentB, 0.98f * alpha, 2.6f);
    } else if (wearLvl == CardWearLevel::Pristine) {
        draw3DRoundedOutline(r, xf, outerUV, zSign, 0.22f, 0.18f, 0.14f, 0.85f * alpha, 1.2f);
    }
}

struct CardPhysicalWarp {
    bool hasWarp{false};
    float bowY{0.0f};       // Vertical camber foreshortening (0.0 to 0.052)
    float bowX{0.0f};       // Horizontal camber foreshortening (0.0 to 0.025)
    float liftZ{0.0f};      // Center/edge elevation off table (0.0 to 5.8 px)
};

inline CardPhysicalWarp computeCardPhysicalWarp(uint8_t cardId, CardWearLevel wear) noexcept {
    CardPhysicalWarp warp{};
    if (wear == CardWearLevel::Pristine) {
        // Pristine: brand new out-of-the-box cards are dead flat
        return warp;
    }

    // Determine odds of this card having physical bend/camber based on Wear setting
    float prob = 0.0f;
    float maxBow = 0.0f;
    float maxLift = 0.0f;
    if (wear == CardWearLevel::Natural) {
        prob = 0.28f;      // ~28% of cards have subtle handling curve
        maxBow = 0.016f;   // subtle ~1-2px foreshortening
        maxLift = 1.8f;
    } else if (wear == CardWearLevel::Played) {
        prob = 0.65f;      // ~65% of cards have noticeable riffle bow/arch
        maxBow = 0.032f;   // ~3-4px foreshortening
        maxLift = 3.6f;
    } else { // Vintage
        prob = 0.88f;      // ~88% of vintage cards are warped/cupped
        maxBow = 0.050f;   // ~5-7px foreshortening
        maxLift = 5.8f;
    }

    // Deterministic hash check per card
    const float roll = (cardHashNoise(0x9E3779B9u, cardId, 801) + 1.0f) * 0.5f; // [0.0, 1.0]
    if (roll > prob) {
        // This card remains flat
        return warp;
    }

    warp.hasWarp = true;
    const float mag = 0.40f + 0.60f * std::abs(cardHashNoise(0x9E3779B9u, cardId, 802));
    warp.bowY = maxBow * mag;
    warp.liftZ = maxLift * mag;

    // A subset (~35% of warped cards) also exhibit slight lateral bow along X
    if (std::abs(cardHashNoise(0x9E3779B9u, cardId, 803)) > 0.65f) {
        warp.bowX = (maxBow * 0.50f) * mag;
    }

    return warp;
}

struct CardScreenRect {
    float x{0.0f};
    float y{0.0f};
    float w{0.0f};
    float h{0.0f};
    float radius{0.0f};
    float scaleX{1.0f};
    CardPhysicalWarp warp{};
};

inline CardScreenRect computeCardScreenRect(
    const Card& c,
    float baseX,
    float baseY,
    float baseW,
    float baseH,
    CardWearLevel wearLvl
) noexcept {
    CardScreenRect rect{};
    rect.warp = computeCardPhysicalWarp(c.id, wearLvl);

    // Physical card camber foreshortening:
    // Curved cards project a slightly shorter chord on screen without altering the game grid
    const float effBaseW = (rect.warp.bowX > 0.0f) ? (baseW * (1.0f - rect.warp.bowX)) : baseW;
    const float effBaseH = (rect.warp.bowY > 0.0f) ? (baseH * (1.0f - rect.warp.bowY)) : baseH;
    const float baseXOffset = (baseW - effBaseW) * 0.5f;
    const float baseYOffset = (baseH - effBaseH) * 0.5f;

    const float liftScale = 1.0f + c.elevation * 0.0035f;
    const float flipCos = std::cos(c.flipAngle);
    rect.scaleX = std::max(0.06f, std::abs(flipCos)) * liftScale;
    const float scaleY = liftScale;

    rect.w = effBaseW * rect.scaleX;
    rect.h = effBaseH * scaleY;
    rect.x = (baseX + baseXOffset) + (effBaseW - rect.w) * 0.5f;
    rect.y = (baseY + baseYOffset) + (effBaseH - rect.h) * 0.5f;

    const float effRu = CardTextureCache::instance().effectiveRu();
    rect.radius = (effRu <= 0.001f) ? 0.0f : std::max(1.0f, effRu * rect.w);
    return rect;
}

// Hardwood 3.0 Scoped 2D Rotation for resting micro-tilts & flight banking
struct ScopedCardRotation {
    eatsbits::ui::BatchRenderer2D& renderer;
    bool active;
    ScopedCardRotation(eatsbits::ui::BatchRenderer2D& rIn, float angleRad, float cx, float cy)
        : renderer(rIn), active(std::abs(angleRad) > 0.0001f) {
        if (active) {
            renderer.setRotation(angleRad * (180.0f / 3.14159265358979323846f), cx, cy);
        }
    }
    ~ScopedCardRotation() {
        if (active) {
            renderer.resetRotation();
        }
    }
};

inline void drawInterCardContactShadow(
    eatsbits::ui::BatchRenderer2D& r,
    const Card& c,
    float baseX,
    float baseY,
    float baseW,
    float baseH,
    const eatsbits::ui::LightSource2D& light,
    float elevation = 1.2f,
    float opacity = 0.38f
) {
    if (c.flipAngle >= 0.005f) return;
    const CardScreenRect rect = computeCardScreenRect(c, baseX, baseY, baseW, baseH, CardTextureCache::instance().cardWearLevel());
    ScopedCardRotation contactRotGuard(r, c.angle, rect.x + rect.w * 0.5f, rect.y + rect.h * 0.5f);
    r.drawRectDropShadow(rect.x, rect.y, rect.w, rect.h, rect.radius, elevation, light, opacity);
}

void drawPhysicalDeckRim(
    eatsbits::ui::BatchRenderer2D& r,
    const Pile& pile,
    float topX, float topY,
    float baseW, float baseH,
    size_t buriedCount,
    bool faceUp,
    const eatsbits::ui::LightSource2D& light
) {
    if (buriedCount == 0 || pile.cards.empty() || baseW <= 0.0f || baseH <= 0.0f) return;
    buriedCount = std::min(buriedCount, pile.cards.size());

    const float baseX = pile.x;
    const float baseY = pile.y;

    const auto& cache = CardTextureCache::instance();
    const auto wearLvl = cache.cardWearLevel();
    const auto stock = cache.cardStock();
    const float effRu = cache.effectiveRu();
    const float radius = (effRu <= 0.001f) ? 2.0f : std::max(2.0f, effRu * baseW);

    const float dx = topX - baseX;
    const float dy = topY - baseY;
    const float spanPx = std::hypot(dx, dy);
    if (spanPx < 0.35f && buriedCount <= 1) return;

    // Derive deck-aware cardstock edge color from the active conditioned deck textures
    // so dark decks, DarkInvert, custom backs, and vintage wear all match seamlessly.
    float edgeR = 0.86f, edgeG = 0.84f, edgeB = 0.80f;
    cache.getCardEdgeColor(faceUp, edgeR, edgeG, edgeB);

    // Subtle cardstock core tint based on wear & specialty stock
    float pulpR = edgeR * 0.94f, pulpG = edgeG * 0.93f, pulpB = edgeB * 0.91f;
    if (wearLvl == CardWearLevel::Played) {
        pulpR *= 0.95f; pulpG *= 0.92f; pulpB *= 0.87f;
    } else if (wearLvl == CardWearLevel::Vintage) {
        pulpR *= 0.90f; pulpG *= 0.85f; pulpB *= 0.77f;
    }

    if (stock == CardStock::GildedFoil) {
        // Burnished gilded gold deck edges
        pulpR = 0.88f; pulpG = 0.72f; pulpB = 0.34f;
    } else if (stock == CardStock::FrostedGold) {
        // Bright 24K frosted gold-foil PVC deck edges
        pulpR = 0.93f; pulpG = 0.79f; pulpB = 0.36f;
    } else if (stock == CardStock::ObsidianPVC) {
        // Sleek waterproof jet-black PVC deck edges
        pulpR = 0.14f; pulpG = 0.15f; pulpB = 0.18f;
    } else {
        // Blend sampled deck border with slightly warmer cut-paper core
        pulpR = std::clamp(edgeR * 0.78f + pulpR * 0.22f, 0.06f, 0.98f);
        pulpG = std::clamp(edgeG * 0.78f + pulpG * 0.22f, 0.06f, 0.98f);
        pulpB = std::clamp(edgeB * 0.78f + pulpB * 0.22f, 0.06f, 0.98f);
    }

    // Apply active Card Style / Color Effect (e.g. Dark Invert, Warm Sepia, Monochrome, Noir, etc.)
    // so buried stacked cards match the styled top cards in O(1) time without GPU readbacks.
    cache.applyCardStyleToColor(pulpR, pulpG, pulpB);

    // Directional lighting modulation on the exposed bottom-right side wall
    const float cx = baseX + baseW * 0.5f;
    const float cy = baseY + baseH * 0.5f;
    const float lxDir = light.x - cx;
    const float lyDir = light.y - cy;
    const float lLen = std::max(1.0f, std::hypot(lxDir, lyDir));
    // Exposed stack edge normal faces toward (+0.26, +0.96) in screen space
    const float edgeDot = std::clamp((lxDir / lLen) * 0.26f + (lyDir / lLen) * 0.96f, -1.0f, 1.0f);
    const float dirShade = 0.88f + 0.16f * (edgeDot * 0.5f + 0.5f);

    // Emit O(1) stratified edge layers (capped at 12) sampling the actual buried cards
    // so the entire stack carries organic card deviation, card wear, card stock, card contents,
    // face-up/face-down state, and any GPU Card Style shader automatically.
    const int desiredLayers = static_cast<int>(std::ceil(std::max(spanPx, 1.0f) / 1.15f));
    const int maxLayers = std::min(12, static_cast<int>(buriedCount));
    const int layers = std::clamp(desiredLayers, std::min(2, maxLayers), maxLayers);

    const bool useGpuAtlas = eatsbits::ui::isGpuBackend(r.getBackendType()) && cache.hasGpuAtlas();
    const bool isSpecialtyEdgeStock = (stock == CardStock::GildedFoil ||
                                       stock == CardStock::FrostedGold ||
                                       stock == CardStock::ObsidianPVC);
    float scratchDistort = 0.0f;
    if (wearLvl == CardWearLevel::Played) scratchDistort = 0.0018f;
    else if (wearLvl == CardWearLevel::Vintage) scratchDistort = 0.0035f;
    const float condParam = static_cast<float>(wearLvl) + 10.0f * static_cast<float>(stock);

    for (int k = 0; k < layers; ++k) {
        const float t = (layers > 1) ? (static_cast<float>(k) / static_cast<float>(layers - 1)) : 0.0f;
        const size_t cardIdx = (buriedCount > 1)
            ? std::min(buriedCount - 1, static_cast<size_t>(std::lround(t * static_cast<double>(buriedCount - 1))))
            : 0u;
        const Card& bc = pile.cards[cardIdx];
        const float lx = bc.x;
        const float ly = bc.y;

        // Smooth bottom-to-top table ambient occlusion + alternating crisp card-edge striation
        const float ao = 0.54f + 0.46f * std::pow(t, 0.72f);
        const float striation = ((k & 1) == 0) ? 0.92f : 1.03f;
        const float shade = std::clamp(ao * dirShade * striation, 0.30f, 1.08f);

        const float sr = std::clamp(pulpR * shade, 0.0f, 1.0f);
        const float sg = std::clamp(pulpG * shade, 0.0f, 1.0f);
        const float sb = std::clamp(pulpB * shade, 0.0f, 1.0f);

        ScopedCardRotation rotGuard(r, bc.angle, lx + baseW * 0.5f, ly + baseH * 0.5f);
        if (useGpuAtlas) {
            const bool bcShowBack = (!bc.faceUp) || (bc.flipAngle > kHalfPi);
            const bool bcIsJoker = !bcShowBack && bc.hasTag("joker");
            const bool bcRedJoker = (bc.suit == Suit::Hearts || bc.suit == Suit::Diamonds);
            const auto& slot = bcShowBack
                ? cache.getBackAtlasSlot(bc.id)
                : (bcIsJoker
                    ? cache.getJokerAtlasSlot(bcRedJoker)
                    : cache.getAtlasSlot(bc.suit, bc.rank));
            const float tint = std::clamp(shade, 0.0f, 1.0f);
            r.drawTexturedRoundedRectGpu(lx, ly, baseW, baseH, radius,
                                         slot.u0, slot.v0, slot.u1, slot.v1,
                                         tint, tint, tint, 1.0f, scratchDistort, condParam, 0.0f);

            // Crisp seam crease separating stacked sheets (or metallic/obsidian rim gleam for specialty stocks)
            if (isSpecialtyEdgeStock) {
                const float rimAlpha = (k == 0) ? 0.82f : 0.62f;
                r.drawRoundedRectOutline(lx, ly, baseW, baseH, radius,
                                         sr, sg, sb, rimAlpha, (k == 0) ? 1.25f : 0.95f, 4);
            } else {
                const float seamShade = (k == 0) ? 0.22f : 0.46f;
                const float seamAlpha = (k == 0) ? 0.58f : 0.28f;
                r.drawRoundedRectOutline(lx, ly, baseW, baseH, radius,
                                         sr * seamShade, sg * seamShade, sb * seamShade,
                                         seamAlpha, (k == 0) ? 1.1f : 0.75f, 4);
            }
        } else {
            r.drawRoundedRect(lx, ly, baseW, baseH, radius, sr, sg, sb, 1.0f, 4);

            // Crisp seam crease line separating stacked sheets (stronger at table contact k == 0)
            const float seamShade = (k == 0) ? 0.28f : 0.58f;
            const float seamAlpha = (k == 0) ? 0.62f : 0.34f;
            r.drawRoundedRectOutline(lx, ly, baseW, baseH, radius,
                                     sr * seamShade, sg * seamShade, sb * seamShade,
                                     seamAlpha, (k == 0) ? 1.1f : 0.75f, 4);
        }
    }
}

struct CardRainInertiaState {
    float prevX{0.0f};
    float prevY{0.0f};
    float prevVx{0.0f};
    float prevVy{0.0f};
    float slipX{0.0f};
    float slipY{0.0f};
    float slipVx{0.0f};
    float slipVy{0.0f};
    float lastTime{-1.0f};
    bool initialized{false};
};

inline void updateCardRainInertia(
    uint8_t cardId,
    float posX,
    float posY,
    float cardW,
    float cardH,
    float angleRad,
    float nowSec,
    float rainExposureSec,
    float& outSlipX,
    float& outSlipY
) noexcept {
    static std::array<CardRainInertiaState, 256> s_states{};
    CardRainInertiaState& st = s_states[cardId];

    if (rainExposureSec <= 0.001f) {
        st.prevX = posX;
        st.prevY = posY;
        st.prevVx = 0.0f;
        st.prevVy = 0.0f;
        st.slipX = 0.0f;
        st.slipY = 0.0f;
        st.slipVx = 0.0f;
        st.slipVy = 0.0f;
        st.lastTime = nowSec;
        st.initialized = true;
        outSlipX = 0.0f;
        outSlipY = 0.0f;
        return;
    }

    if (!st.initialized) {
        st.prevX = posX;
        st.prevY = posY;
        st.prevVx = 0.0f;
        st.prevVy = 0.0f;
        st.slipX = 0.0f;
        st.slipY = 0.0f;
        st.slipVx = 0.0f;
        st.slipVy = 0.0f;
        st.lastTime = nowSec;
        st.initialized = true;
        outSlipX = 0.0f;
        outSlipY = 0.0f;
        return;
    }

    const float dt = nowSec - st.lastTime;
    if (dt <= 0.0005f) {
        outSlipX = st.slipX;
        outSlipY = st.slipY;
        return;
    }
    st.lastTime = nowSec;

    if (dt > 0.25f) {
        st.prevX = posX;
        st.prevY = posY;
        st.prevVx = 0.0f;
        st.prevVy = 0.0f;
        st.slipVx = 0.0f;
        st.slipVy = 0.0f;
        outSlipX = st.slipX;
        outSlipY = st.slipY;
        return;
    }

    const float dx = posX - st.prevX;
    const float dy = posY - st.prevY;
    const float maxJump = std::max(cardW, 40.0f) * 6.0f;
    if (dx * dx + dy * dy > maxJump * maxJump) {
        st.prevX = posX;
        st.prevY = posY;
        st.prevVx = 0.0f;
        st.prevVy = 0.0f;
        outSlipX = st.slipX;
        outSlipY = st.slipY;
        return;
    }

    const float vx = dx / dt;
    const float vy = dy / dt;
    const float ax = (vx - st.prevVx) / dt;
    const float ay = (vy - st.prevVy) / dt;
    st.prevX = posX;
    st.prevY = posY;
    st.prevVx = vx;
    st.prevVy = vy;

    // Rotate card motion into card-local coordinates so droplets slide opposite world inertia
    const float cosA = std::cos(angleRad);
    const float sinA = std::sin(angleRad);
    const float localVx =  vx * cosA + vy * sinA;
    const float localVy = -vx * sinA + vy * cosA;
    const float localAx =  ax * cosA + ay * sinA;
    const float localAy = -ax * sinA + ay * cosA;

    const float invW = 1.0f / std::max(cardW, 32.0f);
    const float invH = 1.0f / std::max(cardH, 44.0f);

    // Inertial kick when acceleration breaks surface tension
    const float accelU = std::clamp(localAx * invW, -60.0f, 60.0f);
    const float accelV = std::clamp(localAy * invH, -60.0f, 60.0f);
    const float accelMag = std::hypot(accelU, accelV);
    if (accelMag > 4.0f) {
        const float stFactor = std::clamp((accelMag - 4.0f) / 14.0f, 0.0f, 1.0f);
        st.slipVx += accelU * (0.045f * stFactor) * dt;
        st.slipVy += accelV * (0.045f * stFactor) * dt;
    }

    // Gentle aerodynamic/glide drag during fast sustained drags or flights
    const float velU = std::clamp(localVx * invW, -25.0f, 25.0f);
    const float velV = std::clamp(localVy * invH, -25.0f, 25.0f);
    const float velMag = std::hypot(velU, velV);
    if (velMag > 1.6f) {
        const float dragFactor = std::clamp((velMag - 1.6f) / 5.5f, 0.0f, 1.0f);
        st.slipVx += velU * (0.42f * dragFactor) * dt;
        st.slipVy += velV * (0.42f * dragFactor) * dt;
    }

    // Viscous surface-tension damping brings droplets smoothly to rest at their new positions
    const float damp = std::exp(-6.5f * dt);
    st.slipVx = std::clamp(st.slipVx * damp, -1.8f, 1.8f);
    st.slipVy = std::clamp(st.slipVy * damp, -1.8f, 1.8f);
    st.slipX = std::clamp(st.slipX + st.slipVx * dt, -0.49f, 0.49f);
    st.slipY = std::clamp(st.slipY + st.slipVy * dt, -0.49f, 0.49f);

    outSlipX = st.slipX;
    outSlipY = st.slipY;
}

void drawProceduralCard(
    eatsbits::ui::BatchRenderer2D& r,
    const Card& c,
    float baseX,
    float baseY,
    float baseW,
    float baseH,
    const ThemePalette& pal,
    const eatsbits::ui::LightSource2D& light,
    CardRenderPass pass = CardRenderPass::ShadowAndBody,
    float prevCardX = 99999.0f,
    float prevCardY = 99999.0f,
    float opacity = 1.0f
) {
    if (c.flipAngle >= 0.005f) {
        // True 3D In-Game Card Flip (Smoothly eases into target position & angle at both endpoints)
        Card3DTransform xf{};
        xf.baseW = baseW;
        xf.baseH = baseH;

        const float arc = std::sin(c.flipAngle);
        const float flutter = std::sin(c.flipAngle * 2.0f) * arc * 0.018f;
        const float rollVariance = cardHashNoise(0x7F4A23u, c.id, 501) * 0.035f;
        const float pitchVariance = cardHashNoise(0x7F4A23u, c.id, 502) * 0.03f;

        xf.yaw = c.flipAngle;
        xf.cz = arc * (baseW * 0.42f) + c.elevation;
        xf.pitch = arc * (0.18f + pitchVariance);
        xf.roll = c.angle + arc * rollVariance + flutter;
        xf.cx = baseX + baseW * 0.5f;
        xf.cy = baseY + baseH * 0.5f;

        render3DCard(r, c, xf, pal, light, pass);
        return;
    }

    const auto wearLvl = CardTextureCache::instance().cardWearLevel();
    const CardScreenRect rect = computeCardScreenRect(c, baseX, baseY, baseW, baseH, wearLvl);
    const float x = rect.x;
    const float y = rect.y;
    const float w = rect.w;
    const float h = rect.h;
    const float radius = rect.radius;
    const float scaleX = rect.scaleX;
    const CardPhysicalWarp& warp = rect.warp;
    ScopedCardRotation rotGuard(r, c.angle, x + w * 0.5f, y + h * 0.5f);

    // Dynamic drop shadow driven by physical light source & card camber depth:
    // Resting cards sit flush on the table (~0.75px cardstock thickness) with a subtle
    // zero-offset contact AO rim so they stay grounded at high light heights without
    // casting detached drop shadows at low grazing light heights.
    if (pass != CardRenderPass::BodyOnly) {
        (void)prevCardX;
        (void)prevCardY;
        const float shadowElevation = 0.75f + c.elevation + warp.liftZ * 0.22f;
        const float shadowOpacity = std::clamp(0.32f + (c.elevation + warp.liftZ * 0.35f) * 0.010f, 0.16f, 0.48f);

        const float groundedFactor = std::clamp(1.0f - c.elevation * 0.25f, 0.0f, 1.0f);
        if (groundedFactor > 0.01f) {
            const float aoOpacity = std::clamp(shadowOpacity * 0.56f * std::clamp(light.intensity, 0.45f, 1.15f), 0.0f, 0.24f) * groundedFactor;
            r.drawRectContactShadow(x, y, w, h, radius, 2.4f, aoOpacity);
        }
        r.drawRectDropShadow(x, y, w, h, radius, shadowElevation, light, shadowOpacity);
    }
    if (pass == CardRenderPass::ShadowOnly) {
        return;
    }

    const bool showBack = (!c.faceUp) || (c.flipAngle > kHalfPi);
    float scratchDistort = 0.0f;
    if (wearLvl == CardWearLevel::Played) scratchDistort = 0.0018f;
    else if (wearLvl == CardWearLevel::Vintage) scratchDistort = 0.0035f;

    const float condParam = static_cast<float>(wearLvl) + 10.0f * static_cast<float>(CardTextureCache::instance().cardStock());

    // Unified RPG stat badges + Dungeon/Adventure card tag overlays
    auto drawCardOverlays = [&]() {
        if (showBack) return;

        const float badgeScale = std::clamp(s_cardBadgeScale, 0.5f, 2.5f);
        const float badgeFont = std::clamp(9.5f * badgeScale, 6.0f, 18.0f);
        const float badgePadX = std::max(4.0f, badgeFont * 0.42f);
        const float badgePadY = std::max(2.5f, badgeFont * 0.28f);
        const float badgeH = badgeFont + badgePadY * 2.0f;
        const float badgeMargin = std::max(3.5f, std::min(6.0f, w * 0.04f));

        auto drawBadge = [&](float bx, float by, float bw, float bh,
                             float bgR, float bgG, float bgB, const char* txt) {
            r.drawRoundedRect(bx, by, bw, bh, 3.0f, bgR, bgG, bgB, 0.92f * opacity, 2);
            r.drawRoundedRectOutline(bx, by, bw, bh, 3.0f, 0.95f, 0.90f, 0.78f, 0.55f * opacity, 1.0f, 2);
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(badgeFont, txt);
            eatsbits::ui::glyph::drawVectorText(r, txt, bx + (bw - tw) * 0.5f, by + (bh - badgeFont) * 0.5f,
                                                badgeFont, 0.98f, 0.96f, 0.90f, opacity);
        };

        if (!c.tags.empty()) {
            const bool isLocked = c.hasTag("locked") || c.hasTag("sealed");
            const bool isKey = c.hasTag("key");
            const bool isWild = c.hasTag("wild") || c.hasTag("torch");
            const bool isHazard = c.hasTag("hazard") || c.hasTag("curse");
            const bool isTreasure = c.hasTag("treasure") || c.hasTag("relic");

            if (isLocked) {
                r.drawRoundedRect(x, y, w, h, radius, 0.08f, 0.10f, 0.14f, 0.42f * opacity, 4);
                r.drawRoundedRectOutline(x, y, w, h, radius, 0.52f, 0.60f, 0.72f, 0.92f * opacity, 2.0f, 4);
            } else if (isHazard) {
                r.drawRoundedRectOutline(x, y, w, h, radius, 0.86f, 0.20f, 0.22f, 0.92f * opacity, 2.0f, 4);
            } else if (isKey) {
                r.drawRoundedRectOutline(x, y, w, h, radius, 0.95f, 0.78f, 0.24f, 0.94f * opacity, 2.0f, 4);
            } else if (isWild) {
                r.drawRoundedRectOutline(x, y, w, h, radius, 0.28f, 0.84f, 0.94f, 0.94f * opacity, 2.0f, 4);
            } else if (isTreasure) {
                r.drawRoundedRectOutline(x, y, w, h, radius, 0.26f, 0.82f, 0.52f, 0.94f * opacity, 2.0f, 4);
            }

            // Stack tag pills neatly near bottom-center / lower band (with faceted LowPoly RPG icons)
            const float tagW = std::min(w - 6.0f, 56.0f);
            const float tagH = 15.0f;
            float tagY = c.stats.empty() ? (y + h - 19.0f) : (y + h - badgeH - badgeMargin - tagH - 3.0f);
            const float tagX = x + (w - tagW) * 0.5f;
            auto emitTagPill = [&](float rCol, float gCol, float bCol, const char* label, const char* iconName) {
                if (tagY < y + 18.0f) return;
                r.drawRoundedRect(tagX, tagY, tagW, tagH, 3.0f, rCol, gCol, bCol, 0.94f * opacity, 2);
                r.drawRoundedRectOutline(tagX, tagY, tagW, tagH, 3.0f, 0.98f, 0.94f, 0.84f, 0.68f * opacity, 1.0f, 2);
                const float iconSz = 11.5f;
                const float tw = static_cast<float>(std::strlen(label)) * 8.5f * 0.62f;
                const bool showIcon = (tagW >= iconSz + tw + 8.0f);
                if (showIcon) {
                    const float contentW = iconSz + 3.0f + tw;
                    const float startX = tagX + (tagW - contentW) * 0.5f;
                    LowPolyDeckGenerator::drawRpgIcon(r, iconName, startX, tagY + (tagH - iconSz) * 0.5f, iconSz, opacity);
                    eatsbits::ui::glyph::drawVectorText(r, label, startX + iconSz + 3.0f, tagY + 3.2f, 8.5f,
                                                        0.99f, 0.97f, 0.92f, opacity);
                } else {
                    eatsbits::ui::glyph::drawVectorText(r, label, tagX + (tagW - tw) * 0.5f, tagY + 3.2f, 8.5f,
                                                        0.99f, 0.97f, 0.92f, opacity);
                }
                tagY -= (tagH + 2.0f);
            };
            if (isLocked)   emitTagPill(0.24f, 0.29f, 0.38f, "LOCK", "lock");
            if (isKey)      emitTagPill(0.66f, 0.48f, 0.10f, "KEY", "key");
            if (isWild)     emitTagPill(0.12f, 0.48f, 0.62f, "WILD", "torch");
            if (isHazard)   emitTagPill(0.66f, 0.14f, 0.18f, "CURSE", "curse");
            if (isTreasure) emitTagPill(0.14f, 0.50f, 0.30f, "LOOT", "gem");
        }

        if (!c.stats.empty()) {
            const float maxBadgeW = std::max(28.0f, w - badgeMargin * 2.0f);
            const float by = y + h - badgeH - badgeMargin;
            if (auto it = c.stats.find("hp"); it != c.stats.end()) {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "HP %d", it->second);
                const float bw = std::clamp(eatsbits::ui::glyph::getVectorTextWidth(badgeFont, buf) + badgePadX * 2.0f,
                                            36.0f * badgeScale, maxBadgeW);
                drawBadge(x + badgeMargin, by, bw, badgeH, 0.62f, 0.14f, 0.16f, buf);
            }
            if (auto it = c.stats.find("attack"); it != c.stats.end()) {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "ATK %d", it->second);
                const float bw = std::clamp(eatsbits::ui::glyph::getVectorTextWidth(badgeFont, buf) + badgePadX * 2.0f,
                                            38.0f * badgeScale, maxBadgeW);
                drawBadge(x + w - bw - badgeMargin, by, bw, badgeH, 0.58f, 0.36f, 0.10f, buf);
            } else if (auto itD = c.stats.find("durability"); itD != c.stats.end()) {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "DUR %d", itD->second);
                const float bw = std::clamp(eatsbits::ui::glyph::getVectorTextWidth(badgeFont, buf) + badgePadX * 2.0f,
                                            38.0f * badgeScale, maxBadgeW);
                drawBadge(x + w - bw - badgeMargin, by, bw, badgeH, 0.16f, 0.38f, 0.56f, buf);
            }
        }
    };

    const bool isJokerCard = !showBack && c.hasTag("joker");
    const bool isRedJoker = (c.suit == Suit::Hearts || c.suit == Suit::Diamonds);

    // Fast GPU Texture Atlas path
    if (eatsbits::ui::isGpuBackend(r.getBackendType()) && CardTextureCache::instance().hasGpuAtlas()) {
        const auto& slot = showBack
            ? CardTextureCache::instance().getBackAtlasSlot(c.id)
            : (isJokerCard
                ? CardTextureCache::instance().getJokerAtlasSlot(isRedJoker)
                : CardTextureCache::instance().getAtlasSlot(c.suit, c.rank));
        const float cardRainExposure = (c.flipAngle > 0.05f || (c.rainFaceInitialized && c.faceUp != c.rainLastFaceUp))
            ? 0.0f
            : c.rainExposureSec;
        float rainSlipX = 0.0f;
        float rainSlipY = 0.0f;
        if (r.getRainIntensity() > 0.004f && opacity >= 0.99f) {
            updateCardRainInertia(c.id, baseX, baseY, baseW, baseH, c.angle, r.getShaderTime(), cardRainExposure, rainSlipX, rainSlipY);
        }
        r.drawTexturedRoundedRectGpu(x, y, w, h, radius, slot.u0, slot.v0, slot.u1, slot.v1, 1.0f, 1.0f, 1.0f, opacity, scratchDistort, condParam, cardRainExposure, rainSlipX, rainSlipY);

        drawCardOverlays();

    if (c.enshadedGlow || c.hasTag("selected")) {
            r.drawRoundedRectOutline(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, radius + 1.5f,
                                     pal.accentR, pal.accentG, pal.accentB, 0.98f, 2.6f, 4);
        } else if (wearLvl == CardWearLevel::Pristine) {
            r.drawRoundedRectOutline(x, y, w, h, radius, 0.22f, 0.18f, 0.14f, 0.85f, 1.2f, 4);
        }
        return;
    }

    const CardTexture* tex = showBack
        ? CardTextureCache::instance().getCardBackTexture(c.id)
        : (isJokerCard
            ? CardTextureCache::instance().getJokerTexture(isRedJoker)
            : CardTextureCache::instance().getCardTexture(c.suit, c.rank));

    if (tex && !tex->argb32.empty()) {
        int mipW = tex->width;
        int mipH = tex->height;
        const uint32_t* mipData = tex->getMipData(w, mipW, mipH);
        if (mipData) {
            r.drawTexturedRoundedRect(x, y, w, h, radius, mipData, mipW, mipH, opacity);
        }

        drawCardOverlays();

    if (c.enshadedGlow || c.hasTag("selected")) {
            r.drawRoundedRectOutline(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, radius + 1.5f,
                                     pal.accentR, pal.accentG, pal.accentB, 0.98f, 2.6f, 4);
        } else if (wearLvl == CardWearLevel::Pristine) {
            r.drawRoundedRectOutline(x, y, w, h, radius, 0.22f, 0.18f, 0.14f, 0.85f, 1.2f, 4);
        }
        return;
    }

    if (showBack) {
        // Zero-flush procedural card back (cream border + gradient inner panel + gold/cyan filigree frame + center sigil)
        r.drawRoundedRect(x, y, w, h, radius, 0.93f, 0.89f, 0.80f, 1.0f, 4);
        const float pad = std::max(3.5f, w * 0.065f);
        if (w > 2.0f * pad + 4.0f) {
            r.drawRoundedRectGradient(
                x + pad, y + pad, w - 2.0f * pad, h - 2.0f * pad, radius * 0.65f,
                pal.cardBackR0, pal.cardBackG0, pal.cardBackB0,
                pal.cardBackR1, pal.cardBackG1, pal.cardBackB1, 1.0f, 4
            );
            r.drawRoundedRectOutline(x + pad, y + pad, w - 2.0f * pad, h - 2.0f * pad,
                                     radius * 0.65f, pal.trimR, pal.trimG, pal.trimB, 0.78f, 1.2f, 4);
            const float pad2 = pad + std::max(3.0f, w * 0.045f);
            if (w > 2.0f * pad2 + 4.0f) {
                r.drawRoundedRectOutline(x + pad2, y + pad2, w - 2.0f * pad2, h - 2.0f * pad2,
                                         radius * 0.45f, pal.trimR, pal.trimG, pal.trimB, 0.42f, 1.0f, 4);
            }
            clockwork_ui::drawClockworkLogo(r, x + w * 0.5f, y + h * 0.5f, std::min(w * 0.28f, h * 0.20f), 0.0f);
        }
        r.drawRoundedRectOutline(x, y, w, h, radius, 0.15f, 0.12f, 0.09f, 0.85f, 1.2f, 4);
        return;
    }

    // 2. Warm Antique Parchment Cardstock Face
    r.drawRoundedRectGradient(x, y, w, h, radius,
                              0.98f, 0.96f, 0.90f,
                              0.92f, 0.88f, 0.79f, 1.0f, 4);

    const float inset = std::max(3.5f, w * 0.055f);
    if (w > 2.0f * inset + 6.0f) {
        r.drawRoundedRectOutline(x + inset, y + inset, w - 2.0f * inset, h - 2.0f * inset,
                                 radius * 0.6f, 0.78f, 0.72f, 0.62f, 0.45f, 1.0f, 4);
    }

    const bool red = isRedSuit(c.suit);
    const float sr = red ? 0.76f : 0.13f;
    const float sg = red ? 0.14f : 0.14f;
    const float sb = red ? 0.14f : 0.18f;

    if (scaleX > 0.35f) {
        const char* rStr = rankString(c.rank);
        const float fontH = baseW * 0.15f * scaleX;
        eatsbits::ui::glyph::drawVectorText(r, rStr, x + w * 0.09f, y + h * 0.055f, fontH, sr, sg, sb, 1.0f);
        drawSuitPip(r, c.suit, x + w * 0.15f, y + h * 0.22f, w * 0.072f, baseW * 0.072f, sr, sg, sb, 1.0f);

        eatsbits::ui::glyph::drawVectorText(r, rStr, x + w * 0.76f, y + h * 0.82f, fontH * 0.92f, sr, sg, sb, 0.90f);
        drawSuitPip(r, c.suit, x + w * 0.83f, y + h * 0.75f, w * 0.065f, baseW * 0.065f, sr, sg, sb, 0.90f);

        const int rk = static_cast<int>(c.rank);
        if (rk >= 11) {
            r.drawCircle(x + w * 0.5f, y + h * 0.52f, w * 0.27f, pal.trimR, pal.trimG, pal.trimB, 0.16f, 16);
            r.drawCircleOutline(x + w * 0.5f, y + h * 0.52f, w * 0.27f, pal.trimR, pal.trimG, pal.trimB, 0.65f, 1.3f, 16);
            drawSuitPip(r, c.suit, x + w * 0.5f, y + h * 0.54f, w * 0.18f, baseW * 0.18f, sr, sg, sb, 0.95f);
            float cyCrown = y + h * 0.33f;
            r.drawTriangle(x + w * 0.36f, cyCrown + 6.0f, x + w * 0.64f, cyCrown + 6.0f, x + w * 0.5f, cyCrown - 5.0f,
                           pal.trimR, pal.trimG, pal.trimB, 0.92f);
        } else if (c.rank == Rank::Ace) {
            r.drawCircle(x + w * 0.5f, y + h * 0.52f, w * 0.26f, pal.trimR, pal.trimG, pal.trimB, 0.14f, 16);
            drawSuitPip(r, c.suit, x + w * 0.5f, y + h * 0.52f, w * 0.23f, baseW * 0.23f, sr, sg, sb, 0.96f);
        } else {
            const float prX = w * 0.088f;
            const float prY = baseW * 0.088f;
            if (rk == 2 || rk == 3) {
                drawSuitPip(r, c.suit, x + w * 0.5f, y + h * 0.30f, prX, prY, sr, sg, sb, 0.90f);
                drawSuitPip(r, c.suit, x + w * 0.5f, y + h * 0.72f, prX, prY, sr, sg, sb, 0.90f);
                if (rk == 3) drawSuitPip(r, c.suit, x + w * 0.5f, y + h * 0.51f, prX, prY, sr, sg, sb, 0.90f);
            } else {
                drawSuitPip(r, c.suit, x + w * 0.34f, y + h * 0.30f, prX, prY, sr, sg, sb, 0.90f);
                drawSuitPip(r, c.suit, x + w * 0.66f, y + h * 0.30f, prX, prY, sr, sg, sb, 0.90f);
                drawSuitPip(r, c.suit, x + w * 0.34f, y + h * 0.72f, prX, prY, sr, sg, sb, 0.90f);
                drawSuitPip(r, c.suit, x + w * 0.66f, y + h * 0.72f, prX, prY, sr, sg, sb, 0.90f);
                if (rk >= 6) {
                    drawSuitPip(r, c.suit, x + w * 0.34f, y + h * 0.51f, prX, prY, sr, sg, sb, 0.90f);
                    drawSuitPip(r, c.suit, x + w * 0.66f, y + h * 0.51f, prX, prY, sr, sg, sb, 0.90f);
                }
                if (rk == 5 || rk == 7 || rk == 9) {
                    drawSuitPip(r, c.suit, x + w * 0.5f, y + h * (rk == 7 ? 0.40f : 0.51f), prX, prY, sr, sg, sb, 0.90f);
                }
                if (rk >= 8) {
                    drawSuitPip(r, c.suit, x + w * 0.5f, y + h * 0.38f, prX * 0.9f, prY * 0.9f, sr, sg, sb, 0.90f);
                    drawSuitPip(r, c.suit, x + w * 0.5f, y + h * 0.64f, prX * 0.9f, prY * 0.9f, sr, sg, sb, 0.90f);
                }
            }
        }
    }

    drawCardOverlays();

    if (c.enshadedGlow || c.hasTag("selected")) {
        r.drawRoundedRectOutline(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, radius + 1.5f,
                                 pal.accentR, pal.accentG, pal.accentB, 0.98f, 2.6f, 4);
    } else {
        r.drawRoundedRectOutline(x, y, w, h, radius, 0.22f, 0.18f, 0.14f, 0.85f, 1.2f, 4);
    }
}

void drawCarvedButton(
    eatsbits::ui::BatchRenderer2D& r,
    const HudButtonRect& b,
    bool hovered,
    bool highlighted,
    const ThemePalette& pal
) {
    if (SettingsManager::instance().settings().guiTheme == GuiThemeStyle::ClockworkEngine) {
        clockwork_ui::drawBrassButton(r, b.x, b.y, b.w, b.h, 4.0f, b.label, hovered, highlighted, 10.5f);
        if (b.iconId != VectorIconId::None) {
            constexpr float iconSize = 16.0f;
            const bool hasLabel = (b.label != nullptr && b.label[0] != '\0');
            float iconX = hasLabel ? (b.x + 6.0f) : (b.x + (b.w - iconSize) * 0.5f);
            float iconY = b.y + (b.h - iconSize) * 0.5f;
            const auto& cpal = clockwork_ui::palette();
            float iconR = (hovered || highlighted) ? cpal.furnaceCoreR : cpal.brassBrightR;
            float iconG = (hovered || highlighted) ? cpal.furnaceCoreG : cpal.brassBrightG;
            float iconB = (hovered || highlighted) ? cpal.furnaceCoreB : cpal.brassBrightB;
            VectorIconRenderer::instance().renderIcon(r, b.iconId, iconX, iconY, iconSize, iconSize, iconR, iconG, iconB, 1.0f);
        }
        if (b.id == BtnVariant) {
            // Flanking brass gears beside game variant, matching the clockwork mockup
            const auto& cpal = clockwork_ui::palette();
            clockwork_ui::drawGear(r, b.x - 7.0f, b.y + b.h * 0.5f, 9.0f, 7.0f, 4.5f, 8, 0.4f,
                                   cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.95f,
                                   cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 1.0f, 4, 2.5f);
            clockwork_ui::drawGear(r, b.x + b.w + 7.0f, b.y + b.h * 0.5f, 9.0f, 7.0f, 4.5f, 8, -0.4f,
                                   cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.95f,
                                   cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 1.0f, 4, 2.5f);
        }
        return;
    }

    const float bgBoost = hovered ? 0.08f : 0.0f;
    r.drawRoundedRectGradient(
        b.x, b.y, b.w, b.h, 5.0f,
        std::min(1.0f, pal.woodR0 + 0.06f + bgBoost),
        std::min(1.0f, pal.woodG0 + 0.05f + bgBoost),
        std::min(1.0f, pal.woodB0 + 0.04f + bgBoost),
        std::min(1.0f, pal.woodR1 + 0.02f + bgBoost),
        std::min(1.0f, pal.woodG1 + 0.02f + bgBoost),
        std::min(1.0f, pal.woodB1 + 0.02f + bgBoost),
        0.96f, 4
    );
    const float borderR = (hovered || highlighted) ? pal.accentR : pal.trimR;
    const float borderG = (hovered || highlighted) ? pal.accentG : pal.trimG;
    const float borderB = (hovered || highlighted) ? pal.accentB : pal.trimB;
    r.drawRoundedRectOutline(b.x, b.y, b.w, b.h, 5.0f, borderR, borderG, borderB,
                             (hovered || highlighted) ? 0.95f : 0.62f, (hovered || highlighted) ? 1.6f : 1.1f, 4);

    float textOffsetX = 10.0f;
    const bool hasLabel = (b.label != nullptr && b.label[0] != '\0');
    if (b.iconId != VectorIconId::None) {
        constexpr float iconSize = 16.0f;
        float iconX = hasLabel ? (b.x + 6.0f) : (b.x + (b.w - iconSize) * 0.5f);
        float iconY = b.y + (b.h - iconSize) * 0.5f;
        float iconR = (hovered || highlighted) ? pal.accentR : pal.trimR;
        float iconG = (hovered || highlighted) ? pal.accentG : pal.trimG;
        float iconB = (hovered || highlighted) ? pal.accentB : pal.trimB;
        VectorIconRenderer::instance().renderIcon(r, b.iconId, iconX, iconY, iconSize, iconSize, iconR, iconG, iconB, 1.0f);
        textOffsetX = 26.0f;
    }

    if (hasLabel) {
        float textW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, b.label);
        float textX = (b.w <= 38.0f || b.id == BtnVariant)
            ? (b.x + (b.w - textW) * 0.5f)
            : (b.x + textOffsetX);
        float textY = b.y + (b.h - 11.0f) * 0.5f;

        eatsbits::ui::glyph::drawVectorText(
            r, b.label, textX, textY, 10.5f,
            highlighted ? pal.accentR : 0.94f,
            highlighted ? pal.accentG : 0.90f,
            highlighted ? pal.accentB : 0.82f,
            1.0f
        );
    }
}

void drawMenuOrbButton(
    eatsbits::ui::BatchRenderer2D& r,
    const HudButtonRect& b,
    bool hovered,
    bool menuOpen,
    const ThemePalette& pal,
    const eatsbits::ui::LightSource2D& light
) {
    const float cx = b.x + b.w * 0.5f;
    const float cy = b.y + b.h * 0.5f;
    const float radius = b.w * 0.5f;

    if (SettingsManager::instance().settings().guiTheme == GuiThemeStyle::ClockworkEngine) {
        clockwork_ui::drawClockworkMenuOrb(r, cx, cy, radius, hovered, menuOpen, 0.0f);
        return;
    }

    const float alpha = (hovered || menuOpen) ? 0.95f : 0.42f;

    r.drawCircleDropShadow(cx, cy, radius, 4.0f, light, alpha * 0.45f);
    r.drawCircle(cx, cy, radius,
                 pal.woodR0 + 0.08f, pal.woodG0 + 0.06f, pal.woodB0 + 0.05f,
                 alpha, 24);

    const float rimR = hovered ? 1.0f : (menuOpen ? pal.accentR : pal.trimR);
    const float rimG = hovered ? 1.0f : (menuOpen ? pal.accentG : pal.trimG);
    const float rimB = hovered ? 1.0f : (menuOpen ? pal.accentB : pal.trimB);

    r.drawCircleOutline(cx, cy, radius, rimR, rimG, rimB, alpha, (hovered || menuOpen) ? 1.8f : 1.2f, 24);

    if (menuOpen) {
        // Draw crisp 'X' close indicator when menu is pinned/toggled on
        const float xSize = radius * 0.38f;
        r.drawLine(cx - xSize, cy - xSize, cx + xSize, cy + xSize, rimR, rimG, rimB, alpha, 2.2f);
        r.drawLine(cx - xSize, cy + xSize, cx + xSize, cy - xSize, rimR, rimG, rimB, alpha, 2.2f);
    } else {
        // SolEngine Clockwork 'S' insignia
        const float fontSize = radius * 0.75f;
        const float txtW = eatsbits::ui::glyph::getVectorTextWidth(fontSize, "S");
        // Subtle drop shadow
        eatsbits::ui::glyph::drawVectorText(
            r, "S", cx - txtW * 0.5f + 1.0f, cy - fontSize * 0.5f + 1.0f, fontSize,
            0.0f, 0.0f, 0.0f, alpha * 0.65f
        );
        // Foreground glyph
        eatsbits::ui::glyph::drawVectorText(
            r, "S", cx - txtW * 0.5f, cy - fontSize * 0.5f, fontSize,
            rimR, rimG, rimB, alpha
        );
    }
}

void drawStaticTableChrome(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireBoard& board,
    float width,
    float height,
    const ThemePalette& pal,
    const eatsbits::ui::LightSource2D& light
) {
    // 1. Physically Lit Procedural Playfield spanning 100% of the display
    ProceduralBackgroundSystem::instance().renderBackground(
        r, 0.0f, 0.0f, width, height, board.tableThemeSlug(), light, board.seed()
    );

    r.drawDustSpecks(0.0f, 0.0f, width, height, 36, board.seed(), pal.trimR, pal.trimG, pal.trimB, 0.12f);

    // Subtle table perimeter border
    r.drawRoundedRectOutline(0.0f, 0.0f, width, height, 0.0f, pal.trimR, pal.trimG, pal.trimB, 0.35f, 1.5f, 0);

    // 2. Recessed Empty Pile Wells & Foundation Runes
    const auto* profMark = SettingsManager::instance().getGameProfile(board.activeGameDef().id);
    const bool showMarkings = (profMark && profMark->showTableMarkings)
        ? *profMark->showTableMarkings
        : SettingsManager::instance().settings().showTableMarkings;
    if (showMarkings) {
        const float cw = board.cardWidth();
        const float ch = board.cardHeight();
        const float wellRadius = std::max(5.0f, cw * 0.08f);

        // Blend directly into the background texture as if dyed/painted on the table
        r.setBlendMode(eatsbits::ui::BlendMode::Multiply);

        const auto& piles = board.piles();
        for (size_t pIdx = 0; pIdx < piles.size(); ++pIdx) {
            const Pile& p = piles[pIdx];
            if (p.x < -500.0f || !p.showSlot) continue;
            ScopedCardRotation slotRotGuard(r, p.angle, p.x + cw * 0.5f, p.y + ch * 0.5f);
            r.drawRoundedRect(p.x, p.y, cw, ch, wellRadius, 0.0f, 0.0f, 0.0f, 0.25f, 4);
            r.drawRoundedRectOutline(p.x, p.y, cw, ch, wellRadius, pal.trimR, pal.trimG, pal.trimB, 0.40f, 1.2f, 4);

            if (p.type == PileType::Foundation) {
                Suit foundationSuit = static_cast<Suit>(p.index % 4);
                drawSuitPip(r, foundationSuit, p.x + cw * 0.5f, p.y + ch * 0.5f, cw * 0.18f, cw * 0.18f,
                            pal.trimR, pal.trimG, pal.trimB, 0.32f);
            } else if (p.type == PileType::Stock) {
                r.drawCircleOutline(p.x + cw * 0.5f, p.y + ch * 0.5f, cw * 0.20f,
                                    pal.trimR, pal.trimG, pal.trimB, 0.40f, 2.0f, 16);
            }
        }

        r.setBlendMode(eatsbits::ui::BlendMode::Normal);
    }
}

void drawTransportBar(
    eatsbits::ui::BatchRenderer2D& r,
    float width,
    float height,
    const AutoPlayController& controller,
    const std::vector<HudButtonRect>& buttons,
    int hoveredBtnId,
    const ThemePalette& pal,
    const eatsbits::ui::LightSource2D& light,
    bool copyFeedbackActive = false,
    bool scrubberHovered = false
) {
    (void)height;
    if (buttons.empty() || !controller.isActive()) return;

    const float barX = buttons.front().x - 12.0f;
    const float barY = buttons.front().y - 5.0f;
    const float barW = (buttons.back().x + buttons.back().w + 12.0f) - barX;
    const float barH = 42.0f;

    const TransportScrubberRect scrubber = computeTransportScrubberRect(buttons, controller);

    // Status Banner above transport bar (and above scrubber when visible)
    const float bannerH = 26.0f;
    const float bannerW = std::max(barW, 380.0f);
    const float bannerX = (width - bannerW) * 0.5f;
    const float bannerY = scrubber.visible ? (scrubber.trackY - bannerH - 10.0f) : (barY - bannerH - 8.0f);

    // 1. Draw Banner
    r.drawRoundedRectGradient(
        bannerX, bannerY, bannerW, bannerH, 6.0f,
        pal.woodR0 * 0.4f + 0.04f, pal.woodG0 * 0.4f + 0.04f, pal.woodB0 * 0.4f + 0.04f,
        pal.woodR1 * 0.3f + 0.02f, pal.woodG1 * 0.3f + 0.02f, pal.woodB1 * 0.3f + 0.02f,
        0.94f, 4
    );
    const float outlineR = controller.isHistoryMode() ? pal.trimR : pal.accentR;
    const float outlineG = controller.isHistoryMode() ? pal.trimG : pal.accentG;
    const float outlineB = controller.isHistoryMode() ? pal.trimB : pal.accentB;
    r.drawRoundedRectOutline(bannerX, bannerY, bannerW, bannerH, 6.0f,
                             outlineR, outlineG, outlineB, 0.88f, 1.4f, 4);

    std::string status = copyFeedbackActive ? "Copied to Clipboard!" : controller.getStatusText();
    if (!copyFeedbackActive) {
        std::string moveDesc = controller.getCurrentMoveDescription();
        if (!moveDesc.empty() && (controller.isPlaying() || controller.isHistoryMode())) {
            status += " [" + moveDesc + "]";
        }
    }
    float textW = eatsbits::ui::glyph::getVectorTextWidth(11.0f, status.c_str());
    float textX = bannerX + (bannerW - textW) * 0.5f;
    float textY = bannerY + (bannerH - 11.0f) * 0.5f;
    eatsbits::ui::glyph::drawVectorText(r, status.c_str(), textX, textY, 11.0f,
                                        pal.accentR, pal.accentG, pal.accentB, 1.0f);

    // 1b. Draw Timeline Scrubber
    if (scrubber.visible) {
        const size_t total = controller.totalMoves();
        const float t = (total > 0)
            ? std::clamp(static_cast<float>(controller.currentMoveIndex()) / static_cast<float>(total), 0.0f, 1.0f)
            : 0.0f;

        // Scrubber pill backing
        r.drawRoundedRect(
            barX + 4.0f, scrubber.trackY - 6.0f, barW - 8.0f, 16.0f, 6.0f,
            pal.woodR1 * 0.45f + 0.03f, pal.woodG1 * 0.45f + 0.03f, pal.woodB1 * 0.45f + 0.03f,
            0.88f, 4
        );
        // Track groove
        r.drawRoundedRect(
            scrubber.trackX, scrubber.trackY, scrubber.trackW, scrubber.trackH, 2.0f,
            0.10f, 0.09f, 0.08f, 0.88f, 3
        );
        // Filled progress
        const float fillW = scrubber.trackW * t;
        if (fillW > 1.0f) {
            r.drawRoundedRect(
                scrubber.trackX, scrubber.trackY, fillW, scrubber.trackH, 2.0f,
                pal.accentR, pal.accentG, pal.accentB, 0.92f, 3
            );
        }
        // Optional marker separating player history from solver moves
        const size_t histCnt = controller.historyMoveCount();
        if (!controller.isHistoryMode() && histCnt > 0 && histCnt < total) {
            const float splitX = scrubber.trackX + scrubber.trackW * (static_cast<float>(histCnt) / static_cast<float>(total));
            r.drawLine(splitX, scrubber.trackY - 2.5f, splitX, scrubber.trackY + scrubber.trackH + 2.5f,
                       pal.trimR, pal.trimG, pal.trimB, 0.85f, 1.5f);
        }
        // Brass thumb knob
        const float thumbX = scrubber.trackX + fillW;
        const float thumbY = scrubber.trackY + scrubber.trackH * 0.5f;
        const float thumbR = scrubberHovered ? 6.2f : 5.0f;
        r.drawCircle(thumbX, thumbY, thumbR + 1.0f, pal.woodR1 * 0.25f, pal.woodG1 * 0.25f, pal.woodB1 * 0.25f, 0.85f, 12);
        r.drawCircle(thumbX, thumbY, thumbR, pal.accentR, pal.accentG, pal.accentB, 1.0f, 12);
    }

    // 2. Draw Transport Bar
    r.drawRectDropShadow(barX, barY, barW, barH, 8.0f, 10.0f, light, 0.5f);
    r.drawRoundedRectGradient(
        barX, barY, barW, barH, 8.0f,
        pal.woodR0 + 0.06f, pal.woodG0 + 0.05f, pal.woodB0 + 0.04f,
        pal.woodR1 + 0.03f, pal.woodG1 + 0.03f, pal.woodB1 + 0.02f,
        0.98f, 4
    );
    r.drawRoundedRectOutline(barX, barY, barW, barH, 8.0f,
                             pal.trimR, pal.trimG, pal.trimB, 0.90f, 1.5f, 4);

    // 3. Draw Buttons
    const auto& fxCfg = SettingsManager::instance().settings().autoPlayProfile(controller.activeContext());
    const int fxActiveCount =
        (fxCfg.fxOutline ? 1 : 0) +
        (fxCfg.fxDim ? 1 : 0) +
        (fxCfg.fxParticles ? 1 : 0) +
        (fxCfg.fxZoomPan ? 1 : 0) +
        (fxCfg.fxRuleNotes ? 1 : 0);
    const bool fxAnyActive = fxCfg.fxEnabled && (fxActiveCount > 0);
    const bool fxPartial = fxCfg.fxEnabled && (fxActiveCount > 0 && fxActiveCount < 5);

    for (const auto& b : buttons) {
        bool hov = (hoveredBtnId == b.id);
        if (b.id == BtnAutoPlayFxToggle) {
            drawCarvedButton(r, b, hov, fxAnyActive, pal);
            if (fxPartial) {
                // Subtle amber dot in top-right corner indicates customized subset of FX is active
                r.drawCircle(b.x + b.w - 5.5f, b.y + 5.5f, 2.3f,
                             pal.accentR, pal.accentG, pal.accentB, 0.95f, 8);
            } else if (!fxAnyActive) {
                // Subtle diagonal dim strike across the FX badge when all FX are off
                r.drawLine(b.x + 7.0f, b.y + b.h - 7.0f, b.x + b.w - 7.0f, b.y + 7.0f,
                           pal.trimR * 0.65f, pal.trimG * 0.65f, pal.trimB * 0.65f, 0.55f, 1.3f);
            }
            continue;
        }
        if (b.id == BtnCopyMoves) {
            HudButtonRect copyBtn = b;
            if (copyFeedbackActive) {
                copyBtn.iconId = VectorIconId::Check;
            }
            drawCarvedButton(r, copyBtn, hov, copyFeedbackActive, pal);
            continue;
        }
        if (b.id == BtnAutoPlayFxMenu || b.id == BtnCopyMovesMenu) {
            drawCarvedButton(r, b, hov, false, pal);
            // Crisp upward chevron (^) centered inside the 16px split-menu half
            const float cx = b.x + b.w * 0.5f;
            const float cy = b.y + b.h * 0.5f;
            const float chevR = hov ? pal.accentR : pal.trimR;
            const float chevG = hov ? pal.accentG : pal.trimG;
            const float chevB = hov ? pal.accentB : pal.trimB;
            r.drawLine(cx - 3.6f, cy + 2.0f, cx, cy - 2.2f, chevR, chevG, chevB, 0.95f, 1.6f);
            r.drawLine(cx, cy - 2.2f, cx + 3.6f, cy + 2.0f, chevR, chevG, chevB, 0.95f, 1.6f);
            // Hairline separator on the shared split seam
            r.drawLine(b.x, b.y + 4.0f, b.x, b.y + b.h - 4.0f,
                       pal.trimR, pal.trimG, pal.trimB, 0.45f, 1.0f);
            continue;
        }
        bool hi = (b.id == BtnPlayPause && controller.isPlaying()) ||
                  (b.id == BtnGuidedToggle && controller.isGuidedMode()) ||
                  (b.id == BtnRewindBranch);
        drawCarvedButton(r, b, hov, hi, pal);
    }
}

} // namespace

bool computeReplayHighlightBounds(const SolitaireBoard& board, const ReplayHighlight& h,
                                  float& outX, float& outY, float& outW, float& outH) noexcept;

void drawReplayCommentaryCaption(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireBoard& board,
    const AutoPlayController& controller,
    float width,
    float height,
    const ThemePalette& pal,
    const eatsbits::ui::LightSource2D& light
) {
    if (!controller.isActive() && !controller.hasDirectorRuleHint()) return;

    const bool hasNudge = !controller.nudgeText().empty();
    const ReplayNote* note = controller.activeNote();
    const bool hasAuthoredNote = (note != nullptr && !note->text.empty());

    std::string autoRuleText;
    if (controller.hasDirectorRuleHint()) {
        autoRuleText = controller.activeAutoRuleNote();
    } else if (!hasNudge && !hasAuthoredNote && !controller.isHistoryMode() &&
        controller.state() != AutoPlayState::Completed &&
        controller.state() != AutoPlayState::Solving &&
        controller.state() != AutoPlayState::Failed) {
        const auto& fxCfg = SettingsManager::instance().settings().autoPlayProfile(controller.activeContext());
        if (fxCfg.fxEnabled && fxCfg.fxRuleNotes) {
            autoRuleText = controller.activeAutoRuleNote();
        }
    }
    const bool isAutoRuleHint = !hasNudge && !hasAuthoredNote && !autoRuleText.empty();
    if (!hasNudge && !hasAuthoredNote && !isAutoRuleHint) return;

    const std::string& captionText = hasNudge ? controller.nudgeText()
        : (hasAuthoredNote ? note->text : autoRuleText);

    // Smooth entrance, attention pulse, reading-hold progress, and exit fade for auto-play hints
    float animAlpha = 1.0f;
    float animSlideY = 0.0f;
    float pulseWave = 0.0f;
    bool showReadBar = false;
    float readBarFrac = 1.0f;
    if (isAutoRuleHint) {
        const float age = controller.activeAutoRuleNoteAge();
        const float inT = std::clamp(age / 0.28f, 0.0f, 1.0f);
        const float invIn = 1.0f - inT;
        const float easeIn = 1.0f - invIn * invIn * invIn;
        animSlideY = (1.0f - easeIn) * 10.0f;

        float outAlpha = 1.0f;
        if (controller.isPlaying() && !controller.isHintHolding()) {
            const float prog = controller.moveProgress();
            if (prog > 0.86f) {
                outAlpha = std::clamp((1.0f - prog) / 0.14f, 0.0f, 1.0f);
            }
        }
        animAlpha = easeIn * outAlpha;
        if (animAlpha <= 0.005f) return;

        if (age < 0.85f) {
            pulseWave = std::sin(std::clamp(age / 0.85f, 0.0f, 1.0f) * 3.14159265f);
        }
        if ((controller.isPlaying() || controller.hasDirectorRuleHint()) && controller.isHintHolding()) {
            showReadBar = true;
            readBarFrac = controller.hintHoldProgress();
        }
    }

    // Scale proportionally with viewport & card size so notes are identical visual size at 1080p and 4K
    const float vpScale = std::min(width / 1920.0f, height / 1080.0f);
    const float cardScale = (board.cardWidth() > 1.0f) ? (board.cardWidth() / 110.0f) : vpScale;
    const float s = std::clamp(vpScale * 0.72f + cardScale * 0.28f, 0.72f, 2.8f);

    const float fontSize = 15.5f * s;
    const float padX = 18.0f * s;
    const float padTop = 14.0f * s;
    const float padBot = 16.0f * s;
    const float stripH = 14.0f * s; // Top Post-it adhesive strip
    const float foldSz = 16.0f * s; // Bottom-right folded corner
    const float lineH = fontSize * 1.48f;
    // Squarer sticky-note width so notes flow across 3-5 airy lines instead of cramming into 2 wide lines
    const float maxBoxW = std::min(300.0f * s, std::max(180.0f * s, width - 36.0f * s));
    const float minBoxW = std::min(220.0f * s, maxBoxW);
    const float maxTextW = std::max(80.0f * s, maxBoxW - padX * 2.0f);

    // Ensure "Stock:" always begins on a new line when combined with other text (e.g. "Goal: ... Stock: ...")
    std::string formattedCaption = captionText;
    {
        size_t stockPos = formattedCaption.find("Stock:");
        while (stockPos != std::string::npos) {
            if (stockPos > 0 && formattedCaption[stockPos - 1] != '\n') {
                size_t trimStart = stockPos;
                while (trimStart > 0 && formattedCaption[trimStart - 1] == ' ') --trimStart;
                // Also strip legacy separator dashes right before "Stock:"
                if (trimStart >= 3 &&
                    static_cast<unsigned char>(formattedCaption[trimStart - 3]) == 0xE2 &&
                    static_cast<unsigned char>(formattedCaption[trimStart - 2]) == 0x80 &&
                    static_cast<unsigned char>(formattedCaption[trimStart - 1]) == 0x94) {
                    trimStart -= 3;
                    while (trimStart > 0 && formattedCaption[trimStart - 1] == ' ') --trimStart;
                } else if (trimStart > 0 && formattedCaption[trimStart - 1] == '-') {
                    --trimStart;
                    while (trimStart > 0 && formattedCaption[trimStart - 1] == ' ') --trimStart;
                }
                if (trimStart > 0 && formattedCaption[trimStart - 1] != '\n') {
                    formattedCaption.replace(trimStart, stockPos - trimStart, "\n");
                    stockPos = trimStart + 1;
                }
            }
            stockPos = formattedCaption.find("Stock:", stockPos + 6);
        }
    }

    // Word-wrap into lines respecting explicit '\n' line breaks
    std::vector<std::string> lines;
    size_t segStart = 0;
    while (segStart <= formattedCaption.size()) {
        size_t nl = formattedCaption.find('\n', segStart);
        const bool hasNl = (nl != std::string::npos);
        std::string_view seg = hasNl
            ? std::string_view(formattedCaption).substr(segStart, nl - segStart)
            : std::string_view(formattedCaption).substr(segStart);
        std::string curLine;
        size_t pos = 0;
        while (pos < seg.size()) {
            while (pos < seg.size() && seg[pos] == ' ') ++pos;
            if (pos >= seg.size()) break;
            size_t end = seg.find(' ', pos);
            if (end == std::string_view::npos) end = seg.size();
            std::string word(seg.substr(pos, end - pos));
            pos = end;

            std::string cand = curLine.empty() ? word : (curLine + " " + word);
            if (!curLine.empty() && eatsbits::ui::glyph::getVectorTextWidth(fontSize, cand.c_str()) > maxTextW) {
                lines.push_back(std::move(curLine));
                curLine = std::move(word);
            } else {
                curLine = std::move(cand);
            }
        }
        if (!curLine.empty()) lines.push_back(std::move(curLine));
        if (!hasNl) break;
        segStart = nl + 1;
    }
    if (lines.empty()) return;

    // Detect if this caption explains a rule that benefits from a Help-Sidebar-style visual cue
    const auto& captionDef = board.activeGameDef();
    const bool showRuleCue = !hasNudge && (
        formattedCaption.find("Tableau:") != std::string::npos ||
        formattedCaption.find("Empty tableau:") != std::string::npos ||
        formattedCaption.find("Foundation:") != std::string::npos ||
        formattedCaption.find("Stock:") != std::string::npos ||
        formattedCaption.find("Goal:") != std::string::npos
    );
    const float cueStripH = showRuleCue ? 26.0f : 0.0f;

    float widestLine = 0.0f;
    for (const auto& l : lines) {
        widestLine = std::max(widestLine, eatsbits::ui::glyph::getVectorTextWidth(fontSize, l.c_str()));
    }
    const float boxW = std::clamp(widestLine + padX * 2.0f, minBoxW, maxBoxW);
    const float extraBarH = showReadBar ? (8.0f * s) : 0.0f;
    const float contentH = static_cast<float>(lines.size()) * lineH - (lineH - fontSize) * 0.45f;
    const float boxH = std::max(108.0f * s, stripH + padTop + cueStripH + contentH + padBot + extraBarH);

    // Default anchor: centered above the transport banner
    float boxX = (width - boxW) * 0.5f;
    float boxY = height - 122.0f * s - board.safeBottom() - boxH;

    // Contextual Positioning:
    // 1) If the note (or active auto-demo step) has explicit ReplayHighlight regions, anchor to their union bounding box.
    // 2) Otherwise, anchor to the midpoint of the active move's source -> destination arc.
    bool anchoredToHighlights = false;
    const auto& captionHighlights = controller.activeHighlights();
    if (!hasNudge && !captionHighlights.empty()) {
        float uMinX = 1e9f, uMinY = 1e9f, uMaxX = -1e9f, uMaxY = -1e9f;
        for (const auto& h : captionHighlights) {
            float hx = 0.0f, hy = 0.0f, hw = 0.0f, hh = 0.0f;
            if (computeReplayHighlightBounds(board, h, hx, hy, hw, hh) && hw > 0.0f && hh > 0.0f) {
                uMinX = std::min(uMinX, hx);
                uMinY = std::min(uMinY, hy);
                uMaxX = std::max(uMaxX, hx + hw);
                uMaxY = std::max(uMaxY, hy + hh);
                anchoredToHighlights = true;
            }
        }
        if (anchoredToHighlights) {
            const float uCx = (uMinX + uMaxX) * 0.5f;
            const float gap = 18.0f * s;
            boxX = uCx - boxW * 0.5f;
            if (uMinY - gap - boxH >= 52.0f * s) {
                boxY = uMinY - gap - boxH;
            } else {
                boxY = uMaxY + gap;
            }
        }
    }

    const SolverMove* mv = anchoredToHighlights
        ? nullptr
        : (controller.hasDirectorRuleHint() ? controller.peekDirectorHintMove() : controller.peekCurrentOrNextMove());
    const auto& piles = board.piles();
    if (mv && mv->fromPile < piles.size()) {
        const float cw = board.cardWidth();
        const float ch = board.cardHeight();
        const Pile& sp = piles[mv->fromPile];
        float sx = sp.x + cw * 0.5f;
        float sy = sp.y + ch * 0.5f;
        if (!sp.cards.empty()) {
            const size_t idx = std::min<size_t>(mv->cardIndex, sp.cards.size() - 1);
            sx = sp.cards[idx].x + cw * 0.5f;
            sy = sp.cards[idx].y + ch * 0.5f;
        }

        float dx = sx;
        float dy = sy;
        if (mv->toPile < piles.size() && mv->action != SolverMove::Action::ClickCard) {
            const Pile& dp = piles[mv->toPile];
            dx = dp.x + cw * 0.5f;
            dy = dp.y + ch * 0.5f;
            if (!dp.cards.empty()) {
                dx = dp.cards.back().x + cw * 0.5f;
                dy = dp.cards.back().y + ch * 0.5f;
            }
        }

        const float mx = (sx + dx) * 0.5f;
        const float my = (sy + dy) * 0.5f;
        const float vx = dx - sx;
        const float vy = dy - sy;
        const float vlen = std::hypot(vx, vy);

        // Offset perpendicularly away from the move vector (preferring above the flight arc)
        float nx = 0.0f;
        float ny = -1.0f;
        if (vlen > 12.0f * s) {
            nx = -vy / vlen;
            ny = vx / vlen;
            if (ny > 0.15f) {
                nx = -nx;
                ny = -ny;
            }
        }

        const float offsetDist = std::max(54.0f * s, ch * 0.55f) + boxH * 0.45f;
        boxX = mx + nx * offsetDist - boxW * 0.5f;
        boxY = my + ny * offsetDist - boxH * 0.5f;

        // If pushed too close to the top edge, flip to the opposite side of the arc
        if (boxY < 52.0f * s) {
            boxX = mx - nx * offsetDist - boxW * 0.5f;
            boxY = my - ny * offsetDist - boxH * 0.5f;
        }
    }

    const float marginX = 18.0f * s;
    const float minY = 52.0f * s;
    const float maxY = std::max(minY, height - 118.0f * s - board.safeBottom() - boxH);
    boxX = std::clamp(boxX, marginX, std::max(marginX, width - boxW - marginX));
    boxY = std::clamp(boxY, minY, maxY) + animSlideY * s;

    // Theme-harmonized warm pastel Post-it paper palette
    float topR = hasNudge ? 0.99f : (0.985f * 0.90f + pal.trimR * 0.10f);
    float topG = hasNudge ? 0.85f : (0.945f * 0.90f + pal.trimG * 0.10f);
    float topB = hasNudge ? 0.78f : (0.755f * 0.90f + pal.trimB * 0.10f);
    float botR = hasNudge ? 0.95f : (0.940f * 0.90f + pal.trimR * 0.10f);
    float botG = hasNudge ? 0.76f : (0.880f * 0.90f + pal.trimG * 0.10f);
    float botB = hasNudge ? 0.67f : (0.630f * 0.90f + pal.trimB * 0.10f);

    const float stripR = topR * 0.92f;
    const float stripG = topG * 0.90f;
    const float stripB = topB * 0.86f;

    const float borderR = topR * 0.62f;
    const float borderG = topG * 0.56f;
    const float borderB = topB * 0.44f;

    const float inkR = 0.15f;
    const float inkG = 0.12f;
    const float inkB = 0.09f;

    // Soft arrival glow halo for newly displayed auto-play hints
    if (pulseWave > 0.01f) {
        r.drawRoundedRectOutline(
            boxX - 3.0f * s, boxY - 3.0f * s, boxW + 6.0f * s, boxH + 6.0f * s, 5.0f * s,
            pal.accentR, pal.accentG, pal.accentB, 0.34f * pulseWave * animAlpha, 3.5f * s, 4
        );
    }

    // Soft tactile paper drop shadow
    r.drawRectDropShadow(boxX, boxY + 2.0f * s, boxW, boxH, 10.0f * s, 14.0f * s, light, 0.46f * animAlpha);

    // Sticky note paper body (subtle paper gradient)
    const float paperRadius = 3.0f * s;
    r.drawRoundedRectGradient(
        boxX, boxY, boxW, boxH, paperRadius,
        topR, topG, topB,
        botR, botG, botB,
        0.98f * animAlpha, 3
    );

    // Subtle top adhesive band
    r.drawRect(boxX + 1.0f * s, boxY + 1.0f * s, boxW - 2.0f * s, stripH,
               stripR, stripG, stripB, 0.72f * animAlpha);
    r.drawLine(boxX + 1.0f * s, boxY + stripH + 1.0f * s,
               boxX + boxW - 1.0f * s, boxY + stripH + 1.0f * s,
               borderR, borderG, borderB, 0.22f * animAlpha, std::max(1.0f, 1.0f * s));

    // Crisp paper edge outline
    r.drawRoundedRectOutline(boxX, boxY, boxW, boxH, paperRadius,
                             borderR, borderG, borderB, 0.55f * animAlpha, std::max(1.0f, 1.25f * s), 3);

    // Tactile folded bottom-right corner crease
    const float fx1 = boxX + boxW;
    const float fy1 = boxY + boxH;
    const float fx0 = fx1 - foldSz;
    const float fy0 = fy1 - foldSz;
    // Recessed corner shadow behind the curl
    r.drawTriangle(fx0, fy1, fx1, fy0, fx1, fy1,
                   borderR * 0.55f, borderG * 0.52f, borderB * 0.48f, 0.45f * animAlpha);
    // Turned-up inner paper triangle
    r.drawTriangle(fx0, fy1, fx1, fy0, fx0, fy0,
                   std::min(1.0f, topR * 1.02f), std::min(1.0f, topG * 1.01f), std::min(1.0f, topB * 1.03f),
                   0.92f * animAlpha);
    r.drawLine(fx0, fy1, fx1, fy0, borderR, borderG, borderB, 0.42f * animAlpha, std::max(1.0f, 1.0f * s));

    // Optional Help-Sidebar-style visual rule cues tucked neatly above the caption text
    const float bodyTop = boxY + stripH + padTop;
    if (showRuleCue) {
        vector_icon::drawGameRuleStrip(
            r, captionDef, boxX + padX, bodyTop, std::max(80.0f, boxW - padX * 2.0f),
            pal.accentR, pal.accentG, pal.accentB,
            pal.trimR, pal.trimG, pal.trimB,
            0.92f * animAlpha,
            nullptr,
            false
        );
    }

    // Vertically centered espresso-ink text inside the note body
    const float textTop = bodyTop + cueStripH;
    const float bodyAvailH = std::max(contentH, boxH - stripH - padTop - cueStripH - padBot - extraBarH);
    float ty = textTop + (bodyAvailH - contentH) * 0.5f;
    for (const auto& line : lines) {
        eatsbits::ui::glyph::drawVectorText(
            r, line.c_str(), boxX + padX, ty, fontSize,
            inkR, inkG, inkB, 0.96f * animAlpha
        );
        ty += lineH;
    }

    // Reading-hold progress bar tucked cleanly along the bottom edge (left of the folded corner)
    if (showReadBar) {
        const float barPad = padX;
        const float barW = std::max(0.0f, boxW - barPad - foldSz - 8.0f * s);
        const float barH = std::max(2.5f, 3.0f * s);
        const float barX = boxX + barPad;
        const float barY = boxY + boxH - 10.0f * s;
        r.drawRoundedRect(barX, barY, barW, barH, barH * 0.5f,
                          borderR, borderG, borderB, 0.24f * animAlpha, 2);
        if (readBarFrac > 0.005f) {
            r.drawRoundedRect(barX, barY, barW * readBarFrac, barH, barH * 0.5f,
                              pal.accentR * 0.85f, pal.accentG * 0.72f, pal.accentB * 0.55f, 0.88f * animAlpha, 2);
        }
    }
}

struct HelpSidebarRect {
    float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
    float closeX{0.0f}, closeY{0.0f}, closeW{24.0f}, closeH{24.0f};
    float showMeX{0.0f}, showMeY{0.0f}, showMeW{78.0f}, showMeH{22.0f};
    float fontIncX{0.0f}, fontIncY{0.0f}, fontIncW{24.0f}, fontIncH{22.0f};
    float fontDecX{0.0f}, fontDecY{0.0f}, fontDecW{24.0f}, fontDecH{22.0f};
    float tabX{0.0f}, tabY{0.0f}, tabW{0.0f}, tabH{0.0f};
    float openTabX{0.0f}, openTabY{0.0f}, openTabW{0.0f}, openTabH{0.0f};
    HelpDrawerEdge edge{HelpDrawerEdge::Right};
    bool isBottomSheet{false};
};

HelpDrawerEdge resolveHelpDrawerEdge(float width, float height) noexcept {
    const auto& s = SettingsManager::instance().settings();
    if (s.helpDrawerSameOrientation) {
        return s.helpDrawerLandscapeEdge;
    }
    const bool isPortrait = (height > width);
    return isPortrait ? s.helpDrawerPortraitEdge : s.helpDrawerLandscapeEdge;
}

HelpDrawerEdge nearestHelpDrawerEdge(float width, float height, float mx, float my) noexcept {
    const float w = std::max(1.0f, width);
    const float h = std::max(1.0f, height);
    const float dLeft = std::clamp(mx / w, 0.0f, 1.0f);
    const float dRight = std::clamp((w - mx) / w, 0.0f, 1.0f);
    const float dTop = std::clamp(my / h, 0.0f, 1.0f);
    const float dBottom = std::clamp((h - my) / h, 0.0f, 1.0f);
    float best = dLeft;
    HelpDrawerEdge edge = HelpDrawerEdge::Left;
    if (dRight < best) { best = dRight; edge = HelpDrawerEdge::Right; }
    if (dTop < best) { best = dTop; edge = HelpDrawerEdge::Top; }
    if (dBottom < best) { edge = HelpDrawerEdge::Bottom; }
    return edge;
}

HelpSidebarRect computeHelpSidebarRectForEdge(float width, float height, HelpDrawerEdge edge) noexcept {
    HelpSidebarRect r{};
    r.edge = edge;
    r.isBottomSheet = (edge == HelpDrawerEdge::Top || edge == HelpDrawerEdge::Bottom);

    if (edge == HelpDrawerEdge::Left || edge == HelpDrawerEdge::Right) {
        r.w = std::clamp(width * 0.34f, 240.0f, std::min(350.0f, std::max(240.0f, width - 36.0f)));
        r.h = std::max(220.0f, height - 96.0f);
        r.y = 48.0f;
        r.x = (edge == HelpDrawerEdge::Right) ? (width - r.w) : 0.0f;

        r.tabW = 28.0f;
        r.tabH = 64.0f;
        r.tabY = std::clamp((height - r.tabH) * 0.5f, 48.0f, std::max(48.0f, height - r.tabH - 48.0f));
        r.tabX = (edge == HelpDrawerEdge::Right) ? (width - r.tabW) : 0.0f;

        r.openTabW = 28.0f;
        r.openTabH = 64.0f;
        r.openTabY = r.y + (r.h - r.openTabH) * 0.5f;
        r.openTabX = (edge == HelpDrawerEdge::Right) ? (r.x - r.openTabW + 1.5f) : (r.x + r.w - 1.5f);
    } else {
        r.h = std::clamp(height * 0.44f, 180.0f, std::min(300.0f, std::max(180.0f, height - 48.0f)));
        r.w = std::min(std::max(260.0f, width - 24.0f), std::max(380.0f, width * 0.72f));
        r.x = (width - r.w) * 0.5f;
        r.y = (edge == HelpDrawerEdge::Bottom) ? (height - r.h) : 0.0f;

        r.tabW = 64.0f;
        r.tabH = 28.0f;
        r.tabX = (width - r.tabW) * 0.5f;
        r.tabY = (edge == HelpDrawerEdge::Bottom) ? (height - r.tabH) : 0.0f;

        r.openTabW = 64.0f;
        r.openTabH = 28.0f;
        r.openTabX = r.x + (r.w - r.openTabW) * 0.5f;
        r.openTabY = (edge == HelpDrawerEdge::Bottom) ? (r.y - r.openTabH + 1.5f) : (r.y + r.h - 1.5f);
    }

    r.closeX = r.x + r.w - 30.0f;
    r.closeY = r.y + 8.0f;
    r.showMeX = r.closeX - 84.0f;
    r.showMeY = r.y + 9.0f;
    r.fontIncX = r.showMeX - 28.0f;
    r.fontIncY = r.y + 9.0f;
    r.fontDecX = r.fontIncX - 26.0f;
    r.fontDecY = r.y + 9.0f;
    return r;
}

HelpSidebarRect computeHelpSidebarRect(float width, float height) noexcept {
    return computeHelpSidebarRectForEdge(width, height, resolveHelpDrawerEdge(width, height));
}

namespace {

void appendCornerArc(
    std::vector<eatsbits::ui::Point2D>& pts,
    float cx, float cy, float radius,
    float startAngle, float endAngle, int segments
) {
    if (radius <= 0.01f) {
        pts.push_back({cx, cy});
        return;
    }
    const int segs = std::max(2, segments);
    for (int i = 0; i <= segs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segs);
        const float a = startAngle + (endAngle - startAngle) * t;
        pts.push_back({cx + std::cos(a) * radius, cy + std::sin(a) * radius});
    }
}

std::vector<eatsbits::ui::Point2D> buildAsymmetricRoundedRect(
    float x, float y, float w, float h,
    float rTL, float rTR, float rBR, float rBL,
    int cornerSegments = 6
) {
    const float maxR = std::min(w, h) * 0.5f;
    rTL = std::clamp(rTL, 0.0f, maxR);
    rTR = std::clamp(rTR, 0.0f, maxR);
    rBR = std::clamp(rBR, 0.0f, maxR);
    rBL = std::clamp(rBL, 0.0f, maxR);

    std::vector<eatsbits::ui::Point2D> pts;
    pts.reserve(static_cast<size_t>((cornerSegments + 1) * 4));

    // Top-left -> Top-right -> Bottom-right -> Bottom-left (clockwise in screen Y-down)
    appendCornerArc(pts, x + rTL, y + rTL, rTL, kPi, kPi + kHalfPi, cornerSegments);
    appendCornerArc(pts, x + w - rTR, y + rTR, rTR, -kHalfPi, 0.0f, cornerSegments);
    appendCornerArc(pts, x + w - rBR, y + h - rBR, rBR, 0.0f, kHalfPi, cornerSegments);
    appendCornerArc(pts, x + rBL, y + h - rBL, rBL, kHalfPi, kPi, cornerSegments);
    return pts;
}

std::vector<eatsbits::ui::Point2D> buildTabExposedBezelPath(
    float x, float y, float w, float h,
    float r, HelpDrawerEdge edge, bool detached,
    int cornerSegments = 6
) {
    if (detached) {
        return buildAsymmetricRoundedRect(x, y, w, h, r, r, r, r, cornerSegments);
    }
    const float maxR = std::min(w, h) * 0.5f;
    r = std::clamp(r, 0.0f, maxR);

    std::vector<eatsbits::ui::Point2D> pts;
    pts.reserve(static_cast<size_t>((cornerSegments + 1) * 2 + 2));

    if (edge == HelpDrawerEdge::Right) {
        // Anchored on right: top-right -> TL arc -> left edge -> BL arc -> bottom-right
        pts.push_back({x + w, y});
        appendCornerArc(pts, x + r, y + r, r, -kHalfPi, -kPi, cornerSegments);
        appendCornerArc(pts, x + r, y + h - r, r, kPi, kHalfPi, cornerSegments);
        pts.push_back({x + w, y + h});
    } else if (edge == HelpDrawerEdge::Left) {
        // Anchored on left: top-left -> TR arc -> right edge -> BR arc -> bottom-left
        pts.push_back({x, y});
        appendCornerArc(pts, x + w - r, y + r, r, -kHalfPi, 0.0f, cornerSegments);
        appendCornerArc(pts, x + w - r, y + h - r, r, 0.0f, kHalfPi, cornerSegments);
        pts.push_back({x, y + h});
    } else if (edge == HelpDrawerEdge::Bottom) {
        // Anchored on bottom: bottom-left -> TL arc -> top edge -> TR arc -> bottom-right
        pts.push_back({x, y + h});
        appendCornerArc(pts, x + r, y + r, r, kPi, kPi + kHalfPi, cornerSegments);
        appendCornerArc(pts, x + w - r, y + r, r, -kHalfPi, 0.0f, cornerSegments);
        pts.push_back({x + w, y + h});
    } else {
        // Anchored on top: top-left -> BL arc -> bottom edge -> BR arc -> top-right
        pts.push_back({x, y});
        appendCornerArc(pts, x + r, y + h - r, r, kPi, kHalfPi, cornerSegments);
        appendCornerArc(pts, x + w - r, y + h - r, r, kHalfPi, 0.0f, cornerSegments);
        pts.push_back({x + w, y});
    }
    return pts;
}

void resolveTabCornerRadii(
    HelpDrawerEdge edge, float radius, bool detached,
    float& rTL, float& rTR, float& rBR, float& rBL
) noexcept {
    if (detached) {
        rTL = rTR = rBR = rBL = radius;
        return;
    }
    rTL = rTR = rBR = rBL = 0.0f;
    if (edge == HelpDrawerEdge::Right) {
        rTL = rBL = radius;
    } else if (edge == HelpDrawerEdge::Left) {
        rTR = rBR = radius;
    } else if (edge == HelpDrawerEdge::Bottom) {
        rTL = rTR = radius;
    } else {
        rBL = rBR = radius;
    }
}

} // namespace

void drawHelpDrawerTab(
    eatsbits::ui::BatchRenderer2D& r,
    float tx, float ty, float tw, float th,
    HelpDrawerEdge edge,
    const ThemePalette& /*pal*/,
    bool hovered,
    bool dragging,
    float openProgress = 0.0f
) {
    const auto& cpal = clockwork_ui::palette();
    const bool lit = hovered || dragging;
    const bool isSide = (edge == HelpDrawerEdge::Left || edge == HelpDrawerEdge::Right);
    const float alpha = lit ? 1.0f : (0.86f + 0.08f * std::clamp(openProgress, 0.0f, 1.0f));
    const float cornerR = 8.5f;
    const float cx = tx + tw * 0.5f;
    const float cy = ty + th * 0.5f;

    // 1. Tight grounded drop shadow
    r.drawRectDropShadow(
        tx, ty, tw, th, cornerR, 4.0f,
        eatsbits::ui::LightSource2D{cx - 120.0f, cy - 240.0f, 400.0f, 0.85f},
        alpha * 0.42f
    );

    // 2. Hover / drag furnace amber under-glow
    if (lit) {
        const float glowR = std::max(tw, th) * 0.68f;
        r.drawCircleRadialGradient(
            cx, cy, glowR,
            cpal.furnaceCoreR, cpal.furnaceCoreG, cpal.furnaceCoreB, 0.55f,
            0.08f, 0.06f, 0.04f, 0.0f,
            0.0f, 0.0f, 24
        );
    }

    // 3. Edge-anchored brass body (only 2 inward-facing corners rounded; all 4 when dragging)
    float rTL = 0.0f, rTR = 0.0f, rBR = 0.0f, rBL = 0.0f;
    resolveTabCornerRadii(edge, cornerR, dragging, rTL, rTR, rBR, rBL);
    const auto outerPoly = buildAsymmetricRoundedRect(tx, ty, tw, th, rTL, rTR, rBR, rBL, 6);
    r.drawConvexPolygon(
        outerPoly.data(), outerPoly.size(),
        cpal.brassDarkR * 0.72f, cpal.brassDarkG * 0.72f, cpal.brassDarkB * 0.72f,
        alpha * 0.96f
    );

    // Helper to inset only the exposed sides (or all 4 sides when dragging)
    auto insetForEdge = [&](float inset, float& ox, float& oy, float& ow, float& oh) {
        const float anchorInset = dragging ? inset : 0.0f;
        const float inL = (edge == HelpDrawerEdge::Left)   ? anchorInset : inset;
        const float inR = (edge == HelpDrawerEdge::Right)  ? anchorInset : inset;
        const float inT = (edge == HelpDrawerEdge::Top)    ? anchorInset : inset;
        const float inB = (edge == HelpDrawerEdge::Bottom) ? anchorInset : inset;
        ox = tx + inL;
        oy = ty + inT;
        ow = std::max(6.0f, tw - inL - inR);
        oh = std::max(6.0f, th - inT - inB);
    };

    // 3-sided C-bracket brass bezel rims (closed 4-sided loop when dragging)
    const auto bezelOuter = buildTabExposedBezelPath(tx, ty, tw, th, cornerR, edge, dragging, 6);
    r.drawPath(bezelOuter.data(), bezelOuter.size(), 1.2f,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, alpha * 0.85f, dragging);

    float m1x, m1y, m1w, m1h;
    insetForEdge(1.4f, m1x, m1y, m1w, m1h);
    const auto bezelMid = buildTabExposedBezelPath(m1x, m1y, m1w, m1h, std::max(2.0f, cornerR - 1.4f), edge, dragging, 6);
    r.drawPath(bezelMid.data(), bezelMid.size(), 1.5f,
               lit ? cpal.brassBrightR : cpal.brassMidR,
               lit ? cpal.brassBrightG : cpal.brassMidG,
               lit ? cpal.brassBrightB : cpal.brassMidB,
               alpha, dragging);

    float m2x, m2y, m2w, m2h;
    insetForEdge(3.0f, m2x, m2y, m2w, m2h);
    const auto bezelInner = buildTabExposedBezelPath(m2x, m2y, m2w, m2h, std::max(1.5f, cornerR - 3.0f), edge, dragging, 6);
    r.drawPath(bezelInner.data(), bezelInner.size(), 1.0f,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, alpha * 0.65f, dragging);

    // 4. Recessed copper/bronze inner face with fine etched rim
    float fx, fy, fw, fh;
    insetForEdge(4.0f, fx, fy, fw, fh);
    const float faceR = std::max(2.0f, cornerR - 3.5f);
    float frTL = 0.0f, frTR = 0.0f, frBR = 0.0f, frBL = 0.0f;
    resolveTabCornerRadii(edge, faceR, dragging, frTL, frTR, frBR, frBL);
    const auto facePoly = buildAsymmetricRoundedRect(fx, fy, fw, fh, frTL, frTR, frBR, frBL, 6);
    r.drawConvexPolygonGradient(
        facePoly.data(), facePoly.size(),
        cpal.copperBrightR * 0.92f, cpal.copperBrightG * 0.92f, cpal.copperBrightB * 0.92f,
        cpal.copperDarkR, cpal.copperDarkG, cpal.copperDarkB,
        eatsbits::ui::Point2D{fx, fy},
        eatsbits::ui::Point2D{fx, fy + fh},
        alpha
    );

    float ex, ey, ew, eh;
    insetForEdge(5.0f, ex, ey, ew, eh);
    const auto faceEtch = buildTabExposedBezelPath(ex, ey, ew, eh, std::max(1.5f, faceR - 1.0f), edge, dragging, 6);
    r.drawPath(faceEtch.data(), faceEtch.size(), 0.7f,
               cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, alpha * 0.25f, dragging);

    // 5. Two subtle brass rivets tucked into the 2 inward-facing corners of the bezel
    const float rivInset = 4.6f;
    const float rivR = lit ? cpal.brassHighlightR : cpal.brassMidR;
    const float rivG = lit ? cpal.brassHighlightG : cpal.brassMidG;
    const float rivB = lit ? cpal.brassHighlightB : cpal.brassMidB;
    if (edge == HelpDrawerEdge::Right) {
        clockwork_ui::drawRivet(r, tx + rivInset, ty + rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
        clockwork_ui::drawRivet(r, tx + rivInset, ty + th - rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
    } else if (edge == HelpDrawerEdge::Left) {
        clockwork_ui::drawRivet(r, tx + tw - rivInset, ty + rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
        clockwork_ui::drawRivet(r, tx + tw - rivInset, ty + th - rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
    } else if (edge == HelpDrawerEdge::Bottom) {
        clockwork_ui::drawRivet(r, tx + rivInset, ty + rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
        clockwork_ui::drawRivet(r, tx + tw - rivInset, ty + rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
    } else {
        clockwork_ui::drawRivet(r, tx + rivInset, ty + th - rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
        clockwork_ui::drawRivet(r, tx + tw - rivInset, ty + th - rivInset, 1.15f, false, rivR, rivG, rivB, alpha * 0.90f);
    }

    // Center of the recessed copper face (shifts slightly with peek so icons ride naturally)
    const float fcx = fx + fw * 0.5f;
    const float fcy = fy + fh * 0.5f;
    const float brR = lit ? cpal.brassHighlightR : cpal.brassBrightR;
    const float brG = lit ? cpal.brassHighlightG : cpal.brassBrightG;
    const float brB = lit ? cpal.brassHighlightB : cpal.brassBrightB;

    // 6. Embossed "?" vector icon matching the Clockwork toolbar medallion
    const float iconRadius = 8.2f;
    vector_icon::drawHelpIcon(
        r,
        fcx,
        fcy,
        iconRadius,
        brR, brG, brB,
        cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB,
        alpha,
        lit
    );

    // 7. Directional brass chevron (points inward when closed, smoothly flips outward when open)
    const float dirSign = 1.0f - 2.0f * std::clamp(openProgress, 0.0f, 1.0f);
    const float chevA = alpha * (lit ? 0.96f : 0.78f);
    if (isSide) {
        // Sits above "?" icon; points left (Right edge closed) or right (Left edge closed)
        const float chx = fcx;
        const float chy = fcy - 18.0f;
        const float inwardX = (edge == HelpDrawerEdge::Right) ? -1.0f : 1.0f;
        const float tipOffX = inwardX * dirSign * 2.6f;
        const float armH = 3.2f;
        const eatsbits::ui::Point2D shadowPts[3] = {
            {chx - tipOffX * 0.5f, chy - armH + 0.9f},
            {chx + tipOffX * 0.8f, chy + 0.9f},
            {chx - tipOffX * 0.5f, chy + armH + 0.9f}
        };
        const eatsbits::ui::Point2D chevPts[3] = {
            {chx - tipOffX * 0.5f, chy - armH},
            {chx + tipOffX * 0.8f, chy},
            {chx - tipOffX * 0.5f, chy + armH}
        };
        r.drawPath(shadowPts, 3, 1.7f, 0.06f, 0.04f, 0.03f, chevA * 0.65f, false);
        r.drawPath(chevPts, 3, 1.45f, brR, brG, brB, chevA, false);
    } else {
        // Sits to the right of "?" icon; points up (Bottom edge closed) or down (Top edge closed)
        const float chx = fcx + 18.0f;
        const float chy = fcy;
        const float inwardY = (edge == HelpDrawerEdge::Bottom) ? -1.0f : 1.0f;
        const float tipOffY = inwardY * dirSign * 2.6f;
        const float armW = 3.2f;
        const eatsbits::ui::Point2D shadowPts[3] = {
            {chx - armW, chy - tipOffY * 0.5f + 0.9f},
            {chx,        chy + tipOffY * 0.8f + 0.9f},
            {chx + armW, chy - tipOffY * 0.5f + 0.9f}
        };
        const eatsbits::ui::Point2D chevPts[3] = {
            {chx - armW, chy - tipOffY * 0.5f},
            {chx,        chy + tipOffY * 0.8f},
            {chx + armW, chy - tipOffY * 0.5f}
        };
        r.drawPath(shadowPts, 3, 1.7f, 0.06f, 0.04f, 0.03f, chevA * 0.65f, false);
        r.drawPath(chevPts, 3, 1.45f, brR, brG, brB, chevA, false);
    }

    // 8. Tactile 3-dot knurled brass grip (subtly signals drag-to-dock affordance)
    const float gripA = alpha * (lit ? 0.88f : 0.64f);
    for (int i = -1; i <= 1; ++i) {
        const float gx = isSide ? (fcx + static_cast<float>(i) * 3.8f) : (fcx - 18.0f);
        const float gy = isSide ? (fcy + 18.5f) : (fcy + static_cast<float>(i) * 3.8f);
        r.drawCircle(gx, gy + 0.7f, 1.15f, 0.05f, 0.03f, 0.02f, gripA * 0.70f, 8);
        r.drawCircle(gx, gy, 1.05f, brR, brG, brB, gripA, 8);
    }
}

void drawHelpDrawerGhostPreview(
    eatsbits::ui::BatchRenderer2D& r,
    float width, float height,
    HelpDrawerEdge previewEdge,
    const ThemePalette& pal
) {
    const HelpSidebarRect ghost = computeHelpSidebarRectForEdge(width, height, previewEdge);
    r.drawRoundedRect(ghost.x, ghost.y, ghost.w, ghost.h, 8.0f,
                      pal.accentR, pal.accentG, pal.accentB, 0.14f, 4);
    r.drawRoundedRectOutline(ghost.x, ghost.y, ghost.w, ghost.h, 8.0f,
                             pal.accentR, pal.accentG, pal.accentB, 0.88f, 2.2f, 4);
    float gTL = 0.0f, gTR = 0.0f, gBR = 0.0f, gBL = 0.0f;
    resolveTabCornerRadii(previewEdge, 8.0f, false, gTL, gTR, gBR, gBL);
    const auto ghostTabPoly = buildAsymmetricRoundedRect(
        ghost.tabX, ghost.tabY, ghost.tabW, ghost.tabH, gTL, gTR, gBR, gBL, 6
    );
    r.drawConvexPolygon(ghostTabPoly.data(), ghostTabPoly.size(),
                        pal.accentR, pal.accentG, pal.accentB, 0.34f);
    const auto ghostTabRim = buildTabExposedBezelPath(
        ghost.tabX, ghost.tabY, ghost.tabW, ghost.tabH, 8.0f, previewEdge, false, 6
    );
    r.drawPath(ghostTabRim.data(), ghostTabRim.size(), 2.0f,
               pal.accentR, pal.accentG, pal.accentB, 0.96f, false);
}

std::string toLowerAscii(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

std::string lookupGlossaryTerm(const std::string& term, const SolitaireBoard& board) {
    const std::string lower = toLowerAscii(term);
    if (lower == "build up") return "Building up in rank: A -> 2 -> 3 -> 4 -> 5 ...";
    if (lower == "build down") return "Building down in rank: K -> Q -> J -> 10 -> 9 ...";
    if (lower == "alternating color") return "Red on Black, or Black on Red (e.g. 7H on 8S).";
    if (lower == "suit") return "Cards must share the same suit (Spades, Hearts, Diamonds, or Clubs).";
    if (lower == "room") return "The 4 active encounter cards currently in front of you.";
    if (lower == "cap") return "Max monster power your equipped weapon can still block.";
    for (const auto& sd : board.docManifest().stats) {
        if (toLowerAscii(sd.key) == lower) return sd.title + ": " + sd.description;
    }
    for (const auto& td : board.docManifest().tags) {
        if (toLowerAscii(td.tag) == lower) return td.title + ": " + td.description;
    }
    for (const auto& zd : board.docManifest().zones) {
        if (toLowerAscii(zd.title) == lower) {
            const std::string& desc = !zd.description.empty() ? zd.description : (!zd.bullets.empty() ? zd.bullets.front() : "");
            return desc.empty() ? zd.title : (zd.title + ": " + desc);
        }
    }
    for (const auto& rd : board.docManifest().rules) {
        const std::string rTitle = toLowerAscii(rd.title);
        if ((rTitle == lower || rTitle.rfind(lower, 0) == 0) && !rd.bullets.empty()) {
            return rd.title + ": " + rd.bullets.front();
        }
    }
    return term + ": Rule element on the table.";
}

void drawHelpRichLine(
    eatsbits::ui::BatchRenderer2D& r,
    const std::string& lineStr,
    float x,
    float y,
    float fontSize,
    float baseR,
    float baseG,
    float baseB,
    float baseA,
    const ThemePalette& pal,
    float mouseX,
    float mouseY,
    float viewY,
    float viewH,
    std::string& outHoveredGlossaryTerm
) {
    float cx = x;
    size_t pos = 0;
    while (pos < lineStr.size()) {
        size_t open = lineStr.find("[[", pos);
        if (open == std::string::npos) {
            std::string tail = lineStr.substr(pos);
            eatsbits::ui::glyph::drawVectorText(r, tail.c_str(), cx, y, fontSize, baseR, baseG, baseB, baseA);
            break;
        }
        if (open > pos) {
            std::string pre = lineStr.substr(pos, open - pos);
            eatsbits::ui::glyph::drawVectorText(r, pre.c_str(), cx, y, fontSize, baseR, baseG, baseB, baseA);
            cx += eatsbits::ui::glyph::getVectorTextWidth(fontSize, pre.c_str());
        }
        size_t close = lineStr.find("]]", open + 2);
        if (close == std::string::npos) {
            std::string tail = lineStr.substr(open);
            eatsbits::ui::glyph::drawVectorText(r, tail.c_str(), cx, y, fontSize, baseR, baseG, baseB, baseA);
            break;
        }
        std::string term = lineStr.substr(open + 2, close - (open + 2));
        float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSize, term.c_str());
        eatsbits::ui::glyph::drawVectorText(r, term.c_str(), cx, y, fontSize, pal.accentR, pal.accentG, pal.accentB, 1.0f);
        r.drawLine(cx, y + fontSize + 1.3f, cx + tw, y + fontSize + 1.3f, pal.accentR, pal.accentG, pal.accentB, 0.85f, 1.0f);
        if (mouseX >= cx && mouseX <= cx + tw && mouseY >= y - 2.0f && mouseY <= y + fontSize + 2.8f &&
            mouseY >= viewY && mouseY <= viewY + viewH) {
            outHoveredGlossaryTerm = term;
        }
        cx += tw;
        pos = close + 2;
    }
}

void drawMiniCardStack(eatsbits::ui::BatchRenderer2D& r, const std::vector<std::string>& cards, float x, float y) {
    const size_t count = std::min<size_t>(cards.size(), 3);
    for (size_t i = 0; i < count; ++i) {
        const std::string& code = cards[i];
        if (code.size() < 2) continue;
        char suitCh = static_cast<char>(std::toupper(static_cast<unsigned char>(code.back())));
        std::string rankStr = code.substr(0, code.size() - 1);
        const bool isRed = (suitCh == 'H' || suitCh == 'D');
        const char* suitSym = (suitCh == 'H') ? "H" : (suitCh == 'D') ? "D" : (suitCh == 'C') ? "C" : "S";
        const float cy = y + static_cast<float>(i) * 14.0f;
        r.drawRoundedRect(x, cy, 34.0f, 16.0f, 3.0f, 0.96f, 0.94f, 0.88f, 1.0f, 2);
        r.drawRoundedRectOutline(x, cy, 34.0f, 16.0f, 3.0f, 0.30f, 0.25f, 0.20f, 0.90f, 1.0f, 2);
        std::string label = rankStr + suitSym;
        eatsbits::ui::glyph::drawVectorText(r, label.c_str(), x + 4.0f, cy + 3.0f, 9.5f,
                                            isRed ? 0.78f : 0.14f, isRed ? 0.12f : 0.14f, isRed ? 0.14f : 0.16f, 1.0f);
    }
}

void drawPipMeter(eatsbits::ui::BatchRenderer2D& r, float x, float y, uint8_t rating, const ThemePalette& pal) {
    for (uint8_t i = 0; i < 5; ++i) {
        const bool filled = (i < rating);
        const float px = x + static_cast<float>(i) * 11.0f;
        r.drawRoundedRect(px, y, 9.0f, 9.0f, 2.0f,
                          filled ? pal.accentR : 0.25f,
                          filled ? pal.accentG : 0.23f,
                          filled ? pal.accentB : 0.21f,
                          filled ? 0.95f : 0.60f, 1);
        r.drawRoundedRectOutline(px, y, 9.0f, 9.0f, 2.0f, 0.10f, 0.08f, 0.06f, 0.85f, 1.0f, 1);
    }
}

std::vector<ZoneDoc> resolveHelpZones(const SolitaireBoard& board) {
    const auto& manifest = board.docManifest();
    if (!manifest.zones.empty()) {
        return manifest.zones;
    }
    // Auto-discover classic pile roles if no doc_zone() was declared
    std::vector<ZoneDoc> autoZones;
    bool seenStock = false, seenWaste = false, seenFound = false, seenTab = false, seenCell = false;
    for (size_t i = 0; i < board.piles().size(); ++i) {
        const auto& p = board.piles()[i];
        if (p.type == PileType::Stock && !seenStock) {
            seenStock = true;
            autoZones.push_back({static_cast<uint8_t>(i), "Stock", "Click to draw new cards.", {}, {"Click to draw cards from the Stock."}});
        } else if (p.type == PileType::Waste && !seenWaste) {
            seenWaste = true;
            autoZones.push_back({static_cast<uint8_t>(i), "Waste", "Drawn cards ready to play.", {}, {"Top face-up card is available to play."}});
        } else if (p.type == PileType::Foundation && !seenFound) {
            seenFound = true;
            autoZones.push_back({static_cast<uint8_t>(i), "Foundations", "Build suit sequences here to win.", {"AH", "2H", "3H"}, {"[[Build up]] in the same [[Suit]] from Ace to King."}});
        } else if (p.type == PileType::FreeCell && !seenCell) {
            seenCell = true;
            autoZones.push_back({static_cast<uint8_t>(i), "FreeCells", "Temporary single-card reserve slots.", {}, {"Store any single exposed card temporarily."}});
        } else if (p.type == PileType::Tableau && !seenTab) {
            seenTab = true;
            autoZones.push_back({static_cast<uint8_t>(i), "Tableau", "Main playfield columns.", {"8C", "7H", "6S"}, {"[[Build down]] in [[Alternating color]]."}});
        }
    }
    return autoZones;
}

void drawInfoCircleIcon(eatsbits::ui::BatchRenderer2D& r, float cx, float cy, float radius,
                        float cr, float cg, float cb, float alpha = 0.95f) {
    r.drawCircleOutline(cx, cy, radius, cr, cg, cb, alpha, 1.3f, 16);
    r.drawCircle(cx, cy - radius * 0.36f, std::max(1.0f, radius * 0.16f), cr, cg, cb, alpha, 10);
    r.drawLine(cx, cy - radius * 0.08f, cx, cy + radius * 0.45f, cr, cg, cb, alpha, 1.35f);
}

std::vector<std::string> wrapHelpText(const std::string& text, float maxWidthPx, float fontSize) {
    std::vector<std::string> lines;
    if (text.empty()) return lines;
    std::istringstream iss(text);
    std::string word;
    std::string current;
    while (iss >> word) {
        std::string candidate = current.empty() ? word : (current + " " + word);
        if (!current.empty() && eatsbits::ui::glyph::getVectorTextWidth(fontSize, candidate.c_str()) > maxWidthPx) {
            lines.push_back(current);
            current = word;
        } else {
            current = candidate;
        }
    }
    if (!current.empty()) lines.push_back(current);
    return lines;
}

struct HelpZoneHit {
    uint8_t zoneIndex{0};
    float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
};

struct HelpSidebarLayout {
    HelpSidebarRect sb{};
    float viewY{0.0f};
    float viewH{0.0f};
    float contentH{0.0f};
    float demoX{0.0f}, demoY{0.0f}, demoW{0.0f}, demoH{0.0f};
    float analyzeX{0.0f}, analyzeY{0.0f}, analyzeW{0.0f}, analyzeH{24.0f};
    float hintX{0.0f}, hintY{0.0f}, hintW{0.0f}, hintH{26.0f};
    float solvableX{0.0f}, solvableY{0.0f}, solvableW{0.0f}, solvableH{26.0f};
    float gamesX{0.0f}, gamesY{0.0f}, gamesW{0.0f}, gamesH{26.0f};
    float docsX{0.0f}, docsY{0.0f}, docsW{0.0f}, docsH{26.0f};
    std::vector<HelpZoneHit> zoneHits;
    std::vector<vector_icon::RuleBadgeHit> ruleBadgeHits;
};

HelpSidebarLayout buildHelpSidebarLayout(
    const SolitaireBoard& board,
    float width,
    float height,
    float helpScrollY,
    const HelpOddsInfo* odds
) {
    HelpSidebarLayout out{};
    out.sb = computeHelpSidebarRect(width, height);
    out.viewY = out.sb.y + 40.0f;
    out.viewH = std::max(40.0f, out.sb.h - 46.0f);

    const float fs = std::clamp(SettingsManager::instance().settings().helpFontScale, 0.85f, 1.35f);
    const float bodySize = 11.0f * fs;
    const float titleSize = 11.5f * fs;
    const float lineH = 16.0f * fs;
    const float headerStep = 17.0f * fs;

    const auto& def = board.activeGameDef();
    const auto& manifest = board.docManifest();
    const float lx = out.sb.x + 12.0f;
    const float maxTextW = std::max(100.0f, out.sb.w - 28.0f);
    float cy = out.viewY + 4.0f - helpScrollY;
    const float startCy = cy;

    // 0. Live Auto-Playing Mini-Table Demo Stage
    if (out.sb.isBottomSheet) {
        out.demoH = std::clamp(out.viewH * 0.68f, 110.0f, 170.0f);
        out.demoW = std::min(maxTextW, std::round(out.demoH * (640.0f / 400.0f)));
        out.demoX = out.sb.x + (out.sb.w - out.demoW) * 0.5f;
    } else {
        out.demoW = maxTextW;
        out.demoH = std::clamp(std::round(out.demoW * (400.0f / 640.0f)), 140.0f, 210.0f);
        out.demoX = lx;
    }
    out.demoY = cy;
    cy += out.demoH + 10.0f;

    // 1. Optional Odds/Skill/Time section
    if (odds && odds->hasResults && !odds->running) {
        cy += 3.0f * (17.0f * fs); // 3 rows (Time, Odds, Skill)
    }
    out.analyzeX = lx;
    out.analyzeY = cy;
    out.analyzeW = std::min(210.0f, maxTextW);
    out.analyzeH = 24.0f;
    cy += 30.0f;

    // 2. Decks & Wrapped Object / Defeat
    const float stripH = vector_icon::computeGameRuleStripHits(def, lx, cy, maxTextW, out.ruleBadgeHits);
    cy += std::max(28.0f, stripH + 6.0f); // Visual Rule Strip (Decks, Build, Empty, Redeals, Foundation)
    const std::string& goalText = !manifest.winGoal.empty() ? manifest.winGoal : def.description;
    if (!goalText.empty()) {
        auto objLines = wrapHelpText("OBJECT: " + goalText, maxTextW, bodySize);
        cy += static_cast<float>(objLines.size()) * lineH + 4.0f;
    }
    if (!manifest.loseGoal.empty()) {
        auto loseLines = wrapHelpText("DEFEAT: " + manifest.loseGoal, maxTextW, bodySize);
        cy += static_cast<float>(loseLines.size()) * lineH + 4.0f;
    }
    if (!goalText.empty() || !manifest.loseGoal.empty()) {
        cy += 2.0f;
    }

    // 3. Zones
    const auto zones = resolveHelpZones(board);
    for (const auto& zd : zones) {
        const float zRowH = std::max(20.0f, titleSize + 8.0f);
        out.zoneHits.push_back({zd.zoneIndex, lx - 4.0f, cy - 2.0f, out.sb.w - 20.0f, zRowH});
        cy += zRowH;

        float miniBottom = cy;
        float textW = maxTextW - 10.0f;
        if (!zd.previewCards.empty()) {
            textW = std::max(80.0f, maxTextW - 48.0f);
            miniBottom = cy + static_cast<float>(std::min<size_t>(zd.previewCards.size(), 3)) * 14.0f + 4.0f;
        }
        const auto& bullets = !zd.bullets.empty() ? zd.bullets : std::vector<std::string>{zd.description};
        for (const auto& bText : bullets) {
            auto bLines = wrapHelpText(bText, textW, bodySize);
            cy += static_cast<float>(std::max<size_t>(1, bLines.size())) * lineH;
        }
        cy = std::max(cy, miniBottom) + 6.0f;
    }

    // 4. Rules
    if (!manifest.rules.empty()) {
        cy += 4.0f + headerStep; // RULES: header
        for (const auto& rd : manifest.rules) {
            cy += titleSize + 6.0f; // Rule title
            for (const auto& bText : rd.bullets) {
                auto bLines = wrapHelpText(bText, maxTextW - 10.0f, bodySize);
                cy += static_cast<float>(std::max<size_t>(1, bLines.size())) * lineH;
            }
            cy += 4.0f;
        }
    }

    // 5. Stats & Card Tags
    if (!manifest.stats.empty()) {
        cy += 4.0f + headerStep; // STATS: header
        for (const auto& sd : manifest.stats) {
            auto lines = wrapHelpText(sd.title + " (" + sd.key + "): " + sd.description, maxTextW, bodySize);
            cy += static_cast<float>(std::max<size_t>(1, lines.size())) * lineH;
        }
    }
    if (!manifest.tags.empty()) {
        cy += 4.0f + headerStep; // CARD TYPES: header
        for (const auto& td : manifest.tags) {
            auto lines = wrapHelpText(td.title + ": " + td.description, maxTextW, bodySize);
            cy += static_cast<float>(std::max<size_t>(1, lines.size())) * lineH;
        }
    }

    // 5. Alternate Names
    const auto& alts = !manifest.alternateNames.empty() ? manifest.alternateNames : def.alternateNames;
    if (!alts.empty()) {
        cy += 6.0f + headerStep;
        std::string joined;
        for (size_t i = 0; i < alts.size(); ++i) {
            if (i > 0) joined += ", ";
            joined += alts[i];
        }
        auto aLines = wrapHelpText(joined, maxTextW, bodySize);
        cy += static_cast<float>(std::max<size_t>(1, aLines.size())) * lineH + 6.0f;
    }

    // 6. Action Buttons at bottom of Help Sidebar (Hint, New Solvable, Games Library)
    cy += 6.0f;
    const float btnGap = 8.0f;
    const float halfW = std::max(60.0f, (maxTextW - btnGap) * 0.5f);
    out.hintX = lx;
    out.hintY = cy;
    out.hintW = halfW;
    out.hintH = 26.0f;

    out.solvableX = lx + halfW + btnGap;
    out.solvableY = cy;
    out.solvableW = halfW;
    out.solvableH = 26.0f;
    cy += 32.0f;

    out.gamesX = lx;
    out.gamesY = cy;
    out.gamesW = maxTextW;
    out.gamesH = 26.0f;
    cy += 32.0f;

    out.docsX = lx;
    out.docsY = cy;
    out.docsW = maxTextW;
    out.docsH = 26.0f;
    cy += 34.0f;

    out.contentH = cy - startCy;
    return out;
}

void drawHelpSidebar(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireBoard& board,
    float width,
    float height,
    const ThemePalette& pal,
    int highlightedHelpZone,
    float helpScrollY,
    float mouseX,
    float mouseY,
    const HelpOddsInfo* odds,
    const LiveDemoStage* helpLiveDemo,
    const HelpDrawerRenderState* drawerState = nullptr
) {
    const HelpSidebarLayout rawHl = buildHelpSidebarLayout(board, width, height, 0.0f, odds);
    const float maxScrollY = std::max(0.0f, rawHl.contentH - rawHl.viewH);
    const HelpSidebarLayout hl = buildHelpSidebarLayout(board, width, height, helpScrollY, odds);
    const HelpSidebarRect& sb = hl.sb;
    r.drawRoundedRectGradient(sb.x, sb.y, sb.w, sb.h, 8.0f,
                              pal.woodR0 * 0.92f, pal.woodG0 * 0.92f, pal.woodB0 * 0.92f,
                              pal.woodR1 * 0.88f, pal.woodG1 * 0.88f, pal.woodB1 * 0.88f, 0.96f, 4);
    r.drawRoundedRectOutline(sb.x, sb.y, sb.w, sb.h, 8.0f, pal.trimR, pal.trimG, pal.trimB, 0.85f, 1.8f, 4);

    const auto& def = board.activeGameDef();
    const auto& manifest = board.docManifest();
    const float lx = sb.x + 12.0f;
    const float maxTextW = std::max(100.0f, sb.w - 28.0f);

    const float fs = std::clamp(SettingsManager::instance().settings().helpFontScale, 0.85f, 1.35f);
    const float bodySize = 11.0f * fs;
    const float headerSize = 12.0f * fs;
    const float titleSize = 11.5f * fs;
    const float btnFontSize = 10.5f * fs;
    const float lineH = 16.0f * fs;
    const float headerStep = 17.0f * fs;

    // Header (fixed)
    eatsbits::ui::glyph::drawVectorText(r, def.name.c_str(), lx, sb.y + 11.0f, 14.0f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
    // Font size controls: A- / A+
    r.drawRoundedRect(sb.fontDecX, sb.fontDecY, sb.fontDecW, sb.fontDecH, 4.0f, 0.20f, 0.18f, 0.15f, 0.90f, 2);
    r.drawRoundedRectOutline(sb.fontDecX, sb.fontDecY, sb.fontDecW, sb.fontDecH, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.65f, 1.0f, 2);
    eatsbits::ui::glyph::drawVectorText(r, "A-", sb.fontDecX + 5.0f, sb.fontDecY + 5.5f, 9.5f, 0.92f, 0.90f, 0.84f, 1.0f);
    r.drawRoundedRect(sb.fontIncX, sb.fontIncY, sb.fontIncW, sb.fontIncH, 4.0f, 0.20f, 0.18f, 0.15f, 0.90f, 2);
    r.drawRoundedRectOutline(sb.fontIncX, sb.fontIncY, sb.fontIncW, sb.fontIncH, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.65f, 1.0f, 2);
    eatsbits::ui::glyph::drawVectorText(r, "A+", sb.fontIncX + 5.0f, sb.fontIncY + 5.5f, 9.5f, 0.92f, 0.90f, 0.84f, 1.0f);

    r.drawRoundedRect(sb.showMeX, sb.showMeY, sb.showMeW, sb.showMeH, 4.0f, 0.16f, 0.34f, 0.24f, 0.92f, 2);
    r.drawRoundedRectOutline(sb.showMeX, sb.showMeY, sb.showMeW, sb.showMeH, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.0f, 2);
    vector_icon::drawShowMeIcon(
        r,
        sb.showMeX + 12.0f,
        sb.showMeY + sb.showMeH * 0.5f,
        5.5f,
        0.94f, 0.96f, 0.88f,
        1.0f, 1.0f, 0.96f,
        1.0f, false
    );
    eatsbits::ui::glyph::drawVectorText(r, "SHOW ME", sb.showMeX + 21.0f, sb.showMeY + 5.5f, 9.5f, 0.94f, 0.96f, 0.88f, 1.0f);
    r.drawRoundedRect(sb.closeX, sb.closeY, sb.closeW, sb.closeH, 4.0f, 0.28f, 0.14f, 0.14f, 0.90f, 2);
    eatsbits::ui::glyph::drawVectorText(r, "X", sb.closeX + 7.5f, sb.closeY + 5.5f, 11.0f, 0.96f, 0.88f, 0.84f, 1.0f);
    r.drawLine(sb.x + 8.0f, sb.y + 36.0f, sb.x + sb.w - 8.0f, sb.y + 36.0f, pal.trimR, pal.trimG, pal.trimB, 0.35f, 1.0f);

    std::string hoveredGlossaryTerm;
    std::string hoveredRuleTooltip;
    float hoveredRuleTipX = mouseX;
    float hoveredRuleTipY = mouseY;

    {
        auto scissor = r.makeScissorScope(sb.x + 2.0f, hl.viewY, sb.w - 4.0f, hl.viewH);
        float cy = hl.viewY + 4.0f - helpScrollY;

        // 0. Live Auto-Playing Mini-Table Demo Stage
        if (hl.demoW > 0.0f && hl.demoH > 0.0f) {
            const bool demoVisible = (cy + hl.demoH >= hl.viewY && cy <= hl.viewY + hl.viewH);
            if (helpLiveDemo && demoVisible) {
                const bool inView = (mouseY >= hl.viewY && mouseY <= hl.viewY + hl.viewH);
                LiveDemoStage::RenderOptions opts{};
                opts.compactTopControls = false;
                opts.showSpeedButton = true;
                opts.showCollapseButton = false;
                helpLiveDemo->render(
                    r, hl.demoX, cy, hl.demoW, hl.demoH,
                    inView ? mouseX : -1.0f, inView ? mouseY : -1.0f,
                    pal, opts
                );
            } else {
                if (helpLiveDemo) {
                    helpLiveDemo->clearHitRects();
                }
                if (demoVisible) {
                    r.drawRoundedRect(hl.demoX, cy, hl.demoW, hl.demoH, 6.0f,
                                      pal.feltR1, pal.feltG1, pal.feltB1, 0.90f, 4);
                    r.drawRoundedRectOutline(hl.demoX, cy, hl.demoW, hl.demoH, 6.0f,
                                             pal.trimR, pal.trimG, pal.trimB, 0.50f, 1.0f, 4);
                }
            }
            cy += hl.demoH + 10.0f;
        }

        // 1. On-Demand Solver Odds / Skill / Time
        if (odds && odds->hasResults && !odds->running) {
            auto drawStatRow = [&](const char* lbl, uint8_t rating, const std::string& valTxt) {
                eatsbits::ui::glyph::drawVectorText(r, lbl, lx, cy + 1.0f, bodySize, pal.trimR, pal.trimG, pal.trimB, 0.95f);
                drawPipMeter(r, lx + 64.0f * fs, cy + 1.0f, rating, pal);
                eatsbits::ui::glyph::drawVectorText(r, valTxt.c_str(), lx + 126.0f * fs, cy + 1.0f, bodySize, 0.92f, 0.90f, 0.84f, 0.95f);
                cy += 17.0f * fs;
            };
            drawStatRow("TIME:", odds->timeRating, odds->timeLabel);
            drawStatRow("ODDS:", odds->oddsRating, odds->oddsLabel);
            drawStatRow("SKILL:", odds->skillRating, odds->skillLabel);
        }
        if (odds && odds->running) {
            r.drawRoundedRect(hl.analyzeX, cy, hl.analyzeW, hl.analyzeH, 4.0f, 0.45f, 0.16f, 0.14f, 0.92f, 2);
            r.drawRoundedRectOutline(hl.analyzeX, cy, hl.analyzeW, hl.analyzeH, 4.0f, pal.accentR, pal.accentG, pal.accentB, 0.80f, 1.0f, 2);
            char prog[64];
            std::snprintf(prog, sizeof(prog), "CANCEL (%u/%u)", odds->completedSeeds, odds->totalSeeds);
            eatsbits::ui::glyph::drawVectorText(r, prog, hl.analyzeX + 8.0f, cy + 6.0f, btnFontSize, 0.98f, 0.90f, 0.84f, 1.0f);
        } else {
            r.drawRoundedRect(hl.analyzeX, cy, hl.analyzeW, hl.analyzeH, 4.0f, 0.18f, 0.24f, 0.30f, 0.92f, 2);
            r.drawRoundedRectOutline(hl.analyzeX, cy, hl.analyzeW, hl.analyzeH, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.65f, 1.0f, 2);
            const char* lbl = (odds && odds->hasResults) ? "RE-ANALYZE ODDS" : "ANALYZE ODDS";
            eatsbits::ui::glyph::drawVectorText(r, lbl, hl.analyzeX + 8.0f, cy + 6.0f, btnFontSize, 0.92f, 0.94f, 0.96f, 1.0f);
        }
        cy += 30.0f;

        // 2. Language-Free Visual Rule Strip (Decks, Tableau Build, Empty Rule, Stock/Redeals, Foundation)
        std::vector<vector_icon::RuleBadgeHit> ruleHits;
        const float stripH = vector_icon::drawGameRuleStrip(
            r, def, lx, cy, maxTextW,
            pal.accentR, pal.accentG, pal.accentB,
            pal.trimR, pal.trimG, pal.trimB,
            0.96f,
            &ruleHits
        );
        const bool inSidebarView = (mouseY >= hl.viewY && mouseY <= hl.viewY + hl.viewH);
        for (const auto& rh : ruleHits) {
            const bool pillHov = inSidebarView &&
                mouseX >= rh.x && mouseX <= rh.x + rh.w &&
                mouseY >= rh.y && mouseY <= rh.y + rh.h;
            const bool pillPinned = (drawerState && !drawerState->pinnedTooltipText.empty() &&
                                     drawerState->pinnedTooltipText == rh.tooltip);
            if (pillHov || pillPinned) {
                r.drawRoundedRectOutline(rh.x, rh.y, rh.w, rh.h, 4.0f,
                                         pal.accentR, pal.accentG, pal.accentB, 0.95f, 1.4f, 3);
            }
            if (pillHov) {
                hoveredRuleTooltip = rh.tooltip;
                hoveredRuleTipX = rh.x + rh.w * 0.5f;
                hoveredRuleTipY = rh.y;
            }
        }
        cy += std::max(28.0f, stripH + 6.0f);

        const std::string& goalText = !manifest.winGoal.empty() ? manifest.winGoal : def.description;
        if (!goalText.empty()) {
            for (const auto& line : wrapHelpText("OBJECT: " + goalText, maxTextW, bodySize)) {
                eatsbits::ui::glyph::drawVectorText(r, line.c_str(), lx, cy, bodySize, 0.94f, 0.91f, 0.84f, 0.95f);
                cy += lineH;
            }
            cy += 4.0f;
        }
        if (!manifest.loseGoal.empty()) {
            for (const auto& line : wrapHelpText("DEFEAT: " + manifest.loseGoal, maxTextW, bodySize)) {
                eatsbits::ui::glyph::drawVectorText(r, line.c_str(), lx, cy, bodySize, 0.95f, 0.68f, 0.62f, 0.95f);
                cy += lineH;
            }
            cy += 4.0f;
        }
        if (!goalText.empty() || !manifest.loseGoal.empty()) {
            cy += 2.0f;
        }

        // 3. Zones with ⓘ outline icon, mini-card previews, and word-wrapped [[term]] bullets
        const auto zones = resolveHelpZones(board);
        for (size_t i = 0; i < zones.size(); ++i) {
            const auto& zd = zones[i];
            const float zRowH = std::max(20.0f, titleSize + 8.0f);
            const bool isHi = (highlightedHelpZone == static_cast<int>(zd.zoneIndex));
            if (isHi) {
                r.drawRoundedRect(lx - 4.0f, cy - 2.0f, sb.w - 20.0f, zRowH, 3.0f, pal.accentR, pal.accentG, pal.accentB, 0.24f, 2);
            }
            drawInfoCircleIcon(r, lx + 6.0f, cy + titleSize * 0.55f + 1.0f, 5.5f,
                               isHi ? 1.0f : pal.accentR, isHi ? 0.96f : pal.accentG, isHi ? 0.72f : pal.accentB);
            eatsbits::ui::glyph::drawVectorText(r, zd.title.c_str(), lx + 16.0f, cy + 1.5f, titleSize,
                                                isHi ? 1.0f : pal.accentR, isHi ? 0.96f : pal.accentG, isHi ? 0.72f : pal.accentB, 1.0f);
            cy += zRowH;

            float textX = lx + 10.0f;
            float textW = maxTextW - 10.0f;
            float miniBottom = cy;
            if (!zd.previewCards.empty()) {
                drawMiniCardStack(r, zd.previewCards, lx + 4.0f, cy);
                textX = lx + 44.0f;
                textW = std::max(80.0f, maxTextW - 48.0f);
                miniBottom = cy + static_cast<float>(std::min<size_t>(zd.previewCards.size(), 3)) * 14.0f + 4.0f;
            }

            const auto& bullets = !zd.bullets.empty() ? zd.bullets : std::vector<std::string>{zd.description};
            for (const auto& bText : bullets) {
                auto bLines = wrapHelpText(bText, textW, bodySize);
                if (bLines.empty()) bLines.push_back("");
                for (size_t li = 0; li < bLines.size(); ++li) {
                    if (li == 0) {
                        eatsbits::ui::glyph::drawVectorText(r, "-", textX - 7.0f, cy, bodySize, 0.85f, 0.82f, 0.74f, 0.9f);
                    }
                    drawHelpRichLine(r, bLines[li], textX, cy, bodySize, 0.90f, 0.87f, 0.80f, 0.95f,
                                     pal, mouseX, mouseY, hl.viewY, hl.viewH, hoveredGlossaryTerm);
                    cy += lineH;
                }
            }
            cy = std::max(cy, miniBottom) + 6.0f;
        }

        // 4. Rules (How to Play / Card Resolution)
        if (!manifest.rules.empty()) {
            cy += 4.0f;
            eatsbits::ui::glyph::drawVectorText(r, "RULES:", lx, cy, headerSize, pal.trimR, pal.trimG, pal.trimB, 0.95f);
            cy += headerStep;
            for (const auto& rd : manifest.rules) {
                eatsbits::ui::glyph::drawVectorText(r, rd.title.c_str(), lx, cy, titleSize, pal.accentR, pal.accentG, pal.accentB, 1.0f);
                cy += titleSize + 6.0f;
                for (const auto& bText : rd.bullets) {
                    auto bLines = wrapHelpText(bText, maxTextW - 10.0f, bodySize);
                    if (bLines.empty()) bLines.push_back("");
                    for (size_t li = 0; li < bLines.size(); ++li) {
                        if (li == 0) {
                            eatsbits::ui::glyph::drawVectorText(r, "-", lx + 3.0f, cy, bodySize, 0.85f, 0.82f, 0.74f, 0.9f);
                        }
                        drawHelpRichLine(r, bLines[li], lx + 10.0f, cy, bodySize, 0.90f, 0.87f, 0.80f, 0.95f,
                                         pal, mouseX, mouseY, hl.viewY, hl.viewH, hoveredGlossaryTerm);
                        cy += lineH;
                    }
                }
                cy += 4.0f;
            }
        }

        // 5. Stats & Card Tags
        if (!manifest.stats.empty()) {
            cy += 4.0f;
            eatsbits::ui::glyph::drawVectorText(r, "STATS:", lx, cy, headerSize, pal.trimR, pal.trimG, pal.trimB, 0.95f);
            cy += headerStep;
            for (const auto& sd : manifest.stats) {
                auto lines = wrapHelpText(sd.title + " (" + sd.key + "): " + sd.description, maxTextW, bodySize);
                if (lines.empty()) lines.push_back("");
                for (const auto& line : lines) {
                    drawHelpRichLine(r, line, lx, cy, bodySize, 0.65f, 0.88f, 0.95f, 0.92f,
                                     pal, mouseX, mouseY, hl.viewY, hl.viewH, hoveredGlossaryTerm);
                    cy += lineH;
                }
            }
        }
        if (!manifest.tags.empty()) {
            cy += 4.0f;
            eatsbits::ui::glyph::drawVectorText(r, "CARD TYPES:", lx, cy, headerSize, pal.trimR, pal.trimG, pal.trimB, 0.95f);
            cy += headerStep;
            for (const auto& td : manifest.tags) {
                auto lines = wrapHelpText(td.title + ": " + td.description, maxTextW, bodySize);
                if (lines.empty()) lines.push_back("");
                for (const auto& line : lines) {
                    drawHelpRichLine(r, line, lx, cy, bodySize, 0.95f, 0.78f, 0.62f, 0.92f,
                                     pal, mouseX, mouseY, hl.viewY, hl.viewH, hoveredGlossaryTerm);
                    cy += lineH;
                }
            }
        }

        // 5. Alternate Names
        const auto& alts = !manifest.alternateNames.empty() ? manifest.alternateNames : def.alternateNames;
        if (!alts.empty()) {
            cy += 6.0f;
            eatsbits::ui::glyph::drawVectorText(r, "ALTERNATE NAMES:", lx, cy, headerSize, pal.trimR, pal.trimG, pal.trimB, 0.95f);
            cy += headerStep;
            std::string joined;
            for (size_t i = 0; i < alts.size(); ++i) {
                if (i > 0) joined += ", ";
                joined += alts[i];
            }
            for (const auto& line : wrapHelpText(joined, maxTextW, bodySize)) {
                eatsbits::ui::glyph::drawVectorText(r, line.c_str(), lx, cy, bodySize, 0.88f, 0.85f, 0.78f, 0.90f);
                cy += lineH;
            }
            cy += 6.0f;
        }

        // 6. Action Buttons at bottom of Help Sidebar (Hint, New Solvable, Games Library)
        cy += 6.0f;
        auto drawSidebarBtn = [&](float bx, float by, float bw, float bh, const char* label,
                                  float bgR, float bgG, float bgB, float txtR, float txtG, float txtB,
                                  int iconKind) {
            bool hov = (mouseX >= bx && mouseX <= bx + bw && mouseY >= by && mouseY <= by + bh &&
                        mouseY >= hl.viewY && mouseY <= hl.viewY + hl.viewH);
            const bool isExtLink = (iconKind == 4);
            const float fillR = isExtLink ? (hov ? vector_icon::kExternalLinkHoverBgR : vector_icon::kExternalLinkBgR) : (bgR + (hov ? 0.06f : 0.0f));
            const float fillG = isExtLink ? (hov ? vector_icon::kExternalLinkHoverBgG : vector_icon::kExternalLinkBgG) : (bgG + (hov ? 0.05f : 0.0f));
            const float fillB = isExtLink ? (hov ? vector_icon::kExternalLinkHoverBgB : vector_icon::kExternalLinkBgB) : (bgB + (hov ? 0.04f : 0.0f));
            const float outR  = isExtLink ? (hov ? vector_icon::kExternalLinkHoverFgR : vector_icon::kExternalLinkBorderR) : (hov ? pal.accentR : pal.trimR);
            const float outG  = isExtLink ? (hov ? vector_icon::kExternalLinkHoverFgG : vector_icon::kExternalLinkBorderG) : (hov ? pal.accentG : pal.trimG);
            const float outB  = isExtLink ? (hov ? vector_icon::kExternalLinkHoverFgB : vector_icon::kExternalLinkBorderB) : (hov ? pal.accentB : pal.trimB);
            const float fgR   = (isExtLink && hov) ? vector_icon::kExternalLinkHoverFgR : txtR;
            const float fgG   = (isExtLink && hov) ? vector_icon::kExternalLinkHoverFgG : txtG;
            const float fgB   = (isExtLink && hov) ? vector_icon::kExternalLinkHoverFgB : txtB;
            r.drawRoundedRect(bx, by, bw, bh, 4.0f, fillR, fillG, fillB, 0.95f, 2);
            r.drawRoundedRectOutline(bx, by, bw, bh, 4.0f, outR, outG, outB, isExtLink ? 0.88f : 0.80f, 1.1f, 2);
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(10.5f, label);
            const float iconRad = 6.2f;
            const float iconGap = (iconKind > 0) ? (iconRad * 2.0f + 5.0f) : 0.0f;
            const float contentX = bx + (bw - (tw + iconGap)) * 0.5f;
            if (isExtLink) {
                eatsbits::ui::glyph::drawVectorText(r, label, contentX, by + (bh - 10.5f) * 0.5f, 10.5f, fgR, fgG, fgB, 1.0f);
                const float exSz = 11.5f;
                VectorIconRenderer::instance().renderIcon(
                    r, VectorIconId::ExternalLink,
                    contentX + tw + 5.0f, by + (bh - exSz) * 0.5f, exSz, exSz,
                    fgR, fgG, fgB, 0.98f);
            } else {
                if (iconKind > 0) {
                    const float icx = contentX + iconRad;
                    const float icy = by + bh * 0.5f;
                    const float hiR = std::min(1.0f, fgR * 1.25f + 0.15f);
                    const float hiG = std::min(1.0f, fgG * 1.25f + 0.15f);
                    const float hiB = std::min(1.0f, fgB * 1.25f + 0.15f);
                    if (iconKind == 1) {
                        vector_icon::drawSolvableDealIcon(r, icx, icy, iconRad, fgR, fgG, fgB, hiR, hiG, hiB, 1.0f, false);
                    } else if (iconKind == 2) {
                        vector_icon::drawGameLibraryIcon(r, icx, icy, iconRad, fgR, fgG, fgB, hiR, hiG, hiB, 1.0f, false);
                    } else if (iconKind == 3) {
                        vector_icon::drawHintIcon(r, icx, icy, iconRad, fgR, fgG, fgB, hiR, hiG, hiB, 1.0f, false);
                    }
                }
                eatsbits::ui::glyph::drawVectorText(r, label, contentX + iconGap, by + (bh - 10.5f) * 0.5f, 10.5f, fgR, fgG, fgB, 1.0f);
            }
        };

        drawSidebarBtn(hl.hintX, cy, hl.hintW, hl.hintH, "HINT [H]",
                       0.24f, 0.20f, 0.14f, pal.trimR, pal.trimG, pal.trimB, 3);
        drawSidebarBtn(hl.solvableX, cy, hl.solvableW, hl.solvableH, "NEW SOLVABLE",
                       0.16f, 0.28f, 0.22f, 0.92f, 0.96f, 0.88f, 1);
        cy += 32.0f;
        drawSidebarBtn(hl.gamesX, cy, hl.gamesW, hl.gamesH, "GAMES LIBRARY",
                       0.20f, 0.22f, 0.28f, pal.accentR, pal.accentG, pal.accentB, 2);
        cy += 32.0f;
        const char* docsLabel = board.activeGameDef().docSlug.empty() ? "ONLINE DOCS" : "GAME DOCS";
        drawSidebarBtn(hl.docsX, cy, hl.docsW, hl.docsH, docsLabel,
                       vector_icon::kExternalLinkBgR, vector_icon::kExternalLinkBgG, vector_icon::kExternalLinkBgB,
                       vector_icon::kExternalLinkFgR, vector_icon::kExternalLinkFgG, vector_icon::kExternalLinkFgB, 4);
    }

    // Subtle vertical scrollbar indicator when content overflows (compresses on iOS overscroll)
    if (maxScrollY > 1.0f) {
        const float trackX = sb.x + sb.w - 7.0f;
        const float trackY = hl.viewY + 4.0f;
        const float trackW = 4.0f;
        const float trackH = std::max(24.0f, hl.viewH - 8.0f);
        float thumbH = std::max(24.0f, trackH * (hl.viewH / std::max(hl.viewH, hl.contentH)));
        float thumbY = trackY;
        if (helpScrollY < 0.0f) {
            thumbH = std::max(12.0f, thumbH - (-helpScrollY) * 0.45f);
            thumbY = trackY;
        } else if (helpScrollY > maxScrollY) {
            thumbH = std::max(12.0f, thumbH - (helpScrollY - maxScrollY) * 0.45f);
            thumbY = trackY + trackH - thumbH;
        } else {
            const float scrollFrac = helpScrollY / maxScrollY;
            thumbY = trackY + scrollFrac * (trackH - thumbH);
        }
        r.drawRoundedRect(trackX, trackY, trackW, trackH, 2.0f, 0.05f, 0.04f, 0.03f, 0.45f, 2);
        r.drawRoundedRect(trackX, thumbY, trackW, thumbH, 2.0f, pal.accentR, pal.accentG, pal.accentB, 0.85f, 2);
    }

    // Floating Tooltip (Glossary hover, Rule-Strip icon hover, or Mobile click/tap pinned tooltip — outside scissor!)
    std::string activeTipText;
    float activeTipAnchorX = mouseX;
    float activeTipAnchorY = mouseY;
    if (!hoveredGlossaryTerm.empty()) {
        activeTipText = lookupGlossaryTerm(hoveredGlossaryTerm, board);
    } else if (!hoveredRuleTooltip.empty()) {
        activeTipText = hoveredRuleTooltip;
        activeTipAnchorX = hoveredRuleTipX;
        activeTipAnchorY = hoveredRuleTipY;
    } else if (drawerState && !drawerState->pinnedTooltipText.empty()) {
        activeTipText = drawerState->pinnedTooltipText;
        activeTipAnchorX = drawerState->pinnedTooltipX;
        activeTipAnchorY = drawerState->pinnedTooltipY;
    }

    if (!activeTipText.empty()) {
        const auto tipLines = wrapHelpText(activeTipText, 260.0f, 9.5f);
        float maxLineW = 0.0f;
        for (const auto& tl : tipLines) {
            maxLineW = std::max(maxLineW, eatsbits::ui::glyph::getVectorTextWidth(9.5f, tl.c_str()));
        }
        const float tw = std::min(280.0f, maxLineW + 18.0f);
        const float th = 16.0f + static_cast<float>(std::max<size_t>(1, tipLines.size())) * 13.5f;
        const float tx = std::clamp(activeTipAnchorX - tw * 0.5f, 8.0f, std::max(8.0f, width - tw - 8.0f));
        float ty = activeTipAnchorY - th - 10.0f;
        if (ty < 8.0f) {
            ty = std::min(height - th - 8.0f, activeTipAnchorY + 28.0f);
        }
        ty = std::max(8.0f, ty);
        r.drawRoundedRectGradient(tx, ty, tw, th, 5.0f, 0.16f, 0.12f, 0.08f, 0.10f, 0.08f, 0.05f, 0.98f, 3);
        r.drawRoundedRectOutline(tx, ty, tw, th, 5.0f, pal.accentR, pal.accentG, pal.accentB, 0.95f, 1.5f, 3);
        float lineY = ty + 8.0f;
        for (const auto& tl : tipLines) {
            eatsbits::ui::glyph::drawVectorText(r, tl.c_str(), tx + 9.0f, lineY, 9.5f, 0.98f, 0.94f, 0.84f, 1.0f);
            lineY += 13.5f;
        }
    }
}

void computeZoneHighlightBounds(const SolitaireBoard& board, int zoneIdx,
                                float& outX, float& outY, float& outW, float& outH) noexcept {
    const auto& piles = board.piles();
    const float cw = board.cardWidth();
    const float ch = board.cardHeight();
    if (zoneIdx < 0 || static_cast<size_t>(zoneIdx) >= piles.size()) {
        outX = outY = outW = outH = 0.0f;
        return;
    }
    const Pile& target = piles[static_cast<size_t>(zoneIdx)];
    const auto& docZones = board.docManifest().zones;
    size_t docZonesOfSameType = 0;
    for (const auto& zd : docZones) {
        if (zd.zoneIndex < piles.size() && piles[zd.zoneIndex].type == target.type) {
            ++docZonesOfSameType;
        }
    }
    const bool groupByType = (docZones.empty() || docZonesOfSameType <= 1) &&
        (target.type == PileType::Foundation ||
         target.type == PileType::Tableau ||
         target.type == PileType::FreeCell ||
         target.type == PileType::Stock ||
         target.type == PileType::Waste);

    float minX = target.x;
    float minY = target.y;
    float maxX = target.x + cw;
    float maxY = target.y + ch;

    auto expandWithPile = [&](const Pile& p) {
        minX = std::min(minX, p.x);
        minY = std::min(minY, p.y);
        maxX = std::max(maxX, p.x + cw);
        maxY = std::max(maxY, p.y + ch);
        for (const auto& c : p.cards) {
            minX = std::min(minX, c.x);
            minY = std::min(minY, c.y);
            maxX = std::max(maxX, c.x + cw);
            maxY = std::max(maxY, c.y + ch);
        }
    };

    const ZoneDoc* explicitZoneDoc = nullptr;
    for (const auto& zd : docZones) {
        if (zd.zoneIndex == static_cast<uint8_t>(zoneIdx) && zd.zoneIndices.size() > 1) {
            explicitZoneDoc = &zd;
            break;
        }
    }

    if (explicitZoneDoc) {
        for (uint8_t zi : explicitZoneDoc->zoneIndices) {
            if (zi < piles.size()) {
                expandWithPile(piles[zi]);
            }
        }
    } else if (groupByType) {
        for (const auto& p : piles) {
            if (p.type == target.type) {
                expandWithPile(p);
            }
        }
    } else {
        expandWithPile(target);
    }

    outX = minX - 4.0f;
    outY = minY - 4.0f;
    outW = (maxX - minX) + 8.0f;
    outH = (maxY - minY) + 8.0f;
}

bool computeReplayHighlightBounds(const SolitaireBoard& board, const ReplayHighlight& h,
                                  float& outX, float& outY, float& outW, float& outH) noexcept {
    const auto& piles = board.piles();
    const float cw = board.cardWidth();
    const float ch = board.cardHeight();
    if (h.pileIdx >= piles.size() || cw <= 0.0f || ch <= 0.0f) {
        outX = outY = outW = outH = 0.0f;
        return false;
    }

    if (h.kind == HighlightKind::ZoneGroup) {
        computeZoneHighlightBounds(board, static_cast<int>(h.pileIdx), outX, outY, outW, outH);
        return (outW > 0.0f && outH > 0.0f);
    }

    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    bool any = false;
    auto expandRect = [&](float rx, float ry, float rw, float rh) noexcept {
        minX = std::min(minX, rx);
        minY = std::min(minY, ry);
        maxX = std::max(maxX, rx + rw);
        maxY = std::max(maxY, ry + rh);
        any = true;
    };
    auto expandPile = [&](const Pile& p) noexcept {
        expandRect(p.x, p.y, cw, ch);
        for (const auto& c : p.cards) {
            expandRect(c.x, c.y, cw, ch);
        }
    };

    if (h.kind == HighlightKind::Pile) {
        expandPile(piles[h.pileIdx]);
    } else if (h.kind == HighlightKind::PileSpan) {
        const size_t cnt = (h.count == 0) ? 1u : static_cast<size_t>(h.count);
        const size_t endIdx = std::min(piles.size(), static_cast<size_t>(h.pileIdx) + cnt);
        for (size_t pi = h.pileIdx; pi < endIdx; ++pi) {
            expandPile(piles[pi]);
        }
    } else {
        // HighlightKind::CardSpan
        const Pile& p = piles[h.pileIdx];
        if (p.cards.empty()) {
            expandRect(p.x, p.y, cw, ch);
        } else {
            const size_t start = std::min<size_t>(h.startCard, p.cards.size() - 1);
            const size_t end = (h.count == 0)
                ? p.cards.size()
                : std::min<size_t>(p.cards.size(), start + static_cast<size_t>(h.count));
            for (size_t ci = start; ci < end; ++ci) {
                expandRect(p.cards[ci].x, p.cards[ci].y, cw, ch);
            }
        }
    }

    if (!any) {
        outX = outY = outW = outH = 0.0f;
        return false;
    }
    outX = minX - 4.0f;
    outY = minY - 4.0f;
    outW = (maxX - minX) + 8.0f;
    outH = (maxY - minY) + 8.0f;
    return true;
}

namespace {
void drawShadowedEmber(
    eatsbits::ui::BatchRenderer2D& r,
    float x,
    float y,
    float radius,
    float cr,
    float cg,
    float cb,
    float alpha
) {
    if (radius <= 0.1f || alpha <= 0.01f) return;
    // 1. Dark espresso/soot shadow well: carves high-contrast silhouette over white/parchment cards
    r.drawCircleRadialGradient(
        x, y, radius * 2.45f,
        0.04f, 0.02f, 0.01f, alpha * 0.72f,
        0.04f, 0.02f, 0.01f, 0.0f,
        0.0f, 0.0f, 12
    );
    // 2. 3-stop ember: incandescent cream core -> theme accent ring -> soft fade
    r.drawCircleRadial3StopGradient(
        x, y, radius * 1.35f,
        1.0f, 0.98f, 0.88f, alpha,
        cr, cg, cb, alpha * 0.96f,
        cr * 0.55f, cg * 0.30f, cb * 0.08f, 0.0f,
        0.0f, 0.0f, 0.48f, 10
    );
}
} // namespace

int MagicParticleSystem::update(float dt) noexcept {
    if (dt <= 0.0f) return 0;
    int newlyActivated = 0;
    for (size_t i = 0; i < ribbons_.size();) {
        MagicArcRibbon& rib = ribbons_[i];
        if (rib.delay > 0.0f) {
            rib.delay -= dt;
            if (rib.delay <= 0.0f) {
                rib.delay = 0.0f;
            }
            ++i;
            continue;
        }
        rib.age += dt;
        if (rib.age >= rib.travelDuration + rib.fadeDuration) {
            ribbons_[i] = ribbons_.back();
            ribbons_.pop_back();
            continue;
        }
        ++i;
    }
    for (size_t i = 0; i < particles_.size();) {
        MagicParticle& p = particles_[i];
        if (p.delay > 0.0f) {
            p.delay -= dt;
            if (p.delay <= 0.0f) {
                p.delay = 0.0f;
                ++newlyActivated;
            }
            ++i;
            continue;
        }
        p.life += dt;
        if (p.life >= p.maxLife) {
            particles_[i] = particles_.back();
            particles_.pop_back();
            continue;
        }
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vx *= 0.96f;
        p.vy *= 0.96f;
        ++i;
    }
    for (size_t i = 0; i < slashes_.size();) {
        slashes_[i].age += dt;
        if (slashes_[i].age >= slashes_[i].life) {
            slashes_[i] = slashes_.back();
            slashes_.pop_back();
            continue;
        }
        ++i;
    }
    for (size_t i = 0; i < risingElements_.size();) {
        RisingElementFx& re = risingElements_[i];
        if (re.delay > 0.0f) {
            re.delay -= dt;
            if (re.delay < 0.0f) re.delay = 0.0f;
            ++i;
            continue;
        }
        re.age += dt;
        if (re.age >= re.life) {
            risingElements_[i] = std::move(risingElements_.back());
            risingElements_.pop_back();
            continue;
        }
        ++i;
    }
    for (size_t i = 0; i < flyingElements_.size();) {
        FlyingElementFx& fe = flyingElements_[i];
        fe.age += dt;
        if (fe.age >= fe.life) {
            flyingElements_[i] = std::move(flyingElements_.back());
            flyingElements_.pop_back();
            continue;
        }
        ++i;
    }
    return newlyActivated;
}

void MagicParticleSystem::render(eatsbits::ui::BatchRenderer2D& r) const {
    // 1. Tapered comet ribbons (drawn underneath individual embers)
    for (const auto& rib : ribbons_) {
        if (rib.delay > 0.0f || rib.travelDuration <= 0.0f) continue;

        float headT = 1.0f;
        float tailT = 0.0f;
        float headAlpha = 1.0f;
        if (rib.age <= rib.travelDuration) {
            const float u = std::clamp(rib.age / rib.travelDuration, 0.0f, 1.0f);
            headT = 1.0f - (1.0f - u) * (1.0f - u);
            tailT = std::max(0.0f, headT - 0.55f);
            headAlpha = std::clamp(u / 0.12f, 0.0f, 1.0f);
        } else {
            const float f = std::clamp((rib.age - rib.travelDuration) / std::max(0.01f, rib.fadeDuration), 0.0f, 1.0f);
            headT = 1.0f;
            tailT = 0.45f + 0.52f * f;
            headAlpha = 1.0f - f;
        }

        if (headT - tailT <= 0.01f || headAlpha <= 0.01f) continue;

        constexpr int kRibbonPts = 20;
        std::array<Point2D, kRibbonPts> pts{};
        for (int i = 0; i < kRibbonPts; ++i) {
            const float s = static_cast<float>(i) / static_cast<float>(kRibbonPts - 1);
            const float t = tailT + (headT - tailT) * s;
            const float it = 1.0f - t;
            pts[static_cast<size_t>(i)] = Point2D{
                it * it * rib.x0 + 2.0f * it * t * rib.cx + t * t * rib.x1,
                it * it * rib.y0 + 2.0f * it * t * rib.cy + t * t * rib.y1
            };
        }

        // Dark under-stroke for universal contrast on white cards and light themes
        r.drawPathGradient(
            pts.data(), pts.size(), rib.width * 1.9f,
            0.04f, 0.02f, 0.01f, 0.0f,
            0.04f, 0.02f, 0.01f, headAlpha * 0.66f,
            false, true
        );
        // Glowing theme-colored -> incandescent comet core
        r.drawPathGradient(
            pts.data(), pts.size(), rib.width,
            rib.r, rib.g, rib.b, 0.0f,
            1.0f, 0.94f, 0.72f, headAlpha * 0.96f,
            false, true
        );

        // Bright comet head leading the arc
        const Point2D& headPt = pts.back();
        drawShadowedEmber(r, headPt.x, headPt.y, rib.width * 1.05f, rib.r, rib.g, rib.b, headAlpha);
    }

    // 2. Shadowed ember particles
    for (const auto& p : particles_) {
        if (p.delay > 0.0f || p.maxLife <= 0.0f) continue;
        float t = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
        float alpha = (t < 0.18f) ? (t / 0.18f) : (1.0f - (t - 0.18f) / 0.82f);
        alpha = std::clamp(alpha, 0.0f, 1.0f);
        float rad = p.size * (1.15f - 0.50f * t);
        drawShadowedEmber(r, p.x, p.y, rad, p.r, p.g, p.b, alpha);
    }

    // 3. Tapered diagonal blade slashes + impact flash
    for (const auto& sl : slashes_) {
        if (sl.life <= 0.0f) continue;
        const float u = std::clamp(sl.age / sl.life, 0.0f, 1.0f);
        // Brief crimson/colored impact flash across target rect
        const float flashAlpha = (u < 0.35f) ? ((1.0f - u / 0.35f) * 0.42f) : 0.0f;
        if (flashAlpha > 0.005f) {
            r.drawRoundedRect(sl.x, sl.y, sl.w, sl.h, 5.0f, sl.r, sl.g, sl.b, flashAlpha, 3);
        }
        // Fast curved diagonal slash sweep (top-right -> bottom-left)
        const float headT = std::clamp(u / 0.36f, 0.0f, 1.0f);
        const float tailT = std::clamp((u - 0.14f) / 0.72f, 0.0f, 1.0f);
        const float alpha = (u < 0.25f) ? 1.0f : std::clamp(1.0f - (u - 0.25f) / 0.75f, 0.0f, 1.0f);
        if (headT - tailT > 0.01f && alpha > 0.01f) {
            const float x0 = sl.x + sl.w * 0.96f;
            const float y0 = sl.y + sl.h * 0.06f;
            const float cx = sl.x + sl.w * 0.42f;
            const float cy = sl.y + sl.h * 0.42f;
            const float x1 = sl.x + sl.w * 0.04f;
            const float y1 = sl.y + sl.h * 0.94f;
            constexpr int kSlashPts = 18;
            std::array<Point2D, kSlashPts> pts{};
            for (int i = 0; i < kSlashPts; ++i) {
                const float s = static_cast<float>(i) / static_cast<float>(kSlashPts - 1);
                const float t = tailT + (headT - tailT) * s;
                const float it = 1.0f - t;
                pts[static_cast<size_t>(i)] = Point2D{
                    it * it * x0 + 2.0f * it * t * cx + t * t * x1,
                    it * it * y0 + 2.0f * it * t * cy + t * t * y1
                };
            }
            const float slashW = std::clamp(std::min(sl.w, sl.h) * 0.11f, 5.0f, 14.0f);
            r.drawPathGradient(pts.data(), pts.size(), slashW * 1.85f,
                               sl.r, sl.g, sl.b, 0.0f,
                               sl.r, sl.g, sl.b, alpha * 0.75f, false, true);
            r.drawPathGradient(pts.data(), pts.size(), slashW * 0.72f,
                               1.0f, 0.95f, 0.90f, 0.0f,
                               1.0f, 0.98f, 0.96f, alpha * 0.98f, false, true);
        }
    }

    // 4. Rising deck elements (e.g. healing Hearts flowing upward and fading)
    for (const auto& re : risingElements_) {
        if (re.delay > 0.0f || re.life <= 0.0f) continue;
        const float t = std::clamp(re.age / re.life, 0.0f, 1.0f);
        const float easeOut = 1.0f - (1.0f - t) * (1.0f - t);
        const float alpha = (t < 0.16f) ? (t / 0.16f) : std::clamp(1.0f - (t - 0.16f) / 0.84f, 0.0f, 1.0f);
        const float sz = re.baseSize * (0.72f + 0.38f * std::sin(t * 2.4f));
        const float px = re.startX + std::sin(re.swayPhase + t * re.swayFreq) * re.swayAmp;
        const float py = re.startY - re.riseDist * easeOut;
        LowPolyDeckGenerator::drawDeckElement(r, re.element, px - sz * 0.5f, py - sz * 0.5f, sz, sz, alpha * 0.95f, re.seed);
    }

    // 5. Flying deck elements (e.g. weapon arcing to player stat card, shrinking & fading)
    for (const auto& fe : flyingElements_) {
        if (fe.life <= 0.0f) continue;
        const float t = std::clamp(fe.age / fe.life, 0.0f, 1.0f);
        const float ease = t * t * (3.0f - 2.0f * t);
        const float it = 1.0f - ease;
        const float px = it * it * fe.x0 + 2.0f * it * ease * fe.cx + ease * ease * fe.x1;
        const float py = it * it * fe.y0 + 2.0f * it * ease * fe.cy + ease * ease * fe.y1;
        const float sz = fe.startSize + (fe.endSize - fe.startSize) * ease;
        const float alpha = (t < 0.12f) ? (t / 0.12f) : ((t > 0.62f) ? std::clamp(1.0f - (t - 0.62f) / 0.38f, 0.0f, 1.0f) : 1.0f);
        LowPolyDeckGenerator::drawDeckElement(r, fe.element, px - sz * 0.5f, py - sz * 0.5f, sz, sz, alpha * 0.96f, fe.seed);
    }
}

void MagicParticleSystem::spawnSlash(float x, float y, float w, float h, float r, float g, float b, float duration) {
    if (slashes_.size() >= 12) slashes_.erase(slashes_.begin());
    slashes_.push_back(SlashFx{x, y, w, h, r, g, b, 0.0f, std::clamp(duration, 0.18f, 1.2f)});
    // Emit sharp directional impact sparks along the slash diagonal
    auto nextF = [&]() noexcept -> float {
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ & 0xFFFFu) / 65535.0f;
    };
    for (int i = 0; i < 16; ++i) {
        if (particles_.size() >= 220) break;
        const float u = nextF();
        const float px = x + w * (0.90f - 0.80f * u) + (nextF() - 0.5f) * 8.0f;
        const float py = y + h * (0.10f + 0.80f * u) + (nextF() - 0.5f) * 8.0f;
        const float ang = 2.35f + (nextF() - 0.5f) * 1.4f;
        const float spd = 55.0f + nextF() * 110.0f;
        MagicParticle p{};
        p.x = px; p.y = py;
        p.vx = std::cos(ang) * spd;
        p.vy = std::sin(ang) * spd;
        p.life = 0.0f;
        p.maxLife = 0.25f + nextF() * 0.24f;
        p.size = 2.2f + nextF() * 2.4f;
        p.r = r; p.g = g; p.b = b;
        particles_.push_back(p);
    }
}

void MagicParticleSystem::spawnRisingElements(const std::string& element, float x, float y, float w, float h,
                                              int count, uint32_t seed, float duration) {
    auto nextF = [&]() noexcept -> float {
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ & 0xFFFFu) / 65535.0f;
    };
    const int n = std::clamp(count, 1, 16);
    const float baseSz = std::clamp(std::min(w, h) * 0.24f, 14.0f, 34.0f);
    const float riseDist = std::clamp(h * 0.72f, 44.0f, 120.0f);
    for (int i = 0; i < n; ++i) {
        if (risingElements_.size() >= 48) risingElements_.erase(risingElements_.begin());
        RisingElementFx re{};
        re.element = element;
        re.startX = x + w * (0.18f + 0.64f * nextF());
        re.startY = y + h * (0.35f + 0.45f * nextF());
        re.swayAmp = 4.0f + nextF() * 8.0f;
        re.swayFreq = 4.0f + nextF() * 3.5f;
        re.swayPhase = nextF() * 6.28318f;
        re.riseDist = riseDist * (0.80f + 0.40f * nextF());
        re.baseSize = baseSz * (0.75f + 0.45f * nextF());
        re.delay = static_cast<float>(i) * 0.055f;
        re.life = std::clamp(duration, 0.4f, 2.0f) * (0.85f + 0.30f * nextF());
        re.seed = seed;
        risingElements_.push_back(std::move(re));
    }
}

void MagicParticleSystem::spawnFlyingElement(const std::string& element, float x0, float y0, float x1, float y1,
                                             float startSize, float endSize, uint32_t seed, float duration) {
    if (flyingElements_.size() >= 16) flyingElements_.erase(flyingElements_.begin());
    const float mx = (x0 + x1) * 0.5f;
    const float my = (y0 + y1) * 0.5f - std::clamp(std::hypot(x1 - x0, y1 - y0) * 0.24f, 28.0f, 95.0f);
    FlyingElementFx fe{};
    fe.element = element;
    fe.x0 = x0; fe.y0 = y0;
    fe.cx = mx; fe.cy = my;
    fe.x1 = x1; fe.y1 = y1;
    fe.startSize = std::max(12.0f, startSize);
    fe.endSize = std::max(8.0f, endSize);
    fe.age = 0.0f;
    fe.life = std::clamp(duration, 0.22f, 1.5f);
    fe.seed = seed;
    flyingElements_.push_back(std::move(fe));
}

void MagicParticleSystem::spawnZoneBurst(float x, float y, float w, float h, float r, float g, float b) {
    auto nextF = [&]() noexcept -> float {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ & 0xFFFFu) / 65535.0f;
    };
    constexpr size_t kMaxParticles = 180;
    const int count = std::clamp(static_cast<int>((w + h) * 0.16f), 56, 144);
    const float baseSize = std::clamp((w + h) * 0.015f, 2.4f, 4.8f);
    for (int i = 0; i < count; ++i) {
        float u = static_cast<float>(i) / static_cast<float>(count);
        float px = x, py = y, nx = 0.0f, ny = 0.0f;
        if (u < 0.25f) {
            float k = u / 0.25f;
            px = x + k * w; py = y; ny = -1.0f;
        } else if (u < 0.50f) {
            float k = (u - 0.25f) / 0.25f;
            px = x + w; py = y + k * h; nx = 1.0f;
        } else if (u < 0.75f) {
            float k = (u - 0.50f) / 0.25f;
            px = x + (1.0f - k) * w; py = y + h; ny = 1.0f;
        } else {
            float k = (u - 0.75f) / 0.25f;
            px = x; py = y + (1.0f - k) * h; nx = -1.0f;
        }
        MagicParticle p{};
        p.x = px + (nextF() - 0.5f) * 4.0f;
        p.y = py + (nextF() - 0.5f) * 4.0f;
        p.vx = nx * (14.0f + nextF() * 20.0f) + (nextF() - 0.5f) * 10.0f;
        p.vy = ny * (14.0f + nextF() * 20.0f) + (nextF() - 0.5f) * 10.0f;
        p.delay = 0.001f + nextF() * 0.16f;
        p.maxLife = 0.45f + nextF() * 0.30f;
        p.size = baseSize * (0.75f + nextF() * 0.55f);
        p.r = r; p.g = g; p.b = b;
        if (particles_.size() >= kMaxParticles) {
            particles_.erase(particles_.begin());
        }
        particles_.push_back(p);
    }
}

void MagicParticleSystem::spawnArcTrail(float x0, float y0, float x1, float y1, float r, float g, float b,
                                        float cardWidth, float startDelay, bool withRibbon) {
    auto nextF = [&]() noexcept -> float {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ & 0xFFFFu) / 65535.0f;
    };
    const float dist = std::hypot(x1 - x0, y1 - y0);
    const float midX = (x0 + x1) * 0.5f;
    const float midY = std::min(y0, y1) - std::clamp(dist * 0.26f, 24.0f, 110.0f);

    if (withRibbon) {
        constexpr size_t kMaxRibbons = 8;
        MagicArcRibbon rib{};
        rib.x0 = x0; rib.y0 = y0;
        rib.cx = midX; rib.cy = midY;
        rib.x1 = x1; rib.y1 = y1;
        rib.delay = startDelay;
        rib.travelDuration = 0.38f;
        rib.fadeDuration = 0.34f;
        rib.width = std::clamp(cardWidth * 0.062f, 3.6f, 7.2f);
        rib.r = r; rib.g = g; rib.b = b;
        if (ribbons_.size() >= kMaxRibbons) {
            ribbons_.erase(ribbons_.begin());
        }
        ribbons_.push_back(rib);
    }

    constexpr size_t kMaxParticles = 180;
    constexpr int kSteps = 28;
    const float baseSize = std::clamp(cardWidth * 0.044f, 2.5f, 5.2f);
    for (int i = 0; i <= kSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSteps);
        float it = 1.0f - t;
        float bx = it * it * x0 + 2.0f * it * t * midX + t * t * x1;
        float by = it * it * y0 + 2.0f * it * t * midY + t * t * y1;
        MagicParticle p{};
        p.x = bx + (nextF() - 0.5f) * 6.0f;
        p.y = by + (nextF() - 0.5f) * 6.0f;
        p.vx = (nextF() - 0.5f) * 22.0f;
        p.vy = -8.0f - nextF() * 18.0f;
        p.delay = startDelay + 0.001f + t * 0.34f;
        p.maxLife = 0.52f + nextF() * 0.24f;
        p.size = baseSize * (0.70f + (1.0f - std::abs(t - 0.5f)) * 0.60f);
        p.r = r; p.g = g; p.b = b;
        if (particles_.size() >= kMaxParticles) {
            particles_.erase(particles_.begin());
        }
        particles_.push_back(p);
    }
}

namespace {

struct VictoryAirborneCard {
    Card card;
    Card3DTransform xf;
    float alpha{1.0f};
};

struct VictorySourceCard {
    Card card;
    float startX{0.0f};
    float startY{0.0f};
    float pileHomeX{0.0f};
    float pileHomeY{0.0f};
    float origRoll{0.0f};
    uint8_t pileIndex{0};
    uint32_t stackId{0};
    size_t cardIndexInPile{0};
    bool origFaceUp{true};
};

inline float resolveVictoryAmp(float amp, float extent) noexcept {
    return (amp <= 2.0f) ? (amp * extent) : amp;
}

inline uint32_t victoryHash(uint32_t x) noexcept {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

inline float victoryHashFloat(uint32_t x) noexcept {
    return static_cast<float>(victoryHash(x) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

const std::string& activeVictoryAnimOverrideId(const SolitaireBoard& board) noexcept {
    const auto* profVic = SettingsManager::instance().getGameProfile(board.activeGameDef().id);
    if (profVic && profVic->victoryAnimId) {
        return *profVic->victoryAnimId;
    }
    return SettingsManager::instance().settings().victoryAnimId;
}

bool boardHasFoundationCards(const SolitaireBoard& board) noexcept {
    for (const auto& p : board.piles()) {
        if (p.type == PileType::Foundation && !p.cards.empty()) return true;
    }
    return false;
}

bool shouldHideVictoryPileCard(
    const SolitaireBoard& board,
    const Pile& p,
    size_t cIdx,
    const VictoryScriptRuntime* scriptedVictory = nullptr,
    const std::string* previewAnimId = nullptr,
    float previewTime = -1.0f
) noexcept {
    if (scriptedVictory && scriptedVictory->isActive()) {
        const auto src = scriptedVictory->activeSourceMode();
        if (src == VictoryCardSource::SyntheticDeck) return false;
        if (src == VictoryCardSource::AllPiles) return true;
        return boardHasFoundationCards(board) ? (p.type == PileType::Foundation) : true;
    }

    const float vTime = (previewTime >= 0.0f) ? previewTime : board.victorySeconds();
    const std::string& animId = previewAnimId ? *previewAnimId : activeVictoryAnimOverrideId(board);
    std::vector<VictoryStageSpec> stages;
    VictoryAnimRegistry::instance().resolveStages(animId, board.victoryChoreography(), stages);

    for (const auto& s : stages) {
        if (vTime < s.delay) continue;
        if (s.type == VictoryAnimType::DeckDrop) {
            if (s.source == VictoryCardSource::SyntheticDeck) continue;
            if (s.source == VictoryCardSource::AllPiles) return true;
            if (boardHasFoundationCards(board)) {
                if (p.type == PileType::Foundation) return true;
            } else {
                return true;
            }
            continue;
        }
        if (s.source == VictoryCardSource::AllPiles) {
            return true;
        }
        if (s.source == VictoryCardSource::Foundation && p.type == PileType::Foundation) {
            if (s.type == VictoryAnimType::CascadeBounce) {
                const float tLaunch = s.delay + (12.0f - static_cast<float>(cIdx)) * 0.16f + static_cast<float>(p.index) * 0.06f;
                if (vTime >= tLaunch) return true;
            } else {
                return true;
            }
        }
    }
    return false;
}

std::vector<VictorySourceCard> collectVictorySourceCards(
    const SolitaireBoard& board,
    VictoryCardSource source,
    float cw,
    float ch,
    float width,
    float height,
    int32_t countOverride) {
    std::vector<VictorySourceCard> cards;
    if (source != VictoryCardSource::SyntheticDeck) {
        for (const auto& p : board.piles()) {
            if (source == VictoryCardSource::Foundation && p.type != PileType::Foundation) continue;
            for (size_t cIdx = 0; cIdx < p.cards.size(); ++cIdx) {
                VictorySourceCard sc{};
                sc.card = p.cards[cIdx];
                sc.origFaceUp = sc.card.faceUp;
                sc.card.faceUp = true;
                sc.card.flipAngle = 0.0f;
                sc.startX = p.x + cw * 0.5f;
                sc.startY = p.y + ch * 0.5f;
                sc.pileIndex = p.index;
                sc.cardIndexInPile = cIdx;
                cards.push_back(sc);
            }
        }
    }

    if (cards.empty() || source == VictoryCardSource::SyntheticDeck) {
        cards.clear();
        const size_t total = (countOverride > 0) ? static_cast<size_t>(countOverride) : 52u;
        cards.reserve(total);
        for (size_t i = 0; i < total; ++i) {
            VictorySourceCard sc{};
            sc.card.suit = static_cast<Suit>((i / 13u) % 4u);
            sc.card.rank = static_cast<Rank>(1u + (i % 13u));
            sc.card.faceUp = true;
            sc.card.flipAngle = 0.0f;
            sc.startX = width * 0.5f;
            sc.startY = height + ch * 0.45f;
            sc.pileIndex = static_cast<uint8_t>((i / 13u) % 4u);
            sc.cardIndexInPile = i % 13u;
            cards.push_back(sc);
        }
    } else if (countOverride > 0 && static_cast<size_t>(countOverride) < cards.size()) {
        cards.resize(static_cast<size_t>(countOverride));
    }
    return cards;
}

std::vector<VictorySourceCard> collectDeckDropSourceCards(
    const SolitaireBoard& board,
    VictoryCardSource source,
    float cw,
    float ch,
    float width,
    float height,
    int32_t countOverride) {
    std::vector<VictorySourceCard> cards;
    auto gatherFromBoard = [&](bool foundationsOnly) {
        const auto& piles = board.piles();
        for (size_t pIdx = 0; pIdx < piles.size(); ++pIdx) {
            const auto& p = piles[pIdx];
            if (foundationsOnly && p.type != PileType::Foundation) continue;
            const float anchorX = p.x + cw * 0.5f;
            const float anchorY = p.y + ch * 0.5f;
            for (size_t cIdx = 0; cIdx < p.cards.size(); ++cIdx) {
                const Card& c = p.cards[cIdx];
                VictorySourceCard sc{};
                sc.card = c;
                sc.origFaceUp = sc.card.faceUp;
                sc.card.faceUp = true;
                sc.card.flipAngle = 0.0f;
                sc.startX = c.x + cw * 0.5f;
                sc.startY = c.y + ch * 0.5f;
                sc.pileHomeX = anchorX;
                sc.pileHomeY = anchorY;
                sc.origRoll = c.angle;
                sc.pileIndex = p.index;
                sc.stackId = static_cast<uint32_t>(pIdx);
                sc.cardIndexInPile = cIdx;
                cards.push_back(sc);
            }
        }
    };

    if (source == VictoryCardSource::Foundation) {
        gatherFromBoard(true);
        if (cards.empty()) {
            gatherFromBoard(false);
        }
    } else if (source == VictoryCardSource::AllPiles) {
        gatherFromBoard(false);
    }

    if (cards.empty() || source == VictoryCardSource::SyntheticDeck) {
        cards.clear();
        const size_t total = (countOverride > 0) ? static_cast<size_t>(countOverride) : 52u;
        cards.reserve(total);
        for (size_t i = 0; i < total; ++i) {
            const size_t stackIdx = (i / 13u) % 4u;
            const size_t cardInStack = i % 13u;
            VictorySourceCard sc{};
            sc.card.suit = static_cast<Suit>(stackIdx);
            sc.card.rank = static_cast<Rank>(1u + cardInStack);
            sc.card.faceUp = true;
            sc.card.flipAngle = 0.0f;
            sc.startX = width * (0.26f + static_cast<float>(stackIdx) * 0.16f);
            sc.startY = height * 0.24f;
            sc.pileHomeX = sc.startX;
            sc.pileHomeY = sc.startY;
            sc.origRoll = 0.0f;
            sc.pileIndex = static_cast<uint8_t>(stackIdx);
            sc.stackId = static_cast<uint32_t>(stackIdx);
            sc.cardIndexInPile = cardInStack;
            cards.push_back(sc);
        }
    } else if (countOverride > 0 && static_cast<size_t>(countOverride) < cards.size()) {
        cards.resize(static_cast<size_t>(countOverride));
    }
    return cards;
}

inline float reflectIntoBounds(float val, float lo, float hi) noexcept {
    const float span = std::max(1.0f, hi - lo);
    float norm = std::fmod(std::abs(val - lo), span * 2.0f);
    if (norm > span) norm = span * 2.0f - norm;
    return lo + norm;
}

void evaluateVictoryStage(
    const VictoryStageSpec& spec,
    const SolitaireBoard& board,
    float vTime,
    float width,
    float height,
    float cw,
    float ch,
    std::vector<VictoryAirborneCard>& outAirborne) {
    const float stageTime = vTime - spec.delay;
    if (stageTime < 0.0f) return;
    if (spec.duration > 0.0f && stageTime > spec.duration) return;

    const float floorY = height - ch * 0.75f;
    const float centerX = width * 0.5f;
    const float centerY = height * 0.48f;
    const float ax = resolveVictoryAmp(spec.ampX, width);
    const float ay = resolveVictoryAmp(spec.ampY, height);

    if (spec.type == VictoryAnimType::DeckDrop) {
        const auto sourceCards = collectDeckDropSourceCards(board, spec.source, cw, ch, width, height, spec.count);
        if (sourceCards.empty()) return;

        // Group cards by unique board pile (stackId) to identify each deck/stack
        std::vector<uint32_t> stackIds;
        std::vector<size_t> stackCounts;
        std::vector<float> stackHomeX;
        std::vector<float> stackHomeY;
        for (const auto& sc : sourceCards) {
            auto it = std::find(stackIds.begin(), stackIds.end(), sc.stackId);
            if (it == stackIds.end()) {
                stackIds.push_back(sc.stackId);
                stackCounts.push_back(1u);
                stackHomeX.push_back(sc.pileHomeX);
                stackHomeY.push_back(sc.pileHomeY);
            } else {
                ++stackCounts[static_cast<size_t>(it - stackIds.begin())];
            }
        }

        const size_t numStacks = stackIds.size();
        const float speed = std::max(0.25f, spec.speed);
        const float tLift    = 0.60f / speed;
        const float tDrop    = 0.34f / speed;
        const float tScatter = 1.65f / speed;
        const float tHold    = 0.65f / speed;
        const float tVacuum  = 0.92f / speed;
        const float tPause   = 0.24f / speed;
        const float cycleDur = tLift + tDrop + tScatter + tHold + tVacuum + tPause;
        const float stackStagger = (numStacks > 1u)
            ? std::min(0.14f / speed, (0.45f / speed) / static_cast<float>(numStacks - 1u))
            : 0.0f;

        const float minX = cw * 0.65f;
        const float maxX = std::max(minX + 10.0f, width - cw * 0.65f);
        const float minY = ch * 0.65f;
        const float maxY = std::max(minY + 10.0f, height - ch * 0.65f);
        const float tableSpan = std::max(width, height);
        const float dragK = 2.1f * speed;
        const float maxDisp = (1.0f - std::exp(-dragK * tScatter)) / dragK;

        for (size_t i = 0; i < sourceCards.size(); ++i) {
            const auto& sc = sourceCards[i];
            const size_t sIdx = static_cast<size_t>(
                std::find(stackIds.begin(), stackIds.end(), sc.stackId) - stackIds.begin());
            const size_t stackSize = stackCounts[sIdx];
            const float zHome = std::min(22.0f, static_cast<float>(sc.cardIndexInPile) * 0.46f);

            VictoryAirborneCard vac{};
            vac.card = sc.card;
            Card3DTransform xf{};
            xf.baseW = cw;
            xf.baseH = ch;

            const float tStack = stageTime - static_cast<float>(sIdx) * stackStagger;
            if (tStack < 0.0f) {
                xf.cx = sc.startX;
                xf.cy = sc.startY;
                xf.cz = zHome;
                xf.yaw = sc.origFaceUp ? 0.0f : 3.1415926f;
                xf.roll = sc.origRoll;
                vac.xf = xf;
                outAirborne.push_back(vac);
                continue;
            }

            const uint32_t cycleIdx = spec.loop ? static_cast<uint32_t>(tStack / cycleDur) : 0u;
            const float tLocal = spec.loop ? std::fmod(tStack, cycleDur) : std::min(tStack, cycleDur);

            const uint32_t stackSeed = victoryHash(cycleIdx * 7919u + static_cast<uint32_t>(sIdx) * 313u + 97u);
            const float rawDropX = width * (0.24f + 0.52f * victoryHashFloat(stackSeed + 1u));
            const float rawDropY = height * (0.36f + 0.30f * victoryHashFloat(stackSeed + 2u));
            const float dropX = std::clamp(stackHomeX[sIdx] * 0.30f + rawDropX * 0.70f, minX + cw * 0.3f, maxX - cw * 0.3f);
            const float dropY = std::clamp(stackHomeY[sIdx] * 0.20f + rawDropY * 0.80f, minY + ch * 0.3f, maxY - ch * 0.3f);
            const float liftZ = 185.0f + 40.0f * victoryHashFloat(stackSeed + 3u);
            const float liftPitch = (victoryHashFloat(stackSeed + 4u) - 0.5f) * 0.26f;
            const float liftYaw = (victoryHashFloat(stackSeed + 5u) - 0.5f) * 0.22f;
            const float stackRoll = (victoryHashFloat(stackSeed + 6u) - 0.5f) * 0.42f * spec.spin;

            const uint32_t cardSeed = victoryHash(
                cycleIdx * 104729u + static_cast<uint32_t>(sIdx) * 1997u + static_cast<uint32_t>(i) * 977u + 31u);
            const float normHeight = (stackSize > 1u)
                ? (static_cast<float>(sc.cardIndexInPile) / static_cast<float>(stackSize - 1u))
                : 0.5f;
            const float theta = 6.2831853f * victoryHashFloat(cardSeed + 1u);
            const float randSpread = victoryHashFloat(cardSeed + 2u);
            // Wide variance: some cards stay near drop point, others skid far across the felt
            const float targetDist = tableSpan * (0.04f + 0.44f * randSpread) * (0.45f + 0.85f * normHeight);
            const float scatterSpd = targetDist / std::max(0.05f, maxDisp);
            const float vx = std::cos(theta) * scatterSpd;
            const float vy = std::sin(theta) * scatterSpd;
            // In-plane 2D table spin (roll around Z) so cards rest flat at random angles
            const float rollRate = (victoryHashFloat(cardSeed + 3u) - 0.5f) * 10.5f * spec.spin;
            // Monotonic hop height & shared peak timing with restZ order so overlapping cards don't cross in Z
            const float globalOrderFrac = (sourceCards.size() > 1u)
                ? (static_cast<float>(i) / static_cast<float>(sourceCards.size() - 1u))
                : 0.5f;
            const float hopHeight = 12.0f + 46.0f * globalOrderFrac;
            const float hopPeakT = 0.13f / speed;
            const float flutterSign = (victoryHashFloat(cardSeed + 6u) > 0.5f) ? 1.0f : -1.0f;

            const float restX = reflectIntoBounds(dropX + vx * maxDisp, minX, maxX);
            const float restY = reflectIntoBounds(dropY + vy * maxDisp, minY, maxY);
            const float restZ = static_cast<float>(i) * 0.02f;
            const float restRoll = stackRoll + rollRate * maxDisp;
            const float homeYaw = sc.origFaceUp ? 0.0f : 3.1415926f;
            const bool landFaceDown = (victoryHashFloat(cardSeed + 8u) < 0.35f);
            const float restYaw = landFaceDown ? 3.1415926f : 0.0f;

            if (tLocal < tLift) {
                const float u = std::clamp(tLocal / tLift, 0.0f, 1.0f);
                const float ease = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
                const float peakZ = liftZ + static_cast<float>(sc.cardIndexInPile) * 0.90f;
                xf.cx = sc.startX + (dropX - sc.startX) * ease;
                xf.cy = sc.startY + (dropY - sc.startY) * ease;
                xf.cz = zHome + (peakZ - zHome) * ease;
                xf.yaw = homeYaw + liftYaw * std::sin(3.1415926f * u);
                xf.pitch = liftPitch * std::sin(3.1415926f * u);
                xf.roll = sc.origRoll + (stackRoll - sc.origRoll) * ease;
            } else if (tLocal < tLift + tDrop) {
                const float u = std::clamp((tLocal - tLift) / tDrop, 0.0f, 1.0f);
                const float fall = u * u;
                const float peakZ = liftZ + static_cast<float>(sc.cardIndexInPile) * 0.90f;
                const float impactZ = restZ + static_cast<float>(sc.cardIndexInPile) * 0.35f;
                xf.cx = dropX;
                xf.cy = dropY;
                xf.cz = peakZ + (impactZ - peakZ) * fall;
                xf.yaw = homeYaw + liftYaw * (1.0f - fall) * 0.25f;
                xf.pitch = liftPitch * (1.0f - fall) * 0.25f;
                xf.roll = stackRoll;
            } else if (tLocal < tLift + tDrop + tScatter) {
                const float tS = tLocal - (tLift + tDrop);
                const float disp = (1.0f - std::exp(-dragK * tS)) / dragK;
                const float hopRatio = tS / std::max(0.01f, hopPeakT);
                const float hopEnv = hopRatio * std::exp(1.0f - hopRatio); // smooth 0 -> 1 -> 0 single hop
                // Single clean mid-air flip (if changing face-up/down) so cards land flat with zero flicker
                const float flipU = std::clamp(tS / std::max(0.05f, hopPeakT * 2.8f), 0.0f, 1.0f);
                const float flipEase = flipU * flipU * (3.0f - 2.0f * flipU);
                xf.cx = reflectIntoBounds(dropX + vx * disp, minX, maxX);
                xf.cy = reflectIntoBounds(dropY + vy * disp, minY, maxY);
                xf.cz = restZ + hopHeight * hopEnv;
                xf.yaw = homeYaw + (restYaw - homeYaw) * flipEase + flutterSign * 0.18f * hopEnv;
                xf.pitch = -flutterSign * 0.24f * hopEnv;
                xf.roll = stackRoll + rollRate * disp;
            } else if (tLocal < tLift + tDrop + tScatter + tHold) {
                xf.cx = restX;
                xf.cy = restY;
                xf.cz = restZ;
                xf.yaw = restYaw;
                xf.pitch = 0.0f;
                xf.roll = restRoll;
            } else if (tLocal < tLift + tDrop + tScatter + tHold + tVacuum) {
                const float u = std::clamp((tLocal - (tLift + tDrop + tScatter + tHold)) / tVacuum, 0.0f, 1.0f);
                const float cardDelay = 0.28f * victoryHashFloat(cardSeed + 7u);
                const float lu = std::clamp((u - cardDelay) / std::max(0.05f, 1.0f - cardDelay), 0.0f, 1.0f);
                const float smooth = lu * lu * (3.0f - 2.0f * lu);
                const float e = 0.45f * smooth + 0.55f * (lu * lu * lu);
                const float swirlSign = (sIdx % 2u == 0u) ? 1.0f : -1.0f;
                const float arc = std::sin(3.1415926f * lu);
                const float swirl = arc * 0.22f * swirlSign;
                const float dx = sc.startX - restX;
                const float dy = sc.startY - restY;
                xf.cx = restX + dx * e - dy * swirl;
                xf.cy = restY + dy * e + dx * swirl;
                xf.cz = restZ + (zHome - restZ) * e + arc * (95.0f + 45.0f * normHeight);
                xf.yaw = restYaw + (homeYaw - restYaw) * e + arc * 0.20f * swirlSign;
                xf.pitch = arc * 0.26f;
                xf.roll = restRoll + (sc.origRoll - restRoll) * e + arc * 0.65f * swirlSign * spec.spin;
            } else {
                xf.cx = sc.startX;
                xf.cy = sc.startY;
                xf.cz = zHome;
                xf.yaw = homeYaw;
                xf.pitch = 0.0f;
                xf.roll = sc.origRoll;
            }

            vac.xf = xf;
            outAirborne.push_back(vac);
        }
        return;
    }

    if (spec.type == VictoryAnimType::Fireworks) {
        const auto pool = collectVictorySourceCards(board, spec.source, cw, ch, width, height, 0);
        const int32_t rocketCount = (spec.count > 0) ? spec.count : 4;
        const float speed = std::max(0.2f, spec.speed);
        const float tBurst = 0.68f / speed;
        const float cycleDur = spec.loop ? (2.55f / speed) : 10000.0f;

        for (int32_t rIdx = 0; rIdx < rocketCount; ++rIdx) {
            const float tRocket = stageTime - static_cast<float>(rIdx) * spec.stagger;
            if (tRocket < 0.0f) continue;

            const uint32_t burstCycle = spec.loop ? static_cast<uint32_t>(tRocket / cycleDur) : 0u;
            const float tLocal = spec.loop ? std::fmod(tRocket, cycleDur) : tRocket;
            const uint32_t seedBase = static_cast<uint32_t>(rIdx) * 977u + burstCycle * 7919u + 131u;

            const float launchX = width * (0.18f + 0.64f * victoryHashFloat(seedBase + 1u));
            const float launchY = height + ch * 0.45f;
            const float apexX = width * (0.20f + 0.60f * victoryHashFloat(seedBase + 2u));
            const float apexY = height * (0.18f + 0.28f * victoryHashFloat(seedBase + 3u));

            if (tLocal < tBurst) {
                const float u = std::clamp(tLocal / tBurst, 0.0f, 1.0f);
                const float ease = 1.0f - (1.0f - u) * (1.0f - u);
                const float posX = launchX + (apexX - launchX) * ease;
                const float posY = launchY + (apexY - launchY) * ease;

                VictoryAirborneCard vac{};
                vac.card = pool[static_cast<size_t>(seedBase) % pool.size()].card;
                vac.xf.baseW = cw;
                vac.xf.baseH = ch;
                vac.xf.cx = posX;
                vac.xf.cy = posY;
                vac.xf.cz = 45.0f + u * 55.0f;
                vac.xf.yaw = tLocal * 8.0f * spec.spin;
                vac.xf.pitch = 0.35f;
                vac.xf.roll = std::atan2(apexY - launchY, apexX - launchX) + 1.5707963f;
                outAirborne.push_back(vac);
            } else {
                const float tExp = tLocal - tBurst;
                const float dragK = 1.45f;
                const float dragSpan = (1.0f - std::exp(-dragK * tExp)) / dragK;
                const float gravDrop = 0.5f * spec.gravity * tExp * tExp;

                for (int32_t b = 0; b < spec.burstCount; ++b) {
                    const uint32_t bSeed = seedBase + static_cast<uint32_t>(b + 1) * 313u;
                    const float theta = (6.2831853f * static_cast<float>(b)) / static_cast<float>(spec.burstCount)
                                      + (victoryHashFloat(bSeed + 1u) - 0.5f) * 0.35f;
                    const float speedMag = (240.0f + 220.0f * victoryHashFloat(bSeed + 2u)) * speed;
                    const float zDir = (victoryHashFloat(bSeed + 3u) - 0.35f) * 2.0f;

                    const float vx = std::cos(theta) * speedMag;
                    const float vy = std::sin(theta) * speedMag - 90.0f;
                    const float vz = zDir * 140.0f;

                    const float posX = apexX + vx * dragSpan;
                    const float posY = apexY + vy * dragSpan + gravDrop;
                    if (posY > height + ch * 1.4f) continue;

                    VictoryAirborneCard vac{};
                    vac.card = pool[(static_cast<size_t>(bSeed)) % pool.size()].card;
                    vac.xf.baseW = cw;
                    vac.xf.baseH = ch;
                    vac.xf.cx = posX;
                    vac.xf.cy = posY;
                    vac.xf.cz = std::max(5.0f, 80.0f + vz * dragSpan);
                    vac.xf.yaw = tExp * (3.2f + victoryHashFloat(bSeed + 4u) * 4.5f) * spec.spin;
                    vac.xf.pitch = std::sin(tExp * 4.0f + static_cast<float>(b)) * 0.55f;
                    vac.xf.roll = std::cos(tExp * 3.5f + static_cast<float>(b)) * 0.55f;
                    outAirborne.push_back(vac);
                }
            }
        }
        return;
    }

    const auto sourceCards = collectVictorySourceCards(board, spec.source, cw, ch, width, height, spec.count);
    const size_t totalCards = sourceCards.size();
    for (size_t i = 0; i < totalCards; ++i) {
        const auto& sc = sourceCards[i];
        const float tLaunch = (spec.type == VictoryAnimType::CascadeBounce && spec.source == VictoryCardSource::Foundation)
                            ? ((12.0f - static_cast<float>(sc.cardIndexInPile)) * 0.16f + static_cast<float>(sc.pileIndex) * 0.06f)
                            : (static_cast<float>(i) * spec.stagger);
        if (stageTime < tLaunch) continue;

        const float dt = stageTime - tLaunch;
        const uint32_t cardId = static_cast<uint32_t>(sc.pileIndex * 13 + sc.cardIndexInPile + i);

        VictoryAirborneCard vac{};
        vac.card = sc.card;

        Card3DTransform xf{};
        xf.baseW = cw;
        xf.baseH = ch;

        if (spec.type == VictoryAnimType::CascadeBounce) {
            const float vx = ((static_cast<float>(sc.pileIndex) - 1.5f) * 170.0f) + std::sin(static_cast<float>(cardId) * 2.3f) * 85.0f;
            const float rawX = sc.startX + vx * dt * spec.speed;

            const float minX = cw * 0.6f;
            const float maxX = width - cw * 0.6f;
            const float spanX = std::max(10.0f, maxX - minX);
            float normX = std::fmod(std::abs(rawX - minX), spanX * 2.0f);
            if (normX > spanX) normX = spanX * 2.0f - normX;
            const float posX = minX + normX;

            const float bouncePeriod = 1.45f / std::max(0.2f, spec.speed);
            const float cycle = std::fmod(dt, bouncePeriod) / bouncePeriod;
            const int bounceNum = static_cast<int>(dt / bouncePeriod);
            const float decay = std::max(0.25f, 1.0f - static_cast<float>(bounceNum) * 0.12f);
            const float apexH = (decay * 340.0f) + 60.0f;
            float posY = floorY - 4.0f * apexH * cycle * (1.0f - cycle);
            if (dt < 0.35f) {
                const float launchT = dt / 0.35f;
                posY = sc.startY + (posY - sc.startY) * launchT;
            }

            xf.cx = posX;
            xf.cy = posY;
            xf.cz = 45.0f + std::sin(dt * 3.6f + static_cast<float>(cardId)) * 35.0f + (1.0f - cycle) * 30.0f;
            xf.yaw = dt * (3.5f + static_cast<float>(cardId % 4) * 0.6f) * spec.spin;
            xf.pitch = 0.22f + std::sin(dt * 4.0f + static_cast<float>(cardId) * 0.6f) * 0.40f;
            xf.roll = std::cos(dt * 3.0f + static_cast<float>(cardId) * 0.8f) * 0.30f;
        } else if (spec.type == VictoryAnimType::FigureEight) {
            const float phase = dt * spec.speed * 1.45f - static_cast<float>(i) * 0.22f;
            const float targetX = centerX + ax * std::sin(phase);
            const float targetY = centerY + ay * std::sin(2.0f * phase);
            const float blend = std::clamp(dt / 0.45f, 0.0f, 1.0f);
            const float ease = blend * blend * (3.0f - 2.0f * blend);
            xf.cx = sc.startX + (targetX - sc.startX) * ease;
            xf.cy = sc.startY + (targetY - sc.startY) * ease;
            xf.cz = 55.0f + 42.0f * std::cos(phase);
            xf.yaw = dt * 2.2f * spec.spin + std::cos(phase) * 0.45f;
            xf.pitch = 0.25f * std::sin(2.0f * phase);
            xf.roll = 0.35f * std::cos(phase);
        } else if (spec.type == VictoryAnimType::SpiralVortex) {
            const float theta = dt * spec.speed * 2.2f + static_cast<float>(i) * 0.35f;
            const float radialOsc = 0.22f + 0.78f * (0.5f + 0.5f * std::sin(dt * spec.speed * 0.9f + static_cast<float>(i) * 0.16f));
            const float targetX = centerX + ax * radialOsc * std::cos(theta);
            const float targetY = centerY + ay * radialOsc * std::sin(theta);
            const float blend = std::clamp(dt / 0.45f, 0.0f, 1.0f);
            const float ease = blend * blend * (3.0f - 2.0f * blend);
            xf.cx = sc.startX + (targetX - sc.startX) * ease;
            xf.cy = sc.startY + (targetY - sc.startY) * ease;
            xf.cz = 40.0f + 75.0f * (1.0f - radialOsc);
            xf.yaw = theta * 0.7f * spec.spin;
            xf.pitch = 0.35f * std::sin(theta);
            xf.roll = theta + 1.5707963f;
        } else { // OrbitRing
            const float denom = static_cast<float>(std::max<size_t>(1u, totalCards));
            const float theta = dt * spec.speed * 1.5f + (6.2831853f * static_cast<float>(i)) / denom;
            const float targetX = centerX + ax * std::cos(theta);
            const float targetY = centerY + ay * 0.55f * std::sin(theta);
            const float blend = std::clamp(dt / 0.5f, 0.0f, 1.0f);
            const float ease = blend * blend * (3.0f - 2.0f * blend);
            xf.cx = sc.startX + (targetX - sc.startX) * ease;
            xf.cy = sc.startY + (targetY - sc.startY) * ease;
            xf.cz = 75.0f + 55.0f * std::sin(theta);
            xf.yaw = -theta * spec.spin;
            xf.pitch = 0.30f;
            xf.roll = 0.18f * std::cos(theta);
        }

        vac.xf = xf;
        outAirborne.push_back(vac);
    }
}

void updateShowcaseCamera(
    ShowcaseCameraState& cam,
    const SolitaireBoard& board,
    const AutoPlayController& autoPlay,
    int highlightedHelpZone,
    float width,
    float height,
    float dt,
    int directorFocusZone = -1,
    int directorMoveFrom = -1,
    int directorMoveCard = -1,
    int directorMoveTo = -1
) noexcept {
    if (width <= 1.0f || height <= 1.0f) return;

    if (cam.focusX <= 0.0f && cam.focusY <= 0.0f) {
        cam.focusX = width * 0.5f;
        cam.focusY = height * 0.5f;
        cam.targetFocusX = cam.focusX;
        cam.targetFocusY = cam.focusY;
    }
    if (cam.userFocusX <= 0.0f && cam.userFocusY <= 0.0f) {
        cam.userFocusX = width * 0.5f;
        cam.userFocusY = height * 0.5f;
    }

    const auto& piles = board.piles();
    const float cw = board.cardWidth();
    const float ch = board.cardHeight();

    const SolverMove* autoPlayMove = (autoPlay.isPlaying() || autoPlay.isWaitingForMove()) ? autoPlay.peekNextMove() : nullptr;
    const SolverMove* activeMove = autoPlayMove;
    SolverMove dirSynthMove{};
    if (!activeMove && directorMoveFrom >= 0 && directorMoveTo >= 0) {
        dirSynthMove.fromPile = static_cast<uint8_t>(directorMoveFrom);
        dirSynthMove.cardIndex = static_cast<uint8_t>(std::max(0, directorMoveCard));
        dirSynthMove.toPile = static_cast<uint8_t>(directorMoveTo);
        activeMove = &dirSynthMove;
    }

    if (activeMove) {
        const auto& apFx = SettingsManager::instance().settings().autoPlayProfile(autoPlay.activeContext());
        const bool isAutoPlayMove = (autoPlayMove != nullptr);
        const bool fxOutline = !isAutoPlayMove || (apFx.fxEnabled && apFx.fxOutline);
        const bool fxDim     = !isAutoPlayMove || (apFx.fxEnabled && apFx.fxDim);
        const bool fxZoomPan = !isAutoPlayMove || (apFx.fxEnabled && apFx.fxZoomPan);

        const SolverMove* mv = activeMove;
        cam.hasFocusHighlight = (fxDim || fxOutline);
        cam.showFocusOutline = fxOutline;
        if (cam.hasFocusHighlight) {
            cam.focusPileA = static_cast<int>(mv->fromPile);
            cam.focusCardA = static_cast<int>(mv->cardIndex);
            cam.focusPileB = static_cast<int>(mv->toPile);
        } else {
            cam.focusPileA = -1;
            cam.focusCardA = -1;
            cam.focusPileB = -1;
        }
        cam.targetSpotlightAlpha = fxDim ? 0.42f : 0.0f;

        if (fxZoomPan && mv->fromPile < piles.size() && mv->toPile < piles.size()) {
            const Pile& sp = piles[mv->fromPile];
            const Pile& dp = piles[mv->toPile];
            float sx0 = sp.x, sy0 = sp.y, sx1 = sp.x + cw, sy1 = sp.y + ch;
            if (!sp.cards.empty()) {
                const size_t idx = std::min<size_t>(mv->cardIndex, sp.cards.size() - 1);
                sx0 = sp.cards[idx].x;
                sy0 = sp.cards[idx].y;
                sx1 = sx0 + cw;
                sy1 = sp.cards.back().y + ch;
            }
            float dx0 = dp.x, dy0 = dp.y, dx1 = dp.x + cw, dy1 = dp.y + ch;
            if (!dp.cards.empty()) {
                dx0 = dp.cards.back().x;
                dy0 = dp.cards.back().y;
                dx1 = dx0 + cw;
                dy1 = dy0 + ch;
            }
            const float minX = std::min(sx0, dx0);
            const float minY = std::min(sy0, dy0);
            const float maxX = std::max(sx1, dx1);
            const float maxY = std::max(sy1, dy1);
            const float spanW = (maxX - minX) + cw * 1.4f;
            const float spanH = (maxY - minY) + ch * 1.2f;
            const float fitZoom = std::min(width / std::max(spanW, 1.0f), height / std::max(spanH, 1.0f));
            cam.targetZoom = std::clamp(fitZoom, 1.0f, 1.26f);

            const float halfW = (width * 0.5f) / cam.targetZoom;
            const float halfH = (height * 0.5f) / cam.targetZoom;
            const float cx = (minX + maxX) * 0.5f;
            const float cy = (minY + maxY) * 0.5f;
            cam.targetFocusX = (halfW < width * 0.5f) ? std::clamp(cx, halfW, width - halfW) : (width * 0.5f);
            cam.targetFocusY = (halfH < height * 0.5f) ? std::clamp(cy, halfH, height - halfH) : (height * 0.5f);
        } else if (!fxZoomPan) {
            cam.targetZoom = 1.0f;
            cam.targetFocusX = width * 0.5f;
            cam.targetFocusY = height * 0.5f;
        }
    } else if (directorFocusZone >= 0 && static_cast<size_t>(directorFocusZone) < piles.size()) {
        float zx0 = 0.0f, zy0 = 0.0f, zw = 0.0f, zh = 0.0f;
        computeZoneHighlightBounds(board, directorFocusZone, zx0, zy0, zw, zh);
        if (zw > 0.0f && zh > 0.0f) {
            const float spanW = zw + cw * 1.5f;
            const float spanH = zh + ch * 1.2f;
            const float fitZoom = std::min(width / std::max(spanW, 1.0f), height / std::max(spanH, 1.0f));
            cam.targetZoom = std::clamp(fitZoom, 1.0f, 1.22f);
            const float halfW = (width * 0.5f) / cam.targetZoom;
            const float halfH = (height * 0.5f) / cam.targetZoom;
            const float cx = zx0 + zw * 0.5f;
            const float cy = zy0 + zh * 0.5f;
            cam.targetFocusX = (halfW < width * 0.5f) ? std::clamp(cx, halfW, width - halfW) : (width * 0.5f);
            cam.targetFocusY = (halfH < height * 0.5f) ? std::clamp(cy, halfH, height - halfH) : (height * 0.5f);
        } else {
            cam.targetZoom = 1.0f;
            cam.targetFocusX = width * 0.5f;
            cam.targetFocusY = height * 0.5f;
        }
        cam.targetSpotlightAlpha = 0.36f;
        cam.hasFocusHighlight = true;
        cam.showFocusOutline = true;
        cam.focusPileA = directorFocusZone;
        cam.focusCardA = 0;
        cam.focusPileB = -1;
    } else if (highlightedHelpZone >= 0 && static_cast<size_t>(highlightedHelpZone) < piles.size()) {
        cam.targetZoom = 1.0f;
        cam.targetFocusX = width * 0.5f;
        cam.targetFocusY = height * 0.5f;
        cam.targetSpotlightAlpha = 0.34f;
        cam.hasFocusHighlight = true;
        cam.showFocusOutline = true;
        cam.focusPileA = highlightedHelpZone;
        cam.focusCardA = 0;
        cam.focusPileB = -1;
    } else {
        cam.userZoom = std::clamp(cam.userZoom, 1.0f, 3.0f);
        if (cam.userZoom <= 1.002f) {
            cam.userZoom = 1.0f;
            cam.userFocusX = width * 0.5f;
            cam.userFocusY = height * 0.5f;
        } else {
            const float halfW = (width * 0.5f) / cam.userZoom;
            const float halfH = (height * 0.5f) / cam.userZoom;
            cam.userFocusX = (halfW < width * 0.5f) ? std::clamp(cam.userFocusX, halfW, width - halfW) : (width * 0.5f);
            cam.userFocusY = (halfH < height * 0.5f) ? std::clamp(cam.userFocusY, halfH, height - halfH) : (height * 0.5f);
        }
        cam.targetZoom = cam.userZoom;
        cam.targetFocusX = cam.userFocusX;
        cam.targetFocusY = cam.userFocusY;
        cam.targetSpotlightAlpha = 0.0f;
        cam.hasFocusHighlight = false;
        cam.showFocusOutline = false;
        cam.focusPileA = -1;
        cam.focusCardA = -1;
        cam.focusPileB = -1;
    }

    const float dampRate = (cam.userPanActive && !activeMove && directorFocusZone < 0 && highlightedHelpZone < 0)
        ? 24.0f
        : ((activeMove || directorFocusZone >= 0 || highlightedHelpZone >= 0) ? 6.5f : 12.0f);
    const float k = 1.0f - std::exp(-dampRate * std::clamp(dt, 0.0f, 0.05f));
    cam.zoom += (cam.targetZoom - cam.zoom) * k;
    cam.focusX += (cam.targetFocusX - cam.focusX) * k;
    cam.focusY += (cam.targetFocusY - cam.focusY) * k;
    cam.spotlightAlpha += (cam.targetSpotlightAlpha - cam.spotlightAlpha) * k;
}

struct DirectorRuntimeState {
    bool active{false};
    bool finished{false};
    std::vector<DirectorBeat> beats;
    size_t beatIdx{0};
    float beatTimer{0.0f};
    float totalElapsed{0.0f};
    int movesDoneInBeat{0};
    float nextMoveAt{0.0f};
    int highlightZone{-1};
    int moveFocusFrom{-1};
    int moveFocusCard{-1};
    int moveFocusTo{-1};
    float moveFocusTimer{0.0f};
    bool hintMovePrepared{false};
    bool hintMoveExecuted{false};
    float hintMoveExecAt{0.0f};
};

bool loadDirectorTimeline(const std::string& path, std::vector<DirectorBeat>& outBeats) {
    outBeats.clear();
    if (path.empty()) return false;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        std::fclose(f);
        return false;
    }
    std::string content(static_cast<size_t>(sz), '\0');
    if (std::fread(content.data(), 1, content.size(), f) != content.size()) {
        std::fclose(f);
        return false;
    }
    std::fclose(f);

    size_t pos = 0;
    while (pos < content.size()) {
        size_t eol = content.find('\n', pos);
        if (eol == std::string::npos) eol = content.size();
        std::string line = content.substr(pos, eol - pos);
        pos = eol + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        // Format: BEAT|action|durationSec|targetZone|moveCount|wavPath|caption
        std::vector<std::string> fields;
        size_t fStart = 0;
        while (fStart <= line.size()) {
            size_t sep = line.find('|', fStart);
            if (sep == std::string::npos) {
                fields.push_back(line.substr(fStart));
                break;
            }
            fields.push_back(line.substr(fStart, sep - fStart));
            fStart = sep + 1;
        }
        if (fields.size() < 6 || fields[0] != "BEAT") continue;

        DirectorBeat b;
        if (fields[1] == "highlight_zone") b.action = DirectorAction::HighlightZone;
        else if (fields[1] == "play_moves") b.action = DirectorAction::PlayMoves;
        else if (fields[1] == "reset_camera") b.action = DirectorAction::ResetCamera;
        else if (fields[1] == "finish_game") b.action = DirectorAction::FinishGame;
        else if (fields[1] == "move") b.action = DirectorAction::ExplicitMove;
        else if (fields[1] == "draw_stock") b.action = DirectorAction::DrawStock;
        else if (fields[1] == "hint") b.action = DirectorAction::Hint;
        else if (fields[1] == "hint_move") b.action = DirectorAction::HintMove;
        else b.action = DirectorAction::Idle;

        b.durationSec = std::max(0.2f, std::stof(fields[2]));
        b.targetZone = std::stoi(fields[3]);
        b.moveCount = std::max(0, std::stoi(fields[4]));
        b.wavPath = fields[5];
        if (fields.size() > 6) b.caption = fields[6];
        if (fields.size() > 7) b.fromPile = std::stoi(fields[7]);
        if (fields.size() > 8) b.cardIndex = std::stoi(fields[8]);
        if (fields.size() > 9) b.toPile = std::stoi(fields[9]);
        if (fields.size() > 10) b.ghostCards = fields[10];
        if (fields.size() > 11 && !fields[11].empty()) b.ghostDelaySec = std::max(0.0f, std::stof(fields[11]));
        if (fields.size() > 12 && !fields[12].empty()) b.ghostPile = std::stoi(fields[12]);
        if (fields.size() > 13) b.hintText = fields[13];
        if (fields.size() > 14 && !fields[14].empty()) b.hintHoldSec = std::stof(fields[14]);
        outBeats.push_back(std::move(b));
    }
    return !outBeats.empty();
}

void evaluateActiveVictoryAirborne(
    const SolitaireBoard& board,
    float width,
    float height,
    std::vector<VictoryAirborneCard>& outAirborne,
    const VictoryScriptRuntime* scriptedVictory = nullptr,
    const std::string* previewAnimId = nullptr,
    float previewTime = -1.0f) {
    const float cw = board.cardWidth();
    const float ch = board.cardHeight();
    auto sortAirborne = [](std::vector<VictoryAirborneCard>& list) {
        std::stable_sort(list.begin(), list.end(), [](const VictoryAirborneCard& a, const VictoryAirborneCard& b) noexcept {
            if (std::abs(a.xf.cz - b.xf.cz) > 0.01f) return a.xf.cz < b.xf.cz;
            return a.alpha < b.alpha - 0.01f;
        });
    };

    if (scriptedVictory && scriptedVictory->isActive()) {
        auto pushScriptCard = [&](const ScriptedVictoryCard& sc, float alphaMul) {
            if (!sc.visible) return;
            const float a = sc.alpha * alphaMul;
            if (a <= 0.004f) return;
            VictoryAirborneCard vac{};
            vac.card = sc.card;
            vac.xf.cx = sc.x;
            vac.xf.cy = sc.y;
            vac.xf.cz = sc.z;
            vac.xf.baseW = cw * sc.scale;
            vac.xf.baseH = ch * sc.scale;
            vac.xf.yaw = sc.yaw;
            vac.xf.pitch = sc.pitch;
            vac.xf.roll = sc.roll;
            vac.alpha = a;
            outAirborne.push_back(vac);
        };
        if (scriptedVictory->trailEnabled()) {
            const auto& snaps = scriptedVictory->trailSnapshots();
            const size_t nSnaps = snaps.size();
            const float tAlpha = scriptedVictory->trailAlpha();
            for (size_t sIdx = 0; sIdx < nSnaps; ++sIdx) {
                const float ageFrac = static_cast<float>(sIdx + 1u) / static_cast<float>(nSnaps + 1u);
                const float mul = tAlpha * ageFrac;
                for (const auto& sc : snaps[sIdx]) {
                    pushScriptCard(sc, mul);
                }
            }
        }
        for (const auto& sc : scriptedVictory->cards()) {
            pushScriptCard(sc, 1.0f);
        }
        sortAirborne(outAirborne);
        return;
    }

    const float vTime = (previewTime >= 0.0f) ? previewTime : board.victorySeconds();
    const std::string& animId = previewAnimId ? *previewAnimId : activeVictoryAnimOverrideId(board);
    std::vector<VictoryStageSpec> stages;
    VictoryAnimRegistry::instance().resolveStages(animId, board.victoryChoreography(), stages);
    for (const auto& stage : stages) {
        if (stage.trail && stage.trailLength > 0) {
            const int32_t steps = std::clamp(stage.trailLength, 1, 16);
            const float spacing = std::max(0.015f, stage.trailSpacing);
            for (int32_t k = steps; k >= 1; --k) {
                const float sampleT = vTime - static_cast<float>(k) * spacing;
                if (sampleT < stage.delay) continue;
                const size_t beforeCount = outAirborne.size();
                evaluateVictoryStage(stage, board, sampleT, width, height, cw, ch, outAirborne);
                const float ageFrac = 1.0f - (static_cast<float>(k - 1) / static_cast<float>(steps));
                const float gAlpha = std::clamp(stage.trailAlpha * ageFrac, 0.02f, 1.0f);
                for (size_t j = beforeCount; j < outAirborne.size(); ++j) {
                    outAirborne[j].alpha = gAlpha;
                    outAirborne[j].xf.cz = std::max(0.0f, outAirborne[j].xf.cz - 0.02f * static_cast<float>(k));
                }
            }
        }
        evaluateVictoryStage(stage, board, vTime, width, height, cw, ch, outAirborne);
    }
    sortAirborne(outAirborne);
}

class VictoryAudioDriver {
public:
    void reset() noexcept {
        wasVictory_ = false;
        prevVTime_ = -0.001f;
        envelopeStartVTime_ = 0.0f;
        tokens_ = kMaxTokens;
        scheduledCount_ = 0;
        prevGameId_.clear();
        prevOverrideId_.clear();
    }

    void update(
        const SolitaireBoard& board,
        AudioFoleyEngine& foley,
        float width,
        float height,
        float dt,
        bool gatherActive,
        VictoryScriptRuntime* scriptedVictory = nullptr,
        const std::string* previewAnimId = nullptr,
        float previewTime = -1.0f) {
        const bool isPreview = (previewTime >= 0.0f);
        if ((!board.isVictory() && !isPreview) || gatherActive || width <= 1.0f || height <= 1.0f) {
            if (wasVictory_) {
                reset();
            }
            return;
        }

        const float clampedDt = std::clamp(dt, 0.0f, 0.10f);
        tokens_ = std::min(kMaxTokens, tokens_ + clampedDt * kTokenRefillPerSec);
        flushScheduled(foley, clampedDt);

        const float vTime = isPreview ? previewTime : board.victorySeconds();
        const std::string vicOverrideId = previewAnimId ? *previewAnimId : activeVictoryAnimOverrideId(board);

        const bool gameChanged = (prevGameId_ != board.activeGameDef().id);
        const bool overrideChanged = wasVictory_ && (vicOverrideId != prevOverrideId_);
        if (!wasVictory_ || gameChanged || vTime < prevVTime_) {
            wasVictory_ = true;
            prevVTime_ = -0.001f;
            envelopeStartVTime_ = 0.0f;
            tokens_ = kMaxTokens;
            scheduledCount_ = 0;
            prevGameId_ = board.activeGameDef().id;
            prevOverrideId_ = vicOverrideId;
        } else if (overrideChanged) {
            prevOverrideId_ = vicOverrideId;
            envelopeStartVTime_ = vTime;
            scheduledCount_ = 0;
            tokens_ = kMaxTokens;
        }

        if (vTime <= prevVTime_) {
            return;
        }

        const float env = 1.0f;
        const float cw = board.cardWidth();
        const float ch = board.cardHeight();

        if (scriptedVictory && scriptedVictory->isActive()) {
            std::vector<ScriptedVictoryAudioCue> cues;
            scriptedVictory->consumeAudioCues(cues);
            for (const auto& cue : cues) {
                uint16_t sid = FoleySound::Snap;
                if (cue.soundName == "flip") sid = FoleySound::Flip;
                else if (cue.soundName == "deal") sid = FoleySound::Deal;
                else if (cue.soundName == "place") sid = FoleySound::Place;
                else if (cue.soundName == "slide") sid = FoleySound::Slide;
                else if (cue.soundName == "shuffle") sid = FoleySound::Shuffle;
                else if (cue.soundName == "magic" || cue.soundName == "chime") sid = FoleySound::MagicTine;
                fireNow(foley, sid, cue.intensity * env, cue.pan, cue.pitchScale, 1.0f);
            }
            prevVTime_ = vTime;
            return;
        }

        std::vector<VictoryStageSpec> stages;
        VictoryAnimRegistry::instance().resolveStages(
            vicOverrideId, board.victoryChoreography(), stages);
        for (const auto& stage : stages) {
            processStage(stage, board, foley, prevVTime_, vTime, width, height, cw, ch, env);
        }

        prevVTime_ = vTime;
    }

private:
    static constexpr float kPi = 3.14159265358979323846f;
    static constexpr float kHalfPi = 1.5707963267948966f;
    static constexpr float kTwoPi = 6.28318530717958647692f;
    static constexpr float kMaxTokens = 6.0f;
    static constexpr float kTokenRefillPerSec = 10.5f;
    static constexpr size_t kMaxScheduled = 32;

    struct ScheduledHit {
        float delaySec{0.0f};
        uint16_t soundId{FoleySound::Snap};
        float intensity{0.5f};
        float pan{0.0f};
        float pitchScale{1.0f};
    };

    static float panFromX(float x, float width) noexcept {
        if (width <= 1.0f) return 0.0f;
        return std::clamp((x / width) * 2.0f - 1.0f, -0.88f, 0.88f);
    }

    bool consumeToken(float cost = 1.0f) noexcept {
        if (tokens_ < cost) return false;
        tokens_ -= cost;
        return true;
    }

    void fireNow(AudioFoleyEngine& foley, uint16_t soundId, float intensity, float pan, float pitchScale = 1.0f, float tokenCost = 1.0f) noexcept {
        if (intensity <= 0.02f) return;
        if (!consumeToken(tokenCost)) return;
        foley.triggerSound(soundId, std::clamp(intensity, 0.02f, 1.0f), std::clamp(pan, -0.95f, 0.95f), pitchScale);
    }

    void scheduleHit(float delaySec, uint16_t soundId, float intensity, float pan, float pitchScale = 1.0f) noexcept {
        if (intensity <= 0.02f || scheduledCount_ >= kMaxScheduled) return;
        scheduled_[scheduledCount_++] = {std::max(0.0f, delaySec), soundId, std::clamp(intensity, 0.02f, 1.0f), std::clamp(pan, -0.95f, 0.95f), pitchScale};
    }

    void flushScheduled(AudioFoleyEngine& foley, float dt) noexcept {
        size_t writeIdx = 0;
        for (size_t i = 0; i < scheduledCount_; ++i) {
            auto h = scheduled_[i];
            h.delaySec -= dt;
            if (h.delaySec <= 0.0f) {
                if (consumeToken(0.55f)) {
                    foley.triggerSound(h.soundId, h.intensity, h.pan, h.pitchScale);
                }
            } else {
                scheduled_[writeIdx++] = h;
            }
        }
        scheduledCount_ = writeIdx;
    }

    void processStage(
        const VictoryStageSpec& spec,
        const SolitaireBoard& board,
        AudioFoleyEngine& foley,
        float prevVTime,
        float vTime,
        float width,
        float height,
        float cw,
        float ch,
        float env) {
        const float prevStageTime = prevVTime - spec.delay;
        const float stageTime = vTime - spec.delay;
        if (stageTime < 0.0f) return;
        if (spec.duration > 0.0f && prevStageTime > spec.duration) return;

        // Stage intro beat when a stage begins
        if (prevStageTime < 0.0f && stageTime >= 0.0f) {
            switch (spec.type) {
                case VictoryAnimType::FigureEight:
                    fireNow(foley, FoleySound::Shuffle, 0.72f * env, 0.0f, 1.04f, 0.5f);
                    break;
                case VictoryAnimType::SpiralVortex:
                    fireNow(foley, FoleySound::Shuffle, 0.78f * env, 0.0f, 1.08f, 0.5f);
                    break;
                case VictoryAnimType::OrbitRing:
                    fireNow(foley, FoleySound::TexasPitch, 0.68f * env, 0.0f, 1.05f, 0.5f);
                    break;
                default:
                    break;
            }
        }

        const float speed = std::max(0.2f, spec.speed);

        if (spec.type == VictoryAnimType::DeckDrop) {
            const auto sourceCards = collectDeckDropSourceCards(board, spec.source, cw, ch, width, height, spec.count);
            if (sourceCards.empty()) return;

            std::vector<uint32_t> stackIds;
            std::vector<float> stackHomeX;
            for (const auto& sc : sourceCards) {
                if (std::find(stackIds.begin(), stackIds.end(), sc.stackId) == stackIds.end()) {
                    stackIds.push_back(sc.stackId);
                    stackHomeX.push_back(sc.pileHomeX);
                }
            }

            const size_t numStacks = stackIds.size();
            const float stackGain = (numStacks > 4u)
                ? std::sqrt(4.0f / static_cast<float>(numStacks))
                : 1.0f;
            const float deckEnv = env * stackGain;
            const float ddSpeed = std::max(0.25f, spec.speed);
            const float tLift    = 0.60f / ddSpeed;
            const float tDrop    = 0.34f / ddSpeed;
            const float tScatter = 1.65f / ddSpeed;
            const float tHold    = 0.65f / ddSpeed;
            const float tVacuum  = 0.92f / ddSpeed;
            const float tPause   = 0.24f / ddSpeed;
            const float cycleDur = tLift + tDrop + tScatter + tHold + tVacuum + tPause;
            const float tImpact  = tLift + tDrop;
            const float tVacStart = tLift + tDrop + tScatter + tHold;
            const float stackStagger = (numStacks > 1u)
                ? std::min(0.14f / ddSpeed, (0.45f / ddSpeed) / static_cast<float>(numStacks - 1u))
                : 0.0f;

            for (size_t sIdx = 0; sIdx < numStacks; ++sIdx) {
                const float tPrev = prevStageTime - static_cast<float>(sIdx) * stackStagger;
                const float tCur  = stageTime - static_cast<float>(sIdx) * stackStagger;
                if (tCur < 0.0f) continue;

                const uint32_t cycleCur  = spec.loop ? static_cast<uint32_t>(tCur / cycleDur) : 0u;
                const uint32_t cyclePrev = (tPrev >= 0.0f && spec.loop) ? static_cast<uint32_t>(tPrev / cycleDur) : 0u;
                const float localCur  = spec.loop ? std::fmod(tCur, cycleDur) : tCur;
                const float localPrev = (tPrev < 0.0f) ? -1.0f : (spec.loop ? std::fmod(tPrev, cycleDur) : tPrev);

                const uint32_t stackSeed = victoryHash(cycleCur * 7919u + static_cast<uint32_t>(sIdx) * 313u + 97u);
                const float rawDropX = width * (0.24f + 0.52f * victoryHashFloat(stackSeed + 1u));
                const float dropX = stackHomeX[sIdx] * 0.30f + rawDropX * 0.70f;
                const float homePan = panFromX(stackHomeX[sIdx], width);
                const float dropPan = panFromX(dropX, width);

                // Lift start
                const bool lifted = (tPrev < 0.0f && tCur >= 0.0f) || (spec.loop && tPrev >= 0.0f && cycleCur > cyclePrev);
                if (lifted) {
                    const float pitchVar = 0.94f + 0.14f * victoryHashFloat(stackSeed + 7u);
                    fireNow(foley, FoleySound::Drag, 0.36f * deckEnv, homePan, pitchVar, 0.8f);
                }

                // Deck drop impact + card scatter across felt
                const bool impacted = (!lifted && localPrev < tImpact && localCur >= tImpact) || (lifted && localCur >= tImpact);
                if (impacted) {
                    const float basePitch = 0.84f + 0.16f * victoryHashFloat(stackSeed + 8u);
                    fireNow(foley, FoleySound::Place, 0.88f * deckEnv, dropPan, 0.78f * basePitch, 0.7f);
                    for (int c = 0; c < 3; ++c) {
                        const uint32_t cSeed = stackSeed + static_cast<uint32_t>(c + 1) * 419u;
                        const float spread = (victoryHashFloat(cSeed + 1u) - 0.5f) * 0.56f;
                        const float delay = 0.025f + static_cast<float>(c) * 0.045f + victoryHashFloat(cSeed + 2u) * 0.02f;
                        const uint16_t sid = (c == 0) ? FoleySound::Slide : ((c == 1) ? FoleySound::Deal : FoleySound::Snap);
                        const float amp = (0.52f - static_cast<float>(c) * 0.08f) * deckEnv;
                        const float pitch = 0.92f + victoryHashFloat(cSeed + 3u) * 0.34f;
                        scheduleHit(delay, sid, amp, dropPan + spread, pitch);
                    }
                }

                // Vacuum pull back into neat stack
                const bool vacStarted = (!lifted && localPrev < tVacStart && localCur >= tVacStart);
                if (vacStarted) {
                    const float pitchVar = 1.04f + 0.14f * victoryHashFloat(stackSeed + 9u);
                    fireNow(foley, FoleySound::Shuffle, 0.50f * deckEnv, dropPan * 0.5f + homePan * 0.5f, pitchVar, 0.8f);
                    scheduleHit(tVacuum * 0.82f, FoleySound::Snap, 0.44f * deckEnv, homePan, 1.12f);
                }
            }
            return;
        }

        if (spec.type == VictoryAnimType::Fireworks) {
            const int32_t rocketCount = (spec.count > 0) ? spec.count : 4;
            const float tBurst = 0.68f / speed;
            const float cycleDur = spec.loop ? (2.55f / speed) : 10000.0f;

            for (int32_t rIdx = 0; rIdx < rocketCount; ++rIdx) {
                const float tPrev = prevStageTime - static_cast<float>(rIdx) * spec.stagger;
                const float tCur = stageTime - static_cast<float>(rIdx) * spec.stagger;
                if (tCur < 0.0f) continue;

                const uint32_t cycleCur = spec.loop ? static_cast<uint32_t>(tCur / cycleDur) : 0u;
                const uint32_t cyclePrev = (tPrev >= 0.0f && spec.loop) ? static_cast<uint32_t>(tPrev / cycleDur) : 0u;
                const float localCur = spec.loop ? std::fmod(tCur, cycleDur) : tCur;
                const float localPrev = (tPrev < 0.0f) ? -1.0f : (spec.loop ? std::fmod(tPrev, cycleDur) : tPrev);

                const uint32_t seedBase = static_cast<uint32_t>(rIdx) * 977u + cycleCur * 7919u + 131u;
                const float launchX = width * (0.18f + 0.64f * victoryHashFloat(seedBase + 1u));
                const float apexX = width * (0.20f + 0.60f * victoryHashFloat(seedBase + 2u));
                const float launchPan = panFromX(launchX, width);
                const float apexPan = panFromX(apexX, width);

                // Rocket launch crossing (mortar flip + rising wind-drag whooshes)
                const bool launched = (tPrev < 0.0f && tCur >= 0.0f) || (spec.loop && tPrev >= 0.0f && cycleCur > cyclePrev);
                if (launched) {
                    const float pitchVar = 0.92f + 0.18f * victoryHashFloat(seedBase + 5u);
                    fireNow(foley, FoleySound::Flip, 0.56f * env, launchPan, pitchVar, 0.8f);
                    scheduleHit(0.06f / speed, FoleySound::Drag, 0.42f * env, launchPan * 0.7f + apexPan * 0.3f, 1.12f * pitchVar);
                    scheduleHit(0.24f / speed, FoleySound::Drag, 0.38f * env, launchPan * 0.3f + apexPan * 0.7f, 1.38f * pitchVar);
                }

                // Apex explosion crossing (punchy drop pop + crackling deal/snap starburst + subtle sparkle)
                const bool burst = (!launched && localPrev < tBurst && localCur >= tBurst) || (launched && localCur >= tBurst);
                if (burst) {
                    const float basePitch = 0.86f + 0.16f * victoryHashFloat(seedBase + 7u);
                    fireNow(foley, FoleySound::Place, 0.92f * env, apexPan, 0.80f * basePitch, 0.8f);
                    fireNow(foley, FoleySound::Snap, 0.68f * env, apexPan, 1.24f * basePitch, 0.5f);

                    const int crackles = std::clamp(spec.burstCount / 3, 3, 5);
                    for (int c = 0; c < crackles; ++c) {
                        const uint32_t cSeed = seedBase + static_cast<uint32_t>(c + 1) * 419u;
                        const float spread = (victoryHashFloat(cSeed + 1u) - 0.5f) * 0.48f;
                        const float delay = 0.032f + static_cast<float>(c) * 0.034f + victoryHashFloat(cSeed + 2u) * 0.018f;
                        const uint16_t sid = (c % 2 == 0) ? FoleySound::Deal : FoleySound::Snap;
                        const float amp = (0.58f - static_cast<float>(c) * 0.07f) * env;
                        const float pitch = 0.96f + victoryHashFloat(cSeed + 3u) * 0.40f;
                        scheduleHit(delay, sid, amp, apexPan + spread, pitch);
                    }
                    // Subtle glittering ember tail
                    scheduleHit(0.095f, FoleySound::MagicTine, 0.16f * env, apexPan - 0.12f, 1.08f + 0.20f * victoryHashFloat(seedBase + 9u));
                    scheduleHit(0.165f, FoleySound::MagicTine, 0.12f * env, apexPan + 0.14f, 1.26f + 0.22f * victoryHashFloat(seedBase + 11u));
                }
            }
            return;
        }

        if (spec.type == VictoryAnimType::CascadeBounce) {
            const auto sourceCards = collectVictorySourceCards(board, spec.source, cw, ch, width, height, spec.count);
            const float bouncePeriod = 1.45f / speed;
            const float minX = cw * 0.6f;
            const float maxX = width - cw * 0.6f;
            const float spanX = std::max(10.0f, maxX - minX);

            for (size_t i = 0; i < sourceCards.size(); ++i) {
                const auto& sc = sourceCards[i];
                const float tLaunch = (spec.source == VictoryCardSource::Foundation)
                    ? ((12.0f - static_cast<float>(sc.cardIndexInPile)) * 0.16f + static_cast<float>(sc.pileIndex) * 0.06f)
                    : (static_cast<float>(i) * spec.stagger);
                if (stageTime < tLaunch) continue;

                const uint32_t cardId = static_cast<uint32_t>(sc.pileIndex * 13 + sc.cardIndexInPile + i);

                // Card launch peel off foundation
                if (prevStageTime < tLaunch && stageTime >= tLaunch) {
                    const float launchPan = panFromX(sc.startX, width);
                    const float rankNorm = static_cast<float>(12u - std::min<size_t>(12u, sc.cardIndexInPile)) / 12.0f;
                    const float pitch = 0.92f + rankNorm * 0.30f;
                    const uint16_t sid = (i % 4 == 0) ? FoleySound::Flip : FoleySound::Deal;
                    fireNow(foley, sid, 0.50f * env, launchPan, pitch, 0.9f);
                }

                const float dtPrev = std::max(0.0f, prevStageTime - tLaunch);
                const float dtCur = stageTime - tLaunch;
                if (dtCur <= 0.0f) continue;

                const float vx = ((static_cast<float>(sc.pileIndex) - 1.5f) * 170.0f) + std::sin(static_cast<float>(cardId) * 2.3f) * 85.0f;
                const float rawXPrev = sc.startX + vx * dtPrev * speed;
                const float rawXCur = sc.startX + vx * dtCur * speed;

                // Floor bounce crossing (continues indefinitely at decayed energy until animation stops)
                const int bouncePrev = static_cast<int>(dtPrev / bouncePeriod);
                const int bounceCur = static_cast<int>(dtCur / bouncePeriod);
                if (bounceCur > bouncePrev) {
                    float normX = std::fmod(std::abs(rawXCur - minX), spanX * 2.0f);
                    if (normX > spanX) normX = spanX * 2.0f - normX;
                    const float posX = minX + normX;
                    const float decay = std::max(0.25f, 1.0f - static_cast<float>(bounceCur) * 0.12f);
                    const float pitch = std::clamp(1.10f - static_cast<float>(bounceCur) * 0.055f, 0.76f, 1.15f);
                    fireNow(foley, FoleySound::Place, 0.66f * decay * env, panFromX(posX, width), pitch, 1.0f);
                }

                // Left/right screen-edge ricochet
                const int wallPrev = static_cast<int>(std::floor(std::abs(rawXPrev - minX) / spanX));
                const int wallCur = static_cast<int>(std::floor(std::abs(rawXCur - minX) / spanX));
                if (wallCur > wallPrev) {
                    const float decay = std::max(0.35f, 1.0f - static_cast<float>(bounceCur) * 0.10f);
                    const float wallPan = (wallCur % 2 == 1) ? 0.86f : -0.86f;
                    fireNow(foley, FoleySound::Snap, 0.34f * decay * env, wallPan, 1.18f, 0.9f);
                }
            }
            return;
        }

        if (spec.type == VictoryAnimType::FigureEight) {
            // OrbitRing variant: alternating left-right / right-left Doppler passes matching the figure-8 weave
            const float phasePrev = std::max(0.0f, prevStageTime) * speed * 1.45f;
            const float phaseCur = stageTime * speed * 1.45f;
            const int passPrev = static_cast<int>(std::floor(phasePrev / kHalfPi));
            const int passCur = static_cast<int>(std::floor(phaseCur / kHalfPi));
            if (passCur > passPrev) {
                const float dir = (passCur % 2 == 0) ? 1.0f : -1.0f;
                const float pitchShift = (passCur % 2 == 0) ? 1.00f : 1.07f;
                fireNow(foley, FoleySound::Drag, 0.40f * env, -0.46f * dir, 1.02f * pitchShift, 0.8f);
                scheduleHit(0.055f / speed, FoleySound::Snap, 0.25f * env, 0.0f, 1.12f * pitchShift);
                scheduleHit(0.110f / speed, FoleySound::Slide, 0.30f * env, 0.46f * dir, 1.22f * pitchShift);
            }
            return;
        }

        if (spec.type == VictoryAnimType::SpiralVortex) {
            // OrbitRing variant: faster swirling Doppler passes whose pan width and pitch breathe with vortex radius
            const float thetaPrev = std::max(0.0f, prevStageTime) * speed * 2.2f;
            const float thetaCur = stageTime * speed * 2.2f;
            const int passPrev = static_cast<int>(std::floor(thetaPrev / kHalfPi));
            const int passCur = static_cast<int>(std::floor(thetaCur / kHalfPi));
            if (passCur > passPrev) {
                const float dir = (spec.spin >= 0.0f) ? 1.0f : -1.0f;
                const float radialOsc = 0.22f + 0.78f * (0.5f + 0.5f * std::sin(stageTime * speed * 0.9f));
                const float panSpan = 0.22f + 0.38f * radialOsc;             // Tight center -> wide sweep
                const float pitchTight = 1.22f - 0.26f * radialOsc;        // Higher pitch when pulled tight
                const float sweepScale = 0.78f + 0.34f * radialOsc;        // Faster sweep when pulled tight
                fireNow(foley, FoleySound::Drag, 0.40f * env, -panSpan * dir, 1.02f * pitchTight, 0.8f);
                scheduleHit((0.050f * sweepScale) / speed, FoleySound::Snap, 0.26f * env, 0.0f, 1.14f * pitchTight);
                scheduleHit((0.100f * sweepScale) / speed, FoleySound::Slide, 0.30f * env, panSpan * dir, 1.24f * pitchTight);
            }
            return;
        }

        // OrbitRing: 3D tilted carousel Doppler passes
        {
            const float thetaPrev = std::max(0.0f, prevStageTime) * speed * 1.5f;
            const float thetaCur = stageTime * speed * 1.5f;
            const int passPrev = static_cast<int>(std::floor(thetaPrev / kHalfPi));
            const int passCur = static_cast<int>(std::floor(thetaCur / kHalfPi));
            if (passCur > passPrev) {
                const float dir = (spec.spin >= 0.0f) ? 1.0f : -1.0f;
                fireNow(foley, FoleySound::Drag, 0.40f * env, -0.36f * dir, 1.04f, 0.8f);
                scheduleHit(0.055f / speed, FoleySound::Snap, 0.25f * env, 0.0f, 1.14f);
                scheduleHit(0.110f / speed, FoleySound::Slide, 0.30f * env, 0.36f * dir, 1.24f);
            }
        }
    }

    bool wasVictory_{false};
    float prevVTime_{-0.001f};
    float envelopeStartVTime_{0.0f};
    float tokens_{kMaxTokens};
    std::array<ScheduledHit, kMaxScheduled> scheduled_{};
    size_t scheduledCount_{0};
    std::string prevGameId_;
    std::string prevOverrideId_;
};

} // namespace

void TableRenderer::renderBoard(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireBoard& board,
    float width,
    float height,
    int draggedPile,
    int draggedCardIdx,
    float dragOffsetX,
    float dragOffsetY,
    int hoveredButtonId,
    bool /*menuOpen*/,
    MenuAnchor menuAnchor,
    bool menuFlowVertical,
    bool isDraggingMenu,
    MenuAnchor dragPreviewAnchor,
    bool dragPreviewFlowVertical,
    bool isGesturing,
    float gestureStartX,
    float gestureStartY,
    float gestureCurX,
    float gestureCurY,
    const eatsbits::ui::LightSource2D* dynamicLight,
    const class AutoPlayController* autoPlay,
    bool helpOpen,
    int highlightedHelpZone,
    float helpScrollY,
    float helpMouseX,
    float helpMouseY,
    const HelpOddsInfo* helpOdds,
    const MagicParticleSystem* magicParticles,
    const HintHighlight* hintHighlight,
    bool screensaverMode,
    const ShowcaseCameraState* showcaseCamera,
    bool hideHud,
    float dragPivotAngle,
    float dragGrabLocalX,
    float dragGrabLocalY,
    const float* dragChainAngles,
    size_t dragChainCount,
    const std::vector<GhostCardCue>* ghostCards,
    const LiveDemoStage* helpLiveDemo,
    const VictoryGatherState* victoryGather,
    bool flushPostFxBeforeHud,
    const float* dragChainPosX,
    const float* dragChainPosY,
    float helpAnim,
    const VictoryScriptRuntime* scriptedVictory,
    const VictoryPreviewState* victoryPreview,
    const HelpDrawerRenderState* helpDrawerState
) {
    const ThemePalette pal = getPalette(board.tableTheme());
    // Overhead table illumination: dynamic swaying light or centered static default
    const eatsbits::ui::LightSource2D light = dynamicLight ? *dynamicLight : eatsbits::ui::LightSource2D{width * 0.5f, height * 0.28f, 550.0f, 1.0f};

    if (eatsbits::ui::isGpuBackend(r.getBackendType()) && CardTextureCache::instance().isAtlasDirty()) {
        CardTextureCache::instance().buildGpuAtlas(r);
    }

    // Activate physical 3D scene illumination & natural light-source vignette for tabletop and cards
    r.setSceneLightingActive(true);

    const bool camZoomed = (showcaseCamera && showcaseCamera->zoom > 1.002f);
    if (camZoomed) {
        r.setCameraTransform(showcaseCamera->zoom, showcaseCamera->focusX, showcaseCamera->focusY, width * 0.5f, height * 0.5f);
    }

    // 1. Static Table Chrome (Recorded once into FBO cache and blitted via fast memcpy!)
    static TableThemeId s_cachedTheme = static_cast<TableThemeId>(-1);
    static GameVariant s_cachedVariant = GameVariant::KlondikeDraw1;
    static float s_cachedW = 0.0f;
    static float s_cachedH = 0.0f;
    static bool s_cachedMarkings = true;

    const auto* profMark = SettingsManager::instance().getGameProfile(board.activeGameDef().id);
    const bool showMarkings = (profMark && profMark->showTableMarkings)
        ? *profMark->showTableMarkings
        : SettingsManager::instance().settings().showTableMarkings;

    const bool themeOrSizeChanged =
        (s_cachedTheme != board.tableTheme() ||
         std::abs(s_cachedW - width) > 0.5f ||
         std::abs(s_cachedH - height) > 0.5f);
    if (themeOrSizeChanged ||
        s_cachedVariant != board.variant() ||
        s_cachedMarkings != showMarkings) {
        r.invalidateChromeCache();
        if (themeOrSizeChanged) {
            ProceduralBackgroundSystem::instance().invalidateCache();
        }
        s_cachedTheme = board.tableTheme();
        s_cachedVariant = board.variant();
        s_cachedMarkings = showMarkings;
        s_cachedW = width;
        s_cachedH = height;
    }

    if (!camZoomed && r.isChromeCacheValid()) {
        r.drawCachedChrome(1.0f);
    } else if (!camZoomed && r.beginChromeRecording()) {
        drawStaticTableChrome(r, board, width, height, pal, light);
        r.endChromeRecording();
    } else {
        drawStaticTableChrome(r, board, width, height, pal, light);
    }

    // 2. Bottom-Center Live Telemetry Watermark (Language-Free Iconic Seed, Score, Moves, Timer)
    if (showMarkings && !hideHud) {
        const int mins = static_cast<int>(board.elapsedSeconds()) / 60;
        const int secs = static_cast<int>(board.elapsedSeconds()) % 60;
        const float fontSz = 11.2f;
        const float iconR = 5.2f;
        const float iconGap = 5.0f;
        const float itemGap = 18.0f;
        const float alpha = 0.62f;

        char seedBuf[24], scoreBuf[24], movesBuf[24], timeBuf[24];
        std::snprintf(seedBuf, sizeof(seedBuf), "#%u", board.seed());
        std::snprintf(scoreBuf, sizeof(scoreBuf), "%d", board.score());
        std::snprintf(movesBuf, sizeof(movesBuf), "%u", board.moveCount());
        std::snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", mins, secs);

        std::string extraStats;
        const auto& bb = board.blackboard();
        if (!bb.intStats.empty()) {
            int shown = 0;
            for (const auto& [k, v] : bb.intStats) {
                if (shown >= 4) break;
                char tmp[48];
                std::snprintf(tmp, sizeof(tmp), "    %s: %d", k.c_str(), v);
                extraStats += tmp;
                ++shown;
            }
        }

        const bool showSeed = (width >= 720.0f);
        const float wSeed  = showSeed ? (iconR * 2.0f + iconGap + eatsbits::ui::glyph::getVectorTextWidth(fontSz, seedBuf) + itemGap) : 0.0f;
        const float wScore = iconR * 2.0f + iconGap + eatsbits::ui::glyph::getVectorTextWidth(fontSz, scoreBuf) + itemGap;
        const float wMoves = iconR * 2.0f + iconGap + eatsbits::ui::glyph::getVectorTextWidth(fontSz, movesBuf) + itemGap;
        const float wTime  = iconR * 2.0f + iconGap + eatsbits::ui::glyph::getVectorTextWidth(fontSz, timeBuf);
        const float wExtra = extraStats.empty() ? 0.0f : eatsbits::ui::glyph::getVectorTextWidth(fontSz, extraStats.c_str());

        const float totalW = wSeed + wScore + wMoves + wTime + wExtra;
        float cxCursor = std::max(12.0f + board.safeLeft(), (width - totalW) * 0.5f);
        const float textY = height - 16.0f - board.safeBottom();
        const float iconY = textY + fontSz * 0.48f;

        if (showSeed) {
            vector_icon::drawSeedIcon(r, cxCursor + iconR, iconY, iconR * 1.05f,
                                      pal.trimR, pal.trimG, pal.trimB,
                                      pal.accentR, pal.accentG, pal.accentB, alpha, false);
            cxCursor += iconR * 2.0f + iconGap;
            eatsbits::ui::glyph::drawVectorText(r, seedBuf, cxCursor, textY, fontSz, pal.trimR, pal.trimG, pal.trimB, alpha);
            cxCursor += eatsbits::ui::glyph::getVectorTextWidth(fontSz, seedBuf) + itemGap;
        }

        vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::Crown, cxCursor + iconR, iconY, iconR,
                                      pal.trimR, pal.trimG, pal.trimB, alpha);
        cxCursor += iconR * 2.0f + iconGap;
        eatsbits::ui::glyph::drawVectorText(r, scoreBuf, cxCursor, textY, fontSz, pal.trimR, pal.trimG, pal.trimB, alpha);
        cxCursor += eatsbits::ui::glyph::getVectorTextWidth(fontSz, scoreBuf) + itemGap;

        vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::MoveArrow, cxCursor + iconR, iconY, iconR,
                                      pal.trimR, pal.trimG, pal.trimB, alpha);
        cxCursor += iconR * 2.0f + iconGap;
        eatsbits::ui::glyph::drawVectorText(r, movesBuf, cxCursor, textY, fontSz, pal.trimR, pal.trimG, pal.trimB, alpha);
        cxCursor += eatsbits::ui::glyph::getVectorTextWidth(fontSz, movesBuf) + itemGap;

        vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::Clock, cxCursor + iconR, iconY, iconR,
                                      pal.trimR, pal.trimG, pal.trimB, alpha);
        cxCursor += iconR * 2.0f + iconGap;
        eatsbits::ui::glyph::drawVectorText(r, timeBuf, cxCursor, textY, fontSz, pal.trimR, pal.trimG, pal.trimB, alpha);
        cxCursor += eatsbits::ui::glyph::getVectorTextWidth(fontSz, timeBuf);

        if (!extraStats.empty()) {
            eatsbits::ui::glyph::drawVectorText(r, extraStats.c_str(), cxCursor, textY, fontSz, pal.trimR, pal.trimG, pal.trimB, alpha);
        }
    }

    // 3. Resting Cards (culls buried invisible cards in Stock/Waste/Foundation!)
    const float cw = board.cardWidth();
    const float ch = board.cardHeight();
    const auto& piles = board.piles();
    s_cardBadgeScale = std::clamp(board.blackboard().cardBadgeScale, 0.5f, 2.5f);

    // 2b. Diegetic Tabletop Zone Badges & Info/Score Cards (responsive world-space, beneath moving/dragged cards)
    if (!hideHud) {
        s_statHudHit.toggleRects.clear();
        s_statHudHit.buttonRects.clear();
        s_statHudHit.hasLastCard = false;
        const auto& bb = board.blackboard();
        const int statMode = std::clamp(SettingsManager::instance().settings().statCardMode, 0, 2);

        // Precompute occupied card/pile rects for smart empty-space auto-placement
        struct BoardRect { float x, y, w, h; };
        static thread_local std::vector<BoardRect> occupiedRects;
        occupiedRects.clear();
        if (occupiedRects.capacity() < piles.size() * 2 + 8) {
            occupiedRects.reserve(piles.size() * 2 + 8);
        }
        float minLeft = width, maxRight = 0.0f, minTop = height, maxBottom = 0.0f;
        bool hasTableau = false;
        for (const auto& p : piles) {
            if (p.type == PileType::Tableau) {
                minLeft = std::min(minLeft, p.x);
                maxRight = std::max(maxRight, p.x + cw);
                minTop = std::min(minTop, p.y);
                maxBottom = std::max(maxBottom, p.y + ch);
                hasTableau = true;
            }
            if (p.cards.empty()) {
                occupiedRects.push_back(BoardRect{p.x, p.y, cw, ch});
            } else {
                // Include first and last card in each pile to cover full fanned extent
                const auto& c0 = p.cards.front();
                occupiedRects.push_back(BoardRect{c0.targetX, c0.targetY, cw, ch});
                if (p.cards.size() > 1) {
                    const auto& c1 = p.cards.back();
                    occupiedRects.push_back(BoardRect{c1.targetX, c1.targetY, cw, ch});
                }
            }
        }

        auto findBestOpenRect = [&](float boxW, float boxH, float& outX, float& outY, float& outOverlap) {
            const float pad = 10.0f;
            const float safeL = board.safeLeft() + 12.0f;
            const float safeR = width - board.safeRight() - 12.0f;
            const float safeT = board.safeTop() + 14.0f;
            const float safeB = height - board.safeBottom() - 42.0f; // clear bottom telemetry rail
            const float midX = std::clamp((safeL + safeR - boxW) * 0.5f, safeL, std::max(safeL, safeR - boxW));
            const float midY = std::clamp((safeT + safeB - boxH) * 0.5f, safeT, std::max(safeT, safeB - boxH));

            std::array<std::pair<float, float>, 9> candidates = {{
                {safeR - boxW, safeT},                                                       // 0: Top-Right (preferred)
                {safeR - boxW, safeB - boxH},                                                // 1: Bottom-Right
                {safeL,        safeT},                                                       // 2: Top-Left
                {safeL,        safeB - boxH},                                                // 3: Bottom-Left
                {safeR - boxW, midY},                                                        // 4: Mid-Right
                {safeL,        midY},                                                        // 5: Mid-Left
                {midX,         safeT},                                                       // 6: Top-Center
                {hasTableau ? (maxRight + 14.0f) : (safeR - boxW), std::clamp(minTop, safeT, std::max(safeT, safeB - boxH))}, // 7: Right of Board
                {hasTableau ? (minLeft - boxW - 14.0f) : safeL,    std::clamp(minTop, safeT, std::max(safeT, safeB - boxH))}  // 8: Left of Board
            }};

            float bestScore = 1e30f;
            float bestOverlap = 0.0f;
            float bestX = safeR - boxW;
            float bestY = safeT;

            for (size_t ci = 0; ci < candidates.size(); ++ci) {
                const float cx = std::clamp(candidates[ci].first, safeL, std::max(safeL, safeR - boxW));
                const float cy = std::clamp(candidates[ci].second, safeT, std::max(safeT, safeB - boxH));
                float overlap = 0.0f;
                for (const auto& o : occupiedRects) {
                    const float ix = std::min(cx + boxW + pad, o.x + o.w) - std::max(cx - pad, o.x);
                    const float iy = std::min(cy + boxH + pad, o.y + o.h) - std::max(cy - pad, o.y);
                    if (ix > 0.0f && iy > 0.0f) {
                        overlap += ix * iy;
                    }
                }
                // Tiny tie-breaker preserves clean corner preference among zero-overlap spots
                const float score = overlap + static_cast<float>(ci) * 1.5f;
                if (score < bestScore) {
                    bestScore = score;
                    bestOverlap = overlap;
                    bestX = cx;
                    bestY = cy;
                }
            }
            outX = bestX;
            outY = bestY;
            outOverlap = bestOverlap;
        };

        bool hasVisibleBadge = false;
        for (const auto& badge : bb.badges) {
            if (badge.text.empty()) continue;
            if (badge.floatDurationSec > 0.0f && badge.ageSec >= badge.floatDurationSec) continue;
            hasVisibleBadge = true;
            break;
        }
        const bool hasAnyStatHud = !bb.widgetCards.empty() || hasVisibleBadge;

        if (statMode == 1 && hasAnyStatHud) {
            // Unified Collapsed Pill: hides all stat cards & badges into a single sleek corner tab
            std::string pillLabel = "STATS";
            for (const auto& wc : bb.widgetCards) {
                if (!wc.title.empty()) {
                    pillLabel = wc.title;
                    break;
                }
            }
            pillLabel += "  [+]";
            const float pFontSz = 10.5f;
            const float textW = static_cast<float>(pillLabel.size()) * pFontSz * 0.60f;
            const float pillW = std::clamp(textW + 18.0f, 92.0f, 220.0f);
            const float pillH = 24.0f;
            float px = 0.0f, py = 0.0f, pOverlap = 0.0f;
            findBestOpenRect(pillW, pillH, px, py, pOverlap);

            const bool hov = (s_statHudHit.mouseX >= px && s_statHudHit.mouseX <= px + pillW &&
                              s_statHudHit.mouseY >= py && s_statHudHit.mouseY <= py + pillH);
            r.drawRectDropShadow(px, py, pillW, pillH, 5.0f, 3.0f, light, 0.36f);
            r.drawRoundedRect(px, py, pillW, pillH, 5.0f,
                              hov ? 0.98f : 0.94f, hov ? 0.94f : 0.90f, hov ? 0.86f : 0.82f, 0.94f, 3);
            r.drawRoundedRectOutline(px, py, pillW, pillH, 5.0f,
                                     hov ? 0.78f : 0.56f, hov ? 0.62f : 0.48f, hov ? 0.34f : 0.36f, 0.90f, 1.2f, 3);
            eatsbits::ui::glyph::drawVectorText(r, pillLabel, px + (pillW - textW) * 0.5f, py + (pillH - pFontSz) * 0.5f,
                                                pFontSz, 0.22f, 0.16f, 0.10f, 0.98f);
            s_statHudHit.toggleRects.push_back({px, py, pillW, pillH});
        }

        if (statMode == 0) {
        const float badgeFontSz = std::clamp(cw * 0.12f, 5.5f, 12.0f);
        const float badgePadX = std::clamp(cw * 0.06f, 3.0f, 6.0f);
        const float badgePadY = std::clamp(cw * 0.035f, 2.0f, 3.5f);
        const float badgeGap = std::clamp(cw * 0.055f, 2.5f, 6.0f);
        const float badgePillH = badgeFontSz + badgePadY * 2.0f;

        for (const auto& badge : bb.badges) {
            if (badge.text.empty()) continue;
            if (badge.zoneIdx < 0 || static_cast<size_t>(badge.zoneIdx) >= piles.size()) continue;
            float badgeAlpha = 1.0f;
            float floatOffsetY = 0.0f;
            if (badge.floatDurationSec > 0.0f) {
                const float t = badge.ageSec / badge.floatDurationSec;
                if (t >= 1.0f) continue;
                constexpr float kFadeInSec = 0.15f;
                const float inT = std::clamp(badge.ageSec / kFadeInSec, 0.0f, 1.0f);
                const float fadeIn = inT * (2.0f - inT);
                const float outSpan = std::max(0.01f, badge.floatDurationSec - kFadeInSec);
                const float outT = std::clamp((badge.ageSec - kFadeInSec) / outSpan, 0.0f, 1.0f);
                const float fadeOut = std::pow(1.0f - outT, 1.35f);
                badgeAlpha = fadeIn * fadeOut;
                if (badgeAlpha <= 0.005f) continue;
                const float easeRise = 1.0f - (1.0f - t) * (1.0f - t);
                floatOffsetY = std::clamp(ch * 0.42f, 24.0f, 52.0f) * easeRise;
            }
            const auto& zp = piles[static_cast<size_t>(badge.zoneIdx)];
            const float textW = static_cast<float>(badge.text.size()) * badgeFontSz * 0.60f;
            const float pillW = std::max(cw * 0.28f, textW + badgePadX * 2.0f);
            float bx = zp.x + (cw - pillW) * 0.5f;
            float by = zp.y - badgePillH - badgeGap;
            if (badge.anchor == "bottom") {
                by = zp.y + ch + badgeGap;
            } else if (badge.anchor == "right") {
                bx = zp.x + cw + badgeGap;
                by = zp.y + (ch - badgePillH) * 0.5f;
            } else if (badge.anchor == "left") {
                bx = zp.x - pillW - badgeGap;
                by = zp.y + (ch - badgePillH) * 0.5f;
            }
            bx = std::clamp(bx, 3.0f, std::max(3.0f, width - pillW - 3.0f));
            by = std::clamp(by, 3.0f, std::max(3.0f, height - badgePillH - 3.0f));
            by = std::max(3.0f, by - floatOffsetY);

            const float bgR = badge.highlight ? 0.28f : pal.woodR0 * 0.68f;
            const float bgG = badge.highlight ? 0.22f : pal.woodG0 * 0.68f;
            const float bgB = badge.highlight ? 0.08f : pal.woodB0 * 0.68f;
            const float brR = badge.highlight ? 0.96f : pal.trimR;
            const float brG = badge.highlight ? 0.80f : pal.trimG;
            const float brB = badge.highlight ? 0.34f : pal.trimB;
            const float pillRad = std::clamp(cw * 0.05f, 3.0f, 5.0f);
            r.drawRoundedRect(bx, by, pillW, badgePillH, pillRad, bgR, bgG, bgB, (badge.highlight ? 0.94f : 0.84f) * badgeAlpha, 3);
            r.drawRoundedRectOutline(bx, by, pillW, badgePillH, pillRad, brR, brG, brB, (badge.highlight ? 0.92f : 0.58f) * badgeAlpha, 1.0f, 3);
            eatsbits::ui::glyph::drawVectorText(r, badge.text, bx + (pillW - textW) * 0.5f, by + badgePadY, badgeFontSz,
                                                badge.highlight ? 1.0f : 0.94f,
                                                badge.highlight ? 0.92f : 0.90f,
                                                badge.highlight ? 0.62f : 0.80f, 0.96f * badgeAlpha);
        }

        const float effRu = CardTextureCache::instance().effectiveRu();
        const float cardRad = (effRu <= 0.001f) ? 3.0f : std::max(2.5f, effRu * cw);
        for (const auto& wc : bb.widgetCards) {
            if (wc.rows.empty() && wc.title.empty()) continue;

            bool twoColMode = false;
            bool compactStripMode = false;
            const float cardFontScale = std::clamp(wc.fontScale, 0.5f, 2.5f);
            float fontSz = std::clamp(cw * 0.11f * cardFontScale, 6.5f, 11.5f * std::max(1.0f, cardFontScale));
            float padX = std::clamp(cw * 0.09f, 5.0f, 10.0f);
            float padY = std::clamp(ch * 0.055f, 4.0f, 8.0f);
            float rowH = fontSz + std::clamp(cw * 0.075f, 4.5f, 8.0f);
            float btnRowH = rowH + 4.5f;
            float headerH = wc.title.empty() ? 0.0f : (fontSz + padY + 4.0f);
            size_t btnRowCount = 0;
            for (const auto& rItem : wc.rows) {
                if (rItem.kind == BoardCardRow::Kind::Button) ++btnRowCount;
            }
            float minHudW = (btnRowCount > 0) ? 148.0f : 112.0f;
            float hudW = (wc.w > 10.0f) ? wc.w : std::clamp(cw * 1.55f, minHudW, 210.0f);
            float totalRowsH = static_cast<float>(wc.rows.size() - btnRowCount) * rowH
                             + static_cast<float>(btnRowCount) * btnRowH
                             + (btnRowCount > 0 ? 3.0f : 0.0f);
            float hudH = (wc.h > 10.0f) ? wc.h : (padY * 2.0f + headerH + totalRowsH);
            float hudX = width - board.safeRight() - hudW - 12.0f;
            float hudY = board.safeTop() + 14.0f;
            float placedOverlap = 0.0f;

            if (wc.anchor == "custom") {
                hudX = wc.x;
                hudY = wc.y;
            } else if (wc.anchor == "center") {
                hudW = std::min(width - board.safeLeft() - board.safeRight() - 24.0f, std::max(hudW, 240.0f));
                hudX = (width - hudW) * 0.5f;
                hudY = (height - hudH) * 0.5f;
                placedOverlap = 0.0f;
            } else if (wc.anchor == "top_right" || wc.anchor == "auto" || wc.anchor.empty()) {
                findBestOpenRect(hudW, hudH, hudX, hudY, placedOverlap);
            } else if (wc.anchor == "top_right_slot" && piles.size() >= 2) {
                const bool wantPortraitBanner = hasTableau && (height > width || cw < 105.0f);
                bool usedPortraitBanner = false;
                if (wantPortraitBanner) {
                    const float gridSpanW = std::max(cw * 3.0f, maxRight - minLeft);
                    const float maxAvailW = std::max(140.0f, width - board.safeLeft() - board.safeRight() - 16.0f);
                    const float bannerW = std::min(maxAvailW, gridSpanW);
                    const float bannerX = std::clamp((minLeft + maxRight - bannerW) * 0.5f,
                                                     board.safeLeft() + 8.0f,
                                                     std::max(board.safeLeft() + 8.0f, width - board.safeRight() - bannerW - 8.0f));
                    const float bannerY = board.safeTop() + std::clamp(height * 0.012f, 6.0f, 12.0f);
                    const float availAboveH = piles[0].y - bannerY - 6.0f;

                    size_t barCount = 0;
                    size_t kvCount = 0;
                    for (const auto& row : wc.rows) {
                        if (row.kind == BoardCardRow::Kind::Bar) ++barCount;
                        else ++kvCount;
                    }
                    const size_t twoColRows = barCount + (kvCount + 1) / 2;
                    const float bFontSz = std::clamp(bannerW * 0.036f * cardFontScale, 8.5f, 12.5f * std::max(1.0f, cardFontScale));
                    const float bPadX = std::clamp(bannerW * 0.035f, 8.0f, 14.0f);
                    const float bPadY = std::clamp(bannerW * 0.022f, 6.0f, 10.0f);
                    const float bRowH = bFontSz + 7.5f;
                    const float bHeaderH = wc.title.empty() ? 0.0f : (bFontSz + 9.0f);
                    const float bH = bPadY * 2.0f + bHeaderH + static_cast<float>(twoColRows) * bRowH;

                    if (availAboveH >= bH) {
                        twoColMode = true;
                        hudW = bannerW;
                        hudH = bH;
                        hudX = bannerX;
                        hudY = bannerY;
                        fontSz = bFontSz;
                        padX = bPadX;
                        padY = bPadY;
                        rowH = bRowH;
                        headerH = bHeaderH;
                        usedPortraitBanner = true;
                    }
                }
                if (!usedPortraitBanner) {
                    // Exact 1:1 card-proportional scaling locked to cw x ch (Scoundrel landscape)
                    hudW = cw;
                    hudH = ch;
                    hudX = piles.back().x;
                    hudY = piles[0].y;
                    padX = std::max(3.5f, cw * (cardFontScale > 1.05f ? 0.06f : 0.075f));
                    padY = std::max(3.5f, ch * 0.055f);
                    const float nRows = std::max(1.0f, static_cast<float>(wc.rows.size()));
                    headerH = wc.title.empty() ? 0.0f : std::clamp(ch * 0.145f * std::min(cardFontScale, 1.25f), 10.0f, 24.0f);
                    rowH = (hudH - padY * 2.0f - headerH) / nRows;
                    const float maxFitFont = std::max(11.5f, rowH * 0.78f);
                    fontSz = std::clamp(std::min(cw * 0.102f, rowH * 0.60f) * cardFontScale, 4.8f, maxFitFont);
                }
            } else if (wc.anchor == "top_left") {
                hudX = board.safeLeft() + 12.0f;
            } else if (wc.anchor == "right_of_grid" && hasTableau) {
                const float badgeMargin = std::clamp(cw * 0.56f, 34.0f, 56.0f);
                const float desiredX = maxRight + badgeMargin;
                if (desiredX + hudW + 6.0f <= width - board.safeRight()) {
                    // Wide / Landscape: full vertical card neatly to the right of the grid
                    hudX = desiredX;
                    hudY = std::max(board.safeTop() + 10.0f, minTop);
                } else {
                    // Narrow / Portrait: reflow below the grid (and below bottom column badges)
                    const float gridSpanW = std::max(cw * 3.0f, maxRight - minLeft);
                    const float maxAvailW = std::max(120.0f, width - board.safeLeft() - board.safeRight() - 16.0f);
                    hudW = std::min(maxAvailW, gridSpanW);
                    hudX = std::clamp((minLeft + maxRight - hudW) * 0.5f,
                                      board.safeLeft() + 8.0f,
                                      std::max(board.safeLeft() + 8.0f, width - board.safeRight() - hudW - 8.0f));
                    const float belowY = maxBottom + badgePillH + badgeGap * 2.0f + 6.0f;
                    const float availBelowH = (height - board.safeBottom() - 22.0f) - belowY;

                    size_t barCount = 0;
                    size_t kvCount = 0;
                    for (const auto& row : wc.rows) {
                        if (row.kind == BoardCardRow::Kind::Bar) ++barCount;
                        else ++kvCount;
                    }
                    const size_t twoColRows = barCount + (kvCount + 1) / 2;
                    fontSz = std::clamp(cw * 0.115f * cardFontScale, 6.0f, 10.5f * std::max(1.0f, cardFontScale));
                    padX = std::clamp(cw * 0.08f, 6.0f, 10.0f);
                    padY = std::clamp(cw * 0.05f, 4.0f, 7.0f);
                    rowH = fontSz + 5.5f;
                    headerH = wc.title.empty() ? 0.0f : (fontSz + 8.0f);
                    const float twoColH = padY * 2.0f + headerH + static_cast<float>(twoColRows) * rowH;

                    if (availBelowH >= twoColH) {
                        twoColMode = true;
                        hudH = twoColH;
                        hudY = belowY;
                    } else {
                        // Tight vertical space: compact 1-row live strip (Bar + first stat)
                        compactStripMode = true;
                        headerH = 0.0f;
                        hudH = padY * 2.0f + rowH + 2.0f;
                        hudY = std::min(belowY, height - board.safeBottom() - hudH - 20.0f);
                    }
                }
            }
            hudX = std::clamp(hudX, 4.0f, std::max(4.0f, width - hudW - 4.0f));
            hudY = std::clamp(hudY, 4.0f, std::max(4.0f, height - hudH - 4.0f));
            occupiedRects.push_back(BoardRect{hudX, hudY, hudW, hudH});

            // Collapse button rect in top-right of card header
            const float colBtnS = std::clamp(headerH > 0.0f ? (headerH - 2.0f) : 16.0f, 14.0f, 20.0f);
            const float colBtnX = hudX + hudW - padX - colBtnS + 2.0f;
            const float colBtnY = hudY + padY - 1.0f;
            const bool colBtnHov = (s_statHudHit.mouseX >= colBtnX && s_statHudHit.mouseX <= colBtnX + colBtnS &&
                                    s_statHudHit.mouseY >= colBtnY && s_statHudHit.mouseY <= colBtnY + colBtnS);
            const bool bodyHov = !colBtnHov &&
                                 (s_statHudHit.mouseX >= hudX && s_statHudHit.mouseX <= hudX + hudW &&
                                  s_statHudHit.mouseY >= hudY && s_statHudHit.mouseY <= hudY + hudH);
            const float hudAlpha = (placedOverlap > 0.0f && bodyHov && btnRowCount == 0) ? 0.26f : 1.0f;
            if (btnRowCount > 0 || !s_statHudHit.hasLastCard) {
                s_statHudHit.lastCardX = hudX;
                s_statHudHit.lastCardY = hudY;
                s_statHudHit.lastCardW = hudW;
                s_statHudHit.lastCardH = hudH;
                s_statHudHit.hasLastCard = true;
            }

            r.drawRectDropShadow(hudX, hudY, hudW, hudH, cardRad, 4.0f, light, 0.44f * hudAlpha);
            r.drawRoundedRect(hudX, hudY, hudW, hudH, cardRad,
                              0.95f, 0.92f, 0.84f, 0.97f * hudAlpha, 3);

            // Optional deck emblem OR full card face watermark behind stat card text
            // e.g. bg_card="jack_spades" / "war:jack" / "shield" / "helmet" (standalone art, no corner pips)
            //      or bg_card="JS" / "KH" / "BACK" / "JOKER" (full active-deck card face)
            if (!wc.bgCard.empty() && wc.bgCardOpacity > 0.005f) {
                const float bgAlpha = std::clamp(wc.bgCardOpacity, 0.0f, 1.0f) * hudAlpha;
                const float insetX = std::max(4.0f, hudW * 0.08f);
                const float insetY = std::max(4.0f, hudH * 0.08f);
                const bool drewElement = LowPolyDeckGenerator::drawDeckElement(
                    r, wc.bgCard,
                    hudX + insetX, hudY + insetY,
                    std::max(1.0f, hudW - insetX * 2.0f),
                    std::max(1.0f, hudH - insetY * 2.0f),
                    bgAlpha,
                    SettingsManager::instance().settings().lowPolySeed);
                if (!drewElement) {
                    std::string code = wc.bgCard;
                    for (char& chCode : code) {
                        chCode = static_cast<char>(std::toupper(static_cast<unsigned char>(chCode)));
                    }
                    bool isBack = (code == "BACK" || code == "CARD_BACK");
                    bool isJoker = (code == "JOKER" || code == "BLACK_JOKER" || code == "RED_JOKER");
                    bool isRedJoker = (code == "RED_JOKER");
                    Suit bgSuit = Suit::Spades;
                    Rank bgRank = Rank::Jack;
                    bool validCard = isBack || isJoker;
                    if (!validCard && code.size() >= 2) {
                        const char sc = code.back();
                        std::string rpart = code.substr(0, code.size() - 1);
                        bool okS = true;
                        if (sc == 'H') bgSuit = Suit::Hearts;
                        else if (sc == 'D') bgSuit = Suit::Diamonds;
                        else if (sc == 'C') bgSuit = Suit::Clubs;
                        else if (sc == 'S') bgSuit = Suit::Spades;
                        else okS = false;
                        bool okR = true;
                        if (rpart == "A" || rpart == "1") bgRank = Rank::Ace;
                        else if (rpart == "2") bgRank = Rank::Two;
                        else if (rpart == "3") bgRank = Rank::Three;
                        else if (rpart == "4") bgRank = Rank::Four;
                        else if (rpart == "5") bgRank = Rank::Five;
                        else if (rpart == "6") bgRank = Rank::Six;
                        else if (rpart == "7") bgRank = Rank::Seven;
                        else if (rpart == "8") bgRank = Rank::Eight;
                        else if (rpart == "9") bgRank = Rank::Nine;
                        else if (rpart == "10" || rpart == "T") bgRank = Rank::Ten;
                        else if (rpart == "J") bgRank = Rank::Jack;
                        else if (rpart == "Q") bgRank = Rank::Queen;
                        else if (rpart == "K") bgRank = Rank::King;
                        else okR = false;
                        validCard = okS && okR;
                    }
                    if (validCard) {
                        const float cardAspect = 0.7143f; // 5:7 standard card ratio
                        float bw = hudW;
                        float bh = hudH;
                        if (bw / std::max(1.0f, bh) > cardAspect * 1.15f) {
                            bw = bh * cardAspect;
                        } else if (bw / std::max(1.0f, bh) < cardAspect * 0.85f) {
                            bh = bw / cardAspect;
                        }
                        const float bx = hudX + (hudW - bw) * 0.5f;
                        const float by = hudY + (hudH - bh) * 0.5f;
                        auto& texCache = CardTextureCache::instance();
                        if (eatsbits::ui::isGpuBackend(r.getBackendType()) && texCache.hasGpuAtlas()) {
                            const auto& slot = isBack
                                ? texCache.getBackAtlasSlot(0)
                                : (isJoker ? texCache.getJokerAtlasSlot(isRedJoker)
                                           : texCache.getAtlasSlot(bgSuit, bgRank));
                            r.drawTexturedRoundedRectGpu(bx, by, bw, bh, cardRad,
                                                         slot.u0, slot.v0, slot.u1, slot.v1,
                                                         1.0f, 1.0f, 1.0f, bgAlpha, 0.0f, 0.0f);
                        } else {
                            const CardTexture* tex = isBack
                                ? texCache.getCardBackTexture(0)
                                : (isJoker ? texCache.getJokerTexture(isRedJoker)
                                           : texCache.getCardTexture(bgSuit, bgRank));
                            if (tex && !tex->argb32.empty()) {
                                int mipW = tex->width;
                                int mipH = tex->height;
                                const uint32_t* mipData = tex->getMipData(bw, mipW, mipH);
                                if (mipData) {
                                    r.drawTexturedRoundedRect(bx, by, bw, bh, cardRad, mipData, mipW, mipH, bgAlpha);
                                }
                            }
                        }
                    }
                }
            }

            r.drawRoundedRectOutline(hudX, hudY, hudW, hudH, cardRad,
                                     0.56f, 0.48f, 0.36f, 0.85f * hudAlpha, 1.3f, 3);
            r.drawRoundedRectOutline(hudX + 2.5f, hudY + 2.5f, hudW - 5.0f, hudH - 5.0f, std::max(1.5f, cardRad - 2.0f),
                                     0.72f, 0.62f, 0.44f, 0.45f * hudAlpha, 0.85f, 3);

            // Draw compact [-] collapse button and register hit rect
            r.drawRoundedRect(colBtnX, colBtnY, colBtnS, colBtnS, 3.0f,
                              colBtnHov ? 0.78f : 0.64f, colBtnHov ? 0.66f : 0.54f, colBtnHov ? 0.46f : 0.38f,
                              (colBtnHov ? 0.90f : 0.45f) * hudAlpha, 3);
            r.drawLine(colBtnX + 4.0f, colBtnY + colBtnS * 0.5f,
                       colBtnX + colBtnS - 4.0f, colBtnY + colBtnS * 0.5f,
                       0.22f, 0.16f, 0.10f, 0.95f * hudAlpha, 1.5f);
            s_statHudHit.toggleRects.push_back({colBtnX - 2.0f, colBtnY - 2.0f, colBtnS + 4.0f, colBtnS + 4.0f});

            float ry = hudY + padY;
            const float innerW = hudW - padX * 2.0f;

            if (!wc.title.empty() && headerH > 0.0f) {
                eatsbits::ui::glyph::drawVectorText(r, wc.title, hudX + padX, ry, fontSz * 1.02f,
                                                    0.22f, 0.16f, 0.10f, 0.98f);
                const float divY = hudY + padY + headerH - 3.5f;
                r.drawRoundedRect(hudX + padX, divY, innerW, 1.0f, 0.5f,
                                  0.52f, 0.42f, 0.28f, 0.55f, 3);
                ry = hudY + padY + headerH;
            }

            auto drawSingleRow = [&](const BoardCardRow& row, float rx, float rrw, float curY) {
                if (row.kind == BoardCardRow::Kind::Bar) {
                    const float barH = std::clamp(rowH - 3.5f, 9.0f, 18.0f);
                    const float frac = std::clamp(static_cast<float>(row.barVal) / static_cast<float>(std::max(1, row.barMax)), 0.0f, 1.0f);
                    r.drawRoundedRect(rx, curY, rrw, barH, 3.5f, 0.20f, 0.16f, 0.12f, 0.88f, 3);
                    if (frac > 0.001f) {
                        const float fR = (frac >= 1.0f) ? 0.18f : 0.78f;
                        const float fG = (frac >= 1.0f) ? 0.64f : 0.52f;
                        const float fB = (frac >= 1.0f) ? 0.28f : 0.14f;
                        r.drawRoundedRect(rx + 1.5f, curY + 1.5f,
                                          std::max(3.0f, (rrw - 3.0f) * frac), std::max(2.0f, barH - 3.0f),
                                          2.5f, fR, fG, fB, 0.96f, 3);
                    }
                    char barTxt[64];
                    std::snprintf(barTxt, sizeof(barTxt), "%s %d/%d", row.label.c_str(), row.barVal, row.barMax);
                    eatsbits::ui::glyph::drawVectorText(r, barTxt, rx + 4.0f, curY + (barH - fontSz * 0.88f) * 0.5f, fontSz * 0.88f,
                                                        0.98f, 0.96f, 0.90f, 0.98f);
                } else if (row.kind == BoardCardRow::Kind::Pill) {
                    const std::string line = row.label + ": " + row.value;
                    float rowFont = fontSz * 0.92f;
                    const float lineW = eatsbits::ui::glyph::getVectorTextWidth(rowFont, line);
                    if (lineW > rrw && lineW > 1.0f) {
                        rowFont *= (rrw / lineW);
                    }
                    eatsbits::ui::glyph::drawVectorText(r, line, rx, curY + 1.5f, rowFont,
                                                        row.active ? 0.14f : 0.48f,
                                                        row.active ? 0.52f : 0.44f,
                                                        row.active ? 0.22f : 0.40f, 0.96f);
                } else if (row.kind == BoardCardRow::Kind::Button) {
                    const float bH = std::max(15.0f, btnRowH - 3.5f);
                    const float bY = curY + 1.5f;
                    const bool bHov = (s_statHudHit.mouseX >= rx && s_statHudHit.mouseX <= rx + rrw &&
                                       s_statHudHit.mouseY >= bY && s_statHudHit.mouseY <= bY + bH);
                    const float bgR = row.active ? (bHov ? 0.78f : 0.68f) : (bHov ? 0.88f : 0.82f);
                    const float bgG = row.active ? (bHov ? 0.44f : 0.36f) : (bHov ? 0.80f : 0.74f);
                    const float bgB = row.active ? (bHov ? 0.14f : 0.10f) : (bHov ? 0.64f : 0.58f);
                    const float brR = row.active ? 0.94f : (bHov ? 0.68f : 0.52f);
                    const float brG = row.active ? 0.72f : (bHov ? 0.56f : 0.42f);
                    const float brB = row.active ? 0.28f : (bHov ? 0.36f : 0.28f);
                    r.drawRoundedRect(rx, bY, rrw, bH, 3.5f, bgR, bgG, bgB, 0.96f * hudAlpha, 3);
                    r.drawRoundedRectOutline(rx, bY, rrw, bH, 3.5f, brR, brG, brB, 0.92f * hudAlpha, 1.1f, 3);
                    const float txtR = row.active ? 0.98f : 0.20f;
                    const float txtG = row.active ? 0.95f : 0.15f;
                    const float txtB = row.active ? 0.86f : 0.10f;
                    const bool hasIcon = !row.icon.empty();
                    const float iconSz = hasIcon ? std::clamp(bH - 3.0f, 10.0f, 15.0f) : 0.0f;
                    const float iconGap = hasIcon ? 4.0f : 0.0f;
                    const float bFont = fontSz * 0.86f;
                    const float tw = eatsbits::ui::glyph::getVectorTextWidth(bFont, row.label);
                    const float contentW = iconSz + iconGap + tw;
                    const float startX = rx + std::max(3.0f, (rrw - contentW) * 0.5f);
                    if (hasIcon) {
                        LowPolyDeckGenerator::drawRpgIcon(r, row.icon, startX, bY + (bH - iconSz) * 0.5f, iconSz, 0.98f * hudAlpha);
                    }
                    eatsbits::ui::glyph::drawVectorText(r, row.label, startX + iconSz + iconGap,
                                                        bY + std::max(1.0f, (bH - bFont) * 0.5f), bFont,
                                                        txtR, txtG, txtB, 0.98f * hudAlpha);
                    s_statHudHit.buttonRects.push_back(StatCardButtonHit{rx, bY, rrw, bH, row.actionId});
                } else {
                    float rowFont = fontSz * 0.92f;
                    const float lblW = eatsbits::ui::glyph::getVectorTextWidth(rowFont, row.label);
                    float valW = eatsbits::ui::glyph::getVectorTextWidth(rowFont, row.value);
                    const float minGap = std::max(3.0f, rowFont * 0.35f);
                    if (lblW + valW + minGap > rrw && (lblW + valW + minGap) > 1.0f) {
                        const float shrink = rrw / (lblW + valW + minGap);
                        rowFont *= shrink;
                        valW *= shrink;
                    }
                    eatsbits::ui::glyph::drawVectorText(r, row.label, rx, curY + 1.5f, rowFont,
                                                        0.28f, 0.22f, 0.16f, 0.95f);
                    eatsbits::ui::glyph::drawVectorText(r, row.value, rx + rrw - valW, curY + 1.5f, rowFont,
                                                        0.62f, 0.14f, 0.12f, 0.98f);
                }
            };

            if (compactStripMode) {
                // Draw first Bar on left 60% and first KeyValue on right 36%
                const float leftW = innerW * 0.58f;
                const float rightX = hudX + padX + leftW + innerW * 0.06f;
                const float rightW = innerW * 0.36f;
                bool drewBar = false, drewKv = false;
                for (const auto& row : wc.rows) {
                    if (!drewBar && row.kind == BoardCardRow::Kind::Bar) {
                        drawSingleRow(row, hudX + padX, leftW, ry);
                        drewBar = true;
                    } else if (!drewKv && row.kind != BoardCardRow::Kind::Bar) {
                        drawSingleRow(row, rightX, rightW, ry);
                        drewKv = true;
                    }
                }
            } else if (twoColMode) {
                std::vector<const BoardCardRow*> kvRows;
                for (const auto& row : wc.rows) {
                    if (row.kind == BoardCardRow::Kind::Bar) {
                        drawSingleRow(row, hudX + padX, innerW, ry);
                        ry += rowH;
                    } else {
                        kvRows.push_back(&row);
                    }
                }
                const float colGap = std::max(10.0f, padX * 1.4f);
                const float colW = (innerW - colGap) * 0.5f;
                const size_t half = (kvRows.size() + 1) / 2;
                for (size_t idx = 0; idx < kvRows.size(); ++idx) {
                    const bool rightCol = (idx >= half);
                    const size_t rIdx = rightCol ? (idx - half) : idx;
                    const float rx = hudX + padX + (rightCol ? (colW + colGap) : 0.0f);
                    drawSingleRow(*kvRows[idx], rx, colW, ry + static_cast<float>(rIdx) * rowH);
                }
            } else {
                bool addedBtnGap = false;
                for (const auto& row : wc.rows) {
                    if (row.kind == BoardCardRow::Kind::Button && !addedBtnGap) {
                        ry += 3.0f;
                        addedBtnGap = true;
                    }
                    drawSingleRow(row, hudX + padX, innerW, ry);
                    ry += (row.kind == BoardCardRow::Kind::Button) ? btnRowH : rowH;
                }
            }
        }
        } // end if (statMode == 0)
    }

    auto isCardMoving = [](const Card& c) noexcept -> bool {
        const float dx = c.x - c.targetX;
        const float dy = c.y - c.targetY;
        const float da = c.angle - c.targetAngle;
        return (dx * dx + dy * dy > 0.25f) || (std::abs(da) > 0.003f) || (c.elevation > 0.15f) || (c.flipAngle > 0.005f);
    };

    struct AnimatingCardEntry {
        size_t pileIdx;
        size_t cardIdx;
        const Card* card;
    };
    thread_local std::vector<AnimatingCardEntry> animatingCards;
    animatingCards.clear();
    struct RestingPileRenderData {
        size_t pIdx{0};
        size_t stackCount{0};
        bool isTightlyStacked{false};
        std::vector<size_t> restingIndices;
    };
    thread_local std::vector<RestingPileRenderData> restingPiles;
    size_t restingPilesCount = 0;
    thread_local std::vector<size_t> drawOrder;
    drawOrder.resize(piles.size());
    for (size_t i = 0; i < piles.size(); ++i) drawOrder[i] = i;
    std::stable_sort(drawOrder.begin(), drawOrder.end(), [&piles](size_t a, size_t b) noexcept {
        return piles[a].zIndex < piles[b].zIndex;
    });

    for (size_t pIdx : drawOrder) {
        const Pile& p = piles[pIdx];
        if (p.cards.empty()) continue;

        size_t startIdx = 0;
        if (p.type == PileType::Stock) {
            // Render up to top 5 cards to show the stratified physical deck edge thickness
            startIdx = (p.cards.size() > 5) ? (p.cards.size() - 5) : 0;
        } else if (p.type == PileType::Foundation) {
            // Render up to top 4 cards to show stratified foundation stack depth
            startIdx = (p.cards.size() > 4) ? (p.cards.size() - 4) : 0;
        } else if (p.type == PileType::FreeCell) {
            startIdx = (p.cards.size() > 2) ? (p.cards.size() - 2) : 0;
        } else if (p.type == PileType::Waste) {
            // At most top 4 cards are visible during Draw-3 fan
            startIdx = (p.cards.size() > 4) ? (p.cards.size() - 4) : 0;
        }

        if (restingPilesCount >= restingPiles.size()) {
            restingPiles.emplace_back();
        }
        RestingPileRenderData& rp = restingPiles[restingPilesCount];
        rp.pIdx = pIdx;
        rp.isTightlyStacked = (p.type == PileType::Stock || p.type == PileType::Foundation || p.type == PileType::FreeCell);
        rp.restingIndices.clear();
        size_t totalRestingCount = 0;
        bool pileHasMovingBelow = false;
        for (size_t cIdx = 0; cIdx < p.cards.size(); ++cIdx) {
            if (static_cast<int>(pIdx) == draggedPile &&
                draggedCardIdx >= 0 &&
                static_cast<int>(cIdx) >= draggedCardIdx) {
                continue;
            }
            if (victoryGather && victoryGather->active) {
                continue; // All cards are gathering back to deal origin
            }
            const bool previewVictoryOn = (victoryPreview && victoryPreview->active);
            if ((board.isVictory() || previewVictoryOn) &&
                shouldHideVictoryPileCard(
                    board, p, cIdx, scriptedVictory,
                    previewVictoryOn ? &victoryPreview->animId : nullptr,
                    previewVictoryOn ? victoryPreview->elapsedSec : -1.0f)) {
                continue; // Card launched into 3D victory animation
            }
            const Card& c = p.cards[cIdx];
            const bool scatterHoldInAnimLayer = board.isScatterDealActive() && (p.type != PileType::Foundation);
            if (isCardMoving(c) || pileHasMovingBelow || scatterHoldInAnimLayer) {
                pileHasMovingBelow = true;
                animatingCards.push_back(AnimatingCardEntry{pIdx, cIdx, &c});
            } else {
                ++totalRestingCount;
                if (cIdx >= startIdx) {
                    rp.restingIndices.push_back(cIdx);
                }
            }
        }
        rp.stackCount = totalRestingCount;
        if (!rp.restingIndices.empty()) {
            ++restingPilesCount;
        }
    }

    // Pass A: Render ALL resting pile table drop shadows in a single unified Max-blend shadow layer
    if (restingPilesCount > 0) {
        r.beginShadowLayer();
        for (size_t rpIdx = 0; rpIdx < restingPilesCount; ++rpIdx) {
            const auto& rp = restingPiles[rpIdx];
            const Pile& p = piles[rp.pIdx];
            for (size_t i = 0; i < rp.restingIndices.size(); ++i) {
                if (i > 0 && rp.isTightlyStacked) {
                    continue; // Tightly stacked deck/foundation piles emit unified table shadows
                }
                const Card& c = p.cards[rp.restingIndices[i]];
                if (rp.isTightlyStacked && rp.stackCount > 1) {
                    const Card& topCard = p.cards[rp.restingIndices.back()];
                    // Continuous multi-slice 3D prism stack shadow grounded at pile base (p.x, p.y)
                    // and sweeping seamlessly up to topCard's lifted height
                    Card baseCard = c;
                    baseCard.x = p.x;
                    baseCard.y = p.y;
                    baseCard.angle = p.angle;
                    baseCard.elevation = 0.0f;
                    drawProceduralCard(r, baseCard, baseCard.x, baseCard.y, cw, ch, pal, light, CardRenderPass::ShadowOnly);

                    const float stackElevation = std::min(22.0f, static_cast<float>(rp.stackCount) * 0.46f);
                    const int slices = (stackElevation > 10.0f) ? 4 : ((stackElevation > 4.0f) ? 3 : 2);
                    for (int s = 1; s <= slices; ++s) {
                        const float frac = static_cast<float>(s) / static_cast<float>(slices);
                        Card sliceCard = topCard;
                        sliceCard.x = p.x + (topCard.x - p.x) * frac;
                        sliceCard.y = p.y + (topCard.y - p.y) * frac;
                        sliceCard.angle = p.angle + (topCard.angle - p.angle) * frac;
                        sliceCard.elevation = topCard.elevation + stackElevation * frac;
                        drawProceduralCard(r, sliceCard, sliceCard.x, sliceCard.y, cw, ch, pal, light, CardRenderPass::ShadowOnly);
                    }
                } else {
                    if (i == 0 && p.type == PileType::Waste && rp.restingIndices.front() > 0) {
                        // Ground buried waste stack base to the table plane
                        Card baseCard = c;
                        baseCard.x = p.x;
                        baseCard.y = p.y;
                        baseCard.angle = p.angle;
                        baseCard.elevation = 0.0f;
                        drawProceduralCard(r, baseCard, baseCard.x, baseCard.y, cw, ch, pal, light, CardRenderPass::ShadowOnly);
                    }
                    drawProceduralCard(r, c, c.x, c.y, cw, ch, pal, light, CardRenderPass::ShadowOnly);
                }
            }
        }
        r.endShadowLayer();
    }

    // Pass B: Render physical deck rims, inter-card contact shadows, and resting card bodies
    const float cardScale = cw / 96.0f;
    for (size_t rpIdx = 0; rpIdx < restingPilesCount; ++rpIdx) {
        const auto& rp = restingPiles[rpIdx];
        const Pile& p = piles[rp.pIdx];
        if (!rp.restingIndices.empty()) {
            const size_t firstVisIdx = rp.restingIndices.front();
            const bool hasBuriedStack = (firstVisIdx > 0) &&
                (rp.isTightlyStacked || p.type == PileType::Waste);
            if (hasBuriedStack) {
                // Compute un-jittered lifted top of the buried block so it joins seamlessly
                // directly beneath the first rendered card without poking out past card deviation
                float stepRate = 0.32f, linCap = 8.5f, expCap = 3.5f, dirX = -0.22f, dirY = -0.86f;
                if (p.type == PileType::Stock) {
                    stepRate = 0.34f; linCap = 9.5f; expCap = 4.0f; dirX = -0.24f; dirY = -0.88f;
                } else if (p.type == PileType::Waste) {
                    stepRate = 0.32f; linCap = 9.0f; expCap = 3.8f; dirX = -0.22f; dirY = -0.85f;
                }
                const float raw = static_cast<float>(firstVisIdx) * stepRate;
                const float compressed = (raw <= linCap)
                    ? raw
                    : (linCap + expCap * (1.0f - std::exp(-(raw - linCap) / 6.0f)));
                const float lift = compressed * cardScale;
                const float blockTopX = p.x + lift * dirX;
                const float blockTopY = p.y + lift * dirY;
                const Card& firstCard = p.cards[firstVisIdx];
                drawPhysicalDeckRim(r, p, blockTopX, blockTopY,
                                    cw, ch, firstVisIdx, firstCard.faceUp, light);
            }
        }

        for (size_t i = 0; i < rp.restingIndices.size(); ++i) {
            const Card& c = p.cards[rp.restingIndices[i]];
            if (i > 0) {
                if (p.type == PileType::Tableau || p.type == PileType::Waste) {
                    // Inter-card contact shadow: card i rests physically on top of card i-1,
                    // casting a tight, crisp contact shadow (gap ~0.3mm) across card i-1's face.
                    drawInterCardContactShadow(r, c, c.x, c.y, cw, ch, light, 0.85f, 0.36f);
                } else if (rp.isTightlyStacked) {
                    // Tighter micro-contact shadow separating the top few sheets of Stock/Foundation
                    drawInterCardContactShadow(r, c, c.x, c.y, cw, ch, light, 0.55f, 0.24f);
                }
            }
            drawProceduralCard(r, c, c.x, c.y, cw, ch, pal, light, CardRenderPass::BodyOnly);
        }
    }

    // 3b. Showcase Spotlight Scrim & Focused Pile Lift
    const bool drawScrim = (showcaseCamera && showcaseCamera->spotlightAlpha > 0.01f);
    const bool drawOutline = (showcaseCamera && showcaseCamera->hasFocusHighlight && showcaseCamera->showFocusOutline);
    if (drawScrim || drawOutline) {
        if (drawScrim) {
            r.drawRect(-width, -height, width * 3.0f, height * 3.0f, 0.0f, 0.0f, 0.0f, showcaseCamera->spotlightAlpha);
        }

        const float effRu = CardTextureCache::instance().effectiveRu();
        const float cardRad = (effRu <= 0.001f) ? 2.0f : std::max(2.0f, effRu * cw);

        auto drawFocusPile = [&](int pIdx, int fromCardIdx) {
            if (pIdx < 0 || static_cast<size_t>(pIdx) >= piles.size()) return;
            const Pile& fp = piles[static_cast<size_t>(pIdx)];
            if (fp.cards.empty()) {
                if (drawOutline) {
                    ScopedCardRotation rotGuard(r, fp.angle, fp.x + cw * 0.5f, fp.y + ch * 0.5f);
                    r.drawRoundedRectOutline(fp.x - 2.0f, fp.y - 2.0f, cw + 4.0f, ch + 4.0f, cardRad + 2.0f,
                                             pal.accentR, pal.accentG, pal.accentB, 0.85f, 2.2f, 4);
                }
                return;
            }
            const bool tightlyStacked = (fp.type == PileType::Stock || fp.type == PileType::Foundation || fp.type == PileType::FreeCell);
            size_t startIdx = (tightlyStacked || fromCardIdx < 0)
                ? (fp.cards.size() - 1)
                : std::min<size_t>(static_cast<size_t>(fromCardIdx), fp.cards.size() - 1);

            const CardWearLevel wearLvl = CardTextureCache::instance().cardWearLevel();

            // Draw all card outlines underneath the card bodies so overlapping cards in a
            // highlighted run occlude interior borders, leaving only the outer stack perimeter.
            if (drawOutline) {
                for (size_t ci = startIdx; ci < fp.cards.size(); ++ci) {
                    if (pIdx == draggedPile && draggedCardIdx >= 0 && static_cast<int>(ci) >= draggedCardIdx) {
                        continue;
                    }
                    const Card& fc = fp.cards[ci];
                    if (isCardMoving(fc)) continue;
                    const CardScreenRect rect = computeCardScreenRect(fc, fc.x, fc.y, cw, ch, wearLvl);
                    ScopedCardRotation rotGuard(r, fc.angle, rect.x + rect.w * 0.5f, rect.y + rect.h * 0.5f);
                    r.drawRoundedRectOutline(rect.x - 2.0f, rect.y - 2.0f, rect.w + 4.0f, rect.h + 4.0f,
                                             rect.radius + 2.0f, pal.accentR, pal.accentG, pal.accentB,
                                             0.82f, 2.6f, 4);
                }
            }
            for (size_t ci = startIdx; ci < fp.cards.size(); ++ci) {
                if (pIdx == draggedPile && draggedCardIdx >= 0 && static_cast<int>(ci) >= draggedCardIdx) {
                    continue;
                }
                const Card& fc = fp.cards[ci];
                if (isCardMoving(fc)) continue;
                drawProceduralCard(r, fc, fc.x, fc.y, cw, ch, pal, light, CardRenderPass::BodyOnly);
            }
        };

        drawFocusPile(showcaseCamera->focusPileA, showcaseCamera->focusCardA);
        if (showcaseCamera->focusPileB != showcaseCamera->focusPileA) {
            drawFocusPile(showcaseCamera->focusPileB, -1);
        }
    }

    // 4. Spring-Animated & 3D Flipping Cards (Always rendered above all resting cards)
    if (!animatingCards.empty()) {
        const bool scatterDealOrder = board.isScatterDealActive();
        thread_local std::vector<int> animPileElevBucket;
        animPileElevBucket.assign(piles.size(), std::numeric_limits<int>::min());
        if (!scatterDealOrder) {
            for (const auto& entry : animatingCards) {
                const float elev = entry.card->elevation + std::sin(entry.card->flipAngle) * 25.0f;
                const int bucket = static_cast<int>(std::floor(elev * 2.0f));
                if (bucket > animPileElevBucket[entry.pileIdx]) {
                    animPileElevBucket[entry.pileIdx] = bucket;
                }
            }
        }
        std::stable_sort(animatingCards.begin(), animatingCards.end(), [&piles, scatterDealOrder](const AnimatingCardEntry& a, const AnimatingCardEntry& b) noexcept {
            if (!scatterDealOrder) {
                const int elevBucketA = animPileElevBucket[a.pileIdx];
                const int elevBucketB = animPileElevBucket[b.pileIdx];
                if (elevBucketA != elevBucketB) {
                    return elevBucketA < elevBucketB;
                }
            }
            const int32_t zA = piles[a.pileIdx].zIndex;
            const int32_t zB = piles[b.pileIdx].zIndex;
            if (zA != zB) {
                return zA < zB;
            }
            if (a.pileIdx != b.pileIdx) {
                return a.pileIdx < b.pileIdx;
            }
            return a.cardIdx < b.cardIdx;
        });
        // Render table shadows for animating cards underneath their bodies (use Max-blend shadow layer only when multiple cards may overlap)
        const bool useAnimShadowLayer = (animatingCards.size() > 1);
        if (useAnimShadowLayer) {
            r.beginShadowLayer();
        }
        for (size_t i = 0; i < animatingCards.size(); ++i) {
            const auto& entry = animatingCards[i];
            drawProceduralCard(r, *entry.card, entry.card->x, entry.card->y, cw, ch, pal, light, CardRenderPass::ShadowOnly);
        }
        if (useAnimShadowLayer) {
            r.endShadowLayer();
        }
        for (size_t i = 0; i < animatingCards.size(); ++i) {
            const auto& entry = animatingCards[i];
            if (i > 0 &&
                animatingCards[i - 1].pileIdx == entry.pileIdx &&
                std::abs(animatingCards[i - 1].card->elevation - entry.card->elevation) < 0.5f &&
                animatingCards[i - 1].card->flipAngle < 0.005f) {
                drawInterCardContactShadow(r, *entry.card, entry.card->x, entry.card->y, cw, ch, light);
            }
            drawProceduralCard(r, *entry.card, entry.card->x, entry.card->y, cw, ch, pal, light, CardRenderPass::BodyOnly);
            // Stir nearby floating dust motes in the wake of flying or flipping cards
            const float flipPuff = std::sin(entry.card->flipAngle);
            r.addDustWake(entry.card->x + cw * 0.5f, entry.card->y + ch * 0.5f,
                          entry.card->vx, entry.card->vy,
                          std::max(cw, ch) * 1.15f, flipPuff > 0.20f ? flipPuff : 0.0f);
        }
    }

    // 5. Dragged Card Sub-Stack (Elevated on top of all piles and animations; articulated pendulum chain)
    thread_local bool sWasDraggingForDust = false;
    thread_local float sPrevDragDustX = 0.0f;
    thread_local float sPrevDragDustY = 0.0f;
    if (draggedPile >= 0 && draggedPile < static_cast<int>(piles.size()) && draggedCardIdx >= 0) {
        const Pile& p = piles[static_cast<size_t>(draggedPile)];
        const size_t firstDrag = static_cast<size_t>(draggedCardIdx);
        if (firstDrag < p.cards.size()) {
            const size_t count = p.cards.size() - firstDrag;
            const Card& lead = p.cards[firstDrag];
            const float pivotX = lead.x + dragOffsetX + dragGrabLocalX;
            const float pivotY = lead.y + dragOffsetY + dragGrabLocalY;
            const float curDragCx = lead.x + dragOffsetX + cw * 0.5f;
            const float curDragCy = lead.y + dragOffsetY + ch * 0.5f;
            if (sWasDraggingForDust) {
                const float dx = curDragCx - sPrevDragDustX;
                const float dy = curDragCy - sPrevDragDustY;
                if (dx * dx + dy * dy < 90000.0f) {
                    r.addDustWake(curDragCx, curDragCy, dx * 60.0f, dy * 60.0f, std::max(cw, ch) * 1.25f, 0.0f);
                }
            }
            sWasDraggingForDust = true;
            sPrevDragDustX = curDragCx;
            sPrevDragDustY = curDragCy;

            thread_local std::vector<float> chainX;
            thread_local std::vector<float> chainY;
            thread_local std::vector<float> chainAng;
            thread_local std::vector<float> chainElev;
            chainX.resize(count);
            chainY.resize(count);
            chainAng.resize(count);
            chainElev.resize(count);

            const bool hasSnakePositions = (dragChainPosX != nullptr && dragChainPosY != nullptr && dragChainCount >= count);
            for (size_t k = 0; k < count; ++k) {
                const float theta = (dragChainAngles && k < dragChainCount) ? dragChainAngles[k] : dragPivotAngle;
                chainAng[k] = theta;
                const Card& baseC = p.cards[firstDrag + k];
                if (hasSnakePositions) {
                    chainX[k] = dragChainPosX[k];
                    chainY[k] = dragChainPosY[k];
                } else if (k == 0) {
                    const float cx = baseC.x + dragOffsetX + cw * 0.5f;
                    const float cy = baseC.y + dragOffsetY + ch * 0.5f;
                    const float dx = cx - pivotX;
                    const float dy = cy - pivotY;
                    const float cosP = std::cos(theta);
                    const float sinP = std::sin(theta);
                    chainX[0] = (pivotX + cosP * dx - sinP * dy) - cw * 0.5f;
                    chainY[0] = (pivotY + sinP * dx + cosP * dy) - ch * 0.5f;
                } else {
                    const Card& prevBase = p.cards[firstDrag + k - 1];
                    const float offX = baseC.x - prevBase.x;
                    const float offY = baseC.y - prevBase.y;
                    const float parentTheta = chainAng[k - 1];
                    const float cosP = std::cos(parentTheta);
                    const float sinP = std::sin(parentTheta);
                    const float parentCx = chainX[k - 1] + cw * 0.5f;
                    const float parentCy = chainY[k - 1] + ch * 0.5f;
                    chainX[k] = (parentCx + cosP * offX - sinP * offY) - cw * 0.5f;
                    chainY[k] = (parentCy + sinP * offX + cosP * offY) - ch * 0.5f;
                }
                // Slight cascading elevation with extra aerodynamic lift when trailing far behind
                float baseElev = std::max(10.0f, 16.0f - static_cast<float>(k) * 0.55f);
                if (k > 0 && hasSnakePositions) {
                    const Card& prevBase = p.cards[firstDrag + k - 1];
                    const float restX = chainX[k - 1] + (baseC.x - prevBase.x);
                    const float restY = chainY[k - 1] + (baseC.y - prevBase.y);
                    const float stretch = std::hypot(chainX[k] - restX, chainY[k] - restY);
                    baseElev += std::min(4.5f, stretch * 0.025f);
                }
                chainElev[k] = baseElev;
            }

            if (count > 1 && sWasDraggingForDust) {
                const float tailCx = chainX[count - 1] + cw * 0.5f;
                const float tailCy = chainY[count - 1] + ch * 0.5f;
                const float wakeVx = (chainX[count - 2] - chainX[count - 1]) * 5.0f;
                const float wakeVy = (chainY[count - 2] - chainY[count - 1]) * 5.0f;
                if (wakeVx * wakeVx + wakeVy * wakeVy > 400.0f) {
                    r.addDustWake(tailCx, tailCy, wakeVx, wakeVy, std::max(cw, ch) * 1.1f, 0.0f);
                }
            }

            const bool useDragShadowLayer = (count > 1);
            if (useDragShadowLayer) {
                r.beginShadowLayer();
            }
            for (size_t k = 0; k < count; ++k) {
                Card c = p.cards[firstDrag + k];
                c.elevation = chainElev[k];
                c.angle += chainAng[k];
                drawProceduralCard(r, c, chainX[k], chainY[k], cw, ch, pal, light, CardRenderPass::ShadowOnly);
            }
            if (useDragShadowLayer) {
                r.endShadowLayer();
            }
            const float overlapThreshold = std::hypot(cw, ch) * 0.92f;
            for (size_t k = 0; k < count; ++k) {
                Card c = p.cards[firstDrag + k];
                c.elevation = chainElev[k];
                c.angle += chainAng[k];
                if (k > 0) {
                    const float sep = std::hypot(chainX[k] - chainX[k - 1], chainY[k] - chainY[k - 1]);
                    if (sep < overlapThreshold) {
                        drawInterCardContactShadow(r, c, chainX[k], chainY[k], cw, ch, light);
                    }
                }
                drawProceduralCard(r, c, chainX[k], chainY[k], cw, ch, pal, light, CardRenderPass::BodyOnly);
            }
        } else {
            sWasDraggingForDust = false;
        }
    } else {
        sWasDraggingForDust = false;
    }

    // 6. Hardwood 3.0 3D Victory Cascade / Choreography & Gather-to-Origin Segue
    if (victoryGather && victoryGather->active) {
        std::vector<VictoryAirborneCard> gathering;
        gathering.reserve(victoryGather->cards.size());

        const float targetCx = victoryGather->targetX + victoryGather->targetW * 0.5f;
        const float targetCy = victoryGather->targetY + victoryGather->targetH * 0.5f;
        const float dur = std::max(0.05f, victoryGather->durationSec);
        const float kPiLocal = 3.14159265358979323846f;

        for (size_t i = 0; i < victoryGather->cards.size(); ++i) {
            const auto& gc = victoryGather->cards[i];
            const float localT = std::clamp((victoryGather->elapsedSec - gc.delaySec) / dur, 0.0f, 1.0f);
            // Smooth cubic ease-in-out
            const float ease = (localT < 0.5f)
                ? (4.0f * localT * localT * localT)
                : (1.0f - std::pow(-2.0f * localT + 2.0f, 3.0f) * 0.5f);
            const float arcZ = std::sin(localT * kPiLocal) * 42.0f;

            // Wrap startYaw into [-pi, pi] so cards take the shortest spin back to face-down
            float sYaw = std::fmod(gc.startYaw, 2.0f * kPiLocal);
            if (sYaw > kPiLocal) sYaw -= 2.0f * kPiLocal;
            if (sYaw < -kPiLocal) sYaw += 2.0f * kPiLocal;
            const float endYaw = gc.card.faceUp ? kPiLocal : 0.0f;
            float dYaw = endYaw - sYaw;
            if (dYaw > kPiLocal) dYaw -= 2.0f * kPiLocal;
            if (dYaw < -kPiLocal) dYaw += 2.0f * kPiLocal;

            float sRoll = std::fmod(gc.startRoll, 2.0f * kPiLocal);
            if (sRoll > kPiLocal) sRoll -= 2.0f * kPiLocal;
            if (sRoll < -kPiLocal) sRoll += 2.0f * kPiLocal;

            VictoryAirborneCard vac{};
            vac.card = gc.card;
            vac.xf.baseW = gc.startW + (victoryGather->targetW - gc.startW) * ease;
            vac.xf.baseH = gc.startH + (victoryGather->targetH - gc.startH) * ease;
            vac.xf.cx = gc.startX + (targetCx - gc.startX) * ease;
            vac.xf.cy = gc.startY + (targetCy - gc.startY) * ease;
            vac.xf.cz = gc.startZ + (6.0f - gc.startZ) * ease + arcZ;
            vac.xf.yaw = sYaw + dYaw * ease;
            vac.xf.pitch = gc.startPitch * (1.0f - ease);
            vac.xf.roll = sRoll * (1.0f - ease);
            gathering.push_back(vac);
        }

        std::stable_sort(gathering.begin(), gathering.end(), [](const VictoryAirborneCard& a, const VictoryAirborneCard& b) noexcept {
            return a.xf.cz < b.xf.cz - 0.01f;
        });

        const bool useGatherShadowLayer = (gathering.size() > 1);
        if (useGatherShadowLayer) {
            r.beginShadowLayer();
        }
        for (const auto& vac : gathering) {
            render3DCard(r, vac.card, vac.xf, pal, light, CardRenderPass::ShadowOnly);
        }
        if (useGatherShadowLayer) {
            r.endShadowLayer();
        }
        for (const auto& vac : gathering) {
            render3DCard(r, vac.card, vac.xf, pal, light, CardRenderPass::BodyOnly);
        }
    } else if (board.isVictory() || (victoryPreview && victoryPreview->active)) {
        const bool previewVictoryOn = (victoryPreview && victoryPreview->active);
        std::vector<VictoryAirborneCard> airborne;
        airborne.reserve(64);
        evaluateActiveVictoryAirborne(
            board, width, height, airborne, scriptedVictory,
            previewVictoryOn ? &victoryPreview->animId : nullptr,
            previewVictoryOn ? victoryPreview->elapsedSec : -1.0f);

        const bool useAirborneShadowLayer = (airborne.size() > 1);
        if (useAirborneShadowLayer) {
            r.beginShadowLayer();
        }
        for (const auto& vac : airborne) {
            render3DCard(r, vac.card, vac.xf, pal, light, CardRenderPass::ShadowOnly, vac.alpha);
        }
        if (useAirborneShadowLayer) {
            r.endShadowLayer();
        }
        for (const auto& vac : airborne) {
            render3DCard(r, vac.card, vac.xf, pal, light, CardRenderPass::BodyOnly, vac.alpha);
        }

        if (previewVictoryOn) {
            const char* hintLabel = "VICTORY PREVIEW  -  CLICK OR PRESS ESC TO RETURN";
            const float fs = 12.0f;
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(fs, hintLabel);
            const float pw = tw + 36.0f;
            const float ph = 32.0f;
            const float px = (width - pw) * 0.5f;
            const float py = height - ph - 26.0f;
            r.drawRoundedRect(px, py, pw, ph, 16.0f, pal.woodR0, pal.woodG0, pal.woodB0, 0.90f, 8);
            r.drawRoundedRectOutline(px, py, pw, ph, 16.0f, pal.accentR, pal.accentG, pal.accentB, 0.85f, 1.4f, 8);
            eatsbits::ui::glyph::drawVectorText(r, hintLabel, px + 18.0f, py + 10.0f, fs, pal.accentR, pal.accentG, pal.accentB, 1.0f);
        }
    } else if (board.gameStatus() == GameStatus::Defeat) {
        // Subtle crimson dim over the locked board (crisp Defeat banner renders in the HUD pass below)
        r.drawRect(0.0f, 0.0f, width, height, 0.14f, 0.02f, 0.03f, 0.36f);
    }

    // 7. Dynamic Felt Gesture Laser Trail & Visual Hint Overlay (disabled while zoomed in)
    if (isGesturing && !camZoomed) {
        const float gdx = gestureCurX - gestureStartX;
        const float gdy = gestureCurY - gestureStartY;
        const float gdist = std::hypot(gdx, gdy);
        if (gdist > 15.0f) {
            r.drawLine(gestureStartX, gestureStartY, gestureCurX, gestureCurY,
                       pal.accentR, pal.accentG, pal.accentB, 0.75f, 3.0f);
            r.drawCircle(gestureCurX, gestureCurY, 5.0f,
                         pal.accentR, pal.accentG, pal.accentB, 0.90f, 16);

            const char* hintStr = nullptr;
            if (std::abs(gdx) > std::abs(gdy) * 1.25f) {
                hintStr = (gdx < 0.0f) ? "(Z)Undo" : "(Y)Redo";
            } else if (gdy < -30.0f && std::abs(gdy) > std::abs(gdx) * 1.25f) {
                hintStr = "[A]uto-play";
            } else if (gdy > 30.0f && std::abs(gdy) > std::abs(gdx) * 1.25f) {
                hintStr = "[H]int";
            }

            if (hintStr) {
                const float textLen = static_cast<float>(std::strlen(hintStr)) * 6.4f;
                eatsbits::ui::glyph::drawVectorText(
                    r, hintStr, gestureCurX - textLen * 0.5f, gestureCurY - 22.0f, 12.0f,
                    pal.accentR, pal.accentG, pal.accentB, 0.95f
                );
            }
        }
    }

    // Disable scene lighting for hint highlights, HUD menu, anchor medallion, and modal dialogs so UI stays at 100% crisp contrast
    r.setSceneLightingActive(false);

    // 7b. Hint Source & Destination Dual-Contrast Card Rim Highlights
    if (hintHighlight && hintHighlight->active && hintHighlight->duration > 0.0f) {
        const float ht = std::clamp(hintHighlight->age / hintHighlight->duration, 0.0f, 1.0f);
        const float fadeIn = std::clamp(ht / 0.08f, 0.0f, 1.0f);
        const float fadeOut = (ht > 0.78f) ? std::clamp((1.0f - ht) / 0.22f, 0.0f, 1.0f) : 1.0f;
        const float pulse = 0.72f + 0.28f * std::sin(ht * 12.56637f); // 2 full pulses
        const float srcAlpha = fadeIn * fadeOut * pulse;
        const float dstFadeIn = std::clamp((ht - 0.14f) / 0.16f, 0.0f, 1.0f);
        const float dstAlpha = dstFadeIn * fadeOut * pulse;

        const float effRu = CardTextureCache::instance().effectiveRu();
        const float cardRad = (effRu <= 0.001f) ? 2.0f : std::max(2.0f, effRu * cw);
        const float darkW = std::max(4.6f, cw * 0.068f);
        const float accentW = std::max(2.3f, cw * 0.034f);

        auto drawHintRim = [&](float bx, float by, float bw, float bh, float angleRad, float alpha) {
            if (alpha <= 0.01f) return;
            ScopedCardRotation rotGuard(r, angleRad, bx + bw * 0.5f, by + bh * 0.5f);
            r.drawRoundedRectOutline(bx - 2.0f, by - 2.0f, bw + 4.0f, bh + 4.0f, cardRad + 2.0f,
                                     0.04f, 0.02f, 0.01f, alpha * 0.84f, darkW, 4);
            r.drawRoundedRectOutline(bx - 1.5f, by - 1.5f, bw + 3.0f, bh + 3.0f, cardRad + 1.5f,
                                     pal.accentR, pal.accentG, pal.accentB, alpha * 0.98f, accentW, 4);
            r.drawRoundedRectOutline(bx - 0.5f, by - 0.5f, bw + 1.0f, bh + 1.0f, cardRad + 0.5f,
                                     1.0f, 0.96f, 0.80f, alpha * 0.65f, 1.1f, 4);
        };

        if (hintHighlight->fromPile < piles.size()) {
            const auto& sp = piles[hintHighlight->fromPile];
            float sx = sp.x, sy = sp.y, sw = cw, sh = ch;
            float sAng = sp.angle;
            if (hintHighlight->cardIndex < sp.cards.size()) {
                sx = sp.cards[hintHighlight->cardIndex].x;
                sy = sp.cards[hintHighlight->cardIndex].y;
                sAng = sp.cards[hintHighlight->cardIndex].angle;
                sh = std::max(ch, (sp.cards.back().y + ch) - sy);
            }
            drawHintRim(sx, sy, sw, sh, sAng, srcAlpha);
        }
        if (hintHighlight->toPile < piles.size() && dstAlpha > 0.01f) {
            const auto& dp = piles[hintHighlight->toPile];
            float dx = dp.x, dy = dp.y;
            float dAng = dp.angle;
            if (!dp.cards.empty()) {
                dx = dp.cards.back().x;
                dy = dp.cards.back().y;
                dAng = dp.cards.back().angle;
            }
            drawHintRim(dx, dy, cw, ch, dAng, dstAlpha);
        }
    }

    static const auto sAnimStart = std::chrono::steady_clock::now();
    const float sAnimTime = std::chrono::duration<float>(std::chrono::steady_clock::now() - sAnimStart).count();

    if (!board.blackboard().zoneHighlights.empty()) {
        const float pulseVal = 0.78f + 0.22f * std::sin(sAnimTime * 4.2f);
        for (const auto& zhItem : board.blackboard().zoneHighlights) {
            if (zhItem.zoneIdx < 0 || static_cast<size_t>(zhItem.zoneIdx) >= piles.size()) continue;
            const auto& zp = piles[static_cast<size_t>(zhItem.zoneIdx)];
            float minX = zp.x;
            float minY = zp.y;
            float maxX = zp.x + cw;
            float maxY = zp.y + ch;
            for (const auto& c : zp.cards) {
                minX = std::min(minX, c.x);
                minY = std::min(minY, c.y);
                maxX = std::max(maxX, c.x + cw);
                maxY = std::max(maxY, c.y + ch);
            }
            const float hx = minX - 4.5f;
            const float hy = minY - 4.5f;
            const float hw = (maxX - minX) + 9.0f;
            const float hh = (maxY - minY) + 9.0f;
            const float hAng = (hw <= cw * 1.35f && hh <= ch * 1.35f)
                ? (!zp.cards.empty() ? zp.cards.back().angle : zp.angle)
                : 0.0f;
            ScopedCardRotation zhRotGuard(r, hAng, hx + hw * 0.5f, hy + hh * 0.5f);

            float hr = pal.accentR, hg = pal.accentG, hb = pal.accentB;
            if (zhItem.style == 1) {
                hr = 0.26f; hg = 0.86f; hb = 0.88f;
            } else if (zhItem.style == 2) {
                hr = 0.95f; hg = 0.34f; hb = 0.28f;
            }
            const float pAlpha = zhItem.pulse ? pulseVal : 0.95f;
            r.drawRoundedRect(hx, hy, hw, hh, 8.5f, hr, hg, hb, 0.12f * pAlpha, 4);
            r.drawRoundedRectOutline(hx - 1.5f, hy - 1.5f, hw + 3.0f, hh + 3.0f, 10.0f,
                                     0.04f, 0.02f, 0.01f, 0.72f * pAlpha, 3.8f, 4);
            r.drawRoundedRectOutline(hx, hy, hw, hh, 8.5f,
                                     hr, hg, hb, 0.95f * pAlpha, 2.4f, 4);
        }
    }

    if (highlightedHelpZone >= 0 && static_cast<size_t>(highlightedHelpZone) < piles.size()) {
        float zx = 0.0f, zy = 0.0f, zw = 0.0f, zh = 0.0f;
        computeZoneHighlightBounds(board, highlightedHelpZone, zx, zy, zw, zh);
        if (zw > 0.0f && zh > 0.0f) {
            const auto& zp = piles[static_cast<size_t>(highlightedHelpZone)];
            const float zAng = (zw <= cw * 1.35f && zh <= ch * 1.35f)
                ? (!zp.cards.empty() ? zp.cards.back().angle : zp.angle)
                : 0.0f;
            ScopedCardRotation zoneRotGuard(r, zAng, zx + zw * 0.5f, zy + zh * 0.5f);
            const float pulse = 0.78f + 0.22f * std::sin(sAnimTime * 4.5f);
            r.drawRoundedRect(zx, zy, zw, zh, 8.0f, pal.accentR, pal.accentG, pal.accentB, 0.08f * pulse, 4);
            r.drawRoundedRectOutline(zx - 1.5f, zy - 1.5f, zw + 3.0f, zh + 3.0f, 9.5f,
                                     0.04f, 0.02f, 0.01f, 0.70f * pulse, 3.6f, 4);
            r.drawRoundedRectOutline(zx, zy, zw, zh, 8.0f,
                                     pal.accentR, pal.accentG, pal.accentB, 0.92f * pulse, 2.0f, 4);
        }
    }
    if (autoPlay && autoPlay->isActive()) {
        const auto& activeHls = autoPlay->activeHighlights();
        if (!activeHls.empty()) {
            const float pulse = 0.80f + 0.20f * std::sin(sAnimTime * 4.2f);
            for (size_t hi = 0; hi < activeHls.size(); ++hi) {
                const auto& h = activeHls[hi];
                float hx = 0.0f, hy = 0.0f, hw = 0.0f, hh = 0.0f;
                if (!computeReplayHighlightBounds(board, h, hx, hy, hw, hh)) continue;

                float hAng = 0.0f;
                if ((h.kind == HighlightKind::Pile || h.kind == HighlightKind::CardSpan) && h.pileIdx < piles.size()) {
                    const auto& hp = piles[h.pileIdx];
                    if (hp.cards.empty()) {
                        hAng = hp.angle;
                    } else if (h.kind == HighlightKind::CardSpan) {
                        hAng = hp.cards[std::min<size_t>(h.startCard, hp.cards.size() - 1)].angle;
                    } else {
                        hAng = hp.cards.back().angle;
                    }
                }
                ScopedCardRotation hiRotGuard(r, hAng, hx + hw * 0.5f, hy + hh * 0.5f);

                float hr = pal.accentR, hg = pal.accentG, hb = pal.accentB;
                if (h.style == HighlightStyle::Accent) {
                    hr = 0.26f; hg = 0.86f; hb = 0.88f;
                } else if (h.style == HighlightStyle::Caution) {
                    hr = 0.95f; hg = 0.34f; hb = 0.28f;
                }

                // Soft glowing fill + dark espresso contrast frame + luminous border
                r.drawRoundedRect(hx, hy, hw, hh, 8.0f, hr, hg, hb, 0.10f * pulse, 4);
                r.drawRoundedRectOutline(hx - 1.5f, hy - 1.5f, hw + 3.0f, hh + 3.0f, 9.5f,
                                         0.04f, 0.02f, 0.01f, 0.72f * pulse, 3.6f, 4);
                r.drawRoundedRectOutline(hx, hy, hw, hh, 8.0f,
                                         hr, hg, hb, 0.94f * pulse, 2.1f, 4);

                // Orbiting shadowed ember sparks gliding along the perimeter
                const float perim = 2.0f * (hw + hh);
                if (perim > 16.0f) {
                    const int sparkCount = std::clamp(static_cast<int>(perim / 95.0f), 4, 10);
                    for (int si = 0; si < sparkCount; ++si) {
                        const float phase = static_cast<float>(si) / static_cast<float>(sparkCount) +
                                            static_cast<float>(hi) * 0.17f;
                        const float u = std::fmod(phase + sAnimTime * 0.18f, 1.0f);
                        float d = u * perim;
                        float px = hx, py = hy;
                        if (d < hw) {
                            px = hx + d; py = hy;
                        } else if ((d -= hw) < hh) {
                            px = hx + hw; py = hy + d;
                        } else if ((d -= hh) < hw) {
                            px = hx + hw - d; py = hy + hh;
                        } else {
                            d -= hw;
                            px = hx; py = hy + hh - d;
                        }
                        const float twinkle = 0.65f + 0.35f * std::sin(sAnimTime * 6.0f + static_cast<float>(si) * 1.9f);
                        drawShadowedEmber(r, px, py, 2.8f + 1.1f * twinkle, hr, hg, hb, 0.88f * twinkle);
                    }
                }
            }
        }
    }
    if (ghostCards && !ghostCards->empty()) {
        const float effRu = CardTextureCache::instance().effectiveRu();
        const float cardRad = (effRu <= 0.001f) ? 2.0f : std::max(2.0f, effRu * cw);
        for (const auto& gc : *ghostCards) {
            if (gc.ageSec < gc.delaySec) continue;
            const float localAge = gc.ageSec - gc.delaySec;
            if (localAge >= gc.durationSec) continue;

            const float fadeIn = std::clamp(localAge / 0.24f, 0.0f, 1.0f);
            const float fadeOut = std::clamp((gc.durationSec - localAge) / 0.45f, 0.0f, 1.0f);
            const float alpha = gc.maxOpacity * fadeIn * fadeOut;
            if (alpha <= 0.01f) continue;

            const float moveT = std::clamp(localAge / 0.30f, 0.0f, 1.0f);
            const float ease = 1.0f - (1.0f - moveT) * (1.0f - moveT) * (1.0f - moveT);
            const float gx = gc.startX + (gc.targetX - gc.startX) * ease;
            const float gy = gc.startY + (gc.targetY - gc.startY) * ease;

            Card renderC = gc.card;
            renderC.faceUp = true;
            renderC.elevation = 6.0f + (1.0f - ease) * 14.0f;
            drawProceduralCard(r, renderC, gx, gy, cw, ch, pal, light, CardRenderPass::BodyOnly, 99999.0f, 99999.0f, alpha);
            r.drawRoundedRectOutline(gx - 1.5f, gy - 1.5f, cw + 3.0f, ch + 3.0f, cardRad + 1.5f,
                                     pal.accentR, pal.accentG, pal.accentB, alpha * 0.90f, 2.0f, 4);
        }
    }

    if (magicParticles) {
        magicParticles->render(r);
    }
    r.drawSceneAtmospherePass(width, height);
    if (camZoomed) {
        r.clearCameraTransform();
    }
    if (flushPostFxBeforeHud) {
        r.applyPostFxPass();
    }

    // 7b. Crisp Defeat End-Game Banner (native HUD resolution, custom per-game message via doc.defeat)
    if (!screensaverMode && board.gameStatus() == GameStatus::Defeat) {
        const auto& doc = board.docManifest();
        const std::string title = doc.defeatTitle.empty() ? "DEFEAT" : doc.defeatTitle;
        const std::string subtitle = doc.defeatSubtitle.empty()
            ? "Click or press [N] for New Deal  |  [Z] Undo"
            : doc.defeatSubtitle;
        const float maxBannerW = std::max(240.0f, width - 32.0f);
        float titleSz = std::clamp(width * 0.024f, 15.0f, 24.0f);
        float subSz = std::clamp(width * 0.013f, 10.5f, 13.5f);
        float titleW = eatsbits::ui::glyph::getVectorTextWidth(titleSz, title);
        float subW = eatsbits::ui::glyph::getVectorTextWidth(subSz, subtitle);
        const float maxTextW = maxBannerW - 44.0f;
        if (titleW > maxTextW && titleW > 1.0f) {
            titleSz *= (maxTextW / titleW);
            titleW = eatsbits::ui::glyph::getVectorTextWidth(titleSz, title);
        }
        if (subW > maxTextW && subW > 1.0f) {
            subSz *= (maxTextW / subW);
            subW = eatsbits::ui::glyph::getVectorTextWidth(subSz, subtitle);
        }
        const float bw = std::clamp(std::max(titleW, subW) + 56.0f, 280.0f, maxBannerW);
        const float bh = titleSz + subSz + 52.0f;
        const float bx = (width - bw) * 0.5f;
        const float by = (height - bh) * 0.5f;

        r.drawRectDropShadow(bx, by, bw, bh, 10.0f, 18.0f, light, 0.65f);
        r.drawRoundedRectGradient(bx, by, bw, bh, 10.0f,
                                  0.22f, 0.07f, 0.09f,
                                  0.10f, 0.03f, 0.04f, 0.97f, 4);
        r.drawRoundedRectOutline(bx, by, bw, bh, 10.0f, 0.86f, 0.26f, 0.28f, 0.95f, 2.0f, 4);
        r.drawRoundedRectOutline(bx + 3.5f, by + 3.5f, bw - 7.0f, bh - 7.0f, 7.5f,
                                 0.64f, 0.22f, 0.22f, 0.45f, 1.0f, 4);
        eatsbits::ui::glyph::drawVectorText(r, title, bx + (bw - titleW) * 0.5f, by + 18.0f, titleSz,
                                            0.98f, 0.42f, 0.40f, 1.0f);
        eatsbits::ui::glyph::drawVectorText(r, subtitle, bx + (bw - subW) * 0.5f, by + 28.0f + titleSz, subSz,
                                            0.94f, 0.90f, 0.82f, 0.95f);
    }

    // 8. Always-on-Top Floating Clockwork Medallion Bar
    const auto layout = computeClockworkBarLayout(width, height, board, menuAnchor, menuFlowVertical);

    // 8a. Dedicated RPG Stat Panel (anchored in empty top-right board slot above Room 4)
    {
        const auto& bb = board.blackboard();
        auto itHp = bb.intStats.find("HP");
        if (bb.widgetCards.empty() && itHp != bb.intStats.end() && piles.size() >= 7) {
            const int hp = std::clamp(itHp->second, 0, 99);
            const int maxHp = std::max(20, bb.getInt("MAX_HP", 20));
            const int wpn = bb.getInt("WEAPON", 0);
            const int cap = bb.getInt("CAP", 99);
            const bool hasPotionUsed = bb.intStats.count("POTION_USED") > 0;
            const bool potionUsed = bb.getInt("POTION_USED", 0) != 0;
            const bool hasFleeUsed = bb.intStats.count("FLEE_USED") > 0;
            const bool fleeUsed = bb.getInt("FLEE_USED", 0) != 0;

            const float effRu = CardTextureCache::instance().effectiveRu();
            const float cardRad = (effRu <= 0.001f) ? 2.0f : std::max(2.0f, effRu * cw);
            const float hudW = cw;
            const float hudH = ch;
            const float hudX = piles.back().x;
            const float hudY = piles[0].y;

            r.drawRectDropShadow(hudX, hudY, hudW, hudH, cardRad, 3.5f, light, 0.40f);
            r.drawRoundedRect(hudX, hudY, hudW, hudH, cardRad,
                              pal.woodR0 * 0.72f, pal.woodG0 * 0.72f, pal.woodB0 * 0.72f, 0.92f, 3);
            r.drawRoundedRectOutline(hudX, hudY, hudW, hudH, cardRad,
                                     pal.trimR, pal.trimG, pal.trimB, 0.75f, 1.2f, 3);

            const float padX = std::max(6.0f, hudW * 0.08f);
            const float padY = std::max(6.0f, hudH * 0.07f);
            const float innerW = hudW - padX * 2.0f;
            const float rowCount = 3.0f + (hasPotionUsed ? 1.0f : 0.0f) + (hasFleeUsed ? 1.0f : 0.0f);
            const float rowStep = (hudH - padY * 2.0f) / std::max(3.0f, rowCount);
            float ry = hudY + padY;
            const float fontSz = std::clamp(hudW * 0.095f, 7.0f, 11.0f);

            const float icoR = std::clamp(fontSz * 0.52f, 4.0f, 6.2f);
            const float icoX = hudX + padX + icoR + 1.0f;
            const float valX = hudX + padX + icoR * 2.0f + 7.0f;

            // Row 1: HP Bar with Heart icon
            const float hpBarH = std::clamp(rowStep * 0.76f, 14.0f, 20.0f);
            const float hpFrac = std::clamp(static_cast<float>(hp) / static_cast<float>(maxHp), 0.0f, 1.0f);
            r.drawRoundedRect(hudX + padX, ry, innerW, hpBarH, 4.0f, 0.08f, 0.04f, 0.04f, 0.92f, 3);
            if (hpFrac > 0.001f) {
                const float fillR = (hpFrac > 0.5f) ? 0.22f : (hpFrac > 0.25f ? 0.85f : 0.86f);
                const float fillG = (hpFrac > 0.5f) ? 0.74f : (hpFrac > 0.25f ? 0.58f : 0.18f);
                const float fillB = (hpFrac > 0.5f) ? 0.34f : (hpFrac > 0.25f ? 0.14f : 0.18f);
                r.drawRoundedRect(hudX + padX + 1.5f, ry + 1.5f,
                                  std::max(4.0f, (innerW - 3.0f) * hpFrac), hpBarH - 3.0f,
                                  3.0f, fillR, fillG, fillB, 0.95f, 3);
            }
            vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::Heart, hudX + padX + icoR + 4.0f, ry + hpBarH * 0.5f, icoR * 0.92f,
                                          0.98f, 0.95f, 0.92f, 1.0f);
            char hpBuf[24];
            std::snprintf(hpBuf, sizeof(hpBuf), "%d/%d", hp, maxHp);
            eatsbits::ui::glyph::drawVectorText(r, hpBuf, hudX + padX + icoR * 2.0f + 9.0f, ry + (hpBarH - fontSz) * 0.5f, fontSz,
                                                0.98f, 0.97f, 0.94f, 1.0f);
            ry += rowStep;

            // Row 2: Weapon Power with Sword icon
            vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::Sword, icoX, ry + fontSz * 0.55f + 1.5f, icoR,
                                          (wpn > 0) ? 0.96f : 0.65f, (wpn > 0) ? 0.84f : 0.63f, (wpn > 0) ? 0.42f : 0.60f, 0.96f);
            char wpnBuf[24];
            if (wpn > 0) {
                std::snprintf(wpnBuf, sizeof(wpnBuf), "%d", wpn);
                eatsbits::ui::glyph::drawVectorText(r, wpnBuf, valX, ry + 2.0f, fontSz, 0.96f, 0.84f, 0.42f, 1.0f);
            } else {
                eatsbits::ui::glyph::drawVectorText(r, "--", valX, ry + 2.0f, fontSz, 0.72f, 0.70f, 0.66f, 0.85f);
            }
            ry += rowStep;

            // Row 3: Weapon Durability Cap with Shield icon
            vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::Shield, icoX, ry + fontSz * 0.55f + 1.5f, icoR,
                                          (wpn > 0) ? 0.72f : 0.58f, (wpn > 0) ? 0.86f : 0.56f, (wpn > 0) ? 0.96f : 0.54f, 0.95f);
            char capBuf[24];
            if (wpn <= 0) {
                std::snprintf(capBuf, sizeof(capBuf), "--");
            } else if (cap >= 99) {
                std::snprintf(capBuf, sizeof(capBuf), "*");
            } else {
                std::snprintf(capBuf, sizeof(capBuf), "<=%d", cap);
            }
            eatsbits::ui::glyph::drawVectorText(r, capBuf, valX, ry + 2.0f, fontSz,
                                                (wpn > 0) ? 0.92f : 0.65f,
                                                (wpn > 0) ? 0.88f : 0.63f,
                                                (wpn > 0) ? 0.76f : 0.60f, 0.95f);
            ry += rowStep;

            // Row 4: Potion Limit (Potion icon + Check/Cross status glyph)
            if (hasPotionUsed) {
                const float pr = potionUsed ? 0.58f : 0.95f;
                const float pg = potionUsed ? 0.55f : 0.42f;
                const float pb = potionUsed ? 0.55f : 0.48f;
                vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::Potion, icoX, ry + fontSz * 0.55f + 1.5f, icoR, pr, pg, pb, 0.95f);
                vector_icon::drawHudMicroIcon(r, potionUsed ? vector_icon::HudMicroIcon::Cross : vector_icon::HudMicroIcon::Check,
                                              valX + icoR, ry + fontSz * 0.55f + 1.5f, icoR * 0.92f,
                                              potionUsed ? 0.78f : 0.42f, potionUsed ? 0.36f : 0.88f, potionUsed ? 0.34f : 0.52f, 0.95f);
                ry += rowStep;
            }

            // Row 5: Flee Availability (Boot icon + Check/Cross status glyph)
            if (hasFleeUsed) {
                const float fr = fleeUsed ? 0.58f : 0.52f;
                const float fg = fleeUsed ? 0.55f : 0.86f;
                const float fb = fleeUsed ? 0.55f : 0.96f;
                vector_icon::drawHudMicroIcon(r, vector_icon::HudMicroIcon::Boot, icoX, ry + fontSz * 0.55f + 1.5f, icoR, fr, fg, fb, 0.95f);
                vector_icon::drawHudMicroIcon(r, fleeUsed ? vector_icon::HudMicroIcon::Cross : vector_icon::HudMicroIcon::Check,
                                              valX + icoR, ry + fontSz * 0.55f + 1.5f, icoR * 0.92f,
                                              fleeUsed ? 0.78f : 0.42f, fleeUsed ? 0.36f : 0.88f, fleeUsed ? 0.34f : 0.52f, 0.95f);
            }
        }
    }
    // Medallions & Transport Bar (hidden in Screensaver Mode or --hide-hud)
    if (!screensaverMode && !hideHud) {
    int hoveredIdx = -1;
    for (size_t i = 0; i < layout.buttons.size(); ++i) {
        const auto& b = layout.buttons[i];
        const bool hovered = (b.id == hoveredButtonId);
        if (hovered) hoveredIdx = static_cast<int>(i);

        const float cx = b.x + b.w * 0.5f;
        const float cy = b.y + b.h * 0.5f;
        const float radius = b.w * 0.5f;

        if (b.id == BtnMenuToggle) {
            // Master SolEngine Orb
            clockwork_ui::drawClockworkMenuOrb(r, cx, cy, radius, hovered, isDraggingMenu, sAnimTime);
        } else if (b.id == BtnGameTitlePill) {
            // Icon-Only Active Game Layout Badge: full-height (orbSize) edge-to-edge tabletop layout preview
            const auto& cpal = clockwork_ui::palette();
            const float pillRad = std::min(7.5f, b.h * 0.22f);
            const float pillAlpha = hovered ? 1.0f : 0.94f;
            r.drawRectDropShadow(
                b.x, b.y, b.w, b.h, pillRad, 3.0f,
                eatsbits::ui::LightSource2D{cx - 120.0f, cy - 240.0f, 400.0f, 0.85f},
                pillAlpha * 0.45f
            );
            // Felt-well tabletop backdrop inside the brass bezel (eliminates double border & maximizes card area)
            r.drawRoundedRectGradient(
                b.x, b.y, b.w, b.h, pillRad,
                0.06f + (hovered ? 0.04f : 0.0f),
                0.15f + (hovered ? 0.05f : 0.0f),
                0.10f + (hovered ? 0.03f : 0.0f),
                0.04f, 0.10f, 0.07f,
                0.96f, 5
            );

            const SolitaireGameDef* activeDef = &board.activeGameDef();
            if (activeDef->id.empty()) {
                if (const auto* found = GameRegistry::instance().findByVariant(board.variant())) {
                    activeDef = found;
                }
            }

            const float pad = 1.5f;
            vector_icon::drawGameLayoutIcon(
                r, *activeDef,
                b.x + pad, b.y + pad,
                std::max(14.0f, b.w - pad * 2.0f),
                std::max(14.0f, b.h - pad * 2.0f),
                hovered ? cpal.furnaceAmberR : cpal.brassBrightR,
                hovered ? cpal.furnaceAmberG : cpal.brassBrightG,
                hovered ? cpal.furnaceAmberB : cpal.brassBrightB,
                cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB,
                1.0f, false, /*drawFrame=*/false
            );

            r.drawRoundedRectOutline(
                b.x, b.y, b.w, b.h, pillRad,
                hovered ? cpal.furnaceAmberR : cpal.brassMidR,
                hovered ? cpal.furnaceAmberG : cpal.brassMidG,
                hovered ? cpal.furnaceAmberB : cpal.brassMidB,
                hovered ? 0.98f : 0.85f, hovered ? 1.8f : 1.3f, 5
            );
        } else if (b.id == BtnStatsDialog) {
            // Circled Medallion Housing + Live Mini Win-Rate Gauge & 3-Bar Statistics Icon
            clockwork_ui::drawClockworkMedallion(r, cx, cy, radius, hovered, false, "", sAnimTime);
            const auto& cpal = clockwork_ui::palette();

            // O(1) cached active-game win rate keyed on (StatsManager revision, activeGameId)
            static uint64_t sCachedStatsRev = ~0ULL;
            static std::string sCachedStatsGameId;
            static float sCachedWinRate01 = 0.0f;
            static bool sCachedHasData = false;

            const std::string activeId = board.activeGameDef().id;
            const uint64_t curRev = StatsManager::instance().revision();
            if (curRev != sCachedStatsRev || activeId != sCachedStatsGameId) {
                sCachedStatsRev = curRev;
                sCachedStatsGameId = activeId;
                StatsQueryOptions opts;
                opts.gameId = activeId;
                const auto sum = StatsManager::instance().computeSummary(opts);
                sCachedHasData = (sum.played > 0u);
                sCachedWinRate01 = sum.winRate() / 100.0f;
            }

            const float brR = hovered ? cpal.brassHighlightR : cpal.brassBrightR;
            const float brG = hovered ? cpal.brassHighlightG : cpal.brassBrightG;
            const float brB = hovered ? cpal.brassHighlightB : cpal.brassBrightB;
            vector_icon::drawStatsGaugeIcon(
                r, cx, cy, radius * 0.66f,
                sCachedWinRate01, sCachedHasData,
                brR, brG, brB,
                cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB,
                1.0f
            );
        } else {
            // Circled Medallion Button with embossed glyph
            clockwork_ui::drawClockworkMedallion(
                r, cx, cy, radius, hovered, false,
                b.glyph, sAnimTime
            );
        }
    }

    // Brief auto-fading game-switch confirmation toast (since toolbar badge is icon-only)
    {
        static std::string sLastToastGameId;
        static float sGameSwitchToastUntil = -1.0f;
        const std::string curId = board.activeGameDef().id;
        if (!curId.empty() && curId != sLastToastGameId) {
            if (!sLastToastGameId.empty()) {
                sGameSwitchToastUntil = sAnimTime + 2.2f;
            }
            sLastToastGameId = curId;
        }
        if (sAnimTime < sGameSwitchToastUntil && !board.activeGameDef().name.empty()) {
            const float rem = sGameSwitchToastUntil - sAnimTime;
            const float fade = std::clamp(rem / 0.55f, 0.0f, 1.0f);
            const auto& cpal = clockwork_ui::palette();
            const std::string& gName = board.activeGameDef().name;
            const float fSz = 12.0f;
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(fSz, gName.c_str());
            const float iconW = 24.0f, iconH = 18.0f;
            const float boxW = tw + iconW + 26.0f;
            const float boxH = 28.0f;
            const float bx = (width - boxW) * 0.5f;
            const float by = std::max(14.0f, board.safeTop() + 10.0f);
            r.drawRoundedRect(bx, by, boxW, boxH, 14.0f, 0.07f, 0.065f, 0.055f, 0.90f * fade, 6);
            r.drawRoundedRectOutline(bx, by, boxW, boxH, 14.0f,
                                     cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 0.80f * fade, 1.2f, 6);
            vector_icon::drawGameLayoutIcon(r, board.activeGameDef(), bx + 8.0f, by + 5.0f, iconW, iconH,
                                            cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB,
                                            cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB,
                                            fade, false);
            eatsbits::ui::glyph::drawVectorText(r, gName.c_str(), bx + 8.0f + iconW + 8.0f, by + 8.0f, fSz,
                                                cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, fade);
        }
    }

    // Tooltip for hovered medallion (enriched with live game name & live win rate)
    if (hoveredIdx >= 0 && !isDraggingMenu) {
        const auto& b = layout.buttons[hoveredIdx];
        int placement = 0; // 0=above, 1=below, 2=left, 3=right
        if (!layout.isVertical) {
            placement = (menuAnchor == MenuAnchor::BottomLeft || menuAnchor == MenuAnchor::BottomRight) ? 0 : 1;
        } else {
            placement = (menuAnchor == MenuAnchor::BottomLeft || menuAnchor == MenuAnchor::TopLeft) ? 3 : 2;
        }
        std::string dynamicLabel;
        const char* tipText = b.label;
        if (b.id == BtnGameTitlePill) {
            std::string gName = board.activeGameDef().name;
            if (gName.empty()) {
                if (const auto* def = GameRegistry::instance().findByVariant(board.variant())) {
                    gName = def->name;
                }
            }
            if (!gName.empty()) {
                dynamicLabel = gName + "  [G]";
                tipText = dynamicLabel.c_str();
            }
        } else if (b.id == BtnStatsDialog) {
            StatsQueryOptions opts;
            opts.gameId = board.activeGameDef().id;
            const auto sum = StatsManager::instance().computeSummary(opts);
            if (sum.played > 0u) {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "[F2] Statistics: %.0f%% (%u/%u)",
                              sum.winRate(), sum.won, sum.played);
                dynamicLabel = buf;
                tipText = dynamicLabel.c_str();
            }
        }
        clockwork_ui::drawClockworkTooltip(r, b.x, b.y, b.w, b.h, tipText, placement);
    }

    // Ghost preview while dragging menu to re-anchor / reflow
    if (isDraggingMenu) {
        const auto ghostLayout = computeClockworkBarLayout(width, height, board, dragPreviewAnchor, dragPreviewFlowVertical);

        for (const auto& gb : ghostLayout.buttons) {
            if (gb.id == BtnGameTitlePill) {
                const float gRad = gb.h * 0.5f;
                r.drawRoundedRect(gb.x, gb.y, gb.w, gb.h, gRad, 0.94f, 0.80f, 0.36f, 0.18f, 6);
                r.drawRoundedRectOutline(gb.x, gb.y, gb.w, gb.h, gRad, 0.95f, 0.52f, 0.12f, 0.85f, 1.8f, 6);
            } else {
                const float gcx = gb.x + gb.w * 0.5f;
                const float gcy = gb.y + gb.h * 0.5f;
                r.drawCircle(gcx, gcy, gb.w * 0.5f, 0.94f, 0.80f, 0.36f, 0.18f, 20);
                r.drawCircleOutline(gcx, gcy, gb.w * 0.5f, 0.95f, 0.52f, 0.12f, 0.85f, 1.8f, 20);
            }
        }
    }

    // 9. Floating Auto-Play Transport Bar (hidden when hideHud is active or disabled by context profile)
    if (autoPlay && autoPlay->isActive() &&
        SettingsManager::instance().settings().autoPlayProfile(autoPlay->activeContext()).showTransportBar) {
        auto tBtns = buildTransportButtons(width, height, *autoPlay, board.safeBottom());
        drawTransportBar(r, width, height, *autoPlay, tBtns, hoveredButtonId, pal, light,
                         s_transportUi.copyFeedbackActive, s_transportUi.scrubberHovered);
    }
    }

    // 9b. Contextual Replay / Auto-Play / Director Rule-Hint Caption (renders even with --hide-hud)
    if (!screensaverMode && autoPlay && (autoPlay->isActive() || autoPlay->hasDirectorRuleHint())) {
        drawReplayCommentaryCaption(r, board, *autoPlay, width, height, pal, light);
    }

    // 10. Responsive Help Pullout Drawer (4-edge dockable, draggable, with "? HELP" tab)
    if (!screensaverMode && !hideHud) {
        const float effHelpAnim = (helpAnim >= 0.0f) ? std::clamp(helpAnim, 0.0f, 1.0f) : (helpOpen ? 1.0f : 0.0f);
        const float inv = 1.0f - effHelpAnim;
        const float ease = 1.0f - inv * inv * inv;
        const HelpSidebarRect sb = computeHelpSidebarRect(width, height);

        if (effHelpAnim > 0.001f) {
            float slideX = 0.0f;
            float slideY = 0.0f;
            if (sb.edge == HelpDrawerEdge::Right) {
                slideX = (1.0f - ease) * (sb.w + 8.0f);
            } else if (sb.edge == HelpDrawerEdge::Left) {
                slideX = -(1.0f - ease) * (sb.w + 8.0f);
            } else if (sb.edge == HelpDrawerEdge::Bottom) {
                slideY = (1.0f - ease) * (sb.h + 8.0f);
            } else {
                slideY = -(1.0f - ease) * (sb.h + 8.0f);
            }
            eatsbits::ui::BatchRenderer2D::UiAnimScope helpAnimScope(
                r, slideX, slideY, 1.0f, sb.x + sb.w * 0.5f, sb.y + sb.h * 0.5f, ease
            );
            drawHelpSidebar(r, board, width, height, pal, highlightedHelpZone, helpScrollY,
                            helpOpen ? helpMouseX : -1000.0f, helpOpen ? helpMouseY : -1000.0f,
                            helpOdds, helpLiveDemo, helpDrawerState);
        }

        // Pullout Help tab smoothly rides from screen edge (closed) to inner drawer edge (open)
        const float curTabX = sb.tabX + (sb.openTabX - sb.tabX) * ease;
        const float curTabY = sb.tabY + (sb.openTabY - sb.tabY) * ease;
        const float curTabW = sb.tabW + (sb.openTabW - sb.tabW) * ease;
        const float curTabH = sb.tabH + (sb.openTabH - sb.tabH) * ease;
        const bool drawerDragging = (helpDrawerState && helpDrawerState->dragging);

        // Springy hover peek: extends outward 4.5px toward the board while keeping outer edge flush
        static float sHelpTabPeek = 0.0f;
        const float prevPeekPx = 4.5f * sHelpTabPeek;
        auto applyPeek = [&](float px, float& ox, float& oy, float& ow, float& oh) {
            ox = curTabX;
            oy = curTabY;
            ow = curTabW;
            oh = curTabH;
            if (sb.edge == HelpDrawerEdge::Right) {
                ox -= px;
                ow += px;
            } else if (sb.edge == HelpDrawerEdge::Left) {
                ow += px;
            } else if (sb.edge == HelpDrawerEdge::Bottom) {
                oy -= px;
                oh += px;
            } else {
                oh += px;
            }
        };

        float hitTabX, hitTabY, hitTabW, hitTabH;
        applyPeek(prevPeekPx, hitTabX, hitTabY, hitTabW, hitTabH);
        const bool tabHovered = (helpMouseX >= hitTabX && helpMouseX <= hitTabX + hitTabW &&
                                 helpMouseY >= hitTabY && helpMouseY <= hitTabY + hitTabH);

        const float peekTarget = (tabHovered && !drawerDragging) ? 1.0f : 0.0f;
        sHelpTabPeek += (peekTarget - sHelpTabPeek) * 0.22f;
        if (std::abs(peekTarget - sHelpTabPeek) < 0.005f) sHelpTabPeek = peekTarget;

        float drawTabX, drawTabY, drawTabW, drawTabH;
        applyPeek(4.5f * sHelpTabPeek, drawTabX, drawTabY, drawTabW, drawTabH);
        drawHelpDrawerTab(r, drawTabX, drawTabY, drawTabW, drawTabH, sb.edge, pal, tabHovered, drawerDragging, ease);

        if (drawerDragging) {
            drawHelpDrawerGhostPreview(r, width, height, helpDrawerState->dragPreviewEdge, pal);
        }
    }
}

bool TableRenderer::writePngFile(
    const std::string& filePath,
    uint32_t width,
    uint32_t height,
    const uint8_t* rgbaPixels
) {
    if (!rgbaPixels || width == 0 || height == 0) return false;

    auto crc32 = [](const uint8_t* data, size_t len) -> uint32_t {
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) {
            c ^= data[i];
            for (int k = 0; k < 8; ++k) {
                c = (c >> 1) ^ ((c & 1u) ? 0xEDB88320u : 0u);
            }
        }
        return ~c;
    };

    auto appendU32BE = [](std::vector<uint8_t>& buf, uint32_t v) {
        buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
        buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        buf.push_back(static_cast<uint8_t>(v & 0xFF));
    };

    auto appendChunk = [&](std::vector<uint8_t>& png, const char type[4], const std::vector<uint8_t>& data) {
        appendU32BE(png, static_cast<uint32_t>(data.size()));
        size_t typeOffset = png.size();
        png.push_back(static_cast<uint8_t>(type[0]));
        png.push_back(static_cast<uint8_t>(type[1]));
        png.push_back(static_cast<uint8_t>(type[2]));
        png.push_back(static_cast<uint8_t>(type[3]));
        png.insert(png.end(), data.begin(), data.end());
        uint32_t crc = crc32(png.data() + typeOffset, 4 + data.size());
        appendU32BE(png, crc);
    };

    std::vector<uint8_t> png = {137, 80, 78, 71, 13, 10, 26, 10};
    std::vector<uint8_t> ihdr;
    appendU32BE(ihdr, width);
    appendU32BE(ihdr, height);
    ihdr.push_back(8);
    ihdr.push_back(6);
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    appendChunk(png, "IHDR", ihdr);

    std::vector<uint8_t> raw;
    const size_t rowBytes = static_cast<size_t>(width) * 4 + 1;
    raw.reserve(rowBytes * height);
    for (uint32_t y = 0; y < height; ++y) {
        raw.push_back(0);
        const uint8_t* row = rgbaPixels + static_cast<size_t>(y) * width * 4;
        raw.insert(raw.end(), row, row + static_cast<size_t>(width) * 4);
    }

    std::vector<uint8_t> zdata;
    zdata.push_back(0x78);
    zdata.push_back(0x01);
    size_t pos = 0;
    uint32_t s1 = 1, s2 = 0;
    while (pos < raw.size()) {
        size_t blockLen = std::min<size_t>(65535, raw.size() - pos);
        bool finalBlock = (pos + blockLen == raw.size());
        zdata.push_back(finalBlock ? 0x01 : 0x00);
        zdata.push_back(static_cast<uint8_t>(blockLen & 0xFF));
        zdata.push_back(static_cast<uint8_t>((blockLen >> 8) & 0xFF));
        uint16_t nlen = static_cast<uint16_t>(~blockLen);
        zdata.push_back(static_cast<uint8_t>(nlen & 0xFF));
        zdata.push_back(static_cast<uint8_t>((nlen >> 8) & 0xFF));
        for (size_t i = 0; i < blockLen; ++i) {
            uint8_t b = raw[pos + i];
            zdata.push_back(b);
            s1 = (s1 + b) % 65521u;
            s2 = (s2 + s1) % 65521u;
        }
        pos += blockLen;
    }
    appendU32BE(zdata, (s2 << 16) | s1);
    appendChunk(png, "IDAT", zdata);
    appendChunk(png, "IEND", {});

    std::ofstream out(filePath, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return out.good();
}

void TableRenderer::renderMiniBoard(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireBoard& board,
    float stageX,
    float stageY,
    float stageW,
    float stageH,
    const ThemePalette& pal,
    const AutoPlayController* autoPlay
) {
    if (stageW < 16.0f || stageH < 16.0f) return;

    if (eatsbits::ui::isGpuBackend(r.getBackendType()) &&
        CardTextureCache::instance().isAtlasDirty()) {
        CardTextureCache::instance().buildGpuAtlas(r);
    }

    // 1. Felt backdrop & subtle brass trim
    r.drawRoundedRectGradient(
        stageX, stageY, stageW, stageH, 6.0f,
        pal.feltR0 * 0.92f + 0.02f, pal.feltG0 * 0.92f + 0.02f, pal.feltB0 * 0.92f + 0.02f,
        pal.feltR1 * 0.85f, pal.feltG1 * 0.85f, pal.feltB1 * 0.85f,
        0.98f, 6
    );

    {
        auto scissor = r.makeScissorScope(stageX + 1.0f, stageY + 1.0f, stageW - 2.0f, stageH - 2.0f);

        const float vw = std::max(1.0f, board.viewportWidth());
        const float vh = std::max(1.0f, board.viewportHeight());
        const float padX = 6.0f;
        const float padY = 6.0f;
        const float availW = std::max(8.0f, stageW - padX * 2.0f);
        const float availH = std::max(8.0f, stageH - padY * 2.0f);
        const float scale = std::min(availW / vw, availH / vh);
        const float offX = stageX + (stageW - vw * scale) * 0.5f;
        const float offY = stageY + (stageH - vh * scale) * 0.5f;

        const float cw = board.cardWidth() * scale;
        const float ch = board.cardHeight() * scale;
        const float effRu = CardTextureCache::instance().effectiveRu();
        const float slotRad = (effRu <= 0.001f) ? 2.0f : std::max(1.5f, effRu * cw);

        const eatsbits::ui::LightSource2D light{
            stageX + stageW * 0.5f, stageY + stageH * 0.22f, 380.0f, 0.85f
        };

        const auto& piles = board.piles();

        // 2. Subtle pile slot outlines
        for (const auto& p : piles) {
            const float px = offX + p.x * scale;
            const float py = offY + p.y * scale;
            const float outlineAlpha = (p.type == PileType::Foundation || p.type == PileType::Stock || p.type == PileType::FreeCell)
                ? 0.32f : 0.16f;
            ScopedCardRotation rotGuard(r, p.angle, px + cw * 0.5f, py + ch * 0.5f);
            r.drawRoundedRect(px, py, cw, ch, slotRad, 0.0f, 0.0f, 0.0f, 0.14f, 3);
            r.drawRoundedRectOutline(px, py, cw, ch, slotRad, pal.trimR, pal.trimG, pal.trimB, outlineAlpha, 1.0f, 3);
        }

        // 3. Partition resting vs animating cards (preserving zIndex order)
        auto isCardMoving = [](const Card& c) noexcept -> bool {
            const float dx = c.x - c.targetX;
            const float dy = c.y - c.targetY;
            const float da = c.angle - c.targetAngle;
            return (dx * dx + dy * dy > 0.25f) || (std::abs(da) > 0.003f) ||
                   (c.elevation > 0.15f) || (c.flipAngle > 0.005f);
        };

        struct MiniAnimCard {
            size_t pileIdx;
            size_t cardIdx;
            const Card* card;
        };
        std::vector<MiniAnimCard> animCards;
        std::vector<size_t> drawOrder(piles.size());
        for (size_t i = 0; i < piles.size(); ++i) drawOrder[i] = i;
        std::stable_sort(drawOrder.begin(), drawOrder.end(), [&piles](size_t a, size_t b) noexcept {
            return piles[a].zIndex < piles[b].zIndex;
        });

        struct MiniRestingPile {
            size_t pIdx{0};
            bool tightlyStacked{false};
            std::vector<size_t> indices;
        };
        std::vector<MiniRestingPile> resting;
        resting.reserve(piles.size());

        for (size_t pIdx : drawOrder) {
            const Pile& p = piles[pIdx];
            if (p.cards.empty()) continue;

            size_t startIdx = 0;
            if (p.type == PileType::Stock) {
                startIdx = (p.cards.size() > 3) ? (p.cards.size() - 3) : 0;
            } else if (p.type == PileType::Foundation || p.type == PileType::Waste) {
                startIdx = (p.cards.size() > 3) ? (p.cards.size() - 3) : 0;
            } else if (p.type == PileType::FreeCell) {
                startIdx = (p.cards.size() > 1) ? (p.cards.size() - 1) : 0;
            }

            MiniRestingPile mrp;
            mrp.pIdx = pIdx;
            mrp.tightlyStacked = (p.type == PileType::Stock || p.type == PileType::Foundation || p.type == PileType::FreeCell);
            bool movingBelow = false;
            for (size_t cIdx = 0; cIdx < p.cards.size(); ++cIdx) {
                const Card& c = p.cards[cIdx];
                if (isCardMoving(c) || movingBelow) {
                    movingBelow = true;
                    animCards.push_back(MiniAnimCard{pIdx, cIdx, &c});
                } else if (cIdx >= startIdx) {
                    mrp.indices.push_back(cIdx);
                }
            }
            if (!mrp.indices.empty()) {
                resting.push_back(std::move(mrp));
            }
        }

        // Pass A: Resting shadows
        if (!resting.empty()) {
            r.beginShadowLayer();
            for (const auto& mrp : resting) {
                const Pile& p = piles[mrp.pIdx];
                for (size_t i = 0; i < mrp.indices.size(); ++i) {
                    if (i > 0 && mrp.tightlyStacked) continue;
                    const Card& c = p.cards[mrp.indices[i]];
                    drawProceduralCard(r, c, offX + c.x * scale, offY + c.y * scale, cw, ch, pal, light, CardRenderPass::ShadowOnly);
                }
            }
            r.endShadowLayer();
        }

        // Pass B: Resting bodies
        for (const auto& mrp : resting) {
            const Pile& p = piles[mrp.pIdx];
            for (size_t i = 0; i < mrp.indices.size(); ++i) {
                const Card& c = p.cards[mrp.indices[i]];
                drawProceduralCard(r, c, offX + c.x * scale, offY + c.y * scale, cw, ch, pal, light, CardRenderPass::BodyOnly);
            }
        }

        // Pass C: Animating / flying cards on top
        if (!animCards.empty()) {
            std::vector<int> miniPileElevBucket(piles.size(), std::numeric_limits<int>::min());
            for (const auto& entry : animCards) {
                const float elev = entry.card->elevation + std::sin(entry.card->flipAngle) * 25.0f;
                const int bucket = static_cast<int>(std::floor(elev * 2.0f));
                if (bucket > miniPileElevBucket[entry.pileIdx]) {
                    miniPileElevBucket[entry.pileIdx] = bucket;
                }
            }
            std::stable_sort(animCards.begin(), animCards.end(), [&piles, &miniPileElevBucket](const MiniAnimCard& a, const MiniAnimCard& b) noexcept {
                const int elevBucketA = miniPileElevBucket[a.pileIdx];
                const int elevBucketB = miniPileElevBucket[b.pileIdx];
                if (elevBucketA != elevBucketB) {
                    return elevBucketA < elevBucketB;
                }
                const int32_t zA = piles[a.pileIdx].zIndex;
                const int32_t zB = piles[b.pileIdx].zIndex;
                if (zA != zB) {
                    return zA < zB;
                }
                if (a.pileIdx != b.pileIdx) {
                    return a.pileIdx < b.pileIdx;
                }
                return a.cardIdx < b.cardIdx;
            });
            const bool useMiniAnimShadowLayer = (animCards.size() > 1);
            if (useMiniAnimShadowLayer) {
                r.beginShadowLayer();
            }
            for (const auto& entry : animCards) {
                const Card& c = *entry.card;
                drawProceduralCard(r, c, offX + c.x * scale, offY + c.y * scale, cw, ch, pal, light, CardRenderPass::ShadowOnly);
            }
            if (useMiniAnimShadowLayer) {
                r.endShadowLayer();
            }
            for (const auto& entry : animCards) {
                const Card& c = *entry.card;
                drawProceduralCard(r, c, offX + c.x * scale, offY + c.y * scale, cw, ch, pal, light, CardRenderPass::BodyOnly);
            }
        }

        // 4. Subtle move-trail arc previewing the next auto-play move
        if (autoPlay && autoPlay->isPlaying()) {
            if (const SolverMove* mv = autoPlay->peekNextMove()) {
                if (mv->fromPile < piles.size() && mv->toPile < piles.size() && mv->fromPile != mv->toPile) {
                    const Pile& sp = piles[mv->fromPile];
                    const Pile& dp = piles[mv->toPile];
                    float sx = offX + sp.x * scale + cw * 0.5f;
                    float sy = offY + sp.y * scale + ch * 0.5f;
                    if (!sp.cards.empty()) {
                        const size_t ci = std::min<size_t>(mv->cardIndex, sp.cards.size() - 1);
                        sx = offX + sp.cards[ci].x * scale + cw * 0.5f;
                        sy = offY + sp.cards[ci].y * scale + ch * 0.5f;
                    }
                    float dx = offX + dp.x * scale + cw * 0.5f;
                    float dy = offY + dp.y * scale + ch * 0.5f;
                    if (!dp.cards.empty()) {
                        dx = offX + dp.cards.back().x * scale + cw * 0.5f;
                        dy = offY + dp.cards.back().y * scale + ch * 0.5f;
                    }
                    const float mx = (sx + dx) * 0.5f;
                    const float my = std::min(sy, dy) - std::max(16.0f, ch * 0.35f);
                    const float prog = std::clamp(autoPlay->moveProgress(), 0.0f, 1.0f);
                    const float arcAlpha = 0.25f + 0.45f * std::sin(prog * 3.14159265f);

                    constexpr int kSegs = 12;
                    float prevX = sx, prevY = sy;
                    for (int s = 1; s <= kSegs; ++s) {
                        const float t = static_cast<float>(s) / static_cast<float>(kSegs);
                        const float omt = 1.0f - t;
                        const float px = omt * omt * sx + 2.0f * omt * t * mx + t * t * dx;
                        const float py = omt * omt * sy + 2.0f * omt * t * my + t * t * dy;
                        r.drawLine(prevX, prevY, px, py, 1.8f, pal.accentR, pal.accentG, pal.accentB, arcAlpha);
                        prevX = px;
                        prevY = py;
                    }
                    r.drawCircle(dx, dy, 3.5f, pal.accentR, pal.accentG, pal.accentB, arcAlpha + 0.15f, 12);
                }
            }
        }
    }

    // Crisp outer brass border
    r.drawRoundedRectOutline(stageX, stageY, stageW, stageH, 6.0f, pal.trimR, pal.trimG, pal.trimB, 0.72f, 1.3f, 6);
}

bool TableRenderer::renderToPng(
    SolitaireBoard& board,
    uint32_t width,
    uint32_t height,
    const std::string& outputPngPath,
    int aaMode
) {
    board.computeLayout(static_cast<float>(width), static_cast<float>(height));
    for (int i = 0; i < 90; ++i) {
        board.updateAnimations(1.0f / 60.0f);
    }

    eatsbits::ui::BatchRenderer2D renderer;
    if (!renderer.initialize(nullptr, width, height, eatsbits::ui::RenderBackendType::Filament)) {
        return false;
    }
    CardTextureCache::instance().initialize();
    renderer.setDirectPresent(false);
    renderer.setAntiAliasingMode(aaMode);
    renderer.beginFrame(static_cast<float>(width), static_cast<float>(height));
    renderBoard(renderer, board, static_cast<float>(width), static_cast<float>(height));
    renderer.endFrame();

    std::vector<uint32_t> fbPixels;
    uint32_t outW = width;
    uint32_t outH = height;
    renderer.snapshotFramebuffer(fbPixels, outW, outH);
    renderer.shutdown();

    if (fbPixels.empty()) return false;

    std::vector<uint8_t> rgba(fbPixels.size() * 4);
    for (size_t i = 0; i < fbPixels.size(); ++i) {
        uint32_t p = fbPixels[i];
        rgba[i * 4 + 0] = static_cast<uint8_t>((p >> 16) & 0xFF);
        rgba[i * 4 + 1] = static_cast<uint8_t>((p >> 8) & 0xFF);
        rgba[i * 4 + 2] = static_cast<uint8_t>(p & 0xFF);
        rgba[i * 4 + 3] = static_cast<uint8_t>((p >> 24) & 0xFF);
    }

    return writePngFile(outputPngPath, outW, outH, rgba.data());
}

namespace {

struct LayoutFilterPopoverMetrics {
    float x{0.0f};
    float y{0.0f};
    float w{236.0f};
    float h{200.0f};
    float closeX{0.0f};
    float closeY{0.0f};
    float closeS{20.0f};
    float allX{0.0f};
    float allY{0.0f};
    float allW{0.0f};
    float allH{22.0f};
    float onlyX{0.0f};
    float onlyY{0.0f};
    float onlyW{0.0f};
    float onlyH{22.0f};
    float listY{0.0f};
    float itemH{24.0f};
    float dealX{0.0f};
    float dealY{0.0f};
    float dealW{0.0f};
    float dealH{26.0f};
};

LayoutFilterPopoverMetrics computeLayoutFilterMetrics(
    float screenW,
    float screenH,
    size_t familyCount
) {
    LayoutFilterPopoverMetrics m{};
    constexpr float pad = 10.0f;
    constexpr float headerH = 26.0f;
    constexpr float quickH = 22.0f;
    constexpr float gap = 6.0f;
    m.w = 238.0f;
    m.itemH = (familyCount > 9) ? 21.0f : 24.0f;
    m.h = pad + headerH + gap + quickH + gap + static_cast<float>(familyCount) * m.itemH + gap + m.dealH + pad;

    if (s_statHudHit.hasLastCard) {
        if (s_statHudHit.lastCardX - m.w - 10.0f >= 8.0f) {
            m.x = s_statHudHit.lastCardX - m.w - 10.0f;
        } else {
            m.x = s_statHudHit.lastCardX + s_statHudHit.lastCardW + 10.0f;
        }
        m.y = s_statHudHit.lastCardY;
    } else {
        m.x = screenW - m.w - 16.0f;
        m.y = 56.0f;
    }
    m.x = std::clamp(m.x, 8.0f, std::max(8.0f, screenW - m.w - 8.0f));
    m.y = std::clamp(m.y, 8.0f, std::max(8.0f, screenH - m.h - 8.0f));

    m.closeS = 20.0f;
    m.closeX = m.x + m.w - pad - m.closeS;
    m.closeY = m.y + pad + 1.0f;

    const float innerW = m.w - pad * 2.0f;
    m.allY = m.y + pad + headerH + gap;
    m.allX = m.x + pad;
    m.allW = (innerW - 6.0f) * 0.42f;
    m.allH = quickH;

    m.onlyX = m.allX + m.allW + 6.0f;
    m.onlyY = m.allY;
    m.onlyW = innerW - m.allW - 6.0f;
    m.onlyH = quickH;

    m.listY = m.allY + quickH + gap;

    m.dealX = m.x + pad;
    m.dealW = innerW;
    m.dealY = m.listY + static_cast<float>(familyCount) * m.itemH + gap;
    return m;
}

void drawLayoutFilterPopover(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float mouseX,
    float mouseY,
    const std::string& gameId,
    const std::vector<std::string>& families,
    const std::string& currentFamily
) {
    if (families.empty()) return;
    const auto m = computeLayoutFilterMetrics(screenW, screenH, families.size());
    const auto& cPal = clockwork_ui::palette();
    const auto& sm = SettingsManager::instance();

    r.drawRectDropShadow(m.x, m.y, m.w, m.h, 10.0f, 16.0f,
                         eatsbits::ui::LightSource2D{m.x + m.w * 0.5f, -200.0f, 1.0f}, 0.62f);
    r.drawRoundedRectGradient(m.x, m.y, m.w, m.h, 8.0f,
                              cPal.chassisLightR, cPal.chassisLightG, cPal.chassisLightB,
                              cPal.chassisDarkR, cPal.chassisDarkG, cPal.chassisDarkB,
                              0.96f, 6);
    r.drawRoundedRectOutline(m.x, m.y, m.w, m.h, 8.0f,
                             cPal.brassMidR, cPal.brassMidG, cPal.brassMidB, 0.90f, 1.5f, 6);
    clockwork_ui::drawRivetedBorder(r, m.x, m.y, m.w, m.h, 8.0f, 34.0f, 2.0f, false);

    const int32_t enabledCnt = sm.enabledLayoutFamilyCount(gameId, families);
    std::string hdr = "LAYOUTS (" + std::to_string(enabledCnt) + "/" + std::to_string(families.size()) + ")";
    eatsbits::ui::glyph::drawVectorText(r, hdr, m.x + 12.0f, m.y + 15.0f, 11.5f,
                                        cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB, 0.96f);

    const bool closeHov = (mouseX >= m.closeX && mouseX <= m.closeX + m.closeS &&
                           mouseY >= m.closeY && mouseY <= m.closeY + m.closeS);
    clockwork_ui::drawPewterButton(r, m.closeX, m.closeY, m.closeS, m.closeS, 4.0f, "X", closeHov, false, 10.0f);

    const bool allHov = (mouseX >= m.allX && mouseX <= m.allX + m.allW &&
                         mouseY >= m.allY && mouseY <= m.allY + m.allH);
    const bool allActive = (enabledCnt == static_cast<int32_t>(families.size()));
    clockwork_ui::drawBrassButton(r, m.allX, m.allY, m.allW, m.allH, 4.0f, "ALL", allHov, allActive, 9.5f);

    const bool onlyHov = (mouseX >= m.onlyX && mouseX <= m.onlyX + m.onlyW &&
                          mouseY >= m.onlyY && mouseY <= m.onlyY + m.onlyH);
    const bool onlyActive = (enabledCnt == 1 && !currentFamily.empty() && sm.isLayoutFamilyEnabled(gameId, currentFamily));
    clockwork_ui::drawPewterButton(r, m.onlyX, m.onlyY, m.onlyW, m.onlyH, 4.0f, "ONLY CURRENT", onlyHov, onlyActive, 9.5f);

    for (size_t i = 0; i < families.size(); ++i) {
        const std::string& fam = families[i];
        const float iy = m.listY + static_cast<float>(i) * m.itemH;
        const float ix = m.x + 10.0f;
        const float iw = m.w - 20.0f;
        const bool enabled = sm.isLayoutFamilyEnabled(gameId, fam);
        const bool isCurrent = (!currentFamily.empty() && fam == currentFamily);
        const bool hov = (mouseX >= ix && mouseX <= ix + iw && mouseY >= iy && mouseY <= iy + m.itemH);

        if (hov || isCurrent) {
            r.drawRoundedRect(ix, iy + 1.0f, iw, m.itemH - 2.0f, 4.0f,
                              hov ? cPal.brassMidR : cPal.brassDarkR,
                              hov ? cPal.brassMidG : cPal.brassDarkG,
                              hov ? cPal.brassMidB : cPal.brassDarkB,
                              hov ? 0.30f : 0.18f, 3);
        }

        const float boxS = 13.0f;
        const float boxX = ix + 5.0f;
        const float boxY = iy + (m.itemH - boxS) * 0.5f;
        r.drawRoundedRect(boxX, boxY, boxS, boxS, 3.0f,
                          enabled ? cPal.furnaceAmberR : 0.14f,
                          enabled ? cPal.furnaceAmberG : 0.12f,
                          enabled ? cPal.furnaceAmberB : 0.10f,
                          enabled ? 0.92f : 0.85f, 3);
        r.drawRoundedRectOutline(boxX, boxY, boxS, boxS, 3.0f,
                                 enabled ? cPal.brassBrightR : cPal.brassDarkR,
                                 enabled ? cPal.brassBrightG : cPal.brassDarkG,
                                 enabled ? cPal.brassBrightB : cPal.brassDarkB,
                                 0.90f, 1.0f, 3);
        if (enabled) {
            r.drawLine(boxX + 3.0f, boxY + boxS * 0.54f, boxX + boxS * 0.44f, boxY + boxS - 3.0f,
                       0.12f, 0.08f, 0.04f, 0.98f, 1.8f);
            r.drawLine(boxX + boxS * 0.44f, boxY + boxS - 3.0f, boxX + boxS - 2.5f, boxY + 3.0f,
                       0.12f, 0.08f, 0.04f, 0.98f, 1.8f);
        }

        const float txtX = boxX + boxS + 8.0f;
        const float txtSz = (families.size() > 9) ? 9.5f : 10.0f;
        const float txtY = iy + (m.itemH - txtSz) * 0.5f;
        const float alpha = enabled ? 0.96f : 0.48f;
        eatsbits::ui::glyph::drawVectorText(
            r, fam, txtX, txtY, txtSz,
            isCurrent ? cPal.brassBrightR : cPal.dialParchmentR,
            isCurrent ? cPal.brassBrightG : cPal.dialParchmentG,
            isCurrent ? cPal.brassBrightB : cPal.dialParchmentB,
            alpha
        );
        if (isCurrent) {
            r.drawCircle(ix + iw - 8.0f, iy + m.itemH * 0.5f, 3.0f,
                         cPal.furnaceAmberR, cPal.furnaceAmberG, cPal.furnaceAmberB, 0.95f, 12);
        }
    }

    const bool dealHov = (mouseX >= m.dealX && mouseX <= m.dealX + m.dealW &&
                          mouseY >= m.dealY && mouseY <= m.dealY + m.dealH);
    clockwork_ui::drawFurnaceButton(r, m.dealX, m.dealY, m.dealW, m.dealH, 4.0f, "DEAL NEW LAYOUT", dealHov, false, 10.0f);
}

void drawPlayContextMenu(
    eatsbits::ui::BatchRenderer2D& r,
    float width,
    float height,
    float anchorX,
    float anchorY,
    float mouseX,
    float mouseY,
    bool isSolvableActive,
    int& hoveredOption
) {
    constexpr float menuW = 230.0f;
    constexpr float itemH = 30.0f;
    constexpr float headerH = 26.0f;
    constexpr float pad = 8.0f;
    constexpr int kCount = 6;
    constexpr float menuH = headerH + static_cast<float>(kCount) * itemH + pad * 2.0f;

    float menuX = anchorX;
    float menuY = (anchorY > height * 0.5f) ? (anchorY - menuH - 8.0f) : (anchorY + 44.0f);
    menuX = std::clamp(menuX, 8.0f, width - menuW - 8.0f);
    menuY = std::clamp(menuY, 8.0f, height - menuH - 8.0f);

    const auto& cpal = clockwork_ui::palette();

    // 1. Drop shadow
    r.drawRectDropShadow(menuX, menuY, menuW, menuH, 10.0f, 18.0f,
                         eatsbits::ui::LightSource2D{menuX + menuW * 0.5f, -200.0f, 1.0f}, 0.65f);

    // 2. Chassis background
    r.drawRoundedRectGradient(
        menuX, menuY, menuW, menuH, 8.0f,
        cpal.chassisLightR, cpal.chassisLightG, cpal.chassisLightB,
        cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB,
        0.96f, 6
    );
    r.drawRoundedRectOutline(
        menuX, menuY, menuW, menuH, 8.0f,
        cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.95f, 1.4f, 6
    );

    // 3. Header
    eatsbits::ui::glyph::drawVectorText(
        r, "NEW DEAL OPTIONS", menuX + 12.0f, menuY + 7.0f, 10.0f,
        cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.95f
    );
    r.drawLine(menuX + 10.0f, menuY + headerH, menuX + menuW - 10.0f, menuY + headerH,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.7f, 1.0f);

    // 4. Options
    struct Option {
        const char* glyph;
        const char* label;
    };
    const Option options[kCount] = {
        { "▶", "New Random Deal" },
        { "*", "New Solvable Deal" },
        { "↺", "Restart Current Deal" },
        { isSolvableActive ? "[x]" : "[ ]", "Solvable Mode (Shift+N)" },
        { ">>", "Screensaver (Shift+A)" },
        { "G", "Game Library..." }
    };

    hoveredOption = -1;
    float curY = menuY + headerH + pad * 0.5f;
    for (int i = 0; i < kCount; ++i) {
        bool hovered = (mouseX >= menuX + pad && mouseX <= menuX + menuW - pad &&
                        mouseY >= curY && mouseY <= curY + itemH);
        if (hovered) hoveredOption = i;

        if (hovered) {
            r.drawRoundedRect(
                menuX + pad, curY, menuW - pad * 2.0f, itemH, 4.0f,
                cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.22f, 4
            );
            r.drawRoundedRectOutline(
                menuX + pad, curY, menuW - pad * 2.0f, itemH, 4.0f,
                cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.8f, 1.0f, 4
            );
        }

        eatsbits::ui::glyph::drawVectorText(
            r, options[i].glyph, menuX + pad + 8.0f, curY + 8.0f, 11.0f,
            hovered ? cpal.brassBrightR : cpal.brassHighlightR,
            hovered ? cpal.brassBrightG : cpal.brassHighlightG,
            hovered ? cpal.brassBrightB : cpal.brassHighlightB,
            1.0f
        );

        eatsbits::ui::glyph::drawVectorText(
            r, options[i].label, menuX + pad + 32.0f, curY + 8.0f, 11.0f,
            hovered ? 1.0f : 0.88f,
            hovered ? 0.96f : 0.84f,
            hovered ? 0.85f : 0.76f,
            1.0f
        );

        curY += itemH;
    }
}

void drawToolbarConfigMenu(
    eatsbits::ui::BatchRenderer2D& r,
    float width,
    float height,
    float anchorX,
    float anchorY,
    float mouseX,
    float mouseY,
    const AppSettings& s,
    int& hoveredScaleIdx,
    int& hoveredToggleIdx,
    bool& hoveredClose
) {
    constexpr float menuW = 240.0f;
    constexpr float headerH = 26.0f;
    constexpr float scaleRowH = 34.0f;
    constexpr float itemH = 26.0f;
    constexpr float pad = 8.0f;
    constexpr int kNumToggles = 9;
    constexpr float footerH = 32.0f;
    constexpr float menuH = headerH + scaleRowH + 14.0f + static_cast<float>(kNumToggles) * itemH + footerH + pad * 2.0f;

    float menuX = anchorX;
    float menuY = (anchorY > height * 0.5f) ? (anchorY - menuH - 8.0f) : (anchorY + 44.0f);
    menuX = std::clamp(menuX, 8.0f, width - menuW - 8.0f);
    menuY = std::clamp(menuY, 8.0f, height - menuH - 8.0f);

    const auto& cpal = clockwork_ui::palette();

    // 1. Drop shadow
    r.drawRectDropShadow(menuX, menuY, menuW, menuH, 10.0f, 18.0f,
                         eatsbits::ui::LightSource2D{menuX + menuW * 0.5f, -200.0f, 1.0f}, 0.65f);

    // 2. Chassis background
    r.drawRoundedRectGradient(
        menuX, menuY, menuW, menuH, 8.0f,
        cpal.chassisLightR, cpal.chassisLightG, cpal.chassisLightB,
        cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB,
        0.97f, 6
    );
    r.drawRoundedRectOutline(
        menuX, menuY, menuW, menuH, 8.0f,
        cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.95f, 1.4f, 6
    );

    // 3. Header
    eatsbits::ui::glyph::drawVectorText(
        r, "TOOLBAR CONFIGURATION", menuX + 12.0f, menuY + 7.0f, 10.0f,
        cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.95f
    );
    r.drawLine(menuX + 10.0f, menuY + headerH, menuX + menuW - 10.0f, menuY + headerH,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.7f, 1.0f);

    // 4. Scale row
    float scaleY = menuY + headerH + 6.0f;
    const char* scaleNames[3] = { "Small", "Regular", "Large" };
    const float pillW = (menuW - pad * 2.0f - 8.0f) / 3.0f;
    const float pillH = 22.0f;

    hoveredScaleIdx = -1;
    for (int i = 0; i < 3; ++i) {
        float px = menuX + pad + static_cast<float>(i) * (pillW + 4.0f);
        bool isCurrent = (static_cast<int>(s.toolbarScale) == i);
        bool hovered = (mouseX >= px && mouseX <= px + pillW && mouseY >= scaleY && mouseY <= scaleY + pillH);
        if (hovered) hoveredScaleIdx = i;

        if (isCurrent) {
            r.drawRoundedRect(px, scaleY, pillW, pillH, 4.0f,
                              cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.40f, 4);
            r.drawRoundedRectOutline(px, scaleY, pillW, pillH, 4.0f,
                                     cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f, 1.2f, 4);
        } else if (hovered) {
            r.drawRoundedRect(px, scaleY, pillW, pillH, 4.0f,
                              cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.20f, 4);
            r.drawRoundedRectOutline(px, scaleY, pillW, pillH, 4.0f,
                                     cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.7f, 1.0f, 4);
        } else {
            r.drawRoundedRect(px, scaleY, pillW, pillH, 4.0f,
                              cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB, 0.60f, 4);
            r.drawRoundedRectOutline(px, scaleY, pillW, pillH, 4.0f,
                                     cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.5f, 1.0f, 4);
        }

        const float txtW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, scaleNames[i]);
        eatsbits::ui::glyph::drawVectorText(
            r, scaleNames[i], px + (pillW - txtW) * 0.5f, scaleY + 5.5f, 9.0f,
            isCurrent ? cpal.brassHighlightR : 0.80f,
            isCurrent ? cpal.brassHighlightG : 0.78f,
            isCurrent ? cpal.brassHighlightB : 0.72f,
            1.0f
        );
    }

    // Divider
    float divY = scaleY + pillH + 8.0f;
    r.drawLine(menuX + 10.0f, divY, menuX + menuW - 10.0f, divY,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.5f, 1.0f);

    // Section label
    eatsbits::ui::glyph::drawVectorText(
        r, "VISIBLE ICONS", menuX + 12.0f, divY + 4.0f, 9.0f,
        cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.75f
    );

    // 5. Toggle checkboxes
    struct ToggleDef {
        uint32_t flag;
        const char* label;
        const char* glyph;
    };
    const ToggleDef toggles[kNumToggles] = {
        { ToolbarItem_Play,       "Play / Deal",       "▶" },
        { ToolbarItem_Undo,       "Undo",              "<" },
        { ToolbarItem_Redo,       "Redo",              ">" },
        { ToolbarItem_AutoPlay,   "Auto-Play",         ">>" },
        { ToolbarItem_Hint,       "Hint",              "?" },
        { ToolbarItem_Restart,    "Restart Deal",      "↺" },
        { ToolbarItem_Solvable,   "Solvable Deal",     "*" },
        { ToolbarItem_Seed,       "Deal Seed",         "#" },
        { ToolbarItem_GameSelect, "Select Game",       "G" }
    };

    hoveredToggleIdx = -1;
    float curY = divY + 18.0f;
    for (int i = 0; i < kNumToggles; ++i) {
        bool isEnabled = (s.toolbarItems & toggles[i].flag) != 0;
        bool hovered = (mouseX >= menuX + pad && mouseX <= menuX + menuW - pad &&
                        mouseY >= curY && mouseY <= curY + itemH);
        if (hovered) hoveredToggleIdx = i;

        if (hovered) {
            r.drawRoundedRect(
                menuX + pad, curY, menuW - pad * 2.0f, itemH, 4.0f,
                cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.15f, 4
            );
        }

        const float cbSize = 13.0f;
        const float cbX = menuX + pad + 6.0f;
        const float cbY = curY + (itemH - cbSize) * 0.5f;

        r.drawRoundedRect(cbX, cbY, cbSize, cbSize, 3.0f,
                          isEnabled ? cpal.furnaceAmberR : cpal.chassisDarkR,
                          isEnabled ? cpal.furnaceAmberG : cpal.chassisDarkG,
                          isEnabled ? cpal.furnaceAmberB : cpal.chassisDarkB,
                          0.85f, 4);
        r.drawRoundedRectOutline(cbX, cbY, cbSize, cbSize, 3.0f,
                                 cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.9f, 1.0f, 4);

        if (isEnabled) {
            eatsbits::ui::glyph::drawVectorText(
                r, "x", cbX + 2.5f, cbY + 1.5f, 9.0f,
                cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 1.0f
            );
        }

        eatsbits::ui::glyph::drawVectorText(
            r, toggles[i].glyph, cbX + cbSize + 8.0f, curY + 6.0f, 10.0f,
            cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.9f
        );

        eatsbits::ui::glyph::drawVectorText(
            r, toggles[i].label, cbX + cbSize + 28.0f, curY + 6.5f, 10.0f,
            isEnabled ? 0.90f : 0.55f,
            isEnabled ? 0.88f : 0.52f,
            isEnabled ? 0.82f : 0.48f,
            1.0f
        );

        curY += itemH;
    }

    // 6. Close button in footer
    float closeBtnY = curY + 4.0f;
    float closeBtnW = menuW - pad * 2.0f;
    float closeBtnH = 22.0f;
    hoveredClose = (mouseX >= menuX + pad && mouseX <= menuX + pad + closeBtnW &&
                    mouseY >= closeBtnY && mouseY <= closeBtnY + closeBtnH);

    r.drawRoundedRect(
        menuX + pad, closeBtnY, closeBtnW, closeBtnH, 4.0f,
        hoveredClose ? cpal.furnaceAmberR : cpal.chassisDarkR,
        hoveredClose ? cpal.furnaceAmberG : cpal.chassisDarkG,
        hoveredClose ? cpal.furnaceAmberB : cpal.chassisDarkB,
        hoveredClose ? 0.35f : 0.60f, 4
    );
    r.drawRoundedRectOutline(
        menuX + pad, closeBtnY, closeBtnW, closeBtnH, 4.0f,
        hoveredClose ? cpal.brassHighlightR : cpal.brassMidR,
        hoveredClose ? cpal.brassHighlightG : cpal.brassMidG,
        hoveredClose ? cpal.brassHighlightB : cpal.brassMidB,
        0.85f, 1.0f, 4
    );
    const float doneTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.0f, "Done");
    eatsbits::ui::glyph::drawVectorText(
        r, "Done", menuX + (menuW - doneTxtW) * 0.5f, closeBtnY + 5.5f, 10.0f,
        hoveredClose ? cpal.brassHighlightR : 0.85f,
        hoveredClose ? cpal.brassHighlightG : 0.82f,
        hoveredClose ? cpal.brassHighlightB : 0.78f,
        1.0f
    );
}

struct AutoPlayFxMenuLayout {
    float menuX{0.0f};
    float menuY{0.0f};
    float menuW{232.0f};
    float menuH{0.0f};
    float pad{8.0f};
    float headerH{26.0f};
    float itemH{26.0f};
    float itemsStartY{0.0f};
    float footerY{0.0f};
    float footerBtnH{22.0f};
    float allOnX{0.0f};
    float resetX{0.0f};
    float allOffX{0.0f};
    float footerBtnW{0.0f};
};

AutoPlayFxMenuLayout computeAutoPlayFxMenuLayout(
    float screenW,
    float screenH,
    float anchorX,
    float anchorY
) noexcept {
    AutoPlayFxMenuLayout l{};
    constexpr int kNumItems = 5;
    constexpr float footerPadTop = 8.0f;
    l.menuH = l.headerH + 6.0f + static_cast<float>(kNumItems) * l.itemH + footerPadTop + l.footerBtnH + l.pad;
    l.menuX = std::clamp(anchorX - l.menuW * 0.5f, 8.0f, std::max(8.0f, screenW - l.menuW - 8.0f));
    l.menuY = std::clamp(anchorY - l.menuH - 10.0f, 8.0f, std::max(8.0f, screenH - l.menuH - 8.0f));
    l.itemsStartY = l.menuY + l.headerH + 6.0f;
    l.footerY = l.itemsStartY + static_cast<float>(kNumItems) * l.itemH + footerPadTop;
    l.footerBtnW = (l.menuW - l.pad * 2.0f - 10.0f) / 3.0f;
    l.allOnX = l.menuX + l.pad;
    l.resetX = l.allOnX + l.footerBtnW + 5.0f;
    l.allOffX = l.resetX + l.footerBtnW + 5.0f;
    return l;
}

void drawAutoPlayFxMenu(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float anchorX,
    float anchorY,
    float mouseX,
    float mouseY,
    AutoPlayContext ctx,
    const AutoPlayProfile& p
) {
    const auto& cpal = clockwork_ui::palette();
    const AutoPlayFxMenuLayout l = computeAutoPlayFxMenuLayout(screenW, screenH, anchorX, anchorY);

    // 1. Drop shadow
    eatsbits::ui::LightSource2D light{screenW * 0.5f, -200.0f, 500.0f};
    r.drawRectDropShadow(l.menuX, l.menuY, l.menuW, l.menuH, 8.0f, 16.0f, light, 0.72f);

    // 2. Chassis background + brass border
    r.drawRoundedRectGradient(
        l.menuX, l.menuY, l.menuW, l.menuH, 8.0f,
        cpal.chassisLightR, cpal.chassisLightG, cpal.chassisLightB,
        cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB,
        0.97f, 6
    );
    r.drawRoundedRectOutline(
        l.menuX, l.menuY, l.menuW, l.menuH, 8.0f,
        cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.95f, 1.4f, 6
    );

    // 3. Header (context-aware)
    const std::string headerTitle = std::string(autoPlayContextLabel(ctx)) + " FX";
    eatsbits::ui::glyph::drawVectorText(
        r, headerTitle.c_str(), l.menuX + 12.0f, l.menuY + 7.5f, 10.0f,
        cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.95f
    );
    const char* statusTag = p.fxEnabled ? "ON" : "OFF";
    const float tagW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, statusTag);
    eatsbits::ui::glyph::drawVectorText(
        r, statusTag, l.menuX + l.menuW - l.pad - tagW - 4.0f, l.menuY + 8.0f, 9.0f,
        p.fxEnabled ? cpal.brassHighlightR : 0.62f,
        p.fxEnabled ? cpal.brassHighlightG : 0.58f,
        p.fxEnabled ? cpal.brassHighlightB : 0.52f,
        p.fxEnabled ? 0.95f : 0.75f
    );
    r.drawLine(l.menuX + 10.0f, l.menuY + l.headerH, l.menuX + l.menuW - 10.0f, l.menuY + l.headerH,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.75f, 1.0f);

    // 4. Five FX toggle rows
    struct FxRowDef {
        const char* label;
        bool checked;
    };
    const FxRowDef rows[5] = {
        { "Card Outline",      p.fxOutline },
        { "Background Dim",    p.fxDim },
        { "Move Particles",    p.fxParticles },
        { "Camera Zoom / Pan", p.fxZoomPan },
        { "Rule Notes",        p.fxRuleNotes }
    };

    float curY = l.itemsStartY;
    for (int i = 0; i < 5; ++i) {
        const bool hovered = (mouseX >= l.menuX + l.pad && mouseX <= l.menuX + l.menuW - l.pad &&
                              mouseY >= curY && mouseY <= curY + l.itemH);
        const bool active = p.fxEnabled && rows[i].checked;
        if (hovered) {
            r.drawRoundedRect(
                l.menuX + l.pad, curY, l.menuW - l.pad * 2.0f, l.itemH, 4.0f,
                cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.16f, 4
            );
        }

        const float cbSize = 13.0f;
        const float cbX = l.menuX + l.pad + 6.0f;
        const float cbY = curY + (l.itemH - cbSize) * 0.5f;

        r.drawRoundedRect(cbX, cbY, cbSize, cbSize, 3.0f,
                          active ? cpal.furnaceAmberR : cpal.chassisDarkR,
                          active ? cpal.furnaceAmberG : cpal.chassisDarkG,
                          active ? cpal.furnaceAmberB : cpal.chassisDarkB,
                          active ? 0.88f : 0.75f, 4);
        r.drawRoundedRectOutline(cbX, cbY, cbSize, cbSize, 3.0f,
                                 cpal.brassMidR, cpal.brassMidG, cpal.brassMidB,
                                 p.fxEnabled ? 0.92f : 0.45f, 1.0f, 4);

        if (rows[i].checked) {
            const float checkAlpha = p.fxEnabled ? 1.0f : 0.40f;
            eatsbits::ui::glyph::drawVectorText(
                r, "x", cbX + 2.5f, cbY + 1.5f, 9.0f,
                cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, checkAlpha
            );
        }

        eatsbits::ui::glyph::drawVectorText(
            r, rows[i].label, cbX + cbSize + 10.0f, curY + 7.0f, 10.0f,
            active ? 0.92f : 0.58f,
            active ? 0.89f : 0.55f,
            active ? 0.82f : 0.50f,
            1.0f
        );

        curY += l.itemH;
    }

    // 5. Divider + quick preset pills (All On / Reset / All Off)
    r.drawLine(l.menuX + 10.0f, l.footerY - 4.0f, l.menuX + l.menuW - 10.0f, l.footerY - 4.0f,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.55f, 1.0f);

    auto drawFooterPill = [&](float px, const char* txt) {
        const bool hov = (mouseX >= px && mouseX <= px + l.footerBtnW &&
                          mouseY >= l.footerY && mouseY <= l.footerY + l.footerBtnH);
        r.drawRoundedRect(
            px, l.footerY, l.footerBtnW, l.footerBtnH, 4.0f,
            hov ? cpal.furnaceAmberR : cpal.chassisDarkR,
            hov ? cpal.furnaceAmberG : cpal.chassisDarkG,
            hov ? cpal.furnaceAmberB : cpal.chassisDarkB,
            hov ? 0.35f : 0.60f, 4
        );
        r.drawRoundedRectOutline(
            px, l.footerY, l.footerBtnW, l.footerBtnH, 4.0f,
            hov ? cpal.brassHighlightR : cpal.brassMidR,
            hov ? cpal.brassHighlightG : cpal.brassMidG,
            hov ? cpal.brassHighlightB : cpal.brassMidB,
            0.85f, 1.0f, 4
        );
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.0f, txt);
        eatsbits::ui::glyph::drawVectorText(
            r, txt, px + (l.footerBtnW - tw) * 0.5f, l.footerY + 5.5f, 9.0f,
            hov ? cpal.brassHighlightR : 0.85f,
            hov ? cpal.brassHighlightG : 0.82f,
            hov ? cpal.brassHighlightB : 0.78f,
            1.0f
        );
    };

    drawFooterPill(l.allOnX, "All On");
    drawFooterPill(l.resetX, "Reset");
    drawFooterPill(l.allOffX, "All Off");
}

struct CopyMovesMenuLayout {
    float menuX{0.0f};
    float menuY{0.0f};
    float menuW{228.0f};
    float menuH{0.0f};
    float pad{8.0f};
    float headerH{26.0f};
    float itemH{26.0f};
    float itemsStartY{0.0f};
};

CopyMovesMenuLayout computeCopyMovesMenuLayout(
    float screenW,
    float screenH,
    float anchorX,
    float anchorY
) noexcept {
    CopyMovesMenuLayout l{};
    constexpr int kNumItems = 3;
    l.menuH = l.headerH + 6.0f + static_cast<float>(kNumItems) * l.itemH + l.pad;
    l.menuX = std::clamp(anchorX - l.menuW * 0.5f, 8.0f, std::max(8.0f, screenW - l.menuW - 8.0f));
    l.menuY = std::clamp(anchorY - l.menuH - 10.0f, 8.0f, std::max(8.0f, screenH - l.menuH - 8.0f));
    l.itemsStartY = l.menuY + l.headerH + 6.0f;
    return l;
}

void drawCopyMovesMenu(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float anchorX,
    float anchorY,
    float mouseX,
    float mouseY,
    const AutoPlayController& controller
) {
    const auto& cpal = clockwork_ui::palette();
    const CopyMovesMenuLayout l = computeCopyMovesMenuLayout(screenW, screenH, anchorX, anchorY);

    eatsbits::ui::LightSource2D light{screenW * 0.5f, -200.0f, 500.0f};
    r.drawRectDropShadow(l.menuX, l.menuY, l.menuW, l.menuH, 8.0f, 16.0f, light, 0.72f);

    r.drawRoundedRectGradient(
        l.menuX, l.menuY, l.menuW, l.menuH, 8.0f,
        cpal.chassisLightR, cpal.chassisLightG, cpal.chassisLightB,
        cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB,
        0.97f, 6
    );
    r.drawRoundedRectOutline(
        l.menuX, l.menuY, l.menuW, l.menuH, 8.0f,
        cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.95f, 1.4f, 6
    );

    eatsbits::ui::glyph::drawVectorText(
        r, "EXPORT MOVES", l.menuX + 12.0f, l.menuY + 7.5f, 10.0f,
        cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.95f
    );
    const std::string countTag = std::to_string(controller.totalMoves()) + " mv";
    const float tagW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, countTag.c_str());
    eatsbits::ui::glyph::drawVectorText(
        r, countTag.c_str(), l.menuX + l.menuW - l.pad - tagW - 4.0f, l.menuY + 8.0f, 9.0f,
        cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.85f
    );
    r.drawLine(l.menuX + 10.0f, l.menuY + l.headerH, l.menuX + l.menuW - 10.0f, l.menuY + l.headerH,
               cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.75f, 1.0f);

    const std::string upToLabel = "Copy Up to Move " + std::to_string(controller.currentMoveIndex());
    const char* labels[3] = {
        "Copy Move List (All)",
        upToLabel.c_str(),
        "Copy Replay Code (sol1:)"
    };
    const bool enabled[3] = {
        controller.totalMoves() > 0,
        controller.currentMoveIndex() > 0,
        controller.totalMoves() > 0
    };

    float curY = l.itemsStartY;
    for (int i = 0; i < 3; ++i) {
        const bool hovered = enabled[i] &&
                             (mouseX >= l.menuX + l.pad && mouseX <= l.menuX + l.menuW - l.pad &&
                              mouseY >= curY && mouseY <= curY + l.itemH);
        if (hovered) {
            r.drawRoundedRect(
                l.menuX + l.pad, curY, l.menuW - l.pad * 2.0f, l.itemH, 4.0f,
                cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.18f, 4
            );
        }
        eatsbits::ui::glyph::drawVectorText(
            r, labels[i], l.menuX + l.pad + 8.0f, curY + 7.0f, 10.0f,
            hovered ? cpal.brassHighlightR : (enabled[i] ? 0.92f : 0.48f),
            hovered ? cpal.brassHighlightG : (enabled[i] ? 0.89f : 0.46f),
            hovered ? cpal.brassHighlightB : (enabled[i] ? 0.82f : 0.42f),
            1.0f
        );
        curY += l.itemH;
    }
}

void copyTransportTextToClipboard(const std::string& text, GLFWwindow* window) {
#if !defined(__EMSCRIPTEN__)
    if (window) {
        glfwSetClipboardString(window, text.c_str());
    }
#else
    (void)window;
    EM_ASM({
        const str = UTF8ToString($0);
        if (navigator.clipboard && navigator.clipboard.writeText) {
            navigator.clipboard.writeText(str).catch(function() {});
        }
    }, text.c_str());
#endif
}

std::string readTextFromClipboard(GLFWwindow* window) {
#if !defined(__EMSCRIPTEN__)
    if (window) {
        const char* clip = glfwGetClipboardString(window);
        if (clip) return std::string(clip);
    }
#else
    (void)window;
#endif
    return {};
}

bool promptSaveCardLayoutPath(const std::string& suggestedName, std::string& outPath) {
    const std::string dir = getSavedCardLayoutsDir();
#if !defined(__EMSCRIPTEN__)
    try { std::filesystem::create_directories(dir); } catch (...) {}
#endif
    const std::string defaultFile = sanitizeLayoutFilenameSlug(suggestedName) + ".sollayout.json";
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    char fileBuf[MAX_PATH] = {};
    const std::string initialFull = (std::filesystem::path(dir) / defaultFile).string();
    std::snprintf(fileBuf, sizeof(fileBuf), "%s", initialFull.c_str());

    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = "Card Layout (*.sollayout.json;*.json)\0*.sollayout.json;*.json\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = sizeof(fileBuf);
    ofn.lpstrInitialDir = dir.c_str();
    ofn.lpstrDefExt = "json";
    ofn.lpstrTitle = "Save Card Layout (card-layout/1)";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetSaveFileNameA(&ofn)) {
        outPath = std::string(fileBuf);
        return true;
    }
    return false;
#elif !defined(__EMSCRIPTEN__)
    outPath = (std::filesystem::path(dir) / defaultFile).string();
    return true;
#else
    (void)defaultFile; (void)outPath;
    return false;
#endif
}

bool promptOpenCardLayoutPath(std::string& outPath) {
    const std::string dir = getSavedCardLayoutsDir();
#if !defined(__EMSCRIPTEN__)
    try { std::filesystem::create_directories(dir); } catch (...) {}
#endif
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    char fileBuf[MAX_PATH] = {};
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = "Card Layout (*.sollayout.json;*.json)\0*.sollayout.json;*.json\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = sizeof(fileBuf);
    ofn.lpstrInitialDir = dir.c_str();
    ofn.lpstrTitle = "Load Card Layout (card-layout/1)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn)) {
        outPath = std::string(fileBuf);
        return true;
    }
    return false;
#elif !defined(__EMSCRIPTEN__)
    const auto saved = listSavedCardLayouts();
    if (!saved.empty()) {
        outPath = saved.front().filePath;
        return true;
    }
    return false;
#else
    (void)outPath;
    return false;
#endif
}

} // namespace

#if defined(__EMSCRIPTEN__)
static bool s_webResizePending = false;
static uint32_t s_webPendingCssW = 0;
static uint32_t s_webPendingCssH = 0;
static float s_webPendingDpr = 1.0f;
static bool s_webSafeAreaPending = false;
static float s_webPendingSafeTop = 0.0f;
static float s_webPendingSafeRight = 0.0f;
static float s_webPendingSafeBottom = 0.0f;
static float s_webPendingSafeLeft = 0.0f;
#endif

struct InteractiveContext {
    SolitaireBoard& board;
    AudioFoleyEngine& foley;
    eatsbits::ui::BatchRenderer2D renderer;
    GLFWwindow* window = nullptr;
    uint32_t width = 1280;
    uint32_t height = 720;
#if defined(__EMSCRIPTEN__)
    uint32_t fbWidth = 1280;
    uint32_t fbHeight = 720;
    float currentDpr = 1.0f;
#endif

    AutoPlayController autoPlayController;
    int draggedPile = -1;
    int draggedCardIdx = -1;
    double dragStartMouseX = 0.0;
    double dragStartMouseY = 0.0;
    float dragOffsetX = 0.0f;
    float dragOffsetY = 0.0f;
    float dragGrabLocalX = 0.0f;
    float dragGrabLocalY = 0.0f;
    float dragPivotAngle = 0.0f;
    float dragPivotVel = 0.0f;
    float prevDragOffsetX = 0.0f;
    float prevDragOffsetY = 0.0f;
    std::array<float, 52> dragChainAngles{};
    std::array<float, 52> renderDragChainAngles{};
    std::array<float, 52> dragChainVels{};
    std::array<float, 52> dragChainPosX{};
    std::array<float, 52> dragChainPosY{};
    std::array<float, 52> dragChainVelX{};
    std::array<float, 52> dragChainVelY{};
    size_t dragChainCount = 0;
    bool dragChainInitialized = false;
    // Virtual hand drag state for Auto-Play / Replay / Show Me playback
    bool autoDragActive = false;
    size_t autoDragMoveIdx = SIZE_MAX;
    int autoDragPile = -1;
    int autoDragCardIdx = -1;
    float autoDragStartX = 0.0f;
    float autoDragStartY = 0.0f;
    float autoDragEndX = 0.0f;
    float autoDragEndY = 0.0f;
    float autoDragOffsetX = 0.0f;
    float autoDragOffsetY = 0.0f;
    float autoDragStartAngle = 0.0f;
    float autoDragEndAngle = 0.0f;
    float autoDragAngleDelta = 0.0f;
    float autoDragAngleOffset = 0.0f;
    // Virtual hand drag state for player click-to-move (single cards & full runs/fans)
    bool clickDragActive = false;
    uint32_t clickDragSeed = 0u;
    int clickDragFromPile = -1;
    int clickDragCardIdx = -1;
    int clickDragToPile = -1;
    float clickDragElapsed = 0.0f;
    float clickDragDuration = 0.17f;
    float clickDragStartX = 0.0f;
    float clickDragStartY = 0.0f;
    float clickDragEndX = 0.0f;
    float clickDragEndY = 0.0f;
    float clickDragOffsetX = 0.0f;
    float clickDragOffsetY = 0.0f;
    float clickDragStartAngle = 0.0f;
    float clickDragEndAngle = 0.0f;
    float clickDragAngleDelta = 0.0f;
    float clickDragAngleOffset = 0.0f;
    float dragSoundAccumulator = 0.0f;
    double lastDragMouseX = 0.0;
    double lastDragMouseY = 0.0;

    // Free Table / Tabletop Sandbox interaction state
    struct SandboxPillBtn {
        float x{0.0f};
        float y{0.0f};
        float w{0.0f};
        float h{0.0f};
        const char* id{""};
        const char* label{""};
    };
    std::vector<int> sandboxSelectedPiles;
    bool sandboxMarqueeActive = false;
    float sandboxMarqueeStartX = 0.0f;
    float sandboxMarqueeStartY = 0.0f;
    float sandboxMarqueeCurX = 0.0f;
    float sandboxMarqueeCurY = 0.0f;
    bool sandboxGroupDragging = false;
    float sandboxGroupLastX = 0.0f;
    float sandboxGroupLastY = 0.0f;
    double sandboxDragPressTime = -10.0;
    bool sandboxHoldPromoted = false;
    bool sandboxRightDragging = false;
    int sandboxRightHitCard = -1;
    double lastSandboxTapTime = -10.0;
    int lastSandboxTapPile = -1;
    int lastSandboxTapCard = -1;
    bool sandboxLayoutPickerMode = false;
    bool sandboxShapeBarOpen = false;
    bool sandboxRotateDragging = false;
    float sandboxRotateHandleX = -1000.0f;
    float sandboxRotateHandleY = -1000.0f;
    float sandboxRotateHandleR = 15.0f;
    bool sandboxRotateHandleVisible = false;
    float sandboxRotatePivotX = 0.0f;
    float sandboxRotatePivotY = 0.0f;
    float sandboxRotateStartPtrAngle = 0.0f;
    float sandboxRotateStartMouseX = 0.0f;
    float sandboxRotateStartMouseY = 0.0f;
    float sandboxRotateLiveDeltaRad = 0.0f;
    double lastSandboxRotateClickTime = -10.0;
    struct SandboxRotateSnap {
        int pileIdx{0};
        float x{0.0f};
        float y{0.0f};
        float angle{0.0f};
    };
    std::vector<SandboxRotateSnap> sandboxRotateSnaps;
    std::vector<SandboxPillBtn> sandboxPillButtons;

    bool prevLeftDown = false;
    bool prevRightDown = false;
    bool prevMiddleDown = false;
    bool pendingLeftPress = false;
    bool pendingRightPress = false;
    bool pendingMiddlePress = false;
    struct PendingKeyEvent {
        int key{0};
        int action{0};
        int mods{0};
    };
    std::vector<PendingKeyEvent> pendingKeyEvents;
    float midPanLastX = 0.0f;
    float midPanLastY = 0.0f;
    double lastMiddleClickTime = -10.0;
    bool feltPanning = false;
    float feltPanLastX = 0.0f;
    float feltPanLastY = 0.0f;
    double lastFeltTapTime = -10.0;
    float lastFeltTapX = 0.0f;
    float lastFeltTapY = 0.0f;
    float lastWarpedFmx = 0.0f;
    float lastWarpedFmy = 0.0f;
    bool pinchActive = false;
    double pinchSuppressUntil = -10.0;
    float pinchLastDist = 0.0f;
    float pinchLastMidX = 0.0f;
    float pinchLastMidY = 0.0f;

    void clampUserCamera() noexcept {
        const float vw = static_cast<float>(width);
        const float vh = static_cast<float>(height);
        if (vw <= 0.0f || vh <= 0.0f) return;
        showcaseCam.userZoom = std::clamp(showcaseCam.userZoom, 1.0f, 3.0f);
        if (showcaseCam.userZoom <= 1.002f) {
            showcaseCam.userZoom = 1.0f;
            showcaseCam.userFocusX = vw * 0.5f;
            showcaseCam.userFocusY = vh * 0.5f;
        } else {
            const float halfW = (vw * 0.5f) / showcaseCam.userZoom;
            const float halfH = (vh * 0.5f) / showcaseCam.userZoom;
            showcaseCam.userFocusX = (halfW < vw * 0.5f) ? std::clamp(showcaseCam.userFocusX, halfW, vw - halfW) : (vw * 0.5f);
            showcaseCam.userFocusY = (halfH < vh * 0.5f) ? std::clamp(showcaseCam.userFocusY, halfH, vh - halfH) : (vh * 0.5f);
        }
    }

    void resetUserCamera() noexcept {
        const float vw = static_cast<float>(width);
        const float vh = static_cast<float>(height);
        showcaseCam.userZoom = 1.0f;
        showcaseCam.userFocusX = vw * 0.5f;
        showcaseCam.userFocusY = vh * 0.5f;
        showcaseCam.userPanActive = false;
    }

    void zoomUserCameraAt(float factor, float screenX, float screenY) noexcept {
        const float vw = static_cast<float>(width);
        const float vh = static_cast<float>(height);
        if (vw <= 0.0f || vh <= 0.0f) return;
        if (showcaseCam.userFocusX <= 0.0f && showcaseCam.userFocusY <= 0.0f) {
            showcaseCam.userFocusX = vw * 0.5f;
            showcaseCam.userFocusY = vh * 0.5f;
        }
        const float oldZoom = std::clamp(showcaseCam.userZoom, 1.0f, 3.0f);
        const float newZoom = std::clamp(oldZoom * factor, 1.0f, 3.0f);
        if (std::abs(newZoom - oldZoom) <= 0.0001f) return;

        const float boardX = showcaseCam.userFocusX + (screenX - vw * 0.5f) / oldZoom;
        const float boardY = showcaseCam.userFocusY + (screenY - vh * 0.5f) / oldZoom;
        showcaseCam.userZoom = newZoom;
        if (newZoom <= 1.002f) {
            resetUserCamera();
        } else {
            isGesturing = false;
            showcaseCam.userFocusX = boardX - (screenX - vw * 0.5f) / newZoom;
            showcaseCam.userFocusY = boardY - (screenY - vh * 0.5f) / newZoom;
            clampUserCamera();
        }
    }

    void panUserCameraBy(float screenDx, float screenDy) noexcept {
        if (showcaseCam.userZoom <= 1.002f) return;
        showcaseCam.userFocusX -= screenDx / showcaseCam.userZoom;
        showcaseCam.userFocusY -= screenDy / showcaseCam.userZoom;
        clampUserCamera();
    }
    bool prevKeyN = false;
    bool prevKeyR = false;
    bool prevKeyZ = false;
    bool prevKeyY = false;
    bool prevKeyH = false;
    bool prevKeyA = false;
    bool prevKeyT = false;
    bool prevKeyD = false;
    bool prevKeyW = false;
    bool prevKeyS = false;
    bool prevKeyC = false;
    bool prevKeyV = false;
    bool prevKeyM = false;
    bool prevKeyEsc = false;
    bool prevKeyF1 = false;
    bool prevKeyF2 = false;
    bool helpOpen = false;
    float helpAnim = 0.0f;
    bool helpTabPressed = false;
    bool helpTabPressedWasHeader = false;
    bool helpDrawerDragging = false;
    float helpDragStartX = 0.0f;
    float helpDragStartY = 0.0f;
    HelpDrawerEdge helpDragPreviewEdge = HelpDrawerEdge::Right;
    std::string helpPinnedTooltipText;
    float helpPinnedTooltipX = 0.0f;
    float helpPinnedTooltipY = 0.0f;
    int highlightedHelpZone = -1;
    KineticScroller helpScroller{};
    bool helpDraggingScrollbar = false;
    float prevHelpMouseX = -1.0f;
    float prevHelpMouseY = -1.0f;
    std::string lastOddsGameId;
    size_t lastTrailedMoveIdx = SIZE_MAX;
    int magicSoundAccum = 0;
    ShowcaseCameraState showcaseCam;
    DirectorRuntimeState directorState;
    bool directorHideHud = false;
    bool directorAutoExit = false;
    std::string recordMovesPath;
    std::vector<DirectorBeat> recordedBeats;
    size_t lastRecordedUndoDepth = 0;
    bool lastRecordedSolvable = true;
    std::string recordStatusBanner;
    float recordStatusTimer = 0.0f;
    std::vector<GhostCardCue> activeGhostCards;
    MagicParticleSystem magicParticles;
    HintHighlight hintHighlight{};
    uint32_t hintMoveCount = 0;
    HelpOddsInfo helpOdds{};
    std::atomic<bool> oddsCancel{false};
    std::mutex oddsMutex;
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
    std::thread oddsThread;
#endif

    LiveDemoStage helpLiveDemo;

    ~InteractiveContext() {
        cancelOddsAnalysis();
        asyncManager.stopWorker();
    }

    void cancelOddsAnalysis() {
        oddsCancel.store(true);
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
        if (oddsThread.joinable()) {
            oddsThread.join();
        }
#endif
        std::lock_guard<std::mutex> lk(oddsMutex);
        helpOdds.running = false;
    }

    void startOddsAnalysis() {
        cancelOddsAnalysis();
        oddsCancel.store(false);
        {
            std::lock_guard<std::mutex> lk(oddsMutex);
            helpOdds = {};
            helpOdds.running = true;
            helpOdds.totalSeeds = 12;
        }
        const uint32_t baseSeed = board.seed();
        const SolitaireGameDef defCopy = board.activeGameDef();
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
        oddsThread = std::thread([this, baseSeed, defCopy]() {
            uint32_t solved = 0;
            uint32_t timedOutCount = 0;
            std::vector<uint32_t> solvedStates;
            std::vector<uint32_t> solvedMoves;
            solvedStates.reserve(12);
            solvedMoves.reserve(12);
            SolitaireSolver solver;
            for (uint32_t i = 0; i < 12; ++i) {
                if (oddsCancel.load(std::memory_order_relaxed)) break;
                SolitaireBoard probe;
                probe.newDeal(baseSeed + 1 + i, defCopy);
                SolveResult res = solver.solve(probe, 20000, 220.0f, &oddsCancel);
                if (res.solved) {
                    ++solved;
                    solvedStates.push_back(res.statesExplored);
                    solvedMoves.push_back(static_cast<uint32_t>(res.moves.size()));
                } else if (res.timedOut) {
                    ++timedOutCount;
                }
                std::lock_guard<std::mutex> lk(oddsMutex);
                helpOdds.completedSeeds = i + 1;
            }
            std::lock_guard<std::mutex> lk(oddsMutex);
            const uint32_t done = std::max<uint32_t>(1, helpOdds.completedSeeds);
            const uint32_t pct = (solved * 100u) / done;
            helpOdds.oddsRating = static_cast<uint8_t>(std::clamp<uint32_t>(1 + pct / 20u, 1u, 5u));
            char oBuf[32];
            std::snprintf(oBuf, sizeof(oBuf), "%u%% (%u/%u)", pct, solved, done);
            helpOdds.oddsLabel = oBuf;

            auto medianOf = [](std::vector<uint32_t>& v) -> uint32_t {
                if (v.empty()) return 0;
                std::sort(v.begin(), v.end());
                return v[v.size() / 2];
            };
            const uint32_t medSolvedStates = medianOf(solvedStates);
            const uint32_t medSolvedMoves = medianOf(solvedMoves);
            const float solveRate = static_cast<float>(solved) / static_cast<float>(done);

            // Calibrate skill/difficulty primarily by empirical win rate, adjusted by
            // planning depth on solved deals (avoiding dead-end search-cap bias).
            int skill = 3;
            if (solveRate >= 0.90f) {
                skill = 1;
                if (medSolvedStates >= 400 || medSolvedMoves >= 80) skill = 3;
                else if (medSolvedStates >= 150 || medSolvedMoves >= 55) skill = 2;
            } else if (solveRate >= 0.70f) {
                skill = 2;
                if (medSolvedStates >= 1200 || medSolvedMoves >= 130) skill = 3;
            } else if (solveRate >= 0.35f) {
                skill = 3;
                if (medSolvedStates >= 2000) skill = 4;
            } else if (solveRate >= 0.15f) {
                skill = 4;
                if (medSolvedStates >= 3000) skill = 5;
            } else {
                skill = (timedOutCount > done / 2) ? 4 : 5;
            }
            helpOdds.skillRating = static_cast<uint8_t>(std::clamp(skill, 1, 5));
            static constexpr const char* kSkillLabels[5] = { "Easy", "Casual", "Moderate", "Hard", "Expert" };
            helpOdds.skillLabel = kSkillLabels[helpOdds.skillRating - 1];

            if (solved > 0) {
                if (medSolvedMoves < 45) { helpOdds.timeRating = 1; helpOdds.timeLabel = "Fast"; }
                else if (medSolvedMoves < 85) { helpOdds.timeRating = 2; helpOdds.timeLabel = "Quick"; }
                else if (medSolvedMoves < 140) { helpOdds.timeRating = 3; helpOdds.timeLabel = "Medium"; }
                else if (medSolvedMoves < 220) { helpOdds.timeRating = 4; helpOdds.timeLabel = "Long"; }
                else { helpOdds.timeRating = 5; helpOdds.timeLabel = "Marathon"; }
            } else {
                const uint32_t cards = (defCopy.deckCards > 0)
                    ? defCopy.deckCards
                    : static_cast<uint32_t>(std::max<uint8_t>(1, defCopy.decks)) * 52u;
                if (cards < 45) { helpOdds.timeRating = 2; helpOdds.timeLabel = "Quick"; }
                else if (cards <= 52) { helpOdds.timeRating = 3; helpOdds.timeLabel = "Medium"; }
                else { helpOdds.timeRating = 4; helpOdds.timeLabel = "Long"; }
            }
            helpOdds.hasResults = !oddsCancel.load(std::memory_order_relaxed);
            helpOdds.running = false;
        });
#endif
    }
    bool prevKeyF11 = false;
    bool prevKeyF12 = false;
    bool pendingScreenshotCapture = false;
    int pendingScreenshotSettleFrames = 0;
    bool prevKeyEnter = false;
    bool prevKey1 = false;
    bool prevKey2 = false;
    bool prevKey3 = false;
    bool prevKey4 = false;
    bool prevKey5 = false;
    bool prevKey6 = false;
    bool prevKey7 = false;
    bool prevKeyI = false;
    bool prevKeyO = false;
    bool prevKeyBack = false;
    bool prevKeyTab = false;
    bool prevKeyJ = false;
    bool prevKeyL = false;
    bool prevKeyG = false;
    bool prevKeyUp = false;
    bool prevKeyDown = false;
    bool prevKeyLeft = false;
    bool prevKeyRight = false;
    bool prevKeySpace = false;
    bool prevKeyP = false;
    bool prevKeyK = false;
    bool prevKeyF = false;
    bool prevKeyLBracket = false;
    bool prevKeyRBracket = false;
    bool prevKeyPageUp = false;
    bool prevKeyPageDown = false;
    bool prevKeyKpEnter = false;
    bool prevKeyMinus = false;
    bool prevKeyEqual = false;
    bool prevKeyKpAdd = false;
    bool prevKeyKpSub = false;
    bool prevKeyU = false;
    bool prevKeyB = false;
    bool prevKeyQ = false;
    bool prevKeyE = false;

    bool isFullscreen = false;
    bool hasSavedWindowState = false;
    int savedWindowX = 100;
    int savedWindowY = 100;
    int savedWindowW = 1280;
    int savedWindowH = 720;
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    LONG savedWindowStyle = 0;
#endif

    bool menuOpen = false;
    MenuAnchor menuAnchor = MenuAnchor::BottomLeft;
    bool menuFlowVertical = false;

    bool isClickingSolEngineOrb = false;
    bool isDraggingMenu = false;
    float menuDragStartMouseX = 0.0f;
    float menuDragStartMouseY = 0.0f;
    MenuAnchor dragPreviewAnchor = MenuAnchor::BottomLeft;
    bool dragPreviewFlowVertical = false;

    bool isGesturing = false;
    float gestureStartX = 0.0f;
    float gestureStartY = 0.0f;
    float gestureCurX = 0.0f;
    float gestureCurY = 0.0f;

    // Toolbar hold and context menu state
    int pressedToolbarBtn = BtnNone;
    float pressStartTime = 0.0f;
    float pressStartX = 0.0f;
    float pressStartY = 0.0f;
    bool holdTriggered = false;

    bool playMenuOpen = false;
    float playMenuAnchorX = 0.0f;

    // Script-driven toast notification (show_toast)
    std::string scriptToastText;
    float scriptToastRemaining = 0.0f;
    float scriptToastDuration = 2.5f;
    std::unordered_map<std::string, bool> loadedGameBundles;
    std::string activeStagePresetId;
    std::string activeStagePresetGameId;

    // Script-driven smooth atmosphere & ambience modulation (e.g. train speed, depot braking, tunnels)
    struct SmoothRamp {
        float value{0.0f};
        float startVal{0.0f};
        float targetVal{0.0f};
        float elapsed{0.0f};
        float duration{0.0f};
        bool active{false};

        void reset(float v) noexcept {
            value = startVal = targetVal = v;
            elapsed = duration = 0.0f;
            active = false;
        }
        void rampTo(float target, float durSec) noexcept {
            if (durSec <= 0.001f) {
                reset(target);
                return;
            }
            startVal = value;
            targetVal = target;
            elapsed = 0.0f;
            duration = durSec;
            active = true;
        }
        bool update(float dt) noexcept {
            if (!active) return false;
            elapsed += dt;
            const float u = std::clamp(elapsed / std::max(duration, 0.001f), 0.0f, 1.0f);
            const float s = u * u * (3.0f - 2.0f * u);
            value = startVal + (targetVal - startVal) * s;
            if (u >= 1.0f) {
                value = targetVal;
                active = false;
            }
            return true;
        }
    };
    float goboMotionPhase = 0.0f;
    SmoothRamp goboSpeedRamp{1.0f, 1.0f, 1.0f};
    SmoothRamp goboBiomeRamp{0.0f, 0.0f, 0.0f};
    SmoothRamp goboTunnelRamp{0.0f, 0.0f, 0.0f};
    SmoothRamp ambienceTempoRamp{1.0f, 1.0f, 1.0f};
    std::array<SmoothRamp, AudioFoleyEngine::kMaxAmbienceLayers> ambienceLayerRamps{};
    bool dynamicLightPosActive = false;
    SmoothRamp lightPosXRamp{0.50f, 0.50f, 0.50f};
    SmoothRamp lightPosYRamp{0.28f, 0.28f, 0.28f};
    SmoothRamp lightHeightRamp{480.0f, 480.0f, 480.0f};
    bool dynamicSceneDarknessActive = false;
    SmoothRamp sceneDarknessRamp{0.20f, 0.20f, 0.20f};
    std::string lastDynamicModGameId;

    void resetDynamicAtmosphereMods() {
        goboSpeedRamp.reset(1.0f);
        goboBiomeRamp.reset(0.0f);
        goboTunnelRamp.reset(0.0f);
        ambienceTempoRamp.reset(1.0f);
        dynamicLightPosActive = false;
        dynamicSceneDarknessActive = false;
        foley.setAmbienceRateScale(1.0f);
        for (auto& r : ambienceLayerRamps) {
            r.reset(1.0f);
        }
    }
    float playMenuAnchorY = 0.0f;

    bool layoutFilterOpen = false;

    bool toolbarConfigOpen = false;
    float toolbarConfigAnchorX = 0.0f;
    float toolbarConfigAnchorY = 0.0f;

    bool autoPlayFxMenuOpen = false;
    float autoPlayFxMenuAnchorX = 0.0f;
    float autoPlayFxMenuAnchorY = 0.0f;

    bool copyMovesMenuOpen = false;
    float copyMovesMenuAnchorX = 0.0f;
    float copyMovesMenuAnchorY = 0.0f;
    float copyMovesFeedbackTimer = 0.0f;
    bool draggingTransportScrubber = false;

    void anchorAutoPlayFxMenuToButton() {
        auto btns = buildTransportButtons(static_cast<float>(width), static_cast<float>(height), autoPlayController, board.safeBottom());
        for (const auto& b : btns) {
            if (b.id == BtnAutoPlayFxToggle) {
                autoPlayFxMenuAnchorX = b.x + (b.w + 16.0f) * 0.5f;
                autoPlayFxMenuAnchorY = b.y;
                return;
            }
        }
        autoPlayFxMenuAnchorX = static_cast<float>(width) * 0.5f;
        autoPlayFxMenuAnchorY = static_cast<float>(height) - 52.0f - board.safeBottom();
    }

    void anchorCopyMovesMenuToButton() {
        auto btns = buildTransportButtons(static_cast<float>(width), static_cast<float>(height), autoPlayController, board.safeBottom());
        for (const auto& b : btns) {
            if (b.id == BtnCopyMoves) {
                copyMovesMenuAnchorX = b.x + (b.w + 16.0f) * 0.5f;
                copyMovesMenuAnchorY = b.y;
                return;
            }
        }
        copyMovesMenuAnchorX = static_cast<float>(width) * 0.5f;
        copyMovesMenuAnchorY = static_cast<float>(height) - 52.0f - board.safeBottom();
    }

    void performCopyMoves(int exportMode) {
        if (!autoPlayController.isActive() || autoPlayController.totalMoves() == 0) return;
        const std::string gname = !board.activeGameDef().name.empty()
            ? board.activeGameDef().name
            : std::string(SolitaireBoard::variantName(board.variant()));
        std::string payload;
        if (exportMode == 1) {
            if (autoPlayController.currentMoveIndex() == 0) return;
            payload = autoPlayController.formatMoveListText(gname, board.seed(), true);
        } else if (exportMode == 2) {
            ReplayTrack track = autoPlayController.buildReplayTrack(activeGameId(), gname, false);
            payload = ReplayCodec::encode(track);
        } else {
            payload = autoPlayController.formatMoveListText(gname, board.seed(), false);
        }
        copyTransportTextToClipboard(payload, window);
        copyMovesFeedbackTimer = 1.8f;
        copyMovesMenuOpen = false;
        foley.triggerSound(FoleySound::WoodClick, 0.85f);
    }

    void openHistoryTransport() {
        autoCascadeActive = false;
        playMenuOpen = false;
        toolbarConfigOpen = false;
        autoPlayFxMenuOpen = false;
        copyMovesMenuOpen = false;
        draggingTransportScrubber = false;
        if (autoPlayController.isHistoryMode()) {
            autoPlayController.stop();
            foley.triggerSound(FoleySound::WoodClick, 0.72f);
        } else if (autoPlayController.startHistory(board)) {
            syncAutoPlayProfile();
            foley.triggerSound(FoleySound::Flip, 0.82f);
        } else {
            foley.triggerSound(FoleySound::WoodClick, 0.55f);
        }
    }

    bool autoCascadeActive = false;
    float autoCascadeTimer = 0.0f;
    float autoFinishDelayTimer = 0.0f;
    uint32_t autoFinishSuppressedSeed = 0u;
    uint32_t autoFinishSuppressedMoveCount = UINT32_MAX;
    bool prevAutoPlayActive = false;
    AutoPlayContext prevAutoPlayContext = AutoPlayContext::Solver;
    bool screensaverActive = false;

    void syncAutoPlayProfile() {
        const auto& prof = SettingsManager::instance().settings().autoPlayProfile(autoPlayController.activeContext());
        autoPlayController.applyProfile(prof);
    }
    VictoryGatherState victoryGather;
    VictoryPreviewState victoryPreview;
    VictoryScriptRuntime victoryScript;
    VictoryAudioDriver victoryAudio;
    bool pendingGatherDeal = false;
    uint32_t pendingGatherSeed = 0;
    bool pendingGatherSeedReady = false;
    bool pendingGatherSilent = false;
    double lastTime = 0.0;
    struct LaunchOverrides {
        std::string preset;
        std::string deck;
        std::string cardBack;
        std::string theme;
        std::string ambience;
        std::string sound;
        std::string postfx;
        std::string music;
        std::string game;
        uint32_t seed{0};
        std::string gistId;
        std::string sourceLabel;
        std::vector<std::string> stagedFilePaths;
        std::vector<std::string> musicPlaylistIds;
        std::vector<std::string> musicTrackIds;
    };

    LaunchOverrides sessionUrlOverrides_;
    bool hasSessionUrlOverrides_{false};
    std::string lastLoadedGistId_;

    SettingsDialog settingsDialog;
    SeedDialog seedDialog;
    StatsDialog statsDialog;
    GistImportDialog gistImportDialog;

    struct ActiveDealStatsTracker {
        std::string gameId;
        std::string gameName;
        uint8_t variant{0};
        uint32_t seed{0u};
        uint32_t layoutSeed{0u};
        uint32_t lastMoveCount{0u};
        float lastElapsedSec{0.0f};
        int32_t lastScore{0};
        uint32_t undos{0u};
        uint32_t hints{0u};
        uint32_t flags{StatsFlag_None};
        bool wasSandbox{false};
        bool recorded{false};
        bool initialized{false};
    } dealStats;
    bool nextDealIsSolvable{false};
    bool nextDealIsCustomSeed{false};
    LoadingDialog loadingDialog;
    GameBrowserDialog gameBrowserDialog;
    CommandRegistry commandRegistry;
    CommandPaletteDialog commandPaletteDialog;
    DynamicLightController lightController;

    enum class AsyncOp {
        None,
        Conditioning,
        DeckLoad,
        TableTheme,
        PresetLoad,
        SettingsApply,
        DisplayResize,
        FileDrop,
        SolvableDeal
    };

    struct AsyncManager {
        std::atomic<bool> isBusy{false};
        std::atomic<bool> cancelRequested{false};
        std::atomic<float> progress{0.0f};
        std::mutex mutex;
        std::string statusText{"Preparing assets..."};
        AsyncOp opType{AsyncOp::None};
        CardTextureCache::StagingDeck stagingDeck;
        bool stagingDeckReady{false};
        bool customBgReady{false};
        bool customAudioReady{false};
        EatsLoadResult pendingEatsResult;
        bool pendingEatsReady{false};
        std::string gistSourceLabel;
        std::string gistSubmittedInput;
        std::string gistError;
        TableThemeId targetTheme{TableThemeId::EmeraldLawn};
        std::string targetThemeSlug;
        bool themeReady{false};
        bool settingsApplyReady{false};
        bool displayResizeReady{false};
        std::string presetId;
        std::string presetName;
        bool presetPerGameScope{false};
        std::string presetGameId;
        AppSettings presetTargetSettings{};
        bool presetReady{false};
        bool presetHasThemeBake{false};
        bool presetHasDeckWork{false};
        std::string presetWebDeckId;
        TableThemeId presetPrevTheme{TableThemeId::EmeraldLawn};
        std::string presetPrevThemeSlug;
        TableTintPreset presetPrevTint{TableTintPreset::Auto};
        std::string presetPrevOption;
        uint32_t presetPrevLowPolySeed{0};
        uint32_t solvableSeed{0};
        bool solvableSeedReady{false};
        SolitaireGameDef solvableDef;
        std::string dialogTitle{"LOADING CONTENT..."};
        std::string dialogInitialStatus{"Preparing assets..."};
        bool dialogCancellable{true};
        bool silent{false};
        double startTime{0.0};
        double debounceSeconds{0.12}; // 120ms debounce threshold to prevent micro-flashes on fast cache hits
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
        std::thread workerThread;
#else
        std::function<void()> deferredSyncWork;
        bool deferredSyncPainted{false};
#endif

        void joinWorker() {
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
            if (workerThread.joinable()) {
                workerThread.join();
            }
#endif
        }

        void stopWorker() {
            if (isBusy.load()) {
                cancelRequested.store(true);
            }
            joinWorker();
        }

        void resetState() {
            opType = AsyncOp::None;
            themeReady = false;
            settingsApplyReady = false;
            displayResizeReady = false;
            targetThemeSlug.clear();
            stagingDeckReady = false;
            stagingDeck = CardTextureCache::StagingDeck{};
            customBgReady = false;
            customAudioReady = false;
            pendingEatsResult = EatsLoadResult{};
            pendingEatsReady = false;
            gistSourceLabel.clear();
            gistSubmittedInput.clear();
            gistError.clear();
            presetId.clear();
            presetName.clear();
            presetPerGameScope = false;
            presetGameId.clear();
            presetTargetSettings = AppSettings{};
            presetReady = false;
            presetHasThemeBake = false;
            presetHasDeckWork = false;
            presetWebDeckId.clear();
            presetPrevThemeSlug.clear();
            presetPrevOption.clear();
            solvableSeedReady = false;
            silent = false;
            cancelRequested.store(false);
            isBusy.store(false);
            progress.store(0.0f);
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
            deferredSyncWork = nullptr;
            deferredSyncPainted = false;
#endif
        }

        ~AsyncManager() {
            stopWorker();
        }
    } asyncManager;

    bool pendingDisplayRerender = false;
    float displayRerenderSettleTimer = 0.0f;

    void startAsyncTableTheme(const TableThemeDef& def) {
        asyncManager.stopWorker();

        auto& settings = SettingsManager::instance().settings();
        if (!def.options.empty()) {
            auto it = settings.tableThemeOptions.find(def.id);
            settings.tableThemeOption = (it != settings.tableThemeOptions.end()) ? it->second : def.options[0].id;
            settings.tableThemeOptions[def.id] = settings.tableThemeOption;
        } else {
            settings.tableThemeOption.clear();
        }
        board.setTableThemeOption(settings.tableThemeOption);
        ProceduralBackgroundSystem::instance().setThemeOption(settings.tableThemeOption);

        if (def.filePath.empty()) {
            ProceduralBackgroundSystem::instance().clearCustomEatsTheme();
            board.setTableTheme(TableThemeId::PastelTan);
            board.setTableThemeSlug(def.id);
            foley.setSurfaceMaterialFromTheme(def.id);
            lightController.applyThemeDefault(TableThemeId::PastelTan);
            settings.tableTheme = TableThemeId::PastelTan;
            settings.tableThemeSlug = def.id;
            SettingsManager::instance().save();
            ProceduralBackgroundSystem::instance().invalidateCache();
            asyncManager.resetState();
            foley.triggerSound(FoleySound::WoodClick, 0.85f);
            return;
        }

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.0f);
        asyncManager.themeReady = false;
        asyncManager.opType = AsyncOp::TableTheme;
        asyncManager.targetTheme = (def.legacyId != TableThemeId::Count) ? def.legacyId : TableThemeId::PaintedWood;
        asyncManager.targetThemeSlug = def.id;
        asyncManager.dialogTitle = "SYNTHESIZING TABLE SURFACE";
        asyncManager.dialogInitialStatus = "Synthesizing tactile surface texture: " + def.name + "...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.05;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = "Synthesizing procedural table surface: " + def.name + "...";
        }

        float curW = static_cast<float>(width);
        float curH = static_cast<float>(height);
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        bool ok = ProceduralBackgroundSystem::instance().prebakeThemeDef(
            def, curW, curH,
            eatsbits::ui::LightSource2D{curW * 0.5f, -200.0f, 1.0f},
            [this](float p, const std::string& msg) -> bool {
                asyncManager.progress.store(p);
                {
                    std::lock_guard<std::mutex> lock(asyncManager.mutex);
                    asyncManager.statusText = msg;
                }
                return !asyncManager.cancelRequested.load();
            }
        );
        if (ok && !asyncManager.cancelRequested.load()) {
            asyncManager.themeReady = true;
        }
        asyncManager.isBusy.store(false);
#else
        asyncManager.workerThread = std::thread([this, def, curW, curH]() {
            bool ok = ProceduralBackgroundSystem::instance().prebakeThemeDef(
                def, curW, curH,
                eatsbits::ui::LightSource2D{curW * 0.5f, -200.0f, 1.0f},
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(p);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                }
            );
            if (ok && !asyncManager.cancelRequested.load()) {
                asyncManager.themeReady = true;
            }
            asyncManager.isBusy.store(false);
        });
#endif
    }

    void startAsyncTableTheme(TableThemeId theme) {
        size_t idx = ProceduralBackgroundSystem::instance().findThemeIndex("", theme);
        const auto* def = ProceduralBackgroundSystem::instance().getThemeDef(idx);
        if (def) {
            startAsyncTableTheme(*def);
        } else {
            TableThemeDef fallbackDef{"", SolitaireBoard::themeName(theme), "", theme, false};
            startAsyncTableTheme(fallbackDef);
        }
    }

    void startAsyncConditioning(CardWearLevel wear, CardStock stock, bool silent = false, CardColorMode colorMode = CardColorMode::Count) {
        if (colorMode == CardColorMode::Count) {
            colorMode = CardTextureCache::instance().cardColorMode();
        }
        asyncManager.stopWorker();
        asyncManager.silent = silent;

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.0f);
        asyncManager.stagingDeckReady = false;
        asyncManager.stagingDeck = CardTextureCache::StagingDeck{};
        asyncManager.stagingDeck.hasNewBase = false;
        asyncManager.stagingDeck.theme = CardTextureCache::instance().currentDeckTheme();
        asyncManager.stagingDeck.deckId = CardTextureCache::instance().currentDeckId();
        asyncManager.stagingDeck.cardW = CardTextureCache::instance().cardWidth();
        asyncManager.stagingDeck.cardH = CardTextureCache::instance().cardHeight();
        asyncManager.opType = AsyncOp::Conditioning;
        asyncManager.dialogTitle = "CONDITIONING PLAYING CARDS";
        asyncManager.dialogInitialStatus = "Synthesizing physical paper stock & wear...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.12;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = "Initializing card paper simulation...";
        }

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        bool ok = CardTextureCache::instance().bakeStagedConditioning(
            asyncManager.stagingDeck, wear, stock,
            [this](float p, const std::string& msg) -> bool {
                asyncManager.progress.store(p);
                {
                    std::lock_guard<std::mutex> lock(asyncManager.mutex);
                    asyncManager.statusText = msg;
                }
                return !asyncManager.cancelRequested.load();
            },
            colorMode
        );
        if (ok && !asyncManager.cancelRequested.load()) {
            asyncManager.stagingDeckReady = true;
        }
        asyncManager.isBusy.store(false);
#else
        asyncManager.workerThread = std::thread([this, wear, stock, colorMode]() {
            bool ok = CardTextureCache::instance().bakeStagedConditioning(
                asyncManager.stagingDeck, wear, stock,
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(p);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                },
                colorMode
            );
            if (ok && !asyncManager.cancelRequested.load()) {
                asyncManager.stagingDeckReady = true;
            }
            asyncManager.isBusy.store(false);
        });
#endif
    }

    void startAsyncDeckTheme(DeckThemeId theme, CardWearLevel wear, CardStock stock, bool silent = false, CardColorMode colorMode = CardColorMode::Count) {
        if (colorMode == CardColorMode::Count) {
            colorMode = CardTextureCache::instance().cardColorMode();
        }
        asyncManager.stopWorker();
        asyncManager.silent = silent;

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.0f);
        asyncManager.stagingDeckReady = false;
        asyncManager.opType = AsyncOp::DeckLoad;
        asyncManager.dialogTitle = "LOADING DECK THEME";
        asyncManager.dialogInitialStatus = "Loading artwork and synthesizing textures...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.12;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = "Loading card artwork master...";
        }

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        bool ok = CardTextureCache::instance().loadStagedDeckTheme(
            asyncManager.stagingDeck, theme, wear, stock,
            CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH,
            [this](float p, const std::string& msg) -> bool {
                asyncManager.progress.store(p);
                {
                    std::lock_guard<std::mutex> lock(asyncManager.mutex);
                    asyncManager.statusText = msg;
                }
                return !asyncManager.cancelRequested.load();
            },
            colorMode
        );
        if (ok && !asyncManager.cancelRequested.load()) {
            asyncManager.stagingDeckReady = true;
        }
        asyncManager.isBusy.store(false);
#else
        asyncManager.workerThread = std::thread([this, theme, wear, stock, colorMode]() {
            bool ok = CardTextureCache::instance().loadStagedDeckTheme(
                asyncManager.stagingDeck, theme, wear, stock,
                CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH,
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(p);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                },
                colorMode
            );
            if (ok && !asyncManager.cancelRequested.load()) {
                asyncManager.stagingDeckReady = true;
            }
            asyncManager.isBusy.store(false);
        });
#endif
    }

    void startAsyncDeckDef(const CardTextureCache::DeckDef& def, CardWearLevel wear, CardStock stock, bool silent = false, CardColorMode colorMode = CardColorMode::Count) {
        if (colorMode == CardColorMode::Count) {
            colorMode = CardTextureCache::instance().cardColorMode();
        }
#if defined(__EMSCRIPTEN__)
        const bool isProceduralBuiltin = (def.legacyId == DeckThemeId::SolEngineClassic ||
                                          def.legacyId == DeckThemeId::SolPolyWhite ||
                                          def.legacyId == DeckThemeId::SolPolyDark ||
                                          def.legacyId == DeckThemeId::ScoundrelLowPoly ||
                                          def.legacyId == DeckThemeId::MemoryLowPoly ||
                                          def.legacyId == DeckThemeId::SolPolyClassic ||
                                          def.legacyId == DeckThemeId::SolPolyMobile ||
                                          def.legacyId == DeckThemeId::LowPolyWar ||
                                          def.legacyId == DeckThemeId::SolPolyJumbo);
        if (def.filePath.empty() && def.blobBase64.empty() && !isProceduralBuiltin) {
            std::string jsName = def.id;
            EM_ASM({
                if (window.loadDeckByName) {
                    window.loadDeckByName(UTF8ToString($0));
                }
            }, jsName.c_str());
            return;
        }
#endif
        asyncManager.stopWorker();
        asyncManager.silent = silent;

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.0f);
        asyncManager.stagingDeckReady = false;
        asyncManager.opType = AsyncOp::DeckLoad;
        asyncManager.dialogTitle = "LOADING DECK THEME";
        asyncManager.dialogInitialStatus = "Loading " + def.name + "...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.12;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = "Loading card artwork master...";
        }

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        bool ok = CardTextureCache::instance().loadStagedDeckByDef(
            asyncManager.stagingDeck, def, wear, stock,
            CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH,
            [this](float p, const std::string& msg) -> bool {
                asyncManager.progress.store(p);
                {
                    std::lock_guard<std::mutex> lock(asyncManager.mutex);
                    asyncManager.statusText = msg;
                }
                return !asyncManager.cancelRequested.load();
            },
            colorMode
        );
        if (ok && !asyncManager.cancelRequested.load()) {
            asyncManager.stagingDeckReady = true;
        }
        asyncManager.isBusy.store(false);
#else
        asyncManager.workerThread = std::thread([this, def, wear, stock, colorMode]() {
            bool ok = CardTextureCache::instance().loadStagedDeckByDef(
                asyncManager.stagingDeck, def, wear, stock,
                CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH,
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(p);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                },
                colorMode
            );
            if (ok && !asyncManager.cancelRequested.load()) {
                asyncManager.stagingDeckReady = true;
            }
            asyncManager.isBusy.store(false);
        });
#endif
    }

    void commitPresetToSettings(const std::string& presetId, bool perGameScope, const std::string& gameId, const std::string& resolvedThemeOption = "") {
        auto& mgr = SettingsManager::instance();
        const auto* preset = mgr.findPreset(presetId);
        if (!preset) return;
        if (preset->hidden) {
            // Game-private bundled stage preset: overlay transiently on effectiveSettings_
            // without overwriting the user's saved global defaultPresetId.
            activeStagePresetId = presetId;
            activeStagePresetGameId = activeGameId();
            return;
        }
        activeStagePresetId.clear();
        activeStagePresetGameId.clear();
        if (perGameScope && !gameId.empty()) {
            mgr.setGamePreset(gameId, presetId);
            mgr.setGameProfile(gameId, GameSceneProfile{});
        } else {
            SettingsManager::applyProfileToSettings(preset->profile, mgr.settings());
            mgr.settings().defaultPresetId = presetId;
            if (!resolvedThemeOption.empty()) {
                mgr.settings().tableThemeOption = resolvedThemeOption;
                if (!mgr.settings().tableThemeSlug.empty()) {
                    mgr.settings().tableThemeOptions[mgr.settings().tableThemeSlug] = resolvedThemeOption;
                }
            }
            if (!mgr.settings().postFxId.empty() && !mgr.settings().postFxOption.empty()) {
                mgr.settings().postFxOptions[mgr.settings().postFxId] = mgr.settings().postFxOption;
            }
        }
        mgr.save();
    }

    void rollbackPresetPreviewState() {
        if (asyncManager.presetHasThemeBake) {
            auto& bg = ProceduralBackgroundSystem::instance();
            bg.setTableTint(asyncManager.presetPrevTint);
            bg.setThemeOption(asyncManager.presetPrevOption);
            bg.clearCustomEatsTheme();
        }
        CardTextureCache::instance().setLowPolySeed(asyncManager.presetPrevLowPolySeed);
    }

    void startAsyncPreset(const std::string& presetId, bool perGameScope, const std::string& gameId,
                          const std::string& stageLabel = "", bool isSeriesStage = false) {
        auto& mgr = SettingsManager::instance();
        const auto* preset = mgr.findPreset(presetId);
        if (!preset) return;

        AppSettings targetSettings = mgr.settings();
        SettingsManager::applyProfileToSettings(preset->profile, targetSettings);

        auto& cache = CardTextureCache::instance();
        auto& bg = ProceduralBackgroundSystem::instance();

        // Normalize deck def & legacy id
        const auto& decks = cache.availableDecks();
        size_t dIdx = cache.findDeckIndex(targetSettings.deckSlug, targetSettings.deckTheme);
        bool hasDeckDef = (dIdx < decks.size());
        CardTextureCache::DeckDef deckDef{};
        if (hasDeckDef) {
            deckDef = decks[dIdx];
            targetSettings.deckTheme = deckDef.legacyId;
        }

        // Resolve table theme def & default option
        size_t tIdx = bg.findThemeIndex(targetSettings.tableThemeSlug, targetSettings.tableTheme);
        const auto* tDefPtr = bg.getThemeDef(tIdx);
        TableThemeDef themeDef = tDefPtr
            ? *tDefPtr
            : TableThemeDef{targetSettings.tableThemeSlug, SolitaireBoard::themeName(targetSettings.tableTheme), "", targetSettings.tableTheme, false};
        if (!themeDef.options.empty() && targetSettings.tableThemeOption.empty()) {
            auto it = mgr.settings().tableThemeOptions.find(themeDef.id);
            targetSettings.tableThemeOption = (it != mgr.settings().tableThemeOptions.end())
                ? it->second
                : themeDef.options[0].id;
        }

        const std::string targetDeckId = hasDeckDef ? deckDef.id : targetSettings.deckSlug;
        const bool deckUsesSeed = cache.deckSupportsSeed(targetDeckId, targetSettings.deckTheme);
        const bool backUsesSeed = cache.cardBackSupportsSeed(targetSettings.cardBackId);
        const bool deckSeedChanged = deckUsesSeed && (targetSettings.lowPolySeed != cache.loadedLowPolySeed());
        const bool backSeedChanged = backUsesSeed && (targetSettings.lowPolySeed != cache.lowPolySeed());
        const bool deckChanged = deckSeedChanged || ((!targetDeckId.empty())
            ? (targetDeckId != cache.currentDeckId())
            : (targetSettings.deckTheme != cache.currentDeckTheme()));
        const bool wearChanged = (targetSettings.cardWear != cache.cardWearLevel());
        const bool stockChanged = (targetSettings.cardStock != cache.cardStock());
        const bool colorModeChanged = (targetSettings.cardColorMode != cache.cardColorMode());
        const bool cardBackChanged = (targetSettings.cardBackId != cache.currentCardBackId());
        cache.setCardStyle(targetSettings.cardStyleId, targetSettings.cardStyleOption);

        const bool themeChanged = !targetSettings.tableThemeSlug.empty()
            ? (targetSettings.tableThemeSlug != board.tableThemeSlug())
            : (targetSettings.tableTheme != board.tableTheme() || !board.tableThemeSlug().empty());
        const bool tintChanged = (targetSettings.tableTint != bg.tableTint());
        const bool optionChanged = (targetSettings.tableThemeOption != bg.themeOption());
        const bool needThemeBake = (themeChanged || tintChanged || optionChanged) && !themeDef.filePath.empty();

        std::string webDeckId;
        bool needDeckLoad = deckChanged;
#if defined(__EMSCRIPTEN__)
        if (needDeckLoad && hasDeckDef) {
            const bool isProceduralBuiltin = (deckDef.legacyId == DeckThemeId::SolEngineClassic ||
                                              deckDef.legacyId == DeckThemeId::SolPolyWhite ||
                                              deckDef.legacyId == DeckThemeId::SolPolyDark ||
                                              deckDef.legacyId == DeckThemeId::ScoundrelLowPoly ||
                                              deckDef.legacyId == DeckThemeId::MemoryLowPoly ||
                                              deckDef.legacyId == DeckThemeId::SolPolyClassic ||
                                              deckDef.legacyId == DeckThemeId::SolPolyMobile ||
                                              deckDef.legacyId == DeckThemeId::LowPolyWar ||
                                              deckDef.legacyId == DeckThemeId::SolPolyJumbo);
            if (deckDef.filePath.empty() && !isProceduralBuiltin) {
                webDeckId = deckDef.id;
                needDeckLoad = false;
            }
        }
#endif
        const bool needConditioning = (!deckChanged && (wearChanged || stockChanged || colorModeChanged));
        const bool needDeckWork = (needDeckLoad || needConditioning);

        if (!needThemeBake && !needDeckWork) {
            asyncManager.stopWorker();
            asyncManager.resetState();
            if (deckSeedChanged || backSeedChanged) {
                cache.setLowPolySeed(targetSettings.lowPolySeed);
            }
            cache.setCustomCardBackConfig(targetSettings.customCardBack);
            cache.setAnimateCardBacks(targetSettings.animateCardBacks);
            cache.setAnimateCardStyles(targetSettings.animateCardStyles);
            if (cardBackChanged) {
                cache.setActiveCardBack(targetSettings.cardBackId);
            }
            if (themeChanged || tintChanged || optionChanged) {
                bg.clearCustomEatsTheme();
                bg.setTableTint(targetSettings.tableTint);
                bg.setThemeOption(targetSettings.tableThemeOption);
                board.setTableTheme(targetSettings.tableTheme);
                board.setTableThemeSlug(targetSettings.tableThemeSlug);
                board.setTableThemeOption(targetSettings.tableThemeOption);
                foley.setSurfaceMaterialFromTheme(targetSettings.tableThemeSlug);
            }
            commitPresetToSettings(presetId, perGameScope, gameId, targetSettings.tableThemeOption);
            applyEffectiveSettings(false);
#if defined(__EMSCRIPTEN__)
            if (!webDeckId.empty()) {
                EM_ASM({
                    if (window.loadDeckByName) {
                        window.loadDeckByName(UTF8ToString($0));
                    }
                }, webDeckId.c_str());
            }
#endif
            if (settingsDialog.isOpen()) {
                settingsDialog.syncFromSavedSettings();
            }
            foley.triggerSound(FoleySound::Shuffle, 0.85f);
            return;
        }

        asyncManager.stopWorker();
        asyncManager.resetState();

        // Snapshot live state for clean cancellation rollback
        asyncManager.presetPrevTheme = board.tableTheme();
        asyncManager.presetPrevThemeSlug = board.tableThemeSlug();
        asyncManager.presetPrevTint = bg.tableTint();
        asyncManager.presetPrevOption = bg.themeOption();
        asyncManager.presetPrevLowPolySeed = cache.lowPolySeed();

        asyncManager.presetId = presetId;
        asyncManager.presetName = preset->name;
        asyncManager.presetPerGameScope = perGameScope;
        asyncManager.presetGameId = gameId;
        asyncManager.presetTargetSettings = targetSettings;
        asyncManager.presetHasThemeBake = needThemeBake;
        asyncManager.presetHasDeckWork = needDeckWork;
        asyncManager.presetWebDeckId = webDeckId;
        asyncManager.targetTheme = (themeDef.legacyId != TableThemeId::Count) ? themeDef.legacyId : TableThemeId::PaintedWood;
        asyncManager.targetThemeSlug = themeDef.id;

        if (needThemeBake) {
            bg.setTableTint(targetSettings.tableTint);
            bg.setThemeOption(targetSettings.tableThemeOption);
        }
        if (deckSeedChanged || backSeedChanged) {
            cache.setLowPolySeed(targetSettings.lowPolySeed);
        }
        if (needConditioning) {
            asyncManager.stagingDeck = CardTextureCache::StagingDeck{};
            asyncManager.stagingDeck.hasNewBase = false;
            asyncManager.stagingDeck.theme = cache.currentDeckTheme();
            asyncManager.stagingDeck.deckId = cache.currentDeckId();
            asyncManager.stagingDeck.cardW = cache.cardWidth();
            asyncManager.stagingDeck.cardH = cache.cardHeight();
        }

        asyncManager.opType = AsyncOp::PresetLoad;
        const bool showStageLoading = isSeriesStage || !stageLabel.empty();
        const std::string displayTarget = !stageLabel.empty() ? stageLabel : preset->name;
        asyncManager.dialogTitle = showStageLoading ? "LOADING STAGE" : "APPLYING PRESET";
        asyncManager.dialogInitialStatus = showStageLoading
            ? ("Loading stage: " + displayTarget + "...")
            : ("Loading preset: " + preset->name + "...");
        asyncManager.dialogCancellable = true;
        asyncManager.silent = false;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.0;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = asyncManager.dialogInitialStatus;
        }

        const float curW = static_cast<float>(width);
        const float curH = static_cast<float>(height);
        const CardWearLevel wear = targetSettings.cardWear;
        const CardStock stock = targetSettings.cardStock;
        const CardColorMode colorMode = targetSettings.cardColorMode;
        const DeckThemeId deckTheme = targetSettings.deckTheme;

        auto runPresetWork = [this, themeDef, curW, curH, needThemeBake, needDeckLoad, needConditioning, hasDeckDef, deckDef, deckTheme, wear, stock, colorMode]() {
            const float themeEnd = (needThemeBake && (needDeckLoad || needConditioning)) ? 0.40f : 1.0f;
            const float deckStart = needThemeBake ? themeEnd : 0.0f;

            if (needThemeBake) {
                bool ok = ProceduralBackgroundSystem::instance().prebakeThemeDef(
                    themeDef, curW, curH,
                    eatsbits::ui::LightSource2D{curW * 0.5f, -200.0f, 1.0f},
                    [this, themeEnd](float p, const std::string& msg) -> bool {
                        asyncManager.progress.store(p * themeEnd);
                        {
                            std::lock_guard<std::mutex> lock(asyncManager.mutex);
                            asyncManager.statusText = msg;
                        }
                        return !asyncManager.cancelRequested.load();
                    }
                );
                if (!ok || asyncManager.cancelRequested.load()) {
                    asyncManager.isBusy.store(false);
                    return;
                }
                asyncManager.themeReady = true;
            }

            if (needDeckLoad) {
                auto deckProgress = [this, deckStart](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(deckStart + p * (1.0f - deckStart));
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                };
                bool ok = hasDeckDef
                    ? CardTextureCache::instance().loadStagedDeckByDef(
                          asyncManager.stagingDeck, deckDef, wear, stock,
                          CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH, deckProgress, colorMode)
                    : CardTextureCache::instance().loadStagedDeckTheme(
                          asyncManager.stagingDeck, deckTheme, wear, stock,
                          CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH, deckProgress, colorMode);
                if (!ok || asyncManager.cancelRequested.load()) {
                    asyncManager.isBusy.store(false);
                    return;
                }
                asyncManager.stagingDeckReady = true;
            } else if (needConditioning) {
                bool ok = CardTextureCache::instance().bakeStagedConditioning(
                    asyncManager.stagingDeck, wear, stock,
                    [this, deckStart](float p, const std::string& msg) -> bool {
                        asyncManager.progress.store(deckStart + p * (1.0f - deckStart));
                        {
                            std::lock_guard<std::mutex> lock(asyncManager.mutex);
                            asyncManager.statusText = msg;
                        }
                        return !asyncManager.cancelRequested.load();
                    },
                    colorMode
                );
                if (!ok || asyncManager.cancelRequested.load()) {
                    asyncManager.isBusy.store(false);
                    return;
                }
                asyncManager.stagingDeckReady = true;
            }

            if (!asyncManager.cancelRequested.load()) {
                asyncManager.presetReady = true;
            }
            asyncManager.isBusy.store(false);
        };

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        runPresetWork();
#else
        asyncManager.workerThread = std::thread(std::move(runPresetWork));
#endif
    }

    bool runStagedEatsDrop(
        const std::string& filePath,
        CardWearLevel wear,
        CardStock stock,
        int cardW,
        int cardH,
        const CardTextureCache::ProgressCallback& progressCb
    ) {
        if (cardW < CardTextureCache::kDefaultCardW || cardH < CardTextureCache::kDefaultCardH) {
            cardW = CardTextureCache::kDefaultCardW;
            cardH = CardTextureCache::kDefaultCardH;
        }

        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) return false;

        std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        file.close();

        // Try unified .eats v2 package loader first
        EatsLoadResult pkgRes;
        if (EatsPackageLoader::loadSource(content, filePath, pkgRes, &foley) && pkgRes.hasAnyAsset()) {
            if (!pkgRes.deckIds.empty()) {
                const auto& decks = CardTextureCache::instance().availableDecks();
                const std::string& targetDeckId = pkgRes.deckIds.front();
                for (const auto& d : decks) {
                    if (d.id == targetDeckId) {
                        if (!d.blobBase64.empty()) {
                            std::vector<uint8_t> deckBytes = eatsbits::ui::base64Decode(d.blobBase64);
                            if (!deckBytes.empty()) {
                                asyncManager.stagingDeck.deckId = targetDeckId;
                                if (d.cornerRadius >= 0.0f) asyncManager.stagingDeck.cornerRadius = d.cornerRadius;
                                if (CardTextureCache::instance().loadStagedMemoryDeck(
                                        asyncManager.stagingDeck, deckBytes.data(), deckBytes.size(),
                                        d.format.empty() ? "evecz" : d.format, DeckThemeId::Custom,
                                        filePath, wear, stock, cardW, cardH, progressCb)) {
                                    asyncManager.stagingDeckReady = true;
                                }
                            }
                        } else if (CardTextureCache::instance().loadStagedFileDeck(
                                       asyncManager.stagingDeck, filePath, wear, stock, cardW, cardH, progressCb)) {
                            asyncManager.stagingDeckReady = true;
                        }
                        break;
                    }
                }
            }
            asyncManager.pendingEatsResult = std::move(pkgRes);
            asyncManager.pendingEatsReady = true;
            if (progressCb) progressCb(1.0f, "Loaded .eats package.");
            return true;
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

        // Check if this Eatscript file is a procedural audio soundpack
        if (scriptPart.find("audio.") != std::string::npos ||
            scriptPart.find("define_sound") != std::string::npos ||
            scriptPart.find("define_sequence") != std::string::npos) {
            if (progressCb) progressCb(0.25f, "Configuring procedural audio synthesis...");
            if (foley.loadFromEatsScript(scriptPart)) {
                asyncManager.customAudioReady = true;
                if (progressCb) progressCb(1.0f, "Custom audio soundpack activated.");
                return true;
            }
        }

        eatsbits::eatscript::Evaluator evaluator;
        bool bgConfigured = false;
        bool setDeckCalled = false;
        std::vector<uint8_t> capturedDeckBytes;
        std::string capturedFormat = "svgz";
        int capturedTargetW = cardW;
        int capturedTargetH = cardH;
        DeckThemeId capturedDeckTheme = DeckThemeId::Custom;
        float capturedCornerRadius = -1.0f;

        auto setThemeFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                              const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
            if (kwargs.find("corner_radius") != kwargs.end()) {
                capturedCornerRadius = kwargs.at("corner_radius").asFloat(24.0f);
            } else if (args.size() > 1 && args[1].isDict() && args[1].hasKey("corner_radius")) {
                capturedCornerRadius = args[1].get("corner_radius").asFloat(24.0f);
            } else if (!args.empty() && args[0].isDict() && args[0].hasKey("corner_radius")) {
                capturedCornerRadius = args[0].get("corner_radius").asFloat(24.0f);
            }
            return eatsbits::eatscript::Value(true);
        };

        auto setCornerRadiusFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                                     const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
            float r = 24.0f;
            if (!args.empty() && args[0].isNumber()) {
                r = args[0].asFloat(24.0f);
            } else if (kwargs.find("radius") != kwargs.end()) {
                r = kwargs.at("radius").asFloat(24.0f);
            }
            capturedCornerRadius = r;
            return eatsbits::eatscript::Value(true);
        };

        auto setBgFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                           const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
            if (progressCb && !progressCb(0.05f, "Decoding custom table background...")) {
                return eatsbits::eatscript::Value(false);
            }
            std::string rawStr;
            if (!args.empty() && args[0].isString()) {
                rawStr = args[0].asString();
            } else if (kwargs.find("blob") != kwargs.end()) {
                rawStr = kwargs.at("blob").asString();
            }

            std::vector<uint8_t> bgBytes;
            if (rawStr.rfind("data:", 0) == 0) {
                auto parsed = eatsbits::ui::parseDataUri(rawStr);
                if (parsed && !parsed->data.empty()) {
                    bgBytes = std::move(parsed->data);
                }
            }
            if (bgBytes.empty() && !rawStr.empty()) {
                bgBytes = eatsbits::ui::base64Decode(rawStr);
                if (bgBytes.empty()) {
                    bgBytes.assign(rawStr.begin(), rawStr.end());
                }
            }
            if (bgBytes.empty() && !blobPart.empty()) {
                bgBytes.assign(blobPart.begin(), blobPart.end());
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

            float uvScale = getOptFloat("uv_scale", 2.0f);
            float normalStrength = getOptFloat("normal_strength", 1.35f);
            float specularIntensity = getOptFloat("specular_intensity", 0.65f);
            float ambientLevel = getOptFloat("ambient_level", 0.22f);
            float diffuseLevel = getOptFloat("diffuse_level", 0.88f);
            float tintR = getOptFloat("tint_r", 1.0f);
            float tintG = getOptFloat("tint_g", 1.0f);
            float tintB = getOptFloat("tint_b", 1.0f);

            if (optsDict && optsDict->hasKey("tint")) {
                auto tintVal = optsDict->get("tint");
                if (tintVal.isList() && tintVal.asList().size() >= 3) {
                    const auto& tl = tintVal.asList();
                    tintR = tl[0].asFloat(tintR);
                    tintG = tl[1].asFloat(tintG);
                    tintB = tl[2].asFloat(tintB);
                }
            }

            if (!bgBytes.empty() &&
                ProceduralBackgroundSystem::instance().loadCustomThemeFromMemory(
                    bgBytes.data(), bgBytes.size(),
                    uvScale, normalStrength, specularIntensity,
                    ambientLevel, diffuseLevel, tintR, tintG, tintB)) {
                bgConfigured = true;
                return eatsbits::eatscript::Value(true);
            }
            return eatsbits::eatscript::Value(false);
        };

        auto setDeckFn = [&](const std::vector<eatsbits::eatscript::Value>& args,
                             const std::map<std::string, eatsbits::eatscript::Value>& kwargs) -> eatsbits::eatscript::Value {
            std::string rawStr;
            if (!args.empty() && args[0].isString()) {
                rawStr = args[0].asString();
            } else if (kwargs.find("blob") != kwargs.end()) {
                rawStr = kwargs.at("blob").asString();
            }

            std::vector<uint8_t> deckBytes;
            std::string format = "svgz";

            if (rawStr.rfind("data:", 0) == 0) {
                auto parsed = eatsbits::ui::parseDataUri(rawStr);
                if (parsed && !parsed->data.empty()) {
                    deckBytes = std::move(parsed->data);
                    if (parsed->mimeType.find("svg") != std::string::npos) format = "svg";
                    else if (parsed->mimeType.find("png") != std::string::npos) format = "png";
                    else if (parsed->mimeType.find("jpeg") != std::string::npos || parsed->mimeType.find("jpg") != std::string::npos) format = "jpg";
                }
            }
            if (deckBytes.empty() && !rawStr.empty()) {
                deckBytes = eatsbits::ui::base64Decode(rawStr);
                if (deckBytes.empty()) {
                    deckBytes.assign(rawStr.begin(), rawStr.end());
                }
            }
            if (deckBytes.empty() && !blobPart.empty()) {
                deckBytes.assign(blobPart.begin(), blobPart.end());
            }

            const eatsbits::eatscript::Value* optsDict = nullptr;
            if (args.size() > 1 && args[1].isDict()) {
                optsDict = &args[1];
            }

            auto getOptString = [&](const std::string& key, const std::string& defVal) {
                if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asString();
                if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asString();
                return defVal;
            };
            auto getOptInt = [&](const std::string& key, int defVal) {
                if (kwargs.find(key) != kwargs.end()) return kwargs.at(key).asInt(defVal);
                if (optsDict && optsDict->hasKey(key)) return optsDict->get(key).asInt(defVal);
                return defVal;
            };

            format = getOptString("format", format);
            int targetW = getOptInt("card_w", cardW);
            int targetH = getOptInt("card_h", cardH);

            if (kwargs.find("corner_radius") != kwargs.end()) {
                capturedCornerRadius = kwargs.at("corner_radius").asFloat(24.0f);
            } else if (optsDict && optsDict->hasKey("corner_radius")) {
                capturedCornerRadius = optsDict->get("corner_radius").asFloat(24.0f);
            }

            std::string themeId = getOptString("theme_id", getOptString("theme", ""));
            DeckThemeId deckTheme = DeckThemeId::Custom;
            if (themeId == "baroque_cell_shaded" || themeId == "imperial_baroque" ||
                filePath.find("baroque_cell_shaded") != std::string::npos || filePath.find("imperial_baroque") != std::string::npos) {
                deckTheme = DeckThemeId::BaroqueCellShaded;
            } else if (themeId == "shader_stained_glass" || filePath.find("shader_stained_glass") != std::string::npos) {
                deckTheme = DeckThemeId::StainedGlass;
            } else if (themeId == "shader_holo_synthwave" || filePath.find("shader_holo_synthwave") != std::string::npos) {
                deckTheme = DeckThemeId::PolychromeCrt;
            } else if (themeId == "shader_watercolor_sketch" || filePath.find("shader_watercolor_sketch") != std::string::npos) {
                deckTheme = DeckThemeId::WatercolorSketch;
            } else if (themeId == "baroque_noir" || themeId == "baroque_relief" || themeId == "baroque_arches" || themeId == "baroque" ||
                filePath.find("baroque_noir") != std::string::npos || filePath.find("baroque") != std::string::npos) {
                deckTheme = DeckThemeId::BaroqueNoir;
            } else if (themeId == "baroque_light" || themeId == "baroque_alabaster" ||
                       filePath.find("baroque_light") != std::string::npos || filePath.find("baroque_alabaster") != std::string::npos) {
                deckTheme = DeckThemeId::BaroqueLight;
            } else if (themeId == "baroque_dark" || filePath.find("baroque_dark") != std::string::npos) {
                deckTheme = DeckThemeId::BaroqueDark;
            } else if (themeId == "solengine" || themeId == "solenshade") {
                deckTheme = DeckThemeId::SolEngineClassic;
            } else if (themeId == "classic") {
                deckTheme = DeckThemeId::ClassicVector;
            } else if (themeId == "steampunk") {
                deckTheme = DeckThemeId::SteampunkAi;
            } else if (themeId == "anime") {
                deckTheme = DeckThemeId::Anime;
            } else if (themeId == "cyberpunk") {
                deckTheme = DeckThemeId::Cyberpunk;
            }

            if (!deckBytes.empty()) {
                setDeckCalled = true;
                capturedDeckBytes = std::move(deckBytes);
                capturedFormat = format;
                capturedTargetW = targetW;
                capturedTargetH = targetH;
                capturedDeckTheme = deckTheme;
                return eatsbits::eatscript::Value(true);
            }
            return eatsbits::eatscript::Value(false);
        };

        evaluator.setVariable("sol", eatsbits::eatscript::Value(std::map<std::string, eatsbits::eatscript::Value>{}));
        evaluator.registerMemberFunction("sol", "create_theme", setThemeFn);
        evaluator.registerMemberFunction("sol", "set_theme", setThemeFn);
        evaluator.registerMemberFunction("sol", "set_background", setBgFn);
        evaluator.registerMemberFunction("sol", "set_deck", setDeckFn);
        evaluator.registerMemberFunction("sol", "set_corner_radius", setCornerRadiusFn);

        evaluator.registerFunction("create_theme", setThemeFn);
        evaluator.registerFunction("set_theme", setThemeFn);
        evaluator.registerFunction("set_background", setBgFn);
        evaluator.registerFunction("set_deck", setDeckFn);
        evaluator.registerFunction("set_corner_radius", setCornerRadiusFn);

        evaluator.evaluateSource(scriptPart);

        bool deckConfigured = false;
        if (setDeckCalled && !capturedDeckBytes.empty()) {
            asyncManager.stagingDeck.deckId = "custom";
            asyncManager.stagingDeck.customFilePath = filePath;
            asyncManager.stagingDeck.cornerRadius = capturedCornerRadius;
            if (CardTextureCache::instance().loadStagedMemoryDeck(
                    asyncManager.stagingDeck,
                    capturedDeckBytes.data(),
                    capturedDeckBytes.size(),
                    capturedFormat,
                    DeckThemeId::Custom,
                    filePath,
                    wear,
                    stock,
                    capturedTargetW,
                    capturedTargetH,
                    progressCb)) {
                deckConfigured = true;
                asyncManager.stagingDeckReady = true;
            }
        } else {
            asyncManager.stagingDeck.deckId = "custom";
            if (CardTextureCache::instance().loadStagedFileDeck(
                    asyncManager.stagingDeck, filePath, wear, stock, cardW, cardH, progressCb)) {
                if (capturedCornerRadius >= 0.0f && asyncManager.stagingDeck.cornerRadius < 0.0f) {
                    asyncManager.stagingDeck.cornerRadius = capturedCornerRadius;
                }
                deckConfigured = true;
                asyncManager.stagingDeckReady = true;
            } else if (!bgConfigured) {
                if (scriptPart.find("audio.") != std::string::npos ||
                    scriptPart.find("define_sound") != std::string::npos ||
                    scriptPart.find("define_sequence") != std::string::npos) {
                    if (foley.loadFromEatsScript(scriptPart)) {
                        foley.triggerSound(FoleySound::Shuffle, 0.85f);
                        return true;
                    }
                }
                if (progressCb && !progressCb(0.30f, "Synthesizing custom table material...")) {
                    return false;
                }
                if (ProceduralBackgroundSystem::instance().loadCustomEatsTheme(filePath)) {
                    bgConfigured = true;
                }
            }
        }

        asyncManager.customBgReady = bgConfigured;
        return (deckConfigured || bgConfigured) && !asyncManager.cancelRequested.load();
    }

    bool runStagedFileDrop(
        const std::string& filePath,
        CardWearLevel wear,
        CardStock stock,
        const CardTextureCache::ProgressCallback& progressCb
    ) {
        int cardW = CardTextureCache::kDefaultCardW;
        int cardH = CardTextureCache::kDefaultCardH;

        std::string ext;
        size_t dot = filePath.rfind('.');
        if (dot != std::string::npos) {
            ext = filePath.substr(dot);
            for (char& c : ext) c = static_cast<char>(std::tolower(c));
        }

        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".svg") {
            asyncManager.stagingDeck.deckId = "custom";
            bool ok = CardTextureCache::instance().loadStagedFileDeck(
                asyncManager.stagingDeck, filePath, wear, stock, cardW, cardH, progressCb
            );
            if (ok && !asyncManager.cancelRequested.load()) {
                asyncManager.stagingDeckReady = true;
                return true;
            }
            if (ext != ".svg" && ProceduralBackgroundSystem::instance().loadCustomEatsTheme(filePath)) {
                asyncManager.customBgReady = true;
                return true;
            }
            return false;
        }

        return runStagedEatsDrop(filePath, wear, stock, cardW, cardH, progressCb);
    }

    void startAsyncFileDrop(const std::string& filePath) {
        if (filePath.empty()) return;

        asyncManager.stopWorker();

        CardWearLevel wear = CardTextureCache::instance().cardWearLevel();
        CardStock stock = CardTextureCache::instance().cardStock();

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.0f);
        asyncManager.stagingDeckReady = false;
        asyncManager.customBgReady = false;
        asyncManager.opType = AsyncOp::FileDrop;
        asyncManager.dialogTitle = "LOADING CUSTOM CONTENT";
        asyncManager.dialogInitialStatus = "Inspecting package & synthesizing assets...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.05; // Fast 50ms response for dropped files
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = "Inspecting dropped file package...";
        }

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        runStagedFileDrop(
            filePath, wear, stock,
            [this](float p, const std::string& msg) -> bool {
                asyncManager.progress.store(p);
                {
                    std::lock_guard<std::mutex> lock(asyncManager.mutex);
                    asyncManager.statusText = msg;
                }
                return !asyncManager.cancelRequested.load();
            }
        );
        asyncManager.isBusy.store(false);
#else
        asyncManager.workerThread = std::thread([this, filePath, wear, stock]() {
            runStagedFileDrop(
                filePath, wear, stock,
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(p);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                }
            );
            asyncManager.isBusy.store(false);
        });
#endif
    }

    static void mergeEatsResult(EatsLoadResult& dst, const EatsLoadResult& src) {
        auto appendVec = [](std::vector<std::string>& out, const std::vector<std::string>& in) {
            out.insert(out.end(), in.begin(), in.end());
        };
        if (src.ok) dst.ok = true;
        appendVec(dst.gameIds, src.gameIds);
        appendVec(dst.seriesIds, src.seriesIds);
        appendVec(dst.themeIds, src.themeIds);
        appendVec(dst.deckIds, src.deckIds);
        appendVec(dst.ambienceIds, src.ambienceIds);
        appendVec(dst.soundPackIds, src.soundPackIds);
        appendVec(dst.postFxIds, src.postFxIds);
        appendVec(dst.presetIds, src.presetIds);
        appendVec(dst.musicTrackIds, src.musicTrackIds);
        appendVec(dst.musicPlaylistIds, src.musicPlaylistIds);
    }

    static std::string formatEatsSummary(const EatsLoadResult& res,
                                         bool hasDeckFallback,
                                         bool hasBgFallback,
                                         bool hasAudioFallback,
                                         const std::string& sourceLabel) {
        std::vector<std::string> parts;
        auto addPart = [&](size_t count, const char* singular, const char* plural) {
            if (count == 0) return;
            parts.push_back(std::to_string(count) + " " + (count == 1 ? singular : plural));
        };
        addPart(res.deckIds.size() + (res.deckIds.empty() && hasDeckFallback ? 1u : 0u), "Deck", "Decks");
        addPart(res.themeIds.size() + (res.themeIds.empty() && hasBgFallback ? 1u : 0u), "Theme", "Themes");
        addPart(res.gameIds.size(), "Game", "Games");
        addPart(res.seriesIds.size(), "Series", "Series");
        addPart(res.ambienceIds.size(), "Ambience", "Ambiences");
        addPart(res.soundPackIds.size() + (res.soundPackIds.empty() && hasAudioFallback ? 1u : 0u), "Sound Pack", "Sound Packs");
        addPart(res.postFxIds.size(), "Post-FX", "Post-FX");
        addPart(res.presetIds.size(), "Preset", "Presets");
        addPart(res.musicTrackIds.size() + res.musicPlaylistIds.size(), "Music", "Music");

        std::string prefix = sourceLabel.empty() ? "Loaded .eats" : ("Loaded " + sourceLabel);
        if (parts.empty()) return prefix;
        std::ostringstream ss;
        ss << prefix << ": ";
        for (size_t i = 0; i < parts.size(); ++i) {
            if (i > 0) ss << ", ";
            ss << parts[i];
        }
        return ss.str();
    }

    bool ingestEatsSourceBatch(
        const std::vector<GistFetchedFile>& files,
        CardWearLevel wear,
        CardStock stock,
        const CardTextureCache::ProgressCallback& progressCb
    ) {
        if (files.empty()) return false;
        const int cardW = CardTextureCache::kDefaultCardW;
        const int cardH = CardTextureCache::kDefaultCardH;
        EatsLoadResult merged;
        bool anyLoaded = false;

        for (size_t idx = 0; idx < files.size(); ++idx) {
            if (asyncManager.cancelRequested.load()) return false;
            const auto& f = files[idx];
            const float baseP = static_cast<float>(idx) / static_cast<float>(files.size());
            if (progressCb) {
                progressCb(baseP, "Loading " + f.filename + "...");
            }

            EatsLoadResult pkgRes;
            if (!EatsPackageLoader::loadSource(f.content, f.filename, pkgRes, &foley) || !pkgRes.hasAnyAsset()) {
                std::cerr << "[SolEngine Gist] EatsPackageLoader failed on " << f.filename
                          << " (" << f.content.size() << " bytes): " << pkgRes.error << "\n";
                if (asyncManager.gistError.empty()) {
                    asyncManager.gistError = f.filename + ": " +
                        (pkgRes.error.empty() ? ("no assets (" + std::to_string(f.content.size()) + "B)") : pkgRes.error);
                }
            } else {
                if (!pkgRes.deckIds.empty() && !asyncManager.stagingDeckReady) {
                    const auto& decks = CardTextureCache::instance().availableDecks();
                    const std::string& targetDeckId = pkgRes.deckIds.front();
                    for (const auto& d : decks) {
                        if (d.id == targetDeckId && !d.blobBase64.empty()) {
                            std::vector<uint8_t> deckBytes = eatsbits::ui::base64Decode(d.blobBase64);
                            if (!deckBytes.empty()) {
                                asyncManager.stagingDeck.deckId = targetDeckId;
                                if (d.cornerRadius >= 0.0f) asyncManager.stagingDeck.cornerRadius = d.cornerRadius;
                                if (CardTextureCache::instance().loadStagedMemoryDeck(
                                        asyncManager.stagingDeck, deckBytes.data(), deckBytes.size(),
                                        d.format.empty() ? "evecz" : d.format, DeckThemeId::Custom,
                                        f.filename, wear, stock, cardW, cardH, progressCb)) {
                                    asyncManager.stagingDeckReady = true;
                                }
                            }
                            break;
                        }
                    }
                }
                mergeEatsResult(merged, pkgRes);
                anyLoaded = true;
                continue;
            }

            // Fallback: write to a temporary file and run legacy .eats drop pipeline
            namespace fs = std::filesystem;
            std::error_code ec;
            fs::path tmpDir = fs::temp_directory_path(ec) / "solengine_gist";
            fs::create_directories(tmpDir, ec);
            std::string safeName = f.filename;
            for (char& ch : safeName) {
                if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"') ch = '_';
            }
            if (safeName.empty()) safeName = "gist_item.eats";
            fs::path tmpFile = tmpDir / safeName;
            {
                std::ofstream ofs(tmpFile, std::ios::binary);
                ofs.write(f.content.data(), static_cast<std::streamsize>(f.content.size()));
            }
            if (runStagedFileDrop(tmpFile.string(), wear, stock, progressCb)) {
                anyLoaded = true;
            }
        }

        if (merged.hasAnyAsset()) {
            asyncManager.pendingEatsResult = std::move(merged);
            asyncManager.pendingEatsReady = true;
        }
        return anyLoaded && !asyncManager.cancelRequested.load();
    }

    void startAsyncFileBatch(const std::vector<std::string>& filePaths,
                             const std::string& sourceLabel,
                             const std::string& submittedInput = "") {
        if (filePaths.empty()) return;
        asyncManager.stopWorker();

        CardWearLevel wear = CardTextureCache::instance().cardWearLevel();
        CardStock stock = CardTextureCache::instance().cardStock();

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.0f);
        asyncManager.stagingDeckReady = false;
        asyncManager.customBgReady = false;
        asyncManager.customAudioReady = false;
        asyncManager.pendingEatsReady = false;
        asyncManager.pendingEatsResult = EatsLoadResult{};
        asyncManager.gistSourceLabel = sourceLabel;
        asyncManager.gistSubmittedInput = submittedInput;
        asyncManager.gistError.clear();
        asyncManager.opType = AsyncOp::FileDrop;
        asyncManager.dialogTitle = "IMPORTING GIST CONTENT";
        asyncManager.dialogInitialStatus = "Loading .eats files...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.05;
        asyncManager.isBusy.store(true);

        auto runBatch = [this, filePaths, wear, stock]() {
            std::vector<GistFetchedFile> loadedFiles;
            loadedFiles.reserve(filePaths.size());
            for (const auto& path : filePaths) {
                std::ifstream ifs(path, std::ios::binary);
                if (!ifs.is_open()) continue;
                std::ostringstream ss;
                ss << ifs.rdbuf();
                size_t slash = path.find_last_of("/\\");
                std::string name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
                loadedFiles.push_back(GistFetchedFile{std::move(name), ss.str()});
            }
            if (loadedFiles.empty()) {
                asyncManager.gistError = "Could not read downloaded .eats files.";
                return;
            }
            bool ok = ingestEatsSourceBatch(
                loadedFiles, wear, stock,
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(p);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                }
            );
            if (!ok && asyncManager.gistError.empty()) {
                asyncManager.gistError = "No valid .eats assets found in Gist.";
            }
        };

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        runBatch();
        asyncManager.isBusy.store(false);
#else
        asyncManager.workerThread = std::thread([this, runBatch]() {
            runBatch();
            asyncManager.isBusy.store(false);
        });
#endif
    }

    void startAsyncGistImport(const std::string& rawInput) {
        if (rawInput.empty()) return;
        {
            std::string gid, directUrl;
            if (GistLoader::classifyInput(rawInput, gid, directUrl) && !gid.empty()) {
                lastLoadedGistId_ = gid;
            }
        }
#if defined(__EMSCRIPTEN__)
        asyncManager.gistSubmittedInput = rawInput;
        if (!GistLoader::dispatchWebFetch(rawInput)) {
            gistImportDialog.setError("Web Gist loader is unavailable.");
        }
#else
        asyncManager.stopWorker();

        CardWearLevel wear = CardTextureCache::instance().cardWearLevel();
        CardStock stock = CardTextureCache::instance().cardStock();

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.05f);
        asyncManager.stagingDeckReady = false;
        asyncManager.customBgReady = false;
        asyncManager.customAudioReady = false;
        asyncManager.pendingEatsReady = false;
        asyncManager.pendingEatsResult = EatsLoadResult{};
        asyncManager.gistSourceLabel.clear();
        asyncManager.gistSubmittedInput = rawInput;
        asyncManager.gistError.clear();
        asyncManager.opType = AsyncOp::FileDrop;
        asyncManager.dialogTitle = "IMPORTING GITHUB GIST";
        asyncManager.dialogInitialStatus = "Contacting GitHub...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.05;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = "Fetching from GitHub...";
        }

        asyncManager.workerThread = std::thread([this, rawInput, wear, stock]() {
            GistFetchResult fetched = GistLoader::fetchSync(rawInput);
            if (!fetched.ok) {
                asyncManager.gistError = fetched.error;
                asyncManager.isBusy.store(false);
                return;
            }
            if (!fetched.error.empty()) {
                asyncManager.gistError = fetched.error;
            }
            asyncManager.gistSourceLabel = fetched.sourceLabel;
            bool ok = ingestEatsSourceBatch(
                fetched.files, wear, stock,
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(0.25f + p * 0.75f);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                }
            );
            if (!ok && asyncManager.gistError.empty()) {
                asyncManager.gistError = "No valid .eats assets found in " + fetched.sourceLabel + ".";
            }
            asyncManager.isBusy.store(false);
        });
#endif
    }

    void startAsyncSolvableDeal(const SolitaireGameDef& def, uint32_t startSeed = 0, bool silent = false) {
        asyncManager.stopWorker();
        asyncManager.resetState();

        if (startSeed == 0) {
            startSeed = generateRandomSeed();
            if (board.layoutSeed() == 0u && def.id == activeGameId() && board.hasLayoutFamilies()) {
                startSeed = findFilteredSeedForBoard(startSeed, false);
            }
        }

        const uint32_t lockedLayoutSeed = (def.id == activeGameId()) ? board.layoutSeed() : 0u;
        const std::string lockedFamily = (lockedLayoutSeed == 0u && def.id == activeGameId())
            ? board.lockedLayoutFamily()
            : std::string{};
        std::vector<std::string> disabledFamilies;
        if (lockedLayoutSeed == 0u && lockedFamily.empty() && !def.id.empty()) {
            const auto& dlfMap = SettingsManager::instance().settings().disabledLayoutFamilies;
            auto dlfIt = dlfMap.find(def.id);
            if (dlfIt != dlfMap.end()) {
                disabledFamilies = dlfIt->second;
            }
        }

        if (!def.supportsSolver) {
            if (lockedLayoutSeed == 0u && (!lockedFamily.empty() || !disabledFamilies.empty()) && def.id == activeGameId() && board.hasLayoutFamilies()) {
                startSeed = findFilteredSeedForBoard(startSeed, false);
            }
            if (victoryGather.active || pendingGatherDeal || (screensaverActive && board.isVictory())) {
                pendingGatherSeed = startSeed;
                pendingGatherSeedReady = true;
                return;
            }
            applyNewDealWithAnimation(startSeed, def, silent);
            return;
        }

        asyncManager.cancelRequested.store(false);
        asyncManager.progress.store(0.0f);
        asyncManager.solvableSeedReady = false;
        asyncManager.solvableSeed = startSeed;
        asyncManager.solvableDef = def;
        asyncManager.opType = AsyncOp::SolvableDeal;
        asyncManager.silent = silent;
        // Ultra-low-win-rate games (e.g. Accordion): pick instantly from curated verified demo_seeds (0ms wait)
        if (def.preferCuratedSolvable && !def.demoSeeds.empty()) {
            size_t idx = static_cast<size_t>(startSeed) % def.demoSeeds.size();
            if (def.demoSeeds.size() > 1 && def.demoSeeds[idx] == board.seed()) {
                idx = (idx + 1) % def.demoSeeds.size();
            }
            asyncManager.solvableSeed = def.demoSeeds[idx];
            asyncManager.solvableSeedReady = true;
            asyncManager.isBusy.store(false);
            return;
        }

        asyncManager.dialogTitle = "SEEKING SOLVABLE DEAL";
        asyncManager.dialogInitialStatus = "Searching for guaranteed winnable seed...";
        asyncManager.dialogCancellable = true;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.04;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = "Analyzing deal #" + std::to_string(startSeed) + " (1/80)...";
        }

#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
        const uint32_t prevBoardSeed = board.seed();
        const float vpW = board.viewportWidth();
        const float vpH = board.viewportHeight();
        const float sTop = board.safeTop();
        const float sRight = board.safeRight();
        const float sBot = board.safeBottom();
        const float sLeft = board.safeLeft();
        asyncManager.workerThread = std::thread([this, def, startSeed, prevBoardSeed, vpW, vpH, sTop, sRight, sBot, sLeft, lockedLayoutSeed, lockedFamily, disabledFamilies]() {
            SolitaireSolver solver;
            uint32_t currentSeed = startSeed;
            const uint32_t maxAttempts = 150;
            uint32_t attempts = 0;
            uint32_t filterSkips = 0;
            bool found = false;

            SolitaireBoard testBoard;
            testBoard.setSolverSimulation(true);
            testBoard.setLayoutSeed(lockedLayoutSeed);
            testBoard.setSafeAreaInsets(sTop, sRight, sBot, sLeft);
            testBoard.computeLayout(vpW, vpH);

            while (attempts < maxAttempts && !asyncManager.cancelRequested.load()) {
                testBoard.newDeal(currentSeed, def);
                if (lockedLayoutSeed == 0u && (!lockedFamily.empty() || !disabledFamilies.empty()) && testBoard.hasLayoutFamilies() && filterSkips < 512u) {
                    const std::string fam = testBoard.layoutFamilyForSeed(currentSeed);
                    const bool rejected = !lockedFamily.empty()
                        ? (fam != lockedFamily)
                        : (!fam.empty() && std::find(disabledFamilies.begin(), disabledFamilies.end(), fam) != disabledFamilies.end());
                    if (rejected) {
                        ++filterSkips;
                        currentSeed = (currentSeed * 1664525u + 1013904223u) & 0x7FFFFFFFu;
                        if (currentSeed == 0) currentSeed = 2026u;
                        continue;
                    }
                }
                ++attempts;
                {
                    std::lock_guard<std::mutex> lock(asyncManager.mutex);
                    asyncManager.statusText = "Testing deal #" + std::to_string(currentSeed) + " (" + std::to_string(attempts) + "/" + std::to_string(maxAttempts) + ")...";
                }
                asyncManager.progress.store(static_cast<float>(attempts) / static_cast<float>(maxAttempts));

                SolveResult res = solver.solve(testBoard, 25000, 350.0f, &asyncManager.cancelRequested);
                if (res.solved) {
                    found = true;
                    asyncManager.solvableSeed = currentSeed;
                    asyncManager.solvableSeedReady = true;
                    break;
                }

                currentSeed = (currentSeed * 1664525u + 1013904223u) & 0x7FFFFFFFu;
                if (currentSeed == 0) currentSeed = 2026u;
            }

            if (!found && !asyncManager.cancelRequested.load()) {
                uint32_t fallbackSeed = startSeed;
                if (!def.demoSeeds.empty()) {
                    size_t idx = static_cast<size_t>(startSeed) % def.demoSeeds.size();
                    if (def.demoSeeds.size() > 1 && def.demoSeeds[idx] == prevBoardSeed) {
                        idx = (idx + 1) % def.demoSeeds.size();
                    }
                    fallbackSeed = def.demoSeeds[idx];
                } else if (def.demoSeed != 0) {
                    fallbackSeed = def.demoSeed;
                }
                asyncManager.solvableSeed = fallbackSeed;
                asyncManager.solvableSeedReady = true;
            }
            asyncManager.isBusy.store(false);
        });
#else
        uint32_t fallbackSeed = startSeed;
        if (!def.demoSeeds.empty()) {
            size_t idx = static_cast<size_t>(startSeed) % def.demoSeeds.size();
            if (def.demoSeeds.size() > 1 && def.demoSeeds[idx] == board.seed()) {
                idx = (idx + 1) % def.demoSeeds.size();
            }
            fallbackSeed = def.demoSeeds[idx];
        } else if (def.demoSeed != 0) {
            fallbackSeed = def.demoSeed;
        }
        asyncManager.solvableSeed = fallbackSeed;
        asyncManager.solvableSeedReady = true;
        asyncManager.isBusy.store(false);
#endif
    }

    void enterScreensaverMode() {
        menuOpen = false;
        playMenuOpen = false;
        toolbarConfigOpen = false;
        layoutFilterOpen = false;
        helpOpen = false;
        draggedPile = -1;
        draggedCardIdx = -1;
        isGesturing = false;
        pressedToolbarBtn = BtnNone;
        holdTriggered = false;
        autoCascadeActive = false;
        autoPlayController.stop();
        screensaverActive = true;
        if (!asyncManager.isBusy.load()) {
            startAsyncSolvableDeal(board.activeGameDef(), 0, true);
        }
        foley.triggerSound(FoleySound::Flip, 0.75f);
    }

    void syncBoardLayoutFilterStats(bool refreshCard = false) {
        const std::string gid = activeGameId();
        if (board.hasLayoutFamilies()) {
            const auto& fams = board.layoutFamilies();
            const auto& sm = SettingsManager::instance();
            const int32_t enabled = sm.enabledLayoutFamilyCount(gid, fams);
            const bool active = sm.isLayoutFilterActive(gid, fams);
            board.setLayoutFilterStats(active, enabled, static_cast<int32_t>(fams.size()));
        } else {
            board.setLayoutFilterStats(false, 0, 0);
            layoutFilterOpen = false;
        }
        if (refreshCard && board.hasScriptCardAction()) {
            board.invokeCardAction("__refresh");
        }
    }

    uint32_t findFilteredSeedForBoard(uint32_t startSeed, bool avoidCurrent = false) const {
        uint32_t cand = (startSeed != 0u) ? startSeed : generateRandomSeed();
        const std::string gid = activeGameId();
        if (!board.hasLayoutFamilies()) return cand;
        const auto& fams = board.layoutFamilies();
        const auto& sm = SettingsManager::instance();
        const std::string lockedFam = board.lockedLayoutFamily();
        const bool famLocked = !lockedFam.empty();
        const bool filterActive = famLocked || sm.isLayoutFilterActive(gid, fams);
        const uint32_t curLseed = board.effectiveLayoutSeed();
        if (!filterActive && (!avoidCurrent || cand != curLseed)) return cand;

        std::vector<std::string> enabledFams;
        if (famLocked) {
            enabledFams.push_back(lockedFam);
        } else {
            enabledFams.reserve(fams.size());
            for (const auto& f : fams) {
                if (sm.isLayoutFamilyEnabled(gid, f)) {
                    enabledFams.push_back(f);
                }
            }
        }
        if (enabledFams.empty()) return cand;

        // Pick a target family uniformly from the enabled pool so rare families
        // (e.g. 4% Spiral vs 20% Clockwork) appear at equal 1/K frequency.
        const std::string curFam = board.layoutFamilyForSeed(curLseed);
        size_t pickIdx = static_cast<size_t>(generateRandomSeed()) % enabledFams.size();
        if (enabledFams.size() >= 2u && enabledFams[pickIdx] == curFam) {
            pickIdx = static_cast<size_t>(generateRandomSeed()) % enabledFams.size();
        }
        const std::string targetFam = enabledFams[pickIdx];

        for (uint32_t attempt = 0; attempt < 1024u; ++attempt) {
            if (!avoidCurrent || cand != curLseed) {
                const std::string f = board.layoutFamilyForSeed(cand);
                if (f == targetFam) {
                    return cand;
                }
            }
            cand = (cand * 1664525u + 1013904223u) & 0x7FFFFFFFu;
            if (cand == 0u) cand = 2026u;
        }
        // Fallback: accept any enabled family
        for (uint32_t attempt = 0; attempt < 512u; ++attempt) {
            if (!avoidCurrent || cand != curLseed) {
                const std::string f = board.layoutFamilyForSeed(cand);
                if (famLocked ? (f == lockedFam) : sm.isLayoutFamilyEnabled(gid, f)) {
                    return cand;
                }
            }
            cand = (cand * 1664525u + 1013904223u) & 0x7FFFFFFFu;
            if (cand == 0u) cand = 2026u;
        }
        return cand;
    }

    void dealNewFilteredLayout() {
        autoCascadeActive = false;
        autoPlayController.stop();
        uint32_t newLseed = findFilteredSeedForBoard(generateRandomSeed(), true);
        const bool wasLocked = board.isLayoutLocked();
        if (wasLocked) {
            board.setLayoutSeed(newLseed);
        }
        const auto& def = board.activeGameDef();
        if (SettingsManager::instance().settings().guaranteeSolvable && def.supportsSolver) {
            startAsyncSolvableDeal(def, wasLocked ? generateRandomSeed() : newLseed, false);
        } else {
            uint32_t dealSeed = wasLocked ? generateRandomSeed() : newLseed;
            applyNewDealWithAnimation(dealSeed, def, false);
        }
    }

    void handleCardEngineAction(const std::string& engineAction) {
        if (engineAction == "open_layout_filter") {
            if (board.hasLayoutFamilies()) {
                layoutFilterOpen = !layoutFilterOpen;
                playMenuOpen = false;
                toolbarConfigOpen = false;
                autoPlayFxMenuOpen = false;
                copyMovesMenuOpen = false;
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
            }
        } else if (engineAction == "new_layout") {
            dealNewFilteredLayout();
        } else if (engineAction == "sandbox:save_layout") {
            if (board.isSandbox()) {
                const bool templateOnly = window &&
                    (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                     glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
                std::string savePath;
                if (promptSaveCardLayoutPath("free_table_layout", savePath)) {
                    const std::string stemName = std::filesystem::path(savePath).stem().string();
                    const std::string cleanName =
                        (stemName.size() > 10 && stemName.substr(stemName.size() - 10) == ".sollayout")
                            ? stemName.substr(0, stemName.size() - 10)
                            : stemName;
                    CardLayoutDoc doc = board.exportCardLayout(cleanName, !templateOnly);
                    std::string err;
                    if (saveCardLayoutToFile(doc, savePath, &err)) {
                        scriptToastText = (templateOnly ? "Saved template: " : "Saved layout: ") +
                                          std::filesystem::path(savePath).filename().string();
                        scriptToastDuration = 3.2f;
                        scriptToastRemaining = 3.2f;
                        foley.triggerSound(FoleySound::Snap, 0.85f);
                    } else {
                        scriptToastText = "Save failed: " + err;
                        scriptToastDuration = 3.5f;
                        scriptToastRemaining = 3.5f;
                    }
                }
            }
        } else if (engineAction == "sandbox:load_file") {
            if (board.isSandbox()) {
                std::string openPath;
                if (promptOpenCardLayoutPath(openPath)) {
                    CardLayoutDoc doc{};
                    std::string err;
                    if (loadCardLayoutFromFile(openPath, doc, &err)) {
                        sandboxSelectedPiles.clear();
                        if (board.sandboxLoadCardLayout(doc, generateRandomSeed())) {
                            SessionManager::instance().saveSession(board);
                            const std::string label = !doc.name.empty()
                                ? doc.name
                                : std::filesystem::path(openPath).filename().string();
                            scriptToastText = "Loaded layout: " + label;
                            scriptToastDuration = 3.0f;
                            scriptToastRemaining = 3.0f;
                            foley.triggerSound(FoleySound::Deal, 0.88f);
                        }
                    } else {
                        scriptToastText = "Invalid layout file: " + err;
                        scriptToastDuration = 3.6f;
                        scriptToastRemaining = 3.6f;
                    }
                }
            }
        } else if (engineAction == "sandbox:copy_layout") {
            if (board.isSandbox()) {
                const bool templateOnly = window &&
                    (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                     glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
                CardLayoutDoc doc = board.exportCardLayout("", !templateOnly);
                copyTransportTextToClipboard(serializeCardLayoutJson(doc), window);
                scriptToastText = templateOnly
                    ? "Copied card-layout/1 template JSON to clipboard"
                    : "Copied card-layout/1 snapshot JSON to clipboard (Shift+Click for template)";
                scriptToastDuration = 3.2f;
                scriptToastRemaining = 3.2f;
                foley.triggerSound(FoleySound::WoodClick, 0.80f);
            }
        } else if (engineAction == "sandbox:paste_layout") {
            if (board.isSandbox()) {
                const std::string clip = readTextFromClipboard(window);
                CardLayoutDoc doc{};
                std::string err;
                if (parseCardLayoutJson(clip, doc, &err)) {
                    sandboxSelectedPiles.clear();
                    if (board.sandboxLoadCardLayout(doc, generateRandomSeed())) {
                        SessionManager::instance().saveSession(board);
                        scriptToastText = "Loaded layout from clipboard: " +
                                          (!doc.name.empty() ? doc.name : std::string("Custom Layout"));
                        scriptToastDuration = 3.0f;
                        scriptToastRemaining = 3.0f;
                        foley.triggerSound(FoleySound::Deal, 0.88f);
                    }
                } else {
                    scriptToastText = "Clipboard is not valid card-layout/1 JSON: " + err;
                    scriptToastDuration = 3.6f;
                    scriptToastRemaining = 3.6f;
                }
            }
        } else if (engineAction == "sandbox:load_layout") {
            if (board.isSandbox()) {
                sandboxLayoutPickerMode = true;
                gameBrowserDialog.open("");
                scriptToastText = "Select any game to load its layout onto Free Table";
                scriptToastDuration = 3.2f;
                scriptToastRemaining = 3.2f;
                foley.triggerSound(FoleySound::WoodClick, 0.78f);
            }
        } else if (engineAction == "sandbox:add_deck") {
            if (board.isSandbox()) {
                int pIdx = board.sandboxSpawnDeck(false);
                if (pIdx >= 0) {
                    sandboxSelectedPiles = { pIdx };
                    SessionManager::instance().saveSession(board);
                    foley.triggerSound(FoleySound::Deal, 0.85f);
                }
            }
        } else if (engineAction == "sandbox:add_jokers") {
            if (board.isSandbox()) {
                int pIdx = board.sandboxSpawnDeck(true);
                if (pIdx >= 0) {
                    sandboxSelectedPiles = { pIdx };
                    SessionManager::instance().saveSession(board);
                    foley.triggerSound(FoleySound::Deal, 0.78f);
                }
            }
        } else if (engineAction == "sandbox:gather_all") {
            if (board.isSandbox() && board.sandboxGatherAll(false)) {
                sandboxSelectedPiles.clear();
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Snap, 0.85f);
            }
        } else if (engineAction == "sandbox:shuffle_all") {
            if (board.isSandbox() && board.sandboxGatherAll(true)) {
                sandboxSelectedPiles.clear();
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Shuffle, 0.90f);
            }
        } else if (engineAction == "sandbox:reset") {
            if (board.isSandbox()) {
                sandboxSelectedPiles.clear();
                board.newDeal(board.seed(), board.activeGameDef());
                board.computeLayout(static_cast<float>(width), static_cast<float>(height), true);
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Deal, 0.85f);
            }
        }
    }

    void sanitizeSandboxSelection() {
        if (!board.isSandbox()) {
            sandboxSelectedPiles.clear();
            return;
        }
        const int n = static_cast<int>(board.piles().size());
        sandboxSelectedPiles.erase(
            std::remove_if(sandboxSelectedPiles.begin(), sandboxSelectedPiles.end(),
                           [&](int idx) { return idx < 0 || idx >= n || board.piles()[static_cast<size_t>(idx)].cards.empty(); }),
            sandboxSelectedPiles.end());
    }

    void executeSandboxPillAction(const char* actionId, const std::vector<int>& targets) {
        if (!board.isSandbox() || targets.empty() || !actionId) return;
        const std::string act(actionId);
        if (act == "flip") {
            if (board.sandboxFlipPiles(targets)) {
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Flip, 0.82f);
            }
        } else if (act == "shuffle") {
            if (board.sandboxShufflePiles(targets)) {
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Shuffle, 0.88f);
            }
        } else if (act == "fan") {
            if (board.sandboxCycleFan(targets)) {
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Deal, 0.72f);
            }
        } else if (act == "gather") {
            int merged = board.sandboxGatherPiles(targets);
            if (merged >= 0) {
                sandboxSelectedPiles = { merged };
                sandboxShapeBarOpen = false;
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Snap, 0.85f);
            }
        } else if (act == "shape_toggle") {
            sandboxShapeBarOpen = !sandboxShapeBarOpen;
            foley.triggerSound(FoleySound::WoodClick, 0.65f);
        } else if (act.rfind("shape:", 0) == 0) {
            SolitaireBoard::SandboxShape sh = SolitaireBoard::SandboxShape::Line;
            if (act == "shape:arc") sh = SolitaireBoard::SandboxShape::Arc;
            else if (act == "shape:circle") sh = SolitaireBoard::SandboxShape::Circle;
            else if (act == "shape:triangle") sh = SolitaireBoard::SandboxShape::Triangle;
            else if (act == "shape:grid") sh = SolitaireBoard::SandboxShape::Grid;
            else if (act == "shape:scatter") sh = SolitaireBoard::SandboxShape::Scatter;
            auto arranged = board.sandboxArrangeShape(targets, sh);
            if (!arranged.empty()) {
                sandboxSelectedPiles = std::move(arranged);
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Deal, 0.85f);
            }
        }
        sanitizeSandboxSelection();
    }

    void ensureGameBundleLoaded(const SolitaireGameDef& def) {
        const std::string key = !def.filePath.empty() ? def.filePath : def.id;
        if (key.empty() || loadedGameBundles.count(key) > 0) return;
        loadedGameBundles[key] = true;
        EatsLoadResult pkgRes{};
        if (!def.scriptSource.empty()) {
            EatsPackageLoader::loadSource(def.scriptSource, def.filePath, pkgRes, &foley);
        } else if (!def.filePath.empty()) {
            EatsPackageLoader::loadFile(def.filePath, pkgRes, &foley);
        }
    }

    void processPendingEngineRequests() {
        auto reqs = board.takePendingEngineRequests();
        if (reqs.empty()) return;

        for (const auto& req : reqs) {
            if (req.action == "toast") {
                scriptToastText = req.targetId;
                scriptToastDuration = std::clamp(req.durationSec, 0.5f, 10.0f);
                scriptToastRemaining = scriptToastDuration;
            } else if (req.action == "play_sound") {
                std::string s = req.targetId;
                for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (s == "streak" || s == "powerup" || s == "combo" || s == "game.streak") {
                    static constexpr int kMajorSemitones[] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24 };
                    const int idx = std::clamp(static_cast<int>(std::round(req.param)) - 1, 0, 14);
                    const float pitchScale = std::pow(2.0f, static_cast<float>(kMajorSemitones[idx]) / 12.0f);
                    const float intensity = std::clamp(0.68f + static_cast<float>(idx) * 0.02f, 0.68f, 0.90f);
                    foley.triggerSound(SoundHandles::GameStreak, intensity, 0.0f, pitchScale);
                } else {
                    const float pitch = (req.param > 0.0f) ? std::max(0.25f, req.param) : 1.0f;
                    if (!foley.triggerSoundById(s, 0.80f, 0.0f, pitch)) {
                        foley.triggerSound(SoundHandles::CardSnap, 0.80f);
                    }
                }
            } else if (req.action == "define_sfx") {
                if (!req.targetId.empty() && !req.sfxJson.empty()) {
                    foley.registerSfxrPreset(req.targetId, eatsfxr::fromKeyValueString(req.sfxJson));
                }
            } else if (req.action == "register_sound") {
                if (!req.targetId.empty()) {
                    SoundSpec spec{};
                    if (!req.fxTo.empty()) {
                        spec.backend = SoundBackendType::Alias;
                        spec.aliasTargetId = req.fxTo;
                    } else if (!req.sfxJson.empty()) {
                        spec.backend = SoundBackendType::EatSfxr;
                        spec.sfxrParams = eatsfxr::fromKeyValueString(req.sfxJson);
                    }
                    foley.setGameSoundSpec(req.targetId, spec, req.label, req.fxElement, SoundCategory::GameCustom);
                }
            } else if (req.action == "play_sfx") {
                float pan = 0.0f;
                const auto& piles = board.piles();
                if (req.fxZone >= 0 && static_cast<size_t>(req.fxZone) < piles.size() && width > 1u) {
                    const float cx = piles[static_cast<size_t>(req.fxZone)].x + board.cardWidth() * 0.5f;
                    pan = std::clamp((cx / static_cast<float>(width)) * 2.0f - 1.0f, -0.85f, 0.85f);
                }
                foley.triggerSfxr(req.targetId, req.fxParam2, pan, req.param);
            } else if (req.action == "spawn_fx") {
                auto resolveRect = [&](int32_t zoneIdx, const std::string& label, float& ox, float& oy, float& ow, float& oh) -> bool {
                    const auto& piles = board.piles();
                    if (zoneIdx >= 0 && static_cast<size_t>(zoneIdx) < piles.size()) {
                        ox = piles[static_cast<size_t>(zoneIdx)].x;
                        oy = piles[static_cast<size_t>(zoneIdx)].y;
                        ow = board.cardWidth();
                        oh = board.cardHeight();
                        return true;
                    }
                    if ((label == "stat_card" || label.rfind("stat_card:", 0) == 0) && s_statHudHit.hasLastCard) {
                        ox = s_statHudHit.lastCardX;
                        oy = s_statHudHit.lastCardY;
                        ow = s_statHudHit.lastCardW;
                        oh = s_statHudHit.lastCardH;
                        return true;
                    }
                    return false;
                };
                auto parseHexColor = [](const std::string& hex, float& cr, float& cg, float& cb) {
                    if (hex.size() == 7 && hex[0] == '#') {
                        const unsigned int v = static_cast<unsigned int>(std::strtoul(hex.c_str() + 1, nullptr, 16));
                        cr = static_cast<float>((v >> 16) & 0xFFu) / 255.0f;
                        cg = static_cast<float>((v >> 8) & 0xFFu) / 255.0f;
                        cb = static_cast<float>(v & 0xFFu) / 255.0f;
                    }
                };
                float tx = 0.0f, ty = 0.0f, tw = 0.0f, th = 0.0f;
                if (resolveRect(req.fxZone, req.label, tx, ty, tw, th)) {
                    float cr = 1.0f, cg = 0.28f, cb = 0.24f;
                    parseHexColor(req.fxColor, cr, cg, cb);
                    const uint32_t lpSeed = SettingsManager::instance().settings().lowPolySeed;
                    if (req.targetId == "slash") {
                        magicParticles.spawnSlash(tx, ty, tw, th, cr, cg, cb,
                                                  req.durationSec > 0.01f ? req.durationSec : 0.42f);
                    } else if (req.targetId == "rise") {
                        const std::string elem = req.fxElement.empty() ? "hearts" : req.fxElement;
                        magicParticles.spawnRisingElements(elem, tx, ty, tw, th, req.fxCount, lpSeed,
                                                           req.durationSec > 0.01f ? req.durationSec : 0.95f);
                    } else if (req.targetId == "fly_element") {
                        float dx = tx, dy = ty, dw = tw, dh = th;
                        if (resolveRect(req.fxToZone, req.fxTo, dx, dy, dw, dh)) {
                            const std::string elem = req.fxElement.empty() ? "weapon" : req.fxElement;
                            const float startSz = std::clamp(std::min(tw, th) * 0.52f, 24.0f, 64.0f);
                            const float endSz = std::clamp(std::min(dw, dh) * 0.18f, 10.0f, 24.0f);
                            magicParticles.spawnFlyingElement(elem,
                                                              tx + tw * 0.5f, ty + th * 0.5f,
                                                              dx + dw * 0.5f, dy + dh * 0.5f,
                                                              startSz, endSz, lpSeed,
                                                              req.durationSec > 0.01f ? req.durationSec : 0.52f);
                        }
                    } else if (req.targetId == "burst") {
                        magicParticles.spawnZoneBurst(tx, ty, tw, th, cr, cg, cb);
                    }
                }
            } else if (req.action == "apply_preset") {
                if (!req.targetId.empty()) {
                    dynamicLightPosActive = false;
                    dynamicSceneDarknessActive = false;
                    ensureGameBundleLoaded(board.activeGameDef());
                    const bool inSeries = !board.activeGameDef().seriesId.empty();
                    startAsyncPreset(req.targetId, false, activeGameId(), req.label, inSeries);
                }
            } else if (req.action == "set_light_pos") {
                if (!dynamicLightPosActive) {
                    lightPosXRamp.reset(lightController.getBaseXRatio());
                    lightPosYRamp.reset(lightController.getBaseYRatio());
                    lightHeightRamp.reset(lightController.getBaseElevation());
                    dynamicLightPosActive = true;
                }
                lightPosXRamp.rampTo(req.param, req.durationSec);
                lightPosYRamp.rampTo(req.fxParam2, req.durationSec);
                lightHeightRamp.rampTo(static_cast<float>(req.fxCount), req.durationSec);
            } else if (req.action == "set_scene_darkness") {
                if (!dynamicSceneDarknessActive) {
                    sceneDarknessRamp.reset(effectiveSettings_.sceneDarkness);
                    dynamicSceneDarknessActive = true;
                }
                sceneDarknessRamp.rampTo(req.param, req.durationSec);
            } else if (req.action == "set_accent_lights") {
                lightController.setCustomAccentRig(req.accentLights);
            } else if (req.action == "clear_accent_lights") {
                lightController.clearCustomAccentRig();
            } else if (req.action == "set_light_motion") {
                lightController.setKeyMotion(req.keyMotion);
            } else if (req.action == "set_light_modulation") {
                lightController.setKeyModulation(req.keyModulation);
            } else if (req.action == "set_gobo_speed") {
                goboSpeedRamp.rampTo(req.param, req.durationSec);
            } else if (req.action == "set_gobo_biome") {
                goboBiomeRamp.rampTo(req.param, req.durationSec);
            } else if (req.action == "set_gobo_tunnel") {
                goboTunnelRamp.rampTo(req.param, req.durationSec);
            } else if (req.action == "set_ambience_tempo") {
                ambienceTempoRamp.rampTo(req.param, req.durationSec);
                if (!ambienceTempoRamp.active) {
                    foley.setAmbienceRateScale(ambienceTempoRamp.value);
                }
            } else if (req.action == "set_ambience_layer") {
                int idx = req.fxZone;
                if (idx < 0 && !req.targetId.empty()) {
                    idx = foley.findAmbienceLayerIndex(req.targetId);
                }
                if (idx >= 0 && idx < static_cast<int>(AudioFoleyEngine::kMaxAmbienceLayers)) {
                    auto& r = ambienceLayerRamps[static_cast<size_t>(idx)];
                    if (!r.active) {
                        r.value = foley.getAmbienceLayerGain(static_cast<size_t>(idx));
                    }
                    r.rampTo(req.param, req.durationSec);
                    if (!r.active) {
                        foley.setAmbienceLayerGain(static_cast<size_t>(idx), r.value);
                    }
                }
            } else if (req.action == "next_room") {
                const SolitaireGameDef def = board.activeGameDef();
                const std::string ns = CampaignStore::resolveNamespace(def.seriesId, def.id);
                CampaignStore::instance().snapshotRunForRoom(ns);
                if (req.seed == 0u && SettingsManager::instance().settings().guaranteeSolvable && def.supportsSolver) {
                    startAsyncSolvableDeal(def, 0, false);
                } else {
                    const uint32_t nextSeed = (req.seed != 0u) ? req.seed : generateRandomSeed();
                    applyNewDealWithAnimation(nextSeed, def, false);
                }
                break; // Room transition replaces current board
            } else if (req.action == "new_run") {
                const SolitaireGameDef def = board.activeGameDef();
                const std::string ns = CampaignStore::resolveNamespace(def.seriesId, def.id);
                CampaignStore::instance().clearRun(ns);
                CampaignStore::instance().snapshotRunForRoom(ns);
                if (req.seed == 0u && SettingsManager::instance().settings().guaranteeSolvable && def.supportsSolver) {
                    startAsyncSolvableDeal(def, 0, false);
                } else {
                    const uint32_t nextSeed = (req.seed != 0u) ? req.seed : generateRandomSeed();
                    applyNewDealWithAnimation(nextSeed, def, false);
                }
                break;
            } else if (req.action == "switch_game") {
                const auto* targetDef = GameRegistry::instance().findById(req.targetId);
                if (targetDef) {
                    const std::string ns = CampaignStore::resolveNamespace(targetDef->seriesId, targetDef->id);
                    CampaignStore::instance().snapshotRunForRoom(ns);
                    if (req.seed == 0u && SettingsManager::instance().settings().guaranteeSolvable && targetDef->supportsSolver) {
                        startAsyncSolvableDeal(*targetDef, 0, false);
                    } else {
                        const uint32_t nextSeed = (req.seed != 0u) ? req.seed : generateRandomSeed();
                        applyNewDealWithAnimation(nextSeed, *targetDef, false);
                    }
                    break;
                }
            }
        }
    }

    void applyNewDealWithAnimation(uint32_t seed, const SolitaireGameDef& def, bool silent) {
        autoCascadeActive = false;
        autoPlayController.stop();
        ensureGameBundleLoaded(def);
        board.newDeal(seed, def);
        syncBoardLayoutFilterStats(true);
        board.computeLayout(static_cast<float>(width), static_cast<float>(height));
        board.triggerDealAnimation();
        if (!screensaverActive) {
            recordCurrentDealToSeedHistory();
            SettingsManager::instance().settings().lastSeed = seed;
            SettingsManager::instance().settings().variant = def.nativeVariant;
            SettingsManager::instance().settings().lastGameId = def.id;
            SettingsManager::instance().save();
            applyEffectiveSettings(true);
            SessionManager::instance().clearSession();
        }
        if (loadingDialog.isOpen()) {
            loadingDialog.close();
            foley.triggerSound(FoleySound::Shuffle, 0.90f);
        } else if (!silent) {
            foley.triggerSound(FoleySound::Deal, 0.85f);
        }
        if (screensaverActive) {
            autoPlayController.startScreensaver(board);
            syncAutoPlayProfile();
        }
    }

    void beginVictoryGather(bool silent = false) {
        if (victoryGather.active) return;

        float ox = 0.0f;
        float oy = 0.0f;
        board.dealOrigin(ox, oy);
        const float cw = board.cardWidth();
        const float ch = board.cardHeight();

        victoryGather.cards.clear();
        std::vector<VictoryAirborneCard> airborne;
        airborne.reserve(64);
        evaluateActiveVictoryAirborne(board, static_cast<float>(width), static_cast<float>(height), airborne, &victoryScript);

        for (const auto& vac : airborne) {
            VictoryGatherCard gc{};
            gc.card = vac.card;
            gc.startX = vac.xf.cx;
            gc.startY = vac.xf.cy;
            gc.startZ = vac.xf.cz;
            gc.startYaw = vac.xf.yaw;
            gc.startPitch = vac.xf.pitch;
            gc.startRoll = vac.xf.roll;
            gc.startW = vac.xf.baseW;
            gc.startH = vac.xf.baseH;
            victoryGather.cards.push_back(gc);
        }

        for (const auto& p : board.piles()) {
            for (size_t cIdx = 0; cIdx < p.cards.size(); ++cIdx) {
                if (shouldHideVictoryPileCard(board, p, cIdx, &victoryScript)) continue;
                const Card& c = p.cards[cIdx];
                VictoryGatherCard gc{};
                gc.card = c;
                gc.startX = c.x + cw * 0.5f;
                gc.startY = c.y + ch * 0.5f;
                gc.startZ = c.elevation;
                gc.startYaw = 0.0f;
                gc.startPitch = 0.0f;
                gc.startRoll = c.angle;
                gc.startW = cw;
                gc.startH = ch;
                victoryGather.cards.push_back(gc);
            }
        }

        if (victoryGather.cards.empty()) {
            return;
        }

        const float step = std::min(0.005f, 0.16f / static_cast<float>(victoryGather.cards.size()));
        for (size_t i = 0; i < victoryGather.cards.size(); ++i) {
            victoryGather.cards[i].delaySec = static_cast<float>(i) * step;
        }

        victoryGather.targetX = ox;
        victoryGather.targetY = oy;
        victoryGather.targetW = cw;
        victoryGather.targetH = ch;
        victoryGather.elapsedSec = 0.0f;
        victoryGather.durationSec = 0.58f;
        victoryGather.active = true;
        pendingGatherDeal = true;
        pendingGatherSilent = silent;
        if (!silent) {
            foley.triggerSound(FoleySound::Flip, 0.65f);
        }
    }

    void updateVictoryGather(float dt) {
        if (!victoryGather.active) return;
        victoryGather.elapsedSec += dt;
        const float maxDelay = victoryGather.cards.empty() ? 0.0f : victoryGather.cards.back().delaySec;
        if (victoryGather.elapsedSec >= (victoryGather.durationSec + maxDelay) && pendingGatherSeedReady) {
            victoryGather.active = false;
            victoryGather.cards.clear();
            pendingGatherDeal = false;
            pendingGatherSeedReady = false;
            applyNewDealWithAnimation(pendingGatherSeed, board.activeGameDef(), pendingGatherSilent);
            foley.triggerSound(FoleySound::Shuffle, 0.72f);
        }
    }

    void exitScreensaverMode(bool triggerSound = true) {
        if (!screensaverActive) return;
        screensaverActive = false;
        victoryGather.active = false;
        victoryGather.cards.clear();
        pendingGatherDeal = false;
        pendingGatherSeedReady = false;
        if (asyncManager.isBusy.load() && asyncManager.opType == AsyncOp::SolvableDeal) {
            asyncManager.cancelRequested.store(true);
        }
        autoPlayController.stop();
        if (triggerSound) {
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
        }
    }

    InteractiveContext(SolitaireBoard& b, AudioFoleyEngine& f, uint32_t w, uint32_t h, bool skipSessionRestore = false,
                       const std::string& presetOverride = "")
        : board(b), foley(f), width(w), height(h) {
        SettingsManager::instance().load();
        SettingsManager::instance().loadPresets();
        VictoryAnimRegistry::instance().loadDirectory();
        // Defer texture loading and conditioning to async startup flow to keep cold boot instantaneous
        SettingsManager::instance().applyToGame(board, foley, false);
        lightController.setPreset(SettingsManager::instance().settings().lightingPreset);
        menuAnchor = SettingsManager::instance().settings().menuAnchor;
        menuFlowVertical = SettingsManager::instance().settings().menuFlowVertical;

        GameRegistry::instance().initialize();

        if (!skipSessionRestore && SessionManager::instance().hasSavedSession()) {
            SessionManager::instance().loadSession(board);
        }

        SettingsManager::instance().applyToGame(board, foley, false);
        effectiveSettings_ = SettingsManager::instance().resolveForGame(activeGameId());
        if (!presetOverride.empty()) {
            if (const auto* ovPreset = SettingsManager::instance().findPresetByNameOrId(presetOverride)) {
                SettingsManager::applyProfileToSettings(ovPreset->profile, effectiveSettings_);
                activeStagePresetId = ovPreset->id;
                activeStagePresetGameId = activeGameId();
                std::cout << "[SolEngine] Applied transient CLI preset: " << ovPreset->name
                          << " (" << ovPreset->id << ")\n";
            } else {
                std::cerr << "[SolEngine] Warning: CLI preset not found: '" << presetOverride << "'\n";
            }
        }
        const AppSettings& startupSettings = effectiveSettings_;
        lightController.setPreset(startupSettings.lightingPreset);
        if (startupSettings.tableTint != TableTintPreset::Auto) {
            ProceduralBackgroundSystem::instance().setTableTint(startupSettings.tableTint);
        }
        if (!startupSettings.tableThemeSlug.empty()) {
            size_t idx = ProceduralBackgroundSystem::instance().findThemeIndex(startupSettings.tableThemeSlug, startupSettings.tableTheme);
            const auto* def = ProceduralBackgroundSystem::instance().getThemeDef(idx);
            if (def && !def->id.empty()) {
                board.setTableThemeSlug(def->id);
                if (!startupSettings.tableThemeOption.empty()) {
                    board.setTableThemeOption(startupSettings.tableThemeOption);
                    ProceduralBackgroundSystem::instance().setThemeOption(startupSettings.tableThemeOption);
                }
                foley.setSurfaceMaterialFromTheme(def->id);
            }
        }

        recordCurrentDealToSeedHistory();

        seedDialog.onDealSeed = [this](uint32_t s) {
            autoCascadeActive = false;
            autoPlayController.stop();
            if (!board.activeGameDef().id.empty()) {
                board.newDeal(s, board.activeGameDef());
            } else {
                board.newDeal(s, board.variant());
            }
            syncBoardLayoutFilterStats(true);
            board.computeLayout(static_cast<float>(width), static_cast<float>(height));
            recordCurrentDealToSeedHistory();
            SessionManager::instance().clearSession();
            foley.triggerSound(FoleySound::Shuffle, 0.9f);
        };
        seedDialog.onRollLayoutSeed = [this](uint32_t cand) -> uint32_t {
            return findFilteredSeedForBoard(cand, true);
        };
        seedDialog.onReplayHistory = [this](uint32_t s, const std::string& gameId) {
            autoCascadeActive = false;
            autoPlayController.stop();
            const SolitaireGameDef* targetDef = !gameId.empty()
                ? GameRegistry::instance().findById(gameId)
                : nullptr;
            if (targetDef) {
                board.newDeal(s, *targetDef);
                SettingsManager::instance().settings().variant = targetDef->nativeVariant;
                SettingsManager::instance().settings().lastGameId = targetDef->id;
                SettingsManager::instance().settings().lastSeed = s;
                SettingsManager::instance().save();
                applyEffectiveSettings(true);
            } else if (!board.activeGameDef().id.empty()) {
                board.newDeal(s, board.activeGameDef());
            } else {
                board.newDeal(s, board.variant());
            }
            board.computeLayout(static_cast<float>(width), static_cast<float>(height));
            recordCurrentDealToSeedHistory();
            SessionManager::instance().clearSession();
            foley.triggerSound(FoleySound::Shuffle, 0.9f);
        };
        seedDialog.onLaunchReplay = [this](const ReplayTrack& track, bool guided) {
            launchReplayTrack(track, guided);
        };
        StatsManager::instance().ensureLoaded();
        statsDialog.onReplaySeed = [this](uint32_t s, uint32_t ls, const std::string& gameId) {
            nextDealIsCustomSeed = true;
            board.setLayoutSeed(ls);
            if (seedDialog.onReplayHistory) {
                seedDialog.onReplayHistory(s, gameId);
            }
        };
        gameBrowserDialog.onGameSelected = [this](const SolitaireGameDef& def) {
            if (sandboxLayoutPickerMode && board.isSandbox()) {
                sandboxLayoutPickerMode = false;
                sandboxSelectedPiles.clear();
                const uint32_t s = generateRandomSeed();
                if (board.sandboxLoadGameLayout(def, s)) {
                    SessionManager::instance().saveSession(board);
                    scriptToastText = "Loaded layout: " + def.name;
                    scriptToastDuration = 2.6f;
                    scriptToastRemaining = 2.6f;
                    foley.triggerSound(FoleySound::Deal, 0.85f);
                }
                return;
            }
            sandboxLayoutPickerMode = false;
            autoCascadeActive = false;
            autoPlayController.stop();
            if (SettingsManager::instance().settings().guaranteeSolvable && def.supportsSolver) {
                startAsyncSolvableDeal(def);
            } else {
                uint32_t s = board.seed();
                if (SettingsManager::instance().settings().randomizeOnNewDeal) {
                    s = generateRandomSeed();
                }
                board.newDeal(s, def);
                syncBoardLayoutFilterStats(true);
                board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                recordCurrentDealToSeedHistory();
                SettingsManager::instance().settings().variant = def.nativeVariant;
                SettingsManager::instance().settings().lastGameId = def.id;
                SettingsManager::instance().settings().lastSeed = s;
                if (!def.defaultPresetId.empty() &&
                    SettingsManager::instance().activePresetForGame(def.id).empty() &&
                    SettingsManager::instance().findPreset(def.defaultPresetId)) {
                    SettingsManager::instance().setGamePreset(def.id, def.defaultPresetId);
                }
                SettingsManager::instance().save();
                applyEffectiveSettings(true);
                SessionManager::instance().clearSession();
                foley.triggerSound(FoleySound::Deal, 0.85f);
            }
        };

        gameBrowserDialog.onSolvableSelected = [this](const SolitaireGameDef& def) {
            if (sandboxLayoutPickerMode && board.isSandbox()) {
                sandboxLayoutPickerMode = false;
                sandboxSelectedPiles.clear();
                const uint32_t s = generateRandomSeed();
                if (board.sandboxLoadGameLayout(def, s)) {
                    SessionManager::instance().saveSession(board);
                    scriptToastText = "Loaded layout: " + def.name;
                    scriptToastDuration = 2.6f;
                    scriptToastRemaining = 2.6f;
                    foley.triggerSound(FoleySound::Deal, 0.85f);
                }
                return;
            }
            sandboxLayoutPickerMode = false;
            autoCascadeActive = false;
            autoPlayController.stop();
            startAsyncSolvableDeal(def);
        };

        settingsDialog.onOpenGameBrowser = [this]() {
            sandboxLayoutPickerMode = false;
            std::string curId = board.activeGameDef().id;
            if (curId.empty()) {
                const auto* def = GameRegistry::instance().findByVariant(board.variant());
                if (def) curId = def->id;
            }
            gameBrowserDialog.open(curId);
        };

        settingsDialog.onOpenGistImport = [this]() {
            gistImportDialog.open();
        };

        gistImportDialog.onSubmit = [this](const std::string& input) {
            startAsyncGistImport(input);
        };

        settingsDialog.onSelectFavoriteGame = [this](const std::string& gameId) {
            const auto* def = GameRegistry::instance().findById(gameId);
            if (def && gameBrowserDialog.onGameSelected) {
                gameBrowserDialog.onGameSelected(*def);
            }
        };

        settingsDialog.onSettingsChanged = [this]() {
            hasSessionUrlOverrides_ = false;
            const auto& g = SettingsManager::instance().settings();
            bool variantChanged = (g.variant != board.variant());
            if (variantChanged) {
                board.newDeal(g.lastSeed, g.variant);
                board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                recordCurrentDealToSeedHistory();
                SessionManager::instance().clearSession();
                foley.triggerSound(FoleySound::Deal, 0.85f);
            }
            applyEffectiveSettings(true);
        };

        settingsDialog.onPreviewDeck = [this](const AppSettings& s) {
            syncDeckAndConditioning(s, true);
        };

        settingsDialog.onApplyPreset = [this](const std::string& presetId, bool perGameScope, const std::string& gameId) {
            startAsyncPreset(presetId, perGameScope, gameId);
        };

        settingsDialog.onPreviewVictory = [this](const std::string& victoryAnimId) {
            settingsDialog.close();
            victoryPreview.active = true;
            victoryPreview.elapsedSec = 0.0f;
            victoryPreview.animId = VictoryAnimRegistry::instance().canonicalId(victoryAnimId);
            victoryPreview.reopenSettingsOnExit = true;
            victoryScript.reset();
            victoryAudio.reset();
        };

        SettingRegistry::instance().setApplyCallback([this](SettingSideEffect effect, const std::string&) {
            if (effect == SettingSideEffect::ApplyTextures) {
                applyEffectiveSettings(true);
            } else if (effect == SettingSideEffect::ApplyRuntime) {
                applyEffectiveSettings(false);
                syncAutoPlayProfile();
            } else if (effect == SettingSideEffect::RestartRequired) {
                scriptToastText = "Setting saved (takes effect on restart).";
                scriptToastDuration = 3.0f;
                scriptToastRemaining = 3.0f;
            }
        });

        commandPaletteDialog.setRegistry(&commandRegistry);
        commandRegistry.setDynamicProvider(MoveCommandParser::makeProvider(
            &board,
            [this](bool ok, const std::string& narration) {
                if (ok) {
                    foley.triggerSound(board.isVictory() ? FoleySound::FoundationChime : FoleySound::Deal, 0.82f);
                    board.clearHint();
                } else {
                    foley.triggerSound(FoleySound::WoodClick, 0.55f);
                }
                if (!narration.empty()) {
                    scriptToastText = narration;
                    scriptToastRemaining = 2.6f;
                }
            }
        ));
        commandPaletteDialog.onBeforeOpen = [this]() {
            populateCommandRegistry();
        };
        populateCommandRegistry();
    }

    [[nodiscard]] std::string activeGameId() const {
        if (!board.activeGameDef().id.empty()) return board.activeGameDef().id;
        if (const auto* def = GameRegistry::instance().findByVariant(board.variant())) return def->id;
        return "";
    }

    void populateCommandRegistry() {
        commandRegistry.clear();

        auto wearLabel = []() -> std::string {
            switch (CardTextureCache::instance().cardWearLevel()) {
                case CardWearLevel::Pristine: return "Pristine";
                case CardWearLevel::Natural:  return "Natural";
                case CardWearLevel::Played:   return "Played";
                case CardWearLevel::Vintage:  return "Vintage";
                default:                      return "Pristine";
            }
        };
        auto stockLabel = []() -> std::string {
            switch (CardTextureCache::instance().cardStock()) {
                case CardStock::None:            return "None";
                case CardStock::CasinoLinen:     return "Casino Linen";
                case CardStock::AntiqueLaid:     return "Antique Laid";
                case CardStock::CottonRag:       return "Cotton Rag";
                case CardStock::SmoothParchment: return "Smooth Parchment";
                case CardStock::PlasticGloss:    return "Plastic Gloss";
                case CardStock::GildedFoil:      return "Gilded Foil";
                case CardStock::FrostedGold:     return "Frosted Gold";
                case CardStock::ObsidianPVC:     return "Obsidian PVC";
                default:                         return "None";
            }
        };
        auto cornerLabel = []() -> std::string {
            switch (CardTextureCache::instance().cornerStyle()) {
                case CardCornerStyle::Auto:    return "Auto";
                case CardCornerStyle::Sharp:   return "Sharp";
                case CardCornerStyle::Vintage: return "Vintage";
                case CardCornerStyle::Round:   return "Round";
                default:                       return "Auto";
            }
        };

        // --- PLAY COMMANDS ---
        commandRegistry.registerCommand({
            "play.new_deal", "New Deal", "Deal a fresh hand of the current game",
            "N", "shuffle start hand deal", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnNewDeal); }
        });
        commandRegistry.registerCommand({
            "play.solvable_deal", "New Solvable Deal", "Find and deal a guaranteed winnable seed",
            "Shift+N", "winnable solver guaranteed deal", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnSolvableDeal); }
        });
        commandRegistry.registerCommand({
            "play.restart", "Restart Current Deal", "Reset the current seed back to move 0",
            "R", "replay retry reset seed", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnRestart); }
        });
        commandRegistry.registerCommand({
            "play.seed", "Deal Seed...", "Open Seed Dialog, or type 'seed <number>' to deal immediately",
            "#", "seed number deal specific", CommandCategory::Play, true,
            [this]() { return "#" + std::to_string(board.seed()); },
            [this](const std::string& arg) {
                if (!arg.empty()) {
                    try {
                        unsigned long parsed = std::stoul(arg);
                        uint32_t s = static_cast<uint32_t>(parsed);
                        if (seedDialog.onDealSeed) {
                            seedDialog.onDealSeed(s);
                            return;
                        }
                    } catch (...) {}
                }
                triggerAction(BtnSeedDialog);
            }
        });
        commandRegistry.registerCommand({
            "play.undo", "Undo Move", "Step backward one move",
            "Z", "back revert ctrl+z", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnUndo); }
        });
        commandRegistry.registerCommand({
            "play.redo", "Redo Move", "Re-apply the last undone move",
            "Y", "forward ctrl+y", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnRedo); }
        });
        commandRegistry.registerCommand({
            "play.hint", "Hint", "Highlight the recommended next move",
            "H", "help move clue suggest", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnHint); }
        });
        commandRegistry.registerCommand({
            "game.statistics", "Statistics & Graphs", "View per-game win rates, trends, top records, and match history",
            "F2", "stats analytics graphs charts history records winrate streak", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnStatsDialog); }
        });
        commandRegistry.registerCommand({
            "play.autoplay", "Toggle Auto-Play", "Start or stop automated solver playback",
            "A", "solve bot watch demo", CommandCategory::Play, false,
            [this]() { return autoPlayController.isActive() ? "Active" : "Off"; },
            [this](const std::string&) { triggerAction(BtnAutoPlay); }
        });
        commandRegistry.registerCommand({
            "play.autoplay_pause", "Auto-Play: Pause / Resume", "Pause or resume active Auto-Play",
            "P", "play pause transport", CommandCategory::Play, false, nullptr,
            [this](const std::string&) {
                if (autoPlayController.isActive()) autoPlayController.togglePlayPause();
                else {
                    autoPlayController.start(board);
                    syncAutoPlayProfile();
                }
            }
        });
        commandRegistry.registerCommand({
            "play.autoplay_step_back", "Auto-Play: Step Back", "Step backward one move in Auto-Play",
            "[", "rewind step back", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnStepBack); }
        });
        commandRegistry.registerCommand({
            "play.autoplay_step_fwd", "Auto-Play: Step Forward", "Step forward one move in Auto-Play",
            "]", "advance step forward", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnStepFwd); }
        });
        commandRegistry.registerCommand({
            "play.autoplay_speed", "Auto-Play: Cycle Speed", "Cycle playback speed for Auto-Play",
            "F", "fast slow tempo speed", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnSpeedToggle); }
        });
        commandRegistry.registerCommand({
            "play.guided_mode", "Auto-Play: Toggle Guided Mode", "Toggle interactive guided tutorial mode",
            "", "tutorial learn coach", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { triggerAction(BtnGuidedToggle); }
        });
        commandRegistry.registerCommand({
            "play.screensaver", "Enter Screensaver Mode", "Watch hands play automatically across the table",
            "Shift+A", "attract demo idle ambient", CommandCategory::Play, false, nullptr,
            [this](const std::string&) { enterScreensaverMode(); }
        });

        // --- GAMES COMMANDS ---
        commandRegistry.registerCommand({
            "game.browser", "Open Game Library", "Browse and filter all solitaire variants",
            "G", "catalog variants select game", CommandCategory::Game, false,
            [this]() {
                return !board.activeGameDef().name.empty()
                    ? board.activeGameDef().name
                    : std::string(SolitaireBoard::variantName(board.variant()));
            },
            [this](const std::string&) { triggerAction(BtnVariant); }
        });
        commandRegistry.registerCommand({
            "game.next_favorite", "Next Favorite Game", "Switch to the next starred game in your favorites",
            "", "favorite star switch cycle", CommandCategory::Game, false, nullptr,
            [this](const std::string&) { triggerAction(BtnVariantNext); }
        });
        commandRegistry.registerCommand({
            "content.import_gist", "Import .eats from GitHub Gist / URL", "Load custom decks, themes, games, or audio from a GitHub Gist or raw URL",
            "", "gist github url import custom eats mod deck theme", CommandCategory::Settings, false, nullptr,
            [this](const std::string&) { gistImportDialog.open(); }
        });
        commandRegistry.registerCommand({
            "content.copy_share_link", "Copy Share Link for Current Table", "Copy a URL with current game, seed, deck, theme, and loaded Gist",
            "", "share url link copy gist seed deck theme preset", CommandCategory::Settings, false, nullptr,
            [this](const std::string&) { copyCurrentShareLink(); }
        });

        GameRegistry::instance().initialize();
        const std::string curGameId = activeGameId();
        for (const auto& g : GameRegistry::instance().allGames()) {
            const SolitaireGameDef defCopy = g;
            std::string kw = g.id + " " + g.category + " play game solitaire";
            commandRegistry.registerCommand({
                "game.play." + g.id,
                "Play: " + g.name,
                g.description.empty() ? ("Switch game to " + g.name) : g.description,
                "", kw, CommandCategory::Game, false,
                [curGameId, id = g.id]() -> std::string { return (id == curGameId) ? "Active" : ""; },
                [this, defCopy](const std::string&) {
                    if (gameBrowserDialog.onGameSelected) {
                        gameBrowserDialog.onGameSelected(defCopy);
                    }
                }
            });
        }

        // --- APPEARANCE COMMANDS ---
        commandRegistry.registerCommand({
            "appearance.cycle_theme", "Cycle Table Theme", "Switch to the next procedural tabletop theme",
            "T", "felt table background surface", CommandCategory::Appearance, false,
            []() {
                const auto& themes = ProceduralBackgroundSystem::instance().availableThemes();
                if (themes.empty()) return std::string{};
                const auto& s = SettingsManager::instance().settings();
                size_t idx = ProceduralBackgroundSystem::instance().findThemeIndex(s.tableThemeSlug, s.tableTheme);
                return themes[idx].name;
            },
            [this](const std::string&) { triggerAction(BtnTheme); }
        });
        commandRegistry.registerCommand({
            "appearance.cycle_deck", "Cycle Card Deck", "Switch to the next card face deck",
            "D", "cards faces style art", CommandCategory::Appearance, false,
            []() {
                auto& cache = CardTextureCache::instance();
                const auto& decks = cache.availableDecks();
                if (decks.empty()) return std::string{};
                size_t idx = cache.findDeckIndex(cache.currentDeckId(), cache.currentDeckTheme());
                return decks[idx].name;
            },
            [this](const std::string&) { triggerAction(BtnDeck); }
        });
        commandRegistry.registerCommand({
            "appearance.card_wear", "Cycle Card Wear", "Adjust card aging and surface wear",
            "W", "aging vintage condition wear", CommandCategory::Appearance, false, wearLabel,
            [this](const std::string&) { triggerAction(BtnCardWear); }
        });
        commandRegistry.registerCommand({
            "appearance.card_stock", "Cycle Card Stock", "Switch card paper material and tint",
            "S", "paper parchment linen ivory", CommandCategory::Appearance, false, stockLabel,
            [this](const std::string&) { triggerAction(BtnCardStock); }
        });
        commandRegistry.registerCommand({
            "appearance.card_corners", "Cycle Card Corners", "Toggle rounded vs. sharp card corners",
            "C", "rounded sharp corners", CommandCategory::Appearance, false, cornerLabel,
            [this](const std::string&) { triggerAction(BtnCardCorners); }
        });
        commandRegistry.registerCommand({
            "appearance.card_jitter", "Cycle Placement Jitter", "Adjust organic card placement angle & offset",
            "J", "deviation organic messy neat straight", CommandCategory::Appearance, false,
            [this]() {
                int pct = static_cast<int>(std::round(board.cardDeviation() * 100.0f));
                return std::to_string(pct) + "%";
            },
            [this](const std::string&) { triggerAction(BtnDeviation); }
        });
        commandRegistry.registerCommand({
            "appearance.lighting", "Cycle Lighting Preset", "Switch environmental table lighting",
            "L", "lamp shadow ambience mood light", CommandCategory::Appearance, false,
            [this]() { return std::string(lightController.getPresetName()); },
            [this](const std::string&) {
                lightController.cyclePreset();
                SettingsManager::instance().settings().lightingPreset = lightController.getPreset();
                SettingsManager::instance().save();
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
            }
        });

        // Direct theme & deck entries
        const auto& themes = ProceduralBackgroundSystem::instance().availableThemes();
        const std::string activeThemeSlug = SettingsManager::instance().settings().tableThemeSlug;
        for (const auto& t : themes) {
            const TableThemeDef tCopy = t;
            commandRegistry.registerCommand({
                "theme." + t.id,
                "Theme: " + t.name,
                "Apply tabletop theme " + t.name,
                "", "table background felt surface " + t.id, CommandCategory::Appearance, false,
                [activeThemeSlug, tid = t.id]() -> std::string { return (tid == activeThemeSlug) ? "Active" : ""; },
                [this, tCopy](const std::string&) {
                    startAsyncTableTheme(tCopy);
                    foley.triggerSound(FoleySound::Flip, 0.8f);
                }
            });
        }

        auto& cache = CardTextureCache::instance();
        const std::string activeDeckId = cache.currentDeckId();
        for (const auto& d : cache.availableDecks()) {
            const auto dCopy = d;
            commandRegistry.registerCommand({
                "deck." + d.id,
                "Deck: " + d.name,
                "Switch card faces to " + d.name,
                "", "cards faces deck " + d.id, CommandCategory::Appearance, false,
                [activeDeckId, did = d.id]() -> std::string { return (did == activeDeckId) ? "Active" : ""; },
                [this, dCopy](const std::string&) {
                    auto& c = CardTextureCache::instance();
                    startAsyncDeckDef(dCopy, c.cardWearLevel(), c.cardStock());
                    foley.triggerSound(FoleySound::Flip, 0.75f);
                }
            });
        }

        const std::string activePresetId = SettingsManager::instance().activePresetForGame(curGameId);
        for (const auto& p : SettingsManager::instance().presets()) {
            const std::string pid = p.id;
            const std::string pname = p.name.empty() ? p.id : p.name;
            const std::string pdesc = p.description.empty() ? ("Apply scene preset " + pname) : p.description;
            commandRegistry.registerCommand({
                "preset." + pid,
                "Preset: " + pname,
                pdesc,
                "", "preset scene theme look " + pid, CommandCategory::Appearance, false,
                [activePresetId, pid]() -> std::string { return (pid == activePresetId) ? "Active" : ""; },
                [this, pid](const std::string&) {
                    startAsyncPreset(pid, false, activeGameId());
                    foley.triggerSound(FoleySound::Flip, 0.8f);
                }
            });
        }

        // --- SETTINGS COMMANDS ---
        commandRegistry.registerCommand({
            "settings.open", "Open Settings Dialog", "Configure gameplay, visuals, audio, and presets",
            "O", "preferences options config", CommandCategory::Settings, false, nullptr,
            [this](const std::string&) { triggerAction(BtnSettings); }
        });
        commandRegistry.registerCommand({
            "settings.stat_cards", "Cycle Stat Cards", "Switch in-game stat cards between Expanded, Compact Pill, and Hidden",
            "I", "stats hud info card collapse hide show", CommandCategory::Settings, true,
            []() { return SettingRegistry::instance().getDisplayValue("display.stat_card_mode"); },
            [](const std::string& arg) {
                if (!arg.empty()) {
                    SettingRegistry::instance().applySettingFromString("display.stat_card_mode", arg, true);
                } else {
                    SettingRegistry::instance().cycleAndApply("display.stat_card_mode", 1, true);
                }
            }
        });

        // Auto-register every setting in SettingRegistry for full keyboard-accessible palette control
        SettingRegistry::instance().registerPaletteCommands(commandRegistry, {
            "display.stat_card_mode"
        });

        struct ResCmdSpec {
            const char* id;
            const char* title;
            const char* subtitle;
            const char* keywords;
            RenderResolutionMode mode;
        };
        const ResCmdSpec resSpecs[] = {
            { "settings.res.auto",       "Resolution: Auto",                    "Native on capable GPU, 720p on low-capability hardware",      "render resolution scale performance auto default",          RenderResolutionMode::Auto },
            { "settings.res.native",     "Resolution: Native",                  "Full native swapchain display resolution",                    "render resolution scale native full hd 4k",                 RenderResolutionMode::Native },
            { "settings.res.1080p",      "Resolution: 1920x1080 (1080p)",       "Cap internal tabletop render resolution at 1080p",            "render resolution scale 1080p fhd",                         RenderResolutionMode::Res1080p },
            { "settings.res.720p",       "Resolution: 1280x720 (720p)",         "Cap internal tabletop render resolution at 720p",             "render resolution scale 720p hd performance",               RenderResolutionMode::Res720p },
            { "settings.res.540p",       "Resolution: 960x540 (540p)",          "Cap internal tabletop render resolution at 540p",             "render resolution scale 540p low performance",              RenderResolutionMode::Res540p },
            { "settings.res.pixel_720p", "Resolution: Pixel Art 720p",          "Crisp 1280x720 pixel-art tabletop (1x MSAA, sharp upscale)",  "render resolution pixel art retro 720p crisp lowres",       RenderResolutionMode::Pixel720p },
            { "settings.res.pixel_360p", "Resolution: Pixel Art 360p",          "Crisp 640x360 pixel-art tabletop (1x MSAA, sharp upscale)",   "render resolution pixel art retro 360p crisp lowres",       RenderResolutionMode::Pixel360p }
        };
        for (const auto& spec : resSpecs) {
            const RenderResolutionMode targetMode = spec.mode;
            commandRegistry.registerCommand({
                spec.id,
                spec.title,
                spec.subtitle,
                "",
                spec.keywords,
                CommandCategory::Settings,
                false,
                [targetMode]() -> std::string {
                    return (SettingsManager::instance().settings().renderResolution == targetMode) ? "Active" : "";
                },
                [this, targetMode](const std::string&) {
                    SettingsManager::instance().settings().renderResolution = targetMode;
                    SettingsManager::instance().save();
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                }
            });
        }

        // --- VIEW COMMANDS ---
        commandRegistry.registerCommand({
            "view.help", "Toggle Help & Rules Sidebar", "Show game rules, odds, and zone highlights",
            "F1", "rules manual guide sidebar", CommandCategory::View, false,
            [this]() { return helpOpen ? "Open" : "Closed"; },
            [this](const std::string&) { triggerAction(BtnHelp); }
        });
        commandRegistry.registerCommand({
            "view.fullscreen", "Toggle Fullscreen", "Switch between windowed and fullscreen display",
            "F11", "window screen display maximize", CommandCategory::View, false,
            [this]() { return isFullscreen ? "Fullscreen" : "Windowed"; },
            [this](const std::string&) { toggleFullscreen(); }
        });
#if defined(_WIN32)
        commandRegistry.registerCommand({
            "view.screenshot", "Capture Screenshot (1080x720)", "Resize window to 1080x720 and export JPG screenshot",
            "F12", "screenshot capture jpg jpeg docs export image", CommandCategory::View, false, nullptr,
            [this](const std::string&) { requestScreenshotCapture(); }
        });
#endif
        commandRegistry.registerCommand({
            "view.reset_zoom", "Reset Camera Zoom", "Reset manual table zoom and pan to default framing",
            "", "camera pan zoom fit", CommandCategory::View, false, nullptr,
            [this](const std::string&) {
                showcaseCam.userZoom = 1.0f;
                showcaseCam.userFocusX = 0.0f;
                showcaseCam.userFocusY = 0.0f;
                showcaseCam.userPanActive = false;
            }
        });
    }

    void recordCurrentDealToSeedHistory() {
        if (screensaverActive) return;
        const std::string gid = activeGameId();
        const std::string gname = !board.activeGameDef().name.empty()
            ? board.activeGameDef().name
            : std::string(SolitaireBoard::variantName(board.variant()));
        seedDialog.recordHistory(board.seed(), gid, gname, board.layoutSeed());
    }

    void launchReplayTrack(const ReplayTrack& track, bool guidedOverride = false) {
        autoCascadeActive = false;
        autoPlayController.stop();
        const SolitaireGameDef* targetDef = !track.gameId.empty()
            ? GameRegistry::instance().findById(track.gameId)
            : nullptr;
        if (targetDef) {
            board.newDeal(track.seed, *targetDef);
            SettingsManager::instance().settings().variant = targetDef->nativeVariant;
            SettingsManager::instance().settings().lastGameId = targetDef->id;
            SettingsManager::instance().settings().lastSeed = track.seed;
            SettingsManager::instance().save();
            applyEffectiveSettings(true);
        } else if (!board.activeGameDef().id.empty()) {
            board.newDeal(track.seed, board.activeGameDef());
        } else {
            board.newDeal(track.seed, board.variant());
        }
        board.computeLayout(static_cast<float>(width), static_cast<float>(height));
        recordCurrentDealToSeedHistory();
        SessionManager::instance().clearSession();
        autoPlayController.startReplay(board, track, guidedOverride);
        syncAutoPlayProfile();
        foley.triggerSound(FoleySound::Shuffle, 0.9f);
    }

    void notifyGuidedPlayerMove(SolverMove fallbackMove) {
        if (!autoPlayController.allowsPlayerBoardInput()) return;
        SolverMove actual = fallbackMove;
        if (!board.undoStack().empty()) {
            const auto& cmd = board.undoStack().back();
            const auto& piles = board.piles();
            if (cmd.spiderStockDeal || cmd.recycledWaste ||
                (cmd.fromPile == 0 && cmd.toPile == 1 && !piles.empty() && piles[0].type == PileType::Stock)) {
                actual.action = SolverMove::Action::DrawStock;
                actual.fromPile = cmd.fromPile;
                actual.toPile = cmd.toPile;
            } else if (cmd.isPairMove && cmd.secondFromPile < piles.size()) {
                actual.action = SolverMove::Action::PairPyramid;
                actual.fromPile = cmd.fromPile;
                actual.secondFromPile = cmd.secondFromPile;
                actual.toPile = cmd.toPile;
            } else {
                actual.action = SolverMove::Action::MoveCards;
                actual.fromPile = cmd.fromPile;
                actual.toPile = cmd.toPile;
                if (fallbackMove.action == SolverMove::Action::MoveCards &&
                    fallbackMove.fromPile == cmd.fromPile && fallbackMove.toPile == cmd.toPile) {
                    actual.cardIndex = fallbackMove.cardIndex;
                } else if (cmd.fromPile < piles.size()) {
                    // cardIndex before the move was piles[fromPile].cards.size()
                    actual.cardIndex = static_cast<uint8_t>(std::min<size_t>(piles[cmd.fromPile].cards.size(), 127u));
                }
            }
        }
        autoPlayController.onPlayerMove(actual, board, &foley);
    }

    void cancelClickDrag() noexcept {
        clickDragActive = false;
        clickDragFromPile = -1;
        clickDragCardIdx = -1;
        clickDragToPile = -1;
        clickDragElapsed = 0.0f;
        clickDragOffsetX = 0.0f;
        clickDragOffsetY = 0.0f;
        clickDragAngleDelta = 0.0f;
        clickDragAngleOffset = 0.0f;
    }

    void commitClickDrag() {
        if (!clickDragActive) return;
        const int fromP = clickDragFromPile;
        const int cardI = clickDragCardIdx;
        const int toP = clickDragToPile;
        const uint32_t expectedSeed = clickDragSeed;
        const float endAng = clickDragEndAngle;
        const float offX = clickDragOffsetX;
        const float offY = clickDragOffsetY;
        const float angOff = clickDragAngleOffset;
        cancelClickDrag();

        if (board.seed() != expectedSeed) {
            dragChainInitialized = false;
            dragChainCount = 0;
            return;
        }
        if (fromP < 0 || toP < 0 || cardI < 0 ||
            fromP >= static_cast<int>(board.piles().size()) ||
            toP >= static_cast<int>(board.piles().size())) {
            dragChainInitialized = false;
            dragChainCount = 0;
            return;
        }
        auto& srcPile = board.piles()[static_cast<size_t>(fromP)];
        if (static_cast<size_t>(cardI) >= srcPile.cards.size()) {
            dragChainInitialized = false;
            dragChainCount = 0;
            return;
        }

        auto normalizeNear = [](float ang, float ref) noexcept -> float {
            constexpr float kPiLocal = 3.14159265358979323846f;
            constexpr float kTwoPiLocal = 6.28318530717958647692f;
            float d = ang - ref;
            while (d > kPiLocal) d -= kTwoPiLocal;
            while (d < -kPiLocal) d += kTwoPiLocal;
            return ref + d;
        };
        for (size_t cIdx = static_cast<size_t>(cardI); cIdx < srcPile.cards.size(); ++cIdx) {
            const size_t k = cIdx - static_cast<size_t>(cardI);
            if (dragChainInitialized && k < dragChainCount) {
                srcPile.cards[cIdx].x = dragChainPosX[k];
                srcPile.cards[cIdx].y = dragChainPosY[k];
                srcPile.cards[cIdx].angle = normalizeNear(
                    srcPile.cards[cIdx].angle + dragChainAngles[k] + angOff, endAng);
            } else {
                srcPile.cards[cIdx].x += offX;
                srcPile.cards[cIdx].y += offY;
                srcPile.cards[cIdx].angle = normalizeNear(
                    srcPile.cards[cIdx].angle + angOff, endAng);
            }
            srcPile.cards[cIdx].elevation = std::max(10.0f, 16.0f - static_cast<float>(k) * 0.55f);
        }
        dragChainInitialized = false;
        dragChainCount = 0;

        if (board.executeMove(static_cast<uint8_t>(fromP), static_cast<size_t>(cardI), static_cast<uint8_t>(toP), true)) {
            notifyGuidedPlayerMove(SolverMove{SolverMove::Action::MoveCards,
                                              static_cast<uint8_t>(fromP),
                                              static_cast<uint8_t>(toP),
                                              static_cast<uint8_t>(std::min<int>(cardI, 255))});
            const auto& dstP = board.piles()[static_cast<size_t>(toP)];
            const float lx = dstP.cards.empty() ? dstP.x : dstP.cards.back().x;
            const float ly = dstP.cards.empty() ? dstP.y : dstP.cards.back().y;
            const float vpW = std::max(1.0f, board.viewportWidth());
            const float vpH = std::max(1.0f, board.viewportHeight());
            const float pan = std::clamp((((lx + board.cardWidth() * 0.5f) / vpW) * 2.0f - 1.0f) * 0.68f, -0.68f, 0.68f);
            const float yNorm = std::clamp((ly + board.cardHeight() * 0.5f) / vpH, 0.0f, 1.0f);
            foley.triggerSound(FoleySound::Place, 0.85f, pan, 1.0f, yNorm, 0.0f);
        }
    }

    void startClickDrag(uint8_t fromPile, size_t cardIdx, uint8_t toPile) {
        if (clickDragActive) {
            commitClickDrag();
        }
        const auto& piles = board.piles();
        if (fromPile >= piles.size() || toPile >= piles.size() || fromPile == toPile) return;
        const auto& sp = piles[fromPile];
        const auto& dp = piles[toPile];
        if (cardIdx >= sp.cards.size()) return;

        clickDragActive = true;
        clickDragSeed = board.seed();
        clickDragFromPile = static_cast<int>(fromPile);
        clickDragCardIdx = static_cast<int>(cardIdx);
        clickDragToPile = static_cast<int>(toPile);
        clickDragElapsed = 0.0f;
        clickDragStartX = sp.cards[cardIdx].x;
        clickDragStartY = sp.cards[cardIdx].y;
        clickDragStartAngle = sp.cards[cardIdx].angle;
        clickDragEndAngle = dp.angle;
        {
            constexpr float kPiLocal = 3.14159265358979323846f;
            constexpr float kTwoPiLocal = 6.28318530717958647692f;
            float dAng = clickDragEndAngle - clickDragStartAngle;
            while (dAng > kPiLocal) dAng -= kTwoPiLocal;
            while (dAng < -kPiLocal) dAng += kTwoPiLocal;
            clickDragAngleDelta = dAng;
        }
        clickDragAngleOffset = 0.0f;
        if (dp.cards.empty()) {
            clickDragEndX = dp.x;
            clickDragEndY = dp.y;
        } else if (dp.type == PileType::Tableau) {
            const Card& back = dp.cards.back();
            if (dp.cards.size() >= 2 && back.faceUp && dp.cards[dp.cards.size() - 2].faceUp) {
                const Card& prev = dp.cards[dp.cards.size() - 2];
                clickDragEndX = back.x + (back.x - prev.x);
                clickDragEndY = back.y + (back.y - prev.y);
            } else {
                clickDragEndX = back.x;
                clickDragEndY = back.y + board.cardHeight() * 0.22f;
            }
        } else {
            clickDragEndX = dp.cards.back().x;
            clickDragEndY = dp.cards.back().y;
        }
        const float dist = std::hypot(clickDragEndX - clickDragStartX, clickDragEndY - clickDragStartY);
        clickDragDuration = std::clamp(0.13f + dist / 4200.0f, 0.14f, 0.24f);
        clickDragOffsetX = 0.0f;
        clickDragOffsetY = 0.0f;
        prevDragOffsetX = 0.0f;
        prevDragOffsetY = 0.0f;
        dragPivotAngle = 0.0f;
        dragPivotVel = 0.0f;
        dragChainAngles.fill(0.0f);
        dragChainVels.fill(0.0f);
        dragChainVelX.fill(0.0f);
        dragChainVelY.fill(0.0f);
        const size_t initCount = std::min<size_t>(sp.cards.size() - cardIdx, dragChainPosX.size());
        for (size_t k = 0; k < initCount; ++k) {
            dragChainPosX[k] = sp.cards[cardIdx + k].x;
            dragChainPosY[k] = sp.cards[cardIdx + k].y;
        }
        dragChainCount = initCount;
        dragChainInitialized = (initCount > 0);
        const float vpW = std::max(1.0f, board.viewportWidth());
        const float vpH = std::max(1.0f, board.viewportHeight());
        const float pan = std::clamp((((clickDragStartX + board.cardWidth() * 0.5f) / vpW) * 2.0f - 1.0f) * 0.68f, -0.68f, 0.68f);
        const float yNorm = std::clamp((clickDragStartY + board.cardHeight() * 0.5f) / vpH, 0.0f, 1.0f);
        foley.triggerSound(FoleySound::Snap, 0.55f, pan, 1.0f, yNorm, 0.06f);
    }

    AppSettings effectiveSettings_{};

    static std::string toLowerCopyAscii(std::string s) {
        for (char& c : s) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return s;
    }

    static std::string urlEncodeParam(const std::string& s) {
        static const char* kHex = "0123456789ABCDEF";
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
                out.push_back(static_cast<char>(c));
            } else {
                out.push_back('%');
                out.push_back(kHex[(c >> 4) & 0xF]);
                out.push_back(kHex[c & 0xF]);
            }
        }
        return out;
    }

    void copyCurrentShareLink() {
        std::ostringstream q;
        bool first = true;
        auto addParam = [&](const char* key, const std::string& val) {
            if (val.empty()) return;
            q << (first ? "?" : "&") << key << "=" << urlEncodeParam(val);
            first = false;
        };

        if (!lastLoadedGistId_.empty()) {
            addParam("gist", lastLoadedGistId_);
        }
        const std::string gid = activeGameId();
        if (!gid.empty()) {
            addParam("game", gid);
        }
        if (board.seed() > 0) {
            addParam("seed", std::to_string(board.seed()));
        }
        const std::string curDeck = CardTextureCache::instance().currentDeckId();
        if (!curDeck.empty() && curDeck != "custom") {
            addParam("deck", curDeck);
        }
        const std::string curTheme = board.tableThemeSlug();
        if (!curTheme.empty()) {
            addParam("theme", curTheme);
        }
        if (!effectiveSettings_.cardBackId.empty() && effectiveSettings_.cardBackId != "auto") {
            addParam("back", effectiveSettings_.cardBackId);
        }
        if (!effectiveSettings_.ambienceId.empty() && effectiveSettings_.ambienceId != "off") {
            addParam("ambience", effectiveSettings_.ambienceId);
        }
        if (!effectiveSettings_.soundPackId.empty() && effectiveSettings_.soundPackId != "default") {
            addParam("sound", effectiveSettings_.soundPackId);
        }
        if (!effectiveSettings_.postFxId.empty() && effectiveSettings_.postFxId != "none") {
            addParam("postfx", effectiveSettings_.postFxId);
        }

        const std::string queryStr = q.str();
#if defined(__EMSCRIPTEN__)
        EM_ASM({
            const query = UTF8ToString($0);
            const fullUrl = window.location.origin + window.location.pathname + query;
            if (navigator.clipboard && navigator.clipboard.writeText) {
                navigator.clipboard.writeText(fullUrl).catch(function() {});
            }
        }, queryStr.c_str());
        scriptToastText = "Share link copied to clipboard!";
#else
        const std::string fullUrl = "https://solengine.app/" + queryStr;
        if (window) {
            glfwSetClipboardString(window, fullUrl.c_str());
        }
        scriptToastText = "Share link copied: " + queryStr;
#endif
        scriptToastDuration = 4.0f;
        scriptToastRemaining = 4.0f;
        foley.triggerSound(FoleySound::Flip, 0.70f);
    }

    bool applyLaunchOverrides(const LaunchOverrides& ov) {
        // Stage 1: Register all staged .eats files (from ?gist= or ?url=) into runtime registries
        EatsLoadResult merged;
        for (const auto& path : ov.stagedFilePaths) {
            std::ifstream ifs(path, std::ios::binary);
            if (!ifs.is_open()) continue;
            std::ostringstream ss;
            ss << ifs.rdbuf();
            EatsLoadResult pkgRes;
            if (EatsPackageLoader::loadSource(ss.str(), path, pkgRes, &foley) && pkgRes.hasAnyAsset()) {
                mergeEatsResult(merged, pkgRes);
            }
        }

        if (!ov.gistId.empty()) {
            lastLoadedGistId_ = ov.gistId;
        }

        // Stage 2 & 3: Build layered session overrides (Explicit URL Params > Gist Defaults > Preset)
        LaunchOverrides resolved{};
        resolved.gistId = ov.gistId;
        resolved.sourceLabel = ov.sourceLabel;

        // Base preset: explicit ?preset= wins over Gist's first preset
        resolved.preset = !ov.preset.empty()
            ? ov.preset
            : (!merged.presetIds.empty() ? merged.presetIds.front() : "");

        // Explicit individual overrides win over Gist defaults
        resolved.deck = !ov.deck.empty()
            ? ov.deck
            : (!merged.deckIds.empty() ? merged.deckIds.front() : "");
        resolved.cardBack = ov.cardBack;
        resolved.theme = !ov.theme.empty()
            ? ov.theme
            : (!merged.themeIds.empty() ? merged.themeIds.front() : "");
        resolved.ambience = !ov.ambience.empty()
            ? ov.ambience
            : (!merged.ambienceIds.empty() ? merged.ambienceIds.front() : "");
        resolved.sound = !ov.sound.empty()
            ? ov.sound
            : (!merged.soundPackIds.empty() ? merged.soundPackIds.front() : "");
        resolved.postfx = !ov.postfx.empty()
            ? ov.postfx
            : (!merged.postFxIds.empty() ? merged.postFxIds.front() : "");
        resolved.music = ov.music;
        resolved.musicPlaylistIds = merged.musicPlaylistIds;
        resolved.musicTrackIds = merged.musicTrackIds;

        const std::string targetGame = !ov.game.empty()
            ? ov.game
            : (!merged.gameIds.empty() ? merged.gameIds.front() : "");
        resolved.game = targetGame;
        resolved.seed = ov.seed;

        const bool hasVisualOrAudioOverrides =
            !resolved.preset.empty() || !resolved.deck.empty() || !resolved.cardBack.empty() ||
            !resolved.theme.empty() || !resolved.ambience.empty() || !resolved.sound.empty() ||
            !resolved.postfx.empty() || !resolved.music.empty() ||
            !resolved.musicPlaylistIds.empty() || !resolved.musicTrackIds.empty();

        if (hasVisualOrAudioOverrides) {
            sessionUrlOverrides_ = resolved;
            hasSessionUrlOverrides_ = true;
        }

        // Stage 4a: Game & Seed (now able to resolve custom games registered in Stage 1!)
        if (!targetGame.empty()) {
            auto& reg = GameRegistry::instance();
#if defined(__EMSCRIPTEN__)
            reg.scanDirectory("/games");
#endif
            const SolitaireGameDef* gdef = reg.findById(targetGame);
            if (!gdef) gdef = reg.findByName(targetGame);
            SolitaireGameDef loadedDef;
            if (!gdef) {
                const std::string path = std::string("/games/") + toLowerCopyAscii(targetGame) + ".eats";
                if (reg.loadGameFile(path, loadedDef)) {
                    gdef = &loadedDef;
                }
            }
            if (gdef) {
                autoPlayController.stop();
                uint32_t effSeed = (ov.seed > 0) ? ov.seed : (gdef->demoSeed > 0 ? gdef->demoSeed : board.seed());
                board.newDeal(effSeed, *gdef);
                board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                recordCurrentDealToSeedHistory();
            }
        } else if (ov.seed > 0) {
            autoPlayController.stop();
            board.newDeal(ov.seed, board.activeGameDef());
            board.computeLayout(static_cast<float>(width), static_cast<float>(height));
            recordCurrentDealToSeedHistory();
        }

        // Stage 4b: Single-pass non-destructive visual + audio apply
        if (hasVisualOrAudioOverrides) {
            applyEffectiveSettings(true);
            if (!resolved.music.empty()) {
                if (!foley.applyMusicPlaylistPreset(resolved.music, true)) {
                    foley.setMusic(resolved.music);
                }
            } else if (!resolved.musicPlaylistIds.empty()) {
                foley.applyMusicPlaylistPreset(resolved.musicPlaylistIds.front(), true);
            } else if (!resolved.musicTrackIds.empty()) {
                foley.setMusicPlaylist(resolved.musicTrackIds);
                foley.setMusic(resolved.musicTrackIds.front());
            }
        }

        if (merged.hasAnyAsset() || !ov.sourceLabel.empty()) {
            const std::string summary = formatEatsSummary(merged, false, false, false, ov.sourceLabel);
            scriptToastText = summary;
            scriptToastDuration = 5.0f;
            scriptToastRemaining = 5.0f;
        }
        return true;
    }

    void applyEffectiveSettings(bool applyTexturesAndThemes) {
        const std::string curGameId = activeGameId();
        effectiveSettings_ = SettingsManager::instance().resolveForGame(curGameId);
        if (!activeStagePresetId.empty()) {
            if (activeStagePresetGameId == curGameId) {
                if (const auto* sp = SettingsManager::instance().findPreset(activeStagePresetId)) {
                    SettingsManager::applyProfileToSettings(sp->profile, effectiveSettings_);
                }
            } else {
                // Switched away from the campaign game: clear transient stage preset override
                activeStagePresetId.clear();
                activeStagePresetGameId.clear();
            }
        }
        if (hasSessionUrlOverrides_) {
            const auto& ov = sessionUrlOverrides_;
            if (!ov.preset.empty()) {
                const auto* p = SettingsManager::instance().findPreset(ov.preset);
                if (!p) {
                    const std::string low = toLowerCopyAscii(ov.preset);
                    for (const auto& cand : SettingsManager::instance().presets()) {
                        if (toLowerCopyAscii(cand.id) == low || toLowerCopyAscii(cand.name) == low) {
                            p = &cand;
                            break;
                        }
                    }
                }
                if (p) {
                    SettingsManager::applyProfileToSettings(p->profile, effectiveSettings_);
                }
            }
            if (!ov.deck.empty()) {
                auto& cache = CardTextureCache::instance();
                const auto& decks = cache.availableDecks();
                const std::string low = toLowerCopyAscii(ov.deck);
                bool matched = false;
                for (const auto& d : decks) {
                    if (toLowerCopyAscii(d.id) == low || toLowerCopyAscii(d.name) == low) {
                        effectiveSettings_.deckSlug = d.id;
                        effectiveSettings_.deckTheme = d.legacyId;
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    effectiveSettings_.deckSlug = low;
                }
            }
            if (!ov.cardBack.empty()) {
                effectiveSettings_.cardBackId = toLowerCopyAscii(ov.cardBack);
            }
            if (!ov.theme.empty()) {
                auto& bg = ProceduralBackgroundSystem::instance();
                const auto& themes = bg.availableThemes();
                const std::string low = toLowerCopyAscii(ov.theme);
                bool matched = false;
                for (const auto& t : themes) {
                    if (toLowerCopyAscii(t.id) == low || toLowerCopyAscii(t.name) == low) {
                        effectiveSettings_.tableThemeSlug = t.id;
                        effectiveSettings_.tableTheme = t.legacyId;
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    effectiveSettings_.tableThemeSlug = low;
                }
            }
            if (!ov.ambience.empty()) {
                effectiveSettings_.ambienceId = toLowerCopyAscii(ov.ambience);
            }
            if (!ov.sound.empty()) {
                effectiveSettings_.soundPackId = toLowerCopyAscii(ov.sound);
            }
            if (!ov.postfx.empty()) {
                effectiveSettings_.postFxId = toLowerCopyAscii(ov.postfx);
            }
            if (!ov.music.empty()) {
                effectiveSettings_.musicId = toLowerCopyAscii(ov.music);
            }
        }
        const AppSettings& s = effectiveSettings_;
        menuAnchor = s.menuAnchor;
        menuFlowVertical = s.menuFlowVertical;
        renderer.setAntiAliasingMode(s.aaMode >= 4 ? 4 : 1);
        lightController.setPreset(s.lightingPreset);

        board.setCardDeviation(s.cardDeviation);
        const bool layoutChanged = (board.layoutMode() != s.layoutMode || board.stockPosition() != s.stockPosition);
        board.setLayoutMode(s.layoutMode);
        board.setStockPosition(s.stockPosition);
        if (layoutChanged && width > 0 && height > 0) {
            board.computeLayout(static_cast<float>(width), static_cast<float>(height));
        }
        foley.setFoleyVolume(s.foleyVolume);
        foley.setMuted(s.muted);
        foley.setShufflePreference(s.shuffleStyle);
        foley.setSoundPackId(s.soundPackId);
        foley.setAmbienceVolume(s.ambienceVolume);
        foley.setAmbience(s.ambienceId);
        foley.setMusicVolume(s.musicVolume);
        foley.setMusic(s.musicId);
        if (auto it = s.ambienceLayerLevels.find(s.ambienceId); it != s.ambienceLayerLevels.end()) {
            foley.applyAmbienceLayerOverrides(it->second);
        } else {
            foley.resetAmbienceLayerGains();
        }
        CardTextureCache::instance().setCornerStyle(s.cardCorners);

        auto& cache = CardTextureCache::instance();
        auto& bg = ProceduralBackgroundSystem::instance();

        // Normalize target and active table themes so equivalent slugs/options never cause false reloads
        const size_t targetThemeIdx = bg.findThemeIndex(s.tableThemeSlug, s.tableTheme);
        const TableThemeDef* targetThemePtr = bg.getThemeDef(targetThemeIdx);
        const TableThemeDef themeDef = targetThemePtr
            ? *targetThemePtr
            : TableThemeDef{s.tableThemeSlug, SolitaireBoard::themeName(s.tableTheme), "", s.tableTheme, false};

        const size_t curThemeIdx = bg.findThemeIndex(board.tableThemeSlug(), board.tableTheme());
        const TableThemeDef* curThemePtr = bg.getThemeDef(curThemeIdx);
        const std::string curThemeId = curThemePtr ? curThemePtr->id : board.tableThemeSlug();

        std::string resolvedThemeOption;
        if (!themeDef.options.empty()) {
            bool matched = false;
            if (!s.tableThemeOption.empty()) {
                for (const auto& o : themeDef.options) {
                    if (o.id == s.tableThemeOption) {
                        resolvedThemeOption = o.id;
                        matched = true;
                        break;
                    }
                }
            }
            if (!matched) {
                auto it = s.tableThemeOptions.find(themeDef.id);
                if (it != s.tableThemeOptions.end()) {
                    for (const auto& o : themeDef.options) {
                        if (o.id == it->second) {
                            resolvedThemeOption = o.id;
                            matched = true;
                            break;
                        }
                    }
                }
            }
            if (!matched) {
                resolvedThemeOption = themeDef.options[0].id;
            }
        }

        const bool themeChanged = (themeDef.id != curThemeId);
        const bool tintChanged = (s.tableTint != bg.tableTint());
        const bool optionChanged = (!themeDef.options.empty() && resolvedThemeOption != bg.themeOption());

        if (!applyTexturesAndThemes) {
            if (tintChanged) {
                bg.setTableTint(s.tableTint);
                bg.invalidateCache();
            }
            if (optionChanged) {
                board.setTableThemeOption(resolvedThemeOption);
                bg.setThemeOption(resolvedThemeOption);
                bg.invalidateCache();
            }
            return;
        }

        // Determine if background actually needs an async bake
        const bool isProceduralTheme = !themeDef.filePath.empty() &&
                                       themeDef.id != "pastel" &&
                                       themeDef.id != "pastel_tan";
        const bool needThemeBake = isProceduralTheme &&
            (themeChanged || tintChanged || optionChanged) &&
            bg.needsBakeFor(themeDef.id, themeDef.legacyId,
                            static_cast<float>(width), static_cast<float>(height),
                            s.tableTint, resolvedThemeOption);

        // Determine if card deck or conditioning actually needs work
        const auto& decks = cache.availableDecks();
        const size_t dIdx = cache.findDeckIndex(s.deckSlug, s.deckTheme);
        const bool hasDeckDef = (dIdx < decks.size());
        CardTextureCache::DeckDef deckDef{};
        DeckThemeId resolvedDeckTheme = s.deckTheme;
        if (hasDeckDef) {
            deckDef = decks[dIdx];
            resolvedDeckTheme = deckDef.legacyId;
        }
        const std::string targetDeckId = hasDeckDef ? deckDef.id : s.deckSlug;

        const bool deckUsesSeed = cache.deckSupportsSeed(targetDeckId, resolvedDeckTheme);
        const bool backUsesSeed = cache.cardBackSupportsSeed(s.cardBackId);
        const bool deckSeedChanged = deckUsesSeed && (s.lowPolySeed != cache.loadedLowPolySeed());
        const bool backSeedChanged = backUsesSeed && (s.lowPolySeed != cache.lowPolySeed());
        const bool deckChanged = deckSeedChanged || ((!targetDeckId.empty())
            ? (targetDeckId != cache.currentDeckId())
            : (resolvedDeckTheme != cache.currentDeckTheme()));
        const bool wearChanged = (s.cardWear != cache.cardWearLevel());
        const bool stockChanged = (s.cardStock != cache.cardStock());
        const bool colorModeChanged = (s.cardColorMode != cache.cardColorMode());
        const bool cardBackChanged = (s.cardBackId != cache.currentCardBackId());
        cache.setCardStyle(s.cardStyleId, s.cardStyleOption);

        std::string webDeckId;
        bool needDeckLoad = deckChanged;
#if defined(__EMSCRIPTEN__)
        if (needDeckLoad && hasDeckDef) {
            const bool isProceduralBuiltin = (deckDef.legacyId == DeckThemeId::SolEngineClassic ||
                                              deckDef.legacyId == DeckThemeId::SolPolyWhite ||
                                              deckDef.legacyId == DeckThemeId::SolPolyDark ||
                                              deckDef.legacyId == DeckThemeId::ScoundrelLowPoly ||
                                              deckDef.legacyId == DeckThemeId::MemoryLowPoly ||
                                              deckDef.legacyId == DeckThemeId::SolPolyClassic ||
                                              deckDef.legacyId == DeckThemeId::SolPolyMobile ||
                                              deckDef.legacyId == DeckThemeId::LowPolyWar ||
                                              deckDef.legacyId == DeckThemeId::SolPolyJumbo);
            if (deckDef.filePath.empty() && !isProceduralBuiltin) {
                webDeckId = deckDef.id;
                needDeckLoad = false;
            }
        }
#endif
        const bool needConditioning = (!deckChanged && (wearChanged || stockChanged || colorModeChanged));
        const bool needDeckWork = (needDeckLoad || needConditioning);

        // Lightweight non-bake theme updates (e.g. PastelTan vector surface or tint/option on flat theme)
        if (!needThemeBake) {
            if (tintChanged) {
                bg.setTableTint(s.tableTint);
            }
            if (optionChanged || (!themeDef.options.empty() && board.tableThemeOption() != resolvedThemeOption)) {
                board.setTableThemeOption(resolvedThemeOption);
                bg.setThemeOption(resolvedThemeOption);
            }
            if (themeChanged) {
                bg.clearCustomEatsTheme();
                board.setTableTheme((themeDef.legacyId != TableThemeId::Count) ? themeDef.legacyId : s.tableTheme);
                board.setTableThemeSlug(themeDef.id);
                foley.setSurfaceMaterialFromTheme(themeDef.id);
                bg.invalidateCache();
            }
        }

        // If nothing heavy changed (e.g., Display / Audio / Game / Lighting / Card Back / Corners / Deviation),
        // apply instantly with zero deck/theme reloads and no loading dialog!
        if (!needThemeBake && !needDeckWork) {
            if (deckSeedChanged || backSeedChanged) {
                cache.setLowPolySeed(s.lowPolySeed);
            }
            cache.setCustomCardBackConfig(s.customCardBack);
            cache.setAnimateCardBacks(s.animateCardBacks);
            cache.setAnimateCardStyles(s.animateCardStyles);
            if (cardBackChanged) {
                cache.setActiveCardBack(s.cardBackId);
            }
#if defined(__EMSCRIPTEN__)
            if (!webDeckId.empty()) {
                EM_ASM({
                    if (window.loadDeckByName) {
                        window.loadDeckByName(UTF8ToString($0));
                    }
                }, webDeckId.c_str());
            }
#endif
            return;
        }

        // Context-aware async loader: runs ONLY what actually changed!
        startAsyncSettingsApply(
            s, themeDef, resolvedThemeOption,
            hasDeckDef, deckDef, resolvedDeckTheme,
            needThemeBake, needDeckLoad, needConditioning,
            deckSeedChanged || backSeedChanged, webDeckId
        );
    }

    void startAsyncSettingsApply(
        const AppSettings& targetSettings,
        const TableThemeDef& themeDef,
        const std::string& resolvedThemeOption,
        bool hasDeckDef,
        const CardTextureCache::DeckDef& deckDef,
        DeckThemeId resolvedDeckTheme,
        bool needThemeBake,
        bool needDeckLoad,
        bool needConditioning,
        bool updateSeed,
        const std::string& webDeckId
    ) {
        auto& cache = CardTextureCache::instance();
        auto& bg = ProceduralBackgroundSystem::instance();

        asyncManager.stopWorker();
        asyncManager.resetState();

        // Snapshot live state for clean cancellation rollback
        asyncManager.presetPrevTheme = board.tableTheme();
        asyncManager.presetPrevThemeSlug = board.tableThemeSlug();
        asyncManager.presetPrevTint = bg.tableTint();
        asyncManager.presetPrevOption = bg.themeOption();
        asyncManager.presetPrevLowPolySeed = cache.lowPolySeed();

        asyncManager.presetTargetSettings = targetSettings;
        asyncManager.presetTargetSettings.tableThemeOption = resolvedThemeOption;
        asyncManager.presetHasThemeBake = needThemeBake;
        asyncManager.presetHasDeckWork = (needDeckLoad || needConditioning);
        asyncManager.presetWebDeckId = webDeckId;
        asyncManager.targetTheme = (themeDef.legacyId != TableThemeId::Count) ? themeDef.legacyId : TableThemeId::PaintedWood;
        asyncManager.targetThemeSlug = themeDef.id;

        if (needThemeBake) {
            bg.setTableTint(targetSettings.tableTint);
            bg.setThemeOption(resolvedThemeOption);
        }
        if (updateSeed) {
            cache.setLowPolySeed(targetSettings.lowPolySeed);
        }
        if (needConditioning) {
            asyncManager.stagingDeck = CardTextureCache::StagingDeck{};
            asyncManager.stagingDeck.hasNewBase = false;
            asyncManager.stagingDeck.theme = cache.currentDeckTheme();
            asyncManager.stagingDeck.deckId = cache.currentDeckId();
            asyncManager.stagingDeck.cardW = cache.cardWidth();
            asyncManager.stagingDeck.cardH = cache.cardHeight();
        }

        asyncManager.opType = AsyncOp::SettingsApply;
        if (needThemeBake && (needDeckLoad || needConditioning)) {
            asyncManager.dialogTitle = "LOADING CONTENT...";
            asyncManager.dialogInitialStatus = "Updating table surface and card deck...";
        } else if (needThemeBake) {
            asyncManager.dialogTitle = "LOADING BACKGROUND THEME";
            asyncManager.dialogInitialStatus = "Synthesizing table surface: " + themeDef.name + "...";
        } else if (needDeckLoad) {
            asyncManager.dialogTitle = "LOADING CARD DECK";
            asyncManager.dialogInitialStatus = "Loading " + (hasDeckDef ? deckDef.name : std::string(CardTextureCache::deckThemeName(resolvedDeckTheme))) + "...";
        } else {
            asyncManager.dialogTitle = "CONDITIONING PLAYING CARDS";
            asyncManager.dialogInitialStatus = "Synthesizing physical paper stock & wear...";
        }
        asyncManager.dialogCancellable = true;
        asyncManager.silent = false;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.05;
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = asyncManager.dialogInitialStatus;
        }

        const float curW = static_cast<float>(width);
        const float curH = static_cast<float>(height);
        const CardWearLevel wear = targetSettings.cardWear;
        const CardStock stock = targetSettings.cardStock;
        const CardColorMode colorMode = targetSettings.cardColorMode;

        auto runWork = [this, themeDef, curW, curH, needThemeBake, needDeckLoad, needConditioning, hasDeckDef, deckDef, resolvedDeckTheme, wear, stock, colorMode]() {
            const float themeEnd = (needThemeBake && (needDeckLoad || needConditioning)) ? 0.40f : 1.0f;
            const float deckStart = needThemeBake ? themeEnd : 0.0f;

            if (needThemeBake) {
                bool ok = ProceduralBackgroundSystem::instance().prebakeThemeDef(
                    themeDef, curW, curH,
                    eatsbits::ui::LightSource2D{curW * 0.5f, -200.0f, 1.0f},
                    [this, themeEnd](float p, const std::string& msg) -> bool {
                        asyncManager.progress.store(p * themeEnd);
                        {
                            std::lock_guard<std::mutex> lock(asyncManager.mutex);
                            asyncManager.statusText = msg;
                        }
                        return !asyncManager.cancelRequested.load();
                    }
                );
                if (!ok || asyncManager.cancelRequested.load()) {
                    asyncManager.isBusy.store(false);
                    return;
                }
                asyncManager.themeReady = true;
            }

            if (needDeckLoad) {
                auto deckProgress = [this, deckStart](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(deckStart + p * (1.0f - deckStart));
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return !asyncManager.cancelRequested.load();
                };
                bool ok = hasDeckDef
                    ? CardTextureCache::instance().loadStagedDeckByDef(
                          asyncManager.stagingDeck, deckDef, wear, stock,
                          CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH, deckProgress, colorMode)
                    : CardTextureCache::instance().loadStagedDeckTheme(
                          asyncManager.stagingDeck, resolvedDeckTheme, wear, stock,
                          CardTextureCache::kDefaultCardW, CardTextureCache::kDefaultCardH, deckProgress, colorMode);
                if (!ok || asyncManager.cancelRequested.load()) {
                    asyncManager.isBusy.store(false);
                    return;
                }
                asyncManager.stagingDeckReady = true;
            } else if (needConditioning) {
                bool ok = CardTextureCache::instance().bakeStagedConditioning(
                    asyncManager.stagingDeck, wear, stock,
                    [this, deckStart](float p, const std::string& msg) -> bool {
                        asyncManager.progress.store(deckStart + p * (1.0f - deckStart));
                        {
                            std::lock_guard<std::mutex> lock(asyncManager.mutex);
                            asyncManager.statusText = msg;
                        }
                        return !asyncManager.cancelRequested.load();
                    },
                    colorMode
                );
                if (!ok || asyncManager.cancelRequested.load()) {
                    asyncManager.isBusy.store(false);
                    return;
                }
                asyncManager.stagingDeckReady = true;
            }

            if (!asyncManager.cancelRequested.load()) {
                asyncManager.settingsApplyReady = true;
            }
            asyncManager.isBusy.store(false);
        };

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        asyncManager.debounceSeconds = 0.0;
        asyncManager.deferredSyncWork = std::move(runWork);
        asyncManager.deferredSyncPainted = false;
#else
        asyncManager.workerThread = std::thread(std::move(runWork));
#endif
    }

    void startAsyncDisplayRerender(const std::string& title = "RE-RENDERING DISPLAY") {
        auto& bg = ProceduralBackgroundSystem::instance();
        const float curW = static_cast<float>(width);
        const float curH = static_cast<float>(height);
        if (curW <= 0.0f || curH <= 0.0f ||
            !bg.needsResizeBake(board.tableThemeSlug(), board.tableTheme(), curW, curH)) {
            bg.setDeferSynchronousBake(false);
            return;
        }
        if (asyncManager.isBusy.load() || asyncManager.opType != AsyncOp::None) {
            // Another async task is in flight; keep display rerender queued until it finishes
            pendingDisplayRerender = true;
            displayRerenderSettleTimer = 0.0f;
            return;
        }

        asyncManager.stopWorker();
        asyncManager.resetState();
        bg.setDeferSynchronousBake(true);

        asyncManager.opType = AsyncOp::DisplayResize;
        asyncManager.dialogTitle = title.empty() ? "RE-RENDERING DISPLAY" : title;
        asyncManager.dialogInitialStatus = "Re-rendering scene for new display size...";
        asyncManager.dialogCancellable = false;
        asyncManager.silent = false;
        asyncManager.startTime = glfwGetTime();
        asyncManager.debounceSeconds = 0.0; // Show immediately so user knows display is re-rendering
        asyncManager.progress.store(-1.0f); // Indeterminate bar until progress reports
        asyncManager.isBusy.store(true);
        {
            std::lock_guard<std::mutex> lock(asyncManager.mutex);
            asyncManager.statusText = asyncManager.dialogInitialStatus;
        }

        const std::string slug = board.tableThemeSlug();
        const TableThemeId legacyTheme = board.tableTheme();

        auto runResizeWork = [this, slug, legacyTheme, curW, curH]() {
            bool ok = ProceduralBackgroundSystem::instance().prebakeCurrentSurface(
                slug, legacyTheme, curW, curH,
                eatsbits::ui::LightSource2D{curW * 0.5f, -200.0f, 1.0f},
                [this](float p, const std::string& msg) -> bool {
                    asyncManager.progress.store(p);
                    {
                        std::lock_guard<std::mutex> lock(asyncManager.mutex);
                        asyncManager.statusText = msg;
                    }
                    return true;
                }
            );
            asyncManager.displayResizeReady = ok;
            asyncManager.isBusy.store(false);
        };

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
        asyncManager.deferredSyncWork = std::move(runResizeWork);
        asyncManager.deferredSyncPainted = false;
#else
        asyncManager.workerThread = std::thread(std::move(runResizeWork));
#endif
    }

    bool syncDeckAndConditioning(const AppSettings& s, bool silent, const std::function<void()>& beforeLoad = {}) {
        auto& cache = CardTextureCache::instance();
        const auto& decks = cache.availableDecks();
        const size_t dIdx = cache.findDeckIndex(s.deckSlug, s.deckTheme);
        const bool hasDeckDef = (dIdx < decks.size());
        const DeckThemeId resolvedDeckTheme = hasDeckDef ? decks[dIdx].legacyId : s.deckTheme;
        const std::string targetDeckId = hasDeckDef ? decks[dIdx].id : s.deckSlug;

        const bool deckUsesSeed = cache.deckSupportsSeed(targetDeckId, resolvedDeckTheme);
        const bool backUsesSeed = cache.cardBackSupportsSeed(s.cardBackId);
        bool deckSeedChanged = deckUsesSeed && (s.lowPolySeed != cache.loadedLowPolySeed());
        bool backSeedChanged = backUsesSeed && (s.lowPolySeed != cache.lowPolySeed());
        if (deckSeedChanged || backSeedChanged) {
            cache.setLowPolySeed(s.lowPolySeed);
        }
        bool deckChanged = deckSeedChanged || ((!targetDeckId.empty())
            ? (targetDeckId != cache.currentDeckId())
            : (resolvedDeckTheme != cache.currentDeckTheme()));
        bool wearChanged = (s.cardWear != cache.cardWearLevel());
        bool stockChanged = (s.cardStock != cache.cardStock());
        bool colorModeChanged = (s.cardColorMode != cache.cardColorMode());
        bool cardBackChanged = (s.cardBackId != cache.currentCardBackId());
        cache.setCardStyle(s.cardStyleId, s.cardStyleOption);

        if (deckChanged) {
            if (beforeLoad) beforeLoad();
            if (hasDeckDef) {
                startAsyncDeckDef(decks[dIdx], s.cardWear, s.cardStock, silent, s.cardColorMode);
            } else {
                startAsyncDeckTheme(resolvedDeckTheme, s.cardWear, s.cardStock, silent, s.cardColorMode);
            }
            return true;
        }
        if (wearChanged || stockChanged || colorModeChanged) {
            if (beforeLoad) beforeLoad();
            startAsyncConditioning(s.cardWear, s.cardStock, silent, s.cardColorMode);
            return true;
        }
        if (cardBackChanged) {
            cache.setActiveCardBack(s.cardBackId);
        }
        return false;
    }

    void checkStartupSettingsLoad() {
        effectiveSettings_ = SettingsManager::instance().resolveForGame(activeGameId());
        const AppSettings& s = effectiveSettings_;
        auto& cache = CardTextureCache::instance();

        const bool deckUsesSeed = cache.deckSupportsSeed(s.deckSlug, s.deckTheme);
        const bool backUsesSeed = cache.cardBackSupportsSeed(s.cardBackId);
        bool deckSeedChanged = deckUsesSeed && (s.lowPolySeed != cache.lowPolySeed());
        bool backSeedChanged = backUsesSeed && (s.lowPolySeed != cache.lowPolySeed());
        if (deckSeedChanged || backSeedChanged) {
            cache.setLowPolySeed(s.lowPolySeed);
        }
        bool deckChanged = deckSeedChanged || ((!s.deckSlug.empty())
            ? (s.deckSlug != cache.currentDeckId())
            : (s.deckTheme != cache.currentDeckTheme()));
        bool wearChanged = (s.cardWear != cache.cardWearLevel());
        bool stockChanged = (s.cardStock != cache.cardStock());
        bool colorModeChanged = (s.cardColorMode != cache.cardColorMode());
        bool cardBackChanged = (s.cardBackId != cache.currentCardBackId());
        cache.setCardStyle(s.cardStyleId, s.cardStyleOption);

        if (deckChanged) {
            const auto& decks = cache.availableDecks();
            size_t dIdx = cache.findDeckIndex(s.deckSlug, s.deckTheme);
            if (dIdx < decks.size()) {
                startAsyncDeckDef(decks[dIdx], s.cardWear, s.cardStock, false, s.cardColorMode);
            } else {
                startAsyncDeckTheme(s.deckTheme, s.cardWear, s.cardStock, false, s.cardColorMode);
            }
        } else if (wearChanged || stockChanged || colorModeChanged) {
            startAsyncConditioning(s.cardWear, s.cardStock, false, s.cardColorMode);
        } else if (cardBackChanged) {
            cache.setActiveCardBack(s.cardBackId);
        }
    }

    void toggleFullscreen() noexcept {
        setFullscreen(!isFullscreen);
    }

    void setFullscreen(bool enable) noexcept {
        if (!window) return;
        if (isFullscreen == enable) return;
        isFullscreen = enable;

#if defined(__EMSCRIPTEN__)
        if (enable) {
            EM_ASM({
                var el = document.getElementById('canvas-container') || document.documentElement;
                if (el.requestFullscreen) {
                    el.requestFullscreen();
                } else if (el.webkitRequestFullscreen) {
                    el.webkitRequestFullscreen();
                }
            });
        } else {
            EM_ASM({
                if (document.exitFullscreen) {
                    document.exitFullscreen();
                } else if (document.webkitExitFullscreen) {
                    document.webkitExitFullscreen();
                }
            });
        }
#elif defined(_WIN32)
        HWND hwnd = glfwGetWin32Window(window);
        if (hwnd) {
            if (enable) {
                LONG style = GetWindowLong(hwnd, GWL_STYLE);
                if (!hasSavedWindowState) {
                    savedWindowStyle = style;
                    RECT rect{};
                    if (GetWindowRect(hwnd, &rect)) {
                        savedWindowX = rect.left;
                        savedWindowY = rect.top;
                        savedWindowW = rect.right - rect.left;
                        savedWindowH = rect.bottom - rect.top;
                    }
                    hasSavedWindowState = true;
                }

                int posX = 0;
                int posY = 0;
                int screenWidth = GetSystemMetrics(SM_CXSCREEN);
                int screenHeight = GetSystemMetrics(SM_CYSCREEN);

                HMONITOR hMonitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                if (hMonitor) {
                    MONITORINFO mi{};
                    mi.cbSize = sizeof(mi);
                    if (GetMonitorInfoW(hMonitor, &mi)) {
                        posX = mi.rcMonitor.left;
                        posY = mi.rcMonitor.top;
                        screenWidth = mi.rcMonitor.right - mi.rcMonitor.left;
                        screenHeight = mi.rcMonitor.bottom - mi.rcMonitor.top;
                    }
                }

                LONG newStyle = (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_VISIBLE;
                SetWindowLong(hwnd, GWL_STYLE, newStyle);
                SetWindowPos(hwnd, HWND_TOP, posX, posY, screenWidth, screenHeight,
                             SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            } else {
                LONG restoreStyle = (savedWindowStyle != 0) ? savedWindowStyle : (WS_OVERLAPPEDWINDOW | WS_VISIBLE);
                SetWindowLong(hwnd, GWL_STYLE, restoreStyle);
                SetWindowPos(hwnd, HWND_TOP, savedWindowX, savedWindowY, savedWindowW, savedWindowH,
                             SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
                ShowWindow(hwnd, SW_RESTORE);
            }

            int winW = 0, winH = 0;
            glfwGetWindowSize(window, &winW, &winH);
            if (winW > 0 && winH > 0) {
                width = static_cast<uint32_t>(winW);
                height = static_cast<uint32_t>(winH);
                renderer.resize(width, height);
                board.computeLayout(static_cast<float>(width), static_cast<float>(height), true);
            }
        }
#else
        if (enable) {
            glfwGetWindowPos(window, &savedWindowX, &savedWindowY);
            glfwGetWindowSize(window, &savedWindowW, &savedWindowH);
            hasSavedWindowState = true;
            GLFWmonitor* monitor = glfwGetPrimaryMonitor();
            if (monitor) {
                const GLFWvidmode* mode = glfwGetVideoMode(monitor);
                if (mode) {
                    glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
                }
            }
        } else {
            glfwSetWindowMonitor(window, nullptr, savedWindowX, savedWindowY, savedWindowW, savedWindowH, 0);
        }
        int winW = 0, winH = 0;
        glfwGetWindowSize(window, &winW, &winH);
        if (winW > 0 && winH > 0) {
            width = static_cast<uint32_t>(winW);
            height = static_cast<uint32_t>(winH);
            renderer.resize(width, height);
            board.computeLayout(static_cast<float>(width), static_cast<float>(height), true);
        }
#endif
        foley.triggerSound(FoleySound::WoodClick, 0.65f);
    }

#if defined(_WIN32)
    static std::filesystem::path resolveScreenshotOutputDir() {
        std::error_code ec;
        wchar_t exeBuf[MAX_PATH] = {};
        std::filesystem::path exeDir;
        if (GetModuleFileNameW(nullptr, exeBuf, MAX_PATH) > 0) {
            exeDir = std::filesystem::path(exeBuf).parent_path();
        } else {
            exeDir = std::filesystem::current_path(ec);
        }

        auto findDocsScreenshots = [&](std::filesystem::path startDir) -> std::filesystem::path {
            std::filesystem::path cur = std::move(startDir);
            for (int depth = 0; depth < 6 && !cur.empty(); ++depth) {
                const std::filesystem::path docsDir = cur / "docs";
                if (std::filesystem::is_directory(docsDir, ec)) {
                    if (std::filesystem::is_directory(docsDir / "screenshots", ec) ||
                        std::filesystem::is_directory(docsDir / ".vitepress", ec) ||
                        std::filesystem::exists(cur / "CMakeLists.txt", ec)) {
                        const std::filesystem::path out = docsDir / "screenshots";
                        std::filesystem::create_directories(out, ec);
                        return out;
                    }
                }
                const std::filesystem::path parent = cur.parent_path();
                if (parent == cur) break;
                cur = parent;
            }
            return {};
        };

        std::filesystem::path outDir = findDocsScreenshots(exeDir);
        if (outDir.empty()) {
            outDir = findDocsScreenshots(std::filesystem::current_path(ec));
        }
        if (outDir.empty()) {
            outDir = exeDir / "screenshots";
            std::filesystem::create_directories(outDir, ec);
        }
        return outDir;
    }

    static std::string slugifyScreenshotName(const std::string& raw) {
        std::string out;
        out.reserve(raw.size());
        bool prevDash = false;
        for (unsigned char ch : raw) {
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
                out.push_back(static_cast<char>(std::tolower(ch)));
                prevDash = false;
            } else {
                if (!prevDash && !out.empty()) {
                    out.push_back('-');
                    prevDash = true;
                }
            }
        }
        while (!out.empty() && out.back() == '-') {
            out.pop_back();
        }
        return out;
    }

    static bool writeJpegWic(const std::filesystem::path& outPath,
                             uint32_t width,
                             uint32_t height,
                             const uint8_t* rgbaPixels,
                             float quality = 0.88f) {
        if (!rgbaPixels || width == 0 || height == 0) return false;

        const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        const bool shouldUninit = (hrInit == S_OK || hrInit == S_FALSE);
        if (FAILED(hrInit) && hrInit != RPC_E_CHANGED_MODE) {
            return false;
        }

        IWICImagingFactory* factory = nullptr;
        IWICStream* stream = nullptr;
        IWICBitmapEncoder* encoder = nullptr;
        IWICBitmapFrameEncode* frame = nullptr;
        IPropertyBag2* props = nullptr;

        auto cleanup = [&]() {
            if (props) props->Release();
            if (frame) frame->Release();
            if (encoder) encoder->Release();
            if (stream) stream->Release();
            if (factory) factory->Release();
            if (shouldUninit) CoUninitialize();
        };

        HRESULT hr = CoCreateInstance(
            CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory));
        if (FAILED(hr) || !factory) { cleanup(); return false; }

        hr = factory->CreateStream(&stream);
        if (FAILED(hr) || !stream) { cleanup(); return false; }

        hr = stream->InitializeFromFilename(outPath.c_str(), GENERIC_WRITE);
        if (FAILED(hr)) { cleanup(); return false; }

        hr = factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder);
        if (FAILED(hr) || !encoder) { cleanup(); return false; }

        hr = encoder->Initialize(stream, WICBitmapEncoderNoCache);
        if (FAILED(hr)) { cleanup(); return false; }

        hr = encoder->CreateNewFrame(&frame, &props);
        if (FAILED(hr) || !frame) { cleanup(); return false; }

        if (props) {
            PROPBAG2 option{};
            wchar_t propName[] = L"ImageQuality";
            option.pstrName = propName;
            VARIANT varValue;
            VariantInit(&varValue);
            varValue.vt = VT_R4;
            varValue.fltVal = std::clamp(quality, 0.1f, 1.0f);
            props->Write(1, &option, &varValue);
            VariantClear(&varValue);
        }

        hr = frame->Initialize(props);
        if (FAILED(hr)) { cleanup(); return false; }

        hr = frame->SetSize(width, height);
        if (FAILED(hr)) { cleanup(); return false; }

        WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat24bppBGR;
        hr = frame->SetPixelFormat(&pixelFormat);
        if (FAILED(hr)) { cleanup(); return false; }

        const uint32_t stride = width * 3u;
        std::vector<uint8_t> bgr(static_cast<size_t>(stride) * height);
        const size_t pixelCount = static_cast<size_t>(width) * height;
        for (size_t i = 0; i < pixelCount; ++i) {
            bgr[i * 3 + 0] = rgbaPixels[i * 4 + 2];
            bgr[i * 3 + 1] = rgbaPixels[i * 4 + 1];
            bgr[i * 3 + 2] = rgbaPixels[i * 4 + 0];
        }

        hr = frame->WritePixels(height, stride, static_cast<UINT>(bgr.size()), bgr.data());
        if (FAILED(hr)) { cleanup(); return false; }

        hr = frame->Commit();
        if (FAILED(hr)) { cleanup(); return false; }

        hr = encoder->Commit();
        cleanup();
        return SUCCEEDED(hr);
    }

    void requestScreenshotCapture() {
        constexpr uint32_t kShotW = 1080u;
        constexpr uint32_t kShotH = 720u;
        if (isFullscreen) {
            setFullscreen(false);
        }
        if (window) {
            glfwSetWindowSize(window, static_cast<int>(kShotW), static_cast<int>(kShotH));
        }
        width = kShotW;
        height = kShotH;
        renderer.resize(width, height);
        board.computeLayout(static_cast<float>(width), static_cast<float>(height));
        for (int i = 0; i < 60; ++i) {
            board.updateAnimations(1.0f / 60.0f);
        }
        pendingDisplayRerender = false;
        displayRerenderSettleTimer = 0.0f;
        ProceduralBackgroundSystem::instance().setDeferSynchronousBake(false);
        pendingScreenshotCapture = true;
        pendingScreenshotSettleFrames = 2;
    }
#endif

    void triggerAction(int btnId) {
        if (btnId != BtnHint) {
            hintHighlight.active = false;
        }
        switch (btnId) {
            case BtnNewDeal:
                autoPlayController.stop();
                autoCascadeActive = false;
                if (board.isVictory() && !victoryGather.active) {
                    beginVictoryGather(false);
                    if (SettingsManager::instance().settings().guaranteeSolvable) {
                        pendingGatherSeedReady = false;
                        startAsyncSolvableDeal(board.activeGameDef(), 0, true);
                    } else {
                        uint32_t nextSeed = board.seed() + 1u;
                        if (SettingsManager::instance().settings().randomizeOnNewDeal) {
                            nextSeed = generateRandomSeed();
                        }
                        if (!board.isLayoutLocked()) {
                            nextSeed = findFilteredSeedForBoard(nextSeed, false);
                        }
                        pendingGatherSeed = nextSeed;
                        pendingGatherSeedReady = true;
                    }
                    break;
                }
                if (SettingsManager::instance().settings().guaranteeSolvable) {
                    startAsyncSolvableDeal(board.activeGameDef());
                    break;
                }
                {
                    uint32_t nextSeed = board.seed() + 1u;
                    if (SettingsManager::instance().settings().randomizeOnNewDeal) {
                        nextSeed = generateRandomSeed();
                    }
                    if (!board.isLayoutLocked()) {
                        nextSeed = findFilteredSeedForBoard(nextSeed, false);
                    }
                    applyNewDealWithAnimation(nextSeed, board.activeGameDef(), false);
                }
                break;
            case BtnSolvableDeal:
                autoPlayController.stop();
                autoCascadeActive = false;
                startAsyncSolvableDeal(board.activeGameDef());
                break;
            case BtnRestart:
                autoPlayController.stop();
                autoCascadeActive = false;
                {
                    const auto& def = board.activeGameDef();
                    const std::string ns = CampaignStore::resolveNamespace(def.seriesId, def.id);
                    CampaignStore::instance().restoreRunRoomSnapshot(ns);
                }
                board.restartDeal();
                SessionManager::instance().clearSession();
                foley.triggerSound(FoleySound::Deal, 0.85f);
                break;
            case BtnVariantPrev: {
                autoPlayController.stop();
                autoCascadeActive = false;
                const auto& favs = SettingsManager::instance().settings().favorites;
                if (!favs.empty()) {
                    std::string curId = board.activeGameDef().id;
                    if (curId.empty()) {
                        const auto* def = GameRegistry::instance().findByVariant(board.variant());
                        if (def) curId = def->id;
                    }
                    int curIdx = -1;
                    for (int i = 0; i < static_cast<int>(favs.size()); ++i) {
                        if (favs[i] == curId) { curIdx = i; break; }
                    }
                    int prevIdx = (curIdx <= 0) ? (static_cast<int>(favs.size()) - 1) : (curIdx - 1);
                    const auto* targetDef = GameRegistry::instance().findById(favs[prevIdx]);
                    if (targetDef) {
                        if (SettingsManager::instance().settings().guaranteeSolvable) {
                            startAsyncSolvableDeal(*targetDef);
                        } else {
                            board.newDeal(board.seed(), *targetDef);
                            syncBoardLayoutFilterStats(true);
                            board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                            recordCurrentDealToSeedHistory();
                            SettingsManager::instance().settings().variant = targetDef->nativeVariant;
                            SettingsManager::instance().settings().lastGameId = targetDef->id;
                            SettingsManager::instance().save();
                            applyEffectiveSettings(true);
                            SessionManager::instance().clearSession();
                            foley.triggerSound(FoleySound::Deal, 0.85f);
                        }
                    }
                }
                break;
            }
            case BtnVariantNext: {
                autoPlayController.stop();
                autoCascadeActive = false;
                const auto& favs = SettingsManager::instance().settings().favorites;
                if (!favs.empty()) {
                    std::string curId = board.activeGameDef().id;
                    if (curId.empty()) {
                        const auto* def = GameRegistry::instance().findByVariant(board.variant());
                        if (def) curId = def->id;
                    }
                    int curIdx = -1;
                    for (int i = 0; i < static_cast<int>(favs.size()); ++i) {
                        if (favs[i] == curId) { curIdx = i; break; }
                    }
                    int nextIdx = (curIdx < 0 || curIdx + 1 >= static_cast<int>(favs.size())) ? 0 : (curIdx + 1);
                    const auto* targetDef = GameRegistry::instance().findById(favs[nextIdx]);
                    if (targetDef) {
                        if (SettingsManager::instance().settings().guaranteeSolvable) {
                            startAsyncSolvableDeal(*targetDef);
                        } else {
                            board.newDeal(board.seed(), *targetDef);
                            syncBoardLayoutFilterStats(true);
                            board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                            recordCurrentDealToSeedHistory();
                            SettingsManager::instance().settings().variant = targetDef->nativeVariant;
                            SettingsManager::instance().settings().lastGameId = targetDef->id;
                            SettingsManager::instance().save();
                            applyEffectiveSettings(true);
                            SessionManager::instance().clearSession();
                            foley.triggerSound(FoleySound::Deal, 0.85f);
                        }
                    }
                }
                break;
            }
            case BtnGameTitlePill:
            case BtnVariant: {
                sandboxLayoutPickerMode = false;
                std::string curId = board.activeGameDef().id;
                if (curId.empty()) {
                    const auto* def = GameRegistry::instance().findByVariant(board.variant());
                    if (def) curId = def->id;
                }
                gameBrowserDialog.open(curId);
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                break;
            }
            case BtnRollSeed: {
                autoPlayController.stop();
                autoCascadeActive = false;
                if (SettingsManager::instance().settings().guaranteeSolvable) {
                    startAsyncSolvableDeal(board.activeGameDef());
                    break;
                }
                uint32_t nextSeed = generateRandomSeed();
                if (!board.isLayoutLocked()) {
                    nextSeed = findFilteredSeedForBoard(nextSeed, false);
                }
                if (!board.activeGameDef().id.empty()) {
                    board.newDeal(nextSeed, board.activeGameDef());
                } else {
                    board.newDeal(nextSeed, board.variant());
                }
                syncBoardLayoutFilterStats(true);
                board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                recordCurrentDealToSeedHistory();
                SettingsManager::instance().settings().lastSeed = nextSeed;
                SettingsManager::instance().save();
                SessionManager::instance().clearSession();
                foley.triggerSound(FoleySound::Deal, 0.9f);
                break;
            }
            case BtnTheme: {
                const auto& themes = ProceduralBackgroundSystem::instance().availableThemes();
                if (!themes.empty()) {
                    const auto& s = SettingsManager::instance().settings();
                    size_t curIdx = ProceduralBackgroundSystem::instance().findThemeIndex(s.tableThemeSlug, s.tableTheme);
                    size_t nextIdx = (curIdx + 1u) % themes.size();
                    startAsyncTableTheme(themes[nextIdx]);
                }
                foley.triggerSound(FoleySound::Flip, 0.8f);
                break;
            }
            case BtnDeck: {
                auto& cache = CardTextureCache::instance();
                const auto& decks = cache.availableDecks();
                if (!decks.empty()) {
                    size_t curIdx = cache.findDeckIndex(cache.currentDeckId(), cache.currentDeckTheme());
                    size_t nextIdx = (curIdx + 1u) % decks.size();
                    startAsyncDeckDef(decks[nextIdx], cache.cardWearLevel(), cache.cardStock());
                }
                foley.triggerSound(FoleySound::Flip, 0.7f);
                break;
            }
            case BtnUndo:
                commitClickDrag();
                autoCascadeActive = false;
                if (autoPlayController.isAutoFinishMode() && autoPlayController.isActive()) {
                    autoPlayController.stop();
                }
                if (autoPlayController.isHistoryMode()) {
                    autoPlayController.stepBackward(board, &foley);
                } else if (board.undo()) {
                    ++dealStats.undos;
                    dealStats.flags |= StatsFlag_UsedUndo;
                    autoFinishSuppressedSeed = board.seed();
                    autoFinishSuppressedMoveCount = board.moveCount();
                    autoFinishDelayTimer = 0.0f;
                    foley.triggerSound(FoleySound::Deal, 0.75f);
                }
                break;
            case BtnRedo:
                commitClickDrag();
                autoCascadeActive = false;
                if (autoPlayController.isHistoryMode()) {
                    autoPlayController.stepForward(board, &foley);
                } else if (board.redo()) {
                    foley.triggerSound(FoleySound::Deal, 0.75f);
                }
                break;
            case BtnHint: {
                ++dealStats.hints;
                dealStats.flags |= StatsFlag_UsedHint;
                HintMove hm = board.findBestHint();
                if (hm.valid) {
                    const auto& piles = board.piles();
                    if (hm.fromPile < piles.size() && hm.toPile < piles.size()) {
                        const auto& sp = piles[hm.fromPile];
                        const auto& dp = piles[hm.toPile];
                        float sx = sp.x + board.cardWidth() * 0.5f;
                        float sy = sp.y + board.cardHeight() * 0.5f;
                        if (hm.cardIndex < sp.cards.size()) {
                            sx = sp.cards[hm.cardIndex].x + board.cardWidth() * 0.5f;
                            sy = sp.cards[hm.cardIndex].y + board.cardHeight() * 0.5f;
                        }
                        float dx = dp.x + board.cardWidth() * 0.5f;
                        float dy = dp.y + board.cardHeight() * 0.5f;
                        if (!dp.cards.empty()) {
                            dx = dp.cards.back().x + board.cardWidth() * 0.5f;
                            dy = dp.cards.back().y + board.cardHeight() * 0.5f;
                        }
                        ThemePalette hpal = getPalette(board.tableTheme());
                        hintHighlight.active = true;
                        hintHighlight.fromPile = hm.fromPile;
                        hintHighlight.cardIndex = hm.cardIndex;
                        hintHighlight.toPile = hm.toPile;
                        hintHighlight.age = 0.0f;
                        hintHighlight.duration = 1.45f;
                        hintMoveCount = board.moveCount();
                        magicParticles.spawnArcTrail(sx, sy, dx, dy, hpal.accentR, hpal.accentG, hpal.accentB,
                                                     board.cardWidth(), 0.12f, true);
                    }
                } else {
                    foley.triggerSound(FoleySound::Flip, 0.5f);
                }
                break;
            }
            case BtnAutoPlay:
                if (autoPlayController.isActive()) {
                    autoPlayController.stop();
                } else {
                    dealStats.flags |= StatsFlag_UsedAutoPlay;
                    autoPlayController.start(board);
                }
                foley.triggerSound(FoleySound::Deal, 0.8f);
                break;
            case BtnPlayRestart:
                autoPlayController.restart(board, &foley);
                break;
            case BtnStepBack:
                autoPlayController.stepBackward(board, &foley);
                break;
            case BtnPlayPause:
                autoPlayController.togglePlayPause(&board);
                break;
            case BtnStepFwd:
                autoPlayController.stepForward(board, &foley);
                break;
            case BtnJumpEnd:
                autoPlayController.jumpToEnd(board, &foley);
                break;
            case BtnSpeedToggle:
                autoPlayController.cycleSpeed();
                if (autoPlayController.isActive()) {
                    auto& prof = SettingsManager::instance().settings().autoPlayProfile(autoPlayController.activeContext());
                    prof.speed = autoPlayController.speed();
                    SettingsManager::instance().save();
                }
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                break;
            case BtnGuidedToggle:
                autoPlayController.toggleGuidedMode();
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                break;
            case BtnRewindBranch:
                autoPlayController.rewindToBranch(board, &foley);
                break;
            case BtnAutoPlayFxToggle: {
                auto& s = SettingsManager::instance().settings();
                auto& prof = s.autoPlayProfile(autoPlayController.activeContext());
                const bool anyOn = prof.fxOutline || prof.fxDim || prof.fxParticles || prof.fxZoomPan || prof.fxRuleNotes;
                if (prof.fxEnabled && anyOn) {
                    prof.fxEnabled = false;
                } else {
                    prof.fxEnabled = true;
                    if (!anyOn) {
                        prof.fxOutline = true;
                        prof.fxDim = true;
                        prof.fxParticles = true;
                        prof.fxZoomPan = true;
                        prof.fxRuleNotes = true;
                    }
                }
                SettingsManager::instance().save();
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                break;
            }
            case BtnAutoPlayFxMenu:
                if (autoPlayFxMenuOpen) {
                    autoPlayFxMenuOpen = false;
                } else {
                    anchorAutoPlayFxMenuToButton();
                    autoPlayFxMenuOpen = true;
                    copyMovesMenuOpen = false;
                    playMenuOpen = false;
                    toolbarConfigOpen = false;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                break;
            case BtnCopyMoves:
                performCopyMoves(0);
                break;
            case BtnCopyMovesMenu:
                if (copyMovesMenuOpen) {
                    copyMovesMenuOpen = false;
                } else {
                    anchorCopyMovesMenuToButton();
                    copyMovesMenuOpen = true;
                    autoPlayFxMenuOpen = false;
                    playMenuOpen = false;
                    toolbarConfigOpen = false;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                break;
            case BtnTakeOver:
                autoPlayFxMenuOpen = false;
                copyMovesMenuOpen = false;
                draggingTransportScrubber = false;
                autoPlayController.stop();
                foley.triggerSound(FoleySound::Deal, 0.75f);
                break;
            case BtnMenuToggle:
                SettingsManager::instance().syncFromGame(board, foley);
                settingsDialog.open(activeGameId(), board.activeGameDef().name);
                foley.triggerSound(FoleySound::Flip, 0.8f);
                break;
            case BtnSeedDialog: {
                const std::string gname = !board.activeGameDef().name.empty()
                    ? board.activeGameDef().name
                    : std::string(SolitaireBoard::variantName(board.variant()));
                seedDialog.open(board.seed(), gname, activeGameId(), board.layoutSeed(), board.hasScriptConfigure());
                foley.triggerSound(FoleySound::Flip, 0.8f);
                break;
            }
            case BtnStatsDialog: {
                const std::string gname = !board.activeGameDef().name.empty()
                    ? board.activeGameDef().name
                    : std::string(SolitaireBoard::variantName(board.variant()));
                statsDialog.open(activeGameId(), gname);
                foley.triggerSound(FoleySound::Flip, 0.8f);
                break;
            }
            case BtnMenuAnchor: {
                int nextAnchor = (static_cast<int>(menuAnchor) + 1) % 4;
                menuAnchor = static_cast<MenuAnchor>(nextAnchor);
                foley.triggerSound(FoleySound::Flip, 0.65f);
                break;
            }
            case BtnCardWear: {
                int nextWear = (static_cast<int>(CardTextureCache::instance().cardWearLevel()) + 1) % static_cast<int>(CardWearLevel::Count);
                startAsyncConditioning(static_cast<CardWearLevel>(nextWear), CardTextureCache::instance().cardStock());
                foley.triggerSound(FoleySound::Flip, 0.7f);
                break;
            }
            case BtnCardStock: {
                int nextStock = (static_cast<int>(CardTextureCache::instance().cardStock()) + 1) % static_cast<int>(CardStock::Count);
                startAsyncConditioning(CardTextureCache::instance().cardWearLevel(), static_cast<CardStock>(nextStock));
                foley.triggerSound(FoleySound::Flip, 0.7f);
                break;
            }
            case BtnCardCorners: {
                int nextStyle = (static_cast<int>(CardTextureCache::instance().cornerStyle()) + 1) % static_cast<int>(CardCornerStyle::Count);
                CardTextureCache::instance().setCornerStyle(static_cast<CardCornerStyle>(nextStyle));
                foley.triggerSound(FoleySound::Flip, 0.75f);
                break;
            }
            case BtnDeviation: {
                float curDev = board.cardDeviation();
                float nextDev = 0.0f;
                if (curDev < 0.10f) nextDev = 0.25f;
                else if (curDev < 0.35f) nextDev = 0.50f;
                else if (curDev < 0.65f) nextDev = 0.75f;
                else if (curDev < 0.90f) nextDev = 1.0f;
                else nextDev = 0.0f;

                board.setCardDeviation(nextDev);
                SettingsManager::instance().settings().cardDeviation = nextDev;
                SettingsManager::instance().save();
                foley.triggerSound(FoleySound::Flip, 0.75f);
                break;
            }
            case BtnSettings:
                SettingsManager::instance().syncFromGame(board, foley);
                settingsDialog.open(activeGameId(), board.activeGameDef().name);
                foley.triggerSound(FoleySound::Flip, 0.8f);
                break;
            case BtnHelp:
                helpOpen = !helpOpen;
                if (!helpOpen) {
                    highlightedHelpZone = -1;
                    helpScroller.reset(0.0f);
                    helpDraggingScrollbar = false;
                }
                foley.triggerSound(FoleySound::Flip, 0.75f);
                break;
            default:
                break;
        }
    }

    void updateAndRender(float fixedDt = 0.0f) {
        glfwPollEvents();
        double now = 0.0;
        float dt = 0.0f;
        if (fixedDt > 0.0f) {
            static double sFixedClock = 0.0;
            sFixedClock += static_cast<double>(fixedDt);
            now = sFixedClock;
            dt = fixedDt;
        } else {
            now = glfwGetTime();
            dt = static_cast<float>(now - lastTime);
            lastTime = now;
        }

        auto screenPan = [&](float x) noexcept -> float {
            return (width > 0) ? std::clamp(((x / static_cast<float>(width)) * 2.0f - 1.0f) * 0.68f, -0.68f, 0.68f) : 0.0f;
        };
        auto screenYNorm = [&](float y) noexcept -> float {
            return (height > 0) ? std::clamp(y / static_cast<float>(height), 0.0f, 1.0f) : 0.55f;
        };

        if (asyncManager.opType != AsyncOp::None || asyncManager.isBusy.load() || loadingDialog.isOpen()) {
            double elapsed = now - asyncManager.startTime;
            if (asyncManager.isBusy.load() && !asyncManager.silent && elapsed >= asyncManager.debounceSeconds && !loadingDialog.isOpen()) {
                loadingDialog.open(
                    asyncManager.dialogTitle,
                    asyncManager.dialogInitialStatus,
                    asyncManager.dialogCancellable
                );
            }

            if (loadingDialog.isOpen()) {
                loadingDialog.setProgress(asyncManager.progress.load());
                {
                    std::lock_guard<std::mutex> lock(asyncManager.mutex);
                    loadingDialog.setStatus(asyncManager.statusText);
                }

                if (loadingDialog.isCancelRequested() && !asyncManager.cancelRequested.load()) {
                    asyncManager.cancelRequested.store(true);
                    loadingDialog.setStatus("Cancelling operation...");
                }
            }

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
            // On single-threaded WASM, let the loading dialog paint for 1 frame before running synchronous work
            if (asyncManager.deferredSyncWork) {
                if (asyncManager.deferredSyncPainted) {
                    auto work = std::move(asyncManager.deferredSyncWork);
                    asyncManager.deferredSyncWork = nullptr;
                    asyncManager.deferredSyncPainted = false;
                    work();
                } else {
                    asyncManager.deferredSyncPainted = true;
                }
            }
#endif

            if (!asyncManager.isBusy.load()) {
                asyncManager.joinWorker();
                bool resetAsyncState = true;

                if (asyncManager.cancelRequested.load()) {
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                    foley.triggerSound(FoleySound::WoodClick, 0.6f);
                    if (asyncManager.opType == AsyncOp::PresetLoad || asyncManager.opType == AsyncOp::SettingsApply) {
                        rollbackPresetPreviewState();
                        if (asyncManager.opType == AsyncOp::SettingsApply && !SettingsManager::instance().hasGameProfile(activeGameId())) {
                            SettingsManager::instance().settings().deckTheme = CardTextureCache::instance().currentDeckTheme();
                            SettingsManager::instance().settings().deckSlug = CardTextureCache::instance().currentDeckId();
                            SettingsManager::instance().settings().cardWear = CardTextureCache::instance().cardWearLevel();
                            SettingsManager::instance().settings().cardStock = CardTextureCache::instance().cardStock();
                            SettingsManager::instance().settings().cardColorMode = CardTextureCache::instance().cardColorMode();
                            SettingsManager::instance().settings().tableTheme = board.tableTheme();
                            SettingsManager::instance().settings().tableThemeSlug = board.tableThemeSlug();
                            SettingsManager::instance().save();
                        }
                    } else if (asyncManager.opType != AsyncOp::SolvableDeal && asyncManager.opType != AsyncOp::DisplayResize) {
                        // Cancelled! Revert settings to active baseline so user isn't stuck on next boot
                        SettingsManager::instance().settings().deckTheme = CardTextureCache::instance().currentDeckTheme();
                        SettingsManager::instance().settings().deckSlug = CardTextureCache::instance().currentDeckId();
                        SettingsManager::instance().settings().cardWear = CardTextureCache::instance().cardWearLevel();
                        SettingsManager::instance().settings().cardStock = CardTextureCache::instance().cardStock();
                        SettingsManager::instance().settings().cardColorMode = CardTextureCache::instance().cardColorMode();
                        SettingsManager::instance().save();
                    }
                } else if (asyncManager.opType == AsyncOp::DisplayResize) {
                    ProceduralBackgroundSystem::instance().setDeferSynchronousBake(false);
                    renderer.invalidateBgTexture();
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                } else if (asyncManager.opType == AsyncOp::SettingsApply && asyncManager.settingsApplyReady) {
                    auto& cache = CardTextureCache::instance();
                    cache.setCustomCardBackConfig(asyncManager.presetTargetSettings.customCardBack);
                    cache.setAnimateCardBacks(asyncManager.presetTargetSettings.animateCardBacks);
                    cache.setAnimateCardStyles(asyncManager.presetTargetSettings.animateCardStyles);
                    cache.setCardStyle(asyncManager.presetTargetSettings.cardStyleId, asyncManager.presetTargetSettings.cardStyleOption);
                    if (asyncManager.stagingDeckReady) {
                        cache.commitStagedDeck(std::move(asyncManager.stagingDeck));
                        cache.setActiveCardBack(asyncManager.presetTargetSettings.cardBackId);
                        if (eatsbits::ui::isGpuBackend(renderer.getBackendType())) {
                            cache.buildGpuAtlas(renderer);
                        }
                    } else {
                        cache.setActiveCardBack(asyncManager.presetTargetSettings.cardBackId);
                    }
                    if (asyncManager.themeReady) {
                        board.setTableTheme(asyncManager.targetTheme);
                        board.setTableThemeSlug(asyncManager.targetThemeSlug);
                        board.setTableThemeOption(asyncManager.presetTargetSettings.tableThemeOption);
                        foley.setSurfaceMaterialFromTheme(asyncManager.targetThemeSlug);
                        renderer.invalidateBgTexture();
                    }
#if defined(__EMSCRIPTEN__)
                    if (!asyncManager.presetWebDeckId.empty()) {
                        EM_ASM({
                            if (window.loadDeckByName) {
                                window.loadDeckByName(UTF8ToString($0));
                            }
                        }, asyncManager.presetWebDeckId.c_str());
                    }
#endif
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                    foley.triggerSound(FoleySound::Shuffle, 0.80f);
                } else if (asyncManager.opType == AsyncOp::SettingsApply) {
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                    rollbackPresetPreviewState();
                    foley.triggerSound(FoleySound::WoodClick, 0.6f);
                } else if (asyncManager.opType == AsyncOp::PresetLoad && asyncManager.presetReady) {
                    auto& cache = CardTextureCache::instance();
                    cache.setCustomCardBackConfig(asyncManager.presetTargetSettings.customCardBack);
                    cache.setAnimateCardBacks(asyncManager.presetTargetSettings.animateCardBacks);
                    cache.setAnimateCardStyles(asyncManager.presetTargetSettings.animateCardStyles);
                    cache.setCardStyle(asyncManager.presetTargetSettings.cardStyleId, asyncManager.presetTargetSettings.cardStyleOption);
                    if (asyncManager.stagingDeckReady) {
                        cache.commitStagedDeck(std::move(asyncManager.stagingDeck));
                        cache.setActiveCardBack(asyncManager.presetTargetSettings.cardBackId);
                        if (eatsbits::ui::isGpuBackend(renderer.getBackendType())) {
                            cache.buildGpuAtlas(renderer);
                        }
                    } else {
                        cache.setActiveCardBack(asyncManager.presetTargetSettings.cardBackId);
                    }
                    if (asyncManager.themeReady) {
                        board.setTableTheme(asyncManager.targetTheme);
                        board.setTableThemeSlug(asyncManager.targetThemeSlug);
                        board.setTableThemeOption(asyncManager.presetTargetSettings.tableThemeOption);
                        foley.setSurfaceMaterialFromTheme(asyncManager.targetThemeSlug);
                        renderer.invalidateBgTexture();
                    } else if (!asyncManager.presetTargetSettings.tableThemeSlug.empty()
                               ? (asyncManager.presetTargetSettings.tableThemeSlug != board.tableThemeSlug())
                               : (asyncManager.presetTargetSettings.tableTheme != board.tableTheme() || !board.tableThemeSlug().empty())) {
                        ProceduralBackgroundSystem::instance().clearCustomEatsTheme();
                        board.setTableTheme(asyncManager.presetTargetSettings.tableTheme);
                        board.setTableThemeSlug(asyncManager.presetTargetSettings.tableThemeSlug);
                        foley.setSurfaceMaterialFromTheme(asyncManager.presetTargetSettings.tableThemeSlug);
                        ProceduralBackgroundSystem::instance().invalidateCache();
                    }
                    commitPresetToSettings(asyncManager.presetId, asyncManager.presetPerGameScope, asyncManager.presetGameId, asyncManager.presetTargetSettings.tableThemeOption);
                    applyEffectiveSettings(false);
#if defined(__EMSCRIPTEN__)
                    if (!asyncManager.presetWebDeckId.empty()) {
                        EM_ASM({
                            if (window.loadDeckByName) {
                                window.loadDeckByName(UTF8ToString($0));
                            }
                        }, asyncManager.presetWebDeckId.c_str());
                    }
#endif
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                    if (settingsDialog.isOpen()) {
                        settingsDialog.syncFromSavedSettings();
                    }
                    foley.triggerSound(FoleySound::Shuffle, 0.85f);
                } else if (asyncManager.opType == AsyncOp::PresetLoad) {
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                    rollbackPresetPreviewState();
                    foley.triggerSound(FoleySound::WoodClick, 0.6f);
                } else if (asyncManager.opType == AsyncOp::SolvableDeal && asyncManager.solvableSeedReady) {
                    const uint32_t solvedSeed = asyncManager.solvableSeed;
                    const SolitaireGameDef solvedDef = asyncManager.solvableDef;
                    const bool solvedSilent = asyncManager.silent;
                    asyncManager.resetState();
                    resetAsyncState = false;
                    if (victoryGather.active || pendingGatherDeal || (screensaverActive && board.isVictory())) {
                        pendingGatherSeed = solvedSeed;
                        pendingGatherSeedReady = true;
                    } else {
                        applyNewDealWithAnimation(solvedSeed, solvedDef, solvedSilent);
                    }
                } else if (asyncManager.opType == AsyncOp::TableTheme && asyncManager.themeReady) {
                    board.setTableTheme(asyncManager.targetTheme);
                    board.setTableThemeSlug(asyncManager.targetThemeSlug);
                    foley.setSurfaceMaterialFromTheme(asyncManager.targetThemeSlug);
                    renderer.invalidateBgTexture();
                    lightController.applyThemeDefault(asyncManager.targetTheme);
                    if (!lightController.hasCustomAccentRig()) {
                        const auto& bgSys = ProceduralBackgroundSystem::instance();
                        const size_t tIdx = bgSys.findThemeIndex(asyncManager.targetThemeSlug, asyncManager.targetTheme);
                        if (const auto* tDef = bgSys.getThemeDef(tIdx); tDef && !tDef->accentLights.empty()) {
                            lightController.setAccentLights(tDef->accentLights);
                        }
                    }
                    if (!SettingsManager::instance().hasGameProfile(activeGameId())) {
                        SettingsManager::instance().settings().tableTheme = asyncManager.targetTheme;
                        SettingsManager::instance().settings().tableThemeSlug = asyncManager.targetThemeSlug;
                        SettingsManager::instance().save();
                    }
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                        foley.triggerSound(FoleySound::Shuffle, 0.85f);
                    } else {
                        foley.triggerSound(FoleySound::Flip, 0.80f);
                    }
                } else if (asyncManager.stagingDeckReady || asyncManager.customBgReady || asyncManager.customAudioReady || asyncManager.pendingEatsReady) {
                    if (asyncManager.pendingEatsReady) {
                        const auto& res = asyncManager.pendingEatsResult;
                        if (!res.presetIds.empty()) {
                            if (const auto* preset = SettingsManager::instance().findPreset(res.presetIds.front())) {
                                SettingsManager::applyProfileToSettings(preset->profile, SettingsManager::instance().settings());
                                SettingsManager::instance().applyToGame(board, foley, false);
                            }
                        }
                        if (!res.themeIds.empty()) {
                            SettingsManager::instance().settings().tableThemeSlug = res.themeIds.front();
                            ProceduralBackgroundSystem::instance().invalidateCache();
                        }
                        if (!res.postFxIds.empty()) {
                            SettingsManager::instance().settings().postFxId = res.postFxIds.front();
                        }
                        if (!res.ambienceIds.empty()) {
                            SettingsManager::instance().settings().ambienceId = res.ambienceIds.front();
                            foley.setAmbience(res.ambienceIds.front());
                        }
                        if (!res.soundPackIds.empty()) {
                            SettingsManager::instance().settings().soundPackId = res.soundPackIds.front();
                            foley.setSoundPackId(res.soundPackIds.front());
                        }
                        if (!res.musicPlaylistIds.empty()) {
                            if (foley.applyMusicPlaylistPreset(res.musicPlaylistIds.front(), true)) {
                                auto& s = SettingsManager::instance().settings();
                                s.musicPlaylist = foley.getMusicPlaylist();
                                s.musicPlayMode = foley.getMusicPlayMode();
                                s.musicId = foley.getActiveMusicId();
                            }
                        } else if (!res.musicTrackIds.empty()) {
                            auto& s = SettingsManager::instance().settings();
                            s.musicPlaylist = res.musicTrackIds;
                            foley.setMusicPlaylist(res.musicTrackIds);
                            if (foley.setMusic(res.musicTrackIds.front())) {
                                s.musicId = foley.getActiveMusicId();
                            }
                        }
                        if (!res.gameIds.empty()) {
                            if (const auto* gdef = GameRegistry::instance().findById(res.gameIds.front())) {
                                autoPlayController.stop();
                                uint32_t seed = gdef->demoSeed > 0 ? gdef->demoSeed : board.seed();
                                board.newDeal(seed, *gdef);
                                board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                                recordCurrentDealToSeedHistory();
                            }
                        }
                        SettingsManager::instance().save();
                    }
                    if (asyncManager.stagingDeckReady) {
                        CardTextureCache::instance().commitStagedDeck(std::move(asyncManager.stagingDeck));
                        CardTextureCache::instance().setActiveCardBack(effectiveSettings_.cardBackId);
                        if (eatsbits::ui::isGpuBackend(renderer.getBackendType())) {
                            CardTextureCache::instance().buildGpuAtlas(renderer);
                        }
                        if (CardTextureCache::instance().currentDeckId() == "custom") {
                            effectiveSettings_.deckTheme = DeckThemeId::Custom;
                            effectiveSettings_.deckSlug = "custom";
                            effectiveSettings_.customDeckPath = CardTextureCache::instance().customDeckPath();
                            SettingsManager::instance().settings().customDeckPath = CardTextureCache::instance().customDeckPath();
                        } else if (!CardTextureCache::instance().currentDeckId().empty()) {
                            effectiveSettings_.deckTheme = CardTextureCache::instance().currentDeckTheme();
                            effectiveSettings_.deckSlug = CardTextureCache::instance().currentDeckId();
                            SettingsManager::instance().settings().deckTheme = effectiveSettings_.deckTheme;
                            SettingsManager::instance().settings().deckSlug = effectiveSettings_.deckSlug;
                        }
                        if (!settingsDialog.isOpen() && !SettingsManager::instance().hasGameProfile(activeGameId())) {
                            SettingsManager::instance().settings().deckTheme = CardTextureCache::instance().currentDeckTheme();
                            SettingsManager::instance().settings().deckSlug = CardTextureCache::instance().currentDeckId();
                            SettingsManager::instance().settings().cardWear = CardTextureCache::instance().cardWearLevel();
                            SettingsManager::instance().settings().cardStock = CardTextureCache::instance().cardStock();
                            SettingsManager::instance().settings().cardColorMode = CardTextureCache::instance().cardColorMode();
                            SettingsManager::instance().save();
                        }
                    }
                    if (asyncManager.customBgReady) {
                        ProceduralBackgroundSystem::instance().invalidateCache();
                    }
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                    if (!asyncManager.gistSourceLabel.empty() || asyncManager.pendingEatsReady) {
                        std::string summary = formatEatsSummary(
                            asyncManager.pendingEatsResult,
                            asyncManager.stagingDeckReady,
                            asyncManager.customBgReady,
                            asyncManager.customAudioReady,
                            asyncManager.gistSourceLabel
                        );
                        if (!asyncManager.gistError.empty()) {
                            summary += " (warning: " + asyncManager.gistError + ")";
                        }
                        scriptToastText = summary;
                        scriptToastDuration = 5.0f;
                        scriptToastRemaining = 5.0f;
                        if (gistImportDialog.isOpen() || gistImportDialog.isBusy()) {
                            gistImportDialog.setSuccess(summary, asyncManager.gistSubmittedInput);
                            gistImportDialog.close();
                        }
                        if (settingsDialog.isOpen()) {
                            settingsDialog.syncFromSavedSettings();
                        }
                    }
                    foley.triggerSound(FoleySound::Shuffle, 0.85f);
                } else {
                    if (loadingDialog.isOpen()) {
                        loadingDialog.close();
                    }
                    if (!asyncManager.gistError.empty()) {
                        gistImportDialog.setError(asyncManager.gistError);
                        scriptToastText = asyncManager.gistError;
                        scriptToastDuration = 5.0f;
                        scriptToastRemaining = 5.0f;
                    } else if (gistImportDialog.isBusy()) {
                        gistImportDialog.setError("Failed to import .eats content.");
                    }
                    // Load failed; keep active baseline in settings
                    if (!SettingsManager::instance().hasGameProfile(activeGameId())) {
                        SettingsManager::instance().settings().deckTheme = CardTextureCache::instance().currentDeckTheme();
                        SettingsManager::instance().settings().cardWear = CardTextureCache::instance().cardWearLevel();
                        SettingsManager::instance().settings().cardStock = CardTextureCache::instance().cardStock();
                        SettingsManager::instance().settings().cardColorMode = CardTextureCache::instance().cardColorMode();
                        SettingsManager::instance().save();
                    }
                }

                if (resetAsyncState) {
                    asyncManager.resetState();
                }
            }
        }

#if defined(__EMSCRIPTEN__)
        bool needsBoardLayout = false;
        if (s_webSafeAreaPending) {
            s_webSafeAreaPending = false;
            if (std::abs(board.safeTop() - s_webPendingSafeTop) > 0.5f ||
                std::abs(board.safeRight() - s_webPendingSafeRight) > 0.5f ||
                std::abs(board.safeBottom() - s_webPendingSafeBottom) > 0.5f ||
                std::abs(board.safeLeft() - s_webPendingSafeLeft) > 0.5f) {
                board.setSafeAreaInsets(s_webPendingSafeTop, s_webPendingSafeRight,
                                        s_webPendingSafeBottom, s_webPendingSafeLeft);
                needsBoardLayout = true;
            }
        }
        if (s_webResizePending) {
            s_webResizePending = false;
            int targetW = std::max(320, static_cast<int>(s_webPendingCssW));
            int targetH = std::max(240, static_cast<int>(s_webPendingCssH));
            float dpr = std::clamp(s_webPendingDpr, 1.0f, 2.0f);

            int targetFbW = static_cast<int>(std::round(static_cast<float>(targetW) * dpr));
            int targetFbH = static_cast<int>(std::round(static_cast<float>(targetH) * dpr));

            if (static_cast<uint32_t>(targetW) != width ||
                static_cast<uint32_t>(targetH) != height ||
                static_cast<uint32_t>(targetFbW) != fbWidth ||
                static_cast<uint32_t>(targetFbH) != fbHeight ||
                std::abs(currentDpr - dpr) > 0.001f) {

                width = static_cast<uint32_t>(targetW);
                height = static_cast<uint32_t>(targetH);
                fbWidth = static_cast<uint32_t>(targetFbW);
                fbHeight = static_cast<uint32_t>(targetFbH);
                currentDpr = dpr;

                EM_ASM({
                    var canvas = document.getElementById('canvas');
                    if (canvas) {
                        canvas.width = $0;
                        canvas.height = $1;
                        canvas.style.width = '100%';
                        canvas.style.height = '100%';
                    }
                    if (typeof GLFW !== 'undefined' && GLFW.active) {
                        GLFW.active.width = $2;
                        GLFW.active.height = $3;
                        GLFW.active.framebufferWidth = $0;
                        GLFW.active.framebufferHeight = $1;
                    }
                }, fbWidth, fbHeight, width, height);

                renderer.setRenderScale(currentDpr, currentDpr);
                renderer.resize(fbWidth, fbHeight);
                needsBoardLayout = true;
                if (ProceduralBackgroundSystem::instance().needsResizeBake(
                        board.tableThemeSlug(), board.tableTheme(),
                        static_cast<float>(width), static_cast<float>(height))) {
                    ProceduralBackgroundSystem::instance().setDeferSynchronousBake(true);
                    pendingDisplayRerender = true;
                    displayRerenderSettleTimer = 0.0f;
                }
            }
        }
        if (needsBoardLayout) {
            board.computeLayout(static_cast<float>(width), static_cast<float>(height), true);
        }
#else
        if (fixedDt <= 0.0f) {
            int winW = 0, winH = 0;
            glfwGetWindowSize(window, &winW, &winH);
            if (winW > 0 && winH > 0 && (static_cast<uint32_t>(winW) != width || static_cast<uint32_t>(winH) != height)) {
                width = static_cast<uint32_t>(winW);
                height = static_cast<uint32_t>(winH);
                renderer.resize(width, height);
                board.computeLayout(static_cast<float>(width), static_cast<float>(height), true);
                if (ProceduralBackgroundSystem::instance().needsResizeBake(
                        board.tableThemeSlug(), board.tableTheme(),
                        static_cast<float>(width), static_cast<float>(height))) {
                    ProceduralBackgroundSystem::instance().setDeferSynchronousBake(true);
                    pendingDisplayRerender = true;
                    displayRerenderSettleTimer = 0.16f; // Wait briefly for window drag resize to settle
                }
            }
        }
#endif
        if (pendingDisplayRerender && !asyncManager.isBusy.load() && asyncManager.opType == AsyncOp::None) {
            displayRerenderSettleTimer -= dt;
            if (displayRerenderSettleTimer <= 0.0f) {
                pendingDisplayRerender = false;
                startAsyncDisplayRerender("RE-RENDERING DISPLAY");
            }
        }

        double mx = 0.0, my = 0.0;
        glfwGetCursorPos(window, &mx, &my);
        const float rawFmx = static_cast<float>(mx);
        const float rawFmy = static_cast<float>(my);
        float fmx = rawFmx;
        float fmy = rawFmy;
        const auto& activeMouseCfg = settingsDialog.isOpen()
            ? settingsDialog.previewSettings()
            : effectiveSettings_;
        if (!(settingsDialog.isOpen() && settingsDialog.isPeekingPostFx())) {
            PostFxSystem::instance().warpMouseCoords(
                activeMouseCfg.postFxId, activeMouseCfg.postFxOption, activeMouseCfg.postFxIntensity,
                static_cast<float>(width), static_cast<float>(height), fmx, fmy);
        }
        const float uiFmx = activeMouseCfg.postFxAffectUi ? fmx : rawFmx;
        const float uiFmy = activeMouseCfg.postFxAffectUi ? fmy : rawFmy;
        lastWarpedFmx = fmx;
        lastWarpedFmy = fmy;

        int hoveredBtn = screensaverActive ? BtnNone : hitTestHudButtons(uiFmx, uiFmy, static_cast<float>(width), static_cast<float>(height), board, menuAnchor, menuFlowVertical);
        if (!screensaverActive && autoPlayController.isActive()) {
            int tBtn = hitTestTransportButtons(uiFmx, uiFmy, static_cast<float>(width), static_cast<float>(height), autoPlayController, board.safeBottom());
            if (tBtn != BtnNone) {
                hoveredBtn = tBtn;
            }
        }

        float boardFmx = fmx;
        float boardFmy = fmy;
        if (showcaseCam.zoom > 1.002f) {
            boardFmx = showcaseCam.focusX + (fmx - static_cast<float>(width) * 0.5f) / showcaseCam.zoom;
            boardFmy = showcaseCam.focusY + (fmy - static_cast<float>(height) * 0.5f) / showcaseCam.zoom;
        }

        const bool touchPinchBlocked = pinchActive || (now < pinchSuppressUntil);
        const bool rawLeftDown = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
        const bool rawRightDown = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);
        const bool rawMiddleDown = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS);

        // Preserve same-frame press+release bursts (e.g. Win32 touch-to-mouse single taps)
        // by latching the press for one frame so the release edge fires on the next frame.
        const bool syntheticLeftPress = pendingLeftPress && !rawLeftDown && !prevLeftDown;
        const bool syntheticRightPress = pendingRightPress && !rawRightDown && !prevRightDown;
        const bool syntheticMiddlePress = pendingMiddlePress && !rawMiddleDown && !prevMiddleDown;
        pendingLeftPress = false;
        pendingRightPress = false;
        pendingMiddlePress = false;

        const bool leftDown = !touchPinchBlocked && (rawLeftDown || syntheticLeftPress);
        const bool rightDown = !touchPinchBlocked && (rawRightDown || syntheticRightPress);
        const bool middleDown = !touchPinchBlocked && (rawMiddleDown || syntheticMiddlePress);

        if (touchPinchBlocked) {
            draggedPile = -1;
            draggedCardIdx = -1;
            dragOffsetX = 0.0f;
            dragOffsetY = 0.0f;
            isGesturing = false;
            feltPanning = false;
        }

        if (copyMovesFeedbackTimer > 0.0f) {
            copyMovesFeedbackTimer = std::max(0.0f, copyMovesFeedbackTimer - dt);
        }
        if (autoPlayFxMenuOpen && !autoPlayController.isActive()) {
            autoPlayFxMenuOpen = false;
        }
        if (copyMovesMenuOpen && !autoPlayController.isActive()) {
            copyMovesMenuOpen = false;
        }
        if (draggingTransportScrubber && !autoPlayController.isActive()) {
            draggingTransportScrubber = false;
        }
        s_transportUi.copyFeedbackActive = (copyMovesFeedbackTimer > 0.0f);
        s_transportUi.scrubberHovered = false;
        TransportScrubberRect activeScrubber{};
        if (autoPlayController.isActive() &&
            SettingsManager::instance().settings().autoPlayProfile(autoPlayController.activeContext()).showTransportBar) {
            auto tBtns = buildTransportButtons(static_cast<float>(width), static_cast<float>(height), autoPlayController, board.safeBottom());
            activeScrubber = computeTransportScrubberRect(tBtns, autoPlayController);
            if (activeScrubber.visible &&
                uiFmx >= activeScrubber.hitX && uiFmx <= activeScrubber.hitX + activeScrubber.hitW &&
                uiFmy >= activeScrubber.hitY && uiFmy <= activeScrubber.hitY + activeScrubber.hitH) {
                s_transportUi.scrubberHovered = true;
            }
        }
        if (draggingTransportScrubber) {
            s_transportUi.scrubberHovered = true;
        }
        if (screensaverActive) {
            if ((leftDown && !prevLeftDown) || (rightDown && !prevRightDown)) {
                exitScreensaverMode(true);
            }
        } else if (autoPlayController.isAutoFinishMode() && autoPlayController.isActive() &&
                   ((leftDown && !prevLeftDown) || (rightDown && !prevRightDown))) {
            autoPlayController.stop();
            autoFinishSuppressedSeed = board.seed();
            autoFinishSuppressedMoveCount = board.moveCount();
            autoFinishDelayTimer = 0.0f;
            foley.triggerSound(FoleySound::WoodClick, 0.65f);
        } else if (loadingDialog.isOpen() || asyncManager.isBusy.load()) {
            if (loadingDialog.isOpen()) {
                if (leftDown && !prevLeftDown) {
                    loadingDialog.handleMouseButton(0, 1, uiFmx, uiFmy);
                }
            }
        } else if (commandPaletteDialog.isOpen()) {
            int mods = 0;
            if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) mods |= 1;
            if (leftDown && !prevLeftDown) {
                commandPaletteDialog.handleMouseButton(0, 1, mods, uiFmx, uiFmy, foley);
            } else if (leftDown) {
                commandPaletteDialog.handleMouseMove(uiFmx, uiFmy);
            } else if (!leftDown && prevLeftDown) {
                commandPaletteDialog.handleMouseButton(0, 0, mods, uiFmx, uiFmy, foley);
            }
        } else if (gistImportDialog.isOpen()) {
            if (leftDown && !prevLeftDown) {
                gistImportDialog.handleMouseButton(0, 1, uiFmx, uiFmy, window, foley);
            } else if (leftDown) {
                gistImportDialog.handleMouseMove(uiFmx, uiFmy);
            } else if (!leftDown && prevLeftDown) {
                gistImportDialog.handleMouseButton(0, 0, uiFmx, uiFmy, window, foley);
            }
        } else if (statsDialog.isOpen()) {
            if (leftDown && !prevLeftDown) {
                statsDialog.handleMouseButton(0, 1, uiFmx, uiFmy, foley);
            } else if (leftDown) {
                statsDialog.handleMouseMove(uiFmx, uiFmy);
            } else if (!leftDown && prevLeftDown) {
                statsDialog.handleMouseButton(0, 0, uiFmx, uiFmy, foley);
            }
        } else if (seedDialog.isOpen()) {
            if (leftDown && !prevLeftDown) {
                seedDialog.handleMouseButton(0, 1, uiFmx, uiFmy, board, foley, window);
            } else if (leftDown) {
                seedDialog.handleMouseMove(uiFmx, uiFmy);
            } else if (!leftDown && prevLeftDown) {
                seedDialog.handleMouseButton(0, 0, uiFmx, uiFmy, board, foley, window);
            }
        } else if (gameBrowserDialog.isOpen()) {
            if (leftDown && !prevLeftDown) {
                gameBrowserDialog.handleMouseButton(0, 1, uiFmx, uiFmy, board, foley);
            } else if (leftDown) {
                gameBrowserDialog.handleMouseMove(uiFmx, uiFmy);
            } else if (!leftDown && prevLeftDown) {
                gameBrowserDialog.handleMouseButton(0, 0, uiFmx, uiFmy, board, foley);
            }
        } else if (victoryPreview.active) {
            if (leftDown && !prevLeftDown) {
                const bool reopen = victoryPreview.reopenSettingsOnExit;
                victoryPreview.active = false;
                victoryPreview.elapsedSec = 0.0f;
                victoryScript.reset();
                victoryAudio.reset();
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                if (reopen) {
                    settingsDialog.open(activeGameId(), board.activeGameDef().name);
                }
            }
        } else if (settingsDialog.isOpen()) {
            if (leftDown && !prevLeftDown) {
                settingsDialog.handleMouseButton(0, 1, uiFmx, uiFmy, board, foley);
            } else if (leftDown) {
                settingsDialog.handleMouseMove(uiFmx, uiFmy, board, foley);
            } else if (!leftDown && prevLeftDown) {
                settingsDialog.handleMouseButton(0, 0, uiFmx, uiFmy, board, foley);
            }
        } else if (playMenuOpen) {
            if (leftDown && !prevLeftDown) {
                constexpr float menuW = 230.0f;
                constexpr float itemH = 30.0f;
                constexpr float headerH = 26.0f;
                constexpr float pad = 8.0f;
                constexpr int kCount = 6;
                constexpr float menuH = headerH + static_cast<float>(kCount) * itemH + pad * 2.0f;
                float menuX = playMenuAnchorX;
                float menuY = (playMenuAnchorY > static_cast<float>(height) * 0.5f) ? (playMenuAnchorY - menuH - 8.0f) : (playMenuAnchorY + 44.0f);
                menuX = std::clamp(menuX, 8.0f, static_cast<float>(width) - menuW - 8.0f);
                menuY = std::clamp(menuY, 8.0f, static_cast<float>(height) - menuH - 8.0f);

                if (uiFmx >= menuX && uiFmx <= menuX + menuW && uiFmy >= menuY && uiFmy <= menuY + menuH) {
                    float curY = menuY + headerH + pad * 0.5f;
                    for (int i = 0; i < kCount; ++i) {
                        if (uiFmx >= menuX + pad && uiFmx <= menuX + menuW - pad && uiFmy >= curY && uiFmy <= curY + itemH) {
                            if (i == 0) { // New Random Deal
                                triggerAction(BtnNewDeal);
                            } else if (i == 1) { // New Solvable Deal
                                triggerAction(BtnSolvableDeal);
                            } else if (i == 2) { // Restart Current Deal
                                triggerAction(BtnRestart);
                            } else if (i == 3) { // Solvable Deals Mode Toggle
                                auto& s = SettingsManager::instance().settings();
                                s.guaranteeSolvable = !s.guaranteeSolvable;
                                SettingsManager::instance().save();
                                foley.triggerSound(FoleySound::WoodClick, 0.85f);
                            } else if (i == 4) { // Screensaver Mode
                                playMenuOpen = false;
                                enterScreensaverMode();
                                break;
                            } else if (i == 5) { // Game Library...
                                triggerAction(BtnVariant);
                            }
                            break;
                        }
                        curY += itemH;
                    }
                }
                playMenuOpen = false;
            }
        } else if (toolbarConfigOpen) {
            if (leftDown && !prevLeftDown) {
                constexpr float menuW = 240.0f;
                constexpr float headerH = 26.0f;
                constexpr float scaleRowH = 34.0f;
                constexpr float itemH = 26.0f;
                constexpr float pad = 8.0f;
                constexpr int kNumToggles = 9;
                constexpr float footerH = 32.0f;
                constexpr float menuH = headerH + scaleRowH + 14.0f + static_cast<float>(kNumToggles) * itemH + footerH + pad * 2.0f;
                float menuX = toolbarConfigAnchorX;
                float menuY = (toolbarConfigAnchorY > static_cast<float>(height) * 0.5f) ? (toolbarConfigAnchorY - menuH - 8.0f) : (toolbarConfigAnchorY + 44.0f);
                menuX = std::clamp(menuX, 8.0f, static_cast<float>(width) - menuW - 8.0f);
                menuY = std::clamp(menuY, 8.0f, static_cast<float>(height) - menuH - 8.0f);

                if (uiFmx >= menuX && uiFmx <= menuX + menuW && uiFmy >= menuY && uiFmy <= menuY + menuH) {
                    float scaleY = menuY + headerH + 6.0f;
                    const float pillW = (menuW - pad * 2.0f - 8.0f) / 3.0f;
                    const float pillH = 22.0f;
                    for (int i = 0; i < 3; ++i) {
                        float px = menuX + pad + static_cast<float>(i) * (pillW + 4.0f);
                        if (uiFmx >= px && uiFmx <= px + pillW && uiFmy >= scaleY && uiFmy <= scaleY + pillH) {
                            auto& s = SettingsManager::instance().settings();
                            s.toolbarScale = static_cast<ToolbarScale>(i);
                            SettingsManager::instance().save();
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                        }
                    }

                    float divY = scaleY + pillH + 8.0f;
                    const uint32_t toggleFlags[kNumToggles] = {
                        ToolbarItem_Play, ToolbarItem_Undo, ToolbarItem_Redo, ToolbarItem_AutoPlay,
                        ToolbarItem_Hint, ToolbarItem_Restart, ToolbarItem_Solvable, ToolbarItem_Seed,
                        ToolbarItem_GameSelect
                    };
                    float curY = divY + 18.0f;
                    for (int i = 0; i < kNumToggles; ++i) {
                        if (uiFmx >= menuX + pad && uiFmx <= menuX + menuW - pad && uiFmy >= curY && uiFmy <= curY + itemH) {
                            auto& s = SettingsManager::instance().settings();
                            s.toolbarItems ^= toggleFlags[i];
                            SettingsManager::instance().save();
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                        }
                        curY += itemH;
                    }

                    float closeBtnY = curY + 4.0f;
                    float closeBtnW = menuW - pad * 2.0f;
                    float closeBtnH = 22.0f;
                    if (uiFmx >= menuX + pad && uiFmx <= menuX + pad + closeBtnW && uiFmy >= closeBtnY && uiFmy <= closeBtnY + closeBtnH) {
                        toolbarConfigOpen = false;
                        foley.triggerSound(FoleySound::WoodClick, 0.85f);
                    }
                } else {
                    toolbarConfigOpen = false;
                }
            }
        } else if (autoPlayFxMenuOpen) {
            if (leftDown && !prevLeftDown) {
                const AutoPlayFxMenuLayout l = computeAutoPlayFxMenuLayout(
                    static_cast<float>(width), static_cast<float>(height),
                    autoPlayFxMenuAnchorX, autoPlayFxMenuAnchorY
                );
                if (uiFmx >= l.menuX && uiFmx <= l.menuX + l.menuW && uiFmy >= l.menuY && uiFmy <= l.menuY + l.menuH) {
                    const AutoPlayContext activeCtx = autoPlayController.activeContext();
                    auto& prof = SettingsManager::instance().settings().autoPlayProfile(activeCtx);
                    bool* fields[5] = {
                        &prof.fxOutline,
                        &prof.fxDim,
                        &prof.fxParticles,
                        &prof.fxZoomPan,
                        &prof.fxRuleNotes
                    };
                    float curY = l.itemsStartY;
                    for (int i = 0; i < 5; ++i) {
                        if (uiFmx >= l.menuX + l.pad && uiFmx <= l.menuX + l.menuW - l.pad &&
                            uiFmy >= curY && uiFmy <= curY + l.itemH) {
                            if (!prof.fxEnabled) {
                                prof.fxEnabled = true;
                                *fields[i] = true;
                            } else {
                                *fields[i] = !(*fields[i]);
                            }
                            SettingsManager::instance().save();
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                            break;
                        }
                        curY += l.itemH;
                    }
                    if (uiFmy >= l.footerY && uiFmy <= l.footerY + l.footerBtnH) {
                        if (uiFmx >= l.allOnX && uiFmx <= l.allOnX + l.footerBtnW) {
                            prof.fxEnabled = true;
                            prof.fxOutline = true;
                            prof.fxDim = true;
                            prof.fxParticles = true;
                            prof.fxZoomPan = true;
                            prof.fxRuleNotes = true;
                            SettingsManager::instance().save();
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                        } else if (uiFmx >= l.resetX && uiFmx <= l.resetX + l.footerBtnW) {
                            prof = defaultAutoPlayProfile(activeCtx);
                            syncAutoPlayProfile();
                            SettingsManager::instance().save();
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                        } else if (uiFmx >= l.allOffX && uiFmx <= l.allOffX + l.footerBtnW) {
                            prof.fxEnabled = false;
                            SettingsManager::instance().save();
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                        }
                    }
                } else {
                    autoPlayFxMenuOpen = false;
                }
            }
        } else if (copyMovesMenuOpen) {
            if (leftDown && !prevLeftDown) {
                const CopyMovesMenuLayout l = computeCopyMovesMenuLayout(
                    static_cast<float>(width), static_cast<float>(height),
                    copyMovesMenuAnchorX, copyMovesMenuAnchorY
                );
                if (uiFmx >= l.menuX && uiFmx <= l.menuX + l.menuW &&
                    uiFmy >= l.menuY && uiFmy <= l.menuY + l.menuH) {
                    float curY = l.itemsStartY;
                    for (int i = 0; i < 3; ++i) {
                        if (uiFmx >= l.menuX + l.pad && uiFmx <= l.menuX + l.menuW - l.pad &&
                            uiFmy >= curY && uiFmy <= curY + l.itemH) {
                            performCopyMoves(i);
                            break;
                        }
                        curY += l.itemH;
                    }
                } else {
                    copyMovesMenuOpen = false;
                }
            }
        } else if (helpOpen && !leftDown) {
            if (std::hypot(fmx - prevHelpMouseX, fmy - prevHelpMouseY) > 0.5f) {
                prevHelpMouseX = fmx;
                prevHelpMouseY = fmy;
                HelpOddsInfo oddsSnap;
                { std::lock_guard<std::mutex> lk(oddsMutex); oddsSnap = helpOdds; }
                const HelpSidebarLayout hl = buildHelpSidebarLayout(board, static_cast<float>(width), static_cast<float>(height), helpScroller.offset(), &oddsSnap);
                int hoveredZ = -1;
                if (fmx >= hl.sb.x && fmx <= hl.sb.x + hl.sb.w && fmy >= hl.viewY && fmy <= hl.viewY + hl.viewH) {
                    for (const auto& zh : hl.zoneHits) {
                        if (fmx >= zh.x && fmx <= zh.x + zh.w && fmy >= zh.y && fmy <= zh.y + zh.h) {
                            hoveredZ = static_cast<int>(zh.zoneIndex);
                            break;
                        }
                    }
                }
                if (hoveredZ != highlightedHelpZone) {
                    highlightedHelpZone = hoveredZ;
                    if (hoveredZ >= 0 && static_cast<size_t>(hoveredZ) < board.piles().size()) {
                        float zx = 0.0f, zy = 0.0f, zw = 0.0f, zh = 0.0f;
                        computeZoneHighlightBounds(board, hoveredZ, zx, zy, zw, zh);
                        ThemePalette hpal = getPalette(board.tableTheme());
                        magicParticles.spawnZoneBurst(zx, zy, zw, zh, hpal.accentR, hpal.accentG, hpal.accentB);
                    }
                }
            }
        }
        const bool modalOpen = loadingDialog.isOpen() || asyncManager.isBusy.load() ||
                               commandPaletteDialog.isOpen() || gistImportDialog.isOpen() ||
                               statsDialog.isOpen() || seedDialog.isOpen() ||
                               gameBrowserDialog.isOpen() || settingsDialog.isOpen();
        s_statHudHit.mouseX = fmx;
        s_statHudHit.mouseY = fmy;
        if (modalOpen) {
            hoveredBtn = -1;
        }
        if (!modalOpen && leftDown && !prevLeftDown && layoutFilterOpen && board.hasLayoutFamilies()) {
            const auto& fams = board.layoutFamilies();
            const std::string gid = activeGameId();
            const std::string curFam = board.layoutFamilyForSeed(board.effectiveLayoutSeed());
            const auto m = computeLayoutFilterMetrics(static_cast<float>(width), static_cast<float>(height), fams.size());
            const bool inside = (uiFmx >= m.x && uiFmx <= m.x + m.w && uiFmy >= m.y && uiFmy <= m.y + m.h);
            if (!inside) {
                layoutFilterOpen = false;
                foley.triggerSound(FoleySound::WoodClick, 0.55f);
            } else if (uiFmx >= m.closeX && uiFmx <= m.closeX + m.closeS && uiFmy >= m.closeY && uiFmy <= m.closeY + m.closeS) {
                layoutFilterOpen = false;
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
            } else if (uiFmx >= m.allX && uiFmx <= m.allX + m.allW && uiFmy >= m.allY && uiFmy <= m.allY + m.allH) {
                board.setLayoutSeed(0u);
                board.clearLockedLayoutFamily();
                SettingsManager::instance().enableAllLayoutFamilies(gid);
                syncBoardLayoutFilterStats(true);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
            } else if (uiFmx >= m.onlyX && uiFmx <= m.onlyX + m.onlyW && uiFmy >= m.onlyY && uiFmy <= m.onlyY + m.onlyH) {
                if (!curFam.empty()) {
                    board.setLayoutSeed(0u);
                    board.clearLockedLayoutFamily();
                    SettingsManager::instance().setOnlyLayoutFamily(gid, curFam, fams);
                    syncBoardLayoutFilterStats(true);
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                }
            } else if (uiFmx >= m.dealX && uiFmx <= m.dealX + m.dealW && uiFmy >= m.dealY && uiFmy <= m.dealY + m.dealH) {
                layoutFilterOpen = false;
                dealNewFilteredLayout();
            } else {
                const float ix = m.x + 10.0f;
                const float iw = m.w - 20.0f;
                for (size_t i = 0; i < fams.size(); ++i) {
                    const float iy = m.listY + static_cast<float>(i) * m.itemH;
                    if (uiFmx >= ix && uiFmx <= ix + iw && uiFmy >= iy && uiFmy <= iy + m.itemH) {
                        const bool curEn = SettingsManager::instance().isLayoutFamilyEnabled(gid, fams[i]);
                        if (SettingsManager::instance().setLayoutFamilyEnabled(gid, fams[i], !curEn, fams)) {
                            board.setLayoutSeed(0u);
                            board.clearLockedLayoutFamily();
                            syncBoardLayoutFilterStats(true);
                            foley.triggerSound(FoleySound::WoodClick, 0.75f);
                        } else {
                            foley.triggerSound(FoleySound::Tap, 0.35f);
                        }
                        break;
                    }
                }
            }
        } else if (!modalOpen && leftDown && !prevLeftDown && !playMenuOpen && !toolbarConfigOpen && !autoPlayFxMenuOpen && !copyMovesMenuOpen) {
            if (activeScrubber.visible &&
                uiFmx >= activeScrubber.hitX && uiFmx <= activeScrubber.hitX + activeScrubber.hitW &&
                uiFmy >= activeScrubber.hitY && uiFmy <= activeScrubber.hitY + activeScrubber.hitH) {
                draggingTransportScrubber = true;
                const float frac = std::clamp((uiFmx - activeScrubber.trackX) / std::max(1.0f, activeScrubber.trackW), 0.0f, 1.0f);
                const size_t targetIdx = static_cast<size_t>(std::lround(frac * static_cast<float>(autoPlayController.totalMoves())));
                autoPlayController.seekToMove(targetIdx, board, &foley);
            } else {
            bool hitStatToggle = false;
            for (const auto& tr : s_statHudHit.toggleRects) {
                if (uiFmx >= tr[0] && uiFmx <= tr[0] + tr[2] && uiFmy >= tr[1] && uiFmy <= tr[1] + tr[3]) {
                    auto& s = SettingsManager::instance().settings();
                    s.statCardMode = (s.statCardMode == 0) ? 1 : 0;
                    if (s.statCardMode != 0) layoutFilterOpen = false;
                    SettingsManager::instance().save();
                    foley.triggerSound(FoleySound::WoodClick, 0.72f);
                    hitStatToggle = true;
                    break;
                }
            }
            if (!hitStatToggle) {
                for (const auto& btn : s_statHudHit.buttonRects) {
                    if (uiFmx >= btn.x && uiFmx <= btn.x + btn.w && uiFmy >= btn.y && uiFmy <= btn.y + btn.h) {
                        std::string engineAction;
                        if (board.invokeCardAction(btn.actionId, &engineAction)) {
                            if (engineAction.empty()) {
                                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                            } else {
                                handleCardEngineAction(engineAction);
                            }
                        } else if (!btn.actionId.empty()) {
                            handleCardEngineAction(btn.actionId);
                        }
                        hitStatToggle = true;
                        break;
                    }
                }
            }
            if (hitStatToggle) {
                // Click handled by Stat Card collapse/expand toggle
            } else if (!screensaverActive && !directorHideHud && [&]() {
                const float invH = 1.0f - std::clamp(helpAnim, 0.0f, 1.0f);
                const float easeH = 1.0f - invH * invH * invH;
                const HelpSidebarRect sb = computeHelpSidebarRect(static_cast<float>(width), static_cast<float>(height));
                const float curTabX = sb.tabX + (sb.openTabX - sb.tabX) * easeH - (sb.edge == HelpDrawerEdge::Right ? 5.0f : 0.0f);
                const float curTabY = sb.tabY + (sb.openTabY - sb.tabY) * easeH - (sb.edge == HelpDrawerEdge::Bottom ? 5.0f : 0.0f);
                const float curTabW = sb.tabW + (sb.openTabW - sb.tabW) * easeH + ((sb.edge == HelpDrawerEdge::Left || sb.edge == HelpDrawerEdge::Right) ? 5.0f : 0.0f);
                const float curTabH = sb.tabH + (sb.openTabH - sb.tabH) * easeH + ((sb.edge == HelpDrawerEdge::Top || sb.edge == HelpDrawerEdge::Bottom) ? 5.0f : 0.0f);
                if (uiFmx >= curTabX && uiFmx <= curTabX + curTabW &&
                    uiFmy >= curTabY && uiFmy <= curTabY + curTabH) {
                    helpTabPressed = true;
                    helpTabPressedWasHeader = false;
                    helpDrawerDragging = false;
                    helpDragStartX = uiFmx;
                    helpDragStartY = uiFmy;
                    helpDragPreviewEdge = sb.edge;
                    return true;
                }
                return false;
            }()) {
                // Click/drag started on Help Pullout Drawer tab
            } else if (helpOpen && [&]() {
                HelpOddsInfo oddsSnap;
                { std::lock_guard<std::mutex> lk(oddsMutex); oddsSnap = helpOdds; }
                const HelpSidebarLayout hl = buildHelpSidebarLayout(board, static_cast<float>(width), static_cast<float>(height), helpScroller.offset(), &oddsSnap);
                const HelpSidebarRect& sb = hl.sb;
                if (uiFmx < sb.x || uiFmx > sb.x + sb.w || uiFmy < sb.y || uiFmy > sb.y + sb.h) {
                    helpPinnedTooltipText.clear();
                    if (SettingsManager::instance().settings().helpDrawerAutoHide && hoveredBtn != BtnHelp) {
                        helpOpen = false;
                        highlightedHelpZone = -1;
                        helpDraggingScrollbar = false;
                    }
                    return false;
                }
                if (uiFmx >= sb.closeX && uiFmx <= sb.closeX + sb.closeW && uiFmy >= sb.closeY && uiFmy <= sb.closeY + sb.closeH) {
                    helpOpen = false;
                    highlightedHelpZone = -1;
                    helpPinnedTooltipText.clear();
                    helpScroller.reset(0.0f);
                    helpDraggingScrollbar = false;
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
                if (uiFmx >= sb.showMeX && uiFmx <= sb.showMeX + sb.showMeW && uiFmy >= sb.showMeY && uiFmy <= sb.showMeY + sb.showMeH) {
                    autoPlayController.startDemo(board);
                    foley.triggerSound(FoleySound::Flip, 0.85f);
                    return true;
                }
                if (uiFmx >= sb.fontDecX && uiFmx <= sb.fontDecX + sb.fontDecW && uiFmy >= sb.fontDecY && uiFmy <= sb.fontDecY + sb.fontDecH) {
                    auto& s = SettingsManager::instance().settings();
                    s.helpFontScale = std::clamp(s.helpFontScale - 0.05f, 0.85f, 1.35f);
                    SettingsManager::instance().save();
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
                if (uiFmx >= sb.fontIncX && uiFmx <= sb.fontIncX + sb.fontIncW && uiFmy >= sb.fontIncY && uiFmy <= sb.fontIncY + sb.fontIncH) {
                    auto& s = SettingsManager::instance().settings();
                    s.helpFontScale = std::clamp(s.helpFontScale + 0.05f, 0.85f, 1.35f);
                    SettingsManager::instance().save();
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
                if (uiFmy < hl.viewY) {
                    helpTabPressed = true;
                    helpTabPressedWasHeader = true;
                    helpDrawerDragging = false;
                    helpDragStartX = uiFmx;
                    helpDragStartY = uiFmy;
                    helpDragPreviewEdge = sb.edge;
                    return true;
                }
                if (uiFmy >= hl.viewY && uiFmy <= hl.viewY + hl.viewH) {
                    helpScroller.setBounds(hl.contentH, hl.viewH);
                    if (helpScroller.maxOffset() > 1.0f && uiFmx >= sb.x + sb.w - 22.0f) {
                        helpDraggingScrollbar = true;
                        helpPinnedTooltipText.clear();
                        const float trackY = hl.viewY + 4.0f;
                        const float trackH = std::max(24.0f, hl.viewH - 8.0f);
                        float thumbY = trackY;
                        float thumbH = 24.0f;
                        helpScroller.computeThumb(trackY, trackH, thumbY, thumbH);
                        const float denom = std::max(1.0f, trackH - thumbH);
                        const float frac = std::clamp((uiFmy - trackY - thumbH * 0.5f) / denom, 0.0f, 1.0f);
                        helpScroller.setOffsetImmediate(frac * helpScroller.maxOffset());
                        return true;
                    }
                    helpScroller.beginDrag(uiFmx, uiFmy);
                    return true;
                }
                return true;
            }()) {
                // Click handled by Help Sidebar
            } else if (hoveredBtn == BtnMenuToggle) {
                isClickingSolEngineOrb = true;
                isDraggingMenu = false;
                menuDragStartMouseX = uiFmx;
                menuDragStartMouseY = uiFmy;
                dragPreviewAnchor = menuAnchor;
                dragPreviewFlowVertical = menuFlowVertical;
            } else if (hoveredBtn != BtnNone) {
                pressedToolbarBtn = hoveredBtn;
                pressStartTime = static_cast<float>(now);
                pressStartX = uiFmx;
                pressStartY = uiFmy;
                holdTriggered = false;
            } else if (!screensaverActive && board.isVictory()) {
                if (victoryGather.active && pendingGatherSeedReady) {
                    victoryGather.active = false;
                    victoryGather.cards.clear();
                    pendingGatherDeal = false;
                    pendingGatherSeedReady = false;
                    applyNewDealWithAnimation(pendingGatherSeed, board.activeGameDef(), false);
                } else if (!victoryGather.active) {
                    triggerAction(BtnNewDeal);
                }
            } else if (!screensaverActive && board.gameStatus() == GameStatus::Defeat) {
                triggerAction(BtnNewDeal);
            } else if (board.isSandbox() && sandboxRotateHandleVisible &&
                       std::hypot(uiFmx - sandboxRotateHandleX, uiFmy - sandboxRotateHandleY) <= (sandboxRotateHandleR + 6.0f)) {
                // Begin interactive rotation via the bottom-corner Rotate Handle
                sanitizeSandboxSelection();
                if (!sandboxSelectedPiles.empty()) {
                    float sumX = 0.0f, sumY = 0.0f;
                    sandboxRotateSnaps.clear();
                    for (int pIdx : sandboxSelectedPiles) {
                        const auto& p = board.piles()[static_cast<size_t>(pIdx)];
                        sumX += p.x + board.cardWidth() * 0.5f;
                        sumY += p.y + board.cardHeight() * 0.5f;
                        sandboxRotateSnaps.push_back({ pIdx, p.x, p.y, p.angle });
                    }
                    sandboxRotatePivotX = sumX / static_cast<float>(sandboxSelectedPiles.size());
                    sandboxRotatePivotY = sumY / static_cast<float>(sandboxSelectedPiles.size());
                    sandboxRotateStartPtrAngle = std::atan2(boardFmy - sandboxRotatePivotY, boardFmx - sandboxRotatePivotX);
                    sandboxRotateStartMouseX = uiFmx;
                    sandboxRotateStartMouseY = uiFmy;
                    sandboxRotateLiveDeltaRad = 0.0f;
                    sandboxRotateDragging = true;
                    foley.triggerSound(FoleySound::WoodClick, 0.58f, screenPan(fmx));
                }
            } else if (board.isSandbox() && [&]() {
                for (const auto& pb : sandboxPillButtons) {
                    if (uiFmx >= pb.x && uiFmx <= pb.x + pb.w && uiFmy >= pb.y && uiFmy <= pb.y + pb.h) {
                        sanitizeSandboxSelection();
                        executeSandboxPillAction(pb.id, sandboxSelectedPiles);
                        return true;
                    }
                }
                return false;
            }()) {
                // Click handled by Sandbox floating contextual action pill
            } else {
                int hitPile = -1;
                int hitCard = -1;
                if (board.hitTestCard(boardFmx, boardFmy, hitPile, hitCard)) {
                    if (autoPlayController.isActive() && !autoPlayController.allowsPlayerBoardInput()) {
                        autoPlayController.stop();
                    }
                    if (board.isSandbox()) {
                        sanitizeSandboxSelection();
                        const bool hitIsSelected = (std::find(sandboxSelectedPiles.begin(), sandboxSelectedPiles.end(), hitPile) != sandboxSelectedPiles.end());
                        if (hitIsSelected && sandboxSelectedPiles.size() > 1) {
                            // Dragging a marquee-selected multi-pile group together
                            board.sandboxPushUndo();
                            sandboxGroupDragging = true;
                            sandboxGroupLastX = boardFmx;
                            sandboxGroupLastY = boardFmy;
                            dragStartMouseX = boardFmx;
                            dragStartMouseY = boardFmy;
                            foley.triggerSound(FoleySound::Snap, 0.78f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.06f);
                        } else {
                            draggedPile = hitPile;
                            draggedCardIdx = hitCard;
                            sandboxDragPressTime = now;
                            sandboxHoldPromoted = false;
                            sandboxRightDragging = false;
                            dragStartMouseX = boardFmx;
                            dragStartMouseY = boardFmy;
                            lastDragMouseX = boardFmx;
                            lastDragMouseY = boardFmy;
                            dragSoundAccumulator = 0.0f;
                            dragOffsetX = 0.0f;
                            dragOffsetY = 0.0f;
                            prevDragOffsetX = 0.0f;
                            prevDragOffsetY = 0.0f;
                            dragPivotAngle = 0.0f;
                            dragPivotVel = 0.0f;
                            dragChainAngles.fill(0.0f);
                            dragChainVels.fill(0.0f);
                            dragChainVelX.fill(0.0f);
                            dragChainVelY.fill(0.0f);
                            dragChainCount = 0;
                            dragChainInitialized = false;
                            const auto& hitP = board.piles()[static_cast<size_t>(hitPile)];
                            if (hitCard >= 0 && static_cast<size_t>(hitCard) < hitP.cards.size()) {
                                dragGrabLocalX = boardFmx - hitP.cards[static_cast<size_t>(hitCard)].x;
                                dragGrabLocalY = boardFmy - hitP.cards[static_cast<size_t>(hitCard)].y;
                                const size_t initCount = std::min<size_t>(hitP.cards.size() - static_cast<size_t>(hitCard), dragChainPosX.size());
                                for (size_t k = 0; k < initCount; ++k) {
                                    dragChainPosX[k] = hitP.cards[static_cast<size_t>(hitCard) + k].x;
                                    dragChainPosY[k] = hitP.cards[static_cast<size_t>(hitCard) + k].y;
                                }
                                dragChainCount = initCount;
                                dragChainInitialized = true;
                            } else {
                                dragGrabLocalX = board.cardWidth() * 0.5f;
                                dragGrabLocalY = board.cardHeight() * 0.5f;
                            }
                            foley.triggerSound(FoleySound::Snap, 0.75f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.06f);
                        }
                    } else if (board.piles()[static_cast<size_t>(hitPile)].type == PileType::Stock) {
                        commitClickDrag();
                        if (board.drawFromStock()) {
                            notifyGuidedPlayerMove(SolverMove{SolverMove::Action::DrawStock, 0, 1, 0});
                            foley.triggerSound(FoleySound::Deal, 0.85f, screenPan(fmx));
                        }
                    } else if (hitCard >= 0) {
                        commitClickDrag();
                        if (board.hasScriptCardClick() && board.hasScriptCanPick() &&
                            !board.canPickScriptCard(static_cast<uint8_t>(hitPile), static_cast<size_t>(hitCard))) {
                            if (board.smartMove(static_cast<uint8_t>(hitPile), static_cast<size_t>(hitCard))) {
                                notifyGuidedPlayerMove(SolverMove{SolverMove::Action::ClickCard,
                                                                  static_cast<uint8_t>(hitPile),
                                                                  static_cast<uint8_t>(hitPile),
                                                                  static_cast<uint8_t>(hitCard)});
                                foley.triggerSound(FoleySound::Snap, 0.75f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.06f);
                            }
                        } else {
                            draggedPile = hitPile;
                            draggedCardIdx = hitCard;
                        dragStartMouseX = boardFmx;
                        dragStartMouseY = boardFmy;
                        lastDragMouseX = boardFmx;
                        lastDragMouseY = boardFmy;
                        dragSoundAccumulator = 0.0f;
                        dragOffsetX = 0.0f;
                        dragOffsetY = 0.0f;
                        prevDragOffsetX = 0.0f;
                        prevDragOffsetY = 0.0f;
                        dragPivotAngle = 0.0f;
                        dragPivotVel = 0.0f;
                        dragChainAngles.fill(0.0f);
                        dragChainVels.fill(0.0f);
                        dragChainVelX.fill(0.0f);
                        dragChainVelY.fill(0.0f);
                        dragChainCount = 0;
                        dragChainInitialized = false;
                        const auto& hitP = board.piles()[static_cast<size_t>(hitPile)];
                        if (hitCard >= 0 && static_cast<size_t>(hitCard) < hitP.cards.size()) {
                            dragGrabLocalX = boardFmx - hitP.cards[static_cast<size_t>(hitCard)].x;
                            dragGrabLocalY = boardFmy - hitP.cards[static_cast<size_t>(hitCard)].y;
                            const size_t initCount = std::min<size_t>(hitP.cards.size() - static_cast<size_t>(hitCard), dragChainPosX.size());
                            for (size_t k = 0; k < initCount; ++k) {
                                dragChainPosX[k] = hitP.cards[static_cast<size_t>(hitCard) + k].x;
                                dragChainPosY[k] = hitP.cards[static_cast<size_t>(hitCard) + k].y;
                            }
                            dragChainCount = initCount;
                            dragChainInitialized = true;
                        } else {
                            dragGrabLocalX = board.cardWidth() * 0.5f;
                            dragGrabLocalY = board.cardHeight() * 0.5f;
                        }
                        foley.triggerSound(FoleySound::Snap, 0.75f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.06f);
                        }
                    }
                } else {
                    if (autoPlayController.isActive() && !autoPlayController.allowsPlayerBoardInput()) {
                        autoPlayController.stop();
                    }
                    board.clearSelection();
                    // Clicked on empty table felt -> Marquee Select in Sandbox, Zoomed Felt Pan when scaled in, or Felt Gesture at 1x
                    const bool zoomedIn = (showcaseCam.userZoom > 1.002f || showcaseCam.zoom > 1.002f);
                    if (board.isSandbox() && !zoomedIn) {
                        sandboxMarqueeActive = true;
                        sandboxMarqueeStartX = boardFmx;
                        sandboxMarqueeStartY = boardFmy;
                        sandboxMarqueeCurX = boardFmx;
                        sandboxMarqueeCurY = boardFmy;
                        sandboxSelectedPiles.clear();
                    } else {
                        isGesturing = !zoomedIn;
                        feltPanning = (showcaseCam.userZoom > 1.002f);
                        gestureStartX = fmx;
                        gestureStartY = fmy;
                        gestureCurX = fmx;
                        gestureCurY = fmy;
                        feltPanLastX = fmx;
                        feltPanLastY = fmy;
                    }
                }
            }
            }
        } else if (leftDown && draggingTransportScrubber) {
            if (activeScrubber.visible && autoPlayController.totalMoves() > 0) {
                const float frac = std::clamp((uiFmx - activeScrubber.trackX) / std::max(1.0f, activeScrubber.trackW), 0.0f, 1.0f);
                const size_t targetIdx = static_cast<size_t>(std::lround(frac * static_cast<float>(autoPlayController.totalMoves())));
                autoPlayController.seekToMove(targetIdx, board, nullptr);
            }
        } else if (!leftDown && draggingTransportScrubber) {
            draggingTransportScrubber = false;
            foley.triggerSound(FoleySound::Flip, 0.65f);
        } else if (leftDown && helpTabPressed) {
            const float dragDist = std::hypot(uiFmx - helpDragStartX, uiFmy - helpDragStartY);
            if (dragDist >= 8.0f) {
                helpDrawerDragging = true;
            }
            if (helpDrawerDragging) {
                helpDragPreviewEdge = nearestHelpDrawerEdge(static_cast<float>(width), static_cast<float>(height), uiFmx, uiFmy);
            }
        } else if (leftDown && isClickingSolEngineOrb) {
            const float dragDist = std::hypot(uiFmx - menuDragStartMouseX, uiFmy - menuDragStartMouseY);
            if (dragDist >= 6.0f) {
                isDraggingMenu = true;
            }
            if (isDraggingMenu) {
                const float halfW = static_cast<float>(width) * 0.5f;
                const float halfH = static_cast<float>(height) * 0.5f;
                const bool isLeft = (uiFmx < halfW);
                const bool isTop = (uiFmy < halfH);

                if (isLeft && isTop) dragPreviewAnchor = MenuAnchor::TopLeft;
                else if (!isLeft && isTop) dragPreviewAnchor = MenuAnchor::TopRight;
                else if (isLeft && !isTop) dragPreviewAnchor = MenuAnchor::BottomLeft;
                else dragPreviewAnchor = MenuAnchor::BottomRight;

                // Determine flow direction based on user's cursor position relative to the target corner:
                if (dragPreviewAnchor == MenuAnchor::BottomLeft) {
                    float distFromBottom = static_cast<float>(height) - uiFmy;
                    float distFromLeft = uiFmx;
                    dragPreviewFlowVertical = (distFromBottom > distFromLeft * 0.85f);
                } else if (dragPreviewAnchor == MenuAnchor::BottomRight) {
                    float distFromBottom = static_cast<float>(height) - uiFmy;
                    float distFromRight = static_cast<float>(width) - uiFmx;
                    dragPreviewFlowVertical = (distFromBottom > distFromRight * 0.85f);
                } else if (dragPreviewAnchor == MenuAnchor::TopLeft) {
                    float distFromTop = uiFmy;
                    float distFromLeft = uiFmx;
                    dragPreviewFlowVertical = (distFromTop > distFromLeft * 0.85f);
                } else { // TopRight
                    float distFromTop = uiFmy;
                    float distFromRight = static_cast<float>(width) - uiFmx;
                    dragPreviewFlowVertical = (distFromTop > distFromRight * 0.85f);
                }
            }
        } else if (leftDown && pressedToolbarBtn != BtnNone && !holdTriggered) {
            float dist = std::hypot(uiFmx - pressStartX, uiFmy - pressStartY);
            if (dist > 10.0f) {
                pressedToolbarBtn = BtnNone;
            } else if (static_cast<float>(now) - pressStartTime >= 0.35f) {
                if (pressedToolbarBtn == BtnNewDeal) {
                    holdTriggered = true;
                    playMenuOpen = true;
                    toolbarConfigOpen = false;
                    playMenuAnchorX = pressStartX;
                    playMenuAnchorY = pressStartY;
                    foley.triggerSound(FoleySound::WoodClick, 0.85f);
                } else if (pressedToolbarBtn == BtnToolbarResize) {
                    holdTriggered = true;
                    toolbarConfigOpen = true;
                    playMenuOpen = false;
                    autoPlayFxMenuOpen = false;
                    toolbarConfigAnchorX = pressStartX;
                    toolbarConfigAnchorY = pressStartY;
                    foley.triggerSound(FoleySound::WoodClick, 0.85f);
                } else if (pressedToolbarBtn == BtnAutoPlayFxToggle) {
                    holdTriggered = true;
                    anchorAutoPlayFxMenuToButton();
                    autoPlayFxMenuOpen = true;
                    copyMovesMenuOpen = false;
                    playMenuOpen = false;
                    toolbarConfigOpen = false;
                    foley.triggerSound(FoleySound::WoodClick, 0.85f);
                } else if (pressedToolbarBtn == BtnCopyMoves) {
                    holdTriggered = true;
                    anchorCopyMovesMenuToButton();
                    copyMovesMenuOpen = true;
                    autoPlayFxMenuOpen = false;
                    playMenuOpen = false;
                    toolbarConfigOpen = false;
                    foley.triggerSound(FoleySound::WoodClick, 0.85f);
                } else if (pressedToolbarBtn == BtnUndo || pressedToolbarBtn == BtnRedo) {
                    holdTriggered = true;
                    openHistoryTransport();
                }
            }
        } else if (leftDown && sandboxRotateDragging) {
            const float dragDist = std::hypot(uiFmx - sandboxRotateStartMouseX, uiFmy - sandboxRotateStartMouseY);
            if (dragDist > 5.0f && !sandboxRotateSnaps.empty()) {
                if (sandboxRotateLiveDeltaRad == 0.0f) {
                    // Push undo snapshot lazily once actual drag rotation begins
                    board.sandboxPushUndo();
                }
                const float curPtrAngle = std::atan2(boardFmy - sandboxRotatePivotY, boardFmx - sandboxRotatePivotX);
                float delta = curPtrAngle - sandboxRotateStartPtrAngle;
                constexpr float kLocalPi = 3.14159265358979323846f;
                while (delta > kLocalPi) delta -= 2.0f * kLocalPi;
                while (delta < -kLocalPi) delta += 2.0f * kLocalPi;

                const bool shiftHeld = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
                                       (glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
                if (shiftHeld) {
                    const float step = kLocalPi / 12.0f; // Crisp 15 deg snaps
                    delta = std::round(delta / step) * step;
                } else {
                    // Gentle magnetic detent near cardinal angles (0, +-90, +-180)
                    const float cardStep = kLocalPi * 0.5f;
                    const float nearestCard = std::round(delta / cardStep) * cardStep;
                    if (std::abs(delta - nearestCard) < 0.07f) {
                        delta = nearestCard;
                    }
                }
                if (std::abs(delta) < 0.0001f) delta = 0.0002f; // Mark drag started
                sandboxRotateLiveDeltaRad = delta;

                const float cs = std::cos(delta);
                const float sn = std::sin(delta);
                const float cw = board.cardWidth();
                const float ch = board.cardHeight();
                for (const auto& s : sandboxRotateSnaps) {
                    if (s.pileIdx < 0 || s.pileIdx >= static_cast<int>(board.piles().size())) continue;
                    auto& p = board.piles()[static_cast<size_t>(s.pileIdx)];
                    float newX = s.x;
                    float newY = s.y;
                    if (sandboxRotateSnaps.size() > 1) {
                        const float cx = s.x + cw * 0.5f - sandboxRotatePivotX;
                        const float cy = s.y + ch * 0.5f - sandboxRotatePivotY;
                        newX = sandboxRotatePivotX + cx * cs - cy * sn - cw * 0.5f;
                        newY = sandboxRotatePivotY + cx * sn + cy * cs - ch * 0.5f;
                    }
                    float newAng = s.angle + delta;
                    while (newAng > kLocalPi) newAng -= 2.0f * kLocalPi;
                    while (newAng < -kLocalPi) newAng += 2.0f * kLocalPi;
                    const float dx = newX - p.x;
                    const float dy = newY - p.y;
                    p.x = newX;
                    p.y = newY;
                    p.angle = newAng;
                    for (auto& c : p.cards) {
                        c.x += dx;
                        c.y += dy;
                        c.targetX += dx;
                        c.targetY += dy;
                        c.angle = newAng;
                        c.targetAngle = newAng;
                        c.elevation = 10.0f;
                    }
                }
            }
        } else if (leftDown && sandboxGroupDragging) {
            const float dx = boardFmx - sandboxGroupLastX;
            const float dy = boardFmy - sandboxGroupLastY;
            sandboxGroupLastX = boardFmx;
            sandboxGroupLastY = boardFmy;
            sanitizeSandboxSelection();
            for (int pIdx : sandboxSelectedPiles) {
                auto& p = board.piles()[static_cast<size_t>(pIdx)];
                p.x += dx;
                p.y += dy;
                for (auto& c : p.cards) {
                    c.x += dx;
                    c.y += dy;
                    c.targetX += dx;
                    c.targetY += dy;
                    c.elevation = 14.0f;
                    c.targetElevation = 14.0f;
                }
            }
            dragSoundAccumulator += std::hypot(dx, dy);
            if (dragSoundAccumulator > 72.0f) {
                foley.triggerSound(FoleySound::Drag, 0.30f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.22f);
                dragSoundAccumulator = 0.0f;
            }
        } else if (leftDown && sandboxMarqueeActive) {
            sandboxMarqueeCurX = boardFmx;
            sandboxMarqueeCurY = boardFmy;
            const float rx0 = std::min(sandboxMarqueeStartX, sandboxMarqueeCurX);
            const float ry0 = std::min(sandboxMarqueeStartY, sandboxMarqueeCurY);
            const float rx1 = std::max(sandboxMarqueeStartX, sandboxMarqueeCurX);
            const float ry1 = std::max(sandboxMarqueeStartY, sandboxMarqueeCurY);
            sandboxSelectedPiles.clear();
            if (std::hypot(rx1 - rx0, ry1 - ry0) > 6.0f) {
                const float cw = board.cardWidth();
                const float ch = board.cardHeight();
                for (size_t i = 0; i < board.piles().size(); ++i) {
                    const auto& p = board.piles()[i];
                    if (p.cards.empty()) continue;
                    float px0 = p.cards[0].x, py0 = p.cards[0].y;
                    float px1 = px0 + cw, py1 = py0 + ch;
                    for (const auto& c : p.cards) {
                        px0 = std::min(px0, c.x);
                        py0 = std::min(py0, c.y);
                        px1 = std::max(px1, c.x + cw);
                        py1 = std::max(py1, c.y + ch);
                    }
                    if (px1 >= rx0 && px0 <= rx1 && py1 >= ry0 && py0 <= ry1) {
                        sandboxSelectedPiles.push_back(static_cast<int>(i));
                    }
                }
            }
        } else if (leftDown && draggedPile >= 0 && !sandboxRightDragging) {
            float dx = static_cast<float>(boardFmx - lastDragMouseX);
            float dy = static_cast<float>(boardFmy - lastDragMouseY);
            lastDragMouseX = boardFmx;
            lastDragMouseY = boardFmy;
            dragOffsetX = static_cast<float>(boardFmx - dragStartMouseX);
            dragOffsetY = static_cast<float>(boardFmy - dragStartMouseY);
            // Sandbox Hold-to-Lift (250ms): holding a stack without moving promotes grab to the ENTIRE stack
            if (board.isSandbox() && !sandboxHoldPromoted && draggedCardIdx > 0 &&
                std::hypot(dragOffsetX, dragOffsetY) <= 6.0f &&
                (now - sandboxDragPressTime) >= 0.25 &&
                draggedPile < static_cast<int>(board.piles().size())) {
                const auto& hitP = board.piles()[static_cast<size_t>(draggedPile)];
                if (hitP.cards.size() > 1) {
                    draggedCardIdx = 0;
                    sandboxHoldPromoted = true;
                    dragGrabLocalX = boardFmx - hitP.cards[0].x;
                    dragGrabLocalY = boardFmy - hitP.cards[0].y;
                    const size_t initCount = std::min<size_t>(hitP.cards.size(), dragChainPosX.size());
                    for (size_t k = 0; k < initCount; ++k) {
                        dragChainPosX[k] = hitP.cards[k].x;
                        dragChainPosY[k] = hitP.cards[k].y;
                    }
                    dragChainCount = initCount;
                    dragChainInitialized = true;
                    foley.triggerSound(FoleySound::WoodClick, 0.72f, screenPan(fmx));
                }
            }
            dragSoundAccumulator += std::hypot(dx, dy);
            if (dragSoundAccumulator > 72.0f) {
                float speed = std::clamp(std::hypot(dx, dy) * 0.08f + 0.65f, 0.6f, 1.4f);
                foley.triggerSound(FoleySound::Drag, 0.32f * speed, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.22f);
                dragSoundAccumulator = 0.0f;
            }
        } else if (leftDown && helpOpen && (helpScroller.isPointerDown() || helpDraggingScrollbar)) {
            HelpOddsInfo oddsSnap;
            { std::lock_guard<std::mutex> lk(oddsMutex); oddsSnap = helpOdds; }
            const HelpSidebarLayout hl = buildHelpSidebarLayout(board, static_cast<float>(width), static_cast<float>(height), 0.0f, &oddsSnap);
            helpScroller.setBounds(hl.contentH, hl.viewH);
            if (helpDraggingScrollbar && helpScroller.maxOffset() > 1.0f) {
                const float trackY = hl.viewY + 4.0f;
                const float trackH = std::max(24.0f, hl.viewH - 8.0f);
                float thumbY = trackY;
                float thumbH = 24.0f;
                helpScroller.computeThumb(trackY, trackH, thumbY, thumbH);
                const float denom = std::max(1.0f, trackH - thumbH);
                const float frac = std::clamp((uiFmy - trackY - thumbH * 0.5f) / denom, 0.0f, 1.0f);
                helpScroller.setOffsetImmediate(frac * helpScroller.maxOffset());
            } else if (helpScroller.isPointerDown()) {
                helpScroller.moveDrag(uiFmx, uiFmy);
                if (helpScroller.isDragging()) {
                    helpPinnedTooltipText.clear();
                }
            }
        } else if (leftDown && (isGesturing || feltPanning)) {
            gestureCurX = fmx;
            gestureCurY = fmy;
            if (feltPanning) {
                panUserCameraBy(fmx - feltPanLastX, fmy - feltPanLastY);
                feltPanLastX = fmx;
                feltPanLastY = fmy;
                showcaseCam.userPanActive = true;
            }
        } else if (!modalOpen && !leftDown && prevLeftDown) {
            if (helpTabPressed) {
                if (helpDrawerDragging) {
                    auto& s = SettingsManager::instance().settings();
                    if (s.helpDrawerSameOrientation) {
                        s.helpDrawerPortraitEdge = helpDragPreviewEdge;
                        s.helpDrawerLandscapeEdge = helpDragPreviewEdge;
                    } else if (height > width) {
                        s.helpDrawerPortraitEdge = helpDragPreviewEdge;
                    } else {
                        s.helpDrawerLandscapeEdge = helpDragPreviewEdge;
                    }
                    SettingsManager::instance().save();
                    foley.triggerSound(FoleySound::WoodClick, 0.85f);
                } else if (!helpTabPressedWasHeader) {
                    helpOpen = !helpOpen;
                    if (!helpOpen) {
                        highlightedHelpZone = -1;
                        helpPinnedTooltipText.clear();
                    }
                    foley.triggerSound(FoleySound::WoodClick, 0.78f);
                }
                helpTabPressed = false;
                helpTabPressedWasHeader = false;
                helpDrawerDragging = false;
            } else if (helpScroller.isPointerDown() || helpDraggingScrollbar) {
                const bool wasScrollbar = helpDraggingScrollbar;
                const bool suppressClick = helpScroller.endDrag();
                helpDraggingScrollbar = false;
                if (helpOpen && !suppressClick && !wasScrollbar) {
                    HelpOddsInfo oddsSnap;
                    { std::lock_guard<std::mutex> lk(oddsMutex); oddsSnap = helpOdds; }
                    const HelpSidebarLayout hl = buildHelpSidebarLayout(board, static_cast<float>(width), static_cast<float>(height), helpScroller.offset(), &oddsSnap);
                    if (uiFmy >= hl.viewY && uiFmy <= hl.viewY + hl.viewH) {
                        bool hitRuleBadge = false;
                        for (const auto& rh : hl.ruleBadgeHits) {
                            if (uiFmx >= rh.x && uiFmx <= rh.x + rh.w && uiFmy >= rh.y && uiFmy <= rh.y + rh.h) {
                                if (helpPinnedTooltipText == rh.tooltip) {
                                    helpPinnedTooltipText.clear();
                                } else {
                                    helpPinnedTooltipText = rh.tooltip;
                                    helpPinnedTooltipX = rh.x + rh.w * 0.5f;
                                    helpPinnedTooltipY = rh.y;
                                }
                                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                                hitRuleBadge = true;
                                break;
                            }
                        }
                        if (hitRuleBadge) {
                            // Handled by rule-strip icon tap tooltip
                        } else {
                            helpPinnedTooltipText.clear();
                            if (helpLiveDemo.handleClick(uiFmx, uiFmy, foley)) {
                                // Handled by Live Demo transport controls
                            } else if (uiFmx >= hl.analyzeX && uiFmx <= hl.analyzeX + hl.analyzeW && uiFmy >= hl.analyzeY && uiFmy <= hl.analyzeY + hl.analyzeH) {
                                if (oddsSnap.running) cancelOddsAnalysis();
                                else startOddsAnalysis();
                                foley.triggerSound(FoleySound::WoodClick, 0.85f);
                            } else if (uiFmx >= hl.hintX && uiFmx <= hl.hintX + hl.hintW && uiFmy >= hl.hintY && uiFmy <= hl.hintY + hl.hintH) {
                                triggerAction(BtnHint);
                            } else if (uiFmx >= hl.solvableX && uiFmx <= hl.solvableX + hl.solvableW && uiFmy >= hl.solvableY && uiFmy <= hl.solvableY + hl.solvableH) {
                                triggerAction(BtnSolvableDeal);
                            } else if (uiFmx >= hl.gamesX && uiFmx <= hl.gamesX + hl.gamesW && uiFmy >= hl.gamesY && uiFmy <= hl.gamesY + hl.gamesH) {
                                triggerAction(BtnVariant);
                            } else if (uiFmx >= hl.docsX && uiFmx <= hl.docsX + hl.docsW && uiFmy >= hl.docsY && uiFmy <= hl.docsY + hl.docsH) {
                                openExternalUrl(gameDocsUrl(board.activeGameDef()));
                                foley.triggerSound(FoleySound::WoodClick, 0.85f);
                            } else {
                                for (const auto& zh : hl.zoneHits) {
                                    if (uiFmx >= zh.x && uiFmx <= zh.x + zh.w && uiFmy >= zh.y && uiFmy <= zh.y + zh.h) {
                                        int zIdx = static_cast<int>(zh.zoneIndex);
                                        highlightedHelpZone = zIdx;
                                        if (zIdx >= 0 && static_cast<size_t>(zIdx) < board.piles().size()) {
                                            float zx = 0.0f, zy = 0.0f, zw = 0.0f, zb = 0.0f;
                                            computeZoneHighlightBounds(board, zIdx, zx, zy, zw, zb);
                                            ThemePalette hpal = getPalette(board.tableTheme());
                                            magicParticles.spawnZoneBurst(zx, zy, zw, zb, hpal.accentR, hpal.accentG, hpal.accentB);
                                        }
                                        foley.triggerSound(FoleySound::WoodClick, 0.75f);
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            } else if (pressedToolbarBtn != BtnNone) {
                if (!holdTriggered && hoveredBtn == pressedToolbarBtn) {
                    if (pressedToolbarBtn == BtnToolbarResize) {
                        auto& s = SettingsManager::instance().settings();
                        int nextScale = (static_cast<int>(s.toolbarScale) + 1) % 3;
                        s.toolbarScale = static_cast<ToolbarScale>(nextScale);
                        SettingsManager::instance().save();
                        foley.triggerSound(FoleySound::WoodClick, 0.9f);
                    } else {
                        triggerAction(pressedToolbarBtn);
                    }
                }
                pressedToolbarBtn = BtnNone;
                holdTriggered = false;
            } else if (isClickingSolEngineOrb) {
                if (isDraggingMenu) {
                    menuAnchor = dragPreviewAnchor;
                    menuFlowVertical = dragPreviewFlowVertical;
                    auto& s = SettingsManager::instance().settings();
                    s.menuAnchor = menuAnchor;
                    s.menuFlowVertical = menuFlowVertical;
                    SettingsManager::instance().save();
                    foley.triggerSound(FoleySound::WoodClick, 0.9f);
                } else {
                    triggerAction(BtnSettings);
                }
                isClickingSolEngineOrb = false;
                isDraggingMenu = false;
            } else if (sandboxRotateDragging) {
                const float dragDist = std::hypot(uiFmx - sandboxRotateStartMouseX, uiFmy - sandboxRotateStartMouseY);
                sandboxRotateDragging = false;
                sanitizeSandboxSelection();
                if (dragDist <= 5.0f && !sandboxSelectedPiles.empty()) {
                    // Click on Rotate Handle: double-click resets to 0 deg; single-click rotates +15 deg (+45 deg with Shift)
                    if (now - lastSandboxRotateClickTime <= 0.35) {
                        if (board.sandboxResetRotation(sandboxSelectedPiles)) {
                            SessionManager::instance().saveSession(board);
                            foley.triggerSound(FoleySound::Snap, 0.72f, screenPan(fmx));
                        }
                        lastSandboxRotateClickTime = -10.0;
                    } else {
                        lastSandboxRotateClickTime = now;
                        const bool shiftHeld = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
                                               (glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
                        const float step = shiftHeld ? (3.14159265f * 0.25f) : (3.14159265f / 12.0f);
                        if (board.sandboxRotatePiles(sandboxSelectedPiles, step)) {
                            SessionManager::instance().saveSession(board);
                            foley.triggerSound(FoleySound::Snap, 0.65f, screenPan(fmx));
                        }
                    }
                } else {
                    board.computeLayout(static_cast<float>(width), static_cast<float>(height), false);
                    SessionManager::instance().saveSession(board);
                    foley.triggerSound(FoleySound::Place, 0.72f, screenPan(fmx));
                }
                sandboxRotateSnaps.clear();
                sandboxRotateLiveDeltaRad = 0.0f;
            } else if (sandboxGroupDragging) {
                sandboxGroupDragging = false;
                sanitizeSandboxSelection();
                const float padX = std::max(8.0f, board.safeLeft() + 6.0f);
                const float padY = std::max(8.0f, board.safeTop() + 6.0f);
                const float maxX = std::max(padX, board.viewportWidth() - std::max(8.0f, board.safeRight() + 6.0f) - board.cardWidth());
                const float maxY = std::max(padY, board.viewportHeight() - std::max(48.0f, board.safeBottom() + 42.0f) - board.cardHeight());
                int32_t nextZ = board.sandboxNextZIndex();
                for (int pIdx : sandboxSelectedPiles) {
                    auto& p = board.piles()[static_cast<size_t>(pIdx)];
                    p.x = std::clamp(p.x, padX, maxX);
                    p.y = std::clamp(p.y, padY, maxY);
                    p.zIndex = nextZ++;
                    for (auto& c : p.cards) {
                        c.targetElevation = 0.0f;
                    }
                }
                board.computeLayout(static_cast<float>(width), static_cast<float>(height), false);
                SessionManager::instance().saveSession(board);
                foley.triggerSound(FoleySound::Place, 0.85f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.0f);
            } else if (sandboxMarqueeActive) {
                sandboxMarqueeActive = false;
                const float mDist = std::hypot(sandboxMarqueeCurX - sandboxMarqueeStartX,
                                               sandboxMarqueeCurY - sandboxMarqueeStartY);
                if (mDist <= 6.0f) {
                    sandboxSelectedPiles.clear();
                } else if (!sandboxSelectedPiles.empty()) {
                    foley.triggerSound(FoleySound::WoodClick, 0.55f, screenPan(fmx));
                }
            } else if (draggedPile >= 0 && !sandboxRightDragging) {
                const float dragDist = std::hypot(dragOffsetX, dragOffsetY);
                bool moved = false;

                if (board.isSandbox()) {
                    if (draggedPile < static_cast<int>(board.piles().size()) &&
                        draggedCardIdx >= 0 &&
                        static_cast<size_t>(draggedCardIdx) < board.piles()[static_cast<size_t>(draggedPile)].cards.size()) {
                        if (dragDist <= 6.0f) {
                            const auto& p = board.piles()[static_cast<size_t>(draggedPile)];
                            const bool isLooseOrFanned = (p.cards.size() == 1) ||
                                (std::abs(p.fanDirX) > 0.01f || std::abs(p.fanDirY) > 0.01f);
                            const bool isDoubleTap = isLooseOrFanned &&
                                (now - lastSandboxTapTime <= 0.35) &&
                                (lastSandboxTapPile == draggedPile) &&
                                (lastSandboxTapCard == draggedCardIdx);
                            if (isDoubleTap) {
                                if (board.sandboxFlipCard(draggedPile, draggedCardIdx)) {
                                    SessionManager::instance().saveSession(board);
                                    foley.triggerSound(FoleySound::Flip, 0.82f, screenPan(fmx));
                                }
                                lastSandboxTapTime = -10.0;
                                lastSandboxTapPile = -1;
                                lastSandboxTapCard = -1;
                                sandboxSelectedPiles = { draggedPile };
                            } else {
                                lastSandboxTapTime = now;
                                lastSandboxTapPile = draggedPile;
                                lastSandboxTapCard = draggedCardIdx;
                                sandboxSelectedPiles = { draggedPile };
                            }
                        } else {
                            auto& srcPile = board.piles()[static_cast<size_t>(draggedPile)];
                            const Card& lead = srcPile.cards[static_cast<size_t>(draggedCardIdx)];
                            const float dropX = lead.x + dragOffsetX;
                            const float dropY = lead.y + dragOffsetY;
                            const float dropCx = dropX + board.cardWidth() * 0.5f;
                            const float dropCy = dropY + board.cardHeight() * 0.5f;

                            for (size_t cIdx = static_cast<size_t>(draggedCardIdx); cIdx < srcPile.cards.size(); ++cIdx) {
                                const size_t k = cIdx - static_cast<size_t>(draggedCardIdx);
                                if (dragChainInitialized && k < dragChainCount) {
                                    srcPile.cards[cIdx].x = dragChainPosX[k];
                                    srcPile.cards[cIdx].y = dragChainPosY[k];
                                } else {
                                    srcPile.cards[cIdx].x += dragOffsetX;
                                    srcPile.cards[cIdx].y += dragOffsetY;
                                }
                                srcPile.cards[cIdx].elevation = std::max(10.0f, 16.0f - static_cast<float>(k) * 0.55f);
                            }

                            bool cascadeIntent = false;
                            const int targetPile = board.sandboxHitTestDropTarget(draggedPile, dropCx, dropCy, cascadeIntent);
                            int landedPile = -1;
                            if (targetPile >= 0) {
                                landedPile = board.sandboxDropOntoPile(draggedPile, draggedCardIdx, targetPile, cascadeIntent);
                            } else {
                                landedPile = board.sandboxDropToNewPile(draggedPile, draggedCardIdx, dropX, dropY, false);
                            }
                            moved = (landedPile >= 0);
                            if (moved && sandboxHoldPromoted) {
                                sandboxSelectedPiles = { landedPile };
                            } else {
                                sandboxSelectedPiles.clear();
                            }
                        }
                    }
                    if (moved) {
                        SessionManager::instance().saveSession(board);
                        foley.triggerSound(FoleySound::Place, 0.85f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.0f);
                    }
                    draggedPile = -1;
                    draggedCardIdx = -1;
                    dragOffsetX = 0.0f;
                    dragOffsetY = 0.0f;
                    dragChainInitialized = false;
                    dragChainCount = 0;
                    sandboxHoldPromoted = false;
                } else {
                bool startedClickDrag = false;
                if (draggedPile < static_cast<int>(board.piles().size()) &&
                    draggedCardIdx >= 0 &&
                    static_cast<size_t>(draggedCardIdx) < board.piles()[static_cast<size_t>(draggedPile)].cards.size()) {

                    if (dragDist <= 6.0f) {
                        uint8_t smartDst = 0;
                        if (board.findSmartMoveDest(static_cast<uint8_t>(draggedPile),
                                                    static_cast<size_t>(draggedCardIdx),
                                                    smartDst)) {
                            const uint8_t srcP = static_cast<uint8_t>(draggedPile);
                            const size_t srcC = static_cast<size_t>(draggedCardIdx);
                            draggedPile = -1;
                            draggedCardIdx = -1;
                            dragOffsetX = 0.0f;
                            dragOffsetY = 0.0f;
                            startClickDrag(srcP, srcC, smartDst);
                            startedClickDrag = true;
                            moved = true;
                        } else {
                            moved = board.smartMove(static_cast<uint8_t>(draggedPile), static_cast<size_t>(draggedCardIdx));
                            if (moved) {
                                notifyGuidedPlayerMove(SolverMove{SolverMove::Action::ClickCard,
                                                                  static_cast<uint8_t>(draggedPile),
                                                                  static_cast<uint8_t>(draggedPile),
                                                                  static_cast<uint8_t>(draggedCardIdx)});
                            }
                        }
                    } else {
                        auto& srcPile = board.piles()[static_cast<size_t>(draggedPile)];
                        const Card& lead = srcPile.cards[static_cast<size_t>(draggedCardIdx)];
                        const float dropCx = lead.x + dragOffsetX + board.cardWidth() * 0.5f;
                        const float dropCy = lead.y + dragOffsetY + board.cardHeight() * 0.5f;
                        int bestTarget = board.findBestDropPile(static_cast<uint8_t>(draggedPile),
                                                                static_cast<size_t>(draggedCardIdx),
                                                                dropCx, dropCy);

                        for (size_t cIdx = static_cast<size_t>(draggedCardIdx); cIdx < srcPile.cards.size(); ++cIdx) {
                            const size_t k = cIdx - static_cast<size_t>(draggedCardIdx);
                            if (dragChainInitialized && k < dragChainCount) {
                                srcPile.cards[cIdx].x = dragChainPosX[k];
                                srcPile.cards[cIdx].y = dragChainPosY[k];
                                srcPile.cards[cIdx].angle += dragChainAngles[k];
                            } else {
                                srcPile.cards[cIdx].x += dragOffsetX;
                                srcPile.cards[cIdx].y += dragOffsetY;
                            }
                            srcPile.cards[cIdx].elevation = std::max(10.0f, 16.0f - static_cast<float>(k) * 0.55f);
                        }

                        if (bestTarget >= 0) {
                            moved = board.executeMove(static_cast<uint8_t>(draggedPile),
                                                      static_cast<size_t>(draggedCardIdx),
                                                      static_cast<uint8_t>(bestTarget));
                            if (moved) {
                                notifyGuidedPlayerMove(SolverMove{SolverMove::Action::MoveCards,
                                                                  static_cast<uint8_t>(draggedPile),
                                                                  static_cast<uint8_t>(bestTarget),
                                                                  static_cast<uint8_t>(draggedCardIdx)});
                            }
                        }
                    }
                }

                if (!startedClickDrag) {
                    float dropPan = screenPan(static_cast<float>(fmx));
                    float dropY = screenYNorm(static_cast<float>(fmy));
                    if (moved) {
                        foley.triggerSound(FoleySound::Place, 0.85f, dropPan, 1.0f, dropY, 0.0f);
                    } else if (dragDist > 6.0f) {
                        foley.triggerSound(FoleySound::Place, 0.65f, dropPan, 1.0f, dropY, 0.0f);
                    }
                    draggedPile = -1;
                    draggedCardIdx = -1;
                    dragOffsetX = 0.0f;
                    dragOffsetY = 0.0f;
                    dragChainInitialized = false;
                    dragChainCount = 0;
                }
                }
            } else if (isGesturing || feltPanning) {
                const bool wasGesturing = isGesturing;
                const bool wasFeltPan = feltPanning;
                isGesturing = false;
                feltPanning = false;
                if (!middleDown && !pinchActive) {
                    showcaseCam.userPanActive = false;
                }
                const float gdx = gestureCurX - gestureStartX;
                const float gdy = gestureCurY - gestureStartY;
                const float gdist = std::hypot(gdx, gdy);

                if (gdist <= 10.0f) {
                    if (now - lastFeltTapTime <= 0.32 &&
                        std::hypot(gestureCurX - lastFeltTapX, gestureCurY - lastFeltTapY) <= 28.0f) {
                        if (showcaseCam.userZoom > 1.002f) {
                            resetUserCamera();
                        }
                        lastFeltTapTime = -10.0;
                    } else {
                        lastFeltTapTime = now;
                        lastFeltTapX = gestureCurX;
                        lastFeltTapY = gestureCurY;
                    }
                } else if (wasGesturing && !wasFeltPan && showcaseCam.userZoom <= 1.002f && showcaseCam.zoom <= 1.002f && gdist > 36.0f) {
                    if (std::abs(gdx) > std::abs(gdy) * 1.25f) {
                        if (gdx < 0.0f) {
                            // Swipe Left on Felt -> UNDO
                            triggerAction(BtnUndo);
                        } else {
                            // Swipe Right on Felt -> REDO
                            triggerAction(BtnRedo);
                        }
                    } else if (gdy < -30.0f && std::abs(gdy) > std::abs(gdx) * 1.25f) {
                        // Swipe Up on Felt -> AUTO-PLAY
                        triggerAction(BtnAutoPlay);
                    } else if (gdy > 30.0f && std::abs(gdy) > std::abs(gdx) * 1.25f) {
                        // Swipe Down on Felt -> HINT
                        triggerAction(BtnHint);
                    }
                }
            }
        }

        if (!modalOpen && rightDown && !prevRightDown) {
            if (hoveredBtn == BtnNewDeal) {
                playMenuOpen = true;
                toolbarConfigOpen = false;
                playMenuAnchorX = fmx;
                playMenuAnchorY = fmy;
                foley.triggerSound(FoleySound::WoodClick, 0.85f);
            } else if (hoveredBtn == BtnToolbarResize) {
                toolbarConfigOpen = true;
                playMenuOpen = false;
                autoPlayFxMenuOpen = false;
                toolbarConfigAnchorX = fmx;
                toolbarConfigAnchorY = fmy;
                foley.triggerSound(FoleySound::WoodClick, 0.85f);
            } else if (hoveredBtn == BtnAutoPlayFxToggle || hoveredBtn == BtnAutoPlayFxMenu) {
                anchorAutoPlayFxMenuToButton();
                autoPlayFxMenuOpen = true;
                copyMovesMenuOpen = false;
                playMenuOpen = false;
                toolbarConfigOpen = false;
                foley.triggerSound(FoleySound::WoodClick, 0.85f);
            } else if (hoveredBtn == BtnCopyMoves || hoveredBtn == BtnCopyMovesMenu) {
                anchorCopyMovesMenuToButton();
                copyMovesMenuOpen = true;
                autoPlayFxMenuOpen = false;
                playMenuOpen = false;
                toolbarConfigOpen = false;
                foley.triggerSound(FoleySound::WoodClick, 0.85f);
            } else if (hoveredBtn == BtnUndo || hoveredBtn == BtnRedo) {
                openHistoryTransport();
            } else if (hoveredBtn < 0) {
                int hitPile = -1;
                int hitCard = -1;
                if (board.isSandbox() && sandboxRotateHandleVisible &&
                    std::hypot(uiFmx - sandboxRotateHandleX, uiFmy - sandboxRotateHandleY) <= (sandboxRotateHandleR + 6.0f)) {
                    // Right-click on Rotate Handle -> rotate counter-clockwise (-15 deg, or -45 deg with Shift)
                    sanitizeSandboxSelection();
                    const bool shiftHeld = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
                                           (glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
                    const float step = shiftHeld ? -(3.14159265f * 0.25f) : -(3.14159265f / 12.0f);
                    if (board.sandboxRotatePiles(sandboxSelectedPiles, step)) {
                        SessionManager::instance().saveSession(board);
                        foley.triggerSound(FoleySound::Snap, 0.65f, screenPan(fmx));
                    }
                } else if (board.isSandbox() &&
                    board.hitTestCard(boardFmx, boardFmy, hitPile, hitCard) && hitPile >= 0 && hitCard >= 0) {
                    // Right-drag in Sandbox immediately lifts the ENTIRE stack; quick right-click flips it
                    draggedPile = hitPile;
                    draggedCardIdx = 0;
                    sandboxRightDragging = true;
                    sandboxRightHitCard = hitCard;
                    sandboxHoldPromoted = true;
                    dragStartMouseX = boardFmx;
                    dragStartMouseY = boardFmy;
                    lastDragMouseX = boardFmx;
                    lastDragMouseY = boardFmy;
                    dragSoundAccumulator = 0.0f;
                    dragOffsetX = 0.0f;
                    dragOffsetY = 0.0f;
                    prevDragOffsetX = 0.0f;
                    prevDragOffsetY = 0.0f;
                    dragPivotAngle = 0.0f;
                    dragPivotVel = 0.0f;
                    dragChainAngles.fill(0.0f);
                    dragChainVels.fill(0.0f);
                    dragChainVelX.fill(0.0f);
                    dragChainVelY.fill(0.0f);
                    dragChainCount = 0;
                    dragChainInitialized = false;
                    const auto& hitP = board.piles()[static_cast<size_t>(hitPile)];
                    if (!hitP.cards.empty()) {
                        dragGrabLocalX = boardFmx - hitP.cards[0].x;
                        dragGrabLocalY = boardFmy - hitP.cards[0].y;
                        const size_t initCount = std::min<size_t>(hitP.cards.size(), dragChainPosX.size());
                        for (size_t k = 0; k < initCount; ++k) {
                            dragChainPosX[k] = hitP.cards[k].x;
                            dragChainPosY[k] = hitP.cards[k].y;
                        }
                        dragChainCount = initCount;
                        dragChainInitialized = true;
                    }
                    foley.triggerSound(FoleySound::Snap, 0.72f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.06f);
                } else if (board.gameStatus() != GameStatus::Defeat &&
                    board.hitTestCard(boardFmx, boardFmy, hitPile, hitCard) && hitPile >= 0 && hitCard >= 0) {
                    commitClickDrag();
                    uint8_t smartDst = 0;
                    if (board.findSmartMoveDest(static_cast<uint8_t>(hitPile), static_cast<size_t>(hitCard), smartDst)) {
                        startClickDrag(static_cast<uint8_t>(hitPile), static_cast<size_t>(hitCard), smartDst);
                    } else if (board.smartMove(static_cast<uint8_t>(hitPile), static_cast<size_t>(hitCard))) {
                        notifyGuidedPlayerMove(SolverMove{SolverMove::Action::ClickCard,
                                                          static_cast<uint8_t>(hitPile),
                                                          static_cast<uint8_t>(hitPile),
                                                          static_cast<uint8_t>(hitCard)});
                        foley.triggerSound(FoleySound::Place, 0.85f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.0f);
                    }
                } else {
                    playMenuOpen = false;
                    toolbarConfigOpen = false;
                    settingsDialog.open(activeGameId(), board.activeGameDef().name);
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                }
            }
        }
        // Sandbox right-drag update & release
        if (!modalOpen && sandboxRightDragging && draggedPile >= 0) {
            if (rightDown) {
                float dx = static_cast<float>(boardFmx - lastDragMouseX);
                float dy = static_cast<float>(boardFmy - lastDragMouseY);
                lastDragMouseX = boardFmx;
                lastDragMouseY = boardFmy;
                dragOffsetX = static_cast<float>(boardFmx - dragStartMouseX);
                dragOffsetY = static_cast<float>(boardFmy - dragStartMouseY);
                dragSoundAccumulator += std::hypot(dx, dy);
                if (dragSoundAccumulator > 72.0f) {
                    foley.triggerSound(FoleySound::Drag, 0.30f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.22f);
                    dragSoundAccumulator = 0.0f;
                }
            } else {
                const float dragDist = std::hypot(dragOffsetX, dragOffsetY);
                if (board.isSandbox() && draggedPile < static_cast<int>(board.piles().size())) {
                    if (dragDist <= 6.0f) {
                        const auto& p = board.piles()[static_cast<size_t>(draggedPile)];
                        const bool isFanned = (std::abs(p.fanDirX) > 0.01f || std::abs(p.fanDirY) > 0.01f);
                        bool flipped = false;
                        if (isFanned && sandboxRightHitCard >= 0 && static_cast<size_t>(sandboxRightHitCard) < p.cards.size()) {
                            flipped = board.sandboxFlipCard(draggedPile, sandboxRightHitCard);
                        } else {
                            flipped = board.sandboxFlipPiles({ draggedPile });
                        }
                        if (flipped) {
                            SessionManager::instance().saveSession(board);
                            foley.triggerSound(FoleySound::Flip, 0.82f, screenPan(fmx));
                            sandboxSelectedPiles = { draggedPile };
                        }
                    } else {
                        auto& srcPile = board.piles()[static_cast<size_t>(draggedPile)];
                        if (!srcPile.cards.empty()) {
                            const float dropX = srcPile.cards[0].x + dragOffsetX;
                            const float dropY = srcPile.cards[0].y + dragOffsetY;
                            const float dropCx = dropX + board.cardWidth() * 0.5f;
                            const float dropCy = dropY + board.cardHeight() * 0.5f;
                            for (size_t k = 0; k < srcPile.cards.size(); ++k) {
                                if (dragChainInitialized && k < dragChainCount) {
                                    srcPile.cards[k].x = dragChainPosX[k];
                                    srcPile.cards[k].y = dragChainPosY[k];
                                } else {
                                    srcPile.cards[k].x += dragOffsetX;
                                    srcPile.cards[k].y += dragOffsetY;
                                }
                                srcPile.cards[k].elevation = std::max(10.0f, 16.0f - static_cast<float>(k) * 0.55f);
                            }
                            bool cascadeIntent = false;
                            const int targetPile = board.sandboxHitTestDropTarget(draggedPile, dropCx, dropCy, cascadeIntent);
                            int landedPile = (targetPile >= 0)
                                ? board.sandboxDropOntoPile(draggedPile, 0, targetPile, cascadeIntent)
                                : board.sandboxDropToNewPile(draggedPile, 0, dropX, dropY, false);
                            if (landedPile >= 0) {
                                sandboxSelectedPiles = { landedPile };
                                SessionManager::instance().saveSession(board);
                                foley.triggerSound(FoleySound::Place, 0.85f, screenPan(fmx), 1.0f, screenYNorm(fmy), 0.0f);
                            }
                        }
                    }
                }
                sandboxRightDragging = false;
                sandboxRightHitCard = -1;
                sandboxHoldPromoted = false;
                draggedPile = -1;
                draggedCardIdx = -1;
                dragOffsetX = 0.0f;
                dragOffsetY = 0.0f;
                dragChainInitialized = false;
                dragChainCount = 0;
            }
        }

        if (!modalOpen && !screensaverActive && !playMenuOpen && !toolbarConfigOpen && !autoPlayController.isActive()) {
            if (middleDown && !prevMiddleDown) {
                midPanLastX = fmx;
                midPanLastY = fmy;
                if (now - lastMiddleClickTime <= 0.32) {
                    resetUserCamera();
                    lastMiddleClickTime = -10.0;
                } else {
                    lastMiddleClickTime = now;
                }
            } else if (middleDown) {
                if (showcaseCam.userZoom > 1.002f) {
                    panUserCameraBy(fmx - midPanLastX, fmy - midPanLastY);
                    showcaseCam.userPanActive = true;
                }
                midPanLastX = fmx;
                midPanLastY = fmy;
            } else if (!middleDown && prevMiddleDown) {
                if (!feltPanning && !pinchActive) {
                    showcaseCam.userPanActive = false;
                }
            }
        } else if (!middleDown && prevMiddleDown && !feltPanning && !pinchActive) {
            showcaseCam.userPanActive = false;
        }

        prevLeftDown = leftDown;
        prevRightDown = rightDown;
        prevMiddleDown = middleDown;

        auto edgeKey = [&](int key, bool& prev) -> bool {
            bool down = glfwGetKey(window, key) == GLFW_PRESS;
            bool trig = down && !prev;
            prev = down;
            return trig;
        };

#if defined(_WIN32)
        if (edgeKey(GLFW_KEY_F12, prevKeyF12) && !loadingDialog.isOpen() && !asyncManager.isBusy.load()) {
            requestScreenshotCapture();
        }
#endif

        if (loadingDialog.isOpen() || asyncManager.isBusy.load()) {
            if (loadingDialog.isOpen()) {
                for (const auto& ev : pendingKeyEvents) {
                    if (ev.action == GLFW_PRESS && ev.key == GLFW_KEY_ESCAPE) {
                        loadingDialog.handleKey(ev.key, ev.action, ev.mods);
                    }
                }
            }
            prevKeyEsc = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
            pendingKeyEvents.clear();
        } else if (commandPaletteDialog.isOpen()) {
            for (const auto& ev : pendingKeyEvents) {
                if (!commandPaletteDialog.isOpen()) break;
                commandPaletteDialog.handleKey(ev.key, ev.action, ev.mods, foley);
            }
            prevKeyEsc = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
            prevKeyEnter = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS);
            pendingKeyEvents.clear();
        } else if (gistImportDialog.isOpen()) {
            for (const auto& ev : pendingKeyEvents) {
                if (!gistImportDialog.isOpen()) break;
                gistImportDialog.handleKey(ev.key, ev.action, ev.mods, window, foley);
            }
            prevKeyEsc = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
            prevKeyEnter = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS);
            pendingKeyEvents.clear();
        } else if (statsDialog.isOpen()) {
            for (const auto& ev : pendingKeyEvents) {
                if (!statsDialog.isOpen()) break;
                statsDialog.handleKey(ev.key, ev.action, ev.mods, foley);
            }
            prevKeyEsc = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
            pendingKeyEvents.clear();
        } else if (seedDialog.isOpen()) {
            for (const auto& ev : pendingKeyEvents) {
                if (!seedDialog.isOpen()) break;
                seedDialog.handleKey(ev.key, ev.action, ev.mods, board, foley, window);
            }
            prevKeyEsc = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
            prevKeyEnter = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS);
            pendingKeyEvents.clear();
        } else if (gameBrowserDialog.isOpen()) {
            for (const auto& ev : pendingKeyEvents) {
                if (!gameBrowserDialog.isOpen()) break;
                gameBrowserDialog.handleKey(ev.key, ev.action, ev.mods, board, foley);
            }
            prevKeyEsc = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
            prevKeyEnter = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS);
            pendingKeyEvents.clear();
        } else if (victoryPreview.active) {
            pendingKeyEvents.clear();
            if (edgeKey(GLFW_KEY_ESCAPE, prevKeyEsc)) {
                const bool reopen = victoryPreview.reopenSettingsOnExit;
                victoryPreview.active = false;
                victoryPreview.elapsedSec = 0.0f;
                victoryScript.reset();
                victoryAudio.reset();
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                if (reopen) {
                    settingsDialog.open(activeGameId(), board.activeGameDef().name);
                }
            }
        } else if (settingsDialog.isOpen()) {
            for (const auto& ev : pendingKeyEvents) {
                if (!settingsDialog.isOpen()) break;
                settingsDialog.handleKey(ev.key, ev.action, ev.mods, board, foley);
            }
            prevKeyEsc = (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
            prevKeyEnter = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS);
            pendingKeyEvents.clear();
        } else if (screensaverActive) {
            pendingKeyEvents.clear();
            if (edgeKey(GLFW_KEY_ESCAPE, prevKeyEsc)) {
                exitScreensaverMode(true);
            }
            if (edgeKey(GLFW_KEY_A, prevKeyA)) {
                if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) {
                    exitScreensaverMode(true);
                }
            }
            const bool isAlt = (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS) ||
                               (glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS);
            const bool keyEnter = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS) ||
                                  (glfwGetKey(window, GLFW_KEY_KP_ENTER) == GLFW_PRESS);
            const bool keyF11 = glfwGetKey(window, GLFW_KEY_F11) == GLFW_PRESS;
            const bool isFullscreenTrigger = (keyF11 && !prevKeyF11) || (isAlt && keyEnter && !prevKeyEnter);
            prevKeyF11 = keyF11;
            prevKeyEnter = keyEnter;
            if (isFullscreenTrigger) {
                toggleFullscreen();
            }
        } else {
            pendingKeyEvents.clear();
            if (edgeKey(GLFW_KEY_N, prevKeyN)) {
                if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) {
                    triggerAction(BtnSolvableDeal);
                } else {
                    triggerAction(BtnNewDeal);
                }
            }
            if (edgeKey(GLFW_KEY_R, prevKeyR)) triggerAction(BtnRestart);
            if (edgeKey(GLFW_KEY_Z, prevKeyZ)) triggerAction(BtnUndo);
            if (edgeKey(GLFW_KEY_Y, prevKeyY)) triggerAction(BtnRedo);
            if (edgeKey(GLFW_KEY_H, prevKeyH)) triggerAction(BtnHint);
            if (edgeKey(GLFW_KEY_A, prevKeyA)) {
                if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) {
                    enterScreensaverMode();
                } else {
                    triggerAction(BtnAutoPlay);
                }
            }
            if (edgeKey(GLFW_KEY_T, prevKeyT)) triggerAction(BtnTheme);
            if (edgeKey(GLFW_KEY_D, prevKeyD)) triggerAction(BtnDeck);
            if (edgeKey(GLFW_KEY_W, prevKeyW)) triggerAction(BtnCardWear);
            if (edgeKey(GLFW_KEY_S, prevKeyS)) triggerAction(BtnCardStock);
            if (edgeKey(GLFW_KEY_C, prevKeyC)) triggerAction(BtnCardCorners);
            if (edgeKey(GLFW_KEY_M, prevKeyM)) {
                commandPaletteDialog.open();
                commandPaletteDialog.setSearchQuery("m");
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
            }
            if (edgeKey(GLFW_KEY_J, prevKeyJ)) triggerAction(BtnDeviation);
            if (edgeKey(GLFW_KEY_O, prevKeyO)) triggerAction(BtnSettings);
            if (edgeKey(GLFW_KEY_G, prevKeyG)) triggerAction(BtnVariant);
            if (edgeKey(GLFW_KEY_L, prevKeyL)) {
                lightController.cyclePreset();
                SettingsManager::instance().settings().lightingPreset = lightController.getPreset();
                SettingsManager::instance().save();
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                std::cout << "[SolEngine] Dynamic lighting switched to: " << lightController.getPresetName() << std::endl;
            }
            if (edgeKey(GLFW_KEY_F1, prevKeyF1)) {
                helpOpen = !helpOpen;
                if (!helpOpen) {
                    highlightedHelpZone = -1;
                    helpPinnedTooltipText.clear();
                    helpScroller.cancelDrag();
                    helpDraggingScrollbar = false;
                }
                foley.triggerSound(FoleySound::Flip, 0.75f);
            }
            if (edgeKey(GLFW_KEY_F2, prevKeyF2)) {
                triggerAction(BtnStatsDialog);
            }
            if (edgeKey(GLFW_KEY_ESCAPE, prevKeyEsc)) {
                if (helpOpen) {
                    helpOpen = false;
                    highlightedHelpZone = -1;
                    helpScroller.cancelDrag();
                    helpDraggingScrollbar = false;
                } else if (playMenuOpen) {
                    playMenuOpen = false;
                } else if (toolbarConfigOpen) {
                    toolbarConfigOpen = false;
                } else if (autoPlayFxMenuOpen) {
                    autoPlayFxMenuOpen = false;
                } else if (copyMovesMenuOpen) {
                    copyMovesMenuOpen = false;
                } else if (layoutFilterOpen) {
                    layoutFilterOpen = false;
                } else if (menuOpen) {
                    menuOpen = false;
                } else if (autoPlayController.isActive()) {
                    autoPlayController.stop();
                } else if (board.isSandbox() && !sandboxSelectedPiles.empty()) {
                    sandboxSelectedPiles.clear();
                    foley.triggerSound(FoleySound::WoodClick, 0.55f);
                } else {
                    triggerAction(BtnSettings);
                }
            }
            if (edgeKey(GLFW_KEY_SPACE, prevKeySpace)) {
                if (autoPlayController.isActive()) {
                    autoPlayController.togglePlayPause(&board);
                } else {
                    dealStats.flags |= StatsFlag_UsedAutoPlay;
                    autoPlayController.start(board);
                }
            }
            const bool isCtrl = (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) ||
                                (glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS);
            const bool isShift = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
                                 (glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
            if (edgeKey(GLFW_KEY_K, prevKeyK)) {
                if (isCtrl) {
                    commandPaletteDialog.open();
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                } else if (board.isSandbox()) {
                    sanitizeSandboxSelection();
                    std::vector<int> targets = sandboxSelectedPiles;
                    if (targets.empty()) {
                        int hp = -1, hc = -1;
                        if (board.hitTestCard(boardFmx, boardFmy, hp, hc) && hp >= 0) targets.push_back(hp);
                    }
                    executeSandboxPillAction("shuffle", targets);
                }
            }
            // Free Table / Sandbox non-conflicting hotkeys (V=Flip, U=Fan, B=Gather, Q/E=Rotate)
            if (board.isSandbox()) {
                auto resolveSandboxTargets = [&]() -> std::vector<int> {
                    sanitizeSandboxSelection();
                    if (!sandboxSelectedPiles.empty()) return sandboxSelectedPiles;
                    int hp = -1, hc = -1;
                    if (board.hitTestCard(boardFmx, boardFmy, hp, hc) && hp >= 0) return { hp };
                    return {};
                };
                if (edgeKey(GLFW_KEY_V, prevKeyV)) {
                    auto targets = resolveSandboxTargets();
                    executeSandboxPillAction("flip", targets);
                }
                if (edgeKey(GLFW_KEY_U, prevKeyU)) {
                    auto targets = resolveSandboxTargets();
                    executeSandboxPillAction("fan", targets);
                }
                if (edgeKey(GLFW_KEY_B, prevKeyB)) {
                    auto targets = resolveSandboxTargets();
                    executeSandboxPillAction("gather", targets);
                }
                const float rotStep = isShift ? (3.14159265f * 0.5f) : (3.14159265f / 12.0f);
                if (edgeKey(GLFW_KEY_Q, prevKeyQ)) {
                    auto targets = resolveSandboxTargets();
                    if (board.sandboxRotatePiles(targets, -rotStep)) {
                        SessionManager::instance().saveSession(board);
                        foley.triggerSound(FoleySound::Snap, 0.55f);
                    }
                }
                if (edgeKey(GLFW_KEY_E, prevKeyE)) {
                    auto targets = resolveSandboxTargets();
                    if (board.sandboxRotatePiles(targets, rotStep)) {
                        SessionManager::instance().saveSession(board);
                        foley.triggerSound(FoleySound::Snap, 0.55f);
                    }
                }
            } else {
                prevKeyU = (glfwGetKey(window, GLFW_KEY_U) == GLFW_PRESS);
                prevKeyB = (glfwGetKey(window, GLFW_KEY_B) == GLFW_PRESS);
                prevKeyQ = (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS);
                prevKeyE = (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS);
            }
            if (edgeKey(GLFW_KEY_P, prevKeyP)) {
                if (isCtrl) {
                    commandPaletteDialog.open();
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                } else if (autoPlayController.isActive()) {
                    autoPlayController.togglePlayPause(&board);
                } else {
                    dealStats.flags |= StatsFlag_UsedAutoPlay;
                    autoPlayController.start(board);
                }
            }
            if (edgeKey(GLFW_KEY_LEFT_BRACKET, prevKeyLBracket)) {
                autoPlayController.stepBackward(board, &foley);
            }
            if (edgeKey(GLFW_KEY_RIGHT_BRACKET, prevKeyRBracket)) {
                autoPlayController.stepForward(board, &foley);
            }
            if (edgeKey(GLFW_KEY_F, prevKeyF)) {
                autoPlayController.cycleSpeed();
                if (autoPlayController.isActive()) {
                    auto& prof = SettingsManager::instance().settings().autoPlayProfile(autoPlayController.activeContext());
                    prof.speed = autoPlayController.speed();
                    SettingsManager::instance().save();
                }
            }

            // F11 or Alt+Enter: Fullscreen Toggle (matching Eatsbits standard)
            const bool isAlt = (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS) ||
                               (glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS);
            const bool keyEnter = (glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS) ||
                                  (glfwGetKey(window, GLFW_KEY_KP_ENTER) == GLFW_PRESS);
            const bool keyF11 = glfwGetKey(window, GLFW_KEY_F11) == GLFW_PRESS;

            const bool isFullscreenTrigger = (keyF11 && !prevKeyF11) || (isAlt && keyEnter && !prevKeyEnter);
            prevKeyF11 = keyF11;
            prevKeyEnter = keyEnter;

            if (isFullscreenTrigger) {
                toggleFullscreen();
            }
            auto switchVariant = [&](GameVariant v) {
                autoCascadeActive = false;
                board.newDeal(board.seed(), v);
                board.computeLayout(static_cast<float>(width), static_cast<float>(height));
                SettingsManager::instance().settings().variant = v;
                SessionManager::instance().clearSession();
                foley.triggerSound(FoleySound::Deal, 0.85f);
            };
            if (edgeKey(GLFW_KEY_1, prevKey1)) switchVariant(GameVariant::KlondikeDraw1);
            if (edgeKey(GLFW_KEY_2, prevKey2)) switchVariant(GameVariant::KlondikeDraw3);
            if (edgeKey(GLFW_KEY_3, prevKey3)) {
                if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) {
                    triggerAction(BtnSeedDialog);
                } else {
                    switchVariant(GameVariant::FreeCell);
                }
            }
            if (edgeKey(GLFW_KEY_4, prevKey4)) switchVariant(GameVariant::Spider1Suit);
            if (edgeKey(GLFW_KEY_5, prevKey5)) switchVariant(GameVariant::Spider2Suits);
            if (edgeKey(GLFW_KEY_6, prevKey6)) switchVariant(GameVariant::Spider4Suits);
            if (edgeKey(GLFW_KEY_7, prevKey7)) switchVariant(GameVariant::Golf);
            if (edgeKey(GLFW_KEY_I, prevKeyI)) {
                auto& s = SettingsManager::instance().settings();
                s.statCardMode = (s.statCardMode + 1) % 3;
                SettingsManager::instance().save();
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
            }
        }

        // Advance player click-to-move virtual hand drag (HW3-style drag arc + snake chain for runs)
        if (clickDragActive) {
            if (board.seed() != clickDragSeed ||
                clickDragFromPile < 0 || clickDragFromPile >= static_cast<int>(board.piles().size()) ||
                clickDragCardIdx < 0 ||
                static_cast<size_t>(clickDragCardIdx) >= board.piles()[static_cast<size_t>(clickDragFromPile)].cards.size()) {
                cancelClickDrag();
            } else {
                clickDragElapsed += dt;
                const float u = std::clamp(clickDragElapsed / std::max(0.01f, clickDragDuration), 0.0f, 1.0f);
                const float t = u * u * u * (u * (u * 6.0f - 15.0f) + 10.0f);
                const float dist = std::hypot(clickDragEndX - clickDragStartX, clickDragEndY - clickDragStartY);
                const float arcLift = std::clamp(dist * 0.22f, 22.0f, 110.0f);
                const float ctrlX = (clickDragStartX + clickDragEndX) * 0.5f;
                const float ctrlY = std::min(clickDragStartY, clickDragEndY) - arcLift;
                const float omt = 1.0f - t;
                const float curX = omt * omt * clickDragStartX + 2.0f * omt * t * ctrlX + t * t * clickDragEndX;
                const float curY = omt * omt * clickDragStartY + 2.0f * omt * t * ctrlY + t * t * clickDragEndY;
                const auto& sp = board.piles()[static_cast<size_t>(clickDragFromPile)];
                clickDragOffsetX = curX - sp.cards[static_cast<size_t>(clickDragCardIdx)].x;
                clickDragOffsetY = curY - sp.cards[static_cast<size_t>(clickDragCardIdx)].y;
                clickDragAngleOffset = clickDragAngleDelta * t;
                if (clickDragElapsed >= clickDragDuration) {
                    commitClickDrag();
                }
            }
        }

        // If Auto-Play virtual drag is active and this tick will commit the move,
        // hand off live linked-snake card poses to the board right before executeMove().
        if (autoDragActive && draggedPile < 0 && autoPlayController.isPlaying() &&
            autoPlayController.currentMoveIndex() == autoDragMoveIdx) {
            const float nextProg = autoPlayController.moveProgress() + dt / std::max(0.01f, autoPlayController.moveInterval());
            if (nextProg >= 1.0f &&
                autoDragPile >= 0 && autoDragPile < static_cast<int>(board.piles().size()) &&
                autoDragCardIdx >= 0) {
                auto& srcPile = board.piles()[static_cast<size_t>(autoDragPile)];
                if (static_cast<size_t>(autoDragCardIdx) < srcPile.cards.size()) {
                    auto normalizeNear = [](float ang, float ref) noexcept -> float {
                        constexpr float kPiLocal = 3.14159265358979323846f;
                        constexpr float kTwoPiLocal = 6.28318530717958647692f;
                        float d = ang - ref;
                        while (d > kPiLocal) d -= kTwoPiLocal;
                        while (d < -kPiLocal) d += kTwoPiLocal;
                        return ref + d;
                    };
                    for (size_t cIdx = static_cast<size_t>(autoDragCardIdx); cIdx < srcPile.cards.size(); ++cIdx) {
                        const size_t k = cIdx - static_cast<size_t>(autoDragCardIdx);
                        if (dragChainInitialized && k < dragChainCount) {
                            srcPile.cards[cIdx].x = dragChainPosX[k];
                            srcPile.cards[cIdx].y = dragChainPosY[k];
                            srcPile.cards[cIdx].angle = normalizeNear(
                                srcPile.cards[cIdx].angle + dragChainAngles[k] + autoDragAngleOffset,
                                autoDragEndAngle);
                        } else {
                            srcPile.cards[cIdx].x += autoDragOffsetX;
                            srcPile.cards[cIdx].y += autoDragOffsetY;
                            srcPile.cards[cIdx].angle = normalizeNear(
                                srcPile.cards[cIdx].angle + autoDragAngleOffset,
                                autoDragEndAngle);
                        }
                        srcPile.cards[cIdx].elevation = std::max(10.0f, 16.0f - static_cast<float>(k) * 0.55f);
                    }
                }
                autoDragActive = false;
                autoDragAngleOffset = 0.0f;
                autoDragAngleDelta = 0.0f;
                dragChainInitialized = false;
                dragChainCount = 0;
            }
        }

        if (autoPlayController.isActive() &&
            (!prevAutoPlayActive || prevAutoPlayContext != autoPlayController.activeContext())) {
            syncAutoPlayProfile();
        }
        prevAutoPlayActive = autoPlayController.isActive();
        prevAutoPlayContext = autoPlayController.activeContext();

        const auto& apRuleCfg = SettingsManager::instance().settings().autoPlayProfile(autoPlayController.activeContext());
        const bool allowAutoRuleNotes = !directorState.active &&
            apRuleCfg.fxEnabled && apRuleCfg.fxRuleNotes;
        autoPlayController.update(dt, board, &foley, allowAutoRuleNotes);
        if (autoPlayController.isAutoFinishMode() &&
            (autoPlayController.state() == AutoPlayState::Completed ||
             autoPlayController.state() == AutoPlayState::Failed)) {
            autoPlayController.stop();
            prevAutoPlayActive = false;
        }
        // Continuous Hardwood-style Auto-Finish (safe auto-foundation + context-aware auto-move)
        {
            const bool autoFinishEnabled = SettingsManager::instance().settings().autoFinish;
            const bool suppressed = (board.seed() == autoFinishSuppressedSeed &&
                                     board.moveCount() == autoFinishSuppressedMoveCount);
            const bool eligible =
                autoFinishEnabled && !suppressed &&
                !screensaverActive && !autoPlayController.isActive() &&
                !directorState.active && !modalOpen &&
                draggedPile < 0 && !autoDragActive && !clickDragActive &&
                !board.isVictory() && board.gameStatus() == GameStatus::Playing &&
                !board.isInputLocked() && !board.hasPendingFoundationSweep() &&
                board.canAutoFinish();
            if (eligible) {
                autoFinishDelayTimer += dt;
                if (autoFinishDelayTimer >= 0.18f) {
                    autoFinishDelayTimer = 0.0f;
                    if (autoPlayController.startAutoFinish(board)) {
                        syncAutoPlayProfile();
                        prevAutoPlayActive = true;
                        prevAutoPlayContext = AutoPlayContext::AutoFinish;
                    }
                }
            } else {
                autoFinishDelayTimer = 0.0f;
            }
        }
        updateVictoryGather(dt);
        if (screensaverActive) {
            if (victoryGather.active) {
                // Wait for gather-to-origin animation to finish
            } else if (board.isVictory()) {
                if (!pendingGatherSeedReady && asyncManager.opType == AsyncOp::None && !asyncManager.isBusy.load()) {
                    pendingGatherDeal = true;
                    startAsyncSolvableDeal(board.activeGameDef(), 0, true);
                }
                if (board.victorySeconds() >= 6.0f && pendingGatherSeedReady) {
                    beginVictoryGather(true);
                }
            } else if (asyncManager.opType == AsyncOp::None && !asyncManager.isBusy.load()) {
                const AutoPlayState apState = autoPlayController.state();
                if (apState == AutoPlayState::Completed ||
                    apState == AutoPlayState::Failed || apState == AutoPlayState::Inactive) {
                    autoPlayController.stop();
                    startAsyncSolvableDeal(board.activeGameDef(), 0, true);
                }
            }
        }
        board.updateAnimations(dt);
        // Track per-deal lifecycle statistics (win / loss / abandon)
        if (!screensaverActive) {
            const std::string curGid = activeGameId();
            const std::string curGname = !board.activeGameDef().name.empty()
                ? board.activeGameDef().name
                : std::string(SolitaireBoard::variantName(board.variant()));
            const uint32_t curSeed = board.seed();
            const uint32_t curLayoutSeed = board.layoutSeed();
            const uint32_t curMoves = board.moveCount();
            const bool dealReset = !dealStats.initialized ||
                                   curGid != dealStats.gameId ||
                                   curSeed != dealStats.seed ||
                                   curLayoutSeed != dealStats.layoutSeed ||
                                   (dealStats.lastMoveCount > 0u && curMoves == 0u);
            if (dealReset) {
                if (dealStats.initialized && !dealStats.recorded && !dealStats.wasSandbox && dealStats.lastMoveCount > 0u) {
                    MatchRecord abnd;
                    abnd.gameId = dealStats.gameId;
                    abnd.gameName = dealStats.gameName;
                    abnd.variant = dealStats.variant;
                    abnd.seed = dealStats.seed;
                    abnd.layoutSeed = dealStats.layoutSeed;
                    abnd.outcome = MatchOutcome::Abandoned;
                    abnd.moves = dealStats.lastMoveCount;
                    abnd.undos = dealStats.undos;
                    abnd.hints = dealStats.hints;
                    abnd.durationSec = dealStats.lastElapsedSec;
                    abnd.score = dealStats.lastScore;
                    abnd.flags = dealStats.flags;
                    StatsManager::instance().recordMatch(std::move(abnd));
                }
                dealStats = ActiveDealStatsTracker{};
                dealStats.gameId = curGid;
                dealStats.gameName = curGname;
                dealStats.variant = static_cast<uint8_t>(board.variant());
                dealStats.seed = curSeed;
                dealStats.layoutSeed = curLayoutSeed;
                dealStats.wasSandbox = board.isSandbox();
                if (nextDealIsSolvable || SettingsManager::instance().settings().guaranteeSolvable) {
                    dealStats.flags |= StatsFlag_SolvableDeal;
                }
                if (nextDealIsCustomSeed) {
                    dealStats.flags |= StatsFlag_CustomSeed;
                }
                nextDealIsSolvable = false;
                nextDealIsCustomSeed = false;
                dealStats.initialized = true;
            }
            dealStats.lastMoveCount = curMoves;
            dealStats.lastElapsedSec = board.elapsedSeconds();
            dealStats.lastScore = board.score();
            if (!dealStats.recorded && !board.isSandbox()) {
                if (board.isVictory()) {
                    MatchRecord winRec;
                    winRec.gameId = dealStats.gameId;
                    winRec.gameName = dealStats.gameName;
                    winRec.variant = dealStats.variant;
                    winRec.seed = dealStats.seed;
                    winRec.layoutSeed = dealStats.layoutSeed;
                    winRec.outcome = MatchOutcome::Won;
                    winRec.moves = curMoves;
                    winRec.undos = dealStats.undos;
                    winRec.hints = dealStats.hints;
                    winRec.durationSec = board.elapsedSeconds();
                    winRec.score = board.score();
                    winRec.flags = dealStats.flags;
                    StatsManager::instance().recordMatch(std::move(winRec));
                    dealStats.recorded = true;
                } else if (board.gameStatus() == GameStatus::Defeat) {
                    MatchRecord lossRec;
                    lossRec.gameId = dealStats.gameId;
                    lossRec.gameName = dealStats.gameName;
                    lossRec.variant = dealStats.variant;
                    lossRec.seed = dealStats.seed;
                    lossRec.layoutSeed = dealStats.layoutSeed;
                    lossRec.outcome = MatchOutcome::Lost;
                    lossRec.moves = curMoves;
                    lossRec.undos = dealStats.undos;
                    lossRec.hints = dealStats.hints;
                    lossRec.durationSec = board.elapsedSeconds();
                    lossRec.score = board.score();
                    lossRec.flags = dealStats.flags;
                    StatsManager::instance().recordMatch(std::move(lossRec));
                    dealStats.recorded = true;
                }
            }
        }
        if (victoryPreview.active) {
            victoryPreview.elapsedSec += dt;
        }
        const bool vicMouseDown = (window && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
        const std::string& effVicAnimId = victoryPreview.active ? victoryPreview.animId : activeVictoryAnimOverrideId(board);
        const float previewTime = victoryPreview.active ? victoryPreview.elapsedSec : -1.0f;
        victoryScript.update(board, effVicAnimId,
                             static_cast<float>(width), static_cast<float>(height),
                             dt, lastWarpedFmx, lastWarpedFmy, vicMouseDown, victoryGather.active, previewTime);
        victoryAudio.update(board, foley, static_cast<float>(width), static_cast<float>(height), dt, victoryGather.active,
                            &victoryScript, victoryPreview.active ? &victoryPreview.animId : nullptr, previewTime);
        {
            std::array<float, 32> dealPans{};
            const uint8_t dealSoundCount = board.consumePendingDealPans(dealPans.data(), static_cast<uint8_t>(dealPans.size()));
            for (uint8_t i = 0; i < dealSoundCount; ++i) {
                // Deals launch from the upper board and arc slightly above the felt (z = 0.28)
                foley.triggerSound(FoleySound::Deal, 0.82f, dealPans[i], 1.0f, 0.30f, 0.28f);
            }
            std::array<SolitaireBoard::BoardSoundKind, 16> boardSounds{};
            const uint8_t boardSoundCount = board.consumePendingBoardSounds(boardSounds.data(), static_cast<uint8_t>(boardSounds.size()));
            for (uint8_t i = 0; i < boardSoundCount; ++i) {
                if (boardSounds[i] == SolitaireBoard::BoardSoundKind::MatchCollect) {
                    foley.triggerSound(FoleySound::Deal, 0.85f);
                    foley.triggerSound(FoleySound::MagicTine, 0.36f);
                } else if (boardSounds[i] == SolitaireBoard::BoardSoundKind::FlipDown) {
                    foley.triggerSound(FoleySound::Flip, 0.62f);
                } else if (boardSounds[i] == SolitaireBoard::BoardSoundKind::DeckDropImpact) {
                    foley.triggerSound(FoleySound::Place, 0.92f, 0.0f, 0.80f);
                    foley.triggerSound(FoleySound::Slide, 0.56f, -0.32f, 1.04f);
                    foley.triggerSound(FoleySound::Deal, 0.48f, 0.28f, 1.12f);
                    foley.triggerSound(FoleySound::Snap, 0.40f, -0.10f, 1.18f);
                }
            }
        }
        if (scriptToastRemaining > 0.0f) {
            scriptToastRemaining = std::max(0.0f, scriptToastRemaining - dt);
        }
        processPendingEngineRequests();
        {
            const std::string curGid = activeGameId();
            if (curGid != lastDynamicModGameId) {
                lastDynamicModGameId = curGid;
                resetDynamicAtmosphereMods();
            }
            goboSpeedRamp.update(dt);
            goboBiomeRamp.update(dt);
            goboTunnelRamp.update(dt);
            goboMotionPhase += dt * goboSpeedRamp.value;
            if (ambienceTempoRamp.update(dt)) {
                foley.setAmbienceRateScale(ambienceTempoRamp.value);
            }
            for (size_t li = 0; li < ambienceLayerRamps.size(); ++li) {
                if (ambienceLayerRamps[li].update(dt)) {
                    foley.setAmbienceLayerGain(li, ambienceLayerRamps[li].value);
                }
            }
            if (dynamicLightPosActive) {
                lightPosXRamp.update(dt);
                lightPosYRamp.update(dt);
                lightHeightRamp.update(dt);
            }
            if (dynamicSceneDarknessActive) {
                sceneDarknessRamp.update(dt);
            }
        }
        const AppSettings& activeCfg = settingsDialog.isOpen()
            ? settingsDialog.previewSettings()
            : effectiveSettings_;
        if (lightController.getPreset() != activeCfg.lightingPreset) {
            lightController.setPreset(activeCfg.lightingPreset);
        }
        if (dynamicLightPosActive && !settingsDialog.isOpen()) {
            if (lightController.getAngle() != LightAngle::Custom) {
                lightController.setAngle(LightAngle::Custom);
            }
            lightController.setBasePosition(lightPosXRamp.value, lightPosYRamp.value, lightHeightRamp.value);
        } else {
            if (lightController.getAngle() != activeCfg.lightAngle) {
                lightController.setAngle(activeCfg.lightAngle);
                if (activeCfg.lightAngle != LightAngle::Custom) {
                    renderer.invalidateChromeCache();
                }
            }
            if (activeCfg.lightAngle == LightAngle::Custom) {
                if (std::abs(lightController.getBaseXRatio() - activeCfg.lightPosX) > 0.0005f ||
                    std::abs(lightController.getBaseYRatio() - activeCfg.lightPosY) > 0.0005f ||
                    std::abs(lightController.getBaseElevation() - activeCfg.lightHeight) > 0.25f) {
                    lightController.setBasePosition(activeCfg.lightPosX, activeCfg.lightPosY, activeCfg.lightHeight);
                }
            }
        }
        if (std::abs(lightController.getWaver() - activeCfg.lightWaver) > 0.001f) {
            lightController.setWaver(activeCfg.lightWaver);
        }
        if (std::abs(lightController.getWaverSpeed() - activeCfg.lightWaverSpeed) > 0.001f) {
            lightController.setWaverSpeed(activeCfg.lightWaverSpeed);
        }
        if (std::abs(lightController.getFlickerLevel() - activeCfg.lightFlicker) > 0.001f) {
            lightController.setFlickerLevel(activeCfg.lightFlicker);
        }
        if (lightController.getColorPreset() != activeCfg.lightColorPreset) {
            lightController.setColorPreset(activeCfg.lightColorPreset);
        }
        if (lightController.getMotionMode() != activeCfg.lightMotionMode) {
            lightController.setMotionMode(activeCfg.lightMotionMode);
        }
        if (lightController.getModulationMode() != activeCfg.lightModulationMode) {
            lightController.setModulationMode(activeCfg.lightModulationMode);
        }
        lightController.update(dt);
        const eatsbits::ui::LightSource2D dynamicLight = lightController.getEffectiveLight(static_cast<float>(width), static_cast<float>(height));
        const auto lCol = lightController.getLightColor();
        const auto aCol = lightController.getAmbientColor();

        if (width > 0 && height > 0) {
            const bool peekingPfx = settingsDialog.isOpen() && settingsDialog.isPeekingPostFx();
            const size_t availPfxCount = PostFxSystem::instance().availableEffects().size();
            static std::string sLastPfxId;
            static std::string sLastPfxOpt;
            static float sLastPfxIntensity = -1.0f;
            static bool sLastPeeking = false;
            static size_t sLastAvailCount = 0;
            static int sLastPfxW = 0;
            static int sLastPfxH = 0;
            static RenderResolutionMode sLastPfxRes = RenderResolutionMode::Native;
            static std::string sCachedPfxWgsl;
            static float sCachedU[4]{};
            static float sCachedP1 = 0.0f;
            static float sCachedP2 = 0.0f;

            const bool pfxChanged = (sLastPfxId != activeCfg.postFxId) ||
                                    (sLastPfxOpt != activeCfg.postFxOption) ||
                                    (std::abs(sLastPfxIntensity - activeCfg.postFxIntensity) > 1e-4f) ||
                                    (sLastPeeking != peekingPfx) ||
                                    (sLastAvailCount != availPfxCount) ||
                                    (sLastPfxW != width) ||
                                    (sLastPfxH != height) ||
                                    (sLastPfxRes != activeCfg.renderResolution);
            if (pfxChanged) {
                sLastPfxId = activeCfg.postFxId;
                sLastPfxOpt = activeCfg.postFxOption;
                sLastPfxIntensity = activeCfg.postFxIntensity;
                sLastPeeking = peekingPfx;
                sLastAvailCount = availPfxCount;
                sLastPfxW = width;
                sLastPfxH = height;
                sLastPfxRes = activeCfg.renderResolution;
                sCachedPfxWgsl.clear();
                if (!activeCfg.postFxId.empty() && activeCfg.postFxId != "none" && !peekingPfx) {
                    const PostFxDef* pfx = PostFxSystem::instance().getEffectById(activeCfg.postFxId);
                    if (pfx && !pfx->wgslSource.empty()) {
                        sCachedPfxWgsl = pfx->wgslSource;
                        PostFxSystem::instance().resolveParams(activeCfg.postFxId, activeCfg.postFxOption, sCachedU, sCachedP1, sCachedP2);
                    }
                }
            }
            bool postFxEnabled = false;
            if (!sCachedPfxWgsl.empty() && renderer.setPostFxShader(sCachedPfxWgsl)) {
                renderer.setPostFxParams(activeCfg.postFxIntensity, sCachedU[0], sCachedU[1], sCachedU[2], sCachedU[3], sCachedP1, sCachedP2);
                postFxEnabled = true;
            }
            renderer.setPostFxActive(postFxEnabled);

            settingsDialog.setLowCapabilityHardware(renderer.isLowCapabilityHardware());
            uint32_t maxRenderW = 0;
            uint32_t maxRenderH = 0;
            bool pixelArtMode = false;
            RenderResolutionMode effectiveRes = activeCfg.renderResolution;
            if (effectiveRes == RenderResolutionMode::Auto) {
                effectiveRes = renderer.isLowCapabilityHardware()
                    ? RenderResolutionMode::Res720p
                    : RenderResolutionMode::Native;
            }
            switch (effectiveRes) {
                case RenderResolutionMode::Res1080p:  maxRenderW = 1920; maxRenderH = 1080; break;
                case RenderResolutionMode::Res720p:   maxRenderW = 1280; maxRenderH = 720;  break;
                case RenderResolutionMode::Res540p:   maxRenderW = 960;  maxRenderH = 540;  break;
                case RenderResolutionMode::Pixel720p: maxRenderW = 1280; maxRenderH = 720;  pixelArtMode = true; break;
                case RenderResolutionMode::Pixel360p: maxRenderW = 640;  maxRenderH = 360;  pixelArtMode = true; break;
                default: break;
            }
            renderer.setPixelArtMode(pixelArtMode);
            renderer.setInternalMaxResolution(maxRenderW, maxRenderH);
            {
                auto& cardCache = CardTextureCache::instance();
                const bool isPixelDeck = cardCache.isPixelArtDeck();
                renderer.setPixelArtCards(isPixelDeck);
                const int wantGridW = (effectiveRes == RenderResolutionMode::Pixel360p) ? 640 : 0;
                const int wantGridH = (effectiveRes == RenderResolutionMode::Pixel360p) ? 360 : 0;
                const bool wantSnapTiers = (wantGridH == 360) && isPixelDeck;
                static int sLastGridH = -1;
                static bool sLastSnapTiers = false;
                if (wantGridH != sLastGridH || wantSnapTiers != sLastSnapTiers) {
                    board.setPixelGrid(wantGridW, wantGridH, wantSnapTiers);
                    board.computeLayout(static_cast<float>(width), static_cast<float>(height), true);
                    sLastGridH = wantGridH;
                    sLastSnapTiers = wantSnapTiers;
                }
                if (isPixelDeck && cardCache.isResponsivePixelArtDeck()) {
                    const int bakeW = (wantSnapTiers && board.pixelArtBakeWidth() > 0) ? board.pixelArtBakeWidth() : 70;
                    const int bakeH = (wantSnapTiers && board.pixelArtBakeHeight() > 0) ? board.pixelArtBakeHeight() : 98;
                    if (cardCache.ensurePixelArtTier(bakeW, bakeH) && cardCache.hasGpuAtlas()) {
                        cardCache.buildGpuAtlas(renderer);
                    }
                }
            }
            const int targetAa = directorState.active
                ? 4
                : (activeCfg.aaMode >= 4 ? 4 : 1);
            renderer.setAntiAliasingMode(targetAa);

#if defined(_WIN32)
            bool capturingScreenshotThisFrame = false;
            if (pendingScreenshotCapture && !asyncManager.isBusy.load()) {
                if (pendingScreenshotSettleFrames > 0) {
                    --pendingScreenshotSettleFrames;
                } else {
                    if (renderer.enableOffscreenCapture(width, height)) {
                        capturingScreenshotThisFrame = true;
                    } else {
                        pendingScreenshotCapture = false;
                        scriptToastText = "Screenshot failed: offscreen capture unavailable";
                        scriptToastDuration = 3.5f;
                        scriptToastRemaining = 3.5f;
                    }
                }
            }
            const float savedToastRemaining = scriptToastRemaining;
            if (capturingScreenshotThisFrame) {
                scriptToastRemaining = 0.0f;
            }
#endif

            renderer.beginFrame(static_cast<float>(width), static_cast<float>(height));
            const eatsbits::ui::LightSource2D steadyLight = lightController.getSteadyLight(static_cast<float>(width), static_cast<float>(height));
            const float effectiveDarkness = (dynamicSceneDarknessActive && !settingsDialog.isOpen())
                ? sceneDarknessRamp.value
                : activeCfg.sceneDarkness;
            renderer.setGlobalLight(dynamicLight, lCol[0], lCol[1], lCol[2], aCol[0], aCol[1], aCol[2],
                                    effectiveDarkness, activeCfg.lightStrength);
            lightController.setAccentIntensityScale(activeCfg.lightStrength);
            std::array<eatsbits::ui::AccentLight2D, eatsbits::ui::kMaxAccentLights> accentLightsGpu{};
            const uint32_t accentLightCount = lightController.getEffectiveAccentLights(
                static_cast<float>(width), static_cast<float>(height), accentLightsGpu);
            renderer.setAccentLights(accentLightsGpu.data(), accentLightCount);
            renderer.setSceneAtmosphere(static_cast<uint8_t>(activeCfg.shadowGobo),
                                        activeCfg.goboSoftness,
                                        activeCfg.dustMotesIntensity,
                                        steadyLight.x, steadyLight.y, steadyLight.z,
                                        static_cast<uint8_t>(activeCfg.lightAngle),
                                        activeCfg.cloudOpacity,
                                        activeCfg.rainIntensity,
                                        board.cardWidth(),
                                        activeCfg.snowIntensity,
                                        activeCfg.goboOffsetX,
                                        activeCfg.goboOffsetY,
                                        activeCfg.goboScale,
                                        activeCfg.goboRotation);
            renderer.setGoboMotion(goboMotionPhase, goboSpeedRamp.value, goboBiomeRamp.value, goboTunnelRamp.value);
            renderer.setTableOverlay(activeCfg.tableOverlayPattern,
                                     activeCfg.tableOverlayOpacity,
                                     activeCfg.tableOverlayFinish,
                                     activeCfg.tableOverlayOffsetX,
                                     activeCfg.tableOverlayOffsetY,
                                     activeCfg.tableOverlayScale,
                                     activeCfg.tableOverlayRotation,
                                     activeCfg.tableOverlaySurfaceBlend,
                                     activeCfg.tableOverlayBlur);
            renderer.setShaderTime(static_cast<float>(now));
            const bool transitSyncActive = (activeCfg.shadowGobo == ShadowGobo::TransitGantry) &&
                                           foley.activeAmbienceSupportsTransitSync();
            if (transitSyncActive) {
                const double cyc = std::fmod(now / 28.0, 1.0);
                const float cyclePhase = static_cast<float>((cyc < 0.0) ? (cyc + 1.0) : cyc);
                foley.setTransitGoboState(true, cyclePhase, 0.08f);
            } else {
                foley.setTransitGoboState(false, 0.0f, 0.08f);
            }
            if (eatsbits::ui::isGpuBackend(renderer.getBackendType())) {
                auto& cardCache = CardTextureCache::instance();
                if (cardCache.isAtlasDirty()) {
                    cardCache.buildGpuAtlas(renderer);
                }
                cardCache.updateAnimatedCardBack(renderer, static_cast<float>(now));

                const bool animBoardStyle = cardCache.isActiveCardStyleAnimated();
                const bool animPreviewStyle = settingsDialog.isOpen() && cardCache.isPreviewCardStyleAnimated();
                if (animBoardStyle || animPreviewStyle) {
                    static std::vector<size_t> visibleStyleSlots;
                    visibleStyleSlots.clear();
                    if (animBoardStyle) {
                        for (const auto& pile : board.piles()) {
                            if (pile.cards.empty()) continue;
                            if (pile.type == PileType::Foundation || pile.type == PileType::Stock) {
                                const Card& top = pile.cards.back();
                                if (top.faceUp) {
                                    visibleStyleSlots.push_back(CardTextureCache::cardIndex(top.suit, top.rank));
                                }
                            } else if (pile.type == PileType::Waste) {
                                const size_t start = (pile.cards.size() > 3) ? (pile.cards.size() - 3) : 0;
                                for (size_t i = start; i < pile.cards.size(); ++i) {
                                    const Card& c = pile.cards[i];
                                    if (c.faceUp) {
                                        visibleStyleSlots.push_back(CardTextureCache::cardIndex(c.suit, c.rank));
                                    }
                                }
                            } else {
                                for (const Card& c : pile.cards) {
                                    if (c.faceUp) {
                                        visibleStyleSlots.push_back(CardTextureCache::cardIndex(c.suit, c.rank));
                                    }
                                }
                            }
                        }
                    }
                    cardCache.updateAnimatedCardStyle(renderer, visibleStyleSlots, animPreviewStyle, static_cast<float>(now));
                }
            }
            if (board.activeGameDef().id != lastOddsGameId) {
                cancelOddsAnalysis();
                { std::lock_guard<std::mutex> lk(oddsMutex); helpOdds = {}; }
                highlightedHelpZone = -1;
                helpPinnedTooltipText.clear();
                helpScroller.reset(0.0f);
                lastOddsGameId = board.activeGameDef().id;
            }
            if (helpOpen) {
                HelpOddsInfo oddsSnap;
                { std::lock_guard<std::mutex> lk(oddsMutex); oddsSnap = helpOdds; }
                const HelpSidebarLayout hl = buildHelpSidebarLayout(board, static_cast<float>(width), static_cast<float>(height), 0.0f, &oddsSnap);
                helpScroller.setBounds(hl.contentH, hl.viewH);
                helpScroller.update(dt);
                if (!gameBrowserDialog.isOpen()) {
                    helpLiveDemo.setGame(board.activeGameDef(), false, 0.08f);
                    helpLiveDemo.update(dt);
                }
            } else if (helpLiveDemo.isActive()) {
                helpLiveDemo.stop();
            }

            if (hintHighlight.active) {
                hintHighlight.age += dt;
                if (hintHighlight.age >= hintHighlight.duration ||
                    board.moveCount() != hintMoveCount ||
                    autoPlayController.isPlaying() ||
                    board.isVictory()) {
                    hintHighlight.active = false;
                }
            }

            int newlyActivated = magicParticles.update(dt);
            if (newlyActivated > 0) {
                if (magicSoundAccum == 0) {
                    foley.triggerSound(FoleySound::MagicTine, 0.38f);
                }
                magicSoundAccum += newlyActivated;
                while (magicSoundAccum >= 20) {
                    magicSoundAccum -= 20;
                    foley.triggerSound(FoleySound::MagicTine, 0.38f);
                }
            }
            const auto& apFxCfg = SettingsManager::instance().settings().autoPlayProfile(autoPlayController.activeContext());
            const bool allowAutoPlayParticles = apFxCfg.fxEnabled && apFxCfg.fxParticles;
            if (!autoPlayController.isPlaying()) {
                lastTrailedMoveIdx = SIZE_MAX;
            } else if (allowAutoPlayParticles &&
                       autoPlayController.showMoveTrails() &&
                       autoPlayController.moveProgress() >= 0.30f &&
                       lastTrailedMoveIdx != autoPlayController.currentMoveIndex()) {
                if (const SolverMove* nextMv = autoPlayController.peekNextMove()) {
                    lastTrailedMoveIdx = autoPlayController.currentMoveIndex();
                    const auto& piles = board.piles();
                    if (nextMv->fromPile < piles.size() && nextMv->toPile < piles.size()) {
                        const auto& sp = piles[nextMv->fromPile];
                        const auto& dp = piles[nextMv->toPile];
                        float sx = sp.x + board.cardWidth() * 0.5f;
                        float sy = sp.y + board.cardHeight() * 0.5f;
                        if (nextMv->cardIndex < sp.cards.size()) {
                            sx = sp.cards[nextMv->cardIndex].x + board.cardWidth() * 0.5f;
                            sy = sp.cards[nextMv->cardIndex].y + board.cardHeight() * 0.5f;
                        }
                        float dx = dp.x + board.cardWidth() * 0.5f;
                        float dy = dp.y + board.cardHeight() * 0.5f;
                        if (!dp.cards.empty()) {
                            dx = dp.cards.back().x + board.cardWidth() * 0.5f;
                            dy = dp.cards.back().y + board.cardHeight() * 0.5f;
                        }
                        ThemePalette apal = getPalette(board.tableTheme());
                        magicParticles.spawnArcTrail(sx, sy, dx, dy, apal.accentR, apal.accentG, apal.accentB,
                                                     board.cardWidth(), 0.0f, true);
                    }
                }
            }

            // Virtual hand drag driver for Auto-Play / Auto-Finish / Replay / Show Me playback
            if (draggedPile >= 0 || clickDragActive) {
                autoDragActive = false;
                autoDragAngleOffset = 0.0f;
                autoDragAngleDelta = 0.0f;
            } else if (autoPlayController.isPlaying() &&
                       !autoPlayController.isHistoryMode()) {
                const SolverMove* nextMv = autoPlayController.peekNextMove();
                const auto& piles = board.piles();
                const float kAutoDragStart = autoPlayController.isAutoFinishMode() ? 0.05f : 0.45f;
                constexpr float kAutoDragEnd = 0.96f;
                const float prog = autoPlayController.moveProgress();
                if (nextMv && nextMv->action == SolverMove::Action::MoveCards &&
                    nextMv->fromPile != nextMv->toPile &&
                    nextMv->fromPile < piles.size() && nextMv->toPile < piles.size() &&
                    nextMv->cardIndex < piles[nextMv->fromPile].cards.size() &&
                    prog >= kAutoDragStart) {
                    const auto& sp = piles[nextMv->fromPile];
                    const auto& dp = piles[nextMv->toPile];
                    const size_t ci = nextMv->cardIndex;
                    if (!autoDragActive ||
                        autoDragMoveIdx != autoPlayController.currentMoveIndex() ||
                        autoDragPile != static_cast<int>(nextMv->fromPile) ||
                        autoDragCardIdx != static_cast<int>(ci)) {
                        autoDragActive = true;
                        autoDragMoveIdx = autoPlayController.currentMoveIndex();
                        autoDragPile = static_cast<int>(nextMv->fromPile);
                        autoDragCardIdx = static_cast<int>(ci);
                        autoDragStartX = sp.cards[ci].x;
                        autoDragStartY = sp.cards[ci].y;
                        autoDragStartAngle = sp.cards[ci].angle;
                        autoDragEndAngle = dp.angle;
                        {
                            constexpr float kPiLocal = 3.14159265358979323846f;
                            constexpr float kTwoPiLocal = 6.28318530717958647692f;
                            float dAng = autoDragEndAngle - autoDragStartAngle;
                            while (dAng > kPiLocal) dAng -= kTwoPiLocal;
                            while (dAng < -kPiLocal) dAng += kTwoPiLocal;
                            autoDragAngleDelta = dAng;
                        }
                        autoDragAngleOffset = 0.0f;
                        if (dp.cards.empty()) {
                            autoDragEndX = dp.x;
                            autoDragEndY = dp.y;
                        } else if (dp.type == PileType::Tableau) {
                            const Card& back = dp.cards.back();
                            if (dp.cards.size() >= 2 && back.faceUp && dp.cards[dp.cards.size() - 2].faceUp) {
                                const Card& prev = dp.cards[dp.cards.size() - 2];
                                autoDragEndX = back.x + (back.x - prev.x);
                                autoDragEndY = back.y + (back.y - prev.y);
                            } else {
                                autoDragEndX = back.x;
                                autoDragEndY = back.y + board.cardHeight() * 0.22f;
                            }
                        } else {
                            autoDragEndX = dp.cards.back().x;
                            autoDragEndY = dp.cards.back().y;
                        }
                        autoDragOffsetX = 0.0f;
                        autoDragOffsetY = 0.0f;
                        prevDragOffsetX = 0.0f;
                        prevDragOffsetY = 0.0f;
                        dragPivotAngle = 0.0f;
                        dragPivotVel = 0.0f;
                        dragChainAngles.fill(0.0f);
                        dragChainVels.fill(0.0f);
                        dragChainVelX.fill(0.0f);
                        dragChainVelY.fill(0.0f);
                        dragChainCount = 0;
                        dragChainInitialized = false;
                        foley.triggerSound(FoleySound::Snap, 0.50f,
                                           screenPan(autoDragStartX + board.cardWidth() * 0.5f),
                                           1.0f,
                                           screenYNorm(autoDragStartY + board.cardHeight() * 0.5f),
                                           0.06f);
                    }
                    const float u = std::clamp((prog - kAutoDragStart) / (kAutoDragEnd - kAutoDragStart), 0.0f, 1.0f);
                    const float t = u * u * u * (u * (u * 6.0f - 15.0f) + 10.0f);
                    const float dist = std::hypot(autoDragEndX - autoDragStartX, autoDragEndY - autoDragStartY);
                    const float arcLift = std::clamp(dist * 0.22f, 22.0f, 110.0f);
                    const float ctrlX = (autoDragStartX + autoDragEndX) * 0.5f;
                    const float ctrlY = std::min(autoDragStartY, autoDragEndY) - arcLift;
                    const float omt = 1.0f - t;
                    const float curX = omt * omt * autoDragStartX + 2.0f * omt * t * ctrlX + t * t * autoDragEndX;
                    const float curY = omt * omt * autoDragStartY + 2.0f * omt * t * ctrlY + t * t * autoDragEndY;
                    autoDragOffsetX = curX - sp.cards[ci].x;
                    autoDragOffsetY = curY - sp.cards[ci].y;
                    autoDragAngleOffset = autoDragAngleDelta * t;
                } else {
                    autoDragActive = false;
                    autoDragAngleOffset = 0.0f;
                    autoDragAngleDelta = 0.0f;
                }
            } else {
                autoDragActive = false;
                autoDragAngleOffset = 0.0f;
                autoDragAngleDelta = 0.0f;
            }

            const bool useClickDrag = (draggedPile < 0 && clickDragActive);
            const bool useAutoDrag = (draggedPile < 0 && !clickDragActive && autoDragActive);
            const int effectiveDragPile = (draggedPile >= 0) ? draggedPile : (useClickDrag ? clickDragFromPile : (useAutoDrag ? autoDragPile : -1));
            const int effectiveDragCardIdx = (draggedPile >= 0) ? draggedCardIdx : (useClickDrag ? clickDragCardIdx : (useAutoDrag ? autoDragCardIdx : -1));
            const float effectiveDragOffsetX = (draggedPile >= 0) ? dragOffsetX : (useClickDrag ? clickDragOffsetX : (useAutoDrag ? autoDragOffsetX : 0.0f));
            const float effectiveDragOffsetY = (draggedPile >= 0) ? dragOffsetY : (useClickDrag ? clickDragOffsetY : (useAutoDrag ? autoDragOffsetY : 0.0f));
            const float effectiveDragBaseAngle = (draggedPile < 0) ? (useClickDrag ? clickDragAngleOffset : (useAutoDrag ? autoDragAngleOffset : 0.0f)) : 0.0f;
            const float effectiveDragGrabX = (draggedPile >= 0) ? dragGrabLocalX : (board.cardWidth() * 0.5f);
            const float effectiveDragGrabY = (draggedPile >= 0) ? dragGrabLocalY : (board.cardHeight() * 0.22f);

            if (effectiveDragPile >= 0 && effectiveDragPile < static_cast<int>(board.piles().size()) && effectiveDragCardIdx >= 0) {
            const float safeDt = std::clamp(dt, 0.001f, 0.05f);
            const float vx = (effectiveDragOffsetX - prevDragOffsetX) / safeDt;
            const float vy = (effectiveDragOffsetY - prevDragOffsetY) / safeDt;
            prevDragOffsetX = effectiveDragOffsetX;
            prevDragOffsetY = effectiveDragOffsetY;

            const auto& dp = board.piles()[static_cast<size_t>(effectiveDragPile)];
            const size_t firstIdx = static_cast<size_t>(effectiveDragCardIdx);
            if (firstIdx < dp.cards.size()) {
                const size_t count = std::min<size_t>(dp.cards.size() - firstIdx, dragChainAngles.size());
                if (!dragChainInitialized || dragChainCount != count) {
                    for (size_t k = 0; k < count; ++k) {
                        dragChainPosX[k] = dp.cards[firstIdx + k].x + effectiveDragOffsetX;
                        dragChainPosY[k] = dp.cards[firstIdx + k].y + effectiveDragOffsetY;
                        dragChainVelX[k] = 0.0f;
                        dragChainVelY[k] = 0.0f;
                        dragChainAngles[k] = 0.0f;
                        dragChainVels[k] = 0.0f;
                    }
                    dragChainCount = count;
                    dragChainInitialized = true;
                }

                const float cw = board.cardWidth();
                const float ch = board.cardHeight();
                const float cmX = cw * 0.5f;
                const float cmY = ch * 0.5f;
                const float rx = cmX - effectiveDragGrabX;
                const float ry = cmY - effectiveDragGrabY;

                // Lead card (k = 0): crisp 1:1 cursor tracking with lively grab-pivot swing
                const float torque0 = (vx * ry - vy * rx) * 0.00024f + vx * 0.0011f;
                dragChainVels[0] += (torque0 - 135.0f * dragChainAngles[0] - 14.0f * dragChainVels[0]) * safeDt;
                dragChainAngles[0] = std::clamp(dragChainAngles[0] + dragChainVels[0] * safeDt, -0.36f, 0.36f);
                dragPivotAngle = dragChainAngles[0];

                const Card& lead = dp.cards[firstIdx];
                const float pivotX = lead.x + effectiveDragOffsetX + effectiveDragGrabX;
                const float pivotY = lead.y + effectiveDragOffsetY + effectiveDragGrabY;
                const float leadCx = lead.x + effectiveDragOffsetX + cmX;
                const float leadCy = lead.y + effectiveDragOffsetY + cmY;
                const float pdx = leadCx - pivotX;
                const float pdy = leadCy - pivotY;
                const float cos0 = std::cos(dragChainAngles[0]);
                const float sin0 = std::sin(dragChainAngles[0]);
                dragChainPosX[0] = (pivotX + cos0 * pdx - sin0 * pdy) - cmX;
                dragChainPosY[0] = (pivotY + sin0 * pdx + cos0 * pdy) - cmY;
                dragChainVelX[0] = vx;
                dragChainVelY[0] = vy;

                // Follower cards (k >= 1): Hardwood Solitaire 3-style linked snake / cursor-trail chain
                // Sub-stepped near-critically-damped 2D spring cascade scaled by Settings > Display dragTrailSpeed.
                // 50% default = brisk Hardwood-style trail; 0% = dreamy wide ribbon; 100% = ultra-snappy follow.
                const float dragTrailSpeed = std::clamp(SettingsManager::instance().settings().dragTrailSpeed, 0.0f, 1.0f);
                const float speedFactor = std::pow(2.0f, (dragTrailSpeed - 0.5f) * 1.8f);
                constexpr int kSubSteps = 10;
                const float subDt = safeDt / static_cast<float>(kSubSteps);
                const float omega = (32.7f + 0.84f * static_cast<float>(std::min<size_t>(count, 13))) * speedFactor;
                const float zeta = 0.88f + 0.12f * dragTrailSpeed;
                const float springK = omega * omega;
                const float springC = 2.0f * zeta * omega;
                const float maxLinkStretch = std::max(cw, ch) * (1.15f - 0.80f * dragTrailSpeed);

                for (int step = 0; step < kSubSteps; ++step) {
                    for (size_t k = 1; k < count; ++k) {
                        const float offX = dp.cards[firstIdx + k].x - dp.cards[firstIdx + k - 1].x;
                        const float offY = dp.cards[firstIdx + k].y - dp.cards[firstIdx + k - 1].y;
                        const float fanAng = effectiveDragBaseAngle + dragChainAngles[k - 1] * 0.55f;
                        const float cosF = std::cos(fanAng);
                        const float sinF = std::sin(fanAng);
                        const float targetX = dragChainPosX[k - 1] + (cosF * offX - sinF * offY);
                        const float targetY = dragChainPosY[k - 1] + (sinF * offX + cosF * offY);

                        const float errX = targetX - dragChainPosX[k];
                        const float errY = targetY - dragChainPosY[k];
                        const float ax = springK * errX - springC * dragChainVelX[k];
                        const float ay = springK * errY - springC * dragChainVelY[k];
                        dragChainVelX[k] += ax * subDt;
                        dragChainVelY[k] += ay * subDt;
                        dragChainPosX[k] += dragChainVelX[k] * subDt;
                        dragChainPosY[k] += dragChainVelY[k] * subDt;

                        // Soft elastic leash so extreme flicks keep the snake linked instead of detaching
                        const float postErrX = targetX - dragChainPosX[k];
                        const float postErrY = targetY - dragChainPosY[k];
                        const float stretch = std::hypot(postErrX, postErrY);
                        if (stretch > maxLinkStretch && stretch > 0.001f) {
                            const float pull = (stretch - maxLinkStretch) * 0.45f / stretch;
                            dragChainPosX[k] += postErrX * pull;
                            dragChainPosY[k] += postErrY * pull;
                        }
                    }
                }

                // Dynamic curve-following bank & whip angle for each trailing card
                const float angK = 224.0f * speedFactor;
                const float angC = 20.5f * std::sqrt(speedFactor);
                constexpr int kAngSteps = 2;
                const float angDt = safeDt / static_cast<float>(kAngSteps);
                for (int step = 0; step < kAngSteps; ++step) {
                    for (size_t k = 1; k < count; ++k) {
                        const float offX = dp.cards[firstIdx + k].x - dp.cards[firstIdx + k - 1].x;
                        const float pullX = (dragChainPosX[k - 1] + offX) - dragChainPosX[k];
                        const float targetAng = std::clamp(
                            pullX * 0.0038f + dragChainVelX[k] * 0.00028f + dragChainAngles[k - 1] * 0.35f,
                            -0.52f, 0.52f);
                        const float angAcc = angK * (targetAng - dragChainAngles[k]) - angC * dragChainVels[k];
                        dragChainVels[k] += angAcc * angDt;
                        dragChainAngles[k] = std::clamp(dragChainAngles[k] + dragChainVels[k] * angDt, -0.52f, 0.52f);
                    }
                }
            }
        } else {
            dragPivotAngle = 0.0f;
            dragPivotVel = 0.0f;
            dragChainCount = 0;
            dragChainInitialized = false;
        }

        for (size_t gi = 0; gi < activeGhostCards.size();) {
            activeGhostCards[gi].ageSec += dt;
            if (activeGhostCards[gi].ageSec >= activeGhostCards[gi].delaySec + activeGhostCards[gi].durationSec) {
                activeGhostCards.erase(activeGhostCards.begin() + static_cast<ptrdiff_t>(gi));
            } else {
                ++gi;
            }
        }

        if (!recordMovesPath.empty()) {
            const size_t curDepth = board.undoStack().size();
            if (curDepth > lastRecordedUndoDepth) {
                const auto& cmd = board.undoStack().back();
                DirectorBeat rb;
                if (cmd.fromPile == 0 && cmd.toPile == 1 && !board.piles().empty() && board.piles()[0].type == PileType::Stock) {
                    rb.action = DirectorAction::DrawStock;
                    rb.caption = "Draw from Stock";
                } else {
                    rb.action = DirectorAction::ExplicitMove;
                    rb.fromPile = static_cast<int>(cmd.fromPile);
                    rb.toPile = static_cast<int>(cmd.toPile);
                    const size_t fpSize = (cmd.fromPile < board.piles().size()) ? board.piles()[cmd.fromPile].cards.size() : 0;
                    rb.cardIndex = static_cast<int>(fpSize);
                    rb.caption = "Move pile " + std::to_string(rb.fromPile) + " -> " + std::to_string(rb.toPile);
                }
                recordedBeats.push_back(std::move(rb));
                lastRecordedUndoDepth = curDepth;

                SolitaireSolver checkSolver;
                auto checkRes = checkSolver.solve(board, 60000, 1000.0f);
                lastRecordedSolvable = checkRes.solved;
                recordStatusBanner = checkRes.solved
                    ? ("REC #" + std::to_string(recordedBeats.size()) + " | SOLVABLE (" + std::to_string(checkRes.moves.size()) + " left)")
                    : ("REC #" + std::to_string(recordedBeats.size()) + " | WARNING: UNSOLVABLE - PRESS [Z] TO UNDO!");
                recordStatusTimer = 4.0f;
            } else if (curDepth < lastRecordedUndoDepth) {
                while (recordedBeats.size() > curDepth && !recordedBeats.empty()) {
                    recordedBeats.pop_back();
                }
                lastRecordedUndoDepth = curDepth;
                recordStatusBanner = "REC #" + std::to_string(recordedBeats.size()) + " (Undid move)";
                recordStatusTimer = 2.5f;
            }
            if (recordStatusTimer > 0.0f) {
                recordStatusTimer = std::max(0.0f, recordStatusTimer - dt);
            }
        }

        if (directorState.active && !directorState.finished && !directorState.beats.empty() && !asyncManager.isBusy.load()) {
                auto startBeat = [&](size_t idx) {
                    directorState.beatIdx = idx;
                    directorState.beatTimer = 0.0f;
                    directorState.movesDoneInBeat = 0;
                    directorState.hintMovePrepared = false;
                    directorState.hintMoveExecuted = false;
                    directorState.hintMoveExecAt = 0.0f;
                    autoPlayController.clearDirectorRuleHint();
                    const DirectorBeat& b = directorState.beats[idx];
                    if (!b.wavPath.empty()) {
                        foley.playVoiceWav(b.wavPath, 1.0f);
                    }
                    if (b.action == DirectorAction::HighlightZone) {
                        directorState.highlightZone = b.targetZone;
                        if (autoPlayController.isPlaying()) autoPlayController.pause();
                        float zx = 0.0f, zy = 0.0f, zw = 0.0f, zh = 0.0f;
                        computeZoneHighlightBounds(board, b.targetZone, zx, zy, zw, zh);
                        if (zw > 0.0f && zh > 0.0f) {
                            ThemePalette hpal = getPalette(board.tableTheme());
                            magicParticles.spawnZoneBurst(zx, zy, zw, zh, hpal.accentR, hpal.accentG, hpal.accentB);
                            foley.triggerSound(FoleySound::MagicTine, 0.35f);
                        }
                        if (!b.ghostCards.empty() && b.targetZone >= 0 && static_cast<size_t>(b.targetZone) < board.piles().size()) {
                            activeGhostCards.clear();
                            std::vector<std::string> tokens;
                            std::stringstream gss(b.ghostCards);
                            std::string tok;
                            while (std::getline(gss, tok, ',')) {
                                if (!tok.empty()) tokens.push_back(tok);
                            }
                            const auto& piles = board.piles();
                            const size_t basePileIdx = (b.ghostPile >= 0 && static_cast<size_t>(b.ghostPile) < piles.size())
                                ? static_cast<size_t>(b.ghostPile)
                                : static_cast<size_t>(b.targetZone);
                            const Pile& basePile = piles[basePileIdx];
                            const bool isFound = (basePile.type == PileType::Foundation);
                            const float fanStep = std::max(18.0f, board.cardHeight() * 0.24f);
                            float anchorX = basePile.x;
                            float anchorY = basePile.y;
                            if (!isFound && !basePile.cards.empty()) {
                                anchorX = basePile.cards.back().x;
                                anchorY = basePile.cards.back().y;
                            }
                            for (size_t gi = 0; gi < tokens.size(); ++gi) {
                                const std::string& code = tokens[gi];
                                if (code.size() < 2) continue;
                                const char sCh = static_cast<char>(std::toupper(static_cast<unsigned char>(code.back())));
                                const std::string rStr = code.substr(0, code.size() - 1);
                                Suit gs = Suit::Spades;
                                if (sCh == 'H') gs = Suit::Hearts;
                                else if (sCh == 'D') gs = Suit::Diamonds;
                                else if (sCh == 'C') gs = Suit::Clubs;
                                int rVal = 1;
                                if (rStr == "A") rVal = 1;
                                else if (rStr == "J") rVal = 11;
                                else if (rStr == "Q") rVal = 12;
                                else if (rStr == "K") rVal = 13;
                                else rVal = std::clamp(std::stoi(rStr), 1, 13);

                                // If Foundation, pick the matching suit Foundation pile if available
                                float destX = anchorX;
                                float destY = anchorY;
                                if (isFound) {
                                    size_t foundOrd = 0;
                                    for (const auto& fp : piles) {
                                        if (fp.type == PileType::Foundation) {
                                            if ((foundOrd % 4) == static_cast<size_t>(gs)) {
                                                destX = fp.x;
                                                destY = fp.y;
                                                break;
                                            }
                                            ++foundOrd;
                                        }
                                    }
                                } else {
                                    destY = anchorY + static_cast<float>(gi + 1) * fanStep;
                                }

                                GhostCardCue cue;
                                cue.card.suit = gs;
                                cue.card.rank = static_cast<Rank>(rVal);
                                cue.card.faceUp = true;
                                cue.startX = destX;
                                cue.startY = destY + board.cardHeight() * 0.45f;
                                cue.targetX = destX;
                                cue.targetY = destY;
                                cue.delaySec = b.ghostDelaySec + static_cast<float>(gi) * 0.55f;
                                cue.ageSec = 0.0f;
                                cue.durationSec = std::max(2.0f, b.durationSec - cue.delaySec - 0.15f);
                                cue.maxOpacity = 0.72f;
                                activeGhostCards.push_back(cue);
                            }
                        }
                    } else if (b.action == DirectorAction::PlayMoves) {
                        directorState.highlightZone = -1;
                        if (!autoPlayController.isActive()) {
                            autoPlayController.startDemo(board);
                            autoPlayController.pause();
                        }
                        const int mc = std::max(1, b.moveCount);
                        directorState.nextMoveAt = b.durationSec / static_cast<float>(mc + 1);
                    } else if (b.action == DirectorAction::ResetCamera) {
                        directorState.highlightZone = -1;
                        if (autoPlayController.isPlaying()) autoPlayController.pause();
                    } else if (b.action == DirectorAction::FinishGame) {
                        directorState.highlightZone = -1;
                        autoPlayController.start(board);
                        autoPlayController.setSpeed(AutoPlaySpeed::Hyper);
                        autoPlayController.play();
                    } else if (b.action == DirectorAction::HintMove ||
                               (b.action == DirectorAction::ExplicitMove && !b.hintText.empty())) {
                        directorState.highlightZone = -1;
                        if (autoPlayController.isPlaying()) autoPlayController.pause();
                        const float defaultHold = std::max(0.35f, b.durationSec - 0.45f);
                        const float holdSec = (b.hintHoldSec > 0.0f)
                            ? std::clamp(b.hintHoldSec, 0.25f, std::max(0.25f, b.durationSec - 0.12f))
                            : defaultHold;
                        directorState.hintMoveExecAt = holdSec;

                        if (b.fromPile >= 0 && b.toPile >= 0) {
                            const auto& piles = board.piles();
                            const size_t fp = static_cast<size_t>(b.fromPile);
                            const size_t tp = static_cast<size_t>(b.toPile);
                            if (fp < piles.size() && tp < piles.size() && !piles[fp].cards.empty()) {
                                const size_t ci = (b.cardIndex >= 0 && static_cast<size_t>(b.cardIndex) < piles[fp].cards.size())
                                    ? static_cast<size_t>(b.cardIndex)
                                    : (piles[fp].cards.size() - 1);
                                SolverMove mv{};
                                mv.action = SolverMove::Action::MoveCards;
                                mv.fromPile = static_cast<uint8_t>(fp);
                                mv.cardIndex = static_cast<uint8_t>(ci);
                                mv.toPile = static_cast<uint8_t>(tp);
                                std::string noteText = !b.hintText.empty()
                                    ? b.hintText
                                    : AutoPlayController::buildAutoRuleNote(board, mv);
                                if (noteText.empty()) noteText = b.caption;
                                autoPlayController.setDirectorRuleHint(noteText, holdSec, &mv);
                                directorState.moveFocusFrom = b.fromPile;
                                directorState.moveFocusCard = static_cast<int>(ci);
                                directorState.moveFocusTo = b.toPile;
                                directorState.moveFocusTimer = holdSec + 0.65f;
                                directorState.hintMovePrepared = true;
                            }
                        } else {
                            if (!autoPlayController.isActive()) {
                                autoPlayController.startDemo(board);
                                autoPlayController.pause();
                            }
                        }
                    } else if (b.action == DirectorAction::ExplicitMove) {
                        directorState.highlightZone = -1;
                        if (autoPlayController.isPlaying()) autoPlayController.pause();
                        if (b.fromPile >= 0 && b.toPile >= 0) {
                            const auto& piles = board.piles();
                            const size_t fp = static_cast<size_t>(b.fromPile);
                            const size_t tp = static_cast<size_t>(b.toPile);
                            if (fp < piles.size() && tp < piles.size() && !piles[fp].cards.empty()) {
                                const size_t ci = (b.cardIndex >= 0 && static_cast<size_t>(b.cardIndex) < piles[fp].cards.size())
                                    ? static_cast<size_t>(b.cardIndex)
                                    : (piles[fp].cards.size() - 1);
                                directorState.moveFocusFrom = b.fromPile;
                                directorState.moveFocusCard = static_cast<int>(ci);
                                directorState.moveFocusTo = b.toPile;
                                directorState.moveFocusTimer = std::min(b.durationSec, 2.2f);
                                const float sx = piles[fp].cards[ci].x + board.cardWidth() * 0.5f;
                                const float sy = piles[fp].cards[ci].y + board.cardHeight() * 0.5f;
                                const float dx = (piles[tp].cards.empty() ? piles[tp].x : piles[tp].cards.back().x) + board.cardWidth() * 0.5f;
                                const float dy = (piles[tp].cards.empty() ? piles[tp].y : piles[tp].cards.back().y) + board.cardHeight() * 0.5f;
                                ThemePalette apal = getPalette(board.tableTheme());
                                magicParticles.spawnArcTrail(sx, sy, dx, dy, apal.accentR, apal.accentG, apal.accentB, board.cardWidth(), 0.0f, true);
                                if (board.executeMove(static_cast<uint8_t>(fp), ci, static_cast<uint8_t>(tp))) {
                                    foley.triggerSound(FoleySound::Place, 0.85f);
                                }
                            }
                        }
                    } else if (b.action == DirectorAction::DrawStock) {
                        directorState.highlightZone = -1;
                        if (autoPlayController.isPlaying()) autoPlayController.pause();
                        directorState.moveFocusFrom = 0;
                        directorState.moveFocusCard = -1;
                        directorState.moveFocusTo = 1;
                        directorState.moveFocusTimer = std::min(b.durationSec, 1.6f);
                        if (board.drawFromStock()) {
                            foley.triggerSound(FoleySound::Deal, 0.85f);
                        }
                    } else if (b.action == DirectorAction::Hint) {
                        directorState.highlightZone = -1;
                        HintMove hm = board.findBestHint();
                        if (hm.valid) {
                            hintHighlight.active = true;
                            hintHighlight.fromPile = hm.fromPile;
                            hintHighlight.cardIndex = hm.cardIndex;
                            hintHighlight.toPile = hm.toPile;
                            hintHighlight.age = 0.0f;
                            hintHighlight.duration = std::max(1.2f, std::min(b.durationSec, 2.5f));
                            hintMoveCount = board.moveCount();
                            directorState.moveFocusFrom = hm.fromPile;
                            directorState.moveFocusCard = hm.cardIndex;
                            directorState.moveFocusTo = hm.toPile;
                            directorState.moveFocusTimer = hintHighlight.duration;
                        }
                    } else {
                        directorState.highlightZone = -1;
                    }
                };

                directorState.totalElapsed += dt;
                if (directorState.moveFocusTimer > 0.0f) {
                    directorState.moveFocusTimer = std::max(0.0f, directorState.moveFocusTimer - dt);
                    if (directorState.moveFocusTimer <= 0.0f) {
                        directorState.moveFocusFrom = -1;
                        directorState.moveFocusCard = -1;
                        directorState.moveFocusTo = -1;
                    }
                }
                const DirectorBeat& cur = directorState.beats[directorState.beatIdx];
                if (cur.action != DirectorAction::FinishGame && autoPlayController.isPlaying()) {
                    autoPlayController.pause();
                }
                if (directorState.beatTimer < 0.0f) {
                    startBeat(directorState.beatIdx);
                } else {
                    directorState.beatTimer += dt;
                    if ((cur.action == DirectorAction::HintMove ||
                         (cur.action == DirectorAction::ExplicitMove && !cur.hintText.empty())) &&
                        !directorState.hintMoveExecuted) {
                        const bool isExplicit = (cur.fromPile >= 0 && cur.toPile >= 0);
                        if (!isExplicit && !directorState.hintMovePrepared && !autoPlayController.isSolving()) {
                            if (!autoPlayController.isActive()) {
                                autoPlayController.startDemo(board);
                                autoPlayController.pause();
                            } else if (const SolverMove* mv = autoPlayController.peekCurrentOrNextMove()) {
                                std::string noteText = !cur.hintText.empty()
                                    ? cur.hintText
                                    : AutoPlayController::buildAutoRuleNote(board, *mv);
                                if (noteText.empty()) noteText = cur.caption;
                                const float remHold = std::max(0.25f, directorState.hintMoveExecAt - directorState.beatTimer);
                                autoPlayController.setDirectorRuleHint(noteText, remHold, mv);
                                directorState.moveFocusFrom = static_cast<int>(mv->fromPile);
                                directorState.moveFocusCard = static_cast<int>(mv->cardIndex);
                                directorState.moveFocusTo = static_cast<int>(mv->toPile);
                                directorState.moveFocusTimer = remHold + 0.65f;
                                directorState.hintMovePrepared = true;
                            }
                        }
                        if (directorState.hintMovePrepared && directorState.beatTimer >= directorState.hintMoveExecAt) {
                            const auto& piles = board.piles();
                            if (isExplicit) {
                                const size_t fp = static_cast<size_t>(cur.fromPile);
                                const size_t tp = static_cast<size_t>(cur.toPile);
                                if (fp < piles.size() && tp < piles.size() && !piles[fp].cards.empty()) {
                                    const size_t ci = (cur.cardIndex >= 0 && static_cast<size_t>(cur.cardIndex) < piles[fp].cards.size())
                                        ? static_cast<size_t>(cur.cardIndex)
                                        : (piles[fp].cards.size() - 1);
                                    const float sx = piles[fp].cards[ci].x + board.cardWidth() * 0.5f;
                                    const float sy = piles[fp].cards[ci].y + board.cardHeight() * 0.5f;
                                    const float dx = (piles[tp].cards.empty() ? piles[tp].x : piles[tp].cards.back().x) + board.cardWidth() * 0.5f;
                                    const float dy = (piles[tp].cards.empty() ? piles[tp].y : piles[tp].cards.back().y) + board.cardHeight() * 0.5f;
                                    ThemePalette apal = getPalette(board.tableTheme());
                                    magicParticles.spawnArcTrail(sx, sy, dx, dy, apal.accentR, apal.accentG, apal.accentB, board.cardWidth(), 0.0f, true);
                                    if (board.executeMove(static_cast<uint8_t>(fp), ci, static_cast<uint8_t>(tp))) {
                                        foley.triggerSound(FoleySound::Place, 0.85f);
                                    }
                                }
                            } else {
                                if (const SolverMove* mv = autoPlayController.peekCurrentOrNextMove()) {
                                    if (mv->fromPile < piles.size() && mv->toPile < piles.size()) {
                                        const auto& sp = piles[mv->fromPile];
                                        const auto& dp = piles[mv->toPile];
                                        float sx = sp.x + board.cardWidth() * 0.5f;
                                        float sy = sp.y + board.cardHeight() * 0.5f;
                                        if (mv->cardIndex < sp.cards.size()) {
                                            sx = sp.cards[mv->cardIndex].x + board.cardWidth() * 0.5f;
                                            sy = sp.cards[mv->cardIndex].y + board.cardHeight() * 0.5f;
                                        }
                                        float dx = dp.x + board.cardWidth() * 0.5f;
                                        float dy = dp.y + board.cardHeight() * 0.5f;
                                        if (!dp.cards.empty()) {
                                            dx = dp.cards.back().x + board.cardWidth() * 0.5f;
                                            dy = dp.cards.back().y + board.cardHeight() * 0.5f;
                                        }
                                        ThemePalette apal = getPalette(board.tableTheme());
                                        magicParticles.spawnArcTrail(sx, sy, dx, dy, apal.accentR, apal.accentG, apal.accentB, board.cardWidth(), 0.0f, true);
                                    }
                                }
                                autoPlayController.stepForward(board, &foley);
                            }
                            autoPlayController.clearDirectorRuleHint();
                            directorState.hintMoveExecuted = true;
                        }
                    }
                    if (cur.action == DirectorAction::PlayMoves && cur.moveCount > 0 && !autoPlayController.isSolving()) {
                        if (!autoPlayController.isActive()) {
                            autoPlayController.startDemo(board);
                            autoPlayController.pause();
                        } else if (directorState.movesDoneInBeat < cur.moveCount && directorState.beatTimer >= directorState.nextMoveAt) {
                            if (const SolverMove* mv = autoPlayController.peekCurrentOrNextMove()) {
                                directorState.moveFocusFrom = static_cast<int>(mv->fromPile);
                                directorState.moveFocusCard = static_cast<int>(mv->cardIndex);
                                directorState.moveFocusTo = static_cast<int>(mv->toPile);
                                directorState.moveFocusTimer = 1.65f;
                                const auto& piles = board.piles();
                                if (mv->fromPile < piles.size() && mv->toPile < piles.size()) {
                                    const auto& sp = piles[mv->fromPile];
                                    const auto& dp = piles[mv->toPile];
                                    float sx = sp.x + board.cardWidth() * 0.5f;
                                    float sy = sp.y + board.cardHeight() * 0.5f;
                                    if (mv->cardIndex < sp.cards.size()) {
                                        sx = sp.cards[mv->cardIndex].x + board.cardWidth() * 0.5f;
                                        sy = sp.cards[mv->cardIndex].y + board.cardHeight() * 0.5f;
                                    }
                                    float dx = dp.x + board.cardWidth() * 0.5f;
                                    float dy = dp.y + board.cardHeight() * 0.5f;
                                    if (!dp.cards.empty()) {
                                        dx = dp.cards.back().x + board.cardWidth() * 0.5f;
                                        dy = dp.cards.back().y + board.cardHeight() * 0.5f;
                                    }
                                    ThemePalette apal = getPalette(board.tableTheme());
                                    magicParticles.spawnArcTrail(sx, sy, dx, dy, apal.accentR, apal.accentG, apal.accentB,
                                                                 board.cardWidth(), 0.0f, true);
                                }
                            }
                            autoPlayController.stepForward(board, &foley);
                            ++directorState.movesDoneInBeat;
                            const float stepGap = cur.durationSec / static_cast<float>(cur.moveCount + 1);
                            directorState.nextMoveAt += stepGap;
                        }
                    }
                    const bool isFinishBeat = (cur.action == DirectorAction::FinishGame);
                    const bool finishReady = !isFinishBeat ||
                                             board.isVictory() ||
                                             autoPlayController.state() == AutoPlayState::Completed ||
                                             autoPlayController.state() == AutoPlayState::Failed;
                    if (directorState.beatTimer >= cur.durationSec && finishReady) {
                        if (directorState.beatIdx + 1 < directorState.beats.size()) {
                            startBeat(directorState.beatIdx + 1);
                        } else {
                            directorState.finished = true;
                            directorState.highlightZone = -1;
                            if (directorAutoExit) {
                                glfwSetWindowShouldClose(window, GLFW_TRUE);
                            }
                        }
                    }
                }
            }

            HelpOddsInfo oddsSnap;
            { std::lock_guard<std::mutex> lk(oddsMutex); oddsSnap = helpOdds; }
            const int activeHighlightZone = helpOpen
                ? highlightedHelpZone
                : (directorState.active ? directorState.highlightZone : -1);
            updateShowcaseCamera(showcaseCam, board, autoPlayController,
                                 activeHighlightZone,
                                 static_cast<float>(width), static_cast<float>(height), dt,
                                 directorState.active ? directorState.highlightZone : -1,
                                 directorState.active ? directorState.moveFocusFrom : -1,
                                 directorState.active ? directorState.moveFocusCard : -1,
                                 directorState.active ? directorState.moveFocusTo : -1);
            const float helpAnimDt = std::clamp(dt, 0.0f, 0.05f);
            if (helpOpen) {
                helpAnim = std::min(1.0f, helpAnim + helpAnimDt / 0.16f);
            } else {
                helpAnim = std::max(0.0f, helpAnim - helpAnimDt / 0.13f);
            }
            const float effectiveDragPivotAngle = dragPivotAngle + effectiveDragBaseAngle;
            for (size_t k = 0; k < dragChainCount; ++k) {
                renderDragChainAngles[k] = dragChainAngles[k] + effectiveDragBaseAngle;
            }
            HelpDrawerRenderState helpDrawerRenderState{};
            helpDrawerRenderState.dragging = helpDrawerDragging;
            helpDrawerRenderState.dragPreviewEdge = helpDragPreviewEdge;
            helpDrawerRenderState.pinnedTooltipText = helpPinnedTooltipText;
            helpDrawerRenderState.pinnedTooltipX = helpPinnedTooltipX;
            helpDrawerRenderState.pinnedTooltipY = helpPinnedTooltipY;
            TableRenderer::renderBoard(renderer, board, static_cast<float>(width), static_cast<float>(height),
                                       effectiveDragPile, effectiveDragCardIdx, effectiveDragOffsetX, effectiveDragOffsetY, hoveredBtn,
                                       menuOpen, menuAnchor, menuFlowVertical, isDraggingMenu, dragPreviewAnchor, dragPreviewFlowVertical,
                                       isGesturing, gestureStartX, gestureStartY, gestureCurX, gestureCurY,
                                       &dynamicLight, &autoPlayController,
                                       helpOpen, activeHighlightZone, helpScroller.offset(), fmx, fmy, &oddsSnap, &magicParticles, &hintHighlight,
                                       screensaverActive, &showcaseCam, directorHideHud,
                                       effectiveDragPivotAngle, effectiveDragGrabX, effectiveDragGrabY,
                                       dragChainCount > 0 ? renderDragChainAngles.data() : nullptr, dragChainCount,
                                       activeGhostCards.empty() ? nullptr : &activeGhostCards,
                                       (helpOpen || helpAnim > 0.001f) ? &helpLiveDemo : nullptr,
                                       victoryGather.active ? &victoryGather : nullptr,
                                       (!activeCfg.postFxAffectUi || pixelArtMode),
                                       (dragChainInitialized && dragChainCount > 0) ? dragChainPosX.data() : nullptr,
                                       (dragChainInitialized && dragChainCount > 0) ? dragChainPosY.data() : nullptr,
                                       helpAnim,
                                       victoryScript.isActive() ? &victoryScript : nullptr,
                                       victoryPreview.active ? &victoryPreview : nullptr,
                                       &helpDrawerRenderState);
            if (!activeCfg.postFxAffectUi || pixelArtMode) {
                renderer.applyPostFxPass();
            }
            foley.updateMusicPlayback();
            if (settingsDialog.isVisible()) {
                settingsDialog.update(dt);
                ThemePalette pal = getPalette(board.tableTheme());
                settingsDialog.render(renderer, static_cast<float>(width), static_cast<float>(height), uiFmx, uiFmy, pal, static_cast<float>(now));
            }
            if (seedDialog.isVisible()) {
                seedDialog.update(dt);
                ThemePalette pal = getPalette(board.tableTheme());
                seedDialog.render(renderer, static_cast<float>(width), static_cast<float>(height), uiFmx, uiFmy, pal, static_cast<float>(now), window);
            }
            if (statsDialog.isVisible()) {
                statsDialog.update(dt);
                ThemePalette pal = getPalette(board.tableTheme());
                statsDialog.render(renderer, static_cast<float>(width), static_cast<float>(height), uiFmx, uiFmy, pal, static_cast<float>(now));
            }
            if (gameBrowserDialog.isVisible()) {
                gameBrowserDialog.update(dt);
                ThemePalette pal = getPalette(board.tableTheme());
                gameBrowserDialog.render(
                    renderer,
                    static_cast<float>(width),
                    static_cast<float>(height),
                    uiFmx,
                    uiFmy,
                    pal,
                    board.safeTop(),
                    board.safeRight(),
                    board.safeBottom(),
                    board.safeLeft()
                );
            }
            if (commandPaletteDialog.isVisible()) {
                commandPaletteDialog.update(dt);
                ThemePalette pal = getPalette(board.tableTheme());
                commandPaletteDialog.render(renderer, static_cast<float>(width), static_cast<float>(height), uiFmx, uiFmy, pal);
            }
            if (gistImportDialog.isVisible()) {
                gistImportDialog.update(dt);
                ThemePalette pal = getPalette(board.tableTheme());
                gistImportDialog.render(renderer, static_cast<float>(width), static_cast<float>(height), uiFmx, uiFmy, pal, static_cast<float>(now));
            }
            if (loadingDialog.isOpen() && !directorState.active) {
                ThemePalette pal = getPalette(board.tableTheme());
                loadingDialog.render(renderer, static_cast<float>(width), static_cast<float>(height), uiFmx, uiFmy, pal, now);
            }
            if (scriptToastRemaining > 0.0f && !scriptToastText.empty() && !directorState.active) {
                const float elapsed = scriptToastDuration - scriptToastRemaining;
                float alpha = 1.0f;
                if (elapsed < 0.18f) {
                    alpha = std::clamp(elapsed / 0.18f, 0.0f, 1.0f);
                } else if (scriptToastRemaining < 0.35f) {
                    alpha = std::clamp(scriptToastRemaining / 0.35f, 0.0f, 1.0f);
                }
                const float fontSize = 13.0f;
                const float textW = static_cast<float>(scriptToastText.size()) * fontSize * 0.62f;
                const float padX = 18.0f;
                const float boxW = std::min(static_cast<float>(width) - 32.0f, std::max(160.0f, textW + padX * 2.0f));
                const float boxH = 34.0f;
                const float boxX = (static_cast<float>(width) - boxW) * 0.5f;
                const float boxY = board.safeTop() + 14.0f + (1.0f - alpha) * -8.0f;
                const auto& cpal = clockwork_ui::palette();
                renderer.drawRoundedRect(boxX, boxY + 2.0f, boxW, boxH, 8.0f, 0.0f, 0.0f, 0.0f, 0.38f * alpha, 4);
                renderer.drawRoundedRect(boxX, boxY, boxW, boxH, 8.0f,
                                         cpal.panelBedR, cpal.panelBedG, cpal.panelBedB, 0.94f * alpha, 4);
                renderer.drawRoundedRectOutline(boxX, boxY, boxW, boxH, 8.0f,
                                                cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 0.85f * alpha, 1.5f, 4);
                const float tx = boxX + (boxW - textW) * 0.5f;
                const float ty = boxY + (boxH - fontSize) * 0.5f;
                eatsbits::ui::glyph::drawVectorText(renderer, scriptToastText.c_str(), tx, ty, fontSize,
                                                    0.98f, 0.96f, 0.90f, alpha);
            }

            // Opening Animated Title Card for Director Mode (2x scale, eased fly-in from left -> fly-out to right)
            if (directorState.active && !asyncManager.isBusy.load() && directorState.totalElapsed < 4.2f) {
                const float t = directorState.totalElapsed;
                const float fw = static_cast<float>(width);
                const float fh = static_cast<float>(height);
                const float cxBase = fw * 0.5f;
                const float cy = fh * 0.5f;
                const auto& cpal = clockwork_ui::palette();

                float scrimAlpha = 0.78f;
                float slideX = 0.0f;
                if (t < 0.65f) {
                    const float p = std::clamp(t / 0.65f, 0.0f, 1.0f);
                    const float easeOut = 1.0f - (1.0f - p) * (1.0f - p) * (1.0f - p);
                    slideX = -fw * 0.75f * (1.0f - easeOut);
                    scrimAlpha = 0.78f * easeOut;
                } else if (t > 3.45f) {
                    const float p = std::clamp((t - 3.45f) / 0.75f, 0.0f, 1.0f);
                    const float easeIn = p * p * p;
                    slideX = fw * 0.75f * easeIn;
                    scrimAlpha = 0.78f * (1.0f - easeIn);
                }

                renderer.drawRect(0.0f, 0.0f, fw, fh, 0.04f, 0.03f, 0.025f, scrimAlpha);

                const float cx = cxBase + slideX;
                if (cx > -150.0f && cx < fw + 150.0f) {
                    clockwork_ui::drawClockworkMenuOrb(renderer, cx, cy - 84.0f, 92.0f, true, false, static_cast<float>(now));

                    const char* brandTxt = "SolEngine";
                    const float brandSz = 76.0f;
                    const float brandW = eatsbits::ui::glyph::getVectorTextWidth(brandSz, brandTxt);
                    eatsbits::ui::glyph::drawVectorText(renderer, brandTxt, cx - brandW * 0.5f + 3.0f, cy + 38.0f, brandSz,
                                                        0.0f, 0.0f, 0.0f, 0.70f);
                    eatsbits::ui::glyph::drawVectorText(renderer, brandTxt, cx - brandW * 0.5f, cy + 34.0f, brandSz,
                                                        cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);

                    std::string gName = board.activeGameDef().name;
                    if (gName.empty()) gName = SolitaireBoard::variantName(board.variant());
                    const float subSz = 38.0f;
                    const float subW = eatsbits::ui::glyph::getVectorTextWidth(subSz, gName.c_str());
                    eatsbits::ui::glyph::drawVectorText(renderer, gName.c_str(), cx - subW * 0.5f + 2.0f, cy + 126.0f, subSz,
                                                        0.0f, 0.0f, 0.0f, 0.65f);
                    eatsbits::ui::glyph::drawVectorText(renderer, gName.c_str(), cx - subW * 0.5f, cy + 124.0f, subSz,
                                                        0.94f, 0.90f, 0.82f, 0.96f);
                }
            }

            // Free Table / Tabletop Sandbox overlays (selection highlights, marquee box, ghost drop preview, floating action pill, rotate handle)
            if (!gameBrowserDialog.isOpen()) {
                sandboxLayoutPickerMode = false;
            }
            sandboxPillButtons.clear();
            sandboxRotateHandleVisible = false;
            if (sandboxSelectedPiles.empty()) {
                sandboxShapeBarOpen = false;
            }
            if (board.isSandbox() && !modalOpen && !screensaverActive && !directorState.active) {
                sanitizeSandboxSelection();
                const auto& cpal = clockwork_ui::palette();
                const float fw = static_cast<float>(width);
                const float fh = static_cast<float>(height);
                const float cw = board.cardWidth();
                const float ch = board.cardHeight();
                auto toScreenX = [&](float bx) -> float {
                    return (showcaseCam.zoom > 1.0005f) ? (fw * 0.5f + (bx - showcaseCam.focusX) * showcaseCam.zoom) : bx;
                };
                auto toScreenY = [&](float by) -> float {
                    return (showcaseCam.zoom > 1.0005f) ? (fh * 0.5f + (by - showcaseCam.focusY) * showcaseCam.zoom) : by;
                };
                const float sc = (showcaseCam.zoom > 1.0005f) ? showcaseCam.zoom : 1.0f;

                // 1. Highlight outlines for selected piles (rotation-aware) + compute rotated union bounding box
                float selMinX = 1e9f, selMinY = 1e9f, selMaxX = -1e9f, selMaxY = -1e9f;
                auto expandRotatedBounds = [&](float rx, float ry, float rw, float rh, float ang) {
                    const float cx = rx + rw * 0.5f;
                    const float cy = ry + rh * 0.5f;
                    const float hw = rw * 0.5f;
                    const float hh = rh * 0.5f;
                    const float cs = std::abs(std::cos(ang));
                    const float sn = std::abs(std::sin(ang));
                    const float ex = hw * cs + hh * sn;
                    const float ey = hw * sn + hh * cs;
                    selMinX = std::min(selMinX, cx - ex);
                    selMinY = std::min(selMinY, cy - ey);
                    selMaxX = std::max(selMaxX, cx + ex);
                    selMaxY = std::max(selMaxY, cy + ey);
                };
                for (int pIdx : sandboxSelectedPiles) {
                    const auto& p = board.piles()[static_cast<size_t>(pIdx)];
                    if (p.cards.empty()) continue;
                    const bool isFanned = (std::abs(p.fanDirX) > 0.01f || std::abs(p.fanDirY) > 0.01f);
                    if (!isFanned || p.cards.size() == 1) {
                        const Card& topC = p.cards.back();
                        const float sx0 = toScreenX(topC.x) - 3.0f;
                        const float sy0 = toScreenY(topC.y) - 3.0f;
                        const float sw = cw * sc + 6.0f;
                        const float sh = ch * sc + 6.0f;
                        const float ang = topC.angle;
                        {
                            ScopedCardRotation selRotGuard(renderer, ang, sx0 + sw * 0.5f, sy0 + sh * 0.5f);
                            renderer.drawRoundedRect(sx0, sy0, sw, sh, 8.0f,
                                                     cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 0.10f, 4);
                            renderer.drawRoundedRectOutline(sx0, sy0, sw, sh, 8.0f,
                                                            cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.88f, 2.0f, 4);
                        }
                        expandRotatedBounds(sx0, sy0, sw, sh, ang);
                    } else {
                        // Fanned pile: highlight each card at its exact angle (or unified angled envelope)
                        float px0 = p.cards[0].x, py0 = p.cards[0].y;
                        float px1 = px0 + cw, py1 = py0 + ch;
                        for (const auto& c : p.cards) {
                            px0 = std::min(px0, c.x);
                            py0 = std::min(py0, c.y);
                            px1 = std::max(px1, c.x + cw);
                            py1 = std::max(py1, c.y + ch);
                        }
                        const float sx0 = toScreenX(px0) - 3.0f;
                        const float sy0 = toScreenY(py0) - 3.0f;
                        const float sw = (px1 - px0) * sc + 6.0f;
                        const float sh = (py1 - py0) * sc + 6.0f;
                        const float ang = p.angle;
                        {
                            ScopedCardRotation selRotGuard(renderer, ang, sx0 + sw * 0.5f, sy0 + sh * 0.5f);
                            renderer.drawRoundedRect(sx0, sy0, sw, sh, 8.0f,
                                                     cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 0.10f, 4);
                            renderer.drawRoundedRectOutline(sx0, sy0, sw, sh, 8.0f,
                                                            cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.88f, 2.0f, 4);
                        }
                        expandRotatedBounds(sx0, sy0, sw, sh, ang);
                    }
                }

                // 2. Marquee rubber-band selection box
                if (sandboxMarqueeActive) {
                    const float mx0 = toScreenX(std::min(sandboxMarqueeStartX, sandboxMarqueeCurX));
                    const float my0 = toScreenY(std::min(sandboxMarqueeStartY, sandboxMarqueeCurY));
                    const float mx1 = toScreenX(std::max(sandboxMarqueeStartX, sandboxMarqueeCurX));
                    const float my1 = toScreenY(std::max(sandboxMarqueeStartY, sandboxMarqueeCurY));
                    const float mw = mx1 - mx0;
                    const float mh = my1 - my0;
                    if (mw > 2.0f || mh > 2.0f) {
                        renderer.drawRoundedRect(mx0, my0, mw, mh, 5.0f,
                                                 cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 0.14f, 4);
                        renderer.drawRoundedRectOutline(mx0, my0, mw, mh, 5.0f,
                                                        cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.90f, 1.8f, 4);
                    }
                }

                // 3. Ghost drop-intent preview while dragging near another pile (Stack vs Cascade)
                if (draggedPile >= 0 && draggedPile < static_cast<int>(board.piles().size()) &&
                    draggedCardIdx >= 0 && std::hypot(dragOffsetX, dragOffsetY) > 6.0f) {
                    const auto& srcP = board.piles()[static_cast<size_t>(draggedPile)];
                    if (static_cast<size_t>(draggedCardIdx) < srcP.cards.size()) {
                        const Card& lead = srcP.cards[static_cast<size_t>(draggedCardIdx)];
                        const float dropCx = lead.x + dragOffsetX + cw * 0.5f;
                        const float dropCy = lead.y + dragOffsetY + ch * 0.5f;
                        bool cascadeIntent = false;
                        const int tgtIdx = board.sandboxHitTestDropTarget(draggedPile, dropCx, dropCy, cascadeIntent);
                        if (tgtIdx >= 0 && tgtIdx < static_cast<int>(board.piles().size())) {
                            const auto& tgtP = board.piles()[static_cast<size_t>(tgtIdx)];
                            const float baseX = tgtP.cards.empty() ? tgtP.x : tgtP.cards.back().targetX;
                            const float baseY = tgtP.cards.empty() ? tgtP.y : tgtP.cards.back().targetY;
                            const float tgtAng = tgtP.cards.empty() ? tgtP.angle : tgtP.cards.back().angle;
                            const float gx = toScreenX(baseX);
                            const float gy = toScreenY(baseY + (cascadeIntent ? std::round(ch * 0.24f) : 0.0f));
                            {
                                ScopedCardRotation ghostRotGuard(renderer, tgtAng, gx + cw * sc * 0.5f, gy + ch * sc * 0.5f);
                                renderer.drawRoundedRect(gx, gy, cw * sc, ch * sc, 7.0f,
                                                         cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.14f, 4);
                                renderer.drawRoundedRectOutline(gx, gy, cw * sc, ch * sc, 7.0f,
                                                                cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.92f, 2.2f, 4);
                            }
                            const char* tag = cascadeIntent ? "CASCADE" : "STACK";
                            const float tsz = 10.0f;
                            const float tw = eatsbits::ui::glyph::getVectorTextWidth(tsz, tag);
                            renderer.drawRoundedRect(gx + (cw * sc - tw - 12.0f) * 0.5f, gy - 20.0f, tw + 12.0f, 16.0f, 4.0f,
                                                     cpal.panelBedR, cpal.panelBedG, cpal.panelBedB, 0.92f, 4);
                            eatsbits::ui::glyph::drawVectorText(renderer, tag, gx + (cw * sc - tw) * 0.5f, gy - 17.0f, tsz,
                                                                cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.98f);
                        }
                    }
                }

                // 4. Floating contextual action pill (FLIP | SHUFFLE | FAN | SHAPE | GATHER) + inline Shape bar + bottom-corner Rotate Handle
                if (!sandboxSelectedPiles.empty() && !sandboxMarqueeActive && draggedPile < 0 && !sandboxGroupDragging && selMaxX > selMinX) {
                    if (!sandboxRotateDragging) {
                        struct PillSpec { const char* id; const char* label; };
                        static constexpr PillSpec kSpecs[] = {
                            { "flip", "FLIP (V)" },
                            { "shuffle", "SHUFFLE (K)" },
                            { "fan", "FAN (U)" },
                            { "shape_toggle", "SHAPE" },
                            { "gather", "GATHER (B)" }
                        };
                        const float fontSz = 10.0f;
                        const float btnPadX = 8.5f;
                        const float btnH = 24.0f;
                        const float gap = 5.0f;
                        float totalW = 10.0f;
                        float widths[5]{};
                        for (int i = 0; i < 5; ++i) {
                            widths[i] = eatsbits::ui::glyph::getVectorTextWidth(fontSz, kSpecs[i].label) + btnPadX * 2.0f;
                            totalW += widths[i] + (i > 0 ? gap : 0.0f);
                        }
                        const float pillH = btnH + 8.0f;
                        float pillX = (selMinX + selMaxX) * 0.5f - totalW * 0.5f;
                        float pillY = selMinY - pillH - 8.0f;
                        const bool placedAbove = (pillY >= board.safeTop() + 10.0f);
                        if (!placedAbove) {
                            pillY = selMaxY + 12.0f;
                        }
                        pillX = std::clamp(pillX, 12.0f, std::max(12.0f, fw - totalW - 12.0f));
                        pillY = std::clamp(pillY, 10.0f, std::max(10.0f, fh - pillH - 52.0f));

                        renderer.drawRoundedRect(pillX, pillY + 2.0f, totalW, pillH, 8.0f, 0.0f, 0.0f, 0.0f, 0.42f, 4);
                        renderer.drawRoundedRect(pillX, pillY, totalW, pillH, 8.0f,
                                                 cpal.panelBedR, cpal.panelBedG, cpal.panelBedB, 0.94f, 4);
                        renderer.drawRoundedRectOutline(pillX, pillY, totalW, pillH, 8.0f,
                                                        cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 0.85f, 1.4f, 4);

                        float bx = pillX + 5.0f;
                        const float by = pillY + 4.0f;
                        for (int i = 0; i < 5; ++i) {
                            const bool isShapeActive = (i == 3 && sandboxShapeBarOpen);
                            const bool hov = (uiFmx >= bx && uiFmx <= bx + widths[i] && uiFmy >= by && uiFmy <= by + btnH);
                            renderer.drawRoundedRect(bx, by, widths[i], btnH, 5.0f,
                                                     (hov || isShapeActive) ? cpal.brassBrightR : cpal.chassisLightR,
                                                     (hov || isShapeActive) ? cpal.brassBrightG : cpal.chassisLightG,
                                                     (hov || isShapeActive) ? cpal.brassBrightB : cpal.chassisLightB,
                                                     (hov || isShapeActive) ? 0.38f : 0.72f, 4);
                            if (hov || isShapeActive) {
                                renderer.drawRoundedRectOutline(bx, by, widths[i], btnH, 5.0f,
                                                                cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.90f, 1.2f, 4);
                            }
                            const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSz, kSpecs[i].label);
                            eatsbits::ui::glyph::drawVectorText(renderer, kSpecs[i].label,
                                                                bx + (widths[i] - tw) * 0.5f, by + (btnH - fontSz) * 0.5f,
                                                                fontSz, 0.97f, 0.95f, 0.88f, 0.98f);
                            sandboxPillButtons.push_back({ bx, by, widths[i], btnH, kSpecs[i].id, kSpecs[i].label });
                            bx += widths[i] + gap;
                        }

                        // 4b. Inline 6-Shape sub-strip when SHAPE is toggled open
                        if (sandboxShapeBarOpen) {
                            static constexpr PillSpec kShapes[] = {
                                { "shape:line", "LINE" },
                                { "shape:arc", "ARC" },
                                { "shape:circle", "CIRCLE" },
                                { "shape:triangle", "TRIANGLE" },
                                { "shape:grid", "GRID" },
                                { "shape:scatter", "SCATTER" }
                            };
                            const float sFontSz = 9.5f;
                            const float sPadX = 8.0f;
                            const float sBtnH = 22.0f;
                            const float sGap = 4.5f;
                            float sTotalW = 10.0f;
                            float sWidths[6]{};
                            for (int i = 0; i < 6; ++i) {
                                sWidths[i] = eatsbits::ui::glyph::getVectorTextWidth(sFontSz, kShapes[i].label) + sPadX * 2.0f;
                                sTotalW += sWidths[i] + (i > 0 ? sGap : 0.0f);
                            }
                            const float sPillH = sBtnH + 8.0f;
                            float sPillX = std::clamp(pillX + (totalW - sTotalW) * 0.5f, 12.0f, std::max(12.0f, fw - sTotalW - 12.0f));
                            float sPillY = placedAbove ? (pillY + pillH + 5.0f) : (pillY - sPillH - 5.0f);
                            sPillY = std::clamp(sPillY, 10.0f, std::max(10.0f, fh - sPillH - 52.0f));

                            renderer.drawRoundedRect(sPillX, sPillY + 2.0f, sTotalW, sPillH, 7.0f, 0.0f, 0.0f, 0.0f, 0.40f, 4);
                            renderer.drawRoundedRect(sPillX, sPillY, sTotalW, sPillH, 7.0f,
                                                     cpal.panelBedR, cpal.panelBedG, cpal.panelBedB, 0.95f, 4);
                            renderer.drawRoundedRectOutline(sPillX, sPillY, sTotalW, sPillH, 7.0f,
                                                            cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.80f, 1.2f, 4);

                            float sbx = sPillX + 5.0f;
                            const float sby = sPillY + 4.0f;
                            for (int i = 0; i < 6; ++i) {
                                const bool hov = (uiFmx >= sbx && uiFmx <= sbx + sWidths[i] && uiFmy >= sby && uiFmy <= sby + sBtnH);
                                renderer.drawRoundedRect(sbx, sby, sWidths[i], sBtnH, 4.5f,
                                                         hov ? cpal.furnaceAmberR : cpal.chassisLightR,
                                                         hov ? cpal.furnaceAmberG : cpal.chassisLightG,
                                                         hov ? cpal.furnaceAmberB : cpal.chassisLightB,
                                                         hov ? 0.48f : 0.72f, 4);
                                if (hov) {
                                    renderer.drawRoundedRectOutline(sbx, sby, sWidths[i], sBtnH, 4.5f,
                                                                    cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.92f, 1.1f, 4);
                                }
                                const float tw = eatsbits::ui::glyph::getVectorTextWidth(sFontSz, kShapes[i].label);
                                eatsbits::ui::glyph::drawVectorText(renderer, kShapes[i].label,
                                                                    sbx + (sWidths[i] - tw) * 0.5f, sby + (sBtnH - sFontSz) * 0.5f,
                                                                    sFontSz, 0.98f, 0.96f, 0.90f, 0.98f);
                                sandboxPillButtons.push_back({ sbx, sby, sWidths[i], sBtnH, kShapes[i].id, kShapes[i].label });
                                sbx += sWidths[i] + sGap;
                            }
                        }
                    }

                    // 4c. Bottom-Right Corner Circular Rotate Handle (click +15 deg, right-click -15 deg, double-click reset, drag smooth)
                    const float rhR = sandboxRotateHandleR;
                    const float rhX = std::clamp(selMaxX + 6.0f, rhR + 8.0f, fw - rhR - 8.0f);
                    const float rhY = std::clamp(selMaxY + 6.0f, rhR + 8.0f, fh - rhR - 46.0f);
                    sandboxRotateHandleX = rhX;
                    sandboxRotateHandleY = rhY;
                    sandboxRotateHandleVisible = true;
                    const bool rhHov = sandboxRotateDragging || (std::hypot(uiFmx - rhX, uiFmy - rhY) <= (rhR + 5.0f));

                    renderer.drawCircle(rhX, rhY + 2.0f, rhR, 0.0f, 0.0f, 0.0f, 0.45f, 24);
                    renderer.drawCircle(rhX, rhY, rhR,
                                        rhHov ? cpal.brassBrightR : cpal.panelBedR,
                                        rhHov ? cpal.brassBrightG : cpal.panelBedG,
                                        rhHov ? cpal.brassBrightB : cpal.panelBedB,
                                        rhHov ? 0.92f : 0.94f, 24);
                    renderer.drawCircleOutline(rhX, rhY, rhR,
                                               cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB,
                                               rhHov ? 1.0f : 0.85f, rhHov ? 2.0f : 1.5f, 24);

                    // Draw crisp circular curved-arrow vector Rotate Icon inside the handle
                    const float iconR = rhR * 0.50f;
                    const float icR = rhHov ? 0.12f : cpal.brassHighlightR;
                    const float icG = rhHov ? 0.10f : cpal.brassHighlightG;
                    const float icB = rhHov ? 0.08f : cpal.brassHighlightB;
                    constexpr int kArcSegs = 12;
                    constexpr float kArcStart = -0.65f;
                    constexpr float kArcSpan = 4.65f; // ~266 deg sweep
                    for (int s = 0; s < kArcSegs; ++s) {
                        const float a0 = kArcStart + (kArcSpan * static_cast<float>(s)) / static_cast<float>(kArcSegs);
                        const float a1 = kArcStart + (kArcSpan * static_cast<float>(s + 1)) / static_cast<float>(kArcSegs);
                        renderer.drawLine(rhX + std::cos(a0) * iconR, rhY + std::sin(a0) * iconR,
                                          rhX + std::cos(a1) * iconR, rhY + std::sin(a1) * iconR,
                                          icR, icG, icB, 0.98f, 2.0f);
                    }
                    // Arrowhead at the end of the arc
                    const float tipA = kArcStart + kArcSpan;
                    const float tipX = rhX + std::cos(tipA) * iconR;
                    const float tipY = rhY + std::sin(tipA) * iconR;
                    const float tanX = -std::sin(tipA);
                    const float tanY = std::cos(tipA);
                    const float radX = std::cos(tipA);
                    const float radY = std::sin(tipA);
                    renderer.drawLine(tipX, tipY, tipX - tanX * 4.5f + radX * 3.0f, tipY - tanY * 4.5f + radY * 3.0f,
                                      icR, icG, icB, 0.98f, 2.0f);
                    renderer.drawLine(tipX, tipY, tipX - tanX * 4.2f - radX * 3.2f, tipY - tanY * 4.2f - radY * 3.2f,
                                      icR, icG, icB, 0.98f, 2.0f);

                    // Live degree readout badge while actively dragging the Rotate Handle
                    if (sandboxRotateDragging) {
                        const int deg = static_cast<int>(std::lround(sandboxRotateLiveDeltaRad * (180.0f / 3.14159265f)));
                        const std::string degTxt = (deg > 0 ? "+" : "") + std::to_string(deg) + " DEG";
                        const float dSz = 10.5f;
                        const float dW = eatsbits::ui::glyph::getVectorTextWidth(dSz, degTxt.c_str()) + 14.0f;
                        const float dX = std::clamp(rhX + rhR + 8.0f, 8.0f, fw - dW - 8.0f);
                        const float dY = std::clamp(rhY - 11.0f, 8.0f, fh - 32.0f);
                        renderer.drawRoundedRect(dX, dY, dW, 22.0f, 6.0f,
                                                 cpal.panelBedR, cpal.panelBedG, cpal.panelBedB, 0.95f, 4);
                        renderer.drawRoundedRectOutline(dX, dY, dW, 22.0f, 6.0f,
                                                        cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.90f, 1.3f, 4);
                        eatsbits::ui::glyph::drawVectorText(renderer, degTxt.c_str(), dX + 7.0f, dY + 5.5f, dSz,
                                                            cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.98f);
                    }
                }
            }

            // Draw hold progress ring on active button
            if (pressedToolbarBtn != BtnNone && !holdTriggered &&
                (pressedToolbarBtn == BtnNewDeal || pressedToolbarBtn == BtnToolbarResize ||
                 pressedToolbarBtn == BtnUndo || pressedToolbarBtn == BtnRedo ||
                 pressedToolbarBtn == BtnAutoPlayFxToggle || pressedToolbarBtn == BtnCopyMoves)) {
                float progress = std::clamp((static_cast<float>(now) - pressStartTime) / 0.35f, 0.0f, 1.0f);
                if (progress > 0.05f) {
                    const auto& cpal = clockwork_ui::palette();
                    renderer.drawCircleOutline(pressStartX, pressStartY, 22.0f,
                                               cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.95f, 2.2f, 28);
                    renderer.drawCircle(pressStartX, pressStartY, 14.0f * progress,
                                        cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 0.35f, 20);
                }
            }

            if (playMenuOpen) {
                int dummyHover = -1;
                drawPlayContextMenu(renderer, static_cast<float>(width), static_cast<float>(height),
                                    playMenuAnchorX, playMenuAnchorY, uiFmx, uiFmy,
                                    SettingsManager::instance().settings().guaranteeSolvable, dummyHover);
            }

            if (toolbarConfigOpen) {
                int dummyScale = -1;
                int dummyToggle = -1;
                bool dummyClose = false;
                drawToolbarConfigMenu(renderer, static_cast<float>(width), static_cast<float>(height),
                                      toolbarConfigAnchorX, toolbarConfigAnchorY, uiFmx, uiFmy,
                                      SettingsManager::instance().settings(),
                                      dummyScale, dummyToggle, dummyClose);
            }
            if (autoPlayFxMenuOpen && autoPlayController.isActive()) {
                const AutoPlayContext activeCtx = autoPlayController.activeContext();
                drawAutoPlayFxMenu(renderer, static_cast<float>(width), static_cast<float>(height),
                                   autoPlayFxMenuAnchorX, autoPlayFxMenuAnchorY, uiFmx, uiFmy,
                                   activeCtx, SettingsManager::instance().settings().autoPlayProfile(activeCtx));
            }
            if (copyMovesMenuOpen && autoPlayController.isActive()) {
                drawCopyMovesMenu(renderer, static_cast<float>(width), static_cast<float>(height),
                                  copyMovesMenuAnchorX, copyMovesMenuAnchorY, uiFmx, uiFmy,
                                  autoPlayController);
            }
            if (layoutFilterOpen && board.hasLayoutFamilies()) {
                const std::string curFam = board.layoutFamilyForSeed(board.effectiveLayoutSeed());
                drawLayoutFilterPopover(renderer, static_cast<float>(width), static_cast<float>(height),
                                        uiFmx, uiFmy, activeGameId(), board.layoutFamilies(), curFam);
            }
            if (!recordMovesPath.empty() && !recordStatusBanner.empty() && recordStatusTimer > 0.0f) {
                const float fw = static_cast<float>(width);
                const float bw = eatsbits::ui::glyph::getVectorTextWidth(13.0f, recordStatusBanner.c_str()) + 28.0f;
                const float bx = (fw - bw) * 0.5f;
                renderer.drawRoundedRect(bx, 12.0f, bw, 28.0f, 6.0f,
                                         lastRecordedSolvable ? 0.06f : 0.35f,
                                         lastRecordedSolvable ? 0.14f : 0.06f,
                                         0.06f, 0.90f, 4);
                eatsbits::ui::glyph::drawVectorText(renderer, recordStatusBanner.c_str(), bx + 14.0f, 19.0f, 13.0f,
                                                    lastRecordedSolvable ? 0.55f : 1.0f,
                                                    lastRecordedSolvable ? 0.95f : 0.45f,
                                                    lastRecordedSolvable ? 0.60f : 0.45f, 1.0f);
            }

            renderer.endFrame();
            renderer.clearSceneCamera();

#if defined(_WIN32)
            if (capturingScreenshotThisFrame) {
                scriptToastRemaining = savedToastRemaining;
                pendingScreenshotCapture = false;
                std::vector<uint8_t> rgba;
                const bool readOk = renderer.readbackCapturedRgba(rgba);
                renderer.disableOffscreenCapture();
                renderer.resize(width, height);

                if (readOk && !rgba.empty()) {
                    std::string gameName = board.activeGameDef().name;
                    if (gameName.empty()) {
                        gameName = SolitaireBoard::variantName(board.variant());
                    }
                    std::string gameSlug = slugifyScreenshotName(gameName);
                    if (gameSlug.empty()) {
                        gameSlug = "solitaire";
                    }

                    const std::filesystem::path outDir = resolveScreenshotOutputDir();
                    const std::string fileName = gameSlug + "-screenshot.jpg";
                    const std::filesystem::path outPath = outDir / fileName;
                    const std::string outPathStr = outPath.string();

                    if (writeJpegWic(outPath, width, height, rgba.data(), 0.88f)) {
                        foley.triggerSound(FoleySound::WoodClick, 0.8f);
                        scriptToastText = "Saved screenshot: " + fileName;
                        scriptToastDuration = 3.5f;
                        scriptToastRemaining = 3.5f;
                        std::cout << "[SolEngine] Screenshot saved (" << width << "x" << height << "): "
                                  << outPathStr << std::endl;
                    } else {
                        scriptToastText = "Failed to save screenshot: " + fileName;
                        scriptToastDuration = 4.0f;
                        scriptToastRemaining = 4.0f;
                        std::cerr << "[SolEngine] Failed to write screenshot JPG: " << outPathStr << std::endl;
                    }
                } else {
                    scriptToastText = "Screenshot capture failed";
                    scriptToastDuration = 3.5f;
                    scriptToastRemaining = 3.5f;
                    std::cerr << "[SolEngine] Screenshot readback failed." << std::endl;
                }
            }
#endif
        }
    }
};

static std::unique_ptr<InteractiveContext> s_activeContext;

int TableRenderer::runInteractiveWindow(
    SolitaireBoard& board,
    AudioFoleyEngine& foley,
    uint32_t width,
    uint32_t height,
    [[maybe_unused]] int initialAaMode,
    bool startScreensaver,
    const DirectorOptions& directorOptions
) {
#if defined(__EMSCRIPTEN__)
    double initCssW = EM_ASM_DOUBLE({
        if (typeof document === 'undefined') return 1280;
        var container = document.getElementById('canvas-container');
        var cw = (container && container.clientWidth > 0) ? container.clientWidth : 0;
        var iw = (typeof window !== 'undefined' && window.innerWidth) ? window.innerWidth : 0;
        return Math.max(cw, iw) || 1280;
    });
    double initCssH = EM_ASM_DOUBLE({
        if (typeof document === 'undefined') return 720;
        var container = document.getElementById('canvas-container');
        var ch = (container && container.clientHeight > 0) ? container.clientHeight : 0;
        var ih = (typeof window !== 'undefined' && window.innerHeight) ? window.innerHeight : 0;
        return Math.max(ch, ih) || 720;
    });
    double initDpr = EM_ASM_DOUBLE({
        return (typeof window !== 'undefined' && window.devicePixelRatio) ? window.devicePixelRatio : 1.0;
    });
    initDpr = std::clamp(initDpr, 1.0, 2.0);
    if (initCssW > 0.0 && initCssH > 0.0) {
        width = static_cast<uint32_t>(std::round(initCssW));
        height = static_cast<uint32_t>(std::round(initCssH));
    }
    uint32_t initFbW = static_cast<uint32_t>(std::round(static_cast<float>(width) * static_cast<float>(initDpr)));
    uint32_t initFbH = static_cast<uint32_t>(std::round(static_cast<float>(height) * static_cast<float>(initDpr)));
#endif

    if (!glfwInit()) {
        std::cerr << "[SolEngine] Failed to initialize GLFW windowing.\n";
        return 1;
    }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    const bool isOfflineExport = !directorOptions.exportVideoDir.empty() ||
                                 !directorOptions.exportThumbPngPath.empty() ||
                                 (directorOptions.exportSingleFrameRgba != nullptr);
    if (isOfflineExport) {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }
    const int winCreateW = isOfflineExport ? 640 : static_cast<int>(width);
    const int winCreateH = isOfflineExport ? 360 : static_cast<int>(height);
    GLFWwindow* window = glfwCreateWindow(winCreateW, winCreateH,
                                          "Solitaire Engine", nullptr, nullptr);
    if (!window) {
#if !defined(__EMSCRIPTEN__)
        const char* desc = nullptr;
        glfwGetError(&desc);
        std::cerr << "[SolEngine] Failed to create GLFW window: " << (desc ? desc : "unknown error") << "\n";
#else
        std::cerr << "[SolEngine] Failed to create GLFW window.\n";
#endif
        glfwTerminate();
        return 1;
    }

#if !defined(__EMSCRIPTEN__)
    // Set native desktop window and taskbar icon
    {
        GLFWimage glfwIcon;
        glfwIcon.width = solengine::clockwork_icon::kAppIconWidth;
        glfwIcon.height = solengine::clockwork_icon::kAppIconHeight;
        glfwIcon.pixels = const_cast<unsigned char*>(solengine::clockwork_icon::kAppIconRgba64);
        glfwSetWindowIcon(window, 1, &glfwIcon);
    }
#endif

#if defined(__EMSCRIPTEN__)
    EM_ASM({
        if (typeof document === 'undefined') return;
        var canvas = document.getElementById('canvas');
        if (canvas) {
            canvas.width = $0;
            canvas.height = $1;
            canvas.style.width = '100%';
            canvas.style.height = '100%';
        }
        if (typeof GLFW !== 'undefined' && GLFW.active) {
            GLFW.active.width = $2;
            GLFW.active.height = $3;
            GLFW.active.framebufferWidth = $0;
            GLFW.active.framebufferHeight = $1;
        }
    }, initFbW, initFbH, width, height);
#endif

    s_activeContext = std::make_unique<InteractiveContext>(board, foley, width, height, directorOptions.skipSessionRestore,
                                                           directorOptions.presetOverride);
    InteractiveContext& ctx = *s_activeContext;
    ctx.window = window;
    ctx.directorHideHud = directorOptions.hideHud;
    ctx.directorAutoExit = directorOptions.autoExit;
    ctx.recordMovesPath = directorOptions.recordMovesPath;
    ctx.lastRecordedUndoDepth = board.undoStack().size();
    if (!directorOptions.timelinePath.empty()) {
        if (loadDirectorTimeline(directorOptions.timelinePath, ctx.directorState.beats)) {
            ctx.directorState.active = true;
            ctx.directorState.beatIdx = 0;
            ctx.directorState.beatTimer = -1.0f; // Triggers startBeat(0) on first frame
            std::cout << "[SolEngine Director] Loaded " << ctx.directorState.beats.size()
                      << " beat(s) from " << directorOptions.timelinePath << "\n";
        } else {
            ctx.directorHideHud = false;
            ctx.scriptToastText = "Director timeline not found: " + directorOptions.timelinePath;
            ctx.scriptToastDuration = 8.0f;
            ctx.scriptToastRemaining = 8.0f;
            std::cerr << "[SolEngine Director] Failed to load timeline: " << directorOptions.timelinePath << "\n";
        }
    }

    glfwSetMouseButtonCallback(window, [](GLFWwindow* /*win*/, int button, int action, int /*mods*/) {
        if (!s_activeContext || action != GLFW_PRESS) return;
        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            s_activeContext->pendingLeftPress = true;
        } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
            s_activeContext->pendingRightPress = true;
        } else if (button == GLFW_MOUSE_BUTTON_MIDDLE) {
            s_activeContext->pendingMiddlePress = true;
        }
    });

    glfwSetKeyCallback(window, [](GLFWwindow* /*win*/, int key, int /*scancode*/, int action, int mods) {
        if (!s_activeContext) return;
        if (action == GLFW_PRESS || action == GLFW_REPEAT) {
            if (s_activeContext->pendingKeyEvents.size() < 64) {
                s_activeContext->pendingKeyEvents.push_back({key, action, mods});
            }
        }
    });

    glfwSetCharCallback(window, [](GLFWwindow* /*win*/, unsigned int codepoint) {
        if (!s_activeContext) return;
        if (s_activeContext->gistImportDialog.isOpen()) {
            s_activeContext->gistImportDialog.handleChar(codepoint);
        } else if (s_activeContext->commandPaletteDialog.isOpen()) {
            s_activeContext->commandPaletteDialog.handleChar(codepoint);
        } else if (s_activeContext->gameBrowserDialog.isOpen()) {
            s_activeContext->gameBrowserDialog.handleChar(codepoint);
        } else if (s_activeContext->settingsDialog.isOpen()) {
            s_activeContext->settingsDialog.handleChar(codepoint);
        } else if (s_activeContext->seedDialog.isOpen()) {
            s_activeContext->seedDialog.handleChar(codepoint);
        } else if (codepoint == '?' &&
                   !s_activeContext->statsDialog.isOpen() &&
                   !s_activeContext->loadingDialog.isOpen() &&
                   !s_activeContext->asyncManager.isBusy.load() &&
                   !s_activeContext->screensaverActive &&
                   !s_activeContext->victoryPreview.active) {
            s_activeContext->helpOpen = !s_activeContext->helpOpen;
            if (!s_activeContext->helpOpen) {
                s_activeContext->highlightedHelpZone = -1;
                s_activeContext->helpPinnedTooltipText.clear();
                s_activeContext->helpScroller.cancelDrag();
                s_activeContext->helpDraggingScrollbar = false;
            }
            s_activeContext->foley.triggerSound(FoleySound::Flip, 0.75f);
        }
    });

    glfwSetScrollCallback(window, [](GLFWwindow* /*win*/, double /*xoffset*/, double yoffset) {
        if (!s_activeContext) return;
        if (s_activeContext->gistImportDialog.isOpen()) {
            return;
        } else if (s_activeContext->commandPaletteDialog.isOpen()) {
            s_activeContext->commandPaletteDialog.handleScroll(static_cast<float>(yoffset));
        } else if (s_activeContext->gameBrowserDialog.isOpen()) {
            s_activeContext->gameBrowserDialog.handleScroll(static_cast<float>(yoffset));
        } else if (s_activeContext->settingsDialog.isOpen()) {
            s_activeContext->settingsDialog.handleScroll(static_cast<float>(yoffset));
        } else if (s_activeContext->seedDialog.isOpen()) {
            s_activeContext->seedDialog.handleScroll(static_cast<float>(yoffset));
        } else if (s_activeContext->statsDialog.isOpen()) {
            s_activeContext->statsDialog.handleScroll(static_cast<float>(yoffset));
        } else if (s_activeContext->helpOpen) {
            HelpOddsInfo oddsSnap;
            { std::lock_guard<std::mutex> lk(s_activeContext->oddsMutex); oddsSnap = s_activeContext->helpOdds; }
            const HelpSidebarLayout hl = buildHelpSidebarLayout(
                s_activeContext->board,
                static_cast<float>(s_activeContext->width),
                static_cast<float>(s_activeContext->height),
                0.0f,
                &oddsSnap
            );
            s_activeContext->helpPinnedTooltipText.clear();
            s_activeContext->helpScroller.setBounds(hl.contentH, hl.viewH);
            s_activeContext->helpScroller.handleWheel(static_cast<float>(yoffset), 42.0f);
        } else if (!s_activeContext->screensaverActive &&
                   !s_activeContext->loadingDialog.isOpen() &&
                   !s_activeContext->seedDialog.isOpen() &&
                   !s_activeContext->playMenuOpen &&
                   !s_activeContext->toolbarConfigOpen &&
                   !s_activeContext->autoPlayController.isActive()) {
            const float factor = std::pow(1.12f, static_cast<float>(yoffset));
            s_activeContext->zoomUserCameraAt(factor, s_activeContext->lastWarpedFmx, s_activeContext->lastWarpedFmy);
        }
    });

#if defined(__EMSCRIPTEN__)
    auto handleTouchEvent = [](int eventType, const EmscriptenTouchEvent* touchEvent, void* /*userData*/) -> EM_BOOL {
        if (!s_activeContext || !touchEvent) return EM_FALSE;
        auto& ctx = *s_activeContext;
        if (ctx.screensaverActive || ctx.loadingDialog.isOpen() || ctx.commandPaletteDialog.isOpen() ||
            ctx.gistImportDialog.isOpen() || ctx.seedDialog.isOpen() || ctx.gameBrowserDialog.isOpen() ||
            ctx.settingsDialog.isOpen() || ctx.helpOpen ||
            ctx.playMenuOpen || ctx.toolbarConfigOpen || ctx.autoPlayController.isActive()) {
            ctx.pinchActive = false;
            return EM_FALSE;
        }
        const double nowSec = glfwGetTime();
        if (touchEvent->numTouches >= 2 &&
            (eventType == EMSCRIPTEN_EVENT_TOUCHSTART || eventType == EMSCRIPTEN_EVENT_TOUCHMOVE)) {
            const float x0 = static_cast<float>(touchEvent->touches[0].targetX);
            const float y0 = static_cast<float>(touchEvent->touches[0].targetY);
            const float x1 = static_cast<float>(touchEvent->touches[1].targetX);
            const float y1 = static_cast<float>(touchEvent->touches[1].targetY);
            const float dist = std::max(8.0f, std::hypot(x1 - x0, y1 - y0));
            float midX = (x0 + x1) * 0.5f;
            float midY = (y0 + y1) * 0.5f;
            const auto& cfg = ctx.effectiveSettings_;
            PostFxSystem::instance().warpMouseCoords(
                cfg.postFxId, cfg.postFxOption, cfg.postFxIntensity,
                static_cast<float>(ctx.width), static_cast<float>(ctx.height), midX, midY);

            if (!ctx.pinchActive || eventType == EMSCRIPTEN_EVENT_TOUCHSTART) {
                ctx.pinchActive = true;
                ctx.pinchLastDist = dist;
                ctx.pinchLastMidX = midX;
                ctx.pinchLastMidY = midY;
                ctx.showcaseCam.userPanActive = true;
            } else {
                ctx.panUserCameraBy(midX - ctx.pinchLastMidX, midY - ctx.pinchLastMidY);
                if (ctx.pinchLastDist > 1.0f) {
                    ctx.zoomUserCameraAt(dist / ctx.pinchLastDist, midX, midY);
                }
                ctx.pinchLastDist = dist;
                ctx.pinchLastMidX = midX;
                ctx.pinchLastMidY = midY;
                ctx.showcaseCam.userPanActive = true;
            }
            ctx.pinchSuppressUntil = nowSec + 0.14;
            return EM_TRUE;
        }
        if (ctx.pinchActive && touchEvent->numTouches < 2) {
            ctx.pinchActive = false;
            ctx.showcaseCam.userPanActive = false;
            ctx.pinchSuppressUntil = nowSec + 0.14;
        }
        return EM_FALSE;
    };
    emscripten_set_touchstart_callback("#canvas", nullptr, EM_FALSE, handleTouchEvent);
    emscripten_set_touchmove_callback("#canvas", nullptr, EM_FALSE, handleTouchEvent);
    emscripten_set_touchend_callback("#canvas", nullptr, EM_FALSE, handleTouchEvent);
    emscripten_set_touchcancel_callback("#canvas", nullptr, EM_FALSE, handleTouchEvent);
#endif

    glfwSetDropCallback(window, [](GLFWwindow* /*win*/, int count, const char* paths[]) {
        for (int i = 0; i < count; ++i) {
            if (paths && paths[i]) {
                std::cout << "[SolEngine] Drag-and-drop file received: " << paths[i] << std::endl;
                loadFile(paths[i]);
            }
        }
    });
#if defined(__EMSCRIPTEN__)
    ctx.fbWidth = initFbW;
    ctx.fbHeight = initFbH;
    ctx.currentDpr = static_cast<float>(initDpr);
    ctx.renderer.setRenderScale(ctx.currentDpr, ctx.currentDpr);
#endif

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    HWND hwnd = glfwGetWin32Window(window);
    void* nativeHandle = hwnd ? static_cast<void*>(hwnd) : static_cast<void*>(window);
#else
    void* nativeHandle = static_cast<void*>(window);
#endif

#if defined(EATS_ENABLE_WEBGL2) && !defined(EATS_ENABLE_WEBGPU)
    constexpr auto kInteractiveBackend = eatsbits::ui::RenderBackendType::WebGL2;
#else
    constexpr auto kInteractiveBackend = eatsbits::ui::RenderBackendType::WebGPU;
#endif
    eatsbits::ui::BatchRenderer2D::setPreferLowPowerGpu(SettingsManager::instance().settings().preferLowPowerGpu);
#if defined(__EMSCRIPTEN__)
    if (!ctx.renderer.initialize(nativeHandle, initFbW, initFbH, kInteractiveBackend)) {
#else
    if (!ctx.renderer.initialize(nativeHandle, width, height, kInteractiveBackend)) {
#endif
        std::cerr << "[SolEngine] Failed to initialize 2D batch renderer.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        SettingRegistry::instance().setApplyCallback(nullptr);
        s_activeContext.reset();
        return 1;
    }

    ctx.renderer.setAntiAliasingMode(initialAaMode >= 4 ? 4 : 1);
    CardTextureCache::instance().initialize();
    if (eatsbits::ui::isGpuBackend(ctx.renderer.getBackendType())) {
        CardTextureCache::instance().buildGpuAtlas(ctx.renderer);
    }

#if defined(__EMSCRIPTEN__)
    double initSafeTop = EM_ASM_DOUBLE({
        if (typeof getComputedStyle === 'undefined' || typeof document === 'undefined') return 0.0;
        return parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--sat')) || 0.0;
    });
    double initSafeRight = EM_ASM_DOUBLE({
        if (typeof getComputedStyle === 'undefined' || typeof document === 'undefined') return 0.0;
        return parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--sar')) || 0.0;
    });
    double initSafeBottom = EM_ASM_DOUBLE({
        if (typeof getComputedStyle === 'undefined' || typeof document === 'undefined') return 0.0;
        return parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--sab')) || 0.0;
    });
    double initSafeLeft = EM_ASM_DOUBLE({
        if (typeof getComputedStyle === 'undefined' || typeof document === 'undefined') return 0.0;
        return parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--sal')) || 0.0;
    });
    board.setSafeAreaInsets(
        static_cast<float>(initSafeTop),
        static_cast<float>(initSafeRight),
        static_cast<float>(initSafeBottom),
        static_cast<float>(initSafeLeft)
    );
#endif
    board.computeLayout(static_cast<float>(width), static_cast<float>(height));
    ctx.lastTime = glfwGetTime();

    // Check user settings and asynchronously load/condition deck if different from baseline
    ctx.checkStartupSettingsLoad();
    if (startScreensaver) {
        ctx.enterScreensaverMode();
    } else if (!ctx.asyncManager.isBusy.load()) {
        foley.triggerSound(FoleySound::DeckShuffle, 0.85f);
    }

#if defined(__EMSCRIPTEN__)
    std::cout << "[SolEngine Web] Registering ResizeObserver and Emscripten requestAnimationFrame main loop..." << std::endl;
    EM_ASM({
        if (!window._solResizeHooked) {
            window._solResizeHooked = true;
            var notifyResize = function() {
                var container = document.getElementById('canvas-container');
                var cw = (container && container.clientWidth > 0) ? container.clientWidth : 0;
                var ch = (container && container.clientHeight > 0) ? container.clientHeight : 0;
                var iw = window.innerWidth || 0;
                var ih = window.innerHeight || 0;
                var w = Math.max(cw, iw) || 1280;
                var h = Math.max(ch, ih) || 720;
                var dpr = window.devicePixelRatio || 1.0;
                if (typeof Module !== 'undefined') {
                    if (Module._solengine_on_web_safe_area && typeof getComputedStyle !== 'undefined') {
                        var cs = getComputedStyle(document.documentElement);
                        var sat = parseFloat(cs.getPropertyValue('--sat')) || 0.0;
                        var sar = parseFloat(cs.getPropertyValue('--sar')) || 0.0;
                        var sab = parseFloat(cs.getPropertyValue('--sab')) || 0.0;
                        var sal = parseFloat(cs.getPropertyValue('--sal')) || 0.0;
                        Module._solengine_on_web_safe_area(sat, sar, sab, sal);
                    }
                    if (Module._solengine_on_web_resize) {
                        Module._solengine_on_web_resize(Math.round(w), Math.round(h), dpr);
                    }
                }
            };
            if (typeof ResizeObserver !== 'undefined') {
                var c = document.getElementById('canvas-container');
                if (c) {
                    new ResizeObserver(notifyResize).observe(c);
                }
            }
            window.addEventListener('resize', notifyResize);
            window.addEventListener('orientationchange', function() {
                setTimeout(notifyResize, 120);
                setTimeout(notifyResize, 350);
            });
            if (window.visualViewport) {
                window.visualViewport.addEventListener('resize', notifyResize);
            }
            notifyResize();
        }
    });
    emscripten_set_main_loop_arg([](void* arg) {
        auto* c = static_cast<InteractiveContext*>(arg);
        if (c) {
            c->updateAndRender();
        }
    }, &ctx, 0, 0);
    return 0;
#else
#if !defined(__EMSCRIPTEN__)
    if (directorOptions.exportSingleFrameRgba != nullptr || !directorOptions.exportThumbPngPath.empty()) {
        if (!ctx.renderer.enableOffscreenCapture(width, height)) {
            std::cerr << "[SolEngine Export] Failed to initialize offscreen capture.\n";
        } else {
            ctx.renderer.resize(width, height);
            ctx.board.computeLayout(static_cast<float>(width), static_cast<float>(height));
            const float fixedDt = 1.0f / 60.0f;
            int warmupTicks = 0;
            while (ctx.asyncManager.isBusy.load() && !glfwWindowShouldClose(window) && warmupTicks < 1800) {
                ctx.updateAndRender(fixedDt);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                ++warmupTicks;
            }
            // Settle deal animations and dynamic lighting for a clean composition
            const int settleFrames = !directorOptions.exportThumbPngPath.empty() ? 90 : 30;
            for (int f = 0; f < settleFrames; ++f) {
                ctx.updateAndRender(fixedDt);
            }
            std::vector<uint8_t> localRgba;
            std::vector<uint8_t>& targetRgba = directorOptions.exportSingleFrameRgba
                ? *directorOptions.exportSingleFrameRgba
                : localRgba;
            ctx.renderer.readbackCapturedRgba(targetRgba);
            ctx.renderer.disableOffscreenCapture();
            if (!directorOptions.exportThumbPngPath.empty()) {
                if (!targetRgba.empty() && writePngFile(directorOptions.exportThumbPngPath, width, height, targetRgba.data())) {
                    std::cout << "[SolEngine Export] Wrote thumbnail frame: " << directorOptions.exportThumbPngPath << "\n";
                } else {
                    std::cerr << "[SolEngine Export] Failed to write thumbnail PNG: " << directorOptions.exportThumbPngPath << "\n";
                }
            }
        }
    } else
#endif
    if (!directorOptions.exportVideoDir.empty()) {
        const uint32_t exportFps = std::clamp(directorOptions.exportFps, 15u, 120u);
        const float fixedDt = 1.0f / static_cast<float>(exportFps);
        const uint32_t samplesPerFrame = 48000u / exportFps;

        const std::string logPath = directorOptions.exportVideoDir + "/export.log";
        FILE* fLog = std::fopen(logPath.c_str(), "w");
        auto logMsg = [&](const char* msg) {
            std::fprintf(stderr, "%s\n", msg);
            std::fflush(stderr);
            if (fLog) {
                std::fprintf(fLog, "%s\n", msg);
                std::fflush(fLog);
            }
        };

        if (!ctx.renderer.enableOffscreenCapture(width, height)) {
            logMsg("[SolEngine Export] Failed to initialize offscreen capture.");
        } else {
            ctx.renderer.resize(width, height);
            ctx.board.computeLayout(static_cast<float>(width), static_cast<float>(height));

            logMsg("[SolEngine Export] Waiting for initial deck/texture load...");
            int warmupTicks = 0;
            while (ctx.asyncManager.isBusy.load() && !glfwWindowShouldClose(window) && warmupTicks < 1800) {
                ctx.updateAndRender(fixedDt);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                ++warmupTicks;
            }
            logMsg("[SolEngine Export] Assets ready. Starting capture...");

            const std::string rawPath = directorOptions.exportVideoDir + "/frames.raw";
            const std::string videoOnlyPath = directorOptions.exportVideoDir + "/video_only.mp4";
            const std::string wavPath = directorOptions.exportVideoDir + "/audio.wav";

            // Render 1 warmup frame to detect native pixel format (BGRA vs RGBA)
            std::vector<uint8_t> rawFrame;
            bool isBgra = true;
            FILE* fPipe = nullptr;
            FILE* fRaw = nullptr;
            bool usingPipe = false;
#if defined(_WIN32)
            HANDLE hFfmpegProc = nullptr;
#endif

            auto buildEncoderArgs = [](const std::string& encRaw) -> std::string {
                std::string enc;
                enc.reserve(encRaw.size());
                for (char c : encRaw) {
                    enc.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                }
                if (enc == "nvenc" || enc == "h264_nvenc") {
                    return "-c:v h264_nvenc -preset p5 -tune hq -rc vbr -cq 16 -b:v 0 -pix_fmt yuv420p";
                }
                if (enc == "amf" || enc == "h264_amf") {
                    return "-c:v h264_amf -quality balanced -rc cqp -qp_i 16 -qp_p 16 -pix_fmt yuv420p";
                }
                if (enc == "qsv" || enc == "h264_qsv") {
                    return "-c:v h264_qsv -preset medium -global_quality 16 -pix_fmt yuv420p";
                }
                if (enc == "videotoolbox" || enc == "h264_videotoolbox") {
                    return "-c:v h264_videotoolbox -q:v 68 -pix_fmt yuv420p";
                }
                return "-c:v libx264 -preset veryfast -crf 15 -x264-params rc-lookahead=10 -pix_fmt yuv420p";
            };
            const std::string encArgs = buildEncoderArgs(directorOptions.videoEncoder);

            if (!directorOptions.ffmpegBin.empty()) {
                ctx.updateAndRender(fixedDt);
                ctx.renderer.readbackCapturedNative(rawFrame, isBgra);
                const char* pixFmt = isBgra ? "bgra" : "rgba";
#if defined(_WIN32)
                std::string ffCmd = "\"" + directorOptions.ffmpegBin + "\" -y -loglevel error "
                                    "-f rawvideo -pix_fmt " + pixFmt + " -s " +
                                    std::to_string(width) + "x" + std::to_string(height) +
                                    " -r " + std::to_string(exportFps) +
                                    " -i - " + encArgs + " \"" +
                                    videoOnlyPath + "\"";
                HANDLE hRead = nullptr, hWrite = nullptr;
                SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
                // Use an 8 MB pipe buffer (vs Windows' 4 KB default) to avoid thousands of kernel stalls per 4K frame
                if (CreatePipe(&hRead, &hWrite, &sa, 8u * 1024u * 1024u)) {
                    SetHandleInformation(hWrite, HANDLE_FLAG_INHERIT, 0);
                    STARTUPINFOA si{};
                    si.cb = sizeof(si);
                    si.dwFlags = STARTF_USESTDHANDLES;
                    si.hStdInput = hRead;
                    si.hStdOutput = INVALID_HANDLE_VALUE;
                    si.hStdError = INVALID_HANDLE_VALUE;
                    PROCESS_INFORMATION pi{};
                    std::vector<char> cmdBuf(ffCmd.begin(), ffCmd.end());
                    cmdBuf.push_back('\0');
                    if (CreateProcessA(nullptr, cmdBuf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                        CloseHandle(hRead);
                        CloseHandle(pi.hThread);
                        hFfmpegProc = pi.hProcess;
                        int fd = _open_osfhandle(reinterpret_cast<intptr_t>(hWrite), _O_WRONLY | _O_BINARY);
                        if (fd != -1) {
                            fPipe = _fdopen(fd, "wb");
                        } else {
                            CloseHandle(hWrite);
                        }
                    } else {
                        CloseHandle(hRead);
                        CloseHandle(hWrite);
                    }
                }
#else
                std::string ffCmd = "\"" + directorOptions.ffmpegBin + "\" -y -loglevel warning "
                                    "-f rawvideo -pix_fmt " + pixFmt + " -s " +
                                    std::to_string(width) + "x" + std::to_string(height) +
                                    " -r " + std::to_string(exportFps) +
                                    " -i - " + encArgs + " \"" +
                                    videoOnlyPath + "\"";
                fPipe = popen(ffCmd.c_str(), "w");
#endif
                usingPipe = (fPipe != nullptr);
                if (usingPipe) {
                    const std::string encLabel = directorOptions.videoEncoder.empty() ? "libx264" : directorOptions.videoEncoder;
                    std::string msg = "[SolEngine Export] ffmpeg pipe connected (encoder: " + encLabel + ", async writer enabled).";
                    logMsg(msg.c_str());
                } else {
                    logMsg("[SolEngine Export] ffmpeg pipe failed, falling back to frames.raw.");
                }
            }
            if (!usingPipe) {
                fRaw = std::fopen(rawPath.c_str(), "wb");
            }
            FILE* fWav = std::fopen(wavPath.c_str(), "wb");
            if ((fPipe || fRaw) && fWav) {
                uint8_t wavHdr[44]{
                    'R','I','F','F', 0,0,0,0, 'W','A','V','E',
                    'f','m','t',' ', 16,0,0,0, 1,0, 2,0,
                    0x80,0xBB,0x00,0x00, // 48000 Hz
                    0x00,0xEE,0x02,0x00, // 48000 * 4 bytes/sec
                    4,0, 16,0,
                    'd','a','t','a', 0,0,0,0
                };
                std::fwrite(wavHdr, 1, 44, fWav);

                // Dedicated 3-buffer async frame writer overlaps GPU rendering/readback with ffmpeg pipe encoding
                FILE* videoOutFile = usingPipe ? fPipe : fRaw;
                constexpr size_t kMaxQueuedFrames = 3;
                std::mutex pipeMutex;
                std::condition_variable pipeCv;
                std::deque<std::vector<uint8_t>> readyFrames;
                std::deque<std::vector<uint8_t>> freeFrames;
                bool writerDone = false;
                std::thread writerThread([&]() {
                    while (true) {
                        std::vector<uint8_t> buf;
                        {
                            std::unique_lock<std::mutex> lk(pipeMutex);
                            pipeCv.wait(lk, [&]() { return !readyFrames.empty() || writerDone; });
                            if (readyFrames.empty()) {
                                if (writerDone) break;
                                continue;
                            }
                            buf = std::move(readyFrames.front());
                            readyFrames.pop_front();
                        }
                        if (!buf.empty() && videoOutFile) {
                            std::fwrite(buf.data(), 1, buf.size(), videoOutFile);
                        }
                        {
                            std::lock_guard<std::mutex> lk(pipeMutex);
                            freeFrames.push_back(std::move(buf));
                        }
                        pipeCv.notify_one();
                    }
                });

                auto enqueueFrame = [&](std::vector<uint8_t>& frameBuf) {
                    std::unique_lock<std::mutex> lk(pipeMutex);
                    pipeCv.wait(lk, [&]() { return readyFrames.size() < kMaxQueuedFrames; });
                    readyFrames.push_back(std::move(frameBuf));
                    if (!freeFrames.empty()) {
                        frameBuf = std::move(freeFrames.front());
                        freeFrames.pop_front();
                    } else {
                        frameBuf.clear();
                    }
                    lk.unlock();
                    pipeCv.notify_one();
                };

                std::vector<float> audioFloat(samplesPerFrame * 2u);
                std::vector<int16_t> audioPcm(samplesPerFrame * 2u);
                uint64_t totalAudioBytes = 0;
                uint64_t frameCount = 0;

                std::fprintf(stderr, "[SolEngine Export] Streaming %ux%u @ %ufps (%s)...\n",
                             width, height, exportFps, usingPipe ? "direct ffmpeg pipe" : "frames.raw");
                std::fflush(stderr);

                // Enqueue the warmup frame 0 if we already rendered it for pixel-format detection
                if (usingPipe && !rawFrame.empty()) {
                    enqueueFrame(rawFrame);
                    ctx.foley.mixSamples(audioFloat.data(), samplesPerFrame, 48000u);
                    for (size_t s = 0; s < audioFloat.size(); ++s) {
                        float v = std::clamp(audioFloat[s], -1.0f, 1.0f);
                        audioPcm[s] = static_cast<int16_t>(std::lrint(v * 32767.0f));
                    }
                    std::fwrite(audioPcm.data(), sizeof(int16_t), audioPcm.size(), fWav);
                    totalAudioBytes += audioPcm.size() * sizeof(int16_t);
                    ++frameCount;
                }

                while (!glfwWindowShouldClose(window) && !ctx.directorState.finished) {
                    ctx.updateAndRender(fixedDt);
                    if (ctx.renderer.readbackCapturedNative(rawFrame, isBgra)) {
                        enqueueFrame(rawFrame);
                    }
                    ctx.foley.mixSamples(audioFloat.data(), samplesPerFrame, 48000u);
                    for (size_t s = 0; s < audioFloat.size(); ++s) {
                        float v = std::clamp(audioFloat[s], -1.0f, 1.0f);
                        audioPcm[s] = static_cast<int16_t>(std::lrint(v * 32767.0f));
                    }
                    std::fwrite(audioPcm.data(), sizeof(int16_t), audioPcm.size(), fWav);
                    totalAudioBytes += audioPcm.size() * sizeof(int16_t);
                    ++frameCount;
                    if ((frameCount % 15) == 0) {
                        char buf[128];
                        std::snprintf(buf, sizeof(buf), "[SolEngine Export] Rendered %.2fs (%llu frames)",
                                      static_cast<double>(frameCount) / static_cast<double>(exportFps),
                                      static_cast<unsigned long long>(frameCount));
                        logMsg(buf);
                    }
                }

                // Drain and join async frame writer before closing ffmpeg pipe
                {
                    std::lock_guard<std::mutex> lk(pipeMutex);
                    writerDone = true;
                }
                pipeCv.notify_all();
                if (writerThread.joinable()) {
                    writerThread.join();
                }

                // Finalize WAV header sizes
                auto writeLe32 = [](FILE* fp, long offset, uint32_t val) {
                    uint8_t b[4]{
                        static_cast<uint8_t>(val & 0xFF),
                        static_cast<uint8_t>((val >> 8) & 0xFF),
                        static_cast<uint8_t>((val >> 16) & 0xFF),
                        static_cast<uint8_t>((val >> 24) & 0xFF)
                    };
                    std::fseek(fp, offset, SEEK_SET);
                    std::fwrite(b, 1, 4, fp);
                };
                uint32_t dataSz = static_cast<uint32_t>(std::min<uint64_t>(totalAudioBytes, 0xFFFFFF00ULL));
                writeLe32(fWav, 4, dataSz + 36u);
                writeLe32(fWav, 40, dataSz);
                std::fprintf(stderr, "[SolEngine Export] Finished %llu frames.\n",
                             static_cast<unsigned long long>(frameCount));
                std::fflush(stderr);
            }
            if (fPipe) {
#if defined(_WIN32)
                std::fclose(fPipe);
                if (hFfmpegProc) {
                    WaitForSingleObject(hFfmpegProc, INFINITE);
                    CloseHandle(hFfmpegProc);
                    hFfmpegProc = nullptr;
                }
#else
                pclose(fPipe);
#endif
            }
            if (fRaw) std::fclose(fRaw);
            if (fWav) std::fclose(fWav);
            if (fLog) std::fclose(fLog);
            ctx.renderer.disableOffscreenCapture();
        }
    } else {
        while (!glfwWindowShouldClose(window)) {
            if (glfwGetWindowAttrib(window, GLFW_ICONIFIED)) {
                glfwWaitEventsTimeout(0.1);
                continue;
            }
            // When unfocused and not running director/autoplay/async work, cap background polling to ~20 Hz
            // (glfwWaitEventsTimeout wakes immediately on focus/input events for zero latency)
            if (!glfwGetWindowAttrib(window, GLFW_FOCUSED) &&
                !ctx.directorState.active &&
                !ctx.asyncManager.isBusy.load(std::memory_order_relaxed) &&
                !ctx.autoPlayController.isActive()) {
                glfwWaitEventsTimeout(0.05);
            }
            ctx.updateAndRender();
        }
    }

    if (!ctx.recordMovesPath.empty() && !ctx.recordedBeats.empty()) {
        std::ofstream out(ctx.recordMovesPath);
        if (out.is_open()) {
            std::string gSlug = ctx.board.activeGameDef().id;
            if (gSlug.empty()) gSlug = "klondike_draw_1";
            out << "{\n"
                << "  \"game_slug\": \"" << gSlug << "\",\n"
                << "  \"game_name\": \"" << ctx.board.activeGameDef().name << "\",\n"
                << "  \"seed\": " << ctx.board.seed() << ",\n"
                << "  \"voice_id\": \"aSt3B90XH7ZfdtFvSTFg\",\n"
                << "  \"model_id\": \"eleven_multilingual_v2\",\n"
                << "  \"beats\": [\n";
            for (size_t i = 0; i < ctx.recordedBeats.size(); ++i) {
                const auto& rb = ctx.recordedBeats[i];
                out << "    {\n";
                if (rb.action == DirectorAction::DrawStock) {
                    out << "      \"action\": \"draw_stock\",\n";
                } else {
                    out << "      \"action\": \"move\",\n"
                        << "      \"from\": " << rb.fromPile << ",\n"
                        << "      \"card_index\": " << rb.cardIndex << ",\n"
                        << "      \"to\": " << rb.toPile << ",\n";
                }
                out << "      \"text\": \"TODO: " << rb.caption << "\",\n"
                    << "      \"pad_sec\": 0.4\n"
                    << "    },\n";
            }
            out << "    {\n"
                << "      \"action\": \"finish_game\",\n"
                << "      \"text\": \"From here, let's kick the clockwork into four-times speed to watch the rest of the deal play out!\",\n"
                << "      \"pad_sec\": 0.6\n"
                << "    },\n"
                << "    {\n"
                << "      \"action\": \"reset_camera\",\n"
                << "      \"text\": \"And there you have it! Now it's your turn at the table—enjoy a round of " << ctx.board.activeGameDef().name << "!\",\n"
                << "      \"pad_sec\": 3.0\n"
                << "    }\n"
                << "  ]\n}\n";
            std::cout << "[SolEngine Recorder] Saved " << ctx.recordedBeats.size()
                      << " guided move(s) to " << ctx.recordMovesPath << "\n";
        }
    }

    if (!directorOptions.skipSessionRestore) {
        if (!ctx.board.isVictory()) {
            SessionManager::instance().saveSession(ctx.board);
        } else {
            SessionManager::instance().clearSession();
        }
        SettingsManager::instance().syncFromGame(ctx.board, ctx.foley);
        SettingsManager::instance().save();
    }

    ctx.cancelOddsAnalysis();
    ctx.helpLiveDemo.stop();
    ctx.renderer.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    s_activeContext.reset();
    return 0;
#endif
}

bool loadFile(const std::string& filePath) {
    if (filePath.empty() || !s_activeContext) return false;
    if (AudioFoleyEngine::isTrackerMusicExtension(filePath)) {
        if (s_activeContext->foley.loadMusicFromFile(filePath)) {
            MusicTrackDef customDef;
            customDef.id = s_activeContext->foley.getActiveMusicId();
            customDef.name = s_activeContext->foley.getActiveMusicTitle();
            customDef.filePath = filePath;
            customDef.sourceLabel = "Custom";
            AudioFoleyEngine::registerMusicTrack(customDef);
            SettingsManager::instance().settings().musicId = customDef.id;
            std::cout << "[SolEngine Music] Loaded tracker module: " << customDef.name
                      << " (" << filePath << ")\n";
            return true;
        }
        return false;
    }
    s_activeContext->startAsyncFileDrop(filePath);
    return true;
}

} // namespace solengine

extern "C" {

#if defined(__EMSCRIPTEN__)
EMSCRIPTEN_KEEPALIVE
#endif
bool solengine_load_file_from_web(const char* virtualPath) {
    if (!virtualPath) return false;
    return solengine::loadFile(virtualPath);
}

#if defined(__EMSCRIPTEN__)
EMSCRIPTEN_KEEPALIVE
void solengine_register_remote_music(const char* id, const char* name, const char* remoteUrl, const char* sourceLabel) {
    if (!id || !*id || !remoteUrl || !*remoteUrl) return;
    solengine::MusicTrackDef def;
    def.id = id;
    def.name = (name && *name) ? name : id;
    def.remoteUrl = remoteUrl;
    def.sourceLabel = (sourceLabel && *sourceLabel) ? sourceLabel : "Web";
    solengine::AudioFoleyEngine::registerMusicTrack(def);
}

EMSCRIPTEN_KEEPALIVE
bool solengine_load_music_from_web(const char* trackId, const char* displayName, const char* virtualPath) {
    if (!virtualPath || !*virtualPath || !solengine::s_activeContext) return false;
    std::string id = (trackId && *trackId) ? trackId : "";
    if (!solengine::s_activeContext->foley.loadMusicFromFile(virtualPath, id)) {
        return false;
    }
    solengine::MusicTrackDef def;
    def.id = solengine::s_activeContext->foley.getActiveMusicId();
    def.name = (displayName && *displayName) ? displayName : solengine::s_activeContext->foley.getActiveMusicTitle();
    def.filePath = virtualPath;
    if (const auto* existing = solengine::AudioFoleyEngine::findMusicTrack(def.id)) {
        def.remoteUrl = existing->remoteUrl;
        def.sourceLabel = existing->sourceLabel.empty() ? "Web" : existing->sourceLabel;
    } else {
        def.sourceLabel = "Custom";
    }
    solengine::AudioFoleyEngine::registerMusicTrack(def);
    solengine::SettingsManager::instance().settings().musicId = def.id;
    return true;
}
#endif

#if defined(__EMSCRIPTEN__)
EMSCRIPTEN_KEEPALIVE
void solengine_set_search_query(const char* text) {
    if (!text || !solengine::s_activeContext) return;
    if (solengine::s_activeContext->gistImportDialog.isOpen()) {
        solengine::s_activeContext->gistImportDialog.setInputText(text);
    } else if (solengine::s_activeContext->commandPaletteDialog.isOpen()) {
        solengine::s_activeContext->commandPaletteDialog.setSearchQuery(text);
    } else {
        solengine::s_activeContext->gameBrowserDialog.setSearchQuery(text);
    }
}

EMSCRIPTEN_KEEPALIVE
void solengine_set_gist_input(const char* text) {
    if (!text || !solengine::s_activeContext) return;
    solengine::s_activeContext->gistImportDialog.setInputText(text);
}

EMSCRIPTEN_KEEPALIVE
void solengine_on_web_gist_result(bool ok, const char* errorMsg, const char* sourceLabel, const char* pathsNewlineSep) {
    if (!solengine::s_activeContext) return;
    auto& ctx = *solengine::s_activeContext;
    if (!ok) {
        std::string err = (errorMsg && *errorMsg) ? errorMsg : "Failed to fetch Gist.";
        ctx.gistImportDialog.setError(err);
        ctx.scriptToastText = err;
        ctx.scriptToastDuration = 5.0f;
        ctx.scriptToastRemaining = 5.0f;
        return;
    }
    std::vector<std::string> paths;
    if (pathsNewlineSep && *pathsNewlineSep) {
        std::istringstream iss(pathsNewlineSep);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty()) paths.push_back(line);
        }
    }
    if (paths.empty()) {
        ctx.gistImportDialog.setError("No .eats files downloaded from Gist.");
        return;
    }
    std::string label = (sourceLabel && *sourceLabel) ? sourceLabel : "Gist";
    ctx.startAsyncFileBatch(paths, label, ctx.asyncManager.gistSubmittedInput);
}

EMSCRIPTEN_KEEPALIVE
bool solengine_apply_web_launch_params(const char* jsonStr) {
    if (!jsonStr || !*jsonStr || !solengine::s_activeContext) return false;
    auto& ctx = *solengine::s_activeContext;
    solengine::json::Value root = solengine::json::parse(jsonStr);
    if (!root.isObject()) return false;

    solengine::InteractiveContext::LaunchOverrides ov{};
    if (root["preset"].isString())      ov.preset = root["preset"].asString();
    if (root["deck"].isString())        ov.deck = root["deck"].asString();
    if (root["back"].isString())        ov.cardBack = root["back"].asString();
    if (root["theme"].isString())       ov.theme = root["theme"].asString();
    if (root["ambience"].isString())    ov.ambience = root["ambience"].asString();
    if (root["sound"].isString())       ov.sound = root["sound"].asString();
    if (root["postfx"].isString())      ov.postfx = root["postfx"].asString();
    if (root["music"].isString())       ov.music = root["music"].asString();
    if (root["game"].isString())        ov.game = root["game"].asString();
    if (root["seed"].isNumber())        ov.seed = root["seed"].asUInt(0u);
    if (root["gist"].isString())        ov.gistId = root["gist"].asString();
    if (root["sourceLabel"].isString()) ov.sourceLabel = root["sourceLabel"].asString();
    if (root["files"].isArray()) {
        for (const auto& item : root["files"].asArray()) {
            if (item.isString() && !item.asString().empty()) {
                ov.stagedFilePaths.push_back(item.asString());
            }
        }
    }
    if (root["settings"].isObject()) {
        for (const auto& [k, v] : root["settings"].asObject()) {
            if (v.isBool()) {
                solengine::SettingRegistry::instance().applySetting(k, solengine::SettingValue(v.asBool()), false);
            } else if (v.isNumber()) {
                solengine::SettingRegistry::instance().applySetting(k, solengine::SettingValue(v.asDouble()), false);
            } else if (v.isString()) {
                solengine::SettingRegistry::instance().applySettingFromString(k, v.asString(), false);
            }
        }
    }
    return ctx.applyLaunchOverrides(ov);
}

EMSCRIPTEN_KEEPALIVE
bool solengine_load_game_from_web(const char* gameSlug, uint32_t seed) {
    if (!gameSlug || !*gameSlug || !solengine::s_activeContext) return false;
    auto& ctx = *solengine::s_activeContext;
    auto& reg = solengine::GameRegistry::instance();
    reg.scanDirectory("/games");
    const solengine::SolitaireGameDef* gdef = reg.findById(gameSlug);
    if (!gdef) gdef = reg.findByName(gameSlug);
    solengine::SolitaireGameDef loadedDef;
    if (!gdef) {
        std::string path = std::string("/games/") + gameSlug + ".eats";
        if (reg.loadGameFile(path, loadedDef)) {
            gdef = &loadedDef;
        }
    }
    if (!gdef) return false;
    uint32_t effSeed = (seed > 0) ? seed : (gdef->demoSeed > 0 ? gdef->demoSeed : ctx.board.seed());
    ctx.autoPlayController.stop();
    ctx.board.newDeal(effSeed, *gdef);
    ctx.board.computeLayout(static_cast<float>(ctx.width), static_cast<float>(ctx.height));
    return true;
}

EMSCRIPTEN_KEEPALIVE
void solengine_on_web_resize(int cssW, int cssH, double dpr) {
    if (cssW > 0 && cssH > 0) {
        solengine::s_webPendingCssW = static_cast<uint32_t>(cssW);
        solengine::s_webPendingCssH = static_cast<uint32_t>(cssH);
        solengine::s_webPendingDpr = (dpr > 0.0) ? static_cast<float>(dpr) : 1.0f;
        solengine::s_webResizePending = true;
    }
}

EMSCRIPTEN_KEEPALIVE
void solengine_on_web_safe_area(double top, double right, double bottom, double left) {
    solengine::s_webPendingSafeTop = std::max(0.0f, static_cast<float>(top));
    solengine::s_webPendingSafeRight = std::max(0.0f, static_cast<float>(right));
    solengine::s_webPendingSafeBottom = std::max(0.0f, static_cast<float>(bottom));
    solengine::s_webPendingSafeLeft = std::max(0.0f, static_cast<float>(left));
    solengine::s_webSafeAreaPending = true;
}
#else
void solengine_set_search_query(const char* text) {
    if (!text || !solengine::s_activeContext) return;
    if (solengine::s_activeContext->commandPaletteDialog.isOpen()) {
        solengine::s_activeContext->commandPaletteDialog.setSearchQuery(text);
    } else {
        solengine::s_activeContext->gameBrowserDialog.setSearchQuery(text);
    }
}
#endif

#if defined(__EMSCRIPTEN__)
EMSCRIPTEN_KEEPALIVE
#endif
const char* solengine_get_setting(const char* key) {
    static thread_local std::string sBuf;
    sBuf.clear();
    if (!key || !*key) return sBuf.c_str();
    auto val = solengine::SettingRegistry::instance().get(key);
    if (!val) return sBuf.c_str();
    sBuf = val->asString();
    return sBuf.c_str();
}

#if defined(__EMSCRIPTEN__)
EMSCRIPTEN_KEEPALIVE
#endif
bool solengine_set_setting(const char* key, const char* value) {
    if (!key || !*key || !value) return false;
    return solengine::SettingRegistry::instance().applySettingFromString(key, value, true);
}

#if defined(__EMSCRIPTEN__)
EMSCRIPTEN_KEEPALIVE
#endif
const char* solengine_list_settings_json() {
    static thread_local std::string sBuf;
    sBuf = solengine::SettingRegistry::instance().toJsonList();
    return sBuf.c_str();
}

} // extern "C"
