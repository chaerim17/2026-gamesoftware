#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    uint32_t PackStoryFloat(float value)
    {
        uint32_t result;
        std::memcpy(&result, &value, sizeof(result));
        return result;
    }

    float UnpackStoryFloat(uint32_t value)
    {
        float result;
        std::memcpy(&result, &value, sizeof(result));
        return result;
    }
}

bool LevelOne::IsStoryActor(int npc) const
{
    return npc >= 0 &&
           std::find(supplyStory.actors.begin(), supplyStory.actors.end(), npc) != supplyStory.actors.end();
}

void LevelOne::RememberStory(int actor, int memory)
{
    if (actor < 0 || actor >= 3 || supplyStory.actors[actor] < 0)
    {
        return;
    }
    supplyStory.memories[actor] = memory;
    const char* memories[] = {"아직 당신과 함께 겪은 일은 없다.",
        "당신이 실제로 길을 함께 지켜 주었다.",
        "길에서 보급품을 빼앗겼다. 같은 실수를 반복하지 않겠다.",
        "당신은 호위를 약속하고 자리를 떠났다.",
        "당신에게 공격당했다. 함부로 등을 보이지 않겠다.",
        "보급품을 지켜 캠프에 전달했다.",
        "당신이 자기 물자를 나누어 주었다.",
        "함께하려던 사람이 죽었다. 계획을 바꿔야 한다.",
        "위험이 커서 출발하거나 끝까지 갈 수 없었다."};
    npcs[supplyStory.actors[actor]].personalMemory = memories[std::max(0, std::min(8, memory))];
}

void LevelOne::MarkStoryAttack(int actor, Point target)
{
    Point origin = npcs[supplyStory.actors[actor]].position;
    Point direction = Normalize({target.x - origin.x, target.y - origin.y});
    float sx = direction.x - direction.y, sy = direction.x + direction.y;
    supplyStory.attackAges[actor] = 0;
    supplyStory.attackFaces[actor] = std::fabs(sx) > std::fabs(sy) ? (sx < 0 ? 1 : 2) : (sy < 0 ? 3 : 0);
}

void LevelOne::BeginNpcStory()
{
    supplyStory = SupplyStory{};
    storySaveTimer = 0;
    selectedStoryActor = -1;
    const char* names[] = {"상인 마로", "전사 타렌", "산적 가르"};
    for (int actor = 0; actor < 3; ++actor)
    {
        for (size_t i = 0; i < npcs.size(); ++i)
        {
            if (npcs[i].name == names[actor])
            {
                supplyStory.actors[actor] = static_cast<int>(i);
                break;
            }
        }
        if (supplyStory.actors[actor] < 0)
        {
            supplyStory.phase = SupplyPhase::Failed;
            supplyStory.actors.fill(-1);
            return;
        }
    }
    auto road = map.FindPath(map.Villages()[2].center, map.Camp());
    supplyStory.ambush = road.empty() ? map.Villages()[2].center : road[road.size() / 2];
    Point desired = {supplyStory.ambush.x + 9, supplyStory.ambush.y - 9};
    supplyStory.hideout = supplyStory.ambush;
    float best = 1000000;
    for (int cell : map.OpenCells())
    {
        Point point = map.Center(cell);
        float distance = Distance(point, desired);
        if (distance < best && map.CanOccupy(point) && map.VillageAt(point) < 0)
        {
            best = distance;
            supplyStory.hideout = point;
        }
    }
    auto& bandit = npcs[supplyStory.actors[2]];
    bandit.position = bandit.target = supplyStory.hideout;
    bandit.supplies = 1;
    bandit.coins = 2;
    const auto& data = progress.npcStoryData;
    bool valid =
        data[0] == 1 && data[1] <= 6 && data[3] <= 4 && data[4] <= 30 && data[42] <= 3 && data[21] <= 4;
    for (int field : {2, 5, 43, 44, 46})
    {
        float value = UnpackStoryFloat(data[field]);
        valid = valid && std::isfinite(value) && value >= 0 && value <= 100000;
    }
    for (int field : {6, 7, 8, 9, 10, 11, 45, 47})
    {
        valid = valid && data[field] <= 1;
    }
    for (int actor = 0; actor < 3; ++actor)
    {
        int base = 12 + actor * 10;
        float x = UnpackStoryFloat(data[base + 6]), y = UnpackStoryFloat(data[base + 7]);
        valid = valid && data[base] <= 100 && data[base + 1] <= 100 && data[base + 2] <= 100000 &&
                data[base + 3] <= 200 && data[base + 4] <= 200 && data[base + 5] <= 200 &&
                data[base + 8] <= 8 && std::isfinite(x) && std::isfinite(y) && std::fabs(x) < LevelMap::Width * .5f &&
                std::fabs(y) < LevelMap::Height * .5f;
    }
    if (valid)
    {
        supplyStory.phase = static_cast<SupplyPhase>(data[1]);
        supplyStory.timer = UnpackStoryFloat(data[2]);
        supplyStory.cargo = data[3];
        supplyStory.campStock = data[4];
        supplyStory.deposit = data[21];
        supplyStory.escortDistance = UnpackStoryFloat(data[5]);
        supplyStory.promised = data[6] != 0;
        supplyStory.helped = data[7] != 0;
        supplyStory.broken = data[8] != 0;
        supplyStory.appeased = data[9] != 0;
        supplyStory.rewarded = data[10] != 0;
        supplyStory.known = data[11] != 0;
        supplyStory.banditState = data[42];
        supplyStory.banditTimer = UnpackStoryFloat(data[43]);
        supplyStory.riskWait = UnpackStoryFloat(data[44]);
        supplyStory.awayTime = UnpackStoryFloat(data[46]);
        supplyStory.delivered = data[45] != 0;
        supplyStory.reserved = data[47] != 0;
        for (int actor = 0; actor < 3; ++actor)
        {
            auto& npc = npcs[supplyStory.actors[actor]];
            int base = 12 + actor * 10;
            npc.health = data[base];
            npc.supplies = data[base + 1];
            npc.coins = data[base + 2];
            npc.relations[-1] = static_cast<int>(data[base + 3]) - 100;
            for (int other = 1; other <= 2; ++other)
            {
                npc.relations[supplyStory.actors[(actor + other) % 3]] =
                    static_cast<int>(data[base + 3 + other]) - 100;
            }
            Point position = {UnpackStoryFloat(data[base + 6]), UnpackStoryFloat(data[base + 7])};
            if (map.CanOccupy(position))
            {
                npc.position = npc.target = position;
            }
            RememberStory(actor, data[base + 8]);
        }
    }
    else
    {
        for (int actor = 0; actor < 3; ++actor)
        {
            RememberStory(actor, 0);
        }
    }
    for (int actor = 0; actor < 3; ++actor)
    {
        auto& npc = npcs[supplyStory.actors[actor]];
        npc.route.clear();
        npc.timer = 0;
        npc.targetNpc = -2;
        npc.targetEnemy = -1;
    }
    npcs[supplyStory.actors[0]].personalGoal = "보급품을 판매하고 살아서 교역마을에 돌아간다.";
    npcs[supplyStory.actors[1]].personalGoal = "피난민의 공동 보급을 확보하고 전달까지 지킨다.";
    npcs[supplyStory.actors[2]].personalGoal = "목숨을 잃지 않고 식량을 확보한다.";
}

void LevelOne::SnapshotNpcStory()
{
    if (supplyStory.actors[0] < 0 || supplyStory.actors[1] < 0 || supplyStory.actors[2] < 0)
    {
        return;
    }
    auto& data = progress.npcStoryData;
    data.fill(0);
    data[0] = 1;
    data[1] = static_cast<uint32_t>(supplyStory.phase);
    data[2] = PackStoryFloat(supplyStory.timer);
    data[3] = supplyStory.cargo;
    data[4] = supplyStory.campStock;
    data[5] = PackStoryFloat(supplyStory.escortDistance);
    data[6] = supplyStory.promised;
    data[7] = supplyStory.helped;
    data[8] = supplyStory.broken;
    data[9] = supplyStory.appeased;
    data[10] = supplyStory.rewarded;
    data[11] = supplyStory.known;
    for (int actor = 0; actor < 3; ++actor)
    {
        const auto& npc = npcs[supplyStory.actors[actor]];
        int base = 12 + actor * 10;
        data[base] = npc.health;
        data[base + 1] = npc.supplies;
        data[base + 2] = npc.coins;
        for (int other = 0; other < 3; ++other)
        {
            int id = other == 0 ? -1 : supplyStory.actors[(actor + other) % 3];
            auto relation = npc.relations.find(id);
            int value = relation == npc.relations.end() ? 0 : relation->second;
            data[base + 3 + other] = std::max(-100, std::min(100, value)) + 100;
        }
        data[base + 6] = PackStoryFloat(npc.position.x);
        data[base + 7] = PackStoryFloat(npc.position.y);
        data[base + 8] = supplyStory.memories[actor];
    }
    data[21] = supplyStory.deposit;
    data[42] = supplyStory.banditState;
    data[43] = PackStoryFloat(supplyStory.banditTimer);
    data[44] = PackStoryFloat(supplyStory.riskWait);
    data[45] = supplyStory.delivered;
    data[46] = PackStoryFloat(supplyStory.awayTime);
    data[47] = supplyStory.reserved;
}

void LevelOne::MoveStoryActor(int actor, Point target, float speed, float dt)
{
    auto& npc = npcs[supplyStory.actors[actor]];
    if (npc.health <= 0 || Distance(npc.position, target) < .4f)
    {
        return;
    }
    if (npc.timer <= 0 || npc.route.empty())
    {
        SetNpcTarget(npc, target);
        npc.timer = 1.f;
    }
    while (npc.routeIndex < npc.route.size() && Distance(npc.position, npc.route[npc.routeIndex]) < .12f)
    {
        ++npc.routeIndex;
    }
    if (npc.routeIndex >= npc.route.size())
    {
        return;
    }
    Point next = npc.route[npc.routeIndex];
    Point direction = Normalize({next.x - npc.position.x, next.y - npc.position.y});
    float step = std::min(Distance(npc.position, next), speed * dt);
    Point old = npc.position;
    Point candidate = {old.x + direction.x * step, old.y + direction.y * step};
    if (map.CanOccupy(candidate))
    {
        npc.position = candidate;
    }
    float moved = Distance(old, npc.position);
    npc.walking = moved > .001f;
    npc.gait += moved;
    npc.knowledgeTravel += moved;
    float sx = direction.x - direction.y, sy = direction.x + direction.y;
    npc.direction = std::fabs(sx) > std::fabs(sy) ? (sx < 0 ? 1 : 2) : (sy < 0 ? 3 : 0);
}

void LevelOne::SetSupplyPhase(SupplyPhase phase, const std::string& reason)
{
    supplyStory.phase = phase;
    supplyStory.timer = 0;
    for (int id : supplyStory.actors)
    {
        npcs[id].route.clear();
        npcs[id].timer = 0;
    }
    auto& merchant = npcs[supplyStory.actors[0]];
    NpcEvent("supply_plan", supplyStory.actors[0], supplyStory.actors[1], merchant.position, reason);
    if (Distance(player, merchant.position) < 15 && map.ClearLine(player, merchant.position))
    {
        supplyStory.known = true;
        journal.push_back(reason);
        Notice(reason);
    }
    Save();
}

void LevelOne::UpdateNpcStory(float dt)
{
    if (supplyStory.actors[0] < 0 || supplyStory.actors[1] < 0 || supplyStory.actors[2] < 0)
    {
        return;
    }
    auto& story = supplyStory;
    auto& maro = npcs[story.actors[0]];
    auto& taren = npcs[story.actors[1]];
    auto& gaar = npcs[story.actors[2]];
    story.timer = std::min(600.f, story.timer + dt);
    story.banditTimer = std::min(600.f, story.banditTimer + dt);
    storySaveTimer += dt;
    for (int actor = 0; actor < 3; ++actor)
    {
        auto& npc = npcs[story.actors[actor]];
        npc.walking = false;
        npc.timer -= dt;
        npc.cooldown = std::max(0.f, npc.cooldown - dt);
        story.attackAges[actor] += dt;
        if (npc.health <= 0)
        {
            npc.action = "사망";
            npc.reason = "이 인물의 목표와 미래 행동이 중단됨";
            continue;
        }
        // Role plans retain normal world vulnerability and information exchange.
        for (auto& enemy : enemies)
        {
            if (enemy.dead || Distance(npc.position, enemy.position) > 2 ||
                !map.ClearLine(npc.position, enemy.position))
            {
                continue;
            }
            if (actor != 0 && npc.cooldown == 0)
            {
                MarkStoryAttack(actor, enemy.position);
                enemy.health -= actor == 1 ? 18 : 12;
                enemy.flash = .18f;
                npc.cooldown = 1.2f;
                if (enemy.health <= 0)
                {
                    enemy.dead = true;
                    enemy.respawn = 2;
                    NpcEvent(
                        "hunt", story.actors[actor], -2, enemy.position, npc.name + "이 여정의 맹수를 제압");
                }
            }
            if (!enemy.dead && enemy.cooldown <= 0 && Distance(npc.position, enemy.position) < 1.4f)
            {
                enemy.cooldown = 1.4f;
                npc.health = std::max(0, npc.health - 6);
                NpcEvent(npc.health == 0 ? "death" : "beast_attack",
                    -2,
                    story.actors[actor],
                    npc.position,
                    npc.name +
                        (npc.health == 0 ? "이 여정 중 맹수에게 사망" : "이 여정 중 맹수에게 공격당함"));
            }
        }
        for (size_t other = 0; other < npcs.size(); ++other)
        {
            if (static_cast<int>(other) != story.actors[actor] && npcs[other].health > 0 &&
                Distance(npc.position, npcs[other].position) < 2.1f &&
                map.ClearLine(npc.position, npcs[other].position))
            {
                ShareRumor(story.actors[actor], static_cast<int>(other));
            }
        }
    }
    if (maro.health <= 0 && story.phase != SupplyPhase::Failed)
    {
        RememberStory(1, 7);
        SetSupplyPhase(
            SupplyPhase::Failed, "마로가 사망하여 보급 계획이 중단되었다. 캠프 물자는 도착하지 못했다.");
    }
    bool terminal = story.phase == SupplyPhase::Completed || story.phase == SupplyPhase::Robbed ||
                    story.phase == SupplyPhase::Failed;
    if (!terminal && maro.health > 0)
    {
        bool threatenedByPlayer = maro.relations[-1] < -10 && health > 0 &&
                                  Distance(player, maro.position) < 8 && map.ClearLine(player, maro.position);
        if ((maro.health < 30 || threatenedByPlayer) && story.phase != SupplyPhase::Returning)
        {
            RememberStory(0, threatenedByPlayer ? 4 : 8);
            SetSupplyPhase(SupplyPhase::Returning,
                threatenedByPlayer ? "마로는 자신을 공격한 사람을 피해 거래를 접고 돌아간다."
                                   : "마로는 부상이 심해 거래보다 생존을 택하고 돌아간다.");
        }
        if (story.phase == SupplyPhase::Preparing && story.timer >= 4)
        {
            if (!story.reserved)
            {
                int cargo = std::min(4, std::max(0, maro.supplies - 1));
                maro.supplies -= cargo;
                story.cargo = cargo;
                story.reserved = true;
            }
            if (story.cargo > 0)
            {
                SetSupplyPhase(SupplyPhase::Assembling,
                    "마로가 판매할 물자를 따로 묶고, 타렌과 호위 조건을 맞추기 위해 기다린다.");
            }
            else
            {
                RememberStory(0, 8);
                SetSupplyPhase(SupplyPhase::Failed, "마로에게 팔 물자가 없어 이번 보급 계획은 취소되었다.");
            }
        }
        if (story.phase == SupplyPhase::Assembling)
        {
            maro.action = "짐 준비·호위 기다리기";
            maro.reason = "신중한 성격 때문에 혼자 위험한 길로 나서지 않음";
            taren.action = "보급 상인을 찾아 이동";
            taren.reason = "캠프에 가져갈 물자가 필요해 거래 약속을 지키려 함";
            if (taren.health > 0)
            {
                Point meeting = Distance(taren.position, map.Villages()[2].center) < 10
                                    ? maro.position
                                    : map.Villages()[2].center;
                MoveStoryActor(1, meeting, 3.2f, dt);
            }
            if (taren.health > 0 && Distance(taren.position, maro.position) < 2.2f &&
                map.ClearLine(taren.position, maro.position))
            {
                int deposit = std::min(4, taren.coins);
                taren.coins -= deposit;
                maro.coins += deposit;
                story.deposit = deposit;
                maro.relations[story.actors[1]] += 5;
                taren.relations[story.actors[0]] += 5;
                SetSupplyPhase(SupplyPhase::Travelling, "타렌이 선금을 지불하고 보급 행렬의 호위를 맡았다.");
            }
            else if (story.timer > 150)
            {
                RememberStory(0, taren.health <= 0 ? 7 : 8);
                SetSupplyPhase(SupplyPhase::Travelling,
                    "호위가 도착하지 않아 마로는 위험을 감수하고 직접 캠프로 향한다.");
            }
        }
        if (story.phase == SupplyPhase::Travelling)
        {
            maro.action = "보급품을 싣고 캠프로 이동";
            maro.reason = "약속한 물자를 팔고 교역마을로 돌아가기 위해";
            taren.action = "보급 행렬 호위";
            taren.reason = "물자가 캠프에 도착할 때까지 책임지려 함";
            Point old = maro.position;
            bool alone = (taren.health <= 0 || Distance(taren.position, maro.position) > 10) &&
                         (health <= 0 || Distance(player, maro.position) > 8);
            bool danger = false;
            for (const auto& enemy : enemies)
            {
                danger = danger || (!enemy.dead && Distance(enemy.position, maro.position) < 6 &&
                                       map.ClearLine(maro.position, enemy.position));
            }
            if (alone && danger)
            {
                story.riskWait += dt;
                maro.action = "위험 앞에서 호위를 기다리기";
                maro.reason = "혼자 맹수를 지나기보다 살아서 거래할 기회를 남기려 함";
                if (story.riskWait > 12)
                {
                    RememberStory(0, 8);
                    SetSupplyPhase(SupplyPhase::Returning,
                        "마로는 혼자 위험한 길을 넘지 않고 보급품을 가지고 돌아가기로 했다.");
                }
            }
            else if (story.banditState != 2 || Distance(gaar.position, maro.position) > 3)
            {
                story.riskWait = 0;
                MoveStoryActor(0, map.Camp(), 2.7f, dt);
            }
            else
            {
                maro.action = "약탈 위협을 피해 호위 뒤에서 대기";
                maro.reason = "정면으로 싸우는 대신 물자와 목숨을 지키려 함";
            }
            if (taren.health > 0)
            {
                Point escort = {maro.position.x + 1, maro.position.y + 1};
                if (gaar.health > 0 && story.banditState == 2 &&
                    Distance(taren.position, gaar.position) < 12 &&
                    map.ClearLine(taren.position, gaar.position))
                {
                    escort = gaar.position;
                    taren.action = "보급품을 지키기 위해 약탈자 저지";
                    taren.reason = "직접 목격한 위협에 대응함";
                }
                if (Distance(taren.position, maro.position) > 12 ||
                    !map.ClearLine(taren.position, maro.position))
                {
                    escort = map.Camp();
                    taren.action = "약속한 캠프로 향하며 행렬 소식 찾기";
                    taren.reason = "상인이 보이지 않아 예정된 목적지와 길을 따라감";
                }
                if (!map.CanOccupy(escort))
                {
                    escort = maro.position;
                }
                MoveStoryActor(1, escort, 3.4f, dt);
            }
            bool nearPlayer =
                health > 0 && Distance(player, maro.position) < 8 && map.ClearLine(player, maro.position);
            if (story.promised && nearPlayer && !story.broken)
            {
                story.escortDistance += Distance(old, maro.position);
                story.awayTime = 0;
                if (story.escortDistance >= 20)
                {
                    story.helped = true;
                }
            }
            else if (story.promised && Distance(player, maro.position) > 30 && !story.broken)
            {
                story.awayTime += dt;
                if (story.awayTime >= 20)
                {
                    story.broken = true;
                    maro.relations[-1] -= 15;
                    taren.relations[-1] -= 5;
                    RememberStory(0, 3);
                    RememberStory(1, 3);
                }
            }
            if (story.phase == SupplyPhase::Travelling && Distance(maro.position, map.Camp()) < 3)
            {
                story.campStock = std::min(30, story.campStock + story.cargo);
                int price = story.cargo * 2;
                story.cargo = 0;
                story.delivered = true;
                int balance =
                    taren.health > 0 ? std::min(std::max(0, price - story.deposit), taren.coins) : 0;
                if (taren.health > 0)
                {
                    taren.coins -= balance;
                }
                maro.coins += balance;
                RememberStory(0, 5);
                RememberStory(1, 5);
                if (story.helped && !story.rewarded && maro.relations[-1] >= -10)
                {
                    story.rewarded = true;
                    maro.relations[-1] += 15;
                    taren.relations[-1] += 15;
                    RememberStory(0, 1);
                    RememberStory(1, 1);
                    int maximum = progress.MaxHealth();
                    progress.AddExperience(80);
                    if (health > 0)
                    {
                        health += progress.MaxHealth() - maximum;
                    }
                }
                SetSupplyPhase(SupplyPhase::Returning,
                    "행렬이 캠프에 보급품을 전달했다. 마로는 판매를 마치고 귀환하고, 타렌은 보급을 지킨다.");
            }
        }
        if (story.phase == SupplyPhase::Returning)
        {
            maro.action =
                story.delivered ? "판매를 마치고 교역마을로 귀환" : "보급 계획을 접고 안전한 마을로 후퇴";
            maro.reason = story.delivered ? "이익을 지키고 다음 거래를 준비하려 함"
                                          : "부상과 위험 때문에 목표를 수정함";
            MoveStoryActor(0, map.Villages()[2].center, 3.f, dt);
            if (taren.health > 0)
            {
                MoveStoryActor(1,
                    story.delivered || Distance(taren.position, maro.position) > 12
                        ? map.Camp()
                        : map.Villages()[2].center,
                    3.2f,
                    dt);
            }
            if (Distance(maro.position, map.Villages()[2].center) < 3)
            {
                maro.supplies = std::min(100, maro.supplies + story.cargo);
                story.cargo = 0;
                SetSupplyPhase(story.delivered ? SupplyPhase::Completed : SupplyPhase::Failed,
                    story.delivered ? "마로가 교역마을로 돌아와 보급 거래를 마쳤다."
                                    : "마로가 후퇴하여 이번 보급 거래를 포기했다.");
            }
        }
    }
    if (taren.health <= 0 && maro.health > 0 && Distance(maro.position, taren.position) < 8 &&
        map.ClearLine(maro.position, taren.position) && story.memories[0] != 7)
    {
        RememberStory(0, 7);
    }
    // Gaar knows his scouting location, not the merchant's unseen world position.
    bool endedNow = story.phase == SupplyPhase::Completed || story.phase == SupplyPhase::Failed ||
                    story.phase == SupplyPhase::Robbed;
    bool returningLoot = endedNow && npcAftermath.robbed && story.appeased && !npcAftermath.restitution &&
                         gaar.health >= 30 && gaar.supplies > 1 && taren.health > 0;
    if (gaar.health > 0 && !returningLoot)
    {
        bool seesMerchant = maro.health > 0 && Distance(gaar.position, maro.position) < 12 &&
                            map.ClearLine(gaar.position, maro.position);
        gaar.action = "교역로 정찰";
        gaar.reason = "식량이 부족하지만 강한 상대와 싸워 죽고 싶지는 않음";
        if (story.appeased || gaar.supplies >= 3 || gaar.health < 30 || story.banditState == 3 ||
            story.banditTimer > 210 || (seesMerchant && story.cargo == 0) ||
            (maro.health <= 0 && Distance(gaar.position, maro.position) < 12 &&
                map.ClearLine(gaar.position, maro.position)))
        {
            story.banditState = 3;
            gaar.action = "확보한 식량을 챙기거나 다쳐서 은신처로 복귀";
            gaar.reason =
                story.appeased ? "물자를 나눠 받은 약속을 지키기로 함" : "죽음의 위험이 약탈 이익보다 큼";
            MoveStoryActor(2, story.hideout, 3.3f, dt);
        }
        else if (story.phase == SupplyPhase::Travelling && seesMerchant && story.cargo > 0)
        {
            float strength = taren.health > 35 && Distance(taren.position, maro.position) < 7 &&
                                     map.ClearLine(gaar.position, taren.position)
                                 ? 1.2f
                                 : 0;
            for (size_t i = 0; i < npcs.size(); ++i)
            {
                if (!IsStoryActor(static_cast<int>(i)) && npcs[i].health > 50 &&
                    (npcs[i].service == 2 || npcs[i].service == 4 || npcs[i].service == 8) &&
                    Distance(npcs[i].position, maro.position) < 7 &&
                    Distance(npcs[i].position, gaar.position) < 12 &&
                    map.ClearLine(gaar.position, npcs[i].position))
                {
                    strength += 1;
                }
            }
            if (health > 0 && !PlayerOnLookout() && Distance(player, maro.position) < 7 &&
                map.ClearLine(gaar.position, player))
            {
                strength += 1.4f;
            }
            if (strength >= 2.3f)
            {
                story.banditState = 1;
                gaar.action = "강한 호위를 보고 습격 보류";
                gaar.reason = "살아남는 것이 이번 약탈보다 중요함";
            }
            else
            {
                story.banditState = 2;
                gaar.action = "약한 행렬에 식량 약탈 시도";
                gaar.reason = "호위 전력보다 굶주림이 더 절박하다고 판단";
                MoveStoryActor(2, maro.position, 3.2f, dt);
                if (gaar.cooldown == 0 && Distance(gaar.position, maro.position) < 2 &&
                    map.ClearLine(gaar.position, maro.position))
                {
                    int stolen = std::min(1, story.cargo);
                    story.cargo -= stolen;
                    gaar.supplies = std::min(100, gaar.supplies + stolen);
                    MarkStoryAttack(2, maro.position);
                    HurtNpc(story.actors[0], story.actors[2], 10);
                    gaar.cooldown = 2.f;
                    RememberStory(0, 2);
                    if (taren.health > 0 && Distance(taren.position, maro.position) < 8 &&
                        map.ClearLine(taren.position, maro.position))
                    {
                        RememberStory(1, 2);
                    }
                    if (story.cargo == 0)
                    {
                        SetSupplyPhase(SupplyPhase::Robbed,
                            "가르가 물자를 빼앗아 보급 행렬이 실패했다. 캠프는 보급을 받지 못했다.");
                    }
                }
            }
        }
        else
        {
            MoveStoryActor(2, supplyStory.ambush, 2.5f, dt);
        }
    }
    if (taren.health > 0 && gaar.health > 0 && story.banditState == 2 &&
        Distance(taren.position, gaar.position) < 2.2f && taren.cooldown == 0 &&
        map.ClearLine(taren.position, gaar.position))
    {
        MarkStoryAttack(1, gaar.position);
        HurtNpc(story.actors[2], story.actors[1], 16);
        taren.cooldown = 1.2f;
        if (gaar.cooldown == 0)
        {
            MarkStoryAttack(2, taren.position);
            HurtNpc(story.actors[1], story.actors[2], 12);
            gaar.cooldown = 1.2f;
        }
    }
    // Completed plans lead to ordinary work and protection instead of random destinations.
    if (terminal)
    {
        if (maro.health > 0)
        {
            maro.personalGoal = "마친 거래의 이익과 재고를 지키고 다음 손님을 찾는다.";
            maro.action = "교역마을에서 다음 거래를 준비";
            maro.reason = "완료·실패한 거래를 기억하며 재고와 몸 상태를 정비";
            MoveStoryActor(0, map.Villages()[2].center, 2.5f, dt);
        }
        if (taren.health > 0)
        {
            taren.personalGoal = story.campStock > 0
                                     ? "도착한 보급품과 캠프 사람들을 지킨다."
                                     : "보급이 부족하니 남은 사람들을 지키며 다음 대안을 찾는다.";
            taren.action = story.campStock > 0 ? "캠프 보급품 지키기" : "보급 부족을 알리고 다음 대안 찾기";
            taren.reason = story.campStock > 0 ? "사람들이 쓸 물자가 도착했기 때문"
                                               : "행렬 결과만으로 사람들을 포기하지 않음";
            Point camp = map.Camp();
            const Point offsets[] = {{3, 0}, {0, 3}, {-3, 0}, {0, -3}};
            Point offset = offsets[static_cast<int>(clock / 8) % 4];
            Point target = {camp.x + offset.x, camp.y + offset.y};
            MoveStoryActor(1, map.CanOccupy(target) ? target : camp, 2.8f, dt);
        }
    }
    // Immediate, local self-defense follows actual attacks; strangers are not blamed by rumor alone.
    if (taren.health > 0 && health > 0 && taren.relations[-1] < -10 && Distance(taren.position, player) < 2 &&
        !PlayerOnLookout() && taren.cooldown == 0 && map.ClearLine(taren.position, player))
    {
        if (immunity <= 0)
        {
            health = std::max(0, health - std::max(1, 14 - progress.Defense()));
            immunity = .5f;
        }
        MarkStoryAttack(1, player);
        taren.cooldown = 1.2f;
    }
    if (storySaveTimer >= 8)
    {
        storySaveTimer = 0;
        Save();
    }
}

std::string LevelOne::NpcStoryDescription(int actor) const
{
    const auto& npc = npcs[supplyStory.actors[actor]];
    return npc.name + " · " + npc.personality + "\n목표: " + npc.personalGoal + "\n지금: " + npc.action +
           "\n이유: " + npc.reason + "\n기억: " + npc.personalMemory +
           "\n당신에 대한 신뢰: " + std::to_string(npc.relations.count(-1) ? npc.relations.at(-1) : 0);
}

bool LevelOne::InteractNpcStory(int npc)
{
    if (!IsStoryActor(npc))
    {
        return false;
    }
    for (int actor = 0; actor < 3; ++actor)
    {
        if (supplyStory.actors[actor] == npc)
        {
            selectedStoryActor = actor;
        }
    }
    supplyStory.known = true;
    panel = Panel::NpcPlan;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

void LevelOne::NpcStoryAction(int action)
{
    if (selectedStoryActor < 0 || selectedStoryActor >= 3)
    {
        return;
    }
    auto& npc = npcs[supplyStory.actors[selectedStoryActor]];
    if (npc.health <= 0)
    {
        return;
    }
    if (action == 1)
    {
        if (selectedStoryActor == 2)
        {
            Notice("가르: 식량을 나눌 생각이 있다면 약초 두 개를 내놔. 이번 행렬은 건드리지 않겠다.");
        }
        else if (npc.relations[-1] < -10)
        {
            Notice(npc.name + ": 당신에게 공격당했는데 등을 맡길 수는 없다.");
        }
        else if (supplyStory.phase == SupplyPhase::Assembling ||
                 supplyStory.phase == SupplyPhase::Travelling || supplyStory.phase == SupplyPhase::Preparing)
        {
            supplyStory.promised = true;
            supplyStory.awayTime = 0;
            Notice(
                "호위를 약속했습니다. 실제로 행렬과 동행해야 신뢰를 얻으며, 오래 떠나면 약속을 어긴 것으로 기억합니다.");
        }
        else
        {
            Notice("이번 보급 계획은 이미 결과가 났습니다. 지금 목표와 기억을 확인하세요.");
        }
    }
    else if (action == 2)
    {
        if (progress.herbs < 2 || npc.supplies > 98)
        {
            Notice("나눠 줄 약초 2개가 필요합니다.");
            return;
        }
        progress.herbs -= 2;
        npc.supplies += 2;
        npc.health = std::min(100, npc.health + 20);
        npc.relations[-1] = std::min(100, npc.relations[-1] + 15);
        RememberStory(selectedStoryActor, 6);
        if (selectedStoryActor == 2)
        {
            supplyStory.appeased = true;
            supplyStory.banditState = 3;
            Notice("가르는 식량을 받은 일을 기억하고 이번 보급 행렬의 습격을 포기합니다.");
        }
        else
        {
            Notice(npc.name + ": 자기 물자를 나누어 준 일은 잊지 않겠다.");
        }
    }
    else if (action == 4 && selectedStoryActor == 0)
    {
        if (npc.relations[-1] < -10 || progress.hides < 2 || progress.herbs >= 999 || npc.supplies <= 0)
        {
            Notice("마로와 거래하려면 신뢰와 가죽 2개, 마로의 판매 재고가 필요합니다.");
            return;
        }
        progress.hides -= 2;
        ++progress.herbs;
        --npc.supplies;
        Notice("마로와 가죽 2개를 약초 1개로 교환했습니다. 운송 보급품은 판매 재고와 별도입니다.");
    }
    else
    {
        journal.push_back(npc.name + ": " + npc.action + " / " + npc.reason);
        Notice("이 사람이 직접 말한 현재 계획을 J에 기록했습니다.");
    }
    Save();
}
