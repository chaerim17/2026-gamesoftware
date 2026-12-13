#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <cmath>

void LevelOne::BeginWarriorCamp()
{
    warriorCamp = WarriorCamp{};
    auto road = map.FindPath(map.Villages()[1].center, map.Camp());
    if (road.empty())
    {
        return;
    }
    Point origin = road[road.size() / 2];
    Point direction = Normalize({map.Camp().x - origin.x, map.Camp().y - origin.y});
    Point desired = {origin.x + direction.y * 22, origin.y - direction.x * 22};
    float best = 1000000;
    const auto reachable = map.Distances(map.Index(origin));
    for (int cell : map.OpenCells())
    {
        Point point = map.Center(cell);
        float score = Distance(point, desired);
        if (score >= best || reachable[cell] < 0 || map.VillageAt(point) >= 0 || !map.CanOccupy(point))
        {
            continue;
        }
        bool clear = true;
        for (const auto& building : map.Buildings())
        {
            clear = clear && Distance(point, building.position) > 9;
        }
        for (const auto& prop : map.Props())
        {
            clear = clear && Distance(point, prop.position) > 6;
        }
        for (int y = -2; y <= 2; ++y)
        {
            for (int x = -2; x <= 2; ++x)
            {
                int nearby = map.Index({point.x + x, point.y + y});
                clear = clear && nearby >= 0 && map.At(nearby) != LevelMap::Tile::Water;
            }
        }
        if (clear)
        {
            best = score;
            warriorCamp.site = point;
        }
    }
    if (best == 1000000)
    {
        return;
    }
    warriorCamp.placed = true;
    map.ClearTrailScenery({warriorCamp.site});
    warriorCamp.guard = {warriorCamp.site.x, warriorCamp.site.y + 1.5f};
    if (!map.CanOccupy(warriorCamp.guard))
    {
        warriorCamp.guard = warriorCamp.site;
    }
    warriorCamp.aim = Normalize({origin.x - warriorCamp.site.x, origin.y - warriorCamp.site.y});
    warriorCamp.health = progress.warriorCampCleared ? 0 : 110;
    auto approach = map.FindPath(origin, warriorCamp.site);
    for (size_t i = 4; i + 4 < approach.size(); i += 7)
    {
        warriorCamp.breadcrumbs.push_back(approach[i]);
    }
    std::vector<Point> clearings = warriorCamp.breadcrumbs;
    clearings.push_back(warriorCamp.site);
    map.ClearTrailScenery(clearings);
    flowTarget = -1;
    pathTimer = 0;
    for (auto& enemy : enemies)
    {
        if (!enemy.caravanWolf && Distance(enemy.position, warriorCamp.site) < 14)
        {
            if (!RespawnEnemy(enemy))
            {
                enemy.dead = true;
                enemy.respawn = .5f;
            }
        }
    }
}

void LevelOne::HurtCampGuard()
{
    auto& camp = warriorCamp;
    if (!camp.placed || camp.health <= 0 || !WeaponHits(camp.guard) || !CombatClearLine(player, camp.guard))
    {
        return;
    }
    Point towardPlayer = Normalize({player.x - camp.guard.x, player.y - camp.guard.y});
    float front = towardPlayer.x * camp.aim.x + towardPlayer.y * camp.aim.y;
    bool defending = camp.state == GuardState::Guarding || camp.state == GuardState::Windup;
    if (defending && front > .35f)
    {
        ShowPopup(camp.guard, "방패로 막음", {.75f, .85f, 1});
        return;
    }
    int damage = std::max(1, progress.Attack() - 3);
    if (camp.state == GuardState::Recovering)
    {
        damage += damage / 2;
    }
    camp.health = std::max(0, camp.health - damage);
    camp.flash = .2f;
    ShowPopup(camp.guard, std::to_string(damage), {1, .8f, .45f});
    if (camp.health == 0)
    {
        progress.warriorCampCleared = true;
        int maximum = progress.MaxHealth();
        progress.AddExperience(120);
        health += progress.MaxHealth() - maximum;
        progress.kills = std::min(999999, progress.kills + 1);
        journal.push_back("전사 야영지: 방패병을 물리쳤다. 남겨진 양손창을 가져갈 수 있다.");
        Notice("방패병을 물리쳤습니다. 야영지의 창을 E로 획득할 수 있습니다. / 경험치 +120");
        NpcEvent("camp_cleared", -1, -2, camp.site, "플레이어가 버려진 전사 야영지의 방패병을 물리침");
        Save();
    }
}

void LevelOne::UpdateWarriorCamp(float dt)
{
    auto& camp = warriorCamp;
    camp.walkDiagonal = -1;
    if (!camp.placed)
    {
        return;
    }
    camp.walking = false;
    camp.flash = std::max(0.f, camp.flash - dt);
    if (!camp.discovered && Distance(player, camp.site) < 15)
    {
        camp.discovered = true;
        journal.push_back(
            progress.warriorCampCleared
                ? "전사 야영지를 다시 찾았다."
                : "옛길 밖의 야영지에 무장한 패잔병이 남아 있다. 정면의 방패를 피해 싸울 수 있다.");
        Notice(progress.warriorCampCleared
                   ? "버려진 전사 야영지에 도착했습니다."
                   : "방패병: 더 다가오지 마라! / 정면 방패를 피해 측면·공격 후 빈틈을 노리세요.");
    }
    if (camp.health <= 0)
    {
        return;
    }
    camp.timer = std::max(0.f, camp.timer - dt);
    camp.attackAge += dt;
    camp.pathTimer -= dt;
    float distance = Distance(player, camp.guard);
    bool retreat = health <= 0 || PlayerOnLookout() || distance > 14 || Distance(camp.guard, camp.site) > 12;
    if (retreat)
    {
        camp.state = GuardState::Returning;
    }
    if (camp.state == GuardState::Returning)
    {
        if (Distance(camp.guard, camp.site) < .3f)
        {
            camp.state = GuardState::Guarding;
            camp.timer = .5f;
            camp.route.clear();
            return;
        }
    }
    else if (camp.state == GuardState::Windup)
    {
        if (camp.timer == 0)
        {
            camp.state = GuardState::Strike;
            camp.timer = .22f;
            camp.struck = false;
        }
        return;
    }
    else if (camp.state == GuardState::Strike)
    {
        Point old = camp.guard;
        camp.guard = MoveCombatActor(camp.guard, camp.aim, dt * 3, true);
        camp.gait += NpcWalking::ScreenDistance(camp.guard.x - old.x, camp.guard.y - old.y);
        if (!camp.struck)
        {
            camp.struck = true;
            Point delta = {player.x - camp.guard.x, player.y - camp.guard.y};
            float range = Distance(player, camp.guard);
            if (range < 2.4f && delta.x * camp.aim.x + delta.y * camp.aim.y > range * .45f &&
                CombatClearLine(camp.guard, player) && immunity <= 0)
            {
                int damage = std::max(1, 22 - progress.Defense());
                health = std::max(0, health - damage);
                immunity = .5f;
                ShowPopup(player, "-" + std::to_string(damage), {1, .35f, .25f});
                if (health == 0)
                {
                    hitPending = false;
                    ClearInput();
                }
            }
        }
        if (camp.timer == 0)
        {
            camp.state = GuardState::Recovering;
            camp.timer = .95f;
        }
        return;
    }
    else if (camp.state == GuardState::Recovering)
    {
        if (camp.timer == 0)
        {
            camp.state = GuardState::Guarding;
            camp.timer = .3f;
        }
        return;
    }
    else if (distance < 12)
    {
        // Limited turn speed permits flanking; windup commits to its direction.
        float angle = std::atan2(camp.aim.y, camp.aim.x);
        float desired = std::atan2(player.y - camp.guard.y, player.x - camp.guard.x);
        float delta = desired - angle;
        while (delta > 3.14159265f)
        {
            delta -= 6.2831853f;
        }
        while (delta < -3.14159265f)
        {
            delta += 6.2831853f;
        }
        angle += std::max(-dt * 1.8f, std::min(dt * 1.8f, delta));
        camp.aim = {std::cos(angle), std::sin(angle)};
        if (distance < 2.8f && camp.timer == 0 && std::cos(desired - angle) > .7f &&
            CombatClearLine(camp.guard, player))
        {
            camp.state = GuardState::Windup;
            camp.timer = .6f;
            camp.attackAge = 0;
            camp.route.clear();
            return;
        }
    }
    Point goal = camp.state == GuardState::Returning ? camp.site : player;
    if (camp.state == GuardState::Guarding && (distance > 12 || distance < 2.5f))
    {
        return;
    }
    if (camp.pathTimer <= 0)
    {
        camp.route = map.FindPath(camp.guard, goal);
        camp.routeStep = 0;
        camp.pathTimer = .8f;
    }
    if (camp.routeStep < camp.route.size())
    {
        Point target = camp.route[camp.routeStep];
        Point old = camp.guard;
        float remaining = Distance(old, target);
        Point direction = Normalize({target.x - old.x, target.y - old.y});
        camp.guard = MoveCombatActor(
            old, direction, std::min(remaining, NpcWalking::Step(direction.x, direction.y, dt)), true);
        camp.walking = Distance(old, camp.guard) > .001f;
        camp.walkDiagonal =
            camp.walking ? Renderer::WalkingDiagonal({camp.guard.x - old.x, camp.guard.y - old.y}) : -1;
        if (camp.walking)
            camp.moveFacing = Renderer::WalkingFacing({camp.guard.x - old.x, camp.guard.y - old.y});
        camp.gait += NpcWalking::ScreenDistance(camp.guard.x - old.x, camp.guard.y - old.y);
        if (Distance(camp.guard, target) < .15f)
        {
            ++camp.routeStep;
        }
    }
}

bool LevelOne::InteractWarriorCamp()
{
    if (!warriorCamp.placed || !progress.warriorCampCleared || progress.ownsSpear ||
        Distance(player, warriorCamp.site) > 2.4f || !map.ClearLine(player, warriorCamp.site))
    {
        return false;
    }
    progress.ownsSpear = true;
    progress.collected = std::min(999999, progress.collected + 1);
    journal.push_back("전사 야영지에서 양손창을 얻었다. 2 키 또는 I 가방에서 장착할 수 있다.");
    Notice("양손창 획득! 2 키로 장착하세요. 검보다 길고 좁은 범위를 찌릅니다.");
    Save();
    return true;
}
