#include "game/physics.cpp"
#include "cpu/x86_ops.h"
#include <array>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x1000000, 0);
bool enabled = false;
unsigned failure = 0, allocations = 0, freed = 0;
uint32_t next_allocation = 0x400000;
std::map<uint32_t, uint32_t> blocks;
namespace pc { bool PersistentPhysicsEnabled() { return enabled; } }
namespace mem { bool IsCommitted(uint32_t p) { return p >= 0x1000 && p < guest.size(); } }
namespace logx {
void Write(Level, const char* fmt, ...) {
    va_list args; va_start(args, fmt); std::vfprintf(stdout, fmt, args); va_end(args); std::putchar('\n');
}
}
template<class T> void W(uint32_t p, T value) { std::memcpy(guest.data() + p, &value, sizeof(value)); }
uint32_t R(uint32_t p) { uint32_t value; std::memcpy(&value, guest.data() + p, 4); return value; }
X86_FUNC(sub_0015BB80); X86_FUNC(sub_00153140); X86_FUNC(sub_001531B0);
X86_FUNC(sub_0015C860); X86_FUNC(sub_0009D180); X86_FUNC(sub_0009D1C0);
X86_FUNC(sub_0015A400); X86_FUNC(sub_0015A090); X86_FUNC(sub_0015BD10); X86_FUNC(sub_002056D0);
X86_FUNC(sub_00151F60); X86_FUNC(sub_0015C7E0);
unsigned overflow_reports = 0;
X86_FUNC(sub_001D6290) { ++overflow_reports; ctx.esp += 4; }
X86_FUNC(sub_001F2F37) {
    const auto size = R(ctx.esp + 4); CHECK(size && next_allocation + size + 64 < guest.size());
    if (++allocations == failure) { ctx.eax = 0; ctx.esp += 4; return; }
    const auto result = next_allocation; next_allocation += (size + 127) & ~63u;
    blocks[result] = size;
    std::fill(guest.begin() + result, guest.begin() + result + size, 0xcd);
    std::fill(guest.begin() + result + size, guest.begin() + result + size + 32, 0xa5);
    ctx.eax = result; ctx.esp += 4;
}
X86_FUNC(sub_001F2BCD) { CHECK(blocks.erase(R(ctx.esp + 4)) == 1); ++freed; ctx.esp += 4; }
X86_FUNC(sub_000286D0) {
    CHECK(R(ctx.esp + 4) == 3 && R(ctx.ecx - 4) == kPropCapacity);
    CHECK(blocks.erase(ctx.ecx - 4) == 1); ++freed; ctx.esp += 8;
}
void x86_icall(X86Context& ctx, uint8_t* base, uint32_t target) {
    switch (target) {
        case 0x153140: sub_00153140(ctx, base); return;
        case 0x15c860: sub_0015C860(ctx, base); return;
        case 0x9d180: sub_0009D180(ctx, base); return;
        case 0x9d1c0: sub_0009D1C0(ctx, base); return;
        default: CHECK(false);
    }
}
void Canaries() {
    for (auto [address, size] : blocks)
        for (unsigned i = 0; i < 32; ++i) CHECK(guest[address + size + i] == 0xa5);
}
X86Context Context(uint32_t ecx = kPropSystem) {
    X86Context ctx{}; ctx.esp = 0x300000; ctx.ecx = ecx;
    ctx.esi = 0x11111111; ctx.edi = 0x22222222; ctx.ebx = 0x33333333; ctx.ebp = 0x44444444;
    W(ctx.esp, 0x20292au); return ctx;
}
int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc > 1) failure = static_cast<unsigned>(std::atoi(argv[1]));
    W(0x28d65c, 0x153140u); W(0x28d858, 0x15c860u); W(0x28d718, 0x9d180u); W(0x28d724, 0x9d1c0u);
    auto ctx = Context();
    sub_0015BB80(ctx, guest.data());
    CHECK(ctx.esp == 0x300004 && ctx.eax == kPropSystem && ctx.ebx == 0x33333333 && ctx.esi == 0x11111111 && ctx.edi == 0x22222222);
    CHECK(allocations == 5 && blocks.size() == 5);
    uint32_t bytes = 0; for (auto [p, size] : blocks) bytes += size;
    CHECK(bytes == 3358724 && R(0x2e0cf4) == bytes - 4);
    CHECK(R(kPropSystem + 8) == 1024 && R(kPropSystem + 0x18) == 1024);
    CHECK(R(kPropSystem + 0x28) == 8192 && R(kPropSystem + 0x38) == 8192);
    const uint32_t bodies = R(kPropSystem + 4), slots = R(kPropSystem + 0x14), events = R(0x2b5e18);
    for (unsigned i = 0; i < 1024; ++i) {
        CHECK(R(slots + i * 0x5c + 8) == bodies + i * 0x154);
        CHECK(R(bodies + i * 0x154) == slots + i * 0x5c);
        CHECK(guest[slots + i * 0x5c + 12] == 0 && guest[bodies + i * 0x154 + 0x130] == 0);
        ctx = Context(); sub_0015A400(ctx, guest.data());
        CHECK(ctx.eax == slots + i * 0x5c && ctx.esp == 0x300004);
        W(ctx.eax + 12, uint8_t(1));
    }
    ctx = Context(); sub_0015A400(ctx, guest.data()); CHECK(ctx.eax == 0 && R(kPropSystem + 0x1c) == 1024);
    W(slots + 777 * 0x5c + 12, uint8_t(0));
    ctx = Context(); sub_0015A400(ctx, guest.data()); CHECK(ctx.eax == slots + 777 * 0x5c);
    for (uint32_t offset : {0x20u, 0x30u}) {
        W(kPropSystem + offset + 12, 8191u);
        const unsigned words = offset == 0x20 ? 9 : 6;
        auto append = [&] {
            auto call = Context(kPropSystem + offset);
            for (unsigned i = 1; i <= words; ++i) W(call.esp + 4 * i, 0x20000u);
            if (offset == 0x20) sub_00151F60(call, guest.data()); else sub_0015C7E0(call, guest.data());
            CHECK(call.esp == 0x300004 + 4 * words);
        };
        append(); CHECK(R(kPropSystem + offset + 12) == 8192); Canaries();
        const auto before = overflow_reports; append();
        CHECK(overflow_reports == before + 1 && R(kPropSystem + offset + 12) == 8192); Canaries();
    }
    // Execute the real pair collector up to capacity, overflow, and an existing-pair update at capacity.
    constexpr uint32_t contact = 0x10000, body = 0x11000;
    W(contact, body); W(body, 0x123456u); W(contact + 0x94, 1.0f);
    auto event = [&](uint32_t pair) {
        W(contact + 0x44, pair); auto call = Context(); W(call.esp + 4, contact);
        sub_0015A090(call, guest.data()); CHECK(call.esp == 0x300004 && R(0x2df818) == 0);
    };
    for (unsigned i = 0; i < 8192; ++i) event(i + 1);
    CHECK(R(0x2b5e20) == 8192); Canaries(); event(8193); CHECK(R(0x2b5e20) == 8192); Canaries();
    W(contact + 0x94, 3.0f); event(4001);
    CHECK(R(events + 4000 * 36 + 32) == 0x40400000); CHECK(R(0x2b5e20) == 8192); Canaries();
    ctx = Context(); sub_0015BD10(ctx, guest.data()); CHECK(ctx.esp == 0x300004);
    ctx = Context(); sub_002056D0(ctx, guest.data()); CHECK(ctx.esp == 0x300004);
    CHECK(freed == 5 && blocks.empty() && R(0x2b5e1c) == 0 && R(kPropSystem + 0x18) == 0);
    std::puts("PASS: actual native allocation, all 1024 linked slots/reuse/full return, both 8192 constraint limits, 8192 pair events/overflow/update and all five frees; 3358724 allocated bytes");
}
