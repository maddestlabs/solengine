#ifndef SOLENGINE_GIST_IMPORT_DIALOG_HPP
#define SOLENGINE_GIST_IMPORT_DIALOG_HPP

#include "eatsbits/ui/batch_renderer_2d.hpp"
#include "solengine/solitaire_types.hpp"
#include "solengine/ui/text_edit_state.hpp"
#include <functional>
#include <string>
#include <vector>

namespace solengine {

class AudioFoleyEngine;
struct ThemePalette;

/**
 * Unified Clockwork-styled modal dialog for importing .eats content from a
 * GitHub Gist ID, gist.github.com URL, or direct raw .eats URL.
 * Identical UI on Web and Native; delegates actual HTTPS fetching via onSubmit.
 */
class GistImportDialog {
public:
    GistImportDialog() = default;
    ~GistImportDialog() = default;

    void open();
    void close() noexcept;
    void update(float dt) noexcept;

    [[nodiscard]] bool isOpen() const noexcept { return isOpen_; }
    [[nodiscard]] bool isVisible() const noexcept { return isOpen_ || openAnim_ > 0.001f; }
    [[nodiscard]] bool isBusy() const noexcept { return busy_; }

    void setInputText(const std::string& text);
    void setBusy(bool busy, const std::string& status = "");
    void setError(const std::string& error);
    void setSuccess(const std::string& summary, const std::string& submittedInput = "");

    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float screenW,
        float screenH,
        float mouseX,
        float mouseY,
        const ThemePalette& pal,
        float timeSec = 0.0f
    );

    bool handleMouseButton(
        int button,
        int action,
        float mouseX,
        float mouseY,
        void* nativeWindow,
        AudioFoleyEngine& foley
    );

    void handleMouseMove(float mouseX, float mouseY);

    bool handleKey(
        int key,
        int action,
        int mods,
        void* nativeWindow,
        AudioFoleyEngine& foley
    );

    bool handleChar(unsigned int codepoint);

    /// Invoked when the user submits a Gist ID or URL (via Load button, Enter, or Recent click).
    std::function<void(const std::string& input)> onSubmit;

private:
    void triggerPaste(void* nativeWindow);
    void submitCurrent(AudioFoleyEngine& foley);
    void recordRecent(const std::string& input);

    bool isOpen_{false};
    float openAnim_{0.0f};
    bool busy_{false};
    bool inputFocused_{true};
    float cursorBlink_{0.0f};

    std::string inputText_;
    TextEditState textEdit_{};
    size_t visibleStartIdx_{0};
    std::string statusText_;
    bool statusIsError_{false};
    bool statusIsSuccess_{false};

    std::vector<std::string> recentInputs_;

    // Cached layout bounds for hit testing
    float dialogX_{0.0f};
    float dialogY_{0.0f};
    float dialogW_{540.0f};
    float dialogH_{320.0f};
    float inputX_{0.0f}, inputY_{0.0f}, inputW_{0.0f}, inputH_{34.0f};
    float pasteX_{0.0f}, pasteY_{0.0f}, pasteW_{0.0f}, pasteH_{30.0f};
    float clearX_{0.0f}, clearY_{0.0f}, clearW_{0.0f}, clearH_{30.0f};
    float loadX_{0.0f}, loadY_{0.0f}, loadW_{0.0f}, loadH_{30.0f};
    float recentStartY_{0.0f};
    float recentRowH_{28.0f};
    float closeBtnX_{0.0f}, closeBtnY_{0.0f}, closeBtnSize_{28.0f};
};

} // namespace solengine

#endif // SOLENGINE_GIST_IMPORT_DIALOG_HPP
