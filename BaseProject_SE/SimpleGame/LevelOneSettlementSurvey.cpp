#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/SurveyLayout.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr int Villages[] = {4, 3};
    const char* Regions[] = {"첫 불의 계곡", "갈림길 정착지"};
    const char* Categories[] = {
        "수원과 추가 분배", "경작지와 사용권", "거주 자리와 여유 공간", "사용·공동 작업 조건"};
}

void LevelOne::BeginSettlementSurvey()
{
    settlementSurvey = SettlementInvestigation{};
    for (int region = 0; region < 2; ++region)
    {
        int village = Villages[region];
        Point center = map.Villages()[village].center;
        for (int asset = 0; asset < 5; ++asset)
        {
            if (region == 0 && asset == 4)
            {
                continue;
            }
            auto& site = settlementSurvey.sites[region][asset];
            site.asset = asset;
            int service = asset == 0 ? 8 : asset == 1 ? 3 : asset == 2 ? 5 : asset == 3 ? 7 : 0;
            Point wanted = map.Workplace(village, service);
            auto bounds = SurveyResources::PropBounds[asset];
            float best = 1000000;
            Point selected = wanted;
            const auto candidates = map.NearbyOpenCells(wanted, 70.f);
            for (int pass = 0; pass < 2 && best == 1000000; ++pass)
            {
                for (int cell : candidates)
                {
                    Point point = map.Center(cell);
                    float score = Distance(point, wanted);
                    int belongs = map.VillageAt(point);
                    if (score >= best || score > 70 ||
                        Distance(point, center) > map.Villages()[village].radius + 30 ||
                        (pass == 0 ? belongs != village : belongs >= 0))
                    {
                        continue;
                    }
                    bool free = !communityScene.placed || Distance(point, communityScene.center) > 18;
                    float radius = std::max({std::fabs(bounds.left),
                                       std::fabs(bounds.right),
                                       std::fabs(bounds.top),
                                       std::fabs(bounds.bottom)}) +
                                   2;
                    for (const auto& npc : npcs)
                    {
                        free = free && Distance(point, npc.position) > radius &&
                               Distance(point, npc.home) > radius;
                        if (npc.dailyReady)
                        {
                            for (Point spot : npc.dailySpots)
                            {
                                free = free && Distance(point, spot) > radius;
                            }
                        }
                    }
                    free = free && (!checkpoint.placed || Distance(point, checkpoint.center) > 20);
                    for (Point story : storySites)
                    {
                        free = free && Distance(point, story) > 6;
                    }
                    for (const auto& activity : villageActivities)
                    {
                        free = free && (!activity.placed || Distance(point, activity.facility) > 7);
                    }
                    for (const auto& sites : settlementSurvey.sites)
                    {
                        for (const auto& previous : sites)
                        {
                            free = free && (!previous.placed || Distance(point, previous.position) > 8);
                        }
                    }
                    for (float y = bounds.top - 2; free && y <= bounds.bottom + 2; y += .75f)
                    {
                        for (float x = bounds.left - 2; x <= bounds.right + 2; x += .75f)
                        {
                            Point sample = {point.x + x, point.y + y};
                            int index = map.Index(sample);
                            if (index < 0 || map.At(index) == LevelMap::Tile::Water ||
                                map.IsStructure(index) || map.GroundAt(index) == LevelMap::Tile::Dirt ||
                                (!map.CanOccupy(sample) && map.At(index) != LevelMap::Tile::Rock))
                            {
                                free = false;
                                break;
                            }
                        }
                    }
                    if (free)
                    {
                        selected = point;
                        best = score;
                        break;
                    }
                }
            }
            if (best == 1000000)
            {
                continue;
            }
            site.position = selected;
            std::vector<Point> clearing;
            for (float y = bounds.top - 2; y <= bounds.bottom + 2; y += 2)
            {
                for (float x = bounds.left - 2; x <= bounds.right + 2; x += 2)
                {
                    clearing.push_back({selected.x + x, selected.y + y});
                }
            }
            map.ClearTrailScenery(clearing);
            auto span = SurveyResources::Spans[asset];
            for (unsigned i = 0; i < span.count; ++i)
            {
                auto box = SurveyResources::Collisions[span.first + i];
                map.PlaceStaticObstacle({selected.x + box.x, selected.y + box.y}, {box.hx, box.hy}, 0);
            }
            auto anchor = SurveyResources::Inspect[asset];
            Point desired = {selected.x + anchor.x, selected.y + anchor.y};
            site.inspect = desired;
            float nearest = 1000000;
            for (int y = -8; y <= 8; ++y)
            {
                for (int x = -8; x <= 8; ++x)
                {
                    Point candidate = {desired.x + x * .5f, desired.y + y * .5f};
                    float distance = Distance(candidate, desired);
                    if (distance < nearest && map.CanOccupy(candidate))
                    {
                        nearest = distance;
                        site.inspect = candidate;
                    }
                }
            }
            site.placed = true;
        }
        auto& guide = settlementSurvey.guides[region];
        const auto& records = settlementSurvey.sites[region][3];
        if (records.placed)
        {
            guide.position = records.inspect;
            guide.target = guide.position;
            guide.stop = 2;
            guide.placed = true;
        }
    }
    // 기존 사건의 지정 대상은 옮기지 않고, 새 소품 안의 일반 맹수만 재배치함.
    for (auto& enemy : enemies)
    {
        if (!enemy.dead && !enemy.caravanWolf && !enemy.lakeWolf && !enemy.settlementWolf &&
            enemy.villageThreat < 0 && enemy.towerGuard < 0 && !map.CanOccupy(enemy.position))
        {
            if (!RespawnEnemy(enemy))
            {
                enemy.dead = true;
                enemy.respawn = .5f;
            }
        }
    }
    flowTarget = -1;
    pathTimer = 0;
}

void LevelOne::AdvanceSettlementSurvey()
{
    if (journeyStage == JourneyStage::SettlementSurvey && communityScene.surveyFirst > 0 &&
        settlementSurvey.observed[0] == 15u && settlementSurvey.observed[1] == 15u)
    {
        journeyStage = JourneyStage::SurveyReturn;
        journal.push_back(
            "비교 자료 확보 · 두 터전의 현장과 이용 조건을 살폈다. 본대에 돌아가 직접 보고하거나 공동 기록에 남기자.");
    }
}

Point LevelOne::SettlementSurveyTarget() const
{
    if (communityScene.surveyFirst <= 0)
    {
        return communityScene.placed ? communityScene.entrance : storySites[9];
    }
    int first = communityScene.surveyFirst == 1 ? 0 : 1;
    for (int step = 0; step < 2; ++step)
    {
        int region = (first + step) % 2;
        for (int category = 0; category < 4; ++category)
        {
            if (!(settlementSurvey.observed[region] & (1u << category)))
            {
                const auto& site = settlementSurvey.sites[region][category];
                return site.placed ? site.inspect : map.Villages()[Villages[region]].center;
            }
        }
    }
    return communityScene.entrance;
}

std::string LevelOne::SettlementSurveyObjective() const
{
    if (communityScene.surveyFirst <= 0)
    {
        return "본대 공동 기록에서 먼저 조사할 곳 정하기";
    }
    int first = communityScene.surveyFirst == 1 ? 0 : 1;
    for (int step = 0; step < 2; ++step)
    {
        int region = (first + step) % 2;
        for (int category = 0; category < 4; ++category)
        {
            if (!(settlementSurvey.observed[region] & (1u << category)))
            {
                return std::string(Regions[region]) + " · " + Categories[category] + " 확인";
            }
        }
    }
    return "두 터전의 조사 내용을 본대에 가져가기";
}

void LevelOne::RecordSettlementObservation(int region, int category)
{
    if (region < 0 || region >= 2 || category < 0 || category >= 3)
    {
        return;
    }
    const char* notes[2][3] = {
        {"샘과 취수구에 물이 있다. 추가 분배 구간은 손상되어 있고 사용량 조정이 필요하다.",
            "작물이 있는 밭과 휴경지 모두 경계와 관리 흔적이 있다. 비어 보이는 땅도 무주지는 아니다.",
            "거주 중인 생활 자리와 여분 침구가 구분된다. 잠시 쉴 자리만으로 전원 정착을 보장할 수 없다."},
        {"취수 시설과 물통을 함께 쓴다. 새로운 사람이 늘면 기존 주민의 물 부담도 커진다.",
            "기존 경작지와 다시 손볼 휴경지가 있다. 재경작에는 일손·도구와 사용 협의가 필요하다.",
            "쓰는 자리와 여유 공간이 구분되지만, 여분 침구가 곧 영구 거주권을 뜻하지는 않는다."}};
    std::string note = notes[region][category];
    if (progress.townStates[Villages[region]] == 3)
    {
        note += " 이전에 이 마을을 도왔지만 새 정착은 별도 협의다.";
    }
    if (settlementSurvey.notes[region][category] != note)
    {
        settlementSurvey.notes[region][category] = note;
        journal.push_back(std::string(Regions[region]) + " 현장 · " + Categories[category] + ": " + note);
    }
    settlementSurvey.observed[region] |= 1u << category;
    AdvanceSettlementSurvey();
    Save();
    OpenStory(
        std::string(Regions[region]) + " · " + Categories[category], note + "\n\n" + JourneyObjective());
}

void LevelOne::RecordSettlementTerms(int region, const std::string& source, bool direct)
{
    if (region < 0 || region >= 2)
    {
        return;
    }
    const char* terms =
        region == 0
            ? "기존 주민의 물과 밭 사용을 존중하고, 추가 인원의 이용·보수·공동 작업 분담 조건을 확인해야 한다. 조상의 땅이라는 이유로 현재의 삶을 밀어낼 수는 없다."
            : "목재 보수와 가죽 작업에 일손을 보탤 여지는 있다. 하지만 함께 살려면 물자·거주 부담도 나눠야 하며 작업 자리만으로 영구 수용을 약속한 것은 아니다.";
    if (!(settlementSurvey.observed[region] & 8u) || (direct && !settlementSurvey.directTerms[region]))
    {
        settlementSurvey.termsSources[region] = source;
        journal.push_back(source + " · " + terms);
    }
    settlementSurvey.observed[region] |= 8u;
    settlementSurvey.directTerms[region] = settlementSurvey.directTerms[region] || direct;
    AdvanceSettlementSurvey();
    Save();
    OpenStory(std::string(Regions[region]) + "의 이용 조건",
        source + "\n\n" + terms + "\n\n이 설명과 제안은 주민 전체의 수용 동의가 아니다.\n\n" +
            JourneyObjective());
}

bool LevelOne::InteractSettlementSurvey()
{
    int npc = NearestNpc();
    if (npc >= 0)
    {
        for (int region = 0; region < 2; ++region)
        {
            if (npc == namedNpcs[region == 0 ? 8 : 5] &&
                map.VillageAt(npcs[npc].position) == Villages[region] &&
                !settlementSurvey.directTerms[region])
            {
                auto trust = npcs[npc].relations.find(-1);
                if (trust == npcs[npc].relations.end() || trust->second >= -10)
                {
                    RecordSettlementTerms(region, npcs[npc].name + "의 현지 설명", true);
                    return true;
                }
            }
        }
    }
    int selectedRegion = -1, selectedSite = -1;
    float best = 2.2f;
    for (int region = 0; region < 2; ++region)
    {
        for (int site = 0; site < 5; ++site)
        {
            const auto& candidate = settlementSurvey.sites[region][site];
            float distance = Distance(player, candidate.inspect);
            if (candidate.placed && distance < best && map.ClearLine(player, candidate.inspect))
            {
                best = distance;
                selectedRegion = region;
                selectedSite = site;
            }
        }
    }
    if (selectedSite < 0 || selectedSite >= 3 ||
        (settlementSurvey.observed[selectedRegion] & (1u << selectedSite)))
    {
        for (int region = 0; region < 2; ++region)
        {
            auto& guide = settlementSurvey.guides[region];
            if (guide.placed && guide.health > 0 && !guide.afraid &&
                Distance(player, guide.position) <= best + .001f && map.ClearLine(player, guide.position))
            {
                guide.clip = 2;
                guide.age = 0;
                RecordSettlementTerms(region, std::string(Regions[region]) + " 현장 안내 주민의 설명", true);
                return true;
            }
        }
    }
    if (selectedSite < 0)
    {
        return false;
    }
    if (selectedSite < 3)
    {
        RecordSettlementObservation(selectedRegion, selectedSite);
    }
    else
    {
        RecordSettlementTerms(selectedRegion,
            std::string(Regions[selectedRegion]) +
                (selectedSite == 4 ? " 공동 작업 게시판의 제안" : " 정착 조건 기록"),
            false);
    }
    return true;
}

std::string LevelOne::SettlementReportText() const
{
    std::string report;
    for (int region = 0; region < 2; ++region)
    {
        report += std::string(Regions[region]) + "\n";
        for (int category = 0; category < 3; ++category)
        {
            report += settlementSurvey.notes[region][category].empty()
                          ? std::string(Categories[category]) +
                                ": 이전 조사 기록이 있으나 상세는 다시 확인할 수 있다.\n"
                          : settlementSurvey.notes[region][category].substr(
                                0, settlementSurvey.notes[region][category].find(" 이전에")) +
                                "\n";
        }
        report += region == 0 ? "조건: 기존 사용권과 추가 분배·보수의 분담 협의.\n"
                              : "조건: 공동 작업의 일손과 물자·거주의 부담 분담.\n";
        report += settlementSurvey.termsSources[region] == "이전 여정의 조사 기록"
                      ? "출처: 이전 조사 기록. 전달 경위와 상세는 현장에서 대조할 수 있다.\n\n"
                  : settlementSurvey.directTerms[region]
                      ? "출처: 현장 관찰과 주민의 대면 설명.\n\n"
                      : "출처: 현장 관찰과 조건 제안 기록. 수용 동의는 미확인.\n\n";
    }
    return report +
           "두 곳 모두 살 가능성과 부담이 있다. 최종 터전을 정하기 전에 본대의 준비와 주민 협의를 이어가야 한다.";
}

void LevelOne::ReportSettlementSurvey(bool direct)
{
    if ((journeyStage != JourneyStage::SurveyReturn && journeyStage != JourneyStage::JourneyPreparation) ||
        settlementSurvey.observed[0] != 15u || settlementSurvey.observed[1] != 15u || !communityScene.placed)
    {
        return;
    }
    bool nearby = direct ? communityScene.health[2] > 0 && !communityScene.afraid[2] &&
                               Distance(player, communityScene.positions[2]) < 2.4f &&
                               map.ClearLine(player, communityScene.positions[2])
                         : Distance(player, communityScene.entrance) < 1.8f &&
                               map.ClearLine(player, communityScene.entrance);
    if (!nearby)
    {
        return;
    }
    if (journeyStage == JourneyStage::SurveyReturn || !settlementSurvey.reportKnown ||
        (direct && !settlementSurvey.reportedDirect))
    {
        journal.push_back(
            direct
                ? "조사 보고 · 본대 생활 담당자에게 두 후보지의 가능성과 부담을 직접 전달했다."
                : "조사 보고 · 본대 공동 이동 기록에 비교 내용을 남겼다. 아직 모든 사람이 읽은 것은 아니다.");
        NpcEvent("survey_report",
            -1,
            -2,
            player,
            direct ? "정착 후보 조사를 본대 생활 담당자에게 직접 보고"
                   : "본대 공동 기록에 정착 후보 조사 결과를 남김");
    }
    settlementSurvey.reportedDirect = settlementSurvey.reportedDirect || direct;
    settlementSurvey.reportKnown = true;
    journeyStage = JourneyStage::JourneyPreparation;
    Save();
    OpenStory("정착 후보 조사 보고", SettlementReportText() + "\n\n" + JourneyObjective());
    surveyReportPanel = true;
}

bool LevelOne::SurveyCanOccupy(Point position, bool ignoreActors) const
{
    if (ignoreActors)
    {
        return true;
    }
    for (const auto& guide : settlementSurvey.guides)
    {
        if (guide.placed && guide.health > 0 && Distance(position, guide.position) < .45f)
        {
            return false;
        }
    }
    return true;
}

void LevelOne::HurtSurveyGuides()
{
    for (auto& guide : settlementSurvey.guides)
    {
        if (guide.placed && guide.health > 0 && WeaponHits(guide.position) &&
            CombatClearLine(player, guide.position))
        {
            guide.health = std::max(0, guide.health - progress.Attack());
            guide.afraid = true;
            guide.route.clear();
            ShowPopup(guide.position, std::to_string(progress.Attack()), {1, .4f, .3f});
            NpcEvent(
                "survey_guide_harm", -1, -2, guide.position, "현장 안내 주민이 플레이어에게 공격당했다.");
        }
    }
}

void LevelOne::UpdateSettlementSurvey(float dt)
{
    for (int region = 0; region < 2; ++region)
    {
        auto& guide = settlementSurvey.guides[region];
        if (!guide.placed || guide.health <= 0)
        {
            continue;
        }
        guide.age += dt;
        guide.walkDiagonal = -1;
        if (guide.afraid)
        {
            guide.clip = 0;
            continue;
        }
        if (guide.clip >= 2 && guide.age < SurveyResources::ClipSeconds[guide.clip])
        {
            continue;
        }
        while (guide.step < guide.route.size() && Distance(guide.position, guide.route[guide.step]) < .2f)
        {
            ++guide.step;
        }
        if (guide.step < guide.route.size())
        {
            Point point = guide.route[guide.step];
            Point direction = Normalize({point.x - guide.position.x, point.y - guide.position.y});
            Point old = guide.position;
            guide.position = MoveCombatActor(old,
                direction,
                std::min(Distance(old, point), NpcWalking::Step(direction.x, direction.y, dt)),
                true);
            float moved = Distance(old, guide.position);
            guide.gait += NpcWalking::ScreenDistance(guide.position.x - old.x, guide.position.y - old.y);
            guide.clip = moved > .001f ? 1 : 0;
            guide.walkDiagonal = moved > .001f ? Renderer::WalkingDiagonal(
                                                     {guide.position.x - old.x, guide.position.y - old.y})
                                               : -1;
            float angle = std::atan2(direction.x, direction.y);
            guide.facing = (static_cast<int>(std::round(angle / 1.57079632679f)) + 4) % 4;
            continue;
        }
        if (!guide.route.empty())
        {
            guide.route.clear();
            guide.clip = guide.stop == 0 ? 3 : guide.stop == 1 ? 4 : 5;
            Point center = settlementSurvey.sites[region][guide.stop].position;
            float angle = std::atan2(center.x - guide.position.x, center.y - guide.position.y);
            guide.facing = (static_cast<int>(std::round(angle / 1.57079632679f)) + 4) % 4;
            guide.age = 0;
            guide.wait = SurveyResources::ClipSeconds[guide.clip] + 3;
            continue;
        }
        guide.clip = 0;
        guide.wait = std::max(0.f, guide.wait - dt);
        if (guide.wait <= 0)
        {
            guide.stop = (guide.stop + 1) % 3;
            auto& site = settlementSurvey.sites[region][guide.stop];
            if (site.placed)
            {
                guide.target = site.inspect;
                guide.route = map.FindPath(guide.position, guide.target);
                guide.step = 0;
            }
            guide.wait = 4;
        }
    }
}

void LevelOne::DrawSettlementSurvey(Renderer& r, int index)
{
    if (index < 0 || index >= 12)
    {
        return;
    }
    if (index < 10)
    {
        int region = index / 5, slot = index % 5;
        auto site = settlementSurvey.sites[region][slot];
        if (!site.placed)
        {
            return;
        }
        r.SurveyProp(Project(site.position), site.asset);
        if (Distance(player, site.inspect) < 10)
        {
            Point label = Project(site.inspect);
            std::string text = slot < 3    ? Categories[slot]
                               : slot == 3 ? "정착 조건 기록"
                                           : "공동 작업 게시판";
            bool nearby = Distance(player, site.inspect) < 2.2f && map.ClearLine(player, site.inspect);
            r.Text(label.x - 65, label.y - 35, (nearby ? "[E] " : "") + text, {.94f, .69f, .34f}, .85f);
        }
        return;
    }
    int region = index - 10;
    auto& guide = settlementSurvey.guides[region];
    if (guide.placed && guide.health > 0)
    {
        Point feet = Project(guide.position);
        r.SurveyResident(feet, guide.facing, guide.clip, guide.age, guide.gait, guide.walkDiagonal);
        if (Distance(player, guide.position) < 10)
        {
            r.Text(feet.x - 60,
                feet.y - 95,
                guide.afraid ? "대화를 거부하는 안내 주민" : "[E] 현장 안내 주민",
                {.91f, .86f, .72f},
                .85f);
        }
    }
}
