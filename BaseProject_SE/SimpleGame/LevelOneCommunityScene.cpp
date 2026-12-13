#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/CommunityLayout.h"
#include "../Resource/Baked/CommunityBounds.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* Roles[] = {"불씨를 맡은 사람",
        "귀환을 기다린 사람",
        "본대 생활 담당자",
        "노년 피난민",
        "짐을 운반하는 피난민",
        "젊은 피난민",
        "앉아서 쉬는 부상자",
        "누워 쉬는 부상자"};

}

bool LevelOne::ScenePropFits(const SceneProp& prop) const
{
    auto bounds = CommunityResources::PropBounds[prop.asset];
    float angle = prop.direction * 6.28318530718f / CommunityResources::PropFrames[prop.asset];
    float cosine = std::cos(angle), sine = std::sin(angle);
    int stepsX = std::max(1, static_cast<int>(std::ceil((bounds.right - bounds.left) * 2)));
    int stepsY = std::max(1, static_cast<int>(std::ceil((bounds.bottom - bounds.top) * 2)));
    for (int iy = 0; iy <= stepsY; ++iy)
    {
        for (int ix = 0; ix <= stepsX; ++ix)
        {
            float x = bounds.left + (bounds.right - bounds.left) * ix / stepsX;
            float y = bounds.top + (bounds.bottom - bounds.top) * iy / stepsY;
            Point point = {prop.position.x + cosine * x + sine * y, prop.position.y - sine * x + cosine * y};
            if (!map.CanOccupy(point))
            {
                return false;
            }
        }
    }
    return true;
}

void LevelOne::PlaceSceneProp(const SceneProp& prop, bool solid)
{
    if (!solid)
    {
        return;
    }
    auto span = CommunityResources::Spans[prop.asset];
    float angle = prop.direction * 6.28318530718f / CommunityResources::PropFrames[prop.asset];
    float cosine = std::cos(angle), sine = std::sin(angle);
    for (unsigned i = 0; i < span.count; ++i)
    {
        auto box = CommunityResources::Collisions[span.first + i];
        Point center = {
            prop.position.x + cosine * box.x + sine * box.y, prop.position.y - sine * box.x + cosine * box.y};
        map.PlaceStaticObstacle(center, {box.hx, box.hy}, angle);
    }
}

void LevelOne::BeginCommunityScene()
{
    communityScene = CommunityScene{};
    auto& scene = communityScene;
    Point desired = checkpoint.placed
                        ? Point{checkpoint.exit.x + checkpoint.forward.x * 16 + checkpoint.right.x * 10,
                              checkpoint.exit.y + checkpoint.forward.y * 16 + checkpoint.right.y * 10}
                        : map.Villages()[3].center;
    Point bestPoint = desired;
    float best = 50;
    auto reachable = map.Distances(map.Index(player));
    for (int cell : map.OpenCells())
    {
        Point point = map.Center(cell);
        float distance = Distance(point, desired);
        if (distance >= best || reachable[cell] < 0 ||
            (checkpoint.placed && Distance(point, checkpoint.center) < 25))
        {
            continue;
        }
        bool free = true;
        for (const auto& prop : map.Props())
        {
            free = free && Distance(point, prop.position) > 17;
        }
        for (const auto& landmark : landmarks)
        {
            free = free && (!landmark.placed || Distance(point, landmark.position) > 24);
        }
        free = free && (!warriorCamp.placed || Distance(point, warriorCamp.site) > 25) &&
               (!lakeEncounter.placed || Distance(point, lakeEncounter.camp) > 25) &&
               (caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 25);
        for (int y = -11; free && y <= 11; ++y)
        {
            for (int x = -11; x <= 11; ++x)
            {
                Point sample = {point.x + x, point.y + y};
                int index = map.Index(sample);
                if (index < 0 || map.At(index) == LevelMap::Tile::Water || map.IsStructure(index) ||
                    map.VillageAt(sample) >= 0)
                {
                    free = false;
                    break;
                }
            }
        }
        if (free)
        {
            best = distance;
            bestPoint = point;
        }
    }
    if (best == 50)
    {
        return;
    }
    scene.center = bestPoint;
    auto at = [&](float x, float y)
    {
        return Point{scene.center.x + x, scene.center.y + y};
    };
    std::vector<Point> clearings;
    for (int y = -8; y <= 8; y += 2)
    {
        for (int x = -8; x <= 8; x += 2)
        {
            clearings.push_back(at(static_cast<float>(x), static_cast<float>(y)));
        }
    }
    map.ClearTrailScenery(clearings);
    scene.props = {{at(-7, -3), 0, 0}, {at(5, 2), 1, 0}, {at(-3, 5), 2, 0}, {at(0, -6), 3, 0}};
    for (const auto& prop : scene.props)
    {
        PlaceSceneProp(prop, true);
    }
    auto ground = [&](Point desiredPoint)
    {
        Point result = desiredPoint;
        float score = 1000000;
        for (int y = -4; y <= 4; ++y)
        {
            for (int x = -4; x <= 4; ++x)
            {
                Point candidate = {desiredPoint.x + x * .5f, desiredPoint.y + y * .5f};
                float distance = Distance(candidate, desiredPoint);
                if (distance < score && map.CanOccupy(candidate))
                {
                    score = distance;
                    result = candidate;
                }
            }
        }
        return result;
    };
    scene.entrance = ground(at(0, -8));
    scene.homes = {ground(at(-4, -4)),
        ground(at(2, -3)),
        ground(at(4, -2)),
        ground(at(-6, 1)),
        ground(at(6, 6)),
        ground(at(1, 6)),
        at(-3 + CommunityResources::RestSeatedX, 5 + CommunityResources::RestSeatedY),
        at(-3 + CommunityResources::RestLyingX, 5 + CommunityResources::RestLyingY)};
    scene.positions = scene.targets = scene.homes;
    scene.health.fill(100);
    scene.health[6] = scene.health[7] = 65;
    scene.clips[1] = 4;
    scene.clips[6] = 5;
    scene.clips[7] = 6;
    scene.waits.fill(8);
    scene.placed = true;
    for (unsigned i = 0; i < scene.positions.size(); ++i)
    {
        if (!map.CanOccupy(scene.positions[i]))
        {
            scene.health[i] = 0;
        }
    }
    for (auto& enemy : enemies)
    {
        if (!enemy.dead && Distance(enemy.position, scene.center) < 17 && !RespawnEnemy(enemy))
        {
            enemy.dead = true;
            enemy.respawn = .5f;
        }
    }
    flowTarget = -1;
    pathTimer = 0;
}

void LevelOne::BeginLakeScenery()
{
    lakeScenery.clear();
    if (!lakeEncounter.placed)
    {
        return;
    }
    auto& event = lakeEncounter;
    // 야영지 원점과 조사 위치를 나눠서 넘어진 도구 위에 서지 않아도 E를 누를 수 있게 함.
    SceneProp camp = {event.camp, 4, 0};
    PlaceSceneProp(camp, true);
    Point desired = {event.camp.x - 1.1f, event.camp.y + 2.1f};
    event.inspect = event.camp;
    float best = 1000000;
    for (int y = -6; y <= 6; ++y)
    {
        for (int x = -6; x <= 6; ++x)
        {
            Point point = {desired.x + x * .5f, desired.y + y * .5f};
            float distance = Distance(point, desired);
            if (distance < best && map.CanOccupy(point))
            {
                best = distance;
                event.inspect = point;
            }
        }
    }
    Point lake = {(LevelMap::SettlementCenters[1].x + LevelMap::SettlementCenters[3].x) * .5f,
        (LevelMap::SettlementCenters[1].y + LevelMap::SettlementCenters[3].y) * .5f};
    auto rescueRoute = map.FindPath(event.survivor, event.destination);
    for (int n = 0; n < 14; ++n)
    {
        Point wanted = {lake.x - 30, lake.y - 20 + n * 4.f};
        Point chosen = {};
        float score = 12;
        for (int cell : map.OpenCells())
        {
            Point point = map.Center(cell);
            float distance = Distance(point, wanted);
            if (distance >= score || !map.CanOccupy(point) || map.VillageAt(point) >= 0 ||
                Distance(point, event.camp) < 8 || Distance(point, event.survivor) < 6 ||
                !ScenePropFits({point, 8 + n % 7, n % 4}))
            {
                continue;
            }
            bool water = false;
            for (Point offset : {Point{2, 0}, Point{-2, 0}, Point{0, 2}, Point{0, -2}})
            {
                int index = map.Index({point.x + offset.x, point.y + offset.y});
                water = water || (index >= 0 && map.At(index) == LevelMap::Tile::Water);
            }
            bool clear = water;
            for (Point trace : event.traces)
            {
                clear = clear && Distance(point, trace) > 3;
            }
            for (Point routePoint : rescueRoute)
            {
                clear = clear && Distance(point, routePoint) > 2.5f;
            }
            for (const auto& prop : lakeScenery)
            {
                clear = clear && Distance(point, prop.position) > 3;
            }
            if (clear)
            {
                score = distance;
                chosen = point;
            }
        }
        if (score < 12)
        {
            SceneProp prop = {chosen, 8 + n % 7, n % 4};
            lakeScenery.push_back(prop);
            PlaceSceneProp(prop, true);
        }
    }
    flowTarget = -1;
    pathTimer = 0;
}

bool LevelOne::CommunityCanOccupy(Point position, bool ignoreActors) const
{
    if (!communityScene.placed || ignoreActors)
    {
        return true;
    }
    if (convoyJourney.transport && ConvoyMember(7) && communityScene.health[7] > 0)
    {
        float angle = convoyJourney.facing[7] * 1.57079632679f;
        Point center = communityScene.positions[7];
        float dx = position.x - center.x, dy = position.y - center.y;
        float forward = dx * std::sin(angle) + dy * std::cos(angle);
        float side = dx * std::cos(angle) - dy * std::sin(angle);
        if (std::fabs(forward) < 2.1f && std::fabs(side) < .8f)
        {
            return false;
        }
    }
    for (unsigned i = 0; i < communityScene.positions.size(); ++i)
    {
        if (communityScene.health[i] > 0 && Distance(position, communityScene.positions[i]) < .45f)
        {
            return false;
        }
    }
    return true;
}

void LevelOne::UpdateCommunityScene(float dt)
{
    auto& scene = communityScene;
    if (!scene.placed)
    {
        return;
    }
    if (!scene.discovered && Distance(player, scene.entrance) < 9 && map.ClearLine(player, scene.entrance))
    {
        scene.discovered = true;
        journal.push_back(
            "정착지 외곽 대기터: 불씨를 든 사람과 피난민들이 쉬고 있다. 가까이서 E로 이야기를 들을 수 있다.");
        Notice("외곽 대기터 · 가까운 사람에게 E 대화");
    }
    for (unsigned i = 0; i < scene.positions.size(); ++i)
    {
        if (scene.health[i] <= 0)
        {
            continue;
        }
        scene.ages[i] += dt;
        if (ConvoyMember(static_cast<int>(i)))
        {
            continue;
        }
        if (i < 3 && !scene.recognized[i] && !scene.afraid[i] && Distance(player, scene.positions[i]) < 6 &&
            map.ClearLine(player, scene.positions[i]))
        {
            scene.recognized[i] = true;
            scene.clips[i] = 3;
            scene.ages[i] = 0;
            Point toward = {player.x - scene.positions[i].x, player.y - scene.positions[i].y};
            float x = toward.x - toward.y, y = toward.x + toward.y;
            scene.directions[i] = std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
        }
        if (scene.clips[i] == 2 || scene.clips[i] == 3)
        {
            if (scene.ages[i] < (scene.clips[i] == 2 ? 2.4f : 2.f))
            {
                continue;
            }
            scene.clips[i] = i == 1 ? 4 : 0;
        }
        if (i >= 6)
        {
            continue;
        }
        if ((i != 4 && i != 5) && !scene.afraid[i])
        {
            continue;
        }
        scene.waits[i] = std::max(0.f, scene.waits[i] - dt);
        if (Distance(scene.positions[i], scene.targets[i]) < .4f && scene.waits[i] == 0)
        {
            scene.stops[i] = 1 - scene.stops[i];
            Point desired = scene.homes[i];
            if (scene.afraid[i])
            {
                Point away = Normalize({scene.positions[i].x - player.x, scene.positions[i].y - player.y});
                desired = {scene.homes[i].x + away.x * 4, scene.homes[i].y + away.y * 4};
            }
            else if (scene.stops[i])
            {
                desired = {desired.x + 2, desired.y - 2};
            }
            if (map.CanOccupy(desired))
            {
                scene.targets[i] = desired;
                scene.routes[i] = map.FindPath(scene.positions[i], desired);
                scene.routeSteps[i] = 0;
                if (scene.routes[i].empty())
                {
                    scene.targets[i] = scene.positions[i];
                }
            }
            scene.waits[i] = 10 + i;
        }
        auto& route = scene.routes[i];
        auto& step = scene.routeSteps[i];
        while (step < route.size() && Distance(scene.positions[i], route[step]) < .2f)
        {
            ++step;
        }
        if (step >= route.size())
        {
            scene.clips[i] = scene.afraid[i] || i == 1 ? 4 : 0;
            continue;
        }
        Point direction =
            Normalize({route[step].x - scene.positions[i].x, route[step].y - scene.positions[i].y});
        Point old = scene.positions[i];
        scene.positions[i] = MoveCombatActor(old,
            direction,
            std::min(Distance(old, route[step]), NpcWalking::Step(direction.x, direction.y, dt)),
            true);
        float moved = Distance(old, scene.positions[i]);
        scene.gait[i] +=
            NpcWalking::ScreenDistance(scene.positions[i].x - old.x, scene.positions[i].y - old.y);
        scene.clips[i] = moved > .001f ? 1 : 0;
        scene.diagonals[i] = moved > .001f ? Renderer::WalkingDiagonal(
                                                 {scene.positions[i].x - old.x, scene.positions[i].y - old.y})
                                           : -1;
        float x = direction.x - direction.y, y = direction.x + direction.y;
        scene.directions[i] = std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
    }
}

bool LevelOne::InteractCommunityScene()
{
    auto& scene = communityScene;
    if (!scene.placed)
    {
        return false;
    }
    if (Distance(player, scene.entrance) < 1.8f && map.ClearLine(player, scene.entrance))
    {
        ReadCommunityRecord();
        return true;
    }
    int actor = -1;
    float best = 2.4f;
    for (unsigned i = 0; i < scene.positions.size(); ++i)
    {
        float distance = Distance(player, scene.positions[i]);
        if (scene.health[i] > 0 && distance < best && map.ClearLine(player, scene.positions[i]))
        {
            actor = static_cast<int>(i);
            best = distance;
        }
    }
    if (actor < 0)
    {
        if (Distance(player, scene.entrance) < 2.5f && map.ClearLine(player, scene.entrance))
        {
            OpenStory("정착지 외곽의 대기터",
                "불씨 용기와 내려놓은 짐, 부상자들의 휴식 자리가 보인다.\n"
                "사람들은 아직 다음 출발을 기다리고 있다. 가까이 다가가 각자의 이야기를 들어 보자.");
            return true;
        }
        return false;
    }
    if (scene.afraid[actor])
    {
        Notice(std::string(Roles[actor]) + ": 공격한 사람과는 이야기하고 싶지 않다.");
        return true;
    }
    const char* lines[] = {
        "얼굴 좀 보자. 돌아왔구나. 우릴 기다리는 사람으로만 생각하진 마. 우리도 불씨와 사람을 지키며 여기까지 왔어. 아직 못 걷는 사람도 있고.",
        "반갑다는 말은 하고 싶었어. 서운한 말은 안 나올 줄 알았는데, 얼굴을 보니 둘 다 나오려 하네. 우리 얘기도 천천히 들어 줄래?",
        "사람 수를 세고 나면 솥을 보게 돼. 마음만 앞서서 떠날 순 없잖아. 먹을 것과 다친 사람, 다음 터전 얘기부터 같이 하자.",
        "옛 땅 얘기를 하면 마음은 먼저 가 있지. 그래도 옆에 앉은 사람 얼굴부터 봐야 해. 여기도 우리가 버틴 자리니까.",
        "그 매듭은 풀지 말아 줘. 내려놓은 짐이지 버린 짐은 아니야. 다시 들 때 누가 뭘 맡을지 세어 보고 있어.",
        "물통은 저쪽에 있어. 무겁다고 반만 채우면 금방 또 다녀와야 하더라. 너도 목마르면 먼저 마셔.",
        "먼저 가라는 말은 못 하겠어. 따라갈 수 있다는 말도 아직 못 하겠고. 잠깐만, 내 숨이 좀 돌아올 때까지 기다려 줘.",
        "발소리만 들리면 떠나는 건가 싶어서 눈이 떠져. 다음 길은 어떤지, 네가 직접 보고 말해 줄래?"};
    if (journeyStage >= JourneyStage::DepartureReady)
    {
        HearSettlementOpinion(actor);
        return true;
    }
    if (actor < 6)
    {
        scene.clips[actor] = 2;
        scene.ages[actor] = 0;
    }
    if (actor < 3)
    {
        if (actor == 2 && journeyStage >= JourneyStage::JourneyPreparation)
        {
            if (journeyStage == JourneyStage::JourneyPreparation && !(departurePreparation.ready & 1u))
            {
                OpenStory("이동 식량 몫 마련",
                    "1  가죽 2개를 내고 이동 식량 몫을 직접 교환한다\n"
                    "2  공동 비축분을 정리하러 보급 자리로 간다\n\n"
                    "짧은 이동 몫이다. 장기 정착 식량이나 전원 출발 동의는 아니다.");
                departurePreparation.choosing = 0;
                return true;
            }
            ReportDeparturePreparation(true);
            return true;
        }
        if (actor == 2 && (journeyStage == JourneyStage::SurveyReturn ||
                             journeyStage == JourneyStage::JourneyPreparation))
        {
            ReportSettlementSurvey(true);
            return true;
        }
        bool newStory = !(scene.heardStories & (1u << actor)) ||
                        scene.storySources[actor].find("직접 증언") == std::string::npos;
        RecordCommunityStory(actor, std::string(Roles[actor]) + "의 직접 증언");
        if (!newStory && journeyStage == JourneyStage::CommunityCouncil)
        {
            OpenCommunityCouncil();
        }
        else
        {
            OpenDialogue(Roles[actor], CommunityReunionText(actor));
        }
        return true;
    }
    OpenDialogue(Roles[actor], lines[actor]);
    return true;
}

void LevelOne::HurtCommunityScene()
{
    auto& scene = communityScene;
    if (!scene.placed)
    {
        return;
    }
    for (unsigned i = 0; i < scene.positions.size(); ++i)
    {
        if (scene.health[i] <= 0 || !WeaponHits(scene.positions[i]) ||
            !CombatClearLine(player, scene.positions[i]))
        {
            continue;
        }
        scene.health[i] = std::max(0, scene.health[i] - progress.Attack());
        ShowPopup(scene.positions[i], std::to_string(progress.Attack()), {1, .4f, .3f});
        for (unsigned witness = 0; witness < scene.positions.size(); ++witness)
        {
            if (scene.health[witness] > 0 && Distance(scene.positions[witness], scene.positions[i]) < 8 &&
                map.ClearLine(scene.positions[witness], scene.positions[i]))
            {
                scene.afraid[witness] = true;
                scene.waits[witness] = 0;
            }
        }
        NpcEvent("community_harm",
            -1,
            -2,
            scene.positions[i],
            std::string(Roles[i]) + "이 플레이어에게 공격당했다.");
    }
}

void LevelOne::DrawCommunityScene(Renderer& r, int index)
{
    auto& scene = communityScene;
    if (index == static_cast<int>(scene.props.size() + scene.positions.size()))
    {
        Point point = Project(scene.entrance);
        r.Model(ModelKind::StorySatchel, point, .65f);
        if (Distance(player, scene.entrance) < 12)
        {
            bool nearby = Distance(player, scene.entrance) < 1.8f && map.ClearLine(player, scene.entrance);
            r.Text(point.x - 70,
                point.y - 55,
                nearby ? "[E] 본대 공동 이동 기록" : "본대 공동 이동 기록",
                {.94f, .69f, .34f},
                1.f);
        }
        return;
    }
    if (index < static_cast<int>(scene.props.size()))
    {
        auto prop = scene.props[index];
        r.CommunityProp(Project(prop.position), prop.asset, prop.direction);
        return;
    }
    unsigned actor = static_cast<unsigned>(index - scene.props.size());
    if (actor >= scene.positions.size() || scene.health[actor] <= 0)
    {
        return;
    }
    if (DrawSettledMember(r, static_cast<int>(actor)))
    {
        return;
    }
    if (DrawFinaleMember(r, static_cast<int>(actor)))
    {
        return;
    }
    if (DrawConvoyMember(r, static_cast<int>(actor)))
    {
        return;
    }
    float elevation = actor == 6   ? CommunityResources::RestSeatedHeight
                      : actor == 7 ? CommunityResources::RestLyingHeight
                                   : 0;
    Point feet = Project(scene.positions[actor], elevation);
    r.CommunityCharacter(feet,
        static_cast<int>(std::min(actor, 6u)),
        scene.directions[actor],
        scene.clips[actor],
        scene.ages[actor],
        scene.gait[actor],
        scene.diagonals[actor]);
    if (Distance(player, scene.positions[actor]) < 12)
    {
        std::string label =
            Distance(player, scene.positions[actor]) < 2.4f && map.ClearLine(player, scene.positions[actor])
                ? std::string("[E] ") + Roles[actor]
                : Roles[actor];
        r.Text(feet.x - 50, feet.y - (actor >= 6 ? 45 : 95), label, {.91f, .86f, .72f}, .9f);
    }
}
