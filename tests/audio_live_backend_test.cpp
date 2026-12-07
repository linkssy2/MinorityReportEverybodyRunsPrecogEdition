#include "app/app.h"
#include "audio/audio.h"
#include "core/log.h"
#include <chrono>
#include <cstdio>
#include <thread>

namespace app { Settings& Get(){static Settings s;return s;} }
namespace logx {
void Write(Level, const char* format, ...) { va_list args;va_start(args,format);vprintf(format,args);va_end(args);puts(""); }
}
std::atomic<unsigned> rendered{0};
int main() {
    // Silent, bounded hardware check; production XAudio2 and mixer frame-width contract.
    audio::StartOutput([](float* out,uint32_t frames){std::fill_n(out,frames*audio::output_channels.load(),0.f);++rendered;});
    for(unsigned i=0;i<100&&!rendered.load();++i)std::this_thread::sleep_for(std::chrono::milliseconds(20));
    if(!rendered.load())return 1;
    for(unsigned requested : {1u,2u,0u,2u,1u,0u}) {
        const auto before=rendered.load();audio::RequestOutput(requested);
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        const auto actual=audio::output_channels.load();
        if(audio::output_change_failed.load()||rendered.load()<=before||actual!=(requested==2?8u:requested==1?6u:2u))return 2;
    }
    puts("PASS real XAudio2 Stereo/5.1/7.1 live switches; rendering continues at each format. Silent test; no speaker listening check.");
}
