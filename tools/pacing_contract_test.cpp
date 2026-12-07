// Executes the production hook with host settings/log stubs; no game launch.
#include "../src/game/pacing.cpp"
#include <array>
#include <cassert>
#include <cstring>
#include <cstdio>

namespace app {
Settings& Get() { static Settings settings; return settings; }
}
namespace logx {
void Write(Level, const char*, ...) {}
}

int main() {
    const struct { uint32_t cap, original, expected; } cases[] = {
        {30, 2, 2}, {60, 2, 0}, {30, 2, 2}, {60, 2, 0},
        {0, 2, 0}, {1, 2, 2}, {31, 2, 2}, {59, 2, 2}, {61, 2, 0}, {90, 2, 0}, {120, 2, 0},
        {144, 2, 0}, {165, 2, 0}, {240, 2, 0}, {0, 1, 1}, {144, 3, 3},
        {60, 0, 0}, {60, 1, 1}, {60, 3, 3}, {60, UINT32_MAX, UINT32_MAX}
    };
    for (const auto test : cases) {
        X86Context ctx{};
        std::memset(&ctx, 0x5a, sizeof(ctx));
        ctx.eax = test.original;
        ctx.st[0] = 1.0 / 30.0;
        ctx.st[1] = 1.0 / 60.0;
        std::array<uint8_t, 128> memory{};
        memory.fill(0xa5);
        const auto before_memory = memory;
        std::array<uint8_t, sizeof(ctx)> before_ctx{};
        std::memcpy(before_ctx.data(), &ctx, sizeof(ctx));
        app::Get().fps_cap = test.cap;
        MinorityPacingDivisor(ctx, memory.data());
        assert(ctx.eax == test.expected);
        ctx.eax = test.original;
        // Every other register, guest flag, x87 value and guest byte is untouched.
        assert(std::memcmp(&ctx, before_ctx.data(), sizeof(ctx)) == 0);
        assert(memory == before_memory);
    }
    std::puts("PASS: capped/unlimited pacing, mode switches, other divisors, complete context and guest memory preservation");
}
