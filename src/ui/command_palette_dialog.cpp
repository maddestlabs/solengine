#include "solengine/ui/command_palette_dialog.hpp"
#include "solengine/i18n.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/setting_registry.hpp"
#include "solengine/settings_manager.hpp"
#include "solengine/table_renderer.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

constexpr float kRowHeight = 44.0f;
constexpr float kRowPad = 5.0f;
constexpr float kChipHeight = 22.0f;
constexpr float kChipPad = 10.0f;

void getCategoryTint(CommandCategory cat, float& r, float& g, float& b) noexcept {
    switch (cat) {
        case CommandCategory::Play:       r = 0.36f; g = 0.86f; b = 0.56f; break;
        case CommandCategory::Game:       r = 0.94f; g = 0.72f; b = 0.28f; break;
        case CommandCategory::Appearance: r = 0.45f; g = 0.78f; b = 0.96f; break;
        case CommandCategory::Settings:   r = 0.96f; g = 0.52f; b = 0.26f; break;
        case CommandCategory::View:       r = 0.76f; g = 0.62f; b = 0.96f; break;
        case CommandCategory::All:
        default:                          r = 0.86f; g = 0.82f; b = 0.72f; break;
    }
}

std::string truncateText(const std::string& s, size_t maxChars) {
    if (s.size() <= maxChars) return s;
    if (maxChars <= 3) return s.substr(0, maxChars);
    return s.substr(0, maxChars - 3) + "...";
}

std::string toLowerAscii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

std::string formatCompactNum(double v, int decimals = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimals) << v;
    std::string s = oss.str();
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    return s;
}

const SettingDescriptor* resolveSettingForCommandId(const std::string& cmdId) {
    if (cmdId.rfind("setting.", 0) == 0) {
        return SettingRegistry::instance().find(cmdId.substr(8));
    }
    if (cmdId == "settings.stat_cards") {
        return SettingRegistry::instance().find("display.stat_card_mode");
    }
    return nullptr;
}

bool opensSubPicker(const SettingDescriptor* desc) noexcept {
    if (!desc) return false;
    return desc->type != SettingType::Bool;
}

} // namespace

void CommandPaletteDialog::open() {
    if (onBeforeOpen) {
        onBeforeOpen();
    }
    isOpen_ = true;
    draggingScrollbar_ = false;
    draggingSlider_ = false;
    subMode_ = SubMode::Root;
    activeSetting_ = nullptr;
    allSubItems_.clear();
    filteredSubItems_.clear();
    searchQuery_.clear();
    textEdit_.moveToEnd(searchQuery_);
    savedRootQuery_.clear();
    savedRootHighlight_ = 0;
    selectedCategory_ = CommandCategory::All;
    highlightedIndex_ = 0;
    scroller_.reset(0.0f);
    cursorBlinkTimer_ = 0.0f;
    keypadVisible_ = false;
    keypadUserToggled_ = false;
    keypad_.clearHitRects();
    refreshFilter();
}

void CommandPaletteDialog::close() noexcept {
    isOpen_ = false;
    draggingScrollbar_ = false;
    draggingSlider_ = false;
    subMode_ = SubMode::Root;
    activeSetting_ = nullptr;
    scroller_.cancelDrag();
    textEdit_.handleMouseUp();
    keypad_.clearHitRects();
}

void CommandPaletteDialog::toggle() {
    if (isOpen_) {
        close();
    } else {
        open();
    }
}

void CommandPaletteDialog::update(float dt) noexcept {
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);
    if (isOpen_) {
        openAnim_ = std::min(1.0f, openAnim_ + clampedDt / 0.14f);
    } else {
        openAnim_ = std::max(0.0f, openAnim_ - clampedDt / 0.10f);
        return;
    }
    scroller_.update(clampedDt);
    if (keypadVisible_) {
        const auto rep = keypad_.updateRepeat(clampedDt);
        if (rep.type == OnscreenKeypad::EventType::Char) {
            handleChar(static_cast<unsigned int>(static_cast<unsigned char>(rep.ch)));
        } else if (rep.type == OnscreenKeypad::EventType::Backspace) {
            if (textEdit_.backspace(searchQuery_, false)) {
                scroller_.reset(0.0f);
                highlightedIndex_ = 0;
                cursorBlinkTimer_ = 0.0f;
                refreshFilter();
            }
        }
    }
}

void CommandPaletteDialog::setSearchQuery(const std::string& text) {
    searchQuery_ = text;
    textEdit_.moveToEnd(searchQuery_);
    scroller_.reset(0.0f);
    highlightedIndex_ = 0;
    cursorBlinkTimer_ = 0.0f;
    refreshFilter();
}

void CommandPaletteDialog::refreshFilter() {
    if (subMode_ != SubMode::Root) {
        refreshSubFilter();
        return;
    }
    if (!registry_) {
        filteredMatches_.clear();
        highlightedIndex_ = 0;
        return;
    }
    filteredMatches_ = registry_->search(searchQuery_, selectedCategory_);
    if (filteredMatches_.empty()) {
        highlightedIndex_ = 0;
    } else {
        highlightedIndex_ = std::clamp(highlightedIndex_, 0, static_cast<int>(filteredMatches_.size()) - 1);
    }
}

void CommandPaletteDialog::enterSettingSubMode(const SettingDescriptor& desc, AudioFoleyEngine& foley) {
    savedRootQuery_ = searchQuery_;
    savedRootHighlight_ = highlightedIndex_;
    activeSetting_ = &desc;
    searchQuery_.clear();
    textEdit_.moveToEnd(searchQuery_);
    draggingScrollbar_ = false;
    draggingSlider_ = false;
    cursorBlinkTimer_ = 0.0f;

    if (desc.type == SettingType::Float || desc.type == SettingType::Int) {
        subMode_ = SubMode::NumericEditor;
    } else {
        subMode_ = SubMode::OptionPicker;
    }

    rebuildSubItems();
    refreshSubFilter();

    // Auto-highlight currently active item if present
    highlightedIndex_ = 0;
    for (size_t i = 0; i < filteredSubItems_.size(); ++i) {
        if (filteredSubItems_[i].isActive) {
            highlightedIndex_ = static_cast<int>(i);
            break;
        }
    }
    scroller_.reset(0.0f);
    ensureVisible(highlightedIndex_);
    foley.triggerSound(FoleySound::WoodClick, 0.7f);
}

void CommandPaletteDialog::exitSubMode(AudioFoleyEngine& foley) {
    subMode_ = SubMode::Root;
    activeSetting_ = nullptr;
    draggingSlider_ = false;
    allSubItems_.clear();
    filteredSubItems_.clear();
    searchQuery_ = savedRootQuery_;
    textEdit_.moveToEnd(searchQuery_);
    if (onBeforeOpen) {
        onBeforeOpen();
    }
    refreshFilter();
    if (!filteredMatches_.empty()) {
        highlightedIndex_ = std::clamp(savedRootHighlight_, 0, static_cast<int>(filteredMatches_.size()) - 1);
    } else {
        highlightedIndex_ = 0;
    }
    scroller_.reset(0.0f);
    ensureVisible(highlightedIndex_);
    foley.triggerSound(FoleySound::WoodClick, 0.55f);
}

void CommandPaletteDialog::rebuildSubItems() {
    allSubItems_.clear();
    if (!activeSetting_) return;

    const auto& reg = SettingRegistry::instance();
    const auto& s = SettingsManager::instance().settings();
    const auto curOpt = reg.get(activeSetting_->key, s);

    if (subMode_ == SubMode::OptionPicker) {
        const auto opts = reg.resolveOptions(*activeSetting_, s);
        const std::string curStr = curOpt ? curOpt->asString() : "";
        const int64_t curInt = curOpt ? curOpt->asInt() : 0;

        for (const auto& o : opts) {
            SubOptionItem item;
            item.id = o.id;
            item.label = o.label.empty() ? o.id : o.label;
            item.subtitle = o.id;
            if (activeSetting_->type == SettingType::Enum) {
                item.isActive = (o.value == static_cast<int>(curInt));
            } else {
                item.isActive = (o.id == curStr);
            }
            allSubItems_.push_back(std::move(item));
        }
    } else if (subMode_ == SubMode::NumericEditor) {
        const double minV = activeSetting_->minVal;
        const double maxV = activeSetting_->maxVal;
        const double curV = curOpt ? curOpt->asDouble() : minV;

        auto addPreset = [&](double val, const char* hint = "") {
            val = std::clamp(val, minV, maxV);
            SubOptionItem item;
            if (activeSetting_->type == SettingType::Int) {
                const int64_t iv = static_cast<int64_t>(std::llround(val));
                item.id = std::to_string(iv);
                item.label = item.id + (activeSetting_->unit ? activeSetting_->unit : "");
                item.isActive = (curOpt && curOpt->asInt() == iv);
            } else if (activeSetting_->isPercent) {
                const int pct = static_cast<int>(std::lround(val * 100.0));
                item.id = std::to_string(pct) + "%";
                item.label = item.id;
                item.isActive = (std::abs(curV - val) < 0.015);
            } else {
                item.id = formatCompactNum(val, 2);
                item.label = item.id + (activeSetting_->unit ? activeSetting_->unit : "");
                item.isActive = (std::abs(curV - val) < std::max(0.01, (maxV - minV) * 0.015));
            }
            item.subtitle = (hint && *hint) ? hint : ("Set " + std::string(activeSetting_->title) + " to " + item.label);
            // Avoid duplicates
            for (const auto& existing : allSubItems_) {
                if (existing.id == item.id) return;
            }
            allSubItems_.push_back(std::move(item));
        };

        if (activeSetting_->type == SettingType::Int && (maxV - minV) <= 12.0) {
            for (int v = static_cast<int>(minV); v <= static_cast<int>(maxV); ++v) {
                addPreset(static_cast<double>(v));
            }
        } else if (activeSetting_->type == SettingType::Int) {
            addPreset(minV, "Minimum");
            addPreset(15, "Default");
            addPreset(42);
            addPreset(100);
            addPreset(2026);
        } else {
            // 5 clean evenly-spaced presets across [minV, maxV]
            for (int i = 0; i <= 4; ++i) {
                const double frac = static_cast<double>(i) * 0.25;
                double v = minV + (maxV - minV) * frac;
                if (activeSetting_->isPercent) {
                    v = std::round(v * 20.0) / 20.0; // snap to nearest 5%
                }
                const char* hint = (i == 0) ? "Minimum" : (i == 4 ? "Maximum" : "");
                addPreset(v, hint);
            }
        }
    }

    // Always append "Reset to Default"
    SubOptionItem resetItem;
    resetItem.id = "default";
    resetItem.label = "Reset to Default";
    resetItem.subtitle = "Restore factory default for " + std::string(activeSetting_->title);
    resetItem.isReset = true;
    allSubItems_.push_back(std::move(resetItem));
}

void CommandPaletteDialog::refreshSubFilter() {
    filteredSubItems_.clear();
    const std::string qLow = toLowerAscii(searchQuery_);
    for (const auto& item : allSubItems_) {
        if (qLow.empty()) {
            filteredSubItems_.push_back(item);
            continue;
        }
        const std::string lbl = toLowerAscii(item.label);
        const std::string idL = toLowerAscii(item.id);
        const std::string sub = toLowerAscii(item.subtitle);
        if (lbl.find(qLow) != std::string::npos ||
            idL.find(qLow) != std::string::npos ||
            sub.find(qLow) != std::string::npos) {
            filteredSubItems_.push_back(item);
        }
    }
    if (filteredSubItems_.empty()) {
        highlightedIndex_ = 0;
    } else {
        highlightedIndex_ = std::clamp(highlightedIndex_, 0, static_cast<int>(filteredSubItems_.size()) - 1);
    }
}

void CommandPaletteDialog::nudgeNumericSetting(int direction, bool fine, AudioFoleyEngine& foley) {
    if (!activeSetting_ || subMode_ != SubMode::NumericEditor) return;
    const auto& reg = SettingRegistry::instance();
    const auto curOpt = reg.get(activeSetting_->key);
    if (!curOpt) return;

    const double dir = (direction < 0) ? -1.0 : 1.0;
    if (activeSetting_->type == SettingType::Int) {
        const int64_t step = fine ? 1 : std::max<int64_t>(1, static_cast<int64_t>(std::llround(activeSetting_->step)));
        const int64_t next = std::clamp<int64_t>(
            curOpt->asInt() + static_cast<int64_t>(dir) * step,
            static_cast<int64_t>(activeSetting_->minVal),
            static_cast<int64_t>(activeSetting_->maxVal)
        );
        reg.applySetting(activeSetting_->key, SettingValue(next), true);
    } else {
        double step = (activeSetting_->step > 1e-6) ? activeSetting_->step : (activeSetting_->maxVal - activeSetting_->minVal) * 0.1;
        if (fine) {
            step = activeSetting_->isPercent ? 0.01 : std::max(0.01, step * 0.2);
        } else if (activeSetting_->isPercent) {
            step = 0.05; // crisp 5% keyboard nudges
        }
        const double next = std::clamp(curOpt->asDouble() + dir * step, activeSetting_->minVal, activeSetting_->maxVal);
        reg.applySetting(activeSetting_->key, SettingValue(next), true);
    }
    rebuildSubItems();
    refreshSubFilter();
    foley.triggerSound(FoleySound::WoodClick, 0.45f);
}

void CommandPaletteDialog::applySliderAtX(float mouseX, bool save) {
    if (!activeSetting_ || subMode_ != SubMode::NumericEditor || sliderTrackW_ < 4.0f) return;
    const float frac = std::clamp((mouseX - sliderTrackX_) / sliderTrackW_, 0.0f, 1.0f);
    double val = activeSetting_->minVal + static_cast<double>(frac) * (activeSetting_->maxVal - activeSetting_->minVal);
    if (activeSetting_->type == SettingType::Int) {
        const int64_t iv = std::clamp<int64_t>(
            static_cast<int64_t>(std::llround(val)),
            static_cast<int64_t>(activeSetting_->minVal),
            static_cast<int64_t>(activeSetting_->maxVal)
        );
        SettingRegistry::instance().applySetting(activeSetting_->key, SettingValue(iv), save);
    } else {
        if (activeSetting_->isPercent) {
            val = std::round(val * 100.0) / 100.0;
        }
        val = std::clamp(val, activeSetting_->minVal, activeSetting_->maxVal);
        SettingRegistry::instance().applySetting(activeSetting_->key, SettingValue(val), save);
    }
    rebuildSubItems();
    refreshSubFilter();
}

void CommandPaletteDialog::ensureVisible(int index) {
    const int count = (subMode_ == SubMode::Root)
        ? static_cast<int>(filteredMatches_.size())
        : static_cast<int>(filteredSubItems_.size());
    if (index < 0 || index >= count) return;
    const float itemTop = static_cast<float>(index) * (kRowHeight + kRowPad);
    const float itemBottom = itemTop + kRowHeight;
    const float visibleH = std::max(10.0f, listAreaH_ - kRowPad * 2.0f);
    scroller_.ensureRangeVisible(itemTop, itemBottom, visibleH, true);
}

bool CommandPaletteDialog::executeHighlighted(bool keepOpen, AudioFoleyEngine& foley) {
    if (subMode_ != SubMode::Root && activeSetting_) {
        const auto& reg = SettingRegistry::instance();

        // In NumericEditor, if user typed a custom value in the input box, apply it directly!
        if (subMode_ == SubMode::NumericEditor && !searchQuery_.empty()) {
            if (reg.applySettingFromString(activeSetting_->key, searchQuery_, true)) {
                foley.triggerSound(FoleySound::WoodClick, 0.8f);
                searchQuery_.clear();
                textEdit_.moveToEnd(searchQuery_);
                rebuildSubItems();
                refreshSubFilter();
                if (!keepOpen) {
                    close();
                }
                return true;
            }
        }

        if (filteredSubItems_.empty()) return false;
        if (highlightedIndex_ < 0 || highlightedIndex_ >= static_cast<int>(filteredSubItems_.size())) {
            return false;
        }
        const SubOptionItem item = filteredSubItems_[static_cast<size_t>(highlightedIndex_)];
        foley.triggerSound(FoleySound::WoodClick, 0.8f);

        if (item.isReset) {
            reg.resetAndApply(activeSetting_->key, true);
        } else {
            reg.applySettingFromString(activeSetting_->key, item.id, true);
        }

        if (keepOpen) {
            rebuildSubItems();
            refreshSubFilter();
        } else {
            close();
        }
        return true;
    }

    if (!registry_ || filteredMatches_.empty()) return false;
    if (highlightedIndex_ < 0 || highlightedIndex_ >= static_cast<int>(filteredMatches_.size())) {
        return false;
    }

    const CommandMatch match = filteredMatches_[static_cast<size_t>(highlightedIndex_)];
    if (!match.command) return false;
    const std::string cmdId = match.command->id;
    const std::string arg = match.extractedArg;

    // Two-step drill-down for non-bool settings when no inline argument was typed
    if (arg.empty()) {
        if (const SettingDescriptor* desc = resolveSettingForCommandId(cmdId)) {
            if (opensSubPicker(desc)) {
                enterSettingSubMode(*desc, foley);
                return true;
            }
        }
    }

    if (!keepOpen) {
        close();
    }

    foley.triggerSound(FoleySound::WoodClick, 0.8f);
    registry_->executeById(cmdId, arg);

    if (keepOpen && isOpen_) {
        if (onBeforeOpen) {
            onBeforeOpen();
        }
        refreshFilter();
    }
    return true;
}

void CommandPaletteDialog::cycleCategory(int delta, AudioFoleyEngine& foley) {
    if (subMode_ != SubMode::Root) return;
    const int count = static_cast<int>(CommandCategory::Count);
    int next = (static_cast<int>(selectedCategory_) + delta) % count;
    if (next < 0) next += count;
    selectedCategory_ = static_cast<CommandCategory>(next);
    scroller_.reset(0.0f);
    highlightedIndex_ = 0;
    refreshFilter();
    foley.triggerSound(FoleySound::WoodClick, 0.55f);
}

void CommandPaletteDialog::render(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float mouseX,
    float mouseY,
    const ThemePalette& pal
) {
    if (!isOpen_ && openAnim_ <= 0.001f) return;
    if (!isOpen_) {
        mouseX = -1000.0f;
        mouseY = -1000.0f;
    }

    cursorBlinkTimer_ += 0.016f;

    const float animT = std::clamp(openAnim_, 0.0f, 1.0f);
    const float animInv = 1.0f - animT;
    const float animEase = 1.0f - animInv * animInv * animInv;

    // 1. Soft translucent backdrop scrim so the board remains readable while previewing settings
    r.drawRect(0.0f, 0.0f, screenW, screenH, 0.0f, 0.0f, 0.0f, 0.22f * animEase);

    eatsbits::ui::BatchRenderer2D::UiAnimScope uiAnim(
        r, 0.0f, -(1.0f - animEase) * 12.0f, 0.96f + 0.04f * animEase,
        screenW * 0.5f, screenH * 0.35f, animEase
    );

    // 2. Responsive Spotlight / M-x chassis
    isMobileLayout_ = (screenW < 640.0f) || (screenW < screenH);
    const bool isMobile = isMobileLayout_;
    if (!keypadUserToggled_) {
        keypadVisible_ = isMobile;
    }
    if (isMobile) {
        dialogX_ = 8.0f;
        dialogY_ = 12.0f;
        dialogW_ = std::max(280.0f, screenW - 16.0f);
        dialogH_ = std::min(screenH - 24.0f, 560.0f);
    } else {
        dialogW_ = std::clamp(screenW * 0.50f, 480.0f, 650.0f);
        dialogH_ = std::clamp(screenH * (keypadVisible_ ? 0.68f : 0.58f), keypadVisible_ ? 430.0f : 340.0f, keypadVisible_ ? 580.0f : 480.0f);
        dialogX_ = (screenW - dialogW_) * 0.5f;
        dialogY_ = std::max(20.0f, (screenH - dialogH_) * 0.22f);
    }

    eatsbits::ui::LightSource2D light{screenW * 0.5f, -200.0f, 1.0f};
    r.drawRectDropShadow(dialogX_, dialogY_, dialogW_, dialogH_, 10.0f, 20.0f, light, 0.55f);
    r.drawRoundedRectGradient(
        dialogX_, dialogY_, dialogW_, dialogH_, 10.0f,
        pal.woodR0 + 0.06f, pal.woodG0 + 0.05f, pal.woodB0 + 0.04f,
        pal.woodR1 + 0.02f, pal.woodG1 + 0.02f, pal.woodB1 + 0.02f,
        0.86f, 6
    );
    r.drawRoundedRectOutline(dialogX_, dialogY_, dialogW_, dialogH_, 10.0f,
                             pal.trimR, pal.trimG, pal.trimB, 0.90f, 1.8f, 6);

    // 3. Header bar
    float curY = dialogY_ + 13.0f;
    backBtnW_ = 0.0f;
    backBtnH_ = 0.0f;

    if (subMode_ != SubMode::Root && activeSetting_) {
        // [< BACK] button
        backBtnX_ = dialogX_ + 16.0f;
        backBtnY_ = dialogY_ + 11.0f;
        backBtnW_ = 58.0f;
        backBtnH_ = 22.0f;
        const bool backHov = (mouseX >= backBtnX_ && mouseX <= backBtnX_ + backBtnW_ &&
                              mouseY >= backBtnY_ && mouseY <= backBtnY_ + backBtnH_);
        r.drawRoundedRect(backBtnX_, backBtnY_, backBtnW_, backBtnH_, 4.0f,
                          pal.woodR0 + (backHov ? 0.12f : 0.04f),
                          pal.woodG0 + (backHov ? 0.10f : 0.03f),
                          pal.woodB0 + (backHov ? 0.08f : 0.02f), 0.95f, 3);
        r.drawRoundedRectOutline(backBtnX_, backBtnY_, backBtnW_, backBtnH_, 4.0f,
                                 backHov ? pal.accentR : pal.trimR,
                                 backHov ? pal.accentG : pal.trimG,
                                 backHov ? pal.accentB : pal.trimB,
                                 backHov ? 0.95f : 0.55f, 1.0f, 3);
        eatsbits::ui::glyph::drawVectorText(
            r, "< BACK", backBtnX_ + 8.0f, backBtnY_ + 6.0f, 9.2f,
            backHov ? pal.accentR : 0.92f,
            backHov ? pal.accentG : 0.88f,
            backHov ? pal.accentB : 0.80f, 1.0f
        );

        const std::string titleStr = truncateText(activeSetting_->title, 34);
        eatsbits::ui::glyph::drawVectorText(
            r, titleStr.c_str(), backBtnX_ + backBtnW_ + 12.0f, curY + 0.5f, 12.5f,
            pal.accentR, pal.accentG, pal.accentB, 1.0f
        );

        // Current value pill in header
        const std::string curVal = SettingRegistry::instance().getDisplayValue(activeSetting_->key);
        if (!curVal.empty()) {
            const float titleW = eatsbits::ui::glyph::getVectorTextWidth(12.5f, titleStr.c_str());
            const float pillX = backBtnX_ + backBtnW_ + 22.0f + titleW;
            const float maxPillRight = dialogX_ + dialogW_ - 48.0f;
            const std::string valDisp = truncateText(curVal, 18);
            const float pillW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, valDisp.c_str()) + 12.0f;
            if (pillX + pillW <= maxPillRight) {
                r.drawRoundedRect(pillX, dialogY_ + 11.5f, pillW, 20.0f, 10.0f,
                                  0.26f, 0.16f, 0.10f, 0.95f, 3);
                r.drawRoundedRectOutline(pillX, dialogY_ + 11.5f, pillW, 20.0f, 10.0f,
                                         pal.accentR, pal.accentG, pal.accentB, 0.85f, 1.0f, 3);
                eatsbits::ui::glyph::drawVectorText(
                    r, valDisp.c_str(), pillX + 6.0f, dialogY_ + 17.0f, 9.0f,
                    1.0f, 0.92f, 0.80f, 1.0f
                );
            }
        }
    } else {
        const std::string palTitle(tr("palette.title", "COMMAND PALETTE"));
        eatsbits::ui::glyph::drawVectorText(
            r, palTitle, dialogX_ + 18.0f, curY, 13.5f,
            pal.accentR, pal.accentG, pal.accentB, 1.0f
        );

        std::string countLabel = (filteredMatches_.size() == 1)
            ? trf("palette.count_one", "{0} command", {std::to_string(filteredMatches_.size())})
            : trf("palette.count_many", "{0} commands", {std::to_string(filteredMatches_.size())});
        const float titleW = eatsbits::ui::glyph::getVectorTextWidth(13.5f, palTitle);
        eatsbits::ui::glyph::drawVectorText(
            r, countLabel.c_str(), dialogX_ + 28.0f + titleW, curY + 2.5f, 9.5f,
            0.72f, 0.70f, 0.65f, 0.90f
        );
    }

    // Close [X] button
    const float closeBtnSize = 24.0f;
    const float closeBtnX = dialogX_ + dialogW_ - closeBtnSize - 14.0f;
    const float closeBtnY = dialogY_ + 11.0f;
    const bool closeHov = (mouseX >= closeBtnX && mouseX <= closeBtnX + closeBtnSize &&
                           mouseY >= closeBtnY && mouseY <= closeBtnY + closeBtnSize);
    clockwork_ui::drawClockworkCloseButton(r, closeBtnX, closeBtnY, closeBtnSize, closeHov);

    // 4. Search / Value input bar
    curY += 26.0f;
    searchBoxX_ = dialogX_ + 16.0f;
    searchBoxY_ = curY;
    searchBoxW_ = dialogW_ - 32.0f;
    searchBoxH_ = 34.0f;

    r.drawRoundedRect(searchBoxX_, searchBoxY_, searchBoxW_, searchBoxH_, 5.0f,
                      0.07f, 0.065f, 0.055f, 0.86f, 4);
    r.drawRoundedRectOutline(searchBoxX_, searchBoxY_, searchBoxW_, searchBoxH_, 5.0f,
                             pal.accentR, pal.accentG, pal.accentB, 0.92f, 1.5f, 4);

    eatsbits::ui::glyph::drawVectorText(
        r, subMode_ == SubMode::NumericEditor ? "=" : ">",
        searchBoxX_ + 11.0f, searchBoxY_ + 10.0f, 13.0f,
        pal.accentR, pal.accentG, pal.accentB, 0.95f
    );

    keypadToggleW_ = 28.0f;
    keypadToggleH_ = 22.0f;
    keypadToggleX_ = searchBoxX_ + searchBoxW_ - keypadToggleW_ - 6.0f;
    keypadToggleY_ = searchBoxY_ + (searchBoxH_ - keypadToggleH_) * 0.5f;
    const bool kbHov = (mouseX >= keypadToggleX_ && mouseX <= keypadToggleX_ + keypadToggleW_ &&
                        mouseY >= keypadToggleY_ && mouseY <= keypadToggleY_ + keypadToggleH_);
    OnscreenKeypad::drawToggleButton(
        r, keypadToggleX_, keypadToggleY_, keypadToggleW_, keypadToggleH_,
        keypadVisible_, kbHov, pal, false
    );

    clearBtnW_ = 0.0f;
    clearBtnH_ = 0.0f;
    const float textStartX = searchBoxX_ + 26.0f;
    const bool showCursor = (static_cast<int>(cursorBlinkTimer_ * 2.0f) % 2 == 0);
    if (searchQuery_.empty()) {
        const char* hint = "";
        if (subMode_ == SubMode::OptionPicker) {
            hint = "Filter options... (Enter select, Shift+Enter preview, Esc back)";
        } else if (subMode_ == SubMode::NumericEditor) {
            hint = isMobile
                ? "Type value or drag slider below..."
                : "Type exact value + Enter, use Left/Right arrows, or pick preset...";
        } else {
            hint = isMobile
                ? "Type a move (mjc, m10d), command, or setting..."
                : "Type a move (mjc, m10d), command, setting, or game...";
        }
        eatsbits::ui::glyph::drawVectorText(
            r, hint, textStartX + 4.0f, searchBoxY_ + 11.0f, 10.2f,
            0.55f, 0.52f, 0.48f, 0.88f
        );
        if (showCursor) {
            r.drawRect(textStartX, searchBoxY_ + 8.5f, 1.6f, 17.0f,
                       pal.accentR, pal.accentG, pal.accentB, 0.95f);
        }
    } else {
        clearBtnW_ = 20.0f;
        clearBtnH_ = 20.0f;
        clearBtnX_ = keypadToggleX_ - clearBtnW_ - 6.0f;
        clearBtnY_ = searchBoxY_ + 7.0f;
        const float maxTextRightX = clearBtnX_ - 6.0f;

        textEdit_.renderSelection(
            r, searchQuery_, textStartX, searchBoxY_ + 8.0f, 18.0f, 12.0f,
            pal.accentR, pal.accentG, pal.accentB, maxTextRightX
        );
        eatsbits::ui::glyph::drawVectorText(
            r, searchQuery_.c_str(), textStartX, searchBoxY_ + 10.0f, 12.0f,
            0.98f, 0.94f, 0.86f, 1.0f
        );
        if (showCursor) {
            textEdit_.renderCaret(
                r, searchQuery_, textStartX, searchBoxY_ + 8.5f, 17.0f, 12.0f,
                pal.accentR, pal.accentG, pal.accentB, maxTextRightX
            );
        }

        const bool clearHov = (mouseX >= clearBtnX_ && mouseX <= clearBtnX_ + clearBtnW_ &&
                               mouseY >= clearBtnY_ && mouseY <= clearBtnY_ + clearBtnH_);
        if (clearHov) {
            r.drawRoundedRect(clearBtnX_, clearBtnY_, clearBtnW_, clearBtnH_, 3.0f,
                              0.28f, 0.16f, 0.14f, 0.85f, 3);
        }
        eatsbits::ui::glyph::drawVectorText(
            r, "X", clearBtnX_ + 6.0f, clearBtnY_ + 4.0f, 10.5f,
            0.88f, 0.82f, 0.76f, 1.0f
        );
    }

    // 4b. In-engine QWERTY keypad
    curY += searchBoxH_ + 8.0f;
    keypadW_ = 0.0f;
    keypadH_ = 0.0f;
    if (keypadVisible_) {
        OnscreenKeypad::Config kpCfg{};
        kpCfg.mode = OnscreenKeypad::Mode::FilterAlphaNum;
        kpCfg.compact = !isMobile;
        kpCfg.hasInput = !searchQuery_.empty();
        keypadX_ = searchBoxX_;
        keypadY_ = curY;
        keypadW_ = searchBoxW_;
        keypadH_ = OnscreenKeypad::computeHeight(searchBoxW_, kpCfg);
        keypad_.render(r, keypadX_, keypadY_, keypadW_, keypadH_, mouseX, mouseY, pal, kpCfg);
        curY += keypadH_ + 8.0f;
    } else {
        keypad_.clearHitRects();
    }

    // 5. Category chips (Root) OR Interactive Slider Bar (NumericEditor) OR Subtitle info (OptionPicker)
    chipRowY_ = curY;
    minusBtnW_ = plusBtnW_ = sliderTrackW_ = 0.0f;

    if (subMode_ == SubMode::Root) {
        float chipX = dialogX_ + 16.0f;
        for (int ci = 0; ci < static_cast<int>(CommandCategory::Count); ++ci) {
            const auto cat = static_cast<CommandCategory>(ci);
            const char* label = commandCategoryName(cat);
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.2f, label);
            const float cw = tw + kChipPad * 2.0f;
            if (chipX + cw > dialogX_ + dialogW_ - 16.0f) break;

            const bool isSel = (selectedCategory_ == cat);
            const bool hov = (mouseX >= chipX && mouseX <= chipX + cw &&
                              mouseY >= chipRowY_ && mouseY <= chipRowY_ + kChipHeight);

            float cr = 0.0f, cg = 0.0f, cb = 0.0f;
            getCategoryTint(cat, cr, cg, cb);

            r.drawRoundedRect(
                chipX, chipRowY_, cw, kChipHeight, 11.0f,
                isSel ? (cr * 0.28f + pal.woodR0 * 0.72f) : (pal.woodR0 + (hov ? 0.08f : 0.02f)),
                isSel ? (cg * 0.28f + pal.woodG0 * 0.72f) : (pal.woodG0 + (hov ? 0.06f : 0.02f)),
                isSel ? (cb * 0.28f + pal.woodB0 * 0.72f) : (pal.woodB0 + (hov ? 0.05f : 0.01f)),
                0.94f, 4
            );
            r.drawRoundedRectOutline(
                chipX, chipRowY_, cw, kChipHeight, 11.0f,
                isSel ? cr : pal.trimR,
                isSel ? cg : pal.trimG,
                isSel ? cb : pal.trimB,
                isSel ? 0.98f : 0.42f, isSel ? 1.3f : 1.0f, 4
            );
            eatsbits::ui::glyph::drawVectorText(
                r, label, chipX + kChipPad, chipRowY_ + 6.0f, 9.2f,
                isSel ? cr : 0.86f,
                isSel ? cg : 0.83f,
                isSel ? cb : 0.78f, 1.0f
            );

            chipX += cw + 6.0f;
        }
        curY += kChipHeight + 9.0f;
    } else if (subMode_ == SubMode::NumericEditor && activeSetting_) {
        const float barH = 30.0f;
        minusBtnX_ = dialogX_ + 16.0f;
        minusBtnY_ = chipRowY_;
        minusBtnW_ = 32.0f;
        minusBtnH_ = barH;

        plusBtnW_ = 32.0f;
        plusBtnH_ = barH;
        plusBtnX_ = dialogX_ + dialogW_ - 16.0f - plusBtnW_;
        plusBtnY_ = chipRowY_;

        sliderTrackX_ = minusBtnX_ + minusBtnW_ + 12.0f;
        sliderTrackY_ = chipRowY_;
        sliderTrackW_ = std::max(40.0f, (plusBtnX_ - 12.0f) - sliderTrackX_);
        sliderTrackH_ = barH;

        const bool minHov = (mouseX >= minusBtnX_ && mouseX <= minusBtnX_ + minusBtnW_ &&
                             mouseY >= minusBtnY_ && mouseY <= minusBtnY_ + minusBtnH_);
        const bool plusHov = (mouseX >= plusBtnX_ && mouseX <= plusBtnX_ + plusBtnW_ &&
                              mouseY >= plusBtnY_ && mouseY <= plusBtnY_ + plusBtnH_);

        // [-] button
        r.drawRoundedRect(minusBtnX_, minusBtnY_, minusBtnW_, minusBtnH_, 5.0f,
                          pal.woodR0 + (minHov ? 0.14f : 0.05f),
                          pal.woodG0 + (minHov ? 0.11f : 0.04f),
                          pal.woodB0 + (minHov ? 0.08f : 0.03f), 0.95f, 3);
        r.drawRoundedRectOutline(minusBtnX_, minusBtnY_, minusBtnW_, minusBtnH_, 5.0f,
                                 minHov ? pal.accentR : pal.trimR,
                                 minHov ? pal.accentG : pal.trimG,
                                 minHov ? pal.accentB : pal.trimB, 0.85f, 1.2f, 3);
        eatsbits::ui::glyph::drawVectorText(r, "-", minusBtnX_ + 12.0f, minusBtnY_ + 8.0f, 13.0f,
                                            0.96f, 0.92f, 0.84f, 1.0f);

        // [+] button
        r.drawRoundedRect(plusBtnX_, plusBtnY_, plusBtnW_, plusBtnH_, 5.0f,
                          pal.woodR0 + (plusHov ? 0.14f : 0.05f),
                          pal.woodG0 + (plusHov ? 0.11f : 0.04f),
                          pal.woodB0 + (plusHov ? 0.08f : 0.03f), 0.95f, 3);
        r.drawRoundedRectOutline(plusBtnX_, plusBtnY_, plusBtnW_, plusBtnH_, 5.0f,
                                 plusHov ? pal.accentR : pal.trimR,
                                 plusHov ? pal.accentG : pal.trimG,
                                 plusHov ? pal.accentB : pal.trimB, 0.85f, 1.2f, 3);
        eatsbits::ui::glyph::drawVectorText(r, "+", plusBtnX_ + 11.0f, plusBtnY_ + 8.0f, 13.0f,
                                            0.96f, 0.92f, 0.84f, 1.0f);

        // Slider groove & thumb
        const auto curOpt = SettingRegistry::instance().get(activeSetting_->key);
        const double curVal = curOpt ? curOpt->asDouble() : activeSetting_->minVal;
        const double span = std::max(1e-6, activeSetting_->maxVal - activeSetting_->minVal);
        const float frac = std::clamp(static_cast<float>((curVal - activeSetting_->minVal) / span), 0.0f, 1.0f);

        const float grooveH = 8.0f;
        const float grooveY = sliderTrackY_ + (sliderTrackH_ - grooveH) * 0.5f;
        r.drawRoundedRect(sliderTrackX_, grooveY, sliderTrackW_, grooveH, 4.0f,
                          0.08f, 0.075f, 0.065f, 0.95f, 3);
        if (frac > 0.005f) {
            r.drawRoundedRect(sliderTrackX_, grooveY, std::max(8.0f, sliderTrackW_ * frac), grooveH, 4.0f,
                              pal.accentR, pal.accentG, pal.accentB, 0.92f, 3);
        }
        r.drawRoundedRectOutline(sliderTrackX_, grooveY, sliderTrackW_, grooveH, 4.0f,
                                 pal.trimR, pal.trimG, pal.trimB, 0.55f, 1.0f, 3);

        const float thumbW = 14.0f;
        const float thumbH = 22.0f;
        const float thumbX = sliderTrackX_ + frac * (sliderTrackW_ - thumbW);
        const float thumbY = sliderTrackY_ + (sliderTrackH_ - thumbH) * 0.5f;
        r.drawRoundedRect(thumbX, thumbY, thumbW, thumbH, 4.0f,
                          pal.trimR, pal.trimG, pal.trimB, 1.0f, 3);
        r.drawRoundedRectOutline(thumbX, thumbY, thumbW, thumbH, 4.0f,
                                 1.0f, 0.96f, 0.86f, 0.95f, 1.2f, 3);

        curY += barH + 9.0f;
    } else if (subMode_ == SubMode::OptionPicker && activeSetting_) {
        const std::string descLine = truncateText(activeSetting_->description, 74);
        eatsbits::ui::glyph::drawVectorText(
            r, descLine.c_str(), dialogX_ + 18.0f, chipRowY_ + 4.0f, 9.4f,
            0.78f, 0.74f, 0.68f, 0.92f
        );
        curY += kChipHeight + 6.0f;
    }

    // 6. Scrollable list
    listAreaY_ = curY;
    const float footerH = 30.0f;
    listAreaH_ = std::max(60.0f, (dialogY_ + dialogH_ - footerH) - listAreaY_);

    r.drawRoundedRect(dialogX_ + 14.0f, listAreaY_, dialogW_ - 28.0f, listAreaH_, 6.0f,
                      pal.woodR0 + 0.015f, pal.woodG0 + 0.012f, pal.woodB0 + 0.010f, 0.90f, 4);
    r.drawRoundedRectOutline(dialogX_ + 14.0f, listAreaY_, dialogW_ - 28.0f, listAreaH_, 6.0f,
                             pal.trimR, pal.trimG, pal.trimB, 0.36f, 1.0f, 4);

    const size_t itemCount = (subMode_ == SubMode::Root) ? filteredMatches_.size() : filteredSubItems_.size();
    const float totalContentH = static_cast<float>(itemCount) * (kRowHeight + kRowPad) + kRowPad;
    scroller_.setBounds(totalContentH, listAreaH_);
    const float scrollY = scroller_.offset();

    const bool hasScrollbar = (scroller_.maxOffset() > 1.0f);
    const float rowX = dialogX_ + 20.0f;
    const float rowW = dialogW_ - (hasScrollbar ? 48.0f : 40.0f);

    {
        auto scissor = r.makeScissorScope(dialogX_ + 14.0f, listAreaY_ + 2.0f, dialogW_ - 28.0f, listAreaH_ - 4.0f);

        if (itemCount == 0) {
            const std::string emptyMsg = (subMode_ == SubMode::Root)
                ? std::string(tr("palette.empty.commands", "No matching commands. Try clearing the search or switching category with Tab."))
                : std::string(tr("palette.empty.options", "No matching options. Press Enter to apply typed value, or Esc to go back."));
            eatsbits::ui::glyph::drawVectorText(
                r, emptyMsg, rowX + 8.0f, listAreaY_ + 18.0f, 10.2f,
                0.70f, 0.67f, 0.62f, 0.90f
            );
        } else if (subMode_ != SubMode::Root) {
            for (size_t i = 0; i < filteredSubItems_.size(); ++i) {
                const auto& item = filteredSubItems_[i];
                const float ry = listAreaY_ + kRowPad + static_cast<float>(i) * (kRowHeight + kRowPad) - scrollY;
                if (ry + kRowHeight < listAreaY_ || ry > listAreaY_ + listAreaH_) continue;

                const bool isHighlighted = (static_cast<int>(i) == highlightedIndex_);
                const bool isHov = (!scroller_.isDragging() && !draggingScrollbar_ && !draggingSlider_ &&
                                    mouseX >= rowX && mouseX <= rowX + rowW &&
                                    mouseY >= ry && mouseY <= ry + kRowHeight &&
                                    mouseY >= listAreaY_ && mouseY <= listAreaY_ + listAreaH_);

                float bgR = pal.woodR0 + 0.045f;
                float bgG = pal.woodG0 + 0.038f;
                float bgB = pal.woodB0 + 0.030f;
                if (isHighlighted) {
                    bgR += 0.11f; bgG += 0.085f; bgB += 0.055f;
                } else if (isHov) {
                    bgR += 0.06f; bgG += 0.05f; bgB += 0.035f;
                }

                r.drawRoundedRect(rowX, ry, rowW, kRowHeight, 4.0f, bgR, bgG, bgB, 0.96f, 4);
                r.drawRoundedRectOutline(
                    rowX, ry, rowW, kRowHeight, 4.0f,
                    isHighlighted ? pal.accentR : (item.isActive ? 0.36f : pal.trimR),
                    isHighlighted ? pal.accentG : (item.isActive ? 0.86f : pal.trimG),
                    isHighlighted ? pal.accentB : (item.isActive ? 0.56f : pal.trimB),
                    isHighlighted ? 0.95f : (item.isActive ? 0.78f : (isHov ? 0.65f : 0.30f)),
                    isHighlighted ? 1.4f : 1.0f, 4
                );

                // Left accent bar
                r.drawRoundedRect(
                    rowX + 2.0f, ry + 4.0f, isHighlighted ? 4.0f : 3.0f, kRowHeight - 8.0f, 2.0f,
                    item.isActive ? 0.36f : (item.isReset ? 0.85f : pal.accentR),
                    item.isActive ? 0.86f : (item.isReset ? 0.45f : pal.accentG),
                    item.isActive ? 0.56f : (item.isReset ? 0.35f : pal.accentB),
                    (isHighlighted || item.isActive) ? 1.0f : 0.55f
                );

                float rightEdge = rowX + rowW - 10.0f;
                if (item.isActive) {
                    const std::string actLbl(tr("palette.active", "Active"));
                    const float vW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, actLbl) + 14.0f;
                    const float vH = 20.0f;
                    const float vX = rightEdge - vW;
                    const float vY = ry + (kRowHeight - vH) * 0.5f;
                    r.drawRoundedRect(vX, vY, vW, vH, 10.0f, 0.12f, 0.28f, 0.18f, 0.95f, 3);
                    r.drawRoundedRectOutline(vX, vY, vW, vH, 10.0f, 0.36f, 0.86f, 0.56f, 0.85f, 1.0f, 3);
                    eatsbits::ui::glyph::drawVectorText(r, actLbl, vX + 7.0f, vY + 5.5f, 9.0f,
                                                        0.56f, 0.98f, 0.72f, 1.0f);
                    rightEdge = vX - 8.0f;
                }

                const float availTitleW = std::max(80.0f, rightEdge - (rowX + 14.0f));
                const std::string titleText = truncateText(item.label, static_cast<size_t>(std::max(12.0f, availTitleW / 6.5f)));
                eatsbits::ui::glyph::drawVectorText(
                    r, titleText.c_str(), rowX + 14.0f, ry + 7.5f, 11.5f,
                    isHighlighted ? pal.accentR : 0.96f,
                    isHighlighted ? pal.accentG : 0.93f,
                    isHighlighted ? pal.accentB : 0.87f, 1.0f
                );
                if (!item.subtitle.empty()) {
                    const std::string sub = truncateText(item.subtitle, static_cast<size_t>(std::max(16.0f, availTitleW / 5.2f)));
                    eatsbits::ui::glyph::drawVectorText(
                        r, sub.c_str(), rowX + 14.0f, ry + 24.5f, 9.0f,
                        0.74f, 0.71f, 0.66f, 0.90f
                    );
                }
            }
        } else {
            for (size_t i = 0; i < filteredMatches_.size(); ++i) {
                const auto& m = filteredMatches_[i];
                if (!m.command) continue;
                const auto& cmd = *m.command;

                const float ry = listAreaY_ + kRowPad + static_cast<float>(i) * (kRowHeight + kRowPad) - scrollY;
                if (ry + kRowHeight < listAreaY_ || ry > listAreaY_ + listAreaH_) continue;

                const bool isHighlighted = (static_cast<int>(i) == highlightedIndex_);
                const bool isHov = (!scroller_.isDragging() && !draggingScrollbar_ &&
                                    mouseX >= rowX && mouseX <= rowX + rowW &&
                                    mouseY >= ry && mouseY <= ry + kRowHeight &&
                                    mouseY >= listAreaY_ && mouseY <= listAreaY_ + listAreaH_);

                float bgR = pal.woodR0 + 0.045f;
                float bgG = pal.woodG0 + 0.038f;
                float bgB = pal.woodB0 + 0.030f;
                if (isHighlighted) {
                    bgR += 0.11f; bgG += 0.085f; bgB += 0.055f;
                } else if (isHov) {
                    bgR += 0.06f; bgG += 0.05f; bgB += 0.035f;
                }

                r.drawRoundedRect(rowX, ry, rowW, kRowHeight, 4.0f, bgR, bgG, bgB, 0.96f, 4);
                r.drawRoundedRectOutline(
                    rowX, ry, rowW, kRowHeight, 4.0f,
                    isHighlighted ? pal.accentR : pal.trimR,
                    isHighlighted ? pal.accentG : pal.trimG,
                    isHighlighted ? pal.accentB : pal.trimB,
                    isHighlighted ? 0.95f : (isHov ? 0.65f : 0.30f),
                    isHighlighted ? 1.4f : 1.0f, 4
                );

                float cr = 0.0f, cg = 0.0f, cb = 0.0f;
                getCategoryTint(cmd.category, cr, cg, cb);
                r.drawRoundedRect(
                    rowX + 2.0f, ry + 4.0f, isHighlighted ? 4.0f : 3.0f, kRowHeight - 8.0f, 2.0f,
                    isHighlighted ? pal.accentR : cr,
                    isHighlighted ? pal.accentG : cg,
                    isHighlighted ? pal.accentB : cb,
                    isHighlighted ? 1.0f : 0.72f
                );

                float rightEdge = rowX + rowW - 10.0f;

                // Drill-down chevron '>' for settings that open a sub-picker / value editor
                if (m.extractedArg.empty() && opensSubPicker(resolveSettingForCommandId(cmd.id))) {
                    eatsbits::ui::glyph::drawVectorText(
                        r, ">", rightEdge - 8.0f, ry + 15.0f, 11.0f,
                        isHighlighted ? pal.accentR : 0.72f,
                        isHighlighted ? pal.accentG : 0.68f,
                        isHighlighted ? pal.accentB : 0.62f, 0.92f
                    );
                    rightEdge -= 16.0f;
                }

                if (!cmd.shortcut.empty()) {
                    const float scW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, cmd.shortcut.c_str()) + 12.0f;
                    const float scH = 20.0f;
                    const float scX = rightEdge - scW;
                    const float scY = ry + (kRowHeight - scH) * 0.5f;
                    r.drawRoundedRect(scX, scY, scW, scH, 4.0f, 0.09f, 0.085f, 0.075f, 0.95f, 3);
                    r.drawRoundedRectOutline(scX, scY, scW, scH, 4.0f,
                                             pal.trimR, pal.trimG, pal.trimB, 0.55f, 1.0f, 3);
                    eatsbits::ui::glyph::drawVectorText(
                        r, cmd.shortcut.c_str(), scX + 6.0f, scY + 5.5f, 9.0f,
                        0.92f, 0.88f, 0.78f, 0.96f
                    );
                    rightEdge = scX - 7.0f;
                }

                if (cmd.valueProvider) {
                    const std::string val = cmd.valueProvider();
                    if (!val.empty()) {
                        const std::string valDisp = truncateText(val, 22);
                        const float vW = eatsbits::ui::glyph::getVectorTextWidth(9.0f, valDisp.c_str()) + 12.0f;
                        const float vH = 20.0f;
                        const float vX = rightEdge - vW;
                        const float vY = ry + (kRowHeight - vH) * 0.5f;
                        r.drawRoundedRect(vX, vY, vW, vH, 10.0f,
                                          cr * 0.22f + 0.08f, cg * 0.22f + 0.08f, cb * 0.22f + 0.08f, 0.95f, 3);
                        r.drawRoundedRectOutline(vX, vY, vW, vH, 10.0f, cr, cg, cb, 0.75f, 1.0f, 3);
                        eatsbits::ui::glyph::drawVectorText(
                            r, valDisp.c_str(), vX + 6.0f, vY + 5.5f, 9.0f,
                            std::min(1.0f, cr + 0.18f), std::min(1.0f, cg + 0.18f), std::min(1.0f, cb + 0.18f), 1.0f
                        );
                        rightEdge = vX - 8.0f;
                    }
                }

                std::string titleText(I18n::instance().tr("cmd." + cmd.id + ".title", cmd.title));
                if (!m.extractedArg.empty()) {
                    titleText += "  [" + truncateText(m.extractedArg, 18) + "]";
                }
                const float availTitleW = std::max(80.0f, rightEdge - (rowX + 14.0f));
                const size_t approxMaxTitleChars = static_cast<size_t>(std::max(12.0f, availTitleW / 6.5f));
                titleText = truncateText(titleText, approxMaxTitleChars);

                eatsbits::ui::glyph::drawVectorText(
                    r, titleText.c_str(), rowX + 14.0f, ry + 7.5f, 11.5f,
                    isHighlighted ? pal.accentR : 0.96f,
                    isHighlighted ? pal.accentG : 0.93f,
                    isHighlighted ? pal.accentB : 0.87f, 1.0f
                );

                if (!cmd.subtitle.empty()) {
                    const size_t approxMaxSubChars = static_cast<size_t>(std::max(16.0f, availTitleW / 5.2f));
                    const std::string subSrc(I18n::instance().tr("cmd." + cmd.id + ".subtitle", cmd.subtitle));
                    const std::string sub = truncateText(subSrc, approxMaxSubChars);
                    eatsbits::ui::glyph::drawVectorText(
                        r, sub.c_str(), rowX + 14.0f, ry + 24.5f, 9.0f,
                        0.74f, 0.71f, 0.66f, 0.90f
                    );
                }
            }
        }
    }

    // Subtle scrollbar thumb
    if (hasScrollbar) {
        const float trackY = listAreaY_ + 6.0f;
        const float trackH = std::max(20.0f, listAreaH_ - 12.0f);
        const bool sbHov = (mouseX >= dialogX_ + dialogW_ - 28.0f && mouseX <= dialogX_ + dialogW_ - 14.0f &&
                            mouseY >= trackY && mouseY <= trackY + trackH) || draggingScrollbar_;
        const float activeAlpha = sbHov ? 1.0f : std::max(0.30f, scroller_.indicatorAlpha());
        const float trackW = sbHov ? 6.0f : 4.0f;
        const float trackX = dialogX_ + dialogW_ - 18.0f - trackW;
        float thumbY = trackY;
        float thumbH = 22.0f;
        scroller_.computeThumb(trackY, trackH, thumbY, thumbH);
        r.drawRoundedRect(trackX, trackY, trackW, trackH, trackW * 0.5f, 0.12f, 0.11f, 0.10f, 0.55f * activeAlpha, 2);
        r.drawRoundedRect(trackX, thumbY, trackW, thumbH, trackW * 0.5f, pal.trimR, pal.trimG, pal.trimB, 0.85f * activeAlpha, 2);
    }

    // 7. Footer keyboard legend
    const float footerY = dialogY_ + dialogH_ - 21.0f;
    const char* footerText =
        (subMode_ == SubMode::NumericEditor)
            ? "Left/Right Adjust (Shift Fine)   |   Type Value + Enter   |   Up/Down Presets   |   Esc Back"
        : (subMode_ == SubMode::OptionPicker)
            ? "Up/Down Navigate   |   Enter Select   |   Shift+Enter Live Preview   |   Esc Back"
            : "Up/Down Navigate   |   Enter Run / Configure   |   Shift+Enter Keep Open   |   Tab Category   |   Esc Close";
    eatsbits::ui::glyph::drawVectorText(
        r, footerText, dialogX_ + 18.0f, footerY, 8.6f,
        0.68f, 0.65f, 0.60f, 0.90f
    );
}

bool CommandPaletteDialog::handleMouseButton(
    int button,
    int action,
    int mods,
    float mouseX,
    float mouseY,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (button != 0) return true;

    if (action == 1) { // Press
        if (mouseX < dialogX_ || mouseX > dialogX_ + dialogW_ ||
            mouseY < dialogY_ || mouseY > dialogY_ + dialogH_) {
            close();
            foley.triggerSound(FoleySound::WoodClick, 0.6f);
            return true;
        }

        // [< BACK] button in sub-modes
        if (subMode_ != SubMode::Root && backBtnW_ > 0.5f &&
            mouseX >= backBtnX_ && mouseX <= backBtnX_ + backBtnW_ &&
            mouseY >= backBtnY_ && mouseY <= backBtnY_ + backBtnH_) {
            exitSubMode(foley);
            return true;
        }

        // Close [X] button
        const float closeBtnSize = 24.0f;
        const float closeBtnX = dialogX_ + dialogW_ - closeBtnSize - 14.0f;
        const float closeBtnY = dialogY_ + 11.0f;
        if (mouseX >= closeBtnX && mouseX <= closeBtnX + closeBtnSize &&
            mouseY >= closeBtnY && mouseY <= closeBtnY + closeBtnSize) {
            close();
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
            return true;
        }

        // Search box, keypad toggle & clear [X]
        if (mouseX >= searchBoxX_ && mouseX <= searchBoxX_ + searchBoxW_ &&
            mouseY >= searchBoxY_ && mouseY <= searchBoxY_ + searchBoxH_) {
            if (mouseX >= keypadToggleX_ && mouseX <= keypadToggleX_ + keypadToggleW_ &&
                mouseY >= keypadToggleY_ && mouseY <= keypadToggleY_ + keypadToggleH_) {
                keypadVisible_ = !keypadVisible_;
                keypadUserToggled_ = true;
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }
            if (!searchQuery_.empty() && clearBtnW_ > 0.5f &&
                mouseX >= clearBtnX_ && mouseX <= clearBtnX_ + clearBtnW_ &&
                mouseY >= clearBtnY_ && mouseY <= clearBtnY_ + clearBtnH_) {
                setSearchQuery("");
                foley.triggerSound(FoleySound::WoodClick, 0.55f);
                return true;
            }
            if (searchQuery_.empty()) {
                keypadVisible_ = !keypadVisible_;
                keypadUserToggled_ = true;
                foley.triggerSound(FoleySound::WoodClick, 0.6f);
            } else {
                textEdit_.handleMouseDown(searchQuery_, mouseX, (mods & 1) != 0);
                cursorBlinkTimer_ = 0.0f;
            }
            return true;
        }

        // In-engine QWERTY keypad
        if (keypadVisible_ && keypadW_ > 0.5f &&
            mouseX >= keypadX_ && mouseX <= keypadX_ + keypadW_ &&
            mouseY >= keypadY_ && mouseY <= keypadY_ + keypadH_) {
            const auto ev = keypad_.handleMouseButton(button, action, mouseX, mouseY, foley);
            if (ev.type == OnscreenKeypad::EventType::Char) {
                handleChar(static_cast<unsigned int>(static_cast<unsigned char>(ev.ch)));
            } else if (ev.type == OnscreenKeypad::EventType::Backspace) {
                if (textEdit_.backspace(searchQuery_, false)) {
                    scroller_.reset(0.0f);
                    highlightedIndex_ = 0;
                    cursorBlinkTimer_ = 0.0f;
                    refreshFilter();
                } else if (subMode_ != SubMode::Root) {
                    exitSubMode(foley);
                }
            } else if (ev.type == OnscreenKeypad::EventType::Clear) {
                if (!searchQuery_.empty()) {
                    setSearchQuery("");
                }
            }
            return true;
        }

        // NumericEditor slider & [-]/[+] buttons
        if (subMode_ == SubMode::NumericEditor && activeSetting_) {
            if (minusBtnW_ > 0.5f &&
                mouseX >= minusBtnX_ && mouseX <= minusBtnX_ + minusBtnW_ &&
                mouseY >= minusBtnY_ && mouseY <= minusBtnY_ + minusBtnH_) {
                nudgeNumericSetting(-1, (mods & 1) != 0, foley);
                return true;
            }
            if (plusBtnW_ > 0.5f &&
                mouseX >= plusBtnX_ && mouseX <= plusBtnX_ + plusBtnW_ &&
                mouseY >= plusBtnY_ && mouseY <= plusBtnY_ + plusBtnH_) {
                nudgeNumericSetting(1, (mods & 1) != 0, foley);
                return true;
            }
            if (sliderTrackW_ > 0.5f &&
                mouseX >= sliderTrackX_ - 6.0f && mouseX <= sliderTrackX_ + sliderTrackW_ + 6.0f &&
                mouseY >= sliderTrackY_ && mouseY <= sliderTrackY_ + sliderTrackH_) {
                draggingSlider_ = true;
                applySliderAtX(mouseX, false);
                foley.triggerSound(FoleySound::WoodClick, 0.45f);
                return true;
            }
        }

        // Category chips (Root mode only)
        if (subMode_ == SubMode::Root && mouseY >= chipRowY_ && mouseY <= chipRowY_ + kChipHeight) {
            float chipX = dialogX_ + 16.0f;
            for (int ci = 0; ci < static_cast<int>(CommandCategory::Count); ++ci) {
                const auto cat = static_cast<CommandCategory>(ci);
                const float cw = eatsbits::ui::glyph::getVectorTextWidth(9.2f, commandCategoryName(cat)) + kChipPad * 2.0f;
                if (chipX + cw > dialogX_ + dialogW_ - 16.0f) break;
                if (mouseX >= chipX && mouseX <= chipX + cw) {
                    selectedCategory_ = cat;
                    scroller_.reset(0.0f);
                    highlightedIndex_ = 0;
                    refreshFilter();
                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                    return true;
                }
                chipX += cw + 6.0f;
            }
        }

        // Scrollbar thumb grab
        if (scroller_.maxOffset() > 1.0f &&
            mouseX >= dialogX_ + dialogW_ - 28.0f && mouseX <= dialogX_ + dialogW_ - 14.0f &&
            mouseY >= listAreaY_ && mouseY <= listAreaY_ + listAreaH_) {
            draggingScrollbar_ = true;
            const float trackY = listAreaY_ + 6.0f;
            const float trackH = std::max(20.0f, listAreaH_ - 12.0f);
            float thumbY = trackY;
            float thumbH = 22.0f;
            scroller_.computeThumb(trackY, trackH, thumbY, thumbH);
            const float denom = std::max(1.0f, trackH - thumbH);
            const float frac = std::clamp((mouseY - trackY - thumbH * 0.5f) / denom, 0.0f, 1.0f);
            scroller_.setOffsetImmediate(frac * scroller_.maxOffset());
            return true;
        }

        // List area kinetic drag/click start
        if (mouseY >= listAreaY_ && mouseY <= listAreaY_ + listAreaH_) {
            scroller_.beginDrag(mouseX, mouseY);
            return true;
        }
    } else if (action == 0) { // Release
        textEdit_.handleMouseUp();
        keypad_.cancelRepeat();
        if (draggingSlider_) {
            draggingSlider_ = false;
            applySliderAtX(mouseX, true); // Persist final scrubbed value
            return true;
        }
        if (draggingScrollbar_) {
            draggingScrollbar_ = false;
            return true;
        }
        if (scroller_.isPointerDown()) {
            const bool suppressClick = scroller_.endDrag();
            if (suppressClick) {
                return true;
            }

            if (mouseY >= listAreaY_ && mouseY <= listAreaY_ + listAreaH_) {
                const bool hasScrollbar = (scroller_.maxOffset() > 1.0f);
                const float rowX = dialogX_ + 20.0f;
                const float rowW = dialogW_ - (hasScrollbar ? 48.0f : 40.0f);
                const float scrollY = scroller_.offset();
                const size_t count = (subMode_ == SubMode::Root) ? filteredMatches_.size() : filteredSubItems_.size();
                for (size_t i = 0; i < count; ++i) {
                    const float ry = listAreaY_ + kRowPad + static_cast<float>(i) * (kRowHeight + kRowPad) - scrollY;
                    if (mouseX >= rowX && mouseX <= rowX + rowW &&
                        mouseY >= ry && mouseY <= ry + kRowHeight) {
                        highlightedIndex_ = static_cast<int>(i);
                        const bool keepOpen = (mods & 1) != 0; // Shift+Click keeps open
                        executeHighlighted(keepOpen, foley);
                        return true;
                    }
                }
            }
        }
    }

    return true;
}

void CommandPaletteDialog::handleMouseMove(float mouseX, float mouseY) {
    if (!isOpen_) return;
    keypad_.handleMouseMove(mouseX, mouseY);
    if (textEdit_.handleMouseMove(searchQuery_, mouseX)) {
        cursorBlinkTimer_ = 0.0f;
        return;
    }
    if (draggingSlider_) {
        applySliderAtX(mouseX, false);
        return;
    }
    if (draggingScrollbar_ && scroller_.maxOffset() > 1.0f) {
        const float trackY = listAreaY_ + 6.0f;
        const float trackH = std::max(20.0f, listAreaH_ - 12.0f);
        float thumbY = trackY;
        float thumbH = 22.0f;
        scroller_.computeThumb(trackY, trackH, thumbY, thumbH);
        const float denom = std::max(1.0f, trackH - thumbH);
        const float frac = std::clamp((mouseY - trackY - thumbH * 0.5f) / denom, 0.0f, 1.0f);
        scroller_.setOffsetImmediate(frac * scroller_.maxOffset());
        return;
    }
    scroller_.moveDrag(mouseX, mouseY);
}

bool CommandPaletteDialog::handleKey(
    int key,
    int action,
    int mods,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (action != 1 && action != 2) return true;

    const bool isShift = (mods & 1) != 0;
    const bool isCtrl = (mods & 2) != 0;

    if (key == 256) { // GLFW_KEY_ESCAPE
        if (!searchQuery_.empty()) {
            setSearchQuery("");
            foley.triggerSound(FoleySound::WoodClick, 0.5f);
        } else if (subMode_ != SubMode::Root) {
            exitSubMode(foley);
        } else {
            close();
            foley.triggerSound(FoleySound::WoodClick, 0.65f);
        }
        return true;
    }

    // Ctrl+K or Ctrl+P toggles closed
    if (isCtrl && (key == 75 || key == 80)) {
        close();
        foley.triggerSound(FoleySound::WoodClick, 0.6f);
        return true;
    }

    if (key == 257 || key == 335) { // GLFW_KEY_ENTER / GLFW_KEY_KP_ENTER
        executeHighlighted(isShift, foley);
        return true;
    }

    if (key == 259 && searchQuery_.empty()) { // GLFW_KEY_BACKSPACE on empty submode exits submode
        if (subMode_ != SubMode::Root) {
            exitSubMode(foley);
        }
        return true;
    }

    // Left / Right and - / + keys in NumericEditor nudge the value live when not editing text
    if (subMode_ == SubMode::NumericEditor && searchQuery_.empty()) {
        if (key == 263) { // GLFW_KEY_LEFT
            nudgeNumericSetting(-1, isShift, foley);
            return true;
        }
        if (key == 262) { // GLFW_KEY_RIGHT
            nudgeNumericSetting(1, isShift, foley);
            return true;
        }
        if (key == 45 || key == 333) { // GLFW_KEY_MINUS / GLFW_KEY_KP_SUBTRACT
            nudgeNumericSetting(-1, isShift, foley);
            return true;
        }
        if (key == 61 || key == 334) { // GLFW_KEY_EQUAL ('+'/'=') / GLFW_KEY_KP_ADD
            nudgeNumericSetting(1, (key == 334) ? isShift : false, foley);
            return true;
        }
    }

    // Standard text editing (Left/Right/Home/End + Shift selection, Backspace/Delete + Ctrl word erase, Ctrl+A/C/X/V)
    {
        const auto editRes = textEdit_.handleEditKey(searchQuery_, key, mods, 128);
        if (editRes.handled) {
            if (editRes.textChanged) {
                scroller_.reset(0.0f);
                highlightedIndex_ = 0;
                refreshFilter();
                if (key == 259 || key == 261) {
                    foley.triggerSound(FoleySound::WoodClick, 0.40f);
                }
            }
            if (editRes.cursorMoved || editRes.textChanged) {
                cursorBlinkTimer_ = 0.0f;
            }
            return true;
        }
    }

    if (key == 258) { // GLFW_KEY_TAB
        if (subMode_ == SubMode::Root) {
            cycleCategory(isShift ? -1 : 1, foley);
        }
        return true;
    }

    const int itemCount = (subMode_ == SubMode::Root)
        ? static_cast<int>(filteredMatches_.size())
        : static_cast<int>(filteredSubItems_.size());

    if (key == 265) { // GLFW_KEY_UP
        if (itemCount > 0) {
            highlightedIndex_ = (highlightedIndex_ > 0) ? (highlightedIndex_ - 1) : (itemCount - 1);
            ensureVisible(highlightedIndex_);
            foley.triggerSound(FoleySound::WoodClick, 0.35f);
        }
        return true;
    }

    if (key == 264) { // GLFW_KEY_DOWN
        if (itemCount > 0) {
            highlightedIndex_ = (highlightedIndex_ + 1 < itemCount) ? (highlightedIndex_ + 1) : 0;
            ensureVisible(highlightedIndex_);
            foley.triggerSound(FoleySound::WoodClick, 0.35f);
        }
        return true;
    }

    if (key == 266) { // GLFW_KEY_PAGE_UP
        if (itemCount > 0) {
            highlightedIndex_ = std::max(0, highlightedIndex_ - 6);
            ensureVisible(highlightedIndex_);
            foley.triggerSound(FoleySound::WoodClick, 0.35f);
        }
        return true;
    }

    if (key == 267) { // GLFW_KEY_PAGE_DOWN
        if (itemCount > 0) {
            highlightedIndex_ = std::min(itemCount - 1, highlightedIndex_ + 6);
            ensureVisible(highlightedIndex_);
            foley.triggerSound(FoleySound::WoodClick, 0.35f);
        }
        return true;
    }

    return true;
}

bool CommandPaletteDialog::handleChar(unsigned int codepoint) {
    if (!isOpen_) return false;
    if (subMode_ == SubMode::NumericEditor && searchQuery_.empty() &&
        (codepoint == '+' || codepoint == '=' || codepoint == '-')) {
        return true; // Handled as live nudge in handleKey
    }
    if (codepoint >= 32 && codepoint <= 126) {
        if (textEdit_.insertChar(searchQuery_, static_cast<char>(codepoint), 128)) {
            cursorBlinkTimer_ = 0.0f;
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            refreshFilter();
        }
        return true;
    }
    return false;
}

bool CommandPaletteDialog::handleScroll(float yoffset) {
    if (!isOpen_) return false;
    scroller_.handleWheel(yoffset, 44.0f);
    return true;
}

} // namespace solengine
