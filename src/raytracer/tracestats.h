#pragma once
#include <cstdint>

// Opt-in diagnostic build. Ordinary Release timings exclude per-ray counter updates.
struct TraceStats {
    std::uint64_t primary = 0, shadow = 0, reflected = 0;
    std::uint64_t boxes = 0, triangles = 0, analytics = 0;
};
inline thread_local TraceStats stats;
inline void countTrace(std::uint64_t& counter) {
#ifdef RAYTRACE_STATS
    ++counter;
#else
    (void)counter;
#endif
}
