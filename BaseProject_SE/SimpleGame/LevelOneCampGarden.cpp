#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/VillageDensityLayout.h"

namespace
{
    constexpr float GrowingSeconds = 30.f;
    constexpr float CookingSeconds = 8.f;
    constexpr float WorkRange = 2.f;
}

void LevelOne::BeginCampGarden()
{
    campGarden = {};
    if (campStory.actors[0] < 0)
        return;
    const auto& props = map.DensityProps();
    for (size_t i = 0; i < props.size(); ++i)
    {
        const auto& crop = props[i];
        if (crop.village != 0 || crop.asset != VillageDensityResources::Crop_Root_Planted)
            continue;
        for (int cell : map.NearbyOpenCells(crop.position, 3.f))
        {
            Point point = map.Center(cell);
            if (Distance(point, crop.position) < .8f || map.VillageAt(point) != 0 ||
                !map.CanOccupy(point) || !map.ClearLine(point, crop.position) ||
                map.FindPath(npcs[campStory.actors[0]].home, point).empty())
                continue;
            campGarden.crop = static_cast<int>(i);
            campGarden.workPoint = point;
            return;
        }
    }
}

const char* LevelOne::CampGardenPrompt() const
{
    switch (campGarden.stage)
    {
        case CampGarden::Stage::Dry: return "E · 공동 텃밭 물주기";
        case CampGarden::Stage::Growing:
            return clock < campGarden.readyAt ? "공동 텃밭 · 자라는 중" : "E · 뿌리채소 수확";
        default: return "공동 텃밭 · 수확 완료";
    }
}

bool LevelOne::InteractCampGarden()
{
    using Stage = CampGarden::Stage;
    if (campGarden.crop < 0 || health <= 0 || bearCave.inside ||
        Distance(player, campGarden.workPoint) >= WorkRange || !map.ClearLine(player, campGarden.workPoint))
        return false;

    if (campGarden.stage == Stage::Dry)
    {
        campGarden.stage = Stage::Growing;
        campGarden.readyAt = clock + GrowingSeconds;
        Notice("공동 텃밭에 물을 줬다. 잠시 뒤 뿌리채소를 거둘 수 있다.");
    }
    else if (campGarden.stage == Stage::Growing)
    {
        if (clock < campGarden.readyAt)
            Notice("아직 뿌리채소가 자라고 있다.");
        else
        {
            campGarden.stage = Stage::Harvested;
            journal.push_back("공동 텃밭에서 뿌리채소를 거뒀다. 로엔에게 가져가 함께 식사를 준비하자.");
            Notice("수확 완료 · 배급지기 로엔에게 작물을 가져가자.");
        }
    }
    else
        return false;
    return true;
}

void LevelOne::CampMealAction()
{
    using Stage = CampGarden::Stage;
    int cook = campStory.actors[0];
    if (panel != Panel::CampStory || cook < 0 || campStory.selected != cook || health <= 0 ||
        npcs[cook].health <= 0 || Distance(player, npcs[cook].position) >= 3.f ||
        !map.ClearLine(player, npcs[cook].position))
        return;
    const auto& relations = npcs[cook].relations;
    auto trust = relations.find(-1);
    if (trust != relations.end() && trust->second < -10)
    {
        Notice("로엔: 지금은 솥을 함께 맡기 어렵겠소.");
        return;
    }
    if (campGarden.stage == Stage::Harvested)
    {
        campGarden.stage = Stage::Cooking;
        campGarden.readyAt = clock + CookingSeconds;
        panel = Panel::None;
        ClearInput();
        Notice("로엔과 채소를 손질해 공동 솥에 넣었다. 잠시 뒤 식사에 합류할 수 있다.");
        return;
    }
    if (campGarden.stage != Stage::Cooking || clock < campGarden.readyAt)
        return;

    campGarden.stage = Stage::Shared;
    journal.push_back("공동 식사 · 텃밭에서 기른 작물로 로엔과 솥을 채우고 함께 식사했다.");
    std::string supplies = GrantQuestItems({2, 0, 0});
    OpenStory("공동 식사", "로엔: 한 그릇 더 뜨시오. 길에서 쓸 약초도 좀 챙겨 두었소.\n\n" + supplies);
    Save();
}
