// Editor-only surface classification and reference wind guidance.
// Mesh dynamics and runtime material definitions are deliberately separate.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace efx::environment {
enum class Material { Custom, Dirt, Grass, Ice, Rock, Sand, Snow, Water, Lava, Acid, Sludge, Sewage };
enum class Shape { Terrain, Ocean, Lake, Pool, River, Stream, Waterfall };
enum class Motion { Still, WindRipples, OpenOcean, Shoreline, Flowing, Falling };
struct Surface {
    Material material = Material::Custom;
    Shape shape = Shape::Terrain;
    Motion motion = Motion::Still;
    int seaState = 0;
};
inline bool liquid(Material m) { return m >= Material::Water && m <= Material::Sewage; }
inline bool seaStateApplies(const Surface& s) { return s.material == Material::Water && s.shape == Shape::Ocean; }
inline Motion defaultMotion(Shape s) {
    switch(s) {
        case Shape::Ocean: return Motion::OpenOcean;
        case Shape::River: case Shape::Stream: return Motion::Flowing;
        case Shape::Waterfall: return Motion::Falling;
        default: return Motion::Still;
    }
}
inline bool motionAllowed(Shape shape, Motion motion) {
    switch(shape) {
        case Shape::Terrain: return motion == Motion::Still;
        case Shape::Ocean: return motion == Motion::OpenOcean || motion == Motion::Shoreline;
        case Shape::Lake: case Shape::Pool: return motion == Motion::Still || motion == Motion::WindRipples;
        case Shape::River: case Shape::Stream: return motion == Motion::Flowing;
        case Shape::Waterfall: return motion == Motion::Falling;
    }
    return false;
}
inline void normalize(Surface& s) {
    if (s.material < Material::Custom || s.material > Material::Sewage) s.material = Material::Custom;
    if (!liquid(s.material)) s.shape = Shape::Terrain;
    else if (s.shape < Shape::Ocean || s.shape > Shape::Waterfall) s.shape = Shape::Ocean;
    if (!motionAllowed(s.shape, s.motion)) s.motion = defaultMotion(s.shape);
    s.seaState = std::clamp(s.seaState, 0, 9);
}
// Automatic flat-preview tints. Custom shader/texture takes precedence.
inline uint32_t baseColour(Material m) {
    constexpr uint32_t colours[] = {
        0xff969696u, 0xff557ea0u, 0xff548347u, 0xffe5d3b0u,
        0xff818187u, 0xff91bddeu, 0xfff8f2efu, 0xffb77830u,
        0xff2457eau, 0xff3acc9du, 0xff2b6961u, 0xff394c58u
    };
    int index = static_cast<int>(m);
    return colours[index >= 0 && index < 12 ? index : 0];
}
struct SeaState {
    const char* wavesM;
    float windMinKnots, windMaxKnots; // negative upper bound = open-ended
};
// WMO 3700 height groups; wind bands are illustrative artist reference
// estimates based on NOAA wind/wave guidance, not WMO wind definitions.
// Swell, fetch, duration and currents can decouple wind speed and sea state.
inline const SeaState& seaState(int code) {
    static constexpr SeaState table[] = {
        {"0", 0, 0.9f}, {"0-0.1", 1, 3}, {"0.1-0.5", 4, 6},
        {"0.5-1.25", 7, 16}, {"1.25-2.5", 17, 21},
        {"2.5-4", 22, 27}, {"4-6", 28, 33}, {"6-9", 34, 47},
        {"9-14", 48, 63}, {">14", 64, -1}
    };
    return table[std::clamp(code, 0, 9)];
}
// Use the editor's selected scale; WARS physical calibration is 35 units/m
// (display label remains legacy 10 units/ft). Radiant and SOF2 use their
// displayed scale. A knot is 1852 metres per hour.
inline float unitsPerKnot(float worldScale) {
    return (1852.0f/3600.0f) * (worldScale == 10.0f ? 35.0f : worldScale/0.3048f);
}
enum class Match { Green, Amber, Red };
inline Match windAgreement(float knots, const SeaState& state) {
    if (!std::isfinite(knots) || knots < 0) return Match::Red;
    if (knots >= state.windMinKnots && (state.windMaxKnots < 0 || knots <= state.windMaxKnots)) return Match::Green;
    const float distance = knots < state.windMinKnots ? state.windMinKnots-knots : knots-state.windMaxKnots;
    const float edge = knots < state.windMinKnots ? state.windMinKnots : state.windMaxKnots;
    return distance <= std::max(2.0f, edge*0.2f) ? Match::Amber : Match::Red;
}
} // namespace efx::environment
