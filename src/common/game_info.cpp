#include "app/app.h"
#include "common/pc_controls.h"
#include "common/loading_textures.h"
#include "common/pc_save_text.h"
#include "common/jetpack_input.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "core/log.h"

namespace {
void PcPad(int port, input::Pad& pad) {
    bool controller_invert=false;
    const bool jetpack=port==0 && jetpack_input::Active(kernel::g_base,controller_invert);
    pc::Pad(port,pad,jetpack,controller_invert);
}
void LoadedPcText() {
    if (kernel::g_base && mem::IsCommitted(pc_save_text::address) &&
        mem::IsCommitted(pc_save_text::address + sizeof(pc_save_text::original) - 1) &&
        pc_save_text::Apply(kernel::g_base))
        LOGR("UI: save-loading message uses PC; original files unchanged");
}
}

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Minority Report Everybody Runs: Precog Edition", // window and splash
    .short_title = L"MinorityReport",               // message boxes
    .name = L"MinorityReport",                      // window classes, crash dumps, handover event
    .log = "minority_report",                        // log file prefix
    .settings = "settings.toml",          // settings file beside the exe
    .splash = L"splash",                  // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its folders beside it.",
    .shader_prep = L"Precog Shader Prep.exe",
    .images = {{"default.xbe", "MinorityReport"}},  // each recompiled xbe and its exe, for title launches
    .options = {},                        // game settings kept in the settings file
    .load = pc::Load,                      // reads more from the settings file's toml::table
    .save = pc::Save,                      // writes more into it
    .init = nullptr,                      // after the settings load, before the window and boot
    .loaded = LoadedPcText,               // patch the qualified in-memory PC wording before localization
    .window = pc::Window,                    // the game window is up
    .message = pc::Message,                   // window messages first; true takes one
    .ui = pc::Ui,                        // ImGui drawing each frame
    .ui_prepare = pc::PrepareUi,
    .pad = PcPad,                       // changes a polled pad
    .frame = pc::PublishFrame,                    // changes a rumble before it is set
    .synchronous_texture = pc::SynchronousLoadingTexture,
    .capture_ui = pc::CaptureUi,
};


