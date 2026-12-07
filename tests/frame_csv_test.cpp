#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "core/frame_csv.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <iostream>
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (0)
namespace logx {
static unsigned reports = 0;
void Write(Level level, const char*, ...) { CHECK(level == Level::Report); ++reports; }
}
static std::string Read(const std::filesystem::path& p) {
    std::ifstream input(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
static std::vector<std::vector<uint64_t>> Rows(const std::filesystem::path& p) {
    std::istringstream input(Read(p)); std::string line;
    std::vector<std::vector<uint64_t>> rows;
    while (std::getline(input, line)) {
        if (line.empty() || line[0] == '#' || line[0] == 's') continue;
        std::istringstream fields(line); std::string field; std::vector<uint64_t> row;
        while (std::getline(fields, field, ',')) row.push_back(std::stoull(field));
        CHECK(row.size() == 8); rows.push_back(std::move(row));
    }
    return rows;
}
static void Sample(diag::FrameCsv& csv, uint32_t i, uint32_t thread = 7) {
    const uint64_t start = 1000000000000ull + uint64_t(i) * 16666667;
    csv.Record(i, thread, start, start + 100, start + 300, start + 900, start + 1000);
}
int main(int argc, char** argv) {
    CHECK(argc == 2);
    auto dir = std::filesystem::path(argv[1]);
    CHECK(std::filesystem::create_directories(dir));
    _wputenv_s(L"XBE_FRAME_CSV", L"");
    { diag::FrameCsv disabled; CHECK(disabled.Now() == 0); Sample(disabled, 1); }
    CHECK(logx::reports == 0);
    const auto capped = dir / "capped.csv";
    { diag::FrameCsv csv(capped, 2); CHECK(csv.Now() != 0); Sample(csv, 1); Sample(csv, 2); CHECK(csv.Now() == 0); Sample(csv, 3); }
    auto rows = Rows(capped);
    CHECK(rows.size() == 2 && rows[0][0] == 1 && rows[0][1] == 7);
    CHECK(rows[0][2] == 1000016666667ull && rows[0][3] == 0 && rows[1][3] == 16666667);
    CHECK(rows[1][4] == 100 && rows[1][5] == 200 && rows[1][6] == 600 && rows[1][7] == 1000);
    CHECK(Read(capped).find("not_display_or_simulation_FPS") != std::string::npos);
    const auto before = Read(capped);
    { diag::FrameCsv exists(capped); CHECK(exists.Now() == 0); Sample(exists, 9); }
    CHECK(Read(capped) == before);
    { diag::FrameCsv invalid(dir / "absent" / "out.csv"); CHECK(invalid.Now() == 0); }
    const auto periodic = dir / "periodic.csv";
    { diag::FrameCsv csv(periodic);
      for (unsigned i = 1; i < 120; ++i) Sample(csv, i);
      CHECK(Rows(periodic).empty());
      Sample(csv, 120); CHECK(Rows(periodic).size() == 120);
      Sample(csv, 121);
    }
    CHECK(Rows(periodic).size() == 121);
    const auto changed = dir / "thread.csv";
    { diag::FrameCsv csv(changed); Sample(csv, 1); Sample(csv, 2, 8); CHECK(csv.Now() == 0); }
    CHECK(Rows(changed).size() == 1);
    const auto invalid_time = dir / "invalid-time.csv";
    { diag::FrameCsv csv(invalid_time); Sample(csv, 1); csv.Record(2, 7, 10, 9, 20, 30, 40); CHECK(csv.Now() == 0); }
    CHECK(Rows(invalid_time).size() == 1);
    CHECK(logx::reports >= 10);
    std::cout << "PASS: disabled, exact intervals, cap, periodic flush, normal close, existing-file preservation, open failure, thread and timestamp rejection under NDEBUG\n";
}
