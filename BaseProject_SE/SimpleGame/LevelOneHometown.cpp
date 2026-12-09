#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    constexpr unsigned Food = 1, CourierWell = 2, BuilderWell = 4, Repaired = 8;
    constexpr unsigned Letter = 16, Gathered = 32, Helped = 64, Rewarded = 128;

    uint32_t StoreFloat(float value)
    {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits;
    }

    float ReadFloat(uint32_t bits)
    {
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
}

bool LevelOne::IsHometownActor(int npc) const
{
    return npc >= 0 &&
           std::find(hometown.actors.begin(), hometown.actors.end(), npc) != hometown.actors.end();
}

void LevelOne::BeginHometown()
{
    hometown = HometownStory{};
    const int services[] = {8, 1, 2, 10};
    const char* names[] = {"목수 무크", "치료사 세라", "파수꾼 윤", "다친 전령 보리"};
    const char* roles[] = {"재건 목수", "마을 치료사", "재건터 파수꾼", "가족 전언을 지닌 전령"};
    const char* goals[] = {"남은 사람들이 함께 저녁을 먹을 지붕을 고친다.",
        "보리와 무크를 치료하되 먼저 돌볼 사람을 결정해야 한다.",
        "세라와 부상자를 맹수와 적대 인물에게서 지킨다.",
        "다친 다리를 치료하고 레나에게 가족의 전언을 직접 전한다."};
    for (int actor = 0; actor < 4; ++actor)
    {
        for (size_t i = 0; i < npcs.size(); ++i)
        {
            auto& n = npcs[i];
            if (n.guardDuty || n.village != 1 || n.communityRole >= 0 || n.service != services[actor] ||
                IsHometownActor(static_cast<int>(i)))
            {
                continue;
            }
            hometown.actors[actor] = static_cast<int>(i);
            n.name = names[actor];
            n.role = roles[actor];
            n.goal = goals[actor];
            n.personalGoal = goals[actor];
            n.line = "남은 사람들이 오늘을 버텨야 내일 떠나는 사람도 있을 수 있지.";
            n.personalMemory = "불탄 고향에 남아 서로 의지하고 있다.";
            n.health = actor == 0 ? 45 : actor == 3 ? 35 : 100;
            n.supplies = actor == 0 ? 1 : actor == 1 ? 2 : 3;
            n.home = n.position = n.target =
                NpcSpacePoint(static_cast<int>(i), map.Workplace(1, n.service), 1.8f);
            n.travelVillage = -1;
            n.route.clear();
            break;
        }
    }
    hometown.worksite = hometown.actors[0] >= 0 ? npcs[hometown.actors[0]].home : map.Villages()[1].center;
    Point desired = {hometown.worksite.x + 2, hometown.worksite.y + 2};
    float best = 1000000;
    for (int cell : map.OpenCells())
    {
        Point point = map.Center(cell);
        float distance = Distance(point, desired);
        if (distance < best && map.CanOccupy(point))
        {
            best = distance;
            hometown.worksite = point;
        }
    }
    hometown.nextMeal.assign(npcs.size(), 0);
    hometown.timberSite = hometown.actors[0] >= 0
                              ? NpcSpacePoint(hometown.actors[0], map.Workplace(1, 8), 3.f)
                              : hometown.worksite;
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        const auto& n = npcs[i];
        if (n.village != 1 || n.guardDuty || n.communityRole >= 0 || IsHometownActor(static_cast<int>(i)))
            continue;
        if (n.service == 3 && hometown.laborHunter < 0)
            hometown.laborHunter = static_cast<int>(i);
        if ((n.service == 5 || n.service == 8) && hometown.laborGatherer < 0)
            hometown.laborGatherer = static_cast<int>(i);
    }
    const auto& data = progress.hometownData;
    bool valid = data[0] == 1 && data[1] <= 255 && data[2] <= 2 && data[3] <= 2;
    for (int j = 4; j <= 6; ++j)
    {
        float value = ReadFloat(data[j]);
        valid = valid && std::isfinite(value) && value >= 0 && value <= 60;
    }
    for (int actor = 0; actor < 4; ++actor)
    {
        int base = 12 + actor * 14;
        float x = ReadFloat(data[base + 3]), y = ReadFloat(data[base + 4]);
        valid = valid && hometown.actors[actor] >= 0 && data[base] <= 100 && data[base + 1] <= 100 &&
                data[base + 2] <= 100000 && std::isfinite(x) && std::isfinite(y) && std::fabs(x) < LevelMap::Width * .5f &&
                std::fabs(y) < LevelMap::Height * .5f;
        for (int field = 6; field <= 12; ++field)
        {
            valid = valid && data[base + field] <= 200;
        }
    }
    if (!valid)
    {
        return;
    }
    hometown.flags = data[1];
    hometown.priority = data[2];
    hometown.materials = data[3];
    hometown.care = ReadFloat(data[4]);
    hometown.salvageWork = ReadFloat(data[5]);
    hometown.repairWork = ReadFloat(data[6]);
    for (int actor = 0; actor < 4; ++actor)
    {
        auto& n = npcs[hometown.actors[actor]];
        int base = 12 + actor * 14;
        n.health = data[base];
        n.supplies = data[base + 1];
        n.coins = data[base + 2];
        Point position = {ReadFloat(data[base + 3]), ReadFloat(data[base + 4])};
        if (map.CanOccupy(position))
        {
            n.position = n.target = position;
        }
        n.relations[-1] = static_cast<int>(data[base + 6]) - 100;
        for (int j = 0; j < 6; ++j)
        {
            int target = j < 4 ? hometown.actors[j] : namedNpcs[j == 4 ? 3 : 6];
            if (target >= 0)
            {
                n.relations[target] = static_cast<int>(data[base + 7 + j]) - 100;
            }
        }
        n.personalMemory = (hometown.flags & Repaired) ? "함께 저녁을 먹을 재건터를 고쳤다."
                           : (hometown.flags & Food)
                               ? "라크가 식량을 나누어 주었다. 남은 일은 함께 해결해야 한다."
                               : "불탄 고향에 남아 서로 의지하고 있다.";
    }
}

void LevelOne::SnapshotHometown()
{
    if (std::find(hometown.actors.begin(), hometown.actors.end(), -1) != hometown.actors.end())
    {
        return;
    }
    auto& data = progress.hometownData;
    data.fill(0);
    data[0] = 1;
    data[1] = hometown.flags;
    data[2] = hometown.priority;
    data[3] = hometown.materials;
    data[4] = StoreFloat(hometown.care);
    data[5] = StoreFloat(hometown.salvageWork);
    data[6] = StoreFloat(hometown.repairWork);
    for (int actor = 0; actor < 4; ++actor)
    {
        const auto& n = npcs[hometown.actors[actor]];
        int base = 12 + actor * 14;
        data[base] = n.health;
        data[base + 1] = n.supplies;
        data[base + 2] = n.coins;
        data[base + 3] = StoreFloat(n.position.x);
        data[base + 4] = StoreFloat(n.position.y);
        auto relation = [&](int target)
        {
            auto it = n.relations.find(target);
            return std::clamp(it == n.relations.end() ? 0 : it->second, -100, 100) + 100;
        };
        data[base + 6] = relation(-1);
        for (int j = 0; j < 6; ++j)
        {
            int target = j < 4 ? hometown.actors[j] : namedNpcs[j == 4 ? 3 : 6];
            data[base + 7 + j] = target < 0 ? 100 : relation(target);
        }
    }
}

void LevelOne::MoveHometownNpc(int index, Point target, float dt)
{
    auto& n = npcs[index];
    if (n.health <= 0 || Distance(n.position, target) < .5f)
    {
        return;
    }
    if (n.timer <= 0 || n.route.empty() || Distance(n.target, target) > 2)
    {
        SetNpcTarget(n, target);
        n.timer = 1;
    }
    while (n.routeIndex < n.route.size() && Distance(n.position, n.route[n.routeIndex]) < .12f)
    {
        ++n.routeIndex;
    }
    if (n.routeIndex >= n.route.size())
    {
        return;
    }
    Point next = n.route[n.routeIndex];
    Point direction = Normalize({next.x - n.position.x, next.y - n.position.y});
    float step = std::min(Distance(n.position, next), dt * (n.health < 70 ? 1.3f : 2.3f));
    Point old = n.position, candidate = {old.x + direction.x * step, old.y + direction.y * step};
    if (map.CanOccupy(candidate))
    {
        n.position = candidate;
    }
    float moved = Distance(old, n.position);
    n.walking = moved > .001f;
    n.gait += moved;
    n.knowledgeTravel += moved;
    float sx = direction.x - direction.y, sy = direction.x + direction.y;
    n.direction = std::fabs(sx) > std::fabs(sy) ? (sx < 0 ? 1 : 2) : (sy < 0 ? 3 : 0);
}

void LevelOne::HometownEvent(unsigned flag, int actor, int target, const std::string& text)
{
    if (hometown.flags & flag)
    {
        return;
    }
    hometown.flags |= flag;
    npcs[actor].personalMemory = text;
    if (target >= 0)
    {
        npcs[target].personalMemory = text;
        npcs[target].relations[actor] = std::min(100, npcs[target].relations[actor] + 8);
        npcs[actor].relations[target] = std::min(100, npcs[actor].relations[target] + 8);
    }
    NpcEvent("cooperation", actor, target, npcs[actor].position, text);
    if (Distance(player, npcs[actor].position) < 15 && map.ClearLine(player, npcs[actor].position))
    {
        journal.push_back("남은 사람들의 저녁: " + text);
        Notice(text);
    }
    Save();
}

bool LevelOne::PlanHometownVisitor(int index)
{
    int role = npcs[index].communityRole;
    int partner = role == 3 ? hometown.actors[0] : role == 6 ? hometown.actors[3] : -1;
    bool pending = role == 3 ? !(hometown.flags & Food) : role == 6 && !(hometown.flags & Letter);
    if (!pending || partner < 0)
    {
        return false;
    }
    auto& n = npcs[index];
    const auto& t = npcs[partner];
    bool sees = Distance(n.position, t.position) < 12 && map.ClearLine(n.position, t.position);
    if (sees && t.health <= 0)
    {
        n.personalMemory = t.name + "의 죽음을 확인했다. 고향에서 맡은 일을 더는 마칠 수 없다.";
        return false;
    }
    n.targetNpc = -2;
    n.travelVillage = -1;
    n.personalGoal =
        role == 3 ? "떠나기 전에 무크에게 고향의 식량을 나눈다." : "보리가 가져온 가족의 전언을 듣는다.";
    n.action = role == 3 ? "고향에 식량 전달" : "다친 전령을 찾아 기다림";
    n.reason = role == 3 ? "나린에게 가기 전 남아 있는 사람도 살려야 한다."
                         : "전령을 살려야 가족의 소식도 들을 수 있다.";
    SetNpcTarget(n, sees ? NpcMeetingPoint(index, partner) : t.home);
    return true;
}

void LevelOne::UpdateHometown(float dt)
{
    if (std::find(hometown.actors.begin(), hometown.actors.end(), -1) != hometown.actors.end())
    {
        return;
    }
    hometown.saveTimer += dt;
    auto& builder = npcs[hometown.actors[0]];
    auto& healer = npcs[hometown.actors[1]];
    auto& guard = npcs[hometown.actors[2]];
    auto& courier = npcs[hometown.actors[3]];
    auto near = [&](int a, int b)
    {
        return npcs[a].health > 0 && npcs[b].health > 0 &&
               Distance(npcs[a].position, npcs[b].position) < 2.2f &&
               map.ClearLine(npcs[a].position, npcs[b].position);
    };
    std::array<bool, 4> blocked{};
    for (int actor = 0; actor < 4; ++actor)
    {
        int index = hometown.actors[actor];
        auto& n = npcs[index];
        n.walking = false;
        n.timer -= dt;
        n.cooldown = std::max(0.f, n.cooldown - dt);
        if (n.health <= 0)
        {
            n.action = "사망·마을에서 맡은 일 중단";
            continue;
        }
        for (auto& enemy : enemies)
        {
            if (enemy.dead || Distance(n.position, enemy.position) > 2 ||
                !map.ClearLine(n.position, enemy.position))
            {
                continue;
            }
            if (actor == 2 && n.cooldown == 0)
            {
                enemy.health -= 16;
                enemy.flash = .18f;
                n.cooldown = 1.2f;
                if (enemy.health <= 0)
                {
                    enemy.dead = true;
                    enemy.respawn = 2;
                    NpcEvent("hunt", index, -2, enemy.position, "윤이 부상자 곁의 맹수를 저지했다.");
                }
            }
            if (!enemy.dead && enemy.cooldown <= 0 && Distance(n.position, enemy.position) < 1.4f)
            {
                enemy.cooldown = 1.5f;
                n.health = std::max(0, n.health - 5);
                NpcEvent(n.health == 0 ? "death" : "beast_attack",
                    -2,
                    index,
                    n.position,
                    n.name + "이 맹수에게 공격받았다.");
            }
        }
        for (const auto& relation : n.relations)
        {
            if (relation.second >= -10 || relation.first < -1 ||
                relation.first >= static_cast<int>(npcs.size()))
            {
                continue;
            }
            bool playerThreat = relation.first == -1;
            if ((playerThreat && (health <= 0 || PlayerOnLookout())) ||
                (!playerThreat && npcs[relation.first].health <= 0))
            {
                continue;
            }
            Point threat = playerThreat ? player : npcs[relation.first].position;
            if (Distance(n.position, threat) > 8 || !map.ClearLine(n.position, threat))
            {
                continue;
            }
            blocked[actor] = true;
            n.action = actor == 2 ? "공격자를 저지하며 주민 보호" : "적대 인물을 피해 일 중단";
            n.reason = "직접 겪거나 목격한 공격 때문에 상대를 믿지 않는다.";
            MoveHometownNpc(index, actor == 2 ? threat : n.home, dt);
            if (actor == 2 && n.cooldown == 0 && Distance(n.position, threat) < 2)
            {
                n.cooldown = 1.2f;
                if (playerThreat && immunity <= 0)
                {
                    health = std::max(0, health - std::max(1, 12 - progress.Defense()));
                    immunity = .35f;
                    NpcEvent("attack", index, -1, player, "윤이 주민을 공격한 플레이어를 저지했다.");
                }
                else if (!playerThreat)
                {
                    HurtNpc(relation.first, index, 14);
                }
            }
            break;
        }
        for (size_t j = 0; j < npcs.size(); ++j)
        {
            if (static_cast<int>(j) != index && near(index, static_cast<int>(j)))
            {
                ShareRumor(index, static_cast<int>(j));
            }
        }
    }
    int hunter = namedNpcs[3], lena = namedNpcs[6];
    if (!(hometown.flags & Food) && hunter >= 0 && near(hunter, hometown.actors[0]) &&
        npcs[hunter].supplies >= 2 && builder.supplies <= 98 &&
        npcs[hunter].relations[hometown.actors[0]] >= -10 && builder.relations[hunter] >= -10)
    {
        npcs[hunter].supplies -= 2;
        builder.supplies += 2;
        HometownEvent(Food,
            hunter,
            hometown.actors[0],
            "라크가 무크에게 식량 두 개를 건넸다. 남은 사람들의 저녁을 먼저 마련했다.");
        npcs[hunter].timer = 0;
    }
    int patient = hometown.priority == 2 ? 0 : 3;
    if (npcs[hometown.actors[patient]].health >= 70 || npcs[hometown.actors[patient]].health <= 0)
    {
        patient = patient == 0 ? 3 : 0;
    }
    int patientIndex = hometown.actors[patient];
    bool danger = false;
    for (const auto& e : enemies)
    {
        danger = danger || (!e.dead && Distance(e.position, healer.position) < 4 &&
                               map.ClearLine(healer.position, e.position));
    }
    if (healer.health > 0 && !blocked[1])
    {
        healer.action = danger ? "위협이 물러나길 기다림" : "부상자에게 가서 치료";
        healer.reason = hometown.priority == 2 ? "일할 사람을 먼저 살려 공동 터전을 복구한다."
                                               : "전언보다 다친 전령의 목숨을 먼저 지킨다.";
        if (!danger && npcs[patientIndex].health > 0 && npcs[patientIndex].health < 70)
        {
            MoveHometownNpc(hometown.actors[1], NpcMeetingPoint(hometown.actors[1], patientIndex), dt);
            if (near(hometown.actors[1], patientIndex) && healer.supplies > 0 &&
                healer.relations[patientIndex] >= -10)
            {
                hometown.care = std::min(12.f, hometown.care + dt);
                if (hometown.care == 12)
                {
                    --healer.supplies;
                    npcs[patientIndex].health = std::min(100, npcs[patientIndex].health + 40);
                    hometown.care = 0;
                    HometownEvent(patient == 0 ? BuilderWell : CourierWell,
                        hometown.actors[1],
                        patientIndex,
                        "세라가 " + npcs[patientIndex].name + "의 상처를 돌봤다. 약초 한 개를 사용했다.");
                }
            }
            else
            {
                hometown.care = 0;
            }
        }
        else if (!danger && CareLakeSurvivor(hometown.actors[1], dt))
        {
            hometown.care = 0;
        }
        else
        {
            hometown.care = 0;
            healer.action = "자기 치료터로 돌아가 약초 정리";
            MoveHometownNpc(hometown.actors[1], healer.home, dt);
        }
    }
    if (guard.health > 0 && !blocked[2])
    {
        Point protectedPoint = courier.health > 0 && courier.health < 70 ? courier.position : healer.position;
        Point target = NpcSpacePoint(hometown.actors[2], protectedPoint, 4.f);
        guard.action = "부상자와 치료사 곁을 경계";
        guard.reason = "떠날 사람과 남을 사람 모두 지켜야 한다.";
        for (const auto& e : enemies)
        {
            if (!e.dead && Distance(e.position, guard.position) < 8 &&
                map.ClearLine(guard.position, e.position))
            {
                target = e.position;
                guard.action = "다가오는 맹수 저지";
                break;
            }
        }
        MoveHometownNpc(hometown.actors[2], target, dt);
    }
    if (builder.health > 0 && !blocked[0])
    {
        builder.action = builder.health < 70        ? "부상 때문에 작업을 멈춤"
                         : !(hometown.flags & Food) ? "저녁 식량을 기다림"
                                                    : "재건터에서 쓸 자재 선별";
        builder.reason = "식량과 몸 상태를 갖춰야 지붕을 다시 세울 수 있다.";
        if (builder.health >= 70 && (hometown.flags & Food))
        {
            if (!(hometown.flags & Repaired))
                MoveHometownNpc(hometown.actors[0], hometown.worksite, dt);
            if (Distance(builder.position, hometown.worksite) < 1.5f && !(hometown.flags & Repaired))
            {
                if (hometown.materials < 2 && !(hometown.flags & Gathered))
                {
                    hometown.salvageWork = std::min(30.f, hometown.salvageWork + dt);
                    if (hometown.salvageWork == 30)
                    {
                        hometown.materials = 2;
                        HometownEvent(Gathered,
                            hometown.actors[0],
                            -2,
                            "무크가 재건터의 잔해에서 쓸 만한 자재를 골라냈다.");
                    }
                }
                if (hometown.materials >= 2 && builder.supplies > 0)
                {
                    builder.action = "함께 먹을 재건터 지붕 수리";
                    hometown.repairWork = std::min(18.f, hometown.repairWork + dt);
                    if (hometown.repairWork == 18)
                    {
                        hometown.materials -= 2;
                        --builder.supplies;
                        HometownEvent(Repaired,
                            hometown.actors[0],
                            hometown.actors[2],
                            "무크가 공동 재건터를 수리했다. 떠나는 이도 남는 이도 함께 저녁을 먹을 자리가 생겼다.");
                    }
                }
            }
            if (hometown.flags & Repaired)
            {
                builder.action = "공동 저녁 자리 돌보기";
            }
        }
    }
    if (courier.health > 0 && !blocked[3])
    {
        courier.action = (hometown.flags & Letter) ? "자기 거처에서 다음 여정 준비"
                         : courier.health < 70     ? "다친 다리를 치료받으며 전언을 지킴"
                                                   : "레나에게 가족 전언 전달 준비";
        courier.reason = "불확실한 생사를 단정하지 않고 직접 들은 이동 소식만 전한다.";
        if (courier.health >= 70 && lena >= 0 && !(hometown.flags & Letter) &&
            near(hometown.actors[3], lena) && courier.relations[lena] >= -10 &&
            npcs[lena].relations[hometown.actors[3]] >= -10)
        {
            HometownEvent(Letter,
                hometown.actors[3],
                lena,
                "보리가 레나에게 가족의 전언을 전했다. 가족은 나린의 피난민 무리와 이동했으며 이후 생사는 확인되지 않았다.");
            npcs[lena].timer = 0;
        }
    }
    UpdateHometownLabor(dt, blocked[0]);
    if (hometown.saveTimer >= 8)
    {
        hometown.saveTimer = 0;
        Save();
    }
}

bool LevelOne::InteractHometown(int npc)
{
    bool visitor = (npc == namedNpcs[3] && !(hometown.flags & Food)) ||
                   (npc == namedNpcs[6] && !(hometown.flags & Letter));
    if (!IsHometownActor(npc) && !visitor)
    {
        return false;
    }
    hometown.selected = npc;
    panel = Panel::Hometown;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

std::string LevelOne::HometownDescription() const
{
    if (hometown.selected < 0 || hometown.selected >= static_cast<int>(npcs.size()))
    {
        return "";
    }
    const auto& n = npcs[hometown.selected];
    std::string text =
        n.name + " · " + n.personality + "\n목표: " + n.personalGoal + "\n지금: " + n.action +
        "\n기억: " + n.personalMemory +
        "\n\n식량: " + ((hometown.flags & Food) ? "확보" : "사냥·직접 인계 대기") +
        " / 재건터: " + ((hometown.flags & Repaired) ? "수리 완료" : "치료·식량·자재가 필요") +
        "\n가족 전언: " +
        ((hometown.flags & Letter) ? "보리가 레나에게 직접 전달" : "보리의 회복과 레나의 방문을 기다림");
    text += "\n공동 식량 " + std::to_string(hometown.foodStock) + " / 재건 자재 " +
            std::to_string(hometown.timberStock) + " / 남은 잔해 자재 " +
            std::to_string(hometown.salvageRemaining) + "\n운반 중: 식량 " +
            std::to_string(hometown.foodCargo) + " · 자재 " + std::to_string(hometown.timberCargo) +
            "\n주택 수리 " + std::to_string(hometown.houseJobs) + "단계 / 배급 " +
            std::to_string(hometown.mealsServed) + "회";
    for (int index : hometown.actors)
    {
        if (index >= 0 && npcs[index].health <= 0)
        {
            text += "\n" + npcs[index].name + " 사망 · 이 사람이 맡은 일은 중단됨";
        }
    }
    return text;
}

void LevelOne::HometownAction(int action)
{
    if (hometown.selected < 0 || npcs[hometown.selected].health <= 0)
    {
        return;
    }
    auto& speaker = npcs[hometown.selected];
    if (speaker.relations[-1] < -10)
    {
        Notice(speaker.name + ": 당신을 믿고 물자나 치료 순서를 맡길 수 없다.");
        return;
    }
    if (action == 1 || action == 2)
    {
        int healer = hometown.actors[1];
        if (healer < 0 || npcs[healer].health <= 0 || Distance(player, npcs[healer].position) > 3 ||
            !map.ClearLine(player, npcs[healer].position) || npcs[healer].relations[-1] < -10)
        {
            Notice("치료 순서는 세라에게 직접 다가가 부탁하자.");
            return;
        }
        hometown.priority = action;
        hometown.care = 0;
        Notice(action == 1 ? "보리를 먼저 치료하도록 부탁했다. 가족 전언을 먼저 들을 수 있다."
                           : "무크를 먼저 치료하도록 부탁했다. 재건 작업을 먼저 시작할 수 있다.");
    }
    else if (action == 3 || action == 4 || action == 5)
    {
        int receiver = hometown.actors[action == 3 ? 1 : 0];
        if (receiver < 0 || npcs[receiver].health <= 0 || !map.ClearLine(player, npcs[receiver].position) ||
            Distance(player, npcs[receiver].position) > 3 || npcs[receiver].relations[-1] < -10)
        {
            Notice(
                "물자를 받을 사람에게 직접 다가가야 한다. 약초는 세라에게, 자재와 식량은 무크에게 건네자.");
            return;
        }
        auto& n = npcs[receiver];
        if (action == 3 && progress.herbs >= 2 && n.supplies <= 98)
        {
            progress.herbs -= 2;
            n.supplies += 2;
            n.personalMemory = "당신이 부상자에게 쓸 약초 두 개를 직접 나누었다.";
        }
        else if (action == 4 && progress.salvage >= 2 && hometown.materials == 0 &&
                 !(hometown.flags & Repaired))
        {
            progress.salvage -= 2;
            hometown.materials = 2;
            n.personalMemory = "당신이 재건 자재를 보태 잔해를 고르는 시간을 줄였다.";
        }
        else if (action == 5 && progress.hides >= 2 && n.supplies <= 98 && !(hometown.flags & Food))
        {
            progress.hides -= 2;
            n.supplies += 2;
            HometownEvent(
                Food, receiver, -1, "무크가 당신의 가죽 두 개를 식량 두 개로 교환해 공동 저녁을 마련했다.");
        }
        else
        {
            Notice("필요한 물자가 부족하거나 이미 지원이 끝난 항목이다.");
            return;
        }
        hometown.flags |= Helped;
        n.relations[-1] = std::min(100, n.relations[-1] + 10);
        Notice(n.personalMemory);
    }
    else if (action == 6)
    {
        journal.push_back("남은 사람들의 저녁: " + HometownDescription());
        if ((hometown.flags & (Food | Repaired | Letter | Helped | Rewarded)) ==
            (Food | Repaired | Letter | Helped))
        {
            hometown.flags |= Rewarded;
            progress.AddExperience(60);
            health = progress.MaxHealth();
            Notice("함께한 저녁: 경험치 60을 얻고 생명력을 회복했다. 도움을 준 일은 마을에 남는다.");
        }
        else
        {
            Notice("직접 들은 마을의 사정을 J에 기록했다.");
        }
    }
    Save();
}

bool LevelOne::PlanHometownLabor(int index)
{
    bool hunter = index == hometown.laborHunter;
    if (!hunter && index != hometown.laborGatherer)
    {
        auto& n = npcs[index];
        int builder = hometown.actors[0];
        if (n.village == 1 && !n.guardDuty && n.communityRole < 0 && n.service != 10 &&
            !IsVillageCourier(index) && builder >= 0 && npcs[builder].health > 0 && n.hunger >= 20 &&
            hometown.foodStock > (map.HometownRepairSteps() > 0 ? 1 : 0) &&
            clock >= hometown.nextMeal[index] && n.relations[builder] >= -10 &&
            npcs[builder].relations[index] >= -10)
        {
            n.action = "공동 배급소에서 식사 대기";
            n.reason = "직접 재건터에 도착하면 공동 식량을 받아 식사";
            SetNpcTarget(n, NpcSpacePoint(index, hometown.worksite, 2.f));
            return true;
        }
        return false;
    }
    int receiver = hometown.actors[0];
    if (receiver < 0)
        return false;
    auto& n = npcs[index];
    n.targetNpc = -2;
    n.targetEnemy = -1;
    n.travelVillage = -1;
    if (npcs[receiver].health <= 0 || n.relations[receiver] < -10 || npcs[receiver].relations[index] < -10)
    {
        n.action = "담당자 부재·협력 중단";
        n.reason = "죽거나 적대한 담당자에게 자동 인계하지 않음";
        SetNpcTarget(n, n.home);
        return true;
    }
    int cargo = hunter ? hometown.foodCargo : hometown.timberCargo;
    if (cargo > 0)
    {
        n.action = hunter ? "사냥 식량을 공동 재건터로 운반" : "선별한 자재를 무크에게 운반";
        n.reason = "물건을 직접 운반하고 대면한 뒤 재고에 반영";
        SetNpcTarget(n, NpcMeetingPoint(index, receiver));
        return true;
    }
    if (!hunter)
    {
        n.action = hometown.salvageRemaining > 0 ? "재건 자재 선별" : "잔해 자재 소진·일과 복귀";
        n.reason = "한정된 잔해에서만 자재를 얻음";
        if (hometown.salvageRemaining <= 0)
            return false;
        SetNpcTarget(n, hometown.timberSite);
        return true;
    }
    if (hometown.foodStock >= 6)
    {
        n.action = "공동 식량 충분·사냥 전 휴식";
        n.reason = "필요 이상으로 사냥하지 않음";
        SetNpcTarget(n, n.home);
        return true;
    }
    int prey = -1;
    float score = 1000000;
    for (size_t i = 0; i < enemies.size(); ++i)
    {
        const auto& e = enemies[i];
        if (e.dead || e.caravanWolf || e.lakeWolf || e.towerGuard >= 0 || e.villageThreat >= 0 ||
            Distance(e.home, map.Villages()[1].center) > 85)
            continue;
        float distance = Distance(n.position, e.home);
        if (distance < score)
        {
            score = distance;
            prey = static_cast<int>(i);
        }
    }
    n.action = "공동 식량을 위한 사냥";
    n.reason = "사냥에 성공해야 운반할 식량이 생김";
    if (prey >= 0)
    {
        const auto& e = enemies[prey];
        if (Distance(n.position, e.position) < 14 && map.ClearLine(n.position, e.position))
        {
            n.targetEnemy = prey;
            SetNpcTarget(n, e.position);
        }
        else
            SetNpcTarget(n, e.home);
    }
    else
        SetNpcTarget(n, n.dailyReady ? n.dailySpots[1] : n.home);
    return true;
}

void LevelOne::UpdateHometownLabor(float dt, bool builderBlocked)
{
    int receiver = hometown.actors[0];
    auto& builder = npcs[receiver];
    for (const auto& enemy : enemies)
        if (!enemy.dead && Distance(enemy.position, builder.position) < 4 &&
            map.ClearLine(enemy.position, builder.position))
            builderBlocked = true;
    auto event = [&](int actor, const char* type, const std::string& text)
    {
        npcs[actor].personalMemory = text;
        NpcEvent(type, actor, receiver, npcs[actor].position, text);
    };
    for (int worker : {hometown.laborHunter, hometown.laborGatherer})
    {
        if (worker < 0)
            continue;
        auto& n = npcs[worker];
        if (n.health <= 0)
            continue;
        bool hunter = worker == hometown.laborHunter;
        int& cargo = hunter ? hometown.foodCargo : hometown.timberCargo;
        if (builder.health > 0 && !builderBlocked && cargo > 0 && n.relations[receiver] >= -10 &&
            builder.relations[worker] >= -10 && Distance(n.position, builder.position) < 2.2f &&
            map.ClearLine(n.position, builder.position))
        {
            int& stock = hunter ? hometown.foodStock : hometown.timberStock;
            if (stock + cargo <= 8)
            {
                stock += cargo;
                cargo = 0;
                n.timer = 0;
                n.relations[receiver] += 1;
                builder.relations[worker] += 1;
                event(worker,
                    "work_delivery",
                    hunter ? "사냥한 식량 두 개를 공동 보급에 인계했다."
                           : "잔해에서 선별한 자재 두 개를 무크에게 인계했다.");
                if (hunter && !(hometown.flags & Food))
                    HometownEvent(
                        Food, worker, receiver, "사냥꾼이 직접 사냥한 식량을 가져와 공동 식량을 마련했다.");
            }
        }
        if (!hunter && cargo == 0 && hometown.salvageRemaining >= 2 && n.action == "재건 자재 선별" &&
            n.health >= 30 && Distance(n.position, hometown.timberSite) < 1.5f)
        {
            hometown.timberWork += dt;
            if (hometown.timberWork >= 24)
            {
                hometown.timberWork = 0;
                hometown.salvageRemaining -= 2;
                cargo = 2;
                n.timer = 0;
                event(worker, "work_production", "잔해 자재 두 개를 선별했다. 무크에게 직접 가져가야 한다.");
            }
        }
    }
    if (builder.health <= 0 || builderBlocked)
        return;
    // 공동 재건터 이야기를 마친 뒤에만 실제 주택 보수로 이어감.
    if ((hometown.flags & Repaired) && builder.health >= 70 && map.HometownRepairSteps() > 0)
    {
        if (hometown.foodStock > 0 && hometown.timberStock >= 2)
        {
            Point site = map.HometownRepairSite();
            builder.action = "식량과 자재로 주택 보수";
            builder.reason = "인계된 재고를 소비해 실제 집 외관을 고침";
            MoveHometownNpc(receiver, site, dt);
            if (Distance(builder.position, site) < 1.5f)
            {
                hometown.houseWork += dt;
                if (hometown.houseWork >= 20 && map.RepairHometownHouse())
                {
                    --hometown.foodStock;
                    hometown.timberStock -= 2;
                    hometown.houseWork = 0;
                    ++hometown.houseJobs;
                    event(receiver,
                        "house_repaired",
                        "식량 한 개와 자재 두 개를 사용해 집의 수리 단계를 올렸다.");
                    if (Distance(player, builder.position) < 30)
                        Notice("무크가 집을 보수했습니다. 마을의 모습이 바뀌었습니다.");
                }
            }
        }
        else
        {
            builder.action = "주택 보수용 식량·자재 기다림";
            MoveHometownNpc(receiver, hometown.worksite, dt);
        }
    }
    for (size_t i = 0; i < npcs.size() && hometown.foodStock > 0; ++i)
    {
        auto& n = npcs[i];
        if (n.village != 1 || n.health <= 0 || n.hunger < 20 || clock < hometown.nextMeal[i] ||
            n.relations[receiver] < -10 || builder.relations[static_cast<int>(i)] < -10 ||
            Distance(n.position, hometown.worksite) > 3 || !map.ClearLine(n.position, hometown.worksite))
            continue;
        // 다음 집 보수 몫 한 개를 남겨 배급 때문에 재건이 영구 정체되지 않게 함.
        if (map.HometownRepairSteps() > 0 && hometown.foodStock <= 1)
            break;
        --hometown.foodStock;
        n.hunger = std::max(0.f, n.hunger - 40);
        hometown.nextMeal[i] = clock + 90;
        ++hometown.mealsServed;
        n.relations[receiver] += 1;
        event(static_cast<int>(i), "meal", n.name + "이 공동 식량 한 개를 받아 식사했다.");
    }
}
