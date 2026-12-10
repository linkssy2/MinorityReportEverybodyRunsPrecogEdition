#include "../src/game/storage.cpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000, 0);
uint32_t denied_page = UINT32_MAX;
unsigned page_checks = 0, reports = 0;
bool settings_open = false;
namespace mem {
bool IsCommitted(uint32_t address) {
    ++page_checks;
    return address >= 0x1000 && address < guest.size() && address != denied_page;
}
}
namespace pc { bool SettingsOpen() { return settings_open; } }
namespace logx { void Write(Level, const char*, ...) { ++reports; } }
template<class T> void W(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }
constexpr uint32_t ui = 0x1000, page = 0x3000, child = 0x4000, storage = 0x10000;
unsigned native_calls = 0;
unsigned empty_calls = 0;
bool empty_case = false;
void x86_icall(X86Context& ctx, uint8_t*, uint32_t target) {
    if (empty_case) {
        uint32_t arg = 0; std::memcpy(&arg, guest.data() + ctx.esp + 4, 4);
        const uint32_t targets[]{0x1bce70, 0xb0be0, 0xb0be0, 0x1b1380};
        CHECK(empty_calls < 4 && target == targets[empty_calls]);
        if (empty_calls == 0) CHECK(ctx.ecx == ui && arg == 7);
        if (empty_calls == 1 || empty_calls == 2) {
            CHECK(std::strcmp(reinterpret_cast<char*>(guest.data()+arg), empty_calls == 1 ? "No saved games found." : "Back") == 0);
            W(ctx.ecx, empty_calls);
        }
        if (empty_calls == 3) {
            CHECK(ctx.ecx == ui && arg == 1);
            uint32_t args[3]; std::memcpy(args,guest.data()+ctx.esp+8,sizeof(args));
            CHECK(args[0] == 2 && args[1] == 0 && args[2] == 0);
        }
        ++empty_calls; return;
    }
    CHECK(target == 0x1bce70 && ctx.ecx == ui);
    uint32_t arg = 0; std::memcpy(&arg, guest.data() + ctx.esp + 4, 4); CHECK(arg == 6);
    ++native_calls; W(storage + 0x4150, 7u); ctx.eax = 1;
}
void Setup(uint32_t parent = 0x27, uint32_t panel = 0x28) {
    std::fill(guest.begin(), guest.end(), 0); denied_page = UINT32_MAX; page_checks = 0; settings_open = false;
    W(ui + 0x7c, 0u); W(ui + 0x56c, 4u); W(ui + 0x574, uint8_t(1));
    W(ui + 0x548, page); W(page + 8, parent); W(ui + 0xabc, child); W(child + 8, panel);
    W(0x2ef6e0, storage); W(storage + 0x4150, UINT32_MAX); W(storage + 0x411c, uint8_t(1));
    W(ui + 0x4fc, 0x5000u); W(ui + 0x53c, 0x6000u); W(ui + 0xaf4, 0x7000u);
    W(ui + 0xac0, 1u); W(ui + 0xac4, 0u); W(child + 0x2c, 0x8000u); W(child + 0x30, 0x8004u);
    W(0x8000, 0x9000u); W(0x9018, uint8_t(1));
    W(storage + 0x20, uint8_t(1));
}
void Select(bool change, uint32_t action = UINT32_MAX) {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esi = ui; ctx.edx = action;
    X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx));
    if (change) expected.edx = 6;
    auto before = guest;
    MinorityStorageSelect(ctx, guest.data());
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && before == guest);
}
void Back(uint32_t selected, uint32_t expected_selected) {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esi = ui; ctx.edi = selected;
    X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx)); expected.edi = expected_selected;
    auto before = guest;
    MinorityStorageBack(ctx, guest.data());
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && before == guest);
}
int main() {
    for (uint32_t input : {UINT32_MAX, 6u}) {
        Setup(0xd,0xe); W(ui+0x56c,3u); W(storage+0x20,uint8_t(0));
        X86Context ctx{}; ctx.ebp=ui; ctx.esp=0x30000; W(ctx.esp+0x3c,input);
        auto before=guest; auto expected=ctx;
        W(ctx.esp+0x3c,UINT32_MAX); auto after=guest; guest=before;
        empty_case=true; empty_calls=0;
        CHECK(!MinorityStorageLoadReady(ctx,guest.data()));
        CHECK(empty_calls==4 && guest==after && std::memcmp(&ctx,&expected,sizeof(ctx))==0);
        empty_case=false;
    }
    Setup(0xd,0xe); Panel empty_panel{0xd,0xe,child,storage};
    CHECK(!EmptyLoad(guest.data(),empty_panel));
    W(storage+0x20,uint8_t(0)); CHECK(EmptyLoad(guest.data(),empty_panel));
    for(uint32_t i=0;i<8;++i) {
        W(storage+0x20+i*0x81c,uint8_t(1)); CHECK(!EmptyLoad(guest.data(),empty_panel));
        W(storage+0x20+i*0x81c,uint8_t(0));
    }
    W(storage+0x414d,uint8_t(1)); CHECK(!EmptyLoad(guest.data(),empty_panel));
    W(storage+0x414d,uint8_t(0));
    for(uint32_t error:{0xfffffff6u,0xfffffffeu,0xfffffff3u,1u}) {
        W(storage+0x4128,error); CHECK(!EmptyLoad(guest.data(),empty_panel));
    }
    auto slots = [](bool accept) {
        X86Context ctx{}; ctx.ebp = ui; ctx.esi = storage; ctx.eax = 2;
        auto before = guest; auto expected = ctx;
        CHECK(MinorityStorageSlotsReady(ctx, guest.data()) == accept);
        CHECK(guest == before && std::memcmp(&ctx,&expected,sizeof(ctx)) == 0);
    };
    Setup(0xd,0xe); W(ui+0x56c,3u); W(storage+0x4150,7u); W(storage+0x4154,2u); slots(true);
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{
        {storage+0x4154,0},{storage+0x4154,1},{storage+0x4154,3},{storage+0x4154,4},
        {storage+0x4150,8},{storage+0x4150,UINT32_MAX},{ui+0x56c,4},
        {page+8,0x27},{child+8,0x2c},{ui+0xac0,2},{0x5004,1},{0x6004,1},{0x7004,1}}) {
        Setup(0xd,0xe); W(ui+0x56c,3u); W(storage+0x4150,7u); W(storage+0x4154,2u);
        W(address,value); slots(false);
    }
    auto early = [](bool accept, uint32_t input = UINT32_MAX) {
        X86Context ctx{}; ctx.ebp = ui; ctx.esi = 0x7777; ctx.esp = 0x30000;
        W(ctx.esp + 0x3c, input);
        auto before = guest; auto expected = ctx; auto calls = native_calls;
        if (accept) { expected.esi = storage; const uint32_t op = 7; std::memcpy(before.data()+storage+0x4150,&op,4); }
        CHECK(MinorityStorageLoadReady(ctx, guest.data()) == accept);
        CHECK(native_calls == calls + accept && guest == before && std::memcmp(&ctx,&expected,sizeof(ctx)) == 0);
    };
    Setup(0xd,0xe); W(ui+0x56c,3u); early(true);
    for(uint32_t input:{2u,7u,8u}) { Setup(0xd,0xe); W(ui+0x56c,3u); early(false,input); }
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{
        {ui+0x56c,4},{page+8,0x27},{child+8,0x28},{ui+0xac0,2},{ui+0xac4,1},
        {storage+0x4150,7},{storage+0x411c,0},{0x9018,0},{0x5004,1},{0x6004,1},{0x7004,1}}) {
        Setup(0xd,0xe); W(ui+0x56c,3u); W(address,value); early(false);
    }
    Setup(); Select(true); // new/save flow
    Setup(0xd, 0xe); Select(true); // load flow
    Setup(); W(ui + 0x7c, 2u); Select(true); // second original UI storage owner
    for (uint32_t action : {0u, 2u, 6u, 7u, 8u, 11u}) {
        Setup(); Select(false, action); CHECK(page_checks == 0); // actual input wins
    }
    Setup(0x29, 0x2a); Select(false); Back(0x2a, 0x28);
    Setup(0x2b, 0x2c); Select(false); Back(0x2c, 0xe);
    for (auto [parent, panel] : std::vector<std::pair<uint32_t, uint32_t>>{
        {2, 0x28}, {0x27, 0xe}, {0xd, 0x28}, {0x29, 0x2c}, {0x2b, 0x2a},
        {0x31, 0x32}, {0x27, 0x2a}, {0xd, 0x2c}, {0x25, 0x26}}) {
        Setup(parent, panel); Select(false); Back(panel, panel);
    }
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
        {ui + 0x7c, 1}, {ui + 0x56c, 3}, {ui + 0x56c, 5}, {ui + 0x574, 0},
        {ui + 0xac0, 0}, {ui + 0xac0, 2}, {ui + 0xac4, UINT32_MAX}, {ui + 0xac4, 1},
        {child + 0x30, 0x8008}, {child + 0x2c, UINT32_MAX - 2}, {0x8000, 0},
        {ui + 0x548, 0}, {ui + 0xabc, 0}, {ui + 0xabc, UINT32_MAX - 2},
        {0x2ef6e0, 0}, {0x2ef6e0, UINT32_MAX - 0x4100}}) {
        Setup(); W(address, value); Select(false);
    }
    Setup(0x2b, 0x2c); W(storage + 0x414c, 1u); Back(0x2c, 0xe);
    Setup(0x29, 0x2a); W(storage + 0x414c, 1u); Back(0x2a, 0x28);
    for (uint32_t address : {storage + 0x4150, 0x5004u, 0x6004u, 0x7004u}) {
        Setup(); W(address, 1u); Select(false);
        Setup(0x29, 0x2a); W(address, 1u); Back(0x2a, 0x2a);
    }
    Setup(); W(storage + 0x411c, uint8_t(0)); Select(false);
    Setup(); W(0x9018, uint8_t(0)); Select(false);
    Setup(); settings_open = true; Select(false);
    Setup(0x29, 0x2a); W(storage + 0x4140, 1u); Back(0x2a, 0x2a);
    Setup(0x29, 0x2a); settings_open = true; Back(0x2a, 0x2a);
    Setup(); denied_page = 0x14000; Select(false);
    Setup(); W(ui + 0xabc, 0xaff6u); denied_page = 0xb000; Select(false); // split descriptor ID
    Setup(); Select(true); W(storage + 0x4150, 8u); Select(false); // native request blocks repeat
    W(storage + 0x4150, UINT32_MAX); W(page + 8, 0x29u); W(child + 8, 0x2au);
    Select(false); Back(0x2a, 0x28); // slot view never auto-selects; cancel skips picker
    for (int i = 0; i < 20; ++i) { Setup(); Select(true); }
    CHECK(reports == (diag::Enabled ? 8u : 0u));
    std::puts("PASS: sole PC backend selection, original user input, busy/error/modal/slot exclusion, Back routing, bounded logs and exact CPU/memory preservation");
}
