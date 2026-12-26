#include "fist_icon.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include "sdl_input.h"
#endif
#include "pc_controls.h"
#include "menu_skin.h"
#include "input_symbols.h"
#include "instruction_text.h"
#include "graphics_view.h"
#include "app/app.h"
#include "audio/audio.h"
#include "core/log.h"
#include "gpu/backend.h"
#include <imgui.h>
#include <toml++/toml.hpp>
#include <chrono>
#include <atomic>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>

namespace pc {
namespace {
std::mutex mutex;
State state;
std::array<Binding, kActionCount> bindings = kDefaults;
float sensitivity = 1.0f;
bool invert = false, captured = true, focused = false, overlay = false;
bool invert_jetpack_mouse = false;
MenuSurface menu = MenuSurface::None;
uint32_t menu_owner = 0, menu_descriptor = 0, menu_modal = 0;
MenuPointer pointer;
int pointer_x = -1, pointer_y = -1;
SettingsPage page = SettingsPage::Controls;
int graphics_section = 0;
bool hd_textures_installed = false;
bool HasHdTexturePack(const std::filesystem::path& root) {
    std::error_code ec;
    const auto folder = root / "textures/replacement/precog-hd";
    if (!std::filesystem::is_regular_file(folder / "manifest.json", ec)) return false;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != ".dds" || !it->is_regular_file(ec) || it->file_size(ec) <= 128) continue;
        uint32_t header[2]{};
        std::ifstream input(it->path(), std::ios::binary);
        if (input.read(reinterpret_cast<char*>(header), sizeof(header)) && header[0] == 0x20534444 && header[1] == 124) return true;
    }
    return false;
}
constexpr uint32_t kFrameRates[] = {60, 90, 120, 144, 165, 240, 0};
AudioValues audio_draft{}, audio_saved{};
bool audio_override = false;
std::array<bool, 4> pad_release{};
bool ui_armed = false;
bool ui_has_popup = false;
bool ui_item_active = false;
unsigned ui_block_frames = 0;
ImFont* menu_font = nullptr;
HWND window = nullptr;
int rebind = -1;
bool raw_mouse = false;
bool left_shoulder = false, centered_shoulder = false, shoulder_pad_armed = false;
void CycleShoulder() {
    if (centered_shoulder) { centered_shoulder=false; left_shoulder=true; }
    else if (left_shoulder) left_shoulder=false;
    else centered_shoulder=true;
}
std::string status;
NativeMenuState native_menu;
NativeMenuCommand native_command;
app::Settings draft;
std::atomic<uint32_t> gameplay_fov_percent{100};
std::atomic<bool> unlock_all_characters{false};
std::atomic<bool> shoulder_camera{false}, persistent_physics{false}, controller_prompts{false};
std::atomic<bool> lens_flare{true};
bool mouse_prompts = true;
bool menu_activity = true;
std::array<input::Pad, 4> previous_pads{};
uint64_t look_serial = 0, look_epoch = 0;
uint64_t lock_serial = 0, lock_published = 0;
uint64_t fire_serial = 0, fire_published = 0;
uint64_t reticle_serial = 0, reticle_epoch = 0;
unsigned grab_trace_rows = 0;
bool reticle_active = false;
float look_stick_x = 0, look_stick_y = 0;
int device_mouse_x = -1, device_mouse_y = -1;
int draft_fov_percent = 100;
using Clock = std::chrono::steady_clock;
struct Prompt { uint32_t code = 0; float x = 0, y = 0, w = 0, h = 0; };
std::array<Prompt, 5> prompts{};
uint32_t prompt_owner = 0;
bool prompts_rendered = false;
uint32_t pause_escape_owner = 0;
bool escape_gameplay = true;
bool startup_active = false, startup_key = false;
Clock::time_point startup_frame{};
struct InputPrompt { uint32_t action; float x, y, w, h; uint8_t alpha; uint32_t button; };
input::Family controller_family = input::Family::Xbox;
std::vector<InputPrompt> input_prompts;
struct NativeUiFrame {
    std::array<Prompt, 5> prompts;
    std::vector<InputPrompt> inputs;
    MenuSurface surface;
    bool rendered, controller, mouse;
    input::Family family;
};
thread_local std::optional<NativeUiFrame> presented_ui;
NativeUiFrame TakeNativeUi() {
    NativeUiFrame frame{prompts, std::move(input_prompts), menu, prompts_rendered,
                        controller_prompts.load(), mouse_prompts, controller_family};
    input_prompts.clear();
    prompts_rendered = false;
    return frame;
}
auto last_frame = Clock::now();
auto fire_pressed_at = last_frame, fire_published_at = last_frame;
constexpr UINT kUpdateCursor = WM_APP + 71;
constexpr const char* names[kActionCount] = {"D-pad up", "D-pad down", "D-pad left", "D-pad right",
    "Start / pause", "Back", "Left stick click", "Recenter camera", "Jump / confirm", "Grab / back", "Reload", "Y",
    "Draw / holster weapon", "Crouch", "Block", "Attack / fire", "Move left", "Move right", "Move back", "Move forward", "Run (hold)", "Lock on / release",
    "Kick / strong attack", "Next weapon", "Previous weapon", "Weapon wheel (hold)"};
WheelInventory wheel_inventory{};
bool wheel_held=false, wheel_ready=false;
float wheel_x=0, wheel_y=0;
unsigned wheel_selection=0;
uint64_t wheel_serial=0;
uint32_t wheel_hero=0,wheel_weapon=0;
Clock::time_point wheel_frame{};
bool WheelVisible() { return wheel_held && wheel_ready && Clock::now()-wheel_frame<std::chrono::milliseconds(250); }
void CancelWheel() { wheel_held=wheel_ready=false;wheel_inventory={};wheel_x=wheel_y=0;wheel_selection=0; }
bool Active() { return focused && captured && !overlay && !wheel_held; }
bool PointerCaptured() { return focused && captured && !overlay && menu == MenuSurface::None; }
bool MenuCursorOwned() { return focused && (overlay || menu != MenuSurface::None); }
bool PointerVisible() { return MenuCursorOwned() && !controller_prompts.load(); }
bool NativePointer() { return focused && !overlay && menu != MenuSurface::None && menu_owner && menu_descriptor; }
void ClearPointer() { pointer = {}; pointer_x = pointer_y = -1; }
void Clear() {
    menu_activity = true;
    CancelWheel();wheel_serial=0;wheel_hero=wheel_weapon=0;
    startup_key = false;
    pause_escape_owner = 0;
    state.Clear(); ++look_serial; ++look_epoch;
    input_prompts.clear();
    shoulder_pad_armed = false;
    lock_serial = lock_published = 0;
    fire_serial = fire_published = 0;
    reticle_active = false;
    look_stick_x = look_stick_y = 0;
    last_frame = Clock::now();
}
void UpdateCursor() {
#ifdef _WIN32
    if (PointerCaptured() && window && !IsIconic(window)) {
        RECT r{};
        if (GetClientRect(window, &r) && r.right > r.left && r.bottom > r.top) {
            MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&r), 2);
            ClipCursor(&r);
            SetCursor(nullptr);
        }
    } else {
        ClipCursor(nullptr);
        SetCursor(MenuCursorOwned() ? nullptr : LoadCursorW(nullptr, IDC_ARROW));
    }
#else
    if (!window) return;
    SDL_SetWindowRelativeMouseMode(window,PointerCaptured());
    if (PointerCaptured() || MenuCursorOwned()) SDL_HideCursor(); else SDL_ShowCursor();
#endif
}
void CloseSettings() {
    overlay = false; rebind = -1; Clear(); ClearPointer();
    pad_release.fill(true);
    PostMessageW(window, kUpdateCursor, 0, 0);
}
void OpenPage(SettingsPage next) {
    if (next == SettingsPage::Graphics) hd_textures_installed = HasHdTexturePack(app::ExeDir());
    graphics_section = 0;
    native_command = {};
    page = next; overlay = true; rebind = -1; status.clear(); Clear(); ClearPointer();
    ui_armed = false; ui_block_frames = 2;
    ui_has_popup = ui_item_active = false;
    pad_release.fill(true);
    PostMessageW(window, kUpdateCursor, 0, 0);
}
bool ValidKey(int key) { return key >= 0 && key <= kWheelDown && key != VK_F1 && key != VK_F3 && key != VK_F10; }
bool KeyboardPromptKey(unsigned key) {
    if (key == VK_ESCAPE) return false;
    auto bound = [key](const Binding& binding) { return key == binding.primary || key == binding.alternate; };
    const bool modifier = key == VK_SHIFT || key == VK_LSHIFT || key == VK_RSHIFT ||
        key == VK_CONTROL || key == VK_LCONTROL || key == VK_RCONTROL ||
        key == VK_MENU || key == VK_LMENU || key == VK_RMENU || key == VK_LWIN || key == VK_RWIN;
    if (rebind >= 0 || key == VK_F10) return true;
    if (overlay) {
        return key == VK_TAB || key == VK_RETURN || key == VK_SPACE || key == VK_ESCAPE ||
            (key >= VK_PRIOR && key <= VK_DOWN) || (ui_item_active && !modifier) ||
            ((menu == MenuSurface::MainOptions || menu == MenuSurface::PauseOptions) && bound(bindings[9]));
    }
    if (menu != MenuSurface::None) {
        // Native 3B470 supplies menu actions from D-pad, Start/Back, A/B/X/Y and the left stick.
        for (int action : {0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 16, 17, 18, 19})
            if (bound(bindings[action])) return true;
        return false;
    }
    return !modifier || std::any_of(bindings.begin(), bindings.end(), bound);
}
std::string KeyName(int key) {
    if (!key) return "Unbound";
    if (key == kWheelUp) return "Wheel up";
    if (key == kWheelDown) return "Wheel down";
    if (key == VK_LBUTTON) return "Mouse left";
    if (key == VK_RBUTTON) return "Mouse right";
    if (key == VK_MBUTTON) return "Mouse middle";
    if (key == VK_XBUTTON1) return "Mouse 4";
    if (key == VK_XBUTTON2) return "Mouse 5";
    if (key == VK_LEFT) return "Left";
    if (key == VK_RIGHT) return "Right";
    if (key == VK_UP) return "Up";
    if (key == VK_DOWN) return "Down";
#ifdef _WIN32
    char text[80]{};
    GetKeyNameTextA(LONG(MapVirtualKeyW(UINT(key), MAPVK_VK_TO_VSC) << 16), text, sizeof(text));
    return *text ? text : std::to_string(key);
#else
    return BindingName(key);
#endif
}
std::string PromptKeyName(int key) {
    switch (key) {
    case VK_LBUTTON: return "LMB"; case VK_RBUTTON: return "RMB"; case VK_MBUTTON: return "MMB";
    case VK_XBUTTON1: return "M4"; case VK_XBUTTON2: return "M5";
    case VK_SPACE: return "Space"; case VK_CONTROL: return "Ctrl"; case VK_CAPITAL: return "Caps Lock";
    case VK_SHIFT: return "Shift"; case VK_RETURN: return "Enter"; case VK_ESCAPE: return "Esc";
    default: return KeyName(key);
    }
}
void WriteControls(toml::table& t) {
    toml::table keys;
    for (int i = 0; i < kActionCount; ++i)
        keys.insert(std::to_string(i), toml::array{int64_t(bindings[i].primary), int64_t(bindings[i].alternate)});
    t.insert_or_assign("pc_controls", toml::table{{"sensitivity", sensitivity}, {"invert_mouse_y", invert}, {"invert_jetpack_mouse_y", invert_jetpack_mouse}, {"bindings", keys}});
}
bool Persist() {
    const auto path = app::ExeDir() / app::kGame.settings;
    const auto temporary = std::filesystem::path(path.wstring() + L".pc.tmp");
    try {
        toml::table t;
        if (std::filesystem::exists(path)) t = toml::parse_file(path.string());
        WriteControls(t);
        if (page == SettingsPage::Audio) {
            t.insert_or_assign("audio_levels", toml::array{audio_draft.volume[0],audio_draft.volume[1],audio_draft.volume[2]});
            t.insert_or_assign("audio_subtitles", audio_draft.subtitles);
        }
        const char* modes[] = {"fullscreen", "borderless", "windowed"};
        t.insert_or_assign("display_mode", modes[uint32_t(draft.display_mode)]);
        t.insert_or_assign("width", int64_t(draft.width));
        t.insert_or_assign("height", int64_t(draft.height));
        t.insert_or_assign("render_percent", int64_t(draft.render_percent));
        t.insert_or_assign("fps_cap", int64_t(draft.fps_cap));
        t.insert_or_assign("vsync", draft.vsync);
        t.insert_or_assign("anisotropic_filtering", int64_t(draft.aniso));
#ifdef _WIN32
        t.insert_or_assign("msaa_samples", int64_t(draft.msaa_samples));
        t.insert_or_assign("ambient_occlusion", draft.ambient_occlusion);
#else
        t.insert_or_assign("ambient_occlusion", draft.ambient_occlusion);
        t.insert_or_assign("msaa", int64_t(draft.msaa_samples));
#endif
        t.insert_or_assign("lens_flare", draft.lens_flare);
#ifdef _WIN32
        t.insert_or_assign("aspect_ratio", int64_t(draft.aspect_ratio));
#else
        t.insert_or_assign("aspect_ratio", draft.aspect_ratio);
#endif
        t.insert_or_assign("brightness", int64_t(draft.brightness));
        t.insert_or_assign("hud_scale", int64_t(draft.hud_scale));
        t.insert_or_assign("hud_safe_area", int64_t(draft.hud_safe_area));
        t.insert_or_assign("reticle_size", int64_t(draft.reticle_size));
        t.insert_or_assign("reticle_opacity", int64_t(draft.reticle_opacity));
        t.insert_or_assign("reticle_color", int64_t(draft.reticle_color));
        t.insert_or_assign("menu_aspect", int64_t(draft.menu_aspect));
        t.insert_or_assign("show_fps", draft.show_fps);
        t.insert_or_assign("show_frame_time", draft.show_frame_time);
        t.insert_or_assign("show_hud", draft.show_hud);
        t.insert_or_assign("movie_aspect_fit", draft.movie_aspect_fit);
        t.insert_or_assign("hd_artwork", draft.hd_artwork);
        t.insert_or_assign("hd_menus", draft.hd_menus);
        t.insert_or_assign("custom_textures", draft.custom_textures);
        t.insert_or_assign("sound_output", int64_t(draft.sound_output));
        t.insert_or_assign("gameplay_fov_percent", int64_t(draft_fov_percent));
        t.insert_or_assign("unlock_all_characters", unlock_all_characters.load());
        t.insert_or_assign("shoulder_camera", shoulder_camera.load());
        t.insert_or_assign("persistent_physics", persistent_physics.load());
        std::ofstream out(temporary, std::ios::trunc);
        out << t << '\n'; out.flush();
        if (!out) throw std::runtime_error("Settings write failed");
        out.close();
        if (!out) throw std::runtime_error("Settings close failed");
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Settings replacement failed");
#else
        std::filesystem::rename(temporary,path);
#endif
        const auto previous = app::Get();
        app::Get() = draft;
        gameplay_fov_percent.store(uint32_t(draft_fov_percent));
        if (previous.display_mode != draft.display_mode || previous.width != draft.width || previous.height != draft.height)
            app::ApplyDisplay();
        lens_flare.store(draft.lens_flare);
#ifdef _WIN32
        if (page == SettingsPage::Audio) { audio_saved = audio_draft; audio_override = true; app::Get().sound_output = draft.sound_output; audio::RequestOutput(draft.sound_output); }
#else
        if (page == SettingsPage::Audio) { audio_saved = audio_draft; audio_override = true; }
#endif
        status = "Saved. Settings apply now.";
        return true;
    } catch (const std::exception& e) {
        status = std::string("Could not save: ") + e.what();
        return false;
    }
}
} // namespace

void Load(const void* table) {
    std::lock_guard lock(mutex);
    auto& settings = app::Get();
    settings.fps_cap = 60;
    const auto cap_node = (*static_cast<const toml::table*>(table))["fps_cap"].as_integer();
    const auto requested_cap = cap_node ? cap_node->get() : int64_t(60);
    for (const auto cap : kFrameRates) if (requested_cap == cap) settings.fps_cap = cap;
    settings.render_percent = std::clamp(settings.render_percent, 25u, 200u);
    settings.aniso = std::min(settings.aniso, 16u);
    bindings = kDefaults;
    const auto& t = *static_cast<const toml::table*>(table);
    settings.lens_flare = t["lens_flare"].value_or(true);
    lens_flare.store(settings.lens_flare);
    gameplay_fov_percent.store(uint32_t(std::clamp(t["gameplay_fov_percent"].value_or(int64_t(100)), int64_t(80), int64_t(125))));
    const auto unlock = t["unlock_all_characters"].as_boolean();
    unlock_all_characters.store(unlock && unlock->get());
    const auto shoulder = t["shoulder_camera"].as_boolean();
    shoulder_camera.store(shoulder && shoulder->get());
    const auto physics = t["persistent_physics"].as_boolean();
    persistent_physics.store(physics && physics->get());
    audio_override = false;
    if (auto levels = t["audio_levels"].as_array(); levels && levels->size() == 3) {
        bool valid = true;
        for (int i=0;i<3;++i) {
            auto v = levels->get(i)->value<int>();
            if (!v || *v<0 || *v>10) valid=false;
            else audio_saved.volume[i]=*v;
        }
        audio_saved.subtitles=t["audio_subtitles"].value_or(false);
        audio_override=valid;
    }
    auto controls = t["pc_controls"];
    const float value = controls["sensitivity"].value_or(1.0f);
    sensitivity = std::isfinite(value) ? std::clamp(value, 0.1f, 10.0f) : 1.0f;
    invert = controls["invert_mouse_y"].value_or(false);
    invert_jetpack_mouse = controls["invert_jetpack_mouse_y"].value_or(false);
    bool run_binding_loaded = false, kick_binding_loaded = false, wheel_binding_loaded = false;
    for (int i = 0; i < kActionCount; ++i) {
        auto a = controls["bindings"][std::to_string(i)].as_array();
        if (!a || a->size() != 2) continue;
        const int first = a->get(0)->value_or(-1), second = a->get(1)->value_or(-1);
        if (ValidKey(first) && ValidKey(second)) {
            bindings[i] = {uint16_t(first), uint16_t(second)};
            if (i == 20) run_binding_loaded = true;
            if (i == 22) kick_binding_loaded = true;
            if (i == 25) wheel_binding_loaded = true;
        }
    }
    if (!wheel_binding_loaded) {
        for (int i = 0; i < 25; ++i)
            if (i != 5 && (bindings[i].primary == VK_TAB || bindings[i].alternate == VK_TAB)) bindings[25] = {};
    }
    if (!kick_binding_loaded) {
        for (int i = 0; i < 22; ++i)
            if (bindings[i].primary == 'V' || bindings[i].alternate == 'V') bindings[22] = {};
    }
    // Older default layouts used Shift for crouch, before the dedicated Run action existed.
    const bool legacy_crouch = !run_binding_loaded && bindings[13].primary == VK_SHIFT && !bindings[13].alternate;
    // Move only the untouched Ctrl/Caps Lock defaults; preserve customized rows and alternates.
    const bool old_pair = bindings[12].primary == VK_CONTROL && !bindings[12].alternate &&
        bindings[13].primary == VK_CAPITAL && !bindings[13].alternate;
    if (legacy_crouch || old_pair) {
        if (bindings[12].primary == VK_CONTROL && !bindings[12].alternate) bindings[12] = kDefaults[12];
        bindings[13] = kDefaults[13];
    }
    Clear(); // Binding identities changed; old per-key press counters cannot carry over.
}
void Save(void* table) {
    std::lock_guard lock(mutex);
    WriteControls(*static_cast<toml::table*>(table));
    if (audio_override) {
        static_cast<toml::table*>(table)->insert_or_assign("audio_levels",toml::array{audio_saved.volume[0],audio_saved.volume[1],audio_saved.volume[2]});
        static_cast<toml::table*>(table)->insert_or_assign("audio_subtitles",audio_saved.subtitles);
    }
    static_cast<toml::table*>(table)->insert_or_assign("gameplay_fov_percent", int64_t(gameplay_fov_percent.load()));
    static_cast<toml::table*>(table)->insert_or_assign("unlock_all_characters", unlock_all_characters.load());
    static_cast<toml::table*>(table)->insert_or_assign("shoulder_camera", shoulder_camera.load());
    static_cast<toml::table*>(table)->insert_or_assign("persistent_physics", persistent_physics.load());
}
float GameplayFovScale() { return gameplay_fov_percent.load() / 100.0f; }
bool AlternateHeroesUnlocked() { return unlock_all_characters.load(); }
bool ShoulderCameraEnabled() { return shoulder_camera.load(); }
bool ShoulderLookSnapshot(ShoulderLook& look) {
    std::lock_guard lock(mutex);
    look = {};
    if (!shoulder_camera.load() || !focused || overlay || menu != MenuSurface::None || pad_release[0] ||
        GetForegroundWindow() != window || Clock::now() - last_frame > std::chrono::milliseconds(250)) return false;
    look = {look_serial, look_epoch, captured ? state.look_yaw : 0, captured ? state.look_pitch : 0, look_stick_x, look_stick_y,
            captured && state.Bound(20, bindings), left_shoulder,
            captured && (state.Bound(17, bindings) != state.Bound(16, bindings) ||
                         state.Bound(19, bindings) != state.Bound(18, bindings))};
    if (wheel_held) return false;
    look.centered_shoulder = centered_shoulder;
    look.aim_held = captured && state.Bound(14, bindings);
    return true;
}
bool WeaponWheelRequested() { std::lock_guard lock(mutex);return wheel_held && focused && captured && !overlay && menu==MenuSurface::None; }
void PublishWeaponWheel(const WheelInventory& inventory) {
    std::lock_guard lock(mutex);
    if (!wheel_held) return;
    if (!inventory.world || !inventory.hero || !inventory.count || inventory.count>inventory.items.size() ||
        (wheel_ready && (inventory.hero!=wheel_inventory.hero || inventory.world!=wheel_inventory.world))) { Clear();return; }
    wheel_inventory=inventory;wheel_ready=true;wheel_frame=Clock::now();
    wheel_selection=std::min(wheel_selection,inventory.count-1);
}
bool WeaponWheelSlow(uint32_t world) {
    std::lock_guard lock(mutex);
    return focused && captured && !overlay && menu==MenuSurface::None && GetForegroundWindow()==window && WheelVisible() && wheel_inventory.world==world;
}
bool GameplayActionSnapshot(GameplayActions& actions) {
    std::lock_guard lock(mutex);
    actions = {};
    if (!Active() || menu != MenuSurface::None || pad_release[0] || GetForegroundWindow() != window ||
        Clock::now() - last_frame > std::chrono::milliseconds(250)) return false;
    if (wheel_held) return false;
    actions = {state.Bound(8, bindings), state.Bound(13, bindings), state.Bound(14, bindings), state.Bound(15, bindings),
               state.Bound(9, bindings), look_epoch};
    actions.wheel_serial=wheel_serial;actions.wheel_hero=wheel_hero;actions.wheel_weapon=wheel_weapon;
    actions.weapon = state.Bound(12, bindings);
    actions.kick = state.Bound(22, bindings);
    actions.reload_pressed = state.Pressed(10, bindings);
    actions.next_weapon_pressed = state.Pressed(23, bindings);
    actions.previous_weapon_pressed = state.Pressed(24, bindings);
    actions.serial = look_serial;
    actions.reload_serial = state.PressSerial(10, bindings);
    actions.next_weapon_serial = state.PressSerial(23, bindings);
    actions.previous_weapon_serial = state.PressSerial(24, bindings);
    return true;
}
bool CrouchSnapshot(bool& held, uint64_t& epoch) {
    GameplayActions actions;
    const bool available = GameplayActionSnapshot(actions);
    held = actions.crouch; epoch = actions.epoch;
    return available;
}
bool LockOnSnapshot(uint64_t& press_serial, uint64_t& epoch) {
    std::lock_guard lock(mutex);
    press_serial = 0; epoch = 0;
    if (!Active() || menu != MenuSurface::None || pad_release[0] || GetForegroundWindow() != window ||
        Clock::now() - last_frame > std::chrono::milliseconds(250)) return false;
    press_serial = lock_published; epoch = look_epoch;
    return true;
}
bool PersistentPhysicsEnabled() { return persistent_physics.load(); }
bool LensFlareEnabled() { return lens_flare.load(); }
bool FireSnapshot(bool& held, uint64_t& press_serial, uint64_t& epoch, uint32_t& press_age_ms) {
    std::lock_guard lock(mutex);
    held = false; press_serial = 0; epoch = 0; press_age_ms = UINT32_MAX;
    const auto now = Clock::now();
    if (!Active() || menu != MenuSurface::None || pad_release[0] || GetForegroundWindow() != window ||
        now - last_frame > std::chrono::milliseconds(250)) return false;
    held = state.Bound(15, bindings); press_serial = fire_published; epoch = look_epoch;
    if (press_serial) press_age_ms = uint32_t(std::clamp<int64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now-fire_published_at).count(), 0, UINT32_MAX));
    return true;
}
void FirearmReticle(uint64_t serial, uint64_t epoch) {
    std::lock_guard lock(mutex);
    if (!shoulder_camera.load() || epoch != look_epoch || serial != look_serial ||
        !focused || overlay || menu != MenuSurface::None) return;
    reticle_serial = serial; reticle_epoch = epoch; reticle_active = true;
}
bool ControllerPrompts() { return controller_prompts.load(); }
bool PrepareUi() {
    std::lock_guard lock(mutex);
    if (!menu_font) return false;
    const auto& settings = app::Get();
    const auto pack = settings.custom_textures ? app::ExeDir()/"textures/replacement/precog-hd" : std::filesystem::path{};
    return menu_skin::Refresh(ImGui::GetIO().Fonts, settings.hd_menus, pack);
}
void Window(void* hwnd) {
    std::lock_guard lock(mutex);
    window = static_cast<HWND>(hwnd);
    draft = app::Get();
    draft_fov_percent = int(gameplay_fov_percent.load());
    if (ImGui::GetCurrentContext()) {
        auto* atlas=ImGui::GetIO().Fonts;
        menu_font = menu_skin::Initialize(atlas, app::Get().hd_menus,
            app::Get().custom_textures ? app::ExeDir()/"textures/replacement/precog-hd" : std::filesystem::path{});
        // Lazy GetTexDataAsRGBA32 converts alpha after Build and discards custom colors.
        if (!atlas->Build()) LOGE("PC menu atlas build failed");
    }
#ifdef _WIN32
    RAWINPUTDEVICE mouse{0x01, 0x02, 0, window};
    raw_mouse = RegisterRawInputDevices(&mouse, 1, sizeof(mouse)) != FALSE;
    if (!raw_mouse) LOGE("PC mouse registration failed: %lu", GetLastError());
#else
    raw_mouse = true;
    cursorEvent = SDL_RegisterEvents(1);
    activeWindow = SDL_GetKeyboardFocus();
#endif
    focused = GetForegroundWindow() == window;
    Clear(); UpdateCursor();
}
bool Message(void*, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    std::lock_guard lock(mutex);
    *result = 0;
    if (msg == WM_ACTIVATE || msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
        focused = msg == WM_SETFOCUS || (msg == WM_ACTIVATE && LOWORD(wp) != WA_INACTIVE);
        prompts = {}; prompt_owner = 0; prompts_rendered = false;
        Clear(); ClearPointer(); UpdateCursor();
    }
    if (msg == WM_DESTROY) {
        focused = false; prompts = {}; prompt_owner = 0; prompts_rendered = false;
        Clear(); ClearPointer(); UpdateCursor();
    }
    if (msg == WM_SIZE) ClearPointer();
    if (focused && msg == WM_MOUSEMOVE) {
        const int x = int(short(LOWORD(lp))), y = int(short(HIWORD(lp)));
        if (x != device_mouse_x || y != device_mouse_y) {
            menu_activity = true;
            controller_prompts.store(false);
            mouse_prompts = true;
            device_mouse_x = x; device_mouse_y = y;
        }
    }
    if (msg == kUpdateCursor || msg == WM_MOVE || msg == WM_SIZE) UpdateCursor();
#ifdef _WIN32
    if (msg == WM_SETCURSOR && (PointerCaptured() || MenuCursorOwned()) && LOWORD(lp) == HTCLIENT) { SetCursor(nullptr); *result = TRUE; return true; }
#endif
    if (NativePointer() && (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN)) {
        const int x = int(short(LOWORD(lp))), y = int(short(HIWORD(lp)));
        RECT client{};
        if (GetClientRect(window, &client) && client.right > 0 && client.bottom > 0 &&
            x >= 0 && y >= 0 && x < client.right && y < client.bottom) {
            pointer.x = float(x) / client.right; pointer.y = float(y) / client.bottom;
            const float aspect = app::RenderAspect();
            graphics_view::FitAspect(aspect, float(client.right)/client.bottom).Inverse(pointer.x, pointer.y);
            graphics_view::Menu(app::Get(), aspect).Inverse(pointer.x, pointer.y);
            if (msg == WM_MOUSEMOVE && (x != pointer_x || y != pointer_y)) pointer.moved = true;
            pointer_x = x; pointer_y = y;
            // Retain the accepted down position even if the pointer moves before the guest update.
            if (msg == WM_LBUTTONDOWN && !pointer.select) {
                pointer.select = true; pointer.select_x = pointer.x; pointer.select_y = pointer.y;
                static unsigned results_clicks = 0;
                if (menu == MenuSurface::Results && results_clicks++ < 32)
                    LOGR("RESULTS mouse_down owner=%08X page=%08X panel=%08X x=%.6f y=%.6f client=%ldx%ld", menu_owner, menu_descriptor, menu_modal, pointer.select_x, pointer.select_y, client.right, client.bottom);
            }
            if (msg == WM_RBUTTONDOWN) pointer.back = true;
        }
    }
    unsigned key = 0;
    bool down = false, key_event = false, wheel_event = false;
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYUP) {
        key = unsigned(wp); down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN; key_event = true;
        if (down && (lp & (intptr_t(1) << 30))) return false;
    } else if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP) { key = VK_LBUTTON; down = msg == WM_LBUTTONDOWN; key_event = true; }
    else if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP) { key = VK_RBUTTON; down = msg == WM_RBUTTONDOWN; key_event = true; }
    else if (msg == WM_MBUTTONDOWN || msg == WM_MBUTTONUP) { key = VK_MBUTTON; down = msg == WM_MBUTTONDOWN; key_event = true; }
    else if (msg == WM_XBUTTONDOWN || msg == WM_XBUTTONUP) { key = HIWORD(wp) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2; down = msg == WM_XBUTTONDOWN; key_event = true; }
    else if (msg == WM_MOUSEWHEEL && focused && GetForegroundWindow() == window) {
        const int delta = short(HIWORD(wp));
        if(delta)menu_activity=true;
        if (overlay && rebind >= 0 && delta) {
            key = delta > 0 ? kWheelUp : kWheelDown; key_event = down = wheel_event = true;
        } else if (Active() && menu == MenuSurface::None && !pad_release[0]) {
            state.wheel += delta;
            if (std::abs(state.wheel) >= WHEEL_DELTA) {
                key = state.wheel > 0 ? kWheelUp : kWheelDown;
                state.wheel %= WHEEL_DELTA;
                key_event = down = wheel_event = true;
            }
        }
    }
    if (key_event) {
        if (focused && GetForegroundWindow()==window) menu_activity=true;
        const bool wheel_binding = key==bindings[25].primary || (bindings[25].alternate && key==bindings[25].alternate);
        if (menu==MenuSurface::None && !overlay && rebind<0 && focused && captured && GetForegroundWindow()==window && wheel_binding) {
            state.Key(key,down);
            const bool held=state.held[bindings[25].primary] || (bindings[25].alternate && state.held[bindings[25].alternate]);
            if (held && !wheel_held) { wheel_held=true;wheel_ready=false;wheel_x=wheel_y=0;wheel_selection=0; }
            else if (!held && wheel_held) {
                const bool select=WheelVisible() && wheel_selection<wheel_inventory.count;
                const uint32_t hero=wheel_inventory.hero,weapon=select?wheel_inventory.items[wheel_selection].handle:0;
                Clear();
                if(select){wheel_serial=1;wheel_hero=hero;wheel_weapon=weapon;}
            }
            return true;
        }
        if (wheel_held && down && key==VK_RBUTTON) { Clear();return true; }
        if (menu == MenuSurface::Title && NativePointer() && GetForegroundWindow()==window &&
            msg != WM_SYSKEYDOWN && msg != WM_SYSKEYUP) {
            if (down) { pointer.select=true; pointer.back=false; controller_prompts.store(false); }
            return true;
        }
        if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYUP ||
             msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP) &&
            startup_active && Clock::now() - startup_frame <= std::chrono::milliseconds(250) &&
            focused && GetForegroundWindow() == window && !(msg == WM_SYSKEYDOWN && key == VK_F4)) {
            if (down) startup_key = true;
            return true;
        }
        if (key == VK_ESCAPE && rebind < 0) {
            if (focused && down && GetForegroundWindow() == window) {
                const bool paused = menu == MenuSurface::Pause || menu == MenuSurface::PauseOptions || menu == MenuSurface::PauseSubmenu;
                if (paused) {
                    const uint32_t owner = menu_owner;
                    if (overlay) CloseSettings(); else Clear();
                    ClearPointer(); pause_escape_owner = owner; UpdateCursor();
                } else if (menu == MenuSurface::None && escape_gameplay) {
                    if (overlay) CloseSettings();
                    if (wheel_held) Clear();
                    state.Key(key, true);
                }
            }
            if (!down) state.Key(key, false);
            return true;
        }
        static const bool trace_grab = [] {
            const char* value = diag::Environment("MR_CAMERA_TRACE");
            return value && !std::strcmp(value, "1");
        }();
        if (trace_grab && grab_trace_rows < 128 && key > 0 && key < state.held.size() &&
            (key == bindings[9].primary || key == bindings[9].alternate) && state.held[key] != down) {
            LOGR("INPUT event=pc_grab stage=host row=%u key=%u primary=%u alternate=%u down=%u previous=%u epoch=%llu publication=%llu focus=%u captured=%u overlay=%u menu=%u pad_release=%u foreground=%u",
                ++grab_trace_rows, key, unsigned(bindings[9].primary), unsigned(bindings[9].alternate), unsigned(down), unsigned(state.held[key]),
                static_cast<unsigned long long>(look_epoch), static_cast<unsigned long long>(look_serial),
                unsigned(focused), unsigned(captured), unsigned(overlay), unsigned(menu), unsigned(pad_release[0]), unsigned(GetForegroundWindow() == window));
        }
        if (wheel_held) return true;
        const bool keyboard = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
        if (focused && down && (!keyboard || KeyboardPromptKey(key))) {
            controller_prompts.store(false);
            mouse_prompts = !keyboard;
            if (mouse_prompts) {
                device_mouse_x = int(short(LOWORD(lp))); device_mouse_y = int(short(HIWORD(lp)));
            }
        }
        if (down && key == VK_F10) {
            if (!overlay && menu_modal) return true;
            if (overlay) CloseSettings(); else OpenPage(page);
            UpdateCursor(); return true;
        }
        if (down && key == VK_F1) { captured = !captured; Clear(); UpdateCursor(); return true; }
        if (overlay) {
            if (down && rebind >= 0) {
                if (key != VK_ESCAPE && ValidKey(int(key)) && !(rebind/2==25 && wheel_event)) {
                    auto& binding = bindings[rebind / 2];
                    auto& slot = rebind % 2 ? binding.alternate : binding.primary;
                    slot = key == VK_DELETE || key == VK_BACK ? 0 : uint16_t(key);
                }
                rebind = -1;
                ui_armed = false; ui_block_frames = 2;
            } else if (down && (key == VK_ESCAPE ||
                       (key == VK_RBUTTON && ui_armed && focused && GetForegroundWindow() == window) ||
                       ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) &&
                        (menu == MenuSurface::MainOptions || menu == MenuSurface::PauseOptions) &&
                        (key == bindings[9].primary || key == bindings[9].alternate))) &&
                       !ui_has_popup && !ui_item_active) { CloseSettings(); UpdateCursor(); }
            return wheel_event;
        }
        if (Active() && menu == MenuSurface::None && !pad_release[0] && GetForegroundWindow() == window &&
            down && key > 0 && key < state.held.size()) {
            auto press = [&](const Binding& binding) {
                const bool held = (binding.primary && state.held[binding.primary]) ||
                                  (binding.alternate && state.held[binding.alternate]);
                return !held && (key == binding.primary || key == binding.alternate);
            };
            if (press(bindings[21])) ++lock_serial;
            if (press(bindings[15])) { ++fire_serial; fire_pressed_at = Clock::now(); }
            if (shoulder_camera.load() && press(bindings[7])) CycleShoulder();
        }
        if ((Active() || (focused && menu != MenuSurface::None)) &&
            !(NativePointer() && (key == VK_LBUTTON || key == VK_RBUTTON))) {
            state.Key(key, down);
            if (wheel_event) state.Key(key, false);
        }
    }
    if (msg == WM_INPUT && PointerCaptured() && raw_mouse) {
#ifdef _WIN32
        RAWINPUT raw{}; UINT size = sizeof(raw);
        const UINT read = GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER));
        if (read != UINT(-1) && read >= sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE) && raw.header.dwType == RIM_TYPEMOUSE &&
            !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            const auto dx=raw.data.mouse.lLastX,dy=raw.data.mouse.lLastY;
#else
        const auto& motion=*reinterpret_cast<const SDL_MouseMotionEvent*>(lp);
        const int dx=int(motion.xrel),dy=int(motion.yrel);
        {
#endif
            if (wheel_held) {
                wheel_x=std::clamp(wheel_x+float(dx),-500.f,500.f);
                wheel_y=std::clamp(wheel_y+float(dy),-500.f,500.f);
            } else state.Mouse(dx, dy);
            if (dx || dy) { controller_prompts.store(false); mouse_prompts = true; }
        }
    }
    return false;
}
void PublishFrame() {
    std::lock_guard lock(mutex);
    const auto now = Clock::now();
    ++look_serial;
    if ((Active() || (focused && !overlay && menu != MenuSurface::None)) && GetForegroundWindow() == window)
        state.Publish(std::chrono::duration<double>(now - last_frame).count(), sensitivity, invert, invert_jetpack_mouse);
    else state.Clear();
    if (Active() && menu == MenuSurface::None && !pad_release[0] && GetForegroundWindow() == window) {
        lock_published = lock_serial;
        fire_published = fire_serial;
        fire_published_at = fire_pressed_at;
    }
    last_frame = now;
}
void Pad(int port, input::Pad& pad, bool jetpack, bool controller_invert) {
    if (port < 0 || port >= int(pad_release.size())) return;
    std::lock_guard lock(mutex);
    const auto& previous = previous_pads[port];
    bool activity = (pad.buttons & ~previous.buttons) != 0;
    for (int i = 0; i < 8; ++i) activity |= pad.analog[i] > 30 && previous.analog[i] <= 30;
    auto moved = [](int current, int old) { return std::abs(current) > 8000 && (std::abs(old) <= 8000 || std::abs(current - old) > 2000); };
    activity |= moved(pad.lx, previous.lx) || moved(pad.ly, previous.ly) || moved(pad.rx, previous.rx) || moved(pad.ry, previous.ry);
    // Inspect the physical sample before adding keyboard mappings or neutralizing an open page.
    if (pad.connected && activity && focused && GetForegroundWindow() == window) {
        controller_family=pad.family;
        menu_activity=true;
        if (!controller_prompts.exchange(true)) ClearPointer();
    }
    const bool shoulder_gameplay = port == 0 && shoulder_camera.load() && focused && !overlay && !wheel_held &&
        menu == MenuSurface::None && !pad_release[0] && GetForegroundWindow() == window;
    if (port == 0) {
        const bool pressed = pad.connected && (pad.buttons & 0x80);
        if (pressed && shoulder_gameplay && shoulder_pad_armed && !(previous.buttons & 0x80) &&
            Clock::now() - last_frame <= std::chrono::milliseconds(250))
            CycleShoulder();
        // A held stick click across focus/menu changes must first be released.
        shoulder_pad_armed = pad.connected && !pressed;
    }
    previous_pads[port] = pad;
    if (port == 0) {
        look_stick_x = look_stick_y = 0;
        const double length = std::hypot(double(pad.rx), double(pad.ry));
        if (pad.connected && focused && !overlay && GetForegroundWindow() == window && length > 8000.0) {
            const double strength = (std::min(length, 32767.0) - 8000.0) / (32767.0 - 8000.0);
            look_stick_x = float(pad.rx / length * strength);
            look_stick_y = float(pad.ry / length * strength);
        }
    }
    if (port == 0) pad.connected = true;
    if (wheel_held) { const bool connected=pad.connected;pad={};pad.connected=connected;return; }
    if (overlay || pad_release[port]) {
        const bool held = pad.buttons || std::any_of(std::begin(pad.analog), std::end(pad.analog), [](uint8_t v) { return v > 30; }) ||
            std::abs(int(pad.lx)) > 8000 || std::abs(int(pad.ly)) > 8000 || std::abs(int(pad.rx)) > 8000 || std::abs(int(pad.ry)) > 8000;
        pad_release[port] = overlay || held;
        const bool connected = pad.connected;
        pad = {}; pad.connected = connected;
        return;
    }
    if (port == 0 && (Active() || (focused && menu != MenuSurface::None)) && GetForegroundWindow() == window && Clock::now() - last_frame <= std::chrono::milliseconds(250))
        state.Merge(pad, bindings, menu == MenuSurface::None, jetpack && menu == MenuSurface::None, controller_invert);
    // A slow frame must not discard Pause with stale movement/look input.
    // The published tap survives key-up; focus/menu transitions still Clear it.
    if (port == 0 && Active() && menu == MenuSurface::None && escape_gameplay &&
        GetForegroundWindow() == window && state.snapshot[VK_ESCAPE] &&
        (bindings[4].primary == VK_ESCAPE || bindings[4].alternate == VK_ESCAPE)) {
        pad.connected = true;
        pad.buttons |= 0x10;
    }
    if (shoulder_gameplay) pad.buttons &= ~uint16_t(0x80);
}
void SetMenu(MenuSurface next, uint32_t owner, uint32_t descriptor, uint32_t modal) {
    std::lock_guard lock(mutex);
    if (menu == next && menu_owner == owner && menu_descriptor == descriptor && menu_modal == modal) return;
    if (overlay) CloseSettings();
    menu = next; menu_owner = owner; menu_descriptor = descriptor; menu_modal = modal;
    Clear(); ClearPointer();
    PostMessageW(window, kUpdateCursor, 0, 0);
}
void OpenSettings(SettingsPage next) {
    std::lock_guard lock(mutex);
    if (menu_modal) return;
    OpenPage(next);
}
void OpenSettings(SettingsPage next, MenuSurface surface, uint32_t owner, uint32_t descriptor) {
    std::lock_guard lock(mutex);
    // The native selection and its Options owner become visible together.
    menu = surface; menu_owner = owner; menu_descriptor = descriptor; menu_modal = 0;
    OpenPage(next);
}
bool NativeAudioValues(AudioValues& values) {
    std::lock_guard lock(mutex);
    if (!(overlay && page == SettingsPage::Audio)) audio_draft = audio_override ? audio_saved : values;
    if (!audio_override) return false;
    const bool changed = values.volume != audio_saved.volume || values.subtitles != audio_saved.subtitles;
    values = audio_saved;
    return changed;
}
bool NativeMenuExchange(const NativeMenuState& snapshot, NativeMenuCommand& command) {
    std::lock_guard lock(mutex);
    const bool same = native_menu.owner==snapshot.owner && native_menu.profile==snapshot.profile;
    native_menu=snapshot;
    command={};
    if (same && overlay && !menu_modal && menu_owner==snapshot.owner) command=native_command;
    native_command={};
    return command.kind!=0;
}
void NativeMenuResult(bool success) {
    std::lock_guard lock(mutex);
    status=success ? "Applied." : "Unavailable in the current game state.";
}
bool QuitToDesktop(uint32_t owner, uint32_t descriptor) {
    std::lock_guard lock(mutex);
    if (!focused || !window || overlay || rebind >= 0 || menu != MenuSurface::Main || menu_modal ||
        !owner || !descriptor || menu_owner != owner || menu_descriptor != descriptor || GetForegroundWindow() != window) return false;
    // Use the normal window close path so the runtime flushes its log and shuts down.
    if (PostMessageW(window, WM_CLOSE, 0, 0)) return true;
#ifdef _WIN32
    LOGR("MENU quit_to_desktop post_failed=%lu", GetLastError());
#else
    LOGR("MENU quit_to_desktop failed");
#endif
    return false;
}
bool ConsumePauseEscape(uint32_t owner) {
    std::lock_guard lock(mutex);
    if (!owner || pause_escape_owner != owner || !focused || GetForegroundWindow() != window) return false;
    pause_escape_owner = 0;
    return true;
}
void SetEscapeGameplay(bool enabled) {
    std::lock_guard lock(mutex);
    escape_gameplay = enabled;
}
bool StartupKeyFrame(bool active) {
    std::lock_guard lock(mutex);
    const bool pressed = active && startup_active && startup_key && focused && GetForegroundWindow() == window;
    startup_active = active; startup_key = false; startup_frame = Clock::now();
    return pressed;
}
bool ConsumeMenuPointer(uint32_t owner, uint32_t descriptor, uint32_t modal, MenuPointer& event) {
    std::lock_guard lock(mutex);
    static unsigned results_consumes = 0;
    if (menu == MenuSurface::Results && pointer.select && results_consumes++ < 32)
        LOGR("RESULTS pointer_query requested=%08X/%08X/%08X published=%08X/%08X/%08X ready=%u x=%.6f y=%.6f", owner, descriptor, modal, menu_owner, menu_descriptor, menu_modal, unsigned(NativePointer()), pointer.select_x, pointer.select_y);
    if (!NativePointer() || menu_owner != owner || menu_descriptor != descriptor || menu_modal != modal) return false;
    event = pointer;
    pointer.moved = pointer.select = pointer.back = false;
    return event.moved || event.select || event.back;
}
bool ReplaceMenuPrompt(uint32_t owner, uint32_t descriptor, uint32_t modal,
                       uint32_t slot, uint32_t count, uint32_t code, float x, float y, float w, float h) {
    std::lock_guard lock(mutex);
    // The native caller validates ownership before input/state changes and render-time publication.
    if (!owner || !descriptor || !count || count > prompts.size() || slot >= count ||
        code < 1 || code > 3 || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h) ||
        x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > 1.001f || y + h > 1.001f) return false;
    if (slot == 0 || prompt_owner != owner) {
        prompts = {}; prompt_owner = owner; prompts_rendered = false;
    }
    for (size_t i = count; i < prompts.size(); ++i) prompts[i] = {};
    const bool replace = overlay || !controller_prompts.load() || controller_family!=input::Family::Xbox;
    prompts[slot] = {replace ? code : 0, x, y, w, h};
    return replace;
}
void ClearMenuPrompts() {
    std::lock_guard lock(mutex);
    prompts = {}; prompt_owner = 0; prompts_rendered = false;
}
void RenderMenuPrompts(uint32_t owner) {
    std::lock_guard lock(mutex);
    if (owner && owner == prompt_owner) prompts_rendered = true;
}
bool ConsumeMenuActivity() {
    std::lock_guard lock(mutex);
    const bool reset=menu_activity || overlay || menu_modal || !focused || GetForegroundWindow()!=window ||
        (menu!=MenuSurface::Main && menu!=MenuSurface::Title);
    menu_activity=false;
    return reset;
}
bool SettingsOpen() {
    std::lock_guard lock(mutex);
    return overlay;
}
bool QueueInputPrompt(uint32_t action, float x, float y, float w, float h, uint8_t alpha, uint32_t button) {
    std::lock_guard lock(mutex);
    if (action >= kActionCount || !focused || overlay || (controller_prompts.load() && (controller_family==input::Family::Xbox || button>3)) || !menu_font ||
        input_prompts.size() >= 128 || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h) ||
        x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > 1.001f || y + h > 1.001f) return false;
    input_prompts.push_back({action, x, y, w, h, alpha, button});
    return true;
}

bool FormatInstruction(std::string_view original, uint32_t strong_action, std::string& text,
                       uint32_t draw_button, uint32_t fire_button) {
    using instruction::Kind;
    if (original == "Press START" || original == "PRESS START") {
        std::lock_guard lock(mutex);
        if (!focused || overlay || menu != MenuSurface::Title || controller_prompts.load()) return false;
        text="Press Any Key";return true;
    }
    const auto kind = instruction::Identify(original);
    if (kind == Kind::None) return false;
    std::lock_guard lock(mutex);
    if (!focused || overlay) return false;
    const bool shoulder = shoulder_camera.load();
    if (controller_prompts.load()) {
        if (!shoulder || (kind != Kind::Weapon && kind != Kind::FireTraining)) return false;
        const char* draw = nullptr;
        const char* fire = nullptr;
        if (draw_button == 7 && (fire_button == 3 || fire_button == 2)) {
            draw = "RT"; fire = fire_button == 3 ? "A" : "B";
        } else if (draw_button == 4 && fire_button == 7) {
            draw = "LT"; fire = "RT";
        } else return false;
        if(controller_family==input::Family::PlayStation){draw=draw_button==4?"L2":"R2";fire=fire_button==7?"R2":menu_skin::FaceLabel(controller_family,fire_button==3?0:1);}
        else if(controller_family==input::Family::Switch){draw=draw_button==4?"ZL":"ZR";fire=fire_button==7?"ZR":menu_skin::FaceLabel(controller_family,fire_button==3?0:1);}
        text = std::string(draw) + ": ready / holster. " + fire + ": fire. "+menu_skin::FaceLabel(controller_family,2)+": reload.";
        if (kind == Kind::FireTraining) text += " Defeat all the recruits to complete training.";
        return true;
    }
    const auto key = [&](uint32_t action) {
        const auto binding = bindings[action];
        return PromptKeyName(binding.primary ? binding.primary : binding.alternate);
    };
    const auto movement = [&] { return key(19) + "/" + key(16) + "/" + key(18) + "/" + key(17); };
    const auto weapon = [&] { return key(12) + ": draw or holster. " + key(15) + ": fire." +
        (shoulder ? " " + key(10) + ": reload." : ""); };
    if ((kind == Kind::Strong || kind == Kind::ComboQuick || kind == Kind::ComboGrab) &&
        strong_action != 10 && strong_action != 11) return false;
    switch (kind) {
    case Kind::Look: text = "Move the mouse to look. " + key(7) + (shoulder ? ": switch shoulders." : ": recenter the camera."); break;
    case Kind::Move: text = "Move with " + movement() + (shoulder ? ". Hold " + key(20) + " to run." : ". Hold a direction to run."); break;
    case Kind::JumpCrouch: text = key(8) + ": jump. " + key(13) + ": crouch. Try both now."; break;
    case Kind::Rail: text = "Face the ledge and press " + key(8) + " to jump up and grab the rail."; break;
    case Kind::Shimmy: text = "Use " + key(16) + " or " + key(17) + " to shimmy along the rail."; break;
    case Kind::ReleaseRail: text = "Press " + key(18) + " + " + key(8) + " to release the rail."; break;
    case Kind::Climb: text = "Face the ledge and press " + key(8) + ". On the ledge, press " + key(19) + " + " + key(8) + " to climb up."; break;
    case Kind::Activate: text = "Approach the switch and press " + key(9) + " to activate it."; break;
    case Kind::Quick: text = "Press " + key(15) + " for a quick attack. Try it on Officer Reed."; break;
    case Kind::Strong: text = "Press " + key(22) + " for a strong attack. Try it on Officer Reed."; break;
    case Kind::Block: text = "Hold " + key(14) + " to block attacks."; break;
    case Kind::ComboQuick: text = "Try Strong, Strong, Quick: " + key(22) + ", " + key(22) + ", " + key(15) + "."; break;
    case Kind::ComboGrab: text = "Try Strong, Strong, Grab: " + key(22) + ", " + key(22) + ", " + key(9) + "."; break;
    case Kind::Weapon: text = weapon() + (shoulder ? " Hold " + key(14) + " to aim and zoom." : " Ready your weapon to target an enemy."); break;
    case Kind::Jetpack: text = "Press " + key(8) + " twice quickly to activate the jetpack."; break;
    case Kind::Fly: text = "Fly forward/back with " + key(19) + "/" + key(18) + ". Turn with " + key(16) + "/" + key(17) + "."; break;
    case Kind::FlyVertical: text = "Move the mouse up/down to change altitude, left/right to strafe."; break;
    case Kind::FireTraining: text = weapon() + " Defeat all the recruits to complete training."; break;
    case Kind::Target: text = "Destroy both Guardbots. " + key(shoulder ? 21 : 7) + (shoulder ? ": lock onto the nearest enemy; press again to release." : ": change target while your weapon is ready."); break;
    case Kind::SwitchWeapon: text = "Destroy both Guardbots. " + key(23) + ": next weapon. " + key(24) + ": previous weapon."; break;
    case Kind::Continue: text = "Press " + key(4) + " to continue"; break;
    default: return false;
    }
    return true;
}
namespace {
void MenuText(const char* text) {
    const auto position = ImGui::GetCursorScreenPos();
    const float offset = std::max(1.f, ImGui::GetFontSize() / 14.f);
    ImGui::GetWindowDrawList()->AddText(ImVec2(position.x + offset, position.y + offset), IM_COL32(0, 0, 0, 255), text);
    ImGui::TextUnformatted(text);
}
void ControlsPage() {
        bool shoulder = shoulder_camera.load();
        if (ImGui::Checkbox("Over-the-shoulder controls", &shoulder)) { shoulder_camera.store(shoulder); Clear(); }
        ImGui::TextWrapped("Select a binding, then press a key, mouse button or wheel direction.");
        ImGui::SliderFloat("Mouse sensitivity", &sensitivity, 0.1f, 10.0f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
        ImGui::Checkbox("Invert mouse Y", &invert);
        if (ImGui::Checkbox("Invert jetpack mouse Y", &invert_jetpack_mouse)) Clear();
        ImGui::TextDisabled("Off: mouse up flies up. Controller flight inversion is in Game settings.");
        ImGui::TextDisabled("Bindings apply to keyboard and mouse.");
#ifdef _WIN32
        if (!raw_mouse) ImGui::TextWrapped("Mouse input unavailable: Windows Raw Input registration failed.");
#endif
        if (rebind >= 0) ImGui::TextWrapped("Press a key, mouse button or wheel direction. Escape cancels; Delete clears. F1, F3 and F10 are reserved.");
        if (ImGui::BeginTable("bindings", 3)) {
            ImGui::TableSetupColumn("Action"); ImGui::TableSetupColumn("Primary"); ImGui::TableSetupColumn("Alternate"); ImGui::TableHeadersRow();
            for (int i = 0; i < kActionCount; ++i) {
                ImGui::PushID(i); ImGui::TableNextRow(); ImGui::TableNextColumn();
                MenuText(shoulder && i == 7 ? "Switch shoulder" :
                         shoulder && i == 14 ? "Block / aim" : names[i]);
                for (int slot = 0; slot < 2; ++slot) {
                    ImGui::TableNextColumn(); ImGui::PushID(slot);
                    const auto label = rebind == i * 2 + slot ? std::string("Press input...") : KeyName(slot ? bindings[i].alternate : bindings[i].primary);
                    if (ImGui::Button(label.c_str(), ImVec2(-1, 0))) rebind = i * 2 + slot;
                    ImGui::PopID();
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ImGui::Button("Reset controls")) { bindings = kDefaults; sensitivity = 1; invert = false; invert_jetpack_mouse = false; Clear(); }
}
void GraphicsPage() {
        auto& section = graphics_section;
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine();
            if (ImGui::Selectable(i == 0 ? "DISPLAY" : i == 1 ? "QUALITY" : "HUD", section == i, 0,
                                  ImVec2(ImGui::GetContentRegionAvail().x / (3-i) - 12, 0))) section = i;
        }
        ImGui::Separator();
        if (!ImGui::BeginTable("Graphics values", 2, ImGuiTableFlags_SizingStretchSame)) return;
        auto row = [](const char* label) {
            ImGui::TableNextRow(); ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding(); MenuText(label);
            ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1);
        };
        auto slider = [&](const char* label, const char* id, uint32_t& value, int low, int high) {
            row(label); int current = int(value);
            if (ImGui::SliderInt(id, &current, low, high, "%d%%", ImGuiSliderFlags_AlwaysClamp)) value = uint32_t(current);
        };
        if (section == 0) {
        int mode = int(draft.display_mode);
        row("WINDOW MODE");
        if (ImGui::Combo("##Window mode", &mode, "Fullscreen\0Borderless\0Windowed\0")) draft.display_mode = app::DisplayMode(mode);
        constexpr uint32_t widths[] = {0, 640, 1280, 1920, 2560, 3840, 1920, 2560, 3440, 5120};
        constexpr uint32_t heights[] = {0, 480, 720, 1080, 1440, 2160, 1200, 1080, 1440, 1440};
        int resolution = 0;
        for (int i = 0; i < 10; ++i) if (draft.width == widths[i] && draft.height == heights[i]) resolution = i;
        row("RESOLUTION");
        if (ImGui::Combo("##Resolution", &resolution, "Desktop\0Original 640 x 480\0HD 1280 x 720\0Full HD 1920 x 1080\0QHD 2560 x 1440\0UHD 3840 x 2160\0" "1920 x 1200\0" "2560 x 1080\0" "3440 x 1440\0" "5120 x 1440\0")) {
            draft.width = widths[resolution]; draft.height = heights[resolution];
        }
#ifdef _WIN32
        int aspect = int(draft.aspect_ratio), menus = int(draft.menu_aspect);
#else
        const std::string shapes[]={"auto","4:3","16:9","16:10","21:9","32:9"};
        int aspect=int(std::find(std::begin(shapes),std::end(shapes),draft.aspect_ratio)-shapes);
        int menus=int(draft.menu_aspect);
#endif
        row("ASPECT RATIO");
#ifdef _WIN32
        if (ImGui::Combo("##Aspect", &aspect, "Auto\0" "4:3\0" "16:9\0" "16:10\0" "21:9\0" "32:9\0")) draft.aspect_ratio = uint32_t(aspect);
#else
        if (ImGui::Combo("##Aspect", &aspect, "Auto\0" "4:3\0" "16:9\0" "16:10\0" "21:9\0" "32:9\0")) draft.aspect_ratio = shapes[aspect];
#endif
        slider("BRIGHTNESS", "##Brightness", draft.brightness, 50, 150);
        row("MENU FORMAT");
        if (ImGui::Combo("##Menu aspect", &menus, "Original 4:3\0Widescreen 16:9\0Match game\0")) draft.menu_aspect = uint32_t(menus);
        row("MOVIES: KEEP ORIGINAL SHAPE"); ImGui::Checkbox("##Movies", &draft.movie_aspect_fit);
        int frame_rate = 0;
        for (int i = 0; i < int(std::size(kFrameRates)); ++i) if (draft.fps_cap == kFrameRates[i]) frame_rate = i;
        row("FRAME RATE TARGET");
        if (ImGui::Combo("##Frame rate", &frame_rate, "60 FPS\0" "90 FPS\0" "120 FPS\0" "144 FPS\0" "165 FPS\0" "240 FPS\0Unlimited\0")) draft.fps_cap = kFrameRates[frame_rate];
        row("V-SYNC"); ImGui::Checkbox("##V-sync", &draft.vsync);
        } else if (section == 1) {
        slider("RENDER SCALE", "##Render scale (%)", draft.render_percent, 25, 200);
        int aa = draft.msaa_samples == 4 ? 2 : draft.msaa_samples == 2 ? 1 : 0;
        row("ANTI-ALIASING (MSAA)");
        if (ImGui::Combo("##Anti-aliasing (MSAA)", &aa, "Off\0" "2x\0" "4x\0")) draft.msaa_samples = 1u << aa;
        const auto filtering = draft.aniso ? std::to_string(draft.aniso) + "x" : std::string("Game default");
        row("ANISOTROPIC FILTERING");
        if (ImGui::BeginCombo("##Anisotropic filtering", filtering.c_str())) {
            for (const uint32_t value : {0u, 2u, 4u, 8u, 16u}) {
                const auto label = value ? std::to_string(value) + "x" : std::string("Game default");
                if (ImGui::Selectable(label.c_str(), draft.aniso == value)) draft.aniso = value;
            }
            ImGui::EndCombo();
        }
        row("AMBIENT OCCLUSION");
        ImGui::Checkbox("##Ambient occlusion", &draft.ambient_occlusion);
        row("LENS FLARE"); ImGui::Checkbox("##Lens flare", &draft.lens_flare);
        row("GAMEPLAY FOV");
        ImGui::SliderInt("##Gameplay FOV (%)", &draft_fov_percent, 80, 125, "%d%%", ImGuiSliderFlags_AlwaysClamp);
#ifdef _WIN32
        row("HD MENUS"); ImGui::Checkbox("##HD menus", &draft.hd_menus);
        row("HD ARTWORK PACK"); ImGui::Checkbox("##HD artwork", &draft.hd_artwork);
#endif
        ImGui::BeginDisabled(!hd_textures_installed);
#ifndef _WIN32
        row("HD MENUS");
        bool menus_enabled = hd_textures_installed && draft.hd_menus;
        if (ImGui::Checkbox("##HD menus", &menus_enabled)) draft.hd_menus = menus_enabled;
#endif
        row("HD TEXTURE PACK");
        bool hd_enabled = hd_textures_installed && draft.custom_textures;
        if (ImGui::Checkbox("##HD textures", &hd_enabled)) draft.custom_textures = hd_enabled;
        ImGui::EndDisabled();
        row("PERSISTENT RAGDOLLS / PHYSICS");
        bool physics = persistent_physics.load();
        if (ImGui::Checkbox("##Persistent ragdolls and physics", &physics)) persistent_physics.store(physics);
        } else {
        row("SHOW HUD"); ImGui::Checkbox("##Show HUD", &draft.show_hud);
        slider("HUD SCALE", "##HUD scale", draft.hud_scale, 50, 125);
        slider("HUD SAFE AREA", "##HUD safe area", draft.hud_safe_area, 80, 100);
        slider("RETICLE SIZE", "##Reticle size", draft.reticle_size, 25, 200);
        slider("RETICLE OPACITY", "##Reticle opacity", draft.reticle_opacity, 10, 100);
        row("RETICLE COLOR");
        float color[] = {float((draft.reticle_color>>16)&255)/255, float((draft.reticle_color>>8)&255)/255, float(draft.reticle_color&255)/255};
        if (ImGui::ColorButton("##Reticle color", {color[0],color[1],color[2],1}, 0, {ImGui::GetContentRegionAvail().x,ImGui::GetFrameHeight()}))
            ImGui::OpenPopup("Reticle color picker");
        if (ImGui::BeginPopup("Reticle color picker")) {
            if (ImGui::ColorPicker3("##Color", color, ImGuiColorEditFlags_NoInputs))
                draft.reticle_color = (uint32_t(color[0]*255+.5f)<<16) | (uint32_t(color[1]*255+.5f)<<8) | uint32_t(color[2]*255+.5f);
            if (ImGui::IsMouseClicked(1) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false)) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        row("FPS COUNTER"); ImGui::Checkbox("##FPS counter", &draft.show_fps);
        row("FRAME-TIME GRAPH"); ImGui::Checkbox("##Frame time", &draft.show_frame_time);
        }
        ImGui::EndTable();
        ImGui::Spacing();
        if (section == 0) {
            ImGui::TextWrapped("Save settings to apply now. V-sync can cap FPS at display refresh. Keep dark steps barely visible.");
            auto* draw = ImGui::GetWindowDrawList(); const auto p = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x / 12;
            for (int i = 0; i < 12; ++i) {
                const int c = std::min(255, int(i*i*255.f/121 * draft.brightness/100.f));
                draw->AddRectFilled({p.x+i*w,p.y},{p.x+(i+1)*w,p.y+14},IM_COL32(c,c,c,255));
            }
            ImGui::Dummy({0,18});
        } else if (section == 1) {
        ImGui::TextWrapped("FOV 100%% is the original view. Render scale above 100%% supersamples.");
#ifdef _WIN32
        const uint32_t active_samples = gpu::MsaaSamples();
        const auto active_aa = active_samples > 1 ? std::to_string(active_samples) + "x" : "Off";
        ImGui::TextWrapped("Persistent physics: immediate, until level end. Active MSAA: %s", active_aa.c_str());
        ImGui::TextWrapped("Save settings to apply now. HD textures require the separate pack; install it through the launcher while the game is closed.");
#else
        ImGui::TextWrapped("Restart the game after changing MSAA.");
        ImGui::TextWrapped("For HD menus and textures, use install-hd with the separate HD pack while the game is closed.");
#endif
        } else ImGui::TextWrapped("Reticle options affect shoulder-mode free aim. Frame time includes presentation; 60 FPS targets 16.7 ms.");
}
void AudioPage() {
    ImGui::TextUnformatted("SPEAKER OUTPUT");
#ifdef _WIN32
    int output = int(draft.sound_output);
    if (ImGui::Combo("##Speaker output", &output, "Stereo\0" "5.1 surround\0" "7.1 surround\0")) draft.sound_output = uint32_t(output);
    const auto channels = audio::output_channels.load();
    ImGui::Text("Active output: %s", channels == 8 ? "7.1" : channels == 6 ? "5.1" : "Stereo");
    if(audio::output_change_failed.load())ImGui::TextWrapped("Could not switch output. The previous output is still active.");
#else
    ImGui::TextUnformatted("Stereo");
#endif
    ImGui::Spacing();
    const char* labels[] = {"SFX volume", "Music volume", "Voice volume"};
    for (int i=0;i<3;++i) ImGui::SliderInt(labels[i], &audio_draft.volume[i], 0, 10, "%d / 10", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Checkbox("Subtitles", &audio_draft.subtitles);
    ImGui::Spacing();
    ImGui::TextWrapped("Save to apply audio settings now. Unsupported speaker layouts fall back to the available output.");
}
void NativeOption(uint32_t kind, uint32_t index, uint32_t value) {
    native_command={kind,index,value};
    status="Applying...";
}
void GamePage() {
    ImGui::BeginDisabled(!native_menu.profile || native_command.kind);
    const char* labels[]={"Enemy health bars","Controller vibration","Invert controller jetpack Y","Invert controller camera","Toggle weapon ready"};
    for (uint32_t i=0;i<5;++i) {
        bool value=native_menu.options[i]!=0;
        if(ImGui::Checkbox(labels[i],&value)) NativeOption(1,i,value);
    }
    int angle=native_menu.angle;
    if(ImGui::Combo("Camera angle",&angle,"1\0" "2\0" "3\0" "4\0")) NativeOption(2,0,angle);
    ImGui::EndDisabled();
    ImGui::TextWrapped("Changes apply immediately to this profile. Mouse aiming and shoulder controls are configured in Controls.");
}
void CheatsPage() {
    bool unlocked=unlock_all_characters.load();
    if(ImGui::Checkbox("Unlock all characters",&unlocked))unlock_all_characters.store(unlocked);
    const char* labels[]={"Restore health","Invincibility","Slow-motion button","","Bouncy enemies","Infinite ammo","All weapons",
        "Unlock Ken Nara","Unlock Ben Moseley","Unlock Nicki Jameson","Unlock Clown John","Unlock Super John","Unlock GI John","Unlock Convict John","Unlock Robot John","Unlock Zombie John","Unlock Lizard John",
        "Super damage","Dramatic finish","Wreck the joint","Restore armor","Skip level","Ragdoll mode","Unlock all levels","Play ending","Unlock all movies","Unlock all combos","Free aim","Unlock concept art","Baseball bat","Unlock pain arenas"};
    constexpr unsigned types[]={0,2,2,0,2,2,0,3,3,3,3,3,3,3,3,3,3,2,2,2,0,0,2,3,0,3,3,2,3,0,3};
    for(unsigned i=0;i<31;++i) {
        if(i==3 || (i>=7 && i<=16))continue;
        ImGui::PushID(int(i));
        ImGui::BeginDisabled(!native_menu.profile || native_command.kind || (types[i]==0 && !native_menu.gameplay));
        if(types[i]==2) {
            bool on=(native_menu.cheats&(1u<<i))!=0;
            if(ImGui::Checkbox(labels[i],&on))NativeOption(4,i,on);
        } else if(ImGui::Button(labels[i])) {
            if(i==21||i==24)ImGui::OpenPopup("Confirm transition");
            else NativeOption(4,i,1);
        }
        if(ImGui::BeginPopup("Confirm transition")) {
            ImGui::TextUnformatted("Leave this mission now?");
            if(ImGui::Button("Confirm")){NativeOption(4,i,1);ImGui::CloseCurrentPopup();}
            ImGui::SameLine();if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
}
bool ActivationHeld() {
    for (const auto key : {ImGuiKey_Enter, ImGuiKey_Space, ImGuiKey_Escape, ImGuiKey_F10,
                          ImGuiKey_GamepadFaceDown, ImGuiKey_GamepadFaceRight, ImGuiKey_GamepadStart})
        if (ImGui::IsKeyDown(key)) return true;
    for (int i = 0; i < 5; ++i) if (ImGui::IsMouseDown(i)) return true;
    return false;
}
} // namespace

std::function<void()> CaptureUi() {
    std::lock_guard lock(mutex);
    return [frame=TakeNativeUi()] { presented_ui=frame; };
}
void Ui(double fps) {
    std::lock_guard lock(mutex);
    const auto native = presented_ui ? std::move(*presented_ui) : TakeNativeUi();
    presented_ui.reset();
    auto& io = ImGui::GetIO();
    if (WheelVisible()) {
        const ImVec2 center(io.DisplaySize.x*.5f,io.DisplaySize.y*.5f);
        const float radius=std::min(io.DisplaySize.x,io.DisplaySize.y)*.30f;
        const float tau=6.28318530718f, step=tau/wheel_inventory.count;
        if (std::hypot(wheel_x,wheel_y)>24.f) {
            float angle=std::atan2(wheel_y,wheel_x)+tau*.25f+step*.5f;
            angle=std::fmod(angle+tau,tau);wheel_selection=std::min(unsigned(angle/step),wheel_inventory.count-1);
        }
        auto* draw=ImGui::GetForegroundDrawList();
        draw->AddRectFilled({0,0},io.DisplaySize,IM_COL32(1,8,16,110));
        const auto old_flags=draw->Flags;draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
        auto label=[](uint32_t tag) { switch(tag) {
            case 0:return "HAND TO HAND";case 0x5347554e:return "SHOTGUN";case 0x50435246:return "PRECRIME RIFLE";
            case 0x4d414348:return "MACHINE GUN";case 0x534d464c:return "SMALL FIREARM";
            case 0x474c4348:case 0x534b474c:return "GRENADE LAUNCHER";case 0x42424154:return "BATON";default:return "WEAPON";
        }};
        auto* font=menu_font?menu_font:ImGui::GetFont();const float font_size=std::clamp(radius*.07f,12.f,23.f);
        for(unsigned i=0;i<wheel_inventory.count;++i) {
            const float start=i*step-tau*.25f-step*.5f;
            const ImU32 color=i==wheel_selection?IM_COL32(115,126,40,230):IM_COL32(9,34,54,225);
            const int segments=std::max(4,int(64.f/wheel_inventory.count));
            for(int j=0;j<segments;++j) {
                const float a=start+step*j/segments,b=start+step*(j+1)/segments;
                draw->AddTriangleFilled(center,{center.x+std::cos(a)*radius,center.y+std::sin(a)*radius},{center.x+std::cos(b)*radius,center.y+std::sin(b)*radius},color);
            }
            const float angle=i*step-tau*.25f;const char* name=label(wheel_inventory.items[i].tag);
            const ImVec2 icon_center{center.x+std::cos(angle)*radius*.69f,center.y+std::sin(angle)*radius*.69f};
            const float icon_size=std::min(radius*.37f,radius*step*.48f);
            const ImVec2 min{icon_center.x-icon_size*.5f,icon_center.y-icon_size*.5f};
            const uint32_t tag=wheel_inventory.items[i].tag;
            int art=tag==0x5347554e?0:tag==0x50435246?1:tag==0x4d414348?2:tag==0x534d464c?3:(tag==0x474c4348||tag==0x534b474c)?4:tag==0x42424154?5:-1;
            if(art>=0)menu_skin::Art(draw,menu_font,ImWchar(menu_skin::kWeapon+art),min,{min.x+icon_size,min.y+icon_size});
            else if(!tag)for(const auto& shape:fist_icon::fist) {
                ImVec2 points[4];for(int j=0;j<4;++j)points[j]={min.x+shape.xy[2*j]*icon_size/128,min.y+shape.xy[2*j+1]*icon_size/128};
                const auto c=shape.color;draw->AddConvexPolyFilled(points,4,IM_COL32((c>>16)&255,(c>>8)&255,c&255,255));
            }
            const auto size=font->CalcTextSizeA(font_size,FLT_MAX,0,name);
            draw->AddText(font,font_size,{icon_center.x-size.x*.5f,icon_center.y+icon_size*.5f},IM_COL32(230,242,255,255),name);
        }
        draw->Flags=old_flags;draw->AddCircleFilled(center,radius*.36f,IM_COL32(4,15,26,255),64);
        draw->AddCircle(center,radius,IM_COL32(115,184,219,240),64,2);
        const char* selected=label(wheel_inventory.items[wheel_selection].tag);
        const auto size=font->CalcTextSizeA(font_size,FLT_MAX,0,selected);
        draw->AddText(font,font_size,{center.x-size.x*.5f,center.y-size.y*.5f},IM_COL32(255,255,100,255),selected);
        const auto& item=wheel_inventory.items[wheel_selection];
        if(item.handle && item.tag!=0x42424154) {
            char ammo[48];std::snprintf(ammo,sizeof(ammo),"AMMO %d",item.ammo);
            const auto size=font->CalcTextSizeA(font_size,FLT_MAX,0,ammo);
            draw->AddText(font,font_size,{center.x-size.x*.5f,center.y+font_size},IM_COL32(215,235,250,255),ammo);
        }
        const char* help="RELEASE TO EQUIP   |   RIGHT CLICK TO CANCEL";
        const auto hs=font->CalcTextSizeA(font_size,FLT_MAX,0,help);
        draw->AddText(font,font_size,{center.x-hs.x*.5f,center.y+radius+16},IM_COL32(215,235,250,255),help);
    }
    const auto& visual = app::Get();
    const float aspect = app::RenderAspect();
    auto menu_fit = graphics_view::Menu(visual,aspect);
    const auto output_fit = graphics_view::FitAspect(aspect,io.DisplaySize.x/std::max(1.f,io.DisplaySize.y));
    menu_fit.x *= output_fit.x; menu_fit.y *= output_fit.y;
    auto transform_menu = [&](int first) {
        auto* draw=ImGui::GetForegroundDrawList();
        for (int i=first;i<draw->VtxBuffer.Size;++i) {
            auto& p=draw->VtxBuffer[i].pos;
            p.x=io.DisplaySize.x*.5f+(p.x-io.DisplaySize.x*.5f)*menu_fit.x;
            p.y=io.DisplaySize.y*.5f+(p.y-io.DisplaySize.y*.5f)*menu_fit.y;
        }
    };
    static std::array<float, 180> times{};
    static int next_time = 0, time_count = 0;
    static auto frame_time = Clock::now();
    const auto now = Clock::now();
    times[next_time] = float(std::chrono::duration<double, std::milli>(now-frame_time).count());
    frame_time = now; next_time = (next_time+1)%int(times.size()); time_count = std::min(time_count+1,int(times.size()));
    if (visual.show_fps || visual.show_frame_time) {
        if (menu_font) ImGui::PushFont(menu_font);
        ImGui::SetNextWindowPos({12,12}, ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(.65f);
        ImGui::Begin("Performance", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::SetWindowFontScale(1.f);
        if (visual.show_fps) ImGui::Text("%.1f FPS", fps);
        if (visual.show_frame_time && time_count > 1) {
            const float last = times[(next_time+int(times.size())-1)%int(times.size())];
            char label[64]; std::snprintf(label,sizeof(label),"%.1f ms  |  target 16.7 ms",last);
            ImGui::PlotLines("##Frame time",times.data(),time_count,time_count==int(times.size())?next_time:0,label,0,50,{260,65});
        }
        ImGui::End();
        if (menu_font) ImGui::PopFont();
    }
    if (app::Get().show_hud && reticle_active && shoulder_camera.load() && focused && !overlay && menu == MenuSurface::None &&
        reticle_epoch == look_epoch && look_serial >= reticle_serial && look_serial-reticle_serial <= 2 &&
        GetForegroundWindow() == window && Clock::now()-last_frame <= std::chrono::milliseconds(250)) {
        const ImVec2 center(io.DisplaySize.x*.5f, io.DisplaySize.y*.5f);
        const float size = std::max(.75f, io.DisplaySize.y/720.f) * app::Get().reticle_size / 100.f;
        auto* draw = ImGui::GetForegroundDrawList();
        const auto rgb = app::Get().reticle_color;
        const auto shadow = IM_COL32(0, 12, 20, 230 * app::Get().reticle_opacity / 100);
        const auto foreground = IM_COL32((rgb>>16)&255, (rgb>>8)&255, rgb&255, 245 * app::Get().reticle_opacity / 100);
        for (const auto color : {shadow, foreground}) {
            const float width = color == shadow ? 3.f*size : size;
            draw->AddLine(ImVec2(center.x-10*size,center.y),ImVec2(center.x-4*size,center.y),color,width);
            draw->AddLine(ImVec2(center.x+4*size,center.y),ImVec2(center.x+10*size,center.y),color,width);
            draw->AddLine(ImVec2(center.x,center.y-10*size),ImVec2(center.x,center.y-4*size),color,width);
            draw->AddLine(ImVec2(center.x,center.y+4*size),ImVec2(center.x,center.y+10*size),color,width);
            draw->AddCircleFilled(center, color == shadow ? 2.f*size : size, color);
        }
    }
    if (PointerCaptured() || MenuCursorOwned()) io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    else io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    if (overlay && focused) io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    else io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad);
    const float canvas_width = io.DisplaySize.x*menu_fit.x, canvas_height = io.DisplaySize.y*menu_fit.y;
    const float scale = std::max(0.5f, std::min(canvas_width / 1280.f, canvas_height / 720.f));
    if(menu_font && focused && !overlay && ((native.surface==MenuSurface::Main && native.rendered) || native.surface==MenuSurface::Title)){
        const float width=std::min(io.DisplaySize.x*.25f,io.DisplaySize.y*.04f*menu_skin::edition::width/menu_skin::edition::height);
        const float height=width*menu_skin::edition::height/menu_skin::edition::width;
        const float x=(io.DisplaySize.x-width)*.5f, y=io.DisplaySize.y*.202f;
        auto* draw=ImGui::GetForegroundDrawList();
        const int first=draw->VtxBuffer.Size;
        menu_skin::Art(draw,menu_font,menu_skin::kEdition,{x,y},{x+width,y+height});
        if(draw->VtxBuffer.Size==first+4) {
            draw->VtxBuffer[first].col=draw->VtxBuffer[first+1].col=IM_COL32(170,205,255,255);
            draw->VtxBuffer[first+2].col=draw->VtxBuffer[first+3].col=IM_COL32(60,90,210,255);
        }
        transform_menu(first);
    }
    if (menu_font && focused && !overlay) {
        auto* draw = ImGui::GetForegroundDrawList();
        const int first=draw->VtxBuffer.Size;
        for (const auto& hint : native.inputs) {
            if(native.controller) {
                if(native.family!=input::Family::Xbox && hint.button<4)
                    menu_skin::ControllerSymbol(draw,menu_font,native.family,hint.button,{hint.x*io.DisplaySize.x,hint.y*io.DisplaySize.y},{(hint.x+hint.w)*io.DisplaySize.x,(hint.y+hint.h)*io.DisplaySize.y},hint.alpha);
                continue;
            }
            const auto binding = bindings[hint.action];
            const auto label = PromptKeyName(binding.primary ? binding.primary : binding.alternate);
            const float width = hint.w * io.DisplaySize.x, height = hint.h * io.DisplaySize.y;
            menu_skin::InputSymbol(draw,menu_font,label.c_str(),{hint.x*io.DisplaySize.x,hint.y*io.DisplaySize.y},
                {(hint.x+hint.w)*io.DisplaySize.x,(hint.y+hint.h)*io.DisplaySize.y},hint.alpha);
        }
        transform_menu(first);
    }
    if (PointerVisible() && io.MousePos.x >= 0 && io.MousePos.y >= 0 &&
        io.MousePos.x < io.DisplaySize.x && io.MousePos.y < io.DisplaySize.y)
        menu_skin::DrawCursor(ImGui::GetForegroundDrawList(), io.MousePos, scale, ImGui::IsMouseDown(0));
    {
        if (menu_font && focused && !overlay && native.rendered) {
            auto* draw = ImGui::GetForegroundDrawList();
            const int first = draw->VtxBuffer.Size;
            for (const auto& hint : native.prompts) {
                if (!hint.code) continue;
                const int action = hint.code == 3 ? 8 : hint.code == 2 ? 9 : 10;
                const auto binding = bindings[action];
                const auto label = native.mouse && hint.code != 1 ? std::string(hint.code == 3 ? "LMB" : "RMB") : PromptKeyName(binding.primary ? binding.primary : binding.alternate);
                const float width = hint.w * io.DisplaySize.x, height = hint.h * io.DisplaySize.y;
                if(native.controller)menu_skin::ControllerSymbol(draw,menu_font,native.family,3-hint.code,{hint.x*io.DisplaySize.x,hint.y*io.DisplaySize.y},{(hint.x+hint.w)*io.DisplaySize.x,(hint.y+hint.h)*io.DisplaySize.y});
                else menu_skin::InputSymbol(draw,menu_font,label.c_str(),{hint.x*io.DisplaySize.x,hint.y*io.DisplaySize.y},
                    {(hint.x+hint.w)*io.DisplaySize.x,(hint.y+hint.h)*io.DisplaySize.y});
            }
            transform_menu(first);
        }
        // The native UI can render the same menu again without rebuilding its footer.
        // Each queued presentation owns its render marker; never consume the next frame's state here.
    }
    if (!overlay) return;

    const auto saved_style = ImGui::GetStyle();
    auto& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(24 * scale, 18 * scale);
    style.FramePadding = ImVec2(10 * scale, 3 * scale);
    style.ItemSpacing = ImVec2(14 * scale, 8 * scale);
    style.CellPadding = ImVec2(8 * scale, 3 * scale);
    style.WindowRounding = style.FrameRounding = style.ChildRounding = style.PopupRounding = 0;
    style.WindowBorderSize = style.FrameBorderSize = 0;
    style.GrabRounding = style.ScrollbarRounding = 0;
    const ImVec4 white(1, 1, 1, 1), yellow(1, 1, 0.15f, 1);
    style.Colors[ImGuiCol_Text] = white;
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.75f, 0.75f, 0.75f, 1);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    style.Colors[ImGuiCol_PopupBg] = ImVec4(0.02f, 0.05f, 0.10f, 1);
    style.Colors[ImGuiCol_Border] = ImVec4(0.15f, 0.38f, 0.51f, 0.85f);
    style.Colors[ImGuiCol_Separator] = ImVec4(0.18f, 0.43f, 0.56f, 0.8f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0, 0, 0, 0.35f);
    style.Colors[ImGuiCol_Button] = ImVec4(0, 0, 0, 0);
    style.Colors[ImGuiCol_FrameBgHovered] = style.Colors[ImGuiCol_ButtonHovered] = ImVec4(1, 1, 0.15f, 0.12f);
    style.Colors[ImGuiCol_FrameBgActive] = style.Colors[ImGuiCol_ButtonActive] = ImVec4(1, 1, 0.15f, 0.2f);
    style.Colors[ImGuiCol_Header] = style.Colors[ImGuiCol_HeaderHovered] = style.Colors[ImGuiCol_HeaderActive] = style.Colors[ImGuiCol_ButtonHovered];
    style.Colors[ImGuiCol_CheckMark] = style.Colors[ImGuiCol_SliderGrab] = style.Colors[ImGuiCol_SliderGrabActive] = yellow;
    style.Colors[ImGuiCol_NavHighlight] = yellow;
    auto* settings_font = menu_font ? menu_font : ImGui::GetFont();
    const float saved_font_scale = settings_font->Scale;
    // Scale the shared font base so nested combo windows retain the page's text size.
    settings_font->Scale = 27.f * scale / settings_font->FontSize;
    ImGui::PushFont(settings_font);
    const auto flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;

    {
        const bool first_frame = ui_block_frames == 2;
        if (ui_block_frames) --ui_block_frames;
        else if (!ui_armed && !ActivationHeld()) ui_armed = true;
        const bool disabled = !focused || !ui_armed || rebind >= 0;
        if (focused && ui_armed && !ui_has_popup && !ui_item_active && rebind < 0 && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) CloseSettings();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x / 2, (io.DisplaySize.y-canvas_height)*.5f + 54 * scale), ImGuiCond_Always, ImVec2(0.5f, 0));
        ImGui::SetNextWindowSize(ImVec2(std::min(1080 * scale, canvas_width - 24 * scale), canvas_height - 96 * scale));
        if (first_frame) ImGui::SetNextWindowFocus();
        ImGui::Begin("Options settings", nullptr, flags | ImGuiWindowFlags_NoBackground);
        ImGui::SetWindowFontScale(2.5f);
        const char* title = page == SettingsPage::Controls ? "CONTROLS" : page == SettingsPage::Graphics ? "GRAPHICS" : page == SettingsPage::Audio ? "AUDIO SETTINGS" : page == SettingsPage::Game ? "GAME SETTINGS" : "CHEATS";
        ImGui::SetCursorPosX((ImGui::GetWindowSize().x - ImGui::CalcTextSize(title).x) * 0.5f);
        const auto title_position = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddText(ImVec2(title_position.x + 3 * scale, title_position.y + 3 * scale), IM_COL32(0, 0, 0, 255), title);
        ImGui::TextUnformatted(title);
        ImGui::SetWindowFontScale(1.f);
        ImGui::Spacing();
        ImGui::BeginDisabled(disabled);
        if (ImGui::BeginChild(title, ImVec2(0, (page == SettingsPage::Graphics ? -112.f : -120.f) * scale))) {
            ImGui::SetWindowFontScale(page == SettingsPage::Graphics ? 23.f / 27.f : 1.f);
            ImGui::PushItemWidth(330 * scale);
            if (page == SettingsPage::Controls) ControlsPage();
            else if (page == SettingsPage::Graphics) GraphicsPage();
            else if (page == SettingsPage::Audio) AudioPage();
            else if (page == SettingsPage::Game) GamePage();
            else CheatsPage();
            ImGui::PopItemWidth();
        }
        ImGui::EndChild();
        if (page == SettingsPage::Game) {
            if(ImGui::Button("DONE",ImVec2(300*scale,42*scale))) CloseSettings();
        } else if (ImGui::Button("SAVE SETTINGS", ImVec2(300 * scale, 42 * scale))) Persist();
        ImGui::SameLine();
        const bool options = menu == MenuSurface::MainOptions || menu == MenuSurface::PauseOptions;
        if (ImGui::Button(options ? "BACK TO OPTIONS" : "BACK", ImVec2(300 * scale, 42 * scale))) CloseSettings();
        if (page == SettingsPage::Graphics) {
            ImGui::SameLine();
            if (ImGui::Button("RESET DEFAULTS", ImVec2(300 * scale, 42 * scale))) {
                const auto sound = draft.sound_output; const auto join = draft.join_ip; const bool dumping = draft.dump_textures; const auto format = draft.texture_dump_format;
                draft = app::Settings{}; draft.sound_output = sound; draft.join_ip = join; draft.dump_textures = dumping; draft.texture_dump_format = format;
                draft_fov_percent = 100;
                status = "Graphics defaults restored in this page. Save settings to keep them.";
            }
        }
        ImGui::EndDisabled();
        if (!status.empty()) ImGui::TextWrapped("%s", status.c_str());
        else if (menu == MenuSurface::None) ImGui::TextWrapped("Pause the game before changing settings. F10 closes this page.");
        else if (controller_prompts.load()) {
            const auto origin=ImGui::GetCursorScreenPos();auto* draw=ImGui::GetWindowDrawList();
            const float height=30*scale;
            for(unsigned i=0;i<2;++i) {
                const float x=origin.x+i*200*scale;
                menu_skin::ControllerSymbol(draw,settings_font,controller_family,i,{x,origin.y},{x+height,origin.y+height});
                draw->AddText(settings_font,21*scale,{x+height+8*scale,origin.y+4*scale},IM_COL32(210,225,238,255),i?"Back":"Select");
            }
            ImGui::Dummy({0,height});ImGui::TextDisabled("D-pad / left stick: Navigate");
        }
        else {
            const auto origin=ImGui::GetCursorScreenPos();auto* draw=ImGui::GetWindowDrawList();
            const float height=27*scale;
            const char* keys[]={"LMB","RMB","Esc"};const char* actions[]={"Select","Back","Pause / resume"};
            for(int i=0;i<3;++i) {
                const float x=origin.x+i*235*scale;
                menu_skin::InputSymbol(draw,settings_font,keys[i],{x,origin.y},{x+55*scale,origin.y+height});
                draw->AddText(settings_font,21*scale,{x+60*scale,origin.y+3*scale},IM_COL32(210,225,238,255),actions[i]);
            }
            ImGui::Dummy({0,height});
        }
        ui_has_popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        ui_item_active = ImGui::IsAnyItemActive();
        ImGui::End();
    }
    settings_font->Scale = saved_font_scale;
    ImGui::PopFont();
    style = saved_style;
}
} // namespace pc
