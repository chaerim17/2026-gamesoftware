#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/ConvoyLayout.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

namespace
{
    const char* TravelRoles[] = {"불씨 담당자",
        "귀환을 기다린 사람",
        "생활 담당자",
        "노년 구성원",
        "짐꾼",
        "젊은 구성원",
        "앉아서 쉬는 부상자",
        "누워 쉬는 부상자"};
}

void LevelOne::ResetConvoyPlan()
{
    if (journeyStage >= JourneyStage::ConvoyGathering)
    {
        return;
    }
    auto sites = convoyJourney.sites;
    convoyJourney = ConvoyJourney{};
    convoyJourney.sites = sites;
    convoyJourney.candidate = settlementCouncil.candidate;
}

bool LevelOne::ConvoyMember(int actor) const
{
    return actor >= 0 && actor < 8 && journeyStage >= JourneyStage::ConvoyGathering &&
           (convoyJourney.participants & (1u << actor));
}

bool LevelOne::ConvoyParticipantsReady() const
{
    if (convoyJourney.participants == 0)
    {
        return false;
    }
    for (int actor = 0; actor < 8; ++actor)
    {
        if (journeyStage <= JourneyStage::SettlementPlanReady && communityScene.health[actor] > 0 &&
            !communityScene.afraid[actor] && !(convoyJourney.answered & (1u << actor)))
        {
            return false;
        }
        if ((convoyJourney.participants & (1u << actor)) &&
            (communityScene.health[actor] <= 0 || communityScene.afraid[actor]))
        {
            return false;
        }
    }
    unsigned carriers = (1u << 4) | (1u << 5);
    if ((convoyJourney.participants & (1u << 7)) && (convoyJourney.participants & carriers) != carriers)
    {
        return false;
    }
    // 누운 구성원이 남으면 생활 담당자·짐꾼·젊은 구성원 중 돌볼 사람도 남아야 함.
    if (journeyStage <= JourneyStage::SettlementPlanReady && communityScene.health[7] > 0 &&
        !(convoyJourney.participants & (1u << 7)))
    {
        bool care = false;
        for (int actor : {2, 4, 5})
        {
            care = care || (communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
                               !(convoyJourney.participants & (1u << actor)));
        }
        if (!care)
        {
            return false;
        }
    }
    return true;
}

bool LevelOne::ConvoyHostPresent(int region, int speaker) const
{
    return SettlementSpeakerPresent(region, speaker) && speaker != -2;
}

bool LevelOne::ConvoyHostValid() const
{
    const auto& convoy = convoyJourney;
    int region = convoy.candidate - 1;
    if (region < 0 || region > 1 || convoy.hostRegion != region || convoy.hostMask != convoy.participants ||
        convoy.hostSource.empty())
    {
        return false;
    }
    if (convoy.hostSpeaker == -1)
    {
        const auto& guide = settlementSurvey.guides[region];
        return guide.placed && guide.health > 0 && !guide.afraid;
    }
    int npc = convoy.hostSpeaker;
    if (npc < 0 || npc >= static_cast<int>(npcs.size()) || npc != namedNpcs[region == 0 ? 8 : 5])
    {
        return false;
    }
    auto trust = npcs[npc].relations.find(-1);
    return npcs[npc].health > 0 && map.VillageAt(npcs[npc].position) == (region == 0 ? 4 : 3) &&
           (trust == npcs[npc].relations.end() || trust->second >= -10);
}

std::string LevelOne::ConvoyJourneyText() const
{
    const auto& convoy = convoyJourney;
    std::string text = "행선지: " +
                       std::string(convoy.candidate == 1   ? "첫 불의 계곡"
                                   : convoy.candidate == 2 ? "갈림길 정착지"
                                                           : "미선택") +
                       "\n";
    for (int actor = 0; actor < 8; ++actor)
    {
        text += std::string(TravelRoles[actor]) + ": " +
                (communityScene.health[actor] <= 0          ? "사망 · 참가·도착으로 기록하지 않음"
                    : communityScene.afraid[actor]          ? "경계 · 현재 참가 확인 불가"
                    : !(convoy.answered & (1u << actor))    ? "참가 의사 미확인"
                    : (convoy.participants & (1u << actor)) ? "참가 의사 확인"
                                                            : "이번에는 대기터에 남음") +
                "\n";
    }
    bool host = ConvoyHostValid();
    text += host ? "현지 임시 수용: " + convoy.hostSource : "현지 임시 수용: 실제 대면 확인 필요";
    text += "\n영구 정착·농지 소유 허가와는 구분한다.";
    if (!convoy.pauseReason.empty())
    {
        text += "\n멈춘 이유: " + convoy.pauseReason;
    }
    return text;
}

void LevelOne::OpenConvoyConsent(int actor)
{
    if (journeyStage != JourneyStage::SettlementPlanReady || actor < 0 || actor >= 8 ||
        communityScene.health[actor] <= 0 || communityScene.afraid[actor] ||
        Distance(player, communityScene.positions[actor]) >= 2.4f ||
        !map.ClearLine(player, communityScene.positions[actor]))
    {
        return;
    }
    if (convoyJourney.candidate != settlementCouncil.candidate)
    {
        ResetConvoyPlan();
    }
    const char* burdens[] = {"불씨는 내가 지키며 걸을 수 있어. 함께 갈지 이번에는 남을지 지금 이야기하자.",
        "네가 정했다고 무조건 따라가지는 않아. 확인한 행선지와 조건을 듣고 이번 이동을 정할게.",
        "이동하는 사람과 남는 사람의 물자·돌봄을 나눠야 해. 준비한 식량은 짧은 이동 몫이야.",
        "천천히 걷고 중간에 쉬어야 해. 내 속도에 맞출 수 있을 때 함께 가겠어.",
        "누워 쉬는 사람을 데려가려면 나와 젊은 구성원이 함께 들것을 들어야 해.",
        "짐꾼과 함께 들것을 들 수 있어. 내가 떠날 때 남는 사람의 돌봄도 확인하자.",
        "지금은 천천히 절뚝이며 걸을 수 있어. 이동 중 힘들면 멈춰 쉬어야 해. 다 나았다는 뜻은 아니야.",
        "나는 걸을 수 없어. 짐꾼과 젊은 구성원이 모두 함께 들것을 들 때 이동하겠어."};
    OpenDialogue(TravelRoles[actor],
        std::string(burdens[actor]) +
            "\n\n1  이 행선지로 이번 이동에 참가하겠다는 답을 확인한다\n"
            "2  이번에는 대기터에 남겠다는 답을 확인한다\n\n"
            "이 대화에서 선택한 답만 기록한다. 이전 의견이나 기록만으로 참가 처리하지 않는다.");
    convoyJourney.menu = 1;
    convoyJourney.actor = actor;
    surveyReportPanel = true;
}

void LevelOne::OpenConvoyHost(int region, int speaker)
{
    if ((journeyStage != JourneyStage::SettlementPlanReady && journeyStage != JourneyStage::ConvoyArrival) ||
        convoyJourney.candidate != region + 1 || !ConvoyHostPresent(region, speaker))
    {
        return;
    }
    OpenStory("현지 임시 대기 공간 확인",
        "확인한 참가자들이 표시된 임시 공간에서 쉬고 짐을 내려놓는 범위를 직접 묻는다.\n"
        "기존 주민의 집·밭은 사용하지 않으며 물과 공동 작업 조건을 지켜야 한다.\n\n"
        "1  현재 참가자 명단에 대한 임시 수용 답변을 확인한다\n"
        "2  돌아가서 참가자와 이동 부담을 다시 확인한다\n\n"
        "현장 담당 범위의 임시 대기 확인이다. 주민 전원의 영구 정착 허가는 아니다.");
    convoyJourney.menu = 2;
    convoyJourney.menuSpeaker = speaker;
    convoyJourney.menuRegion = region;
    surveyReportPanel = true;
}

void LevelOne::OpenConvoyJourney()
{
    if (journeyStage < JourneyStage::SettlementPlanReady)
    {
        return;
    }
    if (journeyStage == JourneyStage::SettlementPlanReady &&
        convoyJourney.candidate != settlementCouncil.candidate)
    {
        ResetConvoyPlan();
    }
    std::string actions =
        journeyStage == JourneyStage::SettlementPlanReady
            ? "\n\n1  참가·수용·돌봄을 확인하고 집결 시작\n2  준비 현황만 확인\n3  7단계 협의안을 다시 대조\n4  사망·경계로 참가할 수 없는 명단 정리"
        : journeyStage == JourneyStage::ConvoyRest    ? "\n\n1  위험·거리·휴식을 확인하고 재개\n2  현황 확인"
        : journeyStage == JourneyStage::ConvoyArrival ? "\n\n1  접수 자리에서 실제 도착자 등록\n2  현황 확인"
        : journeyStage == JourneyStage::TemporaryStayReady
            ? "\n\n참가자들이 임시 체류지에 도착했다. 최종 정착과 새 불을 잇는 일은 아직 남아 있다."
            : "\n\n1  여기서 행렬을 멈추고 쉬기\n2  현황 확인";
    OpenStory("함께 이동하는 사람들", ConvoyJourneyText() + actions);
    convoyJourney.menu = 3;
    surveyReportPanel = true;
}

void LevelOne::ChooseConvoyJourney(int action)
{
    auto& convoy = convoyJourney;
    if (convoy.menu == 1)
    {
        int actor = convoy.actor;
        if (journeyStage != JourneyStage::SettlementPlanReady || actor < 0 || actor >= 8 ||
            (action != 1 && action != 2) || communityScene.health[actor] <= 0 ||
            communityScene.afraid[actor] || Distance(player, communityScene.positions[actor]) >= 2.4f ||
            !map.ClearLine(player, communityScene.positions[actor]))
        {
            return;
        }
        unsigned bit = 1u << actor, old = convoy.participants;
        bool changed = !(convoy.answered & bit) || ((old & bit) != (action == 1 ? bit : 0u));
        convoy.answered |= bit;
        if (action == 1)
        {
            convoy.participants |= bit;
        }
        else
        {
            convoy.participants &= ~bit;
        }
        if (changed)
        {
            journal.push_back(std::string(TravelRoles[actor]) +
                              (action == 1 ? " · 직접 대화에서 이번 이동 참가 답변을 확인했다."
                                           : " · 직접 대화에서 이번에는 대기터에 남겠다는 답변을 확인했다."));
        }
        if (old != convoy.participants)
        {
            convoy.hostSource.clear();
            convoy.arrivalHost = false;
        }
        Save();
        panel = Panel::None;
        convoy.menu = 0;
        ClearInput();
        Notice("참가 답변을 기록했습니다. 명단이 바뀌면 현지 수용도 다시 확인해야 합니다.");
        return;
    }
    if (convoy.menu == 2)
    {
        if ((journeyStage != JourneyStage::SettlementPlanReady &&
                journeyStage != JourneyStage::ConvoyArrival) ||
            !ConvoyHostPresent(convoy.menuRegion, convoy.menuSpeaker))
        {
            return;
        }
        if (action == 1)
        {
            if (!ConvoyParticipantsReady())
            {
                Notice("참가 답변과 들것 운반자·대기터 돌봄을 먼저 확인하세요.");
                return;
            }
            convoy.hostRegion = convoy.menuRegion;
            convoy.hostSpeaker = convoy.menuSpeaker;
            convoy.hostMask = convoy.participants;
            convoy.hostSource = convoy.hostSpeaker == -1
                                    ? "현장 안내 주민의 임시 대기 수용 답변"
                                    : npcs[convoy.hostSpeaker].name + "의 임시 대기 수용 답변";
            convoy.arrivalHost = journeyStage == JourneyStage::ConvoyArrival;
            journal.push_back("현지 대면 확인 · " + convoy.hostSource + "을 현재 참가자 명단과 대조했다.");
            Save();
        }
        else if (action != 2)
        {
            return;
        }
        panel = Panel::None;
        convoy.menu = 0;
        ClearInput();
        Notice(action == 2 ? "참가자와 이동 부담을 다시 확인하세요."
               : convoy.arrivalHost
                   ? "도착자 접수 자리에서 E로 등록할 수 있습니다."
                   : "임시 대기 수용 답변을 확인했습니다. 본대 집결 자리에서 출발을 준비하세요.");
        return;
    }
    if (convoy.menu != 3)
    {
        return;
    }
    if (action == 3 && journeyStage == JourneyStage::SettlementPlanReady)
    {
        OpenSettlementCouncil();
        return;
    }
    if (action == 4 && journeyStage == JourneyStage::SettlementPlanReady)
    {
        for (int actor = 0; actor < 8; ++actor)
        {
            if (communityScene.health[actor] <= 0 || communityScene.afraid[actor])
            {
                convoy.participants &= ~(1u << actor);
            }
        }
        convoy.hostSource.clear();
        convoy.arrivalHost = false;
        journal.push_back(
            "출발 명단 대조 · 사망·경계로 현재 참가를 확인할 수 없는 사람을 이번 이동 명단에서 제외했다.");
        Save();
        OpenConvoyJourney();
        return;
    }
    if (action != 1)
    {
        return;
    }
    if (journeyStage == JourneyStage::SettlementPlanReady)
    {
        const auto& muster = convoy.sites[0];
        int region = convoy.candidate - 1;
        if (region < 0 || region > 1 || !muster.placed || Distance(player, muster.inspect) >= 2.2f ||
            !map.ClearLine(player, muster.inspect))
        {
            Notice("본대 집결 표식 가까이에서 집결을 시작하세요.");
            return;
        }
        if (!ConvoyParticipantsReady() || convoy.hostMask != convoy.participants ||
            convoy.hostSource.empty() || convoy.hostRegion != region ||
            !convoy.sites[1 + region * 3].placed || !convoy.sites[2 + region * 3].placed ||
            !convoy.sites[3 + region * 3].placed)
        {
            Notice("참가 답변·현지 수용·들것 운반자·남는 사람의 돌봄과 이동 자리를 확인하세요.");
            return;
        }
        if (!ConvoyHostValid() || !ConvoySafe())
        {
            Notice("현지 담당자의 상태 또는 주변 위험이 달라졌습니다. 다시 확인하세요.");
            return;
        }
        convoy.pickupOrigin = communityScene.positions[7];
        if (!PlanConvoyLeg(0))
        {
            Notice("집결 동선이나 들것 통로를 찾지 못했습니다. 사람을 순간이동시키지 않습니다.");
            return;
        }
        journeyStage = JourneyStage::ConvoyGathering;
        journal.push_back(
            "본대 집결 · 직접 참가 답변과 현지 임시 수용을 확인한 사람들이 집결 자리로 걷기 시작했다.");
    }
    else if (journeyStage == JourneyStage::ConvoyRest)
    {
        if (!ConvoyParticipantsReady() || !ConvoySafe() || (convoy.plannedRest && convoy.restAge < 8.f))
        {
            Notice("참가자의 상태·주변 위험·동행 거리를 확인하고, 예정 휴식은 8초 이상 쉬어야 합니다.");
            return;
        }
        if (convoy.plannedRest)
        {
            if (!PlanConvoyLeg(2))
            {
                Notice("도착지까지의 실제 통행 경로를 찾지 못했습니다.");
                return;
            }
            journeyStage = JourneyStage::ConvoyTravel;
        }
        else
        {
            if (!PlanConvoyLeg(convoy.leg))
            {
                Notice("현재 위치에서 이동 경로를 다시 찾지 못했습니다.");
                return;
            }
            journeyStage = static_cast<JourneyStage>(convoy.resumeStage);
        }
        convoy.pauseReason.clear();
        convoy.plannedRest = false;
        convoy.stalledAge = 0;
    }
    else if (journeyStage == JourneyStage::ConvoyArrival)
    {
        int region = convoy.candidate - 1;
        const auto& desk = convoy.sites[2 + region * 3];
        if (!desk.placed || Distance(player, desk.inspect) >= 2.2f || !map.ClearLine(player, desk.inspect) ||
            !convoy.arrivalHost || !ConvoyHostValid() || !ConvoyParticipantsReady() || !ConvoySafe())
        {
            Notice("도착자 전원의 상태와 현지 대면 수용을 다시 확인한 뒤 접수 자리에서 등록하세요.");
            return;
        }
        convoy.arrived = true;
        journeyStage = JourneyStage::TemporaryStayReady;
        for (int actor = 0; actor < 8; ++actor)
        {
            if (ConvoyMember(actor))
            {
                communityScene.homes[actor] = communityScene.targets[actor] = communityScene.positions[actor];
                communityScene.routes[actor].clear();
                communityScene.clips[actor] = actor == 6 ? 5 : actor == 7 ? 6 : 0;
                journal.push_back(
                    std::string("실제 도착 · ") + TravelRoles[actor] + "이 임시 체류지에 도착했다.");
            }
        }
        NpcEvent("convoy_arrival",
            -1,
            -2,
            desk.inspect,
            "직접 참가한 구성원들의 행렬이 임시 체류지에 실제로 도착했다.");
    }
    else if (journeyStage == JourneyStage::ConvoyGathering || journeyStage == JourneyStage::ConvoyTravel)
    {
        PauseConvoyJourney("동행 중 직접 휴식을 요청했다.", false);
    }
    Save();
    panel = Panel::None;
    convoy.menu = 0;
    ClearInput();
    Notice(ConvoyJourneyObjective());
}

bool LevelOne::ConvoyFootprint(Point point) const
{
    // 들것 전체와 두 운반자의 회전 여유를 보수적으로 검사함.
    for (int y = -4; y <= 4; ++y)
    {
        for (int x = -4; x <= 4; ++x)
        {
            if (x * x + y * y > 20)
            {
                continue;
            }
            Point sample = {point.x + x * .5f, point.y + y * .5f};
            bool lifting = convoyJourney.leg == 0 && Distance(sample, convoyJourney.pickupOrigin) < 3;
            int cell = map.Index(sample);
            if (cell < 0 || map.At(cell) == LevelMap::Tile::Water || map.IsStructure(cell) ||
                (lifting ? map.At(cell) == LevelMap::Tile::Rock || map.At(cell) == LevelMap::Tile::Tree
                         : !map.CanOccupy(sample)))
            {
                return false;
            }
        }
    }
    return true;
}

std::vector<Point> LevelOne::FindConvoyPath(Point start, Point finish, bool stretcher) const
{
    if (!stretcher)
    {
        auto path = map.FindPath(start, finish);
        if (!path.empty())
        {
            path.push_back(finish);
        }
        return path;
    }
    int first = map.Index(start), last = map.Index(finish);
    if (first < 0 || last < 0 || !ConvoyFootprint(start) || !ConvoyFootprint(finish))
    {
        return {};
    }
    constexpr int count = LevelMap::Width * LevelMap::Height;
    std::vector<int> cost(count, std::numeric_limits<int>::max()), parent(count, -1);
    std::vector<signed char> clear(count, -1);
    auto open = [&](int cell)
    {
        if (clear[cell] < 0)
        {
            clear[cell] = ConvoyFootprint(map.Center(cell)) ? 1 : 0;
        }
        return clear[cell] != 0;
    };
    auto heuristic = [&](int cell)
    {
        return std::abs(cell % LevelMap::Width - last % LevelMap::Width) +
               std::abs(cell / LevelMap::Width - last / LevelMap::Width);
    };
    using Entry = std::pair<int, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    cost[first] = 0;
    queue.push({heuristic(first), first});
    while (!queue.empty())
    {
        int cell = queue.top().second, score = queue.top().first;
        queue.pop();
        if (score != cost[cell] + heuristic(cell))
        {
            continue;
        }
        if (cell == last)
        {
            std::vector<Point> path;
            for (int at = last; at != first; at = parent[at])
            {
                path.push_back(map.Center(at));
            }
            std::reverse(path.begin(), path.end());
            path.push_back(finish);
            return path;
        }
        for (int offset : {-1, 1, -LevelMap::Width, LevelMap::Width})
        {
            int next = cell + offset;
            if (next < 0 || next >= count || (offset == -1 && cell % LevelMap::Width == 0) ||
                (offset == 1 && cell % LevelMap::Width == LevelMap::Width - 1) || !open(next))
            {
                continue;
            }
            Point a = map.Center(cell), b = map.Center(next);
            if (!ConvoyFootprint({(a.x + b.x) * .5f, (a.y + b.y) * .5f}))
            {
                continue;
            }
            if (cost[next] > cost[cell] + 1)
            {
                cost[next] = cost[cell] + 1;
                parent[next] = cell;
                queue.push({cost[next] + heuristic(next), next});
            }
        }
    }
    return {};
}

Point LevelOne::ConvoyGround(Point wanted, float spacing, int actor) const
{
    Point result = wanted;
    float best = 1000000;
    for (int y = -12; y <= 12; ++y)
    {
        for (int x = -12; x <= 12; ++x)
        {
            Point candidate = {wanted.x + x * .5f, wanted.y + y * .5f};
            float distance = Distance(candidate, wanted);
            if (distance >= best || !map.CanOccupy(candidate) ||
                (actor == 7 && (convoyJourney.participants & (1u << 7)) && !ConvoyFootprint(candidate)))
            {
                continue;
            }
            bool free = true;
            for (int other = 0; other < actor; ++other)
            {
                if (convoyJourney.participants & (1u << other))
                {
                    free = free && Distance(candidate, convoyJourney.targets[other]) > spacing;
                }
            }
            if (free)
            {
                result = candidate;
                best = distance;
            }
        }
    }
    return best == 1000000 ? Point{1000000, 1000000} : result;
}

bool LevelOne::PlanConvoyLeg(int leg)
{
    auto& convoy = convoyJourney;
    auto previous = convoy;
    auto plan = [&]() -> bool
    {
        int region = convoy.candidate - 1;
        if (region < 0 || region > 1)
        {
            return false;
        }
        int slot = leg == 0 ? 0 : leg == 1 ? 1 + region * 3 : 3 + region * 3;
        const auto& site = convoy.sites[slot];
        if (!site.placed)
        {
            return false;
        }
        convoy.leg = leg;
        convoy.pickup = leg == 0 && (convoy.participants & (1u << 7)) && !convoy.transport;
        for (int actor = 0; actor < 8; ++actor)
        {
            convoy.steps[actor] = 0;
            convoy.walking[actor] = false;
            convoy.routes[actor].clear();
            if (!(convoy.participants & (1u << actor)))
            {
                continue;
            }
            if ((convoy.transport || convoy.pickup) && (actor == 4 || actor == 5))
            {
                if (convoy.pickup)
                {
                    Point patient = communityScene.positions[7];
                    Point desired = {patient.x, patient.y + (actor == 4 ? 1.43f : -1.43f)};
                    convoy.targets[actor] = ConvoyGround(desired, .8f, actor);
                    if (Distance(convoy.targets[actor], desired) > .75f)
                    {
                        return false;
                    }
                    convoy.routes[actor] =
                        FindConvoyPath(communityScene.positions[actor], convoy.targets[actor], false);
                    if (convoy.routes[actor].empty())
                    {
                        return false;
                    }
                }
                continue;
            }
            float angle = actor * .78539816f;
            Point desired = {
                site.inspect.x + std::cos(angle) * 4.5f, site.inspect.y + std::sin(angle) * 4.5f};
            convoy.targets[actor] = ConvoyGround(desired, actor == 7 ? 2.6f : 1.2f, actor);
            if (map.Index(convoy.targets[actor]) < 0 || !map.CanOccupy(convoy.targets[actor]))
            {
                return false;
            }
            if (actor == 7 && convoy.pickup)
            {
                // 운반자는 실제로 부상자 곁에 온 뒤 한 조합으로 이동함.
                continue;
            }
            convoy.routes[actor] = FindConvoyPath(
                communityScene.positions[actor], convoy.targets[actor], actor == 7 && convoy.transport);
            if (convoy.routes[actor].empty())
            {
                return false;
            }
        }
        if (convoy.transport && leg > 0)
        {
            // 좁은 지름길로 보행자만 먼저 빠지지 않고 들것이 지나는 공통 통로를 따름.
            for (int actor = 0; actor < 7; ++actor)
            {
                if (!(convoy.participants & (1u << actor)) || actor == 4 || actor == 5)
                {
                    continue;
                }
                auto approach =
                    FindConvoyPath(communityScene.positions[actor], communityScene.positions[7], false);
                auto finish = FindConvoyPath(convoy.targets[7], convoy.targets[actor], false);
                if (approach.empty() || finish.empty())
                {
                    return false;
                }
                approach.insert(approach.end(), convoy.routes[7].begin(), convoy.routes[7].end());
                approach.insert(approach.end(), finish.begin(), finish.end());
                convoy.routes[actor] = approach;
            }
        }
        convoy.stalledAge = 0;
        return true;
    };
    if (!plan())
    {
        convoy = previous;
        return false;
    }
    return true;
}

bool LevelOne::ConvoySafe() const
{
    for (int actor = 0; actor < 8; ++actor)
    {
        if (!(convoyJourney.participants & (1u << actor)))
        {
            continue;
        }
        Point point = communityScene.positions[actor];
        if (communityScene.health[actor] <= 0 || communityScene.afraid[actor] || !DepartureAreaSafe(point) ||
            Distance(player, point) > (journeyStage <= JourneyStage::ConvoyGathering ? 75.f : 35.f))
        {
            return false;
        }
    }
    return true;
}

void LevelOne::PauseConvoyJourney(const std::string& reason, bool planned)
{
    auto& convoy = convoyJourney;
    if (journeyStage != JourneyStage::ConvoyRest)
    {
        convoy.resumeStage = static_cast<int>(journeyStage);
    }
    convoy.plannedRest = planned;
    convoy.pauseReason = reason;
    convoy.restAge = 0;
    convoy.walking.fill(false);
    for (int actor = 0; actor < 6; ++actor)
    {
        if (ConvoyMember(actor))
        {
            communityScene.clips[actor] = 0;
        }
    }
    journeyStage = JourneyStage::ConvoyRest;
    Notice(reason + " 가까이서 E로 행렬 상태를 확인하세요.");
}

void LevelOne::UpdateConvoyJourney(float dt)
{
    auto& convoy = convoyJourney;
    convoy.walking.fill(false);
    if (journeyStage >= JourneyStage::ConvoyArrival)
    {
        for (int actor = 0; actor < 6; ++actor)
        {
            if (ConvoyMember(actor))
            {
                communityScene.clips[actor] = 0;
            }
        }
        return;
    }
    if (journeyStage < JourneyStage::ConvoyGathering)
    {
        return;
    }
    if (journeyStage == JourneyStage::ConvoyRest)
    {
        if (ConvoySafe())
        {
            convoy.restAge += dt;
        }
        return;
    }
    if (!ConvoySafe())
    {
        PauseConvoyJourney("주변 위협·동행 거리·참가자의 상태 때문에 행렬이 멈췄다.", false);
        return;
    }
    float speed = (convoy.participants & (1u << 6))   ? .32f
                  : (convoy.participants & (1u << 3)) ? .4f
                  : convoy.transport                  ? .5f
                                                      : .6667f;
    // 넓어진 야외 구간에서만 거리 확장분을 보정함. 집결·마을 내부·목표점 접근은 원래 속도를 씀.
    bool wilderness = journeyStage == JourneyStage::ConvoyTravel;
    for (int actor = 0; wilderness && actor < 8; ++actor)
    {
        if (!ConvoyMember(actor))
        {
            continue;
        }
        bool carrier = convoy.transport && (actor == 4 || actor == 5);
        if (map.VillageAt(communityScene.positions[actor]) >= 0 ||
            (!carrier && Distance(communityScene.positions[actor], convoy.targets[actor]) < 8))
        {
            wilderness = false;
        }
    }
    if (wilderness)
    {
        speed *= WorldSettings::WildernessConvoyPace;
    }
    float totalMoved = 0;
    bool all = true;
    for (int actor = 0; actor < 8; ++actor)
    {
        if (!ConvoyMember(actor) || (convoy.transport && (actor == 4 || actor == 5)) ||
            (convoy.pickup && actor == 7))
        {
            continue;
        }
        auto& route = convoy.routes[actor];
        auto& step = convoy.steps[actor];
        while (step < route.size() && Distance(communityScene.positions[actor], route[step]) < .12f)
        {
            ++step;
        }
        if (step >= route.size())
        {
            all = all && Distance(communityScene.positions[actor], convoy.targets[actor]) < .4f;
            communityScene.clips[actor] = 0;
            continue;
        }
        all = false;
        Point old = communityScene.positions[actor], next = old;
        Point direction = Normalize({route[step].x - old.x, route[step].y - old.y});
        float remaining = std::min(speed * dt, Distance(old, route[step]));
        while (remaining > .0001f)
        {
            float amount = std::min(remaining, .1f);
            Point sample = {next.x + direction.x * amount, next.y + direction.y * amount};
            if (actor == 7 && convoy.transport ? !ConvoyFootprint(sample) : !map.CanOccupy(sample))
            {
                break;
            }
            next = sample;
            remaining -= amount;
        }
        float moved = Distance(old, next);
        communityScene.positions[actor] = next;
        communityScene.diagonals[actor] =
            moved > .0001f ? Renderer::WalkingDiagonal({next.x - old.x, next.y - old.y}) : -1;
        communityScene.gait[actor] += moved;
        convoy.walking[actor] = moved > .0001f;
        communityScene.clips[actor] = convoy.walking[actor] ? 1 : 0;
        if (moved > .0001f)
        {
            convoy.facing[actor] =
                (static_cast<int>(std::round(std::atan2(direction.x, direction.y) / 1.57079632679f)) + 4) % 4;
            float x = direction.x - direction.y, y = direction.x + direction.y;
            communityScene.directions[actor] =
                std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
        }
        totalMoved += moved;
    }
    if (convoy.pickup && Distance(communityScene.positions[4], convoy.targets[4]) < .4f &&
        Distance(communityScene.positions[5], convoy.targets[5]) < .4f)
    {
        convoy.routes[7] = FindConvoyPath(communityScene.positions[7], convoy.targets[7], true);
        if (convoy.routes[7].empty())
        {
            PauseConvoyJourney("들것 전체가 통과할 수 있는 집결 통로를 찾지 못했다.", false);
            return;
        }
        convoy.transport = true;
        convoy.pickup = false;
        convoy.steps[7] = 0;
        all = false;
        journal.push_back("들것 운반 · 동의한 두 운반자가 부상자 곁에 도착해 함께 운반을 시작했다.");
    }
    if (convoy.transport)
    {
        float angle = convoy.facing[7] * 1.57079632679f;
        Point patient = communityScene.positions[7];
        for (int actor : {4, 5})
        {
            float offset = actor == 4 ? 1.43f : -1.43f;
            communityScene.positions[actor] = {
                patient.x + std::sin(angle) * offset, patient.y + std::cos(angle) * offset};
            convoy.walking[actor] = convoy.walking[7];
        }
    }
    if (all && !convoy.pickup)
    {
        if (convoy.leg == 0)
        {
            if (!PlanConvoyLeg(1))
            {
                PauseConvoyJourney("휴식 지점까지의 실제 이동 통로를 찾지 못했다.", false);
                return;
            }
            journeyStage = JourneyStage::ConvoyTravel;
            journal.push_back("행렬 출발 · 집결한 참가자들이 선택한 터전 방향으로 함께 걷기 시작했다.");
            NpcEvent("convoy_departure",
                -1,
                -2,
                convoy.sites[0].inspect,
                "직접 참가한 구성원들의 행렬이 출발했다.");
        }
        else if (convoy.leg == 1)
        {
            PauseConvoyJourney("예정한 길가 휴식 자리에 도착했다. 최소 8초 동안 쉰다.", true);
            journal.push_back("행렬 휴식 · 참가자들이 길가 휴식 지점에 실제로 도착했다.");
        }
        else
        {
            journeyStage = JourneyStage::ConvoyArrival;
            convoy.arrivalHost = false;
            journal.push_back("임시 체류지 도착 · 현지 수용 상태를 다시 대면 확인하고 도착자를 등록하자.");
            Notice("현지 담당자를 만나 도착 후 수용 상태를 확인한 뒤 접수 자리에서 등록하세요.");
        }
        Save();
        return;
    }
    convoy.stalledAge = totalMoved < .0001f ? convoy.stalledAge + dt : 0;
    if (convoy.stalledAge > 3)
    {
        PauseConvoyJourney("행렬의 통로가 막혔다. 주변을 확인한 뒤 다시 경로를 잡아야 한다.", false);
    }
}

bool LevelOne::InteractConvoyJourney()
{
    if (journeyStage >= JourneyStage::SettlementPlanReady)
    {
        if (journeyStage == JourneyStage::SettlementPlanReady &&
            convoyJourney.candidate != settlementCouncil.candidate)
        {
            ResetConvoyPlan();
        }
        int region = convoyJourney.candidate - 1;
        if (region >= 0 && region < 2 &&
            (journeyStage == JourneyStage::SettlementPlanReady ||
                journeyStage == JourneyStage::ConvoyArrival))
        {
            int npc = namedNpcs[region == 0 ? 8 : 5];
            if (npc >= 0 && ConvoyHostPresent(region, npc))
            {
                OpenConvoyHost(region, npc);
                return true;
            }
            if (ConvoyHostPresent(region, -1))
            {
                OpenConvoyHost(region, -1);
                return true;
            }
        }
        int actor = -1;
        float best = 2.4f;
        for (int i = 0; i < 8; ++i)
        {
            float distance = Distance(player, communityScene.positions[i]);
            if (communityScene.health[i] > 0 && distance < best &&
                map.ClearLine(player, communityScene.positions[i]))
            {
                best = distance;
                actor = i;
            }
        }
        if (actor >= 0)
        {
            if (journeyStage == JourneyStage::SettlementPlanReady && !communityScene.afraid[actor])
            {
                OpenConvoyConsent(actor);
            }
            else if (journeyStage >= JourneyStage::ConvoyGathering && ConvoyMember(actor))
            {
                OpenConvoyJourney();
            }
            else
            {
                OpenDialogue(TravelRoles[actor],
                    communityScene.afraid[actor] ? "공격한 사람과 지금 이동을 논의하지 않겠다."
                                                 : "이번 이동에는 참가하지 않고 기존 대기터에 남아 있다.");
            }
            return true;
        }
    }
    for (int i = 0; i < 7; ++i)
    {
        const auto& site = convoyJourney.sites[i];
        if (!site.placed || Distance(player, site.inspect) >= 2.2f || !map.ClearLine(player, site.inspect))
        {
            continue;
        }
        if (journeyStage < JourneyStage::SettlementPlanReady)
        {
            OpenStory(
                "행렬을 맞이할 자리", "행선지 협의안을 본대에 보고한 뒤 참가·수용·출발을 직접 확인한다.");
        }
        else
        {
            OpenConvoyJourney();
        }
        return true;
    }
    return false;
}

std::string LevelOne::ConvoyJourneyObjective() const
{
    switch (journeyStage)
    {
        case JourneyStage::SettlementPlanReady:
            return "참가 의사와 현지 임시 수용 확인 · 집결 표식에서 출발 준비";
        case JourneyStage::ConvoyGathering:
            return "참가자들이 집결 자리로 이동 중 · 들것 운반자 합류와 뒤처진 사람 기다리기";
        case JourneyStage::ConvoyTravel:
            return convoyJourney.leg == 1 ? "행렬과 함께 길가 휴식 자리로 이동 · E로 정지 가능"
                                          : "행렬과 함께 임시 체류지로 이동 · 뒤처진 사람과 위험 확인";
        case JourneyStage::ConvoyRest:
            return convoyJourney.plannedRest ? "행렬 휴식 · 8초 이상 쉰 뒤 가까이서 E → 1로 재출발"
                                             : "행렬 정지 · 위험·거리·참가자 상태 확인 후 E → 1로 재개";
        case JourneyStage::ConvoyArrival:
            return "현지 담당자에게 수용 상태 재확인 → 접수 자리에서 실제 도착자 등록";
        case JourneyStage::TemporaryStayReady:
            return "임시 체류지 도착 완료 · 최종 정착 조건과 새 불을 잇는 일은 다음 단계";
        default:
            return "먼저 행선지 협의안을 본대에 보고하기";
    }
}

Point LevelOne::ConvoyJourneyTarget() const
{
    const auto& convoy = convoyJourney;
    int region = convoy.candidate - 1;
    if (journeyStage == JourneyStage::SettlementPlanReady)
    {
        for (int actor = 0; actor < 8; ++actor)
        {
            if (communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
                !(convoy.answered & (1u << actor)))
            {
                return communityScene.positions[actor];
            }
        }
    }
    if (region >= 0 && region < 2)
    {
        bool needsHost = (journeyStage == JourneyStage::SettlementPlanReady && !ConvoyHostValid()) ||
                         (journeyStage == JourneyStage::ConvoyArrival && !convoy.arrivalHost);
        if (needsHost)
        {
            const auto& guide = settlementSurvey.guides[region];
            if (guide.placed && guide.health > 0 && !guide.afraid)
            {
                return guide.position;
            }
            int npc = namedNpcs[region == 0 ? 8 : 5];
            if (npc >= 0 && npcs[npc].health > 0)
            {
                return npcs[npc].position;
            }
        }
        if (journeyStage >= JourneyStage::ConvoyArrival)
        {
            return convoy.sites[2 + region * 3].inspect;
        }
    }
    if (journeyStage >= JourneyStage::ConvoyGathering)
    {
        for (int actor = 0; actor < 8; ++actor)
        {
            if (ConvoyMember(actor) && communityScene.health[actor] > 0)
            {
                return communityScene.positions[actor];
            }
        }
    }
    return convoy.sites[0].placed ? convoy.sites[0].inspect : communityScene.entrance;
}

bool LevelOne::DrawConvoyMember(Renderer& r, int actor)
{
    if (!ConvoyMember(actor))
    {
        return false;
    }
    const auto& convoy = convoyJourney;
    bool carriersAlive = communityScene.health[4] > 0 && communityScene.health[5] > 0;
    if (convoy.transport && !convoy.arrived && carriersAlive && communityScene.health[7] > 0 &&
        (actor == 4 || actor == 5))
    {
        return true;
    }
    Point feet = Project(communityScene.positions[actor]);
    bool walking = convoy.walking[actor];
    if (convoy.transport && actor == 7)
    {
        if (convoy.arrived || !carriersAlive)
        {
            r.ConvoyProp(feet, 6, convoy.facing[7]);
        }
        else
        {
            r.ConvoyActor(feet, 0, convoy.facing[7], walking, communityScene.ages[7], communityScene.gait[7]);
        }
    }
    else if (actor == 3 || actor == 6)
    {
        r.ConvoyActor(feet,
            actor == 3 ? 1 : 2,
            convoy.facing[actor],
            walking,
            communityScene.ages[actor],
            communityScene.gait[actor]);
    }
    else
    {
        return false;
    }
    if (Distance(player, communityScene.positions[actor]) < 12)
    {
        std::string label = actor == 7 && !convoy.arrived ? "[E] 두 운반자와 들것의 부상자"
                                                          : std::string("[E] ") + TravelRoles[actor];
        r.Text(feet.x - 60, feet.y - 90, label, {.91f, .86f, .72f}, .85f);
    }
    return true;
}

void LevelOne::DrawConvoyJourney(Renderer& r, int index)
{
    if (index < 0 || index >= 7)
    {
        return;
    }
    const auto& site = convoyJourney.sites[index];
    if (!site.placed)
    {
        return;
    }
    int region = index == 0 ? -1 : (index - 1) / 3;
    int asset =
        site.asset == 3 && convoyJourney.arrived && convoyJourney.candidate == region + 1 ? 4 : site.asset;
    r.ConvoyProp(Project(site.position), asset);
    if (Distance(player, site.inspect) < 10)
    {
        Point label = Project(site.inspect);
        bool close = Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
        const char* name = site.asset == 0   ? "출발 집결 표식"
                           : site.asset == 1 ? "행렬 휴식 자리"
                           : site.asset == 2 ? "임시 체류 접수"
                                             : "도착 후 생활 자리";
        r.Text(label.x - 65, label.y - 35, std::string(close ? "[E] " : "") + name, {.94f, .69f, .34f}, .85f);
    }
}

void LevelOne::BeginConvoyJourney()
{
    convoyJourney = ConvoyJourney{};
    if (!communityScene.placed)
    {
        return;
    }
    auto& convoy = convoyJourney;
    for (int slot = 0; slot < 7; ++slot)
    {
        int asset = slot == 0 ? 0 : (slot - 1) % 3 == 0 ? 1 : (slot - 1) % 3 == 1 ? 2 : 3;
        Point wanted = {communityScene.center.x + 25, communityScene.center.y - 12};
        if (slot > 0)
        {
            int region = (slot - 1) / 3;
            if (asset == 1)
            {
                const auto& path = departurePreparation.routes[region];
                if (path.empty())
                {
                    continue;
                }
                wanted = path[path.size() / 2];
            }
            else
            {
                const auto& target = settlementSurvey.sites[region][3];
                if (!target.placed)
                {
                    continue;
                }
                wanted = {target.position.x - 14, target.position.y + (asset - 2) * 9.f};
            }
        }
        auto bounds = ConvoyResources::PropBounds[asset];
        // 준비 전후 모델을 같은 바닥과 충돌 영역에 담음.
        if (asset == 3)
        {
            auto after = ConvoyResources::PropBounds[4];
            bounds.left = std::min(bounds.left, after.left);
            bounds.top = std::min(bounds.top, after.top);
            bounds.right = std::max(bounds.right, after.right);
            bounds.bottom = std::max(bounds.bottom, after.bottom);
        }
        float best = 1000000;
        Point chosen = wanted, inspection = wanted;
        auto anchor = ConvoyResources::Inspect[asset];
        std::vector<int> reachable;
        for (int cell : map.NearbyOpenCells(wanted, 35.f))
        {
            Point point = map.Center(cell);
            float distance = Distance(point, wanted);
            if (distance > 35.f || distance >= best || Distance(point, communityScene.center) < 18 ||
                (checkpoint.placed && Distance(point, checkpoint.center) < 20))
            {
                continue;
            }
            int village = slot <= 3 ? 4 : 3;
            bool free = asset < 2 || map.VillageAt(point) == village ||
                        (map.VillageAt(point) < 0 && Distance(point, map.Villages()[village].center) <
                                                         map.Villages()[village].radius + 25);
            free = free && (!warriorCamp.placed || Distance(point, warriorCamp.site) > 15) &&
                   (!lakeEncounter.placed || Distance(point, lakeEncounter.camp) > 20) &&
                   (caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 18);
            for (const auto& landmark : landmarks)
            {
                free = free && (!landmark.placed || Distance(point, landmark.position) > 10);
            }
            for (const auto& site : convoy.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& sites : settlementSurvey.sites)
            {
                for (const auto& site : sites)
                {
                    free = free && (!site.placed || Distance(point, site.position) > 8);
                }
            }
            for (const auto& npc : npcs)
            {
                free = free && Distance(point, npc.position) > 6 && Distance(point, npc.home) > 6;
                if (npc.dailyReady)
                {
                    for (Point stop : npc.dailySpots)
                    {
                        free = free && Distance(point, stop) > 6;
                    }
                }
            }
            for (Point story : storySites)
            {
                free = free && Distance(point, story) > 7;
            }
            for (const auto& activity : villageActivities)
            {
                free = free && (!activity.placed || Distance(point, activity.facility) > 7);
            }
            for (const auto& site : settlementCouncil.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& site : departurePreparation.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
            }
            for (const auto& path : departurePreparation.routes)
            {
                for (Point step : path)
                {
                    free = free && Distance(point, step) > 4;
                }
            }
            Point inspect = {point.x + anchor.x, point.y + anchor.y};
            free = free && map.CanOccupy(inspect);
            for (float y = bounds.top - 1; free && y <= bounds.bottom + 1; y += .5f)
            {
                for (float x = bounds.left - 1; x <= bounds.right + 1; x += .5f)
                {
                    Point sample = {point.x + x, point.y + y};
                    int index = map.Index(sample);
                    if (index < 0 || map.At(index) == LevelMap::Tile::Water || map.IsStructure(index) ||
                        map.GroundAt(index) == LevelMap::Tile::Dirt || !map.CanOccupy(sample))
                    {
                        free = false;
                        break;
                    }
                }
            }
            if (free && map.PlacementReachable(communityScene.entrance, inspect, reachable))
            {
                best = distance;
                chosen = point;
                inspection = inspect;
                break;
            }
        }
        if (best == 1000000)
        {
            continue;
        }
        auto& site = convoy.sites[slot];
        site.placed = true;
        site.position = chosen;
        site.inspect = inspection;
        site.asset = asset;
        // 교체 시 충돌을 중복 추가하지 않고 두 상태의 합집합을 처음에 한 번 등록함.
        for (int state = 0; state < ((asset == 3) ? 2 : 1); ++state)
        {
            int model = state == 0 ? asset : 4;
            auto span = ConvoyResources::Spans[model];
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = ConvoyResources::Collisions[span.first + i];
                map.PlaceStaticObstacle({chosen.x + box.x, chosen.y + box.y}, {box.hx, box.hy}, 0);
            }
        }
    }
    for (auto& enemy : enemies)
    {
        if (!enemy.dead && !enemy.caravanWolf && !enemy.lakeWolf && !enemy.settlementWolf &&
            enemy.villageThreat < 0 && enemy.towerGuard < 0 && !map.CanOccupy(enemy.position))
        {
            if (!RespawnEnemy(enemy))
            {
                enemy.dead = true;
            }
        }
    }
}
