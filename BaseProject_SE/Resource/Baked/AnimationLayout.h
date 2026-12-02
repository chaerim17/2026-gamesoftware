#pragma once
#include <cstdint>
namespace ResourceAnimation
{
constexpr unsigned AtlasWidth=4096, AtlasHeight=4096;
constexpr std::uint32_t Magic=0x32544152, Count=376, FingerprintLow=0x3e9f5f44u, FingerprintHigh=0x3d6ec6cfu;
constexpr const char* BuildId="3d6ec6cf3e9f5f44";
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
constexpr unsigned Watchtower=367;
constexpr unsigned ClimbPlayer=368;
constexpr float CombatIdleSeconds[]={2.00000000f,2.00000000f};
constexpr float CombatWalkStride[]={0.66670000f,0.66670000f};
constexpr float CombatRunStride[]={1.95009750f,1.95009750f};
constexpr float CombatAttackSeconds[]={1.20000000f,1.20000000f};
constexpr float CombatHitSeconds[]={0.60000000f,0.60000000f};
constexpr float WatchtowerScale=0.62816828f, ClimbScale=1.00000000f;
constexpr float WatchtowerDeckHeight=146.20000000f, ClimbSeconds=1.20000000f, ClimbPixelsPerSecond=15.55600000f;
constexpr float WatchtowerEntranceX=0.00000000f, WatchtowerEntranceY=1.04000000f;
constexpr float WatchtowerRopeX=1.34000000f, WatchtowerRopeY=-0.32000000f, WatchtowerRopeHeight=152.80000000f;
}
