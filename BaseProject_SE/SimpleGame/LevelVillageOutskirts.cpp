#include "stdafx.h"
#include "LevelMap.h"
#include "../Resource/Baked/OutskirtsLayout.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace
{
    Point Turn(Point p, int direction)
    {
        // 원본 GLB의 Y축 회전과 같은 수평 변환임.
        switch (direction % 4)
        {
            case 1:
                return {p.y, -p.x};
            case 2:
                return {-p.x, -p.y};
            case 3:
                return {-p.y, p.x};
            default:
                return p;
        }
    }
}

float LevelMap::SurfaceHeightAt(Point point, bool& found) const
{
    found = false;
    float height = -100;
    float nearest = .18f * .18f, stepHeight = -100;
    auto entry = surfaceCells.find(Index(point));
    if (entry == surfaceCells.end())
        return 0;
    for (int index : entry->second)
    {
        const auto& t = walkSurfaces[index];
        float den = (t.b.y - t.c.y) * (t.a.x - t.c.x) + (t.c.x - t.b.x) * (t.a.y - t.c.y);
        if (std::fabs(den) < .000001f)
            continue;
        float a = ((t.b.y - t.c.y) * (point.x - t.c.x) + (t.c.x - t.b.x) * (point.y - t.c.y)) / den;
        float b = ((t.c.y - t.a.y) * (point.x - t.c.x) + (t.a.x - t.c.x) * (point.y - t.c.y)) / den;
        if (a >= -.0001f && b >= -.0001f && a + b <= 1.0001f)
        {
            height = std::max(height, a * t.za + b * t.zb + (1 - a - b) * t.zc);
            found = true;
        }
        else if (t.stepping)
        {
            // 떨어진 돌 사이의 짧은 틈만 발 디딤으로 보정함. 넓은 물길은 연결하지 않음.
            Point vertices[] = {t.a, t.b, t.c};
            float heights[] = {t.za, t.zb, t.zc};
            for (int edge = 0; edge < 3; ++edge)
            {
                Point start = vertices[edge], end = vertices[(edge + 1) % 3];
                float dx = end.x - start.x, dy = end.y - start.y;
                float length = dx * dx + dy * dy;
                float u =
                    length > .000001f
                        ? std::clamp(((point.x - start.x) * dx + (point.y - start.y) * dy) / length, 0.f, 1.f)
                        : 0;
                float x = point.x - start.x - u * dx, y = point.y - start.y - u * dy;
                float distance = x * x + y * y;
                if (distance <= nearest)
                {
                    nearest = distance;
                    stepHeight = heights[edge] + u * (heights[(edge + 1) % 3] - heights[edge]);
                }
            }
        }
    }
    if (stepHeight > -99)
    {
        height = std::max(height, stepHeight);
        found = true;
    }
    return found ? height : 0;
}

float LevelMap::WalkHeightAt(Point point) const
{
    bool found;
    return std::max(0.f, SurfaceHeightAt(point, found));
}

float LevelMap::GroundHeightAt(Point point) const
{
    for (const auto& channel : channels)
        if (std::fabs(point.x - channel.center.x) < channel.halfX &&
            std::fabs(point.y - channel.center.y) < channel.halfY)
            return -.22f;
    return 0;
}

bool LevelMap::TerrainFooting(Point point) const
{
    bool supported;
    float support = SurfaceHeightAt(point, supported);
    float center = std::max(0.f, support);
    // 징검돌에서는 몸통이 아닌 발 중심이 실제 보행면에 올라가 있는지 확인함.
    for (const auto& channel : channels)
        if (channel.halfY > .5f && std::fabs(point.x - channel.center.x) < channel.halfX &&
            std::fabs(point.y - channel.center.y) < .75f && (!supported || support < 0))
            return false;
    for (float x : {-.22f, .22f})
        for (float y : {-.22f, .22f})
        {
            Point foot = {point.x + x, point.y + y};
            bool found;
            float height = SurfaceHeightAt(foot, found);
            if (std::fabs(std::max(0.f, height) - center) > .28f)
                return false;
        }
    return true;
}

void LevelMap::BuildVillageOutskirts()
{
    using namespace OutskirtsResources;
    const size_t firstLifeSpot = lifeSpots.size();
    outskirtsProps.clear();
    walkSurfaces.clear();
    surfaceCells.clear();
    channels.clear();

    auto add = [&](int village, Point origin, int asset, Point offset, int facing = 0, bool ground = false)
    {
        Point position = {origin.x + offset.x, origin.y + offset.y};
        outskirtsProps.push_back({position, asset, facing, village, ground});
        const auto& bounds = BoundsTable[asset];
        Point corners[] = {Turn({bounds.minX, bounds.minY}, facing),
            Turn({bounds.minX, bounds.maxY}, facing),
            Turn({bounds.maxX, bounds.minY}, facing),
            Turn({bounds.maxX, bounds.maxY}, facing)};
        float minX = corners[0].x, maxX = minX, minY = corners[0].y, maxY = minY;
        for (Point p : corners)
        {
            minX = std::min(minX, p.x);
            maxX = std::max(maxX, p.x);
            minY = std::min(minY, p.y);
            maxY = std::max(maxY, p.y);
        }
        for (float y = std::floor(minY) - 1; y <= std::ceil(maxY) + 1; ++y)
            for (float x = std::floor(minX) - 1; x <= std::ceil(maxX) + 1; ++x)
            {
                int cell = Index({position.x + x, position.y + y});
                if (cell >= 0 && cells[cell] != Tile::Water)
                {
                    cells[cell] = Tile::Grass;
                    structures[cell] = true;
                }
            }
        auto transform = [&](float x, float y)
        {
            Point p = Turn({x, y}, facing);
            return Point{p.x + position.x, p.y + position.y};
        };
        auto span = Spans[asset];
        for (unsigned i = 0; i < span.count; ++i)
        {
            const auto& box = Boxes[span.first + i];
            PlaceStaticObstacle(transform(box.x, box.y), {box.hx, box.hy}, -facing * 1.5707963268f);
        }
        auto walk = WalkSpans[asset];
        for (unsigned i = 0; i < walk.count; ++i)
        {
            const auto& t = Walks[walk.first + i];
            bool stepping = asset == Valley_Stepping_Stones_2m || asset == Valley_Stepping_Stones_4m;
            SurfaceTriangle triangle = {transform(t.ax, t.ay),
                transform(t.bx, t.by),
                transform(t.cx, t.cy),
                t.az,
                t.bz,
                t.cz,
                stepping};
            int index = static_cast<int>(walkSurfaces.size());
            walkSurfaces.push_back(triangle);
            float minX = std::min({triangle.a.x, triangle.b.x, triangle.c.x});
            float maxX = std::max({triangle.a.x, triangle.b.x, triangle.c.x});
            float minY = std::min({triangle.a.y, triangle.b.y, triangle.c.y});
            float maxY = std::max({triangle.a.y, triangle.b.y, triangle.c.y});
            if (stepping)
            {
                minX -= .18f;
                maxX += .18f;
                minY -= .18f;
                maxY += .18f;
            }
            for (int y = static_cast<int>(std::floor(minY + Height * .5f));
                y <= static_cast<int>(std::floor(maxY + Height * .5f));
                ++y)
                for (int x = static_cast<int>(std::floor(minX + Width * .5f));
                    x <= static_cast<int>(std::floor(maxX + Width * .5f));
                    ++x)
                    if (x >= 0 && x < Width && y >= 0 && y < Height)
                        surfaceCells[y * Width + x].push_back(index);
        }
        // 실제 서 있는 작업점만 주민 일과 후보로 연결함. 앉는 점은 사용하지 않음.
        for (const auto& marker : Markers)
            if (marker.asset == asset && std::string(marker.name).find("Work_Point") != std::string::npos)
                lifeSpots.push_back({transform(marker.x, marker.y), village, village == 1 ? 8 : 5, "work"});
    };

    auto clearApproach = [&](const std::vector<Point>& path)
    {
        for (Point p : path)
            for (Point offset : {Point{0, 0}, Point{1, 0}, Point{-1, 0}, Point{0, 1}, Point{0, -1}})
            {
                int cell = Index({p.x + offset.x, p.y + offset.y});
                if (cell >= 0 && !structures[cell] && cells[cell] != Tile::Water)
                    cells[cell] = Tile::Grass;
            }
    };
    auto clearReuse = [&](Point p)
    {
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
            {
                int cell = Index({p.x + x, p.y + y});
                if (cell >= 0 && cells[cell] != Tile::Water)
                {
                    cells[cell] = Tile::Grass;
                    structures[cell] = true;
                }
            }
    };

    for (int village = 0; village < static_cast<int>(villages.size()); ++village)
    {
        Point origin{};
        Point gate{};
        bool placed = false;
        // 기존 성문에서 바깥으로 나간 가까운 숲에 배치함. 마을·물·시설·기존 길은 보존함.
        for (const auto& entry : gates)
        {
            if (entry.village != village)
                continue;
            Point direction = {
                entry.position.x - villages[village].center.x, entry.position.y - villages[village].center.y};
            float length = std::hypot(direction.x, direction.y);
            if (length < 1)
                continue;
            for (float reach : {24.f, 32.f, 40.f})
            {
                Point desired = {entry.position.x + direction.x / length * reach,
                    entry.position.y + direction.y / length * reach};
                int center = Index(desired);
                if (center < 0)
                    continue;
                Point candidate = Center(center);
                bool free = true;
                for (int y = -13; y <= 13 && free; ++y)
                    for (int x = -18; x <= 18; ++x)
                    {
                        Point p = {candidate.x + x, candidate.y + y};
                        int cell = Index(p);
                        if (cell < 0 || VillageAt(p) >= 0 || structures[cell] || encounterBlocked[cell] ||
                            cells[cell] == Tile::Water || dirtSurface[cell])
                        {
                            free = false;
                            break;
                        }
                    }
                if (!free || FindPath(entry.position, candidate).empty())
                    continue;
                origin = candidate;
                gate = entry.position;
                placed = true;
                break;
            }
            if (placed)
                break;
        }
        if (!placed)
            continue;
        for (int y = -13; y <= 13; ++y)
            for (int x = -18; x <= 18; ++x)
            {
                int cell = Index({origin.x + x, origin.y + y});
                // 판 전체를 비우지 않고 작업장·통로 주변만 정리함.
                if (village != 0 && std::abs(x) <= 15 && std::abs(y) <= 9)
                    cells[cell] = Tile::Grass;
            }
        auto path = FindPath(gate, {origin.x, origin.y - 8});
        clearApproach(path);
        if (village == 1)
        {
            add(village, origin, Home_Stump_1, {-9, -3});
            add(village, origin, Home_Stump_2, {-6, -5});
            add(village, origin, Home_Stump_3, {-11, 1});
            add(village, origin, Home_Felled_Tree, {-7, 2});
            add(village, origin, Home_Stacked_Logs, {-5, 6});
            add(village, origin, Home_Sawing_Trestle, {-9, 6});
            add(village, origin, Home_Rebuild_Foundation, {6, 3});
            add(village, origin, Home_Rebuild_Timber_Frame, {6, 3});
            for (int y = -8; y <= 8; y += 4)
                add(village, origin, Camp_Trampled_Grass_Patch, {0.f, static_cast<float>(y)}, 0, true);
        }
        else if (village == 0)
        {
            // 숲속의 두 굽은 샛길이 다시 합쳐짐. 낮은 식생은 통행을 막지 않음.
            for (int step = 0; step < 9; ++step)
            {
                float y = -8.f + step * 2;
                float side = std::sin(step * 3.14159265f / 8) * 6;
                for (float sign : {-1.f, 1.f})
                {
                    add(village, origin, Camp_Trampled_Grass_Patch, {side * sign, y}, 0, true);
                    if (step % 2 == 0)
                        add(village, origin, Camp_Low_Shrub_1 + step % 3, {side * sign + sign * 2, y});
                }
            }
            add(village, origin, Camp_Exposed_Roots, {-3, 0}, 0, true);
            add(village, origin, Camp_Torn_Cloth, {4, 3}, 0, true);
            add(village, origin, Camp_Broken_Handcart, {10, 1});
            Point baggage = {origin.x + 10, origin.y - 4};
            clearReuse(baggage);
            props.push_back({baggage, ModelKind::StoryBaggage, .5f, 0, true});
            PlaceStaticObstacle(baggage, {.6f, .6f}, 0);
        }
        else if (village == 2)
        {
            for (int y = -8; y <= 8; y += 4)
                for (float x : {-1.5f, 1.5f})
                    add(village, origin, Market_Wheel_Ruts_Patch, {x, static_cast<float>(y)}, 0, true);
            for (int y = -6; y <= 6; y += 4)
                for (float x : {-5.f, 5.f})
                    add(village, origin, Market_Road_Kerbs_4m, {x, static_cast<float>(y)}, 1);
            // 두 경사로의 높은 끝을 연결함. 중앙은 0.4m이고 양끝은 지면으로 내려옴.
            add(village, origin, Market_Dirt_Ramp_4m, {8, 0}, 0, true);
            add(village, origin, Market_Dirt_Ramp_4m, {4, 0}, 2, true);
            add(village, origin, Camp_Trampled_Grass_Patch, {9, 5}, 0, true);
            Point supplies = {origin.x + 9, origin.y + 6};
            clearReuse(supplies);
            outskirtsProps.push_back({supplies, -10, 0, village, false});
            outskirtsProps.push_back({{supplies.x + 1.6f, supplies.y}, -4, 0, village, false});
            PlaceStaticObstacle(supplies, {1.1f, .55f}, 0);
        }
        else if (village == 3)
        {
            for (int x = -10; x <= 10; x += 4)
            {
                add(village, origin, Settlement_Field_Ridge_4m, {static_cast<float>(x), -4}, 0, true);
                add(village, origin, Settlement_Rubble_Boundary_4m, {static_cast<float>(x), 4});
                add(village, origin, Settlement_Small_Drain_4m, {static_cast<float>(x), -6}, 0, true);
            }
            add(village, origin, Settlement_Low_Mound_4m, {-4, 0}, 0, true);
            add(village, origin, Settlement_Low_Mound_2m, {4, 0}, 0, true);
            channels.push_back({{origin.x, origin.y - 6}, 12, .3f});
        }
        else
        {
            // 24m 물길: 목교, 징검돌, 양끝 우회로의 세 선택을 남김.
            for (int x = -10; x <= 10; x += 4)
            {
                add(village, origin, Valley_Stream_Bed_4m, {static_cast<float>(x), 0}, 0, true);
                add(village, origin, Valley_Stream_Water_4m, {static_cast<float>(x), 0}, 0, true);
            }
            add(village, origin, Valley_Wood_Bridge_2m, {-6, 0}, 0, true);
            add(village, origin, Valley_Stepping_Stones_2m, {6, 0}, 0, true);
            add(village, origin, Valley_Retaining_End_2m, {-9, 5});
            add(village, origin, Valley_Retaining_Straight_4m, {-6, 5});
            add(village, origin, Valley_Retaining_Curve_2m, {-4, 5});
            add(village, origin, Valley_Low_Cliff_4m, {4, 6});
            channels.push_back({origin, 12, 1.2f});
            for (int x = -12; x <= 12; ++x)
            {
                int cell = Index({origin.x + x, origin.y});
                bool found;
                float height = SurfaceHeightAt(Center(cell), found);
                if (std::abs(x) < 12 && (!found || height < 0))
                    cells[cell] = Tile::Water;
            }
        }
        auto approach = FindPath(gate, {origin.x, origin.y - 8});
        clearApproach(approach);
        for (size_t step = 3; step < approach.size(); step += 4)
        {
            Point p = approach[step];
            if (VillageAt(p) < 0 && !IsStructure(Index(p)))
                add(village,
                    p,
                    village == 2 ? Market_Wheel_Ruts_Patch : Camp_Trampled_Grass_Patch,
                    {0, 0},
                    0,
                    true);
        }
    }
    // 높이의 급격한 경계는 격자 길찾기에서도 통행 셀로 취급하지 않음.
    for (const auto& entry : surfaceCells)
        if (!TerrainFooting(Center(entry.first)))
            encounterBlocked[entry.first] = true;
    auto first = lifeSpots.begin() + firstLifeSpot;
    lifeSpots.erase(std::remove_if(first,
                        lifeSpots.end(),
                        [&](const LifeSpot& spot)
                        {
                            return !CanOccupy(spot.position) ||
                                   FindPath(villages[spot.village].center, spot.position).empty();
                        }),
        lifeSpots.end());
}
