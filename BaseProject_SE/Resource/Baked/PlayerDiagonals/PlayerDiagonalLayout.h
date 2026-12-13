#pragma once
#include <cstdint>
namespace PlayerDiagonalAnimation
{
constexpr unsigned AtlasWidth=3072, AtlasHeight=4608, Rows=48;
constexpr unsigned FrameSize=192, Frames=8, AnchorX=96, AnchorY=144;
constexpr std::uint32_t Magic=0x31474450u, FingerprintLow=0xeaec6476u, FingerprintHigh=0x3540923eu;
constexpr unsigned Columns=2, Human=2, Guard=3, CommunityFirst=4, Survivor=11;
// Groups: sword, spear, human, guard, community 0..6, survivor. Directions: SW, SE, NE, NW.
}
