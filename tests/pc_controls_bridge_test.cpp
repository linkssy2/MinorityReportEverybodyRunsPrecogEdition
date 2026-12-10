#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>
#include <vector>
#include "app/app.h"
#include "core/log.h"

static HWND test_window = reinterpret_cast<HWND>(uintptr_t(1));
static HWND foreground = test_window;
static RAWINPUT raw;
static RECT client_rect{0, 0, 640, 480};
static bool client_rect_ok = true;
static HWND TestForeground() { return foreground; }
static BOOL TestClip(const RECT*) { return TRUE; }
static HCURSOR TestCursor(HCURSOR) { return nullptr; }
static BOOL TestIconic(HWND) { return FALSE; }
static BOOL TestRect(HWND, RECT* r) { *r = client_rect; return client_rect_ok; }
static int TestMap(HWND, HWND, POINT*, UINT) { return 0; }
static UINT TestRaw(HRAWINPUT, UINT, LPVOID data, PUINT size, UINT) {
    assert(*size >= sizeof(raw)); std::memcpy(data, &raw, sizeof(raw)); *size = sizeof(raw); return sizeof(raw);
}
#define GetForegroundWindow TestForeground
#define ClipCursor TestClip
#define SetCursor TestCursor
#define IsIconic TestIconic
#define GetClientRect TestRect
#define MapWindowPoints TestMap
#define GetRawInputData TestRaw
#include "../src/common/pc_controls.cpp"

namespace app {
void ApplyDisplay() {}
float RenderAspect() { return 4.f/3; }
static std::filesystem::path directory;
Settings& Get() { static Settings settings; return settings; }
std::filesystem::path ExeDir() { return directory; }
const GameInfo kGame = {.settings = "settings.toml"};
}
static std::vector<std::string> grab_trace;
namespace logx {
void Write(Level, const char* format, ...) {
    if (std::strncmp(format, "INPUT event=pc_grab stage=host ", 31)) return;
    char text[1024]; va_list arguments; va_start(arguments, format);
    std::vsnprintf(text, sizeof(text), format, arguments); va_end(arguments);
    grab_trace.emplace_back(text);
}
}
namespace gpu { uint32_t MsaaSamples() { return 1; } }

static void Check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::fprintf(stderr, "FAIL at line %d: %s\n", line, expression);
        std::exit(1);
    }
}
#undef assert
#define assert(condition) Check(bool(condition), #condition, __LINE__)

static void CheckGrabTrace() {
    const char* trace_value = std::getenv("MR_CAMERA_TRACE");
    const bool tracing = trace_value && !std::strcmp(trace_value, "1");
    intptr_t result = 0;
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    auto key = [&](UINT message, unsigned code, intptr_t flags = 0) {
        pc::Message(test_window, message, code, flags, &result);
    };
    key(WM_KEYDOWN, 'E'); key(WM_KEYDOWN, 'E', intptr_t(1) << 30);
    key(WM_KEYUP, 'E'); key(WM_KEYUP, 'E');
    pc::PublishFrame(); pc::GameplayActions actions{};
    assert(pc::GameplayActionSnapshot(actions) && actions.grab);
    pc::PublishFrame(); assert(pc::GameplayActionSnapshot(actions) && !actions.grab);
    assert(grab_trace.size() == (tracing ? 2 : 0));
    if (tracing) {
        assert(grab_trace[0].find("key=69 primary=69 alternate=0 down=1 previous=0") != std::string::npos);
        assert(grab_trace[1].find("down=0 previous=1") != std::string::npos);
    }
    pc::bindings[9] = {'V', VK_XBUTTON1};
    key(WM_KEYDOWN, 'E'); key(WM_KEYUP, 'E');
    key(WM_KEYDOWN, 'V'); key(WM_KEYUP, 'V');
    key(WM_XBUTTONDOWN, uintptr_t(XBUTTON1) << 16); key(WM_XBUTTONUP, uintptr_t(XBUTTON1) << 16);
    pc::PublishFrame(); assert(pc::GameplayActionSnapshot(actions) && actions.grab);
    assert(grab_trace.size() == (tracing ? 6 : 0));
    if (tracing) assert(grab_trace[4].find("key=5 primary=86 alternate=5 down=1") != std::string::npos);
    key(WM_KILLFOCUS, 0); key(WM_KEYDOWN, 'V');
    assert(!pc::GameplayActionSnapshot(actions) && !actions.grab && !pc::state.held['V']);
    if (tracing) assert(grab_trace.back().find("focus=0") != std::string::npos);
    key(WM_SETFOCUS, 0);
    pc::SetMenu(pc::MenuSurface::Pause); key(WM_KEYDOWN, 'V'); key(WM_KEYUP, 'V');
    assert(!pc::GameplayActionSnapshot(actions));
    pc::PublishFrame(); input::Pad pad{}; pc::Pad(0, pad); assert(pad.analog[1] == 255);
    pc::SetMenu(pc::MenuSurface::None); pc::pad_release.fill(false);
    for (unsigned i = 0; i < 140; ++i) { key(WM_KEYDOWN, 'V'); key(WM_KEYUP, 'V'); }
    assert(grab_trace.size() == (tracing ? 128 : 0));
    assert(pc::grab_trace_rows == (tracing ? 128 : 0));
    std::printf("PASS grab host trace (%s): remapped down/up, repeat rejection, tap publication, focus/menu routing and 128-row cap.\n", tracing ? "on" : "off");
    pc::bindings = pc::kDefaults; pc::Clear(); pc::grab_trace_rows = 0; grab_trace.clear();
}

static void CheckDedicatedActions() {
    intptr_t result = 0;
    auto message = [&](UINT kind, uintptr_t key = 0, intptr_t flags = 0) {
        return pc::Message(test_window, kind, key, flags, &result);
    };
    auto wheel = [&](int delta) { return message(WM_MOUSEWHEEL, uintptr_t(uint16_t(delta)) << 16); };
    auto publish = [&] {
        pc::PublishFrame(); pc::GameplayActions actions;
        assert(pc::GameplayActionSnapshot(actions)); return actions;
    };
    pc::bindings = pc::kDefaults; pc::captured = true; pc::overlay = false;
    pc::SetMenu(pc::MenuSurface::None); message(WM_SETFOCUS); pc::pad_release.fill(false);
    for (bool shoulder : {false, true}) {
        pc::shoulder_camera = shoulder; pc::Clear();
        message(WM_KEYDOWN, 'V'); message(WM_KEYUP, 'V');
        auto actions = publish(); assert(actions.kick && !actions.reload_pressed);
        auto repeated = actions; assert(pc::GameplayActionSnapshot(repeated) && repeated.serial == actions.serial && repeated.kick);
        assert(!publish().kick);
        message(WM_KEYDOWN, 'R'); actions = publish();
        assert(actions.reload_pressed && !actions.kick);
        input::Pad pad; pc::Pad(0,pad); assert(!pad.analog[2]);
        for (int port = 0; port < 4; ++port) {
            input::Pad physical; physical.connected = true; physical.analog[2] = 171;
            pc::Pad(port, physical); assert(physical.analog[2] == 171);
        }
        assert(!publish().reload_pressed);
        message(WM_KEYDOWN, 'R', intptr_t(1) << 30); assert(!publish().reload_pressed);
        message(WM_KEYUP, 'R'); message(WM_KEYDOWN, 'R'); message(WM_KEYUP, 'R');
        assert(publish().reload_pressed); assert(!publish().reload_pressed);
    }
    pc::bindings[22] = {'J', VK_XBUTTON2}; pc::bindings[10] = {'K', VK_XBUTTON1};
    message(WM_KEYDOWN, 'V'); message(WM_KEYUP, 'V'); message(WM_KEYDOWN, 'R'); message(WM_KEYUP, 'R');
    auto actions = publish(); assert(!actions.kick && !actions.reload_pressed);
    message(WM_KEYDOWN, 'J'); message(WM_KEYUP, 'J');
    message(WM_XBUTTONDOWN, uintptr_t(XBUTTON1) << 16); message(WM_XBUTTONUP, uintptr_t(XBUTTON1) << 16);
    actions = publish(); assert(actions.kick && actions.reload_pressed);
    message(WM_XBUTTONDOWN, uintptr_t(XBUTTON2) << 16); message(WM_XBUTTONUP, uintptr_t(XBUTTON2) << 16);
    message(WM_KEYDOWN, 'K'); message(WM_KEYUP, 'K');
    actions = publish(); assert(actions.kick && actions.reload_pressed);
    pc::Clear(); pc::bindings = pc::kDefaults;
    wheel(60); assert(!publish().next_weapon_pressed);
    wheel(60); actions = publish(); assert(actions.next_weapon_pressed && !actions.previous_weapon_pressed);
    const auto serial = actions.serial;
    assert(pc::GameplayActionSnapshot(actions) && actions.next_weapon_pressed && actions.serial == serial);
    wheel(120); actions = publish(); assert(actions.next_weapon_pressed && actions.serial != serial);
    wheel(-120); actions = publish(); assert(actions.previous_weapon_pressed && !actions.next_weapon_pressed);
    actions = publish(); assert(!actions.previous_weapon_pressed && !actions.next_weapon_pressed);
    // Production publishes at Swap, independently of the guest collector. A
    // wheel/R edge must survive intervening presents without becoming held.
    pc::Clear();wheel(120);message(WM_KEYDOWN,'R');message(WM_KEYUP,'R');
    pc::PublishFrame();pc::PublishFrame();pc::PublishFrame();
    assert(pc::GameplayActionSnapshot(actions)&&!actions.next_weapon_pressed&&!actions.reload_pressed);
    assert(actions.next_weapon_serial==1&&actions.reload_serial==1&&actions.previous_weapon_serial==0);
    for(unsigned i=0;i<4;++i)pc::PublishFrame();
    assert(pc::GameplayActionSnapshot(actions)&&actions.next_weapon_serial==1&&actions.reload_serial==1);
    wheel(-120);actions=publish();assert(actions.previous_weapon_serial==1&&actions.next_weapon_serial==1);
    pc::Clear();actions=publish();assert(!actions.next_weapon_serial&&!actions.previous_weapon_serial&&!actions.reload_serial);
    pc::bindings[23] = {'N', pc::kWheelDown}; pc::bindings[24] = {'P', pc::kWheelUp};
    wheel(120); actions = publish(); assert(actions.previous_weapon_pressed && !actions.next_weapon_pressed);
    wheel(-120); actions = publish(); assert(actions.next_weapon_pressed && !actions.previous_weapon_pressed);
    message(WM_KEYDOWN, 'N'); message(WM_KEYUP, 'N');
    assert(publish().next_weapon_pressed);
    message(WM_KEYDOWN, 'P'); assert(publish().previous_weapon_pressed); assert(!publish().previous_weapon_pressed);
    message(WM_KEYUP, 'P'); publish();
    // Even a wheel remapped to a legacy menu button must never become a native menu press.
    for (auto surface : {pc::MenuSurface::Main, pc::MenuSurface::Pause, pc::MenuSurface::Results}) {
        pc::SetMenu(surface); pc::bindings[0] = {pc::kWheelUp, 0};
        wheel(120); wheel(-120); pc::PublishFrame();
        assert(!pc::GameplayActionSnapshot(actions)); input::Pad pad; pc::Pad(0,pad); assert(!pad.buttons);
        message(WM_KEYDOWN, 'R'); message(WM_KEYUP, 'R'); pc::PublishFrame();
        pad = {}; pc::Pad(0,pad); assert(pad.analog[2] == 255);
        pc::SetMenu(pc::MenuSurface::None); pc::pad_release.fill(false);
        actions = publish(); assert(!actions.next_weapon_pressed && !actions.previous_weapon_pressed && !actions.reload_pressed);
    }
    pc::bindings = pc::kDefaults; wheel(60); message(WM_KILLFOCUS); wheel(120);
    assert(!pc::GameplayActionSnapshot(actions)); message(WM_SETFOCUS); wheel(60);
    assert(!publish().next_weapon_pressed); pc::Clear();
    foreground = nullptr; wheel(120); foreground = test_window; assert(!publish().next_weapon_pressed);
    pc::pad_release[0] = true; wheel(120); pc::pad_release[0] = false; assert(!publish().next_weapon_pressed);
    pc::captured = false; wheel(120); pc::captured = true; assert(!publish().next_weapon_pressed);
    pc::OpenSettings(pc::SettingsPage::Controls);
    pc::rebind = 23 * 2; assert(wheel(-120));
    assert(pc::bindings[23].primary == pc::kWheelDown && pc::rebind == -1 && pc::SettingsOpen());
    pc::rebind = 24 * 2 + 1; assert(wheel(120));
    assert(pc::bindings[24].alternate == pc::kWheelUp && pc::rebind == -1);
    message(WM_KEYDOWN, VK_ESCAPE); pc::pad_release.fill(false); actions = publish();
    assert(!actions.next_weapon_pressed && !actions.previous_weapon_pressed);
    const auto before_load_epoch=pc::look_epoch;
    toml::table saved; pc::Save(&saved); pc::Load(&saved);
    assert(pc::look_epoch!=before_load_epoch);
    actions=publish();assert(!actions.reload_serial&&!actions.next_weapon_serial&&!actions.previous_weapon_serial);
    assert(pc::bindings[23].primary == pc::kWheelDown && pc::bindings[24].alternate == pc::kWheelUp);
    assert(pc::KeyName(pc::kWheelUp) == "Wheel up" && pc::PromptKeyName(pc::kWheelDown) == "Wheel down");
    assert(pc::ValidKey(pc::kWheelDown) && !pc::ValidKey(258) && !pc::ValidKey(-1));
    auto old = toml::parse("[pc_controls.bindings]\n10=[75,5]\n12=[86,0]\n");
    pc::Load(&old); assert(pc::bindings[10].primary == 'K' && pc::bindings[10].alternate == VK_XBUTTON1);
    assert(pc::bindings[12].primary == 'V' && !pc::bindings[22].primary);
    old = toml::parse("[pc_controls.bindings]\n10=[0,0]\n22=[86,0]\n12=[86,0]\n23=[258,0]\n");
    pc::Load(&old); assert(!pc::bindings[10].primary && pc::bindings[22].primary == 'V' && pc::bindings[23].primary == pc::kWheelUp);
    pc::bindings = pc::kDefaults; pc::Clear(); pc::shoulder_camera = false;
    std::puts("PASS dedicated Kick/Reload pulses and remaps; consecutive/fractional wheel directions, keyboard alternates, menu/focus exclusion, wheel rebind/save and legacy layout preservation");
}


static void CheckMenuActivity() {
    intptr_t result=0;pc::SetMenu(pc::MenuSurface::Main,0x1000,0x2000);pc::Message(test_window,WM_SETFOCUS,0,0,&result);
    assert(pc::ConsumeMenuActivity());assert(!pc::ConsumeMenuActivity());
    pc::Message(test_window,WM_MOUSEMOVE,0,MAKELPARAM(110,150),&result);assert(pc::ConsumeMenuActivity());assert(!pc::ConsumeMenuActivity());
    pc::Message(test_window,WM_MOUSEMOVE,0,MAKELPARAM(110,150),&result);assert(!pc::ConsumeMenuActivity());
    for(auto event:{WM_LBUTTONDOWN,WM_RBUTTONDOWN,WM_KEYDOWN,WM_KEYUP,WM_MOUSEWHEEL}){
        pc::Message(test_window,event,event==WM_MOUSEWHEEL?MAKEWPARAM(0,120):'K',MAKELPARAM(110,150),&result);assert(pc::ConsumeMenuActivity());assert(!pc::ConsumeMenuActivity());
    }
    pc::SetMenu(pc::MenuSurface::MainOptions,0x1000,0x3000);assert(pc::ConsumeMenuActivity());assert(pc::ConsumeMenuActivity());
    pc::SetMenu(pc::MenuSurface::Main,0x1000,0x2000);assert(pc::ConsumeMenuActivity());assert(!pc::ConsumeMenuActivity());
    pc::SetMenu(pc::MenuSurface::Main,0x1000,0x2000);assert(!pc::ConsumeMenuActivity());
    pc::overlay=true;assert(pc::ConsumeMenuActivity());assert(pc::ConsumeMenuActivity());pc::overlay=false;
    pc::Message(test_window,WM_KILLFOCUS,0,0,&result);assert(pc::ConsumeMenuActivity());assert(pc::ConsumeMenuActivity());
    pc::Message(test_window,WM_SETFOCUS,0,0,&result);assert(pc::ConsumeMenuActivity());assert(!pc::ConsumeMenuActivity());
    pc::SetMenu(pc::MenuSurface::None);pc::Clear();
    std::puts("PASS frontend idle activity: mouse motion/click/wheel/key, stationary pointer, submenu return, unchanged page, settings and focus");
}

static void CheckWeaponWheel() {
    toml::table defaults;pc::Load(&defaults);pc::captured=true;pc::overlay=false;pc::SetMenu(pc::MenuSurface::None);
    intptr_t result=0;
    auto key=[&](UINT msg,unsigned k){pc::Message(test_window,msg,k,0,&result);};
    auto open=[&] {pc::Message(test_window,WM_SETFOCUS,0,0,&result);pc::pad_release.fill(false);key(WM_KEYDOWN,VK_TAB);assert(pc::WeaponWheelRequested());};
    pc::WheelInventory inv{};inv.world=0x1000;inv.hero=0x2008;inv.count=3;
    inv.items[1]={0x2010,0x5347554e,24};inv.items[2]={0x2018,0x50435246,10};
    open();assert(!pc::WeaponWheelSlow(inv.world));pc::PublishWeaponWheel(inv);
    assert(pc::WeaponWheelSlow(inv.world)&&!pc::WeaponWheelSlow(inv.world+4));
    key(WM_KEYDOWN,'W');key(WM_LBUTTONDOWN,0);pc::PublishFrame();
    input::Pad pad{};pc::Pad(0,pad);assert(!pad.ly&&!pad.analog[0]&&!pad.analog[1]);
    pc::GameplayActions actions{};pc::ShoulderLook look{};
    assert(!pc::GameplayActionSnapshot(actions)&&!pc::ShoulderLookSnapshot(look));
    pc::wheel_selection=2;key(WM_KEYUP,VK_TAB);assert(!pc::WeaponWheelSlow(inv.world));
    pc::pad_release.fill(false);pc::PublishFrame();assert(pc::GameplayActionSnapshot(actions));
    assert(actions.wheel_serial==1&&actions.wheel_hero==inv.hero&&actions.wheel_weapon==inv.items[2].handle&&!actions.attack);
    pad={};pc::Pad(0,pad);assert(!pad.ly); // No held movement/fire survives closing.
    open();pc::PublishWeaponWheel(inv);key(WM_RBUTTONDOWN,0);assert(!pc::WeaponWheelRequested());
    assert(pc::wheel_serial==0); // Focus reset starts a new input epoch.
    key(WM_KEYUP,VK_TAB);
    open();pc::PublishWeaponWheel(inv);pc::wheel_frame-=std::chrono::seconds(1);assert(!pc::WeaponWheelSlow(inv.world));
    key(WM_KEYUP,VK_TAB);assert(!pc::wheel_serial);
    open();pc::PublishWeaponWheel(inv);auto changed=inv;++changed.hero;pc::PublishWeaponWheel(changed);assert(!pc::WeaponWheelRequested());key(WM_KEYUP,VK_TAB);
    open();pc::PublishWeaponWheel(inv);pc::SetMenu(pc::MenuSurface::Pause);assert(!pc::WeaponWheelSlow(inv.world)&&!pc::WeaponWheelRequested());
    pc::SetMenu(pc::MenuSurface::None);
    open();pc::PublishWeaponWheel(inv);pc::Message(test_window,WM_KILLFOCUS,0,0,&result);assert(!pc::WeaponWheelSlow(inv.world));
    open();pc::PublishWeaponWheel(inv);pc::escape_gameplay=true;key(WM_KEYDOWN,VK_ESCAPE);assert(!pc::WeaponWheelRequested());key(WM_KEYUP,VK_ESCAPE);
    auto custom=toml::parse("[pc_controls.bindings]\n15=[9,0]\n");pc::Load(&custom);assert(!pc::bindings[25].primary);
    custom=toml::parse("[pc_controls.bindings]\n25=[81,0]\n");pc::Load(&custom);assert(pc::bindings[25].primary=='Q');
    pc::Load(&defaults);assert(pc::bindings[25].primary==VK_TAB);
    std::puts("PASS weapon wheel hold/release selection, fresh owned time gate, neutral inputs, cancel/focus/pause/stale inventory and binding migration");
}

int main() {
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    pc::window = test_window;
    CheckMenuActivity();
    CheckWeaponWheel();
    CheckGrabTrace();
    CheckDedicatedActions();
    intptr_t result = 0;
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    pc::Message(test_window, WM_KEYDOWN, VK_RETURN, 0, &result);
    pc::Message(test_window, WM_KEYUP, VK_RETURN, 0, &result);
    pc::PublishFrame();
    input::Pad pad;
    pc::Pad(0, pad); assert(pad.connected && pad.buttons == 0); // Enter must not pause gameplay.
    input::Pad port2;
    pc::Pad(1, port2); assert(!port2.connected);
    pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result);
    pad = {}; pc::Pad(0, pad); assert(pad.buttons == 0);
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    pc::Message(test_window, WM_SYSKEYDOWN, 'W', 0, &result);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.ly == 32767);
    pc::Message(test_window, WM_SYSKEYUP, 'W', 0, &result);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.ly == 0);
    pc::Message(test_window, WM_KEYDOWN, VK_F10, 0, &result);
    pc::Message(test_window, WM_KEYDOWN, VK_SPACE, 0, &result);
    pc::Message(test_window, WM_KEYDOWN, VK_ESCAPE, 0, &result);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.analog[0] == 0 && pad.buttons == 0);
    pc::Message(test_window, WM_KEYDOWN, 'W', intptr_t(1) << 30, &result);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.ly == 0);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    pc::Message(test_window, WM_KEYDOWN, VK_SPACE, 0, &result);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.analog[0] == 0);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.analog[0] == 0);
    pc::Message(test_window, WM_KEYDOWN, 'W', 0, &result);
    pc::PublishFrame();
    pc::last_frame -= std::chrono::milliseconds(251);
    pad = {}; pad.buttons = 32; pc::Pad(0, pad); assert(pad.ly == 0 && pad.buttons == 32);
    pc::Message(test_window, WM_KEYDOWN, VK_ESCAPE, 0, &result);
    pc::Message(test_window, WM_KEYUP, VK_ESCAPE, 0, &result);
    pc::PublishFrame();pc::last_frame -= std::chrono::milliseconds(500);
    pad = {};pc::Pad(0,pad);assert(pad.buttons==0x10&&pad.ly==0);
    port2 = {};pc::Pad(1,port2);assert(port2.buttons==0);
    foreground=nullptr;pad={};pc::Pad(0,pad);assert(pad.buttons==0);
    foreground=test_window;pc::PublishFrame();pad={};pc::Pad(0,pad);assert(!(pad.buttons&0x10));
    pc::raw_mouse = true;
    raw.header.dwType = RIM_TYPEMOUSE;
    raw.data.mouse.lLastX = 3; raw.data.mouse.lLastY = -4;
    pc::Message(test_window, WM_INPUT, 0, 0, &result);
    assert(pc::state.mouse_x == 3 && pc::state.mouse_y == -4);
    raw.data.mouse.usFlags = MOUSE_MOVE_ABSOLUTE;
    pc::Message(test_window, WM_INPUT, 0, 0, &result);
    assert(pc::state.mouse_x == 3 && pc::state.mouse_y == -4);
    foreground = nullptr;
    pc::PublishFrame(); assert(pc::state.mouse_x == 0 && pc::state.rx == 0);

    // Direct shoulder input is published once, independently from the legacy mouse stick.
    {
    foreground = test_window;
    pc::SetMenu(pc::MenuSurface::None);
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    pc::shoulder_camera.store(true);
    pc::pad_release.fill(false);
    pc::sensitivity = 1; pc::invert = false;
    raw.data.mouse.usFlags = 0;
    raw.data.mouse.lLastX = 1000; raw.data.mouse.lLastY = -20;
    pc::Message(test_window, WM_INPUT, 0, 0, &result);
    pc::last_frame -= std::chrono::milliseconds(16);
    pc::PublishFrame();
    input::Pad physical; physical.connected = true; physical.rx = -32768;
    pc::Pad(0, physical);
    pc::ShoulderLook look, repeated;
    assert(pc::ShoulderLookSnapshot(look));
    assert(std::abs(look.mouse_yaw - 2.5f) < .00001f && std::abs(look.mouse_pitch - .05f) < .00001f);
    assert(std::abs(look.stick_x + 1.f) < .00001f && look.stick_y == 0);
    assert(pc::ShoulderLookSnapshot(repeated) && repeated.serial == look.serial && repeated.mouse_yaw == look.mouse_yaw);
    pc::PublishFrame(); assert(pc::ShoulderLookSnapshot(repeated));
    assert(repeated.serial != look.serial && repeated.mouse_yaw == 0 && repeated.mouse_pitch == 0);
    assert(repeated.epoch == look.epoch);
    physical = {}; physical.connected = true; physical.rx = 7000; pc::Pad(0, physical);
    assert(pc::ShoulderLookSnapshot(look) && look.stick_x == 0 && look.stick_y == 0);
    physical = {}; physical.rx = 32767; pc::Pad(0, physical);
    assert(pc::ShoulderLookSnapshot(look) && look.stick_x == 0); // disconnected controller
    pc::last_frame -= std::chrono::milliseconds(251);
    assert(!pc::ShoulderLookSnapshot(look) && look.serial == 0);
    pc::PublishFrame();
    pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result);
    assert(!pc::ShoulderLookSnapshot(look));
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    assert(pc::ShoulderLookSnapshot(look) && look.mouse_yaw == 0 && look.stick_x == 0);
    assert(look.epoch != repeated.epoch);
    pc::SetMenu(pc::MenuSurface::Pause);
    assert(!pc::ShoulderLookSnapshot(look));
    pc::SetMenu(pc::MenuSurface::None);
    pc::OpenSettings(pc::SettingsPage::Controls);
    assert(!pc::ShoulderLookSnapshot(look));
    pc::Message(test_window, WM_KEYDOWN, VK_ESCAPE, 0, &result);
    assert(!pc::ShoulderLookSnapshot(look)); // closing a page waits for controller release
    physical = {}; pc::Pad(0, physical);
    assert(pc::ShoulderLookSnapshot(look) && look.mouse_yaw == 0);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    physical = {}; physical.connected = true; physical.ry = 32767; pc::Pad(0, physical);
    assert(pc::ShoulderLookSnapshot(look) && look.mouse_yaw == 0 && look.stick_y == 1);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    // RMB aim uses the remapped block binding, remains held-only, and never
    // treats physical trigger input as a synthesized PC aim request.
    {
    const auto saved=pc::bindings[14];
    auto message=[&](UINT kind,uintptr_t key=0){pc::Message(test_window,kind,key,0,&result);};
    pc::bindings[14]=pc::kDefaults[14];pc::Clear();pc::pad_release.fill(false);pc::PublishFrame();
    assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_RBUTTONDOWN);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&look.aim_held);
    assert(pc::ShoulderLookSnapshot(repeated)&&repeated.aim_held&&repeated.serial==look.serial);
    pc::GameplayActions actions{};assert(pc::GameplayActionSnapshot(actions)&&actions.block);
    pad={};pc::Pad(0,pad);assert(!pad.analog[6]);
    message(WM_RBUTTONUP);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_RBUTTONDOWN);message(WM_RBUTTONUP);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&look.aim_held);
    pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    physical={};physical.connected=true;physical.analog[6]=255;pc::Pad(0,physical);
    assert(physical.analog[6]==255&&pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    pc::bindings[14]={'V',VK_XBUTTON2};message(WM_RBUTTONDOWN);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);message(WM_RBUTTONUP);
    message(WM_KEYDOWN,'V');pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&look.aim_held);
    message(WM_XBUTTONDOWN,uintptr_t(XBUTTON2)<<16);message(WM_KEYUP,'V');pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&look.aim_held);
    message(WM_XBUTTONUP,uintptr_t(XBUTTON2)<<16);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_KEYDOWN,'V');pc::PublishFrame();message(WM_KEYDOWN,VK_F1);assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_KEYDOWN,VK_F1);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_KEYDOWN,'V');pc::PublishFrame();pc::SetMenu(pc::MenuSurface::Pause);assert(!pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    pc::SetMenu(pc::MenuSurface::None);pc::pad_release.fill(false);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_KEYDOWN,'V');pc::PublishFrame();message(WM_KILLFOCUS);assert(!pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_SETFOCUS);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    message(WM_KEYDOWN,'V');pc::PublishFrame();foreground=nullptr;assert(!pc::ShoulderLookSnapshot(look)&&!look.aim_held);foreground=test_window;
    pc::last_frame-=std::chrono::milliseconds(251);assert(!pc::ShoulderLookSnapshot(look)&&!look.aim_held);
    pc::PublishFrame();pc::shoulder_camera=false;assert(!pc::ShoulderLookSnapshot(look)&&!look.aim_held);pc::shoulder_camera=true;
    pc::bindings[14]=saved;pc::Clear();pc::PublishFrame();
    std::puts("PASS aim snapshot: held/released/tap, primary+alternate remaps, coherent serial, native trigger preservation and capture/menu/focus/foreground/stale/off gates");
    }
    // Directional gait ownership follows the same remapped, published net keys
    // that override the native left stick; opposing keys leave physical travel alone.
    {
    const auto saved_bindings=pc::bindings;
    auto key=[&](UINT message,unsigned code){pc::Message(test_window,message,code,0,&result);};
    key(WM_KEYDOWN,'W');pc::PublishFrame();
    assert(pc::ShoulderLookSnapshot(look)&&look.keyboard_move);
    physical={};physical.connected=true;physical.lx=-32767;pc::Pad(0,physical);
    assert(physical.lx==0&&physical.ly==32767);
    key(WM_KEYDOWN,'S');pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);
    physical={};physical.connected=true;physical.lx=-32767;pc::Pad(0,physical);assert(physical.lx==-32767&&physical.ly==0);
    key(WM_KEYDOWN,'A');key(WM_KEYDOWN,'D');pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);
    for(unsigned code:{'W','S','A','D'})key(WM_KEYUP,code);
    pc::bindings[16]={'J',0};pc::bindings[17]={'L',0};pc::bindings[18]={'K',0};pc::bindings[19]={'I',0};
    key(WM_KEYDOWN,'W');pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);key(WM_KEYUP,'W');
    key(WM_KEYDOWN,'I');key(WM_KEYUP,'I');pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&look.keyboard_move);
    assert(pc::ShoulderLookSnapshot(repeated)&&repeated.keyboard_move&&repeated.serial==look.serial);
    pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);
    key(WM_KEYDOWN,'L');pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&look.keyboard_move);
    key(WM_KEYDOWN,VK_F1);assert(pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);key(WM_KEYDOWN,VK_F1);
    pc::SetMenu(pc::MenuSurface::Pause);assert(!pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);
    pc::SetMenu(pc::MenuSurface::None);pc::PublishFrame();assert(pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);
    key(WM_KEYDOWN,'I');pc::PublishFrame();pc::Message(test_window,WM_KILLFOCUS,0,0,&result);assert(!pc::ShoulderLookSnapshot(look)&&!look.keyboard_move);
    pc::Message(test_window,WM_SETFOCUS,0,0,&result);pc::bindings=saved_bindings;pc::PublishFrame();
    }
    // Dedicated Run is independent of the original Xbox button bits and frame-latched.
    physical = {}; pc::Pad(0, physical);
    pc::Message(test_window, WM_KEYDOWN, VK_SHIFT, 0, &result);
    pc::PublishFrame();
    assert(pc::ShoulderLookSnapshot(look) && look.run_held);
    pad = {}; pc::Pad(0, pad); assert(pad.analog[5] == 0);
    pc::Message(test_window, WM_KEYUP, VK_SHIFT, 0, &result);
    pc::PublishFrame(); assert(pc::ShoulderLookSnapshot(look) && !look.run_held);
    pc::Message(test_window, WM_KEYDOWN, VK_SHIFT, 0, &result);
    pc::Message(test_window, WM_KEYUP, VK_SHIFT, 0, &result);
    pc::PublishFrame(); assert(pc::ShoulderLookSnapshot(look) && look.run_held);
    pc::PublishFrame(); assert(pc::ShoulderLookSnapshot(look) && !look.run_held);
    pc::Message(test_window, WM_KEYDOWN, VK_CONTROL, 0, &result);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad);
    bool crouched = false; uint64_t crouch_epoch = 0;
    assert(pad.analog[5] == 0 && pc::ShoulderLookSnapshot(look) && !look.run_held);
    assert(pc::CrouchSnapshot(crouched, crouch_epoch) && crouched);
    pc::Message(test_window, WM_KEYUP, VK_CONTROL, 0, &result);
    pc::PublishFrame(); assert(pc::CrouchSnapshot(crouched, crouch_epoch) && !crouched);
    pc::bindings[20] = {'V', VK_XBUTTON1};
    pc::Message(test_window, WM_KEYDOWN, 'V', 0, &result);
    pc::PublishFrame(); assert(pc::ShoulderLookSnapshot(look) && look.run_held);
    pc::SetMenu(pc::MenuSurface::Pause); assert(!pc::ShoulderLookSnapshot(look) && !look.run_held);
    assert(!pc::CrouchSnapshot(crouched, crouch_epoch) && !crouched);
    pc::SetMenu(pc::MenuSurface::None); pc::PublishFrame();
    assert(pc::ShoulderLookSnapshot(look) && !look.run_held);
    pc::Message(test_window, WM_XBUTTONDOWN, uintptr_t(XBUTTON1) << 16, 0, &result);
    pc::PublishFrame(); assert(pc::ShoulderLookSnapshot(look) && look.run_held);
    pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result);
    assert(!pc::ShoulderLookSnapshot(look) && !look.run_held);
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    pc::bindings[20] = pc::kDefaults[20];
    pc::shoulder_camera.store(false);
    assert(!pc::ShoulderLookSnapshot(look));
    pc::Message(test_window, WM_KEYDOWN, VK_CONTROL, 0, &result);
    pc::PublishFrame(); assert(pc::CrouchSnapshot(crouched, crouch_epoch) && crouched);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    assert(!pc::CrouchSnapshot(crouched, crouch_epoch) && !crouched);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    }

    // Title any-key is a one-shot native select; it must not carry into gameplay.
    {
        foreground=test_window;pc::Message(test_window,WM_SETFOCUS,0,0,&result);
        pc::SetMenu(pc::MenuSurface::Title,0x1000,0x4000);pc::startup_active=false;
        std::string text;
        pc::controller_prompts.store(false);
        assert(pc::FormatInstruction("Press START",0,text)&&text=="Press Any Key");
        pc::controller_prompts.store(true);assert(!pc::FormatInstruction("Press START",0,text));
        pc::Message(test_window,WM_KEYDOWN,'K',0,&result);
        pc::MenuPointer edge;assert(pc::ConsumeMenuPointer(0x1000,0x4000,0,edge)&&edge.select);
        assert(!pc::ConsumeMenuPointer(0x1000,0x4000,0,edge));
        pc::Message(test_window,WM_KEYDOWN,'K',intptr_t(1)<<30,&result);
        assert(!pc::ConsumeMenuPointer(0x1000,0x4000,0,edge));
        pc::Message(test_window,WM_KEYUP,'K',0,&result);
        pc::SetMenu(pc::MenuSurface::None);assert(!pc::FormatInstruction("Press START",0,text));
    }
    // Three-position cycle, shared keyboard/controller edges and release gates.
    {
    foreground=test_window;pc::SetMenu(pc::MenuSurface::None);pc::Message(test_window,WM_SETFOCUS,0,0,&result);
    pc::shoulder_camera.store(true);pc::left_shoulder=pc::centered_shoulder=false;pc::pad_release.fill(false);pc::previous_pads={};pc::PublishFrame();
    auto key=[&](UINT m,unsigned k,intptr_t f=0){pc::Message(test_window,m,k,f,&result);};
    auto poll=[&](uint16_t buttons,int port=0){input::Pad p{};p.connected=true;p.buttons=buttons;pc::Pad(port,p);return p;};
    auto side=[&](){pc::ShoulderLook look{};assert(pc::ShoulderLookSnapshot(look));return look.centered_shoulder?1:look.left_shoulder?2:0;};
    assert(side()==0);poll(0);
    for (int expected: {1,2,0}) {
        key(WM_KEYDOWN,'F');pc::PublishFrame();assert(side()==expected);
        key(WM_KEYDOWN,'F',intptr_t(1)<<30);assert(side()==expected);
        key(WM_KEYDOWN,'F');assert(side()==expected);key(WM_KEYUP,'F');
    }
    for(int expected:{1,2,0}) { assert(poll(0x80).buttons==0&&side()==expected);assert(poll(0x80).buttons==0&&side()==expected);poll(0); }
    key(WM_KEYDOWN,'F');key(WM_KEYUP,'F');assert(side()==1);
    for(int port=1;port<4;++port)assert(poll(0x80,port).buttons==0x80&&side()==1);
    pc::SetMenu(pc::MenuSurface::Pause);key(WM_KEYDOWN,'F');poll(0x80);assert(pc::centered_shoulder);
    key(WM_KEYUP,'F');pc::SetMenu(pc::MenuSurface::None);pc::PublishFrame();poll(0x80);assert(side()==1);poll(0);
    key(WM_KILLFOCUS,0);poll(0x80);key(WM_SETFOCUS,0);pc::PublishFrame();poll(0x80);assert(side()==1);poll(0);
    pc::bindings[7]={'V',VK_XBUTTON1};key(WM_KEYDOWN,'V');assert(side()==2);
    pc::Message(test_window,WM_XBUTTONDOWN,uintptr_t(XBUTTON1)<<16,0,&result);assert(side()==2);
    key(WM_KEYUP,'V');pc::Message(test_window,WM_XBUTTONUP,uintptr_t(XBUTTON1)<<16,0,&result);
    pc::Message(test_window,WM_XBUTTONDOWN,uintptr_t(XBUTTON1)<<16,0,&result);assert(side()==0);
    pc::Message(test_window,WM_XBUTTONUP,uintptr_t(XBUTTON1)<<16,0,&result);
    pc::bindings[7]=pc::kDefaults[7];pc::shoulder_camera.store(false);pc::left_shoulder=pc::centered_shoulder=false;pc::Clear();
    }


    // Logical lock-on publishes rising edges once, without emulating an Xbox button.
    {
    foreground = test_window;
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    pc::SetMenu(pc::MenuSurface::None); pc::pad_release.fill(false);
    uint64_t presses = 99, lock_epoch = 0, previous_epoch = 0;
    assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 0);
    previous_epoch = lock_epoch;
    pc::Message(test_window, WM_MBUTTONDOWN, 0, 0, &result);
    assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 0);
    pc::PublishFrame();
    assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 1);
    assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 1);
    pc::Message(test_window, WM_MBUTTONDOWN, 0, 0, &result);
    pc::PublishFrame(); assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 1);
    pad = {}; pc::Pad(0, pad);
    assert(pad.buttons == 0 && std::all_of(std::begin(pad.analog), std::end(pad.analog), [](auto v){return v == 0;}));
    pc::Message(test_window, WM_MBUTTONUP, 0, 0, &result);
    pc::Message(test_window, WM_MBUTTONDOWN, 0, 0, &result);
    pc::Message(test_window, WM_MBUTTONUP, 0, 0, &result);
    pc::PublishFrame(); assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 2);
    pc::bindings[21] = {'V', VK_XBUTTON1};
    pc::Message(test_window, WM_KEYDOWN, 'V', 0, &result);
    pc::Message(test_window, WM_KEYDOWN, 'V', intptr_t(1) << 30, &result);
    pc::Message(test_window, WM_XBUTTONDOWN, uintptr_t(XBUTTON1) << 16, 0, &result);
    pc::PublishFrame(); assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 3);
    pc::Message(test_window, WM_KEYUP, 'V', 0, &result);
    pc::Message(test_window, WM_XBUTTONUP, uintptr_t(XBUTTON1) << 16, 0, &result);
    pc::Message(test_window, WM_XBUTTONDOWN, uintptr_t(XBUTTON1) << 16, 0, &result);
    pc::PublishFrame(); assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 4);
    pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result);
    assert(!pc::LockOnSnapshot(presses, lock_epoch) && presses == 0);
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 0 && lock_epoch != previous_epoch);
    pc::SetMenu(pc::MenuSurface::Pause);
    pc::Message(test_window, WM_KEYDOWN, 'V', 0, &result); pc::PublishFrame();
    assert(!pc::LockOnSnapshot(presses, lock_epoch));
    pc::SetMenu(pc::MenuSurface::None); pc::PublishFrame();
    assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 0);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    assert(!pc::LockOnSnapshot(presses, lock_epoch));
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    pc::last_frame -= std::chrono::milliseconds(251);
    assert(!pc::LockOnSnapshot(presses, lock_epoch)); pc::PublishFrame();
    pc::pad_release[0] = true;
    pc::Message(test_window, WM_KEYDOWN, 'V', 0, &result); pc::PublishFrame();
    assert(!pc::LockOnSnapshot(presses, lock_epoch));
    pad = {}; pc::Pad(0, pad);
    assert(pc::LockOnSnapshot(presses, lock_epoch) && presses == 0);
    toml::table saved_lock; pc::Save(&saved_lock); pc::Load(&saved_lock);
    assert(pc::bindings[21].primary == 'V' && pc::bindings[21].alternate == VK_XBUTTON1);
    pc::bindings[21] = pc::kDefaults[21]; pc::Clear();
    }

    // Fire uses the existing right-trigger binding but publishes a logical held/press state.
    {
    bool held=false; uint64_t presses=0,epoch=0; uint32_t age=UINT32_MAX;
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    pc::SetMenu(pc::MenuSurface::None); pc::pad_release.fill(false);
    assert(pc::FireSnapshot(held,presses,epoch,age) && !held && presses==0);
    pc::Message(test_window, WM_LBUTTONDOWN, 0, 0, &result);
    assert(pc::FireSnapshot(held,presses,epoch,age) && !held && presses==0);
    pc::PublishFrame(); assert(pc::FireSnapshot(held,presses,epoch,age) && held && presses==1);
    pc::Message(test_window, WM_LBUTTONDOWN, 0, 0, &result);
    pc::PublishFrame(); assert(pc::FireSnapshot(held,presses,epoch,age) && held && presses==1);
    pc::Message(test_window, WM_LBUTTONUP, 0, 0, &result);
    pc::PublishFrame(); assert(pc::FireSnapshot(held,presses,epoch,age) && !held && presses==1);
    pc::Message(test_window, WM_LBUTTONDOWN, 0, 0, &result);
    pc::Message(test_window, WM_LBUTTONUP, 0, 0, &result);
    pc::PublishFrame(); assert(pc::FireSnapshot(held,presses,epoch,age) && held && presses==2);
    pc::PublishFrame(); assert(pc::FireSnapshot(held,presses,epoch,age) && !held && presses==2);
    pc::bindings[15]={'V',VK_XBUTTON1};
    pc::Message(test_window, WM_KEYDOWN, 'V', 0, &result);
    pc::Message(test_window, WM_XBUTTONDOWN, uintptr_t(XBUTTON1)<<16, 0, &result);
    pc::PublishFrame(); assert(pc::FireSnapshot(held,presses,epoch,age) && held && presses==3);
    pc::Message(test_window, WM_KEYUP, 'V', 0, &result);
    pc::Message(test_window, WM_XBUTTONUP, uintptr_t(XBUTTON1)<<16, 0, &result);
    pc::PublishFrame(); assert(pc::FireSnapshot(held,presses,epoch,age) && !held && presses==3);
    pc::fire_published_at -= std::chrono::milliseconds(501);
    assert(pc::FireSnapshot(held,presses,epoch,age) && !held && presses==3 && age>=501);
    pc::Message(test_window, WM_KEYDOWN, 'V', 0, &result);pc::PublishFrame();
    assert(pc::FireSnapshot(held,presses,epoch,age) && held && presses==4 && age<250);
    const auto previous_epoch=epoch;
    pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result);
    assert(!pc::FireSnapshot(held,presses,epoch,age) && !held && !presses && age==UINT32_MAX);
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    assert(pc::FireSnapshot(held,presses,epoch,age) && !held && !presses && epoch!=previous_epoch);
    pc::SetMenu(pc::MenuSurface::Pause); assert(!pc::FireSnapshot(held,presses,epoch,age));
    pc::SetMenu(pc::MenuSurface::None);
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result); assert(!pc::FireSnapshot(held,presses,epoch,age));
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result);
    pc::last_frame-=std::chrono::milliseconds(251); assert(!pc::FireSnapshot(held,presses,epoch,age));
    pc::PublishFrame();pc::pad_release[0]=true;assert(!pc::FireSnapshot(held,presses,epoch,age));
    pc::pad_release.fill(false);pc::bindings[15]=pc::kDefaults[15];pc::Clear();
    }

    // Gameplay actions share one published snapshot, without synthesizing conflicting Xbox preset buttons.
    {
    auto key = [&](unsigned code, bool down) {
        UINT message = down ? WM_KEYDOWN : WM_KEYUP;
        if (code == VK_LBUTTON) message = down ? WM_LBUTTONDOWN : WM_LBUTTONUP;
        if (code == VK_RBUTTON) message = down ? WM_RBUTTONDOWN : WM_RBUTTONUP;
        pc::Message(test_window, message, code, 0, &result);
    };
    auto reset = [&] {
        foreground = test_window; pc::captured = true; pc::overlay = false;
        pc::SetMenu(pc::MenuSurface::None); pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
        pc::pad_release.fill(false); pc::bindings = pc::kDefaults; pc::PublishFrame();
    };
    auto snapshot = [&](unsigned mask) {
        pc::GameplayActions actions, repeated;
        assert(pc::GameplayActionSnapshot(actions) && pc::GameplayActionSnapshot(repeated));
        assert(actions.jump == bool(mask & 1) && actions.crouch == bool(mask & 2) &&
               actions.block == bool(mask & 4) && actions.attack == bool(mask & 8) && actions.grab == bool(mask & 16) && actions.weapon == bool(mask & 32));
        assert(repeated.jump == actions.jump && repeated.crouch == actions.crouch &&
               repeated.block == actions.block && repeated.attack == actions.attack &&
               repeated.grab == actions.grab && repeated.weapon == actions.weapon && repeated.epoch == actions.epoch);
        return actions.epoch;
    };
    auto invalid = [&] {
        pc::GameplayActions actions{true, true, true, true, true, UINT64_MAX, true};
        assert(!pc::GameplayActionSnapshot(actions) && !actions.jump && !actions.crouch &&
               !actions.block && !actions.attack && !actions.grab && !actions.weapon && !actions.epoch);
    };
    assert(pc::kDefaults[8].primary == VK_SPACE && pc::kDefaults[9].primary == 'E' &&
           pc::kDefaults[12].primary == VK_CAPITAL && pc::kDefaults[13].primary == VK_CONTROL &&
           pc::kDefaults[14].primary == VK_RBUTTON &&
           pc::kDefaults[15].primary == VK_LBUTTON);
    for (const bool shoulder : {false, true}) {
        pc::shoulder_camera.store(shoulder);
        for (const auto action : {std::pair{8, 1u}, std::pair{13, 2u}, std::pair{14, 4u}, std::pair{15, 8u}, std::pair{9, 16u}, std::pair{12, 32u}}) {
            reset(); const auto binding = pc::bindings[action.first]; const auto epoch = snapshot(0);
            key(binding.primary, true); snapshot(0); pc::PublishFrame(); assert(snapshot(action.second) == epoch);
            for (int frame = 0; frame < 3; ++frame) {
                pc::PublishFrame(); snapshot(action.second);
                input::Pad neutral{}; pc::Pad(0, neutral);
                assert(neutral.analog[0] == 0 && neutral.analog[1] == 0 && neutral.analog[4] == 0 &&
                       neutral.analog[5] == 0 && neutral.analog[6] == 0 && neutral.analog[7] == 0);
                for (int port = 0; port < 4; ++port) {
                    input::Pad physical{}; physical.connected = true;
                    physical.analog[0] = 31; physical.analog[1] = 65; physical.analog[4] = 91; physical.analog[5] = 42;
                    physical.analog[6] = 73; physical.analog[7] = 129;
                    pc::Pad(port, physical);
                    assert(physical.analog[0] == 31 && physical.analog[1] == 65 && physical.analog[4] == 91 && physical.analog[5] == 42 &&
                           physical.analog[6] == 73 && physical.analog[7] == 129);
                }
            }
            key(binding.primary, false); snapshot(action.second); pc::PublishFrame(); snapshot(0);
            key(binding.primary, true); key(binding.primary, false); snapshot(0);
            pc::PublishFrame(); snapshot(action.second); pc::PublishFrame(); snapshot(0);
            pc::bindings[action.first] = {'V', 'Z'};
            toml::table custom; pc::Save(&custom); pc::Load(&custom);
            assert(pc::bindings[action.first].primary == 'V' && pc::bindings[action.first].alternate == 'Z');
            key(binding.primary, true); pc::PublishFrame(); snapshot(0); key(binding.primary, false);
            key('V', true); pc::PublishFrame(); snapshot(action.second);
            key('Z', true); key('V', false); pc::PublishFrame(); snapshot(action.second);
            key('Z', false); pc::PublishFrame(); snapshot(0);
            pc::bindings[action.first] = {0, 0}; key('V', true); pc::PublishFrame(); snapshot(0);
        }
    }
    reset(); pc::shoulder_camera.store(false);
    key(VK_CAPITAL, true); pc::PublishFrame(); snapshot(32);
    input::Pad black{}; pc::Pad(0, black); assert(black.analog[4] == 0);
    key(VK_CAPITAL, false); pc::PublishFrame();
    for (const unsigned code : {VK_SPACE, VK_CONTROL, VK_RBUTTON, VK_LBUTTON, VK_CAPITAL, 0x45}) key(code, true);
    pc::PublishFrame(); const auto epoch = snapshot(63);
    bool fire_held = false; uint64_t fire_presses = 0, fire_epoch = 0; uint32_t fire_age = 0;
    assert(pc::FireSnapshot(fire_held, fire_presses, fire_epoch, fire_age) && fire_held && fire_presses == 1 && fire_epoch == epoch);
    pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result); invalid();
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result); assert(snapshot(0) != epoch);
    foreground = nullptr; invalid(); foreground = test_window;
    pc::last_frame -= std::chrono::milliseconds(251); invalid(); pc::PublishFrame(); snapshot(0);
    pc::pad_release[0] = true; invalid(); pc::pad_release[0] = false;
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result); invalid();
    pc::Message(test_window, WM_KEYDOWN, VK_F1, 0, &result); snapshot(0);
    pc::OpenSettings(pc::SettingsPage::Controls); invalid();
    pc::Message(test_window, WM_KEYDOWN, VK_ESCAPE, 0, &result); invalid();
    input::Pad release{}; pc::Pad(0, release); snapshot(0);
    for (const auto surface : {pc::MenuSurface::Main, pc::MenuSurface::Pause, pc::MenuSurface::MainOptions,
                               pc::MenuSurface::PauseOptions, pc::MenuSurface::MainSubmenu, pc::MenuSurface::PauseSubmenu}) {
        pc::SetMenu(surface);
        for (const unsigned code : {VK_SPACE, VK_RBUTTON, VK_LBUTTON, VK_CAPITAL, 0x45}) key(code, true);
        pc::PublishFrame(); invalid();
        input::Pad menu_pad{}; pc::Pad(0, menu_pad);
        assert(menu_pad.analog[0] == 255 && menu_pad.analog[1] == 255 && menu_pad.analog[4] == 255 && menu_pad.analog[6] == 255 && menu_pad.analog[7] == 255);
        pc::SetMenu(pc::MenuSurface::None); snapshot(0);
    }
    reset();
    std::puts("PASS: logical PC actions, defaults/remaps, coherent held/tap/release, physical-pad parity, menu/focus/capture/stale guards and fire snapshot.");
    }

    // Native confirm arrives on the title thread before its next render publishes Options.
    foreground = test_window;
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    for (const auto surface : {pc::MenuSurface::MainOptions, pc::MenuSurface::PauseOptions}) {
        const auto root = surface == pc::MenuSurface::MainOptions ? pc::MenuSurface::Main : pc::MenuSurface::Pause;
        pc::SetMenu(root);
        pc::Message(test_window, WM_KEYDOWN, VK_SPACE, 0, &result);
        pc::PublishFrame();
        pc::OpenSettings(pc::SettingsPage::Cheats, surface);
        assert(pc::SettingsOpen() && pc::menu == surface && pc::page == pc::SettingsPage::Cheats);
        pc::SetMenu(surface); pc::SetMenu(surface);
        assert(pc::SettingsOpen());
        for (int port = 0; port < 4; ++port) {
            input::Pad held;
            held.connected = true; held.buttons = 0xffff; held.analog[0] = 255; held.lx = 30000;
            pc::Pad(port, held);
            assert(held.connected && !held.buttons && !held.analog[0] && !held.lx);
        }
        pc::Message(test_window, WM_KEYUP, VK_SPACE, 0, &result);
        pc::Message(test_window, WM_KEYDOWN, VK_F10, 0, &result);
        assert(!pc::SettingsOpen() && pc::menu == surface);
        pc::Message(test_window, WM_KEYDOWN, VK_ESCAPE, intptr_t(1) << 30, &result);
        pc::Message(test_window, WM_KEYUP, VK_ESCAPE, 0, &result);
        pc::PublishFrame();
        for (int port = 0; port < 4; ++port) {
            input::Pad held;
            held.connected = true; held.buttons = 0x20; held.analog[0] = 255; held.lx = 30000;
            pc::Pad(port, held);
            assert(!held.buttons && !held.analog[0] && !held.lx);
            input::Pad neutral; neutral.connected = true; pc::Pad(port, neutral);
            held.buttons = 0x20; pc::Pad(port, held); assert(held.buttons == 0x20);
        }
        pad = {}; pc::Pad(0, pad); assert(!pad.buttons && !pad.analog[0]);
        pc::Message(test_window, WM_KEYDOWN, VK_SPACE, 0, &result);
        pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.analog[0] == 255);
        pc::Message(test_window, WM_KEYUP, VK_SPACE, 0, &result);
        pc::OpenSettings(pc::SettingsPage::Controls, surface);
        pc::SetMenu(root); assert(!pc::SettingsOpen());
        pc::OpenSettings(pc::SettingsPage::Graphics, surface);
        pc::SetMenu(pc::MenuSurface::None); assert(!pc::SettingsOpen());
        pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(!pad.buttons && !pad.analog[0]);

        pc::OpenSettings(pc::SettingsPage::Controls, surface);
        pc::Message(test_window, WM_KEYDOWN, 'E', 0, &result);
        pc::Message(test_window, WM_KEYUP, 'E', 0, &result);
        assert(!pc::SettingsOpen() && pc::menu == surface);
        pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(!pad.analog[1]);
        const auto saved_confirm = pc::bindings[8];
        pc::bindings[8] = {VK_LBUTTON, 0};
        // The fallback without a native pointer owner still honors the saved binding.
        pad = {}; pc::Pad(0, pad);
        pc::Message(test_window, WM_LBUTTONDOWN, 0, 0, &result);
        pc::Message(test_window, WM_LBUTTONUP, 0, 0, &result);
        pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.analog[0] == 255);
        pc::bindings[8] = saved_confirm;
        pc::SetMenu(pc::MenuSurface::None);
    }

    constexpr uint32_t owner = 0x1000, descriptor = 0x2000;
    auto mouse = [&](UINT message, int x, int y) {
        pc::Message(test_window, message, 0, MAKELPARAM(WORD(x), WORD(y)), &result);
    };
    auto consume = [&](pc::MenuPointer& event) { return pc::ConsumeMenuPointer(owner, descriptor, 0, event); };
    pc::MenuPointer event;
    for (const auto surface : {pc::MenuSurface::Main, pc::MenuSurface::Pause, pc::MenuSurface::MainOptions,
                               pc::MenuSurface::PauseOptions, pc::MenuSurface::MainSubmenu, pc::MenuSurface::PauseSubmenu}) {
        pc::SetMenu(surface, owner, descriptor);
        mouse(WM_MOUSEMOVE, 160, 120);
        assert(consume(event) && event.moved && !event.select && !event.back && event.x == .25f && event.y == .25f);
        assert(!consume(event));
        mouse(WM_MOUSEMOVE, 160, 120);
        assert(!consume(event)); // Stationary hover cannot undo keyboard/controller selection.
        mouse(WM_LBUTTONDOWN, 320, 240);
        mouse(WM_MOUSEMOVE, 480, 360);
        pc::SetMenu(surface, owner, descriptor); // The same render snapshot keeps pending input.
        assert(consume(event) && event.select && event.moved && event.select_x == .5f && event.select_y == .5f &&
               event.x == .75f && event.y == .75f);
        mouse(WM_LBUTTONUP, 480, 360);
        assert(!consume(event));
        mouse(WM_RBUTTONDOWN, 320, 240);
        assert(consume(event) && event.back && !event.select);
        mouse(WM_RBUTTONUP, 320, 240); assert(!consume(event));
        for (const auto point : {std::pair{-1, 240}, std::pair{320, -1}, std::pair{640, 240}, std::pair{320, 480}}) {
            mouse(WM_MOUSEMOVE, point.first, point.second);
            mouse(WM_LBUTTONDOWN, point.first, point.second);
            mouse(WM_RBUTTONDOWN, point.first, point.second);
            assert(!consume(event));
        }
        pc::SetMenu(pc::MenuSurface::None);
    }
    pc::SetMenu(pc::MenuSurface::MainOptions, owner, descriptor);
    for (const auto dimensions : {std::pair{0, 480}, std::pair{640, 0}, std::pair{-1, 480}}) {
        client_rect.right = dimensions.first; client_rect.bottom = dimensions.second;
        mouse(WM_LBUTTONDOWN, 0, 0); assert(!consume(event));
    }
    client_rect = {0, 0, 640, 480}; client_rect_ok = false;
    mouse(WM_LBUTTONDOWN, 0, 0); assert(!consume(event)); client_rect_ok = true;
    mouse(WM_LBUTTONDOWN, 320, 240);
    assert(!pc::ConsumeMenuPointer(owner + 4, descriptor, 0, event));
    assert(!pc::ConsumeMenuPointer(owner, descriptor + 4, 0, event));
    assert(!pc::ConsumeMenuPointer(owner, descriptor, 4, event));
    assert(consume(event) && event.select); // A wrong consumer must not steal the valid owner's event.
    for (int field = 0; field < 3; ++field) {
        mouse(WM_LBUTTONDOWN, 320, 240);
        pc::SetMenu(pc::MenuSurface::MainOptions, owner + (field == 0 ? 4 : 0),
                    descriptor + (field == 1 ? 4 : 0), field == 2 ? 4 : 0);
        pc::MenuPointer changed;
        assert(!pc::ConsumeMenuPointer(pc::menu_owner, pc::menu_descriptor, pc::menu_modal, changed));
        pc::SetMenu(pc::MenuSurface::MainOptions, owner, descriptor); assert(!consume(event));
    }
    mouse(WM_LBUTTONDOWN, 320, 240);
    foreground = nullptr; pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result);
    mouse(WM_LBUTTONDOWN, 160, 120); assert(!consume(event));
    foreground = test_window; pc::Message(test_window, WM_SETFOCUS, 0, 0, &result); assert(!consume(event));
    mouse(WM_LBUTTONDOWN, 320, 240);
    pc::Message(test_window, WM_SIZE, 0, 0, &result); assert(!consume(event));
    mouse(WM_LBUTTONDOWN, 320, 240);
    pc::OpenSettings(pc::SettingsPage::Cheats, pc::MenuSurface::MainOptions, owner, descriptor);
    assert(!consume(event));
    pc::Message(test_window, WM_KEYDOWN, VK_ESCAPE, 0, &result);
    pc::Message(test_window, WM_KEYUP, VK_ESCAPE, 0, &result); assert(!consume(event));
    assert(pc::SettingsOpen()); // Escape is not menu Back.
    pc::Message(test_window, WM_KEYDOWN, VK_F10, 0, &result);
    const auto saved_a = pc::bindings[8], saved_b = pc::bindings[9];
    pc::bindings[8] = {VK_LBUTTON, 0}; pc::bindings[9] = {VK_RBUTTON, 0};
    pad = {}; pc::Pad(0, pad);
    mouse(WM_LBUTTONDOWN, 320, 240); mouse(WM_LBUTTONUP, 320, 240);
    mouse(WM_RBUTTONDOWN, 320, 240); mouse(WM_RBUTTONUP, 320, 240);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad);
    assert(!pad.analog[0] && !pad.analog[1]); // Native hit-testing owns these clicks exactly once.
    assert(consume(event) && event.select && event.back); assert(!consume(event));
    pc::SetMenu(pc::MenuSurface::None);
    mouse(WM_LBUTTONDOWN, 320, 240); mouse(WM_LBUTTONUP, 320, 240);
    pc::PublishFrame(); pad = {}; pc::Pad(0, pad); assert(pad.analog[0] == 0);
    pc::GameplayActions remapped_click;
    assert(pc::GameplayActionSnapshot(remapped_click) && remapped_click.jump);
    pc::bindings[8] = saved_a; pc::bindings[9] = saved_b;
    pc::SetMenu(pc::MenuSurface::MainOptions, owner, descriptor);
    mouse(WM_LBUTTONDOWN, 320, 240);
    pc::Message(test_window, WM_DESTROY, 0, 0, &result); assert(!consume(event));
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);
    pc::SetMenu(pc::MenuSurface::None);

    for (const auto surface : {pc::MenuSurface::MainSubmenu, pc::MenuSurface::PauseSubmenu}) {
        pc::SetMenu(surface, owner, descriptor, 0x3000);
        assert(pc::Message(test_window, WM_KEYDOWN, VK_F10, 0, &result));
        pc::Message(test_window, WM_KEYUP, VK_F10, 0, &result);
        assert(!pc::SettingsOpen() && pc::menu_modal == 0x3000);
        pc::OpenSettings(pc::SettingsPage::Cheats);
        assert(!pc::SettingsOpen() && pc::menu_modal == 0x3000);
        pc::SetMenu(surface, owner, descriptor, 0);
        pc::OpenSettings(pc::SettingsPage::Cheats); assert(pc::SettingsOpen());
        pc::Message(test_window, WM_KEYDOWN, VK_F10, 0, &result);
        pc::Message(test_window, WM_KEYUP, VK_F10, 0, &result);
        assert(!pc::SettingsOpen());
    }
    pc::SetMenu(pc::MenuSurface::None);

    // Input prompts track physical activity, not keyboard mappings or controller drift.
    pc::previous_pads = {}; pc::controller_prompts.store(false);
    input::Pad physical{}; physical.connected = true; physical.rx = 3000;
    pc::Pad(0, physical); assert(!pc::ControllerPrompts());
    physical = {}; physical.connected = true; physical.analog[0] = 255;
    pc::Pad(0, physical); assert(pc::ControllerPrompts());
    pc::Message(test_window, WM_KEYDOWN, 'Z', 0, &result);
    pc::Message(test_window, WM_KEYUP, 'Z', 0, &result);
    assert(!pc::ControllerPrompts());
    physical = {}; physical.connected = true; physical.analog[0] = 255;
    pc::Pad(0, physical); assert(!pc::ControllerPrompts()); // Held A does not steal keyboard focus.
    physical = {}; physical.connected = true; pc::Pad(0, physical);
    physical = {}; physical.connected = true; physical.analog[1] = 255;
    pc::Pad(0, physical); assert(pc::ControllerPrompts());
    mouse(WM_MOUSEMOVE, 123, 234); assert(!pc::ControllerPrompts());
    pc::previous_pads[2] = {}; pc::previous_pads[2].connected = true; pc::previous_pads[2].rx = 7900;
    physical = {}; physical.connected = true; physical.rx = 8100;
    pc::Pad(2, physical); assert(pc::ControllerPrompts());
    pc::SetMenu(pc::MenuSurface::MainOptions, owner, descriptor);
    mouse(WM_LBUTTONDOWN, 100, 100); assert(pc::pointer.select && !pc::ControllerPrompts());
    physical = {}; physical.connected = true; physical.buttons = 4;
    pc::Pad(3, physical); assert(pc::ControllerPrompts() && !pc::pointer.select && !pc::pointer.moved);
    mouse(WM_MOUSEMOVE, 123, 234); assert(!pc::ControllerPrompts());
    pc::Message(test_window, WM_KILLFOCUS, 0, 0, &result);
    physical = {}; physical.connected = true; physical.buttons = 1;
    pc::Pad(1, physical); assert(!pc::ControllerPrompts());
    pc::Message(test_window, WM_SETFOCUS, 0, 0, &result);

    pc::SetMenu(pc::MenuSurface::MainOptions, owner, descriptor);
    pc::controller_prompts.store(false);
    assert(pc::ReplaceMenuPrompt(owner, descriptor, 0, 0, 2, 3, 0.2f, 0.85f, 0.05f, 0.07f));
    assert(pc::prompts[0].code == 3);
    assert(!pc::ReplaceMenuPrompt(0, descriptor, 0, 0, 2, 3, 0.2f, 0.85f, 0.05f, 0.07f));
    assert(pc::ReplaceMenuPrompt(owner + 4, descriptor, 0, 0, 2, 3, 0.2f, 0.85f, 0.05f, 0.07f));
    pc::RenderMenuPrompts(owner); assert(!pc::prompts_rendered);
    pc::RenderMenuPrompts(owner + 4); assert(pc::prompts_rendered);
    auto first_present=pc::CaptureUi();
    assert(!pc::prompts_rendered); // Producer marker consumed at submission, not by the worker.
    pc::ClearMenuPrompts(); // Next simulation update starts while the previous frame is queued.
    assert(pc::ReplaceMenuPrompt(owner, descriptor, 0, 0, 2, 2, 0.6f, 0.85f, 0.05f, 0.07f));
    pc::RenderMenuPrompts(owner);
    auto second_present=pc::CaptureUi();
    auto absent_present=pc::CaptureUi(); // No native rendering cannot inherit the prior marker.
    pc::ClearMenuPrompts();
    first_present();assert(pc::presented_ui->rendered && pc::presented_ui->prompts[0].code==3);
    second_present();assert(pc::presented_ui->rendered && pc::presented_ui->prompts[0].code==2);
    absent_present();assert(!pc::presented_ui->rendered);
    pc::presented_ui.reset();
    assert(!pc::ReplaceMenuPrompt(owner, descriptor, 0, 0, 6, 3, 0.2f, 0.85f, 0.05f, 0.07f));
    assert(!pc::ReplaceMenuPrompt(owner, descriptor, 0, 0, 2, 3, 0.2f, 0.85f, -0.05f, 0.07f));
    pc::controller_prompts.store(true);
    assert(!pc::ReplaceMenuPrompt(owner, descriptor, 0, 0, 2, 3, 0.2f, 0.85f, 0.05f, 0.07f));
    pc::OpenSettings(pc::SettingsPage::Graphics, pc::MenuSurface::MainOptions, owner, descriptor);
    assert(pc::ReplaceMenuPrompt(owner, descriptor, 0, 0, 2, 3, 0.2f, 0.85f, 0.05f, 0.07f));
    pc::SetMenu(pc::MenuSurface::None);
    assert(!pc::SettingsOpen() && pc::prompts[0].code == 3);
    pc::ClearMenuPrompts();
    assert(!pc::prompts[0].code && !pc::prompt_owner && !pc::prompts_rendered);
    pc::controller_prompts.store(false);

    // Migrate only the old default crouch row when a dedicated Run binding is absent.
    {
    auto legacy = toml::parse("[pc_controls.bindings]\n13=[16,0]\n12=[17,0]\n");
    pc::Load(&legacy);
    assert(pc::bindings[13].primary == VK_CONTROL && pc::bindings[20].primary == VK_SHIFT);
    assert(pc::bindings[12].primary == VK_CAPITAL);
    auto legacy_partial = toml::parse("[pc_controls.bindings]\n13=[16,0]\n");
    pc::Load(&legacy_partial);
    assert(pc::bindings[12].primary == VK_CAPITAL && pc::bindings[13].primary == VK_CONTROL);
    auto previous_defaults = toml::parse("[pc_controls.bindings]\n12=[17,0]\n13=[20,0]\n20=[16,0]\n");
    pc::Load(&previous_defaults);
    assert(pc::bindings[12].primary == VK_CAPITAL && pc::bindings[13].primary == VK_CONTROL);
    toml::table migrated; pc::Save(&migrated); pc::Load(&migrated);
    assert(pc::bindings[12].primary == VK_CAPITAL && pc::bindings[13].primary == VK_CONTROL);
    for (const auto pair : {std::array{17, 90, 20, 0}, std::array{17, 0, 20, 90}, std::array{90, 0, 20, 0},
                           std::array{17, 0, 90, 0}, std::array{0, 0, 20, 0}, std::array{17, 0, 0, 0}}) {
        toml::table custom_pair{{"pc_controls", toml::table{{"bindings", toml::table{
            {"12", toml::array{pair[0], pair[1]}}, {"13", toml::array{pair[2], pair[3]}}}}}}};
        pc::Load(&custom_pair);
        assert(pc::bindings[12].primary == pair[0] && pc::bindings[12].alternate == pair[1] &&
               pc::bindings[13].primary == pair[2] && pc::bindings[13].alternate == pair[3]);
    }
    toml::table fresh; pc::Load(&fresh);
    assert(pc::bindings[12].primary == VK_CAPITAL && pc::bindings[13].primary == VK_CONTROL);
    auto customized = toml::parse("[pc_controls.bindings]\n13=[90,0]\n");
    pc::Load(&customized); assert(pc::bindings[13].primary == 'Z');
    auto explicit_run = toml::parse("[pc_controls.bindings]\n13=[16,0]\n20=[86,0]\n");
    pc::Load(&explicit_run);
    assert(pc::bindings[13].primary == VK_SHIFT && pc::bindings[20].primary == 'V');
    toml::table saved_run; pc::Save(&saved_run); pc::Load(&saved_run);
    assert(pc::bindings[20].primary == 'V' && pc::bindings[13].primary == VK_SHIFT);
    }
    auto t = toml::parse("[pc_controls]\nsensitivity = 999.0\ninvert_mouse_y = true\n[pc_controls.bindings]\n8 = [90, 0]\n9 = [121, 0]\n");
    auto& settings = app::Get();
    settings.width = 2560; settings.height = 1440; settings.render_percent = 75; settings.vsync = false;
    for (const uint32_t cap : {0u, 1u, 29u, 30u, 31u, 60u, 90u, 120u, 144u, 165u, 240u, UINT32_MAX}) {
        t.insert_or_assign("fps_cap", int64_t(cap));
        pc::Load(&t);
        assert(settings.fps_cap == (cap==0 || cap==60 || cap==90 || cap==120 || cap==144 || cap==165 || cap==240 ? cap : 60u));
        assert(settings.width == 2560 && settings.height == 1440 && settings.render_percent == 75 && !settings.vsync);
    }
    for (const char* value : {"-1", "\"120\"", "144.0", "true", "[]"}) {
        auto invalid = toml::parse(std::string("fps_cap = ") + value);
        pc::Load(&invalid); assert(settings.fps_cap == 60);
    }
    t.erase("fps_cap"); pc::Load(&t); assert(settings.fps_cap == 60);
    for (const uint32_t render : {0u, 1u, 24u, 25u, 75u, 200u, 201u, UINT32_MAX}) {
        settings.render_percent = render;
        pc::Load(&t);
        assert(settings.render_percent == std::clamp(render, 25u, 200u));
    }
    for (const uint32_t aniso : {0u, 1u, 2u, 3u, 4u, 8u, 16u, 17u, UINT32_MAX}) {
        settings.aniso = aniso;
        pc::Load(&t);
        assert(settings.aniso == std::min(aniso, 16u));
    }
    settings.render_percent = 75;
    settings.aniso = 0;
    assert(pc::GameplayFovScale() == 1.f);
    constexpr int64_t fov_values[] = {-1, 0, 79, 80, 100, 125, 126, INT64_MAX};
    for (const int64_t fov : fov_values) {
        t.insert_or_assign("gameplay_fov_percent", fov);
        pc::Load(&t);
        assert(pc::GameplayFovScale() == std::clamp(fov, int64_t(80), int64_t(125)) / 100.f);
    }
    t.insert_or_assign("gameplay_fov_percent", "invalid");
    pc::Load(&t);
    assert(pc::GameplayFovScale() == 1.f);
    t.erase("gameplay_fov_percent");
    pc::Load(&t);
    assert(pc::GameplayFovScale() == 1.f);
    assert(!pc::AlternateHeroesUnlocked());
    assert(!pc::ShoulderCameraEnabled() && !pc::PersistentPhysicsEnabled());
    for (const char* option : {"shoulder_camera", "persistent_physics"}) {
        for (bool enabled : {true, false}) {
            toml::table value{{option, enabled}}; pc::Load(&value);
            assert((std::string(option) == "shoulder_camera" ? pc::ShoulderCameraEnabled() : pc::PersistentPhysicsEnabled()) == enabled);
            toml::table saved; pc::Save(&saved); assert(saved[option].value<bool>() == enabled);
        }
        for (const char* invalid : {"1", "\"true\"", "[true]", "{}"}) {
            auto value = toml::parse(std::string(option) + " = " + invalid); pc::Load(&value);
            assert(!pc::ShoulderCameraEnabled() && !pc::PersistentPhysicsEnabled());
        }
    }
    pc::Load(&t);
    for (const bool enabled : {true, false}) {
        t.insert_or_assign("unlock_all_characters", enabled);
        pc::Load(&t);
        assert(pc::AlternateHeroesUnlocked() == enabled);
        toml::table cheats; pc::Save(&cheats);
        assert(cheats["unlock_all_characters"].value<bool>() == enabled);
    }
    for (const char* value : {"1", "\"true\"", "1.0", "[true]", "{}"}) {
        auto invalid = toml::parse(std::string("unlock_all_characters = ") + value);
        pc::Load(&invalid);
        if (pc::AlternateHeroesUnlocked()) {
            std::fprintf(stderr, "FAIL: non-boolean unlock_all_characters=%s enabled the cheat\n", value);
            return 1;
        }
    }
    t.erase("unlock_all_characters");
    pc::Load(&t);
    assert(!pc::AlternateHeroesUnlocked());
    toml::table roundtrip;
    pc::Save(&roundtrip);
    assert(roundtrip["pc_controls"]["sensitivity"].value_or(0.0f) == 10.0f);
    assert(pc::bindings[8].primary == 'Z' && pc::bindings[9].primary == pc::kDefaults[9].primary);
    app::directory = std::filesystem::current_path() / "analysis" / ("controls-test-" + std::to_string(GetCurrentProcessId()));
    if (!std::filesystem::create_directory(app::directory)) throw std::runtime_error("Unique fixture directory required");
    const auto path = app::directory / "settings.toml";
    { std::ofstream out(path); out << "unrelated = 42\n"; }
    pc::draft = app::Get();
    assert(pc::Persist());
    auto saved = toml::parse_file(path.string());
    assert(saved["unrelated"].value_or(0) == 42);
    assert(saved["fps_cap"].value_or(0) == 60);
    assert(saved["lens_flare"].value<bool>() == true);
    assert(pc::LensFlareEnabled());
    assert(saved["unlock_all_characters"].value<bool>() == false);
    pc::draft.fps_cap = 144;
    pc::draft.lens_flare = false;
    pc::draft.msaa_samples = 4;
    pc::draft.aniso = 16;
    pc::draft_fov_percent = 125;
    pc::unlock_all_characters.store(true);
    assert(pc::Persist());
    const auto graphics_saved = toml::parse_file(path.string());
    assert(graphics_saved["fps_cap"].value_or(0) == 144);
    assert(graphics_saved["msaa_samples"].value_or(0) == 4);
    assert(graphics_saved["lens_flare"].value<bool>() == false);
    assert(!pc::LensFlareEnabled() && !app::Get().lens_flare);
    assert(graphics_saved["anisotropic_filtering"].value_or(0) == 16);
    assert(graphics_saved["gameplay_fov_percent"].value_or(0) == 125);
    assert(graphics_saved["unlock_all_characters"].value<bool>() == true);
    assert(pc::AlternateHeroesUnlocked());
    assert(app::Get().fps_cap == 144); // Saved graphics settings apply immediately.
    assert(app::Get().msaa_samples == 4 && app::Get().aniso == 16);
    assert(pc::GameplayFovScale() == 1.25f);
    assert(saved["pc_controls"]["bindings"]["8"].as_array()->get(0)->value_or(0) == 'Z');
    HANDLE locked = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(locked != INVALID_HANDLE_VALUE);
    pc::sensitivity = 3;
    pc::draft.lens_flare = true;
    assert(!pc::Persist());
    assert(!pc::LensFlareEnabled() && !app::Get().lens_flare);
    CloseHandle(locked);
    assert(toml::parse_file(path.string())["pc_controls"]["sensitivity"].value_or(0.0f) == 10.0f);
    assert(pc::Persist());
    assert(pc::LensFlareEnabled() && app::Get().lens_flare);
    pc::page = pc::SettingsPage::Audio;
    pc::draft.sound_output = 2;
    assert(pc::Persist());
    assert(audio::requested_output.load()==2 && app::Get().sound_output==2);
    locked = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    assert(locked != INVALID_HANDLE_VALUE);
    pc::draft.sound_output = 0;
    assert(!pc::Persist() && audio::requested_output.load()==2 && app::Get().sound_output==2);
    CloseHandle(locked);
    assert(pc::Persist() && audio::requested_output.load()==0 && app::Get().sound_output==0);
    audio::RequestOutput(99);assert(audio::requested_output.load()==0);
    std::filesystem::remove(std::filesystem::path(path.wstring() + L".pc.tmp"));
    { std::ofstream out(path); out << "malformed ["; }
    assert(!pc::Persist());
    std::ifstream read(path); std::string contents((std::istreambuf_iterator<char>(read)), {});
    assert(contents == "malformed ["); read.close();
    std::filesystem::remove(path);
    std::filesystem::remove(app::directory);
}
