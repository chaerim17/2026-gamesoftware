#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/FortressLayout.h"
#include <cmath>
#include <initializer_list>
#include <utility>

void LevelOne::BeginFortress()
{
    fortress = FortressState{};
    if (!northwestRegion.placed)
        return;
    auto& site = fortress;
    site.origin = northwestRegion.sites[2];
    for (const auto& item : FortressResources::Placements)
        if (!item.cut)
            site.props.push_back(
                {{site.origin.x + item.x, site.origin.y + item.y}, item.asset, item.direction});
    // 컷어웨이에서 생략한 앞벽·측벽도 지상 충돌은 전체 원본을 유지함.
    for (const auto& box : FortressResources::Collisions)
        map.PlaceStaticObstacle({site.origin.x + box.x, site.origin.y + box.y}, {box.hx, box.hy}, box.angle);
    for (const auto& box : FortressResources::Foundations)
        site.foundations.push_back(
            {{site.origin.x + box.x, site.origin.y + box.y}, {box.hx, box.hy}, box.angle});
    auto marker = [&](FortressResources::Point local)
    {
        Point point = {site.origin.x + local.x, site.origin.y + local.y};
        if (map.CanOccupy(point))
            return point;
        // 원본은 반경 0.35 기준임. 게임 몸체와 격자 때문에 막힌 접근점만 근처로 보정함.
        for (int cell : map.NearbyOpenCells(point, 1.5f))
            if (map.CanOccupy(map.Center(cell)))
                return map.Center(cell);
        return point;
    };
    site.front = marker(FortressResources::External_Approach);
    site.forest = marker(FortressResources::Forest_Route_Approach);
    site.merge = marker(FortressResources::Front_Route_Merge);
    site.gate = marker(FortressResources::Gate_Pass);
    site.inside = marker(FortressResources::Gate_Inside);
    site.courtyard = marker(FortressResources::Courtyard_Center);
    site.retreat = marker(FortressResources::Retreat);
    // 대장 위치는 1단계 예약 중심과 같은 원본 (0,-5)를 정확히 유지함.
    site.arena = {site.origin.x + FortressResources::Battle_Arena_Center.x,
        site.origin.y + FortressResources::Battle_Arena_Center.y};
    site.placed = true;
    // 보관함 몸통을 먼저 등록한 뒤 성문·후퇴 동선을 확인함.
    BeginFortressRewards();
    auto chain = [&](std::initializer_list<Point> points)
    {
        std::vector<Point> result;
        if (points.size() < 2)
            return result;
        Point previous = *points.begin();
        if (!map.CanOccupy(previous))
            return result;
        for (auto it = points.begin() + 1; it != points.end(); ++it)
        {
            if (!map.CanOccupy(*it))
                return std::vector<Point>{};
            auto part = map.FindPath(previous, *it);
            if (part.empty())
                return std::vector<Point>{};
            if (!result.empty())
                part.erase(part.begin());
            result.insert(result.end(), part.begin(), part.end());
            previous = *it;
        }
        return result;
    };
    site.frontPath =
        chain({banditCamp.placed ? banditCamp.exit : northwestRegion.sites[1], site.front, site.merge});
    site.interiorPath = chain({site.merge, site.gate, site.inside, site.courtyard, site.arena});
    site.retreatPath = chain({site.arena, site.courtyard, site.inside, site.gate, site.merge, site.retreat});
    site.connected = !site.frontPath.empty() && !site.interiorPath.empty() && !site.retreatPath.empty();
    if (site.connected && northwestRegion.paths.size() >= 4)
    {
        northwestRegion.sites[3] = site.arena;
        auto approach = site.frontPath;
        approach.insert(approach.end(), site.interiorPath.begin() + 1, site.interiorPath.end());
        northwestRegion.paths[2] = std::move(approach);
        northwestRegion.paths[3] = site.retreatPath;
    }
}

void LevelOne::LinkFortressRoutes()
{
    auto& site = fortress;
    if (!site.placed || banditCamp.bypass.empty())
        return;
    std::vector<Point> link;
    Point previous = banditCamp.bypass.back();
    for (Point point : {site.forest, site.merge})
    {
        if (!map.CanOccupy(point))
        {
            banditCamp.bypass.clear();
            return;
        }
        auto path = map.FindPath(previous, point);
        if (path.empty())
        {
            banditCamp.bypass.clear();
            return;
        }
        if (!link.empty())
            path.erase(path.begin());
        link.insert(link.end(), path.begin(), path.end());
        previous = point;
    }
    site.forestPath = link;
    banditCamp.bypass.insert(banditCamp.bypass.end(), link.begin() + 1, link.end());
}

void LevelOne::UpdateFortress()
{
    if (!fortress.connected || fortress.discovered || bearCave.inside || health <= 0)
        return;
    if (Distance(player, fortress.merge) < 16 && map.ClearLine(player, fortress.merge))
    {
        fortress.discovered = true;
        journal.push_back(
            "북서 폐허 산성: 무너진 성문과 성벽을 발견했다. 성문을 지나 안뜰로 들어가거나 바깥으로 물러날 수 있다.");
        Notice("폐허 산성 발견 · 성문으로 진입 · 같은 길로 후퇴 가능");
    }
}

void LevelOne::DrawFortress(Renderer& r, int index)
{
    if (!fortress.placed || index < 0)
        return;
    if (index < static_cast<int>(fortress.props.size()))
    {
        const auto& prop = fortress.props[index];
        r.FortressProp(Project(prop.position), prop.asset, prop.direction);
        return;
    }
    index -= static_cast<int>(fortress.props.size());
    if (index >= static_cast<int>(fortress.foundations.size()))
        return;
    const auto& wall = fortress.foundations[index];
    float c = std::cos(wall.angle), s = std::sin(wall.angle);
    auto corner = [&](float x, float y)
    {
        return Project({wall.position.x + c * x + s * y, wall.position.y - s * x + c * y}, 6);
    };
    // 숨긴 성벽 자리는 낮은 기초 면으로 읽히게 하며 실제로 통과 가능한 틈처럼 보이지 않게 함.
    r.Quad(corner(-wall.half.x, -wall.half.y),
        corner(wall.half.x, -wall.half.y),
        corner(wall.half.x, wall.half.y),
        corner(-wall.half.x, wall.half.y),
        {.31f, .32f, .28f});
}
