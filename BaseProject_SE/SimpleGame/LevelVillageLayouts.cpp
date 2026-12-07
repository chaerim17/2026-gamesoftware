#include "stdafx.h"
#include "LevelMap.h"
#include "../Resource/Baked/AnimationLayout.h"
#include "../Resource/Baked/VillageLifeLayout.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

bool LevelMap::ContainsVillage(int village, Point position) const
{
    float x = position.x - villages[village].center.x, y = position.y - villages[village].center.y;
    x /= SettlementScale[village];
    y /= SettlementScale[village];
    auto oval = [&](float cx, float cy, float rx, float ry)
    {
        float a = (x - cx) / rx, b = (y - cy) / ry;
        return a * a + b * b <= 1;
    };
    switch (village)
    {
        case 0:
            return oval(0, 0, 24, 20) || oval(-14, -4, 12, 13) || oval(13, 4, 12, 13);
        case 1:
            return oval(-3, 2, 25, 21) || oval(12, -8, 12, 13);
        case 2:
            return std::fabs(x) < 32 && std::fabs(y - std::sin(x * .12f) * 2.5f) < 16;
        case 3:
            return oval(0, 0, 10, 10) || oval(-14, 6, 14, 14) || oval(13, 7, 14, 14) || oval(0, -14, 14, 14);
        case 4:
            return std::fabs(x) < 29 && std::fabs(y - (.022f * x * x - 6)) < 17;
    }
    return false;
}

bool LevelMap::IsStructure(int cell) const
{
    return cell >= 0 && cell < static_cast<int>(structures.size()) && structures[cell];
}

Point LevelMap::Workplace(int village, int service) const
{
    for (const auto& spot : lifeSpots)
        if (service >= 0 && spot.village == village && spot.service == service &&
            std::string(spot.activity) == "work" && CanOccupy(spot.position))
            return spot.position;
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
    gates.clear();
    lifeSpots.clear();
    barrierCollisions.clear();
    barrierCells.assign(Count, std::vector<int>{});
    structures.assign(Count, false);
    for (size_t village = 0; village < villages.size(); ++village)
    {
        Point center = villages[village].center;
        int cell = Index(center), cx = cell % Width, cy = cell / Width;
        for (int y = cy - 55; y <= cy + 55; ++y)
            for (int x = cx - 55; x <= cx + 55; ++x)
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
            a.x *= SettlementScale[village];
            a.y *= SettlementScale[village];
            b.x *= SettlementScale[village];
            b.y *= SettlementScale[village];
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
    auto mark =
        [&](Point center, Point half, bool openFront, int facing, bool paved = true, float margin = .15f)
    {
        int cell = Index(center);
        int extent = static_cast<int>(std::ceil(std::max(half.x, half.y) + margin)) + 1;
        for (int y = cell / Width - extent; y <= cell / Width + extent; ++y)
            for (int x = cell % Width - extent; x <= cell % Width + extent; ++x)
            {
                if (x <= 0 || x >= Width - 1 || y <= 0 || y >= Height - 1)
                    continue;
                int index = y * Width + x;
                Point point = Center(index);
                float dx = std::fabs(point.x - center.x), dy = point.y - center.y;
                if (cells[index] == Tile::Water || dx > half.x + margin || std::fabs(dy) > half.y + margin)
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
                dirtSurface[index] = paved;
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
        b.position = {villages[village].center.x + x * SettlementScale[village],
            villages[village].center.y + y * SettlementScale[village]};
        b.village = village;
        b.kind = kind;
        b.scale = scale;
        b.facing = facing;
        b.openFront = open;
        b.halfSize = {
            ResourceAnimation::VillageHalfX[id] * scale, ResourceAnimation::VillageHalfY[id] * scale};
        if (kind >= ModelKind::VillageLifeHomeRepairHouseKitRuin &&
            kind <= ModelKind::VillageLifeHomeRepairHouseKitRepaired)
            for (ModelKind stage : {ModelKind::VillageLifeHomeRepairHouseKitRuin,
                     ModelKind::VillageLifeHomeRepairHouseKitBraced,
                     ModelKind::VillageLifeHomeRepairHouseKitRepaired})
            {
                unsigned asset =
                    static_cast<unsigned>(stage) - static_cast<unsigned>(ModelKind::VillageHomeA);
                b.halfSize.x = std::max(b.halfSize.x, ResourceAnimation::VillageHalfX[asset] * scale);
                b.halfSize.y = std::max(b.halfSize.y, ResourceAnimation::VillageHalfY[asset] * scale);
            }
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
        b.position = {
            villages[0].center.x + p.x * SettlementScale[0], villages[0].center.y + p.y * SettlementScale[0]};
        b.village = 0;
        b.kind = ModelKind::StoryTent;
        b.scale = .85f;
        b.halfSize = {1.3f, 1.3f};
        b.openFront = true;
        buildings.push_back(b);
        mark(b.position, b.halfSize, true, 0);
    }
    house(1, ModelKind::VillageLifeHomeRepairHouseKitRuin, -14, 7, 1);
    house(1, ModelKind::VillageLifeHomeRepairHouseKitBraced, -5, 12, 1);
    house(1, ModelKind::VillageLifeHomeRepairHouseKitRepaired, 11, 3, 0);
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
        Point point = {villages[village].center.x + x * SettlementScale[village],
            villages[village].center.y + y * SettlementScale[village]};
        props.push_back({point, kind, scale, facing, solid});
        bool barrier = (kind >= ModelKind::VillagePalisade && kind <= ModelKind::VillagePalisadeBroken) ||
                       kind == ModelKind::VillageStoneWall || kind == ModelKind::VillageStoneCurve ||
                       kind == ModelKind::VillageStoneEnd || kind == ModelKind::VillageStoneGap ||
                       kind == ModelKind::VillageFence || kind == ModelKind::VillageFenceShort ||
                       kind == ModelKind::VillageFenceBroken || kind == ModelKind::VillageFenceCorner ||
                       kind == ModelKind::VillagePenFence || kind == ModelKind::VillagePenShort;
        unsigned asset = static_cast<unsigned>(kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
        float angle = facing * 1.5707963f;
        if (kind == ModelKind::VillagePalisade)
            angle = facing * .78539816f;
        // 모듈 원점이 끝점인 목책도 실제 회전한 외곽으로 충돌을 잡음.
        float x0 = ResourceAnimation::VillageMinX[asset], x1 = ResourceAnimation::VillageMaxX[asset];
        float y0 = ResourceAnimation::VillageMinY[asset], y1 = ResourceAnimation::VillageMaxY[asset];
        Point offset = {(x0 + x1) * .5f * scale, (y0 + y1) * .5f * scale};
        Point half = {(x1 - x0) * .5f * scale, (y1 - y0) * .5f * scale};
        Point center = {point.x + std::cos(angle) * offset.x + std::sin(angle) * offset.y,
            point.y - std::sin(angle) * offset.x + std::cos(angle) * offset.y};
        Point visual = {std::fabs(std::cos(angle)) * half.x + std::fabs(std::sin(angle)) * half.y,
            std::fabs(std::sin(angle)) * half.x + std::fabs(std::cos(angle)) * half.y};
        int cell = Index(center), extent = static_cast<int>(std::ceil(std::max(visual.x, visual.y))) + 1;
        for (int yy = cell / Width - extent; yy <= cell / Width + extent; ++yy)
            for (int xx = cell % Width - extent; xx <= cell % Width + extent; ++xx)
            {
                if (xx <= 0 || xx >= Width - 1 || yy <= 0 || yy >= Height - 1)
                    continue;
                int index = yy * Width + xx;
                Point ground = Center(index);
                if (!structures[index] && cells[index] != Tile::Water &&
                    std::fabs(ground.x - center.x) < visual.x + .5f &&
                    std::fabs(ground.y - center.y) < visual.y + .5f)
                {
                    cells[index] = Tile::Grass;
                    if (barrier)
                        dirtSurface[index] = false;
                }
            }
        if (solid && barrier)
            AddBarrierCollision(center, half, angle);
        if (solid)
            // 타일 중심만 막으면 얇은 방벽에 몸이 걸침. 타일 반폭과 몸체 여유까지 포함함.
            mark(center,
                {std::max(.35f, visual.x), std::max(.35f, visual.y)},
                false,
                0,
                !barrier,
                barrier ? .65f : .15f);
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
        prop(3, ModelKind::VillageFence, -18 + i * 1.45f / SettlementScale[3], 12, 0, true);
        prop(4, ModelKind::VillageStoneWall, -15 + i * 1.45f / SettlementScale[4], 14, 0, true);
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

    // 새 구역은 기존 집을 확대하지 않고 생활 공간과 주택을 바깥에 보탬.
    house(0, ModelKind::VillageFamilyTent, -20, 3, 0, true);
    house(0, ModelKind::VillageFamilyTent, -11, 15, 1, true);
    house(0, ModelKind::VillageFamilyTent, 18, 10, 1, true);
    house(0, ModelKind::VillageSleepingAwning, 5, -17, 0, true);
    house(0, ModelKind::VillageStorage, 20, -4, 0, true);
    house(1, ModelKind::VillageHouseFrame, -22, 3, 0, true);
    house(1, ModelKind::VillageScaffolding, -19, -13, 0, true);
    house(1, ModelKind::VillageHomeB, 1, 19, 1);
    house(1, ModelKind::VillageHomeA, 20, -7);
    house(1, ModelKind::VillageStorage, 18, 5, 0, true);
    house(2, ModelKind::VillageInn, 22, -9);
    house(2, ModelKind::VillageStorage, -26, -8, 0, true);
    house(2, ModelKind::VillageHomeB, -14, 13, 1);
    house(2, ModelKind::VillageHomeA, 8, 13, 1);
    house(2, ModelKind::VillageHomeB, 28, 10, 1);
    house(3, ModelKind::VillageBarn, -22, 10, 1, true);
    house(3, ModelKind::VillagePatchA, -9, 18, 1);
    house(3, ModelKind::VillagePatchB, 20, 15, 1);
    house(3, ModelKind::VillageStorage, 7, -22, 0, true);
    house(4, ModelKind::VillageHall, 0, -16);
    house(4, ModelKind::VillageStoneA, -24, 14, 1);
    house(4, ModelKind::VillageStoneB, 24, 17, 1);
    house(4, ModelKind::VillageStorage, 19, -2, 0, true);
    prop(2, ModelKind::VillageScaleCounter, -1, 8, 0, true);
    prop(3, ModelKind::VillageWell, -10, 0, 0, true);
    prop(4, ModelKind::VillageDryingRack, -10, 17, 0, true);
    prop(4, ModelKind::VillageDryingRack, -4, 19, 0, true);
    for (int village = 0; village < 5; ++village)
    {
        prop(village,
            ModelKind::VillageDining,
            village == 2 ? 17.f : 5.f,
            village == 2 ? 12.f : 18.f,
            0,
            true);
        prop(village, ModelKind::VillageJarStand, -5, 4, 0, true);
        prop(village, ModelKind::VillageBasket, -3, 5);
        prop(village, ModelKind::VillageWoodpile, -17, -16, 0, true);
        prop(village, ModelKind::VillageCartWheel, 15, -13);
        prop(village, ModelKind::VillageLaundryRack, -18, 14, 0, true);
    }
    // 헛간 옆 우리. 문은 열어 두고 동물 리소스는 아직 배치하지 않음.
    prop(3, ModelKind::VillagePenGate, -22, 16);
    prop(3, ModelKind::VillageFeedingTrough, -24, 20, 0, true);
    prop(3, ModelKind::VillageWaterTrough, -20, 20, 0, true);
    for (int i = 0; i < 3; ++i)
    {
        prop(3, ModelKind::VillagePenFence, -25 + i * 2.2f, 23, 0, true);
        prop(3, ModelKind::VillagePenShort, -27, 17 + i * 2, 1, true);
    }
    auto gate = [&](int village, float x, float y, int facing)
    {
        prop(village, ModelKind::VillageEntryGate, x, y, facing);
        Point point = props.back().position;
        gates.push_back({point, village, facing});
        // 문짝이 열린 통로는 비우고 두 기둥만 충돌 처리함.
        float angle = facing * 1.5707963f;
        for (float side : {-1.7f, 1.7f})
        {
            Point post = {point.x + std::cos(angle) * side, point.y - std::sin(angle) * side};
            mark(post, {.35f, .35f}, false, 0, false);
            AddBarrierCollision(post, {.35f, .35f}, angle);
        }
        house(village,
            ModelKind::VillageGuardShelter,
            x + (facing % 2 ? (x < 0 ? 4.f : -4.f) : 4.f),
            y + (facing % 2 ? 4.f : (y < 0 ? 4.f : -4.f)),
            0,
            true);
    };
    gate(0, -29, -9, 1);
    gate(0, 29, 14, 1);
    gate(1, -31, -8, 1);
    gate(1, 30, 17, 1);
    gate(2, -36, -3, 1);
    gate(2, 36, 3, 1);
    gate(3, -34, 11, 1);
    gate(3, 34, 15, 1);
    gate(3, -6, -29, 0);
    gate(4, -34, 9, 1);
    gate(4, 34, 9, 1);
    // 건물과 생활 구역 전체를 둘러쌈. 각 변은 렌더링 방향과 같은 가로·세로·45도로 둠.
    const std::array<std::vector<Point>, 5> perimeters = {
        std::vector<Point>{
            {-29, -14}, {-18, -25}, {14, -25}, {29, -10}, {29, 17}, {16, 30}, {-16, 30}, {-29, 17}},
        std::vector<Point>{
            {-31, -16}, {-19, -28}, {16, -28}, {30, -14}, {30, 20}, {17, 33}, {-17, 33}, {-31, 19}},
        std::vector<Point>{
            {-36, -10}, {-25, -21}, {26, -21}, {36, -11}, {36, 14}, {25, 25}, {-25, 25}, {-36, 14}},
        std::vector<Point>{
            {-34, -8}, {-13, -29}, {10, -29}, {34, -5}, {34, 22}, {23, 33}, {-23, 33}, {-34, 22}},
        std::vector<Point>{
            {-34, -8}, {-18, -24}, {17, -24}, {34, -7}, {34, 23}, {23, 34}, {-23, 34}, {-34, 23}}};
    unsigned wall =
        static_cast<unsigned>(ModelKind::VillagePalisade) - static_cast<unsigned>(ModelKind::VillageHomeA);
    float moduleLength = ResourceAnimation::VillageMaxX[wall] - ResourceAnimation::VillageMinX[wall];
    for (int village = 0; village < 5; ++village)
    {
        const auto& perimeter = perimeters[village];
        Point origin = villages[village].center;
        float layoutScale = SettlementScale[village];
        for (size_t edge = 0; edge < perimeter.size(); ++edge)
        {
            Point a = perimeter[edge], b = perimeter[(edge + 1) % perimeter.size()];
            float dx = b.x - a.x, dy = b.y - a.y;
            float length = std::hypot(dx, dy);
            Point direction = {dx / length, dy / length};
            int facing = (static_cast<int>(std::round(std::atan2(-dy, dx) / .78539816f)) + 8) % 8;
            std::vector<std::pair<float, float>> openings;
            for (const auto& entrance : gates)
            {
                if (entrance.village != village)
                    continue;
                Point localGate = {(entrance.position.x - origin.x) / layoutScale,
                    (entrance.position.y - origin.y) / layoutScale};
                float along = (localGate.x - a.x) * direction.x + (localGate.y - a.y) * direction.y;
                float across =
                    std::fabs((localGate.x - a.x) * direction.y - (localGate.y - a.y) * direction.x);
                if (across < .01f && along > 0 && along < length)
                    openings.push_back({along - 1.55f / layoutScale, along + 1.55f / layoutScale});
            }
            std::sort(openings.begin(), openings.end());
            auto wallRun = [&](float begin, float end)
            {
                float meters = (end - begin) * layoutScale;
                if (meters <= .01f)
                    return;
                float scale = .9f;
                float span = moduleLength * scale;
                int count = std::max(1, static_cast<int>(std::ceil((meters - span) / (span - .18f))) + 1);
                if (count == 1)
                    scale = meters / moduleLength;
                float step = count > 1 ? (meters - span) / (count - 1) : 0.f;
                // 높이는 유지하고 간격을 줄여 겹침. 마지막 모듈 끝은 출입구 기둥에 맞춤.
                for (int i = 0; i < count; ++i)
                {
                    float at =
                        begin + (i * step - ResourceAnimation::VillageMinX[wall] * scale) / layoutScale;
                    prop(village,
                        ModelKind::VillagePalisade,
                        a.x + direction.x * at,
                        a.y + direction.y * at,
                        facing,
                        true,
                        scale);
                }
            };
            float begin = 0;
            for (const auto& opening : openings)
            {
                wallRun(begin, opening.first);
                begin = opening.second;
            }
            wallRun(begin, length);
        }
    }

    struct LifePlacement
    {
        ModelKind kind;
        int village;
        float x, y;
        int service;
    };

    const LifePlacement livingAreas[] = {{ModelKind::VillageLifeHomeRebuildYard, 1, -4.f, -17.f, 8},
        {ModelKind::VillageLifeHomeHuntersYard, 1, 20.f, -16.f, 3},
        {ModelKind::VillageLifeHomeDomesticCourtyard, 1, -10.f, 17.f, 5},
        {ModelKind::VillageLifeHomeMemorySquare, 1, 0.f, 0.f, 6},
        {ModelKind::VillageLifeHomePlotBoundaryKit, 1, 14.f, 14.f, 7},
        {ModelKind::VillageLifeCampTriageStation, 0, -20.f, -10.f, 1},
        {ModelKind::VillageLifeCampRationQueueKit, 0, -1.f, -7.f, 0},
        {ModelKind::VillageLifeCampCommunalHearth, 0, 9.f, 16.f, 8},
        {ModelKind::VillageLifeCampMissingPersonsBoard, 0, 2.f, 7.f, 6},
        {ModelKind::VillageLifeCampRefugeeBelongings, 0, -10.f, 13.f, 5},
        {ModelKind::VillageLifeCampTentPartitionKit, 0, 15.f, 4.f, 7},
        {ModelKind::VillageLifeMarketArcadeKit, 2, -3.f, 0.f, 0},
        {ModelKind::VillageLifeMarketGoodsDisplay, 2, 2.f, 8.f, 0},
        {ModelKind::VillageLifeMarketSmithCourtyard, 2, -13.f, -13.f, 8},
        {ModelKind::VillageLifeMarketCaravanLoading, 2, -25.f, 12.f, 5},
        {ModelKind::VillageLifeMarketInnCourtyard, 2, 24.f, -2.f, 6},
        {ModelKind::VillageLifeMarketShopfrontKit, 2, 13.f, 7.f, 7},
        {ModelKind::VillageLifeSettlementAllotmentKit, 3, 14.f, 20.f, 8},
        {ModelKind::VillageLifeSettlementWaterWorkyard, 3, -8.f, 2.f, 8},
        {ModelKind::VillageLifeSettlementLeatherYard, 3, -7.f, -16.f, 4},
        {ModelKind::VillageLifeSettlementFamilyPlots, 3, -17.f, 17.f, 5},
        {ModelKind::VillageLifeSettlementWatchYard, 3, 22.f, -8.f, 2},
        {ModelKind::VillageLifeSettlementHouseExtensions, 3, 10.f, 13.f, 7},
        {ModelKind::VillageLifeValleyThreshingYard, 4, -10.f, 17.f, 8},
        {ModelKind::VillageLifeValleyGrainMill, 4, 7.f, 17.f, 5},
        {ModelKind::VillageLifeValleyTerraceEdges, 4, -15.f, -4.f, 8},
        {ModelKind::VillageLifeValleyFirstFireShrine, 4, 5.f, -9.f, 4},
        {ModelKind::VillageLifeValleyStoneCourtyard, 4, -3.f, 3.f, 7},
        {ModelKind::VillageLifeValleyHouseExtensions, 4, 19.f, 2.f, 6}};
    for (const auto& placement : livingAreas)
    {
        unsigned asset =
            static_cast<unsigned>(placement.kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
        const auto* geometry = &VillageLifeLayout::Sets[0];
        for (const auto& set : VillageLifeLayout::Sets)
            if (set.asset == asset)
            {
                geometry = &set;
                break;
            }
        int village = placement.village;
        Point desired = {villages[village].center.x + placement.x * SettlementScale[village],
            villages[village].center.y + placement.y * SettlementScale[village]};
        constexpr float scale = .9f;
        Point half = {
            ResourceAnimation::VillageHalfX[asset] * scale, ResourceAnimation::VillageHalfY[asset] * scale};
        Point chosen = desired;
        float best = std::numeric_limits<float>::max();
        // 기존 집과 생활 구역을 피해서 방벽 안쪽의 가까운 빈 공간에 배치함.
        for (int y = -32; y <= 32; y += 2)
            for (int x = -34; x <= 34; x += 2)
            {
                Point candidate = {villages[village].center.x + x * SettlementScale[village],
                    villages[village].center.y + y * SettlementScale[village]};
                bool free = true;
                for (float sx : {-1.f, 1.f})
                    for (float sy : {-1.f, 1.f})
                        free =
                            free && ContainsVillage(village,
                                        {candidate.x + sx * (half.x + 1), candidate.y + sy * (half.y + 1)});
                if (!free)
                    continue;
                for (const auto& building : buildings)
                    if (building.village == village &&
                        std::fabs(candidate.x - building.position.x) < half.x + building.halfSize.x + 1 &&
                        std::fabs(candidate.y - building.position.y) < half.y + building.halfSize.y + 1)
                        free = false;
                for (const auto& existing : props)
                {
                    if (existing.kind >= ModelKind::VillagePartHomeRebuildYardSawTrestle)
                        continue;
                    unsigned id =
                        static_cast<unsigned>(existing.kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
                    float hx = ResourceAnimation::VillageHalfX[id] * existing.scale;
                    float hy = ResourceAnimation::VillageHalfY[id] * existing.scale;
                    if (existing.facing % 2)
                        std::swap(hx, hy);
                    if (std::fabs(candidate.x - existing.position.x) < half.x + hx + .75f &&
                        std::fabs(candidate.y - existing.position.y) < half.y + hy + .75f)
                        free = false;
                }
                if (!free)
                    continue;
                float score = std::hypot(candidate.x - desired.x, candidate.y - desired.y);
                if (score < best)
                {
                    chosen = candidate;
                    best = score;
                }
            }
        // 빈 곳이 없으면 기존 집 위에 억지로 겹쳐 놓지 않음.
        if (best == std::numeric_limits<float>::max())
            continue;
        Point center = villages[village].center;
        prop(village,
            placement.kind,
            (chosen.x - center.x) / SettlementScale[village],
            (chosen.y - center.y) / SettlementScale[village],
            0,
            false,
            scale);
        props.back().layoutOnly = true;
        for (unsigned i = 0; i < geometry->drawingCount; ++i)
        {
            const auto& drawing = VillageLifeLayout::Drawings[geometry->firstDrawing + i];
            ModelKind kind =
                static_cast<ModelKind>(static_cast<unsigned>(ModelKind::VillageHomeA) + drawing.asset);
            prop(village,
                kind,
                (chosen.x + drawing.x * scale - center.x) / SettlementScale[village],
                (chosen.y + drawing.y * scale - center.y) / SettlementScale[village],
                0,
                false,
                scale);
            props.back().elevation = drawing.height * scale;
        }
        for (unsigned i = 0; i < geometry->collisionCount; ++i)
        {
            const auto& part = VillageLifeLayout::Collisions[geometry->firstCollision + i];
            mark({chosen.x + part.x * scale, chosen.y + part.y * scale},
                {part.halfX * scale, part.halfY * scale},
                false,
                0,
                false,
                .1f);
        }
        for (unsigned i = 0; i < geometry->anchorCount; ++i)
        {
            const auto& anchor = VillageLifeLayout::Anchors[geometry->firstAnchor + i];
            lifeSpots.push_back({{chosen.x + anchor.x * scale, chosen.y + anchor.y * scale},
                village,
                placement.service,
                anchor.activity});
        }
    }
}

void LevelMap::ConnectVillagePaths()
{
    for (size_t village = 0; village < villages.size(); ++village)
    {
        int root = Index(villages[village].center);
        int cx = root % Width, cy = root / Width;
        // 탐색 범위를 마을 주변으로 한정해 다른 마을까지 도로가 이어지지 않게 함.
        int left = std::max(1, cx - 60), right = std::min(Width - 2, cx + 60);
        int top = std::max(1, cy - 60), bottom = std::min(Height - 2, cy + 60);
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
                   !structures[cell] && cells[cell] != Tile::Water &&
                   RegionAt(Center(cell)) == static_cast<int>(village);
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
        for (const auto& gate : gates)
            if (gate.village == static_cast<int>(village))
            {
                connect(Index(gate.position));
                float angle = gate.facing * 1.5707963f;
                for (float side : {-8.f, 8.f})
                    connect(Index({gate.position.x + std::sin(angle) * side,
                        gate.position.y + std::cos(angle) * side}));
            }
        for (const auto& spot : lifeSpots)
            if (spot.village == static_cast<int>(village))
                connect(Index(spot.position));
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
                prop.kind == ModelKind::VillageFieldMature || prop.kind == ModelKind::VillageDining ||
                prop.kind == ModelKind::VillageScaleCounter || prop.kind == ModelKind::VillageWell ||
                prop.kind == ModelKind::VillageDryingRack;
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

int LevelMap::HometownRepairSteps() const
{
    int count = 0;
    for (const auto& building : buildings)
        if (building.village == 1)
            count += building.kind == ModelKind::VillageLifeHomeRepairHouseKitRuin     ? 2
                     : building.kind == ModelKind::VillageLifeHomeRepairHouseKitBraced ? 1
                                                                                       : 0;
    return count;
}

Point LevelMap::HometownRepairSite() const
{
    for (const auto& building : buildings)
        if (building.village == 1 && (building.kind == ModelKind::VillageLifeHomeRepairHouseKitRuin ||
                                         building.kind == ModelKind::VillageLifeHomeRepairHouseKitBraced))
            return {building.position.x,
                building.position.y + (building.facing == 0 ? 1.f : -1.f) * (building.halfSize.y + 1.5f)};
    return villages[1].center;
}

bool LevelMap::RepairHometownHouse()
{
    for (auto& building : buildings)
    {
        if (building.village != 1)
            continue;
        if (building.kind == ModelKind::VillageLifeHomeRepairHouseKitRuin)
        {
            building.kind = ModelKind::VillageLifeHomeRepairHouseKitBraced;
            return true;
        }
        if (building.kind == ModelKind::VillageLifeHomeRepairHouseKitBraced)
        {
            building.kind = ModelKind::VillageLifeHomeRepairHouseKitRepaired;
            return true;
        }
    }
    return false;
}
