#include "../src/game/fov.cpp"
#include <array>
#include <cstdarg>
#include <cstdio>
#include <limits>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000, 0);
uint32_t denied_page = UINT32_MAX;
unsigned page_checks = 0;
float scale = 1.0f;
namespace mem {
bool IsCommitted(uint32_t address) {
    ++page_checks;
    return address >= 0x1000 && address < guest.size() && address != denied_page;
}
}
namespace pc { float GameplayFovScale() { return scale; } bool ShoulderCameraEnabled() { return false; } }
float MinorityShoulderAimScale(uint8_t*, uint32_t) { return 1.f; }
unsigned log_rows = 0;
namespace logx { void Write(Level, const char*, ...) { ++log_rows; } }
template<class T> void W(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }
float R(uint32_t address) { float value; std::memcpy(&value, guest.data() + address, 4); return value; }
constexpr float original = 1.3089969158172607f;
void Setup() {
    std::fill(guest.begin(), guest.end(), 0); denied_page = UINT32_MAX; page_checks = 0; scale = 1.25f;
    W(0x2df858, 0x1000u); W(0x1000, 3u); W(0x1010, 0x2000u);
    W(0x2000, 0x2896e4u); W(0x200c, 3u);
    W(0x8010, 0x3000u); W(0x3000, 0x286f10u); W(0x2dbd1c, 0x3000u);
    W(0x2dbc08, 0x4000u); W(0x4050, 0x3000u); W(0x4040, 0x5000u);
    W(0x2dafe8, 0x5000u); W(0x5114, 0x3000u); W(0x5110, 0x6000u);
    W(0x6134, 0x12345678u); W(0x3174, 0x12345678u);
    W(0x3330, 6u); W(0x3338, 4u); W(0x33f0, original); W(0x4030, original);
}
void Run(bool changed) {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esp = 0x8000;
    const auto before = guest;
    std::array<uint8_t, sizeof(ctx)> saved{}; std::memcpy(saved.data(), &ctx, sizeof(ctx));
    const float authored = R(0x33f0);
    MinorityGameplayFov(ctx, guest.data());
    CHECK(std::memcmp(saved.data(), &ctx, sizeof(ctx)) == 0);
    auto expected = before;
    if (changed) {
        const float adjusted = float(2.0 * std::atan(std::tan(double(authored) * 0.5) * scale));
        std::memcpy(expected.data() + 0x4030, &adjusted, 4);
        CHECK(R(0x4030) != authored);
    }
    CHECK(guest == expected);
}
int main() {
    Setup(); scale = 1; Run(false); CHECK(page_checks == 0); // exact default parity
    Setup(); Run(true);
    Run(false); // no multiplication of a previously adjusted publication
    for (int frame = 0; frame < 100; ++frame) { W(0x4030, original); Run(true); }
    Setup(); W(0x33f0, 0.7f); W(0x4030, 0.7f); Run(true); // authored zoom retained
    Setup(); scale = 0.8f; Run(true);
    for (float invalid : {0.0f, 0.79f, 1.26f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()}) {
        Setup(); scale = invalid; Run(false); CHECK(page_checks == 0);
    }
    for (float invalid : {0.0f, -1.0f, 3.141593f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()}) {
        Setup(); W(0x33f0, invalid); W(0x4030, invalid); Run(false);
    }
    for (auto [address, value] : std::vector<std::pair<uint32_t, uint32_t>>{
        {0x1000, 1}, {0x1000, 5}, {0x2000, 0}, {0x200c, 5}, {0x200c, 1},
        {0x3000, 0x286958}, {0x2dbd1c, 0x7000}, {0x4050, 0x7000},
        {0x4040, 0x7000}, {0x5114, 0x7000}, {0x3174, 0}, {0x3330, 4},
        {0x3338, 0}, {0x3338, 2}, {0x3338, 8}, {0x3338, 9}, {0x32cc, 2},
        {0x5110, 0}, {0x2dbc08, UINT32_MAX - 0x10}, {0x2dafe8, 0},
        {0x8010, 0}, {0x8010, UINT32_MAX - 1}}) {
        Setup(); W(address, value); Run(false);
    }
    Setup(); guest[0x2016] = 2; Run(false);
    Setup(); W(0x2dbe84, 0.1f); Run(false); // letterbox fading out
    Setup(); W(0x4030, 1.0f); Run(false); // another authored projection
    Setup(); denied_page = 0x3000; Run(false);
    Setup(); W(0x5110, 0x6ecbu); denied_page = 0x7000; Run(false); // split handle read
    Setup(); W(0x5110, UINT32_MAX - 0x100); Run(false); // overflowing field
    const char* trace = std::getenv("MR_FOV_TRACE");
    CHECK(log_rows == (trace && std::strcmp(trace, "1") == 0 ? 3u : 0u));
    std::puts("PASS: FOV default parity, owner/mode/menu/letterbox gates, zoom, repeated frames, CPU/memory preservation and invalid reads");
}
