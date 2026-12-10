#include "solengine/vector_binary.hpp"
#include "stb_image.h"

#include <algorithm>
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

} // namespace

bool VectorImage::parse(const uint8_t* data, size_t size, VectorImage& out) {
    if (!data || size < 16) return false;
    if (data[0] != 'E' || data[1] != 'V' || data[2] != 'E' || data[3] != 'C') return false;

    const uint16_t version = readU16(data + 4);
    if (version != 1) return false;

    out.width = readF32(data + 8);
    out.height = readF32(data + 12);
    const uint32_t shapeCount = readU32(data + 16);
    if (size < 20) return false;

    size_t pos = 20;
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

    const int shapeCount = static_cast<int>(img.shapes.size());
    for (int idx = 0; idx < shapeCount; ++idx) {
        const VectorShape& shape = img.shapes[static_cast<size_t>(idx)];
        const bool hasFill = (shape.flags & kVectorHasFill) != 0 && ((shape.fillColor >> 24) & 0xFF) > 0;
        const bool hasStroke = (shape.flags & kVectorHasStroke) != 0 && shape.strokeWidth > 0.0f &&
                               ((shape.strokeColor >> 24) & 0xFF) > 0;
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
            blendCoverageIntoRgba(sCovBuf, shape.fillColor, boxW, boxH, sTightRgba.data(), boxW, 0, 0);
        }

        if (hasStroke && !sPolylines.empty()) {
            sCovBuf.assign(pixCount, 0.0f);
            const uint8_t capStyle = static_cast<uint8_t>((shape.flags & kVectorCapMask) >> 3);
            rasterizeStrokeTight(sPolylines, shape.strokeWidth * scale * 0.5f, capStyle,
                                 boxX, boxY, boxW, boxH, sCovBuf);
            blendCoverageIntoRgba(sCovBuf, shape.strokeColor, boxW, boxH, sTightRgba.data(), boxW, 0, 0);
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

    thread_local static std::vector<Edge> sEdges;
    thread_local static std::vector<std::vector<Point2D>> sPolylines;
    thread_local static std::vector<float> sCovBuf;

    for (const auto& shape : img.shapes) {
        const bool hasFill = (shape.flags & kVectorHasFill) != 0 && ((shape.fillColor >> 24) & 0xFF) > 0;
        const bool hasStroke = (shape.flags & kVectorHasStroke) != 0 && shape.strokeWidth > 0.0f &&
                               ((shape.strokeColor >> 24) & 0xFF) > 0;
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
            blendCoverageIntoRgba(sCovBuf, shape.fillColor, boxW, boxH, dstRgba, dstW, boxX, boxY);
        }

        if (hasStroke && !sPolylines.empty()) {
            sCovBuf.assign(pixCount, 0.0f);
            const uint8_t capStyle = static_cast<uint8_t>((shape.flags & kVectorCapMask) >> 3);
            rasterizeStrokeTight(sPolylines, shape.strokeWidth * scale * 0.5f, capStyle,
                                 boxX, boxY, boxW, boxH, sCovBuf);
            blendCoverageIntoRgba(sCovBuf, shape.strokeColor, boxW, boxH, dstRgba, dstW, boxX, boxY);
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

void VectorMesh::rasterizeCellToRgba(size_t cellIndex, uint8_t* dstRgba, int dstW, int dstH) const {
    if (!dstRgba || dstW <= 0 || dstH <= 0 || cellIndex >= cells.size()) return;
    const auto& cell = cells[cellIndex];
    const float cw = cell.maxX - cell.minX;
    const float ch = cell.maxY - cell.minY;
    if (cw <= 1e-4f || ch <= 1e-4f) return;

    const float sx = static_cast<float>(dstW) / cw;
    const float sy = static_cast<float>(dstH) / ch;

    const size_t endIdx = static_cast<size_t>(cell.firstIndex) + static_cast<size_t>(cell.indexCount);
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
        const int maxX = std::min(dstW - 1, static_cast<int>(std::ceil(std::max({x0, x1, x2}))));
        const int minY = std::max(0, static_cast<int>(std::floor(std::min({y0, y1, y2}))));
        const int maxY = std::min(dstH - 1, static_cast<int>(std::ceil(std::max({y0, y1, y2}))));

        const uint8_t sr = static_cast<uint8_t>(v0.rgba & 0xFFu);
        const uint8_t sg = static_cast<uint8_t>((v0.rgba >> 8) & 0xFFu);
        const uint8_t sb = static_cast<uint8_t>((v0.rgba >> 16) & 0xFFu);
        const uint8_t sa = static_cast<uint8_t>((v0.rgba >> 24) & 0xFFu);
        if (sa == 0) continue;
        const float af = static_cast<float>(sa) / 255.0f;

        for (int py = minY; py <= maxY; ++py) {
            const float fy = static_cast<float>(py) + 0.5f;
            for (int px = minX; px <= maxX; ++px) {
                const float fx = static_cast<float>(px) + 0.5f;
                const float w0 = ((x1 - fx) * (y2 - fy) - (y1 - fy) * (x2 - fx)) * invArea;
                const float w1 = ((x2 - fx) * (y0 - fy) - (y2 - fy) * (x0 - fx)) * invArea;
                const float w2 = 1.0f - w0 - w1;
                if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {
                    uint8_t* dst = &dstRgba[(static_cast<size_t>(py * dstW + px)) * 4];
                    if (sa == 255) {
                        dst[0] = sr; dst[1] = sg; dst[2] = sb; dst[3] = 255;
                    } else {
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
}

} // namespace solengine
