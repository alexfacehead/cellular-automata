#include "Platform.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <vector>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <objc/message.h>
#include <objc/runtime.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

std::string executableDir()
{
    std::string path;
#if defined(__APPLE__)
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buffer(size + 1, '\0');
    if (_NSGetExecutablePath(buffer.data(), &size) == 0) path = buffer.data();
#elif defined(_WIN32)
    char buffer[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length > 0 && length < MAX_PATH) path.assign(buffer, length);
#else
    char buffer[4096] = {};
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0) path.assign(buffer, static_cast<std::size_t>(length));
#endif
    if (path.empty()) return "";

    std::error_code error;
    fs::path resolved = fs::weakly_canonical(fs::path(path), error);
    if (error) resolved = fs::path(path);
    return resolved.parent_path().string();
}

std::string withSlash(const fs::path& path)
{
    std::string text = path.string();
    if (!text.empty() && text.back() != '/' && text.back() != '\\') text += '/';
    return text;
}

float scaleOverride()
{
    // CA_UI_SCALE=1.5 forces the interface size, for displays we cannot detect.
    if (const char* value = std::getenv("CA_UI_SCALE")) {
        const float scale = static_cast<float>(std::atof(value));
        if (scale >= 0.5f && scale <= 4.0f) return scale;
    }
    return 0.0f;
}

} // namespace

namespace platform {

std::string resourceDir()
{
    const fs::path exe = executableDir();
    const fs::path candidates[] = {
        exe / "resources",                        // next to the binary
        exe / ".." / "Resources" / "resources",   // inside a macOS .app bundle
        exe / ".." / "resources",                 // binary in a build/ subfolder
        fs::path("resources"),                    // current directory
    };
    std::error_code error;
    for (const fs::path& candidate : candidates)
        if (fs::exists(candidate / "arial.ttf", error)) return withSlash(candidate);
    return "resources/";
}

std::string userDataDir()
{
    fs::path dir;
    // CA_DATA_DIR overrides the location, for testing or a portable install.
    if (const char* custom = std::getenv("CA_DATA_DIR"); custom && *custom)
        dir = fs::path(custom);
    else
#if defined(__APPLE__)
    if (const char* home = std::getenv("HOME"))
        dir = fs::path(home) / "Library" / "Application Support" / "Cellular Automata";
#elif defined(_WIN32)
    if (const char* appData = std::getenv("APPDATA"))
        dir = fs::path(appData) / "Cellular Automata";
#else
    if (const char* config = std::getenv("XDG_CONFIG_HOME"); config && *config)
        dir = fs::path(config) / "cellular-automata";
    else if (const char* home = std::getenv("HOME"))
        dir = fs::path(home) / ".config" / "cellular-automata";
#endif
    if (dir.empty()) return "";

    std::error_code error;
    fs::create_directories(dir, error);
    if (error) return "";
    return withSlash(dir);
}

#if defined(__APPLE__)

// SFML 2 creates its macOS windows at half resolution on Retina displays, and
// offers no way to change that. The window is an ordinary NSWindow though, so
// the handful of Cocoa calls needed are made here through the Objective-C
// runtime, which keeps the project plain C++ with no extra build steps.
namespace {

template <typename Result, typename... Args>
Result send(id object, const char* selector, Args... args)
{
    using Function = Result (*)(id, SEL, Args...);
    return reinterpret_cast<Function>(objc_msgSend)(object, sel_registerName(selector), args...);
}

bool responds(id object, const char* selector)
{
    return object && send<BOOL, SEL>(object, "respondsToSelector:", sel_registerName(selector));
}

struct Size {
    double width, height;
};

id windowOf(sf::Window& window)
{
    id handle = static_cast<id>(window.getSystemHandle());
    return responds(handle, "contentView") ? handle : nullptr;
}

void refreshContext()
{
    id context = send<id>(reinterpret_cast<id>(objc_getClass("NSOpenGLContext")), "currentContext");
    if (context) send<void>(context, "update");
}

} // namespace

bool windowUsesPoints() { return scaleOverride() == 0.0f; }

void prepareWindow(sf::Window& window, unsigned minWidth, unsigned minHeight)
{
    id nsWindow = windowOf(window);
    if (!nsWindow) return;

    if (scaleOverride() == 0.0f) {
        id view = send<id>(nsWindow, "contentView");
        if (responds(view, "setWantsBestResolutionOpenGLSurface:")) {
            send<void, BOOL>(view, "setWantsBestResolutionOpenGLSurface:", YES);
            refreshContext();
        }
    }

    if (responds(nsWindow, "setContentMinSize:"))
        send<void, Size>(nsWindow, "setContentMinSize:", Size{ double(minWidth), double(minHeight) });

    // Let the green title-bar button (and the F key) use real full screen.
    if (responds(nsWindow, "setCollectionBehavior:"))
        send<void, unsigned long>(nsWindow, "setCollectionBehavior:", 1ul << 7);

    // A dark title bar to match the interface, whatever the system theme.
    id appearanceClass = reinterpret_cast<id>(objc_getClass("NSAppearance"));
    id stringClass = reinterpret_cast<id>(objc_getClass("NSString"));
    if (appearanceClass && stringClass && responds(nsWindow, "setAppearance:")) {
        id name = send<id, const char*>(stringClass, "stringWithUTF8String:", "NSAppearanceNameDarkAqua");
        id appearance = send<id, id>(appearanceClass, "appearanceNamed:", name);
        if (appearance) send<void, id>(nsWindow, "setAppearance:", appearance);
    }
}

float contentScale(sf::Window& window)
{
    if (const float forced = scaleOverride(); forced > 0.0f) return forced;
    id nsWindow = windowOf(window);
    if (!responds(nsWindow, "backingScaleFactor")) return 1.0f;
    const double scale = send<double>(nsWindow, "backingScaleFactor");
    return scale >= 1.0 ? static_cast<float>(scale) : 1.0f;
}

void windowChanged(sf::Window&) { refreshContext(); }

bool toggleFullscreen(sf::Window& window)
{
    id nsWindow = windowOf(window);
    if (!responds(nsWindow, "toggleFullScreen:")) return false;
    send<void, id>(nsWindow, "toggleFullScreen:", nullptr);
    return true;
}

bool isFullscreen(sf::Window& window)
{
    id nsWindow = windowOf(window);
    if (!responds(nsWindow, "styleMask")) return false;
    return (send<unsigned long>(nsWindow, "styleMask") & (1ul << 14)) != 0;
}

#else // Windows and Linux: the window is already measured in real pixels.

bool windowUsesPoints() { return false; }

void prepareWindow(sf::Window&, unsigned, unsigned) {}

float contentScale(sf::Window&)
{
    if (const float forced = scaleOverride(); forced > 0.0f) return forced;
#if defined(_WIN32)
    // Follow the Windows display scaling setting (96 dpi is 100%).
    float scale = 1.0f;
    if (HDC screen = GetDC(nullptr)) {
        const int dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(nullptr, screen);
        if (dpi >= 96 && dpi <= 480) scale = static_cast<float>(dpi) / 96.0f;
    }
    return scale;
#else
    return 1.0f;
#endif
}

void windowChanged(sf::Window&) {}
bool toggleFullscreen(sf::Window&) { return false; }
bool isFullscreen(sf::Window&) { return false; }

#endif

} // namespace platform
