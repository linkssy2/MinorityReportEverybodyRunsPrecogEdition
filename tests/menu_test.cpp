// Exercise the production detector without running the game or changing guest state.
#include "../src/game/menu.cpp"
void MinorityGraphicsMenu(bool, bool) {}
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000, 0);
uint32_t denied_page = UINT32_MAX;
unsigned publications = 0;
uint32_t published_owner = 0, published_page = 0, published_modal = 0;
bool settings_open = false;
pc::MenuSurface published = pc::MenuSurface::None;
namespace mem {
bool IsCommitted(uint32_t address) {
    return address >= 0x1000 && address < guest.size() && address != denied_page;
}
}
namespace pc {
bool NativeMenuExchange(const NativeMenuState&,NativeMenuCommand&){return false;}
void NativeMenuResult(bool){}
bool ConsumeMenuActivity(){return settings_open;}
bool NativeAudioValues(AudioValues&) { return false; }
void SetEscapeGameplay(bool) {}
bool StartupKeyFrame(bool) { return false; }
bool ConsumePauseEscape(uint32_t) { return false; }
bool QuitToDesktop(uint32_t, uint32_t) { return false; }
void ClearMenuPrompts() {}
void SetMenu(MenuSurface menu, uint32_t owner, uint32_t page, uint32_t modal) {
    published = menu; published_owner = owner; published_page = page; published_modal = modal; ++publications;
}
bool SettingsOpen() { return settings_open; }
void OpenSettings(SettingsPage, MenuSurface, uint32_t, uint32_t) { CHECK(false); }
bool ConsumeMenuPointer(uint32_t, uint32_t, uint32_t, MenuPointer&) { return false; }
}
namespace logx { void Write(Level, const char*, ...) {} }
void x86_icall(X86Context&, uint8_t*, uint32_t) { CHECK(false); }
void W(uint32_t address, uint32_t value) { std::memcpy(guest.data() + address, &value, 4); }
void Main() {
    std::fill(guest.begin(), guest.end(), 0); denied_page = UINT32_MAX;
    W(0x2df858, 0x1000); W(0x1000, 1); W(0x1008, 0x2000); W(0x2000, 0x2896bc);
    W(0x2bce5c, UINT32_MAX); W(0x2ef7b4, 0x6000); W(0x6000, 0x3000);
    W(0x3548, 0x5000); W(0x5008, 2); guest[0x3574] = 1;
}
void Pause() {
    Main(); W(0x1000, 3); W(0x1010, 0x2000); W(0x1018, 0x7000);
    W(0x2000, 0x2896e4); W(0x200c, 5); W(0x2034, 0x3000);
    W(0x7000, 0x289640); W(0x5008, 0x31);
}
void Results(uint32_t panel_id = 0x41) {
    Pause(); W(0x200c, 0xf); W(0x1040, 0x8000); W(0x8000, 0x28967c);
    W(0x5000, 0x28f724); W(0x5008, 0x3f); W(0x356c, 4);
    W(0x3abc, 0x9000); W(0x9000, 0x28f720); W(0x9008, panel_id);
}
void Expect(pc::MenuSurface expected, uint32_t receiver = 0x1000,
            void (*hook)(X86Context&, uint8_t*) = MinorityMenuSurface) {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.ecx = receiver;
    const auto before = guest;
    std::array<uint8_t, sizeof(ctx)> saved{}; std::memcpy(saved.data(), &ctx, sizeof(ctx));
    publications = 0;
    hook(ctx, guest.data());
    CHECK(publications == 1 && published == expected);
    CHECK(guest == before && std::memcmp(saved.data(), &ctx, sizeof(ctx)) == 0);
}
int main() {
    using M = pc::MenuSurface;
    Main(); Expect(M::Main);
    W(0x2bce5c, 1); Expect(M::Main);
    W(0x2bce5c, 0); Expect(M::None); // startup/movie phase
    Main(); W(0x5008, 1); Expect(M::None); // Press START
    W(0x5000, 0x28f724); W(0x356c, 1); W(0x502c, 0xb000); W(0x5030, 0xb004);
    W(0xb000, 0xc000); W(0xc000, 0x28f724); W(0xc008, 2); Expect(M::Title);
    W(0xc008, 3); Expect(M::None); W(0xc008, 2);
    W(0x5030, 0xb008); Expect(M::None);
    Main(); W(0x5008, 1);
    W(0x5008, 3); Expect(M::None); // difficulty submenu
    Main(); W(0x5008, 0x12); Expect(M::MainOptions);
    Main(); W(0x5000, 0x28f724); W(0x5008, 0x1b); W(0x356c, 1); Expect(M::MainSubmenu);
    CHECK(published_owner == 0x3000 && published_page == 0x5000 && published_modal == 0);
    Main(); W(0x5000, 0x28f724); W(0x356c, 4); W(0x3abc, 0x8000); W(0x8000, 0x28f720); W(0x8008, 0x1f);
    Expect(M::MainSubmenu); CHECK(published_modal == 0x8000);
    W(0x34fc, 0x9000); guest[0x9004] = 1; Expect(M::MainSubmenu); CHECK(published_modal == 0x9000);
    W(0x353c, 0xa000); guest[0xa004] = 1; Expect(M::None); CHECK(published_modal == 0);
    guest[0xa004] = 0; W(0x3af4, 0xa000); guest[0xa004] = 1; Expect(M::None);
    Main(); W(0x3abc, 0x8000); Expect(M::None); // native modal
    Main(); guest[0x3574] = 0; Expect(M::None);
    Main(); guest[0x2ef7b8] = 1; Expect(M::None); // alternate/debug frontend
    Main(); W(0x2000, 0x2896fc); Expect(M::None); // fake shell
    Main(); W(0x2ef7b4, 0); Expect(M::None);
    Main(); W(0x3548, 0); Expect(M::None);
    Main(); W(0x2df858, 0x8000); Expect(M::None); // another manager
    Pause(); Expect(M::Pause);
    W(0x5008, 0x39); Expect(M::PauseOptions);
    W(0x200c, 3); Expect(M::None); // gameplay resumed
    Pause(); W(0x5008, 0x33); Expect(M::None); // black market submenu
    Pause(); W(0x5008, 0x3b); Expect(M::None); // another native submenu
    Pause(); W(0x5000, 0x28f724); W(0x5008, 0x33); W(0x356c, 1); Expect(M::PauseSubmenu);
    // Original Combat Maneuvers Back retains ABC through state 5 -> 0 -> 1.
    // A completed list must publish its own route, not the retained panel.
    for (bool pause : {false, true}) {
        if (pause) Pause(); else Main();
        W(0x5000, 0x28f724); W(0x356c, 4); W(0x3abc, 0x8000);
        W(0x8000, 0x28f720); W(0x8008, pause ? 0x38 : 0x1f);
        Expect(pause ? M::PauseSubmenu : M::MainSubmenu); CHECK(published_modal == 0x8000);
        for (uint32_t transition : {5u, 0u, 3u}) { W(0x356c, transition); Expect(M::None); }
        W(0x356c, 1); Expect(pause ? M::Pause : M::Main); CHECK(published_modal == 0);
        W(0x5008, pause ? 0x39 : 0x12); Expect(pause ? M::PauseOptions : M::MainOptions); CHECK(published_modal == 0);
        W(0x5008, pause ? 0x33 : 0x1b); Expect(pause ? M::PauseSubmenu : M::MainSubmenu); CHECK(published_modal == 0);
        W(0x34fc, 0x9000); guest[0x9004] = 1;
        Expect(pause ? M::PauseSubmenu : M::MainSubmenu); CHECK(published_modal == 0x9000);
        W(0x353c, 0xa000); guest[0xa004] = 1; Expect(M::None);
    }
    Pause(); guest[0x2ef8b0] = 1; Expect(M::None);
    Pause(); W(0x7000, 0x28962c); Expect(M::None); // legacy pause
    Pause(); guest[0x2016] = 2; Expect(M::None); // original renderer skips this flow
    Pause(); W(0x2000, 0); Expect(M::None);
    Pause(); W(0x2034, 0); Expect(M::None);
    Pause(); W(0x1000, 0xffffffff); Expect(M::None);
    Main(); Expect(M::None, 0);
    Main(); Expect(M::None, UINT32_MAX - 1);
    Main(); W(0x6000, UINT32_MAX - 2); Expect(M::None);
    Main(); W(0x3548, UINT32_MAX - 4); Expect(M::None);
    Main(); denied_page = 0x3000; Expect(M::None);
    Main(); W(0x3548, 0x6ff6); denied_page = 0x7000; Expect(M::None); // page-crossing id
    Main(); Expect(M::None, 0x1000, MinorityMenuExit);
    for (uint32_t id : {0x40u, 0x41u, 0x42u, 0x43u}) {
        Results(id); Expect(M::Results); CHECK(published_owner == 0x3000 && published_page == 0x5000 && published_modal == 0x9000);
    }
    Results(); guest[0x2ef8b0] = 1; Expect(M::Results); // Results renderer does not use pause alternate UI.
    for (auto [address, value] : std::vector<std::pair<uint32_t,uint32_t>>{
        {0x200c, 3}, {0x8000, 0x289640}, {0x1040, 0}, {0x5008, 0x31},
        {0x5000, 0x28f720}, {0x356c, 1}, {0x9008, 0x44}, {0x9000, 0x28f724}, {0x2016, 2}}) {
        Results(); W(address, value); Expect(M::None);
    }
    for (bool results : {false, true}) for (uint32_t offset : {0x53cu, 0xaf4u}) {
        if (results) Results(); else Pause();
        W(0x3000 + offset, 0xa000); guest[0xa004] = 1;
        const auto before = guest; uint32_t ui = 0;
        CHECK(MinorityMenuPresentationOwner(guest.data(), ui) && ui == 0x3000 && guest == before);
        Expect(M::None); // Presenting dialog glyphs must not grant pointer access underneath.
    }
    Main(); W(0x353c,0xa000);W(0xa000,0x28f988);guest[0xa004]=1;
    W(0x2ef6e0,0x10000);guest[0x1414c]=1;Expect(M::Main);CHECK(published_modal==0xa000);
    guest[0x1414c]=0;Expect(M::None);
    Results(); W(0x200c, 3); uint32_t presentation_owner = 0xdead;
    CHECK(!MinorityMenuPresentationOwner(guest.data(), presentation_owner) && !presentation_owner);
    // Activity/settings and native submenus reset only the native idle accumulator.
    auto idle_case = [&](bool reset, uint32_t receiver = 0x8000) {
        W(0x2dbd0c, 0x8000); W(0x98d0, 0x42700000); // 60 seconds
        auto expected = guest;
        if (reset) std::memset(expected.data() + 0x98d0, 0, 4);
        X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.eax = receiver;
        std::array<uint8_t, sizeof(ctx)> saved{}; std::memcpy(saved.data(), &ctx, sizeof(ctx));
        MinorityMenuIdle(ctx, guest.data());
        CHECK(guest == expected && std::memcmp(saved.data(), &ctx, sizeof(ctx)) == 0);
    };
    Main(); settings_open = false; idle_case(false);
    settings_open = true; idle_case(true);
    idle_case(false, 0x9000); // wrong original input-manager receiver
    Main(); W(0x5008, 1); idle_case(false); // Press START remains original
    Main(); W(0x5000,0x28f724);W(0x356c,1);W(0x5008, 3);settings_open=false;idle_case(true); // native submenu
    Main(); W(0x5008, 0x12); idle_case(true); // native Options cannot accumulate idle
    Main(); W(0x2bce5c, 5); idle_case(false); // attract movie already active
    Main(); W(0x3abc, 0x8000); idle_case(false); // native modal
    Main(); denied_page = 0x9000; idle_case(false);
    Pause(); idle_case(false);
    Main(); W(0x1000, 3); idle_case(false); // gameplay
    std::puts("PASS actual menu detector: main/pause roots, submenus, dialogs, gameplay/loading, invalid pointers/pages; one publication; context/memory preserved");
    std::puts("PASS attract idle reset: native frontend submenus or root activity + original input receiver; only idle field changes");
}
