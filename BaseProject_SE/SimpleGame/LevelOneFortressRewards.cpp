#include "stdafx.h"
#include "LevelOne.h"
#include "LeaderSettings.h"
#include "../Resource/Baked/FortressRewardLayout.h"
#include <algorithm>

void LevelOne::BeginFortressRewards()
{
    fortressRewards = FortressRewards{};
    if (!fortress.placed)
        return;
    auto& rewards = fortressRewards;
    auto world = [&](FortressRewardResources::Point local)
    {
        return Point{fortress.origin.x + local.x, fortress.origin.y + local.y};
    };
    rewards.chest = world(FortressRewardResources::Chest);
    rewards.inspect = world(FortressRewardResources::Inspect);
    rewards.approach = world(FortressRewardResources::Approach);
    rewards.record = world(FortressRewardResources::Record);
    rewards.recordInspect = world(FortressRewardResources::RecordInspect);
    const auto& box = FortressRewardResources::Body;
    map.PlaceStaticObstacle(
        {fortress.origin.x + box.x, fortress.origin.y + box.y}, {box.hx, box.hy}, box.angle);
    rewards.placed = true;
    auto accessible = [&](Point& point)
    {
        auto reachable = [&](Point p)
        {
            return map.CanOccupy(p) && !map.FindPath(fortress.arena, p).empty();
        };
        if (reachable(point))
            return true;
        for (int cell : map.NearbyOpenCells(point, 1.5f))
            if (reachable(map.Center(cell)) && map.ClearLine(map.Center(cell), point))
            {
                point = map.Center(cell);
                return true;
            }
        return false;
    };
    // 보관함은 옮기지 않고 게임 격자에서 통하는 앞쪽 접근점만 확인함.
    rewards.chestReady = accessible(rewards.approach) && accessible(rewards.inspect) &&
                         map.ClearLine(rewards.approach, rewards.inspect);
    rewards.recordReady = accessible(rewards.recordInspect);
}

int LevelOne::NearbyFortressReward() const
{
    if (!fortressRewards.placed || bearCave.inside || health <= 0)
        return -1;
    int nearest = -1;
    float best = LeaderSettings::RewardInteractRange;
    auto check = [&](Point point, bool ready, int index)
    {
        float distance = Distance(player, point);
        if (ready && distance < best && map.ClearLine(player, point))
        {
            best = distance;
            nearest = index;
        }
    };
    check(fortressRewards.inspect, fortressRewards.chestReady, 0);
    check(fortressRewards.recordInspect, fortressRewards.recordReady, 1);
    return nearest;
}

void LevelOne::RewardBanditLeader()
{
    if (!banditLeader.defeated || banditLeader.killRewarded)
        return;
    banditLeader.killRewarded = true;
    int previous = progress.MaxHealth();
    progress.AddExperience(LeaderSettings::DefeatExperience);
    health += progress.MaxHealth() - previous;
    progress.kills = std::min(999999, progress.kills + 1);
    ShowPopup(banditLeader.actor.position,
        "+" + std::to_string(LeaderSettings::DefeatExperience) + " 경험치",
        {.95f, .75f, .3f});
}

bool LevelOne::InteractFortressRewards()
{
    int index = NearbyFortressReward();
    if (index < 0)
        return false;
    auto& rewards = fortressRewards;
    if (!banditLeader.placed)
    {
        Notice("지금은 이 보관함을 회수할 수 없습니다.");
        return true;
    }
    if (!banditLeader.defeated)
    {
        Notice("산적 대장이 지키고 있습니다. 처치 후 확인할 수 있습니다.");
        return true;
    }
    if (BanditThreatNear(player) || WildlifeThreatNear(player))
    {
        Notice("주변의 위협에서 벗어난 뒤 확인하세요.");
        return true;
    }
    if (index == 1)
    {
        const char* text =
            "산성 장부: 식량과 수선용 철물을 나눠 적은 기록이다. 남은 물품은 안쪽 보관함에 모아 두었다.";
        if (!rewards.recordRead)
        {
            rewards.recordRead = true;
            journal.push_back(text);
        }
        Notice(text);
        return true;
    }
    if (rewards.claimed)
    {
        Notice("이미 회수한 보관함입니다. 대장 처치와 보관함 회수를 마쳤습니다.");
        return true;
    }
    // 지급 전에 회수 상태를 확정해 반복 입력으로 보상이 중복되지 않게 함.
    rewards.claimed = true;
    int previous = progress.MaxHealth();
    progress.AddExperience(LeaderSettings::CacheExperience);
    health += progress.MaxHealth() - previous;
    int salvage = std::min(LeaderSettings::CacheSalvage, 999 - progress.salvage);
    int herbs = std::min(LeaderSettings::CacheHerbs, 999 - progress.herbs);
    progress.salvage += salvage;
    progress.herbs += herbs;
    rewards.completed = true;
    journal.push_back(
        "북서 폐허 산성 탐험 완료: 산적 대장을 처치하고 보관함의 남은 물품을 회수했다. 야영지와 순찰의 산적은 별도로 남아 있을 수 있다.");
    Notice("산성 보관함 회수 · 경험치 +" + std::to_string(LeaderSettings::CacheExperience) + " · 고철 +" +
           std::to_string(salvage) + " · 약초 +" + std::to_string(herbs));
    Save();
    return true;
}

void LevelOne::DrawFortressReward(Renderer& r, int index)
{
    if (!fortressRewards.placed || index < 0 || index > 1)
        return;
    const auto& rewards = fortressRewards;
    Point point = index == 0 ? rewards.chest : rewards.record;
    r.FortressRewardProp(Project(point), index == 0 ? (rewards.claimed ? 1 : 0) : 2);
    if (NearbyFortressReward() != index)
        return;
    Point p = Project(index == 0 ? rewards.inspect : rewards.recordInspect);
    const char* label = !banditLeader.defeated ? "대장 처치 후 확인"
                        : index == 1           ? "[E] 장부 살펴보기"
                        : rewards.claimed      ? "[E] 회수 완료"
                                               : "[E] 보관함 회수";
    r.Text(p.x - 60, p.y - 35, label, {.94f, .79f, .52f}, 1.f);
}
