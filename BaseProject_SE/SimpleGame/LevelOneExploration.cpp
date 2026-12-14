#include "stdafx.h"
#include "LevelOne.h"
#include "../Resource/Baked/AnimationLayout.h"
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
        landmarks[0].entrance = {
            site.x + ResourceAnimation::WatchtowerEntranceX, site.y + ResourceAnimation::WatchtowerEntranceY};
        landmarks[0].exit = {
            site.x + ResourceAnimation::WatchtowerRopeX, site.y + ResourceAnimation::WatchtowerRopeY};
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
        lookoutElevation = std::min(ResourceAnimation::WatchtowerDeckHeight,
            lookoutElevation + dt * ResourceAnimation::ClimbPixelsPerSecond * 1.5f);
        if (lookoutElevation == ResourceAnimation::WatchtowerDeckHeight)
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
        Point start = landmarks[0].exit, finish = landmarks[0].exit;
        player = {
            start.x + (finish.x - start.x) * lookoutTravel, start.y + (finish.y - start.y) * lookoutTravel};
        lookoutElevation = ResourceAnimation::WatchtowerRopeHeight * (1 - lookoutTravel);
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
            player = landmarks[0].exit;
            lookoutElevation = ResourceAnimation::WatchtowerRopeHeight;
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
        bool repaired = !progress.restCampEnabled;
        if (repaired)
        {
            if (progress.hides < RewardSettings::ShelterRepairHides ||
                progress.salvage < RewardSettings::ShelterRepairSalvage)
            {
                Notice("쉼터 수선에 가죽 " + std::to_string(RewardSettings::ShelterRepairHides) +
                       "개와 고철 " + std::to_string(RewardSettings::ShelterRepairSalvage) +
                       "개가 필요합니다.");
                return true;
            }
            progress.hides -= RewardSettings::ShelterRepairHides;
            progress.salvage -= RewardSettings::ShelterRepairSalvage;
            progress.restCampEnabled = true;
            journal.push_back("숲속 쉼터의 지붕과 화덕을 수선했다. 쉬거나 부활할 곳으로 쓸 수 있다.");
        }
        health = progress.MaxHealth();
        Notice(repaired ? "쉼터 수선 완료 · 생명력을 회복하고 부활 거점을 확보했습니다."
                        : "쉼터에서 생명력을 회복했습니다.");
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
    r.Model(ModelKind::Watchtower, Project(landmarks[0].position));
}

void LevelOne::BeginLakeEncounter()
{
    lakeEncounter = LakeEncounter{};
    Point lake = {(LevelMap::SettlementCenters[1].x + LevelMap::SettlementCenters[3].x) * .5f,
        (LevelMap::SettlementCenters[1].y + LevelMap::SettlementCenters[3].y) * .5f};
    auto reachable = map.Distances(map.Index(map.Camp()));
    auto ground = [&](Point desired)
    {
        Point best = {-1000, -1000};
        float score = 1000000;
        for (int cell : map.OpenCells())
        {
            Point point = map.Center(cell);
            float distance = Distance(point, desired);
            if (distance >= score || distance > 12 || reachable[cell] < 0 || map.VillageAt(point) >= 0 ||
                !map.CanOccupy(point))
                continue;
            bool free = caravan.stage == CaravanStage::Absent || Distance(point, caravan.site) > 20;
            free = free && (!warriorCamp.placed || Distance(point, warriorCamp.site) > 20);
            for (const auto& landmark : landmarks)
                if (landmark.placed && Distance(point, landmark.position) < 14)
                    free = false;
            if (free)
            {
                score = distance;
                best = point;
            }
        }
        return best;
    };
    lakeEncounter.camp = ground({lake.x - 43, lake.y - 10});
    lakeEncounter.survivor = ground({lake.x - 36, lake.y + 35});
    if (!map.CanOccupy(lakeEncounter.camp) || !map.CanOccupy(lakeEncounter.survivor) ||
        Distance(lakeEncounter.camp, lakeEncounter.survivor) < 15)
        return;
    for (Point bend : {ground({lake.x - 39, lake.y + 13}), ground({lake.x - 57, lake.y + 12})})
    {
        auto first = map.FindPath(lakeEncounter.camp, bend);
        auto second = map.FindPath(bend, lakeEncounter.survivor);
        if (first.empty() || second.empty())
            continue;
        first.insert(first.end(), second.begin(), second.end());
        Point previous = lakeEncounter.camp;
        for (Point point : first)
            if (Distance(previous, point) >= 3)
            {
                lakeEncounter.traces.push_back(point);
                previous = point;
            }
    }
    lakeEncounter.destination = hometown.actors[1] >= 0 ? npcs[hometown.actors[1]].home : map.Workplace(1, 1);
    if (map.FindPath(lakeEncounter.survivor, lakeEncounter.destination).empty())
        return;
    lakeEncounter.placed = true;
    map.ClearTrailScenery({lakeEncounter.camp, lakeEncounter.survivor});
    for (int i = 0; i < 2; ++i)
    {
        Point position = ground({lakeEncounter.camp.x - 4 + i * 8.f, lakeEncounter.camp.y - 5});
        if (!map.CanOccupy(position))
            continue;
        map.ClearTrailScenery({position});
        Enemy wolf;
        wolf.home = wolf.position = position;
        wolf.kind = 1;
        wolf.health = 48;
        wolf.lakeWolf = true;
        wolf.cooldown = .7f + i * .4f;
        enemies.push_back(wolf);
    }
}

void LevelOne::HurtLakeSurvivor()
{
    auto& event = lakeEncounter;
    if (!event.placed || event.health <= 0 || !WeaponHitsPerson(event.survivor))
        return;
    const int damage = std::min(event.health, progress.Attack());
    event.health -= damage;
    event.found = event.discovered = true;
    event.following = event.walking = false;
    event.trust = 0;
    event.care = 0;
    event.route.clear();
    ShowPopup(event.survivor, std::to_string(damage), {1, .4f, .3f});
    if (event.health == 0)
    {
        journal.push_back("호숫가 생존자가 플레이어의 공격으로 사망했다.");
        Notice("호숫가 생존자 사망");
    }
    else
    {
        event.memory = "저를 공격한 사람과는 함께 갈 수 없어요.";
    }
    NpcEvent("survivor_harm",
        -1,
        -2,
        event.survivor,
        event.health > 0 ? "생존자가 공격당해 동행을 중단했다." : "공격당한 생존자가 사망했다.");
}

bool LevelOne::InteractLakeEncounter()
{
    if (!lakeEncounter.placed)
        return false;
    if (Distance(player, lakeEncounter.survivor) < 2.5f && map.ClearLine(player, lakeEncounter.survivor))
    {
        if (lakeEncounter.health <= 0 || lakeEncounter.trust == 0)
        {
            Notice(
                lakeEncounter.health <= 0 ? "생존자는 이미 숨을 거뒀다." : "생존자: 더 가까이 오지 마세요.");
            return true;
        }
        if (lakeEncounter.completed)
        {
            int nearby = NearestNpc();
            if (nearby >= 0 &&
                Distance(player, npcs[nearby].position) < Distance(player, lakeEncounter.survivor))
                return false;
            panel = Panel::LakeSurvivor;
            ClearInput();
            return true;
        }
        lakeEncounter.following = !lakeEncounter.following;
        lakeEncounter.route.clear();
        lakeEncounter.routeTimer = 0;
        if (!lakeEncounter.found)
        {
            lakeEncounter.found = true;
            journal.push_back("호숫가의 빈 야영지: 부상자를 찾았다. 고향 치료소로 함께 돌아갈 수 있다.");
        }
        Notice(
            lakeEncounter.following
                ? "생존자: 너무 앞서가진 말아 줘요. 발소리를 놓치면 다시 혼자가 된 것 같아서요. [가까이서 길 안내]"
                : "생존자: 여기 있을게요. 돌아오면 먼저 불러 줘요. [E로 동행 재개]");
        return true;
    }
    if (Distance(player, lakeEncounter.inspect) < 2.5f && map.ClearLine(player, lakeEncounter.inspect))
    {
        Notice(
            "젖은 짐과 찢어진 천이 남아 있다. 호안과 숲쪽으로 흔적이 갈라진다. 남쪽에서 희미한 목소리가 들린다.");
        return true;
    }
    return false;
}

void LevelOne::UpdateLakeEncounter(float dt)
{
    if (!lakeEncounter.placed || lakeEncounter.health <= 0)
        return;
    auto& event = lakeEncounter;
    event.walking = false;
    if (!event.discovered && Distance(player, event.camp) < 18)
    {
        event.discovered = true;
        journal.push_back(
            "호숫가의 빈 야영지: 꺼진 불과 버려진 짐을 발견했다. 주변에 누군가의 흔적이 남아 있다.");
        Notice("호숫가에 꺼진 야영지가 있다. 두 방향으로 이어진 흔적을 살펴볼 수 있다.");
    }
    if (event.completed)
    {
        UpdateLakeVillageLife(dt);
        return;
    }
    if (!event.following || health <= 0)
        return;
    bool danger = WildlifeThreatNear(event.survivor) || BanditThreatNear(event.survivor);
    for (const auto& enemy : enemies)
        if (!enemy.dead && Distance(enemy.position, event.survivor) < 6 &&
            map.ClearLine(enemy.position, event.survivor))
            danger = true;
    event.waiting = danger ? 2 : Distance(player, event.survivor) > 9 ? 1 : 0;
    if (event.waiting)
        return;
    int healer = hometown.actors[1];
    if (healer >= 0 && npcs[healer].health > 0)
        event.destination = npcs[healer].position;
    if (healer >= 0 && npcs[healer].health > 0 && npcs[healer].relations[-1] >= -10 &&
        Distance(event.survivor, event.destination) < 3 && Distance(player, event.destination) < 7 &&
        map.ClearLine(event.survivor, event.destination))
    {
        event.completed = true;
        event.following = false;
        int maximum = progress.MaxHealth();
        progress.AddExperience(90);
        health += progress.MaxHealth() - maximum;
        progress.herbs += 2;
        npcs[healer].relations[-1] += 5;
        npcs[healer].personalMemory = "플레이어가 호숫가에서 부상자를 구해 직접 데려왔다.";
        NpcEvent("rescue", -1, healer, event.survivor, "호숫가 생존자가 고향 치료사에게 인계되었다.");
        event.newsId = worldEvents.back().id;
        journal.push_back("호숫가의 빈 야영지: 생존자를 치료사에게 인계했다. 경험치 90과 약초 2개를 받았다.");
        Notice("생존자 구출 완료 · 경험치 90 · 약초 2개");
        return;
    }
    if (Distance(player, event.survivor) >= 2)
        MoveLakeSurvivor(player, dt);
}

void LevelOne::MoveLakeSurvivor(Point target, float dt)
{
    auto& event = lakeEncounter;
    event.routeTimer -= dt;
    if (Distance(target, event.survivor) < .5f)
        return;
    if (event.routeTimer <= 0)
    {
        event.route = map.FindPath(event.survivor, target);
        event.routeStep = 0;
        event.routeTimer = 1.5f;
    }
    while (
        event.routeStep < event.route.size() && Distance(event.survivor, event.route[event.routeStep]) < .15f)
        ++event.routeStep;
    if (event.routeStep >= event.route.size())
        return;
    Point next = event.route[event.routeStep];
    Point direction = Normalize({next.x - event.survivor.x, next.y - event.survivor.y});
    Point old = event.survivor;
    event.survivor = MoveCombatActor(
        old, direction, std::min(Distance(old, next), NpcWalking::Step(direction.x, direction.y, dt)));
    float moved = Distance(old, event.survivor);
    event.gait += NpcWalking::ScreenDistance(event.survivor.x - old.x, event.survivor.y - old.y);
    event.walking = moved > .001f;
    event.walkDiagonal =
        event.walking ? Renderer::WalkingDiagonal({event.survivor.x - old.x, event.survivor.y - old.y}) : -1;
    float x = direction.x - direction.y, y = direction.x + direction.y;
    event.direction = std::fabs(x) > std::fabs(y) ? (x < 0 ? 1 : 2) : (y < 0 ? 3 : 0);
}

void LevelOne::DrawLakeEncounter(Renderer& r, int part, int index)
{
    auto& event = lakeEncounter;
    if (part == 22)
    {
        Point p = Project(event.camp);
        r.CommunityProp(p, 4);
        if (Distance(player, event.camp) < 5)
        {
            Point inspect = Project(event.inspect);
            r.Text(inspect.x - 70, inspect.y - 30, "[E] 훼손된 야영지의 짐 조사", {.94f, .69f, .34f}, .85f);
        }
    }
    else if (part == 23)
    {
        Point p = Project(event.survivor);
        if (event.health <= 0)
        {
            r.Text(p.x - 32, p.y - 20, "생존자 사망", {.75f, .55f, .45f}, .8f);
            return;
        }
        r.SoftShadow(p, 10, 5, 25, .8f);
        r.SurvivorCharacter(p, event.direction, event.gait, event.walking, event.treated, event.walkDiagonal);
        if (Distance(player, event.survivor) < 16)
        {
            std::string label =
                event.completed ? (event.treated ? "[E] 마을에 머무는 생존자" : "[E] 치료를 기다리는 생존자")
                : !event.found  ? "[E] 희미한 구조 요청"
                : !event.following   ? "[E] 생존자와 동행"
                : event.waiting == 2 ? "위협이 가까워 멈춤"
                : event.waiting == 1 ? "뒤처짐 · 가까이 와 주세요"
                                     : "[E] 잠시 대기 · 고향 치료소로 동행";
            r.Text(p.x - 85, p.y - 100, label, {.91f, .86f, .72f}, .8f);
        }
    }
    else if (part == 24)
    {
        Point p = Project(event.traces[index]);
        Point direction = {
            event.survivor.x - event.traces[index].x, event.survivor.y - event.traces[index].y};
        if (index + 1 < static_cast<int>(event.traces.size()) &&
            Distance(event.traces[index], event.traces[index + 1]) < 8)
        {
            direction = {event.traces[index + 1].x - event.traces[index].x,
                event.traces[index + 1].y - event.traces[index].y};
        }
        float angle = std::atan2(-direction.x, -direction.y);
        int facing = (static_cast<int>(std::round(angle / .78539816339f)) + 8) % 8;
        int asset = index % 9 == 3 ? 6 : index % 9 == 6 ? 7 : 5;
        SceneProp prop = {event.traces[index], asset, facing};
        if (ScenePropFits(prop))
        {
            r.CommunityProp(p, asset, facing);
        }
        else if (map.CanOccupy(event.traces[index]))
        {
            // 좁은 굽이에서는 큰 흔적 묶음을 물·구조물 위에 늘리지 않고 작은 발자국만 남김.
            r.Ellipse(p.x - 3, p.y, 2, 1, {.34f, .28f, .19f});
            r.Ellipse(p.x + 3, p.y + 3, 2, 1, {.34f, .28f, .19f});
        }
    }
}

bool LevelOne::CareLakeSurvivor(int index, float dt)
{
    auto& event = lakeEncounter;
    if (event.health <= 0 || !event.completed || event.treated || !event.settled)
        return false;
    auto& healer = npcs[index];
    if (healer.health <= 0 || healer.supplies <= 0 || healer.relations[-1] < -10)
        return false;
    for (const auto& enemy : enemies)
        if (!enemy.dead && Distance(enemy.position, event.survivor) < 6 &&
            map.ClearLine(enemy.position, event.survivor))
            return false;
    healer.action = "호숫가 생존자의 상처 치료";
    healer.reason = "구출로 끝내지 않고 약초를 써서 마을에서 돌봄";
    MoveHometownNpc(index, event.routineSpots[0], dt);
    if (Distance(healer.position, event.survivor) >= 2.2f || !map.ClearLine(healer.position, event.survivor))
        return true;
    event.care += dt;
    if (event.care < 12)
        return true;
    --healer.supplies;
    event.treated = true;
    event.routineUntil = clock + 20;
    event.memory =
        "당신이 호숫가에서 저를 구했고, 세라가 약초로 상처를 돌봐 줬어요. 아직 절뚝거리지만 가벼운 일은 도울 수 있어요.";
    healer.personalMemory = "직접 돌아온 호숫가 생존자를 약초 한 개로 치료했다.";
    NpcEvent("survivor_care",
        index,
        -2,
        event.survivor,
        "세라가 호숫가 생존자를 치료했다. 회복하는 동안 마을에서 함께 지낸다.");
    journal.push_back("호숫가 생존자: 세라의 치료를 받고 마을에서 쉬며 가벼운 일을 돕기로 했다.");
    if (Distance(player, event.survivor) < 25)
        Notice("세라가 생존자의 상처를 돌봤습니다. 생존자가 마을 생활을 시작합니다.");
    return true;
}

void LevelOne::UpdateLakeVillageLife(float dt)
{
    auto& event = lakeEncounter;
    int healer = hometown.actors[1];
    if (!event.settled)
    {
        auto freePoint = [&](Point desired)
        {
            Point best = event.survivor;
            float score = 1000000;
            for (int cell : map.OpenCells())
            {
                Point point = map.Center(cell);
                if (map.VillageAt(point) != 1 || !map.CanOccupy(point))
                    continue;
                float distance = Distance(point, desired);
                for (const auto& npc : npcs)
                    if (npc.health > 0)
                        distance += std::max(0.f, 2.5f - Distance(point, npc.position)) * 3;
                if (distance < score)
                {
                    score = distance;
                    best = point;
                }
            }
            return best;
        };
        Point clinic = healer >= 0 ? npcs[healer].home : event.survivor;
        event.routineSpots[0] = freePoint({clinic.x + 3, clinic.y + 1});
        event.routineSpots[1] = freePoint({hometown.timberSite.x + 2, hometown.timberSite.y + 1});
        event.routineSpots[2] = freePoint({hometown.worksite.x - 2, hometown.worksite.y + 1});
        event.settled = true;
        event.routeTimer = 0;
    }
    bool danger =
        event.trust <= 0 && Distance(player, event.survivor) < 6 && map.ClearLine(player, event.survivor);
    for (const auto& enemy : enemies)
        if (!enemy.dead && Distance(enemy.position, event.survivor) < 6 &&
            map.ClearLine(enemy.position, event.survivor))
            danger = true;
    if (danger)
    {
        event.waiting = 2;
        return;
    }
    event.waiting = 0;
    Point target = event.routineSpots[event.treated ? event.routineStop : 0];
    MoveLakeSurvivor(target, dt);
    if (event.treated && Distance(event.survivor, target) < 1)
    {
        if (event.routineUntil <= 0)
            event.routineUntil = clock + 18;
        if (event.routineStop == 1 && hometown.laborGatherer >= 0 && hometown.salvageRemaining >= 2)
        {
            const auto& worker = npcs[hometown.laborGatherer];
            if (worker.health > 0 && worker.action == "재건 자재 선별" &&
                Distance(worker.position, event.survivor) < 4 &&
                map.ClearLine(worker.position, event.survivor))
                hometown.timberWork += dt * .2f;
        }
        if (clock >= event.routineUntil)
        {
            event.routineStop = (event.routineStop + 1) % 3;
            event.routineUntil = 0;
            event.routeTimer = 0;
        }
    }
    event.newsTimer -= dt;
    if (event.newsTimer > 0 || event.newsId <= 0)
        return;
    event.newsTimer = 3;
    for (size_t i = 0; i < npcs.size(); ++i)
    {
        auto& npc = npcs[i];
        if (npc.health <= 0 || npc.village != 1 || Distance(npc.position, event.survivor) > 3 ||
            !map.ClearLine(npc.position, event.survivor) ||
            std::find(event.informed.begin(), event.informed.end(), static_cast<int>(i)) !=
                event.informed.end())
            continue;
        event.informed.push_back(static_cast<int>(i));
        if (std::find(npc.knownEvents.begin(), npc.knownEvents.end(), event.newsId) != npc.knownEvents.end())
            continue;
        npc.knownEvent = event.newsId;
        npc.knownEvents.push_back(event.newsId);
        if (npc.knownEvents.size() > 256)
            npc.knownEvents.pop_front();
        npc.memory = "호숫가 생존자가 플레이어에게 구조되어 고향으로 돌아왔다고 직접 말했다.";
        npc.memoryType = "rescue";
        npc.knowledgeSource = "구출된 생존자의 직접 전언";
        npc.knowledgeTime = clock;
        npc.knowledgeTravel = 0;
        npc.knowledgeVillage = 1;
        npc.relations[-1] = std::min(100, npc.relations[-1] + 1);
        break;
    }
}

std::string LevelOne::LakeSurvivorDescription() const
{
    const auto& event = lakeEncounter;
    const char* words =
        event.trust <= 0 ? "가까이 오지 말아요. 치료하던 사람을 해치는 걸 보고 어떻게 안심하겠어요."
        : !event.treated
            ? "아직 물가 소리만 들으면 몸이 굳어요. 지금은 잠깐 눈을 감아도 되겠죠?"
            : "조금씩 손을 쓰니 숨만 세고 있지는 않게 되네요. 다 나았다는 말은 아직 못 하겠어요.";
    return std::string("“") + words + "”";
}

void LevelOne::LakeSurvivorAction(int action)
{
    int healer = hometown.actors[1];
    if (action != 1 || !lakeEncounter.completed || lakeEncounter.treated)
        return;
    if (healer < 0 || npcs[healer].health <= 0 || npcs[healer].relations[-1] < -10 ||
        Distance(player, npcs[healer].position) > 3 || !map.ClearLine(player, npcs[healer].position))
    {
        Notice("살아 있고 우호적인 세라 곁에서 약초를 직접 전달해야 합니다.");
        return;
    }
    if (progress.herbs <= 0 || npcs[healer].supplies >= 99)
    {
        Notice("전달할 약초가 없거나 세라가 더 받을 수 없습니다.");
        return;
    }
    --progress.herbs;
    ++npcs[healer].supplies;
    lakeEncounter.trust = std::min(10, lakeEncounter.trust + 1);
    Notice("세라에게 약초 한 개를 전달했습니다. 대화를 닫으면 치료를 계속합니다.");
}
