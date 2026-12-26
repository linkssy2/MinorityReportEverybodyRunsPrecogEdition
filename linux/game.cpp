#include "app/app.h"
#include "cpu/x86_context.h"
#include "common/pc_controls.h"
#include "common/jetpack_input.h"
#include "common/pc_save_text.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
static void Pad(int port,input::Pad& pad) {
    bool invert=false;
    bool jetpack=port==0 && jetpack_input::Active(kernel::g_base,invert);
    pc::Pad(port,pad,jetpack,invert);
}

static void Loaded() {
    // This title checks both volumes before starting a new game.
    for(const auto* name: {"UDATA","TDATA"}) {
        const auto path=app::HddDir()/"E"/name/"41560014";
        std::error_code ec;
        std::filesystem::create_directories(path,ec);
        if(ec) throw std::filesystem::filesystem_error("Cannot create title storage",path,ec);
        kernel::CreateSymbolicLink(std::string("\\??\\")+name[0]+":",
            std::string("\\Device\\Harddisk0\\Partition1\\")+name+"\\41560014");
    }
    if(kernel::g_base && mem::IsCommitted(pc_save_text::address) &&
       mem::IsCommitted(pc_save_text::address+sizeof(pc_save_text::original)-1))
        pc_save_text::Apply(kernel::g_base);
}
extern const char kImageSha1[] = "3ebd5be4c69767b9c3e690d0483faca4d5efa36f";
extern const uint32_t kImageTitleId = 0x41560014;
const app::GameInfo app::kGame = {
    .title = L"Minority Report Everybody Runs: Precog Edition",
    .short_title = L"MinorityReport",
    .name = L"MinorityReport",
    .log = "minority_report",
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Select your supported USA Xbox disc image.",
    .images = {{"default.xbe", "MinorityReport"}},
    .load=pc::Load, .save=pc::Save, .loaded=Loaded, .window=pc::Window,
    .ui=pc::Ui, .pad=Pad,
};
