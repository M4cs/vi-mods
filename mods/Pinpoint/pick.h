#pragma once
#include <cmath>
#include <cstdint>

namespace pinpoint {
using Address = std::uintptr_t;
struct alignas(16) Point { float x, y, z, w; };
struct Pick {
    Address handler{}, viewport{};
    uint32_t generation{};
    bool road{};
};
struct Pending {
    Pick key{};
    Point projected{};
    uint64_t time{};
};
enum class Result { pass, native, missing, stale };

inline bool usable(Point p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
           std::abs(p.x) < 50000 && std::abs(p.y) < 50000 && std::abs(p.z) < 5000 &&
           (p.x != 0 || p.y != 0 || p.z != 0);
}

// Consume one sample only. Never guess a location from an unrelated request,
// an icon, a missing camera, or a result arriving after a long menu stall.
inline Result choose(Pending p, Pick current, Point gpu, uint64_t now) {
    if (!p.key.road || !current.road || !current.handler || !current.viewport ||
        p.key.handler != current.handler || p.key.viewport != current.viewport ||
        p.key.generation != current.generation || now - p.time > 1200 ||
        !usable(p.projected)) return Result::pass;
    if (!usable(gpu)) return Result::missing;
    float dx = p.projected.x - gpu.x, dy = p.projected.y - gpu.y;
    // Keep the original surface height and small perspective differences.
    return dx*dx + dy*dy > 24.f*24.f ? Result::stale : Result::native;
}
}
