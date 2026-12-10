#include "core/log.h"
#include "core/diag.h"
#include "core/frame_csv.h"
#include <filesystem>
#include <fstream>
#include <cassert>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const std::filesystem::path root(argv[1]);
    if (std::filesystem::exists(root)) return 2;
    _putenv_s("XBE_PERF", "1");
    _putenv_s("MR_CAMERA_TRACE", "1");
    _putenv_s("XBE_CAPTURE_DIR", argv[1]);
    _putenv_s("XBE_FRAME_CSV", (root / "frames.csv").string().c_str());
    if (diag::Enabled || diag::Perf() || diag::Environment("MR_CAMERA_TRACE") || !diag::CaptureDir().empty()) return 3;
    logx::Init(root.string(), "errors");
    int evaluated=0;
    LOGR("%d", ++evaluated); LOG_FIRST(4, "%d", ++evaluated);
    LOGD("%d", ++evaluated); LOGI("%d", ++evaluated); LOGW("%d", ++evaluated);
    diag::FrameCsv frames;
    frames.Record(1, 1, 1, 1, 1, 1, 1);
    if (evaluated || frames.Now() || std::filesystem::exists(root)) return 4;
    for (int i=0;i<100;++i) LOGE("test error %d",i);
    logx::Flush();
    std::ifstream file(root/"errors.log");
    unsigned count=0;std::string line;
    while (std::getline(file,line)) ++count;
    return count==64 && !std::filesystem::exists(root/"frames.csv") ? 0 : 5;
}
