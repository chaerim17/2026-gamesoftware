#include "stdafx.h"
#include "LevelMap.h"
#include "../Resource/Baked/AnimationLayout.h"
#include "../Resource/Baked/VillageDensityLayout.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

void LevelMap::BuildVillageDensity()
{
    using namespace VillageDensityResources;
    densityProps.clear();
    std::vector<bool> reserved(Count, false);
    auto reserve = [&](Point point, Point half)
    {
        for (int y = static_cast<int>(std::floor(point.y - half.y + Height * .5f));
            y <= static_cast<int>(std::ceil(point.y + half.y + Height * .5f));
            ++y)
            for (int x = static_cast<int>(std::floor(point.x - half.x + Width * .5f));
                x <= static_cast<int>(std::ceil(point.x + half.x + Width * .5f));
                ++x)
                if (x >= 0 && x < Width && y >= 0 && y < Height)
                    reserved[y * Width + x] = true;
    };
    for (const auto& b : buildings)
        reserve(b.position, {b.halfSize.x + 1, b.halfSize.y + 1});
    for (const auto& prop : props)
    {
        unsigned id = static_cast<unsigned>(prop.kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
        if (id >= sizeof(ResourceAnimation::VillageHalfX) / sizeof(float))
            continue;
        float hx = ResourceAnimation::VillageHalfX[id] * prop.scale,
              hy = ResourceAnimation::VillageHalfY[id] * prop.scale;
        if (prop.facing % 2)
            std::swap(hx, hy);
        reserve(prop.position, {hx + .5f, hy + .5f});
    }
    for (const auto& spot : lifeSpots)
        reserve(spot.position, {1.8f, 1.8f});
    for (const auto& gate : gates)
        reserve(gate.position, {3, 3});
    for (const auto& village : villages)
        reserve(village.center, {4, 4});

    struct Part
    {
        int asset;
        Point offset;
    };

    struct Box
    {
        Point position, half;
        float angle;
    };

    // 캠프는 새 주택 대신 공동 텃밭·빨래 공간, 교역마을은 좁은 연립형 주택을 우선함.
    const int targets[] = {3, 8, 10, 10, 8};
    for (int village = 0; village < static_cast<int>(villages.size()); ++village)
    {
        Point center = villages[village].center;
        // 판정 범위는 모든 후보와 부품의 실측 바닥 범위를 포함함.
        float extent = 0;
        for (const auto& b : Footprints)
            extent = std::max(
                extent, std::max({std::fabs(b.x0), std::fabs(b.x1), std::fabs(b.y0), std::fabs(b.y1)}));
        int radius = 48 + static_cast<int>(std::ceil(extent)) + 8;
        int left = std::max(0, static_cast<int>(std::floor(center.x + Width * .5f)) - radius);
        int right = std::min(Width - 1, static_cast<int>(std::ceil(center.x + Width * .5f)) + radius);
        int top = std::max(0, static_cast<int>(std::floor(center.y + Height * .5f)) - radius);
        int bottom = std::min(Height - 1, static_cast<int>(std::ceil(center.y + Height * .5f)) + radius);
        int localWidth = right - left + 1, localHeight = bottom - top + 1, pitch = localWidth + 1;
        std::vector<unsigned char> blocked(localWidth * localHeight);
        std::vector<int> prefix(pitch * (localHeight + 1), 0);
        bool prefixDirty = true;
        auto refreshCell = [&](int x, int y)
        {
            if (x < left || x > right || y < top || y > bottom)
                return;
            int cell = y * Width + x;
            blocked[(y - top) * localWidth + x - left] =
                !ContainsVillage(village, Center(cell)) || reserved[cell] || structures[cell] ||
                dirtSurface[cell] || cells[cell] == Tile::Water || cells[cell] == Tile::Rock ||
                !CanOccupy(Center(cell));
            prefixDirty = true;
        };
        for (int y = top; y <= bottom; ++y)
            for (int x = left; x <= right; ++x)
                refreshCell(x, y);
        auto rebuildPrefix = [&]()
        {
            if (!prefixDirty)
                return;
            for (int y = 0; y < localHeight; ++y)
            {
                int row = 0;
                for (int x = 0; x < localWidth; ++x)
                {
                    row += blocked[y * localWidth + x];
                    prefix[(y + 1) * pitch + x + 1] = prefix[y * pitch + x + 1] + row;
                }
            }
            prefixDirty = false;
        };
        auto freeRectangle = [&](Point low, Point high)
        {
            int x0 = static_cast<int>(std::floor(low.x + Width * .5f)),
                x1 = static_cast<int>(std::ceil(high.x + Width * .5f));
            int y0 = static_cast<int>(std::floor(low.y + Height * .5f)),
                y1 = static_cast<int>(std::ceil(high.y + Height * .5f));
            if (x0 < left || x1 > right || y0 < top || y1 > bottom)
                return false;
            x0 -= left;
            y0 -= top;
            x1 = x1 - left + 1;
            y1 = y1 - top + 1;
            return prefix[y1 * pitch + x1] - prefix[y0 * pitch + x1] - prefix[y1 * pitch + x0] +
                       prefix[y0 * pitch + x0] ==
                   0;
        };
        std::vector<Point> candidates;
        for (int y = -48; y <= 48; y += 2)
            for (int x = -48; x <= 48; x += 2)
                candidates.push_back({center.x + x, center.y + y});
        std::stable_sort(candidates.begin(),
            candidates.end(),
            [&](Point a, Point b)
            {
                float ax = a.x - center.x, ay = a.y - center.y, bx = b.x - center.x, by = b.y - center.y;
                return ax * ax + ay * ay < bx * bx + by * by;
            });
        for (int plot = 0; plot < targets[village]; ++plot)
        {
            rebuildPrefix();
            int house =
                village == 2 ? Village_Row_House : (plot % 2 ? Village_Small_House_B : Village_Small_House_A);
            const int cropStages[3][4] = {
                {Crop_Leaf_Planted, Crop_Leaf_Growing, Crop_Leaf_Ripe, Crop_Leaf_Harvested},
                {Crop_Root_Planted, Crop_Root_Growing, Crop_Root_Ripe, Crop_Root_Harvested},
                {Crop_Bean_Planted, Crop_Bean_Growing, Crop_Bean_Ripe, Crop_Bean_Harvested}};
            int crop = cropStages[plot % 3][plot % 4];
            std::vector<Part> parts = {{Garden_Bed_Square, {2, 0}},
                {crop, {2, 0}},
                {Garden_Bed_Long, {4, 0}},
                {Crop_Root_Planted, {4, 0}},
                {Garden_Water_Barrel, {4, 2.5f}},
                {village == 4 ? Boundary_Stone_Straight : Boundary_Timber_Straight, {-4, -4.6f}},
                {Boundary_Hedge_Straight, {1, -5}},
                {Alley_Storage_Jar, {-4, 1}},
                {Alley_Woven_Basket, {3, 3.7f}},
                {Boundary_Yard_Bench, {1, 4.2f}}};
            if (village != 0)
                parts.push_back({house, {-2, -1}});
            else
            {
                parts.push_back({Boundary_Laundry_Line, {-3, -1}});
                parts.push_back({Alley_Laundry_Basket, {-2, 1}});
                parts.push_back({Alley_Small_Drying_Rack, {-3, -3}});
            }
            if (village != 0 && plot % 3 == 2)
                parts.push_back({Village_House_Annex, {2, -3}});
            if (plot % 3 == 2)
                parts.push_back({Garden_Bean_Trellis, {2, 0}});
            if (village == 2)
                parts.push_back({Alley_Wood_Barrel, {4, 4}});
            parts.push_back({Boundary_Open_Garden_Gate, {3, 4.8f}});
            parts.push_back({Garden_Watering_Can, {4.5f, 3}});
            parts.push_back({Alley_Broom, {-4, 2.4f}});
            parts.push_back({Alley_Drain_Channel, {-.2f, 2}});
            parts.push_back({Alley_Drain_Crossing, {-.2f, 2}});
            if (village == 0 || plot % 3 != 2)
                parts.push_back({plot % 2 ? Garden_Tool_Rack : Garden_Compost_Bin, {2, -3}});
            Point approachLocal = {-2, 3.2f};
            if (village != 0)
                for (const auto& anchor : Anchors)
                    if (anchor.asset == house && std::strcmp(anchor.activity, "Approach_Point") == 0)
                        approachLocal = {-2 + anchor.x, -1 + anchor.y};
            Point exitLocal = {approachLocal.x, std::max(5.5f, approachLocal.y + .8f)};
            float x0 = 0, y0 = 0, x1 = 0, y1 = exitLocal.y;
            for (const auto& part : parts)
            {
                const auto& b = Footprints[part.asset];
                x0 = std::min(x0, part.offset.x + b.x0);
                y0 = std::min(y0, part.offset.y + b.y0);
                x1 = std::max(x1, part.offset.x + b.x1);
                y1 = std::max(y1, part.offset.y + b.y1);
            }
            Point chosen{};
            int facing = 0;
            float best = std::numeric_limits<float>::max();
            std::vector<Point> chosenRoute;
            std::vector<Box> chosenBoxes;
            // 마을 안 빈터만 쓰며 기존 길·작업점·물·벽은 지우지 않음.
            for (Point origin : candidates)
            {
                int direction = origin.y > center.y ? 1 : 0;
                float sign = direction ? -1.f : 1.f;
                Point low = {
                    origin.x + (direction ? -x1 : x0) - .8f, origin.y + (direction ? -y1 : y0) - .8f};
                Point high = {
                    origin.x + (direction ? -x0 : x1) + .8f, origin.y + (direction ? -y0 : y1) + .8f};
                float score = std::hypot(origin.x - center.x, origin.y - center.y);
                if (score >= best)
                    continue;
                if (!freeRectangle(low, high))
                    continue;
                std::vector<Box> boxes;
                for (const auto& part : parts)
                {
                    const auto& span = Spans[part.asset];
                    for (unsigned i = 0; i < span.count; ++i)
                    {
                        const auto& b = Collisions[span.first + i];
                        boxes.push_back({{origin.x + sign * (part.offset.x + b.x),
                                             origin.y + sign * (part.offset.y + b.y)},
                            {b.hx, b.hy},
                            b.angle + direction * 3.14159265f});
                    }
                }
                auto safe = [&](Point point)
                {
                    if (!CanOccupy(point))
                        return false;
                    for (const auto& box : boxes)
                    {
                        float c = std::cos(box.angle), s = std::sin(box.angle), dx = point.x - box.position.x,
                              dy = point.y - box.position.y;
                        float ox = std::max(0.f, std::fabs(c * dx - s * dy) - box.half.x);
                        float oy = std::max(0.f, std::fabs(s * dx + c * dy) - box.half.y);
                        if (ox * ox + oy * oy < .95f * .95f)
                            return false;
                    }
                    return true;
                };
                Point approach = {origin.x + approachLocal.x * sign, origin.y + approachLocal.y * sign};
                Point exit = {origin.x + exitLocal.x * sign, origin.y + exitLocal.y * sign};
                if (!safe(approach) || !safe(exit))
                    continue;
                bool clear = true;
                for (int step = 0; step <= 24; ++step)
                    if (!safe({approach.x, approach.y + (exit.y - approach.y) * step / 24.f}))
                        clear = false;
                if (!clear)
                    continue;
                auto route = FindPath(exit, center);
                if (route.empty())
                    continue;
                for (const auto& point : route)
                    if (!ContainsVillage(village, point) || !safe(point))
                    {
                        clear = false;
                        break;
                    }
                if (!clear)
                    continue;
                chosen = origin;
                facing = direction;
                best = score;
                chosenRoute = std::move(route);
                chosenBoxes = std::move(boxes);
                break;
            }
            if (best == std::numeric_limits<float>::max())
                continue;
            float sign = facing ? -1.f : 1.f;
            Point low = {chosen.x + (facing ? -x1 : x0), chosen.y + (facing ? -y1 : y0)};
            Point high = {chosen.x + (facing ? -x0 : x1), chosen.y + (facing ? -y0 : y1)};
            reserve({(low.x + high.x) * .5f, (low.y + high.y) * .5f},
                {(high.x - low.x) * .5f + .8f, (high.y - low.y) * .5f + .8f});
            for (int y = static_cast<int>(std::floor(low.y + Height * .5f));
                y <= static_cast<int>(std::ceil(high.y + Height * .5f));
                ++y)
                for (int x = static_cast<int>(std::floor(low.x + Width * .5f));
                    x <= static_cast<int>(std::ceil(high.x + Width * .5f));
                    ++x)
                    if (x >= 0 && x < Width && y >= 0 && y < Height && cells[y * Width + x] == Tile::Tree)
                        cells[y * Width + x] = Tile::Grass;
            for (const auto& box : chosenBoxes)
            {
                PlaceStaticObstacle(box.position, box.half, box.angle);
                float extent = std::max(box.half.x, box.half.y) + 2;
                for (int y = static_cast<int>(box.position.y - extent + Height * .5f);
                    y <= static_cast<int>(box.position.y + extent + Height * .5f);
                    ++y)
                    for (int x = static_cast<int>(box.position.x - extent + Width * .5f);
                        x <= static_cast<int>(box.position.x + extent + Width * .5f);
                        ++x)
                        if (x >= 0 && x < Width && y >= 0 && y < Height && !CanOccupy(Center(y * Width + x)))
                            structures[y * Width + x] = true;
            }
            for (const auto& part : parts)
            {
                Point position = {chosen.x + sign * part.offset.x, chosen.y + sign * part.offset.y};
                const auto& b = Footprints[part.asset];
                densityProps.push_back({position,
                    {std::max(std::fabs(b.x0), std::fabs(b.x1)), std::max(std::fabs(b.y0), std::fabs(b.y1))},
                    part.asset,
                    facing,
                    village});
                for (const auto& anchor : Anchors)
                    if (anchor.asset == part.asset && std::strcmp(anchor.activity, "Work_Point") == 0)
                    {
                        Point point = {position.x + sign * anchor.x, position.y + sign * anchor.y};
                        if (CanOccupy(point) && !FindPath(center, point).empty())
                            lifeSpots.push_back({point, village, 8, "work"});
                    }
            }
            Point approach = {chosen.x + approachLocal.x * sign, chosen.y + approachLocal.y * sign};
            auto lane = FindPath(approach, chosenRoute.front());
            lane.insert(lane.end(), chosenRoute.begin(), chosenRoute.end());
            for (const auto& point : lane)
            {
                int cell = Index(point);
                if (cell >= 0 && !structures[cell] && CanOccupy(point))
                    dirtSurface[cell] = true;
            }
            // 새 골목 주변 나무만 정리함. 기존 바위·물·구조물은 건드리지 않음.
            for (Point point : lane)
                for (float dy : {-1.f, 0.f, 1.f})
                    for (float dx : {-1.f, 0.f, 1.f})
                    {
                        Point near = {point.x + dx, point.y + dy};
                        int cell = Index(near);
                        if (cell >= 0 && ContainsVillage(village, near) && !structures[cell] &&
                            cells[cell] == Tile::Tree)
                            cells[cell] = Tile::Grass;
                    }
            // 구획 충돌·예약 여백과 새 골목만 갱신함. 실패한 후보는 캐시를 무효화하지 않음.
            for (int y = static_cast<int>(std::floor(low.y + Height * .5f)) - 4;
                y <= static_cast<int>(std::ceil(high.y + Height * .5f)) + 4;
                ++y)
                for (int x = static_cast<int>(std::floor(low.x + Width * .5f)) - 4;
                    x <= static_cast<int>(std::ceil(high.x + Width * .5f)) + 4;
                    ++x)
                    refreshCell(x, y);
            for (Point point : lane)
            {
                int cell = Index(point);
                if (cell >= 0)
                    refreshCell(cell % Width, cell / Width);
            }
        }
    }
}
