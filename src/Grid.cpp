#include "Grid.h"

#include <algorithm>
#include <random>

Grid::Grid()
{
    std::random_device device;
    m_rng = device() | 1u;
}

std::uint32_t Grid::random()
{
    // xorshift32: plenty for seeding a world, and fast enough for a million cells.
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return m_rng;
}

void Grid::resetCounters()
{
    m_generation = 0;
    m_population = 0;
    for (std::uint16_t age : m_age)
        if (age) ++m_population;
}

void Grid::resize(int width, int height, bool keepContent, int fillDensity)
{
    width = std::max(width, 1);
    height = std::max(height, 1);
    if (width == m_width && height == m_height) {
        if (!keepContent) clear();
        return;
    }

    std::vector<std::uint8_t> cells((width + 2) * (height + 2), 0);
    std::vector<std::uint16_t> age(width * height, 0);

    if (keepContent && m_width > 0 && m_height > 0) {
        // Keep the centre of the old world on the centre of the new one.
        const int dx = (width - m_width) / 2;
        const int dy = (height - m_height) / 2;

        if (fillDensity > 0) {
            const std::uint32_t threshold = static_cast<std::uint32_t>(std::min(fillDensity, 100)) * 10000u;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    const bool wasInside = x >= dx && x < dx + m_width && y >= dy && y < dy + m_height;
                    if (wasInside || random() % 1000000u >= threshold) continue;
                    cells[(y + 1) * (width + 2) + (x + 1)] = 1;
                    age[y * width + x] = 1;
                }
            }
        }
        for (int y = 0; y < m_height; ++y) {
            const int ny = y + dy;
            if (ny < 0 || ny >= height) continue;
            for (int x = 0; x < m_width; ++x) {
                const int nx = x + dx;
                if (nx < 0 || nx >= width) continue;
                cells[(ny + 1) * (width + 2) + (nx + 1)] = m_cells[index(x, y)];
                age[ny * width + nx] = m_age[y * m_width + x];
            }
        }
    }

    const long long generation = keepContent ? m_generation : 0;
    m_width = width;
    m_height = height;
    m_cells.swap(cells);
    m_age.swap(age);
    m_next.assign(m_cells.size(), 0);
    resetCounters();
    m_generation = generation;
}

void Grid::clear()
{
    std::fill(m_cells.begin(), m_cells.end(), 0);
    std::fill(m_age.begin(), m_age.end(), 0);
    m_generation = 0;
    m_population = 0;
}

void Grid::fillRandom(int densityPercent)
{
    clear();
    const std::uint32_t threshold =
        static_cast<std::uint32_t>(std::clamp(densityPercent, 0, 100)) * 10000u;
    for (int y = 0; y < m_height; ++y) {
        for (int x = 0; x < m_width; ++x) {
            if (random() % 1000000u < threshold) {
                m_cells[index(x, y)] = 1;
                m_age[y * m_width + x] = 1;
                ++m_population;
            }
        }
    }
}

void Grid::fillSeed()
{
    clear();
    setCell(m_width / 2, m_height / 2, true);
}

void Grid::fillCluster()
{
    clear();
    const int cx = m_width / 2;
    const int cy = m_height / 2;
    for (int y = cy - 3; y <= cy + 3; ++y)
        for (int x = cx - 3; x <= cx + 3; ++x)
            if (random() & 1u) setCell(x, y, true);
    // A clump that happens to come out empty would look like a broken button.
    if (m_population == 0) setCell(cx, cy, true);
}

bool Grid::alive(int x, int y) const
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height) return false;
    return m_cells[index(x, y)] != 0;
}

void Grid::setCell(int x, int y, bool alive)
{
    if (x < 0 || y < 0 || x >= m_width || y >= m_height) return;
    std::uint8_t& cell = m_cells[index(x, y)];
    if ((cell != 0) == alive) return;
    cell = alive ? 1 : 0;
    m_age[y * m_width + x] = alive ? 1 : 0;
    m_population += alive ? 1 : -1;
}

void Grid::step(const Rule& rule, bool wrapEdges)
{
    const int W = m_width;
    const int H = m_height;
    const int P = W + 2; // padded row length
    if (W == 0 || H == 0) return;

    // Fill the border: copies of the opposite edge when wrapping, dead otherwise.
    std::uint8_t* cells = m_cells.data();
    if (wrapEdges) {
        for (int y = 1; y <= H; ++y) {
            std::uint8_t* row = cells + y * P;
            row[0] = row[W];
            row[W + 1] = row[1];
        }
        std::copy(cells + H * P, cells + (H + 1) * P, cells);
        std::copy(cells + P, cells + 2 * P, cells + (H + 1) * P);
    } else {
        for (int y = 1; y <= H; ++y) {
            std::uint8_t* row = cells + y * P;
            row[0] = 0;
            row[W + 1] = 0;
        }
        std::fill(cells, cells + P, 0);
        std::fill(cells + (H + 1) * P, cells + (H + 2) * P, 0);
    }

    std::uint8_t next[2][9];
    for (int n = 0; n <= 8; ++n) {
        next[0][n] = rule.born(n) ? 1 : 0;
        next[1][n] = rule.survives(n) ? 1 : 0;
    }

    int population = 0;
    for (int y = 0; y < H; ++y) {
        const std::uint8_t* up = cells + y * P;
        const std::uint8_t* mid = up + P;
        const std::uint8_t* down = mid + P;
        std::uint8_t* out = m_next.data() + (y + 1) * P;
        std::uint16_t* age = m_age.data() + y * W;

        for (int x = 1; x <= W; ++x) {
            const int neighbours = up[x - 1] + up[x] + up[x + 1]
                                 + mid[x - 1] + mid[x + 1]
                                 + down[x - 1] + down[x] + down[x + 1];
            const std::uint8_t alive = next[mid[x]][neighbours];
            out[x] = alive;
            const std::uint16_t previous = age[x - 1];
            age[x - 1] = alive ? static_cast<std::uint16_t>(previous < 65535 ? previous + 1 : previous) : 0;
            population += alive;
        }
    }

    m_cells.swap(m_next);
    m_population = population;
    ++m_generation;
}
