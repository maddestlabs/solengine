#include "solengine/ui/chart_widgets.hpp"
#include "solengine/i18n.hpp"
#include "solengine/ui/clockwork_theme.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace solengine::charts {

namespace {

constexpr float kPi = 3.14159265358979323846f;

std::string defaultFormat(float v, const std::string& unit) {
    char buf[48];
    if (std::abs(v - std::round(v)) < 0.05f) {
        std::snprintf(buf, sizeof(buf), "%.0f%s", std::round(v), unit.c_str());
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f%s", v, unit.c_str());
    }
    return std::string(buf);
}

void drawTooltipBox(
    eatsbits::ui::BatchRenderer2D& r,
    float anchorX, float anchorY,
    float boundsX, float boundsY, float boundsW, float boundsH,
    const std::string& line1,
    const std::string& line2
) {
    const auto& cPal = clockwork_ui::palette();
    const float fontSz1 = 10.0f;
    const float fontSz2 = 10.5f;
    const float w1 = eatsbits::ui::glyph::getVectorTextWidth(fontSz1, line1);
    const float w2 = eatsbits::ui::glyph::getVectorTextWidth(fontSz2, line2);
    const float padX = 9.0f;
    const float boxW = std::max(w1, w2) + padX * 2.0f;
    const float boxH = line2.empty() ? 24.0f : 38.0f;

    float tx = anchorX + 10.0f;
    float ty = anchorY - boxH - 8.0f;
    if (tx + boxW > boundsX + boundsW - 4.0f) tx = anchorX - boxW - 10.0f;
    if (tx < boundsX + 4.0f) tx = boundsX + 4.0f;
    if (ty < boundsY + 4.0f) ty = anchorY + 10.0f;
    if (ty + boxH > boundsY + boundsH - 4.0f) ty = boundsY + boundsH - boxH - 4.0f;

    r.drawRoundedRect(tx, ty, boxW, boxH, 4.0f, 0.06f, 0.055f, 0.05f, 0.95f, 3);
    r.drawRoundedRectOutline(tx, ty, boxW, boxH, 4.0f, cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB, 0.85f, 1.1f, 3);
    eatsbits::ui::glyph::drawVectorText(r, line1, tx + padX, ty + 6.0f, fontSz1,
                                        cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.92f);
    if (!line2.empty()) {
        eatsbits::ui::glyph::drawVectorText(r, line2, tx + padX, ty + 20.0f, fontSz2,
                                            cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 1.0f);
    }
}

} // namespace

void drawDonutGauge(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy,
    float outerRadius, float thickness,
    float ratio01,
    float fillR, float fillG, float fillB,
    const std::string& centerValue,
    const std::string& subtitle
) {
    const auto& cPal = clockwork_ui::palette();
    const float clamped = std::clamp(ratio01, 0.0f, 1.0f);
    const float midR = std::max(4.0f, outerRadius - thickness * 0.5f);

    // Recessed dial backing
    r.drawCircle(cx, cy, outerRadius + 3.0f, 0.06f, 0.055f, 0.05f, 0.92f, 40);
    r.drawCircleOutline(cx, cy, outerRadius + 3.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.70f, 1.2f, 40);

    // Track ring
    r.drawArc(cx, cy, midR, 0.0f, 2.0f * kPi, 0.16f, 0.15f, 0.13f, 0.95f, thickness, 48);

    // Progress arc starting at 12 o'clock (-PI/2)
    if (clamped > 0.002f) {
        const float startA = -0.5f * kPi;
        const float endA = startA + clamped * 2.0f * kPi;
        // Soft outer glow
        r.drawArc(cx, cy, midR, startA, endA, fillR, fillG, fillB, 0.24f, thickness + 4.0f, 48);
        r.drawArc(cx, cy, midR, startA, endA, fillR, fillG, fillB, 0.96f, thickness, 48);
    }

    // Inner bevel circle
    const float innerR = std::max(2.0f, outerRadius - thickness - 2.0f);
    r.drawCircle(cx, cy, innerR, 0.09f, 0.085f, 0.075f, 0.96f, 36);
    r.drawCircleOutline(cx, cy, innerR, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.50f, 1.0f, 36);

    // Center value & subtitle
    const float valSize = std::clamp(outerRadius * 0.36f, 12.0f, 22.0f);
    const float subSize = std::clamp(outerRadius * 0.18f, 8.5f, 11.0f);
    const float valW = eatsbits::ui::glyph::getVectorTextWidth(valSize, centerValue);
    eatsbits::ui::glyph::drawVectorText(
        r, centerValue, cx - valW * 0.5f, cy - valSize * 0.65f, valSize,
        cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 1.0f
    );
    if (!subtitle.empty()) {
        const float subW = eatsbits::ui::glyph::getVectorTextWidth(subSize, subtitle);
        eatsbits::ui::glyph::drawVectorText(
            r, subtitle, cx - subW * 0.5f, cy + valSize * 0.45f, subSize,
            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.78f
        );
    }
}

void drawLineAreaChart(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::vector<float>& values,
    const std::vector<float>& movingAvg,
    const LineChartConfig& cfg,
    float mouseX, float mouseY
) {
    const auto& cPal = clockwork_ui::palette();

    // Recessed container
    r.drawRoundedRect(x, y, w, h, 5.0f, 0.075f, 0.07f, 0.06f, 0.96f, 4);
    r.drawRoundedRectOutline(x, y, w, h, 5.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.65f, 1.0f, 4);

    if (!cfg.title.empty()) {
        eatsbits::ui::glyph::drawVectorText(
            r, cfg.title, x + 10.0f, y + 7.0f, 10.5f,
            cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB, 0.95f
        );
    }

    const float padL = 48.0f;
    const float padR = 14.0f;
    const float padT = cfg.title.empty() ? 14.0f : 26.0f;
    const float padB = 22.0f;
    const float plotX = x + padL;
    const float plotY = y + padT;
    const float plotW = std::max(10.0f, w - padL - padR);
    const float plotH = std::max(10.0f, h - padT - padB);

    if (values.empty()) {
        const std::string msg(tr("stats.chart.no_data", "NO DATA YET - COMPLETE A DEAL TO TRACK TRENDS"));
        const float mw = eatsbits::ui::glyph::getVectorTextWidth(10.5f, msg);
        eatsbits::ui::glyph::drawVectorText(
            r, msg, plotX + (plotW - mw) * 0.5f, plotY + plotH * 0.45f, 10.5f,
            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.55f
        );
        return;
    }

    float minV = values[0];
    float maxV = values[0];
    for (float v : values) {
        minV = std::min(minV, v);
        maxV = std::max(maxV, v);
    }
    if (cfg.clampZeroToHundred) {
        minV = 0.0f;
        maxV = 100.0f;
    } else {
        if (std::abs(maxV - minV) < 1e-3f) {
            minV = std::max(0.0f, minV - 1.0f);
            maxV = maxV + 1.0f;
        } else {
            const float margin = (maxV - minV) * 0.10f;
            minV = std::max(0.0f, minV - margin);
            maxV += margin;
        }
    }
    const float span = std::max(1e-4f, maxV - minV);

    // Horizontal gridlines + Y labels (4 steps)
    constexpr int kGridSteps = 4;
    for (int i = 0; i <= kGridSteps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kGridSteps);
        const float gy = plotY + plotH * (1.0f - t);
        const float gv = minV + span * t;
        r.drawLine(plotX, gy, plotX + plotW, gy, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB,
                   (i == 0) ? 0.55f : 0.25f, (i == 0) ? 1.1f : 0.8f);
        const std::string lbl = cfg.formatValue ? cfg.formatValue(gv) : defaultFormat(gv, cfg.yUnit);
        const float lw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, lbl);
        eatsbits::ui::glyph::drawVectorText(
            r, lbl, plotX - lw - 6.0f, gy - 4.5f, 8.5f,
            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.65f
        );
    }

    // Build screen-space points (downsample if > 160 points for clean rendering)
    const size_t n = values.size();
    std::vector<eatsbits::ui::Point2D> pts;
    std::vector<eatsbits::ui::Point2D> maPts;
    pts.reserve(n);
    const bool hasMA = cfg.showMovingAverage && movingAvg.size() == n && n >= 3;
    if (hasMA) maPts.reserve(n);

    for (size_t i = 0; i < n; ++i) {
        const float fx = (n == 1u) ? 0.5f : (static_cast<float>(i) / static_cast<float>(n - 1u));
        const float fy = std::clamp((values[i] - minV) / span, 0.0f, 1.0f);
        pts.push_back({plotX + fx * plotW, plotY + (1.0f - fy) * plotH});
        if (hasMA) {
            const float fma = std::clamp((movingAvg[i] - minV) / span, 0.0f, 1.0f);
            maPts.push_back({plotX + fx * plotW, plotY + (1.0f - fma) * plotH});
        }
    }

    // Area fill under primary line
    const float baseY = plotY + plotH;
    for (size_t i = 1; i < pts.size(); ++i) {
        const auto& a = pts[i - 1];
        const auto& b = pts[i];
        r.drawTriangle(a.x, a.y, b.x, b.y, b.x, baseY, cfg.lineR, cfg.lineG, cfg.lineB, 0.14f);
        r.drawTriangle(a.x, a.y, b.x, baseY, a.x, baseY, cfg.lineR, cfg.lineG, cfg.lineB, 0.14f);
    }

    // Primary line
    if (pts.size() >= 2) {
        r.drawPath(pts.data(), pts.size(), 1.9f, cfg.lineR, cfg.lineG, cfg.lineB, 0.92f);
    }
    if (pts.size() <= 32) {
        for (const auto& p : pts) {
            r.drawCircle(p.x, p.y, 2.6f, cfg.lineR, cfg.lineG, cfg.lineB, 0.95f, 10);
        }
    }

    // Moving average overlay
    if (hasMA && maPts.size() >= 2) {
        r.drawPath(maPts.data(), maPts.size(), 2.2f, cfg.maR, cfg.maG, cfg.maB, 0.98f);
        // Legend pill in top-right
        const std::string leg(tr("stats.chart.avg", "AVG"));
        const float legW = eatsbits::ui::glyph::getVectorTextWidth(8.5f, leg);
        const float lx = x + w - legW - 26.0f;
        const float ly = y + 11.0f;
        r.drawLine(lx, ly, lx + 14.0f, ly, cfg.maR, cfg.maG, cfg.maB, 0.98f, 2.2f);
        eatsbits::ui::glyph::drawVectorText(r, leg, lx + 18.0f, y + 7.0f, 8.5f, cfg.maR, cfg.maG, cfg.maB, 0.92f);
    }

    // X-axis end markers
    eatsbits::ui::glyph::drawVectorText(r, "#1", plotX, plotY + plotH + 6.0f, 8.5f,
                                        cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.55f);
    if (n > 1) {
        const std::string endLbl = "#" + std::to_string(n);
        const float ew = eatsbits::ui::glyph::getVectorTextWidth(8.5f, endLbl);
        eatsbits::ui::glyph::drawVectorText(r, endLbl, plotX + plotW - ew, plotY + plotH + 6.0f, 8.5f,
                                            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.55f);
    }

    // Interactive hover crosshair & tooltip
    if (mouseX >= plotX && mouseX <= plotX + plotW && mouseY >= plotY && mouseY <= plotY + plotH) {
        const float relX = std::clamp((mouseX - plotX) / plotW, 0.0f, 1.0f);
        const size_t idx = (n == 1u) ? 0u : static_cast<size_t>(std::round(relX * static_cast<float>(n - 1u)));
        const auto& pt = pts[idx];
        r.drawLine(pt.x, plotY, pt.x, plotY + plotH, cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 0.45f, 1.0f);
        r.drawCircle(pt.x, pt.y, 4.5f, cPal.brassHighlightR, cPal.brassHighlightG, cPal.brassHighlightB, 1.0f, 14);
        r.drawCircle(pt.x, pt.y, 2.2f, cfg.lineR, cfg.lineG, cfg.lineB, 1.0f, 10);

        const std::string valStr = cfg.formatValue ? cfg.formatValue(values[idx]) : defaultFormat(values[idx], cfg.yUnit);
        std::string l1 = trf("stats.chart.game_num", "GAME #{0}", {std::to_string(idx + 1u)});
        std::string l2 = valStr;
        if (hasMA) {
            const std::string maStr = cfg.formatValue ? cfg.formatValue(movingAvg[idx]) : defaultFormat(movingAvg[idx], cfg.yUnit);
            l2 += "  (" + std::string(tr("stats.chart.avg", "AVG")) + " " + maStr + ")";
        }
        drawTooltipBox(r, pt.x, pt.y, x, y, w, h, l1, l2);
    }
}

void drawHistogram(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::vector<float>& rawValues,
    int binCount,
    const HistogramConfig& cfg,
    float mouseX, float mouseY
) {
    const auto& cPal = clockwork_ui::palette();

    r.drawRoundedRect(x, y, w, h, 5.0f, 0.075f, 0.07f, 0.06f, 0.96f, 4);
    r.drawRoundedRectOutline(x, y, w, h, 5.0f, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.65f, 1.0f, 4);

    if (!cfg.title.empty()) {
        eatsbits::ui::glyph::drawVectorText(
            r, cfg.title, x + 10.0f, y + 7.0f, 10.5f,
            cPal.brassBrightR, cPal.brassBrightG, cPal.brassBrightB, 0.95f
        );
    }

    const float padL = 36.0f;
    const float padR = 12.0f;
    const float padT = cfg.title.empty() ? 14.0f : 26.0f;
    const float padB = 20.0f;
    const float plotX = x + padL;
    const float plotY = y + padT;
    const float plotW = std::max(10.0f, w - padL - padR);
    const float plotH = std::max(10.0f, h - padT - padB);

    if (rawValues.empty()) {
        const std::string msg(tr("stats.chart.no_dist", "NO DISTRIBUTION DATA"));
        const float mw = eatsbits::ui::glyph::getVectorTextWidth(10.0f, msg);
        eatsbits::ui::glyph::drawVectorText(
            r, msg, plotX + (plotW - mw) * 0.5f, plotY + plotH * 0.45f, 10.0f,
            cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.50f
        );
        return;
    }

    const int bins = std::clamp(binCount, 3, 20);
    float minV = rawValues[0];
    float maxV = rawValues[0];
    for (float v : rawValues) {
        minV = std::min(minV, v);
        maxV = std::max(maxV, v);
    }
    if (std::abs(maxV - minV) < 1e-3f) {
        maxV = minV + 1.0f;
    }
    const float span = maxV - minV;

    std::vector<int> counts(static_cast<size_t>(bins), 0);
    int maxCount = 1;
    for (float v : rawValues) {
        int b = static_cast<int>(((v - minV) / span) * static_cast<float>(bins));
        b = std::clamp(b, 0, bins - 1);
        counts[static_cast<size_t>(b)]++;
        maxCount = std::max(maxCount, counts[static_cast<size_t>(b)]);
    }

    // Baseline & max count label
    r.drawLine(plotX, plotY + plotH, plotX + plotW, plotY + plotH, cPal.brassDarkR, cPal.brassDarkG, cPal.brassDarkB, 0.55f, 1.0f);
    const std::string maxLbl = std::to_string(maxCount);
    const float mlw = eatsbits::ui::glyph::getVectorTextWidth(8.5f, maxLbl);
    eatsbits::ui::glyph::drawVectorText(r, maxLbl, plotX - mlw - 6.0f, plotY - 2.0f, 8.5f,
                                        cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.65f);

    const float gap = 3.0f;
    const float barW = std::max(3.0f, (plotW - gap * static_cast<float>(bins - 1)) / static_cast<float>(bins));

    int hoveredBin = -1;
    float hoveredX = 0.0f;
    float hoveredY = 0.0f;

    for (int i = 0; i < bins; ++i) {
        const float bx = plotX + static_cast<float>(i) * (barW + gap);
        const float frac = static_cast<float>(counts[static_cast<size_t>(i)]) / static_cast<float>(maxCount);
        const float bh = std::max(frac > 0.0f ? 2.0f : 0.0f, frac * plotH);
        const float by = plotY + plotH - bh;

        const bool hov = (mouseX >= bx && mouseX <= bx + barW && mouseY >= plotY && mouseY <= plotY + plotH);
        if (hov) {
            hoveredBin = i;
            hoveredX = bx + barW * 0.5f;
            hoveredY = by;
        }

        if (bh > 0.0f) {
            const float r0 = hov ? cfg.barHiR : cfg.barR;
            const float g0 = hov ? cfg.barHiG : cfg.barG;
            const float b0 = hov ? cfg.barHiB : cfg.barB;
            r.drawRectGradient(bx, by, barW, bh, r0, g0, b0, r0 * 0.55f, g0 * 0.55f, b0 * 0.55f, 0.92f);
        }
    }

    // Min / Max bucket labels
    const std::string minStr = cfg.formatBucket ? cfg.formatBucket(minV) : defaultFormat(minV, "");
    const std::string maxStr = cfg.formatBucket ? cfg.formatBucket(maxV) : defaultFormat(maxV, "");
    eatsbits::ui::glyph::drawVectorText(r, minStr, plotX, plotY + plotH + 5.0f, 8.5f,
                                        cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.60f);
    const float maxW = eatsbits::ui::glyph::getVectorTextWidth(8.5f, maxStr);
    eatsbits::ui::glyph::drawVectorText(r, maxStr, plotX + plotW - maxW, plotY + plotH + 5.0f, 8.5f,
                                        cPal.dialParchmentR, cPal.dialParchmentG, cPal.dialParchmentB, 0.60f);

    if (hoveredBin >= 0) {
        const float lo = minV + span * (static_cast<float>(hoveredBin) / static_cast<float>(bins));
        const float hi = minV + span * (static_cast<float>(hoveredBin + 1) / static_cast<float>(bins));
        const std::string loS = cfg.formatBucket ? cfg.formatBucket(lo) : defaultFormat(lo, "");
        const std::string hiS = cfg.formatBucket ? cfg.formatBucket(hi) : defaultFormat(hi, "");
        drawTooltipBox(r, hoveredX, hoveredY, x, y, w, h,
                       loS + " - " + hiS,
                       std::to_string(counts[static_cast<size_t>(hoveredBin)]) + " GAMES");
    }
}

void drawSparkline(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::vector<float>& values,
    float colR, float colG, float colB,
    bool clampZeroToHundred
) {
    if (values.size() < 2) return;

    float minV = clampZeroToHundred ? 0.0f : values[0];
    float maxV = clampZeroToHundred ? 100.0f : values[0];
    if (!clampZeroToHundred) {
        for (float v : values) {
            minV = std::min(minV, v);
            maxV = std::max(maxV, v);
        }
        if (std::abs(maxV - minV) < 1e-3f) maxV = minV + 1.0f;
    }
    const float span = std::max(1e-4f, maxV - minV);

    std::vector<eatsbits::ui::Point2D> pts;
    pts.reserve(values.size());
    for (size_t i = 0; i < values.size(); ++i) {
        const float fx = static_cast<float>(i) / static_cast<float>(values.size() - 1u);
        const float fy = std::clamp((values[i] - minV) / span, 0.0f, 1.0f);
        pts.push_back({x + fx * w, y + (1.0f - fy) * h});
    }

    const float baseY = y + h;
    for (size_t i = 1; i < pts.size(); ++i) {
        r.drawTriangle(pts[i - 1].x, pts[i - 1].y, pts[i].x, pts[i].y, pts[i].x, baseY, colR, colG, colB, 0.14f);
        r.drawTriangle(pts[i - 1].x, pts[i - 1].y, pts[i].x, baseY, pts[i - 1].x, baseY, colR, colG, colB, 0.14f);
    }
    r.drawPath(pts.data(), pts.size(), 1.8f, colR, colG, colB, 0.95f);
    r.drawCircle(pts.back().x, pts.back().y, 3.0f, colR, colG, colB, 1.0f, 10);
}

} // namespace solengine::charts
