#include "stdafx.h"
#include "LevelMap.h"
#include "../Resource/Baked/AnimationLayout.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

bool LevelMap::ContainsVillage(int village, Point position) const
{
    float x = position.x - villages[village].center.x, y = position.y - villages[village].center.y;
    auto oval = [&](float cx, float cy, float rx, float ry)
    {
        float a = (x - cx) / rx, b = (y - cy) / ry;
        return a * a + b * b <= 1;
    };
    switch (village)
    {
        case 0:
            return oval(0, 0, 20, 16) || oval(-11, -4, 9, 10) || oval(11, 4, 10, 10);
        case 1:
            return oval(-3, 2, 21, 17) || oval(10, -8, 9, 9);
        case 2:
            return std::fabs(x) < 27 && std::fabs(y - std::sin(x * .12f) * 2.5f) < 11;
        case 3:
            return oval(0, 0, 10, 10) || oval(-12, 5, 11, 10) || oval(10, 6, 11, 10) || oval(0, -12, 10, 11);
        case 4:
            return std::fabs(x) < 24 && std::fabs(y - (.022f * x * x - 6)) < 12;
    }
    return false;
}

bool LevelMap::IsStructure(int cell) const
{
    return cell >= 0 && cell < static_cast<int>(structures.size()) && structures[cell];
}

Point LevelMap::Workplace(int village, int service) const
{
    ModelKind kind = village == 0   ? ModelKind::VillageClinic
                     : village == 1 ? ModelKind::VillageCarpenter
                     : village == 2 ? ModelKind::VillageForge
                     : village == 3 ? ModelKind::VillageLeather
                                    : ModelKind::VillageGranary;
    ModelKind propKind = ModelKind::Count;
    if (village == 0 && (service == 0 || service == 5 || service == 7))
        kind = ModelKind::VillageDistribution;
    if (village == 0 && service == 8)
        kind = ModelKind::VillageKitchen;
    if (village == 0 && service == 3)
        kind = ModelKind::StoryTent;
    if (village == 1 && service == 1)
        propKind = ModelKind::VillageHerbBench;
    if (village == 1 && service == 2)
        propKind = ModelKind::VillageRuinDoor;
    if (village == 1 && service == 10)
        kind = ModelKind::VillageHomeA;
    if (village == 2 && service == 5)
        kind = ModelKind::VillageDepot;
    if (village == 2 && service == 2)
        propKind = ModelKind::VillageStallCorner;
    if (village == 3 && (service == 2 || service == 3))
        kind = ModelKind::VillageGuardPost;
    if (village == 3 && service == 8)
        kind = ModelKind::VillagePatchB;
    if (village == 3 && service == 5)
        kind = ModelKind::VillagePatchA;
    if (village == 4 && service == 8)
        propKind = ModelKind::VillageSluice;
    if (village == 4 && service == 4)
        kind = ModelKind::VillageStoneA;
    if (village == 4 && service == 7)
        kind = ModelKind::VillageStoneB;
    if (village == 4 && service == 3)
        propKind = ModelKind::VillageFieldEmpty;
    if (propKind != ModelKind::Count)
        for (const auto& prop : props)
            if (prop.kind == propKind && RegionAt(prop.position) == village)
            {
                Point point = {
                    prop.position.x, prop.position.y + (service == 3 && village == 4 ? 0.f : 1.4f)};
                if (CanOccupy(point))
                    return point;
            }
    for (const auto& building : buildings)
        if (building.village == village && building.kind == kind)
        {
            Point point = {building.position.x,
                building.position.y + (building.facing == 0 ? 1.f : -1.f) * (building.halfSize.y + 1.5f)};
            if (CanOccupy(point))
                return point;
        }
    return villages[village].center;
}

void LevelMap::BuildVillageLayouts()
{
    buildings.clear();
    props.clear();
    structures.assign(Count, false);
    for (size_t village = 0; village < villages.size(); ++village)
    {
        Point center = villages[village].center;
        int cell = Index(center), cx = cell % Width, cy = cell / Width;
        for (int y = cy - 32; y <= cy + 32; ++y)
            for (int x = cx - 32; x <= cx + 32; ++x)
                if (x > 0 && x < Width - 1 && y > 0 && y < Height - 1 &&
                    cells[y * Width + x] != Tile::Water &&
                    ContainsVillage(static_cast<int>(village), Center(y * Width + x)))
                    cells[y * Width + x] = Tile::Grass;
    }
    auto path = [&](int village, const std::vector<Point>& points, float width)
    {
        Point origin = villages[village].center;
        for (size_t i = 1; i < points.size(); ++i)
        {
            Point a = points[i - 1], b = points[i];
            int steps = std::max(1, static_cast<int>(std::hypot(b.x - a.x, b.y - a.y) * 2));
            for (int step = 0; step <= steps; ++step)
            {
                float t = static_cast<float>(step) / steps;
                int cell = Index({origin.x + a.x + (b.x - a.x) * t, origin.y + a.y + (b.y - a.y) * t});
                if (cell < 0)
                    continue;
                for (int y = cell / Width - 3; y <= cell / Width + 3; ++y)
                    for (int x = cell % Width - 3; x <= cell % Width + 3; ++x)
                    {
                        if (x <= 0 || x >= Width - 1 || y <= 0 || y >= Height - 1)
                            continue;
                        int index = y * Width + x;
                        float dx = static_cast<float>(x - cell % Width),
                              dy = static_cast<float>(y - cell / Width);
                        if (dx * dx + dy * dy <= width * width && cells[index] != Tile::Water)
                        {
                            cells[index] = Tile::Grass;
                            dirtSurface[index] = true;
                        }
                    }
            }
        }
    };
    // 각 마을의 고정된 생활 동선. 큰 사각형을 흙으로 채우지 않음.
    std::vector<Point> ring;
    for (int i = 0; i <= 24; ++i)
    {
        float angle = i * 6.2831853f / 24;
        ring.push_back({std::cos(angle) * 8, std::sin(angle) * 6});
    }
    path(0, ring, 1.5f);
    path(0, {{-19, -7}, {-10, -3}, {0, 0}, {11, 4}, {19, 10}}, 1.5f);
    path(0, {{0, -15}, {0, 0}, {0, 13}}, 1.5f);
    path(1, {{-22, -5}, {-13, -3}, {-4, 0}, {5, 3}, {13, 8}, {19, 12}}, 1.5f);
    path(1, {{-8, -14}, {-4, 0}, {-5, 11}}, 1.5f);
    std::vector<Point> marketRoad, valleyRoad;
    for (int x = -25; x <= 25; ++x)
        marketRoad.push_back({static_cast<float>(x), std::sin(x * .12f) * 2.5f});
    path(2, marketRoad, 2.3f);
    path(2, {{-10, -10}, {-7, 0}, {-7, 9}}, 1.5f);
    path(3, {{-21, 9}, {-11, 5}, {0, 0}, {12, 6}, {20, 12}}, 1.6f);
    path(3, {{0, 0}, {0, -9}, {-3, -20}}, 1.6f);
    for (int x = -22; x <= 22; ++x)
        valleyRoad.push_back({static_cast<float>(x), .022f * x * x - 6});
    path(4, valleyRoad, 1.6f);
    path(4, {{0, -6}, {-1, 1}, {2, 12}}, 1.5f);
    // 마을 밖에서는 다른 마을까지 잇지 않고 가까운 숲·들판까지만 진입로를 뻗음.
    path(0, {{-19, -7}, {-24, -9}, {-28, -13}}, 1.4f);
    path(0, {{19, 10}, {23, 14}, {26, 17}}, 1.3f);
    path(1, {{-22, -5}, {-27, -8}, {-30, -8}}, 1.4f);
    path(1, {{19, 12}, {23, 17}, {26, 18}}, 1.3f);
    path(2, {{-25, std::sin(-25.f * .12f) * 2.5f}, {-30, -3}, {-34, -5}}, 1.8f);
    path(2, {{25, std::sin(25.f * .12f) * 2.5f}, {30, 3}, {34, 6}}, 1.8f);
    path(3, {{-21, 9}, {-25, 11}, {-29, 15}}, 1.3f);
    path(3, {{20, 12}, {24, 15}, {27, 20}}, 1.3f);
    path(3, {{-3, -20}, {-6, -25}, {-9, -28}}, 1.3f);
    path(4, {{-22, .022f * 22 * 22 - 6}, {-27, 9}, {-30, 13}}, 1.3f);
    path(4, {{22, .022f * 22 * 22 - 6}, {26, 9}, {29, 14}}, 1.3f);
    auto mark = [&](Point center, Point half, bool openFront, int facing)
    {
        int cell = Index(center);
        int extent = static_cast<int>(std::ceil(std::max(half.x, half.y))) + 1;
        for (int y = cell / Width - extent; y <= cell / Width + extent; ++y)
            for (int x = cell % Width - extent; x <= cell % Width + extent; ++x)
            {
                if (x <= 0 || x >= Width - 1 || y <= 0 || y >= Height - 1)
                    continue;
                int index = y * Width + x;
                Point point = Center(index);
                float dx = std::fabs(point.x - center.x), dy = point.y - center.y;
                if (cells[index] == Tile::Water || dx > half.x + .15f || std::fabs(dy) > half.y + .15f)
                    continue;
                float depth = facing == 0 ? dy : -dy;
                bool solid =
                    !openFront || depth < -half.y + .55f || (dx > half.x - .35f && depth < half.y - .7f);
                if (solid)
                {
                    cells[index] = Tile::Rock;
                    structures[index] = true;
                }
                else if (!structures[index])
                    cells[index] = Tile::Grass;
                dirtSurface[index] = true;
            }
    };
    auto house = [&](int village,
                     ModelKind kind,
                     float x,
                     float y,
                     int facing = 0,
                     bool open = false,
                     float scale = .9f)
    {
        unsigned id = static_cast<unsigned>(kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
        Building b;
        b.position = {villages[village].center.x + x, villages[village].center.y + y};
        b.village = village;
        b.kind = kind;
        b.scale = scale;
        b.facing = facing;
        b.openFront = open;
        b.halfSize = {
            ResourceAnimation::VillageHalfX[id] * scale, ResourceAnimation::VillageHalfY[id] * scale};
        // 지붕 아래 자연물이 남지 않도록 건물 주위에 작은 여유를 둠.
        int cell = Index(b.position),
            extent = static_cast<int>(std::ceil(std::max(b.halfSize.x, b.halfSize.y))) + 1;
        for (int yy = cell / Width - extent; yy <= cell / Width + extent; ++yy)
            for (int xx = cell % Width - extent; xx <= cell % Width + extent; ++xx)
                if (xx > 0 && xx < Width - 1 && yy > 0 && yy < Height - 1 &&
                    cells[yy * Width + xx] != Tile::Water && !structures[yy * Width + xx])
                    cells[yy * Width + xx] = Tile::Grass;
        buildings.push_back(b);
        mark(b.position, b.halfSize, open, facing);
    };
    house(0, ModelKind::VillageClinic, -12, -6, 0, true);
    house(0, ModelKind::VillageDistribution, 10, -5, 0, true);
    house(0, ModelKind::VillageKitchen, 1, 11, 1, true);
    for (Point p : {Point{-13, 6}, Point{12, 7}, Point{-4, -12}, Point{8, -11}})
    {
        Building b;
        b.position = {villages[0].center.x + p.x, villages[0].center.y + p.y};
        b.village = 0;
        b.kind = ModelKind::StoryTent;
        b.scale = .85f;
        b.halfSize = {1.3f, 1.3f};
        b.openFront = true;
        buildings.push_back(b);
        mark(b.position, b.halfSize, true, 0);
    }
    house(1, ModelKind::VillageHomeA, -14, 7, 1);
    house(1, ModelKind::VillageHomeB, -5, 12, 1);
    house(1, ModelKind::VillageHomeB, 11, 3, 0);
    house(1, ModelKind::VillageHomeA, 11, -10, 0);
    house(1, ModelKind::VillageHomeA, -14, -10, 0);
    house(1, ModelKind::VillageCarpenter, -5, -8, 0, true);
    house(2, ModelKind::VillageForge, -8, -7, 0, true);
    house(2, ModelKind::VillageDepot, 19, 4, 1, true);
    house(2, ModelKind::VillageHomeB, -21, 5, 1);
    house(2, ModelKind::VillageHomeA, 10, -7, 0);
    house(3, ModelKind::VillagePatchA, -13, 7, 1);
    house(3, ModelKind::VillagePatchB, 11, 8, 1);
    house(3, ModelKind::VillagePatchB, 1, -14, 0);
    house(3, ModelKind::VillagePatchA, -17, -1, 0);
    house(3, ModelKind::VillageLeather, -6, -8, 0, true);
    house(3, ModelKind::VillageGuardPost, 11, -5, 0, true);
    house(4, ModelKind::VillageStoneA, -16, 3, 1);
    house(4, ModelKind::VillageStoneB, -7, -11, 0);
    house(4, ModelKind::VillageStoneA, 11, -8, 0);
    house(4, ModelKind::VillageStoneB, 18, 9, 1);
    house(4, ModelKind::VillageGranary, 3, 6, 1);
    auto prop = [&](int village,
                    ModelKind kind,
                    float x,
                    float y,
                    int facing = 0,
                    bool solid = false,
                    float scale = .9f)
    {
        Point point = {villages[village].center.x + x, villages[village].center.y + y};
        props.push_back({point, kind, scale, facing, solid});
        unsigned asset = static_cast<unsigned>(kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
        Point visual = {
            ResourceAnimation::VillageHalfX[asset] * scale, ResourceAnimation::VillageHalfY[asset] * scale};
        if (facing % 2)
            std::swap(visual.x, visual.y);
        int cell = Index(point), extent = static_cast<int>(std::ceil(std::max(visual.x, visual.y))) + 1;
        for (int yy = cell / Width - extent; yy <= cell / Width + extent; ++yy)
            for (int xx = cell % Width - extent; xx <= cell % Width + extent; ++xx)
            {
                if (xx <= 0 || xx >= Width - 1 || yy <= 0 || yy >= Height - 1)
                    continue;
                int index = yy * Width + xx;
                Point ground = Center(index);
                if (!structures[index] && cells[index] != Tile::Water &&
                    std::fabs(ground.x - point.x) < visual.x + .5f &&
                    std::fabs(ground.y - point.y) < visual.y + .5f)
                    cells[index] = Tile::Grass;
            }
        if (solid)
        {
            unsigned id = static_cast<unsigned>(kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
            Point half = {
                ResourceAnimation::VillageHalfX[id] * scale, ResourceAnimation::VillageHalfY[id] * scale};
            if (facing % 2)
                std::swap(half.x, half.y);
            mark(point, half, false, 0);
        }
    };
    prop(1, ModelKind::VillageRuinWall, 3, 10, 0, true);
    prop(1, ModelKind::VillageRuinDoor, 6, 12);
    prop(1, ModelKind::VillageRuinBase, -16, 0);
    prop(1, ModelKind::VillageWoodBench, -1, -7, 0, true);
    prop(1, ModelKind::VillageHerbBench, 7, 7, 0, true);
    for (Point p : {Point{-18, -5}, Point{-2, 7}, Point{5, -5}, Point{14, 9}})
        prop(2, p.x < 0 ? ModelKind::VillageStallWide : ModelKind::VillageStallSmall, p.x, p.y, 0, true);
    prop(2, ModelKind::VillageStallCorner, -17, 9, 0, true);
    prop(0, ModelKind::VillageHerbBench, -9, -4, 0, true);
    prop(0, ModelKind::VillageGrainBench, 13, -4, 0, true);
    prop(0, ModelKind::VillagePartition, -17, 1);
    prop(0, ModelKind::VillageLaundry, 15, 2);
    prop(0, ModelKind::VillageCanopy, 7, 10);
    prop(3, ModelKind::VillagePartition, -18, 5);
    prop(3, ModelKind::VillageFenceBroken, 15, -6, 0, true);
    prop(3, ModelKind::VillageGate, 2, -20);
    for (int i = 0; i < 4; ++i)
    {
        prop(3, ModelKind::VillageFence, -18 + i * 2.5f, 12, 0, true);
        prop(4, ModelKind::VillageStoneWall, -15 + i * 2.5f, 14, 0, true);
    }
    prop(3, ModelKind::VillageFenceShort, 15, 11);
    prop(3, ModelKind::VillageFenceCorner, -20, 10);
    for (int x = -16; x <= 10; x += 2)
        prop(4,
            x == -4 ? ModelKind::VillageChannelBranch : ModelKind::VillageChannel,
            static_cast<float>(x),
            -2,
            x == -4 ? 0 : 1);
    prop(4, ModelKind::VillageChannelCurve, 12, -2);
    for (int y = 0; y <= 6; y += 2)
        prop(4, ModelKind::VillageChannel, 12, static_cast<float>(y));
    prop(4, ModelKind::VillageSluice, 6, -2);
    prop(4, ModelKind::VillageFieldEmpty, -12, 10);
    prop(4, ModelKind::VillageFieldYoung, -8, 12);
    prop(4, ModelKind::VillageFieldMature, 6, 12);
    prop(4, ModelKind::VillageStoneCurve, -18, 11);
    prop(4, ModelKind::VillageStoneEnd, 16, 13);
    prop(4, ModelKind::VillageStoneGap, 19, 13);
    prop(4, ModelKind::VillageGrainBench, 1, 9, 0, true);
}

void LevelMap::ConnectVillagePaths()
{
    for (size_t village = 0; village < villages.size(); ++village)
    {
        int root = Index(villages[village].center);
        int cx = root % Width, cy = root / Width;
        // 탐색 범위를 마을 주변으로 한정해 다른 마을까지 도로가 이어지지 않게 함.
        int left = std::max(1, cx - 48), right = std::min(Width - 2, cx + 48);
        int top = std::max(1, cy - 48), bottom = std::min(Height - 2, cy + 48);
        int localWidth = right - left + 1, localHeight = bottom - top + 1;
        auto local = [&](int cell)
        {
            return (cell / Width - top) * localWidth + cell % Width - left;
        };
        auto world = [&](int cell)
        {
            return (top + cell / localWidth) * Width + left + cell % localWidth;
        };
        auto allowed = [&](int cell)
        {
            int x = cell % Width, y = cell / Width;
            return cell >= 0 && cell < Count && x >= left && x <= right && y >= top && y <= bottom &&
                   !structures[cell] && cells[cell] != Tile::Water;
        };
        std::vector<bool> connected(localWidth * localHeight, false);
        auto collect = [&]()
        {
            std::fill(connected.begin(), connected.end(), false);
            std::queue<int> pending;
            if (!allowed(root))
                return;
            dirtSurface[root] = true;
            pending.push(root);
            connected[local(root)] = true;
            while (!pending.empty())
            {
                int cell = pending.front();
                pending.pop();
                for (int next : {cell - 1, cell + 1, cell - Width, cell + Width})
                {
                    if (!allowed(next) ||
                        std::abs(next % Width - cell % Width) + std::abs(next / Width - cell / Width) != 1 ||
                        connected[local(next)] || !Open(next) || !dirtSurface[next])
                        continue;
                    connected[local(next)] = true;
                    pending.push(next);
                }
            }
        };
        auto connect = [&](int start)
        {
            if (!allowed(start) || connected[local(start)])
                return;
            int size = localWidth * localHeight;
            std::vector<int> cost(size, std::numeric_limits<int>::max()), parent(size, -1);
            using Entry = std::pair<int, int>;
            std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pending;
            int first = local(start), goal = -1;
            cost[first] = 0;
            parent[first] = first;
            pending.push({0, first});
            while (!pending.empty())
            {
                auto entry = pending.top();
                pending.pop();
                int cell = world(entry.second);
                if (entry.first != cost[entry.second])
                    continue;
                if (connected[entry.second])
                {
                    goal = entry.second;
                    break;
                }
                for (int next : {cell - 1, cell + 1, cell - Width, cell + Width})
                {
                    if (!allowed(next) ||
                        std::abs(next % Width - cell % Width) + std::abs(next / Width - cell / Width) != 1)
                        continue;
                    int index = local(next);
                    int price = dirtSurface[next]           ? 6
                                : cells[next] == Tile::Rock ? 35
                                : cells[next] == Tile::Tree ? 19
                                                            : 13;
                    if (entry.first + price >= cost[index])
                        continue;
                    cost[index] = entry.first + price;
                    parent[index] = entry.second;
                    pending.push({cost[index], index});
                }
            }
            if (goal < 0)
                return;
            for (int index = goal;; index = parent[index])
            {
                int cell = world(index);
                // 입구 연결길은 약 세 칸 폭으로 칠하되 구조물과 물은 건드리지 않음.
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        if (dx * dx + dy * dy > 1)
                            continue;
                        int next = cell + dy * Width + dx;
                        if (!allowed(next))
                            continue;
                        dirtSurface[next] = true;
                        cells[next] = Tile::Grass;
                    }
                if (index == first)
                    break;
            }
            collect();
        };
        collect();
        auto entrance = [&](Point position, float halfDepth, int facing)
        {
            float direction = facing == 0 ? 1.f : -1.f;
            int best = -1;
            float score = 1000000;
            Point threshold = {position.x, position.y + direction * (halfDepth + .65f)};
            // 입구에 가구 등이 있으면 건물 앞쪽에서 빈 접근 지점을 찾음.
            for (float outward : {0.f, .5f, 1.f})
                for (float sideways : {0.f, -.5f, .5f, -1.f, 1.f})
                {
                    int cell = Index({threshold.x + sideways, threshold.y + direction * outward});
                    if (cell < 0 || !allowed(cell))
                        continue;
                    Point point = Center(cell);
                    float distance = std::hypot(point.x - threshold.x, point.y - threshold.y);
                    if (distance < score)
                    {
                        best = cell;
                        score = distance;
                    }
                }
            if (best >= 0)
                connect(best);
        };
        for (const auto& building : buildings)
            if (building.village == static_cast<int>(village))
                entrance(building.position, building.halfSize.y, building.facing);
        // 가판대·작업대·밭도 연결하되 울타리와 물 지형은 통과하지 않음.
        for (const auto& prop : props)
        {
            if (RegionAt(prop.position) != static_cast<int>(village))
                continue;
            bool workplace =
                prop.kind == ModelKind::VillageStallSmall || prop.kind == ModelKind::VillageStallWide ||
                prop.kind == ModelKind::VillageStallCorner || prop.kind == ModelKind::VillageHerbBench ||
                prop.kind == ModelKind::VillageWoodBench || prop.kind == ModelKind::VillageGrainBench ||
                prop.kind == ModelKind::VillageFieldEmpty || prop.kind == ModelKind::VillageFieldYoung ||
                prop.kind == ModelKind::VillageFieldMature;
            if (!workplace)
                continue;
            unsigned index =
                static_cast<unsigned>(prop.kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
            float depth = ResourceAnimation::VillageHalfY[index] * prop.scale;
            entrance(prop.position, depth, 0);
        }
        // 건물 배치 때문에 끊어진 기존 내부 길과 외곽 진입로도 같은 마을 길망으로 합침.
        for (int y = top; y <= bottom; ++y)
            for (int x = left; x <= right; ++x)
            {
                int cell = y * Width + x;
                if (allowed(cell) && dirtSurface[cell] && !connected[local(cell)])
                    connect(cell);
            }
    }
}
