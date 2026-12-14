#include "stdafx.h"
#include "LevelOne.h"
#include "BanditSettings.h"
#include "../Resource/Baked/BanditCampLayout.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    constexpr float Angles[] = {.7853981634f, -.7853981634f, 2.35619449f, 3.926990817f};

    int BanditFacing(Point direction)
    {
        float x = direction.x - direction.y, y = direction.x + direction.y;
        return std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
    }

    Point Turn(Point point, int facing)
    {
        float c = std::cos(Angles[facing]), s = std::sin(Angles[facing]);
        return {c * point.x + s * point.y, -s * point.x + c * point.y};
    }

    float SegmentDistance(Point p, Point a, Point b)
    {
        float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
        float t = length > 1e-8f ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length, 0.f, 1.f) : 0;
        float x = p.x - a.x - dx * t, y = p.y - a.y - dy * t;
        return std::sqrt(x * x + y * y);
    }

    bool BodyContains(Point p, Point origin, int facing)
    {
        float c = std::cos(Angles[facing]), s = std::sin(Angles[facing]);
        float dx = p.x - origin.x, dy = p.y - origin.y;
        const auto& box = BanditCampResources::Body;
        return std::fabs(c * dx - s * dy - box.x) < box.hx + .22f &&
               std::fabs(s * dx + c * dy - box.y) < box.hy + .22f;
    }
}

void LevelOne::BeginBanditCamp()
{
    banditCamp = BanditCamp{};
    if (!northwestRegion.placed || !northwestRegion.outpostReady)
        return;
    auto& camp = banditCamp;
    camp.origin = northwestRegion.sites[1];
    for (int asset = 0; asset < 6; ++asset)
    {
        auto offset = BanditCampResources::Offsets[asset];
        Point position = {camp.origin.x + offset.x, camp.origin.y + offset.y};
        camp.props.push_back({position, asset, 0});
        auto span = BanditCampResources::Spans[asset];
        for (unsigned i = 0; i < span.count; ++i)
        {
            auto box = BanditCampResources::Collisions[span.first + i];
            map.PlaceStaticObstacle({position.x + box.x, position.y + box.y}, {box.hx, box.hy}, box.angle);
        }
    }
    auto world = [&](BanditCampResources::Point p)
    {
        return Point{camp.origin.x + p.x, camp.origin.y + p.y};
    };
    camp.entrance = world(BanditCampResources::Entrance_South);
    camp.exit = world(BanditCampResources::Exit_Inside);
    if (!map.CanOccupy(camp.entrance) || !map.CanOccupy(camp.exit) || northwestRegion.paths.size() < 3 ||
        northwestRegion.paths[0].empty())
        return;
    auto approach = map.FindPath(northwestRegion.paths[0].back(), camp.entrance);
    auto passage = map.FindPath(camp.entrance, camp.exit);
    auto onward = map.FindPath(camp.exit, northwestRegion.sites[2]);
    if (approach.empty() || passage.empty() || onward.empty())
        return;
    approach.insert(approach.end(), passage.begin() + 1, passage.end());
    northwestRegion.paths[1] = std::move(approach);
    northwestRegion.paths[2] = std::move(onward);
    camp.placed = true;
    Point waiting = world(BanditCampResources::Bandit_Wait);
    Point returning = world(BanditCampResources::Bandit_Return);
    for (int i = 0; i < BanditSettings::Count; ++i)
    {
        Point offset = i == 0 ? Point{0, 0} : Point{i % 2 == 1 ? -1.8f : 1.8f, 3.5f + 3.f * ((i - 1) / 2)};
        Point desired = {waiting.x + offset.x, waiting.y + offset.y};
        for (int cell : map.NearbyOpenCells(desired, 2.5f))
        {
            Point position = map.Center(cell);
            if (!map.CanOccupy(position) || !BanditCanOccupy(position, false))
                continue;
            bool free = true;
            for (const auto& actor : camp.actors)
                free = free && Distance(position, actor.position) > 1.3f;
            if (!free)
                continue;
            BanditActor actor;
            actor.position = actor.home = position;
            actor.leashCenter = camp.origin;
            Point back = {returning.x + offset.x, returning.y + offset.y};
            actor.returnPoint = map.CanOccupy(back) ? back : position;
            actor.health = BanditSettings::Health;
            actor.facing = i % 2;
            actor.cooldown = 1;
            camp.actors.push_back(std::move(actor));
            break;
        }
    }
}

bool LevelOne::BanditCanOccupy(Point point, bool ignoreActors) const
{
    if (ignoreActors || !banditCamp.placed)
        return true;
    for (const auto& actor : banditCamp.actors)
        if (actor.health > 0 && BodyContains(point, actor.position, actor.facing))
            return false;
    return true;
}

bool LevelOne::BanditThreatNear(Point point) const
{
    if (LeaderThreatNear(point))
        return true;
    for (const auto& actor : banditCamp.actors)
        if (actor.health > 0 && Distance(point, actor.position) < 10 && map.ClearLine(point, actor.position))
            return true;
    return false;
}

void LevelOne::SetBanditState(BanditActor& actor, BanditState state, int clip)
{
    actor.state = state;
    actor.clip = clip;
    actor.age = 0;
    actor.route.clear();
    actor.step = 0;
    actor.repath = 0;
}

void LevelOne::MoveBandit(BanditActor& actor, Point goal, float speed, float dt)
{
    Point oldPosition = actor.position;
    Point target = goal;
    actor.repath -= dt;
    if (!map.ClearLine(actor.position, goal))
    {
        if (actor.repath <= 0)
        {
            actor.route = map.FindPath(actor.position, goal);
            actor.step = 0;
            actor.repath = .8f;
        }
        while (actor.step < actor.route.size() && Distance(actor.position, actor.route[actor.step]) < .15f)
            ++actor.step;
        if (actor.step < actor.route.size())
            target = actor.route[actor.step];
    }
    Point direction = Normalize({target.x - actor.position.x, target.y - actor.position.y});
    float remaining = std::min(actor.clip == 1 ? NpcWalking::Step(direction.x, direction.y, dt) : speed * dt,
        Distance(actor.position, target));
    while (remaining > .0001f)
    {
        float step = std::min(.12f, remaining);
        Point next = {actor.position.x + direction.x * step, actor.position.y + direction.y * step};
        if (!CanMoveActor(next, true) ||
            (actor.state != BanditState::Patrol &&
                Distance(next, actor.leashCenter) > BanditSettings::Territory + 2) ||
            (health > 0 && Distance(next, player) < .65f))
            break;
        bool free = true;
        for (const auto& other : banditCamp.actors)
            if (&other != &actor && other.health > 0 &&
                Distance(next, other.position) < BanditSettings::Separation)
                free = false;
        if (!free)
        {
            // 마주 오는 순찰이나 동료를 만나면 옆으로 한 걸음 비켜서 교착을 줄임.
            for (float sign : {-1.f, 1.f})
            {
                Point side = {actor.position.x - direction.y * step * sign,
                    actor.position.y + direction.x * step * sign};
                if (!CanMoveActor(side, true) || (health > 0 && Distance(side, player) < .65f) ||
                    (actor.state != BanditState::Patrol &&
                        Distance(side, actor.leashCenter) > BanditSettings::Territory + 2))
                    continue;
                bool open = true;
                for (const auto& other : banditCamp.actors)
                    if (&other != &actor && other.health > 0 &&
                        Distance(side, other.position) < BanditSettings::Separation)
                        open = false;
                if (open)
                {
                    next = side;
                    free = true;
                    break;
                }
            }
            if (!free)
                break;
        }
        Point movement = {next.x - actor.position.x, next.y - actor.position.y};
        actor.position = next;
        actor.gait += NpcWalking::ScreenDistance(movement.x, movement.y);
        remaining -= step;
        actor.facing = BanditFacing(movement);
    }
    actor.walking = Distance(oldPosition, actor.position) > .001f;
    actor.walkDiagonal =
        actor.walking
            ? Renderer::WalkingDiagonal({actor.position.x - oldPosition.x, actor.position.y - oldPosition.y})
            : -1;
}

void LevelOne::UpdateBanditCamp(float dt)
{
    auto& camp = banditCamp;
    if (!camp.placed || bearCave.inside)
        return;
    UpdateBanditRoutes();
    if (health > 0 && !camp.discovered && Distance(player, camp.entrance) < 17 &&
        map.ClearLine(player, camp.entrance))
    {
        camp.discovered = true;
        journal.push_back("북서 야영지: 낡은 천막과 취사도구, 보급품이 놓인 야영지를 발견했다.");
        Notice("산적 야영지 발견 · 경계 동작을 보고 접근하거나 물러날 수 있습니다.");
    }
    for (auto& actor : camp.actors)
    {
        actor.age += dt;
        actor.walking = false;
        actor.walkDiagonal = -1;
        actor.cooldown = std::max(0.f, actor.cooldown - dt);
        actor.flash = std::max(0.f, actor.flash - dt);
        if (actor.health <= 0)
        {
            actor.respawn -= dt;
            if (!NorthwestTradeCleared() && actor.respawn <= 0 && Distance(player, camp.origin) > 32 &&
                Distance(player, actor.home) > 28 && map.CanOccupy(actor.home) &&
                BanditCanOccupy(actor.home, false))
            {
                actor.position = actor.home;
                actor.health = BanditSettings::Health;
                actor.cooldown = 1;
                if (actor.patrol)
                {
                    actor.patrolStop = actor.patrolHomeStop;
                    actor.patrolDirection = actor.patrolHomeStop == 0 ? 1 : -1;
                    actor.patrolWait = BanditSettings::PatrolPause;
                    actor.leashCenter = actor.returnPoint = actor.home;
                }
                SetBanditState(actor, BanditState::Idle, 0);
            }
            continue;
        }
        bool passivePatrol =
            actor.patrol && (actor.state == BanditState::Idle || actor.state == BanditState::Patrol);
        if (passivePatrol)
            actor.leashCenter = actor.returnPoint = actor.position;
        bool territory =
            passivePatrol || (health > 0 && !PlayerOnLookout() && map.VillageAt(player) < 0 &&
                                 Distance(player, actor.leashCenter) < BanditSettings::Territory &&
                                 Distance(actor.position, actor.leashCenter) < BanditSettings::Territory + 1);
        if (!territory || actor.state == BanditState::Return)
        {
            if (Distance(actor.position, actor.returnPoint) > .4f)
            {
                if (actor.state != BanditState::Return)
                    SetBanditState(actor, BanditState::Return, 1);
                MoveBandit(actor, actor.returnPoint, BanditCampResources::Clips[1].speed, dt);
            }
            else if (actor.state != BanditState::Idle)
            {
                SetBanditState(actor, BanditState::Idle, 0);
                if (actor.patrol)
                    actor.patrolWait = BanditSettings::PatrolPause;
            }
            continue;
        }
        float distance = Distance(actor.position, player);
        if (actor.state == BanditState::Patrol)
        {
            if (distance < BanditSettings::NoticeRange && !PlayerOnLookout() && map.VillageAt(player) < 0 &&
                health > 0 && CombatClearLine(actor.position, player))
            {
                actor.facing = BanditFacing({player.x - actor.position.x, player.y - actor.position.y});
                SetBanditState(actor, BanditState::Alert, 3);
            }
            else if (!camp.patrolStops.empty())
            {
                Point goal = camp.patrolStops[actor.patrolStop];
                if (Distance(actor.position, goal) < .45f)
                {
                    bool endpoint = actor.patrolStop == 0 ||
                                    actor.patrolStop == static_cast<int>(camp.patrolStops.size()) - 1;
                    if (actor.patrolStop == 0)
                        actor.patrolDirection = 1;
                    else if (actor.patrolStop == static_cast<int>(camp.patrolStops.size()) - 1)
                        actor.patrolDirection = -1;
                    actor.patrolStop += actor.patrolDirection;
                    actor.patrolWait =
                        endpoint ? BanditSettings::PatrolPause : BanditSettings::PatrolShortPause;
                    SetBanditState(actor, BanditState::Idle, 0);
                }
                else
                    MoveBandit(actor, goal, BanditCampResources::Clips[1].speed, dt);
            }
            continue;
        }
        if (actor.state == BanditState::Idle)
        {
            if (distance < BanditSettings::NoticeRange && !PlayerOnLookout() && map.VillageAt(player) < 0 &&
                health > 0 && CombatClearLine(actor.position, player))
            {
                actor.facing = BanditFacing({player.x - actor.position.x, player.y - actor.position.y});
                SetBanditState(actor, BanditState::Alert, 3);
            }
            else if (actor.patrol && !camp.patrolStops.empty())
            {
                actor.patrolWait = std::max(0.f, actor.patrolWait - dt);
                if (actor.patrolWait <= 0)
                    SetBanditState(actor, BanditState::Patrol, 1);
            }
            continue;
        }
        if (actor.state == BanditState::Alert || actor.state == BanditState::Hit)
        {
            if (actor.age >= BanditCampResources::Clips[actor.clip].seconds)
                SetBanditState(actor, BanditState::Chase, 2);
            continue;
        }
        if (actor.state == BanditState::Prepare)
        {
            if (actor.age >= BanditCampResources::Clips[4].seconds)
            {
                SetBanditState(actor, BanditState::Strike, 5);
                actor.attackHit = false;
            }
            continue;
        }
        if (actor.state == BanditState::Strike)
        {
            float from = std::max(actor.age - dt, BanditCampResources::HitOpen);
            float to = std::min(actor.age, BanditCampResources::HitClose);
            bool contact = false;
            if (!actor.attackHit && to >= from && CombatClearLine(actor.position, player))
            {
                int steps = std::max(1, static_cast<int>(std::ceil((to - from) * 120)));
                for (int i = 0; i <= steps && !contact; ++i)
                {
                    float frame = (from + (to - from) * i / steps) * 30;
                    int a = std::clamp(static_cast<int>(frame), 0, 12), b = std::min(a + 1, 12);
                    float mix = frame - a;
                    auto left = BanditCampResources::Blades[a], right = BanditCampResources::Blades[b];
                    Point start =
                        Turn({left.ax + (right.ax - left.ax) * mix, left.ay + (right.ay - left.ay) * mix},
                            actor.facing);
                    Point end =
                        Turn({left.bx + (right.bx - left.bx) * mix, left.by + (right.by - left.by) * mix},
                            actor.facing);
                    start = {start.x + actor.position.x, start.y + actor.position.y};
                    end = {end.x + actor.position.x, end.y + actor.position.y};
                    contact = SegmentDistance(player, start, end) < BanditSettings::BladeRadius;
                }
            }
            if (contact)
            {
                actor.attackHit = true;
                if (immunity <= 0 && dodgeTime <= 0)
                {
                    int damage = std::max(1, BanditSettings::Damage - progress.Defense());
                    health = std::max(0, health - damage);
                    immunity = .6f;
                    ShowPopup(player, "-" + std::to_string(damage), {1, .3f, .2f});
                    if (health <= 0)
                    {
                        hitPending = false;
                        ClearInput();
                        Save();
                        return;
                    }
                }
            }
            if (actor.age >= BanditCampResources::Clips[5].seconds)
                SetBanditState(actor, BanditState::Recover, 6);
            continue;
        }
        if (actor.state == BanditState::Recover)
        {
            if (actor.age >= BanditCampResources::Clips[6].seconds)
            {
                SetBanditState(actor, BanditState::Chase, 2);
                actor.cooldown = .5f;
            }
            continue;
        }
        if (distance < BanditSettings::AttackDistance && actor.cooldown == 0 &&
            CombatClearLine(actor.position, player))
        {
            actor.facing = BanditFacing({player.x - actor.position.x, player.y - actor.position.y});
            SetBanditState(actor, BanditState::Prepare, 4);
        }
        else
            MoveBandit(actor, player, BanditCampResources::Clips[2].speed, dt);
    }
}

void LevelOne::HurtBandits()
{
    if (!banditCamp.placed || bearCave.inside)
        return;
    for (auto& actor : banditCamp.actors)
    {
        if (actor.health <= 0 || !CombatClearLine(player, actor.position))
            continue;
        Point toward = Normalize({player.x - actor.position.x, player.y - actor.position.y});
        Point edge = {actor.position.x + toward.x * .25f, actor.position.y + toward.y * .25f};
        if (!WeaponHits(actor.position) && !WeaponHits(edge))
            continue;
        int damage = std::max(1, progress.Attack() - 2);
        if (actor.state == BanditState::Recover)
            damage += damage / 2;
        actor.health -= damage;
        actor.flash = .18f;
        ShowPopup(actor.position, std::to_string(damage), {1, .85f, .6f});
        if (actor.patrol && (actor.state == BanditState::Idle || actor.state == BanditState::Patrol))
            actor.leashCenter = actor.returnPoint = actor.position;
        if (actor.health > 0)
            SetBanditState(actor, BanditState::Hit, 7);
        else
        {
            actor.health = 0;
            actor.respawn = BanditSettings::RespawnSeconds;
            SetBanditState(actor, BanditState::Dead, 8);
            int previous = progress.MaxHealth();
            progress.AddExperience(BanditSettings::Experience);
            health += progress.MaxHealth() - previous;
            progress.kills = std::min(999999, progress.kills + 1);
            progress.salvage = std::min(999, progress.salvage + BanditSettings::Salvage);
            ShowPopup(actor.position,
                "+" + std::to_string(BanditSettings::Experience) + " 경험치 · 고철 +1",
                {.95f, .75f, .3f});
            Save();
        }
    }
}

void LevelOne::DrawBanditCamp(Renderer& r, int index)
{
    if (index < 6)
    {
        if (index < 0 || index >= static_cast<int>(banditCamp.props.size()))
            return;
        const auto& prop = banditCamp.props[index];
        r.BanditProp(Project(prop.position), prop.asset);
        if (prop.asset == 1)
            r.Flame(Project(prop.position), .4f);
        return;
    }
    index -= 6;
    if (index >= static_cast<int>(banditCamp.actors.size()))
        return;
    const auto& actor = banditCamp.actors[index];
    Point p = Project(actor.position);
    r.BanditCharacter(
        p, actor.facing, actor.clip, actor.age, actor.gait, actor.flash, actor.walkDiagonal, actor.walking);
    if (actor.health > 0 && Distance(player, actor.position) < 12)
    {
        r.Text(p.x - 24, p.y - 86, "산적", {.9f, .75f, .65f}, 1.f);
        if (actor.state == BanditState::Alert)
            r.Text(p.x - 32, p.y - 108, "경계 중", {1, .7f, .3f}, .9f);
        else if (actor.state == BanditState::Prepare)
            r.Text(p.x - 40, p.y - 108, "공격 준비!", {1, .45f, .2f}, .9f);
        else if (actor.state == BanditState::Recover)
            r.Text(p.x - 32, p.y - 108, "공격 후 빈틈", {.6f, 1, .6f}, .9f);
        r.Rect(p.x - 22, p.y - 61, 44, 4, {.12f, .12f, .12f});
        r.Rect(p.x - 22, p.y - 61, 44.f * actor.health / BanditSettings::Health, 4, {.8f, .25f, .2f});
    }
}
