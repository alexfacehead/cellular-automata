#include "App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>

#include "Platform.h"

namespace {

const char* kTitle = "Cellular Automata";
const float kSidebarWidth = 312;
const float kBarHeight = 60;
const float kPad = 16;
const unsigned kMinWidth = 880;
const unsigned kMinHeight = 600;

const int kCellSizes[] = { 1, 2, 3, 5, 10, 15, 20 };
const int kCellSizeCount = 7;
const int kSpeeds[] = { 1, 2, 3, 5, 8, 12, 20, 30, 45, 60, 90, 120, 180, 240 };
const int kSpeedCount = 14;

// Control ids. Groups of related controls get a block of ids each.
enum Id {
    ID_CANVAS = 1,
    ID_HELP,
    ID_HIDE_PANELS,
    ID_SHOW_PANELS,
    ID_SAVE,
    ID_PLAY,
    ID_STEP,
    ID_RESTART,
    ID_CLEAR,
    ID_SPEED,
    ID_DENSITY,
    ID_FULLSCREEN,
    ID_SCROLLBAR,
    ID_HELP_CLOSE,
    ID_HELP_CARD,
    ID_START = 100,
    ID_CELL = 120,
    ID_EDGES = 140,
    ID_PALETTE = 160,
    ID_BIRTH = 200,
    ID_SURVIVAL = 220,
    ID_ROW = 1000,
    ID_ROW_DELETE = 5000,
};

int nearestIndex(const int* values, int count, int value)
{
    int best = 0;
    for (int i = 1; i < count; ++i)
        if (std::abs(values[i] - value) < std::abs(values[best] - value)) best = i;
    return best;
}

std::string withCommas(long long value)
{
    std::string digits = std::to_string(value);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
    return digits;
}

std::string upper(std::string text)
{
    for (char& c : text)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return text;
}

sf::Color toColor(Rgb c) { return { c.r, c.g, c.b }; }

const char* kCustomDescription =
    "Your own rule. Switch the numbers below on or off and watch what changes.";

} // namespace

// ---------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------

App::App() : m_ui(m_window, m_font)
{
    m_settings = m_storage.loadSettings();
    m_saved = m_storage.loadSetups();

    m_settings.cellSize = kCellSizes[nearestIndex(kCellSizes, kCellSizeCount, m_settings.cellSize)];
    m_settings.speed = kSpeeds[nearestIndex(kSpeeds, kSpeedCount, m_settings.speed)];
    m_settings.palette = std::clamp(m_settings.palette, 0, static_cast<int>(palettes().size()) - 1);

    m_rule.birth = m_settings.birth;
    m_rule.survival = m_settings.survival;
    identifyRule();

    buildPaletteLut(palettes()[static_cast<std::size_t>(m_settings.palette)], m_lut);
    rebuildRows();
}

int App::run()
{
    const std::string fontPath = platform::resourceDir() + "arial.ttf";
    if (!m_font.loadFromFile(fontPath)) {
        std::cerr << "Cellular Automata could not load its font (" << fontPath << ").\n"
                  << "Keep the 'resources' folder next to the program.\n";
        return 1;
    }

    createWindow(false);
    updateDisplay();
    updateLayout();
    restartWorld();
    if (m_settings.firstRun)
        showToast("Drag on the world to draw  \xC2\xB7  press ? for shortcuts", 7.0f);

#ifdef CA_DEVTOOLS
    devInit();
#endif

    sf::Clock frameClock;
    while (m_window.isOpen()) {
        float dt = frameClock.restart().asSeconds();
        dt = std::min(dt, 0.1f);
#ifdef CA_DEVTOOLS
        if (!m_devScript.empty()) dt = 1.0f / 60.0f;
        devBeforeEvents();
#endif
        m_input.dt = dt;
        m_mouseIdle += dt;

        pollEvents();
        if (!m_window.isOpen()) break;

        updateDisplay();
        updateLayout();
        simulate(dt);
        draw();
#ifdef CA_DEVTOOLS
        devAfterDraw();
#endif
        m_window.display();

        if (m_toastLife > 0) m_toastAge += dt;
        if (m_settingsDirty) {
            m_settingsDirtyAge += dt;
            if (m_settingsDirtyAge > 0.8f) flushSettings();
        }

        // Vertical sync normally paces the loop. Where it is unavailable,
        // do not spin a whole CPU core redrawing thousands of frames a second.
        if (frameClock.getElapsedTime().asMilliseconds() < 3) sf::sleep(sf::milliseconds(3));
    }

    flushSettings();
    return 0;
}

void App::createWindow(bool fullscreen)
{
    sf::ContextSettings context;
    context.antialiasingLevel = 4;

    m_points = platform::windowUsesPoints();
    // SFML units per interface unit: 1 where windows are measured in points.
    const float unit = m_points ? 1.0f : platform::contentScale(m_window);
    const sf::VideoMode desktop = sf::VideoMode::getDesktopMode();

    if (fullscreen) {
        m_window.create(desktop, kTitle, sf::Style::Fullscreen, context);
    } else {
        unsigned width = m_windowedSize.x, height = m_windowedSize.y;
        if (width == 0 || height == 0) {
            const float wantWidth = m_settings.windowWidth > 0 ? static_cast<float>(m_settings.windowWidth) : 1280.0f;
            const float wantHeight = m_settings.windowHeight > 0 ? static_cast<float>(m_settings.windowHeight) : 860.0f;
            const float minWidth = kMinWidth * unit, minHeight = kMinHeight * unit;
            const float maxWidth = std::max(minWidth, static_cast<float>(desktop.width) - 80.0f * unit);
            const float maxHeight = std::max(minHeight, static_cast<float>(desktop.height) - 150.0f * unit);
            width = static_cast<unsigned>(std::clamp(wantWidth * unit, minWidth, maxWidth));
            height = static_cast<unsigned>(std::clamp(wantHeight * unit, minHeight, maxHeight));
        }
        m_window.create(sf::VideoMode(width, height), kTitle, sf::Style::Default, context);

        // Some systems only report their display scaling once a window
        // exists. If it turns out different, size the window to match.
        const float actual = m_points ? 1.0f : platform::contentScale(m_window);
        if (actual != unit && m_windowedSize.x == 0)
            m_window.setSize({ static_cast<unsigned>(static_cast<float>(width) * actual / unit),
                               static_cast<unsigned>(static_cast<float>(height) * actual / unit) });
    }

    m_fullscreen = fullscreen;
    m_window.setVerticalSyncEnabled(true);
    platform::prepareWindow(m_window, kMinWidth, kMinHeight);

    m_hasHand = m_handCursor.loadFromSystem(sf::Cursor::Hand);
    m_hasCross = m_crossCursor.loadFromSystem(sf::Cursor::Cross);
    m_arrowCursor.loadFromSystem(sf::Cursor::Arrow);
    m_cursorShown = 0;
    m_windowSize = { 0, 0 }; // make updateDisplay() pick up the new window
}

// ---------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------

void App::pollEvents()
{
    m_input.pressed = m_input.released = false;
    m_input.rightPressed = m_input.rightReleased = false;
    m_input.wheel = 0;

    sf::Event event;
    while (m_window.pollEvent(event)) handleEvent(event);
#ifdef CA_DEVTOOLS
    for (const sf::Event& scripted : m_devPending) handleEvent(scripted);
    m_devPending.clear();
#endif
}

void App::handleEvent(const sf::Event& event)
{
    // SFML reports the mouse in its own window units; the interface works in points.
    const float toUnits = m_points ? 1.0f : 1.0f / m_scale;
    auto setMouse = [&](int x, int y) {
        const float nx = static_cast<float>(x) * toUnits, ny = static_cast<float>(y) * toUnits;
        if (nx != m_input.mouseX || ny != m_input.mouseY) m_mouseIdle = 0;
        m_input.mouseX = nx;
        m_input.mouseY = ny;
        m_input.mouseInside = true;
        // Follow every reported position while drawing, so a quick stroke
        // keeps its shape instead of being cut straight across.
        if (m_stroking) continueStroke();
    };

    switch (event.type) {
        case sf::Event::Closed:
            m_window.close();
            break;

        case sf::Event::Resized:
            // macOS enforces the minimum size itself; elsewhere, push back.
            if (!m_points && !m_fullscreen) {
                const unsigned minWidth = static_cast<unsigned>(kMinWidth * m_scale);
                const unsigned minHeight = static_cast<unsigned>(kMinHeight * m_scale);
                if (event.size.width < minWidth || event.size.height < minHeight)
                    m_window.setSize({ std::max(event.size.width, minWidth), std::max(event.size.height, minHeight) });
            }
            break;

        case sf::Event::LostFocus:
            // A button or key released while we were not looking never reports back.
            std::fill(std::begin(m_keyDown), std::end(m_keyDown), false);
            if (m_input.down) { m_input.down = false; m_input.released = true; }
            if (m_input.rightDown) { m_input.rightDown = false; m_input.rightReleased = true; }
            break;

        case sf::Event::MouseMoved:
            setMouse(event.mouseMove.x, event.mouseMove.y);
            break;

        case sf::Event::MouseEntered:
            m_input.mouseInside = true;
            break;

        case sf::Event::MouseLeft:
            m_input.mouseInside = false;
            break;

        case sf::Event::MouseButtonPressed:
            setMouse(event.mouseButton.x, event.mouseButton.y);
            if (event.mouseButton.button == sf::Mouse::Left) m_input.down = m_input.pressed = true;
            if (event.mouseButton.button == sf::Mouse::Right) m_input.rightDown = m_input.rightPressed = true;
            break;

        case sf::Event::MouseButtonReleased:
            setMouse(event.mouseButton.x, event.mouseButton.y);
            if (event.mouseButton.button == sf::Mouse::Left && m_input.down) {
                m_input.down = false;
                m_input.released = true;
            }
            if (event.mouseButton.button == sf::Mouse::Right && m_input.rightDown) {
                m_input.rightDown = false;
                m_input.rightReleased = true;
            }
            break;

        case sf::Event::MouseWheelScrolled:
            if (event.mouseWheelScroll.wheel == sf::Mouse::VerticalWheel) m_input.wheel += event.mouseWheelScroll.delta;
            break;

        case sf::Event::KeyPressed: {
            const int code = event.key.code;
            bool repeat = false;
            if (code >= 0 && code < sf::Keyboard::KeyCount) {
                repeat = m_keyDown[code];
                m_keyDown[code] = true;
            }
            handleKey(event.key, repeat);
            break;
        }

        case sf::Event::KeyReleased:
            if (event.key.code >= 0 && event.key.code < sf::Keyboard::KeyCount) m_keyDown[event.key.code] = false;
            break;

        default:
            break;
    }
}

void App::handleKey(const sf::Event::KeyEvent& key, bool repeat)
{
    using K = sf::Keyboard;

    if (key.control || key.system) {
        // Ctrl+S / Cmd+S saves; every other chord belongs to the system.
        if (key.code == K::S && !repeat) saveCurrentSetup();
        return;
    }
    if (key.alt) return;

    if (m_helpOpen) {
        if (!repeat && (key.code == K::Escape || key.code == K::Slash || key.code == K::H || key.code == K::F1
                        || key.code == K::Enter || key.code == K::Space))
            m_helpOpen = false;
        return;
    }

    // Keys worth repeating while held.
    switch (key.code) {
        case K::Right:
        case K::N:
        case K::Period:
            stepOnce();
            return;
        case K::Up:
            selectNeighbour(-1);
            return;
        case K::Down:
            selectNeighbour(1);
            return;
        case K::Equal:
        case K::Add:
            nudgeSpeed(1);
            return;
        case K::Hyphen:
        case K::Subtract:
            nudgeSpeed(-1);
            return;
        default:
            break;
    }
    if (repeat) return;

    switch (key.code) {
        case K::Space:
        case K::P:
            togglePlay();
            break;
        case K::R:
            restartWorld();
            break;
        case K::C:
            clearWorld();
            break;
        case K::S:
            saveCurrentSetup();
            break;
        case K::LBracket:
            nudgeCellSize(-1);
            break;
        case K::RBracket:
            nudgeCellSize(1);
            break;
        case K::Tab:
        case K::M:
            togglePanels();
            break;
        case K::F:
        case K::F11:
            toggleFullscreen();
            break;
        case K::Slash:
        case K::H:
        case K::F1:
            m_helpOpen = true;
            break;
        case K::Escape:
            if (m_fullscreen || platform::isFullscreen(m_window)) toggleFullscreen();
            else if (!m_settings.panelsVisible) togglePanels();
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// Per-frame updates
// ---------------------------------------------------------------------------

void App::updateDisplay()
{
    const sf::Vector2u size = m_window.getSize();
    const float scale = platform::contentScale(m_window);
    if (size != m_windowSize || scale != m_scale) {
        m_windowSize = size;
        m_scale = scale;
        platform::windowChanged(m_window);
    }
    m_width = m_points ? static_cast<float>(size.x) : static_cast<float>(size.x) / m_scale;
    m_height = m_points ? static_cast<float>(size.y) : static_cast<float>(size.y) / m_scale;
}

// A view that shows interface rectangle r, pixel for pixel, clipped to r.
sf::View App::viewFor(Rect r) const
{
    const float left = std::round(r.x * m_scale);
    const float top = std::round(r.y * m_scale);
    const float width = std::max(std::round(r.right() * m_scale) - left, 1.0f);
    const float height = std::max(std::round(r.bottom() * m_scale) - top, 1.0f);

    sf::View view(sf::FloatRect(left / m_scale, top / m_scale, width / m_scale, height / m_scale));

    // SFML sizes the viewport from the window size it knows about. On macOS
    // that is in points while the real surface is m_scale times larger, so the
    // viewport is given in real pixels relative to that smaller size, measured
    // from the bottom of the surface as OpenGL does.
    const float sfWidth = static_cast<float>(m_windowSize.x);
    const float sfHeight = static_cast<float>(m_windowSize.y);
    float viewportTop = top;
    if (m_points) viewportTop += sfHeight - std::round(sfHeight * m_scale);

    // SFML converts with int(0.5 + x), which truncates negatives the wrong
    // way; nudge each value so it lands on the intended pixel.
    auto exact = [](float pixels) { return pixels > 0 ? pixels - 0.25f : pixels - 0.75f; };
    view.setViewport(sf::FloatRect(exact(left) / sfWidth, exact(viewportTop) / sfHeight,
                                   exact(width) / sfWidth, exact(height) / sfHeight));
    return view;
}

void App::updateLayout()
{
    if (m_settings.panelsVisible) {
        m_sidebar = { 0, 0, kSidebarWidth, m_height };
        m_bar = { kSidebarWidth, m_height - kBarHeight, m_width - kSidebarWidth, kBarHeight };
        m_canvas = { kSidebarWidth, 0, m_width - kSidebarWidth, m_height - kBarHeight };
    } else {
        m_sidebar = m_bar = {};
        m_canvas = { 0, 0, m_width, m_height };
    }

    // The world always fills the canvas with whole cells.
    const float cell = static_cast<float>(m_settings.cellSize);
    const int columns = std::max(4, static_cast<int>(std::floor(m_canvas.w / cell)));
    const int rows = std::max(4, static_cast<int>(std::floor(m_canvas.h / cell)));
    if (columns != m_grid.width() || rows != m_grid.height()) {
        // A random soup grows to fill a bigger window; anything the user
        // drew, or a single seed, is simply given more room.
        const StartSpec start = resolvedStart();
        const bool soup = start.mode == StartMode::Random && !m_handEdited;
        m_grid.resize(columns, rows, true, soup ? start.density : 0);
        m_textureDirty = true;
    }
    m_gridRect.w = columns * cell;
    m_gridRect.h = rows * cell;
    m_gridRect.x = m_ui.snap(m_canvas.x + (m_canvas.w - m_gridRect.w) * 0.5f);
    m_gridRect.y = m_ui.snap(m_canvas.y + (m_canvas.h - m_gridRect.h) * 0.5f);
}

void App::simulate(float dt)
{
    if (!m_playing) {
        m_stepDebt = 0;
        return;
    }
    const float speed = static_cast<float>(m_settings.speed);
    m_stepDebt = std::min(m_stepDebt + dt * speed, speed * 0.25f + 1.0f);

    // Never let a huge world at a high speed make the interface unresponsive.
    sf::Clock budget;
    while (m_stepDebt >= 1.0f) {
        m_grid.step(m_rule, m_settings.wrapEdges);
        m_stepDebt -= 1.0f;
        m_textureDirty = true;
        if (budget.getElapsedTime().asMilliseconds() >= 12) {
            m_stepDebt = 0;
            break;
        }
    }
}

void App::updateCursor()
{
    int wanted = 1;
    if (m_ui.wantsHandCursor() && m_hasHand) wanted = 2;
    else if (m_wantCross && m_hasCross) wanted = 3;
    if (wanted == m_cursorShown) return;
    m_cursorShown = wanted;
    m_window.setMouseCursor(wanted == 2 ? m_handCursor : wanted == 3 ? m_crossCursor : m_arrowCursor);
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

StartSpec App::resolvedStart() const
{
    if (m_settings.start == StartMode::Auto) return m_rule.suggested;
    return { m_settings.start, m_settings.density };
}

void App::restartWorld()
{
    const StartSpec start = resolvedStart();
    switch (start.mode) {
        case StartMode::Seed:
            m_grid.fillSeed();
            break;
        case StartMode::Cluster:
            m_grid.fillCluster();
            break;
        default:
            m_grid.fillRandom(start.density);
            break;
    }
    m_handEdited = false;
    m_stepDebt = 0;
    m_textureDirty = true;
}

void App::clearWorld()
{
    m_grid.clear();
    m_handEdited = true;
    m_playing = false; // nothing would happen anyway; wait for the user to draw
    m_textureDirty = true;
}

void App::togglePlay() { m_playing = !m_playing; }

void App::stepOnce()
{
    m_playing = false;
    m_grid.step(m_rule, m_settings.wrapEdges);
    m_textureDirty = true;
}

// Works out which preset or saved rule the current B/S numbers correspond to.
void App::identifyRule()
{
    const int preset = findPreset(m_rule.birth, m_rule.survival);
    if (preset >= 0) {
        m_rule = presetRules()[static_cast<std::size_t>(preset)];
        m_presetIndex = preset;
        m_savedIndex = -1;
        return;
    }

    m_presetIndex = -1;
    m_savedIndex = -1;
    for (int i = 0; i < static_cast<int>(m_saved.size()); ++i) {
        if (m_saved[static_cast<std::size_t>(i)].birth == m_rule.birth
            && m_saved[static_cast<std::size_t>(i)].survival == m_rule.survival) {
            m_savedIndex = i;
            break;
        }
    }
    m_rule.category.clear();
    if (m_savedIndex >= 0) {
        m_rule.name = m_saved[static_cast<std::size_t>(m_savedIndex)].name;
        m_rule.description = "One of your saved rules.";
    } else {
        m_rule.name = "Custom rule";
        m_rule.description = kCustomDescription;
    }
}

void App::selectPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presetRules().size())) return;
    m_rule = presetRules()[static_cast<std::size_t>(index)];
    m_presetIndex = index;
    m_savedIndex = -1;
    m_playing = true;
    m_revealSelection = true;
    restartWorld();
    markSettingsDirty();
}

void App::selectSaved(int index)
{
    if (index < 0 || index >= static_cast<int>(m_saved.size())) return;
    const SavedSetup& setup = m_saved[static_cast<std::size_t>(index)];

    m_rule.birth = setup.birth;
    m_rule.survival = setup.survival;
    identifyRule(); // picks up the description and suggested start of a matching preset
    m_rule.name = setup.name;
    m_presetIndex = -1;
    m_savedIndex = index;

    m_settings.speed = kSpeeds[nearestIndex(kSpeeds, kSpeedCount, setup.speed)];
    m_settings.start = setup.start;
    m_settings.density = setup.density;
    m_settings.cellSize = kCellSizes[nearestIndex(kCellSizes, kCellSizeCount, setup.cellSize)];
    updateLayout();

    m_playing = true;
    m_revealSelection = true;
    restartWorld();
    markSettingsDirty();
}

void App::selectNeighbour(int direction)
{
    std::vector<int> selectable;
    int current = -1;
    for (int i = 0; i < static_cast<int>(m_rows.size()); ++i) {
        const ListRow& row = m_rows[static_cast<std::size_t>(i)];
        if (row.kind == ListRow::Header) continue;
        if ((row.kind == ListRow::Preset && row.index == m_presetIndex)
            || (row.kind == ListRow::Saved && row.index == m_savedIndex))
            current = static_cast<int>(selectable.size());
        selectable.push_back(i);
    }
    if (selectable.empty()) return;

    const int count = static_cast<int>(selectable.size());
    int next;
    if (current < 0) next = direction > 0 ? 0 : count - 1;
    else next = (current + direction + count) % count;

    const ListRow& row = m_rows[static_cast<std::size_t>(selectable[static_cast<std::size_t>(next)])];
    if (row.kind == ListRow::Preset) selectPreset(row.index);
    else selectSaved(row.index);
}

void App::toggleRuleBit(bool birth, int neighbours)
{
    std::uint16_t& mask = birth ? m_rule.birth : m_rule.survival;
    mask ^= static_cast<std::uint16_t>(1u << neighbours);
    identifyRule();
    m_revealSelection = m_presetIndex >= 0 || m_savedIndex >= 0;
    markSettingsDirty();
}

void App::setCellSize(int size)
{
    if (size == m_settings.cellSize) return;
    m_settings.cellSize = size;
    updateLayout();
    restartWorld();
    markSettingsDirty();
}

void App::nudgeCellSize(int direction)
{
    const int index = nearestIndex(kCellSizes, kCellSizeCount, m_settings.cellSize);
    setCellSize(kCellSizes[std::clamp(index + direction, 0, kCellSizeCount - 1)]);
}

void App::nudgeSpeed(int direction)
{
    const int index = nearestIndex(kSpeeds, kSpeedCount, m_settings.speed);
    const int next = kSpeeds[std::clamp(index + direction, 0, kSpeedCount - 1)];
    if (next != m_settings.speed) {
        m_settings.speed = next;
        markSettingsDirty();
    }
    showToast(std::to_string(m_settings.speed) + " generations per second", 1.2f);
}

void App::setStart(StartMode mode)
{
    if (mode == m_settings.start) return;
    // Switching from Auto to Random keeps whatever density Auto was using.
    if (mode == StartMode::Random && m_settings.start == StartMode::Auto
        && m_rule.suggested.mode == StartMode::Random)
        m_settings.density = m_rule.suggested.density;
    m_settings.start = mode;
    restartWorld();
    markSettingsDirty();
}

void App::setDensity(int density)
{
    density = std::clamp(density, 1, 100);
    if (density == m_settings.density && m_settings.start == StartMode::Random) return;
    m_settings.density = density;
    m_settings.start = StartMode::Random;
    restartWorld();
    markSettingsDirty();
}

void App::setPalette(int index)
{
    if (index == m_settings.palette) return;
    m_settings.palette = index;
    buildPaletteLut(palettes()[static_cast<std::size_t>(index)], m_lut);
    m_textureDirty = true;
    markSettingsDirty();
}

void App::togglePanels()
{
    m_settings.panelsVisible = !m_settings.panelsVisible;
    m_mouseIdle = 0;
    markSettingsDirty();
}

void App::toggleFullscreen()
{
    if (platform::toggleFullscreen(m_window)) return;
    // No native full screen here: swap the window for a full-screen one.
    if (!m_fullscreen) m_windowedSize = m_window.getSize();
    createWindow(!m_fullscreen);
}

void App::saveCurrentSetup()
{
    SavedSetup setup;
    setup.birth = m_rule.birth;
    setup.survival = m_rule.survival;
    setup.cellSize = m_settings.cellSize;
    setup.speed = m_settings.speed;
    setup.start = m_settings.start;
    setup.density = m_settings.density;

    for (int i = 0; i < static_cast<int>(m_saved.size()); ++i) {
        const SavedSetup& other = m_saved[static_cast<std::size_t>(i)];
        const bool sameStart = other.start == setup.start
                               && (setup.start != StartMode::Random || other.density == setup.density);
        if (other.birth == setup.birth && other.survival == setup.survival
            && other.cellSize == setup.cellSize && other.speed == setup.speed && sameStart) {
            m_presetIndex = -1;
            m_savedIndex = i;
            m_rule.name = other.name;
            m_revealSelection = true;
            showToast("Already in My Rules");
            return;
        }
    }

    // Presets keep their name; anything else is named by its notation.
    const int preset = findPreset(m_rule.birth, m_rule.survival);
    const std::string base = preset >= 0 ? presetRules()[static_cast<std::size_t>(preset)].name : m_rule.notation();
    setup.name = base;
    for (int copy = 2;; ++copy) {
        const bool taken = std::any_of(m_saved.begin(), m_saved.end(),
                                       [&](const SavedSetup& other) { return other.name == setup.name; });
        if (!taken) break;
        setup.name = base + " (" + std::to_string(copy) + ")";
    }

    m_saved.push_back(setup);
    m_storage.saveSetups(m_saved);
    rebuildRows();

    m_presetIndex = -1;
    m_savedIndex = static_cast<int>(m_saved.size()) - 1;
    m_rule.name = setup.name;
    m_revealSelection = true;
    showToast("Saved to My Rules");
}

void App::deleteSaved(int index)
{
    if (index < 0 || index >= static_cast<int>(m_saved.size())) return;
    const std::string name = m_saved[static_cast<std::size_t>(index)].name;
    m_saved.erase(m_saved.begin() + index);
    m_storage.saveSetups(m_saved);
    rebuildRows();

    if (m_savedIndex == index) identifyRule();
    else if (m_savedIndex > index) --m_savedIndex;
    showToast("Removed \xE2\x80\x9C" + name + "\xE2\x80\x9D");
}

void App::showToast(const std::string& text, float seconds)
{
    m_toast = text;
    m_toastAge = 0;
    m_toastLife = seconds;
}

void App::markSettingsDirty()
{
    m_settingsDirty = true;
    m_settingsDirtyAge = 0;
}

void App::flushSettings()
{
    m_settings.birth = m_rule.birth;
    m_settings.survival = m_rule.survival;
    if (!m_fullscreen && !platform::isFullscreen(m_window) && m_width > 0) {
        m_settings.windowWidth = static_cast<int>(std::lround(m_width));
        m_settings.windowHeight = static_cast<int>(std::lround(m_height));
    }
    m_storage.saveSettings(m_settings);
    m_settingsDirty = false;
}

void App::rebuildRows()
{
    m_rows.clear();
    float y = 2;
    auto addHeader = [&](const std::string& label) {
        const float height = m_rows.empty() ? 30.0f : 34.0f;
        m_rows.push_back({ ListRow::Header, -1, label, y, height });
        y += height;
    };
    auto addItem = [&](ListRow::Kind kind, int index, const std::string& label) {
        m_rows.push_back({ kind, index, label, y, 28.0f });
        y += 28.0f;
    };

    if (!m_saved.empty()) {
        addHeader("My Rules");
        for (int i = 0; i < static_cast<int>(m_saved.size()); ++i)
            addItem(ListRow::Saved, i, m_saved[static_cast<std::size_t>(i)].name);
    }
    std::string category;
    const std::vector<Rule>& presets = presetRules();
    for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
        if (presets[static_cast<std::size_t>(i)].category != category) {
            category = presets[static_cast<std::size_t>(i)].category;
            addHeader(category);
        }
        addItem(ListRow::Preset, i, presets[static_cast<std::size_t>(i)].name);
    }
    m_listHeight = y + 10;
}

void App::revealSelection()
{
    for (const ListRow& row : m_rows) {
        const bool selected = (row.kind == ListRow::Preset && row.index == m_presetIndex)
                              || (row.kind == ListRow::Saved && row.index == m_savedIndex);
        if (!selected) continue;
        const float top = row.y - 34, bottom = row.y + row.height + 10;
        if (top < m_scrollTarget) m_scrollTarget = top;
        else if (bottom > m_scrollTarget + m_listViewHeight) m_scrollTarget = bottom - m_listViewHeight;
        return;
    }
}

// ---------------------------------------------------------------------------
// Drawing on the world
// ---------------------------------------------------------------------------

int App::brushSize() const
{
    // Keep the brush at least three points wide so tiny cells can still be drawn.
    if (m_settings.cellSize >= 3) return 1;
    return m_settings.cellSize == 2 ? 2 : 3;
}

bool App::cellAt(float x, float y, int& cellX, int& cellY) const
{
    const float cell = static_cast<float>(m_settings.cellSize);
    const int cx = static_cast<int>(std::floor((x - m_gridRect.x) / cell));
    const int cy = static_cast<int>(std::floor((y - m_gridRect.y) / cell));
    cellX = std::clamp(cx, 0, m_grid.width() - 1);
    cellY = std::clamp(cy, 0, m_grid.height() - 1);
    return cx == cellX && cy == cellY;
}

void App::paintCells(int cellX, int cellY, bool alive)
{
    const int size = brushSize();
    const int offset = (size - 1) / 2;
    for (int dy = 0; dy < size; ++dy)
        for (int dx = 0; dx < size; ++dx) m_grid.setCell(cellX - offset + dx, cellY - offset + dy, alive);
    m_handEdited = true;
    m_textureDirty = true;
}

void App::paintLine(int x0, int y0, int x1, int y1, bool alive)
{
    // Bresenham, so a fast drag leaves an unbroken line.
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        paintCells(x0, y0, alive);
        if (x0 == x1 && y0 == y1) break;
        const int doubled = 2 * error;
        if (doubled >= dy) { error += dy; x0 += sx; }
        if (doubled <= dx) { error += dx; y0 += sy; }
    }
}

void App::continueStroke()
{
    int cellX = 0, cellY = 0;
    cellAt(m_input.mouseX, m_input.mouseY, cellX, cellY);
    if (cellX == m_strokeX && cellY == m_strokeY) return;
    paintLine(m_strokeX, m_strokeY, cellX, cellY, m_strokeValue);
    m_strokeX = cellX;
    m_strokeY = cellY;
}

void App::updateCanvasInput()
{
    const Input& in = m_ui.input();
    int cellX = 0, cellY = 0;
    const bool overCell = cellAt(in.mouseX, in.mouseY, cellX, cellY);

    if (m_stroking) {
        continueStroke();
        // Keep the left-button stroke registered as the active control.
        if (!m_strokeRight) m_ui.hit(ID_CANVAS, m_canvas, false);
        if (!(m_strokeRight ? in.rightDown : in.down)) m_stroking = false;
        return;
    }
    if (m_helpOpen) return;

    // Called after every other control, so anything on top of the world wins the click.
    const Hit canvas = m_ui.hit(ID_CANVAS, m_canvas, false);
    const bool left = canvas.hovered && in.pressed && overCell;
    const bool right = !left && in.rightPressed && in.mouseInside && overCell
                       && m_canvas.contains(in.mouseX, in.mouseY) && m_ui.activeId() == 0;
    if (!left && !right) return;

    m_stroking = true;
    m_strokeRight = right;
    // Left drag draws, or erases if it starts on a live cell. Right drag always erases.
    m_strokeValue = left && !m_grid.alive(cellX, cellY);
    m_strokeX = cellX;
    m_strokeY = cellY;
    paintCells(cellX, cellY, m_strokeValue);
}

void App::uploadTexture()
{
    const unsigned width = static_cast<unsigned>(m_grid.width());
    const unsigned height = static_cast<unsigned>(m_grid.height());
    if (m_texture.getSize().x != width || m_texture.getSize().y != height) {
        if (!m_texture.create(width, height)) return;
        m_texture.setSmooth(false);
        m_pixels.resize(static_cast<std::size_t>(width) * height * 4);
        m_textureDirty = true;
    }
    if (!m_textureDirty) return;

    const std::vector<std::uint16_t>& ages = m_grid.ages();
    sf::Uint8* out = m_pixels.data();
    for (std::uint16_t age : ages) {
        std::memcpy(out, m_lut[std::min<int>(age, kPaletteLutSize - 1)], 4);
        out += 4;
    }
    m_texture.update(m_pixels.data());
    m_textureDirty = false;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void App::draw()
{
    const Rect whole{ 0, 0, m_width, m_height };
    m_window.setView(viewFor(whole));
    m_window.clear(theme::canvas);

    m_ui.beginFrame(m_input, m_scale);
    m_wantCross = false;
    if (m_helpOpen) m_ui.setInteractive(false);

    drawCanvas();
    if (m_settings.panelsVisible) {
        drawSidebar();
        drawTransport();
    }
    drawCanvasOverlays();
    updateCanvasInput();

    if (m_helpOpen) {
        m_ui.setInteractive(true);
        drawHelp();
    }
    m_ui.endFrame(whole);
    updateCursor();
}

void App::drawCanvas()
{
    uploadTexture();

    const float cell = static_cast<float>(m_settings.cellSize);
    sf::Sprite sprite(m_texture);
    sprite.setPosition(m_gridRect.x, m_gridRect.y);
    sprite.setScale(cell, cell);
    m_window.draw(sprite);

    // Thin gaps between cells once they are big enough to tell apart; on an
    // empty world the same lines show up as a faint grid to draw on.
    if (m_settings.cellSize >= 5) {
        const bool large = m_settings.cellSize >= 10;
        const sf::Color lineColor = large ? sf::Color(17, 19, 27) : sf::Color(7, 8, 12, 190);
        const float hair = m_ui.px();
        for (int x = 1; x < m_grid.width(); ++x)
            m_ui.fill({ m_gridRect.x + x * cell, m_gridRect.y, hair, m_gridRect.h }, lineColor);
        for (int y = 1; y < m_grid.height(); ++y)
            m_ui.fill({ m_gridRect.x, m_gridRect.y + y * cell, m_gridRect.w, hair }, lineColor);
    }

    // Outline what a click would paint.
    const Input& in = m_ui.input();
    int cellX = 0, cellY = 0;
    const bool free = m_ui.activeId() == 0 || m_ui.activeId() == ID_CANVAS;
    if (!m_helpOpen && in.mouseInside && free && m_canvas.contains(in.mouseX, in.mouseY)
        && cellAt(in.mouseX, in.mouseY, cellX, cellY)) {
        m_wantCross = true;
        const int size = brushSize();
        const int offset = (size - 1) / 2;
        const Rect brush{ m_gridRect.x + (cellX - offset) * cell, m_gridRect.y + (cellY - offset) * cell,
                          size * cell, size * cell };
        if (brush.w >= 3)
            m_ui.roundRect(brush, 0, sf::Color::Transparent, sf::Color(255, 255, 255, 150), m_ui.px());
    }
}

void App::drawCanvasOverlays()
{
    const sf::Color glass(15, 17, 23, 225);

    if (m_settings.panelsVisible) {
        if (!m_playing) {
            const Rect pill{ m_canvas.x + 14, m_canvas.y + 14, 86, 28 };
            m_ui.roundRect(pill, 14, glass, theme::border, m_ui.px());
            m_ui.icon(Icon::Pause, pill.x + 18, pill.cy(), 11, theme::accent);
            m_ui.text("Paused", pill.x + 31, pill.cy(), { 12, theme::text });
        }
    } else {
        // With the controls hidden, keep a way back on screen while the mouse is in use.
        const Rect button{ 14, 14, 112, 32 };
        const Input& in = m_ui.input();
        const bool nearby = in.mouseInside && button.inset(-8).contains(in.mouseX, in.mouseY);
        if (m_mouseIdle < 2.5f || nearby) {
            m_ui.roundRect(button, 8, glass);
            if (m_ui.button(ID_SHOW_PANELS, button, "Controls", ButtonKind::Normal, Icon::Panel, "Show the controls  (Tab)"))
                togglePanels();

            const TextStyle nameStyle{ 12, theme::text };
            const std::string label = m_rule.name + "   " + m_rule.notation() + (m_playing ? "" : "   \xC2\xB7   Paused");
            const float width = m_ui.textWidth(label, nameStyle) + 24;
            const Rect info{ button.right() + 8, 14, width, 32 };
            if (info.right() < m_width - 14) {
                m_ui.roundRect(info, 8, glass, theme::border, m_ui.px());
                m_ui.text(label, info.x + 12, info.cy(), nameStyle);
            }
        }
    }

    if (m_grid.population() == 0 && !m_stroking) {
        const Rect card{ m_canvas.cx() - 190, m_canvas.cy() - 44, 380, 88 };
        if (card.w < m_canvas.w - 20) {
            m_ui.roundRect(card, 12, glass, theme::border, m_ui.px());
            m_ui.text("The world is empty", card.cx(), card.y + 26, { 15, theme::text, true }, Align::Center);
            m_ui.text("Drag to draw cells, then press Space to run them.", card.cx(), card.y + 50,
                      { 12.5f, theme::textDim }, Align::Center);
            m_ui.text("Or press R for a fresh starting pattern.", card.cx(), card.y + 68,
                      { 12.5f, theme::textDim }, Align::Center);
        }
    }

    if (m_toastLife > 0 && m_toastAge < m_toastLife) {
        const float fade = std::min({ 1.0f, m_toastAge / 0.15f, (m_toastLife - m_toastAge) / 0.3f });
        const TextStyle style{ 12.5f, withAlpha(theme::text, fade) };
        const float width = m_ui.textWidth(m_toast, style) + 32;
        const Rect box{ m_canvas.cx() - width * 0.5f, m_canvas.bottom() - 52 + (1 - fade) * 6, width, 34 };
        m_ui.roundRect(box, 17, withAlpha(sf::Color(34, 38, 52, 240), fade), withAlpha(theme::borderStrong, fade), m_ui.px());
        m_ui.text(m_toast, box.cx(), box.cy(), style, Align::Center);
    }
}

void App::drawLogo(float x, float cy)
{
    // A glider, coloured like cells of increasing age.
    const Palette& palette = palettes()[static_cast<std::size_t>(m_settings.palette)];
    static const int cells[5][2] = { { 1, 0 }, { 2, 1 }, { 0, 2 }, { 1, 2 }, { 2, 2 } };
    static const float ages[5] = { 0.05f, 0.25f, 0.45f, 0.6f, 0.75f };
    const float size = 5.5f, gap = 1.5f;
    const float top = cy - (size * 3 + gap * 2) * 0.5f;
    for (int i = 0; i < 5; ++i) {
        const Rect cell{ x + cells[i][0] * (size + gap), top + cells[i][1] * (size + gap), size, size };
        m_ui.roundRect(cell, 1.5f, toColor(samplePalette(palette, ages[i])));
    }
}

void App::drawSidebar()
{
    const Rect s = m_sidebar;
    m_ui.fill(s, theme::panel);

    // Header.
    const float headerHeight = 54;
    drawLogo(s.x + kPad, headerHeight * 0.5f);
    m_ui.text("Cellular Automata", s.x + kPad + 30, headerHeight * 0.5f, { 15, theme::text, true });

    const Rect helpButton{ s.right() - kPad - 28, 13, 28, 28 };
    if (m_ui.iconButton(ID_HELP, helpButton, Icon::Help, "Keyboard shortcuts  (?)", m_helpOpen)) m_helpOpen = true;
    const Rect hideButton{ helpButton.x - 32, 13, 28, 28 };
    if (m_ui.iconButton(ID_HIDE_PANELS, hideButton, Icon::Panel, "Hide the controls  (Tab)")) togglePanels();

    // The settings take a fixed height at the bottom; the rule list gets the rest.
    const float worldHeight = 190, editorHeight = 156;
    const Rect world{ s.x, s.bottom() - worldHeight, s.w, worldHeight };
    const Rect editor{ s.x, world.y - editorHeight, s.w, editorHeight };
    const Rect list{ s.x, headerHeight, s.w, editor.y - headerHeight };

    drawRuleList(list);
    m_ui.fill({ s.x, headerHeight - m_ui.px(), s.w, m_ui.px() }, theme::border);
    m_ui.fill({ s.x, editor.y, s.w, m_ui.px() }, theme::border);
    drawRuleEditor(editor);
    m_ui.fill({ s.x, world.y, s.w, m_ui.px() }, theme::border);
    drawWorldSettings(world);

    m_ui.fill({ s.right() - m_ui.px(), s.y, m_ui.px(), s.h }, theme::border);
}

void App::drawRuleList(Rect area)
{
    const Input& in = m_ui.input();
    const bool mouseInList = in.mouseInside && area.contains(in.mouseX, in.mouseY);
    m_listViewHeight = area.h;
    const float maxScroll = std::max(0.0f, m_listHeight - area.h);

    if (mouseInList && in.wheel != 0 && !m_helpOpen) m_scrollTarget -= in.wheel * 42.0f;
    if (m_revealSelection) {
        revealSelection();
        m_revealSelection = false;
    }

    // Scrollbar, handled first so dragging it beats the rows underneath.
    const float thumbHeight = maxScroll > 0 ? std::max(32.0f, area.h * area.h / m_listHeight) : 0.0f;
    const Rect track{ area.right() - 11, area.y + 4, 10, area.h - 8 };
    bool draggingBar = false;
    if (maxScroll > 0) {
        const float travel = track.h - thumbHeight;
        const float thumbY = track.y + travel * (m_scroll / maxScroll);
        const Hit bar = m_ui.hit(ID_SCROLLBAR, track, false);
        if (bar.hovered && in.pressed) {
            const bool onThumb = in.mouseY >= thumbY && in.mouseY <= thumbY + thumbHeight;
            m_scrollGrab = onThumb ? in.mouseY - thumbY : thumbHeight * 0.5f;
        }
        if (bar.held && travel > 0) {
            m_scrollTarget = (in.mouseY - m_scrollGrab - track.y) / travel * maxScroll;
            m_scroll = std::clamp(m_scrollTarget, 0.0f, maxScroll);
            draggingBar = true;
        }
    }

    m_scrollTarget = std::clamp(m_scrollTarget, 0.0f, maxScroll);
    m_scroll += (m_scrollTarget - m_scroll) * (1.0f - std::exp(-in.dt * 26.0f));
    if (std::abs(m_scrollTarget - m_scroll) < 0.3f) m_scroll = m_scrollTarget;
    const float scroll = m_ui.snap(m_scroll);

    // Rows are drawn through a view clipped to the list area.
    m_window.setView(viewFor(area));
    const std::vector<Rule>& presets = presetRules();
    int deleteRequest = -1, presetRequest = -1, savedRequest = -1;

    for (int i = 0; i < static_cast<int>(m_rows.size()); ++i) {
        const ListRow& row = m_rows[static_cast<std::size_t>(i)];
        const float y = area.y + row.y - scroll;
        if (y + row.height < area.y || y > area.bottom()) continue;

        if (row.kind == ListRow::Header) {
            m_ui.text(upper(row.label), area.x + kPad + 2, y + row.height - 12,
                      { 10.5f, theme::textFaint, true, 1.9f });
            continue;
        }

        const Rect r{ area.x + 8, y + 1, area.w - 22, row.height - 2 };
        const bool saved = row.kind == ListRow::Saved;
        const bool selected = saved ? row.index == m_savedIndex : row.index == m_presetIndex;
        const bool pointed = mouseInList && r.contains(in.mouseX, in.mouseY) && !draggingBar;

        // The delete button sits on top of the row, so it gets first claim on the click.
        const Rect deleteRect{ r.right() - 26, r.y + 2, 22, 22 };
        Hit deleteHit, rowHit;
        if (mouseInList) {
            if (saved && pointed) deleteHit = m_ui.hit(ID_ROW_DELETE + i, deleteRect);
            rowHit = m_ui.hit(ID_ROW + i, r);
        }

        if (selected) {
            m_ui.roundRect(r, 7, withAlpha(theme::accent, rowHit.hovered ? 0.20f : 0.14f));
            m_ui.roundRect({ r.x, r.y + 7, 3, r.h - 14 }, 1.5f, theme::accent);
        } else if (rowHit.hovered || deleteHit.hovered) {
            m_ui.roundRect(r, 7, theme::raised);
        }

        const std::uint16_t birth = saved ? m_saved[static_cast<std::size_t>(row.index)].birth
                                          : presets[static_cast<std::size_t>(row.index)].birth;
        const std::uint16_t survival = saved ? m_saved[static_cast<std::size_t>(row.index)].survival
                                             : presets[static_cast<std::size_t>(row.index)].survival;
        Rule shown;
        shown.birth = birth;
        shown.survival = survival;
        std::string notation = shown.notation();
        if (saved && notation == row.label) notation.clear(); // do not print it twice

        float rightEdge = r.right() - 10;
        if (saved && pointed) {
            const sf::Color cross = deleteHit.hovered ? theme::danger : theme::textFaint;
            if (deleteHit.hovered) m_ui.roundRect(deleteRect, 6, withAlpha(theme::danger, 0.14f));
            m_ui.icon(Icon::Close, deleteRect.cx(), deleteRect.cy(), 13, cross);
            m_ui.tooltip(deleteRect, "Remove from My Rules");
            rightEdge = deleteRect.x - 6;
        } else if (!notation.empty()) {
            const TextStyle notationStyle{ 11.5f, selected ? withAlpha(theme::accent, 0.9f) : theme::textFaint };
            rightEdge -= m_ui.text(notation, rightEdge, r.cy(), notationStyle, Align::Right) + 10;
        }

        const TextStyle nameStyle{ 13, selected || rowHit.hovered ? theme::text : sf::Color(200, 205, 219) };
        const float nameX = r.x + 12;
        m_ui.text(m_ui.ellipsize(row.label, rightEdge - nameX, nameStyle), nameX, r.cy(), nameStyle);

        if (deleteHit.clicked) deleteRequest = row.index;
        else if (rowHit.clicked) (saved ? savedRequest : presetRequest) = row.index;
    }
    m_window.setView(viewFor({ 0, 0, m_width, m_height }));

    // Soft edges hint that the list continues.
    const sf::Color clear = withAlpha(theme::panel, 0.0f);
    if (scroll > 1) m_ui.gradient({ area.x, area.y, area.w - 12, 16 }, theme::panel, clear);
    if (scroll < maxScroll - 1) m_ui.gradient({ area.x, area.bottom() - 20, area.w - 12, 20 }, clear, theme::panel);

    if (maxScroll > 0) {
        const float travel = track.h - thumbHeight;
        const float thumbY = track.y + travel * (m_scroll / maxScroll);
        const bool hot = draggingBar || (mouseInList && track.contains(in.mouseX, in.mouseY));
        const float width = hot ? 6.0f : 4.0f;
        m_ui.roundRect({ track.right() - width - 1, thumbY, width, thumbHeight }, width * 0.5f,
                       hot ? theme::textFaint : theme::borderStrong);
    }

    // Applied after the loop: these change the list being drawn.
    if (deleteRequest >= 0) deleteSaved(deleteRequest);
    else if (savedRequest >= 0) selectSaved(savedRequest);
    else if (presetRequest >= 0) selectPreset(presetRequest);
}

void App::drawRuleEditor(Rect area)
{
    const float x = area.x + kPad;
    const float width = area.w - kPad * 2;
    float y = area.y + 14;

    // Name, notation and the save button on one line.
    const Rect saveButton{ x + width - 26, y - 2, 26, 26 };
    if (m_ui.iconButton(ID_SAVE, saveButton, Icon::Plus, "Save to My Rules  (S)")) saveCurrentSetup();

    const float rowCentre = y + 11;
    const TextStyle born{ 13, theme::born, true }, survive{ 13, theme::survive, true }, slash{ 13, theme::textFaint };
    const std::string survivalText = "S" + m_rule.survivalDigits();
    const std::string birthText = "B" + m_rule.birthDigits();
    float right = saveButton.x - 10;
    right -= m_ui.text(survivalText, right, rowCentre, survive, Align::Right);
    right -= m_ui.text("/", right - 2, rowCentre, slash, Align::Right) + 4;
    right -= m_ui.text(birthText, right, rowCentre, born, Align::Right);

    const TextStyle nameStyle{ 14, theme::text, true };
    m_ui.text(m_ui.ellipsize(m_rule.name, right - 12 - x, nameStyle), x, rowCentre, nameStyle);
    y += 28;

    const TextStyle descriptionStyle{ 12, theme::textDim };
    const std::vector<std::string> lines = m_ui.wrap(m_rule.description, width, descriptionStyle, 2);
    for (std::size_t i = 0; i < lines.size(); ++i)
        m_ui.text(lines[i], x, y + 8 + static_cast<float>(i) * 16, descriptionStyle);
    y += 42;

    // One switch per neighbour count, for birth and for survival.
    const float labelWidth = 62, gap = 3, chipHeight = 26;
    const float chipWidth = (width - labelWidth - gap * 8) / 9;
    for (int row = 0; row < 2; ++row) {
        const bool birth = row == 0;
        const Rect labelRect{ x, y, labelWidth - 6, chipHeight };
        m_ui.text(birth ? "Born" : "Survives", x, labelRect.cy(), { 12, theme::textDim });
        m_ui.tooltip(labelRect, birth ? "A dead cell is born when it has this many live neighbours"
                                      : "A live cell survives when it has this many live neighbours");
        for (int n = 0; n <= 8; ++n) {
            const Rect chip{ x + labelWidth + n * (chipWidth + gap), y, chipWidth, chipHeight };
            const bool on = birth ? m_rule.born(n) : m_rule.survives(n);
            if (m_ui.chip((birth ? ID_BIRTH : ID_SURVIVAL) + n, chip, std::to_string(n), on,
                          birth ? theme::born : theme::survive))
                toggleRuleBit(birth, n);
        }
        y += chipHeight + 6;
    }
}

void App::drawWorldSettings(Rect area)
{
    const float x = area.x + kPad;
    const float labelWidth = 70;
    const float controlX = x + labelWidth;
    const float controlWidth = area.w - kPad * 2 - labelWidth;
    const float rowHeight = 26, rowGap = 8;
    float y = area.y + 14;

    auto label = [&](const char* text, const char* tip) {
        m_ui.text(text, x, y + rowHeight * 0.5f, { 12, theme::textDim });
        m_ui.tooltip({ x, y, labelWidth - 6, rowHeight }, tip);
    };

    // Start pattern.
    label("Start", "How a new world is filled in. Auto picks what suits each rule.");
    const int startClicked = m_ui.segmented(ID_START, { controlX, y, controlWidth, rowHeight },
                                            { "Auto", "Random", "Seed", "Cluster" }, static_cast<int>(m_settings.start));
    if (startClicked >= 0) setStart(static_cast<StartMode>(startClicked));
    y += rowHeight + rowGap;

    // Density. Dragging it switches the start to Random.
    label("Density", "How much of a random world starts out alive");
    const StartSpec start = resolvedStart();
    const bool random = start.mode == StartMode::Random;
    const int density = random ? start.density : m_settings.density;
    float densityValue = static_cast<float>(density - 1) / 99.0f;
    const Rect densitySlider{ controlX, y, controlWidth - 46, rowHeight };
    if (m_ui.slider(ID_DENSITY, densitySlider, densityValue, theme::accent, m_settings.start != StartMode::Random))
        setDensity(1 + static_cast<int>(std::lround(densityValue * 99.0f)));
    m_ui.text(random ? std::to_string(density) + "%" : "\xE2\x80\x93", controlX + controlWidth, y + rowHeight * 0.5f,
              { 12, random ? theme::text : theme::textFaint }, Align::Right);
    y += rowHeight + rowGap;

    // Cell size.
    label("Cell size", "Smaller cells make a bigger world  ([ and ])");
    std::vector<std::string> sizes;
    for (int size : kCellSizes) sizes.push_back(std::to_string(size));
    const int sizeClicked = m_ui.segmented(ID_CELL, { controlX, y, controlWidth, rowHeight }, sizes,
                                           nearestIndex(kCellSizes, kCellSizeCount, m_settings.cellSize));
    if (sizeClicked >= 0) setCellSize(kCellSizes[sizeClicked]);
    y += rowHeight + rowGap;

    // Edges.
    label("Edges", "Solid: the world stops at its border. Wrap: opposite edges are joined.");
    const int edgeClicked = m_ui.segmented(ID_EDGES, { controlX, y, controlWidth, rowHeight },
                                           { "Solid", "Wrap" }, m_settings.wrapEdges ? 1 : 0);
    if (edgeClicked >= 0 && (edgeClicked == 1) != m_settings.wrapEdges) {
        m_settings.wrapEdges = edgeClicked == 1;
        markSettingsDirty();
    }
    y += rowHeight + rowGap;

    // Colours: one swatch per palette, running from newborn to old.
    label("Colors", "Cells change color as they age, from left to right");
    const std::vector<Palette>& all = palettes();
    const int count = static_cast<int>(all.size());
    const float swatchGap = 6;
    const float swatchWidth = (controlWidth - swatchGap * (count - 1)) / count;
    for (int i = 0; i < count; ++i) {
        const Rect swatch{ controlX + i * (swatchWidth + swatchGap), y + 2, swatchWidth, rowHeight - 4 };
        const Hit h = m_ui.hit(ID_PALETTE + i, swatch);
        const Rect inner = m_ui.snap(swatch.inset(3));
        sf::VertexArray strip(sf::TriangleStrip, 10);
        for (int stop = 0; stop < 5; ++stop) {
            const float px = inner.x + inner.w * stop / 4.0f;
            const sf::Color color = toColor(all[static_cast<std::size_t>(i)].stops[stop]);
            strip[static_cast<std::size_t>(stop) * 2] = { { px, inner.y }, color };
            strip[static_cast<std::size_t>(stop) * 2 + 1] = { { px, inner.bottom() }, color };
        }
        m_window.draw(strip);
        const bool selected = i == m_settings.palette;
        // A frame in the panel colour rounds the swatch's corners; the outline marks the choice.
        m_ui.roundRect(swatch.inset(1.5f), 5, sf::Color::Transparent, theme::panel, 2.5f);
        m_ui.roundRect(swatch, 6, sf::Color::Transparent,
                       selected ? theme::text : h.hovered ? theme::textFaint : theme::border,
                       selected ? 1.5f : m_ui.px());
        m_ui.tooltip(swatch, all[static_cast<std::size_t>(i)].name);
        if (h.clicked) setPalette(i);
    }
}

void App::drawTransport()
{
    const Rect bar = m_bar;
    m_ui.fill(bar, theme::panel);
    m_ui.fill({ bar.x, bar.y, bar.w, m_ui.px() }, theme::border);

    const float height = 36;
    const float y = bar.cy() - height * 0.5f;
    const float available = bar.w - kPad * 2;
    const bool compact = available < 620;
    float x = bar.x + kPad;

    // Playback.
    if (m_ui.button(ID_PLAY, { x, y, 100, height }, m_playing ? "Pause" : "Play", ButtonKind::Primary,
                    m_playing ? Icon::Pause : Icon::Play, m_playing ? "Pause  (Space)" : "Play  (Space)"))
        togglePlay();
    x += 100 + 8;

    struct Action { int id; const char* label; Icon icon; const char* tip; float width; };
    const Action actions[] = {
        { ID_STEP, "Step", Icon::Step, "Advance one generation  (\xE2\x86\x92)", 84 },
        { ID_RESTART, "Restart", Icon::Restart, "Start again with a fresh pattern  (R)", 102 },
        { ID_CLEAR, "Clear", Icon::Clear, "Empty the world so you can draw  (C)", 88 },
    };
    for (const Action& action : actions) {
        const float width = compact ? 40.0f : action.width;
        if (m_ui.button(action.id, { x, y, width, height }, compact ? "" : action.label, ButtonKind::Normal,
                        action.icon, action.tip)) {
            if (action.id == ID_STEP) stepOnce();
            else if (action.id == ID_RESTART) restartWorld();
            else clearWorld();
        }
        x += width + 8;
    }

    // Full screen sits at the far right.
    const Rect fullscreenButton{ bar.right() - kPad - 36, y, 36, height };
    const bool isFull = m_fullscreen || platform::isFullscreen(m_window);
    if (m_ui.iconButton(ID_FULLSCREEN, fullscreenButton, Icon::Fullscreen,
                        isFull ? "Leave full screen  (F)" : "Full screen  (F)", isFull))
        toggleFullscreen();

    // Speed takes what is left; the counters appear when there is room for them.
    const float rightLimit = fullscreenButton.x - 12;
    float remaining = rightLimit - x - 12;
    const float statsWidth = 150, valueWidth = 46, speedLabelWidth = 46;
    const bool showStats = remaining >= speedLabelWidth + 140 + valueWidth + 28 + statsWidth;
    if (showStats) remaining -= statsWidth + 28;
    const bool showLabel = remaining >= speedLabelWidth + 110 + valueWidth;
    const float sliderWidth = std::min(190.0f, remaining - valueWidth - (showLabel ? speedLabelWidth : 0));

    x += 12;
    if (sliderWidth >= 60) {
        if (showLabel) {
            m_ui.text("Speed", x, bar.cy(), { 12, theme::textDim });
            x += speedLabelWidth;
        }
        const int speedIndex = nearestIndex(kSpeeds, kSpeedCount, m_settings.speed);
        float value = static_cast<float>(speedIndex) / (kSpeedCount - 1);
        const Rect slider{ x, y, sliderWidth, height };
        if (m_ui.slider(ID_SPEED, slider, value, theme::accent)) {
            const int next = kSpeeds[std::clamp(static_cast<int>(std::lround(value * (kSpeedCount - 1))), 0, kSpeedCount - 1)];
            if (next != m_settings.speed) {
                m_settings.speed = next;
                markSettingsDirty();
            }
        }
        m_ui.tooltip(slider, "Generations per second  (+ and \xE2\x88\x92)");
        x += sliderWidth + 10;
        m_ui.text(std::to_string(m_settings.speed) + "/s", x, bar.cy(), { 12, theme::text });
    }

    if (showStats) {
        const long long cells = static_cast<long long>(m_grid.width()) * m_grid.height();
        const int percent = cells > 0 ? static_cast<int>(std::lround(100.0 * m_grid.population() / static_cast<double>(cells))) : 0;
        m_ui.text("Generation " + withCommas(m_grid.generation()), rightLimit, bar.cy() - 8,
                  { 12, theme::text }, Align::Right);
        m_ui.text(withCommas(m_grid.population()) + " alive  \xC2\xB7  " + std::to_string(percent) + "%",
                  rightLimit, bar.cy() + 9, { 11.5f, theme::textFaint }, Align::Right);
    }
}

void App::drawHelp()
{
    const Rect whole{ 0, 0, m_width, m_height };
    m_ui.fill(whole, sf::Color(0, 0, 0, 150));

    struct Entry { const char* keys; const char* what; };
    const Entry left[] = {
        { "Space", "Play or pause" },
        { "\xE2\x86\x92", "Step one generation" },
        { "R", "Restart with a fresh pattern" },
        { "C", "Clear the world" },
        { "+  \xE2\x88\x92", "Faster or slower" },
        { "Drag", "Draw cells, or erase from a live one" },
    };
    const Entry right[] = {
        { "\xE2\x86\x91  \xE2\x86\x93", "Previous or next rule" },
        { "[  ]", "Smaller or larger cells" },
        { "S", "Save the rule to My Rules" },
        { "Tab", "Hide or show the controls" },
        { "F", "Full screen" },
        { "Right-drag", "Erase cells" },
    };
    const int rows = 6;
    const float rowHeight = 34;
    const float cardWidth = std::min(680.0f, m_width - 40);
    const float cardHeight = 70 + rows * rowHeight + 46;
    const Rect card{ whole.cx() - cardWidth * 0.5f, whole.cy() - cardHeight * 0.5f, cardWidth, cardHeight };

    // Clicking outside the card closes it.
    const Hit inside = m_ui.hit(ID_HELP_CARD, card, false);
    if (m_ui.input().pressed && !inside.hovered) m_helpOpen = false;

    m_ui.shadow(card, 14);
    m_ui.roundRect(card, 14, theme::panel, theme::borderStrong, m_ui.px());
    m_ui.text("Keyboard and mouse", card.x + 28, card.y + 36, { 17, theme::text, true });
    if (m_ui.iconButton(ID_HELP_CLOSE, { card.right() - 48, card.y + 20, 30, 30 }, Icon::Close, "")) m_helpOpen = false;

    const float columnWidth = (card.w - 56) * 0.5f;
    for (int column = 0; column < 2; ++column) {
        const Entry* entries = column == 0 ? left : right;
        const float x = card.x + 28 + column * columnWidth;
        for (int i = 0; i < rows; ++i) {
            const float cy = card.y + 70 + i * rowHeight + rowHeight * 0.5f;
            const TextStyle keyStyle{ 11.5f, theme::text, true };
            const float keyWidth = std::max(30.0f, m_ui.textWidth(entries[i].keys, keyStyle) + 18);
            const Rect key{ x, cy - 12, keyWidth, 24 };
            m_ui.roundRect(key, 6, theme::raised, theme::borderStrong, m_ui.px());
            m_ui.text(entries[i].keys, key.cx(), key.cy(), keyStyle, Align::Center);
            const TextStyle whatStyle{ 12.5f, theme::textDim };
            const float textX = x + 92;
            m_ui.text(m_ui.ellipsize(entries[i].what, x + columnWidth - 12 - textX, whatStyle), textX, cy, whatStyle);
        }
    }
    m_ui.text("Hover over any control for a hint.  Press Esc to close.", card.cx(), card.bottom() - 26,
              { 12, theme::textFaint }, Align::Center);
}

// ---------------------------------------------------------------------------
// Developer tools: a scripted run that drives the app and saves screenshots.
// Compiled only with -DCA_DEVTOOLS (see `make dev`).
// ---------------------------------------------------------------------------
#ifdef CA_DEVTOOLS
#include <SFML/OpenGL.hpp>
#include <cstdlib>
#include <sstream>

void App::devInit()
{
    // CA_SCRIPT="wait 30; click 100 200; key Space; shot out.png; quit"
    // Coordinates are in interface units.
    const char* script = std::getenv("CA_SCRIPT");
    if (!script) return;
    std::istringstream stream(script);
    std::string statement;
    while (std::getline(stream, statement, ';')) {
        std::istringstream words(statement);
        DevCommand command;
        if (!(words >> command.name)) continue;
        std::string word;
        while (words >> word) command.args.push_back(word);
        m_devScript.push_back(command);
    }
}

void App::devBeforeEvents()
{
    if (m_devIndex >= m_devScript.size()) return;
    if (m_devWait > 0) {
        --m_devWait;
        return;
    }

    const DevCommand& command = m_devScript[m_devIndex++];
    auto number = [&](std::size_t i) { return i < command.args.size() ? static_cast<float>(std::atof(command.args[i].c_str())) : 0.0f; };
    const float toSfml = m_points ? 1.0f : m_scale;
    auto mouseEvent = [&](sf::Event::EventType type, sf::Mouse::Button button) {
        sf::Event event;
        event.type = type;
        event.mouseButton.button = button;
        event.mouseButton.x = static_cast<int>(number(0) * toSfml);
        event.mouseButton.y = static_cast<int>(number(1) * toSfml);
        return event;
    };

    // Queued here, delivered by pollEvents() alongside the real events.
    std::vector<sf::Event> events;
    if (command.name == "wait") {
        m_devWait = static_cast<int>(number(0));
    } else if (command.name == "move") {
        sf::Event event;
        event.type = sf::Event::MouseMoved;
        event.mouseMove.x = static_cast<int>(number(0) * toSfml);
        event.mouseMove.y = static_cast<int>(number(1) * toSfml);
        events.push_back(event);
    } else if (command.name == "press") {
        events.push_back(mouseEvent(sf::Event::MouseButtonPressed, sf::Mouse::Left));
    } else if (command.name == "release") {
        events.push_back(mouseEvent(sf::Event::MouseButtonReleased, sf::Mouse::Left));
    } else if (command.name == "click") {
        events.push_back(mouseEvent(sf::Event::MouseButtonPressed, sf::Mouse::Left));
        events.push_back(mouseEvent(sf::Event::MouseButtonReleased, sf::Mouse::Left));
    } else if (command.name == "rpress") {
        events.push_back(mouseEvent(sf::Event::MouseButtonPressed, sf::Mouse::Right));
    } else if (command.name == "rrelease") {
        events.push_back(mouseEvent(sf::Event::MouseButtonReleased, sf::Mouse::Right));
    } else if (command.name == "wheel") {
        sf::Event event;
        event.type = sf::Event::MouseWheelScrolled;
        event.mouseWheelScroll.wheel = sf::Mouse::VerticalWheel;
        event.mouseWheelScroll.delta = number(0);
        events.push_back(event);
    } else if (command.name == "key" && !command.args.empty()) {
        static const std::pair<const char*, sf::Keyboard::Key> names[] = {
            { "Space", sf::Keyboard::Space }, { "Right", sf::Keyboard::Right }, { "Up", sf::Keyboard::Up },
            { "Down", sf::Keyboard::Down }, { "R", sf::Keyboard::R }, { "C", sf::Keyboard::C },
            { "S", sf::Keyboard::S }, { "F", sf::Keyboard::F }, { "Tab", sf::Keyboard::Tab },
            { "Slash", sf::Keyboard::Slash }, { "Escape", sf::Keyboard::Escape }, { "Equal", sf::Keyboard::Equal },
            { "Hyphen", sf::Keyboard::Hyphen }, { "LBracket", sf::Keyboard::LBracket },
            { "RBracket", sf::Keyboard::RBracket }, { "M", sf::Keyboard::M }, { "P", sf::Keyboard::P },
        };
        for (const auto& name : names) {
            if (command.args[0] != name.first) continue;
            sf::Event event;
            event.type = sf::Event::KeyPressed;
            event.key.code = name.second;
            event.key.alt = event.key.control = event.key.shift = event.key.system = false;
            events.push_back(event);
            event.type = sf::Event::KeyReleased;
            events.push_back(event);
        }
    } else if (command.name == "size") {
        m_window.setSize({ static_cast<unsigned>(number(0) * toSfml), static_cast<unsigned>(number(1) * toSfml) });
    } else if (command.name == "shot" && !command.args.empty()) {
        m_devShot = command.args[0];
    } else if (command.name == "quit") {
        m_window.close();
    }
    m_devPending = events;
}

void App::devAfterDraw()
{
    if (m_devShot.empty()) return;
    const int width = static_cast<int>(std::lround(m_width * m_scale));
    const int height = static_cast<int>(std::lround(m_height * m_scale));
    std::vector<sf::Uint8> pixels(static_cast<std::size_t>(width) * height * 4);
    m_window.setActive(true);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    sf::Image image;
    image.create(static_cast<unsigned>(width), static_cast<unsigned>(height), pixels.data());
    image.flipVertically();
    image.saveToFile(m_devShot);
    m_devShot.clear();
}
#endif
