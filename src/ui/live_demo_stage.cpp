#include "solengine/ui/live_demo_stage.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/table_renderer.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"
#include <algorithm>

namespace solengine {

LiveDemoStage::~LiveDemoStage() {
    stop();
}

void LiveDemoStage::stop() noexcept {
    autoPlay_.stop();
    solvePending_ = false;
    heuristicMode_ = false;
    hasBoard_ = false;
    gameId_.clear();
    clearHitRects();
}

void LiveDemoStage::setPaused(bool paused) noexcept {
    userPaused_ = paused;
    if (userPaused_) {
        autoPlay_.pause();
    } else if (autoPlay_.isPaused()) {
        autoPlay_.play();
    }
}

void LiveDemoStage::clearHitRects() const noexcept {
    stageRect_ = {};
    pauseBtnRect_ = {};
    speedBtnRect_ = {};
    nextSeedBtnRect_ = {};
    collapseBtnRect_ = {};
}

const char* LiveDemoStage::statusLabel() const noexcept {
    if (!hasBoard_) return "PREVIEW";
    if (userPaused_ || autoPlay_.isPaused()) return "PAUSED";
    if (solvePending_ || autoPlay_.isSolving()) return "SOLVING...";
    return "LIVE DEMO";
}

void LiveDemoStage::setGame(const SolitaireGameDef& def, bool forceNextSeed, float debounceSec) {
    const bool sameGame = (def.id == gameId_ && hasBoard_);
    if (sameGame && !forceNextSeed) {
        return;
    }

    if (!sameGame) {
        gameId_ = def.id;
        seedCursor_ = 0;
    } else {
        ++seedCursor_;
    }

    def_ = def;
    if (!def.demoSeeds.empty()) {
        seed_ = def.demoSeeds[seedCursor_ % def.demoSeeds.size()];
    } else if (def.demoSeed != 0) {
        seed_ = def.demoSeed + static_cast<uint32_t>(seedCursor_);
    } else {
        seed_ = 2026u + static_cast<uint32_t>(seedCursor_);
    }

    autoPlay_.stop();
    autoPlay_.setSpeed(speed_);
    solvePending_ = false;
    heuristicMode_ = false;
    heuristicTimer_ = 0.0f;
    loopTimer_ = 0.0f;

    // Deal immediately on an isolated preview board (Frame 0 instant layout)
    board_.setLayoutMode(ResponsiveLayoutMode::DesktopStandard);
    board_.newDeal(seed_, def);
    board_.computeLayout(640.0f, 400.0f);
    board_.triggerDealAnimation();
    hasBoard_ = true;

    const std::string cacheKey = def.id + "#" + std::to_string(seed_);
    auto it = moveCache_.find(cacheKey);
    if (it != moveCache_.end() && !it->second.empty()) {
        autoPlay_.startCachedMoves(it->second, seed_);
        autoPlay_.setSpeed(speed_);
        if (userPaused_) {
            autoPlay_.pause();
        }
    } else {
        solvePending_ = true;
        debounceTimer_ = forceNextSeed ? 0.05f : debounceSec;
    }
}

bool LiveDemoStage::stepHeuristic() {
    if (!hasBoard_ || board_.isVictory()) return false;

    const HintMove hint = board_.findBestHint();
    board_.clearHint();
    if (hint.valid) {
        const auto& piles = board_.piles();
        if (hint.fromPile < piles.size() && piles[hint.fromPile].type == PileType::Stock &&
            hint.fromPile == hint.toPile) {
            if (board_.drawFromStock()) return true;
        }
        if (board_.executeMove(hint.fromPile, hint.cardIndex, hint.toPile, true)) {
            return true;
        }
        if (board_.smartMove(hint.fromPile, hint.cardIndex)) {
            return true;
        }
    }

    if (board_.drawFromStock()) {
        return true;
    }
    return false;
}

void LiveDemoStage::update(float dt) {
    if (!hasBoard_) return;
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);

    board_.updateAnimations(clampedDt);

    if (solvePending_) {
        debounceTimer_ -= clampedDt;
        if (debounceTimer_ <= 0.0f) {
            solvePending_ = false;
            if (def_.supportsSolver || board_.hasScriptDemoStep()) {
                autoPlay_.setSpeed(speed_);
                const uint32_t maxStates = (def_.decks >= 2) ? 20000u : 12000u;
                autoPlay_.startPreview(board_, maxStates, 450.0f);
                if (userPaused_ && autoPlay_.isPlaying()) {
                    autoPlay_.pause();
                }
            } else {
                heuristicMode_ = true;
                heuristicTimer_ = 0.35f;
            }
        }
        return;
    }

    if (heuristicMode_) {
        if (userPaused_) return;
        const float iv = autoPlay_.moveInterval();
        heuristicTimer_ += clampedDt;
        if (heuristicTimer_ >= iv) {
            heuristicTimer_ = 0.0f;
            if (!stepHeuristic() || board_.isVictory()) {
                loopTimer_ += iv;
                if (loopTimer_ >= 1.8f) {
                    setGame(def_, true);
                }
            } else {
                loopTimer_ = 0.0f;
            }
        }
        return;
    }

    if (autoPlay_.isActive()) {
        const AutoPlayState prevState = autoPlay_.state();
        autoPlay_.update(clampedDt, board_, /*foley=*/nullptr);
        const AutoPlayState curState = autoPlay_.state();

        if (prevState == AutoPlayState::Solving && curState == AutoPlayState::Playing) {
            if (!autoPlay_.moves().empty()) {
                if (moveCache_.size() >= 64) {
                    moveCache_.clear();
                }
                const std::string cacheKey = gameId_ + "#" + std::to_string(seed_);
                moveCache_[cacheKey] = autoPlay_.moves();
            }
            autoPlay_.setSpeed(speed_);
            if (userPaused_) {
                autoPlay_.pause();
            }
        } else if (curState == AutoPlayState::Failed) {
            autoPlay_.stop();
            heuristicMode_ = true;
            heuristicTimer_ = 0.35f;
        } else if (curState == AutoPlayState::Completed || board_.isVictory()) {
            if (!userPaused_) {
                loopTimer_ += clampedDt;
                if (loopTimer_ >= 1.8f) {
                    setGame(def_, true);
                }
            }
        }
    }
}

void LiveDemoStage::render(
    eatsbits::ui::BatchRenderer2D& r,
    float x,
    float y,
    float w,
    float h,
    float mouseX,
    float mouseY,
    const ThemePalette& pal,
    const RenderOptions& opts
) const {
    clearHitRects();
    stageRect_ = {x, y, w, h};

    if (hasBoard_) {
        TableRenderer::renderMiniBoard(
            r, board_, stageRect_.x, stageRect_.y, stageRect_.w, stageRect_.h, pal,
            heuristicMode_ ? nullptr : &autoPlay_
        );
    } else {
        r.drawRoundedRect(stageRect_.x, stageRect_.y, stageRect_.w, stageRect_.h, 6.0f,
                          pal.feltR1, pal.feltG1, pal.feltB1, 0.90f, 4);
        r.drawRoundedRectOutline(stageRect_.x, stageRect_.y, stageRect_.w, stageRect_.h, 6.0f,
                                 pal.trimR, pal.trimG, pal.trimB, 0.50f, 1.0f, 4);
    }

    if (opts.rawGameplayOnly) {
        return;
    }

    auto drawMiniCtrlButton = [&](const RectF& rc, const char* label, bool activeHighlight) {
        const bool hov = rc.contains(mouseX, mouseY);
        r.drawRoundedRect(
            rc.x, rc.y, rc.w, rc.h, 4.0f,
            activeHighlight ? (pal.accentR * 0.30f + 0.06f) : (hov ? 0.18f : 0.08f),
            activeHighlight ? (pal.accentG * 0.30f + 0.05f) : (hov ? 0.16f : 0.07f),
            activeHighlight ? (pal.accentB * 0.30f + 0.04f) : (hov ? 0.14f : 0.06f),
            0.88f, 3
        );
        r.drawRoundedRectOutline(
            rc.x, rc.y, rc.w, rc.h, 4.0f,
            (hov || activeHighlight) ? pal.accentR : pal.trimR,
            (hov || activeHighlight) ? pal.accentG : pal.trimG,
            (hov || activeHighlight) ? pal.accentB : pal.trimB,
            hov ? 0.95f : 0.60f, 1.0f, 3
        );
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.0f, label);
        eatsbits::ui::glyph::drawVectorText(
            r, label, rc.x + (rc.w - tw) * 0.5f, rc.y + (rc.h - 9.0f) * 0.5f, 9.0f,
            (hov || activeHighlight) ? pal.accentR : 0.92f,
            (hov || activeHighlight) ? pal.accentG : 0.90f,
            (hov || activeHighlight) ? pal.accentB : 0.84f, 0.98f
        );
    };

    const bool isPaused = userPaused_ || autoPlay_.isPaused();

    if (opts.compactTopControls) {
        // Compact top-left status & optional game name pill
        std::string pillStr = std::string(statusLabel());
        if (opts.titleSuffix && opts.titleSuffix[0] != '\0') {
            pillStr += std::string("  |  ") + opts.titleSuffix;
        }
        const float rightReserve = (opts.showCollapseButton ? 154.0f : 108.0f);
        const float maxPillW = std::max(80.0f, stageRect_.w - rightReserve);
        float pillTw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, pillStr.c_str());
        while (pillTw > maxPillW - 14.0f && pillStr.size() > 8) {
            pillStr.resize(pillStr.size() - 4);
            pillStr += "...";
            pillTw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, pillStr.c_str());
        }
        r.drawRoundedRect(stageRect_.x + 6.0f, stageRect_.y + 6.0f, pillTw + 12.0f, 18.0f, 9.0f,
                          0.06f, 0.05f, 0.04f, 0.80f, 3);
        eatsbits::ui::glyph::drawVectorText(r, pillStr.c_str(), stageRect_.x + 12.0f, stageRect_.y + 10.5f, 8.5f,
                                            pal.accentR, pal.accentG, pal.accentB, 0.96f);

        // Top-right micro-controls
        const float ctrlH = 20.0f;
        const float ctrlY = stageRect_.y + 6.0f;
        float rightEdge = stageRect_.x + stageRect_.w - 6.0f;
        if (opts.showCollapseButton) {
            collapseBtnRect_ = {rightEdge - 40.0f, ctrlY, 40.0f, ctrlH};
            rightEdge = collapseBtnRect_.x - 4.0f;
            drawMiniCtrlButton(collapseBtnRect_, "HIDE", false);
        }
        nextSeedBtnRect_ = {rightEdge - 38.0f, ctrlY, 38.0f, ctrlH};
        rightEdge = nextSeedBtnRect_.x - 4.0f;
        if (opts.showSpeedButton) {
            speedBtnRect_ = {rightEdge - 30.0f, ctrlY, 30.0f, ctrlH};
            rightEdge = speedBtnRect_.x - 4.0f;
            drawMiniCtrlButton(speedBtnRect_, autoPlay_.speedLabel(), false);
        }
        pauseBtnRect_ = {rightEdge - 32.0f, ctrlY, 32.0f, ctrlH};
        drawMiniCtrlButton(pauseBtnRect_, isPaused ? "PLAY" : "II", userPaused_);
        drawMiniCtrlButton(nextSeedBtnRect_, "NEXT", false);
    } else {
        // Top-left live status badge inside stage
        const char* statusLbl = statusLabel();
        const float statusTw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, statusLbl);
        r.drawRoundedRect(stageRect_.x + 8.0f, stageRect_.y + 8.0f, statusTw + 14.0f, 18.0f, 9.0f,
                          0.06f, 0.05f, 0.04f, 0.80f, 3);
        r.drawRoundedRectOutline(stageRect_.x + 8.0f, stageRect_.y + 8.0f, statusTw + 14.0f, 18.0f, 9.0f,
                                 pal.accentR, pal.accentG, pal.accentB, 0.65f, 1.0f, 3);
        eatsbits::ui::glyph::drawVectorText(r, statusLbl, stageRect_.x + 15.0f, stageRect_.y + 12.5f, 8.5f,
                                            pal.accentR, pal.accentG, pal.accentB, 0.98f);

        // Bottom-right micro transport controls inside stage
        const float ctrlH = 22.0f;
        const float ctrlY = stageRect_.y + stageRect_.h - ctrlH - 8.0f;
        float rightEdge = stageRect_.x + stageRect_.w - 8.0f;
        nextSeedBtnRect_ = {rightEdge - 40.0f, ctrlY, 40.0f, ctrlH};
        rightEdge = nextSeedBtnRect_.x - 4.0f;
        if (opts.showSpeedButton) {
            speedBtnRect_ = {rightEdge - 32.0f, ctrlY, 32.0f, ctrlH};
            rightEdge = speedBtnRect_.x - 4.0f;
            drawMiniCtrlButton(speedBtnRect_, autoPlay_.speedLabel(), false);
        }
        pauseBtnRect_ = {rightEdge - 38.0f, ctrlY, 38.0f, ctrlH};
        drawMiniCtrlButton(pauseBtnRect_, isPaused ? "PLAY" : "II", userPaused_);
        drawMiniCtrlButton(nextSeedBtnRect_, "NEXT", false);
    }
}

bool LiveDemoStage::handleClick(
    float mouseX,
    float mouseY,
    AudioFoleyEngine& foley,
    bool* outCollapseClicked
) {
    if (pauseBtnRect_.contains(mouseX, mouseY)) {
        userPaused_ = !userPaused_;
        if (userPaused_) {
            autoPlay_.pause();
        } else {
            autoPlay_.play();
        }
        foley.triggerSound(FoleySound::WoodClick, 0.65f);
        return true;
    }
    if (speedBtnRect_.contains(mouseX, mouseY)) {
        autoPlay_.cycleSpeed();
        speed_ = autoPlay_.speed();
        foley.triggerSound(FoleySound::WoodClick, 0.65f);
        return true;
    }
    if (nextSeedBtnRect_.contains(mouseX, mouseY)) {
        userPaused_ = false;
        setGame(def_, true);
        foley.triggerSound(FoleySound::WoodClick, 0.70f);
        return true;
    }
    if (collapseBtnRect_.contains(mouseX, mouseY)) {
        if (outCollapseClicked) {
            *outCollapseClicked = true;
        }
        foley.triggerSound(FoleySound::WoodClick, 0.65f);
        return true;
    }
    return false;
}

} // namespace solengine
