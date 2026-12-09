#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/PreparationLayout.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* Tasks[] = {"이동 식량 보급", "이동 치료 준비", "짐 정비", "이동 계획 기록"};
    constexpr float WorkSeconds[] = {5.f, 7.f, 5.f};
}

void LevelOne::BeginDeparturePreparation()
{
    departurePreparation = DeparturePreparation{};
    if (!communityScene.placed)
    {
        return;
    }
    auto& preparation = departurePreparation;
    // 소품이 길을 막지 않도록 먼저 기존 통행 경로를 잡아 두고 가장자리에서만 배치함.
    for (int region = 0; region < 2; ++region)
    {
        const auto& target = settlementSurvey.sites[region][3];
        if (target.placed)
        {
            preparation.routes[region] = map.FindPath(communityScene.entrance, target.inspect);
        }
    }
    for (int slot = 0; slot < 10; ++slot)
    {
        int asset = std::min(slot, 4);
        Point wanted = {communityScene.center.x + 22, communityScene.center.y + (slot - 2) * 7.f};
        if (slot >= 4)
        {
            const auto& path = preparation.routes[(slot - 4) / 3];
            if (path.size() < 4)
            {
                continue;
            }
            wanted = path[(path.size() - 1) * ((slot - 4) % 3 + 1) / 4];
        }
        auto bounds = PreparationResources::PropBounds[asset];
        // 준비 전후 모델을 같은 바닥과 충돌 영역에 담음.
        if (slot == 0 || slot == 2)
        {
            auto after = PreparationResources::PropBounds[slot == 0 ? 5 : 6];
            bounds.left = std::min(bounds.left, after.left);
            bounds.top = std::min(bounds.top, after.top);
            bounds.right = std::max(bounds.right, after.right);
            bounds.bottom = std::max(bounds.bottom, after.bottom);
        }
        float best = 1000000;
        Point chosen = wanted, inspection = wanted;
        auto anchor = PreparationResources::Inspect[asset];
        std::vector<int> reachable;
        for (int cell : map.NearbyOpenCells(wanted, slot < 4 ? 45.f : 18.f))
        {
            Point point = map.Center(cell);
            float distance = Distance(point, wanted);
            if (distance > (slot < 4 ? 45.f : 18.f) || distance >= best ||
                Distance(point, communityScene.center) < 18 ||
                (checkpoint.placed && Distance(point, checkpoint.center) < 20))
            {
                continue;
            }
            bool free = true;
            free = free && (!warriorCamp.placed || Distance(point, warriorCamp.site) > 15) &&
                   (!lakeEncounter.placed || Distance(point, lakeEncounter.camp) > 20) &&
                   (caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 18);
            for (const auto& landmark : landmarks)
            {
                free = free && (!landmark.placed || Distance(point, landmark.position) > 10);
            }
            for (const auto& site : preparation.sites)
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
            for (const auto& path : preparation.routes)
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
        auto& site = preparation.sites[slot];
        site.placed = true;
        site.position = chosen;
        site.inspect = inspection;
        site.asset = asset;
        // 교체 시 충돌을 중복 추가하지 않고 두 상태의 합집합을 처음에 한 번 등록함.
        for (int state = 0; state < ((slot == 0 || slot == 2) ? 2 : 1); ++state)
        {
            int model = state == 0 ? asset : slot == 0 ? 5 : 6;
            auto span = PreparationResources::Spans[model];
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = PreparationResources::Collisions[span.first + i];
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

bool LevelOne::DepartureAreaSafe(Point point) const
{
    if (WildlifeThreatNear(point) || BanditThreatNear(point))
        return false;
    for (const auto& enemy : enemies)
    {
        if (!enemy.dead && Distance(point, enemy.position) < 10)
        {
            return false;
        }
    }
    for (int i = 0; i < 2; ++i)
    {
        if (checkpoint.placed && checkpoint.health[i] > 0 && checkpoint.hostile &&
            Distance(point, checkpoint.guards[i]) < 12)
        {
            return false;
        }
    }
    return true;
}

bool LevelOne::DepartureRoutesReady() const
{
    return departurePreparation.routeChecked == 63u && !departurePreparation.routes[0].empty() &&
           !departurePreparation.routes[1].empty();
}

bool LevelOne::InteractDeparturePreparation()
{
    auto& preparation = departurePreparation;
    int nearest = -1;
    float best = 2.2f;
    for (int i = 0; i < 10; ++i)
    {
        const auto& site = preparation.sites[i];
        float distance = Distance(player, site.inspect);
        if (site.placed && distance < best && map.ClearLine(player, site.inspect))
        {
            nearest = i;
            best = distance;
        }
    }
    if (nearest < 0)
    {
        return false;
    }
    if (journeyStage < JourneyStage::JourneyPreparation)
    {
        OpenStory("본대의 출발 준비",
            "식량·치료 도구·짐과 이동 계획을 준비하는 자리다.\n"
            "두 후보지의 조사 결과를 본대에 보고한 뒤 준비를 맡을 수 있다.\n\n" +
                JourneyObjective());
        return true;
    }
    if (nearest == 3)
    {
        ReportDeparturePreparation(false);
        return true;
    }
    if (nearest >= 4)
    {
        if (!DepartureAreaSafe(player))
        {
            Notice("가까이에 위험이 남아 있습니다. 물러나거나 위협을 해소한 뒤 점검하세요.");
            return true;
        }
        unsigned bit = 1u << (nearest - 4);
        if (!(preparation.routeChecked & bit))
        {
            preparation.routeChecked |= bit;
            journal.push_back(std::string(nearest < 7 ? "계곡" : "갈림길") + " 접근로 · " +
                              std::to_string((nearest - 4) % 3 + 1) +
                              "번째 구간을 직접 점검했다. 현재 주변 위협은 없었다.");
            Save();
        }
        OpenStory("이동 경로 점검",
            "실제로 걸어와 이 구간의 통행 상태와 주변 위협을 확인했다.\n"
            "이번 관찰은 영구 안전이나 본대 전체의 통과를 보장하지 않는다.\n"
            "출발 직전에도 상황을 확인해야 한다.\n\n" +
                DeparturePreparationText());
        surveyReportPanel = true;
        return true;
    }
    if (preparation.ready & (1u << nearest))
    {
        OpenStory(Tasks[nearest], preparation.sources[nearest] + "\n\n" + DeparturePreparationText());
        surveyReportPanel = true;
        return true;
    }
    if (!DepartureAreaSafe(player))
    {
        Notice("주변 위협 때문에 작업할 수 없습니다.");
        return true;
    }
    if (nearest == 2)
    {
        preparation.working = 2;
        preparation.workAge = 0;
        Notice("짐의 끈과 무게를 점검합니다. 이 자리에서 5초 동안 기다리세요.");
        return true;
    }
    OpenStory(Tasks[nearest],
        nearest == 0 ? "짧은 이동에 쓸 몫을 마련한다. 장기 정착에 필요한 식량까지 확보하는 것은 아니다.\n\n"
                       "1  생활 담당자가 가까이 있을 때 가죽 2개로 식량 몫을 교환한다\n"
                       "2  본대가 따로 둔 공동 비축분을 5초 동안 정리하고 포장한다\n\n"
                       "선택 전에는 물품을 소비하지 않는다. E 또는 Esc로 닫을 수 있다."
                     : "이동 전 돌봄과 치료 가방을 준비한다. 부상 완치나 전원의 이동 동의는 아니다.\n\n"
                       "1  내 약초 2개를 치료 가방에 제공한다\n"
                       "2  본대의 비축 붕대로 7초 동안 돌봄과 치료 도구 정리를 돕는다\n\n"
                       "물품 준비는 부상자의 생존·완치·이동 동의를 대신하지 않는다.");
    preparation.choosing = nearest;
    return true;
}

void LevelOne::ChooseDeparturePreparation(int action)
{
    auto& preparation = departurePreparation;
    int task = preparation.choosing;
    bool atActor = task == 0 && communityScene.health[2] > 0 && !communityScene.afraid[2] &&
                   Distance(player, communityScene.positions[2]) < 2.4f &&
                   map.ClearLine(player, communityScene.positions[2]);
    if (task < 0 || task > 1 || (action != 1 && action != 2) ||
        journeyStage != JourneyStage::JourneyPreparation || !preparation.sites[task].placed ||
        (!atActor && (Distance(player, preparation.sites[task].inspect) > 2.2f ||
                         !map.ClearLine(player, preparation.sites[task].inspect))) ||
        !DepartureAreaSafe(player) || (preparation.ready & (1u << task)))
    {
        return;
    }
    if (task == 1 && ((communityScene.health[6] <= 0 && communityScene.health[7] <= 0) ||
                         (communityScene.afraid[6] && communityScene.afraid[7])))
    {
        Notice("치료 준비는 돌봄 물품 정리로 진행합니다. 부상자의 현재 상태는 별도로 확인해야 합니다.");
        // 인물이 부재해도 물품 준비를 진행하되 치료 성공·동의로 기록하지 않음.
    }
    if (action == 1)
    {
        int& amount = task == 0 ? progress.hides : progress.herbs;
        if (amount < 2)
        {
            Notice(task == 0 ? "교환할 가죽 2개가 부족합니다. 공동 비축분 정리도 가능합니다."
                             : "제공할 약초 2개가 부족합니다. 비축 붕대 정리도 가능합니다.");
            return;
        }
        // 식량 교환은 현장 생활 담당자가 살아 있고 협력 가능한 경우만 성립함.
        if (task == 0 && (communityScene.health[2] <= 0 || communityScene.afraid[2] ||
                             Distance(player, communityScene.positions[2]) >= 2.4f ||
                             !map.ClearLine(player, communityScene.positions[2])))
        {
            Notice("교환을 맡을 생활 담당자와 지금 협의할 수 없습니다. 공동 비축분을 정리할 수 있습니다.");
            return;
        }
        amount -= 2;
        preparation.ready |= 1u << task;
        preparation.sources[task] = task == 0 ? "가죽 2개를 교환해 짧은 이동의 식량 몫을 확보했다."
                                              : "약초 2개를 본대의 이동 치료 가방에 제공했다.";
        journal.push_back(preparation.sources[task]);
        Save();
    }
    else
    {
        if (Distance(player, preparation.sites[task].inspect) > 2.2f ||
            !map.ClearLine(player, preparation.sites[task].inspect))
        {
            preparation.choosing = -1;
            panel = Panel::None;
            ClearInput();
            Notice("이동 식량 보급 자리에서 E를 눌러 공동 비축분을 정리하세요.");
            return;
        }
        preparation.working = task;
        preparation.workAge = 0;
    }
    preparation.choosing = -1;
    panel = Panel::None;
    ClearInput();
    Notice(action == 2 ? "작업을 시작합니다. 자리를 떠나거나 위험이 다가오면 중단됩니다."
                       : "제공한 물품을 이동 준비 기록에 남겼습니다.");
}

void LevelOne::UpdateDeparturePreparation(float dt)
{
    auto& preparation = departurePreparation;
    int task = preparation.working;
    if (task < 0 || task > 2)
    {
        return;
    }
    const auto& site = preparation.sites[task];
    if (health <= 0 || journeyStage != JourneyStage::JourneyPreparation || !site.placed ||
        Distance(player, site.inspect) > 2.2f || !map.ClearLine(player, site.inspect) ||
        !DepartureAreaSafe(player) || attackAge < progress.AttackDuration() || dodgeTime > 0)
    {
        preparation.working = -1;
        preparation.workAge = 0;
        Notice("준비 작업을 중단했습니다. 현장에서 다시 시작할 수 있습니다.");
        return;
    }
    preparation.workAge += dt;
    if (preparation.workAge < WorkSeconds[task])
    {
        return;
    }
    preparation.ready |= 1u << task;
    const char* results[] = {"본대가 따로 둔 공동 비축분을 정리하고 짧은 이동 몫으로 포장했다.",
        "비축 붕대와 이동 치료 도구를 정리했다. 부상자의 완치·이동 동의는 별도로 확인해야 한다.",
        "본대의 짐을 수선하고 묶었다. 무게가 큰 짐은 나누어 들도록 표시했다."};
    preparation.sources[task] = results[task];
    preparation.working = -1;
    preparation.workAge = 0;
    journal.push_back(preparation.sources[task]);
    Save();
    Notice(std::string(Tasks[task]) + " 완료 · 이동 계획 기록에서 남은 준비를 확인하세요.");
}

std::string LevelOne::DeparturePreparationText() const
{
    const auto& preparation = departurePreparation;
    std::string text;
    for (int task = 0; task < 3; ++task)
    {
        text += std::string(Tasks[task]) + ": " + ((preparation.ready & (1u << task)) ? "준비함" : "미준비") +
                "\n";
    }
    for (int region = 0; region < 2; ++region)
    {
        int count = 0;
        for (int stop = 0; stop < 3; ++stop)
        {
            count += (preparation.routeChecked >> (region * 3 + stop)) & 1u;
        }
        text += std::string(region == 0 ? "계곡 접근로: " : "갈림길 접근로: ") + std::to_string(count) +
                "/3 구간 점검\n";
    }
    text += "점검은 당시 관찰이다. 전원 출발 동의·정착 허가는 아직 확인하지 않았다.";
    return text;
}

void LevelOne::ReportDeparturePreparation(bool direct)
{
    if (journeyStage < JourneyStage::JourneyPreparation || !communityScene.placed)
    {
        return;
    }
    auto& preparation = departurePreparation;
    bool atRecord =
        Distance(player, communityScene.entrance) < 1.8f && map.ClearLine(player, communityScene.entrance);
    const auto& desk = preparation.sites[3];
    atRecord = atRecord ||
               (desk.placed && Distance(player, desk.inspect) < 2.2f && map.ClearLine(player, desk.inspect));
    bool atActor = communityScene.health[2] > 0 && !communityScene.afraid[2] &&
                   Distance(player, communityScene.positions[2]) < 2.4f &&
                   map.ClearLine(player, communityScene.positions[2]);
    if (direct ? !atActor : !atRecord)
    {
        return;
    }
    bool ready = preparation.ready == 7u && DepartureRoutesReady();
    // 최종 보고 때에도 실제 통행 연결과 각 점검 지점의 현재 위험을 다시 대조함.
    for (int region = 0; ready && region < 2; ++region)
    {
        const auto& target = settlementSurvey.sites[region][3];
        ready = target.placed && !map.FindPath(communityScene.entrance, target.inspect).empty();
    }
    for (int slot = 4; ready && slot < 10; ++slot)
    {
        const auto& site = preparation.sites[slot];
        ready = site.placed && DepartureAreaSafe(site.inspect);
    }
    if (ready)
    {
        if (journeyStage == JourneyStage::JourneyPreparation || !preparation.reportKnown ||
            (direct && !preparation.reportedDirect))
        {
            journal.push_back(direct ? "이동 준비 보고 · 생활 담당자에게 물품과 경로 점검 결과를 전달했다."
                                     : "이동 준비 보고 · 공동 이동 기록에 물품과 경로 점검 결과를 남겼다.");
            NpcEvent("departure_preparation",
                -1,
                -2,
                player,
                direct ? "본대 생활 담당자에게 이동 준비 결과를 직접 보고"
                       : "공동 기록에 이동 준비 결과를 남김");
        }
        preparation.reportKnown = true;
        preparation.reportedDirect = preparation.reportedDirect || direct;
        if (journeyStage < JourneyStage::DepartureReady)
        {
            journeyStage = JourneyStage::DepartureReady;
        }
        Save();
    }
    OpenStory(ready ? "이동 준비 보고 완료" : "본대의 이동 준비 점검",
        DeparturePreparationText() + "\n\n" +
            (ready ? "다음에는 구성원과 행선지·이동 부담을 논의해야 한다. 아직 본대는 출발하지 않는다."
                   : "물품과 두 접근로 점검을 마친 뒤 다시 보고하자. 점검 지점의 현재 위험도 해소해야 한다."));
    surveyReportPanel = true;
}

Point LevelOne::DeparturePreparationTarget() const
{
    const auto& preparation = departurePreparation;
    if (journeyStage == JourneyStage::JourneyPreparation)
    {
        for (int task = 0; task < 3; ++task)
        {
            if (!(preparation.ready & (1u << task)) && preparation.sites[task].placed)
            {
                return preparation.sites[task].inspect;
            }
        }
        for (int order = 0; order < 2; ++order)
        {
            int region = communityScene.surveyFirst == 2 ? 1 - order : order;
            for (int stop = 0; stop < 3; ++stop)
            {
                int slot = 4 + region * 3 + stop;
                if (!(preparation.routeChecked & (1u << (slot - 4))) && preparation.sites[slot].placed)
                {
                    return preparation.sites[slot].inspect;
                }
            }
        }
    }
    return communityScene.entrance;
}

std::string LevelOne::DeparturePreparationObjective() const
{
    if (journeyStage == JourneyStage::DepartureReady)
    {
        return "이동 준비 보고 완료 · 본대에서 행선지와 이동 부담 논의하기";
    }
    if (departurePreparation.ready != 7u)
    {
        return "본대 이동 준비 · 보급·치료·짐 정비 현장에서 준비하기";
    }
    if (!DepartureRoutesReady())
    {
        return "두 후보지의 접근로 각 3곳을 직접 점검하기 · 순서 자유";
    }
    return "본대 생활 담당자 또는 이동 계획 기록에 준비 결과 보고하기";
}

void LevelOne::DrawDeparturePreparation(Renderer& r, int index)
{
    if (index < 0 || index >= 10)
    {
        return;
    }
    const auto& preparation = departurePreparation;
    const auto& site = preparation.sites[index];
    if (!site.placed)
    {
        return;
    }
    int asset = index == 0 && (preparation.ready & 1u)   ? 5
                : index == 2 && (preparation.ready & 4u) ? 6
                                                         : site.asset;
    r.PreparationProp(Project(site.position), asset);
    if (Distance(player, site.inspect) < 10)
    {
        Point label = Project(site.inspect);
        bool close = Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
        std::string name = index < 4 ? Tasks[index]
                                     : std::string(index < 7 ? "계곡 접근로 " : "갈림길 접근로 ") +
                                           std::to_string((index - 4) % 3 + 1);
        if (preparation.working == index)
        {
            name += " · " + std::to_string(static_cast<int>(preparation.workAge)) + "/" +
                    std::to_string(static_cast<int>(WorkSeconds[index])) + "초";
        }
        else if ((index < 3 && (preparation.ready & (1u << index))) ||
                 (index >= 4 && (preparation.routeChecked & (1u << (index - 4)))))
        {
            name += " · 확인함";
        }
        r.Text(label.x - 65, label.y - 35, (close ? "[E] " : "") + name, {.94f, .69f, .34f}, .85f);
    }
}
