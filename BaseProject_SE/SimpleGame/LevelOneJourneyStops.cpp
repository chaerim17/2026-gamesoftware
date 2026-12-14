#include "stdafx.h"
#include "LevelOne.h"
#include "StoryTrailSettings.h"
#include <algorithm>

void LevelOne::BeginJourneyStops()
{
    journeyStops.clear();
    journeyStop = journeyStopStage = -1;
    journeyStopCount = 0;
    journeyAidReports = 0;
    journeyStopRefresh = 0;
    journeyStopRouting = false;
    auto add = [&](Point point, const std::string& name, int kind, int index = 0)
    {
        if (!map.CanOccupy(point))
        {
            bool found = false;
            for (int cell : map.NearbyOpenCells(point, 6))
                if (map.CanOccupy(map.Center(cell)))
                {
                    point = map.Center(cell);
                    found = true;
                    break;
                }
            if (!found)
                return;
        }
        journeyStops.push_back({point, name, kind, index, false});
    };
    if (warriorCamp.placed)
        add(warriorCamp.site, "전사 야영지 · 창 획득", 0);
    const char* names[] = {"감시탑 · 주변 조망", "숲속 쉼터 · 귀환 거점", "약초 고목 · 야외 채집"};
    for (int i = 0; i < 3; ++i)
        if (landmarks[i].placed)
            add(landmarks[i].entrance, names[i], 1, i);
    if (lakeEncounter.placed)
        add(lakeEncounter.inspect, "호숫가 야영지 · 끊긴 연락", 2);
    if (roadsideParcel.placed)
        add(roadsideParcel.clue, "길가의 짐 · 운송인 돕기", 3);
    if (caravan.stage != CaravanStage::Absent)
        add(caravan.site, "길목의 짐수레", 4);
    for (int i = 0; i < static_cast<int>(bearCaves.size()); ++i)
        if (bearCaves[i].placed)
            add(bearCaves[i].inspect, "곰의 굴 · 선택 전투", 5, i);
    if (northwestRegion.outpostReady)
        add(northwestRegion.entrance, "버려진 초소 · 북서 탐험", 6);
    for (int i = 0; i < 5; ++i)
        if (villageActivities[i].placed)
            add(villageActivities[i].facility, std::string(map.Villages()[i].name) + " · 지역 의뢰", 7, i);
    std::array<bool, 5> added{};
    for (const auto& prop : map.OutskirtsProps())
        if (!added[prop.village])
        {
            added[prop.village] = true;
            add(prop.position,
                std::string(map.Villages()[prop.village].name) + " · 외곽 생활 구역",
                8,
                prop.village);
        }
}

bool LevelOne::JourneyStopFinished(const JourneyStop& stop) const
{
    switch (stop.kind)
    {
        case 0:
            return progress.ownsSpear;
        case 1:
            return stop.index == 0   ? progress.lookoutShortcut
                   : stop.index == 1 ? progress.restCampEnabled
                                     : progress.herbCacheHarvested;
        case 2:
            return lakeEncounter.completed;
        case 3:
            return roadsideParcel.delivered || roadsideParcel.reported || roadsideParcel.metOwner;
        case 4:
            return caravan.stage == CaravanStage::Arrived || caravan.stage == CaravanStage::Failed;
        case 5:
            return bearCaves[stop.index].claimed;
        case 6:
            return fortressRewards.completed;
        case 7:
            return progress.townStates[stop.index] == 3;
        default:
            return false;
    }
}

void LevelOne::UpdateJourneyStops(float dt)
{
    if (bearCave.inside || health <= 0)
        return;
    if (uiTrackedQuest == 34 && lakeEncounter.discovered)
    {
        uiTrackedQuest = 6;
        questApproachRefresh = 0;
    }
    bool finishedTracked =
        (uiTrackedQuest == 55 && campGarden.stage == CampGarden::Stage::Shared) ||
        (uiTrackedQuest >= 20 && uiTrackedQuest < 23 && villageWork[uiTrackedQuest - 20].finished) ||
        (uiTrackedQuest == 30 && journeyStage != JourneyStage::Reunited) ||
        (uiTrackedQuest == 31 &&
            ((marketRecordRead && (marketEvidence & 1u)) || journeyStage > JourneyStage::MarketInquiry)) ||
        (uiTrackedQuest == 33 && northwestTrade.delivered > 0) ||
        (uiTrackedQuest == 32 && checkpoint.resolution != 0) ||
        (uiTrackedQuest == 50 && progress.ownsSpear) || (uiTrackedQuest == 51 && progress.lookoutShortcut) ||
        (uiTrackedQuest == 52 && progress.restCampEnabled) ||
        (uiTrackedQuest == 53 && progress.herbCacheHarvested) ||
        (uiTrackedQuest == 54 &&
            (caravan.stage == CaravanStage::Arrived || caravan.stage == CaravanStage::Failed)) ||
        (uiTrackedQuest == 6 &&
            (lakeEncounter.completed || lakeEncounter.health <= 0 || lakeEncounter.trust == 0)) ||
        (uiTrackedQuest == 16 &&
            (roadsideParcel.delivered || (roadsideParcel.reported && !roadsideParcel.metOwner)));
    if (uiTrackedQuest >= 40 && uiTrackedQuest < 40 + static_cast<int>(bearCaves.size()))
        finishedTracked = bearCaves[uiTrackedQuest - 40].claimed;
    if (finishedTracked)
    {
        uiTrackedQuest = -1;
        questApproachRefresh = 0;
    }
    journeyStopRefresh = std::max(0.f, journeyStopRefresh - dt);
    int stage = static_cast<int>(journeyStage);
    if (journeyStopStage != stage)
    {
        journeyStopStage = stage;
        journeyStop = -1;
        journeyStopCount = 0;
        journeyStopRefresh = 0;
    }
    // 가까이서 실제 본 장소만 방문 처리함. 통과만으로 의뢰를 완료하지 않음.
    for (auto& stop : journeyStops)
        if (!stop.visited && Distance(player, stop.position) < StoryTrailSettings::StopVisitRange &&
            map.ClearLine(player, stop.position))
        {
            stop.visited = true;
            if (journeyStop >= 0 && &stop == &journeyStops[journeyStop])
            {
                ++journeyStopCount;
                journeyStopRefresh = 0;
            }
        }
    if (journeyStop >= 0 &&
        (journeyStops[journeyStop].visited || JourneyStopFinished(journeyStops[journeyStop])))
    {
        if (!journeyStops[journeyStop].visited)
            ++journeyStopCount;
        journeyStop = -1;
        journeyStopRefresh = 0;
    }
    bool travel = journeyStage == JourneyStage::Crossing || journeyStage == JourneyStage::MarketTrail ||
                  journeyStage == JourneyStage::RouteLead || journeyStage == JourneyStage::SettlementSurvey ||
                  journeyStage == JourneyStage::SurveyReturn ||
                  journeyStage == JourneyStage::JourneyPreparation ||
                  journeyStage == JourneyStage::SettlementNegotiation;
    journeyStopRouting = travel;
    Point goal = JourneyDestination();
    float direct = Distance(player, goal);
    if (!travel || (journeyStop < 0 && direct < StoryTrailSettings::StopMinimumJourney) ||
        direct < StoryTrailSettings::DestinationDistance)
    {
        journeyStop = -1;
        return;
    }
    if (journeyStop >= 0 || journeyStopCount >= StoryTrailSettings::StopsPerLeg)
        return;
    if (journeyStopRefresh > 0)
        return;
    journeyStopRefresh = StoryTrailSettings::RefreshSeconds;
    std::vector<std::pair<float, int>> candidates;
    for (int i = 0; i < static_cast<int>(journeyStops.size()); ++i)
    {
        const auto& stop = journeyStops[i];
        if (stop.visited || JourneyStopFinished(stop) || Distance(stop.position, goal) < 8)
            continue;
        if (stop.kind == 0 && journeyStage != JourneyStage::Crossing)
            continue;
        float onward = Distance(stop.position, goal), approach = Distance(player, stop.position);
        float extra = approach + onward - direct;
        if (extra > StoryTrailSettings::StopExtraDistance || approach > direct + 40)
            continue;
        float interest = stop.kind == 8 ? 30.f : stop.kind == 7 ? 10.f : stop.kind == 0 ? -15.f : -5.f;
        candidates.push_back({extra + approach * .25f + interest, i});
    }
    std::sort(candidates.begin(), candidates.end());
    int attempts = 0;
    for (const auto& candidate : candidates)
    {
        if (++attempts > StoryTrailSettings::StopPathAttempts)
            break;
        Point point = journeyStops[candidate.second].position;
        if (!map.FindPath(player, point, true).empty() && !map.FindPath(point, goal, true).empty())
        {
            journeyStop = candidate.second;
            journeyTrailRefresh = 0;
            break;
        }
    }
}

int LevelOne::JourneyConversationTarget() const
{
    auto canSpeak = [&](int index, int village)
    {
        if (index < 0 || index >= static_cast<int>(npcs.size()))
            return false;
        const auto& npc = npcs[index];
        auto relation = npc.relations.find(-1);
        return npc.health > 0 && map.VillageAt(npc.position) == village &&
               (relation == npc.relations.end() || relation->second >= -10);
    };
    if (journeyStage == JourneyStage::Reunited)
    {
        for (int index : {campStory.actors[0], campStory.actors[1]})
            if (canSpeak(index, 0))
                return index;
    }
    if (journeyStage == JourneyStage::MarketInquiry)
    {
        int index = namedNpcs[(marketEvidence & 1u) ? 2 : 0];
        if (canSpeak(index, 2))
            return index;
    }
    return -1;
}

Point LevelOne::GuidedJourneyDestination() const
{
    if (journeyStage == JourneyStage::Camp && routeChoice == 1)
        for (size_t i = 0; i < bypassTrail.size(); i += 3)
            if (!bypassTrailSeen[i] && map.CanOccupy(bypassTrail[i]))
                return bypassTrail[i];
    int speaker = JourneyConversationTarget();
    if (speaker >= 0)
        return npcs[speaker].position;
    return journeyStop >= 0 && journeyStopStage == static_cast<int>(journeyStage) && !bearCave.inside
               ? journeyStops[journeyStop].position
               : JourneyDestination();
}

std::string LevelOne::GuidedJourneyObjective() const
{
    int speaker = JourneyConversationTarget();
    if (speaker >= 0)
        return npcs[speaker].name + "에게 E로 이야기 듣기";
    if (journeyStop < 0 || journeyStopStage != static_cast<int>(journeyStage))
        return JourneyObjective();
    const auto& stop = journeyStops[journeyStop];
    std::string name = stop.name;
    if (stop.kind == 0 && !warriorCamp.discovered)
        name = "숲 가장자리의 오래된 야영지";
    if (stop.kind == 1 && !(progress.discoveredLandmarks & (1u << stop.index)))
        name = stop.index == 0 ? "길목의 높은 구조물" : stop.index == 1 ? "숲속의 빈터" : "길가의 큰 나무";
    if (stop.kind == 5 && !bearCaves[stop.index].discovered)
        name = "바위 지대의 어두운 입구";
    return "가는 길: " + name + "\n이후 " + JourneyObjective();
}

bool LevelOne::JourneyCampAid() const
{
    return lakeEncounter.completed || (campStory.flags & 64u) ||
           campGarden.stage == CampGarden::Stage::Shared;
}

bool LevelOne::JourneyMarketAid() const
{
    return villageWork[1].finished || roadsideParcel.delivered || marketStory.rewarded ||
           progress.townStates[2] == 3 || (caravan.helped && caravan.stage == CaravanStage::Arrived) ||
           northwestTrade.delivered > 0;
}

std::string LevelOne::JourneyAidSummary() const
{
    if (roadsideParcel.delivered)
        return "운송인의 꾸러미를 접수처에 인계한 일";
    if (villageWork[1].finished)
        return "작업대에서 교역마을 주문품을 마무리한 일";
    if (marketStory.rewarded)
        return "대장간의 두 주문을 도운 일";
    if (progress.townStates[2] == 3)
        return "교역마을 의뢰를 마친 일";
    if (caravan.helped && caravan.stage == CaravanStage::Arrived)
        return "늑대 위협을 정리하고 상인의 도착을 도운 일";
    if (northwestTrade.delivered > 0)
        return "북서 길목의 보급품을 캠프에 인계한 일";
    return "도움 경과";
}

std::string LevelOne::JourneyRequestText() const
{
    std::string text;
    if (lakeEncounter.placed && !lakeEncounter.completed)
        text += "호수 서안 야영지의 연락이 끊겼소. 사람이 남았는지 현장을 살펴주겠소?\n";
    if (northwestTrade.placed && northwestTrade.delivered == 0)
        text +=
            "북서 초소 쪽 보급길도 확인이 필요하오. 길을 되살려 물자가 돌아오면 마로에게 경과와 본대 장부를 물어보시오.\n";
    if (!text.empty())
        text += "\nJ에서 각각 추적하거나, 다시 말을 걸어 본대 소식을 바로 물을 수 있다.";
    return text;
}

bool LevelOne::InteractJourneyAid()
{
    int witness = NearestNpc();
    if (witness < 0 || npcs[witness].health <= 0 || Distance(player, npcs[witness].position) > 3 ||
        !map.ClearLine(player, npcs[witness].position))
        return false;
    auto& npc = npcs[witness];
    auto relation = npc.relations.find(-1);
    if (relation != npc.relations.end() && relation->second < -10)
        return false;
    if (!(journeyAidReports & 1u) && journeyStage == JourneyStage::Reunited && JourneyCampAid() &&
        (witness == campStory.actors[0] || witness == campStory.actors[1]) &&
        map.VillageAt(npc.position) == 0)
    {
        journeyAidReports |= 1u;
        if (uiTrackedQuest == 30)
            uiTrackedQuest = -1;
        journal.push_back(
            "길목의 도움과 여정: 구조나 공동 식사 등 캠프를 도운 경과를 직접 전하고 본대의 출발 소식을 물었다.");
        LearnCaravanDeparture(npc.name + "에게 도움 경과를 전한 뒤 들은 출발 증언");
        std::string requests = JourneyRequestText();
        if (!requests.empty())
        {
            journeyAidReports |= 8u;
            if (lakeEncounter.placed && !lakeEncounter.completed)
                journeyAidReports |= 16u;
            if (northwestTrade.placed && northwestTrade.delivered == 0)
                journeyAidReports |= 32u;
            journal.push_back(
                "캠프에서 직접 받은 부탁 · 아직 소식이 확인되지 않은 현장을 살펴달라는 요청을 받았다. J에서 추적할 수 있다.");
            storyText += "\n\n" + npc.name + ": " + requests;
        }
        return true;
    }
    if (!(journeyAidReports & 8u) && !JourneyRequestText().empty() &&
        (journeyStage == JourneyStage::Reunited || journeyStage == JourneyStage::MarketTrail) &&
        (witness == campStory.actors[0] || witness == campStory.actors[1]) &&
        map.VillageAt(npc.position) == 0)
    {
        journeyAidReports |= 8u;
        if (lakeEncounter.placed && !lakeEncounter.completed)
            journeyAidReports |= 16u;
        if (northwestTrade.placed && northwestTrade.delivered == 0)
            journeyAidReports |= 32u;
        journal.push_back(
            "캠프에서 직접 받은 부탁 · 연락이 끊긴 현장과 보급길을 살펴 달라는 요청을 받았다. 현재 현장 상황은 미확인이다.");
        OpenStory(npc.name, JourneyRequestText());
        return true;
    }
    if (!JourneyMarketAid() || (witness != namedNpcs[0] && witness != namedNpcs[2]) ||
        map.VillageAt(npc.position) != 2)
        return false;
    if (!(journeyAidReports & 2u) && witness == namedNpcs[0] &&
        (journeyStage == JourneyStage::MarketTrail || journeyStage == JourneyStage::MarketInquiry))
    {
        journeyAidReports |= 2u;
        if (uiTrackedQuest == 31)
            uiTrackedQuest = -1;
        npc.relations[-1] = std::max(8, npc.relations[-1]);
        marketRecordRead = true;
        if (journeyStage == JourneyStage::MarketTrail)
            journeyStage = JourneyStage::MarketInquiry;
        npc.personalMemory =
            JourneyAidSummary() + "에 대해 플레이어에게 직접 보고받고 본대의 장부를 함께 확인했다.";
        journal.push_back("길목의 도움과 여정: " + JourneyAidSummary() + "을 " + npc.name +
                          "에게 직접 전하고 본대의 방문 장부를 확인했다.");
        LearnMarketEvidence(1u, npc.name + "이 방문 장부와 대조해 들려준 거래 당시 증언");
        return true;
    }
    if (!(journeyAidReports & 4u) && checkpoint.placed && journeyStage >= JourneyStage::RouteLead &&
        journeyStage < JourneyStage::CaravanReunion && !checkpoint.resolution && !checkpoint.introduction)
    {
        journeyAidReports |= 4u;

        checkpoint.introduction = true;
        npc.relations[-1] = std::max(8, npc.relations[-1]);
        npc.personalMemory = JourneyAidSummary() + "에 대한 직접 보고를 듣고 잔병에게 전할 소개를 건넸다.";
        journal.push_back("길목의 도움과 여정: " + npc.name + "에게 " + JourneyAidSummary() +
                          "을 전하고 잔병에게 전할 소개를 직접 받았다.");
        OpenStory(npc.name,
            JourneyAidSummary() +
                "은 교역에도 힘이 됐소. 잔병에게 내 이름을 전하시오.\n\n길목에서 E로 대화한 뒤 소개를 통한 협상을 선택할 수 있다.");
        return true;
    }
    return false;
}
