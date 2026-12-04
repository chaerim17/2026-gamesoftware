#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

bool LevelOne::IsMarketActor(int index) const
{
    return index >= 0 &&
           std::find(marketStory.actors.begin(), marketStory.actors.end(), index) != marketStory.actors.end();
}

void LevelOne::BeginMarketStory()
{
    marketStory = MarketStory{};
    const int services[] = {8, 0, 5, 2};
    const char* names[] = {"장인 오덴", "중개인 리바", "운반꾼 네도", "길목 경비 베른"};
    const char* goals[] = {"치료소 도구와 경비 장비를 한 번에 만들 수 없다. 맡은 주문부터 끝낸다.",
        "재료를 직접 사서 장인에게 넘기되 없는 재고로 납품을 약속하지 않는다.",
        "완성된 물건을 직접 받아 살아 있는 수령인에게 전달한다.",
        "자기 길목을 지키고 도착한 장비로 부상과 장비를 정비한다."};
    for (int role = 0; role < 4; ++role)
    {
        for (size_t i = 0; i < npcs.size(); ++i)
        {
            auto& n = npcs[i];
            if (n.guardDuty || n.village != 2 || n.communityRole >= 0 || n.service != services[role] ||
                IsMarketActor(static_cast<int>(i)))
                continue;
            marketStory.actors[role] = static_cast<int>(i);
            n.name = names[role];
            n.role = names[role];
            n.personalGoal = goals[role];
            n.personalMemory = "대장간의 한정된 재료로 두 주문을 끝내야 한다.";
            n.line = "치료소도 급하지만 길을 지킬 장비도 필요하지. 어느 약속을 먼저 지킬까?";
            n.home = n.position = n.target =
                NpcSpacePoint(static_cast<int>(i), map.Workplace(2, n.service), 1.8f);
            n.dailySpots[0] = n.home;
            n.route.clear();
            n.targetNpc = -2;
            n.targetEnemy = -1;
            n.contactUntil = 0;
            n.coins = role == 1 ? 12 : n.coins;
            n.health = role == 3 ? 65 : 100;
            break;
        }
    }
    if (marketStory.actors[2] >= 0)
        marketStory.lastCarrier = npcs[marketStory.actors[2]].position;
}

bool LevelOne::PlanMarketNpc(int index)
{
    int postedGuard = marketStory.actors[3];
    if (index == namedNpcs[2] && marketStory.guard && !marketStory.adelBriefed &&
        npcAftermath.escortReleased && postedGuard >= 0 && npcs[postedGuard].health > 0 &&
        npcs[index].relations[postedGuard] >= -10)
    {
        auto& n = npcs[index];
        bool sees = Distance(n.position, npcs[postedGuard].position) < 12 &&
                    map.ClearLine(n.position, npcs[postedGuard].position);
        n.action = "귀환 후 베른에게 장비와 담당 길목 인계 확인";
        n.reason = "새 장비를 받은 동료와 직접 만나 경계 역할을 맞춘다.";
        n.targetNpc = sees ? postedGuard : -2;
        SetNpcTarget(n, sees ? NpcMeetingPoint(index, postedGuard) : npcs[postedGuard].home);
        return true;
    }
    if (!IsMarketActor(index) ||
        std::find(marketStory.actors.begin(), marketStory.actors.end(), -1) != marketStory.actors.end())
        return false;
    auto& n = npcs[index];
    int smith = marketStory.actors[0], broker = marketStory.actors[1], carrier = marketStory.actors[2],
        guard = marketStory.actors[3];
    int target = -1;
    if (index == guard)
    {
        n.targetNpc = -2;
        float nearest = 7;
        for (size_t i = 0; i < enemies.size(); ++i)
        {
            const auto& e = enemies[i];
            float distance = Distance(n.position, e.position);
            if (!e.dead && distance < nearest && Distance(e.position, n.home) < 12 &&
                map.ClearLine(n.position, e.position))
            {
                nearest = distance;
                n.targetEnemy = static_cast<int>(i);
            }
        }
        n.action = n.targetEnemy >= 0 ? "직접 발견한 길목 위협 저지" : "개인 길목 경계";
        n.reason = marketStory.guard ? "네도가 전한 장비를 정비해 담당 길목을 지킨다."
                                     : "새 장비가 오기 전에도 맡은 길을 비울 수 없다.";
        SetNpcTarget(n, n.targetEnemy >= 0 ? enemies[n.targetEnemy].position : n.home);
        return true;
    }
    if (index == smith)
    {
        n.targetNpc = -2;
        n.action = marketStory.making  ? "실제 재료로 맡은 주문 제작"
                   : marketStory.ready ? "완성품을 운반꾼에게 넘길 준비"
                                       : "개인 작업터에서 재료·주문 대기";
        n.reason = "전달받은 재료만 쓰고 완성되지 않은 물건은 내보내지 않는다.";
        SetNpcTarget(n, n.home);
        return true;
    }
    if (index == broker)
    {
        bool unfinished = !marketStory.clinic || !marketStory.guard;
        if (unfinished && !marketStory.making && !marketStory.ready && !marketStory.cargo &&
            marketStory.metal >= 2 && marketStory.leather > 0)
            target = smith;
        else if (unfinished && marketStory.metal < 2 && !marketStory.bought && n.coins >= 2)
        {
            for (int seller : {namedNpcs[0], caravan.merchant})
            {
                if (seller < 0 || npcs[seller].health <= 0 || npcs[seller].supplies <= 0 ||
                    n.relations[seller] < -10)
                    continue;
                if (seller == caravan.merchant && caravan.stage != CaravanStage::Arrived)
                    continue;
                if (Distance(n.position, npcs[seller].position) < 12 &&
                    map.ClearLine(n.position, npcs[seller].position))
                {
                    target = seller;
                    break;
                }
            }
        }
        n.action = target == smith ? "장인에게 재료와 제작 순서 인계"
                   : target >= 0   ? "상인에게 실제 재료 구매"
                                   : "자기 거래소에서 재료 공급 기다림";
        n.reason = "치료소와 경비의 약속을 지키기 위해 대금과 재고를 확인한다.";
    }
    else if (index == carrier)
    {
        if (marketStory.cargo)
            target = marketStory.cargo == 1 ? campStory.actors[1] : guard;
        else if (marketStory.ready)
            target = smith;
        n.action = marketStory.cargo == 1   ? "불씨 캠프 치료사에게 도구 운송"
                   : marketStory.cargo == 2 ? "베른에게 경비 장비 운송"
                   : marketStory.ready      ? "장인에게 완성품 수령"
                                            : "개인 짐터에서 다음 운송 준비";
        n.reason = "목적지에 직접 건네야 납품이 끝난다.";
    }
    if (target < 0 || npcs[target].health <= 0 || n.relations[target] < -10)
    {
        n.targetNpc = -2;
        if (marketStory.cargo && index == carrier)
            n.reason = "수령인이 없거나 적대하여 짐을 보관한다. 자동 납품하지 않는다.";
        SetNpcTarget(n, n.home);
        return true;
    }
    bool sees =
        Distance(n.position, npcs[target].position) < 12 && map.ClearLine(n.position, npcs[target].position);
    n.targetNpc = sees ? target : -2;
    SetNpcTarget(n, sees ? NpcMeetingPoint(index, target) : npcs[target].home);
    return true;
}

bool LevelOne::MarketContact(int index, int target)
{
    if (index == namedNpcs[2] && target == marketStory.actors[3] && marketStory.guard &&
        !marketStory.adelBriefed)
    {
        marketStory.adelBriefed = true;
        NpcRelationshipEvent(index,
            target,
            "아델이 장비를 받은 베른과 직접 만나 맡을 길목을 확인했다. 둘은 각자의 경계 구역으로 돌아간다.",
            8);
        npcs[index].timer = 0;
        return true;
    }
    if (!IsMarketActor(index))
        return false;
    int smith = marketStory.actors[0], broker = marketStory.actors[1], carrier = marketStory.actors[2],
        guard = marketStory.actors[3];
    auto& n = npcs[index];
    if (index == broker && target == smith && !marketStory.making && !marketStory.ready &&
        !marketStory.cargo && marketStory.metal >= 2 && marketStory.leather > 0)
    {
        int order = marketStory.priority;
        if ((order == 1 && marketStory.clinic) || (order == 2 && marketStory.guard))
            order = order == 1 ? 2 : 1;
        if ((order == 1 && !marketStory.clinic) || (order == 2 && !marketStory.guard))
        {
            marketStory.metal -= 2;
            --marketStory.leather;
            marketStory.making = order;
            marketStory.work = 0;
            NpcRelationshipEvent(index,
                target,
                order == 1
                    ? "리바가 오덴에게 금속 두 개와 가죽 하나를 직접 건네 치료소 도구를 먼저 부탁했다."
                    : "리바가 오덴에게 금속 두 개와 가죽 하나를 직접 건네 길목 경비 장비를 먼저 부탁했다.",
                6);
        }
    }
    else if (index == broker && (target == namedNpcs[0] || target == caravan.merchant) &&
             !marketStory.bought && marketStory.metal < 2 && n.coins >= 2 && npcs[target].supplies > 0 &&
             (target != caravan.merchant || caravan.stage == CaravanStage::Arrived))
    {
        n.coins -= 2;
        npcs[target].coins += 2;
        --npcs[target].supplies;
        marketStory.metal += 2;
        marketStory.bought = true;
        NpcRelationshipEvent(index,
            target,
            "리바가 상인에게 대금 두 개를 지불하고 재료 묶음 하나에서 금속 두 개를 확보했다.",
            7);
    }
    else if (index == carrier && target == smith && marketStory.ready && !marketStory.cargo)
    {
        marketStory.cargo = marketStory.ready;
        marketStory.ready = 0;
        NpcRelationshipEvent(
            index, target, "네도가 오덴의 완성품을 직접 받아 약속한 목적지로 운반하기 시작했다.", 5);
    }
    else if (index == carrier && marketStory.cargo == 1 && target == campStory.actors[1] &&
             !marketStory.clinic && npcs[target].supplies <= 98)
    {
        npcs[target].supplies += 2;
        marketStory.cargo = 0;
        marketStory.clinic = true;
        NpcRelationshipEvent(index,
            target,
            "네도가 이샤에게 치료 도구와 약초 물자 두 개를 전달했다. 교역마을이 캠프와의 약속을 지켰다.",
            10);
    }
    else if (index == carrier && marketStory.cargo == 2 && target == guard && !marketStory.guard)
    {
        npcs[target].health = std::min(100, npcs[target].health + 30);
        marketStory.cargo = 0;
        marketStory.guard = true;
        NpcRelationshipEvent(index,
            target,
            "네도가 베른에게 장비와 정비 물자를 건넸다. 베른은 생명력 30을 회복하고 자기 길목 경계를 이어간다.",
            10);
    }
    n.timer = 0;
    return true;
}

void LevelOne::UpdateMarketStory(float dt)
{
    if (std::find(marketStory.actors.begin(), marketStory.actors.end(), -1) != marketStory.actors.end())
        return;
    auto& smith = npcs[marketStory.actors[0]];
    bool safe = smith.health > 0 && Distance(smith.position, smith.home) < 1 && smith.targetNpc == -2 &&
                smith.targetEnemy < 0;
    for (const auto& e : enemies)
        safe = safe && (e.dead || Distance(e.position, smith.position) >= 4 ||
                           !map.ClearLine(smith.position, e.position));
    if (safe && marketStory.making && smith.action != "도주·안전 확보")
    {
        marketStory.work += dt;
        if (marketStory.work >= 18)
        {
            marketStory.ready = marketStory.making;
            marketStory.making = 0;
            smith.personalMemory = marketStory.ready == 1
                                       ? "치료소에 보낼 도구를 만들었다. 네도가 직접 가져가야 한다."
                                       : "경비 장비를 만들었다. 네도가 베른에게 건네야 약속이 끝난다.";
            NpcEvent("craft", marketStory.actors[0], -2, smith.position, smith.personalMemory);
        }
    }
    auto& carrier = npcs[marketStory.actors[2]];
    if (marketStory.promised && marketStory.cargo && carrier.health > 0 &&
        Distance(player, carrier.position) < 8 && map.ClearLine(player, carrier.position))
    {
        marketStory.escort += Distance(carrier.position, marketStory.lastCarrier);
        if (marketStory.escort >= 20)
            marketStory.helped = true;
    }
    marketStory.lastCarrier = carrier.position;
}

bool LevelOne::InteractMarketStory(int index)
{
    if (!IsMarketActor(index))
        return false;
    marketStory.selected = index;
    panel = Panel::MarketStory;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

std::string LevelOne::MarketStoryDescription() const
{
    if (marketStory.selected < 0)
        return "";
    const auto& n = npcs[marketStory.selected];
    const char* orders[] = {"없음", "치료소 도구", "경비 장비"};
    std::string text = n.name + "\n목표: " + n.personalGoal + "\n지금: " + n.action +
                       "\n기억: " + n.personalMemory + "\n재료 창고: 금속 " +
                       std::to_string(marketStory.metal) + " / 가죽 " + std::to_string(marketStory.leather) +
                       " · 다음 우선: " + (marketStory.priority == 1 ? "캠프 치료소" : "길목 경비") +
                       "\n치료소 납품: " + (marketStory.clinic ? "완료" : "대기") +
                       " / 경비 납품: " + (marketStory.guard ? "완료" : "대기") +
                       "\n제작 중: " + orders[marketStory.making] +
                       " / 완성 대기: " + orders[marketStory.ready] +
                       " / 운반 중: " + orders[marketStory.cargo];
    text += "\n인연: ";
    bool connected = false;
    for (int actor : marketStory.actors)
    {
        if (actor < 0 || actor == marketStory.selected)
            continue;
        auto relation = n.relations.find(actor);
        if (relation != n.relations.end() && relation->second != 0)
        {
            text += (connected ? " / " : "") + npcs[actor].name + " " + std::to_string(relation->second);
            connected = true;
        }
    }
    if (!connected)
        text += "아직 함께 끝낸 주문이 없다.";
    for (int actor : marketStory.actors)
        if (actor >= 0 && npcs[actor].health <= 0)
            text += "\n" + npcs[actor].name + " 사망 · 맡은 일이 중단됨";
    return text;
}

void LevelOne::MarketStoryAction(int action)
{
    if (marketStory.selected < 0 || npcs[marketStory.selected].relations[-1] < -10)
    {
        Notice("당신에게 받은 피해 때문에 주문과 물자를 맡길 수 없다고 한다.");
        return;
    }
    int broker = marketStory.actors[1];
    auto reachable = [&](int actor)
    {
        return actor >= 0 && npcs[actor].health > 0 && npcs[actor].relations[-1] >= -10 &&
               Distance(player, npcs[actor].position) < 3 && map.ClearLine(player, npcs[actor].position);
    };
    if (action == 1 || action == 2)
    {
        if (!reachable(broker))
        {
            Notice("제작 우선순위는 중개인 리바에게 직접 부탁하자.");
            return;
        }
        marketStory.priority = action;
        Notice(marketStory.making || marketStory.ready || marketStory.cargo
                   ? "이미 맡긴 주문은 유지하고 다음 주문부터 순서를 적용한다."
                   : "다음 제작의 우선순위를 바꾸었다.");
    }
    else if (action == 3 && reachable(broker) && progress.salvage >= 2 && marketStory.metal <= 2)
    {
        progress.salvage -= 2;
        marketStory.metal += 2;
        marketStory.directlySupported = true;
        marketStory.helped = true;
        npcs[broker].relations[-1] = std::min(100, npcs[broker].relations[-1] + 10);
        Notice("리바에게 고철 두 개를 건네 대장간 금속 재료를 보탰다.");
    }
    else if (action == 4 && reachable(broker) && progress.hides >= 2 && marketStory.leather <= 2)
    {
        progress.hides -= 2;
        marketStory.leather += 2;
        marketStory.directlySupported = true;
        marketStory.helped = true;
        npcs[broker].relations[-1] = std::min(100, npcs[broker].relations[-1] + 10);
        Notice("리바에게 제작에 쓸 가죽 두 개를 건넸다.");
    }
    else if (action == 5 && npcs[marketStory.actors[2]].health > 0)
    {
        marketStory.promised = true;
        Notice("네도와 동행을 약속했다. 물건을 운반하는 동안 시야 안에서 실제로 20칸 이상 함께 걸어야 한다.");
    }
    else if (action == 6)
    {
        journal.push_back("멈춘 대장간의 두 주문: " + MarketStoryDescription());
        if (marketStory.clinic && marketStory.guard && marketStory.helped && !marketStory.rewarded)
        {
            marketStory.rewarded = true;
            progress.AddExperience(60);
            Notice("두 납품을 도와 경험치 60을 받았다. 같은 보상은 반복 지급하지 않는다.");
        }
        else
            Notice("직접 들은 교역마을 사정을 J에 기록했다.");
    }
    else
        Notice("리바에게 직접 다가가 필요한 재료와 받을 여유가 있는지 확인하자.");
}
