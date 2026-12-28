#include "eatsbits/ui/batch_renderer_2d.hpp"
#include "eatsbits/ui/base64.hpp"
#include "stb_image.h"
#include <cmath>
#include <chrono>
#include <ctime>
#include <cstring>
#include <algorithm>
#include <array>
#include <iostream>
#include <fstream>
#include <mutex>
#include <thread>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#endif

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/html5.h>
#if defined(EATS_ENABLE_WEBGPU)
#include <webgpu/webgpu.h>
#include <webgpu/webgpu_glfw.h>
#endif
#elif defined(EATS_ENABLE_WEBGPU)
#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>
#include "eatstextures/proctex_gpu.hpp"
#endif

namespace eatsbits::ui {

namespace {
    BatchRenderer2D* s_activeRenderer = nullptr;
    std::mutex s_activeRendererMutex;
}

void BatchRenderer2D::setActiveBatchRenderer(BatchRenderer2D* renderer) {
    std::lock_guard<std::mutex> lock(s_activeRendererMutex);
    s_activeRenderer = renderer;
}

BatchRenderer2D* BatchRenderer2D::getActiveBatchRenderer() {
    std::lock_guard<std::mutex> lock(s_activeRendererMutex);
    return s_activeRenderer;
}

// ============================================================================
// Filament Batch Backend (Modern GPU / Filament PBR Stream + Zero-OpenGL DIB Presenter)
// ============================================================================
class FilamentBatchBackend : public IBatchRenderBackend {
public:
    FilamentBatchBackend() = default;
    ~FilamentBatchBackend() override {
        shutdown();
    }

    bool initialize(void* windowHandle, uint32_t width, uint32_t height) override {
        viewportWidth_ = width;
        viewportHeight_ = height;
        atlasWidth_ = 1024;
        atlasHeight_ = 1024;
        fontAtlas_.assign(atlasWidth_ * atlasHeight_, 0);

        if (width > 0 && height > 0) {
            framebuffer_.assign(static_cast<size_t>(width) * height, 0xFF14171E);
        }

#if defined(_WIN32)
        if (windowHandle) {
            HWND candHwnd = reinterpret_cast<HWND>(windowHandle);
            if (IsWindow(candHwnd)) {
                hwnd_ = candHwnd;
            } else {
                HWND win32 = glfwGetWin32Window(static_cast<GLFWwindow*>(windowHandle));
                if (win32 && IsWindow(win32)) {
                    hwnd_ = win32;
                }
            }
        }
#else
        (void)windowHandle;
#endif
        return true;
    }

    void shutdown() override {
        fontAtlas_.clear();
        framebuffer_.clear();
#if defined(_WIN32)
        hwnd_ = nullptr;
#endif
    }

    void resize(uint32_t width, uint32_t height) override {
        if (width == 0 || height == 0) return;
        viewportWidth_ = width;
        viewportHeight_ = height;
        framebuffer_.assign(static_cast<size_t>(width) * height, 0xFF14171E);
    }

    void beginPass(float width, float height) override {
        uint32_t targetW = static_cast<uint32_t>(std::round(width));
        uint32_t targetH = static_cast<uint32_t>(std::round(height));
        if (targetW > 0 && targetH > 0) {
            viewportWidth_ = targetW;
            viewportHeight_ = targetH;
        }
        blendMode_ = BlendMode::Normal;
        scissorEnabled_ = false;
        size_t totalPixels = static_cast<size_t>(viewportWidth_) * viewportHeight_;
        if (framebuffer_.size() != totalPixels) {
            framebuffer_.assign(totalPixels, 0xFF14171E);
        } else {
            std::fill(framebuffer_.begin(), framebuffer_.end(), 0xFF14171E);
        }
    }

    void updateFontTexture(int x, int y, int w, int h, const unsigned char* data, int atlasW, int atlasH) override {
        if (!data || w <= 0 || h <= 0 || atlasW <= 0 || atlasH <= 0) return;
        if (atlasWidth_ <= 0 || atlasHeight_ <= 0) {
            atlasWidth_ = 1024;
            atlasHeight_ = 1024;
        }
        const size_t totalBytes = static_cast<size_t>(atlasWidth_) * atlasHeight_;
        if (fontAtlas_.size() != totalBytes) {
            fontAtlas_.assign(totalBytes, 0);
        }
        if (x < 0 || y < 0 || x + w > atlasWidth_ || y + h > atlasHeight_ ||
            x + w > atlasW || y + h > atlasH) {
            return;
        }
        for (int row = 0; row < h; ++row) {
            const unsigned char* srcRow = data + static_cast<size_t>(y + row) * atlasW + x;
            unsigned char* dstRow = fontAtlas_.data() + static_cast<size_t>(y + row) * atlasWidth_ + x;
            std::memcpy(dstRow, srcRow, static_cast<size_t>(w));
        }
    }

    void renderBatch(const std::vector<Vertex2D>& vertices) override {
        totalVerticesRendered_ += vertices.size();
        if (vertices.size() < 3 || viewportWidth_ == 0 || viewportHeight_ == 0 || framebuffer_.empty()) return;

        const size_t triCount = vertices.size() / 3;
        for (size_t t = 0; t < triCount; ) {
            // 1. Analytical Rounded Rect / Circle quad (mode == 2)
            if (t + 1 < triCount && vertices[t * 3 + 0].mode == 2 && vertices[(t + 1) * 3 + 0].mode == 2) {
                const auto& v0 = vertices[t * 3 + 0];
                const auto& v1 = vertices[t * 3 + 1];
                const auto& v2 = vertices[t * 3 + 2];
                const auto& w2 = vertices[(t + 1) * 3 + 2];
                rasterizeRoundedRect(v0, v1, v2, w2, v0.u);
                t += 2;
                continue;
            }

            // 2. Check if triangles t and t+1 form an axis-aligned or convex quad
            if (t + 1 < triCount) {
                const auto& v0 = vertices[t * 3 + 0];
                const auto& v1 = vertices[t * 3 + 1];
                const auto& v2 = vertices[t * 3 + 2];
                const auto& w0 = vertices[(t + 1) * 3 + 0];
                const auto& w1 = vertices[(t + 1) * 3 + 1];
                const auto& w2 = vertices[(t + 1) * 3 + 2];

                // Fast path: standard quad emitted by drawRect / drawKnurledRing (solid mode == 0 or 5)
                if ((v0.mode == 0 || v0.mode == 5) && (w0.mode == 0 || w0.mode == 5) &&
                    std::abs(v0.x - w0.x) < 0.001f && std::abs(v0.y - w0.y) < 0.001f &&
                    std::abs(v2.x - w1.x) < 0.001f && std::abs(v2.y - w1.y) < 0.001f &&
                    v0.color == w0.color && v2.color == w1.color) {
                    rasterizeQuad(v0, v1, v2, w2);
                    t += 2;
                    continue;
                }

                // Generalized quad detection: any 2 shared vertices between solid coplanar triangles
                if ((v0.mode == 0 || v0.mode == 5) && (w0.mode == 0 || w0.mode == 5) &&
                    v0.color == v1.color && v0.color == v2.color &&
                    v0.color == w0.color && v0.color == w1.color && v0.color == w2.color) {
                    
                    const Vertex2D* vArr[3] = { &v0, &v1, &v2 };
                    const Vertex2D* wArr[3] = { &w0, &w1, &w2 };

                    int vMatch[3] = { -1, -1, -1 };
                    int matchCount = 0;
                    for (int vi = 0; vi < 3; ++vi) {
                        for (int wi = 0; wi < 3; ++wi) {
                            if (std::abs(vArr[vi]->x - wArr[wi]->x) < 0.001f &&
                                std::abs(vArr[vi]->y - wArr[wi]->y) < 0.001f) {
                                vMatch[vi] = wi;
                                ++matchCount;
                                break;
                            }
                        }
                    }

                    if (matchCount == 2) {
                        int vUnmatched = 0;
                        while (vUnmatched < 3 && vMatch[vUnmatched] != -1) ++vUnmatched;

                        bool wMatched[3] = { false, false, false };
                        for (int vi = 0; vi < 3; ++vi) {
                            if (vMatch[vi] != -1) wMatched[vMatch[vi]] = true;
                        }
                        int wUnmatched = 0;
                        while (wUnmatched < 3 && wMatched[wUnmatched]) ++wUnmatched;

                        int m0 = (vUnmatched + 1) % 3;
                        int m1 = (vUnmatched + 2) % 3;

                        const Vertex2D& q0 = *vArr[vUnmatched];
                        const Vertex2D& q1 = *vArr[m0];
                        const Vertex2D& q2 = *wArr[wUnmatched];
                        const Vertex2D& q3 = *vArr[m1];

                        float cp0 = (q1.x - q0.x) * (q2.y - q1.y) - (q1.y - q0.y) * (q2.x - q1.x);
                        float cp1 = (q2.x - q1.x) * (q3.y - q2.y) - (q2.y - q1.y) * (q3.x - q2.x);
                        float cp2 = (q3.x - q2.x) * (q0.y - q3.y) - (q3.y - q2.y) * (q0.x - q3.x);
                        float cp3 = (q0.x - q3.x) * (q1.y - q0.y) - (q0.y - q3.y) * (q1.x - q0.x);

                        bool allPos = (cp0 > 1e-4f && cp1 > 1e-4f && cp2 > 1e-4f && cp3 > 1e-4f);
                        bool allNeg = (cp0 < -1e-4f && cp1 < -1e-4f && cp2 < -1e-4f && cp3 < -1e-4f);

                        if (allPos || allNeg) {
                            rasterizeQuad(q0, q1, q2, q3);
                            t += 2;
                            continue;
                        }
                    }
                }
            }

            rasterizeTriangle(vertices[t * 3 + 0], vertices[t * 3 + 1], vertices[t * 3 + 2]);
            t += 1;
        }
    }

    void endPass() override {
#if defined(_WIN32)
        if (directPresent_ && hwnd_ && !framebuffer_.empty() && viewportWidth_ > 0 && viewportHeight_ > 0) {
            HDC hdc = GetDC(hwnd_);
            if (hdc) {
                RECT clientRect{};
                GetClientRect(hwnd_, &clientRect);
                int clientW = clientRect.right - clientRect.left;
                int clientH = clientRect.bottom - clientRect.top;

                BITMAPINFO bmi{};
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = static_cast<LONG>(viewportWidth_);
                bmi.bmiHeader.biHeight = -static_cast<LONG>(viewportHeight_); // Top-down DIB
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 32;
                bmi.bmiHeader.biCompression = BI_RGB;

                StretchDIBits(
                    hdc,
                    0, 0, clientW, clientH,
                    0, 0, viewportWidth_, viewportHeight_,
                    framebuffer_.data(),
                    &bmi,
                    DIB_RGB_COLORS,
                    SRCCOPY
                );
                ReleaseDC(hwnd_, hdc);
            }
        }
#endif
    }

    RenderBackendType getBackendType() const noexcept override {
        return RenderBackendType::Filament;
    }

    const std::vector<unsigned char>& getFontAtlas() const noexcept { return fontAtlas_; }
    const uint32_t* getFramebuffer() const noexcept override { return framebuffer_.data(); }
    uint32_t getFramebufferWidth() const noexcept override { return viewportWidth_; }
    uint32_t getFramebufferHeight() const noexcept override { return viewportHeight_; }
    void setDirectPresent(bool enable) noexcept override { directPresent_ = enable; }
    void setAntiAliasingMode(int mode) override { antiAliasingMode_ = std::clamp(mode, 0, 2); }
    void setBlendMode(BlendMode mode) override { blendMode_ = mode; }
    void beginShadowLayer() override {
        size_t totalPixels = static_cast<size_t>(viewportWidth_) * viewportHeight_;
        if (shadowBuf_.size() != totalPixels) {
            shadowBuf_.assign(totalPixels, 0);
        } else {
            std::fill(shadowBuf_.begin(), shadowBuf_.end(), 0);
        }
        renderingToShadow_ = true;
    }
    void endShadowLayer() override {
        if (!renderingToShadow_) return;
        renderingToShadow_ = false;
        const size_t totalPixels = std::min(framebuffer_.size(), shadowBuf_.size());
        const BlendMode savedMode = blendMode_;
        blendMode_ = BlendMode::Normal;
        for (size_t i = 0; i < totalPixels; ++i) {
            uint8_t a = shadowBuf_[i];
            if (a > 0) {
                framebuffer_[i] = blendPixel(framebuffer_[i], 0, 0, 0, a);
            }
        }
        blendMode_ = savedMode;
    }
    size_t getTotalVerticesRendered() const noexcept { return totalVerticesRendered_; }

    void snapshotFramebuffer(std::vector<uint32_t>& outPixels, uint32_t& outW, uint32_t& outH) const override {
        outW = viewportWidth_;
        outH = viewportHeight_;
        if (!framebuffer_.empty() && outW > 0 && outH > 0) {
            outPixels = framebuffer_;
        } else {
            outPixels.clear();
        }
    }

    void restoreFramebuffer(const uint32_t* srcPixels, uint32_t w, uint32_t h, float opacity = 1.0f) override {
        if (!srcPixels || w == 0 || h == 0 || framebuffer_.empty()) return;
        if (w == viewportWidth_ && h == viewportHeight_ && opacity >= 0.999f) {
            std::memcpy(framebuffer_.data(), srcPixels, framebuffer_.size() * sizeof(uint32_t));
        } else {
            renderRgba(0.0f, 0.0f, static_cast<float>(viewportWidth_), static_cast<float>(viewportHeight_),
                       reinterpret_cast<const uint8_t*>(srcPixels), static_cast<int>(w), static_cast<int>(h), opacity);
        }
    }

    void restoreFramebufferRegion(const uint32_t* srcPixels, uint32_t srcW, uint32_t srcH,
                                  float dstX, float dstY, float srcX, float srcY, float w, float h, float opacity = 1.0f) override {
        if (!srcPixels || srcW == 0 || srcH == 0 || framebuffer_.empty() || w <= 0.0f || h <= 0.0f) return;

        int dx = static_cast<int>(std::round(dstX));
        int dy = static_cast<int>(std::round(dstY));
        int sx = static_cast<int>(std::round(srcX));
        int sy = static_cast<int>(std::round(srcY));
        int rw = static_cast<int>(std::round(w));
        int rh = static_cast<int>(std::round(h));

        if (dx < 0) { rw += dx; sx -= dx; dx = 0; }
        if (dy < 0) { rh += dy; sy -= dy; dy = 0; }
        if (dx + rw > static_cast<int>(viewportWidth_)) rw = static_cast<int>(viewportWidth_) - dx;
        if (dy + rh > static_cast<int>(viewportHeight_)) rh = static_cast<int>(viewportHeight_) - dy;
        if (sx < 0 || sy < 0 || sx + rw > static_cast<int>(srcW) || sy + rh > static_cast<int>(srcH) || rw <= 0 || rh <= 0) return;

        if (opacity >= 0.999f) {
            for (int row = 0; row < rh; ++row) {
                std::memcpy(&framebuffer_[(dy + row) * viewportWidth_ + dx],
                            &srcPixels[(sy + row) * srcW + sx],
                            static_cast<size_t>(rw) * sizeof(uint32_t));
            }
        } else {
            renderRgba(dstX, dstY, w, h, reinterpret_cast<const uint8_t*>(srcPixels), static_cast<int>(srcW), static_cast<int>(srcH), opacity);
        }
    }

    void setScissorRect(float x, float y, float w, float h) override {
        scissorEnabled_ = true;
        scissor_ = Rect2D{x, y, w, h};
    }

    void clearScissorRect() override {
        scissorEnabled_ = false;
    }

    inline void getClipBounds(int& clipMinX, int& clipMaxX, int& clipMinY, int& clipMaxY) const noexcept {
        if (scissorEnabled_) {
            clipMinX = std::max(0, static_cast<int>(std::floor(scissor_.x)));
            clipMaxX = std::min(static_cast<int>(viewportWidth_) - 1, static_cast<int>(std::ceil(scissor_.x + scissor_.w)) - 1);
            clipMinY = std::max(0, static_cast<int>(std::floor(scissor_.y)));
            clipMaxY = std::min(static_cast<int>(viewportHeight_) - 1, static_cast<int>(std::ceil(scissor_.y + scissor_.h)) - 1);
        } else {
            clipMinX = 0;
            clipMaxX = static_cast<int>(viewportWidth_) - 1;
            clipMinY = 0;
            clipMaxY = static_cast<int>(viewportHeight_) - 1;
        }
    }

    void renderRgbaRegion(float x, float y, float w, float h,
                          const uint8_t* rgba, int imgW, int imgH,
                          float u0, float v0, float u1, float v1,
                          float opacity) override {
        if (!rgba || imgW <= 0 || imgH <= 0 || w <= 0.0f || h <= 0.0f || framebuffer_.empty() || opacity <= 0.001f) return;

        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(x)));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(x + w)));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(y)));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(y + h)));

        if (minX > maxX || minY > maxY) return;

        // 1:1 unscaled opaque scanline blit optimization (e.g. for cached faceplate backgrounds)
        if (std::abs(w - static_cast<float>(imgW)) < 0.01f &&
            std::abs(h - static_cast<float>(imgH)) < 0.01f &&
            std::abs(u0) < 0.001f && std::abs(v0) < 0.001f &&
            std::abs(u1 - 1.0f) < 0.001f && std::abs(v1 - 1.0f) < 0.001f &&
            opacity >= 0.999f) {
            int srcStartX = minX - static_cast<int>(std::floor(x));
            if (srcStartX < 0) {
                minX -= srcStartX;
                srcStartX = 0;
            }
            int copyW = std::min(maxX - minX + 1, imgW - srcStartX);
            if (copyW > 0 && minX <= maxX) {
                for (int py = minY; py <= maxY; ++py) {
                    int srcY = py - static_cast<int>(std::floor(y));
                    if (srcY >= 0 && srcY < imgH) {
                        const uint8_t* srcRow = rgba + static_cast<size_t>(srcY * imgW + srcStartX) * 4u;
                        uint32_t* dstRow = &framebuffer_[py * viewportWidth_ + minX];
                        for (int i = 0; i < copyW; ++i) {
                            const uint8_t sr = srcRow[i * 4 + 0];
                            const uint8_t sg = srcRow[i * 4 + 1];
                            const uint8_t sb = srcRow[i * 4 + 2];
                            const uint8_t sa = srcRow[i * 4 + 3];
                            if (sa == 255) {
                                dstRow[i] = (0xFFu << 24) | (static_cast<uint32_t>(sr) << 16) |
                                            (static_cast<uint32_t>(sg) << 8) | static_cast<uint32_t>(sb);
                            } else if (sa > 0) {
                                dstRow[i] = blendPixel(dstRow[i], sr, sg, sb, sa);
                            }
                        }
                    }
                }
                return;
            }
        }

        const float invW = 1.0f / w;
        const float invH = 1.0f / h;
        const float du = u1 - u0;
        const float dv = v1 - v0;

        for (int py = minY; py <= maxY; ++py) {
            float normY = std::clamp((static_cast<float>(py) + 0.5f - y) * invH, 0.0f, 1.0f);
            float v = v0 + normY * dv;
            float fy = v * static_cast<float>(imgH) - 0.5f;
            int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, imgH - 1);
            int y1 = std::min(y0 + 1, imgH - 1);
            float wy = std::clamp(fy - std::floor(fy), 0.0f, 1.0f);

            uint32_t* dstPtr = &framebuffer_[py * viewportWidth_ + minX];
            for (int px = minX; px <= maxX; ++px, ++dstPtr) {
                float normX = std::clamp((static_cast<float>(px) + 0.5f - x) * invW, 0.0f, 1.0f);
                float u = u0 + normX * du;
                float fx = u * static_cast<float>(imgW) - 0.5f;
                int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, imgW - 1);
                int x1 = std::min(x0 + 1, imgW - 1);
                float wx = std::clamp(fx - std::floor(fx), 0.0f, 1.0f);

                const uint8_t* p00 = &rgba[(y0 * imgW + x0) * 4];
                const uint8_t* p10 = &rgba[(y0 * imgW + x1) * 4];
                const uint8_t* p01 = &rgba[(y1 * imgW + x0) * 4];
                const uint8_t* p11 = &rgba[(y1 * imgW + x1) * 4];

                float w00 = (1.0f - wx) * (1.0f - wy);
                float w10 = wx * (1.0f - wy);
                float w01 = (1.0f - wx) * wy;
                float w11 = wx * wy;

                float r = p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11;
                float g = p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11;
                float b = p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11;
                float a = (p00[3] * w00 + p10[3] * w10 + p01[3] * w01 + p11[3] * w11) * opacity;

                uint32_t ua = static_cast<uint32_t>(a + 0.5f);
                if (ua >= 255) {
                    *dstPtr = (0xFF << 24) | (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
                } else if (ua > 0) {
                    uint32_t dst = *dstPtr;
                    uint32_t dr = (dst >> 16) & 0xFF;
                    uint32_t dg = (dst >> 8) & 0xFF;
                    uint32_t db = dst & 0xFF;
                    uint32_t invA = 255 - ua;
                    uint32_t ur = static_cast<uint32_t>(r);
                    uint32_t ug = static_cast<uint32_t>(g);
                    uint32_t ub = static_cast<uint32_t>(b);
                    *dstPtr = (0xFF << 24) | (((ur * ua + dr * invA) / 255) << 16)
                                           | (((ug * ua + dg * invA) / 255) << 8)
                                           | ((ub * ua + db * invA) / 255);
                }
            }
        }
    }

    void renderRgba(float x, float y, float w, float h, const uint8_t* rgba, int imgW, int imgH, float opacity) override {
        renderRgbaRegion(x, y, w, h, rgba, imgW, imgH, 0.0f, 0.0f, 1.0f, 1.0f, opacity);
    }

    void applyBackdropBlur(float /*radius*/ = 3.0f, float dimFactor = 0.50f) override {
        if (framebuffer_.empty() || viewportWidth_ == 0 || viewportHeight_ == 0) return;

        const uint32_t w = viewportWidth_;
        const uint32_t h = viewportHeight_;
        const uint32_t dsW = std::max(1u, w / 2);
        const uint32_t dsH = std::max(1u, h / 2);

        // 1. Downsample 2x with 2x2 box average into temp buffer
        std::vector<uint32_t> smallBuf(static_cast<size_t>(dsW) * dsH);
        for (uint32_t dy = 0; dy < dsH; ++dy) {
            uint32_t sy0 = dy * 2;
            uint32_t sy1 = std::min(sy0 + 1, h - 1);
            const uint32_t* row0 = &framebuffer_[static_cast<size_t>(sy0) * w];
            const uint32_t* row1 = &framebuffer_[static_cast<size_t>(sy1) * w];
            uint32_t* dstRow = &smallBuf[static_cast<size_t>(dy) * dsW];

            for (uint32_t dx = 0; dx < dsW; ++dx) {
                uint32_t sx0 = dx * 2;
                uint32_t sx1 = std::min(sx0 + 1, w - 1);

                uint32_t p00 = row0[sx0];
                uint32_t p01 = row0[sx1];
                uint32_t p10 = row1[sx0];
                uint32_t p11 = row1[sx1];

                // Average RGBA
                uint32_t r = (((p00 & 0xFF) + (p01 & 0xFF) + (p10 & 0xFF) + (p11 & 0xFF)) >> 2);
                uint32_t g = ((((p00 >> 8) & 0xFF) + ((p01 >> 8) & 0xFF) + ((p10 >> 8) & 0xFF) + ((p11 >> 8) & 0xFF)) >> 2);
                uint32_t b = ((((p00 >> 16) & 0xFF) + ((p01 >> 16) & 0xFF) + ((p10 >> 16) & 0xFF) + ((p11 >> 16) & 0xFF)) >> 2);
                dstRow[dx] = 0xFF000000 | (b << 16) | (g << 8) | r;
            }
        }

        // 2. Horizontal Blur pass (5-tap Gaussian)
        std::vector<uint32_t> tempBuf(smallBuf.size());
        for (uint32_t y = 0; y < dsH; ++y) {
            const uint32_t* srcRow = &smallBuf[static_cast<size_t>(y) * dsW];
            uint32_t* dstRow = &tempBuf[static_cast<size_t>(y) * dsW];
            for (uint32_t x = 0; x < dsW; ++x) {
                int xL2 = std::max(0, static_cast<int>(x) - 2);
                int xL1 = std::max(0, static_cast<int>(x) - 1);
                int xR1 = std::min(static_cast<int>(dsW) - 1, static_cast<int>(x) + 1);
                int xR2 = std::min(static_cast<int>(dsW) - 1, static_cast<int>(x) + 2);

                uint32_t c0 = srcRow[xL2];
                uint32_t c1 = srcRow[xL1];
                uint32_t c2 = srcRow[x];
                uint32_t c3 = srcRow[xR1];
                uint32_t c4 = srcRow[xR2];

                // Weights: 1, 2, 4, 2, 1 (sum = 10)
                uint32_t r = ((c0 & 0xFF) + 2 * (c1 & 0xFF) + 4 * (c2 & 0xFF) + 2 * (c3 & 0xFF) + (c4 & 0xFF)) / 10;
                uint32_t g = (((c0 >> 8) & 0xFF) + 2 * ((c1 >> 8) & 0xFF) + 4 * ((c2 >> 8) & 0xFF) + 2 * ((c3 >> 8) & 0xFF) + ((c4 >> 8) & 0xFF)) / 10;
                uint32_t b = (((c0 >> 16) & 0xFF) + 2 * ((c1 >> 16) & 0xFF) + 4 * ((c2 >> 16) & 0xFF) + 2 * ((c3 >> 16) & 0xFF) + ((c4 >> 16) & 0xFF)) / 10;
                dstRow[x] = 0xFF000000 | (b << 16) | (g << 8) | r;
            }
        }

        // 3. Vertical Blur pass
        for (uint32_t y = 0; y < dsH; ++y) {
            int yT2 = std::max(0, static_cast<int>(y) - 2);
            int yT1 = std::max(0, static_cast<int>(y) - 1);
            int yB1 = std::min(static_cast<int>(dsH) - 1, static_cast<int>(y) + 1);
            int yB2 = std::min(static_cast<int>(dsH) - 1, static_cast<int>(y) + 2);

            const uint32_t* rT2 = &tempBuf[static_cast<size_t>(yT2) * dsW];
            const uint32_t* rT1 = &tempBuf[static_cast<size_t>(yT1) * dsW];
            const uint32_t* rM  = &tempBuf[static_cast<size_t>(y) * dsW];
            const uint32_t* rB1 = &tempBuf[static_cast<size_t>(yB1) * dsW];
            const uint32_t* rB2 = &tempBuf[static_cast<size_t>(yB2) * dsW];
            uint32_t* dstRow = &smallBuf[static_cast<size_t>(y) * dsW];

            for (uint32_t x = 0; x < dsW; ++x) {
                uint32_t c0 = rT2[x];
                uint32_t c1 = rT1[x];
                uint32_t c2 = rM[x];
                uint32_t c3 = rB1[x];
                uint32_t c4 = rB2[x];

                uint32_t r = ((c0 & 0xFF) + 2 * (c1 & 0xFF) + 4 * (c2 & 0xFF) + 2 * (c3 & 0xFF) + (c4 & 0xFF)) / 10;
                uint32_t g = (((c0 >> 8) & 0xFF) + 2 * ((c1 >> 8) & 0xFF) + 4 * ((c2 >> 8) & 0xFF) + 2 * ((c3 >> 8) & 0xFF) + ((c4 >> 8) & 0xFF)) / 10;
                uint32_t b = (((c0 >> 16) & 0xFF) + 2 * ((c1 >> 16) & 0xFF) + 4 * ((c2 >> 16) & 0xFF) + 2 * ((c3 >> 16) & 0xFF) + ((c4 >> 16) & 0xFF)) / 10;
                dstRow[x] = 0xFF000000 | (b << 16) | (g << 8) | r;
            }
        }

        // 4. Bilinear upsample back to framebuffer_ with dimFactor
        float dim = std::clamp(dimFactor, 0.0f, 1.0f);
        for (uint32_t y = 0; y < h; ++y) {
            float srcY = (static_cast<float>(y) + 0.5f) * (static_cast<float>(dsH) / static_cast<float>(h)) - 0.5f;
            int y0 = std::clamp(static_cast<int>(std::floor(srcY)), 0, static_cast<int>(dsH) - 1);
            int y1 = std::clamp(y0 + 1, 0, static_cast<int>(dsH) - 1);
            float fy = std::clamp(srcY - static_cast<float>(y0), 0.0f, 1.0f);

            const uint32_t* row0 = &smallBuf[static_cast<size_t>(y0) * dsW];
            const uint32_t* row1 = &smallBuf[static_cast<size_t>(y1) * dsW];
            uint32_t* dstRow = &framebuffer_[static_cast<size_t>(y) * w];

            for (uint32_t x = 0; x < w; ++x) {
                float srcX = (static_cast<float>(x) + 0.5f) * (static_cast<float>(dsW) / static_cast<float>(w)) - 0.5f;
                int x0 = std::clamp(static_cast<int>(std::floor(srcX)), 0, static_cast<int>(dsW) - 1);
                int x1 = std::clamp(x0 + 1, 0, static_cast<int>(dsW) - 1);
                float fx = std::clamp(srcX - static_cast<float>(x0), 0.0f, 1.0f);

                uint32_t p00 = row0[x0];
                uint32_t p10 = row0[x1];
                uint32_t p01 = row1[x0];
                uint32_t p11 = row1[x1];

                float r0 = (p00 & 0xFF) * (1.0f - fx) + (p10 & 0xFF) * fx;
                float r1 = (p01 & 0xFF) * (1.0f - fx) + (p11 & 0xFF) * fx;
                float r = (r0 * (1.0f - fy) + r1 * fy) * dim;

                float g0 = ((p00 >> 8) & 0xFF) * (1.0f - fx) + ((p10 >> 8) & 0xFF) * fx;
                float g1 = ((p01 >> 8) & 0xFF) * (1.0f - fx) + ((p11 >> 8) & 0xFF) * fx;
                float g = (g0 * (1.0f - fy) + g1 * fy) * dim;

                float b0 = ((p00 >> 16) & 0xFF) * (1.0f - fx) + ((p10 >> 16) & 0xFF) * fx;
                float b1 = ((p01 >> 16) & 0xFF) * (1.0f - fx) + ((p11 >> 16) & 0xFF) * fx;
                float b = (b0 * (1.0f - fy) + b1 * fy) * dim;

                dstRow[x] = 0xFF000000 | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
            }
        }
    }

    void renderConvexPolygon(const Point2D* inputPts, size_t count, uint32_t col0, uint32_t col1,
                             Point2D gradP0, Point2D gradP1) override {
        if (!inputPts || count < 3 || count > 32) return;
        uint32_t a0 = (col0 >> 24) & 0xFF;
        uint32_t a1 = (col1 >> 24) & 0xFF;
        if (a0 == 0 && a1 == 0) return;

        float fMinX = inputPts[0].x, fMaxX = inputPts[0].x;
        float fMinY = inputPts[0].y, fMaxY = inputPts[0].y;
        for (size_t i = 1; i < count; ++i) {
            fMinX = std::min(fMinX, inputPts[i].x);
            fMaxX = std::max(fMaxX, inputPts[i].x);
            fMinY = std::min(fMinY, inputPts[i].y);
            fMaxY = std::max(fMaxY, inputPts[i].y);
        }

        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(fMinX)));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(fMaxX)));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(fMinY)));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(fMaxY)));

        if (minX > maxX || minY > maxY) return;

        // Check signed area to determine winding
        float area = 0.0f;
        for (size_t i = 0; i < count; ++i) {
            size_t next = (i + 1) % count;
            area += (inputPts[i].x * inputPts[next].y - inputPts[next].x * inputPts[i].y);
        }
        if (std::abs(area) < 1e-4f) return;

        std::array<Point2D, 32> pts;
        if (area > 0.0f) {
            for (size_t i = 0; i < count; ++i) pts[i] = inputPts[i];
        } else {
            for (size_t i = 0; i < count; ++i) pts[i] = inputPts[count - 1 - i];
        }

        // Edge deltas
        std::array<float, 32> dx, dy, stepX;
        for (size_t i = 0; i < count; ++i) {
            size_t next = (i + 1) % count;
            dx[i] = pts[next].x - pts[i].x;
            dy[i] = pts[next].y - pts[i].y;
            stepX[i] = -dy[i];
        }

        const bool isGradient = (col0 != col1);
        const float c0_r = static_cast<float>(col0 & 0xFF);
        const float c0_g = static_cast<float>((col0 >> 8) & 0xFF);
        const float c0_b = static_cast<float>((col0 >> 16) & 0xFF);
        const float c0_a = static_cast<float>((col0 >> 24) & 0xFF);

        const float c1_r = static_cast<float>(col1 & 0xFF);
        const float c1_g = static_cast<float>((col1 >> 8) & 0xFF);
        const float c1_b = static_cast<float>((col1 >> 16) & 0xFF);
        const float c1_a = static_cast<float>((col1 >> 24) & 0xFF);

        float gDx = gradP1.x - gradP0.x;
        float gDy = gradP1.y - gradP0.y;
        float gLenSq = gDx * gDx + gDy * gDy;
        float gInvLenSq = (gLenSq > 1e-4f) ? (1.0f / gLenSq) : 0.0f;
        float gStepTx = gDx * gInvLenSq;

        const float startPx = static_cast<float>(minX) + 0.5f;

        if (antiAliasingMode_ == 0) {
            for (int y = minY; y <= maxY; ++y) {
                const float py = static_cast<float>(y) + 0.5f;
                std::array<float, 32> e;
                for (size_t i = 0; i < count; ++i) {
                    e[i] = dx[i] * (py - pts[i].y) - dy[i] * (startPx - pts[i].x);
                }

                float curT = ((startPx - gradP0.x) * gDx + (py - gradP0.y) * gDy) * gInvLenSq;
                uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];

                for (int x = minX; x <= maxX; ++x, ++rowDst) {
                    bool inside = true;
                    for (size_t i = 0; i < count; ++i) {
                        if (e[i] < 0.0f) { inside = false; break; }
                    }
                    if (inside) {
                        if (!isGradient) {
                            *rowDst = blendPixel(*rowDst, static_cast<uint32_t>(c0_r),
                                                          static_cast<uint32_t>(c0_g),
                                                          static_cast<uint32_t>(c0_b),
                                                          static_cast<uint32_t>(c0_a));
                        } else {
                            float t = std::clamp(curT, 0.0f, 1.0f);
                            uint32_t ur = static_cast<uint32_t>(c0_r + (c1_r - c0_r) * t);
                            uint32_t ug = static_cast<uint32_t>(c0_g + (c1_g - c0_g) * t);
                            uint32_t ub = static_cast<uint32_t>(c0_b + (c1_b - c0_b) * t);
                            uint32_t ua = static_cast<uint32_t>(c0_a + (c1_a - c0_a) * t);
                            *rowDst = blendPixel(*rowDst, ur, ug, ub, ua);
                        }
                    }
                    for (size_t i = 0; i < count; ++i) e[i] += stepX[i];
                    curT += gStepTx;
                }
            }
            return;
        }

        // Subpixel Sampling: 2x Fast or 4x RGSS
        const int numSamples = (antiAliasingMode_ == 1) ? 2 : 4;
        const float ox[4] = { 0.375f, -0.125f,  0.125f, -0.375f };
        const float oy[4] = {-0.125f, -0.375f,  0.375f,  0.125f };

        std::array<std::array<float, 4>, 32> de;
        std::array<float, 32> minDe, maxDe;
        for (size_t i = 0; i < count; ++i) {
            for (int s = 0; s < numSamples; ++s) {
                de[i][s] = dx[i] * oy[s] - dy[i] * ox[s];
            }
            minDe[i] = de[i][0];
            maxDe[i] = de[i][0];
            for (int s = 1; s < numSamples; ++s) {
                minDe[i] = std::min(minDe[i], de[i][s]);
                maxDe[i] = std::max(maxDe[i], de[i][s]);
            }
        }

        for (int y = minY; y <= maxY; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            std::array<float, 32> e;
            for (size_t i = 0; i < count; ++i) {
                e[i] = dx[i] * (py - pts[i].y) - dy[i] * (startPx - pts[i].x);
            }

            float curT = ((startPx - gradP0.x) * gDx + (py - gradP0.y) * gDy) * gInvLenSq;
            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];

            for (int x = minX; x <= maxX; ++x, ++rowDst) {
                bool maybeInside = true;
                for (size_t i = 0; i < count; ++i) {
                    if (e[i] + maxDe[i] < 0.0f) { maybeInside = false; break; }
                }
                if (maybeInside) {
                    bool fullyInside = true;
                    for (size_t i = 0; i < count; ++i) {
                        if (e[i] + minDe[i] < 0.0f) { fullyInside = false; break; }
                    }

                    uint32_t mask = numSamples;
                    if (!fullyInside) {
                        mask = 0;
                        for (int s = 0; s < numSamples; ++s) {
                            bool sampleIn = true;
                            for (size_t i = 0; i < count; ++i) {
                                if (e[i] + de[i][s] < 0.0f) { sampleIn = false; break; }
                            }
                            if (sampleIn) ++mask;
                        }
                    }

                    if (mask > 0) {
                        if (!isGradient) {
                            uint32_t effA = (mask == static_cast<uint32_t>(numSamples))
                                ? static_cast<uint32_t>(c0_a)
                                : ((static_cast<uint32_t>(c0_a) * mask + (numSamples / 2)) / numSamples);
                            *rowDst = blendPixel(*rowDst, static_cast<uint32_t>(c0_r),
                                                          static_cast<uint32_t>(c0_g),
                                                          static_cast<uint32_t>(c0_b),
                                                          effA);
                        } else {
                            float t = std::clamp(curT, 0.0f, 1.0f);
                            uint32_t ur = static_cast<uint32_t>(c0_r + (c1_r - c0_r) * t);
                            uint32_t ug = static_cast<uint32_t>(c0_g + (c1_g - c0_g) * t);
                            uint32_t ub = static_cast<uint32_t>(c0_b + (c1_b - c0_b) * t);
                            uint32_t ua = static_cast<uint32_t>(c0_a + (c1_a - c0_a) * t);
                            uint32_t effA = (mask == static_cast<uint32_t>(numSamples))
                                ? ua
                                : ((ua * mask + (numSamples / 2)) / numSamples);
                            *rowDst = blendPixel(*rowDst, ur, ug, ub, effA);
                        }
                    }
                }

                for (size_t i = 0; i < count; ++i) e[i] += stepX[i];
                curT += gStepTx;
            }
        }
    }

    void renderTexturedConvexPolygon(
        const Point2D* inputPts, size_t count,
        const uint8_t* rgba, int imgW, int imgH,
        Point2D p0, Point2D p1, Point2D p2, Point2D p3,
        float w0, float w1, float w2, float w3,
        float lightShade = 1.0f
    ) override {
        (void)p2;
        (void)w2;
        if (!inputPts || count < 3 || count > 32 || !rgba || imgW <= 0 || imgH <= 0 || framebuffer_.empty()) return;

        float fMinX = inputPts[0].x, fMaxX = inputPts[0].x;
        float fMinY = inputPts[0].y, fMaxY = inputPts[0].y;
        for (size_t i = 1; i < count; ++i) {
            fMinX = std::min(fMinX, inputPts[i].x);
            fMaxX = std::max(fMaxX, inputPts[i].x);
            fMinY = std::min(fMinY, inputPts[i].y);
            fMaxY = std::max(fMaxY, inputPts[i].y);
        }

        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(fMinX)));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(fMaxX)));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(fMinY)));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(fMaxY)));

        if (minX > maxX || minY > maxY) return;

        // Check signed area to determine winding
        float area = 0.0f;
        for (size_t i = 0; i < count; ++i) {
            size_t next = (i + 1) % count;
            area += (inputPts[i].x * inputPts[next].y - inputPts[next].x * inputPts[i].y);
        }
        if (std::abs(area) < 1e-4f) return;

        std::array<Point2D, 32> pts;
        if (area > 0.0f) {
            for (size_t i = 0; i < count; ++i) pts[i] = inputPts[i];
        } else {
            for (size_t i = 0; i < count; ++i) pts[i] = inputPts[count - 1 - i];
        }

        // Edge deltas
        std::array<float, 32> dx, dy, stepX;
        for (size_t i = 0; i < count; ++i) {
            size_t next = (i + 1) % count;
            dx[i] = pts[next].x - pts[i].x;
            dy[i] = pts[next].y - pts[i].y;
            stepX[i] = -dy[i];
        }

        // Setup perspective-correct plane interpolation
        float u_0 = 0.0f, v_0 = 0.0f;
        float u_1 = w1,   v_1 = 0.0f;
        float u_3 = 0.0f, v_3 = w3;

        float dX1 = p1.x - p0.x, dY1 = p1.y - p0.y;
        float dX2 = p3.x - p0.x, dY2 = p3.y - p0.y;
        float det = dX1 * dY2 - dX2 * dY1;

        float Aw = 0.0f, Bw = 0.0f;
        float Au = 0.0f, Bu = 0.0f;
        float Av = 0.0f, Bv = 0.0f;

        if (std::abs(det) > 1e-6f) {
            float invDet = 1.0f / det;
            Aw = ((w1 - w0) * dY2 - (w3 - w0) * dY1) * invDet;
            Bw = ((w3 - w0) * dX1 - (w1 - w0) * dX2) * invDet;

            Au = ((u_1 - u_0) * dY2 - (u_3 - u_0) * dY1) * invDet;
            Bu = ((u_3 - u_0) * dX1 - (u_1 - u_0) * dX2) * invDet;

            Av = ((v_1 - v_0) * dY2 - (v_3 - v_0) * dY1) * invDet;
            Bv = ((v_3 - v_0) * dX1 - (v_1 - v_0) * dX2) * invDet;
        }

        const float startPx = static_cast<float>(minX) + 0.5f;
        const float shade = std::clamp(lightShade, 0.2f, 1.5f);

        // Subpixel Sampling: 2x Fast or 4x RGSS
        const int numSamples = (antiAliasingMode_ == 1) ? 2 : 4;
        const float ox[4] = { 0.375f, -0.125f,  0.125f, -0.375f };
        const float oy[4] = {-0.125f, -0.375f,  0.375f,  0.125f };

        std::array<std::array<float, 4>, 32> de;
        std::array<float, 32> minDe, maxDe;
        for (size_t i = 0; i < count; ++i) {
            for (int s = 0; s < numSamples; ++s) {
                de[i][s] = dx[i] * oy[s] - dy[i] * ox[s];
            }
            minDe[i] = de[i][0];
            maxDe[i] = de[i][0];
            for (int s = 1; s < numSamples; ++s) {
                minDe[i] = std::min(minDe[i], de[i][s]);
                maxDe[i] = std::max(maxDe[i], de[i][s]);
            }
        }

        for (int y = minY; y <= maxY; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            std::array<float, 32> e;
            for (size_t i = 0; i < count; ++i) {
                e[i] = dx[i] * (py - pts[i].y) - dy[i] * (startPx - pts[i].x);
            }

            float curW  = w0  + Aw * (startPx - p0.x) + Bw * (py - p0.y);
            float curUp = u_0 + Au * (startPx - p0.x) + Bu * (py - p0.y);
            float curVp = v_0 + Av * (startPx - p0.x) + Bv * (py - p0.y);

            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];
            bool hadInsideOnRow = false;

            for (int x = minX; x <= maxX; ++x, ++rowDst) {
                bool maybeInside = true;
                for (size_t i = 0; i < count; ++i) {
                    if (e[i] + maxDe[i] < 0.0f) { maybeInside = false; break; }
                }
                if (!maybeInside) {
                    if (hadInsideOnRow) {
                        // Convex polygon: once we exit the right edge, no further pixels can be inside
                        break;
                    }
                    for (size_t i = 0; i < count; ++i) e[i] += stepX[i];
                    curW  += Aw;
                    curUp += Au;
                    curVp += Av;
                    continue;
                }
                hadInsideOnRow = true;

                bool fullyInside = true;
                for (size_t i = 0; i < count; ++i) {
                    if (e[i] + minDe[i] < 0.0f) { fullyInside = false; break; }
                }

                uint32_t mask = numSamples;
                if (!fullyInside) {
                    mask = 0;
                    for (int s = 0; s < numSamples; ++s) {
                        bool sampleIn = true;
                        for (size_t i = 0; i < count; ++i) {
                            if (e[i] + de[i][s] < 0.0f) { sampleIn = false; break; }
                        }
                        if (sampleIn) ++mask;
                    }
                }

                if (mask > 0) {
                    float invW = (curW > 1e-4f) ? (1.0f / curW) : 1.0f;
                    float u = std::clamp(curUp * invW, 0.0f, 1.0f);
                    float v = std::clamp(curVp * invW, 0.0f, 1.0f);

                    float fx = u * static_cast<float>(imgW - 1);
                    float fy = v * static_cast<float>(imgH - 1);
                    int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, imgW - 1);
                    int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, imgH - 1);
                    int x1 = std::min(x0 + 1, imgW - 1);
                    int y1 = std::min(y0 + 1, imgH - 1);
                    float wx = fx - std::floor(fx);
                    float wy = fy - std::floor(fy);

                    const uint8_t* p00 = &rgba[(y0 * imgW + x0) * 4];
                    const uint8_t* p10 = &rgba[(y0 * imgW + x1) * 4];
                    const uint8_t* p01 = &rgba[(y1 * imgW + x0) * 4];
                    const uint8_t* p11 = &rgba[(y1 * imgW + x1) * 4];

                    float r0 = p00[0] * (1.0f - wx) + p10[0] * wx;
                    float r1 = p01[0] * (1.0f - wx) + p10[0] * wx;
                    float g0 = p00[1] * (1.0f - wx) + p10[1] * wx;
                    float g1 = p01[1] * (1.0f - wx) + p11[1] * wx;
                    float b0 = p00[2] * (1.0f - wx) + p10[2] * wx;
                    float b1 = p01[2] * (1.0f - wx) + p11[2] * wx;
                    float a0 = p00[3] * (1.0f - wx) + p10[3] * wx;
                    float a1 = p01[3] * (1.0f - wx) + p11[3] * wx;

                    float r = (r0 * (1.0f - wy) + r1 * wy) * shade;
                    float g = (g0 * (1.0f - wy) + g1 * wy) * shade;
                    float b = (b0 * (1.0f - wy) + b1 * wy) * shade;
                    float rawA = a0 * (1.0f - wy) + a1 * wy;

                    uint32_t ur = static_cast<uint32_t>(std::clamp(r, 0.0f, 255.0f));
                    uint32_t ug = static_cast<uint32_t>(std::clamp(g, 0.0f, 255.0f));
                    uint32_t ub = static_cast<uint32_t>(std::clamp(b, 0.0f, 255.0f));
                    uint32_t ua = static_cast<uint32_t>(std::clamp(rawA, 0.0f, 255.0f));

                    uint32_t effA = (mask == static_cast<uint32_t>(numSamples))
                        ? ua
                        : ((ua * mask + (numSamples / 2)) / numSamples);

                    *rowDst = blendPixel(*rowDst, ur, ug, ub, effA);
                }

                for (size_t i = 0; i < count; ++i) e[i] += stepX[i];
                curW  += Aw;
                curUp += Au;
                curVp += Av;
            }
        }
    }

    void renderTexturedConvexPolygonARGB(
        const Point2D* inputPts, size_t count,
        const uint32_t* argb32, int imgW, int imgH,
        Point2D p0, Point2D p1, Point2D p2, Point2D p3,
        float w0, float w1, float w2, float w3,
        float lightShade = 1.0f
    ) override {
        (void)p2;
        (void)w2;
        if (!inputPts || count < 3 || count > 32 || !argb32 || imgW <= 0 || imgH <= 0 || framebuffer_.empty()) return;

        float fMinX = inputPts[0].x, fMaxX = inputPts[0].x;
        float fMinY = inputPts[0].y, fMaxY = inputPts[0].y;
        for (size_t i = 1; i < count; ++i) {
            fMinX = std::min(fMinX, inputPts[i].x);
            fMaxX = std::max(fMaxX, inputPts[i].x);
            fMinY = std::min(fMinY, inputPts[i].y);
            fMaxY = std::max(fMaxY, inputPts[i].y);
        }

        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(fMinX)));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(fMaxX)));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(fMinY)));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(fMaxY)));

        if (minX > maxX || minY > maxY) return;

        // Check signed area to determine winding
        float area = 0.0f;
        for (size_t i = 0; i < count; ++i) {
            size_t next = (i + 1) % count;
            area += (inputPts[i].x * inputPts[next].y - inputPts[next].x * inputPts[i].y);
        }
        if (std::abs(area) < 1e-4f) return;

        std::array<Point2D, 32> pts;
        if (area > 0.0f) {
            for (size_t i = 0; i < count; ++i) pts[i] = inputPts[i];
        } else {
            for (size_t i = 0; i < count; ++i) pts[i] = inputPts[count - 1 - i];
        }

        // Edge deltas
        std::array<float, 32> dx, dy, stepX;
        for (size_t i = 0; i < count; ++i) {
            size_t next = (i + 1) % count;
            dx[i] = pts[next].x - pts[i].x;
            dy[i] = pts[next].y - pts[i].y;
            stepX[i] = -dy[i];
        }

        // Setup perspective-correct plane interpolation
        float u_0 = 0.0f, v_0 = 0.0f;
        float u_1 = w1,   v_1 = 0.0f;
        float u_3 = 0.0f, v_3 = w3;

        float dX1 = p1.x - p0.x, dY1 = p1.y - p0.y;
        float dX2 = p3.x - p0.x, dY2 = p3.y - p0.y;
        float det = dX1 * dY2 - dX2 * dY1;

        float Aw = 0.0f, Bw = 0.0f;
        float Au = 0.0f, Bu = 0.0f;
        float Av = 0.0f, Bv = 0.0f;

        if (std::abs(det) > 1e-6f) {
            float invDet = 1.0f / det;
            Aw = ((w1 - w0) * dY2 - (w3 - w0) * dY1) * invDet;
            Bw = ((w3 - w0) * dX1 - (w1 - w0) * dX2) * invDet;

            Au = ((u_1 - u_0) * dY2 - (u_3 - u_0) * dY1) * invDet;
            Bu = ((u_3 - u_0) * dX1 - (u_1 - u_0) * dX2) * invDet;

            Av = ((v_1 - v_0) * dY2 - (v_3 - v_0) * dY1) * invDet;
            Bv = ((v_3 - v_0) * dX1 - (v_1 - v_0) * dX2) * invDet;
        }

        const float startPx = static_cast<float>(minX) + 0.5f;
        const float shade = std::clamp(lightShade, 0.2f, 1.5f);
        const uint32_t ishade = static_cast<uint32_t>(shade * 256.0f);
        const bool applyShade = (std::abs(shade - 1.0f) > 0.01f);

        // Subpixel Sampling: 2x Fast or 4x RGSS
        const int numSamples = (antiAliasingMode_ == 1) ? 2 : 4;
        const float ox[4] = { 0.375f, -0.125f,  0.125f, -0.375f };
        const float oy[4] = {-0.125f, -0.375f,  0.375f,  0.125f };

        std::array<std::array<float, 4>, 32> de;
        std::array<float, 32> minDe, maxDe;
        for (size_t i = 0; i < count; ++i) {
            for (int s = 0; s < numSamples; ++s) {
                de[i][s] = dx[i] * oy[s] - dy[i] * ox[s];
            }
            minDe[i] = de[i][0];
            maxDe[i] = de[i][0];
            for (int s = 1; s < numSamples; ++s) {
                minDe[i] = std::min(minDe[i], de[i][s]);
                maxDe[i] = std::max(maxDe[i], de[i][s]);
            }
        }

        const float fImgW = static_cast<float>(imgW - 1);
        const float fImgH = static_cast<float>(imgH - 1);

        for (int y = minY; y <= maxY; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            std::array<float, 32> e;
            for (size_t i = 0; i < count; ++i) {
                e[i] = dx[i] * (py - pts[i].y) - dy[i] * (startPx - pts[i].x);
            }

            float curW  = w0  + Aw * (startPx - p0.x) + Bw * (py - p0.y);
            float curUp = u_0 + Au * (startPx - p0.x) + Bu * (py - p0.y);
            float curVp = v_0 + Av * (startPx - p0.x) + Bv * (py - p0.y);

            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];
            bool hadInsideOnRow = false;

            for (int x = minX; x <= maxX; ++x, ++rowDst) {
                bool maybeInside = true;
                for (size_t i = 0; i < count; ++i) {
                    if (e[i] + maxDe[i] < 0.0f) { maybeInside = false; break; }
                }
                if (!maybeInside) {
                    if (hadInsideOnRow) {
                        break;
                    }
                    for (size_t i = 0; i < count; ++i) e[i] += stepX[i];
                    curW  += Aw;
                    curUp += Au;
                    curVp += Av;
                    continue;
                }
                hadInsideOnRow = true;

                bool fullyInside = true;
                for (size_t i = 0; i < count; ++i) {
                    if (e[i] + minDe[i] < 0.0f) { fullyInside = false; break; }
                }

                uint32_t mask = numSamples;
                if (!fullyInside) {
                    mask = 0;
                    for (int s = 0; s < numSamples; ++s) {
                        bool sampleIn = true;
                        for (size_t i = 0; i < count; ++i) {
                            if (e[i] + de[i][s] < 0.0f) { sampleIn = false; break; }
                        }
                        if (sampleIn) ++mask;
                    }
                }

                if (mask > 0) {
                    float invW = (curW > 1e-4f) ? (1.0f / curW) : 1.0f;
                    float u = std::clamp(curUp * invW, 0.0f, 1.0f);
                    float v = std::clamp(curVp * invW, 0.0f, 1.0f);

                    float fx = u * fImgW;
                    float fy = v * fImgH;
                    int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, imgW - 1);
                    int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, imgH - 1);
                    int x1 = std::min(x0 + 1, imgW - 1);
                    int y1 = std::min(y0 + 1, imgH - 1);
                    float wx = fx - std::floor(fx);
                    float wy = fy - std::floor(fy);

                    const uint32_t* srcRow0 = &argb32[y0 * imgW];
                    const uint32_t* srcRow1 = &argb32[y1 * imgW];
                    uint32_t c00 = srcRow0[x0], c10 = srcRow0[x1];
                    uint32_t c01 = srcRow1[x0], c11 = srcRow1[x1];

                    uint32_t iwx = static_cast<uint32_t>(wx * 256.0f);
                    uint32_t iwy = static_cast<uint32_t>(wy * 256.0f);
                    uint32_t iwx_inv = 256u - iwx;
                    uint32_t iwy_inv = 256u - iwy;

                    uint32_t w00 = iwx_inv * iwy_inv;
                    uint32_t w10 = iwx     * iwy_inv;
                    uint32_t w01 = iwx_inv * iwy;
                    uint32_t w11 = iwx     * iwy;

                    uint32_t r = (((c00 >> 16) & 0xFF) * w00 + ((c10 >> 16) & 0xFF) * w10 +
                                  ((c01 >> 16) & 0xFF) * w01 + ((c11 >> 16) & 0xFF) * w11) >> 16;
                    uint32_t g = (((c00 >> 8)  & 0xFF) * w00 + ((c10 >> 8)  & 0xFF) * w10 +
                                  ((c01 >> 8)  & 0xFF) * w01 + ((c11 >> 8)  & 0xFF) * w11) >> 16;
                    uint32_t b = (((c00 & 0xFF)         * w00 + (c10 & 0xFF)         * w10 +
                                   (c01 & 0xFF)         * w01 + (c11 & 0xFF)         * w11) >> 16);
                    uint32_t rawA = (((c00 >> 24) & 0xFF) * w00 + ((c10 >> 24) & 0xFF) * w10 +
                                     ((c01 >> 24) & 0xFF) * w01 + ((c11 >> 24) & 0xFF) * w11) >> 16;

                    if (applyShade) {
                        r = std::min(255u, (r * ishade) >> 8);
                        g = std::min(255u, (g * ishade) >> 8);
                        b = std::min(255u, (b * ishade) >> 8);
                    }

                    uint32_t effA = (mask == static_cast<uint32_t>(numSamples))
                        ? rawA
                        : ((rawA * mask + (numSamples / 2)) / numSamples);

                    *rowDst = blendPixel(*rowDst, r, g, b, effA);
                }

                for (size_t i = 0; i < count; ++i) e[i] += stepX[i];
                curW  += Aw;
                curUp += Au;
                curVp += Av;
            }
        }
    }

    void renderTexturedRoundedRect(
        float x, float y, float w, float h, float radius,
        const uint32_t* argb32, int imgW, int imgH,
        float opacity = 1.0f
    ) override {
        if (!argb32 || imgW <= 0 || imgH <= 0 || w <= 0.0f || h <= 0.0f || framebuffer_.empty()) return;

        float fMinX = x, fMaxX = x + w;
        float fMinY = y, fMaxY = y + h;

        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(fMinX)));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(fMaxX)));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(fMinY)));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(fMaxY)));

        if (minX > maxX || minY > maxY) return;

        float halfW = w * 0.5f;
        float halfH = h * 0.5f;
        float cx = x + halfW;
        float cy = y + halfH;
        float rad = std::clamp(radius, 0.0f, std::min(halfW, halfH));
        float innerW = halfW - rad;
        float innerH = halfH - rad;
        float radSq = rad * rad;

        float invW = 1.0f / w;
        float invH = 1.0f / h;

        const int numSamples = (antiAliasingMode_ == 0) ? 1 : ((antiAliasingMode_ == 1) ? 2 : 4);
        const float ox[4] = { 0.375f, -0.125f,  0.125f, -0.375f };
        const float oy[4] = {-0.125f, -0.375f,  0.375f,  0.125f };

        float texScaleX = static_cast<float>(imgW) * invW;
        float texScaleY = static_cast<float>(imgH) * invH;
        uint32_t opInt = static_cast<uint32_t>(std::clamp(opacity, 0.0f, 1.0f) * 255.0f);

        for (int curY = minY; curY <= maxY; ++curY) {
            float py = static_cast<float>(curY) + 0.5f;
            float qy = std::abs(py - cy) - innerH;
            if (qy > rad + 0.6f) continue;

            float rowExt = (qy <= 0.0f) ? halfW : (innerW + std::sqrt(std::max(0.0f, radSq - qy * qy)));
            float rowMinX = cx - rowExt;
            float rowMaxX = cx + rowExt;

            int rStart = std::max(minX, static_cast<int>(std::floor(rowMinX - 0.5f)));
            int rEnd   = std::min(maxX, static_cast<int>(std::ceil(rowMaxX + 0.5f)));
            if (rStart > rEnd) continue;

            uint32_t* rowDst = &framebuffer_[curY * viewportWidth_ + rStart];

            if (antiAliasingMode_ == 0) {
                // Point-sampled nearest-neighbor fast path
                int texY = std::clamp(static_cast<int>((py - y) * texScaleY), 0, imgH - 1);
                const uint32_t* srcRow = &argb32[texY * imgW];

                for (int curX = rStart; curX <= rEnd; ++curX, ++rowDst) {
                    float px = static_cast<float>(curX) + 0.5f;
                    int texX = std::clamp(static_cast<int>((px - x) * texScaleX), 0, imgW - 1);
                    uint32_t srcCol = srcRow[texX];
                    uint32_t sa = (srcCol >> 24) & 0xFF;
                    if (sa == 0) continue;

                    if (opInt < 255) {
                        sa = (sa * opInt) >> 8;
                    }

                    if (px >= rowMinX + 0.75f && px <= rowMaxX - 0.75f) {
                        if (sa == 255 && blendMode_ == BlendMode::Normal) {
                            *rowDst = srcCol;
                        } else {
                            *rowDst = blendPixel(*rowDst, (srcCol >> 16) & 0xFF, (srcCol >> 8) & 0xFF, srcCol & 0xFF, sa);
                        }
                        continue;
                    }

                    if (px >= rowMinX && px <= rowMaxX) {
                        *rowDst = blendPixel(*rowDst, (srcCol >> 16) & 0xFF, (srcCol >> 8) & 0xFF, srcCol & 0xFF, sa);
                    }
                }
            } else {
                // High-Quality Bilinear filtered path (AA modes 1 and 2)
                float fy = (py - y) * texScaleY - 0.5f;
                int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, imgH - 1);
                int y1 = std::min(y0 + 1, imgH - 1);
                uint32_t iwy = static_cast<uint32_t>(std::clamp(fy - std::floor(fy), 0.0f, 1.0f) * 256.0f);
                uint32_t invWy = 256 - iwy;

                const uint32_t* srcRow0 = &argb32[y0 * imgW];
                const uint32_t* srcRow1 = &argb32[y1 * imgW];

                for (int curX = rStart; curX <= rEnd; ++curX, ++rowDst) {
                    float px = static_cast<float>(curX) + 0.5f;
                    float fx = (px - x) * texScaleX - 0.5f;
                    int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, imgW - 1);
                    int x1 = std::min(x0 + 1, imgW - 1);
                    uint32_t iwx = static_cast<uint32_t>(std::clamp(fx - std::floor(fx), 0.0f, 1.0f) * 256.0f);
                    uint32_t invWx = 256 - iwx;

                    uint32_t p00 = srcRow0[x0], p10 = srcRow0[x1];
                    uint32_t p01 = srcRow1[x0], p11 = srcRow1[x1];

                    uint32_t tr = ((p00 >> 16) & 0xFF) * invWx + ((p10 >> 16) & 0xFF) * iwx;
                    uint32_t tg = ((p00 >> 8)  & 0xFF) * invWx + ((p10 >> 8)  & 0xFF) * iwx;
                    uint32_t tb = (p00         & 0xFF) * invWx + (p10         & 0xFF) * iwx;
                    uint32_t ta = ((p00 >> 24) & 0xFF) * invWx + ((p10 >> 24) & 0xFF) * iwx;

                    uint32_t br = ((p01 >> 16) & 0xFF) * invWx + ((p11 >> 16) & 0xFF) * iwx;
                    uint32_t bg = ((p01 >> 8)  & 0xFF) * invWx + ((p11 >> 8)  & 0xFF) * iwx;
                    uint32_t bb = (p01         & 0xFF) * invWx + (p11         & 0xFF) * iwx;
                    uint32_t ba = ((p01 >> 24) & 0xFF) * invWx + ((p11 >> 24) & 0xFF) * iwx;

                    uint32_t sr = (tr * invWy + br * iwy) >> 16;
                    uint32_t sg = (tg * invWy + bg * iwy) >> 16;
                    uint32_t sb = (tb * invWy + bb * iwy) >> 16;
                    uint32_t sa = (ta * invWy + ba * iwy) >> 16;
                    if (sa == 0) continue;

                    if (opInt < 255) {
                        sa = (sa * opInt) >> 8;
                    }

                    uint32_t srcCol = (sa << 24) | (sr << 16) | (sg << 8) | sb;

                    // Interior span
                    if (px >= rowMinX + 0.75f && px <= rowMaxX - 0.75f) {
                        if (sa == 255 && blendMode_ == BlendMode::Normal) {
                            *rowDst = srcCol;
                        } else {
                            *rowDst = blendPixel(*rowDst, sr, sg, sb, sa);
                        }
                        continue;
                    }

                    // Silhouette boundary pixel: evaluate antialiased corner samples
                    uint32_t mask = 0;
                    for (int s = 0; s < numSamples; ++s) {
                        float spx = px + ox[s];
                        float spy = py + oy[s];
                        float sqx = std::abs(spx - cx) - innerW;
                        float sqy = std::abs(spy - cy) - innerH;
                        if (sqx <= 0.0f || sqy <= 0.0f) {
                            if (sqx <= rad && sqy <= rad) ++mask;
                        } else {
                            if (sqx * sqx + sqy * sqy <= radSq) ++mask;
                        }
                    }

                    if (mask > 0) {
                        uint32_t effA = (mask == static_cast<uint32_t>(numSamples))
                            ? sa
                            : ((sa * mask + (numSamples / 2)) / numSamples);
                        *rowDst = blendPixel(*rowDst, sr, sg, sb, effA);
                    }
                }
            }
        }
    }

private:
    void rasterizeRoundedRect(const Vertex2D& q0, const Vertex2D& q1, const Vertex2D& q2, const Vertex2D& q3, float radius) {
        float fMinX = std::min({q0.x, q1.x, q2.x, q3.x});
        float fMaxX = std::max({q0.x, q1.x, q2.x, q3.x});
        float fMinY = std::min({q0.y, q1.y, q2.y, q3.y});
        float fMaxY = std::max({q0.y, q1.y, q2.y, q3.y});

        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(fMinX)));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(fMaxX)));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(fMinY)));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(fMaxY)));

        if (minX > maxX || minY > maxY) return;

        float halfW = (fMaxX - fMinX) * 0.5f;
        float halfH = (fMaxY - fMinY) * 0.5f;
        float cx = fMinX + halfW;
        float cy = fMinY + halfH;
        float outset = q0.v;
        if (outset > 0.5f) {
            float baseHalfW = std::max(0.0f, halfW - outset);
            float baseHalfH = std::max(0.0f, halfH - outset);
            float baseRad = std::clamp(radius, 0.0f, std::min(baseHalfW, baseHalfH));
            float innerSoft = outset * 0.35f;
            float invSpan = 1.0f / (outset + innerSoft);
            uint32_t ur = static_cast<uint32_t>(q0.color & 0xFF);
            uint32_t ug = static_cast<uint32_t>((q0.color >> 8) & 0xFF);
            uint32_t ub = static_cast<uint32_t>((q0.color >> 16) & 0xFF);
            float baseA = static_cast<float>((q0.color >> 24) & 0xFF) * (1.0f / 255.0f);
            auto evalSdf = [&](float lx, float ly) noexcept -> float {
                float dx = std::abs(lx);
                float dy = std::abs(ly);
                if (radius <= 0.05f) {
                    float qx = dx - baseHalfW;
                    float qy = dy - baseHalfH;
                    if (qx > 0.0f || qy > 0.0f) {
                        float mx = std::max(qx, 0.0f);
                        float my = std::max(qy, 0.0f);
                        float euc = std::sqrt(mx * mx + my * my);
                        return std::max(qx, qy) * 0.70f + euc * 0.30f;
                    }
                    return std::max(qx, qy);
                }
                float qx = dx - baseHalfW + baseRad;
                float qy = dy - baseHalfH + baseRad;
                float mx = std::max(qx, 0.0f);
                float my = std::max(qy, 0.0f);
                return std::sqrt(mx * mx + my * my) + std::min(std::max(qx, qy), 0.0f) - baseRad;
            };
            for (int y = minY; y <= maxY; ++y) {
                float ly = (static_cast<float>(y) + 0.5f) - cy;
                const size_t rowOffset = static_cast<size_t>(y) * viewportWidth_ + minX;
                uint32_t* rowDst = &framebuffer_[rowOffset];
                for (int x = minX; x <= maxX; ++x, ++rowDst) {
                    float lx = (static_cast<float>(x) + 0.5f) - cx;
                    float sdf = evalSdf(lx, ly);
                    float t = std::clamp((outset - sdf) * invSpan, 0.0f, 1.0f);
                    float alpha = t * t * (3.0f - 2.0f * t);
                    float aCurr = baseA * alpha;
                    uint32_t ua = static_cast<uint32_t>(std::clamp(aCurr * 255.0f + 0.5f, 0.0f, 255.0f));
                    if (ua > 0) {
                        if (renderingToShadow_) {
                            size_t idx = rowOffset + static_cast<size_t>(x - minX);
                            if (idx < shadowBuf_.size()) {
                                shadowBuf_[idx] = std::max(shadowBuf_[idx], static_cast<uint8_t>(ua));
                            }
                        } else {
                            *rowDst = blendPixel(*rowDst, ur, ug, ub, ua);
                        }
                    }
                }
            }
            return;
        }
        float rad = std::clamp(radius, 0.0f, std::min(halfW, halfH));
        float innerW = halfW - rad;
        float innerH = halfH - rad;
        float radSq = rad * rad;

        bool isSolid = (q0.color == q2.color);
        float c0_r = static_cast<float>(q0.color & 0xFF);
        float c0_g = static_cast<float>((q0.color >> 8) & 0xFF);
        float c0_b = static_cast<float>((q0.color >> 16) & 0xFF);
        float c0_a = static_cast<float>((q0.color >> 24) & 0xFF);

        float c1_r = static_cast<float>(q2.color & 0xFF);
        float c1_g = static_cast<float>((q2.color >> 8) & 0xFF);
        float c1_b = static_cast<float>((q2.color >> 16) & 0xFF);
        float c1_a = static_cast<float>((q2.color >> 24) & 0xFF);

        float invH = (fMaxY > fMinY) ? (1.0f / (fMaxY - fMinY)) : 1.0f;

        const int numSamples = (antiAliasingMode_ == 0) ? 1 : ((antiAliasingMode_ == 1) ? 2 : 4);
        const float ox[4] = { 0.375f, -0.125f,  0.125f, -0.375f };
        const float oy[4] = {-0.125f, -0.375f,  0.375f,  0.125f };

        for (int y = minY; y <= maxY; ++y) {
            float py = static_cast<float>(y) + 0.5f;
            float qy = std::abs(py - cy) - innerH;
            if (qy > rad + 0.6f) continue;

            float r, g, b, a;
            if (isSolid) {
                r = c0_r; g = c0_g; b = c0_b; a = c0_a;
            } else {
                float t = std::clamp((py - fMinY) * invH, 0.0f, 1.0f);
                r = c0_r + (c1_r - c0_r) * t;
                g = c0_g + (c1_g - c0_g) * t;
                b = c0_b + (c1_b - c0_b) * t;
                a = c0_a + (c1_a - c0_a) * t;
            }

            uint32_t ur = static_cast<uint32_t>(std::clamp(r, 0.0f, 255.0f));
            uint32_t ug = static_cast<uint32_t>(std::clamp(g, 0.0f, 255.0f));
            uint32_t ub = static_cast<uint32_t>(std::clamp(b, 0.0f, 255.0f));
            uint32_t ua = static_cast<uint32_t>(std::clamp(a, 0.0f, 255.0f));
            if (ua == 0) continue;

            float rowExt = (qy <= 0.0f) ? halfW : (innerW + std::sqrt(std::max(0.0f, radSq - qy * qy)));
            float rowMinX = cx - rowExt;
            float rowMaxX = cx + rowExt;

            int rStart = std::max(minX, static_cast<int>(std::floor(rowMinX - 0.5f)));
            int rEnd   = std::min(maxX, static_cast<int>(std::ceil(rowMaxX + 0.5f)));
            if (rStart > rEnd) continue;

            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + rStart];

            for (int x = rStart; x <= rEnd; ++x, ++rowDst) {
                float px = static_cast<float>(x) + 0.5f;

                // Quick interior check: strictly inside horizontal span by > 0.75px
                if (px >= rowMinX + 0.75f && px <= rowMaxX - 0.75f) {
                    *rowDst = blendPixel(*rowDst, ur, ug, ub, ua);
                    continue;
                }

                // Silhouette boundary pixel: evaluate subpixel samples
                uint32_t mask = 0;
                if (antiAliasingMode_ == 0) {
                    float spx = px;
                    float spy = py;
                    float sqx = std::abs(spx - cx) - innerW;
                    float sqy = std::abs(spy - cy) - innerH;
                    if (sqx <= 0.0f && sqy <= 0.0f) {
                        mask = 1;
                    } else if (sqx <= 0.0f) {
                        if (sqy <= rad) mask = 1;
                    } else if (sqy <= 0.0f) {
                        if (sqx <= rad) mask = 1;
                    } else if (sqx * sqx + sqy * sqy <= radSq) {
                        mask = 1;
                    }
                } else {
                    for (int s = 0; s < numSamples; ++s) {
                        float spx = px + ox[s];
                        float spy = py + oy[s];
                        float sqx = std::abs(spx - cx) - innerW;
                        float sqy = std::abs(spy - cy) - innerH;
                        if (sqx <= 0.0f && sqy <= 0.0f) {
                            ++mask;
                        } else if (sqx <= 0.0f) {
                            if (sqy <= rad) ++mask;
                        } else if (sqy <= 0.0f) {
                            if (sqx <= rad) ++mask;
                        } else if (sqx * sqx + sqy * sqy <= radSq) {
                            ++mask;
                        }
                    }
                }

                if (mask > 0) {
                    uint32_t effA = (mask == static_cast<uint32_t>(numSamples)) ? ua : ((ua * mask + (numSamples / 2)) / numSamples);
                    *rowDst = blendPixel(*rowDst, ur, ug, ub, effA);
                }
            }
        }
    }

    void rasterizeQuad(const Vertex2D& q0, const Vertex2D& q1, const Vertex2D& q2, const Vertex2D& q3) {
        float fMinX = std::min({q0.x, q1.x, q2.x, q3.x});
        float fMaxX = std::max({q0.x, q1.x, q2.x, q3.x});
        float fMinY = std::min({q0.y, q1.y, q2.y, q3.y});
        float fMaxY = std::max({q0.y, q1.y, q2.y, q3.y});

        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(fMinX)));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(fMaxX)));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(fMinY)));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(fMaxY)));

        if (minX > maxX || minY > maxY) return;

        // Check if this is an axis-aligned solid or vertically gradient rectangle
        bool isAxisAligned = (std::abs(q0.y - q1.y) < 0.01f && std::abs(q1.x - q2.x) < 0.01f &&
                              std::abs(q2.y - q3.y) < 0.01f && std::abs(q3.x - q0.x) < 0.01f);

        if (isAxisAligned) {
            if (antiAliasingMode_ == 0 || q0.mode == 5) {
                // Integer-snapped fast path for No-AA mode or un-antialiased meshes
                int rMinX = std::max(clipMinX, static_cast<int>(std::round(fMinX)));
                int rMaxX = std::min(clipMaxX, static_cast<int>(std::round(fMaxX)) - 1);
                int rMinY = std::max(clipMinY, static_cast<int>(std::round(fMinY)));
                int rMaxY = std::min(clipMaxY, static_cast<int>(std::round(fMaxY)) - 1);

                if (rMinX <= rMaxX && rMinY <= rMaxY) {
                    if (q0.mode == 0 && q0.color == q1.color && q0.color == q2.color && q0.color == q3.color) {
                        // Solid Axis-Aligned Rectangle
                        uint32_t a = (q0.color >> 24) & 0xFF;
                        uint32_t c_r = q0.color & 0xFF;
                        uint32_t c_g = (q0.color >> 8) & 0xFF;
                        uint32_t c_b = (q0.color >> 16) & 0xFF;

                        if (blendMode_ == BlendMode::Normal && a >= 255) {
                            uint32_t col = (0xFF << 24) | (c_r << 16) | (c_g << 8) | c_b;
                            int count = rMaxX - rMinX + 1;
                            for (int y = rMinY; y <= rMaxY; ++y) {
                                std::fill_n(&framebuffer_[y * viewportWidth_ + rMinX], count, col);
                            }
                            return;
                        } else if (a > 0) {
                            for (int y = rMinY; y <= rMaxY; ++y) {
                                uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + rMinX];
                                for (int x = rMinX; x <= rMaxX; ++x, ++rowDst) {
                                    *rowDst = blendPixel(*rowDst, c_r, c_g, c_b, a);
                                }
                            }
                            return;
                        }
                    } else if (q0.mode == 0 && q0.color == q1.color && q2.color == q3.color) {
                        // Vertical Gradient Axis-Aligned Rectangle
                        float c0_r = static_cast<float>(q0.color & 0xFF);
                        float c0_g = static_cast<float>((q0.color >> 8) & 0xFF);
                        float c0_b = static_cast<float>((q0.color >> 16) & 0xFF);
                        float c0_a = static_cast<float>((q0.color >> 24) & 0xFF);

                        float c1_r = static_cast<float>(q2.color & 0xFF);
                        float c1_g = static_cast<float>((q2.color >> 8) & 0xFF);
                        float c1_b = static_cast<float>((q2.color >> 16) & 0xFF);
                        float c1_a = static_cast<float>((q2.color >> 24) & 0xFF);

                        float invH = (fMaxY > fMinY) ? (1.0f / (fMaxY - fMinY)) : 1.0f;
                        int count = rMaxX - rMinX + 1;
                        for (int y = rMinY; y <= rMaxY; ++y) {
                            float t = std::clamp((static_cast<float>(y) + 0.5f - fMinY) * invH, 0.0f, 1.0f);
                            float r = c0_r + (c1_r - c0_r) * t;
                            float g = c0_g + (c1_g - c0_g) * t;
                            float b = c0_b + (c1_b - c0_b) * t;
                            float a = c0_a + (c1_a - c0_a) * t;

                            uint32_t ur = static_cast<uint32_t>(std::clamp(r, 0.0f, 255.0f));
                            uint32_t ug = static_cast<uint32_t>(std::clamp(g, 0.0f, 255.0f));
                            uint32_t ub = static_cast<uint32_t>(std::clamp(b, 0.0f, 255.0f));
                            uint32_t ua = static_cast<uint32_t>(std::clamp(a, 0.0f, 255.0f));

                            if (blendMode_ == BlendMode::Normal && ua >= 255) {
                                uint32_t col = (0xFF << 24) | (ur << 16) | (ug << 8) | ub;
                                std::fill_n(&framebuffer_[y * viewportWidth_ + rMinX], count, col);
                            } else if (ua > 0) {
                                uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + rMinX];
                                for (int x = rMinX; x <= rMaxX; ++x, ++rowDst) {
                                    *rowDst = blendPixel(*rowDst, ur, ug, ub, ua);
                                }
                            }
                        }
                        return;
                    } else if (q0.mode == 0 && q0.color == q3.color && q1.color == q2.color) {
                        // Horizontal Gradient Axis-Aligned Rectangle
                        float c0_r = static_cast<float>(q0.color & 0xFF);
                        float c0_g = static_cast<float>((q0.color >> 8) & 0xFF);
                        float c0_b = static_cast<float>((q0.color >> 16) & 0xFF);
                        float c0_a = static_cast<float>((q0.color >> 24) & 0xFF);

                        float c1_r = static_cast<float>(q1.color & 0xFF);
                        float c1_g = static_cast<float>((q1.color >> 8) & 0xFF);
                        float c1_b = static_cast<float>((q1.color >> 16) & 0xFF);
                        float c1_a = static_cast<float>((q1.color >> 24) & 0xFF);

                        float invW = (fMaxX > fMinX) ? (1.0f / (fMaxX - fMinX)) : 1.0f;
                        for (int y = rMinY; y <= rMaxY; ++y) {
                            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + rMinX];
                            for (int x = rMinX; x <= rMaxX; ++x, ++rowDst) {
                                float t = std::clamp((static_cast<float>(x) + 0.5f - fMinX) * invW, 0.0f, 1.0f);
                                float r = c0_r + (c1_r - c0_r) * t;
                                float g = c0_g + (c1_g - c0_g) * t;
                                float b = c0_b + (c1_b - c0_b) * t;
                                float a = c0_a + (c1_a - c0_a) * t;

                                uint32_t ur = static_cast<uint32_t>(std::clamp(r, 0.0f, 255.0f));
                                uint32_t ug = static_cast<uint32_t>(std::clamp(g, 0.0f, 255.0f));
                                uint32_t ub = static_cast<uint32_t>(std::clamp(b, 0.0f, 255.0f));
                                uint32_t ua = static_cast<uint32_t>(std::clamp(a, 0.0f, 255.0f));

                                if (ua > 0) {
                                    *rowDst = blendPixel(*rowDst, ur, ug, ub, ua);
                                }
                            }
                        }
                        return;
                    }
                }
            } else {
                // Analytical Subpixel Continuous Box Coverage for Anti-Aliased Rendering (antiAliasingMode_ > 0)
                int pMinX = std::max(clipMinX, static_cast<int>(std::floor(fMinX)));
                int pMaxX = std::min(clipMaxX, static_cast<int>(std::ceil(fMaxX)) - 1);
                int pMinY = std::max(clipMinY, static_cast<int>(std::floor(fMinY)));
                int pMaxY = std::min(clipMaxY, static_cast<int>(std::ceil(fMaxY)) - 1);

                if (pMinX <= pMaxX && pMinY <= pMaxY) {
                    if (q0.mode == 0 && q0.color == q1.color && q0.color == q2.color && q0.color == q3.color) {
                        // Solid Axis-Aligned Rectangle with Analytical Subpixel Edges
                        uint32_t a = (q0.color >> 24) & 0xFF;
                        if (a == 0) return;
                        uint32_t c_r = q0.color & 0xFF;
                        uint32_t c_g = (q0.color >> 8) & 0xFF;
                        uint32_t c_b = (q0.color >> 16) & 0xFF;

                        float covX_left  = (pMinX == pMaxX) ? std::clamp(fMaxX - fMinX, 0.0f, 1.0f)
                                                            : std::clamp(static_cast<float>(pMinX + 1) - fMinX, 0.0f, 1.0f);
                        float covX_right = (pMinX == pMaxX) ? covX_left
                                                            : std::clamp(fMaxX - static_cast<float>(pMaxX), 0.0f, 1.0f);

                        for (int y = pMinY; y <= pMaxY; ++y) {
                            float cy;
                            if (pMinY == pMaxY) {
                                cy = std::clamp(fMaxY - fMinY, 0.0f, 1.0f);
                            } else if (y == pMinY) {
                                cy = std::clamp(static_cast<float>(pMinY + 1) - fMinY, 0.0f, 1.0f);
                            } else if (y == pMaxY) {
                                cy = std::clamp(fMaxY - static_cast<float>(pMaxY), 0.0f, 1.0f);
                            } else {
                                cy = 1.0f;
                            }

                            if (cy <= 0.001f) continue;

                            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + pMinX];

                            if (pMinX == pMaxX) {
                                float cov = covX_left * cy;
                                uint32_t effA = static_cast<uint32_t>(std::round(static_cast<float>(a) * cov));
                                if (effA > 0) {
                                    if (blendMode_ == BlendMode::Normal && effA >= 255) {
                                        *rowDst = (0xFF << 24) | (c_r << 16) | (c_g << 8) | c_b;
                                    } else {
                                        *rowDst = blendPixel(*rowDst, c_r, c_g, c_b, effA);
                                    }
                                }
                            } else {
                                // Left boundary pixel (x = pMinX)
                                float covL = covX_left * cy;
                                uint32_t effAL = static_cast<uint32_t>(std::round(static_cast<float>(a) * covL));
                                if (effAL > 0) {
                                    if (blendMode_ == BlendMode::Normal && effAL >= 255) {
                                        rowDst[0] = (0xFF << 24) | (c_r << 16) | (c_g << 8) | c_b;
                                    } else {
                                        rowDst[0] = blendPixel(rowDst[0], c_r, c_g, c_b, effAL);
                                    }
                                }

                                // Interior pixels (pMinX + 1 .. pMaxX - 1)
                                int innerCount = pMaxX - pMinX - 1;
                                if (innerCount > 0) {
                                    float covMid = cy; // covX is strictly 1.0f inside
                                    uint32_t effAMid = static_cast<uint32_t>(std::round(static_cast<float>(a) * covMid));
                                    if (effAMid > 0) {
                                        if (blendMode_ == BlendMode::Normal && effAMid >= 255) {
                                            uint32_t col = (0xFF << 24) | (c_r << 16) | (c_g << 8) | c_b;
                                            std::fill_n(rowDst + 1, innerCount, col);
                                        } else {
                                            for (int i = 1; i <= innerCount; ++i) {
                                                rowDst[i] = blendPixel(rowDst[i], c_r, c_g, c_b, effAMid);
                                            }
                                        }
                                    }
                                }

                                // Right boundary pixel (x = pMaxX)
                                float covR = covX_right * cy;
                                uint32_t effAR = static_cast<uint32_t>(std::round(static_cast<float>(a) * covR));
                                if (effAR > 0) {
                                    int lastIdx = pMaxX - pMinX;
                                    if (blendMode_ == BlendMode::Normal && effAR >= 255) {
                                        rowDst[lastIdx] = (0xFF << 24) | (c_r << 16) | (c_g << 8) | c_b;
                                    } else {
                                        rowDst[lastIdx] = blendPixel(rowDst[lastIdx], c_r, c_g, c_b, effAR);
                                    }
                                }
                            }
                        }
                        return;
                    } else if (q0.mode == 0 && q0.color == q1.color && q2.color == q3.color) {
                        // Vertical Gradient Axis-Aligned Rectangle with Subpixel AA
                        float c0_r = static_cast<float>(q0.color & 0xFF);
                        float c0_g = static_cast<float>((q0.color >> 8) & 0xFF);
                        float c0_b = static_cast<float>((q0.color >> 16) & 0xFF);
                        float c0_a = static_cast<float>((q0.color >> 24) & 0xFF);

                        float c1_r = static_cast<float>(q2.color & 0xFF);
                        float c1_g = static_cast<float>((q2.color >> 8) & 0xFF);
                        float c1_b = static_cast<float>((q2.color >> 16) & 0xFF);
                        float c1_a = static_cast<float>((q2.color >> 24) & 0xFF);

                        float invH = (fMaxY > fMinY) ? (1.0f / (fMaxY - fMinY)) : 1.0f;

                        float covX_left  = (pMinX == pMaxX) ? std::clamp(fMaxX - fMinX, 0.0f, 1.0f)
                                                            : std::clamp(static_cast<float>(pMinX + 1) - fMinX, 0.0f, 1.0f);
                        float covX_right = (pMinX == pMaxX) ? covX_left
                                                            : std::clamp(fMaxX - static_cast<float>(pMaxX), 0.0f, 1.0f);

                        for (int y = pMinY; y <= pMaxY; ++y) {
                            float cy;
                            if (pMinY == pMaxY) {
                                cy = std::clamp(fMaxY - fMinY, 0.0f, 1.0f);
                            } else if (y == pMinY) {
                                cy = std::clamp(static_cast<float>(pMinY + 1) - fMinY, 0.0f, 1.0f);
                            } else if (y == pMaxY) {
                                cy = std::clamp(fMaxY - static_cast<float>(pMaxY), 0.0f, 1.0f);
                            } else {
                                cy = 1.0f;
                            }
                            if (cy <= 0.001f) continue;

                            float t = std::clamp((static_cast<float>(y) + 0.5f - fMinY) * invH, 0.0f, 1.0f);
                            float r = c0_r + (c1_r - c0_r) * t;
                            float g = c0_g + (c1_g - c0_g) * t;
                            float b = c0_b + (c1_b - c0_b) * t;
                            float a = c0_a + (c1_a - c0_a) * t;

                            uint32_t ur = static_cast<uint32_t>(std::clamp(r, 0.0f, 255.0f));
                            uint32_t ug = static_cast<uint32_t>(std::clamp(g, 0.0f, 255.0f));
                            uint32_t ub = static_cast<uint32_t>(std::clamp(b, 0.0f, 255.0f));
                            float rawA = std::clamp(a, 0.0f, 255.0f);

                            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + pMinX];

                            if (pMinX == pMaxX) {
                                float cov = covX_left * cy;
                                uint32_t effA = static_cast<uint32_t>(std::round(rawA * cov));
                                if (effA > 0) {
                                    if (blendMode_ == BlendMode::Normal && effA >= 255) {
                                        *rowDst = (0xFF << 24) | (ur << 16) | (ug << 8) | ub;
                                    } else {
                                        *rowDst = blendPixel(*rowDst, ur, ug, ub, effA);
                                    }
                                }
                            } else {
                                // Left boundary
                                float covL = covX_left * cy;
                                uint32_t effAL = static_cast<uint32_t>(std::round(rawA * covL));
                                if (effAL > 0) {
                                    if (blendMode_ == BlendMode::Normal && effAL >= 255) {
                                        rowDst[0] = (0xFF << 24) | (ur << 16) | (ug << 8) | ub;
                                    } else {
                                        rowDst[0] = blendPixel(rowDst[0], ur, ug, ub, effAL);
                                    }
                                }

                                // Interior
                                int innerCount = pMaxX - pMinX - 1;
                                if (innerCount > 0) {
                                    float covMid = cy;
                                    uint32_t effAMid = static_cast<uint32_t>(std::round(rawA * covMid));
                                    if (effAMid > 0) {
                                        if (blendMode_ == BlendMode::Normal && effAMid >= 255) {
                                            uint32_t col = (0xFF << 24) | (ur << 16) | (ug << 8) | ub;
                                            std::fill_n(rowDst + 1, innerCount, col);
                                        } else {
                                            for (int i = 1; i <= innerCount; ++i) {
                                                rowDst[i] = blendPixel(rowDst[i], ur, ug, ub, effAMid);
                                            }
                                        }
                                    }
                                }

                                // Right boundary
                                float covR = covX_right * cy;
                                uint32_t effAR = static_cast<uint32_t>(std::round(rawA * covR));
                                if (effAR > 0) {
                                    int lastIdx = pMaxX - pMinX;
                                    if (blendMode_ == BlendMode::Normal && effAR >= 255) {
                                        rowDst[lastIdx] = (0xFF << 24) | (ur << 16) | (ug << 8) | ub;
                                    } else {
                                        rowDst[lastIdx] = blendPixel(rowDst[lastIdx], ur, ug, ub, effAR);
                                    }
                                }
                            }
                        }
                        return;
                    } else if (q0.mode == 0 && q0.color == q3.color && q1.color == q2.color) {
                        // Horizontal Gradient Axis-Aligned Rectangle with Subpixel AA
                        float c0_r = static_cast<float>(q0.color & 0xFF);
                        float c0_g = static_cast<float>((q0.color >> 8) & 0xFF);
                        float c0_b = static_cast<float>((q0.color >> 16) & 0xFF);
                        float c0_a = static_cast<float>((q0.color >> 24) & 0xFF);

                        float c1_r = static_cast<float>(q1.color & 0xFF);
                        float c1_g = static_cast<float>((q1.color >> 8) & 0xFF);
                        float c1_b = static_cast<float>((q1.color >> 16) & 0xFF);
                        float c1_a = static_cast<float>((q1.color >> 24) & 0xFF);

                        float invW = (fMaxX > fMinX) ? (1.0f / (fMaxX - fMinX)) : 1.0f;

                        for (int y = pMinY; y <= pMaxY; ++y) {
                            float cy;
                            if (pMinY == pMaxY) {
                                cy = std::clamp(fMaxY - fMinY, 0.0f, 1.0f);
                            } else if (y == pMinY) {
                                cy = std::clamp(static_cast<float>(pMinY + 1) - fMinY, 0.0f, 1.0f);
                            } else if (y == pMaxY) {
                                cy = std::clamp(fMaxY - static_cast<float>(pMaxY), 0.0f, 1.0f);
                            } else {
                                cy = 1.0f;
                            }
                            if (cy <= 0.001f) continue;

                            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + pMinX];
                            for (int x = pMinX; x <= pMaxX; ++x, ++rowDst) {
                                float cx;
                                if (pMinX == pMaxX) {
                                    cx = std::clamp(fMaxX - fMinX, 0.0f, 1.0f);
                                } else if (x == pMinX) {
                                    cx = std::clamp(static_cast<float>(pMinX + 1) - fMinX, 0.0f, 1.0f);
                                } else if (x == pMaxX) {
                                    cx = std::clamp(fMaxX - static_cast<float>(pMaxX), 0.0f, 1.0f);
                                } else {
                                    cx = 1.0f;
                                }

                                float t = std::clamp((static_cast<float>(x) + 0.5f - fMinX) * invW, 0.0f, 1.0f);
                                float r = c0_r + (c1_r - c0_r) * t;
                                float g = c0_g + (c1_g - c0_g) * t;
                                float b = c0_b + (c1_b - c0_b) * t;
                                float a = c0_a + (c1_a - c0_a) * t;

                                uint32_t ur = static_cast<uint32_t>(std::clamp(r, 0.0f, 255.0f));
                                uint32_t ug = static_cast<uint32_t>(std::clamp(g, 0.0f, 255.0f));
                                uint32_t ub = static_cast<uint32_t>(std::clamp(b, 0.0f, 255.0f));
                                float rawA = std::clamp(a, 0.0f, 255.0f);

                                float cov = cx * cy;
                                uint32_t effA = static_cast<uint32_t>(std::round(rawA * cov));
                                if (effA > 0) {
                                    *rowDst = blendPixel(*rowDst, ur, ug, ub, effA);
                                }
                            }
                        }
                        return;
                    }
                }
            }
        }

        // General Convex Quad:
        // If not a solid quad, split into 2 triangles with exact per-vertex color interpolation
        if (q0.color != q1.color || q0.color != q2.color || q0.color != q3.color) {
            rasterizeTriangle(q0, q1, q2);
            rasterizeTriangle(q0, q2, q3);
            return;
        }

        uint32_t a = (q0.color >> 24) & 0xFF;
        if (a == 0) return;
        uint32_t c_r = q0.color & 0xFF;
        uint32_t c_g = (q0.color >> 8) & 0xFF;
        uint32_t c_b = (q0.color >> 16) & 0xFF;

        float dx0 = q1.x - q0.x, dy0 = q1.y - q0.y;
        float dx1 = q2.x - q1.x, dy1 = q2.y - q1.y;
        float dx2 = q3.x - q2.x, dy2 = q3.y - q2.y;
        float dx3 = q0.x - q3.x, dy3 = q0.y - q3.y;

        // Verify winding (positive area)
        float area = (q1.x - q0.x) * (q2.y - q0.y) - (q1.y - q0.y) * (q2.x - q0.x);
        Vertex2D p0 = q0, p1 = q1, p2 = q2, p3 = q3;
        if (area < 0.0f) {
            std::swap(p1, p3);
            dx0 = p1.x - p0.x; dy0 = p1.y - p0.y;
            dx1 = p2.x - p1.x; dy1 = p2.y - p1.y;
            dx2 = p3.x - p2.x; dy2 = p3.y - p2.y;
            dx3 = p0.x - p3.x; dy3 = p0.y - p3.y;
        }

        const float stepX0 = -dy0, stepX1 = -dy1, stepX2 = -dy2, stepX3 = -dy3;
        const float startPx = static_cast<float>(minX) + 0.5f;

        if (antiAliasingMode_ == 0 || p0.mode == 5 || p1.mode == 5 || p2.mode == 5 || p3.mode == 5) {
            // Fast 1-Sample Point Sampling
            for (int y = minY; y <= maxY; ++y) {
                const float py = static_cast<float>(y) + 0.5f;
                float e0 = dx0 * (py - p0.y) - dy0 * (startPx - p0.x);
                float e1 = dx1 * (py - p1.y) - dy1 * (startPx - p1.x);
                float e2 = dx2 * (py - p2.y) - dy2 * (startPx - p2.x);
                float e3 = dx3 * (py - p3.y) - dy3 * (startPx - p3.x);

                uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];
                for (int x = minX; x <= maxX; ++x, ++rowDst) {
                    if (e0 >= 0.0f && e1 >= 0.0f && e2 >= 0.0f && e3 >= 0.0f) {
                        *rowDst = blendPixel(*rowDst, c_r, c_g, c_b, a);
                    }
                    e0 += stepX0; e1 += stepX1; e2 += stepX2; e3 += stepX3;
                }
            }
            return;
        }

        // Subpixel Sampling: 2x Fast or 4x RGSS
        const int numSamples = (antiAliasingMode_ == 1) ? 2 : 4;
        const float ox[4] = { 0.375f, -0.125f,  0.125f, -0.375f };
        const float oy[4] = {-0.125f, -0.375f,  0.375f,  0.125f };

        float de0[4], de1[4], de2[4], de3[4];
        for (int s = 0; s < numSamples; ++s) {
            de0[s] = dx0 * oy[s] - dy0 * ox[s];
            de1[s] = dx1 * oy[s] - dy1 * ox[s];
            de2[s] = dx2 * oy[s] - dy2 * ox[s];
            de3[s] = dx3 * oy[s] - dy3 * ox[s];
        }

        float minDe0 = de0[0], maxDe0 = de0[0];
        float minDe1 = de1[0], maxDe1 = de1[0];
        float minDe2 = de2[0], maxDe2 = de2[0];
        float minDe3 = de3[0], maxDe3 = de3[0];
        for (int s = 1; s < numSamples; ++s) {
            minDe0 = std::min(minDe0, de0[s]); maxDe0 = std::max(maxDe0, de0[s]);
            minDe1 = std::min(minDe1, de1[s]); maxDe1 = std::max(maxDe1, de1[s]);
            minDe2 = std::min(minDe2, de2[s]); maxDe2 = std::max(maxDe2, de2[s]);
            minDe3 = std::min(minDe3, de3[s]); maxDe3 = std::max(maxDe3, de3[s]);
        }

        for (int y = minY; y <= maxY; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            float e0 = dx0 * (py - p0.y) - dy0 * (startPx - p0.x);
            float e1 = dx1 * (py - p1.y) - dy1 * (startPx - p1.x);
            float e2 = dx2 * (py - p2.y) - dy2 * (startPx - p2.x);
            float e3 = dx3 * (py - p3.y) - dy3 * (startPx - p3.x);

            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];

            for (int x = minX; x <= maxX; ++x, ++rowDst) {
                if (e0 + maxDe0 >= 0.0f && e1 + maxDe1 >= 0.0f && e2 + maxDe2 >= 0.0f && e3 + maxDe3 >= 0.0f) {
                    uint32_t mask = numSamples;
                    if (!(e0 + minDe0 >= 0.0f && e1 + minDe1 >= 0.0f && e2 + minDe2 >= 0.0f && e3 + minDe3 >= 0.0f)) {
                        mask = 0;
                        for (int s = 0; s < numSamples; ++s) {
                            if (e0 + de0[s] >= 0.0f && e1 + de1[s] >= 0.0f && e2 + de2[s] >= 0.0f && e3 + de3[s] >= 0.0f) {
                                ++mask;
                            }
                        }
                    }

                    if (mask > 0) {
                        uint32_t effA = (mask == static_cast<uint32_t>(numSamples)) ? a : ((a * mask + (numSamples / 2)) / numSamples);
                        *rowDst = blendPixel(*rowDst, c_r, c_g, c_b, effA);
                    }
                }
                e0 += stepX0; e1 += stepX1; e2 += stepX2; e3 += stepX3;
            }
        }
    }

    void rasterizeTriangle(const Vertex2D& v0, const Vertex2D& v1, const Vertex2D& v2) {
        int clipMinX, clipMaxX, clipMinY, clipMaxY;
        getClipBounds(clipMinX, clipMaxX, clipMinY, clipMaxY);
        int minX = std::max(clipMinX, static_cast<int>(std::floor(std::min({v0.x, v1.x, v2.x}))));
        int maxX = std::min(clipMaxX, static_cast<int>(std::ceil(std::max({v0.x, v1.x, v2.x}))));
        int minY = std::max(clipMinY, static_cast<int>(std::floor(std::min({v0.y, v1.y, v2.y}))));
        int maxY = std::min(clipMaxY, static_cast<int>(std::ceil(std::max({v0.y, v1.y, v2.y}))));

        if (minX > maxX || minY > maxY) return;

        Vertex2D t0 = v0;
        Vertex2D t1 = v1;
        Vertex2D t2 = v2;

        float area = (t1.x - t0.x) * (t2.y - t0.y) - (t1.y - t0.y) * (t2.x - t0.x);
        if (std::abs(area) < 1e-4f) return;
        if (area < 0.0f) {
            std::swap(t1, t2);
            area = -area;
        }

        const float invArea = 1.0f / area;

        // Edge 0: t0 -> t1
        const float dx0 = t1.x - t0.x;
        const float dy0 = t1.y - t0.y;
        const float stepX0 = -dy0;

        // Edge 1: t1 -> t2
        const float dx1 = t2.x - t1.x;
        const float dy1 = t2.y - t1.y;
        const float stepX1 = -dy1;

        // Edge 2: t2 -> t0
        const float dx2 = t0.x - t2.x;
        const float dy2 = t0.y - t2.y;
        const float stepX2 = -dy2;

        const bool isText = (t0.mode == 1 || t1.mode == 1 || t2.mode == 1);
        const bool isSolid = (!isText && t0.color == t1.color && t0.color == t2.color);

        const uint32_t c0_r = t0.color & 0xFF;
        const uint32_t c0_g = (t0.color >> 8) & 0xFF;
        const uint32_t c0_b = (t0.color >> 16) & 0xFF;
        const uint32_t c0_a = (t0.color >> 24) & 0xFF;

        const uint32_t c1_r = t1.color & 0xFF;
        const uint32_t c1_g = (t1.color >> 8) & 0xFF;
        const uint32_t c1_b = (t1.color >> 16) & 0xFF;
        const uint32_t c1_a = (t1.color >> 24) & 0xFF;

        const uint32_t c2_r = t2.color & 0xFF;
        const uint32_t c2_g = (t2.color >> 8) & 0xFF;
        const uint32_t c2_b = (t2.color >> 16) & 0xFF;
        const uint32_t c2_a = (t2.color >> 24) & 0xFF;

        const float startPx = static_cast<float>(minX) + 0.5f;

        if (antiAliasingMode_ == 0 || t0.mode == 5 || t1.mode == 5 || t2.mode == 5) {
            // Fast 1-Sample Point Sampling
            for (int y = minY; y <= maxY; ++y) {
                const float py = static_cast<float>(y) + 0.5f;
                float e0 = dx0 * (py - t0.y) - dy0 * (startPx - t0.x);
                float e1 = dx1 * (py - t1.y) - dy1 * (startPx - t1.x);
                float e2 = dx2 * (py - t2.y) - dy2 * (startPx - t2.x);

                uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];
                for (int x = minX; x <= maxX; ++x, ++rowDst) {
                    if (e0 >= 0.0f && e1 >= 0.0f && e2 >= 0.0f) {
                        if (isSolid) {
                            *rowDst = blendPixel(*rowDst, c0_r, c0_g, c0_b, c0_a);
                        } else if (isText && !fontAtlas_.empty() && atlasWidth_ > 0 && atlasHeight_ > 0) {
                            float u = (e1 * t0.u + e2 * t1.u + e0 * t2.u) * invArea;
                            float v = (e1 * t0.v + e2 * t1.v + e0 * t2.v) * invArea;
                            float fx = u * static_cast<float>(atlasWidth_) - 0.5f;
                            float fy = v * static_cast<float>(atlasHeight_) - 0.5f;
                            int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, atlasWidth_ - 1);
                            int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, atlasHeight_ - 1);
                            int x1 = std::min(x0 + 1, atlasWidth_ - 1);
                            int y1 = std::min(y0 + 1, atlasHeight_ - 1);
                            float wx = fx - std::floor(fx), wy = fy - std::floor(fy);
                            float a00 = fontAtlas_[static_cast<size_t>(y0 * atlasWidth_ + x0)];
                            float a10 = fontAtlas_[static_cast<size_t>(y0 * atlasWidth_ + x1)];
                            float a01 = fontAtlas_[static_cast<size_t>(y1 * atlasWidth_ + x0)];
                            float a11 = fontAtlas_[static_cast<size_t>(y1 * atlasWidth_ + x1)];
                            float fontAlphaF = (a00 * (1.0f - wx) + a10 * wx) * (1.0f - wy) +
                                               (a01 * (1.0f - wx) + a11 * wx) * wy;
                            uint32_t fontAlpha = static_cast<uint32_t>(fontAlphaF + 0.5f);
                            if (fontAlpha > 0) {
                                uint32_t a = (c0_a * fontAlpha) / 255;
                                *rowDst = blendPixel(*rowDst, c0_r, c0_g, c0_b, a);
                            }
                        } else {
                            uint32_t r = static_cast<uint32_t>((e1 * c0_r + e2 * c1_r + e0 * c2_r) * invArea);
                            uint32_t g = static_cast<uint32_t>((e1 * c0_g + e2 * c1_g + e0 * c2_g) * invArea);
                            uint32_t b = static_cast<uint32_t>((e1 * c0_b + e2 * c1_b + e0 * c2_b) * invArea);
                            uint32_t a = static_cast<uint32_t>((e1 * c0_a + e2 * c1_a + e0 * c2_a) * invArea);
                            *rowDst = blendPixel(*rowDst, r, g, b, a);
                        }
                    }
                    e0 += stepX0; e1 += stepX1; e2 += stepX2;
                }
            }
            return;
        }

        // Subpixel Sampling: 2x Fast or 4x RGSS
        const int numSamples = (antiAliasingMode_ == 1) ? 2 : 4;
        const float ox[4] = { 0.375f, -0.125f,  0.125f, -0.375f };
        const float oy[4] = {-0.125f, -0.375f,  0.375f,  0.125f };

        float de0[4], de1[4], de2[4];
        for (int s = 0; s < numSamples; ++s) {
            de0[s] = dx0 * oy[s] - dy0 * ox[s];
            de1[s] = dx1 * oy[s] - dy1 * ox[s];
            de2[s] = dx2 * oy[s] - dy2 * ox[s];
        }

        float minDe0 = de0[0], maxDe0 = de0[0];
        float minDe1 = de1[0], maxDe1 = de1[0];
        float minDe2 = de2[0], maxDe2 = de2[0];
        for (int s = 1; s < numSamples; ++s) {
            minDe0 = std::min(minDe0, de0[s]); maxDe0 = std::max(maxDe0, de0[s]);
            minDe1 = std::min(minDe1, de1[s]); maxDe1 = std::max(maxDe1, de1[s]);
            minDe2 = std::min(minDe2, de2[s]); maxDe2 = std::max(maxDe2, de2[s]);
        }

        for (int y = minY; y <= maxY; ++y) {
            const float py = static_cast<float>(y) + 0.5f;

            float e0 = dx0 * (py - t0.y) - dy0 * (startPx - t0.x);
            float e1 = dx1 * (py - t1.y) - dy1 * (startPx - t1.x);
            float e2 = dx2 * (py - t2.y) - dy2 * (startPx - t2.x);

            uint32_t* rowDst = &framebuffer_[y * viewportWidth_ + minX];

            for (int x = minX; x <= maxX; ++x, ++rowDst) {
                // Quick reject if outside any edge's maximum subpixel reach
                if (e0 + maxDe0 >= 0.0f && e1 + maxDe1 >= 0.0f && e2 + maxDe2 >= 0.0f) {
                    uint32_t mask = numSamples;
                    // Check if interior (all subpixel samples guaranteed inside)
                    if (!(e0 + minDe0 >= 0.0f && e1 + minDe1 >= 0.0f && e2 + minDe2 >= 0.0f)) {
                        mask = 0;
                        for (int s = 0; s < numSamples; ++s) {
                            if (e0 + de0[s] >= 0.0f && e1 + de1[s] >= 0.0f && e2 + de2[s] >= 0.0f) {
                                ++mask;
                            }
                        }
                    }

                    if (mask > 0) {
                        if (isSolid) {
                            uint32_t effA = (mask == static_cast<uint32_t>(numSamples)) ? c0_a : ((c0_a * mask + (numSamples / 2)) / numSamples);
                            *rowDst = blendPixel(*rowDst, c0_r, c0_g, c0_b, effA);
                        } else if (isText && !fontAtlas_.empty() && atlasWidth_ > 0 && atlasHeight_ > 0) {
                            float u = (e1 * t0.u + e2 * t1.u + e0 * t2.u) * invArea;
                            float v = (e1 * t0.v + e2 * t1.v + e0 * t2.v) * invArea;

                            // Bilinear interpolation for smooth, crisp font glyph antialiasing
                            float fx = u * static_cast<float>(atlasWidth_) - 0.5f;
                            float fy = v * static_cast<float>(atlasHeight_) - 0.5f;
                            int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, atlasWidth_ - 1);
                            int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, atlasHeight_ - 1);
                            int x1 = std::min(x0 + 1, atlasWidth_ - 1);
                            int y1 = std::min(y0 + 1, atlasHeight_ - 1);
                            float wx = fx - std::floor(fx);
                            float wy = fy - std::floor(fy);

                            float a00 = fontAtlas_[static_cast<size_t>(y0 * atlasWidth_ + x0)];
                            float a10 = fontAtlas_[static_cast<size_t>(y0 * atlasWidth_ + x1)];
                            float a01 = fontAtlas_[static_cast<size_t>(y1 * atlasWidth_ + x0)];
                            float a11 = fontAtlas_[static_cast<size_t>(y1 * atlasWidth_ + x1)];
                            float fontAlphaF = (a00 * (1.0f - wx) + a10 * wx) * (1.0f - wy) +
                                               (a01 * (1.0f - wx) + a11 * wx) * wy;
                            uint32_t fontAlpha = static_cast<uint32_t>(fontAlphaF + 0.5f);

                            if (fontAlpha > 0) {
                                uint32_t a = (c0_a * fontAlpha) / 255;
                                if (mask < static_cast<uint32_t>(numSamples)) a = (a * mask + (numSamples / 2)) / numSamples;
                                *rowDst = blendPixel(*rowDst, c0_r, c0_g, c0_b, a);
                            }
                        } else {
                            // Smooth color gradient
                            uint32_t r = static_cast<uint32_t>((e1 * c0_r + e2 * c1_r + e0 * c2_r) * invArea);
                            uint32_t g = static_cast<uint32_t>((e1 * c0_g + e2 * c1_g + e0 * c2_g) * invArea);
                            uint32_t b = static_cast<uint32_t>((e1 * c0_b + e2 * c1_b + e0 * c2_b) * invArea);
                            uint32_t a = static_cast<uint32_t>((e1 * c0_a + e2 * c1_a + e0 * c2_a) * invArea);
                            uint32_t effA = (mask == static_cast<uint32_t>(numSamples)) ? a : ((a * mask + (numSamples / 2)) / numSamples);
                            *rowDst = blendPixel(*rowDst, r, g, b, effA);
                        }
                    }
                }
                e0 += stepX0;
                e1 += stepX1;
                e2 += stepX2;
            }
        }
    }

    bool scissorEnabled_{false};
    Rect2D scissor_{0.0f, 0.0f, 0.0f, 0.0f};
    std::vector<unsigned char> fontAtlas_;
    std::vector<uint32_t> framebuffer_;
    int atlasWidth_{1024};
    int atlasHeight_{1024};
    size_t totalVerticesRendered_{0};
    uint32_t viewportWidth_{1280};
    uint32_t viewportHeight_{800};
    bool directPresent_{true};
    int antiAliasingMode_{2};
    BlendMode blendMode_{BlendMode::Normal};
    bool renderingToShadow_{false};
    std::vector<uint8_t> shadowBuf_;
#if defined(_WIN32)
    HWND hwnd_{nullptr};
#endif

    inline uint32_t blendPixel(uint32_t dst, uint32_t srcR, uint32_t srcG, uint32_t srcB, uint32_t a) const noexcept {
        if (a == 0) return dst;
        uint32_t dr = (dst >> 16) & 0xFF;
        uint32_t dg = (dst >> 8) & 0xFF;
        uint32_t db = dst & 0xFF;

        if (blendMode_ == BlendMode::Normal) {
            if (a >= 255) return (0xFF << 24) | (srcR << 16) | (srcG << 8) | srcB;
            uint32_t invA = 255 - a;
            return (0xFF << 24) | (((srcR * a + dr * invA) / 255) << 16)
                                | (((srcG * a + dg * invA) / 255) << 8)
                                | ((srcB * a + db * invA) / 255);
        } else if (blendMode_ == BlendMode::Multiply) {
            uint32_t mulR = (srcR * dr) / 255;
            uint32_t mulG = (srcG * dg) / 255;
            uint32_t mulB = (srcB * db) / 255;
            uint32_t invA = 255 - a;
            return (0xFF << 24) | (((mulR * a + dr * invA) / 255) << 16)
                                | (((mulG * a + dg * invA) / 255) << 8)
                                | ((mulB * a + db * invA) / 255);
        } else if (blendMode_ == BlendMode::Screen) {
            uint32_t scrR = 255 - (((255 - srcR) * (255 - dr)) / 255);
            uint32_t scrG = 255 - (((255 - srcG) * (255 - dg)) / 255);
            uint32_t scrB = 255 - (((255 - srcB) * (255 - db)) / 255);
            uint32_t invA = 255 - a;
            return (0xFF << 24) | (((scrR * a + dr * invA) / 255) << 16)
                                | (((scrG * a + dg * invA) / 255) << 8)
                                | ((scrB * a + db * invA) / 255);
        } else if (blendMode_ == BlendMode::Add) {
            uint32_t outR = std::min(255u, dr + (srcR * a) / 255);
            uint32_t outG = std::min(255u, dg + (srcG * a) / 255);
            uint32_t outB = std::min(255u, db + (srcB * a) / 255);
            return (0xFF << 24) | (outR << 16) | (outG << 8) | outB;
        } else if (blendMode_ == BlendMode::Overlay) {
            auto overlayChan = [](uint32_t s, uint32_t d) -> uint32_t {
                return (d < 128) ? ((2 * s * d) / 255) : (255 - (2 * (255 - s) * (255 - d)) / 255);
            };
            uint32_t ovR = overlayChan(srcR, dr);
            uint32_t ovG = overlayChan(srcG, dg);
            uint32_t ovB = overlayChan(srcB, db);
            uint32_t invA = 255 - a;
            return (0xFF << 24) | (((ovR * a + dr * invA) / 255) << 16)
                                | (((ovG * a + dg * invA) / 255) << 8)
                                | ((ovB * a + db * invA) / 255);
        } else if (blendMode_ == BlendMode::SoftLight) {
            auto softLightChan = [](uint32_t s, uint32_t d) -> uint32_t {
                float sf = static_cast<float>(s) / 255.0f;
                float df = static_cast<float>(d) / 255.0f;
                float r = (1.0f - 2.0f * sf) * df * df + 2.0f * sf * df;
                return static_cast<uint32_t>(std::clamp(r * 255.0f, 0.0f, 255.0f));
            };
            uint32_t slR = softLightChan(srcR, dr);
            uint32_t slG = softLightChan(srcG, dg);
            uint32_t slB = softLightChan(srcB, db);
            uint32_t invA = 255 - a;
            return (0xFF << 24) | (((slR * a + dr * invA) / 255) << 16)
                                | (((slG * a + dg * invA) / 255) << 8)
                                | ((slB * a + db * invA) / 255);
        }
        return dst;
    }
};

// ============================================================================
// WebGPU Backend (WebAssembly / Native WebGPU WGSL Pipeline)
// ============================================================================
#if defined(EATS_ENABLE_WEBGPU)
static inline WGPUStringView makeWgpuStringView(const char* s) {
    return WGPUStringView{ s, WGPU_STRLEN };
}

#if !defined(__EMSCRIPTEN__)
// Native WebGPU Compute Accelerator for eats_proctex (fbm, worley, separable blur, horizon AO).
// WebGL2, software, CLI, and Emscripten builds skip this and automatically use CPU field_ops.
class WebGpuProcTexAccelerator final : public eatstextures::IProcTexGpuAccelerator {
public:
    void attach(WGPUDevice device, WGPUQueue queue) {
        std::lock_guard<std::mutex> lock(mutex_);
        device_ = device;
        queue_ = queue;
    }

    void detach() {
        std::lock_guard<std::mutex> lock(mutex_);
        releaseResourcesLocked();
        device_ = nullptr;
        queue_ = nullptr;
    }

    bool isAvailable() const noexcept override {
        return device_ != nullptr && queue_ != nullptr;
    }

    bool generateFbm(uint32_t width, uint32_t height,
                     float scaleX, float scaleY,
                     int octaves, float persistence, float lacunarity,
                     const std::string& mode, uint32_t seed,
                     eatstextures::FloatField& out) override {
        if (width == 0u || height == 0u) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!device_ || !queue_ || !ensureFbmPipelineLocked()) return false;

        const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
        const size_t byteSize = pixelCount * sizeof(float);
        if (!ensureBuffersLocked(byteSize, /*needSrc=*/false, /*needTmp=*/false)) return false;

        struct FbmUbo {
            uint32_t width;
            uint32_t height;
            int32_t basePx;
            int32_t basePy;
            int32_t octaves;
            int32_t mode;
            uint32_t seed;
            uint32_t pad0;
            float persistence;
            float lacunarity;
            float pad1;
            float pad2;
        };
        const int modeCode = (mode == "value") ? 1
                           : (mode == "ridge") ? 2
                           : ((mode == "billow" || mode == "turbulence") ? 3 : 0);
        FbmUbo ubo{};
        ubo.width = width;
        ubo.height = height;
        ubo.basePx = std::max(1, static_cast<int>(std::lround(scaleX)));
        ubo.basePy = std::max(1, static_cast<int>(std::lround(scaleY)));
        ubo.octaves = std::clamp(octaves, 1, 10);
        ubo.mode = modeCode;
        ubo.seed = seed;
        ubo.persistence = persistence;
        ubo.lacunarity = lacunarity;
        wgpuQueueWriteBuffer(queue_, uboBuf_, 0, &ubo, sizeof(ubo));

        WGPUBindGroupEntry entries[2]{};
        entries[0].binding = 0; entries[0].buffer = uboBuf_; entries[0].offset = 0; entries[0].size = sizeof(ubo);
        entries[1].binding = 1; entries[1].buffer = dstBuf_; entries[1].offset = 0; entries[1].size = byteSize;
        WGPUBindGroupDescriptor bgDesc{};
        bgDesc.layout = genBgl_;
        bgDesc.entryCount = 2;
        bgDesc.entries = entries;
        WGPUBindGroup bg = wgpuDeviceCreateBindGroup(device_, &bgDesc);
        if (!bg) return false;

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) { wgpuBindGroupRelease(bg); return false; }

        WGPUComputePassDescriptor cpDesc{};
        WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
        if (pass) {
            wgpuComputePassEncoderSetPipeline(pass, fbmPipe_);
            wgpuComputePassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
            wgpuComputePassEncoderDispatchWorkgroups(pass, (width + 7u) / 8u, (height + 7u) / 8u, 1u);
            wgpuComputePassEncoderEnd(pass);
            wgpuComputePassEncoderRelease(pass);
        }
        wgpuCommandEncoderCopyBufferToBuffer(enc, dstBuf_, 0, readbackBuf_, 0, byteSize);
        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        wgpuBindGroupRelease(bg);
        if (!cmd) return false;

        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        return readbackFloatFieldLocked(width, height, byteSize, out);
    }

    bool generateWorley(uint32_t width, uint32_t height,
                        float scaleX, float scaleY,
                        float jitter, const std::string& mode,
                        const std::string& metric, uint32_t seed,
                        eatstextures::FloatField& out) override {
        if (width == 0u || height == 0u) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!device_ || !queue_ || !ensureWorleyPipelineLocked()) return false;

        const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
        const size_t byteSize = pixelCount * sizeof(float);
        if (!ensureBuffersLocked(byteSize, /*needSrc=*/false, /*needTmp=*/false)) return false;

        struct WorleyUbo {
            uint32_t width;
            uint32_t height;
            int32_t cellsX;
            int32_t cellsY;
            int32_t modeType;
            int32_t metricType;
            uint32_t seed;
            float jitter;
        };
        WorleyUbo ubo{};
        ubo.width = width;
        ubo.height = height;
        ubo.cellsX = std::max(1, static_cast<int>(std::lround(scaleX)));
        ubo.cellsY = std::max(1, static_cast<int>(std::lround(scaleY)));
        ubo.modeType = (mode == "f2") ? 1
                     : (mode == "f2_minus_f1") ? 2
                     : (mode == "cracks") ? 3
                     : (mode == "cell_id") ? 4 : 0;
        ubo.metricType = (metric == "manhattan") ? 1 : ((metric == "chebyshev") ? 2 : 0);
        ubo.seed = seed;
        ubo.jitter = std::clamp(jitter, 0.0f, 1.0f);
        wgpuQueueWriteBuffer(queue_, uboBuf_, 0, &ubo, sizeof(ubo));

        WGPUBindGroupEntry entries[2]{};
        entries[0].binding = 0; entries[0].buffer = uboBuf_; entries[0].offset = 0; entries[0].size = sizeof(ubo);
        entries[1].binding = 1; entries[1].buffer = dstBuf_; entries[1].offset = 0; entries[1].size = byteSize;
        WGPUBindGroupDescriptor bgDesc{};
        bgDesc.layout = genBgl_;
        bgDesc.entryCount = 2;
        bgDesc.entries = entries;
        WGPUBindGroup bg = wgpuDeviceCreateBindGroup(device_, &bgDesc);
        if (!bg) return false;

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) { wgpuBindGroupRelease(bg); return false; }

        WGPUComputePassDescriptor cpDesc{};
        WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
        if (pass) {
            wgpuComputePassEncoderSetPipeline(pass, worleyPipe_);
            wgpuComputePassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
            wgpuComputePassEncoderDispatchWorkgroups(pass, (width + 7u) / 8u, (height + 7u) / 8u, 1u);
            wgpuComputePassEncoderEnd(pass);
            wgpuComputePassEncoderRelease(pass);
        }
        wgpuCommandEncoderCopyBufferToBuffer(enc, dstBuf_, 0, readbackBuf_, 0, byteSize);
        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        wgpuBindGroupRelease(bg);
        if (!cmd) return false;

        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        return readbackFloatFieldLocked(width, height, byteSize, out);
    }

    bool opBlur(const eatstextures::FloatField& src, float radius, eatstextures::FloatField& out) override {
        if (src.width == 0u || src.height == 0u || src.data.empty()) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!device_ || !queue_ || !ensureBlurPipelineLocked()) return false;

        const size_t byteSize = src.data.size() * sizeof(float);
        if (!ensureBuffersLocked(byteSize, /*needSrc=*/true, /*needTmp=*/true)) return false;

        wgpuQueueWriteBuffer(queue_, srcBuf_, 0, src.data.data(), byteSize);

        struct BlurUbo {
            uint32_t width;
            uint32_t height;
            int32_t radius;
            int32_t dirX;
            int32_t dirY;
            float invTwoSigmaSq;
            uint32_t pad0;
            uint32_t pad1;
        };
        const int r = std::clamp(static_cast<int>(std::ceil(radius)), 1, 32);
        const float sigma = std::max(0.5f, radius * 0.5f);
        const float invTwoSigmaSq = 1.0f / (2.0f * sigma * sigma);
        BlurUbo uboH{ src.width, src.height, r, 1, 0, invTwoSigmaSq, 0u, 0u };
        BlurUbo uboV{ src.width, src.height, r, 0, 1, invTwoSigmaSq, 0u, 0u };
        std::array<uint8_t, 512> uboStaging{};
        std::memcpy(uboStaging.data(), &uboH, sizeof(uboH));
        std::memcpy(uboStaging.data() + 256u, &uboV, sizeof(uboV));
        wgpuQueueWriteBuffer(queue_, uboBuf_, 0, uboStaging.data(), uboStaging.size());

        WGPUBindGroupEntry eH[3]{};
        eH[0].binding = 0; eH[0].buffer = uboBuf_; eH[0].offset = 0; eH[0].size = sizeof(BlurUbo);
        eH[1].binding = 1; eH[1].buffer = srcBuf_; eH[1].offset = 0; eH[1].size = byteSize;
        eH[2].binding = 2; eH[2].buffer = tmpBuf_; eH[2].offset = 0; eH[2].size = byteSize;
        WGPUBindGroupDescriptor bgDescH{};
        bgDescH.layout = filterBgl_;
        bgDescH.entryCount = 3;
        bgDescH.entries = eH;
        WGPUBindGroup bgH = wgpuDeviceCreateBindGroup(device_, &bgDescH);

        WGPUBindGroupEntry eV[3]{};
        eV[0].binding = 0; eV[0].buffer = uboBuf_; eV[0].offset = 256u; eV[0].size = sizeof(BlurUbo);
        eV[1].binding = 1; eV[1].buffer = tmpBuf_; eV[1].offset = 0; eV[1].size = byteSize;
        eV[2].binding = 2; eV[2].buffer = dstBuf_; eV[2].offset = 0; eV[2].size = byteSize;
        WGPUBindGroupDescriptor bgDescV{};
        bgDescV.layout = filterBgl_;
        bgDescV.entryCount = 3;
        bgDescV.entries = eV;
        WGPUBindGroup bgV = wgpuDeviceCreateBindGroup(device_, &bgDescV);

        if (!bgH || !bgV) {
            if (bgH) wgpuBindGroupRelease(bgH);
            if (bgV) wgpuBindGroupRelease(bgV);
            return false;
        }

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) {
            wgpuBindGroupRelease(bgH);
            wgpuBindGroupRelease(bgV);
            return false;
        }

        const uint32_t wgX = (src.width + 7u) / 8u;
        const uint32_t wgY = (src.height + 7u) / 8u;
        {
            WGPUComputePassDescriptor cpDesc{};
            WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
            if (pass) {
                wgpuComputePassEncoderSetPipeline(pass, blurPipe_);
                wgpuComputePassEncoderSetBindGroup(pass, 0, bgH, 0, nullptr);
                wgpuComputePassEncoderDispatchWorkgroups(pass, wgX, wgY, 1u);
                wgpuComputePassEncoderEnd(pass);
                wgpuComputePassEncoderRelease(pass);
            }
        }
        {
            WGPUComputePassDescriptor cpDesc{};
            WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
            if (pass) {
                wgpuComputePassEncoderSetPipeline(pass, blurPipe_);
                wgpuComputePassEncoderSetBindGroup(pass, 0, bgV, 0, nullptr);
                wgpuComputePassEncoderDispatchWorkgroups(pass, wgX, wgY, 1u);
                wgpuComputePassEncoderEnd(pass);
                wgpuComputePassEncoderRelease(pass);
            }
        }
        wgpuCommandEncoderCopyBufferToBuffer(enc, dstBuf_, 0, readbackBuf_, 0, byteSize);
        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        wgpuBindGroupRelease(bgH);
        wgpuBindGroupRelease(bgV);
        if (!cmd) return false;

        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        return readbackFloatFieldLocked(src.width, src.height, byteSize, out);
    }

    bool computeAmbientOcclusion(const eatstextures::FloatField& heightField,
                                 int radius, float intensity,
                                 eatstextures::FloatField& out) override {
        if (heightField.width == 0u || heightField.height == 0u || heightField.data.empty()) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!device_ || !queue_ || !ensureAoPipelineLocked()) return false;

        const size_t byteSize = heightField.data.size() * sizeof(float);
        if (!ensureBuffersLocked(byteSize, /*needSrc=*/true, /*needTmp=*/false)) return false;

        wgpuQueueWriteBuffer(queue_, srcBuf_, 0, heightField.data.data(), byteSize);

        struct AoUbo {
            uint32_t width;
            uint32_t height;
            int32_t radius;
            float intensity;
            uint32_t pad0;
            uint32_t pad1;
            uint32_t pad2;
            uint32_t pad3;
        };
        AoUbo ubo{ heightField.width, heightField.height, std::clamp(radius, 1, 32), intensity, 0u, 0u, 0u, 0u };
        wgpuQueueWriteBuffer(queue_, uboBuf_, 0, &ubo, sizeof(ubo));

        WGPUBindGroupEntry entries[3]{};
        entries[0].binding = 0; entries[0].buffer = uboBuf_; entries[0].offset = 0; entries[0].size = sizeof(ubo);
        entries[1].binding = 1; entries[1].buffer = srcBuf_; entries[1].offset = 0; entries[1].size = byteSize;
        entries[2].binding = 2; entries[2].buffer = dstBuf_; entries[2].offset = 0; entries[2].size = byteSize;
        WGPUBindGroupDescriptor bgDesc{};
        bgDesc.layout = filterBgl_;
        bgDesc.entryCount = 3;
        bgDesc.entries = entries;
        WGPUBindGroup bg = wgpuDeviceCreateBindGroup(device_, &bgDesc);
        if (!bg) return false;

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) { wgpuBindGroupRelease(bg); return false; }

        WGPUComputePassDescriptor cpDesc{};
        WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
        if (pass) {
            wgpuComputePassEncoderSetPipeline(pass, aoPipe_);
            wgpuComputePassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
            wgpuComputePassEncoderDispatchWorkgroups(pass, (heightField.width + 7u) / 8u, (heightField.height + 7u) / 8u, 1u);
            wgpuComputePassEncoderEnd(pass);
            wgpuComputePassEncoderRelease(pass);
        }
        wgpuCommandEncoderCopyBufferToBuffer(enc, dstBuf_, 0, readbackBuf_, 0, byteSize);
        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        wgpuBindGroupRelease(bg);
        if (!cmd) return false;

        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        return readbackFloatFieldLocked(heightField.width, heightField.height, byteSize, out);
    }

private:
    bool ensureLayoutsLocked() {
        if (!uboBuf_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 512u;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            uboBuf_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!uboBuf_) return false;
        }
        if (!genBgl_) {
            WGPUBindGroupLayoutEntry e[2]{};
            e[0].binding = 0; e[0].visibility = WGPUShaderStage_Compute;
            e[0].buffer.type = WGPUBufferBindingType_Uniform;
            e[1].binding = 1; e[1].visibility = WGPUShaderStage_Compute;
            e[1].buffer.type = WGPUBufferBindingType_Storage;
            WGPUBindGroupLayoutDescriptor d{}; d.entryCount = 2; d.entries = e;
            genBgl_ = wgpuDeviceCreateBindGroupLayout(device_, &d);
            if (!genBgl_) return false;
            WGPUPipelineLayoutDescriptor pl{}; pl.bindGroupLayoutCount = 1; pl.bindGroupLayouts = &genBgl_;
            genPl_ = wgpuDeviceCreatePipelineLayout(device_, &pl);
            if (!genPl_) return false;
        }
        if (!filterBgl_) {
            WGPUBindGroupLayoutEntry e[3]{};
            e[0].binding = 0; e[0].visibility = WGPUShaderStage_Compute;
            e[0].buffer.type = WGPUBufferBindingType_Uniform;
            e[1].binding = 1; e[1].visibility = WGPUShaderStage_Compute;
            e[1].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
            e[2].binding = 2; e[2].visibility = WGPUShaderStage_Compute;
            e[2].buffer.type = WGPUBufferBindingType_Storage;
            WGPUBindGroupLayoutDescriptor d{}; d.entryCount = 3; d.entries = e;
            filterBgl_ = wgpuDeviceCreateBindGroupLayout(device_, &d);
            if (!filterBgl_) return false;
            WGPUPipelineLayoutDescriptor pl{}; pl.bindGroupLayoutCount = 1; pl.bindGroupLayouts = &filterBgl_;
            filterPl_ = wgpuDeviceCreatePipelineLayout(device_, &pl);
            if (!filterPl_) return false;
        }
        return true;
    }

    WGPUComputePipeline createPipeLocked(WGPUPipelineLayout pl, const char* wgsl) {
        WGPUShaderSourceWGSL wgslDesc{};
        wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
        wgslDesc.code = makeWgpuStringView(wgsl);
        WGPUShaderModuleDescriptor smDesc{};
        smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
        WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
        if (!sm) return nullptr;
        WGPUComputePipelineDescriptor cpDesc{};
        cpDesc.layout = pl;
        cpDesc.compute.module = sm;
        cpDesc.compute.entryPoint = makeWgpuStringView("cs_main");
        WGPUComputePipeline pipe = wgpuDeviceCreateComputePipeline(device_, &cpDesc);
        wgpuShaderModuleRelease(sm);
        return pipe;
    }

    bool ensureFbmPipelineLocked() {
        if (fbmPipe_) return true;
        if (!ensureLayoutsLocked()) return false;
        static constexpr const char* kFbmWgsl = R"(
struct FbmUbo {
    width: u32,
    height: u32,
    basePx: i32,
    basePy: i32,
    octaves: i32,
    mode: i32,
    seed: u32,
    pad0: u32,
    persistence: f32,
    lacunarity: f32,
    pad1: f32,
    pad2: f32,
};
@group(0) @binding(0) var<uniform> u: FbmUbo;
@group(0) @binding(1) var<storage, read_write> outBuf: array<f32>;

fn wrapPeriod(v: i32, period: i32) -> i32 {
    if (period <= 1) { return 0; }
    let r = v % period;
    return select(r, r + period, r < 0);
}
fn fadeQuintic(t: f32) -> f32 {
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}
fn hashU32(x: i32, y: i32, seed: u32) -> u32 {
    var h = bitcast<u32>(x) * 374761393u + bitcast<u32>(y) * 668265263u + seed * 2246822519u + 3266489917u;
    h = (h ^ (h >> 15u)) * 2246822519u;
    h = (h ^ (h >> 13u)) * 3266489917u;
    return h ^ (h >> 16u);
}
fn hashFloat01(x: i32, y: i32, seed: u32) -> f32 {
    return f32(hashU32(x, y, seed) & 0x00FFFFFFu) / f32(0x01000000u);
}
fn hashGrad2D(x: i32, y: i32, seed: u32) -> vec2<f32> {
    let idx = (hashU32(x, y, seed) >> 24u) & 15u;
    let ang = f32(idx) * 0.39269908169872414;
    return vec2<f32>(cos(ang), sin(ang));
}
fn perlinPeriodic(uv: vec2<f32>, periodX: i32, periodY: i32, seed: u32) -> f32 {
    let px = uv.x * f32(periodX);
    let py = uv.y * f32(periodY);
    let ix = i32(floor(px));
    let iy = i32(floor(py));
    let fx = px - f32(ix);
    let fy = py - f32(iy);
    let x0 = wrapPeriod(ix, periodX);
    let y0 = wrapPeriod(iy, periodY);
    let x1 = wrapPeriod(ix + 1, periodX);
    let y1 = wrapPeriod(iy + 1, periodY);
    let n00 = dot(hashGrad2D(x0, y0, seed), vec2<f32>(fx, fy));
    let n10 = dot(hashGrad2D(x1, y0, seed), vec2<f32>(fx - 1.0, fy));
    let n01 = dot(hashGrad2D(x0, y1, seed), vec2<f32>(fx, fy - 1.0));
    let n11 = dot(hashGrad2D(x1, y1, seed), vec2<f32>(fx - 1.0, fy - 1.0));
    let wx = fadeQuintic(fx);
    let wy = fadeQuintic(fy);
    return mix(mix(n00, n10, wx), mix(n01, n11, wx), wy) * 1.41421356;
}
fn valuePeriodic(uv: vec2<f32>, periodX: i32, periodY: i32, seed: u32) -> f32 {
    let px = uv.x * f32(periodX);
    let py = uv.y * f32(periodY);
    let ix = i32(floor(px));
    let iy = i32(floor(py));
    let fx = px - f32(ix);
    let fy = py - f32(iy);
    let x0 = wrapPeriod(ix, periodX);
    let y0 = wrapPeriod(iy, periodY);
    let x1 = wrapPeriod(ix + 1, periodX);
    let y1 = wrapPeriod(iy + 1, periodY);
    let v00 = hashFloat01(x0, y0, seed) * 2.0 - 1.0;
    let v10 = hashFloat01(x1, y0, seed) * 2.0 - 1.0;
    let v01 = hashFloat01(x0, y1, seed) * 2.0 - 1.0;
    let v11 = hashFloat01(x1, y1, seed) * 2.0 - 1.0;
    let wx = fadeQuintic(fx);
    let wy = fadeQuintic(fy);
    return mix(mix(v00, v10, wx), mix(v01, v11, wx), wy);
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x >= u.width || gid.y >= u.height) { return; }
    let uv = vec2<f32>(f32(gid.x) / f32(u.width), f32(gid.y) / f32(u.height));
    var sum = 0.0;
    var amp = 1.0;
    var maxAmp = 0.0;
    var freqMul = 1.0;
    var weight = 1.0;
    for (var o = 0; o < u.octaves; o = o + 1) {
        let px = max(1, i32(round(f32(u.basePx) * freqMul)));
        let py = max(1, i32(round(f32(u.basePy) * freqMul)));
        let octSeed = u.seed + u32(o) * 1013u;
        var n = select(perlinPeriodic(uv, px, py, octSeed), valuePeriodic(uv, px, py, octSeed), u.mode == 1);
        if (u.mode == 2) {
            n = 1.0 - abs(n);
            n = n * n * weight;
            weight = clamp(n * 2.0, 0.0, 1.0);
            sum = sum + n * amp;
        } else if (u.mode == 3) {
            sum = sum + abs(n) * amp;
        } else {
            sum = sum + (n * 0.5 + 0.5) * amp;
        }
        maxAmp = maxAmp + amp;
        amp = amp * u.persistence;
        freqMul = freqMul * u.lacunarity;
    }
    let val = select(0.5, sum / maxAmp, maxAmp > 0.0);
    outBuf[gid.y * u.width + gid.x] = clamp(val, 0.0, 1.0);
}
)";
        fbmPipe_ = createPipeLocked(genPl_, kFbmWgsl);
        return fbmPipe_ != nullptr;
    }

    bool ensureWorleyPipelineLocked() {
        if (worleyPipe_) return true;
        if (!ensureLayoutsLocked()) return false;
        static constexpr const char* kWorleyWgsl = R"(
struct WorleyUbo {
    width: u32,
    height: u32,
    cellsX: i32,
    cellsY: i32,
    modeType: i32,
    metricType: i32,
    seed: u32,
    jitter: f32,
};
@group(0) @binding(0) var<uniform> u: WorleyUbo;
@group(0) @binding(1) var<storage, read_write> outBuf: array<f32>;

fn wrapPeriod(v: i32, period: i32) -> i32 {
    if (period <= 1) { return 0; }
    let r = v % period;
    return select(r, r + period, r < 0);
}
fn hashU32(x: i32, y: i32, seed: u32) -> u32 {
    var h = bitcast<u32>(x) * 374761393u + bitcast<u32>(y) * 668265263u + seed * 2246822519u + 3266489917u;
    h = (h ^ (h >> 15u)) * 2246822519u;
    h = (h ^ (h >> 13u)) * 3266489917u;
    return h ^ (h >> 16u);
}
fn hashFloat01(x: i32, y: i32, seed: u32) -> f32 {
    return f32(hashU32(x, y, seed) & 0x00FFFFFFu) / f32(0x01000000u);
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x >= u.width || gid.y >= u.height) { return; }
    let px = (f32(gid.x) / f32(u.width)) * f32(u.cellsX);
    let py = (f32(gid.y) / f32(u.height)) * f32(u.cellsY);
    let cx = i32(floor(px));
    let cy = i32(floor(py));
    let fx = px - f32(cx);
    let fy = py - f32(cy);

    var f1 = 1e9;
    var f2 = 1e9;
    var bestX = 0;
    var bestY = 0;
    for (var dy = -1; dy <= 1; dy = dy + 1) {
        for (var dx = -1; dx <= 1; dx = dx + 1) {
            let wx = wrapPeriod(cx + dx, u.cellsX);
            let wy = wrapPeriod(cy + dy, u.cellsY);
            let rx = 0.5 + (hashFloat01(wx, wy, u.seed) - 0.5) * u.jitter;
            let ry = 0.5 + (hashFloat01(wx, wy, u.seed + 7919u) - 0.5) * u.jitter;
            let vx = f32(dx) + rx - fx;
            let vy = f32(dy) + ry - fy;
            var dist = vx * vx + vy * vy;
            if (u.metricType == 1) {
                dist = abs(vx) + abs(vy);
            } else if (u.metricType == 2) {
                dist = max(abs(vx), abs(vy));
            }
            if (dist < f1) {
                f2 = f1;
                f1 = dist;
                bestX = wx;
                bestY = wy;
            } else if (dist < f2) {
                f2 = dist;
            }
        }
    }
    if (u.metricType == 0) {
        f1 = sqrt(f1);
        f2 = sqrt(f2);
    }
    var val = clamp(f1 * 0.85, 0.0, 1.0);
    if (u.modeType == 1) {
        val = clamp(f2 * 0.7, 0.0, 1.0);
    } else if (u.modeType == 2) {
        val = clamp(f2 - f1, 0.0, 1.0);
    } else if (u.modeType == 3) {
        val = smoothstep(0.01, 0.14, f2 - f1);
    } else if (u.modeType == 4) {
        val = hashFloat01(bestX, bestY, u.seed + 31337u);
    }
    outBuf[gid.y * u.width + gid.x] = val;
}
)";
        worleyPipe_ = createPipeLocked(genPl_, kWorleyWgsl);
        return worleyPipe_ != nullptr;
    }

    bool ensureBlurPipelineLocked() {
        if (blurPipe_) return true;
        if (!ensureLayoutsLocked()) return false;
        static constexpr const char* kBlurWgsl = R"(
struct BlurUbo {
    width: u32,
    height: u32,
    radius: i32,
    dirX: i32,
    dirY: i32,
    invTwoSigmaSq: f32,
    pad0: u32,
    pad1: u32,
};
@group(0) @binding(0) var<uniform> u: BlurUbo;
@group(0) @binding(1) var<storage, read> srcBuf: array<f32>;
@group(0) @binding(2) var<storage, read_write> dstBuf: array<f32>;

fn wrapC(v: i32, sz: i32) -> u32 {
    let r = v % sz;
    return u32(select(r, r + sz, r < 0));
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x >= u.width || gid.y >= u.height) { return; }
    let w = i32(u.width);
    let h = i32(u.height);
    let cx = i32(gid.x);
    let cy = i32(gid.y);
    var sum = 0.0;
    var wSum = 0.0;
    for (var k = -u.radius; k <= u.radius; k = k + 1) {
        let wt = exp(-f32(k * k) * u.invTwoSigmaSq);
        let sx = wrapC(cx + k * u.dirX, w);
        let sy = wrapC(cy + k * u.dirY, h);
        sum = sum + srcBuf[sy * u.width + sx] * wt;
        wSum = wSum + wt;
    }
    dstBuf[gid.y * u.width + gid.x] = sum / max(wSum, 1e-6);
}
)";
        blurPipe_ = createPipeLocked(filterPl_, kBlurWgsl);
        return blurPipe_ != nullptr;
    }

    bool ensureAoPipelineLocked() {
        if (aoPipe_) return true;
        if (!ensureLayoutsLocked()) return false;
        static constexpr const char* kAoWgsl = R"(
struct AoUbo {
    width: u32,
    height: u32,
    radius: i32,
    intensity: f32,
    pad0: u32,
    pad1: u32,
    pad2: u32,
    pad3: u32,
};
@group(0) @binding(0) var<uniform> u: AoUbo;
@group(0) @binding(1) var<storage, read> srcBuf: array<f32>;
@group(0) @binding(2) var<storage, read_write> dstBuf: array<f32>;

fn wrapC(v: i32, sz: i32) -> u32 {
    let r = v % sz;
    return u32(select(r, r + sz, r < 0));
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x >= u.width || gid.y >= u.height) { return; }
    let w = i32(u.width);
    let h = i32(u.height);
    let cx = i32(gid.x);
    let cy = i32(gid.y);
    let h0 = srcBuf[gid.y * u.width + gid.x];

    let dx = array<i32, 8>(1, 1, 0, -1, -1, -1, 0, 1);
    let dy = array<i32, 8>(0, 1, 1, 1, 0, -1, -1, -1);
    let invLen = array<f32, 8>(1.0, 0.70710678, 1.0, 0.70710678, 1.0, 0.70710678, 1.0, 0.70710678);

    var occSum = 0.0;
    for (var d = 0; d < 8; d = d + 1) {
        var maxSlope = 0.0;
        let dirScale = 12.0 * invLen[d];
        for (var s = 1; s <= u.radius; s = s + 1) {
            let sx = wrapC(cx + dx[d] * s, w);
            let sy = wrapC(cy + dy[d] * s, h);
            let dh = srcBuf[sy * u.width + sx] - h0;
            if (dh > 0.0) {
                maxSlope = max(maxSlope, (dh * dirScale) / f32(s));
            }
        }
        occSum = occSum + atan(maxSlope) / 1.57079632679;
    }
    let ao = 1.0 - (occSum * 0.125) * u.intensity;
    dstBuf[gid.y * u.width + gid.x] = clamp(ao, 0.0, 1.0);
}
)";
        aoPipe_ = createPipeLocked(filterPl_, kAoWgsl);
        return aoPipe_ != nullptr;
    }

    bool ensureBuffersLocked(size_t byteSize, bool needSrc, bool needTmp) {
        if (byteSize > bufCapacity_) {
            releaseStorageBuffersLocked();
            bufCapacity_ = byteSize;
        }
        if (!dstBuf_) {
            WGPUBufferDescriptor d{};
            d.size = bufCapacity_;
            d.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopySrc;
            dstBuf_ = wgpuDeviceCreateBuffer(device_, &d);
            if (!dstBuf_) return false;
        }
        if (!readbackBuf_) {
            WGPUBufferDescriptor d{};
            d.size = bufCapacity_;
            d.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
            readbackBuf_ = wgpuDeviceCreateBuffer(device_, &d);
            if (!readbackBuf_) return false;
        }
        if (needSrc && !srcBuf_) {
            WGPUBufferDescriptor d{};
            d.size = bufCapacity_;
            d.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst;
            srcBuf_ = wgpuDeviceCreateBuffer(device_, &d);
            if (!srcBuf_) return false;
        }
        if (needTmp && !tmpBuf_) {
            WGPUBufferDescriptor d{};
            d.size = bufCapacity_;
            d.usage = WGPUBufferUsage_Storage;
            tmpBuf_ = wgpuDeviceCreateBuffer(device_, &d);
            if (!tmpBuf_) return false;
        }
        return true;
    }

    bool readbackFloatFieldLocked(uint32_t width, uint32_t height, size_t byteSize, eatstextures::FloatField& out) {
        struct MapState {
            bool done{false};
            WGPUMapAsyncStatus status{};
        } mapState;

        WGPUBufferMapCallbackInfo cbInfo = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        cbInfo.mode = WGPUCallbackMode_AllowSpontaneous;
        cbInfo.userdata1 = &mapState;
        cbInfo.callback = [](WGPUMapAsyncStatus status, WGPUStringView /*msg*/, void* u1, void* /*u2*/) {
            if (auto* st = static_cast<MapState*>(u1)) {
                st->status = status;
                st->done = true;
            }
        };

        wgpuBufferMapAsync(readbackBuf_, WGPUMapMode_Read, 0, byteSize, cbInfo);
        while (!mapState.done) {
            wgpuDevicePoll(device_, true, nullptr);
        }
        if (mapState.status != WGPUMapAsyncStatus_Success) {
            return false;
        }

        const void* mapped = wgpuBufferGetConstMappedRange(readbackBuf_, 0, byteSize);
        if (!mapped) {
            wgpuBufferUnmap(readbackBuf_);
            return false;
        }
        out.width = width;
        out.height = height;
        out.data.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
        std::memcpy(out.data.data(), mapped, byteSize);
        wgpuBufferUnmap(readbackBuf_);
        return true;
    }

    void releaseStorageBuffersLocked() {
        if (srcBuf_) { wgpuBufferDestroy(srcBuf_); wgpuBufferRelease(srcBuf_); srcBuf_ = nullptr; }
        if (tmpBuf_) { wgpuBufferDestroy(tmpBuf_); wgpuBufferRelease(tmpBuf_); tmpBuf_ = nullptr; }
        if (dstBuf_) { wgpuBufferDestroy(dstBuf_); wgpuBufferRelease(dstBuf_); dstBuf_ = nullptr; }
        if (readbackBuf_) { wgpuBufferDestroy(readbackBuf_); wgpuBufferRelease(readbackBuf_); readbackBuf_ = nullptr; }
        bufCapacity_ = 0u;
    }

    void releaseResourcesLocked() {
        releaseStorageBuffersLocked();
        if (fbmPipe_) { wgpuComputePipelineRelease(fbmPipe_); fbmPipe_ = nullptr; }
        if (worleyPipe_) { wgpuComputePipelineRelease(worleyPipe_); worleyPipe_ = nullptr; }
        if (blurPipe_) { wgpuComputePipelineRelease(blurPipe_); blurPipe_ = nullptr; }
        if (aoPipe_) { wgpuComputePipelineRelease(aoPipe_); aoPipe_ = nullptr; }
        if (genPl_) { wgpuPipelineLayoutRelease(genPl_); genPl_ = nullptr; }
        if (genBgl_) { wgpuBindGroupLayoutRelease(genBgl_); genBgl_ = nullptr; }
        if (filterPl_) { wgpuPipelineLayoutRelease(filterPl_); filterPl_ = nullptr; }
        if (filterBgl_) { wgpuBindGroupLayoutRelease(filterBgl_); filterBgl_ = nullptr; }
        if (uboBuf_) { wgpuBufferDestroy(uboBuf_); wgpuBufferRelease(uboBuf_); uboBuf_ = nullptr; }
    }

    std::mutex mutex_;
    WGPUDevice device_{nullptr};
    WGPUQueue queue_{nullptr};
    WGPUBuffer uboBuf_{nullptr};
    WGPUBuffer srcBuf_{nullptr};
    WGPUBuffer tmpBuf_{nullptr};
    WGPUBuffer dstBuf_{nullptr};
    WGPUBuffer readbackBuf_{nullptr};
    size_t bufCapacity_{0u};
    WGPUBindGroupLayout genBgl_{nullptr};
    WGPUPipelineLayout genPl_{nullptr};
    WGPUBindGroupLayout filterBgl_{nullptr};
    WGPUPipelineLayout filterPl_{nullptr};
    WGPUComputePipeline fbmPipe_{nullptr};
    WGPUComputePipeline worleyPipe_{nullptr};
    WGPUComputePipeline blurPipe_{nullptr};
    WGPUComputePipeline aoPipe_{nullptr};
};
#endif // !defined(__EMSCRIPTEN__)

class WebGpuBatchBackend : public IBatchRenderBackend {
public:
    WebGpuBatchBackend() = default;
    ~WebGpuBatchBackend() override {
        shutdown();
    }

    bool initialize(void* windowHandle, uint32_t width, uint32_t height) override {
        width_ = width;
        height_ = height;

#if defined(__EMSCRIPTEN__)
        if (!windowHandle) {
            std::cerr << "[WebGPU] WebGpuBatchBackend requires a valid window handle on Emscripten." << std::endl;
            return false;
        }

        int hasDevice = EM_ASM_INT({
            return (typeof Module !== 'undefined' && Module['preinitializedWebGPUDevice']) ? 1 : 0;
        });
        if (!hasDevice) {
            std::cerr << "[WebGPU] Module['preinitializedWebGPUDevice'] is not available! Browser WebGPU device was not initialized." << std::endl;
            return false;
        }

        device_ = emscripten_webgpu_get_device();
        if (!device_) {
            std::cerr << "[WebGPU] Failed to retrieve WebGPU device from Emscripten!" << std::endl;
            return false;
        }

        {
            const int webLowCap = EM_ASM_INT({
                var cores = (typeof navigator !== 'undefined' && navigator.hardwareConcurrency) ? navigator.hardwareConcurrency : 4;
                var isMobile = (typeof navigator !== 'undefined' && /Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent || ''));
                var isCoarse = (typeof window !== 'undefined' && window.matchMedia && window.matchMedia('(pointer: coarse)').matches);
                var dev = (typeof Module !== 'undefined') ? Module['preinitializedWebGPUDevice'] : null;
                var maxTex = (dev && dev.limits && dev.limits.maxTextureDimension2D) ? dev.limits.maxTextureDimension2D : 8192;
                if (cores <= 2 || maxTex < 8192 || isMobile || isCoarse) return 1;
                return 0;
            });
            lowCapabilityHardware_ = (webLowCap != 0);
            std::cout << "[WebGPU] Web LowCap=" << (lowCapabilityHardware_ ? "yes" : "no") << std::endl;
        }

        WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvasDesc{};
        canvasDesc.chain.sType = WGPUSType_EmscriptenSurfaceSourceCanvasHTMLSelector;
        canvasDesc.selector = makeWgpuStringView("#canvas");

        WGPUSurfaceDescriptor surfDesc{};
        surfDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&canvasDesc);

        WGPUInstanceDescriptor instDesc{};
        instance_ = wgpuCreateInstance(&instDesc);
        surface_ = wgpuInstanceCreateSurface(instance_, &surfDesc);
        surfaceFormat_ = WGPUTextureFormat_BGRA8Unorm;
#else
        WGPUInstanceDescriptor instDesc{};
        instance_ = wgpuCreateInstance(&instDesc);
        if (!instance_) {
            std::cerr << "[WebGPU] Failed to create WGPUInstance on desktop!\n";
            return false;
        }

        if (windowHandle) {
#if defined(_WIN32)
            HWND hwnd = static_cast<HWND>(windowHandle);
            WGPUSurfaceSourceWindowsHWND winDesc{};
            winDesc.chain.sType = WGPUSType_SurfaceSourceWindowsHWND;
            winDesc.hinstance = GetModuleHandle(nullptr);
            winDesc.hwnd = hwnd;

            WGPUSurfaceDescriptor surfDesc{};
            surfDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&winDesc);
            surface_ = wgpuInstanceCreateSurface(instance_, &surfDesc);
#endif
        }

        struct ReqData {
            WGPUAdapter adapter{nullptr};
            WGPUDevice device{nullptr};
        } req;

        WGPURequestAdapterOptions aOpt{};
        aOpt.compatibleSurface = surface_;
        aOpt.powerPreference = BatchRenderer2D::preferLowPowerGpu()
            ? WGPUPowerPreference_LowPower
            : WGPUPowerPreference_HighPerformance;

        WGPURequestAdapterCallbackInfo aCb{};
        aCb.mode = WGPUCallbackMode_AllowProcessEvents;
        aCb.callback = [](WGPURequestAdapterStatus status, WGPUAdapter adp, WGPUStringView, void* u, void*) {
            if (status == WGPURequestAdapterStatus_Success) static_cast<ReqData*>(u)->adapter = adp;
        };
        aCb.userdata1 = &req;
        wgpuInstanceRequestAdapter(instance_, &aOpt, aCb);
        wgpuInstanceProcessEvents(instance_);
        adapter_ = req.adapter;
        if (!adapter_) {
            std::cerr << "[WebGPU] Failed to acquire WGPUAdapter on desktop!\n";
            return false;
        }

        {
            WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
            const WGPUStatus infoOk = wgpuAdapterGetInfo(adapter_, &info);
            WGPULimits limits{};
            const WGPUStatus limOk = wgpuAdapterGetLimits(adapter_, &limits);
            const unsigned int cores = std::thread::hardware_concurrency();

            bool lowCap = false;
            if (cores > 0 && cores <= 2) {
                lowCap = true;
            }
            if (infoOk == WGPUStatus_Success) {
                if (info.adapterType == WGPUAdapterType_CPU) {
                    lowCap = true;
                } else if (info.adapterType == WGPUAdapterType_IntegratedGPU) {
                    if ((cores > 0 && cores <= 4) ||
                        (limOk == WGPUStatus_Success && limits.maxTextureDimension2D < 8192)) {
                        lowCap = true;
                    }
                }
                const char* devName = (info.device.data && info.device.length > 0) ? info.device.data : "Unknown";
                std::cout << "[WebGPU] Adapter: " << devName
                          << " | Type=" << static_cast<int>(info.adapterType)
                          << " | Cores=" << cores
                          << " | LowCap=" << (lowCap ? "yes" : "no") << "\n";
                wgpuAdapterInfoFreeMembers(info);
            } else if (limOk == WGPUStatus_Success && limits.maxTextureDimension2D < 4096) {
                lowCap = true;
            }
            lowCapabilityHardware_ = lowCap;
        }

        WGPUDeviceDescriptor dDesc{};
        dDesc.deviceLostCallbackInfo.mode = WGPUCallbackMode_AllowSpontaneous;
        dDesc.deviceLostCallbackInfo.callback = [](WGPUDevice const*, WGPUDeviceLostReason reason, WGPUStringView msg, void*, void*) {
            if (reason == WGPUDeviceLostReason_Destroyed) return;
            std::cerr << "[WebGPU] Device lost (" << static_cast<int>(reason) << "): ";
            if (msg.data && msg.length > 0) {
                std::cerr.write(msg.data, static_cast<std::streamsize>(msg.length));
            }
            std::cerr << "\n";
            std::ofstream ofs("wgpu_error.log", std::ios::app);
            if (ofs) {
                ofs << "[WebGPU] Device lost (" << static_cast<int>(reason) << "): ";
                if (msg.data && msg.length > 0) {
                    ofs.write(msg.data, static_cast<std::streamsize>(msg.length));
                }
                ofs << "\n";
            }
        };
        dDesc.uncapturedErrorCallbackInfo.callback = [](WGPUDevice const*, WGPUErrorType type, WGPUStringView msg, void*, void*) {
            std::cerr << "[WebGPU] Uncaptured error (" << static_cast<int>(type) << "): ";
            if (msg.data && msg.length > 0) {
                std::cerr.write(msg.data, static_cast<std::streamsize>(msg.length));
            }
            std::cerr << "\n";
            std::ofstream ofs("wgpu_error.log", std::ios::app);
            if (ofs) {
                ofs << "[WebGPU] Uncaptured error (" << static_cast<int>(type) << "): ";
                if (msg.data && msg.length > 0) {
                    ofs.write(msg.data, static_cast<std::streamsize>(msg.length));
                }
                ofs << "\n";
            }
        };
        WGPURequestDeviceCallbackInfo dCb{};
        dCb.mode = WGPUCallbackMode_AllowProcessEvents;
        dCb.callback = [](WGPURequestDeviceStatus status, WGPUDevice dev, WGPUStringView, void* u, void*) {
            if (status == WGPURequestDeviceStatus_Success) static_cast<ReqData*>(u)->device = dev;
        };
        dCb.userdata1 = &req;
        wgpuAdapterRequestDevice(adapter_, &dDesc, dCb);
        wgpuInstanceProcessEvents(instance_);
        device_ = req.device;
        if (!device_) {
            std::cerr << "[WebGPU] Failed to acquire WGPUDevice on desktop!\n";
            return false;
        }

        surfaceFormat_ = WGPUTextureFormat_BGRA8Unorm;
        if (surface_) {
            WGPUSurfaceCapabilities caps{};
            wgpuSurfaceGetCapabilities(surface_, adapter_, &caps);
            bool foundUnorm = false;
            // Prefer non-sRGB Unorm format to preserve authored sRGB art assets without double-gamma wash
            for (size_t i = 0; i < caps.formatCount; ++i) {
                if (caps.formats[i] == WGPUTextureFormat_BGRA8Unorm) {
                    surfaceFormat_ = WGPUTextureFormat_BGRA8Unorm;
                    foundUnorm = true;
                    break;
                }
            }
            if (!foundUnorm) {
                for (size_t i = 0; i < caps.formatCount; ++i) {
                    if (caps.formats[i] == WGPUTextureFormat_RGBA8Unorm) {
                        surfaceFormat_ = WGPUTextureFormat_RGBA8Unorm;
                        foundUnorm = true;
                        break;
                    }
                }
            }
            if (!foundUnorm && caps.formatCount > 0) {
                surfaceFormat_ = caps.formats[0];
            }
            wgpuSurfaceCapabilitiesFreeMembers(caps);
        }
        isSrgbSurface_ = (surfaceFormat_ == WGPUTextureFormat_BGRA8UnormSrgb ||
                          surfaceFormat_ == WGPUTextureFormat_RGBA8UnormSrgb);
        std::cout << "[WebGPU] Surface format: " << (isSrgbSurface_ ? "sRGB (linearized)" : "UNORM (direct)") << "\n";
#endif

        if (surface_) {
            WGPUSurfaceConfiguration config{};
            config.device = device_;
            config.format = surfaceFormat_;
            config.usage = WGPUTextureUsage_RenderAttachment;
            config.viewFormatCount = 0;
            config.viewFormats = nullptr;
            config.alphaMode = WGPUCompositeAlphaMode_Auto;
            config.width = width_;
            config.height = height_;
            config.presentMode = WGPUPresentMode_Fifo;
            wgpuSurfaceConfigure(surface_, &config);
            surfaceConfiguredWidth_ = width_;
            surfaceConfiguredHeight_ = height_;
        }

        queue_ = wgpuDeviceGetQueue(device_);
        initShadersAndPipeline();
#if !defined(__EMSCRIPTEN__)
        procTexGpuAccel_.attach(device_, queue_);
        eatstextures::setGlobalProcTexGpuAccelerator(&procTexGpuAccel_);
#endif
        return true;
    }

    void shutdown() override {
#if !defined(__EMSCRIPTEN__)
        if (eatstextures::getGlobalProcTexGpuAccelerator() == &procTexGpuAccel_) {
            eatstextures::setGlobalProcTexGpuAccelerator(nullptr);
        }
        procTexGpuAccel_.detach();
#endif
        if (msaaTextureView_) {
            wgpuTextureViewRelease(msaaTextureView_);
            msaaTextureView_ = nullptr;
        }
        if (msaaTexture_) {
            wgpuTextureDestroy(msaaTexture_);
            wgpuTextureRelease(msaaTexture_);
            msaaTexture_ = nullptr;
        }
        releasePostFxSceneTexture();
        if (postFxPipeline_) {
            wgpuRenderPipelineRelease(postFxPipeline_);
            postFxPipeline_ = nullptr;
        }
        if (postFxPipeline4x_) {
            wgpuRenderPipelineRelease(postFxPipeline4x_);
            postFxPipeline4x_ = nullptr;
        }
        if (passthroughPostFxPipeline_) {
            wgpuRenderPipelineRelease(passthroughPostFxPipeline_);
            passthroughPostFxPipeline_ = nullptr;
        }
        if (passthroughPostFxPipeline4x_) {
            wgpuRenderPipelineRelease(passthroughPostFxPipeline4x_);
            passthroughPostFxPipeline4x_ = nullptr;
        }
        if (sharpBilinearPostFxPipeline_) {
            wgpuRenderPipelineRelease(sharpBilinearPostFxPipeline_);
            sharpBilinearPostFxPipeline_ = nullptr;
        }
        if (sharpBilinearPostFxPipeline4x_) {
            wgpuRenderPipelineRelease(sharpBilinearPostFxPipeline4x_);
            sharpBilinearPostFxPipeline4x_ = nullptr;
        }
        if (postFxBindGroup_) {
            wgpuBindGroupRelease(postFxBindGroup_);
            postFxBindGroup_ = nullptr;
        }
        if (postFxBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(postFxBindGroupLayout_);
            postFxBindGroupLayout_ = nullptr;
        }
        if (postFxPipelineLayout_) {
            wgpuPipelineLayoutRelease(postFxPipelineLayout_);
            postFxPipelineLayout_ = nullptr;
        }
        if (postFxUniformBuffer_) {
            wgpuBufferRelease(postFxUniformBuffer_);
            postFxUniformBuffer_ = nullptr;
        }
        if (postFxSampler_) {
            wgpuSamplerRelease(postFxSampler_);
            postFxSampler_ = nullptr;
        }
        if (postFxNearestSampler_) {
            wgpuSamplerRelease(postFxNearestSampler_);
            postFxNearestSampler_ = nullptr;
        }
        if (!customTargetView_ && !captureEnabled_ && currentBackBufferView_) {
            wgpuTextureViewRelease(currentBackBufferView_);
        }
        currentBackBufferView_ = nullptr;
        customTargetView_ = nullptr;
        disableOffscreenCapture();
        if (currentSurfaceTexture_.texture) {
            wgpuTextureRelease(currentSurfaceTexture_.texture);
            currentSurfaceTexture_.texture = nullptr;
        }
        if (rgbaTextureMip0View_) {
            wgpuTextureViewRelease(rgbaTextureMip0View_);
            rgbaTextureMip0View_ = nullptr;
        }
        if (rgbaTextureView_) {
            wgpuTextureViewRelease(rgbaTextureView_);
            rgbaTextureView_ = nullptr;
        }
        if (rgbaTexture_) {
            wgpuTextureDestroy(rgbaTexture_);
            wgpuTextureRelease(rgbaTexture_);
            rgbaTexture_ = nullptr;
        }
        if (mipmapComputePipeline_) {
            wgpuComputePipelineRelease(mipmapComputePipeline_);
            mipmapComputePipeline_ = nullptr;
        }
        if (mipmapComputePipelineLayout_) {
            wgpuPipelineLayoutRelease(mipmapComputePipelineLayout_);
            mipmapComputePipelineLayout_ = nullptr;
        }
        if (mipmapComputeBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(mipmapComputeBindGroupLayout_);
            mipmapComputeBindGroupLayout_ = nullptr;
        }
        if (mipmapComputeUniformBuffer_) {
            wgpuBufferDestroy(mipmapComputeUniformBuffer_);
            wgpuBufferRelease(mipmapComputeUniformBuffer_);
            mipmapComputeUniformBuffer_ = nullptr;
        }
        releaseMarbleComputeResources();
        if (bgTextureView_) {
            wgpuTextureViewRelease(bgTextureView_);
            bgTextureView_ = nullptr;
        }
        if (bgTexture_) {
            wgpuTextureDestroy(bgTexture_);
            wgpuTextureRelease(bgTexture_);
            bgTexture_ = nullptr;
        }
        if (bgMaterialView_) {
            wgpuTextureViewRelease(bgMaterialView_);
            bgMaterialView_ = nullptr;
        }
        if (bgMaterialTexture_) {
            wgpuTextureDestroy(bgMaterialTexture_);
            wgpuTextureRelease(bgMaterialTexture_);
            bgMaterialTexture_ = nullptr;
        }
        if (bgMatBakePipeline_) {
            wgpuRenderPipelineRelease(bgMatBakePipeline_);
            bgMatBakePipeline_ = nullptr;
        }
        if (bgMatBakeBindGroup_) {
            wgpuBindGroupRelease(bgMatBakeBindGroup_);
            bgMatBakeBindGroup_ = nullptr;
        }
        if (bgMatBakeUniformBuffer_) {
            wgpuBufferDestroy(bgMatBakeUniformBuffer_);
            wgpuBufferRelease(bgMatBakeUniformBuffer_);
            bgMatBakeUniformBuffer_ = nullptr;
        }
        if (bgMatBakePipelineLayout_) {
            wgpuPipelineLayoutRelease(bgMatBakePipelineLayout_);
            bgMatBakePipelineLayout_ = nullptr;
        }
        if (bgMatBakeBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(bgMatBakeBindGroupLayout_);
            bgMatBakeBindGroupLayout_ = nullptr;
        }
        if (bgBakePipeline_) {
            wgpuRenderPipelineRelease(bgBakePipeline_);
            bgBakePipeline_ = nullptr;
        }
        if (bgBakeBindGroup_) {
            wgpuBindGroupRelease(bgBakeBindGroup_);
            bgBakeBindGroup_ = nullptr;
        }
        if (bgBakeUniformBuffer_) {
            wgpuBufferDestroy(bgBakeUniformBuffer_);
            wgpuBufferRelease(bgBakeUniformBuffer_);
            bgBakeUniformBuffer_ = nullptr;
        }
        if (bgBakePipelineLayout_) {
            wgpuPipelineLayoutRelease(bgBakePipelineLayout_);
            bgBakePipelineLayout_ = nullptr;
        }
        if (bgBakeBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(bgBakeBindGroupLayout_);
            bgBakeBindGroupLayout_ = nullptr;
        }
        cachedBgBakeWgsl_.clear();
        for (auto& kv : cardBakePipelines_) {
            if (kv.second) wgpuRenderPipelineRelease(kv.second);
        }
        cardBakePipelines_.clear();
        for (auto& kv : cardStylePipelines_) {
            if (kv.second) wgpuRenderPipelineRelease(kv.second);
        }
        cardStylePipelines_.clear();
        if (cardStyleBindGroupBase_) {
            wgpuBindGroupRelease(cardStyleBindGroupBase_);
            cardStyleBindGroupBase_ = nullptr;
        }
        if (cardStyleBindGroupScratch_) {
            wgpuBindGroupRelease(cardStyleBindGroupScratch_);
            cardStyleBindGroupScratch_ = nullptr;
        }
        if (cardStyleUniformBuffer_) {
            wgpuBufferDestroy(cardStyleUniformBuffer_);
            wgpuBufferRelease(cardStyleUniformBuffer_);
            cardStyleUniformBuffer_ = nullptr;
        }
        if (cardStylePipelineLayout_) {
            wgpuPipelineLayoutRelease(cardStylePipelineLayout_);
            cardStylePipelineLayout_ = nullptr;
        }
        if (cardStyleBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(cardStyleBindGroupLayout_);
            cardStyleBindGroupLayout_ = nullptr;
        }
        if (cardStyleScratchTextureView_) {
            wgpuTextureViewRelease(cardStyleScratchTextureView_);
            cardStyleScratchTextureView_ = nullptr;
        }
        if (cardStyleScratchTexture_) {
            wgpuTextureDestroy(cardStyleScratchTexture_);
            wgpuTextureRelease(cardStyleScratchTexture_);
            cardStyleScratchTexture_ = nullptr;
        }
        if (cardCondPipeline_) {
            wgpuRenderPipelineRelease(cardCondPipeline_);
            cardCondPipeline_ = nullptr;
        }
        if (cardCondBindGroup_) {
            wgpuBindGroupRelease(cardCondBindGroup_);
            cardCondBindGroup_ = nullptr;
        }
        if (cardCondUniformBuffer_) {
            wgpuBufferDestroy(cardCondUniformBuffer_);
            wgpuBufferRelease(cardCondUniformBuffer_);
            cardCondUniformBuffer_ = nullptr;
        }
        if (cardCondPipelineLayout_) {
            wgpuPipelineLayoutRelease(cardCondPipelineLayout_);
            cardCondPipelineLayout_ = nullptr;
        }
        if (cardCondBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(cardCondBindGroupLayout_);
            cardCondBindGroupLayout_ = nullptr;
        }
        if (cardBaseAtlasTextureView_) {
            wgpuTextureViewRelease(cardBaseAtlasTextureView_);
            cardBaseAtlasTextureView_ = nullptr;
        }
        if (cardBaseAtlasTexture_) {
            wgpuTextureDestroy(cardBaseAtlasTexture_);
            wgpuTextureRelease(cardBaseAtlasTexture_);
            cardBaseAtlasTexture_ = nullptr;
        }
        if (cardOverlayBindGroup_) {
            wgpuBindGroupRelease(cardOverlayBindGroup_);
            cardOverlayBindGroup_ = nullptr;
        }
        if (cardOverlayTextureView_) {
            wgpuTextureViewRelease(cardOverlayTextureView_);
            cardOverlayTextureView_ = nullptr;
        }
        if (cardOverlayTexture_) {
            wgpuTextureDestroy(cardOverlayTexture_);
            wgpuTextureRelease(cardOverlayTexture_);
            cardOverlayTexture_ = nullptr;
        }
        if (cardBgSnapTextureView_) {
            wgpuTextureViewRelease(cardBgSnapTextureView_);
            cardBgSnapTextureView_ = nullptr;
        }
        if (cardBgSnapTexture_) {
            wgpuTextureDestroy(cardBgSnapTexture_);
            wgpuTextureRelease(cardBgSnapTexture_);
            cardBgSnapTexture_ = nullptr;
        }
        if (cardOverlayUniformBuffer_) {
            wgpuBufferDestroy(cardOverlayUniformBuffer_);
            wgpuBufferRelease(cardOverlayUniformBuffer_);
            cardOverlayUniformBuffer_ = nullptr;
        }
        if (cardOverlayPipeline_) {
            wgpuRenderPipelineRelease(cardOverlayPipeline_);
            cardOverlayPipeline_ = nullptr;
        }
        if (cardOverlayPipelineLayout_) {
            wgpuPipelineLayoutRelease(cardOverlayPipelineLayout_);
            cardOverlayPipelineLayout_ = nullptr;
        }
        if (cardOverlayBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(cardOverlayBindGroupLayout_);
            cardOverlayBindGroupLayout_ = nullptr;
        }
        cardOverlayW_ = 0;
        cardOverlayH_ = 0;
        if (cardMeshPipeline_) {
            wgpuRenderPipelineRelease(cardMeshPipeline_);
            cardMeshPipeline_ = nullptr;
        }
        if (cardMeshBindGroup_) {
            wgpuBindGroupRelease(cardMeshBindGroup_);
            cardMeshBindGroup_ = nullptr;
        }
        if (cardMeshUniformBuffer_) {
            wgpuBufferDestroy(cardMeshUniformBuffer_);
            wgpuBufferRelease(cardMeshUniformBuffer_);
            cardMeshUniformBuffer_ = nullptr;
        }
        if (cardMeshPipelineLayout_) {
            wgpuPipelineLayoutRelease(cardMeshPipelineLayout_);
            cardMeshPipelineLayout_ = nullptr;
        }
        if (cardMeshBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(cardMeshBindGroupLayout_);
            cardMeshBindGroupLayout_ = nullptr;
        }
        if (cardMsaaColorView_) {
            wgpuTextureViewRelease(cardMsaaColorView_);
            cardMsaaColorView_ = nullptr;
        }
        if (cardMsaaColorTexture_) {
            wgpuTextureDestroy(cardMsaaColorTexture_);
            wgpuTextureRelease(cardMsaaColorTexture_);
            cardMsaaColorTexture_ = nullptr;
        }
        if (cardMsaaResolveView_) {
            wgpuTextureViewRelease(cardMsaaResolveView_);
            cardMsaaResolveView_ = nullptr;
        }
        if (cardMsaaResolveTexture_) {
            wgpuTextureDestroy(cardMsaaResolveTexture_);
            wgpuTextureRelease(cardMsaaResolveTexture_);
            cardMsaaResolveTexture_ = nullptr;
        }
        if (bindGroup1x_) {
            wgpuBindGroupRelease(bindGroup1x_);
            bindGroup1x_ = nullptr;
        }
        if (bindGroup4x_) {
            wgpuBindGroupRelease(bindGroup4x_);
            bindGroup4x_ = nullptr;
        }
        bindGroup_ = nullptr;
        if (uniformBuffer_) {
            wgpuBufferDestroy(uniformBuffer_);
            wgpuBufferRelease(uniformBuffer_);
            uniformBuffer_ = nullptr;
        }
        if (fontSampler_) {
            wgpuSamplerRelease(fontSampler_);
            fontSampler_ = nullptr;
        }
        if (cloudSampler_) {
            wgpuSamplerRelease(cloudSampler_);
            cloudSampler_ = nullptr;
        }
        if (cloudTextureView_) {
            wgpuTextureViewRelease(cloudTextureView_);
            cloudTextureView_ = nullptr;
        }
        if (cloudTexture_) {
            wgpuTextureDestroy(cloudTexture_);
            wgpuTextureRelease(cloudTexture_);
            cloudTexture_ = nullptr;
        }
        if (wetMapBindGroup_) {
            wgpuBindGroupRelease(wetMapBindGroup_);
            wetMapBindGroup_ = nullptr;
        }
        if (wetMapPipeline_) {
            wgpuRenderPipelineRelease(wetMapPipeline_);
            wetMapPipeline_ = nullptr;
        }
        if (wetMapUniformBuffer_) {
            wgpuBufferDestroy(wetMapUniformBuffer_);
            wgpuBufferRelease(wetMapUniformBuffer_);
            wetMapUniformBuffer_ = nullptr;
        }
        if (wetMapView_) {
            wgpuTextureViewRelease(wetMapView_);
            wetMapView_ = nullptr;
        }
        if (wetMapTexture_) {
            wgpuTextureDestroy(wetMapTexture_);
            wgpuTextureRelease(wetMapTexture_);
            wetMapTexture_ = nullptr;
        }
        if (goboMaskBindGroup_) {
            wgpuBindGroupRelease(goboMaskBindGroup_);
            goboMaskBindGroup_ = nullptr;
        }
        if (goboMaskPipeline_) {
            wgpuRenderPipelineRelease(goboMaskPipeline_);
            goboMaskPipeline_ = nullptr;
        }
        if (goboMaskView_) {
            wgpuTextureViewRelease(goboMaskView_);
            goboMaskView_ = nullptr;
        }
        if (goboMaskTexture_) {
            wgpuTextureDestroy(goboMaskTexture_);
            wgpuTextureRelease(goboMaskTexture_);
            goboMaskTexture_ = nullptr;
        }
        if (fontTextureView_) {
            wgpuTextureViewRelease(fontTextureView_);
            fontTextureView_ = nullptr;
        }
        if (fontTexture_) {
            wgpuTextureDestroy(fontTexture_);
            wgpuTextureRelease(fontTexture_);
            fontTexture_ = nullptr;
        }
        if (pipeline1x_) {
            wgpuRenderPipelineRelease(pipeline1x_);
            pipeline1x_ = nullptr;
        }
        if (pipeline4x_) {
            wgpuRenderPipelineRelease(pipeline4x_);
            pipeline4x_ = nullptr;
        }
        if (shadowPipeline1x_) {
            wgpuRenderPipelineRelease(shadowPipeline1x_);
            shadowPipeline1x_ = nullptr;
        }
        if (shadowBindGroup1x_) {
            wgpuBindGroupRelease(shadowBindGroup1x_);
            shadowBindGroup1x_ = nullptr;
        }
        releaseShadowTexture();
        if (shadowCompositePipeline1x_) {
            wgpuRenderPipelineRelease(shadowCompositePipeline1x_);
            shadowCompositePipeline1x_ = nullptr;
        }
        if (shadowCompositePipeline4x_) {
            wgpuRenderPipelineRelease(shadowCompositePipeline4x_);
            shadowCompositePipeline4x_ = nullptr;
        }
        if (shadowCompositeBindGroupLayout_) {
            wgpuBindGroupLayoutRelease(shadowCompositeBindGroupLayout_);
            shadowCompositeBindGroupLayout_ = nullptr;
        }
        if (shadowCompositePipelineLayout_) {
            wgpuPipelineLayoutRelease(shadowCompositePipelineLayout_);
            shadowCompositePipelineLayout_ = nullptr;
        }
        if (shadowCompositeSampler_) {
            wgpuSamplerRelease(shadowCompositeSampler_);
            shadowCompositeSampler_ = nullptr;
        }
        pipeline_ = nullptr;
        if (frameEncoder_) {
            wgpuCommandEncoderRelease(frameEncoder_);
            frameEncoder_ = nullptr;
        }
        if (vertexBuffer_) {
            wgpuBufferDestroy(vertexBuffer_);
            wgpuBufferRelease(vertexBuffer_);
            vertexBuffer_ = nullptr;
            vertexBufferSize_ = 0;
        }
        if (queue_) {
            wgpuQueueRelease(queue_);
            queue_ = nullptr;
        }
        if (surface_) {
            wgpuSurfaceRelease(surface_);
            surface_ = nullptr;
        }
#if !defined(__EMSCRIPTEN__)
        if (device_) {
            wgpuDeviceRelease(device_);
            device_ = nullptr;
        }
        if (adapter_) {
            wgpuAdapterRelease(adapter_);
            adapter_ = nullptr;
        }
        if (instance_) {
            wgpuInstanceRelease(instance_);
            instance_ = nullptr;
        }
#endif
    }

    uint32_t surfaceConfiguredWidth_{0};
    uint32_t surfaceConfiguredHeight_{0};

    void setScissorRect(float x, float y, float w, float h) override {
        hasScissor_ = true;
        float rx = std::max(0.0f, x);
        float ry = std::max(0.0f, y);
        float rw = std::max(0.0f, w);
        float rh = std::max(0.0f, h);
        if (rx + rw > static_cast<float>(width_)) rw = std::max(0.0f, static_cast<float>(width_) - rx);
        if (ry + rh > static_cast<float>(height_)) rh = std::max(0.0f, static_cast<float>(height_) - ry);
        scissorX_ = static_cast<uint32_t>(std::round(rx));
        scissorY_ = static_cast<uint32_t>(std::round(ry));
        scissorW_ = static_cast<uint32_t>(std::round(rw));
        scissorH_ = static_cast<uint32_t>(std::round(rh));
    }

    void clearScissorRect() override {
        hasScissor_ = false;
    }

    void setAntiAliasingMode(int /*mode*/) override {
        // MSAA removed: GUI text uses pre-baked 4-bit AA Terminus atlas; render strictly at 1x.
        antiAliasingMode_ = 1;
        sampleCount_ = 1;
        updateActivePipeline();
    }

    void updateActivePipeline() noexcept {
        pipeline_ = pipeline1x_;
        bindGroup_ = bindGroup1x_;
        sampleCount_ = 1;
    }

    void reallocateMsaaTexture(uint32_t /*width*/, uint32_t /*height*/) {
        lastBgRgba_ = nullptr;
        releasePostFxSceneTexture();
    }

    void resize(uint32_t width, uint32_t height) override {
        if (width == 0 || height == 0) return;
        if (width == surfaceConfiguredWidth_ && height == surfaceConfiguredHeight_ && surface_ && device_) {
            return;
        }
        surfaceConfiguredWidth_ = width;
        surfaceConfiguredHeight_ = height;
        width_ = width;
        height_ = height;
        if (currentBackBufferView_) {
            if (!customTargetView_ && !captureEnabled_) {
                wgpuTextureViewRelease(currentBackBufferView_);
            }
            currentBackBufferView_ = nullptr;
        }
        if (currentSurfaceTexture_.texture) {
            wgpuTextureRelease(currentSurfaceTexture_.texture);
            currentSurfaceTexture_.texture = nullptr;
        }
        if (surface_ && device_ && !customTargetView_) {
            WGPUSurfaceConfiguration config{};
            config.device = device_;
            config.format = surfaceFormat_;
            config.usage = WGPUTextureUsage_RenderAttachment;
            config.alphaMode = WGPUCompositeAlphaMode_Auto;
            config.width = width_;
            config.height = height_;
            config.presentMode = WGPUPresentMode_Fifo;
            wgpuSurfaceConfigure(surface_, &config);
            surfaceConfiguredWidth_ = width_;
            surfaceConfiguredHeight_ = height_;
        }
        reallocateMsaaTexture(width, height);
    }

    struct GpuUniforms {
        float viewport[2];
        float gamma;
        float time;
        float lightPos[3];
        float lightIntensity;
        float lightColor[4];
        float ambientLight[4];
        float sceneAtmosphere[4]; // x=goboType (0..12), y=goboSoftness, z=rainIntensity (0..1), w=dustMotes
        float steadyLight[4];     // x,y,z=steady base light pos, w=lightAngle (0..3)
        float cameraTransform[4]; // x=invZoom, y=focusX, z=focusY, w=active (0 or 1)
        float cloudParams[4];     // x=cloudOpacity (0..1)
        float goboTransform[4];   // x=offsetX, y=offsetY, z=scale, w=rotationRad
        float tableOverlayParams[4];    // x=pattern (0..4), y=opacity (0..1), z=finish (0..5), w=surfaceBlend (0..1)
        float tableOverlayTransform[4]; // x=offsetX, y=offsetY, z=scale, w=rotationRad
        float tableOverlayExtra[4];     // x=blur (0..1), y=clockSec12h, z,w=reserved
        float goboMotion[4];            // x=integratedPhase, y=speed, z=biomeMode (0=trees,1=viaduct,2=station), w=tunnelDarkness (0..1)
        float accentMeta[4];            // x=activeCount (0..6), yzw=reserved
        float accentPosRadius[6][4];    // xyz=worldPos, w=invRadiusSq
        float accentColorPower[6][4];   // rgb=linearColor, w=intensity
        float accentSpotParams[6][4];   // xy=aimDir, z=cosOuter, w=cosInner (<= 0 => point light)
    };

    void fillGpuUniforms(GpuUniforms& ubo, float w, float h) const noexcept {
        ubo.viewport[0] = w;
        ubo.viewport[1] = h;
        ubo.gamma = isSrgbSurface_ ? 2.2f : 1.0f;
        ubo.time = shaderTime_;
        ubo.lightPos[0] = globalLight_.x;
        ubo.lightPos[1] = globalLight_.y;
        ubo.lightPos[2] = globalLight_.z;
        ubo.lightIntensity = globalLight_.intensity;
        for (int i = 0; i < 4; ++i) {
            ubo.lightColor[i] = lightColor_[i];
            ubo.ambientLight[i] = ambientLight_[i];
            ubo.sceneAtmosphere[i] = sceneAtmosphere_[i];
            ubo.steadyLight[i] = steadyLight_[i];
            ubo.cameraTransform[i] = cameraTransform_[i];
            ubo.cloudParams[i] = cloudParams_[i];
            ubo.goboTransform[i] = goboTransform_[i];
            ubo.tableOverlayParams[i] = tableOverlayParams_[i];
            ubo.tableOverlayTransform[i] = tableOverlayTransform_[i];
            ubo.tableOverlayExtra[i] = tableOverlayExtra_[i];
            ubo.goboMotion[i] = goboMotion_[i];
            ubo.accentMeta[i] = accentMeta_[i];
        }
        for (uint32_t k = 0; k < kMaxAccentLights; ++k) {
            for (int i = 0; i < 4; ++i) {
                ubo.accentPosRadius[k][i] = accentPosRadius_[k][i];
                ubo.accentColorPower[k][i] = accentColorPower_[k][i];
                ubo.accentSpotParams[k][i] = accentSpotParams_[k][i];
            }
        }
        // Populate real local wall-clock seconds in [0, 43200) for living Steampunk Clock overlay
        if (tableOverlayParams_[0] > 4.5f) {
            const auto nowTp = std::chrono::system_clock::now();
            const auto msEpoch = std::chrono::duration_cast<std::chrono::milliseconds>(nowTp.time_since_epoch()).count();
            const std::time_t nowSec = static_cast<std::time_t>(msEpoch / 1000);
            const double fracSec = static_cast<double>(msEpoch % 1000) * 0.001;
            std::tm localTm{};
#if defined(_WIN32)
            localtime_s(&localTm, &nowSec);
#else
            localtime_r(&nowSec, &localTm);
#endif
            const double sec12h = static_cast<double>((localTm.tm_hour % 12) * 3600 + localTm.tm_min * 60 + localTm.tm_sec) + fracSec;
            ubo.tableOverlayExtra[1] = static_cast<float>(sec12h);
        }
    }

    void beginPass(float width, float height) override {
        frameDraws_.clear();
        frameVertices_.clear();
        width_ = static_cast<uint32_t>(std::round(width));
        height_ = static_cast<uint32_t>(std::round(height));
        uniformsDirty_ = true;
        if (!customTargetView_ && !captureEnabled_ && currentBackBufferView_) {
            wgpuTextureViewRelease(currentBackBufferView_);
        }
        currentBackBufferView_ = nullptr;
        if (currentSurfaceTexture_.texture) {
            wgpuTextureRelease(currentSurfaceTexture_.texture);
            currentSurfaceTexture_.texture = nullptr;
        }
        isFirstBatchOfFrame_ = true;
        wetMapUpdatedThisFrame_ = false;
        goboMaskUpdatedThisFrame_ = false;
        postFxAppliedThisFrame_ = false;
        postFxRenderedToMsaa_ = false;
        inShadowLayer_ = false;
        shadowLayerFirstBatch_ = false;
        shadowLayerHasDraws_ = false;
        msaaNeedsSurfaceResolve_ = false;
        msaaNeedsPostFxResolve_ = false;
        vertexBufferUsed_ = 0;
        if (frameEncoder_) {
            wgpuCommandEncoderRelease(frameEncoder_);
            frameEncoder_ = nullptr;
        }
    }

    void updateFontTexture(int x, int y, int w, int h, const unsigned char* data, int atlasW, int atlasH) override {
        if (!device_ || !queue_ || !fontTexture_ || !data || w <= 0 || h <= 0 || atlasW <= 0 || atlasH <= 0) return;
        if (x < 0 || y < 0 || x + w > 1024 || y + h > 1024 || x + w > atlasW || y + h > atlasH) return;

        WGPUTexelCopyTextureInfo dst{};
        dst.texture = fontTexture_;
        dst.mipLevel = 0;
        dst.origin = WGPUOrigin3D{ static_cast<uint32_t>(x), static_cast<uint32_t>(y), 0 };
        dst.aspect = WGPUTextureAspect_All;

        WGPUTexelCopyBufferLayout layout{};
        layout.offset = static_cast<uint64_t>(y * atlasW + x);
        layout.bytesPerRow = static_cast<uint32_t>(atlasW);
        layout.rowsPerImage = static_cast<uint32_t>(atlasH);

        WGPUExtent3D writeSize{ static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };
        size_t totalDataSize = static_cast<size_t>(atlasW * atlasH);

        wgpuQueueWriteTexture(queue_, &dst, data, totalDataSize, &layout, &writeSize);
    }

    WGPUCommandEncoder ensureFrameEncoder() {
        if (!frameEncoder_ && device_) {
            WGPUCommandEncoderDescriptor encDesc{};
            frameEncoder_ = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        }
        return frameEncoder_;
    }

    void submitFrameEncoder() {
        if (frameEncoder_ && queue_) {
            WGPUCommandBufferDescriptor cmdBufDesc{};
            WGPUCommandBuffer commands = wgpuCommandEncoderFinish(frameEncoder_, &cmdBufDesc);
            wgpuCommandEncoderRelease(frameEncoder_);
            frameEncoder_ = nullptr;
            if (commands) {
                wgpuQueueSubmit(queue_, 1, &commands);
                wgpuCommandBufferRelease(commands);
            }
        }
    }

    bool acquireSurfaceTexture() {
        if (!surface_ || !device_) return false;
        wgpuSurfaceGetCurrentTexture(surface_, &currentSurfaceTexture_);
        if (currentSurfaceTexture_.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
            currentSurfaceTexture_.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
            if (currentSurfaceTexture_.texture) {
                wgpuTextureRelease(currentSurfaceTexture_.texture);
                currentSurfaceTexture_.texture = nullptr;
            }
            if (width_ > 0 && height_ > 0) {
                WGPUSurfaceConfiguration config{};
                config.device = device_;
                config.format = surfaceFormat_;
                config.usage = WGPUTextureUsage_RenderAttachment;
                config.alphaMode = WGPUCompositeAlphaMode_Auto;
                config.width = width_;
                config.height = height_;
                config.presentMode = WGPUPresentMode_Fifo;
                wgpuSurfaceConfigure(surface_, &config);
                surfaceConfiguredWidth_ = width_;
                surfaceConfiguredHeight_ = height_;
                wgpuSurfaceGetCurrentTexture(surface_, &currentSurfaceTexture_);
            }
        }
        if (currentSurfaceTexture_.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
            currentSurfaceTexture_.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
            if (currentSurfaceTexture_.texture) {
                wgpuTextureRelease(currentSurfaceTexture_.texture);
                currentSurfaceTexture_.texture = nullptr;
            }
            return false;
        }
        if (!currentSurfaceTexture_.texture) return false;

        WGPUTextureViewDescriptor viewDesc{};
        viewDesc.format = surfaceFormat_;
        viewDesc.dimension = WGPUTextureViewDimension_2D;
        viewDesc.baseMipLevel = 0;
        viewDesc.mipLevelCount = 1;
        viewDesc.baseArrayLayer = 0;
        viewDesc.arrayLayerCount = 1;
        viewDesc.aspect = WGPUTextureAspect_All;

        currentBackBufferView_ = wgpuTextureCreateView(currentSurfaceTexture_.texture, &viewDesc);
        if (!currentBackBufferView_) {
            wgpuTextureRelease(currentSurfaceTexture_.texture);
            currentSurfaceTexture_.texture = nullptr;
            return false;
        }
        return true;
    }

    void flushPendingDraws(WGPUCommandEncoder existingEncoder = nullptr, bool resolveToTarget = false) {
        if (frameDraws_.empty() || frameVertices_.empty() || !device_ || !pipeline_) {
            frameDraws_.clear();
            frameVertices_.clear();
            return;
        }
        if (!customTargetView_ && !surface_) {
            frameDraws_.clear();
            frameVertices_.clear();
            return;
        }

        const bool renderToPostFxScene = (isOffscreenSceneActive() &&
                                          !postFxAppliedThisFrame_ && !customTargetView_);
        uint32_t targetW = width_;
        uint32_t targetH = height_;
        if (renderToPostFxScene) {
            ensurePostFxSceneTexture();
            if (postFxSceneW_ > 0 && postFxSceneH_ > 0) {
                targetW = postFxSceneW_;
                targetH = postFxSceneH_;
            }
        }

        WGPUTextureView targetView = nullptr;
        if (inShadowLayer_) {
            ShadowTarget& shadowSlot = renderToPostFxScene ? shadowTargetScene_ : shadowTargetNative_;
            const uint32_t shadowW = std::max(1u, (targetW + 1u) / 2u);
            const uint32_t shadowH = std::max(1u, (targetH + 1u) / 2u);
            ensureShadowTexture(shadowSlot, shadowW, shadowH);
            targetView = shadowSlot.view;
            targetW = shadowW;
            targetH = shadowH;
        } else if (renderToPostFxScene) {
            targetView = postFxSceneView_;
        }
        if (!targetView) {
            if (captureEnabled_ && captureView_) {
                currentBackBufferView_ = captureView_;
            } else if (customTargetView_) {
                currentBackBufferView_ = customTargetView_;
            } else if (!currentBackBufferView_) {
                if (!acquireSurfaceTexture()) {
                    frameDraws_.clear();
                    frameVertices_.clear();
                    return;
                }
            }
            targetView = currentBackBufferView_;
        }

        const uint64_t bufferSize = static_cast<uint64_t>(frameVertices_.size()) * sizeof(Vertex2D);
        if (uniformsDirty_ && device_ && queue_ && uniformBuffer_ && width_ > 0 && height_ > 0) {
            if (!existingEncoder && frameEncoder_) {
                submitFrameEncoder();
            }
            GpuUniforms ubo{};
            fillGpuUniforms(ubo, static_cast<float>(width_), static_cast<float>(height_));
            wgpuQueueWriteBuffer(queue_, uniformBuffer_, 0, &ubo, sizeof(ubo));
            uniformsDirty_ = false;
        }
        uint64_t writeOffset = (vertexBufferUsed_ + 3ULL) & ~3ULL;
        if (writeOffset + bufferSize > vertexBufferSize_ || !vertexBuffer_) {
            if (vertexBuffer_) {
                wgpuBufferRelease(vertexBuffer_);
                vertexBuffer_ = nullptr;
            }
            uint64_t newCap = std::max<uint64_t>(bufferSize, 524288ULL);
            if (newCap < vertexBufferSize_ * 2) {
                newCap = vertexBufferSize_ * 2;
            }
            WGPUBufferDescriptor bufDesc{};
            bufDesc.size = newCap;
            bufDesc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
            vertexBuffer_ = wgpuDeviceCreateBuffer(device_, &bufDesc);
            if (!vertexBuffer_) {
                vertexBufferSize_ = 0;
                vertexBufferUsed_ = 0;
                frameDraws_.clear();
                frameVertices_.clear();
                return;
            }
            vertexBufferSize_ = newCap;
            writeOffset = 0;
        }
        wgpuQueueWriteBuffer(queue_, vertexBuffer_, writeOffset, frameVertices_.data(), bufferSize);
        vertexBufferUsed_ = writeOffset + bufferSize;

        WGPUCommandEncoder encoder = existingEncoder ? existingEncoder : ensureFrameEncoder();
        if (!encoder) return;

        if (!wetMapUpdatedThisFrame_ && sceneAtmosphere_[2] > 0.004f) {
            updateWetMapPass(encoder);
            wetMapUpdatedThisFrame_ = true;
        }
        if (!goboMaskUpdatedThisFrame_ && sceneAtmosphere_[0] >= 0.5f) {
            updateGoboMaskPass(encoder);
            goboMaskUpdatedThisFrame_ = true;
        }
        if (rgbaAtlasMipsDirty_ && rgbaTexture_) {
            encodeMipmapChainCompute(encoder, rgbaTexture_, 4096u, 4096u, kCardAtlasMips, false);
            rgbaAtlasMipsDirty_ = false;
        }

        WGPURenderPassColorAttachment colorAttachment{};
        const bool scaledScenePass = (renderToPostFxScene && postFxSceneW_ > 0 && postFxSceneH_ > 0 &&
                                      (postFxSceneW_ != width_ || postFxSceneH_ != height_));
        WGPUTextureView activeMsaaView = scaledScenePass ? postFxMsaaTextureView_ : msaaTextureView_;
        const bool postFxAllowsMsaa = (!postFxAppliedThisFrame_ || postFxRenderedToMsaa_);
        const bool useMsaa = (!inShadowLayer_ && postFxAllowsMsaa && !(renderToPostFxScene && pixelArtMode_) && sampleCount_ > 1 && activeMsaaView != nullptr);
        if (useMsaa) {
            colorAttachment.view = activeMsaaView;
            // Defer MSAA resolve until applyPostFxPassInternal() / endPass() so target is resolved only once
            const bool deferResolve = !resolveToTarget;
            colorAttachment.resolveTarget = deferResolve ? nullptr : targetView;
            if (renderToPostFxScene) {
                msaaNeedsPostFxResolve_ = deferResolve;
            } else {
                msaaNeedsSurfaceResolve_ = deferResolve;
            }
        } else {
            colorAttachment.view = targetView;
            colorAttachment.resolveTarget = nullptr;
        }
        colorAttachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        if (inShadowLayer_) {
            colorAttachment.loadOp = shadowLayerFirstBatch_ ? WGPULoadOp_Clear : WGPULoadOp_Load;
            colorAttachment.storeOp = WGPUStoreOp_Store;
            colorAttachment.clearValue = WGPUColor{0.0, 0.0, 0.0, 0.0};
            shadowLayerFirstBatch_ = false;
            shadowLayerHasDraws_ = true;
        } else {
            colorAttachment.loadOp = isFirstBatchOfFrame_ ? WGPULoadOp_Clear : WGPULoadOp_Load;
            colorAttachment.storeOp = WGPUStoreOp_Store;
            colorAttachment.clearValue = WGPUColor{0.08, 0.09, 0.12, 1.0};
            isFirstBatchOfFrame_ = false;
        }

        WGPURenderPassDescriptor passDesc{};
        passDesc.colorAttachmentCount = 1;
        passDesc.colorAttachments = &colorAttachment;

        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &passDesc);
        WGPURenderPipeline activePipeline = pipeline_;
        WGPUBindGroup activeBindGroup = bindGroup_;
        if (inShadowLayer_ && shadowPipeline1x_) {
            activePipeline = shadowPipeline1x_;
            activeBindGroup = shadowBindGroup1x_ ? shadowBindGroup1x_ : bindGroup_;
        } else if (!useMsaa && pipeline1x_ && bindGroup1x_) {
            activePipeline = pipeline1x_;
            activeBindGroup = bindGroup1x_;
        }
        wgpuRenderPassEncoderSetPipeline(pass, activePipeline);
        if (activeBindGroup) {
            wgpuRenderPassEncoderSetBindGroup(pass, 0, activeBindGroup, 0, nullptr);
        }
        wgpuRenderPassEncoderSetVertexBuffer(pass, 0, vertexBuffer_, writeOffset, bufferSize);

        bool curScissorActive = false;
        const bool scaledTargetPass = (targetW != width_ || targetH != height_);
        const float scissorScaleX = (scaledTargetPass && width_ > 0) ? (static_cast<float>(targetW) / static_cast<float>(width_)) : 1.0f;
        const float scissorScaleY = (scaledTargetPass && height_ > 0) ? (static_cast<float>(targetH) / static_cast<float>(height_)) : 1.0f;
        uint32_t curSx = 0, curSy = 0, curSw = targetW, curSh = targetH;
        for (const auto& d : frameDraws_) {
            uint32_t targetSx = d.hasScissor ? d.scissorX : 0;
            uint32_t targetSy = d.hasScissor ? d.scissorY : 0;
            uint32_t targetSw = d.hasScissor ? d.scissorW : targetW;
            uint32_t targetSh = d.hasScissor ? d.scissorH : targetH;
            if (d.hasScissor && scaledTargetPass) {
                targetSx = static_cast<uint32_t>(std::floor(static_cast<float>(targetSx) * scissorScaleX));
                targetSy = static_cast<uint32_t>(std::floor(static_cast<float>(targetSy) * scissorScaleY));
                targetSw = static_cast<uint32_t>(std::ceil(static_cast<float>(targetSw) * scissorScaleX));
                targetSh = static_cast<uint32_t>(std::ceil(static_cast<float>(targetSh) * scissorScaleY));
                if (targetSx >= targetW || targetSy >= targetH) continue;
                targetSw = std::min(targetSw, targetW - targetSx);
                targetSh = std::min(targetSh, targetH - targetSy);
            }
            if (targetSw == 0 || targetSh == 0) {
                continue;
            }
            if (!curScissorActive ||
                curSx != targetSx || curSy != targetSy ||
                curSw != targetSw || curSh != targetSh) {
                wgpuRenderPassEncoderSetScissorRect(pass, targetSx, targetSy, targetSw, targetSh);
                curScissorActive = true;
                curSx = targetSx;
                curSy = targetSy;
                curSw = targetSw;
                curSh = targetSh;
            }
            wgpuRenderPassEncoderDraw(pass, d.vertexCount, 1, d.firstVertex, 0);
        }

        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);

        frameDraws_.clear();
        frameVertices_.clear();
    }

    void renderBatch(const std::vector<Vertex2D>& vertices) override {
        if (vertices.empty() || !device_ || !pipeline_) return;
        if (!customTargetView_ && !surface_) return;

        PendingDraw draw{};
        draw.firstVertex = static_cast<uint32_t>(frameVertices_.size());
        draw.vertexCount = static_cast<uint32_t>(vertices.size());
        draw.hasScissor = (hasScissor_ && scissorW_ > 0 && scissorH_ > 0);
        if (draw.hasScissor) {
            uint32_t sx = std::min(scissorX_, width_ > 0 ? width_ - 1 : 0);
            uint32_t sy = std::min(scissorY_, height_ > 0 ? height_ - 1 : 0);
            uint32_t sw = std::min(scissorW_, width_ - sx);
            uint32_t sh = std::min(scissorH_, height_ - sy);
            if (sw == 0 || sh == 0) {
                return;
            }
            draw.scissorX = sx;
            draw.scissorY = sy;
            draw.scissorW = sw;
            draw.scissorH = sh;
        }
        frameVertices_.insert(frameVertices_.end(), vertices.begin(), vertices.end());
        frameDraws_.push_back(draw);
    }

    void renderRgbaRegion(float x, float y, float w, float h, const uint8_t* rgba, int imgW, int imgH,
                          float u0, float v0, float u1, float v1, float opacity) override {
        WGPUTexture targetTex = bgTexture_ ? bgTexture_ : rgbaTexture_;
        if (!device_ || !targetTex || !rgba || imgW <= 0 || imgH <= 0 || w <= 0.0f || h <= 0.0f) return;

        uint32_t uploadW = static_cast<uint32_t>(std::min(imgW, 2048));
        uint32_t uploadH = static_cast<uint32_t>(std::min(imgH, 2048));

        // Upload to GPU texture only when source bitmap or dimensions change
        if (rgba != lastBgRgba_ || uploadW != lastBgUploadW_ || uploadH != lastBgUploadH_) {
            if (!frameDraws_.empty()) {
                flushPendingDraws();
            }
            if (frameEncoder_) {
                submitFrameEncoder();
            }
            lastBgRgba_ = rgba;
            lastBgUploadW_ = uploadW;
            lastBgUploadH_ = uploadH;

            WGPUTexelCopyTextureInfo dst{};
            dst.texture = targetTex;
            dst.mipLevel = 0;
            dst.origin = WGPUOrigin3D{ 0, 0, 0 };
            dst.aspect = WGPUTextureAspect_All;

            uint32_t unalignedBytesPerRow = uploadW * 4;
            uint32_t alignedBytesPerRow = (unalignedBytesPerRow + 255u) & ~255u;

            WGPUTexelCopyBufferLayout layout{};
            layout.offset = 0;
            layout.bytesPerRow = alignedBytesPerRow;
            layout.rowsPerImage = uploadH;

            WGPUExtent3D writeSize{ uploadW, uploadH, 1 };

            if (alignedBytesPerRow == static_cast<uint32_t>(imgW * 4) && uploadW == static_cast<uint32_t>(imgW)) {
                wgpuQueueWriteTexture(queue_, &dst, rgba, static_cast<size_t>(alignedBytesPerRow) * uploadH, &layout, &writeSize);
            } else {
                size_t totalAlignedSize = static_cast<size_t>(alignedBytesPerRow) * uploadH;
                if (bgAlignedUploadBuf_.size() < totalAlignedSize) {
                    bgAlignedUploadBuf_.resize(totalAlignedSize);
                }
                for (uint32_t row = 0; row < uploadH; ++row) {
                    std::memcpy(
                        bgAlignedUploadBuf_.data() + static_cast<size_t>(row) * alignedBytesPerRow,
                        rgba + static_cast<size_t>(row) * (static_cast<size_t>(imgW) * 4),
                        unalignedBytesPerRow
                    );
                }
                wgpuQueueWriteTexture(queue_, &dst, bgAlignedUploadBuf_.data(), totalAlignedSize, &layout, &writeSize);
            }
            if (bgTexture_ && bgMaterialView_) {
                WGPUCommandEncoderDescriptor mEncDesc{};
                WGPUCommandEncoder mEnc = wgpuDeviceCreateCommandEncoder(device_, &mEncDesc);
                if (mEnc) {
                    encodeBgMaterialBakePass(mEnc, uploadW, uploadH, tableRoughness_, tableRelief_);
                    WGPUCommandBufferDescriptor mCmdDesc{};
                    WGPUCommandBuffer mCmd = wgpuCommandEncoderFinish(mEnc, &mCmdDesc);
                    wgpuCommandEncoderRelease(mEnc);
                    if (mCmd) {
                        wgpuQueueSubmit(queue_, 1, &mCmd);
                        wgpuCommandBufferRelease(mCmd);
                    }
                }
            }
        }

        float maxU = static_cast<float>(uploadW) / 2048.0f;
        float maxV = static_cast<float>(uploadH) / 2048.0f;
        uint8_t aByte = static_cast<uint8_t>(std::clamp(opacity * 255.0f, 0.0f, 255.0f));
        uint32_t col = (static_cast<uint32_t>(aByte) << 24) | 0x00FFFFFF;

        float qU0 = u0 * maxU;
        float qV0 = v0 * maxV;
        float qU1 = u1 * maxU;
        float qV1 = v1 * maxV;
        // Mode bit 16u enables uniform-based 3D scene lighting (radial pool + ambient + scene darkness)
        uint32_t vMode = (bgTexture_ ? VertexMode::BgTexture : 3u) | 16u;

        thread_local std::vector<Vertex2D> quad(6);
        quad[0] = { x,     y,     qU0, qV0, col, vMode, {tableRoughness_, tableRelief_} };
        quad[1] = { x + w, y,     qU1, qV0, col, vMode, {tableRoughness_, tableRelief_} };
        quad[2] = { x + w, y + h, qU1, qV1, col, vMode, {tableRoughness_, tableRelief_} };
        quad[3] = { x,     y,     qU0, qV0, col, vMode, {tableRoughness_, tableRelief_} };
        quad[4] = { x + w, y + h, qU1, qV1, col, vMode, {tableRoughness_, tableRelief_} };
        quad[5] = { x,     y + h, qU0, qV1, col, vMode, {tableRoughness_, tableRelief_} };

        renderBatch(quad);
    }

    void renderRgba(float x, float y, float w, float h, const uint8_t* rgba, int imgW, int imgH, float opacity) override {
        renderRgbaRegion(x, y, w, h, rgba, imgW, imgH, 0.0f, 0.0f, 1.0f, 1.0f, opacity);
    }

    bool supportsGpuBgBake() const noexcept override {
        return device_ != nullptr && queue_ != nullptr && bgTextureView_ != nullptr;
    }

    bool ensureBgMaterialBakeResources() {
        if (bgMatBakePipeline_ && bgMatBakeBindGroup_ && bgMatBakeUniformBuffer_) return true;
        if (!device_ || !bgTextureView_ || !bgMaterialView_ || !fontSampler_) return false;

        if (!bgMatBakeBindGroupLayout_) {
            WGPUBindGroupLayoutEntry bglEntries[3]{};
            bglEntries[0].binding = 0;
            bglEntries[0].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
            bglEntries[0].buffer.type = WGPUBufferBindingType_Uniform;
            bglEntries[0].buffer.minBindingSize = 32;
            bglEntries[1].binding = 1;
            bglEntries[1].visibility = WGPUShaderStage_Fragment;
            bglEntries[1].texture.sampleType = WGPUTextureSampleType_Float;
            bglEntries[1].texture.viewDimension = WGPUTextureViewDimension_2D;
            bglEntries[2].binding = 2;
            bglEntries[2].visibility = WGPUShaderStage_Fragment;
            bglEntries[2].sampler.type = WGPUSamplerBindingType_Filtering;
            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 3;
            bglDesc.entries = bglEntries;
            bgMatBakeBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!bgMatBakeBindGroupLayout_) return false;
        }
        if (!bgMatBakePipelineLayout_) {
            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &bgMatBakeBindGroupLayout_;
            bgMatBakePipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!bgMatBakePipelineLayout_) return false;
        }
        if (!bgMatBakeUniformBuffer_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 32;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            bgMatBakeUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!bgMatBakeUniformBuffer_) return false;
        }
        if (!bgMatBakeBindGroup_) {
            WGPUBindGroupEntry bgEntries[3]{};
            bgEntries[0].binding = 0;
            bgEntries[0].buffer = bgMatBakeUniformBuffer_;
            bgEntries[0].offset = 0;
            bgEntries[0].size = 32;
            bgEntries[1].binding = 1;
            bgEntries[1].textureView = bgTextureView_;
            bgEntries[2].binding = 2;
            bgEntries[2].sampler = fontSampler_;
            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = bgMatBakeBindGroupLayout_;
            bgDesc.entryCount = 3;
            bgDesc.entries = bgEntries;
            bgMatBakeBindGroup_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            if (!bgMatBakeBindGroup_) return false;
        }
        if (!bgMatBakePipeline_) {
            static const char* kBgMatBakeWgsl = R"(
struct BgMatUniforms {
    texelX: f32,
    texelY: f32,
    maxU: f32,
    maxV: f32,
    roughness: f32,
    relief: f32,
    pad0: f32,
    pad1: f32,
};
@group(0) @binding(0) var<uniform> u: BgMatUniforms;
@group(0) @binding(1) var bgAlbedo: texture_2d<f32>;
@group(0) @binding(2) var bgSamp: sampler;

struct VsOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u);
    let y = f32(vid & 2u);
    out.pos = vec4<f32>(x * 2.0 - 1.0, 1.0 - y * 2.0, 0.0, 1.0);
    out.uv = vec2<f32>(x * u.maxU, y * u.maxV);
    return out;
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let lumaW = vec3<f32>(0.299, 0.587, 0.114);
    let uvMax = vec2<f32>(max(0.0, u.maxU - u.texelX), max(0.0, u.maxV - u.texelY));
    let dx = vec2<f32>(u.texelX, 0.0);
    let dy = vec2<f32>(0.0, u.texelY);

    // 3x3 Sobel neighborhood (smooths out 1-pixel contrast dipoles that cause apparent texture shift)
    let hC  = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv,           vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hTL = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv - dx - dy, vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hT  = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv      - dy, vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hTR = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv + dx - dy, vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hL  = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv - dx,      vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hR  = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv + dx,      vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hBL = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv - dx + dy, vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hB  = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv      + dy, vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);
    let hBR = dot(textureSampleLevel(bgAlbedo, bgSamp, clamp(in.uv + dx + dy, vec2<f32>(0.0), uvMax), 0.0).rgb, lumaW);

    let dX = ((hTR + 2.0 * hR + hBR) - (hTL + 2.0 * hL + hBL)) * 0.25;
    let dY = ((hBL + 2.0 * hB + hBR) - (hTL + 2.0 * hT + hTR)) * 0.25;
    let avgN = (hTL + hT + hTR + hL + hR + hBL + hB + hBR) * 0.125;

    // Soft-knee tilt compression (caps max normal tilt to ~24 deg so sharp 1px edges don't flip side-to-side)
    let rawSlope = vec2<f32>(-dX, -dY) * u.relief;
    let slopeLen = length(rawSlope);
    let compressedLen = 0.42 * (slopeLen / (slopeLen + 0.55));
    let nXY = select(vec2<f32>(0.0, 0.0), rawSlope * (compressedLen / slopeLen), slopeLen > 1e-5);
    let n = normalize(vec3<f32>(nXY, sqrt(max(0.01, 1.0 - dot(nXY, nXY)))));

    let gradMag = length(vec2<f32>(dX, dY));
    let crevice = clamp((avgN - hC) * 3.0, -0.5, 1.0);
    let baseRough = clamp(u.roughness, 0.04, 1.0);
    let roughPolished = clamp(baseRough - (hC * 0.05 + gradMag * 0.08), 0.04, 1.0);
    let roughTextured = clamp(baseRough + max(0.0, crevice) * 0.08, 0.04, 1.0);
    let roughOut = mix(roughPolished, roughTextured, smoothstep(0.18, 0.40, baseRough));
    let heightRel = clamp(0.5 + (hC - avgN) * 2.5, 0.0, 1.0);

    return vec4<f32>(n.x * 0.5 + 0.5, n.y * 0.5 + 0.5, roughOut, heightRel);
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kBgMatBakeWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUColorTargetState colorTarget{};
            colorTarget.format = WGPUTextureFormat_RGBA8Unorm;
            colorTarget.blend = nullptr;
            colorTarget.writeMask = WGPUColorWriteMask_All;

            WGPUFragmentState fragState{};
            fragState.module = sm;
            fragState.entryPoint = makeWgpuStringView("fs_main");
            fragState.targetCount = 1;
            fragState.targets = &colorTarget;

            WGPURenderPipelineDescriptor pipeDesc{};
            pipeDesc.layout = bgMatBakePipelineLayout_;
            pipeDesc.vertex.module = sm;
            pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
            pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
            pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
            pipeDesc.primitive.cullMode = WGPUCullMode_None;
            pipeDesc.multisample.count = 1;
            pipeDesc.multisample.mask = 0xFFFFFFFF;
            pipeDesc.fragment = &fragState;

            bgMatBakePipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
            wgpuShaderModuleRelease(sm);
            if (!bgMatBakePipeline_) return false;
        }
        return true;
    }

    void encodeBgMaterialBakePass(WGPUCommandEncoder enc, uint32_t bw, uint32_t bh, float roughness, float relief) {
        if (!enc || !queue_ || !bgMaterialView_ || !ensureBgMaterialBakeResources()) return;
        struct BgMatUniforms {
            float texelX, texelY, maxU, maxV;
            float roughness, relief, pad0, pad1;
        } matUbo{
            1.0f / 2048.0f,
            1.0f / 2048.0f,
            static_cast<float>(bw) / 2048.0f,
            static_cast<float>(bh) / 2048.0f,
            std::clamp(roughness, 0.04f, 1.0f),
            std::max(0.0f, relief),
            0.0f, 0.0f
        };
        wgpuQueueWriteBuffer(queue_, bgMatBakeUniformBuffer_, 0, &matUbo, sizeof(matUbo));

        WGPURenderPassColorAttachment matAtt{};
        matAtt.view = bgMaterialView_;
        matAtt.resolveTarget = nullptr;
        matAtt.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        matAtt.loadOp = WGPULoadOp_Load;
        matAtt.storeOp = WGPUStoreOp_Store;

        WGPURenderPassDescriptor matRpDesc{};
        matRpDesc.colorAttachmentCount = 1;
        matRpDesc.colorAttachments = &matAtt;

        WGPURenderPassEncoder matPass = wgpuCommandEncoderBeginRenderPass(enc, &matRpDesc);
        if (matPass) {
            wgpuRenderPassEncoderSetPipeline(matPass, bgMatBakePipeline_);
            wgpuRenderPassEncoderSetBindGroup(matPass, 0, bgMatBakeBindGroup_, 0, nullptr);
            wgpuRenderPassEncoderSetViewport(matPass, 0.0f, 0.0f, static_cast<float>(bw), static_cast<float>(bh), 0.0f, 1.0f);
            wgpuRenderPassEncoderSetScissorRect(matPass, 0, 0, bw, bh);
            wgpuRenderPassEncoderDraw(matPass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(matPass);
            wgpuRenderPassEncoderRelease(matPass);
        }
    }

    bool bakeBgShader(const std::string& wgslSource, uint32_t bakeW, uint32_t bakeH,
                      float u0, float u1, float u2, float u3,
                      float baseR, float baseG, float baseB, float seed,
                      float roughness = 0.85f, float reliefStrength = 1.6f) override {
        if (!device_ || !queue_ || !bgTextureView_ || wgslSource.empty()) return false;
        const uint32_t bw = std::clamp(bakeW, 1u, 2048u);
        const uint32_t bh = std::clamp(bakeH, 1u, 2048u);

        // Focused WebGPU compute marble bakers (Bianco Carrara, Nero Marquina, Verde Alpi; other stones use native WGSL fragment shader)
        if (wgslSource.rfind("// @compute_marble", 0) == 0 && bgMaterialView_) {
            if (isBiancoCarrara(u0, u1, u2, u3) && bakeCarraraCompute(bw, bh, seed, roughness, reliefStrength)) {
                lastBgRgba_ = nullptr;
                return true;
            }
            if (isNeroMarquina(u0, u1, u2, u3) && bakeNeroMarquinaCompute(bw, bh, seed, roughness, reliefStrength)) {
                lastBgRgba_ = nullptr;
                return true;
            }
            if (isVerdeAlpi(u0, u1, u2, u3) && bakeVerdeAlpiCompute(bw, bh, seed, roughness, reliefStrength)) {
                lastBgRgba_ = nullptr;
                return true;
            }
            // Fall through to native WGSL fragment shader if compute pipeline creation fails
        }

        if (!bgBakeBindGroupLayout_) {
            WGPUBindGroupLayoutEntry bglEntry{};
            bglEntry.binding = 0;
            bglEntry.visibility = WGPUShaderStage_Fragment;
            bglEntry.buffer.type = WGPUBufferBindingType_Uniform;
            bglEntry.buffer.minBindingSize = 64;
            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 1;
            bglDesc.entries = &bglEntry;
            bgBakeBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!bgBakeBindGroupLayout_) return false;
        }
        if (!bgBakePipelineLayout_) {
            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &bgBakeBindGroupLayout_;
            bgBakePipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!bgBakePipelineLayout_) return false;
        }
        if (!bgBakeUniformBuffer_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 64;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            bgBakeUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!bgBakeUniformBuffer_) return false;
        }
        if (!bgBakeBindGroup_) {
            WGPUBindGroupEntry bgEntry{};
            bgEntry.binding = 0;
            bgEntry.buffer = bgBakeUniformBuffer_;
            bgEntry.offset = 0;
            bgEntry.size = 64;
            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = bgBakeBindGroupLayout_;
            bgDesc.entryCount = 1;
            bgDesc.entries = &bgEntry;
            bgBakeBindGroup_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            if (!bgBakeBindGroup_) return false;
        }

        if (!bgBakePipeline_ || cachedBgBakeWgsl_ != wgslSource) {
            if (bgBakePipeline_) {
                wgpuRenderPipelineRelease(bgBakePipeline_);
                bgBakePipeline_ = nullptr;
            }
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(wgslSource.c_str());
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUColorTargetState colorTarget{};
            colorTarget.format = WGPUTextureFormat_RGBA8Unorm;
            colorTarget.blend = nullptr;
            colorTarget.writeMask = WGPUColorWriteMask_All;

            WGPUFragmentState fragState{};
            fragState.module = sm;
            fragState.entryPoint = makeWgpuStringView("fs_main");
            fragState.targetCount = 1;
            fragState.targets = &colorTarget;

            WGPURenderPipelineDescriptor pipeDesc{};
            pipeDesc.layout = bgBakePipelineLayout_;
            pipeDesc.vertex.module = sm;
            pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
            pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
            pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
            pipeDesc.primitive.cullMode = WGPUCullMode_None;
            pipeDesc.multisample.count = 1;
            pipeDesc.multisample.mask = 0xFFFFFFFF;
            pipeDesc.fragment = &fragState;

            bgBakePipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
            wgpuShaderModuleRelease(sm);
            if (!bgBakePipeline_) {
                cachedBgBakeWgsl_.clear();
                return false;
            }
            cachedBgBakeWgsl_ = wgslSource;
        }

        struct BgBakeUniforms {
            float u0, u1, u2, u3;
            float baseR, baseG, baseB, seed;
            float width, height, texelX, texelY;
            float time, pad0, pad1, pad2;
        } ubo{
            u0, u1, u2, u3,
            baseR, baseG, baseB, seed,
            static_cast<float>(bw), static_cast<float>(bh),
            1.0f / static_cast<float>(bw), 1.0f / static_cast<float>(bh),
            shaderTime_, 0.0f, 0.0f, 0.0f
        };
        wgpuQueueWriteBuffer(queue_, bgBakeUniformBuffer_, 0, &ubo, sizeof(ubo));

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) return false;

        WGPURenderPassColorAttachment att{};
        att.view = bgTextureView_;
        att.resolveTarget = nullptr;
        att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        att.loadOp = WGPULoadOp_Load;
        att.storeOp = WGPUStoreOp_Store;

        WGPURenderPassDescriptor rpDesc{};
        rpDesc.colorAttachmentCount = 1;
        rpDesc.colorAttachments = &att;

        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rpDesc);
        if (pass) {
            wgpuRenderPassEncoderSetPipeline(pass, bgBakePipeline_);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, bgBakeBindGroup_, 0, nullptr);
            wgpuRenderPassEncoderSetViewport(pass, 0.0f, 0.0f, static_cast<float>(bw), static_cast<float>(bh), 0.0f, 1.0f);
            wgpuRenderPassEncoderSetScissorRect(pass, 0, 0, bw, bh);
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(pass);
            wgpuRenderPassEncoderRelease(pass);
        }

        // Bake companion normal + roughness + micro-height map in the same command buffer (1x per theme/resize)
        encodeBgMaterialBakePass(enc, bw, bh, roughness, reliefStrength);

        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        if (cmd) {
            wgpuQueueSubmit(queue_, 1, &cmd);
            wgpuCommandBufferRelease(cmd);
        }
        lastBgRgba_ = nullptr;
        return true;
    }

    bool ensureCardBaseAtlas() {
        if (cardBaseAtlasTexture_ && cardBaseAtlasTextureView_) return true;
        if (!device_) return false;
        WGPUTextureDescriptor desc{};
        desc.dimension = WGPUTextureDimension_2D;
        desc.size = WGPUExtent3D{ 4096, 4096, 1 };
        desc.format = WGPUTextureFormat_RGBA8Unorm;
        desc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopySrc | WGPUTextureUsage_CopyDst | WGPUTextureUsage_RenderAttachment;
        desc.mipLevelCount = 1;
        desc.sampleCount = 1;
        cardBaseAtlasTexture_ = wgpuDeviceCreateTexture(device_, &desc);
        if (!cardBaseAtlasTexture_) return false;

        WGPUTextureViewDescriptor tvDesc{};
        tvDesc.format = WGPUTextureFormat_RGBA8Unorm;
        tvDesc.dimension = WGPUTextureViewDimension_2D;
        tvDesc.baseMipLevel = 0;
        tvDesc.mipLevelCount = 1;
        tvDesc.baseArrayLayer = 0;
        tvDesc.arrayLayerCount = 1;
        tvDesc.aspect = WGPUTextureAspect_All;
        cardBaseAtlasTextureView_ = wgpuTextureCreateView(cardBaseAtlasTexture_, &tvDesc);
        return cardBaseAtlasTextureView_ != nullptr;
    }

    bool supportsGpuCardBake() const noexcept override {
        return device_ != nullptr && queue_ != nullptr && rgbaTextureView_ != nullptr;
    }

    void updateCardBaseAtlas(int x, int y, int w, int h, const uint8_t* data, int atlasW, int atlasH) override {
        if (!device_ || !queue_ || !data || w <= 0 || h <= 0 || atlasW <= 0 || atlasH <= 0) return;
        if (x < 0 || y < 0 || x + w > 4096 || y + h > 4096 || w > atlasW || h > atlasH) return;
        if (!ensureCardBaseAtlas()) return;

        WGPUTexelCopyTextureInfo dst{};
        dst.texture = cardBaseAtlasTexture_;
        dst.mipLevel = 0;
        dst.origin = WGPUOrigin3D{ static_cast<uint32_t>(x), static_cast<uint32_t>(y), 0 };
        dst.aspect = WGPUTextureAspect_All;

        const uint32_t srcStride = static_cast<uint32_t>(atlasW) * 4u;
        const uint32_t copyRowBytes = static_cast<uint32_t>(w) * 4u;
        const uint32_t alignedBytesPerRow = (copyRowBytes + 255u) & ~255u;

        WGPUTexelCopyBufferLayout layout{};
        layout.offset = 0;
        layout.bytesPerRow = (h > 1) ? alignedBytesPerRow : copyRowBytes;
        layout.rowsPerImage = static_cast<uint32_t>(h);

        WGPUExtent3D writeSize{ static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };

        if (h == 1 || (srcStride == alignedBytesPerRow && w == atlasW)) {
            const size_t totalDataSize = static_cast<size_t>(layout.bytesPerRow) * static_cast<size_t>(h);
            wgpuQueueWriteTexture(queue_, &dst, data, totalDataSize, &layout, &writeSize);
        } else {
            const size_t totalAlignedSize = static_cast<size_t>(alignedBytesPerRow) * static_cast<size_t>(h);
            if (bgAlignedUploadBuf_.size() < totalAlignedSize) {
                bgAlignedUploadBuf_.resize(totalAlignedSize);
            }
            for (int row = 0; row < h; ++row) {
                std::memcpy(
                    bgAlignedUploadBuf_.data() + static_cast<size_t>(row) * alignedBytesPerRow,
                    data + static_cast<size_t>(row) * srcStride,
                    copyRowBytes
                );
            }
            wgpuQueueWriteTexture(queue_, &dst, bgAlignedUploadBuf_.data(), totalAlignedSize, &layout, &writeSize);
        }
    }

    bool compositeRgbaOntoCardBaseAtlas(int dstX, int dstY, int dstW, int dstH,
                                        const uint8_t* rgbaData,
                                        int blendMode,
                                        bool preserveFramedBorder) override {
        if (!device_ || !queue_ || !rgbaData || dstW <= 0 || dstH <= 0) return false;
        if (dstX < 0 || dstY < 0 || dstX + dstW > 4096 || dstY + dstH > 4096) return false;
        if (!ensureCardBaseAtlas()) return false;

        if (!cardOverlayBindGroupLayout_) {
            WGPUBindGroupLayoutEntry entries[3]{};
            entries[0].binding = 0;
            entries[0].visibility = WGPUShaderStage_Fragment;
            entries[0].texture.sampleType = WGPUTextureSampleType_Float;
            entries[0].texture.viewDimension = WGPUTextureViewDimension_2D;
            entries[0].texture.multisampled = false;

            entries[1].binding = 1;
            entries[1].visibility = WGPUShaderStage_Fragment;
            entries[1].texture.sampleType = WGPUTextureSampleType_Float;
            entries[1].texture.viewDimension = WGPUTextureViewDimension_2D;
            entries[1].texture.multisampled = false;

            entries[2].binding = 2;
            entries[2].visibility = WGPUShaderStage_Fragment;
            entries[2].buffer.type = WGPUBufferBindingType_Uniform;
            entries[2].buffer.minBindingSize = 16;

            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 3;
            bglDesc.entries = entries;
            cardOverlayBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!cardOverlayBindGroupLayout_) return false;
        }
        if (!cardOverlayPipelineLayout_) {
            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &cardOverlayBindGroupLayout_;
            cardOverlayPipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!cardOverlayPipelineLayout_) return false;
        }
        if (!cardOverlayUniformBuffer_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 16;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            cardOverlayUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!cardOverlayUniformBuffer_) return false;
        }
        if (!cardOverlayPipeline_) {
            static constexpr const char* kOverlayWgsl = R"(
struct OverlayParams {
    blendMode: f32,
    preserveFrame: f32,
    width: f32,
    height: f32,
};
@group(0) @binding(0) var overlayTex: texture_2d<f32>;
@group(0) @binding(1) var bgTex: texture_2d<f32>;
@group(0) @binding(2) var<uniform> params: OverlayParams;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var p = array<vec2<f32>, 3>(vec2<f32>(-1.0, -1.0), vec2<f32>(3.0, -1.0), vec2<f32>(-1.0, 3.0));
    var out: VsOut;
    out.pos = vec4<f32>(p[vid], 0.0, 1.0);
    out.uv = vec2<f32>(p[vid].x * 0.5 + 0.5, 0.5 - p[vid].y * 0.5);
    return out;
}
fn blendChannel(b: f32, s: f32, mode: i32) -> f32 {
    if (mode == 1) { // Overlay
        return select(1.0 - 2.0 * (1.0 - b) * (1.0 - s), 2.0 * b * s, b < 0.5);
    } else if (mode == 2) { // Soft Light (W3C)
        let d = select(sqrt(max(b, 0.0)), ((16.0 * b - 12.0) * b + 4.0) * b, b <= 0.25);
        return select(b + (2.0 * s - 1.0) * (d - b), b - (1.0 - 2.0 * s) * b * (1.0 - b), s <= 0.5);
    } else if (mode == 3) { // Screen
        return 1.0 - (1.0 - b) * (1.0 - s);
    } else if (mode == 4) { // Multiply
        return b * s;
    } else if (mode == 5) { // Hard Light
        return select(1.0 - 2.0 * (1.0 - b) * (1.0 - s), 2.0 * b * s, s < 0.5);
    } else if (mode == 6) { // Color Dodge
        if (b <= 0.0) { return 0.0; }
        if (s >= 0.999) { return 1.0; }
        return min(1.0, b / max(1.0 - s, 0.001));
    } else if (mode == 7) { // Linear Burn
        return clamp(b + s - 1.0, 0.0, 1.0);
    }
    return s;
}
@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let dims = textureDimensions(overlayTex);
    let ix = clamp(i32(in.uv.x * f32(dims.x)), 0, i32(dims.x) - 1);
    let iy = clamp(i32(in.uv.y * f32(dims.y)), 0, i32(dims.y) - 1);
    let coord = vec2<i32>(ix, iy);
    let src = textureLoad(overlayTex, coord, 0);
    let dst = textureLoad(bgTex, coord, 0);
    let mode = i32(params.blendMode + 0.5);
    if (mode == 0 || src.a <= 0.001) {
        return vec4<f32>(mix(dst.rgb, src.rgb, src.a), 1.0);
    }
    // Keep outer ivory card-stock border opaque/normal when Framed fill is active
    var blendMask = 1.0;
    if (params.preserveFrame > 0.5) {
        let fw = params.width;
        let fh = params.height;
        let fx = f32(ix) + 0.5;
        let fy = f32(iy) + 0.5;
        let pad = fw * 0.068;
        let panelR = fw * 0.034;
        let q = abs(vec2<f32>(fx - fw * 0.5, fy - fh * 0.5)) - vec2<f32>(fw * 0.5 - pad - panelR, fh * 0.5 - pad - panelR);
        let dPanel = length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0) - panelR;
        blendMask = 1.0 - clamp((dPanel + 0.85) / 1.70, 0.0, 1.0);
    }
    let blended = vec3<f32>(
        blendChannel(dst.r, src.r, mode),
        blendChannel(dst.g, src.g, mode),
        blendChannel(dst.b, src.b, mode)
    );
    let effSrc = mix(src.rgb, clamp(blended, vec3<f32>(0.0), vec3<f32>(1.0)), blendMask);
    return vec4<f32>(mix(dst.rgb, effSrc, src.a), 1.0);
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kOverlayWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUColorTargetState colorTarget{};
            colorTarget.format = WGPUTextureFormat_RGBA8Unorm;
            colorTarget.blend = nullptr;
            colorTarget.writeMask = WGPUColorWriteMask_All;

            WGPUFragmentState fragState{};
            fragState.module = sm;
            fragState.entryPoint = makeWgpuStringView("fs_main");
            fragState.targetCount = 1;
            fragState.targets = &colorTarget;

            WGPURenderPipelineDescriptor pipeDesc{};
            pipeDesc.layout = cardOverlayPipelineLayout_;
            pipeDesc.vertex.module = sm;
            pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
            pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
            pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
            pipeDesc.primitive.cullMode = WGPUCullMode_None;
            pipeDesc.multisample.count = 1;
            pipeDesc.multisample.mask = 0xFFFFFFFF;
            pipeDesc.fragment = &fragState;

            cardOverlayPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
            wgpuShaderModuleRelease(sm);
            if (!cardOverlayPipeline_) return false;
        }

        const uint32_t uw = static_cast<uint32_t>(dstW);
        const uint32_t uh = static_cast<uint32_t>(dstH);
        if (!cardOverlayTexture_ || !cardBgSnapTexture_ || cardOverlayW_ != uw || cardOverlayH_ != uh) {
            if (cardOverlayBindGroup_) { wgpuBindGroupRelease(cardOverlayBindGroup_); cardOverlayBindGroup_ = nullptr; }
            if (cardOverlayTextureView_) { wgpuTextureViewRelease(cardOverlayTextureView_); cardOverlayTextureView_ = nullptr; }
            if (cardOverlayTexture_) { wgpuTextureDestroy(cardOverlayTexture_); wgpuTextureRelease(cardOverlayTexture_); cardOverlayTexture_ = nullptr; }
            if (cardBgSnapTextureView_) { wgpuTextureViewRelease(cardBgSnapTextureView_); cardBgSnapTextureView_ = nullptr; }
            if (cardBgSnapTexture_) { wgpuTextureDestroy(cardBgSnapTexture_); wgpuTextureRelease(cardBgSnapTexture_); cardBgSnapTexture_ = nullptr; }

            WGPUTextureDescriptor td{};
            td.dimension = WGPUTextureDimension_2D;
            td.size = WGPUExtent3D{ uw, uh, 1 };
            td.mipLevelCount = 1;
            td.sampleCount = 1;
            td.format = WGPUTextureFormat_RGBA8Unorm;
            td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
            cardOverlayTexture_ = wgpuDeviceCreateTexture(device_, &td);
            cardBgSnapTexture_ = wgpuDeviceCreateTexture(device_, &td);
            if (!cardOverlayTexture_ || !cardBgSnapTexture_) return false;

            WGPUTextureViewDescriptor tvd{};
            tvd.format = WGPUTextureFormat_RGBA8Unorm;
            tvd.dimension = WGPUTextureViewDimension_2D;
            tvd.mipLevelCount = 1;
            tvd.arrayLayerCount = 1;
            tvd.aspect = WGPUTextureAspect_All;
            cardOverlayTextureView_ = wgpuTextureCreateView(cardOverlayTexture_, &tvd);
            cardBgSnapTextureView_ = wgpuTextureCreateView(cardBgSnapTexture_, &tvd);
            if (!cardOverlayTextureView_ || !cardBgSnapTextureView_) return false;

            WGPUBindGroupEntry bgEntries[3]{};
            bgEntries[0].binding = 0;
            bgEntries[0].textureView = cardOverlayTextureView_;
            bgEntries[1].binding = 1;
            bgEntries[1].textureView = cardBgSnapTextureView_;
            bgEntries[2].binding = 2;
            bgEntries[2].buffer = cardOverlayUniformBuffer_;
            bgEntries[2].offset = 0;
            bgEntries[2].size = 16;
            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = cardOverlayBindGroupLayout_;
            bgDesc.entryCount = 3;
            bgDesc.entries = bgEntries;
            cardOverlayBindGroup_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            if (!cardOverlayBindGroup_) return false;

            cardOverlayW_ = uw;
            cardOverlayH_ = uh;
        }

        const float overlayUbo[4] = {
            static_cast<float>(blendMode),
            preserveFramedBorder ? 1.0f : 0.0f,
            static_cast<float>(dstW),
            static_cast<float>(dstH)
        };
        wgpuQueueWriteBuffer(queue_, cardOverlayUniformBuffer_, 0, overlayUbo, sizeof(overlayUbo));

        const uint32_t copyRowBytes = uw * 4u;
        const uint32_t alignedBytesPerRow = (copyRowBytes + 255u) & ~255u;
        WGPUTexelCopyTextureInfo dstTex{};
        dstTex.texture = cardOverlayTexture_;
        dstTex.mipLevel = 0;
        dstTex.origin = WGPUOrigin3D{ 0, 0, 0 };
        dstTex.aspect = WGPUTextureAspect_All;
        WGPUTexelCopyBufferLayout layout{};
        layout.offset = 0;
        layout.bytesPerRow = (uh > 1u) ? alignedBytesPerRow : copyRowBytes;
        layout.rowsPerImage = uh;
        WGPUExtent3D writeSize{ uw, uh, 1 };

        if (uh == 1u || copyRowBytes == alignedBytesPerRow) {
            wgpuQueueWriteTexture(queue_, &dstTex, rgbaData, static_cast<size_t>(layout.bytesPerRow) * uh, &layout, &writeSize);
        } else {
            const size_t totalAlignedSize = static_cast<size_t>(alignedBytesPerRow) * uh;
            if (bgAlignedUploadBuf_.size() < totalAlignedSize) {
                bgAlignedUploadBuf_.resize(totalAlignedSize);
            }
            for (uint32_t row = 0; row < uh; ++row) {
                std::memcpy(
                    bgAlignedUploadBuf_.data() + static_cast<size_t>(row) * alignedBytesPerRow,
                    rgbaData + static_cast<size_t>(row) * copyRowBytes,
                    copyRowBytes
                );
            }
            wgpuQueueWriteTexture(queue_, &dstTex, bgAlignedUploadBuf_.data(), totalAlignedSize, &layout, &writeSize);
        }

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) return false;

        // Snapshot freshly baked background slot before compositing overlay with programmable blend mode
        WGPUTexelCopyTextureInfo snapSrc{};
        snapSrc.texture = cardBaseAtlasTexture_;
        snapSrc.mipLevel = 0;
        snapSrc.origin = WGPUOrigin3D{ static_cast<uint32_t>(dstX), static_cast<uint32_t>(dstY), 0 };
        snapSrc.aspect = WGPUTextureAspect_All;
        WGPUTexelCopyTextureInfo snapDst{};
        snapDst.texture = cardBgSnapTexture_;
        snapDst.mipLevel = 0;
        snapDst.origin = WGPUOrigin3D{ 0, 0, 0 };
        snapDst.aspect = WGPUTextureAspect_All;
        WGPUExtent3D snapSize{ uw, uh, 1 };
        wgpuCommandEncoderCopyTextureToTexture(enc, &snapSrc, &snapDst, &snapSize);

        WGPURenderPassColorAttachment att{};
        att.view = cardBaseAtlasTextureView_;
        att.resolveTarget = nullptr;
        att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        att.loadOp = WGPULoadOp_Load;
        att.storeOp = WGPUStoreOp_Store;

        WGPURenderPassDescriptor rpDesc{};
        rpDesc.colorAttachmentCount = 1;
        rpDesc.colorAttachments = &att;

        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rpDesc);
        if (pass) {
            wgpuRenderPassEncoderSetPipeline(pass, cardOverlayPipeline_);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, cardOverlayBindGroup_, 0, nullptr);
            wgpuRenderPassEncoderSetViewport(pass, static_cast<float>(dstX), static_cast<float>(dstY),
                                             static_cast<float>(dstW), static_cast<float>(dstH), 0.0f, 1.0f);
            wgpuRenderPassEncoderSetScissorRect(pass, static_cast<uint32_t>(dstX), static_cast<uint32_t>(dstY), uw, uh);
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(pass);
            wgpuRenderPassEncoderRelease(pass);
        }
        WGPUCommandBufferDescriptor cbDesc{};
        WGPUCommandBuffer cb = wgpuCommandEncoderFinish(enc, &cbDesc);
        wgpuCommandEncoderRelease(enc);
        if (!cb) return false;
        wgpuQueueSubmit(queue_, 1, &cb);
        wgpuCommandBufferRelease(cb);
        return true;
    }

    bool bakeRgbaAtlasShader(const std::string& wgslSource,
                             int dstX, int dstY, int dstW, int dstH,
                             float u0, float u1, float u2, float u3,
                             float baseR, float baseG, float baseB,
                             float seed, bool intoBaseAtlas,
                             float timeOverride) override {
        if (!device_ || !queue_ || !rgbaTextureMip0View_ || wgslSource.empty()) return false;
        if (dstX < 0 || dstY < 0 || dstW <= 0 || dstH <= 0 || dstX + dstW > 4096 || dstY + dstH > 4096) return false;
        WGPUTextureView targetView = rgbaTextureMip0View_;
        if (intoBaseAtlas) {
            if (!ensureCardBaseAtlas()) return false;
            targetView = cardBaseAtlasTextureView_;
        }

        if (!bgBakeBindGroupLayout_) {
            WGPUBindGroupLayoutEntry bglEntry{};
            bglEntry.binding = 0;
            bglEntry.visibility = WGPUShaderStage_Fragment;
            bglEntry.buffer.type = WGPUBufferBindingType_Uniform;
            bglEntry.buffer.minBindingSize = 64;
            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 1;
            bglDesc.entries = &bglEntry;
            bgBakeBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!bgBakeBindGroupLayout_) return false;
        }
        if (!bgBakePipelineLayout_) {
            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &bgBakeBindGroupLayout_;
            bgBakePipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!bgBakePipelineLayout_) return false;
        }
        if (!bgBakeUniformBuffer_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 64;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            bgBakeUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!bgBakeUniformBuffer_) return false;
        }
        if (!bgBakeBindGroup_) {
            WGPUBindGroupEntry bgEntry{};
            bgEntry.binding = 0;
            bgEntry.buffer = bgBakeUniformBuffer_;
            bgEntry.offset = 0;
            bgEntry.size = 64;
            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = bgBakeBindGroupLayout_;
            bgDesc.entryCount = 1;
            bgDesc.entries = &bgEntry;
            bgBakeBindGroup_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            if (!bgBakeBindGroup_) return false;
        }

        WGPURenderPipeline pipe = nullptr;
        auto it = cardBakePipelines_.find(wgslSource);
        if (it != cardBakePipelines_.end()) {
            pipe = it->second;
        } else {
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(wgslSource.c_str());
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUColorTargetState colorTarget{};
            colorTarget.format = WGPUTextureFormat_RGBA8Unorm;
            colorTarget.blend = nullptr;
            colorTarget.writeMask = WGPUColorWriteMask_All;

            WGPUFragmentState fragState{};
            fragState.module = sm;
            fragState.entryPoint = makeWgpuStringView("fs_main");
            fragState.targetCount = 1;
            fragState.targets = &colorTarget;

            WGPURenderPipelineDescriptor pipeDesc{};
            pipeDesc.layout = bgBakePipelineLayout_;
            pipeDesc.vertex.module = sm;
            pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
            pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
            pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
            pipeDesc.primitive.cullMode = WGPUCullMode_None;
            pipeDesc.multisample.count = 1;
            pipeDesc.multisample.mask = 0xFFFFFFFF;
            pipeDesc.fragment = &fragState;

            pipe = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
            wgpuShaderModuleRelease(sm);
            if (!pipe) return false;
            if (cardBakePipelines_.size() >= 32) {
                for (auto& kv : cardBakePipelines_) {
                    if (kv.second) wgpuRenderPipelineRelease(kv.second);
                }
                cardBakePipelines_.clear();
            }
            cardBakePipelines_[wgslSource] = pipe;
        }

        struct BgBakeUniforms {
            float u0, u1, u2, u3;
            float baseR, baseG, baseB, seed;
            float width, height, texelX, texelY;
            float time, pad0, pad1, pad2;
        } ubo{
            u0, u1, u2, u3,
            baseR, baseG, baseB, seed,
            static_cast<float>(dstW), static_cast<float>(dstH),
            1.0f / static_cast<float>(dstW), 1.0f / static_cast<float>(dstH),
            (timeOverride >= 0.0f) ? timeOverride : shaderTime_, 0.0f, 0.0f, 0.0f
        };
        wgpuQueueWriteBuffer(queue_, bgBakeUniformBuffer_, 0, &ubo, sizeof(ubo));

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) return false;

        WGPURenderPassColorAttachment att{};
        att.view = targetView;
        att.resolveTarget = nullptr;
        att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        att.loadOp = WGPULoadOp_Load;
        att.storeOp = WGPUStoreOp_Store;

        WGPURenderPassDescriptor rpDesc{};
        rpDesc.colorAttachmentCount = 1;
        rpDesc.colorAttachments = &att;

        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rpDesc);
        if (pass) {
            wgpuRenderPassEncoderSetPipeline(pass, pipe);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, bgBakeBindGroup_, 0, nullptr);
            wgpuRenderPassEncoderSetViewport(pass, static_cast<float>(dstX), static_cast<float>(dstY),
                                             static_cast<float>(dstW), static_cast<float>(dstH), 0.0f, 1.0f);
            wgpuRenderPassEncoderSetScissorRect(pass, static_cast<uint32_t>(dstX), static_cast<uint32_t>(dstY),
                                                static_cast<uint32_t>(dstW), static_cast<uint32_t>(dstH));
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(pass);
            wgpuRenderPassEncoderRelease(pass);
        }

        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        if (cmd) {
            wgpuQueueSubmit(queue_, 1, &cmd);
            wgpuCommandBufferRelease(cmd);
        }
        if (!intoBaseAtlas) {
            rgbaAtlasMipsDirty_ = true;
        }
        return true;
    }

    bool ensureCardStyleScratchAtlas() {
        if (cardStyleScratchTexture_ && cardStyleScratchTextureView_) return true;
        if (!device_) return false;
        WGPUTextureDescriptor desc{};
        desc.dimension = WGPUTextureDimension_2D;
        desc.size = WGPUExtent3D{ 4096, 4096, 1 };
        desc.format = WGPUTextureFormat_RGBA8Unorm;
        desc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopyDst;
        desc.mipLevelCount = 1;
        desc.sampleCount = 1;
        cardStyleScratchTexture_ = wgpuDeviceCreateTexture(device_, &desc);
        if (!cardStyleScratchTexture_) return false;
        WGPUTextureViewDescriptor tvDesc{};
        tvDesc.format = WGPUTextureFormat_RGBA8Unorm;
        tvDesc.dimension = WGPUTextureViewDimension_2D;
        tvDesc.baseMipLevel = 0;
        tvDesc.mipLevelCount = 1;
        tvDesc.baseArrayLayer = 0;
        tvDesc.arrayLayerCount = 1;
        tvDesc.aspect = WGPUTextureAspect_All;
        cardStyleScratchTextureView_ = wgpuTextureCreateView(cardStyleScratchTexture_, &tvDesc);
        return cardStyleScratchTextureView_ != nullptr;
    }

    static std::string buildCardStyleWgsl(const std::string& postFxWgsl) {
        std::string wgsl = postFxWgsl;
        const size_t uStart = wgsl.find("struct PostFxUniforms");
        if (uStart != std::string::npos) {
            const size_t uEnd = wgsl.find("};", uStart);
            if (uEnd != std::string::npos) {
                static constexpr const char* kCardStyleUniforms =
                    "struct PostFxUniforms {\n"
                    "    u0: f32,\n"
                    "    u1: f32,\n"
                    "    u2: f32,\n"
                    "    u3: f32,\n"
                    "    intensity: f32,\n"
                    "    param1: f32,\n"
                    "    param2: f32,\n"
                    "    time: f32,\n"
                    "    width: f32,\n"
                    "    height: f32,\n"
                    "    texel_x: f32,\n"
                    "    texel_y: f32,\n"
                    "    slot_x: f32,\n"
                    "    slot_y: f32,\n"
                    "    slot_w: f32,\n"
                    "    slot_h: f32,\n"
                    "    card_index: f32,\n"
                    "    light_dx: f32,\n"
                    "    light_dy: f32,\n"
                    "    light_dz: f32,\n"
                    "};";
                wgsl.replace(uStart, (uEnd + 2) - uStart, kCardStyleUniforms);
            }
        }
        const size_t sStart = wgsl.find("fn sample_scene(uv: vec2<f32>) -> vec4<f32>");
        if (sStart != std::string::npos) {
            const size_t sEnd = wgsl.find('}', sStart);
            if (sEnd != std::string::npos) {
                static constexpr const char* kSlotSampleScene =
                    "fn sample_scene(uv: vec2<f32>) -> vec4<f32> {\n"
                    "    let px = clamp(uv.x * ufx.slot_w, 0.5, max(0.5, ufx.slot_w - 0.5));\n"
                    "    let py = clamp(uv.y * ufx.slot_h, 0.5, max(0.5, ufx.slot_h - 0.5));\n"
                    "    let auv = vec2<f32>((ufx.slot_x + px) / 4096.0, (ufx.slot_y + py) / 4096.0);\n"
                    "    return textureSampleLevel(sceneTex, sceneSampler, auv, 0.0);\n"
                    "}";
                wgsl.replace(sStart, (sEnd + 1) - sStart, kSlotSampleScene);
            }
        }
        const size_t fsPos = wgsl.find("fn fs_main(");
        if (fsPos != std::string::npos) {
            const size_t bracePos = wgsl.find('{', fsPos);
            if (bracePos != std::string::npos) {
                size_t replaceStart = fsPos;
                const size_t fragAttr = wgsl.rfind("@fragment", fsPos);
                if (fragAttr != std::string::npos && (fsPos - fragAttr) < 32) {
                    replaceStart = fragAttr;
                }
                wgsl.replace(
                    replaceStart,
                    bracePos - replaceStart,
                    "struct CardStyleIn { uv: vec2<f32>, };\n"
                    "fn card_style_fs_main(in: CardStyleIn) -> vec4<f32> "
                );
                wgsl += "\n@fragment\n"
                        "fn fs_main(in: VsOut) -> @location(0) vec4<f32> {\n"
                        "    let orig = sample_scene(in.uv);\n"
                        "    if (orig.a < 0.04) {\n"
                        "        return vec4<f32>(0.0, 0.0, 0.0, 0.0);\n"
                        "    }\n"
                        "    let styled = card_style_fs_main(CardStyleIn(in.uv));\n"
                        "    return vec4<f32>(styled.rgb, orig.a);\n"
                        "}\n";
            }
        }
        return wgsl;
    }

    bool applyGpuCardConditioningBatch(const std::vector<CardAtlasBakeSlot>& slots,
                                       int wearLevel, int cardStock, int colorMode,
                                       bool intoStyleScratch = false) override {
        if (!device_ || !queue_ || !rgbaTextureView_ || !fontSampler_ || slots.empty()) return false;
        if (!ensureCardBaseAtlas()) return false;
        if (intoStyleScratch && !ensureCardStyleScratchAtlas()) return false;

        constexpr uint32_t kMaxSlots = 64u;
        constexpr uint32_t kUniformStride = 256u;

        if (!cardCondPipeline_) {
            static constexpr const char* kCardCondWgsl = R"(
struct CondUniforms {
    slot_x: f32,
    slot_y: f32,
    slot_w: f32,
    slot_h: f32,
    card_index: f32,
    wear_level: f32,
    card_stock: f32,
    color_mode: f32,
};

@group(0) @binding(0) var<uniform> uc: CondUniforms;
@group(0) @binding(1) var baseTex: texture_2d<f32>;
@group(0) @binding(2) var baseSamp: sampler;

struct VsOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}

fn c_hash(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

fn c_noise(p: vec2<f32>) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let u = f * f * (3.0 - 2.0 * f);
    let a = c_hash(i);
    let b = c_hash(i + vec2<f32>(1.0, 0.0));
    let c = c_hash(i + vec2<f32>(0.0, 1.0));
    let d = c_hash(i + vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

fn c_fbm(p_in: vec2<f32>) -> f32 {
    var p = p_in;
    var v = 0.0;
    var a = 0.5;
    for (var i: i32 = 0; i < 3; i = i + 1) {
        v = v + a * c_noise(p);
        p = p * 2.03 + vec2<f32>(1.7, 9.2);
        a = a * 0.5;
    }
    return v;
}

fn sample_slot(px: f32, py: f32) -> vec4<f32> {
    let cx = clamp(px, 0.5, uc.slot_w - 0.5);
    let cy = clamp(py, 0.5, uc.slot_h - 0.5);
    let uv = vec2<f32>((uc.slot_x + cx) / 4096.0, (uc.slot_y + cy) / 4096.0);
    return textureSampleLevel(baseTex, baseSamp, uv, 0.0);
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let w = max(uc.slot_w, 1.0);
    let h = max(uc.slot_h, 1.0);
    let fx = in.uv.x * w;
    let fy = in.uv.y * h;
    let nx = in.uv.x;
    let ny = in.uv.y;
    let cardIdx = i32(round(uc.card_index));
    let wear = i32(round(uc.wear_level));
    let stock = i32(round(uc.card_stock));
    let cmode = i32(round(uc.color_mode));

    let baseSample = sample_slot(fx, fy);
    if (wear == 0 && stock == 0 && cmode == 0) {
        return baseSample;
    }
    if (baseSample.a < 0.04) {
        return vec4<f32>(0.0, 0.0, 0.0, 0.0);
    }

    var r = baseSample.r * 255.0;
    var g = baseSample.g * 255.0;
    var b = baseSample.b * 255.0;
    var a = baseSample.a;

    // Wear parameters
    var paperWarmth: f32 = 0.0;
    var sepiaShift: f32 = 0.0;
    var edgeWear: f32 = 0.0;
    var vignetteStr: f32 = 0.0;
    var contentBlur: f32 = 0.0;
    var stockStrength: f32 = 0.024;
    if (wear == 1) {
        paperWarmth = 0.20; sepiaShift = 0.06; edgeWear = 0.14; vignetteStr = 0.08; contentBlur = 0.06; stockStrength = 0.032;
    } else if (wear == 2) {
        paperWarmth = 0.36; sepiaShift = 0.18; edgeWear = 0.34; vignetteStr = 0.18; contentBlur = 0.12; stockStrength = 0.042;
    } else if (wear == 3) {
        paperWarmth = 0.56; sepiaShift = 0.38; edgeWear = 0.62; vignetteStr = 0.30; contentBlur = 0.20; stockStrength = 0.056;
    }
    if (stock == 0) {
        stockStrength = 0.0;
    }

    // Subtle 5-tap ink-diffusion soften for worn cards
    if (contentBlur > 0.01) {
        let sL = sample_slot(fx - 1.0, fy);
        let sR = sample_slot(fx + 1.0, fy);
        let sU = sample_slot(fx, fy - 1.0);
        let sD = sample_slot(fx, fy + 1.0);
        let avg = (sL.rgb + sR.rgb + sU.rgb + sD.rgb) * 0.25 * 255.0;
        r = mix(r, avg.r, contentBlur);
        g = mix(g, avg.g, contentBlur);
        b = mix(b, avg.b, contentBlur);
    }

    // 0. Color Mode Transform
    if (cmode != 0) {
        let cLum = 0.299 * r + 0.587 * g + 0.114 * b;
        let cMax = max(r, max(g, b));
        let cMin = min(r, min(g, b));
        let chroma = cMax - cMin;
        let isFace = cardIdx < 52;
        let suitIdx = select(99, cardIdx / 13, isFace);

        if (cmode == 1) {
            if (isFace && suitIdx == 2) {
                let redDom = clamp((r - max(g, b) - 22.0) / 72.0, 0.0, 1.0);
                if (redDom > 0.01) {
                    let shade = clamp(r / 210.0, 0.25, 1.15);
                    r = mix(r, clamp(24.0 * shade, 0.0, 255.0), redDom);
                    g = mix(g, clamp(96.0 * shade, 0.0, 255.0), redDom);
                    b = mix(b, clamp(220.0 * shade, 0.0, 255.0), redDom);
                }
            } else if (isFace && suitIdx == 3) {
                let neutral = 1.0 - clamp((chroma - 22.0) / 42.0, 0.0, 1.0);
                let darkInk = clamp((140.0 - cLum) / 100.0, 0.0, 1.0) * neutral;
                if (darkInk > 0.01) {
                    let shade = clamp(0.65 + (cLum / 140.0) * 0.55, 0.55, 1.25);
                    r = mix(r, clamp(18.0 * shade, 0.0, 255.0), darkInk);
                    g = mix(g, clamp(128.0 * shade, 0.0, 255.0), darkInk);
                    b = mix(b, clamp(58.0 * shade, 0.0, 255.0), darkInk);
                }
            }
        } else if (cmode == 2) {
            let satFactor = clamp(chroma / 120.0, 0.0, 1.0);
            let invLum = 255.0 - cLum;
            let targetLum = invLum * (1.0 - satFactor * 0.45) + max(cLum, 132.0) * (satFactor * 0.45);
            let delta = targetLum - cLum;
            r = clamp(r + delta, 16.0, 246.0);
            g = clamp(g + delta, 16.0, 246.0);
            b = clamp(b + delta, 18.0, 248.0);
        } else if (cmode == 3) {
            let norm = cLum / 255.0;
            let noir = clamp(((norm - 0.5) * 1.18 + 0.5) * 255.0, 0.0, 255.0);
            let redKeep = clamp((r - max(g, b) - 24.0) / 68.0, 0.0, 1.0);
            r = mix(noir, clamp(r * 1.08, 0.0, 255.0), redKeep);
            g = mix(noir, g * 0.78, redKeep);
            b = mix(noir, b * 0.78, redKeep);
        } else if (cmode == 4) {
            let norm = cLum / 255.0;
            let noir = clamp(((norm - 0.5) * 1.16 + 0.5) * 255.0, 0.0, 255.0);
            let redDom = clamp((r - max(g, b) - 24.0) / 68.0, 0.0, 1.0);
            let shade = clamp(r / 205.0, 0.35, 1.12);
            r = mix(noir, clamp(232.0 * shade, 0.0, 255.0), redDom);
            g = mix(noir, clamp(190.0 * shade, 0.0, 255.0), redDom);
            b = mix(noir, clamp(68.0 * shade, 0.0, 255.0), redDom);
        } else if (cmode == 5) {
            let norm = cLum / 255.0;
            let mono = clamp(((norm - 0.5) * 1.10 + 0.5) * 255.0, 0.0, 255.0);
            r = mono; g = mono; b = mono;
        } else if (cmode == 6) {
            let sR = clamp(cLum * 1.08 + 12.0, 0.0, 255.0);
            let sG = clamp(cLum * 0.94 + 4.0, 0.0, 255.0);
            let sB = clamp(cLum * 0.72 - 6.0, 0.0, 255.0);
            r = mix(r, sR, 0.86);
            g = mix(g, sG, 0.86);
            b = mix(b, sB, 0.86);
        } else if (cmode == 7) {
            if (isFace && (suitIdx == 1 || suitIdx == 2)) {
                let redDom = clamp((r - max(g, b) - 22.0) / 72.0, 0.0, 1.0);
                if (redDom > 0.01) {
                    let shade = clamp(r / 205.0, 0.30, 1.12);
                    let tR = select(12.0, 236.0, suitIdx == 1) * shade;
                    let tG = select(118.0, 96.0, suitIdx == 1) * shade;
                    let tB = select(204.0, 8.0, suitIdx == 1) * shade;
                    r = mix(r, clamp(tR, 0.0, 255.0), redDom);
                    g = mix(g, clamp(tG, 0.0, 255.0), redDom);
                    b = mix(b, clamp(tB, 0.0, 255.0), redDom);
                }
            }
        } else if (cmode == 8) {
            let cR = clamp((r - 128.0) * 1.24 + 128.0, 0.0, 255.0);
            let cG = clamp((g - 128.0) * 1.24 + 128.0, 0.0, 255.0);
            let cB = clamp((b - 128.0) * 1.24 + 128.0, 0.0, 255.0);
            let nLum = 0.299 * cR + 0.587 * cG + 0.114 * cB;
            r = clamp(nLum + (cR - nLum) * 1.32, 0.0, 255.0);
            g = clamp(nLum + (cG - nLum) * 1.32, 0.0, 255.0);
            b = clamp(nLum + (cB - nLum) * 1.32, 0.0, 255.0);
        }
    }

    // 1. Paper Stock Microstructure
    var stockMod: f32 = 1.0;
    if (stock == 1) {
        let kGrid = 1.1424;
        let wx = sin(fx * kGrid);
        let wy = cos(fy * kGrid);
        let relief = (cos(fx * kGrid) + sin(fy * kGrid)) * 0.45;
        stockMod = 1.0 + (wx * wy * 0.75 + relief * 0.55) * stockStrength;
    } else if (stock == 2) {
        let wireWarp = sin(fx * 0.035) * 1.8;
        let laid = sin((fy + wireWarp) * 1.18);
        let cm = (fx + 21.0) - 42.0 * floor((fx + 21.0) / 42.0) - 21.0;
        let chain = exp(-cm * cm * 0.18) * 0.65;
        let grain = (c_hash(vec2<f32>(floor(fx), floor(fy))) - 0.5) * 0.45;
        let macroPulp = sin(nx * 7.0) * cos(ny * 5.0) * 0.25;
        stockMod = 1.0 + (laid * 0.70 - chain + grain + macroPulp) * stockStrength;
    } else if (stock == 3) {
        let macroCloud = (sin(nx * 9.0) * cos(ny * 7.0) + sin((nx + ny) * 11.0) * 0.5) * 0.40;
        let f1 = c_hash(floor(vec2<f32>(fx, fy) / 3.0)) * 2.0 - 1.0;
        let f2 = c_hash(floor(vec2<f32>(fx, fy) / 2.0) + vec2<f32>(17.3, 9.1)) * 2.0 - 1.0;
        stockMod = 1.0 + (macroCloud + f1 * 0.45 + f2 * 0.35) * stockStrength;
    } else if (stock == 4) {
        let vellumMottle = (sin(nx * 6.0) * cos(ny * 5.0) + cos((nx - ny) * 8.0) * 0.5) * 0.50;
        let fineGrain = c_hash(floor(vec2<f32>(fx, fy))) * 2.0 - 1.0;
        stockMod = 1.0 + (vellumMottle * 0.65 + fineGrain * 0.35) * stockStrength;
    } else if (stock == 6) {
        let brush = sin(fx * 0.85 + fy * 0.14) * 0.35;
        let luster = sin((nx + ny) * 5.5) * 0.35;
        stockMod = 1.0 + (brush + luster) * (stockStrength * 0.55);
    } else if (stock == 7) {
        let fineFacet = c_hash(floor(vec2<f32>(fx, fy))) * 2.0 - 1.0;
        let pebble = c_hash(floor(vec2<f32>(fx, fy) * 0.5) + vec2<f32>(31.7, 13.3)) * 2.0 - 1.0;
        let spark = fineFacet * abs(fineFacet);
        let macroS = sin((nx * 2.4 - ny * 1.6) * 3.14159) * 0.14;
        let effStr = max(stockStrength, 0.14);
        stockMod = 1.0 + (spark * 0.72 + pebble * 0.42 + macroS) * (effStr * 1.85);
    } else if (stock == 8) {
        let bead = c_hash(floor(vec2<f32>(fx, fy))) * 2.0 - 1.0;
        stockMod = 1.0 + bead * 0.18;
    }

    // 2. Paper Stock Tone & Obsidian PVC / Gilded / Frosted Gold Substrate
    let lum = 0.299 * r + 0.587 * g + 0.114 * b;
    let whiteMask = clamp((lum - 160.0) / 75.0, 0.0, 1.0);
    if (stock == 8) {
        let cMax = max(r, max(g, b));
        let cMin = min(r, min(g, b));
        let chroma = cMax - cMin;
        let neutralMask = 1.0 - clamp((chroma - 22.0) / 48.0, 0.0, 1.0);
        let beadDelta = stockMod - 1.0;
        let beadSpark = select(0.0, beadDelta * beadDelta * 145.0, beadDelta > 0.0);
        let pvcR = clamp(20.0 + beadDelta * 26.0 + beadSpark, 7.0, 72.0);
        let pvcG = clamp(21.0 + beadDelta * 27.0 + beadSpark, 8.0, 74.0);
        let pvcB = clamp(24.0 + beadDelta * 29.0 + beadSpark * 1.06, 10.0, 78.0);
        if (cardIdx < 54) {
            let foilRidge = 1.0 + sin((fx * 0.62 + fy * 0.44) + sin(fx * 0.13 - fy * 0.11) * 3.0) * 0.085;
            let bm0 = sample_slot(w * 0.5, h * 0.025).rgb * 255.0;
            let bm1 = sample_slot(w * 0.5, h * 0.975).rgb * 255.0;
            let bm2 = sample_slot(w * 0.025, h * 0.5).rgb * 255.0;
            let bm3 = sample_slot(w * 0.975, h * 0.5).rgb * 255.0;
            let borderLum = dot(bm0 + bm1 + bm2 + bm3, vec3<f32>(0.299, 0.587, 0.114)) * 0.25;
            if (borderLum < 110.0) {
                // Already-dark substrate deck (e.g. Sol Classic Obsidian, SolPoly Dark, Baroque Noir):
                // preserve positive polarity with bead-blasted matte black PVC + hot-stamped metallic foil ridges.
                let silverInk = smoothstep(38.0, 128.0, lum);
                let neutR = mix(pvcR, clamp(r * foilRidge, 0.0, 255.0), silverInk);
                let neutG = mix(pvcG, clamp(g * foilRidge, 0.0, 255.0), silverInk);
                let neutB = mix(pvcB, clamp(b * foilRidge, 0.0, 255.0), silverInk);
                let chrInk = smoothstep(26.0, 88.0, cMax);
                let chrR = mix(pvcR, clamp(r * 1.08 * foilRidge, 0.0, 255.0), chrInk);
                let chrG = mix(pvcG, clamp(g * 1.08 * foilRidge, 0.0, 255.0), chrInk);
                let chrB = mix(pvcB, clamp(b * 1.08 * foilRidge, 0.0, 255.0), chrInk);
                r = mix(chrR, neutR, neutralMask);
                g = mix(chrG, neutG, neutralMask);
                b = mix(chrB, neutB, neutralMask);
            } else {
                let darkInk = 1.0 - clamp(lum / 225.0, 0.0, 1.0);
                let sR = clamp(206.0 * foilRidge, 0.0, 255.0);
                let sG = clamp(212.0 * foilRidge, 0.0, 255.0);
                let sB = clamp(222.0 * foilRidge, 0.0, 255.0);
                let neutR = mix(pvcR, sR, darkInk);
                let neutG = mix(pvcG, sG, darkInk);
                let neutB = mix(pvcB, sB, darkInk);
                let pipAlpha = clamp((255.0 - cMin) / 165.0, 0.0, 1.0);
                let chrR = mix(pvcR, clamp(r * 1.08 * foilRidge, 0.0, 255.0), pipAlpha);
                let chrG = mix(pvcG, clamp(g * 1.08 * foilRidge, 0.0, 255.0), pipAlpha);
                let chrB = mix(pvcB, clamp(b * 1.08 * foilRidge, 0.0, 255.0), pipAlpha);
                r = mix(chrR, neutR, neutralMask);
                g = mix(chrG, neutG, neutralMask);
                b = mix(chrB, neutB, neutralMask);
            }
        } else {
            let borderBlend = whiteMask * neutralMask * 0.96;
            if (borderBlend > 0.01) {
                r = mix(r, pvcR, borderBlend);
                g = mix(g, pvcG, borderBlend);
                b = mix(b, pvcB, borderBlend);
            } else {
                let backMod = 1.0 + beadDelta * 0.28;
                r = clamp(r * backMod, 0.0, 255.0);
                g = clamp(g * backMod, 0.0, 255.0);
                b = clamp(b * backMod, 0.0, 255.0);
            }
        }
    } else {
        if (whiteMask > 0.0 && (paperWarmth > 0.001 || stock == 6 || stock == 7)) {
            var targetR = 250.0 - sepiaShift * 26.0;
            var targetG = 244.0 - sepiaShift * 38.0;
            var targetB = 232.0 - sepiaShift * 62.0;
            var blend = whiteMask * paperWarmth;
            if (stock == 2) { targetR -= 3.0; targetB -= 6.0; }
            else if (stock == 3) { targetR -= 2.0; targetG -= 3.0; targetB -= 8.0; }
            else if (stock == 6) { targetR = 246.0; targetG = 232.0; targetB = 196.0; blend = max(blend, whiteMask * 0.26); }
            else if (stock == 7) { targetR = 242.0; targetG = 204.0; targetB = 112.0; blend = max(blend, whiteMask * 0.88); }
            r = mix(r, targetR, blend);
            g = mix(g, targetG, blend);
            b = mix(b, targetB, blend);
        }
        r = r * stockMod;
        g = g * stockMod;
        b = b * stockMod;
    }

            // 3. Wear: Torn/scuffed edges, handling creases & scratches, thumb smudges, foxing & coffee stains
)";
            static constexpr const char* kCardCondWgslPart2 = R"(
    if (wear > 0) {
        let cid = uc.card_index;
        let seedOff = vec2<f32>(cid * 17.31, cid * 9.73);
        let cornerR = w * 0.085;
        let pCard = vec2<f32>(fx - w * 0.5, fy - h * 0.5);
        let hCard = vec2<f32>(w * 0.5, h * 0.5);
        let qCard = abs(pCard) - hCard + vec2<f32>(cornerR, cornerR);
        // Distance inward from card rounded border in pixels (0 at edge, positive inside)
        let minEdgePx = -(length(max(qCard, vec2<f32>(0.0, 0.0))) + min(max(qCard.x, qCard.y), 0.0) - cornerR);

        // Continuous angular coordinate around card perimeter for organic tears & scuffs
        let perimAng = atan2(pCard.y / max(hCard.y, 1.0), pCard.x / max(hCard.x, 1.0));
        let perimU = (perimAng + 3.14159265) * 4.5;

        // 3a. Torn / Chipped / Nibbled Edges (alpha recession + exposed fibrous cardstock lip)
        var recession: f32 = 0.0;
        let wearF = f32(wear);
        if (wear >= 2) {
            let frayN = c_fbm(vec2<f32>(perimU * 2.2, cid * 3.7));
            let fineN = c_noise(vec2<f32>(perimU * 9.5, cid * 11.3));
            let baseFray = select(0.55, 1.65, wear >= 3);
            recession = max(0.0, (frayN - 0.52) * baseFray + (fineN - 0.55) * baseFray * 0.75);

            // Deterministic organic edge chips / tears around perimeter
            let chipCount = select(2, 5, wear >= 3);
            for (var ci: i32 = 0; ci < 5; ci = ci + 1) {
                if (ci >= chipCount) { break; }
                let cf = f32(ci);
                let chipAng = (c_hash(vec2<f32>(cid * 7.13 + cf * 19.3, cf * 5.71 + 1.1)) - 0.5) * 6.2831853;
                var dAng = abs(perimAng - chipAng);
                dAng = min(dAng, 6.2831853 - dAng);
                let chipWidth = 0.055 + 0.075 * c_hash(vec2<f32>(cid * 3.1 + cf * 11.7, cf * 8.3 + 2.3));
                if (dAng < chipWidth) {
                    let t = 1.0 - (dAng / chipWidth);
                    let jagged = 0.65 + 0.70 * c_noise(vec2<f32>(perimU * 14.0 + cf * 5.0, cid * 2.9));
                    let depth = (select(2.2, 5.2, wear >= 3)) * (0.55 + 0.75 * c_hash(vec2<f32>(cid * 13.7 + cf, cf * 4.1 + 3.7)));
                    recession = max(recession, t * t * depth * jagged);
                }
            }
        } else {
            let microFray = c_noise(vec2<f32>(perimU * 6.0, cid * 5.1));
            recession = max(0.0, (microFray - 0.72) * 0.9);
        }

        let effEdgePx = minEdgePx - recession;
        if (effEdgePx < -0.9) {
            return vec4<f32>(0.0, 0.0, 0.0, 0.0);
        }
        let tearAlpha = smoothstep(-0.9, 0.75, effEdgePx);
        a = a * tearAlpha;

        // Exposed raw cardboard core & scuffed paper lip right behind worn/torn edges
        let scuffBand = select(select(3.0, 5.5, wear >= 2), 9.0, wear >= 3);
        if (effEdgePx < scuffBand) {
            let scuffNoise = c_fbm(vec2<f32>(nx * 26.0, ny * 36.0) + seedOff * 1.3);
            let lipProx = 1.0 - clamp(effEdgePx / scuffBand, 0.0, 1.0);
            let scuffMask = clamp(lipProx * lipProx * (0.45 + scuffNoise * 1.15) * select(0.28, select(0.62, 0.95, wear >= 3), wear >= 2), 0.0, 0.92);
            // Raw fibrous buff cardstock + dark grime seam right at the tear edge
            let rawR = 208.0 - scuffNoise * 38.0;
            let rawG = 186.0 - scuffNoise * 42.0;
            let rawB = 148.0 - scuffNoise * 48.0;
            r = mix(r, rawR, scuffMask);
            g = mix(g, rawG, scuffMask);
            b = mix(b, rawB, scuffMask);
            // Darkened dirt rim on the immediate 1.5px exposed paper edge
            let rimDark = (1.0 - smoothstep(0.0, 2.2, effEdgePx)) * select(0.15, select(0.32, 0.52, wear >= 3), wear >= 2);
            r = r * (1.0 - rimDark * 0.42);
            g = g * (1.0 - rimDark * 0.48);
            b = b * (1.0 - rimDark * 0.56);
        }

        // 3b. Warm Edge Vignette & Handling Patina
        let dEdge = min(min(nx, 1.0 - nx), min(ny, 1.0 - ny));
        let edgeFactor = 1.0 - smoothstep(0.0, select(0.14, 0.22, wear >= 3), dEdge);
        let patina = c_fbm(vec2<f32>(nx * 5.0, ny * 7.0) + seedOff);
        let darkAmt = edgeFactor * vignetteStr * (0.70 + patina * 0.85);
        r = r * (1.0 - darkAmt * 0.52) + 142.0 * darkAmt * 0.24;
        g = g * (1.0 - darkAmt * 0.64) + 114.0 * darkAmt * 0.20;
        b = b * (1.0 - darkAmt * 0.82) + 74.0 * darkAmt * 0.14;

        // 3c. Organic Handling Dirt / Finger-Oil Smudges (biased toward corners & edges)
        let smudgeCount = select(1, select(2, 3, wear >= 3), wear >= 2);
        for (var si: i32 = 0; si < 3; si = si + 1) {
            if (si >= smudgeCount) { break; }
            let sf = f32(si);
            let suRaw = c_hash(vec2<f32>(cid * 11.1 + sf * 7.3, sf * 13.7 + 4.2));
            let svRaw = c_hash(vec2<f32>(cid * 5.9 + sf * 17.1, sf * 3.1 + 9.4));
            let scx = select(0.08 + suRaw * 0.30, 0.62 + (suRaw - 0.5) * 0.60, suRaw > 0.5);
            let scy = 0.08 + svRaw * 0.84;
            let srx = 0.11 + 0.12 * c_hash(vec2<f32>(cid * 4.3 + sf * 21.1, 6.1));
            let sry = 0.08 + 0.10 * c_hash(vec2<f32>(cid * 8.7 + sf * 15.3, 2.9));
            let sdx = (nx - scx) / srx;
            let sdy = (ny - scy) / sry;
            let sd2 = sdx * sdx + sdy * sdy;
            if (sd2 < 1.6) {
                let sNoise = c_fbm(vec2<f32>(nx * 12.0 + sf * 4.1, ny * 16.0 - sf * 2.7) + seedOff);
                let sFall = clamp(1.0 - sd2 * 0.62, 0.0, 1.0);
                let sStr = select(0.10, select(0.20, 0.34, wear >= 3), wear >= 2);
                let sMask = sFall * sFall * (0.45 + 0.85 * sNoise) * sStr;
                r = mix(r, 118.0, sMask);
                g = mix(g, 96.0, sMask);
                b = mix(b, 68.0, sMask);
            }
        }

        // 3d. Corner Dog-Ear Crease & Rare Handling Scratches (Played & Vintage)
        if (wear >= 2) {
            // Diagonal corner crease on a subset of cards (~15% Played, ~35% Vintage)
            let creaseRoll = c_hash(vec2<f32>(cid * 14.37, 27.91));
            let creaseChance = select(0.15, 0.35, wear >= 3);
            if (creaseRoll < creaseChance) {
                let cCorner = i32(floor(c_hash(vec2<f32>(cid * 9.3, 14.7)) * 4.0)) % 4;
                let crX = select(nx, 1.0 - nx, cCorner == 1 || cCorner == 3);
                let crY = select(ny, 1.0 - ny, cCorner >= 2);
                let creaseDepth = 0.16 + 0.09 * c_hash(vec2<f32>(cid * 6.7, 22.1));
                let creaseDist = (crX * 1.0 + crY * 0.72) - creaseDepth;
                let creaseW = select(0.012, 0.018, wear >= 3);
                let absCrease = abs(creaseDist);
                if (absCrease < creaseW * 2.2) {
                    let cLine = exp(-(absCrease * absCrease) / (creaseW * creaseW * 0.45));
                    let cWobble = 0.70 + 0.60 * c_noise(vec2<f32>(nx * 24.0, ny * 32.0) + seedOff);
                    let cStr = select(0.28, 0.58, wear >= 3) * cLine * cWobble;
                    if (creaseDist < 0.0) {
                        // Bright paper-fiber ridge along the fold
                        r = mix(r, 232.0, cStr * 0.65);
                        g = mix(g, 218.0, cStr * 0.65);
                        b = mix(b, 192.0, cStr * 0.65);
                    } else {
                        // Shadow groove immediately beside the fold
                        r = r * (1.0 - cStr * 0.42);
                        g = g * (1.0 - cStr * 0.45);
                        b = b * (1.0 - cStr * 0.50);
                    }
                }
            }

            // Rare curved handling scratches (~12% Played, ~25% Vintage â€” 3/4 less common)
            let scratchRoll = c_hash(vec2<f32>(cid * 23.17, 53.71));
            let scratchChance = select(0.12, 0.25, wear >= 3);
            if (scratchRoll < scratchChance) {
                let sx0 = 0.15 + 0.70 * c_hash(vec2<f32>(cid * 3.7 + 11.3, 1.9));
                let sy0 = 0.15 + 0.70 * c_hash(vec2<f32>(cid * 7.9 + 5.1, 8.3));
                let sang = (c_hash(vec2<f32>(cid * 13.1 + 9.7, 4.7)) - 0.5) * 3.14159;
                let slen = 0.18 + 0.28 * c_hash(vec2<f32>(cid * 2.3 + 17.9, 12.1));
                let dxS = nx - sx0;
                let dyS = ny - sy0;
                let ca = cos(sang);
                let sa = sin(sang);
                let tProj = dxS * ca + dyS * sa;
                if (tProj >= 0.0 && tProj <= slen) {
                    let perp = -dxS * sa + dyS * ca - 0.15 * tProj * tProj;
                    let sw = 0.0045;
                    let gS = exp(-(perp * perp) / (sw * sw));
                    let endFade = smoothstep(0.0, 0.03, tProj) * smoothstep(slen, slen - 0.03, tProj);
                    let kAmt = gS * endFade * select(0.24, 0.44, wear >= 3);
                    if (perp < 0.0) {
                        r = mix(r, 236.0, kAmt * 0.65);
                        g = mix(g, 224.0, kAmt * 0.65);
                        b = mix(b, 202.0, kAmt * 0.65);
                    } else {
                        r = r * (1.0 - kAmt * 0.45);
                        g = g * (1.0 - kAmt * 0.48);
                        b = b * (1.0 - kAmt * 0.52);
                    }
                }
            }

            // 3e. Clustered Foxing Oxidation Patches & Rust Speckles
            let foxCluster = c_fbm(vec2<f32>(nx * 4.5, ny * 6.5) + seedOff * 1.1);
            let foxFine = c_fbm(vec2<f32>(nx * 18.0, ny * 25.0) + seedOff * 1.9);
            let foxPatch = smoothstep(select(0.66, 0.56, wear >= 3), 0.88, foxCluster) * select(0.20, 0.42, wear >= 3);
            r = mix(r, 168.0, foxPatch);
            g = mix(g, 132.0, foxPatch);
            b = mix(b, 86.0, foxPatch);

            let speckThresh = select(0.76, 0.66, wear >= 3);
            let speckMask = smoothstep(speckThresh, 0.88, foxFine) * select(0.28, 0.62, wear >= 3) * (0.45 + 0.55 * foxCluster);
            r = mix(r, 128.0, speckMask);
            g = mix(g, 88.0, speckMask);
            b = mix(b, 48.0, speckMask);

            // 3f. Coffee Ring Arcs & Pooled Coffee Droplet Stains
            let coffeeRoll = c_hash(vec2<f32>(cid * 19.73, 41.37));
            let coffeeChance = select(0.14, 0.30, wear >= 3);
            // Always showcase a subtle vintage coffee stain on the Qâ™  preview slot in Vintage mode
            let forcePreviewCoffee = (wear >= 3 && cardIdx == 11);
            if (coffeeRoll < coffeeChance || forcePreviewCoffee) {
                let isRing = (c_hash(vec2<f32>(cid * 7.91, 63.1)) < 0.60) || forcePreviewCoffee;
                let cStr = select(0.32, 0.54, wear >= 3) * (0.75 + 0.45 * c_hash(vec2<f32>(cid * 5.13, 29.7)));
                if (isRing) {
                    // Mug-bottom arc clipping a corner/edge with capillary tide-line rim
                    let anchor = i32(floor(c_hash(vec2<f32>(cid * 11.7, 51.3)) * 4.0)) % 4;
                    let rcx = select(-0.18, 1.18, anchor == 0 || anchor == 2);
                    let rcy = select(0.84, 0.16, anchor >= 2);
                    let rad = 0.42 + 0.18 * c_hash(vec2<f32>(cid * 3.31, 77.9));
                    let dVec = vec2<f32>((nx - rcx), (ny - rcy) * (h / max(w, 1.0)));
                    let angC = atan2(dVec.y, dVec.x);
                    let wobble = (c_fbm(vec2<f32>(cos(angC) * 3.0, sin(angC) * 3.0) + seedOff) - 0.5) * 0.045;
                    let distR = length(dVec) + wobble;
                    let ringDist = abs(distR - rad);
                    let ringW = 0.024 + 0.016 * c_noise(vec2<f32>(angC * 4.0, cid * 2.1));
                    let gapBreak = 0.55 + 0.45 * sin(angC * 2.0 + cid * 1.7);
                    // Classic coffee ring: dark capillary rim + faint translucent interior wash
                    let rim = exp(-(ringDist * ringDist) / (ringW * ringW * 0.55)) * gapBreak;
                    let innerWash = smoothstep(rad + ringW, rad - 0.08, distR) * 0.22;
                    let stain = clamp((rim * 0.85 + innerWash) * cStr, 0.0, 0.72);
                    // Multiply-tinted warm roasted coffee brown
                    r = mix(r, r * 0.56 + 34.0, stain);
                    g = mix(g, g * 0.40 + 18.0, stain);
                    b = mix(b, b * 0.24 + 6.0, stain);
                } else {
                    // Pooled coffee splash + satellite micro-droplet with dark tide-line rim
                    let dcx = 0.16 + 0.68 * c_hash(vec2<f32>(cid * 4.71, 83.3));
                    let dcy = 0.14 + 0.72 * c_hash(vec2<f32>(cid * 8.19, 19.1));
                    let drad = 0.065 + 0.065 * c_hash(vec2<f32>(cid * 15.3, 37.7));
                    let dVec = vec2<f32>((nx - dcx), (ny - dcy) * (h / max(w, 1.0)));
                    let angD = atan2(dVec.y, dVec.x);
                    let wob = (c_noise(vec2<f32>(cos(angD) * 2.5 + cid, sin(angD) * 2.5)) - 0.5) * drad * 0.35;
                    let dDist = length(dVec) + wob;
                    if (dDist < drad * 1.25) {
                        let pool = 1.0 - smoothstep(drad * 0.75, drad * 1.08, dDist);
                        let dr = (dDist - drad * 0.92) / (drad * 0.14);
                        let rim = exp(-dr * dr);
                        let stain = clamp((pool * 0.42 + rim * 0.72) * cStr, 0.0, 0.74);
                        r = mix(r, r * 0.54 + 32.0, stain);
                        g = mix(g, g * 0.38 + 16.0, stain);
                        b = mix(b, b * 0.22 + 5.0, stain);
                    }
                }
            }
        }
    }

    return vec4<f32>(clamp(r / 255.0, 0.0, 1.0),
                     clamp(g / 255.0, 0.0, 1.0),
                     clamp(b / 255.0, 0.0, 1.0),
                     a);
}
)";
            WGPUBindGroupLayoutEntry bglEntries[3]{};
            bglEntries[0].binding = 0;
            bglEntries[0].visibility = WGPUShaderStage_Fragment;
            bglEntries[0].buffer.type = WGPUBufferBindingType_Uniform;
            bglEntries[0].buffer.hasDynamicOffset = true;
            bglEntries[0].buffer.minBindingSize = 32;

            bglEntries[1].binding = 1;
            bglEntries[1].visibility = WGPUShaderStage_Fragment;
            bglEntries[1].texture.sampleType = WGPUTextureSampleType_Float;
            bglEntries[1].texture.viewDimension = WGPUTextureViewDimension_2D;

            bglEntries[2].binding = 2;
            bglEntries[2].visibility = WGPUShaderStage_Fragment;
            bglEntries[2].sampler.type = WGPUSamplerBindingType_Filtering;

            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 3;
            bglDesc.entries = bglEntries;
            cardCondBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!cardCondBindGroupLayout_) return false;

            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &cardCondBindGroupLayout_;
            cardCondPipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!cardCondPipelineLayout_) return false;

            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = kMaxSlots * kUniformStride;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            cardCondUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!cardCondUniformBuffer_) return false;

            WGPUBindGroupEntry bgEntries[3]{};
            bgEntries[0].binding = 0;
            bgEntries[0].buffer = cardCondUniformBuffer_;
            bgEntries[0].offset = 0;
            bgEntries[0].size = 32;
            bgEntries[1].binding = 1;
            bgEntries[1].textureView = cardBaseAtlasTextureView_;
            bgEntries[2].binding = 2;
            bgEntries[2].sampler = fontSampler_;

            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = cardCondBindGroupLayout_;
            bgDesc.entryCount = 3;
            bgDesc.entries = bgEntries;
            cardCondBindGroup_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            if (!cardCondBindGroup_) return false;

            std::string fullCardCondWgsl = std::string(kCardCondWgsl) + kCardCondWgslPart2;
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(fullCardCondWgsl.c_str());
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUColorTargetState colorTarget{};
            colorTarget.format = WGPUTextureFormat_RGBA8Unorm;
            colorTarget.blend = nullptr;
            colorTarget.writeMask = WGPUColorWriteMask_All;

            WGPUFragmentState fragState{};
            fragState.module = sm;
            fragState.entryPoint = makeWgpuStringView("fs_main");
            fragState.targetCount = 1;
            fragState.targets = &colorTarget;

            WGPURenderPipelineDescriptor pipeDesc{};
            pipeDesc.layout = cardCondPipelineLayout_;
            pipeDesc.vertex.module = sm;
            pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
            pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
            pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
            pipeDesc.primitive.cullMode = WGPUCullMode_None;
            pipeDesc.multisample.count = 1;
            pipeDesc.multisample.mask = 0xFFFFFFFF;
            pipeDesc.fragment = &fragState;

            cardCondPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
            wgpuShaderModuleRelease(sm);
            if (!cardCondPipeline_) return false;
        }

        const size_t total = slots.size();
        std::vector<uint8_t> stagingUbo(kMaxSlots * kUniformStride, 0);

        for (size_t base = 0; base < total; base += kMaxSlots) {
            const size_t chunk = std::min<size_t>(kMaxSlots, total - base);
            for (size_t i = 0; i < chunk; ++i) {
                const auto& s = slots[base + i];
                float vals[8] = {
                    static_cast<float>(s.x),
                    static_cast<float>(s.y),
                    static_cast<float>(s.w),
                    static_cast<float>(s.h),
                    static_cast<float>(s.cardIndex),
                    static_cast<float>(wearLevel),
                    static_cast<float>(cardStock),
                    static_cast<float>(colorMode)
                };
                std::memcpy(stagingUbo.data() + i * kUniformStride, vals, sizeof(vals));
            }
            wgpuQueueWriteBuffer(queue_, cardCondUniformBuffer_, 0, stagingUbo.data(), chunk * kUniformStride);

            WGPUCommandEncoderDescriptor encDesc{};
            WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
            if (!enc) return false;

            WGPURenderPassColorAttachment att{};
            att.view = intoStyleScratch ? cardStyleScratchTextureView_ : rgbaTextureMip0View_;
            att.resolveTarget = nullptr;
            att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
            att.loadOp = WGPULoadOp_Load;
            att.storeOp = WGPUStoreOp_Store;

            WGPURenderPassDescriptor rpDesc{};
            rpDesc.colorAttachmentCount = 1;
            rpDesc.colorAttachments = &att;

            WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rpDesc);
            if (pass) {
                wgpuRenderPassEncoderSetPipeline(pass, cardCondPipeline_);
                for (size_t i = 0; i < chunk; ++i) {
                    const auto& s = slots[base + i];
                    if (s.x < 0 || s.y < 0 || s.w <= 0 || s.h <= 0 || s.x + s.w > 4096 || s.y + s.h > 4096) continue;
                    uint32_t dynOffset = static_cast<uint32_t>(i * kUniformStride);
                    wgpuRenderPassEncoderSetBindGroup(pass, 0, cardCondBindGroup_, 1, &dynOffset);
                    wgpuRenderPassEncoderSetViewport(pass, static_cast<float>(s.x), static_cast<float>(s.y),
                                                     static_cast<float>(s.w), static_cast<float>(s.h), 0.0f, 1.0f);
                    wgpuRenderPassEncoderSetScissorRect(pass, static_cast<uint32_t>(s.x), static_cast<uint32_t>(s.y),
                                                        static_cast<uint32_t>(s.w), static_cast<uint32_t>(s.h));
                    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
                }
                wgpuRenderPassEncoderEnd(pass);
                wgpuRenderPassEncoderRelease(pass);
            }

            WGPUCommandBufferDescriptor cmdDesc{};
            WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
            wgpuCommandEncoderRelease(enc);
            if (cmd) {
                wgpuQueueSubmit(queue_, 1, &cmd);
                wgpuCommandBufferRelease(cmd);
            }
        }
        if (!intoStyleScratch) {
            rgbaAtlasMipsDirty_ = true;
        }
        return true;
    }

    bool applyGpuCardStyleBatch(const std::vector<CardAtlasBakeSlot>& slots,
                                const std::string& styleId,
                                const std::string& wgslSource,
                                float u0, float u1, float u2, float u3,
                                float param1, float param2, float intensity,
                                bool fromStyleScratch = false,
                                float timeSeconds = 0.0f) override {
        if (!device_ || !queue_ || !rgbaTextureView_ || !fontSampler_ || slots.empty() || wgslSource.empty()) return false;
        if (!ensureCardBaseAtlas()) return false;
        if (fromStyleScratch && !ensureCardStyleScratchAtlas()) return false;

        constexpr uint32_t kMaxSlots = 64u;
        constexpr uint32_t kUniformStride = 256u;

        if (!cardStyleBindGroupLayout_) {
            WGPUBindGroupLayoutEntry bglEntries[3]{};
            bglEntries[0].binding = 0;
            bglEntries[0].visibility = WGPUShaderStage_Fragment;
            bglEntries[0].buffer.type = WGPUBufferBindingType_Uniform;
            bglEntries[0].buffer.hasDynamicOffset = true;
            bglEntries[0].buffer.minBindingSize = 80;

            bglEntries[1].binding = 1;
            bglEntries[1].visibility = WGPUShaderStage_Fragment;
            bglEntries[1].texture.sampleType = WGPUTextureSampleType_Float;
            bglEntries[1].texture.viewDimension = WGPUTextureViewDimension_2D;

            bglEntries[2].binding = 2;
            bglEntries[2].visibility = WGPUShaderStage_Fragment;
            bglEntries[2].sampler.type = WGPUSamplerBindingType_Filtering;

            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 3;
            bglDesc.entries = bglEntries;
            cardStyleBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!cardStyleBindGroupLayout_) return false;

            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &cardStyleBindGroupLayout_;
            cardStylePipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!cardStylePipelineLayout_) return false;

            WGPUBufferDescriptor uboDesc{};
            uboDesc.size = kMaxSlots * kUniformStride;
            uboDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            cardStyleUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &uboDesc);
            if (!cardStyleUniformBuffer_) return false;
        }

        WGPUBindGroup activeBg = nullptr;
        if (fromStyleScratch) {
            if (!cardStyleBindGroupScratch_) {
                WGPUBindGroupEntry bgEntries[3]{};
                bgEntries[0].binding = 0;
                bgEntries[0].buffer = cardStyleUniformBuffer_;
                bgEntries[0].offset = 0;
                bgEntries[0].size = 80;
                bgEntries[1].binding = 1;
                bgEntries[1].textureView = cardStyleScratchTextureView_;
                bgEntries[2].binding = 2;
                bgEntries[2].sampler = fontSampler_;
                WGPUBindGroupDescriptor bgDesc{};
                bgDesc.layout = cardStyleBindGroupLayout_;
                bgDesc.entryCount = 3;
                bgDesc.entries = bgEntries;
                cardStyleBindGroupScratch_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            }
            activeBg = cardStyleBindGroupScratch_;
        } else {
            if (!cardStyleBindGroupBase_) {
                WGPUBindGroupEntry bgEntries[3]{};
                bgEntries[0].binding = 0;
                bgEntries[0].buffer = cardStyleUniformBuffer_;
                bgEntries[0].offset = 0;
                bgEntries[0].size = 80;
                bgEntries[1].binding = 1;
                bgEntries[1].textureView = cardBaseAtlasTextureView_;
                bgEntries[2].binding = 2;
                bgEntries[2].sampler = fontSampler_;
                WGPUBindGroupDescriptor bgDesc{};
                bgDesc.layout = cardStyleBindGroupLayout_;
                bgDesc.entryCount = 3;
                bgDesc.entries = bgEntries;
                cardStyleBindGroupBase_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            }
            activeBg = cardStyleBindGroupBase_;
        }
        if (!activeBg) return false;

        WGPURenderPipeline pipeline = nullptr;
        auto it = cardStylePipelines_.find(styleId);
        if (it != cardStylePipelines_.end()) {
            pipeline = it->second;
        } else {
            std::string adaptedWgsl = buildCardStyleWgsl(wgslSource);
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(adaptedWgsl.c_str());
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUColorTargetState colorTarget{};
            colorTarget.format = WGPUTextureFormat_RGBA8Unorm;
            colorTarget.blend = nullptr;
            colorTarget.writeMask = WGPUColorWriteMask_All;

            WGPUFragmentState frag{};
            frag.module = sm;
            frag.entryPoint = makeWgpuStringView("fs_main");
            frag.targetCount = 1;
            frag.targets = &colorTarget;

            WGPURenderPipelineDescriptor pipeDesc{};
            pipeDesc.layout = cardStylePipelineLayout_;
            pipeDesc.vertex.module = sm;
            pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
            pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
            pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
            pipeDesc.primitive.cullMode = WGPUCullMode_None;
            pipeDesc.multisample.count = 1;
            pipeDesc.multisample.mask = 0xFFFFFFFFu;
            pipeDesc.fragment = &frag;

            pipeline = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
            wgpuShaderModuleRelease(sm);
            if (!pipeline) return false;
            cardStylePipelines_[styleId] = pipeline;
        }

        // Compute normalized 3D scene light direction from table center toward globalLight_
        float ldx = globalLight_.x - static_cast<float>(width_) * 0.5f;
        float ldy = globalLight_.y - static_cast<float>(height_) * 0.5f;
        float ldz = std::max(globalLight_.z, 180.0f);
        const float lLen = std::sqrt(ldx * ldx + ldy * ldy + ldz * ldz);
        if (lLen > 1e-4f) {
            ldx /= lLen;
            ldy /= lLen;
            ldz /= lLen;
        } else {
            ldx = -0.52f;
            ldy = -0.58f;
            ldz = 0.62f;
        }

        std::vector<uint8_t> stagingUbo(kMaxSlots * kUniformStride, 0);
        for (size_t base = 0; base < slots.size(); base += kMaxSlots) {
            const size_t chunk = std::min(static_cast<size_t>(kMaxSlots), slots.size() - base);
            for (size_t i = 0; i < chunk; ++i) {
                const auto& s = slots[base + i];
                const float sw = std::max(1.0f, static_cast<float>(s.w));
                const float sh = std::max(1.0f, static_cast<float>(s.h));
                const float vals[20] = {
                    u0, u1, u2, u3,
                    intensity, param1, param2, timeSeconds,
                    sw, sh, 1.0f / sw, 1.0f / sh,
                    static_cast<float>(s.x), static_cast<float>(s.y), sw, sh,
                    static_cast<float>(s.cardIndex), ldx, ldy, ldz
                };
                std::memcpy(stagingUbo.data() + i * kUniformStride, vals, sizeof(vals));
            }
            wgpuQueueWriteBuffer(queue_, cardStyleUniformBuffer_, 0, stagingUbo.data(), chunk * kUniformStride);

            WGPUCommandEncoderDescriptor encDesc{};
            WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
            if (!enc) return false;

            WGPURenderPassColorAttachment att{};
            att.view = rgbaTextureMip0View_;
            att.resolveTarget = nullptr;
            att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
            att.loadOp = WGPULoadOp_Load;
            att.storeOp = WGPUStoreOp_Store;

            WGPURenderPassDescriptor rpDesc{};
            rpDesc.colorAttachmentCount = 1;
            rpDesc.colorAttachments = &att;

            WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rpDesc);
            if (pass) {
                wgpuRenderPassEncoderSetPipeline(pass, pipeline);
                for (size_t i = 0; i < chunk; ++i) {
                    const auto& s = slots[base + i];
                    if (s.x < 0 || s.y < 0 || s.w <= 0 || s.h <= 0 || s.x + s.w > 4096 || s.y + s.h > 4096) continue;
                    uint32_t dynOffset = static_cast<uint32_t>(i * kUniformStride);
                    wgpuRenderPassEncoderSetBindGroup(pass, 0, activeBg, 1, &dynOffset);
                    wgpuRenderPassEncoderSetViewport(pass, static_cast<float>(s.x), static_cast<float>(s.y),
                                                     static_cast<float>(s.w), static_cast<float>(s.h), 0.0f, 1.0f);
                    wgpuRenderPassEncoderSetScissorRect(pass, static_cast<uint32_t>(s.x), static_cast<uint32_t>(s.y),
                                                        static_cast<uint32_t>(s.w), static_cast<uint32_t>(s.h));
                    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
                }
                wgpuRenderPassEncoderEnd(pass);
                wgpuRenderPassEncoderRelease(pass);
            }

            WGPUCommandBufferDescriptor cmdDesc{};
            WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
            wgpuCommandEncoderRelease(enc);
            if (cmd) {
                wgpuQueueSubmit(queue_, 1, &cmd);
                wgpuCommandBufferRelease(cmd);
            }
        }
        rgbaAtlasMipsDirty_ = true;
        return true;
    }

    bool ensureCardMsaaTargets(uint32_t w, uint32_t h) {
        if (cardMsaaColorTexture_ && cardMsaaResolveTexture_ && cardMsaaW_ == w && cardMsaaH_ == h) {
            return true;
        }
        if (!device_ || w == 0 || h == 0) return false;
        if (cardMsaaColorView_) { wgpuTextureViewRelease(cardMsaaColorView_); cardMsaaColorView_ = nullptr; }
        if (cardMsaaColorTexture_) { wgpuTextureDestroy(cardMsaaColorTexture_); wgpuTextureRelease(cardMsaaColorTexture_); cardMsaaColorTexture_ = nullptr; }
        if (cardMsaaResolveView_) { wgpuTextureViewRelease(cardMsaaResolveView_); cardMsaaResolveView_ = nullptr; }
        if (cardMsaaResolveTexture_) { wgpuTextureDestroy(cardMsaaResolveTexture_); wgpuTextureRelease(cardMsaaResolveTexture_); cardMsaaResolveTexture_ = nullptr; }

        WGPUTextureDescriptor msaaDesc{};
        msaaDesc.dimension = WGPUTextureDimension_2D;
        msaaDesc.size = WGPUExtent3D{ w, h, 1 };
        msaaDesc.format = WGPUTextureFormat_RGBA8Unorm;
        msaaDesc.usage = WGPUTextureUsage_RenderAttachment;
        msaaDesc.mipLevelCount = 1;
        msaaDesc.sampleCount = 4;
        cardMsaaColorTexture_ = wgpuDeviceCreateTexture(device_, &msaaDesc);
        if (!cardMsaaColorTexture_) return false;

        WGPUTextureViewDescriptor tvDesc{};
        tvDesc.format = WGPUTextureFormat_RGBA8Unorm;
        tvDesc.dimension = WGPUTextureViewDimension_2D;
        tvDesc.baseMipLevel = 0;
        tvDesc.mipLevelCount = 1;
        tvDesc.baseArrayLayer = 0;
        tvDesc.arrayLayerCount = 1;
        tvDesc.aspect = WGPUTextureAspect_All;
        cardMsaaColorView_ = wgpuTextureCreateView(cardMsaaColorTexture_, &tvDesc);
        if (!cardMsaaColorView_) return false;

        WGPUTextureDescriptor resDesc = msaaDesc;
        resDesc.sampleCount = 1;
        resDesc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
        cardMsaaResolveTexture_ = wgpuDeviceCreateTexture(device_, &resDesc);
        if (!cardMsaaResolveTexture_) return false;
        cardMsaaResolveView_ = wgpuTextureCreateView(cardMsaaResolveTexture_, &tvDesc);
        if (!cardMsaaResolveView_) return false;

        cardMsaaW_ = w;
        cardMsaaH_ = h;
        return true;
    }

    bool bakeVectorMeshToCardBaseAtlas(const void* vertices12B, size_t vertexCount,
                                       const uint32_t* indices, size_t indexCount,
                                       const std::vector<VectorMeshBakeCell>& cells) override {
        if (!device_ || !queue_ || !vertices12B || vertexCount == 0 || !indices || indexCount == 0 || cells.empty()) {
            return false;
        }
        if (!ensureCardBaseAtlas()) return false;

        constexpr uint32_t kMaxCells = 64u;
        constexpr uint32_t kUniformStride = 256u;

        if (!cardMeshPipeline_) {
            static constexpr const char* kCardMeshWgsl = R"(
struct CellUniforms {
    min_x: f32,
    min_y: f32,
    inv_w: f32,
    inv_h: f32,
};

@group(0) @binding(0) var<uniform> ucell: CellUniforms;

struct VsIn {
    @location(0) pos: vec2<f32>,
    @location(1) col: vec4<f32>,
};

struct VsOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) col: vec4<f32>,
};

@vertex
fn vs_main(in: VsIn) -> VsOut {
    var out: VsOut;
    let nx = (in.pos.x - ucell.min_x) * ucell.inv_w * 2.0 - 1.0;
    let ny = 1.0 - (in.pos.y - ucell.min_y) * ucell.inv_h * 2.0;
    out.pos = vec4<f32>(nx, ny, 0.0, 1.0);
    out.col = in.col;
    return out;
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    return in.col;
}
)";
            WGPUBindGroupLayoutEntry bglEntry{};
            bglEntry.binding = 0;
            bglEntry.visibility = WGPUShaderStage_Vertex;
            bglEntry.buffer.type = WGPUBufferBindingType_Uniform;
            bglEntry.buffer.hasDynamicOffset = true;
            bglEntry.buffer.minBindingSize = 16;

            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 1;
            bglDesc.entries = &bglEntry;
            cardMeshBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!cardMeshBindGroupLayout_) return false;

            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &cardMeshBindGroupLayout_;
            cardMeshPipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!cardMeshPipelineLayout_) return false;

            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = kMaxCells * kUniformStride;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            cardMeshUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!cardMeshUniformBuffer_) return false;

            WGPUBindGroupEntry bgEntry{};
            bgEntry.binding = 0;
            bgEntry.buffer = cardMeshUniformBuffer_;
            bgEntry.offset = 0;
            bgEntry.size = 16;

            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = cardMeshBindGroupLayout_;
            bgDesc.entryCount = 1;
            bgDesc.entries = &bgEntry;
            cardMeshBindGroup_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            if (!cardMeshBindGroup_) return false;

            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kCardMeshWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUVertexAttribute attrs[2]{};
            attrs[0].format = WGPUVertexFormat_Float32x2;
            attrs[0].offset = 0;
            attrs[0].shaderLocation = 0;
            attrs[1].format = WGPUVertexFormat_Unorm8x4;
            attrs[1].offset = 8;
            attrs[1].shaderLocation = 1;

            WGPUVertexBufferLayout vbLayout{};
            vbLayout.arrayStride = 12;
            vbLayout.stepMode = WGPUVertexStepMode_Vertex;
            vbLayout.attributeCount = 2;
            vbLayout.attributes = attrs;

            WGPUBlendState blend{};
            blend.color.operation = WGPUBlendOperation_Add;
            blend.color.srcFactor = WGPUBlendFactor_SrcAlpha;
            blend.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
            blend.alpha.operation = WGPUBlendOperation_Add;
            blend.alpha.srcFactor = WGPUBlendFactor_One;
            blend.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;

            WGPUColorTargetState colorTarget{};
            colorTarget.format = WGPUTextureFormat_RGBA8Unorm;
            colorTarget.blend = &blend;
            colorTarget.writeMask = WGPUColorWriteMask_All;

            WGPUFragmentState fragState{};
            fragState.module = sm;
            fragState.entryPoint = makeWgpuStringView("fs_main");
            fragState.targetCount = 1;
            fragState.targets = &colorTarget;

            WGPURenderPipelineDescriptor pipeDesc{};
            pipeDesc.layout = cardMeshPipelineLayout_;
            pipeDesc.vertex.module = sm;
            pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
            pipeDesc.vertex.bufferCount = 1;
            pipeDesc.vertex.buffers = &vbLayout;
            pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
            pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
            pipeDesc.primitive.cullMode = WGPUCullMode_None;
            pipeDesc.multisample.count = 4;
            pipeDesc.multisample.mask = 0xFFFFFFFF;
            pipeDesc.fragment = &fragState;

            cardMeshPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
            wgpuShaderModuleRelease(sm);
            if (!cardMeshPipeline_) return false;
        }

        const uint32_t targetW = static_cast<uint32_t>(std::max(1, cells[0].dstW));
        const uint32_t targetH = static_cast<uint32_t>(std::max(1, cells[0].dstH));
        if (!ensureCardMsaaTargets(targetW, targetH)) return false;

        // Upload vertex & index buffers once for all cells
        const size_t vbBytes = ((vertexCount * 12) + 3u) & ~size_t(3u);
        const size_t ibBytes = ((indexCount * 4) + 3u) & ~size_t(3u);

        WGPUBufferDescriptor vbDesc{};
        vbDesc.size = vbBytes;
        vbDesc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
        WGPUBuffer vb = wgpuDeviceCreateBuffer(device_, &vbDesc);
        if (!vb) return false;
        wgpuQueueWriteBuffer(queue_, vb, 0, vertices12B, vertexCount * 12);

        WGPUBufferDescriptor ibDesc{};
        ibDesc.size = ibBytes;
        ibDesc.usage = WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst;
        WGPUBuffer ib = wgpuDeviceCreateBuffer(device_, &ibDesc);
        if (!ib) {
            wgpuBufferDestroy(vb);
            wgpuBufferRelease(vb);
            return false;
        }
        wgpuQueueWriteBuffer(queue_, ib, 0, indices, indexCount * 4);

        const size_t total = cells.size();
        std::vector<uint8_t> stagingUbo(kMaxCells * kUniformStride, 0);

        for (size_t base = 0; base < total; base += kMaxCells) {
            const size_t chunk = std::min<size_t>(kMaxCells, total - base);
            for (size_t i = 0; i < chunk; ++i) {
                const auto& c = cells[base + i];
                const float cw = std::max(c.maxX - c.minX, 1e-4f);
                const float ch = std::max(c.maxY - c.minY, 1e-4f);
                float vals[4] = { c.minX, c.minY, 1.0f / cw, 1.0f / ch };
                std::memcpy(stagingUbo.data() + i * kUniformStride, vals, sizeof(vals));
            }
            wgpuQueueWriteBuffer(queue_, cardMeshUniformBuffer_, 0, stagingUbo.data(), chunk * kUniformStride);

            WGPUCommandEncoderDescriptor encDesc{};
            WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
            if (!enc) break;

            for (size_t i = 0; i < chunk; ++i) {
                const auto& c = cells[base + i];
                if (c.indexCount == 0 || c.dstX < 0 || c.dstY < 0 ||
                    c.dstX + static_cast<int>(targetW) > 4096 || c.dstY + static_cast<int>(targetH) > 4096) {
                    continue;
                }

                WGPURenderPassColorAttachment att{};
                att.view = cardMsaaColorView_;
                att.resolveTarget = cardMsaaResolveView_;
                att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
                att.loadOp = WGPULoadOp_Clear;
                att.storeOp = WGPUStoreOp_Discard;
                att.clearValue = WGPUColor{ 0.0, 0.0, 0.0, 0.0 };

                WGPURenderPassDescriptor rpDesc{};
                rpDesc.colorAttachmentCount = 1;
                rpDesc.colorAttachments = &att;

                WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rpDesc);
                if (pass) {
                    uint32_t dynOffset = static_cast<uint32_t>(i * kUniformStride);
                    wgpuRenderPassEncoderSetPipeline(pass, cardMeshPipeline_);
                    wgpuRenderPassEncoderSetBindGroup(pass, 0, cardMeshBindGroup_, 1, &dynOffset);
                    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, vb, 0, vertexCount * 12);
                    wgpuRenderPassEncoderSetIndexBuffer(pass, ib, WGPUIndexFormat_Uint32, 0, indexCount * 4);
                    wgpuRenderPassEncoderSetViewport(pass, 0.0f, 0.0f, static_cast<float>(targetW), static_cast<float>(targetH), 0.0f, 1.0f);
                    wgpuRenderPassEncoderSetScissorRect(pass, 0, 0, targetW, targetH);
                    wgpuRenderPassEncoderDrawIndexed(pass, c.indexCount, 1, c.firstIndex, 0, 0);
                    wgpuRenderPassEncoderEnd(pass);
                    wgpuRenderPassEncoderRelease(pass);
                }

                WGPUTexelCopyTextureInfo srcInfo{};
                srcInfo.texture = cardMsaaResolveTexture_;
                srcInfo.mipLevel = 0;
                srcInfo.origin = WGPUOrigin3D{ 0, 0, 0 };
                srcInfo.aspect = WGPUTextureAspect_All;

                WGPUTexelCopyTextureInfo dstInfo{};
                dstInfo.texture = cardBaseAtlasTexture_;
                dstInfo.mipLevel = 0;
                dstInfo.origin = WGPUOrigin3D{ static_cast<uint32_t>(c.dstX), static_cast<uint32_t>(c.dstY), 0 };
                dstInfo.aspect = WGPUTextureAspect_All;

                WGPUExtent3D copyExtent{ targetW, targetH, 1 };
                wgpuCommandEncoderCopyTextureToTexture(enc, &srcInfo, &dstInfo, &copyExtent);
            }

            WGPUCommandBufferDescriptor cmdDesc{};
            WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
            wgpuCommandEncoderRelease(enc);
            if (cmd) {
                wgpuQueueSubmit(queue_, 1, &cmd);
                wgpuCommandBufferRelease(cmd);
            }
        }

        wgpuBufferDestroy(ib);
        wgpuBufferRelease(ib);
        wgpuBufferDestroy(vb);
        wgpuBufferRelease(vb);
        return true;
    }

    void drawBakedBg(float x, float y, float w, float h, uint32_t bakedW, uint32_t bakedH, float opacity) override {
        if (!device_ || !bgTexture_ || bakedW == 0 || bakedH == 0 || w <= 0.0f || h <= 0.0f) return;
        const float maxU = static_cast<float>(std::min(bakedW, 2048u)) / 2048.0f;
        const float maxV = static_cast<float>(std::min(bakedH, 2048u)) / 2048.0f;
        const uint8_t aByte = static_cast<uint8_t>(std::clamp(opacity * 255.0f, 0.0f, 255.0f));
        const uint32_t col = (static_cast<uint32_t>(aByte) << 24) | 0x00FFFFFF;
        const uint32_t vMode = VertexMode::BgTexture | 16u;

        thread_local std::vector<Vertex2D> quad(6);
        quad[0] = { x,     y,     0.0f, 0.0f, col, vMode, {tableRoughness_, tableRelief_} };
        quad[1] = { x + w, y,     maxU, 0.0f, col, vMode, {tableRoughness_, tableRelief_} };
        quad[2] = { x + w, y + h, maxU, maxV, col, vMode, {tableRoughness_, tableRelief_} };
        quad[3] = { x,     y,     0.0f, 0.0f, col, vMode, {tableRoughness_, tableRelief_} };
        quad[4] = { x + w, y + h, maxU, maxV, col, vMode, {tableRoughness_, tableRelief_} };
        quad[5] = { x,     y + h, 0.0f, maxV, col, vMode, {tableRoughness_, tableRelief_} };
        renderBatch(quad);
    }

    void updateRgbaTexture(int x, int y, int w, int h, const uint8_t* data, int atlasW, int atlasH) override {
        if (!device_ || !queue_ || !rgbaTexture_ || !data || w <= 0 || h <= 0 || atlasW <= 0 || atlasH <= 0) return;
        if (x < 0 || y < 0 || x + w > 4096 || y + h > 4096 || w > atlasW || h > atlasH) return;

        WGPUTexelCopyTextureInfo dst{};
        dst.texture = rgbaTexture_;
        dst.mipLevel = 0;
        dst.origin = WGPUOrigin3D{ static_cast<uint32_t>(x), static_cast<uint32_t>(y), 0 };
        dst.aspect = WGPUTextureAspect_All;

        const uint32_t srcStride = static_cast<uint32_t>(atlasW) * 4u;
        const uint32_t copyRowBytes = static_cast<uint32_t>(w) * 4u;
        const uint32_t alignedBytesPerRow = (copyRowBytes + 255u) & ~255u;

        WGPUTexelCopyBufferLayout layout{};
        layout.offset = 0;
        layout.bytesPerRow = (h > 1) ? alignedBytesPerRow : copyRowBytes;
        layout.rowsPerImage = static_cast<uint32_t>(h);

        WGPUExtent3D writeSize{ static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };

        if (h == 1 || (srcStride == alignedBytesPerRow && w == atlasW)) {
            const size_t totalDataSize = static_cast<size_t>(layout.bytesPerRow) * static_cast<size_t>(h);
            wgpuQueueWriteTexture(queue_, &dst, data, totalDataSize, &layout, &writeSize);
        } else {
            const size_t totalAlignedSize = static_cast<size_t>(alignedBytesPerRow) * static_cast<size_t>(h);
            if (bgAlignedUploadBuf_.size() < totalAlignedSize) {
                bgAlignedUploadBuf_.resize(totalAlignedSize);
            }
            for (int row = 0; row < h; ++row) {
                std::memcpy(
                    bgAlignedUploadBuf_.data() + static_cast<size_t>(row) * alignedBytesPerRow,
                    data + static_cast<size_t>(row) * srcStride,
                    copyRowBytes
                );
            }
            wgpuQueueWriteTexture(queue_, &dst, bgAlignedUploadBuf_.data(), totalAlignedSize, &layout, &writeSize);
        }
        rgbaAtlasMipsDirty_ = true;
    }

    void endPass() override {
        if (isOffscreenSceneActive() && !postFxAppliedThisFrame_ && !customTargetView_) {
            applyPostFxPassInternal(true);
        }
        if (!frameDraws_.empty()) {
            flushPendingDraws(nullptr, true);
        } else if (msaaNeedsSurfaceResolve_ && msaaTextureView_ && currentBackBufferView_) {
            if (WGPUCommandEncoder encoder = ensureFrameEncoder()) {
                WGPURenderPassColorAttachment colorAttachment{};
                colorAttachment.view = msaaTextureView_;
                colorAttachment.resolveTarget = currentBackBufferView_;
                colorAttachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
                colorAttachment.loadOp = WGPULoadOp_Load;
                colorAttachment.storeOp = WGPUStoreOp_Store;
                WGPURenderPassDescriptor passDesc{};
                passDesc.colorAttachmentCount = 1;
                passDesc.colorAttachments = &colorAttachment;
                WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &passDesc);
                wgpuRenderPassEncoderEnd(pass);
                wgpuRenderPassEncoderRelease(pass);
            }
            msaaNeedsSurfaceResolve_ = false;
        }
        submitFrameEncoder();
#if !defined(__EMSCRIPTEN__)
        if (surface_ && !captureEnabled_ && currentSurfaceTexture_.texture) {
            wgpuSurfacePresent(surface_);
        }
#endif
        if (!customTargetView_ && !captureEnabled_ && currentBackBufferView_) {
            wgpuTextureViewRelease(currentBackBufferView_);
        }
        currentBackBufferView_ = nullptr;
        if (currentSurfaceTexture_.texture) {
            wgpuTextureRelease(currentSurfaceTexture_.texture);
            currentSurfaceTexture_.texture = nullptr;
        }
#if !defined(__EMSCRIPTEN__)
        if (device_) {
            wgpuDevicePoll(device_, false, nullptr);
        }
#endif
        if (instance_) {
            wgpuInstanceProcessEvents(instance_);
        }
    }

    RenderBackendType getBackendType() const noexcept override {
        return RenderBackendType::WebGPU;
    }

    void* getNativeDevice() const noexcept override {
        return static_cast<void*>(device_);
    }

    void* getNativeSurface() const noexcept override {
        return static_cast<void*>(surface_);
    }

    void setCustomRenderTargetView(void* view) override {
        customTargetView_ = static_cast<WGPUTextureView>(view);
    }

    bool enableOffscreenCapture(uint32_t width, uint32_t height) override {
#if defined(__EMSCRIPTEN__)
        (void)width; (void)height;
        return false;
#else
        if (!device_ || width == 0 || height == 0) return false;
        disableOffscreenCapture();

        WGPUTextureDescriptor desc{};
        desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
        desc.dimension = WGPUTextureDimension_2D;
        desc.size = WGPUExtent3D{ width, height, 1 };
        desc.format = surfaceFormat_;
        desc.mipLevelCount = 1;
        desc.sampleCount = 1;
        captureTexture_ = wgpuDeviceCreateTexture(device_, &desc);
        if (!captureTexture_) return false;

        WGPUTextureViewDescriptor vdesc{};
        vdesc.format = surfaceFormat_;
        vdesc.dimension = WGPUTextureViewDimension_2D;
        vdesc.baseMipLevel = 0;
        vdesc.mipLevelCount = 1;
        vdesc.baseArrayLayer = 0;
        vdesc.arrayLayerCount = 1;
        vdesc.aspect = WGPUTextureAspect_All;
        captureView_ = wgpuTextureCreateView(captureTexture_, &vdesc);
        if (!captureView_) {
            disableOffscreenCapture();
            return false;
        }

        captureStride_ = ((width * 4u) + 255u) & ~255u;
        const uint64_t bufSize = static_cast<uint64_t>(captureStride_) * static_cast<uint64_t>(height);
        WGPUBufferDescriptor bdesc{};
        bdesc.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
        bdesc.size = bufSize;
        bdesc.mappedAtCreation = false;
        captureReadbackBuf_ = wgpuDeviceCreateBuffer(device_, &bdesc);
        if (!captureReadbackBuf_) {
            disableOffscreenCapture();
            return false;
        }

        captureW_ = width;
        captureH_ = height;
        captureEnabled_ = true;
        reallocateMsaaTexture(width, height);
        return true;
#endif
    }

    void disableOffscreenCapture() override {
        captureEnabled_ = false;
        captureW_ = 0;
        captureH_ = 0;
        captureStride_ = 0;
        if (captureReadbackBuf_) {
            wgpuBufferRelease(captureReadbackBuf_);
            captureReadbackBuf_ = nullptr;
        }
        if (captureView_) {
            wgpuTextureViewRelease(captureView_);
            captureView_ = nullptr;
        }
        if (captureTexture_) {
            wgpuTextureRelease(captureTexture_);
            captureTexture_ = nullptr;
        }
    }

    bool readbackCapturedRgba(std::vector<uint8_t>& outRgba) override {
#if defined(__EMSCRIPTEN__)
        (void)outRgba;
        return false;
#else
        if (!captureEnabled_ || !device_ || !queue_ || !captureTexture_ || !captureReadbackBuf_) {
            return false;
        }
        WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device_, nullptr);
        if (!encoder) return false;
        WGPUTexelCopyTextureInfo src{};
        src.texture = captureTexture_;
        src.mipLevel = 0;
        src.origin = WGPUOrigin3D{0, 0, 0};
        src.aspect = WGPUTextureAspect_All;

        WGPUTexelCopyBufferInfo dst{};
        dst.buffer = captureReadbackBuf_;
        dst.layout.offset = 0;
        dst.layout.bytesPerRow = captureStride_;
        dst.layout.rowsPerImage = captureH_;

        WGPUExtent3D copySize{captureW_, captureH_, 1};
        wgpuCommandEncoderCopyTextureToBuffer(encoder, &src, &dst, &copySize);
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(encoder, nullptr);
        wgpuCommandEncoderRelease(encoder);
        if (!cmd) return false;
        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);

        struct MapState {
            bool done{false};
            WGPUMapAsyncStatus status{};
        } mapState;

        WGPUBufferMapCallbackInfo cbInfo = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        cbInfo.mode = WGPUCallbackMode_AllowSpontaneous;
        cbInfo.userdata1 = &mapState;
        cbInfo.callback = [](WGPUMapAsyncStatus status, WGPUStringView /*msg*/, void* u1, void* /*u2*/) {
            auto* st = static_cast<MapState*>(u1);
            if (st) {
                st->status = status;
                st->done = true;
            }
        };

        const size_t totalBytes = static_cast<size_t>(captureStride_) * static_cast<size_t>(captureH_);
        wgpuBufferMapAsync(captureReadbackBuf_, WGPUMapMode_Read, 0, totalBytes, cbInfo);
        while (!mapState.done) {
            wgpuDevicePoll(device_, true, nullptr);
        }
        if (mapState.status != WGPUMapAsyncStatus_Success) {
            return false;
        }

        const uint8_t* mapped = static_cast<const uint8_t*>(wgpuBufferGetConstMappedRange(captureReadbackBuf_, 0, totalBytes));
        if (!mapped) {
            wgpuBufferUnmap(captureReadbackBuf_);
            return false;
        }

        outRgba.resize(static_cast<size_t>(captureW_) * static_cast<size_t>(captureH_) * 4u);
        const bool isBgra = (surfaceFormat_ == WGPUTextureFormat_BGRA8Unorm ||
                             surfaceFormat_ == WGPUTextureFormat_BGRA8UnormSrgb);
        const size_t rowBytes = static_cast<size_t>(captureW_) * 4u;
        for (uint32_t y = 0; y < captureH_; ++y) {
            const uint8_t* srcRow = mapped + static_cast<size_t>(y) * captureStride_;
            uint8_t* dstRow = outRgba.data() + static_cast<size_t>(y) * rowBytes;
            if (!isBgra) {
                std::memcpy(dstRow, srcRow, rowBytes);
            } else {
                for (uint32_t x = 0; x < captureW_; ++x) {
                    dstRow[x * 4 + 0] = srcRow[x * 4 + 2];
                    dstRow[x * 4 + 1] = srcRow[x * 4 + 1];
                    dstRow[x * 4 + 2] = srcRow[x * 4 + 0];
                    dstRow[x * 4 + 3] = 255;
                }
            }
        }
        wgpuBufferUnmap(captureReadbackBuf_);
        return true;
#endif
    }

    bool readbackCapturedNative(std::vector<uint8_t>& outPixels, bool& outIsBgra) override {
#if defined(__EMSCRIPTEN__)
        (void)outPixels; (void)outIsBgra;
        return false;
#else
        if (!captureEnabled_ || !device_ || !queue_ || !captureTexture_ || !captureReadbackBuf_) {
            return false;
        }
        WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device_, nullptr);
        if (!encoder) return false;
        WGPUTexelCopyTextureInfo src{};
        src.texture = captureTexture_;
        src.mipLevel = 0;
        src.origin = WGPUOrigin3D{0, 0, 0};
        src.aspect = WGPUTextureAspect_All;

        WGPUTexelCopyBufferInfo dst{};
        dst.buffer = captureReadbackBuf_;
        dst.layout.offset = 0;
        dst.layout.bytesPerRow = captureStride_;
        dst.layout.rowsPerImage = captureH_;

        WGPUExtent3D copySize{captureW_, captureH_, 1};
        wgpuCommandEncoderCopyTextureToBuffer(encoder, &src, &dst, &copySize);
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(encoder, nullptr);
        wgpuCommandEncoderRelease(encoder);
        if (!cmd) return false;
        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);

        struct MapState {
            bool done{false};
            WGPUMapAsyncStatus status{};
        } mapState;

        WGPUBufferMapCallbackInfo cbInfo = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        cbInfo.mode = WGPUCallbackMode_AllowSpontaneous;
        cbInfo.userdata1 = &mapState;
        cbInfo.callback = [](WGPUMapAsyncStatus status, WGPUStringView /*msg*/, void* u1, void* /*u2*/) {
            auto* st = static_cast<MapState*>(u1);
            if (st) {
                st->status = status;
                st->done = true;
            }
        };

        const size_t totalBytes = static_cast<size_t>(captureStride_) * static_cast<size_t>(captureH_);
        wgpuBufferMapAsync(captureReadbackBuf_, WGPUMapMode_Read, 0, totalBytes, cbInfo);
        while (!mapState.done) {
            wgpuDevicePoll(device_, true, nullptr);
        }
        if (mapState.status != WGPUMapAsyncStatus_Success) {
            return false;
        }

        const uint8_t* mapped = static_cast<const uint8_t*>(wgpuBufferGetConstMappedRange(captureReadbackBuf_, 0, totalBytes));
        if (!mapped) {
            wgpuBufferUnmap(captureReadbackBuf_);
            return false;
        }

        outIsBgra = (surfaceFormat_ == WGPUTextureFormat_BGRA8Unorm ||
                     surfaceFormat_ == WGPUTextureFormat_BGRA8UnormSrgb);
        const size_t rowBytes = static_cast<size_t>(captureW_) * 4u;
        outPixels.resize(rowBytes * static_cast<size_t>(captureH_));
        if (captureStride_ == rowBytes) {
            std::memcpy(outPixels.data(), mapped, outPixels.size());
        } else {
            for (uint32_t y = 0; y < captureH_; ++y) {
                std::memcpy(outPixels.data() + static_cast<size_t>(y) * rowBytes,
                            mapped + static_cast<size_t>(y) * captureStride_,
                            rowBytes);
            }
        }
        wgpuBufferUnmap(captureReadbackBuf_);
        return true;
#endif
    }

    bool setPostFxShader(const std::string& wgslSource) override {
        if (!device_) return false;
        if (postFxPipeline_ &&
            ((wgslSource.data() == cachedPostFxPtr_ && wgslSource.size() == cachedPostFxLen_) ||
             wgslSource == cachedPostFxWgsl_)) {
            return true;
        }
        if (postFxPipeline_) {
            wgpuRenderPipelineRelease(postFxPipeline_);
            postFxPipeline_ = nullptr;
        }
        if (postFxPipeline4x_) {
            wgpuRenderPipelineRelease(postFxPipeline4x_);
            postFxPipeline4x_ = nullptr;
        }
        cachedPostFxWgsl_.clear();
        cachedPostFxPtr_ = nullptr;
        cachedPostFxLen_ = 0;
        if (wgslSource.empty()) return true;

        ensurePostFxResources();
        if (!postFxPipelineLayout_) return false;

        WGPUShaderSourceWGSL wgslDesc{};
        wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
        wgslDesc.code = makeWgpuStringView(wgslSource.c_str());

        WGPUShaderModuleDescriptor smDesc{};
        smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
        WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
        if (!sm) return false;

        WGPUColorTargetState colorTarget{};
        colorTarget.format = surfaceFormat_;
        colorTarget.blend = nullptr;
        colorTarget.writeMask = WGPUColorWriteMask_All;

        WGPUFragmentState fragState{};
        fragState.module = sm;
        fragState.entryPoint = makeWgpuStringView("fs_main");
        fragState.targetCount = 1;
        fragState.targets = &colorTarget;

        WGPURenderPipelineDescriptor pipeDesc{};
        pipeDesc.layout = postFxPipelineLayout_;
        pipeDesc.vertex.module = sm;
        pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
        pipeDesc.vertex.bufferCount = 0;
        pipeDesc.vertex.buffers = nullptr;
        pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
        pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
        pipeDesc.primitive.cullMode = WGPUCullMode_None;
        pipeDesc.multisample.count = 1;
        pipeDesc.multisample.mask = 0xFFFFFFFF;
        pipeDesc.fragment = &fragState;

        postFxPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
        wgpuShaderModuleRelease(sm);

        if (postFxPipeline_) {
            cachedPostFxWgsl_ = wgslSource;
            cachedPostFxPtr_ = wgslSource.data();
            cachedPostFxLen_ = wgslSource.size();
            return true;
        }
        return false;
    }

    void setPostFxParams(float intensity, float u0, float u1, float u2, float u3, float param1, float param2) override {
        postFxIntensity_ = intensity;
        postFxU_[0] = u0;
        postFxU_[1] = u1;
        postFxU_[2] = u2;
        postFxU_[3] = u3;
        postFxParam1_ = param1;
        postFxParam2_ = param2;
    }

    void setPostFxActive(bool active) override {
        postFxActive_ = active;
    }

    void setInternalMaxResolution(uint32_t maxW, uint32_t maxH) override {
        maxRenderW_ = maxW;
        maxRenderH_ = maxH;
    }

    void setPixelArtMode(bool enabled) override {
        pixelArtMode_ = enabled;
    }

    bool isLowCapabilityHardware() const override {
        return lowCapabilityHardware_;
    }

    void getActiveTargetScale(float& outScaleX, float& outScaleY) const override {
        outScaleX = 1.0f;
        outScaleY = 1.0f;
        if (width_ == 0 || height_ == 0) return;
        if (isOffscreenSceneActive() && !postFxAppliedThisFrame_ && !customTargetView_) {
            uint32_t targetW = width_;
            uint32_t targetH = height_;
            computeSceneSize(targetW, targetH);
            outScaleX = static_cast<float>(targetW) / static_cast<float>(width_);
            outScaleY = static_cast<float>(targetH) / static_cast<float>(height_);
        }
    }

    void applyPostFxPass() override {
        applyPostFxPassInternal(false);
    }

    void applyPostFxPassInternal(bool isFinalPass) {
        if (!device_ || !queue_ || !isOffscreenSceneActive() ||
            postFxAppliedThisFrame_ || customTargetView_ || !postFxSceneView_) {
            return;
        }
        ensurePostFxResources();
        WGPURenderPipeline activePipeline1x = nullptr;
        WGPURenderPipeline activePipeline4x = nullptr;
        if (postFxActive_ && postFxPipeline_) {
            activePipeline1x = postFxPipeline_;
            activePipeline4x = postFxPipeline4x_;
        } else if (pixelArtMode_ && sharpBilinearPostFxPipeline_) {
            activePipeline1x = sharpBilinearPostFxPipeline_;
            activePipeline4x = sharpBilinearPostFxPipeline4x_;
        } else {
            activePipeline1x = passthroughPostFxPipeline_;
            activePipeline4x = passthroughPostFxPipeline4x_;
        }
        const bool renderToMsaa = (!isFinalPass && sampleCount_ > 1 && msaaTextureView_ != nullptr && activePipeline4x != nullptr);
        WGPURenderPipeline activePipeline = renderToMsaa ? activePipeline4x : activePipeline1x;
        if (!activePipeline || !postFxBindGroup_) return;

        if (!currentBackBufferView_) {
            if (captureEnabled_ && captureView_) {
                currentBackBufferView_ = captureView_;
            } else {
                if (!acquireSurfaceTexture()) return;
            }
        }

        struct PostFxUniforms {
            float u0, u1, u2, u3;
            float intensity, param1, param2, time;
            float width, height, texelX, texelY;
        } ubo{};
        const uint32_t fxW = (postFxSceneW_ > 0) ? postFxSceneW_ : width_;
        const uint32_t fxH = (postFxSceneH_ > 0) ? postFxSceneH_ : height_;
        ubo.u0 = postFxU_[0];
        ubo.u1 = postFxU_[1];
        ubo.u2 = postFxU_[2];
        ubo.u3 = postFxU_[3];
        ubo.intensity = postFxIntensity_;
        ubo.param1 = postFxParam1_;
        ubo.param2 = postFxParam2_;
        ubo.time = shaderTime_;
        ubo.width = static_cast<float>(fxW);
        ubo.height = static_cast<float>(fxH);
        ubo.texelX = (fxW > 0) ? (1.0f / static_cast<float>(fxW)) : 0.0f;
        ubo.texelY = (fxH > 0) ? (1.0f / static_cast<float>(fxH)) : 0.0f;
        wgpuQueueWriteBuffer(queue_, postFxUniformBuffer_, 0, &ubo, sizeof(ubo));

        WGPUCommandEncoder encoder = ensureFrameEncoder();
        if (!encoder) return;

        if (!frameDraws_.empty()) {
            flushPendingDraws(encoder, true);
        } else if (msaaNeedsPostFxResolve_) {
            const bool scaledScenePass = (postFxSceneW_ > 0 && postFxSceneH_ > 0 &&
                                          (postFxSceneW_ != width_ || postFxSceneH_ != height_));
            WGPUTextureView activeMsaaView = scaledScenePass ? postFxMsaaTextureView_ : msaaTextureView_;
            if (activeMsaaView && postFxSceneView_) {
                WGPURenderPassColorAttachment resolveAtt{};
                resolveAtt.view = activeMsaaView;
                resolveAtt.resolveTarget = postFxSceneView_;
                resolveAtt.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
                resolveAtt.loadOp = WGPULoadOp_Load;
                resolveAtt.storeOp = WGPUStoreOp_Store;
                WGPURenderPassDescriptor resolveDesc{};
                resolveDesc.colorAttachmentCount = 1;
                resolveDesc.colorAttachments = &resolveAtt;
                WGPURenderPassEncoder resolvePass = wgpuCommandEncoderBeginRenderPass(encoder, &resolveDesc);
                if (resolvePass) {
                    wgpuRenderPassEncoderEnd(resolvePass);
                    wgpuRenderPassEncoderRelease(resolvePass);
                }
            }
            msaaNeedsPostFxResolve_ = false;
        }

        WGPURenderPassColorAttachment colorAttachment{};
        colorAttachment.view = renderToMsaa ? msaaTextureView_ : currentBackBufferView_;
        colorAttachment.resolveTarget = nullptr;
        colorAttachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        colorAttachment.loadOp = WGPULoadOp_Clear;
        colorAttachment.storeOp = WGPUStoreOp_Store;
        colorAttachment.clearValue = WGPUColor{0.0, 0.0, 0.0, 1.0};

        WGPURenderPassDescriptor passDesc{};
        passDesc.colorAttachmentCount = 1;
        passDesc.colorAttachments = &colorAttachment;

        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &passDesc);
        wgpuRenderPassEncoderSetPipeline(pass, activePipeline);
        wgpuRenderPassEncoderSetBindGroup(pass, 0, postFxBindGroup_, 0, nullptr);
        wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);

        postFxAppliedThisFrame_ = true;
        postFxRenderedToMsaa_ = renderToMsaa;
        if (renderToMsaa) {
            msaaNeedsSurfaceResolve_ = true;
        }
        isFirstBatchOfFrame_ = false;
    }

    void setGlobalLight(const LightSource2D& light,
                        float colR, float colG, float colB,
                        float ambR, float ambG, float ambB,
                        float sceneDarkness, float lightStrength) override {
        globalLight_ = light;
        lightColor_[0] = colR;
        lightColor_[1] = colG;
        lightColor_[2] = colB;
        lightColor_[3] = lightStrength;
        ambientLight_[0] = ambR;
        ambientLight_[1] = ambG;
        ambientLight_[2] = ambB;
        ambientLight_[3] = sceneDarkness;
        uniformsDirty_ = true;
    }

    void setAccentLights(const AccentLight2D* lights, uint32_t count) override {
        const uint32_t clamped = lights ? std::min(count, kMaxAccentLights) : 0u;
        accentMeta_[0] = static_cast<float>(clamped);
        accentMeta_[1] = 0.0f;
        accentMeta_[2] = 0.0f;
        accentMeta_[3] = 0.0f;
        for (uint32_t i = 0; i < kMaxAccentLights; ++i) {
            if (i < clamped && lights[i].radius > 1.0f && lights[i].intensity > 0.001f) {
                const float invR2 = 1.0f / (lights[i].radius * lights[i].radius);
                accentPosRadius_[i][0] = lights[i].x;
                accentPosRadius_[i][1] = lights[i].y;
                accentPosRadius_[i][2] = lights[i].z;
                accentPosRadius_[i][3] = invR2;
                accentColorPower_[i][0] = lights[i].r;
                accentColorPower_[i][1] = lights[i].g;
                accentColorPower_[i][2] = lights[i].b;
                accentColorPower_[i][3] = lights[i].intensity;
                accentSpotParams_[i][0] = lights[i].spotDirX;
                accentSpotParams_[i][1] = lights[i].spotDirY;
                accentSpotParams_[i][2] = lights[i].spotCosOuter;
                accentSpotParams_[i][3] = lights[i].spotCosInner;
            } else {
                for (int c = 0; c < 4; ++c) {
                    accentPosRadius_[i][c] = 0.0f;
                    accentColorPower_[i][c] = 0.0f;
                    accentSpotParams_[i][c] = 0.0f;
                }
            }
        }
        uniformsDirty_ = true;
    }

    void setSceneAtmosphere(uint8_t goboType, float goboSoftness,
                            float dustMotesIntensity,
                            float steadyX, float steadyY,
                            float steadyZ, uint8_t lightAngle,
                            float cloudOpacity = 0.0f,
                            float rainIntensity = 0.0f,
                            float cardWidthPx = 96.0f,
                            float snowIntensity = 0.0f,
                            float goboOffsetX = 0.0f,
                            float goboOffsetY = 0.0f,
                            float goboScale = 1.0f,
                            float goboRotationDeg = 0.0f) override {
        sceneAtmosphere_[0] = static_cast<float>(goboType);
        sceneAtmosphere_[1] = goboSoftness;
        sceneAtmosphere_[2] = std::clamp(rainIntensity, 0.0f, 1.0f);
        sceneAtmosphere_[3] = dustMotesIntensity;
        steadyLight_[0] = steadyX;
        steadyLight_[1] = steadyY;
        steadyLight_[2] = steadyZ;
        steadyLight_[3] = static_cast<float>(lightAngle);
        cloudParams_[0] = cloudOpacity;
        cloudParams_[1] = std::clamp(cardWidthPx > 8.0f ? cardWidthPx : 96.0f, 24.0f, 512.0f);
        cloudParams_[2] = std::clamp(snowIntensity, 0.0f, 1.0f);
        goboTransform_[0] = std::clamp(goboOffsetX, -0.75f, 0.75f);
        goboTransform_[1] = std::clamp(goboOffsetY, -0.75f, 0.75f);
        goboTransform_[2] = std::clamp(goboScale, 0.40f, 2.50f);
        goboTransform_[3] = std::clamp(goboRotationDeg, -180.0f, 180.0f) * (3.14159265f / 180.0f);
        uniformsDirty_ = true;
    }

    void setTableOverlay(uint8_t pattern, float opacity, uint8_t finish,
                         float offsetX = 0.0f, float offsetY = 0.0f,
                         float scale = 1.0f, float rotationDeg = 0.0f,
                         float surfaceBlend = 0.65f,
                         float blur = 0.25f) override {
        tableOverlayParams_[0] = static_cast<float>(pattern);
        tableOverlayParams_[1] = std::clamp(opacity, 0.0f, 1.0f);
        tableOverlayParams_[2] = static_cast<float>(finish);
        tableOverlayParams_[3] = std::clamp(surfaceBlend, 0.0f, 1.0f);
        tableOverlayTransform_[0] = std::clamp(offsetX, -0.75f, 0.75f);
        tableOverlayTransform_[1] = std::clamp(offsetY, -0.75f, 0.75f);
        tableOverlayTransform_[2] = std::clamp(scale, 0.40f, 2.50f);
        tableOverlayTransform_[3] = std::clamp(rotationDeg, -180.0f, 180.0f) * (3.14159265f / 180.0f);
        tableOverlayExtra_[0] = std::clamp(blur, 0.0f, 1.0f);
        tableOverlayExtra_[1] = 0.0f;
        tableOverlayExtra_[2] = 0.0f;
        tableOverlayExtra_[3] = 0.0f;
        uniformsDirty_ = true;
    }

    void setShaderTime(float timeSeconds) override {
        shaderTime_ = timeSeconds;
        uniformsDirty_ = true;
    }

    void setGoboMotion(float phase, float speed, float mode = 0.0f, float tunnel = 0.0f) override {
        goboMotion_[0] = phase;
        goboMotion_[1] = speed;
        goboMotion_[2] = std::clamp(mode, 0.0f, 2.0f);
        goboMotion_[3] = std::clamp(tunnel, 0.0f, 1.0f);
        uniformsDirty_ = true;
    }

    void setCameraTransform(float invZoom, float focusX, float focusY, float active) override {
        cameraTransform_[0] = invZoom;
        cameraTransform_[1] = focusX;
        cameraTransform_[2] = focusY;
        cameraTransform_[3] = active;
        uniformsDirty_ = true;
    }

    void setTableSurfaceMaterial(float roughness, float reliefStrength = 1.6f) override {
        tableRoughness_ = std::clamp(roughness, 0.04f, 1.0f);
        tableRelief_ = std::max(0.0f, reliefStrength);
    }

    void invalidateBgTexture() override {
        lastBgRgba_ = nullptr;
    }

private:
    void initShadersAndPipeline() {
        static const std::string wgslSource = std::string(R"(
            struct Uniforms {
                viewport: vec2<f32>,
                gamma: f32,
                time: f32,
                lightPos: vec3<f32>,
                lightIntensity: f32,
                lightColor: vec4<f32>,
                ambientLight: vec4<f32>,
                sceneAtmosphere: vec4<f32>,
                steadyLight: vec4<f32>,
                cameraTransform: vec4<f32>,
                cloudParams: vec4<f32>,
                goboTransform: vec4<f32>,
                tableOverlayParams: vec4<f32>,
                tableOverlayTransform: vec4<f32>,
                tableOverlayExtra: vec4<f32>,
                goboMotion: vec4<f32>,
                accentMeta: vec4<f32>,
                accentPosRadius: array<vec4<f32>, 6>,
                accentColorPower: array<vec4<f32>, 6>,
                accentSpotParams: array<vec4<f32>, 6>,
            };
            )") + R"(
            fn ov_mod(a: f32, b: f32) -> f32 {
                return a - b * floor(a / max(b, 0.00001));
            }

            fn ov_aa(dist: f32, lw: f32, blurAmt: f32) -> f32 {
                let sharp = 1.0 - smoothstep(lw * 0.45, lw * 1.35, abs(dist));
                if (blurAmt <= 0.005) { return sharp; }
                let sigma = lw * (1.1 + blurAmt * 9.5);
                let gauss = exp(-0.5 * (dist * dist) / max(sigma * sigma, 0.00000001));
                let soft = gauss / (1.0 + blurAmt * 0.35);
                return mix(sharp, soft, smoothstep(0.0, 0.18, blurAmt));
            }

            fn ov_blend_overlay(base: vec3<f32>, blend: vec3<f32>) -> vec3<f32> {
                let lo = 2.0 * base * blend;
                let hi = vec3<f32>(1.0) - 2.0 * (vec3<f32>(1.0) - base) * (vec3<f32>(1.0) - blend);
                return vec3<f32>(
                    select(hi.r, lo.r, base.r < 0.5),
                    select(hi.g, lo.g, base.g < 0.5),
                    select(hi.b, lo.b, base.b < 0.5)
                );
            }

            fn ov_gear(x: f32, y: f32, r_in: f32, teeth_in: f32, spokes_in: f32, rot: f32, lw_in: f32, bAmt: f32) -> f32 {
                let r = max(r_in, 0.005);
                let lw = max(lw_in, 0.0004);
                let pad = lw * (2.5 + bAmt * 26.0);
                let d = length(vec2<f32>(x, y));
                if (d > r * 1.14 + pad) { return 0.0; }
                let a = atan2(y, x) - rot;
                let tN = max(floor(teeth_in + 0.5), 4.0);
                let twRaw = cos(a * tN) * 2.4;
                let tw = clamp(twRaw, -1.0, 1.0);
                let rRoot = r * 0.89;
                let rTip = r * 1.04;
                let rTooth = mix(rRoot, rTip, 0.5 + 0.5 * tw);
                let flankGrad = select(1.0, 1.0 + abs(sin(a * tN)) * 0.65, abs(twRaw) < 1.0);
                var ink = ov_aa((d - rTooth) / flankGrad, lw, bAmt);
                ink = max(ink, ov_aa(d - r * 0.77, lw, bAmt));
                ink = max(ink, ov_aa(d - r * 0.71, lw * 0.85, bAmt) * 0.75);
                ink = max(ink, ov_aa(d - r * 0.24, lw, bAmt));
                ink = max(ink, ov_aa(d - r * 0.09, lw * 0.85, bAmt) * 0.85);
                let dash = smoothstep(-0.1, 0.2, sin(a * tN * 2.0));
                ink = max(ink, ov_aa(d - rRoot, lw * 0.75, bAmt) * dash * 0.45);
                let sN = floor(spokes_in + 0.5);
                if (sN >= 1.0 && d >= r * 0.20 - pad && d <= r * 0.75 + pad) {
                    let seg = 6.2831853 / sN;
                    let da = abs(ov_mod(a + seg * 0.5, seg) - seg * 0.5);
                    let pPerp = d * sin(min(da, 1.5707963));
                    let tRad = clamp((d - r * 0.24) / max(r * 0.47, 0.00001), 0.0, 1.0);
                    let spokeHw = r * (0.062 - 0.020 * tRad);
                    let spokeMask = smoothstep(r * 0.23 - pad * 0.3, r * 0.25 + pad * 0.2, d) * (1.0 - smoothstep(r * 0.70 - pad * 0.2, r * 0.72 + pad * 0.3, d));
                    ink = max(ink, ov_aa(pPerp - spokeHw, lw * 0.9, bAmt) * spokeMask * 0.9);
                }
                return clamp(ink, 0.0, 1.0);
            }

            fn ov_ring(x: f32, y: f32, r_in: f32, ticks_in: f32, band_w_in: f32, lw_in: f32, bAmt: f32) -> f32 {
                let r = max(r_in, 0.005);
                let bw = max(band_w_in, 0.001);
                let lw = max(lw_in, 0.0004);
                let pad = lw * (3.0 + bAmt * 26.0);
                let d = length(vec2<f32>(x, y));
                if (abs(d - r) > bw * 0.85 + pad) { return 0.0; }
                let rOut = r + bw * 0.5;
                let rInner = max(0.001, r - bw * 0.5);
                var ink = max(ov_aa(d - rOut, lw, bAmt), ov_aa(d - rInner, lw, bAmt));
                let tN = floor(ticks_in + 0.5);
                if (tN >= 1.0 && d >= rInner - pad && d <= rOut + pad) {
                    let a = atan2(y, x);
                    let seg = 6.2831853 / tN;
                    let da = abs(ov_mod(a + seg * 0.5, seg) - seg * 0.5);
                    let pPerp = d * sin(min(da, 1.5707963));
                    let bandMask = smoothstep(rInner - lw * 0.5 - pad * 0.2, rInner + lw * 0.5, d) *
                                   (1.0 - smoothstep(rOut - lw * 0.5, rOut + lw * 0.5 + pad * 0.2, d));
                    ink = max(ink, ov_aa(pPerp, lw * 0.8, bAmt) * bandMask * 0.8);
                }
                return clamp(ink, 0.0, 1.0);
            }

            fn ov_compass(x: f32, y: f32, r_in: f32, points_in: f32, rot: f32, lw_in: f32, bAmt: f32) -> f32 {
                let r = max(r_in, 0.005);
                let lw = max(lw_in, 0.0004);
                let pad = lw * (3.0 + bAmt * 26.0);
                let d = length(vec2<f32>(x, y));
                if (d > r + pad) { return 0.0; }
                let n = max(floor(points_in + 0.5), 3.0);
                let seg = 6.2831853 / n;
                let a = atan2(y, x) - rot;
                let da = abs(ov_mod(a + seg * 0.5, seg) - seg * 0.5);
                let lx = d * cos(da);
                let ly = d * sin(da);
                let bx = r * 0.18 * cos(seg * 0.5);
                let by = r * 0.18 * sin(seg * 0.5);
                let ex = bx - r;
                let ey = by;
                let px = lx - r;
                let py = ly;
                let h = clamp((px * ex + py * ey) / max(ex * ex + ey * ey, 0.0000001), 0.0, 1.0);
                let distEdge = length(vec2<f32>(px - ex * h, py - ey * h));
                let spineMask = 1.0 - smoothstep(r - lw, r + lw + pad * 0.2, lx);
                let distSpine = select(d, ly, lx >= 0.0);
                return clamp(max(ov_aa(distEdge, lw, bAmt), ov_aa(distSpine, lw * 0.8, bAmt) * spineMask * 0.72), 0.0, 1.0);
            }

            fn ov_rays(x: f32, y: f32, r_inner: f32, r_outer: f32, count_in: f32, rot: f32, lw_in: f32, bAmt: f32) -> f32 {
                let lw = max(lw_in, 0.0004);
                let pad = lw * (2.0 + bAmt * 24.0);
                let d = length(vec2<f32>(x, y));
                if (d < r_inner - pad || d > r_outer + pad) { return 0.0; }
                let n = max(floor(count_in + 0.5), 1.0);
                let seg = 6.2831853 / n;
                let a = atan2(y, x) - rot;
                let da = abs(ov_mod(a + seg * 0.5, seg) - seg * 0.5);
                let pPerp = d * sin(min(da, 1.5707963));
                let radMask = smoothstep(r_inner - lw - pad * 0.2, r_inner + lw, d) * (1.0 - smoothstep(r_outer - lw, r_outer + lw + pad * 0.2, d));
                return clamp(ov_aa(pPerp, lw, bAmt) * radMask, 0.0, 1.0);
            }

            fn ov_clock_hand(nx: f32, ny: f32, angleRad: f32, len: f32, tailLen: f32, baseW: f32, ringPos: f32, ringR: f32, lw: f32, bAmt: f32) -> f32 {
                let sa = sin(angleRad);
                let ca = cos(angleRad);
                let along = nx * sa - ny * ca;
                let perp = abs(nx * ca + ny * sa);
                let pad = lw * (2.5 + bAmt * 22.0);
                if (along < -tailLen - pad || along > len + pad || perp > max(baseW, ringR) + pad) { return 0.0; }

                var ink: f32 = 0.0;
                if (along >= -pad && along <= len + pad) {
                    let t = clamp(along / max(len, 0.001), 0.0, 1.0);
                    let hw = baseW * (1.0 - t * 0.92);
                    let endMask = smoothstep(-lw - pad * 0.2, lw, along) * (1.0 - smoothstep(len - lw, len + lw + pad * 0.2, along));
                    ink = max(ink, ov_aa(perp - hw, lw, bAmt) * endMask);
                    ink = max(ink, ov_aa(perp, lw * 0.85, bAmt) * endMask * 0.78);
                }
                if (tailLen > 0.005 && along >= -tailLen - pad && along <= pad) {
                    let tMask = smoothstep(-tailLen - lw - pad * 0.2, -tailLen + lw, along) * (1.0 - smoothstep(-lw, lw + pad * 0.2, along));
                    ink = max(ink, ov_aa(perp - baseW * 0.45, lw * 0.9, bAmt) * tMask * 0.90);
                    ink = max(ink, ov_aa(length(vec2<f32>(along + tailLen, perp)) - baseW * 1.1, lw * 0.85, bAmt) * 0.85);
                }
                if (ringR > 0.004) {
                    let dRing = length(vec2<f32>(along - ringPos, perp)) - ringR;
                    ink = max(ink, ov_aa(dRing, lw, bAmt));
                }
                return clamp(ink, 0.0, 1.0);
            }

            fn evalTableOverlayMask(boardPos: vec2<f32>, dispOffset: vec2<f32>, blurAmt: f32) -> f32 {
                let pat = i32(round(uniforms.tableOverlayParams.x));
                if (pat <= 0) { return 0.0; }
                let vpW = max(uniforms.viewport.x, 1.0);
                let vpH = max(uniforms.viewport.y, 1.0);
                let aspect = vpH / vpW;
                let invZoom = select(1.0, uniforms.cameraTransform.x, uniforms.cameraTransform.w >= 0.5);
                let baseNx = (boardPos.x / vpW) * 2.0 - 1.0;
                let baseNy = ((boardPos.y / vpH) * 2.0 - 1.0) * aspect;

                let offX = uniforms.tableOverlayTransform.x;
                let offY = uniforms.tableOverlayTransform.y * aspect;
                let sc = max(uniforms.tableOverlayTransform.z, 0.25);
                let rot = uniforms.tableOverlayTransform.w;
                let cr = cos(-rot);
                let sr = sin(-rot);
                let dx = (baseNx + dispOffset.x - offX) / sc;
                let dy = (baseNy + dispOffset.y - offY) / sc;
                let nx = dx * cr - dy * sr;
                let ny = dx * sr + dy * cr;

                let lw = max((2.1 * invZoom) / (vpW * sc), 0.0010);
                let lwF = lw * 0.78;
                let bAmt = clamp(blurAmt, 0.0, 1.45);
                let tSlow = select(0.0, uniforms.time * 0.055, pat == 2);

                var diag: f32 = 0.0;
                if (pat == 1 || pat == 2 || pat == 3) {
                    diag = max(diag, ov_ring(nx, ny, 0.195, 36.0, 0.018, lw, bAmt));
                    diag = max(diag, ov_ring(nx, ny, 0.315, 0.0, 0.012, lwF, bAmt) * 0.82);
                    diag = max(diag, ov_ring(nx, ny, 0.430, 72.0, 0.016, lw, bAmt) * 0.90);
                    let dc = length(vec2<f32>(nx, ny));
                    diag = max(diag, ov_aa(dc - 0.64, lwF, bAmt) * 0.56);
                    diag = max(diag, ov_aa(dc - 0.88, lwF, bAmt) * 0.42);
                    diag = max(diag, ov_rays(nx, ny, 0.195, 1.45, 16.0, tSlow * 0.12, lwF, bAmt) * 0.45);
                    diag = max(diag, ov_rays(nx, ny, 0.04, 1.50, 4.0, 0.0, lw, bAmt) * 0.60);
                    diag = max(diag, ov_compass(nx, ny, 0.235, 4.0, 0.0, lw, bAmt));
                    diag = max(diag, ov_compass(nx, ny, 0.135, 4.0, 0.785398 - tSlow * 0.25, lwF, bAmt) * 0.68);
                    diag = max(diag, ov_ring(nx, ny + 0.315, 0.022, 0.0, 0.008, lwF, bAmt));
                    diag = max(diag, ov_ring(nx, ny - 0.315, 0.022, 0.0, 0.008, lwF, bAmt));
                    diag = max(diag, ov_ring(nx + 0.640, ny, 0.046, 0.0, 0.007, lwF, bAmt) * 0.68);
                    diag = max(diag, ov_ring(nx - 0.640, ny, 0.046, 0.0, 0.007, lwF, bAmt) * 0.68);
                }
                if (pat == 1 || pat == 2) {
                    diag = max(diag, ov_gear(nx - 0.285, ny + 0.245, 0.102, 28.0, 6.0, 0.22 + tSlow, lw, bAmt) * 0.92);
                    diag = max(diag, ov_gear(nx - 0.405, ny - 0.015, 0.112, 32.0, 5.0, 0.51 - tSlow * 0.875, lw, bAmt) * 0.90);
                    diag = max(diag, ov_gear(nx - 0.245, ny - 0.225, 0.072, 20.0, 4.0, 0.15 + tSlow * 1.40, lw, bAmt) * 0.78);
                    diag = max(diag, ov_gear(nx + 0.265, ny - 0.010, 0.084, 24.0, 5.0, 0.38 - tSlow * 1.16, lw, bAmt) * 0.85);
                    diag = max(diag, ov_gear(nx + 0.335, ny - 0.305, 0.080, 22.0, 6.0, 0.12 + tSlow * 1.27, lw, bAmt) * 0.82);
                    diag = max(diag, ov_gear(nx + 0.495, ny - 0.265, 0.068, 20.0, 4.0, 0.64 - tSlow * 1.40, lw, bAmt) * 0.74);
                    diag = max(diag, ov_gear(nx + 0.175, ny + 0.165, 0.046, 14.0, 4.0, 0.30 - tSlow * 2.00, lwF, bAmt) * 0.75);
                } else if (pat == 4) {
                    diag = max(diag, ov_gear(nx - 0.62, ny - 0.36, 0.24, 36.0, 6.0, 0.18 + tSlow, lw, bAmt) * 0.94);
                    diag = max(diag, ov_gear(nx - 0.36, ny - 0.44, 0.13, 22.0, 5.0, 0.45 - tSlow * 1.6, lw, bAmt) * 0.86);
                    diag = max(diag, ov_gear(nx - 0.72, ny - 0.06, 0.11, 18.0, 4.0, 0.30 - tSlow * 1.8, lwF, bAmt) * 0.80);
                    diag = max(diag, ov_gear(nx + 0.66, ny + 0.38, 0.21, 32.0, 6.0, 0.60 - tSlow, lw, bAmt) * 0.90);
                    diag = max(diag, ov_gear(nx + 0.42, ny + 0.44, 0.115, 20.0, 5.0, 0.12 + tSlow * 1.6, lwF, bAmt) * 0.82);
                    diag = max(diag, ov_ring(nx - 0.62, ny - 0.36, 0.36, 48.0, 0.014, lwF, bAmt) * 0.55);
                    diag = max(diag, ov_ring(nx + 0.66, ny + 0.38, 0.32, 36.0, 0.014, lwF, bAmt) * 0.50);
                } else if (pat == 5) {
                    // Realistic Living Steampunk Chronometer synced to real local system time
                    let tSec = uniforms.tableOverlayExtra.y;
                    let secRaw = ov_mod(tSec, 60.0);
                    let secStep = floor(secRaw) + smoothstep(0.0, 0.075, fract(secRaw));
                    let secAng = (secStep / 60.0) * 6.2831853;
                    let minAng = (ov_mod(tSec / 60.0, 60.0) / 60.0) * 6.2831853;
                    let hrAng  = (ov_mod(tSec / 3600.0, 12.0) / 12.0) * 6.2831853;

                    // Outer engraved bezel, 60-minute railroad track, and 12 bold hour markers
                    diag = max(diag, ov_ring(nx, ny, 0.468, 12.0, 0.015, lwF, bAmt) * 0.72);
                    diag = max(diag, ov_ring(nx, ny, 0.432, 60.0, 0.022, lw, bAmt) * 0.94);
                    diag = max(diag, ov_rays(nx, ny, 0.358, 0.420, 12.0, 0.0, lw * 1.45, bAmt) * 0.92);
                    diag = max(diag, ov_ring(nx, ny, 0.345, 0.0, 0.010, lwF, bAmt) * 0.65);

                    // Cardinal 12 / 3 / 6 / 9 Breguet bosses
                    diag = max(diag, ov_ring(nx, ny + 0.388, 0.016, 0.0, 0.006, lw, bAmt) * 0.95);
                    diag = max(diag, ov_ring(nx, ny - 0.388, 0.014, 0.0, 0.005, lwF, bAmt) * 0.85);
                    diag = max(diag, ov_ring(nx - 0.388, ny, 0.014, 0.0, 0.005, lwF, bAmt) * 0.85);
                    diag = max(diag, ov_ring(nx + 0.388, ny, 0.014, 0.0, 0.005, lwF, bAmt) * 0.85);

                    // Exposed skeletonized steampunk gearwork inside the dial
                    let escRot = secStep * (6.2831853 / 30.0);
                    let balOsc = sin(uniforms.time * 6.2831853 * 2.0) * 0.35;
                    diag = max(diag, ov_gear(nx, ny, 0.215, 28.0, 6.0, minAng * 2.0, lwF, bAmt) * 0.56);
                    diag = max(diag, ov_gear(nx + 0.145, ny + 0.115, 0.102, 20.0, 5.0, escRot, lwF, bAmt) * 0.66);
                    diag = max(diag, ov_gear(nx - 0.155, ny + 0.105, 0.092, 18.0, 4.0, -escRot * 1.11, lwF, bAmt) * 0.62);
                    // 6 o'clock oscillating tourbillon / balance wheel
                    diag = max(diag, ov_ring(nx, ny - 0.185, 0.088, 24.0, 0.010, lwF, bAmt) * 0.72);
                    diag = max(diag, ov_gear(nx, ny - 0.185, 0.064, 14.0, 3.0, balOsc, lwF, bAmt) * 0.74);

                    // Ornate Breguet Hour Hand, Cathedral Minute Hand, and Ticking Second Needle
                    diag = max(diag, ov_clock_hand(nx, ny, hrAng,  0.245, 0.055, 0.017, 0.165, 0.022, lw * 1.15, bAmt) * 0.98);
                    diag = max(diag, ov_clock_hand(nx, ny, minAng, 0.355, 0.072, 0.012, 0.265, 0.016, lw * 1.05, bAmt) * 0.98);
                    diag = max(diag, ov_clock_hand(nx, ny, secAng, 0.395, 0.095, 0.0045, 0.310, 0.010, lwF, bAmt) * 0.92);

                    // Central pinion boss
                    diag = max(diag, ov_ring(nx, ny, 0.024, 0.0, 0.009, lw, bAmt));
                }
                let distFade = smoothstep(1.65, 0.42, length(vec2<f32>(baseNx * 0.88, baseNy)));
                return clamp(diag * distFade, 0.0, 1.0);
            }
            )" + R"(

            @group(0) @binding(0) var fontTexture: texture_2d<f32>;
            @group(0) @binding(1) var fontSampler: sampler;
            @group(0) @binding(2) var<uniform> uniforms: Uniforms;
            @group(0) @binding(3) var rgbaTexture: texture_2d<f32>;
            @group(0) @binding(4) var bgTexture: texture_2d<f32>;
            @group(0) @binding(5) var cloudTexture: texture_2d<f32>;
            @group(0) @binding(6) var cloudSampler: sampler;
            @group(0) @binding(7) var wetMapTexture: texture_2d<f32>;
            @group(0) @binding(8) var goboMaskTexture: texture_2d<f32>;
            @group(0) @binding(9) var bgMaterialTexture: texture_2d<f32>;

            struct VertexInput {
                @location(0) position: vec2<f32>,
                @location(1) uv: vec2<f32>,
                @location(2) color: u32,
                @location(3) mode: u32,
                @location(4) pad: vec2<f32>,
                @location(5) localUV: vec2<f32>,
            };

            struct VertexOutput {
                @builtin(position) clip_position: vec4<f32>,
                @location(0) uv: vec2<f32>,
                @location(1) color: vec4<f32>,
                @location(2) @interpolate(flat) mode: u32,
                @location(3) localPos: vec2<f32>,
                @location(4) @interpolate(flat) halfSize: vec2<f32>,
                @location(5) @interpolate(flat) radius: f32,
                @location(6) localUV: vec2<f32>,
                @location(7) worldPos: vec2<f32>,
            };

            @vertex
            fn vs_main(in: VertexInput) -> VertexOutput {
                var out: VertexOutput;
                let c = in.color;
                let r = f32(c & 255u) / 255.0;
                let g = f32((c >> 8u) & 255u) / 255.0;
                let b = f32((c >> 16u) & 255u) / 255.0;
                let a = f32((c >> 24u) & 255u) / 255.0;
                out.color = vec4<f32>(r, g, b, a);
                out.uv = in.uv;
                out.mode = in.mode;
                out.localPos = in.pad;
                out.halfSize = abs(in.pad);
                out.radius = in.uv.x;
                out.localUV = in.localUV;
                out.worldPos = in.position;

                // Screen pixels to NDC [-1, 1] using dynamic viewport
                let ndcX = (in.position.x / uniforms.viewport.x) * 2.0 - 1.0;
                let ndcY = 1.0 - (in.position.y / uniforms.viewport.y) * 2.0;
                out.clip_position = vec4<f32>(ndcX, ndcY, 0.0, 1.0);
                return out;
            }

            fn evalShadowSdf(pos: vec2<f32>, baseHalf: vec2<f32>, baseRad: f32, rawRad: f32) -> f32 {
                if (rawRad <= 0.05) {
                    let q = abs(pos) - baseHalf;
                    let outsideDist = mix(max(q.x, q.y), length(max(q, vec2<f32>(0.0, 0.0))), 0.30);
                    return select(max(q.x, q.y), outsideDist, q.x > 0.0 || q.y > 0.0);
                }
                let q = abs(pos) - baseHalf + vec2<f32>(baseRad, baseRad);
                return length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - baseRad;
            }

            fn toBoardSpace(screenPos: vec2<f32>) -> vec2<f32> {
                if (uniforms.cameraTransform.w < 0.5) {
                    return screenPos;
                }
                let viewCenter = uniforms.viewport * 0.5;
                return uniforms.cameraTransform.yz + (screenPos - viewCenter) * uniforms.cameraTransform.x;
            }

            fn projectGoboUVBoard(boardPos: vec2<f32>, zOffset: f32) -> vec2<f32> {
                let vp = max(uniforms.viewport.xy, vec2<f32>(1.0));
                let toLight = uniforms.steadyLight.xy - boardPos;
                let lDist = max(length(toLight), 1.0);
                let rayDir = toLight / lDist;
                let slope = lDist / max(uniforms.steadyLight.z, 120.0);
                return (boardPos + rayDir * (zOffset * slope)) / vp;
            }

            fn projectGoboUV(worldPos: vec2<f32>, zOffset: f32) -> vec2<f32> {
                return projectGoboUVBoard(toBoardSpace(worldPos), zOffset);
            }

            fn rainHash3(p: vec3<f32>) -> vec3<f32> {
                var q = fract(p * vec3<f32>(0.1031, 0.1030, 0.0973));
                q = q + dot(q, q.yxz + vec3<f32>(33.33));
                return fract((q.xxy + q.yxx) * q.zyx);
            }

            fn evalCloudMaskAtProj(proj: vec2<f32>) -> f32 {
                let cloudOpacity = clamp(uniforms.cloudParams.x, 0.0, 1.0);
                if (cloudOpacity <= 0.005) {
                    return 1.0;
                }
                // Sky-scale overhead cloud swaths drifting along a single prevailing wind (no counter-scrolling smoke)
                let t = uniforms.time * 0.0055;
                let wind = vec2<f32>(0.88, 0.34);
                let uvMain = proj * vec2<f32>(0.24, 0.19) + wind * t;
                let uvBillow = proj * vec2<f32>(0.46, 0.39) + vec2<f32>(0.37, 0.61) + wind * (t * 1.24) + vec2<f32>(-0.16, 0.20) * (t * 0.15);
                // Hardware mip-LOD blur yields wide, soft 1km-altitude sun penumbrae at zero extra GPU cost
                let cMain = textureSampleLevel(cloudTexture, cloudSampler, uvMain, 3.4).r;
                let cBillow = textureSampleLevel(cloudTexture, cloudSampler, uvBillow, 2.6).r;
                let cloudDensity = cMain * 0.72 + cBillow * 0.28;
                // Slider scales both coverage (scattered cumulus -> broad overcast) and shadow depth
                let thresh = mix(0.60, 0.40, cloudOpacity);
                let cloudShadow = smoothstep(thresh - 0.17, thresh + 0.17, cloudDensity);
                return 1.0 - cloudShadow * mix(0.38, 0.88, cloudOpacity);
            }

            fn fastSpecPow(x: f32, p: f32) -> f32 {
                return select(0.0, exp2(p * (x - 1.0) * 1.442695), x > 0.0001);
            }

            fn evalGoboMaskBoard(boardPos: vec2<f32>, zOffset: f32, includeClouds: bool) -> f32 {
                let goboType = uniforms.sceneAtmosphere.x;
                let cloudOpacity = clamp(uniforms.cloudParams.x, 0.0, 1.0);
                if (goboType < 0.5 && (!includeClouds || cloudOpacity <= 0.005)) {
                    return 1.0;
                }
                let baseProj = projectGoboUVBoard(boardPos, zOffset);
                var goboMask = 1.0;
                if (goboType >= 0.5) {
                    let gUV = clamp((baseProj + vec2<f32>(0.20, 0.20)) * (1.0 / 1.40), vec2<f32>(0.0), vec2<f32>(1.0));
                    goboMask = textureSampleLevel(goboMaskTexture, fontSampler, gUV, 0.0).r * 1.5;
                }
                if (includeClouds && cloudOpacity > 0.005) {
                    goboMask = goboMask * evalCloudMaskAtProj(baseProj);
                }
                return goboMask;
            }

            fn evalGoboMask(worldPos: vec2<f32>, zOffset: f32, includeClouds: bool) -> f32 {
                return evalGoboMaskBoard(toBoardSpace(worldPos), zOffset, includeClouds);
            }
        )" + R"(
            @fragment
            fn fs_main(in: VertexOutput) -> @location(0) vec4<f32> {
                var col = in.color;
                // Screen-space derivatives evaluated in uniform control flow for AA micro-normals, SDF edges & atlas mip LOD
                let uvDeriv = fwidth(in.localUV);
                let posDeriv = fwidth(in.localPos);
                let atlasUvDerivX = dpdx(in.uv);
                let atlasUvDerivY = dpdy(in.uv);
                var cardMicroNorm = vec2<f32>(0.0, 0.0);
                var cardMicroAA = 1.0;
                var bgMatSample = vec4<f32>(0.5, 0.5, 0.85, 0.5);
                let baseMode = in.mode & 15u;
                let isSceneLit = (in.mode & 16u) != 0u;
                let goboBoardPos = toBoardSpace(in.worldPos);
                let goboEvalZ = select(select(select(0.0, 8.0, baseMode == 3u), 48.0, baseMode == 9u), mix(4.0, 96.0, clamp(in.uv.x, 0.0, 1.0)), baseMode == 8u);
                var goboOnlyCached = 1.0;
                if (isSceneLit || baseMode == 8u || baseMode == 9u) {
                    goboOnlyCached = evalGoboMaskBoard(goboBoardPos, goboEvalZ, false);
                }
                if (baseMode == 1u || baseMode == 4u) {
                    let alpha = textureSampleLevel(fontTexture, fontSampler, in.uv, 0.0).r;
                    col = vec4<f32>(in.color.rgb, in.color.a * alpha);
                } else if (baseMode == 2u) {
                    let outset = in.uv.y;
                    let hasShadowVec = abs(in.localUV.x) < 9000.0;
                    var finalAlpha = 0.0;
                    var contactFactor = 0.0;
                    if (outset > 0.5) {
                        let baseHalf = max(vec2<f32>(0.0, 0.0), in.halfSize - vec2<f32>(outset, outset));
                        let baseRad = min(in.radius, min(baseHalf.x, baseHalf.y));
                        let sdf = evalShadowSdf(in.localPos, baseHalf, baseRad, in.radius);
                        var effOutset = outset;
                        if (hasShadowVec) {
                            let casterSdf = evalShadowSdf(in.localPos + in.localUV, baseHalf, baseRad, in.radius);
                            contactFactor = 1.0 - smoothstep(0.0, max(5.0, outset * 1.6), max(0.0, casterSdf));
                            effOutset = mix(outset, min(outset, 2.2), contactFactor * 0.72);
                        }
                        let innerSoft = effOutset * 0.35;
                        let invSpan = 1.0 / (effOutset + innerSoft);
                        let t = clamp((effOutset - sdf) * invSpan, 0.0, 1.0);
                        let alpha = t * t * (3.0 - 2.0 * t);
                        finalAlpha = in.color.a * alpha * (1.0 + contactFactor * 0.16);
                    } else if (outset < -0.001) {
                        // Analytical SDF rounded-rect / circle outline (lw = -outset, 1px outer AA skirt)
                        let lw = -outset;
                        let effHalf = max(vec2<f32>(0.0, 0.0), in.halfSize - vec2<f32>(1.0, 1.0));
                        let effRad = min(in.radius, min(effHalf.x, effHalf.y));
                        let q = abs(in.localPos) - effHalf + vec2<f32>(effRad, effRad);
                        let dist = length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - effRad;
                        let aa = max(0.5, length(posDeriv) * 0.5);
                        let outerA = 1.0 - smoothstep(-aa, aa, dist);
                        let innerA = smoothstep(-lw - aa, -lw + aa, dist);
                        finalAlpha = in.color.a * outerA * innerA;
                    } else {
                        let skirt = select(0.0, 1.0, outset > 0.1);
                        let effHalf = max(vec2<f32>(0.0, 0.0), in.halfSize - vec2<f32>(skirt, skirt));
                        let effRad = min(in.radius, min(effHalf.x, effHalf.y));
                        let q = abs(in.localPos) - effHalf + vec2<f32>(effRad, effRad);
                        let dist = length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - effRad;
                        let aa = max(0.5, length(posDeriv) * 0.5);
                        finalAlpha = in.color.a * (1.0 - smoothstep(-aa, aa, dist));
                    }
                    var shadowRgb = in.color.rgb;
                    if (isSceneLit && outset > 0.5) {
                        let gobo = goboOnlyCached * evalCloudMaskAtProj(projectGoboUVBoard(goboBoardPos, 0.0));
                        let contactKeep = select(0.25, 0.48, hasShadowVec) * contactFactor;
                        let dirScale = mix(0.28, 1.0, gobo);
                        finalAlpha = clamp(finalAlpha * mix(dirScale, 1.0, contactKeep), 0.0, 0.92);
                        shadowRgb = clamp(uniforms.ambientLight.rgb * 0.18, vec3<f32>(0.0), vec3<f32>(0.16));
                    }
                    if (finalAlpha <= 0.001) {
                        discard;
                    }
                    col = vec4<f32>(shadowRgb, finalAlpha);
                } else if (baseMode == 3u) {
                    var sampleUV = in.uv;
                    let rawPadX = in.localPos.x;
                    let dryCentis = floor(rawPadX + 0.5);
                    let distortAmt = max(0.0, rawPadX - dryCentis);
                    if (distortAmt > 0.0001) {
                        let p = in.uv * 120.0;
                        let sVal = sin(p.x * 2.1 + p.y * 3.7) * cos(p.x * 1.3 - p.y * 2.9);
                        let scratchBand = abs(sin(p.x * 0.4 + p.y * 0.9 + sVal * 1.2));
                        if (scratchBand < 0.16) {
                            let dFade = (0.16 - scratchBand) * distortAmt;
                            let gradDir = vec2<f32>(cos(p.y * 4.0), sin(p.x * 4.0));
                            sampleUV = sampleUV + gradDir * dFade;
                        }
                    }
                    let isPixelCard = (in.mode & 64u) != 0u;
                    var tex: vec4<f32>;
                    if (isPixelCard) {
                        let ts = vec2<f32>(textureDimensions(rgbaTexture, 0));
                        let coord = vec2<i32>(clamp(floor(sampleUV * ts), vec2<f32>(0.0), ts - vec2<f32>(1.0)));
                        tex = textureLoad(rgbaTexture, coord, 0);
                        if (tex.a <= 0.01) {
                            discard;
                        }
                    } else {
                        let ts = vec2<f32>(textureDimensions(rgbaTexture, 0));
                        let dxTex = atlasUvDerivX * ts;
                        let dyTex = atlasUvDerivY * ts;
                        let rho = max(dot(dxTex, dxTex), dot(dyTex, dyTex));
                        let maxLod = f32(max(textureNumLevels(rgbaTexture), 1u) - 1u);
                        let cardMipLod = clamp(0.5 * log2(max(rho, 1e-8)), 0.0, maxLod);
                        tex = textureSampleLevel(rgbaTexture, fontSampler, sampleUV, cardMipLod);
                    }
                    col = tex * in.color;

                    // Analytical subpixel-AA rounded card silhouette (shared with all decks)
                    if ((in.mode & 32u) != 0u) {
                        let ru = f32((in.mode >> 8u) & 255u) / 510.0;
                        let aspect = max(0.25, f32((in.mode >> 16u) & 255u) / 64.0);
                        let p = (in.localUV - vec2<f32>(0.5, 0.5)) * vec2<f32>(1.0, aspect);
                        let halfExt = vec2<f32>(0.5, 0.5 * aspect);
                        let q = abs(p) - halfExt + vec2<f32>(ru, ru);
                        let sdf = length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - ru;
                        let aa = max(1e-5, length(uvDeriv * vec2<f32>(1.0, aspect)) * 0.70710678);
                        let edgeAlpha = 1.0 - smoothstep(-aa * 0.65, aa * 0.65, sdf);
                        if (edgeAlpha <= 0.002) {
                            discard;
                        }
                        col = vec4<f32>(col.rgb, col.a * edgeAlpha);
                    }

                    // Procedural GPU Card Stock & Wear Conditioning (bypassed for pixel-art decks)
                    let rawCond0 = floor(in.localPos.y + 0.5);
                    let cond = select(rawCond0, (rawCond0 - 100.0) - floor((rawCond0 - 100.0) / 100.0) * 100.0, rawCond0 >= 100.0);
                    if (cond > 0.05 && !isPixelCard) {
                        let stockIdx = floor(cond / 10.0);
                        let wearLvl = cond - stockIdx * 10.0;

                        // 1. Paper Stock Procedural Finish (compute basis once for both albedo + micro-normal relief)
                        if (stockIdx >= 0.9 && stockIdx < 1.9) {
                            // Cambric / Casino Air-Cushion Linen: square aspect-corrected dimple embossing
                            let lUV = in.localUV * vec2<f32>(515.0, 721.0);
                            let fw = max(uvDeriv.x * 515.0, uvDeriv.y * 721.0);
                            let aa = smoothstep(3.0, 0.75, fw);
                            let sx = sin(lUV.x);
                            let cx = cos(lUV.x);
                            let sy = sin(lUV.y);
                            let cy = cos(lUV.y);
                            let linen = (sx * sy) * 0.015 * aa;
                            col = vec4<f32>(col.rgb * (1.0 + linen), col.a);
                            cardMicroNorm = vec2<f32>(cx * sy * 0.36 + cx * 0.05, sx * cy * 0.36 + cy * 0.05) * aa;
                            cardMicroAA = aa;
                        } else if (stockIdx >= 1.9 && stockIdx < 2.9) {
                            // Antique Laid: horizontal wire ribbing with vertical chain lines
                            let ly = in.localUV.y * 420.0;
                            let lx = in.localUV.x * 28.0;
                            let aa = smoothstep(3.0, 0.75, uvDeriv.y * 420.0);
                            let laid = (sin(ly) * 0.015 * aa) + (sin(lx) * 0.008);
                            col = vec4<f32>(col.rgb * (1.0 + laid), col.a);
                            cardMicroNorm = vec2<f32>(cos(lx) * 0.05, cos(ly) * 0.16 * aa);
                            cardMicroAA = aa;
                        } else if (stockIdx >= 2.9 && stockIdx < 3.9) {
                            // Cotton Tooth: coarse organic micro-fiber tooth grain
                            let tSeed = floor(in.localUV * vec2<f32>(360.0, 504.0));
                            let hX = fract(sin(dot(tSeed, vec2<f32>(12.9898, 78.233))) * 43758.5453) - 0.5;
                            let hY = fract(sin(dot(tSeed, vec2<f32>(39.346, 11.135))) * 43758.5453) - 0.5;
                            let aa = smoothstep(2.4, 0.6, max(uvDeriv.x * 360.0, uvDeriv.y * 504.0));
                            col = vec4<f32>(col.rgb * (1.0 + hX * 0.028 * aa), col.a);
                            cardMicroNorm = vec2<f32>(hX, hY) * (0.14 * aa);
                            cardMicroAA = aa;
                        } else if (stockIdx >= 3.9 && stockIdx < 4.9) {
                            // Smooth Parchment: soft calendered satin sheen
                            let satinGrad = 1.0 - length(in.localUV - vec2<f32>(0.5)) * 0.7;
                            col = vec4<f32>(col.rgb * (0.99 + 0.02 * satinGrad), col.a);
                            let pUV = in.localUV * vec2<f32>(220.0, 308.0);
                            cardMicroNorm = vec2<f32>(cos(pUV.x), sin(pUV.y)) * 0.025;
                        } else if (stockIdx >= 5.9 && stockIdx < 6.9) {
                            // Gilded Foil: fine anisotropic brushed metallic micro-grain
                            let fPhase = in.localUV.x * 460.0 + in.localUV.y * 90.0;
                            let aa = smoothstep(3.0, 0.75, uvDeriv.x * 460.0);
                            let brush = sin(fPhase) * 0.012 * aa;
                            col = vec4<f32>(col.rgb * (1.0 + brush), col.a);
                            cardMicroNorm = vec2<f32>(cos(fPhase) * 0.14, cos(fPhase) * 0.03) * aa;
                            cardMicroAA = aa;
                        } else if (stockIdx >= 6.9 && stockIdx < 7.9) {
                            // Frosted Gold: sandblasted 24K crystalline micro-pebble facets
                            let fGrid = floor(in.localUV * vec2<f32>(420.0, 588.0));
                            let pGrid = floor(in.localUV * vec2<f32>(210.0, 294.0));
                            let hX = fract(sin(dot(fGrid, vec2<f32>(12.9898, 78.233))) * 43758.5453) - 0.5;
                            let hY = fract(sin(dot(fGrid, vec2<f32>(39.346, 11.135))) * 43758.5453) - 0.5;
                            let pX = fract(sin(dot(pGrid, vec2<f32>(93.989, 67.345))) * 24634.6345) - 0.5;
                            let aa = smoothstep(2.6, 0.65, max(uvDeriv.x * 420.0, uvDeriv.y * 588.0));
                            let spark = (hX * abs(hX) * 0.22 + pX * 0.08) * aa;
                            col = vec4<f32>(col.rgb * (1.0 + spark), col.a);
                            cardMicroNorm = vec2<f32>(hX + pX * 0.35, hY - pX * 0.35) * (0.46 * aa);
                            cardMicroAA = aa;
                        } else if (stockIdx >= 7.9 && stockIdx < 8.9) {
                            // Obsidian PVC: ultra-fine bead-blasted matte black polymer micro-grain
                            let bGrid = floor(in.localUV * vec2<f32>(560.0, 784.0));
                            let hX = fract(sin(dot(bGrid, vec2<f32>(12.9898, 78.233))) * 43758.5453) - 0.5;
                            let hY = fract(sin(dot(bGrid, vec2<f32>(39.346, 11.135))) * 43758.5453) - 0.5;
                            let aa = smoothstep(2.8, 0.70, max(uvDeriv.x * 560.0, uvDeriv.y * 784.0));
                            let bLum = max(dot(col.rgb, vec3<f32>(0.299, 0.587, 0.114)), max(col.r, max(col.g, col.b)) * 0.78);
                            let darkMask = 1.0 - smoothstep(0.18, 0.42, bLum);
                            let speck = max(0.0, hX) * max(0.0, hX) * 0.085 * aa * darkMask;
                            col = vec4<f32>(col.rgb + vec3<f32>(speck * 0.94, speck * 0.97, speck * 1.04), col.a);
                            cardMicroNorm = vec2<f32>(hX, hY) * (0.36 * aa);
                            cardMicroAA = aa;
                        }

                        // 2. Physical Card Wear Patina & Aging
                        if (wearLvl >= 0.8) {
                            let dCenter = length((in.localUV - vec2<f32>(0.5)) * vec2<f32>(1.0, 1.4));
                            let vigStrength = select(0.12, 0.24, wearLvl >= 1.8);
                            let vignette = pow(clamp(dCenter, 0.0, 1.0), 2.2) * vigStrength;
                            let sepiaTint = vec3<f32>(1.0 - vignette * 0.35, 1.0 - vignette * 0.58, 1.0 - vignette * 0.88);
                            col = vec4<f32>(col.rgb * sepiaTint, col.a);
                        }

                        // 3. Vintage Handling Crease (organic foxing/grime is baked per-card in CardTextureCache)
                        if (wearLvl >= 1.8) {
                            let creaseDist = abs(in.localUV.y - 0.44 - (in.localUV.x - 0.5) * 0.18);
                            if (creaseDist < 0.009) {
                                let fold = (1.0 - creaseDist / 0.009) * 0.05;
                                col = vec4<f32>(col.rgb * (1.0 + fold), col.a);
                            }
                        }
                    }
                } else if (baseMode == 6u) {
            )" + R"(
                    let tex = textureSampleLevel(bgTexture, fontSampler, in.uv, 0.0);
                    bgMatSample = textureSampleLevel(bgMaterialTexture, fontSampler, in.uv, 0.0);
                    col = tex * in.color;
                    if (uniforms.tableOverlayParams.x > 0.5 && uniforms.tableOverlayParams.y > 0.004) {
                        let sb = clamp(uniforms.tableOverlayParams.w, 0.0, 1.0);
                        let baseLum = dot(col.rgb, vec3<f32>(0.299, 0.587, 0.114));
                        var dispOffset = vec2<f32>(0.0, 0.0);
                        var softBoost: f32 = 0.0;
                        var creviceMod: f32 = 1.0;

                        if (sb > 0.005) {
                            // Reuse pre-baked normal + micro-height map (0 extra texture taps)
                            let bgNxy = bgMatSample.rg * 2.0 - vec2<f32>(1.0, 1.0);
                            let slope = length(bgNxy);
                            let crevice = clamp((0.5 - bgMatSample.a) * 1.6, 0.0, 1.0);
                            dispOffset = -bgNxy * (0.017 * sb);
                            softBoost = sb * (0.38 + clamp(slope * 2.4, 0.0, 1.35));
                            creviceMod = 1.0 - sb * (crevice * 0.45 + clamp(slope * 0.65, 0.0, 0.30));
                        }

                        let totalBlur = clamp(uniforms.tableOverlayExtra.x + softBoost * 0.35, 0.0, 1.45);
                        let ovMask = evalTableOverlayMask(goboBoardPos, dispOffset, totalBlur) * uniforms.tableOverlayParams.y * creviceMod;
                        if (ovMask > 0.001) {
                            let fin = i32(round(uniforms.tableOverlayParams.z));
                            var flatCol = col.rgb;
                            var surfCol = col.rgb;
                            if (fin == 0) {
                                // Auto Contrast: brass foil on dark tables, etched sepia ink on bright tables
                                let foilFlat = mix(col.rgb, vec3<f32>(0.78, 0.65, 0.40), 0.78) + vec3<f32>(0.10, 0.08, 0.04);
                                let inkFlat  = col.rgb * vec3<f32>(0.42, 0.34, 0.24);
                                flatCol = mix(foilFlat, inkFlat, smoothstep(0.38, 0.62, baseLum));

                                let foilSurf = mix(ov_blend_overlay(col.rgb, vec3<f32>(0.84, 0.71, 0.44)), col.rgb + vec3<f32>(0.22, 0.17, 0.09) * (0.35 + baseLum), 0.45);
                                let inkSurf  = col.rgb * vec3<f32>(0.36, 0.28, 0.19);
                                surfCol = mix(foilSurf, inkSurf, smoothstep(0.38, 0.62, baseLum));
                            } else if (fin == 1) {
                                // Brass Foil (Overlay + subtle additive metallic sheen)
                                flatCol = clamp(mix(col.rgb, vec3<f32>(0.82, 0.68, 0.41), 0.80) + vec3<f32>(0.08, 0.06, 0.03), vec3<f32>(0.0), vec3<f32>(1.0));
                                surfCol = clamp(mix(ov_blend_overlay(col.rgb, vec3<f32>(0.88, 0.74, 0.45)), col.rgb + vec3<f32>(0.24, 0.19, 0.09) * (0.40 + baseLum), 0.48), vec3<f32>(0.0), vec3<f32>(1.0));
                            } else if (fin == 2) {
                                // Burnished Copper
                                flatCol = clamp(mix(col.rgb, vec3<f32>(0.82, 0.52, 0.34), 0.80) + vec3<f32>(0.06, 0.03, 0.01), vec3<f32>(0.0), vec3<f32>(1.0));
                                surfCol = clamp(mix(ov_blend_overlay(col.rgb, vec3<f32>(0.88, 0.56, 0.36)), col.rgb + vec3<f32>(0.24, 0.13, 0.07) * (0.40 + baseLum), 0.45), vec3<f32>(0.0), vec3<f32>(1.0));
                            } else if (fin == 3) {
                                // Silver Etch
                                flatCol = clamp(mix(col.rgb, vec3<f32>(0.76, 0.80, 0.86), 0.78) + vec3<f32>(0.05, 0.06, 0.07), vec3<f32>(0.0), vec3<f32>(1.0));
                                surfCol = clamp(mix(ov_blend_overlay(col.rgb, vec3<f32>(0.82, 0.86, 0.92)), col.rgb + vec3<f32>(0.20, 0.22, 0.25) * (0.40 + baseLum), 0.45), vec3<f32>(0.0), vec3<f32>(1.0));
                            } else if (fin == 4) {
                                // Chalk Blueprint
                                flatCol = clamp(mix(col.rgb, vec3<f32>(0.86, 0.92, 0.98), 0.85), vec3<f32>(0.0), vec3<f32>(1.0));
                                surfCol = clamp(mix(ov_blend_overlay(col.rgb, vec3<f32>(0.90, 0.95, 1.0)), col.rgb + vec3<f32>(0.28, 0.31, 0.35) * (0.45 + baseLum), 0.52), vec3<f32>(0.0), vec3<f32>(1.0));
                            } else {
                                // Sepia Ink (multiply / deboss)
                                flatCol = col.rgb * vec3<f32>(0.38, 0.30, 0.21);
                                surfCol = col.rgb * vec3<f32>(0.32, 0.24, 0.16);
                            }
                            let ovCol = mix(flatCol, surfCol, sb);
                            col = vec4<f32>(mix(col.rgb, ovCol, clamp(ovMask, 0.0, 1.0)), col.a);
                        }
                    }
                } else if (baseMode == 8u) {
                    // CPU-batched Floating Dust Mote & Snow quads (in.uv.x = normalized height z in [0, 1]; in.uv.y >= 0.5 = snow)
                    let depth = clamp(in.uv.x, 0.0, 1.0);
                    let isSnow = (in.uv.y >= 0.5);
                    var d = length(in.localPos);
                    if (isSnow && depth < 0.75) {
                        // Subtle 6-point organic crystal silhouette on low/mid & stuck snowflakes
                        let ang = atan2(in.localPos.y, in.localPos.x);
                        let spin = (in.uv.y - 1.0) * 6.2831853;
                        let crystalMod = 1.0 + 0.13 * (1.0 - depth / 0.75) * cos(6.0 * (ang + spin));
                        d = d / crystalMod;
                    }
                    let innerEdge = select(mix(0.42, 0.02, depth), mix(0.32, 0.04, depth), isSnow);
                    let speck = smoothstep(1.0, innerEdge, d);
                    if (speck <= 0.001) {
                        discard;
                    }
                    let goboHere = goboOnlyCached * evalCloudMaskAtProj(projectGoboUVBoard(goboBoardPos, goboEvalZ));
                    let lit = select(smoothstep(0.32, 0.78, goboHere),
                                     mix(0.46, 1.0, smoothstep(0.18, 0.82, goboHere)),
                                     isSnow);
                    let a = speck * lit * in.color.a;
                    if (a <= 0.001) {
                        discard;
                    }
                    // Snowflakes subtly cool in shadow and brighten in the light pool
                    let snowTint = select(in.color.rgb,
                                          mix(in.color.rgb * vec3<f32>(0.86, 0.91, 1.0), in.color.rgb, lit),
                                          isSnow);
                    col = vec4<f32>(snowTint, a);
            )" + R"(
                } else if (baseMode == 9u) {
                    // Stateless Top-Down Pseudo-3D Radial Falling Rain in Board Space (3 depth layers)
                    let rainLevel = clamp(uniforms.sceneAtmosphere.z, 0.0, 1.0);
                    if (rainLevel <= 0.004) {
                        discard;
                    }
                    let rainDensity = rainLevel * (0.04 + 0.18 * rainLevel);
                    let vpSafe = max(uniforms.viewport.xy, vec2<f32>(1.0));
                    let boardPos = goboBoardPos;
                    let invZoom = select(1.0, uniforms.cameraTransform.x, uniforms.cameraTransform.w >= 0.5);
                    let vanish = vpSafe * vec2<f32>(0.52, 0.44);
                    let rel = boardPos - vanish;
                    let r = length(rel);
                    let fadeOuter = max(240.0, min(vpSafe.x, vpSafe.y) * 0.48);
                    let cFadeLin = smoothstep(52.0, fadeOuter, r);
                    let centerFade = cFadeLin * cFadeLin;
                    if (centerFade <= 0.002) {
                        discard;
                    }
                    let ang = atan2(rel.y, rel.x);
                    let angNorm = ang * 0.15915494 + 0.5;
                    let logR = log(max(r, 24.0));
                    let tRain = uniforms.time;

                    let cardW = select(96.0, uniforms.cloudParams.y, uniforms.cloudParams.y > 8.0);
                    let cardScale = clamp(cardW / 96.0, 0.35, 3.0);
                    var streakSum = 0.0;
                    for (var li = 0; li < 3; li = li + 1) {
                        let lf = f32(li);
                        let angCells = select(select(40.0, 66.0, li == 1), 96.0, li == 2);
                        let radFreq = select(select(3.4, 5.0, li == 1), 7.0, li == 2);
                        let fallSpeed = select(select(14.5, 11.2, li == 1), 8.2, li == 2);
                        let baseHalfW = select(select(1.45, 1.00, li == 1), 0.70, li == 2) * cardScale;
                        let layerOpacity = select(select(0.46, 0.74, li == 1), 0.92, li == 2);
                        let layerDensity = select(select(0.46, 0.66, li == 1), 0.86, li == 2);

                        let u = angNorm * angCells + lf * 17.31;
                        let v = logR * radFreq + tRain * fallSpeed + lf * 9.73;
                        let iu = floor(u);
                        let iv = floor(v);
                        let fu = fract(u);
                        let fv = fract(v);

                        let h = rainHash3(vec3<f32>(iu, iv, lf * 13.7 + 1.0));
                        if (h.z < rainDensity * layerDensity) {
                            let hx = 0.18 + 0.64 * h.x;
                            let halfWidthPx = max(0.65, baseHalfW * (0.70 + 0.60 * h.y) * max(1.0, invZoom * 0.85));
                            let cellWidthPx = (6.2831853 * max(r, 24.0)) / angCells;
                            let distPx = abs(fu - hx) * cellWidthPx;
                            let wMask = smoothstep(halfWidthPx, halfWidthPx * 0.12, distPx);

                            let streakLen = 0.16 + 0.24 * h.y;
                            let headPos = 0.08 + 0.18 * h.x;
                            let headMask = smoothstep(headPos - 0.04, headPos + 0.02, fv);
                            let tailProg = clamp((fv - headPos) / max(streakLen, 0.04), 0.0, 1.0);
                            let tailMask = (1.0 - tailProg) * (1.0 - tailProg) * select(1.0, 0.0, fv > headPos + streakLen);
                            let headGlint = 0.75 + 0.65 * (1.0 - tailProg);
                            streakSum = streakSum + wMask * headMask * tailMask * headGlint * layerOpacity;
                        }
                    }

                    if (streakSum <= 0.002) {
                        discard;
                    }
                    let dxyL = boardPos - uniforms.lightPos.xy;
                    let refRL = max(300.0, max(vpSafe.x, vpSafe.y) * 0.62);
                    let lFall = 1.0 / (1.0 + 1.15 * dot(dxyL, dxyL) / (refRL * refRL));
                    let goboRain = goboOnlyCached * evalCloudMaskAtProj(projectGoboUVBoard(boardPos, 48.0));
                    let lightVis = mix(0.40, 1.0, clamp(lFall * mix(0.35, 1.0, goboRain), 0.0, 1.0));
                    let rainRgb = mix(vec3<f32>(0.78, 0.87, 0.97), uniforms.lightColor.rgb, 0.42);
                    var rainCol = rainRgb;
                    let rainAccentN = u32(clamp(uniforms.accentMeta.x + 0.5, 0.0, 6.0));
                    if (rainAccentN > 0u) {
                        var rainAccentSum = vec3<f32>(0.0);
                        for (var ai: u32 = 0u; ai < rainAccentN; ai = ai + 1u) {
                            let aPosR = uniforms.accentPosRadius[ai];
                            let aColP = uniforms.accentColorPower[ai];
                            if (aPosR.w > 0.0 && aColP.w > 0.001) {
                                let dA = boardPos - aPosR.xy;
                                let d2 = dot(dA, dA) * aPosR.w;
                                let att = (1.0 / (1.0 + 1.35 * d2)) * smoothstep(3.6, 0.25, d2);
                                rainAccentSum = rainAccentSum + aColP.rgb * (aColP.w * att);
                            }
                        }
                        rainCol = clamp(rainCol * 0.72 + rainAccentSum * (0.68 * mix(0.28, 1.0, goboRain)), vec3<f32>(0.0), vec3<f32>(1.35));
                    }
                    let visScale = mix(0.11, 0.30, sqrt(rainLevel)) * smoothstep(0.0, 0.04, rainLevel);
                    let alpha = clamp(streakSum * centerFade * lightVis * visScale, 0.0, 0.38);
                    if (alpha <= 0.002) {
                        discard;
                    }
                    col = vec4<f32>(rainCol, alpha);
                }
            )" + R"(
                if (isSceneLit && !(baseMode == 2u && in.uv.y > 0.5)) {
                    let darkness = uniforms.ambientLight.w;
                    let strength = uniforms.lightColor.w * uniforms.lightIntensity;
                    let litBoardPos = goboBoardPos;
                    let dxy = litBoardPos - uniforms.lightPos.xy;
                    let refR = max(300.0, max(uniforms.viewport.x, uniforms.viewport.y) * 0.62);
                    let r2 = dot(dxy, dxy) / (refR * refR);
                    let falloff = 1.0 / (1.0 + 1.25 * r2);
                    let goboOnly = goboOnlyCached;
                    let cloudSun = evalCloudMaskAtProj(projectGoboUVBoard(litBoardPos, 0.0));
                    let cloudShade = 1.0 - cloudSun;
                    let gobo = goboOnly * cloudSun;
                    let effFalloff = falloff * mix(0.18, 1.0, gobo);
                    let baseAmb = 1.0 - darkness;
                    let lightPool = (darkness * strength + (strength - 1.0) * 0.24) * effFalloff;
                    // Real overhead cloud darkening even on bright daytime scenes, without over-darkening moody scenes
                    let cloudDim = mix(1.0, mix(0.60, 0.90, clamp(darkness * 1.35, 0.0, 1.0)), cloudShade);
                    let rawGain = clamp((baseAmb + lightPool) * cloudDim, 0.06, 1.45);
                    var gain = rawGain;
                    var specHighlight = vec3<f32>(0.0);
                    let accentCount = u32(clamp(uniforms.accentMeta.x + 0.5, 0.0, 6.0));
                    var accentDiffuse = vec3<f32>(0.0);
                    var accentSpec = vec3<f32>(0.0);
                    if (baseMode == 3u) {
                        gain = mix(1.0, rawGain, 0.65);

                        // Real-world card camber (subtle longitudinal & lateral curvature)
                        let uCenter = in.localUV.x - 0.5;
                        let vCenter = in.localUV.y - 0.5;

                        // Camber scale driven by card wear setting (plastic stays flatter than paper)
                        let rawCond1 = floor(in.localPos.y + 0.5);
                        var cond = rawCond1;
                        var cardRainSlip = vec2<f32>(0.0, 0.0);
                        if (rawCond1 >= 100.0) {
                            let packedCond = rawCond1 - 100.0;
                            let slipCode = floor(packedCond / 100.0);
                            cond = packedCond - slipCode * 100.0;
                            let syQ = floor(slipCode / 400.0);
                            let sxQ = slipCode - syQ * 400.0;
                            cardRainSlip = vec2<f32>(sxQ / 399.0 - 0.5, syQ / 399.0 - 0.5);
                        }
                        let stockIdx = floor(cond / 10.0);
                        let wearVal = cond - stockIdx * 10.0;
                        let isPlastic = (stockIdx >= 4.9 && stockIdx < 5.9);
                        let isFoil = (stockIdx >= 5.9 && stockIdx < 6.9);
                        let isFrostedGold = (stockIdx >= 6.9 && stockIdx < 7.9);
                        let isObsidianPVC = (stockIdx >= 7.9 && stockIdx < 8.9);
                        // Pristine cards are flat (0.05); Natural is subtle (0.35); Played (0.80); Vintage (1.30)
                        let baseCamber = select(0.05, select(0.35, select(0.80, 1.30, wearVal >= 2.5), wearVal >= 1.5), wearVal >= 0.5);
                        let camberScale = select(baseCamber, baseCamber * 0.55, isPlastic || isFrostedGold || isObsidianPVC);

                        // Subtle die-cut edge bevel normal along outer ~1.5% border for realistic rim glint
                        let bL = smoothstep(0.018, 0.0, in.localUV.x);
                        let bR = smoothstep(0.982, 1.0, in.localUV.x);
                        let bT = smoothstep(0.013, 0.0, in.localUV.y);
                        let bB = smoothstep(0.987, 1.0, in.localUV.y);
                        let isCoated = (stockIdx >= 0.9 && stockIdx < 1.9) || isPlastic || isFoil || isFrostedGold || isObsidianPVC;
                        let bevelAmp = select(0.09, 0.22, isCoated);

                        // Surface normal: convex card arch + precomputed AA stock micro-normal + edge bevel
                        var normX = -uCenter * (0.22 * camberScale) + cardMicroNorm.x + (bR - bL) * bevelAmp;
                        var normY = -vCenter * (0.12 * camberScale) + cardMicroNorm.y + (bB - bT) * bevelAmp;

                        // 3D vector to dynamic light source + virtual perspective eye above table center
                        let vpSafe = max(uniforms.viewport.xy, vec2<f32>(1.0));
                        let viewZ = max(900.0, max(vpSafe.x, vpSafe.y) * 1.15);
                        let viewDir = normalize(vec3<f32>((vpSafe * 0.5 - in.worldPos) * 0.42, viewZ));
                        let toLight = vec3<f32>(uniforms.lightPos.xy - in.worldPos, max(140.0, uniforms.lightPos.z));
                        let lightDir = normalize(toLight);
                        let halfDir = normalize(lightDir + viewDir);

            )" + R"(
                        // Animated Rain Droplets on Cards (zero cost when rainIntensity == 0; card-local UV + per-card seed)
                        let cardRainLevel = clamp(uniforms.sceneAtmosphere.z, 0.0, 1.0);
                        let cardDryCentis = floor(in.localPos.x + 0.5);
                        let cardRainExposure = max(0.0, 12.0 - cardDryCentis * 0.01);
                        var dropMask: f32 = 0.0;
                        var dropRim: f32 = 0.0;
                        var dropShadow: f32 = 0.0;
                        var dropSplash: f32 = 0.0;
                        let dropCoatW = select(0.35, 1.0, isCoated);
                        if (cardRainLevel > 0.004 && cardRainExposure > 0.001) {
                            let cardSeed = f32((in.mode >> 24u) & 255u) * 0.371;
                            let cardAspect = select(1.4, max(0.25, f32((in.mode >> 16u) & 255u) / 64.0), (in.mode & 32u) != 0u);
                            let cUV = in.localUV * vec2<f32>(1.0, cardAspect);
                            let dropDensity = cardRainLevel * (0.14 + 0.54 * cardRainLevel);
                            let beadHeight = mix(0.48, 0.96, dropCoatW);
                            let shOff = -lightDir.xy * 0.032;

                            // 2 staggered non-aligned droplet layers (0 neighbor loops: each bead stays inside [0.24, 0.76])
                            for (var dl = 0; dl < 2; dl = dl + 1) {
                                let isFine = (dl == 1);
                                let gridScale = select(3.8, 7.2, isFine);
                                let slipW = select(1.0, 0.45, isFine);
                                let sUV = cUV + cardRainSlip * vec2<f32>(slipW, slipW * cardAspect);
                                let rotUV = select(sUV, vec2<f32>(sUV.x * 0.866 - sUV.y * 0.500, sUV.x * 0.500 + sUV.y * 0.866), isFine);
                                let gp = rotUV * gridScale + vec2<f32>(cardSeed * select(1.7, 2.9, isFine), cardSeed * select(2.3, 1.3, isFine));
                                let cid = floor(gp);
                                let fgp = fract(gp);
                                let lOff = f32(dl) * 29.3 + cardSeed * 0.5;

                                let h0 = rainHash3(vec3<f32>(cid, lOff + 1.0));
                                let cellSpeed = select(0.16, 0.24, isFine) * (0.65 + 0.90 * h0.x);
                                let cyc = uniforms.time * cellSpeed + h0.z * 11.73;
                                let cycIdx = floor(cyc);
                                let age = fract(cyc);
                                let h1 = rainHash3(vec3<f32>(cid + vec2<f32>(cycIdx * 1.37, cycIdx * 2.19), lOff + 5.0));

                                let dropAgeSec = age / cellSpeed;
                                if (h1.z < dropDensity && dropAgeSec <= cardRainExposure) {
                                    let center = vec2<f32>(0.24, 0.24) + h1.xy * 0.52;
                                    let diff = fgp - center;
                                    let dist2 = dot(diff, diff);
                                    let h2 = rainHash3(vec3<f32>(cid * 1.73 + vec2<f32>(cycIdx * 2.41, cycIdx * 0.89), lOff + 17.0));
                                    let sizeBias = h2.x * h2.x;
                                    let maxR = (0.055 + 0.135 * sizeBias) * select(1.0, 0.92, isFine);
                                    let grow = smoothstep(0.0, 0.055, age);
                                    let beadR = maxR * mix(0.48, 1.0, grow) * mix(1.0, 0.74, age);
                                    let lifeFade = smoothstep(0.0, 0.025, age) * (1.0 - smoothstep(0.45 + 0.35 * sizeBias, 1.0, age));

                                    // Brief pinpoint impact crown right as the raindrop lands on the card
                                    let splashDur = 0.045 + 0.025 * sizeBias;
                                    if (age < splashDur && dist2 < 0.048) {
                                        let sT = age / splashDur;
                                        let distS = sqrt(dist2);
                                        let crownR = sT * (maxR * 1.35 + 0.03);
                                        let dC = distS - crownR;
                                        let ring = exp(-dC * dC * 520.0) * (1.0 - sT) * 0.65;
                                        let pop = exp(-dist2 * 380.0) * (1.0 - sT);
                                        dropSplash = dropSplash + (pop + ring) * (0.45 + 0.55 * sizeBias);
                                    }

                                    // Subtle cast contact shadow offset away from overhead light (makes droplets pop on white cards)
                                    let sDiff = diff - shOff * (0.55 + 0.75 * sizeBias);
                                    let sDist = length(sDiff);
                                    if (sDist < beadR * 1.18) {
                                        let sMask = (1.0 - smoothstep(beadR * 0.45, beadR * 1.18, sDist)) * lifeFade;
                                        dropShadow = max(dropShadow, sMask * (0.55 + 0.45 * sizeBias));
                                    }

                                    // Hemispherical water bead normal & refraction rim
                                    if (dist2 < beadR * beadR && lifeFade > 0.005) {
                                        let dist = sqrt(dist2);
                                        let uD = dist / max(beadR, 0.004);
                                        let dome = sqrt(max(0.0, 1.0 - uD * uD));
                                        let beadAlpha = (1.0 - smoothstep(0.74, 1.0, uD)) * lifeFade;
                                        let gradLocal = (diff / max(beadR, 0.004)) / max(dome, 0.32);
                                        let gradCard = select(gradLocal, vec2<f32>(gradLocal.x * 0.866 + gradLocal.y * 0.500, -gradLocal.x * 0.500 + gradLocal.y * 0.866), isFine);
                                        normX = normX - gradCard.x * beadHeight * beadAlpha;
                                        normY = normY - gradCard.y * beadHeight * beadAlpha;
                                        dropMask = max(dropMask, beadAlpha);
                                        let rim = smoothstep(0.56, 0.90, uD) * (1.0 - smoothstep(0.90, 1.0, uD)) * lifeFade;
                                        dropRim = max(dropRim, rim);
                                    }
                                }
                            }
                        }
            )" + R"(
                        let cardNorm = normalize(vec3<f32>(normX, normY, 1.0));
                        let nDotL = max(0.0, dot(cardNorm, lightDir));
                        let nDotH = max(0.0, dot(cardNorm, halfDir));
                        let nDotV = max(0.001, dot(cardNorm, viewDir));

                        // Branchless Schlick Fresnel (multiplication chain, no transcendental pow)
                        let omV = 1.0 - nDotV;
                        let omV2 = omV * omV;
                        let fresnel = 0.045 + 0.955 * omV2 * omV2 * omV;

                        let wearRough = clamp(wearVal * 0.32, 0.0, 0.85);
                        let wearGloss = 1.0 - wearRough * 0.48;

                        // Per-stock material profile: crisp power, satin power, satin mix, spec scale, softbox scale, relief shading
                        var specPower = mix(48.0, 24.0, wearRough);
                        var satinPower = 12.0;
                        var satinMix = 0.20;
                        var specScale = 0.18;
                        var softboxScale = 0.036;
                        var reliefShade = 0.07 * camberScale;
                        var specTint = uniforms.lightColor.rgb;

                        if (stockIdx >= 0.9 && stockIdx < 1.9) {
                            // Casino Linen (USPCC Air-Cushion): high clearcoat riding on dimple micro-normals
                            specPower = mix(115.0, 42.0, wearRough) * mix(0.55, 1.0, cardMicroAA);
                            satinPower = 16.0;
                            satinMix = 0.28;
                            specScale = 0.46;
                            softboxScale = 0.072;
                            reliefShade = 0.09 + 0.06 * camberScale;
                        } else if (stockIdx >= 1.9 && stockIdx < 2.9) {
                            // Antique Laid: low-gloss tactile matte-satin, stronger directional ridge shading
                            specPower = mix(24.0, 14.0, wearRough);
                            satinPower = 8.0;
                            satinMix = 0.35;
                            specScale = 0.11;
                            softboxScale = 0.018;
                            reliefShade = 0.14 + 0.06 * camberScale;
                        } else if (stockIdx >= 2.9 && stockIdx < 3.9) {
                            // Cotton Rag: near-matte thirsty pasteboard
                            specPower = mix(14.0, 9.0, wearRough);
                            satinPower = 6.0;
                            satinMix = 0.40;
                            specScale = 0.06;
                            softboxScale = 0.010;
                            reliefShade = 0.15 + 0.06 * camberScale;
                        } else if (stockIdx >= 3.9 && stockIdx < 4.9) {
                            // Smooth Parchment: calendered unbroken satin sheen
                            specPower = mix(72.0, 34.0, wearRough);
                            satinPower = 14.0;
                            satinMix = 0.24;
                            specScale = 0.28;
                            softboxScale = 0.055;
                            reliefShade = 0.06 * camberScale;
                        } else if (isPlastic) {
                            // Plastic Gloss (KEM/Copag): sleek high-gloss dielectric clearcoat
                            specPower = mix(160.0, 70.0, wearRough);
                            satinPower = 20.0;
                            satinMix = 0.22;
                            specScale = 0.56;
                            softboxScale = 0.105;
                            reliefShade = 0.05 * camberScale;
                        } else if (isFoil) {
                            // Gilded Foil: selective hot-stamped metallic sheen with warm 24k gold luster.
                            // Warm gold pigments catch full conductor-like glint, light stock keeps refined champagne
                            // sheen, and deep dark matte grounds (espresso/obsidian linen) stay velvety for high contrast.
                            let colLum = dot(col.rgb, vec3<f32>(0.299, 0.587, 0.114));
                            let colMax = max(col.r, max(col.g, col.b));
                            let colMin = min(col.r, min(col.g, col.b));
                            let chroma = colMax - colMin;
                            let warmOrder = smoothstep(0.02, 0.14, col.r - col.b) * smoothstep(-0.02, 0.08, col.g - col.b);
                            let goldMask = clamp(smoothstep(0.08, 0.28, chroma) * warmOrder * smoothstep(0.18, 0.42, colLum), 0.0, 1.0);
                            let paperSheen = mix(0.24, 0.62, smoothstep(0.16, 0.72, colLum));
                            let foilWeight = mix(paperSheen, 1.22, goldMask);

                            specPower = mix(115.0, 148.0, goldMask) * mix(1.0, 0.44, wearRough) * mix(0.65, 1.0, cardMicroAA);
                            satinPower = 14.0;
                            satinMix = mix(0.32, 0.52, goldMask);
                            specScale = 0.72 * foilWeight;
                            softboxScale = 0.125 * mix(0.45, 1.15, goldMask);
                            reliefShade = 0.11 + 0.06 * camberScale;
                            let goldTint = vec3<f32>(1.0, 0.88, 0.62);
                            let cardMetal = mix(goldTint, max(col.rgb * 1.35, goldTint * 0.65), mix(0.35, 0.55, goldMask));
                            specTint = uniforms.lightColor.rgb * cardMetal;
                        } else if (isFrostedGold) {
                            // Frosted Gold PVC: glittering 24K sandblasted micro-facet foil with grazing overprint glint
                            let colLum = dot(col.rgb, vec3<f32>(0.299, 0.587, 0.114));
                            let overprintGlint = clamp(mix(0.32, 1.0, smoothstep(0.16, 0.52, colLum)) + fresnel * 0.65, 0.0, 1.15);
                            specPower = mix(96.0, 42.0, wearRough) * mix(0.58, 1.0, cardMicroAA);
                            satinPower = 11.0;
                            satinMix = 0.56;
                            specScale = 0.96 * overprintGlint;
                            softboxScale = 0.092 * overprintGlint;
                            reliefShade = 0.16 + 0.06 * camberScale;
                            let bullionGold = vec3<f32>(1.0, 0.90, 0.54);
                            let cardMetal = mix(bullionGold, max(col.rgb * 1.42, bullionGold * 0.72), 0.45);
                            specTint = uniforms.lightColor.rgb * cardMetal;
                        } else if (isObsidianPVC) {
                            // Obsidian PVC / Obsidian Crimson: bead-blasted matte black polymer (cool silver satin sparkle)
                            // paired with tight conductor-like specular on hot-stamped gold, crimson, or silver foil pips
                            let colLum = dot(col.rgb, vec3<f32>(0.299, 0.587, 0.114));
                            let colPeak = max(colLum, max(col.r, max(col.g, col.b)) * 0.78);
                            let foilPip = smoothstep(0.24, 0.56, colPeak);
                            specPower = mix(38.0, 138.0, foilPip) * mix(1.0, 0.50, wearRough) * mix(0.65, 1.0, cardMicroAA);
                            satinPower = mix(8.5, 14.0, foilPip);
                            satinMix = mix(0.65, 0.42, foilPip);
                            specScale = mix(0.42, 0.90, foilPip);
                            softboxScale = mix(0.048, 0.112, foilPip);
                            reliefShade = 0.14 + 0.06 * camberScale;
                            let pvcSilver = vec3<f32>(0.86, 0.90, 0.96);
                            let pipMetal = max(col.rgb * 1.38, vec3<f32>(0.78));
                            specTint = uniforms.lightColor.rgb * mix(pvcSilver, pipMetal, foilPip);
                        }

                        if (dropMask > 0.002) {
                            specPower = mix(specPower, mix(96.0, 195.0, dropCoatW), dropMask);
                            specScale = mix(specScale, max(specScale, mix(0.45, 0.92, dropCoatW)), dropMask);
                            specTint = mix(specTint, mix(vec3<f32>(0.90, 0.95, 1.0), uniforms.lightColor.rgb, 0.55), dropMask * 0.78);
                        }

                        let specCrisp = pow(nDotH, specPower);
                        let specSatin = pow(nDotH, satinPower) * satinMix;

                        let vuv = in.worldPos / vpSafe;
                        let luv = uniforms.lightPos.xy / vpSafe;
                        let sbDist = length((vuv - mix(vec2<f32>(0.5, 0.35), luv, 0.65)) * vec2<f32>(0.85, 1.45));
                        let softbox = exp(-sbDist * sbDist * 4.2) * softboxScale;

                        let fresnelBoost = select(select(select(1.7, 2.4, isFoil), 2.65, isFrostedGold), 2.25, isObsidianPVC);
                        let specIntensity = ((specCrisp * (0.85 + fresnel * fresnelBoost) + specSatin) * specScale + softbox)
                                          * wearGloss * strength * falloff;
                        specHighlight = specTint * specIntensity;

                        if (dropMask > 0.002 || dropShadow > 0.002 || dropSplash > 0.002) {
                            let dropDark = dropRim * mix(0.14, 0.22, dropCoatW)
                                         + dropShadow * (1.0 - dropMask * 0.85) * mix(0.10, 0.16, dropCoatW)
                                         + dropMask * (1.0 - dropCoatW) * 0.11;
                            col = vec4<f32>(col.rgb * (1.0 - clamp(dropDark, 0.0, 0.32)), col.a);
                            let dropGlintTint = mix(vec3<f32>(0.88, 0.94, 1.0), uniforms.lightColor.rgb, 0.50);
                            let beadFresnel = fresnel * dropMask * mix(0.10, 0.22, dropCoatW) * (0.55 + 0.45 * falloff);
                            specHighlight = specHighlight + dropGlintTint * (dropSplash * 0.36 + beadFresnel) * strength;
                        }

                        // Modulate gain by physical curvature + stock micro-relief so ridges & edges shade naturally
                        gain = gain * mix(1.0 - reliefShade, 1.0 + reliefShade, nDotL);

                        // Multi-source colored accent lights on cards (reuses cardNorm, viewDir, fresnel, stock material)
            )" + R"(
                        if (accentCount > 0u) {
                            let safeLightRGB = max(uniforms.lightColor.rgb, vec3<f32>(0.08));
                            let cardSpecBase = clamp(specTint / safeLightRGB, vec3<f32>(0.25), vec3<f32>(1.45));
                            for (var ai: u32 = 0u; ai < accentCount; ai = ai + 1u) {
                                let aPosR = uniforms.accentPosRadius[ai];
                                let aColP = uniforms.accentColorPower[ai];
                                if (aPosR.w > 0.0 && aColP.w > 0.001) {
                                    let dxyA = litBoardPos - aPosR.xy;
                                    let d2 = dot(dxyA, dxyA) * aPosR.w;
                                    if (d2 < 3.8) {
                                        var att = (1.0 / (1.0 + 1.45 * d2)) * smoothstep(3.8, 0.20, d2);
                                        let aSpot = uniforms.accentSpotParams[ai];
                                        if (aSpot.w > 0.001) {
                                            let rayFromL = normalize(vec3<f32>(dxyA, -max(80.0, aPosR.z)));
                                            let spotAim3D = normalize(vec3<f32>(aSpot.xy * 0.65, -1.0));
                                            let cone = smoothstep(aSpot.z, aSpot.w, dot(rayFromL, spotAim3D));
                                            att = att * cone * cone;
                                        }
                                        let aPow = aColP.w * att;
                                        if (aPow > 0.002) {
                                            let toA = vec3<f32>(aPosR.xy - in.worldPos, max(80.0, aPosR.z));
                                            let lDirA = normalize(toA);
                                            let hDirA = normalize(lDirA + viewDir);
                                            let nDotLA = max(0.0, dot(cardNorm, lDirA));
                                            let nDotHA = max(0.0, dot(cardNorm, hDirA));
                                            accentDiffuse = accentDiffuse + aColP.rgb * (aPow * (0.38 + 0.62 * nDotLA) * 0.36);
                                            let sCrispA = fastSpecPow(nDotHA, specPower);
                                            let sSatinA = fastSpecPow(nDotHA, satinPower) * satinMix;
                                            let sIntA = (sCrispA * (0.85 + fresnel * fresnelBoost) + sSatinA) * specScale * wearGloss * aPow * 0.90;
                                            accentSpec = accentSpec + (aColP.rgb * cardSpecBase) * sIntA;
                                        }
                                    }
                                }
                            }
                        }
            )" + R"(
                    } else if (baseMode == 6u) {
                        // Unified PBR Normal + Roughness Tabletop Lighting (1 pre-baked material sample, 0 Sobel taps)
                        let nx = bgMatSample.r * 2.0 - 1.0;
                        let ny = bgMatSample.g * 2.0 - 1.0;
                        let nz = sqrt(max(0.001, 1.0 - nx * nx - ny * ny));
                        let bgNormal = vec3<f32>(nx, ny, nz);
                        let roughness = clamp(bgMatSample.b, 0.04, 1.0);
                        let smoothness = 1.0 - roughness;
                        let smooth2 = smoothness * smoothness;
                        let reliefMag = clamp(length(vec2<f32>(nx, ny)) * 2.2, 0.0, 1.0);

                        let vpSafe = max(uniforms.viewport.xy, vec2<f32>(1.0));
                        let viewZ = max(900.0, max(vpSafe.x, vpSafe.y) * 1.15);
                        let viewDir = normalize(vec3<f32>((vpSafe * 0.5 - in.worldPos) * 0.32, viewZ));
                        let toLight = vec3<f32>(uniforms.lightPos.xy - in.worldPos, max(120.0, uniforms.lightPos.z));
                        let lightDir = normalize(toLight);
                        let halfDir = normalize(lightDir + viewDir);

                        let nDotL = max(0.0, dot(bgNormal, lightDir));
                        let nDotH = max(0.0, dot(bgNormal, halfDir));
                        let nDotV = max(0.001, dot(bgNormal, viewDir));

                        // Flat-plane anchored diffuse perturbation (prevents apparent pixel-shift on contrast edges)
                        let flatDot = max(0.0, lightDir.z);
                        let reliefDelta = clamp(nDotL - flatDot, -0.35, 0.35);
                        let microAo = mix(0.96, 1.03, bgMatSample.a);
                        gain = gain * (1.0 + reliefDelta * 0.18) * microAo;

                        // Branchless dielectric Schlick Fresnel (F0 = 0.045)
                        let omV = 1.0 - nDotV;
                        let omV2 = omV * omV;
                        let fresnel = 0.045 + 0.955 * omV2 * omV2 * omV;

                        // Roughness-driven specular lobe + smooth room softbox reflection for polished surfaces
                        let specPower = mix(8.0, 220.0, smooth2 * smoothness);
                        let specCrisp = fastSpecPow(nDotH, specPower);
                        let specSatin = fastSpecPow(nDotH, mix(6.0, 18.0, smoothness)) * mix(0.05, 0.24, smoothness);
                        let specWeight = smooth2 * smooth2 * 0.44;

                        let polishW = smoothstep(0.38, 0.08, roughness);
                        var envSheen = 0.0;
                        if (polishW > 0.002) {
                            let luma = dot(col.rgb, vec3<f32>(0.299, 0.587, 0.114));
                            let vuv = in.worldPos / vpSafe;
                            let luv = uniforms.lightPos.xy / vpSafe;
                            let sbCenter = mix(vec2<f32>(0.5, 0.34), luv, 0.62);
                            let sbDelta = (vuv - sbCenter - vec2<f32>(nx, ny) * 0.03) * vec2<f32>(0.82, 1.50);
                            let softbox = exp(-dot(sbDelta, sbDelta) * 3.4) * mix(0.08, 0.13, luma);
                            let stripCoord = (vuv.x * 0.65 + vuv.y * 0.85) - (sbCenter.x * 0.65 + sbCenter.y * 0.85);
                            let envStrip = exp(-stripCoord * stripCoord * 22.0) * 0.036 * (0.65 + 0.35 * fresnel);
                            let darkContrast = mix(1.16, 0.86, luma);
                            envSheen = (softbox + envStrip) * darkContrast * polishW;
                            // Subtle crystalline subsurface glow on polished light stone/ice
                            gain = gain + smoothstep(0.45, 0.88, luma) * pow(max(0.0, lightDir.z), 2.0) * falloff * 0.045 * polishW * strength;
                        }
                        let totalSpec = ((specCrisp * (0.85 + fresnel * 1.8) + specSatin) * specWeight * falloff + envSheen) * strength;
                        specHighlight = uniforms.lightColor.rgb * totalSpec;

                        var tableAccentNorm = bgNormal;
                        var tableAccentSpecPow = specPower;
                        var tableAccentSpecScale = mix(0.02, 0.42, smooth2);
            )" + R"(
                        // Tileable 512x512 Wet-Map Tabletop Rain (1 texture lookup vs 18-iteration Voronoi loop)
                        let rainLevel = clamp(uniforms.sceneAtmosphere.z, 0.0, 1.0);
                        if (rainLevel > 0.004) {
                            let toLightW = vec3<f32>(uniforms.lightPos.xy - litBoardPos, max(120.0, uniforms.lightPos.z));
                            let lightDirW = normalize(toLightW);
                            let halfDirW = normalize(lightDirW + vec3<f32>(0.0, 0.0, 1.0));

                            // Material response weights from surface roughness:
                            //   > 0.70: absorbent felt/wood/sand (dark soaking spots + micro-splash)
                            //   0.35..0.70: satin/painted wood/leather (beaded droplets + faint dampness)
                            //   < 0.35: polished stone/ice/water (tight thin-film micro-ripples + sheen)
                            let absorbentW = smoothstep(0.55, 0.85, roughness);
                            let glossFilmW = 1.0 - smoothstep(0.15, 0.45, roughness);
                            let beadW = clamp(1.0 - absorbentW * 0.85 - glossFilmW * 0.45, 0.0, 1.0);

                            // Gentle global damp darkening only as rain builds up (zero floor at 1%)
                            let globalDamp = rainLevel * rainLevel;
                            col = vec4<f32>(col.rgb * (1.0 - globalDamp * mix(0.08, 0.13, absorbentW)), col.a);
                            let baseWetSheen = pow(max(0.0, halfDirW.z), 30.0) * 0.10 * globalDamp * (0.35 + 0.65 * glossFilmW) * strength * falloff;
                            specHighlight = specHighlight + uniforms.lightColor.rgb * baseWetSheen;

                            let cardW = select(96.0, uniforms.cloudParams.y, uniforms.cloudParams.y > 8.0);
                            let wetUV = litBoardPos / (cardW * 7.36);
                            let wetSample = textureSampleLevel(wetMapTexture, cloudSampler, wetUV, 0.0);
                            let wetGrad = (wetSample.rg * 2.0 - vec2<f32>(1.0, 1.0)) * 1.4;
                            let dampSpot = wetSample.b;
                            let splashGlint = wetSample.a * 1.4;

                            // Apply soaking dark blotches on absorbent surfaces
                            if (dampSpot > 0.002 && absorbentW > 0.02) {
                                col = vec4<f32>(col.rgb * (1.0 - dampSpot * 0.24 * absorbentW), col.a);
                            }

                            // Apply beaded water droplets on satin/painted wood
                            let gradMag = length(wetGrad);
                            if (beadW > 0.02 && (dampSpot > 0.002 || gradMag > 0.005)) {
                                let beadMask = clamp(dampSpot * 1.15, 0.0, 1.0);
                                let beadNorm = normalize(vec3<f32>(-wetGrad.x * 0.85, -wetGrad.y * 0.85, 1.0));
                                let nDotHB = max(0.0, dot(beadNorm, halfDirW));
                                let beadSpec = (pow(nDotHB, 92.0) * 0.78 + pow(nDotHB, 18.0) * 0.14) * beadMask * beadW;
                                let beadRimDark = clamp(gradMag * 0.55, 0.0, 0.85);
                                col = vec4<f32>(col.rgb * (1.0 - beadRimDark * 0.16 * beadW), col.a);
                                let beadTint = mix(vec3<f32>(0.88, 0.93, 1.0), uniforms.lightColor.rgb, 0.55);
                                specHighlight = specHighlight + beadTint * beadSpec * (0.45 + 0.55 * falloff) * strength;
                            }

                            // Apply thin-film micro-ripples on glossy/stone surfaces + universal impact splash
                            if (gradMag > 0.002 || splashGlint > 0.002) {
                                let wetNorm = normalize(vec3<f32>(-wetGrad.x * 1.15, -wetGrad.y * 1.15, 1.0));
                                let nDotHW = max(0.0, dot(wetNorm, halfDirW));
                                let ripSpec = (pow(nDotHW, 72.0) * 0.52 + pow(nDotHW, 18.0) * 0.14) * clamp(gradMag * 1.3, 0.0, 1.0) * glossFilmW;
                                let ripRim = clamp(gradMag * 0.14, 0.0, 0.18) * glossFilmW;
                                let impactPop = splashGlint * mix(0.16, 0.26, 1.0 - absorbentW * 0.5);
                                let wetTint = mix(vec3<f32>(0.84, 0.91, 1.0), uniforms.lightColor.rgb, 0.55);
                                specHighlight = specHighlight + wetTint * (ripSpec + ripRim + impactPop) * (0.45 + 0.55 * falloff) * strength;
                                tableAccentNorm = normalize(mix(tableAccentNorm, wetNorm, clamp(gradMag * 1.4, 0.0, 0.85)));
                                tableAccentSpecPow = max(tableAccentSpecPow, 72.0);
                                tableAccentSpecScale = max(tableAccentSpecScale, 0.42 * (0.35 + 0.65 * glossFilmW + 0.45 * beadW));
                            }
                        }
                        // Multi-source colored accent lights on tabletop (reuses stone/lacquer/wet normals)
            )" + R"(
                        if (accentCount > 0u) {
                            let viewDirT = vec3<f32>(0.0, 0.0, 1.0);
                            for (var ai: u32 = 0u; ai < accentCount; ai = ai + 1u) {
                                let aPosR = uniforms.accentPosRadius[ai];
                                let aColP = uniforms.accentColorPower[ai];
                                if (aPosR.w > 0.0 && aColP.w > 0.001) {
                                    let dxyA = litBoardPos - aPosR.xy;
                                    let d2 = dot(dxyA, dxyA) * aPosR.w;
                                    if (d2 < 3.8) {
                                        var att = (1.0 / (1.0 + 1.35 * d2)) * smoothstep(3.8, 0.20, d2);
                                        let aSpot = uniforms.accentSpotParams[ai];
                                        if (aSpot.w > 0.001) {
                                            let rayFromL = normalize(vec3<f32>(dxyA, -max(80.0, aPosR.z)));
                                            let spotAim3D = normalize(vec3<f32>(aSpot.xy * 0.65, -1.0));
                                            let cone = smoothstep(aSpot.z, aSpot.w, dot(rayFromL, spotAim3D));
                                            att = att * cone * cone;
                                        }
                                        let aPow = aColP.w * att;
                                        if (aPow > 0.002) {
                                            let toA = vec3<f32>(aPosR.xy - litBoardPos, max(80.0, aPosR.z));
                                            let lDirA = normalize(toA);
                                            let hDirA = normalize(lDirA + viewDirT);
                                            let nDotLA = max(0.0, dot(tableAccentNorm, lDirA));
                                            let nDotHA = max(0.0, dot(tableAccentNorm, hDirA));
                                            accentDiffuse = accentDiffuse + aColP.rgb * (aPow * (0.42 + 0.58 * nDotLA) * 0.62);
                                            let h2 = nDotHA * nDotHA;
                                            let h4 = h2 * h2;
                                            let h12 = h4 * h4 * h4;
                                            let sA = (fastSpecPow(nDotHA, tableAccentSpecPow) * 0.72 + h12 * 0.28) * tableAccentSpecScale * aPow;
                                            accentSpec = accentSpec + aColP.rgb * sA;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    let ambTint = mix(vec3<f32>(1.0), uniforms.ambientLight.rgb * 2.1, clamp(darkness * 0.65 * (1.0 - effFalloff), 0.0, 0.65));
                    let cloudCoolTint = mix(vec3<f32>(1.0), vec3<f32>(0.90, 0.95, 1.04), cloudShade * 0.65);
                    let lChroma = max(uniforms.lightColor.r, max(uniforms.lightColor.g, uniforms.lightColor.b))
                                - min(uniforms.lightColor.r, min(uniforms.lightColor.g, uniforms.lightColor.b));
                    let tintWeight = mix(0.45, 0.72, smoothstep(0.18, 0.75, lChroma));
                    let tint = mix(ambTint, uniforms.lightColor.rgb, clamp(effFalloff * tintWeight * strength, 0.0, 1.0)) * cloudCoolTint;
                    if (accentCount > 0u) {
                        let baseLit = col.rgb * gain * tint + specHighlight * gobo;
                        let accentGoboDiff = mix(0.16, 1.0, gobo);
                        let neonLit = col.rgb * (accentDiffuse * accentGoboDiff) + accentSpec * gobo;
                        let combined = baseLit + neonLit;
                        let excess = max(combined - vec3<f32>(0.85), vec3<f32>(0.0));
                        let mapped = combined / (vec3<f32>(1.0) + excess * 0.62);
                        col = vec4<f32>(clamp(mapped, vec3<f32>(0.0), vec3<f32>(1.0)), col.a);
                    } else {
                        col = vec4<f32>(clamp(col.rgb * gain * tint + specHighlight * gobo, vec3<f32>(0.0), vec3<f32>(1.0)), col.a);
                    }
                }
                if (uniforms.gamma > 1.05) {
                    return vec4<f32>(pow(col.rgb, vec3<f32>(uniforms.gamma)), col.a);
                }
                return col;
            }

            @fragment
            fn fs_shadow(in: VertexOutput) -> @location(0) vec4<f32> {
                let isSceneLit = (in.mode & 16u) != 0u;
                let outset = in.uv.y;
                let hasShadowVec = abs(in.localUV.x) < 9000.0;
                var finalAlpha = 0.0;
                var contactFactor = 0.0;
                if (outset > 0.5) {
                    let baseHalf = max(vec2<f32>(0.0, 0.0), in.halfSize - vec2<f32>(outset, outset));
                    let baseRad = min(in.radius, min(baseHalf.x, baseHalf.y));
                    let sdf = evalShadowSdf(in.localPos, baseHalf, baseRad, in.radius);
                    var effOutset = outset;
                    if (hasShadowVec) {
                        let casterSdf = evalShadowSdf(in.localPos + in.localUV, baseHalf, baseRad, in.radius);
                        contactFactor = 1.0 - smoothstep(0.0, max(5.0, outset * 1.6), max(0.0, casterSdf));
                        effOutset = mix(outset, min(outset, 2.2), contactFactor * 0.72);
                    }
                    let innerSoft = effOutset * 0.35;
                    let invSpan = 1.0 / (effOutset + innerSoft);
                    let t = clamp((effOutset - sdf) * invSpan, 0.0, 1.0);
                    let alpha = t * t * (3.0 - 2.0 * t);
                    finalAlpha = in.color.a * alpha * (1.0 + contactFactor * 0.16);
                } else {
                    let q = abs(in.localPos) - in.halfSize + vec2<f32>(in.radius, in.radius);
                    let dist = length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - in.radius;
                    finalAlpha = in.color.a * clamp(0.5 - dist, 0.0, 1.0);
                }
                if (isSceneLit && outset > 0.5) {
                    let goboBoardPos = toBoardSpace(in.worldPos);
                    let gobo = evalGoboMaskBoard(goboBoardPos, 0.0, true);
                    let contactKeep = select(0.25, 0.48, hasShadowVec) * contactFactor;
                    let dirScale = mix(0.28, 1.0, gobo);
                    finalAlpha = clamp(finalAlpha * mix(dirScale, 1.0, contactKeep), 0.0, 0.92);
                }
                if (finalAlpha <= 0.001) {
                    discard;
                }
                return vec4<f32>(finalAlpha, 0.0, 0.0, 1.0);
            }
        )";

        WGPUShaderSourceWGSL wgslDesc{};
        wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
        wgslDesc.code = makeWgpuStringView(wgslSource.c_str());

        WGPUShaderModuleDescriptor smDesc{};
        smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
        WGPUShaderModule shaderModule = wgpuDeviceCreateShaderModule(device_, &smDesc);

        // Vertex layout
        WGPUVertexAttribute attribs[6]{};
        attribs[0].format = WGPUVertexFormat_Float32x2; // position
        attribs[0].offset = 0;
        attribs[0].shaderLocation = 0;

        attribs[1].format = WGPUVertexFormat_Float32x2; // uv
        attribs[1].offset = offsetof(Vertex2D, u);
        attribs[1].shaderLocation = 1;

        attribs[2].format = WGPUVertexFormat_Uint32;     // color
        attribs[2].offset = offsetof(Vertex2D, color);
        attribs[2].shaderLocation = 2;

        attribs[3].format = WGPUVertexFormat_Uint32;     // mode
        attribs[3].offset = offsetof(Vertex2D, mode);
        attribs[3].shaderLocation = 3;

        attribs[4].format = WGPUVertexFormat_Float32x2; // pad / local coordinates
        attribs[4].offset = offsetof(Vertex2D, pad);
        attribs[4].shaderLocation = 4;

        attribs[5].format = WGPUVertexFormat_Float32x2; // localUV for edge bevels & rim lighting
        attribs[5].offset = offsetof(Vertex2D, localUV);
        attribs[5].shaderLocation = 5;

        WGPUVertexBufferLayout vbLayout{};
        vbLayout.arrayStride = sizeof(Vertex2D);
        vbLayout.stepMode = WGPUVertexStepMode_Vertex;
        vbLayout.attributeCount = 6;
        vbLayout.attributes = attribs;

        WGPURenderPipelineDescriptor plDesc{};
        plDesc.vertex.module = shaderModule;
        plDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
        plDesc.vertex.bufferCount = 1;
        plDesc.vertex.buffers = &vbLayout;

        WGPUColorTargetState colorTarget{};
        colorTarget.format = surfaceFormat_;
        
        WGPUBlendState blend{};
        blend.color.operation = WGPUBlendOperation_Add;
        blend.color.srcFactor = WGPUBlendFactor_SrcAlpha;
        blend.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
        blend.alpha.operation = WGPUBlendOperation_Add;
        blend.alpha.srcFactor = WGPUBlendFactor_One;
        blend.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
        colorTarget.blend = &blend;
        colorTarget.writeMask = WGPUColorWriteMask_All;

        WGPUFragmentState fragment{};
        fragment.module = shaderModule;
        fragment.entryPoint = makeWgpuStringView("fs_main");
        fragment.targetCount = 1;
        fragment.targets = &colorTarget;

        plDesc.fragment = &fragment;
        plDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
        plDesc.primitive.stripIndexFormat = WGPUIndexFormat_Undefined;
        plDesc.primitive.frontFace = WGPUFrontFace_CCW;
        plDesc.primitive.cullMode = WGPUCullMode_None;
        plDesc.multisample.count = 1;
        plDesc.multisample.mask = ~0u;
        plDesc.multisample.alphaToCoverageEnabled = false;

        pipeline1x_ = wgpuDeviceCreateRenderPipeline(device_, &plDesc);

        // Max-blend pipeline for unified shadow layer (half-res 1x R8Unorm offscreen shadow mask)
        WGPUBlendState maxBlend{};
        maxBlend.color.operation = WGPUBlendOperation_Max;
        maxBlend.color.srcFactor = WGPUBlendFactor_One;
        maxBlend.color.dstFactor = WGPUBlendFactor_One;
        maxBlend.alpha.operation = WGPUBlendOperation_Max;
        maxBlend.alpha.srcFactor = WGPUBlendFactor_One;
        maxBlend.alpha.dstFactor = WGPUBlendFactor_One;
        colorTarget.format = WGPUTextureFormat_R8Unorm;
        colorTarget.blend = &maxBlend;
        colorTarget.writeMask = WGPUColorWriteMask_Red;
        fragment.entryPoint = makeWgpuStringView("fs_shadow");
        plDesc.multisample.count = 1;
        shadowPipeline1x_ = wgpuDeviceCreateRenderPipeline(device_, &plDesc);
        colorTarget.format = surfaceFormat_;
        colorTarget.blend = &blend;
        colorTarget.writeMask = WGPUColorWriteMask_All;
        fragment.entryPoint = makeWgpuStringView("fs_main");

        // 1. Create font atlas texture (1024x1024 R8Unorm)
        WGPUTextureDescriptor texDesc{};
        texDesc.dimension = WGPUTextureDimension_2D;
        texDesc.size = WGPUExtent3D{ 1024, 1024, 1 };
        texDesc.format = WGPUTextureFormat_R8Unorm;
        texDesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
        texDesc.mipLevelCount = 1;
        texDesc.sampleCount = 1;
        fontTexture_ = wgpuDeviceCreateTexture(device_, &texDesc);
        if (!fontTexture_) return;

        WGPUTextureViewDescriptor tvDesc{};
        tvDesc.format = WGPUTextureFormat_R8Unorm;
        tvDesc.dimension = WGPUTextureViewDimension_2D;
        tvDesc.baseMipLevel = 0;
        tvDesc.mipLevelCount = 1;
        tvDesc.baseArrayLayer = 0;
        tvDesc.arrayLayerCount = 1;
        tvDesc.aspect = WGPUTextureAspect_All;
        fontTextureView_ = wgpuTextureCreateView(fontTexture_, &tvDesc);

        // 2. Create RGBA texture for rasterized SVG bitmaps & icons & card atlas (4096x4096 RGBA8Unorm, GPU bakeable + compute mipmapped)
        WGPUTextureDescriptor rgbaTexDesc{};
        rgbaTexDesc.dimension = WGPUTextureDimension_2D;
        rgbaTexDesc.size = WGPUExtent3D{ 4096, 4096, 1 };
        rgbaTexDesc.format = WGPUTextureFormat_RGBA8Unorm;
        rgbaTexDesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst |
                            WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_StorageBinding;
        rgbaTexDesc.mipLevelCount = kCardAtlasMips;
        rgbaTexDesc.sampleCount = 1;
        rgbaTexture_ = wgpuDeviceCreateTexture(device_, &rgbaTexDesc);
        if (!rgbaTexture_) return;

        WGPUTextureViewDescriptor rtvDesc{};
        rtvDesc.format = WGPUTextureFormat_RGBA8Unorm;
        rtvDesc.dimension = WGPUTextureViewDimension_2D;
        rtvDesc.baseMipLevel = 0;
        rtvDesc.mipLevelCount = kCardAtlasMips;
        rtvDesc.baseArrayLayer = 0;
        rtvDesc.arrayLayerCount = 1;
        rtvDesc.aspect = WGPUTextureAspect_All;
        rgbaTextureView_ = wgpuTextureCreateView(rgbaTexture_, &rtvDesc);

        rtvDesc.mipLevelCount = 1;
        rgbaTextureMip0View_ = wgpuTextureCreateView(rgbaTexture_, &rtvDesc);

        // 3. Create dedicated Background / Large Surface Texture (2048x2048 RGBA8Unorm, GPU bakeable + compute writable)
        WGPUTextureDescriptor bgTexDesc = rgbaTexDesc;
        bgTexDesc.size = WGPUExtent3D{ 2048, 2048, 1 };
        bgTexDesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst |
                          WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_StorageBinding;
        bgTexDesc.mipLevelCount = 1;
        bgTexture_ = wgpuDeviceCreateTexture(device_, &bgTexDesc);
        if (!bgTexture_) return;
        bgTextureView_ = wgpuTextureCreateView(bgTexture_, &rtvDesc);

        // 3b. Companion Background Material Texture (2048x2048 RGBA8Unorm: R=nx, G=ny, B=roughness, A=micro-height)
        bgMaterialTexture_ = wgpuDeviceCreateTexture(device_, &bgTexDesc);
        if (!bgMaterialTexture_) return;
        bgMaterialView_ = wgpuTextureCreateView(bgMaterialTexture_, &rtvDesc);

        WGPUSamplerDescriptor sampDesc{};
        sampDesc.addressModeU = WGPUAddressMode_ClampToEdge;
        sampDesc.addressModeV = WGPUAddressMode_ClampToEdge;
        sampDesc.addressModeW = WGPUAddressMode_ClampToEdge;
        sampDesc.magFilter = WGPUFilterMode_Linear;
        sampDesc.minFilter = WGPUFilterMode_Linear;
        sampDesc.mipmapFilter = WGPUMipmapFilterMode_Linear;
        sampDesc.lodMinClamp = 0.0f;
        sampDesc.lodMaxClamp = 32.0f;
        sampDesc.maxAnisotropy = 1;
        fontSampler_ = wgpuDeviceCreateSampler(device_, &sampDesc);

        // 4. Create seamless tileable 512x512 RGBA8Unorm mipmapped atmosphere texture + Repeat sampler
        //    R = drifting cloud noise, G = upper tree canopy, B = lower branches/leaves, A = connected lower twig filigree
        {
            constexpr uint32_t kAtmoSize = 512;
            constexpr uint32_t kAtmoMips = 6; // 512 -> 256 -> 128 -> 64 -> 32 -> 16 for free trilinear softness
            WGPUTextureDescriptor cDesc{};
            cDesc.dimension = WGPUTextureDimension_2D;
            cDesc.size = WGPUExtent3D{ kAtmoSize, kAtmoSize, 1 };
            cDesc.format = WGPUTextureFormat_RGBA8Unorm;
            cDesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst | WGPUTextureUsage_StorageBinding;
            cDesc.mipLevelCount = kAtmoMips;
            cDesc.sampleCount = 1;
            cloudTexture_ = wgpuDeviceCreateTexture(device_, &cDesc);
            if (!cloudTexture_) return;

            WGPUTextureViewDescriptor cViewDesc{};
            cViewDesc.format = WGPUTextureFormat_RGBA8Unorm;
            cViewDesc.dimension = WGPUTextureViewDimension_2D;
            cViewDesc.baseMipLevel = 0;
            cViewDesc.mipLevelCount = kAtmoMips;
            cViewDesc.baseArrayLayer = 0;
            cViewDesc.arrayLayerCount = 1;
            cViewDesc.aspect = WGPUTextureAspect_All;
            cloudTextureView_ = wgpuTextureCreateView(cloudTexture_, &cViewDesc);

            WGPUSamplerDescriptor cSampDesc = sampDesc;
            cSampDesc.addressModeU = WGPUAddressMode_Repeat;
            cSampDesc.addressModeV = WGPUAddressMode_Repeat;
            cSampDesc.addressModeW = WGPUAddressMode_Repeat;
            cSampDesc.mipmapFilter = WGPUMipmapFilterMode_Linear;
            cSampDesc.lodMinClamp = 0.0f;
            cSampDesc.lodMaxClamp = static_cast<float>(kAtmoMips - 1);
            cloudSampler_ = wgpuDeviceCreateSampler(device_, &cSampDesc);

            auto hash2 = [](int x, int y, int period) noexcept -> float {
                int px = ((x % period) + period) % period;
                int py = ((y % period) + period) % period;
                uint32_t h = static_cast<uint32_t>(px * 374761393 + py * 668265263);
                h = (h ^ (h >> 13)) * 1274126177u;
                return static_cast<float>((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
            };
            auto tileNoise = [&](float u, float v, int period) noexcept -> float {
                float fx = u * static_cast<float>(period);
                float fy = v * static_cast<float>(period);
                int ix = static_cast<int>(std::floor(fx));
                int iy = static_cast<int>(std::floor(fy));
                float tx = fx - static_cast<float>(ix);
                float ty = fy - static_cast<float>(iy);
                float sx = tx * tx * (3.0f - 2.0f * tx);
                float sy = ty * ty * (3.0f - 2.0f * ty);
                float n00 = hash2(ix, iy, period);
                float n10 = hash2(ix + 1, iy, period);
                float n01 = hash2(ix, iy + 1, period);
                float n11 = hash2(ix + 1, iy + 1, period);
                float nx0 = n00 + (n10 - n00) * sx;
                float nx1 = n01 + (n11 - n01) * sx;
                return nx0 + (nx1 - nx0) * sy;
            };

            // Toroidal foliage & branch rasterizer for seamless dappled canopy gobos
            auto wrapIdx = [](int i) noexcept -> uint32_t {
                int m = i % static_cast<int>(kAtmoSize);
                return static_cast<uint32_t>(m < 0 ? m + static_cast<int>(kAtmoSize) : m);
            };
            auto stampLeaf = [&](std::vector<float>& buf, float cx, float cy, float rx, float ry, float angle, float weight) {
                float ca = std::cos(angle);
                float sa = std::sin(angle);
                float bound = std::max(rx, ry) * 1.15f;
                int minX = static_cast<int>(std::floor((cx - bound) * kAtmoSize));
                int maxX = static_cast<int>(std::ceil((cx + bound) * kAtmoSize));
                int minY = static_cast<int>(std::floor((cy - bound) * kAtmoSize));
                int maxY = static_cast<int>(std::ceil((cy + bound) * kAtmoSize));
                for (int py = minY; py <= maxY; ++py) {
                    float dy = (static_cast<float>(py) + 0.5f) / kAtmoSize - cy;
                    uint32_t wy = wrapIdx(py);
                    for (int px = minX; px <= maxX; ++px) {
                        float dx = (static_cast<float>(px) + 0.5f) / kAtmoSize - cx;
                        float lx = (dx * ca + dy * sa) / rx;
                        float ly = (-dx * sa + dy * ca) / ry;
                        // Pointed ovate leaf profile (pinches gently toward both ends)
                        float pinch = 1.0f - 0.32f * lx * lx;
                        float d2 = lx * lx + (ly * ly) / std::max(0.25f, pinch * pinch);
                        if (d2 < 1.0f) {
                            float edge = 1.0f - d2;
                            float val = std::min(1.0f, edge * 2.2f) * weight;
                            uint32_t idx = wy * kAtmoSize + wrapIdx(px);
                            buf[idx] = std::max(buf[idx], val);
                        }
                    }
                }
            };
            auto stampBranch = [&](std::vector<float>& buf, float x0, float y0, float cx, float cy, float x1, float y1, float r0, float r1, float weight) {
                constexpr int kSteps = 32;
                for (int s = 0; s <= kSteps; ++s) {
                    float t = static_cast<float>(s) / static_cast<float>(kSteps);
                    float it = 1.0f - t;
                    float bx = it * it * x0 + 2.0f * it * t * cx + t * t * x1;
                    float by = it * it * y0 + 2.0f * it * t * cy + t * t * y1;
                    float rad = r0 + (r1 - r0) * t;
                    int minX = static_cast<int>(std::floor((bx - rad) * kAtmoSize));
                    int maxX = static_cast<int>(std::ceil((bx + rad) * kAtmoSize));
                    int minY = static_cast<int>(std::floor((by - rad) * kAtmoSize));
                    int maxY = static_cast<int>(std::ceil((by + rad) * kAtmoSize));
                    float invR = 1.0f / std::max(rad, 0.0005f);
                    for (int py = minY; py <= maxY; ++py) {
                        float dy = (static_cast<float>(py) + 0.5f) / kAtmoSize - by;
                        uint32_t wy = wrapIdx(py);
                        for (int px = minX; px <= maxX; ++px) {
                            float dx = (static_cast<float>(px) + 0.5f) / kAtmoSize - bx;
                            float d = std::sqrt(dx * dx + dy * dy) * invR;
                            if (d < 1.0f) {
                                float val = std::min(1.0f, (1.0f - d) * 2.4f) * weight;
                                uint32_t idx = wy * kAtmoSize + wrapIdx(px);
                                buf[idx] = std::max(buf[idx], val);
                            }
                        }
                    }
                }
            };
            auto blurToroidal = [&](std::vector<float>& buf, int radius) {
                std::vector<float> tmp(kAtmoSize * kAtmoSize, 0.0f);
                const float invW = 1.0f / static_cast<float>(radius * 2 + 1);
                for (uint32_t y = 0; y < kAtmoSize; ++y) {
                    const uint32_t row = y * kAtmoSize;
                    for (uint32_t x = 0; x < kAtmoSize; ++x) {
                        float sum = 0.0f;
                        for (int dx = -radius; dx <= radius; ++dx) {
                            sum += buf[row + wrapIdx(static_cast<int>(x) + dx)];
                        }
                        tmp[row + x] = sum * invW;
                    }
                }
                for (uint32_t y = 0; y < kAtmoSize; ++y) {
                    const uint32_t row = y * kAtmoSize;
                    for (uint32_t x = 0; x < kAtmoSize; ++x) {
                        float sum = 0.0f;
                        for (int dy = -radius; dy <= radius; ++dy) {
                            sum += tmp[wrapIdx(static_cast<int>(y) + dy) * kAtmoSize + x];
                        }
                        buf[row + x] = sum * invW;
                    }
                }
            };
            auto bakeCanopyLayer = [&](std::vector<float>& buf, uint32_t seed, int branchCount, int clusterCount, int leavesPerCluster, float leafScale, float branchThick, int blurRadius) {
                uint32_t rng = seed;
                auto nextF = [&]() noexcept -> float {
                    rng = rng * 1664525u + 1013904223u;
                    return static_cast<float>((rng >> 8) & 0x00FFFFFFu) / 16777215.0f;
                };
                // Organic sweeping branches with clustered foliage along their length
                for (int b = 0; b < branchCount; ++b) {
                    float x0 = nextF();
                    float y0 = nextF();
                    float ang = nextF() * 6.2831853f;
                    float len = 0.24f + nextF() * 0.26f;
                    float x1 = x0 + std::cos(ang) * len;
                    float y1 = y0 + std::sin(ang) * len;
                    float perp = ang + 1.5707963f;
                    float bend = (nextF() - 0.5f) * 0.14f;
                    float cx = 0.5f * (x0 + x1) + std::cos(perp) * bend;
                    float cy = 0.5f * (y0 + y1) + std::sin(perp) * bend;
                    stampBranch(buf, x0, y0, cx, cy, x1, y1, branchThick, branchThick * 0.28f, 0.95f);

                    // Twig offshoots & leaf clusters along the branch
                    for (int c = 0; c < clusterCount; ++c) {
                        float t = 0.22f + 0.78f * nextF();
                        float it = 1.0f - t;
                        float px = it * it * x0 + 2.0f * it * t * cx + t * t * x1;
                        float py = it * it * y0 + 2.0f * it * t * cy + t * t * y1;
                        float offAng = ang + (nextF() - 0.5f) * 2.4f;
                        float offDist = (0.02f + nextF() * 0.065f) * leafScale;
                        float clx = px + std::cos(offAng) * offDist;
                        float cly = py + std::sin(offAng) * offDist;
                        for (int l = 0; l < leavesPerCluster; ++l) {
                            float la = nextF() * 6.2831853f;
                            float lr = nextF() * 0.055f * leafScale;
                            float lx = clx + std::cos(la) * lr;
                            float ly = cly + std::sin(la) * lr;
                            float rx = (0.020f + nextF() * 0.024f) * leafScale;
                            float ry = rx * (0.42f + nextF() * 0.26f);
                            float rot = offAng + (nextF() - 0.5f) * 1.9f;
                            stampLeaf(buf, lx, ly, rx, ry, rot, 0.78f + nextF() * 0.22f);
                        }
                    }
                }
                if (blurRadius > 0) {
                    blurToroidal(buf, blurRadius);
                    blurToroidal(buf, std::max(1, blurRadius - 1));
                }
            };

            std::vector<float> upperCanopy(kAtmoSize * kAtmoSize, 0.0f);
            std::vector<float> lowerCanopy(kAtmoSize * kAtmoSize, 0.0f);
            std::vector<float> fineCanopy(kAtmoSize * kAtmoSize, 0.0f);
            // Stamp raw canopy silhouettes on CPU; offload toroidal blurs, 4-octave tile noise, and 6-level mip chain to WebGPU compute
            const bool useComputeAtmo = ensureMipmapComputePipeline();
            bakeCanopyLayer(upperCanopy, 0xA17C3E29u, 9,  4, 7, 1.05f, 0.0085f, useComputeAtmo ? 0 : 4);
            bakeCanopyLayer(lowerCanopy, 0x5B92D417u, 11, 4, 6, 0.80f, 0.0060f, useComputeAtmo ? 0 : 3);
            bakeCanopyLayer(fineCanopy,  0xD34F8A61u, 14, 3, 4, 0.52f, 0.0038f, useComputeAtmo ? 0 : 2);

            std::vector<uint8_t> mipBytes(kAtmoSize * kAtmoSize * 4u);
            if (useComputeAtmo) {
                for (uint32_t idx = 0; idx < kAtmoSize * kAtmoSize; ++idx) {
                    mipBytes[idx * 4u + 0u] = 0u;
                    mipBytes[idx * 4u + 1u] = static_cast<uint8_t>(std::clamp(upperCanopy[idx] * 255.0f, 0.0f, 255.0f));
                    mipBytes[idx * 4u + 2u] = static_cast<uint8_t>(std::clamp(lowerCanopy[idx] * 255.0f, 0.0f, 255.0f));
                    mipBytes[idx * 4u + 3u] = static_cast<uint8_t>(std::clamp(fineCanopy[idx] * 255.0f, 0.0f, 255.0f));
                }
                WGPUTexelCopyTextureInfo dst{};
                dst.texture = cloudTexture_;
                dst.mipLevel = 0;
                dst.origin = WGPUOrigin3D{ 0, 0, 0 };
                dst.aspect = WGPUTextureAspect_All;
                WGPUTexelCopyBufferLayout layout{};
                layout.bytesPerRow = kAtmoSize * 4u;
                layout.rowsPerImage = kAtmoSize;
                WGPUExtent3D writeSize{ kAtmoSize, kAtmoSize, 1 };
                wgpuQueueWriteTexture(queue_, &dst, mipBytes.data(), mipBytes.size(), &layout, &writeSize);

                if (!bakeCloudTextureCompute(kAtmoSize, kAtmoMips)) {
                    // Graceful CPU fallback if compute bake fails on an exotic driver
                    blurToroidal(upperCanopy, 4); blurToroidal(upperCanopy, 3);
                    blurToroidal(lowerCanopy, 3); blurToroidal(lowerCanopy, 2);
                    blurToroidal(fineCanopy,  2); blurToroidal(fineCanopy,  1);
                    for (uint32_t y = 0; y < kAtmoSize; ++y) {
                        float v = static_cast<float>(y) / static_cast<float>(kAtmoSize);
                        for (uint32_t x = 0; x < kAtmoSize; ++x) {
                            float u = static_cast<float>(x) / static_cast<float>(kAtmoSize);
                            float n = tileNoise(u, v, 4) * 0.50f
                                    + tileNoise(u, v, 8) * 0.28f
                                    + tileNoise(u, v, 16) * 0.14f
                                    + tileNoise(u, v, 32) * 0.08f;
                            const uint32_t idx = y * kAtmoSize + x;
                            mipBytes[idx * 4u + 0u] = static_cast<uint8_t>(std::clamp(n * 255.0f, 0.0f, 255.0f));
                            mipBytes[idx * 4u + 1u] = static_cast<uint8_t>(std::clamp(upperCanopy[idx] * 255.0f, 0.0f, 255.0f));
                            mipBytes[idx * 4u + 2u] = static_cast<uint8_t>(std::clamp(lowerCanopy[idx] * 255.0f, 0.0f, 255.0f));
                            mipBytes[idx * 4u + 3u] = static_cast<uint8_t>(std::clamp(fineCanopy[idx] * 255.0f, 0.0f, 255.0f));
                        }
                    }
                    uint32_t mipW = kAtmoSize;
                    uint32_t mipH = kAtmoSize;
                    for (uint32_t mip = 0; mip < kAtmoMips; ++mip) {
                        dst.mipLevel = mip;
                        layout.bytesPerRow = mipW * 4u;
                        layout.rowsPerImage = mipH;
                        writeSize = WGPUExtent3D{ mipW, mipH, 1 };
                        wgpuQueueWriteTexture(queue_, &dst, mipBytes.data(), mipBytes.size(), &layout, &writeSize);
                        if (mip + 1 < kAtmoMips) {
                            const uint32_t nextW = std::max(1u, mipW / 2u);
                            const uint32_t nextH = std::max(1u, mipH / 2u);
                            std::vector<uint8_t> nextBytes(nextW * nextH * 4u);
                            for (uint32_t y = 0; y < nextH; ++y) {
                                const uint32_t sy0 = (y * 2u) % mipH;
                                const uint32_t sy1 = (y * 2u + 1u) % mipH;
                                for (uint32_t x = 0; x < nextW; ++x) {
                                    const uint32_t sx0 = (x * 2u) % mipW;
                                    const uint32_t sx1 = (x * 2u + 1u) % mipW;
                                    const size_t i00 = (sy0 * mipW + sx0) * 4u;
                                    const size_t i10 = (sy0 * mipW + sx1) * 4u;
                                    const size_t i01 = (sy1 * mipW + sx0) * 4u;
                                    const size_t i11 = (sy1 * mipW + sx1) * 4u;
                                    const size_t outI = (y * nextW + x) * 4u;
                                    for (size_t c = 0; c < 4u; ++c) {
                                        uint32_t sum = mipBytes[i00 + c] + mipBytes[i10 + c] + mipBytes[i01 + c] + mipBytes[i11 + c];
                                        nextBytes[outI + c] = static_cast<uint8_t>((sum + 2u) >> 2u);
                                    }
                                }
                            }
                            mipBytes.swap(nextBytes);
                            mipW = nextW;
                            mipH = nextH;
                        }
                    }
                }
            } else {
                for (uint32_t y = 0; y < kAtmoSize; ++y) {
                    float v = static_cast<float>(y) / static_cast<float>(kAtmoSize);
                    for (uint32_t x = 0; x < kAtmoSize; ++x) {
                        float u = static_cast<float>(x) / static_cast<float>(kAtmoSize);
                        float n = tileNoise(u, v, 4) * 0.50f
                                + tileNoise(u, v, 8) * 0.28f
                                + tileNoise(u, v, 16) * 0.14f
                                + tileNoise(u, v, 32) * 0.08f;
                        const uint32_t idx = y * kAtmoSize + x;
                        mipBytes[idx * 4u + 0u] = static_cast<uint8_t>(std::clamp(n * 255.0f, 0.0f, 255.0f));
                        mipBytes[idx * 4u + 1u] = static_cast<uint8_t>(std::clamp(upperCanopy[idx] * 255.0f, 0.0f, 255.0f));
                        mipBytes[idx * 4u + 2u] = static_cast<uint8_t>(std::clamp(lowerCanopy[idx] * 255.0f, 0.0f, 255.0f));
                        mipBytes[idx * 4u + 3u] = static_cast<uint8_t>(std::clamp(fineCanopy[idx] * 255.0f, 0.0f, 255.0f));
                    }
                }

                // Upload mip 0 and generate toroidal 2x2 downsampled mips 1..(kAtmoMips-1)
                uint32_t mipW = kAtmoSize;
                uint32_t mipH = kAtmoSize;
                for (uint32_t mip = 0; mip < kAtmoMips; ++mip) {
                    WGPUTexelCopyTextureInfo dst{};
                    dst.texture = cloudTexture_;
                    dst.mipLevel = mip;
                    dst.origin = WGPUOrigin3D{ 0, 0, 0 };
                    dst.aspect = WGPUTextureAspect_All;
                    WGPUTexelCopyBufferLayout layout{};
                    layout.bytesPerRow = mipW * 4u;
                    layout.rowsPerImage = mipH;
                    WGPUExtent3D writeSize{ mipW, mipH, 1 };
                    wgpuQueueWriteTexture(queue_, &dst, mipBytes.data(), mipBytes.size(), &layout, &writeSize);

                    if (mip + 1 < kAtmoMips) {
                        const uint32_t nextW = std::max(1u, mipW / 2u);
                        const uint32_t nextH = std::max(1u, mipH / 2u);
                        std::vector<uint8_t> nextBytes(nextW * nextH * 4u);
                        for (uint32_t y = 0; y < nextH; ++y) {
                            const uint32_t sy0 = (y * 2u) % mipH;
                            const uint32_t sy1 = (y * 2u + 1u) % mipH;
                            for (uint32_t x = 0; x < nextW; ++x) {
                                const uint32_t sx0 = (x * 2u) % mipW;
                                const uint32_t sx1 = (x * 2u + 1u) % mipW;
                                const size_t i00 = (sy0 * mipW + sx0) * 4u;
                                const size_t i10 = (sy0 * mipW + sx1) * 4u;
                                const size_t i01 = (sy1 * mipW + sx0) * 4u;
                                const size_t i11 = (sy1 * mipW + sx1) * 4u;
                                const size_t outI = (y * nextW + x) * 4u;
                                for (size_t c = 0; c < 4u; ++c) {
                                    uint32_t sum = mipBytes[i00 + c] + mipBytes[i10 + c] + mipBytes[i01 + c] + mipBytes[i11 + c];
                                    nextBytes[outI + c] = static_cast<uint8_t>((sum + 2u) >> 2u);
                                }
                            }
                        }
                        mipBytes.swap(nextBytes);
                        mipW = nextW;
                        mipH = nextH;
                    }
                }
            }
        }

        // 5. Create 512x512 seamless tileable wet-map texture + offscreen pipeline for tabletop rain
        {
            WGPUTextureDescriptor wDesc{};
            wDesc.dimension = WGPUTextureDimension_2D;
            wDesc.size = WGPUExtent3D{ 512, 512, 1 };
            wDesc.format = WGPUTextureFormat_RGBA8Unorm;
            wDesc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
            wDesc.mipLevelCount = 1;
            wDesc.sampleCount = 1;
            wetMapTexture_ = wgpuDeviceCreateTexture(device_, &wDesc);
            if (!wetMapTexture_) return;
            WGPUTextureViewDescriptor wvDesc{};
            wvDesc.format = WGPUTextureFormat_RGBA8Unorm;
            wvDesc.dimension = WGPUTextureViewDimension_2D;
            wvDesc.baseMipLevel = 0;
            wvDesc.mipLevelCount = 1;
            wvDesc.baseArrayLayer = 0;
            wvDesc.arrayLayerCount = 1;
            wvDesc.aspect = WGPUTextureAspect_All;
            wetMapView_ = wgpuTextureCreateView(wetMapTexture_, &wvDesc);

            WGPUBufferDescriptor wUboDesc{};
            wUboDesc.size = 16; // vec4<f32>(time, rainLevel, roughness, pad)
            wUboDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            wetMapUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &wUboDesc);

            static const char* kWetMapWgsl = R"(
struct WetUniforms {
    time: f32,
    rainLevel: f32,
    roughness: f32,
    pad: f32,
};
@group(0) @binding(0) var<uniform> u: WetUniforms;

struct VsOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u);
    let y = f32(vid & 2u);
    out.pos = vec4<f32>(x * 2.0 - 1.0, 1.0 - y * 2.0, 0.0, 1.0);
    out.uv = vec2<f32>(x, y);
    return out;
}

fn rainHash3(p: vec3<f32>) -> vec3<f32> {
    var q = fract(p * vec3<f32>(0.1031, 0.1030, 0.0973));
    q = q + dot(q, q.yxz + vec3<f32>(33.33));
    return fract((q.xxy + q.yxx) * q.zyx);
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let rainLevel = clamp(u.rainLevel, 0.0, 1.0);
    if (rainLevel <= 0.004) {
        return vec4<f32>(0.5, 0.5, 0.0, 0.0);
    }
    let wetDensity = rainLevel * (0.16 + 0.84 * rainLevel);
    let absorbentW = smoothstep(0.55, 0.85, u.roughness);
    let glossFilmW = 1.0 - smoothstep(0.15, 0.45, u.roughness);
    let beadW = clamp(1.0 - absorbentW * 0.85 - glossFilmW * 0.45, 0.0, 1.0);

    var dampSpot = 0.0;
    var totalGrad = vec2<f32>(0.0, 0.0);
    var splashGlint = 0.0;

    // 2 scales on periodic grids (8x8 and 16x16) with 2x2 nearest-corner search + squared-dist reject + trig-free warp
    for (var sc = 0; sc < 2; sc = sc + 1) {
        let gridN = select(8.0, 16.0, sc == 1);
        let speedR = select(0.21, 0.32, sc == 1);
        let scOff = f32(sc) * 31.7;
        let gp = in.uv * gridN;
        let baseCell = floor(gp);
        let fracCell = fract(gp);
        let sx = select(1.0, -1.0, fracCell.x < 0.5);
        let sy = select(1.0, -1.0, fracCell.y < 0.5);

        for (var jy = 0; jy < 2; jy = jy + 1) {
            let oy = select(0.0, sy, jy == 1);
            for (var jx = 0; jx < 2; jx = jx + 1) {
                let ox = select(0.0, sx, jx == 1);
                let cellCoord = baseCell + vec2<f32>(ox, oy);
                // Wrap cell ID modulo gridN so the 512x512 texture tiles seamlessly
                let cid = cellCoord - floor(cellCoord / gridN) * gridN;
                let h0 = rainHash3(vec3<f32>(cid, scOff + 1.0));
                let cellSpeed = speedR * (0.55 + 1.20 * h0.x);
                let cyc = u.time * cellSpeed + h0.z * 13.71;
                let cycIdx = floor(cyc);
                let age = fract(cyc);
                let h1 = rainHash3(vec3<f32>(cid + vec2<f32>(cycIdx * 1.37, cycIdx * 2.19), scOff + 5.0));
                if (h1.z < wetDensity) {
                    let dropLocal = cellCoord + vec2<f32>(0.16, 0.16) + h1.xy * 0.68;
                    let diff = gp - dropLocal;
                    let dist2 = dot(diff, diff);
                    // Fast squared-distance early reject before hash #3 or sqrt
                    if (dist2 < 0.2304) { // 0.48^2
                        let h2 = rainHash3(vec3<f32>(cid * 1.73 + vec2<f32>(cycIdx * 2.41, cycIdx * 0.89), scOff + 19.0));
                        let sizeBias = h2.x * h2.x;
                        let dist = sqrt(dist2);

                        // 1. Pinpoint impact micro-splash
                        let splashDur = 0.032 + 0.028 * sizeBias;
                        if (age < splashDur) {
                            let sT = age / splashDur;
                            let corePop = exp(-dist2 * (140.0 / (0.55 + 0.90 * sizeBias))) * (1.0 - sT);
                            let crownR = sT * (0.045 + 0.065 * sizeBias);
                            let dC = dist - crownR;
                            let crownRing = exp(-dC * dC * 420.0) * (1.0 - sT) * (0.30 + 0.35 * sizeBias);
                            splashGlint = splashGlint + (corePop + crownRing) * (0.55 + 0.65 * sizeBias);
                        }

                        // 2. Absorbent surfaces: trig-free polynomial 3-lobe organic blotch
                        if (absorbentW > 0.02 && dist2 < 0.04) {
                            let invD = 1.0 / max(dist, 0.001);
                            let dx = diff.x * invD;
                            let dy = diff.y * invD;
                            // Rotate direction by hash angle without atan2/sin/cos
                            let angR = h2.y * 6.283185;
                            let cr = cos(angR);
                            let sr = sin(angR);
                            let rx = dx * cr - dy * sr;
                            let ry = dx * sr + dy * cr;
                            let lobe3 = rx * (3.0 * ry * ry - rx * rx);
                            let organicWarp = 1.0 + 0.16 * lobe3 + 0.07 * (rx * rx - ry * ry);
                            let maxSpotR = (0.032 + 0.115 * sizeBias) * organicWarp;
                            let spotR = maxSpotR * mix(0.42, 1.0, smoothstep(0.0, 0.09 + 0.06 * sizeBias, age));
                            let dryStart = 0.22 + 0.32 * sizeBias;
                            let dryFade = smoothstep(0.0, 0.02, age) * (1.0 - smoothstep(dryStart, 1.0, age));
                            let spot = (1.0 - smoothstep(spotR * 0.30, spotR, dist)) * dryFade * (0.58 + 0.52 * sizeBias);
                            dampSpot = max(dampSpot, spot);
                        }

                        // 3. Satin / painted wood: convex glossy water beads
                        if (beadW > 0.02) {
                            let beadR = (0.020 + 0.055 * sizeBias) * mix(1.0, 0.62, age);
                            if (dist < beadR) {
                                let beadDry = 0.30 + 0.35 * sizeBias;
                                let beadFade = smoothstep(0.0, 0.03, age) * (1.0 - smoothstep(beadDry, 1.0, age));
                                if (beadFade > 0.005) {
                                    let uB = dist / max(beadR, 0.004);
                                    let dome = sqrt(max(0.0, 1.0 - uB * uB));
                                    let dirB = diff / max(dist, 0.002);
                                    totalGrad = totalGrad + dirB * (uB / max(dome, 0.24)) * beadFade * beadW;
                                    dampSpot = max(dampSpot, smoothstep(1.0, 0.70, uB) * beadFade);
                                }
                            }
                        }

                        // 4. Polished / wet surfaces: thin-film micro-ripples
                        let ripDur = 0.18 + 0.16 * h2.z;
                        if (glossFilmW > 0.02 && age < ripDur) {
                            let rAge = age / ripDur;
                            let rad = rAge * (0.20 + 0.22 * sizeBias);
                            let dRing = dist - rad;
                            if (abs(dRing) < 0.08) {
                                let ringEnv = exp(-dRing * dRing * 680.0);
                                let fade = smoothstep(0.0, 0.08, rAge) * (1.0 - rAge) * (1.0 - rAge);
                                let wave = sin(dRing * 78.0) * ringEnv * fade;
                                totalGrad = totalGrad + (diff / max(dist, 0.005)) * wave * (0.65 + 0.55 * sizeBias) * glossFilmW;
                            }
                        }
                    }
                }
            }
        }
    }

    let encG = clamp(totalGrad * 0.5 + vec2<f32>(0.5, 0.5), vec2<f32>(0.0), vec2<f32>(1.0));
    return vec4<f32>(encG.x, encG.y, clamp(dampSpot, 0.0, 1.0), clamp(splashGlint * 0.72, 0.0, 1.0));
}
)";
            WGPUShaderSourceWGSL wWgsl{};
            wWgsl.chain.sType = WGPUSType_ShaderSourceWGSL;
            wWgsl.code = makeWgpuStringView(kWetMapWgsl);
            WGPUShaderModuleDescriptor wSmDesc{};
            wSmDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wWgsl);
            WGPUShaderModule wMod = wgpuDeviceCreateShaderModule(device_, &wSmDesc);
            if (wMod && wetMapUniformBuffer_) {
                WGPUColorTargetState wTarget{};
                wTarget.format = WGPUTextureFormat_RGBA8Unorm;
                wTarget.writeMask = WGPUColorWriteMask_All;
                WGPUFragmentState wFrag{};
                wFrag.module = wMod;
                wFrag.entryPoint = makeWgpuStringView("fs_main");
                wFrag.targetCount = 1;
                wFrag.targets = &wTarget;
                WGPURenderPipelineDescriptor wPl{};
                wPl.vertex.module = wMod;
                wPl.vertex.entryPoint = makeWgpuStringView("vs_main");
                wPl.primitive.topology = WGPUPrimitiveTopology_TriangleList;
                wPl.multisample.count = 1;
                wPl.multisample.mask = 0xFFFFFFFF;
                wPl.fragment = &wFrag;
                wetMapPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &wPl);
                wgpuShaderModuleRelease(wMod);
                if (wetMapPipeline_) {
                    WGPUBindGroupLayout wBgl = wgpuRenderPipelineGetBindGroupLayout(wetMapPipeline_, 0);
                    WGPUBindGroupEntry wEntry{};
                    wEntry.binding = 0;
                    wEntry.buffer = wetMapUniformBuffer_;
                    wEntry.offset = 0;
                    wEntry.size = 16;
                    WGPUBindGroupDescriptor wBgDesc{};
                    wBgDesc.layout = wBgl;
                    wBgDesc.entryCount = 1;
                    wBgDesc.entries = &wEntry;
                    wetMapBindGroup_ = wgpuDeviceCreateBindGroup(device_, &wBgDesc);
                    wgpuBindGroupLayoutRelease(wBgl);
                }
            }
        }

        if (shaderModule) {
            wgpuShaderModuleRelease(shaderModule);
        }

        // Uniform buffer for viewport, lighting, and time upload
        WGPUBufferDescriptor uboDesc{};
        uboDesc.size = sizeof(GpuUniforms);
        uboDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
        uniformBuffer_ = wgpuDeviceCreateBuffer(device_, &uboDesc);
        if (!uniformBuffer_) return;
        GpuUniforms initUbo{};
        fillGpuUniforms(initUbo, static_cast<float>(width_), static_cast<float>(height_));
        wgpuQueueWriteBuffer(queue_, uniformBuffer_, 0, &initUbo, sizeof(initUbo));

        // 6. Create 1024x576 offscreen R8Unorm Gobo Mask texture + single-triangle pre-pass pipeline
        {
            WGPUTextureDescriptor gDesc{};
            gDesc.dimension = WGPUTextureDimension_2D;
            gDesc.size = WGPUExtent3D{ 1024, 576, 1 };
            gDesc.format = WGPUTextureFormat_R8Unorm;
            gDesc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
            gDesc.mipLevelCount = 1;
            gDesc.sampleCount = 1;
            goboMaskTexture_ = wgpuDeviceCreateTexture(device_, &gDesc);
            if (!goboMaskTexture_) return;
            WGPUTextureViewDescriptor gvDesc{};
            gvDesc.format = WGPUTextureFormat_R8Unorm;
            gvDesc.dimension = WGPUTextureViewDimension_2D;
            gvDesc.baseMipLevel = 0;
            gvDesc.mipLevelCount = 1;
            gvDesc.baseArrayLayer = 0;
            gvDesc.arrayLayerCount = 1;
            gvDesc.aspect = WGPUTextureAspect_All;
            goboMaskView_ = wgpuTextureCreateView(goboMaskTexture_, &gvDesc);

            const std::string goboWgsl = std::string(R"(
struct Uniforms {
    viewport: vec2<f32>,
    gamma: f32,
    time: f32,
    lightPos: vec3<f32>,
    lightIntensity: f32,
    lightColor: vec4<f32>,
    ambientLight: vec4<f32>,
    sceneAtmosphere: vec4<f32>,
    steadyLight: vec4<f32>,
    cameraTransform: vec4<f32>,
    cloudParams: vec4<f32>,
    goboTransform: vec4<f32>,
    tableOverlayParams: vec4<f32>,
    tableOverlayTransform: vec4<f32>,
    tableOverlayExtra: vec4<f32>,
    goboMotion: vec4<f32>,
    accentMeta: vec4<f32>,
    accentPosRadius: array<vec4<f32>, 6>,
    accentColorPower: array<vec4<f32>, 6>,
    accentSpotParams: array<vec4<f32>, 6>,
};
@group(0) @binding(0) var<uniform> uniforms: Uniforms;
@group(0) @binding(1) var cloudTexture: texture_2d<f32>;
@group(0) @binding(2) var cloudSampler: sampler;

struct VsOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u);
    let y = f32(vid & 2u);
    out.pos = vec4<f32>(x * 2.0 - 1.0, 1.0 - y * 2.0, 0.0, 1.0);
    out.uv = vec2<f32>(x, y);
    return out;
}

fn goboHash11(p: f32) -> f32 {
    return fract(sin(p * 127.1 + 311.7) * 43758.5453);
}

fn goboPalmFrond(p: vec2<f32>, origin: vec2<f32>, angle: f32, scale: f32, bend: f32, phase: f32, t: f32, soft: f32) -> f32 {
    let sway = sin(t * 0.62 + phase) * 0.055 + sin(t * 1.45 + phase * 1.7) * 0.015;
    let a = angle + sway;
    let c = cos(a);
    let sA = sin(a);
    let rel = p - origin;
    let local = vec2<f32>(rel.x * c + rel.y * sA, -rel.x * sA + rel.y * c) / scale;
    let s = local.x;
    let sc = clamp(s, 0.0, 1.0);
    let spineY = bend * sc * sc + sin(t * 0.95 + phase + sc * 2.2) * 0.025 * sc * sc;
    let dy = local.y - spineY;
    let ady = abs(dy);
    let env = sin(sc * 3.14159265) * smoothstep(0.0, 0.08, s) * (1.0 - smoothstep(0.92, 1.02, s));
    let reach = 0.28 * env;
    let inLen = smoothstep(-0.02, 0.06, s) * (1.0 - smoothstep(0.94, 1.04, s));
    let stemW = 0.011 * (1.0 - sc * 0.55);
    let stemPen = mix(0.004, 0.022, soft);
    let stemOcc = (1.0 - smoothstep(max(0.0005, stemW - stemPen), stemW + stemPen, ady)) * inLen;
    let sweepS = s * 15.5 - ady * 7.5;
    let blade = abs(fract(sweepS) - 0.5);
    let bladeW = mix(0.24, 0.13, clamp(ady / max(reach, 0.001), 0.0, 1.0));
    let pen = mix(0.04, 0.22, soft);
    let inEnv = 1.0 - smoothstep(max(0.001, reach - pen * 0.25), reach + pen * 0.25, ady);
    let leafOcc = (1.0 - smoothstep(max(0.001, bladeW - pen), bladeW + pen, blade)) * inEnv * inLen;
    return 1.0 - clamp(max(leafOcc, stemOcc), 0.0, 1.0);
}
)") + R"(
fn goboRainRunner(uv: vec2<f32>, aspect: f32, cols: f32, rows: f32, speed: f32, t: f32, soft: f32) -> vec2<f32> {
    let gx = uv.x * cols * aspect;
    let colId = floor(gx);
    let h1 = goboHash11(colId * 13.7 + cols);
    let h2 = goboHash11(colId * 29.3 + cols * 2.1);
    let h3 = goboHash11(colId * 47.9 + rows * 3.3);
    let spd = speed * (0.55 + 0.85 * h1);
    let rawT = t * spd + h2 * 23.0;
    let slip = floor(rawT) + smoothstep(0.30, 0.92, fract(rawT));
    let yScroll = uv.y * rows - slip * 0.48 + h3 * 11.0;
    let rowId = floor(yScroll);
    let fy = fract(yScroll);
    let cellH = goboHash11(colId * 17.3 + rowId * 53.1 + cols * 3.7);
    let dropActive = select(0.0, 1.0, cellH >= 0.44);
    let jitterX = (goboHash11(colId * 31.7 + rowId * 19.1) - 0.5) * 0.34;
    let wiggle = sin(uv.y * 26.0 + h1 * 6.2831853 + rowId * 2.3) * 0.11
               + sin(uv.y * 57.0 + h2 * 6.2831853) * 0.045;
    let fx = fract(gx) - 0.5 - jitterX + wiggle;

    let sizeVar = 0.75 + 0.55 * goboHash11(colId * 41.3 + rowId * 11.7);
    let cellRatio = (cols * aspect) / max(rows, 0.5);
    let dyHead = (fy - 0.78) * cellRatio;
    let dHead = length(vec2<f32>(fx, dyHead * 0.74));
    let rainSoft = clamp(0.32 + soft * 0.68, 0.32, 1.0);
    let rDrop = (0.16 + 0.09 * rainSoft) * sizeVar;
    let pen = mix(0.14, 0.36, rainSoft);

    let outerM = 1.0 - smoothstep(max(0.001, rDrop - pen * 0.55), rDrop + pen, dHead);
    let innerH = smoothstep(rDrop * 0.15, rDrop * 0.92, dHead);
    let headRing = outerM * mix(0.28, 0.85, innerH);
    let dCaustic = length(vec2<f32>(fx, dyHead - rDrop * 0.24)) / max(rDrop * mix(0.85, 1.45, rainSoft), 0.02);
    let headCaustic = exp(-dCaustic * dCaustic * 2.2) * mix(0.82, 0.32, rainSoft);

    let wakeEnv = smoothstep(0.12, 0.72, fy) * (1.0 - smoothstep(0.73, 0.82, fy));
    let wakeCell = fract(fy * 6.5 + h3 * 7.0) - 0.5;
    let wakeD = length(vec2<f32>(fx * 2.0, wakeCell * 0.88));
    let wakeRing = (1.0 - smoothstep(0.05, 0.24 + pen * 0.65, wakeD)) * wakeEnv * 0.40;
    let wakeCaustic = exp(-wakeD * wakeD * mix(28.0, 10.0, rainSoft)) * wakeEnv * mix(0.38, 0.16, rainSoft);

    return vec2<f32>(max(headRing, wakeRing), max(headCaustic, wakeCaustic)) * dropActive;
}

fn goboStaticMicroDrops(uv: vec2<f32>, aspect: f32, scale: f32, t: f32, soft: f32) -> vec2<f32> {
    let p = vec2<f32>(uv.x * scale * aspect, uv.y * scale);
    let id = floor(p);
    let f = fract(p);
    let h1 = goboHash11(id.x * 19.3 + id.y * 47.1 + scale);
    let h2 = goboHash11(id.x * 37.7 + id.y * 13.9 + scale * 1.7);
    let h3 = goboHash11(id.x * 61.1 + id.y * 29.3);
    let isDrop = select(0.0, 1.0, h1 >= 0.50);
    let center = vec2<f32>(0.22 + 0.56 * h2, 0.22 + 0.56 * h3);
    let dVec = f - center;
    let d = length(dVec);
    let life = 0.55 + 0.45 * sin(t * (0.14 + 0.22 * h1) + h2 * 6.2831853);
    let rainSoft = clamp(0.36 + soft * 0.64, 0.36, 1.0);
    let r = (0.11 + 0.14 * h3) * mix(0.85, 1.30, rainSoft) * mix(0.75, 1.0, life);
    let pen = mix(0.16, 0.40, rainSoft);
    let ring = (1.0 - smoothstep(max(0.001, r - pen * 0.5), r + pen, d)) * mix(0.35, 0.80, smoothstep(r * 0.15, r * 0.90, d));
    let dC = length(dVec - vec2<f32>(0.0, r * 0.18)) / max(r * mix(0.95, 1.55, rainSoft), 0.02);
    let caustic = exp(-dC * dC * 2.4) * mix(0.68, 0.22, rainSoft);
    let defocusFade = mix(0.85, 0.38, soft);
    return vec2<f32>(ring, caustic) * isDrop * life * defocusFade;
}

fn goboRainGlassMod(uv: vec2<f32>, aspect: f32, t: f32, soft: f32) -> f32 {
    let r1 = goboRainRunner(uv, aspect, 30.0, 5.2, 0.62, t, soft);
    let r2 = goboRainRunner(uv + vec2<f32>(0.37, 0.19), aspect, 48.0, 8.2, 0.44, t, soft);
    let m1 = goboStaticMicroDrops(uv + vec2<f32>(0.13, 0.29), aspect, 44.0, t, soft);
    let shadow = clamp(max(r1.x, max(r2.x * 0.72, m1.x * 0.52)), 0.0, 1.0);
    let caustic = clamp(max(r1.y, max(r2.y * 0.68, m1.y * 0.48)), 0.0, 1.0);
    return clamp(1.0 - shadow * mix(0.38, 0.18, soft) + caustic * mix(0.30, 0.12, soft), 0.55, 1.32);
}

fn goboCausticLayer(uv: vec2<f32>, t: f32) -> f32 {
    let p = uv + vec2<f32>(sin(uv.y * 1.3 + t * 0.9), cos(uv.x * 1.3 - t * 0.8)) * 0.48;
    let q = p + vec2<f32>(cos(p.y * 1.9 - t * 1.1), sin(p.x * 1.9 + t * 0.7)) * 0.36;
    let w = abs(sin(q.x) + cos(q.y));
    return clamp(1.0 - w * 0.55, 0.0, 1.0);
}
)" + R"(
@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let goboType = uniforms.sceneAtmosphere.x;
    if (goboType < 0.5) {
        return vec4<f32>(1.0 / 1.5, 0.0, 0.0, 1.0);
    }
    let baseProj = in.uv * 1.40 - vec2<f32>(0.20, 0.20);
    let soft = clamp(uniforms.sceneAtmosphere.y, 0.05, 1.0);
    let refAspect = 16.0 / 9.0;
    let winAspect = uniforms.viewport.x / max(uniforms.viewport.y, 1.0);
    let fitScale = max(1.0, refAspect / max(winAspect, 0.01));

    let gOffset = uniforms.goboTransform.xy;
    let gScale = max(uniforms.goboTransform.z, 0.1);
    let gRot = uniforms.goboTransform.w;
    let gp = baseProj - vec2<f32>(0.5, 0.5) - gOffset;
    var iso = vec2<f32>(gp.x * winAspect * fitScale, gp.y * fitScale);
    if (abs(gRot) > 0.0005) {
        let rc = cos(gRot);
        let rs = sin(gRot);
        iso = vec2<f32>(iso.x * rc - iso.y * rs, iso.x * rs + iso.y * rc);
    }
    iso = iso / gScale;
    let proj = vec2<f32>(iso.x / refAspect, iso.y) + vec2<f32>(0.5, 0.5);
    let aspect = refAspect;

    var goboMask = 1.0;
    if (goboType >= 0.5 && goboType < 1.5) {
        let c = cos(0.46);
        let s = sin(0.46);
        let p = proj - vec2<f32>(0.5, 0.5);
        let rp = vec2<f32>(p.x * c - p.y * s, p.x * s + p.y * c) + vec2<f32>(0.5, 0.5);
        let pen = mix(0.014, 0.09, soft);
        let barX = abs(fract(rp.x * 2.15 + 0.12) - 0.5);
        let barY = abs(fract(rp.y * 1.65 + 0.20) - 0.5);
        let mx = smoothstep(0.065 - pen, 0.065 + pen, barX);
        let my = smoothstep(0.055 - pen, 0.055 + pen, barY);
        let frameDist = max(abs(rp.x - 0.5) * 1.15, abs(rp.y - 0.5) * 1.35);
        let outer = 1.0 - smoothstep(0.46 - pen * 1.5, 0.56 + pen * 1.5, frameDist);
        goboMask = clamp(mx * my * outer, 0.0, 1.0);
    } else if (goboType >= 1.5 && goboType < 2.5) {
        let pen = mix(0.025, 0.16, soft);
        let p = proj - vec2<f32>(0.5, 0.5);
        let slatCoord = dot(p, vec2<f32>(0.42, 0.91)) * 8.5;
        let slat = abs(fract(slatCoord) - 0.5);
        goboMask = smoothstep(0.18 - pen, 0.18 + pen, slat);
    } else if (goboType >= 2.5 && goboType < 3.5) {
        let t = uniforms.time;
        let gust = 0.62 + 0.38 * sin(t * 0.52 + sin(t * 0.23) * 1.4);
        let sway1 = vec2<f32>(
            sin(t * 0.66) * 0.015 + sin(t * 1.48) * 0.0042,
            cos(t * 0.49) * 0.010 + sin(t * 1.19) * 0.0032
        ) * gust;
        let flex1 = vec2<f32>(
            sin(proj.y * 7.2 + t * 1.80),
            cos(proj.x * 6.5 + t * 1.58)
        ) * (0.0030 * gust);
        let uv1 = proj * vec2<f32>(1.12, 0.90) + sway1 + flex1;

        let c2 = cos(0.58);
        let s2 = sin(0.58);
        let rp2 = vec2<f32>(proj.x * c2 - proj.y * s2, proj.x * s2 + proj.y * c2);
        let sway2 = vec2<f32>(
            sin(t * 0.91 + 1.7) * 0.011 + sin(t * 2.28 + 0.6) * 0.0038,
            cos(t * 0.74 + 2.4) * 0.0085 + cos(t * 1.98) * 0.0028
        ) * gust;
        let flex2 = vec2<f32>(
            cos(proj.x * 10.8 - t * 2.55),
            sin(proj.y * 10.2 + t * 2.25)
        ) * (0.0026 * gust);
        let uv2 = rp2 * vec2<f32>(1.36, 1.16) + vec2<f32>(0.37, 0.61) + sway2 + flex2;

        let softT = clamp((soft - 0.05) / 0.95, 0.0, 1.0);
        let lodUpper = mix(1.55, 4.55, softT);
        let lodLower = mix(1.30, 4.25, softT);
        let lodFine  = mix(1.20, 4.00, softT);

        let upperOcc = textureSampleLevel(cloudTexture, cloudSampler, uv1, lodUpper).g;
        let lowerOcc = textureSampleLevel(cloudTexture, cloudSampler, uv2, lodLower).b;
        let fineOcc  = textureSampleLevel(cloudTexture, cloudSampler, uv2 * 1.48 - sway1 * 0.45, lodFine).a;

        let occ = clamp(max(upperOcc, lowerOcc * 0.88) + fineOcc * 0.22, 0.0, 1.0);
        let thresh = mix(0.42, 0.34, softT);
        let pen = mix(0.18, 0.42, softT);
        goboMask = 1.0 - smoothstep(thresh - pen, thresh + pen, occ);
    } else if (goboType >= 3.5 && goboType < 4.5) {
        let c = cos(0.24);
        let s = sin(0.24);
        let ap = vec2<f32>((proj.x - 0.5) * aspect, proj.y - 0.5);
        let rp = vec2<f32>(ap.x * c - ap.y * s, ap.x * s + ap.y * c);
        let archDist = length(vec2<f32>(abs(rp.x) + 0.18, min(rp.y, 0.04) - 0.04)) - 0.62;
        let openingSdf = max(archDist, rp.y - 0.44);
        let archPen = mix(0.012, 0.085, soft);
        let archOpen = 1.0 - smoothstep(-archPen, archPen, openingSdf);
        let barPen = mix(0.018, 0.11, soft);
        let vBar = abs(fract(rp.x * 5.8 + 0.5) - 0.5);
        let hBar = abs(fract(rp.y * 3.4 + 0.35) - 0.5);
        let vx = smoothstep(max(0.002, 0.078 - barPen), 0.078 + barPen, vBar);
        let hy = smoothstep(max(0.002, 0.055 - barPen), 0.055 + barPen, hBar);
        goboMask = clamp(archOpen * vx * hy, 0.0, 1.0);
    } else if (goboType >= 4.5 && goboType < 5.5) {
        let t = uniforms.time;
        let ap = vec2<f32>(proj.x * aspect, proj.y);
        let f1 = goboPalmFrond(ap, vec2<f32>(-0.08 * aspect, -0.06), 0.58, 1.18, 0.18, 0.0, t, soft);
        let f2 = goboPalmFrond(ap, vec2<f32>(1.08 * aspect, 0.06), 2.52, 1.12, -0.16, 2.1, t, soft);
        let f3 = goboPalmFrond(ap, vec2<f32>(-0.04 * aspect, 0.62), -0.26, 0.92, 0.15, 4.3, t, soft);
        goboMask = min(f1, min(f2, f3));
    } else if (goboType >= 5.5 && goboType < 6.5) {
        let t = uniforms.time;
        let c = cos(0.18);
        let s = sin(0.18);
        let p = proj - vec2<f32>(0.5, 0.5);
        let rp = vec2<f32>(p.x * c - p.y * s, p.x * s + p.y * c) + vec2<f32>(0.5, 0.5);
        let rainMod = goboRainGlassMod(rp, aspect, t, soft);
        let pen = mix(0.020, 0.10, soft);
        let barX = abs(fract(rp.x * 1.85 + 0.15) - 0.5);
        let barY = abs(fract(rp.y * 1.35 + 0.22) - 0.5);
        let frame = mix(0.35, 1.0, smoothstep(max(0.002, 0.045 - pen), 0.045 + pen, barX) *
                                   smoothstep(max(0.002, 0.040 - pen), 0.040 + pen, barY));
        goboMask = clamp(frame * rainMod, 0.0, 1.38);
    } else if (goboType >= 6.5 && goboType < 7.5) {
        let hubPos = vec2<f32>(0.53, 0.44);
        let fp = vec2<f32>((proj.x - hubPos.x) * aspect, proj.y - hubPos.y);
        let r = length(fp);
        let ang = atan2(fp.y, fp.x) - uniforms.time * 0.58;
        let sector = abs(fract(ang * 5.0 / 6.2831853) - 0.5) * (6.2831853 / 5.0);
        let bladeDist = sector * r;
        let halfW = mix(0.022, 0.074, smoothstep(0.08, 0.58, r));
        let pen = mix(0.015, 0.085, soft);
        let inBladeW = 1.0 - smoothstep(max(0.002, halfW - pen), halfW + pen, bladeDist);
        let inBladeR = smoothstep(0.05, 0.10, r) * (1.0 - smoothstep(max(0.05, 0.64 - pen), 0.64 + pen, r));
        let hubOcc = 1.0 - smoothstep(max(0.005, 0.085 - pen), 0.085 + pen, r);
        let fanOcc = clamp(max(hubOcc, inBladeW * inBladeR), 0.0, 1.0);
        goboMask = 1.0 - fanOcc * mix(0.92, 0.72, soft);
    } else if (goboType >= 7.5 && goboType < 8.5) {
        let t = uniforms.time;
        let ap = vec2<f32>(proj.x * aspect, proj.y);
        let c1 = goboCausticLayer(ap * 9.5 + vec2<f32>(t * 0.35, t * 0.22), t * 0.85);
        let c2 = goboCausticLayer(ap * 13.5 + vec2<f32>(-t * 0.28 + 3.1, t * 0.31 + 1.7), t * 1.05);
        let web = clamp(c1 * c1 * 0.65 + c2 * c2 * 0.55, 0.0, 1.0);
        let lo = mix(0.22, 0.06, soft);
        let hi = mix(0.72, 0.94, soft);
        goboMask = mix(0.28, 1.0, smoothstep(lo, hi, web));
    } else if (goboType >= 8.5 && goboType < 9.5) {
        let c = cos(0.22);
        let s = sin(0.22);
        let tp = vec2<f32>((proj.x - 0.5) * aspect, proj.y - 0.5);
        let rp = vec2<f32>(tp.x * c - tp.y * s, tp.x * s + tp.y * c);
        let pen = mix(0.020, 0.13, soft);
        let d1 = abs(fract((rp.x + rp.y) * 4.6) - 0.5);
        let d2 = abs(fract((rp.x - rp.y) * 4.6) - 0.5);
        let m1 = smoothstep(max(0.002, 0.085 - pen), 0.085 + pen, d1);
        let m2 = smoothstep(max(0.002, 0.085 - pen), 0.085 + pen, d2);
        let beam = abs(fract(rp.y * 1.75 + 0.25) - 0.5);
        let mb = smoothstep(max(0.002, 0.075 - pen * 0.8), 0.075 + pen * 0.8, beam);
        goboMask = clamp(m1 * m2 * mb, 0.0, 1.0);
    } else if (goboType >= 9.5 && goboType < 10.5) {
        let t = uniforms.time;
        let billow = sin(proj.y * 3.8 - t * 0.85) * 0.065 + sin(proj.y * 7.4 + t * 0.52) * 0.025;
        let hemX = 0.44 - proj.y * 0.14 + billow;
        let hemPen = mix(0.025, 0.14, soft);
        let insideCurtain = 1.0 - smoothstep(hemX - hemPen, hemX + hemPen, proj.x);
        let pleatCoord = (proj.x - billow * 0.7) * 24.0 + sin(proj.y * 4.5 - t * 0.85) * 1.4;
        let pleat = 0.5 + 0.5 * sin(pleatCoord);
        let lace1 = abs(fract((proj.x * aspect + proj.y) * 22.0 + billow * 3.0) - 0.5);
        let lace2 = abs(fract((proj.x * aspect - proj.y) * 22.0 + billow * 3.0) - 0.5);
        let mesh = smoothstep(0.06, 0.20, min(lace1, lace2));
        let meshFade = mix(mesh, 0.65, soft * 0.75);
        let curtainTrans = mix(0.38, 0.82, pleat * 0.65 + meshFade * 0.35);
        goboMask = mix(1.0, curtainTrans, insideCurtain);
    } else if (goboType >= 10.5 && goboType < 11.5) {
        let t = uniforms.time;
        let sway = vec2<f32>(sin(t * 0.72) * 0.022, cos(t * 0.54) * 0.014);
        let lp = (proj - (vec2<f32>(0.5, 0.48) + sway)) * vec2<f32>(aspect * 0.68, 1.0);
        let r = length(lp);
        let pen = mix(0.04, 0.28, soft);
        let pool = 1.0 - smoothstep(max(0.05, 0.46 - pen), 0.46 + pen, r);
        goboMask = mix(0.12, 1.0, pool);
    } else if (goboType >= 11.5 && goboType < 12.5) {
        let rp0 = vec2<f32>((proj.x - 0.5) * aspect, proj.y - 0.5);
        let r = length(rp0);
        let ang = atan2(rp0.y, rp0.x) + 0.12;
        let pen = mix(0.008, 0.055, soft);
        let outer = 1.0 - smoothstep(max(0.05, 0.55 - pen), 0.55 + pen, r);
        let ring1 = smoothstep(max(0.002, 0.016 - pen), 0.016 + pen, abs(r - 0.13));
        let ring2 = smoothstep(max(0.002, 0.018 - pen), 0.018 + pen, abs(r - 0.32));
        let ring3 = smoothstep(max(0.002, 0.022 - pen), 0.022 + pen, abs(r - 0.53));
        let spokeAng = abs(fract(ang * 12.0 / 6.2831853) - 0.5) * (6.2831853 / 12.0);
        let spokeDist = spokeAng * r;
        let spokes = mix(1.0, smoothstep(max(0.002, 0.012 - pen), 0.012 + pen, spokeDist), smoothstep(0.10, 0.14, r));
        let petalWave = 0.42 + 0.075 * abs(sin(ang * 6.0));
        let petalRing = smoothstep(max(0.002, 0.014 - pen), 0.014 + pen, abs(r - petalWave));
        let hubSpoke = abs(fract(ang * 6.0 / 6.2831853) - 0.5) * (6.2831853 / 6.0) * r;
        let hubMask = mix(smoothstep(max(0.002, 0.009 - pen), 0.009 + pen, hubSpoke), 1.0, smoothstep(0.11, 0.14, r));
        goboMask = clamp(outer * ring1 * ring2 * ring3 * spokes * petalRing * hubMask, 0.0, 1.0);
    }
)" + R"(
    else if (goboType >= 12.5 && goboType < 13.5) {
        let phase = uniforms.goboMotion.x;
        let spd = abs(uniforms.goboMotion.y);
        let biome = clamp(uniforms.goboMotion.z, 0.0, 2.0);
        let tunnel = clamp(uniforms.goboMotion.w, 0.0, 1.0);
        let motionAmt = clamp(spd, 0.0, 1.5);
        let pen = mix(0.012, 0.075, soft);
        let blurX = pen + motionAmt * 0.024;
        let joltX = sin(uniforms.time * 13.7) * 0.0022 * min(motionAmt, 1.0);
        let joltY = (sin(uniforms.time * 19.3) * 0.0028 + sin(uniforms.time * 6.4) * 0.0022) * min(motionAmt, 1.0);
        let cAng = cos(0.22);
        let sAng = sin(0.22);
        let p0 = proj - vec2<f32>(0.5 + joltX, 0.5 + joltY);
        let rp = vec2<f32>(p0.x * cAng - p0.y * sAng, p0.x * sAng + p0.y * cAng);

        let winHalf = vec2<f32>(0.46, 0.38);
        let cornerR = 0.085;
        let qWin = abs(rp) - (winHalf - vec2<f32>(cornerR, cornerR));
        let winSdf = length(max(qWin, vec2<f32>(0.0, 0.0))) + min(max(qWin.x, qWin.y), 0.0) - cornerR;
        let windowAperture = 1.0 - smoothstep(-pen, pen * 1.6, winSdf);
        let transomBar = smoothstep(0.018 - pen * 0.5, 0.018 + pen, abs(rp.y + 0.16));
        let sideMullion = smoothstep(0.014 - pen * 0.5, 0.014 + pen, abs(abs(rp.x) - 0.30));
        let carriageFill = mix(0.42, 1.0, windowAperture);
        let frameMask = clamp(carriageFill * mix(0.48, 1.0, transomBar) * mix(0.60, 1.0, sideMullion), 0.0, 1.0);

        let poleX = rp.x + phase * 1.35;
        let poleCell = abs(fract(poleX * 0.85) - 0.5);
        let poleBar = smoothstep(0.022 - blurX * 0.4, 0.022 + blurX * 1.1, poleCell);
        let crossY = smoothstep(0.018, 0.045, abs(rp.y + 0.16));
        let crossX = smoothstep(0.085, 0.085 + blurX, poleCell);
        let poleShadow = min(poleBar, max(crossY, crossX));

        let treeX = rp.x + phase * 0.58;
        let canopyH = -0.02 + 0.18 * sin(treeX * 2.7) + 0.11 * sin(treeX * 6.3 + 1.1) + 0.06 * sin(treeX * 13.7 + 2.4);
        let dapple = 0.5 + 0.5 * sin(treeX * 17.0 + rp.y * 9.0) * cos(treeX * 11.0 - rp.y * 14.0);
        let treeEdge = smoothstep(canopyH - blurX * 1.8, canopyH + blurX * 1.8, rp.y);
        let treeMask = mix(mix(0.18, 0.48, dapple), 1.0, treeEdge);

        let archX = rp.x + phase * 0.72;
        let archCell = fract(archX * 1.4) - 0.5;
        let archHeight = -0.10 + 0.24 * sqrt(max(0.0, 0.25 - archCell * archCell));
        let pillarMask = smoothstep(0.36 - blurX, 0.44 + blurX, abs(archCell));
        let archOpening = smoothstep(archHeight - blurX, archHeight + blurX, rp.y);
        let viaductMask = mix(0.20, 1.0, archOpening * (1.0 - pillarMask * 0.78));

        let trussX = rp.x + phase * 0.35;
        let girder = smoothstep(0.045 - pen, 0.045 + pen * 1.3, abs(fract(trussX * 2.2) - 0.5));
        let purlin = smoothstep(0.025 - pen, 0.025 + pen * 1.2, abs(fract(rp.y * 3.8 + 0.2) - 0.5));
        let stationMask = mix(0.28, 1.0, girder * purlin);

        let b01 = mix(treeMask, viaductMask, clamp(biome, 0.0, 1.0));
        let exteriorMask = mix(b01, stationMask, clamp(biome - 1.0, 0.0, 1.0));
        let daylightMask = clamp(frameMask * mix(0.24, 1.0, poleShadow) * exteriorMask, 0.0, 1.0);

        let lampCell = abs(fract((rp.x + phase * 1.65) * 0.65) - 0.5);
        let lampBeam = 1.0 - smoothstep(0.06, 0.22 + motionAmt * 0.06, lampCell);
        let tunnelMask = clamp(frameMask * (0.08 + 0.85 * lampBeam), 0.0, 1.0);

        goboMask = mix(daylightMask, tunnelMask, tunnel);
    } else if (goboType >= 13.5 && goboType < 14.5) {
        let t = uniforms.time;
        let pen = mix(0.008, 0.055, soft);
        let cA = cos(0.14);
        let sA = sin(0.14);
        let p0 = proj - vec2<f32>(0.50, 0.50);
        let rp = vec2<f32>(p0.x * cA - p0.y * sA, p0.x * sA + p0.y * cA);
        let ap = vec2<f32>(rp.x * aspect, rp.y);

        let halfW = 0.44 * aspect;
        let archSpringY = -0.10;
        let archR = halfW;
        let inRect = (1.0 - smoothstep(halfW - pen, halfW + pen, abs(ap.x)))
                   * (1.0 - smoothstep(0.46 - pen, 0.46 + pen, ap.y));
        let archDist = length(vec2<f32>(ap.x, min(ap.y - archSpringY, 0.0))) - archR;
        let inArch = 1.0 - smoothstep(-pen, pen * 1.4, archDist);
        let winOpen = clamp(min(inRect, inArch), 0.0, 1.0);

        let mulV1 = smoothstep(max(0.002, 0.015 - pen * 0.5), 0.015 + pen, abs(abs(ap.x) - halfW * 0.36));
        let mulH1 = smoothstep(max(0.002, 0.017 - pen * 0.5), 0.017 + pen, abs(ap.y - archSpringY));
        let mulH2 = smoothstep(max(0.002, 0.013 - pen * 0.5), 0.013 + pen, abs(ap.y - 0.18));
        let frameIron = mulV1 * mulH1 * mulH2;

        let rainUV = rp + vec2<f32>(0.5, 0.5);
        let rainMod = goboRainGlassMod(rainUV, aspect, t, soft);

        let stP = vec2<f32>(ap.x * 3.8 + sin(ap.y * 5.0 - t * 0.9) * 0.35, ap.y * 2.6 + t * 0.28);
        let steamRaw = (0.5 + 0.5 * sin(stP.x * 2.1 + stP.y * 1.4)) * (0.5 + 0.5 * cos(stP.x * 3.4 - stP.y * 2.3 + t * 0.5));
        let steamHeight = smoothstep(-0.12, 0.38, ap.y);
        let steamOcc = smoothstep(0.32, 0.86, steamRaw) * steamHeight * 0.34;

        let carPos = fract((ap.x + t * 0.26) * 0.34) - 0.5;
        let carY = smoothstep(0.05, 0.14, ap.y) * (1.0 - smoothstep(0.24, 0.36, ap.y));
        let carBody = (1.0 - smoothstep(0.08, 0.14 + pen * 2.0, abs(carPos))) * carY;
        let pedPos = fract((ap.x - t * 0.09) * 0.95) - 0.5;
        let pedY = smoothstep(0.20, 0.30, ap.y);
        let pedSil = (1.0 - smoothstep(0.04, 0.09 + pen * 2.0, abs(pedPos))) * pedY * 0.55;
        let streetOcc = clamp(max(carBody * 0.52, pedSil), 0.0, 0.62);

        let wallFill = mix(0.24, 1.0, winOpen);
        let ironMask = mix(0.22, 1.0, frameIron);
        let glassEffects = rainMod * (1.0 - steamOcc) * (1.0 - streetOcc);
        goboMask = clamp(wallFill * ironMask * glassEffects, 0.0, 1.38);
    } else if (goboType >= 14.5) {
        let t = uniforms.time;
        let pen = mix(0.008, 0.052, soft);
        let cG = cos(-0.24);
        let sG = sin(-0.24);
        let p0 = proj - vec2<f32>(0.50, 0.50);
        let rp = vec2<f32>(p0.x * cG - p0.y * sG, p0.x * sG + p0.y * cG);

        let bandY = abs(rp.y);
        let chordTop = smoothstep(max(0.002, 0.024 - pen * 0.5), 0.024 + pen, abs(bandY - 0.24));
        let chordBot = smoothstep(max(0.002, 0.018 - pen * 0.5), 0.018 + pen, abs(bandY - 0.05));
        let inTruss = smoothstep(0.04, 0.06, bandY) * (1.0 - smoothstep(0.23, 0.25, bandY));
        let tx = fract(rp.x * 4.2) - 0.5;
        let ty = (bandY - 0.145) / 0.19;
        let diag1 = smoothstep(max(0.002, 0.042 - pen), 0.042 + pen * 1.5, abs(tx - ty));
        let diag2 = smoothstep(max(0.002, 0.042 - pen), 0.042 + pen * 1.5, abs(tx + ty));
        let trussX = mix(1.0, min(diag1, diag2), inTruss);

        let pipe1 = smoothstep(max(0.002, 0.014 - pen * 0.5), 0.014 + pen, abs(rp.y + 0.34));
        let pipe2 = smoothstep(max(0.002, 0.011 - pen * 0.5), 0.011 + pen, abs(rp.y + 0.38));
        let valveP = vec2<f32>((rp.x - 0.22) * aspect, rp.y + 0.36);
        let vR = length(valveP);
        let vRim = smoothstep(max(0.002, 0.010 - pen * 0.4), 0.010 + pen, abs(vR - 0.058));
        let vAng = atan2(valveP.y, valveP.x);
        let vSpoke = mix(smoothstep(max(0.002, 0.008 - pen * 0.4), 0.008 + pen, abs(sin(vAng * 2.0)) * max(vR, 0.001)), 1.0, smoothstep(0.055, 0.065, vR));
        let pipesMask = pipe1 * pipe2 * vRim * vSpoke;

        let canopyRib = mix(0.84, 1.0, smoothstep(0.012, 0.032 + pen, abs(fract(rp.x * 6.5) - 0.5)));

        let trainCycle = fract(t / 28.0);
        let passWindow = 0.08;
        var trainOcc = 0.0;
        if (trainCycle < passWindow) {
            let passU = trainCycle / passWindow;
            let trainHeadX = mix(-1.25, 2.35, passU);
            let relX = rp.x - trainHeadX;
            let inTrainLen = step(-1.15, relX) * step(relX, 0.0);
            let inTrackY = 1.0 - smoothstep(0.11, 0.15 + pen * 1.6, abs(rp.y - 0.02));
            let carSeg = fract(-relX * 3.4);
            let couplerGap = smoothstep(0.02, 0.10, carSeg) * (1.0 - smoothstep(0.90, 0.98, carSeg));
            let winSlotX = smoothstep(0.12, 0.22, carSeg) * (1.0 - smoothstep(0.78, 0.88, carSeg));
            let winSlotY = 1.0 - smoothstep(0.026, 0.044 + pen, abs(rp.y - 0.02));
            let litWindow = winSlotX * winSlotY * 0.74;
            trainOcc = inTrainLen * inTrackY * couplerGap * (1.0 - litWindow) * 0.78;
        }

        let ventMask = 1.0 - smoothstep(0.10, 0.52, abs(rp.x + 0.34));
        let stWave = (0.5 + 0.5 * sin(rp.x * 11.0 + rp.y * 7.0 + t * 1.3))
                   * (0.5 + 0.5 * cos(rp.x * 6.5 - rp.y * 9.5 - t * 0.9));
        let steamOcc = ventMask * smoothstep(0.28, 0.85, stWave) * 0.36;

        let steelMask = mix(0.20, 1.0, chordTop * chordBot * trussX * pipesMask);
        goboMask = clamp(steelMask * canopyRib * (1.0 - trainOcc) * (1.0 - steamOcc), 0.0, 1.0);
    }
    return vec4<f32>(clamp(goboMask * (1.0 / 1.5), 0.0, 1.0), 0.0, 0.0, 1.0);
}
)";
            WGPUShaderSourceWGSL gWgsl{};
            gWgsl.chain.sType = WGPUSType_ShaderSourceWGSL;
            gWgsl.code = makeWgpuStringView(goboWgsl.c_str());
            WGPUShaderModuleDescriptor gSmDesc{};
            gSmDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&gWgsl);
            WGPUShaderModule gMod = wgpuDeviceCreateShaderModule(device_, &gSmDesc);
            if (gMod) {
                WGPUColorTargetState gTarget{};
                gTarget.format = WGPUTextureFormat_R8Unorm;
                gTarget.writeMask = WGPUColorWriteMask_All;
                WGPUFragmentState gFrag{};
                gFrag.module = gMod;
                gFrag.entryPoint = makeWgpuStringView("fs_main");
                gFrag.targetCount = 1;
                gFrag.targets = &gTarget;
                WGPURenderPipelineDescriptor gPl{};
                gPl.vertex.module = gMod;
                gPl.vertex.entryPoint = makeWgpuStringView("vs_main");
                gPl.primitive.topology = WGPUPrimitiveTopology_TriangleList;
                gPl.multisample.count = 1;
                gPl.multisample.mask = 0xFFFFFFFF;
                gPl.fragment = &gFrag;
                goboMaskPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &gPl);
                wgpuShaderModuleRelease(gMod);
                if (goboMaskPipeline_) {
                    WGPUBindGroupLayout gBgl = wgpuRenderPipelineGetBindGroupLayout(goboMaskPipeline_, 0);
                    WGPUBindGroupEntry gEntries[3]{};
                    gEntries[0].binding = 0;
                    gEntries[0].buffer = uniformBuffer_;
                    gEntries[0].offset = 0;
                    gEntries[0].size = sizeof(GpuUniforms);
                    gEntries[1].binding = 1;
                    gEntries[1].textureView = cloudTextureView_;
                    gEntries[2].binding = 2;
                    gEntries[2].sampler = cloudSampler_;
                    WGPUBindGroupDescriptor gBgDesc{};
                    gBgDesc.layout = gBgl;
                    gBgDesc.entryCount = 3;
                    gBgDesc.entries = gEntries;
                    goboMaskBindGroup_ = wgpuDeviceCreateBindGroup(device_, &gBgDesc);
                    wgpuBindGroupLayoutRelease(gBgl);
                }
            }
        }

        // Bind group matching layout (font, sampler, uniforms, rgba card atlas, bg albedo, cloud tex/sampler, wetMap, goboMask, bgMaterial)
        WGPUBindGroupEntry entries[10]{};
        entries[0].binding = 0;
        entries[0].textureView = fontTextureView_;
        entries[1].binding = 1;
        entries[1].sampler = fontSampler_;
        entries[2].binding = 2;
        entries[2].buffer = uniformBuffer_;
        entries[2].offset = 0;
        entries[2].size = sizeof(GpuUniforms);
        entries[3].binding = 3;
        entries[3].textureView = rgbaTextureView_;
        entries[4].binding = 4;
        entries[4].textureView = bgTextureView_;
        entries[5].binding = 5;
        entries[5].textureView = cloudTextureView_;
        entries[6].binding = 6;
        entries[6].sampler = cloudSampler_;
        entries[7].binding = 7;
        entries[7].textureView = wetMapView_;
        entries[8].binding = 8;
        entries[8].textureView = goboMaskView_;
        entries[9].binding = 9;
        entries[9].textureView = bgMaterialView_;

        WGPUBindGroupDescriptor bgDesc{};
        if (pipeline1x_) {
            WGPUBindGroupLayout bgLayout1x = wgpuRenderPipelineGetBindGroupLayout(pipeline1x_, 0);
            bgDesc.layout = bgLayout1x;
            bgDesc.entryCount = 10;
            bgDesc.entries = entries;
            bindGroup1x_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            wgpuBindGroupLayoutRelease(bgLayout1x);
        }

        if (pipeline4x_) {
            WGPUBindGroupLayout bgLayout4x = wgpuRenderPipelineGetBindGroupLayout(pipeline4x_, 0);
            bgDesc.layout = bgLayout4x;
            bgDesc.entryCount = 10;
            bgDesc.entries = entries;
            bindGroup4x_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            wgpuBindGroupLayoutRelease(bgLayout4x);
        }

        if (shadowPipeline1x_) {
            WGPUBindGroupLayout bgLayoutShadow = wgpuRenderPipelineGetBindGroupLayout(shadowPipeline1x_, 0);
            WGPUBindGroupEntry shadowEntries[5] = { entries[1], entries[2], entries[5], entries[6], entries[8] };
            bgDesc.layout = bgLayoutShadow;
            bgDesc.entryCount = 5;
            bgDesc.entries = shadowEntries;
            shadowBindGroup1x_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            wgpuBindGroupLayoutRelease(bgLayoutShadow);
        }

        updateActivePipeline();
        reallocateMsaaTexture(width_, height_);
    }

    uint32_t getFramebufferWidth() const noexcept override { return width_; }
    uint32_t getFramebufferHeight() const noexcept override { return height_; }

    WGPUInstance instance_{nullptr};
    WGPUAdapter adapter_{nullptr};
    WGPUDevice device_{nullptr};
    WGPUQueue queue_{nullptr};
    WGPUBuffer vertexBuffer_{nullptr};
    uint64_t vertexBufferSize_{0};
    WGPUSurface surface_{nullptr};
    WGPUTextureFormat surfaceFormat_{WGPUTextureFormat_BGRA8Unorm};
    bool isSrgbSurface_{false};
    WGPURenderPipeline pipeline1x_{nullptr};
    WGPURenderPipeline pipeline4x_{nullptr};
    WGPURenderPipeline pipeline_{nullptr};
    WGPUTexture msaaTexture_{nullptr};
    WGPUTextureView msaaTextureView_{nullptr};
    WGPUTexture fontTexture_{nullptr};
    WGPUTextureView fontTextureView_{nullptr};
    WGPUSampler fontSampler_{nullptr};
    static constexpr uint32_t kCardAtlasMips = 4u; // 4096 -> 2048 -> 1024 -> 512 (safe within 4px slot gutter)

    bool ensureMipmapComputePipeline() {
        if (mipmapComputePipeline_ && mipmapComputeBindGroupLayout_ &&
            mipmapComputePipelineLayout_ && mipmapComputeUniformBuffer_) {
            return true;
        }
        if (!device_) return false;

        if (!mipmapComputeBindGroupLayout_) {
            WGPUBindGroupLayoutEntry entries[3]{};
            entries[0].binding = 0;
            entries[0].visibility = WGPUShaderStage_Compute;
            entries[0].texture.sampleType = WGPUTextureSampleType_Float;
            entries[0].texture.viewDimension = WGPUTextureViewDimension_2D;

            entries[1].binding = 1;
            entries[1].visibility = WGPUShaderStage_Compute;
            entries[1].storageTexture.access = WGPUStorageTextureAccess_WriteOnly;
            entries[1].storageTexture.format = WGPUTextureFormat_RGBA8Unorm;
            entries[1].storageTexture.viewDimension = WGPUTextureViewDimension_2D;

            entries[2].binding = 2;
            entries[2].visibility = WGPUShaderStage_Compute;
            entries[2].buffer.type = WGPUBufferBindingType_Uniform;
            entries[2].buffer.hasDynamicOffset = true;
            entries[2].buffer.minBindingSize = 32;

            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 3;
            bglDesc.entries = entries;
            mipmapComputeBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
            if (!mipmapComputeBindGroupLayout_) return false;
        }

        if (!mipmapComputePipelineLayout_) {
            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &mipmapComputeBindGroupLayout_;
            mipmapComputePipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
            if (!mipmapComputePipelineLayout_) return false;
        }

        if (!mipmapComputeUniformBuffer_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 16u * 256u; // Up to 16 mip dispatches per command buffer
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            mipmapComputeUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!mipmapComputeUniformBuffer_) return false;
        }

        if (!mipmapComputePipeline_) {
            static constexpr const char* kMipmapWgsl = R"(
struct MipParams {
    dstW: u32,
    dstH: u32,
    srcW: u32,
    srcH: u32,
    wrap: u32,
    pad0: u32,
    pad1: u32,
    pad2: u32,
};

@group(0) @binding(0) var srcTex: texture_2d<f32>;
@group(0) @binding(1) var dstTex: texture_storage_2d<rgba8unorm, write>;
@group(0) @binding(2) var<uniform> p: MipParams;

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x >= p.dstW || gid.y >= p.dstH) {
        return;
    }
    let sx0 = gid.x * 2u;
    let sy0 = gid.y * 2u;
    let sx1 = select(min(sx0 + 1u, p.srcW - 1u), (sx0 + 1u) % p.srcW, p.wrap != 0u);
    let sy1 = select(min(sy0 + 1u, p.srcH - 1u), (sy0 + 1u) % p.srcH, p.wrap != 0u);

    let c00 = textureLoad(srcTex, vec2<i32>(i32(sx0), i32(sy0)), 0);
    let c10 = textureLoad(srcTex, vec2<i32>(i32(sx1), i32(sy0)), 0);
    let c01 = textureLoad(srcTex, vec2<i32>(i32(sx0), i32(sy1)), 0);
    let c11 = textureLoad(srcTex, vec2<i32>(i32(sx1), i32(sy1)), 0);
    textureStore(dstTex, vec2<i32>(i32(gid.x), i32(gid.y)), (c00 + c10 + c01 + c11) * 0.25);
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kMipmapWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;

            WGPUComputePipelineDescriptor cpDesc{};
            cpDesc.layout = mipmapComputePipelineLayout_;
            cpDesc.compute.module = sm;
            cpDesc.compute.entryPoint = makeWgpuStringView("cs_main");
            mipmapComputePipeline_ = wgpuDeviceCreateComputePipeline(device_, &cpDesc);
            wgpuShaderModuleRelease(sm);
            if (!mipmapComputePipeline_) return false;
        }
        return true;
    }

    bool encodeMipmapChainCompute(WGPUCommandEncoder enc, WGPUTexture tex,
                                  uint32_t baseW, uint32_t baseH, uint32_t mipLevels,
                                  bool wrapToroidal) {
        if (!enc || !tex || !device_ || !queue_ || mipLevels <= 1u || baseW == 0u || baseH == 0u) return false;
        if (!ensureMipmapComputePipeline()) return false;

        const uint32_t maxLevels = std::min(mipLevels, 16u);
        std::vector<uint8_t> staging((maxLevels - 1u) * 256u, 0u);
        uint32_t srcW = baseW;
        uint32_t srcH = baseH;
        for (uint32_t mip = 1u; mip < maxLevels; ++mip) {
            const uint32_t dstW = std::max(1u, srcW >> 1u);
            const uint32_t dstH = std::max(1u, srcH >> 1u);
            const uint32_t vals[8] = { dstW, dstH, srcW, srcH, wrapToroidal ? 1u : 0u, 0u, 0u, 0u };
            std::memcpy(staging.data() + (mip - 1u) * 256u, vals, sizeof(vals));
            srcW = dstW;
            srcH = dstH;
        }
        wgpuQueueWriteBuffer(queue_, mipmapComputeUniformBuffer_, 0, staging.data(), staging.size());

        srcW = baseW;
        srcH = baseH;
        for (uint32_t mip = 1u; mip < maxLevels; ++mip) {
            const uint32_t dstW = std::max(1u, srcW >> 1u);
            const uint32_t dstH = std::max(1u, srcH >> 1u);

            WGPUTextureViewDescriptor srcViewDesc{};
            srcViewDesc.format = WGPUTextureFormat_RGBA8Unorm;
            srcViewDesc.dimension = WGPUTextureViewDimension_2D;
            srcViewDesc.baseMipLevel = mip - 1u;
            srcViewDesc.mipLevelCount = 1u;
            srcViewDesc.baseArrayLayer = 0u;
            srcViewDesc.arrayLayerCount = 1u;
            srcViewDesc.aspect = WGPUTextureAspect_All;
            WGPUTextureView srcView = wgpuTextureCreateView(tex, &srcViewDesc);

            WGPUTextureViewDescriptor dstViewDesc = srcViewDesc;
            dstViewDesc.baseMipLevel = mip;
            WGPUTextureView dstView = wgpuTextureCreateView(tex, &dstViewDesc);

            if (!srcView || !dstView) {
                if (srcView) wgpuTextureViewRelease(srcView);
                if (dstView) wgpuTextureViewRelease(dstView);
                return false;
            }

            WGPUBindGroupEntry bgEntries[3]{};
            bgEntries[0].binding = 0;
            bgEntries[0].textureView = srcView;
            bgEntries[1].binding = 1;
            bgEntries[1].textureView = dstView;
            bgEntries[2].binding = 2;
            bgEntries[2].buffer = mipmapComputeUniformBuffer_;
            bgEntries[2].offset = 0;
            bgEntries[2].size = 32;

            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = mipmapComputeBindGroupLayout_;
            bgDesc.entryCount = 3;
            bgDesc.entries = bgEntries;
            WGPUBindGroup bg = wgpuDeviceCreateBindGroup(device_, &bgDesc);

            if (bg) {
                WGPUComputePassDescriptor cpDesc{};
                WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
                if (pass) {
                    uint32_t dynOffset = (mip - 1u) * 256u;
                    wgpuComputePassEncoderSetPipeline(pass, mipmapComputePipeline_);
                    wgpuComputePassEncoderSetBindGroup(pass, 0, bg, 1, &dynOffset);
                    wgpuComputePassEncoderDispatchWorkgroups(pass, (dstW + 7u) / 8u, (dstH + 7u) / 8u, 1u);
                    wgpuComputePassEncoderEnd(pass);
                    wgpuComputePassEncoderRelease(pass);
                }
                wgpuBindGroupRelease(bg);
            }
            wgpuTextureViewRelease(srcView);
            wgpuTextureViewRelease(dstView);
            srcW = dstW;
            srcH = dstH;
        }
        return true;
    }

    bool bakeCloudTextureCompute(uint32_t atmoSize, uint32_t atmoMips) {
        if (!device_ || !queue_ || !cloudTexture_ || atmoSize == 0u || atmoMips == 0u) return false;
        if (!ensureMipmapComputePipeline()) return false;

        static constexpr const char* kAtmoBakeWgsl = R"(
struct AtmoParams {
    size: u32,
    dirX: i32,
    dirY: i32,
    genNoise: u32,
    radG: i32,
    radB: i32,
    radA: i32,
    pad0: u32,
};

@group(0) @binding(0) var srcTex: texture_2d<f32>;
@group(0) @binding(1) var dstTex: texture_storage_2d<rgba8unorm, write>;
@group(0) @binding(2) var<uniform> p: AtmoParams;

fn hash2(x: i32, y: i32, period: i32) -> f32 {
    let px = ((x % period) + period) % period;
    let py = ((y % period) + period) % period;
    var h = u32(px) * 374761393u + u32(py) * 668265263u;
    h = (h ^ (h >> 13u)) * 1274126177u;
    return f32((h ^ (h >> 16u)) & 0xFFFFu) / 65535.0;
}

fn tileNoise(u: f32, v: f32, period: i32) -> f32 {
    let fx = u * f32(period);
    let fy = v * f32(period);
    let ix = i32(floor(fx));
    let iy = i32(floor(fy));
    let tx = fx - f32(ix);
    let ty = fy - f32(iy);
    let sx = tx * tx * (3.0 - 2.0 * tx);
    let sy = ty * ty * (3.0 - 2.0 * ty);
    let n00 = hash2(ix, iy, period);
    let n10 = hash2(ix + 1, iy, period);
    let n01 = hash2(ix, iy + 1, period);
    let n11 = hash2(ix + 1, iy + 1, period);
    return mix(mix(n00, n10, sx), mix(n01, n11, sx), sy);
}

fn wrapCoord(c: i32, sz: i32) -> i32 {
    let m = c % sz;
    return select(m, m + sz, m < 0);
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x >= p.size || gid.y >= p.size) {
        return;
    }
    let sz = i32(p.size);
    let cx = i32(gid.x);
    let cy = i32(gid.y);

    var rVal = textureLoad(srcTex, vec2<i32>(cx, cy), 0).r;
    if (p.genNoise != 0u) {
        let u = f32(gid.x) / f32(p.size);
        let v = f32(gid.y) / f32(p.size);
        rVal = tileNoise(u, v, 4) * 0.50
             + tileNoise(u, v, 8) * 0.28
             + tileNoise(u, v, 16) * 0.14
             + tileNoise(u, v, 32) * 0.08;
    }

    var sumG = 0.0;
    for (var d = -p.radG; d <= p.radG; d = d + 1) {
        let sx = wrapCoord(cx + d * p.dirX, sz);
        let sy = wrapCoord(cy + d * p.dirY, sz);
        sumG = sumG + textureLoad(srcTex, vec2<i32>(sx, sy), 0).g;
    }
    let gVal = sumG / f32(p.radG * 2 + 1);

    var sumB = 0.0;
    for (var d = -p.radB; d <= p.radB; d = d + 1) {
        let sx = wrapCoord(cx + d * p.dirX, sz);
        let sy = wrapCoord(cy + d * p.dirY, sz);
        sumB = sumB + textureLoad(srcTex, vec2<i32>(sx, sy), 0).b;
    }
    let bVal = sumB / f32(p.radB * 2 + 1);

    var sumA = 0.0;
    for (var d = -p.radA; d <= p.radA; d = d + 1) {
        let sx = wrapCoord(cx + d * p.dirX, sz);
        let sy = wrapCoord(cy + d * p.dirY, sz);
        sumA = sumA + textureLoad(srcTex, vec2<i32>(sx, sy), 0).a;
    }
    let aVal = sumA / f32(p.radA * 2 + 1);

    textureStore(dstTex, vec2<i32>(cx, cy), vec4<f32>(rVal, gVal, bVal, aVal));
}
)";
        WGPUShaderSourceWGSL wgslDesc{};
        wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
        wgslDesc.code = makeWgpuStringView(kAtmoBakeWgsl);
        WGPUShaderModuleDescriptor smDesc{};
        smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
        WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
        if (!sm) return false;

        WGPUComputePipelineDescriptor cpDesc{};
        cpDesc.layout = mipmapComputePipelineLayout_;
        cpDesc.compute.module = sm;
        cpDesc.compute.entryPoint = makeWgpuStringView("cs_main");
        WGPUComputePipeline atmoPipe = wgpuDeviceCreateComputePipeline(device_, &cpDesc);
        wgpuShaderModuleRelease(sm);
        if (!atmoPipe) return false;

        // Temporary ping-pong texture for separable toroidal blur
        WGPUTextureDescriptor tmpDesc{};
        tmpDesc.dimension = WGPUTextureDimension_2D;
        tmpDesc.size = WGPUExtent3D{ atmoSize, atmoSize, 1 };
        tmpDesc.format = WGPUTextureFormat_RGBA8Unorm;
        tmpDesc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_StorageBinding;
        tmpDesc.mipLevelCount = 1;
        tmpDesc.sampleCount = 1;
        WGPUTexture tmpTex = wgpuDeviceCreateTexture(device_, &tmpDesc);
        if (!tmpTex) {
            wgpuComputePipelineRelease(atmoPipe);
            return false;
        }

        WGPUTextureViewDescriptor mip0Desc{};
        mip0Desc.format = WGPUTextureFormat_RGBA8Unorm;
        mip0Desc.dimension = WGPUTextureViewDimension_2D;
        mip0Desc.baseMipLevel = 0;
        mip0Desc.mipLevelCount = 1;
        mip0Desc.baseArrayLayer = 0;
        mip0Desc.arrayLayerCount = 1;
        mip0Desc.aspect = WGPUTextureAspect_All;
        WGPUTextureView cloudMip0View = wgpuTextureCreateView(cloudTexture_, &mip0Desc);
        WGPUTextureView tmpView = wgpuTextureCreateView(tmpTex, &mip0Desc);

        WGPUBufferDescriptor ubDesc{};
        ubDesc.size = 4u * 256u;
        ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
        WGPUBuffer atmoUbo = wgpuDeviceCreateBuffer(device_, &ubDesc);

        bool ok = (cloudMip0View && tmpView && atmoUbo);
        if (ok) {
            struct AtmoPassUbo {
                uint32_t size;
                int32_t dirX;
                int32_t dirY;
                uint32_t genNoise;
                int32_t radG;
                int32_t radB;
                int32_t radA;
                uint32_t pad0;
            };
            const AtmoPassUbo passes[4] = {
                { atmoSize, 1, 0, 1u, 4, 3, 2, 0u }, // H-blur pass 1 + 4-octave cloud noise in R
                { atmoSize, 0, 1, 0u, 4, 3, 2, 0u }, // V-blur pass 1
                { atmoSize, 1, 0, 0u, 3, 2, 1, 0u }, // H-blur pass 2
                { atmoSize, 0, 1, 0u, 3, 2, 1, 0u }  // V-blur pass 2
            };
            std::vector<uint8_t> staging(4u * 256u, 0u);
            for (int i = 0; i < 4; ++i) {
                std::memcpy(staging.data() + static_cast<size_t>(i) * 256u, &passes[i], sizeof(AtmoPassUbo));
            }
            wgpuQueueWriteBuffer(queue_, atmoUbo, 0, staging.data(), staging.size());

            WGPUBindGroupEntry e0[3]{};
            e0[0].binding = 0; e0[0].textureView = cloudMip0View;
            e0[1].binding = 1; e0[1].textureView = tmpView;
            e0[2].binding = 2; e0[2].buffer = atmoUbo; e0[2].offset = 0; e0[2].size = 32;
            WGPUBindGroupDescriptor bgDesc0{};
            bgDesc0.layout = mipmapComputeBindGroupLayout_;
            bgDesc0.entryCount = 3;
            bgDesc0.entries = e0;
            WGPUBindGroup bgCloudToTmp = wgpuDeviceCreateBindGroup(device_, &bgDesc0);

            WGPUBindGroupEntry e1[3]{};
            e1[0].binding = 0; e1[0].textureView = tmpView;
            e1[1].binding = 1; e1[1].textureView = cloudMip0View;
            e1[2].binding = 2; e1[2].buffer = atmoUbo; e1[2].offset = 0; e1[2].size = 32;
            WGPUBindGroupDescriptor bgDesc1{};
            bgDesc1.layout = mipmapComputeBindGroupLayout_;
            bgDesc1.entryCount = 3;
            bgDesc1.entries = e1;
            WGPUBindGroup bgTmpToCloud = wgpuDeviceCreateBindGroup(device_, &bgDesc1);

            WGPUCommandEncoderDescriptor encDesc{};
            WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
            if (enc && bgCloudToTmp && bgTmpToCloud) {
                const uint32_t wg = (atmoSize + 7u) / 8u;
                for (int i = 0; i < 4; ++i) {
                    WGPUComputePassDescriptor passDesc{};
                    WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &passDesc);
                    if (pass) {
                        uint32_t dynOffset = static_cast<uint32_t>(i) * 256u;
                        wgpuComputePassEncoderSetPipeline(pass, atmoPipe);
                        wgpuComputePassEncoderSetBindGroup(pass, 0, (i % 2 == 0) ? bgCloudToTmp : bgTmpToCloud, 1, &dynOffset);
                        wgpuComputePassEncoderDispatchWorkgroups(pass, wg, wg, 1u);
                        wgpuComputePassEncoderEnd(pass);
                        wgpuComputePassEncoderRelease(pass);
                    }
                }
                encodeMipmapChainCompute(enc, cloudTexture_, atmoSize, atmoSize, atmoMips, true);

                WGPUCommandBufferDescriptor cmdDesc{};
                WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
                wgpuCommandEncoderRelease(enc);
                if (cmd) {
                    wgpuQueueSubmit(queue_, 1, &cmd);
                    wgpuCommandBufferRelease(cmd);
                } else {
                    ok = false;
                }
            } else {
                if (enc) wgpuCommandEncoderRelease(enc);
                ok = false;
            }
            if (bgCloudToTmp) wgpuBindGroupRelease(bgCloudToTmp);
            if (bgTmpToCloud) wgpuBindGroupRelease(bgTmpToCloud);
        }

        if (atmoUbo) { wgpuBufferDestroy(atmoUbo); wgpuBufferRelease(atmoUbo); }
        if (cloudMip0View) wgpuTextureViewRelease(cloudMip0View);
        if (tmpView) wgpuTextureViewRelease(tmpView);
        wgpuTextureDestroy(tmpTex);
        wgpuTextureRelease(tmpTex);
        wgpuComputePipelineRelease(atmoPipe);
        return ok;
    }

    WGPUTexture rgbaTexture_{nullptr};
    WGPUTextureView rgbaTextureView_{nullptr};
    WGPUTextureView rgbaTextureMip0View_{nullptr};
    bool rgbaAtlasMipsDirty_{false};
    void releaseMarbleComputeResources() {
        if (carraraCompPipe_) { wgpuComputePipelineRelease(carraraCompPipe_); carraraCompPipe_ = nullptr; }
        if (neroCompPipe_) { wgpuComputePipelineRelease(neroCompPipe_); neroCompPipe_ = nullptr; }
        if (verdeCompPipe_) { wgpuComputePipelineRelease(verdeCompPipe_); verdeCompPipe_ = nullptr; }
        if (carraraCompPl_) { wgpuPipelineLayoutRelease(carraraCompPl_); carraraCompPl_ = nullptr; }
        if (carraraCompBgl_) { wgpuBindGroupLayoutRelease(carraraCompBgl_); carraraCompBgl_ = nullptr; }
        if (carraraUbo_) { wgpuBufferDestroy(carraraUbo_); wgpuBufferRelease(carraraUbo_); carraraUbo_ = nullptr; }
    }

    static bool isBiancoCarrara(float u0, float u1, float u2, float u3) noexcept {
        if (u0 + u1 + u2 < 0.001f) return true; // Default unset option = Bianco Carrara
        const float d0 = u0 - 0.89f;
        const float d1 = u1 - 0.89f;
        const float d2 = u2 - 0.88f;
        const float d3 = u3 - (-0.5f);
        return (d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3) < 0.02f;
    }

    static bool isNeroMarquina(float u0, float u1, float u2, float u3) noexcept {
        if (u0 + u1 + u2 < 0.001f) return false;
        const float d0 = u0 - 0.09f;
        const float d1 = u1 - 0.095f;
        const float d2 = u2 - 0.11f;
        const float d3 = u3 - 1.0f;
        return (d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3) < 0.02f;
    }

    static bool isVerdeAlpi(float u0, float u1, float u2, float u3) noexcept {
        if (u0 + u1 + u2 < 0.001f) return false;
        const float d0 = u0 - 0.085f;
        const float d1 = u1 - 0.175f;
        const float d2 = u2 - 0.12f;
        const float d3 = u3 - 0.8f;
        return (d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3) < 0.02f;
    }

    bool ensureCarraraComputePipeline() {
        if (carraraCompPipe_ && carraraCompBgl_ && carraraCompPl_ && carraraUbo_) {
            return true;
        }
        if (!device_) return false;

        if (!carraraUbo_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 32u;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            carraraUbo_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
            if (!carraraUbo_) return false;
        }
        if (!carraraCompBgl_) {
            WGPUBindGroupLayoutEntry e[3]{};
            e[0].binding = 0; e[0].visibility = WGPUShaderStage_Compute;
            e[0].buffer.type = WGPUBufferBindingType_Uniform;
            e[0].buffer.minBindingSize = 32;
            e[1].binding = 1; e[1].visibility = WGPUShaderStage_Compute;
            e[1].storageTexture.access = WGPUStorageTextureAccess_WriteOnly;
            e[1].storageTexture.format = WGPUTextureFormat_RGBA8Unorm;
            e[1].storageTexture.viewDimension = WGPUTextureViewDimension_2D;
            e[2].binding = 2; e[2].visibility = WGPUShaderStage_Compute;
            e[2].storageTexture.access = WGPUStorageTextureAccess_WriteOnly;
            e[2].storageTexture.format = WGPUTextureFormat_RGBA8Unorm;
            e[2].storageTexture.viewDimension = WGPUTextureViewDimension_2D;
            WGPUBindGroupLayoutDescriptor d{}; d.entryCount = 3; d.entries = e;
            carraraCompBgl_ = wgpuDeviceCreateBindGroupLayout(device_, &d);
            if (!carraraCompBgl_) return false;
            WGPUPipelineLayoutDescriptor pl{}; pl.bindGroupLayoutCount = 1; pl.bindGroupLayouts = &carraraCompBgl_;
            carraraCompPl_ = wgpuDeviceCreatePipelineLayout(device_, &pl);
            if (!carraraCompPl_) return false;
        }
        if (!carraraCompPipe_) {
            static constexpr const char* kCarraraWgsl = R"(
struct CarraraUbo {
    width: u32,
    height: u32,
    seed: f32,
    roughness: f32,
    relief: f32,
    pad0: f32,
    pad1: f32,
    pad2: f32,
};

@group(0) @binding(0) var<uniform> u: CarraraUbo;
@group(0) @binding(1) var outAlbedo: texture_storage_2d<rgba8unorm, write>;
@group(0) @binding(2) var outMat: texture_storage_2d<rgba8unorm, write>;

fn hash21(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + vec3<f32>(dot(p3, vec3<f32>(p3.y + 33.33, p3.z + 33.33, p3.x + 33.33)));
    return fract((p3.x + p3.y) * p3.z);
}

fn grad2(ip: vec2<f32>) -> vec2<f32> {
    let a = hash21(ip) * 6.28318530718;
    return vec2<f32>(cos(a), sin(a));
}

// Smooth quintic 2D gradient noise in [-1, 1]
fn snoise(p: vec2<f32>) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    let a = dot(grad2(i + vec2<f32>(0.0, 0.0)), f - vec2<f32>(0.0, 0.0));
    let b = dot(grad2(i + vec2<f32>(1.0, 0.0)), f - vec2<f32>(1.0, 0.0));
    let c = dot(grad2(i + vec2<f32>(0.0, 1.0)), f - vec2<f32>(0.0, 1.0));
    let d = dot(grad2(i + vec2<f32>(1.0, 1.0)), f - vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, w.x), mix(c, d, w.x), w.y) * 1.41421356;
}

fn rot2(p: vec2<f32>, c: f32, s: f32) -> vec2<f32> {
    return vec2<f32>(p.x * c - p.y * s, p.x * s + p.y * c);
}

// 6-octave smooth FBM in [0, 1]
fn fbm6(pIn: vec2<f32>) -> f32 {
    var p = pIn;
    var sum = 0.0;
    var amp = 0.5;
    var norm = 0.0;
    for (var i = 0; i < 6; i = i + 1) {
        sum = sum + (snoise(p) * 0.5 + 0.5) * amp;
        norm = norm + amp;
        p = rot2(p * 2.02 + vec2<f32>(13.7, 7.9), 0.80, 0.60);
        amp = amp * 0.52;
    }
    return sum / norm;
}

// Musgrave ridged multifractal in [0, 1] — produces delicate branching mineral wisps
fn ridged5(pIn: vec2<f32>) -> f32 {
    var p = pIn;
    var sum = 0.0;
    var amp = 0.5;
    var weight = 1.0;
    var norm = 0.0;
    for (var i = 0; i < 5; i = i + 1) {
        var n = 1.0 - abs(snoise(p));
        n = n * n * weight;
        weight = clamp(n * 1.85, 0.0, 1.0);
        sum = sum + n * amp;
        norm = norm + amp;
        p = rot2(p * 2.07 + vec2<f32>(9.3, 17.1), 0.80, -0.60);
        amp = amp * 0.52;
    }
    return sum / norm;
}

// Evaluates Bianco Carrara geological density fields at slab point p:
// returns vec4(broadCloud, midFeatheredBand, fineMineralWisp, microCrystalHeight)
fn evalCarrara(p: vec2<f32>) -> vec4<f32> {
    // 1. Two-level Inigo Quilez nested domain warp (full f32 precision, zero ping-pong blur)
    let q = vec2<f32>(
        fbm6(p * 0.85 + vec2<f32>(1.7, 9.2)),
        fbm6(p * 0.85 + vec2<f32>(8.3, 2.8))
    ) - vec2<f32>(0.5);

    let r = vec2<f32>(
        fbm6(p * 1.65 + q * 2.10 + vec2<f32>(4.1, 6.7)),
        fbm6(p * 1.65 + q * 2.10 + vec2<f32>(12.4, 3.3))
    ) - vec2<f32>(0.5);

    let warped = p + q * 1.25 + r * 0.58;

    // 2. Broad, soft diagonal milky/smoky-grey calcite clouds (calm misty base)
    let diagCloud = fbm6(vec2<f32>(warped.x * 0.55, warped.y * 1.35) + vec2<f32>(2.4, 5.1));
    let subCloud  = fbm6(vec2<f32>(warped.x * 1.15, warped.y * 2.25) + vec2<f32>(14.2, 8.7));
    let broadCloud = clamp(diagCloud * 0.65 + subCloud * 0.35, 0.0, 1.0);

    // 3. Soft feathered diagonal smoky-grey mineral bands (dissolve organically across the slab)
    let densityMask = smoothstep(0.28, 0.78, fbm6(p * 0.62 + q * 0.65 + vec2<f32>(19.3, 4.4)));
    let bandField = ridged5(vec2<f32>(warped.x * 0.72, warped.y * 1.95) + vec2<f32>(6.8, 11.2));
    let midBand = smoothstep(0.36, 0.84, bandField) * mix(0.28, 1.0, densityMask);

    // 4. Delicate secondary branching grey-mineral wisps (feathery, never harsh black lines)
    let wispCoord = rot2(warped, 0.94, -0.34) * vec2<f32>(1.45, 2.85) + r * 0.45;
    let wispField = ridged5(wispCoord + vec2<f32>(23.1, 7.6));
    let wispMask  = smoothstep(0.34, 0.82, fbm6(warped * 1.20 + vec2<f32>(3.5, 16.9)));
    let fineWisp  = smoothstep(0.56, 0.94, wispField) * wispMask;

    // 5. Fine powdery crystalline calcite texture
    let crystal = fbm6(p * 11.5 + r * 1.4);

    return vec4<f32>(broadCloud, midBand, fineWisp, crystal);
}

// Organic 35mm photographic film grain (triangular fine silver-halide + soft 2px clump + subtle chroma)
fn applyPhotographicGrain(col: vec3<f32>, gid: vec2<u32>, seed: f32) -> vec3<f32> {
    let p1 = vec2<f32>(f32(gid.x), f32(gid.y)) + vec2<f32>(seed * 13.7, seed * 29.3);
    let p2 = floor(p1 * 0.5);
    let fineLuma = (hash21(p1) + hash21(p1 + vec2<f32>(37.1, 17.9)) - 1.0) * 0.020;
    let clumpLuma = (hash21(p2 + vec2<f32>(11.3, 53.7)) + hash21(p2 + vec2<f32>(71.9, 23.1)) - 1.0) * 0.012;
    let chR = (hash21(p1 + vec2<f32>(91.2, 4.7)) - 0.5) * 0.006;
    let chB = (hash21(p1 + vec2<f32>(19.4, 83.1)) - 0.5) * 0.006;

    let luma = dot(col, vec3<f32>(0.299, 0.587, 0.114));
    let midWeight = 0.60 + 0.40 * (1.0 - abs(luma * 2.0 - 1.0));
    let gL = (fineLuma + clumpLuma) * midWeight;
    return col + vec3<f32>(gL + chR * midWeight, gL, gL + chB * midWeight);
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
    if (gid.x >= u.width || gid.y >= u.height) { return; }
    let coord = vec2<i32>(i32(gid.x), i32(gid.y));
    let uv = (vec2<f32>(f32(gid.x), f32(gid.y)) + vec2<f32>(0.5)) / vec2<f32>(f32(u.width), f32(u.height));
    let aspect = f32(u.width) / max(f32(u.height), 1.0);

    let seedOff = vec2<f32>(
        fract(sin(u.seed * 12.9898 + 1.7) * 43758.5453) * 24.0,
        fract(sin(u.seed * 78.233 + 4.3) * 28461.9137) * 24.0
    );

    // Gentle ~32 deg diagonal metamorphic strike (bottom-left to top-right, matching Carrara reference)
    let p0 = vec2<f32>((uv.x - 0.5) * aspect, uv.y - 0.5) * 1.95;
    let slab = rot2(p0, 0.848, -0.530) + seedOff;

    let fC = evalCarrara(slab);

    // Bianco Carrara palette calibrated to reference tile:
    // Luminous cool-white calcite base + misty pale silver-grey clouds + soft dove-grey feathered wisps
    let brightCalcite = vec3<f32>(0.915, 0.922, 0.925);
    let baseCalcite   = vec3<f32>(0.845, 0.855, 0.862);
    let mistyGrey     = vec3<f32>(0.735, 0.748, 0.760);
    let doveVein      = vec3<f32>(0.585, 0.600, 0.618);
    let deepMineral   = vec3<f32>(0.465, 0.480, 0.498);

    // 1. Milky translucent calcite base with subtle broad diagonal luminance drift
    var col = mix(baseCalcite, brightCalcite, smoothstep(0.28, 0.78, fC.x));
    // Subtle powdery crystalline variation inside the white matrix
    col = col * mix(0.975, 1.020, fC.w);

    // 2. Broad hazy smoky-grey subsurface clouds
    let cloudAmt = smoothstep(0.32, 0.86, 1.0 - fC.x) * 0.52 + fC.y * 0.36;
    col = mix(col, mistyGrey, clamp(cloudAmt, 0.0, 0.72));

    // 3. Feathered diagonal dove-grey mineral bands
    col = mix(col, doveVein, clamp(fC.y * 0.56, 0.0, 0.62));

    // 4. Delicate darker mineral wisps & fine dusty graphite specks
    col = mix(col, deepMineral, clamp(fC.z * 0.54, 0.0, 0.58));

    // 5. Very soft, natural lens/tabletop edge falloff + organic 35mm photographic film grain
    let dVig = length(vec2<f32>((uv.x - 0.5) * 1.24, (uv.y - 0.5) * 1.24));
    let vig = 1.0 - smoothstep(0.52, 1.20, dVig) * 0.09;
    col = applyPhotographicGrain(col * vig, gid.xy, u.seed);
    col = clamp(col, vec3<f32>(0.0), vec3<f32>(1.0));

    // 6. Subtle honed/polished Carrara PBR material map (analytical central-difference micro-relief)
    let eps = 1.95 / max(f32(u.height), 1.0);
    let hC = 0.5 + (fC.w - 0.5) * 0.14 - fC.z * 0.18 - fC.y * 0.06;
    let fR = evalCarrara(slab + vec2<f32>(eps, 0.0));
    let fU = evalCarrara(slab + vec2<f32>(0.0, eps));
    let hR = 0.5 + (fR.w - 0.5) * 0.14 - fR.z * 0.18 - fR.y * 0.06;
    let hU = 0.5 + (fU.w - 0.5) * 0.14 - fU.z * 0.18 - fU.y * 0.06;

    let rawSlope = vec2<f32>(-(hR - hC), -(hU - hC)) * max(0.05, u.relief * 6.0);
    let slopeLen = length(rawSlope);
    let compLen = 0.22 * (slopeLen / (slopeLen + 0.45));
    let nXY = select(vec2<f32>(0.0, 0.0), rawSlope * (compLen / slopeLen), slopeLen > 1e-5);
    let n = normalize(vec3<f32>(nXY, sqrt(max(0.01, 1.0 - dot(nXY, nXY)))));

    let roughOut = clamp(u.roughness + fC.z * 0.09 + fC.y * 0.03, 0.04, 0.55);

    textureStore(outAlbedo, coord, vec4<f32>(col, 1.0));
    textureStore(outMat, coord, vec4<f32>(n.x * 0.5 + 0.5, n.y * 0.5 + 0.5, roughOut, clamp(hC, 0.0, 1.0)));
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kCarraraWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;
            WGPUComputePipelineDescriptor cpDesc{};
            cpDesc.layout = carraraCompPl_;
            cpDesc.compute.module = sm;
            cpDesc.compute.entryPoint = makeWgpuStringView("cs_main");
            carraraCompPipe_ = wgpuDeviceCreateComputePipeline(device_, &cpDesc);
            wgpuShaderModuleRelease(sm);
            if (!carraraCompPipe_) return false;
        }
        return true;
    }

    bool bakeCarraraCompute(uint32_t bw, uint32_t bh, float seed, float roughness, float reliefStrength) {
        if (!device_ || !queue_ || !bgTextureView_ || !bgMaterialView_ || bw == 0u || bh == 0u) return false;
        if (!ensureCarraraComputePipeline()) return false;

        struct CarraraUbo {
            uint32_t width;
            uint32_t height;
            float seed;
            float roughness;
            float relief;
            float pad0, pad1, pad2;
        } ubo{ bw, bh, seed, roughness, reliefStrength, 0.0f, 0.0f, 0.0f };
        wgpuQueueWriteBuffer(queue_, carraraUbo_, 0, &ubo, sizeof(ubo));

        WGPUBindGroupEntry e[3]{};
        e[0].binding = 0; e[0].buffer = carraraUbo_; e[0].offset = 0; e[0].size = sizeof(ubo);
        e[1].binding = 1; e[1].textureView = bgTextureView_;
        e[2].binding = 2; e[2].textureView = bgMaterialView_;
        WGPUBindGroupDescriptor bgDesc{};
        bgDesc.layout = carraraCompBgl_;
        bgDesc.entryCount = 3;
        bgDesc.entries = e;
        WGPUBindGroup bg = wgpuDeviceCreateBindGroup(device_, &bgDesc);
        if (!bg) return false;

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) { wgpuBindGroupRelease(bg); return false; }

        WGPUComputePassDescriptor cpDesc{};
        WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
        if (pass) {
            wgpuComputePassEncoderSetPipeline(pass, carraraCompPipe_);
            wgpuComputePassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
            wgpuComputePassEncoderDispatchWorkgroups(pass, (bw + 7u) / 8u, (bh + 7u) / 8u, 1u);
            wgpuComputePassEncoderEnd(pass);
            wgpuComputePassEncoderRelease(pass);
        }
        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        wgpuBindGroupRelease(bg);
        if (!cmd) return false;

        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        return true;
    }

    bool ensureNeroMarquinaComputePipeline() {
        if (neroCompPipe_ && carraraCompBgl_ && carraraCompPl_ && carraraUbo_) {
            return true;
        }
        if (!ensureCarraraComputePipeline()) return false;
        if (!neroCompPipe_) {
            static constexpr const char* kNeroWgsl = R"(
struct MarbleUbo {
    width: u32,
    height: u32,
    seed: f32,
    roughness: f32,
    relief: f32,
    pad0: f32,
    pad1: f32,
    pad2: f32,
};

@group(0) @binding(0) var<uniform> u: MarbleUbo;
@group(0) @binding(1) var outAlbedo: texture_storage_2d<rgba8unorm, write>;
@group(0) @binding(2) var outMat: texture_storage_2d<rgba8unorm, write>;

fn hash21(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + vec3<f32>(dot(p3, vec3<f32>(p3.y + 33.33, p3.z + 33.33, p3.x + 33.33)));
    return fract((p3.x + p3.y) * p3.z);
}

fn grad2(ip: vec2<f32>) -> vec2<f32> {
    let a = hash21(ip) * 6.28318530718;
    return vec2<f32>(cos(a), sin(a));
}

fn snoise(p: vec2<f32>) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    let a = dot(grad2(i + vec2<f32>(0.0, 0.0)), f - vec2<f32>(0.0, 0.0));
    let b = dot(grad2(i + vec2<f32>(1.0, 0.0)), f - vec2<f32>(1.0, 0.0));
    let c = dot(grad2(i + vec2<f32>(0.0, 1.0)), f - vec2<f32>(0.0, 1.0));
    let d = dot(grad2(i + vec2<f32>(1.0, 1.0)), f - vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, w.x), mix(c, d, w.x), w.y) * 1.41421356;
}

fn rot2(p: vec2<f32>, c: f32, s: f32) -> vec2<f32> {
    return vec2<f32>(p.x * c - p.y * s, p.x * s + p.y * c);
}

fn fbm4(pIn: vec2<f32>) -> f32 {
    var p = pIn;
    var sum = 0.0;
    var amp = 0.5;
    var norm = 0.0;
    for (var i = 0; i < 4; i = i + 1) {
        sum = sum + (snoise(p) * 0.5 + 0.5) * amp;
        norm = norm + amp;
        p = rot2(p * 2.04 + vec2<f32>(13.7, 7.9), 0.80, 0.60);
        amp = amp * 0.52;
    }
    return sum / norm;
}

// Brittle tectonic kink displacement: sweeping wave-like macro curve + angular kinks + jagged micro-sawtooth
fn faultDisp(p: vec2<f32>, seedOff: vec2<f32>, ampScale: f32) -> f32 {
    let q = p + seedOff;
    let macroWave  = snoise(q * 0.58) * 0.46;
    let midBend    = snoise(q * 1.55 + vec2<f32>(5.3, 11.7)) * 0.17;
    let sharpKink  = (abs(snoise(q * 3.60 + vec2<f32>(14.1, 3.2))) - 0.5) * 0.11;
    let jagMicro   = snoise(q * 11.0 + vec2<f32>(21.7, 9.4)) * 0.022
                   + snoise(q * 25.0 + vec2<f32>(7.2, 31.8)) * 0.007;
    return (macroWave + midBend + sharpKink + jagMicro) * ampScale;
}

// Evaluates a brittle calcite fracture with sparse, localized sea-foam splashes (early-outs ~88% of pixels!)
// returns vec3(crispCalciteCore, sparseSeaFoamSplash, subsurfaceSmoke)
fn evalNeroVein(p: vec2<f32>, normal: vec2<f32>, offset: f32, seedOff: vec2<f32>,
                baseWidth: f32, pixW: f32, allowFoam: f32) -> vec3<f32> {
    let disp = faultDisp(p, seedOff, 1.0);
    let signedD = dot(p, normal) - offset + disp;
    let dist = abs(signedD);

    // Fast spatial early-out: skip all expensive foam/presence noise when far from this fracture
    let maxReach = select(0.035, 0.135, allowFoam > 0.5);
    if (dist > maxReach) {
        return vec3<f32>(0.0);
    }

    // Along-fault variation: pinches, fades out in places, stays crisp elsewhere
    let along = fbm4(p * 1.25 + seedOff * 1.3);
    let presence = smoothstep(0.20, 0.74, along);
    if (presence < 0.01) {
        return vec3<f32>(0.0);
    }

    let wCore = max(pixW * 0.85, baseWidth * (0.28 + 1.35 * pow(along, 1.55)));
    // Mostly clean, crisp jagged calcite fracture (subtle edge micro-breakup, not uniformly foamy)
    let edgeNoise = snoise(p * 26.0 + seedOff) * 0.5 + 0.5;
    let core = (1.0 - smoothstep(wCore * 0.25, wCore * (0.85 + 0.45 * edgeNoise) + pixW * 0.9, dist)) * presence;

    // Sparse, inconsistent localized sea-foam splashes (only ~20-30% of fracture length erupts into lacy foam!)
    var spray = 0.0;
    var smoke = 0.0;
    if (allowFoam > 0.5 && dist < 0.135) {
        let foamPatch = smoothstep(0.62, 0.86, fbm4(p * 2.05 + seedOff * 2.1 + vec2<f32>(8.3, 15.7))) * presence;
        if (foamPatch > 0.01) {
            let crestSide = mix(0.55, 1.45, smoothstep(-0.03, 0.03, signedD));
            let sprayWidth = wCore + 0.082 * foamPatch * crestSide;
            if (dist < sprayWidth * 1.8 + pixW * 3.0) {
                let foamCoarse = fbm4(p * 7.5 + seedOff * 1.7);
                let foamFine   = fbm4(p * 22.0 + seedOff * 2.3);
                let lacy = foamCoarse * 0.52 + foamFine * 0.48;
                let sprayEnv = 1.0 - smoothstep(wCore * 0.3, sprayWidth + pixW * 2.0, dist);
                spray = smoothstep(0.42, 0.76, sprayEnv * (0.30 + 1.20 * lacy)) * foamPatch;
                smoke = (1.0 - smoothstep(wCore * 0.4, sprayWidth * 1.75 + pixW * 3.0, dist)) * foamPatch * (0.35 + 0.65 * foamCoarse);
            }
        }
    }

    // Subtle tight crystalline transition right next to crisp fracture
    smoke = max(smoke, (1.0 - smoothstep(wCore * 0.5, wCore * 3.8 + pixW * 2.5, dist)) * 0.35 * presence);
    return vec3<f32>(core, spray, smoke);
}

// Sparse, intermittent hairline calcite thread (fast early-out)
fn evalHairline(p: vec2<f32>, normal: vec2<f32>, offset: f32, seedOff: vec2<f32>, pixW: f32) -> f32 {
    let disp = faultDisp(p, seedOff, 0.85);
    let dist = abs(dot(p, normal) - offset + disp);
    if (dist > 0.014) {
        return 0.0;
    }
    let presence = smoothstep(0.38, 0.80, fbm4(p * 1.45 + seedOff * 1.9));
    let w = max(pixW * 0.75, 0.0017);
    return (1.0 - smoothstep(w * 0.2, w + pixW * 0.85, dist)) * presence;
}

// Evaluates Nero Marquina fractures, sparse localized sea-foam splashes, and limestone impurities:
// returns vec4(brightCalcite, lacySeaFoam, smokySubsurface, darkBodyWave)
fn evalNero(p: vec2<f32>, pixW: f32) -> vec4<f32> {
    let nMain   = vec2<f32>(0.829, -0.559); // ~56 deg primary diagonal
    let nCross1 = vec2<f32>(0.423, -0.906); // ~25 deg cross-hairline
    let nCross2 = vec2<f32>(0.643,  0.766); // ~-40 deg cross-hairline

    // 1. THREE primary diagonal fractures (slightly more lines, sparse localized foam)
    let s0 = evalNeroVein(p, nMain, -0.78, vec2<f32>( 3.4, 11.2), 0.0052, pixW, 1.0);
    let s1 = evalNeroVein(p, nMain,  0.04, vec2<f32>(18.7,  5.9), 0.0060, pixW, 1.0);
    let s2 = evalNeroVein(p, nMain,  0.84, vec2<f32>(31.5, 19.4), 0.0044, pixW, 1.0);

    // 2. One bifurcating splinter fork branching off the center main fracture
    var forkCore = 0.0;
    var forkSpray = 0.0;
    let forkDisp = faultDisp(p, vec2<f32>(18.7, 5.9), 0.76) + faultDisp(p * 1.55, vec2<f32>(41.2, 9.5), 0.24);
    let forkD = abs(dot(p, nMain) - (0.10) + forkDisp);
    if (forkD < 0.06) {
        let forkEnv = smoothstep(0.40, 0.80, fbm4(p * 1.7 + vec2<f32>(6.1, 22.4)));
        let forkW = max(pixW * 0.8, 0.0026);
        forkCore = (1.0 - smoothstep(forkW * 0.2, forkW + pixW * 0.85, forkD)) * forkEnv * 0.80;
        let forkFoamPatch = smoothstep(0.68, 0.88, fbm4(p * 2.5 + vec2<f32>(14.3, 8.7)));
        if (forkFoamPatch > 0.01) {
            forkSpray = (1.0 - smoothstep(forkW * 0.2, forkW * 4.5 + pixW * 2.0, forkD)) * forkEnv * forkFoamPatch * 0.60;
        }
    }

    // 3. THREE sparse, intermittent cross-cutting hairline fractures
    let h1 = evalHairline(p, nCross1, -0.46, vec2<f32>(61.3,  7.2), pixW) * 0.68;
    let h2 = evalHairline(p, nCross1,  0.48, vec2<f32>(74.8, 18.5), pixW) * 0.58;
    let h3 = evalHairline(p, nCross2,  0.18, vec2<f32>(88.1, 31.4), pixW) * 0.62;

    // 4. Organic limestone impurities (cheaper single-warp evaluation):
    //    (a) Rare isolated floating smoky-white mineral smudges
    let smudgeMacro = smoothstep(0.73, 0.91, fbm4(p * 2.2 + vec2<f32>(31.2, 14.8)));
    var floatingFoam = 0.0;
    if (smudgeMacro > 0.01) {
        let smudgeDetail = fbm4(p * 15.0 + vec2<f32>(7.4, 21.1));
        floatingFoam = smudgeMacro * smoothstep(0.48, 0.82, smudgeDetail) * 0.48;
    }

    //    (b) Tiny scattered pale calcite / fossil pinpoint flecks
    let fleckA = snoise(p * 36.0 + vec2<f32>(5.2, 17.9)) * 0.5 + 0.5;
    let fleckB = snoise(p * 64.0 + vec2<f32>(23.1, 8.4)) * 0.5 + 0.5;
    let fossilFlecks = smoothstep(0.70, 0.83, fleckA * fleckB) * 0.48;

    //    (c) Subtle dark wave-like slate swells in the obsidian body
    let bodyWave = fbm4(rot2(p, 0.83, -0.56) * vec2<f32>(1.15, 2.15) + vec2<f32>(12.4, 8.9));

    let brightCore = clamp(max(max(max(s0.x, s1.x), s2.x), max(forkCore, max(h1, max(h2, h3)))), 0.0, 1.0);
    let lacySpray  = clamp(max(max(max(s0.y, s1.y), s2.y), max(forkSpray, floatingFoam)) + fossilFlecks * 0.60, 0.0, 1.0);
    let smoke      = clamp(max(max(s0.z, s1.z), s2.z) + smudgeMacro * 0.24, 0.0, 1.0);
    return vec4<f32>(brightCore, lacySpray, smoke, bodyWave);
}

fn applyNeroGrain(col: vec3<f32>, gid: vec2<u32>, seed: f32) -> vec3<f32> {
    let p1 = vec2<f32>(f32(gid.x), f32(gid.y)) + vec2<f32>(seed * 13.7, seed * 29.3);
    let p2 = floor(p1 * 0.5);
    let fineLuma = (hash21(p1) + hash21(p1 + vec2<f32>(37.1, 17.9)) - 1.0) * 0.018;
    let clumpLuma = (hash21(p2 + vec2<f32>(11.3, 53.7)) + hash21(p2 + vec2<f32>(71.9, 23.1)) - 1.0) * 0.011;
    let chR = (hash21(p1 + vec2<f32>(91.2, 4.7)) - 0.5) * 0.005;
    let chB = (hash21(p1 + vec2<f32>(19.4, 83.1)) - 0.5) * 0.005;

    let luma = dot(col, vec3<f32>(0.299, 0.587, 0.114));
    let weight = 0.50 + 0.50 * (1.0 - abs(luma * 2.0 - 1.0));
    let gL = (fineLuma + clumpLuma) * weight;
    return col + vec3<f32>(gL + chR * weight, gL, gL + chB * weight);
}

// Workgroup shared height tile eliminates 2 redundant evalNero() calls per pixel (3x speedup!)
var<workgroup> wgHeight: array<f32, 64>;

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>,
           @builtin(local_invocation_id) lid: vec3<u32>) {
    let inBounds = (gid.x < u.width && gid.y < u.height);
    let lx = lid.x;
    let ly = lid.y;
    let lIdx = ly * 8u + lx;

    var col = vec3<f32>(0.0);
    var hC = 0.5;
    var roughOut = 0.10;

    if (inBounds) {
        let uv = (vec2<f32>(f32(gid.x), f32(gid.y)) + vec2<f32>(0.5)) / vec2<f32>(f32(u.width), f32(u.height));
        let aspect = f32(u.width) / max(f32(u.height), 1.0);
        let seedOff = vec2<f32>(
            fract(sin(u.seed * 12.9898 + 1.7) * 43758.5453) * 0.65 - 0.325,
            fract(sin(u.seed * 78.233 + 4.3) * 28461.9137) * 0.65 - 0.325
        );

        let slabScale = 2.05;
        let p = vec2<f32>((uv.x - 0.5) * aspect, uv.y - 0.5) * slabScale + seedOff;
        let pixW = slabScale / max(f32(u.height), 1.0);

        let vC = evalNero(p, pixW);

        // Velvety obsidian-black limestone body with subtle dark wave-like slate swells
        let deepObsidian = vec3<f32>(0.032, 0.035, 0.040);
        let slateSwell   = vec3<f32>(0.092, 0.097, 0.108);
        col = mix(deepObsidian, slateSwell, smoothstep(0.30, 0.86, vC.w) * 0.55);

        // Subtle smoky-grey subsurface cloud beneath localized foamy calcite splashes
        let smokySub = vec3<f32>(0.30, 0.32, 0.35);
        col = mix(col, smokySub, clamp(vC.z * 0.36, 0.0, 0.42));

        // Sparse lacy sea-foam splashes & scattered pale fossil flecks
        let foamShade = 0.72 + 0.24 * (snoise(p * 18.0 + vec2<f32>(4.2, 9.1)) * 0.5 + 0.5);
        col = mix(col, vec3<f32>(0.90, 0.91, 0.92) * foamShade, clamp(vC.y * 0.86, 0.0, 0.90));

        // Crisp bright alabaster-white calcite fracture cores
        let whiteShade = 0.88 + 0.11 * (snoise(p * 22.0) * 0.5 + 0.5);
        col = mix(col, vec3<f32>(0.98, 0.98, 0.975) * whiteShade, clamp(vC.x * 0.95, 0.0, 0.97));

        // Gentle edge vignette + organic photographic film grain
        let dVig = length(vec2<f32>((uv.x - 0.5) * 1.26, (uv.y - 0.5) * 1.26));
        let vig = 1.0 - smoothstep(0.54, 1.22, dVig) * 0.12;
        col = clamp(applyNeroGrain(col * vig, gid.xy, u.seed), vec3<f32>(0.0), vec3<f32>(1.0));

        hC = 0.5 + vC.x * 0.14 + vC.y * 0.09 + (vC.w - 0.5) * 0.06;
        roughOut = clamp(u.roughness - vC.x * 0.02 + vC.y * 0.04, 0.04, 0.50);
    }

    wgHeight[lIdx] = hC;
    workgroupBarrier();

    if (!inBounds) { return; }

    // Finite-difference normal from workgroup shared memory (zero extra noise evaluations!)
    let hL = wgHeight[ly * 8u + select(lx - 1u, lx, lx == 0u)];
    let hR = wgHeight[ly * 8u + select(lx + 1u, lx, lx == 7u)];
    let hT = wgHeight[select(ly - 1u, ly, ly == 0u) * 8u + lx];
    let hB = wgHeight[select(ly + 1u, ly, ly == 7u) * 8u + lx];
    let dX = (hR - hL) * select(0.5, 1.0, lx == 0u || lx == 7u);
    let dY = (hB - hT) * select(0.5, 1.0, ly == 0u || ly == 7u);

    let rawSlope = vec2<f32>(-dX, -dY) * max(0.05, u.relief * 5.0);
    let slopeLen = length(rawSlope);
    let compLen = 0.22 * (slopeLen / (slopeLen + 0.45));
    let nXY = select(vec2<f32>(0.0, 0.0), rawSlope * (compLen / slopeLen), slopeLen > 1e-5);
    let n = normalize(vec3<f32>(nXY, sqrt(max(0.01, 1.0 - dot(nXY, nXY)))));

    let coord = vec2<i32>(i32(gid.x), i32(gid.y));
    textureStore(outAlbedo, coord, vec4<f32>(col, 1.0));
    textureStore(outMat, coord, vec4<f32>(n.x * 0.5 + 0.5, n.y * 0.5 + 0.5, roughOut, clamp(hC, 0.0, 1.0)));
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kNeroWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;
            WGPUComputePipelineDescriptor cpDesc{};
            cpDesc.layout = carraraCompPl_;
            cpDesc.compute.module = sm;
            cpDesc.compute.entryPoint = makeWgpuStringView("cs_main");
            neroCompPipe_ = wgpuDeviceCreateComputePipeline(device_, &cpDesc);
            wgpuShaderModuleRelease(sm);
            if (!neroCompPipe_) return false;
        }
        return true;
    }

    bool bakeNeroMarquinaCompute(uint32_t bw, uint32_t bh, float seed, float roughness, float reliefStrength) {
        if (!device_ || !queue_ || !bgTextureView_ || !bgMaterialView_ || bw == 0u || bh == 0u) return false;
        if (!ensureNeroMarquinaComputePipeline()) return false;

        struct MarbleUbo {
            uint32_t width;
            uint32_t height;
            float seed;
            float roughness;
            float relief;
            float pad0, pad1, pad2;
        } ubo{ bw, bh, seed, roughness, reliefStrength, 0.0f, 0.0f, 0.0f };
        wgpuQueueWriteBuffer(queue_, carraraUbo_, 0, &ubo, sizeof(ubo));

        WGPUBindGroupEntry e[3]{};
        e[0].binding = 0; e[0].buffer = carraraUbo_; e[0].offset = 0; e[0].size = sizeof(ubo);
        e[1].binding = 1; e[1].textureView = bgTextureView_;
        e[2].binding = 2; e[2].textureView = bgMaterialView_;
        WGPUBindGroupDescriptor bgDesc{};
        bgDesc.layout = carraraCompBgl_;
        bgDesc.entryCount = 3;
        bgDesc.entries = e;
        WGPUBindGroup bg = wgpuDeviceCreateBindGroup(device_, &bgDesc);
        if (!bg) return false;

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) { wgpuBindGroupRelease(bg); return false; }

        WGPUComputePassDescriptor cpDesc{};
        WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
        if (pass) {
            wgpuComputePassEncoderSetPipeline(pass, neroCompPipe_);
            wgpuComputePassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
            wgpuComputePassEncoderDispatchWorkgroups(pass, (bw + 7u) / 8u, (bh + 7u) / 8u, 1u);
            wgpuComputePassEncoderEnd(pass);
            wgpuComputePassEncoderRelease(pass);
        }
        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        wgpuBindGroupRelease(bg);
        if (!cmd) return false;

        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        return true;
    }

    bool ensureVerdeAlpiComputePipeline() {
        if (verdeCompPipe_ && carraraCompBgl_ && carraraCompPl_ && carraraUbo_) {
            return true;
        }
        if (!ensureCarraraComputePipeline()) return false;
        if (!verdeCompPipe_) {
            static constexpr const char* kVerdeWgsl = R"(
struct MarbleUbo {
    width: u32,
    height: u32,
    seed: f32,
    roughness: f32,
    relief: f32,
    pad0: f32,
    pad1: f32,
    pad2: f32,
};

@group(0) @binding(0) var<uniform> u: MarbleUbo;
@group(0) @binding(1) var outAlbedo: texture_storage_2d<rgba8unorm, write>;
@group(0) @binding(2) var outMat: texture_storage_2d<rgba8unorm, write>;

fn hash21(p: vec2<f32>) -> f32 {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * 0.1031);
    p3 = p3 + vec3<f32>(dot(p3, vec3<f32>(p3.y + 33.33, p3.z + 33.33, p3.x + 33.33)));
    return fract((p3.x + p3.y) * p3.z);
}

fn hash22(p: vec2<f32>) -> vec2<f32> {
    var p3 = fract(vec3<f32>(p.x, p.y, p.x) * vec3<f32>(0.1031, 0.1030, 0.0973));
    p3 = p3 + vec3<f32>(dot(p3, vec3<f32>(p3.y + 33.33, p3.z + 33.33, p3.x + 33.33)));
    return fract(vec2<f32>((p3.x + p3.y) * p3.z, (p3.x + p3.z) * p3.y));
}

fn grad2(ip: vec2<f32>) -> vec2<f32> {
    let a = hash21(ip) * 6.28318530718;
    return vec2<f32>(cos(a), sin(a));
}

fn snoise(p: vec2<f32>) -> f32 {
    let i = floor(p);
    let f = fract(p);
    let w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    let a = dot(grad2(i + vec2<f32>(0.0, 0.0)), f - vec2<f32>(0.0, 0.0));
    let b = dot(grad2(i + vec2<f32>(1.0, 0.0)), f - vec2<f32>(1.0, 0.0));
    let c = dot(grad2(i + vec2<f32>(0.0, 1.0)), f - vec2<f32>(0.0, 1.0));
    let d = dot(grad2(i + vec2<f32>(1.0, 1.0)), f - vec2<f32>(1.0, 1.0));
    return mix(mix(a, b, w.x), mix(c, d, w.x), w.y) * 1.41421356;
}

fn rot2(p: vec2<f32>, c: f32, s: f32) -> vec2<f32> {
    return vec2<f32>(p.x * c - p.y * s, p.x * s + p.y * c);
}

fn fbm4(pIn: vec2<f32>) -> f32 {
    var p = pIn;
    var sum = 0.0;
    var amp = 0.5;
    var norm = 0.0;
    for (var i = 0; i < 4; i = i + 1) {
        sum = sum + (snoise(p) * 0.5 + 0.5) * amp;
        norm = norm + amp;
        p = rot2(p * 2.04 + vec2<f32>(13.7, 7.9), 0.80, 0.60);
        amp = amp * 0.52;
    }
    return sum / norm;
}

fn ridged4(pIn: vec2<f32>) -> f32 {
    var p = pIn;
    var sum = 0.0;
    var amp = 0.5;
    var weight = 1.0;
    var norm = 0.0;
    for (var i = 0; i < 4; i = i + 1) {
        var n = 1.0 - abs(snoise(p));
        n = n * n * weight;
        weight = clamp(n * 1.85, 0.0, 1.0);
        sum = sum + n * amp;
        norm = norm + amp;
        p = rot2(p * 2.08 + vec2<f32>(9.1, 16.3), 0.80, -0.60);
        amp = amp * 0.52;
    }
    return sum / norm;
}

// Fast 3x3 Voronoi returning vec2(distToCenter, cellId) for embedded dark serpentine/magnetite clasts
fn voronoiClast(p: vec2<f32>) -> vec2<f32> {
    let n = floor(p);
    let f = fract(p);
    var md = 8.0;
    var cid = 0.0;
    for (var j = -1; j <= 1; j = j + 1) {
        for (var i = -1; i <= 1; i = i + 1) {
            let g = vec2<f32>(f32(i), f32(j));
            let o = hash22(n + g) * 0.82 + vec2<f32>(0.09, 0.09);
            let r = g + o - f;
            let d = dot(r, r);
            if (d < md) {
                md = d;
                cid = hash21(n + g + vec2<f32>(29.1, 53.7));
            }
        }
    }
    return vec2<f32>(sqrt(md), cid);
}

fn shearDisp(p: vec2<f32>, seedOff: vec2<f32>) -> f32 {
    let q = p + seedOff;
    return snoise(q * 0.62) * 0.44
         + snoise(q * 1.65 + vec2<f32>(6.1, 12.4)) * 0.16
         + (abs(snoise(q * 3.80 + vec2<f32>(15.3, 4.7))) - 0.5) * 0.09
         + snoise(q * 10.5 + vec2<f32>(22.1, 8.9)) * 0.020;
}

// Broad cloudy braided sage/white calcite shear band with fast spatial early-out
// returns vec2(cloudySageZone, crispWhiteBraid)
fn evalShearZone(p: vec2<f32>, normal: vec2<f32>, offset: f32, seedOff: vec2<f32>,
                 bandHalfW: f32, pixW: f32) -> vec2<f32> {
    let disp = shearDisp(p, seedOff);
    let dist = abs(dot(p, normal) - offset + disp);
    let maxReach = bandHalfW * 2.4 + 0.08;
    if (dist > maxReach) {
        return vec2<f32>(0.0);
    }

    let along = fbm4(p * 1.25 + seedOff * 1.4);
    let detail = fbm4(p * 5.2 + seedOff * 2.1);
    let fine = fbm4(p * 14.0 + seedOff * 0.8);

    // Broad misty sage-white calcite shear cloud (swells dramatically in braided pockets)
    let wZone = bandHalfW * (0.35 + 1.55 * pow(along, 1.25));
    let cloudEnv = 1.0 - smoothstep(wZone * 0.15, wZone * (1.1 + detail * 0.85) + pixW * 2.0, dist);
    let cloud = smoothstep(0.18, 0.78, cloudEnv * (0.45 + 0.95 * (detail * 0.6 + fine * 0.4)));

    // Braided bright pale-mint/white calcite filaments twisting through the shear band
    let braidDist = abs(dist - wZone * 0.28 * (detail - 0.5));
    let wCore = max(pixW * 1.1, bandHalfW * (0.06 + 0.18 * along));
    let braid = (1.0 - smoothstep(wCore * 0.25, wCore * (0.9 + fine * 0.8) + pixW, braidDist))
              * smoothstep(0.24, 0.76, fine + 0.25 * along);

    return vec2<f32>(cloud, braid);
}

fn applyVerdeGrain(col: vec3<f32>, gid: vec2<u32>, seed: f32) -> vec3<f32> {
    let p1 = vec2<f32>(f32(gid.x), f32(gid.y)) + vec2<f32>(seed * 13.7, seed * 29.3);
    let p2 = floor(p1 * 0.5);
    let fineLuma = (hash21(p1) + hash21(p1 + vec2<f32>(37.1, 17.9)) - 1.0) * 0.020;
    let clumpLuma = (hash21(p2 + vec2<f32>(11.3, 53.7)) + hash21(p2 + vec2<f32>(71.9, 23.1)) - 1.0) * 0.012;
    let chR = (hash21(p1 + vec2<f32>(91.2, 4.7)) - 0.5) * 0.006;
    let chB = (hash21(p1 + vec2<f32>(19.4, 83.1)) - 0.5) * 0.006;

    let luma = dot(col, vec3<f32>(0.299, 0.587, 0.114));
    let weight = 0.54 + 0.46 * (1.0 - abs(luma * 2.0 - 1.0));
    let gL = (fineLuma + clumpLuma) * weight;
    return col + vec3<f32>(gL + chR * weight, gL, gL + chB * weight);
}

var<workgroup> wgVerdeHeight: array<f32, 64>;

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>,
           @builtin(local_invocation_id) lid: vec3<u32>) {
    let inBounds = (gid.x < u.width && gid.y < u.height);
    let lx = lid.x;
    let ly = lid.y;
    let lIdx = ly * 8u + lx;

    var col = vec3<f32>(0.0);
    var hC = 0.5;
    var roughOut = 0.12;

    if (inBounds) {
        let uv = (vec2<f32>(f32(gid.x), f32(gid.y)) + vec2<f32>(0.5)) / vec2<f32>(f32(u.width), f32(u.height));
        let aspect = f32(u.width) / max(f32(u.height), 1.0);
        let seedOff = vec2<f32>(
            fract(sin(u.seed * 12.9898 + 1.7) * 43758.5453) * 0.80 - 0.40,
            fract(sin(u.seed * 78.233 + 4.3) * 28461.9137) * 0.80 - 0.40
        );

        let slabScale = 2.05;
        let p = vec2<f32>((uv.x - 0.5) * aspect, uv.y - 0.5) * slabScale + seedOff;
        let pixW = slabScale / max(f32(u.height), 1.0);

        // 1. Organic serpentine domain warp for deep emerald matrix & fibrous cross-hatching
        let w1 = vec2<f32>(fbm4(p * 1.15 + vec2<f32>(2.3, 6.7)), fbm4(p * 1.15 + vec2<f32>(9.8, 3.1))) - vec2<f32>(0.5);
        let wp = p + w1 * 0.62;

        // 2. Deep serpentine emerald-forest body with rich organic mottled variation
        let greenCloud = fbm4(wp * 1.65 + vec2<f32>(4.1, 11.3));
        let greenFine  = fbm4(wp * 6.80 + vec2<f32>(17.2, 5.4));
        let deepPine    = vec3<f32>(0.032, 0.095, 0.060);
        let emeraldBody = vec3<f32>(0.088, 0.215, 0.135);
        let mossyJade   = vec3<f32>(0.150, 0.285, 0.185);
        col = mix(deepPine, emeraldBody, smoothstep(0.22, 0.78, greenCloud));
        col = mix(col, mossyJade, smoothstep(0.58, 0.92, greenCloud * 0.65 + greenFine * 0.35) * 0.55);

        // 3. Distinctive dark pine-black cross-hatched fibrous serpentine veining inside the emerald body
        let hatchA = ridged4(rot2(wp, 0.82, -0.57) * vec2<f32>(2.4, 5.6) + vec2<f32>(3.2, 8.9));
        let hatchB = ridged4(rot2(wp, 0.48,  0.88) * vec2<f32>(2.8, 6.2) + vec2<f32>(14.6, 2.7));
        let darkWeb = clamp(smoothstep(0.56, 0.92, hatchA) * 0.72 + smoothstep(0.60, 0.94, hatchB) * 0.58, 0.0, 1.0);
        let darkSerp = vec3<f32>(0.015, 0.040, 0.028);
        col = mix(col, darkSerp, darkWeb * 0.78);

        // 4. Broad, cloudy braided sage-mint & milky-white diagonal calcite shear zones
        let nShear1 = vec2<f32>(0.766, -0.643); // ~50 deg major diagonal shear band
        let nShear2 = vec2<f32>(0.927,  0.375); // ~-68 deg steep secondary branch
        let nCrack  = vec2<f32>(0.342, -0.940); // crisp pale cross-fracture

        let z0 = evalShearZone(p, nShear1,  0.42, vec2<f32>( 5.3, 12.1), 0.185, pixW);
        let z1 = evalShearZone(p, nShear1, -0.82, vec2<f32>(21.7,  4.8), 0.095, pixW);
        let z2 = evalShearZone(p, nShear2, -0.26, vec2<f32>(37.4, 16.9), 0.072, pixW);
        let z3 = evalShearZone(p, nCrack,   0.18, vec2<f32>(52.8,  9.3), 0.022, pixW);

        let sageCloud = clamp(max(max(z0.x, z1.x * 0.85), max(z2.x * 0.80, z3.x * 0.55)), 0.0, 1.0);
        let whiteBraid = clamp(max(max(z0.y, z1.y * 0.88), max(z2.y * 0.82, z3.y * 0.75)), 0.0, 1.0);

        // 5. Embedded dark magnetite / obsidian-green angular breccia clasts (even trapped inside pale shear zones!)
        let vc = voronoiClast(wp * 2.35 + vec2<f32>(8.4, 3.7));
        let clastCore = (1.0 - smoothstep(0.16, 0.42, vc.x)) * smoothstep(0.72, 0.92, vc.y);
        let clastDark = clastCore * smoothstep(0.28, 0.68, fbm4(wp * 8.5));

        // Composite cloudy sage/pale-mint shear bands, then punch dark trapped clasts & crisp white calcite braids
        let sageCol = mix(vec3<f32>(0.34, 0.46, 0.39), vec3<f32>(0.64, 0.74, 0.68), greenFine);
        let whiteMint = mix(vec3<f32>(0.80, 0.87, 0.82), vec3<f32>(0.95, 0.97, 0.94), fbm4(p * 12.0));
        col = mix(col, sageCol, sageCloud * 0.82);
        // Trapped dark serpentine/magnetite rock chunks stand out sharply against both emerald and sage shear clouds
        col = mix(col, vec3<f32>(0.014, 0.026, 0.020), clastDark * 0.88);
        // Bright braided calcite filaments weave across the shear zones
        col = mix(col, whiteMint, whiteBraid * 0.90);

        // 6. Gentle vignette + organic photographic film grain
        let dVig = length(vec2<f32>((uv.x - 0.5) * 1.26, (uv.y - 0.5) * 1.26));
        let vig = 1.0 - smoothstep(0.52, 1.20, dVig) * 0.12;
        col = clamp(applyVerdeGrain(col * vig, gid.xy, u.seed), vec3<f32>(0.0), vec3<f32>(1.0));

        hC = 0.5 + whiteBraid * 0.12 + sageCloud * 0.05 - darkWeb * 0.14 - clastDark * 0.08;
        roughOut = clamp(u.roughness + darkWeb * 0.10 + clastDark * 0.06 - whiteBraid * 0.02, 0.04, 0.55);
    }

    wgVerdeHeight[lIdx] = hC;
    workgroupBarrier();

    if (!inBounds) { return; }

    let hL = wgVerdeHeight[ly * 8u + select(lx - 1u, lx, lx == 0u)];
    let hR = wgVerdeHeight[ly * 8u + select(lx + 1u, lx, lx == 7u)];
    let hT = wgVerdeHeight[select(ly - 1u, ly, ly == 0u) * 8u + lx];
    let hB = wgVerdeHeight[select(ly + 1u, ly, ly == 7u) * 8u + lx];
    let dX = (hR - hL) * select(0.5, 1.0, lx == 0u || lx == 7u);
    let dY = (hB - hT) * select(0.5, 1.0, ly == 0u || ly == 7u);

    let rawSlope = vec2<f32>(-dX, -dY) * max(0.05, u.relief * 5.0);
    let slopeLen = length(rawSlope);
    let compLen = 0.24 * (slopeLen / (slopeLen + 0.45));
    let nXY = select(vec2<f32>(0.0, 0.0), rawSlope * (compLen / slopeLen), slopeLen > 1e-5);
    let n = normalize(vec3<f32>(nXY, sqrt(max(0.01, 1.0 - dot(nXY, nXY)))));

    let coord = vec2<i32>(i32(gid.x), i32(gid.y));
    textureStore(outAlbedo, coord, vec4<f32>(col, 1.0));
    textureStore(outMat, coord, vec4<f32>(n.x * 0.5 + 0.5, n.y * 0.5 + 0.5, roughOut, clamp(hC, 0.0, 1.0)));
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kVerdeWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc);
            if (!sm) return false;
            WGPUComputePipelineDescriptor cpDesc{};
            cpDesc.layout = carraraCompPl_;
            cpDesc.compute.module = sm;
            cpDesc.compute.entryPoint = makeWgpuStringView("cs_main");
            verdeCompPipe_ = wgpuDeviceCreateComputePipeline(device_, &cpDesc);
            wgpuShaderModuleRelease(sm);
            if (!verdeCompPipe_) return false;
        }
        return true;
    }

    bool bakeVerdeAlpiCompute(uint32_t bw, uint32_t bh, float seed, float roughness, float reliefStrength) {
        if (!device_ || !queue_ || !bgTextureView_ || !bgMaterialView_ || bw == 0u || bh == 0u) return false;
        if (!ensureVerdeAlpiComputePipeline()) return false;

        struct MarbleUbo {
            uint32_t width;
            uint32_t height;
            float seed;
            float roughness;
            float relief;
            float pad0, pad1, pad2;
        } ubo{ bw, bh, seed, roughness, reliefStrength, 0.0f, 0.0f, 0.0f };
        wgpuQueueWriteBuffer(queue_, carraraUbo_, 0, &ubo, sizeof(ubo));

        WGPUBindGroupEntry e[3]{};
        e[0].binding = 0; e[0].buffer = carraraUbo_; e[0].offset = 0; e[0].size = sizeof(ubo);
        e[1].binding = 1; e[1].textureView = bgTextureView_;
        e[2].binding = 2; e[2].textureView = bgMaterialView_;
        WGPUBindGroupDescriptor bgDesc{};
        bgDesc.layout = carraraCompBgl_;
        bgDesc.entryCount = 3;
        bgDesc.entries = e;
        WGPUBindGroup bg = wgpuDeviceCreateBindGroup(device_, &bgDesc);
        if (!bg) return false;

        WGPUCommandEncoderDescriptor encDesc{};
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, &encDesc);
        if (!enc) { wgpuBindGroupRelease(bg); return false; }

        WGPUComputePassDescriptor cpDesc{};
        WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(enc, &cpDesc);
        if (pass) {
            wgpuComputePassEncoderSetPipeline(pass, verdeCompPipe_);
            wgpuComputePassEncoderSetBindGroup(pass, 0, bg, 0, nullptr);
            wgpuComputePassEncoderDispatchWorkgroups(pass, (bw + 7u) / 8u, (bh + 7u) / 8u, 1u);
            wgpuComputePassEncoderEnd(pass);
            wgpuComputePassEncoderRelease(pass);
        }
        WGPUCommandBufferDescriptor cmdDesc{};
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, &cmdDesc);
        wgpuCommandEncoderRelease(enc);
        wgpuBindGroupRelease(bg);
        if (!cmd) return false;

        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        return true;
    }

    WGPUBindGroupLayout mipmapComputeBindGroupLayout_{nullptr};
    WGPUPipelineLayout mipmapComputePipelineLayout_{nullptr};
    WGPUBuffer mipmapComputeUniformBuffer_{nullptr};
    WGPUComputePipeline mipmapComputePipeline_{nullptr};
    WGPUBindGroupLayout carraraCompBgl_{nullptr};
    WGPUPipelineLayout carraraCompPl_{nullptr};
    WGPUBuffer carraraUbo_{nullptr};
    WGPUComputePipeline carraraCompPipe_{nullptr};
    WGPUComputePipeline neroCompPipe_{nullptr};
    WGPUComputePipeline verdeCompPipe_{nullptr};
#if !defined(__EMSCRIPTEN__)
    WebGpuProcTexAccelerator procTexGpuAccel_;
#endif
    WGPUTexture bgTexture_{nullptr};
    WGPUTextureView bgTextureView_{nullptr};
    WGPUTexture bgMaterialTexture_{nullptr};
    WGPUTextureView bgMaterialView_{nullptr};
    WGPUBindGroupLayout bgMatBakeBindGroupLayout_{nullptr};
    WGPUPipelineLayout bgMatBakePipelineLayout_{nullptr};
    WGPUBuffer bgMatBakeUniformBuffer_{nullptr};
    WGPUBindGroup bgMatBakeBindGroup_{nullptr};
    WGPURenderPipeline bgMatBakePipeline_{nullptr};
    WGPUBindGroupLayout bgBakeBindGroupLayout_{nullptr};
    WGPUPipelineLayout bgBakePipelineLayout_{nullptr};
    WGPUBuffer bgBakeUniformBuffer_{nullptr};
    WGPUBindGroup bgBakeBindGroup_{nullptr};
    WGPURenderPipeline bgBakePipeline_{nullptr};
    std::string cachedBgBakeWgsl_;
    WGPUTexture cardBaseAtlasTexture_{nullptr};
    WGPUTextureView cardBaseAtlasTextureView_{nullptr};
    WGPUTexture cardOverlayTexture_{nullptr};
    WGPUTextureView cardOverlayTextureView_{nullptr};
    WGPUTexture cardBgSnapTexture_{nullptr};
    WGPUTextureView cardBgSnapTextureView_{nullptr};
    WGPUBuffer cardOverlayUniformBuffer_{nullptr};
    WGPUBindGroupLayout cardOverlayBindGroupLayout_{nullptr};
    WGPUPipelineLayout cardOverlayPipelineLayout_{nullptr};
    WGPUBindGroup cardOverlayBindGroup_{nullptr};
    WGPURenderPipeline cardOverlayPipeline_{nullptr};
    uint32_t cardOverlayW_{0};
    uint32_t cardOverlayH_{0};
    WGPUTexture cardStyleScratchTexture_{nullptr};
    WGPUTextureView cardStyleScratchTextureView_{nullptr};
    std::unordered_map<std::string, WGPURenderPipeline> cardBakePipelines_;
    std::unordered_map<std::string, WGPURenderPipeline> cardStylePipelines_;
    WGPUBindGroupLayout cardStyleBindGroupLayout_{nullptr};
    WGPUPipelineLayout cardStylePipelineLayout_{nullptr};
    WGPUBuffer cardStyleUniformBuffer_{nullptr};
    WGPUBindGroup cardStyleBindGroupBase_{nullptr};
    WGPUBindGroup cardStyleBindGroupScratch_{nullptr};
    WGPUBindGroupLayout cardCondBindGroupLayout_{nullptr};
    WGPUPipelineLayout cardCondPipelineLayout_{nullptr};
    WGPUBuffer cardCondUniformBuffer_{nullptr};
    WGPUBindGroup cardCondBindGroup_{nullptr};
    WGPURenderPipeline cardCondPipeline_{nullptr};
    WGPUBindGroupLayout cardMeshBindGroupLayout_{nullptr};
    WGPUPipelineLayout cardMeshPipelineLayout_{nullptr};
    WGPUBuffer cardMeshUniformBuffer_{nullptr};
    WGPUBindGroup cardMeshBindGroup_{nullptr};
    WGPURenderPipeline cardMeshPipeline_{nullptr};
    WGPUTexture cardMsaaColorTexture_{nullptr};
    WGPUTextureView cardMsaaColorView_{nullptr};
    WGPUTexture cardMsaaResolveTexture_{nullptr};
    WGPUTextureView cardMsaaResolveView_{nullptr};
    uint32_t cardMsaaW_{0};
    uint32_t cardMsaaH_{0};
    WGPUTexture cloudTexture_{nullptr};
    WGPUTextureView cloudTextureView_{nullptr};
    WGPUSampler cloudSampler_{nullptr};
    WGPUBuffer uniformBuffer_{nullptr};
    LightSource2D globalLight_{640.0f, 200.0f, 550.0f, 1.0f};
    float lightColor_[4]{1.04f, 1.00f, 0.94f, 1.0f};
    float ambientLight_[4]{0.35f, 0.35f, 0.35f, 1.0f};
    float sceneAtmosphere_[4]{0.0f, 0.45f, 0.0f, 0.0f};
    float steadyLight_[4]{640.0f, 200.0f, 550.0f, 0.0f};
    float cameraTransform_[4]{1.0f, 0.0f, 0.0f, 0.0f};
    float cloudParams_[4]{0.0f, 0.0f, 0.0f, 0.0f};
    float goboTransform_[4]{0.0f, 0.0f, 1.0f, 0.0f};
    float tableOverlayParams_[4]{0.0f, 0.35f, 0.0f, 0.65f};
    float tableOverlayTransform_[4]{0.0f, 0.0f, 1.0f, 0.0f};
    float tableOverlayExtra_[4]{0.25f, 0.0f, 0.0f, 0.0f};
    float goboMotion_[4]{0.0f, 1.0f, 0.0f, 0.0f};
    float accentMeta_[4]{0.0f, 0.0f, 0.0f, 0.0f};
    float accentPosRadius_[kMaxAccentLights][4]{};
    float accentColorPower_[kMaxAccentLights][4]{};
    float accentSpotParams_[kMaxAccentLights][4]{};
    float shaderTime_{0.0f};
    float tableRoughness_{0.85f};
    float tableRelief_{1.6f};
    WGPUBindGroup bindGroup1x_{nullptr};
    WGPUBindGroup bindGroup4x_{nullptr};
    WGPUBindGroup bindGroup_{nullptr};
    WGPUSurfaceTexture currentSurfaceTexture_{};
    WGPUTextureView currentBackBufferView_{nullptr};
    WGPUTextureView customTargetView_{nullptr};
    bool captureEnabled_{false};
    uint32_t captureW_{0};
    uint32_t captureH_{0};
    uint32_t captureStride_{0};
    WGPUTexture captureTexture_{nullptr};
    WGPUTextureView captureView_{nullptr};
    WGPUBuffer captureReadbackBuf_{nullptr};
    struct PendingDraw {
        uint32_t firstVertex{0};
        uint32_t vertexCount{0};
        bool hasScissor{false};
        uint32_t scissorX{0};
        uint32_t scissorY{0};
        uint32_t scissorW{0};
        uint32_t scissorH{0};
    };
    std::vector<Vertex2D> frameVertices_;
    std::vector<PendingDraw> frameDraws_;
    bool isFirstBatchOfFrame_{true};
    uint32_t width_{1280};
    uint32_t height_{800};
    int antiAliasingMode_{1};
    uint32_t sampleCount_{1};
    bool hasScissor_{false};
    uint32_t scissorX_{0};
    uint32_t scissorY_{0};
    uint32_t scissorW_{0};
    uint32_t scissorH_{0};

    const uint8_t* lastBgRgba_{nullptr};
    uint32_t lastBgUploadW_{0};
    uint32_t lastBgUploadH_{0};
    std::vector<uint8_t> bgAlignedUploadBuf_;

    // Post-FX GPU state
    void computeSceneSize(uint32_t& outW, uint32_t& outH) const {
        if (maxRenderW_ > 0 && maxRenderH_ > 0) {
            const bool portrait = (height_ > width_);
            const uint32_t capW = portrait ? std::min(maxRenderW_, maxRenderH_) : std::max(maxRenderW_, maxRenderH_);
            const uint32_t capH = portrait ? std::max(maxRenderW_, maxRenderH_) : std::min(maxRenderW_, maxRenderH_);
            if (width_ > capW || height_ > capH) {
                const float s = std::min(static_cast<float>(capW) / static_cast<float>(width_),
                                         static_cast<float>(capH) / static_cast<float>(height_));
                outW = std::max(1u, static_cast<uint32_t>(std::round(static_cast<float>(width_) * s)));
                outH = std::max(1u, static_cast<uint32_t>(std::round(static_cast<float>(height_) * s)));
                return;
            }
        }
        outW = width_;
        outH = height_;
    }

    bool isScaledScene() const {
        if (width_ == 0 || height_ == 0 || maxRenderW_ == 0 || maxRenderH_ == 0) return false;
        const bool portrait = (height_ > width_);
        const uint32_t capW = portrait ? std::min(maxRenderW_, maxRenderH_) : std::max(maxRenderW_, maxRenderH_);
        const uint32_t capH = portrait ? std::max(maxRenderW_, maxRenderH_) : std::min(maxRenderW_, maxRenderH_);
        return (width_ > capW || height_ > capH);
    }

    bool isOffscreenSceneActive() const {
        return (postFxActive_ && postFxPipeline_ != nullptr) ||
               isScaledScene() || pixelArtMode_;
    }

    void updateWetMapPass(WGPUCommandEncoder encoder) {
        if (!encoder || !device_ || !queue_ || !wetMapPipeline_ || !wetMapBindGroup_ || !wetMapView_ || !wetMapUniformBuffer_) return;
        // Throttle 512x512 wet-map synthesis to ~30 Hz unless rain intensity or roughness changed
        if (std::abs(shaderTime_ - lastWetMapTime_) < (1.0f / 30.0f) &&
            std::abs(sceneAtmosphere_[2] - lastWetMapRain_) < 0.005f &&
            std::abs(tableRoughness_ - lastWetMapRoughness_) < 0.02f) {
            return;
        }
        lastWetMapTime_ = shaderTime_;
        lastWetMapRain_ = sceneAtmosphere_[2];
        lastWetMapRoughness_ = tableRoughness_;

        const float uData[4] = { shaderTime_, sceneAtmosphere_[2], tableRoughness_, 0.0f };
        wgpuQueueWriteBuffer(queue_, wetMapUniformBuffer_, 0, uData, sizeof(uData));

        WGPURenderPassColorAttachment att{};
        att.view = wetMapView_;
        att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        att.loadOp = WGPULoadOp_Clear;
        att.storeOp = WGPUStoreOp_Store;
        att.clearValue = WGPUColor{ 0.5, 0.5, 0.0, 0.0 };
        WGPURenderPassDescriptor rpDesc{};
        rpDesc.colorAttachmentCount = 1;
        rpDesc.colorAttachments = &att;
        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rpDesc);
        if (pass) {
            wgpuRenderPassEncoderSetPipeline(pass, wetMapPipeline_);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, wetMapBindGroup_, 0, nullptr);
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(pass);
            wgpuRenderPassEncoderRelease(pass);
        }
    }

    void updateGoboMaskPass(WGPUCommandEncoder encoder) {
        if (!encoder || !device_ || !goboMaskPipeline_ || !goboMaskBindGroup_ || !goboMaskView_) return;
        const int gType = static_cast<int>(std::round(sceneAtmosphere_[0]));
        const float aspect = static_cast<float>(width_) / std::max(1.0f, static_cast<float>(height_));
        const bool isStaticGobo = (gType == 1 || gType == 2 || gType == 4 || gType == 9 || gType == 12);
        const bool paramsSame = (gType == lastGoboType_) &&
            (std::abs(sceneAtmosphere_[1] - lastGoboSoft_) < 1e-4f) &&
            (std::abs(aspect - lastGoboAspect_) < 1e-4f) &&
            (std::abs(goboTransform_[0] - lastGoboTransform_[0]) < 1e-4f) &&
            (std::abs(goboTransform_[1] - lastGoboTransform_[1]) < 1e-4f) &&
            (std::abs(goboTransform_[2] - lastGoboTransform_[2]) < 1e-4f) &&
            (std::abs(goboTransform_[3] - lastGoboTransform_[3]) < 1e-4f);
        if (isStaticGobo && paramsSame) {
            return;
        }
        lastGoboType_ = gType;
        lastGoboSoft_ = sceneAtmosphere_[1];
        lastGoboAspect_ = aspect;
        for (int i = 0; i < 4; ++i) lastGoboTransform_[i] = goboTransform_[i];

        WGPURenderPassColorAttachment att{};
        att.view = goboMaskView_;
        att.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        att.loadOp = WGPULoadOp_Clear;
        att.storeOp = WGPUStoreOp_Store;
        att.clearValue = WGPUColor{ 1.0 / 1.5, 0.0, 0.0, 1.0 };
        WGPURenderPassDescriptor rpDesc{};
        rpDesc.colorAttachmentCount = 1;
        rpDesc.colorAttachments = &att;
        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &rpDesc);
        if (pass) {
            wgpuRenderPassEncoderSetPipeline(pass, goboMaskPipeline_);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, goboMaskBindGroup_, 0, nullptr);
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(pass);
            wgpuRenderPassEncoderRelease(pass);
        }
    }

    void releasePostFxSceneTexture() {
        if (postFxBindGroup_) {
            wgpuBindGroupRelease(postFxBindGroup_);
            postFxBindGroup_ = nullptr;
        }
        if (postFxMsaaTextureView_) {
            wgpuTextureViewRelease(postFxMsaaTextureView_);
            postFxMsaaTextureView_ = nullptr;
        }
        if (postFxMsaaTexture_) {
            if (!frameEncoder_) {
                wgpuTextureDestroy(postFxMsaaTexture_);
            }
            wgpuTextureRelease(postFxMsaaTexture_);
            postFxMsaaTexture_ = nullptr;
        }
        if (postFxSceneView_) {
            wgpuTextureViewRelease(postFxSceneView_);
            postFxSceneView_ = nullptr;
        }
        if (postFxSceneTexture_) {
            if (!frameEncoder_) {
                wgpuTextureDestroy(postFxSceneTexture_);
            }
            wgpuTextureRelease(postFxSceneTexture_);
            postFxSceneTexture_ = nullptr;
        }
        postFxSceneW_ = 0;
        postFxSceneH_ = 0;
    }

    void ensurePostFxSceneTexture() {
        if (!device_ || width_ == 0 || height_ == 0) return;
        uint32_t targetW = width_;
        uint32_t targetH = height_;
        computeSceneSize(targetW, targetH);
        const bool needScaledMsaa = (!pixelArtMode_) && (sampleCount_ > 1) && (targetW != width_ || targetH != height_);
        if (postFxSceneTexture_ && postFxSceneW_ == targetW && postFxSceneH_ == targetH &&
            (!needScaledMsaa || postFxMsaaTextureView_ != nullptr)) {
            return;
        }
        releasePostFxSceneTexture();

        WGPUTextureDescriptor desc{};
        desc.dimension = WGPUTextureDimension_2D;
        desc.size = WGPUExtent3D{ targetW, targetH, 1 };
        desc.format = surfaceFormat_;
        desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
        desc.mipLevelCount = 1;
        desc.sampleCount = 1;
        postFxSceneTexture_ = wgpuDeviceCreateTexture(device_, &desc);
        if (postFxSceneTexture_) {
            WGPUTextureViewDescriptor vdesc{};
            vdesc.format = surfaceFormat_;
            vdesc.dimension = WGPUTextureViewDimension_2D;
            vdesc.baseMipLevel = 0;
            vdesc.mipLevelCount = 1;
            vdesc.baseArrayLayer = 0;
            vdesc.arrayLayerCount = 1;
            vdesc.aspect = WGPUTextureAspect_All;
            postFxSceneView_ = wgpuTextureCreateView(postFxSceneTexture_, &vdesc);
            postFxSceneW_ = targetW;
            postFxSceneH_ = targetH;
        }

        if (needScaledMsaa && postFxSceneTexture_) {
            WGPUTextureDescriptor msaaDesc{};
            msaaDesc.dimension = WGPUTextureDimension_2D;
            msaaDesc.size = WGPUExtent3D{ targetW, targetH, 1 };
            msaaDesc.format = surfaceFormat_;
            msaaDesc.usage = WGPUTextureUsage_RenderAttachment;
            msaaDesc.mipLevelCount = 1;
            msaaDesc.sampleCount = sampleCount_;
            postFxMsaaTexture_ = wgpuDeviceCreateTexture(device_, &msaaDesc);
            if (postFxMsaaTexture_) {
                WGPUTextureViewDescriptor msaaViewDesc{};
                msaaViewDesc.format = surfaceFormat_;
                msaaViewDesc.dimension = WGPUTextureViewDimension_2D;
                msaaViewDesc.baseMipLevel = 0;
                msaaViewDesc.mipLevelCount = 1;
                msaaViewDesc.baseArrayLayer = 0;
                msaaViewDesc.arrayLayerCount = 1;
                msaaViewDesc.aspect = WGPUTextureAspect_All;
                postFxMsaaTextureView_ = wgpuTextureCreateView(postFxMsaaTexture_, &msaaViewDesc);
            }
        }
    }

    void ensurePostFxResources() {
        if (!device_) return;
        if (!postFxUniformBuffer_) {
            WGPUBufferDescriptor ubDesc{};
            ubDesc.size = 64;
            ubDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
            postFxUniformBuffer_ = wgpuDeviceCreateBuffer(device_, &ubDesc);
        }
        if (!postFxSampler_) {
            WGPUSamplerDescriptor sDesc{};
            sDesc.addressModeU = WGPUAddressMode_ClampToEdge;
            sDesc.addressModeV = WGPUAddressMode_ClampToEdge;
            sDesc.addressModeW = WGPUAddressMode_ClampToEdge;
            sDesc.magFilter = WGPUFilterMode_Linear;
            sDesc.minFilter = WGPUFilterMode_Linear;
            sDesc.mipmapFilter = WGPUMipmapFilterMode_Nearest;
            sDesc.maxAnisotropy = 1;
            postFxSampler_ = wgpuDeviceCreateSampler(device_, &sDesc);
        }
        if (!postFxNearestSampler_) {
            WGPUSamplerDescriptor sDesc{};
            sDesc.addressModeU = WGPUAddressMode_ClampToEdge;
            sDesc.addressModeV = WGPUAddressMode_ClampToEdge;
            sDesc.addressModeW = WGPUAddressMode_ClampToEdge;
            sDesc.magFilter = WGPUFilterMode_Nearest;
            sDesc.minFilter = WGPUFilterMode_Nearest;
            sDesc.mipmapFilter = WGPUMipmapFilterMode_Nearest;
            sDesc.maxAnisotropy = 1;
            postFxNearestSampler_ = wgpuDeviceCreateSampler(device_, &sDesc);
        }
        if (!postFxBindGroupLayout_) {
            WGPUBindGroupLayoutEntry entries[3]{};
            entries[0].binding = 0;
            entries[0].visibility = WGPUShaderStage_Fragment;
            entries[0].buffer.type = WGPUBufferBindingType_Uniform;
            entries[0].buffer.minBindingSize = 48;

            entries[1].binding = 1;
            entries[1].visibility = WGPUShaderStage_Fragment;
            entries[1].texture.sampleType = WGPUTextureSampleType_Float;
            entries[1].texture.viewDimension = WGPUTextureViewDimension_2D;

            entries[2].binding = 2;
            entries[2].visibility = WGPUShaderStage_Fragment;
            entries[2].sampler.type = WGPUSamplerBindingType_Filtering;

            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 3;
            bglDesc.entries = entries;
            postFxBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);

            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &postFxBindGroupLayout_;
            postFxPipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
        }
        if ((!passthroughPostFxPipeline_ || !passthroughPostFxPipeline4x_) && postFxPipelineLayout_) {
            static const char* kPassthroughWgsl = R"(
@group(0) @binding(1) var sceneTex: texture_2d<f32>;
@group(0) @binding(2) var sceneSampler: sampler;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}
@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    return textureSample(sceneTex, sceneSampler, in.uv);
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kPassthroughWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            if (WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc)) {
                WGPUColorTargetState colorTarget{};
                colorTarget.format = surfaceFormat_;
                colorTarget.blend = nullptr;
                colorTarget.writeMask = WGPUColorWriteMask_All;
                WGPUFragmentState fragState{};
                fragState.module = sm;
                fragState.entryPoint = makeWgpuStringView("fs_main");
                fragState.targetCount = 1;
                fragState.targets = &colorTarget;
                WGPURenderPipelineDescriptor pipeDesc{};
                pipeDesc.layout = postFxPipelineLayout_;
                pipeDesc.vertex.module = sm;
                pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
                pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
                pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
                pipeDesc.primitive.cullMode = WGPUCullMode_None;
                pipeDesc.multisample.count = 1;
                pipeDesc.multisample.mask = 0xFFFFFFFF;
                pipeDesc.fragment = &fragState;
                if (!passthroughPostFxPipeline_) {
                    passthroughPostFxPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
                }
                wgpuShaderModuleRelease(sm);
            }
        }
        if ((!sharpBilinearPostFxPipeline_ || !sharpBilinearPostFxPipeline4x_) && postFxPipelineLayout_) {
            static const char* kSharpBilinearWgsl = R"(
struct PostFxUniforms {
    u0: f32, u1: f32, u2: f32, u3: f32,
    intensity: f32, param1: f32, param2: f32, time: f32,
    width: f32, height: f32, texelX: f32, texelY: f32,
};
@group(0) @binding(0) var<uniform> fx: PostFxUniforms;
@group(0) @binding(1) var sceneTex: texture_2d<f32>;
@group(0) @binding(2) var sceneSampler: sampler;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}
@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let texSize = max(vec2<f32>(fx.width, fx.height), vec2<f32>(1.0, 1.0));
    let pixel = in.uv * texSize;
    let seam = floor(pixel + vec2<f32>(0.5));
    let dudv = max(fwidth(pixel), vec2<f32>(0.0001));
    let snapped = seam + clamp((pixel - seam) / dudv, vec2<f32>(-0.5), vec2<f32>(0.5));
    return textureSample(sceneTex, sceneSampler, snapped / texSize);
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kSharpBilinearWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            if (WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc)) {
                WGPUColorTargetState colorTarget{};
                colorTarget.format = surfaceFormat_;
                colorTarget.blend = nullptr;
                colorTarget.writeMask = WGPUColorWriteMask_All;
                WGPUFragmentState fragState{};
                fragState.module = sm;
                fragState.entryPoint = makeWgpuStringView("fs_main");
                fragState.targetCount = 1;
                fragState.targets = &colorTarget;
                WGPURenderPipelineDescriptor pipeDesc{};
                pipeDesc.layout = postFxPipelineLayout_;
                pipeDesc.vertex.module = sm;
                pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
                pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
                pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
                pipeDesc.primitive.cullMode = WGPUCullMode_None;
                pipeDesc.multisample.count = 1;
                pipeDesc.multisample.mask = 0xFFFFFFFF;
                pipeDesc.fragment = &fragState;
                if (!sharpBilinearPostFxPipeline_) {
                    sharpBilinearPostFxPipeline_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
                }
                wgpuShaderModuleRelease(sm);
            }
        }
        const bool usingSharpBilinear = (pixelArtMode_ && !(postFxActive_ && postFxPipeline_) && sharpBilinearPostFxPipeline_ != nullptr);
        const bool wantNearest = usingSharpBilinear
            ? false
            : (pixelArtMode_ || (postFxSceneW_ > 0 && postFxSceneH_ > 0 &&
                                 (postFxSceneW_ != width_ || postFxSceneH_ != height_)));
        if (postFxBindGroup_ && postFxBindGroupNearest_ != wantNearest) {
            wgpuBindGroupRelease(postFxBindGroup_);
            postFxBindGroup_ = nullptr;
        }
        WGPUSampler activeSampler = wantNearest ? postFxNearestSampler_ : postFxSampler_;
        if (!postFxBindGroup_ && postFxBindGroupLayout_ && postFxUniformBuffer_ && postFxSceneView_ && activeSampler) {
            WGPUBindGroupEntry bgEntries[3]{};
            bgEntries[0].binding = 0;
            bgEntries[0].buffer = postFxUniformBuffer_;
            bgEntries[0].offset = 0;
            bgEntries[0].size = 48;

            bgEntries[1].binding = 1;
            bgEntries[1].textureView = postFxSceneView_;

            bgEntries[2].binding = 2;
            bgEntries[2].sampler = activeSampler;

            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = postFxBindGroupLayout_;
            bgDesc.entryCount = 3;
            bgDesc.entries = bgEntries;
            postFxBindGroup_ = wgpuDeviceCreateBindGroup(device_, &bgDesc);
            postFxBindGroupNearest_ = wantNearest;
        }
    }

    WGPUTexture postFxSceneTexture_{nullptr};
    WGPUTextureView postFxSceneView_{nullptr};
    WGPUTexture postFxMsaaTexture_{nullptr};
    WGPUTextureView postFxMsaaTextureView_{nullptr};
    uint32_t postFxSceneW_{0};
    uint32_t postFxSceneH_{0};
    uint32_t maxRenderW_{0};
    uint32_t maxRenderH_{0};
    bool pixelArtMode_{false};
    bool lowCapabilityHardware_{false};
    bool uniformsDirty_{true};
    WGPUBuffer postFxUniformBuffer_{nullptr};
    WGPUSampler postFxSampler_{nullptr};
    WGPUSampler postFxNearestSampler_{nullptr};
    WGPUBindGroupLayout postFxBindGroupLayout_{nullptr};
    WGPUPipelineLayout postFxPipelineLayout_{nullptr};
    WGPUBindGroup postFxBindGroup_{nullptr};
    bool postFxBindGroupNearest_{false};
    WGPURenderPipeline postFxPipeline_{nullptr};
    WGPURenderPipeline postFxPipeline4x_{nullptr};
    WGPURenderPipeline passthroughPostFxPipeline_{nullptr};
    WGPURenderPipeline passthroughPostFxPipeline4x_{nullptr};
    WGPURenderPipeline sharpBilinearPostFxPipeline_{nullptr};
    WGPURenderPipeline sharpBilinearPostFxPipeline4x_{nullptr};

    // 512x512 seamless tileable wet-map resources for tabletop rain
    WGPUTexture wetMapTexture_{nullptr};
    WGPUTextureView wetMapView_{nullptr};
    WGPUBuffer wetMapUniformBuffer_{nullptr};
    WGPURenderPipeline wetMapPipeline_{nullptr};
    WGPUBindGroup wetMapBindGroup_{nullptr};
    bool wetMapUpdatedThisFrame_{false};
    float lastWetMapTime_{-10.0f};
    float lastWetMapRain_{-1.0f};
    float lastWetMapRoughness_{-1.0f};

    // 1024x576 offscreen R8Unorm Gobo Mask pre-pass resources (evaluated once per frame, sampled by tabletop/shadows/cards/rain)
    WGPUTexture goboMaskTexture_{nullptr};
    WGPUTextureView goboMaskView_{nullptr};
    WGPURenderPipeline goboMaskPipeline_{nullptr};
    WGPUBindGroup goboMaskBindGroup_{nullptr};
    bool goboMaskUpdatedThisFrame_{false};
    int lastGoboType_{-1};
    float lastGoboSoft_{-1.0f};
    float lastGoboAspect_{-1.0f};
    float lastGoboTransform_[4]{0.0f, 0.0f, 1.0f, 0.0f};
    std::string cachedPostFxWgsl_;
    const char* cachedPostFxPtr_{nullptr};
    size_t cachedPostFxLen_{0};
    bool postFxActive_{false};
    bool postFxAppliedThisFrame_{false};
    bool postFxRenderedToMsaa_{false};
    float postFxIntensity_{1.0f};
    float postFxU_[4]{0.0f, 0.0f, 0.0f, 0.0f};
    void beginShadowLayer() override {
        if (!device_) return;
        if (!frameDraws_.empty()) {
            flushPendingDraws();
        }
        inShadowLayer_ = true;
        shadowLayerFirstBatch_ = true;
        shadowLayerHasDraws_ = false;
    }

    void endShadowLayer() override {
        if (!inShadowLayer_) return;
        if (!frameDraws_.empty()) {
            flushPendingDraws();
        }
        inShadowLayer_ = false;
        const bool renderToPostFxScene = (isOffscreenSceneActive() &&
                                          !postFxAppliedThisFrame_ && !customTargetView_);
        ShadowTarget& shadowSlot = renderToPostFxScene ? shadowTargetScene_ : shadowTargetNative_;
        if (!shadowLayerHasDraws_ || !shadowSlot.view || !device_) {
            return;
        }
        ensureShadowCompositeResources(shadowSlot);
        if (!shadowSlot.bindGroup) return;

        WGPUTextureView targetView = renderToPostFxScene ? postFxSceneView_ : currentBackBufferView_;
        if (!targetView) return;

        const bool scaledScenePass = (renderToPostFxScene && postFxSceneW_ > 0 && postFxSceneH_ > 0 &&
                                      (postFxSceneW_ != width_ || postFxSceneH_ != height_));
        WGPUTextureView activeMsaaView = scaledScenePass ? postFxMsaaTextureView_ : msaaTextureView_;
        const bool postFxAllowsMsaa = (!postFxAppliedThisFrame_ || postFxRenderedToMsaa_);
        const bool useMsaa = (postFxAllowsMsaa && !(renderToPostFxScene && pixelArtMode_) && sampleCount_ > 1 && activeMsaaView != nullptr);
        WGPURenderPipeline compPipe = useMsaa ? shadowCompositePipeline4x_ : shadowCompositePipeline1x_;
        if (!compPipe) return;

        WGPUCommandEncoder encoder = ensureFrameEncoder();
        if (!encoder) return;

        WGPURenderPassColorAttachment colorAttachment{};
        if (useMsaa) {
            colorAttachment.view = activeMsaaView;
            // Defer MSAA resolve until applyPostFxPassInternal() / endPass()
            colorAttachment.resolveTarget = nullptr;
            if (renderToPostFxScene) {
                msaaNeedsPostFxResolve_ = true;
            } else {
                msaaNeedsSurfaceResolve_ = true;
            }
        } else {
            colorAttachment.view = targetView;
            colorAttachment.resolveTarget = nullptr;
        }
        colorAttachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
        colorAttachment.loadOp = WGPULoadOp_Load;
        colorAttachment.storeOp = WGPUStoreOp_Store;

        WGPURenderPassDescriptor passDesc{};
        passDesc.colorAttachmentCount = 1;
        passDesc.colorAttachments = &colorAttachment;

        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &passDesc);
        wgpuRenderPassEncoderSetPipeline(pass, compPipe);
        wgpuRenderPassEncoderSetBindGroup(pass, 0, shadowSlot.bindGroup, 0, nullptr);
        wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);
    }

    struct ShadowTarget {
        WGPUTexture texture{nullptr};
        WGPUTextureView view{nullptr};
        WGPUBindGroup bindGroup{nullptr};
        uint32_t w{0};
        uint32_t h{0};
    };

    void releaseShadowTarget(ShadowTarget& slot) {
        if (slot.bindGroup) {
            wgpuBindGroupRelease(slot.bindGroup);
            slot.bindGroup = nullptr;
        }
        if (slot.view) {
            wgpuTextureViewRelease(slot.view);
            slot.view = nullptr;
        }
        if (slot.texture) {
            if (!frameEncoder_) {
                wgpuTextureDestroy(slot.texture);
            }
            wgpuTextureRelease(slot.texture);
            slot.texture = nullptr;
        }
        slot.w = 0;
        slot.h = 0;
    }

    void releaseShadowTexture() {
        releaseShadowTarget(shadowTargetScene_);
        releaseShadowTarget(shadowTargetNative_);
    }

    void ensureShadowTexture(ShadowTarget& slot, uint32_t targetW, uint32_t targetH) {
        if (!device_ || targetW == 0 || targetH == 0) return;
        if (slot.texture && slot.w == targetW && slot.h == targetH) {
            return;
        }
        releaseShadowTarget(slot);

        WGPUTextureDescriptor desc{};
        desc.dimension = WGPUTextureDimension_2D;
        desc.size = WGPUExtent3D{ targetW, targetH, 1 };
        desc.format = WGPUTextureFormat_R8Unorm;
        desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
        desc.mipLevelCount = 1;
        desc.sampleCount = 1;
        slot.texture = wgpuDeviceCreateTexture(device_, &desc);
        if (slot.texture) {
            WGPUTextureViewDescriptor vdesc{};
            vdesc.format = WGPUTextureFormat_R8Unorm;
            vdesc.dimension = WGPUTextureViewDimension_2D;
            vdesc.baseMipLevel = 0;
            vdesc.mipLevelCount = 1;
            vdesc.baseArrayLayer = 0;
            vdesc.arrayLayerCount = 1;
            vdesc.aspect = WGPUTextureAspect_All;
            slot.view = wgpuTextureCreateView(slot.texture, &vdesc);
            slot.w = targetW;
            slot.h = targetH;
        }
    }

    void ensureShadowCompositeResources(ShadowTarget& slot) {
        if (!device_) return;
        if (!shadowCompositeSampler_) {
            WGPUSamplerDescriptor sDesc{};
            sDesc.addressModeU = WGPUAddressMode_ClampToEdge;
            sDesc.addressModeV = WGPUAddressMode_ClampToEdge;
            sDesc.addressModeW = WGPUAddressMode_ClampToEdge;
            sDesc.magFilter = WGPUFilterMode_Linear;
            sDesc.minFilter = WGPUFilterMode_Linear;
            sDesc.mipmapFilter = WGPUMipmapFilterMode_Nearest;
            sDesc.maxAnisotropy = 1;
            shadowCompositeSampler_ = wgpuDeviceCreateSampler(device_, &sDesc);
        }
        if (!shadowCompositeBindGroupLayout_) {
            WGPUBindGroupLayoutEntry entries[3]{};
            entries[0].binding = 0;
            entries[0].visibility = WGPUShaderStage_Fragment;
            entries[0].texture.sampleType = WGPUTextureSampleType_Float;
            entries[0].texture.viewDimension = WGPUTextureViewDimension_2D;

            entries[1].binding = 1;
            entries[1].visibility = WGPUShaderStage_Fragment;
            entries[1].sampler.type = WGPUSamplerBindingType_Filtering;

            entries[2].binding = 2;
            entries[2].visibility = WGPUShaderStage_Fragment;
            entries[2].buffer.type = WGPUBufferBindingType_Uniform;
            entries[2].buffer.minBindingSize = sizeof(GpuUniforms);

            WGPUBindGroupLayoutDescriptor bglDesc{};
            bglDesc.entryCount = 3;
            bglDesc.entries = entries;
            shadowCompositeBindGroupLayout_ = wgpuDeviceCreateBindGroupLayout(device_, &bglDesc);
        }
        if (!shadowCompositePipelineLayout_ && shadowCompositeBindGroupLayout_) {
            WGPUPipelineLayoutDescriptor plDesc{};
            plDesc.bindGroupLayoutCount = 1;
            plDesc.bindGroupLayouts = &shadowCompositeBindGroupLayout_;
            shadowCompositePipelineLayout_ = wgpuDeviceCreatePipelineLayout(device_, &plDesc);
        }
        if ((!shadowCompositePipeline1x_ || !shadowCompositePipeline4x_) && shadowCompositePipelineLayout_) {
            static const char* kShadowCompWgsl = R"(
struct ShadowCompUniforms {
    viewport: vec2<f32>,
    gamma: f32,
    time: f32,
    lightPos: vec3<f32>,
    lightIntensity: f32,
    lightColor: vec4<f32>,
    ambientLight: vec4<f32>,
};
@group(0) @binding(0) var shadowTex: texture_2d<f32>;
@group(0) @binding(1) var shadowSampler: sampler;
@group(0) @binding(2) var<uniform> uniforms: ShadowCompUniforms;
struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32>, };
@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {
    var out: VsOut;
    let x = f32((vid << 1u) & 2u) * 2.0 - 1.0;
    let y = f32(vid & 2u) * 2.0 - 1.0;
    out.pos = vec4<f32>(x, -y, 0.0, 1.0);
    out.uv = vec2<f32>(x * 0.5 + 0.5, y * 0.5 + 0.5);
    return out;
}
@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let a = textureSample(shadowTex, shadowSampler, in.uv).r;
    if (a <= 0.001) { discard; }
    var shadowRgb = clamp(uniforms.ambientLight.rgb * 0.18, vec3<f32>(0.0), vec3<f32>(0.16));
    if (uniforms.gamma > 1.05) {
        shadowRgb = pow(shadowRgb, vec3<f32>(uniforms.gamma));
    }
    return vec4<f32>(shadowRgb, a);
}
)";
            WGPUShaderSourceWGSL wgslDesc{};
            wgslDesc.chain.sType = WGPUSType_ShaderSourceWGSL;
            wgslDesc.code = makeWgpuStringView(kShadowCompWgsl);
            WGPUShaderModuleDescriptor smDesc{};
            smDesc.nextInChain = reinterpret_cast<WGPUChainedStruct*>(&wgslDesc);
            if (WGPUShaderModule sm = wgpuDeviceCreateShaderModule(device_, &smDesc)) {
                WGPUBlendState compBlend{};
                compBlend.color.operation = WGPUBlendOperation_Add;
                compBlend.color.srcFactor = WGPUBlendFactor_SrcAlpha;
                compBlend.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
                compBlend.alpha.operation = WGPUBlendOperation_Add;
                compBlend.alpha.srcFactor = WGPUBlendFactor_One;
                compBlend.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;

                WGPUColorTargetState colorTarget{};
                colorTarget.format = surfaceFormat_;
                colorTarget.blend = &compBlend;
                colorTarget.writeMask = WGPUColorWriteMask_All;

                WGPUFragmentState fragState{};
                fragState.module = sm;
                fragState.entryPoint = makeWgpuStringView("fs_main");
                fragState.targetCount = 1;
                fragState.targets = &colorTarget;

                WGPURenderPipelineDescriptor pipeDesc{};
                pipeDesc.layout = shadowCompositePipelineLayout_;
                pipeDesc.vertex.module = sm;
                pipeDesc.vertex.entryPoint = makeWgpuStringView("vs_main");
                pipeDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
                pipeDesc.primitive.frontFace = WGPUFrontFace_CCW;
                pipeDesc.primitive.cullMode = WGPUCullMode_None;
                pipeDesc.multisample.mask = 0xFFFFFFFF;
                pipeDesc.fragment = &fragState;

                if (!shadowCompositePipeline1x_) {
                    pipeDesc.multisample.count = 1;
                    shadowCompositePipeline1x_ = wgpuDeviceCreateRenderPipeline(device_, &pipeDesc);
                }
                wgpuShaderModuleRelease(sm);
            }
        }
        if (!slot.bindGroup && shadowCompositeBindGroupLayout_ && slot.view && shadowCompositeSampler_ && uniformBuffer_) {
            WGPUBindGroupEntry bgEntries[3]{};
            bgEntries[0].binding = 0;
            bgEntries[0].textureView = slot.view;
            bgEntries[1].binding = 1;
            bgEntries[1].sampler = shadowCompositeSampler_;
            bgEntries[2].binding = 2;
            bgEntries[2].buffer = uniformBuffer_;
            bgEntries[2].offset = 0;
            bgEntries[2].size = sizeof(GpuUniforms);

            WGPUBindGroupDescriptor bgDesc{};
            bgDesc.layout = shadowCompositeBindGroupLayout_;
            bgDesc.entryCount = 3;
            bgDesc.entries = bgEntries;
            slot.bindGroup = wgpuDeviceCreateBindGroup(device_, &bgDesc);
        }
    }

    WGPURenderPipeline shadowPipeline1x_{nullptr};
    WGPUBindGroup shadowBindGroup1x_{nullptr};
    WGPUCommandEncoder frameEncoder_{nullptr};
    uint64_t vertexBufferUsed_{0};
    bool msaaNeedsSurfaceResolve_{false};
    bool msaaNeedsPostFxResolve_{false};
    ShadowTarget shadowTargetScene_{};
    ShadowTarget shadowTargetNative_{};
    bool inShadowLayer_{false};
    bool shadowLayerFirstBatch_{false};
    bool shadowLayerHasDraws_{false};
    WGPUSampler shadowCompositeSampler_{nullptr};
    WGPUBindGroupLayout shadowCompositeBindGroupLayout_{nullptr};
    WGPUPipelineLayout shadowCompositePipelineLayout_{nullptr};
    WGPURenderPipeline shadowCompositePipeline1x_{nullptr};
    WGPURenderPipeline shadowCompositePipeline4x_{nullptr};

    float postFxParam1_{0.0f};
    float postFxParam2_{0.0f};
};
#endif

// ============================================================================
// BatchRenderer2D Frontend
// ============================================================================
BatchRenderer2D::BatchRenderer2D() {
    vertices_.reserve(32768);
    std::lock_guard<std::mutex> lock(s_activeRendererMutex);
    if (!s_activeRenderer) {
        s_activeRenderer = this;
    }
}

BatchRenderer2D::~BatchRenderer2D() {
    {
        std::lock_guard<std::mutex> lock(s_activeRendererMutex);
        if (s_activeRenderer == this) {
            s_activeRenderer = nullptr;
        }
    }
    shutdown();
}

bool BatchRenderer2D::initialize(void* windowHandle, uint32_t width, uint32_t height, RenderBackendType backend) {
    physicalWidth_ = width;
    physicalHeight_ = height;
    currentWidth_ = static_cast<float>(width);
    currentHeight_ = static_cast<float>(height);

#if defined(__EMSCRIPTEN__) && defined(EATS_ENABLE_WEBGL2) && !defined(EATS_ENABLE_WEBGPU)
    if (backend == RenderBackendType::WebGL2 && windowHandle != nullptr) {
        backend_ = createWebGL2BatchBackend();
        bool ok = backend_ && backend_->initialize(windowHandle, width, height);
        if (ok) {
            backend_->setAntiAliasingMode(antiAliasingMode_);
        }
        return ok;
    }
    return false;
#elif defined(__EMSCRIPTEN__) && defined(EATS_ENABLE_WEBGPU)
    if (backend == RenderBackendType::WebGPU && windowHandle != nullptr) {
        backend_ = std::make_unique<WebGpuBatchBackend>();
        bool ok = backend_->initialize(windowHandle, width, height);
        if (ok) {
            backend_->setAntiAliasingMode(antiAliasingMode_);
        }
        return ok;
    }
    return false;
#else
    if (backend == RenderBackendType::WebGL2) {
#if defined(EATS_ENABLE_WEBGL2)
        backend_ = createWebGL2BatchBackend();
        if (backend_ && backend_->initialize(windowHandle, width, height)) {
            backend_->setAntiAliasingMode(antiAliasingMode_);
            return true;
        }
#endif
    }

    if (backend == RenderBackendType::WebGPU) {
#if defined(EATS_ENABLE_WEBGPU)
        backend_ = std::make_unique<WebGpuBatchBackend>();
        if (backend_->initialize(windowHandle, width, height)) {
            backend_->setAntiAliasingMode(antiAliasingMode_);
            return true;
        }
#endif
    }

    backend_ = std::make_unique<FilamentBatchBackend>();
    bool ok = backend_->initialize(windowHandle, width, height);
    if (ok) {
        backend_->setAntiAliasingMode(antiAliasingMode_);
    }
    return ok;
#endif
}

void BatchRenderer2D::shutdown() {
    invalidateChromeCache();
    chromeCachePixels_.clear();
    textures_.clear();
    if (backend_) {
        backend_->shutdown();
        backend_.reset();
    }
    vertices_.clear();
}

void BatchRenderer2D::resize(uint32_t width, uint32_t height) {
    physicalWidth_ = width;
    physicalHeight_ = height;
    currentWidth_ = static_cast<float>(width);
    currentHeight_ = static_cast<float>(height);
    invalidateChromeCache();
    chromeCacheWidth_ = width;
    chromeCacheHeight_ = height;
    if (backend_) {
        backend_->resize(width, height);
    }
}

RenderBackendType BatchRenderer2D::getBackendType() const noexcept {
    return backend_ ? backend_->getBackendType() : RenderBackendType::Filament;
}

void BatchRenderer2D::beginFrame(float width, float height) {
    currentWidth_ = width;
    currentHeight_ = height;
    vertices_.clear();
    inFrame_ = true;
    blendMode_ = BlendMode::Normal;
    sceneLightingActive_ = false;
    sceneLitStartIdx_ = 0;
    scissorStack_.clear();
    resetRotation();

    if (backend_) {
        backend_->clearScissorRect();
        float passW = (physicalWidth_ > 0) ? static_cast<float>(physicalWidth_) : std::round(width * renderScaleX_);
        float passH = (physicalHeight_ > 0) ? static_cast<float>(physicalHeight_) : std::round(height * renderScaleY_);
        backend_->beginPass(passW, passH);
    }
}

void BatchRenderer2D::setSceneLightingActive(bool active) noexcept {
    if (sceneLightingActive_ == active) return;
    if (sceneLightingActive_) {
        for (size_t i = sceneLitStartIdx_; i < vertices_.size(); ++i) {
            vertices_[i].mode |= 16u;
        }
    }
    sceneLightingActive_ = active;
    sceneLitStartIdx_ = vertices_.size();
}

void BatchRenderer2D::setRotation(float angleDegrees, float originX, float originY) {
    if (std::abs(angleDegrees) < 0.001f) {
        resetRotation();
        return;
    }
    float rad = angleDegrees * 0.017453292519943295f; // deg to rad
    transformCos_ = std::cos(rad);
    transformSin_ = std::sin(rad);
    transformOriginX_ = originX;
    transformOriginY_ = originY;
    transformActive_ = true;
}

void BatchRenderer2D::resetRotation() noexcept {
    transformActive_ = false;
    transformCos_ = 1.0f;
    transformSin_ = 0.0f;
    transformOriginX_ = 0.0f;
    transformOriginY_ = 0.0f;
}

void BatchRenderer2D::endFrame() {
    if (!inFrame_) return;
    setSceneLightingActive(false);
    inFrame_ = false;
    resetRotation();

    if (backend_) {
        if (!vertices_.empty()) {
            if (std::abs(renderScaleX_ - 1.0f) > 0.001f || std::abs(renderScaleY_ - 1.0f) > 0.001f) {
                for (auto& v : vertices_) {
                    v.x *= renderScaleX_;
                    v.y *= renderScaleY_;
                    if ((v.mode & 15u) == 2u) {
                        v.u *= renderScaleX_;
                        v.v *= renderScaleX_;
                        v.pad[0] *= renderScaleX_;
                        v.pad[1] *= renderScaleY_;
                        if (std::abs(v.localUV[0]) < 9000.0f) {
                            v.localUV[0] *= renderScaleX_;
                            v.localUV[1] *= renderScaleY_;
                        }
                    }
                }
            }
            backend_->renderBatch(vertices_);
            vertices_.clear();
            sceneLitStartIdx_ = 0;
        }
        backend_->clearScissorRect();
        scissorStack_.clear();
        backend_->endPass();
    }
}

void BatchRenderer2D::setBlendMode(BlendMode mode) {
    if (blendMode_ == mode) return;
    if (getBackendType() != RenderBackendType::WebGPU) {
        flush();
    }
    blendMode_ = mode;
    if (backend_) {
        backend_->setBlendMode(mode);
    }
}

void BatchRenderer2D::beginShadowLayer() {
    flush();
    if (backend_) {
        backend_->beginShadowLayer();
    }
}

void BatchRenderer2D::endShadowLayer() {
    flush();
    if (backend_) {
        backend_->endShadowLayer();
    }
}

void BatchRenderer2D::setGlobalLight(const LightSource2D& light,
                                    float colR, float colG, float colB,
                                    float ambR, float ambG, float ambB,
                                    float sceneDarkness, float lightStrength) {
    hasGlobalLight_ = true;
    globalLight_ = light;
    globalLightColR_ = colR;
    globalLightColG_ = colG;
    globalLightColB_ = colB;
    globalLightStrength_ = lightStrength;
    if (backend_) {
        backend_->setGlobalLight(light, colR, colG, colB, ambR, ambG, ambB, sceneDarkness, lightStrength);
    }
}

void BatchRenderer2D::setAccentLights(const AccentLight2D* lights, uint32_t count) {
    if (backend_) {
        backend_->setAccentLights(lights, count);
    }
}

void BatchRenderer2D::setSceneAtmosphere(uint8_t goboType, float goboSoftness,
                                         float dustMotesIntensity,
                                         float steadyX, float steadyY,
                                         float steadyZ, uint8_t lightAngle,
                                         float cloudOpacity,
                                         float rainIntensity,
                                         float cardWidthPx,
                                         float snowIntensity,
                                         float goboOffsetX,
                                         float goboOffsetY,
                                         float goboScale,
                                         float goboRotationDeg) {
    dustMotesIntensity_ = dustMotesIntensity;
    rainIntensity_ = std::clamp(rainIntensity, 0.0f, 1.0f);
    snowIntensity_ = std::clamp(snowIntensity, 0.0f, 1.0f);
    steadyLightX_ = steadyX;
    steadyLightY_ = steadyY;
    if (backend_) {
        backend_->setSceneAtmosphere(goboType, goboSoftness, dustMotesIntensity,
                                     steadyX, steadyY, steadyZ, lightAngle, cloudOpacity, rainIntensity_, cardWidthPx * renderScaleX_, snowIntensity_,
                                     goboOffsetX, goboOffsetY, goboScale, goboRotationDeg);
    }
}

void BatchRenderer2D::setTableOverlay(uint8_t pattern, float opacity, uint8_t finish,
                                      float offsetX, float offsetY, float scale, float rotationDeg,
                                      float surfaceBlend, float blur) {
    if (backend_) {
        backend_->setTableOverlay(pattern, opacity, finish, offsetX, offsetY, scale, rotationDeg, surfaceBlend, blur);
    }
}

void BatchRenderer2D::addDustWake(float x, float y, float vx, float vy, float radius, float puff) noexcept {
    if (dustMotesIntensity_ <= 0.005f && snowIntensity_ <= 0.005f) return;
    const float speedSq = vx * vx + vy * vy;
    if (speedSq < 400.0f && puff < 0.05f) return;
    if (dustWakeCount_ >= kMaxDustWakes) {
        // Keep the strongest wakes if more than kMaxDustWakes cards move simultaneously (e.g. deal storm)
        int weakestIdx = 0;
        float weakestScore = dustWakes_[0].vx * dustWakes_[0].vx + dustWakes_[0].vy * dustWakes_[0].vy + dustWakes_[0].puff * 40000.0f;
        for (int i = 1; i < kMaxDustWakes; ++i) {
            const float s = dustWakes_[i].vx * dustWakes_[i].vx + dustWakes_[i].vy * dustWakes_[i].vy + dustWakes_[i].puff * 40000.0f;
            if (s < weakestScore) {
                weakestScore = s;
                weakestIdx = i;
            }
        }
        const float newScore = speedSq + puff * 40000.0f;
        if (newScore <= weakestScore) return;
        dustWakes_[weakestIdx] = DustWake{x, y, vx, vy, std::max(40.0f, radius), puff};
        return;
    }
    dustWakes_[dustWakeCount_++] = DustWake{x, y, vx, vy, std::max(40.0f, radius), puff};
}

void BatchRenderer2D::drawSceneAtmospherePass(float width, float height) {
    if (width <= 0.0f || height <= 0.0f) {
        dustWakeCount_ = 0;
        return;
    }
    const bool hasDust = (dustMotesIntensity_ > 0.005f);
    const bool hasRain = (rainIntensity_ > 0.005f);
    const bool hasSnow = (snowIntensity_ > 0.005f);
    if (!hasDust && !hasRain && !hasSnow) {
        dustWakeCount_ = 0;
        lastDustTime_ = shaderTime_;
        lastSnowTime_ = shaderTime_;
        if (snowFlakesInitialized_) {
            for (int i = 0; i < kSnowFlakeCount; ++i) {
                snowFlakes_[i].stuck = false;
                snowFlakes_[i].stuckTimer = 0.0f;
            }
        }
        return;
    }

    if (hasDust) {

    auto nextRand = [this]() noexcept -> float {
        uint32_t x = dustRngState_;
        x ^= (x << 13);
        x ^= (x >> 17);
        x ^= (x << 5);
        dustRngState_ = (x != 0u) ? x : 0x9E3779B9u;
        return static_cast<float>(dustRngState_ & 0x00FFFFFFu) / 16777215.0f;
    };

    auto spawnMote = [&](DustMote& m, bool randomAge) noexcept {
        m.x = nextRand() * width;
        m.y = nextRand() * height;
        // Power-law depth bias: more crisp low/mid motes, fewer large high-altitude bokeh motes
        const float u = nextRand();
        m.z = std::clamp(u * u * 0.85f + nextRand() * 0.15f, 0.02f, 0.98f);
        m.vx = 0.0f;
        m.vy = 0.0f;
        m.vz = 0.0f;
        m.phase = nextRand() * 6.2831853f;
        m.glintFreq = 0.35f + nextRand() * 0.75f;
        m.sizeSeed = nextRand();
        m.maxLife = 15.0f + nextRand() * 19.0f;
        m.life = randomAge ? (nextRand() * m.maxLife) : 0.0f;
    };

    if (!dustMotesInitialized_) {
        dustRngState_ = 0x517CC1B7u;
        for (int i = 0; i < kDustMoteCount; ++i) {
            spawnMote(dustMotes_[i], true);
        }
        dustMotesInitialized_ = true;
        lastDustWidth_ = width;
        lastDustHeight_ = height;
        lastDustTime_ = shaderTime_;
    } else if (lastDustWidth_ > 1.0f && lastDustHeight_ > 1.0f &&
               (std::abs(width - lastDustWidth_) > 1.0f || std::abs(height - lastDustHeight_) > 1.0f)) {
        // Proportionally rescale mote positions on window resize so they never pop
        const float scaleX = width / lastDustWidth_;
        const float scaleY = height / lastDustHeight_;
        for (int i = 0; i < kDustMoteCount; ++i) {
            dustMotes_[i].x *= scaleX;
            dustMotes_[i].y *= scaleY;
        }
        lastDustWidth_ = width;
        lastDustHeight_ = height;
    }

    const float t = shaderTime_;
    float dt = (lastDustTime_ >= 0.0f) ? (t - lastDustTime_) : 0.0f;
    lastDustTime_ = t;
    if (dt < 0.0f || dt > 0.25f) {
        dt = 0.016f;
    }
    dt = std::min(dt, 0.05f);

    const float refR = std::max(300.0f, std::max(width, height) * 0.62f);
    const float invRefR2 = 1.0f / (refR * refR);
    const float airDrag = (dt > 0.0f) ? std::exp(-2.6f * dt) : 1.0f;

    // Tint motes by actual scene light color (Mie scattering of the active light source)
    const float tintR = std::clamp(globalLightColR_ * 0.84f + 0.16f, 0.45f, 1.0f);
    const float tintG = std::clamp(globalLightColG_ * 0.84f + 0.16f, 0.45f, 1.0f);
    const float tintB = std::clamp(globalLightColB_ * 0.84f + 0.16f, 0.45f, 1.0f);
    const float edgeMargin = 48.0f;

    for (int i = 0; i < kDustMoteCount; ++i) {
        DustMote& m = dustMotes_[i];

        if (dt > 0.0f) {
            // 1. Divergence-free 2D curl-like indoor convection eddies (zero uniform global drift),
            //    stratified by z so different altitudes drift in independent directions.
            const float sx1 = m.x * 0.0042f + m.z * 2.15f + t * 0.075f;
            const float sy1 = m.y * 0.0042f - m.z * 1.75f - t * 0.060f;
            const float sx2 = m.x * 0.0096f - m.z * 3.25f - t * 0.125f;
            const float sy2 = m.y * 0.0096f + m.z * 2.65f + t * 0.105f;
            float flowX = (-std::sin(sx1) * std::sin(sy1) * 9.0f) + (std::cos(sx2) * std::cos(sy2) * 4.8f);
            float flowY = (-std::cos(sx1) * std::cos(sy1) * 9.0f) + (std::sin(sx2) * std::sin(sy2) * 4.8f);

            // Subtle Brownian-like individual meander
            flowX += std::cos(t * 0.41f + m.phase) * 2.4f;
            flowY += std::sin(t * 0.37f + m.phase * 1.37f) * 2.4f;

            // 2. Subtle thermal convection near the primary light pool:
            //    warm air rises gently (positive vz); low air draws slightly inward, high air spreads slightly out.
            const float ldx = m.x - steadyLightX_;
            const float ldy = m.y - steadyLightY_;
            const float lDistSq = ldx * ldx + ldy * ldy;
            const float thermal = 1.0f / (1.0f + 2.2f * lDistSq * invRefR2);
            float flowZ = (thermal - 0.36f) * 0.022f + std::sin(t * 0.31f + m.phase * 0.7f) * 0.012f;
            if (lDistSq > 16.0f && thermal > 0.25f) {
                const float invLDist = 1.0f / std::sqrt(lDistSq);
                const float radialSign = (m.z - 0.45f) * 2.8f * thermal;
                flowX += (ldx * invLDist) * radialSign;
                flowY += (ldy * invLDist) * radialSign;
            }

            // 3. Card-wake turbulence (dragged, flying, and flipping cards stir nearby air)
            if (dustWakeCount_ > 0) {
                // Cards move close to the felt; low motes react strongly, high bokeh motes barely budge
                const float zCoupling = 1.0f - 0.68f * m.z;
                for (int wIdx = 0; wIdx < dustWakeCount_; ++wIdx) {
                    const DustWake& w = dustWakes_[wIdx];
                    const float wx = m.x - w.x;
                    const float wy = m.y - w.y;
                    const float r2 = w.radius * w.radius;
                    const float d2 = wx * wx + wy * wy;
                    if (d2 >= r2) continue;

                    const float dist = std::sqrt(d2);
                    const float falloff = 1.0f - (dist / w.radius);
                    const float weight = falloff * falloff * zCoupling;
                    const float invDist = (dist > 1.0f) ? (1.0f / dist) : 0.0f;
                    const float nx = wx * invDist;
                    const float ny = wy * invDist;

                    // Slipstream entrainment along card velocity
                    const float speed = std::min(1600.0f, std::sqrt(w.vx * w.vx + w.vy * w.vy));
                    const float slipScale = 0.24f * weight * dt * 60.0f;
                    m.vx += std::clamp(w.vx, -1200.0f, 1200.0f) * slipScale * 0.14f;
                    m.vy += std::clamp(w.vy, -1200.0f, 1200.0f) * slipScale * 0.14f;

                    // Lateral vortex swirl + outward push from displaced air
                    const float cross = (nx * w.vy - ny * w.vx);
                    const float swirlDir = (cross >= 0.0f) ? 1.0f : -1.0f;
                    const float swirlMag = (speed * 0.11f + w.puff * 75.0f) * weight * dt * 10.0f;
                    m.vx += (nx * 0.55f - ny * swirlDir * 0.85f) * swirlMag;
                    m.vy += (ny * 0.55f + nx * swirlDir * 0.85f) * swirlMag;

                    // Gentle upward puff so cards kick dust up into the light beam
                    m.vz += (speed * 0.00018f + w.puff * 0.16f) * weight * dt * 6.0f;
                }
            }

            // Viscous air drag decays wake velocities smoothly back to lazy ambient drift
            m.vx *= airDrag;
            m.vy *= airDrag;
            m.vz *= airDrag;
            m.vx = std::clamp(m.vx, -260.0f, 260.0f);
            m.vy = std::clamp(m.vy, -260.0f, 260.0f);
            m.vz = std::clamp(m.vz, -0.45f, 0.45f);

            // Perspective speed scaling: motes closer to the camera appear to move slightly faster
            const float depthSpeed = 0.72f + m.z * 0.65f;
            m.x += (flowX * depthSpeed + m.vx) * dt;
            m.y += (flowY * depthSpeed + m.vy) * dt;
            m.z += (flowZ + m.vz) * dt;
            m.life += dt;

            // Respawn smoothly when lifecycle ends, or if a mote drifts out of bounds / ceiling
            if (m.life >= m.maxLife ||
                m.x < -edgeMargin || m.x > width + edgeMargin ||
                m.y < -edgeMargin || m.y > height + edgeMargin ||
                m.z < 0.01f || m.z > 1.02f) {
                spawnMote(m, false);
                continue;
            }
        }

        // Smooth lifecycle fade-in (2.5s) and fade-out (3.0s) so motes never pop
        const float fadeIn = std::clamp(m.life / 2.5f, 0.0f, 1.0f);
        const float fadeOut = std::clamp((m.maxLife - m.life) / 3.0f, 0.0f, 1.0f);
        const float lifeFade = fadeIn * fadeOut;
        if (lifeFade <= 0.005f) continue;

        // Soft Z-boundary fade near the table felt and near the camera lens
        const float zFade = std::clamp(m.z / 0.10f, 0.0f, 1.0f) * std::clamp((1.0f - m.z) / 0.12f, 0.0f, 1.0f);
        if (zFade <= 0.005f) continue;

        const float dx = m.x - steadyLightX_;
        const float dy = m.y - steadyLightY_;
        const float falloff = 1.0f / (1.0f + 1.25f * (dx * dx + dy * dy) * invRefR2);
        const float falloffSmooth = std::clamp((falloff - 0.20f) / 0.35f, 0.0f, 1.0f);
        const float lightMask = falloffSmooth * falloffSmooth * (3.0f - 2.0f * falloffSmooth);
        if (lightMask <= 0.01f) continue;

        // Realistic slow tumbling glint: steady soft base + occasional slow specular catch
        const float slowWave = 0.5f + 0.5f * std::sin(t * (0.45f + m.sizeSeed * 0.45f) + m.phase);
        const float tumbleRaw = std::max(0.0f, std::sin(t * m.glintFreq + m.phase * 2.13f));
        const float t2 = tumbleRaw * tumbleRaw;
        const float glint = t2 * t2 * t2 * 0.48f; // 6th-power slow catch of light
        const float twinkle = std::clamp(0.36f + 0.32f * slowWave + glint, 0.0f, 1.15f);

        // High defocused bokeh motes spread their light over a wider disc -> lower peak opacity
        const float bokehAlpha = 1.0f - 0.52f * (m.z * m.z);
        const float alpha = std::clamp(twinkle * lightMask * lifeFade * zFade * bokehAlpha * dustMotesIntensity_ * 0.58f, 0.0f, 0.78f);
        if (alpha <= 0.005f) continue;

        float sx = m.x;
        float sy = m.y;
        applyTransform(sx, sy);

        // Subtle 3D depth parallax when zoomed/panned so elevated motes float above the cards
        if (cameraActive_) {
            const float parallax = m.z * 0.14f;
            sx += (sx - cameraViewCenterX_) * parallax;
            sy += (sy - cameraViewCenterY_) * parallax;
        }

        // Power-law size distribution: mostly crisp tiny specks (1.6..3.2px), few larger soft bokeh discs (4.5..7.5px)
        const float baseRad = (1.55f + m.sizeSeed * 1.05f) * (0.78f + m.z * m.z * 1.95f);
        const float rad = baseRad * (cameraActive_ ? cameraZoom_ : 1.0f);
        if (sx + rad < 0.0f || sx - rad > width || sy + rad < 0.0f || sy - rad > height) {
            continue;
        }

        const uint32_t col = packColor(tintR, tintG, tintB, alpha);
        // Pass normalized height m.z in u (unused by baseMode 8u) for shader bokeh softness & 3D gobo shaft height
        Vertex2D m0{sx - rad, sy - rad, m.z, 0.0f, col, 8u, {-1.0f, -1.0f}};
        Vertex2D m1{sx + rad, sy - rad, m.z, 0.0f, col, 8u, { 1.0f, -1.0f}};
        Vertex2D m2{sx + rad, sy + rad, m.z, 0.0f, col, 8u, { 1.0f,  1.0f}};
        Vertex2D m3{sx - rad, sy + rad, m.z, 0.0f, col, 8u, {-1.0f,  1.0f}};
        vertices_.push_back(m0);
        vertices_.push_back(m1);
        vertices_.push_back(m2);
        vertices_.push_back(m0);
        vertices_.push_back(m2);
        vertices_.push_back(m3);
    }
    } else {
        lastDustTime_ = shaderTime_;
    }

    if (hasRain) {
        // Fast Quad Airborne Rain Tier: draws lightweight perspective-aligned translucent/glinting
        // raindrop streaks directly in the main pass (zero offscreen PostFX pass, <1% screen overdraw).
        const float rainLvl = std::clamp(rainIntensity_, 0.0f, 1.0f);
        const float cardScale = std::clamp(std::min(width, height) / 720.0f, 0.5f, 2.5f);
        const float vx = width * 0.52f;
        const float vy = height * 0.44f;
        const float maxR = std::hypot(width, height) * 0.72f;
        const float minR = 54.0f;
        const float logSpan = std::log(std::max(maxR / minR, 2.0f));
        const float lightRefR2 = std::max(300.0f, std::max(width, height) * 0.62f);
        const float invLightRefR2 = 1.0f / (lightRefR2 * lightRefR2);

        const int dropCount = static_cast<int>(std::round(24.0f + rainLvl * rainLvl * 88.0f));
        auto hashU = [](uint32_t x) noexcept -> float {
            x ^= x >> 16;
            x *= 0x7feb352du;
            x ^= x >> 15;
            x *= 0x846ca68bu;
            x ^= x >> 16;
            return static_cast<float>(x & 0x00FFFFFFu) * (1.0f / 16777216.0f);
        };

        vertices_.reserve(vertices_.size() + static_cast<size_t>(dropCount) * 6u);
        for (int i = 0; i < dropCount; ++i) {
            const uint32_t ui = static_cast<uint32_t>(i);
            const int layer = i % 3; // 0 = near/fast, 1 = mid, 2 = far/fine
            const float speed = (layer == 0) ? 1.35f : ((layer == 1) ? 1.02f : 0.74f);
            const float phase = hashU(ui * 7919u + 17u);
            const float cyc = shaderTime_ * speed + phase * 11.3f;
            const uint32_t cycIdx = static_cast<uint32_t>(std::floor(cyc));
            const float prog = cyc - std::floor(cyc); // 0..1 inward top-down fall progress (sky -> table)

            const float hAng = hashU(ui * 3571u ^ (cycIdx * 2654435761u));
            const float hVar = hashU(ui * 9973u ^ (cycIdx * 2246822519u));
            const float ang = hAng * 6.2831853f;
            const float dx = std::cos(ang);
            const float dy = std::sin(ang);
            const float tx = -dy;
            const float ty = dx;

            const float rHead = maxR * std::exp(-prog * logSpan);
            const float streakLen = rHead * ((layer == 0) ? 0.12f : ((layer == 1) ? 0.095f : 0.07f)) * (0.75f + 0.50f * hVar);
            const float rTail = rHead + streakLen;

            const float xHead = vx + dx * rHead;
            const float yHead = vy + dy * rHead;
            const float xTail = vx + dx * rTail;
            const float yTail = vy + dy * rTail;

            const float zoom = cameraActive_ ? cameraZoom_ : 1.0f;
            float sxHead = xHead;
            float syHead = yHead;
            float sxTail = xTail;
            float syTail = yTail;
            applyTransform(sxHead, syHead);
            applyTransform(sxTail, syTail);

            // Quick offscreen cull in screen space
            const float cullMargin = 32.0f * zoom;
            if ((sxHead < -cullMargin && sxTail < -cullMargin) || (sxHead > width + cullMargin && sxTail > width + cullMargin) ||
                (syHead < -cullMargin && syTail < -cullMargin) || (syHead > height + cullMargin && syTail > height + cullMargin)) {
                continue;
            }

            const float halfW = ((layer == 0) ? 1.35f : ((layer == 1) ? 0.95f : 0.65f)) * cardScale * (0.75f + 0.45f * hVar) * zoom;
            const float centerFade = std::clamp((rHead - minR) / (maxR * 0.35f), 0.0f, 1.0f);
            const float edgeFade = std::clamp(prog / 0.15f, 0.0f, 1.0f);

            const float ldx = xHead - globalLight_.x;
            const float ldy = yHead - globalLight_.y;
            const float lFall = 1.0f / (1.0f + 1.15f * (ldx * ldx + ldy * ldy) * invLightRefR2);
            const float alphaHead = std::clamp(centerFade * centerFade * edgeFade * (0.10f + 0.16f * lFall) * (0.55f + 0.45f * rainLvl), 0.0f, 0.28f);
            if (alphaHead <= 0.004f) continue;

            const float tintR = 0.84f + 0.16f * globalLightColR_;
            const float tintG = 0.90f + 0.10f * globalLightColG_;
            const float tintB = 0.96f + 0.04f * globalLightColB_;
            const uint32_t colHead = packColor(tintR, tintG, tintB, alphaHead);
            const uint32_t colTail = packColor(tintR, tintG, tintB, alphaHead * 0.08f);

            const float tailW = halfW * 0.35f;
            Vertex2D q0{ sxHead - tx * halfW, syHead - ty * halfW, 0.0f, 0.0f, colHead, 0u, {0.0f, 0.0f} };
            Vertex2D q1{ sxHead + tx * halfW, syHead + ty * halfW, 0.0f, 0.0f, colHead, 0u, {0.0f, 0.0f} };
            Vertex2D q2{ sxTail + tx * tailW, syTail + ty * tailW, 0.0f, 0.0f, colTail, 0u, {0.0f, 0.0f} };
            Vertex2D q3{ sxTail - tx * tailW, syTail - ty * tailW, 0.0f, 0.0f, colTail, 0u, {0.0f, 0.0f} };
            vertices_.push_back(q0);
            vertices_.push_back(q1);
            vertices_.push_back(q2);
            vertices_.push_back(q0);
            vertices_.push_back(q2);
            vertices_.push_back(q3);
        }
    }

    if (hasSnow) {
        auto nextSnowRand = [this]() noexcept -> float {
            uint32_t x = snowRngState_;
            x ^= (x << 13);
            x ^= (x >> 17);
            x ^= (x << 5);
            snowRngState_ = (x != 0u) ? x : 0x6A09E667u;
            return static_cast<float>(snowRngState_ & 0x00FFFFFFu) / 16777215.0f;
        };

        const float edgeMargin = 40.0f;
        auto spawnFlake = [&](SnowFlake& f, bool randomHeight) noexcept {
            f.x = -edgeMargin + nextSnowRand() * (width + edgeMargin * 2.0f);
            f.y = -edgeMargin + nextSnowRand() * (height + edgeMargin * 2.0f);
            f.z = randomHeight ? (0.04f + nextSnowRand() * 0.96f) : (0.88f + nextSnowRand() * 0.14f);
            f.vx = 0.0f;
            f.vy = 0.0f;
            f.vz = 0.0f;
            f.fallSpeed = 0.11f + nextSnowRand() * 0.16f;
            f.phase = nextSnowRand() * 6.2831853f;
            f.sizeSeed = nextSnowRand();
            f.stickChance = nextSnowRand();
            f.stuckTimer = 0.0f;
            f.stuckMax = 0.0f;
            f.stuck = false;
        };

        if (!snowFlakesInitialized_) {
            snowRngState_ = 0x6A09E667u;
            for (int i = 0; i < kSnowFlakeCount; ++i) {
                spawnFlake(snowFlakes_[i], true);
            }
            snowFlakesInitialized_ = true;
            lastSnowWidth_ = width;
            lastSnowHeight_ = height;
            lastSnowTime_ = shaderTime_;
        } else if (lastSnowWidth_ > 1.0f && lastSnowHeight_ > 1.0f &&
                   (std::abs(width - lastSnowWidth_) > 1.0f || std::abs(height - lastSnowHeight_) > 1.0f)) {
            const float scaleX = width / lastSnowWidth_;
            const float scaleY = height / lastSnowHeight_;
            for (int i = 0; i < kSnowFlakeCount; ++i) {
                snowFlakes_[i].x *= scaleX;
                snowFlakes_[i].y *= scaleY;
            }
            lastSnowWidth_ = width;
            lastSnowHeight_ = height;
        }

        const float t = shaderTime_;
        float dt = (lastSnowTime_ >= 0.0f) ? (t - lastSnowTime_) : 0.0f;
        lastSnowTime_ = t;
        if (dt < 0.0f || dt > 0.25f) {
            dt = 0.016f;
        }
        dt = std::min(dt, 0.05f);

        const float snowLvl = std::clamp(snowIntensity_, 0.0f, 1.0f);
        const int activeFlakes = std::clamp(static_cast<int>(std::round(22.0f + snowLvl * static_cast<float>(kSnowFlakeCount - 22))), 1, kSnowFlakeCount);
        const float cardScale = std::clamp(std::min(width, height) / 720.0f, 0.55f, 2.2f);
        const float refR = std::max(300.0f, std::max(width, height) * 0.62f);
        const float invRefR2 = 1.0f / (refR * refR);
        const float airDrag = (dt > 0.0f) ? std::exp(-2.8f * dt) : 1.0f;

        // Gentle prevailing winter breeze that shifts organically over time
        const float windX = std::cos(t * 0.11f) * (12.0f + 16.0f * snowLvl) + 8.0f * snowLvl;
        const float windY = std::sin(t * 0.09f) * (9.0f + 10.0f * snowLvl) + 10.0f;

        // Probability that a landing flake sticks briefly on the table/cards (reduced if raining)
        const float stickProb = std::clamp(0.28f + 0.36f * snowLvl - 0.40f * rainIntensity_, 0.06f, 0.64f);
        const float meltRate = 1.0f + 1.8f * rainIntensity_;

        const float tintR = std::clamp(0.86f + 0.14f * globalLightColR_, 0.72f, 1.0f);
        const float tintG = std::clamp(0.90f + 0.10f * globalLightColG_, 0.76f, 1.0f);
        const float tintB = std::clamp(0.96f + 0.04f * globalLightColB_, 0.84f, 1.0f);
        const float visBoost = std::clamp(0.55f + 0.45f * snowLvl, 0.0f, 1.0f) * std::clamp(snowLvl / 0.06f, 0.0f, 1.0f);

        vertices_.reserve(vertices_.size() + static_cast<size_t>(activeFlakes) * 6u);
        for (int i = 0; i < activeFlakes; ++i) {
            SnowFlake& f = snowFlakes_[i];

            if (dt > 0.0f) {
                if (f.stuck) {
                    // Check if a moving/flipped card sweeps this stuck flake back into the air
                    if (dustWakeCount_ > 0) {
                        for (int wIdx = 0; wIdx < dustWakeCount_; ++wIdx) {
                            const DustWake& w = dustWakes_[wIdx];
                            const float wx = f.x - w.x;
                            const float wy = f.y - w.y;
                            const float wakeR = w.radius * 1.15f;
                            const float d2 = wx * wx + wy * wy;
                            if (d2 >= wakeR * wakeR) continue;

                            const float dist = std::sqrt(d2);
                            const float falloff = 1.0f - (dist / wakeR);
                            const float invDist = (dist > 1.0f) ? (1.0f / dist) : 0.0f;
                            const float nx = wx * invDist;
                            const float ny = wy * invDist;
                            const float speed = std::min(1400.0f, std::sqrt(w.vx * w.vx + w.vy * w.vy));
                            if (speed > 28.0f || w.puff > 0.06f) {
                                f.stuck = false;
                                f.stuckTimer = 0.0f;
                                f.z = 0.04f;
                                f.vx = std::clamp(w.vx * 0.28f + nx * (45.0f + speed * 0.14f) * falloff, -220.0f, 220.0f);
                                f.vy = std::clamp(w.vy * 0.28f + ny * (45.0f + speed * 0.14f) * falloff, -220.0f, 220.0f);
                                f.vz = std::clamp((0.18f + speed * 0.00022f + w.puff * 0.25f) * falloff, 0.08f, 0.42f);
                                f.stickChance = 1.0f; // Avoid immediately re-sticking on the same frame
                                break;
                            }
                        }
                    }

                    if (f.stuck) {
                        f.stuckTimer -= dt * meltRate;
                        if (f.stuckTimer <= 0.0f) {
                            spawnFlake(f, false);
                            continue;
                        }
                    }
                }

                if (!f.stuck) {
                    const float flutterFreq = 1.05f + f.sizeSeed * 0.75f;
                    const float flutterAmp = 13.0f + (1.0f - f.sizeSeed) * 11.0f;
                    const float flowX = windX + std::cos(t * flutterFreq + f.phase) * flutterAmp;
                    const float flowY = windY + std::sin(t * (flutterFreq * 0.87f) + f.phase * 1.37f) * flutterAmp;

                    // Card-wake turbulence stirs low & mid-altitude snowflakes
                    if (dustWakeCount_ > 0 && f.z < 0.78f) {
                        const float zCoupling = 1.0f - 0.72f * f.z;
                        for (int wIdx = 0; wIdx < dustWakeCount_; ++wIdx) {
                            const DustWake& w = dustWakes_[wIdx];
                            const float wx = f.x - w.x;
                            const float wy = f.y - w.y;
                            const float r2 = w.radius * w.radius;
                            const float d2 = wx * wx + wy * wy;
                            if (d2 >= r2) continue;

                            const float dist = std::sqrt(d2);
                            const float falloff = 1.0f - (dist / w.radius);
                            const float weight = falloff * falloff * zCoupling;
                            const float invDist = (dist > 1.0f) ? (1.0f / dist) : 0.0f;
                            const float nx = wx * invDist;
                            const float ny = wy * invDist;

                            const float speed = std::min(1500.0f, std::sqrt(w.vx * w.vx + w.vy * w.vy));
                            const float slipScale = 0.22f * weight * dt * 60.0f;
                            f.vx += std::clamp(w.vx, -1200.0f, 1200.0f) * slipScale * 0.14f;
                            f.vy += std::clamp(w.vy, -1200.0f, 1200.0f) * slipScale * 0.14f;

                            const float cross = (nx * w.vy - ny * w.vx);
                            const float swirlDir = (cross >= 0.0f) ? 1.0f : -1.0f;
                            const float swirlMag = (speed * 0.10f + w.puff * 70.0f) * weight * dt * 9.0f;
                            f.vx += (nx * 0.55f - ny * swirlDir * 0.85f) * swirlMag;
                            f.vy += (ny * 0.55f + nx * swirlDir * 0.85f) * swirlMag;
                            f.vz += (speed * 0.00018f + w.puff * 0.18f) * weight * dt * 6.0f;
                        }
                    }

                    f.vx *= airDrag;
                    f.vy *= airDrag;
                    f.vz *= airDrag;
                    f.vx = std::clamp(f.vx, -240.0f, 240.0f);
                    f.vy = std::clamp(f.vy, -240.0f, 240.0f);
                    f.vz = std::clamp(f.vz, -0.35f, 0.45f);

                    // Perspective speed scaling: higher flakes near camera traverse screen faster
                    const float depthSpeed = 0.55f + f.z * 0.85f;
                    f.x += (flowX * depthSpeed + f.vx) * dt;
                    f.y += (flowY * depthSpeed + f.vy) * dt;
                    f.z += (-f.fallSpeed * (0.74f + 0.52f * snowLvl) + f.vz) * dt;

                    // Wrap seamlessly across viewport edges so breeze never leaves a bare edge
                    if (f.x < -edgeMargin) f.x += (width + edgeMargin * 2.0f);
                    else if (f.x > width + edgeMargin) f.x -= (width + edgeMargin * 2.0f);
                    if (f.y < -edgeMargin) f.y += (height + edgeMargin * 2.0f);
                    else if (f.y > height + edgeMargin) f.y -= (height + edgeMargin * 2.0f);

                    if (f.z > 1.06f) {
                        spawnFlake(f, false);
                        continue;
                    }
                    if (f.z <= 0.006f) {
                        if (f.stickChance < stickProb &&
                            f.x >= 6.0f && f.x <= width - 6.0f &&
                            f.y >= 6.0f && f.y <= height - 6.0f) {
                            f.stuck = true;
                            f.z = 0.0f;
                            f.vx = 0.0f;
                            f.vy = 0.0f;
                            f.vz = 0.0f;
                            f.stuckMax = (3.2f + nextSnowRand() * 5.8f) * (1.0f - 0.45f * rainIntensity_);
                            f.stuckTimer = f.stuckMax;
                        } else {
                            spawnFlake(f, false);
                            continue;
                        }
                    }
                }
            }

            // Compute lighting & crystal glint
            const float dxL = f.x - globalLight_.x;
            const float dyL = f.y - globalLight_.y;
            const float lFall = 1.0f / (1.0f + 1.15f * (dxL * dxL + dyL * dyL) * invRefR2);
            const float glintRaw = std::max(0.0f, std::sin(t * (1.4f + f.sizeSeed * 1.1f) + f.phase * 2.3f));
            const float g2 = glintRaw * glintRaw;
            const float glint = g2 * g2 * 0.24f * lFall;

            float alpha = 0.0f;
            float baseRad = 2.0f;
            if (f.stuck) {
                const float meltFade = std::clamp(f.stuckTimer / 1.4f, 0.0f, 1.0f);
                const float meltScale = 0.55f + 0.45f * std::sqrt(meltFade);
                baseRad = (1.65f + f.sizeSeed * 1.45f) * meltScale * cardScale;
                alpha = std::clamp((0.46f + 0.28f * lFall + glint) * meltFade * visBoost, 0.0f, 0.78f);
            } else {
                const float topFade = std::clamp((1.02f - f.z) / 0.16f, 0.0f, 1.0f);
                const float groundFade = (f.stickChance < stickProb) ? 1.0f : std::clamp(f.z / 0.09f, 0.0f, 1.0f);
                const float bokehAlpha = 1.0f - 0.54f * (f.z * f.z);
                baseRad = (1.85f + f.sizeSeed * 1.55f) * (0.85f + f.z * f.z * 2.15f) * cardScale;
                alpha = std::clamp((0.48f + 0.30f * lFall + glint) * topFade * groundFade * bokehAlpha * visBoost, 0.0f, 0.82f);
            }
            if (alpha <= 0.005f) continue;

            float sx = f.x;
            float sy = f.y;
            applyTransform(sx, sy);
            if (cameraActive_ && !f.stuck) {
                const float parallax = f.z * 0.14f;
                sx += (sx - cameraViewCenterX_) * parallax;
                sy += (sy - cameraViewCenterY_) * parallax;
            }
            const float rad = baseRad * (cameraActive_ ? cameraZoom_ : 1.0f);
            if (sx + rad < 0.0f || sx - rad > width || sy + rad < 0.0f || sy - rad > height) {
                continue;
            }

            const uint32_t col = packColor(tintR, tintG, tintB, alpha);
            // Encode snow mode + crystal rotation angle in uv.y in [1.0, 1.99]
            const float snowUvY = 1.0f + (f.phase / 6.2831853f) * 0.99f;
            Vertex2D s0{sx - rad, sy - rad, f.z, snowUvY, col, 8u, {-1.0f, -1.0f}};
            Vertex2D s1{sx + rad, sy - rad, f.z, snowUvY, col, 8u, { 1.0f, -1.0f}};
            Vertex2D s2{sx + rad, sy + rad, f.z, snowUvY, col, 8u, { 1.0f,  1.0f}};
            Vertex2D s3{sx - rad, sy + rad, f.z, snowUvY, col, 8u, {-1.0f,  1.0f}};
            vertices_.push_back(s0);
            vertices_.push_back(s1);
            vertices_.push_back(s2);
            vertices_.push_back(s0);
            vertices_.push_back(s2);
            vertices_.push_back(s3);
        }
    } else {
        lastSnowTime_ = shaderTime_;
        if (snowFlakesInitialized_) {
            for (int i = 0; i < kSnowFlakeCount; ++i) {
                snowFlakes_[i].stuck = false;
                snowFlakes_[i].stuckTimer = 0.0f;
            }
        }
    }

    dustWakeCount_ = 0;
}

namespace {
std::atomic<bool> s_preferLowPowerGpu{false};
}

void BatchRenderer2D::setPreferLowPowerGpu(bool prefer) noexcept {
    s_preferLowPowerGpu.store(prefer, std::memory_order_relaxed);
}

bool BatchRenderer2D::preferLowPowerGpu() noexcept {
    return s_preferLowPowerGpu.load(std::memory_order_relaxed);
}

void BatchRenderer2D::setShaderTime(float timeSeconds) {
    shaderTime_ = timeSeconds;
    if (backend_) {
        backend_->setShaderTime(timeSeconds);
    }
}

void BatchRenderer2D::setGoboMotion(float phase, float speed, float mode, float tunnel) {
    if (backend_) {
        backend_->setGoboMotion(phase, speed, mode, tunnel);
    }
}

bool BatchRenderer2D::setPostFxShader(const std::string& wgslSource) {
    return backend_ ? backend_->setPostFxShader(wgslSource) : false;
}

void BatchRenderer2D::setPostFxParams(float intensity, float u0, float u1, float u2, float u3, float param1, float param2) {
    if (backend_) {
        backend_->setPostFxParams(intensity, u0, u1, u2, u3, param1, param2);
    }
}

void BatchRenderer2D::setPostFxActive(bool active) {
    if (backend_) {
        backend_->setPostFxActive(active);
    }
}

void BatchRenderer2D::applyPostFxPass() {
    if (!inFrame_ || !backend_) return;
    flush();
    backend_->applyPostFxPass();
}

void BatchRenderer2D::setInternalMaxResolution(uint32_t maxW, uint32_t maxH) {
    if (backend_) {
        backend_->setInternalMaxResolution(maxW, maxH);
    }
}

void BatchRenderer2D::setPixelArtMode(bool enabled) {
    if (backend_) {
        backend_->setPixelArtMode(enabled);
    }
}

void BatchRenderer2D::getActivePixelScale(float& outScaleX, float& outScaleY) const noexcept {
    float bx = 1.0f;
    float by = 1.0f;
    if (backend_) {
        backend_->getActiveTargetScale(bx, by);
    }
    outScaleX = renderScaleX_ * bx;
    outScaleY = renderScaleY_ * by;
}

bool BatchRenderer2D::isLowCapabilityHardware() const {
    return backend_ ? backend_->isLowCapabilityHardware() : false;
}

void BatchRenderer2D::setTableSurfaceMaterial(float roughness, float reliefStrength) noexcept {
    tableRoughness_ = std::clamp(roughness, 0.04f, 1.0f);
    tableRelief_ = std::max(0.0f, reliefStrength);
    if (backend_) {
        backend_->setTableSurfaceMaterial(tableRoughness_, tableRelief_);
    }
}

void BatchRenderer2D::invalidateBgTexture() noexcept {
    if (backend_) {
        backend_->invalidateBgTexture();
    }
}

void BatchRenderer2D::setUiAnimTransform(float offsetX, float offsetY, float scale,
                                         float pivotX, float pivotY, float alpha) noexcept {
    const float clampedScale = std::max(0.01f, scale);
    const float clampedAlpha = std::clamp(alpha, 0.0f, 1.0f);
    const bool active = (std::abs(offsetX) > 0.05f ||
                         std::abs(offsetY) > 0.05f ||
                         std::abs(clampedScale - 1.0f) > 0.001f ||
                         clampedAlpha < 0.999f);
    if (!active && !uiAnimActive_) return;
    flush();
    uiAnimOffsetX_ = offsetX;
    uiAnimOffsetY_ = offsetY;
    uiAnimScale_ = clampedScale;
    uiAnimPivotX_ = pivotX;
    uiAnimPivotY_ = pivotY;
    uiAnimAlpha_ = clampedAlpha;
    uiAnimActive_ = active;
}

void BatchRenderer2D::clearUiAnimTransform() noexcept {
    if (!uiAnimActive_) return;
    flush();
    uiAnimActive_ = false;
    uiAnimOffsetX_ = 0.0f;
    uiAnimOffsetY_ = 0.0f;
    uiAnimScale_ = 1.0f;
    uiAnimPivotX_ = 0.0f;
    uiAnimPivotY_ = 0.0f;
    uiAnimAlpha_ = 1.0f;
}

void BatchRenderer2D::flush() {
    if (!inFrame_ || !backend_ || vertices_.empty()) return;
    if (sceneLightingActive_) {
        for (size_t i = sceneLitStartIdx_; i < vertices_.size(); ++i) {
            vertices_[i].mode |= 16u;
        }
    }
    if (uiAnimActive_) {
        const bool hasScale = std::abs(uiAnimScale_ - 1.0f) > 0.0005f;
        const bool hasAlpha = uiAnimAlpha_ < 0.999f;
        for (auto& v : vertices_) {
            if (hasScale) {
                v.x = uiAnimPivotX_ + (v.x - uiAnimPivotX_) * uiAnimScale_ + uiAnimOffsetX_;
                v.y = uiAnimPivotY_ + (v.y - uiAnimPivotY_) * uiAnimScale_ + uiAnimOffsetY_;
                if ((v.mode & 15u) == 2u) {
                    v.u *= uiAnimScale_;
                    v.v *= uiAnimScale_;
                    v.pad[0] *= uiAnimScale_;
                    v.pad[1] *= uiAnimScale_;
                    if (std::abs(v.localUV[0]) < 9000.0f) {
                        v.localUV[0] *= uiAnimScale_;
                        v.localUV[1] *= uiAnimScale_;
                    }
                }
            } else {
                v.x += uiAnimOffsetX_;
                v.y += uiAnimOffsetY_;
            }
            if (hasAlpha) {
                const uint32_t a = (v.color >> 24) & 0xFFu;
                const uint32_t na = static_cast<uint32_t>(static_cast<float>(a) * uiAnimAlpha_ + 0.5f);
                v.color = (v.color & 0x00FFFFFFu) | ((na > 255u ? 255u : na) << 24);
            }
        }
    }
    if (std::abs(renderScaleX_ - 1.0f) > 0.001f || std::abs(renderScaleY_ - 1.0f) > 0.001f) {
        for (auto& v : vertices_) {
            v.x *= renderScaleX_;
            v.y *= renderScaleY_;
            if ((v.mode & 15u) == 2u) {
                v.u *= renderScaleX_;
                v.v *= renderScaleX_;
                v.pad[0] *= renderScaleX_;
                v.pad[1] *= renderScaleY_;
                if (std::abs(v.localUV[0]) < 9000.0f) {
                    v.localUV[0] *= renderScaleX_;
                    v.localUV[1] *= renderScaleY_;
                }
            }
        }
    }
    backend_->renderBatch(vertices_);
    vertices_.clear();
    sceneLitStartIdx_ = 0;
}

void BatchRenderer2D::applyBackdropBlur(float radius, float dimFactor) {
    flush();
    if (backend_) {
        backend_->applyBackdropBlur(radius, dimFactor);
    }
}

void BatchRenderer2D::pushScissor(float x, float y, float w, float h) {
    flush();
    if (uiAnimActive_) {
        x = uiAnimPivotX_ + (x - uiAnimPivotX_) * uiAnimScale_ + uiAnimOffsetX_;
        y = uiAnimPivotY_ + (y - uiAnimPivotY_) * uiAnimScale_ + uiAnimOffsetY_;
        w *= uiAnimScale_;
        h *= uiAnimScale_;
    }
    if (scissorStack_.empty()) {
        scissorStack_.push_back(Rect2D{x, y, w, h});
    } else {
        const auto& top = scissorStack_.back();
        float x0 = std::max(top.x, x);
        float y0 = std::max(top.y, y);
        float x1 = std::min(top.x + top.w, x + w);
        float y1 = std::min(top.y + top.h, y + h);
        scissorStack_.push_back(Rect2D{x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)});
    }
    if (backend_) {
        const auto& s = scissorStack_.back();
        backend_->setScissorRect(s.x * renderScaleX_, s.y * renderScaleY_, s.w * renderScaleX_, s.h * renderScaleY_);
    }
}

void BatchRenderer2D::popScissor() noexcept {
    flush();
    if (!scissorStack_.empty()) {
        scissorStack_.pop_back();
    }
    if (backend_) {
        if (scissorStack_.empty()) {
            backend_->clearScissorRect();
        } else {
            const auto& s = scissorStack_.back();
            backend_->setScissorRect(s.x * renderScaleX_, s.y * renderScaleY_, s.w * renderScaleX_, s.h * renderScaleY_);
        }
    }
}

// ----------------------------------------------------------------------------
// ScissorScope RAII Implementation
// ----------------------------------------------------------------------------
ScissorScope::ScissorScope(BatchRenderer2D* renderer, float x, float y, float w, float h)
    : renderer_(renderer) {
    if (renderer_) {
        renderer_->pushScissor(x, y, w, h);
    }
}

ScissorScope::ScissorScope(BatchRenderer2D* renderer, const Rect2D& r)
    : ScissorScope(renderer, r.x, r.y, r.w, r.h) {}

ScissorScope::ScissorScope(BatchRenderer2D& renderer, float x, float y, float w, float h)
    : ScissorScope(&renderer, x, y, w, h) {}

ScissorScope::ScissorScope(BatchRenderer2D& renderer, const Rect2D& r)
    : ScissorScope(&renderer, r.x, r.y, r.w, r.h) {}

ScissorScope::~ScissorScope() {
    reset();
}

ScissorScope::ScissorScope(ScissorScope&& other) noexcept
    : renderer_(other.renderer_) {
    other.renderer_ = nullptr;
}

ScissorScope& ScissorScope::operator=(ScissorScope&& other) noexcept {
    if (this != &other) {
        reset();
        renderer_ = other.renderer_;
        other.renderer_ = nullptr;
    }
    return *this;
}

void ScissorScope::reset() noexcept {
    if (renderer_) {
        renderer_->popScissor();
        renderer_ = nullptr;
    }
}

ScissorScope BatchRenderer2D::makeScissorScope(float x, float y, float w, float h) {
    return ScissorScope(this, x, y, w, h);
}

ScissorScope BatchRenderer2D::makeScissorScope(const Rect2D& r) {
    return ScissorScope(this, r);
}

// ----------------------------------------------------------------------------
// ScopedAntiAliasing RAII Implementation
// ----------------------------------------------------------------------------
ScopedAntiAliasing::ScopedAntiAliasing(BatchRenderer2D* renderer, int tempMode)
    : renderer_(renderer), previousMode_(renderer ? renderer->getAntiAliasingMode() : 2) {
    if (renderer_ && renderer_->getAntiAliasingMode() != tempMode) {
        renderer_->setAntiAliasingMode(tempMode);
    }
}

ScopedAntiAliasing::ScopedAntiAliasing(BatchRenderer2D& renderer, int tempMode)
    : ScopedAntiAliasing(&renderer, tempMode) {}

ScopedAntiAliasing::~ScopedAntiAliasing() {
    reset();
}

ScopedAntiAliasing::ScopedAntiAliasing(ScopedAntiAliasing&& other) noexcept
    : renderer_(other.renderer_), previousMode_(other.previousMode_) {
    other.renderer_ = nullptr;
}

ScopedAntiAliasing& ScopedAntiAliasing::operator=(ScopedAntiAliasing&& other) noexcept {
    if (this != &other) {
        reset();
        renderer_ = other.renderer_;
        previousMode_ = other.previousMode_;
        other.renderer_ = nullptr;
    }
    return *this;
}

void ScopedAntiAliasing::reset() noexcept {
    if (renderer_) {
        if (renderer_->getAntiAliasingMode() != previousMode_) {
            renderer_->setAntiAliasingMode(previousMode_);
        }
        renderer_ = nullptr;
    }
}

ScopedAntiAliasing BatchRenderer2D::makeAntiAliasingScope(int tempMode) {
    return ScopedAntiAliasing(this, tempMode);
}

// ----------------------------------------------------------------------------
// Static Chrome Offscreen Texture (FBO) Caching
// ----------------------------------------------------------------------------
void BatchRenderer2D::invalidateChromeCache() noexcept {
    chromeCacheValid_ = false;
    inChromeRecording_ = false;
}

bool BatchRenderer2D::beginChromeRecording() {
    if (!chromeCacheEnabled_) return false;
    // GPU backends do not implement CPU framebuffer snapshots; skip recording to avoid 2 redundant flushes/frame
    if (backend_ && isGpuBackend(getBackendType())) return false;
    flush();
    inChromeRecording_ = true;
    return true;
}

void BatchRenderer2D::endChromeRecording() {
    if (!inChromeRecording_) return;
    flush();
    inChromeRecording_ = false;

    if (backend_) {
        backend_->snapshotFramebuffer(chromeCachePixels_, chromeCacheWidth_, chromeCacheHeight_);
        if (!chromeCachePixels_.empty() && chromeCacheWidth_ > 0 && chromeCacheHeight_ > 0) {
            chromeCacheValid_ = true;
        } else {
            chromeCacheValid_ = false;
        }
    } else {
        // Headless testing when no hardware/software backend is attached
        chromeCacheWidth_ = static_cast<uint32_t>(currentWidth_);
        chromeCacheHeight_ = static_cast<uint32_t>(currentHeight_);
        if (chromeCacheWidth_ > 0 && chromeCacheHeight_ > 0) {
            chromeCachePixels_.assign(static_cast<size_t>(chromeCacheWidth_) * chromeCacheHeight_, 0xFF14171E);
            chromeCacheValid_ = true;
        }
    }
}

void BatchRenderer2D::drawCachedChrome(float opacity) {
    if (!chromeCacheValid_ || !chromeCacheEnabled_ || chromeCachePixels_.empty()) return;

    if (backend_) {
        backend_->restoreFramebuffer(chromeCachePixels_.data(), chromeCacheWidth_, chromeCacheHeight_, opacity);
    }
    chromeDrawCallsAvoided_++;
}

void BatchRenderer2D::drawCachedChromeRegion(float dstX, float dstY, float srcX, float srcY, float w, float h, float opacity) {
    if (!chromeCacheValid_ || !chromeCacheEnabled_ || chromeCachePixels_.empty()) return;

    if (backend_) {
        backend_->restoreFramebufferRegion(chromeCachePixels_.data(), chromeCacheWidth_, chromeCacheHeight_,
                                           dstX, dstY, srcX, srcY, w, h, opacity);
    }
    chromeDrawCallsAvoided_++;
}

// ----------------------------------------------------------------------------
// Primitive Tessellation
// ----------------------------------------------------------------------------
void BatchRenderer2D::drawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, float r, float g, float b, float a) {
    uint32_t col = packColor(r, g, b, a);
    applyTransform(x0, y0);
    applyTransform(x1, y1);
    applyTransform(x2, y2);
    vertices_.push_back({x0, y0, 0.0f, 0.0f, col, 0, {0, 0}});
    vertices_.push_back({x1, y1, 0.0f, 0.0f, col, 0, {0, 0}});
    vertices_.push_back({x2, y2, 0.0f, 0.0f, col, 0, {0, 0}});
}

void BatchRenderer2D::drawTriangleTextured(float x0, float y0, float u0, float v0,
                                          float x1, float y1, float u1, float v1,
                                          float x2, float y2, float u2, float v2,
                                          float r, float g, float b, float a) {
    uint32_t col = packColor(r, g, b, a);
    applyTransform(x0, y0);
    applyTransform(x1, y1);
    applyTransform(x2, y2);
    vertices_.push_back({x0, y0, u0, v0, col, VertexMode::RgbaTexture, {0.0f, 0.0f}});
    vertices_.push_back({x1, y1, u1, v1, col, VertexMode::RgbaTexture, {0.0f, 0.0f}});
    vertices_.push_back({x2, y2, u2, v2, col, VertexMode::RgbaTexture, {0.0f, 0.0f}});
}

void BatchRenderer2D::drawTexturedPolygon(const Point2D* points, const Point2D* uvs, size_t count,
                                         float r, float g, float b, float a,
                                         float scratchDistortion,
                                         float conditioningParam,
                                         const Point2D* localUVs,
                                         float rainExposureSec,
                                         float rainSlipX,
                                         float rainSlipY) {
    if (!points || !uvs || count < 3) return;
    uint32_t col = packColor(r, g, b, a);
    const float remDry = std::clamp(12.0f - rainExposureSec, 0.0f, 12.0f);
    const float packedPad0 = std::clamp(scratchDistortion, 0.0f, 0.05f) + std::floor(remDry * 100.0f + 0.5f);
    float packedPad1 = conditioningParam;
    if (std::abs(rainSlipX) > 0.0005f || std::abs(rainSlipY) > 0.0005f) {
        const long condInt = std::clamp(std::lround(conditioningParam), 0l, 99l);
        const long sx = std::clamp(std::lround((std::clamp(rainSlipX, -0.5f, 0.5f) + 0.5f) * 399.0f), 0l, 399l);
        const long sy = std::clamp(std::lround((std::clamp(rainSlipY, -0.5f, 0.5f) + 0.5f) * 399.0f), 0l, 399l);
        packedPad1 = static_cast<float>(100l + condInt + 100l * (sx + 400l * sy));
    }
    auto makeVert = [&](size_t i) -> Vertex2D {
        float px = points[i].x;
        float py = points[i].y;
        applyTransform(px, py);
        Vertex2D vert{};
        vert.x = px;
        vert.y = py;
        vert.u = uvs[i].x;
        vert.v = uvs[i].y;
        vert.color = col;
        vert.mode = VertexMode::RgbaTexture | (pixelArtCards_ ? 64u : 0u);
        vert.pad[0] = packedPad0;
        vert.pad[1] = packedPad1;
        if (localUVs) {
            vert.localUV[0] = localUVs[i].x;
            vert.localUV[1] = localUVs[i].y;
        } else {
            vert.localUV[0] = uvs[i].x;
            vert.localUV[1] = uvs[i].y;
        }
        return vert;
    };
    const Vertex2D v0 = makeVert(0);
    Vertex2D vPrev = makeVert(1);
    vertices_.reserve(vertices_.size() + (count - 2) * 3);
    for (size_t i = 2; i < count; ++i) {
        const Vertex2D vCur = makeVert(i);
        vertices_.push_back(v0);
        vertices_.push_back(vPrev);
        vertices_.push_back(vCur);
        vPrev = vCur;
    }
}

void BatchRenderer2D::drawConvexPolygon(const Point2D* points, size_t count, float r, float g, float b, float a) {
    if (!points || count < 3) return;
    if (isGpuBackend(getBackendType())) {
        const uint32_t col = packColor(r, g, b, a);
        auto makeVert = [&](size_t i) -> Vertex2D {
            float px = points[i].x;
            float py = points[i].y;
            applyTransform(px, py);
            return Vertex2D{px, py, 0.0f, 0.0f, col, 0, {0.0f, 0.0f}};
        };
        const Vertex2D v0 = makeVert(0);
        Vertex2D vPrev = makeVert(1);
        vertices_.reserve(vertices_.size() + (count - 2) * 3);
        for (size_t i = 2; i < count; ++i) {
            const Vertex2D vCur = makeVert(i);
            vertices_.push_back(v0);
            vertices_.push_back(vPrev);
            vertices_.push_back(vCur);
            vPrev = vCur;
        }
        return;
    }
    flush();
    if (backend_) {
        uint32_t col = packColor(r, g, b, a);
        if (transformActive_ || renderScaleX_ != 1.0f || renderScaleY_ != 1.0f) {
            std::vector<Point2D> xf(count);
            for (size_t i = 0; i < count; ++i) {
                xf[i] = points[i];
                applyTransform(xf[i].x, xf[i].y);
            }
            backend_->renderConvexPolygon(xf.data(), count, col, col, Point2D{0.0f, 0.0f}, Point2D{0.0f, 0.0f});
        } else {
            backend_->renderConvexPolygon(points, count, col, col, Point2D{0.0f, 0.0f}, Point2D{0.0f, 0.0f});
        }
    }
}

void BatchRenderer2D::drawConvexPolygonGradient(const Point2D* points, size_t count,
                                               float r0, float g0, float b0,
                                               float r1, float g1, float b1,
                                               Point2D gradP0, Point2D gradP1,
                                               float a) {
    if (!points || count < 3) return;
    if (isGpuBackend(getBackendType())) {
        const float dx = gradP1.x - gradP0.x;
        const float dy = gradP1.y - gradP0.y;
        const float lenSq = dx * dx + dy * dy;
        auto makeVert = [&](size_t i) -> Vertex2D {
            float t = 0.0f;
            if (lenSq > 1e-6f) {
                t = std::clamp(((points[i].x - gradP0.x) * dx + (points[i].y - gradP0.y) * dy) / lenSq, 0.0f, 1.0f);
            }
            const uint32_t col = packColor(
                r0 + (r1 - r0) * t,
                g0 + (g1 - g0) * t,
                b0 + (b1 - b0) * t,
                a
            );
            float px = points[i].x;
            float py = points[i].y;
            applyTransform(px, py);
            return Vertex2D{px, py, 0.0f, 0.0f, col, 0, {0.0f, 0.0f}};
        };
        const Vertex2D v0 = makeVert(0);
        Vertex2D vPrev = makeVert(1);
        vertices_.reserve(vertices_.size() + (count - 2) * 3);
        for (size_t i = 2; i < count; ++i) {
            const Vertex2D vCur = makeVert(i);
            vertices_.push_back(v0);
            vertices_.push_back(vPrev);
            vertices_.push_back(vCur);
            vPrev = vCur;
        }
        return;
    }
    flush();
    if (backend_) {
        uint32_t col0 = packColor(r0, g0, b0, a);
        uint32_t col1 = packColor(r1, g1, b1, a);
        Point2D gp0 = gradP0;
        Point2D gp1 = gradP1;
        if (transformActive_ || renderScaleX_ != 1.0f || renderScaleY_ != 1.0f) {
            std::vector<Point2D> xf(count);
            for (size_t i = 0; i < count; ++i) {
                xf[i] = points[i];
                applyTransform(xf[i].x, xf[i].y);
            }
            applyTransform(gp0.x, gp0.y);
            applyTransform(gp1.x, gp1.y);
            backend_->renderConvexPolygon(xf.data(), count, col0, col1, gp0, gp1);
        } else {
            backend_->renderConvexPolygon(points, count, col0, col1, gp0, gp1);
        }
    }
}

void BatchRenderer2D::drawTexturedConvexPolygon(
    const Point2D* inputPts, size_t count,
    const uint8_t* rgba, int imgW, int imgH,
    Point2D p0, Point2D p1, Point2D p2, Point2D p3,
    float w0, float w1, float w2, float w3,
    float lightShade
) {
    if (!inputPts || count < 3 || !rgba || imgW <= 0 || imgH <= 0) return;
    flush();
    if (backend_) {
        backend_->renderTexturedConvexPolygon(inputPts, count, rgba, imgW, imgH,
                                              p0, p1, p2, p3, w0, w1, w2, w3, lightShade);
    }
}

void BatchRenderer2D::drawTexturedConvexPolygon(
    const Point2D* inputPts, size_t count,
    const uint32_t* argb32, int imgW, int imgH,
    Point2D p0, Point2D p1, Point2D p2, Point2D p3,
    float w0, float w1, float w2, float w3,
    float lightShade
) {
    if (!inputPts || count < 3 || !argb32 || imgW <= 0 || imgH <= 0) return;
    flush();
    if (backend_) {
        backend_->renderTexturedConvexPolygonARGB(inputPts, count, argb32, imgW, imgH,
                                                  p0, p1, p2, p3, w0, w1, w2, w3, lightShade);
    }
}

void BatchRenderer2D::drawTexturedRoundedRect(
    float x, float y, float w, float h, float radius,
    const uint32_t* argb32, int imgW, int imgH,
    float opacity
) {
    if (!argb32 || imgW <= 0 || imgH <= 0 || w <= 0.0f || h <= 0.0f) return;
    flush();
    if (backend_) {
        backend_->renderTexturedRoundedRect(x, y, w, h, radius, argb32, imgW, imgH, opacity);
    }
}

void BatchRenderer2D::updateRgbaTexture(int x, int y, int w, int h, const uint8_t* data, int atlasW, int atlasH) {
    if (backend_) {
        backend_->updateRgbaTexture(x, y, w, h, data, atlasW, atlasH);
    }
}

void BatchRenderer2D::drawQuadTextured3D(
    float x0, float y0, float u0, float v0,
    float x1, float y1, float u1, float v1,
    float x2, float y2, float u2, float v2,
    float x3, float y3, float u3, float v3,
    float r, float g, float b, float a
) {
    uint32_t col = packColor(r, g, b, a);
    Vertex2D q0{};
    q0.x = x0; q0.y = y0; q0.u = u0; q0.v = v0; q0.color = col; q0.mode = VertexMode::RgbaTexture;
    Vertex2D q1{};
    q1.x = x1; q1.y = y1; q1.u = u1; q1.v = v1; q1.color = col; q1.mode = VertexMode::RgbaTexture;
    Vertex2D q2{};
    q2.x = x2; q2.y = y2; q2.u = u2; q2.v = v2; q2.color = col; q2.mode = VertexMode::RgbaTexture;
    Vertex2D q3{};
    q3.x = x3; q3.y = y3; q3.u = u3; q3.v = v3; q3.color = col; q3.mode = VertexMode::RgbaTexture;

    applyTransform(q0.x, q0.y);
    applyTransform(q1.x, q1.y);
    applyTransform(q2.x, q2.y);
    applyTransform(q3.x, q3.y);

    vertices_.push_back(q0);
    vertices_.push_back(q1);
    vertices_.push_back(q2);

    vertices_.push_back(q0);
    vertices_.push_back(q2);
    vertices_.push_back(q3);
}

void BatchRenderer2D::drawTexturedRoundedRectGpu(
    float x, float y, float w, float h, float radius,
    float u0, float v0, float u1, float v1,
    float r, float g, float b, float a,
    float scratchDistortion,
    float conditioningParam,
    float rainExposureSec,
    float rainSlipX,
    float rainSlipY
) {
    if (w <= 0.0f || h <= 0.0f) return;
    uint32_t col = packColor(r, g, b, a);
    const float remDry = std::clamp(12.0f - rainExposureSec, 0.0f, 12.0f);
    const float packedPad0 = std::clamp(scratchDistortion, 0.0f, 0.05f) + std::floor(remDry * 100.0f + 0.5f);
    float packedPad1 = conditioningParam;
    if (std::abs(rainSlipX) > 0.0005f || std::abs(rainSlipY) > 0.0005f) {
        const long condInt = std::clamp(std::lround(conditioningParam), 0l, 99l);
        const long sx = std::clamp(std::lround((std::clamp(rainSlipX, -0.5f, 0.5f) + 0.5f) * 399.0f), 0l, 399l);
        const long sy = std::clamp(std::lround((std::clamp(rainSlipY, -0.5f, 0.5f) + 0.5f) * 399.0f), 0l, 399l);
        packedPad1 = static_cast<float>(100l + condInt + 100l * (sx + 400l * sy));
    }

    // Emit a single 2-triangle quad expanded by a 1.5px AA skirt and let the fragment shader
    // evaluate an exact analytical rounded-box SDF with subpixel fwidth AA at any rotation/zoom.
    const float rad = std::clamp(radius, 0.0f, std::min(w, h) * 0.5f);
    const uint32_t rNorm8 = static_cast<uint32_t>(std::clamp(std::lround((rad / w) * 510.0f), 0l, 255l));
    const uint32_t aspect8 = static_cast<uint32_t>(std::clamp(std::lround((h / w) * 64.0f), 16l, 255l));
    const uint32_t hSeed = static_cast<uint32_t>(std::lround(u0 * 131.0f + v0 * 257.0f)) * 73u + 19u;
    const uint32_t seed8 = hSeed & 255u;
    const uint32_t cardMode = VertexMode::RgbaTexture | 32u | (pixelArtCards_ ? 64u : 0u) | (rNorm8 << 8u) | (aspect8 << 16u) | (seed8 << 24u);

    constexpr float kSkirtPx = 1.5f;
    const float padU = kSkirtPx / w;
    const float padV = kSkirtPx / h;

    const float px[4] = { x - kSkirtPx, x + w + kSkirtPx, x + w + kSkirtPx, x - kSkirtPx };
    const float py[4] = { y - kSkirtPx, y - kSkirtPx,     y + h + kSkirtPx, y + h + kSkirtPx };
    const float lu[4] = { -padU, 1.0f + padU, 1.0f + padU, -padU };
    const float lv[4] = { -padV, -padV,       1.0f + padV, 1.0f + padV };
    const float tu[4] = { u0, u1, u1, u0 };
    const float tv[4] = { v0, v0, v1, v1 };

    Vertex2D v[4];
    for (int i = 0; i < 4; ++i) {
        v[i].x = px[i];
        v[i].y = py[i];
        applyTransform(v[i].x, v[i].y);
        v[i].u = tu[i];
        v[i].v = tv[i];
        v[i].color = col;
        v[i].mode = cardMode;
        v[i].pad[0] = packedPad0;
        v[i].pad[1] = packedPad1;
        v[i].localUV[0] = lu[i];
        v[i].localUV[1] = lv[i];
    }

    vertices_.push_back(v[0]);
    vertices_.push_back(v[1]);
    vertices_.push_back(v[2]);
    vertices_.push_back(v[0]);
    vertices_.push_back(v[2]);
    vertices_.push_back(v[3]);
}

void BatchRenderer2D::drawRect(float x, float y, float w, float h, float r, float g, float b, float a) {
    uint32_t col = packColor(r, g, b, a);
    Vertex2D v0{x, y, 0.0f, 0.0f, col, 0, {0, 0}};
    Vertex2D v1{x + w, y, 0.0f, 0.0f, col, 0, {0, 0}};
    Vertex2D v2{x + w, y + h, 0.0f, 0.0f, col, 0, {0, 0}};
    Vertex2D v3{x, y + h, 0.0f, 0.0f, col, 0, {0, 0}};
    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    // Triangle 1
    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);

    // Triangle 2
    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawRectGradient(float x, float y, float w, float h,
                                       float r0, float g0, float b0,
                                       float r1, float g1, float b1, float a) {
    uint32_t col0 = packColor(r0, g0, b0, a);
    uint32_t col1 = packColor(r1, g1, b1, a);

    Vertex2D v0{x, y, 0.0f, 0.0f, col0, 0, {0, 0}};
    Vertex2D v1{x + w, y, 0.0f, 0.0f, col0, 0, {0, 0}};
    Vertex2D v2{x + w, y + h, 0.0f, 0.0f, col1, 0, {0, 0}};
    Vertex2D v3{x, y + h, 0.0f, 0.0f, col1, 0, {0, 0}};
    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);

    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawRectOutline(float x, float y, float w, float h,
                                      float r, float g, float b, float a, float lineWidth) {
    float lw = std::max(0.5f, lineWidth);
    // Top border
    drawRect(x, y, w, lw, r, g, b, a);
    // Bottom border
    drawRect(x, y + h - lw, w, lw, r, g, b, a);
    // Left border
    drawRect(x, y + lw, lw, std::max(0.0f, h - 2.0f * lw), r, g, b, a);
    // Right border
    drawRect(x + w - lw, y + lw, lw, std::max(0.0f, h - 2.0f * lw), r, g, b, a);
}

void BatchRenderer2D::drawRoundedRect(float x, float y, float w, float h, float radius,
                                      float r, float g, float b, float a, int /*cornerSegments*/) {
    if (w <= 0.0f || h <= 0.0f) return;
    float rad = std::min(radius, std::min(w, h) * 0.5f);
    if (rad <= 0.5f) {
        drawRect(x, y, w, h, r, g, b, a);
        return;
    }

    float halfW = w * 0.5f;
    float halfH = h * 0.5f;
    const bool gpuAa = isGpuBackend(getBackendType());
    const float sk = gpuAa ? 1.0f : 0.0f;
    const float vFlag = gpuAa ? 0.25f : 0.0f;

    uint32_t col = packColor(r, g, b, a);
    Vertex2D v0{x - sk,     y - sk,     rad, vFlag, col, 2, {-(halfW + sk), -(halfH + sk)}};
    Vertex2D v1{x + w + sk, y - sk,     rad, vFlag, col, 2, { (halfW + sk), -(halfH + sk)}};
    Vertex2D v2{x + w + sk, y + h + sk, rad, vFlag, col, 2, { (halfW + sk),  (halfH + sk)}};
    Vertex2D v3{x - sk,     y + h + sk, rad, vFlag, col, 2, {-(halfW + sk),  (halfH + sk)}};

    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);

    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawRoundedRectGradient(float x, float y, float w, float h, float radius,
                                              float r0, float g0, float b0,
                                              float r1, float g1, float b1, float a, int /*cornerSegments*/) {
    if (w <= 0.0f || h <= 0.0f) return;
    float rad = std::min(radius, std::min(w, h) * 0.5f);
    if (rad <= 0.5f) {
        drawRectGradient(x, y, w, h, r0, g0, b0, r1, g1, b1, a);
        return;
    }

    float halfW = w * 0.5f;
    float halfH = h * 0.5f;
    const bool gpuAa = isGpuBackend(getBackendType());
    const float sk = gpuAa ? 1.0f : 0.0f;
    const float vFlag = gpuAa ? 0.25f : 0.0f;

    uint32_t col0 = packColor(r0, g0, b0, a);
    uint32_t col1 = packColor(r1, g1, b1, a);

    Vertex2D v0{x - sk,     y - sk,     rad, vFlag, col0, 2, {-(halfW + sk), -(halfH + sk)}};
    Vertex2D v1{x + w + sk, y - sk,     rad, vFlag, col0, 2, { (halfW + sk), -(halfH + sk)}};
    Vertex2D v2{x + w + sk, y + h + sk, rad, vFlag, col1, 2, { (halfW + sk),  (halfH + sk)}};
    Vertex2D v3{x - sk,     y + h + sk, rad, vFlag, col1, 2, {-(halfW + sk),  (halfH + sk)}};

    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);

    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawRoundedRectOutline(float x, float y, float w, float h, float radius,
                                             float r, float g, float b, float a,
                                             float lineWidth, int cornerSegments) {
    if (w <= 0.0f || h <= 0.0f) return;
    float rad = std::min(radius, std::min(w, h) * 0.5f);
    float lw = std::max(0.5f, lineWidth);
    if (rad <= 0.5f) {
        drawRectOutline(x, y, w, h, r, g, b, a, lw);
        return;
    }

    if (isGpuBackend(getBackendType())) {
        // Single 2-triangle analytical SDF outline quad with 1px outer AA skirt
        float halfW = w * 0.5f;
        float halfH = h * 0.5f;
        constexpr float sk = 1.0f;
        uint32_t col = packColor(r, g, b, a);
        Vertex2D v0{x - sk,     y - sk,     rad, -lw, col, 2, {-(halfW + sk), -(halfH + sk)}};
        Vertex2D v1{x + w + sk, y - sk,     rad, -lw, col, 2, { (halfW + sk), -(halfH + sk)}};
        Vertex2D v2{x + w + sk, y + h + sk, rad, -lw, col, 2, { (halfW + sk),  (halfH + sk)}};
        Vertex2D v3{x - sk,     y + h + sk, rad, -lw, col, 2, {-(halfW + sk),  (halfH + sk)}};
        applyTransform(v0.x, v0.y);
        applyTransform(v1.x, v1.y);
        applyTransform(v2.x, v2.y);
        applyTransform(v3.x, v3.y);
        vertices_.push_back(v0); vertices_.push_back(v1); vertices_.push_back(v2);
        vertices_.push_back(v0); vertices_.push_back(v2); vertices_.push_back(v3);
        return;
    }

    uint32_t col = packColor(r, g, b, a);
    int segs = std::clamp(cornerSegments, 2, 32);

    // 4 Straight edge borders
    // Top border
    drawRect(x + rad, y, std::max(0.0f, w - 2.0f * rad), lw, r, g, b, a);
    // Bottom border
    drawRect(x + rad, y + h - lw, std::max(0.0f, w - 2.0f * rad), lw, r, g, b, a);
    // Left border
    drawRect(x, y + rad, lw, std::max(0.0f, h - 2.0f * rad), r, g, b, a);
    // Right border
    drawRect(x + w - lw, y + rad, lw, std::max(0.0f, h - 2.0f * rad), r, g, b, a);

    // 4 Curved corner strips
    constexpr float kHalfPi = 1.57079632679f;
    struct CornerDef { float cx, cy, startAngle; };
    const CornerDef corners[4] = {
        {x + w - rad, y + rad,         0.0f * kHalfPi},
        {x + rad,     y + rad,         1.0f * kHalfPi},
        {x + rad,     y + h - rad,     2.0f * kHalfPi},
        {x + w - rad, y + h - rad,     3.0f * kHalfPi}
    };
    const float angleStep = kHalfPi / static_cast<float>(segs);
    float rOut = rad;
    float rIn = std::max(0.0f, rad - lw);

    for (int c = 0; c < 4; ++c) {
        for (int s = 0; s < segs; ++s) {
            float a0 = corners[c].startAngle + static_cast<float>(s) * angleStep;
            float a1 = corners[c].startAngle + static_cast<float>(s + 1) * angleStep;
            float c0 = std::cos(a0), s0 = std::sin(a0);
            float c1 = std::cos(a1), s1 = std::sin(a1);

            Vertex2D v0{corners[c].cx + rIn * c0,  corners[c].cy - rIn * s0,  0.0f, 0.0f, col, 0, {0, 0}};
            Vertex2D v1{corners[c].cx + rOut * c0, corners[c].cy - rOut * s0, 0.0f, 0.0f, col, 0, {0, 0}};
            Vertex2D v2{corners[c].cx + rOut * c1, corners[c].cy - rOut * s1, 0.0f, 0.0f, col, 0, {0, 0}};
            Vertex2D v3{corners[c].cx + rIn * c1,  corners[c].cy - rIn * s1,  0.0f, 0.0f, col, 0, {0, 0}};

            applyTransform(v0.x, v0.y);
            applyTransform(v1.x, v1.y);
            applyTransform(v2.x, v2.y);
            applyTransform(v3.x, v3.y);

            vertices_.push_back(v0); vertices_.push_back(v1); vertices_.push_back(v2);
            vertices_.push_back(v0); vertices_.push_back(v2); vertices_.push_back(v3);
        }
    }
}

void BatchRenderer2D::drawCircle(float cx, float cy, float radius, float r, float g, float b, float a, int /*segments*/) {
    if (radius <= 0.0f) return;
    drawRoundedRect(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, radius, r, g, b, a);
}

void BatchRenderer2D::drawCircleRadialGradient(float cx, float cy, float radius,
                                               float innerR, float innerG, float innerB, float innerA,
                                               float outerR, float outerG, float outerB, float outerA,
                                               float offX, float offY, int segments) {
    if (radius <= 0.0f) return;

    // 1. Draw solid anti-aliased base circle underneath using mode 2 analytical SDF.
    // This seals the silhouette and prevents underlying chassis/halo colors from bleeding through
    // internal mesh edges during 4x MSAA subpixel rasterization.
    drawCircle(cx, cy, radius, outerR, outerG, outerB, outerA);

    int segs = std::clamp(segments, 8, 128);
    uint32_t colInner = packColor(innerR, innerG, innerB, innerA);
    uint32_t colOuter = packColor(outerR, outerG, outerB, outerA);

    float fx = cx + offX;
    float fy = cy + offY;
    Vertex2D centerV{fx, fy, 0.0f, 0.0f, colInner, 5, {0, 0}};
    applyTransform(centerV.x, centerV.y);

    const float step = 6.28318530718f / static_cast<float>(segs);
    for (int i = 0; i < segs; ++i) {
        float theta0 = static_cast<float>(i) * step;
        float theta1 = static_cast<float>(i + 1) * step;

        Vertex2D p0{cx + radius * std::cos(theta0), cy + radius * std::sin(theta0), 0.0f, 0.0f, colOuter, 5, {0, 0}};
        Vertex2D p1{cx + radius * std::cos(theta1), cy + radius * std::sin(theta1), 0.0f, 0.0f, colOuter, 5, {0, 0}};
        applyTransform(p0.x, p0.y);
        applyTransform(p1.x, p1.y);

        vertices_.push_back(centerV);
        vertices_.push_back(p0);
        vertices_.push_back(p1);
    }
}

void BatchRenderer2D::drawCircleRadial3StopGradient(float cx, float cy, float radius,
                                                   float innerR, float innerG, float innerB, float innerA,
                                                   float midR, float midG, float midB, float midA,
                                                   float outerR, float outerG, float outerB, float outerA,
                                                   float offX, float offY, float midStop,
                                                   int segments) {
    if (radius <= 0.0f) return;

    // 1. Draw solid anti-aliased base circle underneath using mode 2 analytical SDF.
    // This seals the silhouette and prevents underlying chassis/halo colors from bleeding through
    // internal mesh edges during 4x MSAA subpixel rasterization.
    drawCircle(cx, cy, radius, midR, midG, midB, outerA);

    int segs = std::clamp(segments, 8, 128);
    float clampedMidStop = std::clamp(midStop, 0.05f, 0.95f);
    float midRad = radius * clampedMidStop;

    uint32_t colInner = packColor(innerR, innerG, innerB, innerA);
    uint32_t colMid = packColor(midR, midG, midB, midA);
    uint32_t colOuter = packColor(outerR, outerG, outerB, outerA);

    float fx = cx + offX;
    float fy = cy + offY;
    Vertex2D centerV{fx, fy, 0.0f, 0.0f, colInner, 5, {0, 0}};
    applyTransform(centerV.x, centerV.y);

    // Mid ring center interpolates smoothly from focal point towards circle center
    float midCx = fx + (cx - fx) * clampedMidStop;
    float midCy = fy + (cy - fy) * clampedMidStop;

    const float step = 6.28318530718f / static_cast<float>(segs);
    for (int i = 0; i < segs; ++i) {
        float theta0 = static_cast<float>(i) * step;
        float theta1 = static_cast<float>(i + 1) * step;

        float c0 = std::cos(theta0), s0 = std::sin(theta0);
        float c1 = std::cos(theta1), s1 = std::sin(theta1);

        Vertex2D m0{midCx + midRad * c0, midCy + midRad * s0, 0.0f, 0.0f, colMid, 5, {0, 0}};
        Vertex2D m1{midCx + midRad * c1, midCy + midRad * s1, 0.0f, 0.0f, colMid, 5, {0, 0}};
        applyTransform(m0.x, m0.y);
        applyTransform(m1.x, m1.y);

        Vertex2D p0{cx + radius * c0, cy + radius * s0, 0.0f, 0.0f, colOuter, 5, {0, 0}};
        Vertex2D p1{cx + radius * c1, cy + radius * s1, 0.0f, 0.0f, colOuter, 5, {0, 0}};
        applyTransform(p0.x, p0.y);
        applyTransform(p1.x, p1.y);

        // Inner fan (inner -> mid)
        vertices_.push_back(centerV);
        vertices_.push_back(m0);
        vertices_.push_back(m1);

        // Outer ring quad (mid -> outer)
        vertices_.push_back(m0);
        vertices_.push_back(p0);
        vertices_.push_back(p1);

        vertices_.push_back(m0);
        vertices_.push_back(p1);
        vertices_.push_back(m1);
    }
}

void BatchRenderer2D::drawCircleLinearGradient(float cx, float cy, float radius,
                                              float r0, float g0, float b0, float a0,
                                              float r1, float g1, float b1, float a1,
                                              float angleRad, int segments) {
    if (radius <= 0.0f) return;

    // 1. Draw solid anti-aliased base circle underneath using mode 2 analytical SDF
    drawCircle(cx, cy, radius, (r0 + r1) * 0.5f, (g0 + g1) * 0.5f, (b0 + b1) * 0.5f, (a0 + a1) * 0.5f);

    int segs = std::clamp(segments, 8, 128);

    float dx = std::cos(angleRad);
    float dy = std::sin(angleRad);

    uint32_t colCenter = packColor((r0 + r1) * 0.5f, (g0 + g1) * 0.5f, (b0 + b1) * 0.5f, (a0 + a1) * 0.5f);
    Vertex2D centerV{cx, cy, 0.0f, 0.0f, colCenter, 0, {0, 0}};
    applyTransform(centerV.x, centerV.y);

    const float step = 6.28318530718f / static_cast<float>(segs);
    for (int i = 0; i < segs; ++i) {
        float theta0 = static_cast<float>(i) * step;
        float theta1 = static_cast<float>(i + 1) * step;

        float c0 = std::cos(theta0), s0 = std::sin(theta0);
        float c1 = std::cos(theta1), s1 = std::sin(theta1);

        float t0 = std::clamp(0.5f + 0.5f * (c0 * dx + s0 * dy), 0.0f, 1.0f);
        float t1 = std::clamp(0.5f + 0.5f * (c1 * dx + s1 * dy), 0.0f, 1.0f);

        uint32_t col0 = packColor(r0 + (r1 - r0) * t0, g0 + (g1 - g0) * t0, b0 + (b1 - b0) * t0, a0 + (a1 - a0) * t0);
        uint32_t col1 = packColor(r0 + (r1 - r0) * t1, g0 + (g1 - g0) * t1, b0 + (b1 - b0) * t1, a0 + (a1 - a0) * t1);

        Vertex2D p0{cx + radius * c0, cy + radius * s0, 0.0f, 0.0f, col0, 0, {0, 0}};
        Vertex2D p1{cx + radius * c1, cy + radius * s1, 0.0f, 0.0f, col1, 0, {0, 0}};
        applyTransform(p0.x, p0.y);
        applyTransform(p1.x, p1.y);

        vertices_.push_back(centerV);
        vertices_.push_back(p0);
        vertices_.push_back(p1);
    }
}

void BatchRenderer2D::drawDeclinedScoopGradient(float cx, float cy, float capRadius,
                                               float currentAngle, float chordDistRatio,
                                               float crestR, float crestG, float crestB, float crestA,
                                               float midR, float midG, float midB, float midA,
                                               float rimR, float rimG, float rimB, float rimA,
                                               float midStop, int segments) {
    if (capRadius <= 0.0f) return;

    // chordDistRatio is typically -0.12f to -0.15f (chord is slightly behind the center)
    float clampedRatio = std::clamp(chordDistRatio, -0.95f, 0.95f);
    float chordDist = clampedRatio * capRadius;
    float thetaChord = std::acos(clampedRatio); // Half-angle of arc spanning the scoop

    float sinA = std::sin(currentAngle);
    float cosA = std::cos(currentAngle);

    // Forward direction towards pointer
    float dirX = sinA;
    float dirY = -cosA;
    // Transverse direction along chord
    float perpX = -cosA;
    float perpY = -sinA;

    int segs = std::clamp(segments, 8, 64);
    float dPhi = (2.0f * thetaChord) / static_cast<float>(segs);
    float clampedMid = std::clamp(midStop, 0.05f, 0.95f);

    uint32_t colCrest = packColor(crestR, crestG, crestB, crestA);
    uint32_t colMid = packColor(midR, midG, midB, midA);
    uint32_t colRim = packColor(rimR, rimG, rimB, rimA);

    for (int i = 0; i < segs; ++i) {
        float phi0 = -thetaChord + static_cast<float>(i) * dPhi;
        float phi1 = -thetaChord + static_cast<float>(i + 1) * dPhi;

        // Arc coordinates in local frame (u along dir, v along perp)
        float uArc0 = capRadius * std::cos(phi0);
        float vArc0 = capRadius * std::sin(phi0);

        float uArc1 = capRadius * std::cos(phi1);
        float vArc1 = capRadius * std::sin(phi1);

        // Chord points in local frame (u = chordDist, v matching arc)
        float uCh0 = chordDist;
        float vCh0 = vArc0;

        float uCh1 = chordDist;
        float vCh1 = vArc1;

        // Intermediate mid-stop points
        float uMid0 = uCh0 + clampedMid * (uArc0 - uCh0);
        float vMid0 = vCh0 + clampedMid * (vArc0 - vCh0);

        float uMid1 = uCh1 + clampedMid * (uArc1 - uCh1);
        float vMid1 = vCh1 + clampedMid * (vArc1 - vCh1);

        // Convert local (u, v) points to world coordinates (mode 5: zero internal seam bleed)
        Vertex2D c0{cx + uCh0 * dirX + vCh0 * perpX, cy + uCh0 * dirY + vCh0 * perpY, 0.0f, 0.0f, colCrest, 5, {0, 0}};
        Vertex2D c1{cx + uCh1 * dirX + vCh1 * perpX, cy + uCh1 * dirY + vCh1 * perpY, 0.0f, 0.0f, colCrest, 5, {0, 0}};

        Vertex2D m0{cx + uMid0 * dirX + vMid0 * perpX, cy + uMid0 * dirY + vMid0 * perpY, 0.0f, 0.0f, colMid, 5, {0, 0}};
        Vertex2D m1{cx + uMid1 * dirX + vMid1 * perpX, cy + uMid1 * dirY + vMid1 * perpY, 0.0f, 0.0f, colMid, 5, {0, 0}};

        Vertex2D a0{cx + uArc0 * dirX + vArc0 * perpX, cy + uArc0 * dirY + vArc0 * perpY, 0.0f, 0.0f, colRim, 5, {0, 0}};
        Vertex2D a1{cx + uArc1 * dirX + vArc1 * perpX, cy + uArc1 * dirY + vArc1 * perpY, 0.0f, 0.0f, colRim, 5, {0, 0}};

        applyTransform(c0.x, c0.y);
        applyTransform(c1.x, c1.y);
        applyTransform(m0.x, m0.y);
        applyTransform(m1.x, m1.y);
        applyTransform(a0.x, a0.y);
        applyTransform(a1.x, a1.y);

        // Inner quad (Crest -> Mid)
        vertices_.push_back(c0);
        vertices_.push_back(c1);
        vertices_.push_back(m1);

        vertices_.push_back(c0);
        vertices_.push_back(m1);
        vertices_.push_back(m0);

        // Outer quad (Mid -> Rim)
        vertices_.push_back(m0);
        vertices_.push_back(m1);
        vertices_.push_back(a1);

        vertices_.push_back(m0);
        vertices_.push_back(a1);
        vertices_.push_back(a0);
    }
}

void BatchRenderer2D::drawRgbaBitmap(float x, float y, float w, float h, const uint8_t* rgba, int imgW, int imgH, float opacity) {
    drawRgbaBitmapRegion(x, y, w, h, rgba, imgW, imgH, 0.0f, 0.0f, 1.0f, 1.0f, opacity);
}

void BatchRenderer2D::drawRgbaBitmapRegion(float x, float y, float w, float h, const uint8_t* rgba, int imgW, int imgH,
                                           float u0, float v0, float u1, float v1, float opacity) {
    if (!rgba || imgW <= 0 || imgH <= 0 || w <= 0.0f || h <= 0.0f || opacity <= 0.001f) return;
    flush();
    if (backend_) {
        float rx = x, ry = y, rw = w, rh = h;
        float effOpacity = opacity;
        if (cameraActive_) {
            rx = cameraViewCenterX_ + (x - cameraFocusX_) * cameraZoom_;
            ry = cameraViewCenterY_ + (y - cameraFocusY_) * cameraZoom_;
            rw = w * cameraZoom_;
            rh = h * cameraZoom_;
        }
        if (uiAnimActive_) {
            rx = uiAnimPivotX_ + (rx - uiAnimPivotX_) * uiAnimScale_ + uiAnimOffsetX_;
            ry = uiAnimPivotY_ + (ry - uiAnimPivotY_) * uiAnimScale_ + uiAnimOffsetY_;
            rw *= uiAnimScale_;
            rh *= uiAnimScale_;
            effOpacity *= uiAnimAlpha_;
        }
        backend_->renderRgbaRegion(rx * renderScaleX_, ry * renderScaleY_, rw * renderScaleX_, rh * renderScaleY_,
                                   rgba, imgW, imgH, u0, v0, u1, v1, effOpacity);
    }
}

void BatchRenderer2D::drawCachedVertices(const std::vector<Vertex2D>& vertices, float offsetX, float offsetY) {
    if (vertices.empty()) return;
    size_t oldSize = vertices_.size();
    vertices_.resize(oldSize + vertices.size());
    Vertex2D* dst = &vertices_[oldSize];
    const Vertex2D* src = vertices.data();
    for (size_t i = 0; i < vertices.size(); ++i) {
        dst[i] = src[i];
        dst[i].x += offsetX;
        dst[i].y += offsetY;
    }
}

void BatchRenderer2D::copyActiveVertices(std::vector<Vertex2D>& outVertices) const {
    outVertices = vertices_;
}

uint32_t BatchRenderer2D::createTexture(int width, int height, const uint8_t* rgbaPixels) {
    if (width <= 0 || height <= 0 || !rgbaPixels) return 0;
    uint32_t handle = nextTextureId_++;
    ImageTexture tex;
    tex.handle = handle;
    tex.width = width;
    tex.height = height;
    tex.channels = 4;
    size_t byteCount = static_cast<size_t>(width) * height * 4;
    tex.pixels.assign(rgbaPixels, rgbaPixels + byteCount);
    textures_[handle] = std::move(tex);
    return handle;
}

uint32_t BatchRenderer2D::createTextureFromMemory(const void* data, size_t len) {
    if (!data || len == 0) return 0;
    int w = 0, h = 0, comp = 0;
    stbi_uc* decoded = stbi_load_from_memory(static_cast<const stbi_uc*>(data), static_cast<int>(len), &w, &h, &comp, 4);
    if (!decoded || w <= 0 || h <= 0) {
        if (decoded) stbi_image_free(decoded);
        return 0;
    }
    uint32_t handle = createTexture(w, h, decoded);
    stbi_image_free(decoded);
    return handle;
}

uint32_t BatchRenderer2D::loadTextureFromUri(std::string_view uriOrPath) {
    if (uriOrPath.empty()) return 0;

    // 1. Try parsing as Data URI (e.g. data:image/png;base64,...)
    auto parsed = parseDataUri(uriOrPath);
    if (parsed && !parsed->data.empty()) {
        uint32_t handle = createTextureFromMemory(parsed->data.data(), parsed->data.size());
        if (handle > 0) return handle;
    }

    // 2. Try raw base64 decode if it could be base64
    auto rawBytes = base64Decode(uriOrPath);
    if (!rawBytes.empty()) {
        uint32_t handle = createTextureFromMemory(rawBytes.data(), rawBytes.size());
        if (handle > 0) return handle;
    }

    // 3. Fallback: try reading as local file
    std::ifstream file(std::string(uriOrPath), std::ios::binary);
    if (file.is_open()) {
        std::vector<uint8_t> fileBytes((std::istreambuf_iterator<char>(file)),
                                       std::istreambuf_iterator<char>());
        if (!fileBytes.empty()) {
            return createTextureFromMemory(fileBytes.data(), fileBytes.size());
        }
    }

    return 0;
}

bool BatchRenderer2D::destroyTexture(uint32_t handle) {
    auto it = textures_.find(handle);
    if (it != textures_.end()) {
        textures_.erase(it);
        return true;
    }
    return false;
}

bool BatchRenderer2D::hasTexture(uint32_t handle) const noexcept {
    return textures_.find(handle) != textures_.end();
}

BatchRenderer2D::TextureInfo BatchRenderer2D::getTextureInfo(uint32_t handle) const noexcept {
    auto it = textures_.find(handle);
    if (it != textures_.end()) {
        return TextureInfo{it->second.handle, it->second.width, it->second.height, it->second.channels, true};
    }
    return TextureInfo{0, 0, 0, 0, false};
}

const uint8_t* BatchRenderer2D::getTexturePixels(uint32_t handle) const noexcept {
    auto it = textures_.find(handle);
    return (it != textures_.end() && !it->second.pixels.empty()) ? it->second.pixels.data() : nullptr;
}

void BatchRenderer2D::drawTexturedQuad(uint32_t textureHandle, float x, float y, float w, float h,
                                       float u0, float v0, float u1, float v1,
                                       float opacity) {
    if (textureHandle == 0 || w <= 0.0f || h <= 0.0f || opacity <= 0.001f) return;
    auto it = textures_.find(textureHandle);
    if (it == textures_.end() || it->second.pixels.empty()) return;

    const auto& tex = it->second;
    drawRgbaBitmapRegion(x, y, w, h, tex.pixels.data(), tex.width, tex.height, u0, v0, u1, v1, opacity);
}

void BatchRenderer2D::drawFilmstripFrame(uint32_t textureHandle, float x, float y, float w, float h,
                                         int frameIndex, int totalFrames, bool isHorizontal,
                                         float opacity) {
    if (textureHandle == 0 || totalFrames <= 0) return;
    int clampedIndex = std::clamp(frameIndex, 0, totalFrames - 1);
    float step = 1.0f / static_cast<float>(totalFrames);

    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    if (isHorizontal) {
        u0 = static_cast<float>(clampedIndex) * step;
        u1 = u0 + step;
    } else {
        v0 = static_cast<float>(clampedIndex) * step;
        v1 = v0 + step;
    }

    drawTexturedQuad(textureHandle, x, y, w, h, u0, v0, u1, v1, opacity);
}

void BatchRenderer2D::drawCircleOutline(float cx, float cy, float radius,
                                        float r, float g, float b, float a,
                                        float lineWidth, int segments) {
    if (radius <= 0.0f || segments < 3) return;
    if (isGpuBackend(getBackendType())) {
        float lw = std::max(0.5f, lineWidth);
        float rOut = radius + lw * 0.5f;
        drawRoundedRectOutline(cx - rOut, cy - rOut, rOut * 2.0f, rOut * 2.0f, rOut, r, g, b, a, lw);
        return;
    }
    uint32_t col = packColor(r, g, b, a);
    float halfW = lineWidth * 0.5f;
    float rIn = std::max(0.0f, radius - halfW);
    float rOut = radius + halfW;
    const float step = 6.2831853f / static_cast<float>(segments);

    for (int i = 0; i < segments; ++i) {
        float theta0 = static_cast<float>(i) * step;
        float theta1 = static_cast<float>(i + 1) * step;

        float c0 = std::cos(theta0), s0 = std::sin(theta0);
        float c1 = std::cos(theta1), s1 = std::sin(theta1);

        Vertex2D v0{cx + rIn * c0, cy + rIn * s0, 0.0f, 0.0f, col, 0, {0, 0}};
        Vertex2D v1{cx + rOut * c0, cy + rOut * s0, 0.0f, 0.0f, col, 0, {0, 0}};
        Vertex2D v2{cx + rOut * c1, cy + rOut * s1, 0.0f, 0.0f, col, 0, {0, 0}};
        Vertex2D v3{cx + rIn * c1, cy + rIn * s1, 0.0f, 0.0f, col, 0, {0, 0}};

        vertices_.push_back(v0);
        vertices_.push_back(v1);
        vertices_.push_back(v2);

        vertices_.push_back(v0);
        vertices_.push_back(v2);
        vertices_.push_back(v3);
    }
}

void BatchRenderer2D::drawArc(float cx, float cy, float radius,
                              float startAngle, float endAngle,
                              float r, float g, float b, float a,
                              float lineWidth, int segments) {
    if (endAngle <= startAngle || radius <= 0.0f || segments < 2) return;
    uint32_t col = packColor(r, g, b, a);
    float halfW = lineWidth * 0.5f;
    float rIn = std::max(0.0f, radius - halfW);
    float rOut = radius + halfW;
    const float step = (endAngle - startAngle) / static_cast<float>(segments);

    for (int i = 0; i < segments; ++i) {
        float theta0 = startAngle + static_cast<float>(i) * step;
        float theta1 = startAngle + static_cast<float>(i + 1) * step;

        float x0_in = cx + rIn * std::sin(theta0), y0_in = cy - rIn * std::cos(theta0);
        float x0_out = cx + rOut * std::sin(theta0), y0_out = cy - rOut * std::cos(theta0);
        float x1_in = cx + rIn * std::sin(theta1), y1_in = cy - rIn * std::cos(theta1);
        float x1_out = cx + rOut * std::sin(theta1), y1_out = cy - rOut * std::cos(theta1);

        Vertex2D v0{x0_in, y0_in, 0.0f, 0.0f, col, 0, {0, 0}};
        Vertex2D v1{x0_out, y0_out, 0.0f, 0.0f, col, 0, {0, 0}};
        Vertex2D v2{x1_out, y1_out, 0.0f, 0.0f, col, 0, {0, 0}};
        Vertex2D v3{x1_in, y1_in, 0.0f, 0.0f, col, 0, {0, 0}};

        vertices_.push_back(v0);
        vertices_.push_back(v1);
        vertices_.push_back(v2);

        vertices_.push_back(v0);
        vertices_.push_back(v2);
        vertices_.push_back(v3);
    }
}

void BatchRenderer2D::drawLine(float x0, float y0, float x1, float y1,
                               float r, float g, float b, float a, float lineWidth) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0001f) return;

    float halfW = std::max(0.5f, lineWidth * 0.5f);
    float nx = (-dy / len) * halfW;
    float ny = (dx / len) * halfW;

    uint32_t col = packColor(r, g, b, a);
    Vertex2D v0{x0 + nx, y0 + ny, 0.0f, 0.0f, col, 0, {0, 0}};
    Vertex2D v1{x1 + nx, y1 + ny, 0.0f, 0.0f, col, 0, {0, 0}};
    Vertex2D v2{x1 - nx, y1 - ny, 0.0f, 0.0f, col, 0, {0, 0}};
    Vertex2D v3{x0 - nx, y0 - ny, 0.0f, 0.0f, col, 0, {0, 0}};
    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);

    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawCatenaryBezier(Point2D p0, Point2D cp0, Point2D cp1, Point2D p1,
                                         float r, float g, float b, float a, float lineWidth) {
    constexpr int SEGMENTS = 32;
    float prevX = p0.x;
    float prevY = p0.y;

    for (int i = 1; i <= SEGMENTS; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(SEGMENTS);
        float u = 1.0f - t;
        float tt = t * t;
        float uu = u * u;
        float uuu = uu * u;
        float ttt = tt * t;

        float currX = uuu * p0.x + 3.0f * uu * t * cp0.x + 3.0f * u * tt * cp1.x + ttt * p1.x;
        float currY = uuu * p0.y + 3.0f * uu * t * cp0.y + 3.0f * u * tt * cp1.y + ttt * p1.y;

        drawLine(prevX, prevY, currX, currY, r, g, b, a, lineWidth);
        prevX = currX;
        prevY = currY;
    }
}

void BatchRenderer2D::drawPath(const Point2D* points, size_t count, float lineWidth,
                               float r, float g, float b, float a, bool closed) {
    if (!points || count < 2 || lineWidth <= 0.0f || a <= 0.0f) return;
    float halfW = std::max(0.5f, lineWidth * 0.5f);
    uint32_t col = packColor(r, g, b, a);

    const size_t segCount = closed ? count : (count - 1);
    constexpr size_t STACK_LIMIT = 64;
    struct Vec2 { float x, y; };

    Vec2 stackNormals[STACK_LIMIT];
    std::vector<Vec2> heapNormals;
    Vec2* normals = stackNormals;
    if (segCount > STACK_LIMIT) {
        heapNormals.resize(segCount);
        normals = heapNormals.data();
    }

    for (size_t i = 0; i < segCount; ++i) {
        size_t nextIdx = (i + 1) % count;
        float dx = points[nextIdx].x - points[i].x;
        float dy = points[nextIdx].y - points[i].y;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len > 1e-4f) {
            normals[i] = { (-dy / len) * halfW, (dx / len) * halfW };
        } else {
            normals[i] = { 0.0f, halfW };
        }
    }

    Vec2 stackOffsets[STACK_LIMIT];
    std::vector<Vec2> heapOffsets;
    Vec2* offsets = stackOffsets;
    if (count > STACK_LIMIT) {
        heapOffsets.resize(count);
        offsets = heapOffsets.data();
    }

    for (size_t i = 0; i < count; ++i) {
        if (!closed && i == 0) {
            offsets[i] = normals[0];
        } else if (!closed && i == count - 1) {
            offsets[i] = normals[count - 2];
        } else {
            size_t prevSeg = (i == 0) ? (count - 1) : (i - 1);
            size_t nextSeg = i % segCount;
            float mx = 0.5f * (normals[prevSeg].x + normals[nextSeg].x);
            float my = 0.5f * (normals[prevSeg].y + normals[nextSeg].y);
            float mLenSq = mx * mx + my * my;
            if (mLenSq < 1e-4f) {
                offsets[i] = normals[prevSeg];
            } else {
                float s = (halfW * halfW) / mLenSq;
                s = std::min(s, 4.0f); // Miter limit clamp
                offsets[i] = { mx * s, my * s };
            }
        }
    }

    for (size_t i = 0; i < segCount; ++i) {
        size_t i0 = i;
        size_t i1 = (i + 1) % count;

        Vertex2D v0{ points[i0].x + offsets[i0].x, points[i0].y + offsets[i0].y, 0.0f, 0.0f, col, 0, {0, 0} };
        Vertex2D v1{ points[i1].x + offsets[i1].x, points[i1].y + offsets[i1].y, 0.0f, 0.0f, col, 0, {0, 0} };
        Vertex2D v2{ points[i1].x - offsets[i1].x, points[i1].y - offsets[i1].y, 0.0f, 0.0f, col, 0, {0, 0} };
        Vertex2D v3{ points[i0].x - offsets[i0].x, points[i0].y - offsets[i0].y, 0.0f, 0.0f, col, 0, {0, 0} };

        applyTransform(v0.x, v0.y);
        applyTransform(v1.x, v1.y);
        applyTransform(v2.x, v2.y);
        applyTransform(v3.x, v3.y);

        vertices_.push_back(v0);
        vertices_.push_back(v1);
        vertices_.push_back(v2);

        vertices_.push_back(v0);
        vertices_.push_back(v2);
        vertices_.push_back(v3);
    }
}

void BatchRenderer2D::drawPathGradient(const Point2D* points, size_t count, float lineWidth,
                                       float r0, float g0, float b0, float a0,
                                       float r1, float g1, float b1, float a1,
                                       bool closed, bool parametric) {
    if (!points || count < 2 || lineWidth <= 0.0f) return;
    float halfW = std::max(0.5f, lineWidth * 0.5f);

    constexpr size_t STACK_LIMIT = 64;
    uint32_t stackCols[STACK_LIMIT];
    std::vector<uint32_t> heapCols;
    uint32_t* cols = stackCols;
    if (count > STACK_LIMIT) {
        heapCols.resize(count);
        cols = heapCols.data();
    }

    if (parametric) {
        float totalLen = 0.0f;
        float stackLens[STACK_LIMIT];
        std::vector<float> heapLens;
        float* lens = stackLens;
        if (count > STACK_LIMIT) {
            heapLens.resize(count);
            lens = heapLens.data();
        }
        lens[0] = 0.0f;
        for (size_t i = 0; i + 1 < count; ++i) {
            float dx = points[i + 1].x - points[i].x;
            float dy = points[i + 1].y - points[i].y;
            totalLen += std::sqrt(dx * dx + dy * dy);
            lens[i + 1] = totalLen;
        }
        float invTotal = (totalLen > 1e-4f) ? (1.0f / totalLen) : 0.0f;
        for (size_t i = 0; i < count; ++i) {
            float t = std::clamp(lens[i] * invTotal, 0.0f, 1.0f);
            cols[i] = packColor(r0 + (r1 - r0) * t,
                                g0 + (g1 - g0) * t,
                                b0 + (b1 - b0) * t,
                                a0 + (a1 - a0) * t);
        }
    } else {
        // Vertical/spatial gradient matching background gradient
        float minY = points[0].y;
        float maxY = points[0].y;
        for (size_t i = 1; i < count; ++i) {
            minY = std::min(minY, points[i].y);
            maxY = std::max(maxY, points[i].y);
        }
        float invH = (maxY > minY + 1e-4f) ? (1.0f / (maxY - minY)) : 0.0f;
        for (size_t i = 0; i < count; ++i) {
            float t = std::clamp((points[i].y - minY) * invH, 0.0f, 1.0f);
            cols[i] = packColor(r0 + (r1 - r0) * t,
                                g0 + (g1 - g0) * t,
                                b0 + (b1 - b0) * t,
                                a0 + (a1 - a0) * t);
        }
    }

    const size_t segCount = closed ? count : (count - 1);
    struct Vec2 { float x, y; };

    Vec2 stackNormals[STACK_LIMIT];
    std::vector<Vec2> heapNormals;
    Vec2* normals = stackNormals;
    if (segCount > STACK_LIMIT) {
        heapNormals.resize(segCount);
        normals = heapNormals.data();
    }

    for (size_t i = 0; i < segCount; ++i) {
        size_t nextIdx = (i + 1) % count;
        float dx = points[nextIdx].x - points[i].x;
        float dy = points[nextIdx].y - points[i].y;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len > 1e-4f) {
            normals[i] = { (-dy / len) * halfW, (dx / len) * halfW };
        } else {
            normals[i] = { 0.0f, halfW };
        }
    }

    Vec2 stackOffsets[STACK_LIMIT];
    std::vector<Vec2> heapOffsets;
    Vec2* offsets = stackOffsets;
    if (count > STACK_LIMIT) {
        heapOffsets.resize(count);
        offsets = heapOffsets.data();
    }

    for (size_t i = 0; i < count; ++i) {
        if (!closed && i == 0) {
            offsets[i] = normals[0];
        } else if (!closed && i == count - 1) {
            offsets[i] = normals[count - 2];
        } else {
            size_t prevSeg = (i == 0) ? (count - 1) : (i - 1);
            size_t nextSeg = i % segCount;
            float mx = 0.5f * (normals[prevSeg].x + normals[nextSeg].x);
            float my = 0.5f * (normals[prevSeg].y + normals[nextSeg].y);
            float mLenSq = mx * mx + my * my;
            if (mLenSq < 1e-4f) {
                offsets[i] = normals[prevSeg];
            } else {
                float s = (halfW * halfW) / mLenSq;
                s = std::min(s, 4.0f);
                offsets[i] = { mx * s, my * s };
            }
        }
    }

    for (size_t i = 0; i < segCount; ++i) {
        size_t i0 = i;
        size_t i1 = (i + 1) % count;

        Vertex2D v0{ points[i0].x + offsets[i0].x, points[i0].y + offsets[i0].y, 0.0f, 0.0f, cols[i0], 0, {0, 0} };
        Vertex2D v1{ points[i1].x + offsets[i1].x, points[i1].y + offsets[i1].y, 0.0f, 0.0f, cols[i1], 0, {0, 0} };
        Vertex2D v2{ points[i1].x - offsets[i1].x, points[i1].y - offsets[i1].y, 0.0f, 0.0f, cols[i1], 0, {0, 0} };
        Vertex2D v3{ points[i0].x - offsets[i0].x, points[i0].y - offsets[i0].y, 0.0f, 0.0f, cols[i0], 0, {0, 0} };

        applyTransform(v0.x, v0.y);
        applyTransform(v1.x, v1.y);
        applyTransform(v2.x, v2.y);
        applyTransform(v3.x, v3.y);

        vertices_.push_back(v0);
        vertices_.push_back(v1);
        vertices_.push_back(v2);

        vertices_.push_back(v0);
        vertices_.push_back(v2);
        vertices_.push_back(v3);
    }
}

void BatchRenderer2D::drawPathBezier(const Point2D* controlPoints, size_t count, float lineWidth,
                                     float r, float g, float b, float a, int segmentsPerCurve) {
    if (!controlPoints || count < 4 || lineWidth <= 0.0f) return;
    int segs = std::clamp(segmentsPerCurve, 4, 64);

    size_t numCurves = (count - 1) / 3;
    if (numCurves == 0) return;

    std::vector<Point2D> pts;
    pts.reserve(numCurves * segs + 1);
    pts.push_back(controlPoints[0]);

    for (size_t c = 0; c < numCurves; ++c) {
        const Point2D& p0 = controlPoints[c * 3 + 0];
        const Point2D& cp0 = controlPoints[c * 3 + 1];
        const Point2D& cp1 = controlPoints[c * 3 + 2];
        const Point2D& p1 = controlPoints[c * 3 + 3];

        for (int i = 1; i <= segs; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segs);
            float u = 1.0f - t;
            float tt = t * t;
            float uu = u * u;
            float uuu = uu * u;
            float ttt = tt * t;

            float x = uuu * p0.x + 3.0f * uu * t * cp0.x + 3.0f * u * tt * cp1.x + ttt * p1.x;
            float y = uuu * p0.y + 3.0f * uu * t * cp0.y + 3.0f * u * tt * cp1.y + ttt * p1.y;
            pts.push_back({ x, y });
        }
    }

    drawPath(pts.data(), pts.size(), lineWidth, r, g, b, a, false);
}

void BatchRenderer2D::drawPatternedRectGradient(float x, float y, float w, float h,
                                                float r0, float g0, float b0,
                                                float r1, float g1, float b1, float a,
                                                VectorPatternType pattern,
                                                float patternIntensity,
                                                float patternScale,
                                                float cornerRadius) {
    if (w <= 0.0f || h <= 0.0f || a <= 0.0f) return;

    // 1. Draw base procedural gradient quad (rounded if cornerRadius > 0.5f)
    if (cornerRadius > 0.5f) {
        drawRoundedRectGradient(x, y, w, h, cornerRadius, r0, g0, b0, r1, g1, b1, a);
    } else {
        drawRectGradient(x, y, w, h, r0, g0, b0, r1, g1, b1, a);
    }

    if (pattern == VectorPatternType::None || patternIntensity <= 0.001f) return;

    // 2. Scoped Scissor to keep all pattern lines/geometry strictly inside rectangle
    ScissorScope scissor(this, x, y, w, h);

    const float intensity = std::clamp(patternIntensity, 0.01f, 1.0f);
    const float scale = std::max(2.0f, patternScale);

    if (pattern == VectorPatternType::HorizontalSlats) {
        // Optimal 1D Separable pattern: Milled ribs / horizontal slats / brushed grain
        // Adaptive LOD: clamp step to bound vertex/scanline count regardless of fullscreen resolution
        const float stepY = std::max(scale, h / 80.0f);
        for (float sy = y + stepY; sy < y + h; sy += stepY) {
            float t = (h > 0.001f) ? ((sy - y) / h) : 0.0f;
            float rBase = r0 + (r1 - r0) * t;
            float gBase = g0 + (g1 - g0) * t;
            float bBase = b0 + (b1 - b0) * t;

            // Specular rib highlight on top edge (direct axis-aligned rect quad for peak performance)
            float rHi = std::min(1.0f, rBase + intensity * 1.5f);
            float gHi = std::min(1.0f, gBase + intensity * 1.5f);
            float bHi = std::min(1.0f, bBase + intensity * 1.5f);
            drawRect(x, sy, w, 1.0f, rHi, gHi, bHi, std::min(1.0f, a * 0.95f));

            // Milled groove recession shadow on bottom edge
            float rLo = std::max(0.0f, rBase - intensity * 1.1f);
            float gLo = std::max(0.0f, gBase - intensity * 1.1f);
            float bLo = std::max(0.0f, bBase - intensity * 1.1f);
            drawRect(x, sy + 1.0f, w, 1.0f, rLo, gLo, bLo, std::min(1.0f, a * 0.95f));
        }
    } else if (pattern == VectorPatternType::DiagonalMesh) {
        // Carbon fiber / Kevlar diagonal cross-hatch with adaptive LOD
        const float diagStep = std::max(scale, (w + h) / 80.0f);
        float rMid = (r0 + r1) * 0.5f;
        float gMid = (g0 + g1) * 0.5f;
        float bMid = (b0 + b1) * 0.5f;
        float rHi = std::min(1.0f, rMid + intensity * 1.6f);
        float gHi = std::min(1.0f, gMid + intensity * 1.6f);
        float bHi = std::min(1.0f, bMid + intensity * 1.6f);
        float rLo = std::max(0.0f, rMid - intensity * 1.2f);
        float gLo = std::max(0.0f, gMid - intensity * 1.2f);
        float bLo = std::max(0.0f, bMid - intensity * 1.2f);

        // +45 degree lines (highlight sheen)
        for (float d = -h; d < w + h; d += diagStep) {
            float x0 = x + d;
            float y0 = y;
            float x1 = x + d + h;
            float y1 = y + h;
            drawLine(x0, y0, x1, y1, rHi, gHi, bHi, std::min(1.0f, a * 0.9f), 1.0f);
        }
        // -45 degree lines (shadow weave)
        for (float d = 0.0f; d < w + 2.0f * h; d += diagStep) {
            float x0 = x + d;
            float y0 = y;
            float x1 = x + d - h;
            float y1 = y + h;
            drawLine(x0, y0, x1, y1, rLo, gLo, bLo, std::min(1.0f, a * 0.9f), 1.0f);
        }
    } else if (pattern == VectorPatternType::HexHoneycomb) {
        // Hexagonal mesh with adaptive radius clamping
        const float hexR = std::max(scale * 0.5f, std::max(w, h) / 50.0f);
        const float hexW = hexR * 1.7320508f;
        const float hexH = hexR * 1.5f;
        int row = 0;
        for (float hy = y + hexR; hy < y + h + hexR; hy += hexH, ++row) {
            float xOffset = (row % 2 == 1) ? (hexW * 0.5f) : 0.0f;
            for (float hx = x + xOffset; hx < x + w + hexW; hx += hexW) {
                float t = (h > 0.001f) ? std::clamp((hy - y) / h, 0.0f, 1.0f) : 0.0f;
                float rBase = r0 + (r1 - r0) * t;
                float gBase = g0 + (g1 - g0) * t;
                float bBase = b0 + (b1 - b0) * t;
                float rHex = std::min(1.0f, rBase + intensity * 1.6f);
                float gHex = std::min(1.0f, gBase + intensity * 1.6f);
                float bHex = std::min(1.0f, bBase + intensity * 1.6f);

                Point2D hexPts[6];
                for (int v = 0; v < 6; ++v) {
                    float ang = static_cast<float>(v) * 1.04719755f;
                    hexPts[v] = { hx + hexR * std::cos(ang), hy + hexR * std::sin(ang) };
                }
                drawPath(hexPts, 6, 1.0f, rHex, gHex, bHex, std::min(1.0f, a * 0.9f), true);
            }
        }
    } else if (pattern == VectorPatternType::DotGrid) {
        // Precision instrument breadboard / stipple matrix with fast point quads
        const float dotStep = std::max(scale, std::max(w, h) / 45.0f);
        for (float dy = y + dotStep * 0.5f; dy < y + h; dy += dotStep) {
            float t = (h > 0.001f) ? std::clamp((dy - y) / h, 0.0f, 1.0f) : 0.0f;
            float rBase = r0 + (r1 - r0) * t;
            float gBase = g0 + (g1 - g0) * t;
            float bBase = b0 + (b1 - b0) * t;
            float rDot = std::min(1.0f, rBase + intensity * 1.8f);
            float gDot = std::min(1.0f, gBase + intensity * 1.8f);
            float bDot = std::min(1.0f, bBase + intensity * 1.8f);

            for (float dx = x + dotStep * 0.5f; dx < x + w; dx += dotStep) {
                // High-performance direct quad dot instead of heavy analytical SDF circle
                drawRect(dx - 0.75f, dy - 0.75f, 1.5f, 1.5f, rDot, gDot, bDot, std::min(1.0f, a * 0.9f));
            }
        }
    } else if (pattern == VectorPatternType::CircuitTraces) {
        // Silkscreen PCB / synth circuit traces
        const float traceStep = std::max(scale * 2.0f, h / 16.0f);
        float rTrace = std::min(1.0f, (r0 + r1) * 0.5f + intensity * 2.2f);
        float gTrace = std::min(1.0f, (g0 + g1) * 0.5f + intensity * 2.2f);
        float bTrace = std::min(1.0f, (b0 + b1) * 0.5f + intensity * 2.2f);

        int traceIdx = 0;
        for (float cy = y + 14.0f; cy < y + h - 14.0f; cy += traceStep, ++traceIdx) {
            float startX = x + 16.0f + static_cast<float>((traceIdx * 23) % 40);
            float bendX1 = startX + 30.0f + static_cast<float>((traceIdx * 17) % 30);
            float bendY = cy + ((traceIdx % 2 == 0) ? 14.0f : -14.0f);
            float endX = std::min(x + w - 16.0f, bendX1 + 45.0f + static_cast<float>((traceIdx * 31) % 40));

            Point2D tracePts[4] = {
                { startX, cy },
                { bendX1, cy },
                { bendX1 + 14.0f, bendY },
                { endX, bendY }
            };
            drawPath(tracePts, 4, 1.4f, rTrace, gTrace, bTrace, std::min(1.0f, a * 0.95f), false);
            drawCircle(startX, cy, 3.0f, rTrace, gTrace, bTrace, std::min(1.0f, a * 0.95f), 12);
            drawCircle(endX, bendY, 3.0f, rTrace, gTrace, bTrace, std::min(1.0f, a * 0.95f), 12);
            drawCircle(startX, cy, 1.4f, r0, g0, b0, a, 8);
            drawCircle(endX, bendY, 1.4f, r0, g0, b0, a, 8);
        }
    } else if (pattern == VectorPatternType::BrushedSteel) {
        // Multi-frequency hairline brushed metal with high-contrast specular highlights & micro-abrasions
        const float baseStep = std::max(scale * 0.5f, h / 120.0f);
        int lineIdx = 0;
        for (float sy = y + 2.0f; sy < y + h - 1.0f; sy += baseStep, ++lineIdx) {
            float t = (h > 0.001f) ? ((sy - y) / h) : 0.0f;
            float rBase = r0 + (r1 - r0) * t;
            float gBase = g0 + (g1 - g0) * t;
            float bBase = b0 + (b1 - b0) * t;

            float jitter = static_cast<float>((lineIdx * 37) % 7) / 7.0f;
            float lineIntensity = intensity * (0.6f + 0.8f * jitter);

            float rHi = std::min(1.0f, rBase + lineIntensity * 1.8f);
            float gHi = std::min(1.0f, gBase + lineIntensity * 1.8f);
            float bHi = std::min(1.0f, bBase + lineIntensity * 1.8f);

            float rLo = std::max(0.0f, rBase - lineIntensity * 1.3f);
            float gLo = std::max(0.0f, gBase - lineIntensity * 1.3f);
            float bLo = std::max(0.0f, bBase - lineIntensity * 1.3f);

            if (lineIdx % 6 == 0) {
                float segW1 = w * 0.42f;
                float segGap = w * 0.08f;
                drawRect(x, sy, segW1, 1.0f, rHi, gHi, bHi, std::min(1.0f, a * 0.85f));
                drawRect(x + segW1 + segGap, sy, w - segW1 - segGap, 1.0f, rHi, gHi, bHi, std::min(1.0f, a * 0.85f));
            } else {
                drawRect(x, sy, w, 1.0f, rHi, gHi, bHi, std::min(1.0f, a * 0.85f));
            }
            drawRect(x, sy + 1.0f, w, 1.0f, rLo, gLo, bLo, std::min(1.0f, a * 0.85f));
        }
    } else if (pattern == VectorPatternType::WoodGrain) {
        // Organic wavy growth-ring lines (Walnut / Rosewood)
        const float grainStep = std::max(scale * 1.5f, h / 28.0f);
        int ringIdx = 0;
        for (float gy = y + grainStep * 0.6f; gy < y + h; gy += grainStep, ++ringIdx) {
            float t = (h > 0.001f) ? ((gy - y) / h) : 0.0f;
            float rBase = r0 + (r1 - r0) * t;
            float gBase = g0 + (g1 - g0) * t;
            float bBase = b0 + (b1 - b0) * t;

            float rWood = std::max(0.0f, rBase - intensity * 1.6f);
            float gWood = std::max(0.0f, gBase - intensity * 1.6f);
            float bWood = std::max(0.0f, bBase - intensity * 1.6f);

            Point2D pts[7];
            const int segCount = 6;
            float dx = w / static_cast<float>(segCount);
            float phase = static_cast<float>(ringIdx) * 1.15f;
            float amp = 4.0f + static_cast<float>(ringIdx % 4) * 2.5f;
            for (int s = 0; s <= segCount; ++s) {
                float sx = x + static_cast<float>(s) * dx;
                float sy = gy + amp * std::sin(static_cast<float>(s) * 0.9f + phase)
                              + (amp * 0.4f) * std::cos(static_cast<float>(s) * 1.7f + phase * 0.7f);
                pts[s] = { sx, sy };
            }
            drawPath(pts, segCount + 1, 1.5f, rWood, gWood, bWood, std::min(1.0f, a * 0.88f), false);
        }
    } else if (pattern == VectorPatternType::SpeakerGrill) {
        // Vintage amplifier interlocking diamond woven fabric grill
        const float grillStep = std::max(scale, (w + h) / 60.0f);
        float rHi = std::min(1.0f, (r0 + r1) * 0.5f + intensity * 1.7f);
        float gHi = std::min(1.0f, (g0 + g1) * 0.5f + intensity * 1.7f);
        float bHi = std::min(1.0f, (b0 + b1) * 0.5f + intensity * 1.7f);
        float rLo = std::max(0.0f, (r0 + r1) * 0.5f - intensity * 1.4f);
        float gLo = std::max(0.0f, (g0 + g1) * 0.5f - intensity * 1.4f);
        float bLo = std::max(0.0f, (b0 + b1) * 0.5f - intensity * 1.4f);

        for (float d = -h * 0.6f; d < w + h * 0.6f; d += grillStep) {
            drawLine(x + d, y, x + d + h * 0.577f, y + h, rHi, gHi, bHi, std::min(1.0f, a * 0.9f), 1.2f);
        }
        for (float d = 0.0f; d < w + h * 1.2f; d += grillStep) {
            drawLine(x + d, y, x + d - h * 0.577f, y + h, rLo, gLo, bLo, std::min(1.0f, a * 0.9f), 1.2f);
        }
        const float nodeStep = grillStep * 1.5f;
        for (float ny = y + nodeStep * 0.5f; ny < y + h; ny += nodeStep) {
            for (float nx = x + nodeStep * 0.5f; nx < x + w; nx += nodeStep) {
                drawRect(nx - 0.8f, ny - 0.8f, 1.6f, 1.6f, rHi, gHi, bHi, std::min(1.0f, a * 0.75f));
            }
        }
    } else if (pattern == VectorPatternType::VintagePatina) {
        // Physical vintage patina: subtle vignette darkening + deterministic dust flecks and hairline wear
        drawRectVignette(x, y, w, h, 0.0f, intensity * 1.8f, 0.0f, 0.0f, 0.0f);
        drawDustSpecks(x, y, w, h, 50, 0x1337BEEFu, 0.90f, 0.90f, 0.88f, intensity * 1.5f);
        drawLine(x, y + 1.0f, x + w, y + 1.0f, 1.0f, 1.0f, 1.0f, std::min(1.0f, intensity * 0.6f), 1.0f);
        drawLine(x + 1.0f, y, x + 1.0f, y + h, 1.0f, 1.0f, 1.0f, std::min(1.0f, intensity * 0.4f), 1.0f);
    }
}

void BatchRenderer2D::drawRectVignette(float x, float y, float w, float h,
                                       float innerAlpha, float outerAlpha,
                                       float r, float g, float b) {
    if (w <= 0.0f || h <= 0.0f) return;

    // 16-triangle center-fan Gouraud shaded mesh.
    // Center point (cx, cy) with innerAlpha, 16 perimeter points with outerAlpha.
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;

    uint32_t colInner = packColor(r, g, b, std::clamp(innerAlpha, 0.0f, 1.0f));
    uint32_t colOuter = packColor(r, g, b, std::clamp(outerAlpha, 0.0f, 1.0f));

    Vertex2D centerV{cx, cy, 0.0f, 0.0f, colInner, 5, {0, 0}};
    applyTransform(centerV.x, centerV.y);

    Point2D perimeter[16] = {
        { x, y },
        { x + w * 0.25f, y },
        { x + w * 0.50f, y },
        { x + w * 0.75f, y },
        { x + w, y },
        { x + w, y + h * 0.25f },
        { x + w, y + h * 0.50f },
        { x + w, y + h * 0.75f },
        { x + w, y + h },
        { x + w * 0.75f, y + h },
        { x + w * 0.50f, y + h },
        { x + w * 0.25f, y + h },
        { x, y + h },
        { x, y + h * 0.75f },
        { x, y + h * 0.50f },
        { x, y + h * 0.25f }
    };

    for (int i = 0; i < 16; ++i) {
        Point2D p0 = perimeter[i];
        Point2D p1 = perimeter[(i + 1) % 16];

        Vertex2D v0{p0.x, p0.y, 0.0f, 0.0f, colOuter, 5, {0, 0}};
        Vertex2D v1{p1.x, p1.y, 0.0f, 0.0f, colOuter, 5, {0, 0}};
        applyTransform(v0.x, v0.y);
        applyTransform(v1.x, v1.y);

        vertices_.push_back(centerV);
        vertices_.push_back(v0);
        vertices_.push_back(v1);
    }
}

void BatchRenderer2D::drawDustSpecks(float x, float y, float w, float h,
                                     int count, uint32_t seed,
                                     float r, float g, float b,
                                     float maxAlpha) {
    if (w <= 0.0f || h <= 0.0f || count <= 0 || maxAlpha <= 0.001f) return;

    // Linear Congruential Generator (LCG) state for deterministic pseudo-random distribution
    uint32_t state = (seed != 0) ? seed : 0xDEADBEEFu;
    auto lcgNext = [&state]() -> uint32_t {
        state = state * 1664525u + 1013904223u;
        return state;
    };

    int numFlecks = std::clamp(count, 1, 300);
    for (int i = 0; i < numFlecks; ++i) {
        float rx = static_cast<float>((lcgNext() >> 16) % 10000) / 10000.0f;
        float ry = static_cast<float>((lcgNext() >> 16) % 10000) / 10000.0f;
        float rAlpha = static_cast<float>((lcgNext() >> 16) % 1000) / 1000.0f;
        uint32_t rType = lcgNext();

        float px = x + rx * w;
        float py = y + ry * h;
        float alpha = std::clamp(rAlpha * maxAlpha, 0.01f, 1.0f);

        // 80% micro-dust specks, 20% tiny hairline scratches/fibers
        if ((rType % 5) == 0) {
            float angle = static_cast<float>((rType >> 8) % 628) / 100.0f;
            float len = 2.0f + static_cast<float>((rType >> 16) % 3);
            float x1 = std::clamp(px + std::cos(angle) * len, x, x + w);
            float y1 = std::clamp(py + std::sin(angle) * len, y, y + h);
            drawLine(px, py, x1, y1, r, g, b, alpha, 1.0f);
        } else {
            float sz = ((rType % 7) == 0) ? 1.5f : 1.0f;
            drawRect(px, py, sz, sz, r, g, b, alpha);
        }
    }
}

void BatchRenderer2D::updateFontAtlas(int x, int y, int w, int h, const unsigned char* data, int atlasW, int atlasH) {
    if (backend_) {
        backend_->updateFontTexture(x, y, w, h, data, atlasW, atlasH);
    }
}

void BatchRenderer2D::drawFontQuad(float x, float y, float w, float h,
                                   float u0, float v0, float u1, float v1,
                                   float r, float g, float b, float a) {
    if (w <= 0.0f || h <= 0.0f || a <= 0.0f) return;
    uint32_t col = packColor(r, g, b, a);
    Vertex2D v0v{x,     y,     u0, v0, col, 1, {0.0f, 0.0f}};
    Vertex2D v1v{x + w, y,     u1, v0, col, 1, {0.0f, 0.0f}};
    Vertex2D v2v{x + w, y + h, u1, v1, col, 1, {0.0f, 0.0f}};
    Vertex2D v3v{x,     y + h, u0, v1, col, 1, {0.0f, 0.0f}};
    applyTransform(v0v.x, v0v.y);
    applyTransform(v1v.x, v1v.y);
    applyTransform(v2v.x, v2v.y);
    applyTransform(v3v.x, v3v.y);
    vertices_.push_back(v0v);
    vertices_.push_back(v1v);
    vertices_.push_back(v2v);
    vertices_.push_back(v0v);
    vertices_.push_back(v2v);
    vertices_.push_back(v3v);
}

void BatchRenderer2D::drawTexturedTriangles(const float* verts, const float* tcoords, const unsigned int* colors, int nverts) {
    if (!verts || !tcoords || !colors || nverts <= 0) return;

    for (int i = 0; i < nverts; ++i) {
        Vertex2D v{};
        v.x = verts[i * 2 + 0];
        v.y = verts[i * 2 + 1];
        applyTransform(v.x, v.y);
        v.u = tcoords[i * 2 + 0];
        v.v = tcoords[i * 2 + 1];
        v.color = colors[i];
        v.mode = 1; // Font atlas mode
        vertices_.push_back(v);
    }
}

void BatchRenderer2D::drawCircleDropShadow(float cx, float cy, float radius, float elevation,
                                           const LightSource2D& light, float opacity) {
    if (radius <= 0.0f || elevation <= 0.0f || opacity <= 0.001f) return;
    float worldCx = cx;
    float worldCy = cy;
    applyTransform(worldCx, worldCy);
    ShadowOffset shadow = light.computeShadowOffset(worldCx, worldCy, elevation, opacity);

    float dx = shadow.dx;
    float dy = shadow.dy;
    if (transformActive_) {
        float rdx = dx * transformCos_ + dy * transformSin_;
        float rdy = -dx * transformSin_ + dy * transformCos_;
        dx = rdx;
        dy = rdy;
    }

    float sx = cx + dx;
    float sy = cy + dy;
    float outset = std::max(2.0f, shadow.blur * 1.15f);
    float totalHalf = radius + outset;

    uint32_t col = packColor(0.0f, 0.0f, 0.0f, std::clamp(shadow.opacity * 0.68f, 0.0f, 1.0f));
    Vertex2D v0{sx - totalHalf, sy - totalHalf, radius, outset, col, 2, {-totalHalf, -totalHalf}, {99999.0f, 99999.0f}};
    Vertex2D v1{sx + totalHalf, sy - totalHalf, radius, outset, col, 2, { totalHalf, -totalHalf}, {99999.0f, 99999.0f}};
    Vertex2D v2{sx + totalHalf, sy + totalHalf, radius, outset, col, 2, { totalHalf,  totalHalf}, {99999.0f, 99999.0f}};
    Vertex2D v3{sx - totalHalf, sy + totalHalf, radius, outset, col, 2, {-totalHalf,  totalHalf}, {99999.0f, 99999.0f}};

    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);
    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawRectDropShadow(float x, float y, float w, float h, float cornerRadius,
                                         float elevation, const LightSource2D& light, float opacity,
                                         float prevCardX, float prevCardY) {
    (void)prevCardX;
    (void)prevCardY;
    if (w <= 0.0f || h <= 0.0f || elevation <= 0.0f || opacity <= 0.001f) return;
    const float localCx = x + w * 0.5f;
    const float localCy = y + h * 0.5f;
    float worldCx = localCx;
    float worldCy = localCy;
    applyTransform(worldCx, worldCy);
    ShadowOffset shadow = light.computeShadowOffset(worldCx, worldCy, elevation, opacity);

    float outset = std::max(2.0f, shadow.blur * 1.15f);
    float halfW = w * 0.5f + outset;
    float halfH = h * 0.5f + outset;
    float effRadius = std::clamp(cornerRadius, 0.0f, std::min(w, h) * 0.5f);

    float localDx = shadow.dx;
    float localDy = shadow.dy;
    if (cameraActive_ && cameraZoom_ > 0.001f) {
        localDx /= cameraZoom_;
        localDy /= cameraZoom_;
    }
    if (transformActive_) {
        float rx = transformCos_ * localDx + transformSin_ * localDy;
        float ry = -transformSin_ * localDx + transformCos_ * localDy;
        localDx = rx;
        localDy = ry;
    }

    uint32_t col = packColor(0.0f, 0.0f, 0.0f, std::clamp(shadow.opacity * 0.62f, 0.0f, 1.0f));
    Vertex2D v0{localCx - halfW, localCy - halfH, effRadius, outset, col, 2, {-halfW, -halfH}, {localDx, localDy}};
    Vertex2D v1{localCx + halfW, localCy - halfH, effRadius, outset, col, 2, { halfW, -halfH}, {localDx, localDy}};
    Vertex2D v2{localCx + halfW, localCy + halfH, effRadius, outset, col, 2, { halfW,  halfH}, {localDx, localDy}};
    Vertex2D v3{localCx - halfW, localCy + halfH, effRadius, outset, col, 2, {-halfW,  halfH}, {localDx, localDy}};

    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    v0.x += shadow.dx; v0.y += shadow.dy;
    v1.x += shadow.dx; v1.y += shadow.dy;
    v2.x += shadow.dx; v2.y += shadow.dy;
    v3.x += shadow.dx; v3.y += shadow.dy;

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);
    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawRectContactShadow(float x, float y, float w, float h, float cornerRadius,
                                            float feather, float opacity) {
    if (w <= 0.0f || h <= 0.0f || opacity <= 0.001f) return;
    const float localCx = x + w * 0.5f;
    const float localCy = y + h * 0.5f;
    const float outset = std::max(1.5f, feather);
    const float halfW = w * 0.5f + outset;
    const float halfH = h * 0.5f + outset;
    const float effRadius = std::clamp(cornerRadius, 0.0f, std::min(w, h) * 0.5f);

    const uint32_t col = packColor(0.0f, 0.0f, 0.0f, std::clamp(opacity, 0.0f, 1.0f));
    Vertex2D v0{localCx - halfW, localCy - halfH, effRadius, outset, col, 2, {-halfW, -halfH}, {0.0f, 0.0f}};
    Vertex2D v1{localCx + halfW, localCy - halfH, effRadius, outset, col, 2, { halfW, -halfH}, {0.0f, 0.0f}};
    Vertex2D v2{localCx + halfW, localCy + halfH, effRadius, outset, col, 2, { halfW,  halfH}, {0.0f, 0.0f}};
    Vertex2D v3{localCx - halfW, localCy + halfH, effRadius, outset, col, 2, {-halfW,  halfH}, {0.0f, 0.0f}};

    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);
    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawOrientedDropShadowQuad(float x0, float y0, float x1, float y1,
                                                 float x2, float y2, float x3, float y3,
                                                 float halfW, float halfH, float cornerRadius,
                                                 float feather, float opacity) {
    if (halfW <= 0.0f || halfH <= 0.0f || opacity <= 0.001f) return;
    float outset = std::max(1.5f, feather);
    float effRadius = std::max(0.0f, cornerRadius);
    uint32_t col = packColor(0.0f, 0.0f, 0.0f, std::clamp(opacity, 0.0f, 1.0f));

    Vertex2D v0{x0, y0, effRadius, outset, col, 2, {-halfW, -halfH}, {99999.0f, 99999.0f}};
    Vertex2D v1{x1, y1, effRadius, outset, col, 2, { halfW, -halfH}, {99999.0f, 99999.0f}};
    Vertex2D v2{x2, y2, effRadius, outset, col, 2, { halfW,  halfH}, {99999.0f, 99999.0f}};
    Vertex2D v3{x3, y3, effRadius, outset, col, 2, {-halfW,  halfH}, {99999.0f, 99999.0f}};

    applyTransform(v0.x, v0.y);
    applyTransform(v1.x, v1.y);
    applyTransform(v2.x, v2.y);
    applyTransform(v3.x, v3.y);

    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);
    vertices_.push_back(v0);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
}

void BatchRenderer2D::drawFlutedRing(float cx, float cy, float rInner, float rOuter, int numFlutes,
                                      float fluteDepthRatio, float rotationAngle,
                                      const LightSource2D& light,
                                      float baseR, float baseG, float baseB,
                                      float highlightR, float highlightG, float highlightB,
                                      float shadowR, float shadowG, float shadowB) {
    if (numFlutes < 3 || rInner >= rOuter) return;

    Point lDir = light.getLightDirection(cx, cy);
    float depth = std::clamp(fluteDepthRatio, 0.02f, 0.45f) * (rOuter - rInner);
    (void)depth;

    // Determine sample density: 4 segments per flute, clamped to [32, 96]
    int segs = std::clamp(numFlutes * 4, 32, 96);
    float step = 6.283185307179586f / static_cast<float>(segs);
    float fluteScale = static_cast<float>(numFlutes) * 0.5f;

    struct ContourPt {
        float ox, oy;
        float ix, iy;
        uint32_t colOuter;
        uint32_t colInner;
    };

    auto computePt = [&](int i) -> ContourPt {
        float a = rotationAngle + static_cast<float>(i) * step;
        float phase = static_cast<float>(i) * step * fluteScale;
        float s = std::sin(phase);
        float fluteFactor = s * s; // [0, 1] smooth harmonic wave
        float curR = rOuter - depth * fluteFactor;

        float ca = std::cos(a);
        float sa = std::sin(a);

        // Compute surface normal with derivative for physical lighting
        float dr_da = -depth * fluteScale * std::sin(2.0f * phase);
        float tx = ca * dr_da - curR * sa;
        float ty = sa * dr_da + curR * ca;
        float tlen = std::hypot(tx, ty);
        float nx = (tlen > 0.001f) ? (ty / tlen) : ca;
        float ny = (tlen > 0.001f) ? (-tx / tlen) : sa;

        float dotL = nx * lDir.x + ny * lDir.y;
        float normDot = std::clamp(dotL, -1.0f, 1.0f);
        float blend = (normDot + 1.0f) * 0.5f; // [0, 1]

        // Ambient occlusion deepening in the flute troughs
        float ao = 1.0f - (fluteFactor * 0.32f);

        // Specular glint on crests
        float spec = 0.0f;
        if (dotL > 0.50f && fluteFactor < 0.35f) {
            spec = std::pow((dotL - 0.50f) / 0.50f, 3.2f) * 0.38f;
        }

        float rCol = (shadowR + blend * (baseR - shadowR)) * ao;
        float gCol = (shadowG + blend * (baseG - shadowG)) * ao;
        float bCol = (shadowB + blend * (baseB - shadowB)) * ao;

        if (dotL > 0.0f) {
            rCol += (highlightR - rCol) * (dotL * 0.45f) + spec;
            gCol += (highlightG - gCol) * (dotL * 0.45f) + spec;
            bCol += (highlightB - bCol) * (dotL * 0.45f) + spec;
        }

        uint32_t cOuter = packColor(std::clamp(rCol, 0.0f, 1.0f),
                                    std::clamp(gCol, 0.0f, 1.0f),
                                    std::clamp(bCol, 0.0f, 1.0f), 1.0f);

        // Inner rim is subtly recessed
        uint32_t cInner = packColor(std::clamp(rCol * 0.75f, 0.0f, 1.0f),
                                    std::clamp(gCol * 0.75f, 0.0f, 1.0f),
                                    std::clamp(bCol * 0.75f, 0.0f, 1.0f), 1.0f);

        return {cx + curR * ca, cy + curR * sa,
                cx + rInner * ca, cy + rInner * sa,
                cOuter, cInner};
    };

    // 1. Draw smooth anti-aliased base disc underneath using mode 2 analytical SDF.
    // This seals the silhouette against the chassis and guarantees smooth AA outer rim.
    drawCircle(cx, cy, rOuter, baseR, baseG, baseB, 1.0f);

    // 2. Emit continuous fluted quad strip using mode 5 (point-sampled, zero internal seams)
    ContourPt prev = computePt(0);
    for (int i = 1; i <= segs; ++i) {
        ContourPt curr = computePt(i);

        Vertex2D v0{prev.ix, prev.iy, 0.0f, 0.0f, prev.colInner, 5, {0, 0}};
        Vertex2D v1{prev.ox, prev.oy, 0.0f, 0.0f, prev.colOuter, 5, {0, 0}};
        Vertex2D v2{curr.ox, curr.oy, 0.0f, 0.0f, curr.colOuter, 5, {0, 0}};
        Vertex2D v3{curr.ix, curr.iy, 0.0f, 0.0f, curr.colInner, 5, {0, 0}};

        vertices_.push_back(v0);
        vertices_.push_back(v1);
        vertices_.push_back(v2);

        vertices_.push_back(v0);
        vertices_.push_back(v2);
        vertices_.push_back(v3);

        prev = curr;
    }
}

void BatchRenderer2D::drawKnurledRing(float cx, float cy, float rInner, float rOuter,
                                      int numTeeth, float rotationAngle,
                                      const LightSource2D& light,
                                      float baseR, float baseG, float baseB,
                                      float highlightR, float highlightG, float highlightB,
                                      float shadowR, float shadowG, float shadowB) {
    if (numTeeth < 6 || rInner >= rOuter) return;
    // Upgrade knurled ring to use continuous smooth fluted contouring
    float depthRatio = std::clamp((rOuter - rInner) / rOuter * 0.45f, 0.10f, 0.28f);
    drawFlutedRing(cx, cy, rInner, rOuter, numTeeth, depthRatio, rotationAngle, light,
                   baseR, baseG, baseB, highlightR, highlightG, highlightB, shadowR, shadowG, shadowB);
}

void BatchRenderer2D::drawChickenHeadContour(float cx, float cy, float radius, float rotationAngle,
                                            const LightSource2D& light,
                                            float baseR, float baseG, float baseB,
                                            float highlightR, float highlightG, float highlightB,
                                            float shadowR, float shadowG, float shadowB,
                                            float pointerR, float pointerG, float pointerB) {
    if (radius < 4.0f) return;

    Point lDir = light.getLightDirection(cx, cy);
    float cosA = std::cos(rotationAngle);
    float sinA = std::sin(rotationAngle);

    // Coordinate transformation helper: local (x, y) where +Y is forward pointer direction
    auto toScreen = [&](float lx, float ly) -> Point2D {
        return {cx + (lx * cosA - ly * sinA),
                cy + (lx * sinA + ly * cosA)};
    };

    // Authentic Davies chicken-head dimensions
    float noseLen = radius * 1.25f;
    float noseTipW = radius * 0.16f;
    float midW = radius * 0.72f;
    float rearR = radius * 0.65f;

    // Bevel shading for left flank vs right flank
    // Left flank normal tilts (-0.6, 0.35)
    float dotLeft = (-0.6f * cosA - 0.35f * sinA) * lDir.x + (-0.6f * sinA + 0.35f * cosA) * lDir.y;
    float blendLeft = (std::clamp(dotLeft, -1.0f, 1.0f) + 1.0f) * 0.5f;

    // Right flank normal tilts (+0.6, 0.35)
    float dotRight = (0.6f * cosA - 0.35f * sinA) * lDir.x + (0.6f * sinA + 0.35f * cosA) * lDir.y;
    float blendRight = (std::clamp(dotRight, -1.0f, 1.0f) + 1.0f) * 0.5f;

    uint32_t colLeft = packColor(std::clamp(shadowR + blendLeft * (highlightR - shadowR), 0.0f, 1.0f),
                                 std::clamp(shadowG + blendLeft * (highlightG - shadowG), 0.0f, 1.0f),
                                 std::clamp(shadowB + blendLeft * (highlightB - shadowB), 0.0f, 1.0f), 1.0f);

    uint32_t colRight = packColor(std::clamp(shadowR + blendRight * (highlightR - shadowR), 0.0f, 1.0f),
                                  std::clamp(shadowG + blendRight * (highlightG - shadowG), 0.0f, 1.0f),
                                  std::clamp(shadowB + blendRight * (highlightB - shadowB), 0.0f, 1.0f), 1.0f);

    uint32_t colCrest = packColor(baseR, baseG, baseB, 1.0f);

    Point2D pNoseTip = toScreen(0.0f, -noseLen);
    Point2D pNoseL = toScreen(-noseTipW, -noseLen + radius * 0.12f);
    Point2D pNoseR = toScreen(noseTipW, -noseLen + radius * 0.12f);
    Point2D pMidL = toScreen(-midW, -radius * 0.15f);
    Point2D pMidR = toScreen(midW, -radius * 0.15f);
    Point2D pCenter = toScreen(0.0f, 0.0f);
    Point2D pRearCenter = toScreen(0.0f, rearR);

    // Left flank triangle fan (mode 5: zero internal seam bleed)
    Vertex2D vl0{pCenter.x, pCenter.y, 0.0f, 0.0f, colCrest, 5, {0, 0}};
    Vertex2D vl1{pNoseTip.x, pNoseTip.y, 0.0f, 0.0f, colLeft, 5, {0, 0}};
    Vertex2D vl2{pNoseL.x, pNoseL.y, 0.0f, 0.0f, colLeft, 5, {0, 0}};
    Vertex2D vl3{pMidL.x, pMidL.y, 0.0f, 0.0f, colLeft, 5, {0, 0}};

    vertices_.push_back(vl0); vertices_.push_back(vl1); vertices_.push_back(vl2);
    vertices_.push_back(vl0); vertices_.push_back(vl2); vertices_.push_back(vl3);

    // Right flank triangle fan (mode 5: zero internal seam bleed)
    Vertex2D vr0{pCenter.x, pCenter.y, 0.0f, 0.0f, colCrest, 5, {0, 0}};
    Vertex2D vr1{pNoseTip.x, pNoseTip.y, 0.0f, 0.0f, colRight, 5, {0, 0}};
    Vertex2D vr2{pNoseR.x, pNoseR.y, 0.0f, 0.0f, colRight, 5, {0, 0}};
    Vertex2D vr3{pMidR.x, pMidR.y, 0.0f, 0.0f, colRight, 5, {0, 0}};

    vertices_.push_back(vr0); vertices_.push_back(vr2); vertices_.push_back(vr1);
    vertices_.push_back(vr0); vertices_.push_back(vr3); vertices_.push_back(vr2);

    // Rear semicircle heel (mode 5: zero internal seam bleed)
    constexpr int kRearSegs = 14;
    float rearStep = 3.14159265f / static_cast<float>(kRearSegs);
    for (int i = 0; i < kRearSegs; ++i) {
        float a0 = static_cast<float>(i) * rearStep;
        float a1 = a0 + rearStep;
        Point2D r0 = toScreen(std::cos(a0) * rearR, std::sin(a0) * rearR);
        Point2D r1 = toScreen(std::cos(a1) * rearR, std::sin(a1) * rearR);

        uint32_t colH = (i < kRearSegs / 2) ? colRight : colLeft;
        Vertex2D vc{pCenter.x, pCenter.y, 0.0f, 0.0f, colCrest, 5, {0, 0}};
        Vertex2D vrA{r0.x, r0.y, 0.0f, 0.0f, colH, 5, {0, 0}};
        Vertex2D vrB{r1.x, r1.y, 0.0f, 0.0f, colH, 5, {0, 0}};

        vertices_.push_back(vc);
        vertices_.push_back(vrA);
        vertices_.push_back(vrB);
    }

    // Outer perimeter bevel outline (anti-aliased outer silhouette)
    drawLine(pNoseTip.x, pNoseTip.y, pNoseL.x, pNoseL.y, shadowR, shadowG, shadowB, 0.75f, 1.0f);
    drawLine(pNoseL.x, pNoseL.y, pMidL.x, pMidL.y, shadowR, shadowG, shadowB, 0.75f, 1.0f);
    drawLine(pNoseTip.x, pNoseTip.y, pNoseR.x, pNoseR.y, shadowR, shadowG, shadowB, 0.75f, 1.0f);
    drawLine(pNoseR.x, pNoseR.y, pMidR.x, pMidR.y, shadowR, shadowG, shadowB, 0.75f, 1.0f);

    // Central raised ridge pointer stripe (high contrast white or colored inlay)
    Point2D pStripeStart = toScreen(0.0f, rearR * 0.70f);
    Point2D pStripeEnd = toScreen(0.0f, -noseLen + 1.5f);
    drawLine(pStripeStart.x, pStripeStart.y, pStripeEnd.x, pStripeEnd.y,
             pointerR, pointerG, pointerB, 1.0f, std::clamp(radius * 0.09f, 1.8f, 3.5f));

    // Center circular rotor cap
    drawCircleRadial3StopGradient(cx, cy, radius * 0.44f,
                                  highlightR, highlightG, highlightB, 1.0f,
                                  baseR, baseG, baseB, 1.0f,
                                  shadowR, shadowG, shadowB, 1.0f,
                                  -radius * 0.12f, -radius * 0.12f, 0.50f, 20);
    drawCircleOutline(cx, cy, radius * 0.44f, shadowR, shadowG, shadowB, 0.8f, 1.0f, 20);
}

} // namespace eatsbits::ui

