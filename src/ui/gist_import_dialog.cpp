#include "solengine/ui/gist_import_dialog.hpp"
#include "solengine/i18n.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "solengine/audio_foley.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cctype>
#include <cmath>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

std::string trimAscii(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string truncateMiddle(const std::string& text, float maxWidth, float fontSize) {
    if (eatsbits::ui::glyph::getVectorTextWidth(fontSize, text.c_str()) <= maxWidth) {
        return text;
    }
    if (text.size() <= 10) return text;
    // Keep prefix and suffix so both domain/prefix and gist ID/filename stay legible
    size_t keep = text.size();
    while (keep > 8) {
        keep -= 2;
        size_t head = keep / 2;
        size_t tail = keep - head;
        std::string candidate = text.substr(0, head) + "..." + text.substr(text.size() - tail);
        if (eatsbits::ui::glyph::getVectorTextWidth(fontSize, candidate.c_str()) <= maxWidth) {
            return candidate;
        }
    }
    return text.substr(0, 6) + "...";
}

} // namespace

void GistImportDialog::open() {
    isOpen_ = true;
    inputFocused_ = true;
    cursorBlink_ = 0.0f;
    textEdit_.moveToEnd(inputText_);
    if (!busy_) {
        statusIsError_ = false;
        statusIsSuccess_ = false;
        statusText_.clear();
    }
}

void GistImportDialog::close() noexcept {
    isOpen_ = false;
    inputFocused_ = false;
    textEdit_.handleMouseUp();
#if defined(__EMSCRIPTEN__)
    EM_ASM({
        if (typeof window.closeMobileKeyboard === 'function') {
            window.closeMobileKeyboard();
        }
    });
#endif
}

void GistImportDialog::update(float dt) noexcept {
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);
    if (isOpen_) {
        openAnim_ = std::min(1.0f, openAnim_ + clampedDt / 0.16f);
    } else {
        openAnim_ = std::max(0.0f, openAnim_ - clampedDt / 0.12f);
        return;
    }
    cursorBlink_ += clampedDt;
    if (cursorBlink_ > 1.0f) cursorBlink_ -= 1.0f;
}

void GistImportDialog::setInputText(const std::string& text) {
    // Strip newlines/tabs from pasted text
    std::string cleaned;
    cleaned.reserve(text.size());
    for (char c : text) {
        if (c >= 32 && c < 127) cleaned.push_back(c);
    }
    inputText_ = trimAscii(cleaned);
    if (inputText_.size() > 512) inputText_.resize(512);
    textEdit_.moveToEnd(inputText_);
    statusIsError_ = false;
    statusIsSuccess_ = false;
    if (!busy_) statusText_.clear();
}

void GistImportDialog::setBusy(bool busy, const std::string& status) {
    busy_ = busy;
    statusIsError_ = false;
    statusIsSuccess_ = false;
    statusText_ = status;
}

void GistImportDialog::setError(const std::string& error) {
    busy_ = false;
    statusIsError_ = true;
    statusIsSuccess_ = false;
    statusText_ = error;
}

void GistImportDialog::setSuccess(const std::string& summary, const std::string& submittedInput) {
    busy_ = false;
    statusIsError_ = false;
    statusIsSuccess_ = true;
    statusText_ = summary;
    if (!submittedInput.empty()) {
        recordRecent(submittedInput);
    }
}

void GistImportDialog::recordRecent(const std::string& input) {
    const std::string trimmed = trimAscii(input);
    if (trimmed.empty()) return;
    recentInputs_.erase(
        std::remove(recentInputs_.begin(), recentInputs_.end(), trimmed),
        recentInputs_.end()
    );
    recentInputs_.insert(recentInputs_.begin(), trimmed);
    if (recentInputs_.size() > 4) {
        recentInputs_.resize(4);
    }
}

void GistImportDialog::triggerPaste(void* nativeWindow) {
#if defined(__EMSCRIPTEN__)
    (void)nativeWindow;
    EM_ASM({
        if (navigator.clipboard && navigator.clipboard.readText) {
            navigator.clipboard.readText().then(function(txt) {
                if (txt && typeof Module !== 'undefined' && Module.ccall) {
                    Module.ccall('solengine_set_gist_input', null, ['string'], [txt]);
                }
            }).catch(function() {
                if (typeof window.openMobileKeyboard === 'function') {
                    window.openMobileKeyboard('gist');
                }
            });
        }
    });
#else
    if (nativeWindow) {
        const char* clip = glfwGetClipboardString(static_cast<GLFWwindow*>(nativeWindow));
        if (clip && *clip) {
            setInputText(clip);
        }
    }
#endif
}

void GistImportDialog::submitCurrent(AudioFoleyEngine& foley) {
    if (busy_) return;
    const std::string trimmed = trimAscii(inputText_);
    if (trimmed.empty()) {
        setError("Enter a GitHub Gist ID or .eats URL first.");
        return;
    }
    foley.triggerSound(FoleySound::Flip, 0.72f);
    recordRecent(trimmed);
    setBusy(true, "Fetching from GitHub...");
    if (onSubmit) {
        onSubmit(trimmed);
    }
}

void GistImportDialog::render(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float mouseX,
    float mouseY,
    const ThemePalette& /*pal*/,
    float timeSec
) {
    if (!isOpen_ && openAnim_ <= 0.001f) return;
    if (!isOpen_) {
        mouseX = -1000.0f;
        mouseY = -1000.0f;
    }

    const auto& cpal = clockwork_ui::palette();

    const float animT = std::clamp(openAnim_, 0.0f, 1.0f);
    const float animInv = 1.0f - animT;
    const float animEase = 1.0f - animInv * animInv * animInv;

    // 1. Backdrop darkening
    r.drawRect(0.0f, 0.0f, screenW, screenH, 0.03f, 0.025f, 0.02f, 0.68f * animEase);

    eatsbits::ui::BatchRenderer2D::UiAnimScope uiAnim(
        r, 0.0f, (1.0f - animEase) * 14.0f, 0.94f + 0.06f * animEase,
        screenW * 0.5f, screenH * 0.5f, animEase
    );

    // 2. Responsive dialog sizing
    const float recentBlockH = recentInputs_.empty()
        ? 0.0f
        : (24.0f + static_cast<float>(recentInputs_.size()) * (recentRowH_ + 4.0f) + 6.0f);
    dialogW_ = std::clamp(screenW - 32.0f, 300.0f, 560.0f);
    dialogH_ = std::clamp(250.0f + recentBlockH, 250.0f, std::max(250.0f, screenH - 36.0f));
    dialogX_ = std::floor((screenW - dialogW_) * 0.5f);
    dialogY_ = std::floor((screenH - dialogH_) * 0.5f);

    // 3. Clockwork Chassis Frame
    clockwork_ui::drawChassisFrame(r, dialogX_, dialogY_, dialogW_, dialogH_, 10.0f, true, false, timeSec);

    // 4. Header bar
    const float headerH = 44.0f;
    r.drawRoundedRect(dialogX_, dialogY_, dialogW_, headerH, 10.0f,
                      cpal.chassisDarkR, cpal.chassisDarkG, cpal.chassisDarkB, 0.92f, 6);
    r.drawLine(dialogX_, dialogY_ + headerH, dialogX_ + dialogW_, dialogY_ + headerH,
               cpal.brassMidR, cpal.brassMidG, cpal.brassMidB, 0.75f, 1.2f);

    eatsbits::ui::glyph::drawVectorText(
        r, "IMPORT .EATS FROM GITHUB GIST / URL", dialogX_ + 18.0f, dialogY_ + 15.5f, 12.5f,
        cpal.furnaceCoreR, cpal.furnaceCoreG, cpal.furnaceCoreB, 1.0f
    );

    closeBtnSize_ = 26.0f;
    closeBtnX_ = dialogX_ + dialogW_ - closeBtnSize_ - 12.0f;
    closeBtnY_ = dialogY_ + (headerH - closeBtnSize_) * 0.5f;
    const bool closeHov = (mouseX >= closeBtnX_ && mouseX <= closeBtnX_ + closeBtnSize_ &&
                           mouseY >= closeBtnY_ && mouseY <= closeBtnY_ + closeBtnSize_);
    clockwork_ui::drawClockworkCloseButton(r, closeBtnX_, closeBtnY_, closeBtnSize_, closeHov, timeSec);

    // 5. Description
    const float padX = 20.0f;
    const float contentX = dialogX_ + padX;
    const float contentW = dialogW_ - padX * 2.0f;
    float curY = dialogY_ + headerH + 14.0f;

    eatsbits::ui::glyph::drawVectorText(
        r, "Paste a GitHub Gist ID, gist.github.com link, or raw .eats URL.",
        contentX, curY, 10.5f, 0.86f, 0.83f, 0.76f, 0.95f
    );
    curY += 16.0f;
    eatsbits::ui::glyph::drawVectorText(
        r, "Supports decks, themes, games, ambience, sounds, post-FX & bundles.",
        contentX, curY, 9.8f, 0.72f, 0.69f, 0.63f, 0.90f
    );
    curY += 22.0f;

    // 6. Text Input Box
    inputX_ = contentX;
    inputY_ = curY;
    inputW_ = contentW;
    inputH_ = 36.0f;

    r.drawRoundedRect(inputX_, inputY_, inputW_, inputH_, 5.0f,
                      0.07f, 0.065f, 0.055f, 0.96f, 4);
    r.drawRoundedRectOutline(
        inputX_, inputY_, inputW_, inputH_, 5.0f,
        inputFocused_ ? cpal.furnaceCoreR : cpal.brassMidR,
        inputFocused_ ? cpal.furnaceCoreG : cpal.brassMidG,
        inputFocused_ ? cpal.furnaceCoreB : cpal.brassMidB,
        inputFocused_ ? 0.95f : 0.65f,
        inputFocused_ ? 1.6f : 1.1f, 4
    );

    const float textFontSize = 11.5f;
    const float maxTextW = inputW_ - 20.0f;
    const float textOriginX = inputX_ + 10.0f;
    textEdit_.clamp(inputText_);
    if (inputText_.empty()) {
        visibleStartIdx_ = 0;
        eatsbits::ui::glyph::drawVectorText(
            r, "e.g. a1b2c3d4... or https://gist.github.com/user/id",
            textOriginX, inputY_ + (inputH_ - textFontSize) * 0.5f, textFontSize,
            0.55f, 0.52f, 0.46f, 0.85f
        );
    } else {
        // Keep caret inside the visible horizontal window
        if (textEdit_.caret < visibleStartIdx_) {
            visibleStartIdx_ = textEdit_.caret;
        }
        while (visibleStartIdx_ < textEdit_.caret) {
            const std::string span = inputText_.substr(visibleStartIdx_, textEdit_.caret - visibleStartIdx_);
            if (eatsbits::ui::glyph::getVectorTextWidth(textFontSize, span.c_str()) <= maxTextW) {
                break;
            }
            ++visibleStartIdx_;
        }
        while (visibleStartIdx_ > 0) {
            const std::string cand = inputText_.substr(visibleStartIdx_ - 1);
            if (eatsbits::ui::glyph::getVectorTextWidth(textFontSize, cand.c_str()) <= maxTextW) {
                --visibleStartIdx_;
            } else {
                break;
            }
        }

        // Trim trailing chars that exceed maxTextW
        std::string visible = inputText_.substr(visibleStartIdx_);
        while (visible.size() > 1 &&
               eatsbits::ui::glyph::getVectorTextWidth(textFontSize, visible.c_str()) > maxTextW) {
            visible.pop_back();
        }

        // Render selection highlight & caret relative to visibleStartIdx_
        TextEditState visEdit = textEdit_;
        visEdit.caret = (textEdit_.caret > visibleStartIdx_) ? std::min(textEdit_.caret - visibleStartIdx_, visible.size()) : 0;
        visEdit.selAnchor = (textEdit_.selAnchor > visibleStartIdx_) ? std::min(textEdit_.selAnchor - visibleStartIdx_, visible.size()) : 0;
        textEdit_.textOriginX = textOriginX;
        textEdit_.textFontSize = textFontSize;

        visEdit.renderSelection(
            r, visible, textOriginX, inputY_ + 7.0f, inputH_ - 14.0f, textFontSize,
            cpal.furnaceCoreR, cpal.furnaceCoreG, cpal.furnaceCoreB, textOriginX + maxTextW
        );
        eatsbits::ui::glyph::drawVectorText(
            r, visible.c_str(),
            textOriginX, inputY_ + (inputH_ - textFontSize) * 0.5f, textFontSize,
            0.96f, 0.93f, 0.86f, 1.0f
        );
        if (inputFocused_ && !busy_ && cursorBlink_ < 0.55f) {
            visEdit.renderCaret(
                r, visible, textOriginX, inputY_ + 7.0f, inputH_ - 14.0f, textFontSize,
                cpal.furnaceCoreR, cpal.furnaceCoreG, cpal.furnaceCoreB, textOriginX + maxTextW
            );
        }
    }
    if (inputText_.empty() && inputFocused_ && !busy_ && cursorBlink_ < 0.55f) {
        r.drawRect(textOriginX, inputY_ + 7.0f, 1.8f, inputH_ - 14.0f,
                   cpal.furnaceCoreR, cpal.furnaceCoreG, cpal.furnaceCoreB, 0.95f);
    }

    curY += inputH_ + 14.0f;

    // 7. Action Buttons Row: [PASTE] [CLEAR]      [LOAD .EATS]
    const float btnGap = 10.0f;
    pasteW_ = 88.0f;
    clearW_ = 82.0f;
    loadW_ = std::max(120.0f, contentW - pasteW_ - clearW_ - btnGap * 2.0f);
    pasteH_ = clearH_ = loadH_ = 32.0f;

    pasteX_ = contentX;
    pasteY_ = curY;
    clearX_ = pasteX_ + pasteW_ + btnGap;
    clearY_ = curY;
    loadX_ = clearX_ + clearW_ + btnGap;
    loadY_ = curY;

    const bool pasteHov = !busy_ && (mouseX >= pasteX_ && mouseX <= pasteX_ + pasteW_ &&
                                     mouseY >= pasteY_ && mouseY <= pasteY_ + pasteH_);
    const bool clearHov = !busy_ && !inputText_.empty() &&
                          (mouseX >= clearX_ && mouseX <= clearX_ + clearW_ &&
                           mouseY >= clearY_ && mouseY <= clearY_ + clearH_);
    const bool loadHov = !busy_ && (mouseX >= loadX_ && mouseX <= loadX_ + loadW_ &&
                                    mouseY >= loadY_ && mouseY <= loadY_ + loadH_);

    clockwork_ui::drawBrassButton(r, pasteX_, pasteY_, pasteW_, pasteH_, 4.0f, std::string(tr("seed.btn.paste", "PASTE")).c_str(), pasteHov, false, 10.5f);
    clockwork_ui::drawPewterButton(r, clearX_, clearY_, clearW_, clearH_, 4.0f, std::string(tr("common.clear", "CLEAR")).c_str(), clearHov, false, 10.5f);
    clockwork_ui::drawFurnaceButton(
        r, loadX_, loadY_, loadW_, loadH_, 4.0f,
        busy_ ? "FETCHING..." : "LOAD .EATS",
        loadHov, busy_, 11.0f
    );

    curY += loadH_ + 12.0f;

    // 8. Status / Error Banner
    if (!statusText_.empty()) {
        float sr = cpal.furnaceCoreR, sg = cpal.furnaceCoreG, sb = cpal.furnaceCoreB;
        if (statusIsError_) {
            sr = 0.96f; sg = 0.42f; sb = 0.36f;
        } else if (statusIsSuccess_) {
            sr = 0.54f; sg = 0.92f; sb = 0.62f;
        }
        std::string clipped = truncateMiddle(statusText_, contentW, 10.0f);
        eatsbits::ui::glyph::drawVectorText(r, clipped.c_str(), contentX, curY, 10.0f, sr, sg, sb, 1.0f);
    }

    // 9. Recent Gists (one-click re-fetch)
    if (!recentInputs_.empty()) {
        curY += 22.0f;
        r.drawLine(contentX, curY, contentX + contentW, curY,
                   cpal.brassDarkR, cpal.brassDarkG, cpal.brassDarkB, 0.55f, 1.0f);
        curY += 8.0f;
        eatsbits::ui::glyph::drawVectorText(
            r, "RECENT IMPORTS (CLICK TO RELOAD)", contentX, curY, 9.5f,
            cpal.brassBrightR, cpal.brassBrightG, cpal.brassBrightB, 0.90f
        );
        curY += 16.0f;
        recentStartY_ = curY;

        for (size_t i = 0; i < recentInputs_.size(); ++i) {
            const float ry = recentStartY_ + static_cast<float>(i) * (recentRowH_ + 4.0f);
            if (ry + recentRowH_ > dialogY_ + dialogH_ - 10.0f) break;
            const bool hov = !busy_ && (mouseX >= contentX && mouseX <= contentX + contentW &&
                                        mouseY >= ry && mouseY <= ry + recentRowH_);
            r.drawRoundedRect(contentX, ry, contentW, recentRowH_, 4.0f,
                              hov ? 0.22f : 0.14f, hov ? 0.19f : 0.13f, hov ? 0.14f : 0.10f, 0.92f, 4);
            r.drawRoundedRectOutline(contentX, ry, contentW, recentRowH_, 4.0f,
                                     hov ? cpal.furnaceCoreR : cpal.brassDarkR,
                                     hov ? cpal.furnaceCoreG : cpal.brassDarkG,
                                     hov ? cpal.furnaceCoreB : cpal.brassDarkB,
                                     hov ? 0.85f : 0.50f, 1.0f, 4);
            std::string label = truncateMiddle(recentInputs_[i], contentW - 20.0f, 10.0f);
            eatsbits::ui::glyph::drawVectorText(
                r, label.c_str(), contentX + 10.0f, ry + (recentRowH_ - 10.0f) * 0.5f, 10.0f,
                0.92f, 0.89f, 0.82f, 0.96f
            );
        }
    }
}

bool GistImportDialog::handleMouseButton(
    int button,
    int action,
    float mouseX,
    float mouseY,
    void* nativeWindow,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (button != 0) return true;
    if (action == 0) {
        textEdit_.handleMouseUp();
        return true;
    }
    if (action != 1) return true;

    // Click outside modal closes it (unless busy)
    if (mouseX < dialogX_ || mouseX > dialogX_ + dialogW_ ||
        mouseY < dialogY_ || mouseY > dialogY_ + dialogH_) {
        if (!busy_) close();
        return true;
    }

    // Close [X]
    if (mouseX >= closeBtnX_ && mouseX <= closeBtnX_ + closeBtnSize_ &&
        mouseY >= closeBtnY_ && mouseY <= closeBtnY_ + closeBtnSize_) {
        foley.triggerSound(FoleySound::Flip, 0.55f);
        close();
        return true;
    }

    // Input box click -> focus + caret/selection (+ open mobile keyboard on web when empty)
    if (mouseX >= inputX_ && mouseX <= inputX_ + inputW_ &&
        mouseY >= inputY_ && mouseY <= inputY_ + inputH_) {
        inputFocused_ = true;
        cursorBlink_ = 0.0f;
        if (!inputText_.empty()) {
            const std::string visible = inputText_.substr(std::min(visibleStartIdx_, inputText_.size()));
            textEdit_.handleMouseDown(visible, mouseX, false);
            textEdit_.caret = std::min(visibleStartIdx_ + textEdit_.caret, inputText_.size());
            textEdit_.selAnchor = std::min(visibleStartIdx_ + textEdit_.selAnchor, inputText_.size());
        } else {
#if defined(__EMSCRIPTEN__)
            EM_ASM({
                if (typeof window.openMobileKeyboard === 'function') {
                    window.openMobileKeyboard('gist');
                }
            });
#endif
        }
        return true;
    }

    // Paste button
    if (!busy_ && mouseX >= pasteX_ && mouseX <= pasteX_ + pasteW_ &&
        mouseY >= pasteY_ && mouseY <= pasteY_ + pasteH_) {
        foley.triggerSound(FoleySound::Flip, 0.60f);
        triggerPaste(nativeWindow);
        return true;
    }

    // Clear button
    if (!busy_ && mouseX >= clearX_ && mouseX <= clearX_ + clearW_ &&
        mouseY >= clearY_ && mouseY <= clearY_ + clearH_) {
        foley.triggerSound(FoleySound::Flip, 0.55f);
        inputText_.clear();
        textEdit_.moveToEnd(inputText_);
        visibleStartIdx_ = 0;
        statusText_.clear();
        statusIsError_ = false;
        statusIsSuccess_ = false;
        inputFocused_ = true;
        return true;
    }

    // Load button
    if (!busy_ && mouseX >= loadX_ && mouseX <= loadX_ + loadW_ &&
        mouseY >= loadY_ && mouseY <= loadY_ + loadH_) {
        submitCurrent(foley);
        return true;
    }

    // Recent imports rows
    if (!busy_ && !recentInputs_.empty()) {
        const float contentX = dialogX_ + 20.0f;
        const float contentW = dialogW_ - 40.0f;
        for (size_t i = 0; i < recentInputs_.size(); ++i) {
            const float ry = recentStartY_ + static_cast<float>(i) * (recentRowH_ + 4.0f);
            if (mouseX >= contentX && mouseX <= contentX + contentW &&
                mouseY >= ry && mouseY <= ry + recentRowH_) {
                inputText_ = recentInputs_[i];
                submitCurrent(foley);
                return true;
            }
        }
    }

    return true;
}

void GistImportDialog::handleMouseMove(float mouseX, float mouseY) {
    (void)mouseY;
    if (!isOpen_ || !textEdit_.dragging) return;
    const std::string visible = inputText_.substr(std::min(visibleStartIdx_, inputText_.size()));
    const size_t localIdx = textEdit_.hitTestIndex(visible, textEdit_.textFontSize, textEdit_.textOriginX, mouseX);
    const size_t globalIdx = std::min(visibleStartIdx_ + localIdx, inputText_.size());
    if (globalIdx != textEdit_.caret) {
        textEdit_.caret = globalIdx;
        cursorBlink_ = 0.0f;
    }
}

bool GistImportDialog::handleKey(
    int key,
    int action,
    int mods,
    void* nativeWindow,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return true;

    if (key == GLFW_KEY_ESCAPE) {
        if (!busy_) close();
        return true;
    }

    if (busy_) return true;

    if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER) {
        submitCurrent(foley);
        return true;
    }

    // Ctrl+V / Cmd+V paste (uses async web clipboard on Emscripten, GLFW clipboard on native)
    if (key == GLFW_KEY_V && (mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER))) {
        triggerPaste(nativeWindow);
        return true;
    }

    const auto editRes = textEdit_.handleEditKey(inputText_, key, mods, 512, true, false);
    if (editRes.handled) {
        if (editRes.cursorMoved || editRes.textChanged) {
            cursorBlink_ = 0.0f;
        }
        return true;
    }

    return true;
}

bool GistImportDialog::handleChar(unsigned int codepoint) {
    if (!isOpen_) return false;
    if (busy_ || !inputFocused_) return true;
    if (codepoint >= 32 && codepoint < 127) {
        if (textEdit_.insertChar(inputText_, static_cast<char>(codepoint), 512)) {
            cursorBlink_ = 0.0f;
        }
    }
    return true;
}

} // namespace solengine
