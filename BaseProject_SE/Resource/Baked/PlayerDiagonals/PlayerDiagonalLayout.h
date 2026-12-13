#pragma once
#include <cstdint>
namespace PlayerDiagonalAnimation
{
constexpr unsigned AtlasWidth=4608, AtlasHeight=6144, Rows=96;
constexpr unsigned FrameSize=192, Frames=8, AnchorX=96, AnchorY=144;
constexpr std::uint32_t Magic=0x31474450u, FingerprintLow=0xe543c980u, FingerprintHigh=0xc0424253u;
constexpr unsigned Columns=3, Human=2, Guard=3, CommunityFirst=4, Survivor=11;
constexpr unsigned Survey=12, BanditWalk=13, BanditRun=14, LeaderWalk=15, LeaderRun=16;
constexpr unsigned CheckpointWarriorWalk=17, CheckpointWarriorCardinal=18, CheckpointSentryWalk=19, CheckpointSentryCardinal=20, ConvoyFirst=21;
// Groups: player/base, community/survivor, survey, bandit/leader walks and runs, remnants, convoy.
// Direction rows: SW, SE, NE, NW; remnant Cardinal groups: front, left, right, back.
}
