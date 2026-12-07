#pragma once
#include <cstdint>
namespace shoulder_pose {
uint32_t Clip(uint8_t* base, uint32_t original, const char* name, bool armed = false);
uint32_t ReloadClip(uint8_t* base, uint32_t original, const char* name, unsigned rig = 0);
bool ReloadOwned(uint8_t* base, uint32_t clip);
uint32_t TurnClip(uint8_t* base, uint32_t original, const char* name, int direction);
bool TurnOwned(uint8_t* base, uint32_t clip);
uint32_t CrouchClip(uint8_t* base, uint32_t original, const char* name);
bool CrouchOwned(uint8_t* base, uint32_t clip);
bool Owned(uint8_t* base, uint32_t clip);
bool Matches(uint8_t* base, uint32_t clip, bool armed);
bool Active(uint8_t* base);
}
