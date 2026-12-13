#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/AnimationLayout.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
    const Color Ink(.055f, .085f, .085f, .95f);
    const Color Cream(.91f, .86f, .72f);
    const Color Gold(.94f, .69f, .34f);

    void CaveMapMarker(Renderer& r, Point p, bool cleared, bool claimed, bool compact, int number)
    {
        Color color = claimed   ? Color(.58f, .65f, .65f)
                      : cleared ? Color(.5f, .9f, .65f)
                                : Color(1.f, .65f, .3f);
        r.Triangle({p.x, p.y - 6}, {p.x - 6, p.y + 4}, {p.x + 6, p.y + 4}, color);
        r.Rect(p.x - 2, p.y, 4, 4, Ink);
        std::string label = (compact ? "굴 " : "곰의 굴 ") + std::to_string(number);
        label += claimed ? " · 완료" : cleared ? " · 보상 남음" : " · 미처치";
        r.Text(p.x + 7, p.y - 9, label, color, compact ? .75f : .9f);
    }

    void Bar(Renderer& r, float x, float y, float width, float height, float fraction, Color color)
    {
        r.Rect(x, y, width, height, {.10f, .13f, .12f});
        r.Rect(x, y, width * std::max(0.f, std::min(1.f, fraction)), height, color);
    }
}

void LevelOne::DrawWorld(Renderer& r)
{
    if (bearCave.inside)
    {
        DrawBearCave(r);
        return;
    }

    struct DrawItem
    {
        float depth;
        int type;
        int index;
    };

    std::vector<DrawItem> items;

    for (int y = std::max(0, static_cast<int>(camera.y) + LevelMap::Height / 2 - 38);
        y < std::min(LevelMap::Height, static_cast<int>(camera.y) + LevelMap::Height / 2 + 39);
        ++y)
        for (int x = std::max(0, static_cast<int>(camera.x) + LevelMap::Width / 2 - 38);
            x < std::min(LevelMap::Width, static_cast<int>(camera.x) + LevelMap::Width / 2 + 39);
            ++x)
        {
            int i = y * LevelMap::Width + x;
            Point center = map.Center(i);
            if (std::fabs(center.x - camera.x) > 38 || std::fabs(center.y - camera.y) > 38)
                continue;

            if (!Visible(center, 150))
            {
                continue;
            }

            LevelMap::Tile tile = map.At(i);
            LevelMap::Tile ground = map.GroundAt(i);
            Point a = {center.x - .5f, center.y - .5f};
            Point b = {center.x + .5f, center.y - .5f};
            Point c = {center.x + .5f, center.y + .5f};
            Point d = {center.x - .5f, center.y + .5f};
            Material material = ground == LevelMap::Tile::Water  ? Material::Water
                                : ground == LevelMap::Tile::Dirt ? Material::Dirt
                                                                 : Material::Grass;
            Color color = ground == LevelMap::Tile::Water  ? Color(.14f, .36f, .37f)
                          : ground == LevelMap::Tile::Dirt ? Color(.44f, .36f, .24f)
                                                           : Color(.27f, .33f, .20f);
            if (ground != LevelMap::Tile::Water)
            {
                color = RegionGroundColor(center, color);
            }
            r.SurfaceQuad(Project(a), Project(b), Project(c), Project(d), a, b, c, d, material, color);

            if (tile == LevelMap::Tile::Grass && ground == LevelMap::Tile::Grass && i % 37 == 0)
                items.push_back({center.x + center.y, 8, i});
            if (tile == LevelMap::Tile::Tree || tile == LevelMap::Tile::Rock)
            {
                bool foundation = landmarks[0].placed && i == map.Index(landmarks[0].position);
                foundation = foundation || map.IsStructure(i);
                if (!foundation)
                    items.push_back({center.x + center.y, tile == LevelMap::Tile::Tree ? 0 : 1, i});
            }
        }

    for (const auto& enemy : enemies)
    {
        if (enemy.dead ||
            !(enemy.caravanWolf || enemy.lakeWolf || enemy.villageThreat == 3 || enemy.villageThreat == 4 ||
                enemy.towerGuard >= 0) ||
            enemy.attack != WolfAttack::Windup || !Visible(enemy.position))
        {
            continue;
        }
        Point side = {-enemy.chargeDirection.y * .65f, enemy.chargeDirection.x * .65f};
        Point end = {enemy.position.x + enemy.chargeDirection.x * 3.3f,
            enemy.position.y + enemy.chargeDirection.y * 3.3f};
        r.Quad(Project({enemy.position.x + side.x, enemy.position.y + side.y}),
            Project({enemy.position.x - side.x, enemy.position.y - side.y}),
            Project({end.x - side.x, end.y - side.y}),
            Project({end.x + side.x, end.y + side.y}),
            {1.f, .22f, .10f, .3f + .15f * std::sin(clock * 18)});
    }

    if (warriorCamp.placed && warriorCamp.health > 0 && warriorCamp.state == GuardState::Windup &&
        Visible(warriorCamp.guard))
    {
        Point origin = warriorCamp.guard;
        Point direction = warriorCamp.aim;
        Point side = {-direction.y * .8f, direction.x * .8f};
        Point end = {origin.x + direction.x * 2.7f, origin.y + direction.y * 2.7f};
        r.Quad(Project({origin.x + side.x, origin.y + side.y}),
            Project({origin.x - side.x, origin.y - side.y}),
            Project({end.x - side.x, end.y - side.y}),
            Project({end.x + side.x, end.y + side.y}),
            {1.f, .25f, .1f, .35f});
    }
    r.BeginShadows();

    for (const DrawItem& item : items)
    {
        if (item.type == 8)
            continue;
        Point p = Project(map.Center(item.index));
        r.SoftShadow(p, item.type == 0 ? 18.f : 13.f, 7, item.type == 0 ? 45.f : 16.f, .65f);
    }

    for (const Enemy& enemy : enemies)
    {
        if (!enemy.dead && Visible(enemy.position))
        {
            r.SoftShadow(Project(enemy.position), 18, 6, 23, .8f);
        }
    }

    for (const auto& npc : npcs)
    {
        if (npc.health > 0 && Visible(npc.position))
            r.SoftShadow(Project(npc.position), 10, 5, 25, .9f);
    }
    for (const auto& building : map.Buildings())
    {
        if (Visible(building.position, 180))
            r.SoftShadow(Project(building.position), 45, 18, 55, .8f);
    }
    for (const auto& prop : map.DensityProps())
        if (prop.asset < 4 && Visible(prop.position, 180))
            r.SoftShadow(Project(prop.position), 32, 12, 40, .75f);
    for (const auto& prop : map.Props())
        if (Visible(prop.position))
            r.SoftShadow(Project(prop.position), 14, 6, 20, .7f);
    if (lakeEncounter.placed)
    {
        if (Visible(lakeEncounter.camp, 180))
            items.push_back({lakeEncounter.camp.x + lakeEncounter.camp.y, 22, 0});
        if (Visible(lakeEncounter.survivor))
            items.push_back({lakeEncounter.survivor.x + lakeEncounter.survivor.y, 23, 0});
        for (size_t i = 0; i < lakeEncounter.traces.size(); ++i)
            if (Visible(lakeEncounter.traces[i]) && Distance(player, lakeEncounter.traces[i]) < 20)
                items.push_back(
                    {lakeEncounter.traces[i].x + lakeEncounter.traces[i].y, 24, static_cast<int>(i)});
    }
    if (caravan.stage != CaravanStage::Absent && Visible(caravan.cart))
    {
        r.SoftShadow(Project(caravan.cart), 25, 9, 25, .7f);
    }
    r.SoftShadow(Project(player), 11, 5, 28, .95f);
    if (warriorCamp.placed && warriorCamp.health > 0 && Visible(warriorCamp.guard))
    {
        r.SoftShadow(Project(warriorCamp.guard), 11, 5, 28, .9f);
    }
    r.EndShadows();

    for (size_t i = 0; i < enemies.size(); ++i)
    {
        const Enemy& enemy = enemies[i];

        if (!enemy.dead && Visible(enemy.position))
        {
            items.push_back({enemy.position.x + enemy.position.y, 2, static_cast<int>(i)});
        }
    }

    for (size_t i = 0; i < loot.size(); ++i)
    {
        if (Visible(loot[i].position))
        {
            items.push_back({loot[i].position.x + loot[i].position.y, 3, static_cast<int>(i)});
        }
    }

    for (size_t i = 0; i < npcs.size(); ++i)
    {
        if (Visible(npcs[i].position))
            items.push_back({npcs[i].position.x + npcs[i].position.y, 6, static_cast<int>(i)});
    }
    for (size_t i = 0; i < map.Buildings().size(); ++i)
    {
        const auto& building = map.Buildings()[i];
        if (Visible(building.position, 180))
            items.push_back({building.position.x + building.position.y, 7, static_cast<int>(i)});
    }
    for (size_t i = 0; i < map.Props().size(); ++i)
    {
        const auto& prop = map.Props()[i];
        if (prop.layoutOnly)
            continue;
        bool palisade =
            prop.kind >= ModelKind::VillagePalisade && prop.kind <= ModelKind::VillagePalisadeBroken;
        if (Visible(prop.position, palisade ? 180 : 100))
        {
            float depth = prop.position.x + prop.position.y;
            if (palisade || prop.kind >= ModelKind::VillagePartHomeRebuildYardSawTrestle)
            {
                unsigned asset =
                    static_cast<unsigned>(prop.kind) - static_cast<unsigned>(ModelKind::VillageHomeA);
                float angle =
                    prop.facing * (prop.kind == ModelKind::VillagePalisade ? .78539816f : 1.5707963f);
                float x = (ResourceAnimation::VillageMinX[asset] + ResourceAnimation::VillageMaxX[asset]) *
                          .5f * prop.scale;
                float y = (ResourceAnimation::VillageMinY[asset] + ResourceAnimation::VillageMaxY[asset]) *
                          .5f * prop.scale;
                depth += (std::cos(angle) - std::sin(angle)) * x + (std::sin(angle) + std::cos(angle)) * y;
            }
            items.push_back({depth, 9, static_cast<int>(i)});
        }
    }
    for (int i = 0; i < static_cast<int>(storySites.size()); ++i)
    {
        if ((i != 4 || routeChoice == 0) && (i != 9 || !checkpoint.placed) && Visible(storySites[i]))
        {
            items.push_back({storySites[i].x + storySites[i].y, 10, i});
        }
    }
    for (size_t i = 0; i < bypassTrail.size(); ++i)
    {
        if (Visible(bypassTrail[i]))
        {
            items.push_back({bypassTrail[i].x + bypassTrail[i].y, 12, static_cast<int>(i)});
        }
    }
    if (caravan.stage != CaravanStage::Absent && Visible(caravan.cart))
    {
        items.push_back({caravan.cart.x + caravan.cart.y, 11, 0});
    }
    if (warriorCamp.placed)
    {
        if (Visible(warriorCamp.site))
        {
            items.push_back({warriorCamp.site.x + warriorCamp.site.y, 13, 0});
            if (warriorCamp.health <= 0 && !progress.ownsSpear)
            {
                items.push_back({warriorCamp.site.x + warriorCamp.site.y, 15, 0});
            }
        }
        if (warriorCamp.health > 0 && Visible(warriorCamp.guard))
        {
            items.push_back({warriorCamp.guard.x + warriorCamp.guard.y, 14, 0});
        }
        for (size_t i = 0; i < warriorCamp.breadcrumbs.size(); ++i)
        {
            Point position = warriorCamp.breadcrumbs[i];
            if (Visible(position))
            {
                items.push_back({position.x + position.y, 16, static_cast<int>(i)});
            }
        }
    }
    for (int village = 0; village < 5; ++village)
    {
        const auto& activity = villageActivities[village];
        if (activity.placed && Visible(activity.facility))
        {
            items.push_back({activity.facility.x + activity.facility.y, 17, village});
        }
    }
    for (int i = 0; i < 3; ++i)
    {
        if (landmarks[i].placed && Visible(landmarks[i].position, i == 0 ? 350.f : 200.f))
        {
            items.push_back({landmarks[i].position.x + landmarks[i].position.y, 18 + i, i});
        }
    }
    if (hometown.actors[0] >= 0 && Visible(hometown.worksite))
    {
        items.push_back({hometown.worksite.x + hometown.worksite.y, 21, 0});
    }
    if (checkpoint.placed)
    {
        const Point positions[] = {checkpoint.center, checkpoint.center, checkpoint.camp,
            checkpoint.sign, checkpoint.guards[0], checkpoint.guards[1]};
        for (int i = 0; i < 6; ++i)
        {
            if (Visible(positions[i], 300))
            {
                float depth = positions[i].x + positions[i].y;
                if (i < 2)
                {
                    float x = i == 0 ? -2.6f : 2.65f;
                    depth += (checkpoint.right.x + checkpoint.right.y) * x;
                }
                items.push_back({depth, 25, i});
            }
        }
        for (Point point : checkpoint.trail)
        {
            if (Visible(point))
            {
                Point feet = Project(point);
                r.Ellipse(feet.x - 3, feet.y, 2, 1, {.25f, .19f, .12f, .8f}, 6);
                r.Ellipse(feet.x + 3, feet.y - 3, 2, 1, {.25f, .19f, .12f, .8f}, 6);
                if (Distance(player, point) < 5)
                {
                    r.Text(feet.x - 24, feet.y - 22, "옆길 흔적", Gold, .8f);
                }
            }
        }
    }
    if (communityScene.placed)
    {
        Point record = communityScene.entrance;
        if (Visible(record))
        {
            items.push_back({record.x + record.y, 26,
                static_cast<int>(communityScene.props.size() + communityScene.positions.size())});
        }
        for (unsigned i = 0; i < communityScene.props.size(); ++i)
        {
            Point point = communityScene.props[i].position;
            if (Visible(point, 250))
            {
                items.push_back({point.x + point.y, 26, static_cast<int>(i)});
            }
        }
        for (unsigned i = 0; i < communityScene.positions.size(); ++i)
        {
            Point point = communityScene.positions[i];
            if (communityScene.health[i] > 0 && Visible(point))
            {
                items.push_back({point.x + point.y, 26, static_cast<int>(i + communityScene.props.size())});
            }
        }
    }
    for (unsigned i = 0; i < lakeScenery.size(); ++i)
    {
        Point point = lakeScenery[i].position;
        if (Visible(point))
        {
            items.push_back({point.x + point.y, 27, static_cast<int>(i)});
        }
    }
    for (int region = 0; region < 2; ++region)
    {
        for (int slot = 0; slot < 5; ++slot)
        {
            auto site = settlementSurvey.sites[region][slot];
            if (site.placed && Visible(site.position, 260))
            {
                items.push_back({site.position.x + site.position.y, 28, region * 5 + slot});
            }
        }
        const auto& guide = settlementSurvey.guides[region];
        if (guide.placed && guide.health > 0 && Visible(guide.position))
        {
            items.push_back({guide.position.x + guide.position.y, 28, 10 + region});
        }
    }
    items.push_back({player.x + player.y, 4, 0});
    items.push_back({map.Camp().x + map.Camp().y, 5, 0});
    for (int i = 0; i < 10; ++i)
    {
        const auto& site = departurePreparation.sites[i];
        if (site.placed && Visible(site.position, 200))
        {
            items.push_back({site.position.x + site.position.y, 29, i});
        }
    }
    for (int i = 0; i < 6; ++i)
    {
        const auto& site = settlementCouncil.sites[i];
        if (site.placed && Visible(site.position, 200))
        {
            items.push_back({site.position.x + site.position.y, 30, i});
        }
    }
    for (int i = 0; i < 7; ++i)
    {
        const auto& site = convoyJourney.sites[i];
        if (site.placed && Visible(site.position, 200))
        {
            items.push_back({site.position.x + site.position.y, 31, i});
        }
    }
    for (int i = 0; i < 10; ++i)
    {
        const auto& site = settlementFinale.sites[i];
        if (site.placed && Visible(site.position, 200))
        {
            items.push_back({site.position.x + site.position.y, 32, i});
        }
    }
    for (int i = 0; i < 10; ++i)
    {
        const auto& site = settledLife.sites[i];
        if (site.placed && Visible(site.position, 200))
        {
            items.push_back({site.position.x + site.position.y, 33, i});
        }
    }
    for (int i = 0; i < static_cast<int>(wildlife.size()); ++i)
        if (Visible(wildlife[i].position))
            items.push_back({wildlife[i].position.x + wildlife[i].position.y, 34, i});
    for (int i = 0; i < static_cast<int>(wildlifeProps.size()); ++i)
        if (Visible(wildlifeProps[i].position, 300))
            items.push_back({wildlifeProps[i].position.x + wildlifeProps[i].position.y, 35, i});
    for (int i = 0; i < static_cast<int>(northwestRegion.props.size()); ++i)
        if (Visible(northwestRegion.props[i].position, 350))
            items.push_back(
                {northwestRegion.props[i].position.x + northwestRegion.props[i].position.y, 36, i});
    for (int i = 0; i < static_cast<int>(banditCamp.props.size()); ++i)
        if (Visible(banditCamp.props[i].position, 700))
            items.push_back({banditCamp.props[i].position.x + banditCamp.props[i].position.y, 37, i});
    for (int i = 0; i < static_cast<int>(banditCamp.actors.size()); ++i)
        if (Visible(banditCamp.actors[i].position))
            items.push_back({banditCamp.actors[i].position.x + banditCamp.actors[i].position.y, 37, 6 + i});
    for (int i = 0; i < static_cast<int>(banditCamp.routeProps.size()); ++i)
        if (Visible(banditCamp.routeProps[i].position, 200))
            items.push_back(
                {banditCamp.routeProps[i].position.x + banditCamp.routeProps[i].position.y, 38, i});
    for (int i = 0; i < static_cast<int>(fortress.props.size()); ++i)
        if (Visible(fortress.props[i].position, 500))
            items.push_back({fortress.props[i].position.x + fortress.props[i].position.y, 39, i});
    for (int i = 0; i < static_cast<int>(fortress.foundations.size()); ++i)
        if (Visible(fortress.foundations[i].position, 300))
            items.push_back({fortress.foundations[i].position.x + fortress.foundations[i].position.y,
                39,
                static_cast<int>(fortress.props.size()) + i});
    if (banditLeader.placed && Visible(banditLeader.actor.position, 200))
        items.push_back({banditLeader.actor.position.x + banditLeader.actor.position.y, 40, 0});
    if (fortressRewards.placed)
    {
        if (Visible(fortressRewards.chest, 200))
            items.push_back({fortressRewards.chest.x + fortressRewards.chest.y, 41, 0});
        if (Visible(fortressRewards.record, 200))
            items.push_back({fortressRewards.record.x + fortressRewards.record.y, 41, 1});
    }
    for (int i = 0; i < static_cast<int>(map.DensityProps().size()); ++i)
    {
        const auto& prop = map.DensityProps()[i];
        if (Visible(prop.position, 220))
            items.push_back({prop.position.x + prop.position.y, 42, i});
    }
    std::stable_sort(items.begin(),
        items.end(),
        [](const DrawItem& a, const DrawItem& b)
        {
            return a.depth < b.depth;
        });

    for (const DrawItem& item : items)
    {
        if (item.type == 42)
        {
            const auto& prop = map.DensityProps()[item.index];
            Point p = Project(prop.position), hero = Project(player);
            bool covers = prop.asset < 4 && hero.y < p.y && hero.y > p.y - 155 &&
                          std::fabs(hero.x - p.x) < (prop.halfSize.x + prop.halfSize.y) * 16;
            r.DensityProp(p, prop.asset, prop.facing, covers ? .4f : 1.f);
            continue;
        }
        if (item.type == 41)
        {
            DrawFortressReward(r, item.index);
            continue;
        }
        if (item.type == 40)
        {
            DrawBanditLeader(r);
            continue;
        }
        if (item.type == 39)
        {
            DrawFortress(r, item.index);
            continue;
        }
        if (item.type == 38)
        {
            DrawBanditRouteProp(r, item.index);
            continue;
        }
        if (item.type == 37)
        {
            DrawBanditCamp(r, item.index);
            continue;
        }
        if (item.type == 36)
        {
            DrawNorthwestOutpost(r, item.index);
            continue;
        }
        if (item.type == 34)
        {
            DrawWildlife(r, item.index);
            continue;
        }
        if (item.type == 35)
        {
            DrawWildlifeProp(r, item.index);
            continue;
        }
        if (item.type == 33)
        {
            DrawSettledLife(r, item.index);
            continue;
        }
        if (item.type == 32)
        {
            DrawSettlementFinale(r, item.index);
            continue;
        }
        if (item.type == 31)
        {
            DrawConvoyJourney(r, item.index);
            continue;
        }
        if (item.type == 30)
        {
            DrawSettlementCouncil(r, item.index);
            continue;
        }
        if (item.type == 29)
        {
            DrawDeparturePreparation(r, item.index);
            continue;
        }
        if (item.type == 28)
        {
            DrawSettlementSurvey(r, item.index);
        }
        else if (item.type == 26)
        {
            DrawCommunityScene(r, item.index);
        }
        else if (item.type == 27)
        {
            auto prop = lakeScenery[item.index];
            r.CommunityProp(Project(prop.position), prop.asset, prop.direction);
        }
        else if (item.type == 25)
        {
            DrawCheckpoint(r, item.index);
        }
        else if (item.type >= 22 && item.type <= 24)
        {
            DrawLakeEncounter(r, item.type, item.index);
        }
        else if (item.type == 21)
        {
            Point p = Project(hometown.worksite);
            r.Model((hometown.flags & 8) ? ModelKind::VillageWoodBench : ModelKind::VillageRuinBase, p, .45f);
            for (int i = 0; i < std::min(3, hometown.foodStock); ++i)
                r.Model(ModelKind::StorySupplies, {p.x - 34 + i * 12.f, p.y + 12}, .24f);
            for (int i = 0; i < std::min(3, hometown.timberStock / 2); ++i)
                r.Model(ModelKind::StoryBaggage, {p.x + 27 + i * 12.f, p.y + 12}, .24f);
            if (Distance(player, hometown.worksite) < 10)
            {
                r.Text(p.x - 55,
                    p.y - 110,
                    (hometown.flags & 8) ? "함께 먹는 저녁 자리" : "무크의 공동 재건터",
                    Gold,
                    .9f);
                r.Text(p.x - 70,
                    p.y - 127,
                    "식량 " + std::to_string(hometown.foodStock) + " · 자재 " +
                        std::to_string(hometown.timberStock) + " · 주택 보수 " +
                        std::to_string(hometown.houseJobs),
                    Cream,
                    .8f);
            }
        }
        else if (item.type == 18)
        {
            DrawLookout(r);
        }
        else if (item.type == 19)
        {
            Point p = Project(landmarks[1].position);
            r.Model(ModelKind::StoryTent, {p.x - 25, p.y - 12}, .6f);
            r.Model(ModelKind::Camp, p, .7f);
            r.Flame(p, .5f);
        }
        else if (item.type == 20)
        {
            Point p = Project(landmarks[2].position);
            r.Model(ModelKind::Pine, p, 1.35f);
            if (!progress.herbCacheHarvested)
            {
                r.Model(ModelKind::StorySupplies, {p.x + 24, p.y + 6}, .6f);
            }
        }
        else if (item.type == 17)
        {
            int village = item.index;
            Point p = Project(villageActivities[village].facility);
            const ModelKind models[] = {ModelKind::StorySupplies,
                ModelKind::StoryFenceCart,
                ModelKind::Table,
                ModelKind::StoryTent,
                ModelKind::StoryBrazier};
            const Color colors[] = {{.64f, .9f, .60f},
                {.9f, .76f, .49f},
                {1.f, .67f, .34f},
                {.63f, .8f, 1.f},
                {.97f, .85f, .58f}};
            r.Model(models[village], p, village == 3 ? .65f : .85f);
            if (village == 2)
            {
                r.Model(ModelKind::GroundSword, {p.x + 6, p.y - 16}, .65f);
            }
            r.Text(p.x - 60, p.y - 90, VillageTitle(village), colors[village], 1.1f);
            if (Distance(player, villageActivities[village].facility) < 2.1f)
            {
                r.Text(p.x - 50, p.y - 114, "[E] 의뢰·전용 서비스", Cream, 1.1f);
            }
        }
        else if (item.type == 13)
        {
            r.Model(ModelKind::StoryCampsite, Project(warriorCamp.site), 1.2f);
            r.Model(ModelKind::StoryBaggage, Project({warriorCamp.site.x + 1, warriorCamp.site.y - 1}), .7f);
        }
        else if (item.type == 14)
        {
            const auto& camp = warriorCamp;
            Point p = Project(camp.guard);
            float sx = camp.aim.x - camp.aim.y, sy = camp.aim.x + camp.aim.y;
            int direction = std::fabs(sx) > std::fabs(sy) ? (sx < 0 ? 1 : 2) : (sy < 0 ? 3 : 0);
            bool attack = camp.state == GuardState::Windup || camp.state == GuardState::Strike;
            r.ArmedCharacter(p,
                0,
                direction,
                camp.gait,
                camp.attackAge,
                attack                                ? 2
                : camp.state == GuardState::Returning ? 1
                                                      : 0);
            if (camp.state == GuardState::Guarding || camp.state == GuardState::Windup)
            {
                Point shield =
                    Project({camp.guard.x + camp.aim.x * .4f, camp.guard.y + camp.aim.y * .4f}, 28);
                r.Ellipse(shield.x, shield.y, 11, 15, {.55f, .58f, .57f});
                r.Ellipse(shield.x, shield.y, 8, 12, {.32f, .21f, .12f});
                r.Line({shield.x, shield.y - 9}, {shield.x, shield.y + 9}, 2, {.68f, .65f, .51f});
            }
            Bar(r, p.x - 30, p.y - 85, 60, 5, camp.health / 110.f, {.8f, .23f, .17f});
            const char* state = camp.state == GuardState::Windup       ? "공격 준비!"
                                : camp.state == GuardState::Recovering ? "빈틈!"
                                                                       : "방패병";
            r.Text(p.x - 30, p.y - 108, state, camp.flash > 0 ? Color(1, .6f, .4f) : Cream, 1.1f);
        }
        else if (item.type == 15)
        {
            Point p = Project(warriorCamp.site);
            r.Model(ModelKind::GroundSpear, p);
            r.Text(p.x - 28, p.y - 42, "양손창", Gold, 1.1f);
        }
        else if (item.type == 16)
        {
            r.Model(ModelKind::GroundSword, Project(warriorCamp.breadcrumbs[item.index]), .45f);
        }
        else if (item.type == 12)
        {
            int index = item.index;
            Point position = bypassTrail[index];
            Point direction = bypassTrailDirections[index];
            if (index % 3 == 0)
            {
                const ModelKind props[] = {
                    ModelKind::StoryCampsite, ModelKind::StoryBaggage, ModelKind::StoryMarker};
                r.Model(props[(index / 3) % 3], Project(position), .8f);
            }
            // Low footprints point onward without adding another interaction beacon.
            for (int footprint = 0; footprint < 5; ++footprint)
            {
                float side = footprint % 2 == 0 ? .18f : -.18f;
                Point ground = {position.x + direction.x * footprint * .42f - direction.y * side,
                    position.y + direction.y * footprint * .42f + direction.x * side};
                if (!map.CanOccupy(ground) || !map.ClearLine(position, ground))
                {
                    continue;
                }
                Point p = Project(ground);
                r.Ellipse(p.x, p.y, 3, 1.8f, {.18f, .14f, .10f, .7f}, 8);
            }
        }
        else if (item.type == 11)
        {
            r.Model(ModelKind::StoryFenceCart, Project(caravan.cart), 1.3f);
        }
        else if (item.type == 10)
        {
            Point p = Project(storySites[item.index]);
            const ModelKind kinds[] = {ModelKind::StoryHearth,
                ModelKind::StoryBaggage,
                ModelKind::StoryMarker,
                ModelKind::StorySatchel,
                routeChoice == 1 ? ModelKind::StoryCampsite : ModelKind::StorySupplies,
                ModelKind::StoryBrazier,
                ModelKind::StorySatchel,
                ModelKind::StorySupplies,
                ModelKind::StorySatchel,
                ModelKind::StoryMarker};
            r.Model(kinds[item.index], p);
            if (item.index == 5 && journeyStage >= JourneyStage::Reunited)
            {
                r.Flame(p, .4f);
            }
        }
        else if (item.type == 0 || item.type == 1)
        {
            Point center = map.Center(item.index);
            Point p = Project(center);
            Point hero = Project(player);
            bool occludes =
                item.type == 0 && hero.y < p.y && hero.y > p.y - 95 && std::fabs(hero.x - p.x) < 33;
            r.Model(item.type == 0 ? ModelKind::Pine : ModelKind::Rock,
                p,
                item.type == 0 ? .68f : .8f,
                item.type == 0 ? (occludes ? .30f : .72f) : 1.f,
                0,
                1,
                0,
                -1,
                item.type == 0 ? map.RegionAt(center) + 1 : 0);
        }
        else if (item.type == 2)
        {
            const Enemy& enemy = enemies[item.index];
            Point p = Project(enemy.position);
            r.Model(enemy.kind ? ModelKind::Wolf : ModelKind::Boar,
                p,
                enemy.villageThreat == 4 ? 1.25f : .9f,
                1,
                enemy.gait,
                enemy.facing,
                enemy.flash > 0 ? .65f : 0,
                (enemy.caravanWolf || enemy.lakeWolf || enemy.villageThreat == 3 ||
                    enemy.villageThreat == 4 || enemy.towerGuard >= 0)
                    ? (enemy.attack == WolfAttack::Charge    ? 2
                          : enemy.attack == WolfAttack::Hunt ? 1
                                                             : 0)
                : enemy.cooldown > .75f && Distance(player, enemy.position) < 2 ? 2
                : Distance(player, enemy.position) < 10                         ? 1
                                                                                : 0);
            if (enemy.caravanWolf || enemy.lakeWolf || enemy.villageThreat == 3 || enemy.villageThreat == 4 ||
                enemy.towerGuard >= 0)
            {
                if (enemy.attack == WolfAttack::Windup)
                {
                    r.Text(p.x - 28, p.y - 78, "돌진 준비!", {1, .48f, .22f}, 1.2f);
                }
                else if (enemy.attack == WolfAttack::Recovery)
                {
                    r.Text(p.x - 22, p.y - 78, "빈틈", {.6f, .95f, .7f}, 1.1f);
                }
            }

            if (enemy.villageThreat >= 0)
            {
                const char* title = enemy.villageThreat == 4   ? "계곡의 포식자"
                                    : enemy.villageThreat == 1 ? "사냥 의뢰 멧돼지"
                                                               : "정착지 위협 늑대";
                r.Text(p.x - 45, p.y - 105, title, Gold, 1.f);
            }
            if (Distance(player, enemy.position) < 7 || enemy.flash > 0)
            {
                Bar(r,
                    p.x - 21,
                    p.y - 52,
                    42,
                    4,
                    enemy.health / (enemy.maxHealth > 0 ? static_cast<float>(enemy.maxHealth)
                                       : enemy.kind     ? 56.f
                                                        : 42.f),
                    {.75f, .24f, .17f});
            }
        }
        else if (item.type == 3)
        {
            Point p = Project(loot[item.index].position);
            r.Model(ModelKind::Supply, p, .7f);
            r.Ellipse(p.x,
                p.y + 2,
                11,
                5,
                loot[item.index].kind == 0 ? Color(.40f, .80f, .40f, .35f) : Color(.92f, .68f, .29f, .35f));
        }
        else if (item.type == 8)
        {
            r.Model(ModelKind::GrassClump, Project(map.Center(item.index)), .85f);
        }
        else if (item.type == 9)
        {
            const auto& prop = map.Props()[item.index];
            r.Model(prop.kind, Project(prop.position, prop.elevation * 40), prop.scale, 1, 0, prop.facing);
        }
        else if (item.type == 7)
        {
            const auto& building = map.Buildings()[item.index];
            Point p = Project(building.position);
            Point hero = Project(player);
            float width = (building.halfSize.x + building.halfSize.y) * 28;
            bool coversHero = hero.y < p.y && hero.y > p.y - 155 && std::fabs(hero.x - p.x) < width * .55f;
            r.Model(building.ruined ? ModelKind::StoryBurnedHouse : building.kind,
                p,
                building.scale,
                coversHero ? .45f : 1.f,
                0,
                building.facing);
        }
        else if (item.type == 6)
        {
            const auto& npc = npcs[item.index];
            Point p = Project(npc.position);
            if (npc.health <= 0)
            {
                r.Line({p.x - 6, p.y - 10}, {p.x + 6, p.y + 2}, 2, {.65f, .53f, .45f});
                r.Line({p.x - 6, p.y + 2}, {p.x + 6, p.y - 10}, 2, {.65f, .53f, .45f});
                r.Text(p.x - 30, p.y - 30, std::string(npc.name) + " 사망", {.75f, .55f, .45f}, .8f);
                continue;
            }
            int storyFighter = item.index == supplyStory.actors[1]   ? 1
                               : item.index == supplyStory.actors[2] ? 2
                                                                     : -1;
            if (npc.guardDuty)
            {
                r.GuardCharacter(p, npc.direction, npc.gait, npc.guardAttackAge, npc.walking);
            }
            else if (storyFighter >= 0)
            {
                float age = supplyStory.attackAges[storyFighter];
                r.ArmedCharacter(p,
                    0,
                    age < 1.2f ? supplyStory.attackFaces[storyFighter] : npc.direction,
                    npc.gait,
                    age,
                    age < 1.2f    ? 2
                    : npc.walking ? 3
                                  : 0);
            }
            else
            {
                r.Character(p, 1 + item.index % 5, npc.direction, npc.gait, npc.walking ? 1 : 0);
            }
            if ((item.index == hometown.laborHunter && hometown.foodCargo > 0) ||
                (item.index == hometown.laborGatherer && hometown.timberCargo > 0))
                r.Model(ModelKind::StoryBaggage, {p.x + 12, p.y - 8}, .28f);
            if (item.index == supplyStory.actors[0] && supplyStory.cargo > 0)
            {
                r.Model(ModelKind::StoryBaggage, {p.x + 11, p.y + 3}, .45f);
            }
            bool major = npc.communityRole >= 0 || IsHometownActor(item.index) || IsCampActor(item.index) ||
                         IsMarketActor(item.index) || IsSettlementActor(item.index) ||
                         IsValleyActor(item.index) || IsVillageCourier(item.index) ||
                         item.index == caravan.merchant;
            if (major || Distance(player, npc.position) < 11)
            {
                std::string label = npc.name;
                size_t separator = label.find(" · ");
                if (!major && separator != std::string::npos)
                    label = label.substr(separator + std::string(" · ").size());
                r.Text(p.x - 35, p.y - 80, label, {.9f, .85f, .67f}, .9f);
            }
            if ((IsStoryActor(item.index) || IsHometownActor(item.index) || IsCampActor(item.index) ||
                    IsMarketActor(item.index) || IsSettlementActor(item.index) || IsValleyActor(item.index) ||
                    IsVillageCourier(item.index)) &&
                Distance(player, npc.position) < 9)
            {
                r.Text(p.x - 70, p.y - 105, npc.action, {.96f, .78f, .48f}, .9f);
            }
            if (npc.health < 100)
                Bar(r, p.x - 20, p.y - 56, 40, 4, npc.health / 100.f, {.85f, .3f, .2f});
        }
        else if (item.type == 4)
        {
            if (immunity == 0 || static_cast<int>(clock * 18) % 2 == 0 || health == 0)
            {
                if (lookoutDirection != 0)
                {
                    r.ClimbingCharacter(
                        Project(player, lookoutElevation), lookoutDirection > 0 ? lookoutElevation : 0);
                }
                else
                {
                    r.ArmedCharacter(Project(player, lookoutElevation),
                        static_cast<int>(progress.equippedWeapon),
                        attackAge < progress.AttackDuration() ? attackFacing : facing,
                        steps,
                        attackAge,
                        attackAge < progress.AttackDuration() ? 2
                        : moving                              ? 3
                                                              : 0);
                }
            }
        }
        else
        {
            Point p = Project(map.Camp());
            r.Model(ModelKind::Camp, p);
            r.Flame(p);
        }
    }

    for (const auto& village : map.Villages())
    {
        if (Visible(village.center, 180))
        {
            Point name = Project(village.center, 110);
            r.Text(name.x - 60, name.y, village.name, {.95f, .85f, .6f}, 1.f);
        }
    }

    if (caravan.stage != CaravanStage::Absent && caravan.stage != CaravanStage::Failed &&
        Visible(npcs[caravan.merchant].position))
    {
        const auto& merchant = npcs[caravan.merchant];
        Point p = Project(merchant.position, 112);
        const char* speech = caravan.stage == CaravanStage::Blocked      ? "늑대들이 길을 막았소!"
                             : caravan.stage == CaravanStage::Travelling ? "교역마을로 가겠소!"
                             : caravan.helped                            ? "길에서 도와준 분이군!"
                                                                         : "약초를 거래하겠소.";
        r.Text(p.x - r.TextWidth(speech, 1.1f) * .5f, p.y, speech, Cream, 1.1f);
    }

    // Hollow outlines and labels remain readable without covering the trail props.
    for (size_t i = 0; i < bypassTrail.size(); ++i)
    {
        Point trace = bypassTrail[i];
        if (routeChoice != 1 || Distance(player, trace) > 14 || !Visible(trace))
        {
            continue;
        }
        Point p = Project(trace);
        Color color = Gold;
        for (int side : {-1, 1})
        {
            float x = p.x + side * 23;
            r.Line({x, p.y - 9}, {x, p.y + 9}, 2, color);
            r.Line({x, p.y - 9}, {x - side * 7, p.y - 9}, 2, color);
            r.Line({x, p.y + 9}, {x - side * 7, p.y + 9}, 2, color);
        }
        if (i % 3 == 0)
        {
            r.Line({p.x, p.y - 19}, {p.x, p.y - 43}, 1, color);
            r.Text(p.x - 30, p.y - 65, "피난 흔적", Cream, 1.f);
        }
    }

    // Draw navigation beacons after scenery so trees and roofs cannot hide them.
    for (int i = 0; i < static_cast<int>(storySites.size()); ++i)
    {
        if (!StorySiteActive(i) || !Visible(storySites[i], 220))
        {
            continue;
        }

        Point base = Project(storySites[i]);
        float pulse = .85f + .15f * std::sin(clock * 2.5f + i);
        const float height = 170;
        const float clearHeight = 48;
        // Leave the prop unobscured; vertex alpha fades smoothly toward the ground.
        for (int layer = 0; layer < 3; ++layer)
        {
            float width = 23.f - layer * 8.f;
            r.GradientQuad({base.x - width, base.y - clearHeight},
                {base.x + width, base.y - clearHeight},
                {base.x + width * .45f, base.y - height},
                {base.x - width * .45f, base.y - height},
                {1.f, .73f, .27f, 0},
                {1.f, .73f, .27f, (.08f + layer * .045f) * pulse});
        }
        r.GradientQuad({base.x - 1, base.y - clearHeight},
            {base.x + 1, base.y - clearHeight},
            {base.x + 1, base.y - height},
            {base.x - 1, base.y - height},
            {1.f, .93f, .60f, 0},
            {1.f, .93f, .60f, .6f * pulse});
        r.Ellipse(base.x, base.y, 22 * pulse, 9 * pulse, {1.f, .76f, .30f, .08f});
        for (int particle = 0; particle < 4; ++particle)
        {
            float phase = std::fmod(clock * .32f + particle * .25f + i * .13f, 1.f);
            float x = base.x + std::sin(phase * 6.28f + particle) * 10;
            float fade = std::max(0.f, (phase * height - clearHeight) / (height - clearHeight));
            r.Ellipse(x, base.y - phase * height, 2, 3, {1.f, .9f, .5f, fade * (1 - phase) * .8f}, 8);
        }

        const char* labels[] = {
            "꺼진 화덕", "버려진 짐", "피난 전언", "전령의 짐", "행렬의 흔적", "고향의 불씨",
            "교역마을 행렬 장부", "거래 명세", "출입 기록", "정착지행 길목"};
        r.Text(base.x - r.TextWidth(labels[i], 1.f) * .5f, base.y - height - 24, labels[i], Gold, 1.f);
        if (Distance(player, storySites[i]) < 2.2f && map.ClearLine(player, storySites[i]))
        {
            r.Text(base.x - 35, base.y - height - 49, "[E] 조사", Cream, 1.2f);
        }
    }

    float hitEffect = std::fabs(attackAge - progress.AttackHitTime());
    if (attackAge < progress.AttackDuration() && hitEffect < .14f && health > 0)
    {
        Color effect(1.6f, 1.3f, .66f, (1 - hitEffect / .14f) * .65f);
        if (progress.equippedWeapon == PlayerProgress::Weapon::Spear)
        {
            Point tip = {player.x + attackAim.x * progress.AttackReach(),
                player.y + attackAim.y * progress.AttackReach()};
            r.Line(Project(player, 22), Project(tip, 22), 3, effect);
        }
        else
        {
            float direction = std::atan2(attackAim.y, attackAim.x);
            for (int i = 0; i < 18; ++i)
            {
                float angle = direction - 1.1f + i * 2.2f / 18;
                float next = angle + 2.2f / 18;
                Point a = {player.x + std::cos(angle) * 2.05f, player.y + std::sin(angle) * 2.05f};
                Point b = {player.x + std::cos(next) * 2.05f, player.y + std::sin(next) * 2.05f};
                r.Line(Project(a, 22), Project(b, 22), 3, effect);
            }
        }
    }
}

void LevelOne::DrawMap(Renderer& r)
{
    r.Rect(1040, 24, 216, 214, Ink);
    r.Text(1054, 34, "여정의 탐험 지도", Cream, 1.5f);
    const float mapScale = 992.f / (LevelMap::Width + LevelMap::Height);
    auto position = [mapScale](Point p)
    {
        return Point{1147 + (p.x - p.y) * .16875f * mapScale,
            140 + (p.x + p.y) * .10375f * mapScale};
    };
    for (int y = 0; y < LevelMap::Height; y += 8)
    {
        for (int x = 0; x < LevelMap::Width; x += 8)
        {
            int cell = y * LevelMap::Width + x;
            Point center = map.Center(cell);
            Point p = position(center);
            bool known = progress.MapCellExplored(x / 8, y / 8);
            Color color = !known                                  ? Color(.055f, .07f, .07f)
                          : map.At(cell) == LevelMap::Tile::Water ? Color(.18f, .40f, .43f)
                          : map.Open(cell) ? RegionGroundColor(center, {.39f, .43f, .28f})
                                           : Color(.20f, .29f, .21f);
            r.Rect(p.x, p.y, 1.8f * mapScale, 1.5f * mapScale, color);
        }
    }
    for (int site = 0; site < 3; ++site)
        DrawNorthwestMapMarker(r, position(northwestRegion.sites[site]), site, true);
    for (const Enemy& enemy : enemies)
    {
        float distance = Distance(player, enemy.position);
        if (enemy.dead || distance > 12 || !MapExplored(enemy.position) ||
            !map.ClearLine(player, enemy.position))
        {
            continue;
        }
        bool clear = true;
        for (float t = .5f; t < distance; t += .5f)
        {
            Point point = {player.x + (enemy.position.x - player.x) * t / distance,
                player.y + (enemy.position.y - player.y) * t / distance};
            int cell = map.Index(point);
            if (cell >= 0 && map.At(cell) == LevelMap::Tile::Tree)
            {
                clear = false;
                break;
            }
        }
        if (clear)
        {
            Point p = position(enemy.position);
            r.Ellipse(p.x, p.y, 2, 2, {.88f, .34f, .23f}, 6);
        }
    }
    for (const auto& animal : wildlife)
    {
        float distance = Distance(player, animal.position);
        if (animal.health <= 0 || distance > 12 || !MapExplored(animal.position) ||
            !map.ClearLine(player, animal.position))
            continue;
        bool clear = true;
        for (float t = .5f; t < distance; t += .5f)
        {
            Point sample = {player.x + (animal.position.x - player.x) * t / distance,
                player.y + (animal.position.y - player.y) * t / distance};
            int cell = map.Index(sample);
            if (cell >= 0 && map.At(cell) == LevelMap::Tile::Tree)
            {
                clear = false;
                break;
            }
        }
        if (clear)
        {
            Point p = position(animal.position);
            r.Ellipse(p.x, p.y, 2, 2, {.88f, .34f, .23f}, 6);
        }
    }
    for (const auto& actor : banditCamp.actors)
    {
        float distance = Distance(player, actor.position);
        if (actor.health <= 0 || distance > 12 || !MapExplored(actor.position) ||
            !map.ClearLine(player, actor.position))
            continue;
        bool clear = true;
        for (float t = .5f; t < distance; t += .5f)
        {
            Point sample = {player.x + (actor.position.x - player.x) * t / distance,
                player.y + (actor.position.y - player.y) * t / distance};
            int cell = map.Index(sample);
            if (cell >= 0 && map.At(cell) == LevelMap::Tile::Tree)
            {
                clear = false;
                break;
            }
        }
        if (clear)
        {
            Point p = position(actor.position);
            r.Ellipse(p.x, p.y, 2, 2, {.88f, .34f, .23f}, 6);
        }
    }
    for (const auto* entry : {banditLeader.placed ? &banditLeader.actor : nullptr})
    {
        if (!entry)
            continue;
        const auto& actor = *entry;
        float distance = Distance(player, actor.position);
        if (actor.health <= 0 || distance > 12 || !MapExplored(actor.position) ||
            !map.ClearLine(player, actor.position))
            continue;
        bool clear = true;
        for (float t = .5f; t < distance; t += .5f)
        {
            Point sample = {player.x + (actor.position.x - player.x) * t / distance,
                player.y + (actor.position.y - player.y) * t / distance};
            int cell = map.Index(sample);
            if (cell >= 0 && map.At(cell) == LevelMap::Tile::Tree)
            {
                clear = false;
                break;
            }
        }
        if (clear)
        {
            Point p = position(actor.position);
            r.Ellipse(p.x, p.y, 2, 2, {.88f, .34f, .23f}, 6);
        }
    }
    for (size_t i = 0; i < bearCaves.size(); ++i)
    {
        const auto& cave = bearCaves[i];
        if (cave.placed && cave.discovered)
            CaveMapMarker(
                r, position(cave.position), cave.cleared, cave.claimed, true, static_cast<int>(i) + 1);
    }
    for (size_t i = 0; i < map.Villages().size(); ++i)
    {
        const auto& village = map.Villages()[i];
        if (MapExplored(village.center))
        {
            Point p = position(village.center);
            r.Rect(p.x - 3, p.y - 3, 6, 6, village.ruined ? Color(.6f, .5f, .4f) : Gold);
            r.Text(p.x + 4, p.y - 4, std::to_string(i + 1), Cream, .9f);
        }
    }
    for (int village : {1, 3, 4})
    {
        if (villageActivities[village].placed && progress.townStates[village] == 1 &&
            MapExplored(villageActivities[village].spawns[0]))
        {
            Point p = position(villageActivities[village].spawns[0]);
            r.Ellipse(p.x, p.y, 4, 4, {1.f, .6f, .2f}, 8);
            r.Text(p.x + 4, p.y - 10, "사냥", Gold, .8f);
        }
    }
    bool hideBypassGuide =
        routeChoice == 1 && (journeyStage == JourneyStage::Camp || journeyStage == JourneyStage::Arrival);
    if (!hideBypassGuide && (journeyStage == JourneyStage::Camp || journeyStage == JourneyStage::Arrival))
    {
        for (size_t i = 1; i < journeyRoute.size(); ++i)
        {
            if (MapExplored(journeyRoute[i - 1]) && MapExplored(journeyRoute[i]))
            {
                r.Line(position(journeyRoute[i - 1]), position(journeyRoute[i]), 1, Gold);
            }
        }
    }
    if (!hideBypassGuide && MapExplored(JourneyTarget()))
    {
        Point target = position(JourneyTarget());
        r.Ellipse(target.x, target.y, 5, 5, {1, .85f, .3f}, 8);
        r.Text(target.x + 5, target.y - 10, "목표", Gold, .9f);
    }
    for (int i = 0; i < 3; ++i)
    {
        if (landmarks[i].placed && (progress.discoveredLandmarks & (1u << i)) != 0)
        {
            Point p = position(landmarks[i].position);
            r.Rect(p.x - 2, p.y - 2, 4, 4, {.65f, .85f, 1});
            const char* labels[] = {"탑", "쉼터", "고목"};
            r.Text(p.x + 3, p.y, labels[i], Cream, .8f);
        }
    }
    Point hero = position(player);
    r.Ellipse(hero.x, hero.y, 3, 3, Cream, 8);
    r.Text(1054, 207, "발견 장소·굴 / 근처 적·동물", Cream, .9f);
}

void LevelOne::DrawHud(Renderer& r)
{
    if (bearCave.inside)
    {
        DrawBearCaveHud(r);
        return;
    }
    int region = map.VillageAt(player);
    const char* wildRegions[] = {"불씨 숲길", "그을린 고향 숲", "교역 초원", "갈림길 황야", "계곡 돌길"};
    r.Text(
        40, 700, region < 0 ? wildRegions[map.RegionAt(player)] : map.Villages()[region].name, Cream, 1.4f);
    r.Rect(24, 24, 700, 150, Ink);
    r.Text(44, 32, "첫 레벨 · 불씨를 따라가는 여정", Gold, 2.2f);
    r.Text(44, 73, JourneyObjective(), Cream, 1.25f);
    r.Text(44,
        110,
        "레벨 " + std::to_string(progress.Level()) + "    생명력 " + std::to_string(health) + " / " +
            std::to_string(progress.MaxHealth()),
        Cream,
        1.35f);
    Bar(r, 44, 142, 290, 8, static_cast<float>(health) / progress.MaxHealth(), {.72f, .24f, .18f});
    Bar(r,
        354,
        142,
        345,
        8,
        progress.Level() == 50 ? 1.f
                               : static_cast<float>(progress.ExperienceInLevel()) / progress.NextExperience(),
        {.46f, .62f, .28f});
    r.Text(355,
        110,
        progress.Level() == 50 ? "최고 레벨"
                               : "경험치 " + std::to_string(progress.ExperienceInLevel()) + " / " +
                                     std::to_string(progress.NextExperience()),
        Cream,
        1.3f);

    if (showMap)
    {
        DrawMap(r);
    }

    r.Rect(24, 750, 1232, 34, Ink);
    r.Text(40,
        754,
        "WASD 이동   클릭/Space 공격   1 검 / 2 창   V 회피   E 상호작용   J 여정   M 전체 지도   I 가방   C 능력치   F 회복",
        Cream,
        1.25f);
    r.Text(40,
        705,
        std::string(progress.WeaponName()) + "  공격 " + std::to_string(progress.Attack()) + "  방어 " +
            std::to_string(progress.Defense()) + "  약초 " + std::to_string(progress.herbs) +
            "  성장 포인트 " + std::to_string(progress.AvailablePoints()),
        Cream,
        1.4f);

    if (noticeTimer > 0)
    {
        r.Rect(110, 185, 1060, 46, Ink);
        r.Text(128, 193, notice, Gold, 1.35f, 1020);
    }

    r.Text(
        760, 244, dodgeCooldown > 0 ? "V 회피 대기" : "V 회피 가능", dodgeCooldown > 0 ? Cream : Gold, 1.1f);
    if (caravan.stage == CaravanStage::Blocked && Distance(player, caravan.site) < 22 && caravan.discovered)
    {
        int remaining = 0;
        for (int index : caravan.wolves)
        {
            remaining += enemies[index].dead ? 0 : 1;
        }
        r.Text(40,
            278,
            "길가의 짐수레 · 늑대 " + std::to_string(remaining) +
                "마리 / V로 돌진 회피 · 빈틈에 공격 · 위험하면 물러나기",
            Gold,
            1.1f);
    }
    if (region >= 0)
    {
        r.Text(760, 278, VillageTitle(region), Gold, 1.1f);
    }
    for (int village : {1, 3, 4})
    {
        if (villageActivities[village].placed && progress.townStates[village] == 1 &&
            Distance(player, villageActivities[village].spawns[0]) < 24)
        {
            r.Text(40, 338, VillageTitle(village) + " · " + VillageQuestStatus(village), Gold, 1.1f);
        }
    }
    DrawJourney(r);
    DrawNorthwestHud(r);
    if (playerVillageCargo >= 0)
    {
        const auto& link = villageLinks[playerVillageCargo];
        if (link.receiver >= 0)
            r.Text(40,
                710,
                "직접 운반 중 · 수령인: " + npcs[link.receiver].name + " · 가까이서 E로 전달",
                Gold,
                1.f);
    }

    bool nearLoot = false;

    for (const Loot& item : loot)
    {
        nearLoot =
            nearLoot || (Distance(player, item.position) <= 1.6f && map.ClearLine(player, item.position));
    }

    bool nearWeapon = warriorCamp.placed && progress.warriorCampCleared && !progress.ownsSpear &&
                      Distance(player, warriorCamp.site) <= 2.4f && map.ClearLine(player, warriorCamp.site);
    if (nearWeapon && panel == Panel::None && health > 0)
    {
        r.Rect(440, 644, 400, 40, Ink);
        r.Text(460, 650, "[E] 남겨진 양손창 획득", Gold, 1.5f);
    }
    if (warriorCamp.discovered && warriorCamp.health > 0 && Distance(player, warriorCamp.site) < 16)
    {
        r.Text(40, 307, "전사 야영지 · 정면 방패를 피해 측면이나 공격 후 빈틈 노리기", Gold, 1.1f);
    }
    int nearLandmark = NearbyLandmark();
    if (nearLandmark >= 0 && panel == Panel::None && health > 0)
    {
        const char* prompt = nearLandmark == 0   ? (lookoutDirection != 0     ? "이동 중..."
                                                       : lookoutElevation > 0 ? "[E] 밧줄 지름길로 내려가기"
                                                                              : "[E] 감시탑 사다리 오르기")
                             : nearLandmark == 1 ? "[E] 휴식 · 부활 거점으로 지정"
                                                 : "[E] 고목 주변 약초 채집";
        r.Rect(390, 644, 500, 40, Ink);
        r.Text(410, 650, prompt, Gold, 1.4f);
    }
    int nearFacility = NearbyVillageFacility();
    if (nearLandmark < 0 && !nearWeapon && nearFacility >= 0 && panel == Panel::None && health > 0)
    {
        r.Rect(390, 644, 500, 40, Ink);
        r.Text(410, 650, "[E] " + VillageTitle(nearFacility), Gold, 1.4f);
    }
    int nearNpc = NearestNpc();
    if (nearLandmark < 0 && nearFacility < 0 && !nearWeapon && panel == Panel::None && health > 0 &&
        NearbyStorySite() < 0 && (nearLoot || nearNpc >= 0 || Distance(player, map.Camp()) < 2))
    {
        std::string prompt = nearLoot       ? "[E] 아이템 획득"
                             : nearNpc >= 0 ? "[E] " + std::string(npcs[nearNpc].name) + " 상호작용"
                                           : "[E] 캠프에서 회복";
        float width = r.TextWidth(prompt, 1.6f) + 32;
        r.Rect(640 - width * .5f, 650, width, 40, Ink);
        r.Text(656 - width * .5f, 655, prompt, Gold, 1.6f);
    }

    for (const Popup& popup : popups)
    {
        Point p = Project(popup.position, 55 + (1.3f - popup.life) * 26);
        Color color = popup.color;
        color.a = std::min(1.f, popup.life * 2);
        r.Text(p.x - r.TextWidth(popup.text, 1.3f) * .5f, p.y, popup.text, color, 1.3f);
    }

    if (saveFailed)
    {
        r.Text(44, 673, "진행 저장 실패: 실행 폴더의 쓰기 권한을 확인하세요.", {1, .43f, .26f}, 1.3f);
    }
}

void LevelOne::DrawPanels(Renderer& r)
{
    if (panel == Panel::None && health > 0)
    {
        return;
    }

    if (panel == Panel::WorldMap)
    {
        DrawWorldMap(r);
        return;
    }

    if (panel == Panel::VillageLinks)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(90, 90, 1100, 630, Ink);
        r.Text(120, 110, "다섯 마을을 잇는 약속", Gold, 1.8f);
        r.Text(120, 170, VillageLinkDescription(), Cream, 1.05f, 1020);
        r.Text(120, 440, "1 직접 들은 경위를 J에 기록 · 모든 회신을 도왔다면 보상 확인", Gold, 1.05f);
        r.Text(120, 480, "2 이 전령의 운반에 동행 약속 · 실제 20칸 이상 함께 걷기", Cream, 1.05f);
        r.Text(120, 520, "3 운반 중인 짐을 직접 넘겨받아 대신 전달 · 한 번에 한 운송", Cream, 1.05f);
        r.Text(120, 560, "직접 운반: 수령인에게 E로 전달한 뒤 발신자에게 E로 회신", Cream, 1.05f);
        r.Text(
            120, 600, "E 또는 Esc 닫기 · 수령 전에는 물자나 다른 마을의 진행이 바뀌지 않습니다.", Cream, 1.f);
        if (noticeTimer > 0)
            r.Text(120, 650, notice, Gold, 1.f, 1020);
        return;
    }

    if (panel == Panel::ValleyStory)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(90, 70, 1100, 670, Ink);
        r.Text(120, 90, "같은 물을 나누는 약속 · 첫 불의 계곡 주민 마을", Gold, 1.7f);
        r.Text(120, 145, ValleyStoryDescription(), Cream, 1.0f, 1020);
        r.Text(120, 445, "에론에게 직접 부탁: 1 공동 물길 먼저 / 2 피난민 쉼터 먼저", Gold, 1.1f);
        r.Text(120, 480, "3 에론에게 고철 2개 지원 · 보수 자재 확보", Cream, 1.1f);
        r.Text(120, 515, "4 미나에게 약초 1개 사용 · 생명력 회복", Cream, 1.1f);
        r.Text(120, 550, "5 미나의 밭일 돕기 약속 · 실제 작업 중 가까이서 10초 함께 있기", Cream, 1.05f);
        r.Text(120, 585, "6 J에 사정 기록 / 보수·상환·이웃 인정을 도왔다면 보상 확인", Cream, 1.05f);
        r.Text(120, 620, "E 또는 Esc 닫기 · 빌린 씨앗과 수확물은 실제로 나누고 돌려줍니다.", Cream, 1.f);
        if (noticeTimer > 0)
            r.Text(120, 670, notice, Gold, 1.f, 1020);
        return;
    }

    if (panel == Panel::SettlementStory)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(90, 70, 1100, 670, Ink);
        r.Text(120, 90, "돌아올 사람의 자리 · 갈림길 정착지", Gold, 1.8f);
        r.Text(120, 145, SettlementStoryDescription(), Cream, 1.05f, 1020);
        r.Text(120, 445, "에덴에게 직접 부탁: 1 부상자 응급 처치 먼저 / 2 늑대 길 정리 먼저", Gold, 1.05f);
        r.Text(120, 480, "3 시아에게 약초 1개 사용 · 회복 후에도 실제 귀환 필요", Cream, 1.1f);
        r.Text(120, 515, "4 코단에게 가죽 2개 지원 · 생환과 별도로 경계 보수 가능", Cream, 1.1f);
        r.Text(120, 550, "5 시아의 귀환 동행 약속 · 실제로 15칸 이상 함께 걷기", Cream, 1.1f);
        r.Text(120, 585, "6 J에 사정 기록 / 귀환·보수·소식 전달을 도왔다면 보상 확인", Cream, 1.05f);
        r.Text(120, 620, "E 또는 Esc 닫기 · 가까운 늑대와 동행자 유무가 귀환에 영향을 줍니다.", Cream, 1.f);
        if (noticeTimer > 0)
            r.Text(120, 670, notice, Gold, 1.f, 1020);
        return;
    }

    if (panel == Panel::MarketStory)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(90, 70, 1100, 670, Ink);
        r.Text(120, 90, "멈춘 대장간의 두 주문 · 길목 교역마을", Gold, 1.8f);
        r.Text(120, 145, MarketStoryDescription(), Cream, 1.0f, 1020);
        r.Text(120, 445, "리바에게 직접 부탁: 1 캠프 치료소 먼저 / 2 길목 경비 먼저", Gold, 1.1f);
        r.Text(120, 480, "3 리바에게 고철 2개 지원 · 대장간 금속 재료 확보", Cream, 1.1f);
        r.Text(120, 515, "4 리바에게 가죽 2개 지원 · 제작 재료 확보", Cream, 1.1f);
        r.Text(120, 550, "5 네도와 운송 동행 약속 · 짐을 든 동안 실제 동행 필요", Cream, 1.1f);
        r.Text(120, 585, "6 J에 사정 기록 / 두 납품을 도왔다면 보상 확인", Cream, 1.1f);
        r.Text(120, 620, "E 또는 Esc 닫기 · 이미 맡긴 주문의 재료와 운송은 취소되지 않습니다.", Cream, 1.f);
        if (noticeTimer > 0)
            r.Text(120, 670, notice, Gold, 1.f, 1020);
        return;
    }

    if (panel == Panel::CampStory)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(90, 70, 1100, 670, Ink);
        r.Text(120, 90, "한 솥의 몫 · 불씨 피난민 캠프", Gold, 1.8f);
        r.Text(120, 145, CampStoryDescription(), Cream, 1.05f, 1020);
        r.Text(120, 445, "로엔에게 직접 부탁: 1 유나 치료 우선 / 2 다무 회복과 출발 우선", Gold, 1.05f);
        r.Text(120, 480, "3 이샤에게 약초 2개 지원 · 식량은 별도로 필요", Cream, 1.1f);
        r.Text(120, 515, "4 로엔에게 가죽 2개 지원 → 공동 식량 2몫", Cream, 1.1f);
        r.Text(120, 550, "5 다무와 동행 약속 · 실제 동행해야 도움으로 인정", Cream, 1.1f);
        r.Text(120, 585, "6 J에 사정 기록 / 사냥 귀환·치료소 운반을 도왔다면 보상 확인", Cream, 1.05f);
        r.Text(120, 620, "E 또는 Esc 닫기 · 대화를 닫으면 캠프 사람들이 계속 행동합니다.", Cream, 1.f);
        if (noticeTimer > 0)
            r.Text(120, 670, notice, Gold, 1.f, 1020);
        return;
    }

    if (panel == Panel::LakeSurvivor)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(90, 70, 1100, 670, Ink);
        r.Text(120, 90, "호숫가에서 돌아온 사람", Gold, 1.8f);
        r.Text(120, 150, LakeSurvivorDescription(), Cream, 1.05f, 1020);
        r.Text(120, 570, "1 세라에게 약초 1개 직접 전달 · 치료 전, 세라 3m 이내", Cream, 1.05f);
        r.Text(120, 620, "E 또는 Esc 닫기 · 대화 중에는 치료와 생활 시간이 멈춥니다.", Cream, 1.f);
        if (noticeTimer > 0)
            r.Text(120, 670, notice, Gold, 1.f, 1020);
        return;
    }
    if (panel == Panel::Hometown)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(90, 70, 1100, 670, Ink);
        r.Text(120, 90, "남은 사람들의 저녁 · 고향 재건 마을", Gold, 1.8f);
        r.Text(120, 145, HometownDescription(), Cream, 1.05f, 1020);
        r.Text(120, 445, "세라에게 직접 부탁: 1 보리 먼저 치료 / 2 무크 먼저 치료", Gold, 1.1f);
        r.Text(120, 480, "3 세라에게 약초 2개 지원 · 부상자 치료에 사용", Cream, 1.1f);
        r.Text(120, 515, "4 무크에게 고철 2개 지원 · 자재 선별 시간 단축", Cream, 1.1f);
        r.Text(120, 550, "5 무크와 가죽 2개를 공동 식량으로 교환", Cream, 1.1f);
        r.Text(120, 585, "6 J에 사정 기록 / 도움을 주고 두 일이 끝났다면 공동 저녁 함께하기", Cream, 1.05f);
        r.Text(120, 620, "E 또는 Esc 닫기 · 대화를 닫으면 주민들이 계속 행동합니다.", Cream, 1.f);
        if (noticeTimer > 0)
        {
            r.Text(120, 670, notice, Gold, 1.f, 1020);
        }
        return;
    }

    if (panel == Panel::NpcPlan && selectedStoryActor >= 0 && selectedStoryActor < 3)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(100, 160, 1080, 540, Ink);
        r.Text(130, 180, "이 사람의 사정과 약속", Gold, 2.f);
        r.Text(130, 240, NpcStoryDescription(selectedStoryActor), Cream, 1.3f, 1000);
        r.Text(130,
            435,
            selectedStoryActor == 2 ? "1 통행과 식량 이야기 듣기" : "1 보급 행렬 호위를 약속하기",
            Gold,
            1.3f);
        r.Text(130, 475, "2 약초 2개를 나누기 · 상대 물자 +2 / 회복 / 신뢰 +15", Cream, 1.2f);
        r.Text(130, 510, "3 지금 들은 계획을 J에 기록 · E 또는 Esc 닫기", Cream, 1.2f);
        if (selectedStoryActor == 0)
        {
            r.Text(130, 540, "4 거래 · 가죽 2개 → 약초 1개 (운송 물자는 제외)", Cream, 1.2f);
        }
        if (noticeTimer > 0)
        {
            r.Text(130, 585, notice, Gold, 1.1f, 1000);
        }
        if (supplyStory.broken)
        {
            r.Text(130,
                655,
                "행렬에서 지키지 못한 약속이나 공격의 기록이 남아 있습니다.",
                {.94f, .65f, .45f},
                1.1f);
        }
        return;
    }

    if (panel == Panel::Village && selectedVillage >= 0 && selectedVillage < 5)
    {
        int village = selectedVillage;
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(100, 160, 1080, 540, Ink);
        r.Text(130, 180, VillageTitle(village), Gold, 2.1f);
        r.Text(130, 226, map.Villages()[village].name, Cream, 1.3f);
        r.Text(130, 270, VillageDescription(village), Cream, 1.3f, 1000);
        r.Text(130, 350, VillageQuestStatus(village), Gold, 1.3f, 1000);
        r.Text(130,
            410,
            progress.townStates[village] == 0   ? "1 의뢰 시작 / 제작 의뢰 받기"
            : progress.townStates[village] == 3 ? "1 완료한 의뢰 확인"
                                                : "1 조건 확인 / 재료 제출 / 보상 받기",
            Cream,
            1.4f);
        const char* service = village == 0   ? "2 공동 보급 1개 또는 약초 1개로 완전 회복"
                              : village == 2 ? "2 가죽 1개 → 약초 1개"
                              : village == 3 ? "2 가죽 3개 → 고철 1개"
                                             : "2 다른 마을 특산품 안내";
        r.Text(130, 455, service, Cream, 1.4f);
        r.Text(130,
            500,
            "고철 " + std::to_string(progress.salvage) + " · 가죽 " + std::to_string(progress.hides) +
                " · 약초 " + std::to_string(progress.herbs) + " · 약초 회복량 " +
                std::to_string(progress.HerbHealing()),
            Cream,
            1.3f);
        if (village == 0)
        {
            r.Text(130,
                605,
                "캠프 공동 보급 " + std::to_string(supplyStory.campStock) +
                    "개 · 마로의 행렬이 도착하면 늘어납니다.",
                Cream,
                1.1f);
        }
        if (noticeTimer > 0)
        {
            r.Text(130, 550, notice, Gold, 1.1f, 1000);
        }
        r.Text(130,
            650,
            PlayerProgress::PersistenceEnabled
                ? "E 또는 Esc 닫기 · 전용 보상과 의뢰 진행은 저장됩니다."
                : "E 또는 Esc 닫기 · 개발 중에는 게임을 다시 켜면 진행이 초기화됩니다.",
            Cream,
            1.2f);
        return;
    }

    if (panel == Panel::Checkpoint)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(120, 190, 1040, 470, Ink);
        r.Text(150, 210, "잔병의 길목 · 통행 조건", Gold, 2.f);
        r.Text(150, 270,
            "잔병: 식량이 떨어졌다. 이 길을 쓰려면 먹을 것을 구할 몫을 내라.\n"
            "1  가죽 3개를 교환물로 지불 (보유 " + std::to_string(progress.hides) + ")\n"
            "2  약초 2개로 부상자 지원을 제안 (보유 " + std::to_string(progress.herbs) + ")\n"
            "3  마로·아델에게 직접 받은 소개로 협상 (" +
                std::string(checkpoint.introduction ? "소개 보유" : "소개 없음") + ")\n"
            "4  요구를 거절하고 전투\n\n"
            "신뢰 8 이상인 마로 또는 아델에게 직접 소개를 받을 수 있다.\n"
            "협상하지 않고 닫은 뒤 주변 지형으로 우회해도 된다.", Cream, 1.25f, 970);
        r.Text(150, 600, noticeTimer > 0 ? notice : "비용은 선택 성공 시 한 번만 지불한다.", Gold, 1.1f, 970);
        r.Text(150, 630, "E 또는 Esc 닫기", Gold, 1.2f);
        return;
    }
    if (panel == Panel::Story || panel == Panel::Journal)
    {
        r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .85f});
        r.Rect(120, 190, 1040, 470, Ink);
        r.Text(150, 210, panel == Panel::Story ? storyTitle : "불씨를 따라 · 여정 기록", Gold, 2.f);
        if (panel == Panel::Story)
        {
            r.Text(150,
                270,
                storyText,
                Cream,
                surveyReportPanel ? 1.1f
                : choosingCouncil ? 1.15f
                : npcRelationshipPanel ? 1.05f
                                       : 1.45f,
                970);
            r.Text(150,
                620,
                choosingCouncil ? "1 / 2 먼저 조사할 곳 선택 · Esc 보류"
                : choosingRoute ? "1 / 2 경로 선택 · Esc 닫기"
                                : "E 또는 Esc 닫기",
                Gold,
                1.3f);
        }
        else
        {
            r.Text(150, 258, JourneyObjective(), Gold, 1.35f, 970);
            std::string fact =
                journeyStage == JourneyStage::JourneyComplete
                    ? "메인 여정의 결말을 유지하며 정착 후 생활과 직접 확인한 후일담을 선택해 살핀다."
                : journeyStage >= JourneyStage::TemporaryStayReady
                    ? "실제로 도착한 사람들의 답과 현지 생활 약속을 남기고, 새 화덕의 불로 여정을 마무리한다."
                : journeyStage >= JourneyStage::SettlementPlanReady
                    ? "참가 답변과 현지 임시 수용을 확인한 사람만 이동한다. 도착과 영구 정착은 구분한다."
                : journeyStage >= JourneyStage::DepartureReady
                    ? "본대 의견과 현지 조건을 대조한다. 협의안·개인 의견·전원 동의는 서로 구분한다."
                : journeyStage == JourneyStage::JourneyPreparation
                    ? "두 후보지의 가능성과 부담을 보고했다. 본대의 출발 준비와 최종 협의는 남아 있다."
                : journeyStage == JourneyStage::SurveyReturn
                    ? "두 후보지의 비교 자료를 모았다. 본대에 실제로 돌아가 보고해야 한다."
                : journeyStage == JourneyStage::SettlementSurvey
                    ? "계곡과 대안 터전의 현장을 살핀다. 조사 순서는 자유이며 주민의 동의와는 구분한다."
                : journeyStage >= JourneyStage::CaravanReunion
                    ? "본대 합류: 스스로 피난해 온 경위·다른 정착 의견·다시 이동할 조건을 알아보는 중이다."
                : journeyStage == JourneyStage::PassageReady
                    ? "확인한 사실: 정착지행 길목의 통행을 확보했다. 본대와의 합류는 아직이다."
                : journeyStage == JourneyStage::RouteLead
                    ? "대조 결과: 본대는 갈림길 정착지 외곽 대기터로 향했다. 현재 안전은 미확인."
                : journeyStage >= JourneyStage::MarketTrail
                    ? "확인한 사실: 본대는 물자와 길 소식을 구하려 교역마을로 먼저 떠났다."
                : journeyStage == JourneyStage::Reunited
                    ? "확인한 사실: 캠프에서 부족 일부의 생존을 확인했다. 모두와 재회한 것은 아니다."
                    : "확인한 사실: 고향의 흔적과 증언을 통해 떠난 사람들의 행방을 찾고 있다.";
            if (journeyStage == JourneyStage::JourneyComplete)
            {
                fact += "\n선택형 생활: 식사 " + std::string((settledLife.seen & 1u) ? "확인" : "미확인") +
                    " / 수선 " + ((settledLife.seen & 2u) ? "확인" : "미확인") +
                    " / 개인 짐 " + ((settledLife.seen & 4u) ? "확인" : "미확인") +
                    " / 전언 " + ((settledLife.seen & 8u) ? "확인" : "미확인");
                fact += settledLife.completed ? "\n후일담 정리 완료 · 기존 결말과 개인의 답변은 유지" :
                    "\n후일담은 선택 사항 · 추모는 실제 사망 확인이 있을 때만 표시";
            }
            else if (journeyStage >= JourneyStage::TemporaryStayReady)
            {
                int settled = 0, waiting = 0;
                for (int actor = 0; actor < 8; ++actor)
                {
                    if (ConvoyMember(actor) && communityScene.health[actor] > 0 && !communityScene.afraid[actor] &&
                        (settlementFinale.answered & (1u << actor)))
                    {
                        (settlementFinale.settlers & (1u << actor)) ? ++settled : ++waiting;
                    }
                }
                fact += "\n함께 살아볼 답변 " + std::to_string(settled) + "명 / 임시 체류 답변 " + std::to_string(waiting) + "명";
                fact += "\n불씨: " + std::string(settlementFinale.emberSource == 1 ? "고향 불씨 한 몫" :
                    settlementFinale.emberSource == 2 ? "보존 미확인 · 새 불 선택" : "전달 경위 미확인");
                fact += " · 화덕 " + std::string(settlementFinale.fire == 3 ? "안정" : "준비·작업 중");
            }
            else if (journeyStage >= JourneyStage::SettlementPlanReady)
            {
                int joining = 0, answered = 0;
                for (int actor = 0; actor < 8; ++actor)
                {
                    joining += (convoyJourney.participants >> actor) & 1u;
                    answered += (convoyJourney.answered >> actor) & 1u;
                }
                fact += "\n참가 답변 " + std::to_string(answered) + "/8 · 참가 " + std::to_string(joining) + "명";
                fact += "\n현지 수용: " + std::string(ConvoyHostValid() ? "현재 명단 확인함" : "현재 상태 대면 확인 필요");
                if (journeyStage == JourneyStage::ConvoyRest)
                {
                    fact += " · 휴식 " + std::to_string(static_cast<int>(convoyJourney.restAge)) + "초";
                }
            }
            else if (journeyStage >= JourneyStage::DepartureReady)
            {
                int heard = 0, unknown = 0;
                for (int actor = 0; actor < 8; ++actor)
                {
                    bool available = communityScene.health[actor] > 0 && !communityScene.afraid[actor];
                    heard += available && (settlementCouncil.heard & (1u << actor)) ? 1 : 0;
                    unknown += !available ? 1 : 0;
                }
                fact += "\n현재 대화 가능자 중 직접 확인 " + std::to_string(heard) +
                    "명 / 부재·경계로 현재 의견 미확인 " + std::to_string(unknown) + "명";
                fact += "\n협의 후보: " + std::string(settlementCouncil.candidate == 1 ? "계곡" :
                    settlementCouncil.candidate == 2 ? "갈림길" : "미선택");
                fact += journeyStage != JourneyStage::SettlementPlanReady ? " · 조건 대조 후 본대에 보고" :
                    settlementCouncil.reportedDirect ? " · 생활 담당자에게 보고" : " · 공동 기록에 보고";
            }
            else if (journeyStage >= JourneyStage::JourneyPreparation)
            {
                fact += "\n보급 " + std::string((departurePreparation.ready & 1u) ? "준비" : "미준비") +
                    " / 치료 도구 " + ((departurePreparation.ready & 2u) ? "준비" : "미준비") +
                    " / 짐 " + ((departurePreparation.ready & 4u) ? "준비" : "미준비");
                int valley = 0, alternative = 0;
                for (int stop = 0; stop < 3; ++stop)
                {
                    valley += (departurePreparation.routeChecked >> stop) & 1u;
                    alternative += (departurePreparation.routeChecked >> (stop + 3)) & 1u;
                }
                fact += "\n접근로 점검: 계곡 " + std::to_string(valley) + "/3 · 갈림길 " +
                    std::to_string(alternative) + "/3 · 당시 관찰";
                if (journeyStage == JourneyStage::DepartureReady)
                {
                    fact += !departurePreparation.reportKnown ? "\n이전 준비 완료 기록 · 보고 경위 미확인" :
                        departurePreparation.reportedDirect ? "\n준비 결과 직접 보고 · 본대는 아직 대기 중" :
                        "\n공동 기록에 준비 결과 남김 · 전원 동의는 미확인";
                }
            }
            else if (journeyStage >= JourneyStage::SettlementSurvey)
            {
                for (int region = 0; region < 2; ++region)
                {
                    auto status = [&](unsigned bit)
                    {
                        return (settlementSurvey.observed[region] & bit) ? "확인" : "미확인";
                    };
                    fact += std::string(region == 0 ? "\n계곡: 물 " : "\n대안: 물 ") + status(1) +
                            " / 밭 " + status(2) + " / 거주 " + status(4) + " / 이용 조건 " + status(8);
                }
                if (journeyStage == JourneyStage::JourneyPreparation)
                {
                    fact += !settlementSurvey.reportKnown ? "\n이전 보고 완료 기록 · 전달 경위는 다시 대조 가능"
                            : settlementSurvey.reportedDirect ? "\n보고 경로: 생활 담당자에게 직접 전달"
                                                               : "\n보고 경로: 공동 기록에 남김 · 전원 열람은 미확인";
                }
            }
            else if (journeyStage >= JourneyStage::CaravanReunion)
            {
                fact += "\n본대 이야기: 여정 " +
                        std::string((communityScene.heardStories & 1u) ? "확인" : "미확인") +
                        " / 정착 의견 " + ((communityScene.heardStories & 2u) ? "확인" : "미확인") +
                        " / 이동 조건 " + ((communityScene.heardStories & 4u) ? "확인" : "미확인");
                auto sourceLabel = [&](unsigned actor)
                {
                    return !(communityScene.heardStories & (1u << actor)) ? "미확인"
                           : communityScene.storySources[actor].find("직접 증언") != std::string::npos
                               ? "대면"
                               : "기록";
                };
                fact += "\n출처: 여정 " + std::string(sourceLabel(0)) + " / 정착 의견 " + sourceLabel(1) +
                        " / 이동 조건 " + sourceLabel(2);
            }
            else if (journeyStage == JourneyStage::PassageReady)
            {
                fact += "\n길목 해결: " + std::string(checkpoint.resolution == 5   ? "주변 지형 우회"
                                                      : checkpoint.resolution == 4 ? "잔병 전투 제압"
                                                                                   : "통행 조건 합의");
            }
            else if (journeyStage == JourneyStage::RouteLead)
            {
                fact += "\n운송자의 전언: 옛길의 잔병들이 통행 대가로 식량을 요구한다. 현장 확인이 필요하다.";
            }
            else if (marketRecordRead || marketEvidence)
            {
                fact += "\n조사: 방문 장부 " + std::string(marketRecordRead ? "확인" : "미확인") +
                        " / 거래 내역 " + ((marketEvidence & 1u) ? "확인" : "미확인") + " / 출입·위험 제보 " +
                        ((marketEvidence & 2u) ? "확인" : "미확인");
            }
            r.Text(150, 300, fact, Cream, 1.05f, 970);
            float y = 380;
            size_t first = journal.size() > 5 ? journal.size() - 5 : 0;
            for (size_t i = first; i < journal.size(); ++i)
            {
                r.Text(150, y, journal[i], Cream, 1.15f, 970);
                y += 40;
            }
            r.Text(150,
                620,
                routeChoice == 1 &&
                        (journeyStage == JourneyStage::Camp || journeyStage == JourneyStage::Arrival)
                    ? "J 또는 Esc 닫기 · 우회로는 현장의 흔적을 따라 자유롭게 탐험하세요."
                    : "J 또는 Esc 닫기 · 금빛 지도 표식이 현재 목적지입니다.",
                Gold,
                1.2f);
            DrawNorthwestJournal(r);
        }
        return;
    }

    r.Rect(0, 0, 1280, 800, {.025f, .045f, .045f, .74f});
    r.Rect(270, 218, 740, 380, Ink);
    r.Rect(270, 218, 740, 3, Gold);

    if (panel == Panel::Pause)
    {
        r.Text(310, 247, "잠시 쉬어가기", Gold, 2.5f);
        r.Text(
            310, 314, "Esc 계속하기\nN 여정 다시 시작 · 같은 지형 / 성장·아이템 유지\nQ 종료", Cream, 1.8f);
    }
    else if (health <= 0)
    {
        r.Text(310, 247, "쓰러졌습니다", Gold, 2.5f);
        r.Text(310,
            320,
            "경험치와 아이템은 잃지 않습니다.\nR 거점으로 돌아가기\nEsc 일시정지 / 종료",
            Cream,
            1.8f);
    }
    else if (panel == Panel::Stats)
    {
        r.Text(310, 240, "능력치 · 레벨 " + std::to_string(progress.Level()), Gold, 2.2f);
        r.Text(310,
            285,
            "남은 포인트 " + std::to_string(progress.AvailablePoints()) + "    누적 경험치 " +
                std::to_string(progress.totalExperience),
            Cream,
            1.6f);
        r.Text(310,
            337,
            "1 힘 +1  → 공격력 +2     현재 배분 " + std::to_string(progress.strength) +
                "\n2 체력 +1 → 최대 생명력 +10     현재 배분 " + std::to_string(progress.vitality) +
                "\n3 방어 +1 → 방어력 +1     현재 배분 " + std::to_string(progress.toughness),
            Cream,
            1.65f);
        r.Text(310,
            454,
            "현재 공격 " + std::to_string(progress.Attack()) + " / 방어 " +
                std::to_string(progress.Defense()) + " / 최대 생명력 " + std::to_string(progress.MaxHealth()),
            Gold,
            1.6f);
        r.Text(310,
            509,
            "레벨 상승마다 생명력 +20, 공격 +4, 방어 +1, 성장 포인트 +3\nC 또는 Esc 닫기",
            Cream,
            1.3f);
    }
    else if (panel == Panel::Inventory)
    {
        r.Text(310, 247, "여행 가방 · 장비", Gold, 2.2f);
        for (int slot = 0; slot < 2; ++slot)
        {
            float x = 310.f + slot * 330;
            bool equipped = static_cast<int>(progress.equippedWeapon) == slot;
            bool owned = progress.OwnsWeapon(static_cast<PlayerProgress::Weapon>(slot));
            r.Rect(x, 296, 300, 112, equipped ? Color(.25f, .25f, .15f) : Color(.10f, .14f, .13f));
            r.EquipmentIcon(slot, {x + 6, 310}, 80);
            r.Text(x + 92, 310, slot == 0 ? "1 한손검" : "2 양손창", equipped ? Gold : Cream, 1.5f);
            r.Text(x + 92, 343, slot == 0 ? "거리 2.2 · 넓은 베기" : "거리 3.5 · 좁은 찌르기", Cream, 1.1f);
            r.Text(x + 92,
                374,
                equipped ? "장착 중"
                : owned  ? "숫자 키로 장착"
                         : "미보유 · 야영지에서 획득",
                Gold,
                1.1f);
        }
        r.Text(310,
            428,
            "약초 " + std::to_string(progress.herbs) + "개 · F 회복 / 가죽 " +
                std::to_string(progress.hides) + "개 / 처치 " + std::to_string(progress.kills) + "회",
            Cream,
            1.3f);
        r.Text(310,
            480,
            "고철 " + std::to_string(progress.salvage) +
                "개 · 무기 강화: 교역마을\n1 / 2 장비 교체 · I 또는 Esc 닫기",
            Cream,
            1.3f);
    }
    else if (panel == Panel::Complete)
    {
        r.Text(310, 245, "첫 여정 완료", Gold, 2.6f);
        r.Text(310,
            310,
            "고향의 흔적을 따라 부족의 생존을 확인했습니다.\n현재 레벨 " + std::to_string(progress.Level()) +
                " · 누적 경험치 " + std::to_string(progress.totalExperience) +
                "\n\nEsc 계속 사냥하기\nN 같은 월드에서 다시 시작    Q 종료",
            Cream,
            1.65f);
    }
    else
    {
        r.Text(310, 247, "여정 안내", Gold, 2.5f);
        r.Text(310,
            304,
            "WASD 이동 · 마우스 왼쪽 클릭 방향으로 무기 공격\nSpace 바라보는 방향으로 연속 공격 · V 이동 방향으로 회피\nE 전리품 획득 / 캠프 회복 · F 약초 사용\n1 검 / 2 창 교체 · C 능력치 · I 가방과 장비\nTab 미니맵 · M 전체 지도 · P 후처리 · Esc 일시정지\n\nJ 여정 기록 · 금빛 표식에서 E 조사 · 전령의 짐에서 1/2 경로 선택\nH 또는 Esc 닫기",
            Cream,
            1.5f);
    }
}

void LevelOne::Render(Renderer& r)
{
    r.Begin(clock, effects);
    if (panel == Panel::WorldMap)
    {
        r.FinishWorld();
        DrawWorldMap(r);
        r.End();
        return;
    }
    DrawWorld(r);
    r.FinishWorld();
    DrawHud(r);
    DrawPanels(r);
    r.End();
}

void LevelOne::DrawJourney(Renderer& r)
{
    if (routeChoice == 1 && (journeyStage == JourneyStage::Camp || journeyStage == JourneyStage::Arrival))
    {
        r.Text(40, 244, "갈라지는 흔적을 따라 자유롭게 탐험 · J 여정 기록", Gold, 1.1f);
    }
    else
    {
        Point target = JourneyTarget();
        r.Text(40,
            244,
            "여정 표식까지 " + std::to_string(static_cast<int>(Distance(player, target))) + " · J 단서 기록",
            Gold,
            1.1f);
    }
    if (NearbyStorySite() >= 0 && panel == Panel::None && health > 0)
    {
        r.Rect(445, 644, 390, 40, Ink);
        r.Text(465, 650, "[E] 흔적 조사 / 여정 진행", Gold, 1.5f);
    }
}

void LevelOne::DrawWorldMap(Renderer& r)
{
    constexpr float left = 70, top = 106;
    const float scale = std::min(640.f / LevelMap::Width, 600.f / LevelMap::Height);
    auto position = [=](Point p)
    {
        return Point{
            left + (p.x + LevelMap::Width * .5f) * scale, top + (p.y + LevelMap::Height * .5f) * scale};
    };
    r.Rect(0, 0, 1280, 800, {.025f, .04f, .04f, .98f});
    r.Text(45, 25, "개발용 전체 월드 지도", Gold, 1.9f);
    r.Text(45, 66, "미발견 지역도 표시 · 지도에서 위쪽은 Y-, 오른쪽은 X+ · M 또는 Esc 닫기", Cream, 1.05f);
    r.Rect(left - 4, top - 4, LevelMap::Width * scale + 8, LevelMap::Height * scale + 8, Ink);
    const int sampleStep = std::max(2, static_cast<int>(std::ceil(2.f / scale)));
    for (int y = 0; y < LevelMap::Height; y += sampleStep)
        for (int x = 0; x < LevelMap::Width; x += sampleStep)
        {
            int cell = y * LevelMap::Width + x;
            auto ground = map.GroundAt(cell);
            Color color = ground == LevelMap::Tile::Water        ? Color(.16f, .39f, .47f)
                          : ground == LevelMap::Tile::Dirt       ? Color(.62f, .48f, .29f)
                          : map.At(cell) == LevelMap::Tile::Rock ? Color(.24f, .26f, .25f)
                          : map.At(cell) == LevelMap::Tile::Tree ? Color(.15f, .27f, .17f)
                                                                 : Color(.29f, .39f, .23f);
            r.Rect(left + x * scale, top + y * scale,
                scale * std::min(sampleStep, LevelMap::Width - x) + .1f,
                scale * std::min(sampleStep, LevelMap::Height - y) + .1f, color);
        }
    for (const auto& building : map.Buildings())
    {
        Point p = position(building.position);
        r.Rect(p.x - building.halfSize.x * scale,
            p.y - building.halfSize.y * scale,
            std::max(2.f, building.halfSize.x * scale * 2),
            std::max(2.f, building.halfSize.y * scale * 2),
            {.73f, .57f, .37f});
    }
    for (const auto& prop : map.DensityProps())
        if (prop.asset < 4)
        {
            Point p = position(prop.position);
            r.Rect(p.x - prop.halfSize.x * scale,
                p.y - prop.halfSize.y * scale,
                prop.halfSize.x * scale * 2,
                prop.halfSize.y * scale * 2,
                {.73f, .57f, .37f});
        }
    // 전체 지도는 배치를 공개하지만 발견·목격·회수 상태는 읽기만 함.
    for (const auto& path : northwestRegion.paths)
        for (size_t i = 1; i < path.size(); ++i)
            r.Line(position(path[i - 1]), position(path[i]), 1, {.35f, .55f, .58f});
    for (size_t i = 1; i < banditCamp.patrolPath.size(); ++i)
        r.Line(
            position(banditCamp.patrolPath[i - 1]), position(banditCamp.patrolPath[i]), 1, {.9f, .55f, .25f});
    for (size_t i = 1; i < banditCamp.bypass.size(); ++i)
        r.Line(position(banditCamp.bypass[i - 1]), position(banditCamp.bypass[i]), 1, {.5f, .85f, .6f});
    if (!banditCamp.bypass.empty())
    {
        Point p = position(banditCamp.bypass.front());
        r.Text(p.x - 10, p.y + 5, "숲 우회", {.5f, .85f, .6f}, .8f);
    }
    for (int site = 0; site < 3; ++site)
        DrawNorthwestMapMarker(r, position(northwestRegion.sites[site]), site, false);
    if (banditLeader.defeated && fortressRewards.placed && fortressRewards.chestReady &&
        !fortressRewards.claimed)
    {
        Point p = position(fortressRewards.chest);
        r.Rect(p.x - 3, p.y - 2, 6, 5, {.5f, .9f, .65f});
        r.Line({p.x - 3, p.y}, {p.x + 3, p.y}, 1, Ink);
        r.Text(p.x + 6, p.y - 17, "보관함", {.5f, .9f, .65f}, .75f);
    }
    for (const auto& enemy : enemies)
        if (!enemy.dead)
        {
            Point p = position(enemy.position);
            r.Ellipse(p.x, p.y, 1.8f, 1.8f, {.9f, .32f, .25f}, 6);
        }
    for (const auto& npc : npcs)
        if (npc.health > 0)
        {
            Point p = position(npc.position);
            r.Ellipse(p.x, p.y, 1.5f, 1.5f, {.35f, .72f, 1.f}, 6);
        }
    for (const auto& actor : banditCamp.actors)
        if (actor.health > 0)
        {
            Point p = position(actor.position);
            r.Ellipse(p.x, p.y, 1.8f, 1.8f, {.9f, .32f, .25f}, 6);
        }
    if (banditLeader.placed && banditLeader.actor.health > 0)
    {
        Point p = position(banditLeader.actor.position);
        r.Ellipse(p.x, p.y, 1.8f, 1.8f, {.9f, .32f, .25f}, 6);
    }
    const int order[] = {0, 1, 2, 3, 4};
    for (const auto& animal : wildlife)
    {
        if (animal.health <= 0)
            continue;
        Point p = position(animal.position);
        r.Ellipse(p.x, p.y, 1.8f, 1.8f, {.9f, .32f, .25f}, 6);
    }
    for (size_t i = 0; i < bearCaves.size(); ++i)
    {
        const auto& cave = bearCaves[i];
        if (cave.placed)
            CaveMapMarker(
                r, position(cave.position), cave.cleared, cave.claimed, false, static_cast<int>(i) + 1);
    }
    r.Text(760, 113, "마을과 탐험 지점", Gold, 1.4f);
    for (int i = 0; i < 5; ++i)
    {
        const auto& village = map.Villages()[order[i]];
        Point p = position(village.center);
        r.Ellipse(p.x, p.y, 5, 5, Gold, 10);
        r.Text(p.x + 7, p.y - 10, std::to_string(i + 1), Cream, 1.f);
        r.Text(760, 155.f + i * 35, std::to_string(i + 1) + " " + village.name, Cream, 1.1f, 470);
    }
    for (int i = 0; i < 3; ++i)
        if (landmarks[i].placed)
        {
            Point p = position(landmarks[i].position);
            r.Rect(p.x - 2.5f, p.y - 2.5f, 5, 5, {.76f, .62f, .95f});
        }
    Point hero = position(player);
    r.Ellipse(hero.x, hero.y, 8, 8, {.04f, .05f, .04f}, 14);
    r.Ellipse(hero.x, hero.y, 6, 6, Cream, 14);
    r.Ellipse(hero.x, hero.y, 3.5f, 3.5f, {1.f, .65f, .12f}, 12);
    Point direction = Normalize(aim);
    r.Line(hero, {hero.x + direction.x * 15, hero.y + direction.y * 15}, 3, Gold);
    r.Text(hero.x + 10, hero.y - 22, "현재 위치", Gold, 1.f);
    r.Text(760, 330, "북서 탐험 · 선택 지역", Gold, 1.15f);
    std::string northwestPlaces = std::string("초소 ") + (NorthwestKnown(0) ? "발견" : "미발견") +
                                  " / 야영지 " + (NorthwestKnown(1) ? "발견" : "미발견") + " / 산성 " +
                                  (NorthwestKnown(2) ? "발견" : "미발견");
    r.Text(760, 355, northwestPlaces, Cream, .95f, 470);
    r.Text(760, 380, NorthwestStatus(), Gold, 1.05f);
    r.Text(760, 405, NorthwestHint(), Cream, .95f, 470);
    r.Text(760, 457, "현재 위치", Gold, 1.2f);
    char coordinates[96];
    std::snprintf(coordinates,
        sizeof(coordinates),
        "X %.1f / Y %.1f",
        static_cast<double>(player.x),
        static_cast<double>(player.y));
    r.Text(760, 486, coordinates, Cream, 1.05f);
    int village = map.VillageAt(player);
    r.Text(760, 511, village >= 0 ? map.Villages()[village].name : "마을 바깥 탐험 지역", Cream, 1.f);
    r.Text(760,
        545,
        "붉은 점: 살아 있는 적·동물 / 파랑: NPC\n깃발: 초소 · 천막: 야영지 · 성벽: 산성\n산성: 회녹 미발견·금색 발견·초록 보관함 남음·체크 완료\n동굴: 주황 미처치·초록 보상 남음·회색 완료",
        Cream,
        .9f,
        470);
    r.Text(760, 635, "곰의 굴 " + std::to_string(bearCaves.size()) + "곳", Gold, 1.05f);
    for (size_t i = 0; i < bearCaves.size() && i < 4; ++i)
    {
        const auto& cave = bearCaves[i];
        std::snprintf(coordinates,
            sizeof(coordinates),
            "%d  X %.1f / Y %.1f",
            static_cast<int>(i) + 1,
            static_cast<double>(cave.position.x),
            static_cast<double>(cave.position.y));
        r.Text(760, 662.f + static_cast<float>(i) * 20, coordinates, Cream, .95f);
    }
    if (bearCaves.empty())
        r.Text(760, 665, "배치 가능한 위치 없음", Gold, 1.05f);
    r.Text(45,
        750,
        "개발용 전체 지도는 배치 공개 · 미니맵은 발견 장소만 표시 · 지도 열기로 발견·완료되지 않습니다.",
        Cream,
        1.f);
}
