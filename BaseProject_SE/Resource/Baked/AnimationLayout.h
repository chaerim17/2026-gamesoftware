#pragma once
#include <cstdint>
namespace ResourceAnimation
{
constexpr unsigned AtlasWidth=4096, AtlasHeight=4096;
constexpr std::uint32_t Magic=0x32544152, Count=367, FingerprintLow=0x355e35b3u, FingerprintHigh=0x47b0ed64u;
constexpr const char* BuildId="47b0ed64355e35b3";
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
constexpr unsigned PlayerSword=187;
constexpr unsigned IconSword=275;
constexpr unsigned PlayerSpear=276;
constexpr unsigned IconSpear=364;
constexpr unsigned GroundSword=365;
constexpr unsigned GroundSpear=366;
constexpr float CombatIdleSeconds[]={2.00000000f,2.00000000f};
constexpr float CombatWalkStride[]={0.66670000f,0.66670000f};
constexpr float CombatRunStride[]={1.95009750f,1.95009750f};
constexpr float CombatAttackSeconds[]={1.20000000f,1.20000000f};
constexpr float CombatHitSeconds[]={0.60000000f,0.60000000f};
}
