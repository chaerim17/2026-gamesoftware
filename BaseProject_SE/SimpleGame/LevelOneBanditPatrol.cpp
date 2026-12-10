#include "stdafx.h"
#include "LevelOne.h"
#include "BanditSettings.h"
#include "../Resource/Baked/PatrolRouteLayout.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace
{
    bool Inside(Point p, Point center, Point half, float margin)
    {
        return std::fabs(p.x - center.x) <= half.x + margin && std::fabs(p.y - center.y) <= half.y + margin;
    }

    Point QuarterTurn(Point p, int direction)
    {
        return direction == 0 ? p : Point{p.y, -p.x};
    }
}

void LevelOne::BeginBanditRoutes()
{
    auto& camp = banditCamp;
    if (!camp.placed || !northwestRegion.outpostReady || northwestRegion.paths.empty() ||
        northwestRegion.paths[0].empty())
        return;
    camp.patrolPath = map.FindPath(northwestRegion.paths[0].back(), camp.entrance);
    if (camp.patrolPath.size() < 7)
    {
        camp.patrolPath.clear();
        return;
    }
    for (int i = 0; i < 4; ++i)
        camp.patrolStops.push_back(camp.patrolPath[(camp.patrolPath.size() - 1) * i / 3]);

    // 숲 서쪽 가장자리를 돌아 산성 앞에 합류함. 길을 새로 깎지 않고 기존 보행 셀만 사용함.
    Point outpost = northwestRegion.sites[0], fort = northwestRegion.sites[2];
    Point start = {
        outpost.x - northwestRegion.halfSizes[0].x - 8, outpost.y + northwestRegion.halfSizes[0].y + 7};
    Point finish = {fort.x, fort.y + northwestRegion.halfSizes[2].y + 3};
    if (fortress.placed) finish.x=fortress.forest.x;
    float flank = std::min(
        camp.origin.x - northwestRegion.halfSizes[1].x - 14, fort.x - northwestRegion.halfSizes[2].x - 8);
    const std::array<Point, 4> wanted = {
        start, Point{flank, start.y - 4}, Point{flank, finish.y + 3}, finish};
    int left = std::max(1, static_cast<int>(std::floor(flank - 18 + LevelMap::Width * .5f)));
    int right = std::min(LevelMap::Width - 2,
        static_cast<int>(std::ceil(std::max(start.x, finish.x) + 9 + LevelMap::Width * .5f)));
    int top = std::max(1, static_cast<int>(std::floor(finish.y - 12 + LevelMap::Height * .5f)));
    int bottom =
        std::min(LevelMap::Height - 2, static_cast<int>(std::ceil(start.y + 12 + LevelMap::Height * .5f)));
    int width = right - left + 1, height = bottom - top + 1;
    if (width <= 0 || height <= 0)
        return;
    auto local = [&](int cell)
    {
        return (cell / LevelMap::Width - top) * width + cell % LevelMap::Width - left;
    };
    auto world = [&](int cell)
    {
        return (cell / width + top) * LevelMap::Width + cell % width + left;
    };
    auto inGrid = [&](int cell)
    {
        return cell >= 0 && cell % LevelMap::Width >= left && cell % LevelMap::Width <= right &&
               cell / LevelMap::Width >= top && cell / LevelMap::Width <= bottom;
    };
    std::vector<bool> allowed(width * height, false);
    for (int cell = 0; cell < width * height; ++cell)
    {
        int index = world(cell);
        Point p = map.Center(index);
        if (!map.CanOccupy(p) || map.VillageAt(p) >= 0 || map.IsStructure(index) ||
            Inside(p, camp.origin, northwestRegion.halfSizes[1], 8) ||
            Inside(p, outpost, northwestRegion.halfSizes[0], 2) ||
            Inside(p, fort, northwestRegion.halfSizes[2], 0))
            continue;
        bool safe = true;
        for (const auto& actor : camp.actors)
            if (Distance(p, actor.home) < BanditSettings::BypassClearance)
                safe = false;
        for (Point patrol : camp.patrolPath)
            if (Distance(p, patrol) < BanditSettings::BypassClearance)
            {
                safe = false;
                break;
            }
        for (const auto& landmark : landmarks)
            if (landmark.placed && Distance(p, landmark.position) < 12)
                safe = false;
        for (Point story : storySites)
            if (Distance(p, story) < 10)
                safe = false;
        allowed[cell] = safe;
    }
    auto nearest = [&](Point desired)
    {
        for (int cell : map.NearbyOpenCells(desired, 7.f))
            if (inGrid(cell) && allowed[local(cell)])
                return cell;
        return -1;
    };
    auto pathBetween = [&](int first, int last)
    {
        std::vector<Point> result;
        if (!inGrid(first) || !inGrid(last))
            return result;
        int a = local(first), goal = local(last);
        if (!allowed[a] || !allowed[goal])
            return result;
        std::vector<int> cost(width * height, std::numeric_limits<int>::max()), parent(width * height, -1);
        auto heuristic = [&](int cell)
        {
            return std::abs(cell % width - goal % width) + std::abs(cell / width - goal / width);
        };
        using Entry = std::pair<int, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pending;
        cost[a] = 0;
        parent[a] = a;
        pending.push({heuristic(a), a});
        while (!pending.empty())
        {
            auto entry = pending.top();
            pending.pop();
            int cell = entry.second;
            if (entry.first != cost[cell] + heuristic(cell))
                continue;
            if (cell == goal)
                break;
            for (int next : {cell - 1, cell + 1, cell - width, cell + width})
            {
                if (next < 0 || next >= width * height ||
                    std::abs(next % width - cell % width) + std::abs(next / width - cell / width) != 1 ||
                    !allowed[next] || cost[next] <= cost[cell] + 1)
                    continue;
                if (!map.ClearLine(map.Center(world(cell)), map.Center(world(next))))
                    continue;
                cost[next] = cost[cell] + 1;
                parent[next] = cell;
                pending.push({cost[next] + heuristic(next), next});
            }
        }
        if (parent[goal] < 0)
            return result;
        for (int cell = goal;; cell = parent[cell])
        {
            result.push_back(map.Center(world(cell)));
            if (cell == a)
                break;
        }
        std::reverse(result.begin(), result.end());
        return result;
    };
    std::vector<Point> bypass;
    int previous = nearest(wanted[0]);
    bool linked = previous >= 0;
    for (size_t i = 1; linked && i < wanted.size(); ++i)
    {
        int next = nearest(wanted[i]);
        auto segment = pathBetween(previous, next);
        if (segment.empty())
        {
            linked = false;
            break;
        }
        if (!bypass.empty())
            segment.erase(segment.begin());
        bypass.insert(bypass.end(), segment.begin(), segment.end());
        previous = next;
    }
    if (linked && !bypass.empty() && !map.FindPath(map.Camp(), bypass.front()).empty())
        camp.bypass = std::move(bypass);

    // 짧은 원본 묶음만 드문드문 놓음. 검토 예시 배치를 실제 경로로 사용하지 않음.
    auto place = [&](Point desired, int asset, int direction, float radius)
    {
        auto footprint = PatrolRouteResources::Footprints[asset];
        for (int cell : map.NearbyOpenCells(desired, radius))
        {
            Point point = map.Center(cell);
            bool free = map.At(cell) != LevelMap::Tile::Tree;
            for (const auto& prop : camp.routeProps)
                free = free && Distance(point, prop.position) > 3;
            for (float y = footprint.top - .3f; free && y <= footprint.bottom + .3f; y += .5f)
                for (float x = footprint.left - .3f; x <= footprint.right + .3f; x += .5f)
                {
                    Point p = QuarterTurn({x, y}, direction);
                    p = {p.x + point.x, p.y + point.y};
                    int index = map.Index(p);
                    if (index < 0 || !map.CanOccupy(p) || map.IsStructure(index) ||
                        map.GroundAt(index) != LevelMap::Tile::Grass)
                    {
                        free = false;
                        break;
                    }
                }
            if (asset == 3)
            {
                auto covers = [&](Point p)
                {
                    Point delta = {p.x - point.x, p.y - point.y};
                    Point relative = direction == 0 ? delta : Point{-delta.y, delta.x};
                    return relative.x >= footprint.left - 1 && relative.x <= footprint.right + 1 &&
                           relative.y >= footprint.top - 1 && relative.y <= footprint.bottom + 1;
                };
                for (Point p : camp.patrolPath)
                    if (covers(p))
                        free = false;
                for (Point p : camp.bypass)
                    if (covers(p))
                        free = false;
            }
            auto span = PatrolRouteResources::Spans[asset];
            for (unsigned i = 0; free && i < span.count; ++i)
            {
                auto box = PatrolRouteResources::Collisions[span.first + i];
                Point center = QuarterTurn({box.x, box.y}, direction);
                center = {center.x + point.x, center.y + point.y};
                float angle = box.angle + direction * 1.57079632679f, c = std::cos(angle),
                      s = std::sin(angle);
                auto hits = [&](Point p)
                {
                    float dx = p.x - center.x, dy = p.y - center.y;
                    return std::fabs(c * dx - s * dy) < box.hx + 1.5f &&
                           std::fabs(s * dx + c * dy) < box.hy + 1.5f;
                };
                for (Point p : camp.patrolPath)
                    if (hits(p))
                        free = false;
                for (Point p : camp.bypass)
                    if (hits(p))
                        free = false;
                for (const auto& actor : camp.actors)
                    if (hits(actor.home))
                        free = false;
            }
            if (asset == 2)
            {
                for (auto marker :
                    {PatrolRouteResources::Clearance_Left, PatrolRouteResources::Clearance_Right})
                    for (float y : {-1.f, 0.f, 1.f})
                    {
                        Point p = QuarterTurn({marker.x, marker.y + y}, direction);
                        free = free && map.CanOccupy({point.x + p.x, point.y + p.y});
                    }
            }
            if (!free)
                continue;
            camp.routeProps.push_back({point, asset, direction});
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = PatrolRouteResources::Collisions[span.first + i];
                Point p = QuarterTurn({box.x, box.y}, direction);
                map.PlaceStaticObstacle(
                    {point.x + p.x, point.y + p.y}, {box.hx, box.hy}, box.angle + direction * 1.57079632679f);
            }
            return;
        }
    };
    for (int i : {1, 2})
    {
        size_t n = (camp.patrolPath.size() - 1) * i / 3;
        Point p = camp.patrolPath[n], next = camp.patrolPath[n + 1];
        place(p, 0, std::fabs(next.x - p.x) > std::fabs(next.y - p.y) ? 1 : 0, 4);
    }
    place({camp.patrolStops.front().x + 3, camp.patrolStops.front().y}, 3, 0, 4);
    place({camp.patrolStops.back().x - 3, camp.patrolStops.back().y}, 3, 0, 4);
    if (!camp.bypass.empty())
    {
        place(camp.bypass.front(), 1, 1, 3);
        place(camp.bypass[camp.bypass.size() / 2], 1, 0, 3);
        place(camp.bypass.back(), 1, 1, 3);
    }
    place({camp.origin.x - northwestRegion.halfSizes[1].x - 5, camp.origin.y + 3}, 2, 0, 5);
    // 기존 보행 경로가 장애물 등록 후에도 유효한지 확인함. 실패한 우회길은 발견으로 처리하지 않음.
    for (Point p : camp.bypass)
        if (!map.CanOccupy(p))
        {
            camp.bypass.clear();
            break;
        }
    bool patrolClear = true;
    for (Point p : camp.patrolPath)
        if (!map.CanOccupy(p))
            patrolClear = false;
    if (!patrolClear)
    {
        camp.patrolPath.clear();
        camp.patrolStops.clear();
        return;
    }
    for (int i = 0; i < BanditSettings::PatrolCount; ++i)
    {
        int stop = i % 2 == 0 ? 0 : static_cast<int>(camp.patrolStops.size()) - 1;
        Point p = camp.patrolStops[stop];
        if (!map.CanOccupy(p) || !BanditCanOccupy(p, false))
            continue;
        BanditActor actor;
        actor.position = actor.home = actor.returnPoint = actor.leashCenter = p;
        actor.patrol = true;
        actor.health = BanditSettings::Health;
        actor.patrolStop = actor.patrolHomeStop = stop;
        actor.patrolDirection = stop == 0 ? 1 : -1;
        actor.patrolWait = BanditSettings::PatrolPause + i * BanditSettings::PatrolShortPause;
        camp.actors.push_back(std::move(actor));
    }
    for (auto& enemy : enemies)
        if (!enemy.dead && !enemy.caravanWolf && !enemy.lakeWolf && !enemy.settlementWolf &&
            enemy.villageThreat < 0 && enemy.towerGuard < 0 && NorthwestReserved(enemy.position, 2.f))
        {
            if (!RespawnEnemy(enemy))
                enemy.dead = true;
        }
}

void LevelOne::UpdateBanditRoutes()
{
    auto& camp = banditCamp;
    if (!camp.placed || bearCave.inside || health <= 0)
        return;
    auto observed = [&](Point point)
    {
        float distance = Distance(player, point);
        if (distance >= 12 || !map.ClearLine(player, point))
            return false;
        for (float t = .5f; t < distance; t += .5f)
        {
            Point p = {player.x + (point.x - player.x) * t / distance,
                player.y + (point.y - player.y) * t / distance};
            int cell = map.Index(p);
            if (cell >= 0 && map.At(cell) == LevelMap::Tile::Tree)
                return false;
        }
        return true;
    };
    if (!camp.patrolSeen)
        for (const auto& actor : camp.actors)
            if (actor.patrol && actor.health > 0 && observed(actor.position))
            {
                camp.patrolSeen = true;
                journal.push_back(
                    "북서 순찰: 초소와 야영지 사이에서 길목을 살피는 산적을 목격했다. 대기 자리와 발자국이 남아 있다.");
                Notice("산적 순찰 목격 · 움직임과 대기 시간을 살펴볼 수 있습니다.");
                break;
            }
    if (!camp.bypassSeen)
        for (size_t i = 0; i < camp.bypass.size(); i += 2)
            if (Distance(player, camp.bypass[i]) < 3 && map.ClearLine(player, camp.bypass[i]))
            {
                camp.bypassSeen = true;
                journal.push_back(
                    "북서 숲 가장자리: 야영지 바깥으로 돌아 산성 앞에 합류하는 좁은 통로를 찾았다.");
                Notice("숲 가장자리 우회길 발견 · 야영지 바깥으로 돌아갈 수 있습니다.");
                break;
            }
}

void LevelOne::DrawBanditRouteProp(Renderer& r, int index)
{
    if (index < 0 || index >= static_cast<int>(banditCamp.routeProps.size()))
        return;
    const auto& prop = banditCamp.routeProps[index];
    r.PatrolProp(Project(prop.position), prop.asset, prop.direction);
}
