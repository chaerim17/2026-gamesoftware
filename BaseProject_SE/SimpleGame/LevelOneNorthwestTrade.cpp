#include "stdafx.h"
#include "LevelOne.h"
#include "TradeRouteSettings.h"
#include "../Resource/Baked/TradeRouteLayout.h"
#include <algorithm>
#include <cmath>

bool LevelOne::NorthwestTradeCleared() const
{
    if (!banditLeader.placed || !banditLeader.defeated || !banditCamp.placed || banditCamp.actors.empty())
        return false;
    return std::all_of(banditCamp.actors.begin(),
        banditCamp.actors.end(),
        [](const BanditActor& actor)
        {
            return actor.health <= 0;
        });
}

bool LevelOne::TradeThreat(Point point, float range) const
{
    for (const auto& actor : banditCamp.actors)
        if (actor.health > 0 && Distance(point, actor.position) < range &&
            map.ClearLine(point, actor.position))
            return true;
    if (banditLeader.placed && !banditLeader.defeated &&
        Distance(point, banditLeader.actor.position) < range &&
        map.ClearLine(point, banditLeader.actor.position))
        return true;
    for (const auto& enemy : enemies)
        if (!enemy.dead && Distance(point, enemy.position) < range && map.ClearLine(point, enemy.position))
            return true;
    for (const auto& animal : wildlife)
        if (animal.health > 0 &&
            (animal.species == 2 || animal.provoked || animal.state == WildState::Chase ||
                animal.state == WildState::Windup || animal.state == WildState::Strike) &&
            Distance(point, animal.position) < range && map.ClearLine(point, animal.position))
            return true;
    return false;
}

bool LevelOne::SetTradeProp(int slot, int asset)
{
    auto& trade = northwestTrade;
    if (slot < 0 || slot >= static_cast<int>(trade.props.size()) || asset < 0 || asset >= 12)
        return false;
    auto& prop = trade.props[slot];
    if (prop.asset == asset)
        return true;
    std::vector<LevelMap::MutableBox> boxes;
    auto span = TradeRouteResources::Spans[asset];
    for (unsigned i = 0; i < span.count; ++i)
    {
        const auto& box = TradeRouteResources::Boxes[span.first + i];
        Point point = {prop.position.x + box.x, prop.position.y + box.y};
        auto overlaps = [&](Point p)
        {
            return std::fabs(p.x - point.x) < box.hx + .8f && std::fabs(p.y - point.y) < box.hy + .8f;
        };
        if (overlaps(player))
            return false;
        for (const auto& n : npcs)
            if (n.health > 0 && overlaps(n.position))
                return false;
        if (lakeEncounter.placed && lakeEncounter.health > 0 && overlaps(lakeEncounter.survivor))
            return false;
        for (const auto& actor : banditCamp.actors)
            if (actor.health > 0 && overlaps(actor.position))
                return false;
        for (const auto& animal : wildlife)
            if (animal.health > 0 && overlaps(animal.position))
                return false;
        boxes.push_back({point, {box.hx, box.hy}, 0});
    }
    map.SetMutableObstacle(trade.obstacles[slot], boxes);
    prop.asset = asset;
    flowTarget = -1;
    pathTimer = 0;
    return true;
}

void LevelOne::BeginNorthwestTrade()
{
    northwestTrade = NorthwestTrade{};
    auto& trade = northwestTrade;

    struct Rollback
    {
        LevelMap& map;
        NorthwestTrade& trade;

        ~Rollback()
        {
            if (!trade.placed)
            {
                for (int id : trade.obstacles)
                    map.SetMutableObstacle(id, {});
                trade.props.clear();
                trade.obstacles.clear();
            }
        }
    } rollback{map, trade};

    if (!northwestRegion.outpostReady || !fortress.connected || !banditCamp.placed)
        return;
    auto available = [&](int index)
    {
        const auto& n = npcs[index];
        if (n.health <= 0 || n.village != 0 || n.guardDuty || n.communityRole >= 0 || IsStoryActor(index) ||
            IsHometownActor(index) || IsCampActor(index) || IsMarketActor(index) ||
            IsSettlementActor(index) || IsValleyActor(index) || IsVillageCourier(index))
            return false;
        for (int job = 0; job < 3; ++job)
            if (VillageWorkNpc(job) == index)
                return false;
        return true;
    };
    for (int i = 0; i < static_cast<int>(npcs.size()); ++i)
    {
        if (!available(i))
            continue;
        if (trade.scout < 0 && (npcs[i].service == 2 || npcs[i].service == 4))
            trade.scout = i;
        else if (trade.merchant < 0 && (npcs[i].service == 0 || npcs[i].service == 7))
            trade.merchant = i;
    }
    if (trade.scout < 0 || trade.merchant < 0)
        return;
    auto add = [&](int asset, Point desired, bool remote)
    {
        for (int cell : map.NearbyOpenCells(desired, 15))
        {
            Point point = map.Center(cell);
            if (!map.CanOccupy(point) || (remote && NorthwestReserved(point, 2)))
                continue;
            bool free = true;
            for (const auto& prop : trade.props)
                if (Distance(point, prop.position) < 5.f)
                    free = false;
            for (const auto& n : npcs)
                if (n.health > 0 && Distance(point, n.position) < 3)
                    free = false;
            for (float x : {-2.f, 0.f, 2.f})
                for (float y : {-2.f, 0.f, 2.f})
                    if (!map.CanOccupy({point.x + x, point.y + y}) ||
                        map.IsStructure(map.Index({point.x + x, point.y + y})))
                        free = false;
            int firstState = asset <= 2 ? 0 : asset == 4 ? 4 : asset == 6 ? 6 : asset;
            int lastState = asset <= 2 ? 2 : asset == 4 ? 5 : asset == 6 ? 7 : asset;
            for (int state = firstState; state <= lastState; ++state)
            {
                auto span = TradeRouteResources::Spans[state];
                for (unsigned i = 0; i < span.count; ++i)
                {
                    const auto& b = TradeRouteResources::Boxes[span.first + i];
                    for (float x : {-b.hx, 0.f, b.hx})
                        for (float y : {-b.hy, 0.f, b.hy})
                            if (!map.CanOccupy({point.x + b.x + x, point.y + b.y + y}))
                                free = false;
                }
            }
            if (!free || map.GroundAt(cell) == LevelMap::Tile::Dirt)
                continue;
            trade.props.push_back({point, -1, 0});
            trade.obstacles.push_back(map.CreateMutableObstacle());
            int slot = static_cast<int>(trade.props.size()) - 1;
            if (!SetTradeProp(slot, asset))
            {
                trade.props.pop_back();
                trade.obstacles.pop_back();
                continue;
            }
            map.ClearTrailScenery({point});
            return point;
        }
        return Point{-1000, -1000};
    };
    Point center = map.Villages()[0].center;
    Point depot = {northwestRegion.entrance.x + 10, northwestRegion.entrance.y + 10};
    Point hub = add(0, {center.x + 8, center.y - 12}, false);
    Point load = add(2, depot, true);
    if (map.Index(hub) < 0 || map.Index(load) < 0)
        return;
    const std::array<std::pair<int, Point>, 6> scenery = {std::pair<int, Point>{4, {load.x - 4, load.y + 3}},
        {6, {load.x + 4, load.y + 3}},
        {8, {load.x + 5, load.y - 5}},
        {9, {load.x - 5, load.y - 5}},
        {10, {load.x + 9, load.y - 1}},
        {11, {load.x - 8, load.y + 1}}};
    for (const auto& item : scenery)
        if (map.Index(add(item.first, item.second, true)) < 0)
            return;
    auto access = [&](Point prop, int asset)
    {
        auto marker = TradeRouteResources::Inspect[asset];
        for (int cell : map.NearbyOpenCells({prop.x + marker.x, prop.y + marker.y}, 4))
        {
            Point point = map.Center(cell);
            if (map.CanOccupy(point) && !map.FindPath(npcs[trade.scout].home, point).empty())
                return point;
        }
        return Point{-1000, -1000};
    };
    trade.hub = access(hub, 0);
    trade.load = access(load, 2);
    trade.checks = {northwestRegion.entrance, banditCamp.entrance, fortress.front};
    if (map.Index(trade.hub) < 0 || map.Index(trade.load) < 0)
        return;
    Point previous = trade.hub;
    for (Point target : trade.checks)
    {
        if (!map.CanOccupy(target) || map.FindPath(previous, target).empty())
            return;
        previous = target;
    }
    if (map.FindPath(trade.hub, trade.load).empty())
        return;
    trade.posts[0] = trade.hub;
    trade.posts[1] = trade.hub;
    bool separate = false;
    for (int cell : map.NearbyOpenCells(trade.hub, 4))
    {
        Point p = map.Center(cell);
        if (Distance(p, trade.hub) >= 2.8f && map.CanOccupy(p) && map.ClearLine(p, trade.hub))
        {
            trade.posts[1] = p;
            separate = true;
            break;
        }
    }
    if (!separate)
        return;
    trade.placed = true;
    trade.depotStock = TradeRouteSettings::Shipment;
}

bool LevelOne::PlanNorthwestTrade(int index)
{
    auto& trade = northwestTrade;
    if (!trade.placed || (index != trade.scout && index != trade.merchant) || trade.phase >= 9)
        return false;
    auto& n = npcs[index];
    n.targetNpc = -2;
    n.targetEnemy = -1;
    n.travelVillage = -1;
    Point target = trade.posts[index == trade.scout ? 0 : 1];
    if (index == trade.scout && (trade.phase == 1 || trade.phase == 2))
        target = trade.checks[trade.stop];
    if (index == trade.merchant && (trade.phase == 5 || trade.phase == 6))
        target = trade.load;
    if (TradeThreat(n.position, 6))
    {
        n.action = "위협을 피해 보급 거점으로 철수";
        n.reason = "확인하지 않은 길을 안전하다고 보고하지 않음";
        if (index == trade.scout && trade.phase >= 1 && trade.phase <= 2)
        {
            trade.phase = 3;
            trade.sampled = false;
            trade.report = "정찰 중 위협을 만나 돌아왔다. 재확인이 필요하다.";
        }
        target = trade.posts[index == trade.scout ? 0 : 1];
    }
    else
    {
        n.action = index == trade.scout ? (trade.phase <= 2 && trade.phase > 0 ? "북서 길목 현장 정찰"
                                                                               : "보급 거점에서 보고·대기")
                   : trade.phase == 5   ? "확인된 길목으로 보급품 회수 출발"
                   : trade.phase == 6   ? "보급품 적재"
                   : trade.phase == 7   ? "캠프로 보급품 운반"
                   : trade.phase == 8   ? "보급품 하역"
                                        : "정찰 보고를 기다림";
        n.reason = "실제 이동·관찰·인계가 끝나야 다음 단계로 진행";
    }
    SetNpcTarget(n, target);
    return true;
}

const char* LevelOne::TradeStatus() const
{
    const auto& t = northwestTrade;
    if (!t.placed)
        return "북서 교역 거점 미배치";
    switch (t.phase)
    {
        case 0:
            return "북서 소식 접수 대기";
        case 1:
        case 2:
            return "정찰자가 길목 확인 중";
        case 3:
            return "정찰자 보고 귀환 중";
        case 4:
            return "위협 보고·재정찰 대기";
        case 5:
            return "상인이 보급품 회수하러 이동 중";
        case 6:
            return "길목 보급품 적재 중";
        case 7:
            return "보급품을 캠프로 운반 중";
        case 8:
            return "캠프 도착·하역 대기";
        case 9:
            return "보급품 도착·캠프 공동 재고 반영";
        case 11:
            return "플레이어가 남은 짐 운반 중";
        default:
            return "담당자 사망·남은 짐 확인 필요";
    }
}

void LevelOne::UpdateNorthwestTrade(float dt)
{
    auto& t = northwestTrade;
    if (!t.placed)
        return;
    auto& scout = npcs[t.scout];
    auto& merchant = npcs[t.merchant];
    auto at = [&](const Npc& n, Point p)
    {
        return n.health >= 30 && n.targetNpc == -2 && n.targetEnemy < 0 && Distance(n.position, p) < 1.8f &&
               map.ClearLine(n.position, p) && !TradeThreat(p, 6);
    };
    if (t.phase <= 4 && scout.health <= 0)
    {
        t.phase = 10;
        t.report = "정찰자가 사망해 확인이 중단되었다.";
    }
    if (t.phase < 9 && merchant.health <= 0)
    {
        t.phase = 10;
        t.report = "운송인이 사망했다. 운반하던 짐은 현장에 남아 있다.";
    }
    if (t.phase == 1 && at(scout, t.checks[t.stop]))
    {
        t.phase = 2;
        t.sample = 0;
    }
    if (t.phase == 2)
    {
        if (!at(scout, t.checks[t.stop]))
        {
            t.sample = 0;
        }
        else
            t.sample += dt;
        if (t.sample >= TradeRouteSettings::SurveySeconds)
        {
            if (TradeThreat(t.checks[t.stop]))
            {
                t.phase = 3;
                t.sampled = false;
                t.report = "길목에서 남은 위협을 확인했다. 다시 확인해야 한다.";
            }
            else if (++t.stop >= 3)
            {
                t.sampled = NorthwestTradeCleared();
                t.phase = 3;
                t.report = t.sampled ? "초소·야영지·산성 앞을 직접 확인했다. 첫 보급 운송을 시도할 수 있다."
                                     : "현장을 돌아봤지만 아직 통행 안전을 확정할 수 없다.";
            }
            else
                t.phase = 1;
            scout.timer = 0;
        }
    }
    if (t.phase == 3 && at(scout, t.posts[0]) && at(merchant, t.posts[1]) &&
        Distance(scout.position, merchant.position) < 4.5f && scout.relations[t.merchant] >= -10 &&
        merchant.relations[t.scout] >= -10 && map.ClearLine(scout.position, merchant.position))
    {
        t.reportedSafe = t.sampled && NorthwestTradeCleared();
        NpcEvent("route_report", t.scout, t.merchant, t.hub, t.report);
        scout.personalMemory = t.report;
        merchant.personalMemory = t.report;
        t.known = true;
        t.phase = t.reportedSafe ? 5 : 4;
        t.work = 0;
        merchant.timer = 0;
        journal.push_back("북서 길목 정찰 보고: " + t.report);
    }
    if (t.reportedSafe && !t.opened)
    {
        bool barrier = SetTradeProp(2, 5), sign = SetTradeProp(3, 7);
        t.opened = barrier && sign;
    }
    if (t.phase == 5 && at(merchant, t.load) && t.opened)
    {
        t.phase = 6;
        t.work = 0;
    }
    if (t.phase == 6)
    {
        if (!at(merchant, t.load))
            t.work = 0;
        else
            t.work += dt;
        if (t.work >= TradeRouteSettings::LoadSeconds && t.depotStock > 0 && t.cargo == 0)
        {
            t.cargo = t.depotStock;
            t.depotStock = 0;
            t.work = 0;
            t.phase = 7;
            merchant.timer = 0;
            NpcEvent("trade_loading",
                t.merchant,
                -2,
                merchant.position,
                "길목에 남아 있던 보급품을 적재했다. 캠프에 직접 가져가야 한다.");
        }
    }
    if (t.phase == 7 && at(merchant, t.posts[1]))
    {
        t.phase = 8;
        t.work = 0;
    }
    if (t.phase == 8 && !at(merchant, t.posts[1]))
        t.work = 0;
    if (t.phase == 8 && at(merchant, t.posts[1]))
    {
        t.work += dt;
        if (t.work >= TradeRouteSettings::LoadSeconds)
        {
            int amount = std::min(t.cargo, TradeRouteSettings::CampCapacity - supplyStory.campStock);
            amount = std::max(0, amount);
            supplyStory.campStock += amount;
            t.cargo -= amount;
            t.delivered += amount;
            if (t.cargo == 0)
            {
                t.phase = 9;
                merchant.timer = 0;
                scout.timer = 0;
                NpcEvent("trade_delivery",
                    t.merchant,
                    -2,
                    t.hub,
                    "북서 길목의 보급품이 캠프에 도착해 공동 재고에 들어왔다.");
                journal.push_back("북서 교역 재개: 현장 정찰과 실제 운반을 거쳐 보급품 " +
                                  std::to_string(t.delivered) + "몫이 캠프에 도착했다.");
                if (Distance(player, t.hub) < 25)
                    Notice(
                        "북서 보급품 도착 · 캠프 공동 재고에 총 " + std::to_string(t.delivered) + "몫 인계");
            }
        }
    }
    t.refresh -= dt;
    if (t.refresh <= 0)
    {
        t.refresh = 2;
        SetTradeProp(0, supplyStory.campStock >= 3 ? 2 : supplyStory.campStock > 0 ? 1 : 0);
        SetTradeProp(1, t.depotStock == 0 ? 0 : t.phase == 6 && t.work > 3 ? 1 : 2);
    }
}

bool LevelOne::InteractNorthwestTrade()
{
    auto& t = northwestTrade;
    if (!t.placed || bearCave.inside)
        return false;
    auto near = [&](Point p)
    {
        return Distance(player, p) < TradeRouteSettings::ReportRange && map.ClearLine(player, p);
    };
    if (t.phase == 10 && t.cargo > 0 && npcs[t.merchant].health <= 0 && near(npcs[t.merchant].position) &&
        !TradeThreat(player, 6))
    {
        t.carried = t.cargo;
        t.cargo = 0;
        t.phase = 11;
        Notice("운송인이 남긴 보급품을 회수했습니다. 캠프 보급 거점으로 가져갈 수 있습니다.");
        return true;
    }
    if (t.phase == 9 && !near(t.hub) && !near(t.load))
        return false;
    if (!near(t.hub) && !near(t.load) && !(npcs[t.scout].health > 0 && near(npcs[t.scout].position)) &&
        !(npcs[t.merchant].health > 0 && near(npcs[t.merchant].position)))
        return false;
    t.known = true;
    if (t.phase == 11 && near(t.hub))
    {
        int amount =
            std::min(t.carried, std::max(0, TradeRouteSettings::CampCapacity - supplyStory.campStock));
        supplyStory.campStock += amount;
        t.carried -= amount;
        t.delivered += amount;
        if (t.carried == 0)
        {
            t.phase = 9;
            NpcEvent(
                "trade_delivery", -1, -2, t.hub, "플레이어가 운송인이 남긴 보급품을 캠프까지 직접 전달했다.");
            journal.push_back("북서 보급품 회수 운송 완료: 남은 짐을 캠프 공동 재고로 인계했다.");
        }
        Notice(amount ? "보급품을 캠프 공동 재고에 인계했습니다."
                      : "캠프 재고가 가득 차 짐을 아직 받지 못합니다.");
        return true;
    }
    if ((t.phase == 0 || t.phase == 4) && near(t.hub) && npcs[t.scout].health > 0 &&
        npcs[t.merchant].health > 0 && npcs[t.scout].relations[-1] >= -10 &&
        npcs[t.merchant].relations[-1] >= -10 && banditLeader.defeated && near(npcs[t.scout].position))
    {
        t.phase = 1;
        t.stop = 0;
        t.sample = 0;
        t.sampled = false;
        npcs[t.scout].timer = 0;
        NpcEvent("route_tip",
            -1,
            t.scout,
            t.hub,
            "플레이어가 북서 대장 처치 소식을 알렸다. 정찰자가 다른 위협과 통행을 직접 확인하러 간다.");
        Notice("정찰자가 출발합니다. 대장 처치와 길목 전체 안전은 따로 확인합니다.");
        return true;
    }
    int speaker = npcs[t.scout].health > 0 && near(npcs[t.scout].position)         ? t.scout
                  : npcs[t.merchant].health > 0 && near(npcs[t.merchant].position) ? t.merchant
                                                                                   : -1;
    if (speaker >= 0)
        OpenDialogue(npcs[speaker].name,
            std::string("“") + t.report + "”\n\n“" + TradeStatus() +
                ". 캠프 보급 거점에서 만나 직접 보고하고 물품을 인계하겠습니다.”");
    else
        Notice(std::string(near(t.hub) ? "캠프 보급 거점 · " : "길목의 남은 보급품 · ") + TradeStatus());
    return true;
}

void LevelOne::DrawTradeProp(Renderer& r, int slot)
{
    const auto& t = northwestTrade;
    if (!t.placed || slot < 0 || slot >= static_cast<int>(t.props.size()))
        return;
    const auto& prop = t.props[slot];
    r.TradeRouteProp(Project(prop.position), prop.asset);
    if ((slot == 0 && Distance(player, t.hub) < 8) || (slot == 1 && Distance(player, t.load) < 8))
    {
        Point p = Project(slot == 0 ? t.hub : t.load);
        r.Text(p.x - 90, p.y - 65, "[E] 북서 보급 거점", {.94f, .69f, .34f}, .9f);
        r.Text(p.x - 100, p.y - 85, TradeStatus(), {.91f, .86f, .72f}, .8f);
    }
}
