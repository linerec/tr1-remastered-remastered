// Westborough in sectors. Y increases downwards. Keep the relief independent
// of the renderer so an editor can sample it at any position, including gaps
// between visible rooms. Existing room floors and collisions take precedence.
#pragma once
#include <cmath>
#include <vector>

namespace trmod { namespace land {
inline float high(float a, float b) { return a > b ? a : b; }
inline float low(float a, float b) { return a < b ? a : b; }
inline float ramp(float a, float b, float x) {
    float t = low(1.f, high(0.f, (x - a) / (b - a)));
    return t * t * (3.f - 2.f * t);
}
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float outside(float x, float z, float l, float b, float r, float t) {
    const float dx = high(0.f, high(l - x, x - r)), dz = high(0.f, high(b - z, z - t));
    return sqrtf(dx * dx + dz * dz);
}
// Render a deep reserve under existing streets. Their rooms can disappear
// individually with portal culling. Keep a continuous surface behind them.
// Coordinates here refer to the lower cell corner.
inline bool surfaced(int x, int z) {
    if (x>=12 && x<171 && z>=80 && z<248) {
        if (z<128 && x>=148) return false;  // cove
        if (z<92 && x>=100) return false;   // church and shore
        return true;
    }
    return (x>=12 && x<72 && z>=248 && z<458) ||
           (x>=-18 && x<12 && z>=152 && z<182);
}
struct Sample { float y, water; };
inline Sample sample(float x, float z) {
    // Three overlapping reserves: estate and coast, town, the A-road and inn.
    const float town = outside(x,z,12,78,171,248);
    const float manor = outside(x,z,0,-10,170,80);
    const float inn = outside(x,z,-18,152,12,182);
    const float road = outside(x,z,12,247,72,458);
    const float d = low(low(town,manor), low(inn,road));
    const float distanceBlend = ramp(48.f, 270.f, d);
    const float contours = .43f * sinf(.044f*x + .018f*z) + .29f * cosf(.057f*z - .036f*x)
                         + .19f * cosf(.082f*x + .029f*z) + .09f * sinf(.134f*z + .062f*x);
    float hills = (9300.f + 6700.f * contours) * ramp(0.f, 31.f, d);
    hills += distanceBlend * (20500.f + 17200.f * sinf(.017f*x + .012f*z) * cosf(.014f*z - .009f*x));
    // The edge of the old western pasture rises to about 35 clicks.
    const float pasture = ramp(75,87,z) * (1.f - ramp(232,253,z)) * ramp(4,30,-x+12);
    hills = high(hills, 9550.f * pasture * ramp(0,21,inn) * (1.f - ramp(0,22,-19-x)));
    float y = 2784.f - hills;
    // Retain the existing east coast and round it off beyond the old map.
    float coast = mix(148.f, 171.f, ramp(115,138,z));
    coast -= ramp(248,288,z) * (10.f + 4.f*sinf(z*.055f) + 6.f*sinf(z*.013f));
    y = mix(y, 7600.f, ramp(coast-5,coast+2,x));
    // Continue the Wend out of the city. The original calm water finishes
    // at x=-19. Upstream the river narrows and bends into the downs.
    const float u = high(0.f, -19.f - x);
    const float bend = ramp(0,60,u) * (18.f*sinf(.052f*u) + 38.f*sinf(.015f*u));
    const float channel = fabsf(z - 140.f - bend) - mix(10.f, 4.f, ramp(0,105,u));
    const float valley = ramp(0,23,channel);
    const float bank = mix(5200.f, 2750.f, ramp(0,2.5f,channel));
    if (x < 12.f) y = mix(bank,y,valley);
    if (x >= 12.f && z >= 130.f && z <= 150.f) y = high(y, 6200.f);
    const float water = x < -19.f ? 1.f - ramp(-.7f,.5f,channel) : 0.f;
    return {y,water};
}
// Unit spacing through the rooms, expanding out to distant ridges.
// Both sides of every cell use identical vertices, including LOD boundaries.
inline std::vector<int> axis(int first, int last) {
    std::vector<int> v;
    for (int i = 4096; i > 0; i /= 2)
        if (i >= 64) for (int j = 0; j < 12; ++j) v.push_back(first - i + i*j/24);
    for (int x = first - 32; x <= last + 32; ++x) v.push_back(x);
    for (int i = 64; i <= 4096; i *= 2)
        for (int j = 11; j >= 0; --j) v.push_back(last + i - i*j/24);
    return v;
}
}} // namespace trmod::land
