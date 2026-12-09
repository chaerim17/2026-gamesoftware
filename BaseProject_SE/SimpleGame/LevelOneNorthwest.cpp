#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    bool WithinPlot(Point point, Point center, Point half, float margin)
    {
        return std::fabs(point.x - center.x) <= half.x + margin &&
               std::fabs(point.y - center.y) <= half.y + margin;
    }
}

bool LevelOne::NorthwestReserved(Point point, float margin) const
{
    if (!northwestRegion.placed || !WithinPlot(point, northwestRegion.center, {45, 65}, margin + 4))
        return false;
    for (size_t i = 0; i < northwestRegion.sites.size(); ++i)
        if (WithinPlot(point, northwestRegion.sites[i], northwestRegion.halfSizes[i], margin + 4))
            return true;
    for (const auto& path : northwestRegion.paths)
        for (size_t i = 0; i < path.size(); i += 2)
            if (Distance(point, path[i]) < margin + 3)
                return true;
    return false;
}

void LevelOne::BeginNorthwestRegion()
{
    northwestRegion = NorthwestRegion{};
    // 0 초소, 1 야영지, 2 산성, 3 산성 안 대장 전투장. 건물·적은 후속 단계에서 연결함.
    const std::array<Point, 4> offsets = {Point{22, 46}, Point{-4, 20}, Point{0, -26}, Point{0, -31}};
    const std::array<Point, 4> halfSizes = {Point{6, 5}, Point{13, 11}, Point{26, 22}, Point{11, 10}};
    auto reachable = map.Distances(map.Index(map.Camp()));
    NorthwestRegion chosen;
    for (int cell : map.NearbyOpenCells({-245, -180}, 45.f))
    {
        Point center = map.Center(cell);
        bool free = true;
        for (size_t slot = 0; free && slot < offsets.size(); ++slot)
        {
            Point site = {center.x + offsets[slot].x, center.y + offsets[slot].y};
            Point half = halfSizes[slot];
            // 장식 정리 반경까지 보호함. 물·기존 길·구조물은 덮지 않음.
            for (float y = -half.y - 3; free && y <= half.y + 3; y += 1.f)
                for (float x = -half.x - 3; x <= half.x + 3; x += 1.f)
                {
                    Point sample = {site.x + x, site.y + y};
                    int index = map.Index(sample);
                    if (index < 0 || sample.x > -120 || sample.y > -65 || map.VillageAt(sample) >= 0 ||
                        map.IsStructure(index) || map.At(index) == LevelMap::Tile::Water ||
                        map.GroundAt(index) == LevelMap::Tile::Dirt ||
                        (!map.CanOccupy(sample) && map.At(index) != LevelMap::Tile::Rock))
                    {
                        free = false;
                        break;
                    }
                }
            if (!free)
                break;
            for (const auto& village : map.Villages())
                free =
                    free && Distance(site, village.center) > village.radius + std::max(half.x, half.y) + 25;
            for (Point story : storySites)
                free = free && !WithinPlot(story, site, half, 18);
            for (const auto& landmark : landmarks)
                free = free && (!landmark.placed || !WithinPlot(landmark.position, site, half, 20));
            for (const auto& npc : npcs)
            {
                free =
                    free && !WithinPlot(npc.home, site, half, 8) && !WithinPlot(npc.position, site, half, 8);
                if (npc.dailyReady)
                    for (Point stop : npc.dailySpots)
                        free = free && !WithinPlot(stop, site, half, 8);
            }
            auto away = [&](bool placed, Point position)
            {
                return !placed || !WithinPlot(position, site, half, 30);
            };
            free = free && away(checkpoint.placed, checkpoint.center) &&
                   away(communityScene.placed, communityScene.center) &&
                   away(lakeEncounter.placed, lakeEncounter.camp) &&
                   away(lakeEncounter.placed, lakeEncounter.survivor) &&
                   away(warriorCamp.placed, warriorCamp.site) &&
                   away(caravan.stage != CaravanStage::Absent, caravan.site);
            auto clear = [&](const auto& sites)
            {
                for (const auto& other : sites)
                    if (other.placed && WithinPlot(other.position, site, half, 15))
                        return false;
                return true;
            };
            for (const auto& sites : settlementSurvey.sites)
                free = free && clear(sites);
            free = free && clear(departurePreparation.sites) && clear(settlementCouncil.sites) &&
                   clear(convoyJourney.sites) && clear(settlementFinale.sites) && clear(settledLife.sites);
        }
        if (!free)
            continue;
        Point entrance = {center.x + offsets[0].x, center.y + offsets[0].y + halfSizes[0].y + 3};
        int entryCell = map.Index(entrance);
        if (entryCell < 0 || reachable[entryCell] < 0 || !map.CanOccupy(entrance))
            continue;
        chosen.center = center;
        chosen.entrance = entrance;
        chosen.halfSizes = halfSizes;
        for (size_t i = 0; i < offsets.size(); ++i)
            chosen.sites[i] = {center.x + offsets[i].x, center.y + offsets[i].y};
        chosen.placed = true;
        break;
    }
    if (!chosen.placed)
        return;

    std::vector<Point> clearing;
    // 전투장은 산성 안에 포함됨. 숲 전체 대신 세 건물 자리만 정리함.
    for (size_t slot = 0; slot < 3; ++slot)
        for (float y = -halfSizes[slot].y; y <= halfSizes[slot].y; y += 2.f)
            for (float x = -halfSizes[slot].x; x <= halfSizes[slot].x; x += 2.f)
                clearing.push_back({chosen.sites[slot].x + x, chosen.sites[slot].y + y});
    map.ClearTrailScenery(clearing);
    chosen.approach = map.FindPath(map.Camp(), chosen.entrance);
    if (chosen.approach.empty())
        return;
    Point previous = chosen.entrance;
    for (Point site : chosen.sites)
    {
        auto path = map.FindPath(previous, site);
        if (path.empty())
            return;
        chosen.paths.push_back(std::move(path));
        previous = site;
    }
    northwestRegion = std::move(chosen);
    // 향후 전투장을 기존 무작위 적의 생성 지점으로 쓰지 않음. 전용 적은 아직 추가하지 않음.
    for (auto& enemy : enemies)
        if (!enemy.dead && !enemy.caravanWolf && !enemy.lakeWolf && !enemy.settlementWolf &&
            enemy.villageThreat < 0 && enemy.towerGuard < 0 && NorthwestReserved(enemy.position, 2.f))
        {
            if (!RespawnEnemy(enemy))
                enemy.dead = true;
        }
}
