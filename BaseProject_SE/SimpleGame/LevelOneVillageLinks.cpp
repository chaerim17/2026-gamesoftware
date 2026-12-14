#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

namespace
{
    const char* LinkNames[] = {"고향의 저녁을 캠프로",
        "캠프의 치료 요청을 교역마을로",
        "교역마을의 보수 지원을 정착지로",
        "정착지의 생환 소식을 계곡으로",
        "계곡의 수확 나눔을 캠프로"};
    const char* LinkCargo[] = {"공동 식량 한 몫과 고향 소식",
        "치료소의 요청 전언",
        "보수 자재 한 묶음",
        "가족의 실제 생환 전언",
        "수확 곡물 한 몫"};
}

void LevelOne::BeginVillageLinks()
{
    villageLinks = {};
    selectedVillageLink = playerVillageCargo = -1;
    villageLinksHelped = villageLinksRewarded = false;
    const int origins[] = {1, 0, 2, 3, 4};
    const char* names[] = {
        "고향 전령 하루", "캠프 전령 소라", "교역 전령 렌", "정착지 전령 노아", "계곡 전령 아루"};
    for (int route = 0; route < 5; ++route)
    {
        auto& link = villageLinks[route];
        for (int service : {10, 7})
        {
            for (size_t i = 0; i < npcs.size(); ++i)
            {
                int index = static_cast<int>(i);
                if (npcs[i].village != origins[route] || npcs[i].service != service || npcs[i].guardDuty ||
                    npcs[i].communityRole >= 0 || IsHometownActor(index) || IsCampActor(index) ||
                    IsMarketActor(index) || IsSettlementActor(index) || IsValleyActor(index))
                    continue;
                link.courier = index;
                auto& n = npcs[i];
                n.name = names[route];
                n.role = "마을 전령";
                n.service = 10;
                n.personalGoal = LinkNames[route];
                n.travelVillage = -1;
                n.targetNpc = -2;
                n.route.clear();
                link.previous = n.position;
                break;
            }
            if (link.courier >= 0)
                break;
        }
    }
    villageLinks[0].sender = hometown.actors[0];
    villageLinks[0].receiver = campStory.actors[0];
    villageLinks[1].sender = campStory.actors[1];
    villageLinks[1].receiver = marketStory.actors[1];
    villageLinks[2].sender = marketStory.actors[1];
    villageLinks[2].receiver = settlementStory.actors[2];
    villageLinks[3].sender = namedNpcs[5];
    villageLinks[3].receiver = namedNpcs[8];
    villageLinks[4].sender = valleyStory.actors[1];
    villageLinks[4].receiver = campStory.actors[0];
}

bool LevelOne::IsVillageCourier(int index) const
{
    if (index < 0)
        return false;
    for (const auto& link : villageLinks)
        if (link.courier == index && link.stage < 3)
            return true;
    return false;
}

bool LevelOne::PlanVillageLink(int index)
{
    for (int route = 0; route < 5; ++route)
    {
        auto& link = villageLinks[route];
        if (link.courier != index || link.stage >= 3 || link.sender < 0 || link.receiver < 0)
            continue;
        auto& n = npcs[index];
        n.travelVillage = -1;
        n.contactUntil = 0;
        if (link.playerResponsible)
        {
            n.targetNpc = -2;
            n.action = "짐을 맡긴 뒤 자기 거처에서 회신 기다림";
            n.reason = "플레이어가 실제 수령인과 발신자를 만나야 이행이 끝난다.";
            SetNpcTarget(n, n.home);
            return true;
        }
        int target = link.stage == 1 ? link.receiver : link.sender;
        bool sees = Distance(n.position, npcs[target].position) < 12 &&
                    map.ClearLine(n.position, npcs[target].position);
        if (sees &&
            (npcs[target].health <= 0 || n.relations[target] < -10 || npcs[target].relations[index] < -10))
        {
            n.targetNpc = -2;
            n.action = "담당자 부재·갈등으로 전달 중단";
            n.reason = "받아 줄 사람을 확인하지 못해 짐과 전언을 보관한다.";
            SetNpcTarget(n, n.home);
            return true;
        }
        n.action = link.stage == 0   ? "발신자를 직접 만나 전언·여유 물자 확인"
                   : link.stage == 1 ? "다른 마을로 실제 전언·물자 운반"
                                     : "발신자에게 수령 확인을 돌려주러 귀환";
        n.reason = LinkNames[route];
        if (clock < link.waitUntil)
        {
            n.targetNpc = -2;
            SetNpcTarget(n, NpcSpacePoint(index, npcs[link.sender].home, 4.f));
        }
        else
        {
            n.targetNpc = sees ? target : -2;
            Point knownPlace = npcs[target].home;
            if (npcs[target].communityRole >= 0 && npcs[target].dailyReady)
                knownPlace = npcs[target].dailySpots[static_cast<int>(clock / 24) % 4];
            SetNpcTarget(n, sees ? NpcMeetingPoint(index, target) : knownPlace);
        }
        return true;
    }
    return false;
}

bool LevelOne::VillageLinkContact(int index, int target)
{
    for (int route = 0; route < 5; ++route)
    {
        auto& link = villageLinks[route];
        if (link.courier != index || link.stage >= 3 || link.playerResponsible)
            continue;
        if (link.stage == 1 && target == link.receiver)
        {
            DeliverVillageLink(route, index);
            return true;
        }
        if (link.stage == 2 && target == link.sender)
        {
            AcknowledgeVillageLink(route, index);
            return true;
        }
        if (link.stage != 0 || target != link.sender)
            return true;
        auto& sender = npcs[target];
        bool ready = route == 0   ? (hometown.flags & 8u) && sender.supplies > 0
                     : route == 1 ? sender.supplies < 2 || supplyStory.campStock < 2
                     : route == 2
                         ? (marketStory.bought || marketStory.directlySupported) && sender.supplies > 0
                     : route == 3 ? settlementStory.reported
                                  : valleyStory.repaid && sender.supplies > 0;
        ready = ready && sender.targetEnemy < 0 && sender.targetNpc != -1;
        if (!ready)
        {
            link.waitUntil = clock + 12;
            npcs[index].personalMemory =
                "발신자가 아직 보낼 소식이나 여유 물자를 마련하지 못했다고 직접 들었다.";
            npcs[index].targetNpc = -2;
            npcs[index].timer = 0;
            return true;
        }
        if (route == 0 || route == 2 || route == 4)
            --sender.supplies;
        link.cargo = 1;
        link.stage = 1;
        link.waitUntil = 0;
        NpcRelationshipEvent(
            target, index, sender.name + "이 전령에게 " + LinkCargo[route] + "을 직접 맡겼다.", 5);
        npcs[index].timer = 0;
        return true;
    }
    return false;
}

bool LevelOne::DeliverVillageLink(int route, int actor)
{
    auto& link = villageLinks[route];
    if (link.stage != 1 || link.cargo != 1 || link.receiver < 0 || npcs[link.receiver].health <= 0)
        return false;
    Point position = actor >= 0 ? npcs[actor].position : player;
    auto& receiver = npcs[link.receiver];
    if (Distance(position, receiver.position) > 3 || !map.ClearLine(position, receiver.position) ||
        receiver.relations[actor] < -10)
        return false;
    if ((route == 0 || route == 4) && supplyStory.campStock >= 30)
        return false;
    if (route == 2 && settlementStory.materials >= 99)
        return false;
    if (route == 0 || route == 4)
        ++supplyStory.campStock;
    else if (route == 1 && !marketStory.clinic)
        marketStory.priority = 1;
    else if (route == 2)
        ++settlementStory.materials;
    link.cargo = 0;
    link.stage = 2;
    link.waitUntil = 0;
    receiver.relations[link.sender] = std::min(100, receiver.relations[link.sender] + 6);
    std::string text = std::string(LinkNames[route]) + ": " + LinkCargo[route] + "을 실제 수령했다.";
    if (route == 1)
        text += marketStory.clinic ? " 이미 끝난 납품은 반복 생성하지 않는다."
                                   : " 다음 미착수 주문은 캠프 치료소를 우선한다.";
    if (actor >= 0)
    {
        NpcRelationshipEvent(actor, link.receiver, text, 6);
        npcs[actor].timer = 0;
    }
    else
    {
        receiver.personalMemory = text;
        receiver.relations[-1] = std::min(100, receiver.relations[-1] + 8);
        NpcEvent("delivery", -1, link.receiver, receiver.position, text);
        villageLinksHelped = true;
        playerVillageCargo = -1;
        Notice(text + " 발신자에게 직접 회신하자.");
    }
    return true;
}

void LevelOne::AcknowledgeVillageLink(int route, int actor)
{
    auto& link = villageLinks[route];
    if (link.stage != 2 || link.sender < 0 || npcs[link.sender].health <= 0)
        return;
    auto& sender = npcs[link.sender];
    Point position = actor >= 0 ? npcs[actor].position : player;
    if (Distance(position, sender.position) > 3 || !map.ClearLine(position, sender.position) ||
        sender.relations[actor] < -10)
        return;
    link.stage = 3;
    if (link.courier >= 0)
        npcs[link.courier].personalGoal = "맡은 회신을 마치고 인접 마을에 새 소식을 전한다.";
    sender.relations[link.receiver] = std::min(100, sender.relations[link.receiver] + 6);
    std::string text = std::string(LinkNames[route]) +
                       ": 발신자가 실제 수령 회신을 들었다. 두 마을이 서로의 도움을 기억한다.";
    if (actor >= 0)
    {
        NpcRelationshipEvent(actor, link.sender, text, 6);
        npcs[actor].targetNpc = -2;
        npcs[actor].timer = 0;
    }
    else
    {
        sender.personalMemory = text;
        sender.relations[-1] = std::min(100, sender.relations[-1] + 8);
        NpcEvent("report", -1, link.sender, sender.position, text);
        Notice(text);
    }
}

void LevelOne::UpdateVillageLinks(float dt)
{
    (void)dt;
    for (auto& link : villageLinks)
    {
        if (link.courier < 0)
            continue;
        auto& n = npcs[link.courier];
        if (link.promised && link.stage == 1 && !link.playerResponsible && n.health > 0 && health > 0 &&
            Distance(player, n.position) < 8 && map.ClearLine(player, n.position))
        {
            link.escorted += Distance(n.position, link.previous);
            if (link.escorted >= 20)
                villageLinksHelped = true;
        }
        link.previous = n.position;
    }
}

bool LevelOne::InteractVillageLink(int index)
{
    for (int route = 0; route < 5; ++route)
    {
        auto& link = villageLinks[route];
        if (link.playerResponsible && link.stage == 1 && playerVillageCargo == route &&
            index == link.receiver)
        {
            link.known = true;
            if (!DeliverVillageLink(route, -1))
                Notice("수령인이 적대하거나 받을 여유가 없어 짐을 보관한다. 짐은 소모하지 않았다.");
            return true;
        }
        if (link.playerResponsible && link.stage == 2 && index == link.sender)
        {
            AcknowledgeVillageLink(route, -1);
            if (link.stage == 2)
                Notice("발신자가 회신을 받아 주지 않아 전달 완료 기록을 보관한다.");
            return true;
        }
        if (link.courier != index)
            continue;
        link.known = true;
        selectedVillageLink = route;
        panel = Panel::VillageLinks;
        hitPending = false;
        attackAge = progress.AttackDuration();
        ClearInput();
        return true;
    }
    return false;
}

std::string LevelOne::VillageLinkDescription() const
{
    if (selectedVillageLink < 0 || selectedVillageLink >= static_cast<int>(villageLinks.size()))
        return "";
    const auto& link = villageLinks[selectedVillageLink];
    if (link.courier < 0 || link.sender < 0 || link.receiver < 0)
        return "지금은 전할 말을 확인할 수 없어요.";
    const auto& courier = npcs[link.courier];
    const std::string ren = "렌";
    bool blunt = courier.name.size() >= ren.size() &&
                 courier.name.compare(courier.name.size() - ren.size(), ren.size(), ren) == 0;
    std::string request =
        npcs[link.sender].name + " 쪽과 " + npcs[link.receiver].name +
        (blunt ? " 쪽을 오가는 일이야. 맡겠다면 전한 뒤 대답까지 돌려줘. 짐만 내려놓고 끝내면 안 돼."
               : " 쪽을 오가는 일이에요. 맡으신다면 전한 뒤 대답까지 돌려주세요. 짐만 내려놓으면 기다리는 쪽은 모르니까요.");
    return NpcConversationText(link.courier) + "\n\n“" + request + "”";
}

void LevelOne::VillageLinkAction(int action)
{
    if (selectedVillageLink < 0)
        return;
    auto& link = villageLinks[selectedVillageLink];
    if (link.courier < 0 || npcs[link.courier].health <= 0 || npcs[link.courier].relations[-1] < -10)
    {
        Notice("이 전령에게 운송을 부탁받을 수 없는 상태다.");
        return;
    }
    if (action == 1)
    {
        journal.push_back(VillageLinkDescription());
        bool complete = std::all_of(villageLinks.begin(),
            villageLinks.end(),
            [](const VillageLink& route)
            {
                return route.stage == 3;
            });
        if (complete && villageLinksHelped && !villageLinksRewarded)
        {
            villageLinksRewarded = true;
            std::string items = GrantQuestItems(RewardSettings::VillageLinks);
            progress.AddExperience(100);
            Notice("다섯 마을의 약속을 이어 경험치 100을 받았다. 보상은 한 번만 지급한다. · " + items);
        }
        else
            Notice("이 전령에게 직접 들은 운송 경위를 J에 기록했다.");
    }
    else if (action == 2)
    {
        link.promised = true;
        Notice("운반 중인 전령과 실제로 시야 안 20칸 이상 동행해야 도움으로 인정된다.");
    }
    else if (action == 3 && link.stage == 1 && !link.playerResponsible && playerVillageCargo < 0 &&
             Distance(player, npcs[link.courier].position) < 3 &&
             map.ClearLine(player, npcs[link.courier].position))
    {
        link.playerResponsible = true;
        playerVillageCargo = selectedVillageLink;
        npcs[link.courier].timer = 0;
        npcs[link.courier].targetNpc = -2;
        Notice("짐과 전언을 직접 넘겨받았다. 수령인에게 E로 전달한 뒤 발신자에게 E로 회신하자.");
    }
    else
        Notice("운반 중인 짐만 직접 넘겨받을 수 있고, 한 번에 한 운송만 맡을 수 있다.");
}
