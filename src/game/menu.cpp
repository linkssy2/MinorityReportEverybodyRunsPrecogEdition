#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstring>

namespace {
template<class T> bool Read(uint8_t* base, uint32_t address, T& value) {
    if (!address || address > UINT32_MAX - (sizeof(T) - 1)) return false;
    const uint32_t end = address + sizeof(T) - 1;
    for (uint32_t page = address & ~(mem::kPage - 1);;) {
        if (!mem::IsCommitted(page)) return false;
        if (page == (end & ~(mem::kPage - 1))) break;
        page += mem::kPage;
    }
    std::memcpy(&value, base + address, sizeof(value));
    return true;
}

template<class T> bool Field(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX - offset && Read(base, object + offset, value);
}

bool Vtable(uint8_t* base, uint32_t object, uint32_t expected) {
    uint32_t actual = 0;
    return Read(base, object, actual) && actual == expected;
}

bool RootMenu(uint8_t* base, uint32_t ui, uint32_t expected_id) {
    uint32_t page = 0, id = 0, modal = 0, state = 0;
    uint8_t enabled = 0;
    return Field(base, ui, 0x548, page) && Field(base, page, 8, id) && id == expected_id &&
           Field(base, ui, 0x574, enabled) && enabled &&
           Field(base, ui, 0xabc, modal) &&
           (!modal || (Field(base, ui, 0x56c, state) && state == 1));
}

bool NormalSubmenu(uint8_t* base, uint32_t ui, bool allow_title = false) {
    uint32_t page = 0, id = 0, state = 0;
    if (!(Field(base, ui, 0x548, page) && Vtable(base, page, 0x28f724) &&
           Field(base, page, 8, id) && id >= (allow_title ? 1u : 2u) && id <= 0x48 &&
           Field(base, ui, 0x56c, state) && state == 1 && RootMenu(base, ui, id))) return false;
    if (id != 1) return true;
    uint32_t begin = 0, end = 0, child = 0, child_id = 0;
    return Field(base, page, 0x2c, begin) && begin && begin <= UINT32_MAX - 4 &&
           Field(base, page, 0x30, end) && end == begin + 4 && Read(base, begin, child) &&
           Vtable(base, child, 0x28f724) && Field(base, child, 8, child_id) && child_id == 2;
}

bool PanelMenu(uint8_t* base, uint32_t ui) {
    uint32_t page = 0, panel = 0, id = 0, state = 0;
    uint8_t enabled = 0;
    return Field(base, ui, 0x574, enabled) && enabled &&
           Field(base, ui, 0x56c, state) && state == 4 &&
           Field(base, ui, 0x548, page) && Vtable(base, page, 0x28f724) &&
           Field(base, ui, 0xabc, panel) && Vtable(base, panel, 0x28f720) &&
           Field(base, panel, 8, id) && id > 1 && id <= 0x48;
}

bool RouteModal(uint8_t* base, uint32_t ui, uint32_t& modal) {
    uint32_t state = 0;
    if (!Field(base, ui, 0x56c, state) || !Field(base, ui, 0xabc, modal)) return false;
    // Native panel Back retains ABC when list layout restores state 1.
    if (state == 1) modal = 0;
    // Storage confirmations own input ahead of the underlying page/4FC dialog.
    for (uint32_t offset : {0xaf4u, 0x53cu, 0x4fcu}) {
        uint32_t dialog = 0; uint8_t active = 0;
        if (!Field(base, ui, offset, dialog)) return false;
        if (!dialog) continue;
        if (!Field(base, dialog, 4, active)) return false;
        if (active) {
            if (offset == 0xaf4) return false;
            if (offset == 0x53c) {
                uint32_t storage = 0; uint8_t interactive = 0;
                if (!Vtable(base, dialog, 0x28f988) || !Read(base, 0x2ef6e0, storage) ||
                    !Field(base, storage, 0x414c, interactive) || !interactive) return false;
                modal = dialog;
                return true;
            }
            modal = dialog;
        }
    }
    return true;
}

pc::MenuSurface Surface(uint8_t* base, uint32_t manager, uint32_t* owner = nullptr) {
    uint32_t active_manager = 0, outer = 0, flow = 0, ui = 0;
    if (!Read(base, 0x2df858, active_manager) || manager != active_manager ||
        !Read(base, manager, outer)) return pc::MenuSurface::None;
    if (outer == 1) {
        uint32_t phase = 0, frontend = 0;
        uint8_t alternate = 0;
        if (Field(base, manager, 8, flow) && Vtable(base, flow, 0x2896bc) &&
            Read(base, 0x2bce5c, phase) && (phase == UINT32_MAX || phase == 1) &&
            Read(base, 0x2ef7b8, alternate) && !alternate &&
            Read(base, 0x2ef7b4, frontend) && Read(base, frontend, ui)) {
            if (owner) *owner = ui;
            if (RootMenu(base, ui, 2)) return pc::MenuSurface::Main;
            if (RootMenu(base, ui, 0x12)) return pc::MenuSurface::MainOptions;
            if (RootMenu(base,ui,1) && NormalSubmenu(base,ui,true)) return pc::MenuSurface::Title;
            if (NormalSubmenu(base, ui, true) || PanelMenu(base, ui)) return pc::MenuSurface::MainSubmenu;
        }
    } else if (outer == 3) {
        uint32_t substate = 0, pause = 0;
        uint8_t alternate = 0, render_flags = 0;
        if (Field(base, manager, 0x10, flow) && Vtable(base, flow, 0x2896e4) &&
            Field(base, flow, 0x16, render_flags) && !(render_flags & 2) &&
            Field(base, flow, 0xc, substate) &&
            Field(base, flow, 0x34, ui)) {
            if (owner) *owner = ui;
            if (substate == 0xf) {
                uint32_t results = 0, page = 0, id = 0, panel = 0, panel_id = 0;
                if (Field(base, manager, 0x40, results) && Vtable(base, results, 0x28967c) &&
                    PanelMenu(base, ui) && Field(base, ui, 0x548, page) && Field(base, page, 8, id) && id == 0x3f &&
                    Field(base, ui, 0xabc, panel) && Field(base, panel, 8, panel_id) && panel_id >= 0x40 && panel_id <= 0x43)
                    return pc::MenuSurface::Results;
            } else if (substate == 5 && Field(base, manager, 0x18, pause) && Vtable(base, pause, 0x289640) &&
                       Read(base, 0x2ef8b0, alternate) && !alternate) {
                if (RootMenu(base, ui, 0x31)) return pc::MenuSurface::Pause;
                if (RootMenu(base, ui, 0x39)) return pc::MenuSurface::PauseOptions;
                if (NormalSubmenu(base, ui) || PanelMenu(base, ui)) return pc::MenuSurface::PauseSubmenu;
            }
        }
    }
    return pc::MenuSurface::None;
}

bool Children(uint8_t* base, uint32_t page, uint32_t& begin, uint32_t& count) {
    uint32_t end = 0;
    if (!Field(base, page, 0x2c, begin) || !Field(base, page, 0x30, end) ||
        !begin || end < begin || (end - begin) % 4 || end - begin > 128 * 4) return false;
    count = (end - begin) / 4;
    return true;
}
bool Child(uint8_t* base, uint32_t page, uint32_t id, uint32_t& child) {
    uint32_t begin = 0, count = 0;
    if (!Children(base, page, begin, count)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t item = 0, actual = 0;
        if (!Read(base, begin + i * 4, item) || !Field(base, item, 8, actual)) return false;
        if (actual == id) { child = item; return true; }
    }
    return false;
}
constexpr std::array<const char*, 3> pc_labels{"CONTROLS", "GRAPHICS", "CHEATS"};
constexpr uint32_t first_pc_id = 0x70;
constexpr uint32_t quit_pc_id = 0x73;

bool AppendAction(X86Context& original, uint8_t* base, uint32_t page, uint32_t id, const char* label) {
    std::array<uint8_t, 128> saved{};
    if (original.esp < saved.size() || !Read(base, original.esp - saved.size(), saved)) return false;
    const uint32_t scratch = original.esp - saved.size(), call_sp = scratch + 32;
    const uint32_t string_object = scratch + 48, text = scratch + 64;
    X86Context call;
    std::memcpy(&call, &original, sizeof(call));
    auto invoke = [&](uint32_t target, uint32_t receiver, std::initializer_list<uint32_t> args) {
        call.ecx = receiver; call.esp = call_sp;
        for (auto arg = args.end(); arg != args.begin();) {
            call.esp -= 4; const uint32_t value = *--arg;
            std::memcpy(base + call.esp, &value, 4);
        }
        call.esp -= 4;
        constexpr uint32_t return_marker = 0xfffffff0u;
        std::memcpy(base + call.esp, &return_marker, 4);
        x86_icall(call, base, target);
    };
    std::memcpy(base + text, label, std::strlen(label) + 1);
    invoke(0xb0be0, string_object, {text}); // Native ref-counted string from C text.
    uint32_t native_label = 0;
    std::memcpy(&native_label, base + string_object, sizeof(native_label));
    // This original action-row constructor consumes its by-value string.
    invoke(0x1c1b40, page, {id, native_label});
    std::memcpy(base + scratch, saved.data(), saved.size());
    return true;
}

void AppendOptions(X86Context& original, uint8_t* base, uint32_t page, bool pause) {
    uint32_t begin = 0, count = 0;
    constexpr std::array<uint32_t, 4> main_ids{0x13, 0x18, 0x19, 0x1a};
    constexpr std::array<uint32_t, 3> pause_ids{0x3a, 0x3b, 0x3c};
    const uint32_t original_count = pause ? pause_ids.size() : main_ids.size();
    if (!Children(base, page, begin, count) || count != original_count) return;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t row = 0, id = 0;
        if (!Read(base, begin + i * 4, row) || !Field(base, row, 8, id) ||
            id != (pause ? pause_ids[i] : main_ids[i])) return;
    }
    // Pause Options already owns the localized Cheats row3A; reuse it below.
    const uint32_t added_count = pause ? 2u : uint32_t(pc_labels.size());
    for (uint32_t i = 0; i < added_count; ++i)
        if (!AppendAction(original, base, page, first_pc_id + i, pc_labels[i])) return;
    static std::atomic<unsigned> reports{0};
    if (diag::Enabled && reports.load(std::memory_order_relaxed) < 8 && reports.fetch_add(1, std::memory_order_relaxed) < 8)
        LOGR("MENU native_pc_options parent=%02X rows_added=%u", pause ? 0x39 : 0x12, added_count);
}

void AppendQuit(X86Context& original, uint8_t* base, uint32_t page) {
    constexpr std::array<uint32_t, 6> ids{3, 8, 0xd, 0xf, 0x12, 0x1b};
    uint32_t begin = 0, count = 0, id = 0;
    if (!Vtable(base, page, 0x28f724) || !Field(base, page, 8, id) || id != 2 ||
        !Children(base, page, begin, count) || count != ids.size()) return;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t row = 0;
        if (!Read(base, begin + i * 4, row) || !Field(base, row, 8, id) || id != ids[i]) return;
    }
    // Six original rows plus this action fit the original seven text widgets.
    AppendAction(original, base, page, quit_pc_id, "QUIT TO DESKTOP");
}
}  // namespace

bool MinorityMenuPresentationOwner(uint8_t* base, uint32_t& ui) {
    uint32_t manager = 0, candidate = 0;
    ui = 0;
    if (!Read(base, 0x2df858, manager) || Surface(base, manager, &candidate) == pc::MenuSurface::None) return false;
    ui = candidate;
    return true; // Presentation only: modal input ownership still uses RouteModal.
}

void MinorityOptionsBuild(X86Context& ctx, uint8_t* base) {
    uint32_t root = 0, id = 0, kind = 0, title = 0, main = 0, pause = 0, options = 0;
    if (!Field(base, ctx.esi, 0x7c, kind) || kind > 2 ||
        !Field(base, ctx.esi, 0x568, root) || !Field(base, root, 8, id) || id != 0) return;
    if (Child(base, root, 1, title) && Child(base, title, 2, main)) {
        if (Child(base, main, 0x12, options)) AppendOptions(ctx, base, options, false);
        AppendQuit(ctx, base, main);
    }
    if (Child(base, root, 0x31, pause) && Child(base, pause, 0x39, options))
        AppendOptions(ctx, base, options, true);
}

bool MinorityOptionsActivate(X86Context& ctx, uint8_t* base) {
    const bool native_cheats = ctx.ecx == 0x3a;
    const bool native_audio = ctx.ecx == 0x19 || ctx.ecx == 0x3c;
    const bool native_game = ctx.ecx == 0x18 || ctx.ecx == 0x3b;
    const bool quit = ctx.ecx == quit_pc_id;
    if (!native_game && !native_audio && !native_cheats && !quit && (ctx.ecx < first_pc_id || ctx.ecx >= first_pc_id + pc_labels.size())) return false;
    uint32_t manager = 0, ui = 0, page = 0, state = 0, selected = 0, begin = 0, count = 0, row = 0, id = 0;
    if (!Read(base, 0x2df858, manager)) return false;
    const auto surface = Surface(base, manager, &ui);
    if ((quit ? surface != pc::MenuSurface::Main :
         (surface != pc::MenuSurface::MainOptions && surface != pc::MenuSurface::PauseOptions)) || ui != ctx.esi ||
        !Field(base, ui, 0x56c, state) || state != 1 ||
        !Field(base, ui, 0x548, page) || page != ctx.eax ||
        !Field(base, ui, 0x54c, selected) || selected != ctx.ebp ||
        !Children(base, page, begin, count) || selected >= count ||
        !Read(base, begin + selected * 4, row) || row != ctx.edi ||
        !Vtable(base, row, (native_cheats || native_audio || native_game) ? 0x28f720 : 0x28f6bc) ||
        !Field(base, row, 8, id) || id != ctx.ecx ||
        (native_cheats && surface != pc::MenuSurface::PauseOptions)) return false;
    if (native_game) {
        if ((id==0x18) != (surface==pc::MenuSurface::MainOptions)) return false;
        pc::OpenSettings(pc::SettingsPage::Game,surface,ui,page);
        return true;
    }
    if (native_audio) {
        if ((id == 0x19) != (surface == pc::MenuSurface::MainOptions)) return false;
        pc::OpenSettings(pc::SettingsPage::Audio,surface,ui,page);
        return true;
    }
    if (quit) {
        uint32_t modal = 0;
        if (!RouteModal(base, ui, modal) || modal) return false;
        pc::QuitToDesktop(ui, page);
        // Consume even a failed post: native return0 would fade into this childless action row.
        return true;
    }
    constexpr std::array<pc::SettingsPage, 3> pages{
        pc::SettingsPage::Controls, pc::SettingsPage::Graphics, pc::SettingsPage::Cheats};
    pc::OpenSettings(native_cheats ? pc::SettingsPage::Cheats : pages[id - first_pc_id], surface, ui, page);
    // on_true jumps to the original consumed-action epilogue, retaining the
    // current native page, selected row, Back behavior and selection sound.
    return true;
}

bool MinorityOptionsCover(X86Context& ctx, uint8_t* base) {
    if (!pc::SettingsOpen()) return false;
    uint32_t manager = 0, ui = 0, special = 0, state = 0;
    if (!Read(base, 0x2df858, manager)) return false;
    const auto surface = Surface(base, manager, &ui);
    if (surface == pc::MenuSurface::None || ui != ctx.esi ||
        !Field(base, ui, 0x56c, state) || state != 1 || !Field(base, ui, 0xd4, special) || special) return false;
    for (uint32_t offset : {0x4fcu, 0x53cu, 0xaf4u}) {
        uint32_t dialog = 0; uint8_t active = 0;
        if (!Field(base, ui, offset, dialog) || !Field(base, dialog, 4, active) || active) return false;
    }
    // DC owns the native title/list text. D8 owns the menu texture group;
    // skip only this DC draw, retaining textures, footer and render epilogue.
    return true;
}

bool MinorityOptionsSelector(X86Context& ctx, uint8_t* base) {
    if (!pc::SettingsOpen()) return false;
    uint32_t manager = 0, ui = 0, selector = 0;
    if (!Read(base, 0x2df858, manager)) return false;
    Surface(base, manager, &ui);
    if (!Field(base, ui, 0xe0, selector) || selector != ctx.ecx || !Vtable(base, selector, 0x28f8c8)) return false;
    X86Context probe;
    std::memcpy(&probe, &ctx, sizeof(probe)); probe.esi = ui;
    return MinorityOptionsCover(probe, base);
}

void MinorityMenuPointer(X86Context& ctx, uint8_t* base) {
    if (pc::SettingsOpen()) return;
    uint32_t manager = 0, ui = 0, page = 0, state = 0, begin = 0, count = 0, total = 0, previous = 0;
    if (!Read(base, 0x2df858, manager)) return;
    const auto surface = Surface(base, manager, &ui);
    if (surface == pc::MenuSurface::None || ui != ctx.esi ||
        !Field(base, ui, 0x56c, state) || state != 1 ||
        !Field(base, ui, 0x548, page) || !Vtable(base, page, 0x28f724) ||
        !Children(base, page, begin, count) || !count || !Field(base, ui, 0x550, total) || total != count ||
        !Field(base, ui, 0x54c, previous) || previous >= count) return;
    pc::MenuPointer event;
    if (!pc::ConsumeMenuPointer(ui, page, 0, event)) return;
    // An actual keyboard/controller action owns this update. Drain the pointer
    // event without redirecting that action to a different hovered selection.
    if (ctx.eax != UINT32_MAX) return;
    for (uint32_t offset : {0x4fcu, 0x53cu, 0xaf4u}) {
        uint32_t dialog = 0; uint8_t active = 0;
        if (!Field(base, ui, offset, dialog) || !Field(base, dialog, 4, active) || active) return;
    }
    if (surface == pc::MenuSurface::Title) { if (event.select) ctx.eax=6; return; }
    if (event.back) { ctx.eax = 7; return; } // Native Back, including its existing confirmations.
    float viewport_w = 0, viewport_h = 0, viewport_x = 0, viewport_y = 0;
    if (!Read(base, 0x2bdd04, viewport_w) || viewport_w != 640.0f ||
        !Read(base, 0x2bdd08, viewport_h) || viewport_h != 480.0f ||
        !Read(base, 0x2efa84, viewport_x) || viewport_x != 0 ||
        !Read(base, 0x2efa88, viewport_y) || viewport_y != 0) return;
    struct Hit { uint32_t index; float w, h, x, y; };
    std::array<Hit, 7> hits{};
    uint32_t visible = 0, layout_count = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t row = 0, widget = 0; uint8_t available = 0, shown = 0;
        if (!Read(base, begin + i * 4, row) || !Field(base, row, 0x28, available)) return;
        if (!available) continue;
        if (visible == hits.size() || !Field(base, ui, 0xe4 + visible * 4, widget) ||
            !Vtable(base, widget, 0x28f940) || !Field(base, widget, 4, shown) || !shown) return;
        Hit& hit = hits[visible++]; hit.index = i;
        if (!Field(base, widget, 8, hit.w) || !Field(base, widget, 0xc, hit.h) ||
            !Field(base, widget, 0x10, hit.x) || !Field(base, widget, 0x14, hit.y) ||
            !std::isfinite(hit.w) || !std::isfinite(hit.h) || !std::isfinite(hit.x) || !std::isfinite(hit.y) ||
            hit.w <= 0 || hit.h <= 0 || hit.w > 1 || hit.h > 1) return;
    }
    if (!Field(base, ui, 0x77c, layout_count) || visible != layout_count) return;
    const float x = event.select ? event.select_x : event.x, y = event.select ? event.select_y : event.y;
    if ((!event.select && !event.moved) || !std::isfinite(x) || !std::isfinite(y) || x < 0 || x > 1 || y < 0 || y > 1) return;
    for (uint32_t i = 0; i < visible; ++i) {
        const auto& hit = hits[i];
        if (x < hit.x || x > hit.x + hit.w || y < hit.y || y > hit.y + hit.h) continue;
        std::memcpy(base + ui + 0x54c, &hit.index, sizeof(hit.index));
        if (event.select) ctx.eax = 6; // Continue through the original confirmation branch.
        return;
    }
}

static bool StoryIntro(uint8_t* base, uint32_t manager) {
    uint32_t active=0, outer=0, flow=0, phase=0;
    return Read(base,0x2df858,active) && active==manager && Read(base,manager,outer) && outer==1 &&
        Field(base,manager,8,flow) && Vtable(base,flow,0x2896bc) &&
        // Intro (0), Credits (3) and Special movie playback (4) share the
        // original 1C3367 stop/restore path. Never capture menu or level transitions.
        Read(base,0x2bce5c,phase) && (phase==0 || phase==3 || phase==4);
}

void MinorityStoryIntroKey(X86Context& ctx, uint8_t* base) {
    uint32_t manager=0;
    if(pc::StartupKeyFrame(Read(base,0x2df858,manager) && StoryIntro(base,manager)))
        ctx.esi=6; // Original 1C3367 selects movie stop and frontend restoration.
}

void MinorityAudioSync(X86Context& ctx, uint8_t* base) {
    uint32_t profile=0; pc::AudioValues values; uint8_t subtitles=0;
    if (!Read(base,0x2dbd0c,profile) || !profile || profile>UINT32_MAX-0x595 ||
        !Read(base,profile+0x588,values.volume) || !Read(base,profile+0x594,subtitles) || subtitles>1) return;
    for (auto v:values.volume) if (v<0 || v>10) return;
    values.subtitles=subtitles!=0;
    std::array<uint8_t,512> saved{};
    if (ctx.esp<saved.size() || !Read(base,ctx.esp-saved.size(),saved)) return;
    if (!pc::NativeAudioValues(values)) return;
    std::memcpy(base+profile+0x588,values.volume.data(),12);
    subtitles=values.subtitles;std::memcpy(base+profile+0x594,&subtitles,1);
    auto call=ctx;call.ecx=profile;call.esp-=4;
    constexpr uint32_t marker=0xfffffff0;
    std::memcpy(base+call.esp,&marker,4);
    // Original 3B2A0 applies SFX/music/voice levels to the native mixer categories.
    x86_icall(call,base,0x3b2a0);
    std::memcpy(base+ctx.esp-saved.size(),saved.data(),saved.size());
}

#include "menu_preferences.inc"

void MinorityGraphicsMenu(bool active, bool startup);
void MinorityMenuSurface(X86Context& ctx, uint8_t* base) {
    // Original flow_manager::render receives its settled manager in ECX.
    // Publish one snapshot, so the renderer cannot observe a temporary clear.
    uint32_t ui = 0, page = 0, modal = 0;
    const auto surface = Surface(base, ctx.ecx, &ui);
    uint32_t outer = 0, flow = 0, state = 0;
    uint32_t active_manager=0;
    const bool startup = Read(base,0x2df858,active_manager) && active_manager==ctx.ecx &&
        ((Read(base,ctx.ecx,outer) && outer==0) || StoryIntro(base,ctx.ecx));
    MinorityGraphicsMenu(surface != pc::MenuSurface::None, startup);
    if ((!Read(base, ctx.ecx, outer) || outer != 0) && !StoryIntro(base,ctx.ecx)) pc::StartupKeyFrame(false);
    pc::SetEscapeGameplay(Read(base, ctx.ecx, outer) && outer == 3 &&
        Field(base, ctx.ecx, 0x10, flow) && Vtable(base, flow, 0x2896e4) &&
        Field(base, flow, 0xc, state) && state == 3);
    if (surface == pc::MenuSurface::None || !Field(base, ui, 0x548, page) || !RouteModal(base, ui, modal))
        pc::SetMenu(pc::MenuSurface::None);
    else { pc::SetMenu(surface, ui, page, modal); MinorityAudioSync(ctx,base); MinorityPreferencesSync(ctx,base,ui); }
}

bool MinorityPauseEscape(X86Context& ctx, uint8_t* base) {
    uint32_t manager = 0, ui = 0;
    if (!Read(base, 0x2df858, manager)) return false;
    const auto surface = Surface(base, manager, &ui);
    if ((surface != pc::MenuSurface::Pause && surface != pc::MenuSurface::PauseOptions &&
         surface != pc::MenuSurface::PauseSubmenu) || ui != ctx.edi || !pc::ConsumePauseEscape(ui)) return false;
    // Skip the six outgoing UI-update arguments; continue through native close/resume.
    ctx.esp += 24;
    return true;
}

void MinorityStartupKey(X86Context& ctx, uint8_t* base) {
    uint32_t manager = 0, outer = 0, flow = 0, stage = 0;
    const bool active = Read(base, 0x2df858, manager) && Read(base, manager, outer) && outer == 0 &&
        Field(base, manager, 4, flow) && Vtable(base, flow, 0x289694) &&
        Read(base, 0x2bcfdc, stage) && stage >= 1 && stage <= 8;
    if (!pc::StartupKeyFrame(active)) return;
    if (stage == 3 || stage == 4) ctx.ebp = 6; // Native movie stop, cleanup and next stage.
    else if (stage == 2 || stage == 6 || stage == 8) {
        uint32_t timer = 0; float duration = 0;
        if (Read(base, 0x2ef868, timer) && Field(base, timer, 4, duration) && duration == 5.f) {
            float elapsed = 0;
            if (Read(base, timer, elapsed)) std::memcpy(base + timer, &duration, sizeof(duration));
        }
    }
}

void MinorityMenuExit(X86Context&, uint8_t*) {
    pc::SetEscapeGameplay(false);
    // Clear before potentially blocking shell/pause teardown or loading work.
    pc::ClearMenuPrompts();
    pc::SetMenu(pc::MenuSurface::None);
}

void MinorityMenuIdle(X86Context& ctx, uint8_t* base) {
    uint32_t manager=0,input=0,idle=0;
    if(!Read(base,0x2df858,manager))return;
    const auto surface=Surface(base,manager);
    const bool root=surface==pc::MenuSurface::Main || surface==pc::MenuSurface::Title;
    if((!root && surface!=pc::MenuSurface::MainOptions && surface!=pc::MenuSurface::MainSubmenu) ||
       !Read(base,0x2dbd0c,input) || ctx.eax!=input || !Field(base,input,0x18d0,idle))return;
    const bool activity=pc::ConsumeMenuActivity();
    if(root && !activity)return;
    // Reset the native accumulator before its original 60-second attract check.
    constexpr uint32_t zero=0;
    std::memcpy(base+input+0x18d0,&zero,sizeof(zero));
}
