#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Rules.h"

// A rule the user saved, together with the world settings it was saved with.
struct SavedSetup {
    std::string name;
    std::uint16_t birth = 0;
    std::uint16_t survival = 0;
    int cellSize = 5;
    int speed = 20; // generations per second
    StartMode start = StartMode::Auto;
    int density = 35;
};

// Everything remembered between runs.
struct Settings {
    std::uint16_t birth = 0x008;    // B3
    std::uint16_t survival = 0x00C; // S23
    int cellSize = 5;
    int speed = 20;
    StartMode start = StartMode::Auto;
    int density = 35;
    bool wrapEdges = false;
    int palette = 0;
    bool panelsVisible = true;
    int windowWidth = 0; // 0: pick a size that suits the screen
    int windowHeight = 0;
    bool firstRun = true;
};

class Storage
{
public:
    Storage();

    std::vector<SavedSetup> loadSetups() const;
    void saveSetups(const std::vector<SavedSetup>& setups) const;

    Settings loadSettings() const;
    void saveSettings(const Settings& settings) const;

private:
    std::string m_dir;
};
