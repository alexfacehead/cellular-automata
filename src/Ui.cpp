#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace {

const float kPi = 3.14159265f;

sf::Vector2f polar(sf::Vector2f centre, float radius, float degrees)
{
    const float radians = degrees * kPi / 180.0f;
    return { centre.x + std::cos(radians) * radius, centre.y + std::sin(radians) * radius };
}

} // namespace

sf::Color withAlpha(sf::Color color, float alpha)
{
    color.a = static_cast<sf::Uint8>(std::lround(std::clamp(alpha, 0.0f, 1.0f) * color.a));
    return color;
}

sf::Color blend(sf::Color a, sf::Color b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    auto channel = [t](sf::Uint8 x, sf::Uint8 y) {
        return static_cast<sf::Uint8>(std::lround(x + (y - x) * t));
    };
    return { channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a) };
}

Ui::Ui(sf::RenderTarget& target, const sf::Font& font) : m_target(target), m_font(font) {}

void Ui::beginFrame(const Input& input, float pixelScale)
{
    m_input = input;
    m_scale = pixelScale;
    m_interactive = true;
    m_hand = false;
    m_tipText.clear();
}

void Ui::endFrame(Rect bounds)
{
    // A tooltip appears after the pointer rests on a control for a moment.
    if (m_tipText.empty() || m_tipText != m_lastTipText || m_input.down || m_input.pressed) {
        m_tipTime = 0;
        m_lastTipText = m_input.down ? std::string() : m_tipText;
    } else {
        m_tipTime += m_input.dt;
    }

    if (!m_tipText.empty() && m_tipTime > 0.55f) {
        const TextStyle style{ 12, theme::text };
        const float width = textWidth(m_tipText, style) + 20;
        const float height = 28;
        float x = m_tipRect.cx() - width * 0.5f;
        float y = m_tipRect.bottom() + 8;
        if (y + height > bounds.bottom() - 6) y = m_tipRect.y - height - 8;
        x = std::clamp(x, bounds.x + 6, std::max(bounds.x + 6, bounds.right() - width - 6));
        const Rect box{ x, y, width, height };
        const float fade = std::clamp((m_tipTime - 0.55f) / 0.12f, 0.0f, 1.0f);
        shadow(box, 7);
        roundRect(box, 7, withAlpha(sf::Color(40, 45, 60), fade), withAlpha(theme::borderStrong, fade), px());
        text(m_tipText, box.cx(), box.cy(), { 12, withAlpha(theme::text, fade) }, Align::Center);
    }

    if (!m_input.down) m_active = 0;
}

float Ui::snap(float value) const { return std::round(value * m_scale) / m_scale; }

Rect Ui::snap(Rect r) const
{
    const float left = snap(r.x), top = snap(r.y);
    return { left, top, snap(r.right()) - left, snap(r.bottom()) - top };
}

// --- Drawing ---------------------------------------------------------------

void Ui::fill(Rect r, sf::Color color)
{
    r = snap(r);
    sf::RectangleShape shape({ r.w, r.h });
    shape.setPosition(r.x, r.y);
    shape.setFillColor(color);
    m_target.draw(shape);
}

void Ui::roundRect(Rect r, float radius, sf::Color fillColor, sf::Color border, float borderWidth)
{
    r = snap(r);
    if (r.w <= 0 || r.h <= 0) return;
    radius = std::min(radius, std::min(r.w, r.h) * 0.5f);

    if (radius < 0.5f) {
        sf::RectangleShape shape({ r.w, r.h });
        shape.setPosition(r.x, r.y);
        shape.setFillColor(fillColor);
        if (borderWidth > 0) {
            shape.setOutlineThickness(-borderWidth);
            shape.setOutlineColor(border);
        }
        m_target.draw(shape);
        return;
    }

    const int segments = std::clamp(static_cast<int>(radius * m_scale * 0.7f) + 3, 4, 16);
    sf::ConvexShape shape(static_cast<std::size_t>(segments) * 4);
    const sf::Vector2f centres[4] = {
        { r.x + radius, r.y + radius },
        { r.right() - radius, r.y + radius },
        { r.right() - radius, r.bottom() - radius },
        { r.x + radius, r.bottom() - radius },
    };
    for (int corner = 0; corner < 4; ++corner) {
        for (int i = 0; i < segments; ++i) {
            const float degrees = 180.0f + corner * 90.0f + 90.0f * i / static_cast<float>(segments - 1);
            shape.setPoint(static_cast<std::size_t>(corner * segments + i), polar(centres[corner], radius, degrees));
        }
    }
    shape.setFillColor(fillColor);
    if (borderWidth > 0) {
        shape.setOutlineThickness(-borderWidth);
        shape.setOutlineColor(border);
    }
    m_target.draw(shape);
}

void Ui::gradient(Rect r, sf::Color top, sf::Color bottom)
{
    r = snap(r);
    sf::Vertex quad[4] = {
        { { r.x, r.y }, top },
        { { r.right(), r.y }, top },
        { { r.right(), r.bottom() }, bottom },
        { { r.x, r.bottom() }, bottom },
    };
    m_target.draw(quad, 4, sf::Quads);
}

void Ui::shadow(Rect r, float radius)
{
    for (int i = 4; i >= 1; --i) {
        const float grow = i * 2.5f;
        Rect layer{ r.x - grow, r.y - grow + 3, r.w + grow * 2, r.h + grow * 2 };
        roundRect(layer, radius + grow, sf::Color(0, 0, 0, 22));
    }
}

void Ui::line(sf::Vector2f a, sf::Vector2f b, float thickness, sf::Color color)
{
    sf::Vector2f direction = b - a;
    const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);
    if (length <= 0) return;
    direction /= length;
    const sf::Vector2f normal(-direction.y * thickness * 0.5f, direction.x * thickness * 0.5f);
    sf::Vertex quad[4] = {
        { a + normal, color }, { b + normal, color }, { b - normal, color }, { a - normal, color },
    };
    m_target.draw(quad, 4, sf::Quads);
}

void Ui::arc(sf::Vector2f centre, float radius, float fromDegrees, float toDegrees,
             float thickness, sf::Color color)
{
    const int steps = 28;
    sf::VertexArray strip(sf::TriangleStrip, static_cast<std::size_t>(steps + 1) * 2);
    for (int i = 0; i <= steps; ++i) {
        const float degrees = fromDegrees + (toDegrees - fromDegrees) * i / static_cast<float>(steps);
        strip[static_cast<std::size_t>(i) * 2] = { polar(centre, radius + thickness * 0.5f, degrees), color };
        strip[static_cast<std::size_t>(i) * 2 + 1] = { polar(centre, radius - thickness * 0.5f, degrees), color };
    }
    m_target.draw(strip);
}

void Ui::triangle(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color color)
{
    sf::Vertex vertices[3] = { { a, color }, { b, color }, { c, color } };
    m_target.draw(vertices, 3, sf::Triangles);
}

void Ui::icon(Icon which, float cx, float cy, float s, sf::Color color)
{
    const float stroke = std::max(s * 0.12f, 1.5f);
    switch (which) {
        case Icon::None:
            break;

        case Icon::Play:
            triangle({ cx - s * 0.30f, cy - s * 0.42f }, { cx + s * 0.44f, cy }, { cx - s * 0.30f, cy + s * 0.42f }, color);
            break;

        case Icon::Pause:
            roundRect({ cx - s * 0.34f, cy - s * 0.40f, s * 0.24f, s * 0.80f }, s * 0.06f, color);
            roundRect({ cx + s * 0.10f, cy - s * 0.40f, s * 0.24f, s * 0.80f }, s * 0.06f, color);
            break;

        case Icon::Step:
            triangle({ cx - s * 0.40f, cy - s * 0.40f }, { cx + s * 0.18f, cy }, { cx - s * 0.40f, cy + s * 0.40f }, color);
            roundRect({ cx + s * 0.24f, cy - s * 0.40f, s * 0.18f, s * 0.80f }, s * 0.05f, color);
            break;

        case Icon::Restart: {
            // A circular arrow: most of a ring, with an arrowhead where it ends.
            const sf::Vector2f centre(cx, cy + s * 0.02f);
            const float radius = s * 0.36f;
            arc(centre, radius, -50.0f, 230.0f, stroke, color);
            const sf::Vector2f tip = polar(centre, radius, -50.0f);
            const sf::Vector2f tangent(std::sin(-50.0f * kPi / 180.0f), -std::cos(-50.0f * kPi / 180.0f));
            const sf::Vector2f outward = (tip - centre) / radius;
            const float head = s * 0.24f;
            triangle(tip + tangent * head, tip + outward * head * 0.9f, tip - outward * head * 0.9f, color);
            break;
        }

        case Icon::Clear:
        case Icon::Close: {
            const float reach = s * (which == Icon::Clear ? 0.34f : 0.28f);
            line({ cx - reach, cy - reach }, { cx + reach, cy + reach }, stroke, color);
            line({ cx - reach, cy + reach }, { cx + reach, cy - reach }, stroke, color);
            break;
        }

        case Icon::Plus:
            roundRect({ cx - s * 0.36f, cy - stroke * 0.5f, s * 0.72f, stroke }, stroke * 0.3f, color);
            roundRect({ cx - stroke * 0.5f, cy - s * 0.36f, stroke, s * 0.72f }, stroke * 0.3f, color);
            break;

        case Icon::Help:
            text("?", cx, cy, { s * 0.95f, color, true }, Align::Center);
            break;

        case Icon::Fullscreen: {
            // Four corner brackets.
            const float reach = s * 0.40f, arm = s * 0.26f;
            for (int sx = -1; sx <= 1; sx += 2) {
                for (int sy = -1; sy <= 1; sy += 2) {
                    const sf::Vector2f corner(cx + sx * reach, cy + sy * reach);
                    line({ corner.x + sx * stroke * 0.5f, corner.y }, { corner.x - sx * arm, corner.y }, stroke, color);
                    line({ corner.x, corner.y + sy * stroke * 0.5f }, { corner.x, corner.y - sy * arm }, stroke, color);
                }
            }
            break;
        }

        case Icon::Panel: {
            // A window with a side panel.
            const Rect frame{ cx - s * 0.46f, cy - s * 0.36f, s * 0.92f, s * 0.72f };
            roundRect(frame, s * 0.12f, sf::Color::Transparent, color, stroke);
            fill({ frame.x + s * 0.30f, frame.y, stroke, frame.h }, color);
            break;
        }
    }
}

sf::Text Ui::makeText(const std::string& s, const TextStyle& style) const
{
    // Rasterise at the display's real resolution, then scale back to interface units.
    const unsigned pixels = static_cast<unsigned>(std::max(1L, std::lround(style.size * m_scale)));
    sf::Text label(sf::String::fromUtf8(s.begin(), s.end()), m_font, pixels);
    label.setStyle(style.bold ? sf::Text::Bold : sf::Text::Regular);
    label.setLetterSpacing(style.spacing);
    label.setFillColor(style.color);
    label.setScale(1.0f / m_scale, 1.0f / m_scale);
    return label;
}

float Ui::textWidth(const std::string& s, const TextStyle& style)
{
    if (s.empty()) return 0;
    const sf::Text label = makeText(s, style);
    return label.findCharacterPos(label.getString().getSize()).x - label.findCharacterPos(0).x;
}

float Ui::text(const std::string& s, float x, float cy, const TextStyle& style, Align align)
{
    if (s.empty()) return 0;
    sf::Text label = makeText(s, style);
    const float width = label.findCharacterPos(label.getString().getSize()).x - label.findCharacterPos(0).x;
    if (align == Align::Center) x -= width * 0.5f;
    else if (align == Align::Right) x -= width;
    // 0.66 em above the centre line puts capitals and lower case optically centred.
    label.setPosition(snap(x), snap(cy - style.size * 0.66f));
    m_target.draw(label);
    return width;
}

std::string Ui::ellipsize(const std::string& s, float maxWidth, const TextStyle& style)
{
    if (textWidth(s, style) <= maxWidth) return s;
    const std::string dots = "\xE2\x80\xA6";
    std::string cut = s;
    while (!cut.empty()) {
        // Step back one whole UTF-8 character.
        do {
            cut.pop_back();
        } while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0) == 0x80);
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();
        if (textWidth(cut + dots, style) <= maxWidth) return cut + dots;
    }
    return dots;
}

std::vector<std::string> Ui::wrap(const std::string& s, float maxWidth, const TextStyle& style, int maxLines)
{
    std::vector<std::string> lines;
    std::string current;
    std::size_t position = 0;
    while (position < s.size()) {
        std::size_t space = s.find(' ', position);
        if (space == std::string::npos) space = s.size();
        const std::string word = s.substr(position, space - position);
        position = space + 1;

        const std::string candidate = current.empty() ? word : current + " " + word;
        if (current.empty() || textWidth(candidate, style) <= maxWidth) {
            current = candidate;
            continue;
        }
        if (static_cast<int>(lines.size()) == maxLines - 1) {
            // Out of lines: put the rest on the last one and let it be trimmed.
            current = candidate + (position < s.size() ? " " + s.substr(position) : "");
            position = s.size();
            break;
        }
        lines.push_back(current);
        current = word;
    }
    if (!current.empty()) lines.push_back(ellipsize(current, maxWidth, style));
    return lines;
}

// --- Controls --------------------------------------------------------------

Hit Ui::hit(int id, Rect r, bool handCursor)
{
    Hit result;
    const bool over = m_interactive && m_input.mouseInside && r.contains(m_input.mouseX, m_input.mouseY);
    result.hovered = over && (m_active == 0 || m_active == id);
    if (result.hovered && m_input.pressed) m_active = id;
    result.held = m_active == id && m_input.down;
    if (m_active == id && m_input.released) result.clicked = over;
    if (result.hovered && handCursor) m_hand = true;
    return result;
}

void Ui::tooltip(Rect r, const std::string& tip)
{
    if (tip.empty() || !m_interactive || m_active != 0) return;
    if (m_input.mouseInside && r.contains(m_input.mouseX, m_input.mouseY)) {
        m_tipText = tip;
        m_tipRect = r;
    }
}

bool Ui::button(int id, Rect r, const std::string& label, ButtonKind kind, Icon which, const std::string& tip)
{
    const Hit h = hit(id, r);

    sf::Color background, border = sf::Color::Transparent, foreground = theme::text;
    switch (kind) {
        case ButtonKind::Primary:
            background = h.held ? theme::accentPressed : h.hovered ? theme::accentHover : theme::accent;
            foreground = theme::onAccent;
            break;
        case ButtonKind::Normal:
            background = h.held ? theme::raisedPressed : h.hovered ? theme::raisedHover : theme::raised;
            border = h.hovered ? theme::borderStrong : theme::border;
            break;
        case ButtonKind::Ghost:
            background = h.held ? theme::raisedPressed : h.hovered ? theme::raised : sf::Color::Transparent;
            foreground = h.hovered ? theme::text : theme::textDim;
            break;
    }
    roundRect(r, 8, background, border, border.a ? px() : 0);

    const TextStyle style{ 13, foreground, kind == ButtonKind::Primary };
    const float iconSize = 14;
    const float labelWidth = textWidth(label, style);
    const float gap = (which != Icon::None && !label.empty()) ? 8.0f : 0.0f;
    const float contentWidth = (which != Icon::None ? iconSize : 0) + gap + labelWidth;
    float x = r.cx() - contentWidth * 0.5f;
    if (which != Icon::None) {
        icon(which, x + iconSize * 0.5f, r.cy(), iconSize, foreground);
        x += iconSize + gap;
    }
    text(label, x, r.cy(), style);

    tooltip(r, tip);
    return h.clicked;
}

bool Ui::iconButton(int id, Rect r, Icon which, const std::string& tip, bool active)
{
    const Hit h = hit(id, r);
    const sf::Color background = h.held ? theme::raisedPressed
                               : (h.hovered || active) ? theme::raised : sf::Color::Transparent;
    roundRect(r, 7, background);
    const sf::Color foreground = active ? theme::accent : h.hovered ? theme::text : theme::textDim;
    icon(which, r.cx(), r.cy(), std::min(r.w, r.h) * 0.5f, foreground);
    tooltip(r, tip);
    return h.clicked;
}

int Ui::segmented(int id, Rect r, const std::vector<std::string>& labels, int active)
{
    const int count = static_cast<int>(labels.size());
    if (count == 0) return -1;
    roundRect(r, 7, theme::inset, theme::border, px());

    int clicked = -1;
    const float width = (r.w - 4) / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        const Rect cell{ r.x + 2 + width * i, r.y + 2, width, r.h - 4 };
        const Hit h = hit(id + i, cell);
        if (i == active)
            roundRect(cell, 5, theme::raisedHover, theme::borderStrong, px());
        else if (h.hovered)
            roundRect(cell, 5, theme::raised);
        const sf::Color color = i == active ? theme::text : h.hovered ? theme::text : theme::textDim;
        text(labels[i], cell.cx(), cell.cy(), { 12, color, i == active }, Align::Center);
        if (h.clicked) clicked = i;
    }
    return clicked;
}

bool Ui::slider(int id, Rect r, float& value, sf::Color fillColor, bool dimmed)
{
    const Hit h = hit(id, r);
    const float knob = 7;
    const float left = r.x + knob, right = r.right() - knob;

    bool changed = false;
    if (h.held && right > left) {
        const float next = std::clamp((m_input.mouseX - left) / (right - left), 0.0f, 1.0f);
        changed = next != value;
        value = next;
    }

    const float x = left + (right - left) * std::clamp(value, 0.0f, 1.0f);
    const Rect track{ r.x, r.cy() - 2, r.w, 4 };
    roundRect(track, 2, theme::raised);
    const sf::Color colour = dimmed && !h.held ? withAlpha(fillColor, 0.45f) : fillColor;
    roundRect({ track.x, track.y, x - track.x, track.h }, 2, colour);

    const float radius = (h.held || h.hovered) ? knob + 1 : knob;
    sf::CircleShape thumb(radius, 28);
    thumb.setOrigin(radius, radius);
    thumb.setPosition(x, r.cy());
    thumb.setFillColor(dimmed && !h.held ? blend(theme::panel, theme::text, 0.6f) : theme::text);
    thumb.setOutlineThickness(-1.5f);
    thumb.setOutlineColor(theme::panel);
    m_target.draw(thumb);
    return changed;
}

bool Ui::chip(int id, Rect r, const std::string& label, bool on, sf::Color accent)
{
    const Hit h = hit(id, r);
    if (on) {
        roundRect(r, 6, withAlpha(accent, h.hovered ? 0.34f : 0.24f), withAlpha(accent, 0.85f), px());
        text(label, r.cx(), r.cy(), { 12.5f, blend(accent, sf::Color::White, 0.45f), true }, Align::Center);
    } else {
        roundRect(r, 6, h.hovered ? theme::raisedHover : theme::raised, h.hovered ? theme::borderStrong : theme::border, px());
        text(label, r.cx(), r.cy(), { 12.5f, h.hovered ? theme::text : theme::textFaint }, Align::Center);
    }
    return h.clicked;
}
