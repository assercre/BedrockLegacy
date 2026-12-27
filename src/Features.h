#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <string_view>

namespace legacy {
enum class Feature : unsigned {
#define FEATURE(id,def,label,help) id,
#include "Toggles.inc"
#undef FEATURE
    diagnostics
};
using Mask=std::uint64_t;
constexpr Mask bit(Feature f){return Mask{1}<<static_cast<unsigned>(f);}
struct Spec{
    Feature id;
    bool initial;
    char const* key;
    char const* label;
    char const* help;
};
inline constexpr std::array features{
#define FEATURE(id,def,label,help) Spec{Feature::id,def,#id,label,help},
#include "Toggles.inc"
#undef FEATURE
};
static_assert(features.size()==44 && static_cast<unsigned>(Feature::diagnostics)==features.size());
inline constexpr Mask allFeatures=bit(Feature::diagnostics)-1;
inline constexpr Mask defaults=[]{
    Mask m=0;
    for(auto& f:features)if(f.initial)m|=bit(f.id);
    return m;
}();
constexpr bool has(Mask m,Feature f){return (m&bit(f))!=0;}
// One publication for the full selection. Never expose a partially applied preset.
inline std::atomic<Mask> activeFeatures{defaults};
inline bool enabled(Feature f){return has(activeFeatures.load(std::memory_order_relaxed),f);}
}
