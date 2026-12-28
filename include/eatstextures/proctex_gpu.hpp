#ifndef EATSTEXTURES_PROCTEX_GPU_HPP
#define EATSTEXTURES_PROCTEX_GPU_HPP

#include "eatstextures/field_ops.hpp"
#include <atomic>
#include <cstdint>
#include <string>

namespace eatstextures {

/**
 * Optional backend-agnostic GPU compute accelerator interface for eats_proctex.
 * Native WebGPU registers an implementation during BatchRenderer2D initialization;
 * WebGL2, software, and CLI builds leave it unset and seamlessly use CPU field_ops.
 */
class IProcTexGpuAccelerator {
public:
    virtual ~IProcTexGpuAccelerator() = default;

    [[nodiscard]] virtual bool isAvailable() const noexcept = 0;

    virtual bool generateFbm(uint32_t width, uint32_t height,
                             float scaleX, float scaleY,
                             int octaves, float persistence, float lacunarity,
                             const std::string& mode, uint32_t seed,
                             FloatField& out) = 0;

    virtual bool generateWorley(uint32_t width, uint32_t height,
                                float scaleX, float scaleY,
                                float jitter, const std::string& mode,
                                const std::string& metric, uint32_t seed,
                                FloatField& out) = 0;

    virtual bool opBlur(const FloatField& src, float radius, FloatField& out) = 0;

    virtual bool computeAmbientOcclusion(const FloatField& heightField,
                                         int radius, float intensity,
                                         FloatField& out) = 0;
};

namespace detail {
inline std::atomic<IProcTexGpuAccelerator*>& globalProcTexGpuAccelSlot() noexcept {
    static std::atomic<IProcTexGpuAccelerator*> slot{nullptr};
    return slot;
}
} // namespace detail

inline void setGlobalProcTexGpuAccelerator(IProcTexGpuAccelerator* accel) noexcept {
    detail::globalProcTexGpuAccelSlot().store(accel, std::memory_order_release);
}

[[nodiscard]] inline IProcTexGpuAccelerator* getGlobalProcTexGpuAccelerator() noexcept {
    return detail::globalProcTexGpuAccelSlot().load(std::memory_order_acquire);
}

} // namespace eatstextures

#endif // EATSTEXTURES_PROCTEX_GPU_HPP
