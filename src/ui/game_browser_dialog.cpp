#include "solengine/ui/game_browser_dialog.hpp"
#include "solengine/i18n.hpp"
#include "solengine/platform_url.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/table_renderer.hpp"
#include "solengine/settings_manager.hpp"
#include "solengine/ui/vector_icon_renderer.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <random>
#include <chrono>
#include <unordered_map>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

struct FilterOptionDef {
    const char* label;
    const char* value;
};

static constexpr FilterOptionDef kMechanicOptions[] = {
    {"All Types",    "ALL"},
    {"Building",     "building"},
    {"Clearing",     "clearing"},
    {"Sequence",     "sequence"},
    {"Matching",     "matching"},
    {"Pairing",      "pairing"},
    {"Grid Scoring", "grid_scoring"},
    {"RPG",          "rpg"},
    {"Sandbox",      "sandbox"},
};

static constexpr FilterOptionDef kVisibilityOptions[] = {
    {"Any Info",  "ALL"},
    {"Open",      "open"},
    {"Half-Open", "half_open"},
    {"Closed",    "closed"},
};

static constexpr GameSortMode kSortModes[] = {
    GameSortMode::PopularityDesc,
    GameSortMode::NameAsc,
    GameSortMode::NameDesc,
    GameSortMode::SkillDesc,
    GameSortMode::SkillAsc,
    GameSortMode::InventorAsc,
    GameSortMode::FamilyAsc,
    GameSortMode::DecksAsc,
    GameSortMode::DecksDesc,
    GameSortMode::FavoritesFirst,
    GameSortMode::RecentlyPlayed,
};

std::string toLowerAscii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

const char* mechanicDisplayLabel(const std::string& value) {
    const std::string low = toLowerAscii(value);
    for (const auto& opt : kMechanicOptions) {
        if (low == opt.value) return opt.label;
    }
    return value.c_str();
}

const char* visibilityDisplayLabel(const std::string& value) {
    std::string low = toLowerAscii(value);
    if (low == "hidden") low = "closed";
    for (const auto& opt : kVisibilityOptions) {
        if (low == opt.value) return opt.label;
    }
    return value.c_str();
}

bool isInfiniteGame(const SolitaireGameDef& def) {
    for (const auto& tag : def.tags) {
        const std::string t = toLowerAscii(tag);
        if (t == "infinite" || t == "procedural") return true;
    }
    return false;
}

VectorIconId iconForMechanic(const std::string& value) {
    const std::string low = toLowerAscii(value);
    if (low == "building")     return VectorIconId::MechBuilding;
    if (low == "clearing")     return VectorIconId::MechClearing;
    if (low == "sequence")     return VectorIconId::MechSequence;
    if (low == "matching")     return VectorIconId::MechMatching;
    if (low == "pairing")      return VectorIconId::MechPairing;
    if (low == "grid_scoring") return VectorIconId::MechGrid;
    if (low == "rpg")          return VectorIconId::MechRpg;
    if (low == "sandbox")      return VectorIconId::MechSandbox;
    return VectorIconId::GameType;
}

VectorIconId iconForVisibility(const std::string& value) {
    const std::string low = toLowerAscii(value);
    if (low == "open") return VectorIconId::VisibilityOpen;
    if (low == "closed" || low == "hidden") return VectorIconId::VisibilityClosed;
    if (low == "half_open") return VectorIconId::VisibilityHalf;
    return VectorIconId::VisibilityOpen;
}

VectorIconId iconForSortMode(GameSortMode mode) {
    switch (mode) {
        case GameSortMode::NameAsc:        return VectorIconId::SortAsc;
        case GameSortMode::NameDesc:       return VectorIconId::SortDesc;
        case GameSortMode::FamilyAsc:      return VectorIconId::FamilyTree;
        case GameSortMode::DecksAsc:       return VectorIconId::SortAsc;
        case GameSortMode::DecksDesc:      return VectorIconId::SortDesc;
        case GameSortMode::FavoritesFirst: return VectorIconId::Star;
        case GameSortMode::RecentlyPlayed: return VectorIconId::ClockRecent;
        case GameSortMode::PopularityDesc: return VectorIconId::Star;
        case GameSortMode::SkillDesc:      return VectorIconId::SortDesc;
        case GameSortMode::SkillAsc:       return VectorIconId::SortAsc;
        case GameSortMode::InventorAsc:    return VectorIconId::SortAsc;
    }
    return VectorIconId::Sort;
}

std::string sortPillLabel(GameSortMode mode, bool isMobile) {
    const std::string prefix(tr("browser.sort_prefix", "Sort: "));
    if (isMobile) {
        return prefix + gameSortModeShortLabel(mode);
    }
    return prefix + gameSortModeLabel(mode);
}

int searchRelevanceTier(const SolitaireGameDef& g, const std::string& lowerQuery) {
    if (lowerQuery.empty()) return 0;
    const std::string lowName = toLowerAscii(g.name);
    if (lowName == lowerQuery) return 0;
    if (lowName.size() >= lowerQuery.size() && lowName.compare(0, lowerQuery.size(), lowerQuery) == 0) return 1;
    if (lowName.find(lowerQuery) != std::string::npos) return 2;
    for (const auto& alt : g.alternateNames) {
        const std::string lowAlt = toLowerAscii(alt);
        if (lowAlt == lowerQuery || lowAlt.find(lowerQuery) != std::string::npos) return 2;
    }
    if (toLowerAscii(g.family).find(lowerQuery) != std::string::npos ||
        toLowerAscii(g.seriesName).find(lowerQuery) != std::string::npos) {
        return 3;
    }
    for (const auto& tag : g.tags) {
        if (toLowerAscii(tag).find(lowerQuery) != std::string::npos) return 3;
    }
    return 4;
}

std::string truncateTextToWidth(const std::string& text, float fontSize, float maxW) {
    if (eatsbits::ui::glyph::getVectorTextWidth(fontSize, text.c_str()) <= maxW) {
        return text;
    }
    std::string out = text;
    while (out.size() > 4 && eatsbits::ui::glyph::getVectorTextWidth(fontSize, (out + "...").c_str()) > maxW) {
        out.pop_back();
    }
    return out + "...";
}

} // namespace

GameBrowserDialog::GameBrowserDialog() = default;

GameBrowserDialog::~GameBrowserDialog() {
    close();
    liveDemo_.stop();
}

void GameBrowserDialog::open(const std::string& activeGameId) {
    GameRegistry::instance().initialize();
    isOpen_ = true;
    classicViewMode_ = SettingsManager::instance().settings().libraryClassicView;
    searchFocused_ = !classicViewMode_;
    draggingScrollbar_ = false;
    activeGameId_ = activeGameId;
    searchQuery_ = "";
    textEdit_.moveToEnd(searchQuery_);
    selectedCategory_ = "ALL";
    selectedFamily_ = "ALL";
    selectedMechanic_ = "ALL";
    selectedVisibility_ = "ALL";
    selectedDecks_ = 0;
    sortMode_ = gameSortModeFromKey(SettingsManager::instance().settings().librarySortMode);
    optionPicker_.close();
    pendingOptionApply_ = nullptr;
    scroller_.reset(0.0f);
    classicScroller_.reset(0.0f);
    highlightedIndex_ = 0;
    lastClickedIndex_ = -1;
    lastClassicClickedTile_ = -1;
    lastClassicClickedVariant_ = -1;
    pendingScrollToHighlighted_ = false;
    cursorBlinkTimer_ = 0.0f;
    keypadVisible_ = false;
    keypadUserToggled_ = false;
    keypad_.clearHitRects();
    liveDemo_.stop();
    liveDemo_.setPaused(false);
    rebuildClassicTiles();
    rebuildQuickLaunchStrip();
    updateFilter();

    for (size_t i = 0; i < filteredGames_.size(); ++i) {
        if (filteredGames_[i]->id == activeGameId_) {
            highlightedIndex_ = static_cast<int>(i);
            pendingScrollToHighlighted_ = true;
            break;
        }
    }
    syncPreviewToSelection(false);
}

void GameBrowserDialog::openFocused(const std::string& activeGameId, const std::string& focusGameId) {
    open(activeGameId);
    if (!focusGameId.empty()) {
        classicViewMode_ = false;
        searchFocused_ = true;
        jumpToGame(focusGameId);
    }
}

void GameBrowserDialog::jumpToGame(const std::string& gameId) {
    if (gameId.empty()) return;
    if (classicViewMode_) {
        classicViewMode_ = false;
        searchFocused_ = true;
    }
    auto findInFiltered = [&]() -> int {
        for (size_t i = 0; i < filteredGames_.size(); ++i) {
            if (filteredGames_[i]->id == gameId) return static_cast<int>(i);
        }
        return -1;
    };
    int idx = findInFiltered();
    if (idx < 0 && hasActiveFilters()) {
        resetAllFilters();
        idx = findInFiltered();
    }
    if (idx >= 0) {
        highlightedIndex_ = idx;
        lastClickedIndex_ = -1;
        pendingScrollToHighlighted_ = true;
        pinnedRuleTooltipText_.clear();
        syncPreviewToSelection(false);
    }
}

void GameBrowserDialog::close() noexcept {
    isOpen_ = false;
    draggingScrollbar_ = false;
    pinnedRuleTooltipText_.clear();
    ruleBadgeHits_.clear();
    relatedChipRects_.clear();
    pendingScrollToHighlighted_ = false;
    optionPicker_.close();
    pendingOptionApply_ = nullptr;
    scroller_.cancelDrag();
    classicScroller_.cancelDrag();
    textEdit_.handleMouseUp();
    keypad_.clearHitRects();
}

void GameBrowserDialog::setClassicViewMode(bool classic) {
    if (classicViewMode_ == classic) return;
    classicViewMode_ = classic;
    auto& sm = SettingsManager::instance();
    sm.settings().libraryClassicView = classic;
    sm.save();
    optionPicker_.close();
    pendingOptionApply_ = nullptr;
    if (classic) {
        searchFocused_ = false;
        rebuildQuickLaunchStrip();
    } else {
        searchFocused_ = true;
        cursorBlinkTimer_ = 0.0f;
    }
    syncPreviewToSelection(false);
}

const SolitaireGameDef* GameBrowserDialog::activeClassicGameDef() const {
    if (classicTiles_.empty()) return nullptr;
    const int idx = std::clamp(classicSelectedTile_, 0, static_cast<int>(classicTiles_.size()) - 1);
    const auto& tile = classicTiles_[static_cast<size_t>(idx)];
    if (tile.variants.empty()) return nullptr;
    const int vIdx = std::clamp(tile.selectedVariant, 0, static_cast<int>(tile.variants.size()) - 1);
    return GameRegistry::instance().findById(tile.variants[static_cast<size_t>(vIdx)].gameId);
}

void GameBrowserDialog::rebuildClassicTiles() {
    classicTiles_.clear();
    classicSelectedTile_ = 0;
    const auto& reg = GameRegistry::instance();

    struct HeroSpec {
        const char* title;
        std::vector<std::pair<const char*, const char*>> variants; // {shortLabel, gameId}
    };

    // Index 0 is always the default game (selected on icon/title click); indices 1..N are micro-variant pills below
    const std::vector<HeroSpec> specs = {
        {"Klondike", {{"Draw 1", "klondike_draw_1"}, {"Draw 3", "klondike_draw_3"}, {"Vegas", "klondike_vegas"}}},
        {"Pyramid",  {{"Classic", "pyramid"}, {"Thirteens", "thirteens_infinite"}}},
        {"Golf",     {{"Golf", "golf"}, {"TriPeaks", "tri_peaks"}, {"TriPeaks", "tri_peaks_infinite"}}},
        {"Spider",   {{"1 Suit", "spider_1_suit"}, {"2 Suits", "spider_2_suits"}, {"4 Suits", "spider_4_suits"}}},
        {"FreeCell", {{"FreeCell", "freecell"}, {"Baker's", "bakers_game"}}},
    };

    for (const auto& sp : specs) {
        ClassicHeroTile tile;
        tile.title = sp.title;
        bool matchedActive = false;
        for (const auto& kv : sp.variants) {
            if (const SolitaireGameDef* def = reg.findById(kv.second)) {
                ClassicVariantOpt opt;
                opt.label = kv.first;
                opt.gameId = def->id;
                opt.isInfinite = isInfiniteGame(*def);
                if (def->id == activeGameId_) {
                    tile.selectedVariant = static_cast<int>(tile.variants.size());
                    matchedActive = true;
                }
                tile.variants.push_back(std::move(opt));
            }
        }
        if (!tile.variants.empty()) {
            if (matchedActive) {
                classicSelectedTile_ = static_cast<int>(classicTiles_.size());
            }
            classicTiles_.push_back(std::move(tile));
        }
    }
}

void GameBrowserDialog::rebuildQuickLaunchStrip() {
    quickLaunchChips_.clear();
    const auto& reg = GameRegistry::instance();
    const auto& sm = SettingsManager::instance();
    const auto& settings = sm.settings();

    auto alreadyAdded = [&](const std::string& id) {
        for (const auto& c : quickLaunchChips_) {
            if (c.gameId == id) return true;
        }
        return false;
    };

    constexpr size_t kMaxChips = 6;
    // 1. Most recently played games first
    for (const auto& id : settings.recentGameIds) {
        if (quickLaunchChips_.size() >= kMaxChips) break;
        if (alreadyAdded(id)) continue;
        if (const SolitaireGameDef* def = reg.findById(id)) {
            quickLaunchChips_.push_back({def->id, def->name, sm.isFavorite(def->id), true, {}});
        }
    }
    // 2. Fill remaining slots with Favorites
    for (const auto& id : settings.favorites) {
        if (quickLaunchChips_.size() >= kMaxChips) break;
        if (alreadyAdded(id)) continue;
        if (const SolitaireGameDef* def = reg.findById(id)) {
            quickLaunchChips_.push_back({def->id, def->name, true, false, {}});
        }
    }
}

void GameBrowserDialog::syncPreviewToSelection(bool forceNextSeed) {
    pinnedRuleTooltipText_.clear();
    if (classicViewMode_) {
        if (const SolitaireGameDef* def = activeClassicGameDef()) {
            liveDemo_.setGame(*def, forceNextSeed, 0.22f);
        } else {
            liveDemo_.stop();
        }
        return;
    }

    if (filteredGames_.empty() || highlightedIndex_ < 0 ||
        highlightedIndex_ >= static_cast<int>(filteredGames_.size())) {
        liveDemo_.stop();
        return;
    }

    const SolitaireGameDef& def = *filteredGames_[static_cast<size_t>(highlightedIndex_)];
    liveDemo_.setGame(def, forceNextSeed, 0.22f);
}

void GameBrowserDialog::update(float dt) {
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);
    if (isOpen_) {
        openAnim_ = std::min(1.0f, openAnim_ + clampedDt / 0.16f);
    } else {
        openAnim_ = std::max(0.0f, openAnim_ - clampedDt / 0.12f);
        if (openAnim_ <= 0.001f) {
            liveDemo_.stop();
            filteredGames_.clear();
        }
        return;
    }
    animTime_ += clampedDt;
    scroller_.update(clampedDt);
    classicScroller_.update(clampedDt);
    if (optionPicker_.isOpen()) {
        optionPicker_.update(clampedDt);
    }
    if (keypadVisible_) {
        const auto rep = keypad_.updateRepeat(clampedDt);
        if (rep.type == OnscreenKeypad::EventType::Char) {
            handleChar(static_cast<unsigned int>(static_cast<unsigned char>(rep.ch)));
        } else if (rep.type == OnscreenKeypad::EventType::Backspace) {
            if (textEdit_.backspace(searchQuery_, false)) {
                scroller_.reset(0.0f);
                highlightedIndex_ = 0;
                cursorBlinkTimer_ = 0.0f;
                updateFilter();
            }
        }
    }

    if (!liveDemo_.hasBoard()) {
        syncPreviewToSelection(false);
    }
    liveDemo_.update(clampedDt);
}

void GameBrowserDialog::setSearchQuery(const std::string& text) {
    searchQuery_ = text;
    textEdit_.moveToEnd(searchQuery_);
    scroller_.reset(0.0f);
    highlightedIndex_ = 0;
    updateFilter();
}

void GameBrowserDialog::handleMouseMove(float mouseX, float mouseY) {
    if (!isOpen_) return;
    if (optionPicker_.isOpen()) {
        optionPicker_.handleMouseMove(mouseX, mouseY);
        return;
    }
    keypad_.handleMouseMove(mouseX, mouseY);
    if (textEdit_.handleMouseMove(searchQuery_, mouseX)) {
        cursorBlinkTimer_ = 0.0f;
        return;
    }
    if (draggingScrollbar_ && scroller_.maxOffset() > 0.5f) {
        const float trackY = cardsAreaY_ + 4.0f;
        const float trackH = std::max(24.0f, cardsAreaH_ - 8.0f);
        float thumbY = trackY;
        float thumbH = 24.0f;
        scroller_.computeThumb(trackY, trackH, thumbY, thumbH);
        const float denom = std::max(1.0f, trackH - thumbH);
        const float frac = std::clamp((mouseY - trackY - thumbH * 0.5f) / denom, 0.0f, 1.0f);
        scroller_.setOffsetImmediate(frac * scroller_.maxOffset());
        return;
    }
    if (classicViewMode_) {
        classicScroller_.moveDrag(mouseX, mouseY);
        return;
    }
    scroller_.moveDrag(mouseX, mouseY);
}

bool GameBrowserDialog::hasActiveFilters() const noexcept {
    return !searchQuery_.empty() ||
           selectedCategory_ != "ALL" ||
           selectedFamily_ != "ALL" ||
           selectedInventor_ != "ALL" ||
           selectedSkill_ != 0 ||
           selectedMechanic_ != "ALL" ||
           selectedVisibility_ != "ALL" ||
           selectedDecks_ != 0;
}

void GameBrowserDialog::resetAllFilters() {
    searchQuery_.clear();
    textEdit_.moveToEnd(searchQuery_);
    selectedCategory_ = "ALL";
    selectedFamily_ = "ALL";
    selectedInventor_ = "ALL";
    selectedInventorLabel_ = "Inventor";
    selectedSkill_ = 0;
    selectedMechanic_ = "ALL";
    selectedVisibility_ = "ALL";
    selectedDecks_ = 0;
    scroller_.reset(0.0f);
    highlightedIndex_ = 0;
    updateFilter(false);
}

void GameBrowserDialog::openFamilyPicker() {
    auto& reg = GameRegistry::instance();
    const auto allMatches = reg.search(searchQuery_, selectedCategory_, selectedMechanic_, selectedVisibility_, "ALL", selectedDecks_, selectedInventor_, selectedSkill_);
    std::unordered_map<std::string, int> counts;
    std::unordered_map<std::string, const SolitaireGameDef*> repDef;
    for (const auto& g : allMatches) {
        if (!g.family.empty()) {
            const std::string key = toLowerAscii(g.family);
            ++counts[key];
            if (repDef.find(key) == repDef.end()) {
                repDef[key] = reg.findById(g.id);
            }
        }
    }

    std::vector<OptionListItem> items;
    std::vector<std::string> values;
    items.push_back({"All Families", std::to_string(allMatches.size()), VectorIconId::FamilyTree, nullptr});
    values.push_back("ALL");
    int selectedIdx = 0;

    const std::string curLow = toLowerAscii(selectedFamily_);
    for (const auto& fam : reg.families()) {
        const std::string key = toLowerAscii(fam);
        const auto it = counts.find(key);
        const int cnt = (it != counts.end()) ? it->second : 0;
        const bool isSel = (key == curLow);
        if (cnt == 0 && !isSel) continue;
        if (isSel) selectedIdx = static_cast<int>(items.size());
        const auto repIt = repDef.find(key);
        const SolitaireGameDef* previewPtr = (repIt != repDef.end()) ? repIt->second : nullptr;
        items.push_back({fam, std::to_string(cnt), VectorIconId::FamilyTree, previewPtr});
        values.push_back(fam);
    }

    pendingOptionApply_ = [this, values = std::move(values)](int idx) {
        if (idx >= 0 && idx < static_cast<int>(values.size())) {
            selectedFamily_ = values[static_cast<size_t>(idx)];
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter(false);
        }
    };
    optionPicker_.open(std::string(tr("browser.filter.family", "Filter by Family")), std::move(items), selectedIdx);
}

void GameBrowserDialog::openInventorPicker() {
    auto& reg = GameRegistry::instance();
    const auto allMatches = reg.search(searchQuery_, selectedCategory_, selectedMechanic_, selectedVisibility_, selectedFamily_, selectedDecks_, "ALL", selectedSkill_);
    std::unordered_map<std::string, int> counts;
    std::unordered_map<std::string, const SolitaireGameDef*> repDef;
    for (const auto& g : allMatches) {
        for (const auto& slug : g.inventors) {
            const std::string key = toLowerAscii(slug);
            ++counts[key];
            if (repDef.find(key) == repDef.end()) {
                repDef[key] = reg.findById(g.id);
            }
        }
    }

    std::vector<OptionListItem> items;
    std::vector<std::pair<std::string, std::string>> values;
    items.push_back({"All Inventors", std::to_string(allMatches.size()), VectorIconId::GameType, nullptr});
    values.push_back({"ALL", "Inventor"});
    int selectedIdx = 0;

    const std::string curLow = toLowerAscii(selectedInventor_);
    for (const auto& [slug, name] : reg.inventors()) {
        const std::string key = toLowerAscii(slug);
        const auto it = counts.find(key);
        const int cnt = (it != counts.end()) ? it->second : 0;
        const bool isSel = (key == curLow);
        if (cnt == 0 && !isSel) continue;
        if (isSel) selectedIdx = static_cast<int>(items.size());
        const auto repIt = repDef.find(key);
        const SolitaireGameDef* previewPtr = (repIt != repDef.end()) ? repIt->second : nullptr;
        items.push_back({name, std::to_string(cnt), VectorIconId::GameType, previewPtr});
        values.push_back({slug, name});
    }

    pendingOptionApply_ = [this, values = std::move(values)](int idx) {
        if (idx >= 0 && idx < static_cast<int>(values.size())) {
            selectedInventor_ = values[static_cast<size_t>(idx)].first;
            selectedInventorLabel_ = values[static_cast<size_t>(idx)].second;
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter(false);
        }
    };
    optionPicker_.open(std::string(tr("browser.filter.inventor", "Filter by Inventor")), std::move(items), selectedIdx);
}

void GameBrowserDialog::openSkillPicker() {
    auto& reg = GameRegistry::instance();
    const auto allMatches = reg.search(searchQuery_, selectedCategory_, selectedMechanic_, selectedVisibility_, selectedFamily_, selectedDecks_, selectedInventor_, 0);
    std::unordered_map<int, int> counts;
    for (const auto& g : allMatches) {
        ++counts[static_cast<int>(g.skillLevel)];
    }

    std::vector<OptionListItem> items;
    std::vector<int> values;
    items.push_back({"All Skill Levels", std::to_string(allMatches.size()), VectorIconId::Star, nullptr});
    values.push_back(0);
    int selectedIdx = 0;

    for (int s = 1; s <= 5; ++s) {
        const int cnt = counts.count(s) ? counts[s] : 0;
        const bool isSel = (selectedSkill_ == s);
        if (cnt == 0 && !isSel) continue;
        if (isSel) selectedIdx = static_cast<int>(items.size());
        items.push_back({skillLevelLabel(static_cast<uint8_t>(s)), std::to_string(cnt), VectorIconId::Star, nullptr});
        values.push_back(s);
    }

    pendingOptionApply_ = [this, values = std::move(values)](int idx) {
        if (idx >= 0 && idx < static_cast<int>(values.size())) {
            selectedSkill_ = values[static_cast<size_t>(idx)];
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter(false);
        }
    };
    optionPicker_.open(std::string(tr("browser.filter.skill", "Filter by Skill Level")), std::move(items), selectedIdx);
}

void GameBrowserDialog::openMechanicPicker() {
    auto& reg = GameRegistry::instance();
    const auto allMatches = reg.search(searchQuery_, selectedCategory_, "ALL", selectedVisibility_, selectedFamily_, selectedDecks_, selectedInventor_, selectedSkill_);
    std::unordered_map<std::string, int> counts;
    for (const auto& g : allMatches) {
        ++counts[toLowerAscii(g.mechanic)];
    }

    std::vector<OptionListItem> items;
    std::vector<std::string> values;
    int selectedIdx = 0;
    const std::string curLow = toLowerAscii(selectedMechanic_);

    for (const auto& opt : kMechanicOptions) {
        const bool isAll = (std::string(opt.value) == "ALL");
        const int cnt = isAll ? static_cast<int>(allMatches.size())
                              : (counts.count(opt.value) ? counts[opt.value] : 0);
        const bool isSel = (curLow == toLowerAscii(opt.value));
        if (!isAll && cnt == 0 && !isSel) continue;
        if (isSel) selectedIdx = static_cast<int>(items.size());
        items.push_back({opt.label, std::to_string(cnt), iconForMechanic(opt.value), nullptr});
        values.push_back(opt.value);
    }

    pendingOptionApply_ = [this, values = std::move(values)](int idx) {
        if (idx >= 0 && idx < static_cast<int>(values.size())) {
            selectedMechanic_ = values[static_cast<size_t>(idx)];
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter(false);
        }
    };
    optionPicker_.open(std::string(tr("browser.filter.type", "Filter by Game Type")), std::move(items), selectedIdx);
}

void GameBrowserDialog::openVisibilityPicker() {
    auto& reg = GameRegistry::instance();
    const auto allMatches = reg.search(searchQuery_, selectedCategory_, selectedMechanic_, "ALL", selectedFamily_, selectedDecks_, selectedInventor_, selectedSkill_);
    std::unordered_map<std::string, int> counts;
    for (const auto& g : allMatches) {
        std::string v = toLowerAscii(g.visibility);
        if (v == "hidden") v = "closed";
        ++counts[v];
    }

    std::vector<OptionListItem> items;
    std::vector<std::string> values;
    int selectedIdx = 0;
    std::string curLow = toLowerAscii(selectedVisibility_);
    if (curLow == "hidden") curLow = "closed";

    for (const auto& opt : kVisibilityOptions) {
        const bool isAll = (std::string(opt.value) == "ALL");
        const int cnt = isAll ? static_cast<int>(allMatches.size())
                              : (counts.count(opt.value) ? counts[opt.value] : 0);
        const bool isSel = (curLow == toLowerAscii(opt.value));
        if (!isAll && cnt == 0 && !isSel) continue;
        if (isSel) selectedIdx = static_cast<int>(items.size());
        items.push_back({opt.label, std::to_string(cnt), iconForVisibility(opt.value), nullptr});
        values.push_back(opt.value);
    }

    pendingOptionApply_ = [this, values = std::move(values)](int idx) {
        if (idx >= 0 && idx < static_cast<int>(values.size())) {
            selectedVisibility_ = values[static_cast<size_t>(idx)];
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter(false);
        }
    };
    optionPicker_.open(std::string(tr("browser.filter.info", "Filter by Information")), std::move(items), selectedIdx);
}

void GameBrowserDialog::openDecksPicker() {
    auto& reg = GameRegistry::instance();
    const auto allMatches = reg.search(searchQuery_, selectedCategory_, selectedMechanic_, selectedVisibility_, selectedFamily_, 0, selectedInventor_, selectedSkill_);
    std::unordered_map<int, int> counts;
    for (const auto& g : allMatches) {
        ++counts[static_cast<int>(g.decks)];
    }

    std::vector<OptionListItem> items;
    std::vector<int> values;
    items.push_back({"All Decks", std::to_string(allMatches.size()), VectorIconId::DeckStack, nullptr});
    values.push_back(0);
    int selectedIdx = 0;

    for (int d = 1; d <= 4; ++d) {
        const int cnt = counts.count(d) ? counts[d] : 0;
        const bool isSel = (selectedDecks_ == d);
        if (cnt == 0 && !isSel) continue;
        if (isSel) selectedIdx = static_cast<int>(items.size());
        items.push_back({std::to_string(d) + (d == 1 ? " Deck" : " Decks"), std::to_string(cnt), VectorIconId::DeckStack, nullptr});
        values.push_back(d);
    }

    pendingOptionApply_ = [this, values = std::move(values)](int idx) {
        if (idx >= 0 && idx < static_cast<int>(values.size())) {
            selectedDecks_ = values[static_cast<size_t>(idx)];
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter(false);
        }
    };
    optionPicker_.open(std::string(tr("browser.filter.decks", "Filter by Decks")), std::move(items), selectedIdx);
}

void GameBrowserDialog::openSortPicker() {
    std::vector<OptionListItem> items;
    int selectedIdx = 0;
    const auto& recent = SettingsManager::instance().settings().recentGameIds;

    for (const auto mode : kSortModes) {
        if (mode == sortMode_) selectedIdx = static_cast<int>(items.size());
        std::string badge = gameSortModeBadge(mode);
        if (mode == GameSortMode::RecentlyPlayed && !recent.empty()) {
            badge = std::to_string(recent.size());
        }
        items.push_back({gameSortModeLabel(mode), std::move(badge), iconForSortMode(mode), nullptr});
    }

    pendingOptionApply_ = [this](int idx) {
        const int count = static_cast<int>(sizeof(kSortModes) / sizeof(kSortModes[0]));
        if (idx >= 0 && idx < count) {
            sortMode_ = kSortModes[idx];
            auto& sm = SettingsManager::instance();
            sm.settings().librarySortMode = gameSortModeKey(sortMode_);
            sm.save();
            updateFilter(true);
        }
    };
    optionPicker_.open(std::string(tr("browser.sort.title", "Sort Games")), std::move(items), selectedIdx);
}

void GameBrowserDialog::updateFilter(bool preserveHighlight) {
    std::string prevId;
    if (preserveHighlight && highlightedIndex_ >= 0 &&
        highlightedIndex_ < static_cast<int>(filteredGames_.size())) {
        prevId = filteredGames_[static_cast<size_t>(highlightedIndex_)]->id;
    }

    pendingScrollToHighlighted_ = false;
    filteredGames_ = GameRegistry::instance().searchPtrs(
        searchQuery_, selectedCategory_, selectedMechanic_, selectedVisibility_, selectedFamily_, selectedDecks_, selectedInventor_, selectedSkill_);

    const std::string lowerQuery = toLowerAscii(searchQuery_);
    const bool hasQuery = !lowerQuery.empty();
    const auto& sm = SettingsManager::instance();

    std::unordered_map<std::string, size_t> recentRank;
    if (sortMode_ == GameSortMode::RecentlyPlayed) {
        const auto& rec = sm.settings().recentGameIds;
        recentRank.reserve(rec.size());
        for (size_t i = 0; i < rec.size(); ++i) {
            recentRank.emplace(rec[i], i);
        }
    }

    std::stable_sort(filteredGames_.begin(), filteredGames_.end(),
        [&](const SolitaireGameDef* ap, const SolitaireGameDef* bp) {
            const SolitaireGameDef& a = *ap;
            const SolitaireGameDef& b = *bp;
            if (hasQuery) {
                const int ta = searchRelevanceTier(a, lowerQuery);
                const int tb = searchRelevanceTier(b, lowerQuery);
                if (ta != tb) return ta < tb;
            }
            switch (sortMode_) {
                case GameSortMode::NameAsc: {
                    const int cmp = naturalCompare(a.name, b.name);
                    if (cmp != 0) return cmp < 0;
                    break;
                }
                case GameSortMode::NameDesc: {
                    const int cmp = naturalCompare(a.name, b.name);
                    if (cmp != 0) return cmp > 0;
                    break;
                }
                case GameSortMode::FamilyAsc: {
                    const int fcmp = naturalCompare(a.family, b.family);
                    if (fcmp != 0) return fcmp < 0;
                    if (!a.seriesId.empty() && a.seriesId == b.seriesId && a.seriesOrder != b.seriesOrder) {
                        return a.seriesOrder < b.seriesOrder;
                    }
                    break;
                }
                case GameSortMode::DecksAsc: {
                    if (a.decks != b.decks) return a.decks < b.decks;
                    const int ca = effectiveCardCount(a);
                    const int cb = effectiveCardCount(b);
                    if (ca != cb) return ca < cb;
                    break;
                }
                case GameSortMode::DecksDesc: {
                    if (a.decks != b.decks) return a.decks > b.decks;
                    const int ca = effectiveCardCount(a);
                    const int cb = effectiveCardCount(b);
                    if (ca != cb) return ca > cb;
                    break;
                }
                case GameSortMode::FavoritesFirst: {
                    const bool fa = sm.isFavorite(a.id);
                    const bool fb = sm.isFavorite(b.id);
                    if (fa != fb) return fa && !fb;
                    break;
                }
                case GameSortMode::RecentlyPlayed: {
                    const auto ia = recentRank.find(a.id);
                    const auto ib = recentRank.find(b.id);
                    const size_t ra = (ia != recentRank.end()) ? ia->second : std::numeric_limits<size_t>::max();
                    const size_t rb = (ib != recentRank.end()) ? ib->second : std::numeric_limits<size_t>::max();
                    if (ra != rb) return ra < rb;
                    break;
                }
                case GameSortMode::PopularityDesc: {
                    if (a.popularity != b.popularity) return a.popularity > b.popularity;
                    break;
                }
                case GameSortMode::SkillDesc: {
                    if (a.skillLevel != b.skillLevel) return a.skillLevel > b.skillLevel;
                    if (a.popularity != b.popularity) return a.popularity > b.popularity;
                    break;
                }
                case GameSortMode::SkillAsc: {
                    if (a.skillLevel != b.skillLevel) return a.skillLevel < b.skillLevel;
                    if (a.popularity != b.popularity) return a.popularity > b.popularity;
                    break;
                }
                case GameSortMode::InventorAsc: {
                    const int icmp = naturalCompare(a.inventorSort, b.inventorSort);
                    if (icmp != 0) return icmp < 0;
                    break;
                }
            }
            const int ncmp = naturalCompare(a.name, b.name);
            if (ncmp != 0) return ncmp < 0;
            return a.id < b.id;
        });

    if (!prevId.empty()) {
        bool found = false;
        for (size_t i = 0; i < filteredGames_.size(); ++i) {
            if (filteredGames_[i]->id == prevId) {
                highlightedIndex_ = static_cast<int>(i);
                pendingScrollToHighlighted_ = true;
                found = true;
                break;
            }
        }
        if (!found) {
            highlightedIndex_ = std::min(highlightedIndex_, std::max(0, static_cast<int>(filteredGames_.size()) - 1));
        }
    } else if (highlightedIndex_ >= static_cast<int>(filteredGames_.size())) {
        highlightedIndex_ = std::max(0, static_cast<int>(filteredGames_.size()) - 1);
    }

    rebuildValidCharMask();
    syncPreviewToSelection(false);
}

void GameBrowserDialog::rebuildValidCharMask() {
    validCharMask_.clear();
    validCharMask_.active = true;

    std::string q = searchQuery_;
    for (char& c : q) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    auto scanField = [&](const std::string& field) {
        if (field.empty()) return;
        if (q.empty()) {
            for (char c : field) {
                validCharMask_.allowChar(c);
            }
            return;
        }
        std::string low = field;
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        size_t pos = low.find(q, 0);
        while (pos != std::string::npos) {
            const size_t nextIdx = pos + q.size();
            if (nextIdx < low.size()) {
                validCharMask_.allowChar(low[nextIdx]);
            }
            pos = low.find(q, pos + 1);
        }
    };

    for (const SolitaireGameDef* gp : filteredGames_) {
        const auto& g = *gp;
        scanField(g.name);
        scanField(g.family);
        scanField(g.seriesName);
        scanField(g.mechanic);
        scanField(g.visibility);
        scanField(g.description);
        for (const auto& alt : g.alternateNames) scanField(alt);
        for (const auto& tag : g.tags) scanField(tag);
    }
}

void GameBrowserDialog::ensureVisible(int index, bool animate) {
    if (index < 0 || index >= static_cast<int>(filteredGames_.size())) return;
    const float cardPad = 6.0f;
    const float cardH = 50.0f;
    const float cardTop = static_cast<float>(index) * (cardH + cardPad);
    const float cardBottom = cardTop + cardH;
    const float visibleH = std::max(10.0f, cardsAreaH_ - cardPad * 2.0f);
    scroller_.ensureRangeVisible(cardTop, cardBottom, visibleH, animate);
}

bool GameBrowserDialog::launchGameDef(const SolitaireGameDef& def, AudioFoleyEngine& foley) {
    const SolitaireGameDef sel = def;
    activeGameId_ = sel.id;
    lastClickedIndex_ = -1;
    SettingsManager::instance().recordRecentGame(sel.id);
    close();

    if (SettingsManager::instance().settings().guaranteeSolvable && onSolvableSelected) {
        foley.triggerSound(FoleySound::Shuffle, 0.9f);
        onSolvableSelected(sel);
    } else {
        foley.triggerSound(FoleySound::Deal, 0.85f);
        if (onGameSelected) onGameSelected(sel);
    }
    return true;
}

bool GameBrowserDialog::launchSelectedGame(AudioFoleyEngine& foley) {
    if (filteredGames_.empty() || highlightedIndex_ < 0 ||
        highlightedIndex_ >= static_cast<int>(filteredGames_.size())) {
        return false;
    }

    return launchGameDef(*filteredGames_[static_cast<size_t>(highlightedIndex_)], foley);
}

void GameBrowserDialog::render(
    eatsbits::ui::BatchRenderer2D& r,
    float screenW,
    float screenH,
    float mouseX,
    float mouseY,
    const ThemePalette& pal,
    float safeTop,
    float safeRight,
    float safeBottom,
    float safeLeft
) {
    if (!isOpen_ && openAnim_ <= 0.001f) return;

    const float rawMouseX = mouseX;
    const float rawMouseY = mouseY;
    if (!isOpen_ || optionPicker_.isOpen()) {
        // Prevent hover highlights from bleeding through during close transition or behind nested picker overlay
        mouseX = -1000.0f;
        mouseY = -1000.0f;
    }

    cursorBlinkTimer_ += 0.016f;

    const float animT = std::clamp(openAnim_, 0.0f, 1.0f);
    const float animInv = 1.0f - animT;
    const float animEase = 1.0f - animInv * animInv * animInv;

    // 1. Semi-transparent backdrop overlay
    r.drawRect(0.0f, 0.0f, screenW, screenH, 0.0f, 0.0f, 0.0f, 0.65f * animEase);

    eatsbits::ui::BatchRenderer2D::UiAnimScope uiAnim(
        r, 0.0f, (1.0f - animEase) * 14.0f, 0.94f + 0.06f * animEase,
        screenW * 0.5f, screenH * 0.5f, animEase
    );

    // 2. Safe-area-aware responsive chassis sizing (always centered & strictly clamped inside screen)
    const float edgePadX = (screenW < 720.0f) ? 8.0f : 14.0f;
    const float edgePadY = (screenH < 520.0f) ? 6.0f : 12.0f;
    const float usableLeft = std::max(edgePadX, safeLeft + 6.0f);
    const float usableRight = screenW - std::max(edgePadX, safeRight + 6.0f);
    const float usableTop = std::max(edgePadY, safeTop + 6.0f);
    const float usableBottom = screenH - std::max(edgePadY, safeBottom + 6.0f);
    const float usableW = std::max(240.0f, usableRight - usableLeft);
    const float usableH = std::max(220.0f, usableBottom - usableTop);

    isMobileLayout_ = (usableW < 700.0f) || (screenW < screenH);
    const bool isMobile = isMobileLayout_;
    const bool isShortViewport = (usableH < 500.0f);

    if (!keypadUserToggled_) {
        // Only auto-open the in-engine keypad on portrait mobile where there is ample vertical room
        keypadVisible_ = (isMobile && !isShortViewport);
        if (isMobile) {
            previewCollapsedMobile_ = true;
        }
    }
    if (classicViewMode_) {
        // Maintain a roughly square (~0.96 W:H) radial chassis across both landscape and portrait
        // viewports so the 5 games always orbit cleanly around the centered live game demo.
        const float targetFrac = isShortViewport
            ? 0.98f
            : (isMobile ? (safeTop > 1.0f ? 0.96f : 0.92f) : 0.90f);
        const float maxW = std::min(usableW * (isMobile ? 1.0f : targetFrac), 660.0f);
        const float maxH = std::min(usableH * targetFrac, 690.0f);
        constexpr float kClassicAspect = 0.96f;
        float h = std::min(maxH, maxW / kClassicAspect);
        float w = h * kClassicAspect;
        const float minW = std::min(usableW, 356.0f);
        const float minH = std::min(usableH, 380.0f);
        if (w < minW) {
            w = minW;
            h = std::min(maxH, std::max(h, minH));
        }
        if (h < minH) {
            h = minH;
            w = std::min(usableW, std::max(w, minW));
        }
        dialogW_ = std::floor(w);
        dialogH_ = std::floor(h);
        dialogX_ = std::floor(usableLeft + (usableW - dialogW_) * 0.5f);
        dialogY_ = std::floor(usableTop + (usableH - dialogH_) * 0.5f);
    } else if (isMobile) {
        dialogW_ = std::min(usableW, 560.0f);
        dialogH_ = std::min(usableH * (safeTop > 1.0f ? 0.96f : 0.92f), 740.0f);
        dialogX_ = std::floor(usableLeft + (usableW - dialogW_) * 0.5f);
        dialogY_ = std::floor(usableTop + (usableH - dialogH_) * 0.5f);
    } else {
        const float targetFrac = isShortViewport ? 0.98f : 0.88f;
        dialogW_ = std::clamp(usableW * targetFrac, std::min(usableW, 680.0f), std::min(usableW, 1080.0f));
        dialogH_ = std::clamp(usableH * targetFrac, std::min(usableH, 280.0f), std::min(usableH, 680.0f));
        dialogX_ = std::floor(usableLeft + (usableW - dialogW_) * 0.5f);
        dialogY_ = std::floor(usableTop + (usableH - dialogH_) * 0.5f);
    }

    // Final hard clamp so top/bottom/sides can never bleed offscreen even on tiny viewports
    dialogW_ = std::min(dialogW_, std::max(240.0f, screenW - 8.0f));
    dialogH_ = std::min(dialogH_, std::max(200.0f, screenH - 8.0f));
    dialogX_ = std::clamp(dialogX_, usableLeft, std::max(usableLeft, usableRight - dialogW_));
    dialogY_ = std::clamp(dialogY_, usableTop, std::max(usableTop, usableBottom - dialogH_));

    liveDemo_.clearHitRects();
    collapseBtnRect_ = {};

    eatsbits::ui::LightSource2D light{screenW * 0.5f, -200.0f, 1.0f};
    r.drawRectDropShadow(dialogX_, dialogY_, dialogW_, dialogH_, 12.0f, 22.0f, light, 0.68f);
    r.drawRoundedRectGradient(
        dialogX_, dialogY_, dialogW_, dialogH_, 10.0f,
        pal.woodR0 + 0.06f, pal.woodG0 + 0.05f, pal.woodB0 + 0.04f,
        pal.woodR1 + 0.02f, pal.woodG1 + 0.02f, pal.woodB1 + 0.02f,
        0.98f, 6
    );

    // Animated SolEngine Clockwork Logo backdrop in Classic View, clipped cleanly to dialog boundaries
    if (classicViewMode_) {
        auto logoScissor = r.makeScissorScope(dialogX_ + 2.0f, dialogY_ + 2.0f, dialogW_ - 4.0f, dialogH_ - 4.0f);
        const float logoCx = dialogX_ + dialogW_ * 0.5f;
        const float logoCy = dialogY_ + dialogH_ * 0.52f;
        const float logoRadius = std::min(dialogW_, dialogH_) * 0.48f;
        clockwork_ui::ClockworkLogoConfig logoCfg;
        logoCfg.animated = true;
        logoCfg.useSceneLight = true;
        logoCfg.gearOnly = true;
        logoCfg.alpha = 0.24f;
        clockwork_ui::drawClockworkLogo(r, logoCx, logoCy, logoRadius, animTime_ * 0.35f, logoCfg);
    }

    r.drawRoundedRectOutline(dialogX_, dialogY_, dialogW_, dialogH_, 10.0f, pal.trimR, pal.trimG, pal.trimB, 0.95f, 1.8f, 6);

    // 3. Header title + Classic / Library mode switcher + Close [X]
    const float headerPadX = isMobile ? 12.0f : 20.0f;
    const float headerTopPad = isShortViewport ? 9.0f : 14.0f;
    const float titleFont = isShortViewport ? 13.0f : 15.0f;
    float curY = dialogY_ + headerTopPad;
    const float closeBtnSize = isShortViewport ? 24.0f : 26.0f;
    const float closeBtnX = dialogX_ + dialogW_ - closeBtnSize - (isMobile ? 10.0f : 14.0f);
    const float closeBtnY = dialogY_ + (isShortViewport ? 7.0f : 11.0f);
    closeBtnRect_ = {closeBtnX, closeBtnY, closeBtnSize, closeBtnSize};

    // Segmented mode toggle: [Grid Classic] [List Library]
    const float segH = isShortViewport ? 22.0f : 24.0f;
    const float segY = dialogY_ + (isShortViewport ? 8.0f : 12.0f);
    const float segFont = isMobile ? 9.0f : 9.6f;
    const std::string classicLblStr(tr("browser.mode.classic", "Classic"));
    const std::string libraryLblStr((isMobile || (classicViewMode_ && dialogW_ < 560.0f))
        ? tr("browser.mode.all", "All")
        : tr("browser.mode.library", "Library"));
    const char* classicLbl = classicLblStr.c_str();
    const char* libraryLbl = libraryLblStr.c_str();
    const float segIco = 12.0f;
    const float classicSegW = eatsbits::ui::glyph::getVectorTextWidth(segFont, classicLbl) + segIco + 18.0f;
    const float librarySegW = eatsbits::ui::glyph::getVectorTextWidth(segFont, libraryLbl) + segIco + 18.0f;
    const float segTotalW = classicSegW + librarySegW + 4.0f;
    const float segX = closeBtnX - segTotalW - (isMobile ? 8.0f : 12.0f);
    modeClassicBtnRect_ = {segX + 2.0f, segY + 2.0f, classicSegW, segH - 4.0f};
    modeLibraryBtnRect_ = {segX + 2.0f + classicSegW, segY + 2.0f, librarySegW, segH - 4.0f};

    r.drawRoundedRect(segX, segY, segTotalW, segH, 6.0f, 0.07f, 0.06f, 0.05f, 0.92f, 4);
    r.drawRoundedRectOutline(segX, segY, segTotalW, segH, 6.0f, pal.trimR, pal.trimG, pal.trimB, 0.55f, 1.0f, 4);

    auto drawModeSeg = [&](const RectF& rc, VectorIconId ico, const char* lbl, bool active) {
        const bool hov = rc.contains(mouseX, mouseY);
        if (active) {
            r.drawRoundedRect(rc.x, rc.y, rc.w, rc.h, 4.5f,
                              pal.accentR * 0.34f + pal.woodR0 * 0.66f,
                              pal.accentG * 0.34f + pal.woodG0 * 0.66f,
                              pal.accentB * 0.34f + pal.woodB0 * 0.66f, 0.96f, 3);
            r.drawRoundedRectOutline(rc.x, rc.y, rc.w, rc.h, 4.5f, pal.accentR, pal.accentG, pal.accentB, 0.95f, 1.1f, 3);
        } else if (hov) {
            r.drawRoundedRect(rc.x, rc.y, rc.w, rc.h, 4.5f,
                              pal.woodR0 + 0.08f, pal.woodG0 + 0.06f, pal.woodB0 + 0.05f, 0.85f, 3);
        }
        const float tr = active ? pal.accentR : (hov ? 0.96f : 0.78f);
        const float tg = active ? pal.accentG : (hov ? 0.94f : 0.76f);
        const float tb = active ? pal.accentB : (hov ? 0.88f : 0.70f);
        VectorIconRenderer::instance().renderIcon(r, ico, rc.x + 6.0f, rc.y + (rc.h - segIco) * 0.5f, segIco, segIco, tr, tg, tb, 0.96f);
        eatsbits::ui::glyph::drawVectorText(r, lbl, rc.x + 6.0f + segIco + 5.0f, rc.y + (rc.h - segFont) * 0.5f - 0.5f,
                                            segFont, tr, tg, tb, 0.98f);
    };
    drawModeSeg(modeClassicBtnRect_, VectorIconId::GridView, classicLbl, classicViewMode_);
    drawModeSeg(modeLibraryBtnRect_, VectorIconId::ListView, libraryLbl, !classicViewMode_);

    const std::string rawTitleStr(classicViewMode_
        ? tr("browser.title.classic", "CLASSIC SOLITAIRE")
        : tr("browser.title.library", "SOLITAIRE GAME LIBRARY"));
    const char* rawTitle = rawTitleStr.c_str();
    const std::string headerTitle = truncateTextToWidth(
        rawTitle, titleFont, std::max(64.0f, (segX - 10.0f) - (dialogX_ + headerPadX)));
    eatsbits::ui::glyph::drawVectorText(r, headerTitle.c_str(), dialogX_ + headerPadX, curY, titleFont, pal.accentR, pal.accentG, pal.accentB, 1.0f);

    // Close [X] button top right (Clockwork circled X icon)
    const bool closeHov = closeBtnRect_.contains(mouseX, mouseY);
    clockwork_ui::drawClockworkCloseButton(r, closeBtnX, closeBtnY, closeBtnSize, closeHov);

    browseAllBtnRect_ = {};
    classicGridAreaRect_ = {};

    // =========================================================================
    // CLASSIC VIEW (Hardwood 3-style visual showcase + folded micro-variants)
    // =========================================================================
    if (classicViewMode_) {
        curY += isShortViewport ? 22.0f : 28.0f;
        const float innerX = dialogX_ + headerPadX;
        const float innerW = dialogW_ - headerPadX * 2.0f;
        const float footerH = isShortViewport ? 40.0f : 48.0f;

        // Classic Body: Centered Raw Live Gameplay Demo with 5 Frameless Games & Giant Cogwheel Backdrop
        const float bodyY = curY;
        const float bodyH = std::max(140.0f, (dialogY_ + dialogH_ - footerH) - bodyY);
        const auto& reg = GameRegistry::instance();
        const SolitaireGameDef* selDef = activeClassicGameDef();

        classicGridAreaRect_ = {innerX, bodyY, innerW, bodyH};
        classicScroller_.setBounds(bodyH, bodyH);

        const float cx = innerX + innerW * 0.5f;
        const float cy = bodyY + bodyH * 0.55f;

        const bool compactClassic = (dialogW_ < 580.0f);

        // 1. Centered raw live gameplay demo sized to sit comfortably inside the 5 orbiting selectors
        const float demoW = std::floor(innerW * 0.66f);
        const float demoH = std::floor(bodyH * 0.54f);
        const float demoX = std::floor(cx - demoW * 0.5f);
        const float demoY = std::floor(cy - demoH * 0.5f);

        LiveDemoStage::RenderOptions rawOpts{};
        rawOpts.rawGameplayOnly = true;
        liveDemo_.render(r, demoX, demoY, demoW, demoH, mouseX, mouseY, pal, rawOpts);

        r.drawRoundedRectOutline(demoX, demoY, demoW, demoH, 8.0f, pal.trimR, pal.trimG, pal.trimB, 0.42f, 1.2f, 4);

        // 2. Five frameless game nodes orbiting the demo in a radial pattern:
        //    Klondike (top-center), FreeCell over Spider (left-aligned), Pyramid over Golf (right-aligned)
        const float nodeW = std::clamp(std::floor(innerW * 0.315f), 116.0f, 196.0f);

        const float titleFontSz = compactClassic ? 14.0f : (isShortViewport ? 14.5f : 15.5f);
        const float vFont = compactClassic ? 9.8f : 10.2f;
        const float titleRowH = titleFontSz + 5.0f;
        const float pillH = compactClassic ? 20.0f : 21.0f;
        const float pillGapY = compactClassic ? 4.0f : 4.5f;
        const float rowGap1 = compactClassic ? 4.0f : 5.0f;
        const float rowGap2 = compactClassic ? 5.0f : 5.5f;

        // Per-game layout icon (auto-clamped on compact/short viewports so stacked rows never overlap)
        const float baseIcoH = compactClassic ? 42.0f : (isShortViewport ? 42.0f : 50.0f);
        const float maxIcoHForViewport = std::max(26.0f, (bodyH - 22.0f) * 0.5f - (rowGap1 + titleRowH + rowGap2 + pillH * 2.0f + pillGapY + 6.0f));
        const float icoH = std::floor(std::min(baseIcoH, maxIcoHForViewport));
        const float icoW = std::floor(icoH * 1.333f);

        auto computeNodeH = [&](size_t subCount) -> float {
            const float subH = (subCount > 0)
                ? (rowGap2 + static_cast<float>(subCount) * pillH + static_cast<float>(subCount - 1) * pillGapY)
                : 0.0f;
            return icoH + rowGap1 + titleRowH + subH + 4.0f;
        };

        const float sidePadX = compactClassic ? 2.0f : 6.0f;
        const float leftX = std::floor(innerX + sidePadX);
        const float rightX = std::floor(innerX + innerW - nodeW - sidePadX);
        const float topX = std::floor(cx - nodeW * 0.5f);

        const float maxTwoSubH = computeNodeH(2);
        const float oneSubH = computeNodeH(1);
        const float topY = std::floor(bodyY + (compactClassic ? 2.0f : 4.0f));
        const float lowerY = std::floor(bodyY + bodyH - maxTwoSubH - (compactClassic ? 2.0f : 4.0f));
        const float idealUpperY = std::floor(bodyY + bodyH * 0.16f);
        const float upperY = std::floor(std::clamp(idealUpperY, bodyY + 4.0f, std::max(bodyY + 4.0f, lowerY - oneSubH - 8.0f)));

        const size_t nTiles = std::min<size_t>(classicTiles_.size(), 5);
        for (size_t i = 0; i < nTiles; ++i) {
            auto& tile = classicTiles_[i];
            const size_t vCount = tile.variants.size();
            const size_t subCount = (vCount > 1) ? (vCount - 1) : 0;
            const bool isSelectedCard = (static_cast<int>(i) == classicSelectedTile_);
            const size_t visibleSubCount = isSelectedCard ? subCount : 0;
            const float nodeH = computeNodeH(visibleSubCount);

            // Order in rebuildClassicTiles(): 0=Klondike, 1=Pyramid, 2=Golf, 3=Spider, 4=FreeCell
            float nx = topX;
            float ny = topY;
            if (i == 0) {        // Klondike: top-center
                nx = topX;
                ny = topY;
            } else if (i == 4) { // FreeCell: upper-left (horizontally aligned with Spider)
                nx = leftX;
                ny = upperY;
            } else if (i == 3) { // Spider: lower-left (horizontally aligned with FreeCell)
                nx = leftX;
                ny = lowerY;
            } else if (i == 1) { // Pyramid: upper-right (horizontally aligned with Golf)
                nx = rightX;
                ny = upperY;
            } else if (i == 2) { // Golf: lower-right (horizontally aligned with Pyramid)
                nx = rightX;
                ny = lowerY;
            }
            const RectF rc{nx, ny, nodeW, nodeH};
            tile.tileRect = rc;

            const int selV = std::clamp(tile.selectedVariant, 0, static_cast<int>(tile.variants.size()) - 1);
            const auto& activeVar = tile.variants[static_cast<size_t>(selV)];
            const SolitaireGameDef* def = reg.findById(activeVar.gameId);
            const bool isAct = (activeVar.gameId == activeGameId_);
            const bool tileHov = rc.contains(mouseX, mouseY);

            // Row 1 (centered): Larger procedural mini-layout icon above the game name
            const float icoX = std::floor(rc.x + (rc.w - icoW) * 0.5f);
            const float icoY = rc.y + 2.0f;
            if (def != nullptr) {
                vector_icon::drawGameLayoutIcon(
                    r, *def, icoX, icoY, icoW, icoH,
                    isAct ? 0.42f : pal.accentR,
                    isAct ? 0.96f : pal.accentG,
                    isAct ? 0.52f : pal.accentB,
                    (isSelectedCard || tileHov) ? pal.accentR : pal.trimR,
                    (isSelectedCard || tileHov) ? pal.accentG : pal.trimG,
                    (isSelectedCard || tileHov) ? pal.accentB : pal.trimB,
                    (isSelectedCard || tileHov) ? 1.0f : 0.92f,
                    true
                );
                if (isSelectedCard || tileHov || isAct) {
                    r.drawRoundedRectOutline(
                        icoX - 1.0f, icoY - 1.0f, icoW + 2.0f, icoH + 2.0f, 5.5f,
                        isAct ? 0.35f : pal.accentR,
                        isAct ? 0.95f : pal.accentG,
                        isAct ? 0.45f : pal.accentB,
                        isSelectedCard ? 0.95f : 0.65f, isSelectedCard ? 1.6f : 1.1f, 4
                    );
                }
            }

            // Row 2 (centered): [Game Name] [★]
            const float starW = compactClassic ? 15.0f : 16.5f;
            const float maxTitleW = std::max(56.0f, rc.w - starW - 14.0f);
            const std::string dispTitle = truncateTextToWidth(tile.title, titleFontSz, maxTitleW);
            const float titleW = eatsbits::ui::glyph::getVectorTextWidth(titleFontSz, dispTitle.c_str());
            const float headerRowW = titleW + 6.0f + starW;
            const float headerStartX = std::floor(rc.x + (rc.w - headerRowW) * 0.5f);
            const float headerY = icoY + icoH + rowGap1;

            const float haloPadX = 9.0f;
            const float haloPadY = 2.0f;
            r.drawRoundedRect(
                headerStartX - haloPadX, headerY - haloPadY,
                headerRowW + haloPadX * 2.0f, titleRowH + haloPadY * 2.0f,
                (titleRowH + haloPadY * 2.0f) * 0.5f,
                0.04f, 0.035f, 0.03f, (isSelectedCard || tileHov) ? 0.82f : 0.60f, 5
            );
            if (isSelectedCard || tileHov || isAct) {
                r.drawRoundedRectOutline(
                    headerStartX - haloPadX, headerY - haloPadY,
                    headerRowW + haloPadX * 2.0f, titleRowH + haloPadY * 2.0f,
                    (titleRowH + haloPadY * 2.0f) * 0.5f,
                    isAct ? 0.35f : pal.accentR,
                    isAct ? 0.95f : pal.accentG,
                    isAct ? 0.45f : pal.accentB,
                    (isSelectedCard && selV == 0) ? 0.95f : 0.55f,
                    (isSelectedCard && selV == 0) ? 1.45f : 1.0f, 5
                );
            }

            // Drop-shadowed game title
            const float titleX = headerStartX;
            const float titleY = headerY + (titleRowH - titleFontSz) * 0.5f - 0.5f;
            eatsbits::ui::glyph::drawVectorText(
                r, dispTitle.c_str(), titleX + 1.2f, titleY + 1.2f, titleFontSz,
                0.02f, 0.015f, 0.01f, 0.85f);
            eatsbits::ui::glyph::drawVectorText(
                r, dispTitle.c_str(), titleX, titleY, titleFontSz,
                isAct ? 0.42f : ((isSelectedCard || tileHov) ? pal.accentR : 0.98f),
                isAct ? 1.0f  : ((isSelectedCard || tileHov) ? pal.accentG : 0.95f),
                isAct ? 0.52f : ((isSelectedCard || tileHov) ? pal.accentB : 0.88f), 1.0f);

            // Favorite star next to title
            const float starX = titleX + titleW + 6.0f;
            const float starY = headerY + (titleRowH - starW) * 0.5f;
            tile.starRect = {starX - 2.0f, starY - 2.0f, starW + 4.0f, starW + 4.0f};
            const bool isFav = SettingsManager::instance().isFavorite(activeVar.gameId);
            const bool sHov = tile.starRect.contains(mouseX, mouseY);
            vector_icon::drawStar(
                r, starX + starW * 0.5f, starY + starW * 0.5f, compactClassic ? 5.8f : 6.4f,
                isFav ? pal.accentR : 0.0f, isFav ? pal.accentG : 0.0f, isFav ? pal.accentB : 0.0f, isFav ? 1.0f : 0.0f,
                isFav ? pal.accentR : pal.trimR, isFav ? pal.accentG : pal.trimG, isFav ? pal.accentB : pal.trimB,
                (isFav || sHov) ? 0.98f : 0.62f, 1.3f
            );

            // Row 3+ (centered, stacked one per line): micro-variant sub-option pills (shown only for selected family)
            for (auto& vopt : tile.variants) {
                vopt.rect = {};
            }
            float pillY = headerY + titleRowH + rowGap2;
            for (size_t si = 0; si < visibleSubCount; ++si) {
                const size_t vi = si + 1;
                auto& vopt = tile.variants[vi];
                const float infW = vopt.isInfinite ? 12.5f : 0.0f;
                const std::string vLbl = truncateTextToWidth(vopt.label, vFont, std::max(40.0f, rc.w - 18.0f - infW));
                const float tw = eatsbits::ui::glyph::getVectorTextWidth(vFont, vLbl.c_str());
                const float pw = std::clamp(tw + infW + (compactClassic ? 16.0f : 18.0f), 54.0f, rc.w - 4.0f);
                const float vx = std::floor(rc.x + (rc.w - pw) * 0.5f);
                vopt.rect = {vx, pillY, pw, pillH};
                const bool vSel = (isSelectedCard && static_cast<int>(vi) == selV);
                const bool vHov = vopt.rect.contains(mouseX, mouseY);

                r.drawRoundedRect(
                    vx, pillY, pw, pillH, pillH * 0.5f,
                    vSel ? (pal.accentR * 0.36f + 0.05f) : (vHov ? 0.14f : 0.04f),
                    vSel ? (pal.accentG * 0.36f + 0.04f) : (vHov ? 0.12f : 0.035f),
                    vSel ? (pal.accentB * 0.36f + 0.03f) : (vHov ? 0.10f : 0.03f),
                    vSel ? 0.94f : 0.82f, 4
                );
                r.drawRoundedRectOutline(
                    vx, pillY, pw, pillH, pillH * 0.5f,
                    vSel ? pal.accentR : (vHov ? pal.accentR : pal.trimR),
                    vSel ? pal.accentG : (vHov ? pal.accentG : pal.trimG),
                    vSel ? pal.accentB : (vHov ? pal.accentB : pal.trimB),
                    vSel ? 0.98f : (vHov ? 0.88f : 0.54f), vSel ? 1.3f : 0.95f, 4
                );

                float drawX = vx + (pw - (tw + infW)) * 0.5f;
                const float tr = vSel ? pal.accentR : (vHov ? 0.98f : 0.92f);
                const float tg = vSel ? pal.accentG : (vHov ? 0.96f : 0.89f);
                const float tb = vSel ? pal.accentB : (vHov ? 0.90f : 0.82f);
                if (vopt.isInfinite) {
                    VectorIconRenderer::instance().renderIcon(
                        r, VectorIconId::Infinity, drawX, pillY + (pillH - 10.0f) * 0.5f, 10.0f, 10.0f, tr, tg, tb, 0.98f);
                    drawX += infW;
                }
                eatsbits::ui::glyph::drawVectorText(
                    r, vLbl.c_str(), drawX, pillY + (pillH - vFont) * 0.5f - 0.5f, vFont, tr, tg, tb, 0.98f);
                pillY += pillH + pillGapY;
            }
        }

        // Classic Footer: [Browse Full Library (N)] on left + [Solvable] + [► Play] on right
        const float btnH = isShortViewport ? 25.0f : 28.0f;
        const float footerY = dialogY_ + dialogH_ - (footerH + btnH) * 0.5f;

        // [ ► Play ] button (bottom right)
        const float playBtnW = isShortViewport ? 82.0f : 92.0f;
        const float playBtnX = innerX + innerW - playBtnW;
        playBtnRect_ = {playBtnX, footerY, playBtnW, btnH};
        const bool hasSel = (selDef != nullptr);
        const bool playHov = hasSel && playBtnRect_.contains(mouseX, mouseY);
        const float playAlpha = hasSel ? 0.98f : 0.45f;

        r.drawRoundedRect(
            playBtnX, footerY, playBtnW, btnH, 5.0f,
            hasSel ? (pal.accentR * (playHov ? 0.36f : 0.24f) + pal.woodR0 * 0.72f) : pal.woodR0 + 0.02f,
            hasSel ? (pal.accentG * (playHov ? 0.36f : 0.24f) + pal.woodG0 * 0.72f) : pal.woodG0 + 0.02f,
            hasSel ? (pal.accentB * (playHov ? 0.36f : 0.24f) + pal.woodB0 * 0.72f) : pal.woodB0 + 0.02f,
            playAlpha, 4);
        r.drawRoundedRectOutline(
            playBtnX, footerY, playBtnW, btnH, 5.0f,
            (hasSel && playHov) ? pal.accentR : pal.trimR,
            (hasSel && playHov) ? pal.accentG : pal.trimG,
            (hasSel && playHov) ? pal.accentB : pal.trimB,
            hasSel ? (playHov ? 1.0f : 0.85f) : 0.35f, playHov ? 1.5f : 1.2f, 4);

        const std::string playLblStr(tr("browser.btn.play", "Play"));
        const float playTxtW = eatsbits::ui::glyph::getVectorTextWidth(11.0f, playLblStr);
        const float triW = 8.0f;
        const float triGap = 7.0f;
        const float contentStartX = playBtnX + (playBtnW - (triW + triGap + playTxtW)) * 0.5f;
        const float triCy = footerY + btnH * 0.5f;
        r.drawTriangle(contentStartX, triCy - 4.5f, contentStartX, triCy + 4.5f, contentStartX + triW, triCy,
                       pal.accentR, pal.accentG, pal.accentB, playAlpha);
        eatsbits::ui::glyph::drawVectorText(r, playLblStr, contentStartX + triW + triGap, footerY + (btnH - 11.0f) * 0.5f - 0.5f,
                                            11.0f, pal.accentR, pal.accentG, pal.accentB, playAlpha);

        // Solvable toggle switch left of Play
        const bool solvableOn = SettingsManager::instance().settings().guaranteeSolvable;
        const std::string solvableLblStr(tr("browser.toggle.solvable", "Solvable"));
        const float labelTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, solvableLblStr);
        const float trackW = 36.0f;
        const float trackH = 18.0f;
        const float labelGap = 8.0f;
        const float toggleTotalW = labelTxtW + labelGap + trackW;
        const float toggleX = playBtnX - toggleTotalW - (isMobile ? 10.0f : 16.0f);
        solvableToggleRect_ = {toggleX - 4.0f, footerY, toggleTotalW + 8.0f, btnH};
        const bool toggleHov = solvableToggleRect_.contains(mouseX, mouseY);
        eatsbits::ui::glyph::drawVectorText(
            r, solvableLblStr, toggleX, footerY + (btnH - 10.5f) * 0.5f, 10.5f,
            solvableOn ? pal.accentR : (toggleHov ? 0.95f : 0.82f),
            solvableOn ? pal.accentG : (toggleHov ? 0.93f : 0.80f),
            solvableOn ? pal.accentB : (toggleHov ? 0.88f : 0.74f), 0.95f);
        const float trackX = toggleX + labelTxtW + labelGap;
        const float trackY = footerY + (btnH - trackH) * 0.5f;
        r.drawRoundedRect(
            trackX, trackY, trackW, trackH, trackH * 0.5f,
            solvableOn ? (pal.accentR * 0.40f + pal.woodR0 * 0.60f) : (pal.woodR0 + (toggleHov ? 0.06f : 0.02f)),
            solvableOn ? (pal.accentG * 0.40f + pal.woodG0 * 0.60f) : (pal.woodG0 + (toggleHov ? 0.05f : 0.02f)),
            solvableOn ? (pal.accentB * 0.40f + pal.woodB0 * 0.60f) : (pal.woodB0 + (toggleHov ? 0.04f : 0.01f)),
            0.96f, 6);
        r.drawRoundedRectOutline(
            trackX, trackY, trackW, trackH, trackH * 0.5f,
            (solvableOn || toggleHov) ? pal.accentR : pal.trimR,
            (solvableOn || toggleHov) ? pal.accentG : pal.trimG,
            (solvableOn || toggleHov) ? pal.accentB : pal.trimB,
            solvableOn ? 0.95f : 0.65f, 1.2f, 6);
        const float knobCx = solvableOn ? (trackX + trackW - 9.0f) : (trackX + 9.0f);
        r.drawCircle(knobCx, trackY + trackH * 0.5f, 6.5f,
                     solvableOn ? pal.accentR : 0.78f,
                     solvableOn ? pal.accentG : 0.75f,
                     solvableOn ? pal.accentB : 0.70f, 1.0f, 16);

        // Browse Full Library button on left
        const float maxBrowseW = std::max(90.0f, toggleX - innerX - 12.0f);
        const std::string browseTxt = compactClassic
            ? trf("browser.btn.library_short", "Library ({0})", {std::to_string(reg.allGames().size())})
            : trf("browser.btn.browse_all", "Browse Full Library ({0})", {std::to_string(reg.allGames().size())});
        const float browseTw = eatsbits::ui::glyph::getVectorTextWidth(10.0f, browseTxt.c_str());
        const float browseW = std::min(maxBrowseW, browseTw + 34.0f);
        browseAllBtnRect_ = {innerX, footerY, browseW, btnH};
        const bool bHov = browseAllBtnRect_.contains(mouseX, mouseY);
        r.drawRoundedRect(browseAllBtnRect_.x, browseAllBtnRect_.y, browseAllBtnRect_.w, browseAllBtnRect_.h, 5.0f,
                          pal.accentR * (bHov ? 0.30f : 0.16f) + pal.woodR0 * 0.78f,
                          pal.accentG * (bHov ? 0.30f : 0.16f) + pal.woodG0 * 0.78f,
                          pal.accentB * (bHov ? 0.30f : 0.16f) + pal.woodB0 * 0.78f, 0.96f, 4);
        r.drawRoundedRectOutline(browseAllBtnRect_.x, browseAllBtnRect_.y, browseAllBtnRect_.w, browseAllBtnRect_.h, 5.0f,
                                 bHov ? pal.accentR : pal.trimR,
                                 bHov ? pal.accentG : pal.trimG,
                                 bHov ? pal.accentB : pal.trimB,
                                 bHov ? 0.98f : 0.70f, bHov ? 1.4f : 1.1f, 4);
        VectorIconRenderer::instance().renderIcon(
            r, VectorIconId::ListView, browseAllBtnRect_.x + 9.0f, browseAllBtnRect_.y + (btnH - 13.0f) * 0.5f, 13.0f, 13.0f,
            pal.accentR, pal.accentG, pal.accentB, 0.98f);
        const std::string dispBrowse = truncateTextToWidth(browseTxt, 10.0f, browseW - 30.0f);
        eatsbits::ui::glyph::drawVectorText(
            r, dispBrowse.c_str(), browseAllBtnRect_.x + 26.0f, browseAllBtnRect_.y + (btnH - 10.0f) * 0.5f - 0.5f,
            10.0f, pal.accentR, pal.accentG, pal.accentB, 0.98f);

        return;
    }

    // 4. Search bar
    curY += isShortViewport ? 24.0f : 28.0f;
    searchBoxY_ = curY;
    const float searchBoxX = dialogX_ + headerPadX;
    const float searchBoxW = dialogW_ - headerPadX * 2.0f;
    const float searchBoxH = isShortViewport ? 28.0f : 32.0f;
    searchBoxRect_ = {searchBoxX, curY, searchBoxW, searchBoxH};
    r.drawRoundedRect(searchBoxX, curY, searchBoxW, searchBoxH, 4.0f, 0.08f, 0.07f, 0.06f, 0.95f, 4);
    r.drawRoundedRectOutline(searchBoxX, curY, searchBoxW, searchBoxH, 4.0f,
                             searchFocused_ ? pal.accentR : pal.trimR,
                             searchFocused_ ? pal.accentG : pal.trimG,
                             searchFocused_ ? pal.accentB : pal.trimB,
                             searchFocused_ ? 1.0f : 0.75f,
                             searchFocused_ ? 1.6f : 1.2f, 4);

    // Right-aligned keypad toggle button inside search bar
    const float kbBtnW = 28.0f;
    const float kbBtnH = 22.0f;
    keypadToggleRect_ = {searchBoxX + searchBoxW - kbBtnW - 6.0f, curY + (searchBoxH - kbBtnH) * 0.5f, kbBtnW, kbBtnH};
    const bool kbHov = keypadToggleRect_.contains(mouseX, mouseY);
    OnscreenKeypad::drawToggleButton(
        r, keypadToggleRect_.x, keypadToggleRect_.y, keypadToggleRect_.w, keypadToggleRect_.h,
        keypadVisible_, kbHov, pal, false
    );

    clearBtnRect_ = {};
    float rightControlsX = keypadToggleRect_.x - 6.0f;

    const bool showCursor = searchFocused_ && (static_cast<int>(cursorBlinkTimer_ * 2.0f) % 2 == 0);
    if (searchQuery_.empty()) {
        // Place hint text at a fixed position so the cursor never pushes it
        const char* hint = isMobile
            ? "Search name, family, mechanic, or tag..."
            : "Search by name, family, mechanic, visibility, or tag (e.g. infinite, 52, open)...";
        const float hintY = curY + (searchBoxH - 11.0f) * 0.5f - 0.5f;
        const float cursorH = std::min(17.0f, searchBoxH - 10.0f);
        const float cursorY = curY + (searchBoxH - cursorH) * 0.5f;
        eatsbits::ui::glyph::drawVectorText(r, hint, searchBoxX + 15.0f, hintY, 11.0f, 0.55f, 0.52f, 0.48f, 0.85f);
        if (showCursor) {
            r.drawRect(searchBoxX + 11.0f, cursorY, 1.5f, cursorH, pal.accentR, pal.accentG, pal.accentB, 0.95f);
        }
    } else {
        const float qY = curY + (searchBoxH - 11.5f) * 0.5f - 0.5f;
        const float cursorH = std::min(17.0f, searchBoxH - 10.0f);
        const float cursorY = curY + (searchBoxH - cursorH) * 0.5f;
        const float textStartX = searchBoxX + 12.0f;

        // Clear [X] button inside search box (left of keypad toggle)
        const float clearBtnW = 22.0f;
        clearBtnRect_ = {rightControlsX - clearBtnW, curY + (searchBoxH - clearBtnW) * 0.5f, clearBtnW, clearBtnW};
        const float maxTextRightX = clearBtnRect_.x - 6.0f;

        textEdit_.renderSelection(
            r, searchQuery_, textStartX, cursorY, cursorH, 11.5f,
            pal.accentR, pal.accentG, pal.accentB, maxTextRightX
        );
        float textW = eatsbits::ui::glyph::getVectorTextWidth(11.5f, searchQuery_.c_str());
        eatsbits::ui::glyph::drawVectorText(r, searchQuery_.c_str(), textStartX, qY, 11.5f, pal.accentR, pal.accentG, pal.accentB, 1.0f);
        if (showCursor) {
            textEdit_.renderCaret(
                r, searchQuery_, textStartX, cursorY, cursorH, 11.5f,
                pal.accentR, pal.accentG, pal.accentB, maxTextRightX
            );
        }

        const bool clearHov = clearBtnRect_.contains(mouseX, mouseY);
        if (clearHov) {
            r.drawRoundedRect(clearBtnRect_.x, clearBtnRect_.y, clearBtnRect_.w, clearBtnRect_.h, 3.0f, 0.25f, 0.15f, 0.15f, 0.85f, 3);
        }
        eatsbits::ui::glyph::drawVectorText(r, "X", clearBtnRect_.x + 7.0f, clearBtnRect_.y + 5.0f, 11.0f, 0.85f, 0.80f, 0.75f, 1.0f);
        rightControlsX = clearBtnRect_.x - 8.0f;

        // Compact match count badge
        std::string matchBadge = std::to_string(filteredGames_.size());
        const float badgeW = eatsbits::ui::glyph::getVectorTextWidth(9.5f, matchBadge.c_str()) + 12.0f;
        const float badgeH = 18.0f;
        const float badgeX = rightControlsX - badgeW;
        const float badgeY = curY + (searchBoxH - badgeH) * 0.5f;
        if (badgeX > searchBoxX + 24.0f + textW) {
            r.drawRoundedRect(badgeX, badgeY, badgeW, badgeH, 9.0f,
                              pal.accentR * 0.22f + 0.08f, pal.accentG * 0.22f + 0.07f, pal.accentB * 0.22f + 0.06f, 0.88f, 3);
            eatsbits::ui::glyph::drawVectorText(r, matchBadge.c_str(), badgeX + 6.0f, badgeY + 4.5f, 9.5f,
                                                pal.accentR, pal.accentG, pal.accentB, 0.95f);
        }
    }

    // 4b. In-engine QWERTY filter keypad (below search bar when visible)
    curY += searchBoxH + (isShortViewport ? 5.0f : 8.0f);
    keypadRect_ = {};
    if (keypadVisible_) {
        OnscreenKeypad::Config kpCfg{};
        kpCfg.mode = OnscreenKeypad::Mode::FilterAlphaNum;
        kpCfg.compact = !isMobile || isShortViewport;
        kpCfg.hasInput = !searchQuery_.empty();
        kpCfg.validMask = validCharMask_;
        float kpH = OnscreenKeypad::computeHeight(searchBoxW, kpCfg);
        if (isShortViewport) {
            kpH = std::min(kpH, std::max(84.0f, dialogH_ * 0.30f));
        }
        keypadRect_ = {searchBoxX, curY, searchBoxW, kpH};
        keypad_.render(r, keypadRect_.x, keypadRect_.y, keypadRect_.w, keypadRect_.h, mouseX, mouseY, pal, kpCfg);
        curY += kpH + (isShortViewport ? 5.0f : 8.0f);
    } else {
        keypad_.clearHitRects();
    }

    // 5. Primary quick-view tabs (compact so they never overflow offscreen on mobile) + Reset button
    const float rowPadX = isMobile ? 12.0f : 20.0f;
    const float rowLeft = dialogX_ + rowPadX;
    const float rowRight = dialogX_ + dialogW_ - rowPadX;

    chipRowY_ = curY;
    tabChipRects_.clear();
    resetFiltersRect_ = {};

    const float chipH = isShortViewport ? 21.0f : (isMobile ? 25.0f : 24.0f);
    const float chipPad = isMobile ? 9.0f : 12.0f;
    const float chipFont = isMobile ? 9.4f : 10.0f;

    float tabMaxRight = rowRight;
    if (hasActiveFilters()) {
        const char* resetLabel = "Reset";
        const float rtw = eatsbits::ui::glyph::getVectorTextWidth(9.0f, resetLabel);
        const float rw = rtw + 16.0f;
        const float rh = chipH - 2.0f;
        resetFiltersRect_ = {rowRight - rw, curY + 1.0f, rw, rh};
        const bool rHov = resetFiltersRect_.contains(mouseX, mouseY);
        r.drawRoundedRect(resetFiltersRect_.x, resetFiltersRect_.y, resetFiltersRect_.w, resetFiltersRect_.h, 4.0f,
                          rHov ? 0.30f : 0.18f, rHov ? 0.16f : 0.11f, rHov ? 0.12f : 0.09f, 0.90f, 3);
        r.drawRoundedRectOutline(resetFiltersRect_.x, resetFiltersRect_.y, resetFiltersRect_.w, resetFiltersRect_.h, 4.0f,
                                 0.88f, 0.54f, 0.34f, rHov ? 0.98f : 0.65f, 1.0f, 3);
        eatsbits::ui::glyph::drawVectorText(r, resetLabel, resetFiltersRect_.x + 8.0f,
                                            resetFiltersRect_.y + (rh - 9.0f) * 0.5f, 9.0f,
                                            0.96f, 0.72f, 0.56f, 0.98f);
        tabMaxRight = resetFiltersRect_.x - 8.0f;
    }

    struct QuickTab { const char* value; const char* label; VectorIconId icon; };
    std::vector<QuickTab> tabs;
    tabs.push_back({"ALL",       "ALL",                          VectorIconId::None});
    tabs.push_back({"POPULAR",   isMobile ? "POP" : "POPULAR",   VectorIconId::Popular});
    tabs.push_back({"FAVORITES", isMobile ? "FAV" : "FAVORITES", VectorIconId::Star});
    tabs.push_back({"INFINITE",  isMobile ? "INF" : "INFINITE",  VectorIconId::Infinity});
    if (!GameRegistry::instance().allSeries().empty()) {
        tabs.push_back({"SERIES", "SERIES", VectorIconId::Series});
    }

    float chipX = rowLeft;
    for (const auto& tab : tabs) {
        const bool hasIcon = (tab.icon != VectorIconId::None);
        const float icoSz = 11.5f;
        const float extraW = hasIcon ? (icoSz + 4.5f) : 0.0f;
        const float textW = eatsbits::ui::glyph::getVectorTextWidth(chipFont, tab.label);
        const float chipW = textW + chipPad * 2.0f + extraW;
        if (chipX + chipW > tabMaxRight && chipX > rowLeft) break;

        const RectF rc{chipX, curY, chipW, chipH};
        tabChipRects_.push_back({tab.value, rc});

        const bool isSel = (selectedCategory_ == tab.value);
        const bool chipHov = rc.contains(mouseX, mouseY);
        const bool isInfTab = (tab.icon == VectorIconId::Infinity);

        r.drawRoundedRect(rc.x, rc.y, rc.w, rc.h, 12.0f,
                          isSel ? (pal.accentR * 0.35f + pal.woodR0 * 0.65f) : (pal.woodR0 + (chipHov ? 0.08f : 0.03f)),
                          isSel ? (pal.accentG * 0.35f + pal.woodG0 * 0.65f) : (pal.woodG0 + (chipHov ? 0.06f : 0.02f)),
                          isSel ? (pal.accentB * 0.35f + pal.woodB0 * 0.65f) : (pal.woodB0 + (chipHov ? 0.05f : 0.02f)),
                          0.95f, 4);
        r.drawRoundedRectOutline(rc.x, rc.y, rc.w, rc.h, 12.0f,
                                 isSel ? pal.accentR : pal.trimR,
                                 isSel ? pal.accentG : pal.trimG,
                                 isSel ? pal.accentB : pal.trimB,
                                 isSel ? 1.0f : 0.50f, isSel ? 1.4f : 1.0f, 4);

        float textX = rc.x + chipPad;
        if (hasIcon) {
            const float ir = isSel ? pal.accentR : (isInfTab ? 0.55f : pal.accentR);
            const float ig = isSel ? pal.accentG : (isInfTab ? 0.92f : pal.accentG);
            const float ib = isSel ? pal.accentB : (isInfTab ? 0.94f : pal.accentB);
            VectorIconRenderer::instance().renderIcon(
                r, tab.icon, rc.x + chipPad - 1.0f, rc.y + (rc.h - icoSz) * 0.5f, icoSz, icoSz,
                ir, ig, ib, isSel ? 1.0f : 0.78f);
            textX += extraW;
        }

        eatsbits::ui::glyph::drawVectorText(r, tab.label, textX, rc.y + (rc.h - chipFont) * 0.5f - 0.5f, chipFont,
                                            isSel ? pal.accentR : 0.90f,
                                            isSel ? pal.accentG : 0.88f,
                                            isSel ? pal.accentB : 0.82f, 1.0f);

        chipX += chipW + (isMobile ? 6.0f : 8.0f);
    }

    // 5b. Compact auto-wrapping filter & sort picker bar (with language-agnostic vector icons)
    curY += chipH + (isShortViewport ? 4.0f : 6.0f);
    subChipRowY_ = curY;
    const float pillH = isShortViewport ? 20.0f : (isMobile ? 25.0f : 22.0f);
    const float pillFont = isMobile ? 8.8f : 8.8f;
    const float pillIcoSz = 11.0f;
    const float pillPadL = 7.0f;
    const float pillIcoGap = 4.5f;
    const float pillPadR = 17.0f; // Extra space for downward chevron triangle
    const float pillGapX = 6.0f;
    const float pillGapY = 5.0f;
    const float maxPillW = std::max(96.0f, (rowRight - rowLeft) * (isMobile ? 0.64f : 0.32f));

    auto measurePickerPill = [&](const std::string& text) -> float {
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(pillFont, text.c_str());
        return std::min(maxPillW, tw + pillPadL + pillIcoSz + pillIcoGap + pillPadR);
    };

    auto drawPickerPill = [&](const RectF& rc, VectorIconId ico, const std::string& text, bool active, bool tealTint, bool isSortPill) {
        const bool hov = rc.contains(mouseX, mouseY);
        float bgR = pal.woodR0 + (hov ? 0.08f : 0.025f);
        float bgG = pal.woodG0 + (hov ? 0.06f : 0.02f);
        float bgB = pal.woodB0 + (hov ? 0.05f : 0.015f);
        float outR = pal.trimR, outG = pal.trimG, outB = pal.trimB;
        float outA = hov ? 0.80f : 0.42f;
        float txtR = 0.86f, txtG = 0.84f, txtB = 0.78f;

        if (active && tealTint) {
            bgR = 0.12f; bgG = 0.26f; bgB = 0.28f;
            outR = 0.42f; outG = 0.86f; outB = 0.88f; outA = 0.95f;
            txtR = 0.66f; txtG = 0.96f; txtB = 0.98f;
        } else if (active) {
            bgR = pal.accentR * 0.28f + pal.woodR0 * 0.72f;
            bgG = pal.accentG * 0.28f + pal.woodG0 * 0.72f;
            bgB = pal.accentB * 0.28f + pal.woodB0 * 0.72f;
            outR = pal.accentR; outG = pal.accentG; outB = pal.accentB; outA = 0.95f;
            txtR = pal.accentR; txtG = pal.accentG; txtB = pal.accentB;
        } else if (isSortPill) {
            bgR = 0.10f + (hov ? 0.05f : 0.0f);
            bgG = 0.09f + (hov ? 0.04f : 0.0f);
            bgB = 0.07f + (hov ? 0.03f : 0.0f);
            outA = hov ? 0.88f : 0.56f;
        }

        r.drawRoundedRect(rc.x, rc.y, rc.w, rc.h, 5.0f, bgR, bgG, bgB, 0.94f, 3);
        r.drawRoundedRectOutline(rc.x, rc.y, rc.w, rc.h, 5.0f, outR, outG, outB, outA, active ? 1.25f : 1.0f, 3);

        VectorIconRenderer::instance().renderIcon(
            r, ico, rc.x + pillPadL, rc.y + (rc.h - pillIcoSz) * 0.5f, pillIcoSz, pillIcoSz,
            txtR, txtG, txtB, active ? 0.98f : 0.82f);

        const float textStartX = rc.x + pillPadL + pillIcoSz + pillIcoGap;
        const float availTxtW = std::max(24.0f, (rc.x + rc.w - pillPadR) - textStartX + 2.0f);
        const std::string display = truncateTextToWidth(text, pillFont, availTxtW);
        eatsbits::ui::glyph::drawVectorText(r, display.c_str(), textStartX, rc.y + (rc.h - pillFont) * 0.5f - 0.5f,
                                            pillFont, txtR, txtG, txtB, 0.96f);

        // Downward chevron triangle (pure vector, no Unicode glyph dependency)
        const float cx = rc.x + rc.w - 9.0f;
        const float cy = rc.y + rc.h * 0.5f;
        r.drawTriangle(
            cx - 3.2f, cy - 1.6f,
            cx + 3.2f, cy - 1.6f,
            cx,        cy + 2.2f,
            txtR, txtG, txtB, active ? 0.95f : 0.72f
        );
    };

    const bool famActive = (selectedFamily_ != "ALL");
    const bool invActive = (selectedInventor_ != "ALL");
    const bool skillActive = (selectedSkill_ != 0);
    const bool mechActive = (selectedMechanic_ != "ALL");
    const bool visActive = (selectedVisibility_ != "ALL");
    const bool decksActive = (selectedDecks_ != 0);

    const std::string famText = famActive ? selectedFamily_ : "Family";
    const std::string invText = invActive ? selectedInventorLabel_ : "Inventor";
    const std::string skillText = skillActive ? std::string(skillLevelLabel(static_cast<uint8_t>(selectedSkill_))) : "Skill";
    const std::string mechText = mechActive ? std::string(mechanicDisplayLabel(selectedMechanic_)) : "Type";
    const std::string visText = visActive ? std::string(visibilityDisplayLabel(selectedVisibility_)) : "Info";
    const std::string decksText = decksActive ? (std::to_string(selectedDecks_) + (selectedDecks_ == 1 ? " Deck" : " Decks")) : "Decks";
    const std::string sortText = sortPillLabel(sortMode_, isMobile);

    float px = rowLeft;
    float py = curY;

    auto placePill = [&](RectF& outRect, VectorIconId ico, const std::string& text, bool active, bool tealTint) {
        const float pw = measurePickerPill(text);
        if (px > rowLeft && px + pw > rowRight) {
            px = rowLeft;
            py += pillH + pillGapY;
        }
        outRect = {px, py, pw, pillH};
        drawPickerPill(outRect, ico, text, active, tealTint, false);
        px += pw + pillGapX;
    };

    placePill(familyPickerRect_, VectorIconId::FamilyTree, famText, famActive, false);
    placePill(inventorPickerRect_, VectorIconId::GameType, invText, invActive, false);
    placePill(skillPickerRect_, VectorIconId::Star, skillText, skillActive, true);
    placePill(mechanicPickerRect_, iconForMechanic(selectedMechanic_), mechText, mechActive, false);
    placePill(visibilityPickerRect_, iconForVisibility(selectedVisibility_), visText, visActive, true);
    placePill(decksPickerRect_, VectorIconId::DeckStack, decksText, decksActive, false);

    // Sort pill: right-align on the same row when there is room; otherwise wrap neatly to next line
    const float sortW = measurePickerPill(sortText);
    if (px + sortW + 6.0f <= rowRight) {
        sortPickerRect_ = {rowRight - sortW, py, sortW, pillH};
    } else {
        py += pillH + pillGapY;
        sortPickerRect_ = {rowLeft, py, sortW, pillH};
    }
    drawPickerPill(sortPickerRect_, iconForSortMode(sortMode_), sortText, sortMode_ != GameSortMode::NameAsc, false, true);

    curY = py + pillH;

    // 6. Body layout: Desktop Master-Detail Split vs Mobile Pinned Top Demo Stage
    curY += isShortViewport ? 6.0f : 8.0f;
    const float bodyY = curY;
    const float footerH = isShortViewport ? 38.0f : 46.0f;
    const float bodyH = std::max(44.0f, (dialogY_ + dialogH_ - footerH) - bodyY);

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

    const bool hasSelection = !filteredGames_.empty() && highlightedIndex_ >= 0 &&
                              highlightedIndex_ < static_cast<int>(filteredGames_.size());

    docsBtnRect_ = {};
    ruleBadgeHits_.clear();
    relatedChipRects_.clear();
    std::string hoveredRuleTooltip;
    float hoveredRuleTipX = mouseX;
    float hoveredRuleTipY = mouseY;

    if (isMobile) {
        // Mobile: Pinned Top Live Demo Stage + Scrollable List below
        listX_ = dialogX_ + 12.0f;
        listW_ = dialogW_ - 24.0f;

        if (previewCollapsedMobile_) {
            const float barH = 30.0f;
            const RectF barRect{listX_, bodyY, listW_, barH};
            r.drawRoundedRect(barRect.x, barRect.y, barRect.w, barRect.h, 6.0f,
                              pal.woodR0 + 0.03f, pal.woodG0 + 0.025f, pal.woodB0 + 0.02f, 0.94f, 4);
            r.drawRoundedRectOutline(barRect.x, barRect.y, barRect.w, barRect.h, 6.0f,
                                     pal.trimR, pal.trimG, pal.trimB, 0.55f, 1.0f, 4);
            std::string barTxt = hasSelection
                ? ("Live Demo: " + filteredGames_[static_cast<size_t>(highlightedIndex_)]->name)
                : "Live Demo";
            eatsbits::ui::glyph::drawVectorText(r, barTxt.c_str(), barRect.x + 10.0f, barRect.y + 9.5f, 10.0f,
                                                pal.accentR, pal.accentG, pal.accentB, 0.95f);
            collapseBtnRect_ = {barRect.x + barRect.w - 64.0f, barRect.y + 4.0f, 58.0f, 22.0f};
            drawMiniCtrlButton(collapseBtnRect_, "SHOW", false);

            cardsAreaY_ = bodyY + barH + 6.0f;
            cardsAreaH_ = std::max(40.0f, (dialogY_ + dialogH_ - footerH) - cardsAreaY_);
        } else {
            const float maxMobStageH = std::max(60.0f, bodyH - 56.0f);
            const float stageH = std::clamp(bodyH * 0.38f, std::min(maxMobStageH, 100.0f), std::min(210.0f, maxMobStageH));
            LiveDemoStage::RenderOptions opts{};
            opts.compactTopControls = true;
            opts.showSpeedButton = false;
            opts.showCollapseButton = true;
            opts.titleSuffix = hasSelection
                ? filteredGames_[static_cast<size_t>(highlightedIndex_)]->name.c_str()
                : nullptr;
            liveDemo_.render(r, listX_, bodyY, listW_, stageH, mouseX, mouseY, pal, opts);

            cardsAreaY_ = bodyY + stageH + 6.0f;
            cardsAreaH_ = std::max(40.0f, (dialogY_ + dialogH_ - footerH) - cardsAreaY_);
        }
    } else {
        // Desktop: Left Scrollable List (~45%) + Right Live Demo & Details Pane (~55%)
        const float innerX = dialogX_ + 16.0f;
        const float innerW = dialogW_ - 32.0f;
        const float splitGap = 12.0f;
        listX_ = innerX;
        listW_ = std::floor((innerW - splitGap) * 0.45f);
        cardsAreaY_ = bodyY;
        cardsAreaH_ = bodyH;

        const float paneX = listX_ + listW_ + splitGap;
        const float paneW = (innerX + innerW) - paneX;
        const float paneY = bodyY;
        const float paneH = bodyH;

        // Right pane backing panel
        r.drawRoundedRect(paneX, paneY, paneW, paneH, 6.0f,
                          pal.woodR0 + 0.02f, pal.woodG0 + 0.015f, pal.woodB0 + 0.01f, 0.90f, 4);
        r.drawRoundedRectOutline(paneX, paneY, paneW, paneH, 6.0f,
                                 pal.trimR, pal.trimG, pal.trimB, 0.42f, 1.0f, 4);

        const float stagePad = 6.0f;
        const float reserveInfoH = (paneH > 130.0f) ? 40.0f : 0.0f;
        const float maxStageH = std::max(32.0f, paneH - stagePad * 2.0f - reserveInfoH);
        const float minStageH = std::min(maxStageH, isShortViewport ? 72.0f : 175.0f);
        const float stageH = std::clamp(paneH * (isShortViewport ? 0.56f : 0.62f), minStageH, std::min(340.0f, maxStageH));
        const float stageX = paneX + stagePad;
        const float stageY = paneY + stagePad;
        const float stageW = paneW - stagePad * 2.0f;

        LiveDemoStage::RenderOptions opts{};
        opts.compactTopControls = isShortViewport;
        opts.showSpeedButton = !isShortViewport;
        opts.showCollapseButton = false;
        liveDemo_.render(r, stageX, stageY, stageW, stageH, mouseX, mouseY, pal, opts);

        // Selected game details below the stage
        if (hasSelection && stageY + stageH + 22.0f <= paneY + paneH - 6.0f) {
            const auto& sel = *filteredGames_[static_cast<size_t>(highlightedIndex_)];
            const float infoX = paneX + 12.0f;
            float infoY = stageY + stageH + 10.0f;
            const float infoW = paneW - 24.0f;
            const float infoBottom = paneY + paneH - 8.0f;

            // Right-aligned external DOCS link pill (dedicated sky-blue external-link color + arrow icon)
            const char* docsLbl = sel.docSlug.empty() ? "DOCS" : "GAME DOCS";
            const float docsLblW = eatsbits::ui::glyph::getVectorTextWidth(8.5f, docsLbl);
            const float docsIcoSz = 9.5f;
            const float docsW = docsLblW + docsIcoSz + 16.0f;
            const float docsH = 19.0f;
            const float docsX = infoX + infoW - docsW;
            const float docsY = infoY - 1.5f;
            docsBtnRect_ = {docsX, docsY, docsW, docsH};
            const bool docsHov = docsBtnRect_.contains(mouseX, mouseY);
            r.drawRoundedRect(
                docsX, docsY, docsW, docsH, 4.0f,
                docsHov ? vector_icon::kExternalLinkHoverBgR : vector_icon::kExternalLinkBgR,
                docsHov ? vector_icon::kExternalLinkHoverBgG : vector_icon::kExternalLinkBgG,
                docsHov ? vector_icon::kExternalLinkHoverBgB : vector_icon::kExternalLinkBgB,
                0.96f, 3
            );
            r.drawRoundedRectOutline(
                docsX, docsY, docsW, docsH, 4.0f,
                docsHov ? vector_icon::kExternalLinkHoverFgR : vector_icon::kExternalLinkBorderR,
                docsHov ? vector_icon::kExternalLinkHoverFgG : vector_icon::kExternalLinkBorderG,
                docsHov ? vector_icon::kExternalLinkHoverFgB : vector_icon::kExternalLinkBorderB,
                docsHov ? 0.96f : 0.85f, 1.1f, 3
            );
            const float extFgR = docsHov ? vector_icon::kExternalLinkHoverFgR : vector_icon::kExternalLinkFgR;
            const float extFgG = docsHov ? vector_icon::kExternalLinkHoverFgG : vector_icon::kExternalLinkFgG;
            const float extFgB = docsHov ? vector_icon::kExternalLinkHoverFgB : vector_icon::kExternalLinkFgB;
            eatsbits::ui::glyph::drawVectorText(r, docsLbl, docsX + 6.0f, docsY + (docsH - 8.5f) * 0.5f, 8.5f,
                                                extFgR, extFgG, extFgB, 1.0f);
            VectorIconRenderer::instance().renderIcon(
                r, VectorIconId::ExternalLink,
                docsX + 6.0f + docsLblW + 4.0f, docsY + (docsH - docsIcoSz) * 0.5f, docsIcoSz, docsIcoSz,
                extFgR, extFgG, extFgB, 0.98f
            );

            // Seed badge just to the left of the Docs button
            std::string seedTag = "Seed #" + std::to_string(liveDemo_.seed());
            if (sel.demoSeeds.size() > 1) {
                seedTag += " (" + std::to_string((liveDemo_.seedCursor() % sel.demoSeeds.size()) + 1) +
                           "/" + std::to_string(sel.demoSeeds.size()) + ")";
            }
            const float seedTw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, seedTag.c_str());
            const float seedX = docsX - seedTw - 10.0f;
            if (seedX > infoX + 80.0f) {
                eatsbits::ui::glyph::drawVectorText(r, seedTag.c_str(), seedX, infoY + 3.0f, 8.5f,
                                                    0.72f, 0.70f, 0.65f, 0.88f);
            }

            // Title (trimmed cleanly to never collide with Seed/Docs)
            const float titleRightEdge = (seedX > infoX + 80.0f) ? (seedX - 8.0f) : (docsX - 8.0f);
            const float titleMaxW = std::max(50.0f, titleRightEdge - infoX);
            std::string selTitle = sel.name;
            while (selTitle.size() > 6 && eatsbits::ui::glyph::getVectorTextWidth(13.5f, selTitle.c_str()) > titleMaxW) {
                selTitle.resize(selTitle.size() - 4);
                selTitle += "...";
            }
            eatsbits::ui::glyph::drawVectorText(r, selTitle.c_str(), infoX, infoY, 13.5f,
                                                pal.accentR, pal.accentG, pal.accentB, 1.0f);
            infoY += 20.0f;

            // Aliases ("aka ...") line when alternate names exist
            if (!sel.alternateNames.empty() && infoY + 13.0f < infoBottom) {
                std::string akaLine = "aka: ";
                for (size_t ai = 0; ai < sel.alternateNames.size(); ++ai) {
                    if (ai > 0) akaLine += ", ";
                    akaLine += sel.alternateNames[ai];
                }
                while (akaLine.size() > 8 && eatsbits::ui::glyph::getVectorTextWidth(8.6f, akaLine.c_str()) > infoW) {
                    akaLine.resize(akaLine.size() - 4);
                    akaLine += "...";
                }
                eatsbits::ui::glyph::drawVectorText(r, akaLine.c_str(), infoX, infoY, 8.6f,
                                                    0.78f, 0.75f, 0.68f, 0.90f);
                infoY += 14.0f;
            }

            // Visual Rule Badge Strip (matches Help sidebar icons + hover/click tooltips)
            if (infoY + 24.0f < infoBottom) {
                const float stripH = vector_icon::drawGameRuleStrip(
                    r, sel, infoX, infoY, infoW,
                    pal.accentR, pal.accentG, pal.accentB,
                    pal.trimR, pal.trimG, pal.trimB,
                    0.96f,
                    &ruleBadgeHits_
                );
                for (const auto& rh : ruleBadgeHits_) {
                    const bool pillHov = (mouseX >= rh.x && mouseX <= rh.x + rh.w &&
                                          mouseY >= rh.y && mouseY <= rh.y + rh.h);
                    const bool pillPinned = (!pinnedRuleTooltipText_.empty() &&
                                             pinnedRuleTooltipText_ == rh.tooltip);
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
                infoY += std::max(24.0f, stripH + 6.0f);
            }

            // Related Games chips (computed from family / series / structural similarity)
            relatedChipRects_.clear();
            const auto relatedGames = GameRegistry::instance().findRelatedGames(sel, 4);
            float relatedBlockH = 0.0f;
            if (!relatedGames.empty() && infoBottom - infoY >= 38.0f) {
                relatedBlockH = 24.0f;
            }
            const float descBottom = infoBottom - relatedBlockH;

            // Word-wrapped description
            if (!sel.description.empty() && infoY + 12.0f < descBottom) {
                const std::string descText(I18n::instance().trGameDesc(sel.id, sel.description));
                auto descScissor = r.makeScissorScope(infoX - 2.0f, infoY - 2.0f, infoW + 4.0f, descBottom - infoY + 2.0f);
                const float fontSize = 9.8f;
                const float lineH = 14.0f;
                std::string line;
                size_t pos = 0;
                while (pos < descText.size() && infoY + lineH <= descBottom + 2.0f) {
                    size_t nextSp = descText.find(' ', pos);
                    std::string word = (nextSp == std::string::npos)
                        ? descText.substr(pos)
                        : descText.substr(pos, nextSp - pos);
                    std::string cand = line.empty() ? word : (line + " " + word);
                    if (!line.empty() && eatsbits::ui::glyph::getVectorTextWidth(fontSize, cand.c_str()) > infoW) {
                        eatsbits::ui::glyph::drawVectorText(r, line.c_str(), infoX, infoY, fontSize,
                                                            0.86f, 0.84f, 0.78f, 0.92f);
                        infoY += lineH;
                        line = word;
                    } else {
                        line = std::move(cand);
                    }
                    if (nextSp == std::string::npos) break;
                    pos = nextSp + 1;
                }
                if (!line.empty() && infoY + lineH <= descBottom + 2.0f) {
                    eatsbits::ui::glyph::drawVectorText(r, line.c_str(), infoX, infoY, fontSize,
                                                        0.86f, 0.84f, 0.78f, 0.92f);
                }
            }

            // Render Related Games clickable pill strip anchored at bottom of preview info panel
            if (relatedBlockH > 0.0f) {
                const float relY = infoBottom - 19.0f;
                const std::string relPrefix(tr("browser.related_prefix", "Related:"));
                const float prefW = eatsbits::ui::glyph::getVectorTextWidth(8.6f, relPrefix.c_str());
                eatsbits::ui::glyph::drawVectorText(r, relPrefix.c_str(), infoX, relY + 4.5f, 8.6f,
                                                    pal.trimR, pal.trimG, pal.trimB, 0.88f);
                float rx = infoX + prefW + 6.0f;
                const float maxRx = infoX + infoW;
                for (const auto* rg : relatedGames) {
                    if (!rg) continue;
                    const std::string lbl(I18n::instance().trGameName(rg->id, rg->name));
                    const float chipW = eatsbits::ui::glyph::getVectorTextWidth(8.6f, lbl.c_str()) + 12.0f;
                    if (rx + chipW > maxRx) break;
                    const RectF chipRc{rx, relY, chipW, 18.0f};
                    const bool chipHov = chipRc.contains(mouseX, mouseY);
                    r.drawRoundedRect(chipRc.x, chipRc.y, chipRc.w, chipRc.h, 4.0f,
                                      pal.woodR0 + (chipHov ? 0.14f : 0.06f),
                                      pal.woodG0 + (chipHov ? 0.11f : 0.05f),
                                      pal.woodB0 + (chipHov ? 0.08f : 0.04f), 0.94f, 2);
                    r.drawRoundedRectOutline(chipRc.x, chipRc.y, chipRc.w, chipRc.h, 4.0f,
                                             chipHov ? pal.accentR : pal.trimR,
                                             chipHov ? pal.accentG : pal.trimG,
                                             chipHov ? pal.accentB : pal.trimB,
                                             chipHov ? 0.96f : 0.58f, chipHov ? 1.2f : 0.9f, 2);
                    eatsbits::ui::glyph::drawVectorText(r, lbl.c_str(), chipRc.x + 6.0f, chipRc.y + 4.5f, 8.6f,
                                                        chipHov ? pal.accentR : 0.90f,
                                                        chipHov ? pal.accentG : 0.87f,
                                                        chipHov ? pal.accentB : 0.80f, 0.96f);
                    relatedChipRects_.push_back({rg->id, chipRc});
                    rx += chipW + 5.0f;
                }
            }
        }
    }

    // Inner background panel for game list
    r.drawRoundedRect(listX_, cardsAreaY_, listW_, cardsAreaH_, 6.0f,
                      pal.woodR0 + 0.02f, pal.woodG0 + 0.015f, pal.woodB0 + 0.01f, 0.90f, 4);
    r.drawRoundedRectOutline(listX_, cardsAreaY_, listW_, cardsAreaH_, 6.0f,
                             pal.trimR, pal.trimG, pal.trimB, 0.40f, 1.0f, 4);

    const float cardPad = 6.0f;
    const float cardW = listW_ - 16.0f;
    const float cardH = 50.0f;

    const size_t totalCards = filteredGames_.size();
    const float totalContentH = static_cast<float>(totalCards) * (cardH + cardPad) + cardPad;
    scroller_.setBounds(totalContentH, cardsAreaH_);
    if (pendingScrollToHighlighted_) {
        pendingScrollToHighlighted_ = false;
        if (highlightedIndex_ >= 0 && highlightedIndex_ < static_cast<int>(totalCards)) {
            const float cardTop = static_cast<float>(highlightedIndex_) * (cardH + cardPad);
            const float visibleH = std::max(10.0f, cardsAreaH_ - cardPad * 2.0f);
            const float centeredOffset = cardTop - (visibleH - cardH) * 0.5f;
            scroller_.scrollTo(centeredOffset, false);
        }
    }
    const float scrollY = scroller_.offset();

    // STRICT SCISSOR CLIPPING: Absolutely no cards can overflow or bleed outside the list bounds
    {
        auto scissor = r.makeScissorScope(listX_, cardsAreaY_ + 2.0f, listW_, cardsAreaH_ - 4.0f);

        const float rowStride = cardH + cardPad;
        const size_t firstVisible = (scrollY > cardPad)
            ? static_cast<size_t>(std::floor((scrollY - cardPad) / rowStride))
            : 0;
        const size_t lastVisible = std::min(
            totalCards,
            static_cast<size_t>(std::ceil((scrollY + cardsAreaH_) / rowStride)) + 1
        );

        for (size_t i = firstVisible; i < lastVisible; ++i) {
            const auto& g = *filteredGames_[i];
            const float cx = listX_ + 8.0f;
            const float cy = cardsAreaY_ + cardPad + static_cast<float>(i) * rowStride - scrollY;

            // Skip cards outside the visible clipping area
            if (cy + cardH < cardsAreaY_ || cy > cardsAreaY_ + cardsAreaH_) continue;

            bool isActive = (g.id == activeGameId_);
            bool isHighlighted = (static_cast<int>(i) == highlightedIndex_);
            bool isHov = (!scroller_.isDragging() && !draggingScrollbar_ && mouseX >= cx && mouseX <= cx + cardW && mouseY >= cy && mouseY <= cy + cardH &&
                          mouseY >= cardsAreaY_ && mouseY <= cardsAreaY_ + cardsAreaH_);

            // Card background
            float bgR = pal.woodR0 + 0.05f;
            float bgG = pal.woodG0 + 0.04f;
            float bgB = pal.woodB0 + 0.03f;
            if (isActive) {
                bgR += 0.08f;
                bgG += 0.06f;
            } else if (isHighlighted || isHov) {
                bgR += 0.09f;
                bgG += 0.07f;
                bgB += 0.05f;
            }
            r.drawRoundedRect(cx, cy, cardW, cardH, 4.0f, bgR, bgG, bgB, 0.96f, 4);

            // Card outline
            float outR = pal.trimR;
            float outG = pal.trimG;
            float outB = pal.trimB;
            float outA = 0.50f;
            float outThick = 1.0f;
            if (isActive) {
                outR = 0.35f; outG = 0.95f; outB = 0.45f;
                outA = 1.0f; outThick = 1.6f;
            } else if (isHighlighted || isHov) {
                outR = pal.accentR; outG = pal.accentG; outB = pal.accentB;
                outA = 0.95f; outThick = 1.4f;
            }
            r.drawRoundedRectOutline(cx, cy, cardW, cardH, 4.0f, outR, outG, outB, outA, outThick, 4);

            // Left edge active/selection accent bar
            if (isHighlighted || isActive) {
                r.drawRoundedRect(cx, cy + 3.0f, 4.0f, cardH - 6.0f, 2.0f,
                                  isActive ? 0.35f : pal.accentR,
                                  isActive ? 0.95f : pal.accentG,
                                  isActive ? 0.45f : pal.accentB, 1.0f);
            }

            // Procedural mini-layout icon on the left side of the row
            const float layW = 36.0f;
            const float layH = 28.0f;
            const float layX = cx + 9.0f;
            const float layY = cy + (cardH - layH) * 0.5f;
            vector_icon::drawGameLayoutIcon(
                r, g, layX, layY, layW, layH,
                isActive ? 0.42f : pal.accentR,
                isActive ? 0.96f : pal.accentG,
                isActive ? 0.52f : pal.accentB,
                pal.trimR, pal.trimG, pal.trimB,
                (isHighlighted || isHov || isActive) ? 1.0f : 0.88f,
                false
            );
            const float textLeftX = layX + layW + 9.0f;

            // Right-aligned Favorite Star & Family badge first so we know max title width
            const float starBtnW = 28.0f;
            const float starBtnX = cx + cardW - starBtnW - 6.0f;
            const float starBtnY = cy + (cardH - starBtnW) * 0.5f;
            const bool isFav = SettingsManager::instance().isFavorite(g.id);
            const bool starHov = (mouseX >= starBtnX && mouseX <= starBtnX + starBtnW && mouseY >= starBtnY && mouseY <= starBtnY + starBtnW);

            if (starHov) {
                r.drawRoundedRect(starBtnX, starBtnY, starBtnW, starBtnW, 4.0f, pal.woodR0 + 0.14f, pal.woodG0 + 0.11f, pal.woodB0 + 0.08f, 0.90f, 3);
            }
            const float starCx = starBtnX + starBtnW * 0.5f;
            const float starCy = starBtnY + starBtnW * 0.5f;
            if (isFav) {
                vector_icon::drawStar(r, starCx, starCy, 8.5f,
                                      pal.accentR, pal.accentG, pal.accentB, 1.0f,
                                      pal.accentR, pal.accentG, pal.accentB, 1.0f, 1.2f);
            } else {
                vector_icon::drawStar(r, starCx, starCy, 8.5f,
                                      0.0f, 0.0f, 0.0f, 0.0f,
                                      pal.trimR, pal.trimG, pal.trimB, starHov ? 0.95f : 0.45f, 1.4f);
            }

            float badgeRightX = starBtnX - 8.0f;

            // 1. Family pill badge (clickable to filter by family)
            float famTxtW = eatsbits::ui::glyph::getVectorTextWidth(8.2f, g.family.c_str());
            float famBadgeW = famTxtW + 10.0f;
            badgeRightX -= famBadgeW;
            const bool famBadgeHov = (mouseX >= badgeRightX && mouseX <= badgeRightX + famBadgeW &&
                                      mouseY >= cy + 7.0f && mouseY <= cy + 23.0f &&
                                      mouseY >= cardsAreaY_ && mouseY <= cardsAreaY_ + cardsAreaH_);
            r.drawRoundedRect(badgeRightX, cy + 7.0f, famBadgeW, 16.0f, 8.0f,
                              pal.woodR0 + (famBadgeHov ? 0.18f : 0.10f),
                              pal.woodG0 + (famBadgeHov ? 0.14f : 0.08f),
                              pal.woodB0 + (famBadgeHov ? 0.10f : 0.06f), 0.95f, 3);
            r.drawRoundedRectOutline(badgeRightX, cy + 7.0f, famBadgeW, 16.0f, 8.0f,
                                     famBadgeHov ? pal.accentR : pal.trimR,
                                     famBadgeHov ? pal.accentG : pal.trimG,
                                     famBadgeHov ? pal.accentB : pal.trimB,
                                     famBadgeHov ? 0.95f : 0.60f, famBadgeHov ? 1.2f : 1.0f, 3);
            eatsbits::ui::glyph::drawVectorText(r, g.family.c_str(), badgeRightX + 5.0f, cy + 10.5f, 8.2f, pal.accentR, pal.accentG, pal.accentB, 0.95f);

            // 2. Infinite badge (∞) for procedural / endless games
            if (isInfiniteGame(g)) {
                const float infW = 20.0f;
                badgeRightX -= (infW + 5.0f);
                r.drawRoundedRect(badgeRightX, cy + 7.0f, infW, 16.0f, 8.0f, 0.10f, 0.24f, 0.26f, 0.95f, 3);
                r.drawRoundedRectOutline(badgeRightX, cy + 7.0f, infW, 16.0f, 8.0f, 0.42f, 0.86f, 0.88f, 0.80f, 1.0f, 3);
                VectorIconRenderer::instance().renderIcon(
                    r, VectorIconId::Infinity, badgeRightX + 3.5f, cy + 9.0f, 13.0f, 12.0f, 0.62f, 0.96f, 0.98f, 0.98f);
            }

            // 3. Active status tag (compact)
            if (isActive) {
                const std::string activeLbl(tr("browser.badge.active", "ACTIVE"));
                float actTxtW = eatsbits::ui::glyph::getVectorTextWidth(8.0f, activeLbl);
                badgeRightX -= (actTxtW + 12.0f);
                r.drawRoundedRect(badgeRightX, cy + 7.0f, actTxtW + 8.0f, 16.0f, 3.0f, 0.12f, 0.35f, 0.15f, 0.90f, 2);
                eatsbits::ui::glyph::drawVectorText(r, activeLbl, badgeRightX + 4.0f, cy + 10.5f, 8.0f, 0.45f, 1.0f, 0.55f, 1.0f);
            }

            // Title (trimmed cleanly on UTF-8 boundaries to never collide with badges)
            const float titleMaxW = std::max(40.0f, badgeRightX - textLeftX - 6.0f);
            std::string titleStr(I18n::instance().trGameName(g.id, g.name));
            if (eatsbits::ui::glyph::getVectorTextWidth(11.5f, titleStr) > titleMaxW) {
                while (titleStr.size() > 3 && eatsbits::ui::glyph::getVectorTextWidth(11.5f, titleStr + "...") > titleMaxW) {
                    titleStr.pop_back();
                    while (!titleStr.empty() && (static_cast<unsigned char>(titleStr.back()) & 0xC0u) == 0x80u) {
                        titleStr.pop_back();
                    }
                }
                titleStr += "...";
            }
            eatsbits::ui::glyph::drawVectorText(r, titleStr.c_str(), textLeftX, cy + 9.0f, 11.5f,
                                                isActive ? 0.40f : ((isHighlighted || isHov) ? pal.accentR : 0.96f),
                                                isActive ? 1.0f : ((isHighlighted || isHov) ? pal.accentG : 0.93f),
                                                isActive ? 0.50f : ((isHighlighted || isHov) ? pal.accentB : 0.88f), 1.0f);

            // Subtitle line: highlight matched alias when searching by alias, otherwise compact metadata / description
            std::string matchedAlias;
            if (!searchQuery_.empty() && !g.alternateNames.empty()) {
                const std::string qLow = toLowerAscii(searchQuery_);
                if (toLowerAscii(g.name).find(qLow) == std::string::npos) {
                    for (const auto& alt : g.alternateNames) {
                        if (toLowerAscii(alt).find(qLow) != std::string::npos) {
                            matchedAlias = alt;
                            break;
                        }
                    }
                }
            }
            std::string subStr;
            if (!matchedAlias.empty()) {
                subStr = "aka " + matchedAlias;
                if (!isMobile) {
                    subStr += " * " + std::to_string(g.decks) + (g.decks == 1 ? " Deck" : " Decks");
                }
            } else if (!isMobile) {
                subStr = std::to_string(g.decks) + (g.decks == 1 ? " Deck" : " Decks") +
                         " * " + std::to_string(g.tableaus) + " Cols";
                if (g.freecells > 0) subStr += " * " + std::to_string(g.freecells) + " Cells";
                if (!g.visibility.empty() && g.visibility != "half_open") {
                    subStr += (g.visibility == "open") ? " * Open" : " * Closed";
                }
            } else if (!g.description.empty()) {
                subStr = std::string(I18n::instance().trGameDesc(g.id, g.description));
            }
            const float subMaxW = std::max(40.0f, starBtnX - textLeftX - 8.0f);
            if (eatsbits::ui::glyph::getVectorTextWidth(8.8f, subStr) > subMaxW) {
                while (subStr.size() > 3 && eatsbits::ui::glyph::getVectorTextWidth(8.8f, subStr + "...") > subMaxW) {
                    subStr.pop_back();
                    while (!subStr.empty() && (static_cast<unsigned char>(subStr.back()) & 0xC0u) == 0x80u) {
                        subStr.pop_back();
                    }
                }
                subStr += "...";
            }
            if (!subStr.empty()) {
                const bool aliasMatch = !matchedAlias.empty();
                eatsbits::ui::glyph::drawVectorText(
                    r, subStr.c_str(), textLeftX, cy + 29.0f, 8.8f,
                    aliasMatch ? pal.accentR : 0.78f,
                    aliasMatch ? pal.accentG : 0.76f,
                    aliasMatch ? pal.accentB : 0.70f,
                    aliasMatch ? 0.96f : 0.88f
                );
            }
        }

        if (filteredGames_.empty()) {
            const std::string emptyMsgStr = (selectedCategory_ == "FAVORITES" && !hasActiveFilters())
                ? std::string(tr("browser.empty.favorites", "No favorites yet. Tap the star on any game!"))
                : std::string(tr("browser.empty.filtered", "No games match your current filters."));
            const char* emptyMsg = emptyMsgStr.c_str();
            float emptyTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, emptyMsg);
            eatsbits::ui::glyph::drawVectorText(r, emptyMsg, listX_ + (listW_ - emptyTxtW) * 0.5f, cardsAreaY_ + cardsAreaH_ * 0.45f, 10.5f, 0.70f, 0.65f, 0.58f, 0.85f);
        }
    }

    // Scrollbar indicator (auto-brightens on scroll/hover, compresses on iOS overscroll)
    if (scroller_.maxOffset() > 0.5f) {
        const float trackY = cardsAreaY_ + 4.0f;
        const float trackH = std::max(24.0f, cardsAreaH_ - 8.0f);
        const bool sbHov = (mouseX >= listX_ + listW_ - 14.0f && mouseX <= listX_ + listW_ &&
                            mouseY >= trackY && mouseY <= trackY + trackH) || draggingScrollbar_;
        const float activeAlpha = sbHov ? 1.0f : std::max(0.28f, scroller_.indicatorAlpha());
        const float trackW = sbHov ? 6.0f : 4.0f;
        const float trackX = listX_ + listW_ - trackW - 2.0f;
        r.drawRoundedRect(trackX, trackY, trackW, trackH, trackW * 0.5f, 0.08f, 0.07f, 0.06f, 0.45f * activeAlpha, 2);

        float thumbY = trackY;
        float thumbH = 24.0f;
        scroller_.computeThumb(trackY, trackH, thumbY, thumbH);
        r.drawRoundedRect(trackX, thumbY, trackW, thumbH, trackW * 0.5f, pal.accentR, pal.accentG, pal.accentB, 0.88f * activeAlpha, 2);
    }

    // 7. Footer bar
    const float btnH = isShortViewport ? 25.0f : 28.0f;
    const float footerY = dialogY_ + dialogH_ - (footerH + btnH) * 0.5f;

    // [ ► Play ] button (bottom right)
    const float playBtnW = isShortViewport ? 82.0f : 92.0f;
    const float playBtnX = dialogX_ + dialogW_ - playBtnW - (isMobile ? 12.0f : 16.0f);
    playBtnRect_ = {playBtnX, footerY, playBtnW, btnH};
    const bool playHov = hasSelection && playBtnRect_.contains(mouseX, mouseY);
    const float playAlpha = hasSelection ? 0.98f : 0.45f;

    r.drawRoundedRect(
        playBtnX, footerY, playBtnW, btnH, 5.0f,
        hasSelection ? (pal.accentR * (playHov ? 0.36f : 0.24f) + pal.woodR0 * 0.72f) : pal.woodR0 + 0.02f,
        hasSelection ? (pal.accentG * (playHov ? 0.36f : 0.24f) + pal.woodG0 * 0.72f) : pal.woodG0 + 0.02f,
        hasSelection ? (pal.accentB * (playHov ? 0.36f : 0.24f) + pal.woodB0 * 0.72f) : pal.woodB0 + 0.02f,
        playAlpha, 4
    );
    r.drawRoundedRectOutline(
        playBtnX, footerY, playBtnW, btnH, 5.0f,
        (hasSelection && playHov) ? pal.accentR : pal.trimR,
        (hasSelection && playHov) ? pal.accentG : pal.trimG,
        (hasSelection && playHov) ? pal.accentB : pal.trimB,
        hasSelection ? (playHov ? 1.0f : 0.85f) : 0.35f,
        playHov ? 1.5f : 1.2f, 4
    );

    const std::string playLblStr(tr("browser.btn.play", "Play"));
    const float playTxtW = eatsbits::ui::glyph::getVectorTextWidth(11.0f, playLblStr);
    const float triW = 8.0f;
    const float triGap = 7.0f;
    const float contentTotalW = triW + triGap + playTxtW;
    const float contentStartX = playBtnX + (playBtnW - contentTotalW) * 0.5f;
    const float triCy = footerY + btnH * 0.5f;
    const float triHalfH = 4.5f;
    r.drawTriangle(
        contentStartX, triCy - triHalfH,
        contentStartX, triCy + triHalfH,
        contentStartX + triW, triCy,
        pal.accentR, pal.accentG, pal.accentB, playAlpha
    );
    eatsbits::ui::glyph::drawVectorText(
        r, playLblStr, contentStartX + triW + triGap, footerY + 8.0f, 11.0f,
        pal.accentR, pal.accentG, pal.accentB, playAlpha
    );

    // "Solvable" toggle switch to the left of Play
    const bool solvableOn = SettingsManager::instance().settings().guaranteeSolvable;
    const std::string solvableLblStr(tr("browser.toggle.solvable", "Solvable"));
    const float labelTxtW = eatsbits::ui::glyph::getVectorTextWidth(10.5f, solvableLblStr);
    const float trackW = 36.0f;
    const float trackH = 18.0f;
    const float labelGap = 8.0f;
    const float toggleTotalW = labelTxtW + labelGap + trackW;
    const float toggleX = playBtnX - toggleTotalW - (isMobile ? 12.0f : 16.0f);
    solvableToggleRect_ = {toggleX - 4.0f, footerY, toggleTotalW + 8.0f, btnH};
    const bool toggleHov = solvableToggleRect_.contains(mouseX, mouseY);

    eatsbits::ui::glyph::drawVectorText(
        r, solvableLblStr, toggleX, footerY + 8.5f, 10.5f,
        solvableOn ? pal.accentR : (toggleHov ? 0.95f : 0.82f),
        solvableOn ? pal.accentG : (toggleHov ? 0.93f : 0.80f),
        solvableOn ? pal.accentB : (toggleHov ? 0.88f : 0.74f),
        0.95f
    );

    const float trackX = toggleX + labelTxtW + labelGap;
    const float trackY = footerY + (btnH - trackH) * 0.5f;
    r.drawRoundedRect(
        trackX, trackY, trackW, trackH, trackH * 0.5f,
        solvableOn ? (pal.accentR * 0.40f + pal.woodR0 * 0.60f) : (pal.woodR0 + (toggleHov ? 0.06f : 0.02f)),
        solvableOn ? (pal.accentG * 0.40f + pal.woodG0 * 0.60f) : (pal.woodG0 + (toggleHov ? 0.05f : 0.02f)),
        solvableOn ? (pal.accentB * 0.40f + pal.woodB0 * 0.60f) : (pal.woodB0 + (toggleHov ? 0.04f : 0.01f)),
        0.96f, 6
    );
    r.drawRoundedRectOutline(
        trackX, trackY, trackW, trackH, trackH * 0.5f,
        (solvableOn || toggleHov) ? pal.accentR : pal.trimR,
        (solvableOn || toggleHov) ? pal.accentG : pal.trimG,
        (solvableOn || toggleHov) ? pal.accentB : pal.trimB,
        solvableOn ? 0.95f : 0.65f, 1.2f, 6
    );

    const float knobRadius = 6.5f;
    const float knobCx = solvableOn ? (trackX + trackW - 9.0f) : (trackX + 9.0f);
    const float knobCy = trackY + trackH * 0.5f;
    r.drawCircle(
        knobCx, knobCy, knobRadius,
        solvableOn ? pal.accentR : 0.78f,
        solvableOn ? pal.accentG : 0.75f,
        solvableOn ? pal.accentB : 0.70f,
        1.0f, 16
    );

    // Left-aligned variant count / hint (auto-shortens if narrow)
    const float countX = dialogX_ + 20.0f;
    const float availCountW = toggleX - countX - 12.0f;
    std::string longCountStr = "Showing " + std::to_string(filteredGames_.size()) + " variants (Double-click: Play)";
    std::string shortCountStr = std::to_string(filteredGames_.size()) + " variants";
    const std::string& countStr = (eatsbits::ui::glyph::getVectorTextWidth(10.0f, longCountStr.c_str()) <= availCountW)
        ? longCountStr : shortCountStr;
    eatsbits::ui::glyph::drawVectorText(r, countStr.c_str(), countX, footerY + 8.5f, 10.0f, 0.80f, 0.78f, 0.72f, 0.85f);

    // 7b. Floating Rule-Badge Tooltip (hover or tap-pinned) above the Details Pane
    {
        const std::string& activeTip = !hoveredRuleTooltip.empty() ? hoveredRuleTooltip : pinnedRuleTooltipText_;
        const float tipAnchorX = !hoveredRuleTooltip.empty() ? hoveredRuleTipX : pinnedRuleTooltipX_;
        const float tipAnchorY = !hoveredRuleTooltip.empty() ? hoveredRuleTipY : pinnedRuleTooltipY_;
        if (!activeTip.empty() && !optionPicker_.isOpen()) {
            // Simple word-wrap into <= 240px lines
            std::vector<std::string> tipLines;
            std::string cur;
            size_t p = 0;
            while (p < activeTip.size()) {
                size_t sp = activeTip.find(' ', p);
                std::string w = (sp == std::string::npos) ? activeTip.substr(p) : activeTip.substr(p, sp - p);
                std::string cand = cur.empty() ? w : (cur + " " + w);
                if (!cur.empty() && eatsbits::ui::glyph::getVectorTextWidth(9.2f, cand.c_str()) > 240.0f) {
                    tipLines.push_back(cur);
                    cur = w;
                } else {
                    cur = std::move(cand);
                }
                if (sp == std::string::npos) break;
                p = sp + 1;
            }
            if (!cur.empty()) tipLines.push_back(cur);

            float maxW = 0.0f;
            for (const auto& tl : tipLines) {
                maxW = std::max(maxW, eatsbits::ui::glyph::getVectorTextWidth(9.2f, tl.c_str()));
            }
            const float boxW = std::min(264.0f, maxW + 18.0f);
            const float boxH = static_cast<float>(tipLines.size()) * 13.5f + 12.0f;
            const float boxX = std::clamp(tipAnchorX - boxW * 0.5f, dialogX_ + 8.0f, dialogX_ + dialogW_ - boxW - 8.0f);
            float boxY = tipAnchorY - boxH - 8.0f;
            if (boxY < dialogY_ + 8.0f) boxY = tipAnchorY + 26.0f;

            r.drawRoundedRect(boxX + 2.0f, boxY + 3.0f, boxW, boxH, 5.0f, 0.0f, 0.0f, 0.0f, 0.45f, 4);
            r.drawRoundedRect(boxX, boxY, boxW, boxH, 5.0f, 0.09f, 0.11f, 0.10f, 0.97f, 4);
            r.drawRoundedRectOutline(boxX, boxY, boxW, boxH, 5.0f, pal.accentR, pal.accentG, pal.accentB, 0.90f, 1.2f, 4);
            float ly = boxY + 6.5f;
            for (const auto& tl : tipLines) {
                eatsbits::ui::glyph::drawVectorText(r, tl.c_str(), boxX + 9.0f, ly, 9.2f, 0.96f, 0.94f, 0.88f, 1.0f);
                ly += 13.5f;
            }
        }
    }

    // 8. Nested scrollable picker overlay (Family, Type, Info, Decks, Sort)
    if (optionPicker_.isOpen()) {
        const bool isClockwork = (SettingsManager::instance().settings().guiTheme == GuiThemeStyle::ClockworkEngine);
        optionPicker_.render(r, screenW, screenH, rawMouseX, rawMouseY, pal, isClockwork, animTime_);
    }
}

bool GameBrowserDialog::handleMouseButton(
    int button,
    int action,
    float mouseX,
    float mouseY,
    SolitaireBoard& board,
    AudioFoleyEngine& foley
) {
    if (!isOpen_) return false;
    (void)board;
    if (optionPicker_.isOpen()) {
        optionPicker_.handleMouseButton(button, action, mouseX, mouseY, foley);
        int pickedIdx = -1;
        if (optionPicker_.takeSelection(pickedIdx) && pendingOptionApply_) {
            auto fn = std::move(pendingOptionApply_);
            pendingOptionApply_ = nullptr;
            fn(pickedIdx);
        }
        if (!optionPicker_.isOpen()) {
            pendingOptionApply_ = nullptr;
        }
        return true;
    }
    if (button != 0) return true; // Only respond to primary button

    if (action == 1) { // Mouse down / Touch down
        // 0. Auto-close if clicked/tapped outside dialog modal bounds
        if (mouseX < dialogX_ || mouseX > dialogX_ + dialogW_ ||
            mouseY < dialogY_ || mouseY > dialogY_ + dialogH_) {
            close();
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
            return true;
        }

        // 1. Check close button [X] & Classic/Library header mode switcher
        if (closeBtnRect_.contains(mouseX, mouseY)) {
            close();
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
            return true;
        }
        if (modeClassicBtnRect_.contains(mouseX, mouseY)) {
            if (!classicViewMode_) {
                setClassicViewMode(true);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
            }
            return true;
        }
        if (modeLibraryBtnRect_.contains(mouseX, mouseY)) {
            if (classicViewMode_) {
                setClassicViewMode(false);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
            }
            return true;
        }

        // Classic View mouse down handling
        if (classicViewMode_) {
            if (browseAllBtnRect_.contains(mouseX, mouseY)) {
                setClassicViewMode(false);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            if (solvableToggleRect_.contains(mouseX, mouseY)) {
                auto& s = SettingsManager::instance().settings();
                s.guaranteeSolvable = !s.guaranteeSolvable;
                SettingsManager::instance().save();
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
            if (playBtnRect_.contains(mouseX, mouseY)) {
                if (const SolitaireGameDef* def = activeClassicGameDef()) {
                    launchGameDef(*def, foley);
                }
                return true;
            }
            bool collapseClicked = false;
            if (liveDemo_.handleClick(mouseX, mouseY, foley, &collapseClicked)) {
                if (collapseClicked) {
                    previewCollapsedMobile_ = !previewCollapsedMobile_;
                }
                return true;
            }
            if (collapseBtnRect_.contains(mouseX, mouseY)) {
                previewCollapsedMobile_ = !previewCollapsedMobile_;
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }
            if (classicGridAreaRect_.contains(mouseX, mouseY)) {
                classicScroller_.beginDrag(mouseX, mouseY);
                return true;
            }
            return true;
        }

        // 2. Check search bar, keypad toggle & clear button
        if (searchBoxRect_.contains(mouseX, mouseY)) {
            searchFocused_ = true;
            cursorBlinkTimer_ = 0.0f;

            if (keypadToggleRect_.contains(mouseX, mouseY)) {
                keypadVisible_ = !keypadVisible_;
                keypadUserToggled_ = true;
                if (keypadVisible_ && isMobileLayout_) {
                    previewCollapsedMobile_ = true;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.7f);
                return true;
            }

            if (!searchQuery_.empty() && clearBtnRect_.contains(mouseX, mouseY)) {
                searchQuery_.clear();
                textEdit_.moveToEnd(searchQuery_);
                scroller_.reset(0.0f);
                highlightedIndex_ = 0;
                updateFilter();
                foley.triggerSound(FoleySound::WoodClick, 0.6f);
                return true;
            }

            // Clicking/tapping an empty search box toggles the onscreen keyboard
            if (searchQuery_.empty()) {
                keypadVisible_ = !keypadVisible_;
                keypadUserToggled_ = true;
                if (keypadVisible_ && isMobileLayout_) {
                    previewCollapsedMobile_ = true;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.6f);
            } else {
                textEdit_.handleMouseDown(searchQuery_, mouseX, false);
            }
            return true;
        }

        // 2b. Check in-engine QWERTY keypad
        if (keypadVisible_ && keypadRect_.contains(mouseX, mouseY)) {
            const auto ev = keypad_.handleMouseButton(button, action, mouseX, mouseY, foley);
            if (ev.type == OnscreenKeypad::EventType::Char) {
                handleChar(static_cast<unsigned int>(static_cast<unsigned char>(ev.ch)));
            } else if (ev.type == OnscreenKeypad::EventType::Backspace) {
                if (textEdit_.backspace(searchQuery_, false)) {
                    scroller_.reset(0.0f);
                    highlightedIndex_ = 0;
                    cursorBlinkTimer_ = 0.0f;
                    updateFilter();
                }
            } else if (ev.type == OnscreenKeypad::EventType::Clear) {
                if (!searchQuery_.empty()) {
                    searchQuery_.clear();
                    textEdit_.moveToEnd(searchQuery_);
                    scroller_.reset(0.0f);
                    highlightedIndex_ = 0;
                    cursorBlinkTimer_ = 0.0f;
                    updateFilter();
                }
            }
            return true;
        }

        // 3. Check primary quick-view tabs & Reset button
        if (hasActiveFilters() && resetFiltersRect_.contains(mouseX, mouseY)) {
            resetAllFilters();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        for (const auto& tab : tabChipRects_) {
            if (tab.rect.contains(mouseX, mouseY)) {
                if (selectedCategory_ != tab.value) {
                    selectedCategory_ = tab.value;
                    scroller_.reset(0.0f);
                    highlightedIndex_ = 0;
                    updateFilter(false);
                }
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
        }

        // 3a. Check Related Games chips in preview pane
        for (const auto& rel : relatedChipRects_) {
            if (rel.rect.contains(mouseX, mouseY)) {
                jumpToGame(rel.value);
                foley.triggerSound(FoleySound::WoodClick, 0.75f);
                return true;
            }
        }

        // 3b. Check compact filter & sort picker pills
        if (familyPickerRect_.contains(mouseX, mouseY)) {
            openFamilyPicker();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        if (inventorPickerRect_.contains(mouseX, mouseY)) {
            openInventorPicker();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        if (skillPickerRect_.contains(mouseX, mouseY)) {
            openSkillPicker();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        if (mechanicPickerRect_.contains(mouseX, mouseY)) {
            openMechanicPicker();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        if (visibilityPickerRect_.contains(mouseX, mouseY)) {
            openVisibilityPicker();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        if (decksPickerRect_.contains(mouseX, mouseY)) {
            openDecksPicker();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }
        if (sortPickerRect_.contains(mouseX, mouseY)) {
            openSortPicker();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }

        // 4. Check footer controls ("Solvable" toggle + "► Play" button)
        if (solvableToggleRect_.contains(mouseX, mouseY)) {
            auto& s = SettingsManager::instance().settings();
            s.guaranteeSolvable = !s.guaranteeSolvable;
            SettingsManager::instance().save();
            foley.triggerSound(FoleySound::WoodClick, 0.75f);
            return true;
        }

        if (playBtnRect_.contains(mouseX, mouseY)) {
            launchSelectedGame(foley);
            return true;
        }

        // 4b. Check Details Pane external Docs button & Rule-Badge tap tooltips
        if (docsBtnRect_.contains(mouseX, mouseY) &&
            !filteredGames_.empty() && highlightedIndex_ >= 0 &&
            highlightedIndex_ < static_cast<int>(filteredGames_.size())) {
            openExternalUrl(gameDocsUrl(*filteredGames_[static_cast<size_t>(highlightedIndex_)]));
            foley.triggerSound(FoleySound::WoodClick, 0.85f);
            return true;
        }
        for (const auto& rh : ruleBadgeHits_) {
            if (mouseX >= rh.x && mouseX <= rh.x + rh.w && mouseY >= rh.y && mouseY <= rh.y + rh.h) {
                if (pinnedRuleTooltipText_ == rh.tooltip) {
                    pinnedRuleTooltipText_.clear();
                } else {
                    pinnedRuleTooltipText_ = rh.tooltip;
                    pinnedRuleTooltipX_ = rh.x + rh.w * 0.5f;
                    pinnedRuleTooltipY_ = rh.y;
                }
                foley.triggerSound(FoleySound::WoodClick, 0.65f);
                return true;
            }
        }
        pinnedRuleTooltipText_.clear();

        // 4c. Check Live Demo micro-controls (Pause/Play, Speed, Next Seed, Mobile Hide/Show)
        bool collapseClicked = false;
        if (liveDemo_.handleClick(mouseX, mouseY, foley, &collapseClicked)) {
            if (collapseClicked) {
                previewCollapsedMobile_ = !previewCollapsedMobile_;
            }
            return true;
        }
        if (collapseBtnRect_.contains(mouseX, mouseY)) {
            previewCollapsedMobile_ = !previewCollapsedMobile_;
            foley.triggerSound(FoleySound::WoodClick, 0.65f);
            return true;
        }

        // 5. Scrollbar drag grab or initiate kinetic drag-to-scroll in cards area
        if (scroller_.maxOffset() > 0.5f &&
            mouseX >= listX_ + listW_ - 14.0f && mouseX <= listX_ + listW_ &&
            mouseY >= cardsAreaY_ && mouseY <= cardsAreaY_ + cardsAreaH_) {
            draggingScrollbar_ = true;
            const float trackY = cardsAreaY_ + 4.0f;
            const float trackH = std::max(24.0f, cardsAreaH_ - 8.0f);
            float thumbY = trackY;
            float thumbH = 24.0f;
            scroller_.computeThumb(trackY, trackH, thumbY, thumbH);
            const float denom = std::max(1.0f, trackH - thumbH);
            const float frac = std::clamp((mouseY - trackY - thumbH * 0.5f) / denom, 0.0f, 1.0f);
            scroller_.setOffsetImmediate(frac * scroller_.maxOffset());
            return true;
        }
        if (mouseX >= listX_ && mouseX <= listX_ + listW_ &&
            mouseY >= cardsAreaY_ && mouseY <= cardsAreaY_ + cardsAreaH_) {
            if (scroller_.beginDrag(mouseX, mouseY)) {
                lastClickedIndex_ = -1; // Caught a coasting scroll; don't pair with prior tap
            }
            return true;
        }
    } else if (action == 0) { // Mouse up / Touch up
        if (classicViewMode_) {
            if (classicScroller_.isPointerDown()) {
                const bool suppressClick = classicScroller_.endDrag();
                if (suppressClick) return true;
                if (classicGridAreaRect_.contains(mouseX, mouseY)) {
                    for (size_t i = 0; i < classicTiles_.size(); ++i) {
                        auto& tile = classicTiles_[i];
                        if (!tile.tileRect.contains(mouseX, mouseY)) continue;
                        const int selV = std::clamp(tile.selectedVariant, 0, static_cast<int>(tile.variants.size()) - 1);
                        // 1. Favorite star click
                        if (tile.starRect.contains(mouseX, mouseY)) {
                            SettingsManager::instance().toggleFavorite(tile.variants[static_cast<size_t>(selV)].gameId);
                            rebuildQuickLaunchStrip();
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                            return true;
                        }
                        const auto now = std::chrono::steady_clock::now();
                        const int tileIdx = static_cast<int>(i);
                        // 2. Micro-variant sub-option pill click (single-click selects, double-click launches)
                        for (size_t vi = 1; vi < tile.variants.size(); ++vi) {
                            if (tile.variants[vi].rect.contains(mouseX, mouseY)) {
                                const int vIdx = static_cast<int>(vi);
                                const bool isDbl = (tileIdx == lastClassicClickedTile_ && vIdx == lastClassicClickedVariant_) &&
                                    (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastClickTime_).count() <= 400);
                                classicSelectedTile_ = tileIdx;
                                tile.selectedVariant = vIdx;
                                if (isDbl) {
                                    lastClassicClickedTile_ = -1;
                                    lastClassicClickedVariant_ = -1;
                                    if (const SolitaireGameDef* def = GameRegistry::instance().findById(tile.variants[vi].gameId)) {
                                        launchGameDef(*def, foley);
                                    }
                                } else {
                                    lastClassicClickedTile_ = tileIdx;
                                    lastClassicClickedVariant_ = vIdx;
                                    lastClickTime_ = now;
                                    syncPreviewToSelection(false);
                                    foley.triggerSound(FoleySound::WoodClick, 0.65f);
                                }
                                return true;
                            }
                        }
                        // 3. Game icon/title click (single-click selects default variant 0, double-click launches it)
                        const bool isDbl = (tileIdx == lastClassicClickedTile_ && lastClassicClickedVariant_ == 0) &&
                            (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastClickTime_).count() <= 400);
                        classicSelectedTile_ = tileIdx;
                        tile.selectedVariant = 0;
                        if (isDbl) {
                            lastClassicClickedTile_ = -1;
                            lastClassicClickedVariant_ = -1;
                            if (const SolitaireGameDef* def = GameRegistry::instance().findById(tile.variants[0].gameId)) {
                                launchGameDef(*def, foley);
                            }
                        } else {
                            lastClassicClickedTile_ = tileIdx;
                            lastClassicClickedVariant_ = 0;
                            lastClickTime_ = now;
                            syncPreviewToSelection(false);
                            foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        }
                        return true;
                    }
                }
            }
            return true;
        }
        if (draggingScrollbar_) {
            draggingScrollbar_ = false;
            return true;
        }
        textEdit_.handleMouseUp();
        keypad_.cancelRepeat();
        if (scroller_.isPointerDown()) {
            const bool suppressClick = scroller_.endDrag();
            if (suppressClick) {
                lastClickedIndex_ = -1;
                return true; // Scroll or catch-tap completed, do not select item
            }

            // Clean click / tap without drag: select the card under cursor
            if (mouseX >= listX_ && mouseX <= listX_ + listW_ &&
                mouseY >= cardsAreaY_ && mouseY <= cardsAreaY_ + cardsAreaH_) {
                const float cardPad = 6.0f;
                const float cardW = listW_ - 16.0f;
                const float cardH = 50.0f;
                const float cx = listX_ + 8.0f;
                const float scrollY = scroller_.offset();

                for (size_t i = 0; i < filteredGames_.size(); ++i) {
                    const float cy = cardsAreaY_ + cardPad + static_cast<float>(i) * (cardH + cardPad) - scrollY;

                    if (mouseX >= cx && mouseX <= cx + cardW && mouseY >= cy && mouseY <= cy + cardH) {
                        const auto& sel = *filteredGames_[i];

                        // Check if star favorite button was clicked
                        const float starBtnW = 28.0f;
                        const float starBtnX = cx + cardW - starBtnW - 6.0f;
                        const float starBtnY = cy + (cardH - starBtnW) * 0.5f;
                        if (mouseX >= starBtnX && mouseX <= starBtnX + starBtnW &&
                            mouseY >= starBtnY && mouseY <= starBtnY + starBtnW) {
                            SettingsManager::instance().toggleFavorite(sel.id);
                            foley.triggerSound(FoleySound::WoodClick, 0.85f);
                            if (selectedCategory_ == "FAVORITES" || sortMode_ == GameSortMode::FavoritesFirst) {
                                updateFilter(true);
                            }
                            return true;
                        }

                        // Check if Family pill badge was clicked -> filter by family
                        if (!sel.family.empty()) {
                            const float famTxtW = eatsbits::ui::glyph::getVectorTextWidth(8.2f, sel.family.c_str());
                            const float famBadgeW = famTxtW + 10.0f;
                            const float famBadgeX = starBtnX - 8.0f - famBadgeW;
                            if (mouseX >= famBadgeX && mouseX <= famBadgeX + famBadgeW &&
                                mouseY >= cy + 7.0f && mouseY <= cy + 23.0f) {
                                selectedFamily_ = (toLowerAscii(selectedFamily_) == toLowerAscii(sel.family)) ? "ALL" : sel.family;
                                scroller_.reset(0.0f);
                                highlightedIndex_ = 0;
                                updateFilter(false);
                                foley.triggerSound(FoleySound::WoodClick, 0.80f);
                                return true;
                            }
                        }

                        const int clickedIdx = static_cast<int>(i);
                        const auto now = std::chrono::steady_clock::now();
                        const bool isDoubleClick = (clickedIdx == lastClickedIndex_) &&
                            (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastClickTime_).count() <= 400);

                        highlightedIndex_ = clickedIdx;
                        if (isDoubleClick) {
                            launchSelectedGame(foley);
                        } else {
                            lastClickedIndex_ = clickedIdx;
                            lastClickTime_ = now;
                            syncPreviewToSelection(false);
                            foley.triggerSound(FoleySound::WoodClick, 0.65f);
                        }
                        return true;
                    }
                }
            }
        }
    }

    return true; // Click consumed by modal dialog
}

bool GameBrowserDialog::handleKey(
    int key,
    int action,
    int mods,
    SolitaireBoard& board,
    AudioFoleyEngine& foley
) {
    (void)mods;
    (void)board;
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) {
        if (action != 1 && action != 2) return true;
        optionPicker_.handleKey(key, action, foley);
        int pickedIdx = -1;
        if (optionPicker_.takeSelection(pickedIdx) && pendingOptionApply_) {
            auto fn = std::move(pendingOptionApply_);
            pendingOptionApply_ = nullptr;
            fn(pickedIdx);
        }
        if (!optionPicker_.isOpen()) {
            pendingOptionApply_ = nullptr;
        }
        return true;
    }
    if (action != 1 && action != 2) return true; // Key down or repeat

    if (key == 256) { // GLFW_KEY_ESCAPE
        if (!searchQuery_.empty()) {
            searchQuery_.clear();
            textEdit_.moveToEnd(searchQuery_);
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter();
            foley.triggerSound(FoleySound::WoodClick, 0.5f);
        } else {
            close();
            foley.triggerSound(FoleySound::WoodClick, 0.7f);
        }
        return true;
    }

    if (key == 257) { // GLFW_KEY_ENTER
        if (classicViewMode_) {
            if (const SolitaireGameDef* def = activeClassicGameDef()) {
                launchGameDef(*def, foley);
                return true;
            }
        } else if (launchSelectedGame(foley)) {
            return true;
        }
    }

    if (!classicViewMode_) {
        const auto editRes = textEdit_.handleEditKey(searchQuery_, key, mods, 128);
        if (editRes.handled) {
            if (editRes.textChanged) {
                scroller_.reset(0.0f);
                highlightedIndex_ = 0;
                updateFilter();
                if (key == 259 || key == 261) {
                    foley.triggerSound(FoleySound::WoodClick, 0.45f);
                }
            }
            if (editRes.cursorMoved || editRes.textChanged) {
                cursorBlinkTimer_ = 0.0f;
            }
            return true;
        }
    }

    if (key == 265) { // GLFW_KEY_UP
        if (classicViewMode_) {
            if (classicSelectedTile_ > 0) {
                --classicSelectedTile_;
                syncPreviewToSelection(false);
                foley.triggerSound(FoleySound::WoodClick, 0.4f);
                return true;
            }
        } else if (highlightedIndex_ > 0) {
            --highlightedIndex_;
            ensureVisible(highlightedIndex_);
            syncPreviewToSelection(false);
            foley.triggerSound(FoleySound::WoodClick, 0.4f);
            return true;
        }
    }

    if (key == 264) { // GLFW_KEY_DOWN
        if (classicViewMode_) {
            if (classicSelectedTile_ + 1 < static_cast<int>(classicTiles_.size())) {
                ++classicSelectedTile_;
                syncPreviewToSelection(false);
                foley.triggerSound(FoleySound::WoodClick, 0.4f);
                return true;
            }
        } else if (highlightedIndex_ + 1 < static_cast<int>(filteredGames_.size())) {
            ++highlightedIndex_;
            ensureVisible(highlightedIndex_);
            syncPreviewToSelection(false);
            foley.triggerSound(FoleySound::WoodClick, 0.4f);
            return true;
        }
    }

    return true;
}

bool GameBrowserDialog::handleChar(unsigned int codepoint) {
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) return true;
    if (codepoint >= 32 && codepoint <= 126) {
        if (classicViewMode_) {
            // Typing in Classic View seamlessly transitions into Full Library search
            setClassicViewMode(false);
        }
        if (textEdit_.insertChar(searchQuery_, static_cast<char>(codepoint), 128)) {
            searchFocused_ = true;
            cursorBlinkTimer_ = 0.0f;
            scroller_.reset(0.0f);
            highlightedIndex_ = 0;
            updateFilter();
        }
        return true;
    }
    return false;
}

bool GameBrowserDialog::handleScroll(float yoffset) {
    if (!isOpen_) return false;
    if (optionPicker_.isOpen()) {
        return optionPicker_.handleScroll(yoffset);
    }
    if (classicViewMode_) {
        classicScroller_.handleWheel(yoffset, 44.0f);
        return true;
    }
    scroller_.handleWheel(yoffset, 44.0f);
    return true;
}

} // namespace solengine
