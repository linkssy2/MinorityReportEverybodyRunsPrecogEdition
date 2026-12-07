#include "../src/game/menu.cpp"
void MinorityGraphicsMenu(bool, bool) {}
#include <cstdio>
#include <cstdlib>
#include <tuple>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
uint32_t denied_page = UINT32_MAX, next_heap = 0x90000;
unsigned calls = 0, opens = 0, quits = 0;
bool quit_accepts = true;
bool settings_open = false;
pc::SettingsPage opened_page{};
pc::MenuSurface opened_surface{};
namespace mem {
bool IsCommitted(uint32_t address) { return address >= 0x1000 && address < guest.size() && address != denied_page; }
}
namespace pc {
NativeMenuCommand pending; NativeMenuState snapshot; bool applied=false;
bool NativeMenuExchange(const NativeMenuState& s,NativeMenuCommand& c){snapshot=s;c=pending;pending={};return c.kind!=0;}
void NativeMenuResult(bool success){applied=success;}
bool ConsumeMenuActivity(){return settings_open;}
bool audio_change=false;
bool NativeAudioValues(AudioValues& v) { if (!audio_change) return false; v.volume={7,4,9};v.subtitles=true;return true; }
void ClearMenuPrompts() {}
void SetMenu(MenuSurface, uint32_t, uint32_t, uint32_t) {}
bool SettingsOpen() { return settings_open; }
void OpenSettings(SettingsPage page, MenuSurface surface, uint32_t owner, uint32_t descriptor) {
    CHECK(owner == 0x1000 && (descriptor == 0x8000 || descriptor == 0x9000));
    ++opens; opened_page = page; opened_surface = surface;
}
void SetEscapeGameplay(bool) {}
bool StartupKeyFrame(bool) { return false; }
bool ConsumePauseEscape(uint32_t) { return false; }
bool QuitToDesktop(uint32_t owner, uint32_t descriptor) {
    CHECK(owner == 0x1000 && descriptor == 0x6000);
    ++quits; return quit_accepts;
}
bool ConsumeMenuPointer(uint32_t, uint32_t, uint32_t, MenuPointer&) { return false; }
}
namespace logx { void Write(Level, const char*, ...) {} }
template<class T> void W(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }
template<class T = uint32_t> T R(uint32_t address) { T value; std::memcpy(&value, guest.data() + address, sizeof(value)); return value; }
constexpr uint32_t ui = 0x1000, root = 0x4000, title = 0x5000, main_page = 0x6000;
constexpr uint32_t pause_page = 0x7000, main_options = 0x8000, pause_options = 0x9000, stack = 0x30000;
void Rows(uint32_t page, uint32_t id, std::initializer_list<uint32_t> items) {
    W(page, 0x28f724u); W(page + 8, id); W(page + 0x2c, page + 0x100);
    W(page + 0x30, page + 0x100 + uint32_t(items.size() * 4)); W(page + 0x34, page + 0x180);
    unsigned i = 0;
    for (uint32_t item : items) W(page + 0x100 + i++ * 4, item);
}
void Setup() {
    std::fill(guest.begin(), guest.end(), 0); denied_page = UINT32_MAX; calls = opens = 0; next_heap = 0x90000;
    settings_open = false; quits = 0; quit_accepts = true; W(ui + 0x7c, 0u); W(ui + 0x568, root); W(ui + 0x574, uint8_t(1));
    Rows(root, 0, {title, pause_page}); Rows(title, 1, {main_page});
    Rows(main_page, 2, {0xc000, 0xc040, 0xc080, 0xc0c0, main_options, 0xc100});
    unsigned main_index = 0;
    for (uint32_t id : {3, 8, 0xd, 0xf, 0x1b}) W(0xc008 + main_index++ * 0x40, id);
    Rows(pause_page, 0x31, {pause_options}); Rows(main_options, 0x12, {0xa000, 0xa040, 0xa080, 0xa0c0});
    Rows(pause_options, 0x39, {0xb000, 0xb040, 0xb080});
    unsigned i = 0; for (uint32_t id : {0x13, 0x18, 0x19, 0x1a}) W(0xa008 + i++ * 0x40, id);
    i = 0; for (uint32_t id : {0x3a, 0x3b, 0x3c}) W(0xb008 + i++ * 0x40, id);
    W(0xb000, 0x28f720u); W(0xb004, 0xb100u); W(0xb028, uint8_t(1));
    std::memcpy(guest.data() + 0xb104, "CHEATS", 7);
    std::fill(guest.begin() + stack - 128, guest.begin() + stack, 0x6c);
}
// Explicit native leaves model the original string and simple-action-row ABI.
// In production both targets execute the title's original allocator/refcount code.
void x86_icall(X86Context& ctx, uint8_t*, uint32_t target) {
    ++calls; CHECK(R(ctx.esp) == 0xfffffff0u);
    if (target == 0x3b2a0) { CHECK(ctx.ecx==0x10000); W(ctx.esp-40,0x1234u); ctx.esp+=4; }
    else if(target==0x27970){CHECK(ctx.ecx==0x15000 && R(ctx.esp+4)==1);ctx.esp+=8;}
    else if(target==0x50700){CHECK(ctx.ecx==0x14000 && R(ctx.esp+4)==6 && R(ctx.esp+8)==1);ctx.esp+=12;}
    else if(target==0x50860){CHECK(ctx.ecx==0x12000+3*0x44);ctx.esp+=4;}
    else if (target == 0xb0be0) {
        const uint32_t text = R(ctx.esp + 4), result = next_heap; next_heap += 64;
        const auto length = std::strlen(reinterpret_cast<const char*>(guest.data() + text)); CHECK(length < 16);
        W(result, uint16_t(length)); W(result + 2, uint16_t(1));
        std::memcpy(guest.data() + result + 4, guest.data() + text, length + 1);
        W(ctx.ecx, result); ctx.eax = ctx.ecx; ctx.esp += 8;
    } else {
        CHECK(target == 0x1c1b40 && (ctx.ecx == main_options || ctx.ecx == pause_options || ctx.ecx == main_page));
        const uint32_t id = R(ctx.esp + 4), label = R(ctx.esp + 8), row = next_heap; next_heap += 64;
        W(row, 0x28f6bcu); W(row + 4, label); W(row + 8, id); W(row + 0x28, uint8_t(1));
        const auto end = R(ctx.ecx + 0x30); W(end, row); W(ctx.ecx + 0x30, end + 4);
        ctx.esp += 12;
    }
    ctx.eax = 0xfeedface; ctx.ecx = 0x12345678; ctx.edx = 0x87654321; ctx.st[0] = -31.5;
}
X86Context Context() {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esi = ui; ctx.esp = stack; ctx.df = 0; return ctx;
}
void Build(unsigned expected_calls = 12) {
    auto ctx = Context(); X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx));
    const auto before = guest; const auto call_count = calls;
    MinorityOptionsBuild(ctx, guest.data());
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && calls == call_count + expected_calls);
    CHECK(std::memcmp(before.data() + stack - 128, guest.data() + stack - 128, 128) == 0);
    CHECK(std::memcmp(before.data() + ui, guest.data() + ui, 0x1000) == 0);
    CHECK(std::memcmp(before.data() + 0xa000, guest.data() + 0xa000, 0x2000) == 0); // every original row
    CHECK(std::memcmp(before.data() + 0xc000, guest.data() + 0xc000, 0x200) == 0); // original main-menu rows
    if (!expected_calls) CHECK(before == guest);
}
void Active(bool pause, uint32_t selection) {
    W(0x2df858, 0x2000u); W(0x2000, pause ? 3u : 1u); W(0x2008, 0x2100u); W(0x2010, 0x2200u);
    W(0x2018, 0x2300u); W(0x2100, 0x2896bcu); W(0x2200, 0x2896e4u); W(0x220c, 5u);
    W(0x2234, ui); W(0x2300, 0x289640u); W(0x2bce5c, UINT32_MAX); W(0x2ef7b4, 0x2400u); W(0x2400, ui);
    W(ui + 0x548, pause ? pause_options : main_options); W(ui + 0x54c, selection); W(ui + 0x56c, 1u);
    W(ui + 0x4fc, 0x2500u); W(ui + 0x53c, 0x2600u); W(ui + 0xaf4, 0x2700u);
}
void Activate(bool accepted, int id_override = -1) {
    auto ctx = Context(); ctx.eax = R(ui + 0x548); ctx.ebp = R(ui + 0x54c);
    ctx.edi = R(R(ctx.eax + 0x2c) + ctx.ebp * 4); ctx.ecx = id_override < 0 ? R(ctx.edi + 8) : id_override;
    X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx)); const auto before = guest; const auto old_opens = opens;
    const bool actual = MinorityOptionsActivate(ctx, guest.data());
    if (actual != accepted) std::fprintf(stderr, "activate parent=%X row=%X selected=%u state=%u modal=%X actual=%u expected=%u\n",
        R(ctx.eax + 8), ctx.ecx, ctx.ebp, R(ui + 0x56c), R(ui + 0xabc), unsigned(actual), unsigned(accepted));
    CHECK(actual == accepted);
    CHECK(opens == old_opens + unsigned(accepted && ctx.ecx != quit_pc_id));
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && before == guest);
}
void Cover(bool accepted, uint32_t receiver = ui) {
    auto ctx = Context(); ctx.esi = receiver;
    X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx)); const auto before = guest;
    CHECK(MinorityOptionsCover(ctx, guest.data()) == accepted);
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && before == guest);
}
int main() {
    Setup(); Build(); CHECK(R(main_options + 0x30) == main_options + 0x100 + 28);
    CHECK(R(pause_options + 0x30) == pause_options + 0x100 + 20);
    CHECK(R(main_page + 0x30) == main_page + 0x100 + 7 * 4);
    const auto quit_row = R(main_page + 0x100 + 6 * 4);
    CHECK(R(quit_row) == 0x28f6bc && R(quit_row + 8) == quit_pc_id && R<uint8_t>(quit_row + 0x28));
    CHECK(std::strcmp(reinterpret_cast<const char*>(guest.data() + R(quit_row + 4) + 4), "QUIT TO DESKTOP") == 0);
    Active(false, 6); W(ui + 0x548, main_page); Activate(true); CHECK(quits == 1);
    quit_accepts = false; Activate(true); CHECK(quits == 2); quit_accepts = true; Activate(true); CHECK(quits == 3);
    for (const uint32_t modal : {0x2504u, 0x2604u, 0x2704u}) {
        W(modal, uint8_t(1)); Activate(false); CHECK(quits == 3); W(modal, uint8_t(0));
    }
    W(ui + 0x56c, 4u); Activate(false); CHECK(quits == 3); W(ui + 0x56c, 1u);
    W(0x2000, 3u); Activate(false); CHECK(quits == 3); W(0x2000, 1u);
    for (bool pause : {false, true}) for (unsigned i = 0; i < (pause ? 2u : 3u); ++i) {
        const auto options = pause ? pause_options : main_options, index = (pause ? 3u : 4u) + i;
        const auto row = R(options + 0x100 + index * 4);
        CHECK(R(row) == 0x28f6bc && R(row + 8) == 0x70 + i);
        CHECK(std::strcmp(reinterpret_cast<const char*>(guest.data() + R(row + 4) + 4), pc_labels[i]) == 0);
        Active(pause, index); Activate(true);
        CHECK(opened_page == static_cast<pc::SettingsPage>(i));
        CHECK(opened_surface == (pause ? pc::MenuSurface::PauseOptions : pc::MenuSurface::MainOptions));
    }
    for(bool pause:{false,true}) {
        const auto row=pause?0xb080u:0xa080u; W(row,0x28f720u);
        Active(pause,2);Activate(true);CHECK(opened_page==pc::SettingsPage::Audio);
        W(row,0u);
    }
    for(bool pause:{false,true}) {
        const auto row=pause?0xb040u:0xa040u;W(row,0x28f720u);
        Active(pause,1);Activate(true);CHECK(opened_page==pc::SettingsPage::Game);W(row,0u);
    }
    W(0xa0c0,0x28f720u);Active(false,3);Activate(false);W(0xa0c0,0u);
    Active(true, 0); Activate(true);
    CHECK(opened_page == pc::SettingsPage::Cheats && opened_surface == pc::MenuSurface::PauseOptions);
    W(ui + 0xabc, 0xb000u); Activate(true); W(ui + 0xabc, 0u); // retained panel after native Back
    CHECK(R(pause_options + 0x100) == 0xb000 && R(0xb008) == 0x3a);
    unsigned cheats_rows = 0;
    for (uint32_t at = R(pause_options + 0x2c); at < R(pause_options + 0x30); at += 4) {
        const auto id = R(R(at) + 8); cheats_rows += id == 0x3a || id == 0x72;
    }
    CHECK(cheats_rows == 1);
    Build(0); // no duplicated entries if the same tree is seen again
    for (uint32_t index : {0u, 1u, 2u, 3u}) { Active(false, index); Activate(false); }
    for (uint32_t index : {1u, 2u}) { Active(true, index); Activate(false); }
    Active(false, 0); Activate(false, 0x3a);
    W(0xa000, 0x28f720u); W(0xa008, 0x3au); Activate(false);
    W(0xa000, 0u); W(0xa008, 0x13u);
    Active(true, 0); W(0xb000, 0x28f6bcu); Activate(false); W(0xb000, 0x28f720u);
    W(pause_options + 8, 0x31u); Activate(false); W(pause_options + 8, 0x39u);
    Active(false, 4); Activate(false, 0x73); Activate(false, 0x6f); Activate(false, 0x71);
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
        {ui + 0x56c, 2}, {ui + 0x574, 0}, {0x2bce5c, 5}, {0x2100, 0},
        {0x2400, ui + 4}, {main_options + 8, 2}, {main_options + 0x30, main_options + 0x100 + 16}}) {
        Setup(); Build(); Active(false, 4); W(address, value); Activate(false);
    }
    Setup(); Build(); Active(true, 3); W(0x220c, 3u); Activate(false);
    Setup(); Build(); Active(true, 3); guest[0x2216] = 2; Activate(false);
    Setup(); Build(); Active(true, 3); denied_page = pause_options; Activate(false);
    for (auto [address, value, expected_calls] : std::vector<std::tuple<uint32_t, uint32_t, unsigned>>{
        {ui + 0x568, 0, 0}, {ui + 0x7c, 3, 0}, {root + 8, 1, 0},
        {main_options + 0x30, main_options + 0x100 + 20, 6}, {0xa008, 0x1a, 6},
        {main_page + 0x30, main_page + 0x100 + 20, 10}, {0xc008, 4, 10},
        {root + 0x30, root + 0x102, 0}, {root + 0x2c, UINT32_MAX - 1, 0}}) {
        Setup(); W(address, value); Build(expected_calls);
    }
    Setup(); denied_page = stack - mem::kPage; Build(0);
    Setup(); W(ui + 0x7c, 1u); Build(); // original retail pause owner
    Setup(); W(ui + 0x7c, 2u); Build(); // other original UI owner retains tree contract
    for (bool pause : {false, true}) {
        Setup(); Build(); Active(pause, pause ? 3 : 4); Cover(false);
        settings_open = true; Cover(true); Cover(false, ui + 4);
        W(ui + 0xabc, 0xb000u); Cover(true); W(ui + 0xabc, 0u);
        for (uint32_t address : {ui + 0xd4, 0x2504u, 0x2604u, 0x2704u}) {
            W(address, 1u); Cover(false); W(address, 0u);
        }
        W(ui + 0x56c, 2u); Cover(false);
        W(ui + 0x56c, 4u); Cover(false);
        W(ui + 0x56c, 1u); W((pause ? pause_options : main_options) + 8, pause ? 0x31u : 2u); Cover(true);
        W((pause ? pause_options : main_options) + 8, pause ? 0x33u : 0x1bu); Cover(true);
    }
    Setup(); Active(false, 0); W(ui + 0x548, title); settings_open = true; Cover(true);
    W(ui + 0x56c, 4u); Cover(false);
    Setup(); Active(false, 0); W(ui + 0xe0, 0x2800u); W(0x2800, 0x28f8c8u); settings_open = true;
    auto selector = Context(); selector.ecx = 0x2800; auto saved_selector = selector; const auto saved_guest = guest;
    CHECK(MinorityOptionsSelector(selector, guest.data()));
    CHECK(std::memcmp(&selector, &saved_selector, sizeof(selector)) == 0 && guest == saved_guest);
    selector.ecx = 0x2840; CHECK(!MinorityOptionsSelector(selector, guest.data()));
    selector.ecx = 0x2800; W(0x2800, 0x28f940u); CHECK(!MinorityOptionsSelector(selector, guest.data()));
    W(0x2800, 0x28f8c8u); settings_open = false; CHECK(!MinorityOptionsSelector(selector, guest.data()));
    Setup(); W(0x2dbd0c,0x10000u);W(0x10588,10u);W(0x1058c,10u);W(0x10590,10u);
    auto audioctx=Context();auto audioexpected=audioctx;auto audio_before=guest;
    pc::audio_change=true;MinorityAudioSync(audioctx,guest.data());
    CHECK(calls==1 && R(0x10588)==7 && R(0x1058c)==4 && R(0x10590)==9 && R<uint8_t>(0x10594)==1);
    CHECK(std::memcmp(&audioctx,&audioexpected,sizeof(audioctx))==0);
    CHECK(std::memcmp(guest.data()+stack-512,audio_before.data()+stack-512,512)==0);
    auto afteraudio=guest;pc::audio_change=false;MinorityAudioSync(audioctx,guest.data());CHECK(calls==1 && guest==afteraudio);
    pc::audio_change=true;W(0x10588,11u);afteraudio=guest;MinorityAudioSync(audioctx,guest.data());CHECK(calls==1 && guest==afteraudio);
    W(0x10588,7u);denied_page=0x10000;afteraudio=guest;MinorityAudioSync(audioctx,guest.data());CHECK(calls==1 && guest==afteraudio);
    Setup();Active(false,0);
    W(0x2dbd0c,0x10000u);W(0x2dc080,0x11000u);W(0x11004,0x12000u);W(0x2dc084,0x14000u);
    W(0x2dbd1c,0x15000u);W(0x2ef97c,0x16000u);W(0x2e0cec,0x17000u);
    W(0x16000,0x100u);W(0x1701c,0x200u);W(0x28643c,1.25f);
    auto prefctx=Context();const auto prefexpected=prefctx;const auto beforeprefs=guest;
    pc::pending={1,0,0};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R(0x16000)==0x101);
    pc::pending={1,1,0};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R(0x1701c)==0x202);
    pc::pending={1,2,1};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R<uint8_t>(0x10595)==1);
    pc::pending={1,3,1};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R<uint8_t>(0x10596)==1);
    pc::pending={1,4,1};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R<uint8_t>(0x10598)==1);
    pc::pending={2,0,3};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R(0x1059c)==3 && R<float>(0x153b0)==1.25f);
    W(0x2aceb8+5*4,2u);W(0x2aceb8+23*4,3u);
    pc::pending={4,5,1};MinorityPreferencesSync(prefctx,guest.data(),ui);
    CHECK(pc::applied && R<uint8_t>(0x11904+5)==1 && R<uint8_t>(0x118e5+5)==1);
    pc::pending={4,5,0};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R<uint8_t>(0x118e5+5)==0);
    pc::pending={4,23,1};MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(pc::applied && R<uint8_t>(0x11904+23)==1 && R<uint8_t>(0x118e5+23)==1);
    CHECK(!std::memcmp(&prefctx,&prefexpected,sizeof(prefctx)));
    CHECK(!std::memcmp(guest.data()+stack-8192,beforeprefs.data()+stack-8192,8192));
    for(auto invalid: {pc::NativeMenuCommand{1,5,1},pc::NativeMenuCommand{1,0,2},pc::NativeMenuCommand{2,0,4},pc::NativeMenuCommand{3,0,4}}) {
        const auto before=guest;pc::pending=invalid;MinorityPreferencesSync(prefctx,guest.data(),ui);CHECK(!pc::applied&&guest==before);
    }
    std::puts("PASS: native main Quit to Desktop seventh row, modal/pause exclusion and close-post retry; one pause Cheats row, preserved Options, idempotence, dispatch and exact context/stack preservation");
}
