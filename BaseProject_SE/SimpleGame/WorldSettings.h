#pragma once

namespace WorldSettings
{
    // 마을 내부 크기는 그대로 두고 거점 사이의 야외 공간을 늘림.
    constexpr int Width = 768, Height = 704, ExplorationCellSize = 8;
    constexpr float WildernessConvoyPace = 1.6f;
    static_assert(Width % ExplorationCellSize == 0 && Height % ExplorationCellSize == 0,
        "World size must match the exploration grid.");
}
