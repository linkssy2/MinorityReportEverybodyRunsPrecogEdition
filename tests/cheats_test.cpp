#include "../src/game/cheats.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
uint32_t denied_page = UINT32_MAX;
unsigned page_checks = 0, calls = 0, reports = 0;
bool enabled = false, flip_during_build = false;
namespace mem {
bool IsCommitted(uint32_t address) {
    ++page_checks;
    return address >= 0x1000 && address < guest.size() && address != denied_page;
}
}
namespace pc { bool AlternateHeroesUnlocked() { return enabled; } }
namespace logx { void Write(Level, const char*, ...) { ++reports; } }
template<class T> void W(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }
template<class T = uint32_t> T R(uint32_t address) { T value; std::memcpy(&value, guest.data() + address, sizeof(value)); return value; }
constexpr uint32_t ui = 0x1000, frontend = 0x3000, root = 0x4000, title = 0x5000;
constexpr uint32_t main_page = 0x6000, special = 0x7000, heroes = 0x8000, profile = 0x10000;
constexpr uint32_t rows = 0x9000, name = 0x18000, stack = 0x20000;
constexpr std::array<uint32_t, 10> eligibility{0x190b, 0x190d, 0x190c, 0x190e, 0x190f, 0x1910, 0x1911, 0x1912, 0x1913, 0x1914};
void Link(uint32_t parent, uint32_t child) {
    W(parent + 0x2c, parent + 0x100); W(parent + 0x30, parent + 0x104); W(parent + 0x100, child);
}
void Setup(bool unlock = true) {
    std::fill(guest.begin(), guest.end(), 0); denied_page = UINT32_MAX; page_checks = calls = 0;
    enabled = unlock; flip_during_build = false;
    W(0x2ef7b4, frontend); W(frontend, ui); W(ui + 0x7c, 0u); W(ui + 0x574, uint8_t(1));
    W(ui + 0x548, special); W(ui + 0x54c, 0u); W(ui + 0x568, root);
    W(root + 8, 0u); W(title + 8, 1u); W(main_page + 8, 2u); W(special + 8, 0x1bu);
    Link(root, title); Link(title, main_page); Link(main_page, special); Link(special, heroes);
    W(heroes, 0x28f720u); W(heroes + 8, 0x1fu); W(heroes + 0x18, 4u); W(heroes + 0x1c, 1u);
    W(heroes + 0x2c, rows); W(heroes + 0x30, rows + 4); W(rows, 0xa000u); W(0xa014, UINT32_MAX);
    W(0x2dbd0c, profile); W(stack - 4, 0xaabbccddu);
    X86Context ctx{}; MinorityHeroesBegin(ctx, nullptr);
}
// Native contract model: original builder clears the vector, always adds John,
// then accepts byte[i] OR bit[i+6], with the production hook at each TEST CL.
// Original-XBE checker separately pins every branch, row ID and native callback.
void x86_icall(X86Context& ctx, uint8_t* base, uint32_t target) {
    CHECK(target == 0x1b6f90 && ctx.ecx == ui && ctx.esp == stack - 4);
    CHECK(R(stack - 4) == 0xfffffff0u); ++calls;
    const uint32_t old_esp = ctx.esp;
    MinorityHeroesBegin(ctx, base);
    uint32_t count = 1;
    W(rows, 0xa000u); W(0xa014, UINT32_MAX);
    for (unsigned i = 0; i < eligibility.size(); ++i) {
        ctx.eax = profile; ctx.esi = heroes;
        ctx.ecx = 0x12340000u | R<uint8_t>(profile + eligibility[i]);
        MinorityHeroesEligible(ctx, base);
        if (flip_during_build && i == 0) enabled = !enabled;
        if (uint8_t(ctx.ecx) || (R(profile + 0x5a8) & (1u << (i + 6)))) {
            const uint32_t row = 0xa000 + (i + 1) * 0x40;
            W(rows + count++ * 4, row); W(row + 0x14, row_ids[i + 1]);
        }
    }
    W(heroes + 0x30, rows + count * 4);
    // The hook must isolate every caller register, flag and x87/SIMD lane.
    std::memset(&ctx, 0x97, sizeof(ctx)); ctx.esp = old_esp + 4;
}
X86Context Context() {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx));
    ctx.esi = ui; ctx.eax = special; ctx.edi = heroes; ctx.esp = stack;
    return ctx;
}
void Refresh(bool should_call) {
    auto ctx = Context(); X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx));
    auto before = guest; const unsigned previous_calls = calls;
    MinorityHeroesRefresh(ctx, guest.data());
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0);
    CHECK(calls == previous_calls + unsigned(should_call));
    CHECK(R(stack - 4) == 0xaabbccddu);
    CHECK(std::memcmp(before.data() + profile, guest.data() + profile, 0x2000) == 0);
    CHECK(R(0x2ddb6c) == *reinterpret_cast<const uint32_t*>(before.data() + 0x2ddb6c));
    if (!should_call) CHECK(before == guest);
}
void Eligible(bool should_change) {
    auto ctx = Context(); ctx.esi = heroes; ctx.eax = profile; ctx.ecx = 0x12345600;
    X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx));
    if (should_change) expected.ecx = 0x12345601;
    auto before = guest;
    MinorityHeroesEligible(ctx, guest.data());
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && before == guest);
}
void SetHighlight(const char* hero) {
    W(ui + 0xabc, heroes); W(ui + 0xac0, 11u); W(ui + 0xac4, 0u); W(0x2ddb6c, name);
    std::memset(guest.data() + name, 0, 32); std::memcpy(guest.data() + name, hero, std::strlen(hero));
}
void Highlight(uint32_t wanted) {
    auto ctx = Context(); X86Context expected; std::memcpy(&expected, &ctx, sizeof(ctx));
    auto before = guest; std::memcpy(before.data() + ui + 0xac4, &wanted, 4);
    MinorityHeroesHighlight(ctx, guest.data());
    CHECK(std::memcmp(&expected, &ctx, sizeof(ctx)) == 0 && before == guest);
}
int main() {
    Setup(false); Eligible(false); CHECK(page_checks == 0);
    Setup(); Eligible(true);
    Setup(); W(0x2dbd0c, profile + 0x100u); Eligible(false);
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
        {heroes, 0x28f6bc}, {heroes + 8, 0x1e}, {heroes + 0x18, 3}, {heroes + 0x1c, 2}, {0x2dbd0c, 0}}) {
        Setup(); W(address, value); Eligible(false);
    }
    Setup(); denied_page = heroes; Eligible(false);
    Setup(); Refresh(true); CHECK(R(heroes + 0x30) == rows + 44);
    // All ten native rows and highlight ordinals, including Nara's authored alias.
    for (unsigned i = 0; i < hero_names.size(); ++i) { SetHighlight(hero_names[i]); Highlight(i + 1); }
    SetHighlight("not_a_native_hero"); Highlight(0);
    // Disabling removes only host eligibility; native byte/bit unlocks remain.
    W(profile + eligibility[1], uint8_t(1)); W(profile + 0x5a8, 1u << 13);
    enabled = false; Refresh(true);
    CHECK(R(heroes + 0x30) == rows + 12 && R(R(rows + 4) + 0x14) == 9 && R(R(rows + 8) + 0x14) == 14);
    const auto hero_before = R(0x2ddb6c); CHECK(hero_before == name); // existing choice is not reset
    enabled = true; Refresh(true); CHECK(R(heroes + 0x30) == rows + 44);
    Setup(false); Refresh(true); CHECK(R(heroes + 0x30) == rows + 4); // native locked-menu singleton
    Setup(); flip_during_build = true; Refresh(true); CHECK(!enabled && R(heroes + 0x30) == rows + 44);
    Refresh(true); CHECK(enabled && R(heroes + 0x30) == rows + 4); // snapshot also coherent for off
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
        {frontend, ui + 4}, {ui + 0x7c, 2}, {ui + 0x574, 0}, {ui + 0x548, main_page},
        {special + 8, 2}, {heroes + 8, 0x1e}, {ui + 0x54c, 1}, {special + 0x30, special + 0x100},
        {special + 0x100, main_page}, {ui + 0x568, 0}, {root + 8, 1}, {root + 0x100, main_page},
        {title + 0x100, special}, {main_page + 0x100, heroes}, {root + 0x30, root + 0x100 + 516},
        {root + 0x2c, UINT32_MAX - 1}, {root + 0x30, root + 0x103}, {0x2ef7b4, UINT32_MAX - 1}}) {
        Setup(); W(address, value); Refresh(false);
    }
    Setup(); denied_page = stack - mem::kPage; Refresh(false);
    Setup(); denied_page = main_page; Refresh(false);
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
        {ui + 0xac0, 10}, {heroes + 0x30, rows + 40}, {0xa054, 8}, {ui + 0xabc, 0}, {0x2ddb6c, 0},
        {0x2ddb6c, UINT32_MAX - 8}, {heroes + 0x2c, UINT32_MAX - 40}}) {
        Setup(); Refresh(true); SetHighlight("hero_robot"); W(address, value); Highlight(0);
    }
    Setup(); Refresh(true); SetHighlight("hero_robot"); denied_page = name; Highlight(0);
    Setup(); Refresh(true); SetHighlight("hero_robot"); std::memset(guest.data() + name, 'a', 32); Highlight(0);
    Setup(false); SetHighlight("hero_robot"); page_checks = 0; Highlight(0); CHECK(page_checks == 0);
    Setup(); Refresh(true); SetHighlight("hero_robot"); W(0x2ddb6c, 0x18ff0u); denied_page = 0x19000; Highlight(0);
    for (int i = 0; i < 12; ++i) { Setup(); Refresh(true); }
    CHECK(reports == 8);
    std::puts("PASS: ten native eligibility predicates, coherent toggles, stale-roster refresh, original byte/bit unlock retention, all highlights, wrong-owner/range guards, bounded logs and full caller CPU preservation");
}
