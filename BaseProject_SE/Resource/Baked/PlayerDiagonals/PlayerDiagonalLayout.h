#pragma once
#include <cstdint>
namespace PlayerDiagonalAnimation
{
constexpr unsigned AtlasWidth=1536, AtlasHeight=1536, Rows=8;
constexpr unsigned FrameSize=192, Frames=8, AnchorX=96, AnchorY=144;
constexpr std::uint32_t Magic=0x31474450u, FingerprintLow=0xfd84c042u, FingerprintHigh=0xd5fd3c29u;
// Rows per weapon: SW, SE, NE, NW (screen coordinates).
}
