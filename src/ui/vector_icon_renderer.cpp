#include "solengine/ui/vector_icon_renderer.hpp"
#include "solengine/card_layout_codec.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/i18n.hpp"
#include "solengine/vector_binary.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <unordered_map>

namespace solengine {

namespace vector_icon {

void drawStar(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float outerRadius,
    float fillR, float fillG, float fillB, float fillA,
    float outlineR, float outlineG, float outlineB, float outlineA,
    float strokeWidth
) {
    if (outerRadius <= 0.0f || (fillA <= 0.0f && outlineA <= 0.0f)) return;

    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kInnerRatio = 0.38196601125f; // Golden ratio: (3 - sqrt(5)) / 2
    const float innerRadius = outerRadius * kInnerRatio;

    float vx[10];
    float vy[10];
    constexpr float startAngle = -kPi * 0.5f;
    constexpr float stepAngle = kPi * 0.2f;

    for (int i = 0; i < 10; ++i) {
        float angle = startAngle + static_cast<float>(i) * stepAngle;
        float rad = (i % 2 == 0) ? outerRadius : innerRadius;
        vx[i] = cx + rad * std::cos(angle);
        vy[i] = cy + rad * std::sin(angle);
    }

    if (fillA > 0.0f) {
        for (int i = 0; i < 10; ++i) {
            int next = (i + 1) % 10;
            r.drawTriangle(cx, cy, vx[i], vy[i], vx[next], vy[next], fillR, fillG, fillB, fillA);
        }
    }

    if (outlineA > 0.0f && strokeWidth > 0.0f) {
        for (int i = 0; i < 10; ++i) {
            int next = (i + 1) % 10;
            r.drawLine(vx[i], vy[i], vx[next], vy[next], outlineR, outlineG, outlineB, outlineA, strokeWidth);
        }
    }
}

void drawChevron(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float size,
    int direction,
    float red, float green, float blue, float alpha,
    float strokeWidth
) {
    if (size <= 0.0f || alpha <= 0.0f) return;
    float half = size * 0.5f;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
    if (direction == 0) { // Left <
        x0 = cx + half * 0.5f; y0 = cy - half;
        x1 = cx - half * 0.5f; y1 = cy;
        x2 = cx + half * 0.5f; y2 = cy + half;
    } else if (direction == 1) { // Right >
        x0 = cx - half * 0.5f; y0 = cy - half;
        x1 = cx + half * 0.5f; y1 = cy;
        x2 = cx - half * 0.5f; y2 = cy + half;
    } else if (direction == 2) { // Up ^
        x0 = cx - half; y0 = cy + half * 0.5f;
        x1 = cx;        y1 = cy - half * 0.5f;
        x2 = cx + half; y2 = cy + half * 0.5f;
    } else { // Down v
        x0 = cx - half; y0 = cy - half * 0.5f;
        x1 = cx;        y1 = cy + half * 0.5f;
        x2 = cx + half; y2 = cy - half * 0.5f;
    }
    r.drawLine(x0, y0, x1, y1, red, green, blue, alpha, strokeWidth);
    r.drawLine(x1, y1, x2, y2, red, green, blue, alpha, strokeWidth);
}

namespace {

struct LowPolyTri {
    float x0, y0, x1, y1, x2, y2;
    uint8_t shade; // 0 = shadow, 1 = base, 2 = highlight, 3 = bright accent
};

void drawLowPolyMesh(
    eatsbits::ui::BatchRenderer2D& r,
    const LowPolyTri* tris,
    size_t count,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    if (!tris || count == 0 || radius <= 0.5f || alpha <= 0.0f) return;

    if (drawShadow) {
        const float offX = std::max(1.0f, radius * 0.11f);
        const float offY = std::max(1.0f, radius * 0.11f);
        for (size_t i = 0; i < count; ++i) {
            const auto& t = tris[i];
            r.drawTriangle(
                cx + t.x0 * radius + offX, cy + t.y0 * radius + offY,
                cx + t.x1 * radius + offX, cy + t.y1 * radius + offY,
                cx + t.x2 * radius + offX, cy + t.y2 * radius + offY,
                0.04f, 0.03f, 0.02f, alpha * 0.85f
            );
        }
    }

    for (size_t i = 0; i < count; ++i) {
        const auto& t = tris[i];
        float cr = baseR, cg = baseG, cb = baseB;
        if (t.shade == 0) {
            cr = baseR * 0.58f;
            cg = baseG * 0.58f;
            cb = baseB * 0.58f;
        } else if (t.shade == 2) {
            cr = baseR * 0.45f + hiR * 0.55f;
            cg = baseG * 0.45f + hiG * 0.55f;
            cb = baseB * 0.45f + hiB * 0.55f;
        } else if (t.shade == 3) {
            cr = hiR;
            cg = hiG;
            cb = hiB;
        }
        r.drawTriangle(
            cx + t.x0 * radius, cy + t.y0 * radius,
            cx + t.x1 * radius, cy + t.y1 * radius,
            cx + t.x2 * radius, cy + t.y2 * radius,
            cr, cg, cb, alpha
        );
    }
}

} // anonymous namespace

void drawSeedIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Faceted hexagonal seed crystal with inner diamond table
    static constexpr LowPolyTri kTris[] = {
        {  0.00f, -0.92f,  0.76f, -0.44f,  0.00f, -0.42f, 2 },
        {  0.00f, -0.92f,  0.00f, -0.42f, -0.76f, -0.44f, 3 },
        { -0.76f, -0.44f,  0.00f, -0.42f, -0.36f,  0.00f, 2 },
        {  0.76f, -0.44f,  0.36f,  0.00f,  0.00f, -0.42f, 1 },
        {  0.76f, -0.44f,  0.76f,  0.44f,  0.36f,  0.00f, 0 },
        { -0.76f, -0.44f, -0.36f,  0.00f, -0.76f,  0.44f, 1 },
        { -0.76f,  0.44f, -0.36f,  0.00f,  0.00f,  0.42f, 0 },
        { -0.76f,  0.44f,  0.00f,  0.42f,  0.00f,  0.92f, 0 },
        {  0.76f,  0.44f,  0.00f,  0.92f,  0.00f,  0.42f, 0 },
        {  0.76f,  0.44f,  0.00f,  0.42f,  0.36f,  0.00f, 0 },
        {  0.00f, -0.42f,  0.36f,  0.00f,  0.00f,  0.42f, 1 },
        {  0.00f, -0.42f,  0.00f,  0.42f, -0.36f,  0.00f, 3 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawGameLibraryIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Three fanned low-poly cards with a faceted diamond pip on the front card
    static constexpr LowPolyTri kTris[] = {
        // Back-left card (shadow)
        { -0.88f, -0.42f, -0.28f, -0.62f, -0.08f,  0.48f, 0 },
        { -0.88f, -0.42f, -0.08f,  0.48f, -0.68f,  0.68f, 0 },
        // Middle card (base)
        { -0.42f, -0.78f,  0.26f, -0.78f,  0.26f,  0.42f, 1 },
        { -0.42f, -0.78f,  0.26f,  0.42f, -0.42f,  0.42f, 1 },
        // Front-right card (highlight)
        { -0.05f, -0.52f,  0.76f, -0.34f,  0.52f,  0.82f, 2 },
        { -0.05f, -0.52f,  0.52f,  0.82f, -0.29f,  0.64f, 2 },
        // Faceted diamond pip on front card
        {  0.28f, -0.10f,  0.20f,  0.40f,  0.02f,  0.11f, 3 },
        {  0.28f, -0.10f,  0.46f,  0.19f,  0.20f,  0.40f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawNewGameIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // 4-facet chiseled low-poly play prism pointing right
    static constexpr LowPolyTri kTris[] = {
        { -0.64f, -0.82f,  0.86f,  0.00f, -0.08f,  0.00f, 3 },
        { -0.64f, -0.82f, -0.08f,  0.00f, -0.42f,  0.00f, 2 },
        { -0.42f,  0.00f, -0.08f,  0.00f, -0.64f,  0.82f, 1 },
        { -0.08f,  0.00f,  0.86f,  0.00f, -0.64f,  0.82f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawRestartIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Chunky faceted 5-segment counter-clockwise ring + 2-facet arrowhead
    // Angles from 150 deg (tail) counter-clockwise through 90, 0, -90 deg (head at 12 o'clock)
    static constexpr float kPi = 3.14159265358979323846f;
    static constexpr float kAngles[6] = {
        155.0f * kPi / 180.0f,
        102.0f * kPi / 180.0f,
         48.0f * kPi / 180.0f,
         -6.0f * kPi / 180.0f,
        -52.0f * kPi / 180.0f,
        -88.0f * kPi / 180.0f
    };
    static constexpr uint8_t kSegShade[5] = { 0, 0, 1, 2, 2 };
    constexpr float rIn = 0.46f;
    constexpr float rOut = 0.82f;

    LowPolyTri tris[12];
    size_t n = 0;
    for (int i = 0; i < 5; ++i) {
        const float c0 = std::cos(kAngles[i]), s0 = std::sin(kAngles[i]);
        const float c1 = std::cos(kAngles[i + 1]), s1 = std::sin(kAngles[i + 1]);
        const float x0i = rIn * c0,  y0i = rIn * s0;
        const float x0o = rOut * c0, y0o = rOut * s0;
        const float x1i = rIn * c1,  y1i = rIn * s1;
        const float x1o = rOut * c1, y1o = rOut * s1;
        const uint8_t sh = kSegShade[i];
        tris[n++] = { x0i, y0i, x0o, y0o, x1o, y1o, sh };
        tris[n++] = { x0i, y0i, x1o, y1o, x1i, y1i, sh };
    }
    // 2-facet chiseled arrowhead at 12 o'clock pointing left
    tris[n++] = { -0.44f, -0.64f,  0.12f, -0.98f,  0.04f, -0.64f, 3 };
    tris[n++] = { -0.44f, -0.64f,  0.04f, -0.64f,  0.12f, -0.30f, 1 };

    drawLowPolyMesh(r, tris, n, cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawUndoIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Faceted chiseled return-left arrow
    static constexpr LowPolyTri kTris[] = {
        // 2-facet arrowhead pointing left
        { -0.84f, -0.22f, -0.24f, -0.74f, -0.34f, -0.22f, 3 },
        { -0.84f, -0.22f, -0.34f, -0.22f, -0.24f,  0.30f, 1 },
        // Upper shaft (highlight -> mid)
        { -0.34f, -0.36f,  0.46f, -0.36f,  0.32f, -0.06f, 2 },
        { -0.34f, -0.36f,  0.32f, -0.06f, -0.34f, -0.06f, 1 },
        // Chamfered corner turn
        {  0.46f, -0.36f,  0.78f,  0.04f,  0.32f, -0.06f, 1 },
        {  0.78f,  0.04f,  0.78f,  0.44f,  0.46f,  0.34f, 0 },
        {  0.78f,  0.04f,  0.46f,  0.34f,  0.32f, -0.06f, 1 },
        // Lower return tail (shadow)
        {  0.78f,  0.44f,  0.46f,  0.74f,  0.46f,  0.34f, 0 },
        {  0.46f,  0.34f,  0.46f,  0.74f,  0.02f,  0.74f, 0 },
        {  0.46f,  0.34f,  0.02f,  0.74f,  0.02f,  0.42f, 1 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawRedoIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Faceted chiseled return-right arrow (mirrored geometry, top-left lit)
    static constexpr LowPolyTri kTris[] = {
        // 2-facet arrowhead pointing right
        {  0.84f, -0.22f,  0.34f, -0.22f,  0.24f, -0.74f, 3 },
        {  0.84f, -0.22f,  0.24f,  0.30f,  0.34f, -0.22f, 0 },
        // Upper shaft
        { -0.46f, -0.36f,  0.34f, -0.36f,  0.34f, -0.06f, 2 },
        { -0.46f, -0.36f,  0.34f, -0.06f, -0.32f, -0.06f, 2 },
        // Chamfered corner turn
        { -0.46f, -0.36f, -0.32f, -0.06f, -0.78f,  0.04f, 2 },
        { -0.78f,  0.04f, -0.46f,  0.34f, -0.78f,  0.44f, 1 },
        { -0.78f,  0.04f, -0.32f, -0.06f, -0.46f,  0.34f, 1 },
        // Lower return tail
        { -0.78f,  0.44f, -0.46f,  0.34f, -0.46f,  0.74f, 0 },
        { -0.46f,  0.34f, -0.02f,  0.74f, -0.46f,  0.74f, 0 },
        { -0.46f,  0.34f, -0.02f,  0.42f, -0.02f,  0.74f, 1 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawAutoPlayIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Twin faceted fast-forward prisms
    static constexpr LowPolyTri kTris[] = {
        // Left prism
        { -0.82f, -0.66f,  0.02f,  0.00f, -0.52f,  0.00f, 3 },
        { -0.82f, -0.66f, -0.52f,  0.00f, -0.68f,  0.00f, 2 },
        { -0.68f,  0.00f, -0.52f,  0.00f, -0.82f,  0.66f, 1 },
        { -0.52f,  0.00f,  0.02f,  0.00f, -0.82f,  0.66f, 0 },
        // Right prism
        { -0.04f, -0.66f,  0.84f,  0.00f,  0.26f,  0.00f, 3 },
        { -0.04f, -0.66f,  0.26f,  0.00f,  0.10f,  0.00f, 2 },
        {  0.10f,  0.00f,  0.26f,  0.00f, -0.04f,  0.66f, 1 },
        {  0.26f,  0.00f,  0.84f,  0.00f, -0.04f,  0.66f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawSolvableDealIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // 8-facet chiseled 4-point compass star gem
    static constexpr LowPolyTri kTris[] = {
        // Top blade (left lit, right mid)
        {  0.00f, -0.94f,  0.00f,  0.00f, -0.24f, -0.24f, 3 },
        {  0.00f, -0.94f,  0.24f, -0.24f,  0.00f,  0.00f, 2 },
        // Right blade (top mid, bottom shadow)
        {  0.94f,  0.00f,  0.00f,  0.00f,  0.24f, -0.24f, 2 },
        {  0.94f,  0.00f,  0.24f,  0.24f,  0.00f,  0.00f, 0 },
        // Bottom blade (left mid, right shadow)
        {  0.00f,  0.94f, -0.24f,  0.24f,  0.00f,  0.00f, 1 },
        {  0.00f,  0.94f,  0.00f,  0.00f,  0.24f,  0.24f, 0 },
        // Left blade (top highlight, bottom mid)
        { -0.94f,  0.00f, -0.24f, -0.24f,  0.00f,  0.00f, 3 },
        { -0.94f,  0.00f,  0.00f,  0.00f, -0.24f,  0.24f, 1 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawHelpIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Chiseled angular '?' hook + 2-facet diamond dot
    static constexpr LowPolyTri kTris[] = {
        // Left riser
        { -0.46f, -0.34f, -0.46f, -0.66f, -0.20f, -0.62f, 2 },
        { -0.46f, -0.34f, -0.20f, -0.62f, -0.20f, -0.34f, 1 },
        // Top-left bevel into crown
        { -0.46f, -0.66f, -0.14f, -0.92f, -0.20f, -0.62f, 3 },
        { -0.14f, -0.92f,  0.22f, -0.92f, -0.20f, -0.62f, 3 },
        {  0.22f, -0.92f,  0.16f, -0.62f, -0.20f, -0.62f, 2 },
        // Top-right crown to outer right
        {  0.22f, -0.92f,  0.54f, -0.64f,  0.16f, -0.62f, 2 },
        {  0.54f, -0.64f,  0.26f, -0.48f,  0.16f, -0.62f, 1 },
        {  0.54f, -0.64f,  0.54f, -0.14f,  0.26f, -0.48f, 1 },
        {  0.54f, -0.14f,  0.26f, -0.20f,  0.26f, -0.48f, 0 },
        // Diagonal neck into stem
        {  0.54f, -0.14f,  0.14f,  0.20f,  0.26f, -0.20f, 0 },
        {  0.26f, -0.20f,  0.14f,  0.20f, -0.12f,  0.04f, 1 },
        {  0.14f,  0.20f,  0.14f,  0.38f, -0.12f,  0.38f, 0 },
        {  0.14f,  0.20f, -0.12f,  0.38f, -0.12f,  0.04f, 1 },
        // Diamond dot
        {  0.00f,  0.54f,  0.20f,  0.74f,  0.00f,  0.94f, 0 },
        {  0.00f,  0.54f,  0.00f,  0.94f, -0.20f,  0.74f, 3 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawHintIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Faceted low-poly lightbulb with bright core + angular rays + brass base
    static constexpr LowPolyTri kTris[] = {
        // Bulb dome (hexagonal crown)
        {  0.00f, -0.78f,  0.52f, -0.46f,  0.00f, -0.22f, 2 },
        {  0.00f, -0.78f,  0.00f, -0.22f, -0.52f, -0.46f, 3 },
        { -0.52f, -0.46f,  0.00f, -0.22f, -0.52f,  0.08f, 2 },
        {  0.52f, -0.46f,  0.52f,  0.08f,  0.00f, -0.22f, 1 },
        { -0.52f,  0.08f,  0.00f, -0.22f, -0.26f,  0.38f, 1 },
        {  0.52f,  0.08f,  0.26f,  0.38f,  0.00f, -0.22f, 0 },
        { -0.26f,  0.38f,  0.00f, -0.22f,  0.26f,  0.38f, 3 },
        // Screw base (2-facet trapezoid)
        { -0.24f,  0.46f,  0.24f,  0.46f, -0.16f,  0.86f, 1 },
        {  0.24f,  0.46f,  0.16f,  0.86f, -0.16f,  0.86f, 0 },
        // 3 angular light-ray wedges
        {  0.00f, -0.86f, -0.09f, -1.04f,  0.09f, -1.04f, 3 },
        { -0.62f, -0.54f, -0.84f, -0.70f, -0.72f, -0.82f, 3 },
        {  0.62f, -0.54f,  0.72f, -0.82f,  0.84f, -0.70f, 2 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawShowMeIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Chiseled low-poly Eye framing a faceted Play-prism pupil ("Watch Walkthrough / Show Me")
    static constexpr LowPolyTri kTris[] = {
        // Upper lid arch (beveled almond crown, lit top-left -> shadow right)
        { -0.98f,  0.00f, -0.44f, -0.64f, -0.64f,  0.00f, 3 },
        { -0.44f, -0.64f, -0.32f, -0.38f, -0.64f,  0.00f, 2 },
        { -0.44f, -0.64f,  0.00f, -0.72f, -0.32f, -0.38f, 3 },
        {  0.00f, -0.72f,  0.00f, -0.44f, -0.32f, -0.38f, 2 },
        {  0.00f, -0.72f,  0.44f, -0.64f,  0.00f, -0.44f, 2 },
        {  0.44f, -0.64f,  0.32f, -0.38f,  0.00f, -0.44f, 1 },
        {  0.44f, -0.64f,  0.98f,  0.00f,  0.32f, -0.38f, 1 },
        {  0.32f, -0.38f,  0.98f,  0.00f,  0.64f,  0.00f, 0 },
        // Lower lid arch (beveled almond base, mid-left -> deep shadow right)
        { -0.98f,  0.00f, -0.64f,  0.00f, -0.44f,  0.64f, 2 },
        { -0.64f,  0.00f, -0.32f,  0.38f, -0.44f,  0.64f, 1 },
        { -0.44f,  0.64f, -0.32f,  0.38f,  0.00f,  0.72f, 1 },
        { -0.32f,  0.38f,  0.00f,  0.44f,  0.00f,  0.72f, 0 },
        {  0.00f,  0.44f,  0.44f,  0.64f,  0.00f,  0.72f, 0 },
        {  0.00f,  0.44f,  0.32f,  0.38f,  0.44f,  0.64f, 0 },
        {  0.32f,  0.38f,  0.98f,  0.00f,  0.44f,  0.64f, 0 },
        {  0.32f,  0.38f,  0.64f,  0.00f,  0.98f,  0.00f, 1 },
        // Central 4-facet chiseled Play-prism pupil (optically centered slightly right)
        { -0.18f, -0.26f,  0.32f,  0.00f, -0.02f,  0.00f, 3 },
        { -0.18f, -0.26f, -0.02f,  0.00f, -0.18f,  0.00f, 2 },
        { -0.18f,  0.00f, -0.02f,  0.00f, -0.18f,  0.26f, 1 },
        { -0.02f,  0.00f,  0.32f,  0.00f, -0.18f,  0.26f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawVoiceReadIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    if (radius <= 0.5f || alpha <= 0.0f) return;

    // Chiseled low-poly Speaker Horn + radiating acoustic wave arcs ("Read Aloud / Voice Narration")
    static constexpr LowPolyTri kTris[] = {
        // Speaker body (left block, top-left lit -> bottom-right shaded)
        { -0.92f, -0.34f, -0.44f, -0.34f, -0.68f,  0.00f, 3 },
        { -0.92f, -0.34f, -0.68f,  0.00f, -0.92f,  0.34f, 2 },
        { -0.92f,  0.34f, -0.68f,  0.00f, -0.44f,  0.34f, 1 },
        { -0.44f, -0.34f, -0.44f,  0.34f, -0.68f,  0.00f, 1 },
        // Flared speaker horn cone (beveled upper & lower facets)
        { -0.44f, -0.34f,  0.14f, -0.76f, -0.10f,  0.00f, 3 },
        {  0.14f, -0.76f,  0.14f,  0.00f, -0.10f,  0.00f, 2 },
        { -0.44f, -0.34f, -0.10f,  0.00f, -0.44f,  0.34f, 1 },
        { -0.44f,  0.34f, -0.10f,  0.00f,  0.14f,  0.76f, 0 },
        { -0.10f,  0.00f,  0.14f,  0.00f,  0.14f,  0.76f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);

    // Two crisp radiating acoustic wave arcs centered on the right (3 o'clock = +pi/2 in drawArc)
    constexpr float kHalfPi = 1.5707963267948966f;
    const float waveCx = cx + 0.12f * radius;
    const float sw = std::clamp(radius * 0.19f, 1.05f, 2.2f);
    const float r1 = 0.44f * radius;
    const float r2 = 0.78f * radius;
    if (drawShadow) {
        const float off = std::max(0.8f, radius * 0.08f);
        r.drawArc(waveCx + off, cy + off, r1, kHalfPi - 0.65f, kHalfPi + 0.65f, 0.03f, 0.02f, 0.01f, alpha * 0.45f, sw, 10);
        r.drawArc(waveCx + off, cy + off, r2, kHalfPi - 0.72f, kHalfPi + 0.72f, 0.03f, 0.02f, 0.01f, alpha * 0.45f, sw, 12);
    }
    r.drawArc(waveCx, cy, r1, kHalfPi - 0.65f, kHalfPi + 0.65f, hiR, hiG, hiB, alpha * 0.96f, sw, 10);
    r.drawArc(waveCx, cy, r2, kHalfPi - 0.72f, kHalfPi + 0.72f, baseR, baseG, baseB, alpha * 0.85f, sw, 12);
}

void drawBellIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow,
    float rotationRad
) {
    // Chiseled low-poly brass alert bell (finial + faceted dome + flared rim + clapper)
    static constexpr LowPolyTri kBaseTris[] = {
        // Top finial knob
        {  0.00f, -0.98f,  0.16f, -0.82f,  0.00f, -0.72f, 2 },
        {  0.00f, -0.98f,  0.00f, -0.72f, -0.16f, -0.82f, 3 },
        // Upper dome crown (4 faceted panels)
        {  0.00f, -0.76f, -0.16f, -0.32f, -0.48f, -0.30f, 3 },
        {  0.00f, -0.76f,  0.16f, -0.32f, -0.16f, -0.32f, 3 },
        {  0.00f, -0.76f,  0.48f, -0.30f,  0.16f, -0.32f, 2 },
        { -0.48f, -0.30f, -0.16f, -0.32f, -0.66f,  0.34f, 2 },
        // Flared bell body (left lit -> center highlight -> right shadow)
        { -0.16f, -0.32f, -0.22f,  0.34f, -0.66f,  0.34f, 3 },
        { -0.16f, -0.32f,  0.16f, -0.32f, -0.22f,  0.34f, 2 },
        {  0.16f, -0.32f,  0.22f,  0.34f, -0.22f,  0.34f, 2 },
        {  0.16f, -0.32f,  0.48f, -0.30f,  0.22f,  0.34f, 1 },
        {  0.48f, -0.30f,  0.66f,  0.34f,  0.22f,  0.34f, 0 },
        // Flared brass rim / lip
        { -0.66f,  0.34f, -0.22f,  0.34f, -0.88f,  0.56f, 3 },
        { -0.88f,  0.56f, -0.22f,  0.34f, -0.22f,  0.56f, 2 },
        { -0.22f,  0.34f,  0.22f,  0.34f, -0.22f,  0.56f, 2 },
        {  0.22f,  0.34f,  0.22f,  0.56f, -0.22f,  0.56f, 1 },
        {  0.22f,  0.34f,  0.66f,  0.34f,  0.22f,  0.56f, 1 },
        {  0.66f,  0.34f,  0.88f,  0.56f,  0.22f,  0.56f, 0 },
        // Clapper beneath rim
        { -0.22f,  0.60f,  0.00f,  0.60f,  0.00f,  0.92f, 2 },
        {  0.00f,  0.60f,  0.22f,  0.60f,  0.00f,  0.92f, 0 },
    };
    constexpr size_t kCount = sizeof(kBaseTris) / sizeof(kBaseTris[0]);
    if (std::abs(rotationRad) < 0.0005f) {
        drawLowPolyMesh(r, kBaseTris, kCount, cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
        return;
    }
    const float c = std::cos(rotationRad);
    const float s = std::sin(rotationRad);
    constexpr float pivotY = -0.25f;
    auto rot = [&](float x, float y, float& ox, float& oy) {
        const float dy = y - pivotY;
        ox = x * c - dy * s;
        oy = x * s + dy * c + pivotY;
    };
    LowPolyTri rotated[kCount];
    for (size_t i = 0; i < kCount; ++i) {
        rot(kBaseTris[i].x0, kBaseTris[i].y0, rotated[i].x0, rotated[i].y0);
        rot(kBaseTris[i].x1, kBaseTris[i].y1, rotated[i].x1, rotated[i].y1);
        rot(kBaseTris[i].x2, kBaseTris[i].y2, rotated[i].x2, rotated[i].y2);
        rotated[i].shade = kBaseTris[i].shade;
    }
    drawLowPolyMesh(r, rotated, kCount, cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawPauseIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // Twin chiseled vertical bars
    static constexpr LowPolyTri kTris[] = {
        { -0.66f, -0.74f, -0.18f, -0.74f, -0.66f,  0.74f, 3 },
        { -0.18f, -0.74f, -0.18f,  0.74f, -0.66f,  0.74f, 1 },
        {  0.18f, -0.74f,  0.66f, -0.74f,  0.18f,  0.74f, 2 },
        {  0.66f, -0.74f,  0.66f,  0.74f,  0.18f,  0.74f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawStepForwardIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // 4-facet play prism + 2-facet right stop bar
    static constexpr LowPolyTri kTris[] = {
        { -0.74f, -0.72f,  0.24f,  0.00f, -0.44f,  0.00f, 3 },
        { -0.74f, -0.72f, -0.44f,  0.00f, -0.58f,  0.00f, 2 },
        { -0.58f,  0.00f, -0.44f,  0.00f, -0.74f,  0.72f, 1 },
        { -0.44f,  0.00f,  0.24f,  0.00f, -0.74f,  0.72f, 0 },
        {  0.34f, -0.72f,  0.72f, -0.72f,  0.34f,  0.72f, 2 },
        {  0.72f, -0.72f,  0.72f,  0.72f,  0.34f,  0.72f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawStepBackwardIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // 2-facet left stop bar + 4-facet play prism pointing left
    static constexpr LowPolyTri kTris[] = {
        { -0.72f, -0.72f, -0.34f, -0.72f, -0.72f,  0.72f, 3 },
        { -0.34f, -0.72f, -0.34f,  0.72f, -0.72f,  0.72f, 1 },
        {  0.74f, -0.72f,  0.58f,  0.00f, -0.24f,  0.00f, 2 },
        {  0.74f, -0.72f,  0.44f,  0.00f,  0.58f,  0.00f, 3 },
        {  0.44f,  0.00f,  0.74f,  0.72f,  0.58f,  0.00f, 0 },
        { -0.24f,  0.00f,  0.74f,  0.72f,  0.44f,  0.00f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawStopIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha,
    bool drawShadow
) {
    // 4-facet chiseled square Stop block (top-left lit, bottom-right shadowed)
    static constexpr LowPolyTri kTris[] = {
        { -0.68f, -0.68f,  0.68f, -0.68f, -0.10f, -0.10f, 3 },
        { -0.68f, -0.68f, -0.10f, -0.10f, -0.68f,  0.68f, 2 },
        {  0.68f, -0.68f,  0.68f,  0.68f, -0.10f, -0.10f, 1 },
        { -0.68f,  0.68f, -0.10f, -0.10f,  0.68f,  0.68f, 0 },
    };
    drawLowPolyMesh(r, kTris, sizeof(kTris) / sizeof(kTris[0]),
                    cx, cy, radius, baseR, baseG, baseB, hiR, hiG, hiB, alpha, drawShadow);
}

void drawStatsGaugeIcon(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy, float radius,
    float winRate01, bool hasData,
    float baseR, float baseG, float baseB,
    float hiR, float hiG, float hiB,
    float alpha
) {
    if (radius <= 2.0f || alpha <= 0.0f) return;
    constexpr float kPi = 3.14159265358979323846f;
    const float clamped = std::clamp(winRate01, 0.0f, 1.0f);

    // 1. Outer recessed ring track (subtle dial bezel)
    const float ringR = radius * 0.90f;
    const float ringThick = std::clamp(radius * 0.19f, 1.6f, 3.2f);
    r.drawArc(cx, cy, ringR, 0.0f, 2.0f * kPi, 0.09f, 0.08f, 0.07f, alpha * 0.85f, ringThick, 28);
    r.drawArc(cx, cy, ringR, 0.0f, 2.0f * kPi, baseR * 0.55f, baseG * 0.50f, baseB * 0.45f, alpha * 0.35f, ringThick * 0.55f, 28);

    // 2. Live win-rate arc starting at 12 o'clock (-PI/2)
    if (hasData && clamped > 0.005f) {
        const float startA = -0.5f * kPi;
        const float endA = startA + clamped * 2.0f * kPi;
        // Blend from warm furnace amber (low WR) to luminous emerald-gold (high WR)
        const float arcR = 0.95f * (1.0f - clamped * 0.52f) + 0.36f * (clamped * 0.52f);
        const float arcG = 0.58f * (1.0f - clamped * 0.52f) + 0.90f * (clamped * 0.52f);
        const float arcB = 0.14f * (1.0f - clamped * 0.52f) + 0.48f * (clamped * 0.52f);
        r.drawArc(cx, cy, ringR, startA, endA, arcR, arcG, arcB, alpha * 0.28f, ringThick + 2.0f, 28);
        r.drawArc(cx, cy, ringR, startA, endA, arcR, arcG, arcB, alpha * 0.96f, ringThick, 28);
    }

    // 3. Center 3-bar chiseled histogram (unmistakably "Stats" even at 0% / 0 games)
    const float barW = std::max(1.8f, radius * 0.22f);
    const float barGap = std::max(1.2f, radius * 0.12f);
    const float totalW = barW * 3.0f + barGap * 2.0f;
    const float baseY = cy + radius * 0.40f;
    const float maxBarH = radius * 0.82f;
    const float heights[3] = { maxBarH * 0.46f, maxBarH * 0.96f, maxBarH * 0.68f };

    for (int i = 0; i < 3; ++i) {
        const float bx = cx - totalW * 0.5f + static_cast<float>(i) * (barW + barGap);
        const float bh = heights[i];
        const float by = baseY - bh;
        // Drop shadow
        r.drawRoundedRect(bx + 0.9f, by + 1.0f, barW, bh, 0.8f, 0.04f, 0.03f, 0.02f, alpha * 0.80f, 2);
        // Main brass body
        r.drawRoundedRect(bx, by, barW, bh, 0.8f, baseR, baseG, baseB, alpha * 0.95f, 2);
        // Top highlight bevel
        r.drawRect(bx, by, barW, std::max(1.0f, bh * 0.24f), hiR, hiG, hiB, alpha * 0.85f);
    }
    // Subtle baseline under the 3 bars
    r.drawLine(cx - totalW * 0.56f, baseY + 1.1f, cx + totalW * 0.56f, baseY + 1.1f,
               hiR, hiG, hiB, alpha * 0.65f, 1.1f);
}

void drawHudMicroIcon(
    eatsbits::ui::BatchRenderer2D& r,
    HudMicroIcon icon,
    float cx, float cy, float radius,
    float colR, float colG, float colB,
    float alpha
) {
    if (radius <= 1.0f || alpha <= 0.0f) return;
    constexpr float kPi = 3.14159265358979323846f;
    const float s = radius;
    const float sw = std::clamp(s * 0.24f, 1.0f, 2.0f);

    switch (icon) {
        case HudMicroIcon::Crown: {
            // 3-peak crown
            const float bot = cy + s * 0.55f;
            const float mid = cy + s * 0.05f;
            const float top = cy - s * 0.62f;
            r.drawTriangle(cx - s * 0.78f, bot, cx - s * 0.85f, top + s * 0.25f, cx - s * 0.25f, mid, colR, colG, colB, alpha);
            r.drawTriangle(cx - s * 0.35f, bot, cx, top, cx + s * 0.35f, bot, colR, colG, colB, alpha);
            r.drawTriangle(cx + s * 0.78f, bot, cx + s * 0.25f, mid, cx + s * 0.85f, top + s * 0.25f, colR, colG, colB, alpha);
            r.drawRoundedRect(cx - s * 0.78f, bot - s * 0.24f, s * 1.56f, s * 0.34f, 1.0f, colR, colG, colB, alpha, 2);
            break;
        }
        case HudMicroIcon::MoveArrow: {
            // Mini card + curved forward arrow
            r.drawRoundedRectOutline(cx - s * 0.75f, cy - s * 0.60f, s * 0.82f, s * 1.15f, 1.2f, colR, colG, colB, alpha * 0.88f, sw, 2);
            r.drawLine(cx - s * 0.15f, cy, cx + s * 0.78f, cy, colR, colG, colB, alpha, sw);
            r.drawLine(cx + s * 0.38f, cy - s * 0.38f, cx + s * 0.80f, cy, colR, colG, colB, alpha, sw);
            r.drawLine(cx + s * 0.38f, cy + s * 0.38f, cx + s * 0.80f, cy, colR, colG, colB, alpha, sw);
            break;
        }
        case HudMicroIcon::Clock: {
            r.drawCircleOutline(cx, cy, s * 0.82f, colR, colG, colB, alpha * 0.90f, sw, 18);
            r.drawLine(cx, cy, cx, cy - s * 0.48f, colR, colG, colB, alpha, sw);
            r.drawLine(cx, cy, cx + s * 0.38f, cy + s * 0.18f, colR, colG, colB, alpha, sw);
            break;
        }
        case HudMicroIcon::Flame: {
            r.drawTriangle(cx, cy - s * 0.90f, cx - s * 0.62f, cy + s * 0.25f, cx + s * 0.62f, cy + s * 0.25f, colR, colG, colB, alpha);
            r.drawCircle(cx, cy + s * 0.26f, s * 0.56f, colR, colG, colB, alpha, 14);
            r.drawCircle(cx, cy + s * 0.36f, s * 0.26f, 1.0f, 0.94f, 0.70f, alpha * 0.88f, 10);
            break;
        }
        case HudMicroIcon::Heart: {
            const float rLob = s * 0.44f;
            r.drawCircle(cx - s * 0.36f, cy - s * 0.20f, rLob, colR, colG, colB, alpha, 12);
            r.drawCircle(cx + s * 0.36f, cy - s * 0.20f, rLob, colR, colG, colB, alpha, 12);
            r.drawTriangle(cx - s * 0.76f, cy - s * 0.04f, cx + s * 0.76f, cy - s * 0.04f, cx, cy + s * 0.86f, colR, colG, colB, alpha);
            break;
        }
        case HudMicroIcon::Sword: {
            // Diagonal blade + crossguard + pommel
            r.drawLine(cx - s * 0.62f, cy + s * 0.62f, cx + s * 0.72f, cy - s * 0.72f, colR, colG, colB, alpha, sw * 1.25f);
            r.drawLine(cx - s * 0.50f, cy - s * 0.06f, cx + s * 0.06f, cy + s * 0.50f, colR, colG, colB, alpha, sw * 1.15f);
            r.drawCircle(cx - s * 0.68f, cy + s * 0.68f, s * 0.18f, colR, colG, colB, alpha, 8);
            break;
        }
        case HudMicroIcon::Shield: {
            r.drawRoundedRect(cx - s * 0.66f, cy - s * 0.72f, s * 1.32f, s * 0.86f, 1.5f, colR, colG, colB, alpha * 0.90f, 2);
            r.drawTriangle(cx - s * 0.66f, cy + s * 0.06f, cx + s * 0.66f, cy + s * 0.06f, cx, cy + s * 0.86f, colR, colG, colB, alpha * 0.90f);
            break;
        }
        case HudMicroIcon::Potion: {
            r.drawRect(cx - s * 0.22f, cy - s * 0.78f, s * 0.44f, s * 0.36f, colR, colG, colB, alpha * 0.88f);
            r.drawCircle(cx, cy + s * 0.22f, s * 0.58f, colR, colG, colB, alpha, 14);
            r.drawLine(cx - s * 0.34f, cy - s * 0.78f, cx + s * 0.34f, cy - s * 0.78f, colR, colG, colB, alpha, sw);
            break;
        }
        case HudMicroIcon::Boot: {
            // Stylized swift retreat / boot silhouette
            r.drawRoundedRect(cx - s * 0.48f, cy - s * 0.72f, s * 0.54f, s * 1.12f, 1.2f, colR, colG, colB, alpha, 2);
            r.drawRoundedRect(cx - s * 0.48f, cy + s * 0.14f, s * 1.16f, s * 0.48f, 1.6f, colR, colG, colB, alpha, 2);
            break;
        }
        case HudMicroIcon::Check: {
            r.drawLine(cx - s * 0.66f, cy + s * 0.06f, cx - s * 0.14f, cy + s * 0.58f, colR, colG, colB, alpha, sw * 1.3f);
            r.drawLine(cx - s * 0.14f, cy + s * 0.58f, cx + s * 0.72f, cy - s * 0.54f, colR, colG, colB, alpha, sw * 1.3f);
            break;
        }
        case HudMicroIcon::AssistedCheck: {
            r.drawArc(cx, cy, s * 0.78f, 0.25f * kPi, 1.80f * kPi, colR, colG, colB, alpha * 0.75f, sw * 0.85f, 16);
            r.drawLine(cx - s * 0.40f, cy + s * 0.04f, cx - s * 0.06f, cy + s * 0.38f, colR, colG, colB, alpha, sw * 1.1f);
            r.drawLine(cx - s * 0.06f, cy + s * 0.38f, cx + s * 0.48f, cy - s * 0.34f, colR, colG, colB, alpha, sw * 1.1f);
            break;
        }
        case HudMicroIcon::Cross: {
            r.drawLine(cx - s * 0.58f, cy - s * 0.58f, cx + s * 0.58f, cy + s * 0.58f, colR, colG, colB, alpha, sw * 1.25f);
            r.drawLine(cx + s * 0.58f, cy - s * 0.58f, cx - s * 0.58f, cy + s * 0.58f, colR, colG, colB, alpha, sw * 1.25f);
            break;
        }
        case HudMicroIcon::Decks: {
            r.drawRoundedRect(cx - s * 0.72f, cy - s * 0.68f, s * 0.92f, s * 1.18f, 1.2f, colR * 0.65f, colG * 0.65f, colB * 0.65f, alpha * 0.85f, 2);
            r.drawRoundedRect(cx - s * 0.22f, cy - s * 0.46f, s * 0.92f, s * 1.18f, 1.2f, colR, colG, colB, alpha, 2);
            break;
        }
        case HudMicroIcon::Trophy: {
            r.drawRoundedRect(cx - s * 0.56f, cy - s * 0.74f, s * 1.12f, s * 0.84f, 2.0f, colR, colG, colB, alpha, 2);
            r.drawRect(cx - s * 0.14f, cy + s * 0.08f, s * 0.28f, s * 0.44f, colR, colG, colB, alpha);
            r.drawRoundedRect(cx - s * 0.48f, cy + s * 0.48f, s * 0.96f, s * 0.26f, 1.0f, colR, colG, colB, alpha, 2);
            break;
        }
    }
}

namespace {
void drawLayoutVariantMicroBadge(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireGameDef& def,
    float x, float y, float w, float h,
    float accentR, float accentG, float accentB,
    float alpha
) {
    if (w < 17.0f || h < 13.0f || alpha <= 0.0f) return;

    const char* badgeTxt = nullptr;
    float br = accentR, bg = accentG, bb = accentB;
    if (def.id.find("vegas") != std::string::npos) {
        badgeTxt = "$";
        br = 0.45f; bg = 0.92f; bb = 0.55f;
    } else if (def.stockDealMode == "waste_draw_3" || def.stockDealCount == 3) {
        badgeTxt = "3";
    } else if (def.suitCount == 1) {
        badgeTxt = "1";
    } else if (def.suitCount == 2) {
        badgeTxt = "2";
        br = 0.94f; bg = 0.48f; bb = 0.42f;
    } else if (def.decks >= 2 && w >= 24.0f) {
        badgeTxt = "2";
    }
    if (!badgeTxt) return;

    const float bh = std::clamp(h * 0.44f, 8.5f, 13.0f);
    const float bw = bh;
    const float bx = x + w - bw - 1.5f;
    const float by = y + h - bh - 1.5f;
    r.drawRoundedRect(bx, by, bw, bh, bh * 0.42f, 0.06f, 0.055f, 0.05f, alpha * 0.92f, 3);
    r.drawRoundedRectOutline(bx, by, bw, bh, bh * 0.42f, br, bg, bb, alpha * 0.90f, 0.9f, 3);
    const float fSz = std::clamp(bh * 0.72f, 6.2f, 9.2f);
    const float tw = eatsbits::ui::glyph::getVectorTextWidth(fSz, badgeTxt);
    eatsbits::ui::glyph::drawVectorText(r, badgeTxt, bx + (bw - tw) * 0.5f, by + (bh - fSz) * 0.5f - 0.3f, fSz,
                                        br, bg, bb, alpha);
}
} // namespace

void drawGameLayoutIcon(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireGameDef& def,
    float x, float y, float w, float h,
    float accentR, float accentG, float accentB,
    float trimR, float trimG, float trimB,
    float alpha,
    bool detailed,
    bool drawFrame
) {
    if (w <= 4.0f || h <= 4.0f || alpha <= 0.0f) return;

    // Subtle tabletop well backdrop (optional; omitted when embedded edge-to-edge inside a framed toolbar badge)
    if (drawFrame) {
        const float bgR = 0.05f, bgG = 0.13f, bgB = 0.09f;
        r.drawRoundedRect(x, y, w, h, detailed ? 5.0f : 3.5f, bgR, bgG, bgB, alpha * 0.90f, 4);
        r.drawRoundedRectOutline(x, y, w, h, detailed ? 5.0f : 3.5f, trimR, trimG, trimB, alpha * 0.45f, 1.0f, 4);
    }

    const float padX = drawFrame ? std::max(2.0f, w * 0.09f) : std::max(1.5f, w * 0.045f);
    const float padY = drawFrame ? std::max(2.0f, h * 0.10f) : std::max(1.5f, h * 0.055f);
    const float ix = x + padX;
    const float iy = y + padY;
    const float iw = std::max(4.0f, w - padX * 2.0f);
    const float ih = std::max(4.0f, h - padY * 2.0f);

    const float cardR = 0.94f, cardG = 0.91f, cardB = 0.85f;
    const float backR = accentR * 0.55f + 0.16f;
    const float backG = accentG * 0.45f + 0.14f;
    const float backB = accentB * 0.35f + 0.14f;
    const float fndR = accentR, fndG = accentG, fndB = accentB;

    auto drawMiniCard = [&](float cx, float cy, float cw, float ch, bool faceUp, bool isFoundation) {
        const float rad = std::min(1.8f, std::min(cw, ch) * 0.22f);
        if (isFoundation) {
            r.drawRoundedRect(cx, cy, cw, ch, rad, fndR * 0.26f + 0.06f, fndG * 0.26f + 0.06f, fndB * 0.26f + 0.05f, alpha * 0.92f, 2);
            r.drawRoundedRectOutline(cx, cy, cw, ch, rad, fndR, fndG, fndB, alpha * 0.85f, 0.9f, 2);
        } else if (faceUp) {
            r.drawRoundedRect(cx, cy, cw, ch, rad, cardR, cardG, cardB, alpha * 0.95f, 2);
            if (detailed && cw >= 5.0f && ch >= 6.0f) {
                r.drawRoundedRectOutline(cx, cy, cw, ch, rad, 0.18f, 0.15f, 0.12f, alpha * 0.55f, 0.7f, 2);
            }
        } else {
            r.drawRoundedRect(cx, cy, cw, ch, rad, backR, backG, backB, alpha * 0.88f, 2);
        }
    };

    const std::string& lay = def.layout;
    const bool hasStock = (def.stockDealMode != "none" && !def.stockDealMode.empty());

    // Data-driven icon layout (`IL1:` compact blueprint or `CL1:` / JSON `card-layout/1`) — single source of truth from on_layout()
    if (!def.layoutCl1.empty()) {
        enum class IconPileRole : uint8_t {
            Tableau = 0,
            Foundation = 1,
            Stock = 2,
            Reserve = 3,
        };
        struct CompactIconPile {
            float x{0.0f};
            float y{0.0f};
            float fanUpX{0.0f};
            float fanUpY{0.0f};
            float cosR{1.0f};
            float sinR{0.0f};
            IconPileRole role{IconPileRole::Tableau};
            bool rotated{false};
        };
        struct CachedIconLayout {
            bool valid{false};
            float minX{0.0f}, maxX{1.0f}, minY{0.0f}, maxY{1.4f};
            float aspect{1.4f};
            std::vector<CompactIconPile> piles;
        };
        static std::unordered_map<std::string, CachedIconLayout> s_cl1Cache;
        auto it = s_cl1Cache.find(def.id);
        if (it == s_cl1Cache.end()) {
            CachedIconLayout entry;
            constexpr float kDegToRad = 3.14159265359f / 180.0f;
            auto appendPile = [&](IconPileRole role, float px, float py, float rotDeg, float fanX, float fanY) {
                const float rad = rotDeg * kDegToRad;
                const float c = std::cos(rad);
                const float s = std::sin(rad);
                const float ca = std::abs(c);
                const float sa = std::abs(s);
                const float hw = 0.5f * ca + 0.5f * entry.aspect * sa;
                const float hh = 0.5f * sa + 0.5f * entry.aspect * ca;
                entry.minX = std::min(entry.minX, px - hw);
                entry.maxX = std::max(entry.maxX, px + hw);
                entry.minY = std::min(entry.minY, py - hh);
                entry.maxY = std::max(entry.maxY, py + hh);

                CompactIconPile cp;
                cp.x = px;
                cp.y = py;
                cp.fanUpX = fanX;
                cp.fanUpY = fanY;
                cp.cosR = c;
                cp.sinR = s;
                cp.rotated = (std::abs(rotDeg) > 0.5f);
                cp.role = role;
                entry.piles.push_back(cp);
            };

            if (def.layoutCl1.size() > 4 && def.layoutCl1.compare(0, 4, "IL1:") == 0) {
                // Ultra-compact icon layout format: "IL1:<role><x>,<y>[,<rot>[,<fx>,<fy>]];..."
                entry.aspect = 1.4f;
                entry.minX = 1e9f; entry.maxX = -1e9f;
                entry.minY = 1e9f; entry.maxY = -1e9f;
                const char* ptr = def.layoutCl1.c_str() + 4;
                const char* end = def.layoutCl1.c_str() + def.layoutCl1.size();
                while (ptr < end) {
                    const char roleCh = *ptr++;
                    IconPileRole role = IconPileRole::Tableau;
                    if (roleCh == 'f') role = IconPileRole::Foundation;
                    else if (roleCh == 's') role = IconPileRole::Stock;
                    else if (roleCh == 'r') role = IconPileRole::Reserve;

                    char* next = nullptr;
                    const float px = std::strtof(ptr, &next);
                    if (next == ptr || next >= end || *next != ',') break;
                    ptr = next + 1;
                    const float py = std::strtof(ptr, &next);
                    if (next == ptr) break;
                    ptr = next;

                    float rotDeg = 0.0f;
                    float fanX = 0.0f;
                    float fanY = 0.0f;
                    if (ptr < end && *ptr == ',') {
                        ++ptr;
                        rotDeg = std::strtof(ptr, &next);
                        ptr = next;
                        if (ptr < end && *ptr == ',') {
                            ++ptr;
                            fanX = std::strtof(ptr, &next);
                            ptr = next;
                            if (ptr < end && *ptr == ',') {
                                ++ptr;
                                fanY = std::strtof(ptr, &next);
                                ptr = next;
                            }
                        }
                    }
                    appendPile(role, px, py, rotDeg, fanX, fanY);
                    if (ptr < end && *ptr == ';') ++ptr;
                }
                entry.valid = !entry.piles.empty();
            } else {
                CardLayoutDoc doc;
                if (parseCardLayoutJson(def.layoutCl1, doc) && !doc.piles.empty()) {
                    entry.valid = true;
                    entry.aspect = (doc.cardAspect > 0.4f && doc.cardAspect < 3.0f) ? doc.cardAspect : 1.4f;
                    std::stable_sort(doc.piles.begin(), doc.piles.end(),
                                     [](const CardLayoutPile& a, const CardLayoutPile& b) { return a.z < b.z; });
                    entry.minX = 1e9f; entry.maxX = -1e9f;
                    entry.minY = 1e9f; entry.maxY = -1e9f;
                    entry.piles.reserve(doc.piles.size());
                    for (const auto& p : doc.piles) {
                        IconPileRole role = IconPileRole::Tableau;
                        if (p.role == "foundation") role = IconPileRole::Foundation;
                        else if (p.role == "stock") role = IconPileRole::Stock;
                        else if (p.role == "reserve" || p.role == "freecell") role = IconPileRole::Reserve;
                        appendPile(role, p.x, p.y, p.rot, p.fanUpX, p.fanUpY);
                    }
                }
            }
            it = s_cl1Cache.emplace(def.id, std::move(entry)).first;
        }

        const auto& cl = it->second;
        if (cl.valid) {
            const float spanW = std::max(1.0f, cl.maxX - cl.minX);
            const float spanH = std::max(cl.aspect, cl.maxY - cl.minY);
            const float cw = std::clamp(std::min(iw / spanW, ih / spanH), 2.0f, detailed ? 14.0f : 7.0f);
            const float ch = cw * cl.aspect;
            const float ox = ix + (iw - spanW * cw) * 0.5f - cl.minX * cw;
            const float oy = iy + (ih - spanH * cw) * 0.5f - cl.minY * cw;

            auto drawRotatedCard = [&](float cx, float cy, float c, float s, bool faceUp, bool isFoundation, bool isReserve) {
                const float hw = cw * 0.5f;
                const float hh = ch * 0.5f;
                eatsbits::ui::Point2D pts[4] = {
                    {cx + (-hw * c - -hh * s), cy + (-hw * s + -hh * c)},
                    {cx + ( hw * c - -hh * s), cy + ( hw * s + -hh * c)},
                    {cx + ( hw * c -  hh * s), cy + ( hw * s +  hh * c)},
                    {cx + (-hw * c -  hh * s), cy + (-hw * s +  hh * c)},
                };
                float cr = backR, cg = backG, cb = backB, ca = alpha * 0.88f;
                if (isFoundation) {
                    cr = fndR * 0.35f + 0.08f; cg = fndG * 0.35f + 0.08f; cb = fndB * 0.35f + 0.06f; ca = alpha * 0.94f;
                } else if (isReserve) {
                    cr = backR * 1.12f; cg = backG * 0.95f; cb = backB * 0.85f; ca = alpha * 0.92f;
                } else if (faceUp) {
                    cr = cardR; cg = cardG; cb = cardB; ca = alpha * 0.95f;
                }
                // Use batched GPU triangles (drawConvexPolygon is software-backend only!)
                r.drawTriangle(pts[0].x, pts[0].y, pts[1].x, pts[1].y, pts[2].x, pts[2].y, cr, cg, cb, ca);
                r.drawTriangle(pts[0].x, pts[0].y, pts[2].x, pts[2].y, pts[3].x, pts[3].y, cr, cg, cb, ca);
                if (isFoundation) {
                    r.drawLine(pts[0].x, pts[0].y, pts[1].x, pts[1].y, fndR, fndG, fndB, alpha * 0.85f, 0.8f);
                    r.drawLine(pts[1].x, pts[1].y, pts[2].x, pts[2].y, fndR, fndG, fndB, alpha * 0.85f, 0.8f);
                    r.drawLine(pts[2].x, pts[2].y, pts[3].x, pts[3].y, fndR, fndG, fndB, alpha * 0.85f, 0.8f);
                    r.drawLine(pts[3].x, pts[3].y, pts[0].x, pts[0].y, fndR, fndG, fndB, alpha * 0.85f, 0.8f);
                }
            };

            for (const auto& p : cl.piles) {
                const bool isFnd = (p.role == IconPileRole::Foundation);
                const bool isStk = (p.role == IconPileRole::Stock);
                const bool isRes = (p.role == IconPileRole::Reserve);
                const bool faceUp = !isStk;
                const float cx = ox + p.x * cw;
                const float cy = oy + p.y * cw;

                if (p.rotated) {
                    if (isRes && std::abs(p.fanUpY) > 0.05f) {
                        // Tall fanned reserve / spine (e.g. Backbone's 11-card slanted spine):
                        // render a compact 5-step cascade so the full spine connects to the Cap.
                        const int steps = detailed ? 6 : 5;
                        const float stepMul = detailed ? 1.85f : 2.15f;
                        for (int k = 0; k < steps; ++k) {
                            const float offX = p.fanUpX * cw * (stepMul * static_cast<float>(k));
                            const float offY = p.fanUpY * cw * (stepMul * static_cast<float>(k));
                            drawRotatedCard(cx + offX, cy + offY, p.cosR, p.sinR, faceUp, isFnd, isRes);
                        }
                    } else {
                        drawRotatedCard(cx, cy, p.cosR, p.sinR, faceUp, isFnd, isRes);
                        if (detailed && (std::abs(p.fanUpX) > 0.05f || std::abs(p.fanUpY) > 0.05f)) {
                            drawRotatedCard(cx + p.fanUpX * cw * 0.55f, cy + p.fanUpY * cw * 0.55f, p.cosR, p.sinR, faceUp, isFnd, isRes);
                        }
                    }
                } else {
                    if (isRes) {
                        const float rad = std::min(1.8f, std::min(cw, ch) * 0.22f);
                        const int steps = (std::abs(p.fanUpY) > 0.05f) ? (detailed ? 5 : 4) : 1;
                        const float stepMul = (steps > 1) ? 2.2f : 0.0f;
                        for (int k = 0; k < steps; ++k) {
                            const float offX = p.fanUpX * cw * (stepMul * static_cast<float>(k));
                            const float offY = p.fanUpY * cw * (stepMul * static_cast<float>(k));
                            r.drawRoundedRect(cx - cw * 0.5f + offX, cy - ch * 0.5f + offY, cw, ch, rad,
                                              backR * 1.12f, backG * 0.95f, backB * 0.85f, alpha * 0.92f, 2);
                        }
                    } else {
                        drawMiniCard(cx - cw * 0.5f, cy - ch * 0.5f, cw, ch, faceUp, isFnd);
                    }
                    if (detailed && !isRes && (std::abs(p.fanUpX) > 0.05f || std::abs(p.fanUpY) > 0.05f)) {
                        drawMiniCard(cx - cw * 0.5f + p.fanUpX * cw * 0.55f,
                                     cy - ch * 0.5f + p.fanUpY * cw * 0.55f, cw, ch, faceUp, isFnd);
                    }
                }
            }

            drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
            return;
        }
    }

    if (lay == "pyramid") {
        // 5-row miniature card pyramid + bottom stock/waste
        const int rows = detailed ? 5 : 4;
        const float pyH = ih * 0.74f;
        const float cw = std::clamp(iw / static_cast<float>(rows + 1.5f), 2.8f, detailed ? 10.0f : 5.2f);
        const float ch = std::clamp(pyH / static_cast<float>(rows) * 1.35f, 3.2f, detailed ? 13.0f : 6.2f);
        const float stepY = (pyH - ch) / static_cast<float>(std::max(1, rows - 1));
        for (int row = 0; row < rows; ++row) {
            const float rowW = static_cast<float>(row + 1) * cw + static_cast<float>(row) * (cw * 0.22f);
            const float rx0 = ix + (iw - rowW) * 0.5f;
            const float ry = iy + static_cast<float>(row) * stepY;
            for (int c = 0; c <= row; ++c) {
                drawMiniCard(rx0 + static_cast<float>(c) * (cw * 1.22f), ry, cw, ch, true, false);
            }
        }
        // Stock & foundation at bottom
        const float by = iy + ih - ch * 0.85f;
        drawMiniCard(ix, by, cw, ch * 0.85f, false, false);
        drawMiniCard(ix + cw + 2.0f, by, cw, ch * 0.85f, true, false);
        drawMiniCard(ix + iw - cw, by, cw, ch * 0.85f, false, true);
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (lay == "tripeaks") {
        // 3 peaks interlocking + bottom stock & foundation
        const float cw = std::clamp(iw / 9.2f, 2.4f, detailed ? 8.5f : 4.2f);
        const float ch = std::clamp(ih * 0.28f, 3.2f, detailed ? 11.0f : 5.6f);
        const float peakSpan = iw / 3.0f;
        const float topY = iy;
        const float midY = iy + ch * 0.52f;
        const float botY = iy + ch * 1.04f;
        for (int p = 0; p < 3; ++p) {
            const float pcx = ix + peakSpan * (static_cast<float>(p) + 0.5f);
            drawMiniCard(pcx - cw * 0.5f, topY, cw, ch, false, false);
            drawMiniCard(pcx - cw * 1.05f, midY, cw, ch, false, false);
            drawMiniCard(pcx + cw * 0.05f, midY, cw, ch, false, false);
        }
        const int baseCnt = detailed ? 9 : 7;
        const float baseGap = (iw - static_cast<float>(baseCnt) * cw) / static_cast<float>(std::max(1, baseCnt - 1));
        for (int i = 0; i < baseCnt; ++i) {
            drawMiniCard(ix + static_cast<float>(i) * (cw + baseGap), botY, cw, ch, true, false);
        }
        const float fy = iy + ih - ch;
        drawMiniCard(ix + iw * 0.34f - cw * 0.5f, fy, cw, ch, false, false);
        drawMiniCard(ix + iw * 0.60f - cw * 0.5f, fy, cw, ch, false, true);
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (def.id == "archway" || def.id == "relaxed_archway" || def.id == "lady_of_the_manor") {
        // Semi-circular overhead arch + 4 central cascades + flanking 2x2 foundation blocks
        const bool isLotm = (def.id == "lady_of_the_manor");
        const float rcx = ix + iw * 0.5f;
        const float rcy = iy + ih * 0.54f;
        const float rx = iw * 0.41f;
        const float ry = ih * 0.42f;
        const float cw = std::clamp(iw * 0.11f, 2.2f, detailed ? 6.8f : 3.8f);
        const float ch = std::clamp(ih * 0.18f, 2.8f, detailed ? 8.8f : 4.8f);
        constexpr float kPi = 3.14159265359f;
        const int archCount = detailed ? 9 : 7;
        for (int i = 0; i < archCount; ++i) {
            const float ang = -kPi + kPi * (static_cast<float>(i) / static_cast<float>(archCount - 1));
            const float px = rcx + std::cos(ang) * rx - cw * 0.5f;
            const float py = rcy + std::sin(ang) * ry - ch * 0.5f;
            drawMiniCard(px, py, cw, ch, true, false);
        }
        // 4 central tableau cascades inside the arch
        const float tGap = std::max(1.0f, cw * 0.25f);
        const float tabW = 4.0f * cw + 3.0f * tGap;
        const float tabX0 = rcx - tabW * 0.5f;
        const float tabY0 = iy + ih * 0.36f;
        const int layers = detailed ? 4 : 2;
        const float stepY = std::max(1.6f, (iy + ih - ch - tabY0) / static_cast<float>(std::max(1, layers - 1)));
        for (int c = 0; c < 4; ++c) {
            const float tx = tabX0 + static_cast<float>(c) * (cw + tGap);
            for (int k = 0; k < layers; ++k) {
                const bool faceUp = !isLotm || (k == layers - 1);
                drawMiniCard(tx, tabY0 + static_cast<float>(k) * stepY, cw, ch, faceUp, false);
            }
        }
        // Flanking foundation blocks at bottom-left and bottom-right
        const float fw = std::max(2.0f, cw * 0.88f);
        const float fh = std::max(2.4f, ch * 0.88f);
        const float fGap = std::max(0.8f, fw * 0.22f);
        const float fyBot = iy + ih - fh;
        const float fyTop = fyBot - fh - fGap;
        const float leftX = ix;
        const float rightX = ix + iw - (detailed ? (2.0f * fw + fGap) : fw);
        drawMiniCard(leftX, fyTop, fw, fh, false, true);
        drawMiniCard(leftX, fyBot, fw, fh, false, true);
        drawMiniCard(rightX, fyTop, fw, fh, false, true);
        drawMiniCard(rightX, fyBot, fw, fh, false, true);
        if (detailed) {
            drawMiniCard(leftX + fw + fGap, fyTop, fw, fh, false, true);
            drawMiniCard(leftX + fw + fGap, fyBot, fw, fh, false, true);
            drawMiniCard(rightX + fw + fGap, fyTop, fw, fh, false, true);
            drawMiniCard(rightX + fw + fGap, fyBot, fw, fh, false, true);
        }
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (lay == "radial_clock") {
        // Circular clock dial of 12 mini-cards + center card
        const float rcx = ix + iw * 0.5f;
        const float rcy = iy + ih * 0.5f;
        const float rx = iw * 0.40f;
        const float ry = ih * 0.39f;
        const float cw = std::clamp(iw * 0.13f, 2.4f, detailed ? 7.5f : 4.2f);
        const float ch = std::clamp(ih * 0.21f, 3.0f, detailed ? 9.5f : 5.2f);
        constexpr float kTwoPi = 6.28318530718f;
        const int spokeCount = detailed ? 12 : 8;
        for (int i = 0; i < spokeCount; ++i) {
            const float ang = kTwoPi * (static_cast<float>(i) / static_cast<float>(spokeCount)) - 1.5707963f;
            const float px = rcx + std::cos(ang) * rx - cw * 0.5f;
            const float py = rcy + std::sin(ang) * ry - ch * 0.5f;
            drawMiniCard(px, py, cw, ch, (i % 2 == 0), false);
        }
        drawMiniCard(rcx - cw * 0.55f, rcy - ch * 0.55f, cw * 1.1f, ch * 1.1f, false, true);
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (!def.ribbonRule.empty()) {
        // Serpentine horizontal ribbon of overlapping face-up mini-cards (Accordion, Betrothal, Push Pin)
        const int rows = detailed ? 4 : 3;
        const int cols = detailed ? 9 : 7;
        const float rowGap = std::max(1.2f, ih * 0.06f);
        const float ch = std::max(2.6f, (ih - rowGap * static_cast<float>(rows - 1)) / static_cast<float>(rows));
        const float cw = std::clamp(ch / 1.32f, 2.2f, detailed ? 8.0f : 4.2f);
        const float stepX = (cols > 1) ? std::min(cw * 1.08f, (iw - cw) / static_cast<float>(cols - 1)) : 0.0f;
        const float rowW = cw + stepX * static_cast<float>(cols - 1);
        const float rx0 = ix + (iw - rowW) * 0.5f;
        for (int rIdx = 0; rIdx < rows; ++rIdx) {
            const float ry = iy + static_cast<float>(rIdx) * (ch + rowGap);
            const int rowCols = (rIdx == rows - 1) ? std::max(3, cols - 2) : cols;
            for (int cIdx = 0; cIdx < rowCols; ++cIdx) {
                const bool highlight = (rIdx == 0 && cIdx == 0 && def.foundations > 0);
                drawMiniCard(rx0 + static_cast<float>(cIdx) * stepX, ry, cw, ch, true, highlight);
            }
        }
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (def.family == "Scoundrel" || def.category == "RPG") {
        // RPG / Scoundrel room board: Dungeon deck on left + 4 single-card Room slots + weapon/equip strip below
        const int roomCols = std::clamp(static_cast<int>(def.tableaus > 0 ? def.tableaus : 4), 3, 6);
        const int totalSlots = roomCols + (hasStock ? 1 : 0);
        const float gapX = std::max(1.5f, iw * 0.045f);
        const float cw = std::clamp((iw - gapX * static_cast<float>(totalSlots - 1)) / static_cast<float>(totalSlots),
                                    2.8f, detailed ? 11.0f : 5.6f);
        const float ch = std::clamp(cw * 1.38f, 3.8f, ih * 0.58f);
        const float rowW = static_cast<float>(totalSlots) * cw + static_cast<float>(totalSlots - 1) * gapX;
        float cursorX = ix + (iw - rowW) * 0.5f;
        const float roomY = iy + ih * 0.14f;
        if (hasStock) {
            drawMiniCard(cursorX, roomY, cw, ch, false, false);
            cursorX += cw + gapX;
        }
        for (int i = 0; i < roomCols; ++i) {
            drawMiniCard(cursorX + static_cast<float>(i) * (cw + gapX), roomY, cw, ch, true, false);
        }
        // Bottom weapon/discard bar representing equipped weapon + monster slay stack
        const float barY = std::min(iy + ih - ch * 0.55f, roomY + ch + std::max(2.0f, ih * 0.10f));
        const float barH = std::max(2.4f, (iy + ih) - barY);
        drawMiniCard(ix + iw * 0.18f, barY, cw * 1.15f, barH, false, true);
        r.drawRoundedRect(ix + iw * 0.44f, barY + barH * 0.25f, iw * 0.38f, std::max(1.6f, barH * 0.50f),
                          1.0f, accentR, accentG, accentB, alpha * 0.72f, 2);
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (lay == "scatter" || lay == "sandbox") {
        // Organic scattered cards across the tabletop (52 Sort, 52 Card Pickup, Heap Memory, Sandbox)
        uint32_t hsh = 2166136261u;
        for (unsigned char chId : def.id) {
            hsh ^= chId;
            hsh *= 16777619u;
        }
        const int count = detailed ? 14 : 9;
        const float cw = std::clamp(iw * 0.18f, 2.8f, detailed ? 9.0f : 5.0f);
        const float ch = std::clamp(cw * 1.35f, 3.6f, detailed ? 12.0f : 6.6f);
        for (int i = 0; i < count; ++i) {
            hsh = hsh * 1664525u + 1013904223u;
            const float rx = static_cast<float>((hsh >> 8) & 0xFFu) / 255.0f;
            hsh = hsh * 1664525u + 1013904223u;
            const float ry = static_cast<float>((hsh >> 8) & 0xFFu) / 255.0f;
            const float cx = ix + rx * std::max(1.0f, iw - cw);
            const float cy = iy + ry * std::max(1.0f, ih - ch);
            const bool faceUp = def.tableauAllFaceUp || ((i % 3) != 0);
            drawMiniCard(cx, cy, cw, ch, faceUp, false);
        }
        if (def.foundations > 0) {
            const int fCnt = std::min<int>(def.foundations, detailed ? 4 : 2);
            const float fw = cw * 0.85f;
            const float fh = ch * 0.85f;
            for (int i = 0; i < fCnt; ++i) {
                drawMiniCard(ix + iw - fw - static_cast<float>(i) * (fw + 1.2f), iy, fw, fh, false, true);
            }
        }
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (lay == "canfield") {
        // Left reserve + stock, top-right 4..8 foundations, bottom-right 4..6 cascades
        const int tabCols = std::clamp(static_cast<int>(def.tableaus > 0 ? def.tableaus : 4), 4, 6);
        const int fndCnt = std::clamp(static_cast<int>(def.foundations > 0 ? def.foundations : 4), 4, detailed ? 8 : 6);
        const float cw = std::clamp(iw / static_cast<float>(tabCols + 2.1f), 2.6f, detailed ? 9.5f : 5.2f);
        const float ch = std::clamp(ih * 0.30f, 3.6f, detailed ? 12.5f : 6.5f);
        // Left reserve (with subtle fanned stack) & stock
        drawMiniCard(ix, iy + ch * 0.28f, cw, ch, true, false);
        if (detailed) drawMiniCard(ix + 1.0f, iy + ch * 0.28f + 1.6f, cw, ch, true, false);
        drawMiniCard(ix, iy + ih - ch, cw, ch, false, false);
        // Right foundations + tableau cascades
        const float rightX = ix + cw + std::max(2.2f, iw * 0.08f);
        const float rightW = std::max(8.0f, (ix + iw) - rightX);
        const float fGap = std::max(1.0f, rightW * 0.03f);
        const float fw = std::min(cw, std::max(2.0f, (rightW - fGap * static_cast<float>(fndCnt - 1)) / static_cast<float>(fndCnt)));
        const float fh = std::min(ch * 0.88f, fw * 1.32f);
        const float fStep = (fndCnt > 1) ? (rightW - fw) / static_cast<float>(fndCnt - 1) : 0.0f;
        for (int i = 0; i < fndCnt; ++i) {
            const bool starter = (i == 0 && def.foundationStarterCard);
            drawMiniCard(rightX + static_cast<float>(i) * fStep, iy, fw, fh, starter, !starter);
        }
        const float tStep = (tabCols > 1) ? (rightW - cw) / static_cast<float>(tabCols - 1) : 0.0f;
        const float tabY0 = iy + fh + std::max(2.0f, ih * 0.09f);
        for (int i = 0; i < tabCols; ++i) {
            const float cx = rightX + static_cast<float>(i) * tStep;
            drawMiniCard(cx, tabY0, cw, ch, true, false);
            if (detailed) {
                drawMiniCard(cx, tabY0 + ch * 0.36f, cw, ch, true, false);
            }
        }
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (lay == "fan_grid") {
        // 3x2 or 4x3 mini fanned clusters + top foundations
        const int cols = detailed ? 4 : 3;
        const int rows = detailed ? 3 : 2;
        const float topH = (def.foundations > 0) ? ih * 0.25f : 0.0f;
        if (def.foundations > 0) {
            const int fCnt = std::min<int>(def.foundations, detailed ? 8 : 4);
            const float fGap = 1.4f;
            const float fw = std::clamp(std::min(iw / 6.0f, (iw - fGap * static_cast<float>(fCnt - 1)) / static_cast<float>(fCnt)),
                                        2.4f, detailed ? 8.0f : 4.5f);
            const float fh = std::max(3.0f, topH - 2.0f);
            const float fStart = ix + (iw - (static_cast<float>(fCnt) * fw + static_cast<float>(fCnt - 1) * fGap)) * 0.5f;
            for (int i = 0; i < fCnt; ++i) {
                drawMiniCard(fStart + static_cast<float>(i) * (fw + fGap), iy, fw, fh, false, true);
            }
        }
        const float gy = iy + topH + (topH > 0.0f ? 2.0f : 0.0f);
        const float gh = std::max(6.0f, ih - topH - 2.0f);
        const float cellW = iw / static_cast<float>(cols);
        const float cellH = gh / static_cast<float>(rows);
        const float cw = std::clamp(cellW * 0.50f, 2.4f, detailed ? 8.0f : 4.2f);
        const float ch = std::clamp(cellH * 0.78f, 3.0f, detailed ? 10.5f : 5.2f);
        for (int rIdx = 0; rIdx < rows; ++rIdx) {
            for (int cIdx = 0; cIdx < cols; ++cIdx) {
                const float fx = ix + static_cast<float>(cIdx) * cellW + 1.0f;
                const float fy = gy + static_cast<float>(rIdx) * cellH + (cellH - ch) * 0.5f;
                drawMiniCard(fx, fy, cw, ch, true, false);
                drawMiniCard(fx + cw * 0.38f, fy, cw, ch, true, false);
                if (detailed) drawMiniCard(fx + cw * 0.76f, fy, cw, ch, true, false);
            }
        }
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (def.tableaus <= 1 && def.foundations <= 1) {
        // Single-pile Stock / Waste / Foundation games (Hit or Miss, Frustration, Knockout, Royal Flush, etc.)
        const float cw = std::clamp(iw * 0.25f, 4.0f, detailed ? 13.0f : 7.0f);
        const float ch = std::clamp(cw * 1.38f, 5.2f, ih * 0.72f);
        const float cy = iy + (ih - ch) * 0.5f;
        const float gap = std::max(2.0f, iw * 0.07f);
        const int slots = (hasStock ? 1 : 0) + (def.tableaus > 0 ? 1 : 0) + (def.foundations > 0 ? 1 : 0);
        const int effSlots = std::max(2, slots);
        const float totalW = static_cast<float>(effSlots) * cw + static_cast<float>(effSlots - 1) * gap;
        float sx = ix + (iw - totalW) * 0.5f;
        if (hasStock) {
            drawMiniCard(sx, cy, cw, ch, false, false);
            sx += cw + gap;
        }
        if (def.tableaus > 0 || !hasStock) {
            drawMiniCard(sx, cy, cw, ch, true, false);
            sx += cw + gap;
        }
        if (def.foundations > 0) {
            drawMiniCard(sx, cy, cw, ch, false, true);
        }
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    if (lay == "grid") {
        // Data-accurate grid mirroring solitaire_board.cpp (respecting gridCols, tableaus, foundations, stock & freecells)
        const int tabCount = std::max<int>(1, static_cast<int>(def.tableaus));
        int cols = (def.gridCols > 0) ? static_cast<int>(def.gridCols) : static_cast<int>(std::ceil(std::sqrt(static_cast<float>(tabCount) * 1.35f)));
        cols = std::clamp(cols, 2, detailed ? 8 : 6);
        int rows = (tabCount + cols - 1) / cols;
        rows = std::clamp(rows, 1, detailed ? 4 : 3);

        const bool hasTopBar = (def.foundations > 0 || hasStock || def.freecells > 0);
        const float topH = hasTopBar ? std::clamp(ih * 0.25f, 3.8f, detailed ? 11.5f : 6.0f) : 0.0f;
        if (hasTopBar) {
            const int fCnt = std::min<int>(def.foundations, detailed ? 8 : 6);
            const int leftSlots = (hasStock ? 1 : 0) + std::min<int>(def.freecells, 3);
            const int totalTop = std::max(1, leftSlots + fCnt);
            const float tGap = std::max(1.0f, iw * 0.025f);
            const float fw = std::clamp((iw - tGap * static_cast<float>(totalTop - 1) - (leftSlots > 0 && fCnt > 0 ? 2.0f : 0.0f)) / static_cast<float>(totalTop),
                                        2.0f, detailed ? 8.0f : 4.5f);
            const float fh = std::clamp(topH - 1.0f, 2.8f, fw * 1.35f);
            float lx = ix;
            if (hasStock) {
                drawMiniCard(lx, iy, fw, fh, false, false);
                lx += fw + tGap;
            }
            const int fc = std::min<int>(def.freecells, 3);
            for (int i = 0; i < fc; ++i) {
                r.drawRoundedRectOutline(lx, iy, fw, fh, 1.1f, trimR, trimG, trimB, alpha * 0.72f, 0.85f, 2);
                lx += fw + tGap;
            }
            if (fCnt > 0) {
                const float fSpan = static_cast<float>(fCnt) * fw + static_cast<float>(fCnt - 1) * tGap;
                const float fx0 = (leftSlots == 0) ? (ix + (iw - fSpan) * 0.5f) : (ix + iw - fSpan);
                for (int i = 0; i < fCnt; ++i) {
                    const bool starter = (i == 0 && def.foundationStarterCard);
                    drawMiniCard(fx0 + static_cast<float>(i) * (fw + tGap), iy, fw, fh, starter, !starter);
                }
            }
        }
        const float gy = iy + (hasTopBar ? (topH + std::max(1.5f, ih * 0.05f)) : 0.0f);
        const float gh = std::max(5.0f, (iy + ih) - gy);
        const float gapX = std::max(1.0f, iw * (cols >= 6 ? 0.025f : 0.045f));
        const float gapY = std::max(1.0f, gh * 0.07f);
        const float cw = std::max(2.0f, (iw - gapX * static_cast<float>(cols - 1)) / static_cast<float>(cols));
        const float ch = std::clamp((gh - gapY * static_cast<float>(rows - 1)) / static_cast<float>(rows), 2.4f, cw * 1.45f);
        const float gridH = static_cast<float>(rows) * ch + static_cast<float>(rows - 1) * gapY;
        const float gridY0 = gy + (gh - gridH) * 0.5f;
        int drawn = 0;
        for (int rIdx = 0; rIdx < rows; ++rIdx) {
            for (int cIdx = 0; cIdx < cols; ++cIdx) {
                if (drawn >= tabCount && tabCount < cols * rows) break;
                const float cx = ix + static_cast<float>(cIdx) * (cw + gapX);
                const float cy = gridY0 + static_cast<float>(rIdx) * (ch + gapY);
                const bool faceUp = def.tableauAllFaceUp || ((rIdx + cIdx) % 3 != 0);
                drawMiniCard(cx, cy, cw, ch, faceUp, false);
                ++drawn;
            }
        }
        drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
        return;
    }

    // Default: "columns" / "freecell" (Klondike, FreeCell, Spider, Golf, Yukon, Forty Thieves, Flower Garden, Bisley, etc.)
    const bool hasBouquetReserve = (def.freecells >= 8);
    const int topFreecells = hasBouquetReserve ? 0 : std::min<int>(def.freecells, detailed ? 6 : 4);
    const bool hasTopBar = (hasStock || def.foundations > 0 || topFreecells > 0);
    const float topBarH = hasTopBar ? std::clamp(ih * 0.26f, 3.8f, detailed ? 12.5f : 6.2f) : 0.0f;
    const float bouquetH = hasBouquetReserve ? std::clamp(ih * 0.22f, 3.4f, detailed ? 9.5f : 5.0f) : 0.0f;

    if (hasTopBar) {
        const bool showWaste = hasStock && (def.stockDealMode == "waste_draw_1" || def.stockDealMode == "waste_draw_3");
        const int leftCount = (hasStock ? 1 : 0) + (showWaste ? 1 : 0) + topFreecells;
        const int fCnt = std::min<int>(def.foundations, detailed ? 8 : 6);
        const int totalTop = std::max(1, leftCount + fCnt);
        const float tGap = std::max(1.0f, iw * (totalTop >= 8 ? 0.02f : 0.035f));
        const float midGap = (leftCount > 0 && fCnt > 0) ? std::max(1.5f, iw * 0.04f) : 0.0f;
        const float topCardW = std::clamp((iw - midGap - tGap * static_cast<float>(std::max(0, totalTop - 1))) / static_cast<float>(totalTop),
                                          2.0f, detailed ? 9.5f : 4.8f);
        const float topCardH = std::min(topBarH, topCardW * 1.28f);
        float leftCursor = ix;
        if (hasStock) {
            drawMiniCard(leftCursor, iy, topCardW, topCardH, false, false);
            leftCursor += topCardW + tGap;
            if (showWaste) {
                drawMiniCard(leftCursor, iy, topCardW, topCardH, true, false);
                leftCursor += topCardW + tGap;
            }
        }
        for (int i = 0; i < topFreecells; ++i) {
            r.drawRoundedRectOutline(leftCursor, iy, topCardW, topCardH, 1.1f,
                                     trimR, trimG, trimB, alpha * 0.72f, 0.85f, 2);
            leftCursor += topCardW + tGap;
        }
        if (fCnt > 0) {
            float fx = ix + iw - topCardW;
            for (int i = 0; i < fCnt; ++i) {
                if (fx < leftCursor + 0.5f) break;
                const bool starter = (i == fCnt - 1 && def.foundationStarterCard);
                drawMiniCard(fx, iy, topCardW, topCardH, starter, !starter);
                fx -= (topCardW + tGap);
            }
        }
    }

    const float tabY = iy + (hasTopBar ? (topBarH + std::max(1.8f, ih * 0.07f)) : 0.0f);
    const float tabBot = iy + ih - (hasBouquetReserve ? (bouquetH + std::max(1.5f, ih * 0.05f)) : 0.0f);
    const float tabH = std::max(5.0f, tabBot - tabY);

    if (def.tableaus > 12) {
        // Multi-row tableau layout for 13..26+ tableau games (Bisley, Double Bisley, Cromwell, Palace, Lucky Thirteen)
        const int tabRows = (def.tableaus > 20) ? 3 : 2;
        const int tabCols = std::clamp((static_cast<int>(def.tableaus) + tabRows - 1) / tabRows, 5, detailed ? 9 : 7);
        const float gapX = std::max(1.0f, iw * 0.025f);
        const float gapY = std::max(1.2f, tabH * 0.08f);
        const float colW = std::max(2.0f, (iw - gapX * static_cast<float>(tabCols - 1)) / static_cast<float>(tabCols));
        const float rowH = std::max(2.6f, (tabH - gapY * static_cast<float>(tabRows - 1)) / static_cast<float>(tabRows));
        const float cardH = std::min(rowH, colW * 1.32f);
        for (int rIdx = 0; rIdx < tabRows; ++rIdx) {
            const float ry = tabY + static_cast<float>(rIdx) * (rowH + gapY);
            for (int cIdx = 0; cIdx < tabCols; ++cIdx) {
                const float cx = ix + static_cast<float>(cIdx) * (colW + gapX);
                drawMiniCard(cx, ry, colW, cardH, def.tableauAllFaceUp || (rIdx == tabRows - 1), false);
            }
        }
    } else {
        const int numCols = std::clamp(static_cast<int>(def.tableaus > 0 ? def.tableaus : 7), 2, detailed ? 10 : 8);
        const float gapX = std::max(1.0f, iw * (numCols >= 8 ? 0.025f : 0.045f));
        const float colW = std::max(2.2f, (iw - gapX * static_cast<float>(numCols - 1)) / static_cast<float>(numCols));
        const float miniH = std::clamp(colW * 1.25f, 3.0f, detailed ? 11.5f : 5.8f);

        // Inspect tableauDealCounts to reproduce iconic silhouettes (Klondike staircase vs even FreeCell/Spider)
        uint8_t maxDeal = 1;
        for (uint8_t c : def.tableauDealCounts) {
            if (c > maxDeal) maxDeal = c;
        }
        const bool hasCounts = !def.tableauDealCounts.empty();
        const int maxLayers = detailed ? 5 : 3;

        for (int c = 0; c < numCols; ++c) {
            const float cx = ix + static_cast<float>(c) * (colW + gapX);
            int dealCnt = 3;
            if (hasCounts) {
                const size_t srcIdx = static_cast<size_t>(
                    (static_cast<float>(c) / static_cast<float>(std::max(1, numCols - 1))) *
                    static_cast<float>(def.tableauDealCounts.size() - 1));
                dealCnt = static_cast<int>(def.tableauDealCounts[std::min(srcIdx, def.tableauDealCounts.size() - 1)]);
            }
            const int layers = std::clamp(
                static_cast<int>(std::round(static_cast<float>(std::max(1, dealCnt)) / static_cast<float>(maxDeal) * static_cast<float>(maxLayers))),
                1, maxLayers
            );
            const float stepY = (layers > 1)
                ? std::min(miniH * 0.55f, (tabH - miniH) / static_cast<float>(layers - 1))
                : 0.0f;
            for (int l = 0; l < layers; ++l) {
                const bool isTop = (l == layers - 1);
                const bool faceUp = isTop || def.tableauAllFaceUp;
                drawMiniCard(cx, tabY + static_cast<float>(l) * stepY, colW, miniH, faceUp, false);
            }
        }
    }

    if (hasBouquetReserve) {
        // Bottom fanned reserve bouquet (Flower Garden, Stonewall, Phoenix, Arizona)
        const int bCnt = std::min<int>(def.freecells, detailed ? 10 : 7);
        const float bw = std::clamp(iw / static_cast<float>(bCnt + 1), 2.2f, detailed ? 6.5f : 3.8f);
        const float stepX = (bCnt > 1) ? (iw - bw) / static_cast<float>(bCnt - 1) : 0.0f;
        const float by = iy + ih - bouquetH;
        const float rad = std::min(1.5f, bw * 0.25f);
        for (int i = 0; i < bCnt; ++i) {
            r.drawRoundedRect(ix + static_cast<float>(i) * stepX, by, bw, bouquetH, rad,
                              backR * 1.12f, backG * 0.95f, backB * 0.85f, alpha * 0.92f, 2);
        }
    }
    drawLayoutVariantMicroBadge(r, def, x, y, w, h, accentR, accentG, accentB, alpha);
}

namespace {

std::string buildDecksTooltip(const SolitaireGameDef& def) {
    if (def.deckCards > 0) {
        const std::string cnt = std::to_string(def.deckCards);
        return trf("rule.decks.custom", "Deck Size: {0} cards in play.", {cnt});
    }
    const unsigned decks = std::max<unsigned>(1u, static_cast<unsigned>(def.decks));
    if (decks == 1u) {
        return std::string(tr("rule.decks.one", "Decks: 1 standard deck (52 cards)."));
    }
    const std::string dStr = std::to_string(decks);
    const std::string cStr = std::to_string(decks * 52u);
    return trf("rule.decks.many", "Decks: {0} standard decks ({1} cards).", {dStr, cStr});
}

std::string buildTableauTooltip(const SolitaireGameDef& def) {
    if (def.tableauBuild == "alt_color") {
        return std::string(tr("rule.tab.alt_color", "Tableau Build: Build down in descending rank with alternating colors (Red on Black)."));
    }
    if (def.tableauBuild == "same_suit") {
        return std::string(tr("rule.tab.same_suit", "Tableau Build: Build down in descending rank of the same suit."));
    }
    if (def.tableauBuild == "same_color") {
        return std::string(tr("rule.tab.same_color", "Tableau Build: Build down in descending rank of the same color."));
    }
    if (def.tableauBuild == "any_suit") {
        return std::string(tr("rule.tab.any_suit", "Tableau Build: Build down in descending rank regardless of suit."));
    }
    if (def.tableauBuild == "up_or_down" || def.tableauBuild == "any_suit_up_or_down") {
        return def.wrapRanks
            ? std::string(tr("rule.tab.up_down_wrap", "Tableau Build: Build up or down by 1 rank regardless of suit (K wraps to A)."))
            : std::string(tr("rule.tab.up_down", "Tableau Build: Build up or down by 1 rank regardless of suit."));
    }
    if (def.tableauBuild == "same_suit_up_or_down") {
        return def.wrapRanks
            ? std::string(tr("rule.tab.same_suit_up_down_wrap", "Tableau Build: Build up or down by 1 rank in the same suit (K wraps to A)."))
            : std::string(tr("rule.tab.same_suit_up_down", "Tableau Build: Build up or down by 1 rank in the same suit."));
    }
    return std::string(tr("rule.tab.generic", "Tableau Build: Stack cards according to this game's tableau rules."));
}

std::string buildEmptyTableauTooltip(const SolitaireGameDef& def) {
    if (def.emptyTableau == "king") {
        return std::string(tr("rule.empty.king", "Empty Column: Only Kings (or a run led by a King) may fill an empty column."));
    }
    if (def.emptyTableau == "any") {
        return std::string(tr("rule.empty.any", "Empty Column: Any playable card or sequence may fill an empty column."));
    }
    if (def.emptyTableau == "auto") {
        return std::string(tr("rule.empty.auto", "Empty Column: Empty columns refill automatically from the reserve or waste."));
    }
    if (def.emptyTableau == "custom") {
        return std::string(tr("rule.empty.custom", "Empty Column: Special empty-column fill rule (see game rules)."));
    }
    return std::string(tr("rule.empty.none", "Empty Column: Empty tableau columns cannot be refilled."));
}

std::string buildStockTooltip(const SolitaireGameDef& def) {
    const bool hasStock = (!def.stockDealMode.empty() && def.stockDealMode != "none");
    if (!hasStock) {
        return std::string(tr("rule.stock.none", "Stock: No stock pile (all cards are dealt to the table)."));
    }
    std::string suffix;
    if (def.stockDealMode == "waste_draw_3") {
        suffix = " ";
        suffix += tr("rule.stock.draw3", "Draws 3 cards at a time.");
    } else if (def.stockDealMode == "deal_to_all_columns") {
        suffix = " ";
        suffix += tr("rule.stock.deal_cols", "Deals 1 card to each column.");
    } else if (def.stockDealMode == "deal_to_foundation") {
        suffix = " ";
        suffix += tr("rule.stock.flip_base", "Flips a new base card.");
    }

    if (def.maxRedeals < 0) {
        return std::string(tr("rule.redeals.unlimited", "Redeals: Unlimited passes through the stock.")) + suffix;
    }
    if (def.maxRedeals == 0) {
        return std::string(tr("rule.redeals.none", "Redeals: 1 pass through the stock (no redeals).")) + suffix;
    }
    if (def.maxRedeals == 1) {
        return std::string(tr("rule.redeals.one", "Redeals: 2 passes through the stock (1 redeal).")) + suffix;
    }
    const std::string passes = std::to_string(def.maxRedeals + 1);
    const std::string redeals = std::to_string(def.maxRedeals);
    return trf("rule.redeals.many", "Redeals: {0} passes through the stock ({1} redeals).", {passes, redeals}) + suffix;
}

std::string buildFoundationTooltip(const SolitaireGameDef& def) {
    if (def.wrapRanks) {
        return std::string(tr("rule.found.wrap", "Rank Wrapping (K<>A): Ranks wrap around between King and Ace."));
    }
    if (def.foundationMode == "completed_run") {
        return std::string(tr("rule.found.completed_run", "Foundations: Completed King-to-Ace same-suit runs clear automatically."));
    }
    if (def.foundationMode == "canfield_wrap") {
        return std::string(tr("rule.found.canfield_wrap", "Foundations: Build up by suit from the base rank, wrapping King to Ace."));
    }
    if (def.foundationMode == "rank_up") {
        return std::string(tr("rule.found.rank_up", "Foundations (A>K): Build up from Ace to King regardless of suit."));
    }
    return std::string(tr("rule.found.suit_up", "Foundations (A>K): Build up by suit from Ace to King."));
}

} // namespace

float computeGameRuleStripHits(
    const SolitaireGameDef& def,
    float x, float y, float maxW,
    std::vector<RuleBadgeHit>& outHits,
    bool includeDecks,
    uint32_t badgeMask
) {
    outHits.clear();
    if (maxW < 80.0f || badgeMask == RuleBadge_None) return 0.0f;

    const float pillH = 22.0f;
    const float gap = 5.0f;
    const float fontSz = 9.0f;
    float curX = x;
    float curY = y;

    auto addPill = [&](float pillW, std::string tip) {
        if (curX + pillW > x + maxW && curX > x) {
            curX = x;
            curY += pillH + 4.0f;
        }
        outHits.push_back({curX, curY, pillW, pillH, std::move(tip)});
        curX += pillW + gap;
    };

    // 1. Decks pill
    if (includeDecks && (badgeMask & RuleBadge_Decks) != 0u) {
        char buf[16];
        if (def.deckCards > 0) {
            std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(def.deckCards));
        } else {
            std::snprintf(buf, sizeof(buf), "%ux", static_cast<unsigned>(std::max<uint8_t>(1, def.decks)));
        }
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSz, buf);
        addPill(22.0f + tw + 6.0f, buildDecksTooltip(def));
    }

    // 2. Tableau build rule
    if ((badgeMask & RuleBadge_TableauBuild) != 0u && !def.tableauBuild.empty() && def.tableauBuild != "none") {
        addPill(36.0f, buildTableauTooltip(def));
    }

    // 3. Empty tableau column rule
    if ((badgeMask & RuleBadge_EmptyTableau) != 0u && !def.emptyTableau.empty()) {
        addPill(24.0f, buildEmptyTableauTooltip(def));
    }

    // 4. Stock / Redeals pill
    if ((badgeMask & RuleBadge_Stock) != 0u) {
        const bool hasStock = (!def.stockDealMode.empty() && def.stockDealMode != "none");
        if (!hasStock) {
            addPill(24.0f, buildStockTooltip(def));
        } else {
            char rbuf[16];
            if (def.maxRedeals < 0) {
                std::snprintf(rbuf, sizeof(rbuf), "INF");
            } else if (def.maxRedeals == 0) {
                std::snprintf(rbuf, sizeof(rbuf), "1");
            } else {
                std::snprintf(rbuf, sizeof(rbuf), "%d", def.maxRedeals + 1);
            }
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSz, rbuf);
            addPill(21.0f + tw + 6.0f, buildStockTooltip(def));
        }
    }

    // 5. Foundation / Wrap pill
    if ((badgeMask & RuleBadge_Foundation) != 0u && (def.foundations > 0 || def.wrapRanks)) {
        const char* fTxt = def.wrapRanks ? "K<>A" : "A>K";
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSz, fTxt);
        addPill(tw + 12.0f, buildFoundationTooltip(def));
    }

    return outHits.empty() ? 0.0f : ((curY - y) + pillH);
}

float drawGameRuleStrip(
    eatsbits::ui::BatchRenderer2D& r,
    const SolitaireGameDef& def,
    float x, float y, float maxW,
    float accentR, float accentG, float accentB,
    float trimR, float trimG, float trimB,
    float alpha,
    std::vector<RuleBadgeHit>* outHits,
    bool includeDecks,
    uint32_t badgeMask
) {
    if (outHits) outHits->clear();
    if (maxW < 80.0f || alpha <= 0.0f || badgeMask == RuleBadge_None) return 0.0f;

    const float pillH = 22.0f;
    const float gap = 5.0f;
    const float fontSz = 9.0f;
    float curX = x;
    float curY = y;
    int drawnCount = 0;

    auto nextPill = [&](float pillW, std::string tip) -> bool {
        if (curX + pillW > x + maxW && curX > x) {
            curX = x;
            curY += pillH + 4.0f;
        }
        r.drawRoundedRect(curX, curY, pillW, pillH, 4.0f, 0.09f, 0.085f, 0.075f, alpha * 0.92f, 3);
        r.drawRoundedRectOutline(curX, curY, pillW, pillH, 4.0f, trimR, trimG, trimB, alpha * 0.45f, 0.9f, 3);
        if (outHits) {
            outHits->push_back({curX, curY, pillW, pillH, std::move(tip)});
        }
        ++drawnCount;
        return true;
    };

    // 1. Decks pill: [mini-deck-icon 1x / 2x]
    if (includeDecks && (badgeMask & RuleBadge_Decks) != 0u) {
        char buf[16];
        if (def.deckCards > 0) {
            std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(def.deckCards));
        } else {
            std::snprintf(buf, sizeof(buf), "%ux", static_cast<unsigned>(std::max<uint8_t>(1, def.decks)));
        }
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSz, buf);
        const float pw = 22.0f + tw + 6.0f;
        nextPill(pw, buildDecksTooltip(def));
        drawHudMicroIcon(r, HudMicroIcon::Decks, curX + 11.0f, curY + pillH * 0.5f, 5.2f,
                         accentR, accentG, accentB, alpha);
        eatsbits::ui::glyph::drawVectorText(r, buf, curX + 20.0f, curY + (pillH - fontSz) * 0.5f, fontSz,
                                            0.94f, 0.91f, 0.84f, alpha);
        curX += pw + gap;
    }

    // 2. Tableau build rule pictogram: [↓ ♦♠] (alt_color), [↓ ♠♠] (same_suit), [↓ ★] (any_suit)
    if ((badgeMask & RuleBadge_TableauBuild) != 0u && !def.tableauBuild.empty() && def.tableauBuild != "none") {
        const float pw = 36.0f;
        nextPill(pw, buildTableauTooltip(def));
        // Downward build arrow on left
        const float ax = curX + 8.5f;
        const float ay = curY + pillH * 0.5f;
        r.drawLine(ax, ay - 4.5f, ax, ay + 4.5f, accentR, accentG, accentB, alpha, 1.3f);
        r.drawLine(ax - 3.0f, ay + 1.5f, ax, ay + 4.8f, accentR, accentG, accentB, alpha, 1.3f);
        r.drawLine(ax + 3.0f, ay + 1.5f, ax, ay + 4.8f, accentR, accentG, accentB, alpha, 1.3f);

        if (def.tableauBuild == "alt_color") {
            // Red diamond + dark/silver diamond
            const float d1x = curX + 19.0f, d2x = curX + 28.0f;
            r.drawTriangle(d1x, ay - 4.2f, d1x + 3.6f, ay, d1x - 3.6f, ay, 0.92f, 0.28f, 0.28f, alpha);
            r.drawTriangle(d1x, ay + 4.2f, d1x + 3.6f, ay, d1x - 3.6f, ay, 0.92f, 0.28f, 0.28f, alpha);
            r.drawTriangle(d2x, ay - 4.2f, d2x + 3.6f, ay, d2x - 3.6f, ay, 0.80f, 0.84f, 0.90f, alpha);
            r.drawTriangle(d2x, ay + 4.2f, d2x + 3.6f, ay, d2x - 3.6f, ay, 0.80f, 0.84f, 0.90f, alpha);
        } else if (def.tableauBuild == "same_suit") {
            const float d1x = curX + 19.0f, d2x = curX + 28.0f;
            r.drawTriangle(d1x, ay - 4.2f, d1x + 3.5f, ay, d1x - 3.5f, ay, accentR, accentG, accentB, alpha);
            r.drawTriangle(d1x, ay + 4.2f, d1x + 3.5f, ay, d1x - 3.5f, ay, accentR, accentG, accentB, alpha);
            r.drawTriangle(d2x, ay - 4.2f, d2x + 3.5f, ay, d2x - 3.5f, ay, accentR, accentG, accentB, alpha);
            r.drawTriangle(d2x, ay + 4.2f, d2x + 3.5f, ay, d2x - 3.5f, ay, accentR, accentG, accentB, alpha);
        } else {
            drawStar(r, curX + 23.5f, ay, 4.8f, accentR, accentG, accentB, alpha,
                     0.98f, 0.94f, 0.82f, alpha * 0.7f, 0.8f);
        }
        curX += pw + gap;
    }

    // 3. Empty tableau column rule: hollow card frame with K / ★ / ×
    if ((badgeMask & RuleBadge_EmptyTableau) != 0u && !def.emptyTableau.empty()) {
        const float pw = 24.0f;
        nextPill(pw, buildEmptyTableauTooltip(def));
        const float cx = curX + pw * 0.5f;
        const float cy = curY + pillH * 0.5f;
        r.drawRoundedRectOutline(cx - 5.5f, cy - 7.0f, 11.0f, 14.0f, 1.8f, trimR, trimG, trimB, alpha * 0.75f, 1.0f, 2);
        if (def.emptyTableau == "king") {
            const float kw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, "K");
            eatsbits::ui::glyph::drawVectorText(r, "K", cx - kw * 0.5f, cy - 4.2f, 8.5f, accentR, accentG, accentB, alpha);
        } else if (def.emptyTableau == "any") {
            drawStar(r, cx, cy, 3.6f, 0.55f, 0.90f, 0.62f, alpha, 0.9f, 1.0f, 0.9f, alpha * 0.4f, 0.6f);
        } else if (def.emptyTableau == "auto") {
            const float aw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, "A");
            eatsbits::ui::glyph::drawVectorText(r, "A", cx - aw * 0.5f, cy - 4.2f, 8.5f, 0.55f, 0.90f, 0.62f, alpha);
        } else if (def.emptyTableau == "custom") {
            const float qw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, "?");
            eatsbits::ui::glyph::drawVectorText(r, "?", cx - qw * 0.5f, cy - 4.2f, 8.5f, accentR, accentG, accentB, alpha);
        } else {
            drawHudMicroIcon(r, HudMicroIcon::Cross, cx, cy, 3.6f, 0.88f, 0.36f, 0.32f, alpha * 0.92f);
        }
        curX += pw + gap;
    }

    // 4. Stock / Redeals pill: [↺ ∞] / [↺ N] / [⊘]
    if ((badgeMask & RuleBadge_Stock) != 0u) {
        const bool hasStock = (!def.stockDealMode.empty() && def.stockDealMode != "none");
        if (!hasStock) {
            const float pw = 24.0f;
            nextPill(pw, buildStockTooltip(def));
            const float cx = curX + pw * 0.5f;
            const float cy = curY + pillH * 0.5f;
            r.drawCircleOutline(cx, cy, 5.2f, 0.78f, 0.42f, 0.38f, alpha * 0.85f, 1.2f, 16);
            r.drawLine(cx - 3.6f, cy + 3.6f, cx + 3.6f, cy - 3.6f, 0.78f, 0.42f, 0.38f, alpha * 0.85f, 1.2f);
            curX += pw + gap;
        } else {
            char rbuf[16];
            if (def.maxRedeals < 0) {
                std::snprintf(rbuf, sizeof(rbuf), "INF");
            } else if (def.maxRedeals == 0) {
                std::snprintf(rbuf, sizeof(rbuf), "1");
            } else {
                std::snprintf(rbuf, sizeof(rbuf), "%d", def.maxRedeals + 1);
            }
            const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSz, rbuf);
            const float pw = 21.0f + tw + 6.0f;
            nextPill(pw, buildStockTooltip(def));
            const float rcx = curX + 10.5f;
            const float rcy = curY + pillH * 0.5f;
            r.drawArc(rcx, rcy, 4.5f, 0.4f, 5.4f, accentR, accentG, accentB, alpha, 1.3f, 16);
            r.drawLine(rcx + 3.2f, rcy - 4.2f, rcx + 4.8f, rcy - 1.5f, accentR, accentG, accentB, alpha, 1.3f);
            eatsbits::ui::glyph::drawVectorText(r, rbuf, curX + 19.5f, curY + (pillH - fontSz) * 0.5f, fontSz,
                                                0.94f, 0.91f, 0.84f, alpha);
            curX += pw + gap;
        }
    }

    // 5. Foundation / Wrap pill: [A>K] or [K<>A]
    if ((badgeMask & RuleBadge_Foundation) != 0u && (def.foundations > 0 || def.wrapRanks)) {
        const char* fTxt = def.wrapRanks ? "K<>A" : "A>K";
        const float tw = eatsbits::ui::glyph::getVectorTextWidth(fontSz, fTxt);
        const float pw = tw + 12.0f;
        nextPill(pw, buildFoundationTooltip(def));
        eatsbits::ui::glyph::drawVectorText(r, fTxt, curX + 6.0f, curY + (pillH - fontSz) * 0.5f, fontSz,
                                            accentR, accentG, accentB, alpha);
        curX += pw + gap;
    }

    return (drawnCount > 0) ? ((curY - y) + pillH) : 0.0f;
}

void drawSettingsTabIcon(
    eatsbits::ui::BatchRenderer2D& r,
    int tabIndex,
    float cx, float cy, float radius,
    float colR, float colG, float colB,
    float alpha
) {
    if (radius <= 1.5f || alpha <= 0.0f) return;
    const float s = radius;
    const float sw = std::clamp(s * 0.22f, 1.1f, 1.8f);

    switch (tabIndex) {
        case 0: {
            // GAME: 3-column miniature solitaire cascade silhouette
            const float cw = s * 0.46f;
            const float ch = s * 0.62f;
            const float gap = s * 0.14f;
            const float x0 = cx - (cw * 1.5f + gap);
            const float yTop = cy - s * 0.64f;
            r.drawRoundedRect(x0, yTop, cw, ch, 1.1f, colR, colG, colB, alpha * 0.92f, 2);
            r.drawRoundedRect(x0 + cw + gap, yTop, cw, ch, 1.1f, colR * 0.72f, colG * 0.72f, colB * 0.72f, alpha * 0.85f, 2);
            r.drawRoundedRect(x0 + cw + gap, yTop + s * 0.34f, cw, ch, 1.1f, colR, colG, colB, alpha, 2);
            r.drawRoundedRect(x0 + (cw + gap) * 2.0f, yTop, cw, ch, 1.1f, colR * 0.65f, colG * 0.65f, colB * 0.65f, alpha * 0.78f, 2);
            r.drawRoundedRect(x0 + (cw + gap) * 2.0f, yTop + s * 0.34f, cw, ch, 1.1f, colR * 0.82f, colG * 0.82f, colB * 0.82f, alpha * 0.90f, 2);
            r.drawRoundedRect(x0 + (cw + gap) * 2.0f, yTop + s * 0.68f, cw, ch, 1.1f, colR, colG, colB, alpha, 2);
            break;
        }
        case 1: {
            // DECK: Overlapping playing cards with diamond pip on front card
            const float cw = s * 0.92f;
            const float ch = s * 1.24f;
            r.drawRoundedRectOutline(cx - s * 0.78f, cy - s * 0.72f, cw, ch, 1.5f, colR, colG, colB, alpha * 0.68f, sw, 2);
            const float fx = cx - s * 0.16f;
            const float fy = cy - s * 0.50f;
            r.drawRoundedRect(fx, fy, cw, ch, 1.5f, colR * 0.20f, colG * 0.18f, colB * 0.16f, alpha * 0.92f, 2);
            r.drawRoundedRectOutline(fx, fy, cw, ch, 1.5f, colR, colG, colB, alpha, sw, 2);
            const float dx = fx + cw * 0.5f;
            const float dy = fy + ch * 0.5f;
            const float ds = s * 0.26f;
            r.drawTriangle(dx, dy - ds, dx + ds * 0.8f, dy, dx - ds * 0.8f, dy, colR, colG, colB, alpha);
            r.drawTriangle(dx, dy + ds, dx + ds * 0.8f, dy, dx - ds * 0.8f, dy, colR, colG, colB, alpha);
            break;
        }
        case 2: {
            // SCENE: Framed tabletop landscape with lamp/sun orb and horizon mountains
            r.drawRoundedRectOutline(cx - s * 0.86f, cy - s * 0.68f, s * 1.72f, s * 1.36f, 2.0f, colR, colG, colB, alpha * 0.92f, sw, 2);
            r.drawCircle(cx + s * 0.36f, cy - s * 0.24f, s * 0.20f, colR, colG, colB, alpha, 12);
            r.drawTriangle(cx - s * 0.72f, cy + s * 0.52f, cx - s * 0.18f, cy - s * 0.12f, cx + s * 0.34f, cy + s * 0.52f, colR, colG, colB, alpha * 0.88f);
            r.drawTriangle(cx + s * 0.02f, cy + s * 0.52f, cx + s * 0.42f, cy + s * 0.08f, cx + s * 0.74f, cy + s * 0.52f, colR, colG, colB, alpha * 0.68f);
            break;
        }
        case 3: {
            // DISPLAY: Monitor bezel + stand
            r.drawRoundedRectOutline(cx - s * 0.86f, cy - s * 0.72f, s * 1.72f, s * 1.12f, 1.8f, colR, colG, colB, alpha, sw, 2);
            r.drawLine(cx, cy + s * 0.40f, cx, cy + s * 0.72f, colR, colG, colB, alpha, sw * 1.15f);
            r.drawLine(cx - s * 0.44f, cy + s * 0.72f, cx + s * 0.44f, cy + s * 0.72f, colR, colG, colB, alpha, sw * 1.15f);
            break;
        }
        case 4:
        default: {
            // AUDIO: Clean centered speaker silhouette
            r.drawRoundedRect(cx - s * 0.62f, cy - s * 0.28f, s * 0.44f, s * 0.56f, 1.0f, colR, colG, colB, alpha, 2);
            r.drawTriangle(cx - s * 0.22f, cy - s * 0.28f, cx + s * 0.42f, cy - s * 0.72f, cx + s * 0.42f, cy + s * 0.72f, colR, colG, colB, alpha);
            r.drawTriangle(cx - s * 0.22f, cy - s * 0.28f, cx - s * 0.22f, cy + s * 0.28f, cx + s * 0.42f, cy + s * 0.72f, colR, colG, colB, alpha);
            break;
        }
    }
}

} // namespace vector_icon

const char* VectorIconRenderer::getStockIconXml(VectorIconId iconId) noexcept {
    switch (iconId) {
        case VectorIconId::NewDeal:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <rect x="3" y="5" width="11" height="15" rx="2" />
                <path d="M7 3h9a2 2 0 0 1 2 2v13" />
                <path d="M19 7l1.5-1.5M19 2l1.5 1.5M21.5 5.5l1.5 1.5M23 3l-1.5 1.5" stroke-width="1.2" />
                <path d="M8.5 11l.01 0M8.5 14l.01 0" stroke-width="2.5" />
            </svg>)";

        case VectorIconId::Restart:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                <path d="M3 12a9 9 0 1 0 2.64-6.36L3 8" />
                <path d="M3 3v5h5" />
            </svg>)";

        case VectorIconId::Variant:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <rect x="2" y="7" width="9" height="13" rx="1.5" />
                <rect x="7" y="5" width="9" height="13" rx="1.5" />
                <rect x="12" y="3" width="9" height="13" rx="1.5" />
            </svg>)";

        case VectorIconId::Theme:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <path d="M12 2C6.48 2 2 6.48 2 12c0 2.8 1.15 5.33 3 7.14V20a2 2 0 0 0 2 2h2a2 2 0 0 0 2-2v-1.5c0-.83.67-1.5 1.5-1.5h1.5a5 5 0 0 0 5-5c0-5.52-3.13-10-7-10z" />
                <circle cx="7.5" cy="10.5" r="1.5" fill="white" />
                <circle cx="11.5" cy="7.5" r="1.5" fill="white" />
                <circle cx="16.5" cy="10.5" r="1.5" fill="white" />
            </svg>)";

        case VectorIconId::Deck:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <rect x="4" y="2" width="16" height="20" rx="2.5" />
                <path d="M12 6c-2 2.5-4 4-4 6 0 1.66 1.34 3 3 3 .7 0 1.34-.24 1.85-.64l-.85 2.64h2l-.85-2.64c.51.4 1.15.64 1.85.64 1.66 0 3-1.34 3-3 0-2-2-3.5-4-6z" fill="white" />
            </svg>)";

        case VectorIconId::CardStock:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z" />
                <polyline points="14 2 14 8 20 8" />
                <line x1="8" y1="13" x2="16" y2="13" />
                <line x1="8" y1="17" x2="14" y2="17" />
            </svg>)";

        case VectorIconId::CardCorners:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                <rect x="3" y="3" width="18" height="18" rx="5" />
                <path d="M8 3A5 5 0 0 0 3 8" stroke-width="3" stroke="#f6c050" />
                <circle cx="8" cy="8" r="1.5" fill="white" />
            </svg>)";

        case VectorIconId::CardWear:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <circle cx="12" cy="12" r="9" />
                <path d="M12 7l1.5 3.5 3.5.5-2.5 2.5.5 3.5-3-1.5-3 1.5.5-3.5-2.5-2.5 3.5-.5z" fill="white" />
            </svg>)";

        case VectorIconId::Undo:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                <path d="M9 14L4 9l5-5" />
                <path d="M4 9h10.5a5.5 5.5 0 0 1 5.5 5.5v1a5.5 5.5 0 0 1-5.5 5.5H11" />
            </svg>)";

        case VectorIconId::Redo:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                <path d="M15 14l5-5-5-5" />
                <path d="M20 9H9.5A5.5 5.5 0 0 0 4 14.5v1A5.5 5.5 0 0 0 9.5 21H13" />
            </svg>)";

        case VectorIconId::Hint:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <path d="M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z" />
                <circle cx="12" cy="12" r="3.5" fill="white" />
                <path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41" stroke-width="1.5" />
            </svg>)";

        case VectorIconId::AutoFinish:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2" fill="white" />
            </svg>)";

        case VectorIconId::MenuAnchor:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <rect x="3" y="3" width="18" height="18" rx="2" />
                <circle cx="7" cy="17" r="2.5" fill="white" />
                <path d="M12 3v18M3 12h18" stroke-dasharray="2 2" stroke-width="1.2" />
            </svg>)";

        case VectorIconId::Settings:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <circle cx="12" cy="12" r="3" />
                <path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1 0 2.83 2 2 0 0 1-2.83 0l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-2 2 2 2 0 0 1-2-2v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83 0 2 2 0 0 1 0-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1-2-2 2 2 0 0 1 2-2h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 0-2.83 2 2 0 0 1 2.83 0l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 2-2 2 2 0 0 1 2 2v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 0 2 2 0 0 1 0 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 2 2 2 2 0 0 1-2 2h-.09a1.65 1.65 0 0 0-1.51 1z" />
            </svg>)";

        case VectorIconId::Dice:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <rect x="3" y="3" width="18" height="18" rx="3.5" />
                <circle cx="8" cy="8" r="1.5" fill="white" />
                <circle cx="16" cy="8" r="1.5" fill="white" />
                <circle cx="12" cy="12" r="1.5" fill="white" />
                <circle cx="8" cy="16" r="1.5" fill="white" />
                <circle cx="16" cy="16" r="1.5" fill="white" />
            </svg>)";

        case VectorIconId::VolumeHigh:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5" fill="white" />
                <path d="M15.54 8.46a5 5 0 0 1 0 7.07" />
                <path d="M19.07 4.93a10 10 0 0 1 0 14.14" />
            </svg>)";

        case VectorIconId::VolumeMute:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5" fill="white" />
                <line x1="23" y1="9" x2="17" y2="15" />
                <line x1="17" y1="9" x2="23" y2="15" />
            </svg>)";

        case VectorIconId::Close:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round">
                <line x1="18" y1="6" x2="6" y2="18" />
                <line x1="6" y1="6" x2="18" y2="18" />
            </svg>)";

        case VectorIconId::Check:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
                <polyline points="20 6 9 17 4 12" />
            </svg>)";

        case VectorIconId::Copy:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <rect x="9" y="9" width="13" height="13" rx="2" />
                <path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1" />
            </svg>)";

        case VectorIconId::ChevronLeft:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round">
                <polyline points="15 18 9 12 15 6" />
            </svg>)";

        case VectorIconId::ChevronRight:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round">
                <polyline points="9 18 15 12 9 6" />
            </svg>)";

        case VectorIconId::Star:
            return R"(<svg viewBox="0 0 24 24" fill="white" stroke="white" stroke-width="1.2" stroke-linecap="round" stroke-linejoin="round">
                <polygon points="12 2 15.09 8.26 22 9.27 17 14.14 18.18 21.02 12 17.77 5.82 21.02 7 14.14 2 9.27 8.91 8.26 12 2" />
            </svg>)";

        case VectorIconId::StarOutline:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2.0" stroke-linecap="round" stroke-linejoin="round">
                <polygon points="12 2 15.09 8.26 22 9.27 17 14.14 18.18 21.02 12 17.77 5.82 21.02 7 14.14 2 9.27 8.91 8.26 12 2" />
            </svg>)";

        case VectorIconId::Play:
            return R"(<svg viewBox="0 0 24 24" fill="white">
                <polygon points="6 4 20 12 6 20 6 4" />
            </svg>)";

        case VectorIconId::Pause:
            return R"(<svg viewBox="0 0 24 24" fill="white">
                <rect x="6" y="4" width="4" height="16" rx="1" />
                <rect x="14" y="4" width="4" height="16" rx="1" />
            </svg>)";

        case VectorIconId::FastForward:
            return R"(<svg viewBox="0 0 24 24" fill="white">
                <polygon points="4 5 13 12 4 19 4 5" />
                <polygon points="12 5 21 12 12 19 12 5" />
            </svg>)";

        case VectorIconId::StepForward:
            return R"(<svg viewBox="0 0 24 24" fill="white">
                <polygon points="5 4 15 12 5 20 5 4" />
                <rect x="16" y="4" width="3" height="16" rx="1" />
            </svg>)";

        case VectorIconId::StepBackward:
            return R"(<svg viewBox="0 0 24 24" fill="white">
                <polygon points="19 20 9 12 19 4 19 20" />
                <rect x="5" y="4" width="3" height="16" rx="1" />
            </svg>)";

        case VectorIconId::AutoPlay:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                <circle cx="12" cy="12" r="10" />
                <polygon points="10 8 16 12 10 16 10 8" fill="white" stroke="none" />
            </svg>)";

        case VectorIconId::Lightbulb:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <path d="M9 18h6" />
                <path d="M10 21h4" />
                <path d="M12 2a6 6 0 0 0-6 6c0 2.2 1.2 4.1 3 5.2V15a1 1 0 0 0 1 1h4a1 1 0 0 0 1-1v-1.8c1.8-1.1 3-3 3-5.2a6 6 0 0 0-6-6z" />
                <line x1="12" y1="9" x2="12" y2="12" />
                <path d="M12 6a2 2 0 0 1 2 2" stroke-width="1.2" />
            </svg>)";

        case VectorIconId::Paste:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">
                <path d="M16 4h2a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2h2" />
                <rect x="8" y="2" width="8" height="4" rx="1" ry="1" />
            </svg>)";

        case VectorIconId::Seed:
            return R"(<svg viewBox="0 0 24 24" fill="none" stroke="white" stroke-width="1.8" stroke-linejoin="round">
                <polygon points="12,2 20,7 20,17 12,22 4,17 4,7" />
                <polygon points="12,7 16,12 12,17 8,12" fill="white" />
            </svg>)";

        default:
            return "";
    }
}

VectorIconRenderer& VectorIconRenderer::instance() {
    static VectorIconRenderer sInstance;
    return sInstance;
}

VectorIconRenderer::VectorIconRenderer() = default;

VectorIconRenderer::~VectorIconRenderer() = default;

const VectorIconRenderer::CachedIconTexture* VectorIconRenderer::getOrRasterize(VectorIconId id, int targetW, int targetH) {
    if (id == VectorIconId::None || targetW <= 0 || targetH <= 0) return nullptr;

    uint64_t key = (static_cast<uint64_t>(id) << 32) | (static_cast<uint64_t>(targetW & 0xFFFF) << 16) | static_cast<uint64_t>(targetH & 0xFFFF);
    auto it = stockCache_.find(key);
    if (it != stockCache_.end()) {
        return &it->second;
    }

    const char* xml = getStockIconXml(id);
    if (!xml || !*xml) return nullptr;

    VectorImage img;
    if (!VectorImage::parseInlineVector(xml, img)) return nullptr;

    std::vector<uint8_t> tmpRgba(static_cast<size_t>(targetW * targetH * 4), 0);
    VectorRasterizer::rasterizeToRgba(img, tmpRgba.data(), targetW, targetH,
                                      0.0f, 0.0f, static_cast<float>(targetW), static_cast<float>(targetH), false);

    CachedIconTexture cached;
    cached.width = targetW;
    cached.height = targetH;
    cached.alphaMask.resize(static_cast<size_t>(targetW * targetH));
    for (size_t i = 0; i < cached.alphaMask.size(); ++i) {
        cached.alphaMask[i] = tmpRgba[i * 4 + 3];
    }

    auto inserted = stockCache_.emplace(key, std::move(cached));
    return &inserted.first->second;
}

const VectorIconRenderer::CachedIconTexture* VectorIconRenderer::getOrRasterizeXml(const std::string& xml, int targetW, int targetH) {
    if (xml.empty() || targetW <= 0 || targetH <= 0) return nullptr;

    // Zero-allocation 64-bit FNV-1a hash key combining XML content and target dimensions
    uint64_t key = 14695981039346656037ull;
    for (unsigned char c : xml) {
        key ^= static_cast<uint64_t>(c);
        key *= 1099511628211ull;
    }
    key ^= (static_cast<uint64_t>(static_cast<uint32_t>(targetW)) << 32) |
           static_cast<uint64_t>(static_cast<uint32_t>(targetH));
    key *= 1099511628211ull;

    auto it = xmlCache_.find(key);
    if (it != xmlCache_.end()) {
        return &it->second;
    }

    VectorImage img;
    if (const VectorImage* cachedVec = VectorImage::parseCached(xml)) {
        img = *cachedVec;
    } else if (!VectorImage::parseInlineVector(xml, img)) {
        return nullptr;
    }

    std::vector<uint8_t> tmpRgba(static_cast<size_t>(targetW * targetH * 4), 0);
    VectorRasterizer::rasterizeToRgba(img, tmpRgba.data(), targetW, targetH,
                                      0.0f, 0.0f, static_cast<float>(targetW), static_cast<float>(targetH), false);

    CachedIconTexture cached;
    cached.width = targetW;
    cached.height = targetH;
    cached.alphaMask.resize(static_cast<size_t>(targetW * targetH));
    for (size_t i = 0; i < cached.alphaMask.size(); ++i) {
        cached.alphaMask[i] = tmpRgba[i * 4 + 3];
    }

    auto inserted = xmlCache_.emplace(std::move(key), std::move(cached));
    return &inserted.first->second;
}

void VectorIconRenderer::renderIcon(
    eatsbits::ui::BatchRenderer2D& r,
    VectorIconId iconId,
    float x,
    float y,
    float w,
    float h,
    float red,
    float green,
    float blue,
    float alpha
) {
    if (iconId == VectorIconId::None || w <= 0.0f || h <= 0.0f || alpha <= 0.0f) return;

    // Fast-path hardware-accelerated procedural 2D vector primitives
    if (iconId == VectorIconId::Star) {
        float cx = x + w * 0.5f;
        float cy = y + h * 0.5f;
        float rad = std::min(w, h) * 0.48f;
        vector_icon::drawStar(r, cx, cy, rad, red, green, blue, alpha, red, green, blue, alpha, 1.2f);
        return;
    }
    if (iconId == VectorIconId::StarOutline) {
        float cx = x + w * 0.5f;
        float cy = y + h * 0.5f;
        float rad = std::min(w, h) * 0.48f;
        vector_icon::drawStar(r, cx, cy, rad, 0.0f, 0.0f, 0.0f, 0.0f, red, green, blue, alpha, 1.5f);
        return;
    }
    if (iconId == VectorIconId::ChevronLeft) {
        float cx = x + w * 0.5f;
        float cy = y + h * 0.5f;
        vector_icon::drawChevron(r, cx, cy, std::min(w, h) * 0.65f, 0, red, green, blue, alpha, 2.0f);
        return;
    }
    if (iconId == VectorIconId::ChevronRight) {
        float cx = x + w * 0.5f;
        float cy = y + h * 0.5f;
        vector_icon::drawChevron(r, cx, cy, std::min(w, h) * 0.65f, 1, red, green, blue, alpha, 2.0f);
        return;
    }
    const float hiR = std::min(1.0f, red * 1.25f + 0.12f);
    const float hiG = std::min(1.0f, green * 1.25f + 0.12f);
    const float hiB = std::min(1.0f, blue * 1.25f + 0.12f);
    if (iconId == VectorIconId::Seed) {
        vector_icon::drawSeedIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                  red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Variant) {
        vector_icon::drawGameLibraryIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                         red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::NewDeal || iconId == VectorIconId::Play) {
        vector_icon::drawNewGameIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                     red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Restart) {
        vector_icon::drawRestartIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                     red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Undo) {
        vector_icon::drawUndoIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                  red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Redo) {
        vector_icon::drawRedoIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                  red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::AutoPlay) {
        vector_icon::drawAutoPlayIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                      red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Help) {
        vector_icon::drawHelpIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                  red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Hint || iconId == VectorIconId::Lightbulb) {
        vector_icon::drawHintIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                  red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::ShowMe) {
        vector_icon::drawShowMeIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                    red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Pause) {
        vector_icon::drawPauseIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                   red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::StepForward) {
        vector_icon::drawStepForwardIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                         red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::StepBackward) {
        vector_icon::drawStepBackwardIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                          red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }
    if (iconId == VectorIconId::Stop) {
        vector_icon::drawStopIcon(r, x + w * 0.5f, y + h * 0.5f, std::min(w, h) * 0.48f,
                                  red, green, blue, hiR, hiG, hiB, alpha, false);
        return;
    }

    // Crisp monochrome vector UI icons for Game Library filters, tabs, and sort menus
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const float sz = std::min(w, h);
    const float sw = std::max(1.2f, sz * 0.11f);

    if (iconId == VectorIconId::Infinity) {
        const float loopR = sz * 0.24f;
        const float offX = sz * 0.23f;
        r.drawCircleOutline(cx - offX, cy, loopR, red, green, blue, alpha, sw, 20);
        r.drawCircleOutline(cx + offX, cy, loopR, red, green, blue, alpha, sw, 20);
        return;
    }
    if (iconId == VectorIconId::Popular) {
        // Crisp 3-point crown / flame emblem
        const float hw = sz * 0.40f;
        const float hh = sz * 0.34f;
        const float by = cy + hh * 0.75f;
        r.drawTriangle(cx - hw, by, cx - hw * 0.85f, cy - hh * 0.45f, cx - hw * 0.28f, by, red, green, blue, alpha);
        r.drawTriangle(cx - hw * 0.42f, by, cx, cy - hh, cx + hw * 0.42f, by, red, green, blue, alpha);
        r.drawTriangle(cx + hw * 0.28f, by, cx + hw * 0.85f, cy - hh * 0.45f, cx + hw, by, red, green, blue, alpha);
        r.drawRoundedRect(cx - hw, by - 1.5f, hw * 2.0f, std::max(2.0f, sz * 0.14f), 1.0f, red, green, blue, alpha, 2);
        return;
    }
    if (iconId == VectorIconId::Series) {
        // Open book / two-page story emblem
        const float hw = sz * 0.42f;
        const float hh = sz * 0.32f;
        r.drawRoundedRectOutline(cx - hw, cy - hh, hw, hh * 2.0f, 1.5f, red, green, blue, alpha, sw, 2);
        r.drawRoundedRectOutline(cx, cy - hh, hw, hh * 2.0f, 1.5f, red, green, blue, alpha, sw, 2);
        return;
    }
    if (iconId == VectorIconId::GridView) {
        const float g = sz * 0.10f;
        const float cw = (sz * 0.78f - g) * 0.5f;
        const float sx = cx - (cw + g * 0.5f);
        const float sy = cy - (cw + g * 0.5f);
        for (int rr = 0; rr < 2; ++rr) {
            for (int cc = 0; cc < 2; ++cc) {
                r.drawRoundedRect(sx + static_cast<float>(cc) * (cw + g),
                                  sy + static_cast<float>(rr) * (cw + g),
                                  cw, cw, 1.4f, red, green, blue, alpha, 2);
            }
        }
        return;
    }
    if (iconId == VectorIconId::ListView) {
        const float lx = cx - sz * 0.38f;
        const float rx = cx + sz * 0.38f;
        for (int i = -1; i <= 1; ++i) {
            const float ly = cy + static_cast<float>(i) * (sz * 0.26f);
            r.drawCircle(lx + 1.5f, ly, std::max(1.2f, sz * 0.08f), red, green, blue, alpha, 10);
            r.drawLine(lx + sz * 0.22f, ly, rx, ly, red, green, blue, alpha, sw);
        }
        return;
    }
    if (iconId == VectorIconId::FamilyTree) {
        const float nr = std::max(1.5f, sz * 0.11f);
        const float topY = cy - sz * 0.28f;
        const float botY = cy + sz * 0.26f;
        const float midY = cy;
        r.drawLine(cx, topY + nr, cx, midY, red, green, blue, alpha, sw);
        r.drawLine(cx - sz * 0.28f, midY, cx + sz * 0.28f, midY, red, green, blue, alpha, sw);
        r.drawLine(cx - sz * 0.28f, midY, cx - sz * 0.28f, botY - nr, red, green, blue, alpha, sw);
        r.drawLine(cx + sz * 0.28f, midY, cx + sz * 0.28f, botY - nr, red, green, blue, alpha, sw);
        r.drawCircle(cx, topY, nr, red, green, blue, alpha, 12);
        r.drawCircle(cx - sz * 0.28f, botY, nr, red, green, blue, alpha, 12);
        r.drawCircle(cx + sz * 0.28f, botY, nr, red, green, blue, alpha, 12);
        return;
    }
    if (iconId == VectorIconId::GameType) {
        // Diamond suit / tag emblem
        const float hr = sz * 0.38f;
        r.drawTriangle(cx, cy - hr, cx + hr * 0.80f, cy, cx - hr * 0.80f, cy, red, green, blue, alpha);
        r.drawTriangle(cx, cy + hr, cx + hr * 0.80f, cy, cx - hr * 0.80f, cy, red, green, blue, alpha);
        return;
    }
    if (iconId == VectorIconId::VisibilityOpen || iconId == VectorIconId::VisibilityHalf || iconId == VectorIconId::VisibilityClosed) {
        const float ew = sz * 0.42f;
        const float eh = sz * 0.25f;
        // Eye almond outline via 4 clean line segments
        r.drawLine(cx - ew, cy, cx, cy - eh, red, green, blue, alpha, sw);
        r.drawLine(cx, cy - eh, cx + ew, cy, red, green, blue, alpha, sw);
        r.drawLine(cx - ew, cy, cx, cy + eh, red, green, blue, alpha, sw);
        r.drawLine(cx, cy + eh, cx + ew, cy, red, green, blue, alpha, sw);
        const float pr = sz * 0.15f;
        if (iconId == VectorIconId::VisibilityOpen) {
            r.drawCircle(cx, cy, pr, red, green, blue, alpha, 14);
        } else if (iconId == VectorIconId::VisibilityHalf) {
            r.drawCircleOutline(cx, cy, pr, red, green, blue, alpha, sw, 14);
            r.drawTriangle(cx, cy - pr, cx, cy + pr, cx - pr, cy, red, green, blue, alpha);
        } else {
            r.drawCircleOutline(cx, cy, pr * 0.85f, red, green, blue, alpha * 0.65f, sw * 0.9f, 12);
            r.drawLine(cx - ew * 0.82f, cy + eh * 1.15f, cx + ew * 0.82f, cy - eh * 1.15f, red, green, blue, alpha, sw * 1.15f);
        }
        return;
    }
    if (iconId == VectorIconId::DeckStack) {
        const float cw = sz * 0.48f;
        const float ch = sz * 0.62f;
        r.drawRoundedRectOutline(cx - cw * 0.68f, cy - ch * 0.58f, cw, ch, 1.5f, red, green, blue, alpha * 0.65f, sw * 0.9f, 2);
        r.drawRoundedRect(cx - cw * 0.30f, cy - ch * 0.38f, cw, ch, 1.5f, red, green, blue, alpha * 0.92f, 2);
        return;
    }
    if (iconId == VectorIconId::Sort || iconId == VectorIconId::SortAsc || iconId == VectorIconId::SortDesc) {
        const float lx = cx - sz * 0.38f;
        const float barMax = sz * 0.48f;
        const bool asc = (iconId == VectorIconId::SortAsc);
        for (int i = 0; i < 3; ++i) {
            const float ly = cy - sz * 0.26f + static_cast<float>(i) * (sz * 0.26f);
            const float frac = asc ? (0.45f + 0.275f * static_cast<float>(i))
                                   : (1.0f - 0.275f * static_cast<float>(i));
            r.drawLine(lx, ly, lx + barMax * frac, ly, red, green, blue, alpha, sw);
        }
        // Right-hand arrow
        const float ax = cx + sz * 0.26f;
        const float ay0 = cy - sz * 0.28f;
        const float ay1 = cy + sz * 0.28f;
        r.drawLine(ax, ay0, ax, ay1, red, green, blue, alpha, sw);
        if (asc) {
            r.drawTriangle(ax - sz * 0.14f, ay0 + sz * 0.16f, ax + sz * 0.14f, ay0 + sz * 0.16f, ax, ay0 - 1.0f, red, green, blue, alpha);
        } else {
            r.drawTriangle(ax - sz * 0.14f, ay1 - sz * 0.16f, ax + sz * 0.14f, ay1 - sz * 0.16f, ax, ay1 + 1.0f, red, green, blue, alpha);
        }
        return;
    }
    if (iconId == VectorIconId::ClockRecent) {
        const float cr = sz * 0.38f;
        r.drawCircleOutline(cx, cy, cr, red, green, blue, alpha, sw, 20);
        r.drawLine(cx, cy, cx, cy - cr * 0.58f, red, green, blue, alpha, sw);
        r.drawLine(cx, cy, cx + cr * 0.48f, cy + cr * 0.20f, red, green, blue, alpha, sw);
        return;
    }
    if (iconId == VectorIconId::MechBuilding) {
        // Ascending stacked foundation bars + up arrow
        const float bw = sz * 0.62f;
        r.drawRoundedRect(cx - bw * 0.5f, cy + sz * 0.18f, bw, sz * 0.16f, 1.0f, red, green, blue, alpha, 2);
        r.drawRoundedRect(cx - bw * 0.36f, cy - sz * 0.04f, bw * 0.72f, sz * 0.14f, 1.0f, red, green, blue, alpha * 0.85f, 2);
        r.drawTriangle(cx - sz * 0.22f, cy - sz * 0.12f, cx + sz * 0.22f, cy - sz * 0.12f, cx, cy - sz * 0.38f, red, green, blue, alpha);
        return;
    }
    if (iconId == VectorIconId::MechClearing) {
        // Four-point sparkle / clear burst
        const float rOuter = sz * 0.40f;
        const float rInner = sz * 0.12f;
        r.drawTriangle(cx, cy - rOuter, cx + rInner, cy, cx - rInner, cy, red, green, blue, alpha);
        r.drawTriangle(cx, cy + rOuter, cx + rInner, cy, cx - rInner, cy, red, green, blue, alpha);
        r.drawTriangle(cx - rOuter, cy, cx, cy - rInner, cx, cy + rInner, red, green, blue, alpha);
        r.drawTriangle(cx + rOuter, cy, cx, cy - rInner, cx, cy + rInner, red, green, blue, alpha);
        return;
    }
    if (iconId == VectorIconId::MechSequence) {
        // 3 ascending sequence steps
        const float bw = sz * 0.20f;
        const float gap = sz * 0.08f;
        const float sx = cx - (bw * 1.5f + gap);
        const float by = cy + sz * 0.34f;
        for (int i = 0; i < 3; ++i) {
            const float bh = sz * (0.26f + 0.22f * static_cast<float>(i));
            r.drawRoundedRect(sx + static_cast<float>(i) * (bw + gap), by - bh, bw, bh, 1.0f, red, green, blue, alpha, 2);
        }
        return;
    }
    if (iconId == VectorIconId::MechMatching) {
        // Two side-by-side identical cards
        const float cw = sz * 0.34f;
        const float ch = sz * 0.56f;
        r.drawRoundedRectOutline(cx - cw - 1.2f, cy - ch * 0.5f, cw, ch, 1.2f, red, green, blue, alpha, sw, 2);
        r.drawRoundedRect(cx + 1.2f, cy - ch * 0.5f, cw, ch, 1.2f, red, green, blue, alpha, 2);
        return;
    }
    if (iconId == VectorIconId::MechPairing) {
        // Two overlapping linked circles / pair
        const float pr = sz * 0.22f;
        r.drawCircleOutline(cx - sz * 0.16f, cy, pr, red, green, blue, alpha, sw, 16);
        r.drawCircleOutline(cx + sz * 0.16f, cy, pr, red, green, blue, alpha, sw, 16);
        return;
    }
    if (iconId == VectorIconId::MechGrid) {
        // 3x3 mini grid dots/squares
        const float cell = sz * 0.18f;
        const float gap = sz * 0.10f;
        const float start = -(cell * 1.5f + gap);
        for (int rr = 0; rr < 3; ++rr) {
            for (int cc = 0; cc < 3; ++cc) {
                r.drawRect(cx + start + static_cast<float>(cc) * (cell + gap),
                           cy + start + static_cast<float>(rr) * (cell + gap),
                           cell, cell, red, green, blue, alpha);
            }
        }
        return;
    }
    if (iconId == VectorIconId::MechRpg) {
        // Shield emblem
        const float hw = sz * 0.34f;
        const float topY = cy - sz * 0.34f;
        const float midY = cy + sz * 0.06f;
        const float botY = cy + sz * 0.40f;
        r.drawRoundedRect(cx - hw, topY, hw * 2.0f, midY - topY, 1.5f, red, green, blue, alpha, 2);
        r.drawTriangle(cx - hw, midY - 1.0f, cx + hw, midY - 1.0f, cx, botY, red, green, blue, alpha);
        return;
    }
    if (iconId == VectorIconId::MechSandbox) {
        // Isometric diamond/cube blocks
        const float hr = sz * 0.36f;
        r.drawTriangle(cx, cy - hr, cx + hr * 0.85f, cy - hr * 0.35f, cx - hr * 0.85f, cy - hr * 0.35f, red, green, blue, alpha);
        r.drawTriangle(cx - hr * 0.85f, cy - hr * 0.25f, cx - 0.8f, cy + hr * 0.15f, cx - hr * 0.85f, cy + hr * 0.55f, red, green, blue, alpha * 0.78f);
        r.drawTriangle(cx + hr * 0.85f, cy - hr * 0.25f, cx + 0.8f, cy + hr * 0.15f, cx + hr * 0.85f, cy + hr * 0.55f, red, green, blue, alpha * 0.62f);
        r.drawTriangle(cx, cy + hr * 0.90f, cx - hr * 0.82f, cy + hr * 0.52f, cx + hr * 0.82f, cy + hr * 0.52f, red, green, blue, alpha * 0.70f);
        return;
    }
    if (iconId == VectorIconId::ExternalLink) {
        // Open square frame (bottom-left) + diagonal arrow pointing out top-right
        const float l = cx - sz * 0.36f;
        const float b = cy + sz * 0.36f;
        const float t = cy - sz * 0.36f;
        const float rt = cx + sz * 0.36f;
        const float gap = sz * 0.08f;
        // Left, bottom, partial top, partial right walls of the open box
        r.drawLine(l, t + gap, l, b, red, green, blue, alpha, sw);
        r.drawLine(l, b, rt - gap, b, red, green, blue, alpha, sw);
        r.drawLine(l, t + gap, cx + sz * 0.02f, t + gap, red, green, blue, alpha, sw);
        r.drawLine(rt - gap, b, rt - gap, cy - sz * 0.02f, red, green, blue, alpha, sw);
        // Diagonal arrow shaft + top-right chevron
        r.drawLine(cx - sz * 0.06f, cy + sz * 0.06f, rt, t, red, green, blue, alpha, sw);
        r.drawLine(rt - sz * 0.28f, t, rt, t, red, green, blue, alpha, sw);
        r.drawLine(rt, t, rt, t + sz * 0.28f, red, green, blue, alpha, sw);
        return;
    }

    int pixelW = std::clamp(static_cast<int>(std::round(w * 1.5f)), 16, 256);
    int pixelH = std::clamp(static_cast<int>(std::round(h * 1.5f)), 16, 256);

    const auto* cached = getOrRasterize(iconId, pixelW, pixelH);
    if (!cached || cached->alphaMask.empty()) return;

    size_t numPixels = static_cast<size_t>(pixelW * pixelH);
    if (blitBuffer_.size() < numPixels) {
        blitBuffer_.resize(numPixels);
    }

    const uint32_t rByte = static_cast<uint32_t>(std::clamp(red * 255.0f, 0.0f, 255.0f));
    const uint32_t gByte = static_cast<uint32_t>(std::clamp(green * 255.0f, 0.0f, 255.0f));
    const uint32_t bByte = static_cast<uint32_t>(std::clamp(blue * 255.0f, 0.0f, 255.0f));
    const float alphaScale = std::clamp(alpha, 0.0f, 1.0f);

    for (size_t i = 0; i < numPixels; ++i) {
        uint8_t a = cached->alphaMask[i];
        if (a == 0) {
            blitBuffer_[i] = 0x00000000u;
        } else {
            uint32_t effA = static_cast<uint32_t>(std::round(static_cast<float>(a) * alphaScale));
            blitBuffer_[i] = (effA << 24) | (rByte << 16) | (gByte << 8) | bByte;
        }
    }

    r.drawTexturedRoundedRect(x, y, w, h, 0.0f, blitBuffer_.data(), pixelW, pixelH, 1.0f);
}

void VectorIconRenderer::renderSvgXml(
    eatsbits::ui::BatchRenderer2D& r,
    const std::string& svgXml,
    float x,
    float y,
    float w,
    float h,
    float red,
    float green,
    float blue,
    float alpha
) {
    if (svgXml.empty() || w <= 0.0f || h <= 0.0f || alpha <= 0.0f) return;

    int pixelW = std::clamp(static_cast<int>(std::round(w * 1.5f)), 16, 512);
    int pixelH = std::clamp(static_cast<int>(std::round(h * 1.5f)), 16, 512);

    const auto* cached = getOrRasterizeXml(svgXml, pixelW, pixelH);
    if (!cached || cached->alphaMask.empty()) return;

    size_t numPixels = static_cast<size_t>(pixelW * pixelH);
    if (blitBuffer_.size() < numPixels) {
        blitBuffer_.resize(numPixels);
    }

    const uint32_t rByte = static_cast<uint32_t>(std::clamp(red * 255.0f, 0.0f, 255.0f));
    const uint32_t gByte = static_cast<uint32_t>(std::clamp(green * 255.0f, 0.0f, 255.0f));
    const uint32_t bByte = static_cast<uint32_t>(std::clamp(blue * 255.0f, 0.0f, 255.0f));
    const float alphaScale = std::clamp(alpha, 0.0f, 1.0f);

    for (size_t i = 0; i < numPixels; ++i) {
        uint8_t a = cached->alphaMask[i];
        if (a == 0) {
            blitBuffer_[i] = 0x00000000u;
        } else {
            uint32_t effA = static_cast<uint32_t>(std::round(static_cast<float>(a) * alphaScale));
            blitBuffer_[i] = (effA << 24) | (rByte << 16) | (gByte << 8) | bByte;
        }
    }

    r.drawTexturedRoundedRect(x, y, w, h, 0.0f, blitBuffer_.data(), pixelW, pixelH, 1.0f);
}

} // namespace solengine

