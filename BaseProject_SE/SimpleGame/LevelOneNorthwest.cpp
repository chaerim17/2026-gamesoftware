#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/BorderPostLayout.h"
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

void LevelOne::BeginNorthwestOutpost()
{
    auto& region = northwestRegion;
    if (!region.placed)
        return;
    Point origin = region.sites[0];
    for (int asset = 0; asset < 5; ++asset)
    {
        auto offset = BorderPostResources::Offsets[asset];
        Point point = {origin.x + offset.x, origin.y + offset.y};
        region.props.push_back({point, asset, 0});
        auto span = BorderPostResources::Spans[asset];
        for (unsigned i = 0; i < span.count; ++i)
        {
            const auto& box = BorderPostResources::Collisions[span.first + i];
            map.PlaceStaticObstacle({point.x + box.x, point.y + box.y}, {box.hx, box.hy}, box.angle);
        }
    }
    // 조사 마커의 제작 여유가 게임의 몸체 반경보다 작을 때만 가까운 빈 위치로 옮김.
    for (int asset = 0; asset < 5; ++asset)
    {
        auto offset = BorderPostResources::Offsets[asset], marker = BorderPostResources::Inspect[asset];
        Point desired = {origin.x + offset.x + marker.x, origin.y + offset.y + marker.y};
        region.inspections[asset] = desired;
        region.inspectionAvailable[asset] = map.CanOccupy(desired);
        if (!region.inspectionAvailable[asset])
            for (int cell : map.NearbyOpenCells(desired, 2.5f))
            {
                Point point = map.Center(cell);
                if (map.CanOccupy(point) && WithinPlot(point, origin, region.halfSizes[0], 2))
                {
                    region.inspections[asset] = point;
                    region.inspectionAvailable[asset] = true;
                    break;
                }
            }
    }
    auto entry = BorderPostResources::Entrance_South, exit = BorderPostResources::Exit_Inside;
    Point entrance = {origin.x + entry.x, origin.y + entry.y};
    Point inside = {origin.x + exit.x, origin.y + exit.y};
    if (!map.CanOccupy(entrance) || !map.CanOccupy(inside))
        return;
    auto approach = map.FindPath(map.Camp(), entrance);
    auto passage = map.FindPath(entrance, inside);
    if (approach.empty() || passage.empty())
        return;
    std::vector<std::vector<Point>> paths;
    paths.push_back(std::move(passage));
    Point previous = inside;
    for (size_t i = 1; i < region.sites.size(); ++i)
    {
        auto path = map.FindPath(previous, region.sites[i]);
        if (path.empty())
            return;
        paths.push_back(std::move(path));
        previous = region.sites[i];
    }
    region.entrance = entrance;
    region.approach = std::move(approach);
    region.paths = std::move(paths);
    region.outpostReady = true;
}

void LevelOne::UpdateNorthwestOutpost()
{
    auto& region = northwestRegion;
    if (!region.outpostReady || region.discovered || bearCave.inside || health <= 0)
        return;
    if (Distance(player, region.entrance) < 14 && map.ClearLine(player, region.entrance))
    {
        region.discovered = true;
        journal.push_back(
            "북서쪽 버려진 초소: 무너진 벽과 파손된 수레를 발견했다. 짐과 이동 흔적은 숲 안쪽으로 이어진다.");
        Notice("버려진 경계초소 발견 · 가까운 짐과 흔적에서 E로 살펴보기");
    }
}

int LevelOne::NearbyNorthwestInspect() const
{
    if (!northwestRegion.outpostReady || bearCave.inside)
        return -1;
    int nearest = -1;
    float best = 2.2f;
    for (int i = 0; i < 5; ++i)
    {
        Point point = northwestRegion.inspections[i];
        float distance = Distance(player, point);
        if (northwestRegion.inspectionAvailable[i] && distance < best && map.ClearLine(player, point))
        {
            nearest = i;
            best = distance;
        }
    }
    return nearest;
}

bool LevelOne::InteractNorthwestOutpost()
{
    int asset = NearbyNorthwestInspect();
    if (asset < 0 || health <= 0)
        return false;
    UpdateNorthwestOutpost();
    const char* descriptions[] = {
        "북서 초소: 무너진 벽과 지붕 잔해가 남아 있다. 중앙 통로를 지나 숲 안쪽으로 갈 수 있다.",
        "북서 초소의 수레: 차축과 바퀴가 망가져 멈춰 있다. 끌고 간 자국이 숲길에 남아 있다.",
        "북서 초소의 짐: 찢어진 자루와 풀린 밧줄이 흩어져 있다. 주인은 보이지 않는다.",
        "북서 초소의 경고: 부러진 표지판과 나무의 칼자국, 걸린 천이 남아 있다. 안쪽으로 갈수록 주의가 필요하다.",
        "북서 초소의 흔적: 사람 발자국과 바퀴 자국, 꺾인 가지가 숲 안쪽으로 이어진다. 누구의 흔적인지는 아직 알 수 없다."};
    unsigned bit = 1u << asset;
    if ((northwestRegion.inspected & bit) == 0)
    {
        northwestRegion.inspected |= bit;
        journal.push_back(descriptions[asset]);
    }
    Notice(descriptions[asset]);
    return true;
}

void LevelOne::DrawNorthwestOutpost(Renderer& r, int index)
{
    if (index < 0 || index >= static_cast<int>(northwestRegion.props.size()))
        return;
    const auto& prop = northwestRegion.props[index];
    r.BorderPostProp(Project(prop.position), prop.asset);
    if (NearbyNorthwestInspect() == prop.asset && health > 0)
    {
        Point p = Project(northwestRegion.inspections[prop.asset]);
        r.Text(p.x - 48, p.y - 35, "[E] 살펴보기", {.94f, .79f, .52f}, 1.f);
    }
}

bool LevelOne::NorthwestReserved(Point point, float margin) const
{
    if (!northwestRegion.placed || !WithinPlot(point, northwestRegion.center, {60, 80}, margin + 4))
        return false;
    for (size_t i = 0; i < northwestRegion.sites.size(); ++i)
        if (WithinPlot(point, northwestRegion.sites[i], northwestRegion.halfSizes[i], margin + 4))
            return true;
    for (const auto& path : northwestRegion.paths)
        for (size_t i = 0; i < path.size(); i += 2)
            if (Distance(point, path[i]) < margin + 3)
                return true;
    for (size_t i=0;i<banditCamp.patrolPath.size();i+=2)
        if (Distance(point,banditCamp.patrolPath[i])<margin+3) return true;
    for (size_t i=0;i<banditCamp.bypass.size();i+=2)
        if (Distance(point,banditCamp.bypass[i])<margin+3) return true;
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
