#pragma once
#include <cmath>

namespace NpcWalking
{
    // 일반 보행은 화면상 초당 64픽셀, 64픽셀마다 한 보행 주기로 맞춤.
    constexpr float ScreenSpeed = 64.f, StridePixels = 64.f, RunStridePixels = 96.f;

    inline float ScreenDistance(float dx, float dy)
    {
        float x = (dx - dy) * 28.f, y = (dx + dy) * 15.f;
        return std::sqrt(x * x + y * y);
    }

    // 정규화된 월드 이동 방향으로 이번 프레임의 이동 거리를 구함.
    inline float Step(float dx, float dy, float dt)
    {
        float projected = ScreenDistance(dx, dy);
        return projected > .00001f ? ScreenSpeed * dt / projected : 0.f;
    }
}
