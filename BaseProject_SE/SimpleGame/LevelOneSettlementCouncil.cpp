#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/CouncilLayout.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* CouncilRegions[] = {"첫 불의 계곡", "갈림길 정착지"};
    const char* CouncilTerms[] = {
        "물 이용과 추가 분배", "경작지 사용권", "임시 거주 범위", "공동 작업과 부담"};
    const char* CouncilRoles[] = {"불씨 담당자",
        "귀환을 기다린 사람",
        "생활 담당자",
        "노년 구성원",
        "짐꾼",
        "젊은 구성원",
        "앉아서 쉬는 부상자",
        "누워 쉬는 부상자"};
}

bool LevelOne::SettlementOpinionsReady() const
{
    for (int actor = 0; actor < 8; ++actor)
    {
        bool available = communityScene.health[actor] > 0 && !communityScene.afraid[actor];
        unsigned bit = 1u << actor;
        if (available ? !(settlementCouncil.heard & bit) : !(settlementCouncil.unavailable & bit))
        {
            return false;
        }
    }
    return communityScene.placed;
}

bool LevelOne::AtSettlementCouncil() const
{
    if (!communityScene.placed)
    {
        return false;
    }
    if (Distance(player, communityScene.entrance) < 1.8f && map.ClearLine(player, communityScene.entrance))
    {
        return true;
    }
    for (int slot = 0; slot < 2; ++slot)
    {
        const auto& site = settlementCouncil.sites[slot];
        if (site.placed && Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect))
        {
            return true;
        }
    }
    return communityScene.health[2] > 0 && !communityScene.afraid[2] &&
           Distance(player, communityScene.positions[2]) < 2.4f &&
           map.ClearLine(player, communityScene.positions[2]);
}

void LevelOne::HearSettlementOpinion(int actor)
{
    if (journeyStage < JourneyStage::DepartureReady || actor < 0 || actor >= 8 ||
        communityScene.health[actor] <= 0 || communityScene.afraid[actor] ||
        Distance(player, communityScene.positions[actor]) >= 2.4f ||
        !map.ClearLine(player, communityScene.positions[actor]))
    {
        return;
    }
    const char* opinions[] = {
        "계곡의 불을 다시 잇고 싶다. 그래도 그곳에서 살아온 사람들의 물과 밭을 빼앗아서는 안 돼.",
        "계곡이라는 이름만 믿고 또 떠나고 싶지는 않아. 여기서 머물 조건도 같은 무게로 보자.",
        "준비한 식량은 짧은 이동 몫이야. 물 분배와 작업 부담, 머물 범위를 구체적으로 확인해야 해.",
        "오랜 길은 몸에 부담이 된다. 쉼과 짐을 나눌 방법이 필요해. 전승만으로 서두르지는 말자.",
        "짐은 묶었지만 무게가 사라진 건 아니야. 사람마다 들 수 있는 양을 나누고 쉬어 가야 해.",
        "내가 걸을 수 있다고 모두 같은 속도로 갈 수는 없어. 뒤처지는 사람을 남기지 않는 계획이 좋아.",
        "이동 치료 도구를 챙겼다는 건 들었어. 그래도 아픈 몸으로 언제 출발할지는 나와 다시 확인해 줘.",
        "지금은 누워 쉬어야 해. 기록에 준비됐다고 적혀도 나까지 바로 걸을 수 있다는 뜻은 아니야."};
    unsigned bit = 1u << actor;
    if (!(settlementCouncil.heard & bit))
    {
        settlementCouncil.heard |= bit;
        journal.push_back(std::string(CouncilRoles[actor]) + "의 직접 의견 · " + opinions[actor]);
        Save();
    }
    settlementCouncil.unavailable &= ~bit;
    if (actor < 6)
    {
        communityScene.clips[actor] = 2;
        communityScene.ages[actor] = 0;
    }
    if (actor == 2 && journeyStage >= JourneyStage::SettlementNegotiation &&
        settlementCouncil.candidate > 0 && settlementCouncil.accepted[settlementCouncil.candidate - 1])
    {
        ReportSettlementPlan(true);
        return;
    }
    OpenStory(CouncilRoles[actor],
        std::string(opinions[actor]) + "\n\n의견을 들었다고 출발 동의나 관계 회복까지 얻은 것은 아니다.\n\n" +
            SettlementCouncilObjective());
    surveyReportPanel = true;
}

std::string LevelOne::SettlementCouncilText() const
{
    const auto& council = settlementCouncil;
    std::string text = "본대 의견 · ";
    int heard = 0, unknown = 0;
    for (int actor = 0; actor < 8; ++actor)
    {
        bool available = communityScene.health[actor] > 0 && !communityScene.afraid[actor];
        heard += available && (council.heard & (1u << actor)) ? 1 : 0;
        unknown += !available ? 1 : 0;
    }
    text += "현재 대화 가능자 중 " + std::to_string(heard) + "명에게 직접 확인 / 현재 의견 미확인 " +
            std::to_string(unknown) + "명\n";
    text += council.candidate > 0 ? std::string("협의할 후보: ") + CouncilRegions[council.candidate - 1]
                                  : "협의할 후보: 아직 정하지 않음";
    if (council.candidate > 0)
    {
        int region = council.candidate - 1;
        for (int term = 0; term < 4; ++term)
        {
            unsigned bit = 1u << term;
            text += "\n" + std::string(CouncilTerms[term]) + ": " +
                    (!(council.terms[region] & bit)           ? "미확인"
                        : (council.directTerms[region] & bit) ? "현지 설명"
                                                              : "게시된 제안");
        }
    }
    text += "\n행선지 협의안이다. 전원 출발 동의·영구 정착 허가는 아니다.";
    return text;
}

void LevelOne::OpenSettlementCouncil()
{
    if (journeyStage < JourneyStage::DepartureReady || !AtSettlementCouncil())
    {
        return;
    }
    for (int actor = 0; actor < 8; ++actor)
    {
        unsigned bit = 1u << actor;
        if (communityScene.health[actor] <= 0 || communityScene.afraid[actor])
        {
            if (!(settlementCouncil.unavailable & bit))
            {
                journal.push_back(
                    std::string(CouncilRoles[actor]) +
                    " · 현재 의견을 확인할 수 없다. 이전 기록은 이 사람의 동의를 대신하지 않는다.");
            }
            settlementCouncil.unavailable |= bit;
        }
        else
        {
            settlementCouncil.unavailable &= ~bit;
        }
    }
    OpenStory("함께 정할 행선지",
        SettlementCouncilText() +
            "\n\n1  계곡의 임시 체류 조건을 협의하겠다\n"
            "2  갈림길 정착지의 임시 체류 조건을 협의하겠다\n"
            "3  확인한 조건을 공동 기록에 보고한다\n\n"
            "대화 가능한 구성원의 의견을 먼저 듣자. 다른 후보로 바꾸면 다시 보고해야 한다.");
    settlementCouncil.menu = 1;
    surveyReportPanel = true;
}

bool LevelOne::SettlementSpeakerPresent(int region, int speaker) const
{
    if (region < 0 || region > 1)
    {
        return false;
    }
    if (speaker == -2)
    {
        const auto& site = settlementCouncil.sites[2 + region * 2];
        return site.placed && Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
    }
    if (speaker == -1)
    {
        const auto& guide = settlementSurvey.guides[region];
        return guide.placed && guide.health > 0 && !guide.afraid && Distance(player, guide.position) < 2.4f &&
               map.ClearLine(player, guide.position);
    }
    if (speaker != namedNpcs[region == 0 ? 8 : 5] || speaker < 0 || speaker >= static_cast<int>(npcs.size()))
    {
        return false;
    }
    const auto& npc = npcs[speaker];
    auto relation = npc.relations.find(-1);
    return npc.health > 0 && (relation == npc.relations.end() || relation->second >= -10) &&
           map.VillageAt(npc.position) == (region == 0 ? 4 : 3) && Distance(player, npc.position) < 2.4f &&
           map.ClearLine(player, npc.position);
}

void LevelOne::OpenSettlementNegotiation(int region, int speaker)
{
    if (journeyStage < JourneyStage::DepartureReady || !SettlementSpeakerPresent(region, speaker))
    {
        return;
    }
    OpenStory(std::string(CouncilRegions[region]) + "의 임시 체류 협의",
        "수원과 밭에는 기존 사용자가 있고, 빈 깔개도 본대 전체의 입주 허가는 아니다.\n"
        "물 추가 분배·밭 사용·임시 체류 범위·공동 작업 부담을 따로 확인한다.\n\n"
        "1  물 이용과 추가 분배\n2  경작지 사용권\n3  임시 거주 범위\n4  공동 작업과 부담\n"
        "5  확인한 네 조건을 본대에 가져가겠다\n\n" +
            std::string(speaker == -2
                            ? "게시된 제안이다. 지금 주민에게 답변이나 수용 동의를 받은 것은 아니다."
                            : "현지 인물의 설명이다. 그 사람의 설명을 주민 전원의 허가로 확대하지 않는다.") +
            "\n협의할 후보를 정한 뒤에 조건 확인을 기록할 수 있다.");
    settlementCouncil.menu = 2;
    settlementCouncil.menuRegion = region;
    settlementCouncil.speaker = speaker;
    surveyReportPanel = true;
}

void LevelOne::ChooseSettlementCouncil(int action)
{
    auto& council = settlementCouncil;
    if (journeyStage < JourneyStage::DepartureReady)
    {
        return;
    }
    if (journeyStage >= JourneyStage::ConvoyGathering)
    {
        return;
    }
    if (council.menu == 1)
    {
        if (!AtSettlementCouncil())
        {
            return;
        }
        if (action == 3)
        {
            ReportSettlementPlan(false);
            return;
        }
        if (action != 1 && action != 2)
        {
            return;
        }
        if (!SettlementOpinionsReady())
        {
            Notice("대화 가능한 본대 구성원의 의견을 먼저 직접 확인하세요.");
            return;
        }
        if (council.candidate != action)
        {
            council.candidate = action;
            ResetConvoyPlan();
            council.reportKnown = council.reportedDirect = false;
            journeyStage = JourneyStage::SettlementNegotiation;
            journal.push_back(std::string("행선지 협의안 · ") + CouncilRegions[action - 1] +
                              "의 조건을 본대에 가져오기로 했다. 전체 이주 명령이나 입주 결정은 아니다.");
            Save();
        }
        panel = Panel::None;
        council.menu = 0;
        ClearInput();
        Notice("선택한 후보지의 협의 기록 또는 현지 인물을 찾아 조건을 확인하세요.");
        return;
    }
    int region = council.menuRegion, speaker = council.speaker;
    if (council.menu != 2 || region < 0 || region > 1 || !SettlementSpeakerPresent(region, speaker))
    {
        return;
    }
    if (council.candidate != region + 1 || journeyStage < JourneyStage::SettlementNegotiation)
    {
        Notice("본대 논의 자리에서 먼저 협의할 후보를 정하세요.");
        return;
    }
    if (action == 5)
    {
        if (council.terms[region] != 15u)
        {
            Notice("물·경작·거주·공동 작업 네 조건을 각각 확인하세요.");
            return;
        }
        if (!council.accepted[region])
        {
            council.accepted[region] = true;
            journal.push_back(std::string(CouncilRegions[region]) +
                              " · 네 조건을 본대에서 검토할 협의안으로 묶었다. 체류 허가증은 아니다.");
            Save();
        }
        OpenStory("본대에 가져갈 조건",
            SettlementCouncilText() + "\n\n본대 생활 담당자 또는 공동 논의 기록에 돌아가 보고하자.");
        surveyReportPanel = true;
        return;
    }
    if (action < 1 || action > 4)
    {
        return;
    }
    const char* details[2][4] = {
        {"기존 취수와 분배를 우선한다. 추가 사용 몫과 수로 보수 부담은 주민과 다시 정해야 한다.",
            "경작 중인 밭은 기존 사용자의 땅이다. 휴경지도 소유와 이용 조건을 확인하기 전에는 경작하지 않는다.",
            "표시한 공간은 임시 대기 범위의 제안이다. 집·깔개를 점유하거나 본대 전체가 입주할 권리는 생기지 않는다.",
            "물길과 생활 시설 보수에 협력하는 방안을 검토한다. 사람별 노동 부담과 참여 여부는 별도 합의가 필요하다."},
        {"기존 주민의 물 이용을 우선하며 추가 인원의 물 몫은 별도로 조율한다.",
            "현재 쓰는 밭과 생활 구역을 침범하지 않는다. 식량 교환과 경작 허가는 서로 다른 문제다.",
            "짐과 깔개를 놓을 임시 대기 구역을 검토할 수 있다. 이를 영구 거주나 전원 수용으로 해석하지 않는다.",
            "목재·가죽 공동 작업의 협력 가능성을 확인한다. 작업량과 휴식·돌봄 부담은 본대 구성원과 다시 논의한다."}};
    int term = action - 1;
    unsigned bit = 1u << term;
    bool direct = speaker != -2;
    std::string source = speaker == -2   ? "현지에 게시된 임시 체류 제안"
                         : speaker == -1 ? "현장 안내 주민의 직접 설명"
                                         : npcs[speaker].name + "의 직접 설명";
    if (!(council.terms[region] & bit) || (direct && !(council.directTerms[region] & bit)))
    {
        council.terms[region] |= bit;
        if (direct)
        {
            council.directTerms[region] |= bit;
        }
        council.sources[region][term] = source;
        ResetConvoyPlan();
        council.accepted[region] = false;
        council.reportKnown = council.reportedDirect = false;
        if (journeyStage == JourneyStage::SettlementPlanReady)
        {
            journeyStage = JourneyStage::SettlementNegotiation;
        }
        journal.push_back(std::string(CouncilRegions[region]) + " · " + CouncilTerms[term] + " · " + source);
        Save();
    }
    OpenStory(CouncilTerms[term],
        source + "\n\n" + details[region][term] +
            "\n\n1 물 / 2 경작 / 3 거주 / 4 공동 작업 / 5 본대에 가져가기\n\n" + SettlementCouncilText());
    council.menu = 2;
    council.menuRegion = region;
    council.speaker = speaker;
    surveyReportPanel = true;
}

void LevelOne::ReportSettlementPlan(bool direct)
{
    auto& council = settlementCouncil;
    if (journeyStage < JourneyStage::DepartureReady || !AtSettlementCouncil())
    {
        return;
    }
    bool atActor = communityScene.health[2] > 0 && !communityScene.afraid[2] &&
                   Distance(player, communityScene.positions[2]) < 2.4f &&
                   map.ClearLine(player, communityScene.positions[2]);
    if (direct && !atActor)
    {
        return;
    }
    if (!direct)
    {
        bool atRecord = Distance(player, communityScene.entrance) < 1.8f &&
                        map.ClearLine(player, communityScene.entrance);
        for (int slot = 0; slot < 2; ++slot)
        {
            const auto& site = council.sites[slot];
            atRecord = atRecord || (site.placed && Distance(player, site.inspect) < 2.2f &&
                                       map.ClearLine(player, site.inspect));
        }
        if (!atRecord)
        {
            Notice("기록으로 보고하려면 본대 공동 기록이나 논의 자리에서 확인하세요.");
            return;
        }
    }
    if (!SettlementOpinionsReady() || council.candidate == 0 || council.terms[council.candidate - 1] != 15u ||
        !council.accepted[council.candidate - 1])
    {
        OpenSettlementCouncil();
        Notice("본대 의견과 선택한 후보지의 네 조건을 확인한 뒤 돌아와 보고하세요.");
        return;
    }
    if (!council.reportKnown || (direct && !council.reportedDirect))
    {
        journal.push_back(
            std::string("행선지 협의안 보고 · ") + CouncilRegions[council.candidate - 1] +
            (direct ? "의 조건을 생활 담당자에게 직접 전달했다." : "의 조건을 공동 기록에 남겼다."));
        NpcEvent("settlement_plan",
            -1,
            -2,
            player,
            direct ? "본대에 행선지 협의안을 직접 보고" : "공동 기록에 행선지 협의안을 남김");
    }
    council.reportKnown = true;
    council.reportedDirect = council.reportedDirect || direct;
    journeyStage = JourneyStage::SettlementPlanReady;
    Save();
    OpenStory("행선지와 체류 조건 정리",
        SettlementCouncilText() +
            "\n\n협의안을 본대에 가져왔다. 다음에는 실제 이동 참가와 출발 시점, 현지 수용 여부를 확인해야 한다.");
    surveyReportPanel = true;
}

bool LevelOne::InteractSettlementCouncil()
{
    if (journeyStage >= JourneyStage::ConvoyGathering)
    {
        return false;
    }
    if (journeyStage >= JourneyStage::DepartureReady)
    {
        for (int region = 0; region < 2; ++region)
        {
            // 협의가 필요한 후보만 가로채고, 직접 확인·정리 후에는 기존 인물 의뢰를 다시 이용함.
            if (settlementCouncil.candidate != region + 1 ||
                (settlementCouncil.directTerms[region] == 15u && settlementCouncil.accepted[region]))
            {
                continue;
            }
            int npc = namedNpcs[region == 0 ? 8 : 5];
            if (SettlementSpeakerPresent(region, npc))
            {
                OpenSettlementNegotiation(region, npc);
                return true;
            }
            if (SettlementSpeakerPresent(region, -1))
            {
                OpenSettlementNegotiation(region, -1);
                return true;
            }
        }
    }
    for (int slot = 0; slot < 6; ++slot)
    {
        const auto& site = settlementCouncil.sites[slot];
        if (!site.placed || Distance(player, site.inspect) >= 2.2f || !map.ClearLine(player, site.inspect))
        {
            continue;
        }
        if (journeyStage < JourneyStage::DepartureReady)
        {
            OpenStory(
                "터전을 논의할 자리", "이동 준비 결과를 보고한 뒤 본대의 의견과 현지 조건을 대조할 수 있다.");
        }
        else if (slot < 2)
        {
            OpenSettlementCouncil();
        }
        else if (slot % 2 == 0)
        {
            OpenSettlementNegotiation((slot - 2) / 2, -2);
        }
        else
        {
            OpenStory("임시 체류 범위의 제안",
                "말뚝 안은 검토할 임시 대기 범위를 표시한다. 지금 사람이 입주하거나 짐을 옮기지는 않는다.\n"
                "주민의 이용권과 본대의 이동 부담을 확인하기 전에는 점유할 수 없다.");
        }
        return true;
    }
    return false;
}

Point LevelOne::SettlementCouncilTarget() const
{
    const auto& council = settlementCouncil;
    for (int actor = 0; actor < 8; ++actor)
    {
        if (communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
            !(council.heard & (1u << actor)))
        {
            return communityScene.positions[actor];
        }
    }
    if (council.candidate > 0 && journeyStage == JourneyStage::SettlementNegotiation &&
        !council.accepted[council.candidate - 1])
    {
        int region = council.candidate - 1;
        const auto& site = council.sites[2 + region * 2];
        if (site.placed)
        {
            return site.inspect;
        }
        const auto& guide = settlementSurvey.guides[region];
        if (guide.placed && guide.health > 0 && !guide.afraid)
        {
            return guide.position;
        }
        int npc = namedNpcs[region == 0 ? 8 : 5];
        if (npc >= 0 && npcs[npc].health > 0 && map.VillageAt(npcs[npc].position) == (region == 0 ? 4 : 3))
        {
            return npcs[npc].position;
        }
    }
    return communityScene.entrance;
}

std::string LevelOne::SettlementCouncilObjective() const
{
    if (!SettlementOpinionsReady())
    {
        return "본대 구성원의 현재 의견 듣기 · 부재·경계는 논의 자리에서 별도 기록";
    }
    if (settlementCouncil.candidate == 0)
    {
        return "본대 논의 자리에서 협의할 행선지 선택하기 · 1 계곡 / 2 갈림길";
    }
    if (journeyStage == JourneyStage::SettlementPlanReady)
    {
        return "행선지 협의안 보고 완료 · 이동 참가·출발 시점·현지 수용 여부 확인이 남음";
    }
    if (!settlementCouncil.accepted[settlementCouncil.candidate - 1])
    {
        return std::string(CouncilRegions[settlementCouncil.candidate - 1]) +
               "에서 물·경작·거주·공동 작업 조건 확인 후 5번으로 정리";
    }
    return "본대 생활 담당자 또는 공동 논의 기록에 행선지 협의안 보고하기";
}

void LevelOne::DrawSettlementCouncil(Renderer& r, int index)
{
    if (index < 0 || index >= 6)
    {
        return;
    }
    const auto& site = settlementCouncil.sites[index];
    if (!site.placed)
    {
        return;
    }
    int asset = site.asset;
    if (asset == 2 && settlementCouncil.accepted[(index - 2) / 2])
    {
        asset = 4;
    }
    r.CouncilProp(Project(site.position), asset);
    if (Distance(player, site.inspect) < 10)
    {
        Point label = Project(site.inspect);
        bool close = Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
        const char* name = index == 0       ? "본대 논의 자리"
                           : index == 1     ? "행선지 비교 표식"
                           : index % 2 == 0 ? "임시 체류 협의 기록"
                                            : "임시 체류 범위 제안";
        r.Text(label.x - 65, label.y - 35, std::string(close ? "[E] " : "") + name, {.94f, .69f, .34f}, .85f);
    }
}

void LevelOne::BeginSettlementCouncil()
{
    settlementCouncil = SettlementCouncil{};
    if (!communityScene.placed)
    {
        return;
    }
    auto& council = settlementCouncil;
    for (int slot = 0; slot < 6; ++slot)
    {
        int asset = slot < 2 ? slot : slot % 2 == 0 ? 2 : 3;
        Point wanted = {communityScene.center.x - 23, communityScene.center.y + slot * 8.f};
        if (slot >= 2)
        {
            const auto& target = settlementSurvey.sites[(slot - 2) / 2][3];
            if (!target.placed)
            {
                continue;
            }
            wanted = {target.position.x + 9, target.position.y + (slot % 2) * 8.f};
        }
        auto bounds = CouncilResources::PropBounds[asset];
        // 준비 전후 모델을 같은 바닥과 충돌 영역에 담음.
        if (asset == 2)
        {
            auto after = CouncilResources::PropBounds[4];
            bounds.left = std::min(bounds.left, after.left);
            bounds.top = std::min(bounds.top, after.top);
            bounds.right = std::max(bounds.right, after.right);
            bounds.bottom = std::max(bounds.bottom, after.bottom);
        }
        float best = 1000000;
        Point chosen = wanted, inspection = wanted;
        auto anchor = CouncilResources::Inspect[asset];
        std::vector<int> reachable;
        for (int cell : map.NearbyOpenCells(wanted, slot < 2 ? 35.f : 25.f))
        {
            Point point = map.Center(cell);
            float distance = Distance(point, wanted);
            if (distance > (slot < 2 ? 35.f : 25.f) || distance >= best ||
                Distance(point, communityScene.center) < 18 ||
                (checkpoint.placed && Distance(point, checkpoint.center) < 20))
            {
                continue;
            }
            int village = slot < 4 ? 4 : 3;
            bool free = slot < 2 || map.VillageAt(point) == village ||
                        (map.VillageAt(point) < 0 && Distance(point, map.Villages()[village].center) <
                                                         map.Villages()[village].radius + 20);
            free = free && (!warriorCamp.placed || Distance(point, warriorCamp.site) > 15) &&
                   (!lakeEncounter.placed || Distance(point, lakeEncounter.camp) > 20) &&
                   (caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 18);
            for (const auto& landmark : landmarks)
            {
                free = free && (!landmark.placed || Distance(point, landmark.position) > 10);
            }
            for (const auto& site : council.sites)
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
        auto& site = council.sites[slot];
        site.placed = true;
        site.position = chosen;
        site.inspect = inspection;
        site.asset = asset;
        // 교체 시 충돌을 중복 추가하지 않고 두 상태의 합집합을 처음에 한 번 등록함.
        for (int state = 0; state < ((asset == 2) ? 2 : 1); ++state)
        {
            int model = state == 0 ? asset : 4;
            auto span = CouncilResources::Spans[model];
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = CouncilResources::Collisions[span.first + i];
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
