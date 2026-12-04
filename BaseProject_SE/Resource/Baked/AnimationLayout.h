#pragma once
#include <cstdint>
namespace ResourceAnimation
{
constexpr unsigned AtlasWidth=4096, AtlasHeight=4096;
constexpr std::uint32_t Magic=0x32544152, Count=437, FingerprintLow=0x6332931bu, FingerprintHigh=0x96535ee6u;
constexpr const char* BuildId="96535ee66332931b";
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
constexpr unsigned VillageFirst[]={376,378,380,382,384,386,388,390,392,394,396,398,400,402,404,406,407,408,409,410,411,412,414,415,416,417,419,420,421,422,423,425,426,427,428,429,430,431,432,433,434,435,436};
constexpr unsigned VillageFrames[]={2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,1,1,1,1,1,2,1,1,1,2,1,1,1,1,2,1,1,1,1,1,1,1,1,1,1,1,1};
constexpr float VillageScales[]={0.86896243f,0.61975411f,0.70588163f,0.69666109f,0.74534079f,0.67039040f,0.64602898f,0.68278669f,0.86896243f,0.61975411f,0.71534947f,1.00000000f,0.86896243f,0.61975411f,0.94085082f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f,1.00000000f};
constexpr float VillageHalfX[]={1.77546863f,2.93500012f,2.00999999f,2.25999999f,2.00999999f,2.10999990f,2.25999999f,2.36251760f,1.76656199f,2.93500012f,1.90999997f,1.20000005f,1.76656199f,2.93500012f,1.76363134f,1.47546856f,0.60000002f,1.01546876f,0.57499999f,1.15999997f,0.93500000f,0.52500007f,1.74978581f,1.74999982f,0.56500000f,2.06500000f,1.06500000f,1.66499990f,1.76500005f,1.56500000f,1.81546859f,1.67888500f,0.79546873f,2.19546859f,1.04500000f,1.14500003f,1.21000004f,0.62000005f,0.72500002f,0.60000002f,1.00000000f,1.00000000f,1.00000000f};
constexpr float VillageHalfY[]={1.84999979f,1.81427670f,1.89999998f,1.70000005f,1.70000005f,2.00000000f,2.00000000f,2.02500033f,1.84999979f,1.81427670f,1.95000005f,1.10000002f,1.84999979f,1.81427670f,2.32500006f,0.11908960f,0.09000000f,0.11908960f,0.27100001f,0.94999999f,1.25000000f,1.99500000f,1.74978580f,0.99500000f,1.99500000f,0.06500000f,0.06500000f,0.08300000f,0.06500000f,1.51500005f,0.11908960f,1.63610239f,0.11908960f,0.11908960f,0.04500000f,0.04500000f,1.29999995f,0.19499999f,0.32100000f,0.37100000f,0.85000002f,0.85000002f,0.85000002f};
}
