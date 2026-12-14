#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>

namespace
{
    constexpr int HuntGoals[] = {0, 3, 0, 3, 1};
}

std::string LevelOne::GrantQuestItems(RewardSettings::Items reward)
{
    int herbs = std::max(0, std::min(reward.herbs, 999 - progress.herbs));
    int hides = std::max(0, std::min(reward.hides, 999999 - progress.hides));
    int salvage = std::max(0, std::min(reward.salvage, 999 - progress.salvage));
    progress.herbs += herbs;
    progress.hides += hides;
    progress.salvage += salvage;
    std::string summary = "약초 +" + std::to_string(herbs) + " · 가죽 +" + std::to_string(hides) +
                          " · 고철 +" + std::to_string(salvage);
    journal.push_back("보급품 획득 · " + summary);
    return summary;
}

std::string LevelOne::VillageTitle(int village) const
{
    const char* titles[] = {
        "불씨 약초소", "고향 사냥꾼 작업터", "교역 대장간", "피난민 가죽공방", "계곡 수호 제단"};
    return village >= 0 && village < 5 ? titles[village] : "마을 시설";
}

std::string LevelOne::VillageDescription(int village) const
{
    const char* descriptions[] = {
        "약초 3개를 지원하면 약초 사용 회복량이 35에서 50으로 증가합니다.\n전용 치료: 약초 1개로 생명력 완전 회복.",
        "마을 밖 중앙 황야의 멧돼지 3마리를 사냥하세요.\n보상: 사냥 부적(맹수 피해 +2)과 추가 보급품. 고철은 교역 대장간에서 사용합니다.",
        "고철 3개와 가죽 4개로 무기를 보강합니다.\n보상: 검과 창 공격력 영구 +3. 전용 교환은 가죽 1개당 약초 1개입니다.",
        "정착지 외곽 중앙 황야의 늑대 3마리를 물리치세요.\n보상: 보강 가죽옷(방어 +3). 가죽 3개를 고철 1개로 바꿀 수도 있습니다.",
        "계곡 밖 중앙 황야의 포식자 우두머리를 사냥하세요.\n보상: 수호 매듭(최대 생명력 +40). 붉은 돌진 예고를 피하고 빈틈을 노리세요."};
    if (village < 0 || village >= 5)
        return "";
    const auto& items = RewardSettings::Village[village];
    return std::string(descriptions[village]) + "\n추가 보급: 약초 " + std::to_string(items.herbs) +
           " · 가죽 " + std::to_string(items.hides) + " · 고철 " + std::to_string(items.salvage);
}

bool LevelOne::VillageQuestReady(int village) const
{
    if (HuntGoals[village] > 0)
        return progress.townKills[village] >= HuntGoals[village];
    if (village == 0)
        return progress.herbs >= 3;
    return progress.salvage >= 3 && progress.hides >= 4;
}

std::string LevelOne::VillageQuestStatus(int village) const
{
    int state = progress.townStates[village];
    if (state == 0)
    {
        return "아직 의뢰를 받지 않았습니다. 1로 시작할 수 있습니다.";
    }
    if (state == 3)
    {
        return "완료 · 전용 보상을 받았습니다. 효과는 저장되어 계속 유지됩니다.";
    }
    if (HuntGoals[village] > 0)
    {
        const char* animals[] = {"", "멧돼지", "", "늑대", "포식자 우두머리"};
        return std::string(animals[village]) + " " + std::to_string(progress.townKills[village]) + " / " +
               std::to_string(HuntGoals[village]) +
               (VillageQuestReady(village) ? " · 보상 수령 가능" : " · 중앙 황야에서 사냥");
    }
    if (village == 0)
    {
        return "약초 " + std::to_string(std::min(progress.herbs, 3)) + " / 3" +
               (VillageQuestReady(village) ? " · 회복법 보상 수령 가능" : " · 약초 모으기");
    }
    return "고철 " + std::to_string(std::min(progress.salvage, 3)) + " / 3 · 가죽 " +
           std::to_string(std::min(progress.hides, 4)) + " / 4" +
           (VillageQuestReady(village) ? " · 무기 강화 보상 수령 가능" : " · 재료 모으기");
}

void LevelOne::BeginVillageActivities()
{
    villageActivities = {};
    selectedVillage = -1;
    std::vector<Point> clearings;
    for (int village = 0; village < 5; ++village)
    {
        auto& activity = villageActivities[village];
        Point center = map.Villages()[village].center;
        Point desired = map.Workplace(village);
        const ModelKind facilityBuildings[] = {ModelKind::VillageClinic,
            ModelKind::VillageCarpenter,
            ModelKind::VillageForge,
            ModelKind::VillageLeather,
            ModelKind::VillageGranary};
        float buildingDistance = 1000000.f;
        for (size_t i = 0; i < map.Buildings().size(); ++i)
        {
            const auto& building = map.Buildings()[i];
            if (building.village != village || building.kind != facilityBuildings[village] || building.ruined)
                continue;
            float distance = Distance(building.position, desired);
            if (distance < buildingDistance)
            {
                activity.building = static_cast<int>(i);
                buildingDistance = distance;
            }
        }
        float best = 1000000;
        for (int cell : map.OpenCells())
        {
            Point point = map.Center(cell);
            float score = Distance(point, desired);
            if (score >= best || map.VillageAt(point) != village || !map.CanOccupy(point))
            {
                continue;
            }
            bool free = true;
            for (Point site : storySites)
            {
                free = free && Distance(site, point) > 4;
            }
            if (free)
            {
                best = score;
                activity.facility = point;
            }
        }
        if (best == 1000000)
        {
            continue;
        }
        activity.placed = true;
        clearings.push_back(activity.facility);
        if (HuntGoals[village] == 0)
        {
            continue;
        }
        Point direction = Normalize({-center.x, -center.y});
        for (int slot = 0; slot < HuntGoals[village]; ++slot)
        {
            Point desiredSpawn = {center.x + direction.x * 27 - direction.y * (slot - 1) * 4,
                center.y + direction.y * 27 + direction.x * (slot - 1) * 4};
            float scoreBest = 1000000;
            activity.spawns[slot] = activity.facility;
            for (int cell : map.OpenCells())
            {
                Point point = map.Center(cell);
                float score = Distance(point, desiredSpawn);
                if (score >= scoreBest || map.VillageAt(point) >= 0 || !map.CanOccupy(point) ||
                    Distance(point, center) < map.Villages()[village].radius + 5 ||
                    (warriorCamp.placed && Distance(point, warriorCamp.site) < 16) ||
                    (caravan.stage != CaravanStage::Absent && Distance(point, caravan.site) < 20))
                {
                    continue;
                }
                bool free = true;
                for (int previous = 0; previous < slot; ++previous)
                {
                    free = free && Distance(point, activity.spawns[previous]) > 3;
                }
                if (free)
                {
                    scoreBest = score;
                    activity.spawns[slot] = point;
                }
            }
            clearings.push_back(activity.spawns[slot]);
        }
    }
    // Reserve hunting clearings once, independently of accepting a commission.
    map.ClearTrailScenery(clearings);
    flowTarget = -1;
    pathTimer = 0;
    for (int village = 0; village < 5; ++village)
    {
        SpawnVillageThreats(village);
    }
}

void LevelOne::SpawnVillageThreats(int village)
{
    if (!villageActivities[village].placed || progress.townStates[village] != 1)
    {
        return;
    }
    for (int i = progress.townKills[village]; i < HuntGoals[village]; ++i)
    {
        Enemy enemy;
        enemy.home = enemy.position = villageActivities[village].spawns[i];
        enemy.kind = village == 1 ? 0 : 1;
        enemy.maxHealth = enemy.health = village == 4 ? 180 : enemy.kind ? 56 : 42;
        enemy.cooldown = .5f + i * .5f;
        enemy.villageThreat = village;
        enemies.push_back(enemy);
    }
}

void LevelOne::UpdateVillageActivities()
{
    bool changed = false;
    for (auto& enemy : enemies)
    {
        int village = enemy.villageThreat;
        if (village < 0 || !enemy.dead || enemy.villageCredited)
        {
            continue;
        }
        enemy.villageCredited = true;
        if (progress.townStates[village] == 1 || progress.townStates[village] == 2)
        {
            progress.townKills[village] = std::min(HuntGoals[village], progress.townKills[village] + 1);
            changed = true;
        }
    }
    for (int village = 0; village < 5; ++village)
    {
        int& state = progress.townStates[village];
        if (state != 1 && state != 2)
        {
            continue;
        }
        bool ready = VillageQuestReady(village);
        int next = ready ? 2 : 1;
        if (next != state)
        {
            state = next;
            changed = true;
            if (ready)
            {
                Notice(VillageTitle(village) + ": 의뢰 조건을 채웠습니다. 마을 시설에서 보상을 받으세요.");
            }
        }
    }
    if (changed)
    {
        Save();
    }
}

int LevelOne::NearbyVillageFacility() const
{
    for (int village = 0; village < 5; ++village)
    {
        const auto& activity = villageActivities[village];
        if (activity.placed && Distance(player, activity.facility) < 2.1f &&
            map.ClearLine(player, activity.facility))
        {
            return village;
        }
    }
    return -1;
}

void LevelOne::BeginVillageBoards()
{
    placedVillageBoards = 0;
    boardRequestStates = {};
    for (int village = 0; village < 5; ++village)
    {
        if (!villageActivities[village].placed)
            continue;
        Point facility = villageActivities[village].facility;
        for (int cell : map.NearbyOpenCells({facility.x + 5, facility.y + 3}, 7.f))
        {
            Point point = map.Center(cell);
            if (map.VillageAt(point) != village || map.IsStructure(cell) || !map.CanOccupy(point) ||
                Distance(point, facility) < 4.5f || !map.ClearLine(point, facility))
                continue;
            villageBoards[village] = point;
            placedVillageBoards |= 1u << village;
            break;
        }
    }
}

int LevelOne::NearbyVillageBoard() const
{
    if (bearCave.inside || health <= 0)
        return -1;
    for (int village = 0; village < 5; ++village)
        if ((placedVillageBoards & (1u << village)) && Distance(player, villageBoards[village]) < 2.f &&
            map.ClearLine(player, villageBoards[village]))
            return village;
    return -1;
}

bool LevelOne::InteractVillageBoard()
{
    int village = NearbyVillageBoard();
    if (village < 0)
        return false;
    OpenStory("마을 의뢰 게시판", "");
    selectedVillage = village;
    panel = Panel::VillageBoard;
    return true;
}

const LevelOne::BoardRequest& LevelOne::VillageBoardRequest(int village, int slot)
{
    static constexpr BoardRequest requests[5][2] = {
        {{"공동 식탁의 약초", 2, 0, 0}, {"피난민 깔개 손질", 0, 2, 0}},
        {{"재건 작업장의 못", 0, 0, 2}, {"사냥꾼의 손잡이 감개", 0, 2, 0}},
        {{"운반용 가죽끈", 0, 3, 0}, {"대장간의 예비 철물", 0, 0, 3}},
        {{"붕대에 쓸 약초", 3, 0, 0}, {"들것의 예비 부품", 0, 1, 2}},
        {{"계곡 치료소의 비축분", 3, 0, 0}, {"물길 작업용 끈과 철물", 0, 2, 2}}};
    return requests[village][slot];
}

void LevelOne::AcceptVillageCommission(int village)
{
    if (progress.townStates[village] != 0)
        return;
    progress.townStates[village] = 1;
    journal.push_back(VillageTitle(village) + "의 의뢰를 받았다.");
    SpawnVillageThreats(village);
    UpdateVillageActivities();
    Save();
}

void LevelOne::VillageBoardAction(int action)
{
    int village = NearbyVillageBoard();
    if (panel != Panel::VillageBoard || village < 0 || village != selectedVillage)
        return;
    if (action == 1)
    {
        if (progress.townStates[village] == 0)
        {
            AcceptVillageCommission(village);
            Notice("의뢰를 받았습니다. J에서 확인할 수 있습니다.");
        }
        return;
    }
    if (action < 2 || action > 3)
        return;
    int slot = action - 2;
    int& state = boardRequestStates[village][slot];
    const auto& request = VillageBoardRequest(village, slot);
    if (state == 0)
    {
        state = 1;
        journal.push_back(std::string(request.title) + " 의뢰를 받았다.");
        Notice(std::string("의뢰 수락 · ") + request.title);
        Save();
        return;
    }
    if (state != 1 || progress.herbs < request.herbs || progress.hides < request.hides ||
        progress.salvage < request.salvage)
        return;
    progress.herbs -= request.herbs;
    progress.hides -= request.hides;
    progress.salvage -= request.salvage;
    state = 2;
    int maximum = progress.MaxHealth();
    progress.AddExperience(25);
    health += progress.MaxHealth() - maximum;
    journal.push_back(std::string(request.title) + " · 요청한 물품을 인계했다.");
    if (uiTrackedQuest == 60 + village * 2 + slot)
        uiTrackedQuest = -1;
    Notice(std::string("물품 인계 완료 · ") + request.title + " · 경험치 25");
    Save();
}

bool LevelOne::InteractVillageFacility()
{
    int village = NearbyVillageFacility();
    if (village < 0)
    {
        return false;
    }
    selectedVillage = village;
    panel = Panel::Village;
    hitPending = false;
    attackAge = progress.AttackDuration();
    ClearInput();
    return true;
}

void LevelOne::VillageAction(int action)
{
    int village = selectedVillage;
    if (village < 0 || village >= 5 || health <= 0)
    {
        return;
    }
    if (action == 4)
    {
        if (village != 3 || NearbyVillageFacility() != village || progress.ownsSkinningKit)
            return;
        if (progress.hides < RewardSettings::SkinningKitHides ||
            progress.salvage < RewardSettings::SkinningKitSalvage)
        {
            Notice("손질 도구 제작에 필요한 가죽과 고철이 부족합니다.");
            return;
        }
        progress.hides -= RewardSettings::SkinningKitHides;
        progress.salvage -= RewardSettings::SkinningKitSalvage;
        progress.ownsSkinningKit = true;
        Notice("손질 도구 제작 완료 · 일반 사냥 드롭의 가죽이 늘어납니다.");
        Save();
        return;
    }
    if (action == 3)
    {
        if (NearbyVillageFacility() != village)
            return;
        if (village == 2)
        {
            int slot = progress.equippedWeapon == PlayerProgress::Weapon::Spear ? 1 : 0;
            int& rank = progress.weaponUpgrades[slot];
            int cost = RewardSettings::WeaponUpgradeSalvage + rank;
            if (!progress.OwnsWeapon(progress.equippedWeapon) || rank >= RewardSettings::WeaponUpgradeLimit)
                Notice("더 보강할 수 있는 장착 무기가 없습니다.");
            else if (progress.hides < RewardSettings::WeaponUpgradeHides || progress.salvage < cost)
                Notice("무기 보강에 필요한 가죽과 고철이 부족합니다.");
            else
            {
                progress.hides -= RewardSettings::WeaponUpgradeHides;
                progress.salvage -= cost;
                ++rank;
                Notice(std::string(progress.WeaponName()) + " +" + std::to_string(rank) + " 보강 완료");
                Save();
            }
        }
        else if (village == 3)
        {
            if (progress.fieldPouches >= RewardSettings::FieldPouchLimit)
                Notice("야전 응급주머니를 더 들 수 없습니다.");
            else if (progress.hides < RewardSettings::FieldPouchHides ||
                     progress.herbs < RewardSettings::FieldPouchHerbs)
                Notice("응급주머니 제작에 필요한 가죽과 약초가 부족합니다.");
            else
            {
                progress.hides -= RewardSettings::FieldPouchHides;
                progress.herbs -= RewardSettings::FieldPouchHerbs;
                ++progress.fieldPouches;
                Notice("야전 응급주머니 제작 완료 · 가방에서 사용");
                Save();
            }
        }
        return;
    }
    if (action != 1 && action != 2)
        return;
    if (action == 2)
    {
        if (village == 0)
        {
            if ((progress.herbs < 1 && supplyStory.campStock <= 0) || health >= progress.MaxHealth())
            {
                Notice("치료하려면 약초 1개와 치료할 상처가 필요합니다.");
                return;
            }
            if (supplyStory.campStock > 0)
            {
                --supplyStory.campStock;
            }
            else
            {
                --progress.herbs;
            }
            health = progress.MaxHealth();
            Notice("불씨 약초소에서 회복했습니다. 공동 보급이 있으면 먼저 사용합니다.");
        }
        else if (village == 2)
        {
            if (progress.hides < 1 || progress.herbs >= 999)
            {
                Notice("교환할 가죽 1개와 가방의 약초 여유 공간이 필요합니다.");
                return;
            }
            --progress.hides;
            ++progress.herbs;
            Notice("교역마을 특별가: 가죽 1개를 약초 1개로 교환했습니다.");
        }
        else if (village == 3)
        {
            if (progress.hides < 3 || progress.salvage >= 999)
            {
                Notice("고철 교환에는 가죽 3개가 필요합니다.");
                return;
            }
            progress.hides -= 3;
            ++progress.salvage;
            Notice("피난민 공방에서 가죽 3개를 고철 1개로 바꿨습니다.");
        }
        else
        {
            OpenStory("마을마다 다른 도움",
                "고향: 사냥 부적과 고철\n불씨 캠프: 약초 회복법\n교역마을: 고철과 가죽으로 무기 강화\n갈림길 정착지: 방어구 보강과 고철 교환\n첫 불의 계곡: 우두머리 사냥과 수호 매듭");
            return;
        }
        UpdateVillageActivities();
        Save();
        return;
    }
    int& state = progress.townStates[village];
    if (state == 3)
    {
        Notice("이미 이 마을의 전용 보상을 받았습니다. 효과는 계속 유지됩니다.");
        return;
    }
    if (state == 0)
    {
        AcceptVillageCommission(village);
        return;
    }
    bool ready = VillageQuestReady(village);
    if (!ready)
    {
        Notice(VillageQuestStatus(village));
        return;
    }
    if (village == 0)
    {
        progress.herbs -= 3;
        supplyStory.campStock = std::min(30, supplyStory.campStock + 3);
    }
    else if (village == 2)
    {
        progress.salvage -= 3;
        progress.hides -= 4;
    }
    int maximum = progress.MaxHealth();
    state = 3;
    std::string items = GrantQuestItems(RewardSettings::Village[village]);
    const int experience[] = {60, 80, 100, 100, 180};
    progress.AddExperience(experience[village]);
    health += progress.MaxHealth() - maximum;
    journal.push_back(VillageTitle(village) + "의 전용 보상을 받았다.");
    NpcEvent("village_commission",
        -1,
        -2,
        villageActivities[village].facility,
        "플레이어가 " + VillageTitle(village) + "의 의뢰를 완료");
    Save();
    Notice(VillageTitle(village) + ": 전용 보상 획득! · " + items);
}
