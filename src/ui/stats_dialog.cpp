#include "solengine/ui/stats_dialog.hpp"
#include "solengine/i18n.hpp"
#include "solengine/ui/chart_widgets.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "solengine/ui/vector_icon_renderer.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/table_renderer.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace solengine {

namespace {

std::string formatDuration(float sec) {
    if (sec <= 0.0f) return "--:--";
    const int total = static_cast<int>(std::round(sec));
    const int hrs = total / 3600;
    const int mins = (total % 3600) / 60;
    const int secs = total % 60;
    char buf[32];
    if (hrs > 0) {
        std::snprintf(buf, sizeof(buf), "%dh %02dm", hrs, mins);
    } else {
        std::snprintf(buf, sizeof(buf), "%d:%02d", mins, secs);
    }
    return std::string(buf);
}

std::string formatPercent(float pct) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%.1f%%", pct);
    return std::string(buf);
}

std::string formatShortDate(int64_t ts) {
    if (ts <= 0) return "--";
    std::time_t t = static_cast<std::time_t>(ts);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%02d/%02d/%02d", tmBuf.tm_mon + 1, tmBuf.tm_mday, (tmBuf.tm_year + 1900) % 100);
    return std::string(buf);
}

std::string truncateText(const std::string& s, size_t maxChars) {
    // Count UTF-8 codepoints and truncate cleanly on codepoint boundaries
    size_t cpCount = 0;
    size_t bytePos = 0;
    size_t cutByte = 0;
    const size_t targetCps = (maxChars > 3) ? (maxChars - 2) : maxChars;
    while (bytePos < s.size()) {
        if (cpCount == targetCps) cutByte = bytePos;
        unsigned char c = static_cast<unsigned char>(s[bytePos]);
        size_t step = 1;
        if ((c & 0xE0u) == 0xC0u) step = 2;
        else if ((c & 0xF0u) == 0xE0u) step = 3;
        else if ((c & 0xF8u) == 0xF0u) step = 4;
        bytePos = std::min(s.size(), bytePos + step);
        ++cpCount;
    }
    if (cpCount <= maxChars) return s;
    if (maxChars <= 3) return s.substr(0, cutByte);
    return s.substr(0, cutByte) + "..";
}

void drawKpiCard(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::string& label,
    const std::string& primary,
    const std::string& secondary,
    float accentR, float accentG, float accentB,
    vector_icon::HudMicroIcon icon
) {
    const auto& cPal = clockwork_ui::palette();
    r.drawRoundedRect(x, y, w, h, 5.0f, 0.09f, 0.085f, 0.075f, 0.96f, 4);
    r.drawRoundedRectOutline(x, y, w, h, 5.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.70f, 1.0f, 4);
    // Top accent bar
    r.drawRect(x + 6.0f, y + 2.0f, std::max(8.0f, w - 12.0f), 2.0f, accentR, accentG, accentB, 0.75f);

    // Top-right visual KPI glyph
    vector_icon::drawHudMicroIcon(r, icon, x + w - 16.0f, y + 17.0f, 6.8f, accentR, accentG, accentB, 0.82f);

    eatsbits::ui::glyph::drawVectorText(
        r, label, x + 10.0f, y + 9.0f, 9.0f,
        cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.72f
    );
    eatsbits::ui::glyph::drawVectorText(
        r, primary, x + 10.0f, y + 24.0f, 15.5f,
        cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 1.0f
    );
    if (!secondary.empty()) {
        eatsbits::ui::glyph::drawVectorText(
            r, secondary, x + 10.0f, y + h - 16.0f, 9.0f,
            accentR, accentG, accentB, 0.90f
        );
    }
}

void drawTogglePill(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::string& label,
    bool active, bool hovered
) {
    const auto& cPal = clockwork_ui::palette();
    if (active) {
        r.drawRoundedRectGradient(x, y, w, h, 4.0f,
                                  cPal.brassMidR * 0.65f, cPal.brassMidG * 0.65f, cPal.brassMidB * 0.65f,
                                  cPal.brassDarkR * 0.65f, cPal.brassDarkG * 0.65f, cPal.brassDarkB * 0.65f,
                                  0.95f, 3);
        r.drawRoundedRectOutline(x, y, w, h, 4.0f, cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB, 0.95f, 1.2f, 3);
    } else {
        r.drawRoundedRect(x, y, w, h, 4.0f,
                          hovered ? 0.16f : 0.11f, hovered ? 0.15f : 0.10f, hovered ? 0.13f : 0.09f, 0.95f, 3);
        r.drawRoundedRectOutline(x, y, w, h, 4.0f,
                                 hovered ? cPal.brassBrightR : cPal.brassDarkR,
                                 hovered ? cPal.brassBrightG : cPal.brassDarkG,
                                 hovered ? cPal.brassBrightB : cPal.brassDarkB, 0.75f, 1.0f, 3);
    }
    const float fontSize = 9.5f;
    const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSize, label);
    eatsbits::ui::glyph::drawVectorText(
        r, label, x + (w - tw) * 0.5f, y + (h - fontSize) * 0.5f, fontSize,
        active ? cPal.brassHighlightR : cPal.dialParchmentR,
        active ? cPal.brassHighlightG : cPal.dialParchmentG,
        active ? cPal.brassHighlightB : cPal.dialParchmentB,
        active ? 1.0f : 0.85f
    );
}

} // namespace

void StatsDialog::open(const std::string& currentGameId, const std::string& currentGameName) {
    StatsManager::instance().ensureLoaded();
    currentGameId_ = currentGameId;
    currentGameName_ = !currentGameName.empty() ? currentGameName : currentGameId;
    isOpen_ = true;
    statusToastTimer_ = 0.0f;
    statusToastText_.clear();
    listScroller_.reset(0.0f);
    rebuildScopeList();
    scopeIndex_ = 0u;
    invalidateCache();
}

void StatsDialog::rebuildScopeList() {
    scopes_.clear();
    if (!currentGameId_.empty()) {
        scopes_.emplace_back(currentGameId_, currentGameName_);
    }
    scopes_.emplace_back("", "ALL GAMES");

    const auto played = StatsManager::instance().listPlayedGames(false);
    for (const auto& [gid, gname] : played) {
        if (gid == currentGameId_ || gid.empty()) continue;
        scopes_.emplace_back(gid, gname);
    }
    if (scopeIndex_ >= scopes_.size()) {
        scopeIndex_ = 0u;
    }
}

void StatsDialog::ensureCacheValid() {
    auto& mgr = StatsManager::instance();
    const uint64_t rev = mgr.revision();
    if (cacheRevision_ == rev) return;
    cacheRevision_ = rev;

    if (scopes_.empty()) rebuildScopeList();
    StatsQueryOptions opts;
    opts.gameId = (scopeIndex_ < scopes_.size()) ? scopes_[scopeIndex_].first : "";
    opts.sessionOnly = sessionOnly_;
    opts.puristOnly = puristOnly_;

    cachedSummary_ = mgr.computeSummary(opts);
    if (!opts.gameId.empty() && scopeIndex_ < scopes_.size() && !scopes_[scopeIndex_].second.empty()) {
        cachedSummary_.gameName = scopes_[scopeIndex_].second;
    }

    cachedHistory_ = mgr.queryHistory(opts, true);

    switch (recordBoard_) {
        case RecordBoard::FastestWins: cachedRecords_ = mgr.queryTopFastestWins(opts, 10); break;
        case RecordBoard::FewestMoves: cachedRecords_ = mgr.queryTopFewestMoves(opts, 10); break;
        case RecordBoard::HighScore:   cachedRecords_ = mgr.queryTopScores(opts, 10); break;
    }

    // Build chronological series for graphs
    const auto chrono = mgr.queryHistory(opts, false);
    cachedGraphValues_.clear();
    cachedGraphMA_.clear();
    cachedHistValues_.clear();

    uint32_t cumWins = 0u;
    uint32_t cumPlayed = 0u;
    for (const auto& rec : chrono) {
        ++cumPlayed;
        if (rec.isWin()) ++cumWins;

        switch (graphMetric_) {
            case GraphMetric::WinRate: {
                const float wr = 100.0f * static_cast<float>(cumWins) / static_cast<float>(cumPlayed);
                cachedGraphValues_.push_back(wr);
                // Histogram shows rolling 10-game win rate buckets or single-game outcome (0 / 100)
                cachedHistValues_.push_back(wr);
                break;
            }
            case GraphMetric::Moves:
                if (rec.isWin() && rec.moves > 0u) {
                    cachedGraphValues_.push_back(static_cast<float>(rec.moves));
                    cachedHistValues_.push_back(static_cast<float>(rec.moves));
                }
                break;
            case GraphMetric::Time:
                if (rec.isWin() && rec.durationSec > 0.0f) {
                    cachedGraphValues_.push_back(rec.durationSec);
                    cachedHistValues_.push_back(rec.durationSec);
                }
                break;
            case GraphMetric::Score:
                cachedGraphValues_.push_back(static_cast<float>(rec.score));
                cachedHistValues_.push_back(static_cast<float>(rec.score));
                break;
        }
    }

    // 5-point trailing moving average
    const size_t n = cachedGraphValues_.size();
    cachedGraphMA_.reserve(n);
    constexpr size_t kWindow = 5u;
    float winSum = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        winSum += cachedGraphValues_[i];
        if (i >= kWindow) winSum -= cachedGraphValues_[i - kWindow];
        const size_t denom = std::min(i + 1u, kWindow);
        cachedGraphMA_.push_back(winSum / static_cast<float>(denom));
    }
}

void StatsDialog::update(float dt) noexcept {
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);
    if (isOpen_) {
        openAnim_ = std::min(1.0f, openAnim_ + clampedDt / 0.16f);
    } else {
        openAnim_ = std::max(0.0f, openAnim_ - clampedDt / 0.12f);
        return;
    }
    listScroller_.update(clampedDt);
    if (statusToastTimer_ > 0.0f) {
        statusToastTimer_ = std::max(0.0f, statusToastTimer_ - clampedDt);
    }
}

bool StatsDialog::handleScroll(float yoffset) {
    if (!isOpen_) return false;
    if (activeTab_ == Tab::Records || activeTab_ == Tab::History) {
        listScroller_.handleWheel(yoffset, 38.0f);
    }
    return true;
}

bool StatsDialog::handleMouseMove(float mouseX, float mouseY) {
    if (!isOpen_) return false;
    if (activeTab_ == Tab::Records || activeTab_ == Tab::History) {
        listScroller_.moveDrag(mouseX, mouseY);
    }
    return true;
}

bool StatsDialog::handleKey(int key, int action, int /*mods*/, AudioFoleyEngine& foley) {
    if (!isOpen_) return false;
    if (action != GLFW_PRESS) return true;

    if (key == GLFW_KEY_ESCAPE) {
        foley.triggerSound(SoundHandles::UiClose, 0.45f);
        close();
        return true;
    }
    if (key == GLFW_KEY_1) { activeTab_ = Tab::Overview; listScroller_.reset(0.0f); return true; }
    if (key == GLFW_KEY_2) { activeTab_ = Tab::Graphs;   listScroller_.reset(0.0f); return true; }
    if (key == GLFW_KEY_3) { activeTab_ = Tab::Records;  listScroller_.reset(0.0f); return true; }
    if (key == GLFW_KEY_4) { activeTab_ = Tab::History;  listScroller_.reset(0.0f); return true; }
    if (key == GLFW_KEY_LEFT && !scopes_.empty()) {
        scopeIndex_ = (scopeIndex_ + scopes_.size() - 1u) % scopes_.size();
        invalidateCache();
        listScroller_.reset(0.0f);
        return true;
    }
    if (key == GLFW_KEY_RIGHT && !scopes_.empty()) {
        scopeIndex_ = (scopeIndex_ + 1u) % scopes_.size();
        invalidateCache();
        listScroller_.reset(0.0f);
        return true;
    }
    return true;
}

bool StatsDialog::handleMouseButton(
    int button,
    int action,
    float mouseX,
    float mouseY,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    if (button != GLFW_MOUSE_BUTTON_LEFT) return true;

    if (action == GLFW_RELEASE) {
        if (activeTab_ == Tab::Records || activeTab_ == Tab::History) {
            const bool wasDragging = listScroller_.endDrag();
            if (wasDragging) return true;
        }
        return true;
    }

    if (action != GLFW_PRESS) return true;

    // Click outside closes dialog
    if (!dialogRect_.contains(mouseX, mouseY) || closeBtnRect_.contains(mouseX, mouseY)) {
        foley.triggerSound(SoundHandles::UiClose, 0.45f);
        close();
        return true;
    }

    // Scope arrows
    if (scopePrevRect_.contains(mouseX, mouseY) && !scopes_.empty()) {
        scopeIndex_ = (scopeIndex_ + scopes_.size() - 1u) % scopes_.size();
        invalidateCache();
        listScroller_.reset(0.0f);
        foley.triggerSound(SoundHandles::UiTab, 0.4f);
        return true;
    }
    if (scopeNextRect_.contains(mouseX, mouseY) && !scopes_.empty()) {
        scopeIndex_ = (scopeIndex_ + 1u) % scopes_.size();
        invalidateCache();
        listScroller_.reset(0.0f);
        foley.triggerSound(SoundHandles::UiTab, 0.4f);
        return true;
    }

    // Filters
    if (sessionToggleRect_.contains(mouseX, mouseY)) {
        sessionOnly_ = !sessionOnly_;
        invalidateCache();
        listScroller_.reset(0.0f);
        foley.triggerSound(SoundHandles::UiTab, 0.4f);
        return true;
    }
    if (puristToggleRect_.contains(mouseX, mouseY)) {
        puristOnly_ = !puristOnly_;
        invalidateCache();
        listScroller_.reset(0.0f);
        foley.triggerSound(SoundHandles::UiTab, 0.4f);
        return true;
    }

    // Export / Import
    if (exportBtnRect_.contains(mouseX, mouseY)) {
        std::string msg;
        StatsManager::instance().triggerExport(&msg);
        statusToastText_ = msg;
        statusToastTimer_ = 3.2f;
        foley.triggerSound(SoundHandles::UiConfirm, 0.5f);
        return true;
    }
#if defined(__EMSCRIPTEN__)
    if (importBtnRect_.contains(mouseX, mouseY)) {
        StatsManager::instance().triggerWebImport();
        statusToastText_ = std::string(tr("stats.toast.select_import", "SELECT STATS JSON TO IMPORT"));
        statusToastTimer_ = 3.0f;
        foley.triggerSound(SoundHandles::UiCancel, 0.45f);
        return true;
    }
#endif

    // Main Tabs
    for (int i = 0; i < 4; ++i) {
        if (tabRects_[i].contains(mouseX, mouseY)) {
            activeTab_ = static_cast<Tab>(i);
            listScroller_.reset(0.0f);
            foley.triggerSound(SoundHandles::UiTab, 0.45f);
            return true;
        }
    }

    // Sub-selector pills (Graphs metrics or Records boards)
    if (activeTab_ == Tab::Graphs) {
        for (int i = 0; i < 4; ++i) {
            if (subPillRects_[i].contains(mouseX, mouseY)) {
                graphMetric_ = static_cast<GraphMetric>(i);
                invalidateCache();
                foley.triggerSound(SoundHandles::UiClick, 0.4f);
                return true;
            }
        }
    } else if (activeTab_ == Tab::Records) {
        for (int i = 0; i < 3; ++i) {
            if (subPillRects_[i].contains(mouseX, mouseY)) {
                recordBoard_ = static_cast<RecordBoard>(i);
                invalidateCache();
                listScroller_.reset(0.0f);
                foley.triggerSound(FoleySound::Snap, 0.4f);
                return true;
            }
        }
    }

    // Play Seed row buttons in Records / History
    if (activeTab_ == Tab::Records || activeTab_ == Tab::History) {
        for (const auto& hit : rowPlayHits_) {
            if (hit.rect.contains(mouseX, mouseY)) {
                foley.triggerSound(FoleySound::Shuffle, 0.8f);
                if (onReplaySeed) {
                    onReplaySeed(hit.seed, hit.layoutSeed, hit.gameId);
                }
                close();
                return true;
            }
        }
        if (listViewRect_.contains(mouseX, mouseY)) {
            listScroller_.beginDrag(mouseX, mouseY);
        }
    }

    return true;
}

void StatsDialog::render(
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
    ensureCacheValid();
    rowPlayHits_.clear();
    for (auto& sp : subPillRects_) sp = Rect{};

    const auto& cPal = clockwork_ui::palette();

    const float animT = std::clamp(openAnim_, 0.0f, 1.0f);
    const float animInv = 1.0f - animT;
    const float animEase = 1.0f - animInv * animInv * animInv;

    // Backdrop dim
    r.drawRect(0.0f, 0.0f, screenW, screenH, 0.02f, 0.02f, 0.02f, 0.74f * animEase);

    eatsbits::ui::BatchRenderer2D::UiAnimScope uiAnim(
        r, 0.0f, (1.0f - animEase) * 14.0f, 0.94f + 0.06f * animEase,
        screenW * 0.5f, screenH * 0.5f, animEase
    );

    // Responsive dialog bounds
    const float dlgW = std::min(840.0f, screenW - 24.0f);
    const float dlgH = std::min(590.0f, screenH - 24.0f);
    const float dlgX = std::floor((screenW - dlgW) * 0.5f);
    const float dlgY = std::floor((screenH - dlgH) * 0.5f);
    dialogRect_ = {dlgX, dlgY, dlgW, dlgH};

    // Chassis frame
    clockwork_ui::drawChassisFrame(r, dlgX, dlgY, dlgW, dlgH, 8.0f, true, false, timeSec);

    // Header
    const float headerH = 46.0f;
    r.drawRoundedRectGradient(
        dlgX + 4.0f, dlgY + 4.0f, dlgW - 8.0f, headerH, 6.0f,
        cPal.chassisDarkR + 0.05f, cPal.chassisDarkG + 0.05f, cPal.chassisDarkB + 0.04f,
        cPal.chassisDarkR, cPal.chassisDarkG, cPal.chassisDarkB,
        0.98f, 4
    );
    r.drawLine(dlgX + 4.0f, dlgY + 4.0f + headerH, dlgX + dlgW - 4.0f, dlgY + 4.0f + headerH,
               cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB, 0.5f, 1.2f);
    clockwork_ui::drawPipe(r, dlgX + 14.0f, dlgY + 10.0f, dlgX + dlgW - 14.0f, dlgY + 10.0f, 5.0f, true, true);

    eatsbits::ui::glyph::drawVectorText(
        r, tr("stats.title", "ANALYTICAL LEDGER & STATISTICS"), dlgX + 24.0f, dlgY + 15.0f, 13.5f,
        cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 1.0f
    );
    const std::string scopeGameId = (scopeIndex_ < scopes_.size()) ? scopes_[scopeIndex_].first : "";
    const std::string scopeLabel = scopeGameId.empty()
        ? std::string(tr("stats.scope.all_games", "ALL GAMES"))
        : std::string(I18n::instance().trGameName(scopeGameId, scopes_[scopeIndex_].second));
    const std::string_view timeTag = sessionOnly_
        ? tr("stats.filter.session", "SESSION")
        : tr("stats.filter.all_time", "ALL TIME");
    std::string sub = trf("stats.scope_prefix", "SCOPE: {0}", {scopeLabel}) + "  [" + std::string(timeTag) + "]";
    if (puristOnly_) {
        sub += "  [" + std::string(tr("stats.purist", "PURIST")) + "]";
    }
    eatsbits::ui::glyph::drawVectorText(
        r, sub, dlgX + 24.0f, dlgY + 31.0f, 9.5f,
        cPal.furnaceAmberR, cPal.furnaceAmberG, cPal.furnaceAmberB, 0.92f
    );

    // Close button
    const float closeSz = 26.0f;
    closeBtnRect_ = {dlgX + dlgW - closeSz - 12.0f, dlgY + 10.0f, closeSz, closeSz};
    clockwork_ui::drawClockworkCloseButton(
        r, closeBtnRect_.x, closeBtnRect_.y, closeSz, closeBtnRect_.contains(mouseX, mouseY), timeSec
    );

    const float padX = 20.0f;
    const float contentX = dlgX + padX;
    const float contentW = dlgW - padX * 2.0f;
    float curY = dlgY + headerH + 14.0f;

    // Scope & Filter Control Bar
    const float barH = 28.0f;
    const float arrowW = 24.0f;
    const float scopeBoxW = std::min(220.0f, contentW * 0.34f);

    scopePrevRect_ = {contentX, curY, arrowW, barH};
    drawTogglePill(r, scopePrevRect_.x, scopePrevRect_.y, arrowW, barH, "<", false, scopePrevRect_.contains(mouseX, mouseY));

    const float scopeTextX = contentX + arrowW + 4.0f;
    r.drawRoundedRect(scopeTextX, curY, scopeBoxW, barH, 4.0f, 0.08f, 0.075f, 0.065f, 0.96f, 3);
    r.drawRoundedRectOutline(scopeTextX, curY, scopeBoxW, barH, 4.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.75f, 1.0f, 3);
    const SolitaireGameDef* scopeDef = !scopeGameId.empty() ? GameRegistry::instance().findById(scopeGameId) : nullptr;
    if (scopeDef) {
        vector_icon::drawGameLayoutIcon(
            r, *scopeDef,
            scopeTextX + 5.0f, curY + 4.0f, 26.0f, barH - 8.0f,
            cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB,
            cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB,
            1.0f, false
        );
        const std::string truncScope = truncateText(scopeLabel, 17);
        eatsbits::ui::glyph::drawVectorText(
            r, truncScope, scopeTextX + 36.0f, curY + 9.0f, 10.0f,
            cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 1.0f
        );
    } else {
        const std::string truncScope = truncateText(scopeLabel, 20);
        const float stw = eatsbits::ui::glyph::getVectorTextWidth(10.0f, truncScope);
        eatsbits::ui::glyph::drawVectorText(
            r, truncScope, scopeTextX + (scopeBoxW - stw) * 0.5f, curY + 9.0f, 10.0f,
            cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 1.0f
        );
    }

    scopeNextRect_ = {scopeTextX + scopeBoxW + 4.0f, curY, arrowW, barH};
    drawTogglePill(r, scopeNextRect_.x, scopeNextRect_.y, arrowW, barH, ">", false, scopeNextRect_.contains(mouseX, mouseY));

    // Right-aligned filter & export controls
    float rightX = contentX + contentW;
    const float btnGap = 6.0f;

    const float expW = 68.0f;
    rightX -= expW;
    exportBtnRect_ = {rightX, curY, expW, barH};
    drawTogglePill(r, exportBtnRect_.x, exportBtnRect_.y, expW, barH, std::string(tr("stats.btn.export", "EXPORT")), false, exportBtnRect_.contains(mouseX, mouseY));

#if defined(__EMSCRIPTEN__)
    const float impW = 68.0f;
    rightX -= (impW + btnGap);
    importBtnRect_ = {rightX, curY, impW, barH};
    drawTogglePill(r, importBtnRect_.x, importBtnRect_.y, impW, barH, std::string(tr("stats.btn.import", "IMPORT")), false, importBtnRect_.contains(mouseX, mouseY));
#else
    importBtnRect_ = Rect{};
#endif

    const float purW = 78.0f;
    rightX -= (purW + btnGap);
    puristToggleRect_ = {rightX, curY, purW, barH};
    drawTogglePill(r, puristToggleRect_.x, puristToggleRect_.y, purW, barH,
                   std::string(puristOnly_ ? tr("stats.purist", "PURIST") : tr("stats.filter.all_deals", "ALL DEALS")),
                   puristOnly_, puristToggleRect_.contains(mouseX, mouseY));

    const float sesW = 82.0f;
    rightX -= (sesW + btnGap);
    sessionToggleRect_ = {rightX, curY, sesW, barH};
    drawTogglePill(r, sessionToggleRect_.x, sessionToggleRect_.y, sesW, barH,
                   std::string(sessionOnly_ ? tr("stats.filter.session", "SESSION") : tr("stats.filter.all_time", "ALL TIME")),
                   sessionOnly_, sessionToggleRect_.contains(mouseX, mouseY));

    curY += barH + 10.0f;

    // 4 Main Tabs
    const std::string tabNames[4] = {
        std::string(tr("stats.tab.overview", "OVERVIEW")),
        std::string(tr("stats.tab.graphs", "GRAPHS")),
        std::string(tr("stats.tab.records", "TOP RECORDS")),
        std::string(tr("stats.tab.history", "HISTORY"))
    };
    const float tabH = 30.0f;
    const float tabGap = 6.0f;
    const float tabW = (contentW - tabGap * 3.0f) * 0.25f;
    for (int i = 0; i < 4; ++i) {
        tabRects_[i] = {contentX + static_cast<float>(i) * (tabW + tabGap), curY, tabW, tabH};
        const bool act = (static_cast<int>(activeTab_) == i);
        drawTogglePill(r, tabRects_[i].x, tabRects_[i].y, tabW, tabH, tabNames[i], act, tabRects_[i].contains(mouseX, mouseY));
    }
    curY += tabH + 12.0f;

    // Tab Body Area
    const float footerH = (statusToastTimer_ > 0.0f) ? 22.0f : 12.0f;
    const float bodyH = std::max(120.0f, (dlgY + dlgH - footerH) - curY);

    switch (activeTab_) {
        case Tab::Overview: renderOverviewTab(r, contentX, curY, contentW, bodyH, mouseX, mouseY); break;
        case Tab::Graphs:   renderGraphsTab(r, contentX, curY, contentW, bodyH, mouseX, mouseY); break;
        case Tab::Records:  renderRecordsTab(r, contentX, curY, contentW, bodyH, mouseX, mouseY); break;
        case Tab::History:  renderHistoryTab(r, contentX, curY, contentW, bodyH, mouseX, mouseY); break;
    }

    if (statusToastTimer_ > 0.0f && !statusToastText_.empty()) {
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(9.5f, statusToastText_);
        eatsbits::ui::glyph::drawVectorText(
            r, statusToastText_, dlgX + (dlgW - tw) * 0.5f, dlgY + dlgH - 19.0f, 9.5f,
            cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB,
            std::min(1.0f, statusToastTimer_)
        );
    }
}

void StatsDialog::renderOverviewTab(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    float /*mouseX*/, float /*mouseY*/
) {
    const auto& cPal = clockwork_ui::palette();
    const auto& s = cachedSummary_;

    const float sparkH = 68.0f;
    const float topH = std::max(160.0f, h - sparkH - 12.0f);
    const float leftW = std::min(220.0f, w * 0.30f);
    const float rightX = x + leftW + 12.0f;
    const float rightW = std::max(120.0f, w - leftW - 12.0f);

    // Left panel: Donut Gauge + Solvable/Random breakdown
    r.drawRoundedRect(x, y, leftW, topH, 5.0f, 0.08f, 0.075f, 0.065f, 0.96f, 4);
    r.drawRoundedRectOutline(x, y, leftW, topH, 5.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.65f, 1.0f, 4);

    const float gaugeR = std::min(leftW * 0.34f, topH * 0.28f);
    const float gcx = x + leftW * 0.5f;
    const float gcy = y + gaugeR + 20.0f;
    charts::drawDonutGauge(
        r, gcx, gcy, gaugeR, std::max(8.0f, gaugeR * 0.24f),
        s.winRate() / 100.0f,
        cPal.furnaceAmberR, cPal.furnaceAmberG, cPal.furnaceAmberB,
        formatPercent(s.winRate()),
        std::string(tr("stats.win_rate", "WIN RATE"))
    );

    float infoY = gcy + gaugeR + 18.0f;
    const float barPad = 14.0f;
    const float barW = leftW - barPad * 2.0f;

    auto drawMiniBar = [&](const std::string& lbl, float pct, uint32_t cnt, float br, float bg, float bb) {
        if (infoY + 26.0f > y + topH - 6.0f) return;
        const std::string rightTxt = cnt > 0u ? (formatPercent(pct) + " (" + std::to_string(cnt) + ")") : "--";
        eatsbits::ui::glyph::drawVectorText(r, lbl, x + barPad, infoY, 8.5f,
                                            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.80f);
        const float rtw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, rightTxt);
        eatsbits::ui::glyph::drawVectorText(r, rightTxt, x + leftW - barPad - rtw, infoY, 8.5f, br, bg, bb, 0.95f);
        infoY += 12.0f;
        r.drawRoundedRect(x + barPad, infoY, barW, 5.0f, 2.5f, 0.14f, 0.13f, 0.11f, 0.95f, 2);
        const float fw = barW * std::clamp(pct / 100.0f, 0.0f, 1.0f);
        if (fw > 1.0f) {
            r.drawRoundedRect(x + barPad, infoY, fw, 5.0f, 2.5f, br, bg, bb, 0.92f, 2);
        }
        infoY += 14.0f;
    };

    drawMiniBar(std::string(tr("stats.solvable", "SOLVABLE")), s.solvableWinRate(), s.solvablePlayed, cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB);
    drawMiniBar(std::string(tr("stats.random", "RANDOM")),     s.randomWinRate(),   s.randomPlayed,   cPal.copperBrightR, cPal.copperBrightG, cPal.copperBrightB);
    drawMiniBar(std::string(tr("stats.purist", "PURIST")),     s.pureWinRate(),     s.purePlayed,     0.45f, 0.85f, 0.55f);

    // Right panel: 2 columns x 3 rows KPI grid
    const int cols = 2;
    const int rows = 3;
    const float gap = 10.0f;
    const float cardW = (rightW - gap * (cols - 1)) / static_cast<float>(cols);
    const float cardH = (topH - gap * (rows - 1)) / static_cast<float>(rows);

    const std::string streakMain = (s.currentStreak > 0)
        ? trf("stats.streak.win", "+{0} WIN", {std::to_string(s.currentStreak)})
        : (s.currentStreak < 0 ? trf("stats.streak.loss", "{0} LOSS", {std::to_string(s.currentStreak)}) : "0");
    const std::string streakSub = trf("stats.streak.best", "BEST W:{0}  L:{1}",
                                      {std::to_string(s.bestWinStreak), std::to_string(s.worstLossStreak)});

    drawKpiCard(r, rightX, y, cardW, cardH,
                std::string(tr("stats.deals_played", "DEALS PLAYED")), std::to_string(s.played),
                trf("stats.won_lost", "WON {0}  /  LOST {1}", {std::to_string(s.won), std::to_string(s.lost + s.abandoned)}),
                cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB,
                vector_icon::HudMicroIcon::Decks);

    drawKpiCard(r, rightX + cardW + gap, y, cardW, cardH,
                std::string(tr("stats.current_streak", "CURRENT STREAK")), streakMain, streakSub,
                cPal.furnaceAmberR, cPal.furnaceAmberG, cPal.furnaceAmberB,
                vector_icon::HudMicroIcon::Flame);

    drawKpiCard(r, rightX, y + cardH + gap, cardW, cardH,
                std::string(tr("stats.fastest_win", "FASTEST WIN")), formatDuration(s.bestWinTimeSec),
                trf("stats.avg_win", "AVG WIN {0}", {formatDuration(s.avgWinTimeSec)}),
                0.45f, 0.85f, 0.55f,
                vector_icon::HudMicroIcon::Clock);

    drawKpiCard(r, rightX + cardW + gap, y + cardH + gap, cardW, cardH,
                std::string(tr("stats.fewest_moves", "FEWEST MOVES")), s.fewestWinMoves > 0u ? std::to_string(s.fewestWinMoves) : "--",
                s.won > 0u ? trf("stats.avg_moves", "AVG {0} MOVES", {std::to_string(static_cast<int>(std::round(s.avgWinMoves)))}) : std::string(tr("stats.no_wins", "NO WINS YET")),
                cPal.copperBrightR, cPal.copperBrightG, cPal.copperBrightB,
                vector_icon::HudMicroIcon::MoveArrow);

    drawKpiCard(r, rightX, y + (cardH + gap) * 2.0f, cardW, cardH,
                std::string(tr("stats.best_score", "BEST SCORE")), s.hasScore ? std::to_string(s.bestScore) : "--",
                s.played > 0u ? trf("stats.avg_score", "AVG {0}", {std::to_string(static_cast<int>(std::round(s.avgScore)))}) : std::string(tr("stats.no_scores", "NO SCORES")),
                cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB,
                vector_icon::HudMicroIcon::Crown);

    drawKpiCard(r, rightX + cardW + gap, y + (cardH + gap) * 2.0f, cardW, cardH,
                std::string(tr("stats.total_playtime", "TOTAL PLAYTIME")), formatDuration(s.totalTimeSec),
                trf("stats.total_moves", "TOTAL MOVES {0}", {std::to_string(s.totalMoves)}),
                cPal.furnaceAmberR, cPal.furnaceAmberG, cPal.furnaceAmberB,
                vector_icon::HudMicroIcon::Trophy);

    // Bottom Sparkline Strip
    const float spY = y + topH + 12.0f;
    r.drawRoundedRect(x, spY, w, sparkH, 5.0f, 0.08f, 0.075f, 0.065f, 0.96f, 4);
    r.drawRoundedRectOutline(x, spY, w, sparkH, 5.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.65f, 1.0f, 4);
    eatsbits::ui::glyph::drawVectorText(
        r, tr("stats.win_rate_trend", "CUMULATIVE WIN-RATE TREND"), x + 12.0f, spY + 8.0f, 9.5f,
        cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB, 0.92f
    );
    if (s.recentWinRateSparkline.size() >= 2) {
        charts::drawSparkline(
            r, x + 12.0f, spY + 24.0f, w - 24.0f, sparkH - 32.0f,
            s.recentWinRateSparkline, cPal.furnaceAmberR, cPal.furnaceAmberG, cPal.furnaceAmberB, true
        );
    } else {
        eatsbits::ui::glyph::drawVectorText(
            r, tr("stats.trend_empty", "COMPLETE AT LEAST 2 DEALS TO PLOT TREND"), x + 12.0f, spY + 32.0f, 9.5f,
            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.55f
        );
    }
}

void StatsDialog::renderGraphsTab(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    float mouseX, float mouseY
) {
    const auto& cPal = clockwork_ui::palette();
    const std::string metricLabels[4] = {
        std::string(tr("stats.metric.win_rate", "WIN RATE %")),
        std::string(tr("stats.metric.win_moves", "WIN MOVES")),
        std::string(tr("stats.metric.win_time", "WIN TIME")),
        std::string(tr("stats.metric.score", "SCORE"))
    };
    const float pillH = 26.0f;
    const float pillGap = 6.0f;
    const float pillW = std::min(130.0f, (w - pillGap * 3.0f) * 0.25f);
    for (int i = 0; i < 4; ++i) {
        subPillRects_[i] = {x + static_cast<float>(i) * (pillW + pillGap), y, pillW, pillH};
        drawTogglePill(r, subPillRects_[i].x, subPillRects_[i].y, pillW, pillH,
                       metricLabels[i], static_cast<int>(graphMetric_) == i, subPillRects_[i].contains(mouseX, mouseY));
    }

    const float chartsY = y + pillH + 10.0f;
    const float chartsH = std::max(140.0f, h - pillH - 10.0f);
    const float lineH = chartsH * 0.58f;
    const float histY = chartsY + lineH + 10.0f;
    const float histH = std::max(70.0f, chartsH - lineH - 10.0f);

    charts::LineChartConfig lcfg;
    charts::HistogramConfig hcfg;
    lcfg.lineR = cPal.furnaceAmberR; lcfg.lineG = cPal.furnaceAmberG; lcfg.lineB = cPal.furnaceAmberB;
    lcfg.maR   = cPal.brassBrightR;  lcfg.maG   = cPal.brassBrightG;  lcfg.maB   = cPal.brassBrightB;
    hcfg.barR  = cPal.brassMidR;     hcfg.barG  = cPal.brassMidG;     hcfg.barB  = cPal.brassMidB;
    hcfg.barHiR = cPal.furnaceCoreR; hcfg.barHiG = cPal.furnaceCoreG; hcfg.barHiB = cPal.furnaceCoreB;

    switch (graphMetric_) {
        case GraphMetric::WinRate:
            lcfg.title = std::string(tr("stats.graph.win_rate_line", "WIN RATE PROGRESSION OVER TIME"));
            lcfg.yUnit = "%";
            lcfg.clampZeroToHundred = true;
            hcfg.title = std::string(tr("stats.graph.win_rate_hist", "WIN RATE DISTRIBUTION"));
            hcfg.formatBucket = [](float v) { return formatPercent(v); };
            break;
        case GraphMetric::Moves:
            lcfg.title = std::string(tr("stats.graph.moves_line", "MOVES PER WIN (WITH 5-GAME MOVING AVG)"));
            hcfg.title = std::string(tr("stats.graph.moves_hist", "WINNING MOVE COUNT DISTRIBUTION"));
            break;
        case GraphMetric::Time:
            lcfg.title = std::string(tr("stats.graph.time_line", "DURATION PER WIN (WITH 5-GAME MOVING AVG)"));
            lcfg.formatValue = [](float v) { return formatDuration(v); };
            hcfg.title = std::string(tr("stats.graph.time_hist", "WINNING TIME DISTRIBUTION"));
            hcfg.formatBucket = [](float v) { return formatDuration(v); };
            break;
        case GraphMetric::Score:
            lcfg.title = std::string(tr("stats.graph.score_line", "SCORE PROGRESSION (WITH 5-GAME MOVING AVG)"));
            hcfg.title = std::string(tr("stats.graph.score_hist", "SCORE DISTRIBUTION"));
            break;
    }

    charts::drawLineAreaChart(r, x, chartsY, w, lineH, cachedGraphValues_, cachedGraphMA_, lcfg, mouseX, mouseY);
    charts::drawHistogram(r, x, histY, w, histH, cachedHistValues_, 10, hcfg, mouseX, mouseY);
}

void StatsDialog::renderRecordsTab(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    float mouseX, float mouseY
) {
    const auto& cPal = clockwork_ui::palette();
    const std::string boardLabels[3] = {
        std::string(tr("stats.board.fastest", "FASTEST WINS")),
        std::string(tr("stats.fewest_moves", "FEWEST MOVES")),
        std::string(tr("stats.board.highest_score", "HIGHEST SCORE"))
    };
    const float pillH = 26.0f;
    const float pillGap = 6.0f;
    const float pillW = std::min(155.0f, (w - pillGap * 2.0f) / 3.0f);
    for (int i = 0; i < 3; ++i) {
        subPillRects_[i] = {x + static_cast<float>(i) * (pillW + pillGap), y, pillW, pillH};
        drawTogglePill(r, subPillRects_[i].x, subPillRects_[i].y, pillW, pillH,
                       boardLabels[i], static_cast<int>(recordBoard_) == i, subPillRects_[i].contains(mouseX, mouseY));
    }

    const float listY = y + pillH + 10.0f;
    const float listH = std::max(80.0f, h - pillH - 10.0f);
    listViewRect_ = {x, listY, w, listH};

    r.drawRoundedRect(x, listY, w, listH, 5.0f, 0.075f, 0.07f, 0.06f, 0.96f, 4);
    r.drawRoundedRectOutline(x, listY, w, listH, 5.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.65f, 1.0f, 4);

    if (cachedRecords_.empty()) {
        const std::string msg(tr("stats.records.empty", "NO RECORDS YET - WIN A GAME TO CLAIM THE LEDGER"));
        const float mw = eatsbits::ui::glyph::getVectorTextWidth(10.5f, msg);
        eatsbits::ui::glyph::drawVectorText(r, msg, x + (w - mw) * 0.5f, listY + listH * 0.45f, 10.5f,
                                            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.58f);
        return;
    }

    const float rowH = 34.0f;
    const float rowGap = 4.0f;
    const float pad = 8.0f;
    const float totalH = static_cast<float>(cachedRecords_.size()) * (rowH + rowGap) + pad * 2.0f;
    listScroller_.setBounds(totalH, listH);

    const float scrollY = listScroller_.offset();
    const std::string playLbl(tr("seed.btn.play", "PLAY"));
    for (size_t i = 0; i < cachedRecords_.size(); ++i) {
        const float ry = listY + pad + static_cast<float>(i) * (rowH + rowGap) - scrollY;
        if (ry + rowH < listY + 2.0f || ry > listY + listH - 2.0f) continue;

        const auto& rec = cachedRecords_[i];
        const float rx = x + pad;
        const float rw = w - pad * 2.0f;
        r.drawRoundedRect(rx, ry, rw, rowH, 4.0f, 0.11f, 0.105f, 0.095f, 0.95f, 3);
        r.drawRoundedRectOutline(rx, ry, rw, rowH, 4.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.45f, 0.9f, 3);

        const std::string rankStr = "#" + std::to_string(i + 1u);
        eatsbits::ui::glyph::drawVectorText(
            r, rankStr, rx + 10.0f, ry + 11.0f, 11.0f,
            i == 0 ? cPal.brassHighlightR : cPal.brassBrightR,
            i == 0 ? cPal.brassHighlightG : cPal.brassBrightG,
            i == 0 ? cPal.brassHighlightB : cPal.brassBrightB, 1.0f
        );

        const std::string primary = (recordBoard_ == RecordBoard::FastestWins)
            ? formatDuration(rec.durationSec)
            : (recordBoard_ == RecordBoard::FewestMoves
                ? trf("stats.records.moves", "{0} MOVES", {std::to_string(rec.moves)})
                : trf("stats.records.score", "SCORE {0}", {std::to_string(rec.score)}));
        eatsbits::ui::glyph::drawVectorText(r, primary, rx + 50.0f, ry + 11.0f, 11.0f,
                                            cPal.furnaceCoreR, cPal.furnaceCoreG, cPal.furnaceCoreB, 1.0f);

        const std::string locName(I18n::instance().trGameName(rec.gameId, rec.gameName));
        const std::string detail = truncateText(locName, 16) + "  |  " +
                                   std::to_string(rec.moves) + "M  " + formatDuration(rec.durationSec) +
                                   "  |  " + formatShortDate(rec.timestamp) +
                                   "  #" + std::to_string(rec.seed);
        eatsbits::ui::glyph::drawVectorText(r, detail, rx + 165.0f, ry + 12.0f, 9.2f,
                                            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.84f);

        const float playW = 58.0f;
        const float playH = 22.0f;
        const Rect playRect{rx + rw - playW - 6.0f, ry + (rowH - playH) * 0.5f, playW, playH};
        drawTogglePill(r, playRect.x, playRect.y, playRect.w, playRect.h, playLbl, false, playRect.contains(mouseX, mouseY));
        rowPlayHits_.push_back({playRect, rec.seed, rec.layoutSeed, rec.gameId});
    }
}

void StatsDialog::renderHistoryTab(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    float mouseX, float mouseY
) {
    const auto& cPal = clockwork_ui::palette();
    listViewRect_ = {x, y, w, h};

    r.drawRoundedRect(x, y, w, h, 5.0f, 0.075f, 0.07f, 0.06f, 0.96f, 4);
    r.drawRoundedRectOutline(x, y, w, h, 5.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.65f, 1.0f, 4);

    if (cachedHistory_.empty()) {
        const std::string msg(tr("stats.history.empty", "NO MATCH HISTORY RECORDED IN THIS SCOPE"));
        const float mw = eatsbits::ui::glyph::getVectorTextWidth(10.5f, msg);
        eatsbits::ui::glyph::drawVectorText(r, msg, x + (w - mw) * 0.5f, y + h * 0.45f, 10.5f,
                                            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.58f);
        return;
    }

    const float rowH = 32.0f;
    const float rowGap = 4.0f;
    const float pad = 8.0f;
    const float totalH = static_cast<float>(cachedHistory_.size()) * (rowH + rowGap) + pad * 2.0f;
    listScroller_.setBounds(totalH, h);

    const float scrollY = listScroller_.offset();
    const std::string playLbl(tr("seed.btn.play", "PLAY"));
    for (size_t i = 0; i < cachedHistory_.size(); ++i) {
        const float ry = y + pad + static_cast<float>(i) * (rowH + rowGap) - scrollY;
        if (ry + rowH < y + 2.0f || ry > y + h - 2.0f) continue;

        const auto& rec = cachedHistory_[i];
        const float rx = x + pad;
        const float rw = w - pad * 2.0f;
        r.drawRoundedRect(rx, ry, rw, rowH, 4.0f, 0.105f, 0.10f, 0.09f, 0.95f, 3);
        r.drawRoundedRectOutline(rx, ry, rw, rowH, 4.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.40f, 0.9f, 3);

        // Visual outcome badge: emerald Check (pure win), amber AssistedCheck (assisted win), crimson/slate Cross (loss/abandoned)
        const bool isAssistedWin = rec.isWin() && rec.isAssisted();
        const float br = rec.isWin() ? (isAssistedWin ? 0.94f : 0.35f) : (rec.outcome == MatchOutcome::Lost ? 0.88f : 0.72f);
        const float bg = rec.isWin() ? (isAssistedWin ? 0.72f : 0.85f) : (rec.outcome == MatchOutcome::Lost ? 0.28f : 0.58f);
        const float bb = rec.isWin() ? (isAssistedWin ? 0.22f : 0.48f) : (rec.outcome == MatchOutcome::Lost ? 0.24f : 0.32f);
        const vector_icon::HudMicroIcon outcomeIcon = rec.isWin()
            ? (isAssistedWin ? vector_icon::HudMicroIcon::AssistedCheck : vector_icon::HudMicroIcon::Check)
            : vector_icon::HudMicroIcon::Cross;
        r.drawRoundedRect(rx + 6.0f, ry + 6.0f, 30.0f, 20.0f, 3.0f, br * 0.22f, bg * 0.22f, bb * 0.22f, 0.95f, 2);
        r.drawRoundedRectOutline(rx + 6.0f, ry + 6.0f, 30.0f, 20.0f, 3.0f, br, bg, bb, 0.85f, 1.0f, 2);
        vector_icon::drawHudMicroIcon(r, outcomeIcon, rx + 21.0f, ry + 16.0f, 5.8f, br, bg, bb, 1.0f);

        std::string tags;
        if (rec.flags & StatsFlag_SolvableDeal) tags += "S";
        if (rec.flags & StatsFlag_UsedUndo) tags += "U";
        if (rec.flags & StatsFlag_UsedHint) tags += "H";
        if (rec.flags & StatsFlag_UsedAutoPlay) tags += "A";

        const std::string locName(I18n::instance().trGameName(rec.gameId, rec.gameName));
        std::string info = truncateText(locName, 16) + "  |  " +
                           std::to_string(rec.moves) + "M  " + formatDuration(rec.durationSec) +
                           "  SC:" + std::to_string(rec.score) +
                           "  |  " + formatShortDate(rec.timestamp) +
                           "  #" + std::to_string(rec.seed);
        if (!tags.empty()) info += " [" + tags + "]";

        eatsbits::ui::glyph::drawVectorText(r, info, rx + 44.0f, ry + 11.0f, 9.2f,
                                            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.88f);

        const float playW = 54.0f;
        const float playH = 22.0f;
        const Rect playRect{rx + rw - playW - 6.0f, ry + (rowH - playH) * 0.5f, playW, playH};
        drawTogglePill(r, playRect.x, playRect.y, playRect.w, playRect.h, playLbl, false, playRect.contains(mouseX, mouseY));
        rowPlayHits_.push_back({playRect, rec.seed, rec.layoutSeed, rec.gameId});
    }
}

} // namespace solengine
