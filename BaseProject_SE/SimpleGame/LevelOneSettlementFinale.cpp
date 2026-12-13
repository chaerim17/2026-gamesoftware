#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/FinaleLayout.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* FinalRoles[] = {"불씨 담당자",
        "귀환을 기다린 사람",
        "생활 담당자",
        "노년 구성원",
        "짐꾼",
        "젊은 구성원",
        "앉아서 쉬는 부상자",
        "누워 쉬는 부상자"};
    const char* FinalTerms[] = {"물과 생활 분배", "경작과 기존 이용권", "머물 공간", "공동 작업·돌봄 부담"};
}

bool LevelOne::AtFinaleSite(int slot) const
{
    int region = convoyJourney.candidate - 1;
    if (region < 0 || region > 1 || slot < 0 || slot >= 5)
    {
        return false;
    }
    const auto& site = settlementFinale.sites[region * 5 + slot];
    return site.placed && Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
}

bool LevelOne::AtFinalePerson(int actor) const
{
    return actor >= 0 && actor < 8 && communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
           Distance(player, communityScene.positions[actor]) < 2.4f &&
           map.ClearLine(player, communityScene.positions[actor]);
}

bool LevelOne::FinalePeopleReady() const
{
    if (!convoyJourney.arrived)
    {
        return false;
    }
    for (int actor = 0; actor < 8; ++actor)
    {
        if (ConvoyMember(actor) && communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
            !(settlementFinale.answered & (1u << actor)))
        {
            return false;
        }
    }
    return true;
}

bool LevelOne::FinaleHostValid() const
{
    int region = convoyJourney.candidate - 1, speaker = settlementFinale.hostSpeaker;
    if (region < 0 || region > 1 || settlementFinale.hostSource.empty())
    {
        return false;
    }
    if (speaker == -1)
    {
        const auto& guide = settlementSurvey.guides[region];
        return guide.placed && guide.health > 0 && !guide.afraid;
    }
    if (speaker < 0 || speaker >= static_cast<int>(npcs.size()) || speaker != namedNpcs[region == 0 ? 8 : 5])
    {
        return false;
    }
    auto trust = npcs[speaker].relations.find(-1);
    return npcs[speaker].health > 0 && map.VillageAt(npcs[speaker].position) == (region == 0 ? 4 : 3) &&
           (trust == npcs[speaker].relations.end() || trust->second >= -10);
}

std::string LevelOne::SettlementFinaleText() const
{
    int living = 0, settled = 0, waiting = 0, unknown = 0, lost = 0;
    for (int actor = 0; actor < 8; ++actor)
    {
        if (!ConvoyMember(actor))
        {
            continue;
        }
        if (communityScene.health[actor] <= 0)
        {
            ++lost;
        }
        else
        {
            ++living;
            if (communityScene.afraid[actor] || !(settlementFinale.answered & (1u << actor)))
            {
                ++unknown;
            }
            else if (settlementFinale.settlers & (1u << actor))
            {
                ++settled;
            }
            else
            {
                ++waiting;
            }
        }
    }
    std::string text =
        std::string("머무는 터전: ") + (convoyJourney.candidate == 1 ? "첫 불의 계곡" : "갈림길 정착지") +
        "\n실제 도착 명단 중 생존 " + std::to_string(living) + " / 이후 사망 " + std::to_string(lost) +
        "\n함께 살아볼 답변 " + std::to_string(settled) + " / 임시 체류 " + std::to_string(waiting) +
        " / 현재 미확인 " + std::to_string(unknown);
    text += "\n현지 생활 약속: " + std::string(settlementFinale.hostTerms == 15u && FinaleHostValid()
                                                   ? "네 조건 대면 확인"
                                                   : "대면 확인 필요");
    text +=
        "\n불씨: " + std::string(settlementFinale.emberSource == 1   ? "고향의 불씨를 나누어 받음"
                                 : settlementFinale.emberSource == 2 ? "보존 확인 없이 새 불을 피우기로 선택"
                                                                     : "전달 경위 미확인");
    text += "\n생활 정리: " + std::string(settlementFinale.lifeReady ? "마침" : "남음") + " / 화덕: " +
            (settlementFinale.fire == 3     ? "안정된 불"
                : settlementFinale.fire > 0 ? "불을 살피는 중"
                                            : "점화 전");
    return text;
}

void LevelOne::OpenFinalePerson(int actor)
{
    if (journeyStage < JourneyStage::TemporaryStayReady || !AtFinalePerson(actor))
    {
        return;
    }
    if (journeyStage == JourneyStage::JourneyComplete)
    {
        OpenSettlementFinale();
        return;
    }
    std::string text =
        ConvoyMember(actor)
            ? "여기까지 온 일과 앞으로 함께 살겠다는 답은 다르다. 내 몸과 사정, 현지의 생활 조건을 보고 정하겠다.\n\n"
              "1  확인한 조건에서 함께 살아보겠다는 답을 듣는다\n"
              "2  당분간 임시 체류하며 더 지켜보겠다는 답을 듣는다"
            : "나는 이번 행렬로 도착한 사람이 아니다. 내 답을 도착자의 정착 동의로 기록하지 않는다.";
    if (actor == 0)
    {
        text += "\n3  지켜 온 불씨 한 몫을 나누어 받고 새 화덕에 옮기는 도움을 청한다";
    }
    text += "\n\n현재 대면 답변만 남긴다. 재회가 용서나 완치를 뜻하지는 않는다.";
    OpenDialogue(FinalRoles[actor], text);
    settlementFinale.menu = 1;
    settlementFinale.actor = actor;
    surveyReportPanel = true;
}

void LevelOne::OpenFinaleHost(int speaker)
{
    int region = convoyJourney.candidate - 1;
    if (journeyStage < JourneyStage::TemporaryStayReady || journeyStage == JourneyStage::JourneyComplete ||
        !ConvoyHostPresent(region, speaker))
    {
        return;
    }
    OpenStory("앞으로 함께 살아갈 약속",
        "임시 도착 확인에서 한 걸음 더 나아가, 담당 공간에서 생활을 시작할 조건을 직접 대조한다.\n"
        "주민 모두의 땅이나 집을 나눠 주는 허가는 아니다.\n\n"
        "1  기존 물 이용을 지키며 생활 분배를 함께 조율한다\n"
        "2  밭의 기존 이용권을 지키고 경작은 별도로 허락받는다\n"
        "3  확인한 생활 공간에서 머물며 다른 집을 점유하지 않는다\n"
        "4  공동 작업·휴식·돌봄 부담을 사람별로 나눈다\n\n"
        "화덕과 생활 자리 사용을 포함한 공동생활 약속이다. 영구 소유권이나 강제 노동 계약은 아니다.");
    settlementFinale.menu = 2;
    settlementFinale.speaker = speaker;
    surveyReportPanel = true;
}

void LevelOne::OpenSettlementFinale()
{
    if (journeyStage < JourneyStage::TemporaryStayReady)
    {
        return;
    }
    if (journeyStage == JourneyStage::JourneyComplete)
    {
        OpenStory("메인 여정 완료",
            settlementFinale.ending + "\n\n이후에도 이 세계를 탐험하고 남은 사람과 이야기할 수 있다.");
    }
    else
    {
        OpenStory("같은 불 곁에서 살아가기",
            SettlementFinaleText() +
                "\n\n1  준비와 전달 경위를 확인하고 새 화덕에 불씨 옮기기 / 중단한 작업 재개\n"
                "2  고향 불씨의 보존은 확인하지 못했음을 남기고 새 불 피우기 선택\n"
                "3  불과 생활 약속을 확인하고 이번 여정을 마무리하기\n4  불 작업을 플레이어가 직접 이어받기\n\n"
                "불씨 옮기기는 화덕 앞, 마무리는 정착 기록이나 불가 자리에서 진행한다.");
        settlementFinale.menu = 3;
    }
    surveyReportPanel = true;
}

void LevelOne::ChooseSettlementFinale(int action)
{
    auto& finale = settlementFinale;
    if (journeyStage < JourneyStage::TemporaryStayReady || journeyStage == JourneyStage::JourneyComplete)
    {
        return;
    }
    if (finale.menu == 1)
    {
        int actor = finale.actor;
        if (!AtFinalePerson(actor))
        {
            return;
        }
        if ((action == 1 || action == 2) && ConvoyMember(actor))
        {
            unsigned bit = 1u << actor;
            bool changed = !(finale.answered & bit) || ((finale.settlers & bit) != (action == 1 ? bit : 0u));
            finale.answered |= bit;
            if (action == 1)
            {
                finale.settlers |= bit;
            }
            else
            {
                finale.settlers &= ~bit;
            }
            if (changed)
            {
                journal.push_back(
                    std::string(FinalRoles[actor]) +
                    (action == 1 ? " · 현지 조건에서 함께 살아보겠다는 직접 답변을 남겼다."
                                 : " · 당분간 임시 체류하며 더 지켜보겠다는 직접 답변을 남겼다."));
            }
        }
        else if (actor == 0 && action == 3 && finale.fire == 0 && !finale.acting)
        {
            if (finale.emberSource != 1)
            {
                journal.push_back(
                    "불씨 분담 · 살아 있는 불씨 담당자를 직접 만나 고향 불씨 한 몫을 작은 운반 그릇에 나누어 받았다.");
            }
            finale.emberSource = 1;
            // 기존 담당자의 불씨를 없애지 않고 한 몫을 나누어 플레이어도 맡음.
            finale.performer = ConvoyMember(0) ? 0 : -1;
        }
        else
        {
            return;
        }
        if (journeyStage == JourneyStage::TemporaryStayReady)
        {
            journeyStage = JourneyStage::SettlementPledge;
        }
        Save();
        panel = Panel::None;
        finale.menu = 0;
        ClearInput();
        Notice(SettlementFinaleObjective());
        return;
    }
    if (finale.menu == 2)
    {
        int region = convoyJourney.candidate - 1;
        if (action < 1 || action > 4 || !ConvoyHostPresent(region, finale.speaker))
        {
            return;
        }
        if (finale.hostSpeaker != finale.speaker)
        {
            finale.hostTerms = 0;
        }
        finale.hostSpeaker = finale.speaker;
        finale.hostSource = finale.speaker == -1 ? "현장 안내 주민의 담당 생활 공간 약속"
                                                 : npcs[finale.speaker].name + "의 담당 생활 공간 약속";
        unsigned bit = 1u << (action - 1);
        if (!(finale.hostTerms & bit))
        {
            finale.hostTerms |= bit;
            journal.push_back(
                std::string("생활 약속 · ") + FinalTerms[action - 1] + " · " + finale.hostSource);
        }
        if (journeyStage == JourneyStage::TemporaryStayReady)
        {
            journeyStage = JourneyStage::SettlementPledge;
        }
        Save();
        int speaker = finale.speaker;
        OpenFinaleHost(speaker);
        Notice(std::string(FinalTerms[action - 1]) + " 확인 · 네 조건을 각각 확인하세요.");
        return;
    }
    if (finale.menu != 3)
    {
        return;
    }
    if (action == 4 && AtFinaleSite(0) && finale.emberSource != 0 && finale.fire != 3)
    {
        finale.performer = -1;
        finale.route.clear();
        finale.acting = false;
        finale.paused = false;
        journal.push_back("불 작업 분담 · 맡아 둔 불씨와 도구로 플레이어가 작업을 직접 이어받기로 했다.");
        Save();
        OpenSettlementFinale();
        return;
    }
    if (action == 2 && AtFinaleSite(0) && finale.fire == 0 && !finale.acting)
    {
        finale.emberSource = 2;
        finale.performer = -1;
        finale.age = 0;
        if (journeyStage >= JourneyStage::EmberTransfer)
        {
            journeyStage = JourneyStage::SettlementPledge;
        }
        journal.push_back(
            "새 불 선택 · 고향 불씨가 보존되었다고 꾸미지 않고, 불쏘시개로 새 불을 피우기로 했다.");
        Save();
        OpenSettlementFinale();
        return;
    }
    if (action == 1)
    {
        if (StartFinaleFire())
        {
            panel = Panel::None;
            finale.menu = 0;
            ClearInput();
        }
    }
    else if (action == 3)
    {
        CompleteSettlementFinale();
    }
}

bool LevelOne::StartFinaleFire()
{
    auto& finale = settlementFinale;
    if (!AtFinaleSite(0) || finale.fire == 3)
    {
        Notice("새 화덕 가까이에서 작업을 시작하세요.");
        return false;
    }
    if (!FinalePeopleReady() || finale.hostTerms != 15u || !FinaleHostValid() || !finale.toolsReady ||
        finale.emberSource == 0)
    {
        Notice("도착자의 답변·현지 네 약속·도구 준비·불씨 전달 경위를 먼저 확인하세요.");
        return false;
    }
    int region = convoyJourney.candidate - 1;
    const auto& hearth = finale.sites[region * 5];
    if (!DepartureAreaSafe(hearth.position))
    {
        Notice("화덕 주변의 위협이 사라진 뒤 시작하세요.");
        return false;
    }
    if (finale.acting && !finale.paused)
    {
        Notice("이미 불을 옮기거나 살피고 있습니다. 가까이서 기다리세요.");
        return false;
    }
    if (finale.performer == 0)
    {
        if (!ConvoyMember(0) || communityScene.health[0] <= 0 || communityScene.afraid[0])
        {
            Notice("불씨 담당자가 지금 작업할 수 없습니다. 화덕에서 4번으로 직접 이어받을 수 있습니다.");
            return false;
        }
        Point work = {hearth.position.x, hearth.position.y - 1.1f};
        if (!map.CanOccupy(work))
        {
            Notice("화덕 작업 위치가 막혀 있습니다. 사람을 옮겨 놓지 않습니다.");
            return false;
        }
        finale.route = map.FindPath(communityScene.positions[0], work);
        if (finale.route.empty())
        {
            Notice("불씨 담당자의 실제 접근 경로가 없습니다. 화덕에서 4번으로 직접 이어받을 수 있습니다.");
            return false;
        }
        finale.route.push_back(work);
        finale.step = 0;
    }
    else
    {
        finale.route.clear();
    }
    if (journeyStage < JourneyStage::EmberTransfer)
    {
        finale.age = 0;
        journeyStage = JourneyStage::EmberTransfer;
        journal.push_back(finale.emberSource == 1
                              ? "새 화덕 · 나누어 받은 고향 불씨를 새 터전으로 잇기 시작했다."
                              : "새 화덕 · 옛 불씨의 보존을 꾸미지 않고 새 불을 피우기 시작했다.");
    }
    finale.acting = true;
    finale.paused = false;
    Save();
    Notice("화덕 곁에서 기다리세요. 위협이나 거리·담당자 상태가 달라지면 작업이 멈춥니다.");
    return true;
}

void LevelOne::UpdateSettlementFinale(float dt)
{
    auto& finale = settlementFinale;
    if (journeyStage < JourneyStage::TemporaryStayReady || journeyStage == JourneyStage::JourneyComplete)
    {
        return;
    }
    if (finale.working == 3)
    {
        if (health <= 0 || !AtFinaleSite(3) || !DepartureAreaSafe(player) ||
            attackAge < progress.AttackDuration() || dodgeTime > 0)
        {
            finale.working = -1;
            finale.workAge = 0;
            Notice("생활 자리 정리를 중단했습니다. 현장에서 다시 시작할 수 있습니다.");
        }
        else
        {
            finale.workAge += dt;
            if (finale.workAge >= 4)
            {
                finale.lifeReady = true;
                finale.working = -1;
                journal.push_back("생활 시작 · 취사도구·물통·작업 도구와 개인 짐을 정리했다.");
                Save();
                Notice("생활 자리 정리 완료 · 정착 기록에서 남은 약속과 불을 확인하세요.");
            }
        }
    }
    if (!finale.acting || finale.paused)
    {
        return;
    }
    int region = convoyJourney.candidate - 1;
    const auto& hearth = finale.sites[region * 5];
    if (health <= 0 || Distance(player, hearth.position) > 12 || !DepartureAreaSafe(hearth.position) ||
        (finale.hostTerms != 15u || !FinaleHostValid()) ||
        (finale.performer == 0 && (communityScene.health[0] <= 0 || communityScene.afraid[0] ||
                                      !DepartureAreaSafe(communityScene.positions[0]))))
    {
        finale.paused = true;
        Notice("불 작업이 멈췄습니다. 화덕에서 현재 상태를 확인하고 재개하세요.");
        return;
    }
    if (finale.performer == 0 && finale.step < finale.route.size())
    {
        Point old = communityScene.positions[0], next = finale.route[finale.step];
        float distance = Distance(old, next);
        if (distance < .06f)
        {
            ++finale.step;
            return;
        }
        Point direction = Normalize({next.x - old.x, next.y - old.y});
        Point moved = MoveCombatActor(
            old, direction, std::min(distance, NpcWalking::Step(direction.x, direction.y, dt)), true);
        if (Distance(old, moved) < .0001f)
        {
            finale.paused = true;
            Notice("불씨 담당자의 접근이 막혔습니다. 화덕에서 경로를 다시 확인하거나 직접 이어받으세요.");
            return;
        }
        communityScene.positions[0] = moved;
        communityScene.gait[0] += NpcWalking::ScreenDistance(moved.x - old.x, moved.y - old.y);
        communityScene.diagonals[0] = Renderer::WalkingDiagonal({moved.x - old.x, moved.y - old.y});
        communityScene.clips[0] = 1;
        float x = direction.x - direction.y, y = direction.x + direction.y;
        communityScene.directions[0] = std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
        return;
    }
    finale.age += dt;
    if (journeyStage == JourneyStage::EmberTransfer)
    {
        if (finale.age >= FinaleResources::PlaceSeconds && finale.fire == 0)
        {
            finale.fire = 1;
            NpcEvent("new_hearth_ember",
                -1,
                -2,
                hearth.position,
                finale.emberSource == 1 ? "고향의 불씨 한 몫을 새 화덕에 놓았다."
                                        : "불쏘시개에 새 불을 붙였다.");
            journal.push_back(finale.emberSource == 1
                                  ? "불씨 놓음 · 고향에서 지켜 온 불씨가 새 화덕으로 이어졌다."
                                  : "새 불 붙음 · 옛 불씨를 되찾았다고 꾸미지 않고 다시 불을 피웠다.");
            Save();
        }
        if (finale.age >= 6.5f)
        {
            finale.fire = 2;
        }
        if (finale.age >= FinaleResources::TransferSeconds)
        {
            finale.age = 0;
            journeyStage = JourneyStage::HearthSteady;
            Save();
        }
    }
    else if (journeyStage == JourneyStage::HearthSteady && finale.age >= FinaleResources::TendSeconds)
    {
        finale.fire = 3;
        finale.acting = false;
        if (finale.performer == 0)
        {
            communityScene.clips[0] = 0;
            communityScene.homes[0] = communityScene.positions[0];
        }
        journal.push_back(
            "안정된 불 · 새 화덕의 장작과 불을 살폈다. 이제 확인한 약속과 사람들의 답을 정리하자.");
        Save();
        Notice("불이 안정되었습니다. 생활 자리 정리와 약속을 확인한 뒤 기록에서 여정을 마무리하세요.");
    }
}

void LevelOne::CompleteSettlementFinale()
{
    auto& finale = settlementFinale;
    if (journeyStage != JourneyStage::HearthSteady || (!AtFinaleSite(2) && !AtFinaleSite(4)) ||
        finale.fire != 3 || !finale.lifeReady || !finale.toolsReady || finale.hostTerms != 15u ||
        !FinaleHostValid() || !FinalePeopleReady() || !DepartureAreaSafe(player))
    {
        Notice("정착 기록이나 불가 자리에서 도착자의 답변·현지 약속·생활 정리·안정된 불을 확인하세요.");
        return;
    }
    int count = 0, undecided = 0;
    for (int actor = 0; actor < 8; ++actor)
    {
        if (!ConvoyMember(actor) || communityScene.health[actor] <= 0)
        {
            continue;
        }
        if (!communityScene.afraid[actor] && (finale.settlers & (1u << actor)))
        {
            ++count;
        }
        else
        {
            ++undecided;
        }
    }
    std::string place = convoyJourney.candidate == 1 ? "첫 불의 계곡" : "갈림길 정착지";
    finale.ending =
        finale.emberSource == 1
            ? "다시 이어진 불\n\n고향에서 지켜 온 불씨가 " + place + "의 새 화덕에 이어졌다."
            : "다시 피운 불\n\n고향 불씨의 보존을 확인하지 못했지만, " + place + "에서 새 불을 피웠다.";
    finale.ending +=
        count + undecided == 0
            ? "\n함께 도착한 구성원 중 지금 살아남은 이는 없다. 이 불 곁에 잃은 이들의 이름을 기록했다."
        : count > 0
            ? "\n함께 살아보겠다고 답한 " + std::to_string(count) + "명과 공동생활을 시작할 약속을 남겼다."
            : "\n아직 정착을 약속한 구성원은 없다. 이번 결말은 함께 머물며 다음 삶을 정할 자리를 마련한 것이다.";
    if (undecided > 0)
    {
        finale.ending += "\n임시 체류·현재 의견 미확인인 " + std::to_string(undecided) +
                         "명의 마음을 동의로 바꾸지 않았다.";
    }
    finale.ending +=
        "\n\n전선에서 돌아와 사라진 사람들의 흔적을 찾던 여정은, 함께 살아갈 자리에 불을 밝히는 것으로 끝났다."
        "\n고향의 상실과 기다림의 상처가 사라진 것은 아니다. 남은 사람들과의 삶은 이 불 곁에서 계속된다.";
    if (count + undecided == 0)
    {
        finale.ending =
            finale.ending.substr(0, finale.ending.find("\n\n전선에서 돌아와")) +
            "\n\n사람들의 흔적을 따라온 여정은 여기서 끝났다. 새 불이 잃은 사람들을 되돌리지는 못한다.";
    }
    journeyStage = JourneyStage::JourneyComplete;
    journal.push_back(
        "메인 여정 완료 · " + place + "에서 실제 도착한 사람들의 답과 생활 약속, 새 화덕을 기록했다.");
    NpcEvent("main_journey_complete",
        -1,
        -2,
        player,
        "확인한 생활 약속과 새 불을 남기며 귀환의 메인 여정을 마쳤다.");
    Save();
    OpenSettlementFinale();
}

bool LevelOne::InteractSettlementFinale()
{
    if (journeyStage >= JourneyStage::TemporaryStayReady)
    {
        int region = convoyJourney.candidate - 1;
        if (journeyStage != JourneyStage::JourneyComplete && region >= 0 && region < 2)
        {
            int npc = namedNpcs[region == 0 ? 8 : 5];
            if (npc >= 0 && ConvoyHostPresent(region, npc))
            {
                OpenFinaleHost(npc);
                return true;
            }
            if (ConvoyHostPresent(region, -1))
            {
                OpenFinaleHost(-1);
                return true;
            }
        }
        int actor = -1;
        float best = 2.4f;
        for (int i = 0; i < 8; ++i)
        {
            float distance = Distance(player, communityScene.positions[i]);
            if ((ConvoyMember(i) || i == 0) && AtFinalePerson(i) && distance < best)
            {
                best = distance;
                actor = i;
            }
        }
        if (actor >= 0)
        {
            OpenFinalePerson(actor);
            return true;
        }
    }
    for (int region = 0; region < 2; ++region)
    {
        for (int slot = 0; slot < 5; ++slot)
        {
            const auto& site = settlementFinale.sites[region * 5 + slot];
            if (!site.placed || Distance(player, site.inspect) >= 2.2f ||
                !map.ClearLine(player, site.inspect))
            {
                continue;
            }
            if (journeyStage < JourneyStage::TemporaryStayReady || region != convoyJourney.candidate - 1)
            {
                OpenStory("새 생활을 준비할 자리",
                    "실제로 도착한 터전에서 사람들의 답과 생활 조건을 확인한 뒤 사용할 자리다.");
            }
            else if (slot == 1 && journeyStage != JourneyStage::JourneyComplete)
            {
                if (!settlementFinale.toolsReady)
                {
                    settlementFinale.toolsReady = true;
                    journal.push_back("불씨 도구 준비 · 받침·집게·작은 운반 그릇과 불쏘시개를 확인했다.");
                    Save();
                }
                OpenStory("불씨를 옮길 도구",
                    "나누어 받은 불씨를 작은 그릇과 집게로 옮길 준비를 했다.\n"
                    "도구를 확인한 것만으로 고향 불씨가 생기거나 불이 붙지는 않는다.");
            }
            else if (slot == 3 && !settlementFinale.lifeReady &&
                     journeyStage != JourneyStage::JourneyComplete)
            {
                if (!DepartureAreaSafe(player))
                {
                    Notice("주변 위협 때문에 생활 자리를 정리할 수 없습니다.");
                }
                else
                {
                    settlementFinale.working = 3;
                    settlementFinale.workAge = 0;
                    Notice("생활 도구와 짐을 정리합니다. 이 자리에서 4초 동안 기다리세요.");
                }
            }
            else
            {
                OpenSettlementFinale();
            }
            return true;
        }
    }
    return false;
}

std::string LevelOne::SettlementFinaleObjective() const
{
    if (journeyStage == JourneyStage::JourneyComplete)
    {
        return "메인 여정 완료 · 남은 사람들과 이 세계에서 계속 살아가기";
    }
    if (!FinalePeopleReady())
    {
        return "실제 도착한 구성원에게 함께 살지·임시 체류할지 현재 답변 듣기";
    }
    if (settlementFinale.hostTerms != 15u || !FinaleHostValid())
    {
        return "현지 인물과 물·경작·거주·공동 작업의 생활 약속을 각각 직접 확인하기";
    }
    if (!settlementFinale.toolsReady)
    {
        return "새 화덕 곁의 불씨 전달 도구 확인하기";
    }
    if (settlementFinale.emberSource == 0)
    {
        return "불씨 담당자에게 한 몫을 나누어 받기 / 화덕에서 보존 미확인을 남기고 새 불 선택";
    }
    if (settlementFinale.fire != 3)
    {
        return settlementFinale.paused   ? "불 작업 정지 · 화덕에서 재개하거나 4번으로 직접 이어받기"
               : settlementFinale.acting ? "새 불을 옮기고 살피는 중 · 화덕 곁에서 기다리기"
                                         : "새 화덕에서 불씨를 옮기고 불을 안정시키기";
    }
    if (!settlementFinale.lifeReady)
    {
        return "생활 시작 자리에서 취사도구·물통·짐 정리하기";
    }
    return "정착 기록이나 불가 자리에서 확인한 약속과 불을 남기며 여정 마무리하기";
}

Point LevelOne::SettlementFinaleTarget() const
{
    if (journeyStage == JourneyStage::JourneyComplete)
    {
        int region = convoyJourney.candidate - 1;
        return region >= 0 && region < 2 ? settlementFinale.sites[region * 5 + 4].inspect : player;
    }
    for (int actor = 0; actor < 8; ++actor)
    {
        if (ConvoyMember(actor) && communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
            !(settlementFinale.answered & (1u << actor)))
        {
            return communityScene.positions[actor];
        }
    }
    int region = convoyJourney.candidate - 1;
    if (region < 0 || region > 1)
    {
        return communityScene.entrance;
    }
    if (settlementFinale.hostTerms != 15u || !FinaleHostValid())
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
    int slot = !settlementFinale.toolsReady  ? 1
               : settlementFinale.fire != 3  ? 0
               : !settlementFinale.lifeReady ? 3
                                             : 2;
    const auto& site = settlementFinale.sites[region * 5 + slot];
    return site.placed ? site.inspect : convoyJourney.sites[2 + region * 3].inspect;
}

bool LevelOne::DrawFinaleMember(Renderer& r, int actor)
{
    const auto& finale = settlementFinale;
    if (actor != 0 || !finale.acting || finale.performer != 0 || finale.step < finale.route.size() ||
        communityScene.health[0] <= 0)
    {
        return false;
    }
    bool tend = journeyStage == JourneyStage::HearthSteady;
    r.FinaleAction(Project(communityScene.positions[0]), tend, finale.age);
    return true;
}

void LevelOne::DrawSettlementFinale(Renderer& r, int index)
{
    if (index < 0 || index >= 10)
    {
        return;
    }
    const auto& finale = settlementFinale;
    const auto& site = finale.sites[index];
    if (!site.placed)
    {
        return;
    }
    bool selected = index / 5 == convoyJourney.candidate - 1;
    int asset = site.asset;
    if (selected && asset == 2 && finale.hostTerms == 15u)
    {
        asset = 6;
    }
    else if (selected && asset == 3 && finale.lifeReady)
    {
        asset = 7;
    }
    r.FinaleProp(Project(site.position), asset, selected && site.asset == 0 ? finale.fire : 0, clock);
    if (Distance(player, site.inspect) < 10)
    {
        Point label = Project(site.inspect);
        bool close = Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
        const char* name = site.asset == 0   ? "새 공동 화덕"
                           : site.asset == 1 ? "불씨 전달 도구"
                           : site.asset == 2 ? "정착 약속 기록"
                           : site.asset == 3 ? "생활 시작 자리"
                                             : "불가의 공동 자리";
        std::string text = std::string(close ? "[E] " : "") + name;
        if (selected && site.asset == 0 && finale.acting)
        {
            text += finale.paused ? " · 작업 정지" : " · 불을 잇는 중";
        }
        r.Text(label.x - 65, label.y - 35, text, {.94f, .69f, .34f}, .85f);
    }
}

void LevelOne::BeginSettlementFinale()
{
    settlementFinale = SettlementFinale{};
    if (!communityScene.placed)
    {
        return;
    }
    auto& finale = settlementFinale;
    for (int slot = 0; slot < 10; ++slot)
    {
        int region = slot / 5, asset = slot % 5;
        const auto& arrival = convoyJourney.sites[3 + region * 3];
        if (!arrival.placed)
        {
            continue;
        }
        Point wanted = {
            arrival.position.x + 11 + (asset % 2) * 8.f, arrival.position.y + (asset / 2 - 1) * 8.f};
        auto bounds = FinaleResources::PropBounds[asset];
        // 준비 전후 모델을 같은 바닥과 충돌 영역에 담음.
        if (asset == 0 || asset == 2 || asset == 3)
        {
            auto after = FinaleResources::PropBounds[asset == 0 ? 5 : asset == 2 ? 6 : 7];
            bounds.left = std::min(bounds.left, after.left);
            bounds.top = std::min(bounds.top, after.top);
            bounds.right = std::max(bounds.right, after.right);
            bounds.bottom = std::max(bounds.bottom, after.bottom);
        }
        float best = 1000000;
        Point chosen = wanted, inspection = wanted;
        auto anchor = FinaleResources::Inspect[asset];
        std::vector<int> reachable;
        for (int cell : map.NearbyOpenCells(wanted, 28.f))
        {
            Point point = map.Center(cell);
            float distance = Distance(point, wanted);
            if (distance > 28.f || distance >= best || Distance(point, communityScene.center) < 18 ||
                (checkpoint.placed && Distance(point, checkpoint.center) < 20))
            {
                continue;
            }
            int village = region == 0 ? 4 : 3;
            bool free = map.VillageAt(point) == village ||
                        (map.VillageAt(point) < 0 && Distance(point, map.Villages()[village].center) <
                                                         map.Villages()[village].radius + 25);
            free = free && (!warriorCamp.placed || Distance(point, warriorCamp.site) > 15) &&
                   (!lakeEncounter.placed || Distance(point, lakeEncounter.camp) > 20) &&
                   (caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 18);
            for (const auto& landmark : landmarks)
            {
                free = free && (!landmark.placed || Distance(point, landmark.position) > 10);
            }
            for (const auto& site : finale.sites)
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
            for (const auto& site : convoyJourney.sites)
            {
                free = free && (!site.placed || Distance(point, site.position) > 8);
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
            free = free && map.CanOccupy(inspect) && (asset != 0 || map.CanOccupy({point.x, point.y - 1.1f}));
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
        auto& site = finale.sites[slot];
        site.placed = true;
        site.position = chosen;
        site.inspect = inspection;
        site.asset = asset;
        // 교체 시 충돌을 중복 추가하지 않고 두 상태의 합집합을 처음에 한 번 등록함.
        if (asset == 0)
        {
            map.PlaceStaticObstacle(chosen, {.3f, .3f}, 0);
            continue;
        }
        for (int state = 0; state < ((asset == 2 || asset == 3) ? 2 : 1); ++state)
        {
            int model = state == 0 ? asset : asset == 2 ? 6 : 7;
            auto span = FinaleResources::Spans[model];
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = FinaleResources::Collisions[span.first + i];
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
