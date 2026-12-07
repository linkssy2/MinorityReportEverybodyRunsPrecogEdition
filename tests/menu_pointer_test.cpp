#include "../src/game/menu.cpp"
void MinorityGraphicsMenu(bool, bool) {}
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
uint32_t denied_page = UINT32_MAX;
unsigned consumes = 0;
bool settings_open = false, pending = false, route_matches = true;
pc::MenuPointer pointer{};
namespace mem { bool IsCommitted(uint32_t address) { return address >= 0x1000 && address < guest.size() && address != denied_page; } }
namespace pc {
bool NativeMenuExchange(const NativeMenuState&,NativeMenuCommand&){return false;}
void NativeMenuResult(bool){}
bool ConsumeMenuActivity(){return settings_open;}
bool NativeAudioValues(AudioValues&) { return false; }
void ClearMenuPrompts() {}
void SetMenu(MenuSurface, uint32_t, uint32_t, uint32_t) {}
bool SettingsOpen() { return settings_open; }
void OpenSettings(SettingsPage, MenuSurface, uint32_t, uint32_t) { CHECK(false); }
void SetEscapeGameplay(bool) {}
bool StartupKeyFrame(bool) { return false; }
bool ConsumePauseEscape(uint32_t) { return false; }
bool QuitToDesktop(uint32_t, uint32_t) { CHECK(false); return false; }
bool ConsumeMenuPointer(uint32_t owner, uint32_t descriptor, uint32_t modal, MenuPointer& out) {
    CHECK(owner == 0x1000 && descriptor == 0x4000 && modal == 0); ++consumes;
    if (!pending || !route_matches) return false;
    out = pointer; pending = false; return true;
}
}
namespace logx { void Write(Level, const char*, ...) {} }
void x86_icall(X86Context&, uint8_t*, uint32_t) { CHECK(false); }
template<class T> void W(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }
constexpr uint32_t ui = 0x1000, page = 0x4000, rows = 0x5000;
void Setup(bool pause = false, uint32_t page_id = 2) {
    std::fill(guest.begin(), guest.end(), 0); denied_page = UINT32_MAX; consumes = 0;
    settings_open = false; route_matches = true; pending = true; pointer = {0.62f, 0.32f, 0, 0, true, false, false};
    W(0x2df858, 0x2000u); W(0x2000, pause ? 3u : 1u); W(0x2008, 0x2100u); W(0x2010, 0x2200u);
    W(0x2018, 0x2300u); W(0x2100, 0x2896bcu); W(0x2200, 0x2896e4u); W(0x220c, 5u);
    W(0x2234, ui); W(0x2300, 0x289640u); W(0x2bce5c, UINT32_MAX); W(0x2ef7b4, 0x2400u); W(0x2400, ui);
    W(ui + 0x548, page); W(ui + 0x54c, 0u); W(ui + 0x56c, 1u); W(ui + 0x574, uint8_t(1));
    W(ui + 0x550, 3u); W(ui + 0x77c, 3u); W(page, 0x28f724u); W(page + 8, page_id);
    W(page + 0x2c, rows); W(page + 0x30, rows + 12);
    W(ui + 0x4fc, 0x2500u); W(ui + 0x53c, 0x2600u); W(ui + 0xaf4, 0x2700u);
    W(0x2bdd04, 640.0f); W(0x2bdd08, 480.0f); W(0x2efa84, 0.0f); W(0x2efa88, 0.0f);
    for (uint32_t i = 0; i < 3; ++i) {
        const uint32_t row = 0x6000 + i * 64, widget = 0x20000 + i * 256;
        W(rows + i * 4, row); W(row + 8, i + 3); W(row + 0x28, uint8_t(1));
        W(ui + 0xe4 + i * 4, widget); W(widget, 0x28f940u); W(widget + 4, uint8_t(1));
        W(widget + 8, 0.2f); W(widget + 0xc, 0.04f); W(widget + 0x10, 0.6f); W(widget + 0x14, 0.1f + i * 0.1f);
    }
}
void Expect(uint32_t index, uint32_t action = UINT32_MAX, uint32_t incoming = UINT32_MAX, uint32_t receiver = ui) {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esi = receiver; ctx.eax = incoming;
    X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx)); expected.eax = action;
    auto memory = guest; std::memcpy(memory.data() + ui + 0x54c, &index, sizeof(index));
    MinorityMenuPointer(ctx, guest.data());
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && guest == memory);
}
int main() {
    auto title = [] {
        Setup(false, 1); W(ui + 0x550, 1u); W(ui + 0x77c, 1u); W(page + 0x30, rows + 4);
        W(0x6000, 0x28f724u); W(0x6008, 2u);
        pointer.select = true; pointer.select_x = .62f; pointer.select_y = .12f;
    };
    title(); Expect(0, 6); CHECK(consumes == 1 && !pending);
    title(); pointer.select_x=-1;pointer.select_y=-1;Expect(0,6); // Any-key edge has no mouse hitbox.
    title(); W(0x6008, 3u); Expect(0); CHECK(consumes == 0);
    title(); W(ui + 0x56c, 0u); Expect(0); CHECK(consumes == 0);
    title(); W(0x2000, 3u); Expect(0); CHECK(consumes == 0); // no title route in pause
    auto quit_row = [] {
        Setup(); W(ui + 0x550, 7u); W(ui + 0x77c, 7u); W(page + 0x30, rows + 7 * 4);
        for (uint32_t i = 0; i < 7; ++i) {
            const uint32_t row = 0x6000 + i * 64, widget = 0x20000 + i * 256;
            W(rows + i * 4, row); W(row + 8, i == 6 ? quit_pc_id : i + 3); W(row + 0x28, uint8_t(1));
            W(ui + 0xe4 + i * 4, widget); W(widget, 0x28f940u); W(widget + 4, uint8_t(1));
            W(widget + 8, .3f); W(widget + 0xc, .04f); W(widget + 0x10, .5f); W(widget + 0x14, .1f + i * .09f);
        }
        pointer.x = pointer.select_x = .62f; pointer.y = pointer.select_y = .66f;
    };
    quit_row(); Expect(6); // Hover selects the native seventh row but cannot activate it.
    quit_row(); pointer.select = true; Expect(6, 6); CHECK(!pending);
    quit_row(); pointer.select = true; Expect(0, 6, 6); CHECK(!pending); // Controller/keyboard action keeps its selection.
    for (auto [pause, id] : std::vector<std::pair<bool, uint32_t>>{{false,2},{false,0x12},{false,0x1b},{false,3},{true,0x31},{true,0x39},{true,0x33}}) {
        Setup(pause, id); Expect(2); CHECK(!pending && consumes == 1);
        pointer.y = 0.12f; Expect(2); // drained event cannot replay
        Setup(pause, id); W(ui + 0xabc, 0x8000u); // Native panel pointer remains after Back.
        pointer.select = true; pointer.select_x = .62f; pointer.select_y = .22f;
        Expect(1, 6); CHECK(!pending && consumes == 1);
        Setup(pause, id); W(ui + 0xabc, 0x8000u); pointer.back = true;
        Expect(0, 7); CHECK(!pending && consumes == 1);
        Setup(pause, id); W(ui + 0xabc, 0x8000u); route_matches = false;
        Expect(0); CHECK(pending); // A stale panel-owned event cannot select the list.
    }
    Setup(); pointer.moved = false; Expect(0); // keyboard highlight is not pulled back by a stationary mouse
    Setup(); pointer.select = true; pointer.select_x = 0.62f; pointer.select_y = 0.22f; Expect(1, 6); // click position, not latest motion
    Setup(); pointer.select = true; pointer.select_x = 0.1f; pointer.select_y = 0.1f; Expect(0); // no click-through from blank area
    Setup(); pointer.back = true; Expect(0, 7);
    Setup(); pointer.select = pointer.back = true; Expect(0, 7); // deterministic Back priority
    Setup(); pointer.select = true; Expect(0, 4, 4); CHECK(!pending); // actual controller action wins and pointer edge is drained
    Setup(); pointer.x = 0.1f; Expect(0);
    Setup(); pointer.x = std::numeric_limits<float>::quiet_NaN(); Expect(0);
    Setup(); pointer.y = 1.1f; Expect(0);
    Setup(); route_matches = false; Expect(0);
    Setup(); settings_open = true; Expect(0); CHECK(consumes == 0);
    Setup(); Expect(0, UINT32_MAX, UINT32_MAX, ui + 4); CHECK(consumes == 0);
    // Visible widget ordinal differs from descriptor index when an original row is hidden.
    Setup(); W(0x6040 + 0x28, uint8_t(0)); W(ui + 0x77c, 2u); pointer.y = 0.22f; Expect(2);
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
        {ui + 0x56c, 4}, {ui + 0x574, 0}, {ui + 0x550, 2}, {ui + 0x54c, 3},
        {page, 0x28f720}, {page + 0x30, rows + 11}, {page + 0x30, rows + 516}, {page + 8, 1},
        {ui + 0x77c, 2}, {ui + 0xe4, UINT32_MAX - 8}, {0x20000, 0x28f8c8}, {0x20004, 0},
        {0x2504, 1}, {0x2604, 1}, {0x2704, 1}}) {
        Setup(); W(address, value); const uint32_t wanted = address == ui + 0x54c ? value : 0u; Expect(wanted);
    }
    for (auto [address, value] : std::vector<std::pair<uint32_t, float>>{
        {0x2bdd04, 512}, {0x2bdd08, 512}, {0x2efa84, 1}, {0x2efa88, 1},
        {0x20008, 0}, {0x2000c, -1}, {0x20010, std::numeric_limits<float>::quiet_NaN()}}) {
        Setup(); W(address, value); Expect(0);
    }
    Setup(); denied_page = 0x20000; Expect(0);
    Setup(true, 0x31); W(0x220c, 3u); Expect(0); CHECK(consumes == 0);
    std::puts("PASS: actual native row hit bounds, hidden-row mapping, all normal menu surfaces, native Select/Back, separate click position, one-shot motion, controller priority, ownership/modal/viewport/finite-range guards and exact CPU/memory preservation");
}
