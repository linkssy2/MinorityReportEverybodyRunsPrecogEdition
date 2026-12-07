#pragma once
#include <cstdint>
#include <string_view>

namespace pc::instruction {
enum class Kind { None, Look, Move, JumpCrouch, Rail, Shimmy, ReleaseRail, Climb, Activate, Quick, Strong, Block, ComboQuick, ComboGrab, Weapon, Jetpack, Fly, FlyVertical, FireTraining, Target, SwitchWeapon, Continue };
struct Entry { uint64_t hash; uint16_t size; Kind kind; };
// Content identities of the verified English instruction strings; original assets remain private.
inline constexpr Entry entries[] = {
    {0xbb010401a925b8aeull, 131, Kind::Look},
    {0x909d6e62005e64c8ull, 129, Kind::Look},
    {0xd5a127e203718c62ull, 130, Kind::Look},
    {0xe71d9107e2f998eeull, 42, Kind::Look},
    {0xe57563fa8f6484d0ull, 65, Kind::Move},
    {0x9ac0951bb11abef2ull, 64, Kind::Move},
    {0x86d97a83b44bab27ull, 60, Kind::Move},
    {0xfd85d35a658f60c7ull, 118, Kind::Move},
    {0x996e6fcb6bf081c9ull, 49, Kind::Move},
    {0x92ec0e4ba9e425a3ull, 117, Kind::JumpCrouch},
    {0x556fe4b58d425350ull, 124, Kind::JumpCrouch},
    {0xf0a86b8281c4ff09ull, 125, Kind::JumpCrouch},
    {0x9091689ba1545b2dull, 43, Kind::JumpCrouch},
    {0xe1db53b7ff0e6401ull, 43, Kind::JumpCrouch},
    {0x7f547a8f178d8e88ull, 38, Kind::Rail},
    {0x5e08105e2175d6ebull, 171, Kind::Rail},
    {0x0f738b315216e764ull, 54, Kind::Rail},
    {0x240ec56a5a6f734full, 104, Kind::Shimmy},
    {0xb7ec50276f832804ull, 64, Kind::Shimmy},
    {0x4c6381b549704439ull, 66, Kind::ReleaseRail},
    {0x0a0245cc9667e189ull, 34, Kind::ReleaseRail},
    {0x0904339e6c977edaull, 164, Kind::Climb},
    {0xd6fa009786b648baull, 61, Kind::Climb},
    {0xb7fb6bf8ade59612ull, 75, Kind::Activate},
    {0x6206c51b08af0427ull, 70, Kind::Activate},
    {0x11c62c0f52bf1f11ull, 70, Kind::Activate},
    {0xb1682dbfb73c453full, 55, Kind::Activate},
    {0xe6900498e40c03a1ull, 95, Kind::Quick},
    {0xe8d6e922a39f6776ull, 95, Kind::Quick},
    {0xf165762fda4acac2ull, 58, Kind::Quick},
    {0x4a49e8af3bdf9c18ull, 84, Kind::Strong},
    {0x08befa34abe2df7bull, 79, Kind::Strong},
    {0x669d48ba12eb88ddull, 79, Kind::Strong},
    {0xf09b1e63532762c3ull, 64, Kind::Strong},
    {0x917d0e9794cce12cull, 50, Kind::Block},
    {0x33f635e4fbe38f3aull, 45, Kind::Block},
    {0x5141b9ddc6d202b5ull, 47, Kind::Block},
    {0xd7d80c22b33a5d3aull, 180, Kind::ComboQuick},
    {0x5d33cff8f5ef6baeull, 51, Kind::ComboQuick},
    {0x30fe15b1e56b6d23ull, 36, Kind::ComboGrab},
    {0x68539c0c068a8fe3ull, 38, Kind::ComboGrab},
    {0x646ee8f306a9c813ull, 98, Kind::Weapon},
    {0x35b9babcfb261a83ull, 134, Kind::Weapon},
    {0xec012f3a3fbdf8f5ull, 142, Kind::Weapon},
    {0x51b8c4092e86bc37ull, 101, Kind::Weapon},
    {0x78504a1334a7c78aull, 72, Kind::Jetpack},
    {0xa9a723d184ed6342ull, 76, Kind::Jetpack},
    {0x4db911d724446d1bull, 94, Kind::Fly},
    {0x3e5bd5e4fd59a382ull, 148, Kind::Fly},
    {0x2134a1c835ca83baull, 89, Kind::Fly},
    {0x7a5ab1776e23dd7bull, 83, Kind::FlyVertical},
    {0x5444ba6589b210b5ull, 181, Kind::FlyVertical},
    {0x7e792ef5eb794a6full, 167, Kind::FlyVertical},
    {0x971b5114afb1446dull, 61, Kind::FireTraining},
    {0xa25dbbbcdf15cf97ull, 167, Kind::FireTraining},
    {0xfa9f717b8b707be3ull, 94, Kind::Target},
    {0x8ba39b82e30ea989ull, 88, Kind::SwitchWeapon},
    {0xfa251c1cb44a7d52ull, 23, Kind::Continue},
};
inline Kind Identify(std::string_view text) {
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
    uint64_t hash = 14695981039346656037ull;
    for (unsigned char c : text) hash = (hash ^ c) * 1099511628211ull;
    for (const auto& entry : entries)
        if (entry.hash == hash && entry.size == text.size()) return entry.kind;
    return Kind::None;
}
}
