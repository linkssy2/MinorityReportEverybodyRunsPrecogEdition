#include "../src/game/progression_movement.cpp"
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)

std::vector<uint8_t> guest(0x400000);
unsigned page_checks = 0;
uint32_t denied_page = UINT32_MAX;
std::vector<std::string> messages;
namespace mem {
bool IsCommitted(uint32_t address) {
    ++page_checks;
    return address >= 0x1000 && address < guest.size() && address != denied_page;
}
}
namespace logx {
void Write(Level, const char* format, ...) {
    char line[2048]; va_list args; va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args); va_end(args); messages.emplace_back(line);
}
}
template<class T> void Put(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }
void Word(uint32_t address, uint32_t value) { Put(address, value); }
void Float(uint32_t address, float value) { Put(address, value); }
void Call(void (*hook)(X86Context&, uint8_t*), X86Context& ctx) {
    const auto memory = guest;
    std::array<uint8_t, sizeof(ctx)> cpu{}; std::memcpy(cpu.data(), &ctx, sizeof(ctx));
    hook(ctx, guest.data());
    CHECK(guest == memory); CHECK(std::memcmp(cpu.data(), &ctx, sizeof(ctx)) == 0);
}
int main(int argc, char**) {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx));
    ctx.esp = 0x8000; ctx.esi = 0x10000; ctx.ebp = 0x16000; ctx.ecx = 0x17000;
    if (argc == 1) {
        Call(MinorityProgressionPathBuilt, ctx); Call(MinorityProgressionPathSample, ctx);
        Call(MinorityProgressionPathFinish, ctx); Call(MinorityProgressionWaypointEnd, ctx);
        CHECK(messages.empty() && page_checks == 0);
        std::puts("PASS disabled AI probes have no guest reads or CPU/memory changes"); return 0;
    }
    CHECK(PathTracing());
    constexpr uint32_t task = 0x10000, entity = 0x11000, matrix = 0x12000;
    constexpr uint32_t world = 0x13000, manager = 0x14000, nodes = 0x16000, owner = 0x2ac8;
    Word(0x2db9f8, manager); const uint32_t slot = ((owner >> 3) & 0x3ff) * 8;
    Word(manager + slot + 0xa0, entity); Word(manager + slot + 0xa4, owner >> 13);
    Word(entity + 0x134, owner); Word(entity + 0x138, 0x298c); Word(entity + 0x54, matrix);
    Word(entity + 0x130, 0x18000); Word(0x18030, 0);
    Word(0x2dafe8, world); Float(world + 0x17c, .0003f); Word(0x2db034, 4321); Put<uint8_t>(0x2dc580, 1);
    Word(task, 0x28c604); Word(task + 0xc, owner); Put<uint16_t>(task + 0x12, 1); Word(task + 0x14, 0x1234);
    Word(task + 0x34, nodes); Word(task + 0x38, 2);
    Float(task + 0x18, 1); Float(task + 0x24, .3f); Float(task + 0x2c, 8); Float(task + 0x30, 1.5f);
    Put(nodes, PathPoint{-13, -2, -15}); Put(nodes + 0x14, PathPoint{-5, -2, -15});
    Put(matrix + 0x30, PathPoint{-11.7f, -1.87f, -15});
    Word(ctx.esp + 0x68, 0x19000); Put(0x19000, PathPoint{-5.3f, -2.2f, -15.5f});
    Call(MinorityProgressionPathBuilt, ctx);
    CHECK(messages.size() == 1 && messages.back().find("requested=-5.30000,-2.20000,-15.50000") != std::string::npos);
    CHECK(messages.back().find("distance_xz=6.70000") != std::string::npos);
    CHECK(messages.back().find("entity=00011000") != std::string::npos);
    Word(ctx.esp + 0x60, entity); Float(ctx.esp + 0x68, .0003f);
    for (int i = 0; i < 5; ++i) Call(MinorityProgressionPathSample, ctx);
    CHECK(messages.size() == 5); // Four immediate witnesses, not thousands during cinematic fast-forward.
    CHECK(messages.back().find("fast_forward=1") != std::string::npos);
    Float(ctx.esp + 0x68, .25f); Call(MinorityProgressionPathSample, ctx); CHECK(messages.size() == 6);
    ctx.ebp = 0; Float(ctx.esp + 0x68, .0003f);
    Call(MinorityProgressionPathSample, ctx); Call(MinorityProgressionPathFinish, ctx);
    CHECK(messages.back().find("phase=finish") != std::string::npos && messages.back().find("segment=00000000") != std::string::npos);
    CHECK(messages.back().find("flags=0001") != std::string::npos); // Hook precedes native finished-bit write.
    ctx.ebp = nodes + 0x14; Call(MinorityProgressionPathSample, ctx); Call(MinorityProgressionPathFinish, ctx);
    CHECK(messages.back().find("last_segment=1") != std::string::npos);
    Word(task + 0x38, 0); Put<uint16_t>(task + 0x12, 5); Word(ctx.esp + 0x68, 0x19000);
    Call(MinorityProgressionPathBuilt, ctx);
    CHECK(messages.back().find("count=0") != std::string::npos && messages.back().find("flags=0005") != std::string::npos);
    Word(ctx.esp + 4, entity); Call(MinorityProgressionWaypointEnd, ctx);
    CHECK(messages.back().find("phase=waypoint_end") != std::string::npos && messages.back().find("owner=00002AC8") != std::string::npos);
    // Invalid/stale pointers must never become unguarded reads; every hook remains observational.
    const size_t before = messages.size(); Word(task, 0); Call(MinorityProgressionPathBuilt, ctx); CHECK(messages.size() == before);
    Word(task, 0x28c604); Word(entity + 0x134, owner + 0x2000); Call(MinorityProgressionPathSample, ctx);
    CHECK(messages.size() == before);
    Word(entity + 0x134, owner); Word(task + 0x38, UINT32_MAX); Call(MinorityProgressionPathBuilt, ctx);
    CHECK(messages.back().find("end_valid=0") != std::string::npos);
    Word(entity + 0x54, UINT32_MAX - 3); Call(MinorityProgressionWaypointEnd, ctx);
    CHECK(messages.back().find("position_valid=0") != std::string::npos);
    PathPoint p; denied_page = 0x20000; CHECK(!ReadPath(guest.data(), 0x1fffc, p));
    CHECK(!ReadPath(guest.data(), UINT32_MAX - 3, p)); CHECK(!PathField(guest.data(), UINT32_MAX - 3, 8, p));
    denied_page = UINT32_MAX; path_lines = kPathLineLimit - 1;
    Call(MinorityProgressionWaypointEnd, ctx); CHECK(path_lines == kPathLineLimit && messages.back().find("phase=limit") != std::string::npos);
    page_checks = 0; Call(MinorityProgressionPathBuilt, ctx); CHECK(page_checks == 0);
    std::puts("PASS active AI diagnostic seams: complete CPU/x87/XMM and memory parity; constructor failure, early completion, segment identity, native dt/fast-forward, bounded samples, stale/overflow/page guards and line cap");
}
