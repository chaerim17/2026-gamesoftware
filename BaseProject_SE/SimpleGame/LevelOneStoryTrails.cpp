#include "stdafx.h"
#include "LevelOne.h"
#include "StoryTrailSettings.h"
#include <algorithm>
#include <limits>

void LevelOne::BuildJourneyTrails()
{
    journeyTrails = {};
    auto build = [&](int slot, Point from, Point to, bool road)
    {
        journeyTrails[slot].path = map.FindPath(from, to, road);
    };
    // 고정 배치와 충돌이 모두 확정된 뒤 통행 경로를 한 번 준비함.
    build(0, storySites[2], storySites[3], true);
    build(1, storySites[3], crossingSites[0], true);
    Point lead = crossingSites[1];
    for (size_t i = 0; i < bypassTrail.size(); i += 3)
        if (map.CanOccupy(bypassTrail[i]))
        {
            lead = bypassTrail[i];
            break;
        }
    build(2, storySites[3], lead, false);
    const std::array<Point, 3> anchors{{lead, crossingSites[1], storySites[5]}};
    for (size_t leg = 1; leg < anchors.size(); ++leg)
    {
        auto onward = map.FindPath(anchors[leg - 1], anchors[leg]);
        if (journeyTrails[2].path.empty() || onward.empty())
        {
            journeyTrails[2].path.clear();
            break;
        }
        journeyTrails[2].path.insert(journeyTrails[2].path.end(), onward.begin() + 1, onward.end());
    }
    build(3, crossingSites[0], storySites[5], true);
    build(4, storySites[5], storySites[6], true);
    build(5, storySites[8], storySites[9], true);
    if (checkpoint.placed && communityScene.placed)
        build(6, checkpoint.exit, communityScene.entrance, true);

    for (auto& trail : journeyTrails)
        PrepareJourneyTrail(trail);
    journeyTrailStage = -1;
    journeyTrailRefresh = 0;
}

void LevelOne::PrepareJourneyTrail(JourneyTrail& trail)
{
    trail.points.clear();
    trail.directions.clear();
    float walked = StoryTrailSettings::MarkerSpacingPixels;
    for (size_t i = 0; i + 1 < trail.path.size(); ++i)
    {
        Point point = trail.path[i], next = trail.path[i + 1];
        if (i)
            walked +=
                NpcWalking::ScreenDistance(point.x - trail.path[i - 1].x, point.y - trail.path[i - 1].y);
        Point delta = {next.x - point.x, next.y - point.y};
        if (walked < StoryTrailSettings::MarkerSpacingPixels || Distance(point, next) < .001f ||
            !map.CanOccupy(point) || !map.ClearLine(point, next))
            continue;
        trail.points.push_back(point);
        trail.directions.push_back(Normalize(delta));
        walked = 0;
    }
}

void LevelOne::UpdateJourneyTrails(float dt)
{
    journeyTrailRefresh = std::max(0.f, journeyTrailRefresh - dt);
    int active = ActiveJourneyTrail();
    if (active >= 0 && active < 7)
        return;
    auto& trail = journeyTrails[7];
    if (bearCave.inside || health <= 0 ||
        (!journeyStopRouting && journeyStage < JourneyStage::CommunityCouncil) ||
        journeyStage >= JourneyStage::JourneyComplete)
    {
        trail = {};
        journeyTrailStage = -1;
        return;
    }
    Point goal = GuidedJourneyDestination();
    if (journeyStop < 0 && Distance(player, goal) < StoryTrailSettings::LongJourneyDistance)
    {
        trail = {};
        journeyTrailStage = -1;
        return;
    }
    bool changed =
        journeyTrailStage != static_cast<int>(journeyStage) || Distance(goal, journeyTrailDestination) > 1;
    if (journeyTrailRefresh > 0 && !changed)
        return;
    journeyTrailRefresh = StoryTrailSettings::RefreshSeconds;
    float nearby = std::numeric_limits<float>::max();
    bool open = true;
    for (Point point : trail.path)
    {
        nearby = std::min(nearby, Distance(player, point));
        if (!map.CanOccupy(point))
            open = false;
    }
    if (!changed && open && nearby <= StoryTrailSettings::RejoinDistance)
        return;
    trail.path = map.FindPath(player, goal, true);
    PrepareJourneyTrail(trail);
    journeyTrailDestination = goal;
    journeyTrailStage = static_cast<int>(journeyStage);
}

int LevelOne::ActiveJourneyTrail() const
{
    if (bearCave.inside || health <= 0)
        return -1;
    if (journeyStopRouting && journeyStopStage == static_cast<int>(journeyStage))
        return journeyTrailStage == static_cast<int>(journeyStage) && !journeyTrails[7].path.empty() &&
                       Distance(journeyTrailDestination, GuidedJourneyDestination()) <= 1
                   ? 7
                   : -1;
    switch (journeyStage)
    {
        case JourneyStage::Crossing:
            return 0;
        case JourneyStage::Camp:
            return routeChoice == 0 ? 1 : routeChoice == 1 ? 2 : -1;
        case JourneyStage::Arrival:
            return routeChoice == 0 ? 3 : routeChoice == 1 ? 2 : -1;
        case JourneyStage::MarketTrail:
            return 4;
        case JourneyStage::RouteLead:
            return 5;
        case JourneyStage::PassageReady:
        case JourneyStage::CaravanReunion:
            return 6;
        default:
            return journeyTrailStage == static_cast<int>(journeyStage) && !journeyTrails[7].path.empty() &&
                           Distance(journeyTrailDestination, GuidedJourneyDestination()) <= 4
                       ? 7
                       : -1;
    }
}

Point LevelOne::JourneyTarget() const
{
    Point destination = GuidedJourneyDestination();
    int active = ActiveJourneyTrail();
    if (active < 0 || Distance(player, destination) < StoryTrailSettings::DestinationDistance)
        return destination;
    const auto& path = journeyTrails[active].path;
    if (path.empty() || Distance(player, path.back()) < StoryTrailSettings::DestinationDistance)
        return destination;
    size_t nearest = 0;
    float best = std::numeric_limits<float>::max();
    for (size_t i = 0; i < path.size(); ++i)
    {
        float distance = Distance(player, path[i]);
        if (distance <= best && map.CanOccupy(path[i]))
        {
            nearest = i;
            best = distance;
        }
    }
    if (best == std::numeric_limits<float>::max())
        return destination;
    // 경로를 벗어나면 합류 지점을, 경로 위에서는 앞으로 이어지는 지점을 가리킴.
    if (best > StoryTrailSettings::RejoinDistance)
        return path[nearest];
    float walked = 0;
    Point target = path[nearest];
    for (size_t i = nearest + 1; i < path.size(); ++i)
    {
        if (!map.CanOccupy(path[i]) || !map.ClearLine(player, path[i]))
            break;
        walked += NpcWalking::ScreenDistance(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
        target = path[i];
        if (walked >= StoryTrailSettings::LookAheadPixels)
            break;
    }
    return target;
}

void LevelOne::DrawJourneyTrail(Renderer& r, int index)
{
    int active = ActiveJourneyTrail();
    if (active < 0)
        return;
    const auto& trail = journeyTrails[active];
    if (index < 0 || index >= static_cast<int>(trail.points.size()))
        return;
    Point position = trail.points[index], direction = trail.directions[index];
    if (index % StoryTrailSettings::LandmarkEvery != 0 || map.VillageAt(position) >= 0)
        return;
    Point side = {position.x - direction.y * 1.6f, position.y + direction.x * 1.6f};
    bool free = map.CanOccupy(side) && map.ClearLine(position, side);
    for (Point offset : {Point{-.7f, -.7f}, Point{.7f, -.7f}, Point{-.7f, .7f}, Point{.7f, .7f}})
        free = free && map.CanOccupy({side.x + offset.x, side.y + offset.y});
    if (free)
        r.Model(
            index % StoryTrailSettings::BaggageEvery == 0 ? ModelKind::StoryBaggage : ModelKind::StoryMarker,
            Project(side),
            .4f);
}

void LevelOne::UpdateQuestApproach(float dt)
{
    questApproachRefresh = std::max(0.f, questApproachRefresh - dt);
    if (questApproachRefresh > 0 && questApproachId == uiTrackedQuest)
        return;
    questApproachRefresh = StoryTrailSettings::RefreshSeconds;
    Point goal{};
    int mainTrail = uiTrackedQuest == 0 ? ActiveJourneyTrail() : -1;
    if (mainTrail >= 0 && !journeyTrails[mainTrail].path.empty() &&
        Distance(journeyTrails[mainTrail].path.back(), GuidedJourneyDestination()) < 1)
        return;
    bool needsApproach =
        health > 0 && !bearCave.inside && UiTrackedTarget(goal) && !map.ClearLine(player, goal);
    if (needsApproach && questApproachId == uiTrackedQuest && Distance(goal, questApproachGoal) < 1 &&
        Distance(player, questApproachOrigin) < 3)
        return;
    questApproachId = uiTrackedQuest;
    questApproachGoal = goal;
    questApproachOrigin = player;
    questApproachPath.clear();
    if (needsApproach && !(uiTrackedQuest == 16 && roadsideParcel.inspected && !roadsideParcel.metOwner))
        questApproachPath = map.FindPath(player, goal, true);
}

bool LevelOne::QuestApproach(Point goal, Point& next, const char*& label) const
{
    bool followParcel = uiTrackedQuest == 16 && roadsideParcel.inspected && !roadsideParcel.metOwner &&
                        Distance(goal, roadsideParcel.shelter) < 1.f;
    int active = uiTrackedQuest == 0 ? ActiveJourneyTrail() : -1;
    bool followJourney = active >= 0 && !journeyTrails[active].path.empty() &&
                         Distance(journeyTrails[active].path.back(), goal) < 1;
    const auto& path = followJourney  ? journeyTrails[active].path
                       : followParcel ? roadsideParcel.trail
                                      : questApproachPath;
    if (path.empty() || (!followJourney && !followParcel &&
                            (questApproachId != uiTrackedQuest || Distance(goal, questApproachGoal) >= 1 ||
                                map.ClearLine(player, goal))))
        return false;
    size_t nearest = 0;
    float best = StoryTrailSettings::RejoinDistance;
    for (size_t i = 0; i < path.size(); ++i)
    {
        float distance = Distance(player, path[i]);
        if (distance <= best && map.ClearLine(player, path[i]))
        {
            nearest = i;
            best = distance;
        }
    }
    next = path[nearest];
    if (!map.ClearLine(player, next))
        return false;
    for (size_t i = nearest + 1; i < path.size(); ++i)
    {
        Point candidate = path[i];
        if (!map.CanOccupy(candidate) || !map.ClearLine(player, candidate))
            break;
        next = candidate;
        if (Distance(player, next) >= 3.f)
            break;
    }
    if (Distance(player, next) < .15f)
        return false;
    label = followJourney && journeyStop >= 0 ? "길목 탐험으로 이어지는 길"
            : followParcel                    ? "쉼터로 이어지는 발자국"
                                              : "진입로 방향";
    for (const auto& gate : map.Gates())
        if (Distance(gate.position, next) < 2.f)
        {
            label = "마을 성문";
            break;
        }
    if (checkpoint.placed && Distance(next, checkpoint.entrance) < 2.f)
        label = "잔병 길목 입구";
    return true;
}
