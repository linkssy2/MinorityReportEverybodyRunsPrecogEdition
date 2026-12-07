#pragma once
#include "core/input.h"
#include <algorithm>
#include <imgui.h>
namespace input {
// One physical input source for gameplay and host menus, including HIDAPI pads.
inline void SubmitUiPad(Pad pad,bool focused) {
    auto& io=ImGui::GetIO();
    if(pad.connected)io.BackendFlags|=ImGuiBackendFlags_HasGamepad;
    else io.BackendFlags&=~ImGuiBackendFlags_HasGamepad;
    if(!focused || !pad.connected)pad={};
    const auto button=[&](ImGuiKey key,bool down){io.AddKeyEvent(key,down);};
    const auto analog=[&](ImGuiKey key,int value,int dead,int limit){float v=std::clamp(float(value-dead)/float(limit-dead),0.f,1.f);io.AddKeyAnalogEvent(key,v>0.f,v);};
    button(ImGuiKey_GamepadStart,pad.buttons&16);button(ImGuiKey_GamepadBack,pad.buttons&32);
    button(ImGuiKey_GamepadFaceDown,pad.analog[0]>30);button(ImGuiKey_GamepadFaceRight,pad.analog[1]>30);
    button(ImGuiKey_GamepadFaceLeft,pad.analog[2]>30);button(ImGuiKey_GamepadFaceUp,pad.analog[3]>30);
    button(ImGuiKey_GamepadDpadUp,pad.buttons&1);button(ImGuiKey_GamepadDpadDown,pad.buttons&2);
    button(ImGuiKey_GamepadDpadLeft,pad.buttons&4);button(ImGuiKey_GamepadDpadRight,pad.buttons&8);
    button(ImGuiKey_GamepadL1,pad.analog[5]>30);button(ImGuiKey_GamepadR1,pad.analog[4]>30);
    button(ImGuiKey_GamepadL3,pad.buttons&64);button(ImGuiKey_GamepadR3,pad.buttons&128);
    analog(ImGuiKey_GamepadL2,pad.analog[6],30,255);analog(ImGuiKey_GamepadR2,pad.analog[7],30,255);
    analog(ImGuiKey_GamepadLStickLeft,-int(pad.lx),8000,32768);analog(ImGuiKey_GamepadLStickRight,pad.lx,8000,32767);
    analog(ImGuiKey_GamepadLStickUp,pad.ly,8000,32767);analog(ImGuiKey_GamepadLStickDown,-int(pad.ly),8000,32768);
    analog(ImGuiKey_GamepadRStickLeft,-int(pad.rx),8000,32768);analog(ImGuiKey_GamepadRStickRight,pad.rx,8000,32767);
    analog(ImGuiKey_GamepadRStickUp,pad.ry,8000,32767);analog(ImGuiKey_GamepadRStickDown,-int(pad.ry),8000,32768);
}
}
