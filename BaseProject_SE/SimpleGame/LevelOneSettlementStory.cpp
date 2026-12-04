#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

bool LevelOne::IsSettlementActor(int index) const
{
    return index >= 0 && std::find(settlementStory.actors.begin(), settlementStory.actors.end(), index) !=
                             settlementStory.actors.end();
}

void LevelOne::BeginSettlementStory()
{
    settlementStory = SettlementStory{};
    const int services[] = {3, 8, 4, 5};
    const char* names[] = {"길잡이 에덴", "채집꾼 시아", "수비공 코단", "가족 대표 피나"};
    const char* goals[] = {"늑대를 기다리기보다 다친 시아를 먼저 찾아 데려온다.",
        "가죽 자재를 지키며 살아서 피나에게 돌아간다.",
        "돌아오는 길을 지키고 시아의 자재로 정착지 경계를 보수한다.",
        "시아의 귀환을 기다리고 나린에게 남은 사람의 사정을 직접 전한다."};
    for (int role = 0; role < 4; ++role)
    {
        for (size_t i = 0; i < npcs.size(); ++i)
        {
            auto& n = npcs[i];
            if (n.guardDuty || n.village != 3 || n.communityRole >= 0 || n.service != services[role] ||
                IsSettlementActor(static_cast<int>(i)))
                continue;
            settlementStory.actors[role] = static_cast<int>(i);
            n.name = names[role];
            n.role = names[role];
            n.personalGoal = goals[role];
            n.personalMemory = "시아가 자재를 구하러 나간 뒤 돌아오지 않았다.";
            n.home = n.position = n.target =
                NpcSpacePoint(static_cast<int>(i), map.Workplace(3, n.service), 1.8f);
            n.dailySpots[0] = n.home;
            n.route.clear();
            n.targetNpc = -2;
            n.targetEnemy = -1;
            n.contactUntil = 0;
            n.health = role == 1 ? 35 : 100;
            n.supplies = role == 0 ? 1 : n.supplies;
            break;
        }
    }
    if (std::find(settlementStory.actors.begin(), settlementStory.actors.end(), -1) !=
        settlementStory.actors.end())
        return;
    Point center = map.Villages()[3].center;
    Point outward = Normalize(center);
    std::vector<Point> reserved;
    auto openNear = [&](Point desired)
    {
        Point best = center;
        float score = 1000000;
        for (int cell : map.OpenCells())
        {
            Point point = map.Center(cell);
            if (!map.CanOccupy(point) || Distance(point, center) < 14 || Distance(point, center) > 40)
                continue;
            bool free = true;
            for (Point other : reserved)
                free = free && Distance(point, other) >= 4;
            if (!free)
                continue;
            float distance = Distance(point, desired);
            if (distance < score)
            {
                best = point;
                score = distance;
            }
        }
        return best;
    };
    settlementStory.site = openNear({center.x + outward.x * 22, center.y + outward.y * 22});
    reserved.push_back(settlementStory.site);
    auto& survivor = npcs[settlementStory.actors[1]];
    survivor.position = survivor.target = settlementStory.site;
    settlementStory.lastSurvivor = survivor.position;
    for (int side : {-1, 1})
    {
        Point point = openNear({settlementStory.site.x + outward.x * 5 - outward.y * side * 5,
            settlementStory.site.y + outward.y * 5 + outward.x * side * 5});
        reserved.push_back(point);
        Enemy wolf;
        wolf.home = wolf.position = point;
        wolf.kind = 1;
        wolf.maxHealth = wolf.health = 56;
        wolf.cooldown = 1;
        wolf.settlementWolf = true;
        settlementStory.wolves.push_back(static_cast<int>(enemies.size()));
        enemies.push_back(wolf);
    }
}

bool LevelOne::PlanSettlementNpc(int index)
{
    if (!IsSettlementActor(index) ||
        std::find(settlementStory.actors.begin(), settlementStory.actors.end(), -1) !=
            settlementStory.actors.end())
        return false;
    int guide = settlementStory.actors[0], survivor = settlementStory.actors[1],
        builder = settlementStory.actors[2], family = settlementStory.actors[3];
    auto& n = npcs[index];
    int target = -1;
    if (index == guide)
    {
        if (!settlementStory.returned && npcs[survivor].health > 0)
        {
            float nearest = 8;
            if (settlementStory.priority == 2 || settlementStory.aided)
            {
                for (int wolf : settlementStory.wolves)
                {
                    float distance = Distance(n.position, enemies[wolf].position);
                    if (!enemies[wolf].dead && distance < nearest &&
                        map.ClearLine(n.position, enemies[wolf].position))
                    {
                        n.targetEnemy = wolf;
                        nearest = distance;
                    }
                }
            }
            if (n.targetEnemy >= 0)
            {
                n.action = "시아 귀환로의 늑대 저지";
                n.targetNpc = -2;
                SetNpcTarget(n, enemies[n.targetEnemy].position);
                return true;
            }
            target = survivor;
            n.action = settlementStory.aided ? "시아의 귀환 동행" : "밖으로 나가 시아 응급 처치";
            n.reason = settlementStory.priority == 1 ? "위협이 남아 있어도 부상자에게 먼저 도착해야 한다."
                                                     : "늑대를 직접 확인하고 귀환로를 확보한다.";
            if (settlementStory.priority == 2 && !settlementStory.aided)
            {
                for (int wolf : settlementStory.wolves)
                {
                    if (!enemies[wolf].dead)
                    {
                        n.targetNpc = -2;
                        SetNpcTarget(n, enemies[wolf].home);
                        return true;
                    }
                }
            }
        }
        else
        {
            SetNpcRoutine(index);
            return true;
        }
    }
    else if (index == survivor)
    {
        n.targetNpc = -2;
        if (n.health < 55)
        {
            n.action = "부상으로 움직이지 못하고 구조 기다림";
            SetNpcTarget(n, n.position);
            return true;
        }
        bool accompanied = npcs[guide].health > 0 && Distance(n.position, npcs[guide].position) < 5 &&
                           map.ClearLine(n.position, npcs[guide].position);
        accompanied = accompanied ||
                      (health > 0 && Distance(player, n.position) < 5 && map.ClearLine(player, n.position));
        bool closeWolf = false;
        for (int wolf : settlementStory.wolves)
            closeWolf =
                closeWolf || (!enemies[wolf].dead && Distance(enemies[wolf].position, n.position) < 4 &&
                                 map.ClearLine(n.position, enemies[wolf].position));
        n.action = settlementStory.returned ? "살아 돌아와 거처에서 회복"
                   : closeWolf              ? "가까운 늑대를 피해 귀환 대기"
                   : accompanied            ? "동행자와 실제로 정착지 귀환"
                                            : "혼자 걷지 않고 동행자 기다림";
        n.reason = "응급 처치만으로 귀환이 완료되는 것은 아니다.";
        SetNpcTarget(n, !settlementStory.returned && accompanied && !closeWolf ? n.home : n.position);
        return true;
    }
    else if (index == builder)
    {
        n.targetNpc = -2;
        n.action = settlementStory.repaired         ? "보수한 경계 구역 순찰"
                   : settlementStory.materials >= 2 ? "귀환한 자재로 경계 보수"
                                                    : "자기 경계터에서 시아와 자재 기다림";
        n.reason = "돌아올 사람의 자리를 버리지 않고 생활 경계를 고친다.";
        float nearest = 6;
        for (size_t i = 0; i < enemies.size(); ++i)
        {
            const auto& e = enemies[i];
            float distance = Distance(n.position, e.position);
            if (!e.dead && distance < nearest && Distance(e.position, n.home) < 10 &&
                map.ClearLine(n.position, e.position))
            {
                nearest = distance;
                n.targetEnemy = static_cast<int>(i);
            }
        }
        if (n.targetEnemy >= 0)
            SetNpcTarget(n, enemies[n.targetEnemy].position);
        else if (settlementStory.returned && !settlementStory.unloaded && npcs[survivor].health > 0)
        {
            bool sees = Distance(n.position, npcs[survivor].position) < 12 &&
                        map.ClearLine(n.position, npcs[survivor].position);
            n.targetNpc = sees ? survivor : -2;
            n.action = "귀환한 시아에게 자재 직접 수령";
            SetNpcTarget(n, sees ? NpcMeetingPoint(index, survivor) : npcs[survivor].home);
        }
        else
            SetNpcTarget(n,
                settlementStory.repaired && n.dailyReady ? n.dailySpots[static_cast<int>(clock / 16) % 4]
                                                         : n.home);
        return true;
    }
    else
    {
        if (!settlementStory.reunited)
            target = survivor;
        else if (!settlementStory.reported)
            target = namedNpcs[5];
        else
        {
            n.targetNpc = -2;
            n.action = settlementStory.returned ? "시아의 귀환 뒤 자기 생활 준비"
                                                : "자기 거처에서 돌아올 사람 기다림";
            SetNpcTarget(n, n.home);
            return true;
        }
        n.action = "나린에게 시아의 실제 귀환 소식 전달";
        n.reason = "떠날 길을 협상하더라도 정착지에 남은 사람을 잊지 말아야 한다.";
    }
    if (target < 0 || npcs[target].health <= 0 || n.relations[target] < -10)
    {
        n.targetNpc = -2;
        n.action = "담당자 부재·갈등으로 맡은 일 중단";
        SetNpcTarget(n, n.home);
        return true;
    }
    bool sees =
        Distance(n.position, npcs[target].position) < 12 && map.ClearLine(n.position, npcs[target].position);
    if (index == family && target == survivor && !settlementStory.returned)
    {
        n.targetNpc = -2;
        n.action = "시아가 돌아올 거처의 별도 자리에서 기다림";
        SetNpcTarget(n, NpcSpacePoint(index, npcs[survivor].home, 3.5f));
        return true;
    }
    n.targetNpc = sees ? target : -2;
    Point meeting = npcs[target].home;
    if (index == guide)
        meeting = settlementStory.site;
    else if (index == family && target == namedNpcs[5] && npcs[target].dailyReady)
        meeting = npcs[target].dailySpots[static_cast<int>(clock / 24) % 4];
    SetNpcTarget(n, sees ? NpcMeetingPoint(index, target) : meeting);
    return true;
}

bool LevelOne::SettlementContact(int index, int target)
{
    if (!IsSettlementActor(index))
        return false;
    int guide = settlementStory.actors[0], survivor = settlementStory.actors[1],
        family = settlementStory.actors[3];
    if (index == guide && target == survivor && !settlementStory.aided && npcs[index].supplies > 0)
    {
        --npcs[index].supplies;
        npcs[target].health = std::min(100, npcs[target].health + 25);
        settlementStory.aided = true;
        NpcRelationshipEvent(index,
            target,
            "에덴이 시아에게 자기 응급 물자 하나를 써 몸을 일으키게 도왔다. 이제 실제로 돌아가야 한다.",
            10);
    }
    else if (index == family && target == survivor && settlementStory.returned && !settlementStory.reunited)
    {
        settlementStory.reunited = true;
        NpcRelationshipEvent(index,
            target,
            "피나가 시아의 귀환을 자기 눈으로 확인했다. 살아 돌아온 가족의 소식을 이제 나린에게 전한다.",
            12);
    }
    else if (index == family && target == namedNpcs[5] && settlementStory.returned &&
             !settlementStory.reported)
    {
        settlementStory.reported = true;
        NpcRelationshipEvent(index,
            target,
            "피나가 나린에게 시아의 귀환을 직접 알렸다. 나린은 정착지에 남은 가족의 사정을 기억한다.",
            10);
    }
    npcs[index].timer = 0;
    return true;
}

void LevelOne::UpdateSettlementStory(float dt)
{
    if (std::find(settlementStory.actors.begin(), settlementStory.actors.end(), -1) !=
        settlementStory.actors.end())
        return;
    int guide = settlementStory.actors[0], survivor = settlementStory.actors[1],
        builder = settlementStory.actors[2], family = settlementStory.actors[3];
    auto& n = npcs[survivor];
    if (!settlementStory.returned && n.health > 0 && Distance(n.position, n.home) < 1.2f)
    {
        settlementStory.returned = true;
        n.personalMemory = "동행자의 도움으로 살아서 자기 거처까지 돌아왔다.";
        int rescuer = npcs[guide].health > 0 && Distance(npcs[guide].position, n.position) < 5 ? guide
                      : health > 0 && Distance(player, n.position) < 5                         ? -1
                                                                                               : -2;
        NpcEvent("rescue", rescuer, survivor, n.position, n.personalMemory);
        if (npcs[family].health > 0)
            npcs[family].timer = 0;
    }
    if (settlementStory.returned && !settlementStory.unloaded && n.health > 0)
    {
        // 자재는 시아가 들고 나온 짐에 남아 있음. 코단이 직접 받아야 사용할 수 있음.
        if (npcs[builder].health > 0 && Distance(npcs[builder].position, n.position) < 2.2f &&
            map.ClearLine(npcs[builder].position, n.position))
        {
            settlementStory.materials += 2;
            settlementStory.unloaded = true;
            npcs[builder].timer = 0;
            npcs[builder].targetNpc = -2;
            NpcRelationshipEvent(survivor,
                builder,
                "시아가 지켜 온 가죽 자재 두 개를 코단에게 직접 건넸다. 돌아온 사람의 짐으로 경계를 고친다.",
                8);
        }
    }
    auto& repairer = npcs[builder];
    bool safe = repairer.health > 0 && repairer.targetEnemy < 0 && repairer.targetNpc == -2 &&
                Distance(repairer.position, repairer.home) < 1;
    if (safe && settlementStory.materials >= 2 && !settlementStory.repaired)
    {
        settlementStory.repair += dt;
        if (settlementStory.repair >= 20)
        {
            settlementStory.materials -= 2;
            settlementStory.repaired = true;
            repairer.health = std::min(100, repairer.health + 20);
            repairer.personalMemory =
                "받은 자재로 자기 경계 구역을 보수했다. 남은 사람을 지킬 준비를 계속한다.";
            NpcEvent("repair", builder, -2, repairer.position, repairer.personalMemory);
        }
    }
    int taren = namedNpcs[4];
    if (!settlementStory.tarenAdvice && taren >= 0 && npcs[taren].health > 0 && npcs[guide].health > 0 &&
        Distance(npcs[taren].position, npcs[guide].position) < 5 &&
        map.ClearLine(npcs[taren].position, npcs[guide].position))
    {
        settlementStory.tarenAdvice = true;
        NpcRelationshipEvent(taren,
            guide,
            "타렌이 에덴에게 부상자가 걸을 속도를 지키라고 직접 당부했다. 먼저 떠날 사람도 돌아올 사람을 기억한다.",
            5);
    }
    int narin = namedNpcs[5], seon = namedNpcs[7];
    if (settlementStory.reported && settlementStory.repaired && npcAftermath.agreementReported &&
        !settlementStory.agreement && narin >= 0 && seon >= 0 && npcs[narin].health > 0 &&
        npcs[seon].health > 0 && Distance(npcs[narin].position, npcs[seon].position) < 2.2f &&
        map.ClearLine(npcs[narin].position, npcs[seon].position))
    {
        settlementStory.agreement = true;
        NpcRelationshipEvent(narin,
            seon,
            "나린이 세온에게 정착지 가족의 귀환과 경계 보수 소식을 전했다. 둘은 떠날 길뿐 아니라 남을 자리도 지키기로 했다.",
            6);
    }
    if (settlementStory.promised && n.health > 0 && !settlementStory.returned &&
        Distance(player, n.position) < 5 && map.ClearLine(player, n.position))
    {
        settlementStory.escort += Distance(n.position, settlementStory.lastSurvivor);
        if (settlementStory.escort >= 15)
            settlementStory.helped = true;
    }
    settlementStory.lastSurvivor = n.position;
}

bool LevelOne::InteractSettlementStory(int index)
{
    if (!IsSettlementActor(index))
        return false;
    settlementStory.selected = index;
    panel = Panel::SettlementStory;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

std::string LevelOne::SettlementStoryDescription() const
{
    if (settlementStory.selected < 0)
        return "";
    const auto& n = npcs[settlementStory.selected];
    std::string text =
        n.name + "\n목표: " + n.personalGoal + "\n지금: " + n.action + "\n기억: " + n.personalMemory +
        "\n구조 순서: " + (settlementStory.priority == 1 ? "응급 처치 먼저" : "늑대 길 정리 먼저") +
        " / 시아 귀환: " + (settlementStory.returned ? "실제로 귀환함" : "귀환 전") +
        "\n경계 보수: " + (settlementStory.repaired ? "완료" : "자재와 작업 필요") +
        " / 나린에게 소식: " + (settlementStory.reported ? "직접 전달" : "아직 전달 전");
    text += "\n인연: ";
    bool connected = false;
    for (int actor : settlementStory.actors)
    {
        if (actor < 0 || actor == settlementStory.selected)
            continue;
        auto relation = n.relations.find(actor);
        if (relation != n.relations.end() && relation->second != 0)
        {
            text += (connected ? " / " : "") + npcs[actor].name + " " + std::to_string(relation->second);
            connected = true;
        }
    }
    if (!connected)
        text += "아직 함께 해결한 일이 없다.";
    for (int actor : settlementStory.actors)
        if (actor >= 0 && npcs[actor].health <= 0)
            text += "\n" + npcs[actor].name + " 사망 · 맡은 일 중단";
    return text;
}

void LevelOne::SettlementStoryAction(int action)
{
    int selected = settlementStory.selected;
    if (selected < 0 || npcs[selected].relations[-1] < -10)
    {
        Notice("당신에게 받은 피해 때문에 구조를 맡길 수 없다고 한다.");
        return;
    }
    int guide = settlementStory.actors[0], survivor = settlementStory.actors[1],
        builder = settlementStory.actors[2];
    auto reach = [&](int actor)
    {
        return actor >= 0 && npcs[actor].health > 0 && npcs[actor].relations[-1] >= -10 &&
               Distance(player, npcs[actor].position) < 3 && map.ClearLine(player, npcs[actor].position);
    };
    if ((action == 1 || action == 2) && reach(guide))
    {
        settlementStory.priority = action;
        npcs[guide].timer = 0;
        Notice(action == 1 ? "에덴이 부상자 응급 처치를 먼저 시도한다. 늑대가 가까우면 귀환은 멈출 수 있다."
                           : "에덴이 늑대 귀환로를 먼저 정리한 뒤 시아에게 간다.");
    }
    else if (action == 3 && reach(survivor) && progress.herbs > 0 && npcs[survivor].health < 100)
    {
        --progress.herbs;
        npcs[survivor].health = std::min(100, npcs[survivor].health + 40);
        settlementStory.aided = true;
        settlementStory.helped = true;
        npcs[survivor].relations[-1] = std::min(100, npcs[survivor].relations[-1] + 12);
        npcs[survivor].personalMemory =
            "당신이 자기 약초로 내 상처를 돌봐 주었다. 이제 돌아갈 동행자가 필요하다.";
        Notice(npcs[survivor].personalMemory);
    }
    else if (action == 4 && reach(builder) && progress.hides >= 2 && settlementStory.materials < 2 &&
             !settlementStory.repaired)
    {
        progress.hides -= 2;
        settlementStory.materials += 2;
        settlementStory.helped = true;
        npcs[builder].relations[-1] = std::min(100, npcs[builder].relations[-1] + 10);
        Notice("코단에게 가죽 자재 두 개를 직접 보탰다. 시아의 생환은 별도로 확인해야 한다.");
    }
    else if (action == 5 && npcs[survivor].health > 0)
    {
        settlementStory.promised = true;
        Notice("시아의 귀환에 동행하겠다고 약속했다. 실제로 시야 안에서 15칸 이상 함께 걸어야 한다.");
    }
    else if (action == 6)
    {
        journal.push_back("돌아올 사람의 자리: " + SettlementStoryDescription());
        if (settlementStory.returned && settlementStory.repaired && settlementStory.reported &&
            settlementStory.helped && !settlementStory.rewarded)
        {
            settlementStory.rewarded = true;
            progress.AddExperience(80);
            Notice("돌아올 사람의 자리를 도와 경험치 80을 받았다. 같은 보상은 반복 지급하지 않는다.");
        }
        else
            Notice("직접 들은 정착지 사정을 J에 기록했다.");
    }
    else
        Notice("순서는 에덴에게, 치료는 시아에게, 자재는 코단에게 직접 다가가 부탁하자.");
}
