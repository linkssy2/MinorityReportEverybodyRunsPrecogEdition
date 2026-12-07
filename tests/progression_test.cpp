// Execute the exact read-only production probes with committed-memory and logging stubs.
#include "../src/game/progression.cpp"
#include <cstdarg>
#include <cstdio>
#include <vector>
#include <string>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)

std::vector<uint8_t> guest(0x10000, 0);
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
    char buffer[1024];
    va_list arguments; va_start(arguments, format);
    std::vsnprintf(buffer, sizeof(buffer), format, arguments); va_end(arguments);
    messages.emplace_back(buffer);
}
}
void W(uint32_t address, uint32_t value) { std::memcpy(guest.data() + address, &value, 4); }
void Call(void (*hook)(X86Context&, uint8_t*), X86Context& ctx) {
    const auto before = guest;
    std::array<uint8_t, sizeof(ctx)> saved{};
    std::memcpy(saved.data(), &ctx, sizeof(ctx));
    hook(ctx, guest.data());
    CHECK(guest == before);
    CHECK(std::memcmp(saved.data(), &ctx, sizeof(ctx)) == 0);
}
int main(int argc, char**) {
    X86Context ctx{}; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esp = 0x2000; ctx.ecx = 0x3000; ctx.eax = 0x5000;
    if (argc == 1) {
        Call(MinorityProgressionEmit, ctx); Call(MinorityProgressionDeliver, ctx);
        Call(MinorityProgressionDoor, ctx); Call(MinorityProgressionActor, ctx);
        CHECK(messages.empty() && page_checks == 0);
        std::puts("PASS disabled probes perform no guest reads"); return 0;
    }
    CHECK(Enabled());
    W(0x3000, 0x287d90); W(0x3010, 0x123); W(0x3014, 1); W(0x3018, 4);
    W(0x3038, 2); W(0x303c, 3); W(0x3054, 0x456);
    W(0x5054, 0x6000);
    const float position[] = {1, 2, 3}; std::memcpy(guest.data() + 0x6030, position, sizeof(position));
    W(0x2000, 0x3000); W(0x2004, 0xff00);
    Call(MinorityProgressionEmit, ctx); CHECK(messages.size() == 1 && messages.back().find("event=FF00") != std::string::npos);
    Call(MinorityProgressionDoor, ctx); CHECK(messages.size() == 2 && messages.back().find("xyz=1.000,2.000,3.000") != std::string::npos);
    Call(MinorityProgressionDoor, ctx); CHECK(messages.size() == 2);
    W(0x3038, 3); Call(MinorityProgressionDoor, ctx); CHECK(messages.size() == 3);
    snapshots = {}; W(0x5054, UINT32_MAX - 2); Call(MinorityProgressionDoor, ctx);
    CHECK(messages.back().find("position_valid=0") != std::string::npos);
    W(0x3000, 0x2880b8); W(0x2008, 0x3000); Call(MinorityProgressionActor, ctx);
    CHECK(messages.back().find("phase=actor") != std::string::npos);
    W(0x2004, 0x3000); W(0x2008, 0xff02); W(0x200c, 0x789); Call(MinorityProgressionDeliver, ctx);
    CHECK(messages.back().find("source=00000789") != std::string::npos);
    const auto count = messages.size(); denied_page = 0x3000; Call(MinorityProgressionEmit, ctx); CHECK(messages.size() == count);
    ctx.esp = UINT32_MAX - 2; Call(MinorityProgressionDeliver, ctx); CHECK(messages.size() == count);
    CHECK(!Readable(0, 4) && !Readable(UINT32_MAX - 1, 4));
    denied_page = 0x4000; CHECK(!Readable(0x3ffe, 4));
    lines = kLineLimit; page_checks = 0; Call(MinorityProgressionEmit, ctx); CHECK(page_checks == 0);
    // Concurrent event producers are serialized, cannot exceed the cap, and
    // preserve their independent CPU contexts and shared guest memory.
    lines = kLineLimit - 4; denied_page = UINT32_MAX; ctx.esp = 0x2000;
    const auto count_before_threads = messages.size();
    std::array<std::thread, 8> producers;
    for (auto& producer : producers) producer = std::thread([ctx]() mutable {
        for (unsigned i = 0; i < 4; ++i) Call(MinorityProgressionEmit, ctx);
    });
    for (auto& producer : producers) producer.join();
    CHECK(lines == kLineLimit && messages.size() == count_before_threads + 5);
    CHECK(messages.back().find("phase=limit") != std::string::npos);
    CHECK(messages.back().find("invalid_reads=") != std::string::npos);
    std::puts("PASS enabled probes preserve complete context/memory; stack/object/overflow/page guards, sampling, concurrent producers and explicit line cap");
}
