#include "stdafx.h"
#include "LevelOne.h"
#include <algorithm>
#include <cmath>

bool LevelOne::MapExplored(Point position) const
{
    int cell = map.Index(position);
    return cell >= 0 && progress.MapCellExplored(cell % LevelMap::Width / 8, cell / LevelMap::Width / 8);
}

bool LevelOne::PlayerOnLookout() const
{
    return lookoutElevation > 25;
}

Point LevelOne::RespawnPoint() const
{
    if (progress.restCampEnabled && landmarks[1].placed)
    {
        return landmarks[1].position;
    }
    return journeyStage == JourneyStage::Ruins || journeyStage == JourneyStage::Witness ? storySites[0]
                                                                                        : storySites[5];
}

Color LevelOne::RegionGroundColor(Point position, Color base) const
{
    const Color tones[] = {{.86f, 1.08f, .84f},
        {.95f, .83f, .73f},
        {1.16f, 1.08f, .84f},
        {1.12f, .91f, .76f},
        {.85f, .99f, 1.10f}};
    float red = 0, green = 0, blue = 0, sum = 0;
    for (int i = 0; i < 5; ++i)
    {
        Point center = map.Villages()[i].center;
        float dx = position.x - center.x, dy = position.y - center.y;
        float weight = 1.f / (dx * dx + dy * dy + 400.f);
        sum += weight;
        red += tones[i].r * weight;
        green += tones[i].g * weight;
        blue += tones[i].b * weight;
    }
    return {base.r * red / sum, base.g * green / sum, base.b * blue / sum, base.a};
}

void LevelOne::BeginExploration()
{
    static_assert(
        LevelMap::Width == PlayerProgress::MapColumns * 8 && LevelMap::Height == PlayerProgress::MapRows * 8,
        "Exploration grid must match world size.");
    landmarks = {};
    lookoutElevation = lookoutTravel = explorationSaveTimer = 0;
    lookoutDirection = 0;
    lastMapCell = -1;
    explorationDirty = false;
    auto road = map.FindPath(map.Camp(), map.Villages()[2].center);
    if (road.empty())
    {
        return;
    }
    Point middle = road[road.size() / 2];
    Point forward =
        Normalize({map.Villages()[2].center.x - map.Camp().x, map.Villages()[2].center.y - map.Camp().y});
    Point side = {-forward.y, forward.x};
    Point desiredTower = {middle.x + side.x * 23, middle.y + side.y * 23};
    std::vector<Point> reserved;
    const auto reachable = map.Distances(map.Index(player));
    for (int i = 0; i < 3; ++i)
    {
        Point desired = i == 0   ? desiredTower
                        : i == 1 ? Point{landmarks[0].position.x + forward.x * 28 - side.x * 12,
                                       landmarks[0].position.y + forward.y * 28 - side.y * 12}
                                 : Point{landmarks[0].position.x + forward.x * 10 + side.x * 32,
                                       landmarks[0].position.y + forward.y * 10 + side.y * 32};
        float best = 1000000;
        for (int cell : map.OpenCells())
        {
            Point point = map.Center(cell);
            float score = Distance(point, desired);
            if (score >= best || reachable[cell] < 0 || map.VillageAt(point) >= 0 || !map.CanOccupy(point))
            {
                continue;
            }
            bool clear = !warriorCamp.placed || Distance(point, warriorCamp.site) > 18;
            clear = clear && (caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 20);
            for (Point other : reserved)
            {
                clear = clear && Distance(point, other) > 20;
            }
            for (const auto& building : map.Buildings())
            {
                clear = clear && Distance(point, building.position) > 12;
            }
            for (const auto& activity : villageActivities)
            {
                if (activity.placed)
                {
                    clear = clear && Distance(point, activity.facility) > 10;
                }
            }
            for (int village : {1, 3, 4})
            {
                if (!villageActivities[village].placed)
                {
                    continue;
                }
                for (int slot = 0; slot < (village == 4 ? 1 : 3); ++slot)
                {
                    clear = clear && Distance(point, villageActivities[village].spawns[slot]) > 12;
                }
            }
            for (int y = -2; y <= 2; ++y)
            {
                for (int x = -2; x <= 2; ++x)
                {
                    int nearby = map.Index({point.x + x, point.y + y});
                    clear = clear && nearby >= 0 && map.At(nearby) != LevelMap::Tile::Water;
                }
            }
            if (clear)
            {
                best = score;
                landmarks[i].position = point;
            }
        }
        if (best == 1000000)
        {
            continue;
        }
        landmarks[i].placed = true;
        landmarks[i].entrance = {landmarks[i].position.x + .8f, landmarks[i].position.y + .8f};
        reserved.push_back(landmarks[i].position);
    }
    map.ClearTrailScenery(reserved);
    if (landmarks[0].placed)
    {
        Point site = landmarks[0].position;
        Point desired = {site.x + forward.x * 8, site.y + forward.y * 8};
        float best = 1000000;
        landmarks[0].exit = landmarks[0].entrance;
        for (int cell : map.OpenCells())
        {
            Point point = map.Center(cell);
            float score = Distance(point, desired);
            if (score < best && map.CanOccupy(point) && Distance(point, site) > 6 &&
                Distance(point, site) < 12 && map.VillageAt(point) < 0)
            {
                landmarks[0].exit = point;
                best = score;
            }
        }
        map.ClearTrailScenery({landmarks[0].exit});
        map.PlaceLandmarkObstacle(site);
        for (int guard = 0; guard < 2; ++guard)
        {
            if ((progress.towerGuardMask & (1u << guard)) != 0)
            {
                continue;
            }
            Point desired = {site.x + (guard == 0 ? -2.f : 2.f), site.y + 2};
            Point spawn = site;
            float best = 1000000;
            for (int cell : map.OpenCells())
            {
                Point point = map.Center(cell);
                float score = Distance(point, desired);
                if (score < best && map.CanOccupy(point) && Distance(point, site) > 1.5f &&
                    Distance(point, site) < 5)
                {
                    spawn = point;
                    best = score;
                }
            }
            Enemy wolf;
            wolf.home = wolf.position = spawn;
            wolf.kind = 1;
            wolf.health = wolf.maxHealth = 56;
            wolf.towerGuard = guard;
            wolf.cooldown = .7f + guard * .6f;
            enemies.push_back(wolf);
        }
    }
    for (auto& enemy : enemies)
    {
        if (enemy.caravanWolf || enemy.villageThreat >= 0 || enemy.towerGuard >= 0)
        {
            continue;
        }
        if ((landmarks[0].placed && Distance(enemy.position, landmarks[0].position) < 12) ||
            (landmarks[1].placed && Distance(enemy.position, landmarks[1].position) < 6))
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

void LevelOne::UpdateExploration(float dt)
{
    bool milestone = false;
    int cell = map.Index(player);
    int coarse = cell < 0
                     ? -1
                     : (cell / LevelMap::Width / 8) * PlayerProgress::MapColumns + cell % LevelMap::Width / 8;
    if (coarse != lastMapCell)
    {
        explorationDirty = progress.RevealMap(player.x, player.y, 15) || explorationDirty;
        lastMapCell = coarse;
    }
    const char* names[] = {"오래된 감시탑", "숲속 쉼터", "약초 고목"};
    for (int i = 0; i < 3; ++i)
    {
        if (landmarks[i].placed && (progress.discoveredLandmarks & (1u << i)) == 0 &&
            Distance(player, landmarks[i].position) < (i == 0 ? 17.f : 11.f))
        {
            progress.discoveredLandmarks |= 1u << i;
            milestone = true;
            journal.push_back(std::string("발견: ") + names[i]);
            Notice(std::string(names[i]) + " 발견 · 지도를 기록했습니다.");
            explorationDirty = true;
        }
    }
    for (const auto& enemy : enemies)
    {
        if (enemy.towerGuard >= 0 && enemy.dead)
        {
            unsigned mask = 1u << enemy.towerGuard;
            if ((progress.towerGuardMask & mask) == 0)
            {
                progress.towerGuardMask |= mask;
                milestone = true;
                explorationDirty = true;
            }
        }
    }
    explorationSaveTimer += dt;
    if (milestone || (explorationDirty && explorationSaveTimer >= 8))
    {
        explorationSaveTimer = 0;
        Save();
    }
}

bool LevelOne::UpdateLookoutMovement(float dt)
{
    if (lookoutDirection == 0)
    {
        return lookoutElevation > 0;
    }
    if (lookoutDirection > 0)
    {
        lookoutElevation = std::min(170.f, lookoutElevation + dt * 70.f);
        if (lookoutElevation == 170)
        {
            lookoutDirection = 0;
            progress.lookoutShortcut = true;
            progress.RevealMap(landmarks[0].position.x, landmarks[0].position.y, 65);
            for (int i = 0; i < 3; ++i)
            {
                if (landmarks[i].placed && Distance(landmarks[0].position, landmarks[i].position) < 65)
                {
                    progress.discoveredLandmarks |= 1u << i;
                    progress.RevealMap(landmarks[i].position.x, landmarks[i].position.y, 8);
                }
            }
            journal.push_back("감시탑 조망: 주변 지형과 쉼터·고목을 기록하고 내려오는 밧줄을 확보했다.");
            Notice("주변 지형과 장소를 지도에 기록했습니다. E로 반대편 밧줄 지름길을 이용하세요.");
            Save();
        }
    }
    else
    {
        lookoutTravel = std::min(1.f, lookoutTravel + dt * .7f);
        Point start = landmarks[0].entrance, finish = landmarks[0].exit;
        player = {
            start.x + (finish.x - start.x) * lookoutTravel, start.y + (finish.y - start.y) * lookoutTravel};
        lookoutElevation = 170 * (1 - lookoutTravel);
        if (lookoutTravel == 1)
        {
            lookoutDirection = 0;
            lookoutElevation = 0;
            player = finish;
            Save();
        }
    }
    return true;
}

int LevelOne::NearbyLandmark() const
{
    if (lookoutElevation > 0 || lookoutDirection != 0)
    {
        return 0;
    }
    for (int i = 0; i < 3; ++i)
    {
        if (!landmarks[i].placed)
        {
            continue;
        }
        Point target = i == 0 ? landmarks[i].entrance : landmarks[i].position;
        if (Distance(player, target) < (i == 2 ? 3.f : 2.3f) && map.ClearLine(player, target))
        {
            return i;
        }
    }
    return -1;
}

bool LevelOne::InteractExploration()
{
    int landmark = NearbyLandmark();
    if (landmark < 0)
    {
        return false;
    }
    if (landmark == 0)
    {
        if (lookoutDirection != 0)
        {
            return true;
        }
        if (lookoutElevation > 0)
        {
            lookoutDirection = -1;
            lookoutTravel = 0;
        }
        else
        {
            player = landmarks[0].entrance;
            lookoutDirection = 1;
            dodgeTime = 0;
            hitPending = false;
            attackAge = progress.AttackDuration();
            facing = 3;
        }
        ClearInput();
        return true;
    }
    if (landmark == 1)
    {
        progress.restCampEnabled = true;
        health = progress.MaxHealth();
        Notice("쉼터에서 회복했습니다. 다음 부활 위치를 이 야영지로 정했습니다.");
        Save();
        return true;
    }
    if (progress.herbCacheHarvested)
    {
        Notice("이 고목 주변의 약초는 이미 채집했습니다.");
        return true;
    }
    int amount = std::min(3, 999 - progress.herbs);
    if (amount <= 0)
    {
        Notice("약초 가방에 여유 공간이 없습니다.");
        return true;
    }
    progress.herbs += amount;
    progress.herbCacheHarvested = true;
    Notice("약초 고목에서 약초 " + std::to_string(amount) + "개를 얻었습니다.");
    Save();
    return true;
}

void LevelOne::DrawLookout(Renderer& r)
{
    const auto& tower = landmarks[0];
    Point p = Project(tower.position);
    Point top = {p.x, p.y - 170};
    r.Quad({p.x - 28, p.y - 14},
        {p.x, p.y + 16},
        {top.x, top.y + 16},
        {top.x - 28, top.y - 14},
        {.29f, .28f, .25f});
    r.Quad({p.x, p.y + 16},
        {p.x + 28, p.y - 14},
        {top.x + 28, top.y - 14},
        {top.x, top.y + 16},
        {.39f, .38f, .32f});
    for (int course = 1; course < 9; ++course)
    {
        float y = p.y - course * 18;
        r.Line({p.x - 26, y - 12}, {p.x, y + 15}, 1, {.17f, .18f, .17f});
        r.Line({p.x, y + 15}, {p.x + 26, y - 12}, 1, {.23f, .23f, .2f});
    }
    r.Quad({top.x - 34, top.y},
        {top.x, top.y - 20},
        {top.x + 34, top.y},
        {top.x, top.y + 20},
        {.52f, .48f, .37f});
    for (int post : {-1, 1})
    {
        r.Rect(top.x + post * 25 - 5, top.y - 24, 10, 29, {.4f, .39f, .33f});
    }
    Point base = Project(tower.entrance);
    for (int side : {-1, 1})
    {
        r.Line({base.x + side * 7, base.y}, {base.x + side * 7, base.y - 170}, 3, {.5f, .35f, .19f});
    }
    for (int rung = 1; rung < 14; ++rung)
    {
        float y = base.y - rung * 12;
        r.Line({base.x - 7, y}, {base.x + 7, y}, 2, {.67f, .49f, .27f});
    }
    if (progress.lookoutShortcut)
    {
        r.Line(Project(tower.entrance, 170), Project(tower.exit, 5), 2, {.65f, .51f, .29f});
    }
}
