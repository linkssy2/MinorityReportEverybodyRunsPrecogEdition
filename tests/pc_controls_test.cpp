#include "common/pc_controls.h"
#include <cassert>
#include <limits>

int main() {
    pc::State state;
    input::Pad pad;
    state.Key(0x0D, true); state.Key(0x0D, false);
    state.Publish(1.0 / 60, 1, false);
    state.Merge(pad, pc::kDefaults);
    assert(pad.buttons == 16); // a tap between frames survives publication
    input::Pad again;
    state.Merge(again, pc::kDefaults);
    assert(again.buttons == 16); // device queries do not consume a press
    state.Publish(1.0 / 60, 1, false);
    pad = {}; state.Merge(pad, pc::kDefaults);
    assert(pad.buttons == 0);

    state.Key('W', true); state.Key('D', true); state.Mouse(10, 5);
    state.Publish(1.0 / 60, 1, false);
    pad = {}; pad.buttons = 32; pad.analog[0] = 127; pad.rx = 30000;
    state.Merge(pad, pc::kDefaults);
    assert(pad.lx == 23170 && pad.ly == 23170);
    assert(pad.buttons == 32 && pad.analog[0] == 127);
    assert(pad.rx == 32767 && pad.ry == -3600);
    again = {}; state.Merge(again, pc::kDefaults);
    assert(again.rx == 7200 && again.ry == -3600); // a second poll sees the same mouse sample
    assert(state.mouse_x == 0 && state.mouse_y == 0);
    assert(std::abs(state.look_yaw - .025f) < .00001f && std::abs(state.look_pitch + .0125f) < .00001f);
    state.Publish(1.0 / 60, 1, false);
    pad = {}; pad.rx = -10000; state.Merge(pad, pc::kDefaults);
    assert(pad.rx == -10000 && pad.ry == 0); // physical right stick survives no mouse

    state.Clear();
    state.Mouse(7, 9); state.Mouse(-7, -9); state.Publish(.01, 1, false);
    assert(state.rx == 0 && state.ry == 0);
    state.Mouse(1, 0); state.Publish(1.0 / 30, 1, false);
    const int at30 = state.rx;
    state.Mouse(1, 0); state.Publish(1.0 / 60, 1, false);
    assert(state.rx == at30 * 2); // stick rate accounts for publication duration
    assert(std::abs(state.look_yaw - .0025f) < .00001f); // direct look is a distance, independent of frame rate
    state.Mouse(1000, -100); state.Publish(1.0 / 60, 2, false);
    assert(std::abs(state.look_yaw - 5.f) < .00001f && std::abs(state.look_pitch - .5f) < .00001f);
    state.Mouse(0, 100); state.Publish(1.0 / 30, 2, true);
    assert(std::abs(state.look_pitch - .5f) < .00001f);
    state.Mouse(10, 10); state.Publish(0, 1, false);
    assert(state.rx == 0 && state.ry == 0);
    state.Mouse(10, 10); state.Publish(.5, 1, false);
    assert(state.rx == 0 && state.ry == 0); // no stale motion after a long pause
    assert(state.look_yaw == 0 && state.look_pitch == 0);
    state.Mouse(INT32_MAX, INT32_MIN); state.Publish(.01, 1, true);
    assert(state.rx == 32767 && state.ry == -32767);
    state.Mouse(1, 1); state.Publish(.01, std::numeric_limits<float>::quiet_NaN(), false);
    assert(state.rx == 0 && state.ry == 0);
    state.Key(256, true); state.Key(0x20, true); state.Clear(); state.Publish(.01, 1, false);
    pad = {}; state.Merge(pad, pc::kDefaults);
    assert(pad.analog[0] == 0 && pad.buttons == 0 && pad.lx == 0 && pad.rx == 0);

    auto custom = pc::kDefaults;
    custom[8] = {'Z', 0};
    state.Key('Z', true); state.Publish(.01, 1, false);
    pad = {}; state.Merge(pad, custom); assert(pad.analog[0] == 255);
    state.Key('Z', false); state.Publish(.01, 1, false);
    pad = {}; state.Merge(pad, custom); assert(pad.analog[0] == 0);
    state.Clear(); state.Key(0x0d, true); state.Publish(.016, 1, false);
    pad = {}; state.Merge(pad, pc::kDefaults, true); assert(!(pad.buttons & 0x10));
    pad = {}; state.Merge(pad, pc::kDefaults, false); assert(pad.buttons & 0x10);
    pad = {}; pad.buttons = 0x10; state.Merge(pad, pc::kDefaults, true); assert(pad.buttons & 0x10);
    state.Key(0x1b, true); state.Publish(.016, 1, false);
    pad = {}; state.Merge(pad, pc::kDefaults, true); assert(pad.buttons & 0x10);
    state.Clear(); custom[4] = {'P', 0x0d}; state.Key(0x0d, true); state.Publish(.016, 1, false);
    pad = {}; state.Merge(pad, custom, true); assert(!(pad.buttons & 0x10));
    state.Key('P', true); state.Publish(.016, 1, false);
    pad = {}; state.Merge(pad, custom, true); assert(pad.buttons & 0x10);
}
