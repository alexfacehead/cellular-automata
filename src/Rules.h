#pragma once

#include <cstdint>
#include <string>
#include <vector>

// How a fresh world is filled in.
enum class StartMode { Auto = 0, Random = 1, Seed = 2, Cluster = 3 };

struct StartSpec {
    StartMode mode = StartMode::Random; // never Auto once resolved
    int density = 35;                   // percent of cells alive, used by Random
};

// An outer-totalistic 2D rule in B/S notation (e.g. Conway's Life is B3/S23).
struct Rule {
    std::string name = "Custom rule";
    std::string category;
    std::string description;
    std::uint16_t birth = 0;    // bit n set: a dead cell with n live neighbours is born
    std::uint16_t survival = 0; // bit n set: a live cell with n live neighbours survives
    StartSpec suggested;        // the start that shows this rule at its best

    bool born(int n) const { return (birth >> n) & 1; }
    bool survives(int n) const { return (survival >> n) & 1; }
    bool sameLogic(const Rule& other) const
    {
        return birth == other.birth && survival == other.survival;
    }

    std::string birthDigits() const;
    std::string survivalDigits() const;
    std::string notation() const; // "B3/S23"
};

std::uint16_t maskFromDigits(const std::string& digits);

const std::vector<Rule>& presetRules();
int findPreset(std::uint16_t birth, std::uint16_t survival); // -1 when no preset matches
