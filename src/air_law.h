// How much air lies before a thing, by one law for everybody who draws outdoors round Kingsmere: the town, the hill, the country beyond and the finish,
// which changes the fog's colour for the sky's by exactly this share. The air is thickest over the sea and the streets: from the hill one sees far.
#pragma once
#include <algorithm>
namespace trmod { namespace air {
constexpr float kLow = 1.f / (2.f * 45.f * 434.f);       // halved at forty-five metres over the sea
// k: by the way; how soon the first veil is complete, how thick it is; by the height. A film's own sets have their own plain fog.
inline void law(float clear, bool plain, float* k) {
    clear = (std::max)(clear, 1.f);
    if (plain) { k[0] = 1.f / clear; k[1] = k[2] = k[3] = 0; return; }
    k[0] = (.072f + (std::max)(0.f, 434000.f / clear - 1.01f)) / 434000.f;
    k[1] = 1.f / (std::max)(360000.f, clear);
    k[2] = .66f;
    k[3] = kLow;
}
}}
// high: how high both ends of the way stand over the sea, together; d: how long it is. What is left of the light.
#define AIR_LAW R"GLSL(
float air_way(float d, float high, vec4 k) { return d/(1.+k.w*clamp(high,0.,208000.)); }
float air_left(float way, vec4 k) { return exp(-way*k.x-k.z*(1.-exp(-way*k.y))); }
)GLSL"
