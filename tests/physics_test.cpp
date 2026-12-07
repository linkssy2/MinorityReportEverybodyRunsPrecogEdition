#include "../src/game/physics.cpp"
#include <array>
#include <cstdio>
#include <limits>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000, 0);
bool enabled = true;
uint32_t denied_page = UINT32_MAX;
unsigned page_checks = 0, log_rows = 0;
namespace pc { bool PersistentPhysicsEnabled() { return enabled; } }
namespace mem {
bool IsCommitted(uint32_t address) {
    ++page_checks;
    return address >= 0x1000 && address < guest.size() && address != denied_page;
}
}
namespace logx { void Write(Level, const char*, ...) { ++log_rows; } }
void x86_icall(X86Context&, uint8_t*, uint32_t) { CHECK(false); }
template<class T> void W(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }

constexpr uint32_t entity = 0x10000, hero = 0x11000, body = 0x12000, controller = 0x13000;
constexpr uint32_t handle = (23u << 13) | (7u << 3) | 2;
X86Context ctx;
void Setup() {
    std::fill(guest.begin(), guest.end(), 0);
    enabled = true; denied_page = UINT32_MAX; page_checks = 0;
    std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esp = 0x30000; ctx.esi = entity; ctx.edi = controller;
    W(0x2df858, 0x1000u); W(0x1000, 3u); W(0x1010, 0x2000u);
    W(0x2000, 0x2896e4u); W(0x200c, 3u);
    W(0x2dafe8, 0x3000u); W(0x3110, hero);
    W(0x2dbc08, 0x4000u); W(0x4040, 0x3000u);
    W(0x2db9f8, 0x5000u); W(0x5000 + 0xa0 + 7 * 8, entity); W(0x5000 + 0xa4 + 7 * 8, 23u);
    W(entity + 0x134, handle); W(entity + 0x144, 0x04000000u);
    W(entity + 0x130, body); W(body + 0x130, 0x20u);
    W(entity + 0x13c, controller); W(controller, 0x287830u); W(controller + 0x44, entity);
    W(controller + 0x64, 0x22u); W(controller + 0x60, 3.0f);
    W(0x2dae7c, 0x14000u); W(0x14000, 1u);
    W(ctx.esp + 0x28, 0x14000u); W(ctx.esp + 0xc, 0x15000u); W(0x15008, handle);
    W(ctx.esp + 0x14, 0x11b97u); W(ctx.esp + 8, 0x5cc18u);
}
void Check(bool corpse, bool expected) {
    const auto before = guest;
    std::array<uint8_t, sizeof(ctx)> saved{}; std::memcpy(saved.data(), &ctx, sizeof(ctx));
    const bool result = corpse ? MinorityKeepCorpse(ctx, guest.data()) : MinorityKeepProp(ctx, guest.data());
    CHECK(result == expected);
    CHECK(guest == before); CHECK(std::memcmp(saved.data(), &ctx, sizeof(ctx)) == 0);
}
void Contact(bool expected) {
    const auto before = guest;
    std::array<uint8_t, sizeof(ctx)> saved{}; std::memcpy(saved.data(), &ctx, sizeof(ctx));
    unsigned logs_before = log_rows;
    MinorityPhysicsContact(ctx, guest.data());
    CHECK(guest == before); CHECK(std::memcmp(saved.data(), &ctx, sizeof(ctx)) == 0);
    CHECK(log_rows == logs_before + (expected && Tracing() ? 1u : 0u));
}
void ContactSetup() {
    Setup(); W(ctx.esp + 4, 0x156dc6u); W(ctx.esp + 0xa8, 0x2e25ccu); W(ctx.esp + 0xfc, 0x16000u);
    W(0x16004, hero); W(0x2e25cc + 0x14, entity); W(0x2e25cc, 0x17000u);
    W(0x17020, entity); W(0x17084, 0x18000u);
    W(0x18004, 0x19000u); W(0x18008, 500u); W(0x1800c, 2u);
    ctx.ecx = 0x18000; ctx.edx = 3; ctx.eax = 0x19000 + 2 * 0x9c;
}
void PoolSetup(uint32_t offset) {
    Setup(); enabled = false; ctx.ecx = kPropSystem + offset;
    const uint32_t tables[] = {0x28d65c, 0x28d858, 0x28d718, 0x28d724};
    ctx.eax = ctx.edx = tables[offset / 16];
    W(ctx.ecx, ctx.eax); W(ctx.esp, offset < 0x20 ? 60u : 500u);
    W(ctx.esp + 8, kPropSystem); W(ctx.esp + 12, 0x20292au);
}
void PoolCheck(bool expected) {
    auto before = guest; const auto saved = ctx;
    if (expected) {
        const uint32_t capacity = ctx.ecx < kPropSystem + 0x20 ? kPropCapacity : kContactCapacity;
        std::memcpy(before.data() + ctx.esp, &capacity, 4);
    }
    MinorityPhysicsPool(ctx, guest.data());
    CHECK(guest == before && std::memcmp(&saved, &ctx, sizeof(ctx)) == 0);
}
int main() {
    for (uint32_t offset : {0u, 0x10u, 0x20u, 0x30u}) {
        PoolSetup(offset); PoolCheck(true); // Startup capacity is independent of toggle state.
        PoolCheck(false); // Existing argument is not patched a second time.
        PoolSetup(offset); W(ctx.esp + 12, 0u); PoolCheck(false);
        PoolSetup(offset); W(ctx.esp + 8, kPropSystem + 1); PoolCheck(false);
        PoolSetup(offset); W(ctx.ecx, 0u); PoolCheck(false);
        PoolSetup(offset); W(ctx.esp, 5000u); PoolCheck(false);
        PoolSetup(offset); ctx.eax = ctx.edx = 0; PoolCheck(false);
        PoolSetup(offset); denied_page = ctx.esp & ~(mem::kPage - 1); PoolCheck(false);
    }
    PoolSetup(0); ctx.ecx += 1; PoolCheck(false);
    PoolSetup(0); ctx.esp = UINT32_MAX - 4; PoolCheck(false);
    PoolSetup(0); W(ctx.esp, 1800u); W(0x2b5e1c, 50u);
    {
        auto before = guest; const auto saved = ctx;
        uint32_t bytes = kContactCapacity * 36;
        std::memcpy(before.data() + ctx.esp, &bytes, 4);
        std::memcpy(before.data() + 0x2b5e1c, &kContactCapacity, 4);
        MinorityPhysicsEvents(ctx, guest.data());
        CHECK(guest == before && std::memcmp(&saved, &ctx, sizeof(ctx)) == 0);
        MinorityPhysicsEvents(ctx, guest.data()); CHECK(guest == before);
    }
    for (uint32_t count : {8191u, 8192u, 8193u}) {
        Setup(); ctx.edi = count; W(0x2b5e1c, 8192u); W(0x2b5e20, count);
        const auto before = guest; const auto saved = ctx;
        CHECK(MinorityPhysicsEventFull(ctx, guest.data()) == (count >= 8192));
        CHECK(guest == before && std::memcmp(&saved, &ctx, sizeof(ctx)) == 0);
    }
    Setup(); enabled = false; Check(true, false); Check(false, false); CHECK(page_checks == 0);
    Setup(); Check(true, true); Check(false, true);
    enabled = false; Check(true, false); Check(false, false); // original timers resume, no shadow state
    enabled = true;
    for (int i = 0; i < 100; ++i) { Check(true, true); Check(false, true); } // no accumulated mutation
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
         {0x1000, 1}, {0x1000, 5}, {0x2000, 0}, {0x200c, 1}, {0x200c, 5},
         {0x2dafe8, 0}, {0x4040, 0x6000}, {0x3110, 0}, {0x3110, entity},
         {0x5000 + 0xa0 + 7 * 8, hero}, {0x5000 + 0xa4 + 7 * 8, 24},
         {entity + 0x134, handle ^ 8}, {0x2db9f8, 0}, {0x2dbc08, UINT32_MAX - 0x10}}) {
        Setup(); W(address, value); Check(true, false); Check(false, false);
    }
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
         {0x30014, 0}, {0x30028, 0}, {0x2dae7c, 0}, {0x14000, 0}, {0x3000c, 0},
         {0x15008, handle ^ 0x2000}, {0x15010, 2}, {0x15010, 4}, {0x15010, 8},
         {entity + 0x144, 0}, {entity + 0x144, 0x0c000000}, {entity + 0x130, 0}, {body + 0x130, 0}}) {
        Setup(); W(address, value); Check(true, false);
    }
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
         {0x30008, 0}, {controller, 0}, {controller + 0x44, hero},
         {entity + 0x13c, 0}, {controller + 0x64, 0x20}}) {
        Setup(); W(address, value); Check(false, false);
    }
    for (float bad : {0.0f, -1.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()}) {
        Setup(); W(controller + 0x60, bad); Check(false, false);
    }
    Setup(); denied_page = entity; Check(true, false); Check(false, false);
    Setup(); ctx.esp = UINT32_MAX - 7; Check(true, false); Check(false, false);
    Setup(); ctx.edi = UINT32_MAX - 2; Check(false, false);
    Setup(); ctx.esi = UINT32_MAX - 2; Check(true, false);
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
         {0x30004, 0x1568fe}, {0x300a8, 0}, {0x16004, entity}, {0x17020, hero},
         {entity + 0x144, 0x08000000}, {0x18008, 2}, {0x18008, 8193}, {0x18004, UINT32_MAX - 1}}) {
        ContactSetup(); W(address, value); Contact(false);
    }
    ContactSetup(); ctx.ecx = 0; Contact(false);
    ContactSetup(); ctx.edx = 2; Contact(false);
    ContactSetup(); ctx.eax += 4; Contact(false);
    ContactSetup(); Contact(true);
    ContactSetup(); W(entity + 0x144, 0u); Contact(true); // living downed systems are traced too
    ContactSetup(); enabled = false; Contact(false); CHECK(page_checks == 0);
    std::puts("PASS: persistence default parity, original caller/handle/world/controller guards, toggle reversibility, full CPU/memory preservation and accepted hero-contact trace scope");
}
