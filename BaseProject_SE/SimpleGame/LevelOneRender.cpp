#include "stdafx.h"
#include "LevelOne.h"
#include "StoryTrailSettings.h"
#include "Ui.h"
#include "../Resource/Baked/AnimationLayout.h"
#include "../Resource/Baked/VillageDensityLayout.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
    const Color Ink = Ui::Style::Panel;
    const Color Cream = Ui::Style::Text;
    const Color Gold = Ui::Style::Accent;

    void Bar(Renderer& r, float x, float y, float width, float height, float fraction, Color color)
    {
        r.Rect(x, y, width, height, {.10f, .13f, .12f});
        r.Rect(x, y, width * std::max(0.f, std::min(1.f, fraction)), height, color);
    }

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

    struct NpcLabel
    {
        Point feet;
        std::string text;
        float distance;
        bool major;
    };

    std::vector<NpcLabel> npcLabels;
    std::vector<Ui::Bounds> labelBounds;
    auto groundProject = [&](Point p)
    {
        return Project(p, (map.GroundHeightAt(p) - map.WalkHeightAt(p)) * 40.f);
    };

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
            r.SurfaceQuad(groundProject(a),
                groundProject(b),
                groundProject(c),
                groundProject(d),
                a,
                b,
                c,
                d,
                material,
                color);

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

    for (int i = 0; i < static_cast<int>(map.OutskirtsProps().size()); ++i)
    {
        const auto& prop = map.OutskirtsProps()[i];
        if (!Visible(prop.position, 220))
            continue;
        if (prop.ground)
            r.OutskirtsProp(
                Project(prop.position, -map.WalkHeightAt(prop.position) * 40.f), prop.asset, prop.facing);
        else
            items.push_back({prop.position.x + prop.position.y, 47, i});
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
    int activeTrail = uiTrackedQuest == 0 ? ActiveJourneyTrail() : -1;
    if (activeTrail >= 0)
    {
        const auto& points = journeyTrails[activeTrail].points;
        for (size_t i = 0; i < points.size(); ++i)
            if (Visible(points[i]))
                items.push_back({points[i].x + points[i].y, 43, static_cast<int>(i)});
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
        const Point positions[] = {checkpoint.center,
            checkpoint.center,
            checkpoint.camp,
            checkpoint.sign,
            checkpoint.guards[0],
            checkpoint.guards[1]};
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
                    r.Text(feet.x - 24, feet.y - 22, "옆길 진입로", Gold, .8f);
                }
            }
        }
    }
    if (communityScene.placed)
    {
        Point record = communityScene.entrance;
        if (Visible(record))
        {
            items.push_back({record.x + record.y,
                26,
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
    if (northwestTrade.placed)
    {
        for (int i = 0; i < static_cast<int>(northwestTrade.props.size()); ++i)
        {
            Point p = northwestTrade.props[i].position;
            if (Visible(p, 220))
                items.push_back({p.x + p.y, 46, i});
        }
        if (northwestTrade.phase == 10 && northwestTrade.cargo > 0)
        {
            Point p = npcs[northwestTrade.merchant].position;
            if (Visible(p))
                items.push_back({p.x + p.y, 46, -1});
        }
    }
    if (roadsideParcel.placed)
    {
        const Point sites[] = {roadsideParcel.clue, roadsideParcel.shelter, roadsideParcel.delivery};
        for (int i = 0; i < 3; ++i)
            if (Visible(sites[i], 160))
                items.push_back({sites[i].x + sites[i].y, 44, i});
        if (roadsideParcel.inspected && !roadsideParcel.metOwner)
            for (size_t i = 0; i < roadsideParcel.trail.size(); ++i)
            {
                Point point = roadsideParcel.trail[i];
                if (Visible(point))
                    items.push_back({point.x + point.y, 44, static_cast<int>(i) + 3});
            }
    }
    for (int job = 0; job < static_cast<int>(villageWork.size()); ++job)
    {
        const auto& work = villageWork[job];
        if (work.accepted && Visible(work.site))
            items.push_back({work.site.x + work.site.y, 45, job});
    }
    for (int village = 0; village < 5; ++village)
        if ((placedVillageBoards & (1u << village)) && Visible(villageBoards[village]))
        {
            Point p = villageBoards[village];
            items.push_back({p.x + p.y, 48, village});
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
            int asset = prop.asset;
            if (item.index == campGarden.crop)
            {
                using Stage = CampGarden::Stage;
                using namespace VillageDensityResources;
                if (campGarden.stage == Stage::Growing)
                    asset = clock < campGarden.readyAt ? Crop_Root_Growing : Crop_Root_Ripe;
                else if (campGarden.stage != Stage::Dry)
                    asset = Crop_Root_Harvested;
                if (Distance(player, campGarden.workPoint) < 4.f &&
                    map.ClearLine(player, campGarden.workPoint))
                {
                    Point work = Project(campGarden.workPoint);
                    r.Text(work.x - 70.f, work.y - 35.f, CampGardenPrompt(), Gold, 1.f);
                }
            }
            r.DensityProp(p, asset, prop.facing, covers ? .4f : 1.f);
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
                labelBounds.push_back({p.x - 74, p.y - 130, 170, 42});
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
            if (progress.restCampEnabled)
            {
                r.Flame(p, .5f);
                r.Model(ModelKind::StoryBaggage, {p.x + 20.f, p.y + 6.f}, .45f);
            }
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
            if (villageActivities[village].building < 0)
                r.Model(models[village], p, village == 3 ? .65f : .85f);
            if (village == 2 && villageActivities[village].building < 0)
            {
                r.Model(ModelKind::GroundSword, {p.x + 6, p.y - 16}, .65f);
            }
            r.Text(p.x - 60, p.y - 90, VillageTitle(village), colors[village], 1.1f);
            if (Distance(player, villageActivities[village].facility) < 2.1f)
            {
                const char* actions[] = {"[E] 약초소 이용",
                    "[E] 사냥 의뢰",
                    "[E] 무기 보강·거래",
                    "[E] 가죽공방 이용",
                    "[E] 수호 제단 의뢰"};
                r.Text(p.x - r.TextWidth(actions[village], 1.1f) * .5f,
                    p.y - 114,
                    actions[village],
                    Cream,
                    1.1f);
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
                camp.walking && !attack ? camp.moveFacing : direction,
                camp.gait,
                camp.attackAge,
                attack         ? 2
                : camp.walking ? 1
                               : 0,
                camp.walkDiagonal,
                true);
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
        else if (item.type == 45)
        {
            const auto& work = villageWork[item.index];
            Point p = Project(work.site);
            if (item.index == 2 && work.finished)
                r.ConvoyProp(p, 5);
            else
                r.Model(work.finished ? ModelKind::StoryBaggage : ModelKind::StorySupplies, p, .5f);
            if (!work.finished && Distance(player, work.site) < 5.f && map.ClearLine(player, work.site))
            {
                const char* labels[] = {"[E] 집 수리", "[E] 주문품 마무리", "[E] 들것 가죽끈 정비"};
                r.Text(p.x - 65.f, p.y - 42.f, labels[item.index], Gold, 1.f);
            }
        }
        else if (item.type == 48)
        {
            Point board = villageBoards[item.index];
            Point p = Project(board);
            r.Model(ModelKind::VillagePartCampMissingPersonsBoardFamilyMessageBoard, p, 1.15f);
            if (map.VillageAt(player) == item.index)
            {
                const bool canRead = Distance(player, board) < 2.f && map.ClearLine(player, board);
                const char* label = canRead ? "[E] 마을 의뢰 게시판" : "마을 의뢰 게시판";
                float width = r.TextWidth(label, 1.15f);
                r.Rect(p.x - width * .5f - 10, p.y - 109, width + 20, 26, {.06f, .08f, .06f, .93f});
                r.Text(p.x - width * .5f, p.y - 106, label, Gold, 1.15f);
                r.Triangle({p.x - 5, p.y - 80}, {p.x + 5, p.y - 80}, {p.x, p.y - 73}, Gold);
            }
        }
        else if (item.type == 47)
        {
            const auto& prop = map.OutskirtsProps()[item.index];
            r.OutskirtsProp(
                Project(prop.position, -map.WalkHeightAt(prop.position) * 40.f), prop.asset, prop.facing);
        }
        else if (item.type == 46)
        {
            if (item.index >= 0)
                DrawTradeProp(r, item.index);
            else
            {
                Point p = Project(npcs[northwestTrade.merchant].position);
                r.TradeRouteProp(p, 3);
                r.Text(p.x - 75, p.y - 45, "[E] 운송인이 남긴 짐", Gold, .9f);
            }
        }
        else if (item.type == 44)
        {
            DrawRoadsideParcel(r, item.index);
        }
        else if (item.type == 43)
        {
            DrawJourneyTrail(r, item.index);
        }
        else if (item.type == 12)
        {
            int index = item.index;
            Point position = bypassTrail[index];
            if (index % 3 == 0)
            {
                const ModelKind props[] = {
                    ModelKind::StoryCampsite, ModelKind::StoryBaggage, ModelKind::StoryMarker};
                r.Model(props[(index / 3) % 3], Project(position), .8f);
            }
            // 피난 우회로를 선택한 구간에서만 발자국을 이어 표시함.
            if (routeChoice == 1 &&
                (journeyStage == JourneyStage::Camp || journeyStage == JourneyStage::Arrival))
            {
                Point direction = bypassTrailDirections[index];
                for (int foot = 0; foot < 3; ++foot)
                {
                    float side = foot % 2 ? -.16f : .16f;
                    Point ground = {position.x + direction.x * foot * .4f - direction.y * side,
                        position.y + direction.y * foot * .4f + direction.x * side};
                    if (!map.CanOccupy(ground) || !map.ClearLine(position, ground))
                        continue;
                    Point p = Project(ground);
                    r.Ellipse(p.x, p.y, 2.7f, 1.6f, {.24f, .17f, .1f, .65f}, 8);
                }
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
                if (enemy.villageThreat < 0 && enemy.towerGuard < 0 && !enemy.caravanWolf && !enemy.lakeWolf &&
                    !enemy.settlementWolf)
                {
                    r.Text(p.x - 35, p.y - 72, enemy.kind ? "황야들개" : "잿빛살쾡이", Cream, .85f);
                }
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
            if (building.village >= 0 && building.village < 5 && villageActivities[building.village].placed &&
                villageActivities[building.village].building == item.index)
            {
                const ModelKind displays[][2] = {
                    {ModelKind::VillageHerbBench, ModelKind::VillagePartCampTriageStationBandageShelf},
                    {ModelKind::VillagePartHomeHuntersYardHideDryingFrame, ModelKind::VillageWoodpile},
                    {ModelKind::VillagePartMarketSmithCourtyardSmithAnvil,
                        ModelKind::VillagePartMarketSmithCourtyardMetalBlanks},
                    {ModelKind::VillagePartSettlementLeatherYardHideDryingFrame,
                        ModelKind::VillagePartSettlementLeatherYardTanningVat},
                    {ModelKind::VillagePartValleyFirstFireShrineOfferingShelf, ModelKind::StoryBrazier}};
                float front = building.facing == 0 ? 1.f : -1.f;
                for (int side = 0; side < 2; ++side)
                {
                    Point display = {building.position.x + (side ? 1.f : -1.f) * building.halfSize.x * .72f,
                        building.position.y + front * (building.halfSize.y + .25f)};
                    if (map.CanOccupy(display) &&
                        Distance(display, villageActivities[building.village].facility) >= 1.2f)
                        r.Model(
                            displays[building.village][side], Project(display), .58f, 1, 0, building.facing);
                }
                if (Distance(player, building.position) < 17.f)
                {
                    const char* signs[] = {"약초소", "목공 작업장", "대장간", "가죽공방", "수호 제단"};
                    const char* sign = signs[building.village];
                    Point frontPoint = {
                        building.position.x, building.position.y + front * building.halfSize.y};
                    Point board = Project(frontPoint, 56.f);
                    float half = r.TextWidth(sign, 1.f) * .5f;
                    r.Rect(board.x - half - 6.f,
                        board.y - 4.f,
                        half * 2.f + 12.f,
                        22.f,
                        {.21f, .13f, .08f, .92f});
                    r.Text(board.x - half, board.y, sign, Gold, 1.f);
                }
            }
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
            if (item.index == northwestTrade.scout && northwestTrade.placed)
            {
                r.TradeScout(p, npc.direction, npc.walkDiagonal, npc.gait, npc.walking);
            }
            else if (npc.guardDuty)
            {
                r.GuardCharacter(
                    p, npc.direction, npc.gait, npc.guardAttackAge, npc.walking, npc.walkDiagonal);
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
                    : npc.walking ? 1
                                  : 0,
                    npc.walkDiagonal,
                    true);
            }
            else
            {
                r.Character(
                    p, 1 + item.index % 5, npc.direction, npc.gait, npc.walking ? 1 : 0, npc.walkDiagonal);
            }
            if (northwestTrade.placed && item.index == northwestTrade.merchant && northwestTrade.cargo > 0)
                r.TradeRouteProp({p.x + 13, p.y - 5}, 3);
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
                npcLabels.push_back({p, std::move(label), Distance(player, npc.position), major});
            }
            if (npc.health < 100)
                Bar(r, p.x - 20, p.y - 56, 40, 4, npc.health / 100.f, {.85f, .3f, .2f});
        }
        else if (item.type == 4)
        {
            DrawPlayer(r);
        }
        else
        {
            Point p = Project(map.Camp());
            r.Model(ModelKind::Camp, p);
            r.Flame(p);
        }
    }

    std::stable_sort(npcLabels.begin(),
        npcLabels.end(),
        [](const NpcLabel& a, const NpcLabel& b)
        {
            return a.major != b.major ? a.major : a.distance < b.distance;
        });
    for (const auto& label : npcLabels)
    {
        float width = r.TextWidth(label.text, .9f);
        Ui::Bounds box{label.feet.x - width * .5f - 4, label.feet.y - 84, width + 8, 19};
        const bool overlaps = std::any_of(labelBounds.begin(),
            labelBounds.end(),
            [&](const Ui::Bounds& other)
            {
                return box.x < other.x + other.width && box.x + box.width > other.x &&
                       box.y < other.y + other.height && box.y + box.height > other.y;
            });
        if (overlaps)
            continue;
        r.Text(box.x + 4, box.y + 4, label.text, {.9f, .85f, .67f}, .9f);
        labelBounds.push_back(box);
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

    // 다음 흔적의 작은 윤곽만 전경 위에 표시해 나무에 안내가 완전히 가려지지 않게 함.
    Point goal{}, approachPoint{};
    const char* approachLabel = nullptr;
    bool hasApproach = UiTrackedTarget(goal) && QuestApproach(goal, approachPoint, approachLabel);
    int guideTrail = uiTrackedQuest == 0 ? ActiveJourneyTrail() : -1;
    if (!hasApproach && guideTrail >= 0 && !journeyTrails[guideTrail].path.empty() &&
        Distance(player, JourneyDestination()) > StoryTrailSettings::DestinationDistance)
    {
        Point next = JourneyTarget();
        if (Visible(next))
        {
            Point screen = Project(next);
            r.Line({screen.x - 8, screen.y - 9}, {screen.x, screen.y - 3}, 2, Gold);
            r.Line({screen.x, screen.y - 3}, {screen.x + 8, screen.y - 9}, 2, Gold);
        }
    }

    if (hasApproach && Visible(approachPoint))
    {
        Point p = Project(approachPoint);
        r.Quad({p.x - 6, p.y - 9}, {p.x, p.y - 15}, {p.x + 6, p.y - 9}, {p.x, p.y - 3}, Gold);
        r.Text(p.x - r.TextWidth(approachLabel, 1.f) * .5f, p.y - 37, approachLabel, Gold, 1.f);
    }

    // 가까운 주요 피난 소품 하나만 강조함.
    int highlightedTrace = -1;
    float nearestTrace = 7.f;
    if (routeChoice == 1 && (journeyStage == JourneyStage::Camp || journeyStage == JourneyStage::Arrival))
        for (size_t i = 0; i < bypassTrail.size(); i += 3)
        {
            float distance = Distance(player, bypassTrail[i]);
            if (distance < nearestTrace && Visible(bypassTrail[i]))
            {
                nearestTrace = distance;
                highlightedTrace = static_cast<int>(i);
            }
        }
    if (highlightedTrace >= 0)
    {
        Point p = Project(bypassTrail[highlightedTrace]);
        Color color = {.94f, .74f, .36f, .65f};
        for (int side : {-1, 1})
        {
            float x = p.x + side * 18;
            r.Line({x, p.y - 6}, {x, p.y + 6}, 1.5f, color);
            r.Line({x, p.y - 6}, {x - side * 5, p.y - 6}, 1.5f, color);
            r.Line({x, p.y + 6}, {x - side * 5, p.y + 6}, 1.5f, color);
        }
        r.Text(p.x - r.TextWidth("피난 흔적", .85f) * .5f, p.y - 40, "피난 흔적", Cream, .85f);
    }

    // Draw navigation beacons after scenery so trees and roofs cannot hide them.
    for (int i = 0; i < static_cast<int>(storySites.size()); ++i)
    {
        // 화면에 보이는 조사 지점은 추적 상태나 플레이어 거리와 관계없이 빛을 유지함.
        const bool hometownClue = i < 3;
        if (!Visible(storySites[i]) || (!hometownClue && !StorySiteActive(i)))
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

        const char* labels[] = {"꺼진 화덕",
            "버려진 짐",
            "피난 전언",
            "전령의 짐",
            "행렬의 흔적",
            "고향의 불씨",
            "교역마을 행렬 장부",
            "거래 명세",
            "출입 기록",
            "정착지행 길목"};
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

void LevelOne::DrawPlayer(Renderer& r)
{
    if (immunity > 0 && static_cast<int>(clock * 18) % 2 != 0 && health > 0)
        return;
    if (lookoutDirection != 0)
    {
        r.ClimbingCharacter(Project(player, lookoutElevation), lookoutDirection > 0 ? lookoutElevation : 0);
        return;
    }
    bool attacking = attackAge < progress.AttackDuration();
    int weapon = static_cast<int>(progress.equippedWeapon);
    float thrust = progress.AttackVisualOffset(attackAge);
    Point pose = {player.x + attackAim.x * thrust, player.y + attackAim.y * thrust};
    r.ArmedCharacter(Project(pose, lookoutElevation),
        weapon,
        attacking ? attackFacing : facing,
        walkPhase * ResourceAnimation::CombatWalkStride[weapon],
        progress.AttackAnimationAge(attackAge),
        attacking ? 2
        : moving  ? 1
                  : 0,
        walkDiagonal);
}

void LevelOne::DrawMap(Renderer& r)
{
    Ui::Panel(r, {1040, 24, 216, 214}, true);
    Ui::Label(r, 1054, 34, "주변 탐험 지도", Cream, 1.45f, 0, true);
    const Ui::Bounds inner{1050, 70, 196, 125};
    auto pos = [&](Point p)
    {
        return Point{
            1148 + (p.x - player.x - p.y + player.y) * 2.1f, 132 + (p.x - player.x + p.y - player.y) * 1.15f};
    };
    auto inside = [&](Point p)
    {
        return p.x >= inner.x + 5 && p.x < inner.x + inner.width - 5 && p.y >= inner.y + 5 &&
               p.y < inner.y + inner.height - 5;
    };
    const int cx = static_cast<int>(std::floor(player.x)) + LevelMap::Width / 2;
    const int cy = static_cast<int>(std::floor(player.y)) + LevelMap::Height / 2;
    constexpr int sampleStep = 2;
    const int startX = std::max(0, cx - 40) / sampleStep * sampleStep;
    const int startY = std::max(0, cy - 40) / sampleStep * sampleStep;
    // 플레이어가 타일 경계를 넘어도 같은 월드 타일을 샘플링함.
    for (int y = startY; y < std::min(LevelMap::Height, cy + 41); y += sampleStep)
        for (int x = startX; x < std::min(LevelMap::Width, cx + 41); x += sampleStep)
        {
            int cell = y * LevelMap::Width + x;
            Point world = map.Center(cell), p = pos(world);
            if (!inside(p))
                continue;
            auto ground = map.GroundAt(cell);
            Color color = !MapExplored(world)                    ? Color(.075f, .09f, .08f)
                          : ground == LevelMap::Tile::Water      ? Color(.22f, .48f, .55f)
                          : ground == LevelMap::Tile::Dirt       ? Color(.65f, .50f, .31f)
                          : map.At(cell) == LevelMap::Tile::Rock ? Color(.39f, .43f, .39f)
                                                                 : Color(.40f, .49f, .29f);
            r.Quad({p.x, p.y - 2.3f}, {p.x + 4.2f, p.y}, {p.x, p.y + 2.3f}, {p.x - 4.2f, p.y}, color);
        }
    for (const auto& village : map.Villages())
    {
        Point p = pos(village.center);
        if (inside(p) && MapExplored(village.center))
            r.Rect(p.x - 3, p.y - 3, 6, 6, Gold);
    }
    for (const auto& npc : npcs)
    {
        Point p = pos(npc.position);
        if (npc.health > 0 && inside(p) && Distance(player, npc.position) < 20 &&
            map.ClearLine(player, npc.position))
            r.Ellipse(p.x, p.y, 2.5f, 2.5f, {.45f, .80f, 1.f}, 8);
    }
    for (const auto& enemy : enemies)
    {
        Point p = pos(enemy.position);
        if (!enemy.dead && inside(p) && Distance(player, enemy.position) < 12 &&
            map.ClearLine(player, enemy.position))
            r.Ellipse(p.x, p.y, 2.5f, 2.5f, {1.f, .34f, .22f}, 8);
    }
    for (const auto& animal : wildlife)
    {
        Point p = pos(animal.position);
        if (animal.health > 0 && inside(p) && Distance(player, animal.position) < 12 &&
            map.ClearLine(player, animal.position))
            r.Ellipse(p.x, p.y, 2.5f, 2.5f, {1.f, .48f, .25f}, 8);
    }
    for (const auto& cave : bearCaves)
    {
        Point p = pos(cave.position);
        if (cave.placed && cave.discovered && inside(p))
            r.Rect(p.x - 3, p.y - 3, 6, 6, {.75f, .67f, 1.f});
    }
    for (int i = 0; i < 3; ++i)
    {
        Point p = pos(landmarks[i].position);
        if (landmarks[i].placed && (progress.discoveredLandmarks & (1u << i)) && inside(p))
            r.Rect(p.x - 3, p.y - 3, 6, 6, {.62f, .84f, 1.f});
        if (NorthwestKnown(i))
        {
            Point place = pos(northwestRegion.sites[i]);
            if (inside(place))
                DrawNorthwestMapMarker(r, place, i, true);
        }
    }
    auto hostile = [&](Point world)
    {
        Point p = pos(world);
        if (inside(p) && Distance(player, world) < 12 && map.ClearLine(player, world))
            r.Ellipse(p.x, p.y, 2.5f, 2.5f, {1.f, .34f, .22f}, 8);
    };
    for (const auto& actor : banditCamp.actors)
        if (actor.health > 0)
            hostile(actor.position);
    if (banditLeader.placed && banditLeader.actor.health > 0)
        hostile(banditLeader.actor.position);
    Point target;
    if (UiTrackedTarget(target) && MapExplored(target))
    {
        Point p = pos(target);
        if (inside(p))
            r.Quad({p.x, p.y - 5}, {p.x + 5, p.y}, {p.x, p.y + 5}, {p.x - 5, p.y}, Gold);
    }
    Point facing = pos({player.x + aim.x * 4, player.y + aim.y * 4});
    Point direction = Normalize({facing.x - 1148, facing.y - 132});
    r.Ellipse(1148, 132, 6, 6, {.02f, .025f, .02f}, 12);
    r.Triangle({1148 + direction.x * 7, 132 + direction.y * 7},
        {1148 - direction.x * 4 - direction.y * 4, 132 - direction.y * 4 + direction.x * 4},
        {1148 - direction.x * 4 + direction.y * 4, 132 - direction.y * 4 - direction.x * 4},
        Cream);
    Ui::Label(r, 1054, 203, "M 전체 지도 · Tab 접기", Ui::Style::Muted, 1.15f);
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
