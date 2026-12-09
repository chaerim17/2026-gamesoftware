#include "stdafx.h"
#include "LevelOne.h"

void LevelOne::AdvanceCommunityReunion()
{
    auto& scene = communityScene;
    if (!scene.placed)
    {
        return;
    }
    if (journeyStage == JourneyStage::PassageReady && scene.contacted)
    {
        journeyStage = JourneyStage::CaravanReunion;
        journal.push_back("본대 합류 · 외곽 대기터에서 구성원의 증언 또는 공동 이동 기록을 직접 확인했다.");
        journal.push_back("목표의 변화 · 사람을 찾는 데서 멈추지 않고, 함께 살아갈 조건을 알아내자.");
    }
    if (journeyStage == JourneyStage::CaravanReunion && scene.heardStories == 7u)
    {
        journeyStage = JourneyStage::CommunityCouncil;
        journal.push_back(
            "함께 정할 문제 · 본대는 스스로 피난해 왔고 정착 의견도 하나가 아니다. 조사할 순서를 정하되 최종 터전은 아직 결정하지 않는다.");
    }
}

void LevelOne::RecordCommunityStory(int actor, const std::string& source)
{
    if (!communityScene.placed || actor < 0 || actor >= 3)
    {
        return;
    }
    auto& scene = communityScene;
    bool firstContact = !scene.contacted;
    scene.contacted = true;
    if (firstContact)
    {
        NpcEvent("main_reunion", -1, -2, player, "귀환한 전사가 본대 대기터의 사정을 직접 확인했다.");
    }
    unsigned bit = 1u << actor;
    if (!(scene.heardStories & bit))
    {
        const char* facts[] = {
            "본대는 국가의 철수 뒤 스스로 피난했고, 다친 사람과 뒤따를 사람을 위해 캠프를 남겼다.",
            "재회에는 반가움과 원망이 함께 있다. 계곡으로 돌아가려는 의견과 지금 살 수 있는 다른 터전을 찾자는 의견이 나뉜다.",
            "재출발에는 식량·치료·안전한 길이 필요하다. 주인공은 대표 전사였지만 모두의 행선지를 혼자 정할 권한은 없다."};
        scene.heardStories |= bit;
        scene.storySources[actor] = source;
        journal.push_back(source + " · " + facts[actor]);
    }
    else if (source.find("직접 증언") != std::string::npos &&
             scene.storySources[actor].find("직접 증언") == std::string::npos)
    {
        scene.storySources[actor] = source;
        journal.push_back("직접 대조 · " + source + "으로 기록에서 읽은 사정을 다시 확인했다.");
    }
    AdvanceCommunityReunion();
    Save();
}

std::string LevelOne::CommunityReunionText(int actor) const
{
    const char* stories[] = {
        "돌아와 줘서 고맙다. 네가 전선에 있는 동안 우리도 여기서 사람들과 불씨를 지켰어.\n"
        "군대가 물러난 뒤 더 기다려서는 버틸 수 없었지. 함께 짐을 꾸려 스스로 떠났어.\n"
        "다친 이들과 뒤따를 사람을 위해 캠프를 남기고, 본대는 물자와 길 소식을 찾아 여기까지 왔어.\n\n"
        "첫 불의 계곡은 우리가 조상들의 이야기로 배운 희망이야. 하지만 지금도 살 만한지는 확인하지 못했어.",
        "살아서 돌아왔구나. 반가워. 그렇지만 기다리는 동안 우리가 잃은 것도 알아줬으면 해.\n"
        "네가 우리를 지키려고 전쟁에 갔다는 건 알아. 그래도 돌아오지 않는 사람을 기다리는 일은 길었어.\n\n"
        "어떤 사람은 끝까지 계곡에 가고 싶어 해. 나는 조상의 땅이라는 말만 믿고 또 떠나기 두려워.\n"
        "다른 곳에라도 안전하게 살 수 있다면 그 조건도 알아봤으면 해. 재회했다고 마음의 문제가 다 끝난 건 아니야.",
        "지금 멈춘 건 다음 길을 준비해야 해서야. 식량이 필요하고, 다친 사람은 치료와 쉴 자리가 필요해.\n"
        "사람들을 움직이기 전에 안전한 길과 받아 줄 곳이 있는지도 알아야 하지.\n\n"
        "네가 돌아온 전사라는 건 알아. 그렇다고 우리 모두의 행선지를 혼자 정할 수는 없어.\n"
        "계곡과 다른 터전의 물·먹을거리·거주 조건을 직접 살펴 와 줘. 그다음 함께 판단하자."};
    if (actor < 0 || actor >= 3)
    {
        return "";
    }
    return std::string(stories[actor]) + "\n\n" + JourneyObjective();
}

void LevelOne::ReadCommunityRecord()
{
    auto& scene = communityScene;
    if (journeyStage == JourneyStage::JourneyComplete)
    {
        OpenSettledEpilogue();
        return;
    }
    if (journeyStage >= JourneyStage::TemporaryStayReady)
    {
        OpenSettlementFinale();
        return;
    }
    if (journeyStage >= JourneyStage::SettlementPlanReady)
    {
        OpenConvoyJourney();
        return;
    }
    if (journeyStage >= JourneyStage::DepartureReady)
    {
        OpenSettlementCouncil();
        return;
    }
    if (journeyStage >= JourneyStage::JourneyPreparation)
    {
        ReportDeparturePreparation(false);
        return;
    }
    if (journeyStage == JourneyStage::SurveyReturn || journeyStage == JourneyStage::JourneyPreparation)
    {
        ReportSettlementSurvey(false);
        return;
    }
    if (journeyStage == JourneyStage::CommunityCouncil || journeyStage == JourneyStage::SettlementSurvey)
    {
        OpenCommunityCouncil();
        return;
    }
    // 작성 당시의 공동 기록. 사망·부재·경계 중인 사람의 현재 동의를 대신하지 않음.
    RecordCommunityStory(0, "공동 이동 기록 · 피난 경위");
    RecordCommunityStory(1, "공동 이동 기록 · 출발 전 나눈 정착 의견");
    RecordCommunityStory(2, "공동 이동 기록 · 재출발에 필요한 조건");
    OpenStory("본대의 공동 이동 기록",
        "고향의 불씨 표식 아래 피난 경위와 출발 전 나눈 의견이 적혀 있다.\n"
        "국가가 물러난 뒤 본대는 스스로 떠났고, 다친 사람과 뒤따를 사람을 위해 캠프를 남겼다.\n\n"
        "계곡으로 돌아가자는 의견과 다른 안전한 터전도 찾자는 의견이 함께 남아 있다.\n"
        "재출발에는 식량·치료·안전한 길, 그리고 실제로 머물 곳의 조건 확인이 필요하다.\n\n"
        "이 기록은 지금 살아 있는 사람과의 대화나 동의를 대신하지 않는다.\n\n" +
            JourneyObjective());
}

void LevelOne::OpenCommunityCouncil()
{
    if (!communityScene.placed || communityScene.heardStories != 7u ||
        (journeyStage != JourneyStage::CommunityCouncil && journeyStage != JourneyStage::SettlementSurvey))
    {
        return;
    }
    bool unavailable = false;
    for (int i = 0; i < 3; ++i)
    {
        unavailable = unavailable || communityScene.health[i] <= 0 || communityScene.afraid[i];
    }
    std::string text = "돌아온 사람을 반기는 마음과 오래 기다린 원망은 함께 남아 있다.\n"
                       "본대는 구출만 기다린 사람들이 아니며, 다음 터전에 대한 생각도 하나가 아니다.\n\n"
                       "계곡에는 실제로 물과 경작지, 함께 살 조건이 있는지 살펴야 한다.\n"
                       "갈림길 정착지 같은 대안 터전도 받아 줄 조건과 부담을 알아봐야 한다.\n\n"
                       "네가 먼저 조사할 곳을 정하자. 본대 전체의 이주 결정이나 명령은 아니다.\n"
                       "1  계곡의 현실부터 살펴보고 돌아오겠다\n"
                       "2  갈림길 정착지의 수용 조건부터 알아보겠다\n\n";
    text +=
        unavailable
            ? "지금 대화할 수 없는 사람도 있다. 기록으로 알아낸 사실이 그들의 용서나 동의까지 뜻하지는 않는다."
            : "들은 의견과 기록을 바탕으로 네가 맡을 조사를 정한다. 최종 터전은 결과를 가져와 함께 이야기해야 한다.";
    OpenStory("함께 살아갈 조건", text);
    choosingRoute = false;
    choosingCouncil = true;
    npcRelationshipPanel = false;
}

void LevelOne::ChooseCommunitySurvey(int choice)
{
    auto& scene = communityScene;
    if (!choosingCouncil || !scene.placed || scene.heardStories != 7u || choice < 1 || choice > 2 ||
        (journeyStage != JourneyStage::CommunityCouncil && journeyStage != JourneyStage::SettlementSurvey))
    {
        return;
    }
    bool nearby = Distance(player, scene.entrance) < 1.8f && map.ClearLine(player, scene.entrance);
    for (unsigned i = 0; i < 3; ++i)
    {
        nearby = nearby ||
                 (scene.health[i] > 0 && !scene.afraid[i] && Distance(player, scene.positions[i]) < 2.4f &&
                     map.ClearLine(player, scene.positions[i]));
    }
    if (!nearby)
    {
        return;
    }
    bool changed = scene.surveyFirst != choice || journeyStage != JourneyStage::SettlementSurvey;
    scene.surveyFirst = choice;
    journeyStage = JourneyStage::SettlementSurvey;
    AdvanceSettlementSurvey();
    if (changed)
    {
        std::string plan = choice == 1 ? "계곡의 물·경작지·기존 주민의 생활 조건부터 살펴본다."
                                       : "갈림길 정착지가 사람들을 받아 줄 조건과 부담부터 알아본다.";
        journal.push_back("조사 약속 · " + plan + " 다른 후보도 확인하고 조사 결과를 가져오겠다고 정했다.");
        NpcEvent("community_plan", -1, -2, player, "귀환한 전사가 정착 후보를 직접 조사하겠다고 밝혔다.");
    }
    Save();
    OpenStory("다시 길을 나설 이유",
        "찾던 사람들의 사정을 확인했다. 이제는 어떻게 함께 살아갈지 알아볼 차례다.\n\n"
        "먼저 현지 사정을 보고, 알아낸 것을 가지고 돌아오자.\n"
        "어느 곳을 먼저 살피든 다른 후보를 포기하거나 다른 사람들의 이주를 결정한 것은 아니다.\n\n" +
            JourneyObjective() + "\n\n조사 순서를 바꾸고 싶으면 대기터의 공동 기록을 다시 확인할 수 있다.");
}
