// Exercise the actual SDK parser/serializer using a disposable test directory.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include "app/app.h"
#include "core/log.h"

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
namespace app {
const GameInfo kGame{.settings="test-settings.toml"};
std::filesystem::path ExeDir() { return std::filesystem::current_path(); }
void* Window() { return nullptr; }
}
void logx::Write(Level, const char*, ...) {}

int main() {
    auto load = [](const char* text, uint32_t expected) {
        app::Get() = app::Settings{};
        { std::ofstream f("test-settings.toml"); f << text; }
        app::Load();
        if (app::Get().msaa_samples != expected) std::fprintf(stderr, "input %s got %u expected %u\n", text, app::Get().msaa_samples, expected);
        CHECK(app::Get().msaa_samples == expected);
    };
    load("", 1);
    load("msaa_samples = 1\n", 1);
    load("msaa_samples = 2\n", 2);
    load("msaa_samples = 4\n", 4);
    load("msaa_samples = 4.0\n", 4); // TOML accepts exact numeric conversion.
    for (const char* invalid : {"0", "3", "8", "16", "-1", "4294967296", "true", "'four'", "4.5", "[]"}) {
        auto text = std::string("msaa_samples = ") + invalid + "\n";
        load(text.c_str(), 1);
    }
    load("msaa_samples = [\n", 1);
    load("aspect_ratio = 4\nbrightness = 120\nhud_scale = 75\nhud_safe_area = 90\nreticle_size = 150\nreticle_opacity = 60\nreticle_color = 16711680\nmenu_aspect = 0\nmovie_aspect_fit = false\nshow_hud = false\nshow_fps = true\nshow_frame_time = true\nsound_output = 2\nhd_menus = true\nhd_artwork = false\ncustom_textures = false\n",1);
    CHECK(app::Get().sound_output==2 && app::Get().hd_menus);
    CHECK(app::Get().aspect_ratio==4 && app::RenderAspect()==21.f/9);
    app::Save();app::Get()={};app::Load();
    CHECK(app::Get().brightness==120 && app::Get().hud_scale==75 && app::Get().hud_safe_area==90);
    CHECK(app::Get().reticle_size==150 && app::Get().reticle_opacity==60 && app::Get().reticle_color==0xff0000);
    CHECK(app::Get().menu_aspect==0 && !app::Get().movie_aspect_fit && !app::Get().show_hud);
    CHECK(app::Get().show_fps && app::Get().show_frame_time && !app::Get().hd_artwork && !app::Get().custom_textures);
    load("sound_output = 99\nhd_menus = 'wrong'\naspect_ratio = 99\nbrightness = -2\nhud_scale = 999\nhud_safe_area = -1\nreticle_size = 0\nreticle_opacity = 999\nreticle_color = -1\nmenu_aspect = 99\nshow_hud = 'wrong'\n",1);
    CHECK(app::Get().sound_output==2 && !app::Get().hd_menus);
    CHECK(app::Get().aspect_ratio==5 && app::Get().brightness==50 && app::Get().hud_scale==125 && app::Get().hud_safe_area==80);
    CHECK(app::Get().reticle_size==25 && app::Get().reticle_opacity==100 && app::Get().reticle_color==0 && app::Get().menu_aspect==2 && app::Get().show_hud);
    std::puts("PASS graphics option round trips, fixed aspect and malformed/range normalization");
    for (uint32_t n : {1u, 2u, 4u}) {
        app::Get().msaa_samples = n;
        app::Get().aniso = 3;
        app::Save();
        app::Get() = app::Settings{};
        app::Load();
        CHECK(app::Get().msaa_samples == n && app::Get().aniso == 3);
    }
    std::puts("PASS: actual SDK settings load/save; 1/2/4 round trips, legacy 3x AF, invalid/malformed/default MSAA stays Off.");
}

