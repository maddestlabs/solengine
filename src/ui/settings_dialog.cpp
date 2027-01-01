#include "solengine/ui/settings_dialog.hpp"
#include "solengine/i18n.hpp"
#include "solengine/deterministic_rng.hpp"
#include "solengine/ui/vector_icon_renderer.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "solengine/table_renderer.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/card_back.hpp"
#include "solengine/procedural_background.hpp"
#include "solengine/postfx_system.hpp"
#include "solengine/victory_anim_registry.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"
#include <random>
#include <chrono>
#include <algorithm>
#include <iostream>

namespace solengine {

namespace {
struct UiBox {
    float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
    [[nodiscard]] bool contains(float px, float py) const noexcept {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }
};

struct DeckShowcaseLayout {
    UiBox deckCard;
    UiBox deckPrev;
    UiBox deckNext;
    UiBox backCard;
    UiBox backPrev;
    UiBox backNext;
    float nameY{0.0f};
    float nextCurY{0.0f};
};

DeckShowcaseLayout computeDeckShowcaseLayout(float contentX, float contentW, float topY) noexcept {
    DeckShowcaseLayout out;
    const float usableW = std::max(220.0f, contentW - 32.0f);
    const float cardW = std::clamp(usableW * 0.21f, 68.0f, 94.0f);
    const float cardH = std::round(cardW * 1.40f);
    const float arrowW = std::clamp(cardW * 0.30f, 22.0f, 26.0f);
    const float arrowH = std::clamp(cardH * 0.36f, 34.0f, 44.0f);
    const float arrowOverlap = 6.0f; // slightly overlaid on the outer card edges
    const float unitSpan = cardW + 2.0f * (arrowW - arrowOverlap);
    const float gapBetween = std::clamp(usableW - unitSpan * 2.0f, 26.0f, 64.0f);
    const float totalW = unitSpan * 2.0f + gapBetween;
    const float startX = contentX + (contentW - totalW) * 0.5f;
    const float cardY = topY + 6.0f;
    const float arrowY = cardY + (cardH - arrowH) * 0.5f;

    const float deckCardX = startX + (arrowW - arrowOverlap);
    out.deckCard = { deckCardX, cardY, cardW, cardH };
    out.deckPrev = { deckCardX - arrowW + arrowOverlap, arrowY, arrowW, arrowH };
    out.deckNext = { deckCardX + cardW - arrowOverlap, arrowY, arrowW, arrowH };

    const float backUnitX = startX + unitSpan + gapBetween;
    const float backCardX = backUnitX + (arrowW - arrowOverlap);
    out.backCard = { backCardX, cardY, cardW, cardH };
    out.backPrev = { backCardX - arrowW + arrowOverlap, arrowY, arrowW, arrowH };
    out.backNext = { backCardX + cardW - arrowOverlap, arrowY, arrowW, arrowH };

    out.nameY = cardY + cardH + 8.0f;
    out.nextCurY = out.nameY + 22.0f;
    return out;
}

const char* cornerStyleCleanName(CardCornerStyle style) noexcept {
    switch (style) {
        case CardCornerStyle::Auto:    return "AUTO (24px)";
        case CardCornerStyle::Sharp:   return "SHARP (0px)";
        case CardCornerStyle::Vintage: return "VINTAGE (8px)";
        case CardCornerStyle::Round:   return "ROUND (24px)";
        default: return "AUTO (24px)";
    }
}
} // namespace

SettingsDialog::SettingsDialog() = default;

void SettingsDialog::randomizeSeed() {
    const uint32_t seed = generateRandomSeed();
    tempSettings_.lastSeed = seed;
    seedText_ = std::to_string(seed);
}

void SettingsDialog::open(const std::string& activeGameId, const std::string& activeGameName) {
    isOpen_ = true;
    livePreviewDirty_ = false;
    contentScroller_.reset(0.0f);
    draggingThemeScrollbar_ = false;
    optionPicker_.close();
    presetManager_.close();
    pendingOptionApply_ = nullptr;
    activeGameId_ = activeGameId;
    activeGameName_ = activeGameName;
    if (activeGameId_.empty()) {
        const auto& saved = SettingsManager::instance().settings();
        const SolitaireGameDef* def = !saved.lastGameId.empty()
            ? GameRegistry::instance().findById(saved.lastGameId)
            : nullptr;
        if (!def) {
            def = GameRegistry::instance().findByVariant(saved.variant);
        }
        if (def) {
            activeGameId_ = def->id;
            if (activeGameName_.empty()) activeGameName_ = def->name;
        }
    } else if (activeGameName_.empty()) {
        if (const auto* def = GameRegistry::instance().findById(activeGameId_)) {
            activeGameName_ = def->name;
        }
    }
    perGameScope_ = !activeGameId_.empty() && SettingsManager::instance().hasGameProfile(activeGameId_);
    selectedPresetId_ = perGameScope_
        ? SettingsManager::instance().activePresetForGame(activeGameId_)
        : SettingsManager::instance().settings().defaultPresetId;
    tempSettings_ = SettingsManager::instance().resolveForGame(activeGameId_);
    seedText_ = std::to_string(tempSettings_.lastSeed);
    editingSeed_ = false;
    auto& cache = CardTextureCache::instance();
    cache.setPreviewCardStyle(tempSettings_.cardStyleId, tempSettings_.cardStyleOption);
    const auto& decks = cache.availableDecks();
    size_t dIdx = cache.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
    if (const auto* def = cache.getDeckDef(dIdx)) {
        cache.updatePreviewCardByDef(*def, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
    } else if (!decks.empty()) {
        cache.updatePreviewCardByDef(decks[0], tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
    } else {
        cache.updatePreviewCard(tempSettings_.deckTheme, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
    }
}

void SettingsDialog::syncFromSavedSettings() {
    livePreviewDirty_ = false;
    selectedPresetId_ = perGameScope_
        ? SettingsManager::instance().activePresetForGame(activeGameId_)
        : SettingsManager::instance().settings().defaultPresetId;
    if (perGameScope_) {
        tempSettings_ = SettingsManager::instance().resolveForGame(activeGameId_);
    } else {
        tempSettings_ = SettingsManager::instance().settings();
        if (!selectedPresetId_.empty()) {
            if (const auto* p = SettingsManager::instance().findPreset(selectedPresetId_)) {
                SettingsManager::applyProfileToSettings(p->profile, tempSettings_);
            }
        }
    }
    seedText_ = std::to_string(tempSettings_.lastSeed);
    auto& cache = CardTextureCache::instance();
    cache.setPreviewCardStyle(tempSettings_.cardStyleId, tempSettings_.cardStyleOption);
    const auto& decks = cache.availableDecks();
    size_t dIdx = cache.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
    if (const auto* def = cache.getDeckDef(dIdx)) {
        tempSettings_.deckTheme = def->legacyId;
        cache.updatePreviewCardByDef(*def, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
    } else if (!decks.empty()) {
        cache.updatePreviewCardByDef(decks[0], tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
    } else {
        cache.updatePreviewCard(tempSettings_.deckTheme, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
    }
}

void SettingsDialog::close() {
    isOpen_ = false;
    livePreviewDirty_ = false;
    contentScroller_.cancelDrag();
    draggingThemeScrollbar_ = false;
    optionPicker_.close();
    presetManager_.close();
    pendingOptionApply_ = nullptr;
    editingSeed_ = false;
    draggingVolume_ = false;
    draggingAmbienceVolume_ = false;
    draggingMusicVolume_ = false;
    draggingAmbLayerIdx_ = -1;
    draggingDeviation_ = false;
    draggingPostFxIntensity_ = false;
    peekingPostFx_ = false;
    draggingDarkness_ = false;
    draggingLightStrength_ = false;
    draggingLightPad_ = false;
    draggingLightHeight_ = false;
    draggingGoboPad_ = false;
    draggingGoboScale_ = false;
    draggingGoboRotation_ = false;
    draggingGoboSoftness_ = false;
    draggingOverlayPad_ = false;
    draggingOverlayOpacity_ = false;
    draggingOverlayScale_ = false;
    draggingOverlayRotation_ = false;
    draggingOverlaySurfaceBlend_ = false;
    draggingOverlayBlur_ = false;
    draggingDustMotes_ = false;
    draggingRainIntensity_ = false;
    draggingSnowIntensity_ = false;
    draggingLightWaver_ = false;
    draggingLightWaverSpeed_ = false;
    draggingLightFlicker_ = false;
    draggingCloudOpacity_ = false;
    draggingDragTrailSpeed_ = false;
}

bool SettingsDialog::isSceneLiveDragging() const noexcept {
    return currentTab_ == 2 && (
        draggingLightPad_ || draggingLightHeight_ || draggingLightStrength_ ||
        draggingLightFlicker_ || draggingLightWaver_ || draggingLightWaverSpeed_ ||
        draggingGoboPad_ || draggingGoboScale_ || draggingGoboRotation_ ||
        draggingGoboSoftness_ || draggingOverlayPad_ || draggingOverlayOpacity_ ||
        draggingOverlayScale_ || draggingOverlayRotation_ || draggingOverlaySurfaceBlend_ || draggingOverlayBlur_ || draggingDarkness_ || draggingCloudOpacity_ ||
        draggingDustMotes_ || draggingRainIntensity_ || draggingSnowIntensity_
    );
}

void SettingsDialog::update(float dt) noexcept {
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);
    if (isOpen_) {
        openAnim_ = std::min(1.0f, openAnim_ + clampedDt / 0.16f);
    } else {
        openAnim_ = std::max(0.0f, openAnim_ - clampedDt / 0.12f);
        return;
    }
    contentScroller_.update(clampedDt);
    if (optionPicker_.isOpen()) {
        optionPicker_.update(clampedDt);
    }
    if (presetManager_.isOpen()) {
        presetManager_.update(clampedDt);
    }
}

std::string SettingsDialog::suggestedNewPresetName(bool& outIsFork) const {
    const auto& presets = SettingsManager::instance().presets();
    const auto* curPreset = SettingsManager::instance().findPreset(selectedPresetId_);
    outIsFork = (curPreset && curPreset->isBuiltin);
    if (outIsFork) {
        return (perGameScope_ && !activeGameName_.empty())
            ? (activeGameName_ + " (" + curPreset->name + ")")
            : (curPreset->name + " Fork");
    }
    return (perGameScope_ && !activeGameName_.empty())
        ? (activeGameName_ + " Preset")
        : ("Custom Preset " + std::to_string(presets.size() + 1));
}

void SettingsDialog::handlePresetManagerAction(SolitaireBoard& board, AudioFoleyEngine& foley) {
    PresetManagerDialog::PendingAction act;
    if (!presetManager_.takeAction(act)) return;

    auto& mgr = SettingsManager::instance();
    if (act.type == PresetManagerDialog::ActionType::SelectPreset) {
        if (act.presetId.empty()) {
            selectedPresetId_.clear();
        } else if (const auto* chosen = mgr.findPreset(act.presetId)) {
            if (onApplyPreset) {
                onApplyPreset(chosen->id, perGameScope_, activeGameId_);
            } else {
                selectedPresetId_ = chosen->id;
                SettingsManager::applyProfileToSettings(chosen->profile, tempSettings_);
                applyLivePreview(board, foley, tempSettings_);
            }
        }
    } else if (act.type == PresetManagerDialog::ActionType::CreatePreset) {
        std::string newId;
        mgr.saveUserPreset(act.text, SettingsManager::extractSceneProfile(tempSettings_), newId);
        mgr.save();
        selectedPresetId_ = newId;
        presetManager_.setActivePresetId(newId);
    } else if (act.type == PresetManagerDialog::ActionType::DeletedActive) {
        selectedPresetId_.clear();
        presetManager_.setActivePresetId("");
    }

    bool isFork = false;
    const std::string defName = suggestedNewPresetName(isFork);
    presetManager_.setCreateDefaults(defName, isFork);
}

void SettingsDialog::applyLivePreview(SolitaireBoard& board, AudioFoleyEngine& foley, const AppSettings& s, bool updatePreviewCard) {
    if (updatePreviewCard) {
        livePreviewDirty_ = true;
    }
    board.setCardDeviation(s.cardDeviation);
    foley.setFoleyVolume(s.foleyVolume);
    foley.setMuted(s.muted);
    foley.setSoundPackId(s.soundPackId);
    foley.setAmbienceVolume(s.ambienceVolume);
    foley.setAmbience(s.ambienceId);
    foley.setMusicVolume(s.musicVolume);
    foley.setMusicPlayMode(s.musicPlayMode);
    foley.setMusicPlaylist(s.musicPlaylist);
    foley.setMusic(s.musicId);
    if (auto it = s.ambienceLayerLevels.find(s.ambienceId); it != s.ambienceLayerLevels.end()) {
        foley.applyAmbienceLayerOverrides(it->second);
    } else {
        foley.resetAmbienceLayerGains();
    }
    foley.applySoundOverrides(s.soundOverrides);

    auto& cache = CardTextureCache::instance();
    cache.setCornerStyle(s.cardCorners);
    cache.setLowPolySeed(s.lowPolySeed);
    cache.setPreviewCardStyle(s.cardStyleId, s.cardStyleOption);
    if (updatePreviewCard) {
        const auto& decks = cache.availableDecks();
        size_t dIdx = cache.findDeckIndex(s.deckSlug, s.deckTheme);
        if (const auto* dDef = cache.getDeckDef(dIdx)) {
            if (&s == &tempSettings_) {
                tempSettings_.deckTheme = dDef->legacyId;
            }
            cache.updatePreviewCardByDef(*dDef, s.cardWear, s.cardStock, s.cardColorMode);
        } else if (!decks.empty()) {
            cache.updatePreviewCardByDef(decks[0], s.cardWear, s.cardStock, s.cardColorMode);
        } else {
            cache.updatePreviewCard(s.deckTheme, s.cardWear, s.cardStock, s.cardColorMode);
        }
    }
    cache.setCustomCardBackConfig(s.customCardBack);
    cache.setAnimateCardBacks(s.animateCardBacks);
    cache.setAnimateCardStyles(s.animateCardStyles);
    cache.setActiveCardBack(s.cardBackId);

    auto& bg = ProceduralBackgroundSystem::instance();
    const size_t targetIdx = bg.findThemeIndex(s.tableThemeSlug, s.tableTheme);
    const TableThemeDef* targetDef = bg.getThemeDef(targetIdx);
    const std::string resolvedSlug = targetDef ? targetDef->id : s.tableThemeSlug;
    const size_t curIdx = bg.findThemeIndex(board.tableThemeSlug(), board.tableTheme());
    const TableThemeDef* curDef = bg.getThemeDef(curIdx);
    const std::string curSlug = curDef ? curDef->id : board.tableThemeSlug();

    std::string resolvedOpt;
    if (targetDef && !targetDef->options.empty()) {
        resolvedOpt = targetDef->options[0].id;
        for (const auto& o : targetDef->options) {
            if (o.id == s.tableThemeOption) { resolvedOpt = o.id; break; }
        }
    }

    const bool themeChanged = (curSlug != resolvedSlug);
    const bool tintChanged = (bg.tableTint() != s.tableTint);
    const bool optionChanged = (targetDef && !targetDef->options.empty() && bg.themeOption() != resolvedOpt);

    if (tintChanged) {
        bg.setTableTint(s.tableTint);
        bg.invalidateCache();
    }
    if (optionChanged) {
        board.setTableThemeOption(resolvedOpt);
        bg.setThemeOption(resolvedOpt);
        bg.invalidateCache();
    }
    if (themeChanged) {
        board.setTableTheme(targetDef && targetDef->legacyId != TableThemeId::Count ? targetDef->legacyId : s.tableTheme);
        board.setTableThemeSlug(resolvedSlug);
        bg.clearCustomEatsTheme();
        bg.invalidateCache();
    }

    if (onPreviewDeck) {
        onPreviewDeck(s);
    }
}

void SettingsDialog::revertLiveState(SolitaireBoard& board, AudioFoleyEngine& foley) {
    if (!livePreviewDirty_) {
        return;
    }
    livePreviewDirty_ = false;
    const AppSettings s = SettingsManager::instance().resolveForGame(activeGameId_);
    I18n::instance().setLocale(SettingsManager::instance().settings().language);
    applyLivePreview(board, foley, s, /*updatePreviewCard=*/false);
}

void SettingsDialog::openOptionPicker(
    std::string title,
    std::vector<OptionListItem> items,
    int selectedIndex,
    std::function<void(int, SolitaireBoard&, AudioFoleyEngine&)> onApply
) {
    contentScroller_.cancelDrag();
    draggingThemeScrollbar_ = false;
    pendingMultiOptionApply_ = nullptr;
    pendingOptionApply_ = std::move(onApply);
    optionPicker_.open(std::move(title), std::move(items), selectedIndex);
}

void SettingsDialog::openMultiOptionPicker(
    std::string title,
    std::vector<OptionListItem> items,
    std::vector<bool> checked,
    int activeHighlightIndex,
    std::function<void(const std::vector<bool>&, SolitaireBoard&, AudioFoleyEngine&)> onApply
) {
    contentScroller_.cancelDrag();
    draggingThemeScrollbar_ = false;
    pendingOptionApply_ = nullptr;
    pendingMultiOptionApply_ = std::move(onApply);
    optionPicker_.openMultiSelect(std::move(title), std::move(items), std::move(checked), activeHighlightIndex);
}

void SettingsDialog::render(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float mouseX,
    float mouseY,
    const ThemePalette& pal,
    float timeSec
) {
    if (!isOpen_ && openAnim_ <= 0.001f) return;

    const float rawMouseX = mouseX;
    const float rawMouseY = mouseY;
    if (!isOpen_ || optionPicker_.isOpen() || presetManager_.isOpen()) {
        // Prevent hover states from bleeding through during close transition or behind nested modal overlays
        mouseX = -1000.0f;
        mouseY = -1000.0f;
    }

    const bool isClockwork = (tempSettings_.guiTheme == GuiThemeStyle::ClockworkEngine);
    const auto& cpal = clockwork_ui::palette();

    auto drawLightXyPad = [&](float px, float py, float pw, float ph, bool hov, bool activeDrag) {
        const float padIn = 6.0f;
        const float innerX = px + padIn;
        const float innerY = py + padIn;
        const float innerW = std::max(1.0f, pw - padIn * 2.0f);
        const float innerH = std::max(1.0f, ph - padIn * 2.0f);

        if (isClockwork) {
            r.drawRoundedRect(px, py, pw, ph, 5.0f, 0.07f, 0.08f, 0.09f, activeDrag ? 0.88f : 0.96f, 4);
            r.drawRoundedRectOutline(px, py, pw, ph, 5.0f,
                activeDrag ? cpal.furnaceCoreR : (hov ? cpal.brassBrightR : cpal.brassMidR),
                activeDrag ? cpal.furnaceCoreG : (hov ? cpal.brassBrightG : cpal.brassMidG),
                activeDrag ? cpal.furnaceCoreB : (hov ? cpal.brassBrightB : cpal.brassMidB),
                activeDrag ? 0.95f : 0.80f, activeDrag ? 1.6f : 1.2f, 4);
        } else {
            r.drawRoundedRect(px, py, pw, ph, 5.0f, 0.08f, 0.07f, 0.06f, activeDrag ? 0.88f : 0.96f, 4);
            r.drawRoundedRectOutline(px, py, pw, ph, 5.0f,
                activeDrag ? pal.accentR : pal.trimR,
                activeDrag ? pal.accentG : pal.trimG,
                activeDrag ? pal.accentB : pal.trimB,
                activeDrag ? 0.95f : 0.75f, activeDrag ? 1.6f : 1.2f, 4);
        }

        // Miniature tabletop rectangle representing [0,1]x[0,1] inside [-0.40,1.40]x[-0.40,1.40]
        const float tU0 = (0.0f - (-0.40f)) / 1.80f;
        const float tU1 = (1.0f - (-0.40f)) / 1.80f;
        const float tblX = innerX + tU0 * innerW;
        const float tblY = innerY + tU0 * innerH;
        const float tblW = (tU1 - tU0) * innerW;
        const float tblH = (tU1 - tU0) * innerH;
        r.drawRoundedRect(tblX, tblY, tblW, tblH, 3.0f, 0.14f, 0.24f, 0.18f, 0.45f, 3);
        r.drawRoundedRectOutline(tblX, tblY, tblW, tblH, 3.0f, 0.48f, 0.65f, 0.54f, 0.48f, 1.0f, 3);
        const float cx = tblX + tblW * 0.5f;
        const float cy = tblY + tblH * 0.5f;
        r.drawLine(cx - 5.0f, cy, cx + 5.0f, cy, 0.65f, 0.72f, 0.68f, 0.35f, 1.0f);
        r.drawLine(cx, cy - 5.0f, cx, cy + 5.0f, 0.65f, 0.72f, 0.68f, 0.35f, 1.0f);

        // Faint preset anchor dots
        const LightAngle kPresets[4] = { LightAngle::Overhead, LightAngle::TopLeft, LightAngle::TopRight, LightAngle::LowLeft };
        for (int i = 0; i < 4; ++i) {
            float rx = 0.5f, ry = 0.28f, rz = 550.0f;
            DynamicLightController::getPresetPosition(kPresets[i], rx, ry, rz);
            float du = std::clamp((rx + 0.40f) / 1.80f, 0.0f, 1.0f);
            float dv = std::clamp((ry + 0.40f) / 1.80f, 0.0f, 1.0f);
            r.drawCircle(innerX + du * innerW, innerY + dv * innerH, 2.2f, 0.78f, 0.72f, 0.56f, 0.38f, 10);
        }

        // Active light puck + ray guide to table center
        const float pu = std::clamp((tempSettings_.lightPosX + 0.40f) / 1.80f, 0.0f, 1.0f);
        const float pv = std::clamp((tempSettings_.lightPosY + 0.40f) / 1.80f, 0.0f, 1.0f);
        const float puckX = innerX + pu * innerW;
        const float puckY = innerY + pv * innerH;
        r.drawLine(puckX, puckY, cx, cy, 1.0f, 0.88f, 0.56f, 0.32f, 1.0f);
        r.drawCircle(puckX, puckY, 9.0f, 1.0f, 0.84f, 0.45f, 0.22f, 16);
        r.drawCircle(puckX, puckY, 5.0f, 1.0f, 0.90f, 0.62f, 0.95f, 16);
        r.drawCircleOutline(puckX, puckY, 5.5f, 1.0f, 0.98f, 0.88f, 0.95f, 1.1f, 16);

        // Corner labels + Reset badge
        eatsbits::ui::glyph::drawVectorText(r, "LIGHT XY", px + 5.0f, py + 4.0f, 8.0f, 0.86f, 0.82f, 0.72f, 0.85f);
        if (!activeDrag) {
            const float rx0 = px + pw - 30.0f;
            const float ry0 = py + 3.0f;
            const bool rHov = (mouseX >= rx0 && mouseX <= rx0 + 27.0f && mouseY >= ry0 && mouseY <= ry0 + 13.0f);
            r.drawRoundedRect(rx0, ry0, 27.0f, 13.0f, 3.0f, rHov ? 0.32f : 0.18f, rHov ? 0.26f : 0.16f, rHov ? 0.18f : 0.14f, 0.85f, 3);
            eatsbits::ui::glyph::drawVectorText(r, "RST", rx0 + 5.0f, ry0 + 2.5f, 7.5f, 0.95f, 0.90f, 0.76f, 0.92f);
        }
    };

    auto drawGoboXyPad = [&](float px, float py, float pw, float ph, bool hov, bool activeDrag) {
        const float padIn = 6.0f;
        const float innerX = px + padIn;
        const float innerY = py + padIn;
        const float innerW = std::max(1.0f, pw - padIn * 2.0f);
        const float innerH = std::max(1.0f, ph - padIn * 2.0f);

        if (isClockwork) {
            r.drawRoundedRect(px, py, pw, ph, 5.0f, 0.07f, 0.08f, 0.09f, activeDrag ? 0.88f : 0.96f, 4);
            r.drawRoundedRectOutline(px, py, pw, ph, 5.0f,
                activeDrag ? cpal.furnaceCoreR : (hov ? cpal.brassBrightR : cpal.brassMidR),
                activeDrag ? cpal.furnaceCoreG : (hov ? cpal.brassBrightG : cpal.brassMidG),
                activeDrag ? cpal.furnaceCoreB : (hov ? cpal.brassBrightB : cpal.brassMidB),
                activeDrag ? 0.95f : 0.80f, activeDrag ? 1.6f : 1.2f, 4);
        } else {
            r.drawRoundedRect(px, py, pw, ph, 5.0f, 0.08f, 0.07f, 0.06f, activeDrag ? 0.88f : 0.96f, 4);
            r.drawRoundedRectOutline(px, py, pw, ph, 5.0f,
                activeDrag ? pal.accentR : pal.trimR,
                activeDrag ? pal.accentG : pal.trimG,
                activeDrag ? pal.accentB : pal.trimB,
                activeDrag ? 0.95f : 0.75f, activeDrag ? 1.6f : 1.2f, 4);
        }

        // Crosshair axes at (0, 0)
        const float cx = innerX + innerW * 0.5f;
        const float cy = innerY + innerH * 0.5f;
        r.drawLine(innerX + 2.0f, cy, innerX + innerW - 2.0f, cy, 0.60f, 0.65f, 0.72f, 0.28f, 1.0f);
        r.drawLine(cx, innerY + 2.0f, cx, innerY + innerH - 2.0f, 0.60f, 0.65f, 0.72f, 0.28f, 1.0f);

        // Active shadow offset puck + rotation orientation tick
        const float pu = std::clamp((tempSettings_.goboOffsetX + 0.75f) / 1.50f, 0.0f, 1.0f);
        const float pv = std::clamp((tempSettings_.goboOffsetY + 0.75f) / 1.50f, 0.0f, 1.0f);
        const float puckX = innerX + pu * innerW;
        const float puckY = innerY + pv * innerH;
        const float rotRad = tempSettings_.goboRotation * (3.14159265f / 180.0f);
        const float dirX = std::cos(rotRad) * 11.0f;
        const float dirY = std::sin(rotRad) * 11.0f;
        r.drawLine(puckX - dirX, puckY - dirY, puckX + dirX, puckY + dirY, 0.78f, 0.86f, 0.96f, 0.55f, 1.4f);
        r.drawCircle(puckX, puckY, 8.0f, 0.62f, 0.76f, 0.95f, 0.22f, 16);
        r.drawCircle(puckX, puckY, 4.8f, 0.78f, 0.88f, 1.0f, 0.95f, 16);
        r.drawCircleOutline(puckX, puckY, 5.2f, 0.95f, 0.98f, 1.0f, 0.95f, 1.1f, 16);

        eatsbits::ui::glyph::drawVectorText(r, "SHADOW XY", px + 5.0f, py + 4.0f, 8.0f, 0.82f, 0.86f, 0.92f, 0.85f);
        if (!activeDrag) {
            const float rx0 = px + pw - 30.0f;
            const float ry0 = py + 3.0f;
            const bool rHov = (mouseX >= rx0 && mouseX <= rx0 + 27.0f && mouseY >= ry0 && mouseY <= ry0 + 13.0f);
            r.drawRoundedRect(rx0, ry0, 27.0f, 13.0f, 3.0f, rHov ? 0.32f : 0.18f, rHov ? 0.26f : 0.16f, rHov ? 0.18f : 0.14f, 0.85f, 3);
            eatsbits::ui::glyph::drawVectorText(r, "RST", rx0 + 5.0f, ry0 + 2.5f, 7.5f, 0.95f, 0.90f, 0.76f, 0.92f);
        }
    };

    auto drawOverlayXyPad = [&](float px, float py, float pw, float ph, bool hov, bool activeDrag) {
        const float padIn = 6.0f;
        const float innerX = px + padIn;
        const float innerY = py + padIn;
        const float innerW = std::max(1.0f, pw - padIn * 2.0f);
        const float innerH = std::max(1.0f, ph - padIn * 2.0f);

        if (isClockwork) {
            r.drawRoundedRect(px, py, pw, ph, 5.0f, 0.07f, 0.08f, 0.09f, activeDrag ? 0.88f : 0.96f, 4);
            r.drawRoundedRectOutline(px, py, pw, ph, 5.0f,
                activeDrag ? cpal.furnaceCoreR : (hov ? cpal.brassBrightR : cpal.brassMidR),
                activeDrag ? cpal.furnaceCoreG : (hov ? cpal.brassBrightG : cpal.brassMidG),
                activeDrag ? cpal.furnaceCoreB : (hov ? cpal.brassBrightB : cpal.brassMidB),
                activeDrag ? 0.95f : 0.80f, activeDrag ? 1.6f : 1.2f, 4);
        } else {
            r.drawRoundedRect(px, py, pw, ph, 5.0f, 0.08f, 0.07f, 0.06f, activeDrag ? 0.88f : 0.96f, 4);
            r.drawRoundedRectOutline(px, py, pw, ph, 5.0f,
                activeDrag ? pal.accentR : pal.trimR,
                activeDrag ? pal.accentG : pal.trimG,
                activeDrag ? pal.accentB : pal.trimB,
                activeDrag ? 0.95f : 0.75f, activeDrag ? 1.6f : 1.2f, 4);
        }

        const float cx = innerX + innerW * 0.5f;
        const float cy = innerY + innerH * 0.5f;
        r.drawLine(innerX + 2.0f, cy, innerX + innerW - 2.0f, cy, 0.78f, 0.66f, 0.42f, 0.28f, 1.0f);
        r.drawLine(cx, innerY + 2.0f, cx, innerY + innerH - 2.0f, 0.78f, 0.66f, 0.42f, 0.28f, 1.0f);

        const float pu = std::clamp((tempSettings_.tableOverlayOffsetX + 0.75f) / 1.50f, 0.0f, 1.0f);
        const float pv = std::clamp((tempSettings_.tableOverlayOffsetY + 0.75f) / 1.50f, 0.0f, 1.0f);
        const float puckX = innerX + pu * innerW;
        const float puckY = innerY + pv * innerH;
        const float rotRad = tempSettings_.tableOverlayRotation * (3.14159265f / 180.0f);
        const float dirX = std::cos(rotRad) * 11.0f;
        const float dirY = std::sin(rotRad) * 11.0f;
        r.drawLine(puckX - dirX, puckY - dirY, puckX + dirX, puckY + dirY, 0.92f, 0.78f, 0.48f, 0.62f, 1.4f);
        r.drawCircle(puckX, puckY, 8.0f, 0.86f, 0.70f, 0.36f, 0.22f, 16);
        r.drawCircle(puckX, puckY, 4.8f, 0.95f, 0.82f, 0.48f, 0.95f, 16);
        r.drawCircleOutline(puckX, puckY, 5.2f, 1.0f, 0.94f, 0.76f, 0.95f, 1.1f, 16);

        eatsbits::ui::glyph::drawVectorText(r, "OVERLAY XY", px + 5.0f, py + 4.0f, 8.0f, 0.92f, 0.84f, 0.66f, 0.88f);
        if (!activeDrag) {
            const float rx0 = px + pw - 30.0f;
            const float ry0 = py + 3.0f;
            const bool rHov = (mouseX >= rx0 && mouseX <= rx0 + 27.0f && mouseY >= ry0 && mouseY <= ry0 + 13.0f);
            r.drawRoundedRect(rx0, ry0, 27.0f, 13.0f, 3.0f, rHov ? 0.32f : 0.18f, rHov ? 0.26f : 0.16f, rHov ? 0.18f : 0.14f, 0.85f, 3);
            eatsbits::ui::glyph::drawVectorText(r, "RST", rx0 + 5.0f, ry0 + 2.5f, 7.5f, 0.95f, 0.90f, 0.76f, 0.92f);
        }
    };

    // Drag-to-Peek: while actively dragging a Scene trackpad or slider, hide the dark backdrop
    // and modal frame so the user sees 100% of the live tabletop, light, and shadows in real time.
    if (isSceneLiveDragging()) {
        auto drawPeekSlider = [&](float sx, float sy, float sw, float sh, float normVal, const char* label, float tickNorm = -1.0f) {
            r.drawRoundedRect(sx - 2.0f, sy - 2.0f, sw + 4.0f, sh + 4.0f, 6.0f, 0.05f, 0.05f, 0.06f, 0.88f, 4);
            if (isClockwork) {
                clockwork_ui::drawGlassSlider(r, sx, sy, sw, sh, normVal, nullptr, true, 0.0f);
                if (tickNorm >= 0.0f && tickNorm <= 1.0f) {
                    const float tx = sx + 2.0f + (sw - 4.0f) * tickNorm;
                    r.drawLine(tx, sy + 2.0f, tx, sy + sh - 2.0f, 1.0f, 0.95f, 0.80f, 0.55f, 1.2f);
                }
                eatsbits::ui::glyph::drawVectorText(r, label, sx + 10.0f, sy + (sh - 10.0f) * 0.5f, 10.0f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);
            } else {
                r.drawRoundedRect(sx, sy, sw, sh, 4.0f, 0.10f, 0.09f, 0.08f, 0.92f, 4);
                r.drawRoundedRectOutline(sx, sy, sw, sh, 4.0f, pal.accentR, pal.accentG, pal.accentB, 0.92f, 1.4f, 4);
                float fw = (sw - 4.0f) * std::clamp(normVal, 0.0f, 1.0f);
                if (fw > 0.0f) {
                    r.drawRoundedRect(sx + 2.0f, sy + 2.0f, fw, sh - 4.0f, 3.0f, pal.accentR * 0.85f, pal.accentG * 0.85f, pal.accentB * 0.85f, 0.92f, 3);
                }
                if (tickNorm >= 0.0f && tickNorm <= 1.0f) {
                    const float tx = sx + 2.0f + (sw - 4.0f) * tickNorm;
                    r.drawLine(tx, sy + 2.0f, tx, sy + sh - 2.0f, 1.0f, 0.96f, 0.86f, 0.55f, 1.2f);
                }
                eatsbits::ui::glyph::drawVectorText(r, label, sx + 10.0f, sy + (sh - 10.0f) * 0.5f, 10.0f, 0.98f, 0.95f, 0.88f, 1.0f);
            }
        };
        char buf[64];
        if (draggingLightPad_) {
            drawLightXyPad(lightPadX_, lightPadY_, lightPadW_, lightPadH_, true, true);
        } else if (draggingGoboPad_) {
            drawGoboXyPad(goboPadX_, goboPadY_, goboPadW_, goboPadH_, true, true);
        } else if (draggingOverlayPad_) {
            drawOverlayXyPad(overlayPadX_, overlayPadY_, overlayPadW_, overlayPadH_, true, true);
        } else if (draggingOverlayOpacity_) {
            std::snprintf(buf, sizeof(buf), "OVERLAY OPACITY: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlayOpacity * 100.0f)));
            drawPeekSlider(overlayOpacityTrackX_, overlayOpacityTrackY_, overlayOpacityTrackW_, overlayOpacityTrackH_, tempSettings_.tableOverlayOpacity, buf);
        } else if (draggingOverlayScale_) {
            float n = std::clamp((tempSettings_.tableOverlayScale - 0.40f) / 2.10f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "OVERLAY SCALE: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlayScale * 100.0f)));
            drawPeekSlider(overlayScaleTrackX_, overlayScaleTrackY_, overlayScaleTrackW_, overlayScaleTrackH_, n, buf, (1.0f - 0.40f) / 2.10f);
        } else if (draggingOverlayRotation_) {
            float n = std::clamp((tempSettings_.tableOverlayRotation + 180.0f) / 360.0f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "OVERLAY ANGLE: %+d DEG", static_cast<int>(std::round(tempSettings_.tableOverlayRotation)));
            drawPeekSlider(overlayRotTrackX_, overlayRotTrackY_, overlayRotTrackW_, overlayRotTrackH_, n, buf, 0.5f);
        } else if (draggingOverlaySurfaceBlend_) {
            std::snprintf(buf, sizeof(buf), "SURFACE BLEND: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlaySurfaceBlend * 100.0f)));
            drawPeekSlider(overlaySurfaceTrackX_, overlaySurfaceTrackY_, overlaySurfaceTrackW_, overlaySurfaceTrackH_, tempSettings_.tableOverlaySurfaceBlend, buf, 0.65f);
        } else if (draggingOverlayBlur_) {
            std::snprintf(buf, sizeof(buf), "OVERLAY BLUR: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlayBlur * 100.0f)));
            drawPeekSlider(overlayBlurTrackX_, overlayBlurTrackY_, overlayBlurTrackW_, overlayBlurTrackH_, tempSettings_.tableOverlayBlur, buf, 0.25f);
        } else if (draggingLightHeight_) {
            float n = std::clamp((tempSettings_.lightHeight - 160.0f) / 540.0f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "LIGHT HEIGHT: %d%%", static_cast<int>(std::round(n * 100.0f)));
            drawPeekSlider(lightHeightTrackX_, lightHeightTrackY_, lightHeightTrackW_, lightHeightTrackH_, n, buf);
        } else if (draggingLightStrength_) {
            float n = std::clamp(tempSettings_.lightStrength / 2.0f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "LIGHT STRENGTH: %d%%", static_cast<int>(std::round(tempSettings_.lightStrength * 100.0f)));
            drawPeekSlider(lightStrTrackX_, lightStrTrackY_, lightStrTrackW_, lightStrTrackH_, n, buf);
        } else if (draggingLightFlicker_) {
            std::snprintf(buf, sizeof(buf), "LIGHT FLICKER: %d%%", static_cast<int>(std::round(tempSettings_.lightFlicker * 100.0f)));
            drawPeekSlider(lightFlickerTrackX_, lightFlickerTrackY_, lightFlickerTrackW_, lightFlickerTrackH_, tempSettings_.lightFlicker, buf);
        } else if (draggingLightWaver_) {
            std::snprintf(buf, sizeof(buf), "SWAY RANGE: %d%%", static_cast<int>(std::round(tempSettings_.lightWaver * 100.0f)));
            drawPeekSlider(lightWaverTrackX_, lightWaverTrackY_, lightWaverTrackW_, lightWaverTrackH_, tempSettings_.lightWaver, buf);
        } else if (draggingLightWaverSpeed_) {
            std::snprintf(buf, sizeof(buf), "SWAY SPEED: %d%%", static_cast<int>(std::round(tempSettings_.lightWaverSpeed * 100.0f)));
            drawPeekSlider(lightWaverSpeedTrackX_, lightWaverSpeedTrackY_, lightWaverSpeedTrackW_, lightWaverSpeedTrackH_, tempSettings_.lightWaverSpeed, buf);
        } else if (draggingGoboScale_) {
            float n = std::clamp((tempSettings_.goboScale - 0.40f) / 2.10f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "SHADOW SCALE: %d%%", static_cast<int>(std::round(tempSettings_.goboScale * 100.0f)));
            drawPeekSlider(goboScaleTrackX_, goboScaleTrackY_, goboScaleTrackW_, goboScaleTrackH_, n, buf, (1.0f - 0.40f) / 2.10f);
        } else if (draggingGoboRotation_) {
            float n = std::clamp((tempSettings_.goboRotation + 180.0f) / 360.0f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "SHADOW ANGLE: %+d DEG", static_cast<int>(std::round(tempSettings_.goboRotation)));
            drawPeekSlider(goboRotTrackX_, goboRotTrackY_, goboRotTrackW_, goboRotTrackH_, n, buf, 0.5f);
        } else if (draggingGoboSoftness_) {
            float n = std::clamp((tempSettings_.goboSoftness - 0.05f) / 0.95f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "SHADOW SOFTNESS: %d%%", static_cast<int>(std::round(tempSettings_.goboSoftness * 100.0f)));
            drawPeekSlider(goboSoftTrackX_, goboSoftTrackY_, goboSoftTrackW_, goboSoftTrackH_, n, buf);
        } else if (draggingDarkness_) {
            float n = std::clamp(tempSettings_.sceneDarkness / 0.85f, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "SCENE DARKNESS: %d%%", static_cast<int>(std::round(tempSettings_.sceneDarkness * 100.0f)));
            drawPeekSlider(darkTrackX_, darkTrackY_, darkTrackW_, darkTrackH_, n, buf);
        } else if (draggingCloudOpacity_) {
            std::snprintf(buf, sizeof(buf), "CLOUDS: %d%%", static_cast<int>(std::round(tempSettings_.cloudOpacity * 100.0f)));
            drawPeekSlider(cloudOpacityTrackX_, cloudOpacityTrackY_, cloudOpacityTrackW_, cloudOpacityTrackH_, tempSettings_.cloudOpacity, buf);
        } else if (draggingDustMotes_) {
            std::snprintf(buf, sizeof(buf), "DUST MOTES: %d%%", static_cast<int>(std::round(tempSettings_.dustMotesIntensity * 100.0f)));
            drawPeekSlider(dustMotesTrackX_, dustMotesTrackY_, dustMotesTrackW_, dustMotesTrackH_, tempSettings_.dustMotesIntensity, buf);
        } else if (draggingRainIntensity_) {
            std::snprintf(buf, sizeof(buf), "RAIN: %d%%", static_cast<int>(std::round(tempSettings_.rainIntensity * 100.0f)));
            drawPeekSlider(rainTrackX_, rainTrackY_, rainTrackW_, rainTrackH_, tempSettings_.rainIntensity, buf);
        } else if (draggingSnowIntensity_) {
            std::snprintf(buf, sizeof(buf), "SNOW: %d%%", static_cast<int>(std::round(tempSettings_.snowIntensity * 100.0f)));
            drawPeekSlider(snowTrackX_, snowTrackY_, snowTrackW_, snowTrackH_, tempSettings_.snowIntensity, buf);
        }
        return;
    }

    const float animT = std::clamp(openAnim_, 0.0f, 1.0f);
    const float animInv = 1.0f - animT;
    const float animEase = 1.0f - animInv * animInv * animInv;

    // 1. Semi-transparent darkened backdrop covering entire window
    r.drawRect(0.0f, 0.0f, screenW, screenH, 0.0f, 0.0f, 0.0f, 0.60f * animEase);

    // 2. Responsive dialog chassis dimensions (centered modal on desktop; full-width pull-down drawer on mobile)
    const bool isMobile = (screenW < 640.0f) || (screenW < screenH);
    lastIsMobile_ = isMobile;
    hitBoxes_.clear();
    auto pushHitBox = [&](uint32_t id, float x, float y, float w, float h, bool clipped = false, float cx = 0.0f, float cy = 0.0f, float cw = 0.0f, float ch = 0.0f) {
        const float px = (isMobile && w < 42.0f) ? 3.0f : 0.0f;
        const float py = isMobile ? ((h < 42.0f) ? 5.0f : 2.0f) : ((h < 30.0f) ? 2.0f : 0.0f);
        hitBoxes_.push_back(UiHitBox{id, x, y, w, h, px, py, clipped, cx, cy, cw, ch});
    };

    eatsbits::ui::BatchRenderer2D::UiAnimScope uiAnim(
        r, 0.0f, isMobile ? -(1.0f - animEase) * 24.0f : (1.0f - animEase) * 14.0f,
        isMobile ? 1.0f : (0.94f + 0.06f * animEase),
        screenW * 0.5f, screenH * 0.5f, animEase
    );

    if (isMobile) {
        dialogX_ = 0.0f;
        dialogY_ = 0.0f;
        dialogW_ = screenW;
        dialogH_ = std::min(screenH * 0.94f, 620.0f);

        if (isClockwork) {
            clockwork_ui::drawChassisFrame(r, dialogX_, dialogY_, dialogW_, dialogH_, 12.0f, true, false, timeSec);
        } else {
            eatsbits::ui::LightSource2D light{screenW * 0.5f, -200.0f, 500.0f};
            r.drawRectDropShadow(dialogX_, dialogY_, dialogW_, dialogH_, 12.0f, 22.0f, light, 0.70f);
            r.drawRoundedRectGradient(
                dialogX_, dialogY_, dialogW_, dialogH_, 12.0f,
                pal.woodR0 + 0.06f, pal.woodG0 + 0.05f, pal.woodB0 + 0.04f,
                pal.woodR1 + 0.02f, pal.woodG1 + 0.02f, pal.woodB1 + 0.02f,
                0.98f, 6
            );
            r.drawRoundedRectOutline(dialogX_, dialogY_, dialogW_, dialogH_, 12.0f, pal.trimR, pal.trimG, pal.trimB, 0.95f, 1.8f, 6);
        }

        // Ergonomic mobile pull-down / swipe-up handle pill at bottom edge
        const float handleW = 46.0f;
        const float handleH = 4.0f;
        const float handleX = (screenW - handleW) * 0.5f;
        const float handleY = dialogH_ - 8.0f;
        r.drawRoundedRect(handleX, handleY, handleW, handleH, 2.0f, isClockwork ? cpal.brassBrightR : pal.trimR, isClockwork ? cpal.brassBrightG : pal.trimG, isClockwork ? cpal.brassBrightB : pal.trimB, 0.70f, 2);
    } else {
        dialogW_ = std::clamp(screenW * 0.72f, 540.0f, 740.0f);
        dialogH_ = std::clamp(screenH * 0.78f, 440.0f, 580.0f);
        dialogX_ = (screenW - dialogW_) * 0.5f;
        dialogY_ = (screenH - dialogH_) * 0.5f;

        if (isClockwork) {
            clockwork_ui::drawChassisFrame(r, dialogX_, dialogY_, dialogW_, dialogH_, 12.0f, true, false, timeSec);
        } else {
            eatsbits::ui::LightSource2D light{screenW * 0.5f, -200.0f, 500.0f};
            r.drawRectDropShadow(dialogX_, dialogY_, dialogW_, dialogH_, 12.0f, 22.0f, light, 0.65f);
            r.drawRoundedRectGradient(
                dialogX_, dialogY_, dialogW_, dialogH_, 10.0f,
                pal.woodR0 + 0.06f, pal.woodG0 + 0.05f, pal.woodB0 + 0.04f,
                pal.woodR1 + 0.02f, pal.woodG1 + 0.02f, pal.woodB1 + 0.02f,
                0.98f, 6
            );
            r.drawRoundedRectOutline(dialogX_, dialogY_, dialogW_, dialogH_, 10.0f, pal.trimR, pal.trimG, pal.trimB, 0.95f, 1.8f, 6);
        }
    }

    // 3. Header Bar with SVG Gear Icon and Close Button [X]
    const float headerH = 48.0f;
    if (isClockwork) {
        r.drawRoundedRect(dialogX_, dialogY_, dialogW_, headerH, 10.0f, cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB, 0.90f, 6);
        r.drawLine(dialogX_, dialogY_ + headerH, dialogX_ + dialogW_, dialogY_ + headerH, cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.75f, 1.2f);

        // SolEngine Signature Clockwork Logo emblem at top-left
        const float logoR = 15.5f;
        const float logoX = dialogX_ + 25.0f;
        const float logoY = dialogY_ + 24.0f;
        clockwork_ui::drawClockworkLogo(r, logoX, logoY, logoR, timeSec);

        const std::string headerTitleStr((dialogW_ < 520.0f)
            ? tr("settings.header.short", "SETTINGS")
            : ((dialogW_ < 680.0f)
                ? tr("settings.header.medium", "PREFERENCES & SETTINGS")
                : tr("settings.header.full", "SOLITAIRE ENGINE PREFERENCES")));
        eatsbits::ui::glyph::drawVectorText(
            r, headerTitleStr.c_str(), dialogX_ + 47.0f, dialogY_ + 17.5f, 13.0f,
            cpal.furnaceCoreR, cpal.furnaceCoreG, cpal.furnaceCoreB, 1.0f
        );
    } else {
        r.drawRoundedRect(dialogX_, dialogY_, dialogW_, headerH, 10.0f, pal.woodR0 + 0.02f, pal.woodG0 + 0.01f, pal.woodB0 + 0.01f, 0.95f, 6);
        r.drawLine(dialogX_, dialogY_ + headerH, dialogX_ + dialogW_, dialogY_ + headerH, pal.trimR, pal.trimG, pal.trimB, 0.60f, 1.2f);

        const float logoR = 14.5f;
        const float logoX = dialogX_ + 24.0f;
        const float logoY = dialogY_ + 24.0f;
        clockwork_ui::drawClockworkLogo(r, logoX, logoY, logoR, timeSec);

        const std::string headerTitleStr((dialogW_ < 520.0f)
            ? tr("settings.header.short", "SETTINGS")
            : ((dialogW_ < 680.0f)
                ? tr("settings.header.medium", "PREFERENCES & SETTINGS")
                : tr("settings.header.full", "SOLITAIRE ENGINE PREFERENCES")));
        eatsbits::ui::glyph::drawVectorText(
            r, headerTitleStr.c_str(), dialogX_ + 46.0f, dialogY_ + 17.0f, 14.0f,
            pal.accentR, pal.accentG, pal.accentB, 1.0f
        );
    }

    // Close Button [X] in top-right
    const float closeBtnSize = 28.0f;
    const float closeBtnX = dialogX_ + dialogW_ - closeBtnSize - 12.0f;
    const float closeBtnY = dialogY_ + (headerH - closeBtnSize) * 0.5f;
    bool closeHovered = (mouseX >= closeBtnX && mouseX <= closeBtnX + closeBtnSize && mouseY >= closeBtnY && mouseY <= closeBtnY + closeBtnSize);
    clockwork_ui::drawClockworkCloseButton(r, closeBtnX, closeBtnY, closeBtnSize, closeHovered, timeSec);
    pushHitBox(HitClose, closeBtnX, closeBtnY, closeBtnSize, closeBtnSize);

    float headerLeftCursor = closeBtnX;

    // Import Gist / .eats Button in header bar (accessible from every tab)
    if (onOpenGistImport) {
        const float gistBtnW = (dialogW_ < 460.0f) ? 74.0f : 98.0f;
        const float gistBtnH = 26.0f;
        const float gistBtnX = headerLeftCursor - gistBtnW - 8.0f;
        const float gistBtnY = dialogY_ + (headerH - gistBtnH) * 0.5f;
        const std::string gistLabelStr((dialogW_ < 460.0f)
            ? tr("stats.btn.import", "IMPORT")
            : tr("settings.btn.import_gist", "IMPORT GIST"));
        const char* gistLabel = gistLabelStr.c_str();
        const bool gistHovered = (mouseX >= gistBtnX && mouseX <= gistBtnX + gistBtnW &&
                                  mouseY >= gistBtnY && mouseY <= gistBtnY + gistBtnH);
        if (isClockwork) {
            clockwork_ui::drawBrassButton(r, gistBtnX, gistBtnY, gistBtnW, gistBtnH, 4.0f, gistLabel, gistHovered, false, 9.5f);
        } else {
            r.drawRoundedRect(gistBtnX, gistBtnY, gistBtnW, gistBtnH, 4.0f,
                              pal.woodR0 + 0.08f + (gistHovered ? 0.08f : 0.0f),
                              pal.woodG0 + 0.06f, pal.woodB0 + 0.04f, 0.96f, 4);
            r.drawRoundedRectOutline(gistBtnX, gistBtnY, gistBtnW, gistBtnH, 4.0f,
                                     pal.accentR, pal.accentG, pal.accentB, 0.85f, 1.2f, 4);
            float txtW = eatsbits::ui::glyph::getVectorTextWidth(9.5f, gistLabel);
            eatsbits::ui::glyph::drawVectorText(r, gistLabel, gistBtnX + (gistBtnW - txtW) * 0.5f,
                                                gistBtnY + (gistBtnH - 9.5f) * 0.5f, 9.5f,
                                                pal.accentR, pal.accentG, pal.accentB, 1.0f);
        }
        pushHitBox(HitGistImport, gistBtnX, gistBtnY, gistBtnW, gistBtnH);
        headerLeftCursor = gistBtnX;
    }

    // Pinned Global UI Scale quick controls: [A-] [A+] always visible in header bar
    {
        const float scaleBtnW = 28.0f;
        const float scaleBtnH = 26.0f;
        const float scaleBtnY = dialogY_ + (headerH - scaleBtnH) * 0.5f;
        const float incX = headerLeftCursor - scaleBtnW - 8.0f;
        const float decX = incX - scaleBtnW - 4.0f;
        const bool decHov = (mouseX >= decX && mouseX <= decX + scaleBtnW && mouseY >= scaleBtnY && mouseY <= scaleBtnY + scaleBtnH);
        const bool incHov = (mouseX >= incX && mouseX <= incX + scaleBtnW && mouseY >= scaleBtnY && mouseY <= scaleBtnY + scaleBtnH);
        if (isClockwork) {
            clockwork_ui::drawBrassButton(r, decX, scaleBtnY, scaleBtnW, scaleBtnH, 4.0f, "A-", decHov, false, 10.0f);
            clockwork_ui::drawBrassButton(r, incX, scaleBtnY, scaleBtnW, scaleBtnH, 4.0f, "A+", incHov, false, 10.0f);
        } else {
            auto drawHeaderScaleBtn = [&](float bx, const char* lbl, bool hov) {
                r.drawRoundedRect(bx, scaleBtnY, scaleBtnW, scaleBtnH, 4.0f,
                                  pal.woodR0 + 0.08f + (hov ? 0.08f : 0.0f),
                                  pal.woodG0 + 0.06f, pal.woodB0 + 0.04f, 0.96f, 4);
                r.drawRoundedRectOutline(bx, scaleBtnY, scaleBtnW, scaleBtnH, 4.0f,
                                         pal.accentR, pal.accentG, pal.accentB, hov ? 1.0f : 0.78f, 1.2f, 4);
                const float tw = eatsbits::ui::glyph::getVectorTextWidth(10.0f, lbl);
                eatsbits::ui::glyph::drawVectorText(r, lbl, bx + (scaleBtnW - tw) * 0.5f,
                                                    scaleBtnY + (scaleBtnH - 10.0f) * 0.5f, 10.0f,
                                                    pal.accentR, pal.accentG, pal.accentB, 1.0f);
            };
            drawHeaderScaleBtn(decX, "A-", decHov);
            drawHeaderScaleBtn(incX, "A+", incHov);
        }
        pushHitBox(HitScaleDec, decX, scaleBtnY, scaleBtnW, scaleBtnH);
        pushHitBox(HitScaleInc, incX, scaleBtnY, scaleBtnW, scaleBtnH);
    }

    // 4. Tab Navigation Bar (5 tabs)
    const float tabY = dialogY_ + headerH + 10.0f;
    const float tabH = 32.0f;
    const float tabW = (dialogW_ - 32.0f) / 5.0f;
    const std::string tabNamesStr[5] = {
        std::string(tr("settings.tab.game", "GAME")),
        std::string(tr("settings.tab.deck", "DECK")),
        std::string(tr("settings.tab.scene", "SCENE")),
        std::string(tr("settings.tab.display", "DISPLAY")),
        std::string(tr("settings.tab.audio", "AUDIO"))
    };
    const char* tabNames[5] = {
        tabNamesStr[0].c_str(), tabNamesStr[1].c_str(), tabNamesStr[2].c_str(),
        tabNamesStr[3].c_str(), tabNamesStr[4].c_str()
    };

    for (int t = 0; t < 5; ++t) {
        float tx = dialogX_ + 16.0f + t * tabW;
        bool isActive = (currentTab_ == t);
        bool isHovered = (mouseX >= tx && mouseX <= tx + tabW - 4.0f && mouseY >= tabY && mouseY <= tabY + tabH);

        if (isClockwork) {
            if (isActive) {
                // Active tab has copper pipe contour looping over it as seen in mockup
                clockwork_ui::drawPipe(r, tx, tabY - 2.0f, tx + tabW - 4.0f, tabY - 2.0f, 4.5f, true, true);
                r.drawRoundedRectGradient(
                    tx, tabY, tabW - 4.0f, tabH, 5.0f,
                    cpal.chassisLightR + 0.14f, cpal.chassisLightG + 0.12f, cpal.chassisLightB + 0.10f,
                    cpal.chassisDarkR + 0.08f, cpal.chassisDarkG + 0.07f, cpal.chassisDarkB + 0.06f,
                    0.98f, 4
                );
                r.drawRoundedRectOutline(
                    tx, tabY, tabW - 4.0f, tabH, 5.0f,
                    cpal.furnaceAmberR, cpal.furnaceAmberG, cpal.furnaceAmberB, 1.0f, 1.8f, 4
                );
            } else {
                r.drawRoundedRectGradient(
                    tx, tabY, tabW - 4.0f, tabH, 5.0f,
                    cpal.chassisDarkR + (isHovered ? 0.08f : 0.03f),
                    cpal.chassisDarkG + (isHovered ? 0.07f : 0.02f),
                    cpal.chassisDarkB + (isHovered ? 0.06f : 0.02f),
                    cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB,
                    0.95f, 4
                );
                r.drawRoundedRectOutline(
                    tx, tabY, tabW - 4.0f, tabH, 5.0f,
                    cpal.brassMidR, cpal.brassMidG, cpal.brassMidB,
                    isHovered ? 0.90f : 0.50f, isHovered ? 1.4f : 1.0f, 4
                );
            }

            const float innerW = tabW - 4.0f;
            const float tabTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, tabNames[t]);
            const float iconR = 6.2f;
            const float iconGap = 6.0f;
            const float tr = isActive ? cpal.furnaceCoreR : (isHovered ? cpal.brassHighlightR : cpal.brassBrightR);
            const float tg = isActive ? cpal.furnaceCoreG : (isHovered ? cpal.brassHighlightG : cpal.brassBrightG);
            const float tb = isActive ? cpal.furnaceCoreB : (isHovered ? cpal.brassHighlightB : cpal.brassBrightB);
            if (innerW >= iconR * 2.0f + iconGap + tabTxtW + 10.0f) {
                const float groupW = iconR * 2.0f + iconGap + tabTxtW;
                const float gx = tx + (innerW - groupW) * 0.5f;
                vector_icon::drawSettingsTabIcon(r, t, gx + iconR, tabY + tabH * 0.5f, iconR, tr, tg, tb, 1.0f);
                eatsbits::ui::glyph::drawVectorText(r, tabNames[t], gx + iconR * 2.0f + iconGap, tabY + 10.5f, 10.5f, tr, tg, tb, 1.0f);
            } else {
                vector_icon::drawSettingsTabIcon(r, t, tx + innerW * 0.5f, tabY + tabH * 0.5f, iconR + 1.0f, tr, tg, tb, 1.0f);
            }
        } else {
            r.drawRoundedRectGradient(
                tx, tabY, tabW - 4.0f, tabH, 5.0f,
                isActive ? (pal.woodR0 + 0.14f) : (pal.woodR0 + 0.03f + (isHovered ? 0.05f : 0.0f)),
                isActive ? (pal.woodG0 + 0.12f) : (pal.woodG0 + 0.02f + (isHovered ? 0.04f : 0.0f)),
                isActive ? (pal.woodB0 + 0.10f) : (pal.woodB0 + 0.02f + (isHovered ? 0.03f : 0.0f)),
                pal.woodR1, pal.woodG1, pal.woodB1,
                0.95f, 4
            );
            r.drawRoundedRectOutline(
                tx, tabY, tabW - 4.0f, tabH, 5.0f,
                isActive ? pal.accentR : pal.trimR,
                isActive ? pal.accentG : pal.trimG,
                isActive ? pal.accentB : pal.trimB,
                isActive ? 1.0f : 0.50f, isActive ? 1.6f : 1.0f, 4
            );

            const float innerW = tabW - 4.0f;
            const float tabTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, tabNames[t]);
            const float iconR = 6.2f;
            const float iconGap = 6.0f;
            const float tr = isActive ? pal.accentR : 0.88f;
            const float tg = isActive ? pal.accentG : 0.85f;
            const float tb = isActive ? pal.accentB : 0.80f;
            if (innerW >= iconR * 2.0f + iconGap + tabTxtW + 10.0f) {
                const float groupW = iconR * 2.0f + iconGap + tabTxtW;
                const float gx = tx + (innerW - groupW) * 0.5f;
                vector_icon::drawSettingsTabIcon(r, t, gx + iconR, tabY + tabH * 0.5f, iconR, tr, tg, tb, 1.0f);
                eatsbits::ui::glyph::drawVectorText(r, tabNames[t], gx + iconR * 2.0f + iconGap, tabY + 10.5f, 10.5f, tr, tg, tb, 1.0f);
            } else {
                vector_icon::drawSettingsTabIcon(r, t, tx + innerW * 0.5f, tabY + tabH * 0.5f, iconR + 1.0f, tr, tg, tb, 1.0f);
            }
        }
    }

    // 5. Main Tab Content Area
    const float contentX = dialogX_ + 16.0f;
    float contentY = tabY + tabH + 12.0f;
    const float contentW = dialogW_ - 32.0f;
    float contentH = dialogH_ - (headerH + tabH + 74.0f);

    // 5a. Preset Bar (shown on Deck & Scene tabs)
    if (currentTab_ == 1 || currentTab_ == 2) {
        const float pBarY = tabY + tabH + 8.0f;
        const float pBarH = 28.0f;
        const float saveBtnW = 112.0f;
        const float stepW = contentW - saveBtnW - 8.0f;
        const float stepBtnW = 30.0f;
        const float nextBtnX = contentX + stepW - stepBtnW;

        const auto* curPreset = SettingsManager::instance().findPreset(selectedPresetId_);
        const std::string presetName = curPreset ? curPreset->name : std::string(tr("settings.preset.custom", "CUSTOM"));
        std::string pLabel = trf("settings.preset.prefix", "PRESET: {0}", {presetName});
        const std::string actionBtnLabelStr((curPreset && curPreset->isBuiltin)
            ? tr("settings.preset.fork", "FORK PRESET")
            : tr("settings.preset.new", "+ NEW PRESET"));
        const char* actionBtnLabel = actionBtnLabelStr.c_str();

        bool pPrevHov = (mouseX >= contentX && mouseX <= contentX + stepBtnW && mouseY >= pBarY && mouseY <= pBarY + pBarH);
        bool pNextHov = (mouseX >= nextBtnX && mouseX <= nextBtnX + stepBtnW && mouseY >= pBarY && mouseY <= pBarY + pBarH);
        bool pCenterHov = (mouseX > contentX + stepBtnW && mouseX < nextBtnX && mouseY >= pBarY && mouseY <= pBarY + pBarH);

        const float saveBtnX = contentX + stepW + 8.0f;
        bool saveHov = (mouseX >= saveBtnX && mouseX <= saveBtnX + saveBtnW && mouseY >= pBarY && mouseY <= pBarY + pBarH);

        if (isClockwork) {
            clockwork_ui::drawStepperBar(r, contentX, pBarY, stepW, pBarH, pLabel, pPrevHov, pNextHov, pCenterHov, true);
            clockwork_ui::drawBrassButton(r, saveBtnX, pBarY, saveBtnW, pBarH, 4.0f, actionBtnLabel, saveHov, false, 10.0f);
        } else {
            r.drawRoundedRect(contentX, pBarY, stepW, pBarH, 4.0f, pal.woodR0 + 0.04f, pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.94f, 4);
            r.drawRoundedRectOutline(contentX, pBarY, stepW, pBarH, 4.0f, pCenterHov ? pal.accentR : pal.trimR, pCenterHov ? pal.accentG : pal.trimG, pCenterHov ? pal.accentB : pal.trimB, pCenterHov ? 0.90f : 0.65f, 1.1f, 4);
            float pTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, pLabel.c_str());
            eatsbits::ui::glyph::drawVectorText(r, "<", contentX + 10.0f, pBarY + 8.0f, 11.5f, pPrevHov ? pal.accentR : 0.88f, pPrevHov ? pal.accentG : 0.85f, pPrevHov ? pal.accentB : 0.80f, 1.0f);
            eatsbits::ui::glyph::drawVectorText(r, pLabel.c_str(), contentX + (stepW - pTxtW) * 0.5f, pBarY + 8.5f, 10.5f, (curPreset || pCenterHov) ? pal.accentR : 0.92f, (curPreset || pCenterHov) ? pal.accentG : 0.90f, (curPreset || pCenterHov) ? pal.accentB : 0.85f, 1.0f);
            // Subtle dropdown chevron before '>' button
            const float chevX = nextBtnX - 10.0f;
            const float chevY = pBarY + pBarH * 0.5f - 1.5f;
            r.drawLine(chevX - 3.0f, chevY, chevX, chevY + 3.0f, pCenterHov ? pal.accentR : pal.trimR, pCenterHov ? pal.accentG : pal.trimG, pCenterHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
            r.drawLine(chevX, chevY + 3.0f, chevX + 3.0f, chevY, pCenterHov ? pal.accentR : pal.trimR, pCenterHov ? pal.accentG : pal.trimG, pCenterHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
            eatsbits::ui::glyph::drawVectorText(r, ">", nextBtnX + 10.0f, pBarY + 8.0f, 11.5f, pNextHov ? pal.accentR : 0.88f, pNextHov ? pal.accentG : 0.85f, pNextHov ? pal.accentB : 0.80f, 1.0f);

            r.drawRoundedRect(saveBtnX, pBarY, saveBtnW, pBarH, 4.0f, pal.woodR0 + 0.08f + (saveHov ? 0.08f : 0.0f), pal.woodG0 + 0.06f, pal.woodB0 + 0.04f, 0.96f, 4);
            r.drawRoundedRectOutline(saveBtnX, pBarY, saveBtnW, pBarH, 4.0f, saveHov ? pal.accentR : pal.trimR, saveHov ? pal.accentG : pal.trimG, saveHov ? pal.accentB : pal.trimB, 0.85f, 1.2f, 4);
            float sTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.0f, actionBtnLabel);
            eatsbits::ui::glyph::drawVectorText(r, actionBtnLabel, saveBtnX + (saveBtnW - sTxtW) * 0.5f, pBarY + 9.0f, 10.0f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
        }

        contentY += 34.0f;
        contentH -= 34.0f;
    }

    contentRectX_ = contentX;
    contentRectY_ = contentY;
    contentRectW_ = contentW;
    contentRectH_ = contentH;

    if (isClockwork) {
        r.drawRoundedRect(contentX, contentY, contentW, contentH, 6.0f, cpal.panelBedR, cpal.panelBedG, cpal.panelBedB, 0.94f, 4);
        r.drawRoundedRectOutline(contentX, contentY, contentW, contentH, 6.0f, cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.75f, 1.2f, 4);
    } else {
        r.drawRoundedRect(contentX, contentY, contentW, contentH, 6.0f, pal.woodR0 + 0.02f, pal.woodG0 + 0.015f, pal.woodB0 + 0.01f, 0.90f, 4);
        r.drawRoundedRectOutline(contentX, contentY, contentW, contentH, 6.0f, pal.trimR, pal.trimG, pal.trimB, 0.45f, 1.0f, 4);
    }

    float curY = contentY + 16.0f;
    auto drawSectionHeader = [&](const char* title) {
        if (isClockwork) {
            eatsbits::ui::glyph::drawVectorText(r, title, contentX + 16.0f, curY, 12.0f, cpal.furnaceCoreR, cpal.furnaceCoreG, cpal.furnaceCoreB, 1.0f);
        } else {
            eatsbits::ui::glyph::drawVectorText(r, title, contentX + 16.0f, curY, 12.5f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
        }
        curY += 24.0f;
    };

    auto drawAdvancedDrawer = [&](const char* title, bool isOpen, uint32_t hitId) {
        const float bx = contentX + 16.0f;
        const float bw = contentW - 36.0f;
        const float bh = 30.0f;
        const bool inClip = (mouseX >= contentX && mouseX <= contentX + contentW &&
                             mouseY >= contentY && mouseY <= contentY + contentH);
        const bool hov = inClip && (mouseX >= bx && mouseX <= bx + bw && mouseY >= curY && mouseY <= curY + bh);
        if (isClockwork) {
            r.drawRoundedRectGradient(
                bx, curY, bw, bh, 5.0f,
                cpal.chassisDarkR + (hov ? 0.10f : (isOpen ? 0.06f : 0.03f)),
                cpal.chassisDarkG + (hov ? 0.09f : (isOpen ? 0.05f : 0.02f)),
                cpal.chassisDarkB + (hov ? 0.07f : (isOpen ? 0.04f : 0.02f)),
                cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB, 0.96f, 4
            );
            r.drawRoundedRectOutline(
                bx, curY, bw, bh, 5.0f,
                isOpen ? cpal.furnaceAmberR : cpal.brassMidR,
                isOpen ? cpal.furnaceAmberG : cpal.brassMidG,
                isOpen ? cpal.furnaceAmberB : cpal.brassMidB,
                hov ? 0.95f : (isOpen ? 0.85f : 0.55f), isOpen ? 1.3f : 1.0f, 4
            );
        } else {
            r.drawRoundedRect(bx, curY, bw, bh, 5.0f,
                              pal.woodR0 + (hov ? 0.10f : 0.05f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.95f, 4);
            r.drawRoundedRectOutline(bx, curY, bw, bh, 5.0f,
                                     isOpen ? pal.accentR : pal.trimR, isOpen ? pal.accentG : pal.trimG,
                                     isOpen ? pal.accentB : pal.trimB, hov ? 0.95f : 0.65f, 1.2f, 4);
        }
        const std::string fullLbl = std::string(isOpen ? "[-] " : "[+] ") + title;
        const float tr = isClockwork ? (isOpen ? cpal.furnaceCoreR : cpal.brassHighlightR) : pal.accentR;
        const float tg = isClockwork ? (isOpen ? cpal.furnaceCoreG : cpal.brassHighlightG) : pal.accentG;
        const float tb = isClockwork ? (isOpen ? cpal.furnaceCoreB : cpal.brassHighlightB) : pal.accentB;
        eatsbits::ui::glyph::drawVectorText(r, fullLbl.c_str(), bx + 12.0f, curY + (bh - 10.5f) * 0.5f, 10.5f, tr, tg, tb, 1.0f);
        const std::string hintStr(isOpen ? solengine::tr("settings.drawer.hide", "HIDE") : solengine::tr("settings.drawer.show", "SHOW"));
        const char* hint = hintStr.c_str();
        const float hw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, hint);
        eatsbits::ui::glyph::drawVectorText(r, hint, bx + bw - hw - 12.0f, curY + (bh - 9.5f) * 0.5f, 9.5f,
                                            0.74f, 0.72f, 0.66f, 0.90f);
        pushHitBox(hitId, bx, curY, bw, bh, true, contentX, contentY, contentW, contentH);
        curY += 38.0f;
    };

    if (currentTab_ == 0) {
        // --- TAB 0: MAIN (RESOLUTION, GAME & SEED) ---
        auto scissor = r.makeScissorScope(contentX + 2.0f, contentY + 2.0f, contentW - 4.0f, contentH - 4.0f);
        const bool mouseInContent = (mouseX >= contentX && mouseX <= contentX + contentW && mouseY >= contentY && mouseY <= contentY + contentH);
        curY -= contentScroller_.offset();

        // Prominent 1-click Render Resolution & Pixel Art Mode selector
        drawSectionHeader(std::string(tr("settings.section.render_res", "RENDER RESOLUTION & PIXEL ART MODE")).c_str());
        {
            const float resBtnH = 26.0f;
            const float resGap = 6.0f;
            const float rowW = contentW - 36.0f;
            const float rowX = contentX + 16.0f;

            // Row 1: Standard resolutions (Auto, Native, 1080p, 720p, 540p)
            const std::string stdLabelsStr[5] = {
                lowCapabilityHardware_ ? std::string(tr("settings.res.auto_720p", "AUTO (720P)")) : std::string(tr("common.auto", "AUTO")),
                std::string(tr("settings.res.native", "NATIVE")),
                "1080P",
                "720P",
                "540P"
            };
            const char* stdLabels[5] = {
                stdLabelsStr[0].c_str(), stdLabelsStr[1].c_str(), stdLabelsStr[2].c_str(),
                stdLabelsStr[3].c_str(), stdLabelsStr[4].c_str()
            };
            const RenderResolutionMode stdVals[5] = {
                RenderResolutionMode::Auto,
                RenderResolutionMode::Native,
                RenderResolutionMode::Res1080p,
                RenderResolutionMode::Res720p,
                RenderResolutionMode::Res540p
            };
            const float stdBtnW = (rowW - resGap * 4.0f) / 5.0f;
            for (int i = 0; i < 5; ++i) {
                const float bx = rowX + i * (stdBtnW + resGap);
                const bool isSel = (tempSettings_.renderResolution == stdVals[i]);
                const bool bHov = mouseInContent && (mouseX >= bx && mouseX <= bx + stdBtnW && mouseY >= curY && mouseY <= curY + resBtnH);
                if (isClockwork) {
                    clockwork_ui::drawBrassButton(r, bx, curY, stdBtnW, resBtnH, 4.0f, stdLabels[i], bHov, isSel, 9.5f);
                } else {
                    r.drawRoundedRect(bx, curY, stdBtnW, resBtnH, 4.0f,
                                      isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (bHov ? 0.06f : 0.0f)),
                                      pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(bx, curY, stdBtnW, resBtnH, 4.0f,
                                             isSel ? pal.accentR : pal.trimR,
                                             isSel ? pal.accentG : pal.trimG,
                                             isSel ? pal.accentB : pal.trimB,
                                             isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                    float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, stdLabels[i]);
                    eatsbits::ui::glyph::drawVectorText(r, stdLabels[i], bx + (stdBtnW - tw) * 0.5f, curY + 7.5f, 9.5f,
                                                        isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
                }
            }
            curY += resBtnH + 6.0f;

            // Row 2: Pixel Art modes (Pixel 720p, Pixel 360p)
            const std::string pixLabelsStr[2] = {
                std::string(tr("settings.res.pixel_720p", "PIXEL 720P (1280x720)")),
                std::string(tr("settings.res.pixel_360p", "PIXEL 360P (640x360)"))
            };
            const char* pixLabels[2] = { pixLabelsStr[0].c_str(), pixLabelsStr[1].c_str() };
            const RenderResolutionMode pixVals[2] = {
                RenderResolutionMode::Pixel720p,
                RenderResolutionMode::Pixel360p
            };
            const float pixBtnW = (rowW - resGap) * 0.5f;
            for (int i = 0; i < 2; ++i) {
                const float bx = rowX + i * (pixBtnW + resGap);
                const bool isSel = (tempSettings_.renderResolution == pixVals[i]);
                const bool bHov = mouseInContent && (mouseX >= bx && mouseX <= bx + pixBtnW && mouseY >= curY && mouseY <= curY + resBtnH);
                if (isClockwork) {
                    clockwork_ui::drawBrassButton(r, bx, curY, pixBtnW, resBtnH, 4.0f, pixLabels[i], bHov, isSel, 10.0f);
                } else {
                    r.drawRoundedRect(bx, curY, pixBtnW, resBtnH, 4.0f,
                                      isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (bHov ? 0.06f : 0.0f)),
                                      pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(bx, curY, pixBtnW, resBtnH, 4.0f,
                                             isSel ? pal.accentR : pal.trimR,
                                             isSel ? pal.accentG : pal.trimG,
                                             isSel ? pal.accentB : pal.trimB,
                                             isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                    float tw = eatsbits::ui::glyph::getVectorTextWidth(10.0f, pixLabels[i]);
                    eatsbits::ui::glyph::drawVectorText(r, pixLabels[i], bx + (pixBtnW - tw) * 0.5f, curY + 7.5f, 10.0f,
                                                        isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
                }
            }
            curY += resBtnH + 5.0f;

            const std::string resHintStr(isPixelArtResolution(tempSettings_.renderResolution)
                ? tr("settings.res.hint_pixel", "Pixel Art Mode: crisp low-res tabletop (1x MSAA + sharp upscale) with native-res HUD.")
                : tr("settings.res.hint_std", "Adjusts internal tabletop render resolution. Also switchable via Command Palette (Ctrl+K)."));
            eatsbits::ui::glyph::drawVectorText(r, resHintStr.c_str(), rowX, curY, 9.2f, 0.72f, 0.70f, 0.64f, 0.88f);
            curY += 18.0f;
        }

        drawSectionHeader(std::string(tr("settings.section.seed_stats", "DEAL SEED, RANDOMIZATION & STATISTICS")).c_str());

        // Side-by-side quick action buttons: Deal Seed Dialog + Statistics & Graphs Dialog
        {
            const float rowX = contentX + 16.0f;
            const float rowW = contentW - 36.0f;
            const float btnGap = 10.0f;
            const float btnH = 30.0f;
            const float btnW = (rowW - btnGap) * 0.5f;

            // Left: Open Deal Seed Dialog (shows current seed)
            const float seedBtnX = rowX;
            const bool seedHov = mouseInContent && (mouseX >= seedBtnX && mouseX <= seedBtnX + btnW && mouseY >= curY && mouseY <= curY + btnH);
            std::string seedBtnLabel = trf("settings.btn.deal_seed", "DEAL SEED (#{0})...", {std::to_string(tempSettings_.lastSeed)});
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, seedBtnX, curY, btnW, btnH, 4.0f, "", seedHov, false, 11.0f);
            } else {
                r.drawRoundedRect(seedBtnX, curY, btnW, btnH, 4.0f,
                                  pal.woodR0 + 0.08f + (seedHov ? 0.10f : 0.0f),
                                  pal.woodG0 + 0.06f + (seedHov ? 0.08f : 0.0f),
                                  pal.woodB0 + 0.04f + (seedHov ? 0.06f : 0.0f), 0.96f, 4);
                r.drawRoundedRectOutline(seedBtnX, curY, btnW, btnH, 4.0f,
                                         seedHov ? pal.accentR : pal.trimR,
                                         seedHov ? pal.accentG : pal.trimG,
                                         seedHov ? pal.accentB : pal.trimB, 0.90f, 1.3f, 4);
            }
            {
                const float icoR = 7.5f;
                const float txtW = eatsbits::ui::glyph::getVectorTextWidth(10.8f, seedBtnLabel.c_str());
                const float groupW = icoR * 2.0f + 8.0f + txtW;
                const float gx = seedBtnX + (btnW - groupW) * 0.5f;
                const float brR = isClockwork ? (seedHov ? cpal.furnaceCoreR : cpal.brassHighlightR) : pal.accentR;
                const float brG = isClockwork ? (seedHov ? cpal.furnaceCoreG : cpal.brassHighlightG) : pal.accentG;
                const float brB = isClockwork ? (seedHov ? cpal.furnaceCoreB : cpal.brassHighlightB) : pal.accentB;
                vector_icon::drawSeedIcon(
                    r, gx + icoR, curY + btnH * 0.5f, icoR,
                    brR, brG, brB,
                    isClockwork ? cpal.brassHighlightR : pal.trimR,
                    isClockwork ? cpal.brassHighlightG : pal.trimG,
                    isClockwork ? cpal.brassHighlightB : pal.trimB,
                    1.0f, false
                );
                eatsbits::ui::glyph::drawVectorText(
                    r, seedBtnLabel.c_str(), gx + icoR * 2.0f + 8.0f, curY + (btnH - 10.8f) * 0.5f, 10.8f,
                    brR, brG, brB, 1.0f
                );
            }

            // Right: Open Statistics & Graphs Dialog
            const float statsBtnX = rowX + btnW + btnGap;
            const bool statsHov = mouseInContent && (mouseX >= statsBtnX && mouseX <= statsBtnX + btnW && mouseY >= curY && mouseY <= curY + btnH);
            const std::string statsBtnLabelStr(tr("settings.btn.stats", "STATISTICS & GRAPHS [F2]"));
            const char* statsBtnLabel = statsBtnLabelStr.c_str();
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, statsBtnX, curY, btnW, btnH, 4.0f, "", statsHov, false, 11.0f);
            } else {
                r.drawRoundedRect(statsBtnX, curY, btnW, btnH, 4.0f,
                                  pal.woodR0 + 0.08f + (statsHov ? 0.10f : 0.0f),
                                  pal.woodG0 + 0.06f + (statsHov ? 0.08f : 0.0f),
                                  pal.woodB0 + 0.04f + (statsHov ? 0.06f : 0.0f), 0.96f, 4);
                r.drawRoundedRectOutline(statsBtnX, curY, btnW, btnH, 4.0f,
                                         statsHov ? pal.accentR : pal.trimR,
                                         statsHov ? pal.accentG : pal.trimG,
                                         statsHov ? pal.accentB : pal.trimB, 0.90f, 1.3f, 4);
            }
            {
                const float icoR = 8.0f;
                const float txtW = eatsbits::ui::glyph::getVectorTextWidth(10.8f, statsBtnLabel);
                const float groupW = icoR * 2.0f + 8.0f + txtW;
                const float gx = statsBtnX + (btnW - groupW) * 0.5f;
                const float brR = isClockwork ? (statsHov ? cpal.furnaceCoreR : cpal.brassHighlightR) : pal.accentR;
                const float brG = isClockwork ? (statsHov ? cpal.furnaceCoreG : cpal.brassHighlightG) : pal.accentG;
                const float brB = isClockwork ? (statsHov ? cpal.furnaceCoreB : cpal.brassHighlightB) : pal.accentB;
                vector_icon::drawStatsGaugeIcon(
                    r, gx + icoR, curY + btnH * 0.5f, icoR,
                    0.0f, false,
                    brR, brG, brB,
                    isClockwork ? cpal.brassHighlightR : pal.trimR,
                    isClockwork ? cpal.brassHighlightG : pal.trimG,
                    isClockwork ? cpal.brassHighlightB : pal.trimB,
                    1.0f
                );
                eatsbits::ui::glyph::drawVectorText(
                    r, statsBtnLabel, gx + icoR * 2.0f + 8.0f, curY + (btnH - 10.8f) * 0.5f, 10.8f,
                    brR, brG, brB, 1.0f
                );
            }
        }

        curY += 42.0f;

        // "Randomize seed on New Deal" toggle
        const float checkSize = 18.0f;
        const float checkX = contentX + 16.0f;
        r.drawRoundedRect(checkX, curY, checkSize, checkSize, 3.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
        r.drawRoundedRectOutline(checkX, curY, checkSize, checkSize, 3.0f,
                                 isClockwork ? cpal.brassBrightR : pal.trimR,
                                 isClockwork ? cpal.brassBrightG : pal.trimG,
                                 isClockwork ? cpal.brassBrightB : pal.trimB, 0.80f, 1.2f, 4);
        if (tempSettings_.randomizeOnNewDeal) {
            eatsbits::ui::glyph::drawVectorText(r, "X", checkX + 5.0f, curY + 2.5f, 12.0f,
                                                isClockwork ? cpal.brassHighlightR : pal.accentR,
                                                isClockwork ? cpal.brassHighlightG : pal.accentG,
                                                isClockwork ? cpal.brassHighlightB : pal.accentB, 1.0f);
        }
        eatsbits::ui::glyph::drawVectorText(r, tr("settings.toggle.auto_randomize", "Auto-randomize seed on every 'New Deal' action"), checkX + 26.0f, curY + 4.0f, 11.5f, 0.92f, 0.90f, 0.85f, 1.0f);

        curY += 28.0f;

        // "Guarantee Solvable Deals" toggle
        r.drawRoundedRect(checkX, curY, checkSize, checkSize, 3.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
        r.drawRoundedRectOutline(checkX, curY, checkSize, checkSize, 3.0f,
                                 isClockwork ? cpal.brassBrightR : pal.trimR,
                                 isClockwork ? cpal.brassBrightG : pal.trimG,
                                 isClockwork ? cpal.brassBrightB : pal.trimB, 0.80f, 1.2f, 4);
        if (tempSettings_.guaranteeSolvable) {
            eatsbits::ui::glyph::drawVectorText(r, "X", checkX + 5.0f, curY + 2.5f, 12.0f,
                                                isClockwork ? cpal.brassHighlightR : pal.accentR,
                                                isClockwork ? cpal.brassHighlightG : pal.accentG,
                                                isClockwork ? cpal.brassHighlightB : pal.accentB, 1.0f);
        }
        eatsbits::ui::glyph::drawVectorText(r, tr("settings.toggle.guarantee_solvable", "Guarantee solvable deals (analyzes deal before starting)"), checkX + 26.0f, curY + 4.0f, 11.5f, 0.92f, 0.90f, 0.85f, 1.0f);

        curY += 34.0f;

        // "GAME LIBRARY & FAVORITES" section
        drawSectionHeader(std::string(tr("settings.section.library_favs", "GAME LIBRARY & FAVORITE GAMES")).c_str());

        const float libBtnW = std::min(220.0f, contentW - 32.0f);
        const float libBtnH = 30.0f;
        const float libBtnX = contentX + 16.0f;
        bool libHov = (mouseX >= libBtnX && mouseX <= libBtnX + libBtnW && mouseY >= curY && mouseY <= curY + libBtnH);
        const std::string browseAllStr(tr("settings.btn.browse_games", "BROWSE ALL GAMES..."));

        if (isClockwork) {
            clockwork_ui::drawBrassButton(r, libBtnX, curY, libBtnW, libBtnH, 4.0f, browseAllStr.c_str(), libHov, false, 11.5f);
        } else {
            r.drawRoundedRect(libBtnX, curY, libBtnW, libBtnH, 4.0f,
                              pal.woodR0 + 0.08f + (libHov ? 0.10f : 0.0f),
                              pal.woodG0 + 0.06f + (libHov ? 0.08f : 0.0f),
                              pal.woodB0 + 0.04f + (libHov ? 0.06f : 0.0f), 0.96f, 4);
            r.drawRoundedRectOutline(libBtnX, curY, libBtnW, libBtnH, 4.0f,
                                     libHov ? pal.accentR : pal.trimR,
                                     libHov ? pal.accentG : pal.trimG,
                                     libHov ? pal.accentB : pal.trimB, 0.90f, 1.3f, 4);
            float libTxtW = eatsbits::ui::glyph::getVectorTextWidth(11.5f, browseAllStr.c_str());
            eatsbits::ui::glyph::drawVectorText(r, browseAllStr.c_str(), libBtnX + (libBtnW - libTxtW) * 0.5f, curY + 9.0f, 11.5f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
        }

        const auto* activeDef = !activeGameId_.empty()
            ? GameRegistry::instance().findById(activeGameId_)
            : GameRegistry::instance().findByVariant(tempSettings_.variant);
        float activeTextX = libBtnX + libBtnW + 14.0f;
        if (activeDef) {
            vector_icon::drawGameLayoutIcon(
                r, *activeDef,
                activeTextX, curY + 3.0f, 32.0f, 24.0f,
                isClockwork ? cpal.brassBrightR : pal.accentR,
                isClockwork ? cpal.brassBrightG : pal.accentG,
                isClockwork ? cpal.brassBrightB : pal.accentB,
                isClockwork ? cpal.brassHighlightR : pal.trimR,
                isClockwork ? cpal.brassHighlightG : pal.trimG,
                isClockwork ? cpal.brassHighlightB : pal.trimB,
                1.0f, false
            );
            activeTextX += 40.0f;
        }
        const std::string fallbackActive = !activeGameName_.empty() ? activeGameName_ : (activeDef ? activeDef->name : "Klondike (Draw 1)");
        const std::string activeIdForTr = !activeGameId_.empty() ? activeGameId_ : (activeDef ? activeDef->id : std::string("klondike_draw_1"));
        std::string activeLabel(I18n::instance().trGameName(activeIdForTr, fallbackActive));
        eatsbits::ui::glyph::drawVectorText(r, activeLabel.c_str(), activeTextX, curY + 9.0f, 10.8f, 0.92f, 0.89f, 0.82f, 0.98f);

        curY += libBtnH + 12.0f;

        // Sleek grid of favorited games (up to 6) with per-game layout icons
        const auto& favIds = SettingsManager::instance().settings().favorites;
        std::vector<const SolitaireGameDef*> favDefs;
        favDefs.reserve(6);
        for (const auto& id : favIds) {
            if (const auto* def = GameRegistry::instance().findById(id)) {
                favDefs.push_back(def);
                if (favDefs.size() >= 6) break;
            }
        }

        if (favDefs.empty()) {
            eatsbits::ui::glyph::drawVectorText(
                r, tr("settings.favs.empty", "No favorite games pinned yet. Star games in Browse All Games!"),
                contentX + 16.0f, curY + 6.0f, 10.5f, 0.72f, 0.70f, 0.65f, 0.85f
            );
        } else {
            const float favBtnW = (contentW - 48.0f) * 0.5f;
            const float favBtnH = 36.0f;
            const float iconW = 32.0f;
            const float iconH = 24.0f;
            for (size_t i = 0; i < favDefs.size(); ++i) {
                const auto* def = favDefs[i];
                float fx = contentX + 16.0f + (static_cast<int>(i % 2) * (favBtnW + 16.0f));
                float fy = curY + static_cast<int>(i / 2) * (favBtnH + 8.0f);
                bool isSel = !activeGameId_.empty()
                    ? (def->id == activeGameId_)
                    : (def->nativeVariant == tempSettings_.variant);
                bool fHov = (mouseX >= fx && mouseX <= fx + favBtnW && mouseY >= fy && mouseY <= fy + favBtnH);

                if (isClockwork) {
                    clockwork_ui::drawPewterButton(r, fx, fy, favBtnW, favBtnH, 4.0f, "", fHov, isSel, 10.5f);
                } else {
                    r.drawRoundedRect(fx, fy, favBtnW, favBtnH, 4.0f,
                                      isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (fHov ? 0.06f : 0.0f)),
                                      pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(fx, fy, favBtnW, favBtnH, 4.0f,
                                             isSel ? pal.accentR : pal.trimR,
                                             isSel ? pal.accentG : pal.trimG,
                                             isSel ? pal.accentB : pal.trimB,
                                             isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                }

                // Per-game miniature tabletop layout icon
                const float ix = fx + 7.0f;
                const float iy = fy + (favBtnH - iconH) * 0.5f;
                vector_icon::drawGameLayoutIcon(
                    r, *def,
                    ix, iy, iconW, iconH,
                    isSel ? (isClockwork ? cpal.furnaceAmberR : pal.accentR) : (isClockwork ? cpal.brassBrightR : pal.accentR),
                    isSel ? (isClockwork ? cpal.furnaceAmberG : pal.accentG) : (isClockwork ? cpal.brassBrightG : pal.accentG),
                    isSel ? (isClockwork ? cpal.furnaceAmberB : pal.accentB) : (isClockwork ? cpal.brassBrightB : pal.accentB),
                    isClockwork ? cpal.brassHighlightR : pal.trimR,
                    isClockwork ? cpal.brassHighlightG : pal.trimG,
                    isClockwork ? cpal.brassHighlightB : pal.trimB,
                    1.0f, false
                );

                // Left-aligned truncated game name beside layout icon
                const float textX = ix + iconW + 9.0f;
                const float maxTextW = std::max(24.0f, (fx + favBtnW - 10.0f) - textX);
                std::string label = def->name;
                if (eatsbits::ui::glyph::getVectorTextWidth(10.5f, label.c_str()) > maxTextW) {
                    while (label.size() > 1 &&
                           eatsbits::ui::glyph::getVectorTextWidth(10.5f, (label + "...").c_str()) > maxTextW) {
                        label.pop_back();
                    }
                    label += "...";
                }
                const float tr = isSel ? (isClockwork ? cpal.brassHighlightR : pal.accentR) : 0.94f;
                const float tg = isSel ? (isClockwork ? cpal.brassHighlightG : pal.accentG) : 0.90f;
                const float tb = isSel ? (isClockwork ? cpal.brassHighlightB : pal.accentB) : 0.82f;
                eatsbits::ui::glyph::drawVectorText(r, label.c_str(), textX, fy + (favBtnH - 10.5f) * 0.5f, 10.5f,
                                                    tr, tg, tb, 1.0f);
            }
        }
        float favEndY = curY + 24.0f;
        if (!favDefs.empty()) {
            const float favBtnH = 36.0f;
            int rows = static_cast<int>((favDefs.size() + 1) / 2);
            favEndY = curY + rows * (favBtnH + 8.0f);
        }
        curY = favEndY + 10.0f;

        drawAdvancedDrawer(std::string(tr("settings.adv.game", "ADVANCED: AUTO-PLAY & PROFILES")).c_str(), advGameOpen_, HitAdvGame);
        if (advGameOpen_) {
        // "AUTO-PLAY & AUTO-FINISH PROFILES" section
        drawSectionHeader(std::string(tr("settings.section.autoplay_profiles", "AUTO-PLAY & AUTO-FINISH PROFILES")).c_str());
        {
            const float rowX = contentX + 16.0f;
            const float rowW = contentW - 36.0f;
            const float cbSz = 18.0f;

            // Global Auto-Finish toggle
            r.drawRoundedRect(rowX, curY, cbSz, cbSz, 3.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
            r.drawRoundedRectOutline(rowX, curY, cbSz, cbSz, 3.0f,
                                     isClockwork ? cpal.brassBrightR : pal.trimR,
                                     isClockwork ? cpal.brassBrightG : pal.trimG,
                                     isClockwork ? cpal.brassBrightB : pal.trimB, 0.80f, 1.2f, 4);
            if (tempSettings_.autoFinish) {
                eatsbits::ui::glyph::drawVectorText(r, "X", rowX + 5.0f, curY + 2.5f, 12.0f,
                                                    isClockwork ? cpal.brassHighlightR : pal.accentR,
                                                    isClockwork ? cpal.brassHighlightG : pal.accentG,
                                                    isClockwork ? cpal.brassHighlightB : pal.accentB, 1.0f);
            }
            eatsbits::ui::glyph::drawVectorText(
                r, tr("settings.toggle.auto_finish", "Auto-move safe cards to foundations & auto-finish (tap to stop)"),
                rowX + 26.0f, curY + 4.0f, 11.2f, 0.92f, 0.90f, 0.85f, 1.0f
            );
            curY += 28.0f;

            // Connected 5-tab folder container for per-mode Auto-Play profiles
            const float ctxTabGap = 3.0f;
            const float ctxTabH = 26.0f;
            const float ctxTabW = (rowW - ctxTabGap * 4.0f) / 5.0f;
            const float ctxTabBarY = curY;
            const float panelX = rowX;
            const float panelY = ctxTabBarY + ctxTabH;
            const float panelW = rowW;
            const float padX = 12.0f;
            const float padTop = 12.0f;
            const float spdBtnH = 24.0f;
            const float itemStepY = 25.0f;
            const float panelH = padTop + spdBtnH + 14.0f + 4.0f * itemStepY + 6.0f;

            const float bodyTopR = isClockwork ? (cpal.chassisDarkR + 0.055f) : (pal.woodR0 + 0.075f);
            const float bodyTopG = isClockwork ? (cpal.chassisDarkG + 0.050f) : (pal.woodG0 + 0.055f);
            const float bodyTopB = isClockwork ? (cpal.chassisDarkB + 0.045f) : (pal.woodB0 + 0.040f);
            const float bodyBotR = isClockwork ? (cpal.chassisDarkR + 0.015f) : (pal.woodR1 + 0.025f);
            const float bodyBotG = isClockwork ? (cpal.chassisDarkG + 0.012f) : (pal.woodG1 + 0.020f);
            const float bodyBotB = isClockwork ? (cpal.chassisDarkB + 0.010f) : (pal.woodB1 + 0.015f);

            // Pass 1: Inactive folder tabs tucked behind the panel's top seam
            for (size_t i = 0; i < kAutoPlayContextCount; ++i) {
                const AutoPlayContext ctx = static_cast<AutoPlayContext>(i);
                if (selectedAutoPlayCtx_ == ctx) continue;
                const float bx = rowX + static_cast<float>(i) * (ctxTabW + ctxTabGap);
                const float ty = ctxTabBarY + 2.5f;
                const float th = ctxTabH - 2.5f + 4.0f; // slight tuck behind panel top border
                const bool bHov = mouseInContent && (mouseX >= bx && mouseX <= bx + ctxTabW && mouseY >= ctxTabBarY && mouseY <= ctxTabBarY + ctxTabH);
                const char* lbl = autoPlayContextLabel(ctx);
                if (isClockwork) {
                    r.drawRoundedRectGradient(
                        bx, ty, ctxTabW, th, 5.0f,
                        cpal.chassisDarkR + (bHov ? 0.07f : 0.01f),
                        cpal.chassisDarkG + (bHov ? 0.06f : 0.01f),
                        cpal.chassisDarkB + (bHov ? 0.05f : 0.01f),
                        cpal.chassisDarkR * 0.85f, cpal.chassisDarkG * 0.85f, cpal.chassisDarkB * 0.85f,
                        0.95f, 4
                    );
                    r.drawRoundedRectOutline(
                        bx, ty, ctxTabW, th, 5.0f,
                        cpal.brassMidR, cpal.brassMidG, cpal.brassMidB,
                        bHov ? 0.85f : 0.42f, bHov ? 1.3f : 1.0f, 4
                    );
                    const float tw = eatsbits::ui::glyph::getVectorTextWidth(8.6f, lbl);
                    eatsbits::ui::glyph::drawVectorText(
                        r, lbl, bx + (ctxTabW - tw) * 0.5f, ty + 7.0f, 8.6f,
                        bHov ? cpal.brassHighlightR : cpal.brassMidR,
                        bHov ? cpal.brassHighlightG : cpal.brassMidG,
                        bHov ? cpal.brassHighlightB : cpal.brassMidB,
                        bHov ? 0.98f : 0.80f
                    );
                } else {
                    r.drawRoundedRect(
                        bx, ty, ctxTabW, th, 5.0f,
                        pal.woodR0 + (bHov ? 0.06f : 0.01f),
                        pal.woodG0 + (bHov ? 0.04f : 0.01f),
                        pal.woodB0 + (bHov ? 0.03f : 0.01f),
                        0.92f, 4
                    );
                    r.drawRoundedRectOutline(
                        bx, ty, ctxTabW, th, 5.0f,
                        pal.trimR, pal.trimG, pal.trimB,
                        bHov ? 0.78f : 0.42f, 1.0f, 4
                    );
                    const float tw = eatsbits::ui::glyph::getVectorTextWidth(8.6f, lbl);
                    eatsbits::ui::glyph::drawVectorText(
                        r, lbl, bx + (ctxTabW - tw) * 0.5f, ty + 7.0f, 8.6f,
                        0.82f, 0.80f, 0.74f, bHov ? 0.98f : 0.78f
                    );
                }
            }

            // Pass 2: Recessed tab content panel enclosing all per-mode options
            r.drawRoundedRectGradient(
                panelX, panelY, panelW, panelH, 5.0f,
                bodyTopR, bodyTopG, bodyTopB,
                bodyBotR, bodyBotG, bodyBotB,
                0.98f, 4
            );
            if (isClockwork) {
                r.drawRoundedRectOutline(
                    panelX, panelY, panelW, panelH, 5.0f,
                    cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB,
                    0.78f, 1.35f, 4
                );
                // Subtle corner rivets on bottom of the recessed folder card
                clockwork_ui::drawRivet(r, panelX + 7.0f, panelY + panelH - 7.0f, 1.8f, false, cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.75f);
                clockwork_ui::drawRivet(r, panelX + panelW - 7.0f, panelY + panelH - 7.0f, 1.8f, false, cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.75f);
            } else {
                r.drawRoundedRectOutline(
                    panelX, panelY, panelW, panelH, 5.0f,
                    pal.accentR, pal.accentG, pal.accentB,
                    0.68f, 1.25f, 4
                );
            }

            // Pass 3: Active folder tab fused cleanly into the top of the panel (no bottom seam)
            {
                const size_t selIdx = static_cast<size_t>(selectedAutoPlayCtx_);
                const float bx = rowX + static_cast<float>(selIdx) * (ctxTabW + ctxTabGap);
                const char* lbl = autoPlayContextLabel(selectedAutoPlayCtx_);

                // Fill tab body + seamless overlap into panel top
                r.drawRoundedRect(bx, ctxTabBarY, ctxTabW, ctxTabH + 4.0f, 5.0f, bodyTopR, bodyTopG, bodyTopB, 1.0f, 4);

                const float rimR = isClockwork ? cpal.furnaceAmberR : pal.accentR;
                const float rimG = isClockwork ? cpal.furnaceAmberG : pal.accentG;
                const float rimB = isClockwork ? cpal.furnaceAmberB : pal.accentB;
                // Left, top, and right borders of the active tab (open at bottom)
                r.drawLine(bx, ctxTabBarY + 4.0f, bx, panelY + 0.5f, rimR, rimG, rimB, 0.96f, 1.5f);
                r.drawLine(bx + ctxTabW, ctxTabBarY + 4.0f, bx + ctxTabW, panelY + 0.5f, rimR, rimG, rimB, 0.96f, 1.5f);
                if (isClockwork) {
                    clockwork_ui::drawPipe(r, bx + 2.0f, ctxTabBarY + 0.5f, bx + ctxTabW - 2.0f, ctxTabBarY + 0.5f, 3.6f, true, true);
                } else {
                    r.drawRect(bx + 1.0f, ctxTabBarY, ctxTabW - 2.0f, 2.6f, rimR, rimG, rimB, 0.98f);
                }

                // Erase the panel top border directly beneath the active tab so it merges cleanly
                r.drawRect(bx + 1.3f, panelY - 1.5f, ctxTabW - 2.6f, 4.5f, bodyTopR, bodyTopG, bodyTopB, 1.0f);

                const float tw = eatsbits::ui::glyph::getVectorTextWidth(8.8f, lbl);
                eatsbits::ui::glyph::drawVectorText(
                    r, lbl, bx + (ctxTabW - tw) * 0.5f, ctxTabBarY + 8.5f, 8.8f,
                    isClockwork ? cpal.furnaceCoreR : pal.accentR,
                    isClockwork ? cpal.furnaceCoreG : pal.accentG,
                    isClockwork ? cpal.furnaceCoreB : pal.accentB,
                    1.0f
                );
            }

            const float innerX = panelX + padX;
            const float innerW = panelW - padX * 2.0f;
            curY = panelY + padTop;

            const AutoPlayProfile& prof = tempSettings_.autoPlayProfile(selectedAutoPlayCtx_);

            // Speed pills + Reset Context button
            eatsbits::ui::glyph::drawVectorText(r, tr("settings.autoplay.speed", "SPEED:"), innerX, curY + 6.5f, 10.0f, 0.84f, 0.80f, 0.72f, 0.95f);
            const float spdStartX = innerX + 56.0f;
            const float spdBtnW = 48.0f;
            const float spdGap = 6.0f;
            for (int si = 0; si < 4; ++si) {
                const AutoPlaySpeed spVal = static_cast<AutoPlaySpeed>(si);
                const float bx = spdStartX + static_cast<float>(si) * (spdBtnW + spdGap);
                const bool isSel = (prof.speed == spVal);
                const bool bHov = mouseInContent && (mouseX >= bx && mouseX <= bx + spdBtnW && mouseY >= curY && mouseY <= curY + spdBtnH);
                const char* sLbl = autoPlaySpeedLabel(spVal);
                if (isClockwork) {
                    clockwork_ui::drawPewterButton(r, bx, curY, spdBtnW, spdBtnH, 4.0f, sLbl, bHov, isSel, 9.5f);
                } else {
                    r.drawRoundedRect(bx, curY, spdBtnW, spdBtnH, 4.0f,
                                      isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (bHov ? 0.06f : 0.0f)),
                                      pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(bx, curY, spdBtnW, spdBtnH, 4.0f,
                                             isSel ? pal.accentR : pal.trimR,
                                             isSel ? pal.accentG : pal.trimG,
                                             isSel ? pal.accentB : pal.trimB,
                                             isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                    float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, sLbl);
                    eatsbits::ui::glyph::drawVectorText(r, sLbl, bx + (spdBtnW - tw) * 0.5f, curY + 6.5f, 9.5f,
                                                        isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
                }
            }
            const float resetW = 104.0f;
            const float resetX = innerX + innerW - resetW;
            const bool resetHov = mouseInContent && (mouseX >= resetX && mouseX <= resetX + resetW && mouseY >= curY && mouseY <= curY + spdBtnH);
            const std::string resetCtxStr(tr("settings.autoplay.reset_ctx", "RESET CONTEXT"));
            if (isClockwork) {
                clockwork_ui::drawPewterButton(r, resetX, curY, resetW, spdBtnH, 4.0f, resetCtxStr.c_str(), resetHov, false, 8.8f);
            } else {
                r.drawRoundedRect(resetX, curY, resetW, spdBtnH, 4.0f, pal.woodR0 + 0.05f + (resetHov ? 0.07f : 0.0f), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(resetX, curY, resetW, spdBtnH, 4.0f, resetHov ? pal.accentR : pal.trimR, resetHov ? pal.accentG : pal.trimG, resetHov ? pal.accentB : pal.trimB, 0.80f, 1.1f, 4);
                float tw = eatsbits::ui::glyph::getVectorTextWidth(8.8f, resetCtxStr.c_str());
                eatsbits::ui::glyph::drawVectorText(r, resetCtxStr.c_str(), resetX + (resetW - tw) * 0.5f, curY + 6.8f, 8.8f, 0.90f, 0.86f, 0.78f, 1.0f);
            }
            curY += spdBtnH + 7.0f;

            // Subtle divider line separating speed controls from per-mode toggles
            r.drawLine(innerX, curY, innerX + innerW, curY,
                       isClockwork ? cpal.brassMidR : pal.trimR,
                       isClockwork ? cpal.brassMidG : pal.trimG,
                       isClockwork ? cpal.brassMidB : pal.trimB,
                       0.30f, 1.0f);
            curY += 7.0f;

            // 2-column grid of per-context FX & UI toggles (8 items = 4 rows)
            struct ProfileToggleItem {
                std::string label;
                bool checked;
                bool dimmed;
            };
            const ProfileToggleItem items[8] = {
                { std::string(tr("settings.autoplay.fx_enabled", "Visual FX Enabled")),  prof.fxEnabled,        false },
                { std::string(tr("settings.autoplay.zoom_pan", "Camera Zoom / Pan")),    prof.fxZoomPan,        !prof.fxEnabled },
                { std::string(tr("settings.autoplay.card_outline", "Card Outline")),     prof.fxOutline,        !prof.fxEnabled },
                { std::string(tr("settings.autoplay.rule_notes", "Rule Notes")),         prof.fxRuleNotes,      !prof.fxEnabled },
                { std::string(tr("settings.autoplay.bg_dim", "Background Dim")),         prof.fxDim,            !prof.fxEnabled },
                { std::string(tr("settings.autoplay.move_trails", "Move Trails")),       prof.showMoveTrails,   false },
                { std::string(tr("settings.autoplay.move_particles", "Move Particles")), prof.fxParticles,      !prof.fxEnabled },
                { std::string(tr("settings.autoplay.transport_bar", "Transport Bar")),   prof.showTransportBar, false }
            };
            const float colW = (innerW - 16.0f) * 0.5f;
            for (int i = 0; i < 8; ++i) {
                const float ix = innerX + static_cast<float>(i % 2) * (colW + 16.0f);
                const float iy = curY + static_cast<float>(i / 2) * itemStepY;
                const float alpha = items[i].dimmed ? 0.45f : 1.0f;
                r.drawRoundedRect(ix, iy, 16.0f, 16.0f, 3.0f, 0.10f, 0.09f, 0.08f, 0.95f * alpha, 4);
                r.drawRoundedRectOutline(ix, iy, 16.0f, 16.0f, 3.0f,
                                         isClockwork ? cpal.brassBrightR : pal.trimR,
                                         isClockwork ? cpal.brassBrightG : pal.trimG,
                                         isClockwork ? cpal.brassBrightB : pal.trimB, 0.80f * alpha, 1.1f, 4);
                if (items[i].checked) {
                    eatsbits::ui::glyph::drawVectorText(r, "X", ix + 4.2f, iy + 2.0f, 11.0f,
                                                        isClockwork ? cpal.brassHighlightR : pal.accentR,
                                                        isClockwork ? cpal.brassHighlightG : pal.accentG,
                                                        isClockwork ? cpal.brassHighlightB : pal.accentB, alpha);
                }
                eatsbits::ui::glyph::drawVectorText(r, items[i].label, ix + 23.0f, iy + 3.0f, 10.6f,
                                                    0.92f, 0.90f, 0.85f, alpha);
            }
            curY = panelY + panelH + 10.0f;
        }
        }
        const float scrollY = contentScroller_.offset();
        const float totalBottom = curY + 12.0f + scrollY;
        contentScroller_.setBounds(totalBottom - contentY, contentH);
        if (contentScroller_.maxOffset() > 1.0f) {
            const float sbTrackY = contentY + 8.0f;
            const float sbTrackH = contentH - 16.0f;
            float thumbY = sbTrackY;
            float thumbH = 22.0f;
            contentScroller_.computeThumb(sbTrackY, sbTrackH, thumbY, thumbH);
            themeSbTrackY_ = sbTrackY;
            themeSbTrackH_ = sbTrackH;
            themeSbThumbH_ = thumbH;
            const bool sbHov = (mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                                mouseY >= sbTrackY && mouseY <= sbTrackY + sbTrackH) || draggingThemeScrollbar_;
            const float activeAlpha = sbHov ? 1.0f : std::max(0.30f, contentScroller_.indicatorAlpha());
            const float sbW = sbHov ? 7.0f : 5.0f;
            const float sbX = contentX + contentW - sbW - 4.0f;
            r.drawRoundedRect(sbX, sbTrackY, sbW, sbTrackH, sbW * 0.5f, 0.08f, 0.07f, 0.06f, (sbHov ? 0.65f : 0.45f) * activeAlpha, 2);
            r.drawRoundedRect(sbX, thumbY, sbW, thumbH, sbW * 0.5f,
                              isClockwork ? cpal.brassBrightR : pal.accentR,
                              isClockwork ? cpal.brassBrightG : pal.accentG,
                              isClockwork ? cpal.brassBrightB : pal.accentB, (sbHov ? 0.95f : 0.85f) * activeAlpha, 2);
        }
    } else if (currentTab_ == 1) {
        // --- TAB 1: GRAPHICAL DECK & CARD BACK GALLERY + PHYSICAL FINISHES ---
        auto scissor = r.makeScissorScope(contentX + 2.0f, contentY + 2.0f, contentW - 4.0f, contentH - 4.0f);
        const bool mouseInContent = (mouseX >= contentX && mouseX <= contentX + contentW && mouseY >= contentY && mouseY <= contentY + contentH);
        curY -= contentScroller_.offset();

        const float rowX = contentX + 16.0f;
        const float rowW = contentW - 36.0f;
        const float rowH = 28.0f;
        const float btnW = 32.0f;
        const float rowGap = 5.0f;
        const float labelX = rowX + btnW + 6.0f;
        const float labelW = rowW - 2.0f * (btnW + 6.0f);
        const float nextX = rowX + rowW - btnW;

        auto drawStepper = [&](const std::string& text, bool showDropdownHint = true) {
            bool prevHov = mouseInContent && (mouseX >= rowX && mouseX <= rowX + btnW && mouseY >= curY && mouseY <= curY + rowH);
            bool nextHov = mouseInContent && (mouseX >= nextX && mouseX <= nextX + btnW && mouseY >= curY && mouseY <= curY + rowH);
            bool centerHov = mouseInContent && (mouseX >= labelX && mouseX <= labelX + labelW && mouseY >= curY && mouseY <= curY + rowH);

            if (isClockwork) {
                clockwork_ui::drawStepperBar(r, rowX, curY, rowW, rowH, text, prevHov, nextHov, centerHov, showDropdownHint);
                return;
            }

            // Left [ < ] button
            r.drawRoundedRect(rowX, curY, btnW, rowH, 4.0f,
                              pal.woodR0 + 0.05f + (prevHov ? 0.08f : 0.0f),
                              pal.woodG0 + 0.04f + (prevHov ? 0.06f : 0.0f),
                              pal.woodB0 + 0.03f + (prevHov ? 0.05f : 0.0f),
                              0.95f, 4);
            r.drawRoundedRectOutline(rowX, curY, btnW, rowH, 4.0f,
                                     prevHov ? pal.accentR : pal.trimR,
                                     prevHov ? pal.accentG : pal.trimG,
                                     prevHov ? pal.accentB : pal.trimB,
                                     prevHov ? 1.0f : 0.65f, prevHov ? 1.4f : 1.1f, 4);
            float prevTxtW = eatsbits::ui::glyph::getVectorTextWidth(12.0f, "<");
            eatsbits::ui::glyph::drawVectorText(r, "<",
                                                rowX + (btnW - prevTxtW) * 0.5f,
                                                curY + (rowH - 12.0f) * 0.5f,
                                                12.0f,
                                                prevHov ? pal.accentR : 0.92f,
                                                prevHov ? pal.accentG : 0.88f,
                                                prevHov ? pal.accentB : 0.82f, 1.0f);

            // Center display box
            r.drawRoundedRect(labelX, curY, labelW, rowH, 4.0f,
                              pal.woodR0 + 0.07f + (centerHov ? 0.04f : 0.0f),
                              pal.woodG0 + 0.05f + (centerHov ? 0.03f : 0.0f),
                              pal.woodB0 + 0.04f + (centerHov ? 0.02f : 0.0f),
                              0.95f, 4);
            r.drawRoundedRectOutline(labelX, curY, labelW, rowH, 4.0f,
                                     centerHov ? pal.accentR : pal.trimR,
                                     centerHov ? pal.accentG : pal.trimG,
                                     centerHov ? pal.accentB : pal.trimB,
                                     centerHov ? 0.90f : 0.60f, centerHov ? 1.3f : 1.0f, 4);
            float labelTxtW = eatsbits::ui::glyph::getVectorTextWidth(11.0f, text);
            eatsbits::ui::glyph::drawVectorText(r, text.c_str(),
                                                labelX + (labelW - labelTxtW) * 0.5f,
                                                curY + (rowH - 11.0f) * 0.5f,
                                                11.0f,
                                                centerHov ? pal.accentR : 0.96f,
                                                centerHov ? pal.accentG : 0.93f,
                                                centerHov ? pal.accentB : 0.87f, 1.0f);
            if (showDropdownHint && labelW > 48.0f) {
                const float chevX = labelX + labelW - 11.0f;
                const float chevY = curY + rowH * 0.5f - 1.5f;
                r.drawLine(chevX - 3.0f, chevY, chevX, chevY + 3.0f, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
                r.drawLine(chevX, chevY + 3.0f, chevX + 3.0f, chevY, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
            }

            // Right [ > ] button
            r.drawRoundedRect(nextX, curY, btnW, rowH, 4.0f,
                              pal.woodR0 + 0.05f + (nextHov ? 0.08f : 0.0f),
                              pal.woodG0 + 0.04f + (nextHov ? 0.06f : 0.0f),
                              pal.woodB0 + 0.03f + (nextHov ? 0.05f : 0.0f),
                              0.95f, 4);
            r.drawRoundedRectOutline(nextX, curY, btnW, rowH, 4.0f,
                                     nextHov ? pal.accentR : pal.trimR,
                                     nextHov ? pal.accentG : pal.trimG,
                                     nextHov ? pal.accentB : pal.trimB,
                                     nextHov ? 1.0f : 0.65f, nextHov ? 1.4f : 1.1f, 4);
            float nextTxtW = eatsbits::ui::glyph::getVectorTextWidth(12.0f, ">");
            eatsbits::ui::glyph::drawVectorText(r, ">",
                                                nextX + (btnW - nextTxtW) * 0.5f,
                                                curY + (rowH - 12.0f) * 0.5f,
                                                12.0f,
                                                nextHov ? pal.accentR : 0.92f,
                                                nextHov ? pal.accentG : 0.88f,
                                                nextHov ? pal.accentB : 0.82f, 1.0f);
        };

        // 1. Centered Visual Deck & Card Back Showcase with Semi-Opaque Arrow Navigators
        auto& cache = CardTextureCache::instance();
        const auto& decks = cache.availableDecks();
        size_t dIdx = cache.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
        std::string deckName = (dIdx < decks.size()) ? decks[dIdx].name : std::string(CardTextureCache::deckThemeName(tempSettings_.deckTheme));
        std::string backName = cache.getCardBackDisplayName(tempSettings_.cardBackId);

        const DeckShowcaseLayout sc = computeDeckShowcaseLayout(contentX, contentW, curY);

        float cornerR = 24.0f;
        switch (tempSettings_.cardCorners) {
            case CardCornerStyle::Sharp:   cornerR = 0.0f; break;
            case CardCornerStyle::Vintage: cornerR = 8.0f; break;
            case CardCornerStyle::Round:   cornerR = 24.0f; break;
            case CardCornerStyle::Auto:
            default:
                cornerR = cache.deckCornerRadius();
                break;
        }
        const float effRu = cornerR / static_cast<float>(CardTextureCache::kDefaultCardW);
        const float previewRadius = std::max(0.0f, effRu * sc.deckCard.w);
        const float previewCond = static_cast<float>(tempSettings_.cardWear) + 10.0f * static_cast<float>(tempSettings_.cardStock);
        const float previewScratch = (tempSettings_.cardWear == CardWearLevel::Played) ? 0.0018f
                                   : (tempSettings_.cardWear == CardWearLevel::Vintage) ? 0.0035f : 0.0f;

        const bool deckPrevHov = mouseInContent && sc.deckPrev.contains(mouseX, mouseY);
        const bool deckNextHov = mouseInContent && sc.deckNext.contains(mouseX, mouseY);
        const bool backPrevHov = mouseInContent && sc.backPrev.contains(mouseX, mouseY);
        const bool backNextHov = mouseInContent && sc.backNext.contains(mouseX, mouseY);
        const bool deckCardHov = mouseInContent && sc.deckCard.contains(mouseX, mouseY) && !deckPrevHov && !deckNextHov;
        const bool backCardHov = mouseInContent && sc.backCard.contains(mouseX, mouseY) && !backPrevHov && !backNextHov;

        // Draw Deck Face sample (Queen of Spades)
        {
            const auto& c = sc.deckCard;
            eatsbits::ui::LightSource2D pLight{c.x + c.w * 0.5f, c.y - 60.0f, 300.0f};
            r.drawRectDropShadow(c.x, c.y, c.w, c.h, previewRadius, deckCardHov ? 10.0f : 7.0f, pLight, deckCardHov ? 0.65f : 0.50f);
            if (eatsbits::ui::isGpuBackend(r.getBackendType()) && cache.hasGpuAtlas()) {
                const auto& slotFront = cache.getPreviewFaceAtlasSlot();
                r.drawTexturedRoundedRectGpu(c.x, c.y, c.w, c.h, previewRadius,
                                             slotFront.u0, slotFront.v0, slotFront.u1, slotFront.v1,
                                             1.0f, 1.0f, 1.0f, 1.0f, previewScratch, previewCond);
            } else {
                const CardTexture* fTex = cache.getPreviewFaceTexture();
                if (fTex && !fTex->argb32.empty()) {
                    r.drawTexturedRoundedRect(c.x, c.y, c.w, c.h, previewRadius,
                                              fTex->argb32.data(), fTex->width, fTex->height, 1.0f);
                }
            }
            r.drawRoundedRectOutline(
                c.x, c.y, c.w, c.h, previewRadius,
                deckCardHov ? (isClockwork ? cpal.furnaceAmberR : pal.accentR) : 0.22f,
                deckCardHov ? (isClockwork ? cpal.furnaceAmberG : pal.accentG) : 0.20f,
                deckCardHov ? (isClockwork ? cpal.furnaceAmberB : pal.accentB) : 0.16f,
                deckCardHov ? 0.98f : 0.72f, deckCardHov ? 2.2f : 1.1f, 4
            );
        }

        // Draw Card Back sample
        {
            const auto& c = sc.backCard;
            eatsbits::ui::LightSource2D pLight{c.x + c.w * 0.5f, c.y - 60.0f, 300.0f};
            r.drawRectDropShadow(c.x, c.y, c.w, c.h, previewRadius, backCardHov ? 10.0f : 7.0f, pLight, backCardHov ? 0.65f : 0.50f);
            if (eatsbits::ui::isGpuBackend(r.getBackendType()) && cache.hasGpuAtlas()) {
                const auto& slotBack = cache.getBackAtlasSlot();
                r.drawTexturedRoundedRectGpu(c.x, c.y, c.w, c.h, previewRadius,
                                             slotBack.u0, slotBack.v0, slotBack.u1, slotBack.v1,
                                             1.0f, 1.0f, 1.0f, 1.0f, previewScratch, previewCond);
            } else {
                const CardTexture* bTex = cache.getCardBackTexture();
                if (bTex && !bTex->argb32.empty()) {
                    r.drawTexturedRoundedRect(c.x, c.y, c.w, c.h, previewRadius,
                                              bTex->argb32.data(), bTex->width, bTex->height, 1.0f);
                }
            }
            r.drawRoundedRectOutline(
                c.x, c.y, c.w, c.h, previewRadius,
                backCardHov ? (isClockwork ? cpal.furnaceAmberR : pal.accentR) : 0.22f,
                backCardHov ? (isClockwork ? cpal.furnaceAmberG : pal.accentG) : 0.20f,
                backCardHov ? (isClockwork ? cpal.furnaceAmberB : pal.accentB) : 0.16f,
                backCardHov ? 0.98f : 0.72f, backCardHov ? 2.2f : 1.1f, 4
            );
        }

        // Semi-opaque arrow navigators overlaid slightly on the left/right edges of each sample
        auto drawOverlayArrow = [&](const UiBox& box, int dir, bool hov) {
            const float bgA = hov ? 0.92f : 0.68f;
            const float rad = std::min(6.0f, box.w * 0.38f);
            r.drawRoundedRect(box.x, box.y, box.w, box.h, rad, 0.06f, 0.055f, 0.05f, bgA, 4);
            r.drawRoundedRectOutline(
                box.x, box.y, box.w, box.h, rad,
                hov ? (isClockwork ? cpal.furnaceAmberR : pal.accentR) : (isClockwork ? cpal.brassMidR : pal.trimR),
                hov ? (isClockwork ? cpal.furnaceAmberG : pal.accentG) : (isClockwork ? cpal.brassMidG : pal.trimG),
                hov ? (isClockwork ? cpal.furnaceAmberB : pal.accentB) : (isClockwork ? cpal.brassMidB : pal.trimB),
                hov ? 0.96f : 0.58f, hov ? 1.5f : 1.0f, 4
            );
            vector_icon::drawChevron(
                r, box.x + box.w * 0.5f, box.y + box.h * 0.5f, 5.2f, dir,
                hov ? (isClockwork ? cpal.furnaceCoreR : pal.accentR) : (isClockwork ? cpal.brassHighlightR : 0.94f),
                hov ? (isClockwork ? cpal.furnaceCoreG : pal.accentG) : (isClockwork ? cpal.brassHighlightG : 0.90f),
                hov ? (isClockwork ? cpal.furnaceCoreB : pal.accentB) : (isClockwork ? cpal.brassHighlightB : 0.84f),
                hov ? 1.0f : 0.88f, 1.9f
            );
        };

        drawOverlayArrow(sc.deckPrev, 0, deckPrevHov);
        drawOverlayArrow(sc.deckNext, 1, deckNextHov);
        drawOverlayArrow(sc.backPrev, 0, backPrevHov);
        drawOverlayArrow(sc.backNext, 1, backNextHov);

        // Centered Deck & Card Back names directly beneath their samples
        auto drawSampleCaption = [&](const UiBox& card, const std::string& caption, bool hov) {
            std::string txt = caption;
            const float maxW = card.w + 42.0f;
            const float fSz = 10.2f;
            if (eatsbits::ui::glyph::getVectorTextWidth(fSz, txt.c_str()) > maxW) {
                while (txt.size() > 1 && eatsbits::ui::glyph::getVectorTextWidth(fSz, (txt + "...").c_str()) > maxW) {
                    txt.pop_back();
                }
                txt += "...";
            }
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(fSz, txt.c_str());
            eatsbits::ui::glyph::drawVectorText(
                r, txt.c_str(), card.x + (card.w - tw) * 0.5f, sc.nameY, fSz,
                hov ? (isClockwork ? cpal.furnaceAmberR : pal.accentR) : (isClockwork ? cpal.brassHighlightR : 0.95f),
                hov ? (isClockwork ? cpal.furnaceAmberG : pal.accentG) : (isClockwork ? cpal.brassHighlightG : 0.92f),
                hov ? (isClockwork ? cpal.furnaceAmberB : pal.accentB) : (isClockwork ? cpal.brassHighlightB : 0.85f),
                1.0f
            );
        };
        drawSampleCaption(sc.deckCard, deckName, deckCardHov);
        drawSampleCaption(sc.backCard, backName, backCardHov);

        curY = sc.nextCurY;

        // 2a. Custom Studio Card Back controls (Seed + Customize toggle shown by default; detailed layers expand on toggle)
        if (tempSettings_.cardBackId == "custom_studio") {
            const auto& cbCfg = tempSettings_.customCardBack;

            // Seed + Randomize (always exposed)
            drawStepper(trf("settings.deck.back_seed", "Back Seed (Roll): #{0}", {std::to_string(cbCfg.seed)}), false);
            curY += rowH + rowGap;

            // Expand/collapse toggle for detailed layer customization
            drawStepper(trf("settings.deck.customize_back", "Customize Back: {0}",
                            {showCustomBackDetails_ ? tr("common.on", "ON") : tr("common.off", "OFF")}), false);
            curY += rowH + rowGap;

            if (showCustomBackDetails_) {
                auto& bgSys = ProceduralBackgroundSystem::instance();
                const auto& themes = bgSys.availableThemes();
                const size_t bgIdx = bgSys.findThemeIndex(cbCfg.backgroundThemeId, TableThemeId::Count);
                const TableThemeDef* bgDef = bgSys.getThemeDef(bgIdx);
                if (!bgDef && !themes.empty()) bgDef = &themes[0];

                // Background Theme
                std::string bgName = bgDef ? bgDef->name : cbCfg.backgroundThemeId;
                drawStepper(trf("settings.deck.back_theme", "Back Theme: {0}", {bgName}));
                curY += rowH + rowGap;

                // Background Theme Sub-Option (if the selected theme defines options)
                if (bgDef && !bgDef->options.empty()) {
                    std::string optLabel = bgDef->optionLabel.empty() ? std::string(tr("settings.deck.variant", "Variant")) : bgDef->optionLabel;
                    size_t optIdx = 0;
                    for (size_t i = 0; i < bgDef->options.size(); ++i) {
                        if (bgDef->options[i].id == cbCfg.backgroundOptionId) { optIdx = i; break; }
                    }
                    drawStepper(optLabel + ": " + bgDef->options[optIdx].name);
                    curY += rowH + rowGap;
                }

                // Fill Style (Framed / Full Bleed)
                drawStepper(trf("settings.deck.back_fill", "Back Fill: {0}", {customBackFillStyleName(cbCfg.fillStyle)}));
                curY += rowH + rowGap;

                // Frame Style
                drawStepper(trf("settings.deck.back_frame", "Back Frame: {0}", {customBackFrameStyleName(cbCfg.frameStyle)}));
                curY += rowH + rowGap;

                // Trim Finish & Art Blend Mode
                if (cbCfg.frameStyle != CustomBackFrameStyle::None || cbCfg.centerArt != CustomBackCenterArt::None) {
                    drawStepper(trf("settings.deck.back_trim", "Back Trim: {0}", {customBackTrimFinishName(cbCfg.trimFinish)}));
                    curY += rowH + rowGap;

                    drawStepper(trf("settings.deck.art_blend", "Art Blend: {0}", {customBackBlendModeName(cbCfg.blendMode)}));
                    curY += rowH + rowGap;
                }

                // Center Art
                drawStepper(trf("settings.deck.center_art", "Center Art: {0}", {customBackCenterArtName(cbCfg.centerArt)}));
                curY += rowH + rowGap;

                // Center Art Mirrored (vertical mirror)
                if (cbCfg.centerArt != CustomBackCenterArt::None) {
                    drawStepper(trf("settings.deck.mirror_art", "Mirror Art: {0}",
                                    {cbCfg.centerArtMirrored ? tr("common.on", "ON") : tr("common.off", "OFF")}), false);
                    curY += rowH + rowGap;
                }
            }
        }

        // 2b. Animate Card Back (opt-in toggle when the selected card back supports live GPU animation)
        const bool showAnimateBack = CardTextureCache::instance().cardBackSupportsAnimation(tempSettings_.cardBackId);
        if (showAnimateBack) {
            std::string animStr = trf("settings.deck.animate_back", "Animate Back: {0}",
                                      {tempSettings_.animateCardBacks ? tr("common.on", "ON") : tr("common.off", "OFF")});
            drawStepper(animStr, false);
            curY += rowH + rowGap;
        }

        // 2b. Low-Poly Seed (when a low-poly deck or seeded card back is active)
        const bool deckUsesSeed = CardTextureCache::instance().deckSupportsSeed(
                                      tempSettings_.deckSlug, tempSettings_.deckTheme);
        const bool showSeedOption = deckUsesSeed ||
                                    CardTextureCache::instance().cardBackSupportsSeed(tempSettings_.cardBackId);
        if (showSeedOption) {
            std::string seedStr = trf("settings.deck.seed", "Deck Seed: {0}", {std::to_string(tempSettings_.lowPolySeed)});
            drawStepper(seedStr, false);
            curY += rowH + rowGap;
        }
        curY += 8.0f - rowGap;

        drawAdvancedDrawer(std::string(tr("settings.adv.deck", "ADVANCED: MATERIALS, WEAR & DEVIATION")).c_str(), advDeckOpen_, HitAdvDeck);
        if (!advDeckOpen_) {
            devTrackW_ = 0.0f;
        }
        if (advDeckOpen_) {
        // Section: Card Materials and Condition
        drawSectionHeader(std::string(tr("settings.section.card_materials", "Card Materials and Condition")).c_str());

        // 2b. Card Style Shader (replaces legacy Color selector)
        const auto cardStyles = PostFxSystem::instance().availableCardStyles();
        const PostFxDef* curStyleDef = PostFxSystem::instance().getCardStyleById(tempSettings_.cardStyleId);
        if (!curStyleDef && !cardStyles.empty()) curStyleDef = cardStyles[0];
        const std::string styleName = curStyleDef ? curStyleDef->name : std::string(tr("settings.none_off", "None (Off)"));
        std::string styleStr = trf("settings.deck.style", "Style: {0}", {styleName});
        drawStepper(styleStr);
        curY += rowH + rowGap;

        if (curStyleDef && !curStyleDef->options.empty()) {
            std::string optLabel = curStyleDef->optionLabel.empty() ? std::string(tr("settings.preset_word", "Preset")) : curStyleDef->optionLabel;
            size_t optIdx = 0;
            for (size_t i = 0; i < curStyleDef->options.size(); ++i) {
                if (curStyleDef->options[i].id == tempSettings_.cardStyleOption) { optIdx = i; break; }
            }
            drawStepper(optLabel + ": " + curStyleDef->options[optIdx].name);
            curY += rowH + rowGap;
        }

        // 2d. Animate Card Style (opt-in toggle when the selected card style supports live GPU animation)
        const bool showAnimateStyle = curStyleDef && curStyleDef->supportsAnimation;
        if (showAnimateStyle) {
            std::string animStyleStr = trf("settings.deck.animate_style", "Animate Style: {0}",
                                           {tempSettings_.animateCardStyles ? tr("common.on", "ON") : tr("common.off", "OFF")});
            drawStepper(animStyleStr, false);
            curY += rowH + rowGap;
        }

        // 3. Stock
        std::string stockStr = trf("settings.deck.stock", "Stock: {0}", {CardTextureCache::cardStockName(tempSettings_.cardStock)});
        drawStepper(stockStr);
        curY += rowH + rowGap;

        // 4. Wear
        std::string wearStr = trf("settings.deck.wear", "Wear: {0}", {CardTextureCache::cardWearLevelName(tempSettings_.cardWear)});
        drawStepper(wearStr);
        curY += rowH + rowGap;

        // 5. Corners
        std::string cornersStr = trf("settings.deck.corners", "Corners: {0}", {cornerStyleCleanName(tempSettings_.cardCorners)});
        drawStepper(cornersStr);
        curY += rowH + 8.0f;

        // Section: Card Deviation
        drawSectionHeader(std::string(tr("settings.section.card_deviation", "Card Deviation")).c_str());
        devTrackX_ = rowX;
        devTrackW_ = rowW - 116.0f;
        devTrackH_ = 28.0f;
        devTrackY_ = curY;

        int devPct = static_cast<int>(std::round(tempSettings_.cardDeviation * 100.0f));
        const float devBtnX = devTrackX_ + devTrackW_ + 12.0f;
        const float devBtnW = 104.0f;
        bool devBtnHov = (mouseX >= devBtnX && mouseX <= devBtnX + devBtnW && mouseY >= devTrackY_ && mouseY <= devTrackY_ + devTrackH_);
        const char* devBtnLabel = (tempSettings_.cardDeviation <= 0.005f) ? "PRESET 25%" : "ZERO 0%";

        if (isClockwork) {
            bool knobHovered = (mouseX >= devTrackX_ && mouseX <= devTrackX_ + devTrackW_ && mouseY >= devTrackY_ && mouseY <= devTrackY_ + devTrackH_);
            clockwork_ui::drawGlassSlider(r, devTrackX_, devTrackY_, devTrackW_, devTrackH_, tempSettings_.cardDeviation, nullptr, knobHovered, 0.0f);

            char devStr[80];
            if (tempSettings_.cardDeviation <= 0.005f) {
                std::snprintf(devStr, sizeof(devStr), "DEV: 0%% (NEAT)");
            } else {
                std::snprintf(devStr, sizeof(devStr), "DEV: %d%%", devPct);
            }
            eatsbits::ui::glyph::drawVectorText(r, devStr, devTrackX_ + 10.0f, devTrackY_ + 8.5f, 10.5f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);
            clockwork_ui::drawPewterButton(r, devBtnX, devTrackY_, devBtnW, devTrackH_, 4.0f, devBtnLabel, devBtnHov, false, 11.0f);
        } else {
            r.drawRoundedRect(devTrackX_, devTrackY_, devTrackW_, devTrackH_, 4.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
            r.drawRoundedRectOutline(devTrackX_, devTrackY_, devTrackW_, devTrackH_, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);

            float devFillW = (devTrackW_ - 4.0f) * tempSettings_.cardDeviation;
            if (devFillW > 0.0f) {
                r.drawRoundedRect(devTrackX_ + 2.0f, devTrackY_ + 2.0f, devFillW, devTrackH_ - 4.0f, 3.0f,
                                  pal.accentR * 0.8f, pal.accentG * 0.8f, pal.accentB * 0.8f, 0.90f, 3);
            }

            // Distinctive thumb indicator knob
            float thumbX = devTrackX_ + 2.0f + devFillW;
            r.drawRoundedRect(thumbX - 4.0f, devTrackY_ - 1.0f, 8.0f, devTrackH_ + 2.0f, 3.0f,
                              pal.accentR, pal.accentG, pal.accentB, 0.98f, 3);
            r.drawRoundedRectOutline(thumbX - 4.0f, devTrackY_ - 1.0f, 8.0f, devTrackH_ + 2.0f, 3.0f,
                                     pal.trimR, pal.trimG, pal.trimB, 0.90f, 1.0f, 3);

            char devStr[80];
            if (tempSettings_.cardDeviation <= 0.005f) {
                std::snprintf(devStr, sizeof(devStr), "DEV: 0%% (NEAT)");
            } else {
                std::snprintf(devStr, sizeof(devStr), "DEV: %d%%", devPct);
            }
            eatsbits::ui::glyph::drawVectorText(r, devStr, devTrackX_ + 8.0f, devTrackY_ + 8.5f, 10.5f, 0.98f, 0.95f, 0.88f, 1.0f);

            r.drawRoundedRect(devBtnX, devTrackY_, devBtnW, devTrackH_, 4.0f,
                              pal.woodR0 + 0.06f + (devBtnHov ? 0.08f : 0.0f), pal.woodG0 + 0.05f, pal.woodB0 + 0.04f, 0.95f, 4);
            r.drawRoundedRectOutline(devBtnX, devTrackY_, devBtnW, devTrackH_, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
            float devBtnTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, devBtnLabel);
            eatsbits::ui::glyph::drawVectorText(r, devBtnLabel, devBtnX + (devBtnW - devBtnTxtW) * 0.5f, devTrackY_ + 8.5f, 10.5f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
        }
        curY += devTrackH_ + 12.0f;
        }

        // Compute scrollable height for kinetic scroller
        const float scrollY = contentScroller_.offset();
        const float totalBottom = curY + 24.0f + scrollY;
        contentScroller_.setBounds(totalBottom - contentY, contentH);

        // Subtle vertical scrollbar indicator when content overflows
        if (contentScroller_.maxOffset() > 1.0f) {
            const float sbTrackY = contentY + 8.0f;
            const float sbTrackH = std::max(24.0f, contentH - 16.0f);
            float thumbY = sbTrackY;
            float thumbH = 24.0f;
            contentScroller_.computeThumb(sbTrackY, sbTrackH, thumbY, thumbH);

            themeSbTrackY_ = sbTrackY;
            themeSbTrackH_ = sbTrackH;
            themeSbThumbH_ = thumbH;

            const bool sbHov = (mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                                mouseY >= sbTrackY && mouseY <= sbTrackY + sbTrackH) || draggingThemeScrollbar_;
            const float activeAlpha = sbHov ? 1.0f : std::max(0.30f, contentScroller_.indicatorAlpha());
            const float sbW = sbHov ? 7.0f : 5.0f;
            const float sbX = contentX + contentW - sbW - 4.0f;
            r.drawRoundedRect(sbX, sbTrackY, sbW, sbTrackH, sbW * 0.5f, 0.08f, 0.07f, 0.06f, (sbHov ? 0.65f : 0.45f) * activeAlpha, 2);
            r.drawRoundedRect(sbX, thumbY, sbW, thumbH, sbW * 0.5f,
                              isClockwork ? cpal.brassBrightR : pal.accentR,
                              isClockwork ? cpal.brassBrightG : pal.accentG,
                              isClockwork ? cpal.brassBrightB : pal.accentB, (sbHov ? 0.95f : 0.85f) * activeAlpha, 2);
        }
    } else if (currentTab_ == 2) {
        // --- TAB 2: SCENE (Tabletop, Lighting & Atmosphere, Post-Processing) ---
        auto scissor = r.makeScissorScope(contentX + 2.0f, contentY + 2.0f, contentW - 4.0f, contentH - 4.0f);
        const bool mouseInContent = (mouseX >= contentX && mouseX <= contentX + contentW && mouseY >= contentY && mouseY <= contentY + contentH);
        const float startCurY = curY;
        curY -= contentScroller_.offset();

        const float rowX = contentX + 16.0f;
        const float rowW = contentW - 38.0f;
        const float rowH = 26.0f;
        const float btnW = 32.0f;
        const float rowGap = 5.0f;
        const float labelX = rowX + btnW + 6.0f;
        const float labelW = rowW - 2.0f * (btnW + 6.0f);
        const float nextX = rowX + rowW - btnW;

        auto drawSceneStepper = [&](const std::string& text) {
            bool prevHov = mouseInContent && (mouseX >= rowX && mouseX <= rowX + btnW && mouseY >= curY && mouseY <= curY + rowH);
            bool nextHov = mouseInContent && (mouseX >= nextX && mouseX <= nextX + btnW && mouseY >= curY && mouseY <= curY + rowH);
            bool centerHov = mouseInContent && (mouseX >= labelX && mouseX <= labelX + labelW && mouseY >= curY && mouseY <= curY + rowH);
            if (isClockwork) {
                clockwork_ui::drawStepperBar(r, rowX, curY, rowW, rowH, text, prevHov, nextHov, centerHov, true);
            } else {
                r.drawRoundedRect(rowX, curY, btnW, rowH, 4.0f, pal.woodR0 + 0.05f + (prevHov ? 0.08f : 0.0f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.95f, 4);
                r.drawRoundedRectOutline(rowX, curY, btnW, rowH, 4.0f, prevHov ? pal.accentR : pal.trimR, prevHov ? pal.accentG : pal.trimG, prevHov ? pal.accentB : pal.trimB, prevHov ? 1.0f : 0.65f, 1.1f, 4);
                eatsbits::ui::glyph::drawVectorText(r, "<", rowX + 11.0f, curY + 7.0f, 12.0f, prevHov ? pal.accentR : 0.92f, prevHov ? pal.accentG : 0.88f, prevHov ? pal.accentB : 0.82f, 1.0f);
                r.drawRoundedRect(labelX, curY, labelW, rowH, 4.0f, pal.woodR1 + 0.03f, pal.woodG1 + 0.03f, pal.woodB1 + 0.03f, 0.92f, 4);
                r.drawRoundedRectOutline(labelX, curY, labelW, rowH, 4.0f, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, centerHov ? 0.90f : 0.60f, 1.0f, 4);
                float tw = eatsbits::ui::glyph::getVectorTextWidth(11.0f, text);
                eatsbits::ui::glyph::drawVectorText(r, text.c_str(), labelX + (labelW - tw) * 0.5f, curY + 7.5f, 11.0f, centerHov ? pal.accentR : 0.96f, centerHov ? pal.accentG : 0.93f, centerHov ? pal.accentB : 0.87f, 1.0f);
                if (labelW > 48.0f) {
                    const float chevX = labelX + labelW - 11.0f;
                    const float chevY = curY + rowH * 0.5f - 1.5f;
                    r.drawLine(chevX - 3.0f, chevY, chevX, chevY + 3.0f, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
                    r.drawLine(chevX, chevY + 3.0f, chevX + 3.0f, chevY, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
                }
                r.drawRoundedRect(nextX, curY, btnW, rowH, 4.0f, pal.woodR0 + 0.05f + (nextHov ? 0.08f : 0.0f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.95f, 4);
                r.drawRoundedRectOutline(nextX, curY, btnW, rowH, 4.0f, nextHov ? pal.accentR : pal.trimR, nextHov ? pal.accentG : pal.trimG, nextHov ? pal.accentB : pal.trimB, nextHov ? 1.0f : 0.65f, 1.1f, 4);
                eatsbits::ui::glyph::drawVectorText(r, ">", nextX + 11.0f, curY + 7.0f, 12.0f, nextHov ? pal.accentR : 0.92f, nextHov ? pal.accentG : 0.88f, nextHov ? pal.accentB : 0.82f, 1.0f);
            }
        };

        auto drawSceneSlider = [&](float sx, float sy, float sw, float sh, float normVal, const char* label, float tickNorm = -1.0f) {
            bool hov = mouseInContent && (mouseX >= sx && mouseX <= sx + sw && mouseY >= sy && mouseY <= sy + sh);
            if (isClockwork) {
                clockwork_ui::drawGlassSlider(r, sx, sy, sw, sh, normVal, nullptr, hov, 0.0f);
                if (tickNorm >= 0.0f && tickNorm <= 1.0f) {
                    const float tx = sx + 2.0f + (sw - 4.0f) * tickNorm;
                    r.drawLine(tx, sy + 2.0f, tx, sy + sh - 2.0f, 1.0f, 0.95f, 0.80f, 0.45f, 1.1f);
                }
                eatsbits::ui::glyph::drawVectorText(r, label, sx + 10.0f, sy + (sh - 10.0f) * 0.5f, 10.0f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);
            } else {
                r.drawRoundedRect(sx, sy, sw, sh, 4.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
                r.drawRoundedRectOutline(sx, sy, sw, sh, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
                float fw = (sw - 4.0f) * std::clamp(normVal, 0.0f, 1.0f);
                if (fw > 0.0f) {
                    r.drawRoundedRect(sx + 2.0f, sy + 2.0f, fw, sh - 4.0f, 3.0f, pal.accentR * 0.8f, pal.accentG * 0.8f, pal.accentB * 0.8f, 0.90f, 3);
                }
                if (tickNorm >= 0.0f && tickNorm <= 1.0f) {
                    const float tx = sx + 2.0f + (sw - 4.0f) * tickNorm;
                    r.drawLine(tx, sy + 2.0f, tx, sy + sh - 2.0f, 1.0f, 0.96f, 0.86f, 0.45f, 1.1f);
                }
                eatsbits::ui::glyph::drawVectorText(r, label, sx + 10.0f, sy + (sh - 10.0f) * 0.5f, 10.0f, 0.98f, 0.95f, 0.88f, 1.0f);
            }
        };

        // 1. Tabletop & Environment
        drawSectionHeader(std::string(tr("settings.section.tabletop_env", "TABLETOP & ENVIRONMENT")).c_str());
        const auto& availableThemes = ProceduralBackgroundSystem::instance().availableThemes();
        size_t curThemeIdx = ProceduralBackgroundSystem::instance().findThemeIndex(tempSettings_.tableThemeSlug, tempSettings_.tableTheme);
        std::string themeTitle = (curThemeIdx < availableThemes.size()) ? availableThemes[curThemeIdx].name : SolitaireBoard::themeName(tempSettings_.tableTheme);
        drawSceneStepper(trf("settings.scene.table_theme", "Table Theme: {0}", {themeTitle}));
        curY += rowH + rowGap;

        const TableThemeDef* curThemeDef = (curThemeIdx < availableThemes.size()) ? &availableThemes[curThemeIdx] : nullptr;
        if (curThemeDef != nullptr && !curThemeDef->options.empty()) {
            std::string optLabel = curThemeDef->optionLabel.empty() ? "Option" : curThemeDef->optionLabel;
            size_t optIdx = 0;
            const auto& opts = curThemeDef->options;
            for (size_t i = 0; i < opts.size(); ++i) {
                if (opts[i].id == tempSettings_.tableThemeOption) { optIdx = i; break; }
            }
            drawSceneStepper(optLabel + ": " + opts[optIdx].name);
            curY += rowH + rowGap;
        }
        curY += 4.0f;

        const float sliderGap = 12.0f;
        const float halfW = (rowW - sliderGap) * 0.5f;
        const float padH = 92.0f;
        const float padW = std::floor(rowW * 0.44f);
        const float rightX = rowX + padW + sliderGap;
        const float rightW = rowW - padW - sliderGap;
        const float stackH = 26.0f;
        const float stackGap = 7.0f;

        drawAdvancedDrawer(std::string(tr("settings.adv.scene", "ADVANCED: OVERLAYS, LIGHTING & POST-FX")).c_str(), advSceneOpen_, HitAdvScene);
        if (!advSceneOpen_) {
            darkTrackW_ = 0.0f;
            lightStrTrackW_ = 0.0f;
        }
        if (advSceneOpen_) {
        // 1b. Tabletop Overlay (Etched Inlay / Horological Diagram Layer)
        drawSectionHeader(std::string(tr("settings.section.overlay", "TABLETOP OVERLAY")).c_str());
        static const char* kOverlayNames[6] = {
            "Off", "Clockwork Orrery", "Living Clockwork", "Celestial Astrolabe", "Corner Gear Train", "Steampunk Clock"
        };
        int ovPatIdx = std::clamp(static_cast<int>(tempSettings_.tableOverlayPattern), 0, 5);
        drawSceneStepper(trf("settings.scene.overlay_pattern", "Overlay Pattern: {0}", {kOverlayNames[ovPatIdx]}));
        curY += rowH + rowGap;

        if (tempSettings_.tableOverlayPattern != 0) {
            static const char* kOverlayFinishNames[6] = {
                "Auto Contrast", "Brass Foil", "Burnished Copper", "Silver Etch", "Chalk Blueprint", "Sepia Ink"
            };
            int ovFinIdx = std::clamp(static_cast<int>(tempSettings_.tableOverlayFinish), 0, 5);
            drawSceneStepper(trf("settings.scene.overlay_finish", "Overlay Finish: {0}", {kOverlayFinishNames[ovFinIdx]}));
            curY += rowH + rowGap;

            overlayPadX_ = rowX;
            overlayPadY_ = curY;
            overlayPadW_ = padW;
            overlayPadH_ = padH;
            const bool ovPadHov = mouseInContent && (mouseX >= overlayPadX_ && mouseX <= overlayPadX_ + overlayPadW_ &&
                                                     mouseY >= overlayPadY_ && mouseY <= overlayPadY_ + overlayPadH_);
            drawOverlayXyPad(overlayPadX_, overlayPadY_, overlayPadW_, overlayPadH_, ovPadHov, false);

            overlayOpacityTrackX_ = rightX;
            overlayOpacityTrackY_ = curY;
            overlayOpacityTrackW_ = rightW;
            overlayOpacityTrackH_ = stackH;
            char ovOpStr[48];
            std::snprintf(ovOpStr, sizeof(ovOpStr), "OVERLAY OPACITY: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlayOpacity * 100.0f)));
            drawSceneSlider(overlayOpacityTrackX_, overlayOpacityTrackY_, overlayOpacityTrackW_, overlayOpacityTrackH_, tempSettings_.tableOverlayOpacity, ovOpStr);

            overlayScaleTrackX_ = rightX;
            overlayScaleTrackY_ = curY + (stackH + stackGap);
            overlayScaleTrackW_ = rightW;
            overlayScaleTrackH_ = stackH;
            float ovScaleNorm = std::clamp((tempSettings_.tableOverlayScale - 0.40f) / 2.10f, 0.0f, 1.0f);
            char ovScaleStr[48];
            std::snprintf(ovScaleStr, sizeof(ovScaleStr), "OVERLAY SCALE: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlayScale * 100.0f)));
            drawSceneSlider(overlayScaleTrackX_, overlayScaleTrackY_, overlayScaleTrackW_, overlayScaleTrackH_, ovScaleNorm, ovScaleStr, (1.0f - 0.40f) / 2.10f);

            overlayRotTrackX_ = rightX;
            overlayRotTrackY_ = curY + (stackH + stackGap) * 2.0f;
            overlayRotTrackW_ = rightW;
            overlayRotTrackH_ = stackH;
            float ovRotNorm = std::clamp((tempSettings_.tableOverlayRotation + 180.0f) / 360.0f, 0.0f, 1.0f);
            char ovRotStr[48];
            int ovRotDeg = static_cast<int>(std::round(tempSettings_.tableOverlayRotation));
            if (ovRotDeg == 0) std::snprintf(ovRotStr, sizeof(ovRotStr), "OVERLAY ANGLE: 0 DEG");
            else std::snprintf(ovRotStr, sizeof(ovRotStr), "OVERLAY ANGLE: %+d DEG", ovRotDeg);
            drawSceneSlider(overlayRotTrackX_, overlayRotTrackY_, overlayRotTrackW_, overlayRotTrackH_, ovRotNorm, ovRotStr, 0.5f);
            curY += padH + rowGap;

            overlaySurfaceTrackX_ = rowX;
            overlaySurfaceTrackY_ = curY;
            overlaySurfaceTrackW_ = halfW;
            overlaySurfaceTrackH_ = 24.0f;
            char ovSurfStr[48];
            std::snprintf(ovSurfStr, sizeof(ovSurfStr), "SURFACE BLEND: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlaySurfaceBlend * 100.0f)));
            drawSceneSlider(overlaySurfaceTrackX_, overlaySurfaceTrackY_, overlaySurfaceTrackW_, overlaySurfaceTrackH_, tempSettings_.tableOverlaySurfaceBlend, ovSurfStr, 0.65f);

            overlayBlurTrackX_ = rowX + halfW + sliderGap;
            overlayBlurTrackY_ = curY;
            overlayBlurTrackW_ = halfW;
            overlayBlurTrackH_ = 24.0f;
            char ovBlurStr[48];
            std::snprintf(ovBlurStr, sizeof(ovBlurStr), "OVERLAY BLUR: %d%%", static_cast<int>(std::round(tempSettings_.tableOverlayBlur * 100.0f)));
            drawSceneSlider(overlayBlurTrackX_, overlayBlurTrackY_, overlayBlurTrackW_, overlayBlurTrackH_, tempSettings_.tableOverlayBlur, ovBlurStr, 0.25f);
            curY += 24.0f + rowGap;
        }
        curY += 4.0f;

        // 2. Lighting
        drawSectionHeader(std::string(tr("settings.section.lighting", "LIGHTING")).c_str());
        static const LightingPreset kMoodOrder[6] = {
            LightingPreset::StudioSteady,
            LightingPreset::MorningWindow,
            LightingPreset::GoldenHour,
            LightingPreset::Evening,
            LightingPreset::DarkNight,
            LightingPreset::CyberpunkNeon
        };
        static const char* kMoodLabels[6] = {
            "Studio Steady", "Morning Window", "Golden Hour", "Evening", "Dark Night", "Cyberpunk Neon"
        };
        const char* curMoodName = "Studio Steady";
        for (int i = 0; i < 6; ++i) {
            if (tempSettings_.lightingPreset == kMoodOrder[i]) {
                curMoodName = kMoodLabels[i];
                break;
            }
        }
        drawSceneStepper(trf("settings.scene.light_mood", "Light Mood: {0}", {curMoodName}));
        curY += rowH + rowGap;

        static const char* kLightColorNames[11] = {
            "From Mood", "Warm Tungsten", "Candle Amber", "Cool Moonlight",
            "Hot Pink", "Cyber Cyan", "Acid Green", "Electric Yellow",
            "Crimson", "Electric Violet", "Pure White"
        };
        int colIdx = std::clamp(static_cast<int>(tempSettings_.lightColorPreset), 0, 10);
        drawSceneStepper(trf("settings.scene.light_color", "Light Color: {0}", {kLightColorNames[colIdx]}));
        curY += rowH + rowGap;

        static const char* kPosNames[5] = { "Overhead", "Top-Left Window", "Top-Right Window", "Low Left Sun", "Custom" };
        int posIdx = std::clamp(static_cast<int>(tempSettings_.lightAngle), 0, 4);
        drawSceneStepper(trf("settings.scene.light_pos", "Light Position: {0}", {kPosNames[posIdx]}));
        curY += rowH + rowGap;

        // Light XY Trackpad (left) + Light Height / Strength / Flicker (right)
        lightPadX_ = rowX;
        lightPadY_ = curY;
        lightPadW_ = padW;
        lightPadH_ = padH;
        const bool lightPadHov = mouseInContent && (mouseX >= lightPadX_ && mouseX <= lightPadX_ + lightPadW_ &&
                                                    mouseY >= lightPadY_ && mouseY <= lightPadY_ + lightPadH_);
        drawLightXyPad(lightPadX_, lightPadY_, lightPadW_, lightPadH_, lightPadHov, false);

        lightHeightTrackX_ = rightX;
        lightHeightTrackY_ = curY;
        lightHeightTrackW_ = rightW;
        lightHeightTrackH_ = stackH;
        float heightNorm = std::clamp((tempSettings_.lightHeight - 160.0f) / 540.0f, 0.0f, 1.0f);
        char heightStr[48];
        std::snprintf(heightStr, sizeof(heightStr), "LIGHT HEIGHT: %d%%", static_cast<int>(std::round(heightNorm * 100.0f)));
        drawSceneSlider(lightHeightTrackX_, lightHeightTrackY_, lightHeightTrackW_, lightHeightTrackH_, heightNorm, heightStr);

        lightStrTrackX_ = rightX;
        lightStrTrackY_ = curY + (stackH + stackGap);
        lightStrTrackW_ = rightW;
        lightStrTrackH_ = stackH;
        float lightNorm = std::clamp(tempSettings_.lightStrength / 2.0f, 0.0f, 1.0f);
        char lightStr[48];
        std::snprintf(lightStr, sizeof(lightStr), "LIGHT STRENGTH: %d%%", static_cast<int>(std::round(tempSettings_.lightStrength * 100.0f)));
        drawSceneSlider(lightStrTrackX_, lightStrTrackY_, lightStrTrackW_, lightStrTrackH_, lightNorm, lightStr);

        lightFlickerTrackX_ = rightX;
        lightFlickerTrackY_ = curY + (stackH + stackGap) * 2.0f;
        lightFlickerTrackW_ = rightW;
        lightFlickerTrackH_ = stackH;
        static const char* kModSliderLabels[4] = { "LIGHT FLICKER", "PULSE DEPTH", "BLINK DEPTH", "GLITCH LEVEL" };
        int modIdx = std::clamp(static_cast<int>(tempSettings_.lightModulationMode), 0, 3);
        char flickerStr[48];
        std::snprintf(flickerStr, sizeof(flickerStr), "%s: %d%%", kModSliderLabels[modIdx], static_cast<int>(std::round(tempSettings_.lightFlicker * 100.0f)));
        drawSceneSlider(lightFlickerTrackX_, lightFlickerTrackY_, lightFlickerTrackW_, lightFlickerTrackH_, tempSettings_.lightFlicker, flickerStr);
        curY += padH + rowGap;

        static const char* kBehaviorNames[4] = { "Flicker", "Pulse (Breathing)", "Blink (Neon)", "Neon Glitch" };
        drawSceneStepper(trf("settings.scene.light_behavior", "Light Behavior: {0}", {kBehaviorNames[modIdx]}));
        curY += rowH + rowGap;

        static const char* kMotionNames[4] = { "Pendulum Sway", "Orbit", "Organic Wander", "Overhead Sweep" };
        int motIdx = std::clamp(static_cast<int>(tempSettings_.lightMotionMode), 0, 3);
        drawSceneStepper(trf("settings.scene.light_motion", "Light Motion: {0}", {kMotionNames[motIdx]}));
        curY += rowH + rowGap;

        // Motion/Sway Range & Speed side by side
        lightWaverTrackX_ = rowX;
        lightWaverTrackY_ = curY;
        lightWaverTrackW_ = halfW;
        lightWaverTrackH_ = 24.0f;
        char waverStr[48];
        std::snprintf(waverStr, sizeof(waverStr), "%s: %d%%", motIdx == 0 ? "SWAY RANGE" : "MOTION RANGE", static_cast<int>(std::round(tempSettings_.lightWaver * 100.0f)));
        drawSceneSlider(lightWaverTrackX_, lightWaverTrackY_, lightWaverTrackW_, lightWaverTrackH_, tempSettings_.lightWaver, waverStr);

        lightWaverSpeedTrackX_ = rowX + halfW + sliderGap;
        lightWaverSpeedTrackY_ = curY;
        lightWaverSpeedTrackW_ = halfW;
        lightWaverSpeedTrackH_ = 24.0f;
        char speedStr[48];
        std::snprintf(speedStr, sizeof(speedStr), "%s: %d%%", motIdx == 0 ? "SWAY SPEED" : "MOTION SPEED", static_cast<int>(std::round(tempSettings_.lightWaverSpeed * 100.0f)));
        drawSceneSlider(lightWaverSpeedTrackX_, lightWaverSpeedTrackY_, lightWaverSpeedTrackW_, lightWaverSpeedTrackH_, tempSettings_.lightWaverSpeed, speedStr);
        curY += 24.0f + 8.0f;

        // 3. Atmosphere
        drawSectionHeader(std::string(tr("settings.section.atmosphere", "ATMOSPHERE")).c_str());
        static const char* kGoboNames[static_cast<int>(ShadowGobo::Count)] = {
            "None (Open)", "Window Frame", "Venetian Blinds", "Tree Canopy",
            "Dungeon Grate", "Palm Fronds", "Rain on Glass", "Ceiling Fan",
            "Water Caustics", "Trellis Lattice", "Sheer Curtain", "Hanging Lamp",
            "Cathedral Rose", "Train Window", "Neon Atelier", "Transit Gantry"
        };
        constexpr int kGoboCount = static_cast<int>(ShadowGobo::Count);
        int goboIdx = std::clamp(static_cast<int>(tempSettings_.shadowGobo), 0, kGoboCount - 1);
        drawSceneStepper(trf("settings.scene.cast_shadows", "Cast Shadows: {0}", {kGoboNames[goboIdx]}));
        curY += rowH + rowGap;

        if (tempSettings_.shadowGobo != ShadowGobo::None) {
            // Shadow XY Trackpad (left) + Scale / Angle / Softness (right)
            goboPadX_ = rowX;
            goboPadY_ = curY;
            goboPadW_ = padW;
            goboPadH_ = padH;
            const bool goboPadHov = mouseInContent && (mouseX >= goboPadX_ && mouseX <= goboPadX_ + goboPadW_ &&
                                                       mouseY >= goboPadY_ && mouseY <= goboPadY_ + goboPadH_);
            drawGoboXyPad(goboPadX_, goboPadY_, goboPadW_, goboPadH_, goboPadHov, false);

            goboScaleTrackX_ = rightX;
            goboScaleTrackY_ = curY;
            goboScaleTrackW_ = rightW;
            goboScaleTrackH_ = stackH;
            float scaleNorm = std::clamp((tempSettings_.goboScale - 0.40f) / 2.10f, 0.0f, 1.0f);
            char scaleStr[48];
            std::snprintf(scaleStr, sizeof(scaleStr), "SHADOW SCALE: %d%%", static_cast<int>(std::round(tempSettings_.goboScale * 100.0f)));
            drawSceneSlider(goboScaleTrackX_, goboScaleTrackY_, goboScaleTrackW_, goboScaleTrackH_, scaleNorm, scaleStr, (1.0f - 0.40f) / 2.10f);

            goboRotTrackX_ = rightX;
            goboRotTrackY_ = curY + (stackH + stackGap);
            goboRotTrackW_ = rightW;
            goboRotTrackH_ = stackH;
            float rotNorm = std::clamp((tempSettings_.goboRotation + 180.0f) / 360.0f, 0.0f, 1.0f);
            char rotStr[48];
            int rotDeg = static_cast<int>(std::round(tempSettings_.goboRotation));
            if (rotDeg == 0) std::snprintf(rotStr, sizeof(rotStr), "SHADOW ANGLE: 0 DEG");
            else std::snprintf(rotStr, sizeof(rotStr), "SHADOW ANGLE: %+d DEG", rotDeg);
            drawSceneSlider(goboRotTrackX_, goboRotTrackY_, goboRotTrackW_, goboRotTrackH_, rotNorm, rotStr, 0.5f);

            goboSoftTrackX_ = rightX;
            goboSoftTrackY_ = curY + (stackH + stackGap) * 2.0f;
            goboSoftTrackW_ = rightW;
            goboSoftTrackH_ = stackH;
            float softNorm = std::clamp((tempSettings_.goboSoftness - 0.05f) / 0.95f, 0.0f, 1.0f);
            char softStr[48];
            std::snprintf(softStr, sizeof(softStr), "SHADOW SOFTNESS: %d%%", static_cast<int>(std::round(tempSettings_.goboSoftness * 100.0f)));
            drawSceneSlider(goboSoftTrackX_, goboSoftTrackY_, goboSoftTrackW_, goboSoftTrackH_, softNorm, softStr);
            curY += padH + rowGap;
        }

        // Scene Darkness & Clouds side by side
        darkTrackX_ = rowX;
        darkTrackY_ = curY;
        darkTrackW_ = halfW;
        darkTrackH_ = 24.0f;
        float darkNorm = std::clamp(tempSettings_.sceneDarkness / 0.85f, 0.0f, 1.0f);
        char darkStr[48];
        std::snprintf(darkStr, sizeof(darkStr), "SCENE DARKNESS: %d%%", static_cast<int>(std::round(tempSettings_.sceneDarkness * 100.0f)));
        drawSceneSlider(darkTrackX_, darkTrackY_, darkTrackW_, darkTrackH_, darkNorm, darkStr);

        cloudOpacityTrackX_ = rowX + halfW + sliderGap;
        cloudOpacityTrackY_ = curY;
        cloudOpacityTrackW_ = halfW;
        cloudOpacityTrackH_ = 24.0f;
        char cloudStr[48];
        std::snprintf(cloudStr, sizeof(cloudStr), "CLOUDS: %d%%", static_cast<int>(std::round(tempSettings_.cloudOpacity * 100.0f)));
        drawSceneSlider(cloudOpacityTrackX_, cloudOpacityTrackY_, cloudOpacityTrackW_, cloudOpacityTrackH_, tempSettings_.cloudOpacity, cloudStr);
        curY += 24.0f + rowGap;

        // Dust Motes (full width)
        dustMotesTrackX_ = rowX;
        dustMotesTrackY_ = curY;
        dustMotesTrackW_ = rowW;
        dustMotesTrackH_ = 24.0f;
        char dustStr[48];
        std::snprintf(dustStr, sizeof(dustStr), "DUST MOTES: %d%%", static_cast<int>(std::round(tempSettings_.dustMotesIntensity * 100.0f)));
        drawSceneSlider(dustMotesTrackX_, dustMotesTrackY_, dustMotesTrackW_, dustMotesTrackH_, tempSettings_.dustMotesIntensity, dustStr);
        curY += 24.0f + rowGap;

        // Rain & Snow side by side
        rainTrackX_ = rowX;
        rainTrackY_ = curY;
        rainTrackW_ = halfW;
        rainTrackH_ = 24.0f;
        char rainStr[48];
        std::snprintf(rainStr, sizeof(rainStr), "RAIN: %d%%", static_cast<int>(std::round(tempSettings_.rainIntensity * 100.0f)));
        drawSceneSlider(rainTrackX_, rainTrackY_, rainTrackW_, rainTrackH_, tempSettings_.rainIntensity, rainStr);

        snowTrackX_ = rowX + halfW + sliderGap;
        snowTrackY_ = curY;
        snowTrackW_ = halfW;
        snowTrackH_ = 24.0f;
        char snowStr[48];
        std::snprintf(snowStr, sizeof(snowStr), "SNOW: %d%%", static_cast<int>(std::round(tempSettings_.snowIntensity * 100.0f)));
        drawSceneSlider(snowTrackX_, snowTrackY_, snowTrackW_, snowTrackH_, tempSettings_.snowIntensity, snowStr);
        curY += 24.0f + 8.0f;

        // 4. Post-Processing
        drawSectionHeader(std::string(tr("settings.section.postfx", "POST-PROCESSING")).c_str());

        (void)PostFxSystem::instance().availableEffects();
        size_t curPfxIdx = PostFxSystem::instance().findEffectIndex(tempSettings_.postFxId);
        const PostFxDef* curPfxDef = PostFxSystem::instance().getEffectDef(curPfxIdx);
        std::string pfxTitle = curPfxDef ? curPfxDef->name : std::string(tr("settings.none_off", "None (Off)"));
        drawSceneStepper(trf("settings.scene.postfx", "Post-FX: {0}", {pfxTitle}));
        curY += rowH + rowGap;

        if (curPfxDef && !curPfxDef->options.empty()) {
            std::string optLabel = curPfxDef->optionLabel.empty() ? "Preset" : curPfxDef->optionLabel;
            size_t optIdx = 0;
            for (size_t i = 0; i < curPfxDef->options.size(); ++i) {
                if (curPfxDef->options[i].id == tempSettings_.postFxOption) { optIdx = i; break; }
            }
            drawSceneStepper(optLabel + ": " + curPfxDef->options[optIdx].name);
            curY += rowH + rowGap;
        }

        if (curPfxDef && curPfxDef->id != "none") {
            postFxTrackX_ = rowX;
            postFxTrackW_ = rowW - 82.0f;
            postFxTrackH_ = 24.0f;
            postFxTrackY_ = curY;
            const float peekBtnX = postFxTrackX_ + postFxTrackW_ + 6.0f;
            const float peekBtnW = 76.0f;
            bool peekHov = mouseInContent && (mouseX >= peekBtnX && mouseX <= peekBtnX + peekBtnW && mouseY >= postFxTrackY_ && mouseY <= postFxTrackY_ + postFxTrackH_);
            char pfxStr[48];
            std::snprintf(pfxStr, sizeof(pfxStr), "MIX: %d%%", static_cast<int>(std::round(tempSettings_.postFxIntensity * 100.0f)));
            drawSceneSlider(postFxTrackX_, postFxTrackY_, postFxTrackW_, postFxTrackH_, tempSettings_.postFxIntensity, pfxStr);
            if (isClockwork) {
                clockwork_ui::drawPewterButton(r, peekBtnX, postFxTrackY_, peekBtnW, postFxTrackH_, 4.0f, peekingPostFx_ ? "RAW" : "PEEK", peekHov, peekingPostFx_, 10.5f);
            } else {
                r.drawRoundedRect(peekBtnX, postFxTrackY_, peekBtnW, postFxTrackH_, 4.0f, pal.woodR0 + 0.06f + (peekHov ? 0.08f : 0.0f), pal.woodG0 + 0.05f, pal.woodB0 + 0.04f, 0.95f, 4);
                r.drawRoundedRectOutline(peekBtnX, postFxTrackY_, peekBtnW, postFxTrackH_, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
                const char* peekLbl = peekingPostFx_ ? "RAW" : "PEEK";
                float peekTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, peekLbl);
                eatsbits::ui::glyph::drawVectorText(r, peekLbl, peekBtnX + (peekBtnW - peekTxtW) * 0.5f, postFxTrackY_ + 6.5f, 10.5f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
            }
            curY += postFxTrackH_ + rowGap;

            postFxAffectUiY_ = curY;
            bool affHov = mouseInContent && (mouseX >= rowX && mouseX <= rowX + rowW && mouseY >= curY && mouseY <= curY + rowH);
            std::string affStr = trf("settings.scene.affect_ui", "Affect UI / Menus: {0}",
                                     {tempSettings_.postFxAffectUi ? tr("common.on", "ON") : tr("common.off", "OFF")});
            if (isClockwork) {
                clockwork_ui::drawPewterButton(r, rowX, curY, rowW, rowH, 4.0f, affStr.c_str(), affHov, tempSettings_.postFxAffectUi, 10.5f);
            } else {
                r.drawRoundedRect(rowX, curY, rowW, rowH, 4.0f, pal.woodR0 + 0.04f + (affHov ? 0.06f : 0.0f), pal.woodG0 + 0.03f, pal.woodB0 + 0.03f, 0.92f, 4);
                r.drawRoundedRectOutline(rowX, curY, rowW, rowH, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.65f, 1.0f, 4);
                eatsbits::ui::glyph::drawVectorText(r, affStr.c_str(), rowX + 10.0f, curY + 7.5f, 10.5f, 0.92f, 0.88f, 0.82f, 1.0f);
            }
            curY += rowH + rowGap;
        }
        }

        // Scrollbar math for Scene tab
        const float scrollY = contentScroller_.offset();
        const float totalBottom = curY + 12.0f + scrollY;
        contentScroller_.setBounds(totalBottom - contentY, contentH);
        if (contentScroller_.maxOffset() > 1.0f) {
            const float sbTrackY = contentY + 8.0f;
            const float sbTrackH = std::max(24.0f, contentH - 16.0f);
            float thumbY = sbTrackY;
            float thumbH = 24.0f;
            contentScroller_.computeThumb(sbTrackY, sbTrackH, thumbY, thumbH);
            themeSbTrackY_ = sbTrackY;
            themeSbTrackH_ = sbTrackH;
            themeSbThumbH_ = thumbH;
            const bool sbHov = (mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                                mouseY >= sbTrackY && mouseY <= sbTrackY + sbTrackH) || draggingThemeScrollbar_;
            const float activeAlpha = sbHov ? 1.0f : std::max(0.30f, contentScroller_.indicatorAlpha());
            const float sbW = sbHov ? 7.0f : 5.0f;
            const float sbX = contentX + contentW - sbW - 4.0f;
            r.drawRoundedRect(sbX, sbTrackY, sbW, sbTrackH, sbW * 0.5f, 0.08f, 0.07f, 0.06f, (sbHov ? 0.65f : 0.45f) * activeAlpha, 2);
            r.drawRoundedRect(sbX, thumbY, sbW, thumbH, sbW * 0.5f,
                              isClockwork ? cpal.brassBrightR : pal.accentR,
                              isClockwork ? cpal.brassBrightG : pal.accentG,
                              isClockwork ? cpal.brassBrightB : pal.accentB, (sbHov ? 0.95f : 0.85f) * activeAlpha, 2);
        }
        (void)startCurY;
    } else if (currentTab_ == 3) {
        // --- TAB 3: DISPLAY & RESPONSIVE ---
        auto scissor = r.makeScissorScope(contentX + 2.0f, contentY + 2.0f, contentW - 4.0f, contentH - 4.0f);
        curY -= contentScroller_.offset();

        drawSectionHeader(std::string(tr("settings.section.ui_scale", "TEXT & UI SCALE (DIALOGS, MENUS & HELP)")).c_str());
        {
            const std::string autoLbl(tr("common.auto", "AUTO"));
            const char* scaleLabels[6] = { autoLbl.c_str(), "85%", "100%", "115%", "130%", "150%" };
            const float scaleVals[6] = { 0.0f, 0.85f, 1.00f, 1.15f, 1.30f, 1.50f };
            const float gap = 6.0f;
            const float btnW = (contentW - 32.0f - gap * 5.0f) / 6.0f;
            for (int i = 0; i < 6; ++i) {
                const float bx = contentX + 16.0f + i * (btnW + gap);
                const bool isSel = (i == 0)
                    ? (tempSettings_.uiScale <= 0.01f)
                    : (tempSettings_.uiScale > 0.01f && std::abs(tempSettings_.uiScale - scaleVals[i]) < 0.03f);
                const bool hov = (mouseX >= bx && mouseX <= bx + btnW && mouseY >= curY && mouseY <= curY + 28.0f);
                if (isClockwork) {
                    clockwork_ui::drawBrassButton(r, bx, curY, btnW, 28.0f, 4.0f, scaleLabels[i], hov, isSel, 9.5f);
                } else {
                    r.drawRoundedRect(bx, curY, btnW, 28.0f, 4.0f,
                                      isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (hov ? 0.06f : 0.0f)),
                                      pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(bx, curY, btnW, 28.0f, 4.0f,
                                             isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG,
                                             isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                    const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, scaleLabels[i]);
                    eatsbits::ui::glyph::drawVectorText(r, scaleLabels[i], bx + (btnW - tw) * 0.5f, curY + 8.5f, 9.5f,
                                                        isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
                }
            }
            curY += 34.0f;
            const int autoPct = static_cast<int>(std::lround(SettingsManager::detectSystemTextScale() * 100.0f));
            const std::string scaleCaption = trf(
                "settings.ui_scale.caption",
                "Auto follows OS/browser text scale ({0}%). Shortcut: Ctrl + / - / 0",
                {std::to_string(autoPct)}
            );
            eatsbits::ui::glyph::drawVectorText(r, scaleCaption.c_str(), contentX + 16.0f, curY, 9.5f, 0.70f, 0.68f, 0.62f, 0.85f);
            curY += 20.0f;
        }

        drawSectionHeader(std::string(tr("settings.section.language", "LANGUAGE")).c_str());
        {
            const auto& locales = I18n::supportedLocales();
            const std::string curLang = tempSettings_.language.empty() ? std::string("auto") : tempSettings_.language;
            constexpr int kCols = 5;
            const float gap = 6.0f;
            const float btnW = (contentW - 32.0f - gap * (kCols - 1)) / static_cast<float>(kCols);
            const int rows = static_cast<int>((locales.size() + kCols - 1) / kCols);
            for (size_t i = 0; i < locales.size(); ++i) {
                const int row = static_cast<int>(i) / kCols;
                const int col = static_cast<int>(i) % kCols;
                const float bx = contentX + 16.0f + col * (btnW + gap);
                const float by = curY + row * 32.0f;
                const bool isSel = (curLang == locales[i].code);
                const bool hov = (mouseX >= bx && mouseX <= bx + btnW && mouseY >= by && mouseY <= by + 26.0f);
                const char* lbl = (std::string_view(locales[i].code) == "auto")
                    ? tr("common.auto", "AUTO").data()
                    : locales[i].nativeName;
                if (isClockwork) {
                    clockwork_ui::drawBrassButton(r, bx, by, btnW, 26.0f, 4.0f, lbl, hov, isSel, 9.0f);
                } else {
                    r.drawRoundedRect(bx, by, btnW, 26.0f, 4.0f,
                                      isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (hov ? 0.06f : 0.0f)),
                                      pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(bx, by, btnW, 26.0f, 4.0f,
                                             isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG,
                                             isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                    const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.0f, lbl);
                    eatsbits::ui::glyph::drawVectorText(r, lbl, bx + (btnW - tw) * 0.5f, by + 8.0f, 9.0f,
                                                        isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
                }
            }
            curY += static_cast<float>(rows) * 32.0f + 6.0f;
        }

        drawSectionHeader(std::string(tr("settings.section.responsive", "RESPONSIVE LAYOUT & ASPECT-RATIO ADAPTATION")).c_str());
        const std::string layoutModesStr[3] = {
            std::string(tr("settings.layout.auto", "AUTO (ADAPTIVE)")),
            std::string(tr("settings.layout.desktop", "DESKTOP (CLASSIC)")),
            std::string(tr("settings.layout.mobile", "MOBILE (COMPACT)"))
        };
        const char* layoutModes[3] = { layoutModesStr[0].c_str(), layoutModesStr[1].c_str(), layoutModesStr[2].c_str() };
        const ResponsiveLayoutMode layoutVals[3] = {
            ResponsiveLayoutMode::Auto,
            ResponsiveLayoutMode::DesktopStandard,
            ResponsiveLayoutMode::MobileCompact
        };
        const float lBtnW = (contentW - 48.0f) / 3.0f;
        for (int m = 0; m < 3; ++m) {
            float lx = contentX + 16.0f + m * (lBtnW + 8.0f);
            bool isSel = (tempSettings_.layoutMode == layoutVals[m]);
            bool lHov = (mouseX >= lx && mouseX <= lx + lBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, lx, curY, lBtnW, 28.0f, 4.0f, layoutModes[m], lHov, isSel, 10.5f);
            } else {
                r.drawRoundedRect(lx, curY, lBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (lHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(lx, curY, lBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                eatsbits::ui::glyph::drawVectorText(r, layoutModes[m], lx + 12.0f, curY + 8.0f, 10.5f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
            }
        }

        curY += 38.0f;

        drawSectionHeader(std::string(tr("settings.section.stock_pos", "MOBILE DECK & STOCK POSITION")).c_str());
        const std::string stockPosStr[4] = {
            std::string(tr("settings.stock.auto", "AUTO (SMART)")),
            std::string(tr("settings.pos.top_left", "TOP-LEFT")),
            std::string(tr("settings.stock.bot_right", "BOT-RIGHT (THUMB)")),
            std::string(tr("settings.stock.bot_left", "BOT-LEFT (LEFTY)"))
        };
        const char* stockPosLabels[4] = { stockPosStr[0].c_str(), stockPosStr[1].c_str(), stockPosStr[2].c_str(), stockPosStr[3].c_str() };
        const StockPosition stockPosVals[4] = {
            StockPosition::Auto,
            StockPosition::TopLeft,
            StockPosition::BottomRight,
            StockPosition::BottomLeft
        };
        const float sBtnW = (contentW - 48.0f) / 4.0f;
        for (int s = 0; s < 4; ++s) {
            float sx = contentX + 16.0f + s * (sBtnW + 8.0f);
            bool isSel = (tempSettings_.stockPosition == stockPosVals[s]);
            bool sHov = (mouseX >= sx && mouseX <= sx + sBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, sx, curY, sBtnW, 28.0f, 4.0f, stockPosLabels[s], sHov, isSel, 9.5f);
            } else {
                r.drawRoundedRect(sx, curY, sBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (sHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(sx, curY, sBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                eatsbits::ui::glyph::drawVectorText(r, stockPosLabels[s], sx + 6.0f, curY + 8.0f, 9.5f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
            }
        }

        curY += 38.0f;

        drawSectionHeader(std::string(tr("settings.section.hud_anchor", "HUD DOCK ANCHOR")).c_str());
        const std::string anchorsStr[4] = {
            std::string(tr("settings.pos.bot_left", "BOT-LEFT")),
            std::string(tr("settings.pos.bot_right", "BOT-RIGHT")),
            std::string(tr("settings.pos.top_left", "TOP-LEFT")),
            std::string(tr("settings.pos.top_right", "TOP-RIGHT"))
        };
        const char* anchors[4] = { anchorsStr[0].c_str(), anchorsStr[1].c_str(), anchorsStr[2].c_str(), anchorsStr[3].c_str() };
        const float anchorBtnW = (contentW - 48.0f) / 4.0f;
        for (int a = 0; a < 4; ++a) {
            float ax = contentX + 16.0f + a * (anchorBtnW + 8.0f);
            bool isSel = (static_cast<int>(tempSettings_.menuAnchor) == a);
            bool aHov = (mouseX >= ax && mouseX <= ax + anchorBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, ax, curY, anchorBtnW, 28.0f, 4.0f, anchors[a], aHov, isSel, 10.5f);
            } else {
                r.drawRoundedRect(ax, curY, anchorBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (aHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(ax, curY, anchorBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                eatsbits::ui::glyph::drawVectorText(r, anchors[a], ax + 14.0f, curY + 8.0f, 10.5f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
            }
        }

        curY += 38.0f;

        drawSectionHeader(std::string(tr("settings.section.hud_telemetry", "HUD TELEMETRY")).c_str());
        {
            const float hudBtnW = (contentW - 48.0f) / 3.0f;
            const std::string hudLabelsStr[3] = {
                trf("settings.hud.timer", "TIMER: {0}", {tempSettings_.showHudTimer ? tr("common.on", "ON") : tr("common.off", "OFF")}),
                trf("settings.hud.moves_score", "MOVES & SCORE: {0}", {tempSettings_.showHudMovesScore ? tr("common.on", "ON") : tr("common.off", "OFF")}),
                trf("settings.hud.deal_seed", "DEAL SEED: {0}", {tempSettings_.showHudSeed ? tr("common.on", "ON") : tr("common.off", "OFF")})
            };
            const char* hudLabels[3] = { hudLabelsStr[0].c_str(), hudLabelsStr[1].c_str(), hudLabelsStr[2].c_str() };
            const bool hudVals[3] = {
                tempSettings_.showHudTimer,
                tempSettings_.showHudMovesScore,
                tempSettings_.showHudSeed
            };
            for (int h = 0; h < 3; ++h) {
                const float hx = contentX + 16.0f + h * (hudBtnW + 8.0f);
                const bool isSel = hudVals[h];
                const bool hHov = (mouseX >= hx && mouseX <= hx + hudBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
                if (isClockwork) {
                    clockwork_ui::drawBrassButton(r, hx, curY, hudBtnW, 28.0f, 4.0f, hudLabels[h], hHov, isSel, 9.5f);
                } else {
                    r.drawRoundedRect(hx, curY, hudBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (hHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(hx, curY, hudBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                    const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, hudLabels[h]);
                    eatsbits::ui::glyph::drawVectorText(r, hudLabels[h], hx + (hudBtnW - tw) * 0.5f, curY + 8.5f, 9.5f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
                }
            }
            curY += 34.0f;
            const std::string autoPauseStr = trf("settings.hud.auto_pause", "AUTO-PAUSE & DIM ON UNFOCUS: {0}",
                {tempSettings_.autoPauseOnUnfocus ? tr("common.on", "ON") : tr("common.off", "OFF")});
            const char* autoPauseLbl = autoPauseStr.c_str();
            const float apBtnX = contentX + 16.0f;
            const float apBtnW = contentW - 32.0f;
            const bool apHov = (mouseX >= apBtnX && mouseX <= apBtnX + apBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, apBtnX, curY, apBtnW, 28.0f, 4.0f, autoPauseLbl, apHov, tempSettings_.autoPauseOnUnfocus, 9.5f);
            } else {
                r.drawRoundedRect(apBtnX, curY, apBtnW, 28.0f, 4.0f, tempSettings_.autoPauseOnUnfocus ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (apHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(apBtnX, curY, apBtnW, 28.0f, 4.0f, tempSettings_.autoPauseOnUnfocus ? pal.accentR : pal.trimR, tempSettings_.autoPauseOnUnfocus ? pal.accentG : pal.trimG, tempSettings_.autoPauseOnUnfocus ? pal.accentB : pal.trimB, tempSettings_.autoPauseOnUnfocus ? 1.0f : 0.55f, tempSettings_.autoPauseOnUnfocus ? 1.4f : 1.0f, 4);
                const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, autoPauseLbl);
                eatsbits::ui::glyph::drawVectorText(r, autoPauseLbl, apBtnX + (apBtnW - tw) * 0.5f, curY + 8.5f, 9.5f, tempSettings_.autoPauseOnUnfocus ? pal.accentR : 0.90f, tempSettings_.autoPauseOnUnfocus ? pal.accentG : 0.88f, tempSettings_.autoPauseOnUnfocus ? pal.accentB : 0.80f, 1.0f);
            }
            curY += 34.0f;
            eatsbits::ui::glyph::drawVectorText(r, tr("settings.hud.caption", "Corner timer auto-mirrors the toolbar. Hover the # medallion anytime to peek at the Deal Seed."), contentX + 16.0f, curY, 9.5f, 0.70f, 0.68f, 0.62f, 0.85f);
            curY += 20.0f;
        }

        drawSectionHeader(std::string(tr("settings.section.help_drawer", "HELP DRAWER ALIGNMENT")).c_str());
        {
            const float togBtnW = (contentW - 40.0f) * 0.5f;
            const std::string sameStr = trf("settings.help.same_orient", "SAME FOR BOTH ORIENTATIONS: {0}",
                {tempSettings_.helpDrawerSameOrientation ? tr("common.on", "ON") : tr("common.off", "OFF")});
            const std::string autoHideStr = trf("settings.help.auto_hide", "AUTO-HIDE ON CLICK AWAY: {0}",
                {tempSettings_.helpDrawerAutoHide ? tr("common.on", "ON") : tr("common.off", "OFF")});
            const char* sameLbl = sameStr.c_str();
            const char* autoHideLbl = autoHideStr.c_str();
            const float sameX = contentX + 16.0f;
            const float autoX = sameX + togBtnW + 8.0f;
            const bool sameHov = (mouseX >= sameX && mouseX <= sameX + togBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            const bool autoHov = (mouseX >= autoX && mouseX <= autoX + togBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, sameX, curY, togBtnW, 28.0f, 4.0f, sameLbl, sameHov, tempSettings_.helpDrawerSameOrientation, 9.5f);
                clockwork_ui::drawBrassButton(r, autoX, curY, togBtnW, 28.0f, 4.0f, autoHideLbl, autoHov, tempSettings_.helpDrawerAutoHide, 9.5f);
            } else {
                auto drawTog = [&](float bx, const char* lbl, bool sel, bool hov) {
                    r.drawRoundedRect(bx, curY, togBtnW, 28.0f, 4.0f, sel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (hov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(bx, curY, togBtnW, 28.0f, 4.0f, sel ? pal.accentR : pal.trimR, sel ? pal.accentG : pal.trimG, sel ? pal.accentB : pal.trimB, sel ? 1.0f : 0.55f, sel ? 1.4f : 1.0f, 4);
                    float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, lbl);
                    eatsbits::ui::glyph::drawVectorText(r, lbl, bx + (togBtnW - tw) * 0.5f, curY + 8.5f, 9.5f, sel ? pal.accentR : 0.90f, sel ? pal.accentG : 0.88f, sel ? pal.accentB : 0.80f, 1.0f);
                };
                drawTog(sameX, sameLbl, tempSettings_.helpDrawerSameOrientation, sameHov);
                drawTog(autoX, autoHideLbl, tempSettings_.helpDrawerAutoHide, autoHov);
            }
            curY += 34.0f;

            const std::string edgeNamesStr[4] = {
                std::string(tr("settings.edge.left", "LEFT")),
                std::string(tr("settings.edge.right", "RIGHT")),
                std::string(tr("settings.edge.top", "TOP")),
                std::string(tr("settings.edge.bottom", "BOTTOM"))
            };
            const char* edgeNames[4] = { edgeNamesStr[0].c_str(), edgeNamesStr[1].c_str(), edgeNamesStr[2].c_str(), edgeNamesStr[3].c_str() };
            const float labelW = 92.0f;
            const float eBtnW = (contentW - 48.0f - labelW - 8.0f) / 4.0f;
            auto drawEdgeRow = [&](const char* rowLabel, HelpDrawerEdge currentEdge) {
                eatsbits::ui::glyph::drawVectorText(r, rowLabel, contentX + 16.0f, curY + 8.5f, 10.0f, pal.trimR, pal.trimG, pal.trimB, 0.92f);
                for (int e = 0; e < 4; ++e) {
                    const float ex = contentX + 16.0f + labelW + 8.0f + e * (eBtnW + 8.0f);
                    const bool isSel = (static_cast<int>(currentEdge) == e);
                    const bool eHov = (mouseX >= ex && mouseX <= ex + eBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
                    if (isClockwork) {
                        clockwork_ui::drawBrassButton(r, ex, curY, eBtnW, 28.0f, 4.0f, edgeNames[e], eHov, isSel, 10.0f);
                    } else {
                        r.drawRoundedRect(ex, curY, eBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (eHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                        r.drawRoundedRectOutline(ex, curY, eBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                        float tw = eatsbits::ui::glyph::getVectorTextWidth(10.0f, edgeNames[e]);
                        eatsbits::ui::glyph::drawVectorText(r, edgeNames[e], ex + (eBtnW - tw) * 0.5f, curY + 8.0f, 10.0f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
                    }
                }
                curY += 34.0f;
            };

            if (tempSettings_.helpDrawerSameOrientation) {
                drawEdgeRow(std::string(tr("settings.edge.all", "ALL EDGES:")).c_str(), tempSettings_.helpDrawerLandscapeEdge);
            } else {
                drawEdgeRow(std::string(tr("settings.edge.portrait", "PORTRAIT:")).c_str(), tempSettings_.helpDrawerPortraitEdge);
                drawEdgeRow(std::string(tr("settings.edge.landscape", "LANDSCAPE:")).c_str(), tempSettings_.helpDrawerLandscapeEdge);
            }
            curY += 4.0f;
        }

        drawSectionHeader(std::string(tr("settings.section.show_me", "SHOW ME WALKTHROUGH ALERTS")).c_str());
        {
            const std::string alertModesStr[3] = {
                std::string(tr("settings.showme.unplayed", "UNPLAYED GAMES")),
                std::string(tr("settings.showme.every_new", "EVERY NEW GAME")),
                std::string(tr("settings.showme.never", "NEVER"))
            };
            const char* alertModes[3] = { alertModesStr[0].c_str(), alertModesStr[1].c_str(), alertModesStr[2].c_str() };
            const float aBtnW = (contentW - 48.0f) / 3.0f;
            for (int m = 0; m < 3; ++m) {
                const float ax = contentX + 16.0f + m * (aBtnW + 8.0f);
                const bool isSel = (static_cast<int>(tempSettings_.showMeAlertMode) == m);
                const bool aHov = (mouseX >= ax && mouseX <= ax + aBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
                if (isClockwork) {
                    clockwork_ui::drawBrassButton(r, ax, curY, aBtnW, 28.0f, 4.0f, alertModes[m], aHov, isSel, 9.5f);
                } else {
                    r.drawRoundedRect(ax, curY, aBtnW, 28.0f, 4.0f,
                                      isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (aHov ? 0.06f : 0.0f)),
                                      pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                    r.drawRoundedRectOutline(ax, curY, aBtnW, 28.0f, 4.0f,
                                             isSel ? pal.accentR : pal.trimR,
                                             isSel ? pal.accentG : pal.trimG,
                                             isSel ? pal.accentB : pal.trimB,
                                             isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                    float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, alertModes[m]);
                    eatsbits::ui::glyph::drawVectorText(r, alertModes[m], ax + (aBtnW - tw) * 0.5f, curY + 8.5f, 9.5f,
                                                        isSel ? pal.accentR : 0.90f,
                                                        isSel ? pal.accentG : 0.88f,
                                                        isSel ? pal.accentB : 0.80f, 1.0f);
                }
            }
            curY += 34.0f;
            eatsbits::ui::glyph::drawVectorText(
                r, tr("settings.showme.caption", "Choose 'Never' to never display 'Show Me' alerts. Walkthroughs remain in the '?' Help drawer."),
                contentX + 16.0f, curY, 9.5f, 0.70f, 0.68f, 0.62f, 0.85f
            );
            curY += 20.0f;
        }

        drawAdvancedDrawer(std::string(tr("settings.adv.display", "ADVANCED: GUIDES, TRAIL, VICTORY & GPU")).c_str(), advDisplayOpen_, HitAdvDisplay);
        if (!advDisplayOpen_) {
            dragTrailTrackW_ = 0.0f;
        }
        if (advDisplayOpen_) {
        drawSectionHeader(std::string(tr("settings.section.table_guides", "TABLETOP GUIDES & PILE MARKINGS")).c_str());
        const std::string guideModesStr[2] = {
            std::string(tr("settings.guides.default", "GUIDES & RUNES (DEFAULT)")),
            std::string(tr("settings.guides.bare", "BARE TABLETOP (CARDS ONLY)"))
        };
        const char* guideModes[2] = { guideModesStr[0].c_str(), guideModesStr[1].c_str() };
        const float gBtnW = (contentW - 40.0f) * 0.5f;
        for (int g = 0; g < 2; ++g) {
            float gx = contentX + 16.0f + g * (gBtnW + 8.0f);
            bool isSel = (g == 0 ? tempSettings_.showTableMarkings : !tempSettings_.showTableMarkings);
            bool gHov = (mouseX >= gx && mouseX <= gx + gBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, gx, curY, gBtnW, 28.0f, 4.0f, guideModes[g], gHov, isSel, 10.5f);
            } else {
                r.drawRoundedRect(gx, curY, gBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (gHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(gx, curY, gBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                float gTextW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, guideModes[g]);
                eatsbits::ui::glyph::drawVectorText(r, guideModes[g], gx + (gBtnW - gTextW) * 0.5f, curY + 8.0f, 10.5f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
            }
        }

        curY += 34.0f;
        eatsbits::ui::glyph::drawVectorText(r, tr("settings.guides.caption", "Hides pile wells, suit runes, and board guides for a pure real-world card table feel."), contentX + 16.0f, curY, 9.5f, 0.70f, 0.68f, 0.62f, 0.85f);
        curY += 20.0f;

        drawSectionHeader(std::string(tr("settings.section.drag_trail", "CARD DRAG TRAIL SPEED")).c_str());
        dragTrailTrackX_ = contentX + 16.0f;
        dragTrailTrackY_ = curY;
        dragTrailTrackW_ = contentW - 40.0f;
        dragTrailTrackH_ = 24.0f;
        const float dragPctVal = std::clamp(tempSettings_.dragTrailSpeed, 0.0f, 1.0f);
        const int dragPctInt = static_cast<int>(std::round(dragPctVal * 100.0f));
        std::string_view dragDesc = tr("settings.drag.classic", "CLASSIC");
        if (dragPctInt <= 15) dragDesc = tr("settings.drag.dreamy", "DREAMY / WIDE");
        else if (dragPctInt <= 39) dragDesc = tr("settings.drag.flowing", "FLOWING");
        else if (dragPctInt <= 62) dragDesc = tr("settings.drag.classic", "CLASSIC");
        else if (dragPctInt <= 84) dragDesc = tr("settings.drag.brisk", "BRISK");
        else dragDesc = tr("settings.drag.snappy", "SNAPPY / TIGHT");
        std::string dragStr = trf("settings.drag.follow_speed", "FOLLOW SPEED: {0}% ({1})", {std::to_string(dragPctInt), dragDesc});
        const bool dragHov = (mouseX >= dragTrailTrackX_ && mouseX <= dragTrailTrackX_ + dragTrailTrackW_ &&
                              mouseY >= dragTrailTrackY_ && mouseY <= dragTrailTrackY_ + dragTrailTrackH_);
        if (isClockwork) {
            clockwork_ui::drawGlassSlider(r, dragTrailTrackX_, dragTrailTrackY_, dragTrailTrackW_, dragTrailTrackH_, dragPctVal, nullptr, dragHov || draggingDragTrailSpeed_, 0.0f);
            eatsbits::ui::glyph::drawVectorText(r, dragStr.c_str(), dragTrailTrackX_ + 10.0f, dragTrailTrackY_ + 6.5f, 9.8f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);
        } else {
            r.drawRoundedRect(dragTrailTrackX_, dragTrailTrackY_, dragTrailTrackW_, dragTrailTrackH_, 4.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
            r.drawRoundedRectOutline(dragTrailTrackX_, dragTrailTrackY_, dragTrailTrackW_, dragTrailTrackH_, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
            float fillW = (dragTrailTrackW_ - 4.0f) * dragPctVal;
            r.drawRoundedRect(dragTrailTrackX_ + 2.0f, dragTrailTrackY_ + 2.0f, fillW, dragTrailTrackH_ - 4.0f, 3.0f, pal.accentR * 0.8f, pal.accentG * 0.8f, pal.accentB * 0.8f, 0.90f, 3);
            eatsbits::ui::glyph::drawVectorText(r, dragStr.c_str(), dragTrailTrackX_ + 8.0f, dragTrailTrackY_ + 6.5f, 9.8f, 0.98f, 0.95f, 0.88f, 1.0f);
        }

        curY += 30.0f;
        eatsbits::ui::glyph::drawVectorText(r, tr("settings.drag.caption", "Controls how loosely or quickly trailing cards follow the lead card while dragging a stack."), contentX + 16.0f, curY, 9.5f, 0.70f, 0.68f, 0.62f, 0.85f);
        curY += 20.0f;

        const float vicHeaderY = curY;
        drawSectionHeader(std::string(tr("settings.section.victory_anim", "VICTORY ANIMATION")).c_str());
        {
            const float prevW = 88.0f;
            const float prevH = 20.0f;
            const float prevX = contentX + contentW - 16.0f - prevW;
            const float prevY = vicHeaderY - 2.0f;
            const bool pHov = (mouseX >= prevX && mouseX <= prevX + prevW && mouseY >= prevY && mouseY <= prevY + prevH);
            const std::string prevLblStr(tr("settings.btn.preview", "PREVIEW"));
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, prevX, prevY, prevW, prevH, 4.0f, prevLblStr.c_str(), pHov, false, 9.0f);
            } else {
                r.drawRoundedRect(prevX, prevY, prevW, prevH, 4.0f, pal.woodR0 + (pHov ? 0.14f : 0.08f), pal.woodG0 + (pHov ? 0.08f : 0.04f), pal.woodB0 + 0.03f, 0.96f, 4);
                r.drawRoundedRectOutline(prevX, prevY, prevW, prevH, 4.0f, pal.accentR, pal.accentG, pal.accentB, pHov ? 1.0f : 0.72f, 1.1f, 4);
                float ptW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, prevLblStr.c_str());
                eatsbits::ui::glyph::drawVectorText(r, prevLblStr.c_str(), prevX + (prevW - ptW) * 0.5f, prevY + 5.5f, 9.0f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
            }
        }
        struct VictoryBtnEntry {
            std::string id;
            std::string label;
        };
        std::vector<VictoryBtnEntry> victoryEntries;
        victoryEntries.push_back({"game_default", std::string(tr("settings.victory.game_default", "GAME DEFAULT"))});
        for (const auto& va : VictoryAnimRegistry::instance().availableAnims()) {
            std::string lbl = va.name.empty() ? va.id : va.name;
            for (char& c : lbl) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            victoryEntries.push_back({va.id, std::move(lbl)});
        }
        const std::string curVicId = VictoryAnimRegistry::instance().canonicalId(tempSettings_.victoryAnimId);
        const float vBtnW = (contentW - 48.0f) / 3.0f;
        for (size_t v = 0; v < victoryEntries.size(); ++v) {
            const int col = static_cast<int>(v % 3u);
            const int row = static_cast<int>(v / 3u);
            float vx = contentX + 16.0f + col * (vBtnW + 8.0f);
            float vy = curY + row * 34.0f;
            bool isSel = (curVicId == victoryEntries[v].id);
            bool vHov = (mouseX >= vx && mouseX <= vx + vBtnW && mouseY >= vy && mouseY <= vy + 28.0f);
            const char* lbl = victoryEntries[v].label.c_str();
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, vx, vy, vBtnW, 28.0f, 4.0f, lbl, vHov, isSel, 10.0f);
            } else {
                r.drawRoundedRect(vx, vy, vBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (vHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(vx, vy, vBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                float vTextW = eatsbits::ui::glyph::getVectorTextWidth(10.0f, lbl);
                eatsbits::ui::glyph::drawVectorText(r, lbl, vx + (vBtnW - vTextW) * 0.5f, vy + 8.0f, 10.0f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
            }
        }

        const int victoryRows = static_cast<int>((victoryEntries.size() + 2u) / 3u);
        curY += static_cast<float>(victoryRows) * 34.0f + 4.0f;

        drawSectionHeader(std::string(tr("settings.section.gpu_adapter", "GPU ADAPTER PREFERENCE (RESTART REQUIRED)")).c_str());
        const std::string gpuModeStr[2] = {
            std::string(tr("settings.gpu.high_perf", "HIGH PERFORMANCE (DISCRETE)")),
            std::string(tr("settings.gpu.low_power", "LOW POWER (INTEGRATED)"))
        };
        const char* gpuModeLabels[2] = { gpuModeStr[0].c_str(), gpuModeStr[1].c_str() };
        const float gpBtnW = (contentW - 40.0f) * 0.5f;
        for (int gp = 0; gp < 2; ++gp) {
            float gx = contentX + 16.0f + gp * (gpBtnW + 8.0f);
            bool isSel = (gp == 0 ? !tempSettings_.preferLowPowerGpu : tempSettings_.preferLowPowerGpu);
            bool gHov = (mouseX >= gx && mouseX <= gx + gpBtnW && mouseY >= curY && mouseY <= curY + 28.0f);
            if (isClockwork) {
                clockwork_ui::drawBrassButton(r, gx, curY, gpBtnW, 28.0f, 4.0f, gpuModeLabels[gp], gHov, isSel, 10.0f);
            } else {
                r.drawRoundedRect(gx, curY, gpBtnW, 28.0f, 4.0f, isSel ? (pal.woodR0 + 0.12f) : (pal.woodR0 + 0.04f + (gHov ? 0.06f : 0.0f)), pal.woodG0 + 0.03f, pal.woodB0 + 0.02f, 0.95f, 4);
                r.drawRoundedRectOutline(gx, curY, gpBtnW, 28.0f, 4.0f, isSel ? pal.accentR : pal.trimR, isSel ? pal.accentG : pal.trimG, isSel ? pal.accentB : pal.trimB, isSel ? 1.0f : 0.55f, isSel ? 1.4f : 1.0f, 4);
                float gTextW = eatsbits::ui::glyph::getVectorTextWidth(10.0f, gpuModeLabels[gp]);
                eatsbits::ui::glyph::drawVectorText(r, gpuModeLabels[gp], gx + (gpBtnW - gTextW) * 0.5f, curY + 8.0f, 10.0f, isSel ? pal.accentR : 0.90f, isSel ? pal.accentG : 0.88f, isSel ? pal.accentB : 0.80f, 1.0f);
            }
        }
        curY += 34.0f;
        eatsbits::ui::glyph::drawVectorText(r, tr("settings.gpu.caption", "Chooses discrete or integrated GPU on laptops (takes effect on next launch, or pass --low-power)."), contentX + 16.0f, curY, 9.5f, 0.70f, 0.68f, 0.62f, 0.85f);
        }

        // Scrollbar math for Display tab
        const float scrollY = contentScroller_.offset();
        const float totalBottom = curY + 24.0f + scrollY;
        contentScroller_.setBounds(totalBottom - contentY, contentH);
        if (contentScroller_.maxOffset() > 1.0f) {
            const float sbTrackY = contentY + 8.0f;
            const float sbTrackH = std::max(24.0f, contentH - 16.0f);
            float thumbY = sbTrackY;
            float thumbH = 24.0f;
            contentScroller_.computeThumb(sbTrackY, sbTrackH, thumbY, thumbH);
            themeSbTrackY_ = sbTrackY;
            themeSbTrackH_ = sbTrackH;
            themeSbThumbH_ = thumbH;
            const bool sbHov = (mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                                mouseY >= sbTrackY && mouseY <= sbTrackY + sbTrackH) || draggingThemeScrollbar_;
            const float activeAlpha = sbHov ? 1.0f : std::max(0.30f, contentScroller_.indicatorAlpha());
            const float sbW = sbHov ? 7.0f : 5.0f;
            const float sbX = contentX + contentW - sbW - 4.0f;
            r.drawRoundedRect(sbX, sbTrackY, sbW, sbTrackH, sbW * 0.5f, 0.08f, 0.07f, 0.06f, (sbHov ? 0.65f : 0.45f) * activeAlpha, 2);
            r.drawRoundedRect(sbX, thumbY, sbW, thumbH, sbW * 0.5f,
                              isClockwork ? cpal.brassBrightR : pal.accentR,
                              isClockwork ? cpal.brassBrightG : pal.accentG,
                              isClockwork ? cpal.brassBrightB : pal.accentB, (sbHov ? 0.95f : 0.85f) * activeAlpha, 2);
        }
    } else {
        // --- TAB 4: AUDIO ---
        auto scissor = r.makeScissorScope(contentX + 2.0f, contentY + 2.0f, contentW - 4.0f, contentH - 4.0f);
        const bool mouseInContent = (mouseX >= contentX && mouseX <= contentX + contentW && mouseY >= contentY && mouseY <= contentY + contentH);
        const float startCurY = curY;
        curY -= contentScroller_.offset();

        ambLayerTracks_.clear();
        ambResetMixW_ = 0.0f;

        drawSectionHeader(std::string(tr("settings.section.audio_mix", "PROCEDURAL FOLEY, AMBIENCE & TRACKER MUSIC MIX")).c_str());

        // Foley Volume, Ambience Volume, Music Volume, and Mute toggle on one clean row
        const float muteBtnW = 84.0f;
        const float mixGap = 8.0f;
        const float availMixW = contentW - 38.0f - muteBtnW - mixGap * 3.0f;
        const float eachSliderW = availMixW / 3.0f;

        volTrackX_ = contentX + 16.0f;
        volTrackW_ = eachSliderW;
        volTrackH_ = 24.0f;
        volTrackY_ = curY;

        ambVolTrackX_ = volTrackX_ + volTrackW_ + mixGap;
        ambVolTrackW_ = eachSliderW;
        ambVolTrackH_ = 24.0f;
        ambVolTrackY_ = curY;

        musicVolTrackX_ = ambVolTrackX_ + ambVolTrackW_ + mixGap;
        musicVolTrackW_ = eachSliderW;
        musicVolTrackH_ = 24.0f;
        musicVolTrackY_ = curY;

        int volPct = static_cast<int>(std::round(tempSettings_.foleyVolume * 100.0f));
        std::string volStr = trf("settings.audio.foley_pct", "FOLEY: {0}%", {std::to_string(volPct)});

        int ambPct = static_cast<int>(std::round(tempSettings_.ambienceVolume * 100.0f));
        std::string ambStr = trf("settings.audio.ambience_pct", "AMBIENCE: {0}%", {std::to_string(ambPct)});

        int musPct = static_cast<int>(std::round(tempSettings_.musicVolume * 100.0f));
        std::string musStr = trf("settings.audio.music_pct", "MUSIC: {0}%", {std::to_string(musPct)});

        if (isClockwork) {
            bool volHov = mouseInContent && (mouseX >= volTrackX_ && mouseX <= volTrackX_ + volTrackW_ && mouseY >= volTrackY_ && mouseY <= volTrackY_ + volTrackH_);
            clockwork_ui::drawGlassSlider(r, volTrackX_, volTrackY_, volTrackW_, volTrackH_, tempSettings_.foleyVolume, nullptr, volHov, 0.0f);
            eatsbits::ui::glyph::drawVectorText(r, volStr.c_str(), volTrackX_ + 10.0f, volTrackY_ + 6.5f, 9.5f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);

            bool ambHov = mouseInContent && (mouseX >= ambVolTrackX_ && mouseX <= ambVolTrackX_ + ambVolTrackW_ && mouseY >= ambVolTrackY_ && mouseY <= ambVolTrackY_ + ambVolTrackH_);
            clockwork_ui::drawGlassSlider(r, ambVolTrackX_, ambVolTrackY_, ambVolTrackW_, ambVolTrackH_, tempSettings_.ambienceVolume, nullptr, ambHov, 0.0f);
            eatsbits::ui::glyph::drawVectorText(r, ambStr.c_str(), ambVolTrackX_ + 10.0f, ambVolTrackY_ + 6.5f, 9.5f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);

            bool musHov = mouseInContent && (mouseX >= musicVolTrackX_ && mouseX <= musicVolTrackX_ + musicVolTrackW_ && mouseY >= musicVolTrackY_ && mouseY <= musicVolTrackY_ + musicVolTrackH_);
            clockwork_ui::drawGlassSlider(r, musicVolTrackX_, musicVolTrackY_, musicVolTrackW_, musicVolTrackH_, tempSettings_.musicVolume, nullptr, musHov, 0.0f);
            eatsbits::ui::glyph::drawVectorText(r, musStr.c_str(), musicVolTrackX_ + 10.0f, musicVolTrackY_ + 6.5f, 9.5f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);
        } else {
            r.drawRoundedRect(volTrackX_, volTrackY_, volTrackW_, volTrackH_, 4.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
            r.drawRoundedRectOutline(volTrackX_, volTrackY_, volTrackW_, volTrackH_, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
            float fillW = (volTrackW_ - 4.0f) * tempSettings_.foleyVolume;
            r.drawRoundedRect(volTrackX_ + 2.0f, volTrackY_ + 2.0f, fillW, volTrackH_ - 4.0f, 3.0f, pal.accentR * 0.8f, pal.accentG * 0.8f, pal.accentB * 0.8f, 0.90f, 3);
            eatsbits::ui::glyph::drawVectorText(r, volStr.c_str(), volTrackX_ + 8.0f, volTrackY_ + 6.5f, 9.5f, 0.98f, 0.95f, 0.88f, 1.0f);

            r.drawRoundedRect(ambVolTrackX_, ambVolTrackY_, ambVolTrackW_, ambVolTrackH_, 4.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
            r.drawRoundedRectOutline(ambVolTrackX_, ambVolTrackY_, ambVolTrackW_, ambVolTrackH_, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
            float ambFillW = (ambVolTrackW_ - 4.0f) * tempSettings_.ambienceVolume;
            r.drawRoundedRect(ambVolTrackX_ + 2.0f, ambVolTrackY_ + 2.0f, ambFillW, ambVolTrackH_ - 4.0f, 3.0f, pal.accentR * 0.8f, pal.accentG * 0.8f, pal.accentB * 0.8f, 0.90f, 3);
            eatsbits::ui::glyph::drawVectorText(r, ambStr.c_str(), ambVolTrackX_ + 8.0f, ambVolTrackY_ + 6.5f, 9.5f, 0.98f, 0.95f, 0.88f, 1.0f);

            r.drawRoundedRect(musicVolTrackX_, musicVolTrackY_, musicVolTrackW_, musicVolTrackH_, 4.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
            r.drawRoundedRectOutline(musicVolTrackX_, musicVolTrackY_, musicVolTrackW_, musicVolTrackH_, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
            float musFillW = (musicVolTrackW_ - 4.0f) * tempSettings_.musicVolume;
            r.drawRoundedRect(musicVolTrackX_ + 2.0f, musicVolTrackY_ + 2.0f, musFillW, musicVolTrackH_ - 4.0f, 3.0f, pal.accentR * 0.8f, pal.accentG * 0.8f, pal.accentB * 0.8f, 0.90f, 3);
            eatsbits::ui::glyph::drawVectorText(r, musStr.c_str(), musicVolTrackX_ + 8.0f, musicVolTrackY_ + 6.5f, 9.5f, 0.98f, 0.95f, 0.88f, 1.0f);
        }

        // Mute toggle button
        const float muteBtnX = musicVolTrackX_ + musicVolTrackW_ + mixGap;
        bool muteHov = mouseInContent && (mouseX >= muteBtnX && mouseX <= muteBtnX + muteBtnW && mouseY >= curY && mouseY <= curY + volTrackH_);
        const std::string muteLabelStr(tempSettings_.muted
            ? tr("settings.audio.muted", "MUTED")
            : tr("settings.audio.unmuted", "UNMUTED"));
        const char* muteLabel = muteLabelStr.c_str();
        if (isClockwork) {
            clockwork_ui::drawPewterButton(r, muteBtnX, curY, muteBtnW, volTrackH_, 4.0f, muteLabel, muteHov, tempSettings_.muted, 10.0f);
        } else {
            r.drawRoundedRect(muteBtnX, curY, muteBtnW, volTrackH_, 4.0f, pal.woodR0 + 0.06f + (muteHov ? 0.08f : 0.0f), pal.woodG0 + 0.05f, pal.woodB0 + 0.04f, 0.95f, 4);
            r.drawRoundedRectOutline(muteBtnX, curY, muteBtnW, volTrackH_, 4.0f, tempSettings_.muted ? 0.85f : pal.trimR, tempSettings_.muted ? 0.35f : pal.trimG, tempSettings_.muted ? 0.35f : pal.trimB, 0.80f, 1.2f, 4);
            float muteTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.0f, muteLabel);
            eatsbits::ui::glyph::drawVectorText(r, muteLabel, muteBtnX + (muteBtnW - muteTxtW) * 0.5f, curY + (volTrackH_ - 10.0f) * 0.5f, 10.0f, tempSettings_.muted ? 0.90f : 0.95f, tempSettings_.muted ? 0.45f : 0.92f, tempSettings_.muted ? 0.45f : 0.85f, 1.0f);
        }

        curY += 32.0f;

        const float rowX = contentX + 16.0f;
        const float rowW = contentW - 38.0f;
        const float rowH = 26.0f;
        const float btnW = 32.0f;
        const float labelX = rowX + btnW + 6.0f;
        const float labelW = rowW - 2.0f * (btnW + 6.0f);
        const float nextX = rowX + rowW - btnW;

        auto drawAudioStepper = [&](const std::string& text) {
            bool prevHov = mouseInContent && (mouseX >= rowX && mouseX <= rowX + btnW && mouseY >= curY && mouseY <= curY + rowH);
            bool nextHov = mouseInContent && (mouseX >= nextX && mouseX <= nextX + btnW && mouseY >= curY && mouseY <= curY + rowH);
            bool centerHov = mouseInContent && (mouseX >= labelX && mouseX <= labelX + labelW && mouseY >= curY && mouseY <= curY + rowH);
            if (isClockwork) {
                clockwork_ui::drawStepperBar(r, rowX, curY, rowW, rowH, text, prevHov, nextHov, centerHov, true);
            } else {
                r.drawRoundedRect(rowX, curY, btnW, rowH, 4.0f, pal.woodR0 + 0.05f + (prevHov ? 0.08f : 0.0f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.95f, 4);
                r.drawRoundedRectOutline(rowX, curY, btnW, rowH, 4.0f, prevHov ? pal.accentR : pal.trimR, prevHov ? pal.accentG : pal.trimG, prevHov ? pal.accentB : pal.trimB, prevHov ? 1.0f : 0.65f, 1.1f, 4);
                eatsbits::ui::glyph::drawVectorText(r, "<", rowX + 11.0f, curY + 7.0f, 12.0f, prevHov ? pal.accentR : 0.92f, prevHov ? pal.accentG : 0.88f, prevHov ? pal.accentB : 0.82f, 1.0f);
                r.drawRoundedRect(labelX, curY, labelW, rowH, 4.0f, pal.woodR1 + 0.03f, pal.woodG1 + 0.03f, pal.woodB1 + 0.03f, 0.92f, 4);
                r.drawRoundedRectOutline(labelX, curY, labelW, rowH, 4.0f, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, centerHov ? 0.90f : 0.60f, 1.0f, 4);
                float tw = eatsbits::ui::glyph::getVectorTextWidth(11.0f, text);
                eatsbits::ui::glyph::drawVectorText(r, text.c_str(), labelX + (labelW - tw) * 0.5f, curY + 7.5f, 11.0f, centerHov ? pal.accentR : 0.96f, centerHov ? pal.accentG : 0.93f, centerHov ? pal.accentB : 0.87f, 1.0f);
                if (labelW > 48.0f) {
                    const float chevX = labelX + labelW - 11.0f;
                    const float chevY = curY + rowH * 0.5f - 1.5f;
                    r.drawLine(chevX - 3.0f, chevY, chevX, chevY + 3.0f, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
                    r.drawLine(chevX, chevY + 3.0f, chevX + 3.0f, chevY, centerHov ? pal.accentR : pal.trimR, centerHov ? pal.accentG : pal.trimG, centerHov ? pal.accentB : pal.trimB, 0.80f, 1.3f);
                }
                r.drawRoundedRect(nextX, curY, btnW, rowH, 4.0f, pal.woodR0 + 0.05f + (nextHov ? 0.08f : 0.0f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.95f, 4);
                r.drawRoundedRectOutline(nextX, curY, btnW, rowH, 4.0f, nextHov ? pal.accentR : pal.trimR, nextHov ? pal.accentG : pal.trimG, nextHov ? pal.accentB : pal.trimB, nextHov ? 1.0f : 0.65f, 1.1f, 4);
                eatsbits::ui::glyph::drawVectorText(r, ">", nextX + 11.0f, curY + 7.0f, 12.0f, nextHov ? pal.accentR : 0.92f, nextHov ? pal.accentG : 0.88f, nextHov ? pal.accentB : 0.82f, 1.0f);
            }
        };

        // UI Sound Set (/sounds/*.eats)
        drawSectionHeader(std::string(tr("settings.section.foley_pack", "UI FOLEY SOUND SET (/SOUNDS)")).c_str());
        const auto& soundPacks = AudioFoleyEngine::availableSoundPacks();
        std::string soundPackTitle = tempSettings_.soundPackId.empty() ? "Default" : tempSettings_.soundPackId;
        for (const auto& sp : soundPacks) {
            if (sp.id == tempSettings_.soundPackId) {
                soundPackTitle = sp.name.empty() ? sp.id : sp.name;
                break;
            }
        }
        drawAudioStepper(trf("settings.audio.sound_set", "Sound Set: {0}", {soundPackTitle}));
        curY += rowH + 10.0f;

        // Procedural Environmental Ambience (/ambience/*.eats)
        drawSectionHeader(std::string(tr("settings.section.ambience_env", "PROCEDURAL AMBIENCE ENVIRONMENT (/AMBIENCE)")).c_str());
        const auto& ambOptions = AudioFoleyEngine::availableAmbiences();
        std::string ambTitle = tempSettings_.ambienceId.empty() ? "Off" : tempSettings_.ambienceId;
        for (const auto& amb : ambOptions) {
            if (amb.id == tempSettings_.ambienceId) {
                ambTitle = amb.name.empty() ? amb.id : amb.name;
                break;
            }
        }
        drawAudioStepper(trf("settings.audio.ambience_sel", "Ambience: {0}", {ambTitle}));
        curY += rowH + 10.0f;

        // Per-Layer Ambience Mixer (when an active ambience with layers is selected)
        const AmbienceEnvDef* activeAmb = AudioFoleyEngine::findAmbience(tempSettings_.ambienceId);
        if (activeAmb != nullptr && activeAmb->id != "off" && !activeAmb->layers.empty()) {
            drawAdvancedDrawer(std::string(tr("settings.adv.audio", "ADVANCED: AMBIENCE LAYER MIXER")).c_str(), advAudioOpen_, HitAdvAudio);
        }
        if (advAudioOpen_ && activeAmb != nullptr && activeAmb->id != "off" && !activeAmb->layers.empty()) {
            const float headerY = curY;
            drawSectionHeader(std::string(tr("settings.section.ambience_mixer", "AMBIENCE LAYER MIXER")).c_str());

            // Compact "RESET MIX" button right-aligned with the section header
            bool anyLayerModified = false;
            auto ambOvIt = tempSettings_.ambienceLayerLevels.find(activeAmb->id);
            if (ambOvIt != tempSettings_.ambienceLayerLevels.end()) {
                for (const auto& [lid, mult] : ambOvIt->second) {
                    float defLevel = 1.0f;
                    for (const auto& l : activeAmb->layers) {
                        if (l.id == lid) {
                            defLevel = std::clamp(l.defaultLevel, 0.0f, AudioFoleyEngine::kMaxAmbienceLayerGain);
                            break;
                        }
                    }
                    if (std::abs(mult - defLevel) > 0.005f) { anyLayerModified = true; break; }
                }
            }
            ambResetMixW_ = 82.0f;
            ambResetMixH_ = 19.0f;
            ambResetMixX_ = rowX + rowW - ambResetMixW_;
            ambResetMixY_ = headerY - 2.0f;
            bool resetMixHov = mouseInContent && (mouseX >= ambResetMixX_ && mouseX <= ambResetMixX_ + ambResetMixW_ &&
                                                  mouseY >= ambResetMixY_ && mouseY <= ambResetMixY_ + ambResetMixH_);
            const std::string resetMixStr(tr("settings.audio.reset_mix", "RESET MIX"));
            if (isClockwork) {
                clockwork_ui::drawPewterButton(r, ambResetMixX_, ambResetMixY_, ambResetMixW_, ambResetMixH_, 3.5f, resetMixStr.c_str(), resetMixHov, anyLayerModified, 8.5f);
            } else {
                r.drawRoundedRect(ambResetMixX_, ambResetMixY_, ambResetMixW_, ambResetMixH_, 3.5f,
                                  pal.woodR0 + 0.05f + (resetMixHov ? 0.08f : 0.0f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.92f, 3);
                r.drawRoundedRectOutline(ambResetMixX_, ambResetMixY_, ambResetMixW_, ambResetMixH_, 3.5f,
                                         anyLayerModified ? pal.accentR : pal.trimR,
                                         anyLayerModified ? pal.accentG : pal.trimG,
                                         anyLayerModified ? pal.accentB : pal.trimB,
                                         anyLayerModified ? 0.90f : 0.50f, 1.0f, 3);
                float rtw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, resetMixStr.c_str());
                eatsbits::ui::glyph::drawVectorText(r, resetMixStr.c_str(), ambResetMixX_ + (ambResetMixW_ - rtw) * 0.5f, ambResetMixY_ + 5.0f, 8.5f,
                                                    anyLayerModified ? pal.accentR : 0.82f,
                                                    anyLayerModified ? pal.accentG : 0.80f,
                                                    anyLayerModified ? pal.accentB : 0.74f, 1.0f);
            }

            const float sliderGap = 12.0f;
            const float halfW = (rowW - sliderGap) * 0.5f;
            const float sliderH = 24.0f;
            const size_t layerCount = std::min(activeAmb->layers.size(), AudioFoleyEngine::kMaxAmbienceLayers);

            for (size_t i = 0; i < layerCount; ++i) {
                const auto& layer = activeAmb->layers[i];
                const int col = static_cast<int>(i % 2);
                const float sx = rowX + static_cast<float>(col) * (halfW + sliderGap);
                const float sy = curY;

                const float defLevel = std::clamp(layer.defaultLevel, 0.0f, AudioFoleyEngine::kMaxAmbienceLayerGain);
                const float defaultTickFrac = defLevel / AudioFoleyEngine::kMaxAmbienceLayerGain;
                float mult = defLevel;
                if (ambOvIt != tempSettings_.ambienceLayerLevels.end()) {
                    auto lit = ambOvIt->second.find(layer.id);
                    if (lit != ambOvIt->second.end()) {
                        mult = std::clamp(lit->second, 0.0f, AudioFoleyEngine::kMaxAmbienceLayerGain);
                    }
                }
                const float normVal = std::clamp(mult / AudioFoleyEngine::kMaxAmbienceLayerGain, 0.0f, 1.0f);
                const int pct = static_cast<int>(std::round(mult * 100.0f));
                std::string dispName = layer.name.empty() ? layer.id : layer.name;
                for (char& c : dispName) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (dispName.size() > 19) dispName = dispName.substr(0, 17) + "..";
                std::string label = dispName + ": " + std::to_string(pct) + "%";

                const bool hov = mouseInContent && (mouseX >= sx && mouseX <= sx + halfW && mouseY >= sy && mouseY <= sy + sliderH);
                if (isClockwork) {
                    clockwork_ui::drawGlassSlider(r, sx, sy, halfW, sliderH, normVal, nullptr, hov, 0.0f);
                    // Subtle 100% authored-default tick mark
                    const float tickX = sx + 2.0f + (halfW - 4.0f) * defaultTickFrac;
                    r.drawLine(tickX, sy + 3.0f, tickX, sy + sliderH - 3.0f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 0.35f, 1.0f);
                    eatsbits::ui::glyph::drawVectorText(r, label.c_str(), sx + 10.0f, sy + 6.5f, 9.5f, cpal.brassHighlightR, cpal.brassHighlightG, cpal.brassHighlightB, 1.0f);
                } else {
                    r.drawRoundedRect(sx, sy, halfW, sliderH, 4.0f, 0.10f, 0.09f, 0.08f, 0.95f, 4);
                    r.drawRoundedRectOutline(sx, sy, halfW, sliderH, 4.0f, hov ? pal.accentR : pal.trimR, hov ? pal.accentG : pal.trimG, hov ? pal.accentB : pal.trimB, hov ? 0.90f : 0.70f, 1.1f, 4);
                    float fw = (halfW - 4.0f) * normVal;
                    if (fw > 0.0f) {
                        r.drawRoundedRect(sx + 2.0f, sy + 2.0f, fw, sliderH - 4.0f, 3.0f, pal.accentR * 0.8f, pal.accentG * 0.8f, pal.accentB * 0.8f, 0.90f, 3);
                    }
                    const float tickX = sx + 2.0f + (halfW - 4.0f) * defaultTickFrac;
                    r.drawLine(tickX, sy + 3.0f, tickX, sy + sliderH - 3.0f, pal.trimR, pal.trimG, pal.trimB, 0.45f, 1.0f);
                    eatsbits::ui::glyph::drawVectorText(r, label.c_str(), sx + 10.0f, sy + 6.5f, 9.5f, 0.98f, 0.95f, 0.88f, 1.0f);
                }

                ambLayerTracks_.push_back(AmbLayerSliderRect{sx, sy, halfW, sliderH, layer.id, defLevel});

                if (col == 1 || i + 1 == layerCount) {
                    curY += sliderH + 5.0f;
                }
            }
            curY += 6.0f;
        }

        // Tracker / MOD Background Music (bottom of Audio tab, below Ambience)
        drawSectionHeader(std::string(tr("settings.section.tracker_music", "TRACKER MUSIC (.MOD / .XM / .IT / .S3M)")).c_str());
        const auto& musicTracks = AudioFoleyEngine::availableMusicTracks();
        std::string musicTitle = "Off";
        if (!tempSettings_.musicId.empty() && tempSettings_.musicId != "off") {
            musicTitle = tempSettings_.musicId;
            for (const auto& mt : musicTracks) {
                if (mt.id == tempSettings_.musicId) {
                    musicTitle = mt.name.empty() ? mt.id : mt.name;
                    break;
                }
            }
        }
        std::string transportLabel = (musicTitle == "Off")
            ? std::string(tr("settings.audio.music_off", "Music: Off"))
            : trf("settings.audio.now_playing", "Now Playing: {0}", {musicTitle});
        if (!tempSettings_.musicPlaylist.empty() && musicTitle != "Off") {
            size_t posInList = 0;
            for (size_t i = 0; i < tempSettings_.musicPlaylist.size(); ++i) {
                if (tempSettings_.musicPlaylist[i] == tempSettings_.musicId) {
                    posInList = i + 1;
                    break;
                }
            }
            if (posInList > 0) {
                transportLabel += " (" + std::to_string(posInList) + "/" + std::to_string(tempSettings_.musicPlaylist.size()) + ")";
            }
        }
        musicStepperX_ = rowX;
        musicStepperY_ = curY;
        musicStepperW_ = rowW;
        musicStepperH_ = rowH;
        drawAudioStepper(transportLabel);
        curY += rowH + 8.0f;

        // Compact Playlist Controls Row: [ MODE ] + [ PLAYLISTS... ] (when .eats playlists exist) + [ TRACKS (N/M)... ]
        const auto& musicPlaylists = AudioFoleyEngine::availableMusicPlaylists();
        const bool hasPlaylists = !musicPlaylists.empty();
        const float musicCtrlGap = 8.0f;
        const float ctrlH = 25.0f;

        if (hasPlaylists) {
            const float thirdW = (rowW - musicCtrlGap * 2.0f) / 3.0f;
            musicModeBtnX_ = rowX;
            musicModeBtnY_ = curY;
            musicModeBtnW_ = thirdW;
            musicModeBtnH_ = ctrlH;

            musicPlaylistsBtnX_ = rowX + thirdW + musicCtrlGap;
            musicPlaylistsBtnY_ = curY;
            musicPlaylistsBtnW_ = thirdW;
            musicPlaylistsBtnH_ = ctrlH;

            musicTracksBtnX_ = musicPlaylistsBtnX_ + thirdW + musicCtrlGap;
            musicTracksBtnY_ = curY;
            musicTracksBtnW_ = thirdW;
            musicTracksBtnH_ = ctrlH;
        } else {
            const float halfCtrlW = (rowW - musicCtrlGap) * 0.5f;
            musicModeBtnX_ = rowX;
            musicModeBtnY_ = curY;
            musicModeBtnW_ = halfCtrlW;
            musicModeBtnH_ = ctrlH;

            musicPlaylistsBtnX_ = 0.0f;
            musicPlaylistsBtnY_ = 0.0f;
            musicPlaylistsBtnW_ = 0.0f;
            musicPlaylistsBtnH_ = 0.0f;

            musicTracksBtnX_ = rowX + halfCtrlW + musicCtrlGap;
            musicTracksBtnY_ = curY;
            musicTracksBtnW_ = halfCtrlW;
            musicTracksBtnH_ = ctrlH;
        }

        std::string modeLblStr(tr("settings.audio.mode_loop", "MODE: LOOP"));
        if (tempSettings_.musicPlayMode == MusicPlayMode::ShufflePlaylist) {
            modeLblStr = std::string(tr("settings.audio.mode_shuffle", "MODE: SHUFFLE"));
        } else if (tempSettings_.musicPlayMode == MusicPlayMode::RepeatOne) {
            modeLblStr = std::string(tr("settings.audio.mode_repeat1", "MODE: REPEAT 1"));
        }

        const size_t totalAvailTracks = (musicTracks.size() > 0 && musicTracks[0].id == "off")
            ? (musicTracks.size() - 1) : musicTracks.size();
        const size_t selCount = tempSettings_.musicPlaylist.size();
        std::string tracksBtnLbl = trf("settings.audio.tracks_btn", "TRACKS ({0}/{1})...",
                                       {std::to_string(selCount), std::to_string(totalAvailTracks)});

        auto drawMusicCtrlBtn = [&](float bx, float by, float bw, float bh, const std::string& lbl, bool active) {
            const bool hov = mouseInContent && (mouseX >= bx && mouseX <= bx + bw && mouseY >= by && mouseY <= by + bh);
            if (isClockwork) {
                clockwork_ui::drawPewterButton(r, bx, by, bw, bh, 4.0f, lbl.c_str(), hov, active, 9.2f);
            } else {
                r.drawRoundedRect(bx, by, bw, bh, 4.0f,
                                  pal.woodR0 + 0.05f + (hov ? 0.08f : 0.0f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.95f, 4);
                r.drawRoundedRectOutline(bx, by, bw, bh, 4.0f,
                                         (active || hov) ? pal.accentR : pal.trimR,
                                         (active || hov) ? pal.accentG : pal.trimG,
                                         (active || hov) ? pal.accentB : pal.trimB,
                                         (active || hov) ? 0.95f : 0.65f, 1.1f, 4);
                const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.2f, lbl);
                eatsbits::ui::glyph::drawVectorText(r, lbl.c_str(), bx + (bw - tw) * 0.5f, by + (bh - 9.2f) * 0.5f, 9.2f,
                                                    active ? pal.accentR : 0.94f, active ? pal.accentG : 0.91f, active ? pal.accentB : 0.85f, 1.0f);
            }
        };

        drawMusicCtrlBtn(musicModeBtnX_, musicModeBtnY_, musicModeBtnW_, musicModeBtnH_, modeLblStr, tempSettings_.musicPlayMode != MusicPlayMode::LoopPlaylist);
        if (hasPlaylists) {
            drawMusicCtrlBtn(musicPlaylistsBtnX_, musicPlaylistsBtnY_, musicPlaylistsBtnW_, musicPlaylistsBtnH_,
                             trf("settings.audio.playlists_btn", "PLAYLISTS ({0})...", {std::to_string(musicPlaylists.size())}), false);
        }
        drawMusicCtrlBtn(musicTracksBtnX_, musicTracksBtnY_, musicTracksBtnW_, musicTracksBtnH_, tracksBtnLbl, selCount > 0);
        curY += ctrlH + 8.0f;

#ifdef SOLENGINE_ENABLE_TTS
        curY += 6.0f;
        vector_icon::drawVoiceReadIcon(
            r,
            rowX + 6.5f,
            curY + 5.0f,
            6.2f,
            pal.accentR, pal.accentG, pal.accentB,
            std::min(1.0f, pal.accentR * 1.20f + 0.10f),
            std::min(1.0f, pal.accentG * 1.20f + 0.10f),
            std::min(1.0f, pal.accentB * 1.20f + 0.10f),
            0.94f,
            false
        );
        eatsbits::ui::glyph::drawVectorText(
            r, tr("settings.audio.voice_narration", "VOICE NARRATION (SHOW ME)"),
            rowX + 18.0f, curY, 10.0f, pal.accentR, pal.accentG, pal.accentB, 0.92f);
        curY += 18.0f;

        voiceHintsBtnX_ = rowX;
        voiceHintsBtnY_ = curY;
        voiceHintsBtnW_ = rowW;
        voiceHintsBtnH_ = ctrlH;
        const std::string voiceLbl = tempSettings_.voiceHintsEnabled
            ? std::string(tr("settings.audio.voice_hints_on", "SHOW ME VOICE HINTS: ON (OFFLINE ENGLISH)"))
            : std::string(tr("settings.audio.voice_hints_off", "SHOW ME VOICE HINTS: OFF"));
        drawMusicCtrlBtn(voiceHintsBtnX_, voiceHintsBtnY_, voiceHintsBtnW_, voiceHintsBtnH_, voiceLbl, tempSettings_.voiceHintsEnabled);
        {
            const bool active = tempSettings_.voiceHintsEnabled;
            const float ir = 6.2f;
            const float icx = voiceHintsBtnX_ + 16.0f;
            const float icy = voiceHintsBtnY_ + voiceHintsBtnH_ * 0.5f;
            const float br = active ? pal.accentR : 0.72f;
            const float bg = active ? pal.accentG : 0.69f;
            const float bb = active ? pal.accentB : 0.63f;
            vector_icon::drawVoiceReadIcon(
                r, icx, icy, ir, br, bg, bb,
                std::min(1.0f, br * 1.22f + 0.10f),
                std::min(1.0f, bg * 1.22f + 0.10f),
                std::min(1.0f, bb * 1.22f + 0.10f),
                active ? 0.98f : 0.72f,
                false
            );
        }
        curY += ctrlH + 8.0f;
#else
        voiceHintsBtnW_ = 0.0f;
        voiceHintsBtnH_ = 0.0f;
#endif

        const float totalContentH = (curY - (startCurY - contentScroller_.offset())) + 16.0f;
        contentScroller_.setBounds(totalContentH, contentH);
        if (contentScroller_.maxOffset() > 1.0f) {
            const float sbTrackY = contentY + 8.0f;
            const float sbTrackH = contentH - 16.0f;
            const float visibleRatio = std::clamp(contentH / std::max(1.0f, totalContentH), 0.12f, 1.0f);
            const float thumbH = std::max(28.0f, sbTrackH * visibleRatio);
            const float scrollFrac = std::clamp(contentScroller_.offset() / contentScroller_.maxOffset(), 0.0f, 1.0f);
            const float thumbY = sbTrackY + (sbTrackH - thumbH) * scrollFrac;

            themeSbTrackY_ = sbTrackY;
            themeSbTrackH_ = sbTrackH;
            themeSbThumbH_ = thumbH;

            const bool sbHov = (mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                                mouseY >= sbTrackY && mouseY <= sbTrackY + sbTrackH) || draggingThemeScrollbar_;
            const float activeAlpha = sbHov ? 1.0f : std::max(0.30f, contentScroller_.indicatorAlpha());
            const float sbW = sbHov ? 7.0f : 5.0f;
            const float sbX = contentX + contentW - sbW - 4.0f;
            r.drawRoundedRect(sbX, sbTrackY, sbW, sbTrackH, sbW * 0.5f, 0.08f, 0.07f, 0.06f, (sbHov ? 0.65f : 0.45f) * activeAlpha, 2);
            r.drawRoundedRect(sbX, thumbY, sbW, thumbH, sbW * 0.5f,
                              isClockwork ? cpal.brassBrightR : pal.accentR,
                              isClockwork ? cpal.brassBrightG : pal.accentG,
                              isClockwork ? cpal.brassBrightB : pal.accentB, (sbHov ? 0.95f : 0.85f) * activeAlpha, 2);
        }
    }

    // 6. Action Footer: [RESET], [SCOPE: THIS GAME / GLOBAL], and [APPLY & CLOSE]
    const float footerY = dialogY_ + dialogH_ - 44.0f;
    const float resetBtnW = 136.0f;
    const float resetBtnH = 32.0f;
    const float resetBtnX = dialogX_ + 16.0f;
    bool resetHov = (mouseX >= resetBtnX && mouseX <= resetBtnX + resetBtnW && mouseY >= footerY && mouseY <= footerY + resetBtnH);
    const std::string resetLabelStr(perGameScope_
        ? tr("settings.btn.reset_game", "RESET GAME")
        : tr("settings.btn.reset_defaults", "RESET DEFAULTS"));
    const char* resetLabel = resetLabelStr.c_str();
    const std::string applyLabelStr(tr("settings.btn.apply_close", "APPLY & CLOSE"));

    const float applyBtnW = 148.0f;
    const float applyBtnH = 32.0f;
    const float applyBtnX = dialogX_ + dialogW_ - applyBtnW - 16.0f;
    bool applyHov = (mouseX >= applyBtnX && mouseX <= applyBtnX + applyBtnW && mouseY >= footerY && mouseY <= footerY + applyBtnH);

    // Scope pill centered in the remaining footer space
    const float scopeAvailW = std::max(120.0f, applyBtnX - (resetBtnX + resetBtnW) - 20.0f);
    const float scopeBtnW = std::min(220.0f, scopeAvailW);
    const float scopeBtnX = resetBtnX + resetBtnW + (applyBtnX - (resetBtnX + resetBtnW) - scopeBtnW) * 0.5f;
    bool scopeHov = !activeGameId_.empty() &&
                    (mouseX >= scopeBtnX && mouseX <= scopeBtnX + scopeBtnW && mouseY >= footerY && mouseY <= footerY + resetBtnH);
    std::string scopeLabel;
    if (activeGameId_.empty()) {
        scopeLabel = std::string(tr("settings.scope.global", "SCOPE: GLOBAL"));
    } else if (perGameScope_) {
        const std::string fallbackG = activeGameName_.empty() ? activeGameId_ : activeGameName_;
        std::string gLabel(I18n::instance().trGameName(activeGameId_, fallbackG));
        // UTF-8-safe truncation to ~14 codepoints
        size_t cps = 0, pos = 0, cut = 0;
        while (pos < gLabel.size()) {
            if (cps == 12) cut = pos;
            unsigned char c = static_cast<unsigned char>(gLabel[pos]);
            size_t step = ((c & 0xE0u) == 0xC0u) ? 2 : (((c & 0xF0u) == 0xE0u) ? 3 : (((c & 0xF8u) == 0xF0u) ? 4 : 1));
            pos = std::min(gLabel.size(), pos + step);
            ++cps;
        }
        if (cps > 14) gLabel = gLabel.substr(0, cut) + "..";
        scopeLabel = trf("settings.scope.for_game", "FOR: {0}", {gLabel});
    } else {
        scopeLabel = std::string(tr("settings.scope.all_games", "FOR: ALL GAMES"));
    }

    if (isClockwork) {
        clockwork_ui::drawPewterButton(r, resetBtnX, footerY, resetBtnW, resetBtnH, 4.0f, resetLabel, resetHov, false, 10.5f);
        if (!activeGameId_.empty()) {
            if (perGameScope_) {
                clockwork_ui::drawBrassButton(r, scopeBtnX, footerY, scopeBtnW, resetBtnH, 4.0f, scopeLabel.c_str(), scopeHov, true, 10.5f);
            } else {
                clockwork_ui::drawPewterButton(r, scopeBtnX, footerY, scopeBtnW, resetBtnH, 4.0f, scopeLabel.c_str(), scopeHov, false, 10.5f);
            }
        }
        clockwork_ui::drawFurnaceButton(r, applyBtnX, footerY, applyBtnW, applyBtnH, 4.0f, applyLabelStr.c_str(), applyHov, false, 11.0f);
    } else {
        r.drawRoundedRect(resetBtnX, footerY, resetBtnW, resetBtnH, 4.0f, pal.woodR0 + 0.05f + (resetHov ? 0.07f : 0.0f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.95f, 4);
        r.drawRoundedRectOutline(resetBtnX, footerY, resetBtnW, resetBtnH, 4.0f, pal.trimR, pal.trimG, pal.trimB, 0.70f, 1.1f, 4);
        float resetTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, resetLabel);
        eatsbits::ui::glyph::drawVectorText(r, resetLabel, resetBtnX + (resetBtnW - resetTxtW) * 0.5f, footerY + (resetBtnH - 10.5f) * 0.5f, 10.5f, 0.88f, 0.85f, 0.80f, 1.0f);

        if (!activeGameId_.empty()) {
            r.drawRoundedRect(scopeBtnX, footerY, scopeBtnW, resetBtnH, 4.0f,
                              perGameScope_ ? (pal.woodR0 + 0.14f) : (pal.woodR0 + 0.05f + (scopeHov ? 0.07f : 0.0f)),
                              perGameScope_ ? (pal.woodG0 + 0.12f) : (pal.woodG0 + 0.04f),
                              perGameScope_ ? (pal.woodB0 + 0.08f) : (pal.woodB0 + 0.03f), 0.96f, 4);
            r.drawRoundedRectOutline(scopeBtnX, footerY, scopeBtnW, resetBtnH, 4.0f,
                                     perGameScope_ ? pal.accentR : pal.trimR,
                                     perGameScope_ ? pal.accentG : pal.trimG,
                                     perGameScope_ ? pal.accentB : pal.trimB,
                                     perGameScope_ ? 0.95f : 0.70f, perGameScope_ ? 1.5f : 1.1f, 4);
            float scopeTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, scopeLabel.c_str());
            eatsbits::ui::glyph::drawVectorText(r, scopeLabel.c_str(), scopeBtnX + (scopeBtnW - scopeTxtW) * 0.5f, footerY + (resetBtnH - 10.5f) * 0.5f, 10.5f,
                                                perGameScope_ ? pal.accentR : 0.90f,
                                                perGameScope_ ? pal.accentG : 0.87f,
                                                perGameScope_ ? pal.accentB : 0.82f, 1.0f);
        }

        r.drawRoundedRect(applyBtnX, footerY, applyBtnW, applyBtnH, 4.0f, pal.woodR0 + 0.12f + (applyHov ? 0.10f : 0.0f), pal.woodG0 + 0.10f, pal.woodB0 + 0.08f, 0.98f, 4);
        r.drawRoundedRectOutline(applyBtnX, footerY, applyBtnW, applyBtnH, 4.0f, pal.accentR, pal.accentG, pal.accentB, 0.95f, 1.6f, 4);
        float applyTxtW = eatsbits::ui::glyph::getVectorTextWidth(11.0f, applyLabelStr.c_str());
        eatsbits::ui::glyph::drawVectorText(r, applyLabelStr.c_str(), applyBtnX + (applyBtnW - applyTxtW) * 0.5f, footerY + (applyBtnH - 11.0f) * 0.5f, 11.0f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
    }

    // 7. Nested Modal Overlays (when active)
    if (optionPicker_.isOpen()) {
        optionPicker_.render(r, screenW, screenH, rawMouseX, rawMouseY, pal, isClockwork, timeSec);
    } else if (presetManager_.isOpen()) {
        presetManager_.render(r, screenW, screenH, rawMouseX, rawMouseY, pal, isClockwork, timeSec);
    }
}

bool SettingsDialog::handleMouseButton(
    int button,
    int action,
    float mouseX,
    float mouseY,
    SolitaireBoard& board,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) {
        const bool handled = optionPicker_.handleMouseButton(button, action, mouseX, mouseY, foley);
        int pickedIdx = -1;
        if (optionPicker_.takeSelection(pickedIdx) && pendingOptionApply_) {
            auto fn = std::move(pendingOptionApply_);
            pendingOptionApply_ = nullptr;
            fn(pickedIdx, board, foley);
        }
        std::vector<bool> multiChecked;
        if (optionPicker_.takeMultiSelection(multiChecked) && pendingMultiOptionApply_) {
            pendingMultiOptionApply_(multiChecked, board, foley);
        }
        if (!optionPicker_.isOpen()) {
            pendingMultiOptionApply_ = nullptr;
        }
        return handled;
    }
    if (presetManager_.isOpen()) {
        const bool handled = presetManager_.handleMouseButton(button, action, mouseX, mouseY, foley);
        handlePresetManagerAction(board, foley);
        return handled;
    }
    if (button != 0) return true;
    if (action == 0) {
        draggingVolume_ = false;
        draggingAmbienceVolume_ = false;
        draggingMusicVolume_ = false;
        draggingAmbLayerIdx_ = -1;
        draggingDeviation_ = false;
        draggingPostFxIntensity_ = false;
        peekingPostFx_ = false;
    draggingPostFxIntensity_ = false;
    peekingPostFx_ = false;
        draggingDarkness_ = false;
        draggingLightStrength_ = false;
        draggingLightPad_ = false;
        draggingLightHeight_ = false;
        draggingGoboPad_ = false;
        draggingGoboScale_ = false;
        draggingGoboRotation_ = false;
        draggingGoboSoftness_ = false;
        draggingOverlayPad_ = false;
        draggingOverlayOpacity_ = false;
        draggingOverlayScale_ = false;
        draggingOverlayRotation_ = false;
        draggingOverlaySurfaceBlend_ = false;
        draggingOverlayBlur_ = false;
        draggingDustMotes_ = false;
        draggingRainIntensity_ = false;
        draggingSnowIntensity_ = false;
        draggingLightWaver_ = false;
        draggingLightWaverSpeed_ = false;
        draggingLightFlicker_ = false;
        draggingCloudOpacity_ = false;
        draggingDragTrailSpeed_ = false;
        draggingThemeScrollbar_ = false;
        if (contentScroller_.isPointerDown()) {
            contentScroller_.endDrag();
            return true;
        }
        return true;
    }
    if (action != 1) return true;

    // On mobile, tapping bottom pull handle pill closes drawer
    if (dialogY_ == 0.0f && mouseY >= dialogH_ - 14.0f && mouseY <= dialogH_ + 8.0f) {
        float handleW = 60.0f;
        float handleX = (dialogW_ - handleW) * 0.5f;
        if (mouseX >= handleX && mouseX <= handleX + handleW) {
            revertLiveState(board, foley);
            close();
            return true;
        }
    }

    // Check outside dialog click -> close
    if (mouseX < dialogX_ || mouseX > dialogX_ + dialogW_ || mouseY < dialogY_ || mouseY > dialogY_ + dialogH_) {
        revertLiveState(board, foley);
        close();
        return true;
    }

    // Unified single-source-of-truth hitbox dispatch (header controls + collapsible Advanced drawers)
    for (const auto& hb : hitBoxes_) {
        if (!hb.hit(mouseX, mouseY)) continue;
        switch (hb.id) {
            case HitClose:
                revertLiveState(board, foley);
                close();
                foley.triggerSound(SoundHandles::UiClose, 0.8f);
                return true;
            case HitGistImport:
                if (onOpenGistImport) {
                    foley.triggerSound(FoleySound::WoodClick, 0.8f);
                    onOpenGistImport();
                }
                return true;
            case HitScaleDec:
                tempSettings_.uiScale = SettingsManager::stepUiScale(tempSettings_.uiScale, 1920.0f, 1080.0f, -1);
                if (onUiScaleChanged) onUiScaleChanged(tempSettings_.uiScale);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            case HitScaleInc:
                tempSettings_.uiScale = SettingsManager::stepUiScale(tempSettings_.uiScale, 1920.0f, 1080.0f, +1);
                if (onUiScaleChanged) onUiScaleChanged(tempSettings_.uiScale);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            case HitAdvGame:
                advGameOpen_ = !advGameOpen_;
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
                return true;
            case HitAdvDeck:
                advDeckOpen_ = !advDeckOpen_;
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
                return true;
            case HitAdvScene:
                advSceneOpen_ = !advSceneOpen_;
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
                return true;
            case HitAdvDisplay:
                advDisplayOpen_ = !advDisplayOpen_;
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
                return true;
            case HitAdvAudio:
                advAudioOpen_ = !advAudioOpen_;
                foley.triggerSound(FoleySound::WoodClick, 0.72f);
                return true;
            default:
                break;
        }
    }

    const float headerH = 48.0f;

    // Tab buttons (5 tabs)
    const float tabY = dialogY_ + headerH + 10.0f;
    const float tabH = 32.0f;
    const float tabW = (dialogW_ - 32.0f) / 5.0f;
    for (int t = 0; t < 5; ++t) {
        float tx = dialogX_ + 16.0f + t * tabW;
        if (mouseX >= tx && mouseX <= tx + tabW - 4.0f && mouseY >= tabY && mouseY <= tabY + tabH) {
            if (currentTab_ != t) contentScroller_.reset(0.0f);
            currentTab_ = t;
            editingSeed_ = false;
            foley.triggerSound(SoundHandles::UiTab, 0.75f);
            return true;
        }
    }

    const float contentX = dialogX_ + 16.0f;
    const float contentW = dialogW_ - 32.0f;
    const float tabContentY = (currentTab_ == 1 || currentTab_ == 2) ? (tabY + tabH + 46.0f) : (tabY + tabH + 12.0f);

    if (currentTab_ == 1 || currentTab_ == 2) {
        const float pBarY = tabY + tabH + 8.0f;
        const float pBarH = 28.0f;
        const float saveBtnW = 112.0f;
        const float stepW = contentW - saveBtnW - 8.0f;
        const float stepBtnW = 30.0f;
        const float nextBtnX = contentX + stepW - stepBtnW;
        const float saveBtnX = contentX + stepW + 8.0f;

        if (mouseY >= pBarY && mouseY <= pBarY + pBarH && mouseX >= contentX && mouseX <= contentX + contentW) {
            const auto& presets = SettingsManager::instance().presets();
            if (mouseX >= saveBtnX && mouseX <= saveBtnX + saveBtnW) {
                bool isFork = false;
                const std::string defName = suggestedNewPresetName(isFork);
                contentScroller_.cancelDrag();
                draggingThemeScrollbar_ = false;
                editingSeed_ = false;
                presetManager_.openCreatePrompt(selectedPresetId_, defName, isFork);
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }
            if (mouseX >= contentX && mouseX <= nextBtnX + stepBtnW) {
                int curIdx = -1; // -1 = CUSTOM
                for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
                    if (presets[i].id == selectedPresetId_) { curIdx = i; break; }
                }
                if ((mouseX < contentX + stepBtnW || mouseX >= nextBtnX) && !presets.empty()) {
                    int delta = (mouseX < contentX + stepBtnW) ? -1 : 1;
                    int total = static_cast<int>(presets.size()) + 1;
                    int nextIdx = ((curIdx + 1 + delta + total) % total) - 1;
                    if (nextIdx < 0) {
                        selectedPresetId_.clear();
                    } else {
                        const std::string chosenId = presets[nextIdx].id;
                        if (onApplyPreset) {
                            onApplyPreset(chosenId, perGameScope_, activeGameId_);
                        } else {
                            selectedPresetId_ = chosenId;
                            SettingsManager::applyProfileToSettings(presets[nextIdx].profile, tempSettings_);
                            applyLivePreview(board, foley, tempSettings_);
                        }
                    }
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                } else if (mouseX >= contentX + stepBtnW && mouseX < nextBtnX) {
                    bool isFork = false;
                    const std::string defName = suggestedNewPresetName(isFork);
                    contentScroller_.cancelDrag();
                    draggingThemeScrollbar_ = false;
                    editingSeed_ = false;
                    presetManager_.open(selectedPresetId_, defName, isFork, /*startManage=*/false);
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                }
                return true;
            }
        }
    }

    if (currentTab_ == 0) {
        if (mouseY < contentRectY_ || mouseY > contentRectY_ + contentRectH_ ||
            mouseX < contentRectX_ || mouseX > contentRectX_ + contentRectW_) {
            // Outside scrollable content bounds — fall through to footer buttons
        } else {
            if (contentScroller_.maxOffset() > 1.0f &&
                mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                mouseY >= themeSbTrackY_ && mouseY <= themeSbTrackY_ + themeSbTrackH_) {
                draggingThemeScrollbar_ = true;
                float denom = std::max(1.0f, themeSbTrackH_ - themeSbThumbH_);
                float frac = std::clamp((mouseY - themeSbTrackY_ - themeSbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
                contentScroller_.setOffsetImmediate(frac * contentScroller_.maxOffset());
                return true;
            }
            if (contentScroller_.maxOffset() > 1.0f && contentScroller_.isAnimating() && std::abs(contentScroller_.velocity()) > 55.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }

            float curY = tabContentY + 16.0f - contentScroller_.offset();
            curY += 24.0f; // "RENDER RESOLUTION & PIXEL ART MODE" header
            {
                const float resBtnH = 26.0f;
                const float resGap = 6.0f;
                const float rowW = contentW - 36.0f;
                const float rowX = contentX + 16.0f;

                const RenderResolutionMode stdVals[5] = {
                    RenderResolutionMode::Auto,
                    RenderResolutionMode::Native,
                    RenderResolutionMode::Res1080p,
                    RenderResolutionMode::Res720p,
                    RenderResolutionMode::Res540p
                };
                const float stdBtnW = (rowW - resGap * 4.0f) / 5.0f;
                for (int i = 0; i < 5; ++i) {
                    const float bx = rowX + i * (stdBtnW + resGap);
                    if (mouseX >= bx && mouseX <= bx + stdBtnW && mouseY >= curY && mouseY <= curY + resBtnH) {
                        tempSettings_.renderResolution = stdVals[i];
                        foley.triggerSound(FoleySound::WoodClick, 0.75f);
                        return true;
                    }
                }
                curY += resBtnH + 6.0f;

                const RenderResolutionMode pixVals[2] = {
                    RenderResolutionMode::Pixel720p,
                    RenderResolutionMode::Pixel360p
                };
                const float pixBtnW = (rowW - resGap) * 0.5f;
                for (int i = 0; i < 2; ++i) {
                    const float bx = rowX + i * (pixBtnW + resGap);
                    if (mouseX >= bx && mouseX <= bx + pixBtnW && mouseY >= curY && mouseY <= curY + resBtnH) {
                        tempSettings_.renderResolution = pixVals[i];
                        foley.triggerSound(FoleySound::WoodClick, 0.75f);
                        return true;
                    }
                }
                curY += resBtnH + 5.0f + 18.0f;
            }

            curY += 24.0f; // "DEAL SEED, RANDOMIZATION & STATISTICS" header
            const float seedBoxX = contentX + 16.0f;
            {
                const float rowW = contentW - 36.0f;
                const float btnGap = 10.0f;
                const float btnH = 30.0f;
                const float btnW = (rowW - btnGap) * 0.5f;
                const float statsBtnX = seedBoxX + btnW + btnGap;

                if (mouseX >= seedBoxX && mouseX <= seedBoxX + btnW && mouseY >= curY && mouseY <= curY + btnH) {
                    foley.triggerSound(FoleySound::WoodClick, 0.8f);
                    close();
                    if (onOpenSeedDialog) onOpenSeedDialog();
                    return true;
                }
                if (mouseX >= statsBtnX && mouseX <= statsBtnX + btnW && mouseY >= curY && mouseY <= curY + btnH) {
                    foley.triggerSound(FoleySound::WoodClick, 0.8f);
                    close();
                    if (onOpenStatsDialog) onOpenStatsDialog();
                    return true;
                }
            }

            curY += 42.0f;
            const float checkSize = 18.0f;
            if (mouseX >= seedBoxX && mouseX <= seedBoxX + 340.0f && mouseY >= curY && mouseY <= curY + checkSize + 4.0f) {
                tempSettings_.randomizeOnNewDeal = !tempSettings_.randomizeOnNewDeal;
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }

            curY += 28.0f;
            if (mouseX >= seedBoxX && mouseX <= seedBoxX + 380.0f && mouseY >= curY && mouseY <= curY + checkSize + 4.0f) {
                tempSettings_.guaranteeSolvable = !tempSettings_.guaranteeSolvable;
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }

            curY += 34.0f + 24.0f;
            const float libBtnW = std::min(220.0f, contentW - 32.0f);
            const float libBtnH = 30.0f;
            const float libBtnX = contentX + 16.0f;
            if (mouseX >= libBtnX && mouseX <= libBtnX + libBtnW && mouseY >= curY && mouseY <= curY + libBtnH) {
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                close();
                if (onOpenGameBrowser) onOpenGameBrowser();
                return true;
            }

            curY += libBtnH + 12.0f;
            const auto& favIds = SettingsManager::instance().settings().favorites;
            std::vector<const SolitaireGameDef*> favDefs;
            favDefs.reserve(6);
            for (const auto& id : favIds) {
                if (const auto* def = GameRegistry::instance().findById(id)) {
                    favDefs.push_back(def);
                    if (favDefs.size() >= 6) break;
                }
            }
            if (!favDefs.empty()) {
                const float favBtnW = (contentW - 48.0f) * 0.5f;
                const float favBtnH = 36.0f;
                for (size_t i = 0; i < favDefs.size(); ++i) {
                    float fx = contentX + 16.0f + (static_cast<int>(i % 2) * (favBtnW + 16.0f));
                    float fy = curY + static_cast<int>(i / 2) * (favBtnH + 8.0f);
                    if (mouseX >= fx && mouseX <= fx + favBtnW && mouseY >= fy && mouseY <= fy + favBtnH) {
                        const std::string chosenId = favDefs[i]->id;
                        foley.triggerSound(FoleySound::WoodClick, 0.8f);
                        close();
                        if (onSelectFavoriteGame) onSelectFavoriteGame(chosenId);
                        return true;
                    }
                }
            }
            float favEndY = curY + 24.0f;
            if (!favDefs.empty()) {
                const float favBtnH = 36.0f;
                int rows = static_cast<int>((favDefs.size() + 1) / 2);
                favEndY = curY + rows * (favBtnH + 8.0f);
            }
            curY = favEndY + 10.0f;
            if (!advGameOpen_) {
                if (contentScroller_.maxOffset() > 1.0f) contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
            curY += 38.0f + 24.0f; // + Advanced drawer bar + section header height

            // Auto-Play & Auto-Finish Profiles hit-testing
            {
                const float rowX = contentX + 16.0f;
                const float rowW = contentW - 36.0f;

                // Global Auto-Finish toggle
                if (mouseX >= rowX && mouseX <= rowX + rowW && mouseY >= curY && mouseY <= curY + 22.0f) {
                    tempSettings_.autoFinish = !tempSettings_.autoFinish;
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    return true;
                }
                curY += 28.0f;

                // Connected 5-tab Context Selector bar
                const float ctxTabGap = 3.0f;
                const float ctxTabH = 26.0f;
                const float ctxTabW = (rowW - ctxTabGap * 4.0f) / 5.0f;
                if (mouseY >= curY && mouseY <= curY + ctxTabH) {
                    for (size_t i = 0; i < kAutoPlayContextCount; ++i) {
                        const float bx = rowX + static_cast<float>(i) * (ctxTabW + ctxTabGap);
                        if (mouseX >= bx && mouseX <= bx + ctxTabW) {
                            selectedAutoPlayCtx_ = static_cast<AutoPlayContext>(i);
                            foley.triggerSound(FoleySound::WoodClick, 0.7f);
                            return true;
                        }
                    }
                }
                const float padX = 12.0f;
                const float padTop = 12.0f;
                const float innerX = rowX + padX;
                const float innerW = rowW - padX * 2.0f;
                curY += ctxTabH + padTop;

                AutoPlayProfile& prof = tempSettings_.autoPlayProfile(selectedAutoPlayCtx_);

                // Speed pills + Reset Context button
                const float spdBtnH = 24.0f;
                if (mouseY >= curY && mouseY <= curY + spdBtnH) {
                    const float spdStartX = innerX + 56.0f;
                    const float spdBtnW = 48.0f;
                    const float spdGap = 6.0f;
                    for (int si = 0; si < 4; ++si) {
                        const float bx = spdStartX + static_cast<float>(si) * (spdBtnW + spdGap);
                        if (mouseX >= bx && mouseX <= bx + spdBtnW) {
                            prof.speed = static_cast<AutoPlaySpeed>(si);
                            foley.triggerSound(FoleySound::WoodClick, 0.7f);
                            return true;
                        }
                    }
                    const float resetW = 104.0f;
                    const float resetX = innerX + innerW - resetW;
                    if (mouseX >= resetX && mouseX <= resetX + resetW) {
                        prof = defaultAutoPlayProfile(selectedAutoPlayCtx_);
                        foley.triggerSound(FoleySound::WoodClick, 0.8f);
                        return true;
                    }
                }
                curY += spdBtnH + 14.0f;

                // 2-column grid of per-context FX & UI toggles
                bool* fields[8] = {
                    &prof.fxEnabled,
                    &prof.fxZoomPan,
                    &prof.fxOutline,
                    &prof.fxRuleNotes,
                    &prof.fxDim,
                    &prof.showMoveTrails,
                    &prof.fxParticles,
                    &prof.showTransportBar
                };
                const bool isFxChild[8] = { false, true, true, true, true, false, true, false };
                const float colW = (innerW - 16.0f) * 0.5f;
                const float itemStepY = 25.0f;
                for (int i = 0; i < 8; ++i) {
                    const float ix = innerX + static_cast<float>(i % 2) * (colW + 16.0f);
                    const float iy = curY + static_cast<float>(i / 2) * itemStepY;
                    if (mouseX >= ix && mouseX <= ix + colW && mouseY >= iy && mouseY <= iy + 20.0f) {
                        if (isFxChild[i] && !prof.fxEnabled) {
                            prof.fxEnabled = true;
                            *fields[i] = true;
                        } else {
                            *fields[i] = !(*fields[i]);
                        }
                        foley.triggerSound(FoleySound::WoodClick, 0.7f);
                        return true;
                    }
                }
            }
            if (contentScroller_.maxOffset() > 1.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
        }
    } else if (currentTab_ == 1) {
        if (mouseY < contentRectY_ || mouseY > contentRectY_ + contentRectH_ ||
            mouseX < contentRectX_ || mouseX > contentRectX_ + contentRectW_) {
            // Outside scrollable content bounds — fall through to footer buttons
        } else {
            // Direct scrollbar track/thumb grab (wide 22px hit zone for mouse & touch)
            if (contentScroller_.maxOffset() > 1.0f &&
                mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                mouseY >= themeSbTrackY_ && mouseY <= themeSbTrackY_ + themeSbTrackH_) {
                draggingThemeScrollbar_ = true;
                float denom = std::max(1.0f, themeSbTrackH_ - themeSbThumbH_);
                float frac = std::clamp((mouseY - themeSbTrackY_ - themeSbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
                contentScroller_.setOffsetImmediate(frac * contentScroller_.maxOffset());
                return true;
            }
            if (contentScroller_.maxOffset() > 1.0f && std::abs(contentScroller_.velocity()) > 55.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
            // Track pointer press for touch/empty-space drag scrolling
            const bool onDevSlider = (mouseX >= devTrackX_ && mouseX <= devTrackX_ + devTrackW_ &&
                                      mouseY >= devTrackY_ && mouseY <= devTrackY_ + devTrackH_);
            const bool onPfxSlider = (mouseX >= postFxTrackX_ && mouseX <= postFxTrackX_ + postFxTrackW_ &&
                                      mouseY >= postFxTrackY_ && mouseY <= postFxTrackY_ + postFxTrackH_);
            if (contentScroller_.maxOffset() > 1.0f && !onDevSlider && !onPfxSlider) {
                contentScroller_.beginDrag(mouseX, mouseY);
            }
            float curY = tabContentY + 16.0f - contentScroller_.offset();
            const float rowX = contentX + 16.0f;
            const float rowW = contentW - 36.0f;
        const float rowH = 28.0f;
        const float btnW = 32.0f;
        const float rowGap = 5.0f;
        const float labelX = rowX + btnW + 6.0f;
        const float labelW = rowW - 2.0f * (btnW + 6.0f);
        const float nextX = rowX + rowW - btnW;

        auto testStepper = [&](int& hitZone) -> bool {
            if (mouseY >= curY && mouseY <= curY + rowH) {
                if (mouseX >= rowX && mouseX <= rowX + btnW) {
                    hitZone = -1; // Previous
                    return true;
                }
                if (mouseX >= nextX && mouseX <= nextX + btnW) {
                    hitZone = +1; // Next
                    return true;
                }
                if (mouseX >= labelX && mouseX <= labelX + labelW) {
                    hitZone = 0; // Center label -> open list dialog
                    return true;
                }
            }
            return false;
        };

        int stepZone = 0;

        // 1. Visual Deck & Card Back Showcase hit-testing (arrows cycle; clicking sample card opens selector dialog)
        const DeckShowcaseLayout sc = computeDeckShowcaseLayout(contentX, contentW, curY);
        if (sc.deckPrev.contains(mouseX, mouseY) || sc.deckNext.contains(mouseX, mouseY) || sc.deckCard.contains(mouseX, mouseY)) {
            auto& cache = CardTextureCache::instance();
            const auto& decks = cache.availableDecks();
            if (!decks.empty()) {
                size_t dIdx = cache.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
                const bool isPrev = sc.deckPrev.contains(mouseX, mouseY);
                const bool isNext = sc.deckNext.contains(mouseX, mouseY);
                if (!isPrev && !isNext) {
                    std::vector<OptionListItem> items;
                    items.reserve(decks.size());
                    for (const auto& d : decks) {
                        items.push_back(OptionListItem{d.name, ""});
                    }
                    openOptionPicker(
                        "SELECT DECK",
                        std::move(items),
                        static_cast<int>(dIdx),
                        [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            auto& c = CardTextureCache::instance();
                            const auto& ds = c.availableDecks();
                            if (idx >= 0 && idx < static_cast<int>(ds.size())) {
                                const auto& chosen = ds[static_cast<size_t>(idx)];
                                tempSettings_.deckSlug = chosen.id;
                                tempSettings_.deckTheme = chosen.legacyId;
                                c.updatePreviewCardByDef(chosen, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
                                if (tempSettings_.cardBackId == "auto") {
                                    c.setActiveCardBack("auto");
                                }
                                f.triggerSound(FoleySound::CardSlide, 0.8f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                size_t count = decks.size();
                if (isPrev) {
                    dIdx = (dIdx + count - 1u) % count;
                } else {
                    dIdx = (dIdx + 1u) % count;
                }
                tempSettings_.deckSlug = decks[dIdx].id;
                tempSettings_.deckTheme = decks[dIdx].legacyId;
                cache.updatePreviewCardByDef(decks[dIdx], tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
            }
            if (tempSettings_.cardBackId == "auto") {
                CardTextureCache::instance().setActiveCardBack("auto");
            }
            foley.triggerSound(FoleySound::CardSlide, 0.8f);
            return true;
        }

        if (sc.backPrev.contains(mouseX, mouseY) || sc.backNext.contains(mouseX, mouseY) || sc.backCard.contains(mouseX, mouseY)) {
            const bool isPrev = sc.backPrev.contains(mouseX, mouseY);
            const bool isNext = sc.backNext.contains(mouseX, mouseY);
            if (!isPrev && !isNext) {
                const std::string slug = CardTextureCache::instance().currentDeckSlug();
                const auto available = CardBackRegistry::instance().getAvailableBacks(slug);
                if (!available.empty()) {
                    int curIdx = 0;
                    std::vector<OptionListItem> items;
                    std::vector<std::string> ids;
                    items.reserve(available.size());
                    ids.reserve(available.size());
                    for (size_t i = 0; i < available.size(); ++i) {
                        if (available[i].id == tempSettings_.cardBackId) {
                            curIdx = static_cast<int>(i);
                        }
                        items.push_back(OptionListItem{available[i].displayName, ""});
                        ids.push_back(available[i].id);
                    }
                    openOptionPicker(
                        "SELECT CARD BACK",
                        std::move(items),
                        curIdx,
                        [this, ids = std::move(ids)](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (idx >= 0 && idx < static_cast<int>(ids.size())) {
                                tempSettings_.cardBackId = ids[static_cast<size_t>(idx)];
                                CardTextureCache::instance().setActiveCardBack(tempSettings_.cardBackId);
                                f.triggerSound(FoleySound::CardSlide, 0.8f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
            }
            CardTextureCache::instance().cycleCardBack(tempSettings_.cardBackId, isPrev ? -1 : +1);
            CardTextureCache::instance().setActiveCardBack(tempSettings_.cardBackId);
            foley.triggerSound(FoleySound::CardSlide, 0.8f);
            return true;
        }
        curY = sc.nextCurY;

        // 2a. Custom Studio Card Back controls (Seed + Customize toggle shown by default; detailed layers expand on toggle)
        if (tempSettings_.cardBackId == "custom_studio") {
            auto& cbCfg = tempSettings_.customCardBack;
            auto applyCustomBack = [&]() {
                CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
            };

            // Back Seed (Roll) — always exposed; populates all individual controls deterministically so user can tweak after
            if (testStepper(stepZone)) {
                int nextSeed = static_cast<int>(cbCfg.seed) + (stepZone < 0 ? -1 : 1);
                if (stepZone == 0) {
                    nextSeed = static_cast<int>((cbCfg.seed * 1103515245u + 12345u) % 9999u) + 1;
                }
                if (nextSeed < 1) nextSeed = 9999;
                if (nextSeed > 9999) nextSeed = 1;
                randomizeCustomCardBackFromSeed(cbCfg, static_cast<uint32_t>(nextSeed));
                applyCustomBack();
                foley.triggerSound(FoleySound::CardSlide, 0.85f);
                return true;
            }
            curY += rowH + rowGap;

            // Expand/collapse toggle for detailed layer customization
            if (testStepper(stepZone)) {
                showCustomBackDetails_ = !showCustomBackDetails_;
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }
            curY += rowH + rowGap;

            if (showCustomBackDetails_) {
                auto& bgSys = ProceduralBackgroundSystem::instance();
                const auto& themes = bgSys.availableThemes();
                size_t bgIdx = bgSys.findThemeIndex(cbCfg.backgroundThemeId, TableThemeId::Count);
                const TableThemeDef* bgDef = bgSys.getThemeDef(bgIdx);
                if (!bgDef && !themes.empty()) { bgIdx = 0; bgDef = &themes[0]; }

                // Background Theme
                if (testStepper(stepZone)) {
                    if (!themes.empty()) {
                        if (stepZone == 0) {
                            std::vector<OptionListItem> items;
                            items.reserve(themes.size());
                            for (const auto& t : themes) {
                                items.push_back(OptionListItem{t.name, ""});
                            }
                            openOptionPicker(
                                "SELECT BACK THEME",
                                std::move(items),
                                static_cast<int>(bgIdx),
                                [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                    const auto& ts = ProceduralBackgroundSystem::instance().availableThemes();
                                    if (idx >= 0 && idx < static_cast<int>(ts.size())) {
                                        const auto& chosen = ts[static_cast<size_t>(idx)];
                                        tempSettings_.customCardBack.backgroundThemeId = chosen.id;
                                        tempSettings_.customCardBack.backgroundOptionId =
                                            chosen.options.empty() ? "" : chosen.options.front().id;
                                        CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
                                        f.triggerSound(FoleySound::CardSlide, 0.8f);
                                    }
                                }
                            );
                            foley.triggerSound(FoleySound::WoodClick, 0.65f);
                            return true;
                        }
                        const int n = static_cast<int>(themes.size());
                        const int nextIdx = (static_cast<int>(bgIdx) + (stepZone < 0 ? -1 : 1) + n) % n;
                        const auto& chosen = themes[static_cast<size_t>(nextIdx)];
                        cbCfg.backgroundThemeId = chosen.id;
                        cbCfg.backgroundOptionId = chosen.options.empty() ? "" : chosen.options.front().id;
                        applyCustomBack();
                        foley.triggerSound(FoleySound::CardSlide, 0.8f);
                    }
                    return true;
                }
                curY += rowH + rowGap;

                // Background Theme Sub-Option
                if (bgDef && !bgDef->options.empty()) {
                    size_t optIdx = 0;
                    for (size_t i = 0; i < bgDef->options.size(); ++i) {
                        if (bgDef->options[i].id == cbCfg.backgroundOptionId) { optIdx = i; break; }
                    }
                    if (testStepper(stepZone)) {
                        if (stepZone == 0) {
                            std::vector<OptionListItem> items;
                            std::vector<std::string> optIds;
                            items.reserve(bgDef->options.size());
                            optIds.reserve(bgDef->options.size());
                            for (const auto& o : bgDef->options) {
                                items.push_back(OptionListItem{o.name, ""});
                                optIds.push_back(o.id);
                            }
                            std::string title = "SELECT BACK " + (bgDef->optionLabel.empty() ? std::string("VARIANT") : bgDef->optionLabel);
                            openOptionPicker(
                                title,
                                std::move(items),
                                static_cast<int>(optIdx),
                                [this, optIds = std::move(optIds)](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                    if (idx >= 0 && idx < static_cast<int>(optIds.size())) {
                                        tempSettings_.customCardBack.backgroundOptionId = optIds[static_cast<size_t>(idx)];
                                        CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
                                        f.triggerSound(FoleySound::CardSlide, 0.8f);
                                    }
                                }
                            );
                            foley.triggerSound(FoleySound::WoodClick, 0.65f);
                            return true;
                        }
                        const int n = static_cast<int>(bgDef->options.size());
                        const int nextOpt = (static_cast<int>(optIdx) + (stepZone < 0 ? -1 : 1) + n) % n;
                        cbCfg.backgroundOptionId = bgDef->options[static_cast<size_t>(nextOpt)].id;
                        applyCustomBack();
                        foley.triggerSound(FoleySound::CardSlide, 0.8f);
                        return true;
                    }
                    curY += rowH + rowGap;
                }

                // Fill Style
                if (testStepper(stepZone)) {
                    constexpr int kCount = static_cast<int>(CustomBackFillStyle::Count);
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        for (int i = 0; i < kCount; ++i) {
                            items.push_back(OptionListItem{customBackFillStyleName(static_cast<CustomBackFillStyle>(i)), ""});
                        }
                        openOptionPicker(
                            "SELECT BACK FILL",
                            std::move(items),
                            static_cast<int>(cbCfg.fillStyle),
                            [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                if (idx >= 0 && idx < kCount) {
                                    tempSettings_.customCardBack.fillStyle = static_cast<CustomBackFillStyle>(idx);
                                    CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
                                    f.triggerSound(FoleySound::CardSlide, 0.8f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    const int next = (static_cast<int>(cbCfg.fillStyle) + (stepZone < 0 ? -1 : 1) + kCount) % kCount;
                    cbCfg.fillStyle = static_cast<CustomBackFillStyle>(next);
                    applyCustomBack();
                    foley.triggerSound(FoleySound::CardSlide, 0.8f);
                    return true;
                }
                curY += rowH + rowGap;

                // Frame Style
                if (testStepper(stepZone)) {
                    constexpr int kCount = static_cast<int>(CustomBackFrameStyle::Count);
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        for (int i = 0; i < kCount; ++i) {
                            items.push_back(OptionListItem{customBackFrameStyleName(static_cast<CustomBackFrameStyle>(i)), ""});
                        }
                        openOptionPicker(
                            "SELECT BACK FRAME",
                            std::move(items),
                            static_cast<int>(cbCfg.frameStyle),
                            [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                if (idx >= 0 && idx < kCount) {
                                    tempSettings_.customCardBack.frameStyle = static_cast<CustomBackFrameStyle>(idx);
                                    CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
                                    f.triggerSound(FoleySound::CardSlide, 0.8f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    const int next = (static_cast<int>(cbCfg.frameStyle) + (stepZone < 0 ? -1 : 1) + kCount) % kCount;
                    cbCfg.frameStyle = static_cast<CustomBackFrameStyle>(next);
                    applyCustomBack();
                    foley.triggerSound(FoleySound::CardSlide, 0.8f);
                    return true;
                }
                curY += rowH + rowGap;

                // Trim Finish
                if (cbCfg.frameStyle != CustomBackFrameStyle::None || cbCfg.centerArt != CustomBackCenterArt::None) {
                    if (testStepper(stepZone)) {
                        constexpr int kCount = static_cast<int>(CustomBackTrimFinish::Count);
                        if (stepZone == 0) {
                            std::vector<OptionListItem> items;
                            for (int i = 0; i < kCount; ++i) {
                                items.push_back(OptionListItem{customBackTrimFinishName(static_cast<CustomBackTrimFinish>(i)), ""});
                            }
                            openOptionPicker(
                                "SELECT BACK TRIM",
                                std::move(items),
                                static_cast<int>(cbCfg.trimFinish),
                                [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                    if (idx >= 0 && idx < kCount) {
                                        tempSettings_.customCardBack.trimFinish = static_cast<CustomBackTrimFinish>(idx);
                                        CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
                                        f.triggerSound(FoleySound::CardSlide, 0.8f);
                                    }
                                }
                            );
                            foley.triggerSound(FoleySound::WoodClick, 0.65f);
                            return true;
                        }
                        const int next = (static_cast<int>(cbCfg.trimFinish) + (stepZone < 0 ? -1 : 1) + kCount) % kCount;
                        cbCfg.trimFinish = static_cast<CustomBackTrimFinish>(next);
                        applyCustomBack();
                        foley.triggerSound(FoleySound::CardSlide, 0.8f);
                        return true;
                    }
                    curY += rowH + rowGap;

                    // Art Blend Mode
                    if (testStepper(stepZone)) {
                        constexpr int kCount = static_cast<int>(CustomBackBlendMode::Count);
                        if (stepZone == 0) {
                            std::vector<OptionListItem> items;
                            for (int i = 0; i < kCount; ++i) {
                                items.push_back(OptionListItem{customBackBlendModeName(static_cast<CustomBackBlendMode>(i)), ""});
                            }
                            openOptionPicker(
                                "SELECT ART BLEND",
                                std::move(items),
                                static_cast<int>(cbCfg.blendMode),
                                [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                    if (idx >= 0 && idx < kCount) {
                                        tempSettings_.customCardBack.blendMode = static_cast<CustomBackBlendMode>(idx);
                                        CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
                                        f.triggerSound(FoleySound::CardSlide, 0.8f);
                                    }
                                }
                            );
                            foley.triggerSound(FoleySound::WoodClick, 0.65f);
                            return true;
                        }
                        const int next = (static_cast<int>(cbCfg.blendMode) + (stepZone < 0 ? -1 : 1) + kCount) % kCount;
                        cbCfg.blendMode = static_cast<CustomBackBlendMode>(next);
                        applyCustomBack();
                        foley.triggerSound(FoleySound::CardSlide, 0.8f);
                        return true;
                    }
                    curY += rowH + rowGap;
                }

                // Center Art
                if (testStepper(stepZone)) {
                    constexpr int kCount = static_cast<int>(CustomBackCenterArt::Count);
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        for (int i = 0; i < kCount; ++i) {
                            items.push_back(OptionListItem{customBackCenterArtName(static_cast<CustomBackCenterArt>(i)), ""});
                        }
                        openOptionPicker(
                            "SELECT CENTER ART",
                            std::move(items),
                            static_cast<int>(cbCfg.centerArt),
                            [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                if (idx >= 0 && idx < kCount) {
                                    tempSettings_.customCardBack.centerArt = static_cast<CustomBackCenterArt>(idx);
                                    CardTextureCache::instance().setCustomCardBackConfig(tempSettings_.customCardBack);
                                    f.triggerSound(FoleySound::CardSlide, 0.8f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    const int next = (static_cast<int>(cbCfg.centerArt) + (stepZone < 0 ? -1 : 1) + kCount) % kCount;
                    cbCfg.centerArt = static_cast<CustomBackCenterArt>(next);
                    applyCustomBack();
                    foley.triggerSound(FoleySound::CardSlide, 0.8f);
                    return true;
                }
                curY += rowH + rowGap;

                // Center Art Mirrored
                if (cbCfg.centerArt != CustomBackCenterArt::None) {
                    if (testStepper(stepZone)) {
                        cbCfg.centerArtMirrored = !cbCfg.centerArtMirrored;
                        applyCustomBack();
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    curY += rowH + rowGap;
                }
            }
        }

        // 2b. Animate Card Back (opt-in toggle when the selected card back supports live GPU animation)
        const bool showAnimateBack = CardTextureCache::instance().cardBackSupportsAnimation(tempSettings_.cardBackId);
        if (showAnimateBack) {
            if (testStepper(stepZone)) {
                tempSettings_.animateCardBacks = !tempSettings_.animateCardBacks;
                CardTextureCache::instance().setAnimateCardBacks(tempSettings_.animateCardBacks);
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }
            curY += rowH + rowGap;
        }

        // 2b. Deck / Low-Poly Seed (when a seeded deck or seeded card back is active; stays stepper-only)
        const bool deckUsesSeed = CardTextureCache::instance().deckSupportsSeed(
                                      tempSettings_.deckSlug, tempSettings_.deckTheme);
        const bool showSeedOption = deckUsesSeed ||
                                    CardTextureCache::instance().cardBackSupportsSeed(tempSettings_.cardBackId);
        if (showSeedOption) {
            if (testStepper(stepZone)) {
                const int seedDelta = (stepZone < 0) ? -1 : 1;
                int nextSeed = static_cast<int>(tempSettings_.lowPolySeed) + seedDelta;
                if (nextSeed < 1) nextSeed = 999;
                if (nextSeed > 999) nextSeed = 1;
                tempSettings_.lowPolySeed = static_cast<uint32_t>(nextSeed);
                auto& cache = CardTextureCache::instance();
                cache.setLowPolySeed(tempSettings_.lowPolySeed);
                if (deckUsesSeed) {
                    const size_t dIdx = cache.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
                    if (const auto* def = cache.getDeckDef(dIdx)) {
                        cache.updatePreviewCardByDef(*def, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
                    } else {
                        cache.updatePreviewCard(tempSettings_.deckTheme, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
                    }
                }
                foley.triggerSound(FoleySound::CardSlide, 0.8f);
                return true;
            }
            curY += rowH + rowGap;
        }
        curY += 8.0f - rowGap;
        if (!advDeckOpen_) {
            if (contentScroller_.maxOffset() > 1.0f) contentScroller_.beginDrag(mouseX, mouseY);
            return true;
        }
        curY += 38.0f + 24.0f; // Advanced drawer bar + header

        // 2b. Card Style Shader
        {
            const auto cardStyles = PostFxSystem::instance().availableCardStyles();
            size_t curStyleIdx = 0;
            for (size_t i = 0; i < cardStyles.size(); ++i) {
                if (cardStyles[i]->id == tempSettings_.cardStyleId) { curStyleIdx = i; break; }
            }
            const PostFxDef* curStyleDef = (!cardStyles.empty() && curStyleIdx < cardStyles.size()) ? cardStyles[curStyleIdx] : nullptr;

            if (testStepper(stepZone) && !cardStyles.empty()) {
                if (stepZone == 0) {
                    std::vector<OptionListItem> items;
                    items.reserve(cardStyles.size());
                    for (const auto* sdef : cardStyles) {
                        items.push_back(OptionListItem{sdef->name, ""});
                    }
                    openOptionPicker(
                        "SELECT CARD STYLE",
                        std::move(items),
                        static_cast<int>(curStyleIdx),
                        [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            const auto styles = PostFxSystem::instance().availableCardStyles();
                            if (idx >= 0 && idx < static_cast<int>(styles.size())) {
                                const PostFxDef* chosen = styles[static_cast<size_t>(idx)];
                                tempSettings_.cardStyleId = chosen->id;
                                tempSettings_.cardStyleOption = chosen->options.empty() ? "" : chosen->options[0].id;
                                tempSettings_.cardColorMode = CardColorMode::None;
                                CardTextureCache::instance().setPreviewCardStyle(tempSettings_.cardStyleId, tempSettings_.cardStyleOption);
                                f.triggerSound(FoleySound::WoodClick, 0.7f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                size_t nextIdx = (stepZone < 0)
                    ? ((curStyleIdx + cardStyles.size() - 1) % cardStyles.size())
                    : ((curStyleIdx + 1) % cardStyles.size());
                const PostFxDef* nextDef = cardStyles[nextIdx];
                tempSettings_.cardStyleId = nextDef->id;
                tempSettings_.cardStyleOption = nextDef->options.empty() ? "" : nextDef->options[0].id;
                tempSettings_.cardColorMode = CardColorMode::None;
                CardTextureCache::instance().setPreviewCardStyle(tempSettings_.cardStyleId, tempSettings_.cardStyleOption);
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }
            curY += rowH + rowGap;

            // 2c. Card Style Preset / Sub-option
            if (curStyleDef && !curStyleDef->options.empty()) {
                size_t curOptIdx = 0;
                for (size_t i = 0; i < curStyleDef->options.size(); ++i) {
                    if (curStyleDef->options[i].id == tempSettings_.cardStyleOption) { curOptIdx = i; break; }
                }
                if (testStepper(stepZone)) {
                    const size_t optCount = curStyleDef->options.size();
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        items.reserve(optCount);
                        for (const auto& opt : curStyleDef->options) {
                            items.push_back(OptionListItem{opt.name, ""});
                        }
                        std::string title = "SELECT " + (curStyleDef->optionLabel.empty() ? std::string("PRESET") : curStyleDef->optionLabel);
                        openOptionPicker(
                            title,
                            std::move(items),
                            static_cast<int>(curOptIdx),
                            [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                const PostFxDef* def = PostFxSystem::instance().getCardStyleById(tempSettings_.cardStyleId);
                                if (def && idx >= 0 && idx < static_cast<int>(def->options.size())) {
                                    tempSettings_.cardStyleOption = def->options[static_cast<size_t>(idx)].id;
                                    tempSettings_.cardColorMode = CardColorMode::None;
                                    CardTextureCache::instance().setPreviewCardStyle(tempSettings_.cardStyleId, tempSettings_.cardStyleOption);
                                    f.triggerSound(FoleySound::WoodClick, 0.7f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    size_t nextOpt = (stepZone < 0) ? ((curOptIdx + optCount - 1) % optCount) : ((curOptIdx + 1) % optCount);
                    tempSettings_.cardStyleOption = curStyleDef->options[nextOpt].id;
                    tempSettings_.cardColorMode = CardColorMode::None;
                    CardTextureCache::instance().setPreviewCardStyle(tempSettings_.cardStyleId, tempSettings_.cardStyleOption);
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    return true;
                }
                curY += rowH + rowGap;
            }

            // 2d. Animate Card Style (opt-in toggle when the selected card style supports live GPU animation)
            if (curStyleDef && curStyleDef->supportsAnimation) {
                if (testStepper(stepZone)) {
                    tempSettings_.animateCardStyles = !tempSettings_.animateCardStyles;
                    CardTextureCache::instance().setAnimateCardStyles(tempSettings_.animateCardStyles);
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                curY += rowH + rowGap;
            }
        }

        // 3. Stock
        if (testStepper(stepZone)) {
            constexpr uint8_t count = static_cast<uint8_t>(CardStock::Count);
            if (stepZone == 0) {
                std::vector<OptionListItem> items;
                items.reserve(count);
                for (uint8_t i = 0; i < count; ++i) {
                    items.push_back(OptionListItem{CardTextureCache::cardStockName(static_cast<CardStock>(i)), ""});
                }
                openOptionPicker(
                    "SELECT CARD STOCK",
                    std::move(items),
                    static_cast<int>(tempSettings_.cardStock),
                    [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                        if (idx >= 0 && idx < static_cast<int>(CardStock::Count)) {
                            tempSettings_.cardStock = static_cast<CardStock>(idx);
                            auto& c = CardTextureCache::instance();
                            size_t dIdx = c.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
                            if (const auto* def = c.getDeckDef(dIdx)) {
                                c.updatePreviewCardByDef(*def, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
                            } else {
                                c.updatePreviewCard(tempSettings_.deckTheme, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
                            }
                            f.triggerSound(FoleySound::WoodClick, 0.7f);
                        }
                    }
                );
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }
            if (stepZone < 0) {
                tempSettings_.cardStock = static_cast<CardStock>((static_cast<uint8_t>(tempSettings_.cardStock) + count - 1u) % count);
            } else {
                tempSettings_.cardStock = static_cast<CardStock>((static_cast<uint8_t>(tempSettings_.cardStock) + 1u) % count);
            }
            auto& cache = CardTextureCache::instance();
            size_t dIdx = cache.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
            if (const auto* def = cache.getDeckDef(dIdx)) {
                cache.updatePreviewCardByDef(*def, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
            } else {
                cache.updatePreviewCard(tempSettings_.deckTheme, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
            }
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
            return true;
        }
        curY += rowH + rowGap;

        // 4. Wear
        if (testStepper(stepZone)) {
            constexpr uint8_t count = static_cast<uint8_t>(CardWearLevel::Count);
            if (stepZone == 0) {
                std::vector<OptionListItem> items;
                items.reserve(count);
                for (uint8_t i = 0; i < count; ++i) {
                    items.push_back(OptionListItem{CardTextureCache::cardWearLevelName(static_cast<CardWearLevel>(i)), ""});
                }
                openOptionPicker(
                    "SELECT CARD WEAR",
                    std::move(items),
                    static_cast<int>(tempSettings_.cardWear),
                    [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                        if (idx >= 0 && idx < static_cast<int>(CardWearLevel::Count)) {
                            tempSettings_.cardWear = static_cast<CardWearLevel>(idx);
                            auto& c = CardTextureCache::instance();
                            size_t dIdx = c.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
                            if (const auto* def = c.getDeckDef(dIdx)) {
                                c.updatePreviewCardByDef(*def, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
                            } else {
                                c.updatePreviewCard(tempSettings_.deckTheme, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
                            }
                            f.triggerSound(FoleySound::WoodClick, 0.7f);
                        }
                    }
                );
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }
            if (stepZone < 0) {
                tempSettings_.cardWear = static_cast<CardWearLevel>((static_cast<uint8_t>(tempSettings_.cardWear) + count - 1u) % count);
            } else {
                tempSettings_.cardWear = static_cast<CardWearLevel>((static_cast<uint8_t>(tempSettings_.cardWear) + 1u) % count);
            }
            auto& cache = CardTextureCache::instance();
            size_t dIdx = cache.findDeckIndex(tempSettings_.deckSlug, tempSettings_.deckTheme);
            if (const auto* def = cache.getDeckDef(dIdx)) {
                cache.updatePreviewCardByDef(*def, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
            } else {
                cache.updatePreviewCard(tempSettings_.deckTheme, tempSettings_.cardWear, tempSettings_.cardStock, tempSettings_.cardColorMode);
            }
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
            return true;
        }
        curY += rowH + rowGap;

        // 5. Corners
        if (testStepper(stepZone)) {
            constexpr uint8_t count = static_cast<uint8_t>(CardCornerStyle::Count);
            if (stepZone == 0) {
                std::vector<OptionListItem> items;
                items.reserve(count);
                for (uint8_t i = 0; i < count; ++i) {
                    items.push_back(OptionListItem{cornerStyleCleanName(static_cast<CardCornerStyle>(i)), ""});
                }
                openOptionPicker(
                    "SELECT CARD CORNERS",
                    std::move(items),
                    static_cast<int>(tempSettings_.cardCorners),
                    [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                        if (idx >= 0 && idx < static_cast<int>(CardCornerStyle::Count)) {
                            tempSettings_.cardCorners = static_cast<CardCornerStyle>(idx);
                            CardTextureCache::instance().setCornerStyle(tempSettings_.cardCorners);
                            f.triggerSound(FoleySound::WoodClick, 0.7f);
                        }
                    }
                );
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }
            if (stepZone < 0) {
                tempSettings_.cardCorners = static_cast<CardCornerStyle>((static_cast<uint8_t>(tempSettings_.cardCorners) + count - 1u) % count);
            } else {
                tempSettings_.cardCorners = static_cast<CardCornerStyle>((static_cast<uint8_t>(tempSettings_.cardCorners) + 1u) % count);
            }
            CardTextureCache::instance().setCornerStyle(tempSettings_.cardCorners);
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
            return true;
        }
        curY += rowH + 8.0f + 24.0f; // Row 5 + spacing + header

        // 6. Deviation slider hit test
        if (mouseX >= devTrackX_ && mouseX <= devTrackX_ + devTrackW_ &&
            mouseY >= devTrackY_ && mouseY <= devTrackY_ + devTrackH_) {
            float pct = std::clamp((mouseX - devTrackX_) / devTrackW_, 0.0f, 1.0f);
            tempSettings_.cardDeviation = pct;
            board.setCardDeviation(pct);
            draggingDeviation_ = true;
            foley.triggerSound(FoleySound::CardSlide, 0.55f);
            return true;
        }

        // Deviation Preset / Zero button hit test
        const float devBtnX = devTrackX_ + devTrackW_ + 12.0f;
        const float devBtnW = 104.0f;
        if (mouseX >= devBtnX && mouseX <= devBtnX + devBtnW &&
            mouseY >= devTrackY_ && mouseY <= devTrackY_ + devTrackH_) {
            if (tempSettings_.cardDeviation <= 0.005f) {
                tempSettings_.cardDeviation = 0.25f; // Jump to subtle default
            } else {
                tempSettings_.cardDeviation = 0.0f; // Zero it out
            }
            board.setCardDeviation(tempSettings_.cardDeviation);
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        if (contentScroller_.isPointerDown()) {
            return true;
        }
        } // end else inside scrollable content bounds
    } else if (currentTab_ == 2) {
        // --- TAB 2: SCENE HIT-TESTING ---
        if (mouseY >= contentRectY_ && mouseY <= contentRectY_ + contentRectH_ &&
            mouseX >= contentRectX_ && mouseX <= contentRectX_ + contentRectW_) {
            if (contentScroller_.maxOffset() > 1.0f &&
                mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                mouseY >= themeSbTrackY_ && mouseY <= themeSbTrackY_ + themeSbTrackH_) {
                draggingThemeScrollbar_ = true;
                float denom = std::max(1.0f, themeSbTrackH_ - themeSbThumbH_);
                float frac = std::clamp((mouseY - themeSbTrackY_ - themeSbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
                contentScroller_.setOffsetImmediate(frac * contentScroller_.maxOffset());
                return true;
            }
            if (contentScroller_.maxOffset() > 1.0f && std::abs(contentScroller_.velocity()) > 55.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
            // Trackpads & sliders first
            if (tempSettings_.tableOverlayPattern != 0) {
                if (mouseX >= overlayPadX_ && mouseX <= overlayPadX_ + overlayPadW_ &&
                    mouseY >= overlayPadY_ && mouseY <= overlayPadY_ + overlayPadH_) {
                    const float rx0 = overlayPadX_ + overlayPadW_ - 30.0f;
                    const float ry0 = overlayPadY_ + 3.0f;
                    if (mouseX >= rx0 && mouseX <= rx0 + 27.0f && mouseY >= ry0 && mouseY <= ry0 + 13.0f) {
                        tempSettings_.tableOverlayOffsetX = 0.0f;
                        tempSettings_.tableOverlayOffsetY = 0.0f;
                        tempSettings_.tableOverlayScale = 1.0f;
                        tempSettings_.tableOverlayRotation = 0.0f;
                        foley.triggerSound(FoleySound::WoodClick, 0.7f);
                        return true;
                    }
                    draggingOverlayPad_ = true;
                    const float u = std::clamp((mouseX - (overlayPadX_ + 6.0f)) / std::max(1.0f, overlayPadW_ - 12.0f), 0.0f, 1.0f);
                    const float v = std::clamp((mouseY - (overlayPadY_ + 6.0f)) / std::max(1.0f, overlayPadH_ - 12.0f), 0.0f, 1.0f);
                    float ox = -0.75f + u * 1.50f;
                    float oy = -0.75f + v * 1.50f;
                    if (std::abs(ox) < 0.03f && std::abs(oy) < 0.03f) { ox = 0.0f; oy = 0.0f; }
                    tempSettings_.tableOverlayOffsetX = ox;
                    tempSettings_.tableOverlayOffsetY = oy;
                    return true;
                }
                if (mouseX >= overlayOpacityTrackX_ && mouseX <= overlayOpacityTrackX_ + overlayOpacityTrackW_ &&
                    mouseY >= overlayOpacityTrackY_ && mouseY <= overlayOpacityTrackY_ + overlayOpacityTrackH_) {
                    draggingOverlayOpacity_ = true;
                    tempSettings_.tableOverlayOpacity = std::clamp((mouseX - overlayOpacityTrackX_) / overlayOpacityTrackW_, 0.0f, 1.0f);
                    return true;
                }
                if (mouseX >= overlayScaleTrackX_ && mouseX <= overlayScaleTrackX_ + overlayScaleTrackW_ &&
                    mouseY >= overlayScaleTrackY_ && mouseY <= overlayScaleTrackY_ + overlayScaleTrackH_) {
                    draggingOverlayScale_ = true;
                    float pct = std::clamp((mouseX - overlayScaleTrackX_) / overlayScaleTrackW_, 0.0f, 1.0f);
                    float sc = 0.40f + pct * 2.10f;
                    if (std::abs(sc - 1.0f) < 0.03f) sc = 1.0f;
                    tempSettings_.tableOverlayScale = sc;
                    return true;
                }
                if (mouseX >= overlayRotTrackX_ && mouseX <= overlayRotTrackX_ + overlayRotTrackW_ &&
                    mouseY >= overlayRotTrackY_ && mouseY <= overlayRotTrackY_ + overlayRotTrackH_) {
                    draggingOverlayRotation_ = true;
                    float pct = std::clamp((mouseX - overlayRotTrackX_) / overlayRotTrackW_, 0.0f, 1.0f);
                    float deg = -180.0f + pct * 360.0f;
                    if (std::abs(deg) < 3.0f) deg = 0.0f;
                    else if (std::abs(deg - 90.0f) < 3.0f) deg = 90.0f;
                    else if (std::abs(deg + 90.0f) < 3.0f) deg = -90.0f;
                    tempSettings_.tableOverlayRotation = deg;
                    return true;
                }
                if (mouseX >= overlaySurfaceTrackX_ && mouseX <= overlaySurfaceTrackX_ + overlaySurfaceTrackW_ &&
                    mouseY >= overlaySurfaceTrackY_ && mouseY <= overlaySurfaceTrackY_ + overlaySurfaceTrackH_) {
                    draggingOverlaySurfaceBlend_ = true;
                    float pct = std::clamp((mouseX - overlaySurfaceTrackX_) / overlaySurfaceTrackW_, 0.0f, 1.0f);
                    if (pct < 0.03f) pct = 0.0f;
                    tempSettings_.tableOverlaySurfaceBlend = pct;
                    return true;
                }
                if (mouseX >= overlayBlurTrackX_ && mouseX <= overlayBlurTrackX_ + overlayBlurTrackW_ &&
                    mouseY >= overlayBlurTrackY_ && mouseY <= overlayBlurTrackY_ + overlayBlurTrackH_) {
                    draggingOverlayBlur_ = true;
                    float pct = std::clamp((mouseX - overlayBlurTrackX_) / overlayBlurTrackW_, 0.0f, 1.0f);
                    if (pct < 0.03f) pct = 0.0f;
                    tempSettings_.tableOverlayBlur = pct;
                    return true;
                }
            }
            if (mouseX >= lightPadX_ && mouseX <= lightPadX_ + lightPadW_ &&
                mouseY >= lightPadY_ && mouseY <= lightPadY_ + lightPadH_) {
                const float rx0 = lightPadX_ + lightPadW_ - 30.0f;
                const float ry0 = lightPadY_ + 3.0f;
                if (mouseX >= rx0 && mouseX <= rx0 + 27.0f && mouseY >= ry0 && mouseY <= ry0 + 13.0f) {
                    tempSettings_.lightAngle = LightAngle::Overhead;
                    DynamicLightController::getPresetPosition(LightAngle::Overhead, tempSettings_.lightPosX, tempSettings_.lightPosY, tempSettings_.lightHeight);
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    return true;
                }
                draggingLightPad_ = true;
                const float u = std::clamp((mouseX - (lightPadX_ + 6.0f)) / std::max(1.0f, lightPadW_ - 12.0f), 0.0f, 1.0f);
                const float v = std::clamp((mouseY - (lightPadY_ + 6.0f)) / std::max(1.0f, lightPadH_ - 12.0f), 0.0f, 1.0f);
                tempSettings_.lightPosX = -0.40f + u * 1.80f;
                tempSettings_.lightPosY = -0.40f + v * 1.80f;
                tempSettings_.lightAngle = LightAngle::Custom;
                return true;
            }
            if (mouseX >= lightHeightTrackX_ && mouseX <= lightHeightTrackX_ + lightHeightTrackW_ &&
                mouseY >= lightHeightTrackY_ && mouseY <= lightHeightTrackY_ + lightHeightTrackH_) {
                draggingLightHeight_ = true;
                float pct = std::clamp((mouseX - lightHeightTrackX_) / lightHeightTrackW_, 0.0f, 1.0f);
                tempSettings_.lightHeight = 160.0f + pct * 540.0f;
                tempSettings_.lightAngle = LightAngle::Custom;
                return true;
            }
            if (mouseX >= lightStrTrackX_ && mouseX <= lightStrTrackX_ + lightStrTrackW_ &&
                mouseY >= lightStrTrackY_ && mouseY <= lightStrTrackY_ + lightStrTrackH_) {
                draggingLightStrength_ = true;
                tempSettings_.lightStrength = std::clamp((mouseX - lightStrTrackX_) / lightStrTrackW_, 0.0f, 1.0f) * 2.0f;
                return true;
            }
            if (mouseX >= lightFlickerTrackX_ && mouseX <= lightFlickerTrackX_ + lightFlickerTrackW_ &&
                mouseY >= lightFlickerTrackY_ && mouseY <= lightFlickerTrackY_ + lightFlickerTrackH_) {
                draggingLightFlicker_ = true;
                tempSettings_.lightFlicker = std::clamp((mouseX - lightFlickerTrackX_) / lightFlickerTrackW_, 0.0f, 1.0f);
                return true;
            }
            if (mouseX >= lightWaverTrackX_ && mouseX <= lightWaverTrackX_ + lightWaverTrackW_ &&
                mouseY >= lightWaverTrackY_ && mouseY <= lightWaverTrackY_ + lightWaverTrackH_) {
                draggingLightWaver_ = true;
                tempSettings_.lightWaver = std::clamp((mouseX - lightWaverTrackX_) / lightWaverTrackW_, 0.0f, 1.0f);
                return true;
            }
            if (mouseX >= lightWaverSpeedTrackX_ && mouseX <= lightWaverSpeedTrackX_ + lightWaverSpeedTrackW_ &&
                mouseY >= lightWaverSpeedTrackY_ && mouseY <= lightWaverSpeedTrackY_ + lightWaverSpeedTrackH_) {
                draggingLightWaverSpeed_ = true;
                tempSettings_.lightWaverSpeed = std::clamp((mouseX - lightWaverSpeedTrackX_) / lightWaverSpeedTrackW_, 0.0f, 1.0f);
                return true;
            }
            if (tempSettings_.shadowGobo != ShadowGobo::None) {
                if (mouseX >= goboPadX_ && mouseX <= goboPadX_ + goboPadW_ &&
                    mouseY >= goboPadY_ && mouseY <= goboPadY_ + goboPadH_) {
                    const float rx0 = goboPadX_ + goboPadW_ - 30.0f;
                    const float ry0 = goboPadY_ + 3.0f;
                    if (mouseX >= rx0 && mouseX <= rx0 + 27.0f && mouseY >= ry0 && mouseY <= ry0 + 13.0f) {
                        tempSettings_.goboOffsetX = 0.0f;
                        tempSettings_.goboOffsetY = 0.0f;
                        tempSettings_.goboScale = 1.0f;
                        tempSettings_.goboRotation = 0.0f;
                        foley.triggerSound(FoleySound::WoodClick, 0.7f);
                        return true;
                    }
                    draggingGoboPad_ = true;
                    const float u = std::clamp((mouseX - (goboPadX_ + 6.0f)) / std::max(1.0f, goboPadW_ - 12.0f), 0.0f, 1.0f);
                    const float v = std::clamp((mouseY - (goboPadY_ + 6.0f)) / std::max(1.0f, goboPadH_ - 12.0f), 0.0f, 1.0f);
                    float ox = -0.75f + u * 1.50f;
                    float oy = -0.75f + v * 1.50f;
                    if (std::abs(ox) < 0.03f && std::abs(oy) < 0.03f) { ox = 0.0f; oy = 0.0f; }
                    tempSettings_.goboOffsetX = ox;
                    tempSettings_.goboOffsetY = oy;
                    return true;
                }
                if (mouseX >= goboScaleTrackX_ && mouseX <= goboScaleTrackX_ + goboScaleTrackW_ &&
                    mouseY >= goboScaleTrackY_ && mouseY <= goboScaleTrackY_ + goboScaleTrackH_) {
                    draggingGoboScale_ = true;
                    float pct = std::clamp((mouseX - goboScaleTrackX_) / goboScaleTrackW_, 0.0f, 1.0f);
                    float sc = 0.40f + pct * 2.10f;
                    if (std::abs(sc - 1.0f) < 0.03f) sc = 1.0f;
                    tempSettings_.goboScale = sc;
                    return true;
                }
                if (mouseX >= goboRotTrackX_ && mouseX <= goboRotTrackX_ + goboRotTrackW_ &&
                    mouseY >= goboRotTrackY_ && mouseY <= goboRotTrackY_ + goboRotTrackH_) {
                    draggingGoboRotation_ = true;
                    float pct = std::clamp((mouseX - goboRotTrackX_) / goboRotTrackW_, 0.0f, 1.0f);
                    float deg = -180.0f + pct * 360.0f;
                    if (std::abs(deg) < 3.0f) deg = 0.0f;
                    else if (std::abs(deg - 90.0f) < 3.0f) deg = 90.0f;
                    else if (std::abs(deg + 90.0f) < 3.0f) deg = -90.0f;
                    tempSettings_.goboRotation = deg;
                    return true;
                }
                if (mouseX >= goboSoftTrackX_ && mouseX <= goboSoftTrackX_ + goboSoftTrackW_ &&
                    mouseY >= goboSoftTrackY_ && mouseY <= goboSoftTrackY_ + goboSoftTrackH_) {
                    draggingGoboSoftness_ = true;
                    float pct = std::clamp((mouseX - goboSoftTrackX_) / goboSoftTrackW_, 0.0f, 1.0f);
                    tempSettings_.goboSoftness = 0.05f + pct * 0.95f;
                    return true;
                }
            }
            if (mouseX >= darkTrackX_ && mouseX <= darkTrackX_ + darkTrackW_ &&
                mouseY >= darkTrackY_ && mouseY <= darkTrackY_ + darkTrackH_) {
                draggingDarkness_ = true;
                tempSettings_.sceneDarkness = std::clamp((mouseX - darkTrackX_) / darkTrackW_, 0.0f, 1.0f) * 0.85f;
                return true;
            }
            if (mouseX >= cloudOpacityTrackX_ && mouseX <= cloudOpacityTrackX_ + cloudOpacityTrackW_ &&
                mouseY >= cloudOpacityTrackY_ && mouseY <= cloudOpacityTrackY_ + cloudOpacityTrackH_) {
                draggingCloudOpacity_ = true;
                tempSettings_.cloudOpacity = std::clamp((mouseX - cloudOpacityTrackX_) / cloudOpacityTrackW_, 0.0f, 1.0f);
                return true;
            }
            if (mouseX >= dustMotesTrackX_ && mouseX <= dustMotesTrackX_ + dustMotesTrackW_ &&
                mouseY >= dustMotesTrackY_ && mouseY <= dustMotesTrackY_ + dustMotesTrackH_) {
                draggingDustMotes_ = true;
                tempSettings_.dustMotesIntensity = std::clamp((mouseX - dustMotesTrackX_) / dustMotesTrackW_, 0.0f, 1.0f);
                return true;
            }
            if (mouseX >= rainTrackX_ && mouseX <= rainTrackX_ + rainTrackW_ &&
                mouseY >= rainTrackY_ && mouseY <= rainTrackY_ + rainTrackH_) {
                draggingRainIntensity_ = true;
                tempSettings_.rainIntensity = std::clamp((mouseX - rainTrackX_) / rainTrackW_, 0.0f, 1.0f);
                return true;
            }
            if (mouseX >= snowTrackX_ && mouseX <= snowTrackX_ + snowTrackW_ &&
                mouseY >= snowTrackY_ && mouseY <= snowTrackY_ + snowTrackH_) {
                draggingSnowIntensity_ = true;
                tempSettings_.snowIntensity = std::clamp((mouseX - snowTrackX_) / snowTrackW_, 0.0f, 1.0f);
                return true;
            }
            if (mouseX >= postFxTrackX_ && mouseX <= postFxTrackX_ + postFxTrackW_ &&
                mouseY >= postFxTrackY_ && mouseY <= postFxTrackY_ + postFxTrackH_) {
                draggingPostFxIntensity_ = true;
                tempSettings_.postFxIntensity = std::clamp((mouseX - postFxTrackX_) / postFxTrackW_, 0.0f, 1.0f);
                return true;
            }
            const float peekBtnX = postFxTrackX_ + postFxTrackW_ + 6.0f;
            const float peekBtnW = 76.0f;
            if (mouseX >= peekBtnX && mouseX <= peekBtnX + peekBtnW &&
                mouseY >= postFxTrackY_ && mouseY <= postFxTrackY_ + postFxTrackH_) {
                peekingPostFx_ = true;
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }

            if (contentScroller_.maxOffset() > 1.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
            }

            float curY = tabContentY + 16.0f - contentScroller_.offset();
            curY += 24.0f; // "TABLETOP & ENVIRONMENT" section header
            const float rowX = contentX + 16.0f;
            const float rowW = contentW - 38.0f;
            const float rowH = 26.0f;
            const float btnW = 32.0f;
            const float rowGap = 5.0f;
            const float labelX = rowX + btnW + 6.0f;
            const float labelW = rowW - 2.0f * (btnW + 6.0f);
            const float nextX = rowX + rowW - btnW;
            auto testSceneStepper = [&](int& hitZone) -> bool {
                if (mouseY >= curY && mouseY <= curY + rowH) {
                    if (mouseX >= rowX && mouseX <= rowX + btnW) { hitZone = -1; return true; }
                    if (mouseX >= nextX && mouseX <= nextX + btnW) { hitZone = +1; return true; }
                    if (mouseX >= labelX && mouseX <= labelX + labelW) { hitZone = 0; return true; }
                }
                return false;
            };
            int stepZone = 0;

            auto applyTableThemeByIndex = [this](size_t idx, SolitaireBoard& b, AudioFoleyEngine& f) {
                const auto& themes = ProceduralBackgroundSystem::instance().availableThemes();
                if (idx >= themes.size()) return;
                tempSettings_.tableThemeSlug = themes[idx].id;
                tempSettings_.tableTheme = (themes[idx].legacyId != TableThemeId::Count)
                    ? themes[idx].legacyId : TableThemeId::PaintedWood;
                const auto& newDef = themes[idx];
                if (!newDef.options.empty()) {
                    auto it = tempSettings_.tableThemeOptions.find(newDef.id);
                    tempSettings_.tableThemeOption = (it != tempSettings_.tableThemeOptions.end()) ? it->second : newDef.options[0].id;
                    tempSettings_.tableThemeOptions[newDef.id] = tempSettings_.tableThemeOption;
                } else {
                    tempSettings_.tableThemeOption.clear();
                }
                applyLivePreview(b, f, tempSettings_, /*updatePreviewCard=*/false);
                f.triggerSound(FoleySound::WoodClick, 0.8f);
            };

            // 1. Table Theme
            if (testSceneStepper(stepZone)) {
                const auto& availableThemes = ProceduralBackgroundSystem::instance().availableThemes();
                if (!availableThemes.empty()) {
                    size_t count = availableThemes.size();
                    size_t curIdx = ProceduralBackgroundSystem::instance().findThemeIndex(tempSettings_.tableThemeSlug, tempSettings_.tableTheme);
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        items.reserve(count);
                        for (const auto& t : availableThemes) {
                            items.push_back(OptionListItem{t.name, ""});
                        }
                        openOptionPicker(
                            "SELECT TABLE THEME",
                            std::move(items),
                            static_cast<int>(curIdx),
                            [applyTableThemeByIndex](int idx, SolitaireBoard& b, AudioFoleyEngine& f) {
                                if (idx >= 0) applyTableThemeByIndex(static_cast<size_t>(idx), b, f);
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    curIdx = (stepZone < 0) ? ((curIdx + count - 1u) % count) : ((curIdx + 1u) % count);
                    applyTableThemeByIndex(curIdx, board, foley);
                }
                return true;
            }
            curY += rowH + rowGap;

            const auto& availableThemesForOpt = ProceduralBackgroundSystem::instance().availableThemes();
            size_t curThemeIdxForOpt = ProceduralBackgroundSystem::instance().findThemeIndex(tempSettings_.tableThemeSlug, tempSettings_.tableTheme);
            const TableThemeDef* curThemeDefForOpt = (curThemeIdxForOpt < availableThemesForOpt.size()) ? &availableThemesForOpt[curThemeIdxForOpt] : nullptr;
            if (curThemeDefForOpt != nullptr && !curThemeDefForOpt->options.empty()) {
                if (testSceneStepper(stepZone)) {
                    const auto& opts = curThemeDefForOpt->options;
                    size_t optIdx = 0;
                    for (size_t i = 0; i < opts.size(); ++i) {
                        if (opts[i].id == tempSettings_.tableThemeOption) { optIdx = i; break; }
                    }
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        std::vector<std::string> ids;
                        items.reserve(opts.size());
                        ids.reserve(opts.size());
                        for (const auto& o : opts) {
                            items.push_back(OptionListItem{o.name, ""});
                            ids.push_back(o.id);
                        }
                        std::string themeId = curThemeDefForOpt->id;
                        std::string title = curThemeDefForOpt->optionLabel.empty() ? "SELECT THEME OPTION" : ("SELECT " + curThemeDefForOpt->optionLabel);
                        openOptionPicker(
                            std::move(title),
                            std::move(items),
                            static_cast<int>(optIdx),
                            [this, themeId = std::move(themeId), ids = std::move(ids)](int idx, SolitaireBoard& b, AudioFoleyEngine& f) {
                                if (idx >= 0 && idx < static_cast<int>(ids.size())) {
                                    tempSettings_.tableThemeOption = ids[static_cast<size_t>(idx)];
                                    tempSettings_.tableThemeOptions[themeId] = tempSettings_.tableThemeOption;
                                    applyLivePreview(b, f, tempSettings_, /*updatePreviewCard=*/false);
                                    f.triggerSound(FoleySound::WoodClick, 0.75f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    optIdx = (stepZone < 0) ? ((optIdx + opts.size() - 1u) % opts.size()) : ((optIdx + 1u) % opts.size());
                    tempSettings_.tableThemeOption = opts[optIdx].id;
                    tempSettings_.tableThemeOptions[curThemeDefForOpt->id] = opts[optIdx].id;
                    applyLivePreview(board, foley, tempSettings_, /*updatePreviewCard=*/false);
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
                curY += rowH + rowGap;
            }
            curY += 4.0f;
            if (!advSceneOpen_) {
                if (contentScroller_.maxOffset() > 1.0f) contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
            curY += 38.0f + 24.0f; // Advanced drawer bar + TABLETOP OVERLAY header

            // Overlay Pattern stepper
            if (testSceneStepper(stepZone)) {
                static const char* kOvPatNames[6] = {
                    "Off", "Clockwork Orrery", "Living Clockwork", "Celestial Astrolabe", "Corner Gear Train", "Steampunk Clock"
                };
                if (stepZone == 0) {
                    std::vector<OptionListItem> items;
                    items.reserve(6);
                    for (int i = 0; i < 6; ++i) items.push_back(OptionListItem{kOvPatNames[i], ""});
                    openOptionPicker(
                        "SELECT TABLETOP OVERLAY",
                        std::move(items),
                        static_cast<int>(tempSettings_.tableOverlayPattern),
                        [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (idx >= 0 && idx < 6) {
                                tempSettings_.tableOverlayPattern = static_cast<uint8_t>(idx);
                                f.triggerSound(FoleySound::WoodClick, 0.75f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                int cur = static_cast<int>(tempSettings_.tableOverlayPattern);
                cur = (stepZone < 0) ? ((cur + 5) % 6) : ((cur + 1) % 6);
                tempSettings_.tableOverlayPattern = static_cast<uint8_t>(cur);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += rowH + rowGap;

            if (tempSettings_.tableOverlayPattern != 0) {
                if (testSceneStepper(stepZone)) {
                    static const char* kOvFinNames[6] = {
                        "Auto Contrast", "Brass Foil", "Burnished Copper", "Silver Etch", "Chalk Blueprint", "Sepia Ink"
                    };
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        items.reserve(6);
                        for (int i = 0; i < 6; ++i) items.push_back(OptionListItem{kOvFinNames[i], ""});
                        openOptionPicker(
                            "SELECT OVERLAY FINISH",
                            std::move(items),
                            static_cast<int>(tempSettings_.tableOverlayFinish),
                            [this](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                if (idx >= 0 && idx < 6) {
                                    tempSettings_.tableOverlayFinish = static_cast<uint8_t>(idx);
                                    f.triggerSound(FoleySound::WoodClick, 0.75f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    int cur = static_cast<int>(tempSettings_.tableOverlayFinish);
                    cur = (stepZone < 0) ? ((cur + 5) % 6) : ((cur + 1) % 6);
                    tempSettings_.tableOverlayFinish = static_cast<uint8_t>(cur);
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
                curY += rowH + rowGap;
                curY += 92.0f + rowGap; // Overlay XY pad + sliders row
                curY += 24.0f + rowGap; // Surface Blend slider row
            }
            curY += 4.0f + 24.0f; // spacing + LIGHTING header

            // Light Mood stepper
            if (testSceneStepper(stepZone)) {
                static const LightingPreset kMoodOrder[6] = {
                    LightingPreset::StudioSteady,
                    LightingPreset::MorningWindow,
                    LightingPreset::GoldenHour,
                    LightingPreset::Evening,
                    LightingPreset::DarkNight,
                    LightingPreset::CyberpunkNeon
                };
                static const char* kMoodLabels[6] = {
                    "Studio Steady", "Morning Window", "Golden Hour", "Evening", "Dark Night", "Cyberpunk Neon"
                };
                int idx = 0;
                for (int i = 0; i < 6; ++i) {
                    if (tempSettings_.lightingPreset == kMoodOrder[i]) { idx = i; break; }
                }
                if (stepZone == 0) {
                    std::vector<OptionListItem> items;
                    items.reserve(6);
                    for (int i = 0; i < 6; ++i) {
                        items.push_back(OptionListItem{kMoodLabels[i], ""});
                    }
                    openOptionPicker(
                        "SELECT LIGHT MOOD",
                        std::move(items),
                        idx,
                        [this](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (chosen >= 0 && chosen < 6) {
                                tempSettings_.lightingPreset = kMoodOrder[chosen];
                                f.triggerSound(FoleySound::WoodClick, 0.75f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                idx = (stepZone < 0) ? ((idx + 5) % 6) : ((idx + 1) % 6);
                tempSettings_.lightingPreset = kMoodOrder[idx];
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += rowH + rowGap;

            // Light Color stepper
            if (testSceneStepper(stepZone)) {
                static const char* kLightColorNames[11] = {
                    "From Mood", "Warm Tungsten", "Candle Amber", "Cool Moonlight",
                    "Hot Pink", "Cyber Cyan", "Acid Green", "Electric Yellow",
                    "Crimson", "Electric Violet", "Pure White"
                };
                int cur = std::clamp(static_cast<int>(tempSettings_.lightColorPreset), 0, 10);
                if (stepZone == 0) {
                    std::vector<OptionListItem> items;
                    items.reserve(11);
                    for (int i = 0; i < 11; ++i) {
                        items.push_back(OptionListItem{kLightColorNames[i], ""});
                    }
                    openOptionPicker(
                        "SELECT LIGHT COLOR",
                        std::move(items),
                        cur,
                        [this](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (chosen >= 0 && chosen < 11) {
                                tempSettings_.lightColorPreset = static_cast<uint8_t>(chosen);
                                f.triggerSound(FoleySound::WoodClick, 0.75f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                cur = (stepZone < 0) ? ((cur + 10) % 11) : ((cur + 1) % 11);
                tempSettings_.lightColorPreset = static_cast<uint8_t>(cur);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += rowH + rowGap;

            // Light Position stepper
            if (testSceneStepper(stepZone)) {
                int cur = std::clamp(static_cast<int>(tempSettings_.lightAngle), 0, 4);
                if (stepZone == 0) {
                    static const char* kPosNames[5] = { "Overhead", "Top-Left Window", "Top-Right Window", "Low Left Sun", "Custom" };
                    std::vector<OptionListItem> items;
                    items.reserve(5);
                    for (int i = 0; i < 5; ++i) {
                        items.push_back(OptionListItem{kPosNames[i], ""});
                    }
                    openOptionPicker(
                        "SELECT LIGHT POSITION",
                        std::move(items),
                        cur,
                        [this](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (chosen >= 0 && chosen < 5) {
                                tempSettings_.lightAngle = static_cast<LightAngle>(chosen);
                                if (tempSettings_.lightAngle != LightAngle::Custom) {
                                    DynamicLightController::getPresetPosition(tempSettings_.lightAngle, tempSettings_.lightPosX, tempSettings_.lightPosY, tempSettings_.lightHeight);
                                }
                                f.triggerSound(FoleySound::WoodClick, 0.75f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                // Cycle through the 4 presets (if currently Custom, step to Overhead or LowLeft)
                int nextPreset = (cur >= 4)
                    ? ((stepZone < 0) ? 3 : 0)
                    : ((stepZone < 0) ? ((cur + 3) % 4) : ((cur + 1) % 4));
                tempSettings_.lightAngle = static_cast<LightAngle>(nextPreset);
                DynamicLightController::getPresetPosition(tempSettings_.lightAngle, tempSettings_.lightPosX, tempSettings_.lightPosY, tempSettings_.lightHeight);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += rowH + rowGap;

            curY += 92.0f + rowGap; // Light XY pad + Height/Strength/Flicker block

            // Light Behavior stepper
            if (testSceneStepper(stepZone)) {
                static const char* kBehaviorNames[4] = { "Flicker", "Pulse (Breathing)", "Blink (Neon)", "Neon Glitch" };
                int cur = std::clamp(static_cast<int>(tempSettings_.lightModulationMode), 0, 3);
                if (stepZone == 0) {
                    std::vector<OptionListItem> items;
                    items.reserve(4);
                    for (int i = 0; i < 4; ++i) {
                        items.push_back(OptionListItem{kBehaviorNames[i], ""});
                    }
                    openOptionPicker(
                        "SELECT LIGHT BEHAVIOR",
                        std::move(items),
                        cur,
                        [this](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (chosen >= 0 && chosen < 4) {
                                tempSettings_.lightModulationMode = static_cast<uint8_t>(chosen);
                                if (chosen > 0 && tempSettings_.lightFlicker < 0.05f) {
                                    tempSettings_.lightFlicker = 0.55f;
                                }
                                f.triggerSound(FoleySound::WoodClick, 0.75f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                cur = (stepZone < 0) ? ((cur + 3) % 4) : ((cur + 1) % 4);
                tempSettings_.lightModulationMode = static_cast<uint8_t>(cur);
                if (cur > 0 && tempSettings_.lightFlicker < 0.05f) {
                    tempSettings_.lightFlicker = 0.55f;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += rowH + rowGap;

            // Light Motion stepper
            if (testSceneStepper(stepZone)) {
                static const char* kMotionNames[4] = { "Pendulum Sway", "Orbit", "Organic Wander", "Overhead Sweep" };
                int cur = std::clamp(static_cast<int>(tempSettings_.lightMotionMode), 0, 3);
                if (stepZone == 0) {
                    std::vector<OptionListItem> items;
                    items.reserve(4);
                    for (int i = 0; i < 4; ++i) {
                        items.push_back(OptionListItem{kMotionNames[i], ""});
                    }
                    openOptionPicker(
                        "SELECT LIGHT MOTION",
                        std::move(items),
                        cur,
                        [this](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (chosen >= 0 && chosen < 4) {
                                tempSettings_.lightMotionMode = static_cast<uint8_t>(chosen);
                                if (chosen > 0 && tempSettings_.lightWaver < 0.05f) {
                                    tempSettings_.lightWaver = 0.55f;
                                }
                                f.triggerSound(FoleySound::WoodClick, 0.75f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                cur = (stepZone < 0) ? ((cur + 3) % 4) : ((cur + 1) % 4);
                tempSettings_.lightMotionMode = static_cast<uint8_t>(cur);
                if (cur > 0 && tempSettings_.lightWaver < 0.05f) {
                    tempSettings_.lightWaver = 0.55f;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += rowH + rowGap;

            curY += 24.0f + 8.0f;   // Motion/Sway Range & Speed row + section gap
            curY += 24.0f;          // "ATMOSPHERE" section header

            // Shadow Gobo stepper
            if (testSceneStepper(stepZone)) {
                constexpr int kGoboCount = static_cast<int>(ShadowGobo::Count);
                int cur = static_cast<int>(tempSettings_.shadowGobo) % kGoboCount;
                if (stepZone == 0) {
                    static const char* kGoboNames[kGoboCount] = {
                        "None (Open)", "Window Frame", "Venetian Blinds", "Tree Canopy",
                        "Dungeon Grate", "Palm Fronds", "Rain on Glass", "Ceiling Fan",
                        "Water Caustics", "Trellis Lattice", "Sheer Curtain", "Hanging Lamp",
                        "Cathedral Rose", "Train Window", "Neon Atelier", "Transit Gantry"
                    };
                    std::vector<OptionListItem> items;
                    items.reserve(kGoboCount);
                    for (int i = 0; i < kGoboCount; ++i) {
                        items.push_back(OptionListItem{kGoboNames[i] ? kGoboNames[i] : "", ""});
                    }
                    openOptionPicker(
                        "SELECT CAST SHADOWS",
                        std::move(items),
                        cur,
                        [this](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (chosen >= 0 && chosen < kGoboCount) {
                                tempSettings_.shadowGobo = static_cast<ShadowGobo>(chosen);
                                f.triggerSound(FoleySound::WoodClick, 0.75f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                cur = (stepZone < 0) ? ((cur + kGoboCount - 1) % kGoboCount) : ((cur + 1) % kGoboCount);
                tempSettings_.shadowGobo = static_cast<ShadowGobo>(cur);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += rowH + rowGap;

            if (tempSettings_.shadowGobo != ShadowGobo::None) {
                curY += 92.0f + rowGap; // Shadow XY pad + Scale/Angle/Softness block
            }
            curY += (24.0f + rowGap) * 2.0f + (24.0f + 8.0f) + 24.0f; // Darkness/Clouds + Dust Motes + Rain/Snow + gap + Post-FX header

            // Post-FX stepper
            const auto& availablePfx = PostFxSystem::instance().availableEffects();
            size_t curPfxIdx = PostFxSystem::instance().findEffectIndex(tempSettings_.postFxId);
            const PostFxDef* curPfxDef = PostFxSystem::instance().getEffectDef(curPfxIdx);
            if (testSceneStepper(stepZone)) {
                if (!availablePfx.empty()) {
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        items.reserve(availablePfx.size());
                        for (const auto& fx : availablePfx) {
                            items.push_back(OptionListItem{fx.name, ""});
                        }
                        openOptionPicker(
                            "SELECT POST-FX",
                            std::move(items),
                            static_cast<int>(curPfxIdx),
                            [this](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                const auto& fxList = PostFxSystem::instance().availableEffects();
                                if (chosen >= 0 && chosen < static_cast<int>(fxList.size())) {
                                    const auto& newPfx = fxList[static_cast<size_t>(chosen)];
                                    tempSettings_.postFxId = newPfx.id;
                                    if (!newPfx.options.empty()) {
                                        auto it = tempSettings_.postFxOptions.find(newPfx.id);
                                        tempSettings_.postFxOption = (it != tempSettings_.postFxOptions.end()) ? it->second : newPfx.options[0].id;
                                        tempSettings_.postFxOptions[newPfx.id] = tempSettings_.postFxOption;
                                    } else {
                                        tempSettings_.postFxOption.clear();
                                    }
                                    f.triggerSound(FoleySound::WoodClick, 0.8f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    size_t count = availablePfx.size();
                    curPfxIdx = (stepZone < 0) ? ((curPfxIdx + count - 1u) % count) : ((curPfxIdx + 1u) % count);
                    tempSettings_.postFxId = availablePfx[curPfxIdx].id;
                    const auto& newPfx = availablePfx[curPfxIdx];
                    if (!newPfx.options.empty()) {
                        auto it = tempSettings_.postFxOptions.find(newPfx.id);
                        tempSettings_.postFxOption = (it != tempSettings_.postFxOptions.end()) ? it->second : newPfx.options[0].id;
                        tempSettings_.postFxOptions[newPfx.id] = tempSettings_.postFxOption;
                    } else {
                        tempSettings_.postFxOption.clear();
                    }
                }
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                return true;
            }
            curY += rowH + rowGap;

            if (curPfxDef && !curPfxDef->options.empty()) {
                if (testSceneStepper(stepZone)) {
                    const auto& opts = curPfxDef->options;
                    size_t optIdx = 0;
                    for (size_t i = 0; i < opts.size(); ++i) {
                        if (opts[i].id == tempSettings_.postFxOption) { optIdx = i; break; }
                    }
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        std::vector<std::string> ids;
                        items.reserve(opts.size());
                        ids.reserve(opts.size());
                        for (const auto& o : opts) {
                            items.push_back(OptionListItem{o.name, ""});
                            ids.push_back(o.id);
                        }
                        std::string pfxId = curPfxDef->id;
                        std::string title = curPfxDef->optionLabel.empty() ? "SELECT POST-FX OPTION" : ("SELECT " + curPfxDef->optionLabel);
                        openOptionPicker(
                            std::move(title),
                            std::move(items),
                            static_cast<int>(optIdx),
                            [this, pfxId = std::move(pfxId), ids = std::move(ids)](int chosen, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                if (chosen >= 0 && chosen < static_cast<int>(ids.size())) {
                                    tempSettings_.postFxOption = ids[static_cast<size_t>(chosen)];
                                    tempSettings_.postFxOptions[pfxId] = tempSettings_.postFxOption;
                                    f.triggerSound(FoleySound::WoodClick, 0.75f);
                                }
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    optIdx = (stepZone < 0) ? ((optIdx + opts.size() - 1u) % opts.size()) : ((optIdx + 1u) % opts.size());
                    tempSettings_.postFxOption = opts[optIdx].id;
                    tempSettings_.postFxOptions[curPfxDef->id] = opts[optIdx].id;
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
                curY += rowH + rowGap;
            }

            if (curPfxDef && curPfxDef->id != "none") {
                if (mouseX >= rowX && mouseX <= rowX + rowW &&
                    mouseY >= postFxAffectUiY_ && mouseY <= postFxAffectUiY_ + rowH) {
                    tempSettings_.postFxAffectUi = !tempSettings_.postFxAffectUi;
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
            }
            if (contentScroller_.isPointerDown()) return true;
        }
    } else if (currentTab_ == 3) {
        if (mouseY >= contentRectY_ && mouseY <= contentRectY_ + contentRectH_ &&
            mouseX >= contentRectX_ && mouseX <= contentRectX_ + contentRectW_) {
            if (contentScroller_.maxOffset() > 1.0f &&
                mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                mouseY >= themeSbTrackY_ && mouseY <= themeSbTrackY_ + themeSbTrackH_) {
                draggingThemeScrollbar_ = true;
                float denom = std::max(1.0f, themeSbTrackH_ - themeSbThumbH_);
                float frac = std::clamp((mouseY - themeSbTrackY_ - themeSbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
                contentScroller_.setOffsetImmediate(frac * contentScroller_.maxOffset());
                return true;
            }
            if (contentScroller_.maxOffset() > 1.0f && std::abs(contentScroller_.velocity()) > 55.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
            float curY = tabContentY + 16.0f - contentScroller_.offset() + 24.0f;
        {
            const float scaleVals[6] = { 0.0f, 0.85f, 1.00f, 1.15f, 1.30f, 1.50f };
            const float gap = 6.0f;
            const float btnW = (contentW - 32.0f - gap * 5.0f) / 6.0f;
            for (int i = 0; i < 6; ++i) {
                const float bx = contentX + 16.0f + i * (btnW + gap);
                if (mouseX >= bx && mouseX <= bx + btnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                    tempSettings_.uiScale = scaleVals[i];
                    if (onUiScaleChanged) onUiScaleChanged(tempSettings_.uiScale);
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
            }
            curY += 34.0f + 20.0f + 24.0f;
        }
        {
            const auto& locales = I18n::supportedLocales();
            constexpr int kCols = 5;
            const float gap = 6.0f;
            const float btnW = (contentW - 32.0f - gap * (kCols - 1)) / static_cast<float>(kCols);
            const int rows = static_cast<int>((locales.size() + kCols - 1) / kCols);
            for (size_t i = 0; i < locales.size(); ++i) {
                const int row = static_cast<int>(i) / kCols;
                const int col = static_cast<int>(i) % kCols;
                const float bx = contentX + 16.0f + col * (btnW + gap);
                const float by = curY + row * 32.0f;
                if (mouseX >= bx && mouseX <= bx + btnW && mouseY >= by && mouseY <= by + 26.0f) {
                    tempSettings_.language = locales[i].code;
                    I18n::instance().setLocale(tempSettings_.language);
                    livePreviewDirty_ = true;
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
            }
            curY += static_cast<float>(rows) * 32.0f + 6.0f + 24.0f;
        }
        const ResponsiveLayoutMode layoutVals[3] = {
            ResponsiveLayoutMode::Auto,
            ResponsiveLayoutMode::DesktopStandard,
            ResponsiveLayoutMode::MobileCompact
        };
        const float lBtnW = (contentW - 48.0f) / 3.0f;
        for (int m = 0; m < 3; ++m) {
            float lx = contentX + 16.0f + m * (lBtnW + 8.0f);
            if (mouseX >= lx && mouseX <= lx + lBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.layoutMode = layoutVals[m];
                board.setLayoutMode(tempSettings_.layoutMode);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
        }

        curY += 38.0f + 24.0f;
        const StockPosition stockPosVals[4] = {
            StockPosition::Auto,
            StockPosition::TopLeft,
            StockPosition::BottomRight,
            StockPosition::BottomLeft
        };
        const float sBtnW = (contentW - 48.0f) / 4.0f;
        for (int s = 0; s < 4; ++s) {
            float sx = contentX + 16.0f + s * (sBtnW + 8.0f);
            if (mouseX >= sx && mouseX <= sx + sBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.stockPosition = stockPosVals[s];
                board.setStockPosition(tempSettings_.stockPosition);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
        }

        curY += 38.0f + 24.0f;
        const float anchorBtnW = (contentW - 48.0f) / 4.0f;
        for (int a = 0; a < 4; ++a) {
            float ax = contentX + 16.0f + a * (anchorBtnW + 8.0f);
            if (mouseX >= ax && mouseX <= ax + anchorBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.menuAnchor = static_cast<MenuAnchor>(a);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
        }

        curY += 38.0f + 24.0f;
        // HUD TELEMETRY
        {
            const float hudBtnW = (contentW - 48.0f) / 3.0f;
            for (int h = 0; h < 3; ++h) {
                const float hx = contentX + 16.0f + h * (hudBtnW + 8.0f);
                if (mouseX >= hx && mouseX <= hx + hudBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                    if (h == 0) tempSettings_.showHudTimer = !tempSettings_.showHudTimer;
                    else if (h == 1) tempSettings_.showHudMovesScore = !tempSettings_.showHudMovesScore;
                    else tempSettings_.showHudSeed = !tempSettings_.showHudSeed;
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
            }
            curY += 34.0f;
            const float apBtnX = contentX + 16.0f;
            const float apBtnW = contentW - 32.0f;
            if (mouseX >= apBtnX && mouseX <= apBtnX + apBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.autoPauseOnUnfocus = !tempSettings_.autoPauseOnUnfocus;
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += 34.0f + 20.0f + 24.0f;
        }
        {
            const auto& locales = I18n::supportedLocales();
            constexpr int kCols = 5;
            const float gap = 6.0f;
            const float btnW = (contentW - 32.0f - gap * (kCols - 1)) / static_cast<float>(kCols);
            const int rows = static_cast<int>((locales.size() + kCols - 1) / kCols);
            for (size_t i = 0; i < locales.size(); ++i) {
                const int row = static_cast<int>(i) / kCols;
                const int col = static_cast<int>(i) % kCols;
                const float bx = contentX + 16.0f + col * (btnW + gap);
                const float by = curY + row * 32.0f;
                if (mouseX >= bx && mouseX <= bx + btnW && mouseY >= by && mouseY <= by + 26.0f) {
                    tempSettings_.language = locales[i].code;
                    I18n::instance().setLocale(tempSettings_.language);
                    livePreviewDirty_ = true;
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
            }
            curY += static_cast<float>(rows) * 32.0f + 6.0f + 24.0f;
        }
        // HELP DRAWER ALIGNMENT
        {
            const float togBtnW = (contentW - 40.0f) * 0.5f;
            const float sameX = contentX + 16.0f;
            const float autoX = sameX + togBtnW + 8.0f;
            if (mouseX >= sameX && mouseX <= sameX + togBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.helpDrawerSameOrientation = !tempSettings_.helpDrawerSameOrientation;
                if (tempSettings_.helpDrawerSameOrientation) {
                    tempSettings_.helpDrawerPortraitEdge = tempSettings_.helpDrawerLandscapeEdge;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            if (mouseX >= autoX && mouseX <= autoX + togBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.helpDrawerAutoHide = !tempSettings_.helpDrawerAutoHide;
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            curY += 34.0f;

            const float labelW = 92.0f;
            const float eBtnW = (contentW - 48.0f - labelW - 8.0f) / 4.0f;
            if (tempSettings_.helpDrawerSameOrientation) {
                for (int e = 0; e < 4; ++e) {
                    const float ex = contentX + 16.0f + labelW + 8.0f + e * (eBtnW + 8.0f);
                    if (mouseX >= ex && mouseX <= ex + eBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                        tempSettings_.helpDrawerPortraitEdge = static_cast<HelpDrawerEdge>(e);
                        tempSettings_.helpDrawerLandscapeEdge = static_cast<HelpDrawerEdge>(e);
                        foley.triggerSound(FoleySound::WoodClick, 0.75f);
                        return true;
                    }
                }
                curY += 34.0f;
            } else {
                for (int e = 0; e < 4; ++e) {
                    const float ex = contentX + 16.0f + labelW + 8.0f + e * (eBtnW + 8.0f);
                    if (mouseX >= ex && mouseX <= ex + eBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                        tempSettings_.helpDrawerPortraitEdge = static_cast<HelpDrawerEdge>(e);
                        foley.triggerSound(FoleySound::WoodClick, 0.75f);
                        return true;
                    }
                }
                curY += 34.0f;
                for (int e = 0; e < 4; ++e) {
                    const float ex = contentX + 16.0f + labelW + 8.0f + e * (eBtnW + 8.0f);
                    if (mouseX >= ex && mouseX <= ex + eBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                        tempSettings_.helpDrawerLandscapeEdge = static_cast<HelpDrawerEdge>(e);
                        foley.triggerSound(FoleySound::WoodClick, 0.75f);
                        return true;
                    }
                }
                curY += 34.0f;
            }
            curY += 4.0f + 24.0f;
        }
        // SHOW ME WALKTHROUGH ALERTS
        {
            const float aBtnW = (contentW - 48.0f) / 3.0f;
            for (int m = 0; m < 3; ++m) {
                const float ax = contentX + 16.0f + m * (aBtnW + 8.0f);
                if (mouseX >= ax && mouseX <= ax + aBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                    tempSettings_.showMeAlertMode = static_cast<ShowMeAlertMode>(m);
                    foley.triggerSound(FoleySound::WoodClick, 0.75f);
                    return true;
                }
            }
            curY += 34.0f + 20.0f;
        }
        if (!advDisplayOpen_) {
            if (contentScroller_.maxOffset() > 1.0f) contentScroller_.beginDrag(mouseX, mouseY);
            return true;
        }
        curY += 38.0f + 24.0f;
        const float gBtnW = (contentW - 40.0f) * 0.5f;
        for (int g = 0; g < 2; ++g) {
            float gx = contentX + 16.0f + g * (gBtnW + 8.0f);
            if (mouseX >= gx && mouseX <= gx + gBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.showTableMarkings = (g == 0);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
        }

        curY += 34.0f + 20.0f + 24.0f;
        if (mouseX >= dragTrailTrackX_ && mouseX <= dragTrailTrackX_ + dragTrailTrackW_ &&
            mouseY >= dragTrailTrackY_ && mouseY <= dragTrailTrackY_ + dragTrailTrackH_) {
            float pct = std::clamp((mouseX - dragTrailTrackX_) / std::max(1.0f, dragTrailTrackW_), 0.0f, 1.0f);
            tempSettings_.dragTrailSpeed = pct;
            draggingDragTrailSpeed_ = true;
            foley.triggerSound(FoleySound::WoodClick, 0.65f);
            return true;
        }

        curY += 30.0f + 20.0f;
        {
            const float prevW = 88.0f;
            const float prevH = 20.0f;
            const float prevX = contentX + contentW - 16.0f - prevW;
            const float prevY = curY - 2.0f;
            if (mouseX >= prevX && mouseX <= prevX + prevW && mouseY >= prevY && mouseY <= prevY + prevH) {
                foley.triggerSound(FoleySound::WoodClick, 0.85f);
                if (onPreviewVictory) {
                    onPreviewVictory(tempSettings_.victoryAnimId);
                }
                return true;
            }
        }
        curY += 24.0f;
        std::vector<std::string> victoryIds;
        victoryIds.push_back("game_default");
        for (const auto& va : VictoryAnimRegistry::instance().availableAnims()) {
            victoryIds.push_back(va.id);
        }
        const float vBtnW = (contentW - 48.0f) / 3.0f;
        for (size_t v = 0; v < victoryIds.size(); ++v) {
            const int col = static_cast<int>(v % 3u);
            const int row = static_cast<int>(v / 3u);
            float vx = contentX + 16.0f + col * (vBtnW + 8.0f);
            float vy = curY + row * 34.0f;
            if (mouseX >= vx && mouseX <= vx + vBtnW && mouseY >= vy && mouseY <= vy + 28.0f) {
                tempSettings_.victoryAnimId = victoryIds[v];
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                return true;
            }
        }

        const int victoryRows = static_cast<int>((victoryIds.size() + 2u) / 3u);
        curY += static_cast<float>(victoryRows) * 34.0f + 4.0f + 24.0f;
        const float gpBtnW = (contentW - 40.0f) * 0.5f;
        for (int gp = 0; gp < 2; ++gp) {
            float gx = contentX + 16.0f + gp * (gpBtnW + 8.0f);
            if (mouseX >= gx && mouseX <= gx + gpBtnW && mouseY >= curY && mouseY <= curY + 28.0f) {
                tempSettings_.preferLowPowerGpu = (gp == 1);
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                return true;
            }
        }
            if (contentScroller_.maxOffset() > 1.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
        }
    } else {
        if (mouseY >= contentRectY_ && mouseY <= contentRectY_ + contentRectH_ &&
            mouseX >= contentRectX_ && mouseX <= contentRectX_ + contentRectW_) {
            if (contentScroller_.maxOffset() > 1.0f &&
                mouseX >= contentX + contentW - 22.0f && mouseX <= contentX + contentW &&
                mouseY >= themeSbTrackY_ && mouseY <= themeSbTrackY_ + themeSbTrackH_) {
                draggingThemeScrollbar_ = true;
                float denom = std::max(1.0f, themeSbTrackH_ - themeSbThumbH_);
                float frac = std::clamp((mouseY - themeSbTrackY_ - themeSbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
                contentScroller_.setOffsetImmediate(frac * contentScroller_.maxOffset());
                return true;
            }

            // Reset Mix button
            if (ambResetMixW_ > 1.0f &&
                mouseX >= ambResetMixX_ && mouseX <= ambResetMixX_ + ambResetMixW_ &&
                mouseY >= ambResetMixY_ && mouseY <= ambResetMixY_ + ambResetMixH_) {
                tempSettings_.ambienceLayerLevels.erase(tempSettings_.ambienceId);
                foley.resetAmbienceLayerGains();
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }

            // Per-layer ambience mixer sliders
            for (size_t i = 0; i < ambLayerTracks_.size(); ++i) {
                const auto& tr = ambLayerTracks_[i];
                if (tr.w > 1.0f &&
                    mouseX >= tr.x && mouseX <= tr.x + tr.w &&
                    mouseY >= tr.y && mouseY <= tr.y + tr.h) {
                    float mult = std::clamp((mouseX - tr.x) / tr.w, 0.0f, 1.0f) * AudioFoleyEngine::kMaxAmbienceLayerGain;
                    if (std::abs(mult - tr.defaultLevel) < 0.03f) mult = tr.defaultLevel;
                    auto& ambMap = tempSettings_.ambienceLayerLevels[tempSettings_.ambienceId];
                    if (std::abs(mult - tr.defaultLevel) <= 0.005f) {
                        ambMap.erase(tr.layerId);
                    } else {
                        ambMap[tr.layerId] = mult;
                    }
                    foley.setAmbienceLayerGain(i, mult);
                    draggingAmbLayerIdx_ = static_cast<int>(i);
                    foley.triggerSound(FoleySound::WoodClick, 0.55f);
                    return true;
                }
            }

            float curY = tabContentY + 16.0f - contentScroller_.offset() + 24.0f;
            if (mouseX >= volTrackX_ && mouseX <= volTrackX_ + volTrackW_ &&
                mouseY >= volTrackY_ && mouseY <= volTrackY_ + volTrackH_) {
                float pct = std::clamp((mouseX - volTrackX_) / volTrackW_, 0.0f, 1.0f);
                tempSettings_.foleyVolume = pct;
                foley.setFoleyVolume(pct);
                draggingVolume_ = true;
                foley.triggerSound(FoleySound::FoundationChime, 0.8f);
                return true;
            }

            if (mouseX >= ambVolTrackX_ && mouseX <= ambVolTrackX_ + ambVolTrackW_ &&
                mouseY >= ambVolTrackY_ && mouseY <= ambVolTrackY_ + ambVolTrackH_) {
                float pct = std::clamp((mouseX - ambVolTrackX_) / ambVolTrackW_, 0.0f, 1.0f);
                tempSettings_.ambienceVolume = pct;
                foley.setAmbienceVolume(pct);
                draggingAmbienceVolume_ = true;
                foley.triggerSound(FoleySound::WoodClick, 0.6f);
                return true;
            }

            if (mouseX >= musicVolTrackX_ && mouseX <= musicVolTrackX_ + musicVolTrackW_ &&
                mouseY >= musicVolTrackY_ && mouseY <= musicVolTrackY_ + musicVolTrackH_) {
                float pct = std::clamp((mouseX - musicVolTrackX_) / musicVolTrackW_, 0.0f, 1.0f);
                tempSettings_.musicVolume = pct;
                foley.setMusicVolume(pct);
                draggingMusicVolume_ = true;
                foley.triggerSound(FoleySound::WoodClick, 0.6f);
                return true;
            }

            const float muteBtnW = 84.0f;
            const float mixGap = 8.0f;
            const float muteBtnX = musicVolTrackX_ + musicVolTrackW_ + mixGap;
            if (mouseX >= muteBtnX && mouseX <= muteBtnX + muteBtnW && mouseY >= curY && mouseY <= curY + volTrackH_) {
                tempSettings_.muted = !tempSettings_.muted;
                foley.setMuted(tempSettings_.muted);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }

            curY += 32.0f + 24.0f;

            const float rowX = contentX + 16.0f;
            const float rowW = contentW - 38.0f;
            const float rowH = 26.0f;
            const float btnW = 32.0f;
            const float labelX = rowX + btnW + 6.0f;
            const float labelW = rowW - 2.0f * (btnW + 6.0f);
            const float nextX = rowX + rowW - btnW;
            auto testAudioStepper = [&](int& hitZone) -> bool {
                if (mouseY >= curY && mouseY <= curY + rowH) {
                    if (mouseX >= rowX && mouseX <= rowX + btnW) { hitZone = -1; return true; }
                    if (mouseX >= nextX && mouseX <= nextX + btnW) { hitZone = +1; return true; }
                    if (mouseX >= labelX && mouseX <= labelX + labelW) { hitZone = 0; return true; }
                }
                return false;
            };
            int stepZone = 0;

            // 1. UI Foley Sound Set (/sounds/*.eats)
            if (testAudioStepper(stepZone)) {
                const auto& soundPacks = AudioFoleyEngine::availableSoundPacks();
                if (!soundPacks.empty()) {
                    const size_t count = soundPacks.size();
                    size_t curIdx = 0;
                    for (size_t i = 0; i < count; ++i) {
                        if (soundPacks[i].id == tempSettings_.soundPackId) { curIdx = i; break; }
                    }
                    auto applySoundPackByIndex = [this](size_t idx, AudioFoleyEngine& f) {
                        const auto& packs = AudioFoleyEngine::availableSoundPacks();
                        if (idx >= packs.size()) return;
                        tempSettings_.soundPackId = packs[idx].id;
                        f.setSoundPackId(tempSettings_.soundPackId);
                        f.triggerSound(FoleySound::Deal, 0.8f);
                    };
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        items.reserve(count);
                        for (const auto& sp : soundPacks) {
                            items.push_back(OptionListItem{sp.name.empty() ? sp.id : sp.name, sp.description});
                        }
                        openOptionPicker(
                            "SELECT SOUND SET",
                            std::move(items),
                            static_cast<int>(curIdx),
                            [applySoundPackByIndex](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                if (idx >= 0) applySoundPackByIndex(static_cast<size_t>(idx), f);
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    curIdx = (stepZone < 0) ? ((curIdx + count - 1u) % count) : ((curIdx + 1u) % count);
                    applySoundPackByIndex(curIdx, foley);
                }
                return true;
            }

            curY += rowH + 10.0f + 24.0f;

            // 2. Procedural Ambience Environment (/ambience/*.eats)
            if (testAudioStepper(stepZone)) {
                const auto& ambOptions = AudioFoleyEngine::availableAmbiences();
                if (!ambOptions.empty()) {
                    const size_t count = ambOptions.size();
                    size_t curIdx = 0;
                    for (size_t i = 0; i < count; ++i) {
                        if (ambOptions[i].id == tempSettings_.ambienceId) { curIdx = i; break; }
                    }
                    auto applyAmbienceByIndex = [this](size_t idx, AudioFoleyEngine& f) {
                        const auto& ambs = AudioFoleyEngine::availableAmbiences();
                        if (idx >= ambs.size()) return;
                        tempSettings_.ambienceId = ambs[idx].id;
                        f.setAmbience(tempSettings_.ambienceId);
                        if (auto it = tempSettings_.ambienceLayerLevels.find(tempSettings_.ambienceId);
                            it != tempSettings_.ambienceLayerLevels.end()) {
                            f.applyAmbienceLayerOverrides(it->second);
                        } else {
                            f.resetAmbienceLayerGains();
                        }
                        f.triggerSound(FoleySound::WoodClick, 0.7f);
                    };
                    if (stepZone == 0) {
                        std::vector<OptionListItem> items;
                        items.reserve(count);
                        for (const auto& amb : ambOptions) {
                            items.push_back(OptionListItem{amb.name.empty() ? amb.id : amb.name, ""});
                        }
                        openOptionPicker(
                            "SELECT AMBIENCE",
                            std::move(items),
                            static_cast<int>(curIdx),
                            [applyAmbienceByIndex](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                                if (idx >= 0) applyAmbienceByIndex(static_cast<size_t>(idx), f);
                            }
                        );
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        return true;
                    }
                    curIdx = (stepZone < 0) ? ((curIdx + count - 1u) % count) : ((curIdx + 1u) % count);
                    applyAmbienceByIndex(curIdx, foley);
                }
                return true;
            }

            // 3. Tracker Music Transport & Playlist Controls (cached rects below Ambience Layer Mixer)
            auto openMusicPlaylistModal = [&]() {
                const auto& allTracks = AudioFoleyEngine::availableMusicTracks();
                std::vector<std::string> trackIds;
                std::vector<OptionListItem> items;
                std::vector<bool> checked;
                int activeHighlight = -1;
                for (const auto& mt : allTracks) {
                    if (mt.id == "off") continue;
                    const int rowIdx = static_cast<int>(trackIds.size());
                    trackIds.push_back(mt.id);
                    items.push_back(OptionListItem{mt.name.empty() ? mt.id : mt.name, mt.sourceLabel});
                    const bool inPl = std::find(tempSettings_.musicPlaylist.begin(), tempSettings_.musicPlaylist.end(), mt.id) != tempSettings_.musicPlaylist.end();
                    checked.push_back(inPl);
                    if (mt.id == tempSettings_.musicId) {
                        activeHighlight = rowIdx;
                    }
                }
                openMultiOptionPicker(
                    "SELECT PLAYLIST TRACKS",
                    std::move(items),
                    std::move(checked),
                    activeHighlight,
                    [this, trackIds = std::move(trackIds)](const std::vector<bool>& sel, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                        tempSettings_.musicPlaylist.clear();
                        for (size_t i = 0; i < sel.size() && i < trackIds.size(); ++i) {
                            if (sel[i]) tempSettings_.musicPlaylist.push_back(trackIds[i]);
                        }
                        f.setMusicPlaylist(tempSettings_.musicPlaylist);
                        if (tempSettings_.musicPlaylist.empty()) {
                            tempSettings_.musicId = "off";
                            f.stopMusic();
                            optionPicker_.setActiveHighlightIndex(-1);
                        } else {
                            const bool curStillSelected = std::find(
                                tempSettings_.musicPlaylist.begin(),
                                tempSettings_.musicPlaylist.end(),
                                tempSettings_.musicId
                            ) != tempSettings_.musicPlaylist.end();
                            if (!curStillSelected || tempSettings_.musicId == "off") {
                                if (tempSettings_.musicPlayMode == MusicPlayMode::ShufflePlaylist && tempSettings_.musicPlaylist.size() > 1) {
                                    f.nextMusicTrack();
                                } else {
                                    f.setMusic(tempSettings_.musicPlaylist[0]);
                                }
                                tempSettings_.musicId = f.getActiveMusicId();
                            }
                            int hi = -1;
                            for (size_t i = 0; i < trackIds.size(); ++i) {
                                if (trackIds[i] == tempSettings_.musicId) { hi = static_cast<int>(i); break; }
                            }
                            optionPicker_.setActiveHighlightIndex(hi);
                        }
                    }
                );
            };

            if (musicStepperW_ > 1.0f &&
                mouseY >= musicStepperY_ && mouseY <= musicStepperY_ + musicStepperH_ &&
                mouseX >= musicStepperX_ && mouseX <= musicStepperX_ + musicStepperW_) {
                if (mouseX <= musicStepperX_ + btnW) {
                    foley.prevMusicTrack();
                    tempSettings_.musicId = foley.getActiveMusicId();
                    if (tempSettings_.musicPlaylist.empty() && tempSettings_.musicId != "off") {
                        tempSettings_.musicPlaylist.push_back(tempSettings_.musicId);
                        foley.setMusicPlaylist(tempSettings_.musicPlaylist);
                    }
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    return true;
                }
                if (mouseX >= musicStepperX_ + musicStepperW_ - btnW) {
                    foley.nextMusicTrack();
                    tempSettings_.musicId = foley.getActiveMusicId();
                    if (tempSettings_.musicPlaylist.empty() && tempSettings_.musicId != "off") {
                        tempSettings_.musicPlaylist.push_back(tempSettings_.musicId);
                        foley.setMusicPlaylist(tempSettings_.musicPlaylist);
                    }
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    return true;
                }
                openMusicPlaylistModal();
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }

            if (musicModeBtnW_ > 1.0f &&
                mouseX >= musicModeBtnX_ && mouseX <= musicModeBtnX_ + musicModeBtnW_ &&
                mouseY >= musicModeBtnY_ && mouseY <= musicModeBtnY_ + musicModeBtnH_) {
                const int nextMode = (static_cast<int>(tempSettings_.musicPlayMode) + 1) % 3;
                tempSettings_.musicPlayMode = static_cast<MusicPlayMode>(nextMode);
                foley.setMusicPlayMode(tempSettings_.musicPlayMode);
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }

            if (musicPlaylistsBtnW_ > 1.0f &&
                mouseX >= musicPlaylistsBtnX_ && mouseX <= musicPlaylistsBtnX_ + musicPlaylistsBtnW_ &&
                mouseY >= musicPlaylistsBtnY_ && mouseY <= musicPlaylistsBtnY_ + musicPlaylistsBtnH_) {
                const auto& pls = AudioFoleyEngine::availableMusicPlaylists();
                if (!pls.empty()) {
                    std::vector<OptionListItem> items;
                    std::vector<std::string> plIds;
                    items.reserve(pls.size());
                    plIds.reserve(pls.size());
                    for (const auto& pl : pls) {
                        plIds.push_back(pl.id);
                        std::string badge = std::to_string(pl.tracks.size()) + " tracks";
                        items.push_back(OptionListItem{pl.name.empty() ? pl.id : pl.name, badge});
                    }
                    openOptionPicker(
                        "SELECT MUSIC PLAYLIST",
                        std::move(items),
                        0,
                        [this, plIds = std::move(plIds)](int idx, SolitaireBoard& /*b*/, AudioFoleyEngine& f) {
                            if (idx < 0 || static_cast<size_t>(idx) >= plIds.size()) return;
                            if (f.applyMusicPlaylistPreset(plIds[static_cast<size_t>(idx)], true)) {
                                tempSettings_.musicPlaylist = f.getMusicPlaylist();
                                tempSettings_.musicPlayMode = f.getMusicPlayMode();
                                tempSettings_.musicId = f.getActiveMusicId();
                                f.triggerSound(FoleySound::WoodClick, 0.7f);
                            }
                        }
                    );
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                }
                return true;
            }

            if (musicTracksBtnW_ > 1.0f &&
                mouseX >= musicTracksBtnX_ && mouseX <= musicTracksBtnX_ + musicTracksBtnW_ &&
                mouseY >= musicTracksBtnY_ && mouseY <= musicTracksBtnY_ + musicTracksBtnH_) {
                openMusicPlaylistModal();
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }

#ifdef SOLENGINE_ENABLE_TTS
            if (voiceHintsBtnW_ > 1.0f &&
                mouseX >= voiceHintsBtnX_ && mouseX <= voiceHintsBtnX_ + voiceHintsBtnW_ &&
                mouseY >= voiceHintsBtnY_ && mouseY <= voiceHintsBtnY_ + voiceHintsBtnH_) {
                tempSettings_.voiceHintsEnabled = !tempSettings_.voiceHintsEnabled;
                if (!tempSettings_.voiceHintsEnabled) {
                    foley.stopVoiceWav();
                }
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }
#endif

            if (contentScroller_.maxOffset() > 1.0f) {
                contentScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
        }
    }

    // Footer actions
    const float footerY = dialogY_ + dialogH_ - 44.0f;
    const float resetBtnW = 136.0f;
    const float resetBtnH = 32.0f;
    const float resetBtnX = dialogX_ + 16.0f;
    const float applyBtnW = 148.0f;
    const float applyBtnH = 32.0f;
    const float applyBtnX = dialogX_ + dialogW_ - applyBtnW - 16.0f;
    const float scopeAvailW = std::max(120.0f, applyBtnX - (resetBtnX + resetBtnW) - 20.0f);
    const float scopeBtnW = std::min(220.0f, scopeAvailW);
    const float scopeBtnX = resetBtnX + resetBtnW + (applyBtnX - (resetBtnX + resetBtnW) - scopeBtnW) * 0.5f;

    if (!activeGameId_.empty() &&
        mouseX >= scopeBtnX && mouseX <= scopeBtnX + scopeBtnW &&
        mouseY >= footerY && mouseY <= footerY + resetBtnH) {
        perGameScope_ = !perGameScope_;
        if (perGameScope_) {
            selectedPresetId_ = SettingsManager::instance().activePresetForGame(activeGameId_);
            if (SettingsManager::instance().hasGameProfile(activeGameId_)) {
                tempSettings_ = SettingsManager::instance().resolveForGame(activeGameId_);
            }
        } else {
            selectedPresetId_ = SettingsManager::instance().settings().defaultPresetId;
            tempSettings_ = SettingsManager::instance().settings();
            if (!selectedPresetId_.empty()) {
                if (const auto* p = SettingsManager::instance().findPreset(selectedPresetId_)) {
                    SettingsManager::applyProfileToSettings(p->profile, tempSettings_);
                }
            }
        }
        seedText_ = std::to_string(tempSettings_.lastSeed);
        applyLivePreview(board, foley, tempSettings_);
        foley.triggerSound(FoleySound::WoodClick, 0.75f);
        return true;
    }

    if (mouseX >= resetBtnX && mouseX <= resetBtnX + resetBtnW && mouseY >= footerY && mouseY <= footerY + resetBtnH) {
        if (perGameScope_ && !activeGameId_.empty()) {
            SettingsManager::instance().clearGameProfile(activeGameId_);
            selectedPresetId_ = SettingsManager::instance().settings().defaultPresetId;
            tempSettings_ = SettingsManager::instance().resolveForGame(activeGameId_);
        } else {
            auto savedGamePresets = SettingsManager::instance().settings().gamePresets;
            auto savedPresetOrder = SettingsManager::instance().settings().presetOrder;
            auto savedProfiles = SettingsManager::instance().settings().gameProfiles;
            auto savedFavs = SettingsManager::instance().settings().favorites;
            tempSettings_ = AppSettings{};
            selectedPresetId_ = tempSettings_.defaultPresetId;
            if (const auto* dp = SettingsManager::instance().findPreset(selectedPresetId_)) {
                SettingsManager::applyProfileToSettings(dp->profile, tempSettings_);
            }
            tempSettings_.gamePresets = std::move(savedGamePresets);
            tempSettings_.presetOrder = std::move(savedPresetOrder);
            tempSettings_.gameProfiles = std::move(savedProfiles);
            tempSettings_.favorites = std::move(savedFavs);
        }
        seedText_ = std::to_string(tempSettings_.lastSeed);
        applyLivePreview(board, foley, tempSettings_);
        foley.triggerSound(FoleySound::WoodClick, 0.8f);
        return true;
    }

    if (mouseX >= applyBtnX && mouseX <= applyBtnX + applyBtnW && mouseY >= footerY && mouseY <= footerY + applyBtnH) {
        commitSettings();
        close();
        foley.triggerSound(SoundHandles::UiConfirm, 0.9f);
        return true;
    }

    return true;
}

void SettingsDialog::commitSettings() {
    try {
        tempSettings_.lastSeed = static_cast<uint32_t>(std::stoul(seedText_));
    } catch (...) {
        tempSettings_.lastSeed = 2026u;
    }

    auto& mgr = SettingsManager::instance();
    if (!selectedPresetId_.empty()) {
        if (const auto* curP = mgr.findPreset(selectedPresetId_)) {
            if (!curP->isBuiltin) {
                mgr.updateUserPreset(selectedPresetId_, SettingsManager::extractSceneProfile(tempSettings_));
            }
        }
    }

    if (perGameScope_ && !activeGameId_.empty()) {
        // Persist global-only preferences to global settings
        auto& g = mgr.settings();
        g.variant = tempSettings_.variant;
        g.randomizeOnNewDeal = tempSettings_.randomizeOnNewDeal;
        g.guaranteeSolvable = tempSettings_.guaranteeSolvable;
        g.lastSeed = tempSettings_.lastSeed;
        g.renderResolution = tempSettings_.renderResolution;
        g.aaMode = (tempSettings_.aaMode >= 4) ? 4 : 1;
        g.preferLowPowerGpu = tempSettings_.preferLowPowerGpu;
        g.guiTheme = tempSettings_.guiTheme;
        g.dragTrailSpeed = tempSettings_.dragTrailSpeed;
        g.layoutMode = tempSettings_.layoutMode;
        g.menuAnchor = tempSettings_.menuAnchor;
        g.menuFlowVertical = tempSettings_.menuFlowVertical;
        g.menuDisplayMode = tempSettings_.menuDisplayMode;
        g.toolbarScale = tempSettings_.toolbarScale;
        g.uiScale = tempSettings_.uiScale;
        g.language = tempSettings_.language.empty() ? std::string("auto") : tempSettings_.language;
        I18n::instance().setLocale(g.language);
        if (tempSettings_.uiScale > 0.01f) {
            g.uiScaleHintDismissed = true;
        }
        g.showHudTimer = tempSettings_.showHudTimer;
        g.showHudMovesScore = tempSettings_.showHudMovesScore;
        g.showHudSeed = tempSettings_.showHudSeed;
        g.autoPauseOnUnfocus = tempSettings_.autoPauseOnUnfocus;
        g.helpDrawerPortraitEdge = tempSettings_.helpDrawerPortraitEdge;
        g.helpDrawerLandscapeEdge = tempSettings_.helpDrawerLandscapeEdge;
        g.helpDrawerSameOrientation = tempSettings_.helpDrawerSameOrientation;
        g.helpDrawerAutoHide = tempSettings_.helpDrawerAutoHide;
        g.showMeAlertMode = tempSettings_.showMeAlertMode;
        g.toolbarItems = tempSettings_.toolbarItems;
        g.autoFinish = tempSettings_.autoFinish;
        g.autoPlayProfiles = tempSettings_.autoPlayProfiles;
        g.muted = tempSettings_.muted;
        g.shuffleStyle = tempSettings_.shuffleStyle;
        g.tableThemeOptions = tempSettings_.tableThemeOptions;
        g.postFxOptions = tempSettings_.postFxOptions;

        mgr.setGamePreset(activeGameId_, selectedPresetId_);
        AppSettings presetBase = g;
        if (!selectedPresetId_.empty()) {
            if (const auto* sp = mgr.findPreset(selectedPresetId_)) {
                SettingsManager::applyProfileToSettings(sp->profile, presetBase);
            }
        } else if (!g.defaultPresetId.empty()) {
            if (const auto* dp = mgr.findPreset(g.defaultPresetId)) {
                SettingsManager::applyProfileToSettings(dp->profile, presetBase);
            }
        }
        GameSceneProfile prof = SettingsManager::diffFromGlobal(presetBase, tempSettings_);
        mgr.setGameProfile(activeGameId_, prof);
    } else {
        auto savedGamePresets = mgr.settings().gamePresets;
        auto savedPresetOrder = mgr.settings().presetOrder;
        auto savedProfiles = mgr.settings().gameProfiles;
        auto savedFavs = mgr.settings().favorites;
        mgr.settings() = tempSettings_;
        mgr.settings().defaultPresetId = selectedPresetId_;
        mgr.settings().gamePresets = std::move(savedGamePresets);
        mgr.settings().presetOrder = std::move(savedPresetOrder);
        mgr.settings().gameProfiles = std::move(savedProfiles);
        mgr.settings().favorites = std::move(savedFavs);
    }
    mgr.save();
    if (onSettingsChanged) onSettingsChanged();
}

bool SettingsDialog::handleMouseMove(
    float mouseX,
    float mouseY,
    SolitaireBoard& board,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) {
        return optionPicker_.handleMouseMove(mouseX, mouseY);
    }
    if (presetManager_.isOpen()) {
        return presetManager_.handleMouseMove(mouseX, mouseY);
    }
    (void)mouseY;
    if (draggingVolume_ && volTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - volTrackX_) / volTrackW_, 0.0f, 1.0f);
        tempSettings_.foleyVolume = pct;
        foley.setFoleyVolume(pct);
        return true;
    }
    if (draggingAmbienceVolume_ && ambVolTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - ambVolTrackX_) / ambVolTrackW_, 0.0f, 1.0f);
        tempSettings_.ambienceVolume = pct;
        foley.setAmbienceVolume(pct);
        return true;
    }
    if (draggingMusicVolume_ && musicVolTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - musicVolTrackX_) / musicVolTrackW_, 0.0f, 1.0f);
        tempSettings_.musicVolume = pct;
        foley.setMusicVolume(pct);
        return true;
    }
    if (draggingAmbLayerIdx_ >= 0 && static_cast<size_t>(draggingAmbLayerIdx_) < ambLayerTracks_.size()) {
        const auto& tr = ambLayerTracks_[static_cast<size_t>(draggingAmbLayerIdx_)];
        if (tr.w > 1.0f) {
            float mult = std::clamp((mouseX - tr.x) / tr.w, 0.0f, 1.0f) * AudioFoleyEngine::kMaxAmbienceLayerGain;
            if (std::abs(mult - tr.defaultLevel) < 0.03f) mult = tr.defaultLevel;
            auto& ambMap = tempSettings_.ambienceLayerLevels[tempSettings_.ambienceId];
            if (std::abs(mult - tr.defaultLevel) <= 0.005f) {
                ambMap.erase(tr.layerId);
            } else {
                ambMap[tr.layerId] = mult;
            }
            foley.setAmbienceLayerGain(static_cast<size_t>(draggingAmbLayerIdx_), mult);
        }
        return true;
    }
    if (draggingDeviation_ && devTrackW_ > 1.0f) {
        float dev = std::clamp((mouseX - devTrackX_) / devTrackW_, 0.0f, 1.0f);
        tempSettings_.cardDeviation = dev;
        board.setCardDeviation(dev);
        return true;
    }
    if (draggingDragTrailSpeed_ && dragTrailTrackW_ > 1.0f) {
        tempSettings_.dragTrailSpeed = std::clamp((mouseX - dragTrailTrackX_) / dragTrailTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingPostFxIntensity_ && postFxTrackW_ > 1.0f) {
        tempSettings_.postFxIntensity = std::clamp((mouseX - postFxTrackX_) / postFxTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingLightPad_ && lightPadW_ > 12.0f && lightPadH_ > 12.0f) {
        const float u = std::clamp((mouseX - (lightPadX_ + 6.0f)) / (lightPadW_ - 12.0f), 0.0f, 1.0f);
        const float v = std::clamp((mouseY - (lightPadY_ + 6.0f)) / (lightPadH_ - 12.0f), 0.0f, 1.0f);
        tempSettings_.lightPosX = -0.40f + u * 1.80f;
        tempSettings_.lightPosY = -0.40f + v * 1.80f;
        tempSettings_.lightAngle = LightAngle::Custom;
        return true;
    }
    if (draggingLightHeight_ && lightHeightTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - lightHeightTrackX_) / lightHeightTrackW_, 0.0f, 1.0f);
        tempSettings_.lightHeight = 160.0f + pct * 540.0f;
        tempSettings_.lightAngle = LightAngle::Custom;
        return true;
    }
    if (draggingOverlayPad_ && overlayPadW_ > 12.0f && overlayPadH_ > 12.0f) {
        const float u = std::clamp((mouseX - (overlayPadX_ + 6.0f)) / (overlayPadW_ - 12.0f), 0.0f, 1.0f);
        const float v = std::clamp((mouseY - (overlayPadY_ + 6.0f)) / (overlayPadH_ - 12.0f), 0.0f, 1.0f);
        float ox = -0.75f + u * 1.50f;
        float oy = -0.75f + v * 1.50f;
        if (std::abs(ox) < 0.03f && std::abs(oy) < 0.03f) { ox = 0.0f; oy = 0.0f; }
        tempSettings_.tableOverlayOffsetX = ox;
        tempSettings_.tableOverlayOffsetY = oy;
        return true;
    }
    if (draggingOverlayOpacity_ && overlayOpacityTrackW_ > 1.0f) {
        tempSettings_.tableOverlayOpacity = std::clamp((mouseX - overlayOpacityTrackX_) / overlayOpacityTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingOverlayScale_ && overlayScaleTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - overlayScaleTrackX_) / overlayScaleTrackW_, 0.0f, 1.0f);
        float sc = 0.40f + pct * 2.10f;
        if (std::abs(sc - 1.0f) < 0.03f) sc = 1.0f;
        tempSettings_.tableOverlayScale = sc;
        return true;
    }
    if (draggingOverlayRotation_ && overlayRotTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - overlayRotTrackX_) / overlayRotTrackW_, 0.0f, 1.0f);
        float deg = -180.0f + pct * 360.0f;
        if (std::abs(deg) < 3.0f) deg = 0.0f;
        else if (std::abs(deg - 90.0f) < 3.0f) deg = 90.0f;
        else if (std::abs(deg + 90.0f) < 3.0f) deg = -90.0f;
        tempSettings_.tableOverlayRotation = deg;
        return true;
    }
    if (draggingOverlaySurfaceBlend_ && overlaySurfaceTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - overlaySurfaceTrackX_) / overlaySurfaceTrackW_, 0.0f, 1.0f);
        if (pct < 0.03f) pct = 0.0f;
        tempSettings_.tableOverlaySurfaceBlend = pct;
        return true;
    }
    if (draggingOverlayBlur_ && overlayBlurTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - overlayBlurTrackX_) / overlayBlurTrackW_, 0.0f, 1.0f);
        if (pct < 0.03f) pct = 0.0f;
        tempSettings_.tableOverlayBlur = pct;
        return true;
    }
    if (draggingGoboPad_ && goboPadW_ > 12.0f && goboPadH_ > 12.0f) {
        const float u = std::clamp((mouseX - (goboPadX_ + 6.0f)) / (goboPadW_ - 12.0f), 0.0f, 1.0f);
        const float v = std::clamp((mouseY - (goboPadY_ + 6.0f)) / (goboPadH_ - 12.0f), 0.0f, 1.0f);
        float ox = -0.75f + u * 1.50f;
        float oy = -0.75f + v * 1.50f;
        if (std::abs(ox) < 0.03f && std::abs(oy) < 0.03f) { ox = 0.0f; oy = 0.0f; }
        tempSettings_.goboOffsetX = ox;
        tempSettings_.goboOffsetY = oy;
        return true;
    }
    if (draggingGoboScale_ && goboScaleTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - goboScaleTrackX_) / goboScaleTrackW_, 0.0f, 1.0f);
        float sc = 0.40f + pct * 2.10f;
        if (std::abs(sc - 1.0f) < 0.03f) sc = 1.0f;
        tempSettings_.goboScale = sc;
        return true;
    }
    if (draggingGoboRotation_ && goboRotTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - goboRotTrackX_) / goboRotTrackW_, 0.0f, 1.0f);
        float deg = -180.0f + pct * 360.0f;
        if (std::abs(deg) < 3.0f) deg = 0.0f;
        else if (std::abs(deg - 90.0f) < 3.0f) deg = 90.0f;
        else if (std::abs(deg + 90.0f) < 3.0f) deg = -90.0f;
        tempSettings_.goboRotation = deg;
        return true;
    }
    if (draggingDarkness_ && darkTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - darkTrackX_) / darkTrackW_, 0.0f, 1.0f);
        tempSettings_.sceneDarkness = pct * 0.85f;
        return true;
    }
    if (draggingLightStrength_ && lightStrTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - lightStrTrackX_) / lightStrTrackW_, 0.0f, 1.0f);
        tempSettings_.lightStrength = pct * 2.0f;
        return true;
    }
    if (draggingGoboSoftness_ && goboSoftTrackW_ > 1.0f) {
        float pct = std::clamp((mouseX - goboSoftTrackX_) / goboSoftTrackW_, 0.0f, 1.0f);
        tempSettings_.goboSoftness = 0.05f + pct * 0.95f;
        return true;
    }
    if (draggingDustMotes_ && dustMotesTrackW_ > 1.0f) {
        tempSettings_.dustMotesIntensity = std::clamp((mouseX - dustMotesTrackX_) / dustMotesTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingLightWaver_ && lightWaverTrackW_ > 1.0f) {
        tempSettings_.lightWaver = std::clamp((mouseX - lightWaverTrackX_) / lightWaverTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingLightWaverSpeed_ && lightWaverSpeedTrackW_ > 1.0f) {
        tempSettings_.lightWaverSpeed = std::clamp((mouseX - lightWaverSpeedTrackX_) / lightWaverSpeedTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingLightFlicker_ && lightFlickerTrackW_ > 1.0f) {
        tempSettings_.lightFlicker = std::clamp((mouseX - lightFlickerTrackX_) / lightFlickerTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingCloudOpacity_ && cloudOpacityTrackW_ > 1.0f) {
        tempSettings_.cloudOpacity = std::clamp((mouseX - cloudOpacityTrackX_) / cloudOpacityTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingRainIntensity_ && rainTrackW_ > 1.0f) {
        tempSettings_.rainIntensity = std::clamp((mouseX - rainTrackX_) / rainTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingSnowIntensity_ && snowTrackW_ > 1.0f) {
        tempSettings_.snowIntensity = std::clamp((mouseX - snowTrackX_) / snowTrackW_, 0.0f, 1.0f);
        return true;
    }
    if (draggingThemeScrollbar_ && (currentTab_ == 0 || currentTab_ == 1 || currentTab_ == 2 || currentTab_ == 3 || currentTab_ == 4) && contentScroller_.maxOffset() > 1.0f) {
        float denom = std::max(1.0f, themeSbTrackH_ - themeSbThumbH_);
        float frac = std::clamp((mouseY - themeSbTrackY_ - themeSbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
        contentScroller_.setOffsetImmediate(frac * contentScroller_.maxOffset());
        return true;
    }
    if (contentScroller_.isPointerDown() && (currentTab_ == 0 || currentTab_ == 1 || currentTab_ == 2 || currentTab_ == 3 || currentTab_ == 4)) {
        contentScroller_.moveDrag(mouseX, mouseY, /*allowAxisLock=*/true);
        return true;
    }
    return false;
}

bool SettingsDialog::handleKey(
    int key,
    int action,
    int mods,
    SolitaireBoard& board,
    AudioFoleyEngine& foley
) {
    (void)mods;
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) {
        const bool handled = optionPicker_.handleKey(key, action, foley);
        int pickedIdx = -1;
        if (optionPicker_.takeSelection(pickedIdx) && pendingOptionApply_) {
            auto fn = std::move(pendingOptionApply_);
            pendingOptionApply_ = nullptr;
            fn(pickedIdx, board, foley);
        }
        std::vector<bool> multiChecked;
        if (optionPicker_.takeMultiSelection(multiChecked) && pendingMultiOptionApply_) {
            pendingMultiOptionApply_(multiChecked, board, foley);
        }
        if (!optionPicker_.isOpen()) {
            pendingMultiOptionApply_ = nullptr;
        }
        return handled;
    }
    if (presetManager_.isOpen()) {
        const bool handled = presetManager_.handleKey(key, action, mods, foley);
        handlePresetManagerAction(board, foley);
        return handled;
    }
    if (action != 1 && action != 2) return true; // Press or repeat

    if (key == 256) { // GLFW_KEY_ESCAPE
        revertLiveState(board, foley);
        close();
        return true;
    }

    if (key == 257 || key == 335) { // GLFW_KEY_ENTER / KP_ENTER
        commitSettings();
        close();
        foley.triggerSound(SoundHandles::UiConfirm, 0.9f);
        return true;
    }

    if (editingSeed_) {
        if (key == 259) { // GLFW_KEY_BACKSPACE
            if (!seedText_.empty()) {
                seedText_.pop_back();
            }
            return true;
        }
    }

    if (key == 258) { // GLFW_KEY_TAB
        currentTab_ = (currentTab_ + 1) % 5;
        contentScroller_.reset(0.0f);
        editingSeed_ = false;
        return true;
    }

    return true;
}

bool SettingsDialog::handleChar(unsigned int codepoint) {
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) return true;
    if (presetManager_.isOpen()) {
        return presetManager_.handleChar(codepoint);
    }
    if (!editingSeed_) return false;
    if (codepoint >= '0' && codepoint <= '9' && seedText_.size() < 10) {
        seedText_.push_back(static_cast<char>(codepoint));
        return true;
    }
    return false;
}

bool SettingsDialog::handleScroll(float yoffset) {
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) {
        return optionPicker_.handleScroll(yoffset);
    }
    if (presetManager_.isOpen()) {
        return presetManager_.handleScroll(yoffset);
    }
    if (currentTab_ == 0 || currentTab_ == 1 || currentTab_ == 2 || currentTab_ == 3 || currentTab_ == 4) {
        contentScroller_.handleWheel(yoffset, 42.0f);
        return true;
    }
    return true;
}

} // namespace solengine
