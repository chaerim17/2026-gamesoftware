#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

void LevelOne::NpcRelationshipEvent(int actor, int target, const std::string& text, int trust)
{
    if (actor < 0 || target < 0)
        return;
    auto& a = npcs[actor];
    auto& b = npcs[target];
    a.personalMemory = b.personalMemory = text;
    a.relations[target] = std::clamp(a.relations[target] + trust, -100, 100);
    b.relations[actor] = std::clamp(b.relations[actor] + trust, -100, 100);
    NpcEvent("relationship", actor, target, a.position, text);
    if (Distance(player, a.position) < 15 && map.ClearLine(player, a.position))
    {
        journal.push_back(text);
        Notice(text);
    }
}

bool LevelOne::PlanNpcAftermath(int index)
{
    auto& n = npcs[index];
    if (n.communityRole == 2 && npcAftermath.escortReleased)
    {
        n.personalGoal = npcAftermath.complaint
                             ? "마로에게 직접 들은 피해를 기억하며 담당 교역로를 지킨다."
                             : "엘라의 치료 호위를 마치고 교역마을로 돌아가 상인의 사정을 확인한다.";
        int merchant = namedNpcs[0];
        if (!npcAftermath.complaint && merchant >= 0 && npcs[merchant].health > 0 &&
            Distance(n.position, npcs[merchant].position) < 12 &&
            map.ClearLine(n.position, npcs[merchant].position))
        {
            n.targetNpc = merchant;
            n.action = "귀환한 상인에게 길의 사정 확인";
            n.reason = "호위를 마친 뒤 자기 담당 교역로의 안전을 다시 살핀다.";
            SetNpcTarget(n, NpcMeetingPoint(index, merchant));
        }
        else
        {
            SetNpcRoutine(index);
        }
        return true;
    }
    if (n.communityRole == 8 && npcAftermath.familyVisit && npcAftermath.questReports[8] &&
        !npcAftermath.valleyReport && namedNpcs[6] >= 0)
    {
        int visitor = namedNpcs[6];
        if (npcs[visitor].health > 0 && Distance(n.position, npcs[visitor].position) < 12 &&
            map.ClearLine(n.position, npcs[visitor].position))
        {
            n.targetNpc = -2;
            n.action = "기다리던 레나에게 계곡 길의 소식 전달";
            n.reason = "플레이어에게 직접 들은 해결 경위를 전하기 위해 찾아간다.";
            SetNpcTarget(n, NpcMeetingPoint(index, visitor));
            return true;
        }
    }
    if (n.communityRole == 6 && npcAftermath.familyVisit && !npcAftermath.valleyReport)
    {
        int resident = namedNpcs[8];
        if (resident >= 0 && npcs[resident].health > 0)
        {
            n.targetNpc = -2;
            n.action = "계곡의 별도 대기 자리에서 길의 소식 기다림";
            n.personalGoal = "하단에게 부탁한 확인이 끝나기까지 자기 야영 자리에서 다음 여정을 준비한다.";
            SetNpcTarget(n, NpcSpacePoint(index, npcs[resident].home, 5.f));
            return true;
        }
    }
    if (n.communityRole == 6 && n.communityStage >= 2 && !npcAftermath.familyVisit)
    {
        int resident = namedNpcs[8];
        if (resident < 0)
            return false;
        bool sees = Distance(n.position, npcs[resident].position) < 12 &&
                    map.ClearLine(n.position, npcs[resident].position);
        n.personalGoal = "나린에게 확인한 가족의 계곡행 전언을 하단에게 직접 대조한다.";
        n.action = "계곡 주민에게 가족 전언 확인하러 이동";
        n.reason = "다른 사람의 추측으로 가족의 생사를 단정하지 않는다.";
        n.targetNpc = -2;
        if (sees && npcs[resident].health <= 0)
        {
            n.personalMemory = "하단의 죽음을 직접 확인했다. 계곡 주민에게 전언을 대조할 수 없게 되었다.";
            npcAftermath.familyVisit = true;
            return false;
        }
        SetNpcTarget(n, sees ? NpcMeetingPoint(index, resident) : npcs[resident].home);
        return true;
    }
    return false;
}

void LevelOne::UpdateNpcAftermath(float dt)
{
    auto near = [&](int a, int b, float distance = 2.2f)
    {
        return a >= 0 && b >= 0 && npcs[a].health > 0 && npcs[b].health > 0 &&
               Distance(npcs[a].position, npcs[b].position) < distance &&
               map.ClearLine(npcs[a].position, npcs[b].position);
    };
    int maro = namedNpcs[0], ella = namedNpcs[1], adel = namedNpcs[2], taren = namedNpcs[4];
    int narin = namedNpcs[5], lena = namedNpcs[6], seon = namedNpcs[7], hadan = namedNpcs[8],
        gaar = namedNpcs[9];
    if (maro < 0 || ella < 0 || adel < 0 || taren < 0 || narin < 0 || lena < 0 || seon < 0 || hadan < 0 ||
        gaar < 0)
        return;
    if (!npcAftermath.escortReleased && npcs[ella].communityStage >= 2 && near(ella, adel, 8))
    {
        npcAftermath.escortReleased = true;
        NpcRelationshipEvent(
            ella, adel, "엘라가 치료를 마쳤다고 아델에게 직접 알렸다. 아델은 교역마을 경계로 복귀한다.", 6);
        npcs[adel].targetNpc = -2;
        npcs[adel].timer = 0;
    }
    if (!npcAftermath.doanReport && doanDelivered && caravan.stage == CaravanStage::Arrived &&
        near(caravan.merchant, maro, 4))
    {
        npcAftermath.doanReport = true;
        bool helped = caravan.helped && npcs[caravan.merchant].relations[-1] >= 0;
        if (helped)
            npcs[maro].relations[-1] = std::min(100, npcs[maro].relations[-1] + 8);
        NpcRelationshipEvent(caravan.merchant,
            maro,
            helped
                ? "도안이 마로에게 플레이어의 구조와 운송 경위를 직접 전했다. 마로는 도움을 준 일을 거래 신뢰에 반영한다."
                : "도안이 마로에게 실제 운송 경위를 전했다. 플레이어가 돕지 않은 구조 공적은 부여하지 않는다.",
            8);
    }
    bool ended = supplyStory.phase == SupplyPhase::Completed || supplyStory.phase == SupplyPhase::Failed ||
                 supplyStory.phase == SupplyPhase::Robbed;
    if (!npcAftermath.complaint && ended && near(maro, adel))
    {
        npcAftermath.complaint = true;
        NpcRelationshipEvent(maro,
            adel,
            npcAftermath.robbed
                ? "마로가 아델에게 직접 겪은 약탈 피해를 알렸다. 아델은 제보만으로 사람을 공격하지 않고 담당 교역로를 경계한다."
                : "마로가 아델에게 보급 행렬의 결과와 길의 위험을 직접 전했다. 아델은 귀환한 상인과 담당 교역로를 살핀다.",
            6);
        npcs[adel].timer = 0;
        npcs[adel].targetNpc = -2;
    }
    if (!npcAftermath.agreementReported && near(seon, narin) && npcs[seon].communityStage >= 2 &&
        npcs[narin].communityStage >= 2)
    {
        npcAftermath.agreementReported = true;
        NpcRelationshipEvent(seon,
            narin,
            "세온이 정착 합의의 결과를 나린에게 보고했다. 두 사람은 협상 자리에서 떠나 각자의 준비를 계속한다.",
            5);
        npcs[seon].targetNpc = -2;
        npcs[seon].timer = 0;
    }
    if (ended && npcAftermath.robbed && supplyStory.appeased && !npcAftermath.restitution &&
        npcs[gaar].health >= 30 && npcs[gaar].supplies > 1 && npcs[taren].health > 0)
    {
        auto& bandit = npcs[gaar];
        bandit.personalGoal = "약탈 뒤 받은 화해의 약속을 지키고 타렌에게 물자 하나를 돌려준다.";
        bandit.action = "캠프 경계에서 반환할 상대를 찾음";
        bandit.reason = "받은 식량에 대한 약속은 말이 아니라 실제 반환으로 보인다.";
        bool sees = near(gaar, taren, 12);
        MoveStoryActor(2, sees ? NpcMeetingPoint(gaar, taren) : map.Camp(), 2.5f, dt);
        if (near(gaar, taren) && npcs[taren].supplies < 100)
        {
            --bandit.supplies;
            ++npcs[taren].supplies;
            npcAftermath.restitution = true;
            bandit.relations[taren] = std::max(-5, bandit.relations[taren]);
            npcs[taren].relations[gaar] = std::max(-5, npcs[taren].relations[gaar]);
            NpcRelationshipEvent(gaar,
                taren,
                "가르가 타렌에게 물자 한 개를 실제로 돌려주었다. 타렌은 피해를 잊지 않되 이번 반환을 받아들였다.",
                3);
        }
    }
    if (!npcAftermath.familyVisit && npcs[lena].communityStage >= 2 && near(lena, hadan))
    {
        npcAftermath.familyVisit = true;
        NpcRelationshipEvent(lena,
            hadan,
            "레나가 하단에게 가족의 계곡행 전언을 대조해 달라고 부탁했다. 하단은 확인하지 못한 생존을 약속하지 않고 계곡 길의 안전부터 살피기로 했다.",
            8);
        npcs[lena].timer = 0;
    }
    if (npcAftermath.familyVisit && !npcAftermath.valleyReport && npcAftermath.questReports[8] &&
        near(lena, hadan))
    {
        npcAftermath.valleyReport = true;
        NpcRelationshipEvent(hadan,
            lena,
            "하단이 직접 전해 들은 계곡 위협 해결 소식을 레나에게 알렸다. 레나는 계곡행 준비를 할 수 있게 되었지만 가족과 재회한 것은 아니다.",
            8);
        npcs[lena].personalGoal = "안전해진 계곡으로 다음 여정을 준비하며 가족의 행방을 계속 확인한다.";
    }
}

bool LevelOne::InteractNpcAftermath(int index)
{
    auto& n = npcs[index];
    int role = n.communityRole;
    if (role < 0 || role == 0 || role == 4 || role == 9)
        return false;
    if (n.relations[-1] < -10)
    {
        Notice(n.name + ": 당신에게 받은 피해가 남아 있다. 지금은 사정을 맡길 수 없다.");
        return true;
    }
    if (!npcAftermath.questReports[role] && n.village >= 0 && progress.townStates[n.village] == 3)
    {
        npcAftermath.questReports[role] = true;
        n.relations[-1] = std::min(100, n.relations[-1] + 10);
        n.personalMemory = "당신에게 직접 마을 의뢰를 마친 경위를 들었다. 도움을 준 일은 기억하겠다.";
        NpcEvent("report", -1, index, n.position, n.name + "에게 마을 의뢰를 마친 경위를 직접 전했다.");
    }
    if (role == 1 && health < progress.MaxHealth() && n.supplies > 0)
    {
        --n.supplies;
        health = progress.MaxHealth();
        NpcEvent("heal", index, -1, n.position, "엘라가 자기 약초로 플레이어를 치료했다.");
    }
    storyTitle = n.name + " · 사정과 인연";
    storyText = std::string(n.personality) + "\n목표: " + n.personalGoal + "\n지금: " + n.action +
                "\n이유: " + n.reason + "\n기억: " + n.personalMemory +
                "\n당신에 대한 신뢰: " + std::to_string(n.relations[-1]);
    int shown = 0;
    for (int other : namedNpcs)
    {
        if (other < 0 || other == index)
            continue;
        auto relation = n.relations.find(other);
        if (relation != n.relations.end() && relation->second != 0)
        {
            storyText += "\n" + npcs[other].name + "에 대한 신뢰: " + std::to_string(relation->second);
            if (++shown == 3)
                break;
        }
    }
    journal.push_back(n.name + ": " + n.action + " / " + n.personalMemory);
    choosingRoute = false;
    npcRelationshipPanel = true;
    panel = Panel::Story;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}
