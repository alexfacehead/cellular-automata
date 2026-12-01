#pragma once

#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

#include "Grid.h"
#include "Palette.h"
#include "Rules.h"
#include "Storage.h"
#include "Ui.h"

// The whole application: one window with the rule list and settings on the
// left, the world on the right and the playback controls underneath it.
class App
{
public:
    App();
    int run();

private:
    struct ListRow {
        enum Kind { Header, Preset, Saved } kind;
        int index;         // into the presets or the saved setups
        std::string label;
        float y, height;   // position within the scrolling list
    };

    // --- Window and frame loop ---
    void createWindow(bool fullscreen);
    void pollEvents();
    void handleEvent(const sf::Event& event);
    void handleKey(const sf::Event::KeyEvent& key, bool repeat);
    void updateDisplay();
    void updateLayout();
    void simulate(float dt);
    void draw();
    void updateCursor();
    sf::View viewFor(Rect r) const;

    // --- Actions ---
    void selectPreset(int index);
    void selectSaved(int index);
    void selectNeighbour(int direction);
    void toggleRuleBit(bool birth, int neighbours);
    void identifyRule();
    void restartWorld();
    void clearWorld();
    void togglePlay();
    void stepOnce();
    void setCellSize(int size);
    void nudgeCellSize(int direction);
    void nudgeSpeed(int direction);
    void setStart(StartMode mode);
    void setDensity(int density);
    void setPalette(int index);
    void togglePanels();
    void toggleFullscreen();
    void saveCurrentSetup();
    void deleteSaved(int index);
    void showToast(const std::string& text, float seconds = 2.4f);
    void markSettingsDirty();
    void flushSettings();
    StartSpec resolvedStart() const;
    void rebuildRows();
    void revealSelection();

    // --- Drawing ---
    void drawCanvas();
    void drawCanvasOverlays();
    void drawSidebar();
    void drawRuleList(Rect area);
    void drawRuleEditor(Rect area);
    void drawWorldSettings(Rect area);
    void drawTransport();
    void drawHelp();
    void drawLogo(float x, float cy);
    void updateCanvasInput();
    void continueStroke();
    void paintCells(int cellX, int cellY, bool alive);
    void paintLine(int x0, int y0, int x1, int y1, bool alive);
    int brushSize() const;
    bool cellAt(float x, float y, int& cellX, int& cellY) const;
    void uploadTexture();

#ifdef CA_DEVTOOLS
    void devInit();
    void devBeforeEvents();
    void devAfterDraw();
    struct DevCommand { std::string name; std::vector<std::string> args; };
    std::vector<DevCommand> m_devScript;
    std::size_t m_devIndex = 0;
    int m_devWait = 0;
    std::string m_devShot;
    std::vector<sf::Event> m_devPending;
#endif

    sf::RenderWindow m_window;
    sf::Font m_font;
    Ui m_ui;
    Storage m_storage;
    Settings m_settings;
    std::vector<SavedSetup> m_saved;

    // The world and the rule driving it.
    Grid m_grid;
    Rule m_rule;
    int m_presetIndex = -1; // highlighted preset, or -1
    int m_savedIndex = -1;  // highlighted saved setup, or -1
    bool m_playing = true;
    bool m_handEdited = false; // the user has drawn on or cleared this world
    float m_stepDebt = 0;

    // Display: m_scale real pixels per interface unit.
    float m_scale = 1;
    bool m_points = false;
    sf::Vector2u m_windowSize;
    float m_width = 0, m_height = 0;
    bool m_fullscreen = false;
    sf::Vector2u m_windowedSize;

    // Layout, recomputed every frame.
    Rect m_sidebar, m_bar, m_canvas, m_gridRect;

    // The world's picture.
    sf::Texture m_texture;
    std::vector<sf::Uint8> m_pixels;
    std::uint8_t m_lut[kPaletteLutSize][4];
    bool m_textureDirty = true;

    // Rule list.
    std::vector<ListRow> m_rows;
    float m_listHeight = 0;
    float m_listViewHeight = 0;
    float m_scroll = 0, m_scrollTarget = 0;
    float m_scrollGrab = 0;
    bool m_revealSelection = true;

    // Drawing on the world.
    bool m_stroking = false;
    bool m_strokeRight = false;
    bool m_strokeValue = true;
    int m_strokeX = 0, m_strokeY = 0;

    // Input and transient interface state.
    Input m_input;
    bool m_keyDown[sf::Keyboard::KeyCount] = {};
    bool m_helpOpen = false;
    float m_mouseIdle = 0;
    std::string m_toast;
    float m_toastAge = 0, m_toastLife = 0;
    bool m_settingsDirty = false;
    float m_settingsDirtyAge = 0;

    sf::Cursor m_arrowCursor, m_handCursor, m_crossCursor;
    bool m_hasHand = false, m_hasCross = false;
    int m_cursorShown = 0;
    bool m_wantCross = false;
};
