#ifndef SOLENGINE_UI_CHART_WIDGETS_HPP
#define SOLENGINE_UI_CHART_WIDGETS_HPP

#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <functional>
#include <string>
#include <vector>

namespace solengine::charts {

struct LineChartConfig {
    std::string title;
    std::string yUnit;
    float lineR{0.95f}, lineG{0.46f}, lineB{0.08f};
    float maR{0.94f}, maG{0.80f}, maB{0.36f};
    bool clampZeroToHundred{false};
    bool showMovingAverage{true};
    std::function<std::string(float)> formatValue;
};

struct HistogramConfig {
    std::string title;
    float barR{0.78f}, barG{0.62f}, barB{0.22f};
    float barHiR{1.00f}, barHiG{0.70f}, barHiB{0.22f};
    std::function<std::string(float)> formatBucket;
};

/// Draws a circular radial gauge with percentage/value center readout.
void drawDonutGauge(
    eatsbits::ui::BatchRenderer2D& r,
    float cx, float cy,
    float outerRadius, float thickness,
    float ratio01,
    float fillR, float fillG, float fillB,
    const std::string& centerValue,
    const std::string& subtitle
);

/// Draws a recessed line + gradient area chart with optional moving-average curve and hover tooltip.
void drawLineAreaChart(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::vector<float>& values,
    const std::vector<float>& movingAvg,
    const LineChartConfig& cfg,
    float mouseX, float mouseY
);

/// Draws a binned vertical bar histogram with hover highlight and tooltip.
void drawHistogram(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::vector<float>& rawValues,
    int binCount,
    const HistogramConfig& cfg,
    float mouseX, float mouseY
);

/// Draws a compact sparkline with translucent fill and glowing terminal marker.
void drawSparkline(
    eatsbits::ui::BatchRenderer2D& r,
    float x, float y, float w, float h,
    const std::vector<float>& values,
    float colR, float colG, float colB,
    bool clampZeroToHundred = true
);

} // namespace solengine::charts

#endif // SOLENGINE_UI_CHART_WIDGETS_HPP
