#include "Palette.h"

#include <algorithm>
#include <cmath>

const Rgb kDeadColor = { 7, 8, 12 };

namespace {

const int kStopAges[5] = { 1, 3, 15, 40, 80 };

Rgb mix(Rgb a, Rgb b, float t)
{
    auto channel = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(std::lround(x + (y - x) * t));
    };
    return { channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b) };
}

Rgb colorForAge(const Palette& palette, float age)
{
    if (age <= kStopAges[0]) return palette.stops[0];
    for (int i = 1; i < 5; ++i) {
        if (age <= kStopAges[i]) {
            const float t = (age - kStopAges[i - 1]) / static_cast<float>(kStopAges[i] - kStopAges[i - 1]);
            return mix(palette.stops[i - 1], palette.stops[i], t);
        }
    }
    return palette.stops[4];
}

} // namespace

const std::vector<Palette>& palettes()
{
    static const std::vector<Palette> all = {
        // The original look: white, cyan, blue, purple, fading to a deep violet.
        { "Aurora", { { 255, 255, 255 }, { 80, 235, 255 }, { 45, 115, 255 }, { 130, 70, 240 }, { 96, 42, 165 } } },
        { "Ember",  { { 255, 255, 255 }, { 255, 228, 120 }, { 255, 140, 40 },  { 225, 55, 45 },  { 130, 25, 60 } } },
        { "Moss",   { { 255, 255, 255 }, { 200, 250, 120 }, { 70, 200, 110 },  { 20, 140, 135 }, { 25, 80, 130 } } },
        { "Candy",  { { 255, 255, 255 }, { 255, 190, 225 }, { 250, 100, 170 }, { 170, 90, 240 }, { 80, 110, 235 } } },
        { "Mono",   { { 255, 255, 255 }, { 225, 229, 238 }, { 165, 172, 188 }, { 110, 117, 135 }, { 72, 78, 94 } } },
    };
    return all;
}

void buildPaletteLut(const Palette& palette, std::uint8_t lut[kPaletteLutSize][4])
{
    lut[0][0] = kDeadColor.r;
    lut[0][1] = kDeadColor.g;
    lut[0][2] = kDeadColor.b;
    lut[0][3] = 255;
    for (int age = 1; age < kPaletteLutSize; ++age) {
        const Rgb c = colorForAge(palette, static_cast<float>(age));
        lut[age][0] = c.r;
        lut[age][1] = c.g;
        lut[age][2] = c.b;
        lut[age][3] = 255;
    }
}

Rgb samplePalette(const Palette& palette, float t)
{
    // Spread the stops evenly so every colour gets room in a small swatch.
    t = std::clamp(t, 0.0f, 1.0f) * 4.0f;
    const int i = std::min(static_cast<int>(t), 3);
    return mix(palette.stops[i], palette.stops[i + 1], t - static_cast<float>(i));
}
