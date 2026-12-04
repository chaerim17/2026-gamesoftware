#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

bool LevelOne::IsValleyActor(int index) const
{
    return index >= 0 &&
           std::find(valleyStory.actors.begin(), valleyStory.actors.end(), index) != valleyStory.actors.end();
}

void LevelOne::BeginValleyStory()
{
    valleyStory = ValleyStory{};
    const int services[] = {8, 5, 4, 7};
    const char* names[] = {"물길지기 베하", "씨앗지기 누르", "보수공 에론", "피난민 대표 미나"};
    const char* goals[] = {"들어올 사람을 막기보다 함께 쓸 물길을 지킬 조건을 확인한다.",
        "씨앗을 빌려주되 함께 일하고 수확으로 갚는 약속을 확인한다.",
        "물길과 쉼터 중 맡은 일을 먼저 고치고 남은 자재를 직접 받는다.",
        "머물 곳을 얻고 씨앗을 빌려 일한 수확으로 이웃의 신뢰를 얻는다."};
    for (int role = 0; role < 4; ++role)
    {
        for (size_t i = 0; i < npcs.size(); ++i)
        {
            auto& n = npcs[i];
            if (n.guardDuty || n.village != 4 || n.communityRole >= 0 || n.service != services[role] ||
                IsValleyActor(static_cast<int>(i)))
                continue;
            valleyStory.actors[role] = static_cast<int>(i);
            n.name = names[role];
            n.role = names[role];
            n.personalGoal = goals[role];
            n.personalMemory = "같은 물과 씨앗을 나눌 조건을 서로 확인하고 있다.";
            n.home = n.position = n.target =
                NpcSpacePoint(static_cast<int>(i), map.Workplace(4, n.service), 1.8f);
            n.dailySpots[0] = n.home;
            n.route.clear();
            n.targetNpc = -2;
            n.targetEnemy = -1;
            n.contactUntil = 0;
            n.health = role == 3 ? 65 : 100;
            n.supplies = role == 1 ? 3 : n.supplies;
            break;
        }
    }
    if (std::find(valleyStory.actors.begin(), valleyStory.actors.end(), -1) == valleyStory.actors.end())
    {
        int builder = valleyStory.actors[2], newcomer = valleyStory.actors[3];
        valleyStory.field = map.Workplace(4, 3);
        valleyStory.waterWork = NpcSpacePoint(builder, npcs[valleyStory.actors[0]].home, 3.f);
        valleyStory.restSpot = NpcSpacePoint(newcomer, npcs[builder].home, 3.f);
    }
}

bool LevelOne::PlanValleyNpc(int index)
{
    if (std::find(valleyStory.actors.begin(), valleyStory.actors.end(), -1) != valleyStory.actors.end())
        return false;
    auto& n = npcs[index];
    int water = valleyStory.actors[0], seeds = valleyStory.actors[1], builder = valleyStory.actors[2],
        newcomer = valleyStory.actors[3];
    int target = -1;
    if (!IsValleyActor(index))
    {
        bool familyNews =
            npcAftermath.familyVisit && npcAftermath.questReports[8] && !npcAftermath.valleyReport;
        if (index != namedNpcs[8] || n.communityStage < 2 || valleyStory.hadanBriefed || familyNews)
            return false;
        target = seeds;
        n.action = "정착 협상의 조건을 씨앗지기에게 직접 설명";
        n.reason = "세온과 맺은 약속을 기존 주민과도 직접 나눈다.";
    }
    else if (index == water || index == seeds)
    {
        n.targetNpc = -2;
        n.action = index == water ? "자기 물길 작업터에서 공동 이용 조건 살핌"
                                  : "자기 씨앗 창고에서 대여와 반환 기다림";
        n.reason = "함께 일한 결과와 실제 반환을 보고 신뢰를 쌓는다.";
        SetNpcTarget(n, n.home);
        return true;
    }
    else if (index == builder)
    {
        if (valleyStory.water && valleyStory.shelter)
        {
            SetNpcRoutine(index);
            return true;
        }
        if (valleyStory.materials < 2 && !valleyStory.reserveGiven &&
            (valleyStory.water || valleyStory.shelter))
            target = water;
        else
        {
            if (!valleyStory.workKind && valleyStory.materials >= 2)
            {
                int job = valleyStory.priority;
                if ((job == 1 && valleyStory.water) || (job == 2 && valleyStory.shelter))
                    job = job == 1 ? 2 : 1;
                valleyStory.materials -= 2;
                valleyStory.workKind = job;
                valleyStory.work = 0;
            }
            n.targetNpc = -2;
            n.action = valleyStory.workKind == 1   ? "공동 물길 보수 작업"
                       : valleyStory.workKind == 2 ? "피난민 쉼터 보수 작업"
                                                   : "자재 인계를 기다림";
            n.reason = "물길과 쉼터는 같은 자재를 중복해 쓸 수 없다.";
            SetNpcTarget(n, valleyStory.workKind == 1 ? valleyStory.waterWork : n.home);
            return true;
        }
        n.action = "베하에게 첫 작업 결과를 보고하고 남은 자재 요청";
        n.reason = "보수 결과를 직접 보여 주고 보관 자재를 받아야 한다.";
    }
    else
    {
        if (valleyStory.shelter && !valleyStory.rested)
        {
            n.targetNpc = -2;
            n.action = "보수된 쉼터로 걸어가 몸을 쉬게 함";
            n.reason = "쉼터가 생겨도 직접 도착해 쉬어야 회복한다.";
            SetNpcTarget(n, valleyStory.restSpot);
            return true;
        }
        if (valleyStory.repaid && !valleyStory.welcomed)
            target = water;
        else if (!valleyStory.loan || (valleyStory.harvest >= 2 && !valleyStory.repaid))
            target = seeds;
        else if (!valleyStory.repaid)
        {
            n.targetNpc = -2;
            n.action = "개인 밭에서 빌린 씨앗을 심고 돌봄";
            n.reason = "실제로 밭에 머물며 작업해야 수확이 생긴다.";
            SetNpcTarget(n, valleyStory.field);
            return true;
        }
        else
        {
            SetNpcRoutine(index);
            return true;
        }
        n.action = valleyStory.repaid ? "베하에게 실제 상환 결과를 알림"
                   : valleyStory.loan ? "누르에게 수확으로 씨앗 빚 갚기"
                                      : "누르에게 공동 경작할 씨앗 요청";
        n.reason = "같이 살 약속을 말과 대금만으로 끝내지 않는다.";
    }
    if (target < 0 || npcs[target].health <= 0 || n.relations[target] < -10)
    {
        n.targetNpc = -2;
        n.action = "담당자 부재·갈등으로 약속 이행 대기";
        SetNpcTarget(n, n.home);
        return true;
    }
    bool sees =
        Distance(n.position, npcs[target].position) < 12 && map.ClearLine(n.position, npcs[target].position);
    n.targetNpc = sees ? target : -2;
    SetNpcTarget(n, sees ? NpcMeetingPoint(index, target) : npcs[target].home);
    return true;
}

bool LevelOne::ValleyContact(int index, int target)
{
    int water = valleyStory.actors[0], seeds = valleyStory.actors[1], builder = valleyStory.actors[2],
        newcomer = valleyStory.actors[3];
    if (index == namedNpcs[8] && target == seeds && !valleyStory.hadanBriefed &&
        npcs[index].communityStage >= 2)
    {
        valleyStory.hadanBriefed = true;
        NpcRelationshipEvent(index,
            target,
            "하단이 누르에게 세온과 맺은 정착 조건을 직접 설명했다. 씨앗은 실제 일과 상환으로 신뢰를 확인하기로 했다.",
            6);
        npcs[index].timer = 0;
        return true;
    }
    if (!IsValleyActor(index))
        return false;
    if (index == builder && target == water && !valleyStory.reserveGiven && valleyStory.reserve >= 2 &&
        (valleyStory.water || valleyStory.shelter))
    {
        valleyStory.reserve -= 2;
        valleyStory.materials += 2;
        valleyStory.reserveGiven = true;
        NpcRelationshipEvent(index,
            target,
            "에론이 첫 보수 결과를 베하에게 직접 보고했다. 베하는 보관하던 자재 두 개를 다음 보수에 내주었다.",
            8);
    }
    else if (index == newcomer && target == seeds && !valleyStory.loan && valleyStory.water &&
             npcs[target].supplies >= 2)
    {
        npcs[target].supplies -= 2;
        valleyStory.seeds = 2;
        valleyStory.loan = true;
        NpcRelationshipEvent(index,
            target,
            "누르가 복구된 물길을 함께 쓸 미나에게 씨앗 두 몫을 빌려주었다. 미나는 수확으로 갚기로 했다.",
            6);
    }
    else if (index == newcomer && target == seeds && valleyStory.harvest >= 2 && !valleyStory.repaid &&
             npcs[target].supplies <= 98)
    {
        valleyStory.harvest -= 2;
        npcs[target].supplies += 2;
        valleyStory.repaid = true;
        if (valleyStory.harvest > 0 && npcs[index].supplies < 100)
        {
            --valleyStory.harvest;
            ++npcs[index].supplies;
        }
        NpcRelationshipEvent(index,
            target,
            "미나가 직접 거둔 곡물 두 몫으로 누르에게 빚을 갚았다. 남은 한 몫은 피난민의 식량으로 남겼다.",
            12);
    }
    else if (index == newcomer && target == water && valleyStory.repaid && !valleyStory.welcomed)
    {
        valleyStory.welcomed = true;
        NpcRelationshipEvent(index,
            target,
            "미나가 씨앗을 빌려 일하고 갚은 경위를 베하에게 직접 전했다. 베하는 미나를 함께 물길을 돌볼 이웃으로 받아들였다.",
            10);
    }
    npcs[index].timer = 0;
    return true;
}

void LevelOne::UpdateValleyStory(float dt)
{
    if (std::find(valleyStory.actors.begin(), valleyStory.actors.end(), -1) != valleyStory.actors.end())
        return;
    int builder = valleyStory.actors[2], newcomer = valleyStory.actors[3];
    auto safe = [&](int index)
    {
        const auto& n = npcs[index];
        if (n.health <= 0 || n.targetNpc != -2 || n.targetEnemy >= 0 || n.action == "도주·안전 확보")
            return false;
        for (const auto& e : enemies)
            if (!e.dead && Distance(e.position, n.position) < 4 && map.ClearLine(e.position, n.position))
                return false;
        return true;
    };
    Point worksite = valleyStory.workKind == 1 ? valleyStory.waterWork : npcs[builder].home;
    if (valleyStory.workKind && safe(builder) && Distance(npcs[builder].position, worksite) < 1)
    {
        valleyStory.work += dt;
        if (valleyStory.work >= 20)
        {
            if (valleyStory.workKind == 1)
                valleyStory.water = true;
            else
                valleyStory.shelter = true;
            npcs[builder].personalMemory = valleyStory.workKind == 1
                                               ? "공동 물길의 보수를 끝냈다. 씨앗 대여의 조건을 갖췄다."
                                               : "피난민 쉼터를 보수했다. 직접 들어와 쉴 자리가 생겼다.";
            NpcEvent("repair", builder, -2, worksite, npcs[builder].personalMemory);
            valleyStory.workKind = 0;
            npcs[builder].timer = 0;
        }
    }
    auto& n = npcs[newcomer];
    bool farming = valleyStory.loan && valleyStory.seeds == 2 && !valleyStory.repaid &&
                   Distance(n.position, valleyStory.field) < 1 && safe(newcomer);
    if (farming)
    {
        valleyStory.farming += dt;
        if (valleyStory.farming >= 30)
        {
            valleyStory.seeds = 0;
            valleyStory.harvest = 3;
            n.personalMemory = "빌린 씨앗으로 자기 밭을 돌봐 곡물 세 몫을 거뒀다. 직접 갚으러 가야 한다.";
            NpcEvent("harvest", newcomer, -2, n.position, n.personalMemory);
            n.timer = 0;
        }
    }
    if (valleyStory.shelter && !valleyStory.rested && Distance(n.position, valleyStory.restSpot) < 1 &&
        safe(newcomer))
    {
        valleyStory.rest += dt;
        if (valleyStory.rest >= 10)
        {
            n.health = std::min(100, n.health + 20);
            valleyStory.rested = true;
            n.personalMemory = "보수된 쉼터에 직접 도착해 쉬며 몸을 회복했다.";
            n.timer = 0;
        }
    }
    if (valleyStory.promised && farming && health > 0 && Distance(player, n.position) < 3 &&
        map.ClearLine(player, n.position))
    {
        valleyStory.cooperation += dt;
        if (valleyStory.cooperation >= 10)
            valleyStory.helped = true;
    }
}

bool LevelOne::InteractValleyStory(int index)
{
    if (!IsValleyActor(index))
        return false;
    valleyStory.selected = index;
    panel = Panel::ValleyStory;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

std::string LevelOne::ValleyStoryDescription() const
{
    if (valleyStory.selected < 0)
        return "";
    const auto& n = npcs[valleyStory.selected];
    std::string text = n.name + "\n목표: " + n.personalGoal + "\n지금: " + n.action +
                       "\n기억: " + n.personalMemory + "\n물길: " + (valleyStory.water ? "복구" : "보수 전") +
                       " / 쉼터: " + (valleyStory.shelter ? "복구" : "보수 전") + " / 보수 자재 " +
                       std::to_string(valleyStory.materials) + " / 보관 자재 " +
                       std::to_string(valleyStory.reserve) +
                       "\n씨앗 대여: " + (valleyStory.loan ? "받음" : "대기") +
                       " / 수확 상환: " + (valleyStory.repaid ? "완료" : "아직") +
                       " / 이웃 인정: " + (valleyStory.welcomed ? "직접 확인" : "아직");
    text += "\n인연: ";
    bool connected = false;
    for (int actor : valleyStory.actors)
    {
        if (actor < 0 || actor == valleyStory.selected)
            continue;
        auto it = n.relations.find(actor);
        if (it != n.relations.end() && it->second != 0)
        {
            text += (connected ? " / " : "") + npcs[actor].name + " " + std::to_string(it->second);
            connected = true;
        }
    }
    if (!connected)
        text += "아직 함께 이행한 약속이 없다.";
    for (int actor : valleyStory.actors)
        if (actor >= 0 && npcs[actor].health <= 0)
            text += "\n" + npcs[actor].name + " 사망 · 맡은 일 중단";
    return text;
}

void LevelOne::ValleyStoryAction(int action)
{
    int selected = valleyStory.selected, builder = valleyStory.actors[2], newcomer = valleyStory.actors[3];
    if (selected < 0 || npcs[selected].relations[-1] < -10)
    {
        Notice("당신에게 받은 피해 때문에 공동 작업을 맡길 수 없다고 한다.");
        return;
    }
    auto reach = [&](int index)
    {
        return index >= 0 && npcs[index].health > 0 && npcs[index].relations[-1] >= -10 &&
               Distance(player, npcs[index].position) < 3 && map.ClearLine(player, npcs[index].position);
    };
    if ((action == 1 || action == 2) && reach(builder))
    {
        valleyStory.priority = action;
        Notice(valleyStory.workKind ? "이미 쓰기 시작한 자재와 작업은 유지하고 다음 보수부터 순서를 적용한다."
               : action == 1        ? "물길을 먼저 고쳐 씨앗 대여와 경작을 앞당긴다."
                                    : "쉼터를 먼저 고쳐 미나가 몸을 쉴 자리를 마련한다.");
    }
    else if (action == 3 && reach(builder) && progress.salvage >= 2 && valleyStory.materials <= 2 &&
             !(valleyStory.water && valleyStory.shelter))
    {
        progress.salvage -= 2;
        valleyStory.materials += 2;
        valleyStory.helped = true;
        npcs[builder].relations[-1] = std::min(100, npcs[builder].relations[-1] + 10);
        Notice("에론에게 고철 두 개를 보수 자재로 직접 지원했다.");
    }
    else if (action == 4 && reach(newcomer) && progress.herbs > 0 && npcs[newcomer].health < 100)
    {
        --progress.herbs;
        npcs[newcomer].health = std::min(100, npcs[newcomer].health + 35);
        npcs[newcomer].relations[-1] = std::min(100, npcs[newcomer].relations[-1] + 10);
        valleyStory.helped = true;
        Notice("미나에게 자기 약초를 써 몸을 회복하도록 도왔다.");
    }
    else if (action == 5 && npcs[newcomer].health > 0)
    {
        valleyStory.promised = true;
        Notice(
            "미나의 밭일을 돕겠다고 약속했다. 실제 작업 중 시야 안 3칸 이내에서 10초 이상 함께 있어야 한다.");
    }
    else if (action == 6)
    {
        journal.push_back("같은 물을 나누는 약속: " + ValleyStoryDescription());
        if (valleyStory.water && valleyStory.shelter && valleyStory.welcomed && valleyStory.helped &&
            !valleyStory.rewarded)
        {
            valleyStory.rewarded = true;
            progress.AddExperience(80);
            Notice("함께 살 약속의 이행을 도와 경험치 80을 받았다. 같은 보상은 반복 지급하지 않는다.");
        }
        else
            Notice("직접 들은 계곡 주민들의 사정을 J에 기록했다.");
    }
    else
        Notice("보수 순서와 자재는 에론에게, 회복 지원은 미나에게 직접 다가가 부탁하자.");
}
