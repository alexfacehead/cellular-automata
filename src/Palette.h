#pragma once

#include <cstdint>
#include <vector>

// Cells are coloured by how long they have been alive: newborn cells take the
// first colour, and the colour then drifts through the others as the cell ages.
struct Rgb {
    std::uint8_t r, g, b;
};

struct Palette {
    const char* name;
    Rgb stops[5]; // colour at ages 1, 3, 15, 40 and 80+
};

constexpr int kPaletteLutSize = 81; // index is min(age, 80); entry 0 is a dead cell
extern const Rgb kDeadColor;

const std::vector<Palette>& palettes();

// Fills lut[age] with RGBA bytes.
void buildPaletteLut(const Palette& palette, std::uint8_t lut[kPaletteLutSize][4]);

// Colour at a position 0..1 along the palette, for drawing swatches.
Rgb samplePalette(const Palette& palette, float t);
