#include "Storage.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#include "Platform.h"

namespace {

const char* kSetupsFile = "saved_configs.txt";
const char* kSettingsFile = "settings.txt";

std::string bits(std::uint16_t mask)
{
    std::string text(9, '0');
    for (int n = 0; n <= 8; ++n)
        if ((mask >> n) & 1) text[n] = '1';
    return text;
}

std::uint16_t maskFromBits(const std::string& text)
{
    std::uint16_t mask = 0;
    for (int n = 0; n <= 8 && n < static_cast<int>(text.size()); ++n)
        if (text[n] == '1') mask |= static_cast<std::uint16_t>(1u << n);
    return mask;
}

// Number parsing that shrugs off a hand-edited or damaged file.
int toInt(const std::string& text, int fallback)
{
    try {
        return std::stoi(text);
    } catch (...) {
        return fallback;
    }
}

float toFloat(const std::string& text, float fallback)
{
    try {
        return std::stof(text);
    } catch (...) {
        return fallback;
    }
}

std::vector<std::string> split(const std::string& line, char separator)
{
    std::vector<std::string> parts;
    std::string part;
    std::istringstream stream(line);
    while (std::getline(stream, part, separator)) parts.push_back(part);
    return parts;
}

StartMode startFromInt(int value)
{
    return value >= 0 && value <= 3 ? static_cast<StartMode>(value) : StartMode::Auto;
}

std::vector<SavedSetup> readSetups(const std::string& path)
{
    std::vector<SavedSetup> setups;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::vector<std::string> f = split(line, '|');
        SavedSetup setup;

        if (f[0] == "v2" && f.size() >= 8) {
            // v2|name|birth bits|survival bits|cell size|gen per second|start mode|density
            setup.name = f[1];
            setup.birth = maskFromBits(f[2]);
            setup.survival = maskFromBits(f[3]);
            setup.cellSize = toInt(f[4], 5);
            setup.speed = toInt(f[5], 20);
            setup.start = startFromInt(toInt(f[6], 0));
            setup.density = toInt(f[7], 35);
        } else if (f.size() >= 3) {
            // Files from version 1: name|birth|survival|cell size|seconds per step|init mode
            setup.name = f[0];
            setup.birth = maskFromBits(f[1]);
            setup.survival = maskFromBits(f[2]);
            setup.cellSize = f.size() > 3 ? toInt(f[3], 10) : 10;
            const float seconds = f.size() > 4 ? toFloat(f[4], 0.15f) : 0.15f;
            setup.speed = seconds > 0.0f ? static_cast<int>(std::lround(1.0f / seconds)) : 20;
            static const int oldDensity[] = { 50, 25, 10, 5 };
            const int mode = f.size() > 5 ? toInt(f[5], 0) : 0;
            if (mode == 4) setup.start = StartMode::Seed;
            else if (mode == 5) setup.start = StartMode::Cluster;
            else {
                setup.start = StartMode::Random;
                setup.density = oldDensity[std::clamp(mode, 0, 3)];
            }
        } else {
            continue;
        }

        if (setup.name.empty()) continue;
        setup.cellSize = std::clamp(setup.cellSize, 1, 40);
        setup.speed = std::clamp(setup.speed, 1, 240);
        setup.density = std::clamp(setup.density, 1, 100);
        setups.push_back(setup);
    }
    return setups;
}

} // namespace

Storage::Storage() : m_dir(platform::userDataDir()) {}

std::vector<SavedSetup> Storage::loadSetups() const
{
    std::vector<SavedSetup> setups = readSetups(m_dir + kSetupsFile);
    // Version 1 kept this file beside the program. Pick it up once so nothing is lost.
    if (setups.empty() && !m_dir.empty()) {
        setups = readSetups(kSetupsFile);
        if (!setups.empty()) saveSetups(setups);
    }
    return setups;
}

void Storage::saveSetups(const std::vector<SavedSetup>& setups) const
{
    std::ofstream file(m_dir + kSetupsFile, std::ios::trunc);
    if (!file) return;
    for (const SavedSetup& s : setups) {
        file << "v2|" << s.name << '|' << bits(s.birth) << '|' << bits(s.survival) << '|'
             << s.cellSize << '|' << s.speed << '|' << static_cast<int>(s.start) << '|'
             << s.density << '\n';
    }
}

Settings Storage::loadSettings() const
{
    Settings settings;
    std::ifstream file(m_dir + kSettingsFile);
    if (!file) return settings;

    bool recognised = false;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);

        if (key == "birth") settings.birth = maskFromBits(value);
        else if (key == "survival") settings.survival = maskFromBits(value);
        else if (key == "cell_size") settings.cellSize = std::clamp(toInt(value, 5), 1, 40);
        else if (key == "speed") settings.speed = std::clamp(toInt(value, 20), 1, 240);
        else if (key == "start") settings.start = startFromInt(toInt(value, 0));
        else if (key == "density") settings.density = std::clamp(toInt(value, 35), 1, 100);
        else if (key == "wrap_edges") settings.wrapEdges = toInt(value, 0) != 0;
        else if (key == "palette") settings.palette = std::max(toInt(value, 0), 0);
        else if (key == "panels_visible") settings.panelsVisible = toInt(value, 1) != 0;
        else if (key == "window_width") settings.windowWidth = toInt(value, 0);
        else if (key == "window_height") settings.windowHeight = toInt(value, 0);
        else continue;
        recognised = true;
    }
    if (recognised) settings.firstRun = false;
    return settings;
}

void Storage::saveSettings(const Settings& s) const
{
    std::ofstream file(m_dir + kSettingsFile, std::ios::trunc);
    if (!file) return;
    file << "birth=" << bits(s.birth) << '\n'
         << "survival=" << bits(s.survival) << '\n'
         << "cell_size=" << s.cellSize << '\n'
         << "speed=" << s.speed << '\n'
         << "start=" << static_cast<int>(s.start) << '\n'
         << "density=" << s.density << '\n'
         << "wrap_edges=" << (s.wrapEdges ? 1 : 0) << '\n'
         << "palette=" << s.palette << '\n'
         << "panels_visible=" << (s.panelsVisible ? 1 : 0) << '\n'
         << "window_width=" << s.windowWidth << '\n'
         << "window_height=" << s.windowHeight << '\n';
}
