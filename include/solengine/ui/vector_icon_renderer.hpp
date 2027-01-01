#ifndef SOLENGINE_VECTOR_ICON_RENDERER_HPP
#define SOLENGINE_VECTOR_ICON_RENDERER_HPP

#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>

namespace solengine {

struct SolitaireGameDef;

namespace vector_icon {

// High-performance procedural 2D vector primitives for WebGPU & native rendering
void drawStar(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float outerRadius,
    float fillR, float fillG, float fillB, float fillA,
    float outlineR, float outlineG, float outlineB, float outlineA,
    float strokeWidth = 1.2f
);

void drawChevron(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float size,
    int direction, // 0 = left, 1 = right, 2 = up, 3 = down
    float red, float green, float blue, float alpha,
    float strokeWidth = 1.8f
);

// Low-poly faceted 2D vector icons (zero-allocation, direct BatchRenderer2D triangles)
void drawSeedIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawGameLibraryIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawNewGameIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawRestartIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawUndoIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawRedoIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawAutoPlayIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawSolvableDealIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawHelpIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawHintIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawShowMeIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawVoiceReadIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawBellIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false,
    float rotationRad = 0.0f
);

void drawPauseIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawStepForwardIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawStepBackwardIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

void drawStopIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f,
    bool drawShadow = false
);

// Live win-rate gauge + chiseled 3-bar statistics icon for the Clockwork toolbar medallion
void drawStatsGaugeIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float winRate01, bool hasData,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha = 1.0f
);

// Compact language-independent vector micro-icons for HUD telemetry, RPG overlays, and Stats UI
enum class HudMicroIcon : uint8_t {
    Crown = 0,
    MoveArrow,
    Clock,
    Flame,
    Heart,
    Sword,
    Shield,
    Potion,
    Boot,
    Check,
    AssistedCheck,
    Cross,
    Decks,
    Trophy
};

void drawHudMicroIcon(
    eatsbits::ui::BatchRenderer2D& r,
    HudMicroIcon icon,
    float cx, float cy, float radius,
    float colR, float colG, float colB,
    float alpha = 1.0f
);

// Procedural miniature tabletop schematic icon derived directly from SolitaireGameDef layout metadata
void drawGameLayoutIcon(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireGameDef& def,
    float x, float y, float w, float h,
    float accentR, float accentG, float accentB,
    float trimR, float trimG, float trimB,
    float alpha = 1.0f,
    bool detailed = false,
    bool drawFrame = true
);

// Bespoke vector icons for the 5 Settings tabs (0=Game, 1=Deck, 2=Scene, 3=Display, 4=Audio)
void drawSettingsTabIcon(
    eatsbits::ui::BatchRenderer2D& r,
    int tabIndex,
    float cx, float cy, float radius,
    float colR, float colG, float colB,
    float alpha = 1.0f
);

struct RuleBadgeHit {
    float x{0.0f};
    float y{0.0f};
    float w{0.0f};
    float h{0.0f};
    std::string tooltip;
};

enum RuleBadgeMask : uint32_t {
    RuleBadge_None         = 0u,
    RuleBadge_Decks        = 1u << 0,
    RuleBadge_TableauBuild = 1u << 1,
    RuleBadge_EmptyTableau = 1u << 2,
    RuleBadge_Stock        = 1u << 3,
    RuleBadge_Foundation   = 1u << 4,
    RuleBadge_All          = 0x1Fu
};

// Compact visual pictogram strip summarizing a game's core rules across language bounds.
// Optionally populates outHits with each badge's bounding box and tooltip text.
// Returns the vertical height consumed (typically 22-24px).
float drawGameRuleStrip(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireGameDef& def,
    float x, float y, float maxW,
    float accentR, float accentG, float accentB,
    float trimR, float trimG, float trimB,
    float alpha = 1.0f,
    std::vector<RuleBadgeHit>* outHits = nullptr,
    bool includeDecks = true,
    uint32_t badgeMask = RuleBadge_All
);

// Computes bounding boxes and tooltip strings for drawGameRuleStrip without issuing draw calls.
float computeGameRuleStripHits(
    const SolitaireGameDef& def,
    float x, float y, float maxW,
    std::vector<RuleBadgeHit>& outHits,
    bool includeDecks = true,
    uint32_t badgeMask = RuleBadge_All
);

// Semantic color palette for external links (links leaving the app to a web browser)
// Distinct sky/cerulean blue that reads unmistakably across all table themes.
constexpr float kExternalLinkFgR      = 0.44f;
constexpr float kExternalLinkFgG      = 0.77f;
constexpr float kExternalLinkFgB      = 0.99f;
constexpr float kExternalLinkHoverFgR = 0.62f;
constexpr float kExternalLinkHoverFgG = 0.87f;
constexpr float kExternalLinkHoverFgB = 1.00f;
constexpr float kExternalLinkBgR      = 0.08f;
constexpr float kExternalLinkBgG      = 0.16f;
constexpr float kExternalLinkBgB      = 0.26f;
constexpr float kExternalLinkHoverBgR = 0.12f;
constexpr float kExternalLinkHoverBgG = 0.24f;
constexpr float kExternalLinkHoverBgB = 0.39f;
constexpr float kExternalLinkBorderR  = 0.34f;
constexpr float kExternalLinkBorderG  = 0.66f;
constexpr float kExternalLinkBorderB  = 0.95f;

} // namespace vector_icon

enum class VectorIconId : uint16_t {
    None = 0,
    NewDeal,
    Restart,
    Variant,
    Theme,
    Deck,
    CardStock,
    CardCorners,
    CardWear,
    Undo,
    Redo,
    Hint,
    AutoFinish,
    MenuAnchor,
    Settings,
    Dice,
    VolumeHigh,
    VolumeMute,
    Close,
    Check,
    Copy,
    ChevronLeft,
    ChevronRight,
    Star,
    StarOutline,
    Play,
    Pause,
    FastForward,
    StepForward,
    StepBackward,
    AutoPlay,
    Lightbulb,
    Paste,
    Seed,
    Help,
    ShowMe,
    Stop,
    Infinity,
    Popular,
    Series,
    GridView,
    ListView,
    FamilyTree,
    GameType,
    VisibilityOpen,
    VisibilityHalf,
    VisibilityClosed,
    DeckStack,
    Sort,
    SortAsc,
    SortDesc,
    ClockRecent,
    MechBuilding,
    MechClearing,
    MechSequence,
    MechMatching,
    MechPairing,
    MechGrid,
    MechRpg,
    MechSandbox,
    ExternalLink,
    Count
};

class VectorIconRenderer {
public:
    static VectorIconRenderer& instance();

    // Render a predefined stock SVG icon by ID, tinted with (r, g, b, a)
    void renderIcon(
        eatsbits::ui::BatchRenderer2D& r,
        VectorIconId iconId,
        float x,
        float y,
        float w,
        float h,
        float red,
        float green,
        float blue,
        float alpha = 1.0f
    );

    // Render an arbitrary SVG XML fragment directly onto the batch renderer
    void renderSvgXml(
        eatsbits::ui::BatchRenderer2D& r,
        const std::string& svgXml,
        float x,
        float y,
        float w,
        float h,
        float red,
        float green,
        float blue,
        float alpha = 1.0f
    );

    // Get the SVG XML source code for a stock icon
    [[nodiscard]] static const char* getStockIconXml(VectorIconId iconId) noexcept;

private:
    VectorIconRenderer();
    ~VectorIconRenderer();

    struct CachedIconTexture {
        int width{0};
        int height{0};
        std::vector<uint8_t> alphaMask; // Single-channel 8-bit coverage mask
    };

    const CachedIconTexture* getOrRasterize(VectorIconId id, int targetW, int targetH);
    const CachedIconTexture* getOrRasterizeXml(const std::string& xml, int targetW, int targetH);

    std::unordered_map<uint64_t, CachedIconTexture> stockCache_;
    std::unordered_map<uint64_t, CachedIconTexture> xmlCache_;
    std::vector<uint32_t> blitBuffer_;
};

} // namespace solengine

#endif // SOLENGINE_VECTOR_ICON_RENDERER_HPP

