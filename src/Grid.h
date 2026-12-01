#pragma once

#include <cstdint>
#include <vector>

#include "Rules.h"

// The world: a rectangle of cells, each dead or alive, plus how long each
// living cell has been alive (used for colouring).
class Grid
{
public:
    Grid();

    int width() const { return m_width; }
    int height() const { return m_height; }
    long long generation() const { return m_generation; }
    int population() const { return m_population; }

    // Changes the world size. With keepContent the existing cells stay put
    // around the centre and any newly exposed area is filled at random to
    // fillDensity percent (0 leaves it empty); otherwise the world is emptied.
    void resize(int width, int height, bool keepContent, int fillDensity = 0);

    void clear();
    void fillRandom(int densityPercent);
    void fillSeed();    // one live cell in the centre
    void fillCluster(); // a small random clump in the centre

    void step(const Rule& rule, bool wrapEdges);

    bool alive(int x, int y) const;
    void setCell(int x, int y, bool alive);

    // Row-major ages, width() * height() entries. 0 means dead.
    const std::vector<std::uint16_t>& ages() const { return m_age; }

private:
    int index(int x, int y) const { return (y + 1) * (m_width + 2) + (x + 1); }
    void resetCounters();
    std::uint32_t random();

    int m_width = 0;
    int m_height = 0;
    long long m_generation = 0;
    int m_population = 0;
    std::uint32_t m_rng;

    // Cells are stored with a one-cell border all round so the neighbour
    // count never has to check for the edge.
    std::vector<std::uint8_t> m_cells;
    std::vector<std::uint8_t> m_next;
    std::vector<std::uint16_t> m_age;
};
