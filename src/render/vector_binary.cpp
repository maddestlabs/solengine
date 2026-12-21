#include "solengine/vector_binary.hpp"
#include "stb_image.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <list>
#include <memory>
#include <unordered_map>

namespace solengine {

namespace {

inline uint16_t readU16(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t readU32(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline float readF32(const uint8_t* p) noexcept {
    uint32_t u = readU32(p);
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(float));
    return f;
}

std::vector<uint8_t> decodeBase64(const std::string& input) {
    static constexpr int8_t kDec[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };

    std::vector<uint8_t> out;
    out.reserve((input.size() * 3) / 4);
    uint32_t val = 0;
    int valb = -8;
    for (unsigned char c : input) {
        int8_t d = kDec[c];
        if (d == -1) continue;
        val = (val << 6) + static_cast<uint32_t>(d);
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

struct Point2D {
    float x{0.0f};
    float y{0.0f};
};

struct Edge {
    float x0, y0, x1, y1;
    int dir; // +1 if y1 > y0, -1 if y1 < y0
};

void flattenCubic(float x0, float y0, float x1, float y1,
                  float x2, float y2, float x3, float y3,
                  float tolSq, int depth, std::vector<Point2D>& outPts) {
    if (depth < 10) {
        float dx = x3 - x0;
        float dy = y3 - y0;
        float d2 = std::abs((x1 - x3) * dy - (y1 - y3) * dx);
        float d3 = std::abs((x2 - x3) * dy - (y2 - y3) * dx);
        float lenSq = dx * dx + dy * dy;
        float maxD = d2 + d3;
        if (maxD * maxD > tolSq * (lenSq + 1e-4f)) {
            float x01 = (x0 + x1) * 0.5f, y01 = (y0 + y1) * 0.5f;
            float x12 = (x1 + x2) * 0.5f, y12 = (y1 + y2) * 0.5f;
            float x23 = (x2 + x3) * 0.5f, y23 = (y2 + y3) * 0.5f;
            float x012 = (x01 + x12) * 0.5f, y012 = (y01 + y12) * 0.5f;
            float x123 = (x12 + x23) * 0.5f, y123 = (y12 + y23) * 0.5f;
            float x0123 = (x012 + x123) * 0.5f, y0123 = (y012 + y123) * 0.5f;
            flattenCubic(x0, y0, x01, y01, x012, y012, x0123, y0123, tolSq, depth + 1, outPts);
            flattenCubic(x0123, y0123, x123, y123, x23, y23, x3, y3, tolSq, depth + 1, outPts);
            return;
        }
    }
    outPts.push_back({x3, y3});
}

void addEdge(float x0, float y0, float x1, float y1, std::vector<Edge>& edges) {
    if (std::abs(y1 - y0) < 1e-5f) return;
    if (y0 < y1) {
        edges.push_back({x0, y0, x1, y1, 1});
    } else {
        edges.push_back({x1, y1, x0, y0, -1});
    }
}

void buildShapeGeometry(const VectorShape& shape, float tx, float ty, float scale,
                        std::vector<Edge>& outEdges,
                        std::vector<std::vector<Point2D>>& outPolylines,
                        bool needPolylines) {
    outEdges.clear();
    if (needPolylines) {
        outPolylines.clear();
    }
    constexpr float kTolSq = 0.20f * 0.20f;
    thread_local static std::vector<Point2D> sPts;

    for (const auto& path : shape.paths) {
        if (path.verbs.empty()) continue;
        sPts.clear();
        float startX = 0.0f, startY = 0.0f;
        float curX = 0.0f, curY = 0.0f;
        bool hasSubpath = false;

        auto flushSubpath = [&](bool closePath) {
            if (!hasSubpath || sPts.size() < 2) return;
            if (closePath) {
                if (std::abs(sPts.back().x - startX) > 1e-4f || std::abs(sPts.back().y - startY) > 1e-4f) {
                    sPts.push_back({startX, startY});
                }
            }
            if (shape.flags & kVectorHasFill) {
                for (size_t i = 0; i + 1 < sPts.size(); ++i) {
                    addEdge(sPts[i].x, sPts[i].y, sPts[i + 1].x, sPts[i + 1].y, outEdges);
                }
                if (!closePath && (std::abs(sPts.back().x - startX) > 1e-4f || std::abs(sPts.back().y - startY) > 1e-4f)) {
                    addEdge(sPts.back().x, sPts.back().y, startX, startY, outEdges);
                }
            }
            if (needPolylines) {
                outPolylines.push_back(sPts);
            }
        };

        for (const auto& v : path.verbs) {
            switch (v.type) {
                case VectorVerbType::MoveTo: {
                    if (hasSubpath) {
                        flushSubpath(path.closed);
                        sPts.clear();
                    }
                    curX = tx + v.x0 * scale;
                    curY = ty + v.y0 * scale;
                    startX = curX;
                    startY = curY;
                    sPts.push_back({curX, curY});
                    hasSubpath = true;
                    break;
                }
                case VectorVerbType::LineTo: {
                    float nx = tx + v.x0 * scale;
                    float ny = ty + v.y0 * scale;
                    if (!hasSubpath) {
                        startX = nx; startY = ny;
                        hasSubpath = true;
                    }
                    sPts.push_back({nx, ny});
                    curX = nx; curY = ny;
                    break;
                }
                case VectorVerbType::CubicTo: {
                    float cx1 = tx + v.x0 * scale;
                    float cy1 = ty + v.y0 * scale;
                    float cx2 = tx + v.x1 * scale;
                    float cy2 = ty + v.y1 * scale;
                    float nx = tx + v.x2 * scale;
                    float ny = ty + v.y2 * scale;
                    if (!hasSubpath) {
                        startX = curX; startY = curY;
                        sPts.push_back({curX, curY});
                        hasSubpath = true;
                    }
                    flattenCubic(curX, curY, cx1, cy1, cx2, cy2, nx, ny, kTolSq, 0, sPts);
                    curX = nx; curY = ny;
                    break;
                }
            }
        }
        if (hasSubpath) {
            flushSubpath(path.closed);
        }
    }
}

struct Crossing {
    float x;
    int dir;
};

void rasterizeFillTight(const std::vector<Edge>& edges, bool evenOdd,
                        int boxX, int boxY, int boxW, int boxH,
                        std::vector<float>& covBuf) {
    if (edges.empty() || boxW <= 0 || boxH <= 0) return;

    constexpr int kSubY = 4;
    constexpr float kInvSubY = 1.0f / static_cast<float>(kSubY);
    thread_local static std::vector<Crossing> sCrossings;

    for (int row = 0; row < boxH; ++row) {
        const float baseY = static_cast<float>(boxY + row);
        float* rowCov = &covBuf[static_cast<size_t>(row * boxW)];

        for (int sub = 0; sub < kSubY; ++sub) {
            const float sy = baseY + (static_cast<float>(sub) + 0.5f) * kInvSubY;
            sCrossings.clear();

            for (const auto& e : edges) {
                if (sy >= e.y0 && sy < e.y1) {
                    float t = (sy - e.y0) / (e.y1 - e.y0);
                    sCrossings.push_back({e.x0 + t * (e.x1 - e.x0), e.dir});
                }
            }
            if (sCrossings.empty()) continue;

            std::sort(sCrossings.begin(), sCrossings.end(),
                      [](const Crossing& a, const Crossing& b) { return a.x < b.x; });

            int winding = 0;
            size_t i = 0;
            while (i < sCrossings.size()) {
                float xStart = sCrossings[i].x;
                winding += sCrossings[i].dir;
                ++i;
                while (i < sCrossings.size() && std::abs(sCrossings[i].x - xStart) < 1e-4f) {
                    winding += sCrossings[i].dir;
                    ++i;
                }
                bool inside = evenOdd ? ((winding & 1) != 0) : (winding != 0);
                if (!inside || i >= sCrossings.size()) continue;

                float xEnd = sCrossings[i].x;
                int ix0 = std::max(0, static_cast<int>(std::floor(xStart)) - boxX);
                int ix1 = std::min(boxW - 1, static_cast<int>(std::floor(xEnd)) - boxX);
                for (int cx = ix0; cx <= ix1; ++cx) {
                    float px0 = static_cast<float>(boxX + cx);
                    float px1 = px0 + 1.0f;
                    float overlap = std::min(px1, xEnd) - std::max(px0, xStart);
                    if (overlap > 0.0f) {
                        rowCov[cx] += overlap * kInvSubY;
                    }
                }
            }
        }
    }
}

void rasterizeStrokeTight(const std::vector<std::vector<Point2D>>& polylines,
                          float halfWidth, uint8_t capStyle,
                          int boxX, int boxY, int boxW, int boxH,
                          std::vector<float>& covBuf) {
    if (polylines.empty() || halfWidth <= 0.0f || boxW <= 0 || boxH <= 0) return;

    const float r = halfWidth;
    for (const auto& poly : polylines) {
        if (poly.size() < 2) continue;
        for (size_t i = 0; i + 1 < poly.size(); ++i) {
            const float x0 = poly[i].x;
            const float y0 = poly[i].y;
            const float x1 = poly[i + 1].x;
            const float y1 = poly[i + 1].y;
            const float abx = x1 - x0;
            const float aby = y1 - y0;
            const float lenSq = abx * abx + aby * aby;

            const int minX = std::max(0, static_cast<int>(std::floor(std::min(x0, x1) - r - 1.0f)) - boxX);
            const int minY = std::max(0, static_cast<int>(std::floor(std::min(y0, y1) - r - 1.0f)) - boxY);
            const int maxX = std::min(boxW, static_cast<int>(std::ceil(std::max(x0, x1) + r + 1.0f)) - boxX);
            const int maxY = std::min(boxH, static_cast<int>(std::ceil(std::max(y0, y1) + r + 1.0f)) - boxY);

            const bool isFirst = (i == 0);
            const bool isLast = (i + 2 == poly.size());
            const float invLen = (lenSq > 1e-8f) ? (1.0f / std::sqrt(lenSq)) : 0.0f;
            const float ux = abx * invLen;
            const float uy = aby * invLen;

            for (int py = minY; py < maxY; ++py) {
                const float fy = static_cast<float>(boxY + py) + 0.5f;
                float* rowCov = &covBuf[static_cast<size_t>(py * boxW)];
                for (int px = minX; px < maxX; ++px) {
                    const float fx = static_cast<float>(boxX + px) + 0.5f;
                    const float dx = fx - x0;
                    const float dy = fy - y0;
                    float t = (lenSq > 1e-8f) ? ((dx * abx + dy * aby) / lenSq) : 0.0f;

                    float dist = 0.0f;
                    if (capStyle == 0 && ((isFirst && t < 0.0f) || (isLast && t > 1.0f))) {
                        // Butt cap: clip perpendicular to segment end
                        float proj = dx * ux + dy * uy;
                        float endDist = (t < 0.0f) ? -proj : (proj - std::sqrt(lenSq));
                        float perpDist = std::abs(-dx * uy + dy * ux) - r;
                        dist = std::max(endDist, perpDist);
                    } else if (capStyle == 2 && ((isFirst && t < 0.0f) || (isLast && t > 1.0f))) {
                        // Square cap: extend by r along segment
                        float proj = dx * ux + dy * uy;
                        float endDist = ((t < 0.0f) ? -proj : (proj - std::sqrt(lenSq))) - r;
                        float perpDist = std::abs(-dx * uy + dy * ux) - r;
                        dist = std::max(endDist, perpDist);
                    } else {
                        t = std::clamp(t, 0.0f, 1.0f);
                        dist = std::hypot(fx - (x0 + t * abx), fy - (y0 + t * aby)) - r;
                    }

                    float cov = std::clamp(0.5f - dist, 0.0f, 1.0f);
                    if (cov > rowCov[px]) {
                        rowCov[px] = cov;
                    }
                }
            }
        }
    }
}

void blendCoverageIntoRgba(const std::vector<float>& covBuf, uint32_t color,
                           int boxW, int boxH, uint8_t* dstRgba, int dstStridePx,
                           int dstOffsetX, int dstOffsetY) {
    const uint8_t ca = static_cast<uint8_t>((color >> 24) & 0xFF);
    if (ca == 0) return;
    const float sr = static_cast<float>((color >> 16) & 0xFF);
    const float sg = static_cast<float>((color >> 8) & 0xFF);
    const float sb = static_cast<float>(color & 0xFF);
    const float baseA = static_cast<float>(ca) / 255.0f;

    for (int y = 0; y < boxH; ++y) {
        const float* covRow = &covBuf[static_cast<size_t>(y * boxW)];
        uint8_t* dstRow = &dstRgba[(static_cast<size_t>(dstOffsetY + y) * static_cast<size_t>(dstStridePx) +
                                    static_cast<size_t>(dstOffsetX)) * 4];
        for (int x = 0; x < boxW; ++x, dstRow += 4) {
            const float cov = std::min(covRow[x], 1.0f);
            if (cov <= 0.001f) continue;
            const float sa = baseA * cov;
            if (sa >= 0.999f) {
                dstRow[0] = static_cast<uint8_t>(sr);
                dstRow[1] = static_cast<uint8_t>(sg);
                dstRow[2] = static_cast<uint8_t>(sb);
                dstRow[3] = 255;
            } else {
                const float da = static_cast<float>(dstRow[3]) / 255.0f;
                const float outA = sa + da * (1.0f - sa);
                if (outA > 0.0001f) {
                    const float invOutA = 1.0f / outA;
                    const float daInvSa = da * (1.0f - sa);
                    dstRow[0] = static_cast<uint8_t>(std::clamp((sr * sa + static_cast<float>(dstRow[0]) * daInvSa) * invOutA, 0.0f, 255.0f));
                    dstRow[1] = static_cast<uint8_t>(std::clamp((sg * sa + static_cast<float>(dstRow[1]) * daInvSa) * invOutA, 0.0f, 255.0f));
                    dstRow[2] = static_cast<uint8_t>(std::clamp((sb * sa + static_cast<float>(dstRow[2]) * daInvSa) * invOutA, 0.0f, 255.0f));
                    dstRow[3] = static_cast<uint8_t>(std::clamp(outA * 255.0f, 0.0f, 255.0f));
                }
            }
        }
    }
}

uint32_t evalVectorGradient(const VectorGradient& g, float imgX, float imgY) noexcept {
    if (g.stops.empty()) return 0;
    if (g.stops.size() == 1) return g.stops[0].color;

    const float ux = g.invM[0] * imgX + g.invM[2] * imgY + g.invM[4];
    const float uy = g.invM[1] * imgX + g.invM[3] * imgY + g.invM[5];

    float t = 0.0f;
    if (g.type == VectorGradientType::Linear) {
        t = ux;
    } else {
        const float dx = ux - g.fx;
        const float dy = uy - g.fy;
        const float fLenSq = g.fx * g.fx + g.fy * g.fy;
        if (fLenSq < 1e-6f) {
            t = std::sqrt(ux * ux + uy * uy);
        } else {
            // SVG radial gradient focal point equation in unit-circle space:
            // |(fx + s*(ux-fx), fy + s*(uy-fy))|^2 = 1 -> t = 1 / s
            const float a = dx * dx + dy * dy;
            if (a < 1e-10f) {
                t = 0.0f;
            } else {
                const float b = g.fx * dx + g.fy * dy;
                const float c = fLenSq - 1.0f;
                const float disc = std::max(0.0f, b * b - a * c);
                const float s = (-b + std::sqrt(disc)) / a;
                t = (s > 1e-6f) ? (1.0f / s) : 1.0f;
            }
        }
    }

    if (g.spread == VectorSpreadMethod::Repeat) {
        t = t - std::floor(t);
    } else if (g.spread == VectorSpreadMethod::Reflect) {
        t = std::abs(t);
        const int ip = static_cast<int>(std::floor(t));
        const float frac = t - static_cast<float>(ip);
        t = (ip & 1) ? (1.0f - frac) : frac;
    } else {
        t = std::clamp(t, 0.0f, 1.0f);
    }

    if (t <= g.stops.front().offset) return g.stops.front().color;
    if (t >= g.stops.back().offset) return g.stops.back().color;

    for (size_t i = 0; i + 1 < g.stops.size(); ++i) {
        const auto& s0 = g.stops[i];
        const auto& s1 = g.stops[i + 1];
        if (t <= s1.offset) {
            const float span = s1.offset - s0.offset;
            const float f = (span > 1e-6f) ? std::clamp((t - s0.offset) / span, 0.0f, 1.0f) : 0.0f;
            const float inv = 1.0f - f;
            const uint8_t a = static_cast<uint8_t>(std::clamp(((s0.color >> 24) & 0xFF) * inv + ((s1.color >> 24) & 0xFF) * f + 0.5f, 0.0f, 255.0f));
            const uint8_t r = static_cast<uint8_t>(std::clamp(((s0.color >> 16) & 0xFF) * inv + ((s1.color >> 16) & 0xFF) * f + 0.5f, 0.0f, 255.0f));
            const uint8_t gr = static_cast<uint8_t>(std::clamp(((s0.color >> 8) & 0xFF) * inv + ((s1.color >> 8) & 0xFF) * f + 0.5f, 0.0f, 255.0f));
            const uint8_t b = static_cast<uint8_t>(std::clamp((s0.color & 0xFF) * inv + (s1.color & 0xFF) * f + 0.5f, 0.0f, 255.0f));
            return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(gr) << 8) | static_cast<uint32_t>(b);
        }
    }
    return g.stops.back().color;
}

void blendCoverageGradientIntoRgba(const std::vector<float>& covBuf, const VectorGradient& grad,
                                   int boxX, int boxY, int boxW, int boxH,
                                   float tx, float ty, float invScale,
                                   uint8_t* dstRgba, int dstStridePx,
                                   int dstOffsetX, int dstOffsetY) {
    if (grad.stops.empty()) return;
    for (int y = 0; y < boxH; ++y) {
        const float* covRow = &covBuf[static_cast<size_t>(y * boxW)];
        uint8_t* dstRow = &dstRgba[(static_cast<size_t>(dstOffsetY + y) * static_cast<size_t>(dstStridePx) +
                                    static_cast<size_t>(dstOffsetX)) * 4];
        const float imgY = (static_cast<float>(boxY + y) + 0.5f - ty) * invScale;
        for (int x = 0; x < boxW; ++x, dstRow += 4) {
            const float cov = std::min(covRow[x], 1.0f);
            if (cov <= 0.001f) continue;
            const float imgX = (static_cast<float>(boxX + x) + 0.5f - tx) * invScale;
            const uint32_t color = evalVectorGradient(grad, imgX, imgY);
            const uint8_t ca = static_cast<uint8_t>((color >> 24) & 0xFF);
            if (ca == 0) continue;
            const float sr = static_cast<float>((color >> 16) & 0xFF);
            const float sg = static_cast<float>((color >> 8) & 0xFF);
            const float sb = static_cast<float>(color & 0xFF);
            const float sa = (static_cast<float>(ca) / 255.0f) * cov;
            if (sa >= 0.999f) {
                dstRow[0] = static_cast<uint8_t>(sr);
                dstRow[1] = static_cast<uint8_t>(sg);
                dstRow[2] = static_cast<uint8_t>(sb);
                dstRow[3] = 255;
            } else {
                const float da = static_cast<float>(dstRow[3]) / 255.0f;
                const float outA = sa + da * (1.0f - sa);
                if (outA > 0.0001f) {
                    const float invOutA = 1.0f / outA;
                    const float daInvSa = da * (1.0f - sa);
                    dstRow[0] = static_cast<uint8_t>(std::clamp((sr * sa + static_cast<float>(dstRow[0]) * daInvSa) * invOutA, 0.0f, 255.0f));
                    dstRow[1] = static_cast<uint8_t>(std::clamp((sg * sa + static_cast<float>(dstRow[1]) * daInvSa) * invOutA, 0.0f, 255.0f));
                    dstRow[2] = static_cast<uint8_t>(std::clamp((sb * sa + static_cast<float>(dstRow[2]) * daInvSa) * invOutA, 0.0f, 255.0f));
                    dstRow[3] = static_cast<uint8_t>(std::clamp(outA * 255.0f, 0.0f, 255.0f));
                }
            }
        }
    }
}

} // namespace

bool VectorImage::parse(const uint8_t* data, size_t size, VectorImage& out) {
    if (!data || size < 20) return false;
    if (data[0] != 'E' || data[1] != 'V' || data[2] != 'E' || data[3] != 'C') return false;

    const uint16_t version = readU16(data + 4);
    if (version != 1 && version != 2) return false;

    out.width = readF32(data + 8);
    out.height = readF32(data + 12);
    const uint32_t shapeCount = readU32(data + 16);

    size_t pos = 20;
    out.gradients.clear();
    if (version == 2) {
        if (pos + 2 > size) return false;
        const uint16_t gradCount = readU16(data + pos);
        pos += 2;
        out.gradients.reserve(gradCount);
        for (uint16_t gi = 0; gi < gradCount; ++gi) {
            if (pos + 36 > size) return false;
            VectorGradient g;
            g.type = (data[pos] == 1) ? VectorGradientType::Radial : VectorGradientType::Linear;
            const uint8_t sp = data[pos + 1];
            g.spread = (sp == 1) ? VectorSpreadMethod::Reflect : (sp == 2 ? VectorSpreadMethod::Repeat : VectorSpreadMethod::Pad);
            const uint16_t stopCount = readU16(data + pos + 2);
            pos += 4;
            for (int m = 0; m < 6; ++m) {
                g.invM[m] = readF32(data + pos);
                pos += 4;
            }
            g.fx = readF32(data + pos); pos += 4;
            g.fy = readF32(data + pos); pos += 4;
            if (pos + static_cast<size_t>(stopCount) * 8 > size) return false;
            g.stops.reserve(stopCount);
            for (uint16_t si = 0; si < stopCount; ++si) {
                VectorGradientStop st;
                st.offset = readF32(data + pos);
                st.color = readU32(data + pos + 4);
                pos += 8;
                g.stops.push_back(st);
            }
            out.gradients.push_back(std::move(g));
        }
    }

    out.shapes.clear();
    out.shapes.reserve(std::min<uint32_t>(shapeCount, 65536u));

    for (uint32_t s = 0; s < shapeCount; ++s) {
        if (pos + 34 > size) return false;
        VectorShape shape;
        shape.fillColor = readU32(data + pos); pos += 4;
        shape.strokeColor = readU32(data + pos); pos += 4;
        shape.strokeWidth = readF32(data + pos); pos += 4;
        shape.flags = data[pos]; pos += 4; // 1 byte flags + 3 bytes reserved
        shape.minX = readF32(data + pos); pos += 4;
        shape.minY = readF32(data + pos); pos += 4;
        shape.maxX = readF32(data + pos); pos += 4;
        shape.maxY = readF32(data + pos); pos += 4;
        const uint16_t pathCount = readU16(data + pos); pos += 2;
        if (version == 2) {
            if (pos + 4 > size) return false;
            shape.fillGradientIdx = static_cast<int16_t>(readU16(data + pos));
            shape.strokeGradientIdx = static_cast<int16_t>(readU16(data + pos + 2));
            pos += 4;
        }

        shape.paths.reserve(pathCount);
        for (uint16_t p = 0; p < pathCount; ++p) {
            if (pos + 5 > size) return false;
            VectorPath path;
            path.closed = (data[pos] != 0); pos += 1;
            const uint32_t verbCount = readU32(data + pos); pos += 4;
            path.verbs.reserve(verbCount);
            for (uint32_t v = 0; v < verbCount; ++v) {
                if (pos >= size) return false;
                uint8_t verbByte = data[pos++];
                VectorVerb verb;
                if (verbByte == 0) {
                    if (pos + 8 > size) return false;
                    verb.type = VectorVerbType::MoveTo;
                    verb.x0 = readF32(data + pos);
                    verb.y0 = readF32(data + pos + 4);
                    pos += 8;
                } else if (verbByte == 1) {
                    if (pos + 8 > size) return false;
                    verb.type = VectorVerbType::LineTo;
                    verb.x0 = readF32(data + pos);
                    verb.y0 = readF32(data + pos + 4);
                    pos += 8;
                } else if (verbByte == 2) {
                    if (pos + 24 > size) return false;
                    verb.type = VectorVerbType::CubicTo;
                    verb.x0 = readF32(data + pos);
                    verb.y0 = readF32(data + pos + 4);
                    verb.x1 = readF32(data + pos + 8);
                    verb.y1 = readF32(data + pos + 12);
                    verb.x2 = readF32(data + pos + 16);
                    verb.y2 = readF32(data + pos + 20);
                    pos += 24;
                } else {
                    return false;
                }
                path.verbs.push_back(verb);
            }
            shape.paths.push_back(std::move(path));
        }
        out.shapes.push_back(std::move(shape));
    }

    return true;
}

bool VectorImage::parseAuto(const uint8_t* data, size_t size, VectorImage& out) {
    if (!data || size < 4) return false;
    if (data[0] == 'E' && data[1] == 'V' && data[2] == 'E' && data[3] == 'C') {
        return parse(data, size, out);
    }

    int outLen = 0;
    char* decomp = stbi_zlib_decode_malloc(reinterpret_cast<const char*>(data),
                                           static_cast<int>(size), &outLen);
    if (!decomp) {
        decomp = stbi_zlib_decode_noheader_malloc(reinterpret_cast<const char*>(data),
                                                  static_cast<int>(size), &outLen);
    }
    if (!decomp || outLen <= 0) {
        if (decomp) free(decomp);
        return false;
    }

    bool ok = parse(reinterpret_cast<const uint8_t*>(decomp), static_cast<size_t>(outLen), out);
    free(decomp);
    return ok;
}

const VectorImage* VectorImage::parseCached(const std::string& payload) {
    if (payload.empty()) return nullptr;
    constexpr size_t kMaxCached = 64;
    struct CacheState {
        std::list<std::string> lru;
        std::unordered_map<std::string, std::pair<std::unique_ptr<VectorImage>, std::list<std::string>::iterator>> map;
    };
    thread_local static CacheState sCache;

    auto it = sCache.map.find(payload);
    if (it != sCache.map.end()) {
        sCache.lru.splice(sCache.lru.begin(), sCache.lru, it->second.second);
        return it->second.first.get();
    }

    auto img = std::make_unique<VectorImage>();
    bool ok = false;
    if (payload.size() >= 4 && payload[0] == 'E' && payload[1] == 'V' && payload[2] == 'E' && payload[3] == 'C') {
        ok = parse(reinterpret_cast<const uint8_t*>(payload.data()), payload.size(), *img);
    } else {
        std::vector<uint8_t> raw = decodeBase64(payload);
        if (!raw.empty()) {
            ok = parseAuto(raw.data(), raw.size(), *img);
        }
    }
    if (!ok) return nullptr;

    if (sCache.map.size() >= kMaxCached && !sCache.lru.empty()) {
        sCache.map.erase(sCache.lru.back());
        sCache.lru.pop_back();
    }
    sCache.lru.push_front(payload);
    const VectorImage* rawPtr = img.get();
    sCache.map.emplace(sCache.lru.front(), std::make_pair(std::move(img), sCache.lru.begin()));
    return rawPtr;
}

void VectorRasterizer::rasterizeShapesTight(const VectorImage& img,
                                            float dstX, float dstY, float dstW, float dstH,
                                            bool cover, int clipW, int clipH,
                                            const ShapeEmitFn& emitFn) {
    if (img.empty() || img.width <= 0.0f || img.height <= 0.0f || clipW <= 0 || clipH <= 0) return;

    float targetW = (dstW > 0.0f) ? dstW : img.width;
    float targetH = (dstH > 0.0f) ? dstH : img.height;
    float scaleX = targetW / img.width;
    float scaleY = targetH / img.height;
    float scale = cover ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);
    float tx = dstX + (cover ? (targetW - img.width * scale) * 0.5f : 0.0f);
    float ty = dstY + (cover ? (targetH - img.height * scale) * 0.5f : 0.0f);

    thread_local static std::vector<Edge> sEdges;
    thread_local static std::vector<std::vector<Point2D>> sPolylines;
    thread_local static std::vector<float> sCovBuf;
    thread_local static std::vector<uint8_t> sTightRgba;

    const float invScale = (scale > 1e-8f) ? (1.0f / scale) : 1.0f;
    const int shapeCount = static_cast<int>(img.shapes.size());
    for (int idx = 0; idx < shapeCount; ++idx) {
        const VectorShape& shape = img.shapes[static_cast<size_t>(idx)];
        const bool hasFillGrad = shape.fillGradientIdx >= 0 &&
                                 static_cast<size_t>(shape.fillGradientIdx) < img.gradients.size();
        const bool hasStrokeGrad = shape.strokeGradientIdx >= 0 &&
                                   static_cast<size_t>(shape.strokeGradientIdx) < img.gradients.size();
        const bool hasFill = (shape.flags & kVectorHasFill) != 0 &&
                             (hasFillGrad || ((shape.fillColor >> 24) & 0xFF) > 0);
        const bool hasStroke = (shape.flags & kVectorHasStroke) != 0 && shape.strokeWidth > 0.0f &&
                               (hasStrokeGrad || ((shape.strokeColor >> 24) & 0xFF) > 0);
        if (!hasFill && !hasStroke) continue;

        const float pad = (hasStroke ? (shape.strokeWidth * scale * 0.5f) : 0.0f) + 1.5f;
        const int boxX = std::max(0, static_cast<int>(std::floor(tx + shape.minX * scale - pad)));
        const int boxY = std::max(0, static_cast<int>(std::floor(ty + shape.minY * scale - pad)));
        const int boxMaxX = std::min(clipW, static_cast<int>(std::ceil(tx + shape.maxX * scale + pad)));
        const int boxMaxY = std::min(clipH, static_cast<int>(std::ceil(ty + shape.maxY * scale + pad)));
        const int boxW = boxMaxX - boxX;
        const int boxH = boxMaxY - boxY;
        if (boxW <= 0 || boxH <= 0) continue;

        buildShapeGeometry(shape, tx, ty, scale, sEdges, sPolylines, hasStroke);

        const size_t pixCount = static_cast<size_t>(boxW * boxH);
        sTightRgba.assign(pixCount * 4, 0);

        if (hasFill && !sEdges.empty()) {
            sCovBuf.assign(pixCount, 0.0f);
            rasterizeFillTight(sEdges, (shape.flags & kVectorEvenOddFill) != 0,
                               boxX, boxY, boxW, boxH, sCovBuf);
            if (hasFillGrad) {
                blendCoverageGradientIntoRgba(sCovBuf, img.gradients[static_cast<size_t>(shape.fillGradientIdx)],
                                              boxX, boxY, boxW, boxH, tx, ty, invScale,
                                              sTightRgba.data(), boxW, 0, 0);
            } else {
                blendCoverageIntoRgba(sCovBuf, shape.fillColor, boxW, boxH, sTightRgba.data(), boxW, 0, 0);
            }
        }

        if (hasStroke && !sPolylines.empty()) {
            sCovBuf.assign(pixCount, 0.0f);
            const uint8_t capStyle = static_cast<uint8_t>((shape.flags & kVectorCapMask) >> 3);
            rasterizeStrokeTight(sPolylines, shape.strokeWidth * scale * 0.5f, capStyle,
                                 boxX, boxY, boxW, boxH, sCovBuf);
            if (hasStrokeGrad) {
                blendCoverageGradientIntoRgba(sCovBuf, img.gradients[static_cast<size_t>(shape.strokeGradientIdx)],
                                              boxX, boxY, boxW, boxH, tx, ty, invScale,
                                              sTightRgba.data(), boxW, 0, 0);
            } else {
                blendCoverageIntoRgba(sCovBuf, shape.strokeColor, boxW, boxH, sTightRgba.data(), boxW, 0, 0);
            }
        }

        emitFn(idx, shapeCount, boxX, boxY, boxW, boxH, sTightRgba.data());
    }
}

void VectorRasterizer::rasterizeToRgba(const VectorImage& img,
                                       uint8_t* dstRgba, int dstW, int dstH,
                                       float dstX, float dstY, float dstW_, float dstH_,
                                       bool cover) {
    if (!dstRgba || dstW <= 0 || dstH <= 0 || img.empty() || img.width <= 0.0f || img.height <= 0.0f) return;

    float targetW = (dstW_ > 0.0f) ? dstW_ : static_cast<float>(dstW);
    float targetH = (dstH_ > 0.0f) ? dstH_ : static_cast<float>(dstH);
    float scaleX = targetW / img.width;
    float scaleY = targetH / img.height;
    float scale = cover ? std::max(scaleX, scaleY) : std::min(scaleX, scaleY);
    float tx = dstX + (cover ? (targetW - img.width * scale) * 0.5f : 0.0f);
    float ty = dstY + (cover ? (targetH - img.height * scale) * 0.5f : 0.0f);
    const float invScale = (scale > 1e-8f) ? (1.0f / scale) : 1.0f;

    thread_local static std::vector<Edge> sEdges;
    thread_local static std::vector<std::vector<Point2D>> sPolylines;
    thread_local static std::vector<float> sCovBuf;

    for (const auto& shape : img.shapes) {
        const bool hasFillGrad = shape.fillGradientIdx >= 0 &&
                                 static_cast<size_t>(shape.fillGradientIdx) < img.gradients.size();
        const bool hasStrokeGrad = shape.strokeGradientIdx >= 0 &&
                                   static_cast<size_t>(shape.strokeGradientIdx) < img.gradients.size();
        const bool hasFill = (shape.flags & kVectorHasFill) != 0 &&
                             (hasFillGrad || ((shape.fillColor >> 24) & 0xFF) > 0);
        const bool hasStroke = (shape.flags & kVectorHasStroke) != 0 && shape.strokeWidth > 0.0f &&
                               (hasStrokeGrad || ((shape.strokeColor >> 24) & 0xFF) > 0);
        if (!hasFill && !hasStroke) continue;

        const float pad = (hasStroke ? (shape.strokeWidth * scale * 0.5f) : 0.0f) + 1.5f;
        const int boxX = std::max(0, static_cast<int>(std::floor(tx + shape.minX * scale - pad)));
        const int boxY = std::max(0, static_cast<int>(std::floor(ty + shape.minY * scale - pad)));
        const int boxMaxX = std::min(dstW, static_cast<int>(std::ceil(tx + shape.maxX * scale + pad)));
        const int boxMaxY = std::min(dstH, static_cast<int>(std::ceil(ty + shape.maxY * scale + pad)));
        const int boxW = boxMaxX - boxX;
        const int boxH = boxMaxY - boxY;
        if (boxW <= 0 || boxH <= 0) continue;

        buildShapeGeometry(shape, tx, ty, scale, sEdges, sPolylines, hasStroke);
        const size_t pixCount = static_cast<size_t>(boxW * boxH);

        if (hasFill && !sEdges.empty()) {
            sCovBuf.assign(pixCount, 0.0f);
            rasterizeFillTight(sEdges, (shape.flags & kVectorEvenOddFill) != 0,
                               boxX, boxY, boxW, boxH, sCovBuf);
            if (hasFillGrad) {
                blendCoverageGradientIntoRgba(sCovBuf, img.gradients[static_cast<size_t>(shape.fillGradientIdx)],
                                              boxX, boxY, boxW, boxH, tx, ty, invScale,
                                              dstRgba, dstW, boxX, boxY);
            } else {
                blendCoverageIntoRgba(sCovBuf, shape.fillColor, boxW, boxH, dstRgba, dstW, boxX, boxY);
            }
        }

        if (hasStroke && !sPolylines.empty()) {
            sCovBuf.assign(pixCount, 0.0f);
            const uint8_t capStyle = static_cast<uint8_t>((shape.flags & kVectorCapMask) >> 3);
            rasterizeStrokeTight(sPolylines, shape.strokeWidth * scale * 0.5f, capStyle,
                                 boxX, boxY, boxW, boxH, sCovBuf);
            if (hasStrokeGrad) {
                blendCoverageGradientIntoRgba(sCovBuf, img.gradients[static_cast<size_t>(shape.strokeGradientIdx)],
                                              boxX, boxY, boxW, boxH, tx, ty, invScale,
                                              dstRgba, dstW, boxX, boxY);
            } else {
                blendCoverageIntoRgba(sCovBuf, shape.strokeColor, boxW, boxH, dstRgba, dstW, boxX, boxY);
            }
        }
    }
}

bool VectorMesh::parse(const uint8_t* data, size_t size, VectorMesh& out) {
    out = VectorMesh{};
    if (!data || size < 20) return false;
    if (std::memcmp(data, "EMSH", 4) != 0) return false;

    const uint16_t version = readU16(data + 4);
    if (version != 1 && version != 2 && version != 3) return false;
    // uint16_t flags = readU16(data + 6);
    out.width = readF32(data + 8);
    out.height = readF32(data + 12);
    const uint32_t cellCount = readU32(data + 16);

    size_t pos = 20;

    if (version == 2 || version == 3) {
        auto readVarU32 = [&](uint32_t& val) -> bool {
            uint32_t res = 0;
            uint32_t shift = 0;
            while (pos < size && shift < 35) {
                uint8_t b = data[pos++];
                res |= static_cast<uint32_t>(b & 0x7Fu) << shift;
                if ((b & 0x80u) == 0) {
                    val = res;
                    return true;
                }
                shift += 7;
            }
            return false;
        };
        auto unzigzag = [](uint32_t u) -> int32_t {
            return static_cast<int32_t>((u >> 1) ^ -static_cast<int32_t>(u & 1u));
        };

        if (cellCount > 4096 || pos + 2 > size) return false;
        const uint16_t paletteCount = readU16(data + pos);
        pos += 2;
        if (pos + static_cast<size_t>(paletteCount) * 4 > size) return false;
        std::vector<uint32_t> palette(paletteCount);
        for (uint16_t i = 0; i < paletteCount; ++i) {
            palette[i] = readU32(data + pos);
            pos += 4;
        }

        if (pos + 2 > size) return false;
        const uint16_t symbolCount = readU16(data + pos);
        pos += 2;

        struct SymVert {
            float x, y;
            uint8_t colorIdx;
        };
        struct SymbolDef {
            std::vector<SymVert> verts;
            std::vector<uint16_t> indices;
        };
        std::vector<SymbolDef> symbols(symbolCount);

        for (uint16_t s = 0; s < symbolCount; ++s) {
            if (version == 2) {
                if (pos + 22 > size) return false;
                const float sMinX = readF32(data + pos + 0);
                const float sMinY = readF32(data + pos + 4);
                const float sMaxX = readF32(data + pos + 8);
                const float sMaxY = readF32(data + pos + 12);
                const uint16_t vCount = readU16(data + pos + 16);
                const uint32_t iCount = readU32(data + pos + 18);
                pos += 22;

                const size_t vBytes = static_cast<size_t>(vCount) * 5;
                const size_t iBytes = static_cast<size_t>(iCount) * 2;
                if (pos + vBytes + iBytes > size) return false;

                auto& sym = symbols[s];
                sym.verts.resize(vCount);
                const float spanX = sMaxX - sMinX;
                const float spanY = sMaxY - sMinY;
                constexpr float kInv65535 = 1.0f / 65535.0f;
                for (uint16_t v = 0; v < vCount; ++v) {
                    const uint16_t qx = readU16(data + pos + 0);
                    const uint16_t qy = readU16(data + pos + 2);
                    const uint8_t cIdx = data[pos + 4];
                    pos += 5;
                    sym.verts[v] = {
                        sMinX + static_cast<float>(qx) * kInv65535 * spanX,
                        sMinY + static_cast<float>(qy) * kInv65535 * spanY,
                        cIdx
                    };
                }
                sym.indices.resize(iCount);
                for (uint32_t k = 0; k < iCount; ++k) {
                    sym.indices[k] = readU16(data + pos);
                    pos += 2;
                }
            } else {
                // Version 3: SoA + ZigZag Varint Delta Encoding
                if (pos + 24 > size) return false;
                const float sMinX = readF32(data + pos + 0);
                const float sMinY = readF32(data + pos + 4);
                const float sMaxX = readF32(data + pos + 8);
                const float sMaxY = readF32(data + pos + 12);
                const uint16_t vCount = readU16(data + pos + 16);
                const uint32_t iCount = readU32(data + pos + 18);
                const uint16_t qMax = readU16(data + pos + 22);
                pos += 24;

                auto& sym = symbols[s];
                sym.verts.resize(vCount);
                const float invQ = 1.0f / static_cast<float>(std::max<uint16_t>(1u, qMax));
                const float spanX = sMaxX - sMinX;
                const float spanY = sMaxY - sMinY;

                int32_t accX = 0;
                for (uint16_t v = 0; v < vCount; ++v) {
                    uint32_t zz = 0;
                    if (!readVarU32(zz)) return false;
                    accX += unzigzag(zz);
                    sym.verts[v].x = sMinX + static_cast<float>(accX) * invQ * spanX;
                }
                int32_t accY = 0;
                for (uint16_t v = 0; v < vCount; ++v) {
                    uint32_t zz = 0;
                    if (!readVarU32(zz)) return false;
                    accY += unzigzag(zz);
                    sym.verts[v].y = sMinY + static_cast<float>(accY) * invQ * spanY;
                }
                if (pos + vCount > size) return false;
                for (uint16_t v = 0; v < vCount; ++v) {
                    sym.verts[v].colorIdx = data[pos++];
                }
                sym.indices.resize(iCount);
                int32_t accI = 0;
                for (uint32_t k = 0; k < iCount; ++k) {
                    uint32_t zz = 0;
                    if (!readVarU32(zz)) return false;
                    accI += unzigzag(zz);
                    sym.indices[k] = static_cast<uint16_t>(accI);
                }
            }
        }

        out.cells.resize(cellCount);
        for (uint32_t c = 0; c < cellCount; ++c) {
            if (pos + 18 > size) return false;
            auto& cell = out.cells[c];
            cell.minX = readF32(data + pos + 0);
            cell.minY = readF32(data + pos + 4);
            cell.maxX = readF32(data + pos + 8);
            cell.maxY = readF32(data + pos + 12);
            const uint16_t instCount = readU16(data + pos + 16);
            pos += 18;
            if (pos + static_cast<size_t>(instCount) * 24 > size) return false;

            cell.firstIndex = static_cast<uint32_t>(out.indices.size());
            for (uint16_t inst = 0; inst < instCount; ++inst) {
                const uint16_t symIdx = readU16(data + pos + 0);
                const uint8_t colOverride = data[pos + 2];
                const uint8_t instFlags = data[pos + 3];
                const float tx = readF32(data + pos + 4);
                const float ty = readF32(data + pos + 8);
                const float sx = readF32(data + pos + 12);
                const float sy = readF32(data + pos + 16);
                const float rot = readF32(data + pos + 20);
                pos += 24;

                if (symIdx >= symbols.size()) continue;
                const auto& sym = symbols[symIdx];
                if (sym.verts.empty() || sym.indices.empty()) continue;

                const float fx = (instFlags & 1u) ? -sx : sx;
                const float fy = (instFlags & 2u) ? -sy : sy;
                const float angle = (instFlags & 4u) ? (rot + 3.14159265358979323846f) : rot;
                const float ca = std::cos(angle);
                const float sa = std::sin(angle);
                const uint32_t overrideRgba = (colOverride < palette.size()) ? palette[colOverride] : 0xFF000000u;

                const uint32_t baseVert = static_cast<uint32_t>(out.vertices.size());
                out.vertices.reserve(out.vertices.size() + sym.verts.size());
                for (const auto& sv : sym.verts) {
                    const float lx = sv.x * fx;
                    const float ly = sv.y * fy;
                    const float wx = lx * ca - ly * sa + tx;
                    const float wy = lx * sa + ly * ca + ty;
                    uint32_t rgba = overrideRgba;
                    if (sv.colorIdx != 0xFFu && sv.colorIdx < palette.size()) {
                        rgba = palette[sv.colorIdx];
                    }
                    out.vertices.push_back({ wx, wy, rgba });
                }
                out.indices.reserve(out.indices.size() + sym.indices.size());
                for (uint16_t idx : sym.indices) {
                    if (idx < sym.verts.size()) {
                        out.indices.push_back(baseVert + static_cast<uint32_t>(idx));
                    }
                }
            }
            cell.indexCount = static_cast<uint32_t>(out.indices.size()) - cell.firstIndex;
        }
        return !out.vertices.empty() && !out.indices.empty();
    }

    if (cellCount > 4096 || pos + static_cast<size_t>(cellCount) * 24 > size) return false;
    out.cells.resize(cellCount);
    for (uint32_t i = 0; i < cellCount; ++i) {
        auto& c = out.cells[i];
        c.minX = readF32(data + pos + 0);
        c.minY = readF32(data + pos + 4);
        c.maxX = readF32(data + pos + 8);
        c.maxY = readF32(data + pos + 12);
        c.firstIndex = readU32(data + pos + 16);
        c.indexCount = readU32(data + pos + 20);
        pos += 24;
    }

    if (pos + 4 > size) return false;
    const uint32_t vertCount = readU32(data + pos);
    pos += 4;
    const size_t vertBytes = static_cast<size_t>(vertCount) * 12;
    if (pos + vertBytes > size) return false;
    out.vertices.resize(vertCount);
    static_assert(sizeof(VectorMeshVertex) == 12, "VectorMeshVertex must be tightly packed 12 bytes");
    if (vertBytes > 0) {
        std::memcpy(out.vertices.data(), data + pos, vertBytes);
    }
    pos += vertBytes;

    if (pos + 4 > size) return false;
    const uint32_t idxCount = readU32(data + pos);
    pos += 4;
    const size_t idxBytes = static_cast<size_t>(idxCount) * 4;
    if (pos + idxBytes > size) return false;
    out.indices.resize(idxCount);
    if (idxBytes > 0) {
        std::memcpy(out.indices.data(), data + pos, idxBytes);
    }

    // Validate cell index ranges
    for (const auto& c : out.cells) {
        if (static_cast<uint64_t>(c.firstIndex) + static_cast<uint64_t>(c.indexCount) > idxCount) {
            out = VectorMesh{};
            return false;
        }
    }
    return !out.vertices.empty() && !out.indices.empty();
}

bool VectorMesh::parseAuto(const uint8_t* data, size_t size, VectorMesh& out) {
    if (!data || size < 4) return false;
    if (std::memcmp(data, "EMSH", 4) == 0) {
        return parse(data, size, out);
    }
    int outLen = 0;
    char* inflated = stbi_zlib_decode_malloc(reinterpret_cast<const char*>(data), static_cast<int>(size), &outLen);
    if (!inflated) {
        inflated = stbi_zlib_decode_noheader_malloc(reinterpret_cast<const char*>(data), static_cast<int>(size), &outLen);
    }
    if (!inflated || outLen <= 0) {
        if (inflated) std::free(inflated);
        return false;
    }
    bool ok = parse(reinterpret_cast<const uint8_t*>(inflated), static_cast<size_t>(outLen), out);
    std::free(inflated);
    return ok;
}

bool VectorMeshSymbolLibrary::parse(const uint8_t* data, size_t size, VectorMeshSymbolLibrary& out) {
    out = VectorMeshSymbolLibrary{};
    if (!data || size < 20) return false;
    if (std::memcmp(data, "EMSH", 4) != 0) return false;

    const uint16_t version = readU16(data + 4);
    if (version != 2 && version != 3) return false;
    out.width = readF32(data + 8);
    out.height = readF32(data + 12);
    // cellCount at data + 16 may be 0 for pure symbol-library blobs

    size_t pos = 20;
    auto readVarU32 = [&](uint32_t& val) -> bool {
        uint32_t res = 0;
        uint32_t shift = 0;
        while (pos < size && shift < 35) {
            uint8_t b = data[pos++];
            res |= static_cast<uint32_t>(b & 0x7Fu) << shift;
            if ((b & 0x80u) == 0) {
                val = res;
                return true;
            }
            shift += 7;
        }
        return false;
    };
    auto unzigzag = [](uint32_t u) -> int32_t {
        return static_cast<int32_t>((u >> 1) ^ -static_cast<int32_t>(u & 1u));
    };

    if (pos + 2 > size) return false;
    const uint16_t paletteCount = readU16(data + pos);
    pos += 2;
    if (pos + static_cast<size_t>(paletteCount) * 4 > size) return false;
    out.palette.resize(paletteCount);
    for (uint16_t i = 0; i < paletteCount; ++i) {
        out.palette[i] = readU32(data + pos);
        pos += 4;
    }

    if (pos + 2 > size) return false;
    const uint16_t symbolCount = readU16(data + pos);
    pos += 2;
    out.symbols.resize(symbolCount);

    for (uint16_t s = 0; s < symbolCount; ++s) {
        if (version == 2) {
            if (pos + 22 > size) return false;
            const float sMinX = readF32(data + pos + 0);
            const float sMinY = readF32(data + pos + 4);
            const float sMaxX = readF32(data + pos + 8);
            const float sMaxY = readF32(data + pos + 12);
            const uint16_t vCount = readU16(data + pos + 16);
            const uint32_t iCount = readU32(data + pos + 18);
            pos += 22;

            const size_t vBytes = static_cast<size_t>(vCount) * 5;
            const size_t iBytes = static_cast<size_t>(iCount) * 2;
            if (pos + vBytes + iBytes > size) return false;

            auto& sym = out.symbols[s];
            sym.verts.resize(vCount);
            const float spanX = sMaxX - sMinX;
            const float spanY = sMaxY - sMinY;
            constexpr float kInv65535 = 1.0f / 65535.0f;
            for (uint16_t v = 0; v < vCount; ++v) {
                const uint16_t qx = readU16(data + pos + 0);
                const uint16_t qy = readU16(data + pos + 2);
                const uint8_t cIdx = data[pos + 4];
                pos += 5;
                sym.verts[v] = {
                    sMinX + static_cast<float>(qx) * kInv65535 * spanX,
                    sMinY + static_cast<float>(qy) * kInv65535 * spanY,
                    cIdx
                };
            }
            sym.indices.resize(iCount);
            for (uint32_t k = 0; k < iCount; ++k) {
                sym.indices[k] = readU16(data + pos);
                pos += 2;
            }
        } else {
            // Version 3: SoA + ZigZag Varint Delta Encoding
            if (pos + 24 > size) return false;
            const float sMinX = readF32(data + pos + 0);
            const float sMinY = readF32(data + pos + 4);
            const float sMaxX = readF32(data + pos + 8);
            const float sMaxY = readF32(data + pos + 12);
            const uint16_t vCount = readU16(data + pos + 16);
            const uint32_t iCount = readU32(data + pos + 18);
            const uint16_t qMax = readU16(data + pos + 22);
            pos += 24;

            auto& sym = out.symbols[s];
            sym.verts.resize(vCount);
            const float invQ = 1.0f / static_cast<float>(std::max<uint16_t>(1u, qMax));
            const float spanX = sMaxX - sMinX;
            const float spanY = sMaxY - sMinY;

            int32_t accX = 0;
            for (uint16_t v = 0; v < vCount; ++v) {
                uint32_t zz = 0;
                if (!readVarU32(zz)) return false;
                accX += unzigzag(zz);
                sym.verts[v].x = sMinX + static_cast<float>(accX) * invQ * spanX;
            }
            int32_t accY = 0;
            for (uint16_t v = 0; v < vCount; ++v) {
                uint32_t zz = 0;
                if (!readVarU32(zz)) return false;
                accY += unzigzag(zz);
                sym.verts[v].y = sMinY + static_cast<float>(accY) * invQ * spanY;
            }
            if (pos + vCount > size) return false;
            for (uint16_t v = 0; v < vCount; ++v) {
                sym.verts[v].colorIdx = data[pos++];
            }
            sym.indices.resize(iCount);
            int32_t accI = 0;
            for (uint32_t k = 0; k < iCount; ++k) {
                uint32_t zz = 0;
                if (!readVarU32(zz)) return false;
                accI += unzigzag(zz);
                sym.indices[k] = static_cast<uint16_t>(accI);
            }
        }
    }
    return !out.symbols.empty();
}

bool VectorMeshSymbolLibrary::parseAuto(const uint8_t* data, size_t size, VectorMeshSymbolLibrary& out) {
    if (!data || size < 4) return false;
    if (std::memcmp(data, "EMSH", 4) == 0) {
        return parse(data, size, out);
    }
    int outLen = 0;
    char* inflated = stbi_zlib_decode_malloc(reinterpret_cast<const char*>(data), static_cast<int>(size), &outLen);
    if (!inflated) {
        inflated = stbi_zlib_decode_noheader_malloc(reinterpret_cast<const char*>(data), static_cast<int>(size), &outLen);
    }
    if (!inflated || outLen <= 0) {
        if (inflated) std::free(inflated);
        return false;
    }
    bool ok = parse(reinterpret_cast<const uint8_t*>(inflated), static_cast<size_t>(outLen), out);
    std::free(inflated);
    return ok;
}

bool VectorMeshSymbolLibrary::assemble(
    const std::vector<VectorMeshDynamicCell>& dynCells,
    VectorMesh& out,
    const std::vector<std::pair<uint8_t, uint32_t>>& deckPaletteOverrides
) const {
    out = VectorMesh{};
    if (symbols.empty() || dynCells.empty()) return false;

    out.width = width;
    out.height = height;

    // Build deck-level base palette with optional overrides
    std::vector<uint32_t> deckPalette = palette;
    for (const auto& [slot, rgba] : deckPaletteOverrides) {
        if (slot == 0xFFu) continue;
        if (slot >= deckPalette.size()) deckPalette.resize(static_cast<size_t>(slot) + 1u, 0xFF000000u);
        deckPalette[slot] = rgba;
    }

    out.cells.resize(dynCells.size());
    std::vector<uint32_t> cellPalette;
    for (size_t c = 0; c < dynCells.size(); ++c) {
        const auto& dc = dynCells[c];
        auto& cell = out.cells[c];
        cell.minX = dc.minX;
        cell.minY = dc.minY;
        cell.maxX = dc.maxX;
        cell.maxY = dc.maxY;
        cell.firstIndex = static_cast<uint32_t>(out.indices.size());

        // Apply per-cell semantic palette overrides (skin/hair/lip/suit accents)
        const std::vector<uint32_t>* activePal = &deckPalette;
        if (!dc.paletteOverrides.empty()) {
            cellPalette = deckPalette;
            for (const auto& [slot, rgba] : dc.paletteOverrides) {
                if (slot == 0xFFu) continue;
                if (slot >= cellPalette.size()) cellPalette.resize(static_cast<size_t>(slot) + 1u, 0xFF000000u);
                cellPalette[slot] = rgba;
            }
            activePal = &cellPalette;
        }

        for (const auto& inst : dc.instances) {
            if (inst.symIdx >= symbols.size()) continue;
            const auto& sym = symbols[inst.symIdx];
            if (sym.verts.empty() || sym.indices.empty()) continue;

            const float fx = (inst.instFlags & 1u) ? -inst.sx : inst.sx;
            const float fy = (inst.instFlags & 2u) ? -inst.sy : inst.sy;
            const float angle = (inst.instFlags & 4u) ? (inst.rot + 3.14159265358979323846f) : inst.rot;
            const float ca = std::cos(angle);
            const float sa = std::sin(angle);
            const uint32_t overrideRgba = (inst.colOverride < activePal->size())
                ? (*activePal)[inst.colOverride]
                : 0xFF000000u;

            const uint32_t baseVert = static_cast<uint32_t>(out.vertices.size());
            out.vertices.reserve(out.vertices.size() + sym.verts.size());
            for (const auto& sv : sym.verts) {
                const float lx = sv.x * fx;
                const float ly = sv.y * fy;
                const float wx = lx * ca - ly * sa + inst.tx;
                const float wy = lx * sa + ly * ca + inst.ty;
                uint32_t rgba = overrideRgba;
                if (sv.colorIdx != 0xFFu && sv.colorIdx < activePal->size()) {
                    rgba = (*activePal)[sv.colorIdx];
                }
                out.vertices.push_back({ wx, wy, rgba });
            }
            out.indices.reserve(out.indices.size() + sym.indices.size());
            for (uint16_t idx : sym.indices) {
                if (idx < sym.verts.size()) {
                    out.indices.push_back(baseVert + static_cast<uint32_t>(idx));
                }
            }
        }
        cell.indexCount = static_cast<uint32_t>(out.indices.size()) - cell.firstIndex;
    }
    return !out.vertices.empty() && !out.indices.empty();
}

void VectorMesh::rasterizeCellToRgba(size_t cellIndex, uint8_t* dstRgba, int dstW, int dstH) const {
    if (!dstRgba || dstW <= 0 || dstH <= 0 || cellIndex >= cells.size()) return;
    const auto& cell = cells[cellIndex];
    const float cw = cell.maxX - cell.minX;
    const float ch = cell.maxY - cell.minY;
    if (cw <= 1e-4f || ch <= 1e-4f || cell.indexCount < 3) return;

    // 2x2 SSAA into a thread-local supersampled buffer (zero internal triangle seam artifacts,
    // matching the visual smoothness of the WebGPU 4x MSAA bake on WebGL2 / CPU fallback).
    const int ssW = dstW * 2;
    const int ssH = dstH * 2;
    thread_local static std::vector<uint8_t> sSsBuf;
    const size_t ssBytes = static_cast<size_t>(ssW) * static_cast<size_t>(ssH) * 4u;
    if (sSsBuf.size() < ssBytes) sSsBuf.resize(ssBytes);
    std::memset(sSsBuf.data(), 0, ssBytes);

    const float sx = static_cast<float>(ssW) / cw;
    const float sy = static_cast<float>(ssH) / ch;

    const size_t endIdx = std::min(indices.size(), static_cast<size_t>(cell.firstIndex) + static_cast<size_t>(cell.indexCount));
    for (size_t i = cell.firstIndex; i + 2 < endIdx; i += 3) {
        const uint32_t i0 = indices[i + 0];
        const uint32_t i1 = indices[i + 1];
        const uint32_t i2 = indices[i + 2];
        if (i0 >= vertices.size() || i1 >= vertices.size() || i2 >= vertices.size()) continue;

        const auto& v0 = vertices[i0];
        const auto& v1 = vertices[i1];
        const auto& v2 = vertices[i2];

        const float x0 = (v0.x - cell.minX) * sx;
        const float y0 = (v0.y - cell.minY) * sy;
        const float x1 = (v1.x - cell.minX) * sx;
        const float y1 = (v1.y - cell.minY) * sy;
        const float x2 = (v2.x - cell.minX) * sx;
        const float y2 = (v2.y - cell.minY) * sy;

        const float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
        if (std::abs(area) < 1e-5f) continue;
        const float invArea = 1.0f / area;

        const int minX = std::max(0, static_cast<int>(std::floor(std::min({x0, x1, x2}))));
        const int maxX = std::min(ssW - 1, static_cast<int>(std::ceil(std::max({x0, x1, x2}))));
        const int minY = std::max(0, static_cast<int>(std::floor(std::min({y0, y1, y2}))));
        const int maxY = std::min(ssH - 1, static_cast<int>(std::ceil(std::max({y0, y1, y2}))));

        const bool isFlat = (v0.rgba == v1.rgba && v0.rgba == v2.rgba);
        const float r0 = static_cast<float>(v0.rgba & 0xFFu);
        const float g0 = static_cast<float>((v0.rgba >> 8) & 0xFFu);
        const float b0 = static_cast<float>((v0.rgba >> 16) & 0xFFu);
        const float a0 = static_cast<float>((v0.rgba >> 24) & 0xFFu);
        const float r1 = static_cast<float>(v1.rgba & 0xFFu);
        const float g1 = static_cast<float>((v1.rgba >> 8) & 0xFFu);
        const float b1 = static_cast<float>((v1.rgba >> 16) & 0xFFu);
        const float a1 = static_cast<float>((v1.rgba >> 24) & 0xFFu);
        const float r2 = static_cast<float>(v2.rgba & 0xFFu);
        const float g2 = static_cast<float>((v2.rgba >> 8) & 0xFFu);
        const float b2 = static_cast<float>((v2.rgba >> 16) & 0xFFu);
        const float a2 = static_cast<float>((v2.rgba >> 24) & 0xFFu);
        if (a0 == 0.0f && a1 == 0.0f && a2 == 0.0f) continue;

        for (int py = minY; py <= maxY; ++py) {
            const float fy = static_cast<float>(py) + 0.5f;
            for (int px = minX; px <= maxX; ++px) {
                const float fx = static_cast<float>(px) + 0.5f;
                const float w0 = ((x1 - fx) * (y2 - fy) - (y1 - fy) * (x2 - fx)) * invArea;
                const float w1 = ((x2 - fx) * (y0 - fy) - (y2 - fy) * (x0 - fx)) * invArea;
                const float w2 = 1.0f - w0 - w1;
                if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {
                    const float sr = isFlat ? r0 : (w0 * r0 + w1 * r1 + w2 * r2);
                    const float sg = isFlat ? g0 : (w0 * g0 + w1 * g1 + w2 * g2);
                    const float sb = isFlat ? b0 : (w0 * b0 + w1 * b1 + w2 * b2);
                    const float sa = isFlat ? a0 : (w0 * a0 + w1 * a1 + w2 * a2);
                    if (sa <= 0.5f) continue;
                    uint8_t* dst = &sSsBuf[(static_cast<size_t>(py * ssW + px)) * 4u];
                    if (sa >= 254.5f) {
                        dst[0] = static_cast<uint8_t>(std::clamp(sr + 0.5f, 0.0f, 255.0f));
                        dst[1] = static_cast<uint8_t>(std::clamp(sg + 0.5f, 0.0f, 255.0f));
                        dst[2] = static_cast<uint8_t>(std::clamp(sb + 0.5f, 0.0f, 255.0f));
                        dst[3] = 255;
                    } else {
                        const float af = sa / 255.0f;
                        const float da = static_cast<float>(dst[3]) / 255.0f;
                        const float outA = af + da * (1.0f - af);
                        if (outA > 1e-4f) {
                            const float invOutA = 1.0f / outA;
                            dst[0] = static_cast<uint8_t>(std::clamp((sr * af + dst[0] * da * (1.0f - af)) * invOutA, 0.0f, 255.0f));
                            dst[1] = static_cast<uint8_t>(std::clamp((sg * af + dst[1] * da * (1.0f - af)) * invOutA, 0.0f, 255.0f));
                            dst[2] = static_cast<uint8_t>(std::clamp((sb * af + dst[2] * da * (1.0f - af)) * invOutA, 0.0f, 255.0f));
                            dst[3] = static_cast<uint8_t>(std::clamp(outA * 255.0f, 0.0f, 255.0f));
                        }
                    }
                }
            }
        }
    }

    // Premultiplied-alpha 2x2 box resolve to dstRgba (straight alpha)
    for (int y = 0; y < dstH; ++y) {
        const size_t row0 = static_cast<size_t>(y * 2) * static_cast<size_t>(ssW) * 4u;
        const size_t row1 = row0 + static_cast<size_t>(ssW) * 4u;
        uint8_t* outRow = &dstRgba[static_cast<size_t>(y) * static_cast<size_t>(dstW) * 4u];
        for (int x = 0; x < dstW; ++x) {
            const size_t o = static_cast<size_t>(x * 2) * 4u;
            const uint8_t* p00 = &sSsBuf[row0 + o];
            const uint8_t* p10 = &sSsBuf[row0 + o + 4u];
            const uint8_t* p01 = &sSsBuf[row1 + o];
            const uint8_t* p11 = &sSsBuf[row1 + o + 4u];
            const uint32_t aSum = static_cast<uint32_t>(p00[3]) + p10[3] + p01[3] + p11[3];
            uint8_t* dst = &outRow[static_cast<size_t>(x) * 4u];
            if (aSum == 0u) {
                dst[0] = dst[1] = dst[2] = dst[3] = 0;
            } else {
                const uint32_t rSum = static_cast<uint32_t>(p00[0]) * p00[3] + static_cast<uint32_t>(p10[0]) * p10[3] +
                                      static_cast<uint32_t>(p01[0]) * p01[3] + static_cast<uint32_t>(p11[0]) * p11[3];
                const uint32_t gSum = static_cast<uint32_t>(p00[1]) * p00[3] + static_cast<uint32_t>(p10[1]) * p10[3] +
                                      static_cast<uint32_t>(p01[1]) * p01[3] + static_cast<uint32_t>(p11[1]) * p11[3];
                const uint32_t bSum = static_cast<uint32_t>(p00[2]) * p00[3] + static_cast<uint32_t>(p10[2]) * p10[3] +
                                      static_cast<uint32_t>(p01[2]) * p01[3] + static_cast<uint32_t>(p11[2]) * p11[3];
                dst[0] = static_cast<uint8_t>((rSum + (aSum >> 1)) / aSum);
                dst[1] = static_cast<uint8_t>((gSum + (aSum >> 1)) / aSum);
                dst[2] = static_cast<uint8_t>((bSum + (aSum >> 1)) / aSum);
                dst[3] = static_cast<uint8_t>((aSum + 2u) >> 2);
            }
        }
    }
}

namespace {

struct SvgMat2D {
    float a{1.0f}, b{0.0f}, c{0.0f}, d{1.0f}, e{0.0f}, f{0.0f};
};

struct SvgStyleState {
    std::string fill;
    std::string stroke;
    float strokeWidth{1.0f};
    std::string strokeLinecap;
    float opacity{1.0f};
};

inline SvgMat2D mulSvgMat(const SvgMat2D& m1, const SvgMat2D& m2) noexcept {
    return {
        m1.a * m2.a + m1.c * m2.b,
        m1.b * m2.a + m1.d * m2.b,
        m1.a * m2.c + m1.c * m2.d,
        m1.b * m2.c + m1.d * m2.d,
        m1.a * m2.e + m1.c * m2.f + m1.e,
        m1.b * m2.e + m1.d * m2.f + m1.f
    };
}

inline void applySvgMat(const SvgMat2D& m, float x, float y, float& ox, float& oy) noexcept {
    ox = m.a * x + m.c * y + m.e;
    oy = m.b * x + m.d * y + m.f;
}

std::string extractSvgAttr(const std::string& tag, const char* attrName) {
    const size_t nameLen = std::strlen(attrName);
    size_t pos = 0;
    while ((pos = tag.find(attrName, pos)) != std::string::npos) {
        if (pos > 0) {
            char prev = tag[pos - 1];
            if (std::isalnum(static_cast<unsigned char>(prev)) || prev == '-' || prev == '_') {
                pos += nameLen;
                continue;
            }
        }
        size_t i = pos + nameLen;
        while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) ++i;
        if (i >= tag.size() || tag[i] != '=') { pos += nameLen; continue; }
        ++i;
        while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) ++i;
        if (i >= tag.size() || (tag[i] != '\'' && tag[i] != '"')) { pos += nameLen; continue; }
        char quote = tag[i++];
        size_t end = tag.find(quote, i);
        if (end == std::string::npos) return "";
        return tag.substr(i, end - i);
    }
    return "";
}

std::vector<float> parseSvgFloats(const std::string& s) {
    std::vector<float> out;
    const char* p = s.c_str();
    while (*p) {
        while (*p && !std::isdigit(static_cast<unsigned char>(*p)) && *p != '-' && *p != '+' && *p != '.') ++p;
        if (!*p) break;
        char* end = nullptr;
        float v = std::strtof(p, &end);
        if (end == p) { ++p; continue; }
        out.push_back(v);
        p = end;
    }
    return out;
}

SvgMat2D parseSvgTransformAttr(const std::string& tStr) {
    constexpr float kSvgPi = 3.14159265358979323846f;
    SvgMat2D cur{};
    if (tStr.empty()) return cur;
    size_t pos = 0;
    while (pos < tStr.size()) {
        while (pos < tStr.size() && !std::isalpha(static_cast<unsigned char>(tStr[pos]))) ++pos;
        if (pos >= tStr.size()) break;
        size_t nameStart = pos;
        while (pos < tStr.size() && std::isalpha(static_cast<unsigned char>(tStr[pos]))) ++pos;
        std::string kind = tStr.substr(nameStart, pos - nameStart);
        size_t lp = tStr.find('(', pos);
        if (lp == std::string::npos) break;
        size_t rp = tStr.find(')', lp);
        if (rp == std::string::npos) break;
        auto nums = parseSvgFloats(tStr.substr(lp + 1, rp - lp - 1));
        pos = rp + 1;

        SvgMat2D t{};
        if (kind == "matrix" && nums.size() >= 6) {
            t = { nums[0], nums[1], nums[2], nums[3], nums[4], nums[5] };
        } else if (kind == "translate" && !nums.empty()) {
            t.e = nums[0];
            t.f = (nums.size() >= 2) ? nums[1] : 0.0f;
        } else if (kind == "scale" && !nums.empty()) {
            t.a = nums[0];
            t.d = (nums.size() >= 2) ? nums[1] : nums[0];
        } else if (kind == "rotate" && !nums.empty()) {
            float rad = nums[0] * (kSvgPi / 180.0f);
            float ca = std::cos(rad), sa = std::sin(rad);
            if (nums.size() >= 3) {
                float cx = nums[1], cy = nums[2];
                t = mulSvgMat({1, 0, 0, 1, cx, cy}, mulSvgMat({ca, sa, -sa, ca, 0, 0}, {1, 0, 0, 1, -cx, -cy}));
            } else {
                t = { ca, sa, -sa, ca, 0.0f, 0.0f };
            }
        }
        cur = mulSvgMat(cur, t);
    }
    return cur;
}

bool parseSvgColorStr(const std::string& s, float opacityMul, uint32_t& outArgb) {
    if (s.empty() || s == "none" || s == "transparent") return false;
    uint8_t r = 0, g = 0, b = 0, a = 255;
    if (s[0] == '#') {
        if (s.size() == 7) {
            uint32_t v = static_cast<uint32_t>(std::strtoul(s.c_str() + 1, nullptr, 16));
            r = static_cast<uint8_t>((v >> 16) & 0xFF);
            g = static_cast<uint8_t>((v >> 8) & 0xFF);
            b = static_cast<uint8_t>(v & 0xFF);
        } else if (s.size() == 4) {
            auto hexNib = [](char c) -> uint8_t {
                if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
                if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
                if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
                return 0;
            };
            r = static_cast<uint8_t>(hexNib(s[1]) * 17);
            g = static_cast<uint8_t>(hexNib(s[2]) * 17);
            b = static_cast<uint8_t>(hexNib(s[3]) * 17);
        } else {
            return false;
        }
    } else if (s.rfind("rgba(", 0) == 0 || s.rfind("rgb(", 0) == 0) {
        auto nums = parseSvgFloats(s);
        if (nums.size() < 3) return false;
        r = static_cast<uint8_t>(std::clamp(nums[0], 0.0f, 255.0f));
        g = static_cast<uint8_t>(std::clamp(nums[1], 0.0f, 255.0f));
        b = static_cast<uint8_t>(std::clamp(nums[2], 0.0f, 255.0f));
        if (nums.size() >= 4) {
            a = static_cast<uint8_t>(std::clamp(nums[3] * 255.0f, 0.0f, 255.0f));
        }
    } else if (s == "black") {
        r = g = b = 0;
    } else if (s == "white" || s == "currentColor" || s == "currentcolor") {
        r = g = b = 255;
    } else {
        return false;
    }
    a = static_cast<uint8_t>(std::clamp(static_cast<float>(a) * opacityMul, 0.0f, 255.0f));
    if (a == 0) return false;
    outArgb = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) |
              (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
    return true;
}

void appendSvgArcCubics(VectorPath& cur,
                        float x0, float y0,
                        float rx, float ry,
                        float xAxisRotDeg,
                        int largeArcFlag, int sweepFlag,
                        float x, float y) {
    constexpr float kSvgPi = 3.14159265358979323846f;
    if (std::abs(x - x0) < 1e-6f && std::abs(y - y0) < 1e-6f) return;
    rx = std::abs(rx);
    ry = std::abs(ry);
    if (rx < 1e-6f || ry < 1e-6f) {
        cur.verbs.push_back({ VectorVerbType::LineTo, x, y, 0, 0, 0, 0 });
        return;
    }

    const float phi = xAxisRotDeg * (kSvgPi / 180.0f);
    const float cosPhi = std::cos(phi);
    const float sinPhi = std::sin(phi);

    const float dx2 = (x0 - x) * 0.5f;
    const float dy2 = (y0 - y) * 0.5f;
    const float x1p = cosPhi * dx2 + sinPhi * dy2;
    const float y1p = -sinPhi * dx2 + cosPhi * dy2;

    float rxSq = rx * rx;
    float rySq = ry * ry;
    const float x1pSq = x1p * x1p;
    const float y1pSq = y1p * y1p;

    const float lambda = x1pSq / rxSq + y1pSq / rySq;
    if (lambda > 1.0f) {
        const float s = std::sqrt(lambda);
        rx *= s;
        ry *= s;
        rxSq = rx * rx;
        rySq = ry * ry;
    }

    const float num = std::max(0.0f, rxSq * rySq - rxSq * y1pSq - rySq * x1pSq);
    const float den = std::max(1e-12f, rxSq * y1pSq + rySq * x1pSq);
    const float sign = (largeArcFlag == sweepFlag) ? -1.0f : 1.0f;
    const float coef = sign * std::sqrt(num / den);
    const float cxp = coef * (rx * y1p / ry);
    const float cyp = coef * (-ry * x1p / rx);

    const float ux = (x1p - cxp) / rx;
    const float uy = (y1p - cyp) / ry;
    const float vx = (-x1p - cxp) / rx;
    const float vy = (-y1p - cyp) / ry;

    const float theta1 = std::atan2(uy, ux);
    float dTheta = std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
    if (!sweepFlag && dTheta > 0.0f) dTheta -= 2.0f * kSvgPi;
    else if (sweepFlag && dTheta < 0.0f) dTheta += 2.0f * kSvgPi;

    const int nSegs = std::max(1, static_cast<int>(std::ceil(std::abs(dTheta) / (kSvgPi * 0.5f))));
    const float delta = dTheta / static_cast<float>(nSegs);
    const float alpha = (4.0f / 3.0f) * std::tan(delta * 0.25f);
    const float mx = (x0 + x) * 0.5f;
    const float my = (y0 + y) * 0.5f;

    auto mapPt = [&](float px, float py, float& ox, float& oy) {
        const float ex = rx * px + cxp;
        const float ey = ry * py + cyp;
        ox = cosPhi * ex - sinPhi * ey + mx;
        oy = sinPhi * ex + cosPhi * ey + my;
    };

    for (int i = 0; i < nSegs; ++i) {
        const float t1 = theta1 + static_cast<float>(i) * delta;
        const float t2 = t1 + delta;
        const float cos1 = std::cos(t1), sin1 = std::sin(t1);
        const float cos2 = std::cos(t2), sin2 = std::sin(t2);

        float c1x, c1y, c2x, c2y, p2x, p2y;
        mapPt(cos1 - alpha * sin1, sin1 + alpha * cos1, c1x, c1y);
        mapPt(cos2 + alpha * sin2, sin2 - alpha * cos2, c2x, c2y);
        if (i + 1 == nSegs) {
            p2x = x;
            p2y = y;
        } else {
            mapPt(cos2, sin2, p2x, p2y);
        }
        cur.verbs.push_back({ VectorVerbType::CubicTo, c1x, c1y, c2x, c2y, p2x, p2y });
    }
}

void parseVectorPathD(const std::string& d, std::vector<VectorPath>& outPaths) {
    const char* p = d.c_str();
    auto skipSep = [&]() {
        while (*p && (std::isspace(static_cast<unsigned char>(*p)) || *p == ',')) ++p;
    };
    auto nextFloat = [&](float& v) -> bool {
        skipSep();
        if (!*p) return false;
        if (!std::isdigit(static_cast<unsigned char>(*p)) && *p != '-' && *p != '+' && *p != '.') return false;
        char* end = nullptr;
        v = std::strtof(p, &end);
        if (end == p) return false;
        p = end;
        return true;
    };
    auto nextFlag = [&](int& f) -> bool {
        skipSep();
        if (*p == '0' || *p == '1') {
            f = (*p - '0');
            ++p;
            return true;
        }
        return false;
    };

    VectorPath cur;
    float cx = 0.0f, cy = 0.0f, sx = 0.0f, sy = 0.0f;
    float lastCtrlX = 0.0f, lastCtrlY = 0.0f;
    char cmd = 0, prevCmd = 0;

    auto flush = [&]() {
        if (!cur.verbs.empty()) {
            outPaths.push_back(std::move(cur));
            cur = VectorPath{};
        }
    };

    while (*p) {
        skipSep();
        if (!*p) break;
        if (std::isalpha(static_cast<unsigned char>(*p))) {
            cmd = *p++;
        } else if (!cmd) {
            ++p;
            continue;
        }
        bool rel = std::islower(static_cast<unsigned char>(cmd)) != 0;
        char up = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd)));

        if (up == 'Z') {
            cur.closed = true;
            cx = sx; cy = sy;
            flush();
            prevCmd = up;
            cmd = 0;
        } else if (up == 'M') {
            float x, y;
            if (!nextFloat(x) || !nextFloat(y)) break;
            if (rel) { x += cx; y += cy; }
            flush();
            cur.verbs.push_back({ VectorVerbType::MoveTo, x, y, 0, 0, 0, 0 });
            cx = sx = x; cy = sy = y;
            prevCmd = up;
            cmd = rel ? 'l' : 'L';
        } else if (up == 'L') {
            float x, y;
            if (!nextFloat(x) || !nextFloat(y)) break;
            if (rel) { x += cx; y += cy; }
            cur.verbs.push_back({ VectorVerbType::LineTo, x, y, 0, 0, 0, 0 });
            cx = x; cy = y;
            prevCmd = up;
        } else if (up == 'H') {
            float x;
            if (!nextFloat(x)) break;
            if (rel) x += cx;
            cur.verbs.push_back({ VectorVerbType::LineTo, x, cy, 0, 0, 0, 0 });
            cx = x;
            prevCmd = up;
        } else if (up == 'V') {
            float y;
            if (!nextFloat(y)) break;
            if (rel) y += cy;
            cur.verbs.push_back({ VectorVerbType::LineTo, cx, y, 0, 0, 0, 0 });
            cy = y;
            prevCmd = up;
        } else if (up == 'C') {
            float x1, y1, x2, y2, x, y;
            if (!nextFloat(x1) || !nextFloat(y1) || !nextFloat(x2) || !nextFloat(y2) || !nextFloat(x) || !nextFloat(y)) break;
            if (rel) { x1 += cx; y1 += cy; x2 += cx; y2 += cy; x += cx; y += cy; }
            cur.verbs.push_back({ VectorVerbType::CubicTo, x1, y1, x2, y2, x, y });
            lastCtrlX = x2; lastCtrlY = y2;
            cx = x; cy = y;
            prevCmd = up;
        } else if (up == 'S') {
            float x2, y2, x, y;
            if (!nextFloat(x2) || !nextFloat(y2) || !nextFloat(x) || !nextFloat(y)) break;
            if (rel) { x2 += cx; y2 += cy; x += cx; y += cy; }
            float x1 = (prevCmd == 'C' || prevCmd == 'S') ? (2.0f * cx - lastCtrlX) : cx;
            float y1 = (prevCmd == 'C' || prevCmd == 'S') ? (2.0f * cy - lastCtrlY) : cy;
            cur.verbs.push_back({ VectorVerbType::CubicTo, x1, y1, x2, y2, x, y });
            lastCtrlX = x2; lastCtrlY = y2;
            cx = x; cy = y;
            prevCmd = up;
        } else if (up == 'Q') {
            float qx, qy, x, y;
            if (!nextFloat(qx) || !nextFloat(qy) || !nextFloat(x) || !nextFloat(y)) break;
            if (rel) { qx += cx; qy += cy; x += cx; y += cy; }
            float c1x = cx + (2.0f / 3.0f) * (qx - cx);
            float c1y = cy + (2.0f / 3.0f) * (qy - cy);
            float c2x = x  + (2.0f / 3.0f) * (qx - x);
            float c2y = y  + (2.0f / 3.0f) * (qy - y);
            cur.verbs.push_back({ VectorVerbType::CubicTo, c1x, c1y, c2x, c2y, x, y });
            lastCtrlX = qx; lastCtrlY = qy;
            cx = x; cy = y;
            prevCmd = up;
        } else if (up == 'T') {
            float x, y;
            if (!nextFloat(x) || !nextFloat(y)) break;
            if (rel) { x += cx; y += cy; }
            float qx = (prevCmd == 'Q' || prevCmd == 'T') ? (2.0f * cx - lastCtrlX) : cx;
            float qy = (prevCmd == 'Q' || prevCmd == 'T') ? (2.0f * cy - lastCtrlY) : cy;
            float c1x = cx + (2.0f / 3.0f) * (qx - cx);
            float c1y = cy + (2.0f / 3.0f) * (qy - cy);
            float c2x = x  + (2.0f / 3.0f) * (qx - x);
            float c2y = y  + (2.0f / 3.0f) * (qy - y);
            cur.verbs.push_back({ VectorVerbType::CubicTo, c1x, c1y, c2x, c2y, x, y });
            lastCtrlX = qx; lastCtrlY = qy;
            cx = x; cy = y;
            prevCmd = up;
        } else if (up == 'A') {
            float rx, ry, xRot, x, y;
            int largeArc = 0, sweep = 0;
            if (!nextFloat(rx) || !nextFloat(ry) || !nextFloat(xRot) ||
                !nextFlag(largeArc) || !nextFlag(sweep) ||
                !nextFloat(x) || !nextFloat(y)) break;
            if (rel) { x += cx; y += cy; }
            appendSvgArcCubics(cur, cx, cy, rx, ry, xRot, largeArc, sweep, x, y);
            cx = x; cy = y;
            prevCmd = up;
        } else {
            float dummy;
            if (!nextFloat(dummy)) cmd = 0;
        }
    }
    flush();
}

void applySvgStyleAttrs(const std::string& tag, SvgStyleState& st) {
    std::string fill = extractSvgAttr(tag, "fill");
    if (!fill.empty()) st.fill = std::move(fill);
    std::string stroke = extractSvgAttr(tag, "stroke");
    if (!stroke.empty()) st.stroke = std::move(stroke);
    auto sws = parseSvgFloats(extractSvgAttr(tag, "stroke-width"));
    if (!sws.empty()) st.strokeWidth = sws[0];
    std::string cap = extractSvgAttr(tag, "stroke-linecap");
    if (!cap.empty()) st.strokeLinecap = std::move(cap);
    auto ops = parseSvgFloats(extractSvgAttr(tag, "opacity"));
    if (!ops.empty()) st.opacity *= std::clamp(ops[0], 0.0f, 1.0f);
}

} // namespace

bool VectorImage::parseInlineVector(const std::string& svgXml, VectorImage& outImg) {
    outImg = VectorImage{};
    if (svgXml.find("<svg") == std::string::npos) return false;

    std::vector<SvgMat2D> matStack;
    matStack.push_back(SvgMat2D{});
    std::vector<SvgStyleState> styleStack;
    styleStack.push_back(SvgStyleState{});

    size_t pos = 0;
    while ((pos = svgXml.find('<', pos)) != std::string::npos) {
        size_t end = svgXml.find('>', pos);
        if (end == std::string::npos) break;
        std::string tag = svgXml.substr(pos + 1, end - pos - 1);
        pos = end + 1;
        if (tag.empty() || tag[0] == '?' || tag[0] == '!') continue;

        bool isClose = (tag[0] == '/');
        bool selfClosing = (!tag.empty() && tag.back() == '/');
        size_t nStart = isClose ? 1 : 0;
        size_t nEnd = nStart;
        while (nEnd < tag.size() && !std::isspace(static_cast<unsigned char>(tag[nEnd])) && tag[nEnd] != '/') ++nEnd;
        std::string name = tag.substr(nStart, nEnd - nStart);

        if (isClose) {
            if (name == "g") {
                if (matStack.size() > 1) matStack.pop_back();
                if (styleStack.size() > 1) styleStack.pop_back();
            }
            continue;
        }

        if (name == "svg") {
            std::string vb = extractSvgAttr(tag, "viewBox");
            if (!vb.empty()) {
                auto nums = parseSvgFloats(vb);
                if (nums.size() >= 4) {
                    outImg.width = nums[2];
                    outImg.height = nums[3];
                    if (nums[0] != 0.0f || nums[1] != 0.0f) {
                        matStack.back() = mulSvgMat(matStack.back(), {1, 0, 0, 1, -nums[0], -nums[1]});
                    }
                }
            }
            if (outImg.width <= 0.0f) {
                auto ws = parseSvgFloats(extractSvgAttr(tag, "width"));
                if (!ws.empty()) outImg.width = ws[0];
            }
            if (outImg.height <= 0.0f) {
                auto hs = parseSvgFloats(extractSvgAttr(tag, "height"));
                if (!hs.empty()) outImg.height = hs[0];
            }
            applySvgStyleAttrs(tag, styleStack.back());
            continue;
        }

        if (name == "g") {
            SvgMat2D m = matStack.back();
            std::string tf = extractSvgAttr(tag, "transform");
            if (!tf.empty()) m = mulSvgMat(m, parseSvgTransformAttr(tf));
            SvgStyleState st = styleStack.back();
            applySvgStyleAttrs(tag, st);
            if (!selfClosing) {
                matStack.push_back(m);
                styleStack.push_back(std::move(st));
            }
            continue;
        }

        SvgMat2D m = matStack.back();
        std::string tf = extractSvgAttr(tag, "transform");
        if (!tf.empty()) m = mulSvgMat(m, parseSvgTransformAttr(tf));

        std::vector<VectorPath> paths;
        if (name == "path") {
            std::string d = extractSvgAttr(tag, "d");
            if (!d.empty()) parseVectorPathD(d, paths);
        } else if (name == "circle" || name == "ellipse") {
            auto cxs = parseSvgFloats(extractSvgAttr(tag, "cx"));
            auto cys = parseSvgFloats(extractSvgAttr(tag, "cy"));
            float cx = cxs.empty() ? 0.0f : cxs[0];
            float cy = cys.empty() ? 0.0f : cys[0];
            float rx = 0.0f, ry = 0.0f;
            if (name == "circle") {
                auto rs = parseSvgFloats(extractSvgAttr(tag, "r"));
                if (!rs.empty()) rx = ry = rs[0];
            } else {
                auto rxs = parseSvgFloats(extractSvgAttr(tag, "rx"));
                auto rys = parseSvgFloats(extractSvgAttr(tag, "ry"));
                if (!rxs.empty()) rx = rxs[0];
                if (!rys.empty()) ry = rys[0];
            }
            if (rx > 0.0f && ry > 0.0f) {
                constexpr float k = 0.55228475f;
                float kx = rx * k, ky = ry * k;
                VectorPath vp;
                vp.closed = true;
                vp.verbs.push_back({ VectorVerbType::MoveTo, cx + rx, cy, 0, 0, 0, 0 });
                vp.verbs.push_back({ VectorVerbType::CubicTo, cx + rx, cy + ky, cx + kx, cy + ry, cx, cy + ry });
                vp.verbs.push_back({ VectorVerbType::CubicTo, cx - kx, cy + ry, cx - rx, cy + ky, cx - rx, cy });
                vp.verbs.push_back({ VectorVerbType::CubicTo, cx - rx, cy - ky, cx - kx, cy - ry, cx, cy - ry });
                vp.verbs.push_back({ VectorVerbType::CubicTo, cx + kx, cy - ry, cx + rx, cy - ky, cx + rx, cy });
                paths.push_back(std::move(vp));
            }
        } else if (name == "polygon" || name == "polyline") {
            auto pts = parseSvgFloats(extractSvgAttr(tag, "points"));
            if (pts.size() >= 4) {
                VectorPath vp;
                vp.closed = (name == "polygon");
                vp.verbs.push_back({ VectorVerbType::MoveTo, pts[0], pts[1], 0, 0, 0, 0 });
                for (size_t i = 2; i + 1 < pts.size(); i += 2) {
                    vp.verbs.push_back({ VectorVerbType::LineTo, pts[i], pts[i + 1], 0, 0, 0, 0 });
                }
                paths.push_back(std::move(vp));
            }
        } else if (name == "rect") {
            auto xs = parseSvgFloats(extractSvgAttr(tag, "x"));
            auto ys = parseSvgFloats(extractSvgAttr(tag, "y"));
            auto ws = parseSvgFloats(extractSvgAttr(tag, "width"));
            auto hs = parseSvgFloats(extractSvgAttr(tag, "height"));
            auto rxs = parseSvgFloats(extractSvgAttr(tag, "rx"));
            auto rys = parseSvgFloats(extractSvgAttr(tag, "ry"));
            float rx = xs.empty() ? 0.0f : xs[0];
            float ry = ys.empty() ? 0.0f : ys[0];
            float rw = ws.empty() ? 0.0f : ws[0];
            float rh = hs.empty() ? 0.0f : hs[0];
            if (rw > 0.0f && rh > 0.0f) {
                float crx = rxs.empty() ? (rys.empty() ? 0.0f : rys[0]) : rxs[0];
                float cry = rys.empty() ? crx : rys[0];
                crx = std::clamp(crx, 0.0f, rw * 0.5f);
                cry = std::clamp(cry, 0.0f, rh * 0.5f);
                VectorPath vp;
                vp.closed = true;
                if (crx > 1e-4f || cry > 1e-4f) {
                    constexpr float k = 0.55228475f;
                    float kx = crx * k, ky = cry * k;
                    vp.verbs.push_back({ VectorVerbType::MoveTo, rx + crx, ry, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::LineTo, rx + rw - crx, ry, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::CubicTo, rx + rw - crx + kx, ry, rx + rw, ry + cry - ky, rx + rw, ry + cry });
                    vp.verbs.push_back({ VectorVerbType::LineTo, rx + rw, ry + rh - cry, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::CubicTo, rx + rw, ry + rh - cry + ky, rx + rw - crx + kx, ry + rh, rx + rw - crx, ry + rh });
                    vp.verbs.push_back({ VectorVerbType::LineTo, rx + crx, ry + rh, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::CubicTo, rx + crx - kx, ry + rh, rx, ry + rh - cry + ky, rx, ry + rh - cry });
                    vp.verbs.push_back({ VectorVerbType::LineTo, rx, ry + cry, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::CubicTo, rx, ry + cry - ky, rx + crx - kx, ry, rx + crx, ry });
                } else {
                    vp.verbs.push_back({ VectorVerbType::MoveTo, rx, ry, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::LineTo, rx + rw, ry, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::LineTo, rx + rw, ry + rh, 0, 0, 0, 0 });
                    vp.verbs.push_back({ VectorVerbType::LineTo, rx, ry + rh, 0, 0, 0, 0 });
                }
                paths.push_back(std::move(vp));
            }
        } else if (name == "line") {
            auto x1 = parseSvgFloats(extractSvgAttr(tag, "x1"));
            auto y1 = parseSvgFloats(extractSvgAttr(tag, "y1"));
            auto x2 = parseSvgFloats(extractSvgAttr(tag, "x2"));
            auto y2 = parseSvgFloats(extractSvgAttr(tag, "y2"));
            if (!x1.empty() && !y1.empty() && !x2.empty() && !y2.empty()) {
                VectorPath vp;
                vp.closed = false;
                vp.verbs.push_back({ VectorVerbType::MoveTo, x1[0], y1[0], 0, 0, 0, 0 });
                vp.verbs.push_back({ VectorVerbType::LineTo, x2[0], y2[0], 0, 0, 0, 0 });
                paths.push_back(std::move(vp));
            }
        }

        if (paths.empty()) continue;

        SvgStyleState st = styleStack.back();
        applySvgStyleAttrs(tag, st);

        float fillOp = st.opacity;
        auto fops = parseSvgFloats(extractSvgAttr(tag, "fill-opacity"));
        if (!fops.empty()) fillOp *= std::clamp(fops[0], 0.0f, 1.0f);

        float strokeOp = st.opacity;
        auto sops = parseSvgFloats(extractSvgAttr(tag, "stroke-opacity"));
        if (!sops.empty()) strokeOp *= std::clamp(sops[0], 0.0f, 1.0f);

        std::string fillStr = st.fill;
        std::string strokeStr = st.stroke;
        if (fillStr.empty() && strokeStr.empty()) fillStr = "#000000";

        VectorShape sh;
        uint32_t fCol = 0, sCol = 0;
        if (parseSvgColorStr(fillStr, fillOp, fCol)) {
            sh.fillColor = fCol;
            sh.flags |= kVectorHasFill;
        }
        if (parseSvgColorStr(strokeStr, strokeOp, sCol)) {
            sh.strokeColor = sCol;
            sh.flags |= kVectorHasStroke;
            float detScale = std::sqrt(std::abs(m.a * m.d - m.b * m.c));
            sh.strokeWidth = st.strokeWidth * std::max(detScale, 1e-4f);
            if (st.strokeLinecap == "round") sh.flags |= (1u << 3);
            else if (st.strokeLinecap == "square") sh.flags |= (2u << 3);
        }
        if (sh.flags == 0) continue;

        float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
        auto expandB = [&](float x, float y) {
            minX = std::min(minX, x); minY = std::min(minY, y);
            maxX = std::max(maxX, x); maxY = std::max(maxY, y);
        };
        for (auto& vp : paths) {
            for (auto& v : vp.verbs) {
                if (v.type == VectorVerbType::CubicTo) {
                    applySvgMat(m, v.x0, v.y0, v.x0, v.y0); expandB(v.x0, v.y0);
                    applySvgMat(m, v.x1, v.y1, v.x1, v.y1); expandB(v.x1, v.y1);
                    applySvgMat(m, v.x2, v.y2, v.x2, v.y2); expandB(v.x2, v.y2);
                } else {
                    applySvgMat(m, v.x0, v.y0, v.x0, v.y0); expandB(v.x0, v.y0);
                }
            }
        }
        sh.minX = minX; sh.minY = minY; sh.maxX = maxX; sh.maxY = maxY;
        sh.paths = std::move(paths);
        outImg.shapes.push_back(std::move(sh));
    }
    return !outImg.shapes.empty();
}

} // namespace solengine
