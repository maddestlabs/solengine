#include "solengine/ui/onscreen_keypad.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/table_renderer.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace solengine {

namespace {

int charToMaskBit(char c) noexcept {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc >= 'a' && uc <= 'z') return static_cast<int>(uc - 'a');
    if (uc >= 'A' && uc <= 'Z') return static_cast<int>(uc - 'A');
    if (uc >= '0' && uc <= '9') return 26 + static_cast<int>(uc - '0');
    if (uc == ' ') return 36;
    if (uc == '-') return 37;
    return -1;
}

struct RowKeySpec {
    const char* label;
    char ch;
    float weight;
    int action; // 0=Char, 1=Backspace, 2=Clear, 3=Shift, 4=Submit
};

} // namespace

void OnscreenKeypad::ValidCharMask::allowChar(char c) noexcept {
    const int bit = charToMaskBit(c);
    if (bit >= 0 && bit < 64) {
        bits |= (uint64_t{1} << static_cast<unsigned>(bit));
    }
}

bool OnscreenKeypad::ValidCharMask::isAllowed(char c) const noexcept {
    if (!active) return true;
    const int bit = charToMaskBit(c);
    if (bit < 0 || bit >= 64) return true;
    return (bits & (uint64_t{1} << static_cast<unsigned>(bit))) != 0;
}

void OnscreenKeypad::syncAutoShift(const std::string& currentText) noexcept {
    if (capsLock_) {
        shiftActive_ = true;
        return;
    }
    if (currentText.empty()) {
        shiftActive_ = true;
        return;
    }
    const char last = currentText.back();
    shiftActive_ = (last == ' ' || last == '-' || last == '_');
}

float OnscreenKeypad::computeHeight(float availW, const Config& cfg) noexcept {
    const bool narrow = (availW < 460.0f);
    const float padY = 6.0f;
    const float rowGap = narrow ? 4.0f : 3.5f;
    int rows = 4;
    float keyH = 26.0f;

    switch (cfg.mode) {
        case Mode::Numeric:
            rows = 4;
            keyH = narrow ? 30.0f : (cfg.compact ? 25.0f : 28.0f);
            break;
        case Mode::FilterAlphaNum:
            rows = 4;
            keyH = narrow ? 29.0f : (cfg.compact ? 23.0f : 26.0f);
            break;
        case Mode::TextEntry:
            rows = 5;
            keyH = narrow ? 27.0f : (cfg.compact ? 22.0f : 25.0f);
            break;
    }

    return padY * 2.0f + static_cast<float>(rows) * keyH + static_cast<float>(rows - 1) * rowGap;
}

void OnscreenKeypad::buildLayout(float x, float y, float w, float h, const Config& cfg) {
    keys_.clear();
    const bool narrow = (w < 460.0f);
    const float padX = 6.0f;
    const float padY = 6.0f;
    const float gapX = narrow ? 3.0f : 4.0f;
    const float gapY = narrow ? 4.0f : 3.5f;

    const float innerX = x + padX;
    const float innerY = y + padY;
    const float innerW = std::max(40.0f, w - padX * 2.0f);
    const float innerH = std::max(40.0f, h - padY * 2.0f);

    auto addRow = [&](int rowIndex, int totalRows, const std::vector<RowKeySpec>& specs, float sideInsetFrac = 0.0f) {
        const float rowH = std::max(18.0f, (innerH - static_cast<float>(totalRows - 1) * gapY) / static_cast<float>(totalRows));
        const float rowY = innerY + static_cast<float>(rowIndex) * (rowH + gapY);

        float totalWeight = 0.0f;
        for (const auto& s : specs) totalWeight += s.weight;
        if (totalWeight <= 0.0f) return;

        const float insetPx = innerW * sideInsetFrac;
        const float usableW = std::max(20.0f, innerW - insetPx * 2.0f - static_cast<float>(specs.size() - 1) * gapX);
        float curX = innerX + insetPx;

        for (const auto& s : specs) {
            const float kw = usableW * (s.weight / totalWeight);
            KeyRect kr{};
            kr.x = curX;
            kr.y = rowY;
            kr.w = kw;
            kr.h = rowH;
            kr.ch = s.ch;
            kr.label = s.label;

            switch (s.action) {
                case 0:
                    kr.action = KeyAction::Char;
                    if (cfg.mode == Mode::FilterAlphaNum && cfg.validMask.active) {
                        kr.enabled = cfg.validMask.isAllowed(s.ch);
                    } else {
                        kr.enabled = true;
                    }
                    break;
                case 1:
                    kr.action = KeyAction::Backspace;
                    kr.enabled = cfg.hasInput;
                    break;
                case 2:
                    kr.action = KeyAction::Clear;
                    kr.enabled = cfg.hasInput;
                    break;
                case 3:
                    kr.action = KeyAction::Shift;
                    kr.enabled = true;
                    kr.highlighted = shiftActive_ || capsLock_;
                    break;
                case 4:
                    kr.action = KeyAction::Submit;
                    kr.enabled = true;
                    kr.accent = true;
                    break;
                default:
                    break;
            }
            keys_.push_back(kr);
            curX += kw + gapX;
        }
    };

    if (cfg.mode == Mode::Numeric) {
        addRow(0, 4, {{"1", '1', 1.0f, 0}, {"2", '2', 1.0f, 0}, {"3", '3', 1.0f, 0}});
        addRow(1, 4, {{"4", '4', 1.0f, 0}, {"5", '5', 1.0f, 0}, {"6", '6', 1.0f, 0}});
        addRow(2, 4, {{"7", '7', 1.0f, 0}, {"8", '8', 1.0f, 0}, {"9", '9', 1.0f, 0}});
        if (cfg.showColon) {
            addRow(3, 4, {{"CLR", '\0', 0.9f, 2}, {"0", '0', 1.1f, 0}, {":", ':', 0.7f, 0}, {"DEL", '\0', 0.9f, 1}});
        } else {
            addRow(3, 4, {{"CLR", '\0', 1.0f, 2}, {"0", '0', 1.0f, 0}, {"DEL", '\0', 1.0f, 1}});
        }
        return;
    }

    if (cfg.mode == Mode::FilterAlphaNum) {
        addRow(0, 4, {
            {"1", '1', 1.0f, 0}, {"2", '2', 1.0f, 0}, {"3", '3', 1.0f, 0}, {"4", '4', 1.0f, 0}, {"5", '5', 1.0f, 0},
            {"6", '6', 1.0f, 0}, {"7", '7', 1.0f, 0}, {"8", '8', 1.0f, 0}, {"9", '9', 1.0f, 0}, {"0", '0', 1.0f, 0}
        });
        addRow(1, 4, {
            {"Q", 'q', 1.0f, 0}, {"W", 'w', 1.0f, 0}, {"E", 'e', 1.0f, 0}, {"R", 'r', 1.0f, 0}, {"T", 't', 1.0f, 0},
            {"Y", 'y', 1.0f, 0}, {"U", 'u', 1.0f, 0}, {"I", 'i', 1.0f, 0}, {"O", 'o', 1.0f, 0}, {"P", 'p', 1.0f, 0}
        });
        addRow(2, 4, {
            {"A", 'a', 1.0f, 0}, {"S", 's', 1.0f, 0}, {"D", 'd', 1.0f, 0}, {"F", 'f', 1.0f, 0}, {"G", 'g', 1.0f, 0},
            {"H", 'h', 1.0f, 0}, {"J", 'j', 1.0f, 0}, {"K", 'k', 1.0f, 0}, {"L", 'l', 1.0f, 0}, {"DEL", '\0', 1.45f, 1}
        });
        addRow(3, 4, {
            {"CLR", '\0', 1.45f, 2},
            {"Z", 'z', 1.0f, 0}, {"X", 'x', 1.0f, 0}, {"C", 'c', 1.0f, 0}, {"V", 'v', 1.0f, 0},
            {"B", 'b', 1.0f, 0}, {"N", 'n', 1.0f, 0}, {"M", 'm', 1.0f, 0},
            {"SPC", ' ', 1.65f, 0}
        });
        return;
    }

    // Mode::TextEntry (QWERTY + 0-9 + Shift + Space + '-' + DEL + CLR + OK)
    const bool upper = shiftActive_ || capsLock_;
    auto ch = [&](char lo, char hi) -> char { return upper ? hi : lo; };
    auto lbl = [&](const char* lo, const char* hi) -> const char* { return upper ? hi : lo; };

    addRow(0, 5, {
        {"1", '1', 1.0f, 0}, {"2", '2', 1.0f, 0}, {"3", '3', 1.0f, 0}, {"4", '4', 1.0f, 0}, {"5", '5', 1.0f, 0},
        {"6", '6', 1.0f, 0}, {"7", '7', 1.0f, 0}, {"8", '8', 1.0f, 0}, {"9", '9', 1.0f, 0}, {"0", '0', 1.0f, 0}
    });
    addRow(1, 5, {
        {lbl("q", "Q"), ch('q', 'Q'), 1.0f, 0}, {lbl("w", "W"), ch('w', 'W'), 1.0f, 0},
        {lbl("e", "E"), ch('e', 'E'), 1.0f, 0}, {lbl("r", "R"), ch('r', 'R'), 1.0f, 0},
        {lbl("t", "T"), ch('t', 'T'), 1.0f, 0}, {lbl("y", "Y"), ch('y', 'Y'), 1.0f, 0},
        {lbl("u", "U"), ch('u', 'U'), 1.0f, 0}, {lbl("i", "I"), ch('i', 'I'), 1.0f, 0},
        {lbl("o", "O"), ch('o', 'O'), 1.0f, 0}, {lbl("p", "P"), ch('p', 'P'), 1.0f, 0}
    });
    addRow(2, 5, {
        {lbl("a", "A"), ch('a', 'A'), 1.0f, 0}, {lbl("s", "S"), ch('s', 'S'), 1.0f, 0},
        {lbl("d", "D"), ch('d', 'D'), 1.0f, 0}, {lbl("f", "F"), ch('f', 'F'), 1.0f, 0},
        {lbl("g", "G"), ch('g', 'G'), 1.0f, 0}, {lbl("h", "H"), ch('h', 'H'), 1.0f, 0},
        {lbl("j", "J"), ch('j', 'J'), 1.0f, 0}, {lbl("k", "K"), ch('k', 'K'), 1.0f, 0},
        {lbl("l", "L"), ch('l', 'L'), 1.0f, 0}
    }, 0.045f);
    addRow(3, 5, {
        {capsLock_ ? "CAP" : "SHF", '\0', 1.55f, 3},
        {lbl("z", "Z"), ch('z', 'Z'), 1.0f, 0}, {lbl("x", "X"), ch('x', 'X'), 1.0f, 0},
        {lbl("c", "C"), ch('c', 'C'), 1.0f, 0}, {lbl("v", "V"), ch('v', 'V'), 1.0f, 0},
        {lbl("b", "B"), ch('b', 'B'), 1.0f, 0}, {lbl("n", "N"), ch('n', 'N'), 1.0f, 0},
        {lbl("m", "M"), ch('m', 'M'), 1.0f, 0},
        {"DEL", '\0', 1.55f, 1}
    });
    const char* okLbl = (cfg.submitLabel && cfg.submitLabel[0] != '\0') ? cfg.submitLabel : "OK";
    addRow(4, 5, {
        {"CLR", '\0', 1.7f, 2},
        {"SPACE", ' ', 4.8f, 0},
        {"-", '-', 1.1f, 0},
        {okLbl, '\0', 2.0f, 4}
    });
}

void OnscreenKeypad::render(
    eatsbits::ui::BatchRenderer2D& r,
    float x,
    float y,
    float w,
    float h,
    float mouseX,
    float mouseY,
    const ThemePalette& pal,
    const Config& cfg
) {
    buildLayout(x, y, w, h, cfg);

    // Subtle recessed tray background
    r.drawRoundedRect(
        x, y, w, h, 6.0f,
        std::max(0.03f, pal.woodR0 - 0.02f),
        std::max(0.03f, pal.woodG0 - 0.02f),
        std::max(0.03f, pal.woodB0 - 0.02f),
        0.92f, 4
    );
    r.drawRoundedRectOutline(
        x, y, w, h, 6.0f,
        pal.trimR, pal.trimG, pal.trimB,
        0.38f, 1.0f, 4
    );

    const bool narrow = (w < 460.0f);
    for (const auto& k : keys_) {
        const bool hov = k.enabled &&
            (mouseX >= k.x && mouseX <= k.x + k.w && mouseY >= k.y && mouseY <= k.y + k.h);

        float bgR = pal.woodR0 + 0.06f;
        float bgG = pal.woodG0 + 0.05f;
        float bgB = pal.woodB0 + 0.04f;
        float bgA = 0.94f;
        float bdR = pal.trimR;
        float bdG = pal.trimG;
        float bdB = pal.trimB;
        float bdA = 0.45f;
        float txtR = 0.94f;
        float txtG = 0.91f;
        float txtB = 0.85f;
        float txtA = 0.98f;

        if (!k.enabled) {
            bgR = pal.woodR0 + 0.01f;
            bgG = pal.woodG0 + 0.01f;
            bgB = pal.woodB0 + 0.01f;
            bgA = 0.48f;
            bdA = 0.16f;
            txtR = 0.52f;
            txtG = 0.50f;
            txtB = 0.46f;
            txtA = 0.42f;
        } else if (k.accent) {
            bgR = pal.accentR * (hov ? 0.44f : 0.30f) + pal.woodR0 * 0.55f;
            bgG = pal.accentG * (hov ? 0.44f : 0.30f) + pal.woodG0 * 0.55f;
            bgB = pal.accentB * (hov ? 0.44f : 0.30f) + pal.woodB0 * 0.55f;
            bdR = pal.accentR;
            bdG = pal.accentG;
            bdB = pal.accentB;
            bdA = hov ? 1.0f : 0.85f;
            txtR = 0.99f;
            txtG = 0.97f;
            txtB = 0.92f;
        } else if (k.highlighted) {
            bgR = pal.accentR * 0.28f + pal.woodR0 * 0.72f;
            bgG = pal.accentG * 0.28f + pal.woodG0 * 0.72f;
            bgB = pal.accentB * 0.28f + pal.woodB0 * 0.72f;
            bdR = pal.accentR;
            bdG = pal.accentG;
            bdB = pal.accentB;
            bdA = 0.92f;
            txtR = pal.accentR;
            txtG = pal.accentG;
            txtB = pal.accentB;
        } else if (k.action == KeyAction::Backspace || k.action == KeyAction::Clear) {
            bgR = pal.woodR0 + (hov ? 0.14f : 0.04f);
            bgG = pal.woodG0 + (hov ? 0.07f : 0.03f);
            bgB = pal.woodB0 + (hov ? 0.06f : 0.03f);
            bdA = hov ? 0.88f : 0.45f;
            txtR = hov ? pal.accentR : 0.88f;
            txtG = hov ? pal.accentG : 0.82f;
            txtB = hov ? pal.accentB : 0.76f;
        } else if (hov) {
            bgR = pal.accentR * 0.22f + pal.woodR0 * 0.78f;
            bgG = pal.accentG * 0.22f + pal.woodG0 * 0.78f;
            bgB = pal.accentB * 0.22f + pal.woodB0 * 0.78f;
            bdR = pal.accentR;
            bdG = pal.accentG;
            bdB = pal.accentB;
            bdA = 0.95f;
            txtR = pal.accentR;
            txtG = pal.accentG;
            txtB = pal.accentB;
        }

        r.drawRoundedRect(k.x, k.y, k.w, k.h, 4.0f, bgR, bgG, bgB, bgA, 3);
        r.drawRoundedRectOutline(k.x, k.y, k.w, k.h, 4.0f, bdR, bdG, bdB, bdA, hov ? 1.25f : 0.95f, 3);

        const bool isMultiChar = (k.label && k.label[0] != '\0' && k.label[1] != '\0');
        float fontSize = isMultiChar ? (narrow ? 8.0f : 8.5f) : (cfg.mode == Mode::Numeric ? 11.5f : (narrow ? 10.0f : 10.5f));
        float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSize, k.label);
        if (tw > k.w - 4.0f && tw > 1.0f) {
            fontSize *= (k.w - 4.0f) / tw;
            fontSize = std::max(6.5f, fontSize);
            tw = eatsbits::ui::glyph::getVectorTextWidth(fontSize, k.label);
        }
        eatsbits::ui::glyph::drawVectorText(
            r, k.label,
            k.x + (k.w - tw) * 0.5f,
            k.y + (k.h - fontSize) * 0.5f,
            fontSize, txtR, txtG, txtB, txtA
        );
    }
}

OnscreenKeypad::Event OnscreenKeypad::handleMouseButton(
    int button,
    int action,
    float mouseX,
    float mouseY,
    AudioFoleyEngine& foley
) {
    if (button != 0) return {};
    if (action == 0) {
        cancelRepeat();
        return {};
    }
    if (action != 1) return {};

    cancelRepeat();
    for (const auto& k : keys_) {
        if (mouseX >= k.x && mouseX <= k.x + k.w && mouseY >= k.y && mouseY <= k.y + k.h) {
            if (!k.enabled) {
                return {};
            }
            switch (k.action) {
                case KeyAction::Char:
                    foley.triggerSound(SoundHandles::UiKeypad, 0.55f);
                    repeatHeld_ = true;
                    repeatStarted_ = false;
                    repeatAction_ = KeyAction::Char;
                    repeatChar_ = k.ch;
                    repeatTimer_ = 0.0f;
                    repeatRectX_ = k.x;
                    repeatRectY_ = k.y;
                    repeatRectW_ = k.w;
                    repeatRectH_ = k.h;
                    if (!capsLock_ && shiftActive_ && std::isalpha(static_cast<unsigned char>(k.ch))) {
                        shiftActive_ = false;
                    } else if (!capsLock_ && (k.ch == ' ' || k.ch == '-')) {
                        shiftActive_ = true;
                    }
                    return Event{EventType::Char, k.ch};
                case KeyAction::Backspace:
                    foley.triggerSound(SoundHandles::UiKeypad, 0.60f);
                    repeatHeld_ = true;
                    repeatStarted_ = false;
                    repeatAction_ = KeyAction::Backspace;
                    repeatChar_ = '\0';
                    repeatTimer_ = 0.0f;
                    repeatRectX_ = k.x;
                    repeatRectY_ = k.y;
                    repeatRectW_ = k.w;
                    repeatRectH_ = k.h;
                    return Event{EventType::Backspace, '\0'};
                case KeyAction::Clear:
                    foley.triggerSound(SoundHandles::UiCancel, 0.65f);
                    if (!capsLock_) shiftActive_ = true;
                    return Event{EventType::Clear, '\0'};
                case KeyAction::Shift:
                    foley.triggerSound(SoundHandles::UiKeypad, 0.60f);
                    if (!shiftActive_) {
                        shiftActive_ = true;
                    } else if (!capsLock_) {
                        capsLock_ = true;
                        shiftActive_ = true;
                    } else {
                        capsLock_ = false;
                        shiftActive_ = false;
                    }
                    return Event{EventType::None, '\0'};
                case KeyAction::Submit:
                    foley.triggerSound(SoundHandles::UiConfirm, 0.80f);
                    return Event{EventType::Submit, '\0'};
            }
        }
    }
    return {};
}

void OnscreenKeypad::handleMouseMove(float mouseX, float mouseY) noexcept {
    if (!repeatHeld_) return;
    if (mouseX < repeatRectX_ || mouseX > repeatRectX_ + repeatRectW_ ||
        mouseY < repeatRectY_ || mouseY > repeatRectY_ + repeatRectH_) {
        cancelRepeat();
    }
}

OnscreenKeypad::Event OnscreenKeypad::updateRepeat(float dt) noexcept {
    if (!repeatHeld_) return {};
    constexpr float kInitialDelay = 0.38f;
    constexpr float kRepeatInterval = 0.055f;
    repeatTimer_ += std::clamp(dt, 0.0f, 0.05f);
    if (!repeatStarted_) {
        if (repeatTimer_ < kInitialDelay) return {};
        repeatStarted_ = true;
        repeatTimer_ -= kInitialDelay;
    } else {
        if (repeatTimer_ < kRepeatInterval) return {};
        repeatTimer_ -= kRepeatInterval;
    }
    if (repeatAction_ == KeyAction::Backspace) {
        return Event{EventType::Backspace, '\0'};
    }
    if (repeatAction_ == KeyAction::Char) {
        return Event{EventType::Char, repeatChar_};
    }
    return {};
}

void OnscreenKeypad::cancelRepeat() noexcept {
    repeatHeld_ = false;
    repeatStarted_ = false;
    repeatTimer_ = 0.0f;
}

void OnscreenKeypad::drawToggleButton(
    eatsbits::ui::BatchRenderer2D& r,
    float x,
    float y,
    float w,
    float h,
    bool active,
    bool hovered,
    const ThemePalette& pal,
    bool numericIcon
) {
    const float bgR = active
        ? (pal.accentR * 0.30f + pal.woodR0 * 0.70f)
        : (pal.woodR0 + (hovered ? 0.11f : 0.04f));
    const float bgG = active
        ? (pal.accentG * 0.30f + pal.woodG0 * 0.70f)
        : (pal.woodG0 + (hovered ? 0.09f : 0.03f));
    const float bgB = active
        ? (pal.accentB * 0.30f + pal.woodB0 * 0.70f)
        : (pal.woodB0 + (hovered ? 0.07f : 0.02f));

    const float fgR = (active || hovered) ? pal.accentR : 0.85f;
    const float fgG = (active || hovered) ? pal.accentG : 0.82f;
    const float fgB = (active || hovered) ? pal.accentB : 0.76f;

    r.drawRoundedRect(x, y, w, h, 3.5f, bgR, bgG, bgB, 0.92f, 3);
    r.drawRoundedRectOutline(
        x, y, w, h, 3.5f,
        (active || hovered) ? pal.accentR : pal.trimR,
        (active || hovered) ? pal.accentG : pal.trimG,
        (active || hovered) ? pal.accentB : pal.trimB,
        (active || hovered) ? 0.95f : 0.50f, 1.0f, 3
    );

    if (numericIcon) {
        const float fontSize = std::clamp(h * 0.42f, 7.5f, 9.5f);
        const char* txt = "123";
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSize, txt);
        eatsbits::ui::glyph::drawVectorText(
            r, txt,
            x + (w - tw) * 0.5f,
            y + (h - fontSize) * 0.5f,
            fontSize, fgR, fgG, fgB, 0.98f
        );
        return;
    }

    // Miniature vector keyboard icon (two rows of keys + spacebar)
    const float iconW = std::min(w - 8.0f, 16.0f);
    const float iconH = std::min(h - 8.0f, 10.0f);
    const float ix = x + (w - iconW) * 0.5f;
    const float iy = y + (h - iconH) * 0.5f;

    const int cols = 4;
    const float kGap = 1.5f;
    const float kw = (iconW - static_cast<float>(cols - 1) * kGap) / static_cast<float>(cols);
    const float kh = (iconH - 2.0f * kGap) / 3.0f;

    for (int row = 0; row < 2; ++row) {
        const float ry = iy + static_cast<float>(row) * (kh + kGap);
        for (int col = 0; col < cols; ++col) {
            const float rx = ix + static_cast<float>(col) * (kw + kGap);
            r.drawRect(rx, ry, kw, kh, fgR, fgG, fgB, 0.92f);
        }
    }
    // Bottom spacebar
    const float spW = iconW * 0.62f;
    r.drawRect(ix + (iconW - spW) * 0.5f, iy + 2.0f * (kh + kGap), spW, kh, fgR, fgG, fgB, 0.95f);
}

} // namespace solengine
