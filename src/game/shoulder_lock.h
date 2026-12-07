#pragma once
#include <cstdint>
struct X86Context;

enum class MinorityLockMode { Native, Free, Acquire, Locked };
struct MinorityLockView {
    MinorityLockMode mode = MinorityLockMode::Native;
    uint32_t hero = 0, controller = 0, target = 0;
    float x = 0, z = 1;
};
bool MinorityShoulderLockView(uint8_t* base, uint32_t hero, uint32_t controller, MinorityLockView& view);
void MinorityShoulderLockCommit(uint8_t* base, uint32_t hero, uint32_t target_handle);
bool MinorityShoulderLockTarget(uint8_t* base, uint32_t hero, uint32_t& handle);
bool MinorityShoulderLockHeading(uint8_t* base, uint32_t hero, float& x, float& z);
bool MinorityShoulderLockQuery(uint8_t* base);
bool MinorityShoulderGrabTarget(X86Context& ctx, uint8_t* base, uint32_t hero, uint32_t controller, uint64_t epoch, uint32_t& handle);
void MinorityShoulderLockFrame(X86Context& ctx, uint8_t* base);
bool MinorityShoulderLockMelee(X86Context& ctx, uint8_t* base);
bool MinorityShoulderLockCandidate(X86Context& ctx, uint8_t* base);
void MinorityShoulderLockDistance(X86Context& ctx, uint8_t* base);
void MinorityShoulderLockMembership(X86Context& ctx, uint8_t* base);
