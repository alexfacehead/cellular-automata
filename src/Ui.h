#pragma once

#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

// A small immediate-mode toolkit: every control is drawn and hit-tested by the
// same call, once per frame, so what you see and what you can click never
// drift apart. All coordinates are in interface units (points); the toolkit
// takes care of drawing at the display's real resolution.

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    Rect inset(float d) const { return { x + d, y + d, w - 2 * d, h - 2 * d }; }
    Rect inset(float dx, float dy) const { return { x + dx, y + dy, w - 2 * dx, h - 2 * dy }; }
};

namespace theme {
inline const sf::Color canvas(7, 8, 12);
inline const sf::Color panel(15, 17, 23);
inline const sf::Color inset(10, 11, 16);
inline const sf::Color raised(26, 29, 39);
inline const sf::Color raisedHover(35, 39, 52);
inline const sf::Color raisedPressed(21, 24, 32);
inline const sf::Color border(36, 40, 52);
inline const sf::Color borderStrong(52, 58, 74);
inline const sf::Color text(232, 235, 243);
inline const sf::Color textDim(157, 164, 182);
inline const sf::Color textFaint(104, 111, 130);
inline const sf::Color accent(98, 208, 255);
inline const sf::Color accentHover(134, 221, 255);
inline const sf::Color accentPressed(74, 184, 232);
inline const sf::Color onAccent(5, 20, 30);
inline const sf::Color born(98, 208, 255);     // newborn cells are cyan
inline const sf::Color survive(160, 140, 255); // old cells are violet
inline const sf::Color danger(255, 122, 122);
} // namespace theme

sf::Color withAlpha(sf::Color color, float alpha);
sf::Color blend(sf::Color a, sf::Color b, float t);

struct Input {
    float mouseX = -1, mouseY = -1;
    bool mouseInside = false;
    bool down = false, pressed = false, released = false;          // left button
    bool rightDown = false, rightPressed = false, rightReleased = false;
    float wheel = 0; // vertical scroll this frame, positive is up
    float dt = 0;    // seconds since the previous frame
};

enum class Align { Left, Center, Right };

struct TextStyle {
    float size = 13;
    sf::Color color = theme::text;
    bool bold = false;
    float spacing = 1.0f; // letter-spacing factor
};

enum class Icon { None, Play, Pause, Step, Restart, Clear, Plus, Close, Help, Fullscreen, Panel };
enum class ButtonKind { Primary, Normal, Ghost };

struct Hit {
    bool hovered = false;
    bool held = false;
    bool clicked = false;
};

class Ui
{
public:
    Ui(sf::RenderTarget& target, const sf::Font& font);

    void beginFrame(const Input& input, float pixelScale);
    void endFrame(Rect bounds); // draws the tooltip, if one is due

    // While false, controls draw normally but ignore the mouse (used under a dialog).
    void setInteractive(bool interactive) { m_interactive = interactive; }
    const Input& input() const { return m_input; }

    // One real pixel, and snapping to the pixel grid for crisp edges.
    float px() const { return 1.0f / m_scale; }
    float snap(float value) const;
    Rect snap(Rect r) const;

    // --- Drawing -----------------------------------------------------------
    void fill(Rect r, sf::Color color);
    void roundRect(Rect r, float radius, sf::Color fill,
                   sf::Color border = sf::Color::Transparent, float borderWidth = 0);
    void gradient(Rect r, sf::Color top, sf::Color bottom);
    void shadow(Rect r, float radius);
    void line(sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color color);
    void arc(sf::Vector2f centre, float radius, float fromDegrees, float toDegrees,
             float thickness, sf::Color color);
    void triangle(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color color);
    void icon(Icon icon, float cx, float cy, float size, sf::Color color);

    // Text is positioned by its vertical centre, which keeps rows aligned.
    float text(const std::string& s, float x, float cy, const TextStyle& style, Align align = Align::Left);
    float textWidth(const std::string& s, const TextStyle& style);
    std::string ellipsize(const std::string& s, float maxWidth, const TextStyle& style);
    std::vector<std::string> wrap(const std::string& s, float maxWidth, const TextStyle& style, int maxLines);

    // --- Controls ----------------------------------------------------------
    Hit hit(int id, Rect r, bool handCursor = true);
    void tooltip(Rect r, const std::string& text);

    bool button(int id, Rect r, const std::string& label, ButtonKind kind,
                Icon icon = Icon::None, const std::string& tip = "");
    bool iconButton(int id, Rect r, Icon icon, const std::string& tip, bool active = false);
    // Returns the index that was clicked, or -1.
    int segmented(int id, Rect r, const std::vector<std::string>& labels, int active);
    // value is 0..1. Returns true while the user is changing it.
    bool slider(int id, Rect r, float& value, sf::Color fillColor, bool dimmed = false);
    bool chip(int id, Rect r, const std::string& label, bool on, sf::Color accent);

    int activeId() const { return m_active; }
    void setActive(int id) { m_active = id; }
    bool wantsHandCursor() const { return m_hand; }

private:
    sf::Text makeText(const std::string& s, const TextStyle& style) const;

    sf::RenderTarget& m_target;
    const sf::Font& m_font;
    Input m_input;
    float m_scale = 1.0f;
    bool m_interactive = true;
    bool m_hand = false;
    int m_active = 0;

    std::string m_tipText, m_lastTipText;
    Rect m_tipRect;
    float m_tipTime = 0;
};
