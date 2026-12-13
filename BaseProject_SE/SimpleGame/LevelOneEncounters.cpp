#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <cmath>

bool LevelOne::CanMoveActor(Point position, bool ignoreGuard) const
{
    if (bearCave.inside)
        return CaveCanOccupy(position, !ignoreGuard);
    return LeaderCanOccupy(position, ignoreGuard) && BanditCanOccupy(position, ignoreGuard) && WildlifeCanOccupy(position, ignoreGuard) &&
           map.CanOccupy(position) && CheckpointCanOccupy(position, ignoreGuard) &&
           CommunityCanOccupy(position, ignoreGuard) && SurveyCanOccupy(position, ignoreGuard) &&
           (!landmarks[0].placed || Distance(position, landmarks[0].position) > .9f) &&
           (caravan.stage == CaravanStage::Absent || Distance(position, caravan.cart) > 1.f) &&
           (ignoreGuard || !warriorCamp.placed || warriorCamp.health <= 0 ||
               Distance(position, warriorCamp.guard) > .6f);
}

bool LevelOne::CombatClearLine(Point from, Point to) const
{
    if (bearCave.inside)
        return CaveClearLine(from, to);
    if (!map.ClearLine(from, to))
    {
        return false;
    }
    if (caravan.stage == CaravanStage::Absent)
    {
        return true;
    }
    Point delta = {to.x - from.x, to.y - from.y};
    float lengthSquared = delta.x * delta.x + delta.y * delta.y;
    float fraction =
        lengthSquared > .00001f
            ? std::max(0.f,
                  std::min(1.f,
                      ((caravan.cart.x - from.x) * delta.x + (caravan.cart.y - from.y) * delta.y) /
                          lengthSquared))
            : 0;
    return Distance({from.x + delta.x * fraction, from.y + delta.y * fraction}, caravan.cart) > 1.f;
}

Point LevelOne::MoveCombatActor(Point position, Point direction, float distance, bool ignoreGuard) const
{
    // Substeps prevent a dodge or charge from passing through a thin obstacle.
    while (distance > .0001f)
    {
        float step = std::min(distance, .12f);
        Point next = {position.x + direction.x * step, position.y + direction.y * step};
        if (!CanMoveActor(next, ignoreGuard))
        {
            break;
        }
        position = next;
        distance -= step;
    }
    return position;
}

void LevelOne::StartDodge()
{
    if (health <= 0 || panel != Panel::None || dodgeCooldown > 0 || lookoutElevation > 0 ||
        lookoutDirection != 0)
    {
        return;
    }
    float sx = (keys['d'] ? 1.f : 0.f) - (keys['a'] ? 1.f : 0.f);
    float sy = (keys['s'] ? 1.f : 0.f) - (keys['w'] ? 1.f : 0.f);
    dodgeDirection = sx != 0 || sy != 0 ? Normalize({sx / 28 + sy / 15, sy / 15 - sx / 28}) : aim;
    dodgeTime = .22f;
    dodgeCooldown = 1.1f;
    immunity = std::max(immunity, .22f);
    hitPending = false;
    attackAge = progress.AttackDuration();
}

void LevelOne::BeginCaravan()
{
    caravan = CaravanEncounter{};
    auto road = map.FindPath(map.Camp(), map.Villages()[2].center);
    if (road.empty())
    {
        return;
    }
    Point desired = road[road.size() / 3];
    Point site = desired;
    float best = 1000000;
    for (int cell : map.OpenCells())
    {
        Point candidate = map.Center(cell);
        float score = Distance(candidate, desired);
        if (score >= best || map.VillageAt(candidate) >= 0 || Distance(candidate, map.Camp()) < 24)
        {
            continue;
        }
        bool clear = true;
        for (int y = -2; y <= 2; ++y)
        {
            for (int x = -2; x <= 2; ++x)
            {
                Point ground = {candidate.x + x, candidate.y + y};
                clear = clear && map.CanOccupy(ground) && map.At(map.Index(ground)) != LevelMap::Tile::Tree;
            }
        }
        if (clear)
        {
            best = score;
            site = candidate;
        }
    }
    if (best == 1000000)
    {
        return;
    }

    auto reachable = map.Distances(map.Index(site));
    std::vector<Point> occupied = {site};
    auto place = [&](Point desiredPosition)
    {
        Point selected = site;
        float score = 1000000;
        for (int cell : map.OpenCells())
        {
            Point candidate = map.Center(cell);
            float distance = Distance(candidate, desiredPosition);
            if (distance >= score || reachable[cell] < 0 || !map.CanOccupy(candidate) ||
                map.At(cell) == LevelMap::Tile::Tree)
            {
                continue;
            }
            bool free = true;
            for (Point other : occupied)
            {
                free = free && Distance(candidate, other) >= 2;
            }
            if (free)
            {
                selected = candidate;
                score = distance;
            }
        }
        occupied.push_back(selected);
        return selected;
    };

    caravan.stage = CaravanStage::Blocked;
    caravan.site = caravan.cart = site;
    Npc merchant;
    merchant.home = merchant.position = merchant.target = place({site.x + 2, site.y});
    merchant.name = "짐수레 상인 도안";
    merchant.role = "교역로 상인";
    merchant.personality = "신중·은혜를 기억함";
    merchant.goal = "짐수레를 지켜 교역마을에 도착";
    merchant.line = "늑대들이 물러나야 짐을 옮길 수 있겠소!";
    merchant.action = "짐수레 뒤에서 늑대 경계";
    merchant.reason = "늑대 무리가 교역로를 막고 있음";
    merchant.service = 0;
    merchant.village = 2;
    caravan.merchant = static_cast<int>(npcs.size());
    npcs.push_back(merchant);

    for (int i = 0; i < 3; ++i)
    {
        Enemy wolf;
        wolf.home = wolf.position = place({site.x - 5 + i * 4.f, site.y - 5});
        wolf.kind = 1;
        wolf.health = 56;
        wolf.caravanWolf = true;
        wolf.cooldown = .5f + i * .5f;
        caravan.wolves.push_back(static_cast<int>(enemies.size()));
        enemies.push_back(wolf);
    }
    // Keep ordinary regenerating beasts out of this one-off encounter.
    for (auto& enemy : enemies)
    {
        if (!enemy.caravanWolf && Distance(enemy.position, site) < 18)
        {
            if (!RespawnEnemy(enemy))
            {
                enemy.dead = true;
                enemy.respawn = .5f;
            }
        }
    }
}

void LevelOne::UpdateCaravanWolf(Enemy& enemy, float dt)
{
    float distance = Distance(enemy.position, player);
    if (distance > 14 || Distance(enemy.position, enemy.home) > 18 || Distance(player, map.Camp()) < 4)
    {
        enemy.attack = WolfAttack::Hunt;
        enemy.cooldown = std::max(enemy.cooldown, .6f);
        if (Distance(enemy.position, enemy.home) > .3f)
        {
            if (enemy.retreatRoute.empty())
            {
                enemy.retreatRoute = map.FindPath(enemy.position, enemy.home);
                enemy.retreatStep = 0;
            }
            if (enemy.retreatStep < enemy.retreatRoute.size())
            {
                Point target = enemy.retreatRoute[enemy.retreatStep];
                float remaining = Distance(enemy.position, target);
                Point old = enemy.position;
                enemy.position = MoveCombatActor(enemy.position,
                    Normalize({target.x - old.x, target.y - old.y}),
                    std::min(remaining, dt * 2.5f));
                enemy.gait += Distance(old, enemy.position);
                if (Distance(enemy.position, target) < .15f)
                {
                    ++enemy.retreatStep;
                }
            }
        }
        return;
    }
    enemy.retreatRoute.clear();
    enemy.attackTimer = std::max(0.f, enemy.attackTimer - dt);
    if (enemy.attack == WolfAttack::Windup)
    {
        if (enemy.attackTimer == 0)
        {
            enemy.attack = WolfAttack::Charge;
            enemy.attackTimer = .36f;
        }
        return;
    }
    if (enemy.attack == WolfAttack::Recovery)
    {
        if (enemy.attackTimer == 0)
        {
            enemy.attack = WolfAttack::Hunt;
            enemy.cooldown = .4f;
        }
        return;
    }
    if (enemy.attack == WolfAttack::Charge)
    {
        Point old = enemy.position;
        enemy.position = MoveCombatActor(old, enemy.chargeDirection, dt * 9.f);
        enemy.gait += Distance(old, enemy.position);
        Point travel = {enemy.position.x - old.x, enemy.position.y - old.y};
        float lengthSquared = travel.x * travel.x + travel.y * travel.y;
        float fraction =
            lengthSquared > .00001f
                ? std::max(0.f,
                      std::min(1.f,
                          ((player.x - old.x) * travel.x + (player.y - old.y) * travel.y) / lengthSquared))
                : 0;
        Point closest = {old.x + travel.x * fraction, old.y + travel.y * fraction};
        bool hit = Distance(closest, player) < .9f && CombatClearLine(enemy.position, player);
        if (hit && immunity <= 0 && health > 0)
        {
            int damage = std::max(1, (enemy.villageThreat == 4 ? 25 : 17) - progress.Defense());
            health = std::max(0, health - damage);
            immunity = .5f;
            ShowPopup(player, "-" + std::to_string(damage), {1, .35f, .25f});
            if (health == 0)
            {
                hitPending = false;
                ClearInput();
            }
        }
        if (hit || enemy.attackTimer == 0 || Distance(old, enemy.position) < dt * 9.f * .5f)
        {
            enemy.attack = WolfAttack::Recovery;
            enemy.attackTimer = .95f;
        }
        return;
    }
    if (distance < 4.3f && enemy.cooldown == 0 && CombatClearLine(enemy.position, player))
    {
        enemy.chargeDirection = Normalize({player.x - enemy.position.x, player.y - enemy.position.y});
        enemy.facing = enemy.chargeDirection.x - enemy.chargeDirection.y < 0 ? -1 : 1;
        enemy.attack = WolfAttack::Windup;
        enemy.attackTimer = .65f;
    }
    else
    {
        Point target = map.NextStep(enemy.position, player, flow);
        Point direction = Normalize({target.x - enemy.position.x, target.y - enemy.position.y});
        Point old = enemy.position;
        enemy.position = MoveCombatActor(old, direction, std::min(Distance(old, target), dt * 2.7f));
        if (Distance(old, enemy.position) < .001f &&
            (Distance(old, caravan.cart) < 2.5f ||
                (landmarks[0].placed && Distance(old, landmarks[0].position) < 2.2f)))
        {
            Point side = Normalize({direction.x - direction.y, direction.y + direction.x});
            enemy.position = MoveCombatActor(old, side, dt * 2.7f);
            if (Distance(old, enemy.position) < .001f)
            {
                side = Normalize({direction.x + direction.y, direction.y - direction.x});
                enemy.position = MoveCombatActor(old, side, dt * 2.7f);
            }
        }
        enemy.gait += Distance(old, enemy.position);
        enemy.facing = direction.x - direction.y < 0 ? -1 : 1;
    }
}

void LevelOne::UpdateCaravan(float dt)
{
    if (caravan.stage == CaravanStage::Absent)
    {
        return;
    }
    auto& merchant = npcs[caravan.merchant];
    merchant.walking = false;
    if (merchant.health <= 0)
    {
        if (caravan.stage != CaravanStage::Failed)
        {
            caravan.stage = CaravanStage::Failed;
            journal.push_back("교역로: 짐수레 상인이 사망했다. 더 이상 거래할 수 없다.");
        }
        return;
    }
    float distance = Distance(player, caravan.cart);
    if (!caravan.discovered && distance < 18 && caravan.stage == CaravanStage::Blocked)
    {
        caravan.discovered = true;
        journal.push_back("교역로에서 늑대에게 발이 묶인 짐수레 상인을 만났다. 개입하거나 지나칠 수 있다.");
        Notice("상인의 외침: 늑대들이 길을 막았소! / V 회피 · 돌진 뒤 빈틈에 공격");
    }
    if (caravan.stage == CaravanStage::Blocked)
    {
        bool cleared = true;
        for (int index : caravan.wolves)
        {
            cleared = cleared && enemies[index].dead;
        }
        if (!cleared)
        {
            return;
        }
        caravan.stage = CaravanStage::Travelling;
        caravan.route = map.FindPath(merchant.position, map.Villages()[2].center);
        caravan.routeStep = 0;
        caravan.cartRoute = map.FindPath(caravan.cart, map.Villages()[2].center);
        caravan.cartStep = 0;
        // Park short of the merchant, keeping the trader accessible on arrival.
        if (caravan.cartRoute.size() > 3)
        {
            caravan.cartRoute.resize(caravan.cartRoute.size() - 3);
        }
        merchant.action = "짐수레를 옮겨 교역마을로 출발";
        merchant.reason = "길을 막던 늑대 무리가 사라짐";
        merchant.line = "길이 열렸소. 교역마을에서 다시 만납시다.";
        if (caravan.helped && merchant.relations[-1] >= -10)
        {
            merchant.relations[-1] += 20;
            merchant.memory = "플레이어가 교역로의 늑대 무리를 물리쳐 주었다.";
            if (!progress.caravanRewarded)
            {
                journal.push_back("짐수레 구조: 상인이 교역마을로 출발했다. 약초 2개와 경험치 80을 받았다.");
                int maximum = progress.MaxHealth();
                progress.AddExperience(80);
                if (health > 0)
                {
                    health += progress.MaxHealth() - maximum;
                }
                progress.herbs = std::min(999, progress.herbs + 2);
                progress.caravanRewarded = true;
                Save();
                Notice("상인: 덕분에 살았소! 약초를 챙기시오. 교역마을에서 봅시다. / 경험치 +80 · 약초 +2");
            }
            else
            {
                Notice("상인: 다시 길을 열어 주었군. 교역마을에서 봅시다.");
            }
            NpcEvent("rescue", -1, caravan.merchant, caravan.site, "플레이어의 도움으로 짐수레 교역로 개방");
        }
        else
        {
            caravan.helped = false;
            journal.push_back("교역로의 늑대가 사라져 짐수레 상인이 출발했다.");
        }
    }
    if (caravan.stage == CaravanStage::Travelling || caravan.stage == CaravanStage::Arrived)
    {
        if (caravan.cartStep < caravan.cartRoute.size())
        {
            Point target = caravan.cartRoute[caravan.cartStep];
            float remaining = Distance(caravan.cart, target);
            Point direction = Normalize({target.x - caravan.cart.x, target.y - caravan.cart.y});
            Point next = {caravan.cart.x + direction.x * std::min(remaining, dt * 2.4f),
                caravan.cart.y + direction.y * std::min(remaining, dt * 2.4f)};
            if (map.CanOccupy(next))
            {
                caravan.cart = next;
            }
            if (Distance(caravan.cart, target) < .1f)
            {
                ++caravan.cartStep;
            }
        }
    }
    if (caravan.stage == CaravanStage::Travelling)
    {
        if (caravan.routeStep >= caravan.route.size())
        {
            if (Distance(merchant.position, map.Villages()[2].center) < 3)
            {
                caravan.stage = CaravanStage::Arrived;
                merchant.action = "교역마을에서 거래";
                merchant.reason = "짐수레 운송 완료";
                merchant.line = caravan.helped ? "길에서 도와준 분이군. 약초가 필요하면 거래합시다."
                                               : "교역마을까지 무사히 도착했소.";
                journal.push_back("짐수레 상인이 교역마을에 도착해 거래를 시작했다.");
            }
            return;
        }
        Point target = caravan.route[caravan.routeStep];
        float remaining = Distance(merchant.position, target);
        Point direction = Normalize({target.x - merchant.position.x, target.y - merchant.position.y});
        Point old = merchant.position;
        Point next = {old.x + direction.x * std::min(remaining, dt * 2.4f),
            old.y + direction.y * std::min(remaining, dt * 2.4f)};
        if (map.CanOccupy(next))
        {
            merchant.position = next;
        }
        float moved = Distance(old, merchant.position);
        merchant.walking = moved > .001f;
        merchant.gait += moved;
        merchant.knowledgeTravel += moved;
        Point actual = {merchant.position.x - old.x, merchant.position.y - old.y};
        merchant.walkDiagonal = merchant.walking ? Renderer::WalkingDiagonal(actual) : -1;
        float sx = actual.x - actual.y, sy = actual.x + actual.y;
        if (merchant.walking)
            merchant.direction = std::fabs(sx) > std::fabs(sy) ? (sx < 0 ? 1 : 2) : (sy < 0 ? 3 : 0);
        if (Distance(merchant.position, target) < .1f)
        {
            ++caravan.routeStep;
        }
    }
}
