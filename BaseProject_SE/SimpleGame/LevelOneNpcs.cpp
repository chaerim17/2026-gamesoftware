#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    bool NpcBodiesOverlap(Point a, Point b)
    {
        float x = ((a.x - b.x) - (a.y - b.y)) * 28 / 58;
        float y = ((a.x - b.x) + (a.y - b.y)) * 15 / 84;
        return x * x + y * y < 1;
    }
}

void LevelOne::PlaceNpcs()
{
    npcs.clear();

    struct Seed
    {
        const char* name;
        const char* role;
        const char* personality;
        const char* goal;
        const char* line;
        Point offset;
        int service;
    };

    const Seed seeds[] = {{"상인 마로",
                              "이동 상인",
                              "신중·신뢰 중시",
                              "피난민에게 물자를 팔고 안전한 교역로 확보",
                              "전쟁 뒤 길이 끊겼소. 가죽 2개를 약초 1개로 바꾸겠소.",
                              {-4, 1},
                              0},
        {"성직자 엘라",
            "성직자",
            "자비·책임감",
            "약초로 부상자 치료",
            "전쟁이 누구 편이었든 상처는 돌봐야 합니다.",
            {4, 1},
            1},
        {"경비 아델",
            "경비",
            "책임감·경계심",
            "상인과 피난민 보호",
            "직접 보지 않은 소문만으로 사람을 베지는 않겠어.",
            {-5, -3},
            2},
        {"사냥꾼 라크",
            "길잡이 사냥꾼",
            "신중·독립적",
            "사냥으로 식량 마련하고 길 조사",
            "계곡 이야기는 들었지만 지금도 안전한지는 몰라.",
            {5, -3},
            3},
        {"전사 타렌",
            "동료 전사",
            "보호 의지·자존심",
            "주민 보호와 위험한 길 정찰",
            "네가 전쟁에 있는 동안 나는 남은 사람들을 지켰다.",
            {-3, 5},
            4},
        {"난민 나린",
            "난민 대표",
            "협력적·현실적",
            "사람들이 먹을 물자 확보",
            "조상의 땅만 믿기보다 오늘 먹을 것을 먼저 구할게요.",
            {3, 5},
            5},
        {"귀환을 기다린 레나",
            "가족 탐색자",
            "다정함·실망·의심",
            "잃어버린 가족의 이동 소식 수집",
            "당신을 기다렸지만 가족은 먼저 떠났어요. 지나간 사람에게 묻고 있어요.",
            {-8, 4},
            6},
        {"협상자 세온",
            "부족 협상자",
            "현실적·타협 중시",
            "교역과 정착의 대안 확보",
            "계곡에만 매달릴 수는 없지. 물자와 조건을 알아보겠어.",
            {8, 4},
            7},
        {"터전지기 하단",
            "계곡 주민",
            "책임감·외부인 경계",
            "계곡 주민의 밭과 물 지키기",
            "이곳은 우리 조상이 묻힌 터전이기도 하다. 함께 살 조건을 이야기해야지.",
            {-7, -5},
            8},
        {"산적 가르",
            "산적",
            "탐욕·위험 회피",
            "교역 물자 약탈",
            "버려진 길의 물자는 강한 사람이 차지하는 법이지.",
            {12, -6},
            9}};
    const int affiliations[] = {2, 0, 2, 1, 3, 3, 1, 0, 4, 2};
    std::vector<std::vector<Point>> slots(map.Villages().size());
    for (size_t v = 0; v < map.Villages().size(); ++v)
    {
        const auto& village = map.Villages()[v];
        Point center = village.center;
        int extent = village.radius > 8 ? 12 : 6;
        int spacing = village.radius > 8 ? 4 : 2;
        float clearRadius = village.radius > 8 ? 6.f : 1.5f;
        for (int y = -extent; y <= extent; y += spacing)
            for (int x = -extent; x <= extent; x += spacing)
            {
                Point point = {center.x + x, center.y + y};
                if (map.CanOccupy(point) && Distance(point, center) > clearRadius)
                    slots[v].push_back(point);
            }
    }
    auto place = [&](const Seed& seed, int village, bool major, int number)
    {
        if (slots[village].empty())
            return;
        Point anchor = major ? map.Workplace(village, seed.service) : map.Villages()[village].center;
        Point desired = {
            anchor.x + seed.offset.x * (major ? .2f : 1.f), anchor.y + seed.offset.y * (major ? .2f : 1.f)};
        auto best = std::min_element(slots[village].begin(),
            slots[village].end(),
            [&](Point a, Point b)
            {
                return Distance(a, desired) < Distance(b, desired);
            });
        Npc n;
        n.home = n.position = n.target = *best;
        slots[village].erase(best);
        n.name = major ? std::string(seed.name)
                       : std::string(map.Villages()[village].name) + " · " + seed.role + " " +
                             std::to_string(number);
        n.role = seed.role;
        n.personality = seed.personality;
        n.goal = seed.goal;
        n.line = seed.line;
        n.service = seed.service;
        n.village = village;
        n.timer = static_cast<float>(npcs.size() % 20) * .1f;
        if (n.service == 1)
            n.supplies = 15;
        if (n.service == 5 && major)
        {
            n.health = 65;
            n.supplies = 1;
        }
        if (!major && n.service == 8)
        {
            n.role = "터전 주민";
            n.goal = "소속 마을의 밭과 물 지키기";
            n.line = "이곳은 우리 삶의 터전입니다.";
        }
        npcs.push_back(std::move(n));
    };
    for (const auto& seed : seeds)
        place(seed, affiliations[seed.service], true, 0);
    const int pattern[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 2};
    for (int v = 0; v < static_cast<int>(map.Villages().size()); ++v)
    {
        int count = 0;
        for (const auto& n : npcs)
            if (n.village == v)
                ++count;
        while (count < 19)
        {
            int role = pattern[count % 10];
            place(seeds[role], v, false, count + 1);
            ++count;
        }
        Seed courier = {"전령",
            "전령",
            "신중·정확한 전달",
            "인접 마을에 소식을 직접 전달",
            "길을 다녀와 들은 소식을 전합니다.",
            {0, 2},
            10};
        place(courier, v, false, 20);
    }
    PlaceVillageGuards();
}

int LevelOne::NearestNpc() const
{
    int result = -1;
    float nearest = 1.8f;
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        if (npcs[i].health <= 0)
            continue;
        float d = Distance(player, npcs[i].position);
        if (d < nearest && map.ClearLine(player, npcs[i].position))
        {
            nearest = d;
            result = static_cast<int>(i);
        }
    }
    return result;
}

void LevelOne::SetNpcTarget(Npc& npc, Point target)
{
    int cell = map.Index(target);
    if (cell < 0 || cell >= LevelMap::Count || !map.Open(cell))
        target = npc.home;
    Point next = map.CanOccupy(target) ? target : map.Center(map.Index(target));
    if (!npc.route.empty() && npc.routeIndex < npc.route.size() && map.Index(npc.target) == map.Index(next))
    {
        npc.target = next;
        npc.route.back() = next;
        return;
    }
    npc.target = next;
    npc.route = map.FindPath(npc.position, next);
    npc.routeIndex = 0;
}

void LevelOne::NpcEvent(const char* type, int actor, int target, Point position, const std::string& text)
{
    if (std::string(type) == "robbery" && actor >= 0 && actor == supplyStory.actors[2])
    {
        npcAftermath.robbed = true;
    }
    if (std::string(type) == "hunt" && actor >= 0 && actor == campStory.actors[2])
        campStory.flags |= 4u;
    WorldEvent event = {nextWorldEvent++, actor, target, clock, type, text, position};
    worldEvents.push_back(event);
    int village = map.VillageAt(position);
    if (village >= 0 && actor >= 0 && target >= 0 && actor != target &&
        actor < static_cast<int>(npcs.size()) && target < static_cast<int>(npcs.size()) &&
        Distance(npcs[actor].position, npcs[target].position) < 12.f)
    {
        if (event.type == "trade")
            StartResidentTalk(village, actor, target, "맡긴 물건은 여기 있소.", "잘 받았소. 고맙소.", true);
        else if (event.type == "heal")
            StartResidentTalk(
                village, actor, target, "상처를 봤으니 오늘은 무리하지 마시오.", "덕분에 한결 낫소.", true);
        else if (event.type == "inquiry")
            StartResidentTalk(village,
                actor,
                target,
                "혹시 지나가는 사람들 소식을 들었소?",
                "새 소식이 들리면 전하겠소.",
                true);
        else if (event.type == "route_report")
            StartResidentTalk(
                village, actor, target, "길목을 돌아보고 왔소.", "어디까지 확인했는지 말해 주시오.", true);
    }
    if (village >= 0)
        moodEvents.push_back({clock, village, type});
    if (worldEvents.size() > 64)
        worldEvents.erase(worldEvents.begin());
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        auto& n = npcs[i];
        if (n.health <= 0 || Distance(n.position, position) > 8 || !map.ClearLine(n.position, position))
            continue;
        n.knownEvent = event.id;
        n.knownEvents.push_back(event.id);
        if (n.knownEvents.size() > 256)
            n.knownEvents.pop_front();
        n.memory = text;
        n.knowledgeSource = "직접 목격";
        n.knowledgeTime = clock;
        n.memoryType = event.type;
        n.knowledgeTravel = 0;
        n.knowledgeVillage = map.VillageAt(n.position);
        bool protector = n.service == 2 || n.service == 4 || n.service == 8;
        if ((protector || (actor == -1 && n.village >= 0)) && event.type == "attack" &&
            actor != static_cast<int>(i) && target >= 0 && npcs[target].service != 9)
        {
            n.relations[actor] -= 20;
            n.timer = 0;
        }
    }
}

void LevelOne::HurtNpc(int target, int actor, int damage)
{
    if (target < 0 || target >= static_cast<int>(npcs.size()) || npcs[target].health <= 0)
        return;
    if (actor == -1 && IsStoryActor(target))
    {
        int role = -1;
        for (int i = 0; i < 3; ++i)
        {
            if (supplyStory.actors[i] == target)
            {
                role = i;
            }
        }
        RememberStory(role, 4);
        if (role == 2)
        {
            int merchant = supplyStory.actors[0];
            if (merchant >= 0 && npcs[merchant].health > 0 &&
                Distance(player, npcs[merchant].position) < 15 &&
                map.ClearLine(player, npcs[merchant].position))
            {
                supplyStory.helped = true;
            }
        }
        else
        {
            supplyStory.broken = true;
            supplyStory.helped = false;
        }
    }
    if (actor >= 0 && npcs[actor].guardDuty)
        npcs[actor].guardAttackAge = 0;
    auto& n = npcs[target];
    if (actor == -1 && lakeEncounter.completed && target == hometown.actors[1] &&
        Distance(lakeEncounter.survivor, n.position) < 8 && map.ClearLine(lakeEncounter.survivor, n.position))
    {
        lakeEncounter.trust = 0;
        lakeEncounter.memory =
            "당신이 저를 구해 줬지만, 저를 돌보던 세라를 공격하는 것도 직접 봤어요. 지금은 믿기 어려워요.";
    }
    n.health = std::max(0, n.health - std::max(1, damage));
    n.relations[actor] -= 25;
    n.timer = 0;
    std::string attacker = actor == -1 ? "플레이어" : npcs[actor].name;
    ShowPopup(n.position, std::to_string(damage), {1, .5f, .3f});
    NpcEvent("attack", actor, target, n.position, attacker + "이 " + n.name + " 공격");
    if (actor == -1 && n.guardDuty)
        AlertVillageGuards(n.village, player);
    if (n.health == 0)
    {
        n.action = "사망";
        n.reason = "공격으로 사망";
        n.walking = false;
        NpcEvent("death", actor, target, n.position, std::string(n.name) + " 사망 — 가해자: " + attacker);
    }
}

// 실제 위치 변화로 보행 상태를 한 번에 갱신함. 고향·일반·스토리·상인이 공유함.
void LevelOne::RecordNpcMovement(Npc& npc, Point previous)
{
    Point actual = {npc.position.x - previous.x, npc.position.y - previous.y};
    float moved = Distance(previous, npc.position);
    npc.walking = moved > .001f;
    npc.gait += NpcWalking::ScreenDistance(actual.x, actual.y);
    npc.knowledgeTravel += moved;
    npc.walkDiagonal = npc.walking ? Renderer::WalkingDiagonal(actual) : -1;
    if (npc.walking)
        npc.direction = Renderer::WalkingFacing(actual);
}

void LevelOne::UpdateNpcs(float dt)
{
    while (!moodEvents.empty() && clock - moodEvents.front().time > 60)
        moodEvents.pop_front();
    std::vector<int> approaching(npcs.size(), 0);
    std::vector<int> hunting(enemies.size(), 0);
    for (const auto& npc : npcs)
    {
        if (npc.health > 0 && npc.targetEnemy >= 0 && npc.targetEnemy < static_cast<int>(enemies.size()))
            ++hunting[npc.targetEnemy];
    }
    for (const auto& npc : npcs)
    {
        if (npc.health > 0 && npc.targetNpc >= 0 && npc.targetNpc < static_cast<int>(npcs.size()))
            ++approaching[npc.targetNpc];
    }
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        auto& n = npcs[i];
        int reservedContact = n.targetNpc;
        int reservedEnemy = n.targetEnemy;
        if (IsStoryActor(static_cast<int>(i)) || IsHometownActor(static_cast<int>(i)))
        {
            continue;
        }
        if (static_cast<int>(i) == caravan.merchant && caravan.stage != CaravanStage::Absent)
        {
            continue;
        }
        n.walking = false;
        if (n.health <= 0)
        {
            n.action = "사망";
            continue;
        }
        n.guardAttackAge += dt;
        n.timer -= dt;
        if (n.service == 10 && n.travelVillage >= 0 &&
            Distance(n.position, map.Villages()[n.travelVillage].center) <= 2)
            n.courierStay = std::max(0.f, n.courierStay - dt);
        n.cooldown = std::max(0.f, n.cooldown - dt);
        n.hunger = std::min(100.f, n.hunger + dt * .5f);
        bool fighter = n.service == 2 || n.service == 3 || n.service == 4 || n.service == 8 || n.service == 9;
        if (n.hunger > 20 &&
            n.supplies > (IsValleyActor(static_cast<int>(i))                              ? 2
                             : IsSettlementActor(static_cast<int>(i))                     ? 1
                             : IsCampActor(static_cast<int>(i))                           ? 2
                             : n.communityRole >= 0 && !IsStoryActor(static_cast<int>(i)) ? 3
                                                                                          : 0))
        {
            --n.supplies;
            n.hunger = 0;
        }
        if (n.communityRole < 0 && !IsCampActor(static_cast<int>(i)) && !IsMarketActor(static_cast<int>(i)) &&
            !IsSettlementActor(static_cast<int>(i)) && !IsValleyActor(static_cast<int>(i)) &&
            !IsVillageCourier(static_cast<int>(i)) && n.targetNpc >= 0 && n.contactUntil > 0 &&
            clock >= n.contactUntil)
        {
            FinishNpcContact(static_cast<int>(i));
        }
        if (n.timer <= 0)
        {
            n.timer = 2.f;
            n.targetNpc = -2;
            n.targetEnemy = -1;
            int hostile = -2;
            float closest = 12;
            for (const auto& relation : n.relations)
            {
                if (relation.second >= -10)
                    continue;
                Point position;
                if (relation.first == -1)
                {
                    if (health <= 0)
                        continue;
                    position = player;
                }
                else
                {
                    if (npcs[relation.first].health <= 0)
                        continue;
                    position = npcs[relation.first].position;
                }
                float d = Distance(n.position, position);
                if (d < closest && map.ClearLine(n.position, position))
                {
                    closest = d;
                    hostile = relation.first;
                }
            }
            if (PlanVillageGuard(static_cast<int>(i), hostile))
            {
            }
            else if (n.health < 30 || (hostile != -2 && !fighter))
            {
                n.action = "도주·안전 확보";
                n.reason = n.health < 30 ? "부상으로 전투 불가능" : "적대 인물 목격";
                SetNpcTarget(n, n.village >= 0 ? map.Villages()[n.village].center : n.home);
            }
            else if (hostile == -2 && n.travelVillage >= 0 &&
                     Distance(n.position, map.Villages()[n.travelVillage].center) > 2)
            {
                n.action = n.service == 10 ? "소문 운반·마을 간 이동" : "마을 간 가족 행방 추적";
                n.reason = n.service == 10 ? "직접 이동 후 주민에게 소식 전달"
                                           : "만난 사람에게 질문 후 다음 거점 탐색";
                SetNpcTarget(n, map.Villages()[n.travelVillage].center);
            }
            else if (hostile != -2)
            {
                n.targetNpc = hostile;
                n.action = "적대 인물 대응";
                n.reason = "공격 경험 또는 직접 목격한 피해";
                SetNpcTarget(n, hostile == -1 ? player : npcs[hostile].position);
            }
            else if (PlanHometownLabor(static_cast<int>(i)))
            {
            }
            else if (PlanNorthwestTrade(static_cast<int>(i)))
            {
            }
            else if (PlanVillageLink(static_cast<int>(i)))
            {
            }
            else if (PlanValleyNpc(static_cast<int>(i)))
            {
            }
            else if (PlanSettlementNpc(static_cast<int>(i)))
            {
            }
            else if (PlanMarketNpc(static_cast<int>(i)))
            {
            }
            else if (PlanCampNpc(static_cast<int>(i)))
            {
            }
            else if (PlanCommunityNpc(static_cast<int>(i)))
            {
                // Named relationships choose a physical meeting before ordinary work.
            }
            else if (n.service == 10 && n.courierStay <= 0)
            {
                int current = map.VillageAt(n.position);
                if (current < 0)
                {
                    float nearestVillage = 1000000;
                    for (int village = 0; village < static_cast<int>(map.Villages().size()); ++village)
                    {
                        float distance = Distance(n.position, map.Villages()[village].center);
                        if (distance < nearestVillage)
                        {
                            nearestVillage = distance;
                            current = village;
                        }
                    }
                }
                auto adjacent = map.AdjacentVillages(current);
                if (adjacent.size() > 1)
                    adjacent.erase(std::remove(adjacent.begin(), adjacent.end(), n.courierPreviousVillage),
                        adjacent.end());
                if (adjacent.empty())
                    continue;
                size_t next = (i + static_cast<size_t>(n.rumorsDelivered) + static_cast<size_t>(clock / 45)) %
                              adjacent.size();
                n.travelVillage = adjacent[next];
                n.courierPreviousVillage = current;
                n.courierStay = 8;
                n.action = "소문 운반·마을 간 이동";
                n.reason = "근접 대면 전달을 위해 다음 마을로 출발";
                SetNpcTarget(n, map.Villages()[n.travelVillage].center);
            }
            else
            {
                // Targets are selected from current role and observed surroundings.
                float range = 14;
                for (size_t j = 0; j < enemies.size(); ++j)
                {
                    const auto& e = enemies[j];
                    float d = Distance(n.position, e.position);
                    bool hunt = n.service == 3 && (n.dailyStop == 1 || n.dailyStop == 2) && n.supplies < 10;
                    Point huntingArea = n.dailyReady ? n.dailySpots[n.dailyStop] : n.home;
                    hunt = hunt && Distance(e.position, huntingArea) < 14;
                    bool protect = (n.service == 2 || n.service == 4 || n.service == 8) && d < 7 &&
                                   Distance(e.position, huntingArea) < 10;
                    int assigned = hunting[j] - (reservedEnemy == static_cast<int>(j) ? 1 : 0);
                    if ((hunt || protect) && assigned < 2 && !e.dead && d < range &&
                        map.ClearLine(n.position, e.position))
                    {
                        range = d;
                        n.targetEnemy = static_cast<int>(j);
                    }
                }
                if (n.targetEnemy >= 0)
                {
                    n.action = n.service == 3 ? "사냥·식량 확보" : "위협 제거";
                    n.reason = "인근 맹수를 직접 발견";
                    SetNpcTarget(n, enemies[n.targetEnemy].position);
                }
                else
                {
                    int contact = -1;
                    float distance = 1e9f;
                    for (size_t j = 0; j < npcs.size(); ++j)
                    {
                        const auto& t = npcs[j];
                        if (i == j || t.health <= 0 || (t.guardDuty && n.service != 10) ||
                            (n.communityRole < 0 &&
                                (clock < n.nextSocial ||
                                    (n.service != 10 && !(n.dailyStop == 3 && n.routinePhase == 1) &&
                                        n.contactUntil <= clock))))
                            continue;
                        if (n.contactUntil > clock && n.lastContact >= 0 &&
                            n.lastContact != static_cast<int>(j))
                            continue;
                        float separation = Distance(n.position, t.position);
                        if (separation > 12 || !map.ClearLine(n.position, t.position))
                            continue;
                        int waiting = approaching[j] - (reservedContact == static_cast<int>(j) ? 1 : 0);
                        if (waiting >= 1 || t.targetNpc == static_cast<int>(i))
                            continue;
                        if (n.service == 8 && t.village != n.village)
                            continue;
                        auto rel = n.relations.find(static_cast<int>(j));
                        if (rel != n.relations.end() && rel->second < -10)
                            continue;
                        bool wanted =
                            n.service == 10
                                ? n.knownEvent > 0 && n.knowledgeTravel >= 4 &&
                                      std::find(t.knownEvents.begin(), t.knownEvents.end(), n.knownEvent) ==
                                          t.knownEvents.end()
                            : n.service == 1 ? n.supplies > 0 && t.health < 90
                            : n.service == 0 ? n.supplies > 0 && t.supplies < 3 && t.coins >= 2
                            : n.service == 5 || n.service == 7
                                ? n.supplies < 3 && n.coins >= 2 && t.service == 0 && t.supplies > 0
                            : n.service == 9 ? t.service == 0 && t.coins > 0
                            : n.service == 6
                                ? (t.service == 0 || t.service == 3 || t.service == 7 || t.service == 8) &&
                                      (n.lastContact != static_cast<int>(j) || clock >= n.nextSocial + 30)
                                : false;
                        float d = Distance(n.position, t.position);
                        if (wanted && d < distance)
                        {
                            distance = d;
                            contact = static_cast<int>(j);
                        }
                    }
                    if (contact >= 0)
                    {
                        n.targetNpc = contact;
                        n.action = n.service == 10  ? "마을 소식 수집·전달"
                                   : n.service == 1 ? "부상자 찾아 이동"
                                   : n.service == 9 ? "교역로 약탈"
                                   : n.service == 6 ? "가족 소식 수집"
                                   : n.service == 2 || n.service == 4 || n.service == 8 ? "주민 호위"
                                                                                        : "물자 교섭·거래";
                        n.reason = n.goal;
                        if (n.lastContact != contact || n.contactUntil <= clock)
                        {
                            n.contactUntil = clock + 18;
                        }
                        n.lastContact = contact;
                        SetNpcTarget(n, NpcMeetingPoint(static_cast<int>(i), contact));
                    }
                    else
                    {
                        SetNpcRoutine(static_cast<int>(i));
                    }
                }
            }
        }
        int talkPartner = ResidentTalkPartner(static_cast<int>(i));
        if (talkPartner >= 0)
        {
            Point other = npcs[talkPartner].position;
            n.direction = Renderer::WalkingFacing({other.x - n.position.x, other.y - n.position.y});
            continue;
        }
        // Move along a field rebuilt at most once per decision interval.
        bool meeting = n.targetNpc >= 0 && n.relations[n.targetNpc] >= -10 &&
                       Distance(n.position, npcs[n.targetNpc].position) <= 1.7f &&
                       map.ClearLine(n.position, npcs[n.targetNpc].position);
        if (!meeting && Distance(n.position, n.target) > .4f)
        {
            while (n.routeIndex < n.route.size() && Distance(n.position, n.route[n.routeIndex]) < .12f)
                ++n.routeIndex;
            Point next = n.routeIndex < n.route.size() ? n.route[n.routeIndex] : n.position;
            Point direction = Normalize({next.x - n.position.x, next.y - n.position.y});
            // 경유점 도착을 방해하는 역방향 밀어내기 없이 경로를 먼저 따라감.
            float step = std::min(Distance(n.position, next), NpcWalking::Step(direction.x, direction.y, dt));
            Point old = n.position, x = {n.position.x + direction.x * step, n.position.y};
            if (map.CanOccupy(x))
                n.position = x;
            Point y = {n.position.x, n.position.y + direction.y * step};
            if (map.CanOccupy(y))
                n.position = y;
            RecordNpcMovement(n, old);
        }
        if (n.cooldown <= 0 && n.action != "도주·안전 확보")
        {
            if (n.targetEnemy >= 0)
            {
                auto& e = enemies[n.targetEnemy];
                if (!e.dead && Distance(n.position, e.position) < 2.1f &&
                    map.ClearLine(n.position, e.position))
                {
                    n.guardAttackAge = 0;
                    e.health -= 16;
                    e.flash = .18f;
                    n.cooldown = 1.2f;
                    if (e.health <= 0)
                    {
                        e.dead = true;
                        e.respawn = 2;
                        if (static_cast<int>(i) == hometown.laborHunter)
                        {
                            hometown.foodCargo += 2;
                            n.targetEnemy = -1;
                            n.timer = 0;
                        }
                        else
                            n.supplies = std::min(30, n.supplies + 2);
                        NpcEvent("hunt",
                            static_cast<int>(i),
                            -2,
                            e.position,
                            std::string(n.name) + "이 사냥으로 식량 확보");
                    }
                }
            }
            else if (n.targetNpc == -1 && fighter && health > 0 && !PlayerOnLookout() &&
                     Distance(n.position, player) < 2 && map.ClearLine(n.position, player))
            {
                if (immunity <= 0)
                {
                    health = std::max(0, health - std::max(1, 12 - progress.Defense()));
                    immunity = .35f;
                    NpcEvent(
                        "attack", static_cast<int>(i), -1, player, std::string(n.name) + "이 플레이어 공격");
                }
                n.guardAttackAge = 0;
                n.cooldown = 1.2f;
            }
            else if (n.targetNpc >= 0)
            {
                int target = n.targetNpc;
                auto& t = npcs[target];
                if (t.health > 0 && Distance(n.position, t.position) < 2.1f &&
                    map.ClearLine(n.position, t.position))
                {
                    n.cooldown = 3;
                    auto relation = n.relations.find(target);
                    if (relation != n.relations.end() && relation->second < -10 && fighter)
                        HurtNpc(target, static_cast<int>(i), 14);
                    else if (VillageLinkContact(static_cast<int>(i), target) ||
                             ValleyContact(static_cast<int>(i), target) ||
                             SettlementContact(static_cast<int>(i), target) ||
                             MarketContact(static_cast<int>(i), target) ||
                             CampContact(static_cast<int>(i), target) ||
                             CommunityContact(static_cast<int>(i), target))
                    {
                    }
                    else if (n.service == 9)
                    {
                        int stolen = std::min(4, t.coins);
                        t.coins -= stolen;
                        n.coins += stolen;
                        HurtNpc(target, static_cast<int>(i), 8);
                        NpcEvent("robbery",
                            static_cast<int>(i),
                            target,
                            t.position,
                            std::string(n.name) + "이 " + t.name + "의 물자 대금 약탈");
                    }
                    else if (n.service == 1 && t.health < 100 && n.supplies > 0)
                    {
                        --n.supplies;
                        t.health = std::min(100, t.health + 20);
                        t.relations[static_cast<int>(i)] += 5;
                        NpcEvent("heal",
                            static_cast<int>(i),
                            target,
                            t.position,
                            std::string(n.name) + "이 " + t.name + " 치료");
                    }
                    else if (n.service == 0 || n.service == 5 || n.service == 7)
                    {
                        Npc& seller = n.service == 0 ? n : t;
                        Npc& buyer = n.service == 0 ? t : n;
                        if (seller.supplies > 0 && buyer.coins >= 2 && buyer.supplies < 5)
                        {
                            --seller.supplies;
                            ++buyer.supplies;
                            seller.coins += 2;
                            buyer.coins -= 2;
                            n.relations[target] += 1;
                            t.relations[static_cast<int>(i)] += 1;
                            NpcEvent("trade",
                                static_cast<int>(i),
                                target,
                                t.position,
                                std::string(seller.name) + "이 " + buyer.name + "에게 식량 판매");
                        }
                    }
                    if (n.service == 6)
                    {
                        NpcEvent("inquiry",
                            static_cast<int>(i),
                            target,
                            t.position,
                            std::string(n.name) + "이 " + t.name + "에게 북쪽으로 피난한 가족의 행방을 질문");
                        int current = map.VillageAt(n.position);
                        if (current < 0)
                            current = n.village;
                        auto adjacent = map.AdjacentVillages(current);
                        if (!adjacent.empty())
                        {
                            n.journeyStep = (n.journeyStep + 1) % static_cast<int>(adjacent.size());
                            n.travelVillage = adjacent[n.journeyStep];
                        }
                        n.timer = 0;
                        n.cooldown = 15;
                    }
                    ShareRumor(static_cast<int>(i), target);
                    ShareRumor(target, static_cast<int>(i));
                    if (n.communityRole < 0 && !IsCampActor(static_cast<int>(i)) &&
                        !IsMarketActor(static_cast<int>(i)) && !IsSettlementActor(static_cast<int>(i)) &&
                        !IsValleyActor(static_cast<int>(i)) && !IsVillageCourier(static_cast<int>(i)) &&
                        (relation == n.relations.end() || relation->second >= -10))
                    {
                        FinishNpcContact(static_cast<int>(i));
                    }
                }
            }
        }
        if (reservedEnemy >= 0 && reservedEnemy < static_cast<int>(hunting.size()))
            --hunting[reservedEnemy];
        if (n.targetEnemy >= 0 && n.targetEnemy < static_cast<int>(hunting.size()))
            ++hunting[n.targetEnemy];
        if (reservedContact >= 0 && reservedContact < static_cast<int>(approaching.size()))
            --approaching[reservedContact];
        if (n.targetNpc >= 0 && n.targetNpc < static_cast<int>(approaching.size()))
            ++approaching[n.targetNpc];
        // Nearby beasts can fight an NPC without attributing their kills to the player.
        for (auto& e : enemies)
        {
            if (!e.dead && !e.caravanWolf && e.villageThreat != 3 && e.villageThreat != 4 &&
                e.towerGuard < 0 && e.cooldown <= 0 && Distance(e.position, n.position) < 1.5f &&
                map.ClearLine(e.position, n.position))
            {
                e.cooldown = 1.5f;
                n.health = std::max(0, n.health - 5);
                n.timer = 0;
                NpcEvent(n.health == 0 ? "death" : "beast_attack",
                    -2,
                    static_cast<int>(i),
                    n.position,
                    std::string(n.name) + (n.health == 0 ? "이 맹수에게 사망" : "이 맹수에게 공격당함"));
                if (n.health == 0)
                {
                    n.action = "사망";
                    n.reason = "맹수 공격";
                    break;
                }
            }
        }
    }
}

void LevelOne::ShareRumor(int carrier, int receiver)
{
    auto& source = npcs[carrier];
    auto& target = npcs[receiver];
    if (source.health <= 0 || target.health <= 0 || source.knownEvent <= 0 || source.knowledgeTravel < 4)
        return;
    if (std::find(target.knownEvents.begin(), target.knownEvents.end(), source.knownEvent) !=
        target.knownEvents.end())
        return;
    if (Distance(source.position, target.position) > 2.1f || !map.ClearLine(source.position, target.position))
        return;
    rumorDeliveries.push_back({source.knownEvent,
        carrier,
        receiver,
        source.knowledgeVillage,
        map.VillageAt(target.position),
        clock,
        source.knowledgeTravel});
    if (rumorDeliveries.size() > 64)
        rumorDeliveries.erase(rumorDeliveries.begin());
    ++source.rumorsDelivered;
    UiAmbientLine(carrier, "전언: " + source.memory);
    target.knownEvent = source.knownEvent;
    target.knownEvents.push_back(source.knownEvent);
    if (target.knownEvents.size() > 256)
        target.knownEvents.pop_front();
    target.memory = source.memory;
    target.memoryType = source.memoryType;
    target.knowledgeTime = source.knowledgeTime;
    target.knowledgeSource = source.name + "의 전언";
    target.knowledgeVillage = map.VillageAt(target.position);
    target.knowledgeTravel = 0;
}

void LevelOne::BeginCommunity()
{
    namedNpcs.fill(-1);
    const char* names[] = {"상인 마로",
        "성직자 엘라",
        "경비 아델",
        "사냥꾼 라크",
        "전사 타렌",
        "난민 나린",
        "귀환을 기다린 레나",
        "협상자 세온",
        "터전지기 하단",
        "산적 가르"};
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        for (int role = 0; role < 10; ++role)
        {
            if (npcs[i].name == names[role])
            {
                namedNpcs[role] = static_cast<int>(i);
                npcs[i].communityRole = role;
            }
        }
    }
    const auto& data = progress.communityData;
    doanDelivered = data[0] == 1 && data[127] == 1;
    bool valid = data[0] == 1;
    int record = 0;
    for (int role : {1, 2, 3, 5, 6, 7, 8})
    {
        int base = 1 + record++ * 18;
        float x, y, hunger;
        std::memcpy(&x, &data[base + 3], 4);
        std::memcpy(&y, &data[base + 4], 4);
        std::memcpy(&hunger, &data[base + 6], 4);
        valid = valid && namedNpcs[role] >= 0 && data[base] <= 100 && data[base + 1] <= 100 &&
                data[base + 2] <= 100000 && data[base + 5] <= 2 && std::isfinite(x) && std::isfinite(y) &&
                std::fabs(x) < LevelMap::Width * .5f && std::fabs(y) < LevelMap::Height * .5f &&
                std::isfinite(hunger) && hunger >= 0 && hunger <= 100;
        for (int j = 7; j < 18; ++j)
        {
            valid = valid && data[base + j] <= 200;
        }
    }
    record = 0;
    for (int role : {1, 2, 3, 5, 6, 7, 8})
    {
        int base = 1 + record++ * 18;
        if (namedNpcs[role] < 0)
        {
            continue;
        }
        auto& n = npcs[namedNpcs[role]];
        n.personalGoal = n.goal;
        if (valid)
        {
            n.health = data[base];
            n.supplies = data[base + 1];
            n.coins = data[base + 2];
            Point position;
            std::memcpy(&position.x, &data[base + 3], 4);
            std::memcpy(&position.y, &data[base + 4], 4);
            if (map.CanOccupy(position))
            {
                n.position = n.target = position;
            }
            n.communityStage = data[base + 5];
            std::memcpy(&n.hunger, &data[base + 6], 4);
            n.relations[-1] = static_cast<int>(data[base + 7]) - 100;
            for (int j = 0; j < 10; ++j)
            {
                if (namedNpcs[j] >= 0)
                {
                    n.relations[namedNpcs[j]] = static_cast<int>(data[base + 8 + j]) - 100;
                }
            }
        }
        n.personalMemory = "아직 맡은 일을 마치지 못했다.";
        if (n.communityStage > 0)
        {
            switch (role)
            {
                case 1:
                    n.personalMemory = "나린을 직접 치료했다.";
                    break;
                case 2:
                    n.personalMemory = "엘라를 직접 따라잡아 치료 여정의 호위를 맡았다.";
                    break;
                case 3:
                    n.personalMemory = "나린에게 사냥 식량을 건넸다.";
                    break;
                case 5:
                    n.personalMemory = n.communityStage == 2 ? "세온에게 하단과의 정착 합의 소식을 들었다."
                                                             : "엘라에게 치료 물자를 나누었다.";
                    break;
                case 6:
                    n.personalMemory = n.communityStage == 1
                                           ? "라크에게 가족의 피난 목격담을 들었다."
                                           : "나린에게 가족의 계곡행 전언을 확인했다. 생사는 아직 모른다.";
                    break;
                case 7:
                    n.personalMemory = n.communityStage == 1
                                           ? "나린에게 공동 물자 두 개를 받았다."
                                           : "하단에게 물자를 건네고 공동 정착 약속을 맺었다.";
                    break;
                case 8:
                    n.personalMemory = "세온의 물자를 받고 피난민과 터전을 함께 돌보기로 했다.";
                    break;
            }
        }
    }
}

void LevelOne::SnapshotCommunity()
{
    auto& data = progress.communityData;
    data.fill(0);
    data[0] = 1;
    data[127] = doanDelivered ? 1u : 0u;
    int record = 0;
    for (int role : {1, 2, 3, 5, 6, 7, 8})
    {
        int base = 1 + record++ * 18;
        if (namedNpcs[role] < 0)
        {
            data[0] = 0;
            continue;
        }
        const auto& n = npcs[namedNpcs[role]];
        data[base] = n.health;
        data[base + 1] = n.supplies;
        data[base + 2] = n.coins;
        std::memcpy(&data[base + 3], &n.position.x, 4);
        std::memcpy(&data[base + 4], &n.position.y, 4);
        data[base + 5] = n.communityStage;
        std::memcpy(&data[base + 6], &n.hunger, 4);
        auto relation = [&](int target)
        {
            auto it = n.relations.find(target);
            return std::clamp(it == n.relations.end() ? 0 : it->second, -100, 100) + 100;
        };
        data[base + 7] = relation(-1);
        for (int j = 0; j < 10; ++j)
        {
            data[base + 8 + j] = namedNpcs[j] < 0 ? 100 : relation(namedNpcs[j]);
        }
    }
}

bool LevelOne::PlanCommunityNpc(int index)
{
    auto& n = npcs[index];
    int role = n.communityRole, partner = -1;
    if (role < 0 || role == 0 || role == 4 || role == 9)
    {
        return false;
    }
    bool settled =
        (role == 3 && n.communityStage > 0) || (role == 6 && n.communityStage >= 2) ||
        (role == 5 && n.communityStage >= 2) || (role == 8 && n.communityStage >= 2) ||
        (role == 7 && npcAftermath.agreementReported) ||
        (role == 1 && n.communityStage > 0 && namedNpcs[5] >= 0 && npcs[namedNpcs[5]].health >= 90);
    if (role == 2 || role == 3 || role == 8)
    {
        float nearest = 10;
        for (size_t j = 0; j < enemies.size(); ++j)
        {
            const auto& enemy = enemies[j];
            float distance = Distance(n.position, enemy.position);
            if (!enemy.dead && distance < nearest && map.ClearLine(n.position, enemy.position) &&
                (role != 3 || n.supplies < 10) &&
                (!settled ||
                    Distance(enemy.position, n.dailyReady ? n.dailySpots[n.dailyStop] : n.home) < 14))
            {
                nearest = distance;
                n.targetEnemy = static_cast<int>(j);
            }
        }
        if (n.targetEnemy >= 0)
        {
            n.action = role == 3 ? "사냥·공동 식량 확보" : "동료 주변의 맹수 저지";
            n.reason = "함께할 사람을 지키기 위해 직접 발견한 위협에 대응한다.";
            SetNpcTarget(n, enemies[n.targetEnemy].position);
            return true;
        }
    }
    if (PlanNpcAftermath(index))
    {
        return true;
    }
    if (settled)
    {
        n.personalGoal = role == 3   ? "나린에게 식량을 전달했으니 자기 사냥터를 돌며 다음 식량을 마련한다."
                         : role == 6 ? "확인한 가족 전언을 정리하며 다음 여정을 준비한다."
                         : role == 1 ? "치료를 마쳤으니 자기 치료터와 약초 채집터를 돌본다."
                                     : "동료와 맡은 일을 마쳤으니 거처와 작업 구역을 돌본다.";
        SetNpcRoutine(index);
        return true;
    }
    if (PlanHometownVisitor(index))
    {
        return true;
    }
    if (role == 1 && n.supplies <= 3 && supplyStory.campStock > 0 && Distance(n.position, map.Camp()) < 8)
    {
        int taken = std::min(2, supplyStory.campStock);
        supplyStory.campStock -= taken;
        n.supplies += taken;
    }
    switch (role)
    {
        case 1:
            partner = 5;
            n.personalGoal = "나린을 치료하고 피난민을 위한 약초를 확보한다.";
            break;
        case 2:
            partner = 1;
            n.personalGoal = "치료하러 떠난 엘라를 곁에서 지킨다.";
            break;
        case 3:
            n.personalGoal = "사냥한 식량을 나린에게 가져다준다.";
            if (n.supplies < 3 && n.communityStage == 0)
            {
                return false;
            }
            partner = 5;
            break;
        case 5:
            partner = 1;
            n.personalGoal = "엘라에게 약초를 나누고 세온의 정착 협상을 준비한다.";
            break;
        case 6:
            partner = n.communityStage == 0 ? 3 : 5;
            n.personalGoal = n.communityStage < 2 ? "라크의 목격담을 나린에게 직접 확인한다."
                                                  : "나린 곁에 머물며 가족 소식을 기다린다.";
            break;
        case 7:
            partner = n.communityStage == 0 ? 5 : 8;
            n.personalGoal = n.communityStage < 2 ? "나린의 물자로 하단과 정착 조건을 협의한다."
                                                  : "하단과 맺은 약속을 나린에게 직접 전한다.";
            if (n.communityStage == 2)
            {
                partner = 5;
            }
            break;
        case 8:
            n.personalGoal = "계곡을 지키며 세온이 약속한 공동 물자를 기다린다.";
            n.action = n.communityStage == 2 ? "합의한 정착지 경계" : "협상 상대를 기다리며 경계";
            n.reason = "물자를 직접 받아야 정착 약속을 받아들인다.";
            SetNpcTarget(n, n.home);
            return true;
    }
    int target = partner < 0 ? -1 : namedNpcs[partner];
    if (target < 0)
    {
        return false;
    }
    const auto& t = npcs[target];
    bool sees = Distance(n.position, t.position) < 12 && map.ClearLine(n.position, t.position);
    // 먼 곳에서는 상대의 실시간 위치 대신 미리 알고 있는 약속 장소로 감.
    n.targetNpc = sees ? target : -2;
    n.travelVillage = -1;
    n.action = sees ? "동료와 대면·약속 이행" : "동료의 거처로 이동";
    n.reason = t.name + "과 직접 만나 맡은 일을 해결한다.";
    if (sees && t.health <= 0)
    {
        n.targetNpc = -2;
        n.action = "동료를 잃고 귀환";
        n.personalMemory = t.name + "의 죽음을 직접 확인했다.";
        SetNpcTarget(n, n.home);
    }
    else
    {
        Point meeting = role == 5 ? n.home : t.home;
        if ((role == 2 || (role == 6 && n.communityStage == 0)) && namedNpcs[5] >= 0)
        {
            meeting = npcs[namedNpcs[5]].home;
        }
        SetNpcTarget(n, sees ? NpcMeetingPoint(index, target) : meeting);
    }
    return true;
}

bool LevelOne::CommunityContact(int index, int target)
{
    auto& n = npcs[index];
    auto& t = npcs[target];
    int role = n.communityRole;
    if (role < 0 || role == 0 || role == 4 || role == 9)
    {
        return false;
    }
    bool changed = false;
    if (role == 2 && t.communityRole == 1 && n.communityStage == 0)
    {
        n.personalMemory = "엘라를 직접 따라잡아 치료 여정의 호위를 맡았다.";
        changed = true;
    }
    else if (role == 1 && t.communityRole == 5 && t.health < 90 && n.supplies > 0)
    {
        --n.supplies;
        t.health = std::min(100, t.health + 20);
        changed = true;
        n.personalMemory = "나린을 직접 치료했다. 부족한 약초는 함께 마련한다.";
    }
    else if (role == 5 && t.communityRole == 1)
    {
        if (n.communityStage == 0 && n.supplies > 1 && t.supplies < 99)
        {
            --n.supplies;
            ++t.supplies;
            changed = true;
            n.personalMemory = "엘라에게 공동 보급을 나누어 치료를 부탁했다.";
        }
    }
    else if (role == 3 && t.communityRole == 5 && n.communityStage == 0 && n.supplies >= 3 &&
             t.supplies <= 98)
    {
        n.supplies -= 2;
        t.supplies += 2;
        changed = true;
        n.personalMemory = "나린에게 사냥 식량을 건네고 레나에게 전할 목격담을 정리했다.";
    }
    else if (role == 6 && ((n.communityStage == 0 && t.communityRole == 3) ||
                              (n.communityStage == 1 && t.communityRole == 5)))
    {
        changed = true;
        n.personalMemory =
            n.communityStage == 0
                ? "라크에게 가족이 피난민 무리와 함께 이동했다는 목격담을 들었다."
                : "나린에게 가족이 이곳을 거쳐 계곡으로 향했다는 전언을 확인했다. 생사는 아직 모른다.";
    }
    else if (role == 7 && n.communityStage == 0 && t.communityRole == 5 && t.supplies >= 2 &&
             n.supplies <= 98)
    {
        t.supplies -= 2;
        n.supplies += 2;
        changed = true;
        n.personalMemory = "나린에게 정착 협상에 쓸 공동 물자 두 개를 받았다.";
    }
    else if (role == 7 && n.communityStage == 1 && t.communityRole == 8 && n.supplies >= 2 &&
             t.supplies <= 98)
    {
        n.supplies -= 2;
        t.supplies += 2;
        t.communityStage = 2;
        t.personalMemory = "세온이 약속한 물자를 직접 전달했다. 피난민과 터전을 함께 돌보기로 했다.";
        changed = true;
        n.personalMemory = "하단에게 물자를 건네고 공동 정착 약속을 맺었다. 나린에게 돌아가 알린다.";
    }
    else if (role == 7 && n.communityStage == 2 && t.communityRole == 5 && t.communityStage < 2)
    {
        t.communityStage = 2;
        t.personalMemory = "세온에게 하단과의 정착 합의 소식을 직접 들었다.";
        n.personalMemory = "나린에게 합의를 전했다. 하단의 터전을 함께 지킬 약속이 남았다.";
        changed = true;
    }
    if (changed)
    {
        n.communityStage = std::min(2, n.communityStage + 1);
        n.relations[target] = std::min(100, n.relations[target] + 8);
        t.relations[index] = std::min(100, t.relations[index] + 8);
        n.timer = 0;
        n.cooldown = 10;
        NpcEvent("cooperation", index, target, n.position, n.name + ": " + n.personalMemory);
        Save();
    }
    ShareRumor(index, target);
    ShareRumor(target, index);
    return true;
}

void LevelOne::UpdateCommunity()
{
    if (doanDelivered || caravan.stage != CaravanStage::Arrived || caravan.merchant < 0 || namedNpcs[0] < 0)
    {
        return;
    }
    auto& doan = npcs[caravan.merchant];
    auto& maro = npcs[namedNpcs[0]];
    if (doan.health <= 0 || maro.health <= 0 || doan.supplies < 2 || maro.supplies > 98 ||
        Distance(doan.position, maro.position) > 4.f || !map.ClearLine(doan.position, maro.position))
    {
        return;
    }
    doan.supplies -= 2;
    maro.supplies += 2;
    doanDelivered = true;
    doan.personalMemory = "구한 짐수레의 물자를 마로에게 직접 건넸다.";
    doan.line = "마로에게 물자를 넘겼소. 당신이 열어 준 길 덕분이오.";
    NpcEvent("cooperation",
        caravan.merchant,
        namedNpcs[0],
        doan.position,
        "도안이 짐수레 물자를 마로에게 전달하여 교역 재고를 보탰다.");
    Save();
}

Point LevelOne::NpcMeetingPoint(int npc, int target) const
{
    Point center = npcs[target].position;
    for (int slot = 0; slot < 12; ++slot)
    {
        float angle = static_cast<float>((slot + npc * 5) % 12) * 6.2831853f / 12;
        Point point = {center.x + std::cos(angle) * 1.95f, center.y + std::sin(angle) * 1.95f};
        if (!map.CanOccupy(point) || !map.ClearLine(point, center))
            continue;
        bool occupied = false;
        for (size_t j = 0; j < npcs.size(); ++j)
        {
            if (static_cast<int>(j) != npc && npcs[j].health > 0 &&
                (NpcBodiesOverlap(npcs[j].position, point) ||
                    (npcs[j].targetNpc == target && NpcBodiesOverlap(npcs[j].target, point))))
                occupied = true;
        }
        if (!occupied)
            return point;
    }
    return npcs[npc].position;
}

void LevelOne::FinishNpcContact(int index)
{
    auto& n = npcs[index];
    n.lastContact = n.targetNpc;
    n.targetNpc = -2;
    n.contactUntil = 0;
    n.nextSocial = clock + 18 + static_cast<float>(index % 9);
    n.routinePhase = 0;
    n.routineUntil = 0;
    n.timer = 0;
    n.action = "용건을 마치고 일터로 복귀";
    n.reason = "대면을 마쳤으므로 자기 일과를 계속한다.";
    n.dailyStop = 0;
    SetNpcTarget(n, n.dailyReady ? n.dailySpots[0] : n.home);
}

void LevelOne::SetNpcRoutine(int index)
{
    auto& n = npcs[index];
    n.targetNpc = -2;
    n.contactUntil = 0;
    Point destination = n.dailyReady ? n.dailySpots[n.dailyStop] : n.home;
    const char* duties[][3] = {{"개인 판매대에서 상품 진열", "비축품 분류", "교환품 점검"},
        {"개인 채집터에서 약초 채집", "치료 약초 손질", "약초 건조"},
        {"담당 외곽 구역 순찰", "담당 길목 경계", "집 사이 골목 순찰"},
        {"마을 밖 짐승 발자국 추적", "개인 사냥 구역에서 사냥감 탐색", "숲 가장자리 정찰"},
        {"개인 훈련터에서 무기 손질", "담당 외곽 경계", "마을 진입로 안전 확인"},
        {"식량 선별", "밭의 수확물 운반", "생활 물자 손질"},
        {"가족에게 남길 전언 정리", "자기 거처에서 행인 기다림", "여행 짐 꾸리기"},
        {"교환 물품 검수", "자기 작업터에서 교역 장부 정리", "정착 조건 정리"},
        {"개인 작업 구역에서 밭 돌보기", "물길 주변 정리", "개인 채집터에서 땔감 수집"},
        {"은신처 점검", "담당 길목 동향 관찰", "야영 장비 정비"},
        {"전달할 소식 분류", "다음 마을로 갈 준비", "여행 기록 정리"}};
    n.action = n.dailyStop == 0   ? "개인 거처에서 식사·휴식"
               : n.dailyStop == 3 ? "자기 휴식터에서 쉬며 필요한 용건 확인"
                                  : duties[std::clamp(n.service, 0, 10)][n.dailyVariant];
    n.reason = "동료를 상시 따라다니지 않고 배정받은 생활 장소를 순서대로 오간다.";
    if (n.routinePhase != 1)
    {
        n.action = "개인 생활 동선으로 이동 · " + n.action;
        SetNpcTarget(n, destination);
        if (Distance(n.position, destination) < 1)
        {
            n.routinePhase = 1;
            n.routineUntil = clock + 12 + (index * 7 + n.dailyStop * 3) % 17;
        }
        return;
    }
    SetNpcTarget(n, destination);
    if (Distance(n.position, destination) > 2)
    {
        n.routinePhase = 0;
        return;
    }
    if (clock < n.routineUntil)
        return;
    // 실제 장소에 도착해 작업 시간을 마쳤을 때만 소량의 생활 물자를 얻음.
    if (n.dailyStop == 2 && (n.service == 1 || n.service == 5 || n.service == 8))
        n.supplies += n.supplies < 10 ? 1 : 0;
    if (n.dailyStop == 0 && n.supplies > 0 && n.hunger > 10)
    {
        --n.supplies;
        n.hunger = 0;
    }
    n.dailyStop = (n.dailyStop + 1) % 4;
    n.routinePhase = 0;
    SetNpcTarget(n, n.dailyReady ? n.dailySpots[n.dailyStop] : n.home);
}

void LevelOne::InitializeNpcDaily()
{
    std::vector<Point> reserved;
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        auto& n = npcs[i];
        n.dailyVariant = static_cast<int>(i) % 3;
        n.dailySpots.fill(n.home);
        if (n.guardDuty || IsStoryActor(static_cast<int>(i)) || IsHometownActor(static_cast<int>(i)) ||
            n.village < 0 || n.service == 10)
            continue;
        Point center = map.Villages()[n.village].center;
        float baseAngle = static_cast<float>(i * 37 % 101) * 6.2831853f / 101;
        for (int stop = 0; stop < 4; ++stop)
        {
            float angle = baseAngle + stop * .83f;
            float radius = stop == 0 ? 9.f : stop == 3 ? 15.f : 13.f + static_cast<float>(i % 4) * 3;
            if (n.service == 3 && (stop == 1 || stop == 2))
                radius = 25.f + static_cast<float>(i % 3) * 5;
            else if ((n.service == 2 || n.service == 4) && stop != 0)
                radius = 20.f + static_cast<float>(i % 3) * 3;
            radius *= LevelMap::SettlementScale[n.village];
            Point desired = {center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
            if (stop == 1 || stop == 3)
            {
                std::vector<Point> work;
                for (const auto& spot : map.LifeSpots())
                    if (spot.village == n.village && (stop == 3 || spot.service == n.service) &&
                        std::string(spot.activity) == (stop == 3 ? "handoff" : "work") &&
                        map.CanOccupy(spot.position))
                        work.push_back(spot.position);
                if (!work.empty())
                    desired = work[(i + stop) % work.size()];
            }
            if (n.service == 3 && (stop == 1 || stop == 2))
            {
                float bestHunt = 1000000;
                for (const auto& enemy : enemies)
                {
                    if (enemy.caravanWolf || enemy.towerGuard >= 0 || enemy.villageThreat >= 0 ||
                        Distance(enemy.home, center) > 60 || Distance(enemy.home, center) < 16)
                        continue;
                    float score = Distance(enemy.home, desired);
                    for (Point other : reserved)
                        score += std::max(0.f, 8 - Distance(other, enemy.home)) * 3;
                    if (score < bestHunt)
                    {
                        bestHunt = score;
                        desired = enemy.home;
                    }
                }
            }
            float workLimit = n.service == 3 ? 85.f : 43.f * LevelMap::SettlementScale[n.village];
            if (stop == 1 && map.VillageAt(desired) < 0 && (n.service == 5 || n.service == 8))
                workLimit = std::max(workLimit,
                    std::min(Distance(desired, center) + 3.f,
                        static_cast<float>(map.Villages()[n.village].radius) + 60.f));
            Point best = n.home;
            float bestScore = 1000000;
            for (int y = -9; y <= 9; ++y)
                for (int x = -9; x <= 9; ++x)
                {
                    int cell = map.Index({desired.x + x, desired.y + y});
                    if (cell < 0 || cell >= LevelMap::Count || !map.Open(cell))
                        continue;
                    Point point = map.Center(cell);
                    if (!map.CanOccupy(point) || Distance(point, center) > workLimit)
                        continue;
                    bool crowded = false;
                    for (Point other : reserved)
                    {
                        if (Distance(point, other) < 3.2f || NpcBodiesOverlap(point, other))
                        {
                            crowded = true;
                            break;
                        }
                    }
                    for (const auto& building : map.Buildings())
                    {
                        if (Distance(point, building.position) < 3)
                            crowded = true;
                    }
                    for (Point site : storySites)
                    {
                        if (Distance(point, site) < 3)
                            crowded = true;
                    }
                    if (crowded)
                        continue;
                    float score = Distance(point, desired);
                    if (score < bestScore)
                    {
                        bestScore = score;
                        best = point;
                    }
                }
            n.dailySpots[stop] = best;
            reserved.push_back(best);
        }
        if (n.communityRole >= 0)
        {
            n.dailyReady = true;
            n.dailyStop = 0;
            continue;
        }
        const char* profiles[][3] = {{"노점 상인", "비축품 상인", "교환 상인"},
            {"약초 채집가", "약초 치료사", "약초 건조인"},
            {"외곽 파수꾼", "길목 경비", "골목 경비"},
            {"발자국 사냥꾼", "숲 사냥꾼", "길잡이 사냥꾼"},
            {"훈련 전사", "외곽 수비 전사", "길목 수비 전사"},
            {"식량 담당 주민", "수확물 운반 주민", "생활 물자 담당 주민"},
            {"전언을 기다리는 주민", "가족을 찾는 주민", "여행을 준비하는 주민"},
            {"물품 교섭인", "교역 장부 담당", "정착 협의 담당"},
            {"밭지기", "물길지기", "땔감 수집가"},
            {"은신처 감시자", "길목 감시자", "야영 정찰자"},
            {"마을 전령", "여행 전령", "소식 기록자"}};
        const char* names[] = {"다온",
            "루엔",
            "미르",
            "하린",
            "오르",
            "누리",
            "아온",
            "에린",
            "로안",
            "사빈",
            "테오",
            "리온",
            "모아",
            "유라",
            "바론",
            "시온",
            "아린",
            "루카",
            "나엘",
            "이안"};
        n.role = profiles[std::clamp(n.service, 0, 10)][n.dailyVariant];
        n.name = std::string(map.Villages()[n.village].name) + " · " + n.role + " " + names[i % 20];
        const char* traits[] = {"부지런함·혼자 일하기 선호", "신중함·독립적", "사교적·휴식 중시"};
        n.personality = traits[n.dailyVariant];
        n.dailyReady = true;
        // 시작부터 개인 작업터에 분산하고 개인별로 서로 다른 순서와 체류 시간을 사용함.
        n.dailyStop = 1 + static_cast<int>(i % 2);
        n.position = n.target = n.dailySpots[n.dailyStop];
        n.routinePhase = 1;
        n.routineUntil = clock + 5 + static_cast<float>(i * 11 % 23);
        n.nextSocial = clock + 20 + static_cast<float>(i % 19);
        n.route.clear();
        n.personalGoal = std::string(n.goal) + " · 개인 거처와 작업터·채집터·휴식터를 오간다.";
    }
}

Point LevelOne::NpcSpacePoint(int index, Point center, float radius) const
{
    float bestScore = 1000000;
    Point best = npcs[index].position;
    for (int slot = 0; slot < 16; ++slot)
    {
        float angle = static_cast<float>((slot + index * 7) % 16) * 6.2831853f / 16;
        Point point = {center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
        if (!map.CanOccupy(point) || !map.ClearLine(point, center))
            continue;
        float score = Distance(point, npcs[index].position) * .05f;
        for (size_t j = 0; j < npcs.size(); ++j)
        {
            if (static_cast<int>(j) == index || npcs[j].health <= 0)
                continue;
            if (NpcBodiesOverlap(point, npcs[j].position))
                score += 100;
        }
        if (score < bestScore)
        {
            best = point;
            bestScore = score;
        }
    }
    return best;
}

void LevelOne::SeparateNpcs(float dt)
{
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        auto& n = npcs[i];
        if (n.health <= 0)
            continue;
        if (ResidentTalkPartner(static_cast<int>(i)) >= 0)
            continue;
        n.navigationAge += dt;
        if (n.navigationAge >= 4)
        {
            bool interacting = n.targetNpc >= 0 && Distance(n.position, npcs[n.targetNpc].position) < 2.2f;
            bool fighting =
                n.targetEnemy >= 0 && Distance(n.position, enemies[n.targetEnemy].position) < 2.2f;
            if (!interacting && !fighting && Distance(n.position, n.target) > 1 &&
                Distance(n.position, n.navigationSample) < .6f)
            {
                n.route.clear();
                n.timer = 0;
                ++n.stalledRoutes;
                SetNpcTarget(n, n.target);
                if (n.stalledRoutes >= 3 && i != static_cast<size_t>(northwestTrade.scout) &&
                    i != static_cast<size_t>(northwestTrade.merchant) && !n.guardDuty &&
                    n.communityRole < 0 && !IsHometownActor(static_cast<int>(i)) &&
                    !IsCampActor(static_cast<int>(i)) && !IsMarketActor(static_cast<int>(i)) &&
                    !IsSettlementActor(static_cast<int>(i)) && !IsValleyActor(static_cast<int>(i)) &&
                    !IsVillageCourier(static_cast<int>(i)) && static_cast<int>(i) != caravan.merchant)
                {
                    if (n.targetNpc >= 0)
                        FinishNpcContact(static_cast<int>(i));
                    else if (n.dailyReady && n.travelVillage < 0 && n.targetEnemy < 0)
                    {
                        n.dailyStop = (n.dailyStop + 1) % 4;
                        n.routinePhase = 0;
                        SetNpcRoutine(static_cast<int>(i));
                    }
                    n.stalledRoutes = 0;
                }
            }
            else
                n.stalledRoutes = 0;
            n.navigationAge = 0;
            n.navigationSample = n.position;
        }
        // 걷는 사람을 밀어내지 않고 멈춘 일반 주민의 목적지를 빈 자리로 바꿈.
        if (static_cast<int>(i) == northwestTrade.scout || static_cast<int>(i) == northwestTrade.merchant ||
            n.guardDuty || n.walking || !n.dailyReady || n.communityRole >= 0 ||
            IsHometownActor(static_cast<int>(i)) || IsCampActor(static_cast<int>(i)) ||
            IsMarketActor(static_cast<int>(i)) || IsSettlementActor(static_cast<int>(i)) ||
            IsValleyActor(static_cast<int>(i)) || n.targetNpc >= 0 || n.targetEnemy >= 0 ||
            Distance(n.position, n.target) > 1)
            continue;
        bool crowded = false;
        for (size_t j = 0; j < npcs.size(); ++j)
        {
            if (j != i && npcs[j].health > 0 && !npcs[j].walking &&
                NpcBodiesOverlap(n.position, npcs[j].position))
            {
                crowded = true;
                break;
            }
        }
        if (!crowded)
            continue;
        Point best = n.position;
        float bestScore = 1000000;
        for (float radius : {2.f, 3.f, 4.f})
        {
            for (int slot = 0; slot < 16; ++slot)
            {
                float angle = static_cast<float>((slot + i * 7) % 16) * 6.2831853f / 16;
                Point point = {
                    n.position.x + std::cos(angle) * radius, n.position.y + std::sin(angle) * radius};
                if (!map.CanOccupy(point) || !map.ClearLine(n.position, point))
                    continue;
                float score = radius;
                for (size_t j = 0; j < npcs.size(); ++j)
                {
                    if (j == i || npcs[j].health <= 0)
                        continue;
                    if (NpcBodiesOverlap(point, npcs[j].position) ||
                        (!npcs[j].walking && NpcBodiesOverlap(point, npcs[j].target)))
                        score += 100;
                }
                if (score < bestScore)
                {
                    best = point;
                    bestScore = score;
                }
            }
        }
        if (bestScore < 100)
        {
            n.dailySpots[n.dailyStop] = best;
            n.routinePhase = 0;
            n.route.clear();
            SetNpcTarget(n, best);
            n.timer = 0;
        }
    }
}

void LevelOne::PlaceVillageGuards()
{
    auto freePoint = [&](Point desired)
    {
        Point best = desired;
        float score = 1000000;
        int origin = map.Index(desired);
        for (int y = -5; y <= 5; ++y)
            for (int x = -5; x <= 5; ++x)
            {
                int cell = origin + y * LevelMap::Width + x;
                if (!map.Open(cell))
                    continue;
                Point p = map.Center(cell);
                if (!map.CanOccupy(p))
                    continue;
                float value = Distance(p, desired);
                for (const auto& other : npcs)
                    value += std::max(0.f, 2.5f - Distance(p, other.position)) * 4;
                if (value < score)
                {
                    score = value;
                    best = p;
                }
            }
        return best;
    };
    int number = 0;
    for (const auto& gate : map.Gates())
    {
        float angle = gate.facing * 1.5707963f;
        Point along = {std::cos(angle), -std::sin(angle)};
        Point normal = {std::sin(angle), std::cos(angle)};
        // 기둥 바로 옆을 비우고 통행로에서 떨어진 양쪽 경계 자리를 잡음.
        for (int mode : {1, 2})
        {
            Npc n;
            n.village = gate.village;
            n.service = 2;
            n.guardDuty = mode;
            n.name = std::string(map.Villages()[gate.village].name) +
                     (mode == 1 ? " · 문지기 " : " · 순찰병 ") + std::to_string(++number);
            n.role = mode == 1 ? "출입구 보초" : "외곽 순찰병";
            n.personality = "담당 구역·동료 보호";
            n.goal = "출입구와 외곽을 지키고 멀리 추격하지 않기";
            n.line = "통로는 비워 두십시오. 저는 이 구역을 지킵니다.";
            float side = mode == 1 ? -4.f : 5.f;
            n.guardStation = freePoint({gate.position.x + along.x * side + normal.x * 2,
                gate.position.y + along.y * side + normal.y * 2});
            n.home = n.position = n.target = n.guardStation;
            n.guardPatrol[0] = n.guardStation;
            for (int step = 1; step < 4; ++step)
            {
                float a = step == 1 ? 8.f : step == 2 ? 12.f : 4.f;
                float b = step == 2 ? -5.f : -2.f;
                n.guardPatrol[step] = freePoint({n.guardStation.x + along.x * a + normal.x * b,
                    n.guardStation.y + along.y * a + normal.y * b});
            }
            n.timer = number * .13f;
            n.direction = gate.facing % 2 ? 2 : 0;
            npcs.push_back(std::move(n));
        }
    }
}

void LevelOne::AlertVillageGuards(int village, Point incident)
{
    if (village < 0 || village >= static_cast<int>(villageGuardAlerts.size()))
        return;
    auto& alert = villageGuardAlerts[village];
    bool firstCall = alert.until <= clock;
    alert = {incident, clock + 22.f};
    if (!firstCall)
        return;
    int responding = 0;
    for (auto& guard : npcs)
        if (guard.guardDuty && guard.village == village && guard.health >= 30)
            guard.timer = .08f * responding++;
    if (responding > 0)
        Notice("경비가 공격당했다. 같은 마을의 경비들이 출동한다.");
}

bool LevelOne::PlanVillageGuard(int index, int hostile)
{
    auto& n = npcs[index];
    if (!n.guardDuty)
        return false;
    n.travelVillage = -1;
    n.targetNpc = -2;
    n.targetEnemy = -1;
    if (n.health < 30)
    {
        n.action = "도주·안전 확보";
        n.reason = "부상으로 담당 초소에서 회복";
        SetNpcTarget(n, n.guardStation);
        if (Distance(n.position, n.guardStation) < 1)
            n.health = std::min(45, n.health + 2);
        return true;
    }
    if (n.village >= 0 && n.village < static_cast<int>(villageGuardAlerts.size()))
    {
        auto& alert = villageGuardAlerts[n.village];
        const auto& village = map.Villages()[n.village];
        const float patrolLimit = village.radius + 22.f;
        if (clock < alert.until &&
            (map.VillageAt(n.position) == n.village || Distance(n.position, village.center) < patrolLimit))
        {
            const bool seesPlayer =
                health > 0 && !PlayerOnLookout() &&
                (map.VillageAt(player) == n.village || Distance(player, village.center) < patrolLimit) &&
                Distance(n.position, player) < 16.f && map.ClearLine(n.position, player);
            n.action = seesPlayer ? "공격자 추격" : "경비 피격 현장 수색";
            n.reason = "같은 마을 경비의 지원 요청";
            if (seesPlayer)
            {
                alert.lastSeen = player;
                alert.until = clock + 22.f;
                n.targetNpc = -1;
            }
            SetNpcTarget(n, alert.lastSeen);
            return true;
        }
    }
    if (hostile != -2)
    {
        Point threat = hostile == -1 ? player : npcs[hostile].position;
        if (Distance(threat, n.guardStation) < 12 && Distance(n.position, threat) < 8 &&
            map.ClearLine(n.position, threat))
        {
            n.targetNpc = hostile;
            n.action = "담당 구역 방어";
            n.reason = "직접 확인한 적대 인물에 대응";
            SetNpcTarget(n, threat);
            return true;
        }
    }
    float nearest = 7;
    for (size_t e = 0; e < enemies.size(); ++e)
    {
        const auto& enemy = enemies[e];
        float distance = Distance(n.position, enemy.position);
        if (!enemy.dead && distance < nearest && Distance(enemy.position, n.guardStation) < 12 &&
            map.ClearLine(n.position, enemy.position))
        {
            nearest = distance;
            n.targetEnemy = static_cast<int>(e);
        }
    }
    if (n.targetEnemy >= 0)
    {
        n.action = "초소 인근 맹수 저지";
        n.reason = "담당 구역 밖으로는 추격하지 않음";
        SetNpcTarget(n, enemies[n.targetEnemy].position);
    }
    else if (n.guardDuty == 1)
    {
        n.action = "출입구 경계";
        n.reason = "통로 옆 고정 초소 지키기";
        SetNpcTarget(n, n.guardStation);
    }
    else
    {
        n.action = "외곽 순찰";
        n.reason = "자신의 초소 주변 네 지점 왕복";
        if (Distance(n.position, n.guardPatrol[n.guardStep]) < 1)
        {
            n.guardStep = (n.guardStep + 1) % 4;
            n.timer = 3.f + static_cast<float>(index % 4);
        }
        SetNpcTarget(n, n.guardPatrol[n.guardStep]);
    }
    return true;
}

bool LevelOne::CanResidentsTalk(int speaker, int listener) const
{
    auto eligible = [&](int index)
    {
        return index >= 0 && index < static_cast<int>(npcs.size()) && npcs[index].health > 0 &&
               npcs[index].service != 9 && npcs[index].targetEnemy < 0 && npcs[index].targetNpc != -1;
    };
    if (speaker == listener || !eligible(speaker) || !eligible(listener))
        return false;
    const auto& a = npcs[speaker];
    const auto& b = npcs[listener];
    auto hostile = [](const Npc& person, int other)
    {
        auto relation = person.relations.find(other);
        return relation != person.relations.end() && relation->second < -10;
    };
    return !hostile(a, listener) && !hostile(b, speaker) && Distance(a.position, b.position) <= 3.5f &&
           map.ClearLine(a.position, b.position);
}

int LevelOne::ResidentTalkPartner(int actor) const
{
    for (const auto& talk : residentTalks)
    {
        if (talk.listener < 0 || clock >= talk.nextAt || (actor != talk.speaker && actor != talk.listener))
            continue;
        if (CanResidentsTalk(talk.speaker, talk.listener))
            return actor == talk.speaker ? talk.listener : talk.speaker;
    }
    return -1;
}

void LevelOne::StartResidentTalk(
    int village, int speaker, int listener, const char* line, const char* reply, bool witnessedAction)
{
    auto& talk = residentTalks[village];
    if (!CanResidentsTalk(speaker, listener) ||
        (!witnessedAction && (talk.listener >= 0 || clock < talk.nextAt)))
        return;
    auto name = [&](int index)
    {
        const auto& full = npcs[index].name;
        auto divider = full.find(" · ");
        return divider == std::string::npos ? full : full.substr(divider + std::string(" · ").size());
    };
    residentTalkLastSpoken.resize(npcs.size(), -1000.f);
    residentTalkLastSpoken[speaker] = residentTalkLastSpoken[listener] = clock;
    talk = {speaker, listener, clock + 4.5f, clock + 10.5f, name(speaker) + ", " + reply};
    UiAmbientLine(speaker, name(listener) + ", " + line, 4.5f, listener);
}

void LevelOne::UpdateResidentTalks()
{
    struct Exchange
    {
        const char* line;
        const char* reply;
    };

    static constexpr Exchange lines[5][4] = {
        {{"솥에 장작이 더 필요하겠소.", "마른 가지를 모아 두면 쓰기 좋겠소."},
            {"텃밭 흙이 제법 말랐소.", "해가 기울면 물 주기 좋겠군."},
            {"늦게 돌아올 사람 몫도 남겨 둡시다.", "저녁에 다시 솥을 살펴보겠소."},
            {"천막 끈이 느슨해졌소.", "바람이 세지기 전에 묶어야겠군."}},
        {{"새 들보는 어디에 올리는 게 좋겠소?", "옛집 문 쪽부터 받쳐 보면 어떻소?"},
            {"비 오기 전에 판자를 들여놓읍시다.", "젖은 나무로는 일이 더디겠소."},
            {"저녁 식사 때 다들 볼 수 있겠소?", "일이 끝난 사람부터 모이면 되겠소."},
            {"이 집 문턱을 기억하오?", "그럼, 장화가 늘 거기에 걸렸지."}},
        {{"고철과 가죽은 따로 쌓아 둡시다.", "주문이 들어오면 찾기 쉬울 거요."},
            {"수레가 지나갈 자리를 비워 둡시다.", "짐은 가판대 옆에 두면 되겠소."},
            {"대장간 불이 언제 잦아들겠소?", "남은 주문을 마치면 쉬지 않겠소?"},
            {"이 끈은 한 번 더 매야겠소.", "길에서 풀리면 큰일이니 그럽시다."}},
        {{"들것을 어디에 두는 게 좋겠소?", "문 가까이에 두면 바로 꺼낼 수 있소."},
            {"밭두렁에 물이 고이더군.", "비가 오기 전에 배수로를 살펴봅시다."},
            {"숲길에서 서로 떨어지지 맙시다.", "갈림길마다 뒤를 돌아보겠소."},
            {"이쪽은 밤이면 바람이 세오.", "잠자리는 담 가까이 옮기는 게 좋겠군."}},
        {{"개울 쪽 돌이 미끄럽소.", "짐이 무거우면 목교로 건넙시다."},
            {"밭에 먼저 물을 댈까요?", "아랫집에도 흘러갈 몫을 남겨 둡시다."},
            {"돌담 위에 놓인 돌이 흔들리오.", "아이들이 지나기 전에 살펴야겠소."},
            {"아침에 징검돌을 건너봤소?", "물이 불면 큰 다리로 돌아가는 편이 좋소."}}};
    static constexpr Exchange localExtra[5][4] = {
        {{"빈 자루는 버리지 말고 접어 둡시다.", "다음 배급에 다시 쓸 수 있겠군."},
            {"화덕 옆에 젖은 장작이 섞여 있소.", "마른 것만 골라 냅시다."},
            {"빈 물통을 먼저 가져갈까요?", "치료소 옆 물통도 같이 챙깁시다."},
            {"아이들이 천막 사이에서 놀더군.", "수레가 드나드는 쪽은 알려줘야겠소."}},
        {{"톱날에 나무진이 붙었소.", "점심 전에 닦아 두면 일하기 좋겠군."},
            {"창틀은 무슨 나무로 짤까요?", "뒤틀리지 않은 판자부터 골라봅시다."},
            {"그루터기 옆에 새싹이 돋았더군.", "거기는 밟지 않게 돌을 놓아둡시다."},
            {"오늘은 지붕보다 문짝을 손보겠소.", "문이 닫혀야 밤바람도 덜 들겠군."}},
        {{"저울 추를 한 번 맞춰 봅시다.", "빈 접시부터 올려 보시오."},
            {"짐마다 주인을 표시해 뒀소?", "마지막 꾸러미에만 끈을 매면 되오."},
            {"빈 수레는 창고 뒤로 뺄까요?", "성문에서 돌아오는 수레가 지나가겠군."},
            {"창고 바닥에 물이 들었소.", "가죽 더미부터 받침 위에 올립시다."}},
        {{"공방에 바늘 하나 남았소?", "작은 바늘은 천 주머니에 두었소."},
            {"밭 입구의 돌을 옮길까요?", "짐 나르는 데 걸리지 않게 한쪽으로 둡시다."},
            {"물통 받침이 기울었소.", "밑에 납작한 돌을 받쳐야겠군."},
            {"빈집 벽 틈으로 바람이 든다오.", "마른 풀을 모아 막아 봅시다."}},
        {{"개울가 밧줄이 물에 닿겠소.", "낮은 말뚝에서 풀어 높이 매지요."},
            {"밭으로 가는 물이 얕아졌소.", "위쪽 수로에 잎이 쌓였는지 보겠소."},
            {"돌계단 첫 칸이 흔들리오.", "짐은 내려놓고 손부터 봅시다."},
            {"다리 밑으로 나뭇가지가 걸렸소.", "물살이 잦아들 때 끌어냅시다."}}};
    static constexpr Exchange guards[] = {
        {"교대 전에 성문 바깥을 확인했소?", "다음 순찰도 같은 곳부터 살피겠소."},
        {"숲쪽 길에는 혼자 내려가지 마시오.", "시야가 끊기는 곳은 둘이 살피겠소."},
        {"수레가 들어올 때 보행자를 먼저 비켜 주시오.", "문 양쪽을 나눠 보겠소."},
        {"교대가 늦으면 여기서 기다리시오.", "다음 보초가 올 때까지 자리를 지키겠소."},
        {"밖에서 짐승을 보면 바로 알리시오.", "주민이 먼저 물러날 길부터 열겠소."},
        {"문 앞에 쌓인 짐은 바깥으로 빼지 맙시다.", "통행을 막지 않는 안쪽에 두겠소."},
        {"순찰에서 돌아오면 물 한 모금 마시오.", "당신이 문을 보는 동안만 쉬겠소."},
        {"어두워지면 동료 목소리를 먼저 확인하시오.", "혼자 판단해서 문을 열지 않겠소."}};

    struct NamedExchange
    {
        int speaker, listener;
        Exchange exchange;
    };

    const NamedExchange special[5][3] = {
        {{campStory.actors[0],
             campStory.actors[1],
             {"배급은 누가 먼저 필요하오?", "치료 중인 사람 몫부터 부탁하오."}},
            {campStory.actors[1],
                campStory.actors[3],
                {"상처가 당기면 짐을 내려놓으시오.", "숨이 차기 전에 쉬어 가겠소."}},
            {campStory.actors[2],
                campStory.actors[0],
                {"숲에 나갈 몫은 한 끼면 되오.", "돌아올 사람 몫도 계산해 두겠소."}}},
        {{hometown.actors[0],
             hometown.actors[1],
             {"나무를 드는 일은 언제 다시 할 수 있겠소?", "붕대가 젖지 않는 가벼운 일부터 하시오."}},
            {hometown.actors[2],
                hometown.actors[0],
                {"길가의 판자는 안쪽으로 옮길까요?", "문 오른쪽에 두면 내가 자를 수 있소."}},
            {hometown.actors[1],
                hometown.actors[3],
                {"전언은 몸이 좀 나아지면 해도 되오.", "잊기 전에 누군가에게 말하고 싶소."}}},
        {{marketStory.actors[0],
             marketStory.actors[1],
             {"어느 주문에 손부터 댈까요?", "받을 사람이 얼마나 기다렸는지 살펴봅시다."}},
            {marketStory.actors[1],
                marketStory.actors[2],
                {"짐을 다 실었어도 끈부터 확인하시오.", "출발 전에 손으로 한 번 더 당겨 보겠소."}},
            {marketStory.actors[2],
                marketStory.actors[3],
                {"짐이 늦으면 어디까지 마중 나오겠소?", "성문을 오래 비울 순 없으니 입구에서 기다리겠소."}}},
        {{settlementStory.actors[0],
             settlementStory.actors[2],
             {"귀환로에서 쓸 들것을 챙길까요?", "끈을 확인하고 가져가시오."}},
            {settlementStory.actors[3],
                settlementStory.actors[0],
                {"돌아오는 길을 어디서 기다리면 되오?", "문 밖으로 멀리 나가지는 마시오."}},
            {settlementStory.actors[2],
                settlementStory.actors[1],
                {"들것은 다음에도 쓸 수 있게 남겨 둘 거요.",
                    "나처럼 다친 사람이 오면 바로 찾을 수 있겠군."}}},
        {{valleyStory.actors[2],
             valleyStory.actors[3],
             {"물길부터 살피러 갈까요?", "제 밭만 물을 받지 않게 살펴주시오."}},
            {valleyStory.actors[0],
                valleyStory.actors[2],
                {"쉼터와 물길에 돌이 얼마나 들겠소?", "먼저 무너진 범위를 보고 말씀드리겠소."}},
            {valleyStory.actors[3],
                valleyStory.actors[0],
                {"씨앗은 언제 나눠 받으면 되오?", "심을 흙과 물길부터 같이 살펴봅시다."}}}};
    residentTalkLastSpoken.resize(npcs.size(), -1000.f);
    for (auto& talk : residentTalks)
        if (talk.listener >= 0)
        {
            if (clock >= talk.nextAt || !CanResidentsTalk(talk.speaker, talk.listener))
                talk.listener = -1;
            else if (!talk.reply.empty() && clock >= talk.replyAt)
            {
                UiAmbientLine(talk.listener, talk.reply, talk.nextAt - clock, talk.speaker);
                talk.reply.clear();
            }
        }

    const int playerVillage = map.VillageAt(player);
    for (int village = 0; village < static_cast<int>(residentTalks.size()); ++village)
    {
        auto& talk = residentTalks[village];
        if (talk.listener >= 0 || clock < talk.nextAt)
            continue;

        std::vector<int> residents;
        for (int index = 0; index < static_cast<int>(npcs.size()); ++index)
            if (npcs[index].health > 0 && map.VillageAt(npcs[index].position) == village)
                residents.push_back(index);
        const bool local = playerVillage == village;
        const size_t turn = residentTalkTurn++;
        int speaker = -1, listener = -1;
        float best = -1e9f;
        const Exchange* chosen = nullptr;
        for (int a : residents)
            for (int b : residents)
            {
                if (a == b || ResidentTalkPartner(a) >= 0 || ResidentTalkPartner(b) >= 0 ||
                    !CanResidentsTalk(a, b))
                    continue;
                const Exchange* exchange = nullptr;
                for (const auto& entry : special[village])
                    if (a == entry.speaker && b == entry.listener)
                    {
                        exchange = &entry.exchange;
                        break;
                    }

                // 최근 참여한 쌍은 순서를 양보하고, 화면에 보이는 쌍과 역할 대화에는 소폭 가점을 줌.
                float score = -std::max(residentTalkLastSpoken[a], residentTalkLastSpoken[b]) -
                              .25f * std::min(residentTalkLastSpoken[a], residentTalkLastSpoken[b]);
                if (local && Visible(npcs[a].position, 0.f) && Visible(npcs[b].position, 0.f))
                    score += 20.f;
                if (exchange || (npcs[a].guardDuty && npcs[b].guardDuty))
                    score += 8.f;
                score -= Distance(npcs[a].position, npcs[b].position) * .2f;
                if (score > best)
                {
                    best = score;
                    speaker = a;
                    listener = b;
                    chosen = exchange;
                }
            }
        if (speaker < 0)
        {
            talk.nextAt = clock + 1.f + village * .15f;
            continue;
        }
        size_t topic = turn % 8;
        if (!chosen)
            chosen = npcs[speaker].guardDuty && npcs[listener].guardDuty ? &guards[topic]
                     : topic < 4                                         ? &lines[village][topic]
                                                                         : &localExtra[village][topic - 4];
        StartResidentTalk(village, speaker, listener, chosen->line, chosen->reply);
    }
}
