#pragma once
#include <cstdint>
namespace ResourceAnimation
{
constexpr std::uint32_t Magic=0x32544152, Count=187, FingerprintLow=0x8842c390u, FingerprintHigh=0x70df59dcu;
constexpr const char* BuildId="70df59dc8842c390";
constexpr float WalkStride[]={0.66670000f,0.95388000f,0.82032000f,1.03020000f};
constexpr float RunStride[]={1.95009750f,2.25000000f,1.93496000f,2.43000000f};
constexpr float IdleSeconds[]={2.00000000f,2.00000000f,2.00000000f,2.00000000f};
constexpr unsigned StoryHearth=177;
constexpr unsigned StoryBaggage=178;
constexpr unsigned StoryMarker=179;
constexpr unsigned StorySatchel=180;
constexpr unsigned StorySupplies=181;
constexpr unsigned StoryCampsite=182;
constexpr unsigned StoryBrazier=183;
constexpr unsigned StoryBurnedHouse=184;
constexpr unsigned StoryFenceCart=185;
constexpr unsigned StoryTent=186;
}
