#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

namespace
{
    constexpr unsigned Ration = 1, FoodReturned = 2, Hunted = 4, ClinicDelivery = 8;
    constexpr unsigned Emergency = 16, Helped = 32, Rewarded = 64;
}

bool LevelOne::IsCampActor(int index) const
{
    return index >= 0 &&
           std::find(campStory.actors.begin(), campStory.actors.end(), index) != campStory.actors.end();
}

void LevelOne::BeginCampStory()
{
    campStory = CampStory{};
    const int services[] = {5, 1, 3, 8};
    const char* names[] = {"배급지기 로엔", "치료사 이샤", "정찰꾼 다무", "운반꾼 유나"};
    const char* goals[] = {"모든 식량을 한 번에 쓰지 않고 캠프가 버틸 몫을 지킨다.",
        "배급을 받아 다친 유나와 다무를 치료한다.",
        "출발할 한 끼를 받아 사냥하고 캠프에 식량을 돌려준다.",
        "다리를 치료하고 배급소 물자를 치료소로 직접 운반한다."};
    for (int role = 0; role < 4; ++role)
    {
        for (size_t i = 0; i < npcs.size(); ++i)
        {
            auto& n = npcs[i];
            if (n.guardDuty || n.village != 0 || n.communityRole >= 0 || n.service != services[role] ||
                IsCampActor(static_cast<int>(i)))
                continue;
            campStory.actors[role] = static_cast<int>(i);
            n.name = names[role];
            n.role = names[role];
            n.personalGoal = goals[role];
            n.line = "한 솥의 몫은 치료할 사람과 식량을 구할 사람 사이에서 나눠야 해요.";
            n.personalMemory = "오늘 남은 식량으로 캠프를 버텨야 한다.";
            n.home = n.position = n.target =
                NpcSpacePoint(static_cast<int>(i), map.Workplace(0, n.service), 1.8f);
            n.dailySpots[0] = n.home;
            n.route.clear();
            n.targetNpc = -2;
            n.targetEnemy = -1;
            n.contactUntil = 0;
            n.health = role == 3 ? 45 : role == 2 ? 60 : 100;
            n.supplies = role == 0 ? 1 : role == 1 ? 2 : 0;
            break;
        }
    }
    if (std::find(campStory.actors.begin(), campStory.actors.end(), -1) != campStory.actors.end())
        return;
    // 이번 이야기의 초기 공동 식량 두 몫. 이후의 행렬·기부·치료와 같은 재고를 사용함.
    supplyStory.campStock = std::min(30, supplyStory.campStock + 2);
    int scout = campStory.actors[2];
    campStory.huntingGround = npcs[scout].dailySpots[1];
    campStory.lastScout = npcs[scout].position;
}

void LevelOne::CampStoryEvent(unsigned flag, int actor, int target, const std::string& text)
{
    if (campStory.flags & flag)
        return;
    campStory.flags |= flag;
    if (target >= 0)
        NpcRelationshipEvent(actor, target, text, 7);
    else
    {
        npcs[actor].personalMemory = text;
        NpcEvent("cooperation", actor, -2, npcs[actor].position, text);
        if (Distance(player, npcs[actor].position) < 15 && map.ClearLine(player, npcs[actor].position))
        {
            journal.push_back(text);
            Notice(text);
        }
    }
}

bool LevelOne::PlanCampNpc(int index)
{
    if (std::find(campStory.actors.begin(), campStory.actors.end(), -1) != campStory.actors.end())
        return false;
    auto& n = npcs[index];
    int role = -1;
    for (int i = 0; i < 4; ++i)
        if (campStory.actors[i] == index)
            role = i;
    int contact = -1;
    if (role < 0)
    {
        if (index == namedNpcs[1] && !campStory.ellaBriefed)
            contact = campStory.actors[1];
        else if (index == namedNpcs[7] && n.communityStage == 0 && !campStory.seonBriefed)
            contact = campStory.actors[0];
        else
            return false;
        if (npcs[contact].health <= 0)
            return false;
        n.action = "떠나기 전 캠프 담당자에게 직접 인계";
        n.reason = "캠프에 남을 사람에게 역할과 배급 사정을 전한다.";
    }
    else if (role == 0)
    {
        n.action = "자기 배급소에서 공동 식량 관리";
        n.reason = "치료와 사냥 출발에 같은 식량을 중복 지급할 수 없다.";
        n.targetNpc = -2;
        SetNpcTarget(n, n.home);
        return true;
    }
    else if (role == 1)
    {
        int patient = campStory.priority == 2 ? campStory.actors[2] : campStory.actors[3];
        if (npcs[patient].health >= 70 || npcs[patient].health <= 0)
            patient = patient == campStory.actors[2] ? campStory.actors[3] : campStory.actors[2];
        bool reserve = campStory.priority == 2 && !(campStory.flags & Ration) &&
                       npcs[campStory.actors[2]].health >= 70 && supplyStory.campStock <= 1;
        if (npcs[patient].health > 0 && npcs[patient].health < 70 && n.supplies > 0 &&
            supplyStory.campStock > 0 && !reserve)
            contact = patient;
        else
        {
            n.action =
                reserve ? "사냥 출발 몫을 남겨 두고 치료 대기" : "개인 치료소에서 약초와 배급을 기다림";
            n.reason = "약초와 공동 식량이 있어야 부상자를 치료한다.";
            n.targetNpc = -2;
            SetNpcTarget(n, n.home);
            return true;
        }
        n.action = "배급 한 몫으로 부상자 치료 준비";
        n.reason = campStory.priority == 2 ? "사냥할 다무부터 회복시켜 돌아올 식량을 기다린다."
                                           : "짐을 나를 유나의 다리부터 돌본다.";
    }
    else if (role == 2)
    {
        if (n.health < 70)
        {
            n.action = "다친 몸을 치료받으며 사냥 준비";
            n.targetNpc = -2;
            SetNpcTarget(n, n.home);
            return true;
        }
        if (!(campStory.flags & Ration))
            contact = campStory.actors[0];
        else if ((campStory.flags & Hunted) && !(campStory.flags & FoodReturned))
            contact = campStory.actors[0];
        else if (!(campStory.flags & FoodReturned))
        {
            n.action = "개인 사냥터에서 캠프 식량 사냥";
            n.reason = "짐승을 실제로 잡아야 가져갈 식량이 생긴다.";
            n.targetNpc = -2;
            float nearest = 14;
            for (size_t i = 0; i < enemies.size(); ++i)
            {
                const auto& e = enemies[i];
                float distance = Distance(n.position, e.position);
                if (!e.dead && !e.caravanWolf && !e.settlementWolf && e.towerGuard < 0 &&
                    e.villageThreat < 0 && distance < nearest &&
                    Distance(e.position, campStory.huntingGround) < 18 &&
                    map.ClearLine(n.position, e.position))
                {
                    nearest = distance;
                    n.targetEnemy = static_cast<int>(i);
                }
            }
            SetNpcTarget(n, n.targetEnemy >= 0 ? enemies[n.targetEnemy].position : campStory.huntingGround);
            return true;
        }
        else
        {
            SetNpcRoutine(index);
            return true;
        }
        n.action = (campStory.flags & Hunted) ? "배급지기에게 실제 사냥 식량 전달" : "출발할 식량 한 몫 요청";
        n.reason = "출발 몫은 받아야 하고 돌아온 몫은 직접 건네야 한다.";
    }
    else
    {
        if (n.health < 70)
        {
            n.action = "다친 다리를 치료받으며 운반 대기";
            n.targetNpc = -2;
            SetNpcTarget(n, n.home);
            return true;
        }
        if (!(campStory.flags & FoodReturned) || (campStory.flags & ClinicDelivery))
        {
            n.action = "개인 작업터에서 운반 짐과 도구 손질";
            n.targetNpc = -2;
            SetNpcTarget(n, n.home);
            return true;
        }
        contact = n.supplies > 0 ? campStory.actors[1] : campStory.actors[0];
        n.action = "배급소와 치료소 사이 물자 운반";
        n.reason = "다무가 가져온 식량을 치료소에 실제로 나누어 준다.";
    }
    if (contact < 0 || npcs[contact].health <= 0 || n.relations[contact] < -10)
    {
        n.targetNpc = -2;
        n.action = "담당자 부재·갈등으로 자기 자리에서 대기";
        SetNpcTarget(n, n.home);
        return true;
    }
    bool sees = Distance(n.position, npcs[contact].position) < 12 &&
                map.ClearLine(n.position, npcs[contact].position);
    n.targetNpc = sees ? contact : -2;
    SetNpcTarget(n, sees ? NpcMeetingPoint(index, contact) : npcs[contact].home);
    return true;
}

bool LevelOne::CampContact(int index, int target)
{
    if (index == namedNpcs[1] && target == campStory.actors[1] && !campStory.ellaBriefed)
    {
        campStory.ellaBriefed = true;
        NpcRelationshipEvent(index,
            target,
            "엘라가 이샤에게 캠프의 남은 부상자 치료를 부탁하고 다음 피난민을 돌보러 떠났다.",
            6);
        npcs[index].timer = 0;
        return true;
    }
    if (index == namedNpcs[7] && target == campStory.actors[0] && !campStory.seonBriefed)
    {
        campStory.seonBriefed = true;
        NpcRelationshipEvent(index,
            target,
            "세온이 로엔에게 배급 사정을 직접 듣고 정착 협상에 앞서 캠프 몫을 남겨 두기로 했다.",
            6);
        npcs[index].timer = 0;
        return true;
    }
    if (!IsCampActor(index))
        return false;
    auto& n = npcs[index];
    int quarter = campStory.actors[0], scout = campStory.actors[2], porter = campStory.actors[3];
    if (index == scout && target == quarter && !(campStory.flags & Ration) && supplyStory.campStock > 0 &&
        n.health >= 70)
    {
        --supplyStory.campStock;
        CampStoryEvent(Ration,
            index,
            target,
            "로엔이 다무에게 공동 식량 한 몫을 출발 식사로 내주었다. 다무는 사냥으로 갚기로 했다.");
        n.timer = 0;
    }
    else if (index == scout && target == quarter && (campStory.flags & Hunted) &&
             !(campStory.flags & FoodReturned) && n.supplies >= 2 && supplyStory.campStock <= 28)
    {
        n.supplies -= 2;
        supplyStory.campStock += 2;
        CampStoryEvent(FoodReturned,
            index,
            target,
            "다무가 실제로 사냥한 식량 두 몫을 로엔에게 전달했다. 서로의 약속을 행동으로 확인했다.");
        n.timer = 0;
    }
    else if (index == porter && target == quarter && (campStory.flags & FoodReturned) && n.supplies == 0 &&
             supplyStory.campStock > 0)
    {
        --supplyStory.campStock;
        ++n.supplies;
        n.timer = 0;
        n.personalMemory = "로엔에게 치료소로 운반할 물자 한 몫을 받아 보관하고 있다.";
    }
    else if (index == porter && target == campStory.actors[1] && n.supplies > 0 &&
             npcs[target].supplies < 100)
    {
        --n.supplies;
        ++npcs[target].supplies;
        CampStoryEvent(ClinicDelivery,
            index,
            target,
            "회복한 유나가 치료소에 물자 한 몫을 건넸다. 이샤는 유나가 다시 맡은 일을 해낸 것을 기억한다.");
        n.timer = 0;
    }
    return true;
}

void LevelOne::UpdateCampStory(float dt)
{
    if (std::find(campStory.actors.begin(), campStory.actors.end(), -1) != campStory.actors.end())
        return;
    auto& healer = npcs[campStory.actors[1]];
    int patient = healer.targetNpc;
    if (campStory.carePatient != patient)
    {
        campStory.care = 0;
        campStory.carePatient = patient;
    }
    bool treating = patient == campStory.actors[2] || patient == campStory.actors[3];
    bool danger = false;
    for (const auto& e : enemies)
        danger = danger || (!e.dead && Distance(e.position, healer.position) < 4 &&
                               map.ClearLine(healer.position, e.position));
    if (treating && healer.health > 0 && npcs[patient].health > 0 && npcs[patient].health < 70 &&
        healer.supplies > 0 && supplyStory.campStock > 0 && healer.relations[patient] >= -10 && !danger &&
        Distance(healer.position, npcs[patient].position) < 2.2f &&
        map.ClearLine(healer.position, npcs[patient].position))
    {
        campStory.care += dt;
        if (campStory.care >= 10)
        {
            --healer.supplies;
            --supplyStory.campStock;
            npcs[patient].health = std::min(100, npcs[patient].health + 40);
            NpcRelationshipEvent(campStory.actors[1],
                patient,
                "이샤가 약초 하나와 공동 식량 한 몫으로 " + npcs[patient].name + "을 돌봤다.",
                7);
            campStory.care = 0;
            healer.timer = 0;
        }
    }
    else
        campStory.care = 0;
    auto& quarter = npcs[campStory.actors[0]];
    campStory.shortage = supplyStory.campStock == 0 ? std::min(90.f, campStory.shortage + dt) : 0;
    if (campStory.shortage >= 90 && quarter.health > 0 && quarter.supplies > 0 &&
        !(campStory.flags & Emergency))
    {
        --quarter.supplies;
        ++supplyStory.campStock;
        CampStoryEvent(Emergency,
            campStory.actors[0],
            -1,
            "로엔이 오래 이어진 식량 부족을 보고 자신의 마지막 비상식량을 공동 솥에 내놓았다.");
    }
    auto& scout = npcs[campStory.actors[2]];
    float moved = Distance(scout.position, campStory.lastScout);
    if (campStory.promised && scout.health > 0 && (campStory.flags & Ration) &&
        !(campStory.flags & FoodReturned) && Distance(player, scout.position) < 8 &&
        map.ClearLine(player, scout.position))
    {
        campStory.escort += moved;
        if (campStory.escort >= 20)
            campStory.flags |= Helped;
    }
    campStory.lastScout = scout.position;
}

bool LevelOne::InteractCampStory(int index)
{
    if (!IsCampActor(index))
        return false;
    campStory.selected = index;
    panel = Panel::CampStory;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

std::string LevelOne::CampStoryDescription() const
{
    if (campStory.selected < 0)
        return "";
    const auto& n = npcs[campStory.selected];
    std::string text =
        n.name + "\n목표: " + n.personalGoal + "\n지금: " + n.action + "\n기억: " + n.personalMemory +
        "\n공동 식량 " + std::to_string(supplyStory.campStock) +
        " · 우선 배급: " + (campStory.priority == 1 ? "부상 운반꾼 치료" : "정찰꾼 회복과 출발") +
        "\n사냥 식량: " + ((campStory.flags & FoodReturned) ? "캠프에 실제 전달됨" : "아직 전달되지 않음") +
        " / 치료소 운반: " + ((campStory.flags & ClinicDelivery) ? "완료" : "대기");
    text += "\n인연: ";
    bool hasRelation = false;
    for (int actor : campStory.actors)
    {
        if (actor < 0 || actor == campStory.selected)
            continue;
        auto relation = n.relations.find(actor);
        if (relation != n.relations.end() && relation->second != 0)
        {
            text += (hasRelation ? " / " : "") + npcs[actor].name + " " + std::to_string(relation->second);
            hasRelation = true;
        }
    }
    if (!hasRelation)
        text += "아직 함께 해결한 일이 없다.";
    for (int actor : campStory.actors)
        if (actor >= 0 && npcs[actor].health <= 0)
            text += "\n" + npcs[actor].name + " 사망 · 맡은 일이 중단됨";
    return text;
}

void LevelOne::CampStoryAction(int action)
{
    if (campStory.selected < 0 || npcs[campStory.selected].relations[-1] < -10)
    {
        Notice("당신에게 받은 피해 때문에 캠프 일을 맡길 수 없다고 한다.");
        return;
    }
    int receiver = campStory.actors[action == 3 ? 1 : 0];
    auto canReach = [&](int actor)
    {
        return actor >= 0 && npcs[actor].health > 0 && npcs[actor].relations[-1] >= -10 &&
               Distance(player, npcs[actor].position) < 3 && map.ClearLine(player, npcs[actor].position);
    };
    if (action == 1 || action == 2)
    {
        if (!canReach(campStory.actors[0]))
        {
            Notice("배급 우선순위는 로엔에게 직접 부탁하자.");
            return;
        }
        campStory.priority = action;
        campStory.care = 0;
        Notice(action == 1 ? "유나 치료 우선. 다무 출발 몫은 기부·행렬 도착·비상식량이 더 필요할 수 있다."
                           : "다무 회복과 출발 우선. 유나는 사냥 식량이 돌아올 때까지 기다릴 수 있다.");
    }
    else if (action == 3 && canReach(receiver) && progress.herbs >= 2 && npcs[receiver].supplies <= 98)
    {
        progress.herbs -= 2;
        npcs[receiver].supplies += 2;
        campStory.flags |= Helped;
        npcs[receiver].relations[-1] = std::min(100, npcs[receiver].relations[-1] + 10);
        Notice("이샤에게 약초 두 개를 직접 지원했다. 공동 식량은 별도로 필요하다.");
    }
    else if (action == 4 && canReach(receiver) && progress.hides >= 2 && supplyStory.campStock <= 28)
    {
        progress.hides -= 2;
        supplyStory.campStock += 2;
        campStory.flags |= Helped;
        npcs[receiver].relations[-1] = std::min(100, npcs[receiver].relations[-1] + 10);
        Notice("로엔에게 가죽 두 개를 맡겨 공동 식량 두 몫을 마련했다.");
    }
    else if (action == 5)
    {
        if (npcs[campStory.actors[2]].health <= 0)
        {
            Notice("다무가 사망하여 동행할 수 없다.");
            return;
        }
        campStory.promised = true;
        Notice("다무와 동행하겠다고 말했다. 실제로 시야 안에서 20칸 이상 함께 걸어야 도움으로 인정된다.");
    }
    else if (action == 6)
    {
        journal.push_back("한 솥의 몫: " + CampStoryDescription());
        if ((campStory.flags & (FoodReturned | ClinicDelivery | Helped | Rewarded)) ==
            (FoodReturned | ClinicDelivery | Helped))
        {
            campStory.flags |= Rewarded;
            progress.AddExperience(60);
            Notice("한 솥의 몫: 캠프를 도운 일로 경험치 60을 얻었다. 보상은 한 번만 받는다.");
        }
        else
            Notice("직접 들은 캠프 사정을 J에 기록했다.");
    }
    else
        Notice("수령인에게 직접 다가가고, 필요한 물자와 받을 여유가 있는지 확인하자.");
}
