#include "stdafx.h"
#include "LevelOne.h"
#include "LeaderSettings.h"
#include "../Resource/Baked/LeaderLayout.h"
#include <algorithm>
#include <cmath>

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
        const auto& box = LeaderResources::Body;
        return std::fabs(c * dx - s * dy - box.x) < box.hx + .22f &&
               std::fabs(s * dx + c * dy - box.y) < box.hy + .22f;
    }
}

void LevelOne::BeginBanditLeader()
{
    banditLeader = BanditLeader{};
    if (!fortress.connected || !map.CanOccupy(fortress.arena))
        return;
    auto& actor = banditLeader.actor;
    actor.position = actor.home = actor.returnPoint = actor.leashCenter = fortress.arena;
    actor.health = LeaderSettings::Health;
    actor.facing = 0;
    actor.cooldown = 1;
    banditLeader.placed = true;
}

bool LevelOne::LeaderCanOccupy(Point point, bool ignoreActors) const
{
    return ignoreActors || !banditLeader.placed || banditLeader.actor.health <= 0 ||
           !BodyContains(point, banditLeader.actor.position, banditLeader.actor.facing);
}

bool LevelOne::LeaderThreatNear(Point point) const
{
    return banditLeader.placed && banditLeader.actor.health > 0 &&
           Distance(point, banditLeader.actor.position) < LeaderSettings::NoticeRange &&
           CombatClearLine(point, banditLeader.actor.position);
}

void LevelOne::MoveBanditLeader(Point goal, float speed, float dt)
{
    auto& actor = banditLeader.actor;
    Point oldPosition = actor.position;
    actor.repath -= dt;
    Point target = goal;
    if (!map.ClearLine(actor.position, goal))
    {
        if (actor.repath <= 0)
        {
            actor.route = map.FindPath(actor.position, goal);
            actor.step = 0;
            actor.repath = .6f;
        }
        while (actor.step < actor.route.size() && Distance(actor.position, actor.route[actor.step]) < .15f)
            ++actor.step;
        if (actor.step >= actor.route.size())
            return;
        target = actor.route[actor.step];
    }
    Point direction = Normalize({target.x - actor.position.x, target.y - actor.position.y});
    float remaining = std::min(actor.clip == 1 ? NpcWalking::Step(direction.x, direction.y, dt) : speed * dt,
        Distance(actor.position, target));
    while (remaining > .0001f)
    {
        float step = std::min(.12f, remaining);
        Point next = {actor.position.x + direction.x * step, actor.position.y + direction.y * step};
        if (std::fabs(next.x - actor.home.x) > LeaderSettings::HalfWidth ||
            std::fabs(next.y - actor.home.y) > LeaderSettings::HalfDepth || !CanMoveActor(next, true) ||
            !BanditCanOccupy(next, false) || (health > 0 && Distance(next, player) < .7f))
            break;
        actor.position = next;
        actor.gait += NpcWalking::ScreenDistance(direction.x * step, direction.y * step);
        actor.facing = BanditFacing(direction);
        remaining -= step;
    }
    actor.walking = Distance(oldPosition, actor.position) > .001f;
    actor.walkDiagonal =
        actor.walking
            ? Renderer::WalkingDiagonal({actor.position.x - oldPosition.x, actor.position.y - oldPosition.y})
            : -1;
}

void LevelOne::DiscoverBanditLeader()
{
    if (banditLeader.encountered || !banditLeader.placed || bearCave.inside || health <= 0)
        return;
    banditLeader.encountered = true;
    fortress.discovered = true;
    journal.push_back("폐허 산성: 큰 검을 든 산적 대장을 직접 확인했다. 성문으로 물러날 수 있다.");
    Notice("산적 대장 · 준비 동작을 보고 회피 · 회복 중 반격");
}

void LevelOne::UpdateBanditLeader(float dt)
{
    if (!banditLeader.placed || bearCave.inside)
        return;
    auto& leader = banditLeader;
    auto& actor = leader.actor;
    actor.age += dt;
    actor.walking = false;
    actor.walkDiagonal = -1;
    actor.flash = std::max(0.f, actor.flash - dt);
    actor.cooldown = std::max(0.f, actor.cooldown - dt);
    if (actor.health <= 0)
        return;
    bool territory = health > 0 && !PlayerOnLookout() &&
                     std::fabs(player.x - actor.home.x) < LeaderSettings::HalfWidth &&
                     std::fabs(player.y - actor.home.y) < LeaderSettings::HalfDepth;
    if (!territory || actor.state == BanditState::Return)
    {
        if (Distance(actor.position, actor.home) > .25f)
        {
            if (actor.state != BanditState::Return)
                SetBanditState(actor, BanditState::Return, 1);
            MoveBanditLeader(actor.home, LeaderResources::Clips[1].speed, dt);
        }
        else
        {
            if (actor.state != BanditState::Idle)
            {
                // 후퇴로 전투가 끊기면 재도전할 수 있도록 초기 상태로 복귀함.
                actor.position = actor.home;
                actor.health = LeaderSettings::Health;
                actor.cooldown = 1;
                leader.sequence = 0;
                SetBanditState(actor, BanditState::Idle, 0);
            }
        }
        return;
    }
    float distance = Distance(actor.position, player);
    if (actor.state == BanditState::Idle)
    {
        if (distance < LeaderSettings::NoticeRange && CombatClearLine(actor.position, player))
        {
            actor.facing = BanditFacing({player.x - actor.position.x, player.y - actor.position.y});
            SetBanditState(actor, BanditState::Alert, 3);
            DiscoverBanditLeader();
        }
        return;
    }
    if (actor.state == BanditState::Alert || actor.state == BanditState::Hit)
    {
        if (actor.age >= LeaderResources::Clips[actor.clip].seconds)
            SetBanditState(actor, BanditState::Chase, 2);
        return;
    }
    int prepare = leader.attack == 0 ? 6 : 9;
    int strike = prepare + 1, recover = prepare + 2;
    if (actor.state == BanditState::Prepare)
    {
        if (actor.age >= LeaderResources::Clips[prepare].seconds)
        {
            SetBanditState(actor, BanditState::Strike, strike);
            actor.attackHit = false;
        }
        return;
    }
    if (actor.state == BanditState::Strike)
    {
        float from = std::max(
            actor.age - dt, leader.attack == 0 ? LeaderResources::SlashOpen : LeaderResources::SlamOpen);
        float to = std::min(
            actor.age, leader.attack == 0 ? LeaderResources::SlashClose : LeaderResources::SlamClose);
        const auto* blades = leader.attack == 0 ? LeaderResources::Slash : LeaderResources::Slam;
        int last = leader.attack == 0 ? 15 : 18;
        bool contact = false;
        if (!actor.attackHit && health > 0 && to >= from && CombatClearLine(actor.position, player))
        {
            int steps = std::max(1, static_cast<int>(std::ceil((to - from) * 120)));
            for (int i = 0; i <= steps && !contact; ++i)
            {
                float frame = (from + (to - from) * i / steps) * 30;
                int a = std::clamp(static_cast<int>(frame), 0, last), b = std::min(a + 1, last);
                float mix = std::clamp(frame - a, 0.f, 1.f);
                const auto& left = blades[a];
                const auto& right = blades[b];
                Point start =
                    Turn({left.ax + (right.ax - left.ax) * mix, left.ay + (right.ay - left.ay) * mix},
                        actor.facing);
                Point end = Turn({left.bx + (right.bx - left.bx) * mix, left.by + (right.by - left.by) * mix},
                    actor.facing);
                start = {start.x + actor.position.x, start.y + actor.position.y};
                end = {end.x + actor.position.x, end.y + actor.position.y};
                contact = SegmentDistance(player, start, end) < LeaderSettings::BladeRadius;
            }
        }
        if (contact)
        {
            actor.attackHit = true;
            if (immunity <= 0 && dodgeTime <= 0)
            {
                int base = leader.attack == 0 ? LeaderSettings::SlashDamage : LeaderSettings::SlamDamage;
                int damage = std::max(1, base - progress.Defense());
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
        if (actor.age >= LeaderResources::Clips[strike].seconds)
            SetBanditState(actor, BanditState::Recover, recover);
        return;
    }
    if (actor.state == BanditState::Recover)
    {
        if (actor.age >= LeaderResources::Clips[recover].seconds)
        {
            SetBanditState(actor, BanditState::Chase, 2);
            actor.cooldown = LeaderSettings::Cooldown;
        }
        return;
    }
    if (distance < LeaderSettings::AttackDistance && actor.cooldown <= 0 &&
        CombatClearLine(actor.position, player))
    {
        // 베기 두 번 뒤 내려찍기. 준비부터 회복까지 위치와 방향을 고정함.
        leader.attack = leader.sequence++ % 3 == 2 ? 1 : 0;
        actor.facing = BanditFacing({player.x - actor.position.x, player.y - actor.position.y});
        SetBanditState(actor, BanditState::Prepare, leader.attack == 0 ? 6 : 9);
    }
    else
        MoveBanditLeader(player, LeaderResources::Clips[2].speed, dt);
}

void LevelOne::HurtBanditLeader()
{
    if (!banditLeader.placed || bearCave.inside)
        return;
    auto& actor = banditLeader.actor;
    if (actor.health <= 0 || !CombatClearLine(player, actor.position))
        return;
    Point toward = Normalize({player.x - actor.position.x, player.y - actor.position.y});
    Point edge = {actor.position.x + toward.x * .3f, actor.position.y + toward.y * .3f};
    if (!WeaponHits(actor.position) && !WeaponHits(edge))
        return;
    DiscoverBanditLeader();
    int damage = std::max(1, progress.Attack() - LeaderSettings::Armor);
    if (actor.state == BanditState::Recover)
        damage += damage / 2;
    actor.health = std::max(0, actor.health - damage);
    actor.flash = .18f;
    ShowPopup(actor.position, std::to_string(damage), {1, .85f, .6f});
    if (actor.health <= 0)
    {
        banditLeader.defeated = true;
        RewardBanditLeader();
        SetBanditState(actor, BanditState::Dead, 5);
        journal.push_back("폐허 산성: 산적 대장을 쓰러뜨렸다. 이번 탐험에서는 다시 나타나지 않는다.");
        Notice("산적 대장 처치 · 안쪽 벽 근처 보관함을 회수할 수 있습니다.");
        Save();
        return;
    }
    // 준비·타격·회복을 매번 끊어 무한 경직시키지 않음. 회복 중 추가 피해는 유지함.
    if (actor.state != BanditState::Prepare && actor.state != BanditState::Strike &&
        actor.state != BanditState::Recover && actor.state != BanditState::Hit)
        SetBanditState(actor, BanditState::Hit, 4);
}

void LevelOne::DrawBanditLeader(Renderer& r)
{
    if (!banditLeader.placed)
        return;
    const auto& actor = banditLeader.actor;
    Point p = Project(actor.position);
    r.LeaderCharacter(
        p, actor.facing, actor.clip, actor.age, actor.gait, actor.flash, actor.walkDiagonal, actor.walking);
    if (actor.health <= 0 || Distance(player, actor.position) > 14)
        return;
    r.Text(p.x - 34, p.y - 100, "산적 대장", {1, .7f, .35f}, 1.f);
    if (actor.state == BanditState::Prepare)
        r.Text(p.x - 45,
            p.y - 122,
            banditLeader.attack == 0 ? "베기 준비!" : "내려찍기 준비!",
            {1, .4f, .2f},
            .9f);
    else if (actor.state == BanditState::Recover)
        r.Text(p.x - 36, p.y - 122, "반격할 빈틈", {.6f, 1, .6f}, .9f);
    r.Rect(p.x - 35, p.y - 73, 70, 5, {.12f, .12f, .12f});
    r.Rect(p.x - 35, p.y - 73, 70.f * actor.health / LeaderSettings::Health, 5, {.85f, .22f, .16f});
}
