// the settings file beside the exe
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <fstream>
#include <mutex>
#include <sstream>

#include <toml++/toml.hpp>

#include "app/app.h"
#include "core/log.h"

namespace app {

namespace {

const char* kModes[] = {"fullscreen", "borderless", "windowed"};

std::filesystem::path File() { return ExeDir() / kGame.settings; }

}  // namespace

Settings& Get() {
    static Settings s;
    return s;
}

void Load() {
    Settings& s = Get();
    toml::table t;
    try {
        t = toml::parse_file(File().string());
    } catch (...) {
        return;
    }
    std::string mode = t["display_mode"].value_or(std::string(kModes[uint32_t(s.display_mode)]));
    for (uint32_t i = 0; i < 3; i++)
        if (mode == kModes[i]) s.display_mode = DisplayMode(i);
    s.width = t["width"].value_or(s.width);
    s.height = t["height"].value_or(s.height);
    s.render_percent = t["render_percent"].value_or(s.render_percent);
    s.fps_cap = t["fps_cap"].value_or(s.fps_cap);
    s.vsync = t["vsync"].value_or(s.vsync);
    s.ambient_occlusion = t["ambient_occlusion"].value_or(false);
    s.lens_flare = t["lens_flare"].value_or(true);
    s.sound_output = uint32_t(std::clamp(t["sound_output"].value_or(int64_t(0)), int64_t(0), int64_t(2)));
    s.aspect_ratio = uint32_t(std::clamp(t["aspect_ratio"].value_or(int64_t(0)), int64_t(0), int64_t(5)));
    s.brightness = uint32_t(std::clamp(t["brightness"].value_or(int64_t(100)), int64_t(50), int64_t(150)));
    s.hud_scale = uint32_t(std::clamp(t["hud_scale"].value_or(int64_t(100)), int64_t(50), int64_t(125)));
    s.hud_safe_area = uint32_t(std::clamp(t["hud_safe_area"].value_or(int64_t(100)), int64_t(80), int64_t(100)));
    s.reticle_size = uint32_t(std::clamp(t["reticle_size"].value_or(int64_t(100)), int64_t(25), int64_t(200)));
    s.reticle_opacity = uint32_t(std::clamp(t["reticle_opacity"].value_or(int64_t(100)), int64_t(10), int64_t(100)));
    s.reticle_color = uint32_t(std::clamp(t["reticle_color"].value_or(int64_t(12183285)), int64_t(0), int64_t(16777215)));
    s.menu_aspect = uint32_t(std::clamp(t["menu_aspect"].value_or(int64_t(1)), int64_t(0), int64_t(2)));
    s.show_fps = t["show_fps"].value_or(false);
    s.show_frame_time = t["show_frame_time"].value_or(false);
    s.show_hud = t["show_hud"].value_or(true);
    s.movie_aspect_fit = t["movie_aspect_fit"].value_or(true);
    s.hd_menus = t["hd_menus"].value_or(false);
    s.hd_artwork = t["hd_artwork"].value_or(true);
    s.aniso = t["anisotropic_filtering"].value_or(s.aniso);
    s.msaa_samples = t["msaa_samples"].value_or(s.msaa_samples);
    if (s.msaa_samples != 2 && s.msaa_samples != 4) s.msaa_samples = 1;
    s.custom_textures = t["custom_textures"].value_or(s.custom_textures);
    s.dump_textures = t["dump_textures"].value_or(s.dump_textures);
    s.texture_dump_format = std::min(t["texture_dump_format"].value_or(s.texture_dump_format), 1u);
    s.join_ip = t["join_ip"].value_or(s.join_ip);
    for (const Option& o : kGame.options) {
        if (o.flag) *o.flag = t[o.key].value_or(*o.flag);
        else *o.value = t[o.key].value_or(*o.value);
    }
    if (kGame.load) kGame.load(&t);
}

namespace {

toml::table Table() {
    const Settings& s = Get();
    toml::table t{{"display_mode", kModes[uint32_t(s.display_mode)]},
                  {"width", int64_t(s.width)},
                  {"height", int64_t(s.height)},
                  {"render_percent", int64_t(s.render_percent)},
                  {"fps_cap", int64_t(s.fps_cap)},
                  {"vsync", s.vsync},
                  {"ambient_occlusion", s.ambient_occlusion},
                  {"lens_flare", s.lens_flare},
                  {"sound_output", int64_t(s.sound_output)},
                  {"aspect_ratio", int64_t(s.aspect_ratio)},
                  {"brightness", int64_t(s.brightness)},
                  {"hud_scale", int64_t(s.hud_scale)},
                  {"hud_safe_area", int64_t(s.hud_safe_area)},
                  {"reticle_size", int64_t(s.reticle_size)},
                  {"reticle_opacity", int64_t(s.reticle_opacity)},
                  {"reticle_color", int64_t(s.reticle_color)},
                  {"menu_aspect", int64_t(s.menu_aspect)},
                  {"show_fps", s.show_fps},
                  {"show_frame_time", s.show_frame_time},
                  {"show_hud", s.show_hud},
                  {"movie_aspect_fit", s.movie_aspect_fit},
                  {"hd_artwork", s.hd_artwork},
                  {"hd_menus", s.hd_menus},
                  {"anisotropic_filtering", int64_t(s.aniso)},
                  {"msaa_samples", int64_t(s.msaa_samples)},
                  {"custom_textures", s.custom_textures},
                  {"dump_textures", s.dump_textures},
                  {"texture_dump_format", int64_t(s.texture_dump_format)},
                  {"join_ip", s.join_ip}};
    for (const Option& o : kGame.options) {
        if (o.flag) t.insert(o.key, *o.flag);
        else t.insert(o.key, int64_t(*o.value));
    }
    if (kGame.save) kGame.save(&t);
    return t;
}

}  // namespace

void Save() {
    std::ofstream f(File());
    f << Table() << "\n";
}

void LogSettings() {
    std::ostringstream text;
    text << Table();
    std::istringstream lines(text.str());
    LOGR("Settings:");
    for (std::string line; std::getline(lines, line);)
        if (!line.empty()) LOGR("  %s", line.c_str());
}

Mode Desktop() {
    HMONITOR mon = MonitorFromWindow(static_cast<HWND>(Window()), MONITOR_DEFAULTTOPRIMARY);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (GetMonitorInfoW(mon, &mi) && EnumDisplaySettingsW(mi.szDevice, ENUM_REGISTRY_SETTINGS, &dm))
        return {dm.dmPelsWidth, dm.dmPelsHeight};
    return {uint32_t(GetSystemMetrics(SM_CXSCREEN)), uint32_t(GetSystemMetrics(SM_CYSCREEN))};
}

Mode Output() {
    const Settings& s = Get();
    if (s.width && s.height) return {s.width, s.height};
    return Desktop();
}

bool Widescreen() { return RenderAspect() > 1.34f; }

// Output for every frame: the desktop mode lookup reads the registry, so it runs again only when the resolution
// setting or the window's monitor changes
Mode CachedOutput() {
    struct Key {
        uint32_t width;
        uint32_t height;
        HMONITOR monitor;
        bool operator==(const Key&) const = default;
    };
    static std::mutex lock;
    static Key key{};
    static Mode mode{};
    const Settings& s = Get();
    Key now{s.width, s.height, MonitorFromWindow(static_cast<HWND>(Window()), MONITOR_DEFAULTTOPRIMARY)};
    std::lock_guard<std::mutex> guard(lock);
    if (!(now == key) || !mode.height) {
        key = now;
        mode = Output();
    }
    return mode;
}

float RenderAspect() {
    constexpr float ratios[] = {0, 4.f/3, 16.f/9, 16.f/10, 21.f/9, 32.f/9};
    const auto index = Get().aspect_ratio;
    if (index > 0 && index < 6) return ratios[index];
    const auto m = CachedOutput();
    return m.height ? std::clamp(float(m.width)/m.height, 4.f/3, 32.f/9) : 16.f/9;
}

float RenderScale(uint32_t guest_height) {
    float h = CachedOutput().height * (Get().render_percent / 100.0f);
    return guest_height ? std::max(h / guest_height, 0.1f) : 1.0f;
}

}  // namespace app
