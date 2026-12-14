#include "stdafx.h"
#include "LevelOne.h"
#include "StoryTrailSettings.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace
{
    const Color Cream = Ui::Style::Text, Gold = Ui::Style::Accent, Muted = Ui::Style::Muted;
    constexpr unsigned char Up = 128, Down = 129, Left = 130, Right = 131, PageUp = 132, PageDown = 133;

    std::string JoinLines(const std::vector<std::string>& lines)
    {
        std::string result;
        for (const auto& line : lines)
        {
            if (!result.empty())
                result += '\n';
            result += line;
        }
        return result;
    }

    std::string BoardMaterials(int herbs, int hides, int salvage)
    {
        std::string text;
        auto append = [&](const char* name, int count)
        {
            if (count > 0)
            {
                if (!text.empty())
                    text += " · ";
                text += std::string(name) + " " + std::to_string(count) + "개";
            }
        };
        append("약초", herbs);
        append("가죽", hides);
        append("고철", salvage);
        return text;
    }

    void Meter(Renderer& r, Ui::Bounds b, float fraction, Color color)
    {
        r.Rect(b.x, b.y, b.width, b.height, {.1f, .13f, .12f});
        r.Rect(b.x, b.y, b.width * std::max(0.f, std::min(1.f, fraction)), b.height, color);
    }

    bool Overlap(Ui::Bounds a, Ui::Bounds b)
    {
        return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height && a.y + a.height > b.y;
    }
}

bool LevelOne::UiConversationOpen() const
{
    return panel == Panel::Story || panel == Panel::VillageBoard || panel == Panel::Village ||
           panel == Panel::NpcPlan || panel == Panel::Hometown || panel == Panel::CampStory ||
           panel == Panel::MarketStory || panel == Panel::SettlementStory || panel == Panel::ValleyStory ||
           panel == Panel::VillageLinks || panel == Panel::LakeSurvivor || panel == Panel::Checkpoint;
}

void LevelOne::UiAddRecord(const std::string& title, const std::string& text)
{
    if (text.empty())
        return;
    if (!uiRecords.empty() && uiRecords.back().title == title && uiRecords.back().text == text)
        return;
    uiRecords.push_back({title, text});
}

void LevelOne::OpenDialogue(const std::string& speaker, const std::string& text)
{
    OpenStory(speaker, text);
    uiSpokenStory = true;
}

LevelOne::UiConversation LevelOne::UiDialogue() const
{
    UiConversation d;
    auto add = [&](int key, const std::string& text, const std::string& reason = "")
    {
        d.choices.push_back({static_cast<unsigned char>('0' + key), text, reason});
    };
    auto need = [](int have, int amount)
    {
        return have < amount ? "재료 부족" : "";
    };
    switch (panel)
    {
        case Panel::Story:
        {
            d.title = storyTitle;
            d.body = storyText;
            // Only active story menus expose numbered actions. Numerals in ordinary records are prose.
            int limit = settledLife.menu > 0                                                     ? 2
                        : settlementFinale.menu > 0                                              ? 4
                        : convoyJourney.menu > 0                                                 ? 4
                        : settlementCouncil.menu > 0                                             ? 5
                        : departurePreparation.choosing >= 0 || choosingCouncil || choosingRoute ? 2
                                                                                                 : 0;
            if (limit)
            {
                std::istringstream input(storyText);
                std::string line, prose;
                while (std::getline(input, line))
                {
                    size_t first = line.find_first_not_of(" \t\r");
                    if (first != std::string::npos && line[first] >= '1' && line[first] <= '0' + limit &&
                        first + 1 < line.size() &&
                        (line[first + 1] == ' ' || line[first + 1] == '.' || line[first + 1] == ')'))
                    {
                        size_t start = line.find_first_not_of(" .)\t", first + 1);
                        add(line[first] - '0', start == std::string::npos ? "선택" : line.substr(start));
                    }
                    else
                    {
                        if (!prose.empty())
                            prose += '\n';
                        prose += line;
                    }
                }
                d.body = prose;
            }
            d.investigation = !uiSpokenStory && !npcRelationshipPanel && d.choices.empty();
            break;
        }
        case Panel::VillageBoard:
        {
            if (selectedVillage < 0 || selectedVillage >= 5)
                break;
            int village = selectedVillage;
            d.title = "마을 의뢰 게시판";
            d.body = "선택한 의뢰만 받습니다. 물품은 이 게시판에서 인계할 수 있습니다.";
            int commission = progress.townStates[village];
            const char* objectives[] = {
                "약초 3개", "멧돼지 3마리", "고철 3개와 가죽 4개", "늑대 3마리", "포식자 우두머리 1마리"};
            d.body += "\n시설 의뢰 · " + std::string(objectives[village]) + ". 시설에서 결과를 보고하세요.";
            add(1,
                VillageTitle(village) + " 의뢰 받기",
                commission == 0   ? ""
                : commission == 3 ? "완료"
                                  : "진행 중 · 시설에서 보고");
            for (int slot = 0; slot < 2; ++slot)
            {
                const auto& request = VillageBoardRequest(village, slot);
                int state = boardRequestStates[village][slot];
                bool ready = progress.herbs >= request.herbs && progress.hides >= request.hides &&
                             progress.salvage >= request.salvage;
                std::string label = std::string(request.title) + " · " +
                                    BoardMaterials(request.herbs, request.hides, request.salvage);
                add(2 + slot,
                    label + (state == 0      ? " 받기"
                                : state == 1 ? " 인계"
                                             : ""),
                    state == 2             ? "완료"
                    : state == 1 && !ready ? "진행 중 · 물품 부족"
                                           : "");
            }
            break;
        }
        case Panel::Village:
            if (selectedVillage < 0 || selectedVillage >= 5)
                break;
            d.title = VillageTitle(selectedVillage);
            d.body = VillageDescription(selectedVillage) + "\n\n" + VillageQuestStatus(selectedVillage);
            add(1,
                progress.townStates[selectedVillage] == 0   ? "의뢰 받기"
                : progress.townStates[selectedVillage] == 3 ? "완료한 의뢰 확인"
                : VillageQuestReady(selectedVillage)        ? "보상 받기"
                                                            : "의뢰 조건 확인");
            add(2,
                selectedVillage == 0   ? "공동 보급 또는 약초로 회복"
                : selectedVillage == 2 ? "가죽 1개 → 약초 1개"
                : selectedVillage == 3 ? "가죽 3개 → 고철 1개"
                                       : "다른 마을 특산품 안내",
                selectedVillage == 2   ? need(progress.hides, 1)
                : selectedVillage == 3 ? need(progress.hides, 3)
                                       : "");
            if (selectedVillage == 2)
            {
                int rank = progress.EquippedUpgrade();
                int cost = RewardSettings::WeaponUpgradeSalvage + rank;
                add(3,
                    std::string(progress.WeaponName()) + " 보강 +" + std::to_string(rank) + " · 가죽 " +
                        std::to_string(RewardSettings::WeaponUpgradeHides) + " · 고철 " +
                        std::to_string(cost),
                    rank >= RewardSettings::WeaponUpgradeLimit ? "최대 보강 단계"
                    : progress.hides < RewardSettings::WeaponUpgradeHides || progress.salvage < cost
                        ? "재료 부족"
                        : "");
            }
            else if (selectedVillage == 3)
                add(3,
                    "야전 응급주머니 제작 · 가죽 " + std::to_string(RewardSettings::FieldPouchHides) +
                        " · 약초 " + std::to_string(RewardSettings::FieldPouchHerbs),
                    progress.fieldPouches >= RewardSettings::FieldPouchLimit ? "보유 한도 도달"
                    : progress.hides < RewardSettings::FieldPouchHides ||
                            progress.herbs < RewardSettings::FieldPouchHerbs
                        ? "재료 부족"
                        : "");
            if (selectedVillage == 3)
                add(4,
                    "손질 도구 제작 · 가죽 " + std::to_string(RewardSettings::SkinningKitHides) + " · 고철 " +
                        std::to_string(RewardSettings::SkinningKitSalvage),
                    progress.ownsSkinningKit ? "이미 보유 중"
                    : progress.hides < RewardSettings::SkinningKitHides ||
                            progress.salvage < RewardSettings::SkinningKitSalvage
                        ? "재료 부족"
                        : "");
            break;
        case Panel::NpcPlan:
            if (selectedStoryActor < 0 || selectedStoryActor >= 3)
            {
                d.title = "대화";
                d.body = "대화 상대를 다시 확인하세요.";
                break;
            }
            d.title = selectedStoryActor >= 0 && selectedStoryActor < 3 &&
                              supplyStory.actors[selectedStoryActor] >= 0
                          ? npcs[supplyStory.actors[selectedStoryActor]].name
                          : "이 사람의 사정과 약속";
            d.body = NpcStoryDescription(selectedStoryActor);
            add(1, selectedStoryActor == 2 ? "통행과 식량 이야기 듣기" : "보급 행렬 호위 약속");
            add(2, "약초 2개 나누기", need(progress.herbs, 2));
            add(3, "들은 계획을 여정에 기록");
            if (selectedStoryActor == 0)
                add(4, "가죽 2개 → 약초 1개", need(progress.hides, 2));
            break;
        case Panel::Hometown:
            d.title = "남은 사람들의 저녁";
            d.body = HometownDescription();
            add(1, "보리 먼저 치료 부탁");
            add(2, "무크 먼저 치료 부탁");
            add(3, "세라에게 약초 2개 지원", need(progress.herbs, 2));
            add(4, "무크에게 고철 2개 지원", need(progress.salvage, 2));
            add(5, "가죽 2개를 공동 식량으로 교환", need(progress.hides, 2));
            add(6, "사정 기록 · 공동 저녁 확인");
            if (hometown.selected == VillageWorkNpc(0) && villageWork[0].placed && !villageWork[0].finished)
                add(7, villageWork[0].accepted ? "작업 위치 다시 확인" : "집 수리 돕기");
            break;
        case Panel::CampStory:
            d.title = "한 솥의 몫";
            d.body = CampStoryDescription();
            add(1, "유나 치료 우선 부탁");
            add(2, "다무 회복과 출발 우선 부탁");
            add(3, "이샤에게 약초 2개 지원", need(progress.herbs, 2));
            add(4, "가죽 2개 → 공동 식량 2몫", need(progress.hides, 2));
            add(5, "다무와 동행 약속");
            add(6, "사정 기록 · 도움 결과 확인");
            if (campStory.selected >= 0 && campStory.selected == campStory.actors[0])
            {
                using Stage = CampGarden::Stage;
                if (campGarden.stage == Stage::Harvested)
                    add(7, "수확한 작물로 공동 식사 준비");
                else if (campGarden.stage == Stage::Cooking)
                    add(7, "공동 식사에 합류", clock < campGarden.readyAt ? "아직 끓이는 중" : "");
            }
            break;
        case Panel::MarketStory:
            d.title = "멈춘 대장간의 두 주문";
            d.body = MarketStoryDescription();
            add(1, "캠프 치료소 주문 우선 부탁");
            add(2, "길목 경비 주문 우선 부탁");
            add(3, "리바에게 고철 2개 지원", need(progress.salvage, 2));
            add(4, "리바에게 가죽 2개 지원", need(progress.hides, 2));
            add(5, "네도와 운송 동행 약속");
            add(6, "사정 기록 · 두 납품 결과 확인");
            if (marketStory.selected == VillageWorkNpc(1) && villageWork[1].placed &&
                !villageWork[1].finished)
                add(7, villageWork[1].accepted ? "작업 위치 다시 확인" : "주문품 마무리 맡기");
            break;
        case Panel::SettlementStory:
            d.title = "돌아올 사람의 자리";
            d.body = SettlementStoryDescription();
            add(1, "부상자 응급 처치 우선 부탁");
            add(2, "늑대 길 정리 우선 부탁");
            add(3, "시아에게 약초 1개 사용", need(progress.herbs, 1));
            add(4, "코단에게 가죽 2개 지원", need(progress.hides, 2));
            add(5, "시아의 귀환 동행 약속");
            add(6, "사정 기록 · 귀환과 보수 결과 확인");
            if (settlementStory.selected == VillageWorkNpc(2) && villageWork[2].placed &&
                !villageWork[2].finished)
                add(7, villageWork[2].accepted ? "작업 위치 다시 확인" : "들것 가죽끈 정비 맡기");
            break;
        case Panel::ValleyStory:
            d.title = "같은 물을 나누는 약속";
            d.body = ValleyStoryDescription();
            add(1, "공동 물길 보수 우선 부탁");
            add(2, "피난민 쉼터 보수 우선 부탁");
            add(3, "에론에게 고철 2개 지원", need(progress.salvage, 2));
            add(4, "미나에게 약초 1개 사용", need(progress.herbs, 1));
            add(5, "미나의 밭일 돕기 약속");
            add(6, "사정 기록 · 도움 결과 확인");
            break;
        case Panel::VillageLinks:
            d.title = selectedVillageLink >= 0 &&
                              selectedVillageLink < static_cast<int>(villageLinks.size()) &&
                              villageLinks[selectedVillageLink].courier >= 0
                          ? npcs[villageLinks[selectedVillageLink].courier].name
                          : "전령";
            d.body = VillageLinkDescription();
            add(1, "직접 들은 경위 기록 · 회신 보상 확인");
            add(2, "전령의 운반에 동행 약속");
            add(3, "운반 중인 짐 대신 전달");
            break;
        case Panel::LakeSurvivor:
            d.title = "호숫가에서 돌아온 사람";
            d.body = LakeSurvivorDescription();
            add(1, "세라에게 치료용 약초 1개 전달", need(progress.herbs, 1));
            break;
        case Panel::Checkpoint:
            d.title = "잔병";
            d.body = "식량이 떨어졌다. 이 길을 쓰려면 먹을 것을 구할 몫을 내라.\n\n"
                     "마로든 아델이든, 네 말을 보증할 사람이 있다면 들어는 보지. 빈말만 가져오진 마라.";
            add(1, "가죽 3개를 교환물로 지불", need(progress.hides, 3));
            add(2, "약초 2개로 부상자 지원", need(progress.herbs, 2));
            add(3, "마로·아델의 소개로 협상", checkpoint.introduction ? "" : "직접 받은 소개 필요");
            add(4, "요구를 거절하고 전투");
            break;
        default:
            break;
    }
    int speaker = panel == Panel::Hometown          ? hometown.selected
                  : panel == Panel::CampStory       ? campStory.selected
                  : panel == Panel::MarketStory     ? marketStory.selected
                  : panel == Panel::SettlementStory ? settlementStory.selected
                  : panel == Panel::ValleyStory     ? valleyStory.selected
                                                    : -1;
    if (speaker >= 0 && speaker < static_cast<int>(npcs.size()))
    {
        d.title = npcs[speaker].name;
    }
    return d;
}

std::vector<LevelOne::UiQuest> LevelOne::UiQuests(bool details) const
{
    std::vector<UiQuest> result;
    const int localVillage = bearCave.inside ? -1 : map.VillageAt(player);
    auto availableNpc = [&](int index)
    {
        if (index < 0 || index >= static_cast<int>(npcs.size()) || npcs[index].health <= 0)
            return false;
        const auto& relations = npcs[index].relations;
        auto trust = relations.find(-1);
        return trust == relations.end() || trust->second >= -10;
    };
    const int healer = hometown.actors[1];
    const bool healerAvailable = availableNpc(healer);
    result.push_back({0,
        "불씨를 따라",
        GuidedJourneyObjective(),
        details ? JoinLines(journal) : "",
        GuidedJourneyDestination(),
        journeyStage == JourneyStage::JourneyComplete,
        true});
    for (int i = 0; i < 5; ++i)
    {
        if (progress.townStates[i] == 0)
            continue;
        const bool ready = VillageQuestReady(i);
        Point target = villageActivities[i].facility;
        std::string objective = VillageQuestStatus(i);
        bool hasTarget = villageActivities[i].placed;
        if (progress.townStates[i] != 3 && ready)
            objective = VillageTitle(i) + "으로 돌아가 결과 보고";
        else if (progress.townStates[i] != 3)
        {
            hasTarget = false;
            float closest = 0.f;
            for (const auto& enemy : enemies)
            {
                if (enemy.dead || enemy.villageThreat != i)
                    continue;
                float distance = Distance(player, enemy.position);
                if (!hasTarget || distance < closest)
                {
                    closest = distance;
                    target = enemy.position;
                    hasTarget = true;
                }
            }
        }
        result.push_back({i + 1,
            VillageTitle(i),
            objective,
            details ? VillageDescription(i) : "",
            target,
            progress.townStates[i] == 3,
            hasTarget});
    }
    if (lakeEncounter.discovered || lakeEncounter.found || lakeEncounter.completed)
        result.push_back({6,
            lakeEncounter.found || lakeEncounter.completed ? "호숫가의 생존자" : "호숫가에 남은 흔적",
            lakeEncounter.health <= 0  ? "생존자 사망"
            : lakeEncounter.trust == 0 ? "생존자가 접근을 거부함"
            : lakeEncounter.completed  ? "고향 치료사에게 인계함"
            : !lakeEncounter.found     ? "야영지 주변 흔적을 따라 남아 있는 사람이 있는지 확인"
            : lakeEncounter.following  ? (healerAvailable ? npcs[healer].name + "에게 생존자 인계하기"
                                                          : "생존자를 인계할 치료사를 만날 수 없습니다.")
                                       : "생존자가 기다리는 곳으로 돌아가기",
            details ? lakeEncounter.completed ? lakeEncounter.memory
                      : lakeEncounter.found
                          ? "호숫가에서 다친 사람을 만났다. 안전한 곳까지 동행시킬 수 있다."
                          : "빈 야영지에 생활 흔적이 남아 있다. 누가 남았는지는 아직 확인하지 못했다."
                    : "",
            lakeEncounter.following && healerAvailable ? npcs[healer].position
            : !lakeEncounter.found                     ? lakeEncounter.inspect
                                                       : lakeEncounter.survivor,
            lakeEncounter.completed || lakeEncounter.health <= 0,
            lakeEncounter.health > 0 && lakeEncounter.trust > 0 &&
                (!lakeEncounter.following || healerAvailable)});
    if (NorthwestKnown(0) || NorthwestKnown(1) || NorthwestKnown(2) || banditCamp.patrolSeen ||
        banditCamp.bypassSeen)
    {
        int site = NorthwestKnown(2) ? 2 : NorthwestKnown(1) ? 1 : 0;
        bool known = NorthwestKnown(site);
        result.push_back({7,
            "북서쪽의 흔적",
            NorthwestHint(),
            NorthwestStatus(),
            known ? northwestRegion.sites[site] : player,
            NorthwestProgress() == FortressProgress::Complete,
            known});
    }
    const char* titles[] = {"남은 사람들의 저녁",
        "한 솥의 몫",
        "멈춘 대장간의 두 주문",
        "돌아올 사람의 자리",
        "같은 물을 나누는 약속"};
    int villages[] = {1, 0, 2, 3, 4};
    int contacts[] = {!(hometown.flags & 6u)    ? hometown.actors[1]
                      : !(hometown.flags & 8u)  ? hometown.actors[0]
                      : !(hometown.flags & 16u) ? hometown.actors[3]
                                                : hometown.actors[0],
        !(campStory.flags & 1u)   ? campStory.actors[0]
        : !(campStory.flags & 2u) ? campStory.actors[2]
        : !(campStory.flags & 8u) ? campStory.actors[3]
                                  : campStory.actors[0],
        marketStory.cargo != 0 ? marketStory.actors[2] : marketStory.actors[1],
        !settlementStory.aided && !settlementStory.returned ? settlementStory.actors[0]
        : !settlementStory.returned                         ? settlementStory.actors[1]
        : !settlementStory.repaired                         ? settlementStory.actors[2]
                                                            : settlementStory.actors[0],
        !valleyStory.water || !valleyStory.shelter ? valleyStory.actors[2]
        : !valleyStory.rested                      ? valleyStory.actors[3]
                                                   : valleyStory.actors[0]};
    bool completed[] = {(hometown.flags & 128u) != 0,
        (campStory.flags & 64u) != 0,
        marketStory.rewarded,
        settlementStory.rewarded,
        valleyStory.rewarded};
    for (int i = 0; i < 5; ++i)
    {
        std::string known;
        for (const auto& line : journal)
            if (line.find(std::string(titles[i]) + ":") == 0)
                known = line;
        const int contact = contacts[i];
        const bool canMeet = availableNpc(contact);
        if (!known.empty())
            result.push_back({10 + i,
                titles[i],
                completed[i] ? "도움 결과와 보상을 확인했습니다."
                : canMeet    ? npcs[contact].name + "에게 마을 사정과 필요한 도움 묻기"
                             : "현재 단계의 담당자를 만날 수 없습니다.",
                details ? known : "",
                canMeet ? npcs[contact].position : map.Villages()[villages[i]].center,
                completed[i],
                canMeet});
    }
    if (supplyStory.known || supplyStory.promised)
    {
        int merchant = supplyStory.actors[0];
        bool canMeet = availableNpc(merchant);
        bool ended = supplyStory.phase == SupplyPhase::Failed || supplyStory.phase == SupplyPhase::Robbed;
        result.push_back({15,
            "보급 행렬의 약속",
            supplyStory.rewarded ? "행렬의 도움 결과를 확인했습니다."
            : ended              ? "보급 행렬이 중단됐습니다."
            : !canMeet           ? "현재 운송인을 만날 수 없습니다."
                                 : npcs[merchant].name + (supplyStory.promised ? "의 보급 행렬에 합류하기"
                                                                               : "에게 보급 행렬 이야기 듣기"),
            details ? NpcStoryDescription(0) : "",
            canMeet ? npcs[merchant].position : Point{},
            supplyStory.rewarded || ended,
            canMeet});
    }
    const auto& parcel = roadsideParcel;
    if (parcel.placed && (parcel.inspected || parcel.metOwner))
        result.push_back({16,
            "길가에 남겨진 짐",
            parcel.delivered          ? "교역마을에 짐을 인계했다."
            : parcel.metOwner         ? "교역마을 접수처에 짐을 인계하기"
            : parcel.reported         ? "제보 완료 · 원하면 쉼터를 더 조사할 수 있다."
            : parcel.ownerHealth < 55 ? "교역마을 접수처에 짐 위치 제보"
                                      : "옆길의 쉼터 조사 또는 교역마을 접수처에 제보",
            "",
            (parcel.metOwner || parcel.ownerHealth < 55) ? parcel.delivery : parcel.shelter,
            parcel.delivered || (parcel.reported && !parcel.metOwner),
            true});
    auto alive = [&](int npc)
    {
        return npc >= 0 && npc < static_cast<int>(npcs.size()) && npcs[npc].health > 0;
    };
    int trader = availableNpc(namedNpcs[0]) ? namedNpcs[0] : -1;
    int sponsor = trader >= 0 ? trader : availableNpc(namedNpcs[2]) ? namedNpcs[2] : -1;
    int campWitness = availableNpc(campStory.actors[0])   ? campStory.actors[0]
                      : availableNpc(campStory.actors[1]) ? campStory.actors[1]
                                                          : -1;
    if (journeyStage == JourneyStage::Reunited && JourneyCampAid())
        result.push_back({30,
            "도움 뒤에 묻는 본대 소식",
            "캠프 배급지기·치료사에게 도움 경과와 본대 소식 묻기",
            "실제 구조·공동 식사·캠프 도움을 마친 뒤 담당자를 만나면 본대가 떠난 방향을 확인할 수 있다.",
            campWitness >= 0 ? npcs[campWitness].position : map.Camp(),
            false,
            campWitness >= 0});
    if (JourneyMarketAid() && journeyStage >= JourneyStage::MarketTrail &&
        journeyStage <= JourneyStage::MarketInquiry)
        result.push_back({31,
            "운송의 보답 · 본대의 장부",
            "교역마을의 마로에게 물자·운송 도움을 전하고 방문 장부 확인",
            "주문품 작업·짐 인계·상인 도착·교역마을 의뢰·첫 보급 인계 중 실제 마친 일을 직접 전한다. 방문 장부와 거래 증언을 얻고 출입 기록을 대조하면 본대의 다음 행방으로 이어진다.",
            trader >= 0 ? npcs[trader].position : storySites[6],
            marketRecordRead && (marketEvidence & 1u),
            trader >= 0});
    if (JourneyMarketAid() && checkpoint.placed && journeyStage >= JourneyStage::RouteLead &&
        journeyStage < JourneyStage::CaravanReunion)
        result.push_back({32,
            "도움이 여는 길목",
            "마로·아델에게 소개를 받아 잔병 길목에서 협상하기",
            "소개를 받았으면 길목에서 E로 대화하고 소개를 통한 협상을 고른다. 실제 통행 확보는 별도로 해야 한다.",
            checkpoint.introduction ? checkpoint.entrance
            : sponsor >= 0          ? npcs[sponsor].position
                                    : storySites[8],
            checkpoint.resolution != 0,
            checkpoint.introduction || sponsor >= 0});
    if ((journeyAidReports & 32u) && northwestTrade.placed && northwestRegion.outpostReady)
        result.push_back({33,
            "캠프의 부탁 · 끊긴 북서 보급길",
            northwestTrade.delivered > 0 ? "보급품이 실제 도착했다. 마로에게 경과와 본대 장부를 물을 수 있다."
            : banditLeader.defeated      ? "남은 위협 정리 · 캠프 정찰자 보고 · 실제 보급 운송 돕기"
                                         : "북서 초소와 야영지·산성을 살펴 끊긴 보급길 확인",
            "현장 탐험과 정찰·운송은 기존 북서 사건을 따른다. 보급품 실제 인계 후 교역마을에서 본대 소식으로 연결된다.",
            northwestTrade.placed && banditLeader.defeated && northwestTrade.phase != 4 ? northwestTrade.hub
            : northwestTrade.phase == 4                                                 ? banditCamp.entrance
                                        : northwestRegion.entrance,
            northwestTrade.delivered > 0,
            true});
    if ((journeyAidReports & 16u) && lakeEncounter.placed)
        result.push_back({34,
            "캠프의 부탁 · 호숫가 연락",
            lakeEncounter.discovered ? "야영지 확인 · 주변 흔적 조사 의뢰로 이어짐"
                                     : "호수 서안의 야영지에서 연락이 끊긴 사정 확인",
            "캠프에서 직접 들은 부탁이다. 생존 여부와 현재 위험은 현장에서 확인해야 한다.",
            lakeEncounter.inspect,
            lakeEncounter.discovered,
            true});
    if (warriorCamp.discovered)
        result.push_back({50,
            "여정의 무기 · 전사 야영지",
            progress.ownsSpear ? "창을 확보했다." : "전사 야영지에서 전투 후 창 회수",
            "새 무기를 확보한 뒤 본래 여정으로 돌아갈 수 있다.",
            warriorCamp.site,
            progress.ownsSpear,
            true});
    const char* landmarkTitles[] = {"길을 읽는 감시탑", "돌아올 숲속 쉼터", "여행에 쓸 약초"};
    const char* landmarkObjectives[] = {
        "감시탑에서 주변을 조망하기", "쉼터를 귀환 거점으로 확보하기", "고목에서 약초를 채집하기"};
    bool landmarkDone[] = {progress.lookoutShortcut, progress.restCampEnabled, progress.herbCacheHarvested};
    for (int i = 0; i < 3; ++i)
        if (landmarks[i].placed && (progress.discoveredLandmarks & (1u << i)))
            result.push_back({51 + i,
                landmarkTitles[i],
                landmarkObjectives[i],
                "탐험 결과는 기존 조망·귀환·채집 기능에 반영된다.",
                landmarks[i].entrance,
                landmarkDone[i],
                true});
    if (caravan.discovered && caravan.stage != CaravanStage::Absent)
        result.push_back({54,
            "길목의 운송인",
            caravan.stage == CaravanStage::Failed ? "운송인을 구하지 못했다."
                                                  : "늑대 위협을 정리하고 운송인의 교역마을 도착 돕기",
            "실제 도움 뒤 운송인이 도착하면 마로에게 경과를 전하고 본대의 방문 장부를 물을 수 있다.",
            alive(caravan.merchant) ? npcs[caravan.merchant].position : caravan.cart,
            caravan.stage == CaravanStage::Arrived || caravan.stage == CaravanStage::Failed,
            true});
    for (int i = 0; i < static_cast<int>(bearCaves.size()); ++i)
        if (bearCaves[i].placed && bearCaves[i].discovered)
            result.push_back({40 + i,
                "곰의 굴 " + std::to_string(i + 1),
                bearCaves[i].claimed   ? "보관함 회수 완료"
                : bearCaves[i].cleared ? "굴 안 보관함 회수"
                                       : "입구에서 E로 진입 · 곰과 전투 또는 철수",
                "여정 중 발견한 선택 탐험이다. 내부 보스 처치와 보관함 회수는 별개다.",
                bearCaves[i].inspect,
                bearCaves[i].claimed,
                true});
    const char* workTitles[] = {"고향의 집 수리", "교역마을 주문품 마무리", "갈림길 들것 정비"};
    const char* workObjectives[] = {"고철 2개를 가져가 집 앞에서 E로 수리",
        "고철 2개와 가죽 1개를 가져가 작업대에서 E로 마무리",
        "가죽 2개를 가져가 공방 옆에서 E로 들것 정비"};
    for (int job = 0; job < static_cast<int>(villageWork.size()); ++job)
    {
        const auto& work = villageWork[job];
        if (work.accepted)
            result.push_back({20 + job,
                workTitles[job],
                work.finished ? "작업을 마쳤다." : workObjectives[job],
                details ? workObjectives[job] : "",
                work.site,
                work.finished,
                true});
    }
    using GardenStage = CampGarden::Stage;
    if (campGarden.crop >= 0 && campGarden.stage != GardenStage::Dry)
    {
        int cook = campStory.actors[0];
        bool needsCook = campGarden.stage >= GardenStage::Harvested;
        const char* objective =
            campGarden.stage == GardenStage::Dry         ? "공동 텃밭에서 E로 물 주기"
            : campGarden.stage == GardenStage::Growing   ? "자란 뿌리채소를 E로 수확하기"
            : campGarden.stage == GardenStage::Harvested ? "로엔에게 채소를 가져가 식사 준비하기"
            : campGarden.stage == GardenStage::Cooking   ? "요리가 끝나면 로엔과 공동 식사하기"
                                                         : "주민과 함께 식사했다.";
        result.push_back({55,
            "텃밭에서 공동 식사까지",
            objective,
            details ? "텃밭과 공동 솥을 돕는 동안 캠프의 다른 의뢰도 진행할 수 있다." : "",
            needsCook && availableNpc(cook) ? npcs[cook].position : campGarden.workPoint,
            campGarden.stage == GardenStage::Shared,
            !needsCook || availableNpc(cook)});
    }
    for (int village = 0; village < 5; ++village)
        for (int slot = 0; slot < 2; ++slot)
        {
            int state = boardRequestStates[village][slot];
            if (state == 0)
                continue;
            const auto& request = VillageBoardRequest(village, slot);
            result.push_back({60 + village * 2 + slot,
                request.title,
                state == 2
                    ? "물품을 인계했다."
                    : BoardMaterials(request.herbs, request.hides, request.salvage) + "를 마을 게시판에 인계",
                details ? "보상 경험치 25" : "",
                villageBoards[village],
                state == 2,
                true});
        }
    if (details && localVillage >= 0 && !result[0].complete)
    {
        result[0].detail =
            "마을 게시판을 읽거나 주민과 이야기하면 새 일거리를 알게 된다. 맡은 의뢰는 여러 개 함께 진행할 수 있다.\n\n" +
            result[0].detail;
    }
    return result;
}

bool LevelOne::UiTrackedTarget(Point& target) const
{
    for (const auto& q : UiQuests(false))
        if (q.id == uiTrackedQuest && !q.complete && q.hasTarget)
        {
            target = q.target;
            return true;
        }
    return false;
}

void LevelOne::DrawUiChrome(Renderer& r, const std::string& title)
{
    r.Rect(0, 0, 1280, 800, {.025f, .045f, .04f, .96f});
    Ui::Label(r, 44, 20, title, Gold, Ui::Style::Title);
    const char* names[] = {"지도", "여정", "가방", "능력치", "기록"};
    Panel panels[] = {Panel::WorldMap, Panel::Journal, Panel::Inventory, Panel::Stats, Panel::Records};
    for (int i = 0; i < 5; ++i)
    {
        Ui::Bounds b{44.f + i * 237, 65, 225, 42};
        Ui::Selection(r, b, panel == panels[i]);
        Ui::Label(r, b.x + 18, b.y + 8, names[i], panel == panels[i] ? Gold : Cream, 1.4f);
        uiHits.push_back({b, 100 + i});
    }
    r.Line({44, 117}, {1236, 117}, 1, Muted);
    Ui::KeyHint(r, {44, 753}, "Esc", "닫기");
    uiHits.push_back({{44, 747, 150, 40}, 927});
    Ui::Label(r, 250, 757, "M 지도 · J 여정 · I 가방 · C 능력치 · L 기록", Muted, 1.f);
}

void LevelOne::DrawUiDialogue(Renderer& r)
{
    auto d = UiDialogue();
    std::string signature = std::to_string(static_cast<int>(panel)) + d.title + d.body;
    for (const auto& c : d.choices)
        signature += c.label;
    if (uiSignature != signature)
    {
        uiSignature = signature;
        uiPage = uiResumePage < 0 ? 0 : uiResumePage;
        uiResumePage = -1;
        uiChoiceList = {};
        uiFeedback.clear();
        std::string record = d.body;
        for (const auto& c : d.choices)
            record += "\n[" + std::string(1, c.key) + "] " + c.label;
        UiAddRecord(d.title, record);
    }
    Ui::Bounds body = d.investigation ? Ui::Bounds{110, 526, 1060, 150} : Ui::Bounds{180, 601, 920, 90};
    auto block = Ui::LayoutText(r, d.body, body.width, 1.8f);
    uiPages = std::max(1, block.PageCount(body.height));
    uiPage = std::max(0, std::min(uiPage, uiPages - 1));
    if (d.investigation)
    {
        Ui::Panel(r, {88, 465, 1104, 268}, true);
        Ui::Label(r, 110, 480, "조사 · " + d.title, Gold, 1.5f, 1060);
    }
    else
    {
        r.GradientQuad({110, 554},
            {1170, 554},
            {1170, 739},
            {110, 739},
            {.025f, .045f, .035f, .93f},
            {.025f, .045f, .035f, .38f});
        Ui::Label(r, 180, 567, d.title, Gold, 1.7f, 920, true);
    }
    block.DrawPage(r, body, uiPage);
    bool last = uiPage == uiPages - 1;
    uiChoiceList.Normalize(static_cast<int>(d.choices.size()), 4);
    if (last && !d.choices.empty())
    {
        // Four rows at once; long choices wrap inside their own row and never overlap subtitles.
        for (int n = uiChoiceList.first;
            n < std::min(uiChoiceList.first + 4, static_cast<int>(d.choices.size()));
            ++n)
        {
            const auto& c = d.choices[n];
            Ui::Bounds b{710, 264.f + (n - uiChoiceList.first) * 74, 526, 68};
            Ui::Selection(r, b, n == uiChoiceList.selected || b.Contains(uiPointer));
            std::string label = std::string(1, c.key) + "  " + c.label;
            if (!c.unavailable.empty())
                label += " · " + c.unavailable;
            Ui::LayoutText(r, label, 492, 1.35f)
                .Draw(r,
                    {b.x + 14, b.y + 9, 492, 50},
                    0,
                    c.unavailable.empty() ? (n == uiChoiceList.selected ? Gold : Cream) : Muted);
            uiHits.push_back({b, 200 + n});
        }
        Ui::Scrollbar(r, {1241, 264, 3, 290}, uiChoiceList.first, 4, static_cast<int>(d.choices.size()));
    }
    Ui::KeyHint(r, {110, 704}, "Esc", "닫기");
    Ui::KeyHint(r, {245, 704}, "Q", "이전");
    Ui::KeyHint(r, {365, 704}, "L", "기록");
    Ui::Label(r,
        655,
        710,
        std::to_string(uiPage + 1) + " / " + std::to_string(uiPages) +
            (last ? (d.choices.empty() ? "   E 대화 종료" : "   ↑↓ 선택 · Enter 확인") : "   E 다음"),
        Gold,
        1.f);
    uiHits.push_back({{110, 700, 125, 35}, 927});
    uiHits.push_back({{245, 700, 110, 35}, 301});
    uiHits.push_back({{365, 700, 110, 35}, 1008});
    uiHits.push_back({{650, 700, 520, 35}, 302});
    if (noticeTimer > 0 || !uiFeedback.empty())
    {
        Ui::Panel(r, {96, 177, 1088, 85});
        Ui::LayoutText(r, uiFeedback.empty() ? notice : uiFeedback, 1060, 1.1f)
            .Draw(r, {110, 185, 1060, 65}, 0, Gold);
    }
}

void LevelOne::DrawUiJournal(Renderer& r)
{
    DrawUiChrome(r, "여정과 의뢰");
    Ui::Selection(r, {44, 134, 145, 36}, uiQuestFilter == 0);
    Ui::Label(r, 57, 142, "진행 중", Cream, 1.2f);
    Ui::Selection(r, {197, 134, 145, 36}, uiQuestFilter == 1);
    Ui::Label(r, 210, 142, "완료", Cream, 1.2f);
    uiHits.push_back({{44, 134, 145, 36}, 400});
    uiHits.push_back({{197, 134, 145, 36}, 401});
    auto all = UiQuests();
    std::vector<UiQuest> list;
    for (const auto& q : all)
        if (q.complete == (uiQuestFilter == 1))
            list.push_back(q);
    uiQuestList.Normalize(static_cast<int>(list.size()), 8);
    Ui::Panel(r, {44, 184, 310, 545});
    Ui::Panel(r, {370, 134, 866, 595});
    for (int i = uiQuestList.first; i < std::min(uiQuestList.first + 8, static_cast<int>(list.size())); ++i)
    {
        Ui::Bounds b{52, 192.f + (i - uiQuestList.first) * 61, 294, 56};
        Ui::Selection(r, b, i == uiQuestList.selected);
        Ui::LayoutText(r, (list[i].id == uiTrackedQuest ? "◆ " : "") + list[i].title, 270, 1.2f)
            .Draw(r, {b.x + 12, b.y + 7, 270, 44});
        uiHits.push_back({b, 500 + i});
    }
    Ui::Scrollbar(r, {350, 192, 3, 490}, uiQuestList.first, 8, static_cast<int>(list.size()));
    if (list.empty())
    {
        Ui::Label(r, 390, 160, "표시할 의뢰가 없습니다.", Muted, 1.4f);
        uiDetailMax = 0;
        return;
    }
    const auto& q = list[uiQuestList.selected];
    Ui::Label(r, 394, 153, q.title, Gold, 1.8f, 810);
    std::string text = std::string(q.complete ? "완료한 목표\n" : "현재 목표\n") + q.objective +
                       "\n\n확인한 내용\n" + q.detail;
    auto block = Ui::LayoutText(r, text, 800, 1.65f);
    uiDetailMax = std::max(0, static_cast<int>(block.lines.size()) - block.LinesIn(440));
    uiDetailLine = std::min(uiDetailLine, uiDetailMax);
    block.Draw(r, {394, 207, 800, 440}, uiDetailLine);
    Ui::Scrollbar(
        r, {1215, 207, 3, 440}, uiDetailLine, block.LinesIn(440), static_cast<int>(block.lines.size()));
    Ui::Label(r,
        394,
        688,
        q.complete ? "완료한 의뢰는 추적하지 않습니다." : "E 추적 전환 · ↑↓ 목록 · PgUp/PgDn 본문",
        Gold,
        1.1f);
    uiHits.push_back({{386, 675, 810, 43}, 402});
}

std::vector<int> LevelOne::InventoryItems() const
{
    const int counts[] = {progress.herbs,
        progress.hides,
        progress.salvage,
        progress.fieldPouches,
        progress.ownsSkinningKit ? 1 : 0};
    std::vector<int> items;
    for (int item = 0; item < 5; ++item)
    {
        bool usable = item == 0 || item == 3;
        if (counts[item] > 0 &&
            (uiCategory == 0 || (uiCategory == 1 && usable) || (uiCategory == 2 && !usable)))
            items.push_back(item);
    }
    return items;
}

void LevelOne::DrawUiInventory(Renderer& r)
{
    DrawUiChrome(r, "여행 가방");
    Ui::Panel(r, {44, 135, 224, 594});
    Ui::Label(r, 62, 152, "장비", Gold, 1.4f);
    for (int i = 0; i < 2; ++i)
    {
        Ui::Bounds b{58, 198.f + i * 154, 196, 140};
        Ui::Selection(r, b, static_cast<int>(progress.equippedWeapon) == i);
        r.EquipmentIcon(i, {b.x + 8, b.y + 18}, 72);
        bool owned = progress.OwnsWeapon(static_cast<PlayerProgress::Weapon>(i));
        Ui::Label(r, b.x + 88, b.y + 20, i == 0 ? "한손검" : "양손창", owned ? Cream : Muted, 1.2f);
        Ui::LayoutText(r,
            !owned                                           ? "미보유"
            : static_cast<int>(progress.equippedWeapon) == i ? "장착 중"
                                                             : "클릭 장착",
            90,
            1.05f)
            .Draw(r, {b.x + 88, b.y + 56, 90, 65});
        uiHits.push_back({b, 600 + i});
    }
    Ui::Label(r, 62, 541, "1 / 2 장비 교체", Muted, 1.f);
    const char* categories[] = {"전체", "소모품", "재료", "중요 물품"};
    for (int i = 0; i < 4; ++i)
    {
        Ui::Bounds b{284.f + i * 141, 135, 134, 40};
        Ui::Selection(r, b, uiCategory == i);
        Ui::Label(r, b.x + 12, b.y + 10, categories[i], uiCategory == i ? Gold : Cream, 1.1f);
        uiHits.push_back({b, 610 + i});
    }
    const char* names[] = {"약초", "가죽", "고철", "응급주머니", "손질 도구"};
    int counts[] = {progress.herbs,
        progress.hides,
        progress.salvage,
        progress.fieldPouches,
        progress.ownsSkinningKit ? 1 : 0};
    auto items = InventoryItems();
    uiItemList.Normalize(static_cast<int>(items.size()), 12);
    Ui::Panel(r, {284, 188, 560, 541});
    Ui::Panel(r, {860, 135, 376, 594});
    for (int slot = 0; slot < 12; ++slot)
    {
        Ui::Bounds b{298.f + (slot % 4) * 135, 204.f + (slot / 4) * 139, 120, 122};
        Ui::Selection(r, b, slot < static_cast<int>(items.size()) && slot == uiItemList.selected);
        if (slot >= static_cast<int>(items.size()))
            continue;
        int item = items[slot];
        // Simple procedural symbols until dedicated resource icons are supplied.
        if (item == 0)
        {
            for (int leaf = 0; leaf < 3; ++leaf)
            {
                float x = b.x + 39 + leaf * 12;
                r.Line({x, b.y + 66}, {x + 12, b.y + 27}, 3, {.48f, .62f, .28f});
                r.Ellipse(x + 4, b.y + 42, 8, 13, {.38f, .53f, .22f}, 10);
            }
        }
        else if (item == 1)
            r.Quad({b.x + 30, b.y + 23},
                {b.x + 86, b.y + 31},
                {b.x + 77, b.y + 72},
                {b.x + 23, b.y + 62},
                {.53f, .36f, .22f});
        else if (item == 3)
        {
            r.Rect(b.x + 32, b.y + 26, 54, 46, {.53f, .36f, .22f});
            r.Rect(b.x + 55, b.y + 35, 8, 28, Cream);
            r.Rect(b.x + 45, b.y + 45, 28, 8, Cream);
        }
        else if (item == 4)
        {
            r.Line({b.x + 38, b.y + 65}, {b.x + 62, b.y + 40}, 7, {.52f, .35f, .22f});
            r.Triangle({b.x + 59, b.y + 37}, {b.x + 84, b.y + 23}, {b.x + 67, b.y + 45}, Cream);
        }
        else
            r.Quad({b.x + 24, b.y + 44},
                {b.x + 58, b.y + 22},
                {b.x + 93, b.y + 43},
                {b.x + 60, b.y + 69},
                {.55f, .59f, .56f});
        Ui::Label(r, b.x + 12, b.y + 81, names[item], Cream, 1.2f);
        Ui::Label(r, b.x + 75, b.y + 98, std::to_string(counts[item]), Gold, 1.f);
        uiHits.push_back({b, 630 + slot});
    }
    if (items.empty())
    {
        Ui::Label(r, 882, 161, "비어 있습니다.", Muted, 1.4f);
        Ui::LayoutText(r,
            uiCategory == 3 ? "중요 문서와 조사 내용은 기록 메뉴에서 다시 읽을 수 있습니다."
                            : "이 분류에 보유한 물품이 없습니다.",
            322,
            1.25f)
            .Draw(r, {882, 220, 322, 160});
        return;
    }
    int item = items[uiItemList.selected];
    Ui::Label(r, 882, 159, names[item], Gold, 1.9f);
    Ui::Label(r, 882, 204, "보유 " + std::to_string(counts[item]) + "개", Cream, 1.3f);
    std::string description =
        item == 0   ? "상처를 다스리는 약초.\n\n생명력 " + std::to_string(progress.HerbHealing()) + " 회복"
        : item == 1 ? "사냥으로 얻은 가죽.\n마을 거래와 의뢰의 재료로 쓰입니다."
        : item == 3 ? "가죽으로 감싼 야전 응급주머니.\n\n생명력 " +
                          std::to_string(RewardSettings::FieldPouchHealing) + " 회복"
        : item == 4 ? "가지고 있으면 일반 사냥 드롭에서 가죽 " +
                          std::to_string(RewardSettings::SkinningKitBonus) + "개를 더 얻습니다."
                    : "수거한 금속 자재.\n마을 의뢰와 장비 보강에 쓰입니다.";
    Ui::LayoutText(r, description, 322, 1.6f).Draw(r, {882, 270, 322, 240});
    Ui::Label(r,
        882,
        654,
        item == 3   ? "Enter 사용"
        : item == 0 ? "F 또는 Enter 사용"
        : item == 4 ? "소지 효과"
                    : "제출과 거래는 현장에서",
        Gold,
        1.1f,
        322);
    if (item == 0)
        uiHits.push_back({{876, 640, 344, 50}, 620});
    else if (item == 3)
        uiHits.push_back({{876, 640, 344, 50}, 621});
    Ui::Label(r, 300, 680, "방향키 선택 · Tab 분류 변경", Muted, 1.05f);
    if (noticeTimer > 0)
        Ui::LayoutText(r, notice, 322, 1.1f).Draw(r, {882, 530, 322, 90}, 0, Gold);
}

void LevelOne::DrawUiStats(Renderer& r)
{
    DrawUiChrome(r, "능력치");
    Ui::Panel(r, {44, 135, 360, 594});
    Ui::Panel(r, {420, 135, 816, 594});
    Ui::Label(r, 68, 158, "레벨 " + std::to_string(progress.Level()), Gold, 2.f);
    Ui::LayoutText(r,
        "생명력 " + std::to_string(health) + " / " + std::to_string(progress.MaxHealth()) + "\n공격력 " +
            std::to_string(progress.Attack()) + "\n방어력 " + std::to_string(progress.Defense()) +
            "\n\n장착 무기\n" + progress.WeaponName() + "\n\n누적 경험치 " +
            std::to_string(progress.totalExperience),
        310,
        1.5f)
        .Draw(r, {68, 220, 310, 420});
    Ui::Label(r, 446, 158, "남은 성장 포인트 " + std::to_string(progress.AvailablePoints()), Gold, 1.7f);
    const char* labels[] = {"힘 · 공격력 +2", "체력 · 최대 생명력 +10", "방어 · 방어력 +1"};
    int values[] = {progress.strength, progress.vitality, progress.toughness};
    for (int i = 0; i < 3; ++i)
    {
        Ui::Bounds b{446, 225.f + i * 113, 764, 94};
        Ui::Panel(r, b, true);
        Ui::Label(r, b.x + 18, b.y + 15, std::to_string(i + 1) + "  " + labels[i], Cream, 1.5f);
        Ui::Label(r,
            b.x + 18,
            b.y + 52,
            "현재 배분 " + std::to_string(values[i]) +
                (progress.AvailablePoints() > 0 ? "     클릭 또는 숫자키로 +1"
                                                : "     성장 포인트가 없습니다."),
            Muted,
            1.1f);
        uiHits.push_back({b, 650 + i});
    }
    Ui::LayoutText(r, "레벨 상승마다 생명력 +20 · 공격 +4 · 방어 +1 · 성장 포인트 +3", 750, 1.2f)
        .Draw(r, {446, 602, 750, 78});
    if (noticeTimer > 0)
        Ui::Label(r, 446, 689, notice, Gold, 1.1f, 750);
}

void LevelOne::DrawUiRecords(Renderer& r)
{
    DrawUiChrome(r, "대화와 발견 기록");
    std::vector<UiRecord> records;
    for (const auto& line : journal)
        records.push_back({"여정 · " + line, line});
    records.insert(records.end(), uiRecords.begin(), uiRecords.end());
    uiRecordList.Normalize(static_cast<int>(records.size()), 9);
    Ui::Panel(r, {44, 135, 360, 594});
    Ui::Panel(r, {420, 135, 816, 594});
    for (int i = uiRecordList.first; i < std::min(uiRecordList.first + 9, static_cast<int>(records.size()));
        ++i)
    {
        Ui::Bounds b{52, 143.f + (i - uiRecordList.first) * 61, 344, 56};
        Ui::Selection(r, b, i == uiRecordList.selected);
        Ui::LayoutText(r, std::to_string(i + 1) + "  " + records[i].title, 312, 1.15f)
            .Draw(r, {b.x + 14, b.y + 8, 312, 43});
        uiHits.push_back({b, 2000 + i});
    }
    Ui::Scrollbar(r, {399, 143, 3, 550}, uiRecordList.first, 9, static_cast<int>(records.size()));
    if (records.empty())
    {
        Ui::Label(r, 444, 160, "아직 남긴 기록이 없습니다.", Muted, 1.4f);
        uiDetailMax = 0;
        return;
    }
    const auto& record = records[uiRecordList.selected];
    Ui::LayoutText(r, record.title, 764, 1.7f).Draw(r, {444, 153, 764, 64});
    auto block = Ui::LayoutText(r, record.text, 750, 1.65f);
    uiDetailMax = std::max(0, static_cast<int>(block.lines.size()) - block.LinesIn(440));
    uiDetailLine = std::min(uiDetailLine, uiDetailMax);
    block.Draw(r, {444, 230, 750, 440}, uiDetailLine);
    Ui::Scrollbar(
        r, {1215, 230, 3, 440}, uiDetailLine, block.LinesIn(440), static_cast<int>(block.lines.size()));
    Ui::Label(r, 444, 688, "↑↓ 기록 선택 · PgUp/PgDn 본문 · 이번 실행에서 읽은 내용", Muted, 1.05f);
}

void LevelOne::DrawUiHelp(Renderer& r)
{
    DrawUiChrome(r, "길 위의 안내");
    Ui::Panel(r, {100, 145, 1080, 582});
    auto text = Ui::LayoutText(r,
        "탐험\nWASD 이동 · 마우스 클릭 / Space 공격 · V 회피 · E 상호작용\n1 검 · 2 창 · F 약초 회복\n\n"
        "메뉴\nJ 여정과 의뢰 · I 가방 · C 능력치 · M 지도 · L 기록\nTab 미니맵 표시 전환 · P 후처리 · H 도움말 · Esc 일시정지\n\n"
        "대화와 조사\nE / Space 다음 · Q 이전 · Esc 대화 종료\n마지막 페이지에서 ↑↓ 선택 · Enter 또는 숫자키로 결정\n선택 결과는 기존 사건 조건을 확인한 뒤 적용됩니다.\n\n"
        "목록과 기록\n↑↓ 항목 선택 · PgUp/PgDn 긴 본문 읽기 · 마우스 휠 스크롤\n"
        "가방은 Tab으로 분류 변경 · 여정은 Tab으로 진행 중 / 완료 전환\n"
        "지도는 직접 발견한 지역만 표시하며, 클릭은 이동이나 순간이동을 실행하지 않습니다.",
        1020,
        1.35f);
    uiDetailMax = std::max(0, static_cast<int>(text.lines.size()) - text.LinesIn(530));
    uiDetailLine = std::min(uiDetailLine, uiDetailMax);
    text.Draw(r, {130, 166, 1020, 530}, uiDetailLine);
}

void LevelOne::DrawPanels(Renderer& r)
{
    if (uiLastPanel != panel)
    {
        uiDetailLine = uiDetailMax = 0;
        uiPage = 0;
        uiPages = 1;
        uiFeedback.clear();
        uiSignature.clear();
        uiLastPanel = panel;
    }
    uiHits.clear();
    if (health <= 0 || panel == Panel::Pause || panel == Panel::Complete)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .04f, .72f});
        Ui::Panel(r, {270, 218, 740, 380}, true);
        Ui::Label(r,
            310,
            248,
            panel == Panel::Pause ? "잠시 쉬어가기"
            : health <= 0         ? "쓰러졌습니다"
                                  : "첫 여정 완료",
            Gold,
            2.2f);
        std::string text = panel == Panel::Pause ? "Esc 계속하기\nN 처음부터 다시 시작\nQ 종료"
                           : health <= 0
                               ? "경험치와 아이템은 잃지 않습니다.\nR 거점으로 돌아가기\nEsc 일시정지 / 종료"
                               : "Esc 계속 탐험하기\nN 처음부터 다시 시작\nQ 종료";
        if (confirmFullRestart)
            text = "진행과 아이템을 초기화하고 튜토리얼부터 시작할까요?\nEsc 취소\nN 초기화 확인";
        Ui::LayoutText(r, text, 660, 1.65f).Draw(r, {310, 315, 660, 225});
        if (health > 0)
        {
            const char* label = confirmFullRestart ? "진행 초기화 확인" : "처음부터 다시 시작";
            Ui::Bounds restart{310, 490, 300, 48};
            Ui::Selection(r, restart, restart.Contains(uiPointer));
            Ui::Label(r, restart.x + 15, restart.y + 9, label, Gold, 1.3f);
            uiHits.push_back({restart, 900 + 'n'});
        }
        uiHits.push_back({{310, 315, 660, 40},
            900 + static_cast<int>(panel == Panel::Pause ? 27
                                   : health <= 0         ? 'r'
                                                         : 27)});
        return;
    }
    if (UiConversationOpen())
    {
        DrawUiDialogue(r);
        return;
    }
    switch (panel)
    {
        case Panel::Journal:
            DrawUiJournal(r);
            break;
        case Panel::Inventory:
            DrawUiInventory(r);
            break;
        case Panel::Stats:
            DrawUiStats(r);
            break;
        case Panel::Records:
            DrawUiRecords(r);
            break;
        case Panel::Help:
            DrawUiHelp(r);
            break;
        case Panel::WorldMap:
            DrawWorldMap(r);
            break;
        default:
            break;
    }
}

void LevelOne::UiCommand(int command)
{
    if (command >= 100 && command <= 104)
    {
        if (uiRecordReturn != Panel::None)
            return;
        if (command == 100 && bearCave.inside)
        {
            Notice("동굴 밖에서 지도를 확인할 수 있습니다.");
            return;
        }
        Panel targets[] = {Panel::WorldMap, Panel::Journal, Panel::Inventory, Panel::Stats, Panel::Records};
        panel = targets[command - 100];
        uiDetailLine = 0;
        ClearInput();
        return;
    }
    if (command >= 200 && command < 300)
    {
        auto d = UiDialogue();
        int index = command - 200;
        if (index >= static_cast<int>(d.choices.size()) || uiPage != uiPages - 1)
            return;
        const auto& choice = d.choices[index];
        if (!choice.unavailable.empty())
        {
            uiFeedback = choice.unavailable;
            return;
        }
        UiAddRecord("선택 · " + d.title, choice.label);
        uiApplyingChoice = true;
        keys[choice.key] = false;
        KeyDown(choice.key);
        keys[choice.key] = false;
        uiApplyingChoice = false;
        return;
    }
    if (command == 301)
    {
        uiPage = std::max(0, uiPage - 1);
        return;
    }
    if (command == 302)
    {
        if (uiPage < uiPages - 1)
            ++uiPage;
        else if (UiDialogue().choices.empty())
        {
            keys['e'] = false;
            KeyDown('e');
            keys['e'] = false;
        }
        else
            UiCommand(200 + uiChoiceList.selected);
        return;
    }
    if (command == 400 || command == 401)
    {
        uiQuestFilter = command - 400;
        uiQuestList = {};
        uiDetailLine = 0;
        return;
    }
    if (command == 402)
    {
        std::vector<UiQuest> list;
        for (const auto& q : UiQuests())
            if (q.complete == (uiQuestFilter == 1))
                list.push_back(q);
        uiQuestList.Normalize(static_cast<int>(list.size()), 8);
        if (!list.empty() && !list[uiQuestList.selected].complete)
        {
            int id = list[uiQuestList.selected].id;
            uiTrackedQuest = uiTrackedQuest == id ? -1 : id;
            Notice(uiTrackedQuest < 0 ? "목표 추적 해제" : "목표 추적: " + list[uiQuestList.selected].title);
        }
        return;
    }
    if (command >= 500 && command < 600)
    {
        uiQuestList.selected = command - 500;
        uiDetailLine = 0;
        return;
    }
    if (command == 600 || command == 601)
    {
        EquipWeapon(command - 600);
        return;
    }
    if (command >= 610 && command <= 613)
    {
        uiCategory = command - 610;
        uiItemList = {};
        return;
    }
    if (command == 620)
    {
        Heal();
        return;
    }
    if (command == 621)
    {
        UseFieldPouch();
        return;
    }
    if (command >= 630 && command < 642)
    {
        uiItemList.selected = command - 630;
        return;
    }
    if (command >= 650 && command < 653)
    {
        unsigned char key = static_cast<unsigned char>('1' + command - 650);
        keys[key] = false;
        KeyDown(key);
        keys[key] = false;
        return;
    }
    if (command >= 2000)
    {
        uiRecordList.selected = command - 2000;
        uiDetailLine = 0;
        return;
    }
    if (command >= 900 && command < 1156)
    {
        unsigned char key = static_cast<unsigned char>(command - 900);
        keys[key] = false;
        KeyDown(key);
        keys[key] = false;
    }
}

bool LevelOne::UiClick(Point p)
{
    if (panel == Panel::None && health > 0)
    {
        if (!bearCave.inside)
        {
            for (int i = 0; i < 3; ++i)
                if (Ui::Bounds{24.f + i * 78, 686, 70, 86}.Contains(p))
                {
                    if (i < 2)
                        EquipWeapon(i);
                    else
                        Heal();
                    return true;
                }
            if (uiTrackerBounds.Contains(p))
            {
                panel = Panel::Journal;
                ClearInput();
                return true;
            }
            if ((showMap && Ui::Bounds{1038, 24, 218, 214}.Contains(p)) ||
                Ui::Bounds{24, 24, 304, 100}.Contains(p))
                return true;
        }
        return false;
    }
    // Copy command before dispatch: the action may replace this screen's hit regions.
    for (const auto& hit : uiHits)
        if (hit.bounds.Contains(p))
        {
            int command = hit.command;
            UiCommand(command);
            return true;
        }
    return true;
}

void LevelOne::UiScroll(int direction)
{
    if (!direction)
        return;
    if (panel == Panel::Journal && uiPointer.x < 370)
    {
        int count = 0;
        for (const auto& q : UiQuests())
            if (q.complete == (uiQuestFilter == 1))
                ++count;
        uiQuestList.Move(direction, count, 8);
        uiDetailLine = 0;
        return;
    }
    if (panel == Panel::Records && uiPointer.x < 420)
    {
        uiRecordList.Move(direction, static_cast<int>(journal.size() + uiRecords.size()), 9);
        uiDetailLine = 0;
        return;
    }
    if (UiConversationOpen())
    {
        if (uiPage < uiPages - 1 || UiDialogue().choices.empty())
            uiPage = std::max(0, std::min(uiPage + direction, uiPages - 1));
        else
        {
            auto d = UiDialogue();
            uiChoiceList.Move(direction, static_cast<int>(d.choices.size()), 4);
        }
    }
    else
        uiDetailLine = std::max(0, std::min(uiDetailLine + direction * 3, uiDetailMax));
}

bool LevelOne::HandleUiKey(unsigned char& key)
{
    if (uiApplyingChoice)
        return false;
    if (bearCave.inside && key == 'm')
        return false;
    if (panel == Panel::Records && uiRecordReturn != Panel::None)
    {
        if (key == 27 || key == 'l')
        {
            panel = uiRecordReturn;
            uiRecordReturn = Panel::None;
            ClearInput();
            return true;
        }
        if (key == 'm' || key == 'j' || key == 'i' || key == 'c' || key == 'h')
            return true;
    }
    if (UiConversationOpen())
    {
        if (key == 'l')
        {
            uiResumePage = uiPage;
            uiRecordReturn = panel;
            panel = Panel::Records;
            ClearInput();
            return true;
        }
        if (key == 'm' || key == 'j' || key == 'i' || key == 'c' || key == 'h' || key == '\t')
            return true;
        if (key == 'q' || key == Left || key == PageUp)
        {
            uiPage = std::max(0, uiPage - 1);
            return true;
        }
        if (key == Right || key == PageDown || key == ' ' || key == 'e')
        {
            if (uiPage < uiPages - 1)
            {
                ++uiPage;
                return true;
            }
            if (!UiDialogue().choices.empty())
            {
                if (key == 'e' || key == ' ')
                    return true;
            }
            else
            {
                key = 'e';
                return false;
            }
        }
        if (key == Up || key == Down)
        {
            auto d = UiDialogue();
            uiChoiceList.Move(key == Up ? -1 : 1, static_cast<int>(d.choices.size()), 4);
            return true;
        }
        if (key == '\r')
        {
            UiCommand(302);
            return true;
        }
        if (key >= '1' && key <= '9')
        {
            auto d = UiDialogue();
            for (size_t i = 0; i < d.choices.size(); ++i)
                if (d.choices[i].key == key)
                {
                    UiCommand(200 + static_cast<int>(i));
                    return true;
                }
            return true;
        }
        return false; // Esc still uses the scene's original cleanup for every story branch.
    }
    bool menu = panel == Panel::Journal || panel == Panel::Inventory || panel == Panel::Stats ||
                panel == Panel::Records || panel == Panel::WorldMap || panel == Panel::Help;
    if (health > 0 && panel != Panel::Pause && panel != Panel::Complete && key == 'l')
    {
        panel = panel == Panel::Records ? Panel::None : Panel::Records;
        ClearInput();
        return true;
    }
    if (!menu)
        return false;
    if (key == 'm' || key == 'j' || key == 'i' || key == 'c')
    {
        Panel target = key == 'm'   ? Panel::WorldMap
                       : key == 'j' ? Panel::Journal
                       : key == 'i' ? Panel::Inventory
                                    : Panel::Stats;
        panel = panel == target ? Panel::None : target;
        ClearInput();
        return true;
    }
    if (key == PageUp || key == PageDown)
    {
        UiScroll(key == PageUp ? -1 : 1);
        return true;
    }
    if (panel == Panel::Journal)
    {
        if (key == '\t')
        {
            UiCommand(400 + (1 - uiQuestFilter));
            return true;
        }
        if (key == 'e' || key == '\r')
        {
            UiCommand(402);
            return true;
        }
        if (key == Up || key == Down)
        {
            int count = 0;
            for (const auto& q : UiQuests())
                if (q.complete == (uiQuestFilter == 1))
                    ++count;
            uiQuestList.Move(key == Up ? -1 : 1, count, 8);
            uiDetailLine = 0;
            return true;
        }
    }
    if (panel == Panel::Records && (key == Up || key == Down))
    {
        uiRecordList.Move(key == Up ? -1 : 1, static_cast<int>(journal.size() + uiRecords.size()), 9);
        uiDetailLine = 0;
        return true;
    }
    if (panel == Panel::Inventory)
    {
        if (key == '\t')
        {
            UiCommand(610 + (uiCategory + 1) % 4);
            return true;
        }
        if (key == Up || key == Down || key == Left || key == Right)
        {
            int count = static_cast<int>(InventoryItems().size());
            uiItemList.Move(key == Left ? -1 : key == Right ? 1 : key == Up ? -4 : 4, count, 12);
            return true;
        }
        if (key == '\r')
        {
            auto items = InventoryItems();
            if (uiItemList.selected >= 0 && uiItemList.selected < static_cast<int>(items.size()))
            {
                int item = items[uiItemList.selected];
                if (item == 0)
                    Heal();
                else if (item == 3)
                    UseFieldPouch();
            }
            return true;
        }
    }
    return false;
}

void LevelOne::DrawHud(Renderer& r)
{
    uiTrackerBounds = {-1, -1, 0, 0};
    if (panel != Panel::None)
        return;
    if (bearCave.inside)
    {
        DrawBearCaveHud(r);
        return;
    }
    Ui::Panel(r, {24, 24, 304, 100}, true);
    // A geometric heart keeps the health label legible without another texture dependency.
    r.Ellipse(46, 46, 5, 5, {.94f, .30f, .22f}, 10);
    r.Ellipse(54, 46, 5, 5, {.94f, .30f, .22f}, 10);
    r.Triangle({41, 48}, {59, 48}, {50, 59}, {.94f, .30f, .22f});
    Ui::Label(r, 70, 33, "Lv. " + std::to_string(progress.Level()), Gold, 1.6f, 0, true);
    Ui::Label(r,
        154,
        35,
        std::to_string(health) + " / " + std::to_string(progress.MaxHealth()),
        Cream,
        1.55f,
        0,
        true);
    Meter(r, {40, 74, 272, 16}, static_cast<float>(health) / progress.MaxHealth(), {.84f, .23f, .15f});
    r.Rect(40, 74, 272, 1, {1, .66f, .45f, .65f});
    for (int i = 1; i < 4; ++i)
        r.Rect(40 + 68.f * i, 75, 1, 14, {0, 0, 0, .4f});
    Meter(r,
        {40, 104, 272, 5},
        progress.Level() == 50 ? 1.f
                               : static_cast<float>(progress.ExperienceInLevel()) / progress.NextExperience(),
        {.69f, .76f, .35f});
    int region = map.VillageAt(player);
    const char* wild[] = {"불씨 숲길", "그을린 고향 숲", "교역 초원", "갈림길 황야", "계곡 돌길"};
    std::string location = region < 0 ? wild[map.RegionAt(player)] : map.Villages()[region].name;
    float locationWidth = r.TextWidth(location, 1.55f) + 42;
    Ui::Panel(r, {640 - locationWidth * .5f, 24, locationWidth, 40});
    Ui::Label(r, 661 - locationWidth * .5f, 30, location, Cream, 1.55f, 0, true);
    if (showMap)
        DrawMap(r);
    float top = showMap ? 254.f : 24.f;
    for (const auto& q : UiQuests(false))
        if (q.id == uiTrackedQuest && !q.complete)
        {
            auto text = Ui::LayoutText(r, q.objective, 282, 1.5f);
            int shown = std::max(1, std::min(3, static_cast<int>(text.lines.size())));
            float bodyHeight = 18.f * text.scale + (shown - 1) * text.LineHeight();
            float height = bodyHeight + 132;
            uiTrackerBounds = {920, top, 336, height};
            Ui::Panel(r, uiTrackerBounds, true);
            r.Quad({938, top + 21}, {943, top + 16}, {948, top + 21}, {943, top + 26}, Gold);
            Ui::Label(r, 957, top + 10, q.title, Gold, 1.6f, 270, true);
            text.Draw(r, {940, top + 47, 282, bodyHeight});
            float guideY = top + 52 + bodyHeight;
            if (!q.hasTarget)
            {
                Ui::Label(r, 940, guideY, "목적지 미확인", Muted, 1.25f);
            }
            else
            {
                float direct = Distance(player, q.target);
                bool nearby =
                    direct <= StoryTrailSettings::DestinationDistance && map.ClearLine(player, q.target);
                Point next = q.target;
                std::string status = nearby ? "목적지 근처" : "목적지 방향";
                std::string distanceLabel = "직선 거리 ";
                float remaining = direct;
                int active = q.id == 0 ? ActiveJourneyTrail() : -1;
                if (!nearby && active >= 0)
                {
                    const auto& path = journeyTrails[active].path;
                    if (!path.empty() &&
                        Distance(path.back(), q.target) <= StoryTrailSettings::DestinationDistance)
                    {
                        float nearest = StoryTrailSettings::RejoinDistance;
                        size_t join = path.size();
                        for (size_t i = 0; i < path.size(); ++i)
                        {
                            float gap = Distance(player, path[i]);
                            if (gap <= nearest && map.CanOccupy(path[i]) && map.ClearLine(player, path[i]))
                            {
                                nearest = gap;
                                join = i;
                            }
                        }
                        next = JourneyTarget();
                        if (join < path.size())
                        {
                            status = "경로 위 · 다음 지점";
                            distanceLabel = "경로 거리 약 ";
                            remaining = nearest + Distance(path.back(), q.target);
                            for (size_t i = join + 1; i < path.size(); ++i)
                                remaining += Distance(path[i - 1], path[i]);
                        }
                        else
                            status = "안내 경로에 합류";
                    }
                }
                const char* approach = nullptr;
                if (!nearby && QuestApproach(q.target, next, approach))
                    status = approach;
                Point here = Project(player), there = Project(next);
                Point arrow = Normalize({there.x - here.x, there.y - here.y});
                if (!nearby && Distance(here, there) > 1)
                {
                    Point center = {950, guideY + 12};
                    r.Triangle({center.x + arrow.x * 10, center.y + arrow.y * 10},
                        {center.x - arrow.x * 6 - arrow.y * 6, center.y - arrow.y * 6 + arrow.x * 6},
                        {center.x - arrow.x * 6 + arrow.y * 6, center.y - arrow.y * 6 - arrow.x * 6},
                        Gold);
                }
                std::string action;
                if (nearby)
                {
                    if (q.id >= 1 && q.id <= 5)
                    {
                        int village = q.id - 1;
                        if (NearbyVillageFacility() == village)
                            action = VillageQuestReady(village) ? "E 시설 열기 → 1 보상 받기"
                                                                : "E 시설에서 의뢰 확인";
                    }
                    else if (q.id == 0)
                    {
                        int site = NearbyStorySite();
                        if (site >= 0 && Distance(storySites[site], q.target) < 1.f)
                        {
                            const char* actions[] = {"화덕 조사",
                                "버려진 짐 조사",
                                "피난 전언 조사",
                                "전령의 짐 조사",
                                "보급품 확인",
                                "불씨 표식 확인",
                                "행렬 장부 조사",
                                "거래 명세 조사",
                                "출입 기록 조사",
                                "길목 조사"};
                            action = std::string("E ") + actions[site];
                        }
                        else
                        {
                            int npc = NearestNpc();
                            if (npc >= 0 && Distance(npcs[npc].position, q.target) < 1.f)
                                action = "E " + npcs[npc].name + "에게 말 걸기";
                        }
                    }
                    else if (q.id == 6)
                    {
                        if (!lakeEncounter.following && direct < 2.5f)
                            action = "E 생존자와 동행 재개";
                        else if (lakeEncounter.following)
                            action = "생존자와 함께 치료소로 이동";
                    }
                }
                if (!action.empty())
                {
                    status = action;
                    distanceLabel.clear();
                }
                Ui::Label(r, 970, guideY, status, nearby ? Cream : Gold, 1.25f, 260);
                if (!distanceLabel.empty())
                    Ui::Label(r,
                        970,
                        guideY + 23,
                        distanceLabel + std::to_string(static_cast<int>(std::ceil(remaining))) + "칸",
                        Cream,
                        1.2f,
                        260);
            }
            Ui::Label(r, 940, top + height - 26, "J  여정 보기", Muted, 1.2f);
            break;
        }
    for (int slot = 0; slot < 3; ++slot)
    {
        float x = 24.f + slot * 78;
        bool equipped = slot < 2 && static_cast<int>(progress.equippedWeapon) == slot;
        Ui::Selection(r, {x, 686, 70, 86}, equipped);
        if (slot < 2)
        {
            if (progress.OwnsWeapon(static_cast<PlayerProgress::Weapon>(slot)))
                r.EquipmentIcon(slot, {x + 4, 705}, 62);
            else
                Ui::Label(r, x + 9, 733, "미보유", Muted, 1.2f);
        }
        else
        {
            for (int leaf = 0; leaf < 3; ++leaf)
            {
                float stem = x + 22 + leaf * 8;
                r.Line({stem, 754}, {stem + 14, 715}, 2, {.74f, .79f, .43f});
                r.Ellipse(stem + 5, 730, 6, 13, {.50f, .70f, .30f}, 10);
            }
            Ui::Panel(r, {x + 41, 748, 25, 23});
            Ui::Label(r, x + 46, 749, std::to_string(progress.herbs), Cream, 1.2f, 0, true);
        }
        Ui::Panel(r, {x + 5, 681, 24, 25}, true);
        Ui::Label(r, x + 11, 683, slot == 0 ? "1" : slot == 1 ? "2" : "F", Gold, 1.2f, 0, true);
        if (equipped)
            r.Rect(x + 6, 768, 58, 3, Gold);
    }
    Ui::Panel(r, {24, 640, 226, 33});
    Ui::KeyHint(r, {33, 643}, "V", dodgeCooldown > 0 ? "회피 대기" : "회피 가능");
    Ui::Panel(r, {930, 741, 326, 38});
    Ui::Label(r, 944, 747, "J 여정 · I 가방 · H 안내", Cream, 1.35f);
    if (progress.AvailablePoints() > 0)
    {
        Ui::Panel(r, {24, 133, 244, 35}, true);
        Ui::Label(
            r, 37, 138, "C 성장 포인트 " + std::to_string(progress.AvailablePoints()), Gold, 1.3f, 0, true);
    }
    if (noticeTimer > 0)
    {
        auto text = Ui::LayoutText(r, notice, 672, 1.2f);
        Ui::Panel(r, {290, 125, 700, std::min(92.f, text.Height() + 18)});
        text.Draw(r, {304, 134, 672, 75}, 0, Gold);
    }
    // A single prompt. Scene-specific handlers retain the original interaction priority.
    std::string prompt;
    Point anchor = {640, 617};
    bool lootNear = false;
    for (const auto& item : loot)
        if (Distance(player, item.position) <= 1.6f && map.ClearLine(player, item.position))
            lootNear = true;
    int landmark = NearbyLandmark(), facility = NearbyVillageFacility(), npc = NearestNpc();
    if (landmark >= 0)
        prompt = landmark == 0 ? (lookoutElevation > 0 ? "지름길 내려가기" : "감시탑 오르기")
                 : landmark == 1
                     ? (progress.restCampEnabled
                               ? "쉼터에서 휴식"
                               : "쉼터 수선 · 가죽 " + std::to_string(RewardSettings::ShelterRepairHides) +
                                     " · 고철 " + std::to_string(RewardSettings::ShelterRepairSalvage))
                     : "약초 채집";
    else if (NearbyVillageBoard() >= 0)
        prompt = "마을 게시판 읽기";
    else if (facility >= 0)
        prompt = VillageTitle(facility);
    else if (NearbyStorySite() >= 0)
        prompt = "흔적 조사";
    else if (lootNear)
        prompt = "아이템 획득";
    else if (npc >= 0)
    {
        prompt = npcs[npc].name + " 대화";
        anchor = Project(npcs[npc].position, 90);
        anchor.x = std::max(180.f, std::min(anchor.x, 850.f));
        anchor.y = std::max(180.f, std::min(anchor.y, 610.f));
    }
    else if (Distance(player, map.Camp()) < 2)
        prompt = "캠프에서 회복";
    if (!prompt.empty())
    {
        float width = std::min(620.f, r.TextWidth(prompt, 1.2f) + 65);
        anchor.x = std::max(24.f + width * .5f, std::min(anchor.x, 900.f - width * .5f));
        Ui::Panel(r, {anchor.x - width * .5f, anchor.y, width, 35});
        Ui::Label(r, anchor.x - width * .5f + 12, anchor.y + 6, "[E] " + prompt, Gold, 1.2f, width - 24);
    }
    else
    {
        Ui::Panel(r, {415, 741, 416, 38});
        Ui::Label(r, 431, 747, "E 조사 · 대화 · 주변 상호작용", Cream, 1.35f);
    }
    if (playerVillageCargo >= 0)
    {
        const auto& link = villageLinks[playerVillageCargo];
        if (link.receiver >= 0 && link.receiver < static_cast<int>(npcs.size()))
            Ui::LayoutText(r, "운반 중 · " + npcs[link.receiver].name + "에게 E 전달", 550, 1.1f)
                .Draw(r, {350, 704, 550, 40}, 0, Gold);
    }
    if (caravan.discovered && caravan.stage == CaravanStage::Blocked && Distance(player, caravan.site) < 22)
    {
        int remaining = 0;
        for (int i : caravan.wolves)
            if (i >= 0 && i < static_cast<int>(enemies.size()) && !enemies[i].dead)
                ++remaining;
        Ui::Label(r, 350, 84, "짐수레를 막은 늑대 " + std::to_string(remaining) + "마리", Gold, 1.2f);
    }
    if (warriorCamp.discovered && warriorCamp.health > 0 && Distance(player, warriorCamp.site) < 16)
        Ui::Label(r, 350, 84, "전사 야영지 · 방패의 측면과 공격 후 빈틈을 노리세요", Gold, 1.05f);
    DrawUiAmbient(r);
    for (const auto& popup : popups)
    {
        Point p = Project(popup.position, 55 + (1.3f - popup.life) * 26);
        Color c = popup.color;
        c.a = std::min(1.f, popup.life * 2);
        Ui::Label(r, p.x - r.TextWidth(popup.text, 1.3f) * .5f, p.y, popup.text, c, 1.3f);
    }
    if (saveFailed)
        Ui::Label(r, 350, 674, "진행 저장 실패 · 실행 폴더의 쓰기 권한을 확인하세요.", {1, .43f, .26f}, 1.1f);
}

void LevelOne::UiAmbientLine(int actor, const std::string& text, float duration, int partner)
{
    if (actor < 0 || actor >= static_cast<int>(npcs.size()) || text.empty())
        return;
    const auto& n = npcs[actor];
    if (n.health <= 0)
        return;
    for (const auto& line : uiSpeech)
        if (line.actor == actor && line.text == text && line.until > clock)
            return;
    if (uiSpeech.size() >= 32)
        uiSpeech.erase(uiSpeech.begin());
    uiSpeech.push_back({actor, text, clock + duration, partner});
    if (!bearCave.inside && Distance(player, n.position) < 12 && map.ClearLine(player, n.position))
        UiAddRecord("주변에서 들은 말 · " + n.name, text);
}

void LevelOne::DrawUiAmbient(Renderer& r)
{
    uiSpeech.erase(std::remove_if(uiSpeech.begin(),
                       uiSpeech.end(),
                       [&](const UiSpeech& s)
                       {
                           return s.until <= clock ||
                                  (s.partner >= 0 && ResidentTalkPartner(s.actor) != s.partner);
                       }),
        uiSpeech.end());
    std::vector<Ui::Bounds> occupied;
    for (auto it = uiSpeech.rbegin(); it != uiSpeech.rend() && occupied.size() < 3; ++it)
    {
        if (it->actor < 0 || it->actor >= static_cast<int>(npcs.size()))
            continue;
        const auto& n = npcs[it->actor];
        if (n.health <= 0 || !Visible(n.position, 0.f))
            continue;
        if (it->partner >= 0 &&
            (it->partner >= static_cast<int>(npcs.size()) || !Visible(npcs[it->partner].position, 0.f)))
            continue;
        Point p = Project(n.position, 97);
        auto text = Ui::LayoutText(r, it->text, 218, 1.f);
        float height = text.Height() + 16.f;
        Ui::Bounds box{};
        bool fits = false;
        for (float offset : {0.f, -125.f, 125.f, -210.f, 210.f})
        {
            box = {std::clamp(p.x - 120.f + offset, 12.f, 1028.f),
                std::clamp(p.y - height - 12.f, 108.f, 726.f - height),
                240.f,
                height};
            if (std::fabs(p.x - (box.x + 120.f)) > 235.f || std::fabs(p.y - (box.y + box.height)) > 100.f ||
                Overlap(box, uiTrackerBounds) || (showMap && Overlap(box, {1032.f, 24.f, 236.f, 214.f})))
                continue;
            fits = std::none_of(occupied.begin(),
                occupied.end(),
                [&](const Ui::Bounds& other)
                {
                    return Overlap(other, box);
                });
            if (fits)
                break;
        }
        if (!fits)
        {
            if (!occupied.empty())
                continue;
            // 주변 대화가 HUD 뒤에서 통째로 사라지지 않도록 아래쪽에 띄움.
            box = {std::clamp(p.x - 120.f, 12.f, 1028.f), 650.f - height, 240.f, height};
            p.y = std::clamp(p.y, 612.f, 670.f);
        }
        const Color bubble{.07f, .10f, .08f, .95f};
        const float tail = std::clamp(p.x, box.x + 10.f, box.x + box.width - 10.f);
        const float bottom = box.y + box.height;
        r.Triangle({tail - 6.f, bottom - 1.f}, {tail + 6.f, bottom - 1.f}, {p.x, p.y}, bubble);
        r.Rect(box.x, box.y, box.width, box.height, bubble);
        text.Draw(r, {box.x + 11.f, box.y + 8.f, 218.f, height - 12.f});
        occupied.push_back(box);
    }
}

void LevelOne::DrawWorldMap(Renderer& r)
{
    uiHits.clear();
    DrawUiChrome(r, "발견한 세계");
    constexpr float left = 58, top = 143;
    float scale = std::min(795.f / LevelMap::Width, 570.f / LevelMap::Height);
    auto position = [=](Point p)
    {
        return Point{
            left + (p.x + LevelMap::Width * .5f) * scale, top + (p.y + LevelMap::Height * .5f) * scale};
    };
    Ui::Panel(r, {44, 134, 820, 595});
    Ui::Panel(r, {880, 134, 356, 595});
    for (int y = 0; y < LevelMap::Height; y += 4)
        for (int x = 0; x < LevelMap::Width; x += 4)
        {
            int cell = y * LevelMap::Width + x;
            Point center = map.Center(cell);
            bool known = MapExplored(center);
            auto ground = map.GroundAt(cell);
            Color color = !known                            ? Color(.045f, .06f, .055f)
                          : ground == LevelMap::Tile::Water ? Color(.16f, .39f, .42f)
                          : ground == LevelMap::Tile::Dirt  ? Color(.5f, .4f, .26f)
                                                            : Color(.26f, .34f, .22f);
            r.Rect(left + x * scale,
                top + y * scale,
                scale * std::min(4, LevelMap::Width - x) + .1f,
                scale * std::min(4, LevelMap::Height - y) + .1f,
                color);
        }
    for (const auto& prop : map.DensityProps())
        if (prop.asset < 4 && MapExplored(prop.position))
        {
            Point p = position(prop.position);
            r.Rect(p.x - prop.halfSize.x * scale,
                p.y - prop.halfSize.y * scale,
                prop.halfSize.x * scale * 2,
                prop.halfSize.y * scale * 2,
                {.73f, .57f, .37f});
        }
    for (const auto& village : map.Villages())
        if (MapExplored(village.center))
        {
            Point p = position(village.center);
            r.Rect(p.x - 3, p.y - 3, 6, 6, Gold);
            Ui::Label(r, p.x + 6, p.y - 12, village.name, Cream, .85f);
        }

    std::array<bool, 5> shownOutskirts{};
    const char* outskirtsNames[] = {
        "피난 숲길", "벌목·재건 작업장", "교역 운반로", "밭두렁·둔덕", "개울 횡단 구간"};
    for (const auto& prop : map.OutskirtsProps())
        if (!shownOutskirts[prop.village] && MapExplored(prop.position))
        {
            shownOutskirts[prop.village] = true;
            Point p = position(prop.position);
            r.Rect(p.x - 2, p.y - 2, 4, 4, {.63f, .78f, .56f});
            Ui::Label(r, p.x + 5, p.y + 3, outskirtsNames[prop.village], {.63f, .78f, .56f}, .75f);
        }

    enum class SiteStatus
    {
        Open,
        Resolved,
        Reward,
        Discovered
    };
    const Color green{.49f, .87f, .54f}, violet{.76f, .62f, .95f};
    float row = 188.f;
    int siteNumber = 0;
    Ui::Label(r, 900, 151, "발견한 탐험 장소", Gold, 1.45f);
    auto site = [&](Point world, const std::string& name, SiteStatus status)
    {
        Color color = status == SiteStatus::Reward       ? green
                      : status == SiteStatus::Resolved   ? Muted
                      : status == SiteStatus::Discovered ? violet
                                                         : Gold;
        const char* state = status == SiteStatus::Reward       ? "보상 남음"
                            : status == SiteStatus::Resolved   ? "해결"
                            : status == SiteStatus::Discovered ? "발견"
                                                               : "미해결";
        Point p = position(world);
        std::string number = std::to_string(++siteNumber);
        r.Ellipse(p.x, p.y, 5, 5, color, 8);
        Ui::Label(r, p.x + 7, p.y - 13, number, color, .9f);
        Ui::Label(r, 900, row, number + "  " + name + " · " + state, color, 1.05f, 315);
        row += 32.f;
    };
    if (NorthwestKnown(0))
        site(northwestRegion.sites[0], "버려진 초소", SiteStatus::Discovered);
    if (NorthwestKnown(1))
        site(northwestRegion.sites[1], "산적 야영지", SiteStatus::Discovered);
    if (NorthwestKnown(2))
    {
        auto state = NorthwestProgress();
        site(northwestRegion.sites[2],
            "폐허 산성",
            state == FortressProgress::Complete ? SiteStatus::Resolved
            : state == FortressProgress::Reward ? SiteStatus::Reward
                                                : SiteStatus::Open);
    }
    for (size_t i = 0; i < bearCaves.size(); ++i)
    {
        const auto& cave = bearCave.inside && activeBearCave == static_cast<int>(i) ? bearCave : bearCaves[i];
        if (cave.placed && cave.discovered)
            site(cave.position,
                "곰의 굴 " + std::to_string(i + 1),
                cave.claimed   ? SiteStatus::Resolved
                : cave.cleared ? SiteStatus::Reward
                               : SiteStatus::Open);
    }
    if (lakeEncounter.discovered)
        site(lakeEncounter.camp,
            "호숫가 야영지",
            lakeEncounter.completed ? SiteStatus::Resolved : SiteStatus::Open);
    const auto& parcel = roadsideParcel;
    SiteStatus parcelStatus =
        parcel.delivered || (parcel.reported && !parcel.metOwner) ? SiteStatus::Resolved : SiteStatus::Open;
    if (parcel.inspected)
        site(parcel.clue, "길가의 짐", parcelStatus);
    if (parcel.metOwner)
        site(parcel.shelter, "운송인의 쉼터", parcelStatus);
    if (landmarks[1].placed && (progress.discoveredLandmarks & (1u << 1)))
        site(landmarks[1].position,
            "숲속 쉼터",
            progress.restCampEnabled ? SiteStatus::Resolved : SiteStatus::Open);
    for (size_t i = 0; i < landmarks.size(); ++i)
        if (i != 1 && landmarks[i].placed && MapExplored(landmarks[i].position))
        {
            Point p = position(landmarks[i].position);
            r.Rect(p.x - 2, p.y - 2, 4, 4, violet);
        }
    if (siteNumber == 0)
        Ui::Label(r, 900, row, "아직 발견한 탐험 장소가 없습니다.", Muted, 1.05f);
    Point hero = position(bearCave.inside ? bearCave.returnPoint : player);
    r.Ellipse(hero.x, hero.y, 5, 5, Cream, 10);
    Point target;
    if (UiTrackedTarget(target) && MapExplored(target))
    {
        Point p = position(target);
        r.Ellipse(p.x, p.y, 8, 8, Gold, 10);
        Ui::Label(r, p.x + 10, p.y + 4, "추적 목표", Gold, .9f);
    }
    Ui::LayoutText(r,
        "금색 · 미해결 / 추적 목표\n초록 · 보상 남음    회색 · 해결\n보라 · 발견    흰색 · 현재 위치\nJ 여정에서 추적 목표 선택",
        312,
        1.05f)
        .Draw(r, {900, 552, 312, 155});
}
