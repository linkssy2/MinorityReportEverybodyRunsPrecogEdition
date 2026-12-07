#pragma once
#include <cstdint>

namespace input {
enum class Family : uint8_t { Xbox, PlayStation, Switch };

// the console controller's report, analog buttons are 0-255
struct Pad {
    bool connected = false;
    uint16_t buttons = 0;  // dpad up/down/left/right, start, back, left thumb, right thumb
    uint8_t analog[8] = {};  // A B X Y black white left trigger right trigger
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;
    Family family = Family::Xbox;
};

void Init();  // window thread, before boot; the game code window starts it earlier
uint16_t HeldOnAnyController();  // face buttons as XINPUT_GAMEPAD_A/B/X/Y masks, GameInfo::pad left out
// the controller on that port, then GameInfo::pad
Pad Poll(int port);
Pad Physical(int port); // SDL state before title filtering/keyboard merging
void UiFrame(); // renderer thread, after Win32 backend and before ImGui::NewFrame
void Rumble(int port, uint16_t left, uint16_t right);

}  // namespace input
