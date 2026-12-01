#pragma once

#include <string>

#include <SFML/Window.hpp>

// The few things SFML 2 does not cover: where files live, and how the window
// relates to the screen's real pixels.
namespace platform {

// Folder holding the bundled resources (font), with a trailing slash.
// Found relative to the executable, so the app runs from any directory.
std::string resourceDir();

// Per-user folder for saved rules and settings, created on demand, with a
// trailing slash. Falls back to the current directory if it cannot be made.
std::string userDataDir();

// True where SFML measures the window in points while the screen has more
// pixels than that (macOS). Elsewhere the window is measured in real pixels.
bool windowUsesPoints();

// Call once after creating the window. On macOS this switches the window to
// full Retina resolution, gives it a dark title bar and a full-screen button.
void prepareWindow(sf::Window& window, unsigned minWidth, unsigned minHeight);

// Real pixels per unit of interface size (2 on a Retina display).
float contentScale(sf::Window& window);

// Call after the window changes size or moves to another screen.
void windowChanged(sf::Window& window);

// Native full screen. Returns false where the caller has to do it itself.
bool toggleFullscreen(sf::Window& window);
bool isFullscreen(sf::Window& window);

} // namespace platform
