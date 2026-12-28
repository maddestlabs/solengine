#include "solengine/ui/preset_manager_dialog.hpp"
#include "solengine/i18n.hpp"
#include "solengine/settings_manager.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/table_renderer.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"
#include <algorithm>
#include <cmath>

namespace solengine {

namespace {
std::string truncateText(const std::string& text, float fontSize, float maxW) {
    if (maxW <= 12.0f || text.empty()) return {};
    if (eatsbits::ui::glyph::getVectorTextWidth(fontSize, text) <= maxW) return text;
    std::string out = text;
    while (out.size() > 1 && eatsbits::ui::glyph::getVectorTextWidth(fontSize, out + "...") > maxW) {
        out.pop_back();
    }
    return out + "...";
}

bool hitRect(float mx, float my, float x, float y, float w, float h) noexcept {
    return (w > 0.5f && h > 0.5f && mx >= x && mx <= x + w && my >= y && my <= y + h);
}
} // namespace

void PresetManagerDialog::open(
    const std::string& activePresetId,
    const std::string& defaultNewName,
    bool isFork,
    bool startManage
) {
    activePresetId_ = activePresetId;
    defaultNewName_ = defaultNewName;
    isForkDefault_ = isFork;
    manageMode_ = startManage;
    creatingNew_ = false;
    createName_.clear();
    renamingPresetId_.clear();
    renameText_.clear();
    confirmDeleteId_.clear();
    pendingAction_ = PendingAction{};
    scroller_.reset(0.0f);
    scrollToActivePending_ = true;
    draggingScrollbar_ = false;
    pressedRow_ = -1;
    caretTime_ = 0.0f;
    keypadVisible_ = false;
    keypadUserToggled_ = false;
    keypad_.clearHitRects();
    isOpen_ = true;
}

void PresetManagerDialog::openCreatePrompt(
    const std::string& activePresetId,
    const std::string& defaultNewName,
    bool isFork
) {
    open(activePresetId, defaultNewName, isFork, /*startManage=*/false);
    creatingNew_ = true;
    createName_ = defaultNewName;
    if (createName_.size() > kMaxNameLen) {
        createName_.resize(kMaxNameLen);
    }
    textEdit_.moveToEnd(createName_);
    keypad_.syncAutoShift(createName_);
}

void PresetManagerDialog::close() noexcept {
    isOpen_ = false;
    creatingNew_ = false;
    renamingPresetId_.clear();
    confirmDeleteId_.clear();
    scroller_.cancelDrag();
    textEdit_.handleMouseUp();
    keypad_.clearHitRects();
    draggingScrollbar_ = false;
    pressedRow_ = -1;
}

void PresetManagerDialog::update(float dt) noexcept {
    if (!isOpen_) return;
    scroller_.update(dt);
    caretTime_ += dt;
    const bool isEditingText = creatingNew_ || !renamingPresetId_.empty();
    if (isEditingText && keypadVisible_) {
        const auto rep = keypad_.updateRepeat(dt);
        if (rep.type == OnscreenKeypad::EventType::Char) {
            handleChar(static_cast<unsigned int>(static_cast<unsigned char>(rep.ch)));
        } else if (rep.type == OnscreenKeypad::EventType::Backspace) {
            std::string& target = creatingNew_ ? createName_ : renameText_;
            if (textEdit_.backspace(target, false)) {
                keypad_.syncAutoShift(target);
                caretTime_ = 0.0f;
            }
        }
    }
}

bool PresetManagerDialog::takeAction(PendingAction& outAction) {
    if (pendingAction_.type == ActionType::None) return false;
    outAction = std::move(pendingAction_);
    pendingAction_ = PendingAction{};
    return true;
}

int PresetManagerDialog::totalRows() const noexcept {
    // Row 0 = Custom, Rows 1..N = presets
    return 1 + static_cast<int>(SettingsManager::instance().presets().size());
}

int PresetManagerDialog::hitTestRow(float mouseX, float mouseY) const noexcept {
    if (mouseX < listX_ || mouseX > listX_ + listW_ ||
        mouseY < listY_ || mouseY > listY_ + listH_) {
        return -1;
    }
    if (scroller_.maxOffset() > 1.0f && mouseX >= listX_ + listW_ - 16.0f) {
        return -1;
    }
    const float localY = (mouseY - listY_) + scroller_.offset() - kListPadTop;
    if (localY < 0.0f) return -1;
    const float stride = kRowH + kRowGap;
    const int idx = static_cast<int>(localY / stride);
    const float offsetInRow = localY - static_cast<float>(idx) * stride;
    if (idx < 0 || idx >= totalRows() || offsetInRow > kRowH) {
        return -1;
    }
    return idx;
}

PresetManagerDialog::RowButtons PresetManagerDialog::computeRowButtons(
    float itemX,
    float itemW,
    float rowY,
    bool isBuiltin,
    bool isRenamingThis,
    bool isConfirmDel
) const noexcept {
    RowButtons rb{};
    const float btnH = 22.0f;
    rb.y = rowY + (kRowH - btnH) * 0.5f;
    rb.h = btnH;
    float rightEdge = itemX + itemW - 6.0f;
    const float gap = 4.0f;

    if (isRenamingThis) {
        rb.cancelW = 24.0f;
        rb.cancelX = rightEdge - rb.cancelW;
        rightEdge = rb.cancelX - gap;

        rb.okW = 34.0f;
        rb.okX = rightEdge - rb.okW;
        return rb;
    }

    if (!isBuiltin) {
        rb.delW = isConfirmDel ? 44.0f : 32.0f;
        rb.delX = rightEdge - rb.delW;
        rightEdge = rb.delX - gap;

        rb.renW = 34.0f;
        rb.renX = rightEdge - rb.renW;
        rightEdge = rb.renX - gap;
    }

    rb.downW = 22.0f;
    rb.downX = rightEdge - rb.downW;
    rightEdge = rb.downX - gap;

    rb.upW = 22.0f;
    rb.upX = rightEdge - rb.upW;
    return rb;
}

void PresetManagerDialog::scrollActiveIntoView(bool animate) noexcept {
    if (listH_ <= 1.0f) return;
    int targetRow = 0;
    const auto& presets = SettingsManager::instance().presets();
    for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
        if (presets[static_cast<size_t>(i)].id == activePresetId_) {
            targetRow = i + 1;
            break;
        }
    }
    const float rowTop = kListPadTop + static_cast<float>(targetRow) * (kRowH + kRowGap);
    const float target = rowTop + kRowH * 0.5f - listH_ * 0.5f;
    scroller_.scrollTo(target, animate);
}

void PresetManagerDialog::commitCreate(AudioFoleyEngine& foley) {
    size_t s = 0;
    while (s < createName_.size() && std::isspace(static_cast<unsigned char>(createName_[s]))) ++s;
    size_t e = createName_.size();
    while (e > s && std::isspace(static_cast<unsigned char>(createName_[e - 1]))) --e;
    std::string finalName = (e > s) ? createName_.substr(s, e - s) : defaultNewName_;
    if (finalName.empty()) finalName = "Custom Preset";

    creatingNew_ = false;
    createName_.clear();
    pendingAction_ = PendingAction{ActionType::CreatePreset, "", finalName, false};
    foley.triggerSound(FoleySound::Sweep, 0.85f);
}

void PresetManagerDialog::commitRename(AudioFoleyEngine& foley) {
    if (renamingPresetId_.empty()) return;
    if (SettingsManager::instance().renameUserPreset(renamingPresetId_, renameText_)) {
        SettingsManager::instance().save();
        foley.triggerSound(FoleySound::WoodClick, 0.8f);
    }
    renamingPresetId_.clear();
    renameText_.clear();
}

void PresetManagerDialog::render(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float mouseX,
    float mouseY,
    const ThemePalette& pal,
    bool isClockwork,
    float timeSec
) {
    if (!isOpen_) return;

    const auto& cpal = clockwork_ui::palette();
    const auto& presets = SettingsManager::instance().presets();
    const int count = totalRows();

    // 1. Darkened backdrop
    r.drawRect(0.0f, 0.0f, screenW, screenH, 0.0f, 0.0f, 0.0f, 0.56f);

    // 2. Responsive dimensions
    isMobileLayout_ = (screenW < 640.0f) || (screenW < screenH);
    const bool isEditingText = creatingNew_ || !renamingPresetId_.empty();
    if (!isEditingText) {
        keypadVisible_ = false;
        keypadUserToggled_ = false;
    } else if (!keypadUserToggled_) {
        keypadVisible_ = isMobileLayout_;
    }

    const float maxDialogW = std::max(280.0f, screenW - 24.0f);
    const float desiredW = manageMode_ ? 460.0f : (keypadVisible_ ? 440.0f : 400.0f);
    dialogW_ = std::min(maxDialogW, std::clamp(screenW * 0.54f, 320.0f, desiredW));

    const float contentTotalH = kListPadTop + kListPadBottom
        + static_cast<float>(count) * kRowH
        + static_cast<float>(std::max(0, count - 1)) * kRowGap;

    const float createExtra = creatingNew_ ? (kCreateBarH + 8.0f) : 0.0f;

    OnscreenKeypad::Config kpCfg{};
    kpCfg.mode = OnscreenKeypad::Mode::TextEntry;
    kpCfg.compact = !isMobileLayout_;
    kpCfg.hasInput = creatingNew_ ? !createName_.empty() : !renameText_.empty();
    kpCfg.isClockwork = isClockwork;
    kpCfg.submitLabel = creatingNew_ ? "SAVE" : "OK";
    const float kpW = dialogW_ - 2.0f * kOuterPadX;
    const float kpH = (isEditingText && keypadVisible_) ? OnscreenKeypad::computeHeight(kpW, kpCfg) : 0.0f;
    const float kpExtra = (kpH > 0.5f) ? (kpH + 8.0f) : 0.0f;

    const float availForList = screenH - 24.0f - kHeaderH - 8.0f - createExtra - kpExtra - kFooterH;
    const float maxListH = std::max(72.0f, std::min(std::min(screenH * 0.54f, 340.0f), availForList));
    listH_ = std::min(std::max(contentTotalH, 72.0f), maxListH);
    dialogH_ = kHeaderH + 8.0f + createExtra + listH_ + kpExtra + kFooterH;
    dialogX_ = (screenW - dialogW_) * 0.5f;
    dialogY_ = std::max(12.0f, (screenH - dialogH_) * 0.5f);

    createBarY_ = dialogY_ + kHeaderH + 8.0f;
    listX_ = dialogX_ + kOuterPadX;
    listY_ = createBarY_ + createExtra;
    listW_ = dialogW_ - 2.0f * kOuterPadX;

    scroller_.setBounds(contentTotalH, listH_);
    if (scrollToActivePending_) {
        scrollToActivePending_ = false;
        scrollActiveIntoView(/*animate=*/false);
    }

    // 3. Chassis / Frame
    {
        eatsbits::ui::LightSource2D light{dialogX_ + dialogW_ * 0.5f, dialogY_ - 180.0f, 450.0f};
        r.drawRectDropShadow(dialogX_, dialogY_, dialogW_, dialogH_, 10.0f, 20.0f, light, isClockwork ? 0.72f : 0.68f);
        if (isClockwork) {
            clockwork_ui::drawChassisFrame(r, dialogX_, dialogY_, dialogW_, dialogH_, 8.0f, true, false, timeSec);
        } else {
            r.drawRoundedRectGradient(
                dialogX_, dialogY_, dialogW_, dialogH_, 8.0f,
                pal.woodR0 + 0.08f, pal.woodG0 + 0.06f, pal.woodB0 + 0.05f,
                pal.woodR1 + 0.03f, pal.woodG1 + 0.02f, pal.woodB1 + 0.02f,
                0.99f, 6
            );
            r.drawRoundedRectOutline(dialogX_, dialogY_, dialogW_, dialogH_, 8.0f, pal.trimR, pal.trimG, pal.trimB, 0.95f, 1.8f, 6);
        }
    }

    // 4. Header + Close [X]
    if (isClockwork) {
        r.drawRoundedRect(dialogX_ + 3.0f, dialogY_ + 3.0f, dialogW_ - 6.0f, kHeaderH - 3.0f, 6.0f,
                          cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB, 0.94f, 4);
        r.drawLine(dialogX_ + 4.0f, dialogY_ + kHeaderH, dialogX_ + dialogW_ - 4.0f, dialogY_ + kHeaderH,
                   cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.75f, 1.2f);
    } else {
        r.drawRoundedRect(dialogX_ + 2.0f, dialogY_ + 2.0f, dialogW_ - 4.0f, kHeaderH - 2.0f, 6.0f,
                          pal.woodR0 + 0.02f, pal.woodG0 + 0.01f, pal.woodB0 + 0.01f, 0.96f, 4);
        r.drawLine(dialogX_ + 4.0f, dialogY_ + kHeaderH, dialogX_ + dialogW_ - 4.0f, dialogY_ + kHeaderH,
                   pal.trimR, pal.trimG, pal.trimB, 0.65f, 1.2f);
    }

    const float closeBtnSize = 24.0f;
    const float closeBtnX = dialogX_ + dialogW_ - closeBtnSize - 10.0f;
    const float closeBtnY = dialogY_ + (kHeaderH - closeBtnSize) * 0.5f;
    const bool closeHov = hitRect(mouseX, mouseY, closeBtnX, closeBtnY, closeBtnSize, closeBtnSize);
    clockwork_ui::drawClockworkCloseButton(r, closeBtnX, closeBtnY, closeBtnSize, closeHov, timeSec);

    // Keypad toggle button in header while creating or renaming a preset
    keypadToggleW_ = 0.0f;
    keypadToggleH_ = 0.0f;
    if (isEditingText) {
        keypadToggleW_ = 28.0f;
        keypadToggleH_ = 22.0f;
        keypadToggleX_ = closeBtnX - keypadToggleW_ - 8.0f;
        keypadToggleY_ = dialogY_ + (kHeaderH - keypadToggleH_) * 0.5f;
        const bool kbHov = hitRect(mouseX, mouseY, keypadToggleX_, keypadToggleY_, keypadToggleW_, keypadToggleH_);
        OnscreenKeypad::drawToggleButton(
            r, keypadToggleX_, keypadToggleY_, keypadToggleW_, keypadToggleH_,
            keypadVisible_, kbHov, pal, false
        );
    }

    const char* title = creatingNew_
        ? (isForkDefault_ ? "FORK PRESET" : "NEW PRESET")
        : (manageMode_ ? "MANAGE PRESETS" : "SELECT PRESET");
    eatsbits::ui::glyph::drawVectorText(
        r, title, dialogX_ + 14.0f, dialogY_ + 14.0f, 12.0f,
        isClockwork ? cpal.furnaceCoreR : pal.accentR,
        isClockwork ? cpal.furnaceCoreG : pal.accentG,
        isClockwork ? cpal.furnaceCoreB : pal.accentB,
        1.0f
    );

    const bool showCaret = (std::fmod(caretTime_, 1.0f) < 0.55f);

    // 4b. Inline Create / Fork Name Bar
    if (creatingNew_) {
        const float barX = listX_;
        const float barY = createBarY_;
        const float barW = listW_;
        const float barH = kCreateBarH;

        r.drawRoundedRect(barX, barY, barW, barH, 5.0f,
                          isClockwork ? cpal.panelBedR : (pal.woodR0 + 0.02f),
                          isClockwork ? cpal.panelBedG : (pal.woodG0 + 0.02f),
                          isClockwork ? cpal.panelBedB : (pal.woodB0 + 0.01f), 0.96f, 4);
        r.drawRoundedRectOutline(barX, barY, barW, barH, 5.0f,
                                 isClockwork ? cpal.furnaceAmberR : pal.accentR,
                                 isClockwork ? cpal.furnaceAmberG : pal.accentG,
                                 isClockwork ? cpal.furnaceAmberB : pal.accentB, 0.85f, 1.3f, 4);

        const float btnH = 26.0f;
        const float btnY = barY + (barH - btnH) * 0.5f;
        createCancelW_ = 28.0f;
        createCancelX_ = barX + barW - createCancelW_ - 6.0f;
        createCancelY_ = btnY;
        createCancelH_ = btnH;

        createSaveW_ = 54.0f;
        createSaveX_ = createCancelX_ - createSaveW_ - 5.0f;
        createSaveY_ = btnY;
        createSaveH_ = btnH;

        const float inputX = barX + 8.0f;
        const float inputY = btnY;
        const float inputW = std::max(60.0f, createSaveX_ - inputX - 8.0f);
        const float inputH = btnH;

        r.drawRoundedRect(inputX, inputY, inputW, inputH, 3.0f, 0.06f, 0.06f, 0.07f, 0.92f, 3);
        r.drawRoundedRectOutline(inputX, inputY, inputW, inputH, 3.0f,
                                 isClockwork ? cpal.brassMidR : pal.trimR,
                                 isClockwork ? cpal.brassMidG : pal.trimG,
                                 isClockwork ? cpal.brassMidB : pal.trimB, 0.75f, 1.0f, 3);

        const float textX = inputX + 7.0f;
        const float maxRightX = inputX + inputW - 6.0f;
        const float accR = isClockwork ? cpal.furnaceCoreR : pal.accentR;
        const float accG = isClockwork ? cpal.furnaceCoreG : pal.accentG;
        const float accB = isClockwork ? cpal.furnaceCoreB : pal.accentB;
        if (createName_.empty()) {
            eatsbits::ui::glyph::drawVectorText(r, tr("preset.placeholder", "Preset name..."), textX + 3.0f, inputY + 7.5f, 10.5f, 0.55f, 0.53f, 0.50f, 0.85f);
            if (showCaret) {
                r.drawRect(textX, inputY + 5.0f, 1.6f, inputH - 10.0f, accR, accG, accB, 0.96f);
            }
        } else {
            const std::string fitInput = truncateText(createName_, 11.0f, inputW - 14.0f);
            textEdit_.renderSelection(r, createName_, textX, inputY + 5.0f, inputH - 10.0f, 11.0f, accR, accG, accB, maxRightX);
            eatsbits::ui::glyph::drawVectorText(r, fitInput.c_str(), textX, inputY + 7.5f, 11.0f, 0.98f, 0.96f, 0.90f, 1.0f);
            if (showCaret) {
                textEdit_.renderCaret(r, createName_, textX, inputY + 5.0f, inputH - 10.0f, 11.0f, accR, accG, accB, maxRightX);
            }
        }

        const bool saveHov = hitRect(mouseX, mouseY, createSaveX_, createSaveY_, createSaveW_, createSaveH_);
        const bool cancHov = hitRect(mouseX, mouseY, createCancelX_, createCancelY_, createCancelW_, createCancelH_);
        if (isClockwork) {
            clockwork_ui::drawBrassButton(r, createSaveX_, createSaveY_, createSaveW_, createSaveH_, 3.0f, std::string(tr("common.save", "SAVE")).c_str(), saveHov, false, 9.5f);
            clockwork_ui::drawPewterButton(r, createCancelX_, createCancelY_, createCancelW_, createCancelH_, 3.0f, "X", cancHov, false, 9.5f);
        } else {
            r.drawRoundedRect(createSaveX_, createSaveY_, createSaveW_, createSaveH_, 3.0f,
                              pal.woodR0 + (saveHov ? 0.16f : 0.10f), pal.woodG0 + (saveHov ? 0.12f : 0.08f), pal.woodB0 + 0.05f, 0.96f, 3);
            r.drawRoundedRectOutline(createSaveX_, createSaveY_, createSaveW_, createSaveH_, 3.0f,
                                     pal.accentR, pal.accentG, pal.accentB, saveHov ? 1.0f : 0.80f, 1.1f, 3);
            const float sw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, "SAVE");
            eatsbits::ui::glyph::drawVectorText(r, "SAVE", createSaveX_ + (createSaveW_ - sw) * 0.5f, createSaveY_ + 8.0f, 9.5f,
                                                pal.accentR, pal.accentG, pal.accentB, 1.0f);

            r.drawRoundedRect(createCancelX_, createCancelY_, createCancelW_, createCancelH_, 3.0f,
                              pal.woodR0 + (cancHov ? 0.12f : 0.05f), pal.woodG0 + 0.04f, pal.woodB0 + 0.03f, 0.92f, 3);
            r.drawRoundedRectOutline(createCancelX_, createCancelY_, createCancelW_, createCancelH_, 3.0f,
                                     pal.trimR, pal.trimG, pal.trimB, cancHov ? 0.95f : 0.60f, 1.0f, 3);
            const float cw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, "X");
            eatsbits::ui::glyph::drawVectorText(r, "X", createCancelX_ + (createCancelW_ - cw) * 0.5f, createCancelY_ + 8.0f, 9.5f,
                                                0.88f, 0.85f, 0.80f, 1.0f);
        }
    }

    // 5. Recessed List Panel Bed
    if (isClockwork) {
        r.drawRoundedRect(listX_, listY_, listW_, listH_, 5.0f, cpal.panelBedR, cpal.panelBedG, cpal.panelBedB, 0.96f, 4);
        r.drawRoundedRectOutline(listX_, listY_, listW_, listH_, 5.0f, cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.80f, 1.1f, 4);
    } else {
        r.drawRoundedRect(listX_, listY_, listW_, listH_, 5.0f, pal.woodR0 + 0.01f, pal.woodG0 + 0.01f, pal.woodB0 + 0.01f, 0.92f, 4);
        r.drawRoundedRectOutline(listX_, listY_, listW_, listH_, 5.0f, pal.trimR, pal.trimG, pal.trimB, 0.50f, 1.0f, 4);
    }

    // 6. Scrollable Preset Rows
    {
        auto scissor = r.makeScissorScope(listX_ + 2.0f, listY_ + 2.0f, listW_ - 4.0f, listH_ - 4.0f);
        const bool hasScrollbar = (scroller_.maxOffset() > 1.0f);
        const float itemX = listX_ + 8.0f;
        const float itemW = listW_ - 16.0f - (hasScrollbar ? 12.0f : 0.0f);
        const int hoveredRow = (draggingScrollbar_ || scroller_.isDragging()) ? -1 : hitTestRow(mouseX, mouseY);
        const float scrollY = scroller_.offset();

        auto drawMiniBtn = [&](float bx, float by, float bw, float bh, const char* lbl, bool hov, bool enabled, bool danger) {
            const float alpha = enabled ? 0.95f : 0.35f;
            if (danger) {
                r.drawRoundedRect(bx, by, bw, bh, 3.0f, hov ? 0.55f : 0.42f, 0.12f, 0.10f, alpha, 3);
                r.drawRoundedRectOutline(bx, by, bw, bh, 3.0f, 0.95f, 0.38f, 0.30f, enabled ? 0.95f : 0.35f, 1.1f, 3);
            } else if (isClockwork) {
                r.drawRoundedRect(bx, by, bw, bh, 3.0f,
                                  hov && enabled ? cpal.chassisLightR : cpal.chassisDarkR,
                                  hov && enabled ? cpal.chassisLightG : cpal.chassisDarkG,
                                  hov && enabled ? cpal.chassisLightB : cpal.chassisDarkB, alpha, 3);
                r.drawRoundedRectOutline(bx, by, bw, bh, 3.0f,
                                         hov && enabled ? cpal.brassBrightR : cpal.brassDarkR,
                                         hov && enabled ? cpal.brassBrightG : cpal.brassDarkG,
                                         hov && enabled ? cpal.brassBrightB : cpal.brassDarkB, alpha, 1.0f, 3);
            } else {
                r.drawRoundedRect(bx, by, bw, bh, 3.0f,
                                  pal.woodR0 + (hov && enabled ? 0.14f : 0.07f),
                                  pal.woodG0 + (hov && enabled ? 0.11f : 0.05f),
                                  pal.woodB0 + (hov && enabled ? 0.08f : 0.04f), alpha, 3);
                r.drawRoundedRectOutline(bx, by, bw, bh, 3.0f,
                                         hov && enabled ? pal.accentR : pal.trimR,
                                         hov && enabled ? pal.accentG : pal.trimG,
                                         hov && enabled ? pal.accentB : pal.trimB, enabled ? (hov ? 0.95f : 0.65f) : 0.25f, 1.0f, 3);
            }
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, lbl);
            const float tx = bx + (bw - tw) * 0.5f;
            const float ty = by + (bh - 8.5f) * 0.5f;
            if (danger) {
                eatsbits::ui::glyph::drawVectorText(r, lbl, tx, ty, 8.5f, 1.0f, 0.90f, 0.88f, alpha);
            } else {
                eatsbits::ui::glyph::drawVectorText(r, lbl, tx, ty, 8.5f,
                                                    hov && enabled ? (isClockwork ? cpal.furnaceCoreR : pal.accentR) : 0.90f,
                                                    hov && enabled ? (isClockwork ? cpal.furnaceCoreG : pal.accentG) : 0.87f,
                                                    hov && enabled ? (isClockwork ? cpal.furnaceCoreB : pal.accentB) : 0.82f,
                                                    alpha);
            }
        };

        for (int i = 0; i < count; ++i) {
            const float rowY = listY_ + kListPadTop + static_cast<float>(i) * (kRowH + kRowGap) - scrollY;
            if (rowY + kRowH < listY_ - 2.0f || rowY > listY_ + listH_ + 2.0f) continue;

            const bool isCustomRow = (i == 0);
            const ScenePreset* p = isCustomRow ? nullptr : &presets[static_cast<size_t>(i - 1)];
            const bool isSelected = isCustomRow ? activePresetId_.empty() : (p->id == activePresetId_);
            const bool isHovered = (i == hoveredRow);
            const bool isRenamingThis = (!isCustomRow && !renamingPresetId_.empty() && p->id == renamingPresetId_);
            const bool isConfirmDel = (!isCustomRow && !confirmDeleteId_.empty() && p->id == confirmDeleteId_);

            // Row background
            if (isClockwork) {
                const float bgR = isSelected ? cpal.brassDarkR : (isHovered ? cpal.chassisLightR : cpal.chassisDarkR);
                const float bgG = isSelected ? cpal.brassDarkG : (isHovered ? cpal.chassisLightG : cpal.chassisDarkG);
                const float bgB = isSelected ? cpal.brassDarkB : (isHovered ? cpal.chassisLightB : cpal.chassisDarkB);
                r.drawRoundedRect(itemX, rowY, itemW, kRowH, 4.0f, bgR, bgG, bgB, isSelected ? 0.92f : 0.82f, 4);
                r.drawRoundedRectOutline(itemX, rowY, itemW, kRowH, 4.0f,
                                         isSelected ? cpal.furnaceCoreR : (isHovered ? cpal.brassBrightR : cpal.brassDarkR),
                                         isSelected ? cpal.furnaceCoreG : (isHovered ? cpal.brassBrightG : cpal.brassDarkG),
                                         isSelected ? cpal.furnaceCoreB : (isHovered ? cpal.brassBrightB : cpal.brassDarkB),
                                         isSelected ? 0.95f : (isHovered ? 0.85f : 0.45f), isSelected ? 1.3f : 1.0f, 4);
            } else {
                const float boost = isSelected ? 0.13f : (isHovered ? 0.08f : 0.03f);
                r.drawRoundedRect(itemX, rowY, itemW, kRowH, 4.0f,
                                  pal.woodR0 + boost, pal.woodG0 + boost * 0.8f, pal.woodB0 + boost * 0.6f, 0.92f, 4);
                r.drawRoundedRectOutline(itemX, rowY, itemW, kRowH, 4.0f,
                                         isSelected ? pal.accentR : pal.trimR,
                                         isSelected ? pal.accentG : pal.trimG,
                                         isSelected ? pal.accentB : pal.trimB,
                                         isSelected ? 0.95f : (isHovered ? 0.78f : 0.40f), isSelected ? 1.3f : 1.0f, 4);
            }

            // Active indicator dot
            if (isSelected) {
                r.drawRoundedRect(itemX + 6.0f, rowY + (kRowH - 6.0f) * 0.5f, 6.0f, 6.0f, 3.0f,
                                  isClockwork ? cpal.furnaceCoreR : pal.accentR,
                                  isClockwork ? cpal.furnaceCoreG : pal.accentG,
                                  isClockwork ? cpal.furnaceCoreB : pal.accentB, 1.0f, 2);
            }

            const float textStartX = itemX + (isSelected ? 18.0f : 10.0f);

            if (manageMode_ && !isCustomRow) {
                const RowButtons rb = computeRowButtons(itemX, itemW, rowY, p->isBuiltin, isRenamingThis, isConfirmDel);
                const float rightLimitX = isRenamingThis ? rb.okX : rb.upX;

                if (isRenamingThis) {
                    const float inX = itemX + 6.0f;
                    const float inY = rowY + 4.0f;
                    const float inW = std::max(40.0f, rightLimitX - inX - 6.0f);
                    const float inH = kRowH - 8.0f;
                    r.drawRoundedRect(inX, inY, inW, inH, 3.0f, 0.05f, 0.05f, 0.06f, 0.95f, 3);
                    r.drawRoundedRectOutline(inX, inY, inW, inH, 3.0f,
                                             isClockwork ? cpal.furnaceCoreR : pal.accentR,
                                             isClockwork ? cpal.furnaceCoreG : pal.accentG,
                                             isClockwork ? cpal.furnaceCoreB : pal.accentB, 0.90f, 1.1f, 3);
                    const float rTextX = inX + 6.0f;
                    const float rMaxRightX = inX + inW - 5.0f;
                    const float rAccR = isClockwork ? cpal.furnaceCoreR : pal.accentR;
                    const float rAccG = isClockwork ? cpal.furnaceCoreG : pal.accentG;
                    const float rAccB = isClockwork ? cpal.furnaceCoreB : pal.accentB;
                    const std::string rFit = truncateText(renameText_, 10.5f, inW - 12.0f);
                    textEdit_.renderSelection(r, renameText_, rTextX, inY + 4.0f, inH - 8.0f, 10.5f, rAccR, rAccG, rAccB, rMaxRightX);
                    eatsbits::ui::glyph::drawVectorText(r, rFit.c_str(), rTextX, inY + 6.5f, 10.5f, 0.98f, 0.96f, 0.90f, 1.0f);
                    if (showCaret) {
                        textEdit_.renderCaret(r, renameText_, rTextX, inY + 4.0f, inH - 8.0f, 10.5f, rAccR, rAccG, rAccB, rMaxRightX);
                    }

                    drawMiniBtn(rb.okX, rb.y, rb.okW, rb.h, "OK", hitRect(mouseX, mouseY, rb.okX, rb.y, rb.okW, rb.h), true, false);
                    drawMiniBtn(rb.cancelX, rb.y, rb.cancelW, rb.h, "X", hitRect(mouseX, mouseY, rb.cancelX, rb.y, rb.cancelW, rb.h), true, false);
                } else {
                    const float maxLabelW = std::max(24.0f, rightLimitX - textStartX - 8.0f);
                    const std::string dispName = truncateText(p->name, 10.5f, maxLabelW);
                    eatsbits::ui::glyph::drawVectorText(
                        r, dispName.c_str(), textStartX, rowY + 10.5f, 10.5f,
                        isSelected ? (isClockwork ? cpal.furnaceCoreR : pal.accentR) : 0.93f,
                        isSelected ? (isClockwork ? cpal.furnaceCoreG : pal.accentG) : 0.90f,
                        isSelected ? (isClockwork ? cpal.furnaceCoreB : pal.accentB) : 0.84f,
                        1.0f
                    );

                    const int pIdx = i - 1;
                    const bool canUp = (pIdx > 0);
                    const bool canDown = (pIdx + 1 < static_cast<int>(presets.size()));
                    drawMiniBtn(rb.upX, rb.y, rb.upW, rb.h, "^", hitRect(mouseX, mouseY, rb.upX, rb.y, rb.upW, rb.h), canUp, false);
                    drawMiniBtn(rb.downX, rb.y, rb.downW, rb.h, "v", hitRect(mouseX, mouseY, rb.downX, rb.y, rb.downW, rb.h), canDown, false);
                    if (!p->isBuiltin) {
                        drawMiniBtn(rb.renX, rb.y, rb.renW, rb.h, "REN", hitRect(mouseX, mouseY, rb.renX, rb.y, rb.renW, rb.h), true, false);
                        drawMiniBtn(rb.delX, rb.y, rb.delW, rb.h, isConfirmDel ? "DEL?" : "DEL",
                                    hitRect(mouseX, mouseY, rb.delX, rb.y, rb.delW, rb.h), true, isConfirmDel);
                    }
                }
            } else {
                // Pick mode (or Custom row)
                const char* badge = isCustomRow ? "" : (p->isBuiltin ? "BUILT-IN" : "USER");
                float badgeW = 0.0f;
                if (badge[0] != '\0') {
                    badgeW = eatsbits::ui::glyph::getVectorTextWidth(8.5f, badge) + 12.0f;
                    eatsbits::ui::glyph::drawVectorText(
                        r, badge, itemX + itemW - badgeW + 4.0f, rowY + 11.5f, 8.5f,
                        p->isBuiltin ? 0.68f : (isClockwork ? cpal.brassHighlightR : pal.accentR),
                        p->isBuiltin ? 0.66f : (isClockwork ? cpal.brassHighlightG : pal.accentG),
                        p->isBuiltin ? 0.62f : (isClockwork ? cpal.brassHighlightB : pal.accentB),
                        0.85f
                    );
                }
                const float maxLabelW = std::max(30.0f, (itemX + itemW - badgeW - 8.0f) - textStartX);
                const std::string label = isCustomRow ? std::string("Custom") : p->name;
                const std::string dispName = truncateText(label, 11.0f, maxLabelW);
                eatsbits::ui::glyph::drawVectorText(
                    r, dispName.c_str(), textStartX, rowY + 10.0f, 11.0f,
                    isSelected ? (isClockwork ? cpal.furnaceCoreR : pal.accentR) : 0.94f,
                    isSelected ? (isClockwork ? cpal.furnaceCoreG : pal.accentG) : 0.91f,
                    isSelected ? (isClockwork ? cpal.furnaceCoreB : pal.accentB) : 0.85f,
                    1.0f
                );
            }
        }

        // Scrollbar
        if (hasScrollbar) {
            sbTrackY_ = listY_ + 6.0f;
            sbTrackH_ = std::max(24.0f, listH_ - 12.0f);
            float thumbY = sbTrackY_;
            float thumbH = 22.0f;
            scroller_.computeThumb(sbTrackY_, sbTrackH_, thumbY, thumbH);
            sbThumbH_ = thumbH;
            const bool sbHov = (mouseX >= listX_ + listW_ - 16.0f && mouseX <= listX_ + listW_ &&
                                mouseY >= sbTrackY_ && mouseY <= sbTrackY_ + sbTrackH_) || draggingScrollbar_;
            const float activeAlpha = sbHov ? 1.0f : std::max(0.35f, scroller_.indicatorAlpha());
            const float sbW = sbHov ? 6.0f : 4.5f;
            const float sbX = listX_ + listW_ - sbW - 4.0f;
            r.drawRoundedRect(sbX, sbTrackY_, sbW, sbTrackH_, sbW * 0.5f, 0.08f, 0.07f, 0.06f, 0.45f * activeAlpha, 2);
            r.drawRoundedRect(sbX, thumbY, sbW, thumbH, sbW * 0.5f,
                              isClockwork ? cpal.brassBrightR : pal.accentR,
                              isClockwork ? cpal.brassBrightG : pal.accentG,
                              isClockwork ? cpal.brassBrightB : pal.accentB, 0.90f * activeAlpha, 2);
        }
    }

    // 6b. In-engine QWERTY Text Entry Keypad (below list when creating/renaming)
    keypadW_ = 0.0f;
    keypadH_ = 0.0f;
    if (isEditingText && keypadVisible_ && kpH > 0.5f) {
        keypadX_ = listX_;
        keypadY_ = listY_ + listH_ + 8.0f;
        keypadW_ = listW_;
        keypadH_ = kpH;
        keypad_.render(r, keypadX_, keypadY_, keypadW_, keypadH_, mouseX, mouseY, pal, kpCfg);
    } else {
        keypad_.clearHitRects();
    }

    // 7. Footer Buttons: [ MANAGE ]  [ + NEW / FORK ]  [ DONE ]
    {
        const float footY = listY_ + listH_ + kpExtra + 6.0f;
        const float btnH = 26.0f;
        const float gap = 8.0f;
        const float totalW = listW_;
        const float doneW = 74.0f;
        const float manageW = 92.0f;
        const float newW = std::max(84.0f, totalW - doneW - manageW - gap * 2.0f);

        manageBtnX_ = listX_;
        manageBtnY_ = footY;
        manageBtnW_ = manageW;
        manageBtnH_ = btnH;

        newBtnX_ = manageBtnX_ + manageBtnW_ + gap;
        newBtnY_ = footY;
        newBtnW_ = newW;
        newBtnH_ = btnH;

        doneBtnX_ = newBtnX_ + newBtnW_ + gap;
        doneBtnY_ = footY;
        doneBtnW_ = doneW;
        doneBtnH_ = btnH;

        const bool manageHov = hitRect(mouseX, mouseY, manageBtnX_, manageBtnY_, manageBtnW_, manageBtnH_);
        const bool newHov = hitRect(mouseX, mouseY, newBtnX_, newBtnY_, newBtnW_, newBtnH_);
        const bool doneHov = hitRect(mouseX, mouseY, doneBtnX_, doneBtnY_, doneBtnW_, doneBtnH_);

        const char* manageLbl = manageMode_ ? "PICK MODE" : "MANAGE";
        const char* newLbl = isForkDefault_ ? "FORK PRESET" : "+ NEW PRESET";

        auto drawFooterBtn = [&](float x, float y, float w, float h, const char* lbl, bool hov, bool active) {
            if (isClockwork) {
                if (active) {
                    clockwork_ui::drawBrassButton(r, x, y, w, h, 4.0f, lbl, hov, false, 9.5f);
                } else {
                    clockwork_ui::drawPewterButton(r, x, y, w, h, 4.0f, lbl, hov, false, 9.5f);
                }
            } else {
                r.drawRoundedRect(x, y, w, h, 4.0f,
                                  pal.woodR0 + (active ? 0.14f : (hov ? 0.10f : 0.05f)),
                                  pal.woodG0 + (active ? 0.10f : (hov ? 0.08f : 0.04f)),
                                  pal.woodB0 + 0.03f, 0.95f, 4);
                r.drawRoundedRectOutline(x, y, w, h, 4.0f,
                                         (active || hov) ? pal.accentR : pal.trimR,
                                         (active || hov) ? pal.accentG : pal.trimG,
                                         (active || hov) ? pal.accentB : pal.trimB,
                                         active ? 0.98f : (hov ? 0.90f : 0.65f), active ? 1.3f : 1.0f, 4);
                const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, lbl);
                eatsbits::ui::glyph::drawVectorText(r, lbl, x + (w - tw) * 0.5f, y + 8.0f, 9.5f,
                                                    (active || hov) ? pal.accentR : 0.90f,
                                                    (active || hov) ? pal.accentG : 0.87f,
                                                    (active || hov) ? pal.accentB : 0.82f, 1.0f);
            }
        };

        drawFooterBtn(manageBtnX_, manageBtnY_, manageBtnW_, manageBtnH_, manageLbl, manageHov, manageMode_);
        drawFooterBtn(newBtnX_, newBtnY_, newBtnW_, newBtnH_, newLbl, newHov, creatingNew_);
        drawFooterBtn(doneBtnX_, doneBtnY_, doneBtnW_, doneBtnH_, "DONE", doneHov, false);
    }
}

bool PresetManagerDialog::handleMouseButton(
    int button,
    int action,
    float mouseX,
    float mouseY,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (button != 0) return true;

    if (action == 0) { // Release
        if (draggingScrollbar_) {
            draggingScrollbar_ = false;
            return true;
        }
        textEdit_.handleMouseUp();
        keypad_.cancelRepeat();
        const bool wasDragging = scroller_.isDragging();
        scroller_.endDrag();
        const int releasedRow = pressedRow_;
        pressedRow_ = -1;

        if (!wasDragging && releasedRow >= 0 && !manageMode_) {
            const float dx = mouseX - pressMouseX_;
            const float dy = mouseY - pressMouseY_;
            if (dx * dx + dy * dy <= 64.0f && hitTestRow(mouseX, mouseY) == releasedRow) {
                if (releasedRow == 0) {
                    activePresetId_.clear();
                    pendingAction_ = PendingAction{ActionType::SelectPreset, "", "", true};
                    close();
                } else {
                    const auto& presets = SettingsManager::instance().presets();
                    if (releasedRow - 1 < static_cast<int>(presets.size())) {
                        activePresetId_ = presets[static_cast<size_t>(releasedRow - 1)].id;
                        pendingAction_ = PendingAction{ActionType::SelectPreset, activePresetId_, "", true};
                        close();
                    }
                }
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
            }
        }
        return true;
    }

    if (action != 1) return true; // Only handle Press below

    // Click outside dialog closes modal
    if (!hitRect(mouseX, mouseY, dialogX_, dialogY_, dialogW_, dialogH_)) {
        close();
        foley.triggerSound(FoleySound::WoodClick, 0.55f);
        return true;
    }

    // Close [X] button
    const float closeBtnSize = 24.0f;
    const float closeBtnX = dialogX_ + dialogW_ - closeBtnSize - 10.0f;
    const float closeBtnY = dialogY_ + (kHeaderH - closeBtnSize) * 0.5f;
    if (hitRect(mouseX, mouseY, closeBtnX, closeBtnY, closeBtnSize, closeBtnSize)) {
        close();
        foley.triggerSound(FoleySound::WoodClick, 0.65f);
        return true;
    }

    // Keypad toggle button (visible while creating or renaming)
    const bool isEditingText = creatingNew_ || !renamingPresetId_.empty();
    if (isEditingText && keypadToggleW_ > 0.5f &&
        hitRect(mouseX, mouseY, keypadToggleX_, keypadToggleY_, keypadToggleW_, keypadToggleH_)) {
        keypadVisible_ = !keypadVisible_;
        keypadUserToggled_ = true;
        foley.triggerSound(FoleySound::WoodClick, 0.7f);
        return true;
    }

    // In-engine QWERTY keypad clicks
    if (isEditingText && keypadVisible_ && keypadW_ > 0.5f &&
        hitRect(mouseX, mouseY, keypadX_, keypadY_, keypadW_, keypadH_)) {
        const auto ev = keypad_.handleMouseButton(button, action, mouseX, mouseY, foley);
        if (ev.type == OnscreenKeypad::EventType::Char) {
            handleChar(static_cast<unsigned int>(static_cast<unsigned char>(ev.ch)));
        } else if (ev.type == OnscreenKeypad::EventType::Backspace) {
            if (creatingNew_) {
                textEdit_.backspace(createName_, false);
                keypad_.syncAutoShift(createName_);
                caretTime_ = 0.0f;
            } else if (!renamingPresetId_.empty()) {
                textEdit_.backspace(renameText_, false);
                keypad_.syncAutoShift(renameText_);
                caretTime_ = 0.0f;
            }
        } else if (ev.type == OnscreenKeypad::EventType::Clear) {
            if (creatingNew_) {
                createName_.clear();
                textEdit_.moveToEnd(createName_);
                keypad_.syncAutoShift(createName_);
                caretTime_ = 0.0f;
            } else if (!renamingPresetId_.empty()) {
                renameText_.clear();
                textEdit_.moveToEnd(renameText_);
                keypad_.syncAutoShift(renameText_);
                caretTime_ = 0.0f;
            }
        } else if (ev.type == OnscreenKeypad::EventType::Submit) {
            if (creatingNew_) {
                commitCreate(foley);
            } else if (!renamingPresetId_.empty()) {
                commitRename(foley);
            }
        }
        return true;
    }

    // Inline create bar buttons
    if (creatingNew_) {
        if (hitRect(mouseX, mouseY, createSaveX_, createSaveY_, createSaveW_, createSaveH_)) {
            commitCreate(foley);
            return true;
        }
        if (hitRect(mouseX, mouseY, createCancelX_, createCancelY_, createCancelW_, createCancelH_)) {
            creatingNew_ = false;
            createName_.clear();
            foley.triggerSound(FoleySound::WoodClick, 0.6f);
            return true;
        }
        if (hitRect(mouseX, mouseY, listX_, createBarY_, listW_, kCreateBarH)) {
            if (createName_.empty()) {
                keypadVisible_ = !keypadVisible_;
                keypadUserToggled_ = true;
                foley.triggerSound(FoleySound::WoodClick, 0.6f);
            } else {
                textEdit_.handleMouseDown(createName_, mouseX, false);
                caretTime_ = 0.0f;
            }
            return true; // Focus stays in create text box
        }
    }

    // Footer buttons
    if (hitRect(mouseX, mouseY, manageBtnX_, manageBtnY_, manageBtnW_, manageBtnH_)) {
        manageMode_ = !manageMode_;
        renamingPresetId_.clear();
        confirmDeleteId_.clear();
        foley.triggerSound(FoleySound::WoodClick, 0.7f);
        return true;
    }
    if (hitRect(mouseX, mouseY, newBtnX_, newBtnY_, newBtnW_, newBtnH_)) {
        creatingNew_ = !creatingNew_;
        renamingPresetId_.clear();
        confirmDeleteId_.clear();
        if (creatingNew_) {
            createName_ = defaultNewName_;
            if (createName_.size() > kMaxNameLen) createName_.resize(kMaxNameLen);
            textEdit_.moveToEnd(createName_);
            keypad_.syncAutoShift(createName_);
            keypadUserToggled_ = false;
            caretTime_ = 0.0f;
        }
        foley.triggerSound(FoleySound::WoodClick, 0.7f);
        return true;
    }
    if (hitRect(mouseX, mouseY, doneBtnX_, doneBtnY_, doneBtnW_, doneBtnH_)) {
        close();
        foley.triggerSound(FoleySound::WoodClick, 0.65f);
        return true;
    }

    // Scrollbar drag
    if (scroller_.maxOffset() > 1.0f &&
        mouseX >= listX_ + listW_ - 16.0f && mouseX <= listX_ + listW_ &&
        mouseY >= sbTrackY_ && mouseY <= sbTrackY_ + sbTrackH_) {
        draggingScrollbar_ = true;
        const float denom = std::max(1.0f, sbTrackH_ - sbThumbH_);
        const float frac = std::clamp((mouseY - sbTrackY_ - sbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
        scroller_.setOffsetImmediate(frac * scroller_.maxOffset());
        return true;
    }

    // List area interaction
    if (hitRect(mouseX, mouseY, listX_, listY_, listW_, listH_)) {
        const int row = hitTestRow(mouseX, mouseY);
        if (manageMode_ && row > 0) {
            const auto& presets = SettingsManager::instance().presets();
            const int pIdx = row - 1;
            if (pIdx >= 0 && pIdx < static_cast<int>(presets.size())) {
                const std::string pId = presets[static_cast<size_t>(pIdx)].id;
                const std::string pName = presets[static_cast<size_t>(pIdx)].name;
                const bool isBuiltin = presets[static_cast<size_t>(pIdx)].isBuiltin;
                const bool isRenamingThis = (!renamingPresetId_.empty() && renamingPresetId_ == pId);
                const bool isConfirmDel = (!confirmDeleteId_.empty() && confirmDeleteId_ == pId);

                const bool hasScrollbar = (scroller_.maxOffset() > 1.0f);
                const float itemX = listX_ + 8.0f;
                const float itemW = listW_ - 16.0f - (hasScrollbar ? 12.0f : 0.0f);
                const float rowY = listY_ + kListPadTop + static_cast<float>(row) * (kRowH + kRowGap) - scroller_.offset();
                const RowButtons rb = computeRowButtons(itemX, itemW, rowY, isBuiltin, isRenamingThis, isConfirmDel);

                if (isRenamingThis) {
                    if (hitRect(mouseX, mouseY, rb.okX, rb.y, rb.okW, rb.h)) {
                        commitRename(foley);
                        return true;
                    }
                    if (hitRect(mouseX, mouseY, rb.cancelX, rb.y, rb.cancelW, rb.h)) {
                        renamingPresetId_.clear();
                        renameText_.clear();
                        foley.triggerSound(FoleySound::WoodClick, 0.6f);
                        return true;
                    }
                    if (renameText_.empty()) {
                        keypadVisible_ = !keypadVisible_;
                        keypadUserToggled_ = true;
                        foley.triggerSound(FoleySound::WoodClick, 0.6f);
                    } else {
                        textEdit_.handleMouseDown(renameText_, mouseX, false);
                        caretTime_ = 0.0f;
                    }
                    return true;
                }

                // Clicking any button other than the armed delete button disarms delete confirm
                if (!hitRect(mouseX, mouseY, rb.delX, rb.y, rb.delW, rb.h)) {
                    confirmDeleteId_.clear();
                }

                if (hitRect(mouseX, mouseY, rb.upX, rb.y, rb.upW, rb.h)) {
                    if (SettingsManager::instance().movePreset(pId, -1)) {
                        SettingsManager::instance().save();
                        foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    }
                    return true;
                }
                if (hitRect(mouseX, mouseY, rb.downX, rb.y, rb.downW, rb.h)) {
                    if (SettingsManager::instance().movePreset(pId, 1)) {
                        SettingsManager::instance().save();
                        foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    }
                    return true;
                }
                if (!isBuiltin && hitRect(mouseX, mouseY, rb.renX, rb.y, rb.renW, rb.h)) {
                    creatingNew_ = false;
                    renamingPresetId_ = pId;
                    renameText_ = pName;
                    textEdit_.moveToEnd(renameText_);
                    keypad_.syncAutoShift(renameText_);
                    keypadUserToggled_ = false;
                    caretTime_ = 0.0f;
                    foley.triggerSound(FoleySound::WoodClick, 0.7f);
                    return true;
                }
                if (!isBuiltin && hitRect(mouseX, mouseY, rb.delX, rb.y, rb.delW, rb.h)) {
                    if (isConfirmDel) {
                        const bool wasActive = (pId == activePresetId_);
                        if (SettingsManager::instance().deleteUserPreset(pId)) {
                            SettingsManager::instance().save();
                            if (wasActive) {
                                activePresetId_.clear();
                                pendingAction_ = PendingAction{ActionType::DeletedActive, pId, "", false};
                            }
                            foley.triggerSound(FoleySound::Sweep, 0.7f);
                        }
                        confirmDeleteId_.clear();
                    } else {
                        confirmDeleteId_ = pId;
                        foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    }
                    return true;
                }

                // Clicking the row label in manage mode applies it live without closing
                activePresetId_ = pId;
                pendingAction_ = PendingAction{ActionType::SelectPreset, pId, "", false};
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }
        } else if (manageMode_ && row == 0) {
            confirmDeleteId_.clear();
            activePresetId_.clear();
            pendingAction_ = PendingAction{ActionType::SelectPreset, "", "", false};
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
            return true;
        }

        confirmDeleteId_.clear();
        pressedRow_ = row;
        pressMouseX_ = mouseX;
        pressMouseY_ = mouseY;
        if (scroller_.maxOffset() > 1.0f) {
            scroller_.beginDrag(mouseX, mouseY);
        }
        return true;
    }

    confirmDeleteId_.clear();
    return true;
}

bool PresetManagerDialog::handleMouseMove(float mouseX, float mouseY) {
    if (!isOpen_) return false;
    keypad_.handleMouseMove(mouseX, mouseY);
    if (creatingNew_) {
        if (textEdit_.handleMouseMove(createName_, mouseX)) {
            caretTime_ = 0.0f;
            return true;
        }
    } else if (!renamingPresetId_.empty()) {
        if (textEdit_.handleMouseMove(renameText_, mouseX)) {
            caretTime_ = 0.0f;
            return true;
        }
    }
    if (draggingScrollbar_ && scroller_.maxOffset() > 1.0f) {
        const float denom = std::max(1.0f, sbTrackH_ - sbThumbH_);
        const float frac = std::clamp((mouseY - sbTrackY_ - sbThumbH_ * 0.5f) / denom, 0.0f, 1.0f);
        scroller_.setOffsetImmediate(frac * scroller_.maxOffset());
        return true;
    }
    if (scroller_.isPointerDown()) {
        scroller_.moveDrag(mouseX, mouseY, /*allowAxisLock=*/false);
    }
    return true;
}

bool PresetManagerDialog::handleScroll(float yoffset) {
    if (!isOpen_) return false;
    scroller_.handleWheel(yoffset, 38.0f);
    return true;
}

bool PresetManagerDialog::handleKey(int key, int action, int mods, AudioFoleyEngine& foley) {
    if (!isOpen_) return false;
    if (action != 1 && action != 2) return true; // Press or repeat

    const bool editingText = creatingNew_ || !renamingPresetId_.empty();
    if (editingText) {
        if (key == 256) { // Escape cancels text edit
            creatingNew_ = false;
            createName_.clear();
            renamingPresetId_.clear();
            renameText_.clear();
            foley.triggerSound(FoleySound::WoodClick, 0.55f);
            return true;
        }
        if (key == 257 || key == 335) { // Enter commits
            if (creatingNew_) commitCreate(foley);
            else commitRename(foley);
            return true;
        }
        std::string& target = creatingNew_ ? createName_ : renameText_;
        const auto editRes = textEdit_.handleEditKey(target, key, mods, kMaxNameLen);
        if (editRes.handled) {
            if (editRes.textChanged) {
                keypad_.syncAutoShift(target);
            }
            if (editRes.cursorMoved || editRes.textChanged) {
                caretTime_ = 0.0f;
            }
        }
        return true;
    }

    if (key == 256) { // Escape closes dialog
        close();
        foley.triggerSound(FoleySound::WoodClick, 0.55f);
        return true;
    }

    return true;
}

bool PresetManagerDialog::handleChar(unsigned int codepoint) {
    if (!isOpen_) return false;
    const bool editingText = creatingNew_ || !renamingPresetId_.empty();
    if (!editingText) return true;

    if (codepoint >= 32 && codepoint <= 126) {
        std::string& target = creatingNew_ ? createName_ : renameText_;
        if (textEdit_.insertChar(target, static_cast<char>(codepoint), kMaxNameLen)) {
            keypad_.syncAutoShift(target);
            caretTime_ = 0.0f;
        }
    }
    return true;
}

} // namespace solengine
