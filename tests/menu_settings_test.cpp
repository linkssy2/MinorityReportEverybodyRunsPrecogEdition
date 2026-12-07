#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <iostream>
#include <stdexcept>
#include <string>
#include <imgui.h>
#include <imgui_internal.h>
#include "core/gamepad_ui.h"
#include "app/app.h"
#include "core/log.h"
#include "cpu/x86_ops.h"

static HWND test_window = reinterpret_cast<HWND>(uintptr_t(1));
static HWND foreground = test_window;
static unsigned close_posts = 0;
static bool accept_close_post = true;
static RAWINPUT raw;
static HWND TestForeground() { return foreground; }
static BOOL TestClip(const RECT*) { return TRUE; }
static HCURSOR TestCursor(HCURSOR) { return nullptr; }
static BOOL TestIconic(HWND) { return FALSE; }
static BOOL TestRect(HWND, RECT* r) { *r = {0, 0, 1280, 960}; return TRUE; }
static int TestMap(HWND, HWND, POINT*, UINT) { return 0; }
static BOOL TestPost(HWND target, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_CLOSE) {
        assert(target == test_window && wp == 0 && lp == 0);
        ++close_posts;
        return accept_close_post ? TRUE : FALSE;
    }
    return TRUE;
}
static BOOL TestRegister(PCRAWINPUTDEVICE, UINT, UINT) { return TRUE; }
static UINT TestRaw(HRAWINPUT, UINT, LPVOID data, PUINT size, UINT) {
    assert(*size >= sizeof(raw));
    std::memcpy(data, &raw, sizeof(raw));
    *size = sizeof(raw);
    return sizeof(raw);
}
#define GetForegroundWindow TestForeground
#define ClipCursor TestClip
#define SetCursor TestCursor
#define IsIconic TestIconic
#define GetClientRect TestRect
#define MapWindowPoints TestMap
#define PostMessageW TestPost
#define RegisterRawInputDevices TestRegister
#define GetRawInputData TestRaw
#include "../src/common/pc_controls.cpp"
#include "../analysis/tutorial_strings.inc"
void MinorityGraphicsMenu(bool, bool) {}

namespace app {
float RenderAspect() { const auto size=ImGui::GetIO().DisplaySize; return size.x/size.y; }
static std::filesystem::path directory;
Settings& Get() { static Settings settings; return settings; }
void ApplyDisplay() {}
std::filesystem::path ExeDir() { return directory; }
const GameInfo kGame = {.settings = "settings.toml"};
}
namespace logx { void Write(Level, const char*, ...) {} }
namespace gpu { uint32_t MsaaSamples() { return 1; } }

static std::vector<uint8_t> native_guest(0x400000);
namespace mem { bool IsCommitted(uint32_t address) { return address >= 0x1000 && address < native_guest.size(); } }
void x86_icall(X86Context&, uint8_t*, uint32_t) { throw std::runtime_error("Unexpected native leaf in menu Back fixture"); }
void MinorityMenuSurface(X86Context&, uint8_t*);
bool MinorityPauseEscape(X86Context&, uint8_t*);
void MinorityStartupKey(X86Context&, uint8_t*);
void MinorityStoryIntroKey(X86Context&, uint8_t*);
void MinorityMenuExit(X86Context&, uint8_t*);
void MinorityMenuPointer(X86Context&, uint8_t*);
void MinorityPanelPointer(X86Context&, uint8_t*);
void MinorityDialogPointer(X86Context&, uint8_t*);
bool MinorityMenuPromptIcon(X86Context&, uint8_t*);
void MinorityMenuPromptRender(X86Context&, uint8_t*);

// Use the pinned ImGui's item hooks, not a replacement widget implementation.
struct Item { ImRect bounds, original_bounds, clip; std::string label; bool visible = false, disabled = false; ImGuiID seed = 0; float font_size = 0; };
static std::map<ImGuiID, Item> items;
void ImGuiTestEngineHook_ItemAdd(ImGuiContext* context, ImGuiID id, const ImRect& bounds, const ImGuiLastItemData*) {
    auto& item = items[id];
    item.font_size = context->FontSize;
    item.disabled = (context->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
    item.bounds = bounds;
    item.original_bounds = bounds;
    if (context->CurrentWindow) {
        item.clip = context->CurrentWindow->ClipRect;
        item.bounds.ClipWith(context->CurrentWindow->ClipRect);
        if (!context->CurrentWindow->IDStack.empty()) item.seed = context->CurrentWindow->IDStack.back();
    }
    item.visible = item.bounds.GetWidth() > 0 && item.bounds.GetHeight() > 0;
}
void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID id, const char* label, ImGuiItemStatusFlags) {
    items[id].label = label;
}
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {}
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID id) {
    const auto found = items.find(id);
    return found == items.end() ? "" : found->second.label.c_str();
}

static void Frame() {
    items.clear();
    pc::PrepareUi();
    ImGui::NewFrame();
    pc::Ui(60);
    ImGui::Render();
}

static std::string Canonical(std::string label) {
    if (label.starts_with("##")) label.erase(0, 2);
    label.resize(label.find("##") == std::string::npos ? label.size() : label.find("##"));
    for (auto& c : label) c = char(std::tolower(static_cast<unsigned char>(c)));
    return label;
}

static bool Matches(const Item& item, ImGuiID id, const char* label) {
    return Canonical(item.label) == Canonical(label) ||
           (item.label.empty() && (id == ImHashStr(label, 0, item.seed) ||
                                  id == ImHashStr((std::string("##") + label).c_str(), 0, item.seed)));
}

static bool Has(const char* label) {
    for (const auto& [id, item] : items)
        if (item.visible && Matches(item, id, label)) return true;
    return false;
}

static Item Find(const char* label) {
    for (const auto& [id, item] : items)
        if (item.visible && Matches(item, id, label)) return item;
    std::string visible;
    for (const auto& [id, item] : items) if (item.visible && !item.label.empty()) visible += " [" + item.label + "]";
    throw std::runtime_error(std::string("Visible ImGui item missing: ") + label + "; available:" + visible);
}

static bool Reveal(const char* label) {
    // Scroll the real child window with wheel events; never click a clipped item.
    for (int step = 0; step < 24; ++step) {
        if (Has(label)) return true;
        bool found = false;
        for (const auto& [id, item] : items) {
            if (!Matches(item, id, label)) continue;
            const auto point = item.clip.GetCenter();
            auto& io = ImGui::GetIO();
            const float wheel = item.original_bounds.Min.y < item.clip.Min.y ? 1.f : -1.f;
            io.AddMousePosEvent(point.x, point.y); Frame();
            io.AddMouseWheelEvent(0, wheel); Frame(); Frame();
            found = true;
            break;
        }
        if (!found) return false;
    }
    return Has(label);
}

static void Message(UINT message, WPARAM key, LPARAM extra = 0) {
    intptr_t result = 0;
    pc::Message(test_window, message, key, extra, &result);
}

static void Click(const char* label) {
    Reveal(label);
    const auto point = Find(label).bounds.GetCenter();
    auto& io = ImGui::GetIO();
    io.AddMousePosEvent(point.x, point.y); Frame();
    io.AddMouseButtonEvent(0, true); Message(WM_LBUTTONDOWN, 0); Frame();
    io.AddMouseButtonEvent(0, false); Message(WM_LBUTTONUP, 0); Frame();
    Frame(); Frame(); Frame(); // Let the intentional opening/rebind release guard finish.
}

static void BeginDrag(const char* label) {
    Reveal(label);
    const auto point = Find(label).bounds.GetCenter();
    auto& io = ImGui::GetIO();
    io.AddMousePosEvent(point.x, point.y); Frame();
    io.AddMouseButtonEvent(0, true); Message(WM_LBUTTONDOWN, 0); Frame();
}

static void EndDrag() {
    ImGui::GetIO().AddMouseButtonEvent(0, false); Message(WM_LBUTTONUP, 0); Frame(); Frame();
}

static void Key(UINT key, ImGuiKey imgui_key) {
    auto& io = ImGui::GetIO();
    io.AddKeyEvent(imgui_key, true); Message(WM_KEYDOWN, key); Frame();
    io.AddKeyEvent(imgui_key, false); Message(WM_KEYUP, key); Frame();
    Frame();
}

static void RightClick() {
    auto& io = ImGui::GetIO();
    io.AddMouseButtonEvent(1, true); Message(WM_RBUTTONDOWN, 0, MAKELPARAM(100, 100));
    io.AddMouseButtonEvent(1, false); Message(WM_RBUTTONUP, 0, MAKELPARAM(100, 100));
    pc::PublishFrame(); pc::PublishFrame(); pc::PublishFrame();
    Frame(); Frame(); Frame();
}

static void TypeSlider(const char* label, const char* value) {
    Reveal(label);
    const auto item = Find(label);
    auto& io = ImGui::GetIO();
    // The item rectangle includes its label: target the actual slider's left edge.
    io.AddMousePosEvent(item.bounds.Min.x + 25, item.bounds.GetCenter().y); Frame();
    io.AddKeyEvent(ImGuiMod_Ctrl, true); Frame();
    io.AddMouseButtonEvent(0, true); Message(WM_LBUTTONDOWN, 0); Frame();
    io.AddMouseButtonEvent(0, false); Message(WM_LBUTTONUP, 0); Frame();
    io.AddKeyEvent(ImGuiMod_Ctrl, false); Frame();
    if (!ImGui::TempInputIsActive(GImGui->ActiveId) || !GImGui->ActiveId)
        throw std::runtime_error("Slider did not enter typed-input mode");
    io.AddInputCharactersUTF8(value); Frame();
    Key(VK_RETURN, ImGuiKey_Enter);
}

static void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

static constexpr uint32_t native_owner = 0x1000, native_descriptor = 0x2000;
static void QuitDesktopChecks() {
    pc::SetMenu(pc::MenuSurface::Main, native_owner, native_descriptor);
    Require(pc::QuitToDesktop(native_owner, native_descriptor) && close_posts == 1,
            "Main-menu quit did not post an ordinary close message");
    accept_close_post = false;
    Require(!pc::QuitToDesktop(native_owner, native_descriptor) && close_posts == 2,
            "A failed close post was reported as successful");
    accept_close_post = true;
    Require(pc::QuitToDesktop(native_owner, native_descriptor) && close_posts == 3,
            "Quit could not recover after a failed post");
    Require(!pc::QuitToDesktop(native_owner + 4, native_descriptor) &&
            !pc::QuitToDesktop(native_owner, native_descriptor + 4), "Foreign menu owner accepted Quit");
    for (const auto surface : {pc::MenuSurface::None, pc::MenuSurface::Pause, pc::MenuSurface::MainOptions,
                               pc::MenuSurface::PauseOptions, pc::MenuSurface::MainSubmenu, pc::MenuSurface::Results}) {
        pc::SetMenu(surface, native_owner, native_descriptor);
        Require(!pc::QuitToDesktop(native_owner, native_descriptor), "Non-main menu accepted Quit");
    }
    pc::SetMenu(pc::MenuSurface::Main, native_owner, native_descriptor, 0x3000);
    Require(!pc::QuitToDesktop(native_owner, native_descriptor), "Modal accepted Quit");
    pc::SetMenu(pc::MenuSurface::Main, native_owner, native_descriptor);
    pc::focused = false; Require(!pc::QuitToDesktop(native_owner, native_descriptor), "Unfocused Quit accepted"); pc::focused = true;
    foreground = nullptr; Require(!pc::QuitToDesktop(native_owner, native_descriptor), "Background Quit accepted"); foreground = test_window;
    pc::window = nullptr; Require(!pc::QuitToDesktop(native_owner, native_descriptor), "Windowless Quit accepted"); pc::window = test_window;
    pc::rebind = 0; Require(!pc::QuitToDesktop(native_owner, native_descriptor), "Rebinding accepted Quit"); pc::rebind = -1;
    pc::overlay = true; Require(!pc::QuitToDesktop(native_owner, native_descriptor), "Host settings accepted Quit"); pc::overlay = false;
    Require(close_posts == 3, "An excluded Quit path still posted WM_CLOSE");
    pc::SetMenu(pc::MenuSurface::None);
    std::cout << "PASS: main-menu graceful close post, failure/retry and menu/modal/focus/owner/rebind isolation (window messaging stubbed)\n";
}
static void OpenNative(pc::SettingsPage page, pc::MenuSurface surface = pc::MenuSurface::MainOptions) {
    Require(!pc::SettingsOpen(), "Native Options request must start with the previous page closed");
    pc::OpenSettings(page, surface, native_owner, native_descriptor);
    Frame(); Frame(); Frame(); Frame();
    Require(pc::SettingsOpen() && pc::menu == surface && pc::menu_owner == native_owner &&
            pc::menu_descriptor == native_descriptor, "Native Options request lost its page or owner");
}

static bool ClosedUi() {
    // A game-styled pointer may draw foreground geometry while native menus own input.
    const auto* page = ImGui::FindWindowByName("Options settings");
    const auto* launcher = ImGui::FindWindowByName("Menu settings entries");
    return !pc::SettingsOpen() && (!page || !page->Active) && (!launcher || !launcher->Active) &&
           !Has("Controls") && !Has("Graphics") && !Has("Cheats") && !Has("Save settings");
}

static void Neutral(const input::Pad& pad) {
    Require(pad.buttons == 0 && pad.lx == 0 && pad.ly == 0 && pad.rx == 0 && pad.ry == 0,
            "Digital or stick input escaped the settings menu");
    for (auto button : pad.analog) Require(button == 0, "Analog button escaped the settings menu");
}

static input::Pad HeldPad() {
    input::Pad pad;
    pad.connected = true;
    pad.buttons = 0xFFFF;
    for (auto& button : pad.analog) button = 255;
    pad.lx = 30000; pad.ly = -20000; pad.rx = 16000; pad.ry = -32000;
    return pad;
}

static void MenuInputSourceChecks() {
    const auto back_binding = pc::bindings[9];
    for (const auto surface : {pc::MenuSurface::Main, pc::MenuSurface::Pause, pc::MenuSurface::MainSubmenu, pc::MenuSurface::PauseSubmenu}) {
        pc::SetMenu(surface, native_owner, native_descriptor);
        Message(WM_MOUSEMOVE, 0, MAKELPARAM(50, 60));
        Require(pc::mouse_prompts && !pc::ControllerPrompts(), "Mouse source not established");
        for (const auto ignored : {VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_SHIFT, VK_LSHIFT, VK_RSHIFT,
                                  VK_MENU, VK_LMENU, VK_RMENU, VK_CAPITAL, int('C'), int('F'), int('V'), int('Z')}) {
            Message(WM_SYSKEYDOWN, ignored); Message(WM_SYSKEYUP, ignored);
            Require(pc::mouse_prompts && !pc::ControllerPrompts(), "A gameplay-only or unbound key changed native menu mouse hints");
        }
        Message(WM_KEYDOWN, VK_DOWN); Message(WM_KEYUP, VK_DOWN);
        Require(!pc::mouse_prompts && !pc::ControllerPrompts(), "Keyboard navigation failed to change prompt source");
        input::Pad released; released.connected = true; pc::Pad(0, released);
        input::Pad physical; physical.connected = true; physical.analog[0] = 255; pc::Pad(0, physical);
        Require(pc::ControllerPrompts(), "Physical controller did not change prompt source");
        Message(WM_SYSKEYDOWN, VK_MENU); Message(WM_SYSKEYUP, VK_MENU);
        Require(pc::ControllerPrompts(), "Unbound Alt replaced controller prompts");
        Message(WM_KEYDOWN, VK_CONTROL); Message(WM_SYSKEYUP, VK_CONTROL);
        Require(pc::ControllerPrompts() && !pc::state.held[VK_CONTROL], "Gameplay-only Ctrl changed menu controller prompts or lost its system-key release");
        Message(WM_KEYDOWN, VK_DOWN); Message(WM_SYSKEYUP, VK_DOWN);
        Require(!pc::ControllerPrompts() && !pc::state.held[VK_DOWN], "System key release left keyboard navigation held");
        Message(WM_MOUSEMOVE, 0, MAKELPARAM(51, 60));
        pc::bindings[9] = {VK_MENU, 0};
        Message(WM_SYSKEYDOWN, VK_MENU); Message(WM_SYSKEYUP, VK_MENU);
        Require(!pc::mouse_prompts && !pc::ControllerPrompts() && !pc::state.held[VK_MENU], "Explicit Alt binding lost its keyboard source/release");
        pc::bindings[9] = back_binding;
        for (const int action : {0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 16, 17, 18, 19}) {
            const auto original = pc::bindings[action]; pc::bindings[action] = {0, VK_CONTROL};
            Message(WM_MOUSEMOVE, 0, MAKELPARAM(60 + action, 61));
            Message(WM_KEYDOWN, VK_CONTROL); Message(WM_SYSKEYUP, VK_CONTROL);
            Require(!pc::mouse_prompts && !pc::ControllerPrompts() && !pc::state.held[VK_CONTROL], "A remapped native menu action lost its keyboard source or key release");
            pc::bindings[action] = original;
        }
    }
    pc::SetMenu(pc::MenuSurface::None);
    Message(WM_MOUSEMOVE, 0, MAKELPARAM(77, 61));
    Message(WM_KEYDOWN, VK_CONTROL);
    Require(!pc::mouse_prompts && pc::state.held[VK_CONTROL], "Gameplay crouch stopped selecting keyboard input");
    Message(WM_SYSKEYUP, VK_CONTROL);
    Require(!pc::state.held[VK_CONTROL], "Gameplay crouch retained an Alt-modified release");
    std::cout << "PASS: context-appropriate keyboard menu source, gameplay-only/modifier exclusions, remapped native menu actions, controller switching and system-key releases\n";
}

static void NativeBackBridgeChecks() {
    constexpr uint32_t ui = 0x1000, page = 0x4000, panel = 0x5000, dialog = 0x6000, rows = 0x7000;
    auto write = [](uint32_t address, auto value) { std::memcpy(native_guest.data() + address, &value, sizeof(value)); };
    auto surface = [&] { X86Context ctx{}; ctx.ecx = 0x2000; MinorityMenuSurface(ctx, native_guest.data()); };
    auto tap = [&] {
        Message(WM_RBUTTONDOWN, 0, MAKELPARAM(100, 100));
        Message(WM_RBUTTONUP, 0, MAKELPARAM(100, 100));
        pc::PublishFrame(); pc::PublishFrame(); pc::PublishFrame();
        surface(); // Repeated presentation of the same owner must preserve the short click.
    };
    auto action = [&](unsigned kind, uint32_t incoming = UINT32_MAX) {
        X86Context ctx{}; ctx.esi = ctx.ebp = ui; ctx.ecx = dialog; ctx.eax = ctx.edx = incoming;
        if (kind == 0) MinorityMenuPointer(ctx, native_guest.data());
        else if (kind == 1) { ctx.eax = incoming - 2; MinorityPanelPointer(ctx, native_guest.data()); }
        else MinorityDialogPointer(ctx, native_guest.data());
        if (kind == 1) Require(ctx.eax == ctx.edx - 2, "Panel Back lost the native dispatch arithmetic");
        return kind == 1 ? ctx.edx : ctx.eax;
    };
    for (bool pause : {false, true}) for (unsigned kind = 0; kind < 3; ++kind) {
        std::fill(native_guest.begin(), native_guest.end(), 0);
        write(0x2df858, 0x2000u); write(0x2000, pause ? 3u : 1u); write(0x2008, 0x2100u);
        write(0x2010, 0x2200u); write(0x2018, 0x2300u); write(0x2100, 0x2896bcu);
        write(0x2200, 0x2896e4u); write(0x220c, 5u); write(0x2234, ui); write(0x2300, 0x289640u);
        write(0x2bce5c, UINT32_MAX); write(0x2ef7b4, 0x2400u); write(0x2400, ui);
        write(ui + 0x548, page); write(page, 0x28f724u); write(page + 8, pause ? 0x39u : 0x12u);
        write(ui + 0x574, uint8_t(1)); write(ui + 0x56c, kind == 1 ? 4u : 1u);
        write(ui + 0x4fc, dialog); write(ui + 0x53c, 0x2600u); write(ui + 0xaf4, 0x2700u);
        write(ui + 0x550, 4u); write(page + 0x2c, rows); write(page + 0x30, rows + 16);
        write(ui + 0xabc, panel); write(panel, 0x28f720u); write(panel + 8, pause ? 0x3cu : 0x19u);
        write(ui + 0xac0, 4u); write(dialog, 0x28f988u); write(dialog + 4, uint8_t(kind == 2));
        write(dialog + 0x2c, rows); write(dialog + 0x30, rows + 16);
        surface(); Require(pc::menu != pc::MenuSurface::None, "Native Back route was not published");
        const auto memory = native_guest;
        tap(); Require(action(kind) == 7 && native_guest == memory, "Host short right-click failed to reach the native Back consumer");
        Require(action(kind) == UINT32_MAX, "One right-click backed out twice");
        tap(); Require(action(kind, 4) == 4 && action(kind) == UINT32_MAX, "Mouse Back displaced or replayed after a native action");
        tap(); pc::SetMenu(pc::menu, ui, page, 0x8000);
        Require(action(kind) == UINT32_MAX, "Old Back crossed a modal-owner change");
        surface(); tap(); Message(WM_KILLFOCUS, 0);
        Require(action(kind) == UINT32_MAX, "Old Back survived focus loss");
        Message(WM_SETFOCUS, 0); surface();
        const auto saved = pc::bindings[9]; pc::bindings[9] = {VK_RBUTTON, 0};
        tap(); Require(action(kind) == 7, "Native Back depended on the gameplay binding");
        pc::bindings[9] = saved;
    }
    write(0x2000, 1u); write(ui + 0x56c, 4u); write(dialog + 4, uint8_t(0));
    write(page + 8, 0x1bu); write(panel + 8, 0x1fu); write(panel + 0x18, 4u); write(panel + 0x1c, 1u);
    write(ui + 0xac0, 11u); write(ui + 0x114, 0x18000u); write(0x18000, 0x28f8c8u);
    write(0x18004, uint8_t(1)); write(0x18008, .18f); write(0x1800c, .42f); write(0x18010, .41f); write(0x18014, .26f);
    write(0x2bdd04, 640.f); write(0x2bdd08, 480.f);
    surface();
    for (uint32_t selected : {0u, 5u, 10u}) {
        write(ui + 0xac4, selected);
        const auto memory = native_guest;
        Message(WM_LBUTTONDOWN, 0, MAKELPARAM(640, 451));
        Message(WM_LBUTTONUP, 0, MAKELPARAM(640, 451));
        pc::PublishFrame(); pc::PublishFrame(); pc::PublishFrame(); surface();
        Require(std::none_of(pc::state.held.begin(), pc::state.held.end(), [](bool held) { return held; }), "Character click fixture unexpectedly held a keyboard modifier");
        Require(action(1) == 6 && native_guest == memory, "Host character portrait click failed to reach native selection");
        Require(action(1) == UINT32_MAX, "One character click applied twice");
    }
    write(0x2000, 3u); write(page + 8, 0x33u); write(panel + 0x18, 5u); write(ui + 0xac0, 4u);
    auto widget = [&](uint32_t pointer_offset, uint32_t address, float x, float y, float width, float height) {
        write(ui + pointer_offset, address); write(address, 0x28f8c8u); write(address + 4, uint8_t(1));
        write(address + 8, width); write(address + 12, height); write(address + 16, x); write(address + 20, y);
    };
    widget(0x4b8, 0x14000, .2f, .7f, -.05f, .075f); widget(0x4bc, 0x14100, .8f, .7f, .05f, .075f);
    for (uint32_t i = 0; i < 3; ++i) widget(0x108 + i * 4, 0x16000 + i * 256, .2f + i * .25f, .35f, .1f, .1f);
    auto click = [&](int x, int y) {
        Message(WM_LBUTTONDOWN, 0, MAKELPARAM(x, y)); Message(WM_LBUTTONUP, 0, MAKELPARAM(x, y));
        pc::PublishFrame(); pc::PublishFrame(); pc::PublishFrame(); surface();
    };
    const std::array<std::array<int, 3>, 5> store_hits{{{230, 691, 8}, {1049, 691, 10},
        {320, 384, 8}, {640, 384, 6}, {960, 384, 10}}};
    for (uint32_t id : {0x34u, 0x35u, 0x36u, 0x37u}) {
        write(panel + 8, id); write(ui + 0xac0, 4u);
        for (uint32_t selected : {0u, 2u, 3u}) {
            write(ui + 0xac4, selected); surface();
            for (const auto& hit : store_hits) {
                const auto memory = native_guest; click(hit[0], hit[1]);
                Require(action(1) == uint32_t(hit[2]) && native_guest == memory, "Host shop click did not preserve native Browse/Buy actions");
                Require(action(1) == UINT32_MAX, "One shop click dispatched twice");
            }
        }
        write(ui + 0xac0, 1u); write(ui + 0xac4, 0u);
        for (const auto& hit : store_hits) {
            click(hit[0], hit[1]);
            Require(action(1) == (hit[2] == 6 ? 6u : UINT32_MAX), "One-item shop allowed browsing or lost Buy");
        }
        write(ui + 0xac0, 4u); click(640, 384);
        Require(action(1, 9) == 9 && action(1) == UINT32_MAX, "Shop pointer displaced or replayed after native input");
        write(dialog + 4, uint8_t(1)); surface(); click(640, 384);
        Require(action(1) == UINT32_MAX, "Shop click passed through an active confirmation");
        pc::MenuPointer confirmation;
        Require(pc::ConsumeMenuPointer(ui, page, dialog, confirmation) && confirmation.select, "Shop panel stole its confirmation's click");
        write(dialog + 4, uint8_t(0)); surface();
    }
    pc::SetMenu(pc::MenuSurface::None);
    std::cout << "PASS: production host event to native Back, character selection and all four shop carousels; three publications, one-shot Browse/Buy, one-item shops, native priority and modal/focus ownership\n";
}

static void StartupKeyChecks() {
    auto write = [](uint32_t at, auto value) { std::memcpy(native_guest.data()+at, &value, sizeof(value)); };
    std::fill(native_guest.begin(), native_guest.end(), 0);
    write(0x2df858, 0x2000u); write(0x2000, 0u); write(0x2004, 0x2100u); write(0x2100, 0x289694u);
    write(0x2ef868, 0x2200u); write(0x2204, 5.f);
    pc::SetMenu(pc::MenuSurface::None); pc::Clear();
    for (uint32_t stage : {2u,3u,4u,6u,8u}) for (unsigned key : {0x20u,0x0du,0x1bu,0x57u,0x11u,0x70u,0x79u,0x5au}) {
        write(0x2bcfdc, stage); write(0x2200, 0.f);
        X86Context ctx{}; ctx.ebp = UINT32_MAX; ctx.esp=0x28000;
        MinorityStartupKey(ctx,native_guest.data());
        Message(WM_KEYDOWN,key); Message(WM_KEYUP,key);
        pc::PublishFrame(); input::Pad pad{}; pc::pad_release.fill(false); pc::Pad(0,pad);
        Require(!pad.buttons && !pad.analog[0] && !pad.lx && !pad.ly, "Intro skip leaked into guest controls");
        auto expected=ctx; if(stage==3 || stage==4) expected.ebp=6;
        MinorityStartupKey(ctx,native_guest.data());
        Require(std::memcmp(&ctx,&expected,sizeof(ctx))==0,"Startup skip changed unrelated CPU state");
        float elapsed=0; std::memcpy(&elapsed,native_guest.data()+0x2200,4);
        Require(elapsed==((stage==3 || stage==4)?0.f:5.f),"Startup card did not use its native completion timer");
        ctx.ebp=UINT32_MAX; write(0x2200,0.f);
        Message(WM_KEYDOWN,key,intptr_t(1)<<30); MinorityStartupKey(ctx,native_guest.data());
        std::memcpy(&elapsed,native_guest.data()+0x2200,4);
        Require(ctx.ebp==UINT32_MAX && elapsed==0,"Held intro key skipped twice");
    }
    Message(WM_KEYDOWN,'Z'); Message(WM_KILLFOCUS,0); Message(WM_SETFOCUS,0);
    X86Context ctx{};ctx.ebp=UINT32_MAX;write(0x2bcfdc,3u);MinorityStartupKey(ctx,native_guest.data());
    Require(ctx.ebp==UINT32_MAX,"Focus loss retained intro skip");
    write(0x2000,1u);MinorityStartupKey(ctx,native_guest.data());
    Require(!pc::startup_active,"Main menu retained intro capture");
    write(0x2000,0u);write(0x2bcfdc,10u);MinorityStartupKey(ctx,native_guest.data());
    Require(!pc::startup_active,"Completed startup retained intro capture");
    // Original frontend entry 1C3833 stores EBX=0 after starting intro.xmv.
    write(0x2000,1u);write(0x2008,0x2100u);write(0x2100,0x2896bcu);write(0x2bce5c,0u);
    for(unsigned key : {0x20u,0x0du,0x1bu,0x57u,0x11u,0x70u,0x79u,0x5au}){
        X86Context story{};story.esi=UINT32_MAX;story.ecx=0x2000;
        MinorityStoryIntroKey(story,native_guest.data());
        Message(WM_KEYDOWN,key);Message(WM_KEYUP,key);
        MinorityMenuSurface(story,native_guest.data()); // Render must not discard the pending movie key.
        auto expected=story;expected.esi=6;
        MinorityStoryIntroKey(story,native_guest.data());
        Require(std::memcmp(&story,&expected,sizeof(story))==0,"Story intro did not receive native skip action");
        story.esi=UINT32_MAX;Message(WM_KEYDOWN,key,intptr_t(1)<<30);
        MinorityStoryIntroKey(story,native_guest.data());Require(story.esi==UINT32_MAX,"Story repeat skipped twice");
    }
    for(uint32_t phase : {0u,3u,4u}) for(UINT message : {WM_LBUTTONDOWN,WM_RBUTTONDOWN}) {
        write(0x2bce5c,phase);ctx.esi=UINT32_MAX;ctx.ecx=0x2000;
        MinorityStoryIntroKey(ctx,native_guest.data());
        Message(message,0);Message(message==WM_LBUTTONDOWN?WM_LBUTTONUP:WM_RBUTTONUP,0);
        MinorityMenuSurface(ctx,native_guest.data());
        MinorityStoryIntroKey(ctx,native_guest.data());
        Require(ctx.esi==6,"Frontend movie mouse exit did not reach native stop");
    }
    for(uint32_t phase : {UINT32_MAX,1u,2u,5u}){
        write(0x2bce5c,phase);MinorityStoryIntroKey(ctx,native_guest.data());
        Require(!pc::startup_active,"Non-intro frontend captured startup input");
    }
    pc::Clear();
    std::cout<<"PASS: production any-key startup and story intro, native skip action, render interleave, CPU preservation, repeat/focus/main-menu isolation; no game launch\n";
}

static void NativeFooterPresentationChecks() {
    constexpr uint32_t ui = 0x1000, root_page = 0x4000, options = 0x4100, panel = 0x5000, dialog = 0x6000;
    auto write = [](uint32_t address, auto value) { std::memcpy(native_guest.data() + address, &value, sizeof(value)); };
    std::fill(native_guest.begin(), native_guest.end(), 0);
    write(0x2df858, 0x2000u); write(0x2000, 1u); write(0x2008, 0x2100u); write(0x2100, 0x2896bcu);
    write(0x2bce5c, UINT32_MAX); write(0x2ef7b4, 0x2400u); write(0x2400, ui);
    write(ui + 0x574, uint8_t(1)); write(ui + 0x548, root_page); write(root_page, 0x28f724u); write(root_page + 8, 2u);
    write(options, 0x28f724u); write(options + 8, 0x12u); write(ui + 0x56c, 1u);
    write(ui + 0x4fc, dialog); write(ui + 0x53c, 0x2600u); write(ui + 0xaf4, 0x2700u);
    write(panel, 0x28f720u); write(panel + 8, 0x19u); write(ui + 0xc4, 2u);
    auto surface = [&] { X86Context ctx{}; ctx.ecx = 0x2000; MinorityMenuSurface(ctx, native_guest.data()); };
    auto emit = [&](bool replaced) {
        const auto input_surface = pc::menu;
        const auto owner = pc::menu_owner, descriptor = pc::menu_descriptor, modal = pc::menu_modal;
        for (uint32_t slot = 0; slot < 2; ++slot) {
            write(ui + 0x9c + slot * 8, 3u - slot); write(ui + 0xa0 + slot * 8, 0x18000u + slot * 256);
            X86Context ctx{}; ctx.ebp = ui; ctx.edi = slot; ctx.esi = ui + 0xa0 + slot * 8; ctx.eax = 3u - slot; ctx.esp = 0x28000;
            const float height = .04f; std::memcpy(&ctx.ebx, &height, 4);
            write(ctx.esp + 0x14, .3f + slot * .3f); write(ctx.esp + 0x18, .045f);
            Require(MinorityMenuPromptIcon(ctx, native_guest.data()) == replaced, "Native footer replacement disagreed with the current draw before input-owner publication");
        }
        Require(pc::menu == input_surface && pc::menu_owner == owner && pc::menu_descriptor == descriptor && pc::menu_modal == modal,
                "Footer presentation changed the native pointer/input owner");
    };
    auto draw = [&](bool expected, bool native_render = true) {
        if (native_render) { X86Context ctx{}; ctx.ecx = ui; MinorityMenuPromptRender(ctx, native_guest.data()); }
        Frame();
        const auto& vertices = ImGui::GetForegroundDrawList()->VtxBuffer;
        unsigned footer_vertices=0, title_vertices=0;
        for (const auto& vertex : vertices) {
            const float y=vertex.pos.y/ImGui::GetIO().DisplaySize.y;
            if(y>=.85f && y<.90f) ++footer_vertices;
            else {
                Require(y>=.201f && y<=.243f,"Edition subtitle overlaps logo or first menu row");
                Require(vertex.col==IM_COL32(170,205,255,255) || vertex.col==IM_COL32(60,90,210,255),
                        "Edition subtitle lost its blue gradient");
                ++title_vertices;
            }
        }
        Require((footer_vertices!=0)==expected,"Submitted native footer did not match its PC presentation batch");
        Require(title_vertices==0 || (title_vertices==4 && pc::menu==pc::MenuSurface::Main && native_render),
                "Edition subtitle escaped its rendered main-menu scope");
        Frame(); Require(ImGui::GetForegroundDrawList()->VtxBuffer.empty(), "Footer from the prior presentation survived without a new native draw");
    };
    pc::SetMenu(pc::MenuSurface::None);
    Message(WM_MOUSEMOVE, 0, MAKELPARAM(91, 81));
    ImGui::GetIO().AddMousePosEvent(-10, -10); Frame();
    surface();
    // Original menu updates enqueue the footer before A1560 publishes the settled input owner.
    write(ui + 0x548, options); emit(true); surface(); draw(true);
    write(ui + 0x56c, 4u); write(ui + 0xabc, panel); emit(true); surface(); draw(true);
    write(ui + 0x56c, 1u); emit(true); surface(); draw(true);
    write(ui + 0x548, root_page); emit(true); surface(); draw(true);
    draw(true); // A second native render can reuse the unchanged footer layout.
    draw(false, false); // Cached geometry alone never authorizes a presentation.
    write(root_page + 8, 0x1bu);
    for (uint32_t transition : {0u, 3u, 5u}) {
        write(ui + 0x56c, transition); emit(true); surface();
        Require(pc::menu == pc::MenuSurface::None, "Transient footer activated pointer input");
        draw(true);
    }
    write(ui + 0x56c, 1u); write(dialog + 4, uint8_t(1)); emit(true); surface(); draw(true);
    write(dialog + 4, uint8_t(0)); emit(true); surface(); draw(true);
    write(0x2704, uint8_t(1)); emit(false); surface(); draw(false); // Unsupported top modal must still reject.
    write(0x2704, uint8_t(0)); surface();
    // Pause enter invokes its first update while the gameplay flow is still state3.
    write(0x2000, 3u); write(0x2010, 0x2200u); write(0x2200, 0x2896e4u);
    write(0x220c, 3u); write(0x2234, ui); write(0x2018, 0x2300u); write(0x2300, 0x289640u);
    write(root_page + 8, 0x31u); write(ui + 0x548, root_page);
    emit(true); write(0x220c, 5u); surface(); emit(true); draw(true);
    const auto before_source = pc::mouse_prompts;
    Message(WM_KEYDOWN, VK_ESCAPE); Message(WM_KEYUP, VK_ESCAPE);
    Require(pc::mouse_prompts == before_source, "Escape changed the prompt device");
    pc::PublishFrame(); input::Pad escape_pad{}; pc::pad_release.fill(false); pc::Pad(0, escape_pad);
    Require(!escape_pad.buttons && !escape_pad.analog[0], "Paused Escape leaked Start/Select");
    X86Context resume{}; resume.edi = ui; resume.esp = 0x28000;
    Require(MinorityPauseEscape(resume, native_guest.data()) && resume.esp == 0x28018, "Escape did not enter native resume with balanced outgoing arguments");
    Require(!MinorityPauseEscape(resume, native_guest.data()), "Escape resumed twice");
    write(0x2000, 1u); write(root_page + 8, 2u); surface();
    // A device change after native enqueue cannot undo which geometry was already kept/omitted.
    input::Pad neutral; neutral.connected = true; pc::Pad(0, neutral);
    emit(true);
    input::Pad physical; physical.connected = true; physical.analog[0] = 255; pc::Pad(0, physical);
    Require(pc::ControllerPrompts(), "Controller edge missing from footer source-order fixture");
    draw(true);
    emit(false); Message(WM_MOUSEMOVE, 0, MAKELPARAM(92, 81)); draw(false);
    emit(true); draw(true);
    emit(true); draw(false, false); // A queued footer whose native pool was not rendered must not leak into presentation.
    emit(true);
    X86Context wrong_owner{}; wrong_owner.ecx = ui + 4; MinorityMenuPromptRender(wrong_owner, native_guest.data());
    draw(false, false);
    emit(true); draw(true); // A fresh matching native render recovers after both exclusions.
    emit(true); Message(WM_KILLFOCUS, 0); draw(false);
    Message(WM_SETFOCUS, 0); surface(); emit(true); draw(true);
    emit(true); Message(WM_DESTROY, 0); draw(false);
    Message(WM_SETFOCUS, 0); surface();
    emit(true);
    X86Context exit_context{}; MinorityMenuExit(exit_context, native_guest.data());
    Require(pc::menu == pc::MenuSurface::None, "Explicit menu exit retained pointer ownership");
    draw(false);
    pc::SetMenu(pc::MenuSurface::None);
    std::cout << "PASS: native footer enqueue precedes root/options/panel/modal and transient input-owner publication; matching actual render, per-presentation lifetime, same-frame input-source ordering, focus/destroy and explicit menu-exit clearing\n";
}

static void PromptChecks() {
    pc::SetMenu(pc::MenuSurface::None);
    pc::controller_prompts = false;
    ImGui::GetIO().AddMousePosEvent(-10, -10);
    Frame();
    for (bool shoulder : {false, true}) {
        pc::shoulder_camera = shoulder;
        for (const auto& item : instruction_cases) for (uint32_t strong : {10u, 11u}) {
            std::string text;
            Require(pc::instruction::Identify(item.text) == item.kind && pc::FormatInstruction(item.text, strong, text), "Known instruction not formatted");
            Require(!text.empty() && text.size() < 256, "Instruction lost bounded text");
            using K = pc::instruction::Kind;
            if (item.kind == K::Quick) Require(text.find("LMB") != std::string::npos, "Quick attack label did not use semantic mouse binding");
            if (item.kind == K::Block) Require(text.find("RMB") != std::string::npos, "Block label incorrect");
            if (item.kind == K::Strong || item.kind == K::ComboQuick || item.kind == K::ComboGrab)
                Require(text.find("V") != std::string::npos, "Strong instruction ignored dedicated Kick");
            if (item.kind == K::SwitchWeapon)
                Require(text.find("Wheel up: next weapon") != std::string::npos && text.find("Wheel down: previous weapon") != std::string::npos,
                        "Weapon cycling instructions ignored dedicated wheel bindings");
            if (item.kind == K::Activate) Require(text.find("E") != std::string::npos, "Grab/activate label incorrect");
            if (item.kind == K::Weapon) {
                Require(text.find("Caps Lock") != std::string::npos && text.find("LMB") != std::string::npos, "Weapon used physical trigger aliases");
                Require((text.find("Hold RMB to aim and zoom") != std::string::npos)==shoulder,"Weapon aim instruction ignored shoulder mode");
            }
            if (item.kind == K::Weapon || item.kind == K::FireTraining)
                Require((text.find("R: reload.") != std::string::npos)==shoulder,"Reload instruction ignored shoulder mode");
            if (item.kind == K::Look) Require(text.find(shoulder ? "switch shoulders" : "recenter") != std::string::npos, "Camera instruction ignored mode");
            if (item.kind == K::Target) Require(text.find(shoulder ? "MMB" : "F") != std::string::npos, "Target instruction ignored mode");
        }
    }
    std::string text;
    for(const auto& item:instruction_cases)if(item.kind==pc::instruction::Kind::Weapon){
        pc::shoulder_camera=true;pc::bindings[14]={0,VK_F2};
        Require(pc::FormatInstruction(item.text,10,text)&&text.find("Hold F2 to aim and zoom")!=std::string::npos,"Aim instruction ignored alternate remap");
        pc::bindings[14]={};Require(pc::FormatInstruction(item.text,10,text)&&text.find("Hold Unbound to aim and zoom")!=std::string::npos,"Aim instruction guessed an unbound key");
    }
    pc::bindings[14]=pc::kDefaults[14];
    for(const auto& item:instruction_cases)if(item.kind==pc::instruction::Kind::Weapon || item.kind==pc::instruction::Kind::FireTraining){
        pc::bindings[10]={0,VK_F2};
        Require(pc::FormatInstruction(item.text,10,text)&&text.find("F2: reload.")!=std::string::npos,"Reload instruction ignored alternate remap");
        pc::bindings[10]={};
        Require(pc::FormatInstruction(item.text,10,text)&&text.find("Unbound: reload.")!=std::string::npos,"Reload instruction guessed an unbound key");
    }
    pc::bindings[10]=pc::kDefaults[10];
    Require(!pc::FormatInstruction("Unknown A/B/X tutorial", 10, text), "Unknown prose was rewritten");
    for (const auto& item : instruction_cases) if (item.kind == pc::instruction::Kind::Strong) {
        Require(!pc::FormatInstruction(item.text, UINT32_MAX, text), "Unknown native strong preset guessed a binding");
        pc::bindings[22] = {0, VK_F2};
        Require(pc::FormatInstruction(item.text, 10, text) && text.find("F2") != std::string::npos, "Alternate remapped strong action ignored");
        pc::bindings[22] = {};
        Require(pc::FormatInstruction(item.text, 10, text) && text.find("Unbound") != std::string::npos, "Unbound action mislabeled");
    }
    pc::bindings = pc::kDefaults; pc::shoulder_camera = false;
    const auto queue = [] { return pc::QueueInputPrompt(15, .2f, .3f, .08f, .07f, 175); };
    Require(queue(), "Native icon replacement not queued"); Frame();
    Require(ImGui::GetDrawData()->TotalVtxCount > 0 && pc::input_prompts.empty(), "Native-font prompt not drawn or queue not cleared");
    Frame(); Require(ImGui::GetDrawData()->TotalVtxCount == 0, "Prompt leaked into next presentation");
    Require(queue(), "Prompt not queued before controller input");
    input::Pad physical; physical.connected = true; physical.analog[0] = 255; pc::Pad(0, physical);
    Require(pc::ControllerPrompts() && !queue(), "Physical controller did not retain native glyphs");
    Require(!pc::FormatInstruction(instruction_cases[0].text, 10, text), "Controller tutorial did not retain original text");
    // Original pad_xbox.cfg logical6/logical2 for Config1..4, pinned by the native input fixture.
    const uint32_t gun_buttons[4][2] = {{7,3},{7,2},{4,7},{4,7}};
    const char* gun_labels[4] = {"RT: ready / holster. A: fire. X: reload.",
        "RT: ready / holster. B: fire. X: reload.", "LT: ready / holster. RT: fire. X: reload.",
        "LT: ready / holster. RT: fire. X: reload."};
    for (const auto& item : instruction_cases) {
        const bool gun = item.kind == pc::instruction::Kind::Weapon || item.kind == pc::instruction::Kind::FireTraining;
        pc::shoulder_camera = true;
        for (unsigned preset = 0; preset < 4; ++preset) {
            const bool replaced = pc::FormatInstruction(item.text,10,text,gun_buttons[preset][0],gun_buttons[preset][1]);
            Require(replaced == gun, "Controller rewrite escaped the two shoulder gun instruction families");
            if (gun) Require(text.find(gun_labels[preset]) == 0 && text.size() < 256,
                             "Controller gun instruction disagrees with the original preset");
        }
        if (gun) {
            Require(!pc::FormatInstruction(item.text,10,text) && !pc::FormatInstruction(item.text,10,text,7,1),
                    "Unknown controller mapping guessed a weapon binding");
            pc::focused=false;Require(!pc::FormatInstruction(item.text,10,text,7,3),"Unfocused controller tutorial replaced original");pc::focused=true;
            pc::overlay=true;Require(!pc::FormatInstruction(item.text,10,text,7,3),"Settings controller tutorial replaced original");pc::overlay=false;
        }
        pc::shoulder_camera = false;
        Require(!pc::FormatInstruction(item.text,10,text,7,3),"Original-camera controller tutorial was changed");
    }
    Frame(); Require(ImGui::GetDrawData()->TotalVtxCount == 0 && pc::input_prompts.empty(), "Old PC prompt survived controller transition");
    for(const auto family:{input::Family::PlayStation,input::Family::Switch}) {
        physical={};physical.connected=true;physical.family=family;pc::Pad(0,physical);
        physical.analog[0]=255;pc::Pad(0,physical);
        Require(pc::controller_family==family,"Physical controller family not retained");
        Require(pc::QueueInputPrompt(11,.2f,.3f,.08f,.07f,200,0),"Platform button prompt not queued");Frame();
        Require(ImGui::GetDrawData()->TotalVtxCount>0,"Platform button badge not drawn");Frame();
        Require(ImGui::GetDrawData()->TotalVtxCount==0,"Platform badge survived its frame");
    }
    pc::controller_family=input::Family::Xbox;
    Message(WM_KEYDOWN, 'W'); Message(WM_KEYUP, 'W');
    Require(!pc::ControllerPrompts(), "Keyboard input did not restore PC prompt mode");
    pc::shoulder_camera=true;
    for(const auto& item:instruction_cases)if(item.kind==pc::instruction::Kind::Weapon)
        Require(pc::FormatInstruction(item.text,10,text,7,3)&&text.find("Caps Lock")!=std::string::npos&&text.find("R: reload.")!=std::string::npos,
                "Keyboard transition retained controller gun labels");
    pc::shoulder_camera=false;
    Frame(); Require(ImGui::GetDrawData()->TotalVtxCount == 0, "Returning from controller resurrected stale PC prompt");
    Require(queue(), "New PC prompt rejected after keyboard transition"); Frame();
    Require(ImGui::GetDrawData()->TotalVtxCount > 0, "New PC prompt missing after keyboard transition");
    Frame();
    auto* font = pc::menu_font; pc::menu_font = nullptr; Require(!queue(), "Missing font hid native icon"); pc::menu_font = font;
    pc::focused = false; Require(!queue() && !pc::FormatInstruction(instruction_cases[0].text, 10, text), "Unfocused prompt replaced original"); pc::focused = true;
    pc::overlay = true; Require(!queue(), "Settings overlay accepted hidden native prompt"); pc::overlay = false;
    Require(!pc::QueueInputPrompt(pc::kActionCount,.2f,.3f,.1f,.1f,255) && !pc::QueueInputPrompt(15,-1,.3f,.1f,.1f,255), "Invalid native prompt bounds/action accepted");
    for(unsigned i=0;i<128;++i) Require(queue(), "Bounded prompt queue too small");
    Require(!queue(), "Prompt queue exceeded frame cap"); Frame(); Frame();
    Require(pc::input_prompts.empty() && ImGui::GetDrawData()->TotalVtxCount == 0, "Capped queue retained stale geometry");
    std::cout << "PASS 58 semantic instruction identities, remaps, four controller gun presets and camera-off/unknown fallback; native-font queue/device switching, frame lifetime and capacity\n";
}

int main() {
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    try {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.DisplaySize = {1280, 960};
        io.DeltaTime = 1.0f / 60.0f;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        // SDL's physical samples drive the same ImGui navigation on all controller families.
        for(const auto family:{input::Family::Xbox,input::Family::PlayStation,input::Family::Switch}) {
            input::Pad pad{};pad.connected=true;pad.family=family;pad.analog[0]=255;pad.buttons=2;pad.lx=20000;
            input::SubmitUiPad(pad,true);
            // Inspect queued events independently of rendering/menu ownership.
            bool face=false,down=false,axis=false;
            for(const auto& event:GImGui->InputEventsQueue)if(event.Type==ImGuiInputEventType_Key){face|=event.Key.Key==ImGuiKey_GamepadFaceDown&&event.Key.Down;down|=event.Key.Key==ImGuiKey_GamepadDpadDown&&event.Key.Down;axis|=event.Key.Key==ImGuiKey_GamepadLStickRight&&event.Key.AnalogValue>0;}
            Require(face&&down&&axis,"SDL menu input lost buttons or analog navigation");
            io.ClearEventsQueue();io.ClearInputKeys();
            input::SubmitUiPad(pad,false);
            for(const auto& event:GImGui->InputEventsQueue)if(event.Type==ImGuiInputEventType_Key)Require(!event.Key.Down,"Unfocused controller pressed UI key");
            io.ClearEventsQueue();io.ClearInputKeys();
        }
        Require(std::string(menu_skin::FaceLabel(input::Family::Switch,0))=="B" && std::string(menu_skin::FaceLabel(input::Family::Switch,1))=="A","Switch physical-position prompts swapped");
        GImGui->TestEngineHookItems = true;

        app::directory = std::filesystem::current_path() / "analysis" /
                         ("menu-settings-test-" + std::to_string(GetCurrentProcessId()));
        Require(std::filesystem::create_directory(app::directory), "Unique settings fixture directory required");
        const auto path = app::directory / "settings.toml";
        { std::ofstream saved(path); saved << "unrelated = 42\n"; }
        app::Get() = {};
        app::Get().width = 1920; app::Get().height = 1080;
        toml::table empty;
        pc::Load(&empty);
        Require(!pc::AlternateHeroesUnlocked(), "Character unlock did not default to off");
        Require(!pc::ShoulderCameraEnabled() && !pc::PersistentPhysicsEnabled(), "Camera/physics options did not default off");
        pc::Window(test_window);
        unsigned char* pixels; int width, height;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
        Require(menu_skin::IsFont(pc::menu_font) && pc::menu_font->FindGlyphNoFallback('A'),
                "UI fixture did not load the original bitmap font");
        unsigned colored=0;
        for(int i=0;i<width*height;++i)if(pixels[i*4+3] && pixels[i*4]!=pixels[i*4+2])++colored;
        Require(colored>1000,"Production atlas upload lost artwork colors");
        pc::SetMenu(pc::MenuSurface::None);pc::focused=pc::captured=true;
        pc::wheel_held=true;
        pc::WheelInventory inventory{};inventory.world=0x1000;inventory.hero=0x2008;inventory.count=7;
        const uint32_t tags[]={0x5347554e,0x50435246,0x4d414348,0x534d464c,0x474c4348,0x42424154};
        for(unsigned i=0;i<6;++i)inventory.items[i+1]={0x2010+i*8,tags[i],24};
        pc::PublishWeaponWheel(inventory);Frame();
        const auto& wheel_vertices=ImGui::GetForegroundDrawList()->VtxBuffer;
        for(unsigned i=0;i<6;++i) {
            const auto* glyph=pc::menu_font->FindGlyphNoFallback(ImWchar(menu_skin::kWeapon+i));
            unsigned corners=0;
            for(const auto& v:wheel_vertices)corners+=v.uv.x==glyph->U0 && v.uv.y==glyph->V0;
            Require(corners==1,"Wheel omitted or duplicated a gun portrait");
        }
        bool fist=false;for(const auto& v:wheel_vertices)fist|=v.col==IM_COL32(168,185,195,255);
        Require(fist,"Wheel omitted fist artwork");pc::CancelWheel();pc::Clear();
        PromptChecks();
        QuitDesktopChecks();
        MenuInputSourceChecks();
        NativeBackBridgeChecks();
        StartupKeyChecks();
        NativeFooterPresentationChecks();

        for (const auto surface : {pc::MenuSurface::None, pc::MenuSurface::Main, pc::MenuSurface::Pause,
                                   pc::MenuSurface::MainOptions, pc::MenuSurface::PauseOptions,
                                   pc::MenuSurface::MainSubmenu, pc::MenuSurface::PauseSubmenu, pc::MenuSurface::Results}) {
            pc::SetMenu(surface); Frame(); Frame();
            Require(ClosedUi(), "Closed settings drew host launchers over the original menu");
        }
        io.AddMousePosEvent(50, 50); Frame(); Frame();
        Require(ClosedUi() && ImGui::GetDrawData()->TotalVtxCount > 0, "Native Options did not draw the game pointer");
        io.AddMousePosEvent(-10, -10); Frame(); Frame();
        Require(ImGui::GetDrawData()->TotalVtxCount == 0, "Game pointer drew outside the client viewport");
        io.AddMousePosEvent(50, 50); Frame();
        foreground = nullptr; io.AddFocusEvent(false); Message(WM_KILLFOCUS, 0); Frame(); Frame();
        Require(ImGui::GetDrawData()->TotalVtxCount == 0, "Game pointer remained visible after focus loss");
        foreground = test_window; io.AddFocusEvent(true); Message(WM_SETFOCUS, 0);
        io.AddMousePosEvent(50, 50); pc::SetMenu(pc::MenuSurface::None); Frame(); Frame();
        Require(ClosedUi() && ImGui::GetDrawData()->TotalVtxCount == 0, "Menu pointer leaked into gameplay");

        for (const auto viewport : {ImVec2(1280, 720), ImVec2(2560, 1440), ImVec2(640, 480)}) {
            io.DisplaySize = viewport;
            for (const auto surface : {pc::MenuSurface::MainOptions, pc::MenuSurface::PauseOptions}) {
                for (const auto page : {pc::SettingsPage::Controls, pc::SettingsPage::Graphics, pc::SettingsPage::Cheats}) {
                    OpenNative(page, surface);
                    if (page == pc::SettingsPage::Controls) {
                        Require(Reveal("Reset controls"), "Controls bindings/footer could not be reached at a supported window size");
                    } else if (page == pc::SettingsPage::Graphics) {
                        const ImGuiWindow* graphics = nullptr;
                        for (const auto* child : GImGui->Windows)
                            if (child->ParentWindow && std::string(child->Name).find("/GRAPHICS_") != std::string::npos) graphics = child;
                        if (graphics) std::cout << "Graphics layout " << viewport.x << "x" << viewport.y << ": content " << graphics->ContentSize.y << ", inner " << graphics->InnerRect.GetHeight() << ", scroll " << graphics->ScrollMax.y << '\n';
                        Require(graphics && graphics->ScrollMax.y == 0,
                                "Graphics settings or help text require scrolling at the default layout");
                        Require(Has("Window mode"), "Controls scroll position leaked into the Graphics page");
                        for (const char* label : {"Window mode", "Resolution", "Aspect", "Brightness", "Menu aspect", "Movies", "V-sync"}) {
                            Require(Reveal(label), "A Graphics control could not be reached at a supported window size");
                            const auto value = Find(label);
                            Require(value.bounds.GetWidth() > 0 && value.bounds.GetHeight() > 0 &&
                                    value.bounds.Min.x >= 0 && value.bounds.Max.x <= viewport.x,
                                    "A Graphics value was outside the supported viewport");
                        }
                        for (const char* section : {"QUALITY", "HUD"}) {
                            Click(section);
                            for (const char* label : (std::string(section)=="QUALITY" ?
                                std::vector<const char*>{"Render scale (%)", "Anti-aliasing (MSAA)", "Anisotropic filtering", "Ambient occlusion", "Gameplay FOV (%)", "HD menus", "HD artwork", "HD textures", "Persistent ragdolls and physics"} :
                                std::vector<const char*>{"Show HUD", "HUD scale", "HUD safe area", "Reticle size", "Reticle opacity", "Reticle color", "FPS counter", "Frame time"})) {
                                if (!Reveal(label)) throw std::runtime_error(std::string("New graphics control unreachable: ")+section+" / "+label);
                                const auto value=Find(label);
                                Require(value.bounds.GetWidth()>0 && value.bounds.Min.x>=0 && value.bounds.Max.x<=viewport.x,"New graphics control clipped horizontally");
                            }
                        }
                        Click("DISPLAY");
                        Require(Reveal("Window mode"), "Graphics could not scroll back to its first setting");
                        const float expected_font = 23.f * std::max(.5f, std::min(viewport.x / 1280.f, viewport.y / 720.f));
                        Require(std::abs(Find("Resolution").font_size - expected_font) < .01f,
                                "Graphics body font did not match the viewport scale");
                        Click("Resolution");
                        Require(std::abs(Find("Desktop").font_size - expected_font) < .01f,
                                "Graphics dropdown font did not match its parent page");
                        Require(pc::menu_font->Scale == 1.f, "Settings font scale leaked beyond Ui");
                        Click("Desktop");
                        Require(pc::SettingsOpen() && !pc::ui_has_popup,
                                "Dismissing the Graphics dropdown also closed settings");
                    }
                    const auto item = Find("Back to Options");
                    Require(item.bounds.Min.x == item.original_bounds.Min.x && item.bounds.Min.y == item.original_bounds.Min.y &&
                            item.bounds.Max.x == item.original_bounds.Max.x && item.bounds.Max.y == item.original_bounds.Max.y &&
                            item.bounds.Min.x >= 0 && item.bounds.Min.y >= 0 &&
                            item.bounds.Max.x <= viewport.x && item.bounds.Max.y <= viewport.y,
                            "Back to Options was clipped at 1280x720 or 640x480");
                    Click("Back to Options");
                    Require(ClosedUi(), "Closing a small-window page exposed a host launcher");
                }
            }
        }
        io.DisplaySize = {1280, 960}; Frame(); Frame();

        OpenNative(pc::SettingsPage::Controls);
        pc::bindings[12] = {'V', 'Z'}; pc::bindings[13] = {'G', 'H'}; pc::bindings[9] = {'J', 'K'};
        Click("Reset controls");
        for (int action = 0; action < pc::kActionCount; ++action)
            Require(pc::bindings[action].primary == pc::kDefaults[action].primary &&
                    pc::bindings[action].alternate == pc::kDefaults[action].alternate,"Reset controls missed a default binding");
        Require(pc::bindings[12].primary == VK_CAPITAL && pc::bindings[13].primary == VK_CONTROL &&
                pc::bindings[9].primary == 'E',"Reset controls did not restore Ctrl crouch and separate Grab");
        auto controls_text=[](){
            const auto output=app::directory/"control-labels.txt";
            ImGui::NewFrame();ImGui::LogToFile(-1,output.string().c_str());pc::Ui(60);ImGui::LogFinish();ImGui::Render();
            std::ifstream input(output);const std::string text((std::istreambuf_iterator<char>(input)),{});input.close();
            std::filesystem::remove(output);return text;
        };
        const auto original_labels = controls_text();
        Require(original_labels.find("Recenter camera")!=std::string::npos,"Original camera binding label missing");
        for (const auto* label : {"Jump / confirm", "Grab / back", "Block", "Attack / fire"})
            Require(original_labels.find(label)!=std::string::npos,"Gameplay action label missing from Controls");
        Require(original_labels.find("Block / grab")==std::string::npos,"Combined Block/grab label remains");
        Require(original_labels.find("Block / aim")==std::string::npos,"Original controls advertised shoulder-only aim");
        for (const auto* label : {"Reload", "Kick / strong attack", "Next weapon", "Previous weapon"})
            Require(original_labels.find(label)!=std::string::npos,"Dedicated action label missing from Controls");
        Click("Over-the-shoulder controls");
        Require(pc::ShoulderCameraEnabled(), "Shoulder camera toggle did not apply immediately");
        const auto shoulder_labels=controls_text();
        Require(shoulder_labels.find("Switch shoulder")!=std::string::npos && shoulder_labels.find("Recenter camera")==std::string::npos,
                "Shoulder mode did not relabel the existing camera binding");
        Require(shoulder_labels.find("Block / aim")!=std::string::npos,"Shoulder controls did not expose the shared block/aim binding");
        Require(shoulder_labels.find("Reload")!=std::string::npos && shoulder_labels.find("X / reload")==std::string::npos,
                "Shoulder controls did not expose a dedicated Reload binding");
        for (const auto* label : {"Jump / confirm", "Grab / back", "Block", "Attack / fire"})
            Require(shoulder_labels.find(label)!=std::string::npos,"Shoulder Controls changed a gameplay action label");
        Click("Save settings");
        Require(toml::parse_file(path.string())["shoulder_camera"].value_or(false), "Shoulder camera toggle was not saved");
        Click("Over-the-shoulder controls"); Click("Save settings"); Click("Back to Options");
        OpenNative(pc::SettingsPage::Graphics); Click("QUALITY");
        Click("Persistent ragdolls and physics");
        Require(pc::PersistentPhysicsEnabled(), "Physics toggle did not apply immediately");
        Click("Save settings");
        Require(toml::parse_file(path.string())["persistent_physics"].value_or(false), "Physics toggle was not saved");
        Click("Persistent ragdolls and physics"); Click("Save settings"); Click("Back to Options");

        for (const auto surface : {pc::MenuSurface::MainSubmenu, pc::MenuSurface::PauseSubmenu}) {
            pc::SetMenu(surface, native_owner, native_descriptor, 0x3000); Frame(); Frame();
            Key(VK_F10, ImGuiKey_F10);
            Require(ClosedUi(), "F10 opened host settings over a native dialog");
            pc::OpenSettings(pc::SettingsPage::Controls); Frame(); Frame();
            Require(ClosedUi(), "Single-argument settings request opened over a native dialog");
            pc::SetMenu(surface, native_owner, native_descriptor, 0);
            Key(VK_F10, ImGuiKey_F10);
            Require(pc::SettingsOpen(), "F10 remained blocked after the native dialog closed");
            Key(VK_F10, ImGuiKey_F10);
            Require(ClosedUi(), "F10 could not close the host page after modal recovery");
        }

        for (const auto surface : {pc::MenuSurface::MainOptions, pc::MenuSurface::PauseOptions}) {
            const auto root = surface == pc::MenuSurface::MainOptions ? pc::MenuSurface::Main : pc::MenuSurface::Pause;
            pc::SetMenu(root); Frame(); Frame();
            // The native confirm can arrive before this frame's settled render publication.
            Message(WM_KEYDOWN, VK_SPACE); pc::PublishFrame();
            OpenNative(pc::SettingsPage::Controls, surface);
            Require(Has("Invert mouse Y") && Has("Back to Options"), "Native Controls request opened the wrong page");
            Require(!Has("Controls") && !Has("Graphics") && !Has("Cheats"), "Settings still exposed host navigation tabs");
            for (int frame = 0; frame < 3; ++frame) { pc::SetMenu(surface, native_owner, native_descriptor); Frame(); }
            Require(pc::SettingsOpen(), "Repeated Options publication closed the requested page");
            pc::PublishFrame(); input::Pad opening; pc::Pad(0, opening); Neutral(opening);
            Message(WM_KEYUP, VK_SPACE);
            Click("Back to Options");
            Require(ClosedUi() && pc::menu == surface, "Back did not preserve the native Options owner");
            OpenNative(pc::SettingsPage::Graphics, surface);
            Require(Reveal("V-sync") && Reveal("Window mode"), "Native Graphics request opened the wrong page");
            Click("Back to Options");
            OpenNative(pc::SettingsPage::Cheats, surface);
            Require(Reveal("Unlock all characters") && !pc::AlternateHeroesUnlocked(),
                    "Native Cheats request opened the wrong page or changed the cheat");
            Message(WM_KEYDOWN, 'W'); Message(WM_KEYDOWN, VK_SPACE); pc::PublishFrame();
            input::Pad keyboard; pc::Pad(0, keyboard); Neutral(keyboard);
            for (int port = 0; port < 4; ++port) {
                auto held = HeldPad(); pc::Pad(port, held); Neutral(held);
            }
            Message(WM_KEYUP, 'W'); Message(WM_KEYUP, VK_SPACE);
            Click("Back to Options");

            for (const auto next : {pc::MenuSurface::None, root,
                                    surface == pc::MenuSurface::MainOptions ? pc::MenuSurface::PauseOptions : pc::MenuSurface::MainOptions}) {
                OpenNative(pc::SettingsPage::Controls, surface);
                pc::SetMenu(next); Frame(); Frame();
                Require(ClosedUi(), "Leaving Options kept a stale settings page alive");
            }
            pc::OpenSettings(pc::SettingsPage::Cheats, surface);
            pc::SetMenu(pc::MenuSurface::None); Frame(); Frame();
            Require(ClosedUi(), "Immediate native teardown reopened a queued page");
            for (int field = 0; field < 3; ++field) {
                OpenNative(pc::SettingsPage::Controls, surface);
                pc::SetMenu(surface, native_owner + (field == 0 ? 4 : 0),
                            native_descriptor + (field == 1 ? 4 : 0), field == 2 ? 4 : 0);
                Frame(); Frame();
                Require(ClosedUi(), "Changing native UI/page/modal identity kept a stale host page open");
            }
        }

        pc::SetMenu(pc::MenuSurface::MainOptions, native_owner, native_descriptor);
        io.AddMousePosEvent(320, 240); io.AddMouseButtonEvent(0, true);
        Message(WM_LBUTTONDOWN, 0, MAKELPARAM(320, 240));
        pc::MenuPointer click;
        Require(pc::ConsumeMenuPointer(native_owner, native_descriptor, 0, click) && click.select,
                "Opening mouse click did not reach the native bridge");
        OpenNative(pc::SettingsPage::Cheats);
        Click("Unlock all characters");
        Require(!pc::AlternateHeroesUnlocked(), "Opening native click also toggled the host Cheats checkbox");
        Require(!pc::ConsumeMenuPointer(native_owner, native_descriptor, 0, click), "Host-page mouse input leaked to native Options");
        Click("Unlock all characters"); Require(pc::AlternateHeroesUnlocked(), "Mouse did not recover after the opening release");
        Click("Unlock all characters"); Click("Back to Options");
        Require(!pc::ConsumeMenuPointer(native_owner, native_descriptor, 0, click), "Closing click remained pending for native Options");

        for (const auto surface : {pc::MenuSurface::MainOptions, pc::MenuSurface::PauseOptions}) {
            for (const auto page : {pc::SettingsPage::Controls, pc::SettingsPage::Graphics, pc::SettingsPage::Cheats}) {
                OpenNative(page, surface);
                RightClick();
                Require(ClosedUi() && pc::menu == surface, "Right-click did not return the host page to its native Options owner");
                Require(!pc::ConsumeMenuPointer(native_owner, native_descriptor, 0, click), "Host Back click escaped into native Options");
            }
        }

        const auto original_b = pc::bindings[9];
        for (const auto button : {VK_LBUTTON, VK_RBUTTON}) {
            pc::bindings[9] = {uint16_t(button), 0};
            OpenNative(pc::SettingsPage::Cheats);
            if (button == VK_LBUTTON) {
                Click("Unlock all characters");
                Require(pc::SettingsOpen() && pc::AlternateHeroesUnlocked(), "Mouse-bound B closed the page before its checkbox click");
                Click("Unlock all characters");
            } else {
                const auto point = Find("Unlock all characters").bounds.GetCenter();
                io.AddMousePosEvent(point.x, point.y); Frame();
                RightClick();
                Require(ClosedUi() && !pc::AlternateHeroesUnlocked(), "Right-mouse Back depended on a gameplay binding or changed a checkbox");
            }
            if (pc::SettingsOpen()) Click("Back to Options");
        }
        pc::bindings[9] = original_b;

        io.AddMouseButtonEvent(1, true); Message(WM_RBUTTONDOWN, 0, MAKELPARAM(100, 100));
        OpenNative(pc::SettingsPage::Graphics);
        Require(pc::SettingsOpen(), "Held right button closed a newly opened page");
        io.AddMouseButtonEvent(1, false); Message(WM_RBUTTONUP, 0); Frame(); Frame(); Frame();
        RightClick(); Require(ClosedUi(), "Right-click failed after its opening hold was released");

        OpenNative(pc::SettingsPage::Graphics); Click("Window mode");
        Require(Has("Fullscreen"), "Right-click popup fixture did not open");
        io.AddMousePosEvent(100, 100); Frame();
        RightClick();
        Require(pc::SettingsOpen() && !Has("Fullscreen"), "Right-click did not dismiss only the open popup");
        RightClick(); Require(ClosedUi(), "Right-click failed after the popup dismissed");

        OpenNative(pc::SettingsPage::Controls);
        foreground = nullptr; io.AddFocusEvent(false); Message(WM_KILLFOCUS, 0); Frame();
        RightClick(); Require(pc::SettingsOpen(), "Unfocused right-click closed settings");
        foreground = test_window; io.AddFocusEvent(true); Message(WM_SETFOCUS, 0); Frame(); Frame(); Frame();
        BeginDrag("Mouse sensitivity");
        RightClick(); Require(pc::SettingsOpen(), "Right-click closed settings over an active slider");
        EndDrag();
        Click("F"); RightClick();
        Require(pc::SettingsOpen() && pc::bindings[7].primary == VK_RBUTTON, "Right-click Back stole a mouse rebind");
        pc::bindings[7] = pc::kDefaults[7];
        RightClick(); Require(ClosedUi(), "Right-click did not recover after rebinding");

        OpenNative(pc::SettingsPage::Controls);
        Message(WM_MOUSEMOVE, 0, MAKELPARAM(87, 81));
        for (const auto modifier : {VK_CONTROL, VK_SHIFT, VK_MENU}) {
            Message(WM_SYSKEYDOWN, modifier); Message(WM_SYSKEYUP, modifier);
            Require(pc::mouse_prompts, "Modifier-only host settings input changed mouse hints");
        }
        Key(VK_TAB, ImGuiKey_Tab);
        Require(!pc::mouse_prompts, "Host settings keyboard navigation did not change input source");
        Click("F"); Message(WM_KEYDOWN, VK_CONTROL); Message(WM_SYSKEYUP, VK_CONTROL);
        Frame(); Frame(); Frame();
        Require(pc::SettingsOpen() && pc::bindings[7].primary == VK_CONTROL && !pc::mouse_prompts,
                "Context filter swallowed an explicit modifier rebind");
        pc::bindings[7] = pc::kDefaults[7];
        RightClick(); Require(ClosedUi(), "Host settings did not recover after modifier rebinding");

        io.AddKeyEvent(ImGuiKey_Enter, true); Message(WM_KEYDOWN, VK_RETURN);
        OpenNative(pc::SettingsPage::Cheats);
        Click("Unlock all characters");
        Require(!pc::AlternateHeroesUnlocked(), "Held activation changed the Cheats checkbox");
        io.AddKeyEvent(ImGuiKey_Enter, false); Message(WM_KEYUP, VK_RETURN); Frame(); Frame(); Frame();
        foreground = nullptr; io.AddFocusEvent(false); Message(WM_KILLFOCUS, 0); Frame();
        Click("Unlock all characters");
        Require(!pc::AlternateHeroesUnlocked(), "Unfocused Cheats checkbox changed the active unlock");
        foreground = test_window; io.AddFocusEvent(true); Message(WM_SETFOCUS, 0); Frame(); Frame(); Frame();
        Click("Unlock all characters");
        Require(pc::AlternateHeroesUnlocked(), "Character unlock did not apply immediately");
        Click("Save settings");
        Require(toml::parse_file(path.string())["unlock_all_characters"].value_or(false), "Enabled cheat was not persisted");
        Click("Unlock all characters");
        Require(!pc::AlternateHeroesUnlocked(), "Disabling character unlock did not apply immediately");
        Click("Save settings");
        Require(!toml::parse_file(path.string())["unlock_all_characters"].value_or(true), "Disabled cheat was not persisted");
        Click("Unlock all characters");
        Click("Back to Options");
        Require(pc::AlternateHeroesUnlocked(), "Leaving Cheats discarded the active toggle");

        // Opening activation stays inert until released, including physical gamepad activation.
        io.AddKeyEvent(ImGuiKey_Enter, true); Message(WM_KEYDOWN, VK_RETURN);
        OpenNative(pc::SettingsPage::Controls);
        Click("Invert mouse Y");
        Require(!pc::invert, "Held Enter activated the new settings page");
        io.AddKeyEvent(ImGuiKey_Enter, false); Message(WM_KEYUP, VK_RETURN); Frame(); Frame(); Frame();
        Click("Invert mouse Y"); Require(pc::invert, "UI did not recover after Enter release");
        Click("Invert mouse Y"); Click("Back to Options");
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
        io.AddKeyEvent(ImGuiKey_GamepadFaceDown, true);
        OpenNative(pc::SettingsPage::Controls);
        Click("Invert mouse Y");
        Require(!pc::invert, "Held gamepad confirm activated the new settings page");
        io.AddKeyEvent(ImGuiKey_GamepadFaceDown, false); Frame(); Frame(); Frame();
        Click("Invert mouse Y"); Require(pc::invert, "UI did not recover after gamepad confirm release");
        Click("Invert mouse Y"); Click("Back to Options");
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, true);
        OpenNative(pc::SettingsPage::Graphics);
        Require(Has("Save settings"), "Held gamepad Back closed a newly opened page");
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, false); Frame(); Frame(); Frame();
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, true); Frame(); Frame();
        Require(!Has("Save settings"), "Gamepad Back did not close settings after release");
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, false); Frame(); Frame();

        OpenNative(pc::SettingsPage::Controls);
        Key('E', ImGuiKey_E); // Default keyboard binding for the original B action.
        Require(ClosedUi() && pc::menu == pc::MenuSurface::MainOptions, "Native B binding did not return to Options");
        pc::PublishFrame(); input::Pad back; pc::Pad(0, back); Neutral(back);

        // F10 may close a page with a popup open; reopening must not retain a blocking popup.
        OpenNative(pc::SettingsPage::Graphics); Click("Window mode");
        Require(Has("Fullscreen"), "Frame-rate popup did not open");
        Key('E', ImGuiKey_E);
        Require(Has("Save settings") && Has("Fullscreen"), "Native B binding closed a page over an active popup");
        Key(VK_F10, ImGuiKey_F10); Require(!Has("Save settings"), "F10 did not close the page with a popup open");
        Key(VK_F10, ImGuiKey_F10);
        Click("Back to Options");
        Require(!pc::SettingsOpen(), "Old popup blocked Back after F10 reopen");
        OpenNative(pc::SettingsPage::Controls);
        Require(Has("Invert mouse Y"), "Old popup blocked the next native page request");
        Click("Back to Options");

        OpenNative(pc::SettingsPage::Controls);
        foreground = nullptr; io.AddFocusEvent(false); Message(WM_KILLFOCUS, 0); Frame();
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, true); Frame(); Frame();
        Require(Has("Save settings"), "Background gamepad Back closed settings");
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, false); Frame();
        foreground = test_window; io.AddFocusEvent(true); Message(WM_SETFOCUS, 0); Frame(); Frame(); Frame();
        BeginDrag("Mouse sensitivity");
        Require(GImGui->ActiveId != 0, "Slider did not enter drag mode");
        Key('E', ImGuiKey_E);
        Require(Has("Save settings"), "Native B binding closed the active slider's settings page");
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, true); Frame();
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, false); Frame(); Frame();
        Require(Has("Save settings"), "Gamepad Back canceled the active slider and closed the settings page");
        EndDrag(); BeginDrag("Mouse sensitivity");
        Require(GImGui->ActiveId != 0, "Slider did not enter drag mode again");
        Key(VK_ESCAPE, ImGuiKey_Escape);
        Require(Has("Save settings"), "Escape canceled the active slider and closed the settings page");
        EndDrag();
        TypeSlider("Mouse sensitivity", "-999");
        Require(pc::sensitivity == 0.1f, "Typed mouse sensitivity escaped its minimum");
        TypeSlider("Mouse sensitivity", "999");
        Require(pc::sensitivity == 10.f, "Typed mouse sensitivity escaped its maximum");
        Click("Back to Options");

        OpenNative(pc::SettingsPage::Controls);
        Click("Invert mouse Y");
        Click("F"); Key('E', ImGuiKey_E);
        Require(pc::SettingsOpen() && pc::bindings[7].primary == 'E', "Native B binding canceled rebind instead of being captured");
        Message(WM_KEYDOWN, 'W'); Message(WM_KEYDOWN, VK_SPACE);
        raw.header.dwType = RIM_TYPEMOUSE;
        raw.data.mouse.lLastX = 17; raw.data.mouse.lLastY = -12;
        Message(WM_INPUT, 0);
        pc::PublishFrame();
        input::Pad keyboard;
        pc::Pad(0, keyboard); Neutral(keyboard);
        for (int port = 0; port < 4; ++port) {
            auto held = HeldPad(); pc::Pad(port, held); Neutral(held);
        }
        Message(WM_KEYUP, 'W'); Message(WM_KEYUP, VK_SPACE);

        // A mouse click used for rebinding must not also activate the button under it.
        Click("Space");
        Require(pc::rebind == 16, "Jump binding did not enter rebind mode");
        Reveal("Press input..."); // The instruction row can move the active binding below the clip.
        Require(Has("Press input..."), "Rebind did not start from the actual binding button");
        Click("Back to Options");
        Require(Has("Save settings"), "Rebind click also closed the menu");
        toml::table rebound;
        pc::Save(&rebound);
        Require(rebound["pc_controls"]["bindings"]["8"].as_array()->get(0)->value_or(0) == VK_LBUTTON,
                "Rebind did not record the mouse button");

        Click("Back to Options");
        OpenNative(pc::SettingsPage::Graphics); Click("V-sync");
        for (const char* rate : {"90 FPS", "120 FPS", "144 FPS", "165 FPS", "240 FPS", "Unlimited", "60 FPS", "144 FPS"}) {
            Click("Frame rate"); Click(rate);
        }
        Require(pc::draft.fps_cap == 144, "Frame rate selection failed");
        Click("QUALITY");
        Click("Anti-aliasing (MSAA)");
        Require(Has("Off") && Has("2x") && Has("4x"), "MSAA choices missing");
        Click("4x");
        Click("Anisotropic filtering");
        Require(Has("Game default") && Has("2x") && Has("4x") && Has("8x") && Has("16x"),
                "Anisotropic filtering choices missing");
        Click("16x");
        TypeSlider("Render scale (%)", "-25");
        Require(pc::draft.render_percent == 25, "Typed negative render scale escaped its minimum");
        TypeSlider("Render scale (%)", "999");
        Require(pc::draft.render_percent == 200, "Typed oversized render scale escaped its maximum");
        TypeSlider("Gameplay FOV (%)", "0");
        Require(pc::draft_fov_percent == 80, "Typed gameplay FOV escaped its minimum");
        TypeSlider("Gameplay FOV (%)", "999");
        Require(pc::draft_fov_percent == 125, "Typed gameplay FOV escaped its maximum");
        Reveal("HD textures");
        Require(Find("HD textures").disabled,"Absent HD pack checkbox must be disabled");
        const bool prior_hd=pc::draft.custom_textures;Click("HD textures");
        Require(pc::draft.custom_textures==prior_hd,"Disabled HD checkbox changed preference");
        const auto hd=app::directory/"textures/replacement/precog-hd";
        std::filesystem::create_directories(hd);
        {std::ofstream manifest(hd/"manifest.json");manifest<<"{}";}
        Require(!pc::HasHdTexturePack(app::directory),"Empty pack enabled checkbox");
        const auto texture=hd/"4x4_123456789abcdef0_12.dds";
        {std::ofstream invalid(texture);invalid<<"invalid";}
        Require(!pc::HasHdTexturePack(app::directory),"Invalid DDS enabled checkbox");
        {uint32_t header[33]{};header[0]=0x20534444;header[1]=124;std::ofstream valid(texture,std::ios::binary);valid.write(reinterpret_cast<const char*>(header),sizeof(header));}
        Click("Back to Options");OpenNative(pc::SettingsPage::Graphics);Click("QUALITY");Reveal("HD textures");
        Require(!Find("HD textures").disabled,"Installed HD pack did not enable checkbox");
        Click("HD menus"); Click("HD artwork"); Click("HD textures");
        Click("Save settings"); Click("Back to Options");
        OpenNative(pc::SettingsPage::Audio);
        Require(Has("SFX volume") && Has("Music volume") && Has("Voice volume") && Has("Subtitles"),"Unified Audio controls missing");
        TypeSlider("SFX volume", "7"); TypeSlider("Music volume", "4"); TypeSlider("Voice volume", "9"); Click("Subtitles");
        Click("Speaker output"); Click("7.1 surround");
        Click("Save settings"); Click("Back to Options"); OpenNative(pc::SettingsPage::Graphics);
        Click("HUD"); Click("Show HUD"); Click("FPS counter"); Click("Frame time");
        TypeSlider("HUD scale", "75"); TypeSlider("HUD safe area", "90");
        TypeSlider("Reticle size", "150"); TypeSlider("Reticle opacity", "60");
        Click("Reticle color"); Require(ImGui::IsPopupOpen("",ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel),"Color picker did not open");
        RightClick(); Require(pc::SettingsOpen(),"Color-picker Back closed Graphics");
        Click("DISPLAY"); TypeSlider("Brightness", "120");
        Click("Aspect"); Click("21:9"); Click("Menu aspect"); Click("Original 4:3"); Click("Movies");

        Click("Save settings");
        auto saved = toml::parse_file(path.string());
        Require(saved["unrelated"].value_or(0) == 42, "Save removed an unrelated setting");
        Require(saved["aspect_ratio"].value_or(0)==4 && saved["brightness"].value_or(0)==120 && saved["menu_aspect"].value_or(-1)==0,"Display options did not persist");
        Require(saved["hud_scale"].value_or(0)==75 && saved["hud_safe_area"].value_or(0)==90 && !saved["show_hud"].value_or(true),"HUD options did not persist");
        Require(saved["reticle_size"].value_or(0)==150 && saved["reticle_opacity"].value_or(0)==60,"Reticle options did not persist");
        Require(saved["show_fps"].value_or(false) && saved["show_frame_time"].value_or(false) && !saved["movie_aspect_fit"].value_or(true),"Performance/movie options did not persist");
        Require(saved["hd_menus"].value_or(false) && saved["sound_output"].value_or(0)==2,"HD menus/audio did not persist");
        Require(!saved["hd_artwork"].value_or(true) && !saved["custom_textures"].value_or(true),"HD pack options did not persist");

        Require(saved["fps_cap"].value_or(0) == 144 && !saved["vsync"].value_or(true), "Graphics UI values were not persisted");
        Require(saved["msaa_samples"].value_or(0) == 4 && saved["anisotropic_filtering"].value_or(0) == 16 &&
                saved["render_percent"].value_or(0) == 200, "MSAA, filtering or clamped render scale were not persisted");
        Require(saved["audio_levels"][0].value_or(-1)==7 && saved["audio_levels"][1].value_or(-1)==4 && saved["audio_levels"][2].value_or(-1)==9 && saved["audio_subtitles"].value_or(false), "Unified audio values were not saved");
        pc::AudioValues native_audio{};
        Require(pc::NativeAudioValues(native_audio) && native_audio.volume==std::array<int,3>{7,4,9} && native_audio.subtitles,"Saved audio was not published to native mixer");
        Require(!pc::NativeAudioValues(native_audio),"Unchanged audio was reapplied");
        Require(saved["gameplay_fov_percent"].value_or(0) == 125, "Gameplay FOV was not persisted");
        Require(saved["unlock_all_characters"].value_or(false), "Save from Graphics lost the active cheat");
        Require(saved["pc_controls"]["invert_mouse_y"].value_or(false), "Controls UI value was not persisted");
        Require(saved["pc_controls"]["bindings"]["8"].as_array()->get(0)->value_or(0) == VK_LBUTTON,
                "Rebound control was not persisted");
        Require(app::Get().fps_cap == 144 && !app::Get().vsync, "Saved graphics settings did not apply live");
        Require(app::Get().msaa_samples == 4 && app::Get().aniso == 16 && app::Get().render_percent == 200,
                "Saved MSAA, filtering or render scale did not apply live");
        Require(pc::GameplayFovScale() == 1.25f, "Saved FOV did not apply live");
        Require(menu_skin::hd_enabled == app::Get().hd_menus, "Live menu atlas did not follow saved HD mode");

        Click("Back to Options");
        for (int port = 0; port < 4; ++port) {
            auto held = HeldPad(); pc::Pad(port, held); Neutral(held);
            input::Pad released; released.connected = true; pc::Pad(port, released); Neutral(released);
            held = HeldPad(); pc::Pad(port, held);
            Require(held.buttons == 0xFFFF && held.analog[0] == 255 && held.lx == 30000 && held.ry == -32000,
                    "Controller did not recover after a neutral release sample");
        }

        pc::NativeMenuState native;native.owner=native_owner;native.profile=0x10000;native.gameplay=true;
        pc::NativeMenuCommand command;
        pc::NativeMenuExchange(native,command);
        OpenNative(pc::SettingsPage::Game);
        Click("Enemy health bars");Require(pc::NativeMenuExchange(native,command)&&command.kind==1&&command.index==0&&command.value==1,"Game checkbox did not queue native change");
        pc::NativeMenuResult(true);Click("Done");
        OpenNative(pc::SettingsPage::Cheats);
        Require(Has("Unlock all characters")&&!Has("Unlock Ken Nara")&&!Has("Unlock Nicki Jameson"),"Character unlocks were not consolidated");
        Click("Invincibility");Require(pc::NativeMenuExchange(native,command)&&command.kind==4&&command.index==1&&command.value==1,"Cheat toggle did not queue native action");
        pc::NativeMenuResult(true);
        Click("Invincibility");auto changed_profile=native;changed_profile.profile+=0x1000;
        Require(!pc::NativeMenuExchange(changed_profile,command),"Stale profile command was applied");
        Click("Back to Options");
        pc::Load(&saved);
        toml::table roundtrip; pc::Save(&roundtrip);
        Require(roundtrip["audio_levels"][0].value_or(-1)==7 && roundtrip["audio_subtitles"].value_or(false), "Runtime settings save dropped audio values");
        Require(pc::AlternateHeroesUnlocked() && roundtrip["unlock_all_characters"].value_or(false),
                "Saved character unlock did not reload or serialize");
        Require(pc::GameplayFovScale() == 1.25f && roundtrip["gameplay_fov_percent"].value_or(0) == 125,
                "Saved gameplay FOV did not reload");
        Require(roundtrip["pc_controls"]["invert_mouse_y"].value_or(false), "Saved controls did not reload");
        Require(roundtrip["pc_controls"]["bindings"]["8"].as_array()->get(0)->value_or(0) == VK_LBUTTON,
                "Saved binding did not reload");

        pc::SetMenu(pc::MenuSurface::None); Frame(); Frame();
        Key(VK_F10, ImGuiKey_F10);
        Require(Has("Save settings") && Has("Back"), "F10 fallback did not open settings");
        Key(VK_F10, ImGuiKey_F10);
        Require(!Has("Save settings"), "F10 did not close settings");
        pc::PublishFrame(); keyboard = {}; pc::Pad(0, keyboard); Neutral(keyboard);
        keyboard = {}; pc::Pad(0, keyboard); Neutral(keyboard);
        Message(WM_KEYDOWN, 'W'); pc::PublishFrame(); keyboard = {}; pc::Pad(0, keyboard);
        Require(keyboard.ly == 32767, "Keyboard controls did not recover after closing settings");
        Message(WM_KEYUP, 'W'); pc::PublishFrame(); keyboard = {}; pc::Pad(0, keyboard); Neutral(keyboard);

        pc::shoulder_camera.store(true);
        app::Get().show_hud = true; // Earlier saved HUD-off now applies immediately.
        for (const auto size : {ImVec2(640,480),ImVec2(1280,720),ImVec2(2560,1440)}) {
            io.DisplaySize=size;pc::Clear();pc::PublishFrame();Frame();
            Require(ImGui::GetForegroundDrawList()->VtxBuffer.empty(), "Unarmed gameplay showed an aiming reticle");
            pc::FirearmReticle(pc::look_serial,pc::look_epoch+1);Frame();
            Require(ImGui::GetForegroundDrawList()->VtxBuffer.empty(), "Stale aiming epoch displayed a reticle");
            pc::FirearmReticle(pc::look_serial,pc::look_epoch);Frame();
            const auto& vertices=ImGui::GetForegroundDrawList()->VtxBuffer;
            Require(!vertices.empty(), "Valid firearm aim did not draw its reticle");
            const float reticle_scale=std::max(.75f,size.y/720.f)*app::Get().reticle_size/100.f;
            for (const auto& vertex : vertices)
                Require(std::abs(vertex.pos.x-size.x*.5f)<12*reticle_scale &&
                        std::abs(vertex.pos.y-size.y*.5f)<12*reticle_scale, "Reticle left the center aiming region");
            pc::PublishFrame();pc::PublishFrame();pc::PublishFrame();Frame();
            Require(ImGui::GetForegroundDrawList()->VtxBuffer.empty(), "Unequipped/stale firearm retained its reticle");
        }
        pc::FirearmReticle(pc::look_serial,pc::look_epoch);Message(WM_KILLFOCUS,0);Frame();
        Require(ImGui::GetForegroundDrawList()->VtxBuffer.empty(), "Unfocused firearm retained its reticle");

        Message(WM_SETFOCUS,0); pc::pad_release.fill(false);
        pc::bindings[21]=pc::kDefaults[21];pc::shoulder_camera.store(true);pc::Clear();pc::PublishFrame();
        Message(WM_MBUTTONDOWN,0);Frame();
        Require(ImGui::GetForegroundDrawList()->VtxBuffer.empty(), "Lock press drew unwanted on-screen messages");
        pc::PublishFrame();Frame();uint64_t lock_press=0,lock_epoch=0;
        Require(pc::LockOnSnapshot(lock_press,lock_epoch)&&lock_press==1, "Removing lock messages broke input publication");
        Require(ImGui::GetForegroundDrawList()->VtxBuffer.empty(), "Published lock press drew unwanted messages");
        Message(WM_MBUTTONUP,0);

        std::filesystem::remove(path);
        std::filesystem::remove(texture);
        std::filesystem::remove(hd/"manifest.json");
        std::filesystem::remove(hd);
        std::filesystem::remove(hd.parent_path());
        std::filesystem::remove(hd.parent_path().parent_path());
        std::filesystem::remove(app::directory);
        ImGui::DestroyContext();
        std::cout << "PASS: native Main/Pause Options requests, no host launchers/tabs, page lifetime/Back, immediate cheat toggle, save/reload, input isolation and release gate\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
