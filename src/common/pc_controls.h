#pragma once
#include <functional>
#include "core/input.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace pc {
std::function<void()> CaptureUi();
bool PrepareUi();

enum class MenuSurface { None, Main, Pause, MainOptions, PauseOptions, MainSubmenu, PauseSubmenu, Results, Title };
enum class SettingsPage { Controls, Graphics, Cheats, Audio, Game };
void SetMenu(MenuSurface menu, uint32_t owner = 0, uint32_t descriptor = 0, uint32_t modal = 0);
void OpenSettings(SettingsPage page);
void OpenSettings(SettingsPage page, MenuSurface surface, uint32_t owner = 0, uint32_t descriptor = 0);
bool QuitToDesktop(uint32_t owner, uint32_t descriptor);
bool ConsumePauseEscape(uint32_t owner);
void SetEscapeGameplay(bool enabled);
bool StartupKeyFrame(bool active);
struct MenuPointer {
    float x = 0, y = 0, select_x = 0, select_y = 0;
    bool moved = false, select = false, back = false;
};
bool ConsumeMenuPointer(uint32_t owner, uint32_t descriptor, uint32_t modal, MenuPointer& event);
bool SettingsOpen();
bool ConsumeMenuActivity();
struct AudioValues { std::array<int, 3> volume{10,10,10}; bool subtitles = false; };
bool NativeAudioValues(AudioValues& values);
struct NativeMenuState {
    uint32_t owner=0, profile=0, cheats=0;
    std::array<uint8_t,5> options{};
    int angle=0;
    bool gameplay=false;
};
struct NativeMenuCommand { uint32_t kind=0, index=0, value=0; };
bool NativeMenuExchange(const NativeMenuState&, NativeMenuCommand&);
void NativeMenuResult(bool success);
float GameplayFovScale();
bool AlternateHeroesUnlocked();
bool ShoulderCameraEnabled();
struct ShoulderLook {
    uint64_t serial = 0, epoch = 0;
    float mouse_yaw = 0, mouse_pitch = 0, stick_x = 0, stick_y = 0;
    bool run_held = false;
    bool left_shoulder = false;
    bool keyboard_move = false;
    bool aim_held = false;
    bool centered_shoulder = false;
};
bool ShoulderLookSnapshot(ShoulderLook& look);
struct GameplayActions {
    bool jump = false, crouch = false, block = false, attack = false, grab = false;
    uint64_t epoch = 0;
    bool weapon = false;
    bool kick = false, reload_pressed = false, next_weapon_pressed = false, previous_weapon_pressed = false;
    uint64_t serial = 0;
    uint64_t reload_serial = 0, next_weapon_serial = 0, previous_weapon_serial = 0;
    uint64_t wheel_serial = 0;
    uint32_t wheel_hero = 0, wheel_weapon = 0;
};
struct WheelItem { uint32_t handle=0, tag=0; int ammo=0; };
struct WheelInventory { uint32_t world=0, hero=0; unsigned count=0; std::array<WheelItem,33> items{}; };
bool WeaponWheelRequested();
void PublishWeaponWheel(const WheelInventory& inventory);
bool WeaponWheelSlow(uint32_t world);
bool GameplayActionSnapshot(GameplayActions& actions);
bool CrouchSnapshot(bool& held, uint64_t& epoch);
bool LockOnSnapshot(uint64_t& press_serial, uint64_t& epoch);
bool FireSnapshot(bool& held, uint64_t& press_serial, uint64_t& epoch, uint32_t& press_age_ms);
void FirearmReticle(uint64_t serial, uint64_t epoch);
bool PersistentPhysicsEnabled();
bool LensFlareEnabled();
bool ControllerPrompts();
bool ReplaceMenuPrompt(uint32_t owner, uint32_t descriptor, uint32_t modal,
                       uint32_t slot, uint32_t count, uint32_t code, float x, float y, float w, float h);
void ClearMenuPrompts();
void RenderMenuPrompts(uint32_t owner);
bool QueueInputPrompt(uint32_t action, float x, float y, float w, float h, uint8_t alpha, uint32_t button = 32);
bool FormatInstruction(std::string_view original, uint32_t strong_action, std::string& text,
                       uint32_t draw_button = UINT32_MAX, uint32_t fire_button = UINT32_MAX);

inline constexpr uint16_t kWheelUp = 256, kWheelDown = 257;
inline constexpr int kActionCount = 26;
struct Binding { uint16_t primary, alternate; };
inline constexpr std::array<Binding, kActionCount> kDefaults = {{
    {0x26, 0}, {0x28, 0}, {0x25, 0}, {0x27, 0}, {0x0D, 0x1B}, {0x09, 0}, {'C', 0}, {'F', 0},
    {0x20, 0}, {'E', 0}, {'R', 0}, {'Q', 0}, {0x14, 0}, {0x11, 0}, {0x02, 0}, {0x01, 0},
    {'A', 0}, {'D', 0}, {'S', 0}, {'W', 0}, {0x10, 0}, {0x04, 0},
    {'V', 0}, {kWheelUp, 0}, {kWheelDown, 0}, {0x09, 0}
}};

// This state is shared by the window producer and frame publisher under the host mutex.
struct State {
    std::array<bool, 258> held{}, pressed{}, snapshot{}, snapshot_pressed{};
    std::array<uint64_t, 258> press_serial{}, published_press_serial{};
    int wheel = 0;
    int64_t mouse_x = 0, mouse_y = 0;
    int16_t rx = 0, ry = 0, jetpack_ry = 0;
    float look_yaw = 0, look_pitch = 0;
    void Clear() { *this = {}; }
    void Key(unsigned key, bool down) {
        if (key >= held.size()) return;
        if (down && !held[key]) { pressed[key] = true; ++press_serial[key]; }
        held[key] = down;
    }
    void Mouse(int32_t x, int32_t y) {
        mouse_x = std::clamp(mouse_x + x, int64_t(-1000000), int64_t(1000000));
        mouse_y = std::clamp(mouse_y + y, int64_t(-1000000), int64_t(1000000));
    }
    void Publish(double seconds, float sensitivity, bool invert, bool invert_jetpack = false) {
        for (size_t i = 0; i < held.size(); ++i) snapshot[i] = held[i] || pressed[i];
        snapshot_pressed = pressed;
        published_press_serial = press_serial;
        pressed.fill(false);
        rx = ry = jetpack_ry = 0;
        look_yaw = look_pitch = 0;
        if (seconds > 0 && seconds <= 0.25 && std::isfinite(sensitivity)) {
            const float radians = std::clamp(sensitivity, 0.1f, 10.0f) * 0.0025f;
            look_yaw = float(mouse_x) * radians;
            look_pitch = float(mouse_y) * radians * (invert ? 1 : -1);
            // Original/special camera modes still consume the native stick mapping.
            const double scale = std::clamp(sensitivity, 0.1f, 10.0f) * 12.0 / std::max(seconds, 0.001);
            rx = int16_t(std::clamp(mouse_x * scale, -32767.0, 32767.0));
            ry = int16_t(std::clamp(mouse_y * scale * (invert ? 1 : -1), -32767.0, 32767.0));
            jetpack_ry = int16_t(std::clamp(mouse_y * scale * (invert_jetpack ? -1 : 1), -32767.0, 32767.0));
        }
        mouse_x = mouse_y = 0;
    }
    bool Bound(int action, const std::array<Binding, kActionCount>& bindings) const {
        const auto b = bindings[action];
        return (b.primary > 0 && b.primary < snapshot.size() && snapshot[b.primary]) ||
               (b.alternate > 0 && b.alternate < snapshot.size() && snapshot[b.alternate]);
    }
    bool Pressed(int action, const std::array<Binding, kActionCount>& bindings) const {
        const auto b = bindings[action];
        return (b.primary > 0 && b.primary < snapshot_pressed.size() && snapshot_pressed[b.primary]) ||
               (b.alternate > 0 && b.alternate < snapshot_pressed.size() && snapshot_pressed[b.alternate]);
    }
    uint64_t PressSerial(int action, const std::array<Binding, kActionCount>& bindings) const {
        const auto b = bindings[action];
        return (b.primary > 0 && b.primary < published_press_serial.size() ? published_press_serial[b.primary] : 0) +
               (b.alternate > 0 && b.alternate != b.primary && b.alternate < published_press_serial.size() ? published_press_serial[b.alternate] : 0);
    }
    void Merge(input::Pad& pad, const std::array<Binding, kActionCount>& bindings, bool gameplay_actions = false,
               bool jetpack = false, bool controller_invert = false) const {
        auto down = [&](int action) {
            if (action != 4 || !gameplay_actions) return Bound(action, bindings);
            // Enter confirms in menus, but must not synthesize gameplay Start/pause.
            const auto b = bindings[action];
            auto pause_key = [&](uint16_t key) { return key && key != 0x0d && key < snapshot.size() && snapshot[key]; };
            return pause_key(b.primary) || pause_key(b.alternate);
        };
        for (int i = 0; i < 8; ++i) if (down(i)) pad.buttons |= uint16_t(1u << i);
        // Logical gameplay actions must not also trigger a controller preset's A/B/LT/RT mappings.
        for (int i = 0; i < 8; ++i)
            if (i != 5 && !(gameplay_actions && (i == 0 || i == 1 || i == 2 || i == 4 || i == 6 || i == 7)) && down(i + 8)) pad.analog[i] = 255;
        int x = int(down(17)) - int(down(16)), y = int(down(19)) - int(down(18));
        if (x || y) {
            const int strength = x && y ? 23170 : 32767;
            pad.lx = int16_t(x * strength); pad.ly = int16_t(y * strength);
        }
        pad.rx = int16_t(std::clamp(int(pad.rx) + rx, -32768, 32767));
        // Cancel the native flight inversion for the mouse contribution only.
        const int mouse_ry = jetpack ? int(jetpack_ry) * (controller_invert ? -1 : 1) : int(ry);
        pad.ry = int16_t(std::clamp(int(pad.ry) + mouse_ry, -32768, 32767));
    }
};

void Load(const void* table);
void Save(void* table);
void Window(void* hwnd);
bool Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result);
void PublishFrame();
void Pad(int port, input::Pad& pad, bool jetpack = false, bool controller_invert = false);
void Ui(double fps);

} // namespace pc
