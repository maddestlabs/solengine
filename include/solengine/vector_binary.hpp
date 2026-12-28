#ifndef SOLENGINE_VECTOR_BINARY_HPP
#define SOLENGINE_VECTOR_BINARY_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace solengine {

enum class VectorVerbType : uint8_t {
    MoveTo = 0,
    LineTo = 1,
    CubicTo = 2
};

enum VectorShapeFlags : uint8_t {
    kVectorHasFill     = 1u << 0,
    kVectorHasStroke   = 1u << 1,
    kVectorEvenOddFill = 1u << 2,
    kVectorCapMask     = 0x18u, // bits 3..4: 0=butt, 1=round, 2=square
    kVectorJoinMask    = 0x60u  // bits 5..6: 0=miter, 1=round, 2=bevel
};

struct VectorVerb {
    VectorVerbType type{VectorVerbType::MoveTo};
    float x0{0.0f}, y0{0.0f};
    float x1{0.0f}, y1{0.0f};
    float x2{0.0f}, y2{0.0f};
};

struct VectorPath {
    bool closed{false};
    std::vector<VectorVerb> verbs;
};

enum class VectorGradientType : uint8_t {
    Linear = 0,
    Radial = 1
};

enum class VectorSpreadMethod : uint8_t {
    Pad = 0,
    Reflect = 1,
    Repeat = 2
};

struct VectorGradientStop {
    float offset{0.0f};
    uint32_t color{0}; // 0xAARRGGBB
};

struct VectorGradient {
    VectorGradientType type{VectorGradientType::Linear};
    VectorSpreadMethod spread{VectorSpreadMethod::Pad};
    // 2x3 affine matrix mapping image-space (x, y) into canonical gradient space:
    //   ux = invM[0]*x + invM[2]*y + invM[4]
    //   uy = invM[1]*x + invM[3]*y + invM[5]
    // Linear: gradient runs along ux in [0, 1].
    // Radial: unit circle centered at (0, 0) with radius 1 and focal point (fx, fy).
    float invM[6]{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
    float fx{0.0f};
    float fy{0.0f};
    std::vector<VectorGradientStop> stops;
};

struct VectorShape {
    uint32_t fillColor{0};   // 0xAARRGGBB
    uint32_t strokeColor{0}; // 0xAARRGGBB
    float strokeWidth{0.0f};
    uint8_t flags{0};
    int16_t fillGradientIdx{-1};
    int16_t strokeGradientIdx{-1};
    float minX{0.0f}, minY{0.0f}, maxX{0.0f}, maxY{0.0f};
    std::vector<VectorPath> paths;
};

struct VectorImage {
    float width{0.0f};
    float height{0.0f};
    std::vector<VectorGradient> gradients;
    std::vector<VectorShape> shapes;

    [[nodiscard]] bool empty() const noexcept { return shapes.empty(); }

    /**
     * Parses raw uncompressed EVEC binary data.
     */
    static bool parse(const uint8_t* data, size_t size, VectorImage& out);

    /**
     * Parses either raw EVEC or zlib/deflate-compressed EVEC (evecz).
     */
    static bool parseAuto(const uint8_t* data, size_t size, VectorImage& out);

    /**
     * Decodes base64-encoded EVEC/EVECZ (or raw EVEC) with a per-thread LRU cache.
     * Returns nullptr on parse failure.
     */
    static const VectorImage* parseCached(const std::string& payload);

    /**
     * Lightweight zero-dependency inline SVG fragment parser (supports <svg>, <g>,
     * transforms, inherited fill/stroke, <path> M/L/H/V/C/S/Q/T/A/Z, <rect rx>,
     * <circle>, <ellipse>, <polygon>, <polyline>, <line>) -> native VectorImage.
     */
    static bool parseInlineVector(const std::string& svgXml, VectorImage& out);
};

/**
 * Tight-bounds scanline rasterizer for VectorImage.
 */
class VectorRasterizer {
public:
    /**
     * Callback invoked once per visible shape with its tight-bounds RGBA buffer (straight alpha).
     * shapeIdx is in [0, shapeCount).
     */
    using ShapeEmitFn = std::function<void(int shapeIdx, int shapeCount,
                                           int dstX, int dstY, int w, int h,
                                           const uint8_t* rgba)>;

    /**
     * Rasterizes all visible shapes into tight-bounds buffers and invokes emitFn for each.
     */
    static void rasterizeShapesTight(const VectorImage& img,
                                     float dstX, float dstY, float dstW, float dstH,
                                     bool cover, int clipW, int clipH,
                                     const ShapeEmitFn& emitFn);

    /**
     * Rasterizes the entire VectorImage directly into an RGBA8 buffer of size (dstW * dstH * 4).
     */
    static void rasterizeToRgba(const VectorImage& img,
                                uint8_t* dstRgba, int dstW, int dstH,
                                float dstX, float dstY, float dstW_, float dstH_,
                                bool cover = false);
};

// ============================================================================
// Pre-Tessellated GPU Vector Mesh (EMSH / EMSHZ)
// ============================================================================
struct VectorMeshVertex {
    float x{0.0f};
    float y{0.0f};
    uint32_t rgba{0}; // Little-endian 0xAABBGGRR (matches WebGPU Unorm8x4 [R, G, B, A])
};

struct VectorMeshCell {
    float minX{0.0f};
    float minY{0.0f};
    float maxX{0.0f};
    float maxY{0.0f};
    uint32_t firstIndex{0};
    uint32_t indexCount{0};
};

struct VectorMesh {
    float width{0.0f};
    float height{0.0f};
    std::vector<VectorMeshCell> cells;
    std::vector<VectorMeshVertex> vertices;
    std::vector<uint32_t> indices;

    [[nodiscard]] bool empty() const noexcept { return vertices.empty() || indices.empty(); }

    /**
     * Parses raw uncompressed EMSH binary data.
     */
    static bool parse(const uint8_t* data, size_t size, VectorMesh& out);

    /**
     * Parses either raw EMSH or zlib/deflate-compressed EMSH (emshz).
     */
    static bool parseAuto(const uint8_t* data, size_t size, VectorMesh& out);

    /**
     * Software fallback: rasterizes a single cell into an RGBA8 buffer of size (dstW * dstH * 4).
     */
    void rasterizeCellToRgba(size_t cellIndex, uint8_t* dstRgba, int dstW, int dstH) const;
};

struct VectorMeshSymbolVertex {
    float x{0.0f};
    float y{0.0f};
    uint8_t colorIdx{0};
};

struct VectorMeshSymbol {
    std::vector<VectorMeshSymbolVertex> verts;
    std::vector<uint16_t> indices;
};

struct VectorMeshInstanceSpec {
    uint16_t symIdx{0};
    uint8_t colOverride{0xFF};
    uint8_t instFlags{0}; // bit 0 = flipX, bit 1 = flipY, bit 2 = rot180
    float tx{0.0f};
    float ty{0.0f};
    float sx{1.0f};
    float sy{1.0f};
    float rot{0.0f}; // radians
};

struct VectorMeshDynamicCell {
    float minX{0.0f};
    float minY{0.0f};
    float maxX{360.0f};
    float maxY{504.0f};
    std::vector<VectorMeshInstanceSpec> instances;
    // Optional per-cell sparse semantic palette overrides: (paletteSlot, 0xAABBGGRR)
    std::vector<std::pair<uint8_t, uint32_t>> paletteOverrides;
};

/**
 * Decoded EMSH v2/v3 symbol library (palette + quantized symbols, cellCount may be 0)
 * for dynamic seed-driven assembly into a GPU-ready VectorMesh via EatScript.
 */
struct VectorMeshSymbolLibrary {
    float width{0.0f};
    float height{0.0f};
    std::vector<uint32_t> palette;
    std::vector<VectorMeshSymbol> symbols;

    [[nodiscard]] bool empty() const noexcept { return symbols.empty(); }

    static bool parse(const uint8_t* data, size_t size, VectorMeshSymbolLibrary& out);
    static bool parseAuto(const uint8_t* data, size_t size, VectorMeshSymbolLibrary& out);

    /**
     * Assembles a GPU-ready VectorMesh from dynamic cell instance lists and optional
     * deck-level and per-cell semantic palette overrides.
     */
    bool assemble(
        const std::vector<VectorMeshDynamicCell>& dynCells,
        VectorMesh& out,
        const std::vector<std::pair<uint8_t, uint32_t>>& deckPaletteOverrides = {}
    ) const;
};

} // namespace solengine

#endif // SOLENGINE_VECTOR_BINARY_HPP
